/* Copyright 2026 AislanJefferson
 * https://github.com/AislanJefferson/KLEANFW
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
 */

// Exercise the actual Spectrum state machine with synthetic keyboard, RF and flash.
#include <assert.h>
#include <stdio.h>
#include <stdbool.h>
#include <stdlib.h>
#include <sys/mman.h>
#define DRIVER_GPIO_H
static bool audio;
static void GPIO_EnableAudioPath(void) { audio = true; }
static void GPIO_DisableAudioPath(void) { audio = false; }
static bool ptt, bounce, light, vhf, green;
static bool GPIO_IsPttPressed(void) { return ptt; }
#include "app/spectrum.c"
#include "app/app.h"
#include "app/dtmf.h"
#include "audio.h"
#include "ui/menu.h"
#include "ui/ui.h"
GUI_DisplayType_t gScreenToDisplay, gRequestDisplayScreen;
BEEP_Type_t gBeepToPlay;
bool gDTMF_InputMode, gWasFKeyPressed;
char gDTMF_String[15], gDTMF_InputBox[15];
uint8_t gDTMF_InputBox_Index;
FUNCTION_Type_t gCurrentFunction;
void HideFKeyIcon(void) { gWasFKeyPressed = false; }
void ACTION_Monitor(void) { assert(0); }
void ACTION_Power(void) { assert(0); }
void ACTION_Scan(bool bRestart) { assert(0); }
void ACTION_Handle(KEY_Code_t Key, bool bKeyPressed, bool bKeyHeld) { assert(0); }
void GENERIC_Key_F(bool bKeyPressed, bool bKeyHeld) { assert(0); }
void GENERIC_Key_PTT(bool bKeyPressed) { assert(0); }
void SCANNER_Start(bool singleFreq) { assert(0); }
char DTMF_GetCharacter(const unsigned int code) { assert(0); return 0xFF; }
void DTMF_Append(char Code) { assert(0); }
bool DTMF_ValidateCodes(char *pCode, const unsigned int size) { return false; }
const char Version[16] = "KLEANFW test";
void BK4819_RX_TurnOn(void) {}
void FUNCTION_Init(void) {}
void FUNCTION_Select(FUNCTION_Type_t Function) {}
static bool receiving;
bool FUNCTION_IsRx(void) { return receiving; }

void finish_key(void);
static KEY_Code_t matrix = KEY_INVALID;
static uint16_t regs[128], raw = 100;
static int carrier_raw = 250, listen_rssi_offset = 0;
static uint32_t tuned, carrier, measurements;
// Synthetic RF clock. A page is 132 bytes at 48 MHz / 64 (commands included).
// Only LCD transfers and explicit waits contribute, not CPU or BK4829 bus time.
enum { LCD_PAGE_US = 1408 };
static uint32_t now_us, tune_us, previous_freq, lag_us, page_blits, confirmations;
static uint32_t carrier_start_us, carrier_end_us, other_freq, dip_end_us;
static int other_raw;
static uint32_t spi_rssi_reads, spi_glitch_reads, spi_reg43_writes, spi_int_reads;
static uint32_t status_blits, adc_reads, delay_ms_total;
static uint8_t flash[0x11000];
uint8_t gFrameBuffer[FRAME_LINES][LCD_WIDTH], gStatusLine[LCD_WIDTH];
uint16_t gBatteryVoltages[4], gBatteryCheckCounter, gBatteryCurrent;
uint16_t gBatteryCalibration[6] = {0, 0, 0, 760};
uint16_t gBacklightCountdown_500ms;

void PY25Q16_ReadBuffer(uint32_t addr, void *p, uint32_t len)
{
    assert(addr + len <= sizeof(flash));
    memcpy(p, flash + addr, len);
}
void PY25Q16_WriteBuffer(uint32_t addr, const void *p, uint32_t len, bool append)
{
    assert(addr + len <= sizeof(flash));
    memcpy(flash + addr, p, len);
}
void PY25Q16_Flush(void) {}
static unsigned register_setups;
void __wrap_RADIO_SetupRegisters(bool foreground) { register_setups++; }
void BK4819_SetFrequency(uint32_t f)
{
    assert(ValidRx(f));
    previous_freq = tuned;
    tune_us = now_us;
    tuned = f;
    measurements++;
}
void BK4819_PickRXFilterPathBasedOnFrequency(uint32_t f) { vhf = f < 28000000; }
static void check_mr_sweep(void);
uint16_t BK4819_GetRSSI(void)
{
    assert(vhf == (tuned < 28000000));
    check_mr_sweep();
    spi_rssi_reads++;
    const uint32_t f = now_us - tune_us < lag_us ? previous_freq : tuned;
    int v = f == other_freq ? other_raw : (int)raw;
    if (f == carrier && now_us >= carrier_start_us && now_us < carrier_end_us)
        v = carrier_raw;
    else if (now_us < dip_end_us)
        v -= 20;
    if (regs[0x43] >= 0x100)
        v += listen_rssi_offset;
    return (uint16_t)clamp(v, 0, 511);
}
static bool hide_am_bit; // a chip that does not give REG_31<0> back
uint16_t BK4819_ReadRegister(BK4819_REGISTER_t reg)
{
    if (reg == BK4819_REG_31 && hide_am_bit)
        return regs[reg] & ~1u;
    if (reg == BK4819_REG_63)
        spi_glitch_reads++;
    else if (reg == BK4819_REG_0C)
        spi_int_reads++;
    return regs[reg];
}
// With the speaker on, a change of demodulator would be heard.
static void check_silent_change(unsigned reg, uint16_t data)
{
    static const uint8_t demodulator[] = {0x2A, 0x2B, 0x2F, 0x31, 0x3D, 0x42, 0x54, 0x55, 0x73};
    if (audio && regs[reg] != data)
        for (unsigned i = 0; i < sizeof(demodulator); ++i)
            assert(reg != demodulator[i]);
}
void BK4819_WriteRegister(BK4819_REGISTER_t reg, uint16_t data)
{
    check_silent_change(reg, data);
    if (reg == BK4819_REG_43)
        spi_reg43_writes++;
    if (reg == BK4819_REG_02)
    {
        // Per BK4819/BK4829 Application Note: writing REG_02 clears REG_0C<0>
        // (interrupt pending) so the subsequent REG_02 read returns the vector.
        if (regs[BK4819_REG_0C] & 1u)
            regs[BK4819_REG_0C] &= ~1u;
        else
            regs[BK4819_REG_02] = data;
        return;
    }
    regs[reg] = data;
}
void BK4819_DisableScramble(void) {}
void BK4819_ToggleGpioOut(BK4819_GPIO_PIN_t pin, bool on)
{
    if (pin == BK4819_GPIO6_PIN2_GREEN)
        green = on;
}
void BK4819_SetFilterBandwidth(BK4819_FilterBandwidth_t bw, bool weak)
{
    spi_reg43_writes++;
    regs[0x43] = 0x100 + bw;
}
static BK4819_AF_Type_t af_route;
void BK4819_SetAF(BK4819_AF_Type_t af) { af_route = af; }
void BK4819_InitAGC(bool am) {}
void BK4819_SetAGC(bool on) {}
void BK4819_EnterBypass(void) {}
void BK4819_EnterRaw(void) {}
void BK4819_ExitBypass(void) {}
void BK4819_SetRegValue(RegisterSpec spec, uint16_t value)
{
    const uint16_t data = (regs[spec.num] & ~(spec.mask << spec.offset)) | (value << spec.offset);
    check_silent_change(spec.num, data);
    regs[spec.num] = data;
}
// Only RADIO_SetupRegisters() and RADIO_SetTxParameters() reach these.
void BK4819_SetupPowerAmplifier(const uint8_t bias, const uint32_t f) {}
void BK4819_SetupSquelch(uint8_t a, uint8_t b, uint8_t c, uint8_t d, uint8_t e, uint8_t f) {}
void BK4819_SetRxAudioGain(void) {}
void BK4819_SetCTCSSFrequency(uint32_t f) {}
void BK4819_SetTailDetection(const uint32_t f) {}
void BK4819_SetCDCSSCodeWord(uint32_t code) {}
void BK4819_EnableScramble(uint8_t type) {}
void BK4819_SetCompander(const unsigned int mode) {}
void BK4819_DisableVox(void) {}
void BK4819_EnableDTMF(void) {}
void BK4819_PrepareTransmit(void) {}
void BK4819_EnterTxMute(void) {}
void BK4819_ExitSubAu(void) {}
bool SCANNER_IsScanning(void) { return false; }
void APP_StartListening(FUNCTION_Type_t function) { assert(0); }

void BACKLIGHT_TurnOn(void) { light = gEeprom.BACKLIGHT_TIME != 0; }
void BACKLIGHT_TurnOff(void) { light = false; }
bool BACKLIGHT_IsOn(void) { return light; }
void BACKLIGHT_Update(void) {}
void BOARD_ADC_GetBatteryInfo(uint16_t *v, uint16_t *i) { adc_reads++; *v = 760; *i = 0; }
unsigned BATTERY_VoltsToPercent(unsigned v) { return 80; }
void ST7565_BlitLine(unsigned line)
{
    assert(line < FRAME_LINES);
    page_blits++;
    now_us += LCD_PAGE_US;
}
void ST7565_BlitStatusLine(void) { status_blits++; now_us += LCD_PAGE_US; }
void SYSTEM_DelayMs(uint32_t ms)
{
    delay_ms_total += ms;
    now_us += ms * 1000;
    if (bounce) ptt = true;
}
void SYSTICK_DelayUs(uint32_t us)
{
    if (us == 1500)
    {
        assert(!green && !isListening && !audio && now_us == tune_us);
        assert(regs[0x43] == (uint8_t)scanStepBWRegValues[effectiveStep]);
        confirmations++;
    }
    now_us += us;
}
KEY_Code_t KEYBOARD_Poll(void) { return matrix; }

// Feed a key only when the foreground loop is ready to process it.
static const KEY_Code_t *keys;
static unsigned ticks, position, held;
static void (*session)(void); // replaces the keys: called once, right after the entry
void UART_ServiceCommands(void)
{
    if (session)
    {
        session();
        return;
    }
    assert(++ticks < 5000);
    matrix = KEY_INVALID;
    ptt = false;
    if (preventKeypress)
        return;
    assert(position < 16);
    KEY_Code_t key = keys[position];
    if (held++ < 5)
    {
        ptt = key == KEY_PTT;
        if (!ptt)
            matrix = key;
    }
    else
    {
        held = 0;
        position++;
    }
}

static void run(const KEY_Code_t *script)
{
    ticks = position = held = 0;
    keys = script;
    APP_RunSpectrum();
    assert(!ptt && !audio && !isInitialized);
    matrix = KEY_INVALID;
    finish_key();
    assert(gVfoConfigureMode == VFO_CONFIGURE_NONE && !gFlagPrepareTX);
}

static SpectrumScratch_t scratch;
static void reset(void)
{
    memset(flash, 0xff, sizeof(flash));
    memset(&gEeprom, 0, sizeof(gEeprom));
    memset(regs, 0, sizeof(regs));
    MR_InitChannelAttributesCache();
    APP_FullWatchReset();
    gEeprom.BACKLIGHT_TIME = 5;
    gEeprom.SET_NAV = true;
    gSetting_350EN = true;
    gSetting_set_nfm = false;
    gScanRangeStart = gScanRangeStop = gScanStateDir = 0;
    gEeprom.SCANLIST_PRIORITY_CH[0] = 2;
    gEeprom.SCANLIST_PRIORITY_CH[1] = 3;
    for (unsigned i = 0; i < 2; ++i)
    {
        VFO_Info_t *v = &gEeprom.VfoInfo[i];
        unsigned ch = FREQ_CHANNEL_FIRST + BAND3_137MHz;
        RADIO_InitInfo(v, ch, 14512500);
        SETTINGS_SaveChannel(ch, i, v, 1);
        gEeprom.ScreenChannel[i] = gEeprom.FreqChannel[i] = ch;
    }
    RADIO_SelectVfos();
    gRequestSaveChannel = gRequestSaveVFO = gRequestSaveSettings = 0;
    gVfoConfigureMode = VFO_CONFIGURE_NONE;
    carrier = 0;
    carrier_start_us = now_us = lag_us = page_blits = confirmations = 0;
    carrier_end_us = UINT32_MAX;
    other_freq = dip_end_us = 0;
    other_raw = 0;
    green = audio = false;
    raw = 100;
    carrier_raw = 250;
    listen_rssi_offset = 0;
    spi_rssi_reads = spi_glitch_reads = spi_reg43_writes = spi_int_reads = 0;
    status_blits = adc_reads = delay_ms_total = 0;
    settings.stepsCount = STEPS_16;
    settings.scanStepIndex = S_STEP_1_0kHz;
    settings.listenBw = BK4819_FILTER_BW_WIDE;
    settings.modulationType = MODULATION_FM;
    settings.dbMin = -130;
    settings.dbMax = -50;
    settings.rssiTriggerLevel = dbm2rssi(-95);
    SaveSettings();
    spectrumScratch = &scratch;
    isInitialized = scanStartFromLeft = light = true;
    monitorMode = spectrumChannelMode = isListening = peakExitPending = false;
    currentState = SPECTRUM;
    menuState = 0;
    kbd.current = KEY_INVALID;
    matrix = KEY_INVALID;
    ptt = false;
    initialFreq = spectrumDisplayFreq = 14512500;
    spectrumDisplayChannel = UINT16_MAX;
    spectrumList = MR_CHANNELS_LIST + 1;
    ConfigureSweep();
    CenterVfoScanWindowOn(initialFreq);
    initialCalibrationPending = true;
    RearmRuntimeState();
}

// Check every index of a complete round trip or every phase of an
// interlaced pass, including the transition across UINT16_MAX.
static void sweep(void)
{
    static uint8_t visits[UINT16_MAX];
    uint32_t n = scanInfo.measurementsCount;
    assert(n);
    memset(visits, 0, n);
    newScanStart = false;
    const unsigned before = measurements;
    const unsigned turn = scanForward ? n - 1 : 0;
    const unsigned samples = n > 128 ? n : 2 * n - 1;
    for (unsigned j = 0; j < samples; ++j)
    {
        unsigned i = scanInfo.i;
        assert(!newScanStart && !isListening && i < n);
        visits[i]++;
        if (!spectrumChannelMode)
        {
            uint32_t delta = effectiveStep == S_STEP_8_33kHz
                ? (i / 3) * 2500 + (i % 3) * 833 : i * GetScanStep();
            assert(scanInfo.f == windowStart + delta);
            assert(scanInfo.f <= GetFEnd());
        }
        UpdateScan();
    }
    assert(newScanStart && !initialCalibrationPending);
    if (n > 128)
        assert(measurements - before == scanInfo.sampleCount);
    for (unsigned i = 0; i < n; ++i)
        assert(visits[i] == (n <= 128 && i != turn ? 2 : 1));
    assert(settings.dbMax - settings.dbMin >= 10);
    Render();
}

static void test_geometry(void)
{
    reset();
    // Actual REG_43 writes on v0.4.2, including the historical uint8_t cast.
    const uint8_t filters[] = {0x58, 0x58, 0x58, 0x58, 0x58, 0x58, 0x58, 0x48,
                               0x48, 0x08, 0x28, 0x28, 0x28, 0x28, 0x28};
    for (unsigned step = 0; step < ARRAY_SIZE(scanStepValues); ++step)
        for (unsigned count = STEPS_16; count <= STEPS_2048; ++count)
        {
            scanStartFromLeft = initialCalibrationPending = true;
            SetScanGeometry(step, count);
            CenterVfoScanWindowOn(14512500);
            RearmRuntimeState();
            assert(scanInfo.measurementsCount == 16u << count);
            const uint32_t expectedPan = step == S_STEP_8_33kHz
                ? (((8u << count) + 1u) / 3u) * 2500u
                : ScanOffset(8u << count);
            assert(settings.frequencyChangeStep == expectedPan);
            assert(GetFEnd() == ScanFrequencyAt(scanInfo.measurementsCount - 1));
            assert(regs[0x43] == filters[step]);
            sweep();
        }

    const uint32_t sizes[] = {1, 2, 127, 128, 129, 257, 32768, 65025, 65533, 65534, 65535, 65536};
    gScanRangeStart = 11800000;
    for (unsigned i = 0; i < ARRAY_SIZE(sizes); i++)
    {
        gScanRangeStop = gScanRangeStart + sizes[i] - 1;
        scanStartFromLeft = initialCalibrationPending = true;
        SetScanGeometry(S_STEP_0_01kHz, STEPS_32);
        RearmRuntimeState();
        assert(scanInfo.measurementsCount == (sizes[i] == 65536 ? 6554 : sizes[i]));
        assert(GetScanStep() == (sizes[i] == 65536 ? 10 : 1));
        assert(!IsCenterMode());
        sweep();
    }
    for (unsigned i = 0; i < ARRAY_SIZE(scanStepValues); i++)
    {
        gScanRangeStart = F_MIN;
        gScanRangeStop = F_MAX;
        scanStartFromLeft = initialCalibrationPending = true;
        SetScanGeometry(i, STEPS_32);
        RearmRuntimeState();
        assert(effectiveStep == MAX(i, S_STEP_20_0kHz));
        assert(regs[0x43] == filters[effectiveStep]);
        sweep();
        SaveSettings();
        assert((flash[0xa148] >> 4) == i);
    }

    gSetting_350EN = true;
    SetScanGeometry(S_STEP_100_0kHz, STEPS_64);
    assert(scanInfo.sampleCount == (F_MAX - F_MIN) / 10000 + 1);
    assert(scanInfo.sampleCount == scanInfo.measurementsCount);
    gSetting_350EN = false;
    SetScanGeometry(S_STEP_100_0kHz, STEPS_64);
    assert(scanInfo.sampleCount == (F_MAX - F_MIN) / 10000 + 1 - 500);
    initialCalibrationPending = true;
    RearmRuntimeState();
    sweep();
    // A 1501-point A-B scan range must measure every point.
    gScanRangeStart = 65000000;
    gScanRangeStop = 80000000;
    SetScanGeometry(S_STEP_100_0kHz, STEPS_64);
    assert(scanInfo.measurementsCount == 1501 && scanInfo.sampleCount == 1501);
    initialCalibrationPending = true;
    RearmRuntimeState();
    sweep();
    gScanRangeStart = F_MIN;
    gScanRangeStop = F_MAX;
    SetScanGeometry(S_STEP_100_0kHz, STEPS_64);
    UpdateScanStep(true);
    assert(effectiveStep == S_STEP_20_0kHz && settings.scanStepIndex == effectiveStep);
    UpdateScanStep(false);
    assert(effectiveStep == S_STEP_100_0kHz);
    gScanRangeStart = 1;
    gScanRangeStop = UINT32_MAX;
    SetScanGeometry(S_STEP_0_01kHz, STEPS_16);
    assert(windowStart == F_MIN && GetFEnd() == F_MAX && effectiveStep == S_STEP_20_0kHz);
    assert(gScanRangeStop == UINT32_MAX && gScanRangeStart == 1);
    gScanRangeStart = 11800031;
    for (unsigned i = 0; i < 6; i++)
    {
        gScanRangeStop = gScanRangeStart + (i / 3) * 2500 + (i % 3) * 833;
        SetScanGeometry(S_STEP_8_33kHz, STEPS_32);
        assert(scanInfo.measurementsCount == i + 1);
        assert(ScanFrequencyAt(i) == gScanRangeStop);
        if (i)
        {
            --gScanRangeStop;
            ConfigureSweep();
            assert(scanInfo.measurementsCount == i);
        }
    }
}

static void memory(unsigned ch, uint32_t f, unsigned list)
{
    VFO_Info_t v;
    RADIO_InitInfo(&v, ch, f);
    v.SCANLIST_PARTICIPATION = list;
    if (ch == MR_CHANNEL_LAST)
    {
        v.Modulation = MODULATION_AM;
        v.CHANNEL_BANDWIDTH = BANDWIDTH_NARROW;
        v.TX_OFFSET_FREQUENCY_DIRECTION = TX_OFFSET_FREQUENCY_DIRECTION_ADD;
        v.TX_OFFSET_FREQUENCY = 60000;
        v.freq_config_TX.CodeType = CODE_TYPE_CONTINUOUS_TONE;
        v.freq_config_TX.Code = 5;
        v.OUTPUT_POWER = OUTPUT_POWER_HIGH;
        v.TX_LOCK = true;
        SETTINGS_SaveChannelName(ch, "END");
    }
    SETTINGS_SaveChannel(ch, 0, &v, 2);
}

static void test_lists(void)
{
    reset();
    spectrumChannelMode = true;
    gEeprom.SCAN_LIST_ENABLED = true;
    for (unsigned n = 1; n <= MR_CHANNELS_MAX; n++)
    {
        memory(n - 1, 14500000 + n, 1);
        assert(FillSpectrumChannels() == n && gEeprom.SCAN_LIST_ENABLED);
        scanStartFromLeft = initialCalibrationPending = true;
        ConfigureSweep();
        RearmRuntimeState();
        assert(SpectrumChannelAt(n - 1) == n - 1);
        assert(SpectrumChannelAt(0) == 0);
        sweep();
    }
    reset();
    memory(9, 14500000, 0);
    memory(37, 36000000, 1);
    memory(69, 70000000, 2);
    memory(900, 43300000, 3);
    gSetting_350EN = false;
    ToggleSpectrumMode();
    assert(spectrumChannelMode && spectrumChannelCount == 2 &&
           SpectrumChannelAt(0) == 69 && SpectrumChannelAt(1) == 900);
    // List 1 (only 360 MHz, disabled by 350 En = OFF) is skipped; list 2 (700 MHz) stays.
    OnKeyDown(KEY_4);
    assert(spectrumList == 2 && spectrumChannelCount == 1 && SpectrumChannelAt(0) == 69);
    OnKeyDown(KEY_4);
    assert(spectrumList == 3 && spectrumChannelCount == 1 && SpectrumChannelAt(0) == 900);
    OnKeyDown(KEY_4);
    assert(!spectrumList && spectrumChannelCount == 3 &&
           SpectrumChannelAt(0) == 9 && SpectrumChannelAt(1) == 69 && SpectrumChannelAt(2) == 900);
    OnKeyDown(KEY_4);
    assert(spectrumList == MR_CHANNELS_LIST + 1);
    ToggleSpectrumMode();
    assert(!spectrumChannelMode);
}

