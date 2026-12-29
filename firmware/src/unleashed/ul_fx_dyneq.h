/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 FrankenLucca Contributors
 *
 * #61 IT_DYNEQ: Zero-Latency 8-Band SIMD Dynamic EQ / Resonance Suppressor (v5.51)
 *
 * Peer-reviewed basis:
 *   - U. Zolzer, "DAFX: Digital Audio Effects," 2nd ed., Wiley, 2011 (Ch. 2 EQ filters).
 *   - R. Bristow-Johnson, "Cookbook formulae for audio EQ biquad filter coefficients," 1994/2005.
 *   - D. Giannoulis, M. Massberg, and J. D. Reiss, "Digital Dynamic Range Compressor Design —
 *     A Tutorial and Analysis," JAES 60(6), pp. 399-408, 2012 (soft-knee gain computer).
 *
 * Architecture:
 *   - Zero latency (safe for PARALLEL and M/S insert topologies).
 *   - Sidechain: 8 constant-Q TDF-II bandpass filters processed in 2x4 float32 SIMD lanes (fl_simd.h).
 *   - Gain computer: measures each band's excess over broadband energy using Giannoulis et al. (2012)
 *     quadratic soft knee (T=2.5 dB, W=6.0 dB), driving up to -12 dB of smooth dynamic cut.
 *   - Audio path: 8 cascaded RBJ peaking EQ biquads (exact identity bypass when gain_db > -0.04 dB,
 *     zero phase or magnitude perturbation when idle or DPTH=0).
 */
#ifndef UNLEASHED_UL_FX_DYNEQ_H
#define UNLEASHED_UL_FX_DYNEQ_H

#include <stdint.h>
#include <string.h>
#include "../fl_simd.h"
#include "ul_dsp_compat.h"

#define UL_DYNEQ_BANDS 8u
#ifndef UL_DYNEQ_NTRK
#define UL_DYNEQ_NTRK 8u
#endif

typedef struct {
    /* 2 x 4 SIMD-aligned sidechain bandpass state & envelope */
    FL_ALIGN16 float bp_z1[UL_DYNEQ_BANDS];
    FL_ALIGN16 float bp_z2[UL_DYNEQ_BANDS];
    FL_ALIGN16 float bp_b0[UL_DYNEQ_BANDS];
    FL_ALIGN16 float bp_a1[UL_DYNEQ_BANDS];
    FL_ALIGN16 float bp_a2[UL_DYNEQ_BANDS];
    FL_ALIGN16 float env[UL_DYNEQ_BANDS];
    /* Audio-path RBJ peaking EQ state & coefficients */
    float   eq_z1[UL_DYNEQ_BANDS];
    float   eq_z2[UL_DYNEQ_BANDS];
    float   eq_b0[UL_DYNEQ_BANDS];
    float   eq_b1[UL_DYNEQ_BANDS];
    float   eq_b2[UL_DYNEQ_BANDS];
    float   eq_a1[UL_DYNEQ_BANDS];
    float   eq_a2[UL_DYNEQ_BANDS];
    float   gain_db[UL_DYNEQ_BANDS];
    int32_t last_freq;
    int32_t last_shrp;
    uint8_t inited;
} ul_dyneq_st_t;

static ul_dyneq_st_t ul_dyneq_pool[3u * UL_DYNEQ_NTRK];

static inline void ul_dyneq_reset(uint32_t slot)
{
    memset(&ul_dyneq_pool[slot % (3u * UL_DYNEQ_NTRK)], 0, sizeof(ul_dyneq_st_t));
}

static inline void ul_dyneq_update_sc_coefs(ul_dyneq_st_t *st, int32_t b_freq, int32_t c_shrp, float fs)
{
    /* Geometric multipliers spanning [0.35 * fc .. 2.85 * fc] */
    static const float BAND_MUL[UL_DYNEQ_BANDS] = {
        0.350f, 0.473f, 0.638f, 0.862f, 1.164f, 1.572f, 2.122f, 2.850f
    };
    float freq01 = (float)clamp(b_freq, 0, 127) * (1.0f / 127.0f);
    float shrp01 = (float)clamp(c_shrp, 0, 127) * (1.0f / 127.0f);
    float fc = 250.0f * fm_exp2f(freq01 * 4.5849625f); /* 250 Hz .. 6000 Hz */
    float q = 2.5f + 6.5f * shrp01;
    const float inv_fs = 1.0f / fs;

    for (uint32_t k = 0u; k < UL_DYNEQ_BANDS; k++) {
        float fk = fc * BAND_MUL[k];
        if (fk < 80.0f) fk = 80.0f;
        if (fk > fs * 0.42f) fk = fs * 0.42f;
        float w0 = FM_TWO_PI * fk * inv_fs;
        float alpha = fm_sinf(w0) / (2.0f * q);
        float inv_a0 = 1.0f / (1.0f + alpha);
        /* Unit-peak constant-0 dB-peak RBJ bandpass (b2 = -b0) */
        st->bp_b0[k] = alpha * inv_a0;
        st->bp_a1[k] = -2.0f * fm_cosf(w0) * inv_a0;
        st->bp_a2[k] = (1.0f - alpha) * inv_a0;
    }
    st->last_freq = b_freq;
    st->last_shrp = c_shrp;
}

