/* Copyright 2023 Dual Tachyon
 * https://github.com/DualTachyon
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

#include <assert.h>
#include <stdint.h>
#include <string.h>

#include "am_fix.h"
#include "app/action.h"

#ifdef ENABLE_AIRCOPY
    #include "app/aircopy.h"
#endif
#ifdef ENABLE_FEAT_F4HWN_BEAM
    #include "app/beam.h"
#endif
#include "app/app.h"
#include "app/chFrScanner.h"
#include "app/dtmf.h"
#ifdef ENABLE_FLASHLIGHT
    #include "app/flashlight.h"
#endif
#ifdef ENABLE_FMRADIO_EMBEDDED
    #include "app/fm.h"
    #include "ui/fmradio.h"
#endif
#include "app/generic.h"
#include "app/main.h"
#include "app/menu.h"
#ifdef ENABLE_MESSENGER
    #include "app/messenger.h"
    #include "app/messenger_rf.h"
#endif
#ifdef ENABLE_GOGUFW_RF_LOG
    #include "app/rf_log.h"
#endif
#include "app/scanner.h"
#ifdef ENABLE_FEAT_F4HWN_OVERLAY_APPS
    #include "apps/app_overlay.h"
#endif
#if defined(ENABLE_UART) || defined(ENABLE_USB)
    #include "app/uart.h"
#endif
#include "py32f0xx.h"
#include "audio.h"
#include "board.h"
#ifdef ENABLE_FEAT_F4HWN_SLEEP
    // #include "bsp/dp32g030/pwmplus.h"
#endif
#include "driver/backlight.h"
#include "driver/py25q16.h"
#if defined(ENABLE_FMRADIO_EMBEDDED) || \
    (defined(ENABLE_FEAT_F4HWN_OVERLAY_APPS) && defined(ENABLE_FMRADIO))
    #include "driver/bk1080.h"
#endif
#include "driver/bk4819.h"
#include "driver/gpio.h"
#include "driver/keyboard.h"
#include "driver/st7565.h"
#include "driver/system.h"
#include "dtmf.h"
#include "external/printf/printf.h"
#include "frequencies.h"
#include "functions.h"
#include "helper/battery.h"
#include "misc.h"
#include "radio.h"
#include "scheduler.h"
#include "settings.h"

#if defined(ENABLE_OVERLAY)
    #include "sram-overlay.h"
#endif
#include "ui/battery.h"
#include "ui/helper.h"
#include "ui/inputbox.h"
#include "ui/main.h"
#include "ui/menu.h"
#include "ui/status.h"
#include "ui/ui.h"
#include "ui/welcome.h"
#include "app/scr_hop.h"

#ifdef ENABLE_FEAT_F4HWN_SCREENSHOT
    #include "screenshot.h"
#endif
#ifdef ENABLE_FEAT_F4HWN_K5VIEWER
    #include "k5viewer.h"
#endif

#ifdef ENABLE_FEAT_F4HWN_FULL_WATCH
static void FullWatchPromoteCurrentBackground(bool dataPacket);
#endif

static bool flagSaveVfo;
static bool flagSaveSettings;
static bool flagSaveChannel;
#ifdef ENABLE_FEAT_F4HWN_ACTION_PICKER
/* An EXIT used only to cancel an armed F key must consume the complete key
 * gesture.  Messenger handles EXIT on release, while FM handles it on press. */
static bool sSwallowFExit;
#endif

#ifdef ENABLE_FEAT_F4HWN_SLEEP
static KEY_Code_t gSleepWakeKey = KEY_INVALID;
#endif

#ifdef ENABLE_FEAT_F4HWN_LOGO_SAV
static bool gScreenSaverDisplayed;
static uint8_t gScreenSaverTick;
static uint16_t gMatrixRandom = 0xACE1;
static uint8_t gMatrixHeads[32];
static uint8_t gMatrixSpeeds[32];
static KEY_Code_t gScreenSaverWakeKey = KEY_INVALID;
#endif

static void ProcessKey(KEY_Code_t Key, bool bKeyPressed, bool bKeyHeld);


/* Sized by DISPLAY_N_ELEM: screens without a resident handler in this build
 * (e.g. FM when it is not embedded) stay NULL instead of shrinking the table. */
void (*const ProcessKeysFunctions[DISPLAY_N_ELEM])(KEY_Code_t Key, bool bKeyPressed, bool bKeyHeld) = {
    [DISPLAY_MAIN] = &MAIN_ProcessKeys,
    [DISPLAY_MENU] = &MENU_ProcessKeys,
    [DISPLAY_SCANNER] = &SCANNER_ProcessKeys,

#ifdef ENABLE_FMRADIO_EMBEDDED
    [DISPLAY_FM] = &FM_ProcessKeys,
#endif

#ifdef ENABLE_AIRCOPY
    [DISPLAY_AIRCOPY] = &AIRCOPY_ProcessKeys,
#endif

#ifdef ENABLE_MESSENGER
    [DISPLAY_MESSENGER] = &MSG_ProcessKeys,
#endif
#ifdef ENABLE_GOGUFW_RF_LOG
    [DISPLAY_RF_LOG] = &GOGU_RFLOG_ProcessKeys,
#endif
};

// REGA has a display element with no key handler: its entry simply stays NULL.
static_assert(ARRAY_SIZE(ProcessKeysFunctions) == DISPLAY_N_ELEM);

#ifdef ENABLE_FEAT_F4HWN_LOGO_SAV
static uint8_t ScreenSaverRandom(void)
{
    gMatrixRandom = (uint16_t)(gMatrixRandom * 2053u + 13849u);
    return (uint8_t)(gMatrixRandom >> 8);
}

static void ScreenSaverSetPixel(uint8_t x, uint8_t y, bool fill)
{
    const uint8_t pattern = 1u << (y & 7u);
    
    uint8_t *target = (y < 8) ? &gStatusLine[x] : &gFrameBuffer[(y >> 3) - 1][x];

    if (fill)
        *target |= pattern;
    else
        *target &= (uint8_t)~pattern;
}

static void ScreenSaverDrawMatrixGlyph(uint8_t x, int16_t y, uint8_t glyph)
{
    static const uint8_t glyphs[][3] = {
        {0x1F, 0x11, 0x1F},
        {0x15, 0x1F, 0x15},
        {0x1D, 0x15, 0x17},
        {0x17, 0x15, 0x1D},
        {0x1F, 0x04, 0x1F},
        {0x1B, 0x15, 0x1B},
        {0x0E, 0x11, 0x0E},
        {0x11, 0x0A, 0x04}
    };

    for (uint8_t dx = 0; dx < 3; dx++) {
        uint8_t pixels = glyphs[glyph & 7u][dx];
        for (uint8_t dy = 0; dy < 5; dy++) {
            const int16_t py = y + dy;
            if ((pixels & (1u << dy)) && py >= 0 && py < LCD_HEIGHT)
                ScreenSaverSetPixel(x + dx, (uint8_t)py, true);
        }
    }
}

static void ScreenSaverRenderMatrix(bool reset)
{
    if (reset) {
        for (uint8_t i = 0; i < ARRAY_SIZE(gMatrixHeads); i++) {
            gMatrixHeads[i]  = ScreenSaverRandom() % 112u;
            gMatrixSpeeds[i] = 1u + (ScreenSaverRandom() % 3u);
        }
    } else {
        for (uint8_t i = 0; i < ARRAY_SIZE(gMatrixHeads); i++) {
            gMatrixHeads[i] += gMatrixSpeeds[i];
            if (gMatrixHeads[i] > 112u)
                gMatrixHeads[i] = ScreenSaverRandom() & 0x0Fu;
        }
    }

    UI_StatusClear();
    UI_DisplayClear();

    for (uint8_t col = 0; col < ARRAY_SIZE(gMatrixHeads); col++) {
        const uint8_t x = col * 4u;
        for (uint8_t trail = 0; trail < 8; trail++) {
            const int16_t y = (int16_t)gMatrixHeads[col] - ((int16_t)trail * 7);
            const uint8_t glyph = (uint8_t)(col + trail + gMatrixHeads[col]);

            if (trail == 0) {
                ScreenSaverDrawMatrixGlyph(x, y, glyph);
            } else if ((trail < 4) || ((glyph & 1u) != 0)) {
                ScreenSaverDrawMatrixGlyph(x, y, glyph);
            }
        }
    }

    ST7565_BlitStatusLine();
    ST7565_BlitFullScreen();
}

static void ScreenSaverScrollLogoLine(uint8_t *line)
{
    const uint8_t first = line[0];

    memmove(line, line + 1, LCD_WIDTH - 1);
    line[LCD_WIDTH - 1] = first;
}

static void ScreenSaverRenderLogoPlus(bool reset)
{
    if (reset) {
        UI_DisplayLogo();
        return;
    }

    ScreenSaverScrollLogoLine(gStatusLine);
    for (uint8_t line = 0; line < FRAME_LINES; line++)
        ScreenSaverScrollLogoLine(gFrameBuffer[line]);

    ST7565_BlitStatusLine();
    ST7565_BlitFullScreen();
}

static void ScreenSaverUpdateViewer(void)
{
#ifdef ENABLE_FEAT_F4HWN_K5VIEWER
    K5VIEWER_Update(false);
#endif
}

static bool ScreenSaverCanDisplay(void)
{
    if (gSetting_set_sav == SET_SAV_OFF ||
        gEeprom.BACKLIGHT_TIME == 0 ||
        gEeprom.BACKLIGHT_TIME >= 61 ||
        gScreenSaverDisplayed ||
#ifdef ENABLE_FEAT_F4HWN_SLEEP
        gWakeUp ||
#endif
        gCurrentFunction == FUNCTION_TRANSMIT ||
        FUNCTION_IsRx() ||
        gPttIsPressed ||
        SCANNER_IsScanning() ||
        gScanStateDir != SCAN_OFF ||
        gCssBackgroundScan ||
        gScreenToDisplay == DISPLAY_SCANNER
#ifdef ENABLE_FMRADIO_EMBEDDED
        || (gFM_ScanState != FM_SCAN_OFF && !gFM_FoundFrequency)
#endif
#ifdef ENABLE_FEAT_F4HWN_BEAM
        || gBeamActive
#endif
        )
    {
        return false;
    }

    if (gScreenToDisplay == DISPLAY_MAIN)
        return true;

#ifdef ENABLE_FMRADIO_EMBEDDED
    if (gScreenToDisplay == DISPLAY_FM)
        return true;
#endif

    return false;
}

static void ScreenSaverTryDisplay(void)
{
    if (!ScreenSaverCanDisplay())
        return;

    if (gSetting_set_sav == SET_SAV_LOGO)
        UI_DisplayLogo();
    else if (gSetting_set_sav == SET_SAV_LOGO_PLUS)
        ScreenSaverRenderLogoPlus(true);
    else if (gSetting_set_sav == SET_SAV_MATRIX)
        ScreenSaverRenderMatrix(true);

    gScreenSaverDisplayed = true;
    gScreenSaverTick = 0;
    gUpdateDisplay = false;
    gUpdateStatus = false;
    ScreenSaverUpdateViewer();
}

static void ScreenSaverExit(void)
{
    if (gScreenSaverDisplayed) {
        gScreenSaverDisplayed = false;
        gUpdateDisplay = true;
        gUpdateStatus = true;
    }
}
#endif

bool APP_IsScreenSaverDisplayed(void)
{
#ifdef ENABLE_FEAT_F4HWN_LOGO_SAV
    return gScreenSaverDisplayed;
#else
    return false;
#endif
}

void APP_ModalBacklightTick(bool allowScreenSaver)
{
    if (gNextTimeslice) {
        gNextTimeslice = false;
        BACKLIGHT_Update();

#ifdef ENABLE_FEAT_F4HWN_LOGO_SAV
        bool rendered = false;
        if (gScreenSaverDisplayed) {
            if (gSetting_set_sav == SET_SAV_MATRIX && ++gScreenSaverTick >= 8u) {
                gScreenSaverTick = 0;
                ScreenSaverRenderMatrix(false);
                rendered = true;
            } else if (gSetting_set_sav == SET_SAV_LOGO_PLUS && ++gScreenSaverTick >= 16u) {
                gScreenSaverTick = 0;
                ScreenSaverRenderLogoPlus(false);
                rendered = true;
            }
        }
        if (rendered)
            ScreenSaverUpdateViewer();
#endif
    }

    if (!gNextTimeslice_500ms)
        return;
    gNextTimeslice_500ms = false;

    if (gBacklightCountdown_500ms > 0 &&
        gEeprom.BACKLIGHT_TIME < 61 &&
        --gBacklightCountdown_500ms == 0)
        BACKLIGHT_TurnOff();

#ifdef ENABLE_FEAT_F4HWN_LOGO_SAV
    if (allowScreenSaver && gBacklightCountdown_500ms == 0)
        ScreenSaverTryDisplay();
#else
    (void)allowScreenSaver;
#endif
}

void APP_ModalScreenSaverExit(void)
{
#ifdef ENABLE_FEAT_F4HWN_LOGO_SAV
    ScreenSaverExit();
#endif
}

static void CheckForIncoming(void)
{
    if (!g_SquelchLost)
        return;          // squelch is closed

#ifdef ENABLE_FMRADIO_EMBEDDED
    // Upstream 5.9: FM scan in progress must not be interrupted by main-channel RX.
    if (gFmRadioMode &&
        (gFM_ScanState != FM_SCAN_OFF || gFM_ManualTuneGuard_10ms > 0))
        return;
#endif

#ifdef ENABLE_FEAT_F4HWN_LOGO_SAV
    ScreenSaverExit();
#endif

    // squelch is open

    if (gScanStateDir == SCAN_OFF)
    {   // not RF scanning
        if (gEeprom.DUAL_WATCH == DUAL_WATCH_OFF)
        {   // dual watch is disabled

            #ifdef ENABLE_NOAA
                if (gIsNoaaMode)
                {
                    gNOAA_Countdown_10ms = NOAA_countdown_3_10ms;
                    gScheduleNOAA        = false;
                }
            #endif

            if (gCurrentFunction != FUNCTION_INCOMING)
            {
                FUNCTION_Select(FUNCTION_INCOMING);
            }

            return;
        }

        // dual watch is enabled and we're RX'ing a signal

        if (gRxReceptionMode != RX_MODE_NONE)
        {
            if (gCurrentFunction != FUNCTION_INCOMING)
            {
                FUNCTION_Select(FUNCTION_INCOMING);
            }
            return;
        }

        gDualWatchCountdown_10ms = dual_watch_count_after_rx_10ms;
        gScheduleDualWatch       = false;

        // let the user see DW is not active
        gDualWatchActive = false;
        gUpdateStatus    = true;
    }
    else
    {   // RF scanning
        if (gRxReceptionMode != RX_MODE_NONE)
        {
            if (gCurrentFunction != FUNCTION_INCOMING)
            {
                FUNCTION_Select(FUNCTION_INCOMING);
            }
            return;
        }

        gScanPauseDelayIn_10ms = scan_pause_delay_in_3_10ms;
        gScheduleScanListen    = false;
    }

    gRxReceptionMode = RX_MODE_DETECTED;

    if (gCurrentFunction != FUNCTION_INCOMING)
    {
        FUNCTION_Select(FUNCTION_INCOMING);
    }
}

