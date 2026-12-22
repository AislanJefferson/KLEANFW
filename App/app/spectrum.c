/* Copyright 2023 fagci
 * https://github.com/fagci
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 *     Unless required by applicable law or agreed to in writing, software
 *     distributed under the License is distributed on an "AS IS" BASIS,
 *     WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 *     See the License for the specific language governing permissions and
 *     limitations under the License.
 *
 * Modified by AislanJefferson for KLEANFW, 2026 (see git history).
 */
#include "app/spectrum.h"
#include "am_fix.h"
#include "audio.h"
#include "misc.h"

#if defined(ENABLE_UART) || defined(ENABLE_USB)
#include "app/uart.h"
#endif

#include "chFrScanner.h"

#include "driver/backlight.h"
#include "app/action.h"
#include "app/main.h"
#include "bitmaps.h"
#include "frequencies.h"
#include "ui/helper.h"
#include "ui/inputbox.h"
#include "ui/main.h"

#ifdef ENABLE_FEAT_F4HWN_SCREENSHOT
#include "screenshot.h"
#endif

#ifdef ENABLE_FEAT_F4HWN_SPECTRUM
#include "driver/py25q16.h"
#endif

#define F_MIN frequencyBandTable[0].lower
#define F_MAX frequencyBandTable[BAND_N_ELEM - 1].upper

const uint16_t RSSI_MAX_VALUE = 65535;

static uint32_t initialFreq;
static char String[32];

static bool isInitialized = false;
bool isListening = true;
bool monitorMode = false;
bool redrawStatus = true;
bool redrawScreen = false;
bool newScanStart = true;
bool preventKeypress = true;
bool lockAGC = false;

State currentState = SPECTRUM, previousState = SPECTRUM;

PeakInfo peak;
ScanInfo scanInfo;
static KeyboardState kbd = {KEY_INVALID, KEY_INVALID, 0};
static bool peakPttArmed;
static bool peakExitPending;

// MR Spectrum keeps only a compact channel bitmap in RAM. Channel
// frequencies and the selected name are fetched on demand; no large channel
// table or duplicate Spectrum history is retained.
#define SPECTRUM_MR_BITMAP_SIZE ((MR_CHANNEL_LAST - MR_CHANNEL_FIRST + 8u) / 8u)

// Reads that make one noise estimate.
typedef struct {
    uint32_t sum;
    uint16_t count;
    uint16_t max;
} ReadStats_t;

/* These arrays are needed only while APP_RunSpectrum() owns the foreground.
 * Keeping them in that function's stack gives overlay apps the same bytes back
 * as free runtime stack instead of permanently charging every app 728 bytes. */
typedef struct {
    ReadStats_t stats[BAND_N_ELEM + 1]; // reads of this sweep: each band, then all
    uint8_t  validChannels[SPECTRUM_MR_BITMAP_SIZE];
    uint16_t rssi[128];
    uint8_t  peakY[128];
    uint8_t  peakAge[128];
    uint8_t  slotSeen[128 / 8]; // >128 steps: history slot already hit this sweep
    uint32_t vfoCenter;         // anchored VFO center preserved across clamped spans
    bool     historyReplace;    // first pass after UP/DOWN overwrites without decay
} SpectrumScratch_t;
static SpectrumScratch_t *spectrumScratch;
#define bandStats             (spectrumScratch->stats)
#define sweepStats            (spectrumScratch->stats[BAND_N_ELEM])
#define spectrumValidChannels (spectrumScratch->validChannels)
#define rssiHistory           (spectrumScratch->rssi)
#define peakHoldY             (spectrumScratch->peakY)
#define peakHoldAge           (spectrumScratch->peakAge)
#define sweepSlotSeen         (spectrumScratch->slotSeen)
#define vfoCenter             (spectrumScratch->vfoCenter)
#define historyReplace        (spectrumScratch->historyReplace)

static bool spectrumChannelMode = false;
static uint16_t spectrumChannelCount = 0;
static uint8_t spectrumList; // MR sweep: 0 = every channel, 1..24 = list, 25 = ALL
static uint16_t spectrumDisplayChannel;
static uint16_t spectrumDisplayOrdinal = 0;
static uint32_t spectrumDisplayFreq;
static char spectrumDisplayName[12];
static uint8_t spectrumDisplayModulation;
static uint8_t spectrumDisplayListenBw;
static uint8_t spectrumScanListenBw;
// MR: set by key 6. The chosen listen bandwidth then replaces each channel's
// own until EXIT or the long-MENU reset, as in VFO. Nothing is saved.
static bool spectrumMrBwFixed;

static uint16_t blacklistFreqs[15];
static uint8_t blacklistFreqsIdx;

const char *const bwOptions[] = {"25", "12.5", "6.25"};

SpectrumSettings settings = {.stepsCount = STEPS_64,
                             .scanStepIndex = S_STEP_25_0kHz,
                             .frequencyChangeStep = 80000,
                             .scanDelay = 3200,
                             .rssiTriggerLevel = 150,
                             .bw = BK4819_FILTER_BW_WIDE,
                             .listenBw = BK4819_FILTER_BW_WIDE,
                             .modulationType = false,
                             .dbMin = -130,
                             .dbMax = -50};

uint32_t fMeasure = 0;
// Left edge even when the UI labels the center. A range never moves.
static uint32_t windowStart;
static ScanStep effectiveStep;
// Peak hold: tracks the highest Y per column with timed decay
#define PEAK_HOLD_DELAY  15           // Rendered frames before decay starts
#define PEAK_HOLD_INIT   0xFF         // "no peak" sentinel (same as SPECTRUM_TOPY_SKIP)
// DrawingEndY is also used by the bottom-axis ticks (frame-buffer page 5,
// bit 0). Keep the live graph one pixel above that axis; otherwise values at
// or below dbMin are drawn on the axis itself and appear to vanish under it.
#define SPECTRUM_GRAPH_BOTTOM_Y (DrawingEndY - 1u)

// Cached REG_30 value for scan steps: avoids re-reading it on every SetFScan()
// call (saves 1 SPI read per step = fewer SPI bus events = less SPI-induced audio interference).
static uint16_t scanReg30 = 0;

// Bidirectional sweep: true = left→right (fStart→fEnd), false = right→left.
static bool scanForward = true;
// Alternate sweep start side across full sweep cycles to reduce directional bias.
static bool scanStartFromLeft = true;
// True until the opposite half-sweep is completed.
static bool scanReturnPending = true;

// Optional interlaced progression for large scans (>128 steps).
// 1 = enabled, 0 = disabled.
#ifndef SPECTRUM_INTERLACE_LARGE_SWEEPS
#define SPECTRUM_INTERLACE_LARGE_SWEEPS 1
#endif
#if SPECTRUM_INTERLACE_LARGE_SWEEPS
static uint16_t interlaceStride = 1;
static uint16_t interlacePhase = 0;
#endif

// Incremental display: one framebuffer page sent per tick instead of a full
// BlitFullScreen burst.
static uint8_t renderPage = 0;

// Decoupled render timer: Render() fires every RENDER_PERIOD_TICKS ticks
// regardless of step count, keeping it above the ~9 Hz flutter-fusion
// threshold that would cause an audible "tac" if tied to the sweep rate.
static uint16_t renderTimer = 0;
#define RENDER_PERIOD_TICKS 20

// Disabling automatic DbMax and squelch trigger settings
static const bool manualSetFlag = true;
// Scale and trigger come from the first pass, with RX closed (UpdateScan).
static bool initialCalibrationPending = false;

typedef enum AutoSensitivityProfile
{
    AUTO_SENS_WEAK = 0,    // less sensitive (higher margin over noise)
    AUTO_SENS_NORMAL,      // default
    AUTO_SENS_STRONG,      // more sensitive (lower margin over noise)
    AUTO_SENS_N_ELEM
} AutoSensitivityProfile;

// Margin above the measured noise floor used by auto trigger.
// 1 RSSI unit ~= 0.5 dB.
static const uint8_t autoTriggerMarginRssi[AUTO_SENS_N_ELEM] = {
    60, // weak  : +30 dB
    40, // normal: +20 dB
    20, // strong: +10 dB
};
static const char *autoSensitivityLabel[AUTO_SENS_N_ELEM] = {"WEAK", "NORM", "STRG"};
static AutoSensitivityProfile autoSensitivity = AUTO_SENS_NORMAL;

#define TRIGGER_MARGIN_RSSI          16     // +8 dB before opening hysteresis
#define TRIGGER_MARGIN_MAX_RSSI      40     // MR and A-B: +20 dB over the mean at most
#define CALIBRATION_READS            64     // MR and A-B: reads that set the trigger
#define CONFIRM_US                   1500

// Adaptive listen-close tolerance around the visible trigger line (GetOpenLevel()).
// 1 RSSI unit ~= 0.5 dB.
#define LISTEN_OPEN_HYST_RSSI        4      // +2 dB above trigger (visible line)
#define LISTEN_DEEP_DROP_RSSI        8      // >= 4 dB below line => fast close
#define LISTEN_DEEP_DROP_COUNT       2      // consecutive deep drops (32-64 ms)
#define LISTEN_WINDOW_SIZE           5      // sliding window for mild drops
#define LISTEN_WINDOW_MASK           ((1u << LISTEN_WINDOW_SIZE) - 1u)
#define LISTEN_WINDOW_LOW_COUNT      4      // 4 of last 5 below line (96-128 ms)
#define LISTEN_SAMPLE_TICKS          32     // ~32 ms nominal between 1-SPI reads
#define LISTEN_FULL_CHECK_SAMPLES    10     // CSS tail + UI refresh every 320 ticks
#define LISTEN_FILTER_MARGIN_RSSI    16     // +8 dB risk band for wider REG_43
#define LISTEN_SHIFT_SAMPLES         3      // persistent change of listen RSSI
#define LISTEN_TOLERANCE_START       2      // ignore changes under 1 dB...
#define LISTEN_TOLERANCE_STEP        2      // ...+1 dB per check that keeps RX...
#define LISTEN_TOLERANCE_MAX         40     // ...up to 20 dB
#define LISTEN_OFFSET_RSSI           5      // 2.5 dB less on the scan filter
#define LISTEN_RECHECK_COUNT         40     // full checks of ~0.8 s, about 32 s
#define LISTEN_DELTA_UNSET           INT16_MIN

typedef struct {
    uint8_t  belowMask;
    uint8_t  deepCount;
    uint8_t  checkCount;
    uint8_t  changedSamples;
    uint8_t  tolerance;  // RSSI change that does not need a check
    uint8_t  sinceCheck; // full checks since the last scan filter read
    int16_t  scanDelta;
    uint16_t referenceRssi;
} ListenState_t;

static ListenState_t listen;
static uint16_t autoNoiseFloor = RSSI_MAX_VALUE;
static uint16_t bandNoise[BAND_N_ELEM]; // of the last calibration

// EMA-smoothed RSSI for STILL display only.
static uint16_t rssiSmoothed = 0;

// Sweeps remaining before auto-scaling of dbMax resumes (0 = auto)
static uint8_t manualDbMaxTimer = 0;
#define MANUAL_DBMAX_SWEEPS 2
uint8_t vfo;

uint8_t menuState = 0;
uint16_t listenT = 0;

const RegisterSpec registerSpecs[] = {
    {},
    {"LNAs", BK4819_REG_13, 8, 0b11, 1},
    {"LNA", BK4819_REG_13, 5, 0b111, 1},
    {"PGA", BK4819_REG_13, 0, 0b111, 1},
    //{"BPF", BK4819_REG_3D, 0, 0xFFFF, 0x2aaa},
    // {"MIX", 0x13, 3, 0b11, 1}, // TODO: hidden
};

#ifdef ENABLE_FEAT_F4HWN_SPECTRUM
const int8_t LNAsOptions[] = {-19, -16, -11, 0};
const int8_t LNAOptions[] = {-24, -19, -14, -9, -6, -4, -2, 0};
const int8_t VGAOptions[] = {-33, -27, -21, -15, -9, -6, -3, 0};
//const char *BPFOptions[] = {"8.46", "7.25", "6.35", "5.64", "5.08", "4.62", "4.23"};

typedef struct {
    const int8_t *options;
    uint8_t count;
} MenuOptions;

static const MenuOptions regOptions[] = {
    {NULL, 0},             // NULL
    {LNAsOptions, 4},      // LNAs
    {LNAOptions, 8},       // LNA
    {VGAOptions, 8}        // VGA
};
#endif

uint16_t statuslineUpdateTimer = 0;

#ifdef ENABLE_FEAT_F4HWN_SPECTRUM
static void LoadSettings()
{
    uint8_t Data[8];
    PY25Q16_ReadBuffer(0x00A148, Data, sizeof(Data));

    // Data[0]: scanStepIndex (7:4), legacy stepsCount (3:2), listenBw (1:0)
    // Data[1]: settings layout version
    // Data[4]: v2 stepsCount (0..7 => 16..2048 samples)
    settings.scanStepIndex = (Data[0] >> 4) & 0x0F;
    if (settings.scanStepIndex > 14)
        settings.scanStepIndex = S_STEP_25_0kHz;

    if (Data[1] >= 2u && Data[4] <= STEPS_2048)
    {
        settings.stepsCount = (StepsCount)Data[4];
    }
    else
    {
        // v1 stored the count in reverse order: 0/1/2/3 = 128/64/32/16.
        const uint8_t legacySteps = (Data[0] >> 2) & 0x03;
        settings.stepsCount = (StepsCount)(STEPS_128 - legacySteps);
    }

    // Data[0] bits 1:0 (old listenBw) are unused: the listen filter is
    // inherited from the VFO on entry.

    // Data[2]/Data[3] (old dbMax/trigger) are not read: the entry
    // calibration always replaces the scale and the trigger.

    // Data[5] ~ Data[7] are free (for the moment...)
}

static void SaveSettings()
{
    uint8_t Data[8];   // filled by the read below
    PY25Q16_ReadBuffer(0x00A148, Data, sizeof(Data));

    // Data[0]: scanStepIndex (7:4), legacy stepsCount (3:2), listenBw (1:0)
    // Keep a sensible legacy count for downgrade compatibility: counts above
    // 128 appear as 128 to older firmware; v2 reads the full value from
    // Data[4]. Bits 1:0 keep their stored value so the VFO-inherited listenBw
    // never changes this block (no extra erase).
    uint8_t legacySteps = 0u;
    if (settings.stepsCount < STEPS_128)
        legacySteps = (uint8_t)(STEPS_128 - settings.stepsCount);
    Data[0] = (settings.scanStepIndex << 4) | (legacySteps << 2) | (Data[0] & 0x03);

    Data[1] = 2u;

    // Data[2]/Data[3] (old dbMax/trigger) keep their stored bytes: both change
    // with every calibration, and writing them cost an erase on most exits.

    Data[4] = (uint8_t)settings.stepsCount;

    PY25Q16_WriteBuffer(0x00A148, Data, sizeof(Data), false);
}
#endif

static uint8_t DBm2S(int dbm)
{
    uint8_t i = 0;
    dbm *= -1;
    for (i = 0; i < ARRAY_SIZE(U8RssiMap); i++)
    {
        if (dbm >= U8RssiMap[i])
        {
            return i;
        }
    }
    return i;
}