static inline void ul_dyneq_process(
    uint32_t slot, int32_t *b, uint32_t n,
    int32_t a_dpth, int32_t b_freq, int32_t c_shrp,
    int32_t *sw, int32_t tw, int32_t sl_slope)
{
    static const float BAND_MUL[UL_DYNEQ_BANDS] = {
        0.350f, 0.473f, 0.638f, 0.862f, 1.164f, 1.572f, 2.122f, 2.850f
    };
    ul_dyneq_st_t *st = &ul_dyneq_pool[slot % (3u * UL_DYNEQ_NTRK)];
    const float fs = (float)FS;
    const float inv_fs = 1.0f / fs;

    float depth01 = (float)clamp(a_dpth, 0, 127) * (1.0f / 127.0f);
    if (!st->inited || st->last_freq != b_freq || st->last_shrp != c_shrp) {
        ul_dyneq_update_sc_coefs(st, b_freq, c_shrp, fs);
        if (!st->inited) {
            for (uint32_t k = 0u; k < UL_DYNEQ_BANDS; k++) {
                st->eq_b0[k] = 1.0f;
                st->eq_b1[k] = 0.0f;
                st->eq_b2[k] = 0.0f;
                st->eq_a1[k] = 0.0f;
                st->eq_a2[k] = 0.0f;
            }
            st->inited = 1u;
        }
    }

    /* 1. Sidechain 2x4 SIMD bandpass analysis + block-peak accumulator */
    FL_ALIGN16 float blk_pk[UL_DYNEQ_BANDS];
    fl_vstore4(&blk_pk[0], fl_vsplat4(0.0f));
    fl_vstore4(&blk_pk[4], fl_vsplat4(0.0f));

    for (uint32_t i = 0u; i < n; i++) {
        float xf = (float)b[i] * (1.0f / 32768.0f);
        fl_f32x4_t vx = fl_vsplat4(xf);
        for (uint32_t g = 0u; g < 2u; g++) {
            uint32_t off = g * 4u;
            fl_f32x4_t b0 = fl_vload4(&st->bp_b0[off]);
            fl_f32x4_t a1 = fl_vload4(&st->bp_a1[off]);
            fl_f32x4_t a2 = fl_vload4(&st->bp_a2[off]);
            fl_f32x4_t z1 = fl_vload4(&st->bp_z1[off]);
            fl_f32x4_t z2 = fl_vload4(&st->bp_z2[off]);
            fl_f32x4_t b0x = fl_vmul4(b0, vx);
            fl_f32x4_t y = fl_vadd4(b0x, z1);
            /* z1' = -a1*y + z2; z2' = -b0*x - a2*y (since b1=0, b2=-b0) */
            fl_f32x4_t neg_y = fl_vsub4(fl_vsplat4(0.0f), y);
            z1 = fl_vfma4(a1, neg_y, z2);
            z2 = fl_vfma4(a2, neg_y, fl_vsub4(fl_vsplat4(0.0f), b0x));
            fl_vstore4(&st->bp_z1[off], z1);
            fl_vstore4(&st->bp_z2[off], z2);
            fl_f32x4_t pk = fl_vmax4(fl_vload4(&blk_pk[off]), fl_vabs4(y));
            fl_vstore4(&blk_pk[off], pk);
        }
    }

    /* 2. Envelope tracking (atk ~6ms, rel ~65ms @ block rate) & broadband reference */
    float dt_blk = (float)(n ? n : 1u) * inv_fs;
    float atk_k = 1.0f - fm_exp2f(-dt_blk * 1.4426950f / 0.006f);
    float rel_k = 1.0f - fm_exp2f(-dt_blk * 1.4426950f / 0.065f);
    float env_sum = 0.0f;
    for (uint32_t k = 0u; k < UL_DYNEQ_BANDS; k++) {
        float c = (blk_pk[k] > st->env[k]) ? atk_k : rel_k;
        st->env[k] += c * (blk_pk[k] - st->env[k]);
        env_sum += st->env[k];
    }
    float e_ref = env_sum * (1.0f / (float)UL_DYNEQ_BANDS) + 1e-6f;

    /* 3. Giannoulis, Massberg & Reiss (JAES 2012) soft-knee gain computer + RBJ peaking EQ */
    const float thresh_db = 2.5f;
    const float knee_db = 6.0f;
    const float half_w = knee_db * 0.5f;
    const float slope = depth01 * 0.85f; /* equivalent to 1 - 1/R */
    const float max_cut = -12.0f * depth01;

    float freq01 = (float)clamp(b_freq, 0, 127) * (1.0f / 127.0f);
    float shrp01 = (float)clamp(c_shrp, 0, 127) * (1.0f / 127.0f);
    float fc = 250.0f * fm_exp2f(freq01 * 4.5849625f);
    float q = 2.5f + 6.5f * shrp01;
    uint32_t active_mask = 0u;

    for (uint32_t k = 0u; k < UL_DYNEQ_BANDS; k++) {
        float gr_t = 0.0f;
        if (depth01 > 0.001f) {
            float ratio = (st->env[k] + 1e-6f) / e_ref;
            float ex_db = 6.0205999f * fm_log2f(ratio);
            if (ex_db >= thresh_db + half_w) {
                gr_t = -slope * (ex_db - thresh_db);
            } else if (ex_db > thresh_db - half_w) {
                float u = ex_db - thresh_db + half_w;
                gr_t = -slope * (u * u) / (2.0f * knee_db);
            }
            if (gr_t < max_cut) gr_t = max_cut;
            if (gr_t > 0.0f) gr_t = 0.0f;
        }
        st->gain_db[k] += (gr_t - st->gain_db[k]) * 0.25f;

        if (st->gain_db[k] > -0.04f) {
            st->eq_b0[k] = 1.0f;
            st->eq_b1[k] = 0.0f;
            st->eq_b2[k] = 0.0f;
            st->eq_a1[k] = 0.0f;
            st->eq_a2[k] = 0.0f;
        } else {
            float fk = fc * BAND_MUL[k];
            if (fk < 80.0f) fk = 80.0f;
            if (fk > fs * 0.42f) fk = fs * 0.42f;
            float w0 = FM_TWO_PI * fk * inv_fs;
            float cs = fm_cosf(w0);
            float alpha = fm_sinf(w0) / (2.0f * q);
            /* A = 10^(gain_db / 40) = 2^(gain_db / (40 * log10(2))) */
            float A = fm_exp2f(st->gain_db[k] * (1.0f / 12.0411998f));
            float inv_a0 = 1.0f / (1.0f + alpha / A);
            st->eq_b0[k] = (1.0f + alpha * A) * inv_a0;
            st->eq_b1[k] = (-2.0f * cs) * inv_a0;
            st->eq_b2[k] = (1.0f - alpha * A) * inv_a0;
            st->eq_a1[k] = (-2.0f * cs) * inv_a0;
            st->eq_a2[k] = (1.0f - alpha / A) * inv_a0;
            active_mask |= (1u << k);
        }
    }

    /* 4. Zero-latency audio path: exact identity when active_mask == 0 */
    for (uint32_t i = 0u; i < n; i++) {
        int32_t xi = b[i];
        float v = (float)xi * (1.0f / 32768.0f);
        *sw += clamp(tw - *sw, -sl_slope, sl_slope);

        if (active_mask) {
            for (uint32_t k = 0u; k < UL_DYNEQ_BANDS; k++) {
                if (!(active_mask & (1u << k))) continue;
                float y = st->eq_b0[k] * v + st->eq_z1[k];
                st->eq_z1[k] = st->eq_b1[k] * v - st->eq_a1[k] * y + st->eq_z2[k];
                st->eq_z2[k] = st->eq_b2[k] * v - st->eq_a2[k] * y;
                v = y;
            }
        }
        v = fm_clampf(v, -4.0f, 4.0f);
        int32_t yi = clamp((int32_t)(v * 32768.0f), -262144, 262144);
        b[i] = xi + (int32_t)(((int64_t)(yi - xi) * *sw) >> 15);
    }

    for (uint32_t k = 0u; k < UL_DYNEQ_BANDS; k++) {
        st->bp_z1[k] = fm_flush(st->bp_z1[k]);
        st->bp_z2[k] = fm_flush(st->bp_z2[k]);
        st->eq_z1[k] = fm_flush(st->eq_z1[k]);
        st->eq_z2[k] = fm_flush(st->eq_z2[k]);
        st->env[k]   = fm_flush(st->env[k]);
    }
}

/* Safe lock-free read of per-band gain reduction (dB in [-12, 0]) and active bitmask */
static inline void ul_dyneq_get_telemetry(uint32_t slot, float out_gr_db[UL_DYNEQ_BANDS], uint8_t *act_mask)
{
    const ul_dyneq_st_t *st = &ul_dyneq_pool[slot % (3u * UL_DYNEQ_NTRK)];
    uint8_t mask = 0u;
    for (uint32_t k = 0u; k < UL_DYNEQ_BANDS; k++) {
        float g = st->gain_db[k];
        if (g > 0.0f) g = 0.0f;
        if (g < -12.0f) g = -12.0f;
        if (out_gr_db) out_gr_db[k] = g;
        if (g <= -0.10f) mask |= (uint8_t)(1u << k);
    }
    if (act_mask) *act_mask = mask;
}

#endif /* UNLEASHED_UL_FX_DYNEQ_H */
