/* Copyright 2025 muzkr
 * https://github.com/muzkr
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

#ifndef DRIVER_PY25Q16_H
#define DRIVER_PY25Q16_H

#include <stdint.h>
#include <stdbool.h>

void PY25Q16_Init();
void PY25Q16_ReadBuffer(uint32_t Address, void *pBuffer, uint32_t Size);
#if defined(ENABLE_FEAT_F4HWN_EXT_FLASH_RW) || defined(ENABLE_FEAT_F4HWN_MULTIBOOT)
void PY25Q16_ReadBufferPhysical(uint32_t Address, void *pBuffer, uint32_t Size);
#endif
void PY25Q16_WriteBuffer(uint32_t Address, const void *pBuffer, uint32_t Size, bool Append);
void PY25Q16_SectorErase(uint32_t Address);
void PY25Q16_InvalidateCache(void);
/* Write-back cache: commit the pending sector now / idle commit from the
 * main-loop 10 ms tick. Flush uses DMA, so IRQs must be enabled. */
void PY25Q16_Flush(void);
void PY25Q16_Tick10ms(void);
/* Commit pending data on the next idle tick (e.g. when leaving the menu). */
void PY25Q16_FlushSoon(void);

#ifdef ENABLE_FEAT_F4HWN_OVERLAY_APPS
/* The 4 KiB sector cache, reused as the overlay-app execution workspace: the
 * pending sector is committed and forgotten before the buffer is handed over. */
uint8_t *PY25Q16_OverlayBuffer(void);
/* Program an aligned shared-flash sector from the overlay/cache buffer. */
void PY25Q16_WriteOverlaySector(uint32_t Address);
/* Erase a sector or program erased bytes in place, by physical address: no bank
 * mapping and no sector cache, which holds the code of the running app. For the
 * app pool only, that no pending write of the cache can cover. */
void PY25Q16_SectorErasePhysical(uint32_t Address);
void PY25Q16_WriteBufferPhysical(uint32_t Address, const void *pBuffer, uint32_t Size);
#endif

#ifdef ENABLE_FEAT_F4HWN_MULTIBOOT
/* Addresses below 0x10000 are ordinary per-bank configuration. Calibration,
 * boot logo, firmware slots and multiboot state remain shared. */
#define PY25Q16_BANK_SHARED_FROM 0x00010000u
void PY25Q16_SetBankBase(uint32_t Base);
#endif

#endif