// Store calibrated half-dB units. Bias the result so even raw 0 with
// -64 dB correction fits, leaving zero for an empty history column.
#define RSSI_BIAS_DBM 240
static int Rssi2DBm(uint16_t rssi)
{
    return rssi / 2 - RSSI_BIAS_DBM;
}

static uint16_t GetRegMenuValue(uint8_t st)
{
    RegisterSpec s = registerSpecs[st];
    return (BK4819_ReadRegister(s.num) >> s.offset) & s.mask;
}

void LockAGC()
{
    //RADIO_SetupAGC(settings.modulationType == MODULATION_AM, lockAGC);
    RADIO_SetupAGC(false, lockAGC);
    //lockAGC = true;
    lockAGC = false;
}

static void SetRegMenuValue(uint8_t st, bool add)
{
    uint16_t v = GetRegMenuValue(st);
    RegisterSpec s = registerSpecs[st];

    if (s.num == BK4819_REG_13)
        LockAGC();

    uint16_t reg = BK4819_ReadRegister(s.num);
    if (add && v <= s.mask - s.inc)
    {
        v += s.inc;
    }
    else if (!add && v >= 0 + s.inc)
    {
        v -= s.inc;
    }
    // TODO: use max value for bits count in max value, or reset by additional
    // mask in spec
    reg &= ~(s.mask << s.offset);
    BK4819_WriteRegister(s.num, reg | (v << s.offset));
    redrawScreen = true;
}

// GUI functions

#ifndef ENABLE_FEAT_F4HWN
static void PutPixel(uint8_t x, uint8_t y, bool fill)
{
    UI_DrawPixelBuffer(gFrameBuffer, x, y, fill);
}
static void PutPixelStatus(uint8_t x, uint8_t y, bool fill)
{
    UI_DrawPixelBuffer(&gStatusLine, x, y, fill);
}
#endif

#ifndef ENABLE_FEAT_F4HWN
static void GUI_DisplaySmallest(const char *pString, uint8_t x, uint8_t y,
                                bool statusbar, bool fill)
{
    uint8_t c;
    uint8_t pixels;
    const uint8_t *p = (const uint8_t *)pString;

    while ((c = *p++) && c != '\0')
    {
        c -= 0x20;
        for (int i = 0; i < 3; ++i)
        {
            pixels = gFont3x5[c][i];
            for (int j = 0; j < 6; ++j)
            {
                if (pixels & 1)
                {
                    if (statusbar)
                        PutPixelStatus(x + i, y + j, fill);
                    else
                        PutPixel(x + i, y + j, fill);
                }
                pixels >>= 1;
            }
        }
        x += 4;
    }
}
#endif

// Utility functions

static int clamp(int v, int min, int max)
{
    return v <= min ? min : (v >= max ? max : v);
}

static uint16_t my_abs(int16_t v) { return v < 0 ? (uint16_t)(-v) : (uint16_t)v; }

static void RequestRedraw(void)
{
    redrawScreen = true;
    redrawStatus = true;
}

void SetState(State state)
{
    previousState = currentState;
    currentState = state;
    // The key that changed the screen acts once: held, it does not repeat on
    // the new one (EXIT held in STILL closed the Spectrum, a held last digit
    // or 5 typed again). 17 stays until the key is released.
    kbd.counter = 17;
    RequestRedraw();
}

// Radio functions

static void ToggleAFBit(bool on)
{
    uint16_t reg = BK4819_ReadRegister(BK4819_REG_47);
    reg &= ~(1 << 8);
    if (on)
        reg |= on << 8;
    BK4819_WriteRegister(BK4819_REG_47, reg);
}

static const BK4819_REGISTER_t registers_to_save[] = {
    BK4819_REG_13,  // AGC max-gain entry; the Still LNA/PGA menu edits it
    BK4819_REG_30,
    BK4819_REG_37,
    BK4819_REG_3D,
    BK4819_REG_43,
    BK4819_REG_47,
    BK4819_REG_48,
    BK4819_REG_7E,
};

static uint16_t registers_stack[ARRAY_SIZE(registers_to_save)];

static void BackupRegisters()
{
    for (uint32_t i = 0; i < ARRAY_SIZE(registers_to_save); i++)
    {
        registers_stack[i] = BK4819_ReadRegister(registers_to_save[i]);
    }
}

static void RestoreRegisters()
{

    for (uint32_t i = 0; i < ARRAY_SIZE(registers_to_save); i++)
    {
        BK4819_WriteRegister(registers_to_save[i], registers_stack[i]);
    }

#ifdef ENABLE_FEAT_F4HWN
    gVfoConfigureMode = VFO_CONFIGURE;
#endif
}

static void ToggleAFDAC(bool on)
{
    uint32_t Reg = BK4819_ReadRegister(BK4819_REG_30);
    Reg &= ~(1 << 9);
    if (on)
        Reg |= (1 << 9);
    BK4819_WriteRegister(BK4819_REG_30, Reg);
}

static void SetF(uint32_t f)
{
    fMeasure = f;

    BK4819_SetFrequency(fMeasure);
    BK4819_PickRXFilterPathBasedOnFrequency(fMeasure);
    uint16_t reg = BK4819_ReadRegister(BK4819_REG_30);
    BK4819_WriteRegister(BK4819_REG_30, 0);
    BK4819_WriteRegister(BK4819_REG_30, reg);
}

// Lightweight frequency-set used during scanning.
// Skips the band-select GPIO writes (band does not change within a sweep)
// and uses a cached REG_30 value (read once in InitScan) instead of reading
// it on every step.  Reduces per-step SPI transactions from ~7 to 4,
// cutting the SPI bus activity that causes SPI-induced audio interference.
static void SetFScan(uint32_t f)
{
    // Refresh RF path only when crossing the VHF/UHF boundary (280 MHz)
    if ((f < 28000000) != (fMeasure < 28000000))
        BK4819_PickRXFilterPathBasedOnFrequency(f);
    fMeasure = f;
    BK4819_SetFrequency(f);
    BK4819_WriteRegister(BK4819_REG_30, 0);
    BK4819_WriteRegister(BK4819_REG_30, scanReg30);
}

// Spectrum related

// Level that opens RX. The trigger line and the Still meter mark are drawn
// here, so a peak that crosses the line on screen is one that opens.
static uint16_t GetOpenLevel()
{
    return MIN(settings.rssiTriggerLevel + LISTEN_OPEN_HYST_RSSI, RSSI_MAX_VALUE);
}

static bool IsPeakOverOpenLevel()
{
    return peak.rssi >= GetOpenLevel();
}

static void ResetListenTolerance(void)
{
    listen.belowMask = 0;
    listen.deepCount = 0;
    listen.scanDelta = LISTEN_DELTA_UNSET;
    listen.referenceRssi = 0;
    listen.tolerance = LISTEN_TOLERANCE_START;
    listen.sinceCheck = 0;
}

static void ResetPeak()
{
    peak.t = 0;
    peak.rssi = 0;
    peak.f = 0;
    peak.i = 0;
}

#ifdef ENABLE_FEAT_F4HWN_SPECTRUM
    static void setTailFoundInterrupt()
    {
        BK4819_WriteRegister(BK4819_REG_02, 0);
        BK4819_WriteRegister(BK4819_REG_3F, BK4819_REG_3F_CxCSS_TAIL);
    }

    static bool checkIfTailFound()
    {
      uint16_t interrupt_status_bits;
      // if interrupt waiting to be handled
      if(BK4819_ReadRegister(BK4819_REG_0C) & 1u) {
        // reset the interrupt
        BK4819_WriteRegister(BK4819_REG_02, 0);
        // fetch the interrupt status bits
        interrupt_status_bits = BK4819_ReadRegister(BK4819_REG_02);
        // End listen on CSS tail.
        if (interrupt_status_bits & BK4819_REG_02_CxCSS_TAIL)
        {
            listenT = 0;
            // disable interrupts
            BK4819_WriteRegister(BK4819_REG_3F, 0);
            // reset the interrupt
            BK4819_WriteRegister(BK4819_REG_02, 0);
            return true;
        }
      }
      return false;
    }
#endif

static bool IsVfoSweep(void)
{
#ifdef ENABLE_SCAN_RANGES
    if (gScanRangeStart)
        return false;
#endif
    return !spectrumChannelMode;
}

static bool IsCenterMode(void)
{
    return IsVfoSweep() && settings.scanStepIndex < S_STEP_2_5kHz;
}

// Frequencies are in 10 Hz units. Three airband intervals are exactly
// 25 kHz. Always derive the offset from the index, in either direction.
static uint16_t GetScanStep(void) { return scanStepValues[effectiveStep]; }

static uint32_t ScanOffset(uint32_t i)
{
    return effectiveStep == S_STEP_8_33kHz ? i * 2500 / 3 : i * GetScanStep();
}

// The center and pan use N intervals. The last of N samples is only N-1
// intervals from the first, including on the fractional 8.33 kHz grid.
static uint32_t GetBW(void) { return ScanOffset(16u << settings.stepsCount); }
static uint32_t VfoLastOffset(void) { return ScanOffset(scanInfo.measurementsCount - 1u); }

#ifdef ENABLE_SCAN_RANGES
static uint32_t rangeStop;

// Number of grid points through the inclusive upper bound. For 8.33 kHz
// invert floor(i * 2500 / 3), including a sample right on the endpoint.
static uint32_t RangeCount(uint32_t span, ScanStep step)
{
    return 1 + (step == S_STEP_8_33kHz ? (span * 3 + 2) / 2500
                                      : span / scanStepValues[step]);
}

static uint32_t SamplesBefore(uint32_t f)
{
    if (f <= windowStart)
        return 0;
    return RangeCount(MIN(f - 1, rangeStop) - windowStart, effectiveStep);
}
#endif

static void ConfigureSweep(void)
{
    effectiveStep = settings.scanStepIndex;
    uint32_t count = spectrumChannelMode ? spectrumChannelCount : 16u << settings.stepsCount;
    uint32_t skipped = 0;
#ifdef ENABLE_SCAN_RANGES
    if (gScanRangeStart)
    {
        // Bound the local copy even if a stored endpoint is invalid.
        windowStart = MIN(MAX(gScanRangeStart, F_MIN), F_MAX);
        rangeStop = MIN(MAX(gScanRangeStop, windowStart), F_MAX);
        // At 100 kHz even the entire RX span fits. Keep the user's step
        // separate so a temporary increase never reaches the EEPROM.
        while ((count = RangeCount(rangeStop - windowStart, effectiveStep)) > UINT16_MAX)
            ++effectiveStep;
        // Keep the 350 MHz gap in its original position on the frequency axis.
        if (!gSetting_350EN)
            skipped = SamplesBefore(40000000) - SamplesBefore(35000000);
    }
#endif
    scanInfo.measurementsCount = count;
    scanInfo.sampleCount = count - skipped;
    // Keep 8.33 kHz pan steps on exact 25 kHz (3-interval) multiples so
    // repeated UP/DOWN panning never drifts off the airband channel grid.
    settings.frequencyChangeStep = effectiveStep == S_STEP_8_33kHz
        ? (((8u << settings.stepsCount) + 1u) / 3u) * 2500u
        : GetBW() / 2;
}

// Last resolved (ordinal, channel) pair. Sweeps ask for neighbouring ordinals,
// so walking from the previous answer keeps a full sweep linear instead of
// rescanning the bitmap from channel 1 on every step.
static uint16_t spectrumCacheOrdinal = 0xFFFF;
static uint16_t spectrumCacheChannel;

static bool SpectrumChannelIsValid(uint16_t channel)
{
    const uint16_t index = channel - MR_CHANNEL_FIRST;
    return (spectrumValidChannels[index >> 3] & (1u << (index & 7))) != 0;
}

// Keep a window (or one frequency for STILL) inside one RX interval.
// Signed arithmetic avoids wrapping DOWN near the lower limit. Arrow keys
// cross a gap in their direction; direct entry picks the closer edge.
static uint32_t RxWindowStart(int center, int span, int direction)
{
    const int start = center - span / 2;
    const int last = span ? VfoLastOffset() : 0;
    int lower = F_MIN, upper = F_MAX;
    if (!gSetting_350EN)
    {
        const int lo = 35000000;
        const int hi = 40000000;
        const int edge = lo - (span ? (effectiveStep == S_STEP_8_33kHz ? 2500 : GetScanStep()) : 1);
        if (start >= hi || (start + last > edge &&
            (direction > 0 || (!direction && center >= (lo + hi) / 2))))
            lower = hi;
        else
            upper = edge;
    }
    return clamp(start, lower, upper - last);
}

static void CenterVfoScanWindowOn(uint32_t f)
{
    vfoCenter = RxWindowStart(f, 0, 0);
    windowStart = RxWindowStart(vfoCenter, GetBW(), 0);
}

static bool ValidRx(uint32_t f)
{
    return !RX_freq_check(f) && (gSetting_350EN || f < 35000000 || f >= 40000000);
}

static uint16_t SpectrumChannelAt(uint16_t ordinal)
{
    uint16_t channel = MR_CHANNEL_FIRST;
    uint16_t remaining = ordinal;

    if (spectrumCacheOrdinal != 0xFFFF)
    {
        if (ordinal >= spectrumCacheOrdinal)
        {
            channel = spectrumCacheChannel;
            remaining = ordinal - spectrumCacheOrdinal;
        }
        else
        {
            // Walk back from the cached channel (reverse sweeps).
            channel = spectrumCacheChannel;
            remaining = spectrumCacheOrdinal - ordinal;
            while (channel > MR_CHANNEL_FIRST)
            {
                channel--;
                if (SpectrumChannelIsValid(channel) && --remaining == 0)
                {
                    spectrumCacheOrdinal = ordinal;
                    spectrumCacheChannel = channel;
                    return channel;
                }
            }
            return 0xFFFF;
        }
    }

    for (; IS_MR_CHANNEL(channel); channel++)
    {
        if (SpectrumChannelIsValid(channel))
        {
            if (remaining == 0)
            {
                spectrumCacheOrdinal = ordinal;
                spectrumCacheChannel = channel;
                return channel;
            }
            remaining--;
        }
    }
    return 0xFFFF;
}

static uint32_t SpectrumChannelFrequencyAt(uint16_t ordinal)
{
    const uint16_t channel = SpectrumChannelAt(ordinal);
    return IS_MR_CHANNEL(channel) ? SETTINGS_FetchChannelFrequency(channel) : initialFreq;
}

static uint16_t SpectrumChannelOrdinal(uint16_t wantedChannel)
{
    uint16_t ordinal = 0;
    for (uint16_t channel = MR_CHANNEL_FIRST; IS_MR_CHANNEL(channel); channel++)
    {
        const uint16_t index = channel - MR_CHANNEL_FIRST;
        if (spectrumValidChannels[index >> 3] & (1u << (index & 7)))
        {
            if (channel == wantedChannel)
                return ordinal;
            ordinal++;
        }
    }
    return 0;
}

