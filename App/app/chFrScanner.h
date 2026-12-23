/* Modified by AislanJefferson for KLEANFW, 2026 (see git history). */

#ifndef APP_CHFRSCANNER_H
#define APP_CHFRSCANNER_H

#include <stdbool.h>
#include <stdint.h>

#include "radio.h"

// scan direction, if not equal SCAN_OFF indicates 
// that we are in a process of scanning channels/frequencies
/* One struct, so a function that touches several of these loads a single
 * base address (each separate global costs its own literal-pool word). */
typedef struct {
    int8_t StateDir;
    bool   KeepResult;
    bool   PauseMode;
    /* True while NextMemChannel() only peeks at PriCh1/PriCh2 (ScPri hop,
     * not a list channel): the main screen keeps showing the list channel
     * and the RSSI sparkline skips the sample.  Found() clears it on a real
     * reception; every place that sets gScanStateDir = SCAN_OFF clears it. */
    bool   PriorityHop;
    uint8_t  InitialCrossBand;  // CROSS_BAND_RX_TX, held OFF during the scan
    /* A fast scan has only peeked at the channel.  On a memory channel the VFO
     * has its number, frequency and modulation with the Wide filter, but the
     * rest (offset, tones, power...) is that of the last channel tuned.
     * MONITOR and a key's beep turn the audio on and change nothing else. */
    bool     Peeked;
    uint16_t NextMrChannel;
    /* A memory channel or a frequency, as the kind of scan. */
    uint32_t Initial;
    uint32_t LastFound;
    uint32_t LastFoundOld;
#ifdef ENABLE_SCAN_RANGES
    uint32_t RangeStart;        // 0 = no A-B range
    uint32_t RangeStop;
#endif
} ScanState_t;

extern ScanState_t       gScanState;
#define gScanStateDir    gScanState.StateDir
#define gScanKeepResult  gScanState.KeepResult
#define gScanPauseMode   gScanState.PauseMode
#define gScanPriorityHop gScanState.PriorityHop
#define gNextMrChannel   gScanState.NextMrChannel
#define initialCROSS_BAND_RX_TX gScanState.InitialCrossBand
#define gScanPeeked      gScanState.Peeked
#define initialFrqOrChan      gScanState.Initial
#define lastFoundFrqOrChan    gScanState.LastFound
#define lastFoundFrqOrChanOld gScanState.LastFoundOld
#define gScanRangeStart  gScanState.RangeStart
#define gScanRangeStop   gScanState.RangeStop

/* A ScPri hop is hidden only while a scan runs, so a flag left set by a
 * future path that ends the scan cannot freeze the screen. */
static inline bool CHFRSCANNER_HidingPriorityHop(void)
{
    return gScanPriorityHop && gScanStateDir != 0;  // 0 = SCAN_OFF (misc.h)
}

#ifdef ENABLE_SCAN_RANGES
#if defined(ENABLE_FEAT_F4HWN_SCAN_SUBAUDIBLE) && ENABLE_FEAT_F4HWN_SCAN_SUBAUDIBLE
extern DCS_CodeType_t    gScanRangeCssType;
extern uint8_t           gScanRangeCssCode;
#endif

bool CHFRSCANNER_ExcludeCurrentScanRange(void);
bool CHFRSCANNER_HasScanRangeExcludedOrdinal(uint32_t first_ordinal, uint32_t last_ordinal);
#if defined(ENABLE_FEAT_F4HWN_SCAN_SUBAUDIBLE) && ENABLE_FEAT_F4HWN_SCAN_SUBAUDIBLE
void CHFRSCANNER_UpdateCssDetection(void);
#endif
#endif

void CHFRSCANNER_Found(void);
void CHFRSCANNER_Stop(void);
void CHFRSCANNER_Cancel(void);
void CHFRSCANNER_Leave(void);
void CHFRSCANNER_Start(const bool storeBackupSettings, const int8_t scan_direction);
void CHFRSCANNER_ManualResume(const int8_t scan_direction);
void CHFRSCANNER_ContinueScanning(void);
#ifdef ENABLE_FEAT_F4HWN_SCAN_FASTER
const VFO_Info_t *CHFRSCANNER_GetScanDisplayVfo(void);
#ifdef ENABLE_FEAT_F4HWN_SCAN_RSSI
bool CHFRSCANNER_HasScanRssiSparkline(void);
uint8_t CHFRSCANNER_GetScanRssiSparklineLevel(uint8_t index);
#define CHFRSCANNER_RSSI_SPARKLINE_WIDTH 24u
#endif
#endif

#if defined(ENABLE_FEAT_F4HWN_RESUME_STATE) || defined(ENABLE_SCAN_RANGES)
    void CHFRSCANNER_ScanRange(void);
#endif

#endif
