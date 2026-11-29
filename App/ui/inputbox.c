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

#include <string.h>

#include "frequencies.h"
#include "ui/inputbox.h"

char    gInputBox[8];
char    inputBoxAscii[9];
uint8_t gInputBoxIndex;
uint32_t gInputBoxStartFreq;

// The width comes from the frequency before the entry (f), so it does not
// change while the partial value is applied live. In the 1 GHz format the
// 1st digit picks: 0 = below 1 GHz with 4 MHz digits (0125300 = 125.300),
// 1 = 1xxx MHz, 2..9 = 6 digits (462300 = 462.300, the top is 1300 MHz).
// Empty shows the format of f.
uint8_t INPUTBOX_FreqDigits(uint32_t f)
{
    return (f >= _1GHz_in_KHz && (gInputBoxIndex == 0 || gInputBox[0] < 2)) ? 7 : 6;
}

void INPUTBOX_Append(const KEY_Code_t Digit)
{
    if (gInputBoxIndex >= sizeof(gInputBox))
        return;

    if (gInputBoxIndex == 0)
        memset(gInputBox, 10, sizeof(gInputBox));

    if (Digit != KEY_INVALID)
        gInputBox[gInputBoxIndex++] = (char)(Digit - KEY_0);
}

const char* INPUTBOX_GetAscii()
{
    for(int i = 0; i < 8; i++) {
        char c = gInputBox[i];
        inputBoxAscii[i] = (c==10)? '-' : '0' + c;
    }
    return inputBoxAscii;
}

const char* INPUTBOX_GetAsciiAlignRight() {
    int targetPos = 7;

    for (int i = 7; i >= 0; i--) {
        if (gInputBox[i] != 10) {
            inputBoxAscii[targetPos--] = '0' + gInputBox[i];
        }
    }

    while(targetPos >= 0)
        inputBoxAscii[targetPos--] = '-';

    return inputBoxAscii;
}