// One pass over spectrumList: a scan list (excluded channels skipped, like
// the memory scan), ALL (channels in any list) or, with 0, every valid
// channel. Returns the channel count.
static uint16_t FillSpectrumChannels(void)
{
    // Spectrum has no priority watch: with ScPri on, the memory scan rule
    // would drop the 2 priority channels from their list. RAM only.
    const bool priority = gEeprom.SCAN_LIST_ENABLED;
    gEeprom.SCAN_LIST_ENABLED = false;

    const bool checkList = spectrumList != 0;
    spectrumChannelCount = 0;
    spectrumCacheOrdinal = 0xFFFF;
    memset(spectrumValidChannels, 0, sizeof(spectrumValidChannels));
    for (uint16_t channel = MR_CHANNEL_FIRST; IS_MR_CHANNEL(channel); channel++)
    {
        if (!RADIO_CheckValidChannel(channel, checkList, spectrumList) ||
            !ValidRx(SETTINGS_FetchChannelFrequency(channel)))
            continue;

        const uint16_t index = channel - MR_CHANNEL_FIRST;
        spectrumValidChannels[index >> 3] |= 1u << (index & 7);

        spectrumChannelCount++;
    }

    gEeprom.SCAN_LIST_ENABLED = priority;
    return spectrumChannelCount;
}

// An empty list falls back to ALL, then to every valid channel (0).
static void LoadSpectrumChannels(void)
{
    while (!FillSpectrumChannels() && spectrumList)
        spectrumList = spectrumList > MR_CHANNELS_LIST ? 0 : MR_CHANNELS_LIST + 1;
}

// Listen filter for a VFO/channel bandwidth bit: N becomes N+ with SetNFM,
// as in RADIO_SetupRegisters().
static uint8_t ListenBwFor(uint8_t channelBw)
{
    if (channelBw == BANDWIDTH_WIDE)
        return BK4819_FILTER_BW_WIDE;
#ifdef ENABLE_FEAT_F4HWN_NARROWER
    if (gSetting_set_nfm)
        return BK4819_FILTER_BW_NARROWER;
#endif
    return BK4819_FILTER_BW_NARROW;
}

static void CacheSpectrumChannel(uint16_t ordinal)
{
    if (!spectrumChannelMode)
        return;

    const uint16_t channel = SpectrumChannelAt(ordinal);
    if (!IS_MR_CHANNEL(channel) || channel == spectrumDisplayChannel)
        return;

    spectrumDisplayChannel = channel;
    spectrumDisplayOrdinal = ordinal;
    spectrumDisplayName[0] = '\0';
    SETTINGS_FetchChannelName(spectrumDisplayName, channel);
    if (spectrumDisplayName[0] == '\0')
        sprintf(spectrumDisplayName, "M:%u", channel + 1);

    VFO_Info_t vfo;
    if (RADIO_LoadChannelRecord(&vfo, channel * 16u, 0))
    {
        spectrumDisplayFreq = vfo.freq_config_RX.Frequency;
        spectrumDisplayModulation = vfo.Modulation;
        spectrumDisplayListenBw = ListenBwFor(vfo.CHANNEL_BANDWIDTH);
    }
    redrawStatus = true;
}

// MR sweep shows the peak channel's own modulation, and its bandwidth until
// key 6 fixes one. While listening the live settings are shown.
static bool ShowPeakChannelRf(void)
{
    return spectrumChannelMode && currentState == SPECTRUM && !isListening;
}

static uint32_t GetFEnd(void)
{
#ifdef ENABLE_SCAN_RANGES
    if (gScanRangeStart)
        return rangeStop;
#endif
    return windowStart + VfoLastOffset();
}

static uint32_t ScanFrequencyAt(uint16_t i)
{
    return spectrumChannelMode ? SpectrumChannelFrequencyAt(i)
                               : windowStart + ScanOffset(i);
}

static void SetScanFilter(void)
{
    // Preserve the low byte actually written to REG_43 by v0.4.2.
    BK4819_WriteRegister(BK4819_REG_43, (uint8_t)scanStepBWRegValues[effectiveStep]);
}

// The filter the main screen uses for this modulation and bandwidth.
static void SetListenFilter(void)
{
    RADIO_SetRxFilter(settings.modulationType, settings.listenBw);
}

static void SelectPeakPosition(void)
{
    scanInfo.f = peak.f;
    scanInfo.rssi = peak.rssi;
    scanInfo.i = peak.i;
}

static void TuneToPeak(void)
{
    SelectPeakPosition();
    if (spectrumChannelMode)
    {
        // UpdatePeakInfoForce() cached the peak channel's profile.
        settings.modulationType = spectrumDisplayModulation;
        if (!spectrumMrBwFixed)
            settings.listenBw = spectrumDisplayListenBw;
        RADIO_SetModulation(settings.modulationType);
        SetListenFilter();
    }
    SetF(scanInfo.f);
}

static uint16_t CalibrateRssi(int rawRssi)
{
#ifdef ENABLE_AM_FIX
    if (settings.modulationType == MODULATION_AM && gSetting_AM_fix)
        rawRssi = MAX(0, rawRssi + AM_fix_get_gain_diff() * 2);
#endif
    return (uint16_t)(rawRssi + 2 * (RSSI_BIAS_DBM - 160 + dBmCorrTable[FREQUENCY_GetBand(fMeasure)]));
}

static uint16_t GetRssi(void)
{
    // Wait for glitch to settle below threshold (not just < 255)
    uint8_t guard = 50;
    while (guard-- && (BK4819_ReadRegister(0x63) & 0xFF) >= 200)
    {
        SYSTICK_DelayUs(1);
    }
    // Discard first read (AGC may still be transitioning), keep second
    BK4819_GetRSSI();
    return CalibrateRssi(BK4819_GetRSSI());
}

// Single-SPI-read calibrated RSSI used while audio is open on a settled
// frequency and REG_43 filter (avoids REG_63 polling and duplicate REG_67 reads).
static uint16_t GetListeningRssi(void)
{
    return CalibrateRssi(BK4819_GetRSSI());
}

static uint16_t ReadScanFilterRssi(uint16_t listenRssi)
{
    SetScanFilter();
    const uint16_t scanRssi = GetRssi();

    // Even a large adjacent signal must map back to the measured scan level
    // on the next sample. Clipping the offset can hide a drop.
    const int delta = (int)scanRssi - listenRssi;
    // The tolerance widens with every check, so a signal whose level moves by
    // itself soon stops asking for them. It starts over when the listen filter
    // begins to read more than the scan filter: there may be a second signal,
    // and the end of this one would move it little.
    // The forced check does not widen it: in a long reception, even a much
    // weaker second signal would end up hiding the end.
    const bool wasOffset = listen.scanDelta <= -LISTEN_OFFSET_RSSI &&
                           listen.scanDelta != LISTEN_DELTA_UNSET;
    if (delta <= -LISTEN_OFFSET_RSSI && !wasOffset)
        listen.tolerance = 1;
    else if (listen.sinceCheck < LISTEN_RECHECK_COUNT)
        listen.tolerance = MIN(listen.tolerance + LISTEN_TOLERANCE_STEP, LISTEN_TOLERANCE_MAX);
    listen.sinceCheck = 0;
    listen.scanDelta = delta;
    listen.referenceRssi = listenRssi;
    listen.changedSamples = 0;
    return scanRssi;
}

static void ToggleRX(bool on)
{
    #ifdef ENABLE_FEAT_F4HWN_SPECTRUM
    if (isListening == on) {
        return;
    }
    #endif
    isListening = on;

    //RADIO_SetupAGC(settings.modulationType == MODULATION_AM, lockAGC);
    RADIO_SetupAGC(false, lockAGC);

    BK4819_ToggleGpioOut(BK4819_GPIO6_PIN2_GREEN, on);

    if (on)
        AUDIO_AudioPathOn();
    else
        AUDIO_AudioPathOff();
    ToggleAFDAC(on);
    ToggleAFBit(on);

    ResetListenTolerance();
    if (on)
    {
        // A transmission found lights the screen and restarts BLTime.
        BACKLIGHT_TurnOn();
        listen.checkCount = 1;
    #ifdef ENABLE_FEAT_F4HWN_SPECTRUM
        listenT = 25;
        SetListenFilter();
        setTailFoundInterrupt();
    #else
        listenT = 1000;
        SetListenFilter();
    #endif
    }
    else
    {
    #ifdef ENABLE_FEAT_F4HWN_SPECTRUM
        BK4819_WriteRegister(BK4819_REG_3F, 0);
    #endif
        SetScanFilter();
    }
}

// MR sweeps with the FM receiver, whatever channel Spectrum was opened from.
// On the radio, opened from a non-FM one, an FM list fell below the graph.
// TuneToPeak() loads the channel's own modulation to listen.
static void SetSweepModulation(void)
{
    ToggleRX(false); // a change of demodulator must not be heard
    settings.modulationType = spectrumChannelMode ? MODULATION_FM : gTxVfo->Modulation;
    RADIO_SetModulation(settings.modulationType);
}

static void RestoreSpectrumScanRf(void)
{
    ToggleRX(false);
    // The fixed listen (STILL) keeps the channel's modulation/bandwidth when
    // the squelch closes; leaving STILL restores them. A key-6 bandwidth stays.
    if (!spectrumChannelMode || currentState == STILL)
        return;

    if (!spectrumMrBwFixed)
        settings.listenBw = spectrumScanListenBw;
    SetSweepModulation();
    SetScanFilter();
}

// Called only after the second PTT has physically been released, preventing
// the main radio screen from interpreting the held key as a transmit request.
// Spectrum leaves in the mode in use (short MENU switches it): an MR sweep
// opens the peak channel; a VFO sweep always lands in the VFO, exactly as if
// the frequency had been typed on the keypad, even when it is stored in an MR
// channel.
static void ExitToSpectrumPeak()
{
    const uint32_t f = fMeasure;
    ToggleRX(false);
    RestoreRegisters();

    if (spectrumChannelMode)
    {
        MAIN_SelectMemory(spectrumDisplayChannel);
    }
    else
    {
        // MENU can switch an MR sweep to VFO even within the same band.
        MAIN_SelectVfoBand(FREQUENCY_GetBand(f));
        RADIO_SetSimplexFrequency(gTxVfo, f);
        // The Spectrum listen filter (inherited, or changed with key 6)
        // becomes the VFO mode. N+ is the global SetNFM: saved only if it
        // actually changes.
        const bool narrow = settings.listenBw != BK4819_FILTER_BW_WIDE;
        gTxVfo->CHANNEL_BANDWIDTH = narrow ? BANDWIDTH_NARROW : BANDWIDTH_WIDE;
#ifdef ENABLE_FEAT_F4HWN_NARROWER
        const bool nfm = settings.listenBw == BK4819_FILTER_BW_NARROWER;
        if (narrow && gSetting_set_nfm != nfm)
        {
            gSetting_set_nfm = nfm;
            gRequestSaveSettings = true;
        }
#endif
        RADIO_RefreshFrequencies(gTxVfo);

        gRequestSaveChannel = 1;
        gVfoConfigureMode = VFO_CONFIGURE_SPECTRUM;
    }
    isInitialized = false;
}

// Scan info

static void ResetScanStats()
{
    memset(spectrumScratch->stats, 0, sizeof(spectrumScratch->stats));
    scanInfo.rssi = 0;
    scanInfo.rssiMax = 0;
    scanInfo.rssiSecond = 0;
    scanInfo.rssiMin = RSSI_MAX_VALUE;
    scanInfo.iPeak = 0;
    scanInfo.fPeak = 0;
}

// Resets scan position and stats without touching the radio — safe to call
// on every sweep restart because scanReg30 and the RF filter path remain
// valid as long as the scan range hasn't changed.
static void StartSweep(bool startFromLeft)
{
    ResetScanStats();
    memset(sweepSlotSeen, 0, sizeof(sweepSlotSeen));
    // Every sweep restart ends a seek: the skipped channel counts again.
    scanInfo.seekSkip = 0;
#if SPECTRUM_INTERLACE_LARGE_SWEEPS
    interlacePhase = 0;
    interlaceStride = 1;
    if (scanInfo.measurementsCount > ARRAY_SIZE(rssiHistory))
    {
        // Keep interlaced scans deterministic from the left edge.
        startFromLeft = true;
        interlaceStride =
            (scanInfo.measurementsCount + ARRAY_SIZE(rssiHistory) - 1) /
            ARRAY_SIZE(rssiHistory);
    }
#endif
    scanForward = startFromLeft || scanInfo.measurementsCount <= 1;
    scanInfo.i = scanForward ? 0 : scanInfo.measurementsCount - 1;
    scanInfo.f = ScanFrequencyAt(scanInfo.i);
    scanReturnPending = scanInfo.measurementsCount > 1;
}

static void InitScanPosition(void)
{
    StartSweep(scanStartFromLeft);
}

static void InitScan()
{
    InitScanPosition();

    // Cache the band-select LNA and REG_30 for the upcoming sweep.
    // SetFScan() will use these cached values, saving 3 SPI ops per step.
    // Mask bit 9 (AF DAC enable) so the cached value is always correct for
    // scanning regardless of whether audio was on when InitScan() was called
    // (RelaunchScan calls InitScan before ToggleRX(false)).
    fMeasure = scanInfo.f;
    BK4819_PickRXFilterPathBasedOnFrequency(fMeasure);
    scanReg30 = BK4819_ReadRegister(BK4819_REG_30) & ~(1u << 9);
}

static void RelaunchScan()
{
    InitScan();
    ResetPeak();
    ToggleRX(false);
    /* ToggleRX(false) intentionally returns early when RX is already off.
     * On entry/reset, however, RADIO_SetModulation()/listenBw may have left
     * REG_43 in listening bandwidth.  Force the scan filter here so the
     * initial noise reference is measured under the same conditions as every
     * post-RX sweep. */
    SetScanFilter();
#ifdef SPECTRUM_AUTOMATIC_SQUELCH
    if (!manualSetFlag)
        settings.rssiTriggerLevel = RSSI_MAX_VALUE;
#endif
    preventKeypress = true;
    memset(peakHoldY,   PEAK_HOLD_INIT, sizeof(peakHoldY));
    memset(peakHoldAge, 0,              sizeof(peakHoldAge));
}

// noinline: inlined into its 2 callers it costs 16 B more (measured).
__attribute__((noinline)) static void AddRead(ReadStats_t *stats)
{
    stats->sum += scanInfo.rssi;
    stats->count++;
    if (stats->max < scanInfo.rssi)
        stats->max = scanInfo.rssi;
}

static void UpdateScanInfo()
{
    if (scanInfo.rssi > scanInfo.rssiMax)
    {
        scanInfo.rssiSecond = scanInfo.rssiMax;
        scanInfo.iSecond = scanInfo.iPeak;
        scanInfo.rssiMax = scanInfo.rssi;
        scanInfo.fPeak = scanInfo.f;
        scanInfo.iPeak = scanInfo.i;
    }
    else if (scanInfo.rssi > scanInfo.rssiSecond)
    {
        scanInfo.rssiSecond = scanInfo.rssi;
        scanInfo.iSecond = scanInfo.i;
    }

    if (scanInfo.rssi < scanInfo.rssiMin)
        scanInfo.rssiMin = scanInfo.rssi;

    AddRead(&sweepStats);
    AddRead(&bandStats[FREQUENCY_GetBand(scanInfo.f)]);
}