static void HandleIncoming(void)
{
    if (!g_SquelchLost) {   // squelch is closed
#ifdef ENABLE_DTMF_CALLING
        if (gDTMF_RX_index > 0)
            DTMF_clear_RX();
#endif
        if (gCurrentFunction != FUNCTION_FOREGROUND) {
            FUNCTION_Select(FUNCTION_FOREGROUND);
            gUpdateDisplay = true;
        }
        return;
    }

    bool bFlag = (gScanStateDir == SCAN_OFF && gCurrentCodeType == CODE_TYPE_OFF);

#ifdef ENABLE_NOAA
    if (IS_NOAA_CHANNEL(gRxVfo->CHANNEL_SAVE) && gNOAACountdown_10ms > 0) {
        gNOAACountdown_10ms = 0;
        bFlag               = true;
    }
#endif

    if (g_CTCSS_Lost && gCurrentCodeType == CODE_TYPE_CONTINUOUS_TONE) {
        bFlag       = true;
        gFoundCTCSS = false;
    }

    if (g_CDCSS_Lost && gCDCSSCodeType == CDCSS_POSITIVE_CODE
        && (gCurrentCodeType == CODE_TYPE_DIGITAL || gCurrentCodeType == CODE_TYPE_REVERSE_DIGITAL))
    {
        gFoundCDCSS = false;
    }
    else if (!bFlag)
        return;

#ifdef ENABLE_DTMF_CALLING
    if (gScanStateDir == SCAN_OFF && (gRxVfo->DTMF_DECODING_ENABLE || gSetting_KILLED)) {

        // DTMF DCD is enabled
        DTMF_HandleRequest();
        if (gDTMF_CallState == DTMF_CALL_STATE_NONE) {
            if (gRxReceptionMode != RX_MODE_DETECTED) {
                return;
            }
            gDualWatchCountdown_10ms = dual_watch_count_after_1_10ms;
            gScheduleDualWatch       = false;

            gRxReceptionMode = RX_MODE_LISTENING;

            // let the user see DW is not active
            gDualWatchActive = false;
            gUpdateStatus    = true;

            gUpdateDisplay = true;
            return;
        }
    }
#endif

#ifdef ENABLE_FMRADIO_EMBEDDED
    // Upstream 5.9 defensive guard: stay in FM scan instead of opening main RX audio.
    if (gFmRadioMode && gFM_ScanState != FM_SCAN_OFF)
        return;
#endif

    APP_StartListening(gMonitor ? FUNCTION_MONITOR : FUNCTION_RECEIVE);
}

static void HandleReceive(void)
{
    #define END_OF_RX_MODE_SKIP 0
    #define END_OF_RX_MODE_END  1
    #define END_OF_RX_MODE_TTE  2

    uint8_t Mode = END_OF_RX_MODE_SKIP;

    if (gFlagTailNoteEliminationComplete)
    {
        Mode = END_OF_RX_MODE_END;
        goto Skip;
    }

    if (gScanStateDir != SCAN_OFF && IS_FREQ_CHANNEL(gNextMrChannel))
    { // we are scanning in the frequency mode
        if (g_SquelchLost)
            return;

        Mode = END_OF_RX_MODE_END;
        goto Skip;
    }

    switch (gCurrentCodeType)
    {
        default:
        case CODE_TYPE_OFF:
            break;

        case CODE_TYPE_CONTINUOUS_TONE:
        case CODE_TYPE_DIGITAL:
        case CODE_TYPE_REVERSE_DIGITAL:
            if ((gFoundCTCSS && gFoundCTCSSCountdown_10ms == 0) || (gFoundCDCSS && gFoundCDCSSCountdown_10ms == 0))
            {
                gFoundCTCSS = false;
                gFoundCDCSS = false;
                Mode        = END_OF_RX_MODE_END;
                goto Skip;
            }
            break;
    }

    if (g_SquelchLost)
    {
        #ifdef ENABLE_NOAA
            if (!gEndOfRxDetectedMaybe && !IS_NOAA_CHANNEL(gRxVfo->CHANNEL_SAVE))
        #else
            if (!gEndOfRxDetectedMaybe)
        #endif
        {
            switch (gCurrentCodeType)
            {
                case CODE_TYPE_OFF:
                    if (gEeprom.SQUELCH_LEVEL)
                    {
                        if (g_CxCSS_TAIL_Found)
                        {
                            Mode               = END_OF_RX_MODE_TTE;
                            g_CxCSS_TAIL_Found = false;
                        }
                    }
                    break;

                case CODE_TYPE_CONTINUOUS_TONE:
                    if (g_CTCSS_Lost)
                    {
                        gFoundCTCSS = false;
                    }
                    else
                    if (!gFoundCTCSS)
                    {
                        gFoundCTCSS               = true;
                        gFoundCTCSSCountdown_10ms = 100;   // 1 sec
                    }

                    if (g_CxCSS_TAIL_Found)
                    {
                        Mode               = END_OF_RX_MODE_TTE;
                        g_CxCSS_TAIL_Found = false;
                    }
                    break;

                case CODE_TYPE_DIGITAL:
                case CODE_TYPE_REVERSE_DIGITAL:
                    if (g_CDCSS_Lost && gCDCSSCodeType == CDCSS_POSITIVE_CODE)
                    {
                        gFoundCDCSS = false;
                    }
                    else
                    if (!gFoundCDCSS)
                    {
                        gFoundCDCSS               = true;
                        gFoundCDCSSCountdown_10ms = 100;   // 1 sec
                    }

                    if (g_CxCSS_TAIL_Found)
                    {
                        if (BK4819_GetCTCType() == 1)
                            Mode = END_OF_RX_MODE_TTE;

                        g_CxCSS_TAIL_Found = false;
                    }

                    break;
            }
        }
    }
    else
        Mode = END_OF_RX_MODE_END;

    if (!gEndOfRxDetectedMaybe         &&
         Mode == END_OF_RX_MODE_SKIP   &&
         gNextTimeslice40ms            &&
#ifdef ENABLE_GOGUFW_CRYPTO
         (gEeprom.TAIL_TONE_ELIMINATION || gScrHop.active) &&
#else
         gEeprom.TAIL_TONE_ELIMINATION &&
#endif
         (gCurrentCodeType == CODE_TYPE_DIGITAL || gCurrentCodeType == CODE_TYPE_REVERSE_DIGITAL) &&
         BK4819_GetCTCType() == 1)
        Mode = END_OF_RX_MODE_TTE;
    else
        gNextTimeslice40ms = false;

Skip:
    switch (Mode)
    {
        case END_OF_RX_MODE_SKIP:
            break;

        case END_OF_RX_MODE_END:
#ifdef ENABLE_GOGUFW_CRYPTO
            /* The over ended: by its tail or, with STE OFF, by the squelch right after it. */
            if (gEndOfRxDetectedMaybe ||
                SCHEDULER_GetMs() - gScrHop.tail < SCR_HOP_TAIL_MS)
                SCR_HOP_OverEnded();
#endif
            RADIO_SetupRegisters(true);

            #ifdef ENABLE_NOAA
                if (IS_NOAA_CHANNEL(gRxVfo->CHANNEL_SAVE))
                    gNOAACountdown_10ms = 300;         // 3 sec
            #endif

            gUpdateDisplay = true;

            if (gScanStateDir != SCAN_OFF)
            {

                /*
                switch (gEeprom.SCAN_RESUME_MODE)
                {
                    case SCAN_RESUME_TO:
                        break;

                    case SCAN_RESUME_CO:
                        gScanPauseDelayIn_10ms = scan_pause_delay_in_7_10ms;
                        gScheduleScanListen    = false;
                        break;

                    case SCAN_RESUME_SE:
                        CHFRSCANNER_Stop();
                        break;
                }
                */

                if(gEeprom.SCAN_RESUME_MODE < 81)
                {
                    if(gEeprom.SCAN_RESUME_MODE == 0)
                    {
                        CHFRSCANNER_Stop();
                    }
                    else
                    {
                        gScanPauseDelayIn_10ms = gEeprom.SCAN_RESUME_MODE * (250 / 10); // 250ms
                        gScheduleScanListen    = false;
                    }
                }

                /*
                if(gEeprom.SCAN_RESUME_MODE < 2)
                {
                    gScanPauseDelayIn_10ms = scan_pause_delay_in_6_10ms + (scan_pause_delay_in_6_10ms * 24 * gEeprom.SCAN_RESUME_MODE);
                    gScheduleScanListen    = false;

                }
                else if(gEeprom.SCAN_RESUME_MODE == 2)
                {
                    CHFRSCANNER_Stop();
                }
                */

                /*
                switch (gEeprom.SCAN_RESUME_MODE)
                {
                    case 0:
                        gScanPauseDelayIn_10ms = scan_pause_delay_in_6_10ms;
                        gScheduleScanListen    = false;
                        break;

                    case 1:
                        gScanPauseDelayIn_10ms = scan_pause_delay_in_2_10ms * 5;
                        gScheduleScanListen    = false;
                        break;

                    case 26:
                        CHFRSCANNER_Stop();
                        break;

                    //default:
                    //    gScanPauseDelayIn_10ms = scan_pause_delay_in_5_10ms * (gEeprom.SCAN_RESUME_MODE - 1) * 5;
                    //    break;
                }
                */
            }

            break;

        case END_OF_RX_MODE_TTE:
            if (gEeprom.TAIL_TONE_ELIMINATION) {
                AUDIO_AudioPathOff();

                gTailNoteEliminationCountdown_10ms = 20;
                gFlagTailNoteEliminationComplete   = false;
                gEndOfRxDetectedMaybe = true;
                gEnableSpeaker        = false;
            }
#ifdef ENABLE_GOGUFW_CRYPTO
            else   // the audio goes on; if the squelch closes now, a HOP over has ended
                gScrHop.tail = SCHEDULER_GetMs();
#endif
            break;
    }
}

static void HandlePowerSave()
{
    if (!gRxIdleMode) {
        CheckForIncoming();
    }
}

static void (*HandleFunction_fn_table[])(void) = {
    [FUNCTION_FOREGROUND] = &CheckForIncoming,
    [FUNCTION_TRANSMIT] = &FUNCTION_NOP,
    [FUNCTION_MONITOR] = &FUNCTION_NOP,
    [FUNCTION_INCOMING] = &HandleIncoming,
    [FUNCTION_RECEIVE] = &HandleReceive,
    [FUNCTION_POWER_SAVE] = &HandlePowerSave,
    [FUNCTION_BAND_SCOPE] = &FUNCTION_NOP,
};

static_assert(ARRAY_SIZE(HandleFunction_fn_table) == FUNCTION_N_ELEM);

static void HandleFunction(void)
{
    HandleFunction_fn_table[gCurrentFunction]();
}

void APP_StartListening(FUNCTION_Type_t function)
{
    const unsigned int vfo = gEeprom.RX_VFO;
#ifdef ENABLE_FEAT_F4HWN_LOGO_SAV
    ScreenSaverExit();
#endif

#ifdef ENABLE_FEAT_F4HWN_RX_TX_TIMER
    gRxTimerCountdown_500ms = 7200;
#endif

#ifdef ENABLE_DTMF_CALLING
    if (gSetting_KILLED)
        return;
#endif

#if defined(ENABLE_FMRADIO_EMBEDDED) || \
    (defined(ENABLE_FEAT_F4HWN_OVERLAY_APPS) && defined(ENABLE_FMRADIO))
    bool stopBroadcastFm = false;
#ifdef ENABLE_FMRADIO_EMBEDDED
    stopBroadcastFm = gFmRadioMode;
#endif
#if defined(ENABLE_FEAT_F4HWN_OVERLAY_APPS) && defined(ENABLE_FMRADIO)
    stopBroadcastFm = stopBroadcastFm || APP_FmOverlayActive();
#endif
    if (stopBroadcastFm)
        BK1080_Init0();
#endif

#ifdef ENABLE_FEAT_F4HWN_FULL_WATCH
    FullWatchPromoteCurrentBackground(false);
#endif

    // clear the other vfo's rssi level (to hide the antenna symbol)
    gVFO_RSSI_bar_level[!vfo] = 0;

    AUDIO_AudioPathOn();
    gEnableSpeaker = true;

    if (gSetting_backlight_on_tx_rx & BACKLIGHT_ON_TR_RX) {
        BACKLIGHT_TurnOn();
    }

    if (gScanStateDir != SCAN_OFF)
        CHFRSCANNER_Found();

#ifdef ENABLE_NOAA
    if (IS_NOAA_CHANNEL(gRxVfo->CHANNEL_SAVE) && gIsNoaaMode) {
        gRxVfo->CHANNEL_SAVE        = gNoaaChannel + NOAA_CHANNEL_FIRST;
        gRxVfo->pRX->Frequency      = NoaaFrequencyTable[gNoaaChannel];
        gRxVfo->pTX->Frequency      = NoaaFrequencyTable[gNoaaChannel];
        gEeprom.ScreenChannel[vfo] = gRxVfo->CHANNEL_SAVE;

        gNOAA_Countdown_10ms        = 500;   // 5 sec
        gScheduleNOAA               = false;
    }
#endif

    if (gScanStateDir == SCAN_OFF &&
        gEeprom.DUAL_WATCH != DUAL_WATCH_OFF)
    {   // not scanning, dual watch is enabled

        //gDualWatchCountdown_10ms = dual_watch_count_after_2_10ms;

        const bool isMainTxDualRx =
        (gEeprom.DUAL_WATCH != DUAL_WATCH_OFF) &&
        (gEeprom.CROSS_BAND_RX_TX != CROSS_BAND_OFF);

        // Use a short hold only for MAIN TX DUAL RX, keep legacy hold otherwise
        gDualWatchCountdown_10ms = isMainTxDualRx
            ? dual_watch_count_after_2_10ms / 4 // Short timer = 420 / 4 ...
            : dual_watch_count_after_2_10ms;

        gScheduleDualWatch       = false;

        // when crossband is active only the main VFO should be used for TX
        if(gEeprom.CROSS_BAND_RX_TX == CROSS_BAND_OFF)
            gRxVfoIsActive = true;

        // let the user see DW is not active
        gDualWatchActive = false;
        gUpdateStatus    = true;
    }

    BK4819_SetRxAudioGain();

#ifdef ENABLE_VOICE
    if (gVoiceWriteIndex == 0)       // AM/FM RX mode will be set when the voice has finished
#endif
        RADIO_SetModulation(gRxVfo->Modulation);  // no need, set it now

#ifdef ENABLE_GOGUFW_CRYPTO
    /* Opened inside a HOP resync slot (its tone was just found, or the squelch
     * came back): the burst stays silent, and SCR_HOP_Tick() ends the mute. Our
     * own TX ends the session and leaves rs_mute set until it stops. */
    if (gScrHop.active && gScrHop.rs_mute)
        BK4819_SetAF(BK4819_AF_MUTE);
#endif

    FUNCTION_Select(function);

    bool selectMain = function == FUNCTION_MONITOR;
#ifdef ENABLE_FMRADIO_EMBEDDED
    selectMain = selectMain || gFmRadioMode;
#endif
#if defined(ENABLE_FEAT_F4HWN_OVERLAY_APPS) && defined(ENABLE_FMRADIO)
    selectMain = selectMain || APP_FmOverlayActive();
#endif
    if (selectMain)
    {   // squelch is disabled
        if (gScreenToDisplay != DISPLAY_MENU)     // 1of11 .. don't close the menu
            GUI_SelectNextDisplay(DISPLAY_MAIN);
    }
    else
        gUpdateDisplay = true;

    gUpdateStatus = true;
}