static void test_handoff(void)
{
    // A fresh priority pair for each case also exercises Full Watch's
    // persistent (until PriCh changes) virtual channel objects.
    unsigned ch = 20;
    for (unsigned mode = 0; mode < 2; mode++)
    for (unsigned slot = 0; slot < 4; slot++)
    for (unsigned mr = 0; mr < 2; mr++)
    for (unsigned cancel = 0; cancel < 2; cancel++)
    {
        reset();
        gEeprom.DUAL_WATCH = DUAL_WATCH_FULL;
        gEeprom.CROSS_BAND_RX_TX = mode ? CROSS_BAND_CHAN_A : CROSS_BAND_OFF;
        for (unsigned i = 0; i < 2; ++i)
        {
            memory(ch, 14512500, 1);
            gEeprom.SCANLIST_PRIORITY_CH[i] = ch++;
        }
        carrier = mr ? 43312300 : 14512300;
        memory(MR_CHANNEL_LAST, carrier, 1);
        for (unsigned i = 0; i < slot; i++)
            assert(APP_FullWatchSelectNextTx());
        assert(APP_FullWatchManualTxSelected() == (slot >= 2));
        VFO_Info_t *dest = gTxVfo;
        VFO_Info_t before[2];
        memcpy(before, gEeprom.VfoInfo, sizeof(before));
        uint16_t oldChannel = dest->CHANNEL_SAVE;
        uint16_t oldMr[2], oldScreen[2];
        memcpy(oldMr, gEeprom.MrChannel, sizeof(oldMr));
        memcpy(oldScreen, gEeprom.ScreenChannel, sizeof(oldScreen));
        KEY_Code_t script[16] = {0};
        unsigned k = 0;
        if (IS_MR_CHANNEL(oldChannel) != mr)
            script[k++] = KEY_MENU;
        if (!mr)
        {
            // MR -> VFO inherits the peak channel's Narrow setting.
            if (slot < 2)
                script[k++] = KEY_6;
            script[k++] = KEY_6;
        }
        script[k++] = KEY_PTT;
        script[k++] = cancel ? KEY_EXIT : KEY_PTT;
        if (cancel)
            script[k++] = KEY_EXIT;
        run(script);
        assert(position + cancel == k && gTxVfo == dest);
        assert(gEeprom.SCANLIST_PRIORITY_CH[0] == ch - 2 && gEeprom.SCANLIST_PRIORITY_CH[1] == ch - 1);
        for (unsigned i = 0; i < 2; ++i)
        {
            if (i == slot)
                continue;
            assert(!memcmp(&gEeprom.VfoInfo[i], &before[i], sizeof(before[i])));
            assert(gEeprom.MrChannel[i] == oldMr[i] && gEeprom.ScreenChannel[i] == oldScreen[i]);
        }
        if (cancel)
        {
            assert(dest->CHANNEL_SAVE == oldChannel && dest->pRX->Frequency == 14512500);
            assert(!gSetting_set_nfm);
        }
        else if (mr)
        {
            assert(dest->pRX->Frequency == carrier && dest->CHANNEL_SAVE == MR_CHANNEL_LAST);
            assert(*APP_SelectedMrChannel() == MR_CHANNEL_LAST);
            assert(dest->Modulation == MODULATION_AM && dest->CHANNEL_BANDWIDTH == BANDWIDTH_NARROW);
            assert(dest->OUTPUT_POWER == OUTPUT_POWER_HIGH && dest->TX_LOCK);
            assert(dest->pTX->Frequency == carrier + 60000 && dest->pTX->Code == 5);
            assert(!strcmp(dest->Name, "END"));
        }
        else
        {
            assert(IS_FREQ_CHANNEL(dest->CHANNEL_SAVE) && dest->pRX->Frequency == 14512300);
            assert(dest->pTX->Frequency == 14512300 && !dest->FrequencyReverse);
            assert(dest->pTX->CodeType == CODE_TYPE_OFF && !dest->TX_OFFSET_FREQUENCY);
            assert(dest->CHANNEL_BANDWIDTH == BANDWIDTH_NARROW && gSetting_set_nfm);
            assert(dest->STEP_SETTING == STEP_12_5kHz && dest->Modulation == MODULATION_FM);
            if (slot < 2)
            {
                RADIO_ConfigureChannel(slot, VFO_CONFIGURE_RELOAD);
                assert(dest->pRX->Frequency == 14512500);
            }
        }
    }
}

static void test_entry(void)
{
    reset();
    gScanStateDir = SCAN_FWD;
    gScanKeepResult = true;
    gNextMrChannel = gTxVfo->CHANNEL_SAVE;
    initialFrqOrChan = 14512500;
    gTxVfo->freq_config_RX.Frequency = lastFoundFrqOrChan = 14515000;
    gScanRangeStart = 14500000;
    gScanRangeStop = 14550000;
    run((KEY_Code_t[16]){KEY_MENU, KEY_EXIT});
    assert(!gScanStateDir && !gScanKeepResult && initialFreq == initialFrqOrChan);
    assert(gScanRangeStart == 14500000 && gScanRangeStop == 14550000);
    assert(!spectrumChannelMode && tuned == initialFrqOrChan);
    reset();
    memory(8, 14500000, 1);
    memory(9, 43300000, 2);
    initialFrqOrChan = 8;
    gEeprom.ScreenChannel[0] = gNextMrChannel = lastFoundFrqOrChan = 9;
    RADIO_ConfigureChannel(0, VFO_CONFIGURE_RELOAD);
    gScanStateDir = SCAN_FWD;
    gScanKeepResult = true;
    run((KEY_Code_t[16]){KEY_EXIT});
    assert(gTxVfo->CHANNEL_SAVE == 8 && initialFreq == 14500000 && spectrumList == 1);
    reset();
    memory(10, 14500000, 0);
    memory(200, 43300000, 2);
    assert(gTxVfo->SCANLIST_PARTICIPATION == 0);
    run((KEY_Code_t[16]){KEY_MENU, KEY_EXIT});
    assert(spectrumChannelMode && spectrumList == MR_CHANNELS_LIST + 1 && spectrumChannelCount == 1);
    reset();
    flash[0xa148] = (S_STEP_6_25kHz << 4) | 3;
    flash[0xa14c] = STEPS_512;
    run((KEY_Code_t[16]){KEY_EXIT});
    assert(settings.frequencyChangeStep == 256 * 625 && (flash[0xa148] & 3) == 3);
    assert(flash[0xa14a] == 0xff && flash[0xa14b] == 0xff && flash[0xa14f] == 0xff);
    flash[0xa149] = 1;
    flash[0xa148] = (S_STEP_5_0kHz << 4) | (2 << 2);
    LoadSettings();
    assert(settings.stepsCount == STEPS_32 && settings.scanStepIndex == S_STEP_5_0kHz);

    // The main radio can reopen its speaker between two F+5 sessions.
    // Each confirmation below checks that the LED and audio are off.
    reset();
    carrier = 14512500;
    for (unsigned session = 1; session <= 2; ++session)
    {
        audio = green = true;
        run((KEY_Code_t[16]){KEY_EXIT});
        assert(confirmations == session && !audio && !green);
    }
}

static void poll_key(KEY_Code_t key, bool pressed, unsigned duration)
{
    matrix = key;
    ptt = pressed;
    for (unsigned i = 0; i < duration; ++i)
        HandleUserInput();
}

static void press(KEY_Code_t key, unsigned duration)
{
    poll_key(key == KEY_PTT ? KEY_INVALID : key, key == KEY_PTT, duration);
    poll_key(KEY_INVALID, false, 1);
}

static void test_keys(void)
{
    // Repeat every physical key on both screens. EXIT and PTT are
    // deliberately held across transitions between screens.
    for (unsigned key = KEY_0; key < KEY_INVALID; key++)
    for (int fixed = 0; fixed <= 1; fixed++)
    {
        reset();
        sweep();
        if (fixed)
            press(KEY_PTT, 4);
        press(key, 36);
        assert(!ptt);
        if (isInitialized)
            Render();
        ACTION_BackLight();
    }
    reset();
    light = false;
    press(KEY_EXIT, 38);
    assert(light && isInitialized);
    poll_key(KEY_EXIT, false, 3);
    bounce = true;  // PTT closes between the matrix read and EXIT dispatch
    poll_key(KEY_EXIT, false, 1);
    bounce = false;
    assert(ptt && isInitialized);
    poll_key(KEY_INVALID, false, 1);
    press(KEY_SIDE2, 4);
    assert(gBackLight && gEeprom.BACKLIGHT_TIME == 61 && light);
    press(KEY_SIDE2, 4);
    assert(gBackLight && !gEeprom.BACKLIGHT_TIME && !light);
    press(KEY_SIDE2, 4);
    assert(!gBackLight && gEeprom.BACKLIGHT_TIME == 5);
    press(KEY_MENU, 48);
    assert(settings.stepsCount == STEPS_64 && effectiveStep == S_STEP_25_0kHz);
    press(KEY_1, 4);
    assert(effectiveStep == S_STEP_50_0kHz);
    press(KEY_7, 4);
    press(KEY_2, 4);
    assert(settings.frequencyChangeStep == 90000);
    press(KEY_8, 4);
    assert(settings.frequencyChangeStep == 80000);
    press(KEY_4, 4);
    assert(scanInfo.measurementsCount == 128);
    press(KEY_6, 4);
    assert(settings.listenBw == BK4819_FILTER_BW_NARROW);
    press(KEY_0, 4);
    assert(settings.modulationType == MODULATION_AM);
    press(KEY_PTT, 4);
    assert(currentState == SPECTRUM); // no measurements yet
    sweep();
    int max = settings.dbMax;
    int level = settings.rssiTriggerLevel;
    press(KEY_STAR, 4);
    assert(settings.rssiTriggerLevel == level + 2);
    press(KEY_F, 4);
    press(KEY_3, 4);
    assert(settings.dbMax == max + 5 && settings.rssiTriggerLevel == level);
    press(KEY_9, 4);
    assert(settings.dbMax == max);

    // A matrix key, including EXIT, cannot turn a held PTT into a release.
    for (unsigned pressNo = 0; pressNo < 2; pressNo++)
    {
        poll_key(KEY_INVALID, true, 30);
        assert(currentState == STILL && peakExitPending == pressNo);
        for (unsigned key = 0; key < KEY_INVALID; key++)
            if (key != KEY_PTT)
                poll_key(key, true, 4);
        assert(isInitialized && peakPttArmed == pressNo);
        bounce = true;
        poll_key(KEY_INVALID, false, 1);
        bounce = false;
        assert(isInitialized && peakPttArmed == pressNo);
        poll_key(KEY_INVALID, false, 1);
        if (!pressNo)
            assert(peakPttArmed && isInitialized);
    }
    assert(!isInitialized && !ptt);

    reset();
    sweep();
    press(KEY_PTT, 40);
    assert(currentState == STILL);
    for (unsigned i = 1; i <= 3; ++i)
    {
        press(KEY_MENU, 4);
        assert(menuState == i);
        press(KEY_UP, 4);
        assert(GetRegMenuValue(i) == 1);
        press(KEY_DOWN, 4);
        assert(GetRegMenuValue(i) == 0);
        Render();
    }
    press(KEY_EXIT, 40);
    assert(!menuState && currentState == STILL);
    press(KEY_SIDE1, 4);
    UpdateStill();
    assert(monitorMode && isListening && audio);
    press(KEY_SIDE1, 4);
    assert(!monitorMode);
    press(KEY_EXIT, 40);
    assert(isInitialized && currentState == SPECTRUM && !audio);
    press(KEY_SIDE2, 4);
    press(KEY_SIDE2, 4);
    press(KEY_EXIT, 4);
    assert(!isInitialized);
    ACTION_BackLight();
}

static void type_frequency(const char *digits)
{
    press(KEY_5, 32);
    assert(currentState == FREQ_INPUT);
    Render();
    for (; *digits; ++digits)
        press(KEY_0 + *digits - '0', 32);
    if (currentState == FREQ_INPUT)
        press(KEY_MENU, 4);
    assert(currentState != FREQ_INPUT);
}

static void test_tuning(void)
{
    reset();
    gSetting_350EN = false;
    SetScanGeometry(S_STEP_100_0kHz, STEPS_2048);
    CenterVfoScanWindowOn(14500000);
    press(KEY_DOWN, 4);
    assert(windowStart == F_MIN);
    press(KEY_UP, 4);
    assert(windowStart == F_MIN + settings.frequencyChangeStep);
    // Extremes and gaps, with the widest available window.
    for (int enabled = 0; enabled <= 1; ++enabled)
    {
        gSetting_350EN = enabled;
        for (uint32_t f = 0; f < F_MAX + 1000000; f += 500000)
        {
            CenterVfoScanWindowOn(f);
            assert(ValidRx(windowStart) && ValidRx(GetFEnd()));
            for (unsigned i = 0; i < scanInfo.measurementsCount; ++i)
                assert(ValidRx(ScanFrequencyAt(i)));
        }
    }
    gSetting_350EN = false;
    SetScanGeometry(S_STEP_1_0kHz, STEPS_16);
    type_frequency("145123");
    assert(ScanFrequencyAt(8) == 14512300);
    type_frequency("360");
    assert(GetFEnd() < 35000000);
    type_frequency("650000");
    assert(ScanFrequencyAt(8) == 65000000);
    type_frequency("800000");
    assert(ScanFrequencyAt(8) == 80000000);
    // UP/DOWN moves the window by exactly one pan step.
    SetScanGeometry(S_STEP_25_0kHz, STEPS_64);
    CenterVfoScanWindowOn(62990000);
    const uint32_t beforeUp = windowStart;
    press(KEY_UP, 4);
    assert(windowStart == beforeUp + settings.frequencyChangeStep);
    assert(windowStart < 63000000 && GetFEnd() > 63000000);
    CenterVfoScanWindowOn(84010000);
    const uint32_t beforeDown = windowStart;
    press(KEY_DOWN, 4);
    assert(windowStart == beforeDown - settings.frequencyChangeStep);
    assert(windowStart < 84000000 && GetFEnd() > 84000000);
    SetScanGeometry(S_STEP_1_0kHz, STEPS_16);
    type_frequency("000");
    assert(windowStart == F_MIN);
    press(KEY_5, 4);
    press(KEY_8, 36);
    assert(gInputBoxIndex == 1);
    press(KEY_EXIT, 36);
    assert(currentState == FREQ_INPUT && !gInputBoxIndex);
    press(KEY_EXIT, 36);
    assert(currentState == SPECTRUM);

    sweep();
    press(KEY_PTT, 4);
    uint16_t saved[128];
    memcpy(saved, rssiHistory, sizeof(saved));
    type_frequency("433123");
    assert(tuned == 43312300 && !vhf);
    for (unsigned i = 0; i < MODULATION_UKNOWN; ++i)
    {
        settings.modulationType = i;
        press(KEY_UP, 4);
        assert(tuned == 43312300 + (i == MODULATION_AM ? 50 : i == MODULATION_USB ? 10 : 100));
        press(KEY_DOWN, 4);
        press(KEY_0, 4);
        assert(tuned == 43312300 && fMeasure == tuned && !vhf);
        raw = 240;
        UpdateStill();
        listenT = 0;
        UpdateListening();
        assert(!memcmp(saved, rssiHistory, sizeof(saved)));
    }
    type_frequency("360000");
    assert(tuned == 34999999);
    press(KEY_UP, 4);
    assert(tuned == 40000000);
    press(KEY_DOWN, 4);
    assert(tuned == 34999999);
    type_frequency("650000");
    assert(tuned == 65000000);
    SetF(62999900);
    press(KEY_UP, 4);
    assert(tuned == 63000000);
    SetF(84000000);
    press(KEY_DOWN, 4);
    assert(tuned == 83999900);
    SetF(F_MAX - 1);
    press(KEY_UP, 4);
    assert(tuned == F_MAX);
    type_frequency("0125300");
    assert(tuned == 12530000 && vhf);
    SetF(F_MIN + 1);
    press(KEY_DOWN, 4);
    assert(tuned == F_MIN);
    type_frequency("725123");
    assert(tuned == 72512300);
    press(KEY_PTT, 4);
    finish_key();
    assert(gTxVfo->pRX->Frequency == 72512300 && gTxVfo->Band == BAND7_470MHz);
    RADIO_ConfigureChannel(gEeprom.TX_VFO, VFO_CONFIGURE_RELOAD);
    assert(gTxVfo->pRX->Frequency == 72512500 && gTxVfo->Band == BAND7_470MHz);
}

static void test_vfo_edges_and_pan(void)
{
    reset();
    gSetting_350EN = false;
    unsigned reversible = 0;
    for (unsigned step = 0; step < ARRAY_SIZE(scanStepValues); ++step)
    for (unsigned count = STEPS_16; count <= STEPS_2048; ++count)
    {
        SetScanGeometry(step, count);
        const unsigned n = 16u << count;
        const unsigned increment = step == S_STEP_8_33kHz ? 2500 : 4 * GetScanStep();
        const unsigned original = settings.frequencyChangeStep;
        press(KEY_2, 4);
        if (original < 200000)
        {
            assert(settings.frequencyChangeStep == original + increment);
            press(KEY_8, 4);
            assert(settings.frequencyChangeStep == original);
            reversible++;
        }
        for (unsigned i = 0; i <= original / increment; ++i)
            UpdateFreqChangeStep(false);
        assert(settings.frequencyChangeStep == increment);

        const uint32_t gapEdge = 35000000u - (step == S_STEP_8_33kHz ? 2500 : GetScanStep());
        CenterVfoScanWindowOn(40000000);
        UpdateCurrentFreq(false);
        assert(GetFEnd() == gapEdge && ScanFrequencyAt(n - 1) == gapEdge);
        assert(ScanFrequencyAt(n / 2) == vfoCenter);
        if (step == S_STEP_8_33kHz)
            for (unsigned i = 0; i < n; ++i)
            {
                const uint32_t f = ScanFrequencyAt(i);
                assert(abs((int)f - (int)FREQUENCY_RoundToStep(f, 833)) <= 1);
            }
        UpdateCurrentFreq(true);
        assert(windowStart == 40000000);
        CenterVfoScanWindowOn(F_MAX);
        assert(ScanFrequencyAt(n - 1) == F_MAX && GetFEnd() == F_MAX && vfoCenter == F_MAX);
    }
    assert(reversible == 84);
}

static void test_reception(void)
{
    reset();
    carrier = ScanFrequencyAt(3);
    for (unsigned i = 0; i < 15; ++i)
        UpdateScan();
    carrier = 0; // vanished before confirmation, retained on screen
    UpdateScan();
    assert(peak.f == ScanFrequencyAt(3) && confirmations == 1 && !isListening);
    InitScanPosition();
    sweep();
    assert(!isListening);
    // The other half must not open on a previous high bin after a trigger change.
    settings.rssiTriggerLevel = dbm2rssi(-30);
    carrier = ScanFrequencyAt(7);
    raw = 90;
    InitScanPosition();
    for (unsigned i = 0; i < 16; i++)
        UpdateScan();
    carrier = 0;
    settings.rssiTriggerLevel = dbm2rssi(-90);
    for (unsigned i = 0; i < 15; i++)
        UpdateScan();
    assert(!isListening);
    carrier = ScanFrequencyAt(5);
    InitScanPosition();
    for (unsigned i = 0; i < 16; i++)
        UpdateScan();
    assert(isListening && tuned == carrier && audio);
    carrier = 0;
    listenT = 0;
    UpdateListening();
    assert(audio && isListening); // 1 deep drop alone keeps RX (brief fade)
    listenT = 0;
    UpdateListening();
    assert(!audio && !isListening); // 2nd consecutive deep drop closes RX

    // RSSI correction belongs to the measured band, including mixed MR lists.
    int8_t original[7];
    memcpy(original, dBmCorrTable, sizeof(original));
    for (unsigned band = 0; band < BAND_N_ELEM; ++band)
    {
        dBmCorrTable[band] = band - 20;
        SetF(frequencyBandTable[band].lower);
        assert(Rssi2DBm(GetRssi()) == (int)band - 135);
    }
    for (int corr = -64; corr <= 64; corr += 64)
    for (raw = 0; raw <= 511; ++raw)
    {
        dBmCorrTable[BAND3_137MHz] = corr;
        initialCalibrationPending = true;
        scanStartFromLeft = true;
        InitScanPosition();
        sweep();
        assert(settings.dbMax <= 10);
        for (unsigned i = 0; i < 90; ++i)
            UpdateRssiTriggerLevel(false);
        assert(settings.rssiTriggerLevel == dbm2rssi(settings.dbMin));
        for (unsigned i = 0; i < 300; ++i)
            UpdateRssiTriggerLevel(true);
        assert(settings.rssiTriggerLevel == dbm2rssi(settings.dbMax));
        assert(settings.dbMax - settings.dbMin >= 10);
    }
    settings.rssiTriggerLevel = RSSI_MAX_VALUE;
    UpdateRssiTriggerLevel(true);
    assert(GetOpenLevel() == RSSI_MAX_VALUE);
    memcpy(dBmCorrTable, original, sizeof(original));
}

static void start_vfo_test(StepsCount count, bool forward)
{
    reset();
    SetScanGeometry(S_STEP_25_0kHz, count);
    CenterVfoScanWindowOn(14500000);
    scanStartFromLeft = forward;
    RearmRuntimeState();
    newScanStart = false;
    renderTimer = 0;
    lag_us = 1200;
}

// The same 64 positions around 145 MHz (index 32) in every kind of sweep.
enum { SWEEP_VFO, SWEEP_RANGE, SWEEP_MR, SWEEP_KINDS };
static void start_capture(unsigned kind, bool forward)
{
    start_vfo_test(STEPS_64, forward);
    if (kind == SWEEP_VFO)
        return;
    const uint32_t first = windowStart;
    if (kind == SWEEP_RANGE)
    {
        gScanRangeStart = first;
        gScanRangeStop = first + 63 * 2500;
        ConfigureSweep();
    }
    else
    {
        for (unsigned i = 0; i < 64; ++i)
            memory(i, first + 2500 * i, 1);
        ToggleSpectrumMode();
    }
    scanStartFromLeft = forward;
    RearmRuntimeState();
    newScanStart = false;
    renderTimer = 0;
    assert(IsVfoSweep() == (kind == SWEEP_VFO) && initialCalibrationPending);
    assert(scanInfo.measurementsCount == 64 && ScanFrequencyAt(32) == 14500000);
}