static void UpdateCompletedSweepScale()
{
    // No read counted: what rssiMin == RSSI_MAX_VALUE meant (no real read
    // is RSSI_MAX_VALUE), and also a seek hit, which drops its partial count.
    if (initialCalibrationPending || manualSetFlag || sweepStats.count == 0)
        return;

    // AUTO may adapt once per completed pass. MANUAL never changes its scale
    // implicitly: entering/leaving RX must preserve exactly what the user saw.
    settings.dbMin = Rssi2DBm(scanInfo.rssiMin);
    const int dbMax = settings.dbMax - 10;
    if (settings.dbMin > dbMax)
        settings.dbMin = dbMax;
    redrawStatus = true;
}

// The strongest bin is normally the wanted carrier. Excluding it leaves
// a representative background level instead of F4HWN's single minimum,
// which could drag the trigger below ordinary neighbouring bins.
static uint16_t NoiseEstimate(const ReadStats_t *stats)
{
    return stats->count > 1 ? (stats->sum - stats->max) / (stats->count - 1u) : stats->sum;
}

static void AutoTriggerLevel()
{
    if (initialCalibrationPending || manualSetFlag || !sweepStats.count)
        return;

    const uint16_t noiseEstimate = NoiseEstimate(&sweepStats);

    if (autoNoiseFloor == RSSI_MAX_VALUE || settings.rssiTriggerLevel == RSSI_MAX_VALUE)
        autoNoiseFloor = noiseEstimate;
    else
        autoNoiseFloor = (uint16_t)((3u * autoNoiseFloor + noiseEstimate + 2u) >> 2);

    const uint16_t target = autoNoiseFloor + autoTriggerMarginRssi[autoSensitivity];
    const uint16_t oldTrigger = settings.rssiTriggerLevel;
    if (settings.rssiTriggerLevel == RSSI_MAX_VALUE)
    {
        settings.rssiTriggerLevel = target;
        redrawStatus = true;
        return;
    }

    const int16_t diff = (int16_t)target - (int16_t)settings.rssiTriggerLevel;
    const uint16_t absDiff = my_abs(diff);
    if (absDiff > 4)
    {
        const uint16_t step = (absDiff > 12) ? 4 : ((absDiff > 6) ? 2 : 1);
        settings.rssiTriggerLevel += diff < 0 ? -step : step;
    }
    if (settings.rssiTriggerLevel != oldTrigger)
        redrawStatus = true;
}

static void UpdatePeakInfoForce()
{
    peak.t = 0;
    peak.rssi = scanInfo.rssiMax;
    peak.f = scanInfo.fPeak;
    peak.i = scanInfo.iPeak;
    spectrumDisplayFreq = peak.f;
    if (spectrumChannelMode)
        CacheSpectrumChannel(peak.i);
    AutoTriggerLevel();
}

static void UpdatePeakInfo()
{
    if (scanInfo.rssiMax && (peak.t >= 1024 || peak.rssi < scanInfo.rssiMax))
        UpdatePeakInfoForce();
}

static uint8_t GetHistorySlot(uint16_t idx)
{
    if (scanInfo.measurementsCount > ARRAY_SIZE(rssiHistory))
    {
        uint32_t slot = (uint32_t)idx * ARRAY_SIZE(rssiHistory) / scanInfo.measurementsCount;
        if (slot >= ARRAY_SIZE(rssiHistory))
            slot = ARRAY_SIZE(rssiHistory) - 1;
        return (uint8_t)slot;
    }
    return (uint8_t)idx;
}

static void SetRssiHistory(uint16_t idx, uint16_t rssi)
{
    uint8_t slot = GetHistorySlot(idx);
    const uint8_t bit = 1u << (slot & 7);
    const bool seen = (sweepSlotSeen[slot >> 3] & bit) != 0;
    const uint16_t prev = rssiHistory[slot];

    if (scanInfo.measurementsCount > ARRAY_SIZE(rssiHistory))
    {
        // Only the first sample of a shared column may lower its value.
        // Subsequent hits in this sweep keep the strongest narrow peak.
        if (seen && rssi <= prev)
            return;
    }
    sweepSlotSeen[slot >> 3] |= bit;
    if (!seen && historyReplace)
        rssiHistory[slot] = rssi;
    else
        rssiHistory[slot] = rssi >= prev ? rssi : (prev + rssi) / 2;
}

static void RequestAutoTriggerRecalibration()
{
    if (!manualSetFlag)
    {
        settings.rssiTriggerLevel = RSSI_MAX_VALUE;
        autoNoiseFloor = RSSI_MAX_VALUE;
    }
}

static void RearmRuntimeState()
{
    /* AUTO starts from its runtime scale. In MANUAL both ends of the graph
     * belong to the user/current view and must survive entry, modulation
     * changes and RX re-arming unchanged. */
    if (!manualSetFlag)
    {
        settings.dbMin = -128;
        settings.dbMax = -97;
    }
    memset(rssiHistory, 0, sizeof(rssiHistory));
    historyReplace = false;
    // Exclusions are indexed by position and belong to this geometry.
    blacklistFreqsIdx = 0;
    rssiSmoothed = 0;
    manualDbMaxTimer = 0;
    ResetListenTolerance();

    RelaunchScan();

    RequestRedraw();
}

// Preserve the anchored VFO center across step and sample-count changes so
// temporary clamping on wide spans (e.g. 1024x/2048x @ 100 kHz) never shifts
// the tuned frequency or breaks channel grid alignment.
static void SetScanGeometry(ScanStep step, StepsCount count)
{
    settings.scanStepIndex = step;
    settings.stepsCount = count;
    ConfigureSweep();
    if (IsVfoSweep())
        windowStart = RxWindowStart(vfoCenter, GetBW(), 0);
}

// Reset spectrum runtime/config to defaults while keeping current frequency
// context (center/range). Persist only fields that are normally saved.
static void ResetSpectrumToDefaults()
{
    initialCalibrationPending = true;
    monitorMode = false;
    menuState = 0;
    lockAGC = false;

    settings.listenBw = ListenBwFor(gTxVfo->CHANNEL_BANDWIDTH);
    spectrumMrBwFixed = false;
    settings.rssiTriggerLevel = RSSI_MAX_VALUE;

    // Keep frequency/range unchanged; recompute move step from fresh scan params.
    SetScanGeometry(S_STEP_25_0kHz, STEPS_64);

    SetSweepModulation();
    SetListenFilter();

    scanStartFromLeft = true;

    RearmRuntimeState();

#ifdef ENABLE_FEAT_F4HWN_SPECTRUM
    if (!spectrumChannelMode)
        SaveSettings();
#endif
}

// Update things by keypress

static uint16_t dbm2rssi(int dBm)
{
    return (dBm + RSSI_BIAS_DBM) * 2;
}

static void ClampRssiTriggerLevel()
{
    settings.rssiTriggerLevel =
        clamp(settings.rssiTriggerLevel, dbm2rssi(settings.dbMin),
              dbm2rssi(settings.dbMax));
}

// Scale only. The top may go below the trigger, which stays where it was: RX
// opens at the same level on every scale.
static void UpdateDbMax(bool inc)
{
    settings.dbMax = clamp(settings.dbMax + (inc ? 5 : -5),
                           settings.dbMin + 10, 10);
    manualDbMaxTimer = MANUAL_DBMAX_SWEEPS;
    RequestRedraw();
}

static void UpdateAutoSensitivity(bool inc)
{
    if (inc)
    {
        if (autoSensitivity < AUTO_SENS_STRONG)
            autoSensitivity++;
    }
    else
    {
        if (autoSensitivity > AUTO_SENS_WEAK)
            autoSensitivity--;
    }

    // Force immediate re-calibration to the new profile margin.
    settings.rssiTriggerLevel = RSSI_MAX_VALUE;
    RequestRedraw();
}

static void UpdateRssiTriggerLevel(bool inc)
{
    if (settings.rssiTriggerLevel == RSSI_MAX_VALUE)
        return;
    const int next = settings.rssiTriggerLevel + (inc ? 2 : -2);
    settings.rssiTriggerLevel = clamp(next, 0, dbm2rssi(10));

    // F too: key 9 can leave the trigger above the top. Raise the scale until
    // the line is back instead of pulling the trigger down to it.
    if (settings.rssiTriggerLevel > dbm2rssi(settings.dbMax))
        UpdateDbMax(true);
    else
        ClampRssiTriggerLevel();

    if (isListening)
    {
        listen.scanDelta = LISTEN_DELTA_UNSET;
        listen.referenceRssi = 0;
    }

    RequestRedraw();
}


static void UpdateScanStep(bool inc)
{
    ScanStep step = effectiveStep;
    if (inc)
        step = step != S_STEP_100_0kHz ? step + 1 : 0;
    else
        step = step != 0 ? step - 1 : S_STEP_100_0kHz;
#ifdef ENABLE_SCAN_RANGES
    // At the smallest usable step, 7 wraps to the largest one. Otherwise
    // automatic promotion would leave the key stuck on the same step.
    if (!inc && gScanRangeStart && RangeCount(rangeStop - windowStart, step) > UINT16_MAX)
        step = S_STEP_100_0kHz;
#endif
    SetScanGeometry(step, settings.stepsCount);
    // An explicit key choice persists the displayed value, including wrap.
    settings.scanStepIndex = effectiveStep;
    /* Scan steps below 15 kHz use a much narrower BK4819 filter than the
     * 15/20/25/50/100 kHz steps.  Crossing that boundary moves the measured
     * noise floor, so retaining the previous dbMin/dbMax makes most of the
     * trace clamp below the bottom axis.  Treat every step change as new scan
     * geometry: clear stale samples and calibrate scale/trigger from the first
     * pass using the newly selected filter. */
    initialCalibrationPending = true;
    settings.rssiTriggerLevel = RSSI_MAX_VALUE;
    RearmRuntimeState();
}

static void UpdateCurrentFreq(bool inc)
{
    const int delta = settings.frequencyChangeStep;
    const int center = windowStart + GetBW() / 2;
    const uint32_t start = RxWindowStart(center + (inc ? delta : -delta), GetBW(), inc ? 1 : -1);
    if (start == windowStart)
        return;
    windowStart = start;
    vfoCenter = start + GetBW() / 2;
    // Exclusions belong to the previous window's indices; clear only those so
    // held UP/DOWN never blanks unswept columns. The next pass overwrites each
    // column directly without decay from the previous window.
    for (uint8_t i = 0; i < ARRAY_SIZE(rssiHistory); ++i)
        if (rssiHistory[i] == RSSI_MAX_VALUE)
            rssiHistory[i] = 0;
    blacklistFreqsIdx = 0;
    historyReplace = true;
    RelaunchScan();
    RequestRedraw();
}

static void UpdateCurrentFreqStill(bool inc)
{
    const int offset = settings.modulationType == MODULATION_AM ? 50 :
                       settings.modulationType == MODULATION_USB ? 10 : 100;
    SetF(RxWindowStart((int)fMeasure + (inc ? offset : -offset), 0, inc ? 1 : -1));
    redrawScreen = true;
}

static void ResumeSweepInDirection(bool forward)
{
    // MR reception: seek. The channel heard (TuneToPeak left it in peak.i,
    // which ResetPeak clears) is skipped and the sweep starts there, in the
    // key's direction; UpdateScan opens the first channel over the open level.
    const uint16_t heard = (spectrumChannelMode && isListening) ? peak.i + 1 : 0;

    RestoreSpectrumScanRf();
    ResetPeak();
    StartSweep(forward);
    if (heard)
    {
        scanInfo.seekSkip = heard;
        scanForward = forward;
        scanInfo.i = heard - 1;
#if SPECTRUM_INTERLACE_LARGE_SWEEPS
        // In list order, also over 128 channels: next channel, not next phase.
        interlaceStride = 1;
#endif
        scanInfo.f = ScanFrequencyAt(scanInfo.i);
    }

    newScanStart = false;
    preventKeypress = false;
    RequestRedraw();
}

static void UpdateFreqChangeStep(bool inc)
{
    uint16_t diff = effectiveStep == S_STEP_8_33kHz ? 2500u : ScanOffset(4);
    if (inc && settings.frequencyChangeStep < 200000)
    {
        settings.frequencyChangeStep += diff;
    }
    else if (!inc && settings.frequencyChangeStep > diff)
    {
        settings.frequencyChangeStep -= diff;
    }
    SYSTEM_DelayMs(100);
    redrawScreen = true;
}

static void ToggleModulation()
{
    // Always leave listen mode before changing demod path.
    // This prevents carrying a stale "locked RX" state across modulation
    // changes (notably USB -> FM).
    ToggleRX(false);

    if (settings.modulationType < MODULATION_UKNOWN - 1)
    {
        settings.modulationType++;
    }
    else
    {
        settings.modulationType = MODULATION_FM;
    }
    RADIO_SetModulation(settings.modulationType);

    // Re-arm and calibrate for the new demodulation profile. AM, FM and USB
    // can have different RSSI/noise floors; preserving the manual scale here
    // clamps ordinary traces below the bottom axis (or draws a horizontal
    // wall) until the user adjusts it by hand.
    initialCalibrationPending = true;
    // The fixed listen (STILL) reopens on this level; RSSI_MAX_VALUE would
    // keep it silent until EXIT. The next sweep recalibrates it anyway.
    if (currentState == STILL)
    {
        // Reinitializing the sweep would switch the LNA to the first bin.
        SetScanFilter();
        SetF(fMeasure);
        rssiSmoothed = 0;
        redrawScreen = true;
        return;
    }
    settings.rssiTriggerLevel = RSSI_MAX_VALUE;

    RearmRuntimeState();
}

static void ToggleListeningBW()
{
    // MR sweep: start from the peak channel's bandwidth shown on screen.
    if (ShowPeakChannelRf() && !spectrumMrBwFixed)
        settings.listenBw = spectrumDisplayListenBw;
    spectrumMrBwFixed = true;
    if (settings.listenBw == BK4819_FILTER_BW_NARROWER)
    {
        settings.listenBw = BK4819_FILTER_BW_WIDE;
    }
    else
    {
        settings.listenBw++;
    }
    if (isListening)
    {
        SetListenFilter();
        ResetListenTolerance();
    }
    redrawScreen = true;
}

static void ToggleStepsCount()
{
    SetScanGeometry(settings.scanStepIndex,
                    (settings.stepsCount == STEPS_2048)
                        ? STEPS_16
                        : (StepsCount)(settings.stepsCount + 1));
    RearmRuntimeState();
}

static void FreqInput()
{
    // Tick() does not watch the carrier while typing: close the audio, and
    // restart the sweep as a normal release does, so EXIT does not reopen RX
    // on the old peak if the carrier ended meanwhile. (STILL measures its
    // frequency again every tick; the second PTT uses fMeasure.)
    ToggleRX(false);
    ResetPeak();
    newScanStart = true;
    // The editor is drawn from the whole buffer even before the first digit:
    // clear what an earlier entry (here or on the main screen) left in it.
    // At index 0 INPUTBOX_Append() fills it with 10 ('-') and KEY_INVALID adds
    // no digit (8 B smaller than a memset here).
    gInputBoxIndex = 0;
    INPUTBOX_Append(KEY_INVALID);
    SetState(FREQ_INPUT);
}

// Same entry as the main VFO screen: MHz.kHz with a fixed point, one more
// MHz digit from 1 GHz up, where the 1st digit 0 stays below 1 GHz and 2..9
// switch to 6 digits (INPUTBOX_FreqDigits). The frequency is the one shown at
// the top center (the listened one in STILL), not the sweep window start.
// Neither changes while the editor is open (only the SPECTRUM sweep and SetF
// write them).
static uint8_t FreqInputDigits(void)
{
    return INPUTBOX_FreqDigits(previousState == STILL ? fMeasure : spectrumDisplayFreq);
}