uint32_t APP_SetFreqByStepAndLimits(VFO_Info_t *pInfo, int8_t direction, uint32_t lower, uint32_t upper)
{
    uint32_t Frequency = FREQUENCY_RoundToStep(pInfo->freq_config_RX.Frequency + (direction * pInfo->StepFrequency), pInfo->StepFrequency);

#ifdef ENABLE_FEAT_F4HWN
    if (Frequency > upper)
#else
    if (Frequency >= upper)
#endif
        Frequency =  lower;

    else if (Frequency < lower)
        Frequency = FREQUENCY_RoundToStep(upper - pInfo->StepFrequency, pInfo->StepFrequency);

    return Frequency;
}

uint32_t APP_SetFrequencyByStep(VFO_Info_t *pInfo, int8_t direction)
{
    return APP_SetFreqByStepAndLimits(pInfo, direction, frequencyBandTable[pInfo->Band].lower, frequencyBandTable[pInfo->Band].upper);
}

#ifdef ENABLE_NOAA
    static void NOAA_IncreaseChannel(void)
    {
        if (++gNoaaChannel > 9)
            gNoaaChannel = 0;
    }
#endif

#ifdef ENABLE_FEAT_F4HWN_FULL_WATCH
static VFO_Info_t gFullWatchPriorityVfo[2];
static uint16_t gFullWatchMrChannel[2];
static uint16_t gFullWatchPrioritySourceChannel[2];
static VFO_Info_t *gFullWatchForegroundVfo;
static VFO_Info_t *gFullWatchManualTxVfo;
static VFO_Info_t *gFullWatchBackgroundVfo[2];
static uint8_t gFullWatchCurrentBackground = 0xFFu;
static uint8_t gFullWatchBackgroundCount;
static uint8_t gFullWatchSequenceIndex = 0xFFu;

void APP_FullWatchReset(void)
{
    gFullWatchForegroundVfo = NULL;
    gFullWatchManualTxVfo = NULL;
    gFullWatchCurrentBackground = 0xFFu;
    gFullWatchBackgroundCount = 0;
    gFullWatchSequenceIndex = 0xFFu;
}

static VFO_Info_t *FullWatchLoadPriority(uint8_t priority, uint16_t channel)
{
    VFO_Info_t *vfo = &gFullWatchPriorityVfo[priority];
    // Rebuilding the watch list must preserve edits until PriCh changes.
    if (vfo->pRX == NULL || gFullWatchPrioritySourceChannel[priority] != channel) {
        const uint32_t frequency = SETTINGS_FetchChannelFrequency(channel);
        if (!frequency || frequency == UINT32_MAX)
            return NULL;
        RADIO_LoadChannel(vfo, channel, 0, VFO_CONFIGURE_RELOAD);
        gFullWatchPrioritySourceChannel[priority] = channel;
        gFullWatchMrChannel[priority] = channel;
    }
    return vfo;
}

static uint8_t FullWatchReplacementVfo(void)
{
    return gEeprom.TX_VFO ^ (gEeprom.CROSS_BAND_RX_TX != CROSS_BAND_OFF);
}

static void FullWatchInitialize(void)
{
    if (gFullWatchForegroundVfo != NULL)
        return;
    gFullWatchForegroundVfo = &gEeprom.VfoInfo[FullWatchReplacementVfo()];
    gFullWatchBackgroundCount = 0;
    for (uint8_t priority = 0; priority < 2; priority++)
    {
        const uint16_t channel = gEeprom.SCANLIST_PRIORITY_CH[priority];
        if (!IS_MR_CHANNEL(channel))
            continue;
        const ChannelAttributes_t *attributes = MR_GetChannelAttributes(channel);
        if (attributes == NULL || attributes->band > BAND7_470MHz ||
            channel == gEeprom.VfoInfo[0].CHANNEL_SAVE ||
            channel == gEeprom.VfoInfo[1].CHANNEL_SAVE ||
            (priority == 1 && channel == gEeprom.SCANLIST_PRIORITY_CH[0]))
            continue;
        VFO_Info_t *vfo = FullWatchLoadPriority(priority, channel);
        if (vfo != NULL)
            gFullWatchBackgroundVfo[gFullWatchBackgroundCount++] = vfo;
    }
}

static void FullWatchAlternate(void)
{
    FullWatchInitialize();
    const uint8_t count = 2u + gFullWatchBackgroundCount;
    const uint8_t vfoBIndex = gFullWatchBackgroundCount > 1 ? 2u : 1u;
    if (gFullWatchSequenceIndex >= count)
    {
        const bool onVfoB = gEeprom.RX_VFO == 1u;
        gFullWatchSequenceIndex = onVfoB ? vfoBIndex : 0;
    }
    if (++gFullWatchSequenceIndex >= count)
        gFullWatchSequenceIndex = 0;
    if (gFullWatchSequenceIndex == 0 || gFullWatchSequenceIndex == vfoBIndex)
    {
        gEeprom.RX_VFO = gFullWatchSequenceIndex == 0 ? 0 : 1;
        VFO_Info_t *display = APP_GetFullWatchDisplayVfo(gEeprom.RX_VFO);
        gRxVfo = display != NULL ? display : &gEeprom.VfoInfo[gEeprom.RX_VFO];
        gCurrentVfo = gRxVfo;
        gFullWatchCurrentBackground = 0xFFu;
        return;
    }
    /* Sequence slots are A, priority-0, B, priority-1 in the quad case;
     * in triple they are A, B, priority-0.  Derive the sidecar index from
     * the configured priority count instead of treating slot 3 as a magic
     * value.  This keeps the fourth channel valid after priority swaps and
     * when only one priority entry is configured. */
    const uint8_t background = (gFullWatchBackgroundCount > 1u &&
                                gFullWatchSequenceIndex == 3u) ? 1u : 0u;
    gEeprom.RX_VFO = FullWatchReplacementVfo();
    gRxVfo = gFullWatchBackgroundVfo[background];
    gCurrentVfo = gRxVfo;
    gFullWatchCurrentBackground = background;
}

VFO_Info_t *APP_GetFullWatchDisplayVfo(uint8_t vfo)
{
    if (gEeprom.DUAL_WATCH != DUAL_WATCH_FULL)
        return NULL;
    if (vfo == (gEeprom.TX_VFO & 1u) && gFullWatchManualTxVfo != NULL)
        return gFullWatchManualTxVfo;
    const uint8_t replacementVfo = FullWatchReplacementVfo();
    if (vfo != replacementVfo)
        return NULL;
    return gFullWatchForegroundVfo;
}

VFO_Info_t *const *APP_GetFullWatchBackgroundVfos(uint8_t *count)
{
    FullWatchInitialize();
    *count = gFullWatchBackgroundCount;
    return gFullWatchBackgroundVfo;
}

static void FullWatchPromoteCurrentBackground(bool dataPacket)
{
    if (gEeprom.DUAL_WATCH != DUAL_WATCH_FULL ||
        gFullWatchForegroundVfo == NULL ||
        (!dataPacket && gRxReceptionMode == RX_MODE_NONE) ||
        gScanStateDir != SCAN_OFF ||
        gCssBackgroundScan || gFullWatchCurrentBackground >= gFullWatchBackgroundCount)
        return;

    const uint8_t background = gFullWatchCurrentBackground;
    if (gRxVfo != gFullWatchBackgroundVfo[background])
        return; // a manual selection (e.g. MONITOR) ended this background hop
    VFO_Info_t *displaced = gFullWatchForegroundVfo;
    gFullWatchForegroundVfo = gFullWatchBackgroundVfo[background];
    gFullWatchBackgroundVfo[background] = displaced;
    gFullWatchCurrentBackground = 0xFFu;
    gEeprom.RX_VFO = FullWatchReplacementVfo();
    gRxVfo = gFullWatchForegroundVfo;
    /* Respond follows the promoted RX channel; Main-TX keeps the user's
     * explicit A/B/C/D selection while the received channel is displayed. */
    if (gEeprom.CROSS_BAND_RX_TX == CROSS_BAND_OFF) {
        // A pending prefix and its backup belong to the displaced VFO.
        if (gScreenToDisplay == DISPLAY_MAIN) {
            gInputBoxIndex = 0;
            gHasVfoBackup = false;
        }
        gTxVfo = gFullWatchForegroundVfo;
    }
    gUpdateDisplay = true;
    gUpdateStatus = true;
}

void APP_FullWatchPromoteCurrentBackground(void)
{
    FullWatchPromoteCurrentBackground(true);
}

bool APP_FullWatchSelectNextTx(void)
{
    if (gEeprom.DUAL_WATCH != DUAL_WATCH_FULL)
        return false;

    // Rebuild first so the background list is in C/D order, even after
    // an automatic promotion. Skip unavailable entries and wrap to A.
    const bool main_tx_mode = gEeprom.CROSS_BAND_RX_TX != CROSS_BAND_OFF;
    const bool selectB = gTxVfo == &gEeprom.VfoInfo[0];
    APP_FullWatchReset();
    if (!selectB && gTxVfo != &gFullWatchPriorityVfo[1]) {
        FullWatchInitialize();
        for (uint8_t i = 0; i < gFullWatchBackgroundCount; ++i) {
            VFO_Info_t *selected = gFullWatchBackgroundVfo[i];
            if (selected == gTxVfo)
                continue;
            if (main_tx_mode) {
                gFullWatchManualTxVfo = selected;
                gFullWatchBackgroundVfo[i] = &gEeprom.VfoInfo[gEeprom.TX_VFO];
            } else {
                gFullWatchBackgroundVfo[i] = gFullWatchForegroundVfo;
                gFullWatchForegroundVfo = selected;
            }
            RADIO_SelectVfos();
            goto selected;
        }
        APP_FullWatchReset();
    }
    gEeprom.TX_VFO = selectB;
    if (main_tx_mode)
        gEeprom.CROSS_BAND_RX_TX = selectB + 1u;
    FullWatchInitialize();
    gTxVfo = &gEeprom.VfoInfo[gEeprom.TX_VFO];
    gEeprom.RX_VFO = FullWatchReplacementVfo();
    gCurrentVfo = gRxVfo = gFullWatchForegroundVfo;
selected:
    gRxVfoIsActive = false;
    gFullWatchCurrentBackground = 0xFFu;
    gDualWatchActive = false;
    gScheduleDualWatch = false;
    gDualWatchCountdown_10ms = dual_watch_count_toggle_10ms;
    RADIO_SetupRegisters(true);
    gUpdateStatus = true;
    gUpdateDisplay = true;
    return true;
}

bool APP_FullWatchManualTxSelected(void)
{
    return gEeprom.DUAL_WATCH == DUAL_WATCH_FULL &&
           (gTxVfo == &gFullWatchPriorityVfo[0] || gTxVfo == &gFullWatchPriorityVfo[1]);
}

bool APP_FullWatchSwitchSelectedVfoMode(void)
{
    if (!APP_FullWatchManualTxSelected())
        return false;
    gInputBoxIndex = 0;
    gHasVfoBackup = false;
    if (IS_MR_CHANNEL(gTxVfo->CHANNEL_SAVE)) {
        gTxVfo->CHANNEL_SAVE = FREQ_CHANNEL_FIRST + FREQUENCY_GetBand(gTxVfo->pRX->Frequency);
    } else {
        // A changed VFO frequency must not be shown under the old MR name.
        const uint16_t channel = *APP_SelectedMrChannel();
        if (!RADIO_CheckValidChannel(channel, false, 0))
            return true;
        if (SETTINGS_FetchChannelFrequency(channel) != gTxVfo->freq_config_RX.Frequency)
            RADIO_LoadChannel(gTxVfo, channel, 0, VFO_CONFIGURE_RELOAD);
        else
            gTxVfo->CHANNEL_SAVE = channel;
    }
    gCurrentVfo = gTxVfo;
    gRxVfoIsActive = false;
    gUpdateStatus = true;
    gUpdateDisplay = true;
    return true;
}
#endif

// C/D have their own last memory, independent of the configured PriCh
// and of the physical A/B slot on which they are displayed.
uint16_t *APP_SelectedMrChannel(void)
{
#ifdef ENABLE_FEAT_F4HWN_FULL_WATCH
    if (APP_FullWatchManualTxSelected())
        return &gFullWatchMrChannel[gTxVfo == &gFullWatchPriorityVfo[1]];
#endif
    return &gEeprom.MrChannel[gEeprom.TX_VFO];
}

static void DualwatchAlternate(void)
{
    #ifdef ENABLE_NOAA
#ifdef ENABLE_FEAT_F4HWN_FULL_WATCH
        if (gIsNoaaMode && gEeprom.DUAL_WATCH != DUAL_WATCH_FULL)
#else
        if (gIsNoaaMode)
#endif
        {
            if (!IS_NOAA_CHANNEL(gEeprom.ScreenChannel[0]) || !IS_NOAA_CHANNEL(gEeprom.ScreenChannel[1]))
                gEeprom.RX_VFO = (gEeprom.RX_VFO + 1) & 1;
            else
                gEeprom.RX_VFO = 0;

            gRxVfo = &gEeprom.VfoInfo[gEeprom.RX_VFO];

            if (IS_NOAA_CHANNEL(gEeprom.VfoInfo[0].CHANNEL_SAVE))
                NOAA_IncreaseChannel();
        }
        else
    #endif
    {
#ifdef ENABLE_FEAT_F4HWN_FULL_WATCH
        if (gEeprom.DUAL_WATCH == DUAL_WATCH_FULL)
            FullWatchAlternate();
        else
#endif
        {
            gEeprom.RX_VFO = !gEeprom.RX_VFO;
            gRxVfo = &gEeprom.VfoInfo[gEeprom.RX_VFO];
        }

        if (!gDualWatchActive)
        {   // let the user see DW is active
            gDualWatchActive = true;
            gUpdateStatus    = true;
        }
    }

    RADIO_SetupRegisters(false);

    #ifdef ENABLE_NOAA
#ifdef ENABLE_FEAT_F4HWN_FULL_WATCH
        gDualWatchCountdown_10ms = (gIsNoaaMode && gEeprom.DUAL_WATCH != DUAL_WATCH_FULL)
            ? dual_watch_count_noaa_10ms : dual_watch_count_toggle_10ms;
#else
        gDualWatchCountdown_10ms = gIsNoaaMode ? dual_watch_count_noaa_10ms : dual_watch_count_toggle_10ms;
#endif
    #else
        gDualWatchCountdown_10ms = dual_watch_count_toggle_10ms;
    #endif
}

/* Number of additional 100 ms receive windows required to finish one
 * complete watch cycle after the channel that is currently being heard.
 * Ordinary dual watch has one channel left; Full Watch has the other VFO and
 * every configured priority sidecar left. */
static uint8_t DualwatchWindowsAfterCurrent(void)
{
#ifdef ENABLE_FEAT_F4HWN_FULL_WATCH
    if (gEeprom.DUAL_WATCH == DUAL_WATCH_FULL)
    {
        FullWatchInitialize();
        return (uint8_t)(1u + gFullWatchBackgroundCount);
    }
#endif
    return 1u;
}

