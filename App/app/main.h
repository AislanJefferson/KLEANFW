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

#ifndef APP_MAIN_H
#define APP_MAIN_H

#include <stdint.h>
#include "driver/keyboard.h"
#include "frequencies.h"

#ifdef ENABLE_GOGUFW_CALLTX
extern bool gCallToneTxActive;
#endif

void MAIN_ProcessKeys(KEY_Code_t Key, bool bKeyPressed, bool bKeyHeld);
#ifdef ENABLE_GOGUFW_CALLTX
void MAIN_SendPmrCallToneAction(void);
#endif
KEY_Code_t MAIN_PlayRogerPreview(uint8_t mode);
void MAIN_SetStep(uint8_t sortedIndex);
void MAIN_SelectMemory(uint16_t channel);
void MAIN_SelectVfoBand(FREQUENCY_Band_t band);
void channelMoveSwitch(void);

#endif
