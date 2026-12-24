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

/* The external flash for AirCopy on KLEANFW, whose firmware does not offer
 * F4HWN's raw access (flash_ctl). Resident in the root, beside every leaf.
 *
 * The firmware's own driver (App/driver/py25q16.c) sets the bus up at boot:
 * SPI2 as master at 24 MHz, the most the MCU allows, with 8-bit frames. Nothing
 * of that is changed here. Bytes are polled as in its SPI_WriteByte(); its DMA
 * is idle while the code of an app runs. Interrupts wait until the end of each
 * command, as in the multiboot's raw erase and program (mb_flash_logic.c): one
 * in the middle is known to upset the polled bus. */
#include "aircopy.h"

#define SPI2_SR     (*(volatile uint32_t *)0x40003808u)
#define SPI2_DR     (*(volatile uint8_t *)0x4000380Cu)
#define SPI_RXNE    1u
#define SPI_TXE     2u
#define GPIOA_BSRR  (*(volatile uint32_t *)0x50000018u)
#define GPIOA_BRR   (*(volatile uint32_t *)0x50000028u)
#define FLASH_CS    (1u << 3)           /* PA3, low while the chip listens */

#define CMD_PROGRAM 0x02u
#define CMD_READ    0x03u
#define CMD_STATUS  0x05u               /* bit 0: erasing or programming */
#define CMD_WRITE   0x06u               /* allows the next erase or program */
#define CMD_ERASE   0x20u               /* 4 KiB */

static uint8_t spi(uint8_t value)
{
    while (!(SPI2_SR & SPI_TXE)) {}
    SPI2_DR = value;
    while (!(SPI2_SR & SPI_RXNE)) {}
    return SPI2_DR;
}

static void command(uint8_t value)
{
    __asm volatile("cpsid i" ::: "memory");
    GPIOA_BRR = FLASH_CS;
    spi(value);
}

static void release(void)
{
    GPIOA_BSRR = FLASH_CS;
    __asm volatile("cpsie i" ::: "memory");
}

/* False if the chip is still busy after some seconds, ten times what an erase
 * may take. */
static bool ready(void)
{
    uint32_t tries = 1u << 21;
    uint8_t status;
    do {
        command(CMD_STATUS);
        status = spi(0xFFu);
        release();
    } while ((status & 1u) && --tries);
    return tries != 0u;
}

/* APP_FLASH_READ, _ERASE or _PROGRAM at a physical address, as F4HWN's
 * flash_ctl. A page is programmed at once: size bytes of it at most. */
int32_t aircopy_flash(uint8_t op, uint32_t address, void *buffer, uint16_t size)
{
    uint8_t *data = buffer;
    uint8_t code = CMD_READ;

    /* A byte left over from the firmware's last transfer would shift every one
     * read after it, unnoticed: its driver and the multiboot drain them too. */
    while (SPI2_SR & SPI_RXNE) (void)SPI2_DR;
    if (!ready()) return APP_FLASH_ERROR;
    if (op != APP_FLASH_READ) {
        /* Whatever a caller does, only the channels and settings of the bank in
         * use and the work sector can change: not the calibration, a firmware,
         * an app or the Messenger's data. */
        if (address - AC_WORK_SECTOR >= APP_FLASH_SECTOR_SIZE &&
            address - g_aircopy.bank_base >= AC_BANK_END)
            return APP_FLASH_ERROR;
        if ((address & 0xFFu) + size > 0x100u) return APP_FLASH_ERROR;
        code = op == APP_FLASH_ERASE ? CMD_ERASE : CMD_PROGRAM;
        command(CMD_WRITE);
        release();
    }
    command(code);
    for (int8_t shift = 16; shift >= 0; shift -= 8) spi((uint8_t)(address >> shift));
    while (size--) {
        const uint8_t in = spi(op == APP_FLASH_READ ? 0xFFu : *data);
        if (op == APP_FLASH_READ) *data = in;
        data++;
    }
    release();
    return ready() ? APP_FLASH_OK : APP_FLASH_ERROR;
}