static void check_vfo_tick(void)
{
    const unsigned before = page_blits;
    Tick();
    assert(page_blits == before + 1);
    assert(green == isListening && audio == isListening);
}

// VFO, MR and A-B open at the same level, on the first pass and only after
// the signal is confirmed.
static void test_capture(void)
{
    const unsigned levels[] = {9, 10, 12, 15, 22};
    for (unsigned kind = 0; kind < SWEEP_KINDS; ++kind)
    for (unsigned dir = 0; dir < 2; ++dir)
    for (unsigned k = 0; k < ARRAY_SIZE(levels); ++k)
    {
        start_capture(kind, dir);
        carrier = 14500000;
        carrier_raw = raw + 2 * levels[k];
        for (unsigned i = 0; i < 63; ++i)
        {
            check_vfo_tick();
            assert(initialCalibrationPending && !isListening);
        }
        check_vfo_tick();
        assert(!initialCalibrationPending && GetOpenLevel() == CalibrateRssi(raw) + 20);
        assert(peak.i == 32 && peak.f == carrier);
        assert(isListening == (levels[k] >= 10) && confirmations == isListening);
        if (isListening)
        {
            assert(tuned == carrier && scanInfo.i == 32);
            assert(regs[0x43] == 0x100 + settings.listenBw);
            check_vfo_tick(); // listening still transfers exactly one page
        }
        else
        {
            press(KEY_F, 4);
            for (unsigned i = 0; i < 63; ++i)
                check_vfo_tick();
            assert(isListening && tuned == carrier && GetOpenLevel() == CalibrateRssi(raw) + 18);
            press(KEY_STAR, 4);
            assert(GetOpenLevel() == CalibrateRssi(raw) + 20);
        }
    }

    // Adjacent carriers in either order. Choose the strongest at the end,
    // falling back to its weaker neighbour only if the first disappears.
    for (unsigned kind = 0; kind < SWEEP_KINDS; ++kind)
    for (unsigned dir = 0; dir < 2; ++dir)
    for (unsigned gone = 0; gone < 2; ++gone)
    {
        start_capture(kind, dir);
        carrier = 14500000;
        carrier_raw = raw + 60;
        other_freq = ScanFrequencyAt(33);
        other_raw = raw + 24;
        for (unsigned i = 0; i < 63; ++i)
        {
            check_vfo_tick();
            assert(!isListening);
        }
        if (gone)
            carrier_end_us = now_us;
        check_vfo_tick();
        assert(isListening && tuned == (gone ? other_freq : carrier));
        assert(peak.f == tuned && peak.i == 32 + gone && scanInfo.i == peak.i);
        assert(confirmations == 1 + gone);
    }

    // A lag longer than one LCD page can put a peak in the next bin.
    // Confirmation must reject that bin before lighting the LED.
    for (unsigned kind = 0; kind < SWEEP_KINDS; ++kind)
    for (unsigned dir = 0; dir < 2; ++dir)
    {
        start_capture(kind, dir);
        lag_us = 1450;
        carrier = 14500000;
        for (unsigned i = 0; i < 64; ++i)
            check_vfo_tick();
        assert(!isListening && confirmations == 1 && scanForward != dir);
        assert(scanInfo.i == (dir ? 62 : 1));
    }

    for (unsigned range = 0; range < 2; ++range)
    for (unsigned count = STEPS_256; count <= STEPS_2048; ++count)
    {
        start_vfo_test(count, true);
        if (range)
        {
            gScanRangeStop = GetFEnd();
            gScanRangeStart = windowStart;
            ConfigureSweep();
            RearmRuntimeState();
            newScanStart = false;
            assert(!IsVfoSweep() && scanInfo.measurementsCount == 16u << count);
        }
        const unsigned stride = interlaceStride;
        carrier = ScanFrequencyAt(60 * stride);
        other_freq = ScanFrequencyAt(61 * stride);
        other_raw = raw + 24;
        for (unsigned i = 0; i < 127; ++i)
            check_vfo_tick();
        carrier = other_freq = 0;
        check_vfo_tick();
        assert(!initialCalibrationPending && !isListening && confirmations == 2);
        assert(!newScanStart && interlacePhase == 1 && scanInfo.i == 1);
        carrier = ScanFrequencyAt(1 + 60 * stride);
        for (unsigned i = 0; i < 128; ++i)
            check_vfo_tick();
        assert(isListening && tuned == carrier && confirmations == 3);
    }

    // Noise only, with one conspicuously low bin and an excluded position.
    // The mean without the maximum must not follow the minimum.
    for (unsigned kind = 0; kind < SWEEP_KINDS; ++kind)
    {
        start_capture(kind, true);
        rssiHistory[7] = RSSI_MAX_VALUE;
        for (unsigned i = 0; i < 512; ++i)
        {
            raw = i % 64 == 5 ? 50 : 100 + i % 9;
            check_vfo_tick();
            assert(!isListening && !confirmations);
        }
        assert(GetOpenLevel() == CalibrateRssi(102) + 20);
    }
}

static void test_vfo_bursts(void)
{
    const unsigned durations_ms[] = {250, 500, 1000};
    const unsigned counts[] = {STEPS_64, STEPS_128, STEPS_256, STEPS_512, STEPS_2048};
    for (unsigned c = 0; c < ARRAY_SIZE(counts); ++c)
    for (unsigned d = 0; d < ARRAY_SIZE(durations_ms); ++d)
    {
        unsigned captures = 0;
        for (unsigned phase = 0; phase < 16; ++phase)
        {
            start_vfo_test(counts[c], true);
            carrier = 14500000;
            carrier_raw = raw + 24;
            carrier_start_us = phase * 25000;
            carrier_end_us = carrier_start_us + durations_ms[d] * 1000;
            while (!isListening && now_us < carrier_end_us)
                check_vfo_tick();
            if (isListening)
            {
                assert(tuned == carrier && peak.f == carrier);
                assert(tune_us + 1500 >= carrier_start_us && tune_us + 1500 < carrier_end_us);
                captures++;
            }
            else
                assert(phase != 0); // the center is sampled in the first phase
        }
        if (counts[c] == STEPS_64 || (counts[c] <= STEPS_128 && durations_ms[d] >= 500) ||
            (counts[c] <= STEPS_512 && durations_ms[d] == 1000))
            assert(captures == 16);
        fprintf(stdout, "VFO %ux, %u ms, simulated captures %u/16\n",
                16u << counts[c], durations_ms[d], captures);
    }
}

static void test_display(void)
{
    reset();
    uint8_t top[128];
    for (unsigned n = 1; n <= 128; ++n)
    {
        scanInfo.measurementsCount = n;
        for (unsigned i = 0; i < n; ++i)
            rssiHistory[i] = dbm2rssi(-90);
        for (unsigned i = 0; i < n; ++i)
        {
            unsigned x = n > 1 ? (127 * i + (n - 1) / 2) / (n - 1) : 0;
            // An isolated sample exactly on the opening line must reach it
            // at the arrow column, including when both neighbours are low.
            rssiHistory[i] = dbm2rssi(-55);
            settings.rssiTriggerLevel = rssiHistory[i] - LISTEN_OPEN_HYST_RSSI;
            BuildCurrentSpectrumTopY(top);
            assert(top[x] == Rssi2Y(GetOpenLevel()));
            peak.i = i;
            peak.f = ScanFrequencyAt(i);
            press(KEY_SIDE1, 4);
            assert(IsBlacklisted(i) && !peak.f);
            BuildCurrentSpectrumTopY(top);
            assert(top[x] == SPECTRUM_TOPY_SKIP);
            Render();
            assert(peakHoldY[x] == PEAK_HOLD_INIT);
            rssiHistory[i] = dbm2rssi(-90);
        }
    }
    for (unsigned count = STEPS_256; count <= STEPS_2048; count++)
    {
        SetScanGeometry(S_STEP_25_0kHz, count);
        RearmRuntimeState();
        const unsigned n = scanInfo.measurementsCount;
        for (unsigned i = 0; i < n; ++i)
        {
            unsigned x = 128 * i / n;
            peak.i = i;
            SetRssiHistory(i, dbm2rssi(-75));
            Render();
            assert(peakHoldY[x] == Rssi2Y(dbm2rssi(-75)));
            assert((gFrameBuffer[5][x] & 0x78) == 0x78);
            assert(gFrameBuffer[5][0] == 0xff && gFrameBuffer[5][127] == 0xff);
        }
    }
    SetScanGeometry(S_STEP_1_0kHz, STEPS_2048);
    for (unsigned x = 0; x < 128; x++)
    {
        UI_DisplayClear();
        DrawTicks();
        DrawArrow(x);
        assert(gFrameBuffer[5][64] == 0xff);
    }

    // A stable neighbour must not keep the other column's old maximum alive.
    for (unsigned i = 0; i < 2; i++)
    {
        memset(top, 10, sizeof(top));
        DrawSpectrumCurve(top);
        top[i] = 35;
        for (unsigned frame = 0; frame < PEAK_HOLD_DELAY; ++frame)
            DrawSpectrumCurve(top);
        assert(peakHoldY[i] == 10);
        DrawSpectrumCurve(top);
        assert(peakHoldY[i] == 12 && peakHoldY[!i] == 10);
    }

    // For 129 points only the first column is shared. For 256 all are.
    for (unsigned n = 129; n <= 256; n += 127)
    {
        scanInfo.measurementsCount = n;
        RearmRuntimeState();
        for (unsigned i = 0; i < n; i++)
            SetRssiHistory(i, dbm2rssi(-80));
        for (unsigned i = 0; i < 40; ++i)
        {
            peak.i = i;
            peak.f = ScanFrequencyAt(i);
            Blacklist();
            assert(IsBlacklisted(i));
            if (i >= 15)
                assert(!IsBlacklisted(i - 15));
            BuildCurrentSpectrumTopY(top);
            const bool shared = i == 0 || (n == 256 && i % 2 == 0);
            assert((top[GetHistorySlot(i)] != SPECTRUM_TOPY_SKIP) == shared);
        }
    }
    ToggleStepsCount();
    for (unsigned i = 0; i < 128; ++i)
        assert(!rssiHistory[i] && peakHoldY[i] == PEAK_HOLD_INIT);

    // Panning with UP/DOWN clears exclusions and replaces old peaks directly on
    // the first pass without blanking unswept columns or latching stale peak-hold.
    const StepsCount panCounts[] = {STEPS_16, STEPS_32, STEPS_64, STEPS_128, STEPS_256};
    for (unsigned ci = 0; ci < ARRAY_SIZE(panCounts); ++ci)
    {
        reset();
        SetScanGeometry(S_STEP_25_0kHz, panCounts[ci]);
        CenterVfoScanWindowOn(14512500);
        initialCalibrationPending = true;
        RearmRuntimeState();
        sweep();

        const unsigned n = scanInfo.measurementsCount;
        const unsigned passLen = MIN(n, 128u);
        const uint16_t noise = rssiHistory[0];
        const uint16_t oldPeak = dbm2rssi(-55);
        assert(oldPeak > noise + 20);

        // Blacklisted bin (SIDE1) is cleared on pan, while valid columns remain drawable.
        peak.i = 1;
        peak.f = ScanFrequencyAt(1);
        Blacklist();
        assert(IsBlacklisted(1));
        UpdateCurrentFreq(true);
        assert(!IsBlacklisted(1) && !peak.f && !blacklistFreqsIdx && historyReplace);
        for (unsigned j = 0; j < passLen; ++j)
            UpdateScan();
        assert(!historyReplace);

        // Inject a strong peak from the previous window, pan, and verify:
        // 1) no blank columns during mid-sweep renders,
        // 2) no stale peak-hold latched during historyReplace,
        // 3) old peak is overwritten directly (no (old+noise)/2 ghost decay),
        // 4) normal decay resumes after the first pass.
        rssiHistory[0] = oldPeak;
        UpdateCurrentFreq(true);
        assert(rssiHistory[0] == oldPeak && historyReplace);
        Render();
        assert(peakHoldY[0] == PEAK_HOLD_INIT);
        for (unsigned j = 0; j < passLen; ++j)
        {
            UpdateScan();
            BuildCurrentSpectrumTopY(top);
            for (unsigned x = 0; x < 128; ++x)
                assert(top[x] != SPECTRUM_TOPY_SKIP);
        }
        assert(!historyReplace && rssiHistory[0] == noise);
        Render();
        assert(peakHoldY[0] == Rssi2Y(noise));

        // After the first pass, normal attack/decay resumes (for >128 steps,
        // subsequent phases of the same sweep keep the column maximum and the
        // next sweep decays normally).
        rssiHistory[0] = oldPeak;
        if (n > 128)
        {
            SetRssiHistory(1, noise);
            assert(rssiHistory[0] == oldPeak);
            InitScanPosition();
        }
        SetRssiHistory(0, noise);
        assert(rssiHistory[0] == (oldPeak + noise) / 2);

        // Continuous held UP and DOWN through Tick(): multiple key repeats
        // advance the window and never blank out any column.
        for (int dir = 0; dir < 2; ++dir)
        {
            const uint32_t startBefore = windowStart;
            matrix = dir ? KEY_UP : KEY_DOWN;
            for (unsigned t = 0; t < passLen * 3 + 30; ++t)
            {
                Tick();
                BuildCurrentSpectrumTopY(top);
                for (unsigned x = 0; x < 128; ++x)
                    assert(top[x] != SPECTRUM_TOPY_SKIP);
            }
            const uint32_t moved = dir ? windowStart - startBefore : startBefore - windowStart;
            assert(moved >= 2 * settings.frequencyChangeStep);
            matrix = KEY_INVALID;
            Tick();
        }
    }
}

// Calibrate on flat noise in each kind of sweep.
static void start_sweep(unsigned kind, ScanStep step)
{
    reset();
    if (kind == SWEEP_RANGE)
    {
        // Up to 50001 points: no step is promoted.
        gScanRangeStart = 14500000;
        gScanRangeStop = 14550000;
    }
    if (kind == SWEEP_MR)
    {
        for (unsigned i = 0; i < 16; ++i)
            memory(i, 14500000 + 2500 * i, 1);
        ToggleSpectrumMode();
    }
    else
    {
        SetScanGeometry(step, STEPS_128);
        assert(effectiveStep == step);
        RearmRuntimeState();
    }
    assert(spectrumChannelMode == (kind == SWEEP_MR));
    sweep();
}

// Text rows (y 0..11) and the blank row below them, free of graph pixels.
static void check_text_rows(uint8_t text[2][LCD_WIDTH])
{
    assert(!memcmp(gFrameBuffer[0], text[0], LCD_WIDTH));
    for (unsigned x = 0; x < LCD_WIDTH; ++x)
        assert(!((gFrameBuffer[1][x] ^ text[1][x]) & 0x1f));
}

// Key 9 held to its limit sends every column to the top of the graph, which
// must still stop below the scan step and listen bandwidth text.
static void test_graph_labels(void)
{
    for (unsigned kind = 0; kind < SWEEP_KINDS; ++kind)
    for (unsigned step = 0; step < (kind == SWEEP_MR ? 1 : ARRAY_SIZE(scanStepValues)); ++step)
    for (unsigned bw = BK4819_FILTER_BW_WIDE; bw <= BK4819_FILTER_BW_NARROWER; ++bw)
    {
        start_sweep(kind, step);
        for (unsigned i = 0; i < bw; ++i)
            press(KEY_6, 4);
        assert(!bw || settings.listenBw == bw);

        // Reference: the text alone, without samples or trigger line.
        uint8_t text[2][LCD_WIDTH], left = 0, right = 0, below = 0;
        memset(rssiHistory, 0, sizeof(rssiHistory));
        settings.rssiTriggerLevel = RSSI_MAX_VALUE;
        Render();
        memcpy(text, gFrameBuffer, sizeof(text));
        for (unsigned x = 0; x < LCD_WIDTH; ++x)
        {
            left |= x < 28 ? text[1][x] : 0;
            right |= x >= 108 ? text[1][x] : 0;
            below |= text[1][x] & 0xf0;
        }
        assert(right && (left == 0) == (kind == SWEEP_MR) && !below);

        press(KEY_9, 64);
        assert(settings.dbMax == settings.dbMin + 10);
        for (unsigned i = 0; i < ARRAY_SIZE(rssiHistory); ++i)
            rssiHistory[i] = dbm2rssi(settings.dbMax);
        Render();
        check_text_rows(text);
        for (unsigned x = 0; x < LCD_WIDTH; ++x)
            assert(gFrameBuffer[1][x] & 0x20); // y 13

        // The trigger line at the top crosses the whole screen, also below
        // the text.
        memset(rssiHistory, 0, sizeof(rssiHistory));
        settings.rssiTriggerLevel = dbm2rssi(settings.dbMax);
        Render();
        check_text_rows(text);
        for (unsigned x = 0; x < LCD_WIDTH; ++x)
            assert(((gFrameBuffer[1][x] & 0x20) == 0) == (x & 1));
    }
}

// The opening line of the graph, or its mark on the fixed listen meter: at
// GetOpenLevel() while the trigger is inside the scale, nowhere above it.
static void check_open_line(void)
{
    const bool shown = !monitorMode && settings.rssiTriggerLevel <= dbm2rssi(settings.dbMax);
    const unsigned y = Rssi2Y(GetOpenLevel());
    const unsigned mark = 3 + Rssi2PX(GetOpenLevel(), 0, 121);
    memset(rssiHistory, 0, sizeof(rssiHistory));
    Render();
    for (unsigned x = 0; x < LCD_WIDTH; ++x)
    {
        if (currentState == STILL)
            assert((gFrameBuffer[2][x] == 0xff) == (shown && x == mark));
        else
            for (unsigned row = DrawingTopY; row <= SPECTRUM_GRAPH_BOTTOM_Y; ++row)
                assert((gFrameBuffer[row / 8][x] >> row % 8 & 1) ==
                       (shown && row == y && x % 2 == 0));
    }
}

// Measure the whole sweep, or the listened frequency, without opening RX.
static void check_silence(void)
{
    if (currentState == STILL)
        UpdateStill();
    else
    {
        InitScanPosition();
        sweep();
    }
    assert(!isListening && !audio);
}

static void press_scale(KEY_Code_t key, uint16_t trigger)
{
    const int top = settings.dbMax + (key == KEY_3 ? 5 : -5);
    press(key, 4);
    assert(settings.dbMax == clamp(top, settings.dbMin + 10, 10));
    assert(settings.rssiTriggerLevel == trigger);
    check_silence();
    check_open_line();
}

// Keys 3 and 9 change the scale only. The trigger stays where the calibration
// or * and F left it, also above the top of the graph.
static void test_scale_keys(void)
{
    for (unsigned kind = 0; kind < SWEEP_KINDS; ++kind)
    for (unsigned fixed = 0; fixed < 2; ++fixed)
    {
        start_sweep(kind, S_STEP_25_0kHz);
        const int top = settings.dbMax;
        const uint16_t trigger = settings.rssiTriggerLevel;
        const unsigned margin = 20; // hysteresis included
        assert(GetOpenLevel() == CalibrateRssi(raw) + margin);

        // One position 9 dB over the rest, as in a list with VHF and UHF. It
        // is under the opening level, but over the top of the smallest scale.
        other_freq = ScanFrequencyAt(5);
        other_raw = raw + 18;
        check_silence();
        assert(peak.f == other_freq);
        if (fixed)
        {
            press(KEY_PTT, 4);
            assert(currentState == STILL && tuned == other_freq);
            press(KEY_SIDE1, 4);
            assert(monitorMode);
            check_open_line();
            press(KEY_SIDE1, 4);
        }
        check_open_line();

        // Down to the limit, and once more there.
        while (settings.dbMax > settings.dbMin + 10)
            press_scale(KEY_9, trigger);
        press_scale(KEY_9, trigger);
        assert(trigger > dbm2rssi(settings.dbMax));

        // * and F still move the trigger 1 dB per press, never to the top of
        // the scale. The top rises until the line is back.
        for (unsigned up = 0; up < 2; ++up)
        {
            unsigned n = 0;
            while (settings.rssiTriggerLevel > dbm2rssi(settings.dbMax))
            {
                press(up ? KEY_STAR : KEY_F, 4);
                ++n;
                assert(settings.rssiTriggerLevel == trigger + (up ? 2 : -2) * (int)n);
                check_open_line();
            }
            assert(n && n <= 4);
            for (; n; --n)
                press(up ? KEY_F : KEY_STAR, 4);
            while (settings.dbMax > settings.dbMin + 10)
                press_scale(KEY_9, trigger);
        }

        // At the limit a signal opens RX at the calibrated level, not half a
        // dB below it, and the noise does not hold it open afterwards.
        carrier = other_freq;
        carrier_raw = raw + margin - 1;
        check_silence();
        carrier_raw = raw + margin;
        if (fixed)
            UpdateStill();
        else
        {
            InitScanPosition();
            for (unsigned i = 0; !isListening && i < 2 * scanInfo.measurementsCount; ++i)
                UpdateScan();
        }
        assert(isListening && audio && tuned == carrier);
        press(KEY_3, 4);
        press(KEY_9, 4);
        assert(settings.rssiTriggerLevel == trigger && isListening);
        carrier = 0;
        for (unsigned i = 0; isListening && i < 8; ++i)
        {
            listenT = 0;
            UpdateListening();
        }
        assert(!isListening && !audio);

        // Back up: the line returns at the same level.
        while (settings.dbMax < top)
            press_scale(KEY_3, trigger);
        assert(trigger <= dbm2rssi(settings.dbMax));
    }
}

// Run the first pass until it calibrates, with RX closed. Returns the
// positions it took.
static unsigned calibrate(void)
{
    unsigned positions = 0;
    while (initialCalibrationPending)
    {
        assert(!isListening && !newScanStart);
        UpdateScan();
        ++positions;
    }
    assert(!preventKeypress);
    return positions;
}