static bool IsBlacklisted(uint16_t idx)
{
    if (scanInfo.measurementsCount <= ARRAY_SIZE(rssiHistory))
        return rssiHistory[idx] == RSSI_MAX_VALUE;

    const uint8_t count = MIN(blacklistFreqsIdx, ARRAY_SIZE(blacklistFreqs));
    for (uint8_t i = 0; i < count; i++)
        if (blacklistFreqs[i] == idx)
            return true;
    return false;
}

static void Blacklist(void)
{
    if (!peak.f)
        return;
    const uint32_t n = scanInfo.measurementsCount;
    if (n <= ARRAY_SIZE(rssiHistory))
        rssiHistory[peak.i] = RSSI_MAX_VALUE;
    else
    {
        // Keep the last 15 individual exclusions for grouped columns.
        const unsigned capacity = ARRAY_SIZE(blacklistFreqs);
        blacklistFreqs[blacklistFreqsIdx % capacity] = peak.i;
        if (++blacklistFreqsIdx >= 2 * capacity)
            blacklistFreqsIdx -= capacity;

        // Invert floor(128*i/n). A column may have just one sample even
        // with n > 128. Clear it only when no neighbour can refresh it.
        const unsigned x = GetHistorySlot(peak.i);
        unsigned i = (x * n + 127) / 128;
        const unsigned end = ((x + 1) * n + 127) / 128;
        while (i < end && (IsBlacklisted(i) || !ValidRx(ScanFrequencyAt(i))))
            ++i;
        if (i == end)
            rssiHistory[x] = 0;
    }
    ResetPeak();
    RestoreSpectrumScanRf();
    ResetScanStats();
    redrawScreen = true;
}

// Draw things

// Integer square root (for sugar map non-linear compression)
static uint8_t iSqrt(uint16_t n)
{
    if (n == 0) return 0;
    uint16_t x = n;
    uint16_t y = (x + 1) >> 1;
    while (y < x) { x = y; y = (x + n / x) >> 1; }
    return (uint8_t)x;
}

static bool IsRssiHistoryInvalid(uint16_t rssi)
{
    // rssiHistory is cleared to 0 on (re)entry; treat it as "not measured yet"
    // so the renderer does not draw an artificial horizontal baseline.
    return rssi == 0 || rssi == RSSI_MAX_VALUE;
}

// A mild square-root compression (sugar map) is applied so that weak signals
// occupy more of the display height while strong peaks are not clipped.
uint8_t Rssi2PX(uint16_t rssi, uint8_t pxMin, uint8_t pxMax)
{
    const int DB_MIN = settings.dbMin;
    const int DB_MAX = settings.dbMax;
    const int DB_RANGE = DB_MAX - DB_MIN;

    const uint8_t PX_RANGE = pxMax - pxMin;

    int dbm = clamp(Rssi2DBm(rssi), DB_MIN, DB_MAX);

    // Linear 0..PX_RANGE position
    uint8_t linear = (uint8_t)(((dbm - DB_MIN) * PX_RANGE + DB_RANGE / 2) / DB_RANGE);

    // Square-root compression: sqrt(linear * PX_RANGE) rescaled to PX_RANGE
    uint8_t compressed = iSqrt((uint16_t)linear * PX_RANGE);

    // Blend 50/50 between linear and compressed for a subtle effect
    return ((uint16_t)linear + compressed) / 2 + pxMin;
}

uint8_t Rssi2Y(uint16_t rssi)
{
    // Reserve DrawingEndY for the bottom axis. Mapping the weakest value to
    // the preceding row keeps the crest visible instead of merging it with
    // the axis/ticks. The strongest one stops at DrawingTopY, below the text,
    // also with the scale top at its lowest (key 9).
    return SPECTRUM_GRAPH_BOTTOM_Y -
           Rssi2PX(rssi, 0, SPECTRUM_GRAPH_BOTTOM_Y - DrawingTopY);
}

// Nearest excluded sample owns its part of the curve, even if the
// adjacent sample is valid. Never interpolate across a missing column.
static uint16_t InterpolateRssi(uint8_t halfPixel, uint16_t pos256)
{
    const uint8_t i = pos256 >> 8;
    const uint8_t frac = pos256;
    const uint16_t a = rssiHistory[i];
    if (frac <= halfPixel)
        return a;
    const uint16_t b = rssiHistory[i + 1];
    if (256 - frac <= halfPixel)
        return b;
    if (IsRssiHistoryInvalid(a) || IsRssiHistoryInvalid(b))
        return frac < 128 ? a : b;
    return (a * (256 - frac) + b * frac) >> 8;
}

// Sentinel value in topY[] to mark a column that should not be drawn
// (blacklisted RSSI sample on both neighbours).
#define SPECTRUM_TOPY_SKIP 0xFF

// Half-step bridging helper: compute crestTop/crestBot for column x
// from a topY-like array.
static void CalcCrest(const uint8_t *yArr, uint8_t x,
                      uint8_t *crestTop, uint8_t *crestBot)
{
    uint8_t y0 = yArr[x];
    *crestTop = y0;
    *crestBot = y0;

    bool goBack = true;
    uint8_t n = 0;

    if (x > 0) {
        n = yArr[x - 1];
        goto Start;
    }

Back:
    goBack = false;

    if (x + 1 < 128) {
        n = yArr[x + 1];
        goto Start;
    }

    return;

Start:
    if (n != SPECTRUM_TOPY_SKIP && n <= SPECTRUM_GRAPH_BOTTOM_Y) {
        uint8_t mid = (y0 + n + 1) >> 1;
        if (mid < *crestTop) *crestTop = mid;
        if (mid > *crestBot) *crestBot = mid;
    }

    if (goBack)
        goto Back;
}

// Draw the spectrum curve (solid crest + checkerboard body) and the peak hold
// dotted trace.  Both use the same half-step bridging so the peak hold crest
// shape mirrors the live crest exactly, just rendered with a dotted pattern.
static void DrawSpectrumCurve(const uint8_t *topY)
{
    // Pass 1: update peakHoldY[] from topY[] before rendering so that the
    // bridging in Pass 2 already sees fully-updated neighbour values.
    for (uint8_t x = 0; x < 128; x++)
    {
        uint8_t y0 = topY[x];
        if (historyReplace || y0 == SPECTRUM_TOPY_SKIP || y0 > SPECTRUM_GRAPH_BOTTOM_Y) {
            peakHoldY[x] = PEAK_HOLD_INIT;
            continue;
        }

        uint8_t ph = peakHoldY[x];
        if (ph == PEAK_HOLD_INIT || y0 <= ph)
        {
            peakHoldY[x] = y0;
            peakHoldAge[x] = 0;
        }
        else if (peakHoldAge[x] < PEAK_HOLD_DELAY)
            peakHoldAge[x]++;
        else
            peakHoldY[x] = MIN(ph + 2, y0);
    }

    // Pass 2: draw live curve (solid) then peak hold (dotted).
    for (uint8_t x = 0; x < 128; x++)
    {
        // --- Live spectrum crest + body ---
        uint8_t y0 = topY[x];
        if (y0 != SPECTRUM_TOPY_SKIP && y0 <= SPECTRUM_GRAPH_BOTTOM_Y)
        {
            uint8_t crestTop, crestBot;
            CalcCrest(topY, x, &crestTop, &crestBot);

            // Solid crest contour.
            for (uint8_t y = crestTop; y <= crestBot; y++)
                PutPixel(x, y, true);

            // Checkerboard body below the crest.
            for (uint8_t y = crestBot + 1; y <= SPECTRUM_GRAPH_BOTTOM_Y; y++)
                if (((x + y) & 1) == 0)
                    PutPixel(x, y, true);
        }

        // --- Peak hold dotted crest ---
        uint8_t ph = peakHoldY[x];
        if (ph != PEAK_HOLD_INIT && ph <= SPECTRUM_GRAPH_BOTTOM_Y)
        {
            uint8_t phTop, phBot;
            CalcCrest(peakHoldY, x, &phTop, &phBot);

            // Dotted crest: checkerboard pattern over the full crest range.
            for (uint8_t y = phTop; y <= phBot; y++)
                if (((x + y) & 1) == 0)
                    PutPixel(x, y, true);
        }
    }
}

// Spatial smoothing: 3-bin moving average on topY for a cleaner curve.
// Only averages valid (non-SKIP) neighbours.
static void SmoothTopY(uint8_t *topY)
{
    uint8_t prev = topY[0];
    for (uint8_t x = 1; x < 127; x++)
    {
        uint8_t cur = topY[x];
        uint8_t next = topY[x + 1];
        if (cur == SPECTRUM_TOPY_SKIP) {
            prev = cur;
            continue;
        }
        uint16_t sum = cur;
        uint8_t n = 1;
        if (prev != SPECTRUM_TOPY_SKIP) { sum += prev; n++; }
        if (next != SPECTRUM_TOPY_SKIP) { sum += next; n++; }
        prev = cur;                       // save unsmoothed value for next iteration
        topY[x] = (sum + n / 2) / n;     // rounded average
    }
}

// Fill topY[0..127] by linear interpolation of `bars` RSSI samples across the
// 128 display columns. Invalid (blacklisted) samples become SPECTRUM_TOPY_SKIP.
static void BuildSpectrumTopY(uint8_t *topY, uint8_t bars)
{
    if (!bars)
    {
        memset(topY, SPECTRUM_TOPY_SKIP, 128);
        return;
    }

    // Q8 fixed-point sample position of column x: x*span/127, as
    // (x*129+1)*span >> 14 (no division; exact at both ends, within 2/256 of
    // a sample elsewhere, fits 32 bits). A truncated per-column step left
    // column 127 halfway between the last two samples and the curve off the
    // arrow's 127*i/(N-1).
    const uint32_t span256 = (uint32_t)(bars - 1) << 8;
    // Within half a pixel of a sample, use its full height at the arrow.
    // In Q8 this radius is ceil((bars - 1) * 128 / 127) = bars for 2..127.
    for (uint8_t x = 0; x < 128; x++)
    {
        uint16_t rssi = bars == 128 ? rssiHistory[x] :
            InterpolateRssi(bars, (uint16_t)(((x * 129u + 1u) * span256) >> 14));
        topY[x] = IsRssiHistoryInvalid(rssi) ? SPECTRUM_TOPY_SKIP : Rssi2Y(rssi);
    }
}

static void BuildCurrentSpectrumTopY(uint8_t *topY)
{
    BuildSpectrumTopY(topY, MIN(scanInfo.measurementsCount, 128u));
    // Skip cosmetic smoothing in manual mode so the rendered curve matches
    // the raw RSSI used by the squelch detector — narrow peaks must visibly
    // cross the trigger line when the radio opens the squelch.
    if (!manualSetFlag)
        SmoothTopY(topY);
}

// Bulb of the fixed SIDE2 light (same icons as F+8), next to the battery.
static void DrawBacklightIcon()
{
    if (gBackLight)
        memcpy(gStatusLine + 107,
               gEeprom.BACKLIGHT_TIME == 0 ? gFontLightOff : gFontLight,
               sizeof(gFontLight));
}

static void DrawStatus()
{
    if (manualSetFlag)
    {
        char curStr[6];
        char trigStr[6];

        if (IsRssiHistoryInvalid(scanInfo.rssi))
            sprintf(curStr, "--");
        else
            sprintf(curStr, "%d", Rssi2DBm(scanInfo.rssi));

        if (monitorMode || settings.rssiTriggerLevel == RSSI_MAX_VALUE)
            sprintf(trigStr, "--");
        else
            sprintf(trigStr, "%d", Rssi2DBm(settings.rssiTriggerLevel));

        sprintf(String, "M%s/%s", curStr, trigStr);
    }
    else
    {
        // In AUTO, keep mode/profile display only (no current/trigger pair).
        sprintf(String, "A:%s %c", autoSensitivityLabel[autoSensitivity],
                scanForward ? '>' : '<');
    }
    
    GUI_DisplaySmallest(String, 0, 1, true, true);

    if (spectrumChannelMode && spectrumDisplayName[0])
        UI_PrintStringSmallBufferNormal(spectrumDisplayName, gStatusLine + 43);
    DrawBacklightIcon();

    BOARD_ADC_GetBatteryInfo(&gBatteryVoltages[gBatteryCheckCounter++ % 4],
                             &gBatteryCurrent);

    uint16_t voltage = (gBatteryVoltages[0] + gBatteryVoltages[1] +
                        gBatteryVoltages[2] + gBatteryVoltages[3]) /
                       4 * 760 / gBatteryCalibration[3];

    unsigned perc = BATTERY_VoltsToPercent(voltage);

    // sprintf(String, "%d %d", voltage, perc);
    // GUI_DisplaySmallest(String, 48, 1, true, true);

    gStatusLine[116] = 0b00011100;
    gStatusLine[117] = 0b00111110;
    for (int i = 118; i <= 126; i++)
    {
        gStatusLine[i] = 0b00100010;
    }

    for (unsigned i = 127; i >= 118; i--)
    {
        if (127 - i <= (perc + 5) * 9 / 100)
        {
            gStatusLine[i] = 0b00111110;
        }
    }
}

#ifdef ENABLE_FEAT_F4HWN_SPECTRUM
static void ShowChannelName(uint32_t f)
{
    static uint32_t channelF = 0;
    static char channelName[12]; 

    // Channel name starts at x=43 (fixed), leaving room for the dBm
    // string on the left (max ~40 px) and battery indicator at x=116.
    // Clear first so a shorter name doesn't leave stale pixels.
    memset(&gStatusLine[43], 0, 116 - 43);

    if (isListening)
    {
        if (f != channelF) {
            channelF = f;
            unsigned int i;
            channelName[0] = 0;
            for (i = 0; IS_MR_CHANNEL(i); i++)
            {
                if (RADIO_CheckValidChannel(i, false, 0))
                {
                    if (SETTINGS_FetchChannelFrequency(i) == channelF)
                    {
                        SETTINGS_FetchChannelName(channelName, i);
                        break;
                    }
                }
            }
        }
        if (channelName[0] != 0) {
            UI_PrintStringSmallBufferNormal(channelName, gStatusLine + 43);
        }
    }
    DrawBacklightIcon();

    ST7565_BlitStatusLine();
}
#endif

static int FormatFrequency(uint32_t freq, char *buffer) {
    return sprintf(buffer, "%u.%05u", freq / 100000, freq % 100000);
}

// The key 5 editor draws the screen it was opened from (SPECTRUM or STILL)
// with the typed digits in the top-center frequency field.
static State ShownState(void)
{
    return currentState == FREQ_INPUT ? previousState : currentState;
}

