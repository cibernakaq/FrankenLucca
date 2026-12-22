/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * #58 IT_SPFRZ: Spectral Freeze & Blur Insert FX (v5.32)
 *   - 16-band log-spaced resonant filterbank (80 Hz .. 9.6 kHz)
 *   - Smooth spectral envelope capture & infinite hold when FREZ >= 80
 *   - BLUR controls spectral diffusion / decay smoothing
 *   - SHFT shifts resynthesis harmonic frequencies -12..+12 semitones
 *   - Zero heap allocations, zero locks, zero <math.h> / Android / Windows headers.
 */
#ifndef UNLEASHED_UL_FX_SPFRZ_H
#define UNLEASHED_UL_FX_SPFRZ_H

#include <stdint.h>
#include "ul_dsp_compat.h"

#define UL_SPFRZ_BANDS 16u
#ifndef UL_FX_V530_NTRK
#define UL_FX_V530_NTRK 8u
#endif

typedef struct {
    float bp_y1[UL_SPFRZ_BANDS];
    float bp_y2[UL_SPFRZ_BANDS];
    float env[UL_SPFRZ_BANDS];
    float held[UL_SPFRZ_BANDS];
    float ph[UL_SPFRZ_BANDS];
    float dc_x, dc_y;
    uint8_t inited;
} ul_spfrz_st_t;

static ul_spfrz_st_t ul_spfrz_pool[3u * UL_FX_V530_NTRK];

static inline void ul_spfrz_reset(uint32_t slot)
{
    memset(&ul_spfrz_pool[slot % (3u * UL_FX_V530_NTRK)], 0, sizeof(ul_spfrz_st_t));
}

static inline void ul_spfrz_process(
    uint32_t slot, int32_t *b, uint32_t n,
    int32_t a_frez, int32_t b_blur, int32_t c_shft,
    int32_t *sw, int32_t tw, int32_t sl_slope)
{
    static const float BAND_HZ[UL_SPFRZ_BANDS] = {
        80.0f, 118.0f, 174.0f, 256.0f, 376.0f, 553.0f, 814.0f, 1197.0f,
        1760.0f, 2588.0f, 3805.0f, 5120.0f, 6240.0f, 7380.0f, 8450.0f, 9600.0f
    };
    ul_spfrz_st_t *st = &ul_spfrz_pool[slot % (3u * UL_FX_V530_NTRK)];
    const float inv_fs = 1.0f / (float)FS;
    float frez01 = (float)clamp(a_frez, 0, 127) * (1.0f / 127.0f);
    float blur01 = (float)clamp(b_blur, 0, 127) * (1.0f / 127.0f);
    float shft_semi = ((float)clamp(c_shft, 0, 127) - 64.0f) * (12.0f / 64.0f);
    float shft_mul = fm_exp2f(shft_semi * (1.0f / 12.0f));
    float hold_amt = fm_clampf((frez01 - 0.15f) / 0.55f, 0.0f, 1.0f);
    float env_atk = 0.08f - 0.068f * blur01;
    float env_rel = 0.0028f * (1.0f - 0.90f * blur01) + 0.00018f;
    float q_r = 0.945f + 0.040f * blur01;
    float c1[UL_SPFRZ_BANDS], res_inc[UL_SPFRZ_BANDS];
    float b_gain = 1.0f - q_r;
    uint32_t i, k;

    if (!st->inited) {
        for (k = 0u; k < UL_SPFRZ_BANDS; k++)
            st->ph[k] = (float)k * 0.173f;
        st->inited = 1u;
    }

    for (k = 0u; k < UL_SPFRZ_BANDS; k++) {
        float w0 = FM_TWO_PI * BAND_HZ[k] * inv_fs;
        c1[k] = 2.0f * q_r * fm_cosf(w0);
        float f_syn = BAND_HZ[k] * shft_mul;
        if (f_syn < 40.0f) f_syn = 40.0f;
        if (f_syn > (float)FS * 0.42f) f_syn = (float)FS * 0.42f;
        res_inc[k] = f_syn * inv_fs;
    }
    const float q_r2 = q_r * q_r;

    for (i = 0u; i < n; i++) {
        int32_t xi = b[i];
        float xf = (float)xi * (1.0f / 32768.0f);
        *sw += clamp(tw - *sw, -sl_slope, sl_slope);
        float wet_acc = 0.0f;

        for (k = 0u; k < UL_SPFRZ_BANDS; k++) {
            float y = c1[k] * st->bp_y1[k] - q_r2 * st->bp_y2[k] + b_gain * xf;
            st->bp_y2[k] = st->bp_y1[k];
            st->bp_y1[k] = y;
            float ay = y < 0.0f ? -y : y;
            float coef = (ay > st->env[k]) ? env_atk : env_rel;
            st->env[k] += coef * (ay - st->env[k]);

            if (frez01 < 0.62f) {
                /* Capture live smoothed spectrum into held buffer below freeze lock threshold */
                float cap = 1.0f - fm_clampf(frez01 / 0.62f, 0.0f, 1.0f);
                float rate = 0.002f + 0.06f * cap;
                st->held[k] += rate * (st->env[k] - st->held[k]);
            }

            float amp = st->env[k] * (1.0f - hold_amt) + st->held[k] * hold_amt;
            float ph = st->ph[k] + res_inc[k];
            if (ph >= 1.0f) ph -= 1.0f;
            st->ph[k] = ph;
            wet_acc += fm_sin_turns(ph) * amp;
        }

        float wet = fm_tanhf(wet_acc * 1.45f) * 0.78f;
        float ydc = wet - st->dc_x + 0.996f * st->dc_y;
        st->dc_x = wet;
        st->dc_y = ydc;
        int32_t yi = clamp((int32_t)(ydc * 32768.0f), -32767, 32767);
        b[i] = xi + (int32_t)(((int64_t)(yi - xi) * *sw) >> 15);
    }

    for (k = 0u; k < UL_SPFRZ_BANDS; k++) {
        st->bp_y1[k] = fm_flush(st->bp_y1[k]);
        st->bp_y2[k] = fm_flush(st->bp_y2[k]);
        st->env[k]   = fm_flush(st->env[k]);
        st->held[k]  = fm_flush(st->held[k]);
    }
    st->dc_x = fm_flush(st->dc_x);
    st->dc_y = fm_flush(st->dc_y);
}

#endif /* UNLEASHED_UL_FX_SPFRZ_H */