// A list or range that leaves few reads for the noise estimate.
static void test_short_calibration(void)
{
    const unsigned sizes[] = {1, 2, 3, 4, 10, 42, 63, 64};
    for (unsigned kind = SWEEP_RANGE; kind < SWEEP_KINDS; ++kind)
    for (unsigned k = 0; k < ARRAY_SIZE(sizes); ++k)
    for (unsigned busy = 0; busy <= MIN(sizes[k], 3u); ++busy)
    {
        const unsigned n = sizes[k];
        reset();
        gScanRangeStart = 14500000;
        gScanRangeStop = gScanRangeStart + (n - 1) * 2500;
        if (kind == SWEEP_MR)
        {
            gScanRangeStart = 0;
            for (unsigned i = 0; i < n; ++i)
                memory(i, 14500000 + 2500 * i, 1);
            ToggleSpectrumMode();
        }
        SetScanGeometry(S_STEP_25_0kHz, STEPS_16);
        RearmRuntimeState();
        newScanStart = false;
        assert(scanInfo.measurementsCount == n && !IsVfoSweep());

        // The noise starts 10 dB low for the first 3 reads: alone, they would
        // put the trigger under it. A channel may be on the air (first, middle
        // or last): read once per pass, it stays out of the mean.
        dip_end_us = now_us + 3 * LCD_PAGE_US + 1;
        if (busy)
            carrier = ScanFrequencyAt(busy == 1 ? 0 : busy == 2 ? n / 2 : n - 1);
        calibrate();
        assert(spi_rssi_reads >= 2 * 64 && spi_rssi_reads <= 2 * 64 + 2 * n + 4);
        const int level = GetOpenLevel() - (CalibrateRssi(raw) + 20);
        if (n == 1 && busy)
            assert(level == 150); // a lone carrier cannot be told from noise
        else
            assert(level >= -2 && level <= 0 && isListening == (busy != 0));
        assert(!isListening || tuned == carrier);
    }

    // VFO still reads each position once, also in its smallest window.
    start_vfo_test(STEPS_16, true);
    assert(calibrate() == 16 && spi_rssi_reads == 2 * 16);
}

// Flat noise in a list with two bands, VHF gap dB over UHF.
static void start_mixed_list(unsigned uhf, unsigned vhf, int gap)
{
    reset();
    dBmCorrTable[BAND6_400MHz] = -10;
    dBmCorrTable[BAND3_137MHz] = gap - 10;
    for (unsigned i = 0; i < uhf + vhf; ++i)
        memory(i, i < uhf ? 43300000 + 1250 * i : 14500000 + 1250 * i, 1);
    ToggleSpectrumMode();
    newScanStart = false;
    assert(scanInfo.measurementsCount == uhf + vhf);
}

static void test_band_noise(void)
{
    int8_t original[7];
    memcpy(original, dBmCorrTable, sizeof(original));

    // The line is 10 dB over the noisiest band, and never over the +22 dB
    // from the mean of 0.4.6. A band already over that is taken for signals.
    const unsigned mixes[][2] = {{20, 6}, {6, 20}, {20, 1}, {1, 20}, {2, 1}, {1, 1}, {116, 12}};
    for (unsigned m = 0; m < ARRAY_SIZE(mixes); ++m)
    for (int gap = -30; gap <= 30; ++gap)
    {
        const int uhf = mixes[m][0], vhf = mixes[m][1];
        start_mixed_list(uhf, vhf, gap);
        calibrate();
        const int uhfNoise = raw + 2 * (RSSI_BIAS_DBM - 170), vhfNoise = uhfNoise + 2 * gap;
        const int noisy = MAX(uhfNoise, vhfNoise), quiet = MIN(uhfNoise, vhfNoise);
        const int limit = (uhf * uhfNoise + vhf * vhfNoise - noisy) / (uhf + vhf - 1) + 44;
        assert(GetOpenLevel() == MIN((noisy < limit ? noisy : quiet) + 20, limit));
        for (unsigned i = 0; noisy < limit && i < 4u * (uhf + vhf); ++i)
        {
            if (newScanStart)
                InitScanPosition();
            newScanStart = false;
            UpdateScan();
            assert(!isListening && !confirmations);
        }
    }

    // VFO keeps the mean, also in a window across a band edge.
    reset();
    dBmCorrTable[BAND2_108MHz] = -10;
    dBmCorrTable[BAND3_137MHz] = -7;
    SetScanGeometry(S_STEP_25_0kHz, STEPS_64);
    CenterVfoScanWindowOn(13700000);
    RearmRuntimeState();
    newScanStart = false;
    calibrate();
    assert(bandStats[BAND2_108MHz].count == 32 && bandStats[BAND3_137MHz].count == 32);
    assert(GetOpenLevel() == raw + 2 * (RSSI_BIAS_DBM - 170) + (32 * 6 - 6) / 63 + 20);

    // One or two strong stations alone in their band do not raise the line,
    // and open on the same pass.
    for (unsigned stations = 1; stations <= 2; ++stations)
    {
        start_mixed_list(10, stations, 0);
        carrier = 14500000 + 1250 * 10;
        other_freq = stations > 1 ? 14500000 + 1250 * 11 : 0;
        carrier_raw = raw + 120;
        other_raw = raw + 100;
        calibrate();
        assert(GetOpenLevel() == raw + 2 * (RSSI_BIAS_DBM - 170) + 20);
        assert(isListening && tuned == carrier);
    }

    // A weak station (15 dB) alone in its band cannot be told from the noise of
    // that band. The line goes up, but not past the limit.
    start_mixed_list(10, 1, 0);
    carrier = 14500000 + 1250 * 10;
    carrier_raw = raw + 30;
    calibrate();
    assert(GetOpenLevel() == raw + 2 * (RSSI_BIAS_DBM - 170) + 44 && !isListening);

    // Over 128 channels every phase is read first: the noisy band is only in
    // the second one here, on odd positions. A signal heard in the first one
    // opens at the end of the pass, if it is still there.
    for (unsigned busy = 0; busy < 3; ++busy)
    {
        reset();
        dBmCorrTable[BAND6_400MHz] = -10;
        dBmCorrTable[BAND3_137MHz] = 2;
        for (unsigned i = 0; i < 130; ++i)
            memory(i, (i % 40 == 5 ? 14500000 : 43300000) + 1250 * i, 1);
        ToggleSpectrumMode();
        newScanStart = false;
        assert(interlaceStride == 2);
        carrier = busy ? 43300000 + 1250 * 10 : 0;
        for (unsigned i = 0; i < 129; ++i)
        {
            UpdateScan();
            assert(initialCalibrationPending && !isListening && !confirmations);
        }
        if (busy == 2)
            carrier = 0;
        UpdateScan();
        assert(!initialCalibrationPending && confirmations == (busy != 0));
        assert(GetOpenLevel() == raw + 2 * (RSSI_BIAS_DBM - 158) + 20);
        assert(isListening == (busy == 1) && (!isListening || tuned == carrier));
    }
    memcpy(dBmCorrTable, original, sizeof(original));
}

// A-B over 128 points opens on the first phase. The 350 MHz gap can leave a
// phase with no reads at all, or too few to set the trigger.
static void test_range_calibration(void)
{
    reset();
    gScanRangeStart = 11800000;
    gScanRangeStop = 13700000;
    SetScanGeometry(S_STEP_25_0kHz, STEPS_64);
    RearmRuntimeState();
    newScanStart = false;
    carrier = ScanFrequencyAt(60 * interlaceStride);
    carrier_raw = raw + 20;
    calibrate();
    assert(isListening && tuned == carrier && interlacePhase == 0 && scanInfo.i == peak.i);
    assert(GetOpenLevel() == CalibrateRssi(raw) + 20 && spi_rssi_reads == 2 * 128);

    const struct { uint32_t start, stop, signal; unsigned samples, positions; } ranges[] = {
        {36000000, 40010000, 40005000, 5, 1605},  // the first phase is all in the gap
        {34990000, 40010000, 34990000, 9, 2009},  // one read in it, on a station
        {34000000, 41000000, 40500000, 801, 256}, // 37 in it, enough after the second
    };
    for (unsigned r = 0; r < ARRAY_SIZE(ranges); ++r)
    for (unsigned busy = 0; busy < 2; ++busy)
    {
        reset();
        gSetting_350EN = false;
        gScanRangeStart = ranges[r].start;
        gScanRangeStop = ranges[r].stop;
        SetScanGeometry(S_STEP_25_0kHz, STEPS_64);
        RearmRuntimeState();
        newScanStart = false;
        assert(scanInfo.sampleCount == ranges[r].samples && interlaceStride > 1);
        carrier = busy ? ranges[r].signal : 0;
        assert(calibrate() == ranges[r].positions && spi_rssi_reads >= 2 * 64);
        // 174-350 MHz reads 2 dB over 400-470 MHz with the same raw noise.
        const int band = ranges[r].start < 35000000 ? BAND4_174MHz : BAND6_400MHz;
        assert(GetOpenLevel() == raw + 2 * (RSSI_BIAS_DBM - 160 + dBmCorrTable[band]) + 20);
        assert(isListening == busy || ranges[r].samples > 64);
        while (busy && !isListening) // in the same pass
        {
            assert(!newScanStart);
            UpdateScan();
        }
        assert(isListening == busy && (!busy || tuned == carrier));
    }

    // All inside the gap: nothing to read, the keys come back and RX stays
    // closed. 350 En turned on meanwhile (CHIRP) must not lock the loop.
    for (unsigned enable = 0; enable < 2; ++enable)
    {
        reset();
        gSetting_350EN = false;
        gScanRangeStart = 36000000;
        gScanRangeStop = 36100000;
        SetScanGeometry(S_STEP_25_0kHz, STEPS_64);
        RearmRuntimeState();
        newScanStart = false;
        assert(scanInfo.measurementsCount == 41 && !scanInfo.sampleCount);
        const uint16_t trigger = settings.rssiTriggerLevel;
        gSetting_350EN = enable;
        assert(calibrate() == 41 && !isListening);
        assert(spi_rssi_reads == enable * 41 * 2 * 64);
        assert((settings.rssiTriggerLevel == trigger) == !enable);
    }
}

static void test_seek(void)
{
    reset();
    for (int i = 0; i < 130; ++i)
        memory(i, 14500000 + 100 * i, 1);
    ToggleSpectrumMode();
    sweep();
    for (int dir = 0; dir < 2; dir++)
    {
        carrier = 14500000;
        InitScanPosition();
        for (unsigned i = 0; !isListening && i < 130; ++i)
            UpdateScan();
        assert(isListening && peak.i == 0);
        press(dir ? KEY_UP : KEY_DOWN, 4);
        assert(!isListening && scanInfo.seekSkip == 1);
        const unsigned target = dir ? 1 : 129;
        carrier = 14500000 + 100 * target;
        for (unsigned i = 0; !isListening && i < 4; ++i)
            UpdateScan();
        assert(isListening && tuned == carrier && peak.i == target);
        press(KEY_SIDE1, 4);
        assert(!isListening && IsBlacklisted(target));
    }

    // From channel 4 of 9, on the air. The next one, x, drops between its
    // read and the check: the seek goes on in the same direction, neither
    // back to 4 nor to the excluded channel after x, up to the next signal.
    for (int dir = -1; dir <= 1; dir += 2)
    for (unsigned gap = 1; gap <= 4; ++gap)
    {
        reset();
        for (int i = 0; i < 9; ++i)
            memory(i, 14500000 + 2500 * i, 1);
        ToggleSpectrumMode();
        sweep();
        const unsigned x = 4 + dir * (int)gap, next = 4 - dir * 2;
        const unsigned excluded = gap < 4 ? x + dir : 4 - dir * 4;
        carrier = 14500000 + 2500 * 4;
        InitScanPosition();
        for (unsigned i = 0; !isListening && i < 18; ++i)
            UpdateScan();
        assert(isListening && peak.i == 4);
        rssiHistory[excluded] = RSSI_MAX_VALUE;
        press(dir > 0 ? KEY_UP : KEY_DOWN, 4);
        assert(!isListening && scanInfo.seekSkip == 5);
        carrier = 14500000 + 2500 * x;
        other_freq = 14500000 + 2500 * next;
        other_raw = raw + 24;
        confirmations = 0;
        while (!isListening)
        {
            assert(!newScanStart && scanInfo.seekSkip == 5);
            if (scanInfo.i == x)
                carrier_end_us = now_us + LCD_PAGE_US + 1;
            UpdateScan();
        }
        assert(tuned == other_freq && peak.i == next && scanInfo.i == next);
        // x again at the end of the list, as the strongest read of that pass.
        assert(confirmations == 3);
    }
}

// MR listens with the modulation and bandwidth of the channel it opened, and
// the sweep gets its own back when the signal ends.
static void test_channel_profile(void)
{
    reset();
    for (unsigned i = 0; i < 15; ++i)
        memory(i, 14500000 + 2500 * i, 1);
    memory(MR_CHANNEL_LAST, 14500000 + 2500 * 15, 1); // AM, narrow
    ToggleSpectrumMode();
    newScanStart = false;
    const uint16_t filter = regs[0x43];
    carrier = ScanFrequencyAt(15);
    calibrate();
    assert(isListening && tuned == carrier && settings.modulationType == MODULATION_AM);
    assert(settings.listenBw == BK4819_FILTER_BW_NARROW);
    assert(regs[0x43] == 0x100 + BK4819_FILTER_BW_AM); // as on the main screen
    // Key 6 during the reception: 6.25k, 25k and 12.5k again.
    static const uint8_t filters[] = {BK4819_FILTER_BW_AM, BK4819_FILTER_BW_WIDE, BK4819_FILTER_BW_AM};
    for (unsigned i = 0; i < ARRAY_SIZE(filters); ++i)
    {
        press(KEY_6, 4);
        assert(isListening && regs[0x43] == 0x100 + filters[i]);
    }
    spectrumMrBwFixed = false;
    carrier = 0;
    for (unsigned i = 0; isListening && i < 200; ++i)
        Tick();
    assert(!isListening && settings.modulationType == MODULATION_FM);
    assert(settings.listenBw == BK4819_FILTER_BW_WIDE && regs[0x43] == filter);
}

// Every register RADIO_SetModulation() owns, by modulation and SetRxA profile.
// Each state is entered from every other one: nothing may be left behind.
typedef struct {
    ModulationMode_t modulation;
    uint8_t profile;
    uint16_t r42, r2a, r2b, r2f, r54, r55;
} Demodulator_t;

static const Demodulator_t demodulators[] = {
    {MODULATION_FM,  0, 0x6B5A, 0x7400, 0x0000, 0x9890, 0x9009, 0x3200}, // FLAT
    {MODULATION_FM,  1, 0x6B5A, 0x7400, 0x0000, 0x9890, 0x9009, 0x33A9}, // CLEAN
    {MODULATION_FM,  2, 0x6B5A, 0x7400, 0x0000, 0x9890, 0x9009, 0x3600}, // MID
    {MODULATION_FM,  3, 0x6B5A, 0x7400, 0x0000, 0x9890, 0x8546, 0x3AF0}, // BOOST
    {MODULATION_FM,  4, 0x6B5A, 0x7400, 0x0000, 0x9890, 0x8566, 0x3D00}, // MAX
    {MODULATION_AM,  0, 0x6F5C, 0x7434, 0x0300, 0x9990, 0x9009, 0x31A9}, // SHARP
    {MODULATION_AM,  1, 0x6F5C, 0x7434, 0x0500, 0x9990, 0x9009, 0x31A9}, // STOCK
    {MODULATION_AM,  2, 0x6F5C, 0x7434, 0x0300, 0x9990, 0x8846, 0x38C0}, // OPEN
    {MODULATION_AM,  3, 0x6F5C, 0x7434, 0x0400, 0x9990, 0x9009, 0x31A9}, // SOFT
    // USB: the AM block. With SOFT, what the UV-K10 Pro firmware writes for SSB.
    {MODULATION_USB, 0, 0x6F5C, 0x7434, 0x0300, 0x9990, 0x9009, 0x31A9}, // SHARP
    {MODULATION_USB, 1, 0x6F5C, 0x7434, 0x0500, 0x9990, 0x9009, 0x31A9}, // STOCK
    {MODULATION_USB, 2, 0x6F5C, 0x7434, 0x0300, 0x9990, 0x8846, 0x38C0}, // OPEN
    {MODULATION_USB, 3, 0x6F5C, 0x7434, 0x0400, 0x9990, 0x9009, 0x31A9}, // SOFT
};

static void set_demodulator(const Demodulator_t *d)
{
    if (d->modulation == MODULATION_FM)
        gSetting_set_audio_fm = d->profile;
    else
        gSetting_set_audio_am = d->profile;
    RADIO_SetModulation(d->modulation);
}

static void check_demodulator(const Demodulator_t *d)
{
    const bool usb = d->modulation == MODULATION_USB;
    assert(regs[0x31] == (0x2088 | (d->modulation != MODULATION_FM))); // the other bits belong to others
    assert(regs[0x42] == d->r42 && regs[0x2A] == d->r2a);
    assert(regs[0x2B] == d->r2b && regs[0x2F] == d->r2f);
    assert(regs[0x54] == d->r54 && regs[0x55] == d->r55);
    assert(regs[0x3D] == (usb ? 0 : 0x2AAB));
    assert(af_route == (usb ? BK4819_AF_BASEBAND2 : BK4819_AF_FM));
    assert(regs[0x73] == (0x4681 | (d->modulation == MODULATION_FM ? 0 : 0x10))); // AFC off
    assert(regs[0x48] == 0xB3AF);                                                // DAC 0xF
    assert(regs[0x28] == (0x0A40 | (gSetting_set_rxg ? 0x100 : 0)));             // noise gate
}

// What check_demodulator() expects to find untouched.
static void set_chip_defaults(void)
{
    regs[0x31] = 0x2088;
    regs[0x28] = 0x0A40;
    regs[0x48] = 0xB3A0;
    regs[0x73] = 0x4681;
}

static void test_demodulators(void)
{
    reset();
    set_chip_defaults();
    for (unsigned from = 0; from < ARRAY_SIZE(demodulators); ++from)
        for (unsigned to = 0; to < ARRAY_SIZE(demodulators); ++to)
        {
            gSetting_set_rxg = (from ^ to) & 1;
            set_demodulator(&demodulators[from]);
            check_demodulator(&demodulators[from]);
            // TX can start on another VFO with no other setup in between.
            gSetting_set_audio_fm = demodulators[to].profile % 5;
            hide_am_bit = to & 1;
            RADIO_SetTxParameters();
            hide_am_bit = false;
            check_demodulator(demodulators[from].modulation == MODULATION_FM
                              ? &demodulators[from] : &demodulators[gSetting_set_audio_fm]);
            assert(regs[0x43] == 0x100 + BK4819_FILTER_BW_WIDE);
            set_demodulator(&demodulators[to]);
            check_demodulator(&demodulators[to]);
        }
    gSetting_set_rxg = true;
    gSetting_set_audio_fm = gSetting_set_audio_am = 0;
}

// MR sweeps a list with the FM receiver, whatever channel F+5 was pressed on,
// and listens with the modulation of the channel it opened.
static bool mr_session;
static unsigned mr_reads;
static void check_mr_sweep(void)
{
    if (!mr_session || !spectrumChannelMode || currentState != SPECTRUM || isListening)
        return;
    check_demodulator(&demodulators[0]); // FM, FLAT
    assert(!audio && settings.modulationType == MODULATION_FM);
    assert(regs[0x43] == (uint8_t)scanStepBWRegValues[effectiveStep]);
    ++mr_reads;
}

// Channels 0-2 in list 1 (airband), 10-12 in list 2 (HAM): FM, AM and USB.
static const Demodulator_t *const receivers[] = {&demodulators[0], &demodulators[5], &demodulators[9]};
static uint32_t mr_frequency(unsigned list, unsigned i)
{
    return (list == 1 ? 11800000 : i == 1 ? 14500000 : 43300000) + 2500 * i;
}

static void sweep_mr_list(unsigned list)
{
    assert(spectrumChannelMode && spectrumList == list && scanInfo.measurementsCount == 3);
    const unsigned reads = mr_reads;
    for (unsigned i = 0; i < 400; ++i)
        Tick();
    assert(mr_reads > reads + 100 && !isListening && !initialCalibrationPending);
}

static void hear_mr_channel(unsigned list, unsigned i)
{
    carrier = mr_frequency(list, i);
    for (unsigned t = 0; !isListening && t < 100; ++t)
        Tick();
    assert(isListening && audio && tuned == carrier && peak.i == i);
    check_demodulator(receivers[i]);
    assert(settings.modulationType == receivers[i]->modulation);
}

static void mr_receiver_session(void)
{
    session = NULL;
    sweep_mr_list(1);
    for (unsigned i = 0; i < ARRAY_SIZE(receivers); ++i)
    {
        // The signal ends.
        hear_mr_channel(1, i);
        carrier = 0;
        for (unsigned t = 0; isListening && t < 200; ++t)
            Tick();
        sweep_mr_list(1);

        // Seek with UP and DOWN, then SIDE1.
        const KEY_Code_t leave[] = {KEY_UP, KEY_DOWN, KEY_SIDE1};
        for (unsigned k = 0; k < ARRAY_SIZE(leave); ++k)
        {
            hear_mr_channel(1, i);
            carrier = 0;
            press(leave[k], 4);
            sweep_mr_list(1);
        }

        // Long MENU, which also brings the excluded channel back; key 4 to the
        // other list and back, with RX open and closed; VFO and back.
        press(KEY_MENU, 48);
        sweep_mr_list(1);
        hear_mr_channel(1, i);
        carrier = 0;
        press(KEY_MENU, 48);
        sweep_mr_list(1);
        hear_mr_channel(1, i);
        carrier = 0;
        press(KEY_4, 4);
        sweep_mr_list(2);
        hear_mr_channel(2, i);
        carrier = 0;
        while (spectrumList != 1)
            press(KEY_4, 4);
        sweep_mr_list(1);
        hear_mr_channel(1, i);
        press(KEY_MENU, 4);
        assert(!spectrumChannelMode && settings.modulationType == receivers[i]->modulation);
        check_demodulator(receivers[i]);
        carrier = 0;
        press(KEY_MENU, 4);
        while (spectrumList != 1)
            press(KEY_4, 4);
        sweep_mr_list(1);

        // The fixed listen keeps the channel's receiver, open or closed.
        for (unsigned closed = 0; closed < 2; ++closed)
        {
            hear_mr_channel(1, i);
            press(KEY_PTT, 4);
            check_demodulator(receivers[i]);
            if (closed)
                carrier = 0;
            for (unsigned t = 0; t < 200; ++t)
                Tick();
            assert(currentState == STILL && isListening == !closed && audio == !closed);
            check_demodulator(receivers[i]);
            carrier = 0;
            press(KEY_EXIT, 4);
            sweep_mr_list(1);
        }
    }
    carrier = 0;
    press(KEY_EXIT, 4);
    assert(!isInitialized && !audio);
}