void CheckRadioInterrupts(void)
{
    if (SCANNER_IsScanning())
        return;

    while (BK4819_ReadRegister(BK4819_REG_0C) & 1u) { // BK chip interrupt request
        // clear interrupts
        BK4819_WriteRegister(BK4819_REG_02, 0);
        // fetch interrupt status bits

        union {
            struct {
                uint16_t __UNUSED : 1;
                uint16_t fskRxSync : 1;
                uint16_t sqlLost : 1;
                uint16_t sqlFound : 1;
                uint16_t voxLost : 1;
                uint16_t voxFound : 1;
                uint16_t ctcssLost : 1;
                uint16_t ctcssFound : 1;
                uint16_t cdcssLost : 1;
                uint16_t cdcssFound : 1;
                uint16_t cssTailFound : 1;
                uint16_t dtmf5ToneFound : 1;
                uint16_t fskFifoAlmostFull : 1;
                uint16_t fskRxFinied : 1;
                uint16_t fskFifoAlmostEmpty : 1;
                uint16_t fskTxFinied : 1;
            };
            uint16_t __raw;
        } interrupts;

        interrupts.__raw = BK4819_ReadRegister(BK4819_REG_02);

#ifdef ENABLE_MESSENGER
        MSG_RF_OnRadioInterrupt(interrupts.__raw);
#endif

        // 0 = no phase shift
        // 1 = 120deg phase shift
        // 2 = 180deg phase shift
        // 3 = 240deg phase shift
//      const uint8_t ctcss_shift = BK4819_GetCTCShift();
//      if (ctcss_shift > 0)
//          g_CTCSS_Lost = true;

        if (interrupts.dtmf5ToneFound) {    
            const char c = DTMF_GetCharacter(BK4819_GetDTMF_5TONE_Code()); // save the RX'ed DTMF character
            if (c != 0xff) {
                if (gCurrentFunction != FUNCTION_TRANSMIT) {
#ifdef ENABLE_GOGUFW_DTMF_LIVE
                    if (gSetting_live_DTMF_decoder) {
                        size_t len = strlen(gDTMF_RX_live);
                        if (len >= sizeof(gDTMF_RX_live) - 1) { // make room
                            memmove(&gDTMF_RX_live[0], &gDTMF_RX_live[1], sizeof(gDTMF_RX_live) - 1);
                            len--;
                        }
                        gDTMF_RX_live[len++]  = c;
                        gDTMF_RX_live[len]    = 0;
                        gDTMF_RX_live_timeout = DTMF_RX_live_timeout_500ms;  // time till we delete it
                        gUpdateDisplay        = true;
                    }
#endif

#ifdef ENABLE_DTMF_CALLING
                    if (gRxVfo->DTMF_DECODING_ENABLE || gSetting_KILLED) {
                        if (gDTMF_RX_index >= sizeof(gDTMF_RX) - 1) { // make room
                            memmove(&gDTMF_RX[0], &gDTMF_RX[1], sizeof(gDTMF_RX) - 1);
                            gDTMF_RX_index--;
                        }
                        gDTMF_RX[gDTMF_RX_index++] = c;
                        gDTMF_RX[gDTMF_RX_index]   = 0;
                        gDTMF_RX_timeout           = DTMF_RX_timeout_500ms;  // time till we delete it
                        gDTMF_RX_pending           = true;
                        
                        SYSTEM_DelayMs(3);//fix DTMF not reply@Yurisu
                        DTMF_HandleRequest();
                    }
#endif
                }
            }
        }

        if (interrupts.cssTailFound)
            g_CxCSS_TAIL_Found = true;

        if (interrupts.cdcssLost) {
            g_CDCSS_Lost = true;
            gCDCSSCodeType = BK4819_GetCDCSSCodeType();
        }

        if (interrupts.cdcssFound)
            g_CDCSS_Lost = false;

        if (interrupts.ctcssLost)
            g_CTCSS_Lost = true;

        if (interrupts.ctcssFound)
            g_CTCSS_Lost = false;

#ifdef ENABLE_VOX
        if (interrupts.voxLost) {
            g_VOX_Lost         = true;
            gVoxPauseCountdown = 10;

            if (gEeprom.VOX_SWITCH) {
                if (gCurrentFunction == FUNCTION_POWER_SAVE && !gRxIdleMode) {
                    gPowerSave_10ms            = power_save2_10ms;
                    gPowerSaveCountdownExpired = 0;
                }

                if (gEeprom.DUAL_WATCH != DUAL_WATCH_OFF && (gScheduleDualWatch || gDualWatchCountdown_10ms < dual_watch_count_after_vox_10ms)) {
                    gDualWatchCountdown_10ms = dual_watch_count_after_vox_10ms;
                    gScheduleDualWatch = false;

                    // let the user see DW is not active
                    gDualWatchActive = false;
                    gUpdateStatus    = true;
                }
            }
        }

        if (interrupts.voxFound) {
            g_VOX_Lost         = false;
            gVoxPauseCountdown = 0;
        }
#endif

        if (interrupts.sqlLost) {
            g_SquelchLost = true;
#ifdef ENABLE_FEAT_F4HWN_SLEEP
            if (gWakeUp) {
                ST7565_FixInterfGlitch();
#ifdef ENABLE_FEAT_F4HWN_LOGO_SAV
                ScreenSaverExit();
#endif
                BACKLIGHT_TurnOn();
                gWakeUp = false;
                gSleepModeCountdown_500ms = gSetting_set_off * 120;
                gUpdateDisplay = true;
                gUpdateStatus = true;
            }
#endif
            BK4819_ToggleGpioOut(BK4819_GPIO6_PIN2_GREEN, true);
            #ifdef ENABLE_FEAT_F4HWN_RX_TX_TIMER
                gRxTimerCountdown_500ms = 7200;
            #endif
        }

        if (interrupts.sqlFound) {
            g_SquelchLost = false;
            BK4819_ToggleGpioOut(BK4819_GPIO6_PIN2_GREEN, false);
        }

#ifdef ENABLE_AIRCOPY
        if (interrupts.fskFifoAlmostFull &&
            gScreenToDisplay == DISPLAY_AIRCOPY &&
            gAircopyState == AIRCOPY_TRANSFER &&
            gAirCopyIsSendMode == 0)
        {
            for (unsigned int i = 0; i < 4; i++) {
                g_FSK_Buffer[gFSKWriteIndex++] = BK4819_ReadRegister(BK4819_REG_5F);
            }

            AIRCOPY_StorePacket();
        }
#endif

#ifdef ENABLE_FEAT_F4HWN_BEAM
        if ((interrupts.fskFifoAlmostFull || interrupts.fskRxFinied) &&
            gBeamActive &&
            gBeamMode == BEAM_MODE_RX &&
            (gBeamStatus == BEAM_STATUS_RX_WAIT || gBeamStatus == BEAM_STATUS_ERROR))
        {
            const unsigned int wordsToRead = interrupts.fskRxFinied ? (36 - gFSKWriteIndex) : 4;
            for (unsigned int i = 0; i < wordsToRead; i++) {
                const uint16_t word = BK4819_ReadRegister(BK4819_REG_5F);
                if (gFSKWriteIndex < 36)
                    g_FSK_Buffer[gFSKWriteIndex++] = word;
            }

            gBeamRxWordCount = gFSKWriteIndex;
            gUpdateDisplay = true;
            BEAM_StorePacket();
        }
#endif
    }
}

/* Modal screens do not return through APP_TimeSlice10ms(), so radio IRQs and
 * the status line would otherwise remain frozen until the modal screen exits.
 * Keep this deliberately smaller than the normal time slice: it must not run
 * the resident key handler or redraw the screen owned by the overlay app. */
static void APP_ModalRadioServiceInternal(bool updateFunction)
{
    static uint8_t status_divider;

    if (gCurrentFunction != FUNCTION_POWER_SAVE || !gRxIdleMode)
        CheckRadioInterrupts();
#ifdef ENABLE_GOGUFW_CRYPTO
    SCR_HOP_Tick();
#endif

    /* The Apps menu is only a modal UI: keep the complete foreground RX state
     * machine alive so an ended reception closes its timer/status indication.
     * RF overlay apps use the lighter service below because HandleReceive()
     * may retune the BK chip and would interrupt their own scan/modem setup. */
    if (updateFunction && gCurrentFunction != FUNCTION_TRANSMIT) {
#ifdef ENABLE_MESSENGER
        /* The normal 10 ms loop owns Messenger's missed-SQL_FOUND recovery.
         * Modal screens bypass that loop, so service the same hardware-backed
         * close check here before advancing the stock RX state machine. */
        MSG_RF_ServiceSquelchClose();
#endif
        HandleFunction();
    }

    if (gUpdateStatus || ++status_divider >= 25u)
    {
        status_divider = 0u;
        UI_DisplayStatus();
        ST7565_BlitStatusLine();
    }
}

void APP_ModalRadioService(void)
{
    APP_ModalRadioServiceInternal(true);
}

void APP_OverlayRadioService(void)
{
    APP_ModalRadioServiceInternal(false);
}

void APP_EndTransmission(void)
{
#ifdef ENABLE_GOGUFW_CRYPTO
    SCR_HOP_Stop();
#endif
    // back to RX mode
    RADIO_SendEndOfTransmission();

    gFlagEndTransmission = true;

    if (gMonitor) {
         //turn the monitor back on
        gFlagReconfigureVfos = true;
    }
}

void APP_HandleEndTransmission(void) {
    if (gFlagEndTransmission) {
        FUNCTION_Select(FUNCTION_FOREGROUND);
    }
    else {
        APP_EndTransmission();

        if (gEeprom.REPEATER_TAIL_TONE_ELIMINATION == 0)
            FUNCTION_Select(FUNCTION_FOREGROUND);
        else
            gRTTECountdown_10ms = gEeprom.REPEATER_TAIL_TONE_ELIMINATION * 10;
    }

    gFlagEndTransmission = false;
}

#ifdef ENABLE_VOX
static void HandleVox(void)
{
#ifdef ENABLE_DTMF_CALLING
    if (gSetting_KILLED)
        return;
#endif

    /* Menu open: VOX must not key TX, or every key becomes a DTMF tone and the
     * menu stops responding. Same hold-off as a beep: drops the pending
     * detection and lasts 800 ms after the menu closes. PTT is not affected. */
    if (gScreenToDisplay == DISPLAY_MENU)
        gVoxResumeCountdown = 80;

    if (gVoxResumeCountdown == 0) {
        if (gVoxPauseCountdown)
            return;
    }
    else {
        g_VOX_Lost         = false;
        gVoxPauseCountdown = 0;
    }

#ifdef ENABLE_FMRADIO_EMBEDDED
    if (gFmRadioMode)
        return;
#endif

    if (gCurrentFunction == FUNCTION_RECEIVE || gCurrentFunction == FUNCTION_MONITOR)
        return;

    if (gScanStateDir != SCAN_OFF)
        return;

    if (gVOX_NoiseDetected) {
        if (g_VOX_Lost)
            gVoxStopCountdown_10ms = vox_stop_count_down_10ms;
        else if (gVoxStopCountdown_10ms == 0)
            gVOX_NoiseDetected = false;

        if (gCurrentFunction == FUNCTION_TRANSMIT && !gPttIsPressed && !gVOX_NoiseDetected) {
            APP_HandleEndTransmission();

            gUpdateStatus        = true;
            gUpdateDisplay       = true;
        }
        return;
    }

    if (g_VOX_Lost) {
        gVOX_NoiseDetected = true;

        if (gCurrentFunction == FUNCTION_POWER_SAVE)
            FUNCTION_Select(FUNCTION_FOREGROUND);

        if (gCurrentFunction != FUNCTION_TRANSMIT && !SerialConfigInProgress()) {
#ifdef ENABLE_DTMF_CALLING
            gDTMF_ReplyState = DTMF_REPLY_NONE;
#endif
            RADIO_PrepareTX();
            gUpdateDisplay = true;
        }
    }
}
#endif

