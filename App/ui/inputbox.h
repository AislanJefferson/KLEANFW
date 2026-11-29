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

#ifndef UI_INPUTBOX_H
#define UI_INPUTBOX_H

#include <stdint.h>

#include "driver/keyboard.h"

extern char    gInputBox[8];
extern uint8_t gInputBoxIndex;
extern uint32_t gInputBoxStartFreq;  // VFO: frequency before the 1st digit

// Frequency entry width: 7 = ----.--- (from 1 GHz), 6 = ---.---.
uint8_t INPUTBOX_FreqDigits(uint32_t f);

void INPUTBOX_Append(const KEY_Code_t Digit);

const char* INPUTBOX_GetAscii();
const char* INPUTBOX_GetAsciiAlignRight();

#endif

