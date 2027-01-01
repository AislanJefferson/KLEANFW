/* Copyright 2026 Armel F4HWN
 * https://github.com/armel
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

#include "apps/app_overlay.h"
#include "apps/app_menu.h"
#include "apps/app_config_proxy.h"
#include "apps/aprs_profile.h"

#ifdef ENABLE_FEAT_F4HWN_OVERLAY_APPS

#include <string.h>
#include <stddef.h>   /* offsetof */
#include "py32f0xx.h"

#include "driver/bk4819.h"
#include "driver/bk4819-regs.h"
#ifdef ENABLE_FMRADIO
#include "driver/bk1080.h"
#include "app/fm.h"
#endif
#include "driver/keyboard.h"
#include "driver/mb_flash.h"
#include "driver/py25q16.h"
#include "driver/st7565.h"
#include "driver/systick.h"
#include "driver/system.h"
#include "driver/backlight.h"
#ifdef ENABLE_FEAT_F4HWN_K5VIEWER
#include "k5viewer.h"
#endif
#include "app/app.h"
#include "app/chFrScanner.h"
#include "app/common.h"
#include "app/scanner.h"
#include "app/text_input.h"
#ifdef ENABLE_MESSENGER
#include "app/messenger_store.h"
#endif
#include "ui/helper.h"
#include "ui/main.h"
#include "ui/status.h"
#include "ui/ui.h"
#include "board.h"
#include "audio.h"
#include "dcs.h"
#include "functions.h"
#include "frequencies.h"
#include "radio.h"
#include "scheduler.h"
#include "helper/battery.h"
#include "settings.h"
#include "misc.h"   /* dBmCorrTable */
#ifdef ENABLE_FEAT_F4HWN_OVERLAY_INFO
#include "version.h"
#endif
#ifdef ENABLE_USB
#define APP_SERIAL 1
#include "app/uart.h"
#include "driver/vcp.h"
#endif

_Static_assert(sizeof(app_header_t) == 64u && _Alignof(app_header_t) == 4u,
               "app_header_t must stay 64 bytes with word alignment");
_Static_assert(offsetof(app_header_t, magic) == 0u &&
               offsetof(app_header_t, hdr_version) == 4u &&
               offsetof(app_header_t, abi_major) == 6u &&
               offsetof(app_header_t, api_min) == 7u &&
               offsetof(app_header_t, code_size) == 8u &&
               offsetof(app_header_t, code_crc32) == 12u &&
               offsetof(app_header_t, entry_off) == 16u &&
               offsetof(app_header_t, flags) == 18u &&
               offsetof(app_header_t, name) == 20u &&
               offsetof(app_header_t, version) == 36u &&
               offsetof(app_header_t, link_vma) == 52u &&
               offsetof(app_header_t, required_caps) == 56u &&
               offsetof(app_header_t, asset_size) == 60u &&
               offsetof(app_header_t, asset_crc) == 62u,
               "FAP1 field offsets must match existing apps and host tools");
_Static_assert(sizeof(app_api_t) <= UINT16_MAX, "app_api_t size field overflow");
_Static_assert(APP_ASSET_OFFSET + APP_ASSET_MAX == APP_CODE_OFFSET,
               "assets must end where the code sector starts");
_Static_assert(APP_ASSET_MAX <= APP_OVERLAY_MAX,
               "assets are CRC-checked through the overlay buffer");
_Static_assert(APP_SCREEN_SAVE_LEN == sizeof(gStatusLine) + sizeof(gFrameBuffer),
               "the saved screen is the status line plus the frame buffer");
/* The pool: its low region (the former fixed slots), then a free gap with the
 * place of F4HWN's APRS RX log, then its high region up to F4HWN's firmware
 * assets; the Sonic 4K reserve follows those. Every slot's header page is in
 * the low region. */
_Static_assert(APP_POOL_LOW_BASE == MB_STATE_B_BASE + APP_SECTOR_SIZE,
               "the pool starts right after the multiboot markers");
_Static_assert(APP_POOL_LOW_BASE + APP_POOL_LOW_PAGES * APP_SECTOR_SIZE + APP_APRS_LOG_SIZE <=
               APP_POOL_HIGH_BASE,
               "the pool's low region overlaps the APRS RX log or its high region");
_Static_assert(APP_POOL_HIGH_TOP <= 0x001DE000u,
               "the app pool overlaps the Sonic 4K reserve");
_Static_assert(APP_POOL_PAGES == APP_POOL_LOW_PAGES + APP_POOL_HIGH_PAGES &&
               APP_SLOT_COUNT <= APP_POOL_LOW_PAGES,
               "slots are header pages of the low region");
_Static_assert(APP_CODE_OFFSET == APP_SECTOR_SIZE && APP_OVERLAY_MAX == APP_SECTOR_SIZE,
               "the code starts at logical sector 1; plain code fills one sector");
_Static_assert(sizeof(app_map_t) == 4u + 2u * APP_MAP_MAX &&
               offsetof(app_map_t, count) == 2u && offsetof(app_map_t, page) == 4u &&
               APP_ORDER_OFFSET + 1u <= APP_MAP_OFFSET &&
               APP_MAP_OFFSET + sizeof(app_map_t) <= APP_ASSET_OFFSET &&
               (APP_MAP_OFFSET & 3u) == 0u,
               "the page map lies between the order byte and the assets");
_Static_assert(APP_MAP_MAX <= 0xFFu && APP_POOL_PAGES <= 0xFFFFu &&
               APP_LOG_SECTORS_MAX == APP_FLAG_LOG_MASK >> APP_FLAG_LOG_SHIFT,
               "map counts are bytes, pages 16-bit, the log field holds the maximum");
_Static_assert(sizeof(app_leaf_dir_t) == 20u && sizeof(app_leaf_t) == 12u &&
               offsetof(app_leaf_dir_t, root_off) == 8u &&
               offsetof(app_leaf_dir_t, win_off) == 12u &&
               offsetof(app_leaf_dir_t, count) == 16u &&
               offsetof(app_leaf_t, crc32) == 8u && APP_LEAF_MAX < APP_LEAF_NONE,
               "FLV2 layout must match pack_app.py");

enum {
    APP_AVAILABLE_CAPS = APP_CAP_CFG_PROXY
                       | APP_CAP_GOGU_TEXT
                       | APP_CAP_GOGU_EXT2
#ifdef ENABLE_FMRADIO
                       | APP_CAP_FM
#endif
#ifdef ENABLE_FEAT_F4HWN_OVERLAY_BEAM
                       | APP_CAP_BEAM2
#endif
#ifdef ENABLE_FEAT_F4HWN_OVERLAY_INFO
                       | APP_CAP_SYSINFO
#endif
#ifdef APP_SERIAL
                       | APP_CAP_SERIAL
#endif
};

/* The end of .bss and the top of the stack (Core/py32f071xb.ld). */
extern uint8_t _ebss;
extern uint8_t _estack;

/* Keep the small zero-initialized state together so callbacks can address it
 * from one base, the bytes first: only the first 32 are in reach of a one-word
 * byte access. The nonzero RNG seed stays separate to keep this in .bss. */
static struct {
    uint8_t run_slot;
    uint8_t cfg_len;       /* staged length; 0 = nothing to commit */
    uint8_t cfg_target;    /* slot of the config proxy's target, 0xFF = none */
    uint8_t cfg_proxy_len;
    bool cfg_proxy;
    bool allow_screen_saver;
    bool screen_saver_wake;
    bool gogu_ext_allowed;
    uint8_t pending_kind;  /* staged for the radio: 0 = nothing, 1 = BEAM, 2 = memory */
    uint8_t asset_sector;  /* logical sector of the running app's first asset sector */
    /* Paged app (API level 5): the leaf in the window (APP_LEAF_NONE: none
     * usable), and below what app_leaf_open() checked at launch. leaf_count 0:
     * not a paged app. */
    uint8_t leaf_cur;
    uint8_t leaf_count;
    uint8_t log_sectors;   /* log sectors past the running app's asset sectors */
    uint8_t launch_shortcut;
    uint8_t slot_revision;
    uint8_t saved_rx_vfo;
    /* Hand-off mailbox (RAM only): the slot to launch next, plus one (0 =
     * none); the message, its length and the sender's slot; whether the
     * running app was launched by a hand-off it has not read yet. */
    uint8_t handoff_next;
    uint8_t handoff_from;
    uint8_t handoff_len;   /* never above APP_HANDOFF_MAX */
    bool handoff_unread;
#ifdef ENABLE_FMRADIO
    bool fm_dirty;
    bool fm_names_erase;
    bool fm_name_pending;
    bool fm_suspended;
    bool fm_rx_filter;
    bool fm_host_active;
    bool fm_saved_dual_watch_active;
    uint8_t fm_resume_ticks;
    uint8_t fm_tune_guard_ticks;
    uint8_t fm_name_channel;
#endif
#ifdef APP_SERIAL
    uint8_t serial_evt;
    uint8_t serial_enum;
    bool serial_used;
#endif
    uint16_t loaded_entry_off;
    uint16_t asset_size;
    uint16_t leaf_win_off;
    uint16_t leaf_win_size;
    uint16_t cfg_target_offset;
    uint16_t pending_channel;
    uint32_t leaf_code_size;
    uint32_t cfg_target_magic;
#ifdef APP_SERIAL
    uint32_t serial_read_total;
#endif
    VFO_Info_t *saved_rx;
    VFO_Info_t *saved_tx;
    VFO_Info_t *saved_current;
#ifdef ENABLE_FMRADIO
    char fm_name[16];
#endif
    bool my_call_pending;
    char my_call_buf[APP_MY_CALL_MAX + 1u];
    uint8_t handoff_buf[APP_HANDOFF_MAX];
    uint8_t cfg_buf[APP_CONFIG_PROXY_MAX];
} app_state;

/* A staged official API-4 memory selection returns the Apps menu to MAIN. */
bool gAppVfoExit;

static const gogu_api_t gogu_api;
static TEXT_INPUT_Editor_t app_text_editor;

static void app_set_text_editor_cursor(uint8_t cursor)
{
    UI_GOGU_TextEditorCursor = cursor;
}

static uint16_t app_text_editor_service(char *text, uint8_t max_len, uint8_t key, uint8_t action)
{
    if (action == APP_TEXT_START)
        TEXT_INPUT_Start(&app_text_editor, text, max_len);
    else if (action == APP_TEXT_SHORT)
        TEXT_INPUT_HandleKey(&app_text_editor, (KEY_Code_t)key);
    else if (action == APP_TEXT_LONG)
        TEXT_INPUT_HandleLongKey(&app_text_editor, (KEY_Code_t)key);
    else if (action == APP_TEXT_TICK_50MS)
        for (uint8_t i = 0u; i < 5u; i++) TEXT_INPUT_Tick(&app_text_editor);
    return (uint16_t)(TEXT_INPUT_GetDisplayCursor(&app_text_editor) |
                      ((uint16_t)app_text_editor.mode << 8));
}
extern uint64_t __aeabi_idivmod(int32_t n, int32_t d);
extern uint64_t __aeabi_uidivmod(uint32_t n, uint32_t d);


/* ---- ABI wrappers: the few resident calls that are not a direct signature match ---- */

static void app_backlight_on(void)
{
    APP_ModalScreenSaverExit();
    BACKLIGHT_TurnOn();
}

static void app_backlight_update(void)
{
    APP_ModalBacklightTick(app_state.allow_screen_saver);
}

static uint8_t app_get_key(void)
{
#ifdef ENABLE_FEAT_F4HWN_K5VIEWER
    /* Overlay apps run synchronously outside APP_Update(). Keep serial key
     * injection alive while an app owns the foreground loop. */
    K5VIEWER_ParseInput();
#endif
    const KEY_Code_t key = KEYBOARD_GetKey();

    if (app_state.screen_saver_wake) {
        if (key == KEY_INVALID)
            app_state.screen_saver_wake = false;
        return APP_KEY_INVALID;
    }

    if (!APP_IsScreenSaverDisplayed()) {
        if (key != KEY_INVALID)
            BACKLIGHT_TurnOn();   /* re-arm BLTime on activity, mirrors ProcessKey():
                                     overlay apps bypass the resident key handler, so
                                     the saver would otherwise fire mid-use. */
        return (uint8_t)key;
    }

    if (key == KEY_INVALID)
        return APP_KEY_SAVER;

    app_backlight_on();
    if (key == KEY_PTT)
        return APP_KEY_PTT;

    app_state.screen_saver_wake = true;
    return APP_KEY_WAKE;
}

#ifdef ENABLE_FEAT_F4HWN_K5VIEWER
static void app_blit_full(void)
{
    ST7565_BlitFullScreen();
    /* The normal loop mirrors completed frames after drawing. Overlay apps
     * bypass that loop, so publish the frame from this ABI wrapper. */
    K5VIEWER_Update(false);
}
#endif

static void app_viewer_update(void)
{
#ifdef ENABLE_FEAT_F4HWN_K5VIEWER
    K5VIEWER_Update(false);
#endif
}

static int8_t  app_nav_dir(uint8_t key)
{
    int8_t direction;

    if (key == KEY_UP)
        direction = 1;
    else if (key == KEY_DOWN)
        direction = -1;
    else
        return 0;

    return gEeprom.SET_NAV ? direction : -direction;
}

#ifdef ENABLE_FEAT_F4HWN_OVERLAY_INFO
extern uint8_t _eflash_used;

#define APP_STACK_WATERMARK 0xA5A5A5A5u

static uintptr_t app_stack_watermark_end;

/* Called as the first operation in main(), after startup has initialized RAM.
 * Stop at the live MSP so the reset/main frames above it are never touched. */
__attribute__((noinline))
void APP_StackWatermarkInit(void)
{
    uintptr_t p = (uintptr_t)&_ebss;
    const uintptr_t sp = __get_MSP();

    while (p < sp) {
        *(volatile uint32_t *)p = APP_STACK_WATERMARK;
        p += sizeof(uint32_t);
    }

    /* Bound later scans to bytes that were actually initialized. Active reset
     * and main frames above this address may coincidentally contain the marker. */
    app_stack_watermark_end = sp;
}

static uint32_t app_stack_free_now(void)
{
    const uintptr_t bottom = (uintptr_t)&_ebss;
    const uintptr_t sp = __get_MSP();
    return sp > bottom ? (uint32_t)(sp - bottom) : 0u;
}

static uint32_t app_stack_free_min(void)
{
    const uintptr_t bottom = (uintptr_t)&_ebss;
    uintptr_t p = bottom;
    const uintptr_t end = app_stack_watermark_end;

    if (end < bottom || end > (uintptr_t)&_estack)
        return 0u;

    while (p < end && *(const volatile uint32_t *)p == APP_STACK_WATERMARK)
        p += sizeof(uint32_t);

    return (uint32_t)(p - bottom);
}

/* The F Lock byte has F4HWN's numbers for the apps: PMR446 reads it to decide
 * whether 446 MHz is allowed, and would take KLEANFW's STOCK (11) for F4HWN's
 * default plan, which allows it. GB is the plan inside STOCK: 144-148 and
 * 430-440 MHz. */
static void app_storage_read(uint32_t address, void *buffer, uint32_t size)
{
    static const uint8_t plan[F_LOCK_LEN] = {
        [F_LOCK_STOCK] = 4u,                /* F_LOCK_GB            */
        [F_LOCK_FRS]   = 8u,                /* F_LOCK_GMRS_FRS_MURS */
        [F_LOCK_ALL]   = F_LOCK_STORED_ALL,
        [F_LOCK_NONE]  = F_LOCK_STORED_NONE,
    };
    const uint32_t at = 0x00A150u - address;

    PY25Q16_ReadBuffer(address, buffer, size);
    if (at < size)
        ((uint8_t *)buffer)[at] = plan[gSetting_F_LOCK];
}
#endif
static void    app_led(bool on)        { BK4819_ToggleGpioOut(BK4819_GPIO6_PIN2_GREEN, on); }

static void app_play_tone(uint16_t tone, uint16_t ms)
{
    BK4819_PrepareToPlayTone(true);
    AUDIO_AudioPathOn();
    BK4819_PlayToneRaw(tone, ms);
    AUDIO_AudioPathOff();
}

/* ---- channels in the ABI's form (app_beam_channel_t) ----
 * Wire<->VFO fields that are a plain one-byte copy in BOTH directions.  Fields
 * that differ in width (frequency, offset, band) or are enum-typed on the VFO
 * side (modulation, code types, PTT-id) are excluded: enums are int-sized here
 * (no -fshort-enums), so a byte copy would truncate them.  Those stay as the
 * explicit width-converting assignments below.  Driving the byte fields from one
 * table collapses two near-identical copy blocks into a single shared loop. */
#ifdef ENABLE_DTMF_CALLING
#define APP_BEAM_BYTE_FIELDS_DTMF(F) F(dtmf_decoding_enable, DTMF_DECODING_ENABLE)
#else
#define APP_BEAM_BYTE_FIELDS_DTMF(F)
#endif
#define APP_BEAM_BYTE_FIELDS(F)                                 \
    F(rx_code,             freq_config_RX.Code)                 \
    F(tx_code,             freq_config_TX.Code)                 \
    F(tx_offset_direction, TX_OFFSET_FREQUENCY_DIRECTION)       \
    F(busy_channel_lock,   BUSY_CHANNEL_LOCK)                   \
    F(output_power,        OUTPUT_POWER)                        \
    F(channel_bandwidth,   CHANNEL_BANDWIDTH)                   \
    F(scanlist,            SCANLIST_PARTICIPATION)              \
    F(compander,           Compander)                          \
    APP_BEAM_BYTE_FIELDS_DTMF(F)

typedef struct { uint8_t wire_off, vfo_off; } app_beam_byte_map_t;

#define APP_BEAM_MAP_ROW(w, v) { offsetof(app_beam_channel_t, w), offsetof(VFO_Info_t, v) },
static const app_beam_byte_map_t app_beam_byte_map[] = {
    APP_BEAM_BYTE_FIELDS(APP_BEAM_MAP_ROW)
};
#undef APP_BEAM_MAP_ROW

/* Widening either side of a mapped field must fail to compile here rather than
 * silently truncate through the byte copy. */