// VFO and A-B sweep with the VFO's modulation: on entry, and again after key 0
// changed it and long MENU reset it during a reception.
static void vfo_receiver_session(void)
{
    session = NULL;
    const Demodulator_t *own = receivers[gTxVfo->Modulation];
    check_demodulator(own);
    for (unsigned changes = 0; changes < 3; ++changes)
    {
        assert(!spectrumChannelMode && settings.modulationType == own->modulation);
        for (unsigned i = 0; i < changes; ++i)
            press(KEY_0, 4);
        carrier = 14512500;
        for (unsigned t = 0; !isListening && t < 400; ++t)
            Tick();
        assert(isListening && audio);
        press(KEY_MENU, 48);
        assert(!isListening && !audio);
        check_demodulator(own);
        carrier = 0;
    }
    press(KEY_EXIT, 4);
}

static void test_sweep_receiver(void)
{
    for (unsigned from = 0; from < ARRAY_SIZE(receivers); ++from)
    for (unsigned range = 0; range < 2; ++range)
    {
        reset();
        set_chip_defaults();
        gTxVfo->Modulation = receivers[from]->modulation;
        if (range)
        {
            gScanRangeStart = 14500000;
            gScanRangeStop = 14550000;
        }
        session = vfo_receiver_session;
        run(NULL);
    }

    for (unsigned from = 0; from < ARRAY_SIZE(receivers); ++from)
    {
        reset();
        set_chip_defaults();
        for (unsigned list = 1; list <= 2; ++list)
            for (unsigned i = 0; i < ARRAY_SIZE(receivers); ++i)
            {
                VFO_Info_t v;
                RADIO_InitInfo(&v, 10 * (list - 1) + i, mr_frequency(list, i));
                v.SCANLIST_PARTICIPATION = list;
                v.Modulation = receivers[i]->modulation;
                SETTINGS_SaveChannel(v.CHANNEL_SAVE, 0, &v, 2);
            }
        gEeprom.ScreenChannel[0] = gEeprom.MrChannel[0] = from;
        RADIO_ConfigureChannel(0, VFO_CONFIGURE_RELOAD);
        assert(gTxVfo->Modulation == receivers[from]->modulation);
        mr_reads = 0;
        mr_session = true;
        session = mr_receiver_session;
        run(NULL);
        mr_session = false;
        assert(mr_reads > 5000);
    }
}

// The SetRxA choices share one byte and survive a power cycle.
static void test_profile_storage(void)
{
    reset();
    SETTINGS_InitEEPROM(); // stamp the flash: a first install sets its own profile
    for (unsigned fm = 0; fm < 5; ++fm)
        for (unsigned am = 0; am < ARRAY_SIZE(gSubMenu_SET_AUD_AM); ++am)
        {
            gSetting_set_audio_fm = fm;
            gSetting_set_audio_am = am;
            SETTINGS_SaveSettings();
            gSetting_set_audio_fm = gSetting_set_audio_am = 0xFF;
            SETTINGS_InitEEPROM();
            assert(gSetting_set_audio_fm == fm && gSetting_set_audio_am == am);
        }
    flash[0xA000] = 0xFF; // erased: the defaults
    SETTINGS_InitEEPROM();
    assert(!gSetting_set_audio_fm && !gSetting_set_audio_am);
}

// The settings that a first install writes: byte by byte, the bits that belong
// to them. Everything else in the sector goes on as an upgrade leaves it.
static uint8_t first_install_bits(uint32_t addr, uint8_t before)
{
    switch (addr)
    {
        case 0xA000: return 0xF0;            // SetRxA in AM and USB, not in FM
        case 0xA008:                         // BLMin, BLMax
        case 0xA00A: case 0xA00C:            // RxMode
        case 0xA0A8 ... 0xA0AC:              // Beep, M Long, F1 and F2
        case 0xA0C0:                         // SetRxG
        case 0xA131: case 0xA132:            // PriCh1
        case 0xA150: return 0xFF;            // F Lock
        case 0xA130: return 0x80;            // ScPri
        case 0xA15C: return 0x01;            // SetTmr, not SetOff
        case 0xA15D: return 0xCF;            // SetMet, SetGUI, SetCtr
        case 0xA15F: return before == 0xFF ? 0xFF : 0; // see SetMet when loading
        default: return 0;
    }
}

// Coming from another firmware, or from erased flash (new radio, Reset ALL),
// the radio starts with the defaults below. A KLEANFW upgrade keeps them all,
// with the old fallbacks for a radio that never saved its settings.
static void test_first_install(void)
{
    static const char upgrades[][16] = {"v0.3.3", "KLEANFW v0.4.0", "KLEANFW v0.5.0"};
    static const char others[][16] = {"v3.6.2", "v5.7.0", "", "\xff\xff\xff\xff\xff\xff\xff\xff"};
    enum { SECTOR = 0xA000, STAMP = 0xA160, SIZE = STAMP - SECTOR };
    static uint8_t start[sizeof(flash)], kept[SIZE];

    for (unsigned seed = 0; seed <= 200; ++seed)
    {
        reset();
        srand(seed);
        for (unsigned i = SECTOR; i < STAMP; ++i)
            flash[i] = seed ? rand() : 0xFF;
        memcpy(start, flash, sizeof(flash));

        for (unsigned i = 0; i < ARRAY_SIZE(upgrades) + ARRAY_SIZE(others); ++i)
        {
            const bool first = i >= ARRAY_SIZE(upgrades);
            memcpy(flash, start, sizeof(flash));
            memcpy(flash + STAMP, first ? others[i - ARRAY_SIZE(upgrades)] : upgrades[i], 16);
            MR_InitChannelAttributesCache();
            SETTINGS_InitEEPROM();
            if (i == 0)
                memcpy(kept, flash + SECTOR, SIZE);
            assert(gSetting_set_rxg == (first || start[0xA0C0]));
            for (unsigned a = SECTOR; a < STAMP; ++a)
                assert(!((flash[a] ^ kept[a - SECTOR]) & (first ? ~first_install_bits(a, start[a]) : 0xFF)));

            if (first)
            {
                assert(gEeprom.KEY_1_SHORT_PRESS_ACTION == ACTION_OPT_MONITOR);
                assert(gEeprom.KEY_1_LONG_PRESS_ACTION == ACTION_OPT_SCRAMBLE);
                assert(gEeprom.KEY_2_SHORT_PRESS_ACTION == ACTION_OPT_COMPANDER_RX);
                assert(gEeprom.KEY_2_LONG_PRESS_ACTION == ACTION_OPT_WN);
                assert(gEeprom.KEY_M_LONG_PRESS_ACTION == ACTION_OPT_SWITCH_DEMODUL);
                assert(gEeprom.DUAL_WATCH == DUAL_WATCH_FULL && gEeprom.CROSS_BAND_RX_TX);
                assert(gEeprom.BACKLIGHT_MIN == 0 && gEeprom.BACKLIGHT_MAX == 1);
                assert(!gEeprom.BEEP_CONTROL && !gSetting_set_tmr);
                assert(flash[0xA0C0] == 1);
                assert(gSetting_set_audio_am == 3);           // SOFT
                assert(gSetting_set_met && !gSetting_set_gui); // CLASSIC, TINY
                assert((flash[0xA15D] & 0x0F) == 10);         // SetCtr: this build has no ENABLE_FEAT_F4HWN_CTR to load it
            }
            else if (seed == 0) // never saved
            {
                assert(gEeprom.KEY_1_LONG_PRESS_ACTION == ACTION_OPT_NONE);
                assert(gEeprom.BACKLIGHT_MIN == 0 && gEeprom.BACKLIGHT_MAX == 10);
                assert(gEeprom.BEEP_CONTROL && gSetting_set_tmr);
                assert(gSetting_set_audio_am == 0);           // SHARP
                assert(!gSetting_set_met && gSetting_set_gui); // TINY, CLASSIC
                assert((flash[0xA15D] & 0x0F) == 15);         // SetCtr
            }
            else // the hook left them as they were
                for (unsigned a = SECTOR; a < STAMP; ++a)
                    assert(!((flash[a] ^ start[a]) & first_install_bits(a, start[a])));

            // From now on it is a KLEANFW like any other.
            static uint8_t after[sizeof(flash)];
            memcpy(after, flash, sizeof(flash));
            SETTINGS_InitEEPROM();
            assert(!memcmp(after, flash, sizeof(flash)));
        }
    }
}

// F+1 on the 470 MHz band: RX and TX go to 1 GHz, the selection stays and
// nothing is saved.
static void test_jump_to_1ghz(void)
{
    for (unsigned slot = 0; slot < 4; ++slot)
        for (unsigned reverse = 0; reverse < 2; ++reverse)
        {
            reset();
            gEeprom.DUAL_WATCH = DUAL_WATCH_FULL;
            for (unsigned i = 0; i < 2; ++i)
            {
                memory(i + 40, 14512500, 1);
                gEeprom.SCANLIST_PRIORITY_CH[i] = i + 40;
            }
            for (unsigned i = 0; i < slot; ++i)
                assert(APP_FullWatchSelectNextTx());
            VFO_Info_t *const v = gTxVfo;
            RADIO_InitInfo(v, FREQ_CHANNEL_FIRST + BAND7_470MHz, 50000000);
            v->freq_config_RX.CodeType = CODE_TYPE_CONTINUOUS_TONE;
            v->FrequencyReverse = reverse;
            v->TX_OFFSET_FREQUENCY_DIRECTION = reverse ? TX_OFFSET_FREQUENCY_DIRECTION_SUB : TX_OFFSET_FREQUENCY_DIRECTION_OFF;
            v->TX_OFFSET_FREQUENCY = 500000;
            RADIO_RefreshFrequencies(v);
            static uint8_t before[sizeof(flash)];
            memcpy(before, flash, sizeof(flash));
            register_setups = 0;

            gWasFKeyPressed = true;
            MAIN_ProcessKeys(KEY_1, true, false);
            MAIN_ProcessKeys(KEY_1, false, false);
            finish_key();
            assert(gTxVfo == v && gRxVfo == v && register_setups == 1); // retuned
            assert(v->pRX->Frequency == 100000000 && v->pTX->Frequency == 100000000);
            assert(v->pRX->CodeType == CODE_TYPE_OFF);
            assert(gVfoConfigureMode == VFO_CONFIGURE_NONE);
            assert(!memcmp(before, flash, sizeof(flash)));

            // The next one leaves the band.
            gWasFKeyPressed = true;
            MAIN_ProcessKeys(KEY_1, true, false);
            MAIN_ProcessKeys(KEY_1, false, false);
            assert(gTxVfo->Band == BAND1_50MHz);
        }
    reset();
}

static void main_key(KEY_Code_t key, bool f, bool held)
{
    gWasFKeyPressed = f;
    MAIN_ProcessKeys(key, true, false);
    if (held)
        MAIN_ProcessKeys(key, true, true);
    MAIN_ProcessKeys(key, false, held);
    finish_key();
}

enum { MEMORY, VFO_145, VFO_500, RANGE, KINDS };
static const uint32_t scan_channels[] = {14652500, 14730000, 14690000, 14710000};

// Channels 11 to 14, both VFOs with a tone and an offset, and a scan to start
// on VFO A: from channel 12, or from a frequency. Returns where it starts.
static uint32_t scan_setup(unsigned kind, unsigned mode, bool reverse)
{
    const uint32_t start = kind == MEMORY ? scan_channels[1] : kind == VFO_500 ? 50000000 : 14500000;

    gScheduleVfoSave = true;
    SETTINGS_SaveVfoIndicesFlush(); // nothing pending from the case before
    reset();
    gEeprom.VFO_OPEN = true;
    gEeprom.SCAN_LIST_DEFAULT = 1;
    gEeprom.CHAN_1_CALL = 12;
    for (unsigned j = 0; j < ARRAY_SIZE(scan_channels); ++j)
        memory(j + 10, scan_channels[j], 1);
    for (unsigned j = 0; j < 2; ++j)
    {
        VFO_Info_t *const v = &gEeprom.VfoInfo[j];
        const uint32_t f = j ? 43350000 : kind == VFO_500 ? start : 14500000;
        RADIO_InitInfo(v, FREQ_CHANNEL_FIRST + FREQUENCY_GetBand(f), f);
        v->freq_config_RX.CodeType = v->freq_config_TX.CodeType = CODE_TYPE_CONTINUOUS_TONE;
        v->freq_config_RX.Code = 8;
        v->TX_OFFSET_FREQUENCY_DIRECTION = TX_OFFSET_FREQUENCY_DIRECTION_SUB;
        v->TX_OFFSET_FREQUENCY = 60000;
        v->FrequencyReverse = reverse;
        RADIO_RefreshFrequencies(v);
        SETTINGS_SaveChannel(v->CHANNEL_SAVE, j, v, 1);
        gEeprom.ScreenChannel[j] = gEeprom.FreqChannel[j] = v->CHANNEL_SAVE;
        gEeprom.MrChannel[j] = 11;
    }
    if (kind == MEMORY)
    {
        gEeprom.ScreenChannel[0] = 11;
        RADIO_ConfigureChannel(0, VFO_CONFIGURE_RELOAD);
    }
    ACTION_SetRxMode(mode);
    RADIO_SelectVfos();
    if (kind == RANGE)
    {
        gScanRangeStart = 14500000;
        gScanRangeStop = 14600000;
    }
    return start;
}

// The keys that change the VFO, the channel or the RX mode end a scan before
// they act: the same result as EXIT and then the key. In a memory scan, F+1
// and F+3 copy a channel to the VFO: there it is MENU, so the channel found.
static void test_keys_during_scan(void)
{
    enum { F_1, F_2, F_3, HOLD_9, RX_MODE, MAIN_ONLY, KEYS };
    enum { RUNNING, STOPPED, RUNNING_AGAIN, STATES };
    static uint8_t stored[sizeof(flash)];
    static EEPROM_Config_t state;
    const VFO_Info_t *tx = NULL, *rx = NULL;

    for (unsigned i = 0; i < KEYS * KINDS * STATES * 6 * 4; ++i)
    {
        const unsigned key = i % KEYS, kind = i / KEYS % KINDS, scan = i / (KEYS * KINDS) % STATES;
        const unsigned mode = i / (KEYS * KINDS * STATES) % 6, variant = i / (KEYS * KINDS * STATES * 6);
        const int8_t direction = variant & 1 ? SCAN_REV : SCAN_FWD;
        const bool copies = kind == MEMORY && (key == F_1 || key == F_3);

        for (unsigned direct = 0; direct < 2; ++direct) // the reference is first
        {
            const uint32_t start = scan_setup(kind, mode, variant & 2);
            CHFRSCANNER_Start(true, direction);
            if (scan != RUNNING)
                CHFRSCANNER_Found();
            const uint32_t found = scan == RUNNING ? start : gRxVfo->freq_config_RX.Frequency;
            assert(scan == RUNNING || found != start);
            if (scan == RUNNING_AGAIN)
                CHFRSCANNER_ContinueScanning();
            assert(gScanStateDir == direction && gRxVfo == &gEeprom.VfoInfo[0]);

            if (!direct)
                main_key(copies ? KEY_MENU : KEY_EXIT, false, false);
            if (key == RX_MODE || key == MAIN_ONLY)
            {
                key == RX_MODE ? ACTION_RxMode() : ACTION_MainOnly();
                finish_key();
            }
            else if (key == HOLD_9)
                main_key(KEY_9, false, true);
            else
                main_key(KEY_1 + key, true, false);
            assert(gScanStateDir == SCAN_OFF);
            // Neither VFO keeps a frequency of the scan.
            const uint32_t a = gEeprom.VfoInfo[0].freq_config_RX.Frequency;
            assert(gEeprom.VfoInfo[1].freq_config_RX.Frequency == 43350000);
            if (copies)
                assert(a == found && gTxVfo->CHANNEL_SAVE == FREQ_CHANNEL_FIRST + BAND3_137MHz);
            else if (key == F_2 || key == RX_MODE || key == MAIN_ONLY)
                assert(a == start && gEeprom.TX_VFO == (key == F_2));
            else if (key == HOLD_9)
                assert(a == scan_channels[2] && gTxVfo->CHANNEL_SAVE == 12);
            else if (key == F_3)
                assert(a == scan_channels[1] && gTxVfo->CHANNEL_SAVE == 11);
            else
                assert(a == (kind == VFO_500 ? 100000000 : frequencyBandTable[BAND4_174MHz].lower));
            // MAIN ONLY goes back on the second press.
            if (key == MAIN_ONLY)
            {
                assert(ACTION_GetRxMode() == 0);
                ACTION_MainOnly();
                assert(ACTION_GetRxMode() == mode);
            }

            if (direct)
            {
                assert(!memcmp(&state, &gEeprom, sizeof(state)) && tx == gTxVfo && rx == gRxVfo);
                assert(!memcmp(stored, flash, sizeof(flash)));
            }
            state = gEeprom;
            memcpy(stored, flash, sizeof(flash));
            tx = gTxVfo;
            rx = gRxVfo;
        }
    }
    reset();
}

// Held MENU skips what the scan is stopped on: the channel, or the frequency
// of an A-B range. A plain VFO scan has nothing to skip.
static void test_skip_during_scan(void)
{
    static uint8_t stored[sizeof(flash)];
    for (unsigned kind = 0; kind < KINDS; ++kind)
    {
        scan_setup(kind, 0, false);
        CHFRSCANNER_Start(true, SCAN_FWD);
        CHFRSCANNER_Found();
        gScanPauseDelayIn_10ms = 10;
        const uint32_t found = gRxVfo->freq_config_RX.Frequency;
        memcpy(stored, flash, sizeof(flash));
        main_key(KEY_MENU, false, true);
        const bool plain = kind == VFO_145 || kind == VFO_500;
        assert(gScanStateDir == SCAN_FWD && gScanKeepResult);
        assert((gRxVfo->freq_config_RX.Frequency == found) == plain);
        assert(!memcmp(stored, flash, sizeof(flash)) == (kind != MEMORY));
        assert(MR_GetChannelAttributes(12)->exclude == (kind == MEMORY));
        assert(CHFRSCANNER_HasScanRangeExcludedOrdinal(1, 0xFFFF) == (kind == RANGE));
    }

    // Nor does it forget what was skipped in a range that is off for a while.
    CHFRSCANNER_Stop();
    CHFRSCANNER_ScanRange();
    assert(!gScanRangeStart);
    CHFRSCANNER_Start(true, SCAN_FWD);
    CHFRSCANNER_Found();
    gScanPauseDelayIn_10ms = 10;
    main_key(KEY_MENU, false, true);
    assert(CHFRSCANNER_HasScanRangeExcludedOrdinal(1, 0xFFFF));
    reset();
}

// A setting changed during a frequency scan: the radio stays where the scan
// is, and the VFO's record keeps where it started. EXIT gives the same VFO,
// in RAM, in flash and after a power cycle, as the setting without a scan.
static void test_settings_during_scan(void)
{
    enum { REVERSE, MODE_AM, SCRAMBLER, STEP_UP, COMPANDER, SETTINGS };
    static uint8_t stored[sizeof(flash)];
    static VFO_Info_t vfo;
    for (unsigned i = 0; i < SETTINGS * KINDS * 3 * 2 * 2; ++i)
    {
        const unsigned setting = i % SETTINGS, kind = i / SETTINGS % KINDS;
        const unsigned scan = i / (SETTINGS * KINDS) % 3; // running, stopped, running again
        const bool found_it = i / (SETTINGS * KINDS * 3) % 2, off_grid = i / (SETTINGS * KINDS * 6);
        if (kind == MEMORY || (found_it && scan == 0))
            continue;
        for (unsigned scanning = 0; scanning < 2; ++scanning) // the reference is first
        {
            uint32_t start = scan_setup(kind, 0, false);
            if (kind == RANGE) // airband, from above it: only the start keeps the offset
            {
                RADIO_InitInfo(gTxVfo, FREQ_CHANNEL_FIRST + BAND3_137MHz, start = 13760000);
                gTxVfo->TX_OFFSET_FREQUENCY_DIRECTION = TX_OFFSET_FREQUENCY_DIRECTION_SUB;
                gTxVfo->TX_OFFSET_FREQUENCY = 60000;
                gScanRangeStart = 13600000;
                gScanRangeStop = 13760000;
            }
            if (off_grid) // of the next step, 25 kHz, as is an offset of 612.5 kHz
            {
                gTxVfo->freq_config_RX.Frequency = start += 1250;
                gTxVfo->TX_OFFSET_FREQUENCY = 61250;
            }
            RADIO_RefreshFrequencies(gTxVfo);
            SETTINGS_SaveChannel(gTxVfo->CHANNEL_SAVE, 0, gTxVfo, 1);
            uint32_t at = start;
            if (scanning)
            {
                CHFRSCANNER_Start(true, SCAN_REV);
                CHFRSCANNER_ContinueScanning();
                if (scan)
                    CHFRSCANNER_Found();
                if (scan == 2)
                    CHFRSCANNER_ContinueScanning();
                at = gTxVfo->freq_config_RX.Frequency;
                assert(at != start);
            }
            else if (found_it)
                continue; // MENU: there is no reference, see below

            switch (setting)
            {
                case REVERSE:   gTxVfo->FrequencyReverse ^= 1; gRequestSaveChannel = 1; break;
                case MODE_AM:   gTxVfo->Modulation = MODULATION_AM; gRequestSaveChannel = 1; break;
                case SCRAMBLER: gTxVfo->SCRAMBLING_TYPE = 3; gRequestSaveChannel = 1; break;
                case COMPANDER: RADIO_ToggleRxCompanderTemp(gTxVfo); gVfoConfigureMode = VFO_CONFIGURE; break;
                case STEP_UP:
                    MAIN_SetStep(FREQUENCY_GetSortedIdxFromStepIdx(STEP_25kHz));
                    gVfoConfigureMode = VFO_CONFIGURE;
                    break;
            }
            register_setups = 0;
            finish_key();
            assert(register_setups == 1 && gVfoConfigureMode == VFO_CONFIGURE_NONE && !gRequestSaveChannel);
            if (scanning)
            {
                // Still on the signal, with the TX and the RX of that frequency.
                const FREQ_Config_t *const listen = gTxVfo->FrequencyReverse ? &gTxVfo->freq_config_TX : &gTxVfo->freq_config_RX;
                assert(gScanStateDir == SCAN_REV && gTxVfo == gRxVfo && gRxVfo->pRX == listen);
                assert(gRxVfo->freq_config_RX.Frequency == at);
                assert(gRxVfo->freq_config_TX.Frequency == at - gRxVfo->TX_OFFSET_FREQUENCY);
                const uint32_t found = scan ? lastFoundFrqOrChan : initialFrqOrChan;
                if (found_it)
                {
                    CHFRSCANNER_Stop();
                    assert(gTxVfo->freq_config_RX.Frequency == found);
                    assert(gTxVfo->freq_config_TX.Frequency == found - gTxVfo->TX_OFFSET_FREQUENCY);
                    uint32_t saved;
                    memcpy(&saved, flash + 0x9000 + BAND3_137MHz * 32, 4);
                    if (kind != VFO_500)
                        assert(saved == found);
                    continue;
                }
                CHFRSCANNER_Cancel();
                assert(gTxVfo->TX_OFFSET_FREQUENCY_DIRECTION == TX_OFFSET_FREQUENCY_DIRECTION_SUB);
                assert(!memcmp(stored, flash, sizeof(flash)));
                assert(!memcmp(&vfo, gTxVfo, sizeof(vfo)));
                RADIO_ConfigureChannel(0, VFO_CONFIGURE_RELOAD); // the next power on
                assert(!memcmp(&vfo, gTxVfo, sizeof(vfo)));
            }
            vfo = *gTxVfo;
            memcpy(stored, flash, sizeof(flash));
        }
    }
    reset();
}

