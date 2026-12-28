/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 FrankenLucca Unleashed Contributors
 *
 * v5.49 Seamless Sound Switching (SSS) — Per-Track Patch Tail Capture & Cosine Fade-Out
 * Zero-heap static .pool buffer. Keeps live reverb/delay sends untouched and fades the
 * outgoing preset's last stereo frame cycle smoothly over ~250 ms (cos^2(pi*t/2)) while
 * the new preset plays immediately without abrupt clicks or cutoffs.
 */
#ifndef UNLEASHED_UL_SSS_TAIL_H
#define UNLEASHED_UL_SSS_TAIL_H

#include <stdint.h>
#include <math.h>

#if defined(__PI32V2__)
#define UL_SSS_SNAP_LEN 128u
#define UL_SSS_FADE_SMP 4410u   /* ~100 ms @ 44.1 kHz on MCU */
#else
#define UL_SSS_SNAP_LEN 512u
#define UL_SSS_FADE_SMP 11025u  /* ~250 ms @ 44.1 kHz on host/Android/DAW/Wasm */
#endif

typedef struct {
    float    ring_l[UL_SSS_SNAP_LEN];
    float    ring_r[UL_SSS_SNAP_LEN];
    uint32_t wp;
    uint32_t filled;
    /* Frozen snapshot captured at preset switch */
    float    snap_l[UL_SSS_SNAP_LEN];
    float    snap_r[UL_SSS_SNAP_LEN];
    uint32_t snap_len;
    /* Active decaying tail playback */
    uint8_t  active;
    uint8_t  rsv[3];
    uint32_t pos;
    uint32_t total;
    float    cur_l;
    float    cur_r;
} ul_sss_trk_t;

static volatile uint8_t ul_sss_enabled = 1u; /* ON by default; persisted in .f12 */
static ul_sss_trk_t ul_sss_trk[NTRK] __attribute__((section(".pool")));

static inline void ul_sss_reset_all(void)
{
    uint32_t t;
    for (t = 0u; t < NTRK; t++) {
        ul_sss_trk[t].wp = 0u;
        ul_sss_trk[t].filled = 0u;
        ul_sss_trk[t].snap_len = 0u;
        ul_sss_trk[t].active = 0u;
        ul_sss_trk[t].pos = 0u;
        ul_sss_trk[t].total = 0u;
        ul_sss_trk[t].cur_l = 0.0f;
        ul_sss_trk[t].cur_r = 0.0f;
    }
}

static inline void ul_sss_record_block(uint32_t ti, const float *l, const float *r, uint32_t n)
{
    if (ti >= NTRK || !l || !n) return;
    ul_sss_trk_t *st = &ul_sss_trk[ti];
    uint32_t i, wp = st->wp % UL_SSS_SNAP_LEN;
    for (i = 0u; i < n; i++) {
        float lv = l[i];
        float rv = r ? r[i] : lv;
        if (!(lv >= -2.0f && lv <= 2.0f)) lv = 0.0f;
        if (!(rv >= -2.0f && rv <= 2.0f)) rv = 0.0f;
        st->ring_l[wp] = lv;
        st->ring_r[wp] = rv;
        wp++;
        if (wp >= UL_SSS_SNAP_LEN) wp = 0u;
    }
    st->wp = wp;
    if (st->filled < UL_SSS_SNAP_LEN) {
        uint32_t nf = st->filled + n;
        st->filled = nf > UL_SSS_SNAP_LEN ? UL_SSS_SNAP_LEN : nf;
    }
}

static inline void ul_sss_capture_switch(uint32_t ti)
{
    if (!ul_sss_enabled || ti >= NTRK) return;
    ul_sss_trk_t *st = &ul_sss_trk[ti];
    if (st->filled < 16u) return;
    /* Check if outgoing buffer has audible energy (> -66 dBFS) */
    float pk = 0.0f;
    uint32_t i;
    const uint32_t n = st->filled > UL_SSS_SNAP_LEN ? UL_SSS_SNAP_LEN : st->filled;
    const uint32_t start = (st->wp + UL_SSS_SNAP_LEN - n) % UL_SSS_SNAP_LEN;
    for (i = 0u; i < n; i++) {
        uint32_t idx = (start + i) % UL_SSS_SNAP_LEN;
        float al = st->ring_l[idx] < 0.0f ? -st->ring_l[idx] : st->ring_l[idx];
        float ar = st->ring_r[idx] < 0.0f ? -st->ring_r[idx] : st->ring_r[idx];
        if (al > pk) pk = al;
        if (ar > pk) pk = ar;
    }
    if (pk < 0.0005f) return;
    /* Copy chronologically (oldest -> newest) into frozen snapshot buffer */
    for (i = 0u; i < n; i++) {
        uint32_t idx = (start + i) % UL_SSS_SNAP_LEN;
        st->snap_l[i] = st->ring_l[idx];
        st->snap_r[i] = st->ring_r[idx];
    }
    st->snap_len = n;
    st->pos = 0u;
    st->total = UL_SSS_FADE_SMP;
    st->active = 1u;
    st->cur_l = st->snap_l[n - 1u];
    st->cur_r = st->snap_r[n - 1u];
}

static inline void ul_sss_mix_tail_f32(uint32_t ti, float *l, float *r, uint32_t n)
{
    if (ti >= NTRK || !l || !n) return;
    ul_sss_trk_t *st = &ul_sss_trk[ti];
    if (!st->active) return;
    uint32_t i;
    const uint32_t len = st->snap_len >= 2u ? st->snap_len : 1u;
    const uint32_t span = len > 1u ? (len - 1u) : 1u;
    const float inv_total = 1.0f / (float)(st->total ? st->total : 1u);
    for (i = 0u; i < n; i++) {
        if (st->pos >= st->total) {
            st->active = 0u;
            break;
        }
        float t01 = (float)st->pos * inv_total;
        /* Equal-power cosine^2 fade-out with backwards-starting ping-pong (zero jump at pos=0) */
        float c = cosf(t01 * 1.5707963f);
        float env = c * c;
        uint32_t cyc = st->pos % (span * 2u);
        uint32_t ofs = (cyc <= span) ? (span - cyc) : (cyc - span);
        float tl = st->snap_l[ofs] * env;
        float tr = st->snap_r[ofs] * env;
        /* 1-pole smooth handoff prevents jump on very first sample after switch */
        st->cur_l += (tl - st->cur_l) * 0.12f;
        st->cur_r += (tr - st->cur_r) * 0.12f;
        l[i] += st->cur_l;
        if (r) r[i] += st->cur_r;
        st->pos++;
    }
}

/* Convenience mono/Q15 wrapper for tests & fixed-point paths */
static inline void ul_sss_mix_tail_q15(uint32_t ti, int32_t *b, uint32_t n)
{
    if (ti >= NTRK || !b || !n || !ul_sss_trk[ti].active) return;
    float tmp[CTL];
    uint32_t i, blk = n > CTL ? CTL : n;
    for (i = 0u; i < blk; i++) tmp[i] = 0.0f;
    ul_sss_mix_tail_f32(ti, tmp, 0, blk);
    for (i = 0u; i < blk; i++) {
        int32_t v = b[i] + (int32_t)(tmp[i] * 32768.0f);
        b[i] = v > 262144 ? 262144 : (v < -262144 ? -262144 : v);
    }
}

#endif /* UNLEASHED_UL_SSS_TAIL_H */
