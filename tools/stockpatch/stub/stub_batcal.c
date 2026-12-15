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

/*
 * Battery thresholds for the stock, derived from the shared calibration.
 *
 * The stock loads 12 bytes from SPI 0x10140 into cal[0..5] and compares the raw
 * ADC average with every entry: above cal[5] is level 6 (VOL HIGH, TX
 * refused), below cal[0] is level 0 (BAT LOW, TX refused). KLEANFW's BatCal
 * only moves cal[3] (the 7.60 V reading) and always stores cal[5] = 2300, so a
 * multimeter-corrected cal[3] above ~2080 makes a charged pack read as
 * overvoltage in the stock. See AUDIT.md section 16.
 *
 * patch_stock.py turns the stock's bl Read of that load into a bl to this
 * function, which does the read and rebuilds the other five thresholds from
 * cal[3] in RAM only, with the ratios documented in App/app/menu.c (BatCal)
 * and cal[5] at KLEANFW's own 8.90 V overvoltage limit. Nothing is written to
 * the SPI flash.
 *
 * This runs long after the stock's __main, when the stub's .bss is the stock's
 * RAM: it may use only its arguments and the stack.
 */

#include <stdint.h>

typedef void (*stock_read_t)(void *buf, uint32_t addr, uint32_t len);

/* stub_entry.S, filled by patch_stock.py. */
extern stock_read_t const stub_stock_spi_read;

/* Same valid range KLEANFW applies to cal[3] (App/settings.c). */
#define CAL3_MIN 1500u
#define CAL3_MAX 3500u

/* x / 760 for x <= 3500 * 890: the quotient fits in 13 bits. Long division,
 * because the stub links no division helper. */
static uint32_t div760(uint32_t x)
{
    uint32_t q = 0;
    for (int bit = 12; bit >= 0; bit--) {
        const uint32_t d = 760u << bit;
        if (x >= d) {
            x -= d;
            q |= 1u << bit;
        }
    }
    return q;
}

__attribute__((section(".text.hooks"), used))
void stub_batcal_read(uint16_t *cal, uint32_t addr, uint32_t len)
{
    stub_stock_spi_read(cal, addr, len);

    const uint32_t c3 = cal[3];
    if (c3 < CAL3_MIN || c3 > CAL3_MAX)
        return;   /* not a calibration: leave the stock's own handling */

    cal[0] = (uint16_t)div760(c3 * 520u);   /* 5.20 V, BAT LOW below */
    cal[1] = (uint16_t)div760(c3 * 689u);   /* 6.89 V */
    cal[2] = (uint16_t)div760(c3 * 724u);   /* 7.24 V */
    cal[4] = (uint16_t)div760(c3 * 771u);   /* 7.71 V */
    cal[5] = (uint16_t)div760(c3 * 890u);   /* 8.90 V, VOL HIGH above */
}
