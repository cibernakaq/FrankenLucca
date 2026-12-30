/* SPDX-License-Identifier: MPL-2.0 OR GPL-3.0-only */
/* FL-Provenance: ORIGINAL_SOLO_AUTHORED */
/* Pure C11 multi-instance #61 IT_DYNEQ: Zero-Latency 8-Band SIMD Dynamic EQ.
 * Peer-reviewed basis:
 *   - Zolzer, "DAFX: Digital Audio Effects," 2nd ed., Wiley, 2011.
 *   - Bristow-Johnson, "Cookbook formulae for audio EQ biquad filter coefficients," 1994/2005.
 *   - Giannoulis, Massberg & Reiss, JAES 60(6), pp. 399-408, 2012.
 * Zero dependency on core.h, dsp_float.h, ul_dsp_compat.h, or any Felucca global. */
#ifndef FL_ORIG_FX_DYNEQ_H
#define FL_ORIG_FX_DYNEQ_H

#include <stdint.h>
#include <string.h>
#include "../../fl_simd.h"
#include "../fl_orig_math.h"

#ifdef __cplusplus
extern "C" {
#endif

#define FL_DYNEQ_BANDS 8u

typedef struct {
    FL_ALIGN16 float bp_z1[FL_DYNEQ_BANDS];
    FL_ALIGN16 float bp_z2[FL_DYNEQ_BANDS];
    FL_ALIGN16 float bp_b0[FL_DYNEQ_BANDS];
    FL_ALIGN16 float bp_a1[FL_DYNEQ_BANDS];
    FL_ALIGN16 float bp_a2[FL_DYNEQ_BANDS];
    FL_ALIGN16 float env[FL_DYNEQ_BANDS];
    float   eq_z1[FL_DYNEQ_BANDS];
    float   eq_z2[FL_DYNEQ_BANDS];
    float   eq_b0[FL_DYNEQ_BANDS];
    float   eq_b1[FL_DYNEQ_BANDS];
    float   eq_b2[FL_DYNEQ_BANDS];
    float   eq_a1[FL_DYNEQ_BANDS];
    float   eq_a2[FL_DYNEQ_BANDS];
    float   gain_db[FL_DYNEQ_BANDS];
    int32_t last_freq;
    int32_t last_shrp;
    uint8_t inited;
} fl_dyneq_st_t;

static inline void fl_dyneq_reset(fl_dyneq_st_t *st)
{
    memset(st, 0, sizeof(*st));
}

static inline void fl_dyneq_update_sc_coefs(fl_dyneq_st_t *st, int32_t b_freq, int32_t c_shrp, float fs)
{
    static const float BAND_MUL[FL_DYNEQ_BANDS] = {
        0.350f, 0.473f, 0.638f, 0.862f, 1.164f, 1.572f, 2.122f, 2.850f
    };
    float freq01 = (float)flm_clampi(b_freq, 0, 127) * (1.0f / 127.0f);
    float shrp01 = (float)flm_clampi(c_shrp, 0, 127) * (1.0f / 127.0f);
    float fc = 250.0f * flm_exp2f(freq01 * 4.5849625f);
    float q = 2.5f + 6.5f * shrp01;
    const float inv_fs = 1.0f / fs;

    for (uint32_t k = 0u; k < FL_DYNEQ_BANDS; k++) {
        float fk = fc * BAND_MUL[k];
        if (fk < 80.0f) fk = 80.0f;
        if (fk > fs * 0.42f) fk = fs * 0.42f;
        float w0 = FLM_TAU * fk * inv_fs;
        float alpha = flm_sinf(w0) / (2.0f * q);
        float inv_a0 = 1.0f / (1.0f + alpha);
        st->bp_b0[k] = alpha * inv_a0;
        st->bp_a1[k] = -2.0f * flm_cosf(w0) * inv_a0;
        st->bp_a2[k] = (1.0f - alpha) * inv_a0;
    }
    st->last_freq = b_freq;
    st->last_shrp = c_shrp;
}

static inline uint32_t fl_dyneq_analyze_and_update(
    fl_dyneq_st_t *st, const float *blk_pk, uint32_t n, float fs,
    int32_t a_dpth, int32_t b_freq, int32_t c_shrp)
{
    static const float BAND_MUL[FL_DYNEQ_BANDS] = {
        0.350f, 0.473f, 0.638f, 0.862f, 1.164f, 1.572f, 2.122f, 2.850f
    };
    const float inv_fs = 1.0f / fs;
    float depth01 = (float)flm_clampi(a_dpth, 0, 127) * (1.0f / 127.0f);
    float dt_blk = (float)(n ? n : 1u) * inv_fs;
    float atk_k = 1.0f - flm_exp2f(-dt_blk * 1.4426950f / 0.006f);
    float rel_k = 1.0f - flm_exp2f(-dt_blk * 1.4426950f / 0.065f);
    float env_sum = 0.0f;
    for (uint32_t k = 0u; k < FL_DYNEQ_BANDS; k++) {
        float c = (blk_pk[k] > st->env[k]) ? atk_k : rel_k;
        st->env[k] += c * (blk_pk[k] - st->env[k]);
        env_sum += st->env[k];
    }
    float e_ref = env_sum * (1.0f / (float)FL_DYNEQ_BANDS) + 1e-6f;

    const float thresh_db = 2.5f;
    const float knee_db = 6.0f;
    const float half_w = knee_db * 0.5f;
    const float slope = depth01 * 0.85f;
    const float max_cut = -12.0f * depth01;

    float freq01 = (float)flm_clampi(b_freq, 0, 127) * (1.0f / 127.0f);
    float shrp01 = (float)flm_clampi(c_shrp, 0, 127) * (1.0f / 127.0f);
    float fc = 250.0f * flm_exp2f(freq01 * 4.5849625f);
    float q = 2.5f + 6.5f * shrp01;
    uint32_t active_mask = 0u;

    for (uint32_t k = 0u; k < FL_DYNEQ_BANDS; k++) {
        float gr_t = 0.0f;
        if (depth01 > 0.001f) {
            float ratio = (st->env[k] + 1e-6f) / e_ref;
            float ex_db = 6.0205999f * flm_log2f(ratio);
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
            float w0 = FLM_TAU * fk * inv_fs;
            float cs = flm_cosf(w0);
            float alpha = flm_sinf(w0) / (2.0f * q);
            float A = flm_exp2f(st->gain_db[k] * (1.0f / 12.0411998f));
            float inv_a0 = 1.0f / (1.0f + alpha / A);
            st->eq_b0[k] = (1.0f + alpha * A) * inv_a0;
            st->eq_b1[k] = (-2.0f * cs) * inv_a0;
            st->eq_b2[k] = (1.0f - alpha * A) * inv_a0;
            st->eq_a1[k] = (-2.0f * cs) * inv_a0;
            st->eq_a2[k] = (1.0f - alpha / A) * inv_a0;
            active_mask |= (1u << k);
        }
    }
    return active_mask;
}

static inline void fl_dyneq_ensure_init(fl_dyneq_st_t *st, int32_t b_freq, int32_t c_shrp, float fs)
{
    if (!st->inited || st->last_freq != b_freq || st->last_shrp != c_shrp) {
        fl_dyneq_update_sc_coefs(st, b_freq, c_shrp, fs);
        if (!st->inited) {
            for (uint32_t k = 0u; k < FL_DYNEQ_BANDS; k++) {
                st->eq_b0[k] = 1.0f;
                st->eq_b1[k] = 0.0f;
                st->eq_b2[k] = 0.0f;
                st->eq_a1[k] = 0.0f;
                st->eq_a2[k] = 0.0f;
            }
            st->inited = 1u;
        }
    }
}

static inline void fl_dyneq_flush(fl_dyneq_st_t *st)
{
    for (uint32_t k = 0u; k < FL_DYNEQ_BANDS; k++) {
        st->bp_z1[k] = flm_flush(st->bp_z1[k]);
        st->bp_z2[k] = flm_flush(st->bp_z2[k]);
        st->eq_z1[k] = flm_flush(st->eq_z1[k]);
        st->eq_z2[k] = flm_flush(st->eq_z2[k]);
        st->env[k]   = flm_flush(st->env[k]);
    }
}

static inline void fl_dyneq_sc_step(fl_dyneq_st_t *st, float xf, float blk_pk[FL_DYNEQ_BANDS])
{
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
        fl_f32x4_t neg_y = fl_vsub4(fl_vsplat4(0.0f), y);
        z1 = fl_vfma4(a1, neg_y, z2);
        z2 = fl_vfma4(a2, neg_y, fl_vsub4(fl_vsplat4(0.0f), b0x));
        fl_vstore4(&st->bp_z1[off], z1);
        fl_vstore4(&st->bp_z2[off], z2);
        fl_f32x4_t pk = fl_vmax4(fl_vload4(&blk_pk[off]), fl_vabs4(y));
        fl_vstore4(&blk_pk[off], pk);
    }
}

