/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * Moog 914 Extended Range Fixed Filter Bank — Global Insert FX #54 (IT_FFB914 / "914FB")
 * Clean-room portable Float32 DSP vectorized via fl_simd.h (ARM64 NEON / x86 SSE2 / scalar):
 *   - 1 Low-Pass 4-pole (24 dB/oct) at 100 Hz (2 cascaded TDF-II biquads)
 *   - 12 half-octave resonant Band-Pass filters processed in 3 SIMD fl_f32x4 banks:
 *       Bank 0: { 125,  175,  250,  350 } Hz
 *       Bank 1: { 500,  700, 1000, 1400 } Hz
 *       Bank 2: {2000, 2800, 4000, 5800 } Hz
 *   - 1 High-Pass 4-pole (24 dB/oct) at 7500 Hz (2 cascaded TDF-II biquads)
 *   - 8 morphable iconic sculpting curves (A=CRV, B=TILT, C=RESO) + 14 custom per-track faders
 *     persisted via .f12 TLV chunk "F914".
 *   - Zero heap, zero Android/Windows headers, headroom normalized (ref = 2.2f matching IT_OTT3B). */
#ifndef UNLEASHED_UL_FFB914_H
#define UNLEASHED_UL_FFB914_H

#include <stdint.h>
#include <string.h>
#include "../fl_simd.h"
#include "dsp_float.h"

#ifndef UL_FFB914_INS_ID
#define UL_FFB914_INS_ID 54u
#endif
#define UL_FFB914_N_BANDS 14u
#define UL_FFB914_N_CURVES 8u

#ifndef NTRK
#define UL_FFB914_NTRK 8u
#else
#define UL_FFB914_NTRK NTRK
#endif

static const float UL_FFB914_BP_HZ[3][4] = {
    {  125.0f,  175.0f,  250.0f,  350.0f },
    {  500.0f,  700.0f, 1000.0f, 1400.0f },
    { 2000.0f, 2800.0f, 4000.0f, 5800.0f },
};

/* 8 Classic Moog 914 Spectral Sculpting Curves (0..127, 64 = unity) */
static const uint8_t UL_FFB914_CURVES[UL_FFB914_N_CURVES][UL_FFB914_N_BANDS] = {
    /* 0: FLAT-WARM */
    { 72, 68, 66, 66, 66, 66, 64, 62, 60, 58, 56, 54, 52, 48 },
    /* 1: CARLOS-REED (nasal oboe/woodwind formant body) */
    { 20, 28, 42, 64, 86, 98,112, 96, 68, 44, 56, 42, 24, 14 },
    /* 2: CARLOS-BRASS (warm chest + golden upper mid bite) */
    { 48, 72, 86, 82, 74, 86, 96,104, 88, 72, 54, 38, 24, 16 },
    /* 3: WOOD-BODY (resonant marimba/acoustic body peaks) */
    { 56, 84,104, 72, 44, 92, 62, 88, 46, 70, 38, 28, 18, 12 },
    /* 4: GLASS-BELL (hollow high metallic shimmer) */
    { 10, 12, 18, 28, 42, 54, 82, 48, 96,108, 92,106,112, 98 },
    /* 5: DARK-STRINGS (deep orchestral glow, soft top) */
    { 82, 92, 86, 78, 72, 64, 58, 52, 44, 36, 28, 22, 16, 10 },
    /* 6: BERLIN-SUB (tight Schulze bass + mid pulse notch) */
    {112,104, 92, 68, 44, 56, 86, 58, 40, 62, 34, 24, 18, 12 },
    /* 7: VOCAL-CHOIR (3-formant choir silhouette) */
    { 18, 24, 48, 94, 76, 36, 48, 98, 86, 38, 64, 82, 42, 18 },
};

typedef struct {
    uint8_t custom;                      /* 0 = curve morph, 1 = custom 14-band gains */
    uint8_t bands[UL_FFB914_N_BANDS];    /* 0..127 per band (LP100, 12 BP, HP7500) */
    uint8_t rsv;
} ul_ffb914_cfg_t;