void APP_Update(void)
{
#ifdef ENABLE_FEAT_F4HWN_K5VIEWER
    K5VIEWER_ParseInput();
#endif
#ifdef ENABLE_FEAT_F4HWN_SCREENSHOT
    // Parse incoming packets on every tick so serial keys are never missed,
    // regardless of whether the screen needs redrawing.
    SCREENSHOT_ParseInput();
#endif

#ifdef ENABLE_VOICE
    if (gFlagPlayQueuedVoice) {
            AUDIO_PlayQueuedVoice();
            gFlagPlayQueuedVoice = false;
    }
#endif

#ifdef ENABLE_USB
    if (UART_IsCommandAvailable(UART_PORT_VCP)) {
        // SCHEDULER_Disable();
        UART_HandleCommand(UART_PORT_VCP);
        // SCHEDULER_Enable();
    }
#endif

#ifdef ENABLE_FEAT_F4HWN
    if (gCurrentFunction == FUNCTION_TRANSMIT && (gTxTimeoutReachedAlert || SerialConfigInProgress()))
    {
        if(gSetting_set_tot >= 2)
        {
            if (gEeprom.BACKLIGHT_TIME == 0) {
                if (gBlinkCounter == 0 || gBlinkCounter == 250)
                {
                    GPIO_TogglePin(GPIO_PIN_FLASHLIGHT);
                }
            }
            else
            {
                if (gBlinkCounter == 0)
                {
                    //BACKLIGHT_TurnOn();
                    BACKLIGHT_SetBrightness(gEeprom.BACKLIGHT_MAX);
                }
                else if(gBlinkCounter == 15000)
                {
                    //BACKLIGHT_TurnOff();
                    BACKLIGHT_SetBrightness(gEeprom.BACKLIGHT_MIN);
                }
            }
        }

        gBlinkCounter++;

        if(
            (gSetting_set_tot == 3 && gEeprom.BACKLIGHT_TIME != 0 && gBlinkCounter > 74000) || 
            (gSetting_set_tot == 3 && gEeprom.BACKLIGHT_TIME == 0 && gBlinkCounter > 79000) || 
            (gSetting_set_tot != 3 && gBlinkCounter > 76000)
            ) // try to calibrate 10 times
        {
            gBlinkCounter = 0;

            if(gSetting_set_tot == 1 || gSetting_set_tot == 3)
            {
                BK4819_DisableScramble();
                BK4819_PlaySingleTone(gTxTimeoutToneAlert, 30, 1, true);
                RADIO_ApplyScramble(gCurrentVfo, true);
                gTxTimeoutToneAlert += 100;
            }
        }
    }
#endif

    if (gCurrentFunction == FUNCTION_TRANSMIT && (gTxTimeoutReached || SerialConfigInProgress()))
    {   // transmitter timed out or must de-key
        gTxTimeoutReached = false;

#ifdef ENABLE_FEAT_F4HWN
        if(gBacklightCountdown_500ms > 0 || gEeprom.BACKLIGHT_TIME == 61)
        {
            //BACKLIGHT_TurnOn();
            BACKLIGHT_SetBrightness(gEeprom.BACKLIGHT_MAX);
        }

        gTxTimeoutReachedAlert = false;
        gTxTimeoutToneAlert = 800;

        if (gSetting_set_ptt_session) // Improve OnePush if TOT
        {
            if(gPttOnePushCounter == 1)
            {
                gPttOnePushCounter = 3;
            }
            else if(gPttOnePushCounter == 2)
            {
                ProcessKey(KEY_PTT, false, false);
                gPttIsPressed = false;
                gPttOnePushCounter = 0;
                gPttWasReleased = true;
                //if (gKeyReading1 != KEY_INVALID)
                //  gPttWasReleased = true;
            }
            #if defined(ENABLE_FEAT_F4HWN_CTR) || defined(ENABLE_FEAT_F4HWN_INV)
            ST7565_ContrastAndInv();
            #endif
        }
#endif

        APP_EndTransmission();

        AUDIO_PlayBeep(BEEP_880HZ_60MS_TRIPLE_BEEP);

        RADIO_SetVfoState(VFO_STATE_TIMEOUT);

        GUI_DisplayScreen();
    }

    if (gReducedService)
        return;

    if (gCurrentFunction != FUNCTION_TRANSMIT)
        HandleFunction();

#ifdef ENABLE_FMRADIO_EMBEDDED
//  if (gFmRadioCountdown_500ms > 0)
    if (gFmRadioMode && gFmRadioCountdown_500ms > 0)    // 1of11
        return;
#endif

    /* The scan waits for a key that is going down or up to settle (3 readings):
     * a step of a fast scan takes twice the 10 ms between two of them, and a
     * quick second press would be over before the first one had counted. */
#ifdef ENABLE_VOICE
    if (!SCANNER_IsScanning() && gScanStateDir != SCAN_OFF && gScheduleScanListen && !gPttIsPressed && gVoiceWriteIndex == 0
        && gKeyReading0 == gKeyReading1 && !UI_MAIN_ShouldHoldScanResume())
#else
    if (!SCANNER_IsScanning() && gScanStateDir != SCAN_OFF && gScheduleScanListen && !gPttIsPressed
        && gKeyReading0 == gKeyReading1 && !UI_MAIN_ShouldHoldScanResume())
#endif
    {   // scanning
        CHFRSCANNER_ContinueScanning();
    }

#ifdef ENABLE_NOAA
#ifdef ENABLE_VOICE
        if (gEeprom.DUAL_WATCH == DUAL_WATCH_OFF && gIsNoaaMode && gScheduleNOAA && gVoiceWriteIndex == 0)
#else
        if (gEeprom.DUAL_WATCH == DUAL_WATCH_OFF && gIsNoaaMode && gScheduleNOAA)
#endif
        {
            NOAA_IncreaseChannel();
            RADIO_SetupRegisters(false);

            gNOAA_Countdown_10ms = 7;      // 70ms
            gScheduleNOAA        = false;
        }
#endif

    // toggle between the VFO's if dual watch is enabled
    if (!SCANNER_IsScanning()
#ifdef ENABLE_MESSENGER
        && !MSG_RF_TransactionActive()
#endif
#ifdef ENABLE_GOGUFW_CRYPTO
        && !gScrHop.active  // a weak signal: its voice may open the squelch after the bursts, or after a fade
#endif
        && gEeprom.DUAL_WATCH != DUAL_WATCH_OFF
        && gScheduleDualWatch
        && gScanStateDir == SCAN_OFF
        && !gPttIsPressed
        && gCurrentFunction != FUNCTION_POWER_SAVE
#ifdef ENABLE_FEAT_F4HWN_BEAM
        && !gBeamActive
#endif
#ifdef ENABLE_VOICE
        && gVoiceWriteIndex == 0
#endif
#ifdef ENABLE_FMRADIO_EMBEDDED
        && !gFmRadioMode
#endif
#ifdef ENABLE_DTMF_CALLING
        && gDTMF_CallState == DTMF_CALL_STATE_NONE
#endif
    ) {
        DualwatchAlternate();    // toggle between the two VFO's

        if (gRxVfoIsActive && gScreenToDisplay == DISPLAY_MAIN) {
            GUI_SelectNextDisplay(DISPLAY_MAIN);
        }

        gRxVfoIsActive     = false;
        gScanPauseMode     = false;
        gRxReceptionMode   = RX_MODE_NONE;
        gScheduleDualWatch = false;
    }

#ifdef ENABLE_FMRADIO_EMBEDDED
    if (gScheduleFM && gFM_ScanState != FM_SCAN_OFF && !FUNCTION_IsRx()) {
        // switch to FM radio mode
        FM_Play();
        gScheduleFM = false;
    }
#endif

#ifdef ENABLE_GOGUFW_CRYPTO
    /* HOP active (SCR_HOP_Watching()) and the radio idle: neither TX nor RX. */
    const bool hopIdle = SCR_HOP_UpdateWatching() && !FUNCTION_IsTxOrRx();
#ifndef ENABLE_VOX
    (void)hopIdle;
#endif
#endif

#ifdef ENABLE_VOX
    if (gEeprom.VOX_SWITCH) {
#ifdef ENABLE_GOGUFW_CRYPTO
        if (hopIdle) {
            /* VOX keeps the Messenger sidecar, which reads the HOP seed burst,
             * down: turn it OFF and save it, as the VOX action does. It stays
             * OFF after HOP is off; ACTION_Vox() and the menu refuse to change
             * it meanwhile. Done here, not through the flags of ProcessKey(),
             * which wait for a key. RADIO_SetupRegisters() takes VOX out of the
             * chip and its IRQs; no RADIO_SelectVfos(), which would drop a Full
             * Watch target. No erase: 1->0 bit. */
            gEeprom.VOX_SWITCH = false;
            SETTINGS_SaveSettings();
            RADIO_SetupRegisters(true);
        } else
#endif
        HandleVox();
    }
#endif

    if (gSchedulePowerSave) {
        if (gPttIsPressed
            || gKeyBeingHeld
            || gEeprom.BATTERY_SAVE == 0
            || gScanStateDir != SCAN_OFF
            || gCssBackgroundScan
            || gScreenToDisplay != DISPLAY_MAIN
#ifdef ENABLE_FMRADIO_EMBEDDED
            || gFmRadioMode
#endif
#ifdef ENABLE_DTMF_CALLING
            || gDTMF_CallState != DTMF_CALL_STATE_NONE
#endif
#ifdef ENABLE_NOAA
            || (gIsNoaaMode && (IS_NOAA_CHANNEL(gEeprom.ScreenChannel[0]) || IS_NOAA_CHANNEL(gEeprom.ScreenChannel[1])))
#endif
#ifdef ENABLE_MESSENGER
            || MSG_RF_TransactionActive()
#endif
#ifdef ENABLE_GOGUFW_CRYPTO
            || SCR_HOP_Watching()
#endif
        ) {
            gBatterySaveCountdown_10ms = battery_save_count_10ms;
        } else {
            FUNCTION_Select(FUNCTION_POWER_SAVE);
        }

        gSchedulePowerSave = false;
    }

    if (gPowerSaveCountdownExpired && gCurrentFunction == FUNCTION_POWER_SAVE
#ifdef ENABLE_VOICE
        && gVoiceWriteIndex == 0
#endif
    ) {
        static uint8_t watchWindowsRemaining;
        /* Keep the already-awake RX window open only while Messenger is
         * actively receiving or completing an ACK/PONG transaction.  The
         * normal battery-save cadence resumes as soon as that work ends. */
#ifdef ENABLE_MESSENGER
        if (MSG_RF_TransactionActive())
        {
            gPowerSave_10ms = power_save1_10ms;
            gRxIdleMode = false;
            watchWindowsRemaining = gEeprom.DUAL_WATCH != DUAL_WATCH_OFF
                ? DualwatchWindowsAfterCurrent() : 0u;
        }
        else
#endif
        // wake up, enable RX then go back to sleep
        if (gRxIdleMode)
        {
            BK4819_Conditional_RX_TurnOn_and_GPIO6_Enable();

#ifdef ENABLE_VOX
            if (gEeprom.VOX_SWITCH)
                BK4819_EnableVox(gEeprom.VOX1_THRESHOLD, gEeprom.VOX0_THRESHOLD);
#endif

            if (gEeprom.DUAL_WATCH != DUAL_WATCH_OFF &&
                gScanStateDir == SCAN_OFF &&
                !gCssBackgroundScan
#ifdef ENABLE_FEAT_F4HWN_BEAM
                && !gBeamActive
#endif
            )
            {   // dual watch mode, toggle between the two VFO's
                DualwatchAlternate();
                watchWindowsRemaining = DualwatchWindowsAfterCurrent();
            }

            FUNCTION_Init();

            gPowerSave_10ms = power_save1_10ms; // come back here in a bit
            gRxIdleMode     = false;            // RX is awake
        }
        else if (
#ifdef ENABLE_FEAT_F4HWN_BEAM
            !gBeamActive &&
#endif
        (gEeprom.DUAL_WATCH == DUAL_WATCH_OFF || gScanStateDir != SCAN_OFF ||
         gCssBackgroundScan || watchWindowsRemaining == 0u))
        {   // dual watch mode off or scanning or rssi update request
            // go back to sleep

#ifdef ENABLE_FEAT_F4HWN_SLEEP
            gPowerSave_10ms = gEeprom.BATTERY_SAVE * 10; // GOGUFW: screen-off must not deepen RF sleep; keep RX wake cadence for Messenger/Range Check
#else
            gPowerSave_10ms = gEeprom.BATTERY_SAVE * 10;
#endif
            gRxIdleMode     = true;
            watchWindowsRemaining = 0u;

            BK4819_DisableVox();
            BK4819_Sleep();
            BK4819_ToggleGpioOut(BK4819_GPIO0_PIN28_RX_ENABLE, false);

            // Authentic device checked removed

        }
        else
#ifdef ENABLE_FEAT_F4HWN_BEAM
        if (!gBeamActive)
#endif
        {
            // toggle between the two VFO's
            DualwatchAlternate();
            gPowerSave_10ms   = power_save1_10ms;
            --watchWindowsRemaining;
        }

        gPowerSaveCountdownExpired = false;
    }
}

void StopTransmitting(void) {
    ProcessKey(KEY_PTT, false, false);
    gPttIsPressed = false;
    if (gKeyReading1 != KEY_INVALID)
        gPttWasReleased = true;

    #ifdef ENABLE_FEAT_F4HWN
        #if defined(ENABLE_FEAT_F4HWN_CTR) || defined(ENABLE_FEAT_F4HWN_INV)
        ST7565_ContrastAndInv();
        #endif
    #endif

}

// called every 10ms
void CheckKeys(void)
{
#ifdef ENABLE_DTMF_CALLING
    if(gSetting_KILLED){
        return;
    }
#endif

#ifdef ENABLE_AIRCOPY
    if (gScreenToDisplay == DISPLAY_AIRCOPY && gAircopyState != AIRCOPY_READY){
        return;
    }
#endif

// -------------------- PTT ------------------------
    const bool serialConfigInProgress = SerialConfigInProgress();

#ifdef ENABLE_FEAT_F4HWN
    const bool isPressed = GPIO_IsPttPressed() && !serialConfigInProgress;
#else
    const bool isPressed = !GPIO_CheckBit(&GPIOC->DATA, GPIOC_PIN_PTT) && !serialConfigInProgress;
#endif

#ifdef ENABLE_FEAT_F4HWN
    if (gSetting_set_ptt_session)
    {
        if (serialConfigInProgress)
        {   // a serial session ends the transmission once, and then PTT stays released
            gPttDebounceCounter = 0;

            if (gPttOnePushCounter > 0 || gPttIsPressed)
            {
                StopTransmitting();
                gPttOnePushCounter = 0;
            }
        }
        else if ((isPressed && (gPttOnePushCounter == 0 || gPttOnePushCounter == 2)) ||
                 (!isPressed && (gPttOnePushCounter == 1 || gPttOnePushCounter == 3)))
        {
            if (++gPttDebounceCounter >= 3)
            {
                gPttDebounceCounter = 0;
                
                if (gPttOnePushCounter == 0)
                {   // start transmitting
                    boot_counter_10ms   = 0;
                    gPttIsPressed       = true;
                    gPttOnePushCounter = 1;
                    ProcessKey(KEY_PTT, true, false);
                } 
                else if (gPttOnePushCounter == 3)
                {   // stop transmitting
                    StopTransmitting();
                    gPttOnePushCounter = 0;
                } 
                else
                    gPttOnePushCounter++;
            }
        } 
        else
            gPttDebounceCounter = 0;

        //gDebug = gPttOnePushCounter;
    } 
    else 
#endif
    {
        if (gPttIsPressed)
        {
            if (!isPressed)
            {   // PTT released or serial comms config in progress
                if (++gPttDebounceCounter >= 3 || serialConfigInProgress)   // 30ms
                {   // stop transmitting
                    gPttDebounceCounter = 0;
                    StopTransmitting();
                }
            } 
            else 
                gPttDebounceCounter = 0;
        }
        else if (isPressed)
        {   // PTT pressed
            if (++gPttDebounceCounter >= 3)     // 30ms
            {   // start transmitting
                boot_counter_10ms   = 0;
                gPttDebounceCounter = 0;
                gPttIsPressed       = true;
                ProcessKey(KEY_PTT, true, false);
            }
        }
        else
            gPttDebounceCounter = 0;
    }

// --------------------- OTHER KEYS ----------------------------

    // scan the hardware keys
    KEY_Code_t Key = KEYBOARD_Poll();

    if (Key != KEY_INVALID) // any key pressed
        boot_counter_10ms = 0;   // cancel boot screen/beeps if any key pressed

    if (gKeyReading0 != Key) // new key pressed
    {

        if (gKeyReading0 != KEY_INVALID && Key != KEY_INVALID)
            ProcessKey(gKeyReading1, false, gKeyBeingHeld);  // key pressed without releasing previous key

        gKeyReading0     = Key;
        gDebounceCounter = 0;
        return;
    }

    gDebounceCounter++;

    if (gDebounceCounter == key_debounce_10ms) // debounced new key pressed
    {
        if (Key == KEY_INVALID) //all non PTT keys released
        {
            if (gKeyReading1 != KEY_INVALID) // some button was pressed before
            {
                ProcessKey(gKeyReading1, false, gKeyBeingHeld); // process last button released event
                gKeyReading1 = KEY_INVALID;
            }
        }
        else // process new key pressed
        {
            gKeyReading1 = Key;
            ProcessKey(Key, true, false);
        }

        gKeyBeingHeld = false;
        return;
    }

    if (gDebounceCounter < key_repeat_delay_10ms || Key == KEY_INVALID) // the button is not held long enough for repeat yet, or not really pressed
        return;

    if (gDebounceCounter == key_repeat_delay_10ms) //initial key repeat with longer delay
    {
        if (Key != KEY_PTT)
        {
            gKeyBeingHeld = true;
            ProcessKey(Key, true, true); // key held event
        }
    }
    else //subsequent fast key repeats
    {
        if (Key == KEY_UP || Key == KEY_DOWN) // fast key repeats for up/down buttons
        {
            gKeyBeingHeld = true;
            if ((gDebounceCounter % key_repeat_10ms) == 0)
                ProcessKey(Key, true, true); // key held event
        }

        if (gDebounceCounter < 0xFFFF)
            return;

        gDebounceCounter = key_repeat_delay_10ms+1;
    }
}