static inline void fl_dyneq_process_q15(
    fl_dyneq_st_t *st, int32_t *b, uint32_t n, float fs,
    int32_t a_dpth, int32_t b_freq, int32_t c_shrp,
    int32_t *sw, int32_t tw, int32_t sl_slope)
{
    fl_dyneq_ensure_init(st, b_freq, c_shrp, fs);

    FL_ALIGN16 float blk_pk[FL_DYNEQ_BANDS];
    fl_vstore4(&blk_pk[0], fl_vsplat4(0.0f));
    fl_vstore4(&blk_pk[4], fl_vsplat4(0.0f));

    for (uint32_t i = 0u; i < n; i++) {
        fl_dyneq_sc_step(st, (float)b[i] * (1.0f / 32768.0f), blk_pk);
    }
    uint32_t active_mask = fl_dyneq_analyze_and_update(st, blk_pk, n, fs, a_dpth, b_freq, c_shrp);

    for (uint32_t i = 0u; i < n; i++) {
        int32_t xi = b[i];
        float v = (float)xi * (1.0f / 32768.0f);
        *sw += flm_clampi(tw - *sw, -sl_slope, sl_slope);
        if (active_mask) {
            for (uint32_t k = 0u; k < FL_DYNEQ_BANDS; k++) {
                if (!(active_mask & (1u << k))) continue;
                float y = st->eq_b0[k] * v + st->eq_z1[k];
                st->eq_z1[k] = st->eq_b1[k] * v - st->eq_a1[k] * y + st->eq_z2[k];
                st->eq_z2[k] = st->eq_b2[k] * v - st->eq_a2[k] * y;
                v = y;
            }
        }
        v = flm_clampf(v, -4.0f, 4.0f);
        int32_t yi = flm_clampi((int32_t)(v * 32768.0f), -262144, 262144);
        b[i] = xi + (int32_t)(((int64_t)(yi - xi) * *sw) >> 15);
    }
    fl_dyneq_flush(st);
}