typedef struct {
    FL_ALIGN16 float z1[3][4];           /* TDF-II state 1 for 3x4 BP SIMD banks */
    FL_ALIGN16 float z2[3][4];           /* TDF-II state 2 for 3x4 BP SIMD banks */
    float lp1_z1, lp1_z2, lp2_z1, lp2_z2;/* 4-pole 100 Hz LP */
    float hp1_z1, hp1_z2, hp2_z1, hp2_z2;/* 4-pole 7.5 kHz HP */
    float last_q;
    float last_fs;
    /* Cached SIMD coefficients */
    FL_ALIGN16 float b0[3][4];
    FL_ALIGN16 float a1[3][4];
    FL_ALIGN16 float a2[3][4];
    float lp_b0, lp_b1, lp_b2, lp_a1, lp_a2;
    float hp_b0, hp_b1, hp_b2, hp_a1, hp_a2;
    uint8_t inited;
} ul_ffb914_st_t;

static ul_ffb914_cfg_t ul_ffb914_cfg[UL_FFB914_NTRK];

static inline void ul_ffb914_reset_cfg_trk(uint32_t ti)
{
    uint32_t k;
    ul_ffb914_cfg_t *c = &ul_ffb914_cfg[ti % UL_FFB914_NTRK];
    c->custom = 0u;
    for (k = 0u; k < UL_FFB914_N_BANDS; k++) c->bands[k] = 64u;
    c->rsv = 0u;
}

static inline void ul_ffb914_reset_all(void)
{
    uint32_t ti;
    for (ti = 0u; ti < UL_FFB914_NTRK; ti++) ul_ffb914_reset_cfg_trk(ti);
}

static inline void ul_ffb914_calc_coefs(ul_ffb914_st_t *st, float q_bp, float fs)
{
    const float twopi = 6.28318530718f;
    uint32_t bank, lane;
    float q = q_bp < 1.5f ? 1.5f : (q_bp > 10.0f ? 10.0f : q_bp);
    if (fs < 8000.0f) fs = 44100.0f;

    /* 12 Band-Pass filters (constant-0dB peak gain RBJ design) */
    for (bank = 0u; bank < 3u; bank++) {
        for (lane = 0u; lane < 4u; lane++) {
            float fc = UL_FFB914_BP_HZ[bank][lane];
            if (fc > fs * 0.42f) fc = fs * 0.42f;
            float w0 = twopi * fc / fs;
            float sn = sinf(w0);
            float cs = cosf(w0);
            float alpha = sn / (2.0f * q);
            float inv_a0 = 1.0f / (1.0f + alpha);
            /* RBJ BPF (0 dB peak): b0 = alpha, b1 = 0, b2 = -alpha */
            st->b0[bank][lane] = alpha * inv_a0;
            st->a1[bank][lane] = (-2.0f * cs) * inv_a0;
            st->a2[bank][lane] = (1.0f - alpha) * inv_a0;
        }
    }

    /* LP 100 Hz Butterworth 2nd-order (cascaded x2 -> 24 dB/oct) */
    {
        float w0 = twopi * 100.0f / fs;
        float sn = sinf(w0), cs = cosf(w0);
        float alpha = sn * 0.70710678f;
        float inv_a0 = 1.0f / (1.0f + alpha);
        st->lp_b1 = (1.0f - cs) * inv_a0;
        st->lp_b0 = 0.5f * st->lp_b1;
        st->lp_b2 = st->lp_b0;
        st->lp_a1 = (-2.0f * cs) * inv_a0;
        st->lp_a2 = (1.0f - alpha) * inv_a0;
    }

    /* HP 7500 Hz Butterworth 2nd-order (cascaded x2 -> 24 dB/oct) */
    {
        float fc = 7500.0f;
        if (fc > fs * 0.42f) fc = fs * 0.42f;
        float w0 = twopi * fc / fs;
        float sn = sinf(w0), cs = cosf(w0);
        float alpha = sn * 0.70710678f;
        float inv_a0 = 1.0f / (1.0f + alpha);
        st->hp_b0 = 0.5f * (1.0f + cs) * inv_a0;
        st->hp_b1 = -(1.0f + cs) * inv_a0;
        st->hp_b2 = st->hp_b0;
        st->hp_a1 = (-2.0f * cs) * inv_a0;
        st->hp_a2 = (1.0f - alpha) * inv_a0;
    }

    st->last_q = q;
    st->last_fs = fs;
    st->inited = 1u;
}