// The three ways a scan ends: EXIT at the start, MENU on the last signal found
// and another screen in place, if something is on the air.
static void test_end_of_scan(void)
{
    enum { EXIT, MENU, LEAVE, WAYS };
    enum { NOTHING_FOUND, FOUND, RECEIVING, PEEKING, MONITORING, STATES };
    for (unsigned i = 0; i < WAYS * STATES * KINDS; ++i)
    {
        const unsigned way = i % WAYS, state = i / WAYS % STATES, kind = i / (WAYS * STATES);
        const uint32_t start = scan_setup(kind, 0, false);
        gEeprom.CROSS_BAND_RX_TX = CROSS_BAND_CHAN_B;
        SETTINGS_SaveVfoIndices(); // as UP and DOWN do, just before the scan
        const uint16_t chosen = gEeprom.ScreenChannel[0];
        CHFRSCANNER_Start(true, SCAN_FWD);
        assert(gEeprom.CROSS_BAND_RX_TX == CROSS_BAND_OFF);
        gScheduleVfoSave = true;
        SETTINGS_SaveVfoIndicesFlush();
        assert(!memcmp(&chosen, flash + 0xA010, 2) && (kind != MEMORY || gEeprom.ScreenChannel[0] != chosen));
        uint32_t last = start;
        if (state != NOTHING_FOUND)
        {
            CHFRSCANNER_Found();
            last = gRxVfo->freq_config_RX.Frequency;
            CHFRSCANNER_ContinueScanning();
        }
        const uint32_t at = gRxVfo->freq_config_RX.Frequency;
        const uint16_t channel = gRxVfo->CHANNEL_SAVE;
        assert(at != start && at != last);
        receiving = state >= RECEIVING;
        gRxVfo->SCRAMBLING_TYPE = 3; // by its key: a memory channel does not store it
        if (state >= PEEKING)
        {
            // A fast scan takes only this much of a channel: the rest is of another one.
            // "Receiving" is then an interrupt of the channel before, or MONITOR.
            gScanPeeked = true;
            gRxVfo->freq_config_TX.Frequency = 14400000;
            gRxVfo->TX_OFFSET_FREQUENCY_DIRECTION ^= kind == MEMORY;
            if (state == MONITORING)
            {
                CHFRSCANNER_Found(); // as APP_StartListening() does
                last = at;
            }
        }
        register_setups = 0;
        const VFO_Info_t before = *gRxVfo;

        way == EXIT ? CHFRSCANNER_Cancel() : way == MENU ? CHFRSCANNER_Stop() : CHFRSCANNER_Leave();
        const bool in_place = way == LEAVE && state == RECEIVING;
        const uint32_t end = in_place ? at : way == EXIT ? start : last;
        assert(gScanStateDir == SCAN_OFF && gEeprom.CROSS_BAND_RX_TX == CROSS_BAND_CHAN_B);
        // CROSS BAND hears B again, unless the radio stays on what the scan found.
        const bool back = way == EXIT || state == NOTHING_FOUND;
        assert(gTxVfo == &gEeprom.VfoInfo[0] && gRxVfo == &gEeprom.VfoInfo[back] && gEeprom.RX_VFO == back);
        assert(gEeprom.VfoInfo[1].freq_config_RX.Frequency == 43350000);
        assert(register_setups == !in_place && gTxVfo->freq_config_RX.Frequency == end);
        assert(gTxVfo->freq_config_TX.Frequency == end - (kind == MEMORY ? 0 : 60000));
        if (in_place)
            assert(!memcmp(&before, gTxVfo, sizeof(before)) && gEeprom.ScreenChannel[0] == channel);
        CHFRSCANNER_Leave(); // no scan: nothing to do
        assert(register_setups == !in_place);

        // The next power on: the same channel or frequency.
        gScheduleVfoSave = true; // the scheduler, 20 ms after a change
        SETTINGS_SaveVfoIndicesFlush();
        uint16_t indices[6];
        memcpy(indices, flash + 0xA010, sizeof(indices));
        assert(!memcmp(indices, (uint16_t[]){gEeprom.ScreenChannel[0], gEeprom.MrChannel[0], gEeprom.FreqChannel[0]}, 6));
        assert(gEeprom.ScreenChannel[0] == gTxVfo->CHANNEL_SAVE);
        RADIO_ConfigureChannel(0, VFO_CONFIGURE_RELOAD);
        assert(gTxVfo->freq_config_RX.Frequency == end);
    }
    receiving = false;
    reset();
}

// The main screen's receive filter, by modulation, W/N and SetNFM.
void __real_RADIO_SetupRegisters(bool foreground);
static void test_main_filters(void)
{
    static const BK4819_FilterBandwidth_t filters[][3] = { // W, N, N with SetNFM
        [MODULATION_FM]  = {BK4819_FILTER_BW_WIDE, BK4819_FILTER_BW_NARROW, BK4819_FILTER_BW_NARROWER},
        [MODULATION_AM]  = {BK4819_FILTER_BW_WIDE, BK4819_FILTER_BW_AM, BK4819_FILTER_BW_AM},
        [MODULATION_USB] = {BK4819_FILTER_BW_USB, BK4819_FILTER_BW_USB_NARROW, BK4819_FILTER_BW_USB_NARROW},
    };
    reset();
    for (unsigned mod = 0; mod < ARRAY_SIZE(filters); ++mod)
        for (unsigned w = 0; w < 3; ++w)
        {
            gRxVfo->Modulation = mod;
            gRxVfo->CHANNEL_BANDWIDTH = w ? BANDWIDTH_NARROW : BANDWIDTH_WIDE;
            gSetting_set_nfm = w == 2;
            __real_RADIO_SetupRegisters(false);
            assert(regs[0x43] == 0x100 + filters[mod][w]);
            // The label on the main screen: N+ is an FM width.
            assert(RADIO_GetFmBandwidth(gRxVfo, false) == (mod == MODULATION_FM ? w : !!w));
        }
    gSetting_set_nfm = false;
}

// PTT in MR with no reception: until RX opens, the fixed listen measures on
// the sweep filter. The channel's wider one reads more noise.
static void test_fixed_listen_filter(void)
{
    for (unsigned kind = 0; kind < SWEEP_KINDS; ++kind)
    {
        start_sweep(kind, S_STEP_5_0kHz);
        const uint16_t filter = regs[0x43];
        assert(filter == (uint8_t)scanStepBWRegValues[effectiveStep]);
        listen_rssi_offset = 24; // noise 2 dB over the line on the listen filter
        press(KEY_PTT, 4);
        assert(currentState == STILL && peak.f);
        for (unsigned i = 0; i < 100; ++i)
        {
            Tick();
            assert(!isListening && !audio && regs[0x43] == filter);
        }
        carrier = tuned;
        Tick();
        assert(isListening && audio && regs[0x43] == 0x100 + settings.listenBw);
        listen_rssi_offset = 0;
        carrier = 0;
        for (unsigned i = 0; isListening && i < 200; ++i)
            Tick();
        assert(!isListening && !audio && currentState == STILL && regs[0x43] == filter);

        // PTT during a reception keeps the listen filter on.
        press(KEY_EXIT, 4);
        carrier = ScanFrequencyAt(3);
        for (unsigned i = 0; !isListening && i < 2 * MIN(scanInfo.measurementsCount, 1000u); ++i)
            Tick();
        assert(isListening && currentState == SPECTRUM);
        press(KEY_PTT, 4);
        assert(isListening && currentState == STILL && regs[0x43] == 0x100 + settings.listenBw);
    }
}

// In every kind of sweep a sample on the opening line reaches it on screen.
static void test_peak_height(void)
{
    uint8_t top[128];
    for (unsigned kind = 0; kind < SWEEP_KINDS; ++kind)
    {
        start_sweep(kind, S_STEP_25_0kHz);
        for (unsigned n = 1; n <= 128; ++n)
        {
            scanInfo.measurementsCount = n;
            for (unsigned i = 0; i < n; ++i)
                rssiHistory[i] = dbm2rssi(-90);
            for (unsigned i = 0; i < n; ++i)
            {
                const unsigned x = n > 1 ? (127 * i + (n - 1) / 2) / (n - 1) : 0;
                rssiHistory[i] = GetOpenLevel();
                BuildCurrentSpectrumTopY(top);
                assert(top[x] == Rssi2Y(GetOpenLevel()));
                rssiHistory[i] = dbm2rssi(-90);
            }
        }
    }
}

static void main_type_digits(const char *digits)
{
    gInputBoxIndex = 0;
    gWasFKeyPressed = false;
    for (; *digits; ++digits)
    {
        KEY_Code_t key = (KEY_Code_t)(KEY_0 + *digits - '0');
        MAIN_ProcessKeys(key, true, false);
        MAIN_ProcessKeys(key, false, false);
    }
    gInputBoxIndex = 0;
}

static void test_main_interface(void)
{
    reset();
    // RX_freq_check keeps the global bounds F_MIN..F_MAX.
    assert(RX_freq_check(F_MIN - 1) < 0);
    assert(RX_freq_check(F_MAX + 1) < 0);
    assert(RX_freq_check(63000000) == 0);
    assert(RX_freq_check(73500000) == 0);
    assert(RX_freq_check(83999999) == 0);

    // TX_freq_check follows the selected F_LOCK plan.
    gSetting_F_LOCK = F_LOCK_STOCK;
    assert(TX_freq_check(70000000) != 0);
    gSetting_F_LOCK = F_LOCK_FRS;
    assert(TX_freq_check(70000000) != 0);
    gSetting_F_LOCK = F_LOCK_ALL;
    assert(TX_freq_check(70000000) != 0);
    gSetting_F_LOCK = F_LOCK_NONE;
    assert(TX_freq_check(70000000) == 0);

    // Direct keypad entry on main VFO screen keeps the typed frequency.
    main_type_digits("700000");
    assert(gTxVfo->pRX->Frequency == 70000000 && gTxVfo->Band == BAND7_470MHz);
    main_type_digits("630000");
    assert(gTxVfo->pRX->Frequency == 63000000 && gTxVfo->Band == BAND7_470MHz);
    main_type_digits("839975");
    assert(gTxVfo->pRX->Frequency == 83997500 && gTxVfo->Band == BAND7_470MHz);

    // UP/DOWN on main VFO screen moves by exactly one step.
    gTxVfo->STEP_SETTING = STEP_12_5kHz;
    gTxVfo->StepFrequency = 1250;
    RADIO_SetSimplexFrequency(gTxVfo, 62998750);
    gBeepToPlay = BEEP_NONE;
    MAIN_ProcessKeys(KEY_UP, true, false);
    assert(gBeepToPlay == BEEP_1KHZ_60MS_OPTIONAL);
    assert(gTxVfo->pRX->Frequency == 63000000 && tuned == 63000000);
    MAIN_ProcessKeys(KEY_UP, false, false);

    RADIO_SetSimplexFrequency(gTxVfo, 84000000);
    gBeepToPlay = BEEP_NONE;
    MAIN_ProcessKeys(KEY_DOWN, true, false);
    assert(gBeepToPlay == BEEP_1KHZ_60MS_OPTIONAL);
    assert(gTxVfo->pRX->Frequency == 83998750 && tuned == 83998750);
    MAIN_ProcessKeys(KEY_DOWN, false, false);

    // Stored MR channel reloads its exact frequency.
    memory(50, 72512500, 1);
    gEeprom.ScreenChannel[0] = gEeprom.MrChannel[0] = 50;
    RADIO_ConfigureChannel(0, VFO_CONFIGURE_RELOAD);
    assert(gEeprom.VfoInfo[0].pRX->Frequency == 72512500 && gEeprom.VfoInfo[0].Band == BAND7_470MHz);
}

static void test_airband(void)
{
    // 1. Airband A-B ranges (118-137 MHz voice and 108-137 MHz full):
    //    25 kHz and 8.33 kHz fit well below 65,535 positions (no promotion),
    //    interlaced sweeps visit every ICAO channel including the upper limit,
    //    and 8.33 kHz matches FREQUENCY_RoundToStep(..., 833) 100% with 0 lost.
    reset();
    gScanRangeStart = 11800000;
    gScanRangeStop = 13700000;
    SetScanGeometry(S_STEP_25_0kHz, STEPS_64);
    assert(effectiveStep == S_STEP_25_0kHz && scanInfo.measurementsCount == 761);
    assert(scanInfo.sampleCount == 761 && ScanFrequencyAt(760) == 13700000);
    initialCalibrationPending = true;
    RearmRuntimeState();
    assert(regs[0x43] == 0x28);
    sweep();

    SetScanGeometry(S_STEP_8_33kHz, STEPS_64);
    assert(effectiveStep == S_STEP_8_33kHz && scanInfo.measurementsCount == 2281);
    assert(scanInfo.sampleCount == 2281 && ScanFrequencyAt(2280) == 13700000);
    for (unsigned i = 0; i < 2281; ++i)
    {
        const uint32_t f = ScanFrequencyAt(i);
        const uint32_t expected = 11800000 + (i / 3) * 2500 + (i % 3) * 833;
        assert(f == expected && FREQUENCY_RoundToStep(f, 833) == f);
        if (i)
            assert(f > ScanFrequencyAt(i - 1));
    }
    initialCalibrationPending = true;
    RearmRuntimeState();
    assert(regs[0x43] == 0x48);
    sweep();

    gScanRangeStart = 10800000;
    gScanRangeStop = 13700000;
    SetScanGeometry(S_STEP_25_0kHz, STEPS_64);
    assert(effectiveStep == S_STEP_25_0kHz && scanInfo.measurementsCount == 1161);
    assert(ScanFrequencyAt(1160) == 13700000);
    SetScanGeometry(S_STEP_8_33kHz, STEPS_64);
    assert(effectiveStep == S_STEP_8_33kHz && scanInfo.measurementsCount == 3481);
    assert(ScanFrequencyAt(3480) == 13700000);
    initialCalibrationPending = true;
    RearmRuntimeState();
    sweep();

    // 2. Fine steps over 118-137 / 108-137 MHz promote temporarily to 0.5 kHz
    //    without overwriting the saved step on flash.
    const uint32_t starts[] = {11800000, 10800000};
    const uint32_t counts[] = {38001, 58001};
    for (unsigned r = 0; r < 2; ++r)
    for (unsigned s = S_STEP_0_01kHz; s <= S_STEP_0_1kHz; ++s)
    {
        gScanRangeStart = starts[r];
        gScanRangeStop = 13700000;
        SetScanGeometry(s, STEPS_64);
        assert(effectiveStep == S_STEP_0_5kHz);
        assert(scanInfo.measurementsCount == counts[r] && scanInfo.sampleCount == counts[r]);
        assert(ScanFrequencyAt(counts[r] - 1) == 13700000);
        RearmRuntimeState();
        assert(regs[0x43] == 0x58);
        SaveSettings();
        assert((flash[0xa148] >> 4) == s);
    }

    // Exact 65,535 promotion threshold for 8.33 kHz (546.125 MHz span).
    gScanRangeStart = 10800000;
    gScanRangeStop = 10800000 + (65534u * 2500u + 2497u) / 3u;
    SetScanGeometry(S_STEP_8_33kHz, STEPS_64);
    assert(effectiveStep == S_STEP_8_33kHz && scanInfo.measurementsCount == UINT16_MAX);
    gScanRangeStop++;
    ConfigureSweep();
    assert(effectiveStep == S_STEP_10_0kHz && scanInfo.measurementsCount <= UINT16_MAX);

    // 3. Interlaced RX, AM fine-tuning in STILL (+/-0.5 kHz without rounding
    //    lockup) and exact 2nd-PTT VFO handoff into BAND2_108MHz (AM).
    const uint32_t airCarriers[] = {11800833, 13699166, 13700000};
    for (unsigned c = 0; c < ARRAY_SIZE(airCarriers); ++c)
    {
        reset();
        MAIN_SelectVfoBand(BAND2_108MHz);
        RADIO_SetSimplexFrequency(gTxVfo, 11800000);
        gTxVfo->Modulation = MODULATION_AM;
        gTxVfo->STEP_SETTING = STEP_25kHz;
        gTxVfo->StepFrequency = gStepFrequencyTable[STEP_25kHz];
        SETTINGS_SaveChannel(gTxVfo->CHANNEL_SAVE, gEeprom.TX_VFO, gTxVfo, 1);
        gScanRangeStart = 11800000;
        gScanRangeStop = 13700000;
        SetScanGeometry(S_STEP_8_33kHz, STEPS_64);
        settings.modulationType = MODULATION_AM;
        initialCalibrationPending = true;
        RearmRuntimeState();
        sweep();

        carrier = airCarriers[c];
        InitScanPosition();
        for (unsigned j = 0; !isListening && j < scanInfo.measurementsCount; ++j)
            UpdateScan();
        assert(isListening && audio && tuned == carrier && peak.f == carrier);

        press(KEY_PTT, 4);
        assert(currentState == STILL && fMeasure == carrier);
        const int dir = carrier < 13700000 ? 1 : -1;
        press(dir > 0 ? KEY_UP : KEY_DOWN, 4);
        assert(tuned == (uint32_t)((int)carrier + dir * 50) && fMeasure == tuned);
        press(dir > 0 ? KEY_DOWN : KEY_UP, 4);
        assert(tuned == carrier && fMeasure == carrier);
        press(dir > 0 ? KEY_UP : KEY_DOWN, 4);
        const uint32_t fine = (uint32_t)((int)carrier + dir * 50);
        assert(tuned == fine);
        press(KEY_PTT, 4);
        finish_key();
        assert(gTxVfo->Band == BAND2_108MHz && gTxVfo->Modulation == MODULATION_AM);
        assert(gTxVfo->pRX->Frequency == fine);
        RADIO_ConfigureChannel(gEeprom.TX_VFO, VFO_CONFIGURE_RELOAD);
        assert(gTxVfo->pRX->Frequency == FREQUENCY_RoundToStep(fine, gTxVfo->StepFrequency));
    }

    // 4. VFO Spectrum airband grid: center-preserving SetScanGeometry (B1) and
    //    drift-free 25 kHz-multiple panning in 8.33 kHz (B2).
    reset();
    const uint32_t vfoInits[] = {12150000, 11800833, 11801666};
    for (unsigned vi = 0; vi < ARRAY_SIZE(vfoInits); ++vi)
    for (unsigned count = STEPS_16; count <= STEPS_2048; ++count)
    {
        SetScanGeometry(S_STEP_8_33kHz, count);
        CenterVfoScanWindowOn(vfoInits[vi]);
        const unsigned n = 16u << count;
        assert(ScanFrequencyAt(n / 2) == vfoInits[vi]);
        assert(settings.frequencyChangeStep % 2500u == 0);
        for (unsigned i = 0; i < n; ++i)
        {
            const uint32_t f = ScanFrequencyAt(i);
            const uint32_t k = (f * 3u + 1250u) / 2500u;
            const uint32_t nearest = (k / 3u) * 2500u + (k % 3u) * 833u;
            const uint32_t diff = f > nearest ? f - nearest : nearest - f;
            assert(diff <= 1u); // <= 10 Hz (1 LSB of BK4829 REG_38/39)
        }
    }

    // B1: Stepping with 1/7 or changing sample count (4) from ANY step keeps
    // 121.500 MHz centered and aligns both 8.33 kHz and 25 kHz grids cleanly.
    for (unsigned startStep = 0; startStep < ARRAY_SIZE(scanStepValues); ++startStep)
    for (unsigned count = STEPS_16; count <= STEPS_128; ++count)
    {
        SetScanGeometry(startStep, count);
        CenterVfoScanWindowOn(12150000);
        while (effectiveStep != S_STEP_8_33kHz)
            UpdateScanStep(effectiveStep < S_STEP_8_33kHz);
        assert(windowStart + GetBW() / 2 == 12150000);
        assert(ScanFrequencyAt(8u << count) == 12150000);
        while (effectiveStep != S_STEP_25_0kHz)
            UpdateScanStep(effectiveStep < S_STEP_25_0kHz);
        assert(windowStart + GetBW() / 2 == 12150000);
        assert(windowStart % 2500u == 0);
        assert(ScanFrequencyAt(8u << count) == 12150000);
    }
    SetScanGeometry(S_STEP_8_33kHz, STEPS_64);
    CenterVfoScanWindowOn(12150000);
    for (unsigned t = 0; t < 8; ++t)
    {
        ToggleStepsCount();
        assert(windowStart + GetBW() / 2 == 12150000);
        assert(ScanFrequencyAt(8u << settings.stepsCount) == 12150000);
    }

    // B2: Repeated UP/DOWN panning and 2/8 pan-step adjustments in 8.33 kHz
    // keep 0 Hz accumulated drift.
    for (unsigned c = 0; c < 2; ++c)
    {
        const StepsCount cnt = c ? STEPS_64 : STEPS_16;
        SetScanGeometry(S_STEP_8_33kHz, cnt);
        CenterVfoScanWindowOn(11800000);
        const uint32_t baseStep = settings.frequencyChangeStep;
        assert(baseStep % 2500u == 0);
        UpdateFreqChangeStep(true);
        assert(settings.frequencyChangeStep == baseStep + 2500u);
        UpdateFreqChangeStep(false);
        assert(settings.frequencyChangeStep == baseStep);
        SetScanGeometry(S_STEP_8_33kHz, cnt);
        CenterVfoScanWindowOn(11800000);
        for (unsigned k = 0; k < 200; ++k)
        {
            UpdateCurrentFreq(true);
            const uint32_t center = ScanFrequencyAt(8u << cnt);
            assert(center == 11800000 + (k + 1) * baseStep && center % 2500u == 0);
        }
        for (unsigned k = 0; k < 200; ++k)
            UpdateCurrentFreq(false);
        assert(ScanFrequencyAt(8u << cnt) == 11800000);
    }

    // 5. B3: DrawTicks() matches 64-bit arithmetic with no 32-bit overflow
    //    on >33.82 MHz spans with <512 samples (e.g. 108-158 MHz @ 100 kHz).
    reset();
    gScanRangeStart = 10800000;
    gScanRangeStop = 15800000;
    SetScanGeometry(S_STEP_100_0kHz, STEPS_64);
    assert(scanInfo.measurementsCount == 501);
    UI_DisplayClear();
    DrawTicks();
    const uint32_t span = GetFEnd() - windowStart;
    const uint32_t tickStep = span / 128u;
    for (uint8_t i = 1; i < 127; ++i)
    {
        const uint32_t f64 = windowStart + (uint32_t)(((uint64_t)span * i) / 128u);
        uint8_t expected = 0b00000001;
        if (f64 % 10000u < tickStep) expected |= 0b00000010;
        if (f64 % 50000u < tickStep) expected |= 0b00000100;
        if (f64 % 100000u < tickStep) expected |= 0b00011000;
        if (i <= 3 || i >= 124) expected = 0x80;
        assert(gFrameBuffer[5][i] == expected);
    }
}

