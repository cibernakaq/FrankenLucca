/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 FrankenLucca Contributors
 *
 * #60 IT_DISPR: Cascaded 2nd-Order Allpass Phase Disperser (v5.51)
 *
 * Peer-reviewed basis:
 *   - V. Valimaki, J. S. Abel, and J. O. Smith, "Spectral Delay Filters," JAES 57(7/8), 2009.
 *   - V. Valimaki, J. D. Parker, and J. S. Abel, "Parametric Spring Reverberation Effect,"
 *     JAES 58(7/8), 2010.
 *   - J. S. Abel and D. P. Berners, "A Technique for Designing Higher-Order Allpass Filters,"
 *     DAFx-06, 2006.
 *
 * Transfer function per stage (strictly unit magnitude |H(e^{jw})| == 1):
 *   A(z) = (b2 + b1 * z^-1 + z^-2) / (1 + b1 * z^-1 + b2 * z^-2)
 *   where b1 = -2 * r * cos(w0), b2 = r^2, pole radius r in [0.25, 0.94].
 * Group delay peaks around w0, creating laser-like chirp/transient dispersion without
 * altering steady-state magnitude response. Pure series cascade of M in [4, 32] stages
 * guarantees exact |H(e^{jw})| == 1.0 everywhere (no linear crossfade comb notches).
 */
#ifndef UNLEASHED_UL_FX_DISPR_H
#define UNLEASHED_UL_FX_DISPR_H

#include <stdint.h>
#include <string.h>
#include "ul_dsp_compat.h"

#define UL_DISPR_MAX_STAGES 32u
#ifndef UL_DISPR_NTRK
#define UL_DISPR_NTRK 8u
#endif

typedef struct {
    float   z1[UL_DISPR_MAX_STAGES];
    float   z2[UL_DISPR_MAX_STAGES];
    float   b1_sm;
    float   b2_sm;
    uint8_t inited;
} ul_dispr_st_t;

static ul_dispr_st_t ul_dispr_pool[3u * UL_DISPR_NTRK];

static inline void ul_dispr_reset(uint32_t slot)
{
    memset(&ul_dispr_pool[slot % (3u * UL_DISPR_NTRK)], 0, sizeof(ul_dispr_st_t));
}

static inline void ul_dispr_process(
    uint32_t slot, int32_t *b, uint32_t n,
    int32_t a_freq, int32_t b_pnch, int32_t c_stag,
    int32_t *sw, int32_t tw, int32_t sl_slope)
{
    ul_dispr_st_t *st = &ul_dispr_pool[slot % (3u * UL_DISPR_NTRK)];
    const float fs = (float)FS;
    const float inv_fs = 1.0f / fs;

    float freq01 = (float)clamp(a_freq, 0, 127) * (1.0f / 127.0f);
    float pnch01 = (float)clamp(b_pnch, 0, 127) * (1.0f / 127.0f);

    /* Center frequency 60 Hz .. 8000 Hz (log), clamped below 0.44 * fs */
    float fc = 60.0f * fm_exp2f(freq01 * 7.0588937f);
    if (fc > fs * 0.44f) fc = fs * 0.44f;
    float w0 = FM_TWO_PI * fc * inv_fs;

    /* Pole radius r in [0.25, 0.94] controls group-delay peak concentration ("pinch") */
    float r = 0.25f + 0.69f * pnch01;
    float b1_t = -2.0f * r * fm_cosf(w0);
    float b2_t = r * r;

    /* Integer series stages 4 .. 32 (strictly unit-magnitude allpass, zero comb notches) */
    uint32_t m_stages = 4u + (uint32_t)((clamp(c_stag, 0, 127) * 28 + 63) / 127);
    if (m_stages > UL_DISPR_MAX_STAGES) m_stages = UL_DISPR_MAX_STAGES;

    if (!st->inited) {
        st->b1_sm = b1_t;
        st->b2_sm = b2_t;
        st->inited = 1u;
    }

    const float slew_k = 1.0f / (0.003f * fs);
    for (uint32_t i = 0u; i < n; i++) {
        int32_t xi = b[i];
        float v = (float)xi * (1.0f / 32768.0f);
        *sw += clamp(tw - *sw, -sl_slope, sl_slope);

        st->b1_sm += (b1_t - st->b1_sm) * slew_k;
        st->b2_sm += (b2_t - st->b2_sm) * slew_k;
        float b1 = st->b1_sm;
        float b2 = st->b2_sm;

        for (uint32_t s = 0u; s < m_stages; s++) {
            float y = b2 * v + st->z1[s];
            st->z1[s] = b1 * v - b1 * y + st->z2[s];
            st->z2[s] = v - b2 * y;
            v = y;
        }
        float wet = fm_clampf(v, -4.0f, 4.0f);
        int32_t yi = clamp((int32_t)(wet * 32768.0f), -262144, 262144);
        b[i] = xi + (int32_t)(((int64_t)(yi - xi) * *sw) >> 15);
    }

    for (uint32_t s = 0u; s < m_stages; s++) {
        st->z1[s] = fm_flush(st->z1[s]);
        st->z2[s] = fm_flush(st->z2[s]);
    }
    st->b1_sm = fm_flush(st->b1_sm);
    st->b2_sm = fm_flush(st->b2_sm);
}

static inline void ul_dispr_params_from_abc(
    int32_t a_freq, int32_t b_pnch, int32_t c_stag, float fs,
    float *fc_out, float *r_out, uint32_t *m_out)
{
    float freq01 = (float)clamp(a_freq, 0, 127) * (1.0f / 127.0f);
    float pnch01 = (float)clamp(b_pnch, 0, 127) * (1.0f / 127.0f);
    float fc = 60.0f * fm_exp2f(freq01 * 7.0588937f);
    if (fc > fs * 0.44f) fc = fs * 0.44f;
    float r = 0.25f + 0.69f * pnch01;
    uint32_t m_stages = 4u + (uint32_t)((clamp(c_stag, 0, 127) * 28 + 63) / 127);
    if (m_stages > UL_DISPR_MAX_STAGES) m_stages = UL_DISPR_MAX_STAGES;
    if (fc_out) *fc_out = fc;
    if (r_out) *r_out = r;
    if (m_out) *m_out = m_stages;
}

/* Analytical group delay (ms) of M cascaded 2nd-order allpass stages (Valimaki et al., JAES 2010) */
static inline float ul_dispr_group_delay_ms(
    float fc_hz, float r, uint32_t stages, float freq_hz, float fs)
{
    if (fs <= 0.0f || stages == 0u) return 0.0f;
    float w0 = FM_TWO_PI * fc_hz / fs;
    float w  = FM_TWO_PI * freq_hz / fs;
    float num = 1.0f - r * r;
    float r2 = r * r;
    float d1 = 1.0f - 2.0f * r * fm_cosf(w - w0) + r2;
    float d2 = 1.0f - 2.0f * r * fm_cosf(w + w0) + r2;
    if (d1 < 1e-6f) d1 = 1e-6f;
    if (d2 < 1e-6f) d2 = 1e-6f;
    float tau_samp = (float)stages * (num / d1 + num / d2);
    return tau_samp * (1000.0f / fs);
}

#endif /* UNLEASHED_UL_FX_DISPR_H */