static void DrawF(uint32_t f)
{
    if (currentState == FREQ_INPUT)
    {
        // Same MHz.kHz entry as the main VFO screen: ---.--- / ----.---
        const bool giga = FreqInputDigits() == 7;
        const char *ascii = INPUTBOX_GetAscii();
        sprintf(String, "%.*s.%.3s", 3 + giga, ascii, ascii + 3 + giga);
    }
    else
        FormatFrequency(f, String);
    UI_PrintStringSmallNormal(String, 43, 43, 0);

    const bool peakRf = ShowPeakChannelRf();
    sprintf(String, "%3s", gModulationStr[peakRf ? spectrumDisplayModulation
                                                 : settings.modulationType]);
    GUI_DisplaySmallest(String, 116, 1, false, true);
    sprintf(String, "%4sk", bwOptions[peakRf && !spectrumMrBwFixed
                                          ? spectrumDisplayListenBw
                                          : settings.listenBw]);
    GUI_DisplaySmallest(String, 108, 7, false, true);

#ifdef ENABLE_FEAT_F4HWN_SPECTRUM
    if (!spectrumChannelMode)
        ShowChannelName(f);
#endif
}

static void DrawNums()
{

    if (ShownState() == SPECTRUM)
    {
        if (spectrumChannelMode)
        {
            char *p = UI_MAIN_FormatScanListName(String, spectrumList);
            sprintf(p, " %u", scanInfo.measurementsCount);
            GUI_DisplaySmallest(String, 0, 1, false, true);
        }
        else
        {
            sprintf(String, "%ux", scanInfo.sampleCount);
            GUI_DisplaySmallest(String, 0, 1, false, true);
            sprintf(String, "%u.%02uk", GetScanStep() / 100, GetScanStep() % 100);
            GUI_DisplaySmallest(String, 0, 7, false, true);
        }

    }

    if (spectrumChannelMode)
    {
        // First/last position inside the swept list, not the MR channel number.
        GUI_DisplaySmallest("M:1", 0, 49, false, true);
        const int len = sprintf(String, "M:%u", spectrumChannelCount);
        GUI_DisplaySmallest(String, 128 - len * 4, 49, false, true);
        return;
    }

    if (IsCenterMode())
    {
        const uint32_t currentFreq = windowStart + GetBW() / 2;
        sprintf(String, "%u.%05u \x7F%u.%02uk", currentFreq / 100000,
                currentFreq % 100000, settings.frequencyChangeStep / 100,
                settings.frequencyChangeStep % 100);
        GUI_DisplaySmallest(String, 36, 49, false, true);
    }
    else
    {
        FormatFrequency(windowStart, String);
        GUI_DisplaySmallest(String, 0, 49, false, true);

#ifdef ENABLE_SCAN_RANGES
        if (gScanRangeStart)
        {
            // Scan-range mode: UP/DOWN are blocked, frequencyChangeStep is unused.
            // Show the visible bandwidth instead, which is meaningful here.
            uint32_t bw = rangeStop - windowStart;
            sprintf(String, "%u.%02uk", bw / 100, bw % 100);
        }
        else
#endif
        {
            sprintf(String, "\x7F%u.%02uk", settings.frequencyChangeStep / 100,
                    settings.frequencyChangeStep % 100);
        }
        // Leave room for both an 11-character span and a 1 GHz endpoint.
        GUI_DisplaySmallest(String, 64 - 2 * strlen(String), 49, false, true);

        // Right-aligned (x 93 for 9 chars): 1000 MHz and up no longer lose
        // the last digit past the screen edge.
        GUI_DisplaySmallest(String, 129 - 4 * FormatFrequency(GetFEnd(), String),
                            49, false, true);
    }
}

static bool SpectrumColumnAtOrAboveY(const uint8_t *topY, uint8_t x, uint8_t y)
{
    int8_t start = (x > 0) ? -1 : 0;
    int8_t end = (x < 127) ? 1 : 0;

    for (int8_t dx = start; dx <= end; dx++)
    {
        uint8_t n = x + dx;
        if (topY[n] != SPECTRUM_TOPY_SKIP && topY[n] <= y + 1)
            return true;
        if (peakHoldY[n] != PEAK_HOLD_INIT && peakHoldY[n] <= y + 1)
            return true;
    }

    return false;
}

// Not while the trigger is above the scale top (key 9) or not calibrated yet
// (RSSI_MAX_VALUE): signals would seem to reach the line without opening RX.
static bool IsTriggerLineShown(void)
{
    return !monitorMode && settings.rssiTriggerLevel <= dbm2rssi(settings.dbMax);
}

static void DrawRssiTriggerLevel(const uint8_t *topY)
{
    if (!IsTriggerLineShown())
        return;
    uint8_t y = Rssi2Y(GetOpenLevel());
    for (uint8_t x = 0; x < 128; x += 2)
    {
        if (SpectrumColumnAtOrAboveY(topY, x, y))
            continue;
        if (gFrameBuffer[y / 8][x] & (1 << (y % 8)))
            continue;
        PutPixel(x, y, true);
    }
}

static void DrawTicks()
{
    if (spectrumChannelMode)
    {
        for (uint8_t x = 0; x < 128; x += 8)
            gFrameBuffer[5][x] |= 0b00000011;
        gFrameBuffer[5][0] = 0xff;
        gFrameBuffer[5][127] = 0xff;
        return;
    }
    uint32_t f = windowStart;
    // Tick spacing uses the nominal width, one interval per bin.
    uint32_t span = GetBW();
#ifdef ENABLE_SCAN_RANGES
    if (gScanRangeStart)
        span = rangeStop - windowStart;
#endif
    uint32_t step = span / 128;
    const uint16_t sampleCount = scanInfo.measurementsCount;

    // At 512+ samples the frequency-per-pixel interval is large enough that
    // the old modulo tests turn almost every LCD column into a tall tick. Use
    // an increasingly sparse, screen-relative ruler instead: 32 ticks at
    // 512x, 16 at 1024x and 8 at 2048x.  16x..256x retain the original look.
    if (sampleCount >= 512u)
    {
        // 16-bit: a scan range can exceed 32768 samples, where an 8-bit
        // stride would wrap to 0 (endless loop) or skip the 128 limit.
        const uint16_t sparseStride = sampleCount / 128u;
        for (uint16_t i = 0; i < 128u; i += sparseStride)
        {
            uint8_t barValue = 0b00000001;
            if ((i & 31u) == 0u)
                barValue = 0b00000111;
            else if ((i & 15u) == 0u)
                barValue = 0b00000011;
            gFrameBuffer[5][i] |= barValue;
        }
    }
    else
    {
        const uint8_t pixelStride = sampleCount >= 128u
                                        ? 1u
                                        : (uint8_t)(128u / sampleCount);
        for (uint8_t i = 0; i < 128; i += pixelStride)
        {
            // Avoid 32-bit overflow in span * i for wide ranges (>33.82 MHz)
            // with <512 samples; bit-exact to (uint64_t)span * i / 128.
            f = windowStart + step * i + (((span & 127u) * i) >> 7);
            uint8_t barValue = 0b00000001;
            (f % 10000) < step && (barValue |= 0b00000010);
            (f % 50000) < step && (barValue |= 0b00000100);
            (f % 100000) < step && (barValue |= 0b00011000);

            gFrameBuffer[5][i] |= barValue;
        }
    }

    // center
    if (IsCenterMode())
    {
        memset(gFrameBuffer[5] + 62, 0x80, 5);
        gFrameBuffer[5][64] = 0xff;
    }
    else
    {
        memset(gFrameBuffer[5] + 1, 0x80, 3);
        memset(gFrameBuffer[5] + 124, 0x80, 3);

        gFrameBuffer[5][0] = 0xff;
        gFrameBuffer[5][127] = 0xff;
    }
}

static void DrawArrow(uint8_t x)
{
    // Sparse ticks use bits 0..2. OR the arrow into bits 3..6 so the
    // full-height end and center markers remain intact.
    for (signed i = -2; i <= 2; ++i)
    {
        signed v = x + i;
        if ((unsigned)v < LCD_WIDTH)
        {
            gFrameBuffer[5][v] |= (0b01111000 << my_abs(i)) & 0b01111000;
        }
    }
}

// noinline: inlined into its 2 callers it costs 16 B more (measured).
__attribute__((noinline)) static bool GetDirection(KEY_Code_t key) {
    return (key == KEY_UP) ? gEeprom.SET_NAV : !gEeprom.SET_NAV;
}

// Short MENU on the graph: sweep the memory channels or the VFO window. Local
// to Spectrum, nothing is saved: EXIT returns to the VFO/channel it was opened
// from (initialFreq), the second PTT lands in the mode in use.
static void ToggleSpectrumMode(void)
{
#ifdef ENABLE_SCAN_RANGES
    if (gScanRangeStart)
        return;
#endif
    if (!spectrumChannelMode)
    {
        LoadSpectrumChannels();
        if (!spectrumChannelCount)
            return;
    }

    ToggleRX(false);
    spectrumChannelMode = !spectrumChannelMode;
    ConfigureSweep();
    if (spectrumChannelMode)
    {
        // Each channel starts with its own bandwidth, as on entry (F+5).
        spectrumMrBwFixed = false;
        spectrumDisplayChannel = 0xFFFF;
        CacheSpectrumChannel(SpectrumChannelOrdinal(gTxVfo->CHANNEL_SAVE));
        RestoreSpectrumScanRf();
    }
    else
    {
        // Keep the frequency, modulation and bandwidth shown at the top.
        settings.modulationType = spectrumDisplayModulation;
        if (!spectrumMrBwFixed)
            settings.listenBw = spectrumDisplayListenBw;
        RADIO_SetModulation(settings.modulationType);
        CenterVfoScanWindowOn(spectrumDisplayFreq);
    }
    // Other frequencies: calibrate scale and trigger from the first sweep, as
    // on entry. Exclusions are stored by position: drop them with the mode.
    initialCalibrationPending = true;
    RearmRuntimeState();
}

// Returns true if the key was handled (stop state-specific processing).
static bool OnKeyDownCommon(uint8_t key) {
    bool isTrue = (key == KEY_3 || key == KEY_STAR);

    switch (key)
    {
    case KEY_3:
    case KEY_9:
        if (manualSetFlag)
            UpdateDbMax(isTrue);
        else
            UpdateAutoSensitivity(isTrue);
        return true;
    case KEY_STAR:
    case KEY_F:
        UpdateRssiTriggerLevel(isTrue);
        return true;
    case KEY_0:
        if (!spectrumChannelMode)
            ToggleModulation();
        return true;
    case KEY_6:
        // In MR too the choice stays for every channel until the Spectrum
        // closes or is reset (long MENU), as in VFO.
        ToggleListeningBW();
        return true;
    case KEY_SIDE2:
        // Same 3-step cycle as F+8: always on, always off, back to BLTime.
        ACTION_BackLightOnDemand();
        redrawStatus = true;
        return true;
    }
    return false;
}

static void OnKeyDown(uint8_t key) {
    bool isTrue = (key == KEY_1 || key == KEY_2);

    switch (key)
    {
    case KEY_1:
    case KEY_7:
        if (!spectrumChannelMode)
            UpdateScanStep(isTrue);
        break;
    case KEY_2:
    case KEY_8:
        if (!spectrumChannelMode)
            UpdateFreqChangeStep(isTrue);
        break;
    case KEY_UP:
    case KEY_DOWN:
        // Receiving (green LED on) or MR: stop RX and restart the sweep in
        // the requested direction. An MR reception seeks the next channel
        // with a signal that way (ResumeSweepInDirection); a seek still
        // looking ignores the key, so a held key goes signal to signal.
        if (isListening || spectrumChannelMode) {
            if (isListening || !scanInfo.seekSkip)
                ResumeSweepInDirection(GetDirection(key));
            break;
        }
#ifdef ENABLE_SCAN_RANGES
        if (!gScanRangeStart) {
#endif
        UpdateCurrentFreq(GetDirection(key));
#ifdef ENABLE_SCAN_RANGES
        }
#endif
        break;
    case KEY_SIDE1:
        Blacklist();
        break;
    case KEY_5:
        if (IsVfoSweep())
            FreqInput();
        break;
    case KEY_4:
        if (spectrumChannelMode)
        {
            // ALL -> each list with channels -> OFF (every channel) -> ALL.
            // Local to Spectrum: the memory scan list (ScList) is untouched.
            // RADIO_CheckValidList() wants a channel tagged with exactly
            // this list (ALL-tagged ones would fill every list); the fill
            // skips a list whose sweep would still be empty.
            do
                spectrumList = spectrumList > MR_CHANNELS_LIST ? 1
                             : spectrumList == 0 ? MR_CHANNELS_LIST + 1
                             : (spectrumList + 1) % (MR_CHANNELS_LIST + 1);
            while (spectrumList - 1u < MR_CHANNELS_LIST &&
                   !(RADIO_CheckValidList(spectrumList) && FillSpectrumChannels()));
            LoadSpectrumChannels();
            spectrumDisplayChannel = 0xFFFF;
            CacheSpectrumChannel(0);
            ConfigureSweep();
            // Leaving a reception: back to the sweep modulation/bandwidth.
            RestoreSpectrumScanRf();
            // New list, maybe another band: calibrate scale and trigger
            // from its first sweep, as on entry (F+5).
            initialCalibrationPending = true;
            RearmRuntimeState();
            break;
        }
#ifdef ENABLE_SCAN_RANGES
        if (!gScanRangeStart)
#endif
            ToggleStepsCount();
        break;
    case KEY_PTT:
        // No peak yet (right after a reception ends, after SIDE1 or a sweep
        // restart): peak.f 0 would tune the listen to 0 Hz.
        if (peak.f == 0)
            break;
        SetState(STILL);
        peakPttArmed = false;
        TuneToPeak();
        // In MR that leaves the channel's listen filter on. Until RX opens,
        // measure on the sweep filter, which set the trigger: a wider one
        // reads more noise.
        if (!isListening)
            SetScanFilter();
        break;
    case KEY_MENU:
        // Short MENU (on release); long MENU resets.
        ToggleSpectrumMode();
        break;
    case KEY_EXIT:
        // The switch can change during the 20 ms keypad debounce.
        if (GPIO_IsPttPressed())
            break;
        ToggleRX(false);
        SetF(RxWindowStart(initialFreq, 0, 0));
        RestoreRegisters();
        isInitialized = false;
        break;
    default:
        break;
    }
}

// Missing digits are zeros (145 = 145.000 MHz), as on the main VFO screen.
static void ApplyFreqInput(void)
{
    uint32_t f = 0;
    for (uint8_t i = 0; i < FreqInputDigits(); i++)
        f = f * 10 + (i < gInputBoxIndex ? (uint8_t)gInputBox[i] : 0);
    f *= 100;
    gInputBoxIndex = 0;
    SetState(previousState);
    if (currentState == SPECTRUM)
    {
        CenterVfoScanWindowOn(f);
        // New frequency, maybe another band: calibrate scale and trigger
        // from its first sweep, as on entry (F+5) and on key 4 in MR.
        initialCalibrationPending = true;
        RearmRuntimeState();
    }
    else
    {
        // Listen only: the sweep window stays (a scan range too), and the
        // second PTT takes this frequency, as after UP/DOWN.
        SetF(RxWindowStart(f, 0, 0));
    }
}

static void OnKeyDownFreqInput(KEY_Code_t key)
{
    switch (key)
    {
    case KEY_0...KEY_9:
        INPUTBOX_Append(key);
        if (gInputBoxIndex >= FreqInputDigits())
            ApplyFreqInput();
        break;
    case KEY_MENU:
        if (gInputBoxIndex)
            ApplyFreqInput();
        break;
    case KEY_EXIT:
        if (gInputBoxIndex == 0)
        {
            SetState(previousState);
            break;
        }
        gInputBox[--gInputBoxIndex] = 10;
        break;
    default:
        break;
    }
    redrawScreen = true;
}

