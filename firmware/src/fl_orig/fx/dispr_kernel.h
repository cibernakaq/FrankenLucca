/* SPDX-License-Identifier: MPL-2.0 OR GPL-3.0-only */
/* FL-Provenance: ORIGINAL_SOLO_AUTHORED */
/* Pure C11 multi-instance #60 IT_DISPR: Cascaded 2nd-Order Allpass Phase Disperser.
 * Peer-reviewed basis:
 *   - Valimaki, Abel & Smith, "Spectral Delay Filters," JAES 57(7/8), 2009.
 *   - Valimaki, Parker & Abel, "Parametric Spring Reverberation Effect," JAES 58(7/8), 2010.
 *   - Abel & Berners, "A Technique for Designing Higher-Order Allpass Filters," DAFx-06, 2006.
 * Zero dependency on core.h, dsp_float.h, ul_dsp_compat.h, or any Felucca global. */
#ifndef FL_ORIG_FX_DISPR_H
#define FL_ORIG_FX_DISPR_H

#include <stdint.h>
#include <string.h>
#include "../fl_orig_math.h"

#ifdef __cplusplus
extern "C" {
#endif

#define FL_DISPR_MAX_STAGES 32u

typedef struct {
    float   z1[FL_DISPR_MAX_STAGES];
    float   z2[FL_DISPR_MAX_STAGES];
    float   b1_sm;
    float   b2_sm;
    uint8_t inited;
} fl_dispr_st_t;

static inline void fl_dispr_reset(fl_dispr_st_t *st)
{
    memset(st, 0, sizeof(*st));
}

static inline void fl_dispr_params_from_abc(
    int32_t a_freq, int32_t b_pnch, int32_t c_stag, float fs,
    float *fc_out, float *r_out, uint32_t *m_out)
{
    float freq01 = (float)flm_clampi(a_freq, 0, 127) * (1.0f / 127.0f);
    float pnch01 = (float)flm_clampi(b_pnch, 0, 127) * (1.0f / 127.0f);
    float fc = 60.0f * flm_exp2f(freq01 * 7.0588937f);
    if (fc > fs * 0.44f) fc = fs * 0.44f;
    float r = 0.25f + 0.69f * pnch01;
    uint32_t m_stages = 4u + (uint32_t)((flm_clampi(c_stag, 0, 127) * 28 + 63) / 127);
    if (m_stages > FL_DISPR_MAX_STAGES) m_stages = FL_DISPR_MAX_STAGES;
    if (fc_out) *fc_out = fc;
    if (r_out) *r_out = r;
    if (m_out) *m_out = m_stages;
}

static inline float fl_dispr_group_delay_ms(
    float fc_hz, float r, uint32_t stages, float freq_hz, float fs)
{
    if (fs <= 0.0f || stages == 0u) return 0.0f;
    float w0 = FLM_TAU * fc_hz / fs;
    float w  = FLM_TAU * freq_hz / fs;
    float num = 1.0f - r * r;
    float r2 = r * r;
    float d1 = 1.0f - 2.0f * r * flm_cosf(w - w0) + r2;
    float d2 = 1.0f - 2.0f * r * flm_cosf(w + w0) + r2;
    if (d1 < 1e-6f) d1 = 1e-6f;
    if (d2 < 1e-6f) d2 = 1e-6f;
    float tau_samp = (float)stages * (num / d1 + num / d2);
    return tau_samp * (1000.0f / fs);
}

static inline void fl_dispr_process_q15(
    fl_dispr_st_t *st, int32_t *b, uint32_t n, float fs,
    int32_t a_freq, int32_t b_pnch, int32_t c_stag,
    int32_t *sw, int32_t tw, int32_t sl_slope)
{
    const float inv_fs = 1.0f / fs;
    float fc, r;
    uint32_t m_stages;
    fl_dispr_params_from_abc(a_freq, b_pnch, c_stag, fs, &fc, &r, &m_stages);
    float w0 = FLM_TAU * fc * inv_fs;
    float b1_t = -2.0f * r * flm_cosf(w0);
    float b2_t = r * r;

    if (!st->inited) {
        st->b1_sm = b1_t;
        st->b2_sm = b2_t;
        st->inited = 1u;
    }

    const float slew_k = 1.0f / (0.003f * fs);
    for (uint32_t i = 0u; i < n; i++) {
        int32_t xi = b[i];
        float v = (float)xi * (1.0f / 32768.0f);
        *sw += flm_clampi(tw - *sw, -sl_slope, sl_slope);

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
        float wet = flm_clampf(v, -4.0f, 4.0f);
        int32_t yi = flm_clampi((int32_t)(wet * 32768.0f), -262144, 262144);
        b[i] = xi + (int32_t)(((int64_t)(yi - xi) * *sw) >> 15);
    }

    for (uint32_t s = 0u; s < m_stages; s++) {
        st->z1[s] = flm_flush(st->z1[s]);
        st->z2[s] = flm_flush(st->z2[s]);
    }
    st->b1_sm = flm_flush(st->b1_sm);
    st->b2_sm = flm_flush(st->b2_sm);
}

static inline void fl_dispr_process_f32(
    fl_dispr_st_t *st, float *buf, uint32_t n, float fs,
    int32_t a_freq, int32_t b_pnch, int32_t c_stag, float wet_mix)
{
    const float inv_fs = 1.0f / fs;
    float fc, r;
    uint32_t m_stages;
    fl_dispr_params_from_abc(a_freq, b_pnch, c_stag, fs, &fc, &r, &m_stages);
    float w0 = FLM_TAU * fc * inv_fs;
    float b1_t = -2.0f * r * flm_cosf(w0);
    float b2_t = r * r;
    float w = flm_clampf(wet_mix, 0.0f, 1.0f);
    float d = 1.0f - w;

    if (!st->inited) {
        st->b1_sm = b1_t;
        st->b2_sm = b2_t;
        st->inited = 1u;
    }

    const float slew_k = 1.0f / (0.003f * fs);
    for (uint32_t i = 0u; i < n; i++) {
        float x = buf[i];
        float v = x;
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
        buf[i] = d * x + w * flm_clampf(v, -4.0f, 4.0f);
    }

    for (uint32_t s = 0u; s < m_stages; s++) {
        st->z1[s] = flm_flush(st->z1[s]);
        st->z2[s] = flm_flush(st->z2[s]);
    }
    st->b1_sm = flm_flush(st->b1_sm);
    st->b2_sm = flm_flush(st->b2_sm);
}

#ifdef __cplusplus
}
#endif

#endif /* FL_ORIG_FX_DISPR_H */