static inline void ul_ffb914_eval_gains(uint32_t ti, uint8_t crv, uint8_t tilt, float out_g[UL_FFB914_N_BANDS])
{
    const ul_ffb914_cfg_t *c = &ul_ffb914_cfg[ti % UL_FFB914_NTRK];
    float t_b = ((float)(tilt > 127u ? 127u : tilt) - 64.0f) * (1.0f / 64.0f); /* -1..+1 */
    float pos = (float)(crv > 127u ? 127u : crv) * ((float)(UL_FFB914_N_CURVES - 1u) / 127.0f);
    uint32_t c0 = (uint32_t)pos;
    uint32_t c1 = c0 + 1u;
    float frac = pos - (float)c0;
    float sum_g = 0.0f;
    uint32_t k;
    if (c0 >= UL_FFB914_N_CURVES) c0 = UL_FFB914_N_CURVES - 1u;
    if (c1 >= UL_FFB914_N_CURVES) c1 = UL_FFB914_N_CURVES - 1u;

    for (k = 0u; k < UL_FFB914_N_BANDS; k++) {
        float v01;
        if (c->custom) {
            v01 = (float)(c->bands[k] > 127u ? 127u : c->bands[k]) * (1.0f / 127.0f);
        } else {
            float a = (float)UL_FFB914_CURVES[c0][k];
            float b = (float)UL_FFB914_CURVES[c1][k];
            v01 = (a + (b - a) * frac) * (1.0f / 127.0f);
        }
        /* Tilt (-1 = darker lows, +1 = brighter highs) */
        float norm_k = ((float)k / (float)(UL_FFB914_N_BANDS - 1u)) * 2.0f - 1.0f;
        float t_mul = 1.0f + t_b * norm_k * 0.55f;
        if (t_mul < 0.15f) t_mul = 0.15f;
        if (t_mul > 1.85f) t_mul = 1.85f;
        /* Quadratic musical taper: 0 -> 0, 0.5 -> ~0.7, 1.0 -> 1.8 */
        float g = (v01 * v01 * 1.4f + v01 * 0.4f) * t_mul;
        out_g[k] = g;
        sum_g += g;
    }

    /* Gentle energy-preserving makeup so unity/flat curves stay near 0 dB */
    {
        float mean_g = sum_g * (1.0f / (float)UL_FFB914_N_BANDS);
        float mk = (mean_g > 0.08f) ? (1.0f / fm_sqrtf(mean_g * 0.68f)) : 1.0f;
        if (mk < 0.50f) mk = 0.50f;
        if (mk > 3.20f) mk = 3.20f;
        for (k = 0u; k < UL_FFB914_N_BANDS; k++) out_g[k] *= mk;
    }
}

