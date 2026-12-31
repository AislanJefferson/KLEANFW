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

#ifndef RADIO_H
#define RADIO_H

#include <stdbool.h>
#include <stdint.h>

#include "dcs.h"
#include "driver/bk4819.h"
#include "frequencies.h"

enum {
    RADIO_CHANNEL_UP   = 0x01u,
    RADIO_CHANNEL_DOWN = 0xFFu,
};

enum {
    BANDWIDTH_WIDE = 0,
    BANDWIDTH_NARROW
};

enum PTT_ID_t {
    PTT_ID_OFF = 0,    // OFF
    PTT_ID_TX_UP,      // BEGIN OF TX
    PTT_ID_TX_DOWN,    // END OF TX
    PTT_ID_BOTH,       // BOTH
    PTT_ID_APOLLO      // Apolo quindar tones
};
typedef enum PTT_ID_t PTT_ID_t;

enum VfoState_t
{
    VFO_STATE_NORMAL = 0,
    VFO_STATE_BUSY,
    VFO_STATE_BAT_LOW,
    VFO_STATE_TX_DISABLE,
    VFO_STATE_TIMEOUT,
    VFO_STATE_ALARM,
    VFO_STATE_VOLTAGE_HIGH,
    _VFO_STATE_LAST_ELEMENT
};
typedef enum VfoState_t VfoState_t;

typedef enum {
    MODULATION_FM,
    MODULATION_AM,
    MODULATION_USB,

#ifdef ENABLE_BYP_RAW_DEMODULATORS
    MODULATION_BYP,
    MODULATION_RAW,
#endif

    MODULATION_UKNOWN
} ModulationMode_t;

extern const char gModulationStr[MODULATION_UKNOWN][4];

typedef struct
{
    uint32_t       Frequency;
    DCS_CodeType_t CodeType;
    uint8_t        Code;
    uint8_t        Padding[2];
} FREQ_Config_t;

typedef struct VFO_Info_t
{
    FREQ_Config_t  freq_config_RX;
    FREQ_Config_t  freq_config_TX;

    // this is for a purpose of the FrequencyReverse function
    // it points to freq_config_RX normally and to freq_config_TX if reverse function is active
    //
    FREQ_Config_t *pRX;

    // this is for a purpose of the FrequencyReverse function
    // it points to freq_config_TX normally and to freq_config_RX if reverse function is active
    FREQ_Config_t *pTX;

    uint32_t       TX_OFFSET_FREQUENCY;
    uint16_t       StepFrequency;

    uint16_t        CHANNEL_SAVE;

    uint8_t        TX_OFFSET_FREQUENCY_DIRECTION;

    uint8_t        SquelchOpenRSSIThresh;
    uint8_t        SquelchOpenNoiseThresh;
    uint8_t        SquelchCloseGlitchThresh;
    uint8_t        SquelchCloseRSSIThresh;
    uint8_t        SquelchCloseNoiseThresh;
    uint8_t        SquelchOpenGlitchThresh;

    STEP_Setting_t STEP_SETTING;
    uint8_t        TX_LOCK;
    uint8_t        NO_FSK_TX;
    uint8_t        NO_ROGER;
    uint8_t        OUTPUT_POWER;
    uint8_t        TXP_CalculatedSetting;
    bool           FrequencyReverse;

    uint8_t        SCRAMBLING_TYPE;
    uint8_t        CHANNEL_BANDWIDTH;

    uint8_t        SCANLIST_PARTICIPATION;

    uint16_t        Band;
#ifdef ENABLE_DTMF_CALLING
    uint8_t        DTMF_DECODING_ENABLE;
#endif
    PTT_ID_t       DTMF_PTT_ID_TX_MODE;

    uint8_t        BUSY_CHANNEL_LOCK;

    ModulationMode_t    Modulation;

    uint8_t        Compander;

    char           Name[16];
} VFO_Info_t;

// Settings of the main VFO that is selected by the user
// In Full Watch, C/D can occupy the selected A/B display slot.
extern VFO_Info_t    *gTxVfo;