static void OnKeyDownStill(KEY_Code_t key) {
    switch (key)
    {
    case KEY_UP:
    case KEY_DOWN:
        if (menuState) {
            SetRegMenuValue(menuState, GetDirection(key));
            break;
        }
        UpdateCurrentFreqStill(GetDirection(key));
        break;
    case KEY_5:
        if (!spectrumChannelMode)
            FreqInput();
        break;
    case KEY_SIDE1:
        monitorMode = !monitorMode;
        if (!monitorMode)
        {
            ResetListenTolerance();
            if (listenT > LISTEN_SAMPLE_TICKS)
                listenT = LISTEN_SAMPLE_TICKS;
        }
        break;
    case KEY_PTT:
        if (peakPttArmed)
            peakExitPending = true;
        break;
    case KEY_MENU:
        menuState = (menuState == ARRAY_SIZE(registerSpecs) - 1) ? 1 : menuState + 1;
        redrawScreen = true;
        break;
    case KEY_EXIT:
        if (!menuState)
        {
            SetState(SPECTRUM);
            lockAGC = false;
            monitorMode = false;
            RestoreSpectrumScanRf();
            RelaunchScan();
            break;
        }
        menuState = 0;
        redrawScreen = true;
        break;
    default:
        break;
    }
}

static void RenderStatus()
{
    UI_StatusClear();
    DrawStatus();
    ST7565_BlitStatusLine();
}

static void RenderSpectrum()
{
    uint16_t steps = scanInfo.measurementsCount;
    const uint16_t displayIndex = spectrumChannelMode ? spectrumDisplayOrdinal : peak.i;
    uint8_t arrowX = steps > 128 ? GetHistorySlot(displayIndex) :
                     steps > 1 ? (127u * displayIndex + (steps - 1) / 2) / (steps - 1) : 0;
    uint8_t topY[128];

    BuildCurrentSpectrumTopY(topY);
    DrawTicks();
    DrawArrow(arrowX);
    DrawSpectrumCurve(topY);
    DrawF(spectrumDisplayFreq);
    DrawNums();
    DrawRssiTriggerLevel(topY);
}

static void RenderStill()
{
    DrawF(fMeasure);

    const uint8_t METER_PAD_LEFT = 3;

    memset(&gFrameBuffer[2][METER_PAD_LEFT], 0b00010000, 121);

    for (int i = 0; i < 121; i += 5)
    {
        gFrameBuffer[2][i + METER_PAD_LEFT] = 0b00110000;
    }

    for (int i = 0; i < 121; i += 10)
    {
        gFrameBuffer[2][i + METER_PAD_LEFT] = 0b01110000;
    }

    uint8_t x = Rssi2PX(rssiSmoothed, 0, 121);
    for (int i = 0; i < x; ++i)
    {
        if (i % 5)
        {
            gFrameBuffer[2][i + METER_PAD_LEFT] |= 0b00000111;
        }
    }

    int dbm = Rssi2DBm(rssiSmoothed);
    uint8_t s = DBm2S(dbm);
    sprintf(String, "S: %u", s);
    GUI_DisplaySmallest(String, 4, 25, false, true);
    sprintf(String, "%d dBm", dbm);
    GUI_DisplaySmallest(String, 28, 25, false, true);

    if (IsTriggerLineShown())
    {
        uint8_t x = Rssi2PX(GetOpenLevel(), 0, 121);
        gFrameBuffer[2][METER_PAD_LEFT + x] = 0b11111111;
    }

    const uint8_t PAD_LEFT = 4;
    const uint8_t CELL_WIDTH = 30;
    uint8_t offset = PAD_LEFT;
    uint8_t row = 4;

    for (int i = 0, idx = 1; idx <= 3; ++i, ++idx)
    {
        if (idx == 4)
        {
            row += 2;
            i = 0;
        }
        offset = PAD_LEFT + i * CELL_WIDTH;
        if (menuState == idx)
        {
            for (int j = 0; j < CELL_WIDTH; ++j)
            {
                gFrameBuffer[row][j + offset] = 0xFF;
                gFrameBuffer[row + 1][j + offset] = 0xFF;
            }
        }
        GUI_DisplaySmallest(registerSpecs[idx].name, offset + 2, row * 8 + 2, false,
                            menuState != idx);

#ifdef ENABLE_FEAT_F4HWN_SPECTRUM
        sprintf(String, "%ddB", regOptions[idx].options[GetRegMenuValue(idx)]);

        /*
        if(idx == 1)
        {
            sprintf(String, "%ddB", LNAsOptions[GetRegMenuValue(idx)]);
        }
        else if(idx == 2)
        {
            sprintf(String, "%ddB", LNAOptions[GetRegMenuValue(idx)]);
        }
        else if(idx == 3)
        {
            sprintf(String, "%ddB", VGAOptions[GetRegMenuValue(idx)]);
        }
        else if(idx == 4)
        {
            sprintf(String, "%skHz", BPFOptions[(GetRegMenuValue(idx) / 0x2aaa)]);
        }
        */
#else
        sprintf(String, "%u", GetRegMenuValue(idx));
#endif
        GUI_DisplaySmallest(String, offset + 2, (row + 1) * 8 + 1, false,
                            menuState != idx);
    }
}

static void Render()
{
    UI_DisplayClear();

    // The key 5 editor keeps the graph (or the listening screen) behind it,
    // frozen while typing: Tick() neither sweeps nor measures in FREQ_INPUT.
    if (ShownState() == STILL)
        RenderStill();
    else
        RenderSpectrum();

    // Display blit is done incrementally (one page per tick) — see Tick().
}

static void HandleUserInput(void)
{
    kbd.prev = kbd.current;
    // PTT has its own pin. A matrix key must never hide a held PTT, even
    // EXIT. Confirm both releases after the usual debounce interval.
    kbd.current = KEYBOARD_Poll();
    if (GPIO_IsPttPressed())
        kbd.current = KEY_PTT;
    else if (currentState == STILL && kbd.prev == KEY_PTT)
    {
        SYSTEM_DelayMs(20);
        if (GPIO_IsPttPressed())
        {
            kbd.current = KEY_PTT;
            return;
        }
        if (peakExitPending)
        {
            ExitToSpectrumPeak();
            return;
        }
        peakPttArmed = true;
    }

    // Short MENU on release. Long MENU sets the same repeat inhibit (17)
    // as a screen change, so it cannot fire again or also count as short.
    if (currentState == SPECTRUM && kbd.prev == KEY_MENU &&
        kbd.current == KEY_INVALID && kbd.counter >= 3 && kbd.counter < 16)
        OnKeyDown(KEY_MENU);

    if (kbd.current != KEY_INVALID && kbd.current == kbd.prev)
    {
        if (kbd.counter < 16)
            kbd.counter++;
        else if (kbd.counter == 16)
            kbd.counter -= 3;
        SYSTEM_DelayMs(20);
    }
    else
    {
        kbd.counter = 0;
    }

    if (kbd.counter == 3 || kbd.counter == 16)
    {
        // Keys restart BLTime; EXIT on a dark screen only lights it, as on
        // the main screen. A fixed SIDE2 light (BLTime 0/61) is respected.
        if (kbd.current == KEY_EXIT)
        {
            kbd.counter = 17;
            if (!BACKLIGHT_IsOn() && gEeprom.BACKLIGHT_TIME > 0)
            {
                BACKLIGHT_TurnOn();
                return;
            }
        }
        BACKLIGHT_TurnOn();

        if (currentState == SPECTRUM && kbd.current == KEY_MENU)
        {
            if (kbd.counter == 16)
            {
                kbd.counter = 17;
                ResetSpectrumToDefaults();
            }
            return;
        }

        if (currentState == FREQ_INPUT)
        {
            // No key repeat in the editor, as on the main VFO screen.
            OnKeyDownFreqInput(kbd.current);
            kbd.counter = 17;
        }

        else if (!OnKeyDownCommon(kbd.current)) {
            if (currentState == SPECTRUM)
                OnKeyDown(kbd.current);
            else if (currentState == STILL)
                OnKeyDownStill(kbd.current);
        }
    }
}

static void BlitNextPage(void)
{
    ST7565_BlitLine(renderPage);
    if (++renderPage >= FRAME_LINES)
        renderPage = 0;
}

// Returns false when the position is left out: skipped by a seek, excluded
// with SIDE1 or outside the RX bands.
static bool Scan(void)
{
    if (scanInfo.i + 1 == scanInfo.seekSkip || IsBlacklisted(scanInfo.i) || !ValidRx(scanInfo.f))
        return false;

    SetFScan(scanInfo.f);

    // One read per position. To calibrate a short list or range, average
    // several: a trigger set from 2 or 3 reads could end up near the noise.
    // The limit per position ends the loop even with sampleCount 0, if CHIRP
    // turns 350 En on during a sweep inside the gap.
    uint32_t sum = 0, reads = 0;
    do
    {
        // Use the tick's LCD transfer for settling instead of adding a
        // delay at every frequency.
        BlitNextPage();
        sum += GetRssi();
        ++reads;
    } while (initialCalibrationPending && !IsVfoSweep() && reads < CALIBRATION_READS &&
             reads * scanInfo.sampleCount < CALIBRATION_READS);
    scanInfo.rssi = sum / reads;
    SetRssiHistory(scanInfo.i, scanInfo.rssi);
    UpdateScanInfo();
    return true;
}

// Retune on the scan filter with RX still muted. Leave the sweep cursor at
// the end of this pass until a candidate actually qualifies.
static bool ConfirmPeak(uint16_t index)
{
    SetF(ScanFrequencyAt(index));
    SYSTICK_DelayUs(CONFIRM_US);
    const uint16_t rssi = GetRssi();
    if (rssi < GetOpenLevel())
        return false;

    scanInfo.rssiMax = rssi;
    scanInfo.iPeak = index;
    scanInfo.fPeak = fMeasure;
    return true;
}

static void NextScanStep()
{
    ++peak.t;
    scanInfo.i += scanForward ? 1 : -1;
    scanInfo.f = ScanFrequencyAt(scanInfo.i);
}

#if SPECTRUM_INTERLACE_LARGE_SWEEPS
static bool UseInterlacedSweep()
{
    return interlaceStride > 1;
}

static bool NextScanStepInterlaced()
{
    uint32_t next = scanInfo.i + interlaceStride;
    if (next >= scanInfo.measurementsCount)
    {
        if (++interlacePhase == interlaceStride)
            return true;
        next = interlacePhase;
    }
    scanInfo.i = next;
    scanInfo.f = ScanFrequencyAt(scanInfo.i);
    return false;
}
#endif

static void CalibrateSweep(void)
{
    if (sweepStats.count)
    {
        const uint16_t noise = NoiseEstimate(&sweepStats);
        // Leave room below the weakest bin, especially across MR bands.
        const int noiseDbm = Rssi2DBm(noise);
        const int floorDbm = MIN(noiseDbm - 5, Rssi2DBm(scanInfo.rssiMin) - 3);
        settings.dbMin = MIN(floorDbm, 0);
        settings.dbMax = MIN(noiseDbm + 45, 10);

        // A list or range can mix bands, and the mean could leave the noise
        // of the noisiest one over the line. Start from that band instead.
        // A band over the line even at the highest margin counts as signals.
        // They never all are: the mean comes from the same reads.
        const uint16_t highest = noise + TRIGGER_MARGIN_MAX_RSSI;
        uint16_t base = 0;
        for (uint32_t i = 0; i < BAND_N_ELEM; ++i)
        {
            // VFO takes the mean of its window for every band.
            bandNoise[i] = IsVfoSweep() ? noise : NoiseEstimate(&bandStats[i]);
            if (bandNoise[i] > base && bandNoise[i] < highest + LISTEN_OPEN_HYST_RSSI)
                base = bandNoise[i];
        }
        // Keep the margin even if the noise saturates the display scale.
        settings.rssiTriggerLevel = MIN(base + TRIGGER_MARGIN_RSSI, highest);
    }
    initialCalibrationPending = false;
    preventKeypress = false;
    RequestRedraw();
}

static void FinalizeCompletedSweep()
{
    // Auto-adjust dbMax unless the user has overridden it manually.
    if (manualDbMaxTimer > 0) {
        if (--manualDbMaxTimer == 0)
            redrawStatus = true;
    } else if (!manualSetFlag) {
        int newMax = Rssi2DBm(scanInfo.rssiMax) + 5;
        int dbMin = settings.dbMin + 10;
        if (newMax < dbMin)
            newMax = dbMin;
        if (newMax > 10)
            newMax = 10;
        settings.dbMax = newMax;
    }

    // Next full sweep starts from the opposite side to avoid directional bias.
    scanStartFromLeft = !scanStartFromLeft;
    newScanStart = true;
}

static void UpdateScan()
{
    const bool measured = Scan();

#if SPECTRUM_INTERLACE_LARGE_SWEEPS
    // Interlaced: the end of each phase decides like a half-sweep end.
    const bool interlaced = UseInterlacedSweep();
#else
    const bool interlaced = false;
    const uint16_t interlaceStride = 1;
    const uint16_t interlacePhase = 0;
#endif
    // MR seek: the first channel over the open level, confirmed on the spot
    // (sweep max, iPeak/fPeak), ends the half-sweep and opens below. If its
    // signal is gone the seek goes on. A channel left out keeps the previous
    // read, so only a fresh one counts. A seek never runs interlaced.
    // The pass is partial (maybe this channel alone): a count of 0 keeps
    // scale and trigger as they were, so the open test below runs on the
    // level that stopped the seek.
    const bool seekHit = scanInfo.seekSkip && measured &&
                         scanInfo.rssi >= GetOpenLevel() && ConfirmPeak(scanInfo.i);
    bool atEnd = interlaced
        ? (scanInfo.i + interlaceStride >= scanInfo.measurementsCount)
        : (seekHit && (sweepStats.count = 0, true)) ||
          (scanForward ? (scanInfo.i >= scanInfo.measurementsCount - 1)
                       : (scanInfo.i == 0));

    if (atEnd)
    {
        // End of half-sweep: unlock keypad; Render() fires on its own timer.
        preventKeypress = initialCalibrationPending;
        historyReplace = false;

        // Calibrate before any position is read twice: only the strongest
        // read is left out of the mean, and a signal on the air would count
        // again on the way back. In interlaced phases, VFO and A-B need
        // enough reads (the 350 MHz gap can empty a phase). MR needs every
        // channel, or a band could be missing.
        if (initialCalibrationPending &&
            (interlacePhase + 1 >= interlaceStride ||
             (!spectrumChannelMode && sweepStats.count >= CALIBRATION_READS)))
            CalibrateSweep();
        UpdateCompletedSweepScale();
        // A retained display peak may belong to an earlier pass. Only a
        // measurement from this half-sweep/phase can open the receiver.
        if (!initialCalibrationPending && scanInfo.rssiMax >= GetOpenLevel() &&
            (seekHit || ConfirmPeak(scanInfo.iPeak) ||
             (scanInfo.rssiSecond >= GetOpenLevel() &&
              ConfirmPeak(scanInfo.iSecond))))
        {
            UpdatePeakInfoForce();
            // Already on the peak. MR still needs the channel's modulation
            // and bandwidth, before the audio opens.
            if (spectrumChannelMode)
                TuneToPeak();
            else
                SelectPeakPosition();
            ToggleRX(true);
            return;
        }
        UpdatePeakInfo();
        if (!initialCalibrationPending)
        {
            scanInfo.rssiMax = 0;
            scanInfo.rssiSecond = 0;
        }
    }

#if SPECTRUM_INTERLACE_LARGE_SWEEPS
    if (interlaced)
    {
        // Inside a phase the next step never ends the pass.
        ++peak.t;
        if (NextScanStepInterlaced())
            FinalizeCompletedSweep();
        return;
    }
#endif

    if (!atEnd)
    {
        NextScanStep();
        return;
    }

    if (scanReturnPending)
    {
        // Finish the opposite half-sweep before finalizing this cycle.
        scanReturnPending = false;
        // A seek wraps: same direction from the opposite edge, past the
        // skipped channel to the far edge, where the cycle ends.
        if (scanInfo.seekSkip)
            scanInfo.i = scanForward ? (uint16_t)-1 : scanInfo.measurementsCount;
        else
            scanForward = !scanForward;
        NextScanStep();
        return;
    }

    // Full round trip done.
    FinalizeCompletedSweep();
}