static inline void fl_dyneq_process_f32(
    fl_dyneq_st_t *st, float *buf, uint32_t n, float fs,
    int32_t a_dpth, int32_t b_freq, int32_t c_shrp, float wet_mix)
{
    fl_dyneq_ensure_init(st, b_freq, c_shrp, fs);

    FL_ALIGN16 float blk_pk[FL_DYNEQ_BANDS];
    fl_vstore4(&blk_pk[0], fl_vsplat4(0.0f));
    fl_vstore4(&blk_pk[4], fl_vsplat4(0.0f));

    for (uint32_t i = 0u; i < n; i++) {
        fl_dyneq_sc_step(st, buf[i], blk_pk);
    }
    uint32_t active_mask = fl_dyneq_analyze_and_update(st, blk_pk, n, fs, a_dpth, b_freq, c_shrp);
    float w = flm_clampf(wet_mix, 0.0f, 1.0f);
    float d = 1.0f - w;

    for (uint32_t i = 0u; i < n; i++) {
        float x = buf[i];
        float v = x;
        if (active_mask) {
            for (uint32_t k = 0u; k < FL_DYNEQ_BANDS; k++) {
                if (!(active_mask & (1u << k))) continue;
                float y = st->eq_b0[k] * v + st->eq_z1[k];
                st->eq_z1[k] = st->eq_b1[k] * v - st->eq_a1[k] * y + st->eq_z2[k];
                st->eq_z2[k] = st->eq_b2[k] * v - st->eq_a2[k] * y;
                v = y;
            }
        }
        buf[i] = d * x + w * flm_clampf(v, -4.0f, 4.0f);
    }
    fl_dyneq_flush(st);
}

static inline void fl_dyneq_get_telemetry(
    const fl_dyneq_st_t *st, float out_gr_db[FL_DYNEQ_BANDS], uint8_t *act_mask)
{
    uint8_t mask = 0u;
    for (uint32_t k = 0u; k < FL_DYNEQ_BANDS; k++) {
        float g = st->gain_db[k];
        if (g > 0.0f) g = 0.0f;
        if (g < -12.0f) g = -12.0f;
        if (out_gr_db) out_gr_db[k] = g;
        if (g <= -0.10f) mask |= (uint8_t)(1u << k);
    }
    if (act_mask) *act_mask = mask;
}

#ifdef __cplusplus
}
#endif

#endif /* FL_ORIG_FX_DYNEQ_H */
