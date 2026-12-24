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
 * Modified by AislanJefferson for KLEANFW, 2026.
 */

/* The receiver of the APRS app on KLEANFW, which has no resident APRS service
 * (aprs_ctl): F4HWN's demodulator (App/apps/aprsrx) and the direct messages and
 * automatic ACK of its firmware (App/app/aprs.c) in one code bank of the app.
 *
 * The root loads it in place of a screen while no key is down, and step()
 * listens until there is something for that screen: a key, a new frame, an ACK
 * whose turn has come, or the end of its time (aprs.listening). It never stops
 * inside a frame, except after BUSY_MAX slots or, in Messages, for a key. The
 * frames and the pending ACK are in the workspace (aprs_rx_t); the demodulator
 * starts afresh each time. */
#include "aprs_app.h"
#include "aprs_assets.h"

#define CYC_PER_SAMPLE 5000u  /* 9.6 kHz */
#define SLOT_SAMPLES   480u   /* 50 ms: keys, squelch and channel access */
#define BUSY_MAX       60u    /* serve the keys anyway after 60 busy slots (3 s) */
#define DUP_MS         1000u  /* the same frame from another slicer */
#define REG_0C         0x0Cu  /* BK4829: bit 1 set while the squelch is open */

/* ---- the keypad's pins, all on GPIOB (App/driver/keyboard.c) ---- */
#define GPIOB_IDR   (*(volatile uint32_t *)0x50000410u)
#define GPIOB_BSRR  (*(volatile uint32_t *)0x50000418u)
#define GPIOB_BRR   (*(volatile uint32_t *)0x50000428u)
#define KEY_COLUMNS 0x0078u   /* PB6..PB3, high at rest; the rows PB15..PB12, pulled up */
#define KEY_SETTLE  192u      /* cycles after a column goes low: 4 us */
#define KEY_READ    384u      /* and the end of its reading: 8 us */

/* ---- demodulator (aprsrx/test/model_rx.py, class Demod) ---- */
#define BP_B0       5356      /* band-pass 1625 Hz, Q 0.9, Q14 (b2 = -b0, b1 = 0) */
#define BP_A1     (-10714)
#define BP_A2       5673
#define AGC_ATT     5
#define AGC_DEC     10
#define PK_MIN      16
#define PLL_STEP    8192
#define PLL_CTR     36864
#define PLL_SHIFT   2
#define NSL         3
#define PRE_BITS    24u

/* ---- AX.25 ---- */
#define FRAME_MIN   18u
#define FCS_GOOD    0xF0B8u

/* ---- the automatic ACK, as F4HWN's firmware sends it ---- */
#define ACK_CLEAR_MS  300u    /* the channel must have been clear for this long */
#define ACK_SLOT_MS   100u    /* then one chance in four per slot */
#define ACK_PERSIST   63u
#define ACK_EXPIRE_MS 30000u  /* not sent by then: dropped */
#define ACK_REPEAT_MS 30000u  /* the same frame is not answered twice within */

/* the front end shared by the slicers; its cosine tables are in the assets */
typedef struct {
    int32_t  dc;
    int32_t  x1, x2, y1, y2;
    int32_t  im, qm, is, qs;
    int32_t  pm, ps;
    uint32_t r, ks;
    int16_t  ring[8][4];
    int8_t   cm[8], cs[48];
} dem_t;
_Static_assert(offsetof(dem_t, cs) == offsetof(dem_t, cm) + sizeof(((dem_t *)0)->cm) &&
               sizeof(((dem_t *)0)->cm) + sizeof(((dem_t *)0)->cs) == DEMOD_COS_LEN,
               "both cosine tables are read at once");

/* one slicer: decision weights, DPLL, NRZI, HDLC */
typedef struct {
    int32_t  dprev, phase;
    uint16_t n, crc;
    uint8_t  wa, wb, last;
    uint8_t  sr, ones, byte, nb;
    uint8_t  inframe, hdr;
    uint8_t  bits;
    bool     pre;
    uint8_t  buf[APP_APRS_FRAME_MAX];
} sl_t;