static inline void ul_ffb914_process_f32(ul_ffb914_st_t *st, const float *in, float *out, uint32_t n,
                                         const float gains[UL_FFB914_N_BANDS], float reso01, float fs)
{
    uint32_t i;
    float q_bp = 2.2f + 6.3f * (reso01 < 0.0f ? 0.0f : (reso01 > 1.0f ? 1.0f : reso01));
    if (!st->inited || fabsf(q_bp - st->last_q) > 0.05f || fabsf(fs - st->last_fs) > 1.0f) {
        ul_ffb914_calc_coefs(st, q_bp, fs);
    }

    FL_ALIGN16 float g_arr[3][4];
    for (uint32_t bk = 0u; bk < 3u; bk++)
        for (uint32_t ln = 0u; ln < 4u; ln++) {
            uint32_t bi = bk * 4u + ln;
            float sgn = (bi & 1u) ? -1.0f : 1.0f; /* Alternate odd BP polarities (Moog 914) */
            g_arr[bk][ln] = gains[1u + bi] * sgn;
        }

    const fl_f32x4_t b0_0 = fl_vload4(st->b0[0]), a1_0 = fl_vload4(st->a1[0]), a2_0 = fl_vload4(st->a2[0]), gv0 = fl_vload4(g_arr[0]);
    const fl_f32x4_t b0_1 = fl_vload4(st->b0[1]), a1_1 = fl_vload4(st->a1[1]), a2_1 = fl_vload4(st->a2[1]), gv1 = fl_vload4(g_arr[1]);
    const fl_f32x4_t b0_2 = fl_vload4(st->b0[2]), a1_2 = fl_vload4(st->a1[2]), a2_2 = fl_vload4(st->a2[2]), gv2 = fl_vload4(g_arr[2]);

    fl_f32x4_t z1_0 = fl_vload4(st->z1[0]), z2_0 = fl_vload4(st->z2[0]);
    fl_f32x4_t z1_1 = fl_vload4(st->z1[1]), z2_1 = fl_vload4(st->z2[1]);
    fl_f32x4_t z1_2 = fl_vload4(st->z1[2]), z2_2 = fl_vload4(st->z2[2]);

    float lp1z1 = st->lp1_z1, lp1z2 = st->lp1_z2, lp2z1 = st->lp2_z1, lp2z2 = st->lp2_z2;
    float hp1z1 = st->hp1_z1, hp1z2 = st->hp1_z2, hp2z1 = st->hp2_z1, hp2z2 = st->hp2_z2;
    const float g_lp = gains[0], g_hp = gains[13];
    const float lp_b0 = st->lp_b0, lp_b1 = st->lp_b1, lp_b2 = st->lp_b2, lp_a1 = st->lp_a1, lp_a2 = st->lp_a2;
    const float hp_b0 = st->hp_b0, hp_b1 = st->hp_b1, hp_b2 = st->hp_b2, hp_a1 = st->hp_a1, hp_a2 = st->hp_a2;

    for (i = 0u; i < n; i++) {
        float x = in[i];
        fl_f32x4_t xv = fl_vsplat4(x);

        /* Bank 0 (125, 175, 250, 350 Hz) — TDF-II BPF (b1=0, b2=-b0) */
        fl_f32x4_t bx0 = fl_vmul4(b0_0, xv);
        fl_f32x4_t y0  = fl_vadd4(bx0, z1_0);
        z1_0 = fl_vsub4(z2_0, fl_vmul4(a1_0, y0));
        z2_0 = fl_vsub4(fl_vsub4(fl_vsplat4(0.0f), bx0), fl_vmul4(a2_0, y0));

        /* Bank 1 (500, 700, 1000, 1400 Hz) */
        fl_f32x4_t bx1 = fl_vmul4(b0_1, xv);
        fl_f32x4_t y1  = fl_vadd4(bx1, z1_1);
        z1_1 = fl_vsub4(z2_1, fl_vmul4(a1_1, y1));
        z2_1 = fl_vsub4(fl_vsub4(fl_vsplat4(0.0f), bx1), fl_vmul4(a2_1, y1));

        /* Bank 2 (2000, 2800, 4000, 5800 Hz) */
        fl_f32x4_t bx2 = fl_vmul4(b0_2, xv);
        fl_f32x4_t y2  = fl_vadd4(bx2, z1_2);
        z1_2 = fl_vsub4(z2_2, fl_vmul4(a1_2, y2));
        z2_2 = fl_vsub4(fl_vsub4(fl_vsplat4(0.0f), bx2), fl_vmul4(a2_2, y2));

        fl_f32x4_t acc = fl_vfma4(y0, gv0, fl_vfma4(y1, gv1, fl_vmul4(y2, gv2)));
        FL_ALIGN16 float tmp[4];
        fl_vstore4(tmp, acc);
        float sum = tmp[0] + tmp[1] + tmp[2] + tmp[3];

        /* 4-pole LP 100 Hz */
        float l1 = lp_b0 * x + lp1z1;
        lp1z1 = lp_b1 * x - lp_a1 * l1 + lp1z2;
        lp1z2 = lp_b2 * x - lp_a2 * l1;
        float l2 = lp_b0 * l1 + lp2z1;
        lp2z1 = lp_b1 * l1 - lp_a1 * l2 + lp2z2;
        lp2z2 = lp_b2 * l1 - lp_a2 * l2;

        /* 4-pole HP 7500 Hz */
        float h1 = hp_b0 * x + hp1z1;
        hp1z1 = hp_b1 * x - hp_a1 * h1 + hp1z2;
        hp1z2 = hp_b2 * x - hp_a2 * h1;
        float h2 = hp_b0 * h1 + hp2z1;
        hp2z1 = hp_b1 * h1 - hp_a1 * h2 + hp2z2;
        hp2z2 = hp_b2 * h1 - hp_a2 * h2;

        out[i] = sum + g_lp * l2 + g_hp * h2;
    }

    fl_vstore4(st->z1[0], z1_0); fl_vstore4(st->z2[0], z2_0);
    fl_vstore4(st->z1[1], z1_1); fl_vstore4(st->z2[1], z2_1);
    fl_vstore4(st->z1[2], z1_2); fl_vstore4(st->z2[2], z2_2);
    for (uint32_t bk = 0u; bk < 3u; bk++) {
        for (uint32_t ln = 0u; ln < 4u; ln++) {
            st->z1[bk][ln] = fm_flush(st->z1[bk][ln]);
            st->z2[bk][ln] = fm_flush(st->z2[bk][ln]);
        }
    }
    st->lp1_z1 = fm_flush(lp1z1); st->lp1_z2 = fm_flush(lp1z2);
    st->lp2_z1 = fm_flush(lp2z1); st->lp2_z2 = fm_flush(lp2z2);
    st->hp1_z1 = fm_flush(hp1z1); st->hp1_z2 = fm_flush(hp1z2);
    st->hp2_z1 = fm_flush(hp2z1); st->hp2_z2 = fm_flush(hp2z2);
}