static uint16_t raw_for_open_delta(int delta_rssi)
{
    const int bias = 2 * (RSSI_BIAS_DBM - 160 + dBmCorrTable[FREQUENCY_GetBand(fMeasure)]);
    return (uint16_t)clamp((int)GetOpenLevel() + delta_rssi - bias, 0, 511);
}

static void reset_spi_counters(void)
{
    spi_rssi_reads = spi_glitch_reads = spi_reg43_writes = spi_int_reads = 0;
    status_blits = adc_reads = delay_ms_total = 0;
}

static void sample_listen(int delta_rssi)
{
    carrier_raw = raw_for_open_delta(delta_rssi);
    listenT = 0;
    UpdateListening();
}

// Open RX on one of 16 positions in any kind of sweep, with the scan filter of
// the step and the given listen filter.
static void open_carrier(unsigned kind, ScanStep step, BK4819_FilterBandwidth_t lbw, int delta_rssi)
{
    reset();
    if (kind == SWEEP_RANGE)
    {
        gScanRangeStart = 14500000;
        gScanRangeStop = gScanRangeStart + 15 * scanStepValues[step];
    }
    if (kind == SWEEP_MR)
    {
        // Each channel brings its own listen filter.
        gSetting_set_nfm = lbw == BK4819_FILTER_BW_NARROWER;
        for (unsigned i = 0; i < 16; ++i)
        {
            VFO_Info_t v;
            RADIO_InitInfo(&v, i, 14500000 + 2500 * i);
            v.SCANLIST_PARTICIPATION = 1;
            v.CHANNEL_BANDWIDTH = lbw == BK4819_FILTER_BW_WIDE ? BANDWIDTH_WIDE : BANDWIDTH_NARROW;
            SETTINGS_SaveChannel(i, 0, &v, 2);
        }
    }
    SetScanGeometry(step, STEPS_16);
    if (kind == SWEEP_VFO)
        CenterVfoScanWindowOn(14512500);
    if (kind == SWEEP_MR)
        ToggleSpectrumMode();
    else
        settings.listenBw = lbw;
    initialCalibrationPending = true;
    RearmRuntimeState();
    sweep();
    carrier = ScanFrequencyAt(5);
    carrier_raw = raw_for_open_delta(delta_rssi);
    InitScanPosition();
    for (unsigned i = 0; !isListening && i < 32; ++i)
        UpdateScan();
    assert(isListening && audio && tuned == carrier);
    assert(settings.listenBw == lbw && effectiveStep == step);
    assert(IsVfoSweep() == (kind == SWEEP_VFO) && spectrumChannelMode == (kind == SWEEP_MR));
}

static void open_vfo_carrier(ScanStep step, BK4819_FilterBandwidth_t lbw, int delta_rssi)
{
    open_carrier(SWEEP_VFO, step, lbw, delta_rssi);
}

// Listen samples that a masked end of transmission can take to be noticed.
enum { HELD_SAMPLES = LISTEN_RECHECK_COUNT * LISTEN_FULL_CHECK_SAMPLES + LISTEN_WINDOW_SIZE };

// One listen sample with its own level on each filter, in half dB over the line.
static void sample_filters(int scan, int listening)
{
    listen_rssi_offset = listening - scan;
    sample_listen(scan);
}

static void test_adaptive_listen(void)
{
    // 1. 42-channel UHF MR scenario (mixed W/N/N+): signal/noise below the line
    //    (formerly trapped forever inside the 4 dB close hysteresis) must release
    //    within 96-128 ms and hand off to the next active channel.
    reset();
    for (unsigned i = 0; i < 42; ++i)
    {
        VFO_Info_t v;
        RADIO_InitInfo(&v, i, 43300000 + i * 2500u);
        v.SCANLIST_PARTICIPATION = 1;
        v.CHANNEL_BANDWIDTH = (i % 3 == 0) ? BANDWIDTH_WIDE : BANDWIDTH_NARROW;
        SETTINGS_SaveChannel(i, 0, &v, 2);
    }
    gSetting_set_nfm = false;
    SetScanGeometry(S_STEP_25_0kHz, STEPS_64);
    ToggleSpectrumMode();
    assert(spectrumChannelMode && spectrumChannelCount == 42);
    raw = 100;
    sweep();
    // Place line close to the noise floor: noise sits 1.5 dB (3 units) below line.
    const uint16_t uhfNoise = GetRssi();
    settings.rssiTriggerLevel = uhfNoise + 3 - LISTEN_OPEN_HYST_RSSI;
    assert(GetOpenLevel() == uhfNoise + 3);
    carrier = 43300000 + 5 * 2500u;
    carrier_raw = raw_for_open_delta(20);
    InitScanPosition();
    for (unsigned i = 0; !isListening && i < 84; ++i)
        UpdateScan();
    assert(isListening && audio && peak.i == 5 && tuned == carrier);
    // Stabilize on the opening check (25 ms), then drop to noise (-1.5 dB below line).
    while (listenT)
        UpdateListening();
    UpdateListening();
    assert(isListening);
    carrier = 43300000 + 27 * 2500u; // another UHF channel is now active
    carrier_raw = raw_for_open_delta(24);
    reset_spi_counters();
    while (isListening && delay_ms_total < 200)
        UpdateListening();
    assert(!isListening && !audio);
    assert(delay_ms_total >= 96 && delay_ms_total <= 128);
    // Sweep resumes and finds channel 27.
    InitScanPosition();
    for (unsigned i = 0; !isListening && i < 84; ++i)
        UpdateScan();
    assert(isListening && audio && peak.i == 27 && tuned == carrier);

    // 2. Nominal timing across every phase (0..31 ms) for deep (>= 4 dB) and
    //    mild (< 4 dB) continuous drops.
    const int deepDeltas[] = {-8, -20};
    for (unsigned d = 0; d < ARRAY_SIZE(deepDeltas); ++d)
    for (unsigned phase = 0; phase < LISTEN_SAMPLE_TICKS; ++phase)
    {
        open_vfo_carrier(S_STEP_25_0kHz, BK4819_FILTER_BW_WIDE, 20);
        sample_listen(20);
        assert(isListening && listenT == LISTEN_SAMPLE_TICKS);
        for (unsigned p = 0; p < phase; ++p)
            UpdateListening();
        carrier_raw = raw_for_open_delta(deepDeltas[d]);
        reset_spi_counters();
        while (isListening && delay_ms_total < 200)
            UpdateListening();
        assert(!isListening && !audio);
        assert(delay_ms_total >= 32 && delay_ms_total <= 64);
    }

    const int mildDeltas[] = {-1, -4, -7};
    for (unsigned d = 0; d < ARRAY_SIZE(mildDeltas); ++d)
    for (unsigned phase = 0; phase < LISTEN_SAMPLE_TICKS; ++phase)
    {
        open_vfo_carrier(S_STEP_25_0kHz, BK4819_FILTER_BW_WIDE, 20);
        sample_listen(20);
        for (unsigned p = 0; p < phase; ++p)
            UpdateListening();
        carrier_raw = raw_for_open_delta(mildDeltas[d]);
        reset_spi_counters();
        while (isListening && delay_ms_total < 200)
            UpdateListening();
        assert(!isListening && !audio);
        assert(delay_ms_total >= 96 && delay_ms_total <= 128);
    }

    // 3. Oscillations, recovery, isolated spikes, and fading above the line.
    // 3a. Brief single deep drop + recovery => keeps RX.
    open_vfo_carrier(S_STEP_25_0kHz, BK4819_FILTER_BW_WIDE, 20);
    sample_listen(20);
    sample_listen(-20);
    assert(isListening);
    sample_listen(0);
    assert(isListening);

    // 3b. Three mild drops + recovery (most recent sample at/above line) => keeps RX.
    open_vfo_carrier(S_STEP_25_0kHz, BK4819_FILTER_BW_WIDE, 20);
    sample_listen(20);
    sample_listen(-2);
    sample_listen(-2);
    sample_listen(-2);
    assert(isListening);
    sample_listen(0);
    assert(isListening);
    sample_listen(0);
    assert(isListening);

    // 3c. Isolated spike during noise does NOT reset the 5-sample tolerance (w,w,w,L,w).
    open_vfo_carrier(S_STEP_25_0kHz, BK4819_FILTER_BW_WIDE, 20);
    sample_listen(20);
    sample_listen(-2);
    sample_listen(-2);
    sample_listen(-2);
    assert(isListening);
    sample_listen(2);   // isolated spike above line
    assert(isListening);
    sample_listen(-2);  // 4 of last 5 below + most recent below => closes!
    assert(!isListening && !audio);

    // 3d. Isolated spike in middle (w,w,L,w,w) => closes on 5th sample.
    open_vfo_carrier(S_STEP_25_0kHz, BK4819_FILTER_BW_WIDE, 20);
    sample_listen(20);
    sample_listen(-3);
    sample_listen(-3);
    sample_listen(4);
    assert(isListening);
    sample_listen(-3);
    assert(isListening);
    sample_listen(-3);
    assert(!isListening);

    // 3e. Strong signal fading 12 dB while staying above the line => keeps RX
    //     (must not be cut by the removed 10 dB relative abrupt-drop rule).
    open_vfo_carrier(S_STEP_25_0kHz, BK4819_FILTER_BW_WIDE, 40);
    sample_listen(40);
    sample_listen(16);
    sample_listen(16);
    assert(isListening && audio);

    // 4. SPI overhead audit during 320 ticks of steady audio (VFO 25 kHz & 5 kHz,
    //    MR, A-B): exactly 10 REG_67 reads, 0 REG_63 reads, 0 REG_43 writes,
    //    1 REG_0C read, 1 status-line blit.
    for (unsigned mode = 0; mode < 4; ++mode)
    {
        if (mode == 0)
            open_vfo_carrier(S_STEP_25_0kHz, BK4819_FILTER_BW_WIDE, 24);
        else if (mode == 1)
            open_vfo_carrier(S_STEP_5_0kHz, BK4819_FILTER_BW_WIDE, 24);
        else if (mode == 2)
        {
            reset();
            gScanRangeStart = 43000000;
            gScanRangeStop = 43040000;
            SetScanGeometry(S_STEP_25_0kHz, STEPS_16);
            initialCalibrationPending = true;
            RearmRuntimeState();
            sweep();
            carrier = 43010000;
            carrier_raw = raw_for_open_delta(24);
            InitScanPosition();
            for (unsigned i = 0; !isListening && i < 64; ++i)
                UpdateScan();
            assert(isListening);
        }
        else
        {
            reset();
            memory(0, 43310000, 1);
            memory(1, 43320000, 1);
            ToggleSpectrumMode();
            sweep();
            carrier = 43310000;
            carrier_raw = raw_for_open_delta(24);
            InitScanPosition();
            for (unsigned i = 0; !isListening && i < 16; ++i)
                UpdateScan();
            assert(isListening);
        }
        // Complete initial 25 ms full check so we enter steady-state audio.
        while (listenT)
            Tick();
        Tick();
        assert(isListening && listenT == LISTEN_SAMPLE_TICKS);
        statuslineUpdateTimer = 0;
        redrawStatus = false;
        reset_spi_counters();
        for (unsigned s = 0; s < LISTEN_FULL_CHECK_SAMPLES; ++s)
        {
            while (listenT)
                Tick();
            Tick();
        }
        assert(isListening && audio);
        assert(spi_glitch_reads == 0);
        assert(spi_rssi_reads == LISTEN_FULL_CHECK_SAMPLES);
        assert(spi_reg43_writes == 0);
        assert(spi_int_reads == 1);
        assert(adc_reads == 1);
        if (spectrumChannelMode)
            assert(status_blits == 1);
        assert(delay_ms_total == LISTEN_FULL_CHECK_SAMPLES * LISTEN_SAMPLE_TICKS);
    }

    // 5. REG_43 mismatch protection in BOTH directions (without periodic swaps):
    // 5a. NARROW / NARROWER reading lower than sweep filter (-3 dB and -5 dB):
    //     must NOT close while sweep RSSI >= line, learns delta once, then 0
    //     REG_43 writes during steady reception, and closes cleanly on drop.
    const int negOffsets[] = {-6, -10};
    const BK4819_FilterBandwidth_t narrowBws[] = {BK4819_FILTER_BW_NARROW,
                                                  BK4819_FILTER_BW_NARROWER};
    for (unsigned bi = 0; bi < ARRAY_SIZE(narrowBws); ++bi)
    {
        open_vfo_carrier(S_STEP_25_0kHz, narrowBws[bi], 2); // +1 dB above line on scan
        listen_rssi_offset = negOffsets[bi];
        for (unsigned s = 0; s < 6; ++s)
            sample_listen(2);
        assert(isListening && audio); // confirmed on scan filter, delta learned
        assert(listen.scanDelta == -negOffsets[bi]);
        reset_spi_counters();
        for (unsigned s = 0; s < 20; ++s)
            sample_listen(2);
        assert(isListening && audio);
        assert(spi_reg43_writes == 0 && spi_glitch_reads == 0);
        // Real drop on sweep filter (-10 = -5 dB below line) closes in 2 samples.
        sample_listen(-10);
        assert(isListening);
        sample_listen(-10);
        assert(!isListening && !audio);
        listen_rssi_offset = 0;
    }

    // 5b. NARROWER makes a mild scan drop (-1.5 dB) look like a deep drop (-4.5 dB):
    //     confirmation on 2nd sample sees scan is only mild => keeps RX, learns
    //     delta, preserves the 2 mild samples in the window, closes on 4th sample.
    open_vfo_carrier(S_STEP_25_0kHz, BK4819_FILTER_BW_NARROWER, 20);
    sample_listen(20);
    listen_rssi_offset = -6; // -3 dB listen bias (not learned yet while strong)
    sample_listen(-3);       // scan = -1.5 dB, listen = -4.5 dB (looks deep!)
    assert(isListening);
    sample_listen(-3);       // 2nd deep look -> confirms on scan (-1.5 dB = mild) -> stays open!
    assert(isListening && listen.scanDelta == 6);
    sample_listen(-3);       // 3rd mild sample -> stays open
    assert(isListening);
    sample_listen(-3);       // 4th mild sample (4 of 5) -> closes!
    assert(!isListening && !audio);
    listen_rssi_offset = 0;

    // 5c. WIDE reading higher than narrow scan filter (+4 dB on noise):
    //     strong carrier drops to WIDE noise (+2 dB above line, scan -2 dB below).
    open_vfo_carrier(S_STEP_5_0kHz, BK4819_FILTER_BW_WIDE, 24);
    sample_listen(24);
    assert(isListening && listen.scanDelta == LISTEN_DELTA_UNSET);
    listen_rssi_offset = 8; // +4 dB wider noise floor in WIDE vs 5 kHz scan
    sample_listen(-4);      // scan = -2 dB, listen = +2 dB -> resyncs & counts 1st low
    assert(isListening && listen.scanDelta == -8);
    sample_listen(-4);      // 2nd low (no REG_43 swap needed)
    sample_listen(-4);      // 3rd low
    assert(isListening);
    sample_listen(-4);      // 4th low -> closes!
    assert(!isListening && !audio);
    listen_rssi_offset = 0;

    // 5d. Weak pulse opens on 5 kHz scan and immediately drops to WIDE noise
    //     (+1 dB above line in WIDE, -5 dB below line in scan) => closes fast!
    open_vfo_carrier(S_STEP_5_0kHz, BK4819_FILTER_BW_WIDE, 2);
    listen_rssi_offset = 12; // +6 dB wider noise
    sample_listen(-10);      // scan = -5 dB, listen = +1 dB -> initial resync -> 1st deep
    assert(isListening && listen.scanDelta == -12);
    sample_listen(-10);      // 2nd consecutive deep -> closes!
    assert(!isListening && !audio);
    listen_rssi_offset = 0;

    // 5e. Steady weak signal in WIDE (+2 dB above line): calibrates once on entry
    //     and performs 0 REG_43 writes during the next 640 ticks.
    open_vfo_carrier(S_STEP_25_0kHz, BK4819_FILTER_BW_WIDE, 4);
    listen_rssi_offset = 4;
    sample_listen(4); // initial calibration
    assert(isListening && listen.scanDelta == -4);
    reset_spi_counters();
    for (unsigned s = 0; s < 20; ++s)
        sample_listen(4);
    assert(isListening && spi_reg43_writes == 0 && spi_glitch_reads == 0);
    listen_rssi_offset = 0;

    // 6. CSS tail detection and stale-latch cleanup.
    open_vfo_carrier(S_STEP_25_0kHz, BK4819_FILTER_BW_WIDE, 20);
    // Simulate a stale tail latch when closing by RSSI, then verify next RX does not false-close.
    regs[BK4819_REG_0C] = 1u;
    regs[BK4819_REG_02] = BK4819_REG_02_CxCSS_TAIL;
    sample_listen(20); // first sample is a full check -> CSS tail closes immediately!
    assert(!isListening && !audio && regs[BK4819_REG_3F] == 0 && regs[BK4819_REG_02] == 0);
    // Leave REG_0C<0>/REG_02 dirty before reopening; setTailFoundInterrupt() clears REG_0C<0>.
    regs[BK4819_REG_0C] = 1u;
    regs[BK4819_REG_02] = BK4819_REG_02_CxCSS_TAIL;
    ToggleRX(true);
    assert((regs[BK4819_REG_0C] & 1u) == 0);
    sample_listen(20);
    assert(isListening && audio);

    // 7. STILL (PTT) closes with adaptive tolerance (never touching REG_43 while open),
    //    and monitorMode (SIDE1) never closes by level and minimizes SPI reads.
    open_vfo_carrier(S_STEP_25_0kHz, BK4819_FILTER_BW_WIDE, 20);
    press(KEY_PTT, 4);
    assert(currentState == STILL && isListening);
    sample_listen(20);
    reset_spi_counters();
    sample_listen(-2);
    sample_listen(-2);
    sample_listen(-2);
    assert(isListening && spi_reg43_writes == 0 && spi_glitch_reads == 0);
    sample_listen(-2); // 4th mild drop -> closes STILL RX
    assert(!isListening && !audio);

    // Reopen STILL and toggle monitorMode (SIDE1).
    carrier_raw = raw_for_open_delta(20);
    UpdateStill();
    assert(isListening && audio);
    sample_listen(20);
    press(KEY_SIDE1, 4);
    assert(monitorMode);
    carrier_raw = raw_for_open_delta(-40);
    reset_spi_counters();
    for (unsigned s = 0; s < 20; ++s) // 640 ticks
    {
        listenT = 0;
        UpdateListening();
    }
    assert(isListening && audio);
    assert(spi_rssi_reads == 2 && spi_glitch_reads == 0 && spi_reg43_writes == 0);
    // Turn monitorMode off => closes in 2 deep samples.
    press(KEY_SIDE1, 4);
    assert(!monitorMode);
    listenT = 0;
    UpdateListening();
    assert(isListening);
    listenT = 0;
    UpdateListening();
    assert(!isListening && !audio);

    // 8. Dynamic KEY_6 (listenBw) and KEY_STAR (raise line) during active RX.
    open_vfo_carrier(S_STEP_5_0kHz, BK4819_FILTER_BW_WIDE, 24);
    sample_listen(24);
    // Raise trigger line above carrier while WIDE overreads by +4 dB.
    listen_rssi_offset = 8;
    carrier_raw = raw_for_open_delta(2); // scan = +1 dB
    sample_listen(2);
    assert(isListening);
    // KEY_STAR raises line by 1 dB per press (2 presses => scan is now -1 dB, listen +3 dB).
    press(KEY_STAR, 4);
    press(KEY_STAR, 4);
    assert(listen.scanDelta == LISTEN_DELTA_UNSET);
    for (unsigned s = 0; s < 4; ++s)
    {
        listenT = 0;
        UpdateListening();
    }
    assert(!isListening && !audio);

    // KEY_6 resets filter delta cleanly while listening.
    open_vfo_carrier(S_STEP_25_0kHz, BK4819_FILTER_BW_NARROW, 2);
    listen_rssi_offset = -6;
    for (unsigned s = 0; s < 5; ++s)
        sample_listen(2);
    assert(isListening && listen.scanDelta == 6);
    press(KEY_6, 4); // NARROW -> NARROWER
    assert(isListening && listen.scanDelta == LISTEN_DELTA_UNSET);
    listen_rssi_offset = 0;
}

