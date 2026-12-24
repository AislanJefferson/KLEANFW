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

/* Which of the five settings banks of the external flash is in use. KLEANFW does
 * not tell apps (F4HWN's flash_ctl does): it is read from the marker the
 * firmware itself goes by at boot, then checked. Part of the setup leaf. */
#include "aircopy.h"

/* mb_state_t (App/driver/mb_flash.h), two copies: the valid one of the newest
 * generation counts */
#define MARK_BASE    0x100000u
#define MARK_STRIDE  0x1000u
#define MARK_FMP3    0x33504D46u        /* the bank has a byte of its own, 18 */
#define MARK_FMP2    0x32504D46u        /* one for the firmware's slot and the bank, 16 */
#define MARK_CRC_LEN 20u
#define BANKS        5u
/* The firmware's reads change one byte for apps, F Lock's (0xA150). */
#define CHECK_END    0xA140u

static uint32_t crc32(const uint8_t *p, uint8_t size)
{
    uint32_t crc = 0xFFFFFFFFu;
    while (size--) {
        crc ^= *p++;
        for (uint8_t bit = 0u; bit < 8u; bit++)
            crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1u)));
    }
    return ~crc;
}

/* Sets g_aircopy.bank_base. False, and nothing may be copied, unless the bank of
 * the marker holds exactly what the firmware reads as its own. */
bool aircopy_bank(void)
{
    union { uint32_t word[16]; uint8_t byte[64]; } here, own;
    uint32_t newest = 0u;
    uint8_t bank = BANKS;

    for (uint8_t copy = 0u; copy < 2u; copy++) {
        if (aircopy_flash(APP_FLASH_READ, MARK_BASE + copy * MARK_STRIDE, &here,
                          MARK_CRC_LEN + 4u) != APP_FLASH_OK)
            return false;
        const uint32_t magic = here.word[0], generation = here.word[1];
        if ((magic == MARK_FMP3 || magic == MARK_FMP2) &&
            crc32(here.byte, MARK_CRC_LEN) == here.word[MARK_CRC_LEN / 4u] &&
            (bank == BANKS || (int32_t)(generation - newest) > 0)) {
            newest = generation;
            bank = here.byte[magic == MARK_FMP3 ? 18u : 16u];
        }
    }
    if (bank >= BANKS) return false;
    g_aircopy.bank_base = bank ? 0xB0000u + bank * 0x10000u : 0u;

    for (uint32_t at = 0u; at < CHECK_END; at += sizeof here) {
        g_aircopy.api->sys_storage_read(at, &own, sizeof own);
        if (aircopy_flash(APP_FLASH_READ, g_aircopy.bank_base + at, &here,
                          sizeof here) != APP_FLASH_OK)
            return false;
        for (uint8_t i = 0u; i < 16u; i++)
            if (here.word[i] != own.word[i]) return false;
    }
    return true;
}