void APP_TimeSlice10ms(void)
{
    gNextTimeslice = false;

    SETTINGS_SaveVfoIndicesFlush();
    /* Idle write-back commit (~300 ms erase): only while the radio is idle,
     * never inside an RX/TX, a Messenger ACK/PONG window or a HOP session. */
    if ((gCurrentFunction == FUNCTION_FOREGROUND || gCurrentFunction == FUNCTION_POWER_SAVE)
#ifdef ENABLE_MESSENGER
        && !MSG_RF_TransactionActive()
#endif
#ifdef ENABLE_GOGUFW_CRYPTO
        && !gScrHop.active
#endif
       )
        PY25Q16_Tick10ms();

    BACKLIGHT_Update();

    gFlashLightBlinkCounter++;

#ifdef ENABLE_AM_FIX
    if (gRxVfo->Modulation == MODULATION_AM) {
        AM_fix_10ms(gEeprom.RX_VFO);
    }
#endif

#ifdef ENABLE_UART
    if (UART_IsCommandAvailable(UART_PORT_UART)) {
        // SCHEDULER_Disable();
        UART_HandleCommand(UART_PORT_UART);
        // SCHEDULER_Enable();
    }
#endif

    if (gReducedService)
        return;

    UI_MAIN_TimeSlice10ms();   // scan-list name hold countdown (10 ms resolution)

    if (gCurrentFunction != FUNCTION_POWER_SAVE || !gRxIdleMode)
        CheckRadioInterrupts();
#ifdef ENABLE_FEAT_F4HWN_ACTION_PICKER
    if (gActionPickerKey != 0 && FUNCTION_IsRx()) {
        gActionPickerKey = 0;
        gUpdateDisplay = true;
    }
#endif
#ifdef ENABLE_GOGUFW_CRYPTO
        SCR_HOP_Tick();
#endif
#ifdef ENABLE_MESSENGER
        MSG_RF_Tick10ms();
        MSG_Tick();
        MENU_TextEditTick10ms();  // Compose, Callsign and ChName share the same 800 ms T9 timeout
#endif
#ifdef ENABLE_FMRADIO_EMBEDDED
        FM_Tick();
#endif

    if (gCurrentFunction == FUNCTION_TRANSMIT)
    {   // transmitting
#if defined(ENABLE_AUDIO_BAR) && !defined(ENABLE_FEAT_F4HWN_AUDIO_SCOPE)
        if (gSetting_mic_bar && (gFlashLightBlinkCounter % (150 / 10)) == 0) // once every 150ms
            UI_DisplayAudioBar();
#endif
    }

#ifdef ENABLE_FEAT_F4HWN_AUDIO_SCOPE
    if (gSetting_mic_bar && (gFlashLightBlinkCounter % (20 / 10)) == 0) // once every 20ms
        // Sample audio amplitude and refresh display during TX only (FM RX has no usable audio register)
        UI_DisplayAudioScope();
#endif

    bool gUpdateDisplayCurrent = gUpdateDisplay;
    bool gUpdateStatusCurrent  = gUpdateStatus;

    if (gUpdateDisplayCurrent) {
        gUpdateDisplay = false;
    }

#ifdef ENABLE_FEAT_F4HWN_LOGO_SAV
    bool screenSaverRendered = false;

    if (gScreenSaverDisplayed) {
        // While the screen saver is active, the normal UI/status redraw path
        // must stay completely muted.  GOGUFW status updates are more frequent
        // than upstream, and allowing even one status redraw lets the status bar
        // enter the framebuffer and then LOGO+ scrolls it together with the logo.
        gUpdateDisplayCurrent = false;
        gUpdateStatusCurrent  = false;
        gUpdateDisplay = false;
        gUpdateStatus  = false;

        if (gSetting_set_sav == SET_SAV_MATRIX) {
            if (++gScreenSaverTick >= 8u) {
                gScreenSaverTick = 0;
                ScreenSaverRenderMatrix(false);
                screenSaverRendered = true;
            }
        } else if (gSetting_set_sav == SET_SAV_LOGO_PLUS) {
            if (++gScreenSaverTick >= 16u) {
                gScreenSaverTick = 0;
                ScreenSaverRenderLogoPlus(false);
                screenSaverRendered = true;
            }
        }
    }
#endif

    if (gUpdateDisplayCurrent) {
        GUI_DisplayScreen();
    }

    if (gUpdateStatusCurrent) {
        UI_DisplayStatus();
    }

    #ifdef ENABLE_FEAT_F4HWN_SCREENSHOT
    if (gUpdateDisplayCurrent || gUpdateStatusCurrent
#ifdef ENABLE_FEAT_F4HWN_LOGO_SAV
        || screenSaverRendered
#endif
        ) {
        SCREENSHOT_Update(false);
    } else if (SCREENSHOT_HasPendingStateChange()) {
        SCREENSHOT_Update(false);
    }
    #endif

    #ifdef ENABLE_FEAT_F4HWN_K5VIEWER
    if (gUpdateDisplayCurrent || gUpdateStatusCurrent
#ifdef ENABLE_FEAT_F4HWN_LOGO_SAV
        || screenSaverRendered
#endif
        ) {
        K5VIEWER_Update(false);
    } else if (K5VIEWER_HasPendingStateChange()) {
        K5VIEWER_Update(false);
    }
    #endif

    // Skipping authentic device checks

#ifdef ENABLE_FMRADIO_EMBEDDED
    if (gFmRadioMode && gFmRadioCountdown_500ms > 0)   // 1of11
        return;
#endif

#if !defined(ENABLE_FEAT_F4HWN) || defined(ENABLE_FEAT_F4HWN_RESCUE_OPS)
    #ifdef ENABLE_FLASHLIGHT
        FlashlightTimeSlice();
    #endif
#endif

#ifdef ENABLE_VOX
    if (gVoxResumeCountdown > 0)
        gVoxResumeCountdown--;

    if (gVoxPauseCountdown > 0)
        gVoxPauseCountdown--;
#endif

    if (gCurrentFunction == FUNCTION_TRANSMIT) {
#ifdef ENABLE_ALARM
        if (gAlarmState == ALARM_STATE_TXALARM || gAlarmState == ALARM_STATE_SITE_ALARM) {
            uint16_t Tone;

            gAlarmRunningCounter++;
            gAlarmToneCounter++;

            Tone = 500 + (gAlarmToneCounter * 25);
            if (Tone > 1500) {
                Tone              = 500;
                gAlarmToneCounter = 0;
            }

            BK4819_SetScrambleFrequencyControlWord(Tone);

            if (gEeprom.ALARM_MODE == ALARM_MODE_TONE && gAlarmRunningCounter == 512) {
                gAlarmRunningCounter = 0;

                if (gAlarmState == ALARM_STATE_TXALARM) {
                    gAlarmState = ALARM_STATE_SITE_ALARM;

                    RADIO_SendCssTail();
                    BK4819_SetupPowerAmplifier(0, 0);
                    BK4819_ToggleGpioOut(BK4819_GPIO1_PIN29_PA_ENABLE, false);
                    BK4819_Enable_AfDac_DiscMode_TxDsp();
                    BK4819_ToggleGpioOut(BK4819_GPIO5_PIN1_RED, false);

                    GUI_DisplayScreen();
                }
                else {
                    gAlarmState = ALARM_STATE_TXALARM;

                    GUI_DisplayScreen();

                    BK4819_ToggleGpioOut(BK4819_GPIO5_PIN1_RED, true);
                    RADIO_SetTxParameters();
                    BK4819_TransmitTone(true, 500);
                    SYSTEM_DelayMs(2);
                    AUDIO_AudioPathOn();

                    gEnableSpeaker    = true;
                    gAlarmToneCounter = 0;
                }
            }
        }
#endif
        // repeater tail tone elimination
        if (gRTTECountdown_10ms > 0) {
            if (--gRTTECountdown_10ms == 0) {
                //if (gCurrentFunction != FUNCTION_FOREGROUND)
                    FUNCTION_Select(FUNCTION_FOREGROUND);

                gUpdateStatus  = true;
                gUpdateDisplay = true;
            }
        }
    }

#ifdef ENABLE_FMRADIO_EMBEDDED
    if (gFM_ManualTuneGuard_10ms > 0) {
        --gFM_ManualTuneGuard_10ms;
        /* Keep at least 200 ms for the delayed retune edge to arrive.  After
         * that, re-arm normal RX as soon as squelch is closed; if it stays
         * open, the countdown itself is the 1.5-second safety ceiling. */
        if (!g_SquelchLost && gFM_ManualTuneGuard_10ms < 130u)
            gFM_ManualTuneGuard_10ms = 0;
    }

    if (gFmRadioMode && gFM_RestoreCountdown_10ms > 0) {
        if (--gFM_RestoreCountdown_10ms == 0) { 
            FM_Start(); // switch back to FM radio mode
            GUI_SelectNextDisplay(DISPLAY_FM);
        }
    }
#endif


    SCANNER_TimeSlice10ms();

#if defined(ENABLE_SCAN_RANGES) && defined(ENABLE_FEAT_F4HWN_SCAN_SUBAUDIBLE) && ENABLE_FEAT_F4HWN_SCAN_SUBAUDIBLE
    CHFRSCANNER_UpdateCssDetection();
#endif

#ifdef ENABLE_AIRCOPY
    if (gScreenToDisplay == DISPLAY_AIRCOPY && gAircopyState == AIRCOPY_TRANSFER && gAirCopyIsSendMode == 1) {
        if (!AIRCOPY_SendMessage()) {
            GUI_DisplayScreen();
        }
    }
#endif

    CheckKeys();
}

void cancelUserInputModes(void)
{
    if (gDTMF_InputMode || gDTMF_InputBox_Index > 0)
    {
        DTMF_clear_input_box();
        gRequestDisplayScreen = DISPLAY_MAIN;
        gUpdateDisplay        = true;
    }

    if (gWasFKeyPressed || gKeyInputCountdown > 0 || gInputBoxIndex > 0)
    {
        HideFKeyIcon();

        gInputBoxIndex      = 0;
        gKeyInputCountdown  = 0;
        gUpdateDisplay      = true;
    }
}

// this is called once every 500ms
void APP_TimeSlice500ms(void)
{
    gNextTimeslice_500ms = false;
#ifdef ENABLE_GOGUFW_RF_LOG
    GOGU_RFLOG_Tick500ms();
#endif
#ifdef ENABLE_FEAT_F4HWN
    if (gSquelchDisplayCountdown_500ms > 0 &&
        --gSquelchDisplayCountdown_500ms == 0)
    {
        gUpdateDisplay = true;
    }
#endif
#ifdef ENABLE_FEAT_F4HWN_ACTION_PICKER
    if (gActionPickerKey != 0 && gActionPickerTimeout_500ms > 0 &&
        --gActionPickerTimeout_500ms == 0)
    {
        gActionPickerKey = 0;
        gUpdateDisplay = true;
    }
#endif
    bool exit_menu = false;

    // Skipped authentic device check

    if (gKeypadLocked > 0)
        if (--gKeypadLocked == 0)
            gUpdateDisplay = true;

#ifdef ENABLE_FMRADIO_EMBEDDED
    if (gFmRadioMode && gScreenToDisplay == DISPLAY_FM && FM_UpdateRssiLevel())
        UI_UpdateFMRssiBar();
#endif

#ifdef ENABLE_FEAT_F4HWN_RX_TX_TIMER
    if (gSetting_set_tmr && (gCurrentFunction == FUNCTION_TRANSMIT || FUNCTION_IsRx())) {
        const uint16_t timerCountdown = (gCurrentFunction == FUNCTION_TRANSMIT)
            ? gTxTimerCountdown_500ms
            : gRxTimerCountdown_500ms;

        if ((timerCountdown & 1u) != 0u)
            gUpdateStatus = true;
    }
#endif

    if (gKeyInputCountdown > 0)
    {
        if (--gKeyInputCountdown == 0)
        {

            if (IS_MR_CHANNEL(gTxVfo->CHANNEL_SAVE) && (gInputBoxIndex > 0 && gInputBoxIndex < 4)
#ifdef ENABLE_FMRADIO_EMBEDDED
                && (!gFmRadioMode)
#endif
                )
            {
                channelMoveSwitch();

                if (gBeepToPlay == BEEP_500HZ_60MS_DOUBLE_BEEP_OPTIONAL) {
                    AUDIO_PlayBeep(gBeepToPlay);
                }
            }

            cancelUserInputModes();
            gHasVfoBackup = false;
        }
    }

#ifdef ENABLE_GOGUFW_DTMF_LIVE
    if (gDTMF_RX_live_timeout > 0)
    {
        #ifdef ENABLE_RSSI_BAR
            if (center_line == CENTER_LINE_DTMF_DEC ||
                center_line == CENTER_LINE_NONE)  // wait till the center line is free for us to use before timing out
        #endif
        {
            if (--gDTMF_RX_live_timeout == 0)
            {
                if (gDTMF_RX_live[0] != 0)
                {
                    DTMF_clear_input_box_memory();
                    gUpdateDisplay   = true;
                }
            }
        }
    }
#endif

    if (gMenuCountdown > 0)
        if (--gMenuCountdown == 0)
            exit_menu = (gScreenToDisplay == DISPLAY_MENU); // exit menu mode

#ifdef ENABLE_DTMF_CALLING
    if (gDTMF_RX_timeout > 0)
        if (--gDTMF_RX_timeout == 0)
            DTMF_clear_RX();
#endif

    // Skipped authentic device check

#ifdef ENABLE_FMRADIO_EMBEDDED
    if (gFmRadioCountdown_500ms > 0)
    {
        gFmRadioCountdown_500ms--;
        if (gFmRadioMode)           // 1of11
            return;
    }
#endif

    const int m = UI_MENU_GetCurrentMenuId();

    if (gBacklightCountdown_500ms > 0 && !gAskToSave && !gCssBackgroundScan
        // don't turn off backlight if user is in backlight menu option
        && !(gScreenToDisplay == DISPLAY_MENU && (m == MENU_ABR || m == MENU_ABR_MAX || m == MENU_ABR_MIN))
        && --gBacklightCountdown_500ms == 0
        && gEeprom.BACKLIGHT_TIME < 61
    ) {
        BACKLIGHT_TurnOff();
#ifdef ENABLE_FEAT_F4HWN_LOGO_SAV
        ScreenSaverTryDisplay();
#endif
    }

#ifdef ENABLE_FEAT_F4HWN_SLEEP
    if (gSleepModeCountdown_500ms == gSetting_set_off * 120 && gWakeUp) {
        //ST7565_Init();
        ST7565_FixInterfGlitch();
#ifdef ENABLE_FEAT_F4HWN_LOGO_SAV
        ScreenSaverExit();
#endif
        BK4819_ToggleGpioOut(BK4819_GPIO5_PIN1_RED, false);
        gPowerSave_10ms = gEeprom.BATTERY_SAVE * 10;
        gWakeUp = false;
        gUpdateDisplay = true;
        gUpdateStatus = true;
    }

    if(gCurrentFunction != FUNCTION_TRANSMIT && !FUNCTION_IsRx()
    #ifdef ENABLE_AIRCOPY
        && gScreenToDisplay != DISPLAY_AIRCOPY
    #endif
    #ifdef ENABLE_FEAT_F4HWN_BEAM
        && !gBeamActive
    #endif
    )
    {
        if (gSleepModeCountdown_500ms > 0 && --gSleepModeCountdown_500ms == 0) {
            gBacklightCountdown_500ms = 0;
            gPowerSave_10ms = 1;
            gWakeUp = true;
#ifdef ENABLE_FEAT_F4HWN_LOGO_SAV
            ScreenSaverExit();
#endif
            // TODO:
            // PWM_PLUS0_CH0_COMP = 0;
            BACKLIGHT_SetBrightness(0);
            ST7565_ShutDown();
        }
        else if(gSleepModeCountdown_500ms != 0 && gSleepModeCountdown_500ms < 21 && gSetting_set_off != 0)
        {
            if(gSleepModeCountdown_500ms % 4 == 0)
            {
                // PWM_PLUS0_CH0_COMP = value[gEeprom.BACKLIGHT_MAX] * 4; // Max brightness
                BACKLIGHT_SetBrightness(gEeprom.BACKLIGHT_MAX);
            }
            else
            {
                // PWM_PLUS0_CH0_COMP = 0;
                BACKLIGHT_SetBrightness(0);
            }
        }
    }
    else
    {
        gSleepModeCountdown_500ms = gSetting_set_off * 120;
    }

    if (gWakeUp) {
        static uint8_t counter = 0;
        counter = (counter + 1) % 4;
        BK4819_ToggleGpioOut(BK4819_GPIO5_PIN1_RED, (counter == 0));
    }
#endif

    if (gReducedService)
    {
        BOARD_ADC_GetBatteryInfo(&gBatteryCurrentVoltage, &gBatteryCurrent);

        if (gBatteryCurrent > 500 || gBatteryCalibration[3] < gBatteryCurrentVoltage)
        {
            #ifdef ENABLE_OVERLAY
                overlay_FLASH_RebootToBootloader();
            #else
                PY25Q16_Flush();
                NVIC_SystemReset();
            #endif
        }

        return;
    }

    gBatteryCheckCounter++;

    // Skipped authentic device check

    if (gCurrentFunction != FUNCTION_TRANSMIT)
    {

        if ((gBatteryCheckCounter & 1) == 0)
        {
            BOARD_ADC_GetBatteryInfo(&gBatteryVoltages[gBatteryVoltageIndex++], &gBatteryCurrent);
            if (gBatteryVoltageIndex > 3)
                gBatteryVoltageIndex = 0;
            BATTERY_GetReadings(true);
        }
    }

    // regular display updates (once every 2 sec) - if need be
    if ((gBatteryCheckCounter & 3) == 0)
    {
        if (gChargingWithTypeC || gSetting_battery_text > 0)
            gUpdateStatus = true;
        #ifdef ENABLE_SHOW_CHARGE_LEVEL
            if (gChargingWithTypeC)
                gUpdateDisplay = true;
        #endif
    }

    if (!gCssBackgroundScan && gScanStateDir == SCAN_OFF && !SCANNER_IsScanning()
#ifdef ENABLE_FMRADIO_EMBEDDED
        && (gFM_ScanState == FM_SCAN_OFF || gAskToSave)
#endif
#ifdef ENABLE_AIRCOPY
        && gScreenToDisplay != DISPLAY_AIRCOPY
#endif
#ifdef ENABLE_FEAT_F4HWN_BEAM
        && !gBeamActive
#endif
    ) {
        if (gEeprom.AUTO_KEYPAD_LOCK && gKeyLockCountdown > 0 && !gDTMF_InputMode
            && gScreenToDisplay != DISPLAY_MENU && --gKeyLockCountdown == 0)
        {
            gEeprom.KEY_LOCK = true;     // lock the keyboard
            gUpdateStatus = true;            // lock symbol needs showing
#ifdef ENABLE_FEAT_F4HWN_ACTION_PICKER
            gActionPickerKey = 0;
            gUpdateDisplay = true;
#endif
        }

        if (exit_menu) {
            gMenuCountdown = 0;

            const int m = UI_MENU_GetCurrentMenuId();

            if (gScreenToDisplay == DISPLAY_MENU && (m == MENU_ABR || m == MENU_ABR_MAX || m == MENU_ABR_MIN)) {
                BACKLIGHT_TurnOn();
            }

            if (gInputBoxIndex > 0 || gDTMF_InputMode) {
                AUDIO_PlayBeep(BEEP_500HZ_60MS_DOUBLE_BEEP_OPTIONAL);
            }
/*
            if (SCANNER_IsScanning()) {
                BK4819_StopScan();

                RADIO_ConfigureChannel(0, VFO_CONFIGURE_RELOAD);
                RADIO_ConfigureChannel(1, VFO_CONFIGURE_RELOAD);

                RADIO_SetupRegisters(true);
            }
*/
            DTMF_clear_input_box();

            HideFKeyIcon();
            gInputBoxIndex   = 0;

            gAskToSave       = false;
            gAskToDelete     = false;

            gUpdateDisplay   = true;

            GUI_DisplayType_t disp = DISPLAY_INVALID;

#ifdef ENABLE_FMRADIO_EMBEDDED
            if (gFmRadioMode && ! FUNCTION_IsRx()) {
                disp = DISPLAY_FM;
            }
#endif

            if (disp == DISPLAY_INVALID
#ifdef ENABLE_NO_CODE_SCAN_TIMEOUT
                && !SCANNER_IsScanning()
#endif
            ) {
                disp = DISPLAY_MAIN;
            }

            if (disp != DISPLAY_INVALID) {
                GUI_SelectNextDisplay(disp);
            }
        }
    }

    if (!gPttIsPressed && gVFOStateResumeCountdown_500ms > 0 && --gVFOStateResumeCountdown_500ms == 0) {
            RADIO_SetVfoState(VFO_STATE_NORMAL);
#ifdef ENABLE_FMRADIO_EMBEDDED
        if (gFmRadioMode && !FUNCTION_IsRx()) {
            // switch back to FM radio mode
            FM_Start();
            GUI_SelectNextDisplay(DISPLAY_FM);
        }
#endif
    }

#ifdef ENABLE_FEAT_F4HWN_LOGO_SAV
    if (gBacklightCountdown_500ms == 0 &&
        gEeprom.BACKLIGHT_TIME > 0 &&
        gEeprom.BACKLIGHT_TIME < 61 &&
        !gAskToSave &&
        !gCssBackgroundScan)
    {
        ScreenSaverTryDisplay();
    }
#endif

    BATTERY_TimeSlice500ms();
    SCANNER_TimeSlice500ms();
    UI_MAIN_TimeSlice500ms();

#ifdef ENABLE_DTMF_CALLING
    if (gCurrentFunction != FUNCTION_TRANSMIT) {
        if (gDTMF_DecodeRingCountdown_500ms > 0) {
            // make "ring-ring" sound
            gDTMF_DecodeRingCountdown_500ms--;
            AUDIO_PlayBeep(BEEP_880HZ_200MS);
        }
    } else {
        gDTMF_DecodeRingCountdown_500ms = 0;
    }

    if (gDTMF_CallState  != DTMF_CALL_STATE_NONE && gCurrentFunction != FUNCTION_TRANSMIT
        && gCurrentFunction != FUNCTION_RECEIVE && gDTMF_auto_reset_time_500ms > 0
        && --gDTMF_auto_reset_time_500ms == 0)
    {
        gUpdateDisplay  = true;
        if (gDTMF_CallState == DTMF_CALL_STATE_RECEIVED && gEeprom.DTMF_auto_reset_time >= DTMF_HOLD_MAX) {
            gDTMF_CallState = DTMF_CALL_STATE_RECEIVED_STAY;     // keep message on-screen till a key is pressed
        } else {
            gDTMF_CallState = DTMF_CALL_STATE_NONE;
        }
    }

    if (gDTMF_IsTx && gDTMF_TxStopCountdown_500ms > 0 && --gDTMF_TxStopCountdown_500ms == 0) {
        gDTMF_IsTx     = false;
        gUpdateDisplay = true;
    }
#endif
}

