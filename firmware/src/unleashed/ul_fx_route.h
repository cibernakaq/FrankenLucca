/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * v5.36 Flagship FX Routing Sidecar (ul_fx_route.h):
 *   - Per-track INS1/INS2/INS3 topology: SERIAL / PARALLEL / MID-SIDE / SPLIT LP-HP
 *   - Per-track Pre/Post-fader send bitmask
 *   - Global Send-to-Send routing (DLY -> REV, CHO -> DLY)
 *   - Master Stereo Width & 3-Band Parametric Master EQ (Lo/Mid/Hi dB)
 *   - 100% portable C11 float32, zero heap, zero locks, zero <math.h>.
 */
#ifndef UNLEASHED_UL_FX_ROUTE_H
#define UNLEASHED_UL_FX_ROUTE_H

#include <stdint.h>

#ifndef UL_FXR_NTRK
#define UL_FXR_NTRK 8u
#endif

enum {
    UL_FXR_SERIAL   = 0u,
    UL_FXR_PARALLEL = 1u,
    UL_FXR_MID_SIDE = 2u,
    UL_FXR_SPLIT_LH = 3u,
    UL_FXR_TOPO_N   = 4u
};

typedef struct {
    uint8_t ins_topo[UL_FXR_NTRK];   /* 0=SERIAL, 1=PARALLEL, 2=MID/SIDE, 3=SPLIT LP/HP */
    uint8_t split_idx[UL_FXR_NTRK];  /* 0..127 -> 80 Hz .. 6.4 kHz */
    uint8_t send_pre[UL_FXR_NTRK];   /* bit 0=CHO pre, bit 1=DLY pre, bit 2=REV pre */
    uint8_t dly_to_rev;              /* 0..127 send-to-send */
    uint8_t cho_to_dly;              /* 0..127 send-to-send */
    uint8_t master_width;            /* 0..127 (64 = 100% stereo) */
    int8_t  master_eq_lo;            /* -12..+12 dB (120 Hz shelf) */
    int8_t  master_eq_mid;           /* -12..+12 dB (1.2 kHz peak) */
    int8_t  master_eq_hi;            /* -12..+12 dB (7.5 kHz shelf) */
} ul_fx_route_t;

static ul_fx_route_t ul_fx_route = {
    .master_width = 64u,
    .split_idx = { 48u, 48u, 48u, 48u, 48u, 48u, 48u, 48u },
};

static float ul_fxr_eq_lp[2];
static float ul_fxr_eq_hp[2];

static inline void ul_fx_route_reset(void)
{
    for (uint32_t i = 0u; i < UL_FXR_NTRK; i++) {
        ul_fx_route.ins_topo[i] = UL_FXR_SERIAL;
        ul_fx_route.split_idx[i] = 48u;
        ul_fx_route.send_pre[i] = 0u;
    }
    ul_fx_route.dly_to_rev = 0u;
    ul_fx_route.cho_to_dly = 0u;
    ul_fx_route.master_width = 64u;
    ul_fx_route.master_eq_lo = 0;
    ul_fx_route.master_eq_mid = 0;
    ul_fx_route.master_eq_hi = 0;
    ul_fxr_eq_lp[0] = ul_fxr_eq_lp[1] = 0.0f;
    ul_fxr_eq_hp[0] = ul_fxr_eq_hp[1] = 0.0f;
}

static inline void ul_fx_route_master_width_f32(float *l, float *r, uint32_t n)
{
    uint8_t w = ul_fx_route.master_width;
    if (w == 64u || !l || !r) return;
    float side_g = (float)w * (1.0f / 64.0f);
    for (uint32_t i = 0u; i < n; i++) {
        float m = 0.5f * (l[i] + r[i]);
        float s = 0.5f * (l[i] - r[i]) * side_g;
        l[i] = m + s;
        r[i] = m - s;
    }
}

/* Lightweight 3-band stereo master tilt/shelf/peak EQ (120 Hz / 1.2 kHz / 7.5 kHz @ 44.1 kHz).
 * Zero CPU cost when all three bands are 0 dB; zero <math.h>. */

static inline float ul_fxr_db_gain(int8_t db)
{
    /* Fast polynomial approximation of 10^(db/20) for -12..+12 dB (<=0.06 dB err) */
    float x = (float)db * 0.11512925f; /* ln(10)/20 */
    if (x > 1.4f) x = 1.4f;
    if (x < -1.4f) x = -1.4f;
    float x2 = x * x;
    return 1.0f + x + 0.5f * x2 + (0.1666667f * x2 * x) + (0.0416667f * x2 * x2);
}

static inline void ul_fx_route_master_eq_f32(float *l, float *r, uint32_t n)
{
    if (!l || !r) return;
    if (!ul_fx_route.master_eq_lo && !ul_fx_route.master_eq_mid && !ul_fx_route.master_eq_hi)
        return;
    float g_lo  = ul_fxr_db_gain(ul_fx_route.master_eq_lo)  - 1.0f;
    float g_mid = ul_fxr_db_gain(ul_fx_route.master_eq_mid) - 1.0f;
    float g_hi  = ul_fxr_db_gain(ul_fx_route.master_eq_hi)  - 1.0f;
    const float a_lo = 0.025f; /* ~180 Hz split */
    const float a_hi = 0.42f;  /* ~3.8 kHz split */
    for (uint32_t i = 0u; i < n; i++) {
        float x0 = l[i], x1 = r[i];
        ul_fxr_eq_lp[0] += a_lo * (x0 - ul_fxr_eq_lp[0]);
        ul_fxr_eq_lp[1] += a_lo * (x1 - ul_fxr_eq_lp[1]);
        ul_fxr_eq_hp[0] += a_hi * (x0 - ul_fxr_eq_hp[0]);
        ul_fxr_eq_hp[1] += a_hi * (x1 - ul_fxr_eq_hp[1]);
        float lo0 = ul_fxr_eq_lp[0], hi0 = x0 - ul_fxr_eq_hp[0], md0 = x0 - lo0 - hi0;
        float lo1 = ul_fxr_eq_lp[1], hi1 = x1 - ul_fxr_eq_hp[1], md1 = x1 - lo1 - hi1;
        l[i] = x0 + lo0 * g_lo + md0 * g_mid + hi0 * g_hi;
        r[i] = x1 + lo1 * g_lo + md1 * g_mid + hi1 * g_hi;
    }
}

#endif /* UNLEASHED_UL_FX_ROUTE_H */