// Settings of the actual VFO that is now used for RX,
// It is being alternated by dual watch, and flipped by crossband
// In Full Watch the receiver may also be on a background priority channel.
extern VFO_Info_t    *gRxVfo;

// Equal to gTxVfo unless dual watch changes it on incomming transmition (this can only happen when XB off and DW on)
extern VFO_Info_t    *gCurrentVfo;

extern DCS_CodeType_t gCurrentCodeType;

extern VfoState_t     VfoState[2];

bool     RADIO_CheckValidList(uint8_t scanList);
void     RADIO_NextValidList(int8_t direction);
bool     RADIO_CheckValidChannel(uint16_t channel, bool checkScanList, uint8_t scanList);
uint16_t RADIO_FindNextChannel(uint16_t ChNum, int8_t Direction, bool bCheckScanList, uint8_t RadioNum);
void     RADIO_InitInfo(VFO_Info_t *pInfo, const uint16_t ChannelSave, const uint32_t Frequency);
bool     RADIO_LoadChannelRecord(VFO_Info_t *pVfo, uint32_t base, uint32_t fallbackFreq);
void     RADIO_LoadChannel(VFO_Info_t *vfo, uint16_t channel, unsigned int slot, unsigned int configure);
void     RADIO_ConfigureChannel(const unsigned int VFO, const unsigned int configure);
void     RADIO_ConfigureSquelchAndOutputPower(VFO_Info_t *pInfo);
void     RADIO_ValidateAndSetCode(FREQ_Config_t *pFreq_Config, uint8_t tmp);
void     RADIO_RefreshFrequencies(VFO_Info_t *pInfo);
void     RADIO_ApplyOffset(VFO_Info_t *pInfo);
void     RADIO_SetSimplexFrequency(VFO_Info_t *pInfo, uint32_t Frequency);
void     RADIO_SelectVfos(void);
void     RADIO_SetupRegisters(bool switchToForeground);
void     RADIO_ApplyScramble(const VFO_Info_t *pVfo, bool tx);
#ifdef ENABLE_NOAA
    void RADIO_ConfigureNOAA(void);
#endif
/* The only path from a modulation and a width (W, N or N+) to the RX filter,
 * for the main screen, the fast scan and Spectrum alike. */
void     RADIO_SetRxFilter(ModulationMode_t modulation, BK4819_FilterBandwidth_t bw);
/* FM filter a VFO really uses: its W/N (N is N+ with SetNFM), except that a
 * HOP channel always runs Wide, so both ends of a HOP link match. Only a TX
 * setup (tx) defers to the Messenger narrow-lock (FSK frame on HOP). */
BK4819_FilterBandwidth_t RADIO_GetFmBandwidth(const VFO_Info_t *pVfo, bool tx);
void     RADIO_SetTxParameters(void);
void     RADIO_SetVoiceTxParameters(void);
void     RADIO_PrepareTx(void);
void     RADIO_SetupAGC(bool listeningAM, bool disable);
void     RADIO_SetModulation(ModulationMode_t modulation);
bool     RADIO_IsRxCompanderOn(const VFO_Info_t *pInfo);
uint8_t  RADIO_RxCompander(const VFO_Info_t *pInfo);
uint8_t  RADIO_CompanderInUse(const VFO_Info_t *pInfo);
/* COMPANDER RX shortcut (RAM only): toggle it on a VFO's current record, or
 * end it (Compnd menu). */
void     RADIO_ToggleRxCompanderTemp(const VFO_Info_t *pVfo);
void     RADIO_ClearRxCompanderTemp(void);
void     RADIO_SetVfoState(VfoState_t State);
void     RADIO_PrepareTX(void);
// F Lock always applies; TXLock ON also blocks TX on an allowed frequency.
bool     RADIO_IsTxBlocked(const VFO_Info_t *pVfo);
void     RADIO_SendCssTail(void);
void     RADIO_PrepareCssTX(void);
void     RADIO_SendEndOfTransmission(void);

#endif