static void test_filter_shift(unsigned kind)
{
    // A change in the filter offset hides a small level drop (or even
    // raises the listen reading). The old offset would hold RX indefinitely.
    // Near the noise it closes at once. Higher up, half a dB is within the
    // tolerance and only the forced check notices.
    const int offsets[] = {-10, 0, 4};
    for (unsigned b = 0; b < ARRAY_SIZE(offsets); ++b)
    for (int shift = -1; shift <= 1; shift += 2)
    {
        open_carrier(kind, S_STEP_25_0kHz, b ? BK4819_FILTER_BW_WIDE : BK4819_FILTER_BW_NARROW, 4);
        listen_rssi_offset = offsets[b];
        for (unsigned i = 0; i < 5; ++i)
            sample_listen(4);
        assert(isListening && listen.scanDelta == -offsets[b]);
        reset_spi_counters();
        for (unsigned i = 0; i < 200; ++i)
            sample_listen(i % 5 ? 4 : 5); // occasional half-dB fluctuation
        assert(isListening && !spi_reg43_writes && !spi_glitch_reads);

        listen_rssi_offset += 6 + shift;
        for (unsigned i = 0; i < (b ? HELD_SAMPLES : 6) && isListening; ++i)
            sample_listen(-2);
        assert(!isListening && !audio && !green);
    }

    // After a strong signal, even the noise on the listen filter can be
    // above the former +8 dB resync band. A deep drop still needs two lows.
    open_carrier(kind, S_STEP_5_0kHz, BK4819_FILTER_BW_WIDE, 36);
    sample_listen(36);
    listen_rssi_offset = 30;
    reset_spi_counters();
    sample_listen(-10);
    sample_listen(-10);
    assert(isListening && !spi_reg43_writes); // a fade of a mobile station looks the same
    sample_listen(-10);
    assert(isListening && listen.scanDelta == -30);
    sample_listen(-10);
    assert(!isListening);

    // A nearby signal may swamp the listen filter before its first sample.
    // Clipping the learned offset to 32 dB would hold this case above the line.
    open_carrier(kind, S_STEP_5_0kHz, BK4819_FILTER_BW_WIDE, 4);
    listen_rssi_offset = 80;
    for (unsigned i = 0; i < 4; ++i)
        sample_listen(-2);
    assert(!isListening);

    // Small shifts can also be hidden above the risk band before an offset
    // has been learned. A stable new reading must trigger a single check.
    open_carrier(kind, S_STEP_5_0kHz, BK4819_FILTER_BW_WIDE, 24);
    sample_listen(24);
    listen_rssi_offset = 24;
    for (unsigned i = 0; i < 6 && isListening; ++i)
        sample_listen(-2);
    assert(!isListening);
}

static void test_listen_checks(unsigned kind)
{
    // Each check swaps REG_43 with the audio open and is heard as a tick. A
    // signal whose level keeps moving must not ask for one after another,
    // also when the scan filter loses part of it (off the step grid, wide FM).
    static const int8_t moves[][10] = {
        {0, 1, 0, 1, 1, 1, 0, 0, 0, 1},             // half a dB
        {0, 0, 0, 2, 2, 2, 2, 0, 0, 0},             // 1 dB
        {0, 1, 2, 3, 4, 4, 3, 2, 1, 0},             // 2 dB, slowly
        {0, 0, 0, 0, 0, 4, 4, 4, 4, 4},             // 2 dB, at once
        {0, 0, 0, 0, 0, -20, -20, -20, -20, -20},   // 10 dB, a mobile station
    };
    const int losses[] = {0, 8, 20};
    for (unsigned m = 0; m < ARRAY_SIZE(moves); ++m)
    for (unsigned l = 0; l < ARRAY_SIZE(losses); ++l)
    {
        open_carrier(kind, S_STEP_12_5kHz, BK4819_FILTER_BW_WIDE, 40);
        reset_spi_counters();
        for (unsigned i = 0; i < 3 * LISTEN_RECHECK_COUNT * LISTEN_FULL_CHECK_SAMPLES; ++i)
            sample_filters(40 + moves[m][i % 10], 40 + losses[l] + moves[m][i % 10]);
        assert(isListening && audio);
        // The three forced ones, plus those that widen the tolerance.
        assert(spi_reg43_writes / 2 <= (m < 4 ? 6 : 14));
    }

    // A slow 10 dB fade asks for none, and a new reception counts from zero.
    open_carrier(kind, S_STEP_12_5kHz, BK4819_FILTER_BW_WIDE, 40);
    for (unsigned rx = 0; rx < 2; ++rx)
    {
        reset_spi_counters();
        for (unsigned i = 0; i < (LISTEN_RECHECK_COUNT - 1) * LISTEN_FULL_CHECK_SAMPLES; ++i)
        {
            const int fade = 20 - my_abs((int)(i % 130) - 65) * 20 / 65;
            sample_filters(40 + fade, 40 + fade);
        }
        assert(isListening && !spi_reg43_writes);
        ToggleRX(false);
        ToggleRX(true);
    }

    // A second signal enters the listen filter, then the station ends.
    // Station, second signal and both together, in half dB over the line.
    static const int8_t levels[][3] = {{24, 18, 28}, {24, 24, 30}, {24, 40, 41}};
    for (unsigned c = 0; c < ARRAY_SIZE(levels); ++c)
    for (unsigned early = 0; early < 2; ++early)
    for (unsigned jitter = 0; jitter < 2; ++jitter)
    {
        open_carrier(kind, S_STEP_5_0kHz, BK4819_FILTER_BW_WIDE, levels[c][0]);
        for (unsigned i = 0; i < 60; ++i)
        {
            const int j = jitter && i / 3 % 2;
            sample_filters(levels[c][0] + j, levels[c][early || i >= 30 ? 2 : 0] + j);
        }
        assert(isListening && audio);
        // Here only the stronger one with an unsteady level hides the end.
        const unsigned limit = c == 2 && jitter ? HELD_SAMPLES : 4;
        for (unsigned i = 0; i < limit && isListening; ++i)
            sample_filters(-20, levels[c][1] + (jitter && i / 3 % 2));
        assert(!isListening && !audio && !green);
    }

    // Minutes of a steady station do not widen the tolerance, so a second
    // signal 8 dB weaker does not hide its end.
    open_carrier(kind, S_STEP_5_0kHz, BK4819_FILTER_BW_WIDE, 40);
    for (unsigned i = 0; i < 10 * LISTEN_RECHECK_COUNT * LISTEN_FULL_CHECK_SAMPLES; ++i)
        sample_filters(40, 40);
    for (unsigned i = 0; i < 30; ++i)
        sample_filters(40, 41);
    assert(isListening && audio);
    for (unsigned i = 0; i < 4 && isListening; ++i)
        sample_filters(-20, 24);
    assert(!isListening && !audio && !green);

    // That hold is about half a minute on the radio, LCD transfers included.
    open_carrier(kind, S_STEP_5_0kHz, BK4819_FILTER_BW_WIDE, 24);
    for (unsigned i = 0; i < 60; ++i)
        sample_filters(24, 41 + i / 3 % 2);
    const uint32_t end = now_us;
    carrier_raw = raw_for_open_delta(-20);
    for (unsigned i = 0; isListening; ++i)
    {
        listen_rssi_offset = 60 + i / 3 % 2;
        do
            Tick();
        while (listenT);
        assert(now_us - end < 36000000);
    }

    // With the line lowered by F, the noise that the wider listen filter adds
    // stays above it. A signal that fades into that noise closes RX as it
    // falls below the line, without waiting for the forced check. When that
    // noise moves across the line every few samples, the forced check still
    // comes on time.
    for (unsigned period = 3; period <= 8; period += 5)
    {
        open_carrier(kind, S_STEP_5_0kHz, BK4819_FILTER_BW_WIDE, 8);
        settings.rssiTriggerLevel = bandNoise[FREQUENCY_GetBand(carrier)] + 6 - LISTEN_OPEN_HYST_RSSI;
        const unsigned fall = 4 * (16 + 6);
        for (unsigned i = 0; i < fall + (period == 3 ? HELD_SAMPLES : 0) && isListening; ++i)
        {
            const int scan = 16 - (int)MIN(i, fall) / 4;
            sample_filters(scan, MAX(scan, 2) + i / period % 2);
            assert(isListening || scan < 0);
        }
        assert(!isListening && !audio && !green);
    }
}

// At steps of 15 kHz and up the scan filter is wider than N and N+ and reads
// the same station. MR and A-B make no checks then, and still close at once.
static void test_narrow_listen(void)
{
    for (unsigned kind = SWEEP_RANGE; kind < SWEEP_KINDS; ++kind)
    for (unsigned bw = BK4819_FILTER_BW_NARROW; bw <= BK4819_FILTER_BW_NARROWER; ++bw)
    {
        for (unsigned step = S_STEP_15_0kHz; step <= S_STEP_25_0kHz; ++step)
        for (unsigned wider = 0; wider < 2; ++wider)
        {
            open_carrier(kind, step, bw, 40);
            if (wider)
            {
                // A station wider than the filter reads more on the scan
                // filter. That offset is checked again until it is gone.
                sample_filters(40, -10);
                sample_filters(40, -10);
                assert(isListening && listen.scanDelta == 50);
                for (unsigned i = 0; i < LISTEN_SHIFT_SAMPLES; ++i)
                    sample_filters(40, 40);
                assert(isListening && !listen.scanDelta);
            }
            reset_spi_counters();
            for (unsigned i = 0; i < 3 * LISTEN_RECHECK_COUNT * LISTEN_FULL_CHECK_SAMPLES; ++i)
            {
                const int move = i / 5 % 2 * 4; // 2 dB
                sample_filters(40 + move, 38 + move);
            }
            assert(isListening && audio && !spi_reg43_writes);
            sample_filters(-10, -12);
            assert(isListening);
            sample_filters(-10, -12);
            assert(!isListening && !audio && !green);
        }

        // At smaller steps it is the narrower one, and a second signal can
        // hide the end of the station only until the next check.
        open_carrier(kind, S_STEP_12_5kHz, bw, 24);
        for (unsigned i = 0; i < 60; ++i)
            sample_filters(24, 41 + i / 3 % 2);
        for (unsigned i = 0; i < HELD_SAMPLES && isListening; ++i)
            sample_filters(-20, 40 + i / 3 % 2);
        assert(!isListening && !audio && !green);
    }
}

static void open_mixed_list_carrier(void)
{
    InitScanPosition();
    for (unsigned i = 0; !isListening && i < 99; ++i)
    {
        if (newScanStart)
            InitScanPosition();
        newScanStart = false;
        UpdateScan();
    }
    assert(isListening && audio && tuned == carrier);
}

// A voice whose level moves by 1 dB, for three recheck periods.
static void listen_to_voice(int level)
{
    reset_spi_counters();
    for (unsigned i = 0; i < 3 * LISTEN_RECHECK_COUNT * LISTEN_FULL_CHECK_SAMPLES; ++i)
    {
        const int voice = level + (i % 10 / 3 == 1 ? 2 : 0);
        sample_filters(voice, voice);
    }
    assert(isListening && spi_reg43_writes / 2 <= 6);
}

static void test_mixed_list_listen(void)
{
    int8_t original[7];
    memcpy(original, dBmCorrTable, sizeof(original));

    // The line is lowered to 3 dB over the noisiest band. A station of that
    // band, unsteady for a while, fades into the noise, and what the wider
    // listen filter adds to it stays over the line. RX closes as the station
    // falls below the line, however quiet the other band is.
    for (int gap = 0; gap <= 15; gap += 5)
    {
        start_mixed_list(20, 2, gap);
        calibrate();
        settings.rssiTriggerLevel = raw + 2 * (RSSI_BIAS_DBM - 170 + gap) + 6 - LISTEN_OPEN_HYST_RSSI;
        carrier = 14500000 + 1250 * 20;
        carrier_raw = raw + 46;
        open_mixed_list_carrier();
        for (unsigned i = 0; i < 300; ++i)
            sample_filters(40 + i / 4 % 3 * 4, 40 + i / 4 % 3 * 4);
        for (unsigned i = 0; i < 4 * 46 + 8 && isListening; ++i)
        {
            const int scan = 40 - (int)i / 4;
            sample_filters(scan, MAX(scan, 5) + i / 8 % 2);
            assert(isListening || scan < 0);
        }
        assert(!isListening && !audio && !green);
    }

    // The line is lowered to 10 dB over the quieter band, which is only 2 dB
    // over the noise of the other one. A voice on the quieter band is far from
    // its own noise and does not ask for one check after another.
    start_mixed_list(20, 6, 8);
    calibrate();
    settings.rssiTriggerLevel = raw + 2 * (RSSI_BIAS_DBM - 170) + 20 - LISTEN_OPEN_HYST_RSSI;
    carrier = 43300000 + 1250 * 7;
    carrier_raw = raw + 24;
    open_mixed_list_carrier();
    listen_to_voice(4);

    // The only channel of a band was on the air while calibrating, so its
    // level was taken for noise. The same goes once F brings the line below it.
    start_mixed_list(20, 1, 0);
    carrier = 14500000 + 1250 * 20;
    carrier_raw = raw + 30;
    calibrate();
    assert(!isListening);
    while (GetOpenLevel() > raw + 2 * (RSSI_BIAS_DBM - 170) + 20)
        UpdateRssiTriggerLevel(false);
    open_mixed_list_carrier();
    listen_to_voice(10);
    memcpy(dBmCorrTable, original, sizeof(original));
}

static void test_vfo_center_anchor(void)
{
    // 1. Cycling KEY_4 (stepsCount) through 1024x/2048x at wide steps (100k/50k/25k/8.33k)
    //    must clamp the displayed window transiently without destroying vfoCenter
    //    or channel grid alignment when returning to 16x/32x/64x.
    const uint32_t freqs[] = {
        8810000, 10000000, 11800000, 12150000, 14550000,
        25000000, 34500000, 40200000, 43392500, 46256250, 129000000
    };
    const ScanStep wideSteps[] = {
        S_STEP_8_33kHz, S_STEP_25_0kHz, S_STEP_50_0kHz, S_STEP_100_0kHz
    };
    for (int en350 = 0; en350 <= 1; ++en350)
    for (unsigned si = 0; si < ARRAY_SIZE(wideSteps); ++si)
    for (unsigned fi = 0; fi < ARRAY_SIZE(freqs); ++fi)
    {
        reset();
        gSetting_350EN = en350 != 0;
        SetScanGeometry(wideSteps[si], STEPS_64);
        CenterVfoScanWindowOn(freqs[fi]);
        assert(vfoCenter == freqs[fi]);

        for (unsigned t = 0; t < 8; ++t)
        {
            ToggleStepsCount();
            assert(vfoCenter == freqs[fi]);
            assert(ValidRx(windowStart) && ValidRx(GetFEnd()));
            if (settings.stepsCount == STEPS_32)
            {
                const uint32_t bw = GetBW();
                const uint32_t idealStart = freqs[fi] - bw / 2;
                if (ValidRx(idealStart) && ValidRx(idealStart + bw) &&
                    (gSetting_350EN || (idealStart < 35000000) == (idealStart + bw < 35000000)))
                {
                    assert(windowStart == idealStart);
                    assert(ScanFrequencyAt(16) == freqs[fi]);
                }
            }
        }
    }

    // Specific regression: UHF 462.5625 / 433.925 and FM 100.000 @ 100 kHz with 350 En OFF.
    // Cycling 64x -> ... -> 2048x (clamped at 400 / 18 MHz) -> 16x -> 32x must land
    // back on the exact original center and channel fraction.
    const uint32_t clampedCases[][2] = {
        {46256250, 40000000},
        {43392500, 40000000},
        {10000000, F_MIN},
        {11800000, F_MIN},
    };
    for (unsigned i = 0; i < ARRAY_SIZE(clampedCases); ++i)
    {
        reset();
        gSetting_350EN = false;
        SetScanGeometry(S_STEP_100_0kHz, STEPS_64);
        CenterVfoScanWindowOn(clampedCases[i][0]);
        while (settings.stepsCount != STEPS_2048)
            ToggleStepsCount();
        assert(windowStart == clampedCases[i][1]);
        assert(vfoCenter == clampedCases[i][0]);
        ToggleStepsCount(); // 16x
        ToggleStepsCount(); // 32x
        assert(settings.stepsCount == STEPS_32);
        assert(windowStart == clampedCases[i][0] - 160000u);
        assert(ScanFrequencyAt(16) == clampedCases[i][0]);
    }

    // 2. Step changes (1/7) at 2048x through clamped 100 kHz and back to 8.33/25 kHz
    //    keep vfoCenter intact (118.000 MHz clamps at F_MIN on 2048x 100 kHz: 118 - 102.4 < 18).
    reset();
    gSetting_350EN = false;
    SetScanGeometry(S_STEP_8_33kHz, STEPS_2048);
    CenterVfoScanWindowOn(11800000);
    while (effectiveStep != S_STEP_100_0kHz)
        UpdateScanStep(true);
    assert(windowStart == F_MIN && vfoCenter == 11800000);
    while (effectiveStep != S_STEP_8_33kHz)
        UpdateScanStep(false);
    assert(ScanFrequencyAt(1024) == 11800000);

    // 3. Long-MENU reset from a clamped 2048x 100 kHz window restores 64x 25 kHz
    //    centered on the original vfoCenter.
    reset();
    gSetting_350EN = false;
    SetScanGeometry(S_STEP_100_0kHz, STEPS_2048);
    CenterVfoScanWindowOn(46256250);
    assert(windowStart == 40000000);
    ResetSpectrumToDefaults();
    assert(settings.scanStepIndex == S_STEP_25_0kHz && settings.stepsCount == STEPS_64);
    assert(ScanFrequencyAt(32) == 46256250);

    // 4. 350 <-> 400 MHz boundary crossing (350 En OFF):
    //    - DOWN from 400 MHz lands on step-aligned upper edge (no off-by-10Hz .99999),
    //    - UP from that edge crosses cleanly to 400 MHz even at minimum pan step (10 kHz),
    //    - STILL (span == 0) keeps exact 34999999 <-> 40000000 behavior.
    for (unsigned step = 0; step < ARRAY_SIZE(scanStepValues); ++step)
    {
        reset();
        gSetting_350EN = false;
        SetScanGeometry(step, STEPS_32);
        CenterVfoScanWindowOn(40000000 + GetBW() / 2);
        assert(windowStart == 40000000);
        UpdateCurrentFreq(false);
        const uint32_t expectedEdge = 35000000u - (step == S_STEP_8_33kHz ? 2500u : scanStepValues[step]);
        assert(GetFEnd() == expectedEdge && ValidRx(windowStart) && ValidRx(GetFEnd()));
        if (step != S_STEP_8_33kHz && (35000000u % scanStepValues[step]) == 0)
            assert(windowStart % scanStepValues[step] == 0);
        if (step == S_STEP_8_33kHz)
            assert(GetFEnd() % 2500u == 0);

        // Even with the smallest pan step (10 kHz), UP must not stall at the 350 MHz edge.
        settings.frequencyChangeStep = 1000u;
        UpdateCurrentFreq(true);
        assert(windowStart == 40000000);
    }
    assert(RxWindowStart(36000000, 0, 0) == 34999999);
    assert(RxWindowStart(34999999 + 100, 0, 1) == 40000000);
    assert(RxWindowStart(40000000 - 100, 0, -1) == 34999999);

    // 5. Explicit UP/DOWN pan updates vfoCenter and subsequent KEY_4 cycling preserves it.
    reset();
    gSetting_350EN = false;
    SetScanGeometry(S_STEP_100_0kHz, STEPS_32);
    CenterVfoScanWindowOn(43392500);
    UpdateCurrentFreq(true); // +1.6 MHz -> center 435.52500
    assert(vfoCenter == 43552500 && ScanFrequencyAt(16) == 43552500);
    for (unsigned t = 0; t < 8; ++t)
        ToggleStepsCount();
    assert(settings.stepsCount == STEPS_32);
    assert(vfoCenter == 43552500 && ScanFrequencyAt(16) == 43552500);
}

int main(void)
{
    // radio.c mutes the speaker through the real GPIO port.
    void *const gpio = (void *)0x50000000;
    assert(mmap(gpio, 0x2000, PROT_READ | PROT_WRITE,
                MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0) == gpio);
    test_geometry();
    test_lists();
    test_entry();
    test_handoff();
    test_keys();
    test_tuning();
    test_vfo_edges_and_pan();
    test_reception();
    test_capture();
    test_vfo_bursts();
    test_adaptive_listen();
    for (unsigned kind = 0; kind < SWEEP_KINDS; ++kind)
    {
        test_filter_shift(kind);
        test_listen_checks(kind);
    }
    test_narrow_listen();
    test_mixed_list_listen();
    test_display();
    test_graph_labels();
    test_scale_keys();
    test_short_calibration();
    test_band_noise();
    test_range_calibration();
    test_seek();
    test_channel_profile();
    test_demodulators();
    test_sweep_receiver();
    test_profile_storage();
    test_first_install();
    test_main_filters();
    test_jump_to_1ghz();
    test_keys_during_scan();
    test_skip_during_scan();
    test_settings_during_scan();
    test_end_of_scan();
    test_fixed_listen_filter();
    test_peak_height();
    test_main_interface();
    test_airband();
    test_vfo_center_anchor();
    puts("Spectrum + Main + Airband PASS: 15 steps, 8 counts, MR 1..1024, A/B/C/D, airband 8.33/25 kHz, vfoCenter anchor, keyboard, RX, adaptive listen, display, REG_43");
    return 0;
}