static bool callChar(uint8_t c)
{
    return (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == ' ';
}

/* The control byte of a UI frame, NULL when it is not one. */
static const uint8_t *isUI(const uint8_t *f, uint16_t n)
{
    const uint8_t *const end = f + n - 2u;
    f += 13u;
    while (!(*f & 1u)) {
        f += 7u;
        if (f >= end) return NULL;
    }
    return f + 2u < end && f[1] == 0x03u && f[2] == 0xF0u ? f + 1u : NULL;
}

/* Is it this station's? MyCall with the profile's SSID, padded with spaces to
 * the nine characters of an addressee. */
static bool forMe(const uint8_t *to)
{
    char own[APP_MY_CALL_MAX + 5u];
    char *o = own;
    memset(own, ' ', sizeof own);
    aprs.A->my_call(own, APP_MY_CALL_MAX + 1u);
    while (*o) o++;
    if (o == own || o > own + APRS_CALL_MAX) return false;
    const uint8_t ssid = aprs.w->store.profile[APRS_PROFILE_ROUTE] & 15u;
    if (ssid) { *o++ = '-'; o = aprs_puti(o, ssid); }
    while (o < own + 9u) *o++ = ' ';
    for (uint8_t i = 0u; i < 9u; i++)
        if (to[i] != (uint8_t)own[i]) return false;
    return true;
}

/* A direct message: its ACK identifier for Messages, or the ACK it asks for. */
static void message(const app_aprs_frame_t *f, const uint8_t *info, uint32_t now)
{
    const uint8_t *const end = f->buf + f->len - 2u;
    if (end - info < 11 || info[0] != ':' || info[10] != ':' || !forMe(info + 1u))
        return;
    aprs.A->backlight_on();
    info += 11u;
    if (end - info >= 5 && info[0] == 'a' && info[1] == 'c' && info[2] == 'k') {
        const uint8_t tens = (uint8_t)(info[3] - '0'), units = (uint8_t)(info[4] - '0');
        if (tens < 10u && units < 10u)
            aprs.ack_id = (uint8_t)(tens * 10u + units);
    }

    aprs_rx_t *const rx = &aprs.w->rx;
    const uint16_t fcs = (uint16_t)(end[0] | end[1] << 8);
    if (!aprs.auto_ack || rx->ack.kind ||
        (rx->acked && fcs == rx->ack_fcs && now - rx->acked < ACK_REPEAT_MS))
        return;
    /* APRS message id: 1..5 printable characters after the last '{'. */
    const uint8_t *id = end;
    while (info < end)
        if (*info++ == '{') id = info;
    uint8_t n = 0u;
    while (id < end && n < sizeof rx->ack.id && *id > ' ' && *id <= '~' && *id != '}')
        rx->ack.id[n++] = *id++;
    if (!n) return;
    memcpy(rx->ack.source, f->buf + 7u, sizeof rx->ack.source);
    rx->ack.id_len = n;
    rx->ack.kind = APP_APRS_TX_JOB_ACK;
    rx->ack_fcs = fcs;
    rx->ack_heard = now;
    rx->ack_due = now + ACK_CLEAR_MS;
}

/* A good frame from a slicer: kept unless another slicer just gave it. */
static void accept(const sl_t *m, const uint8_t *control)
{
    const app_api_t *const A = aprs.A;
    aprs_rx_t *const rx = &aprs.w->rx;
    const uint32_t now = A->ticks_ms();
    const uint16_t n = m->n;
    app_aprs_frame_t *f = APRS_FRAME(0u);
    if (!(n == f->len && f->buf[n - 1u] == m->buf[n - 1u] && f->buf[n - 2u] == m->buf[n - 2u] &&
          now - rx->heard < DUP_MS)) {
        aprs.rx_newest++;
        f = APRS_FRAME(0u);
        memcpy(f->buf, m->buf, n);
        f->len = n;
        f->rssi = A->rssi_dbm();          /* while the carrier is still up */
        if (aprs.rx_count < APRS_HISTORY) aprs.rx_count++;
        aprs.rx_total++;
        message(f, f->buf + (control + 2u - m->buf), now);
    }
    rx->heard = now;
}

/* HDLC: one bit after NRZI. Not inlined: 3600 calls a second only. */
__attribute__((noinline))
static void hdlcBit(sl_t *m, uint8_t b)
{
    if (m->bits < 255u) m->bits++;
    m->sr = (uint8_t)((m->sr >> 1) | (b << 7));
    if (m->sr == 0x7Eu) {
        if (m->inframe && m->n >= FRAME_MIN && m->crc == FCS_GOOD) {
            const uint8_t *const control = isUI(m->buf, m->n);
            if (control) accept(m, control);
        }
        m->pre = m->bits == 8u;
        m->bits = 0u;
        m->inframe = 1u; m->hdr = 1u; m->n = 0u; m->crc = 0xFFFFu;
        m->ones = m->byte = m->nb = 0u;
        return;
    }
    if (b) {
        if (++m->ones > 6u) { m->ones = 7u; m->inframe = 0u; return; }   /* abort / noise */
    } else {
        if (m->ones == 5u) { m->ones = 0u; return; }                    /* stuffed zero */
        m->ones = 0u;
    }
    if (!m->inframe) return;
    m->byte |= (uint8_t)(b << m->nb);
    if (++m->nb == 8u) {
        if (m->n < APP_APRS_FRAME_MAX) {
            uint16_t c = m->crc ^ m->byte;    /* CRC-16/X.25, reflected 0x1021 */
            for (uint8_t i = 0u; i < 8u; i++)
                c = (c & 1u) ? (uint16_t)((c >> 1) ^ 0x8408u) : (uint16_t)(c >> 1);
            m->crc = c;
            if (m->n < 6u && ((m->byte & 1u) || !callChar((uint8_t)(m->byte >> 1)))) m->hdr = 0u;
            m->buf[m->n++] = m->byte;
        } else m->inframe = 0u;
        m->byte = m->nb = 0u;
    }
}

/* A slicer is busy inside a preamble (two back-to-back flags, then 3 bytes) or
 * a frame whose first bytes look like a callsign: noise is busy ~4 % of the time. */
static bool busy(const sl_t *m)
{
    return (m->pre && m->bits < PRE_BITS) || (m->inframe && m->n && m->hdr);
}

/* |(i, q)| ~ max + 3/8 min */
static int32_t mag(int32_t i, int32_t q)
{
    if (i < 0) i = -i;
    if (q < 0) q = -q;
    if (i < q) { int32_t t = i; i = q; q = t; }
    return i + (q >> 2) + (q >> 3);
}

/* Magnitude of one tone and its peak tracker (AGC): one copy for both tones. */
__attribute__((noinline))
static int32_t tone(int32_t i, int32_t q, int32_t *pk)
{
    int32_t mt = mag(i, q), p = *pk;
    p += mt > p ? (mt - p) >> AGC_ATT : -(p >> AGC_DEC);
    if (p < PK_MIN) p = PK_MIN;
    *pk = p;
    return mt;
}

/* Front end, one ADC sample: *a = Mm*Ps, *b = Ms*Pm (each tone over its own
 * peak, without division; both stay below ~2^21). */
static void front(dem_t *m, int32_t adc, int32_t *a, int32_t *b)
{
    m->dc += ((adc << 4) - m->dc) >> 6;
    int32_t x = adc - (m->dc >> 4);
    int32_t y = (BP_B0 * (x - m->x2) - BP_A1 * m->y1 - BP_A2 * m->y2) >> 14;
    m->x2 = m->x1; m->x1 = x; m->y2 = m->y1; m->y1 = y;

    /* sliding correlators over one bit; the sine is the cos table 3/4 period
     * ahead. At 9.6 kHz one bit and one 1200 Hz period are both 8 samples: the
     * ring slot is also the 1200 Hz table phase. */
    int16_t *o = m->ring[m->r];
    uint32_t k = m->ks + 12u; if (k >= 48u) k -= 48u;
    int32_t p;
    p = (y * m->cm[m->r]) >> 8;             m->im += p - o[0]; o[0] = (int16_t)p;
    p = (y * m->cm[(m->r + 6u) & 7u]) >> 8; m->qm += p - o[1]; o[1] = (int16_t)p;
    p = (y * m->cs[m->ks]) >> 8;            m->is += p - o[2]; o[2] = (int16_t)p;
    p = (y * m->cs[k]) >> 8;                m->qs += p - o[3]; o[3] = (int16_t)p;
    m->r = (m->r + 1u) & 7u;
    if (++m->ks >= 48u) m->ks = 0u;

    int32_t mm = tone(m->im, m->qm, &m->pm), ms = tone(m->is, m->qs, &m->ps);
    *a = mm * m->ps;
    *b = ms * m->pm;
}

/* Slicer: decision sign(wa*a - wb*b), DPLL, NRZI, HDLC. */
static void slice(sl_t *m, int32_t a, int32_t b)
{
    int32_t d = a * m->wa - b * m->wb;
    m->phase += PLL_STEP;
    if ((d > 0) != (m->dprev > 0)) m->phase += (PLL_CTR - m->phase) >> PLL_SHIFT;
    m->dprev = d;
    if (m->phase >= 65536) {
        m->phase -= 65536;
        uint8_t lv = d > 0;
        hdlcBit(m, lv == m->last);          /* NRZI: no change = 1 */
        m->last = lv;
    }
}

/* The key that is down, read inside a frame: the firmware's scan takes longer
 * than a sample lasts, this one half a sample. Each column in turn is driven low
 * (none on the first turn: the side keys pull a row down by themselves), and a
 * key counts only if its row stays low from KEY_SETTLE to KEY_READ. */
static uint8_t quickKey(void)
{
    static const uint8_t keys[20] = {
        APP_KEY_SIDE1, APP_KEY_SIDE2, APP_KEY_INVALID, APP_KEY_INVALID,
        APP_KEY_MENU, APP_KEY_1, APP_KEY_4, APP_KEY_7,
        APP_KEY_UP, APP_KEY_2, APP_KEY_5, APP_KEY_8,
        APP_KEY_DOWN, APP_KEY_3, APP_KEY_6, APP_KEY_9,
        APP_KEY_EXIT, APP_KEY_STAR, APP_KEY_0, APP_KEY_F
    };
    uint32_t (*const clk)(void) = aprs.A->cycles_48mhz;
    uint8_t key = APP_KEY_INVALID;
    for (uint32_t n = 0u; n < sizeof keys && key == APP_KEY_INVALID; n += 4u) {
        GPIOB_BRR = (0x80u >> (n >> 2)) & KEY_COLUMNS;
        const uint32_t start = clk();
        uint32_t high = 0u, t;
        while ((t = clk() - start) < KEY_READ)
            if (t >= KEY_SETTLE) high |= GPIOB_IDR;
        GPIOB_BSRR = KEY_COLUMNS;
        for (uint32_t row = 0u; row < 4u; row++)
            if (!(high & (0x8000u >> row))) key = keys[n + row];
    }
    return key;
}

/* Channel access for the pending ACK, on a slot with the channel clear: true
 * when it is to be sent now. */
static bool ackDue(uint32_t now)
{
    const app_api_t *const A = aprs.A;
    aprs_rx_t *const rx = &aprs.w->rx;
    if (!rx->ack.kind || (int32_t)(now - rx->ack_due) < 0) return false;
    if (now - rx->ack_heard >= ACK_EXPIRE_MS) { rx->ack.kind = 0u; return false; }
    if ((A->rand32() & 255u) > ACK_PERSIST || A->tx_state()) {
        rx->ack_due = now + ACK_SLOT_MS;
        return false;
    }
    rx->ack.kind = 0u;                    /* taken: the root sends it now */
    rx->acked = now;
    return true;
}

/* Listen; the key that ended it, or APP_KEY_INVALID. aprs.ack_due: an ACK is to
 * be sent now. */
static uint8_t listen(uint8_t held)
{
    (void)held;
    const app_api_t *const A = aprs.A;
    dem_t d;
    sl_t sl[NSL];
    memset(sl, 0, sizeof sl);
    memset(&d, 0, sizeof d);
    A->asset_read(DEMOD_COS, d.cm, DEMOD_COS_LEN);
    d.dc = 2048 << 4;                  /* PA4 is held at mid-scale */
    d.pm = d.ps = 64;
    sl[0].wa = 2u; sl[0].wb = 3u;      /* favours space */
    sl[1].wa = 1u; sl[1].wb = 1u;
    sl[2].wa = 3u; sl[2].wb = 2u;      /* favours mark  */

    A->af_capture_open();              /* once: it stays open until aprs_rx_leave() */
    /* The two per-sample services, held in registers: their table slots lie
     * past the ldr immediate range. */
    uint32_t (*const clk)(void) = A->cycles_48mhz;
    uint16_t (*const sample)(void) = A->af_capture_sample;
    const uint16_t total = aprs.rx_total;
    /* The keys at once, then every slot: none is read while the banks change. */
    uint16_t cnt = SLOT_SAMPLES - 1u;
    uint8_t busyFor = 0u, left = (uint8_t)(aprs.listening + 1u), key, seen = APP_KEY_INVALID;
    aprs.ack_id = 0u;
    uint32_t next = clk();
    for (;;) {
        while ((int32_t)(clk() - next) < 0) {}
        next += CYC_PER_SAMPLE;
        int32_t a, b;
        front(&d, sample(), &a, &b);
        for (uint8_t k = 0u; k < NSL; k++) slice(&sl[k], a, b);
        if (++cnt < SLOT_SAMPLES) {
            /* The keys inside a frame, on the sample after a slot, which has the
             * time for it. One pressed there waits for the end of the frame, even
             * if released before it (noise too looks like a frame ~4 % of the
             * time); in Messages it comes first. */
            if (cnt == 1u && busyFor && seen == APP_KEY_INVALID) {
                seen = quickKey();
                if (seen != APP_KEY_INVALID && aprs.screen == APRS_SCREEN_MSG)
                    cnt = SLOT_SAMPLES - 1u;
            }
            continue;
        }
        cnt = 0u;
        const uint32_t now = A->ticks_ms();
        const bool open = (A->bk_read(REG_0C) & 2u) != 0u;
        bool bz = false;               /* only the slot's own sample decides */
        for (uint8_t k = 0u; k < NSL; k++) bz |= busy(&sl[k]);
        if (open || bz) aprs.w->rx.ack_due = now + ACK_CLEAR_MS;
        /* APRS RX with its speaker on: only while the squelch is open. */
        if (aprs.screen == APRS_SCREEN_RX) A->audio_path(aprs.rx_speaker & open);
        if (bz && ++busyFor < BUSY_MAX &&
            (seen == APP_KEY_INVALID || aprs.screen != APRS_SCREEN_MSG)) continue;
        busyFor = 0u;
        key = A->get_key();
        if (key == APP_KEY_INVALID) key = seen;
        A->backlight_update();
        if (key != APP_KEY_INVALID || aprs.rx_total != total || !--left) return key;
        if (aprs.screen <= APRS_SCREEN_MSG && ackDue(now)) {
            aprs.ack_due = true;
            return key;
        }
        next = clk();                  /* skip the samples the slot took */
    }
}

const aprs_leaf_ops_t aprs_receiver_ops APRS_LEAF_OPS = {
    .enter = NULL, .step = listen, .leave = NULL, .service = NULL
};