static void UpdateStill()
{
    scanInfo.rssi = GetRssi();
    redrawScreen = true;
    preventKeypress = false;

    peak.rssi = scanInfo.rssi;
    // EMA α=0.25 for display only; seed on first sample
    rssiSmoothed = rssiSmoothed ? (rssiSmoothed * 3 + scanInfo.rssi) >> 2
                                : scanInfo.rssi;
    AutoTriggerLevel();

    if (IsPeakOverOpenLevel() || monitorMode) {
        ToggleRX(true);
    }
}

// noinline: inlined into its callers it costs 88 B more (measured).
__attribute__((noinline)) static void CloseListening(void)
{
    RestoreSpectrumScanRf();
    ResetScanStats();
    ResetPeak();
    RequestAutoTriggerRecalibration();
    newScanStart = true;
    redrawStatus = true;
}

// Check for a change that the learned filter offset could be masking. Each
// check is a REG_43 round trip with the audio open, heard as a tick.
static bool NeedScanFilterCheck(uint16_t rssi, uint16_t estimated, uint16_t level)
{
    // At steps of 15 kHz and up the scan filter (4 kHz) is wider than N and N+.
    // What they read over the line, it reads too: a check would only tick.
    // VFO keeps its checks, as tested on the radio.
    if (!IsVfoSweep() && effectiveStep >= S_STEP_15_0kHz &&
        settings.listenBw != BK4819_FILTER_BW_WIDE && listen.scanDelta <= 0) // or unset
        return false;

    const bool nearLine = estimated < level + LISTEN_FILTER_MARGIN_RSSI;
    if (!listen.referenceRssi)
    {
        // The first listen sample may already be mostly adjacent-channel
        // noise. Compare it to the peak confirmed before opening.
        listen.referenceRssi = rssi;
        listen.changedSamples = 0;
        return nearLine || peak.rssi < level + LISTEN_FILTER_MARGIN_RSSI ||
               my_abs((int)peak.rssi - rssi) >= LISTEN_DEEP_DROP_RSSI;
    }
    // With a second signal on the listen filter, the end of this one can
    // stay within the tolerance. The count bounds how long RX is held then.
    if ((listen.scanDelta == LISTEN_DELTA_UNSET && nearLine) ||
        listen.sinceCheck >= LISTEN_RECHECK_COUNT)
        return true;
    // Near the calibrated noise of this band, what is left may be only the
    // noise that the wider listen filter adds. Check on any persistent change.
    // In a list or range, a line below that level means that it was not noise,
    // but a station alone in its band while calibrating.
    const uint16_t noise = bandNoise[FREQUENCY_GetBand(fMeasure)];
    const bool nearNoise = rssi < noise + LISTEN_FILTER_MARGIN_RSSI &&
                           (level > noise || IsVfoSweep());
    const int drop = (int)listen.referenceRssi - rssi;
    if (my_abs(drop) >= (nearNoise ? 1 : listen.tolerance))
        return ++listen.changedSamples >= LISTEN_SHIFT_SAMPLES;
    // Follow slow changes.
    listen.changedSamples = 0;
    listen.referenceRssi -= (drop > 0) - (drop < 0);
    return false;
}

static void UpdateListening()
{
    preventKeypress = false;

    // listenT counts down with 1 ms per tick — zero SPI during this phase.
    if (listenT)
    {
        listenT--;
        SYSTEM_DelayMs(1);
        return;
    }

    // Full check runs on the first sample after RX open (25 ms) and then every
    // LISTEN_FULL_CHECK_SAMPLES * LISTEN_SAMPLE_TICKS (320 ticks): CSS tail
    // check and UI/status refresh stay at ~3 Hz to avoid LCD/SPI burst noise.
    const bool isFullCheck = (listen.checkCount <= 1u);
    listen.checkCount = isFullCheck ? LISTEN_FULL_CHECK_SAMPLES
                                    : (uint8_t)(listen.checkCount - 1u);

    if (isFullCheck)
    {
        listen.sinceCheck++;
#ifdef ENABLE_FEAT_F4HWN_SPECTRUM
        if (checkIfTailFound())
        {
            CloseListening();
            return;
        }
#else
        if (currentState == STILL)
        {
            CloseListening();
            return;
        }
#endif
    }

    uint16_t evalRssi;
    if (monitorMode)
    {
        // In monitor mode (STILL + SIDE1), RX never closes by level: skip
        // intermediate 32 ms SPI reads and sample only on full checks.
        if (!isFullCheck)
        {
            listenT = LISTEN_SAMPLE_TICKS;
            return;
        }
        evalRssi = GetListeningRssi();
    }
    else
    {
        // Lightweight single-SPI-read RSSI sample on the active listen filter.
        const uint16_t listenRssi = GetListeningRssi();
        const uint16_t openLevel = GetOpenLevel();
        evalRssi = listenRssi;
        bool haveScanRssi = false;

        if (currentState == SPECTRUM)
        {
            if (listen.scanDelta != LISTEN_DELTA_UNSET)
                evalRssi = MAX(0, (int)listenRssi + listen.scanDelta);

            if (evalRssi >= openLevel &&
                NeedScanFilterCheck(listenRssi, evalRssi, openLevel))
            {
                evalRssi = ReadScanFilterRssi(listenRssi);
                haveScanRssi = true;
            }
        }

        // Adaptive close tolerance referenced directly to the visible trigger line:
        //  - Most recent sample must be below the line to close by level.
        //  - Deep drop (>= 4 dB below line): close after 2 consecutive samples (~32-64 ms).
        //  - Mild drop (< 4 dB below line): close with >= 4 of last 5 below (~96-128 ms).
        //  - An isolated spike above the line does not wipe the 5-sample window.
        const bool belowLine = evalRssi < openLevel;
        const bool deepDrop = evalRssi + LISTEN_DEEP_DROP_RSSI <= openLevel;

        uint8_t mask = (uint8_t)(((listen.belowMask << 1) | (belowLine ? 1u : 0u)) &
                                 LISTEN_WINDOW_MASK);
        listen.belowMask = mask;
        listen.deepCount = deepDrop ? listen.deepCount + 1 : 0;

        uint8_t lowCount = 0;
        for (; mask; mask &= (uint8_t)(mask - 1u))
            lowCount++;

        bool shouldClose = belowLine &&
            (listen.deepCount >= LISTEN_DEEP_DROP_COUNT ||
             lowCount >= LISTEN_WINDOW_LOW_COUNT);

        // Before closing in SPECTRUM mode, confirm on the sweep filter so a
        // narrower listen filter (N/N+ on a >= 15 kHz step) never closes a
        // signal that is still above the line on the sweep filter.
        if (shouldClose && currentState == SPECTRUM && !haveScanRssi)
        {
            evalRssi = ReadScanFilterRssi(listenRssi);
            haveScanRssi = true;
            shouldClose = evalRssi < openLevel &&
                (lowCount >= LISTEN_WINDOW_LOW_COUNT ||
                 evalRssi + LISTEN_DEEP_DROP_RSSI <= openLevel);
            if (!shouldClose)
            {
                listen.deepCount = 0;
                if (evalRssi >= openLevel)
                    listen.belowMask = 0;
            }
        }

        if (shouldClose)
        {
            CloseListening();
            return;
        }
        if (haveScanRssi)
            SetListenFilter();
    }

    if (isFullCheck)
    {
        scanInfo.rssi = evalRssi;
        if (currentState == SPECTRUM)
            SetRssiHistory(scanInfo.i, scanInfo.rssi);
        peak.rssi = scanInfo.rssi;
        rssiSmoothed = rssiSmoothed ? (rssiSmoothed * 3 + scanInfo.rssi) >> 2
                                    : scanInfo.rssi;
        RequestRedraw();
    }

    listenT = LISTEN_SAMPLE_TICKS;
}

static void Tick()
{
#ifdef ENABLE_FEAT_F4HWN_SCREENSHOT
    // Parse incoming packets on every tick so serial keys are never missed,
    // regardless of whether the screen needs redrawing.
    SCREENSHOT_ParseInput();
#endif

    if (gNextTimeslice)
    {
        gNextTimeslice = false;
#ifdef ENABLE_AM_FIX
        if (settings.modulationType == MODULATION_AM && !lockAGC)
        {
            AM_fix_10ms(vfo); // allow AM_Fix to apply its AGC action
        }
#endif
        BACKLIGHT_Update();
    }

    if (gNextTimeslice_500ms)
    {
        gNextTimeslice_500ms = false;

        // BLTime runs here: this loop bypasses the main 500 ms tick.
        if (gBacklightCountdown_500ms > 0 && --gBacklightCountdown_500ms == 0)
            BACKLIGHT_TurnOff();

#ifdef ENABLE_SCAN_RANGES
        // Keep the keypad and display responsive during large scans.
        if (scanInfo.measurementsCount > 128 && !isListening)
        {
            redrawScreen = true;
            preventKeypress = false;
        }
#endif
    }

    if (!preventKeypress)
    {
        HandleUserInput();
        if (!isInitialized)
            return;
    }
    if (newScanStart && currentState == SPECTRUM)
    {
        InitScanPosition();
        newScanStart = false;
    }
    const uint8_t page = renderPage;
    if (isListening && currentState != FREQ_INPUT)
    {
        UpdateListening();
    }
    else
    {
        if (currentState == SPECTRUM)
        {
            UpdateScan();
        }
        else if (currentState == STILL)
        {
            UpdateStill();
        }
    }
    if (redrawStatus || ++statuslineUpdateTimer > 4096)
    {
        RenderStatus();
        redrawStatus = false;
        statuslineUpdateTimer = 0;
    }
    // Render at a fixed rate (RENDER_PERIOD_TICKS) independent of step count,
    // so the CPU burst from Render() never falls below the ~9 Hz flutter-fusion
    // threshold regardless of how many steps the scan uses.  redrawScreen can
    // still force an immediate repaint (key presses, settings changes, etc.).
    if (redrawScreen || ++renderTimer >= RENDER_PERIOD_TICKS)
    {
        Render();
        // For screenshot
        #ifdef ENABLE_FEAT_F4HWN_SCREENSHOT
            SCREENSHOT_Update(false);
        #endif
        redrawScreen = false;
        renderTimer = 0;
    }

    // Listening and skipped samples still owe one page this tick.
    if (page == renderPage)
        BlitNextPage();
}

void APP_RunSpectrum()
{
    SpectrumScratch_t scratch;
    spectrumScratch = &scratch;

    if (gScanStateDir != SCAN_OFF)
    {
        gScanKeepResult = false;
        CHFRSCANNER_Stop();
    }
    vfo = gEeprom.TX_VFO;
#ifdef ENABLE_FEAT_F4HWN_SPECTRUM
    LoadSettings();
#endif
    settings.listenBw = ListenBwFor(gTxVfo->CHANNEL_BANDWIDTH);
    spectrumScanListenBw = settings.listenBw;
    spectrumMrBwFixed = false;
    spectrumDisplayModulation = gTxVfo->Modulation;
    currentState = previousState = SPECTRUM;
    monitorMode = false;
    menuState = 0;
    peakPttArmed = false;
    peakExitPending = false;
    kbd.current = kbd.prev = KEY_INVALID;
    kbd.counter = 0;
    spectrumDisplayChannel = 0xFFFF;
    spectrumDisplayName[0] = '\0';
    spectrumDisplayFreq = initialFreq = gTxVfo->pRX->Frequency;

    spectrumChannelMode = IS_MR_CHANNEL(gTxVfo->CHANNEL_SAVE);
#ifdef ENABLE_SCAN_RANGES
    if (gScanRangeStart)
        spectrumChannelMode = false;
#endif

    // Scan list of the channel on screen (ChList); ALL for a VFO. Also the
    // first list when MENU switches a VFO sweep to MR.
    spectrumList = spectrumChannelMode ? gTxVfo->SCANLIST_PARTICIPATION : MR_CHANNELS_LIST + 1;
    if (spectrumChannelMode)
    {
        LoadSpectrumChannels();
        if (spectrumChannelCount == 0)
            spectrumChannelMode = false;
    }

    ConfigureSweep();
    if (spectrumChannelMode)
        CacheSpectrumChannel(SpectrumChannelOrdinal(gTxVfo->CHANNEL_SAVE));
    else if (IsVfoSweep())
        CenterVfoScanWindowOn(initialFreq);

#ifdef ENABLE_FEAT_F4HWN_RESUME_STATE
    gEeprom.CURRENT_STATE = 4;
#ifdef ENABLE_SCAN_RANGES
    if (gScanRangeStart)
        gEeprom.CURRENT_STATE = 5;
#endif
    SETTINGS_WriteCurrentState();
#endif
    // The Spectrum loop bypasses the 10 ms tick: commit pending writes now.
    PY25Q16_Flush();

    BackupRegisters();
    // Spectrum listens in clear. Leaving it, VFO_CONFIGURE reapplies the
    // channel's scrambler (RADIO_SetupRegisters -> RADIO_ApplyScramble).
    BK4819_DisableScramble();

    // Always mute the radio on entry (SetSweepModulation does), even if the
    // main screen reopened the speaker since the previous Spectrum session.
    isListening = true;
    newScanStart = true;
    scanStartFromLeft = true;
    SetSweepModulation();

    SetListenFilter();

    // Keep F4HWN runtime scaling; MR mode has already been forced to manual.
    initialCalibrationPending = true;
    RearmRuntimeState();

    isInitialized = true;

    while (isInitialized)
    {
#if defined(ENABLE_UART) || defined(ENABLE_USB)
        UART_ServiceCommands();
#endif
        Tick();
    }

#ifdef ENABLE_FEAT_F4HWN_SPECTRUM
    if (!spectrumChannelMode)
        SaveSettings();
#endif
#ifdef ENABLE_FEAT_F4HWN_RESUME_STATE
    gEeprom.CURRENT_STATE = 0;
    SETTINGS_WriteCurrentState();
#endif
    // Leave any fixed SIDE2 light behind: restore BLTime and light up.
    ACTION_BackLight();
    spectrumScratch = NULL;
}