/* Explicit scalar reference for SIMD parity tests */
static inline void ul_ffb914_process_scalar_f32(ul_ffb914_st_t *st, const float *in, float *out, uint32_t n,
                                                const float gains[UL_FFB914_N_BANDS], float reso01, float fs)
{
    uint32_t i, bk, ln;
    float q_bp = 2.2f + 6.3f * (reso01 < 0.0f ? 0.0f : (reso01 > 1.0f ? 1.0f : reso01));
    if (!st->inited || fabsf(q_bp - st->last_q) > 0.05f || fabsf(fs - st->last_fs) > 1.0f) {
        ul_ffb914_calc_coefs(st, q_bp, fs);
    }
    for (i = 0u; i < n; i++) {
        float x = in[i];
        float sum = 0.0f;
        for (bk = 0u; bk < 3u; bk++) {
            for (ln = 0u; ln < 4u; ln++) {
                float b0 = st->b0[bk][ln], a1 = st->a1[bk][ln], a2 = st->a2[bk][ln];
                float bx = b0 * x;
                float y = bx + st->z1[bk][ln];
                st->z1[bk][ln] = st->z2[bk][ln] - a1 * y;
                st->z2[bk][ln] = -bx - a2 * y;
                sum += (((bk * 4u + ln) & 1u) ? -y : y) * gains[1u + bk * 4u + ln];
            }
        }
        float l1 = st->lp_b0 * x + st->lp1_z1;
        st->lp1_z1 = st->lp_b1 * x - st->lp_a1 * l1 + st->lp1_z2;
        st->lp1_z2 = st->lp_b2 * x - st->lp_a2 * l1;
        float l2 = st->lp_b0 * l1 + st->lp2_z1;
        st->lp2_z1 = st->lp_b1 * l1 - st->lp_a1 * l2 + st->lp2_z2;
        st->lp2_z2 = st->lp_b2 * l1 - st->lp_a2 * l2;

        float h1 = st->hp_b0 * x + st->hp1_z1;
        st->hp1_z1 = st->hp_b1 * x - st->hp_a1 * h1 + st->hp1_z2;
        st->hp1_z2 = st->hp_b2 * x - st->hp_a2 * h1;
        float h2 = st->hp_b0 * h1 + st->hp2_z1;
        st->hp2_z1 = st->hp_b1 * h1 - st->hp_a1 * h2 + st->hp2_z2;
        st->hp2_z2 = st->hp_b2 * h1 - st->hp_a2 * h2;

        out[i] = sum + gains[0] * l2 + gains[13] * h2;
    }
}

#endif /* UNLEASHED_UL_FFB914_H */