#if defined(ENABLE_ALARM) || defined(ENABLE_TX1750)
static void ALARM_Off(void)
{
    AUDIO_AudioPathOff();
    gEnableSpeaker = false;

    if (gAlarmState == ALARM_STATE_TXALARM || gAlarmState == ALARM_STATE_TX1750) {
        RADIO_SendEndOfTransmission();
    }

    gAlarmState = ALARM_STATE_OFF;

#ifdef ENABLE_VOX
    gVoxResumeCountdown = 80;
#endif

    SYSTEM_DelayMs(5);

    RADIO_SetupRegisters(true);

    if (gScreenToDisplay != DISPLAY_MENU)     // 1of11 .. don't close the menu
        gRequestDisplayScreen = DISPLAY_MAIN;
}
#endif

static void ProcessKey(KEY_Code_t Key, bool bKeyPressed, bool bKeyHeld)
{
#ifdef ENABLE_FEAT_F4HWN_SLEEP
    if (gSleepWakeKey != KEY_INVALID) {
        if (Key == gSleepWakeKey && !bKeyPressed)
            gSleepWakeKey = KEY_INVALID;
        return;
    }

    if(gWakeUp)
    {
        if(bKeyPressed || Key == KEY_PTT)
        {
#ifdef ENABLE_FEAT_F4HWN_LOGO_SAV
            ScreenSaverExit();
#endif
            BACKLIGHT_TurnOn();

            if(Key != KEY_PTT)
            {
                gSleepWakeKey = Key;
                gBeepToPlay = BEEP_NONE;
                return;
            }
        }
        else if(Key != KEY_PTT)
        {
            Key = KEY_INVALID;
        }
    }
#endif

#ifdef ENABLE_FEAT_F4HWN_LOGO_SAV
    if (gScreenSaverWakeKey != KEY_INVALID) {
        if (Key == gScreenSaverWakeKey && !bKeyPressed)
            gScreenSaverWakeKey = KEY_INVALID;
        return;
    }

    if (bKeyPressed && gScreenSaverDisplayed) {
        ScreenSaverExit();
        BACKLIGHT_TurnOn();
        if (Key != KEY_PTT) {
            gScreenSaverWakeKey = Key;
            gBeepToPlay = BEEP_NONE;
            return;
        }
    }
#endif

#ifdef ENABLE_FEAT_F4HWN_LOGO_SAV
    if (gScreenSaverWakeKey != KEY_INVALID) {
        if (Key == gScreenSaverWakeKey && !bKeyPressed)
            gScreenSaverWakeKey = KEY_INVALID;
        return;
    }

    if (bKeyPressed && gScreenSaverDisplayed) {
        ScreenSaverExit();
        BACKLIGHT_TurnOn();
        if (Key != KEY_PTT) {
            gScreenSaverWakeKey = Key;
            gBeepToPlay = BEEP_NONE;
            return;
        }
    }
#endif

#ifdef ENABLE_MESSENGER
    /* A beep turns the receiver off for about 0.2 s, enough to lose a message.
     * None while a scan is held by a signal. Asked before the key acts, because
     * it may end the scan. */
    const bool scanHeld = gScanStateDir != SCAN_OFF && MSG_RF_TransactionActive();
#endif

#ifdef ENABLE_FEAT_F4HWN_ACTION_PICKER
    /* Once F+EXIT cancellation starts, consume held and release events before
     * the generic long-EXIT path can cancel the application itself. */
    if (sSwallowFExit)
    {
        if (Key == KEY_EXIT)
        {
            if (!bKeyPressed && !bKeyHeld)
                sSwallowFExit = false;
            goto Skip;
        }
        sSwallowFExit = false;
    }
#endif

    if (Key == KEY_EXIT && !BACKLIGHT_IsOn() && gEeprom.BACKLIGHT_TIME > 0)
    {   // just turn the light on for now so the user can see what's what
        BACKLIGHT_TurnOn();
        gBeepToPlay = BEEP_NONE;
        return;
    }

    if (gCurrentFunction == FUNCTION_POWER_SAVE)
        FUNCTION_Select(FUNCTION_FOREGROUND);

    gBatterySaveCountdown_10ms = battery_save_count_10ms;

    if (gEeprom.AUTO_KEYPAD_LOCK)
        gKeyLockCountdown = gEeprom.AUTO_KEYPAD_LOCK * 30;     // 15 seconds step

    if (!bKeyPressed) { // key released
        if (flagSaveVfo) {
            SETTINGS_SaveVfoIndices();
            flagSaveVfo = false;
        }

        if (flagSaveSettings) {
            SETTINGS_SaveSettings();
            flagSaveSettings = false;
        }

#ifdef ENABLE_FMRADIO_EMBEDDED
        if (gFlagSaveFM) {
            SETTINGS_SaveFM();
            gFlagSaveFM = false;
        }
#endif

        if (flagSaveChannel) {
            SETTINGS_SaveChannel(gTxVfo->CHANNEL_SAVE, gEeprom.TX_VFO, gTxVfo, flagSaveChannel);
            flagSaveChannel = false;

            if (!SCANNER_IsScanning() && gVfoConfigureMode == VFO_CONFIGURE_NONE)
                // gVfoConfigureMode is so as we don't wipe out previously setting this variable elsewhere
                gVfoConfigureMode = VFO_CONFIGURE;
        }
    }
    else { // key pressed or held
        const int m = UI_MENU_GetCurrentMenuId();
        if  (   //not when PTT and the backlight shouldn't turn on on TX
                !(Key == KEY_PTT && !(gSetting_backlight_on_tx_rx & BACKLIGHT_ON_TR_TX))
                // not in the backlight menu
                && !(gScreenToDisplay == DISPLAY_MENU && ( m == MENU_ABR || m == MENU_ABR_MAX || m == MENU_ABR_MIN))
            )
        {
            BACKLIGHT_TurnOn();
        }

        if (Key == KEY_EXIT && bKeyHeld
#ifdef ENABLE_FEAT_F4HWN_ACTION_PICKER
            && gActionPickerKey == 0
#endif
        ) { // exit key held pressed
#ifdef ENABLE_GOGUFW_DTMF_LIVE
            // clear the live DTMF decoder
            if (gDTMF_RX_live[0] != 0) {
                DTMF_clear_input_box_memory();
                gDTMF_RX_live_timeout = 0;
                gUpdateDisplay        = true;
            }
#endif

            // cancel user input
            cancelUserInputModes();
            gBeepToPlay = BEEP_1KHZ_60MS_OPTIONAL;

            if (gMonitor)
                ACTION_Monitor(); //turn off the monitor
#ifdef ENABLE_SCAN_RANGES
            gScanRangeStart = 0;
#endif
        }

        if (gScreenToDisplay == DISPLAY_MENU)       // 1of11
            gMenuCountdown = menu_timeout_500ms;

#ifdef ENABLE_DTMF_CALLING
        if (gDTMF_DecodeRingCountdown_500ms > 0) { // cancel the ringing
            gDTMF_DecodeRingCountdown_500ms = 0;

            AUDIO_PlayBeep(BEEP_1KHZ_60MS_OPTIONAL);

            if (Key != KEY_PTT) {
                gPttWasReleased = true;
                return;
            }
        }
#endif
    }

    bool lowBatPopup = gLowBattery && !gLowBatteryConfirmed &&  gScreenToDisplay == DISPLAY_MAIN;

#ifdef ENABLE_MESSENGER
    /* Messenger, HEARD and Range Check share DISPLAY_MESSENGER.  Handle the
     * global long-F lock toggle before their local key handler can consume it. */
    if (gScreenToDisplay == DISPLAY_MESSENGER &&
        Key == KEY_F && bKeyPressed && bKeyHeld)
    {
        GENERIC_Key_F(bKeyPressed, bKeyHeld);
        goto Skip;
    }
#endif

    /* Locked side keys must never reach the action picker or an assigned
     * application.  Keep the existing in-TX behaviour and PTT/SetLck policy
     * untouched. */
    if (gEeprom.KEY_LOCK && gCurrentFunction != FUNCTION_TRANSMIT &&
        (Key == KEY_SIDE1 || Key == KEY_SIDE2))
    {
#ifdef ENABLE_FEAT_F4HWN_ACTION_PICKER
        gActionPickerKey = 0;
#endif
        if (bKeyPressed && !bKeyHeld) {
            gKeypadLocked = 4;           // 2 seconds
            gUpdateDisplay = true;
        }
        goto Skip;
    }

#ifdef ENABLE_FEAT_F4HWN_ACTION_PICKER
    bool actionPickerScreenAllowed = gScreenToDisplay == DISPLAY_MAIN;
#ifdef ENABLE_MESSENGER
    if (gScreenToDisplay == DISPLAY_MESSENGER && MSG_ActionPickerAllowed())
        actionPickerScreenAllowed = true;
#endif
#ifdef ENABLE_FMRADIO_EMBEDDED
    if (gScreenToDisplay == DISPLAY_FM && FM_ActionPickerAllowed())
        actionPickerScreenAllowed = true;
#endif

    if (gActionPickerKey != 0 &&
        (gEeprom.KEY_LOCK || lowBatPopup || !actionPickerScreenAllowed))
    {
        gActionPickerKey = 0;
        gUpdateDisplay = true;
    }
    if (ACTION_PickerProcessKey(Key, bKeyPressed, bKeyHeld))
        goto Skip;

#ifdef ENABLE_MESSENGER
    if (gScreenToDisplay == DISPLAY_MESSENGER && MSG_ActionPickerAllowed())
    {
        /* Short F is unused on Messenger Home and HEARD/Range, so it may arm
         * the same F + long Side1/Side2 picker used by the main screen. */
        if (Key == KEY_F && !bKeyHeld)
        {
            GENERIC_Key_F(bKeyPressed, bKeyHeld);
            goto Skip;
        }

        if (gWasFKeyPressed && bKeyPressed && bKeyHeld &&
            (Key == KEY_SIDE1 || Key == KEY_SIDE2))
        {
            ACTION_PickerOpen((Key == KEY_SIDE1) ? 1u : 2u);
            goto Skip;
        }
    }
    else if (gScreenToDisplay == DISPLAY_MESSENGER && gWasFKeyPressed)
    {
        /* Entering Inbox/Sent/Read/Compose restores their native F behavior,
         * especially Delete, even if F was armed on Messenger Home. */
        HideFKeyIcon();
    }
#endif

#ifdef ENABLE_FMRADIO_EMBEDDED
    if (gScreenToDisplay == DISPLAY_FM &&
        FM_ActionPickerAllowed() &&
        gWasFKeyPressed && bKeyPressed && bKeyHeld &&
        (Key == KEY_SIDE1 || Key == KEY_SIDE2))
    {
        ACTION_PickerOpen((Key == KEY_SIDE1) ? 1u : 2u);
        goto Skip;
    }
    if (gScreenToDisplay == DISPLAY_FM &&
        !FM_ActionPickerAllowed() &&
        gWasFKeyPressed)
    {
        HideFKeyIcon();
    }
#endif
#endif

#ifdef ENABLE_FEAT_F4HWN // Disable PTT if KEY_LOCK
    bool lck_condition = (gEeprom.KEY_LOCK || lowBatPopup) && gCurrentFunction != FUNCTION_TRANSMIT;

    if(!gSetting_set_lck)
        lck_condition = lck_condition && Key != KEY_PTT;

    if (lck_condition)
#else
    if ((gEeprom.KEY_LOCK || lowBatPopup) && gCurrentFunction != FUNCTION_TRANSMIT && Key != KEY_PTT)
#endif
    {   // keyboard is locked or low battery popup

        // close low battery popup
        if(Key == KEY_EXIT && bKeyPressed && lowBatPopup) {
            gLowBatteryConfirmed = true;
            gUpdateDisplay = true;
            AUDIO_PlayBeep(BEEP_1KHZ_60MS_OPTIONAL);
            return;
        }

        if (Key == KEY_F) { // function/key-lock key
            if (!bKeyPressed)
                return;

            if (!bKeyHeld) { // keypad is locked, tell the user
                if (!gEeprom.KEY_LOCK)
                    AUDIO_PlayBeep(BEEP_500HZ_60MS_DOUBLE_BEEP_OPTIONAL);
                gKeypadLocked  = 4;      // 2 seconds
                gUpdateDisplay = true;
                return;
            }
        }
        // Keep the side-button behavior unchanged. All other locked keys,
        // including MENU, show the notice on the initial press and swallow the
        // subsequent held/release events so no assigned action can run.
        else if (Key != KEY_SIDE1 && Key != KEY_SIDE2) // pass side buttons
        {
            if (!bKeyPressed || bKeyHeld) // prevent released or held
                return;

            // keypad is locked, tell the user
            if (!gEeprom.KEY_LOCK)
                AUDIO_PlayBeep(BEEP_500HZ_60MS_DOUBLE_BEEP_OPTIONAL);
            gKeypadLocked  = 4;          // 2 seconds
            gUpdateDisplay = true;
            return;
        }
    }

    if (Key <= KEY_9 || Key == KEY_F) {
        //if (gScanStateDir != SCAN_OFF || gCssBackgroundScan) { // FREQ/CTCSS/DCS scanning
        if (gCssBackgroundScan) { // FREQ/CTCSS/DCS scanning
            if (bKeyPressed && !bKeyHeld)
                AUDIO_PlayBeep(BEEP_500HZ_60MS_DOUBLE_BEEP_OPTIONAL);
            return;
        }
    }

    bool bFlag = false;
    if (Key == KEY_PTT) {
        if (gPttWasPressed) {
            bFlag = bKeyHeld;
            if (!bKeyPressed) {
                bFlag          = true;
                gPttWasPressed = false;
            }
        }
    }
    else if (gPttWasReleased) {
        if (bKeyHeld)
            bFlag = true;
        if (!bKeyPressed) {
            bFlag           = true;
            gPttWasReleased = false;
        }
    }

#ifdef ENABLE_FEAT_F4HWN // For F + SIDE1 or F + SIDE2
#ifdef ENABLE_FEAT_F4HWN_ACTION_PICKER
    if (gWasFKeyPressed && Key == KEY_EXIT && bKeyPressed && !bKeyHeld)
    {
        bool cancelOnly = false;
#ifdef ENABLE_FMRADIO_EMBEDDED
        if (gScreenToDisplay == DISPLAY_FM && FM_ActionPickerAllowed())
            cancelOnly = true;
#endif
#ifdef ENABLE_MESSENGER
        if (gScreenToDisplay == DISPLAY_MESSENGER && MSG_ActionPickerAllowed())
            cancelOnly = true;
#endif
        if (cancelOnly)
        {
            HideFKeyIcon();
            sSwallowFExit = true;
            goto Skip;
        }
    }
#endif

    if (gWasFKeyPressed && (Key == KEY_PTT || Key == KEY_EXIT)) { 
#else
    if (gWasFKeyPressed && (Key == KEY_PTT || Key == KEY_EXIT || Key == KEY_SIDE1 || Key == KEY_SIDE2)) { 
#endif
        // cancel the F-key
        HideFKeyIcon();
    }

    if (bFlag) {
        goto Skip;
    }

    if (gCurrentFunction == FUNCTION_TRANSMIT) {
#if defined(ENABLE_ALARM) || defined(ENABLE_TX1750)
        if (gAlarmState == ALARM_STATE_OFF)
#endif
        {
            char Code;

            if (Key == KEY_PTT) {
                GENERIC_Key_PTT(bKeyPressed);
                goto Skip;
            }

            if (Key == KEY_SIDE2) { // transmit 1750Hz tone
                Code = 0xFE;
            }
            else {
                Code = DTMF_GetCharacter(Key - KEY_0);
                if (Code == 0xFF)
                    goto Skip;
                // transmit DTMF keys
            }

            if (!bKeyPressed || bKeyHeld) {
                if (!bKeyPressed) {
                    AUDIO_AudioPathOff();

                    gEnableSpeaker = false;

                    BK4819_ExitDTMF_TX(true);

                    RADIO_ApplyScramble(gCurrentVfo, true);
                    BK4819_ExitTxMute();   // the microphone comes back after the scrambler
                }
            }
            else {
                if (gEeprom.DTMF_SIDE_TONE) { // user will here the DTMF tones in speaker
                    AUDIO_AudioPathOn();
                    gEnableSpeaker = true;
                }

                BK4819_EnterTxMute();      // and goes before it
                BK4819_DisableScramble();

                if (Code == 0xFE)
                    BK4819_TransmitTone(gEeprom.DTMF_SIDE_TONE, 1750);
                else
                    BK4819_PlayDTMFEx(gEeprom.DTMF_SIDE_TONE, Code);
            }
        }
#if defined(ENABLE_ALARM) || defined(ENABLE_TX1750)
        // else if ((!bKeyHeld && bKeyPressed) || (gAlarmState == ALARM_STATE_TX1750 && bKeyHeld && !bKeyPressed)) {
        else if ((bKeyHeld != bKeyPressed) && (gAlarmState == ALARM_STATE_TX1750 || bKeyPressed)) {
            ALARM_Off();

            if (gEeprom.REPEATER_TAIL_TONE_ELIMINATION == 0)
                FUNCTION_Select(FUNCTION_FOREGROUND);
            else
                gRTTECountdown_10ms = gEeprom.REPEATER_TAIL_TONE_ELIMINATION * 10;

            if (Key == KEY_PTT)
                gPttWasPressed  = true;
            else if (!bKeyHeld)
                gPttWasReleased = true;
        }
#endif
    }
    else if (
#ifdef ENABLE_FEAT_F4HWN_BEAM
            gBeamActive ||
#endif
            (gScreenToDisplay != DISPLAY_INVALID && (
            (Key != KEY_SIDE1 && Key != KEY_SIDE2)
#ifdef ENABLE_FEAT_F4HWN // For F + SIDE1 or F + SIDE2
            || (gWasFKeyPressed && (Key == KEY_SIDE1 || Key == KEY_SIDE2))
#endif
    ))) {
#ifdef ENABLE_FEAT_F4HWN_BEAM
        if (gBeamActive)
            BEAM_ProcessKeys(Key, bKeyPressed, bKeyHeld);
        else
#endif
        ProcessKeysFunctions[gScreenToDisplay](Key, bKeyPressed, bKeyHeld);
    }
    else if (!SCANNER_IsScanning()
#ifdef ENABLE_AIRCOPY
            && gScreenToDisplay != DISPLAY_AIRCOPY
#endif
    ) {
        ACTION_Handle(Key, bKeyPressed, bKeyHeld);
    }
    else if (!bKeyHeld && bKeyPressed) {
        gBeepToPlay = BEEP_500HZ_60MS_DOUBLE_BEEP_OPTIONAL;
    }

Skip:
    if (gBeepToPlay != BEEP_NONE) {
#ifdef ENABLE_MESSENGER
        if (!scanHeld)
#endif
            AUDIO_PlayBeep(gBeepToPlay);
        gBeepToPlay = BEEP_NONE;
    }

    if (gFlagAcceptSetting) {
        gMenuCountdown = menu_timeout_500ms;

        MENU_AcceptSetting();

        gFlagRefreshSetting = true;
        gFlagAcceptSetting  = false;
    }

    if (gRequestSaveSettings) {
        if (!bKeyHeld)
            SETTINGS_SaveSettings();
        else
            flagSaveSettings = 1;
        gRequestSaveSettings = false;
        gUpdateStatus        = true;
    }

#ifdef ENABLE_FMRADIO_EMBEDDED
    if (gRequestSaveFM) {
        gRequestSaveFM = false;
        if (!bKeyHeld)
            SETTINGS_SaveFM();
        else
            gFlagSaveFM = true;
    }
#endif

    if (gRequestSaveVFO) {
        gRequestSaveVFO = false;
        if (!bKeyHeld)
            SETTINGS_SaveVfoIndices();
        else
            flagSaveVfo = true;
    }

    if (gRequestSaveChannel > 0) { // TODO: remove the gRequestSaveChannel, why use global variable for that??
        if ((!bKeyHeld && !bKeyPressed) || (UI_MENU_GetCurrentMenuId() != 0 && gScreenToDisplay == DISPLAY_MENU) || gScreenToDisplay == DISPLAY_SCANNER)
        {
            SETTINGS_SaveChannel(gTxVfo->CHANNEL_SAVE, gEeprom.TX_VFO, gTxVfo, gRequestSaveChannel);

            if (!SCANNER_IsScanning() && gVfoConfigureMode == VFO_CONFIGURE_NONE)
                // gVfoConfigureMode is so as we don't wipe out previously setting this variable elsewhere
                gVfoConfigureMode = VFO_CONFIGURE;
        }
        else { // this is probably so settings are not saved when up/down button is held and save is postponed to btn release
            flagSaveChannel = gRequestSaveChannel;

            if (gRequestDisplayScreen == DISPLAY_INVALID)
                gRequestDisplayScreen = DISPLAY_MAIN;
        }

        gRequestSaveChannel = 0;
    }

    if (gVfoConfigureMode != VFO_CONFIGURE_NONE) {
        if (gVfoConfigureMode == VFO_CONFIGURE_IN_PLACE
#ifdef ENABLE_FEAT_F4HWN_FULL_WATCH
            || APP_FullWatchManualTxSelected()
#endif
        ) {
            /* The selected priority channel is a virtual VFO object, not one
             * of gEeprom.VfoInfo[]. Reapply derived RF state in place so a
             * menu edit cannot fall back to the physical B VFO.
             * VFO_CONFIGURE_IN_PLACE asks for the same on A or B, whose
             * frequency is not in flash. */
            RADIO_SelectVfos();
            RADIO_RefreshFrequencies(gTxVfo);
            RADIO_ConfigureSquelchAndOutputPower(gTxVfo);
            RADIO_SetupRegisters(true);
            if (gMonitor)
                APP_StartListening(FUNCTION_MONITOR);
            if (gRequestDisplayScreen == DISPLAY_INVALID)
                gRequestDisplayScreen = DISPLAY_MAIN;
            gVfoConfigureMode = VFO_CONFIGURE_NONE;
            gFlagResetVfos = false;
        } else {
            if (gFlagResetVfos) {
                RADIO_ConfigureChannel(0, gVfoConfigureMode);
                RADIO_ConfigureChannel(1, gVfoConfigureMode);
            }
            else {
                const uint32_t Frequency = gTxVfo->freq_config_RX.Frequency;
                RADIO_ConfigureChannel(gEeprom.TX_VFO, gVfoConfigureMode);
                if (gScanStateDir != SCAN_OFF && !IS_MR_CHANNEL(gNextMrChannel)) {
                    /* The VFO's record keeps where the scan started (a new
                     * step rounds it): go back to where the scan is. */
                    initialFrqOrChan = gTxVfo->freq_config_RX.Frequency;
                    gTxVfo->freq_config_RX.Frequency = Frequency;
                    RADIO_RefreshFrequencies(gTxVfo);
                    RADIO_ConfigureSquelchAndOutputPower(gTxVfo);
                }
            }

            if (gRequestDisplayScreen == DISPLAY_INVALID)
                gRequestDisplayScreen = DISPLAY_MAIN;

            gFlagReconfigureVfos = true;
            gVfoConfigureMode    = VFO_CONFIGURE_NONE;
            gFlagResetVfos       = false;
        }
    }

    if (gFlagReconfigureVfos) {
#ifdef ENABLE_FEAT_F4HWN_FULL_WATCH
        APP_FullWatchReset();
#endif
        RADIO_SelectVfos();

#ifdef ENABLE_NOAA
        RADIO_ConfigureNOAA();
#endif

        RADIO_SetupRegisters(true);

#ifdef ENABLE_DTMF_CALLING
        gDTMF_auto_reset_time_500ms = 0;
        gDTMF_CallState             = DTMF_CALL_STATE_NONE;
        gDTMF_TxStopCountdown_500ms = 0;
        gDTMF_IsTx                  = false;
#endif

        gVFO_RSSI_bar_level[0]      = 0;
        gVFO_RSSI_bar_level[1]      = 0;

        gFlagReconfigureVfos        = false;

        if (gMonitor)
            ACTION_Monitor();   // 1of11
    }

    if (gFlagRefreshSetting) {
        gFlagRefreshSetting = false;
        gMenuCountdown      = menu_timeout_500ms;

#ifdef ENABLE_FEAT_F4HWN_MENU_CAT
        if (gMenuLevel != MENU_LEVEL_CAT)
#endif
            MENU_ShowCurrentSetting();
    }

    if (gFlagPrepareTX) {
        RADIO_PrepareTX();
        gFlagPrepareTX = false;
    }

#ifdef ENABLE_VOICE
    if (gAnotherVoiceID != VOICE_ID_INVALID) {
        if (gAnotherVoiceID < 76)
            AUDIO_SetVoiceID(0, gAnotherVoiceID);
        AUDIO_PlaySingleVoice(false);
        gAnotherVoiceID = VOICE_ID_INVALID;
    }
#endif

    GUI_SelectNextDisplay(gRequestDisplayScreen);
    gRequestDisplayScreen = DISPLAY_INVALID;

    gUpdateDisplay = true;
}