#define APP_BEAM_MAP_CHECK(w, v)                                    \
    _Static_assert(sizeof(((app_beam_channel_t *)0)->w) == 1u, #w); \
    _Static_assert(sizeof(((VFO_Info_t *)0)->v) == 1u, #v);
APP_BEAM_BYTE_FIELDS(APP_BEAM_MAP_CHECK)
#undef APP_BEAM_MAP_CHECK

_Static_assert(sizeof(VFO_Info_t) <= 256u && sizeof(app_beam_channel_t) <= 256u,
               "app_beam_byte_map offsets must fit in uint8_t");

/* Copy every mapped byte field in one direction (to_vfo = save, else export). */
static void app_beam_copy_bytes(app_beam_channel_t *wire, VFO_Info_t *vfo, bool to_vfo)
{
    for (unsigned i = 0; i < sizeof(app_beam_byte_map) / sizeof(app_beam_byte_map[0]); i++) {
        uint8_t *w = (uint8_t *)wire + app_beam_byte_map[i].wire_off;
        uint8_t *v = (uint8_t *)vfo  + app_beam_byte_map[i].vfo_off;
        if (to_vfo) *v = *w;
        else        *w = *v;
    }
}

/* A VFO as the ABI describes a channel, its name aside. The scrambler type is
 * left at 0, as on F4HWN: the apps have no use for it. tx_lock is F4HWN's: 1
 * holds the channel to the F Lock plan, 0 lets it transmit outside. KLEANFW
 * holds every channel to the plan, and its own TXLock, which stops all
 * transmissions, has no equal there. */
static void app_channel_export(app_beam_channel_t *out, VFO_Info_t *vfo)
{
    memset(out, 0, sizeof(*out));
    app_beam_copy_bytes(out, vfo, false);              /* plain one-byte fields */
    out->rx_frequency        = vfo->freq_config_RX.Frequency;
    out->tx_offset_frequency = vfo->TX_OFFSET_FREQUENCY;
    out->rx_codetype         = vfo->freq_config_RX.CodeType;
    out->tx_codetype         = vfo->freq_config_TX.CodeType;
    out->modulation          = vfo->Modulation;
    out->frequency_reverse   = vfo->FrequencyReverse;
    out->dtmf_ptt_id_mode    = vfo->DTMF_PTT_ID_TX_MODE;
    out->step_setting        = vfo->STEP_SETTING;
    out->band                = vfo->Band;
    out->tx_lock             = 1u;
}

/* The VFO of an app that tunes a frequency of its own. */
static VFO_Info_t app_radio_vfo;

#ifdef ENABLE_FEAT_F4HWN_OVERLAY_BEAM
/* ---- optional BEAM radio/channel bridge -----------------------------------
 * The modal app owns the packet format, CRC, UI, state machine and the FSK
 * modem (plain BK4819 register sequences through bk_read/bk_write).  Resident
 * code only tunes the fixed channel and translates the stable ABI channel
 * structure, the parts which depend on VFO_Info_t. */
#define app_beam_vfo app_radio_vfo
static app_beam_channel_t app_beam_pending;

static void app_beam_prepare(void)
{
    const uint16_t channel = FREQ_CHANNEL_FIRST + BAND6_400MHz;
    RADIO_InitInfo(&app_beam_vfo, channel, DEFAULT_FREQ);
    app_beam_vfo.CHANNEL_BANDWIDTH = BANDWIDTH_NARROW;
    app_beam_vfo.OUTPUT_POWER = OUTPUT_POWER_LOW1;
    RADIO_ConfigureSquelchAndOutputPower(&app_beam_vfo);

    gRxVfo = &app_beam_vfo;
    gTxVfo = &app_beam_vfo;
    gCurrentVfo = &app_beam_vfo;
    RADIO_SetupRegisters(true);
}

static void app_beam_get(app_beam_channel_t *out)
{
    if (out == NULL)
        return;
    VFO_Info_t *vfo = app_state.saved_tx;      /* the selected channel, C or D included */
    app_channel_export(out, vfo);
    if (IS_MR_CHANNEL(vfo->CHANNEL_SAVE))
        SETTINGS_FetchChannelName(out->name, vfo->CHANNEL_SAVE);
    else
        memcpy(out->name, vfo->Name, sizeof(out->name));
}

static uint16_t app_beam_save(const app_beam_channel_t *in)
{
    if (in == NULL)
        return 0xFFFFu;

    /* Only one external-flash write can be deferred per app run.  Preserve the
       first successfully received channel if an older app tries to queue more. */
    if (app_state.pending_kind)
        return 0xFFFFu;

    uint16_t channel = MR_CHANNEL_FIRST;
    while (IS_MR_CHANNEL(channel) && RADIO_CheckValidChannel(channel, false, 0))
        channel++;
    if (!IS_MR_CHANNEL(channel))
        return 0xFFFFu;

    /* External flash cannot be written while the overlay executes from its
       sector-cache RAM.  Keep the pointer-free payload separate from the radio
       VFO: app_beam_prepare() may reuse that VFO before the app returns. */
    memcpy(&app_beam_pending, in, sizeof(app_beam_pending));
    app_state.pending_channel = channel;
    app_state.pending_kind = 1u;
    return channel;
}

/* vfo_stage: the same staging as beam_save, aimed at the current VFO (its
 * frequency channel) instead of the first free memory. */
static bool app_vfo_stage(const app_beam_channel_t *in)
{
    if (in == NULL || app_state.pending_kind)
        return false;
    if (RX_freq_check(in->rx_frequency))       /* the radio's RX range, as the keypad */
        return false;
    memcpy(&app_beam_pending, in, sizeof(app_beam_pending));
    app_state.pending_channel = FREQ_CHANNEL_FIRST + FREQUENCY_GetBand(in->rx_frequency);
    app_state.pending_kind = 1u;
    gAppVfoExit = true;
    return true;
}

/* Called only after the overlay has returned and its code no longer executes
 * from the PY25Q16 sector cache. */
static void app_beam_commit(void)
{
    if (app_state.pending_kind != 1u)
        return;
    app_state.pending_kind = 0u;

    const uint16_t channel = app_state.pending_channel;

    /* The overlay has returned, so the temporary radio VFO is now free to
       become the channel-save staging object. */
    RADIO_InitInfo(&app_beam_vfo, channel, app_beam_pending.rx_frequency);
    app_beam_copy_bytes(&app_beam_pending, &app_beam_vfo, true);
    app_beam_vfo.TX_OFFSET_FREQUENCY     = app_beam_pending.tx_offset_frequency;
    app_beam_vfo.freq_config_RX.CodeType = app_beam_pending.rx_codetype;
    app_beam_vfo.freq_config_TX.CodeType = app_beam_pending.tx_codetype;
    app_beam_vfo.Modulation              = app_beam_pending.modulation;
    app_beam_vfo.FrequencyReverse        = app_beam_pending.frequency_reverse;
    app_beam_vfo.DTMF_PTT_ID_TX_MODE     = app_beam_pending.dtmf_ptt_id_mode;
    app_beam_vfo.STEP_SETTING = app_beam_pending.step_setting < STEP_N_ELEM
                              ? app_beam_pending.step_setting : STEP_12_5kHz;
    app_beam_vfo.StepFrequency = gStepFrequencyTable[app_beam_vfo.STEP_SETTING];
    memcpy(app_beam_vfo.Name, app_beam_pending.name, sizeof(app_beam_vfo.Name));
    app_beam_vfo.Name[sizeof(app_beam_vfo.Name) - 1u] = '\0';

    if (IS_FREQ_CHANNEL(channel)) {
        /* vfo_stage: what the ABI has no field for stays as it is in the VFO,
         * so that an app that stages the VFO it read gives the same one back. */
        const VFO_Info_t *const vfo = gTxVfo;
        app_beam_vfo.TX_LOCK         = vfo->TX_LOCK;
        app_beam_vfo.NO_FSK_TX       = vfo->NO_FSK_TX;
        app_beam_vfo.NO_ROGER        = vfo->NO_ROGER;
        app_beam_vfo.SCRAMBLING_TYPE = vfo->SCRAMBLING_TYPE;
    }

    SETTINGS_SaveChannel(channel, gEeprom.TX_VFO, &app_beam_vfo, 3);
    if (IS_MR_CHANNEL(channel)) {
#ifndef ENABLE_KEEP_MEM_NAME
        SETTINGS_SaveChannelName(channel, app_beam_vfo.Name);
#endif
        gEeprom.MrChannel[gEeprom.TX_VFO] = channel;
    } else {                              /* vfo_stage: the VFO, as a keypad entry */
        gEeprom.FreqChannel[gEeprom.TX_VFO] = channel;
        SETTINGS_SaveVfoIndices();
    }
    gEeprom.ScreenChannel[gEeprom.TX_VFO] = channel;
    RADIO_ConfigureChannel(gEeprom.TX_VFO, VFO_CONFIGURE_RELOAD);
#ifdef ENABLE_FEAT_F4HWN_FULL_WATCH
    APP_FullWatchReset();                 /* C or D on the screen gives way to A or B */
#endif
    RADIO_SelectVfos();
    RADIO_SetupRegisters(true);
    PY25Q16_InvalidateCache();
}

static void app_beam_draw(const char *status)
{
    UI_DisplayStatus();
    UI_DisplayMain();
#ifdef ENABLE_FEAT_F4HWN
    const uint8_t line = (gEeprom.DUAL_WATCH == DUAL_WATCH_OFF &&
                          gEeprom.CROSS_BAND_RX_TX == CROSS_BAND_OFF) ? 5u : 3u;
#else
    const uint8_t line = 3u;
#endif
    memset(gFrameBuffer[line], 0, LCD_WIDTH);
    /* Beam does not ask tx_state(): SENDING and SENT would not be true. */
    if (status[0] == 'S' && RADIO_IsTxBlocked(&app_beam_vfo))
        status = "TX DISABLE";
    UI_PrintStringSmallBold(status, 2, LCD_WIDTH - 1u, line);
}
#endif

/* ---- official API level 4: memory channels and scan lists ---- */
_Static_assert(APP_MR_COUNT == MR_CHANNELS_MAX &&
               APP_MR_LISTS == MR_CHANNELS_LIST &&
               APP_MR_EVERY == MR_CHANNELS_LIST + 1u,
               "overlay memory API must match the resident memory layout");

static int app_mr_read(uint16_t channel, app_mr_channel_t *out)
{
    if (!IS_MR_CHANNEL(channel))
        return APP_MR_INVALID;

    const ChannelAttributes_t *const attributes = MR_GetChannelAttributes(channel);
    if (attributes == NULL || attributes->band > BAND7_470MHz)
        return APP_MR_INVALID;

    const uint32_t frequency = SETTINGS_FetchChannelFrequency(channel);
    if (frequency == 0u || frequency == UINT32_MAX)
        return APP_MR_INVALID;

    if (out != NULL) {
        out->rx_frequency = frequency;
        SETTINGS_FetchChannelName(out->name, channel);
    }

    return attributes->scanlist <= APP_MR_EVERY ? attributes->scanlist : 0;
}

/* API level 5: the same answer, and the whole stored channel. */
static int app_mr_read_full(uint16_t channel, app_beam_channel_t *out)
{
    const int list = app_mr_read(channel, NULL);
    if (list < 0 || out == NULL)
        return list;
    const ChannelAttributes_t *const attributes = MR_GetChannelAttributes(channel);
    VFO_Info_t vfo;
    vfo.Band = attributes->band;
    vfo.SCANLIST_PARTICIPATION = (uint8_t)list;
    vfo.Compander = attributes->compander;
    RADIO_LoadChannelRecord(&vfo, channel * 16u, 0u);
    app_channel_export(out, &vfo);
    SETTINGS_FetchChannelName(out->name, channel);
    return list;
}

static int app_mr(uint8_t op, uint16_t index, void *out)
{
    if (op == APP_MR_READ)
        return app_mr_read(index, out);

    if (op == APP_MR_READ_FULL)
        return app_mr_read_full(index, out);

    if (op == APP_MR_LIST_NAME) {
        if (index < 1u || index > APP_MR_LISTS)
            return APP_MR_INVALID;
        const char *const name = gListName[index - 1u];
        uint8_t length = 0u;
        while (length < sizeof(gListName[0]) &&
               name[length] >= 32 && name[length] < 127)
            length++;
        while (length != 0u && name[length - 1u] == ' ')
            length--;
        if (out != NULL) {
            memcpy(out, name, length);
            ((char *)out)[length] = '\0';
        }
        return length;
    }

    if (op == APP_MR_STAGE) {
        if (app_state.pending_kind || app_mr_read(index, NULL) < 0)
            return APP_MR_INVALID;
        app_state.pending_channel = index;
        app_state.pending_kind = 2u;
        gAppVfoExit = true;
        return 0;
    }

    return APP_MR_INVALID;
}

static void app_mr_commit(void)
{
    if (app_state.pending_kind != 2u)
        return;
    app_state.pending_kind = 0u;
    const uint8_t vfo = gEeprom.TX_VFO;
    gEeprom.MrChannel[vfo] = app_state.pending_channel;
    gEeprom.ScreenChannel[vfo] = app_state.pending_channel;
#ifdef ENABLE_FEAT_F4HWN_RESCUE_OPS
    gRemoveOffset = false;
    gPowerHigh = false;
#endif
    RADIO_ConfigureChannel(vfo, VFO_CONFIGURE_RELOAD);
    SETTINGS_SaveVfoIndices();
    gFlagReconfigureVfos = true;
}

/* ---- radio wrappers ---- */
static int16_t  app_rssi_dbm(void)     { return BK4819_GetRSSI_dBm() + dBmCorrTable[gRxVfo->Band]; }
static uint16_t app_bk_read(uint8_t r) { return BK4819_ReadRegister((BK4819_REGISTER_t)r); }
static void     app_bk_write(uint8_t r, uint16_t v) { BK4819_WriteRegister((BK4819_REGISTER_t)r, v); }
static void     app_set_af(uint8_t m)  { BK4819_SetAF((BK4819_AF_Type_t)m); }
static void     app_audio_path(bool on){ if (on) AUDIO_AudioPathOn(); else AUDIO_AudioPathOff(); }
static void     app_prepare_tone(void) { BK4819_PrepareToPlayTone(true); }
static void     app_play_tone_raw(uint16_t hz, uint16_t ms) { BK4819_PlayToneRaw(hz, ms); }
static uint32_t app_rx_freq(void)
{
    return gRxVfo == &app_radio_vfo
        ? app_radio_vfo.freq_config_RX.Frequency
        : gRxVfo->pRX->Frequency;
}

static void app_radio_tune(uint32_t frequency)
{
    /* A private overlay RF target is sovereign for the lifetime of the app.
     * End any resident-channel RX state and cancel a pending dual-watch hop
     * before replacing the VFO pointers; otherwise a late SQL event from the
     * previously selected memory channel can briefly return to the main RX
     * screen while a decoder such as Sonde MTS01 owns the receiver. */
    if (gCurrentFunction != FUNCTION_FOREGROUND)
        FUNCTION_Select(FUNCTION_FOREGROUND);
    gDualWatchActive = false;
    gScheduleDualWatch = false;
    /* AM in 108-137 MHz, FM elsewhere. ACARS RX needs the AM demodulator. */
    RADIO_InitInfo(&app_radio_vfo,
                   FREQ_CHANNEL_FIRST + FREQUENCY_GetBand(frequency), frequency);
    app_radio_vfo.CHANNEL_BANDWIDTH = BANDWIDTH_WIDE;
    /* HIGH, as radio_tune always gave; an app that transmits at another
     * level calls the official tx_power() afterwards. */
    app_radio_vfo.OUTPUT_POWER = OUTPUT_POWER_HIGH;
    RADIO_ConfigureSquelchAndOutputPower(&app_radio_vfo);
    gRxVfo = gTxVfo = gCurrentVfo = &app_radio_vfo;
    RADIO_SetupRegisters(true);
}

/* API level 5: the few radio operations whose implementation differs
 * by radio model or owns resident cached state. Generic register access
 * remains available through bk_read/bk_write. */
static int32_t app_radio_ctl(uint8_t op, uint32_t arg, void *out)
{
    /* Spectrum's scanStepBWRegValues read through its uint8_t
     * GetBWRegValueForScan(): REG_43 gets the low byte only. */
    static const uint8_t spectrum_scan_bw[] = {
        0x58u, 0x58u, 0x58u, 0x58u, 0x58u, 0x58u, 0x58u, 0x48u,
        0x48u, 0x08u, 0x28u, 0x28u, 0x28u, 0x28u, 0x28u,
    };
    static const uint16_t spectrum_listen_bw[] = { 0x3628u, 0x7F08u, 0x4858u };

    switch (op) {
        case APP_RADIO_INFO: {
            if (out == NULL)
                return APP_RADIO_ERROR;
            app_radio_info_t *const info = (app_radio_info_t *)out;
#ifdef ENABLE_SCAN_RANGES
            info->scan_start = gScanRangeStart;
            info->scan_stop  = gScanRangeStop;
#else
            info->scan_start = 0u;
            info->scan_stop  = 0u;
#endif
            info->f_min            = frequencyBandTable[0].lower;
            info->f_max            = frequencyBandTable[BAND_N_ELEM - 1].upper;
            info->dbm_corr         = dBmCorrTable[gRxVfo->Band];
            info->modulation       = (uint8_t)gTxVfo->Modulation;
            info->modulation_count = (uint8_t)MODULATION_UKNOWN;
            info->backlight_time   = gEeprom.BACKLIGHT_TIME;
            return 0;
        }
        case APP_RADIO_RX_PATH:
            BK4819_PickRXFilterPathBasedOnFrequency(arg);
            return 0;
        case APP_RADIO_MODULATION:
            if (arg >= (uint32_t)MODULATION_UKNOWN)
                return APP_RADIO_ERROR;
            RADIO_SetModulation((ModulationMode_t)arg);
            return 0;
        case APP_RADIO_AGC:
            if (arg & ~(APP_RADIO_AGC_LISTEN_AM | APP_RADIO_AGC_DISABLE))
                return APP_RADIO_ERROR;
            RADIO_SetupAGC((arg & APP_RADIO_AGC_LISTEN_AM) != 0u,
                           (arg & APP_RADIO_AGC_DISABLE) != 0u);
            return 0;
        case APP_RADIO_FILTER: {
            const uint32_t bw = arg & APP_RADIO_FILTER_BW_MASK;
            if (bw > (uint32_t)BK4819_FILTER_BW_NARROWER ||
                (arg & ~(APP_RADIO_FILTER_BW_MASK | APP_RADIO_FILTER_WEAK)))
                return APP_RADIO_ERROR;
            BK4819_SetFilterBandwidth((BK4819_FilterBandwidth_t)bw,
                                      (arg & APP_RADIO_FILTER_WEAK) != 0u);
            return 0;
        }
        case APP_RADIO_BRIGHTNESS:
            BACKLIGHT_SetBrightness(arg ? gEeprom.BACKLIGHT_MAX : gEeprom.BACKLIGHT_MIN);
            return 0;
        case APP_RADIO_SPECTRUM_RX: {
            const uint8_t step = (uint8_t)(arg >> APP_RADIO_SPECTRUM_STEP_SHIFT);
            const uint8_t bw = (uint8_t)(arg >> APP_RADIO_SPECTRUM_BW_SHIFT);
            if (step >= ARRAY_SIZE(spectrum_scan_bw) || bw >= ARRAY_SIZE(spectrum_listen_bw) ||
                (arg & ~(APP_RADIO_SPECTRUM_ON | APP_RADIO_SPECTRUM_AGC_DISABLE |
                         (0x0Fu << APP_RADIO_SPECTRUM_STEP_SHIFT) |
                         (0x03u << APP_RADIO_SPECTRUM_BW_SHIFT))))
                return APP_RADIO_ERROR;
            /* Spectrum's ToggleRX, in its order: AGC, GPIO6, audio path,
             * AF DAC (REG_30 bit 9), AF output (REG_47 bit 8), REG_43, tail. */
            const bool on = (arg & APP_RADIO_SPECTRUM_ON) != 0u;
            RADIO_SetupAGC(false, (arg & APP_RADIO_SPECTRUM_AGC_DISABLE) != 0u);
            BK4819_ToggleGpioOut(BK4819_GPIO6_PIN2_GREEN, on);
            if (on) AUDIO_AudioPathOn(); else AUDIO_AudioPathOff();
            uint16_t reg = BK4819_ReadRegister(BK4819_REG_30);
            reg = (uint16_t)((reg & ~(1u << 9)) | (on ? 1u << 9 : 0u));
            BK4819_WriteRegister(BK4819_REG_30, reg);
            reg = BK4819_ReadRegister(BK4819_REG_47);
            reg = (uint16_t)((reg & ~(1u << 8)) | (on ? 1u << 8 : 0u));
            BK4819_WriteRegister(BK4819_REG_47, reg);
            BK4819_WriteRegister(BK4819_REG_43,
                on ? spectrum_listen_bw[bw] : spectrum_scan_bw[step]);
            if (on) BK4819_WriteRegister(BK4819_REG_3F, BK4819_REG_3F_CxCSS_TAIL);
            return 0;
        }
        case APP_RADIO_RSSI_SAMPLE: {
            if (out == NULL) return APP_RADIO_ERROR;
            uint8_t guard = 50u;
            while (guard-- && (BK4819_ReadRegister(BK4819_REG_63) & 0xFFu) >= 200u)
                SYSTICK_DelayUs(1u);
            (void)BK4819_GetRSSI();
            *(uint16_t *)out = BK4819_GetRSSI();
            return 0;
        }
        default:
            return APP_RADIO_ERROR;
    }
}

/* ---- the app pool: pages, page maps, logical offsets (app_overlay.h) ----
 * Every access to an app's storage past its header page goes through its map,
 * read from the flash a sector at a time: no RAM holds it, and the reads
 * bypass the sector cache, so they are allowed while the app runs from it. */

/* Physical address of logical sector `sector` of the app in slot, 0 when its
 * map lists no such sector. Bounds only: app_map_ok() checks the map whole at
 * launch and before an erase. */
static uint32_t app_sector_addr(uint8_t slot, uint32_t sector)
{
    const uint32_t base = APP_SLOT_BASE(slot);
    if (!sector)
        return base;
    uint8_t count;
    uint16_t page;
    PY25Q16_ReadBuffer(base + APP_MAP_OFFSET + offsetof(app_map_t, count),
                       &count, sizeof(count));
    if (count > APP_MAP_MAX || sector > count)
        return 0u;
    PY25Q16_ReadBuffer(base + APP_MAP_OFFSET + offsetof(app_map_t, page) +
                       (sector - 1u) * sizeof(page), &page, sizeof(page));
    if (page >= APP_POOL_PAGES || page == slot)
        return 0u;
    return APP_PAGE_BASE(page);
}

enum { APP_SPAN_READ, APP_SPAN_WRITE, APP_SPAN_CRC };

/* Read, write (host only: through the sector cache) or CRC len bytes of the
 * app's logical span from off, one sector at a time. For APP_SPAN_CRC, buf is
 * the uint32_t CRC to continue (MB_ExternalFlashCrc32Continue). False when a
 * sector is missing from the map (or the flash does not answer). */
static bool app_span(uint8_t slot, uint32_t off, void *buf, uint32_t len, uint8_t op)
{
    uint8_t *p = buf;
    while (len) {
        const uint32_t in = off & (APP_SECTOR_SIZE - 1u);
        uint32_t n = APP_SECTOR_SIZE - in;
        if (n > len)
            n = len;
        const uint32_t sector = app_sector_addr(slot, off / APP_SECTOR_SIZE);
        if (!sector)
            return false;
        if (op == APP_SPAN_CRC) {
            if (MB_ExternalFlashCrc32Continue(sector + in, n, (uint32_t *)buf) != MB_OK)
                return false;
        } else {
            if (op == APP_SPAN_WRITE)
                PY25Q16_WriteBuffer(sector + in, p, n, false);
            else
                PY25Q16_ReadBuffer(sector + in, p, n);
            p += n;
        }
        off += n;
        len -= n;
    }
    return true;
}

/* Sectors of code, and of assets past the header page, that a header needs. */
static uint32_t app_code_sectors(const app_header_t *h)
{
    return (h->code_size + APP_SECTOR_SIZE - 1u) / APP_SECTOR_SIZE;
}

static uint32_t app_asset_sectors(uint16_t asset_size)
{
    return asset_size > APP_ASSET_MAX
        ? (asset_size - APP_ASSET_MAX + APP_SECTOR_SIZE - 1u) / APP_SECTOR_SIZE : 0u;
}

#define APP_LOG_SECTORS(flags) (((flags) & APP_FLAG_LOG_MASK) >> APP_FLAG_LOG_SHIFT)

/* The header page of the app in slot, whole, in the overlay workspace: never
 * while an app runs from it. */
static uint8_t *app_header_page(uint8_t slot)
{
    uint8_t *const ws = PY25Q16_OverlayBuffer();
    PY25Q16_ReadBuffer(APP_SLOT_BASE(slot), ws, APP_SECTOR_SIZE);
    return ws;
}

/* Check whole the page map of the app in slot, in its header page at ws: its
 * CRC, its count, and pages in the pool, never the slot's own header page. A
 * page listed twice (a host bug) only breaks that app: its CRCs refuse it. */
static const app_map_t *app_map_ok(uint8_t slot, const uint8_t *ws)
{
    const app_map_t *const m = (const app_map_t *)(ws + APP_MAP_OFFSET);
    if (m->count > APP_MAP_MAX ||
        (uint16_t)MB_Crc32Bytes(&m->count, 2u + 2u * (uint32_t)m->count) != m->crc)
        return NULL;
    for (uint8_t i = 0; i < m->count; i++) {
        if (m->page[i] >= APP_POOL_PAGES || m->page[i] == slot)
            return NULL;
    }
    return m;
}

/* The CRC that asset_crc keeps (its low 16 bits) of the assets of the app in
 * slot: the header page's part from the page at ws, the asset sectors' from
 * the flash. */
static bool app_assets_crc(uint8_t slot, const uint8_t *ws, uint16_t *crc16)
{
    const app_header_t *const h = (const app_header_t *)ws;
    const uint32_t n = h->asset_size < APP_ASSET_MAX ? h->asset_size : APP_ASSET_MAX;
    uint32_t crc = MB_Crc32Bytes(ws + APP_ASSET_OFFSET, n);
    if (!app_span(slot, (1u + app_code_sectors(h)) * APP_SECTOR_SIZE, &crc,
                  h->asset_size - n, APP_SPAN_CRC))
        return false;
    *crc16 = (uint16_t)crc;
    return true;
}

/* Write back the header page of the app in slot, in the workspace, with its
 * assets patched there: their new CRC goes with them in the same erase. */
static void app_assets_write(uint8_t slot, uint8_t *ws)
{
    if (app_assets_crc(slot, ws, &((app_header_t *)ws)->asset_crc))
        PY25Q16_WriteOverlaySector(APP_SLOT_BASE(slot));
}

/* ---- v2 config (deferred, flash-backed) ----
 * Stored per app slot in the header sector, just after the 64-byte header. cfg_load
 * reads flash at launch (ReadBuffer bypasses the overlay cache). cfg_save only stages
 * into RAM - the app runs from the sector cache, so it cannot write flash itself; the
 * loader commits the staged bytes to flash after the app returns (RMW preserves the
 * slot header), tagged with the app's name. Updating an app erases its slot: the
 * tagged config is kept across that erase and handed back to the app of that name
 * only, so an update keeps the app's settings while another app installed in the
 * slot starts from its own defaults. */
#define APP_CFG_OFFSET  0x40u    /* config area within the header sector */
#define APP_CFG_OWNER   0x50u    /* name of the app the config belongs to */

static void app_cfg_load(uint8_t *buf, uint8_t len)
{
    if (app_state.cfg_proxy) {
        if (app_state.cfg_target < APP_SLOT_COUNT && len <= app_state.cfg_proxy_len)
            PY25Q16_ReadBuffer(APP_SLOT_BASE(app_state.cfg_target) + APP_ASSET_OFFSET +
                               app_state.cfg_target_offset, buf, len);
        else
            memset(buf, 0xFF, len);
        return;
    }
    if (len > APP_CONFIG_LOCAL_MAX)
        len = APP_CONFIG_LOCAL_MAX;
    const uint32_t base = APP_SLOT_BASE(app_state.run_slot);
    char name[APP_NAME_LEN], owner[APP_NAME_LEN];
    PY25Q16_ReadBuffer(base + offsetof(app_header_t, name), name, sizeof(name));
    PY25Q16_ReadBuffer(base + APP_CFG_OWNER, owner, sizeof(owner));
    /* This app's config, or an untagged one saved before the tag existed.
     * Another app's reads as erased flash, i.e. the app's defaults. */
    if ((uint8_t)owner[0] == 0xFFu || !memcmp(owner, name, sizeof(name)))
        PY25Q16_ReadBuffer(base + APP_CFG_OFFSET, buf, len);
    else
        memset(buf, 0xFF, len);
}
static void app_cfg_save(const uint8_t *buf, uint8_t len)
{
    if (app_state.cfg_proxy) {
        uint32_t magic;
        if (app_state.cfg_target >= APP_SLOT_COUNT || len != app_state.cfg_proxy_len ||
            len < sizeof(magic))
            return;
        memcpy(&magic, buf, sizeof(magic));
        if (magic != app_state.cfg_target_magic)
            return;
    } else if (len > APP_CONFIG_LOCAL_MAX) {
        len = APP_CONFIG_LOCAL_MAX;
    }
    memcpy(app_state.cfg_buf, buf, len);
    app_state.cfg_len = len;   /* mark dirty; the loader commits after the app returns */
}

_Static_assert(APP_CFG_OFFSET + APP_CONFIG_LOCAL_MAX <= APP_CFG_OWNER &&
               APP_CFG_OWNER + APP_NAME_LEN <= APP_ORDER_OFFSET &&
               APP_ORDER_OFFSET + 1u <= APP_ASSET_OFFSET,
               "config, owner, logical order and assets overlap");

/* Commit the config the app in slot staged: to its own config area, or to the
 * bounded target asset a validated proxy descriptor selected. */
static void app_cfg_commit(uint8_t slot)
{
    if (!app_state.cfg_len)
        return;
    if (!app_state.cfg_proxy) {
        const uint32_t base = APP_SLOT_BASE(slot);
        char owner[APP_NAME_LEN];
        PY25Q16_ReadBuffer(base + offsetof(app_header_t, name), owner, sizeof(owner));
        PY25Q16_WriteBuffer(base + APP_CFG_OFFSET, app_state.cfg_buf, app_state.cfg_len, false);
        PY25Q16_WriteBuffer(base + APP_CFG_OWNER, owner, sizeof(owner), false);
        PY25Q16_InvalidateCache();
        return;
    }
    /* app_config_proxy_resolve found the block in the target's header page, and
     * cfg_save took nothing without a target; only the host can change that
     * page, not before the app returned. The assets past the page keep their
     * bytes and only go into the new asset CRC. An unchanged block costs no
     * write. */
    uint8_t *const ws = app_header_page(app_state.cfg_target);
    uint8_t *const block = ws + APP_ASSET_OFFSET + app_state.cfg_target_offset;
    if (memcmp(block, app_state.cfg_buf, app_state.cfg_len)) {
        memcpy(block, app_state.cfg_buf, app_state.cfg_len);
        app_assets_write(app_state.cfg_target, ws);
    }
}

/* APP_FLAG_SAVE_SCREEN: the screen the app left in the display buffers replaces
 * the last APP_SCREEN_SAVE_LEN bytes of its assets. Nothing was staged: those
 * buffers are resident RAM, and the overlay the app just left is free again to
 * hold the header page while it is patched (screen, asset CRC) and written
 * back with one erase. An unchanged screen costs no write. The block must lie
 * in the header page. */
static void app_screen_save(uint8_t slot)
{
    uint8_t *const ws = app_header_page(slot);
    const app_header_t *const h = (const app_header_t *)ws;
    if (!(h->flags & APP_FLAG_SAVE_SCREEN) ||
        h->asset_size < APP_SCREEN_SAVE_LEN || h->asset_size > APP_ASSET_MAX)
        return;
    uint8_t *const screen = ws + APP_ASSET_OFFSET + h->asset_size - APP_SCREEN_SAVE_LEN;
    if (!memcmp(screen, gStatusLine, sizeof(gStatusLine)) &&
        !memcmp(screen + sizeof(gStatusLine), gFrameBuffer, sizeof(gFrameBuffer)))
        return;
    memcpy(screen, gStatusLine, sizeof(gStatusLine));
    memcpy(screen + sizeof(gStatusLine), gFrameBuffer, sizeof(gFrameBuffer));
    app_assets_write(slot, ws);
}

/* ---- API level 2: time, randomness, read-only assets ---- */
static uint32_t app_rng_state = 0x2545F491u;

static uint32_t app_ticks_ms(void)
{
    return SCHEDULER_GetTick10ms() * 10u;
}

static uint32_t app_rand32(void)
{
    uint32_t x = app_rng_state;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    app_rng_state = x;
    return x;
}

/* Fold fresh entropy into the persistent state: RSSI noise LSBs, the SysTick
 * phase of the key press that launched the app, and the 10 ms counter. */
static void app_rng_mix(void)
{
    app_rng_state ^= ((uint32_t)BK4819_ReadRegister(BK4819_REG_67) << 16) ^
                     SysTick->VAL ^ SCHEDULER_GetTick10ms();
    if (app_rng_state == 0u)
        app_rng_state = 0x2545F491u;
    app_rand32();
}

static uint16_t app_asset_read(uint16_t offset, void *buf, uint16_t len)
{
    if (offset == APP_GOGU_API_QUERY) {
        if (!app_state.gogu_ext_allowed || buf == NULL || len < sizeof(&gogu_api))
            return 0;
        const gogu_api_t *p = &gogu_api;
        memcpy(buf, &p, sizeof(p));
        return sizeof(p);
    }
    if (offset >= app_state.asset_size)
        return 0;
    if (len > app_state.asset_size - offset)
        len = app_state.asset_size - offset;
    /* The header page's part, then the asset sectors' from asset_sector on
     * (both checked at launch). */
    uint8_t *p = buf;
    uint32_t off = offset, left = len;
    if (off < APP_ASSET_MAX) {
        uint32_t n = APP_ASSET_MAX - off;
        if (n > left)
            n = left;
        PY25Q16_ReadBuffer(APP_SLOT_BASE(app_state.run_slot) + APP_ASSET_OFFSET + off, p, n);
        p += n;
        off += n;
        left -= n;
    }
    return app_span(app_state.run_slot,
                    (uint32_t)app_state.asset_sector * APP_SECTOR_SIZE + off - APP_ASSET_MAX,
                    p, left, APP_SPAN_READ) ? len : 0u;
}

/* ---- API level 5: paged apps ----
 * The window lies in the overlay, like the rest of the app: reading the code
 * area (through the app's page map) into it bypasses the sector cache, which
 * holds nothing while an app runs.
 * app_leaf_open() checked the directory at launch; each entry is bounded
 * again here, against the code area and the window. */
static bool app_leaf_load(uint8_t id)
{
    if (id >= app_state.leaf_count)
        return false;
    if (id == app_state.leaf_cur)
        return true;

    uint8_t *const win = PY25Q16_OverlayBuffer() + app_state.leaf_win_off;
    const uint32_t win_size = app_state.leaf_win_size;
    /* Called from the window: the copy would overwrite its caller. */
    const uint8_t *const ret = (const uint8_t *)__builtin_return_address(0);
    if (ret >= win && ret < win + win_size)
        return false;

    const uint8_t slot = app_state.run_slot;
    app_leaf_t leaf;
    if (!app_span(slot, APP_CODE_OFFSET + sizeof(app_leaf_dir_t) + (uint32_t)id * sizeof(leaf),
                  &leaf, sizeof(leaf), APP_SPAN_READ) ||
        leaf.size == 0u || leaf.size > win_size ||
        leaf.off > app_state.leaf_code_size ||
        leaf.size > app_state.leaf_code_size - leaf.off)
        return false;

    app_state.leaf_cur = APP_LEAF_NONE;   /* until the copy is verified */
    if (!app_span(slot, APP_CODE_OFFSET + leaf.off, win, leaf.size, APP_SPAN_READ) ||
        MB_Crc32Bytes(win, leaf.size) != leaf.crc32)
        return false;

    /* A branch past the leaf meets udf #0 (HardFault), not what the previous
     * leaf left there. win_off and win_size are even (app_leaf_open). */
    for (uint16_t *p = (uint16_t *)(win + ((leaf.size + 1u) & ~1u));
         p < (uint16_t *)(win + win_size); p++)
        *p = 0xDE00u;

    __DSB();
    __ISB();
    app_state.leaf_cur = id;
    return true;
}

/* Official F4HWN API 3 services. */
char *APP_AppendU32(char *dst, uint32_t u)
{
    char digits[10], *p = digits + sizeof(digits);
    do {
        const uint64_t qr = __aeabi_uidivmod(u, 10u);
        *--p = (char)('0' + (uint32_t)(qr >> 32));
        u = (uint32_t)qr;
    } while (u);
    while (p < digits + sizeof(digits)) *dst++ = *p++;
    return dst;
}

static char *app_append_i32(char *dst, int32_t v)
{
    uint32_t u = (uint32_t)v;
    if (v < 0) { *dst++ = '-'; u = 0u - u; }
    return APP_AppendU32(dst, u);
}

static void app_draw_frequency(uint32_t f, uint8_t x, uint8_t line)
{
    char s[16];
    const uint64_t mhz = __aeabi_uidivmod(f, 100000u);
    uint32_t rest = (uint32_t)(mhz >> 32);
    char *o = APP_AppendU32(s, (uint32_t)mhz); *o++ = '.';
    for (char *d = o + 5; d > o;) {
        const uint64_t qr = __aeabi_uidivmod(rest, 10u);
        *--d = (char)('0' + (uint32_t)(qr >> 32)); rest = (uint32_t)qr;
    }
    o[5] = '\0'; if (x > 33u) x = 33u;
    if ((uint32_t)mhz >= 1000u) { UI_PrintString(s, x, 0, line, 8); return; }
    o += 3; UI_PrintStringSmallNormal(o, (uint8_t)(x + (o - s - 1) * 13 + 3), 0, (uint8_t)(line + 1u));
    *o = '\0'; UI_DisplayFrequency(s, x, line, false);
}

static struct { uint32_t moder, rcc, dac, dhr, sqr3, smpr3; } app_afc;
static bool app_afc_open;
static void app_afc_pa4(void) { ADC1->SMPR3=(app_afc.smpr3&~(7u<<12))|(((app_afc.smpr3>>24)&7u)<<12); ADC1->SQR3=(app_afc.sqr3&~0x1fu)|4u; }
static void app_afc_battery(void) { ADC1->SQR3=app_afc.sqr3; ADC1->SMPR3=app_afc.smpr3; }
static void app_af_capture_open(void)
{
    if (app_afc_open) return;
    app_afc.moder=GPIOA->MODER; app_afc.rcc=RCC->APBENR1; app_afc.dac=DAC1->CR; app_afc.dhr=DAC1->DHR12R1; app_afc.sqr3=ADC1->SQR3; app_afc.smpr3=ADC1->SMPR3; app_afc_open=true;
    GPIOA->MODER=app_afc.moder|(3u<<8); RCC->APBENR1=app_afc.rcc|RCC_APBENR1_DACEN; DAC1->CR=(1u<<0)|(1u<<1)|(1u<<2)|(7u<<3); DAC1->DHR12R1=2048u; DAC1->SWTRIGR=1u; app_afc_pa4();
}
static uint16_t app_af_capture_sample(void) { ADC1->CR2|=ADC_CR2_SWSTART|ADC_CR2_EXTTRIG; for(uint16_t n=0;!(ADC1->SR&ADC_SR_EOC)&&n<2000u;n++){} return (uint16_t)(ADC1->DR&0xfffu); }
static void app_af_capture_close(void) { if(!app_afc_open)return; app_afc_open=false; app_afc_battery(); DAC1->CR=app_afc.dac; DAC1->DHR12R1=app_afc.dhr; RCC->APBENR1=app_afc.rcc; GPIOA->MODER=app_afc.moder; }
bool APP_AfCaptureYieldAdc(void) { if(!app_afc_open)return false; app_afc_battery(); return true; }
void APP_AfCaptureResumeAdc(void) { app_afc_pa4(); }

static uint32_t app_cycles_raw(void)
{
    uint32_t tick,val; do { tick=SCHEDULER_GetTick10ms(); val=SysTick->VAL; } while(tick!=SCHEDULER_GetTick10ms());
    if(SCB->ICSR&SCB_ICSR_PENDSTSET_Msk){val=SysTick->VAL;tick++;}
    return tick*(SysTick->LOAD+1u)+(SysTick->LOAD-val);
}
static uint32_t app_cycles_48mhz(void) { return app_cycles_raw(); }

#ifdef APP_SERIAL
#define APP_SERIAL_WRITE_CYC (48000000u / 20u)
_Static_assert(sizeof(VCP_RxBuf) == 256u, "serial ring must use byte indexes");

static void app_serial_flush(void)
{
    const uint32_t primask = __get_PRIMASK();
    __disable_irq();
    VCP_ReadIndex = (uint8_t)VCP_RxBufPointer;
    app_state.serial_read_total = cdc_acm_rx_total;
    __set_PRIMASK(primask);
}

static bool app_serial_claim(uint8_t port)
{
    if (port != APP_SERIAL_USB)
        return false;
    if (!app_state.serial_used) {
        app_state.serial_used = true;
        app_serial_flush();
        app_state.serial_enum = cdc_acm_config_count;
#ifdef ENABLE_FEAT_F4HWN_K5VIEWER
        gUART_LockK5Viewer = K5VIEWER_LOCK_HELD;
#endif
    }
    return true;
}

static uint16_t app_serial_read(uint8_t port, void *buf, uint16_t len)
{
    if (!app_serial_claim(port))
        return 0;
    const uint32_t total = cdc_acm_rx_total;
    if (total - app_state.serial_read_total >= sizeof(VCP_RxBuf)) {
        app_serial_flush();
        app_state.serial_evt |= APP_SERIAL_LOST;
    }
    const uint8_t w = (uint8_t)VCP_RxBufPointer;
    __COMPILER_BARRIER();   // the interrupt fills the ring: read the bytes after w
    uint8_t r = (uint8_t)VCP_ReadIndex;
    uint8_t *p = buf;
    uint16_t n = 0;
    while (n < len && r != w)
        p[n++] = VCP_RxBuf[r++];
    VCP_ReadIndex = r;
    app_state.serial_read_total += n;
    return n;
}

static bool app_serial_write(uint8_t port, const void *buf, uint16_t len)
{
    if (!app_serial_claim(port) || !dtr_enable)
        return false;
    if (!len)
        return true;
    if (cdc_acm_start_send(buf, len)) {
        const uint32_t t0 = app_cycles_raw();
        while (ep_tx_busy_flag)
            if (app_cycles_raw() - t0 >= APP_SERIAL_WRITE_CYC)
                goto timeout;
        return true;
    }
timeout:
    cdc_acm_cancel_send();
    app_state.serial_evt |= APP_SERIAL_TIMEOUT;
    return false;
}

static uint8_t app_serial_ctl(uint8_t port, uint32_t baud)
{
    (void)baud;
    if (!app_serial_claim(port))
        return 0;
    uint8_t st = APP_SERIAL_OK | app_state.serial_evt;
    app_state.serial_evt = 0;
    if (dtr_enable)
        st |= APP_SERIAL_HOST;
    const uint8_t count = cdc_acm_config_count;
    if (count != app_state.serial_enum) {
        app_state.serial_enum = count;
        st |= APP_SERIAL_ENUM;
    }
    return st;
}

static void app_serial_release(void)
{
    if (!app_state.serial_used)
        return;
    app_state.serial_used = false;
    app_state.serial_evt = 0;
    app_serial_flush();
#ifdef ENABLE_FEAT_F4HWN_K5VIEWER
    VCP_K5ViewerSync();
    gUART_LockK5Viewer = 0;
#endif
}
#endif

/* ---- API level 2: integer division ----
 * The run-time helpers the firmware links anyway (App/compact_div.S over
 * libgcc's unsigned division), served as they are: their {quotient, remainder}
 * register pair is declared as one 64-bit return value (low word = r0). */
extern uint64_t __aeabi_idivmod(int32_t n, int32_t d);
extern uint64_t __aeabi_uidivmod(uint32_t n, uint32_t d);

/* ---- v2 battery / backlight ---- */
static void app_draw_battery(void)
{
    char t[8];
    UI_DrawStatusBattery(gStatusLine, t);
}
static void app_battery_sample(void)
{
    BATTERY_Sample(false);
}

enum { APP_KEY_STATE_QUERY, APP_KEY_STATE_F_OFF, APP_KEY_STATE_F_TOGGLE,
       APP_KEY_STATE_LOCK_TOGGLE };
static uint8_t app_key_state(uint8_t action)
{
    if (action == APP_KEY_STATE_LOCK_TOGGLE) {
        gWasFKeyPressed = false;
        COMMON_KeypadLockToggle();
    } else if (action == APP_KEY_STATE_F_OFF) {
        gWasFKeyPressed = false;
    } else if (action == APP_KEY_STATE_F_TOGGLE && !gEeprom.KEY_LOCK) {
        gWasFKeyPressed = !gWasFKeyPressed;
    } else {
        return (gEeprom.KEY_LOCK ? 1u : 0u) | (gWasFKeyPressed ? 2u : 0u);
    }

    UI_DisplayStatus();
    ST7565_BlitStatusLine();
    return (gEeprom.KEY_LOCK ? 1u : 0u) | (gWasFKeyPressed ? 2u : 0u);
}

/* ---- v2 TX (beacon) ---- */
static uint8_t app_tx_state(void)
{
    if (RADIO_IsTxBlocked(gTxVfo)) return 1; /* TX disable */
    if (gBatteryDisplayLevel == 0) return 2;  /* battery low */
    if (gBatteryDisplayLevel > 6)  return 3;  /* voltage high */
    if (gTxVfo->Modulation != MODULATION_FM) return 1;
    return 0;
}
/* F Lock and TXLock hold whatever an app does. It should ask tx_state() first,
 * and F4HWN's Beam does not: its sequence then runs to the end as usual, with
 * the power amplifier off. */
static void app_tx_prepare(void)
{
    const uint8_t bias = gCurrentVfo->TXP_CalculatedSetting;
    if (RADIO_IsTxBlocked(gCurrentVfo))
        gCurrentVfo->TXP_CalculatedSetting = 0u;
    RADIO_PrepareTx();                      /* PA_ENABLE stays off */
    gCurrentVfo->TXP_CalculatedSetting = bias;
}
static void app_tx_set_params(void)
{
    if (RADIO_IsTxBlocked(gCurrentVfo))
        app_tx_prepare();
    else
        RADIO_SetTxParameters();
}
static void     app_tx_tone(uint16_t hz) { BK4819_TransmitTone(false, hz); }
static void     app_tx_mute(bool on)     { if (on) BK4819_EnterTxMute(); else BK4819_ExitTxMute(); }
static void     app_tx_end(void)         { BK4819_ToggleGpioOut(BK4819_GPIO1_PIN29_PA_ENABLE, false); RADIO_SetupRegisters(true); }
/* An app may tune away from its VFO between tx_prepare() and here (PMR446): the
 * frequency the chip is on is the one that counts. */
static void app_tx_carrier(bool on)
{
    if (on) {
        const uint32_t f = (uint32_t)BK4819_ReadRegister(BK4819_REG_39) << 16 |
                           BK4819_ReadRegister(BK4819_REG_38);
        on = !gCurrentVfo->TX_LOCK && !TX_freq_check(f);
    }
    BK4819_ToggleGpioOut(BK4819_GPIO1_PIN29_PA_ENABLE, on);
}
static uint32_t app_tx_freq(void)
{
    return gTxVfo == &app_radio_vfo
        ? app_radio_vfo.freq_config_TX.Frequency
        : gTxVfo->pTX->Frequency;
}

static uint8_t app_tx_power(uint8_t level)
{
    VFO_Info_t *const vfo = gTxVfo;
    const uint8_t own = vfo->OUTPUT_POWER;
    if (level <= OUTPUT_POWER_HIGH) {
        vfo->OUTPUT_POWER = level;
        RADIO_ConfigureSquelchAndOutputPower(vfo);
        vfo->OUTPUT_POWER = own;
    }
    return own;
}

static bool app_gps_position(app_gps_position_t *out)
{
    (void)out;
    /* The official API-4 slot is present and safe to call. GOGUFW does not
     * retain a live host GPS fix yet because the Fusion RAM image has only a
     * few bytes of headroom; apps therefore use their persisted fallback. */
    return false;
}

/* ---- the station callsign (MyCall) ----
 * Kept where F4HWN v8 keeps it, in the settings of the active bank. KLEANFW has
 * no menu for it: an app sets it (my_call_set), and until then it is the
 * Messenger's callsign or, as before, the first line of the boot message. */
#define APP_MY_CALL_ADDR 0x00A190u

/* Keep the callsign characters of s[0..APP_MY_CALL_MAX), up to its first NUL,
 * upper-cased and in place; NUL-pad through s[APP_MY_CALL_MAX]. */
static void app_call_clean(char *s)
{
    uint8_t n = 0;
    for (uint8_t i = 0; i < APP_MY_CALL_MAX && s[i]; i++) {
        char c = s[i];
        if (c >= 'a' && c <= 'z')
            c -= 32;
        if ((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '/')
            s[n++] = c;
    }
    memset(s + n, 0, APP_MY_CALL_MAX + 1u - n);
}

#ifdef ENABLE_MESSENGER
_Static_assert(MSG_CALLSIGN_EDIT_LEN <= APP_MY_CALL_MAX, "a Messenger callsign fits MyCall");

/* The Messenger's callsign, if it can be a station's: letters and digits, some
 * of each, and not the one every radio starts with. The main loop loaded it
 * before a key could open an app; MSG_STORE_Init() here could write the flash,
 * through the sector cache that holds the running app. */
static bool app_messenger_call(char *call)
{
    const char *const own = gMessengerConfig.callsign;
    uint8_t n = 0, kinds = 0;
    for (; n < MSG_CALLSIGN_EDIT_LEN && own[n]; n++) {
        if ((uint8_t)((own[n] | 0x20) - 'a') < 26u)
            kinds |= 1u;
        else if ((uint8_t)(own[n] - '0') < 10u)
            kinds |= 2u;
        else
            return false;
    }
    if (n < 3u || kinds != 3u || !strcmp(own, MSG_CALLSIGN_DEFAULT))
        return false;
    strcpy(call, own);
    return true;
}
#endif

/* The callsign, cut to len - 1 characters and NUL-padded to len, so an editor
 * can work in the buffer; empty when there is none. A value that my_call_set
 * staged is returned before the loader commits it. */
static void app_my_call(char *buf, uint8_t len)
{
    char call[APP_MY_CALL_MAX + 1u];
    if (app_state.my_call_pending) {
        memcpy(call, app_state.my_call_buf, sizeof(call));
    } else {
        PY25Q16_ReadBuffer(APP_MY_CALL_ADDR, call, APP_MY_CALL_MAX);
        app_call_clean(call);
        if (!call[0]) {
#ifdef ENABLE_MESSENGER
            if (!app_messenger_call(call))
#endif
                PY25Q16_ReadBuffer(SETTINGS_BOOT_MESSAGE_LINE1_ADDR, call, APP_MY_CALL_MAX);
            app_call_clean(call);
        }
    }
    uint8_t n = 0;
    while (call[n] && (uint8_t)(n + 1u) < len) {
        buf[n] = call[n];
        n++;
    }
    while (n < len)
        buf[n++] = '\0';
}

/* my_call_set: call[0..len) filtered and staged only. Writing the flash here
 * would reload the sector cache, i.e. overwrite the running app:
 * app_my_call_commit() writes it once the app has returned. */
static void app_my_call_set(const char *call, uint8_t len)
{
    char *const buf = app_state.my_call_buf;
    for (uint8_t i = 0; i < APP_MY_CALL_MAX; i++)
        buf[i] = i < len ? call[i] : '\0';
    app_call_clean(buf);
    app_state.my_call_pending = true;
}

/* After the app: write the callsign it staged, if any; one erase at most, and
 * none when it is the one stored. */
static void app_my_call_commit(void)
{
    if (!app_state.my_call_pending)
        return;
    app_state.my_call_pending = false;
    PY25Q16_WriteBuffer(APP_MY_CALL_ADDR, app_state.my_call_buf, APP_MY_CALL_MAX, false);
    PY25Q16_InvalidateCache();
}

#ifdef ENABLE_FMRADIO
/* ---- v2 broadcast FM bridge (BK1080; shared with the resident FM radio) ---- */
#if 0 /* GOGU FM is resident again; keep no FM-specific overlay ABI/state. */
typedef struct __attribute__((packed)) {
    uint32_t magic;
    uint8_t version;
    uint8_t count;
    uint8_t reserved[10];
} app_fm_names_header_t;

static void app_fm_enter(uint16_t f, uint8_t b)
{
    BK1080_Init(f, b);
    BK4819_PickRXFilterPathBasedOnFrequency(10320000);   /* FM band antenna filter */
    AUDIO_AudioPathOn();
    gEnableSpeaker = true;
}
static void app_fm_exit(void)
{
    AUDIO_AudioPathOff();
    gEnableSpeaker = false;
    BK1080_Init0();
    BK4819_PickRXFilterPathBasedOnFrequency(gRxVfo->pRX->Frequency);   /* restore RX filter */
}
static int8_t   app_fm_valid(uint16_t f, uint16_t lo) { return (int8_t)FM_CheckFrequencyLock(f, lo); }
static uint8_t app_fm_rssi_raw(void)
{
    return (uint8_t)BK1080_REG_10_GET_RSSI(BK1080_ReadRegister(BK1080_REG_10));
}

static bool app_fm_names_valid(void)
{
    app_fm_names_header_t h;
    PY25Q16_ReadBuffer(APP_FM_NAMES_ADDR, &h, sizeof(h));
    return h.magic == APP_FM_NAMES_MAGIC && h.version == 1u && h.count == APP_FM_CH_MAX;
}

static void app_fm_name_load(uint8_t channel, char *name, uint8_t len)
{
    if (!name || len == 0u) return;
    name[0] = '\0';
    if (channel >= APP_FM_CH_MAX) return;
    for (uint8_t i = 0; i < app_state.fm_name_count; i++) {
        if (app_state.fm_name_channel[i] == channel) {
            strncpy(name, app_state.fm_name[i], (size_t)(len - 1u));
            name[len - 1u] = '\0';
            return;
        }
    }
    if (app_state.fm_names_erase || !app_fm_names_valid()) return;
    const uint8_t n = len < APP_FM_NAME_LEN ? len : APP_FM_NAME_LEN;
    PY25Q16_ReadBuffer(APP_FM_NAMES_ADDR + sizeof(app_fm_names_header_t) +
                       (uint32_t)channel * APP_FM_NAME_LEN, name, n);
    if ((uint8_t)name[0] == 0xFFu) name[0] = '\0';
    name[n - 1u] = '\0';
}

static void app_fm_name_save(uint8_t channel, const char *name, uint8_t len)
{
    if (channel >= APP_FM_CH_MAX || !name) return;
    uint8_t i;
    for (i = 0; i < app_state.fm_name_count; i++)
        if (app_state.fm_name_channel[i] == channel) break;
    if (i == app_state.fm_name_count) {
        if (i >= APP_FM_CH_MAX) return;
        app_state.fm_name_channel[i] = channel;
        app_state.fm_name_count++;
    }
    memset(app_state.fm_name[i], 0, APP_FM_NAME_LEN);
    if (len >= APP_FM_NAME_LEN) len = APP_FM_NAME_LEN - 1u;
    memcpy(app_state.fm_name[i], name, len);
}

static void app_fm_names_erase(void)
{
    app_state.fm_names_erase = true;
    app_state.fm_name_count = 0u;
}

static void app_fm_names_commit(void)
{
    if (!app_state.fm_names_erase && app_state.fm_name_count == 0u) return;
    if (app_state.fm_names_erase || !app_fm_names_valid()) {
        app_fm_names_header_t h = { APP_FM_NAMES_MAGIC, 1u, APP_FM_CH_MAX, {0} };
        PY25Q16_SectorErase(APP_FM_NAMES_ADDR);
        PY25Q16_WriteBuffer(APP_FM_NAMES_ADDR, &h, sizeof(h), false);
    }
    for (uint8_t i = 0; i < app_state.fm_name_count; i++)
        PY25Q16_WriteBuffer(APP_FM_NAMES_ADDR + sizeof(app_fm_names_header_t) +
                           (uint32_t)app_state.fm_name_channel[i] * APP_FM_NAME_LEN,
                           app_state.fm_name[i], APP_FM_NAME_LEN, false);
    app_state.fm_names_erase = false;
    app_state.fm_name_count = 0u;
}
#endif

#define APP_FM_NAMES_ADDR 0x00013000u
#define APP_FM_NAMES_MAGIC 0x4747464Du
#define APP_FM_NAME_LEN 16u

typedef struct __attribute__((packed)) {
    uint32_t magic;
    uint8_t version;
    uint8_t count;
    uint8_t reserved[10];
} app_fm_names_store_t;

static bool app_fm_names_valid(void)
{
    app_fm_names_store_t h;
    PY25Q16_ReadBuffer(APP_FM_NAMES_ADDR, &h, sizeof(h));
    return h.magic == APP_FM_NAMES_MAGIC && h.version == 1u &&
           h.count == APP_FM_CH_MAX;
}

/* No name in any place, as an erase leaves them. Zeros do not count: a name
 * could not be written over them without an erase. */
static bool app_fm_names_blank(void)
{
    uint32_t name[APP_FM_NAME_LEN / sizeof(uint32_t)];
    for (uint32_t i = 0u; i < APP_FM_CH_MAX; i++) {
        PY25Q16_ReadBuffer(APP_FM_NAMES_ADDR + sizeof(app_fm_names_store_t) +
                           i * APP_FM_NAME_LEN, name, sizeof(name));
        if ((name[0] & name[1] & name[2] & name[3]) != 0xFFFFFFFFu)
            return false;
    }
    return true;
}

static uint8_t app_fm_rssi_raw(void)
{
    return (uint8_t)BK1080_REG_10_GET_RSSI(BK1080_ReadRegister(BK1080_REG_10));
}

static void app_fm_name_load(uint8_t channel, char *name, uint8_t len)
{
    if (name == NULL || len == 0u)
        return;
    name[0] = '\0';
    if (channel >= APP_FM_CH_MAX)
        return;

    const uint8_t n = len < APP_FM_NAME_LEN ? len : APP_FM_NAME_LEN;
    if (app_state.fm_name_pending && app_state.fm_name_channel == channel) {
        memcpy(name, app_state.fm_name, n);
    } else if (!app_state.fm_names_erase && app_fm_names_valid()) {
        PY25Q16_ReadBuffer(APP_FM_NAMES_ADDR + sizeof(app_fm_names_store_t) +
                           (uint32_t)channel * APP_FM_NAME_LEN, name, n);
        if ((uint8_t)name[0] == 0xFFu)
            name[0] = '\0';
    }
    name[n - 1u] = '\0';
}

static void app_fm_name_save(uint8_t channel, const char *name, uint8_t len)
{
    if (channel >= APP_FM_CH_MAX || name == NULL)
        return;
    memset(app_state.fm_name, 0, APP_FM_NAME_LEN);
    if (len >= APP_FM_NAME_LEN)
        len = APP_FM_NAME_LEN - 1u;
    memcpy(app_state.fm_name, name, len);
    app_state.fm_name_channel = channel;
    app_state.fm_name_pending = true;
}

static void app_fm_names_erase(void)
{
    app_state.fm_names_erase = true;
    app_state.fm_name_pending = false;
}

static void app_fm_names_commit(void)
{
    if (!app_state.fm_names_erase && !app_state.fm_name_pending)
        return;

    if (!app_fm_names_valid() ||
        (app_state.fm_names_erase && !app_fm_names_blank())) {
        const app_fm_names_store_t h = {
            APP_FM_NAMES_MAGIC, 1u, APP_FM_CH_MAX, {0}
        };
        PY25Q16_SectorErase(APP_FM_NAMES_ADDR);
        PY25Q16_WriteBuffer(APP_FM_NAMES_ADDR, &h, sizeof(h), false);
    }
    if (app_state.fm_name_pending)
        PY25Q16_WriteBuffer(APP_FM_NAMES_ADDR + sizeof(app_fm_names_store_t) +
                           (uint32_t)app_state.fm_name_channel * APP_FM_NAME_LEN,
                           app_state.fm_name, APP_FM_NAME_LEN, false);
    app_state.fm_names_erase = false;
    app_state.fm_name_pending = false;
}

static void app_fm_enter(uint16_t f, uint8_t b)
{
    if (!app_state.fm_host_active) {
        /* A modal FM overlay pins BK4819 to the selected VFO instead of
         * running the resident dual-watch alternator.  Expose that hold in
         * the status bar (><), exactly as the former resident FM screen did. */
        app_state.fm_saved_dual_watch_active = gDualWatchActive;
        gDualWatchActive = false;
        app_state.fm_host_active = true;
        gUpdateStatus = true;
    }
    /* BK1080 retuning can momentarily leave BK4819's squelch-open state set,
     * notably with a 439.400 MHz transceiver VFO.  The service below bounds
     * this guard to 1.5 s and releases it early once SQL is stably closed. */
    app_state.fm_tune_guard_ticks = 30u;
    BK1080_Init(f, b);
    app_state.fm_rx_filter = false;
    BK4819_PickRXFilterPathBasedOnFrequency(10320000u);
    AUDIO_AudioPathOn();
    gEnableSpeaker = true;
}

static void app_fm_exit(void)
{
    AUDIO_AudioPathOff();
    gEnableSpeaker = false;
    BK1080_Init0();
    BK4819_PickRXFilterPathBasedOnFrequency(gRxVfo->pRX->Frequency);
}

bool APP_FmOverlayActive(void)
{
    return app_state.fm_host_active;
}

static void app_fm_set_freq(uint16_t f, uint8_t b)
{
    app_state.fm_tune_guard_ticks = 30u; /* 30 x 50 ms service periods */
    BK1080_SetFrequency(f, b);
}

static int8_t app_fm_valid(uint16_t f, uint16_t lo)
{
    return (int8_t)FM_CheckFrequencyLock(f, lo);
}

static void app_fm_live_rssi(bool *enabled, bool write)
{
    if (enabled == NULL)
        return;
    if (write) {
        FM_SetLiveRssiEnabled(*enabled);
        app_state.fm_dirty = true;
    } else {
        *enabled = FM_IsLiveRssiEnabled();
    }
}

/* The filter in front of the receiver, while FM plays: of the selected channel
 * (rx), or of FM. */
static void app_fm_pick_filter(bool rx)
{
    if (app_state.fm_rx_filter == rx)
        return;
    app_state.fm_rx_filter = rx;
    BK4819_PickRXFilterPathBasedOnFrequency(rx ? gRxVfo->pRX->Frequency : 10320000u);
}

static bool app_fm_radio_service(uint16_t fm_freq, uint8_t fm_band, bool fm_scanning)
{
    /* The 500 ms slice that measures the battery does not run under an app, and
     * its icon would stay as it was when FM opened. The status line is drawn
     * again below: one reading every 32 calls, about 2 s. */
    static uint8_t battery_divider;
    if ((++battery_divider & 31u) == 0u)
        BATTERY_Sample(false);

    /* Match the resident FM priority rule: an FM band scan is sovereign, but
     * otherwise the selected transceiver channel may interrupt Broadcast FM. */
    if (fm_scanning) {
        APP_OverlayRadioService();
        app_state.fm_resume_ticks = 0u;
        app_fm_pick_filter(false);
        return false;
    }

    /* A carrier whose tone is being looked for came before the tuning. */
    if (gCurrentFunction == FUNCTION_INCOMING)
        app_state.fm_tune_guard_ticks = 0u;

    if (app_state.fm_tune_guard_ticks > 0u) {
        APP_OverlayRadioService();
        --app_state.fm_tune_guard_ticks;
        /* Preserve at least 200 ms for a delayed false SQL edge.  Afterwards
         * a closed squelch releases the guard immediately; a genuine carrier
         * is delayed by no more than the original 1.5-second safety ceiling. */
        if (!g_SquelchLost && app_state.fm_tune_guard_ticks < 26u)
            app_state.fm_tune_guard_ticks = 0u;
        return false;
    }

    APP_ModalRadioService();
    const bool incoming = gCurrentFunction == FUNCTION_INCOMING;
    if (FUNCTION_IsRx() && !incoming) {
        app_state.fm_resume_ticks = 120u; /* 20 more than the resident 5 s hold */
        bool redraw = gUpdateDisplay;
        if (!app_state.fm_suspended) {
            /* APP_StartListening() has turned FM off and the audio on. */
            app_fm_pick_filter(true);
            app_state.fm_suspended = true;
            GUI_SelectNextDisplay(DISPLAY_MAIN);
            redraw = true;
        }
        if (redraw) {
            UI_DisplayMain();
            ST7565_BlitFullScreen();
            gUpdateDisplay = false;
        }
        return true;
    }

    if (!app_state.fm_suspended) {
        /* The radio is silent while it looks for the tone of a carrier, so FM
         * goes on. The filter of the channel is in for that, and for 5 s more:
         * a weak signal comes and goes. */
        if (incoming)
            app_state.fm_resume_ticks = 100u;
        else if (app_state.fm_resume_ticks > 0u && --app_state.fm_resume_ticks == 0u)
            app_state.fm_tune_guard_ticks = 30u;
        app_fm_pick_filter(app_state.fm_resume_ticks > 0u);
        return false;
    }

    /* The last 20 are for a carrier that has just come, to find its tone. */
    if (app_state.fm_resume_ticks > (incoming ? 0u : 20u)) {
        app_state.fm_resume_ticks--;
        if (gUpdateDisplay) {
            UI_DisplayMain();
            ST7565_BlitFullScreen();
            gUpdateDisplay = false;
        }
        return true;
    }

    app_fm_enter(fm_freq, fm_band);
    app_state.fm_resume_ticks = 0u;
    app_state.fm_suspended = false;
    return false;
}

static void app_fm_state(app_fm_state_t *s, bool write)
{
    if (write) {
        gEeprom.FM_FrequencyPlaying  = s->freq_playing;
        gEeprom.FM_SelectedFrequency = s->sel_freq;
        gEeprom.FM_Band              = s->band & 3u;
        gEeprom.FM_IsMrMode          = s->is_mr ? true : false;
        gEeprom.FM_SelectedChannel   = s->sel_ch;
    } else {
        s->freq_playing = gEeprom.FM_FrequencyPlaying;
        s->sel_freq     = gEeprom.FM_SelectedFrequency;
        s->band         = gEeprom.FM_Band;
        s->is_mr        = gEeprom.FM_IsMrMode;
        s->sel_ch       = gEeprom.FM_SelectedChannel;
    }
}
#if 0
static void app_fm_live_rssi(bool *enabled, bool write)
{
    if (write) { FM_SetLiveRssiEnabled(*enabled); app_state.fm_dirty = true; }
    else *enabled = FM_IsLiveRssiEnabled();
}

static uint8_t app_fm_tiny_width(const char *s)
{
    return s ? (uint8_t)(strlen(s) * 4u) : 0u;
}

static uint8_t app_fm_big_width(const char *s)
{
    uint8_t width = 0u;
    bool started = false;
    while (s && *s) {
        const char c = *s++;
        if (!started && c == ' ') continue;
        started = true;
        width = (uint8_t)(width + (c == '.' ? 3u : 13u));
    }
    return width;
}

static uint8_t app_fm_big_x(const char *s)
{
    const uint8_t width = app_fm_big_width(s);
    return width >= 128u ? 0u : (uint8_t)((128u - width) / 2u);
}

static void app_fm_draw_scale(uint16_t freq, uint8_t band)
{
    const uint16_t lo = BK1080_GetFreqLoLimit(band);
    const uint16_t hi = BK1080_GetFreqHiLimit(band);
    const uint8_t x1 = 12u, x2 = 116u, y = 35u;
    for (uint8_t i = 0u; i <= 6u; i++) {
        const uint8_t x = (uint8_t)(x1 + ((uint16_t)(x2 - x1) * i) / 6u);
        UI_DrawLineBuffer(gFrameBuffer, x, (i == 0u || i == 6u) ? y - 4u : y - 2u,
                          x, y + 2u, true);
    }
    UI_DrawLineBuffer(gFrameBuffer, x1, y, x2, y, true);
    if (freq < lo) freq = lo;
    if (freq > hi) freq = hi;
    const uint8_t x = hi > lo
        ? (uint8_t)(x1 + ((uint32_t)(freq - lo) * (x2 - x1)) / (hi - lo)) : x1;
    UI_DrawLineBuffer(gFrameBuffer, x, y - 6u, x, y + 5u, true);
    if (x > 0u) UI_DrawLineBuffer(gFrameBuffer, x - 1u, y - 4u, x - 1u, y - 1u, true);
    if (x < 127u) UI_DrawLineBuffer(gFrameBuffer, x + 1u, y - 4u, x + 1u, y - 1u, true);
    char text[8];
    snprintf(text, sizeof(text), "%u.%u", lo / 10u, lo % 10u);
    GUI_DisplaySmallest(text, x1, 39u, false, true);
    snprintf(text, sizeof(text), "%u.%u", hi / 10u, hi % 10u);
    const uint8_t width = app_fm_tiny_width(text);
    GUI_DisplaySmallest(text, width >= x2 ? 0u : (uint8_t)(x2 - width + 2u), 39u, false, true);
}

static void app_fm_draw_gogu(const app_fm_view_t *v)
{
    char text[20] = {0}, center[20] = {0}, badge[8] = {0}, band[16] = {0};
    const bool ask_save = (v->flags & APP_FM_VIEW_ASK_SAVE) != 0u;
    const bool ask_delete = (v->flags & APP_FM_VIEW_ASK_DELETE) != 0u;

    UI_DisplayClear();
    UI_StatusClear();
    app_draw_battery();
    if (v->f_arm) GUI_DisplaySmallest("F", 72u, 0u, true, true);

    if (v->flags & APP_FM_VIEW_NAME_EDIT) {
        UI_GOGU_DrawTextEditor("CH-NAME", v->name, 15u, "SAVE",
                               v->editor_mode == 2u ? "123" :
                               ((v->flags & APP_FM_VIEW_EDITOR_UPPER) ? "ABC" : "abc"), false, "F:DEL");
        return;
    }
    if (v->flags & APP_FM_VIEW_AUTO_CONFIRM) {
        UI_GOGU_DrawHeader("AUTO SCAN", NULL);
        UI_GOGU_DrawDottedSeparator(9u);
        GUI_DisplaySmallest("SAVED CHANNELS", 36u, 17u, false, true);
        GUI_DisplaySmallest("WILL BE ERASED", 36u, 27u, false, true);
        GUI_DisplaySmallest("SURE?", 54u, 37u, false, true);
        UI_GOGU_DrawFooter("SCAN", NULL, "EXIT");
        return;
    }
    if (v->flags & APP_FM_VIEW_LIVE_EDIT) {
        UI_GOGU_DrawHeader("LIVE RSSI", NULL);
        UI_GOGU_DrawDottedSeparator(9u);
        UI_PrintString((v->flags & APP_FM_VIEW_LIVE_CHOICE) ? "ON" : "OFF", 0u, 127u, 3u, 10u);
        UI_GOGU_DrawFooter("SAVE", "UP/DN", "EXIT");
        return;
    }

    const char *label;
    if (ask_save) { strcpy(badge, "SAVE"); label = "SAVE?"; }
    else if (v->menu_mode != 0u) {
        if (v->is_mr) snprintf(badge, sizeof(badge), "CH%02u", v->sel_ch + 1u);
        else strcpy(badge, "VFO");
        label = v->menu_mode == 3u ? "LIVE RSSI" :
                v->menu_mode == 2u ? "CH-NAME" :
                v->menu_mode == 1u ? "CH-DEL?" : "SAVE?";
    } else if (ask_delete) { strcpy(badge, "DEL"); label = "DEL?"; }
    else if (v->scan_state != 0) {
        strcpy(badge, "SCAN");
        if (v->auto_scan) { snprintf(center, sizeof(center), "A-SCAN %u", v->ch_pos); label = center; }
        else label = "M-SCAN";
    } else if (v->is_mr) {
        snprintf(badge, sizeof(badge), "CH%02u", v->sel_ch + 1u);
        label = v->name[0] ? v->name : badge;
    } else { strcpy(badge, "VFO"); label = "VFO"; }

    UI_GOGU_DrawHeader("FM RADIO", badge);
    if (v->input_len != 0u) {
        if (v->is_mr || ask_save) {
            snprintf(text, sizeof(text), "CH-%u%c", v->input_digits[0],
                     v->input_len > 1u ? (char)('0' + v->input_digits[1]) : '-');
            UI_PrintString(text, 0u, 127u, 1u, 10u);
        } else {
            for (uint8_t i = 0u; i < 4u; i++) text[i + (i == 3u)] = i < v->input_len ? (char)('0' + v->input_digits[i]) : '-';
            text[3] = '.'; text[5] = '\0';
            UI_DisplayFrequency(text, app_fm_big_x(text), 1u, false);
        }
    } else if (ask_save || ask_delete) {
        snprintf(text, sizeof(text), "CH-%02u", (ask_save ? v->save_pos : v->sel_ch) + 1u);
        UI_PrintString(text, 0u, 127u, 1u, 10u);
    } else {
        snprintf(text, sizeof(text), "%u.%u", v->freq_playing / 10u, v->freq_playing % 10u);
        UI_DisplayFrequency(text, app_fm_big_x(text), 1u, false);
    }
    for (uint8_t x = 0u; x < 128u; x++) {
        const uint16_t bits = (uint16_t)gFrameBuffer[1][x] | ((uint16_t)gFrameBuffer[2][x] << 8u);
        gFrameBuffer[1][x] = (uint8_t)(bits << 4u);
        gFrameBuffer[2][x] = (uint8_t)(bits >> 4u);
        gFrameBuffer[3][x] = (uint8_t)(bits >> 12u);
    }

    if (v->is_mr || v->menu_mode || ask_save || ask_delete || (v->scan_state && v->auto_scan)) {
        UI_DrawRectangleBuffer(gFrameBuffer, 8, 29, 119, 43, true);
        UI_PrintStringSmallBold(label, 10u, 117u, 4u);
        for (uint8_t x = 10u; x <= 117u; x++) gFrameBuffer[4][x] <<= 1u;
    } else app_fm_draw_scale(v->freq_playing, v->band);

    const uint16_t lo = BK1080_GetFreqLoLimit(v->band), hi = BK1080_GetFreqHiLimit(v->band);
    snprintf(band, sizeof(band), "%u.%u-%u.%u", lo / 10u, lo % 10u, hi / 10u, hi % 10u);
    UI_GOGU_DrawDottedSeparator(UI_GOGU_TOP_SEPARATOR_Y);
    UI_GOGU_DrawFooter("MENU", band, "EXIT");
    for (uint8_t i = 0u; i < 5u; i++) {
        const uint8_t h = (uint8_t)(2u + i), x = (uint8_t)(1u + i * 4u), top = (uint8_t)(6u - h);
        if (v->rssi_level > i)
            for (uint8_t xx = x; xx <= x + 2u; xx++) UI_DrawLineBuffer(gFrameBuffer, xx, top, xx, 6u, true);
        else UI_DrawLineBuffer(gFrameBuffer, x, 6u, x + 2u, 6u, true);
    }
    if (v->flags & APP_FM_VIEW_LIVE_RSSI) GUI_DisplaySmallest("LIVE", 1u, 11u, false, true);
}
#endif

static void app_fm_commit(void) { app_state.fm_dirty = true; }
#endif

/* ---- the fixed slots of KLEANFW up to v0.4.7 ----
 * Old slot n is a header page and a code page, 2n and 2n + 1 of the pool, with
 * the config, its owner and the assets at the same offsets as today. This page
 * map is all that its app needs to be one of the pool, and it goes in bytes
 * that those firmwares leave erased and never read: no sector is erased, there
 * is nothing to lose if the power goes, and they can still run the app. */
typedef struct {
    uint16_t crc;
    uint8_t  count;
    uint8_t  reserved;
    uint16_t page;
} app_old_map_t;

_Static_assert(offsetof(app_old_map_t, count) == offsetof(app_map_t, count) &&
               offsetof(app_old_map_t, page) == offsetof(app_map_t, page) &&
               sizeof(app_old_map_t) == offsetof(app_map_t, page) + sizeof(uint16_t),
               "the map of an old slot is a page map of one page");

/* The map for the old slot whose header is this page; true when it is there. */
static bool app_old_map(uint8_t slot, app_old_map_t *want)
{
    app_old_map_t have;
    want->count    = 1u;
    want->reserved = 0u;
    want->page     = slot + 1u;
    want->crc      = (uint16_t)MB_Crc32Bytes(&want->count, 2u + 2u);
    PY25Q16_ReadBuffer(APP_SLOT_BASE(slot) + APP_MAP_OFFSET, &have, sizeof(have));
    return !memcmp(&have, want, sizeof(have));
}

/* At power-on. Only an app whose code checks out, since its pages may have
 * been reused; the menu then says what else is wrong with it, as before. The
 * header pages of old slots 48 to 63 lie past the last slot of the pool:
 * those apps are to be reinstalled. */
void APP_AdoptSlots(void)
{
    for (uint8_t slot = 0; slot < APP_SLOT_COUNT; slot += 2u) {
        app_header_t h;
        app_old_map_t map;
        uint32_t crc = 0u;
        PY25Q16_ReadBuffer(APP_SLOT_BASE(slot), &h, sizeof(h));
        if (h.magic == APP_MAGIC && h.hdr_version == APP_HDR_VERSION_SLOTS &&
            !app_old_map(slot, &map) &&
            (h.flags & APP_FLAG_COMMITTED) && h.asset_size <= APP_ASSET_MAX &&
            h.code_size >= 2u && h.code_size <= APP_OVERLAY_MAX &&
            MB_ExternalFlashCrc32Continue(APP_PAGE_BASE(slot + 1u), h.code_size, &crc) == MB_OK &&
            crc == h.code_crc32)
            PY25Q16_WriteBuffer(APP_SLOT_BASE(slot) + APP_MAP_OFFSET, &map, sizeof(map), false);
    }
    PY25Q16_InvalidateCache();
}

uint8_t APP_SlotInfo(uint8_t slot, app_header_t *out_header)
{
    if (slot >= APP_SLOT_COUNT)
        return APP_ERR_SLOT;
    /* Slot info returns the raw header even when its magic is invalid. A
     * header of the fixed slots without its map is no app: its pages are
     * free. With it, it is shown as what it is now, an app of the pool: a host
     * takes any other version for free pages (install_app.py) and would write
     * over the app. */
    PY25Q16_ReadBuffer(APP_SLOT_BASE(slot), out_header, sizeof(*out_header));
    app_old_map_t map;
    if (out_header->hdr_version == APP_HDR_VERSION_SLOTS && app_old_map(slot, &map))
        out_header->hdr_version = APP_HDR_VERSION;
    return out_header->magic == APP_MAGIC && out_header->hdr_version == APP_HDR_VERSION
        ? APP_OK : APP_ERR_MAGIC;
}

/* Internal callers discard the header on failure, so read directly into their
 * aligned object without another 64-byte stack object and copy. The page map
 * is checked at launch (app_map_ok): the scans that list, resolve or shortcut
 * apps only read the 64-byte header. */
static uint8_t app_read_validated_header(uint8_t slot, app_header_t *h)
{
    const uint8_t rc = APP_SlotInfo(slot, h);
    if (rc != APP_OK)
        return rc;
    /* A paged app runs a root of at most APP_OVERLAY_MAX bytes; its code area
     * can take the whole map (checked further by app_leaf_open at launch). */
    const bool paged = (h->flags & APP_FLAG_PAGED) != 0u;
    const uint32_t code_max = paged ? APP_MAP_MAX * APP_SECTOR_SIZE : APP_OVERLAY_MAX;
    if (h->abi_major != APP_ABI_MAJOR || h->api_min == 0u ||
        h->api_min > APP_API_LEVEL ||
        (paged && h->api_min < APP_API_LEAVES)) return APP_ERR_ABI;
    if (!(h->flags & APP_FLAG_COMMITTED))     return APP_ERR_NOT_COMMITTED;
    if (h->required_caps & ~APP_AVAILABLE_CAPS) return APP_ERR_CAP;
    /* Pre-3.3 GOGU apps used private tail fields inside app_api_t. Refuse them
     * explicitly: the official API-3 fields now occupy those offsets. */
    if (!(h->required_caps & APP_CAP_GOGU_EXT2))
        for (uint8_t i = 0; i + 5u <= APP_VERSION_LEN; i++)
            if (!memcmp(h->version + i, "-gogu", 5u)) return APP_ERR_ABI;
    if (h->code_size < 2u || h->code_size > code_max ||
        (uint32_t)h->entry_off > h->code_size - 2u ||   /* leave room for a 2-byte Thumb insn */
        (h->entry_off & 1u) != 0u ||                   /* entry must be Thumb-aligned (even) */
        app_code_sectors(h) + app_asset_sectors(h->asset_size) +
        APP_LOG_SECTORS(h->flags) > APP_MAP_MAX)
        return APP_ERR_SIZE;

    return APP_OK;
}

/* ---- API level 5: the record log ----
 * Two parts, shown as one list, newest first: the app's queue, records it
 * keeps in its own RAM (app_log_queue_t, newest first), then the log proper,
 * in the log sectors of the running app (APP_FLAG_LOG: the sectors past its
 * code and its assets, APP_LOG_SECTORS_MAX at most). FLUSH moves the queue to
 * the log, oldest first. Without a log sector the queue is all there is, and
 * FLUSH leaves it as it is.
 *
 * The log sectors make a ring, written in their order. A log sector starts
 * with its generation, programmed right after its erase: the sector with the
 * highest generation is the newest, the ones before it in the ring are older,
 * and full. Then come the records, one after the other, each in a place of
 * its own size: a start word (this power-on's tag in the upper 24 bits, the
 * bytes stored in the low byte), an end word, the bytes stored (rounded up to
 * 4). Those are the whole record, or with APP_LOG_LEN_AT, the record up to its
 * length byte and the bytes that byte counts. The start word is programmed
 * first, so the place after the last one started is always blank and the walk
 * from the first record finds every place; then the record; the end word (0)
 * last, so a record a switch-off cut short reads as lost. When the next record
 * does not fit in the newest sector, it erases the next one in the ring, which
 * becomes the newest: the records it held, the oldest, are dropped. Every
 * erase and program goes straight to the flash (the *Physical driver calls,
 * which leave the cache alone), never through the sector cache the app runs
 * from. The pool lies above the config banks, where physical and mapped
 * addresses are the same. */
#define APP_LOG_TAG_SIZE  8u
#define APP_LOG_FREE      0xFFFFFFFFu   /* an erased word */

_Static_assert(APP_LOG_REC_MAX <= 0xFFu,
               "the bytes stored must fit the start word's low byte");

typedef struct {
    uint32_t start;    /* app_log_boot's upper 24 bits | the bytes stored */
    uint32_t done;     /* 0 once the record is complete                   */
} app_log_tag_t;

/* Zeroed at each launch and OPEN: nothing open (size 0), no queue, no log. */
static struct {
    void *const *queue;    /* the app's queue (OPEN), or NULL               */
    uint8_t *queued;       /* its count, kept by the app                    */
    uint32_t cur;          /* the newest sector's address; 0: none written  */
    uint32_t gen;          /* its generation                                */
    uint16_t used;         /* its bytes used: where its next record goes    */
    uint16_t held;         /* records in the log, every sector              */
    uint16_t count[APP_LOG_SECTORS_MAX];   /* records in each log sector    */
    uint8_t  size;         /* record bytes; 0: not open                     */
    uint8_t  len_at;       /* offset of the length byte + 1; 0: whole records */
    uint8_t  first;        /* logical sector of the first log sector        */
    uint8_t  sectors;      /* log sectors: 0 (no log) to APP_LOG_SECTORS_MAX */
    uint8_t  newest;       /* the newest log sector, 0-based                */
} app_log;

/* This power-on's tag, in the upper 24 bits: a record that carries it was
 * written since, so the ticks_ms values in it count from the same origin.
 * Drawn at the first OPEN, from the generator each launch mixes with RSSI
 * noise; never 0, and bit 31 clear: a start word is never an erased word. */
static uint32_t app_log_boot;

static uint32_t app_log_queued(void)
{
    return app_log.queued ? *app_log.queued : 0u;
}

/* Address of log sector i (0-based); 0 when the map lacks it, which the map
 * check at launch rules out. */
static uint32_t app_log_sector(uint32_t i)
{
    return app_sector_addr(app_state.run_slot, app_log.first + i);
}

/* Walks the records of a sector from its first one, n at most: returns how
 * many it passed, and in *off the offset of the place past them. A start
 * word that is no record's (left by an erase a switch-off cut short) ends the
 * walk with the sector taken as full. */
static uint32_t app_log_walk(uint32_t sector, uint32_t n, uint32_t *off)
{
    uint32_t i = 0u, o = 4u;
    while (i < n && o + APP_LOG_TAG_SIZE < APP_SECTOR_SIZE) {
        uint32_t w;
        PY25Q16_ReadBuffer(sector + o, &w, sizeof(w));
        if (w == APP_LOG_FREE)
            break;
        w &= 0xFFu;
        if (!w || w > app_log.size) {
            o = APP_SECTOR_SIZE;
            break;
        }
        o += APP_LOG_TAG_SIZE + ((w + 3u) & ~3u);
        i++;
    }
    *off = o;
    return i;
}

static int32_t app_log_open(uint32_t arg, const app_log_queue_t *q)
{
    const uint32_t size = arg & 0xFFFFu;
    memset(&app_log, 0, sizeof(app_log));
    if (!size || size > APP_LOG_REC_MAX || (arg >> 16) > size)
        return APP_LOG_BAD_ARG;
    app_log.size   = (uint8_t)size;
    app_log.len_at = (uint8_t)(arg >> 16);
    if (q) {
        app_log.queue  = q->rec;
        app_log.queued = q->count;
    }
    if (!app_log_boot)
        app_log_boot = (app_rand32() >> 1) | 0x100u;

    /* The log sectors follow the code and the assets (the header and the map
     * were checked at launch). */
    if (!app_state.log_sectors)
        return APP_LOG_NO_AREA;
    app_log.first   = (uint8_t)(app_state.asset_sector +
                                app_asset_sectors(app_state.asset_size));
    app_log.sectors = app_state.log_sectors;

    /* Count the records of every sector; the newest one, the highest
     * generation, also gives the place of the next record. */
    for (uint32_t i = 0u; i < app_log.sectors; i++) {
        const uint32_t sector = app_log_sector(i);
        uint32_t gen = APP_LOG_FREE;
        if (sector)
            PY25Q16_ReadBuffer(sector, &gen, sizeof(gen));
        if (gen == APP_LOG_FREE)
            continue;
        uint32_t off;
        app_log.count[i] = (uint16_t)app_log_walk(sector, APP_SECTOR_SIZE, &off);
        app_log.held = (uint16_t)(app_log.held + app_log.count[i]);
        if (!app_log.cur || gen > app_log.gen) {
            app_log.cur    = sector;
            app_log.gen    = gen;
            app_log.newest = (uint8_t)i;
            app_log.used   = (uint16_t)off;
        }
    }
    return 0;
}

static int32_t app_log_read(uint32_t back, void *rec)
{
    const uint32_t queued = app_log_queued();
    if (back < queued) {
        memcpy(rec, app_log.queue[back], app_log.size);
        return (int32_t)app_log.size + APP_LOG_THIS_BOOT;
    }
    back -= queued;
    int32_t rc = APP_LOG_BAD_ARG;
    uint32_t len = 0u;
    if (back < app_log.held) {
        /* The newest sector's records, then back along the ring. */
        uint32_t i = app_log.newest;
        while (back >= app_log.count[i]) {
            back -= app_log.count[i];
            i = (i ? i : app_log.sectors) - 1u;
        }
        const uint32_t sector = app_log_sector(i);
        uint32_t off;
        app_log_walk(sector, app_log.count[i] - 1u - back, &off);
        app_log_tag_t tag;
        PY25Q16_ReadBuffer(sector + off, &tag, sizeof(tag));
        const uint32_t n = tag.start & 0xFFu;
        rc = APP_LOG_LOST;
        if (tag.done == 0u && n <= app_log.size) {
            len = n;
            PY25Q16_ReadBuffer(sector + off + APP_LOG_TAG_SIZE, rec, len);
            rc = (int32_t)len +
                 (((tag.start ^ app_log_boot) & ~0xFFu) ? 0 : APP_LOG_THIS_BOOT);
        }
    }
    memset((uint8_t *)rec + len, 0, app_log.size - len);
    return rc;
}

/* The queue to the log, its oldest record first. When a record does not fit
 * in the newest sector (or none was written yet), it starts the next one in
 * the ring: erased (35 ms typically, 300 ms at worst), then given the next
 * generation. */
static void app_log_flush(void)
{
    if (!app_log.sectors)
        return;
    while (app_log_queued()) {
        const uint8_t *rec = app_log.queue[*app_log.queued - 1u];
        /* The bytes stored, rounded up to 4 within the record: an app may
         * keep a mark in the byte past an empty tail. */
        uint32_t len = app_log.len_at ? app_log.len_at + rec[app_log.len_at - 1u]
                                      : app_log.size;
        len = (len + 3u) & ~3u;
        if (len > app_log.size)
            len = app_log.size;
        const uint32_t place = APP_LOG_TAG_SIZE + ((len + 3u) & ~3u);
        if (!app_log.cur || app_log.used + place > APP_SECTOR_SIZE) {
            uint32_t i = 0u;
            if (app_log.cur && app_log.newest + 1u < app_log.sectors)
                i = app_log.newest + 1u;
            const uint32_t sector = app_log_sector(i);
            if (!sector)
                return;
            app_log.held = (uint16_t)(app_log.held - app_log.count[i]);
            app_log.count[i] = 0u;
            app_log.gen++;
            PY25Q16_SectorErasePhysical(sector);
            PY25Q16_WriteBufferPhysical(sector, &app_log.gen, sizeof(app_log.gen));
            app_log.cur    = sector;
            app_log.newest = (uint8_t)i;
            app_log.used   = 4u;
        }
        const uint32_t addr = app_log.cur + app_log.used;
        const app_log_tag_t tag = { (app_log_boot & ~0xFFu) | len, 0u };
        PY25Q16_WriteBufferPhysical(addr, &tag.start, sizeof(tag.start));
        PY25Q16_WriteBufferPhysical(addr + APP_LOG_TAG_SIZE, rec, len);
        PY25Q16_WriteBufferPhysical(addr + 4u, &tag.done, sizeof(tag.done));
        app_log.count[app_log.newest]++;
        app_log.held++;
        app_log.used = (uint16_t)(app_log.used + place);
        (*app_log.queued)--;
    }
}

static void app_log_clear(void)
{
    if (app_log.queued)
        *app_log.queued = 0u;
    for (uint32_t i = 0u; i < app_log.sectors; i++) {
        const uint32_t sector = app_log_sector(i);
        if (sector)
            PY25Q16_SectorErasePhysical(sector);
        app_log.count[i] = 0u;
    }
    app_log.cur  = 0u;
    app_log.held = 0u;
}

static int32_t app_rec_log(uint8_t op, uint32_t arg, void *rec)
{
    switch (op) {
    case APP_LOG_OPEN: {
        const int32_t rc = app_log_open(arg, rec);
        if (rc < 0)
            return rc;
        break;
    }
    case APP_LOG_COUNT:
        break;
    case APP_LOG_READ:
        return app_log_read(arg, rec);
    case APP_LOG_FLUSH:
        app_log_flush();
        break;
    case APP_LOG_CLEAR:
        app_log_clear();
        break;
    default:
        return APP_LOG_BAD_ARG;
    }
    return (int32_t)(app_log_queued() + app_log.held);
}

/* Resolve the bounded cross-app configuration descriptor used by current
 * upstream APRS Edit/TX; an app may name itself. A recognized but invalid
 * descriptor stays read-only and never falls back to the editor's own config
 * sector. */
static void app_config_proxy_resolve(void)
{
    app_state.cfg_proxy = false;
    app_state.cfg_target = 0xFFu;
    if (app_state.asset_size < sizeof(app_config_proxy_t))
        return;

    app_config_proxy_t proxy;
    PY25Q16_ReadBuffer(APP_SLOT_BASE(app_state.run_slot) + APP_ASSET_OFFSET,
                       &proxy, sizeof(proxy));
    if (proxy.magic != APP_CONFIG_PROXY_MAGIC)
        return;
    app_state.cfg_proxy = true;
    /* The block lies in the target's header page, which the commit rewrites
     * with one erase. */
    if (proxy.reserved != 0u || proxy.target_len == 0u ||
        proxy.target_len > APP_CONFIG_PROXY_MAX ||
        proxy.target_offset > APP_ASSET_MAX - proxy.target_len)
        return;

    for (uint8_t slot = 0; slot < APP_SLOT_COUNT; slot++) {
        app_header_t target;
        if (app_read_validated_header(slot, &target) != APP_OK ||
            memcmp(target.name, proxy.target_name, APP_NAME_LEN) != 0 ||
            proxy.target_offset > target.asset_size ||
            proxy.target_len > target.asset_size - proxy.target_offset)
            continue;
        uint32_t magic;
        PY25Q16_ReadBuffer(APP_SLOT_BASE(slot) + APP_ASSET_OFFSET +
                           proxy.target_offset, &magic, sizeof(magic));
        if (magic != proxy.target_magic)
            continue;
        app_state.cfg_target = slot;
        app_state.cfg_target_offset = proxy.target_offset;
        app_state.cfg_target_magic = proxy.target_magic;
        app_state.cfg_proxy_len = proxy.target_len;
        return;
    }
}

/* ---- hand-off (API level 3) ----
 * handoff() only resolves the target and stages the message; the launch happens
 * in APP_LaunchOverlay once the running app has returned and its config is
 * committed, so the overlay is never overwritten under the running code. */
_Static_assert(APP_HANDOFF_MAX >= 1u && APP_HANDOFF_MAX <= UINT8_MAX,
               "hand-off lengths are uint8_t: a larger mailbox would wrap the clamp");

/* An app the loader would run: valid, and linked for this overlay address. */
static bool app_runnable(uint8_t slot, app_header_t *h)
{
    return app_read_validated_header(slot, h) == APP_OK &&
           h->link_vma == (uint32_t)PY25Q16_OverlayBuffer();
}

/* A header's NUL-padded name against a C string, like strncmp over
 * APP_NAME_LEN: never reads name past its NUL, nor past APP_NAME_LEN bytes. */
static bool app_name_is(const char field[APP_NAME_LEN], const char *name)
{
    for (uint8_t i = 0; i < APP_NAME_LEN; i++) {
        if (field[i] != name[i])
            return false;
        if (name[i] == '\0')
            return true;
    }
    return true;
}

/* The first app of this name, APP_SLOT_COUNT when there is none. */
static uint8_t app_find_named(const char *name)
{
    uint8_t slot = 0;
    for (; slot < APP_SLOT_COUNT; slot++) {
        app_header_t h;
        if (app_runnable(slot, &h) && app_name_is(h.name, name))
            break;
    }
    return slot;
}

static bool app_handoff(const char *name, const void *msg, uint8_t len)
{
    /* The last call wins: start from an empty mailbox, which a failed call
     * leaves as is.  It also drops a message this app has not read. */
    app_state.handoff_next   = 0;
    app_state.handoff_len    = 0;
    app_state.handoff_unread = false;
    const uint8_t slot = app_find_named(name);
    if (slot >= APP_SLOT_COUNT)
        return false;
    if (len > APP_HANDOFF_MAX)
        len = APP_HANDOFF_MAX;   /* bounds the copy into handoff_buf */
    if (len && msg)
        memcpy(app_state.handoff_buf, msg, len);
    app_state.handoff_len  = len;
    app_state.handoff_from = app_state.run_slot;
    app_state.handoff_next = slot + 1u;
    return true;
}

static int16_t app_handoff_read(void *buf, uint8_t max, char *from)
{
    if (!app_state.handoff_unread)
        return -1;
    app_state.handoff_unread = false;   /* read once */
    const uint8_t len = app_state.handoff_len;
    const uint8_t n = len < max ? len : max;   /* bounds the copy into the app's buf */
    if (n && buf)
        memcpy(buf, app_state.handoff_buf, n);
    if (from) {
        PY25Q16_ReadBuffer(APP_SLOT_BASE(app_state.handoff_from) +
                           offsetof(app_header_t, name), from, APP_NAME_LEN);
        from[APP_NAME_LEN] = '\0';
    }
    return len;
}

static void app_radio_tune_aprs(void)
{
    uint32_t frequency = 144800u;
    const uint8_t slot = app_find_named(APRS_TX_APP_NAME);
    if (slot < APP_SLOT_COUNT) {
        uint32_t magic, saved;
        const uint32_t base = APP_SLOT_BASE(slot) + APP_ASSET_OFFSET;
        PY25Q16_ReadBuffer(base, &magic, sizeof(magic));
        PY25Q16_ReadBuffer(base + APRS_PROFILE_FREQ_KHZ, &saved, sizeof(saved));
        if (magic == APRS_PROFILE_MAGIC && saved >= APRS_FREQ_KHZ_MIN &&
            saved <= APRS_FREQ_KHZ_MAX)
            frequency = saved;
    }
    app_radio_tune(frequency * 100u);
}

uint8_t APP_ValidateSlot(uint8_t slot, app_header_t *out_header)
{
    app_header_t h;
    const uint8_t rc = app_read_validated_header(slot, &h);
    /* Preserve the public API: a failed validation leaves out_header intact. */
    if (rc == APP_OK && out_header)
        *out_header = h;
    return rc;
}

uint8_t APP_SlotRevision(void)
{
    return app_state.slot_revision;
}

void APP_NotifySlotChanged(void)
{
    app_state.slot_revision++;
}

/* ---- App Index order ---- */

/* An installed app, compatible or not: the menu lists it, UV Studio orders it. */
static bool app_installed(uint8_t slot)
{
    app_header_t h;
    return APP_SlotInfo(slot, &h) == APP_OK && (h.flags & APP_FLAG_COMMITTED);
}

uint8_t APP_SlotOrder(uint8_t slot)
{
    uint8_t order = APP_ORDER_NONE;
    if (slot < APP_SLOT_COUNT)
        PY25Q16_ReadBuffer(APP_SLOT_BASE(slot) + APP_ORDER_OFFSET, &order, sizeof(order));
    return order < APP_SLOT_COUNT ? order : APP_ORDER_NONE;
}

/* One byte of the header page: programmed in place over the erased one of a
 * new app, which costs no erase, else with one erase of that page. */
uint8_t APP_SlotSetOrder(uint8_t slot, uint8_t order)
{
    if (slot >= APP_SLOT_COUNT)
        return APP_ERR_SLOT;
    if (order >= APP_SLOT_COUNT)
        return APP_ERR_SIZE;
    if (!app_installed(slot))
        return APP_ERR_MAGIC;
    PY25Q16_WriteBuffer(APP_SLOT_BASE(slot) + APP_ORDER_OFFSET, &order, sizeof(order), false);
    PY25Q16_InvalidateCache();
    return APP_OK;
}

void APP_ListSlots(uint8_t slots[APP_SLOT_COUNT])
{
    memset(slots, APP_ORDER_NONE, APP_SLOT_COUNT);
    for (uint8_t pass = 0; pass < 2u; pass++) {
        for (uint8_t slot = 0; slot < APP_SLOT_COUNT; slot++) {
            if (!app_installed(slot))
                continue;
            uint8_t at = APP_SlotOrder(slot);
            if (pass == 0u) {
                if (at != APP_ORDER_NONE && slots[at] == APP_ORDER_NONE)
                    slots[at] = slot;
            } else if (at == APP_ORDER_NONE || slots[at] != slot) {
                /* There are as many positions as slots: one is left. */
                for (at = 0; slots[at] != APP_ORDER_NONE; at++) {}
                slots[at] = slot;
            }
        }
    }
}

/* A freshly installed image has erased metadata, and so has every app of a
 * radio updated from the fixed slots. Give it the position the Apps menu
 * already shows it at, so that fixing it changes nothing on screen. UV Studio
 * may later rewrite all positions to reorder the list without touching any
 * app's pages. */
uint8_t APP_SlotEnsureOrder(uint8_t slot)
{
    if (APP_SlotOrder(slot) != APP_ORDER_NONE)
        return APP_OK;
    uint8_t slots[APP_SLOT_COUNT];
    APP_ListSlots(slots);
    for (uint8_t order = 0; order < APP_SLOT_COUNT; order++)
        if (slots[order] == slot)
            return APP_SlotSetOrder(slot, order);
    return APP_ERR_MAGIC;
}

/* ---- the resident keys that open an app ---- */

static uint8_t app_shortcut_id(const app_header_t *h)
{
    return (uint8_t)((h->flags & APP_FLAG_SHORTCUT_MASK) >> APP_FLAG_SHORTCUT_SHIFT);
}

/* Launch the first app installed with this shortcut ID that requires at least
 * these capabilities; APP_ERR_SLOT when there is none. */
static uint8_t app_launch_shortcut(uint8_t shortcut, uint32_t caps)
{
    for (uint8_t slot = 0; slot < APP_SLOT_COUNT; slot++) {
        app_header_t h;
        if (app_runnable(slot, &h) && app_shortcut_id(&h) == shortcut &&
            (h.required_caps & caps) == caps)
            return APP_LaunchOverlay(slot);
    }
    return APP_ERR_SLOT;
}

uint8_t APP_LaunchSearch(uint8_t mode)
{
    app_state.launch_shortcut = mode;
    const uint8_t rc = app_launch_shortcut(APP_SHORTCUT_SEARCH, APP_CAP_GOGU_EXT2);
    app_state.launch_shortcut = 0u;
    return rc;
}

#ifdef ENABLE_FMRADIO
uint8_t APP_LaunchFm(void)
{
    const uint8_t rc = app_launch_shortcut(gEeprom.FM_IsMrMode ? APP_SHORTCUT_FM_MEMORY
                                                               : APP_SHORTCUT_FM_VFO,
                                           APP_CAP_GOGU_EXT2);
    return rc == APP_ERR_SLOT ? app_launch_shortcut(APP_SHORTCUT_FM, 0u) : rc;
}
#endif

static uint8_t app_launched_by(void) { return app_state.launch_shortcut; }

/* The RAM layout, for sys_debug. There are no APRS RX buffers here, so an app's
 * stack has the same limit all the time, and no stack probe (NULL). */
static const app_debug_t app_debug = {
    .version    = APP_DEBUG_VERSION,
    .size       = sizeof(app_debug_t),
    .ram_start  = (const void *)0x20000000u,
    .static_end = &_ebss,
    .shared_end = &_ebss,
    .stack_top  = &_estack,
};

/* All services are immutable.  Keeping the table in flash avoids rebuilding a
 * roughly quarter-kilobyte automatic object on every launch and removes that
 * object from the launcher's stack frame.  Callbacks must also obey the ABI's
 * no-external-flash-write rule while entry() is running; rec_log writes without
 * the sector cache, which is what that rule is for. */
static const app_api_t app_api = {
    .abi_major        = APP_ABI_MAJOR,
    .api_level        = APP_API_LEVEL,
    .api_size         = sizeof(app_api_t),
    .fb               = gFrameBuffer,
    .display_clear    = UI_DisplayClear,
    .status_clear     = UI_StatusClear,
    .draw_line        = UI_DrawLineBuffer,
    .draw_rect        = UI_DrawRectangleBuffer,
    .print_bold       = UI_PrintStringSmallBold,
    .print_tiny       = GUI_DisplaySmallest,
#ifdef ENABLE_FEAT_F4HWN_K5VIEWER
    .blit_full        = app_blit_full,
#else
    .blit_full        = ST7565_BlitFullScreen,
#endif
    .blit_line        = ST7565_BlitLine,
    .blit_status      = ST7565_BlitStatusLine,
    .get_key          = app_get_key,
    .delay_ms         = SYSTEM_DelayMs,
    .play_tone        = app_play_tone,
    .led              = app_led,
    .print_normal     = UI_PrintStringSmallNormal,
    .print_inverse    = GUI_DisplaySmallestInverse,
    .display_freq     = UI_DisplayFrequency,
    .rssi_dbm         = app_rssi_dbm,
    .bk_read          = app_bk_read,
    .bk_write         = app_bk_write,
    .set_agc          = BK4819_SetAGC,
    .set_af           = app_set_af,
    .audio_path       = app_audio_path,
    .prepare_tone     = app_prepare_tone,
    .play_tone_raw    = app_play_tone_raw,
    .tones_off_rx     = BK4819_TurnsOffTones_TurnsOnRX,
    .rx_freq          = app_rx_freq,
    .cfg_load         = app_cfg_load,
    .cfg_save         = app_cfg_save,
    .draw_battery     = app_draw_battery,
    .battery_sample   = app_battery_sample,
    .backlight_on     = app_backlight_on,
    .backlight_update = app_backlight_update,
    .audio_scope      = UI_DisplayAudioScopeOverlay,
    .status_line      = gStatusLine,
    .tx_state         = app_tx_state,
    .tx_set_params    = app_tx_set_params,
    .tx_tone          = app_tx_tone,
    .tx_mute          = app_tx_mute,
    .tx_end           = app_tx_end,
    .tx_carrier       = app_tx_carrier,
    .tx_freq          = app_tx_freq,
    .my_call          = app_my_call,
    .print_string     = UI_PrintString,
#ifdef ENABLE_FMRADIO
    .fm_enter         = app_fm_enter,
    .fm_exit          = app_fm_exit,
    .fm_set_freq      = app_fm_set_freq,
    .fm_lo            = BK1080_GetFreqLoLimit,
    .fm_hi            = BK1080_GetFreqHiLimit,
    .fm_mute          = BK1080_Mute,
    .fm_valid         = app_fm_valid,
    .fm_channels      = gFM_Channels,
    .fm_state         = app_fm_state,
    .fm_commit        = app_fm_commit,
#endif
    .nav_dir          = app_nav_dir,
#ifdef ENABLE_FEAT_F4HWN_OVERLAY_BEAM
    .beam_prepare     = app_beam_prepare,
    /* APP_CAP_BEAM2: beam_leave, beam_send, beam_rx and beam_rx_poll stay
     * NULL, the app drives the FSK modem through bk_read/bk_write. */
    .beam_get         = app_beam_get,
    .beam_save        = app_beam_save,
    .beam_draw        = app_beam_draw,
    .vfo_stage        = app_vfo_stage,
#endif
    .ticks_ms         = app_ticks_ms,
    .rand32           = app_rand32,
    .asset_read       = app_asset_read,
    .idivmod          = __aeabi_idivmod,
    .uidivmod         = __aeabi_uidivmod,
#ifdef ENABLE_FEAT_F4HWN_OVERLAY_INFO
    .sys_edition         = Edition,
    .sys_version         = Version,
    .sys_build_date      = BuildDate,
    .sys_build_time      = BuildTime,
    .sys_build_commit    = BuildCommit,
    .sys_flash_end       = &_eflash_used,
    .sys_ram_end         = &_ebss,
    .sys_battery_voltage = &gBatteryVoltageAverage,
    .sys_battery_type    = &gEeprom.BATTERY_TYPE,
    .sys_battery_percent = BATTERY_VoltsToPercent,
    .sys_storage_read    = app_storage_read,
    .sys_stack_free_now  = app_stack_free_now,
    .sys_stack_free_min  = app_stack_free_min,
#endif
    .append_i32       = app_append_i32,
    .af_capture_open  = app_af_capture_open,
    .af_capture_sample= app_af_capture_sample,
    .af_capture_close = app_af_capture_close,
    .cycles_48mhz     = app_cycles_48mhz,
    .draw_frequency   = app_draw_frequency,
    .append_u32       = APP_AppendU32,
    .handoff          = app_handoff,
    .handoff_read     = app_handoff_read,
    .tx_prepare       = app_tx_prepare,
#ifdef APP_SERIAL
    .serial_read      = app_serial_read,
    .serial_write     = app_serial_write,
    .serial_ctl       = app_serial_ctl,
#endif
    .blit_page        = ST7565_BlitScreen,
    .lcd_feed         = ST7565_Feed,
    .viewer_update    = app_viewer_update,
    .mr               = app_mr,
    .tx_power         = app_tx_power,
    .gps_position     = app_gps_position,
    .leaf_load        = app_leaf_load,
    .radio_ctl        = app_radio_ctl,
    .rec_log          = app_rec_log,
    .sys_debug        = &app_debug,
    .my_call_set      = app_my_call_set,
};

static const gogu_api_t gogu_api = {
    .magic=APP_GOGU_API_MAGIC, .major=APP_GOGU_API_MAJOR,
    .level=APP_GOGU_API_LEVEL, .size=sizeof(gogu_api_t),
    .launch_shortcut=app_launched_by, .print_small_y=UI_GOGU_PrintSmallAtY,
    .radio_service=APP_OverlayRadioService,
    .search_default_channel=SCANNER_OverlayDefaultChannel,
    .search_channel_info=SCANNER_OverlayChannelInfo, .search_save=SCANNER_OverlaySave,
    .radio_tune=app_radio_tune, .radio_tune_aprs=app_radio_tune_aprs,
#ifdef ENABLE_FMRADIO
    .fm_rssi_raw=app_fm_rssi_raw, .fm_name_load=app_fm_name_load,
    .fm_name_save=app_fm_name_save, .fm_names_erase=app_fm_names_erase,
    .fm_live_rssi=app_fm_live_rssi, .fm_radio_service=app_fm_radio_service,
#endif
    .draw_header=UI_GOGU_DrawHeader, .draw_dotted=UI_GOGU_DrawDottedSeparator,
    .draw_footer=UI_GOGU_DrawFooter, .draw_text_editor=UI_GOGU_DrawTextEditor,
    .set_text_editor_cursor=app_set_text_editor_cursor,
    .text_editor=app_text_editor_service,
    .key_state=app_key_state,
};

/* A paged app at launch: check its whole code area in the flash, sector by
 * sector through its map, then its directory against that area and the
 * overlay; on success fill *dir with the root to load and arm leaf_load(). */
static bool app_leaf_open(uint8_t slot, const app_header_t *h, app_leaf_dir_t *dir)
{
    uint32_t crc = 0u;
    if (!app_span(slot, APP_CODE_OFFSET, dir, sizeof(*dir), APP_SPAN_READ) ||
        !app_span(slot, APP_CODE_OFFSET, &crc, h->code_size, APP_SPAN_CRC) ||
        crc != h->code_crc32 || dir->magic != APP_LEAF_MAGIC || dir->count > APP_LEAF_MAX)
        return false;

    const uint32_t table_end = sizeof(*dir) + (uint32_t)dir->count * sizeof(app_leaf_t);
    if (dir->root_off < table_end || dir->root_off > h->code_size ||
        dir->root_size < 2u || dir->root_size > h->code_size - dir->root_off ||
        (uint32_t)h->entry_off > dir->root_size - 2u ||
        dir->win_off < dir->root_size || dir->win_off > APP_OVERLAY_MAX ||
        dir->win_size > APP_OVERLAY_MAX - dir->win_off ||
        ((dir->win_off | dir->win_size) & 3u) != 0u)
        return false;

    app_state.leaf_count     = dir->count;
    app_state.leaf_win_off   = dir->win_off;
    app_state.leaf_win_size  = dir->win_size;
    app_state.leaf_code_size = h->code_size;
    return true;
}

/* Preparation and cleanup deliberately live in separate non-inlined calls.
 * This keeps their headers/proxy temporaries off the stack while app code is
 * running; unlike switching SP to RAM top, it cannot overwrite a suspended
 * caller frame. */
__attribute__((noinline))
static uint8_t app_prepare_overlay(uint8_t slot)
{
    app_header_t h;
    uint8_t rc = app_read_validated_header(slot, &h);
    if (rc != APP_OK)
        return rc;

    /* The app's absolute data references only resolve if it runs at the exact
     * VMA it was linked for. The overlay VMA varies with the firmware's RAM
     * layout (per preset/features), so the app records its link VMA and we
     * refuse a mismatch cleanly instead of jumping into misaddressed code. */
    if (h.link_vma != (uint32_t)PY25Q16_OverlayBuffer())
        return APP_ERR_VMA;

    /* The sector cache becomes the overlay. First through it goes the header
     * page: the page map must list exactly the sectors the header asks for
     * (code, assets, log), which every access through the map relies on from
     * then on, and the assets must match their CRC. A slot written by a host
     * that does not know the asset area (older UV Studio) is refused here
     * instead of handing the app unprogrammed flash. Then the code, loaded
     * straight in and verified in RAM before it is trusted; zeroing first
     * leaves the app's .bss clean. A plain app loads its whole code; a paged
     * app (API level 5) only its root, once its code area checks out. */
    uint8_t *const ws = app_header_page(slot);
    const app_map_t *const map = app_map_ok(slot, ws);
    const uint32_t code_sectors = app_code_sectors(&h);
    uint16_t asset_crc;
    bool ok = map &&
              map->count == code_sectors + app_asset_sectors(h.asset_size) +
                            APP_LOG_SECTORS(h.flags) &&
              (!h.asset_size || (app_assets_crc(slot, ws, &asset_crc) &&
                                 asset_crc == h.asset_crc));
    app_leaf_dir_t root = { .root_crc32 = h.code_crc32, .root_size = (uint16_t)h.code_size };
    app_state.leaf_count = 0u;
    app_state.leaf_cur   = APP_LEAF_NONE;
    memset(&app_log, 0, sizeof(app_log));   /* no record log until this app opens its own */
    if (ok && (h.flags & APP_FLAG_PAGED))
        ok = app_leaf_open(slot, &h, &root);
    memset(ws, 0, APP_OVERLAY_MAX);
    ok = ok && app_span(slot, APP_CODE_OFFSET + root.root_off, ws, root.root_size,
                        APP_SPAN_READ) &&
         MB_Crc32Bytes(ws, root.root_size) == root.root_crc32;
    if (!ok)
        return APP_ERR_CRC;

    /* Ensure every store to the overlay is visible before we branch into it. */
    __DSB();
    __ISB();

    app_state.run_slot     = slot;   /* for cfg_load / cfg_save / asset_read */
    app_state.asset_size   = h.asset_size;
    app_state.asset_sector = (uint8_t)(1u + code_sectors);
    app_state.log_sectors  = (uint8_t)APP_LOG_SECTORS(h.flags);
    app_state.gogu_ext_allowed = (h.required_caps & APP_CAP_GOGU_EXT2) != 0u;
    app_state.loaded_entry_off = h.entry_off;
    app_state.cfg_len      = 0;
    app_config_proxy_resolve();
    app_rng_mix();
#ifdef ENABLE_FMRADIO
    app_state.fm_dirty = false;
    app_state.fm_names_erase = false;
    app_state.fm_name_pending = false;
    app_state.fm_suspended = false;
    app_state.fm_host_active = false;
    app_state.fm_resume_ticks = 0u;
    app_state.fm_tune_guard_ticks = 0u;
#endif
    app_state.pending_kind = 0u;

    app_state.allow_screen_saver = (h.flags & APP_FLAG_SCREEN_SAVER) != 0;
    app_state.screen_saver_wake = false;
    APP_ModalScreenSaverExit();
    BACKLIGHT_TurnOn();

#ifdef ENABLE_FEAT_F4HWN_K5VIEWER
    /* The caller enters from a debounced key event, so the resident key state
     * still contains that trigger while the modal app is running. Clear it so
     * K5Viewer is allowed to mirror overlay frames immediately. */
    gKeyReading0 = KEY_INVALID;
    gKeyReading1 = KEY_INVALID;
#endif

    /* Pin RX to the user-selected VFO before the app runs. Under dual watch
     * gRxVfo is whichever VFO the receiver was parked on when F+7 was pressed,
     * so an RF app (FoxHunt, a future S-meter, ...) would measure and display a
     * VFO the user did not pick - sometimes A, sometimes B. Point RX at the
     * selected (TX) VFO and retune so rx_freq(), rssi_dbm() and the tuned
     * hardware all agree on the selected channel. gCurrentVfo follows too:
     * RADIO_SetTxParameters keys it, and dual watch may have left it on the
     * other VFO, so a TX app (APRS TX, Beacon, SSTV) would transmit there while
     * tx_freq() shows the selected one. Save all three pointers:
     * radio apps such as BEAM temporarily replace them while they run.
     *
     * Broadcast FM only needs the receiver for the calls that interrupt it.
     * Without dual watch, RX stays on the VFO that the main screen listens to:
     * in CROSS BAND, the other one. */
    app_state.saved_rx_vfo = gEeprom.RX_VFO;
    app_state.saved_rx      = gRxVfo;
    app_state.saved_tx      = gTxVfo;
    app_state.saved_current = gCurrentVfo;
    const uint8_t id = app_shortcut_id(&h);
    const bool fm = app_state.gogu_ext_allowed &&
                    (id == APP_SHORTCUT_FM_VFO || id == APP_SHORTCUT_FM_MEMORY);
    if (!fm || gEeprom.DUAL_WATCH != DUAL_WATCH_OFF) {
        gEeprom.RX_VFO = gEeprom.TX_VFO;
        gRxVfo         = gTxVfo;
    }
    gCurrentVfo    = gTxVfo;

    /* Monitor ends here. With the flag left on, the next reception would be
     * taken for Monitor, inside the app or after it, and never end. */
    gMonitor = false;

    /* CTCSS and DCS only exist in FM: Search always gets the FM receiver.
     * Nothing sets the demodulator again while an app is open. */
    const ModulationMode_t modulation = gTxVfo->Modulation;
    if (id == APP_SHORTCUT_SEARCH && app_state.gogu_ext_allowed)
        gTxVfo->Modulation = MODULATION_FM;
    RADIO_SetupRegisters(true);
    gTxVfo->Modulation = modulation;

    /* Keep Armel's official API-3 KISS TNC binary/catalog identity intact,
     * but give it the same APRS Edit/TX shared receive target as APRS RX and
     * APRS Digi. A missing/invalid profile falls back to 144.800 MHz. */
    if (app_name_is(h.name, "KISS TNC"))
        app_radio_tune_aprs();

    return APP_OK;
}

__attribute__((noinline))
static void app_finish_overlay(uint8_t slot)
{
    /* First thing after the app: nothing has drawn over its last screen yet. */
    app_screen_save(slot);

    APP_ModalScreenSaverExit();
    BACKLIGHT_TurnOn();
    app_state.allow_screen_saver = false;
    app_state.screen_saver_wake = false;
    gWasFKeyPressed = false;
    gUpdateStatus = true;

#ifdef ENABLE_FMRADIO
    if (app_state.fm_host_active) {
        gDualWatchActive = app_state.fm_saved_dual_watch_active;
        app_state.fm_host_active = false;
        gUpdateStatus = true;
    }
#endif

    /* Restore the resident RX/dual-watch tuning the app ran on top of. */
    gEeprom.RX_VFO = app_state.saved_rx_vfo;
    gRxVfo         = app_state.saved_rx;
    gTxVfo         = app_state.saved_tx;
    gCurrentVfo    = app_state.saved_current;
    RADIO_ConfigureSquelchAndOutputPower(gTxVfo);
    /* An app may leave the gain fixed and attenuated (Sig Finder does), and
     * RADIO_SetupAGC skips the setting it applied last: apply another one, so
     * that the next call writes the gain table again. */
    RADIO_SetupAGC(false, true);
    RADIO_SetupRegisters(true);
    /* app_radio_tune() cancels a pending hop and nothing asks for it again.
     * While the countdown runs (the RESPOND hold), the scheduler still will. */
    if (gDualWatchCountdown_10ms == 0)
        gScheduleDualWatch = true;

    /* The overlay held app code, not a valid config sector. */
    PY25Q16_InvalidateCache();

#ifdef ENABLE_FEAT_F4HWN_OVERLAY_BEAM
    app_beam_commit();
#endif
    app_mr_commit();
    app_my_call_commit();   /* the settings sector as well: one erase for both */

    app_cfg_commit(slot);
#ifdef ENABLE_FMRADIO
    app_fm_names_commit();
    if (app_state.fm_dirty) {
        app_state.fm_dirty = false;
        SETTINGS_SaveFM();
        PY25Q16_InvalidateCache();
    }
#endif

    /* SysTick keeps advancing the idle timer while an overlay owns the main
     * loop, but the overlay cannot service a pending power-save request.
     * Treat returning from the app as user activity so that a request which
     * expired inside the overlay cannot put the radio to sleep immediately. */
    gBatterySaveCountdown_10ms = battery_save_count_10ms;
    gSchedulePowerSave = false;
    gPowerSaveCountdownExpired = false;
}

bool APP_WaitKeyRelease(void)
{
    uint8_t stable = 0;
    uint8_t exit_left = 100;   /* polls of EXIT down before it counts as held */
    while (stable < 10u) {
        const KEY_Code_t key = KEYBOARD_Poll();
        if (!GPIO_IsPttPressed() && key == KEY_INVALID)
            stable++;
        else
            stable = 0;
        if (key == KEY_EXIT && exit_left)
            exit_left--;
        SYSTEM_DelayMs(10);
        APP_ModalBacklightTick(true);
        APP_ModalRadioService();
    }
    return !exit_left;
}

/* Hand-off guards: a chain of apps that hand off to each other for ever (a
 * bug, or two apps that each start the other) would otherwise only end with a
 * power cycle, and commit their config to flash on every hop.  A long EXIT
 * press between two apps ends it; so do APP_HANDOFF_FAST_HOPS hand-offs in a
 * row from apps that each ran less than APP_HANDOFF_FAST_10MS, faster than
 * a user reads a screen and presses a key. */
#define APP_HANDOFF_FAST_10MS 30u   /* 300 ms */
#define APP_HANDOFF_FAST_HOPS 8u

uint8_t gAppLastSlot;

/* Run the app, then each app it hands off to, in a loop (no recursion, so no
 * stack growth).  Returns the result of the last app of the chain, which
 * gAppLastSlot names: the one that ended it, or a hand-off target
 * that failed to launch.  A runaway-chain guard returns APP_CHAIN_ABORTED. */
uint8_t APP_LaunchOverlay(uint8_t slot)
{
    CHFRSCANNER_Leave(); // the app works on the VFO the scan was moving
    gAppVfoExit = false;   /* result belongs only to this top-level launch */
    app_state.handoff_unread = false;
    uint8_t fast_hops = 0;
    for (;;) {
        gAppLastSlot = slot;
        app_state.handoff_next = 0u;
        const uint32_t started = SCHEDULER_GetTick10ms();
        const uint8_t rc = app_prepare_overlay(slot);
        if (rc != APP_OK)
            return rc;
        const app_entry_t entry = (app_entry_t)(
            ((uint32_t)PY25Q16_OverlayBuffer() + app_state.loaded_entry_off) | 1u);
        entry(&app_api);
        /* A capture the app left open must not keep PA4 and the DAC. */
        app_af_capture_close();
#ifdef APP_SERIAL
        app_serial_release();
#endif
        app_finish_overlay(slot);
        if (!app_state.handoff_next)
            return APP_OK;
        /* Official hand-off (API level 3): launch the app the last one named. */
        slot = app_state.handoff_next - 1u;
        fast_hops = SCHEDULER_GetTick10ms() - started < APP_HANDOFF_FAST_10MS ? fast_hops + 1u : 0u;
        /* The key that ended the sender must not reach the target as a press:
         * CW Mem, opened with key 7, would transmit its message 7. */
        if (APP_WaitKeyRelease() || fast_hops >= APP_HANDOFF_FAST_HOPS)
            return APP_CHAIN_ABORTED;
        app_state.handoff_unread = true;   /* until read, or the target's own handoff() */
    }
}

/* The logical span of a slot, for the host: its header page and the sectors
 * its map lists (bounds checked sector by sector by app_span). */
uint8_t APP_SlotRead(uint8_t slot, uint32_t offset, void *data, uint16_t len)
{
    if (slot >= APP_SLOT_COUNT)
        return APP_ERR_SLOT;
    if (!len || offset > APP_SECTOR_SIZE * (1u + APP_MAP_MAX) - len)
        return APP_ERR_SIZE;
    return app_span(slot, offset, data, len, APP_SPAN_READ) ? APP_OK : APP_ERR_SIZE;
}

uint8_t APP_SlotErase(uint8_t slot, bool preserve_config)
{
    if (slot >= APP_SLOT_COUNT)
        return APP_ERR_SLOT;
    const uint32_t base = APP_SLOT_BASE(slot);
    /* An update erases the slot before the host rewrites it: keep the config
     * and its owner tag across the erase (an untagged config is given the
     * installed app's name), so that the same app finds its settings again.
     * The logical order is kept as well. An untagged config no valid app
     * claims is dropped: any app would read it as its own (app_cfg_load).
     * Only the header page is erased: the pages its map listed are free from
     * then on, and the next install erases the ones it takes.
     * Only this format's own bytes are kept: those of a valid app, or of a
     * header page an interrupted update left blank (its header comes last).
     * Any other page (a header of the fixed slots, their code) holds no
     * config nor order of ours, only bytes that would read as such. */
    uint8_t keep[APP_ORDER_OFFSET + 1u - APP_CFG_OFFSET];
    uint8_t *const owner = keep + (APP_CFG_OWNER - APP_CFG_OFFSET);
    app_header_t h;
    bool valid = false;
    if (preserve_config) {
        valid = app_read_validated_header(slot, &h) == APP_OK;   /* reads h first */
        for (uint32_t i = 0; !valid && preserve_config && i < sizeof(h); i++)
            if (((const uint8_t *)&h)[i] != 0xFFu)
                preserve_config = false;
    }
    if (preserve_config) {
        PY25Q16_ReadBuffer(base + APP_CFG_OFFSET, keep, sizeof(keep));
        if (*owner == 0xFFu) {
            if (valid)
                memcpy(owner, h.name, APP_NAME_LEN);
            else
                memset(keep, 0xFF, APP_CFG_OWNER - APP_CFG_OFFSET);
        }
    }
    PY25Q16_SectorErase(base);
    if (preserve_config)
        PY25Q16_WriteBuffer(base + APP_CFG_OFFSET, keep, sizeof(keep), false);
    PY25Q16_InvalidateCache();
    APP_NotifySlotChanged();
    return APP_OK;
}

/* Erase the pages the slot's map lists, once the host wrote that map and
 * before it writes the code. The host picked them free: the firmware does
 * not check them against the other apps' maps (an app the host broke is
 * refused at launch by its CRCs). */
uint8_t APP_SlotErasePages(uint8_t slot)
{
    if (slot >= APP_SLOT_COUNT)
        return APP_ERR_SLOT;
    const app_map_t *const m = app_map_ok(slot, app_header_page(slot));
    if (!m)
        return APP_ERR_SIZE;
    for (uint8_t i = 0; i < m->count; i++)
        PY25Q16_SectorErasePhysical(APP_PAGE_BASE(m->page[i]));
    return APP_OK;
}

uint8_t APP_SlotWrite(uint8_t slot, uint32_t offset, const uint8_t *data, uint32_t len)
{
    if (slot >= APP_SLOT_COUNT)
        return APP_ERR_SLOT;
    if (offset > APP_SECTOR_SIZE * (1u + APP_MAP_MAX) ||
        len > APP_SECTOR_SIZE * (1u + APP_MAP_MAX) - offset)
        return APP_ERR_SIZE;
    const bool ok = app_span(slot, offset, (void *)data, len, APP_SPAN_WRITE);
    PY25Q16_InvalidateCache();
    return ok ? APP_OK : APP_ERR_SIZE;
}

#endif /* ENABLE_FEAT_F4HWN_OVERLAY_APPS */
