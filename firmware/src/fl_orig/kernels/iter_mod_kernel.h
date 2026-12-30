/* SPDX-License-Identifier: MPL-2.0 OR GPL-3.0-only */
/* FL-Provenance: ORIGINAL_SOLO_AUTHORED */
/* Pure C11 multi-instance kernel: #93 ITER-MOD
 * Di Scipio Functional Iteration Synthesis + Lazzarini ModFM + Wavelet-Packet PM.
 * Zero dependency on core.h, dsp_float.h, or any GPL shell. */
#ifndef FL_ORIG_ITER_MOD_KERNEL_H
#define FL_ORIG_ITER_MOD_KERNEL_H

#include "../fl_orig_dsp.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    float ph;
    float mod_ph;
    flm_adaa2_t adaa_l, adaa_r;
    float dc_lx, dc_ly, dc_rx, dc_ry;
    float lp_l, lp_r;
    float f0;
    float vel_g;
    uint8_t active;
} fl_itm_voice_t;

static inline void fl_itm_note_on(fl_itm_voice_t *vs, uint8_t note, uint8_t vel)
{
    vs->f0 = 440.0f * flm_exp2f(((float)note - 69.0f) * (1.0f / 12.0f));
    vs->vel_g = 0.30f + 0.70f * ((float)(vel ? vel : 100u) * (1.0f / 127.0f));
    vs->ph = 0.0f;
    vs->mod_ph = 0.0f;
    flm_adaa2_init(&vs->adaa_l);
    flm_adaa2_init(&vs->adaa_r);
    vs->dc_lx = vs->dc_ly = vs->dc_rx = vs->dc_ry = 0.0f;
    vs->lp_l = vs->lp_r = 0.0f;
    vs->active = 1u;
}

static inline float fl_itm_sample(uint32_t mode, float ph, float mph, float r_idx, uint32_t iters, float asym)
{
    float s = flm_sin_turns(ph);
    float m = flm_sin_turns(mph);
    uint32_t k;
    switch (mode) {
    case 0u: {
        float x = s + asym * 0.35f * m;
        for (k = 0u; k < iters; k++) {
            float g = 0.25f + r_idx * (0.28f + 0.04f * (float)k);
            x = flm_sin_turns(x * g);
        }
        return x;
    }
    case 1u: {
        float k_fm = 0.2f + r_idx * 3.8f;
        float env = flm_expf(k_fm * (flm_sin_turns(mph + 0.25f) - 1.0f));
        float env2 = flm_expf(k_fm * 0.65f * (flm_sin_turns(mph + 0.25f + asym * 0.5f) - 1.0f));
        return flm_sin_turns(ph + 0.25f) * (0.65f * env + 0.35f * env2);
    }
    case 2u: {
        float win = 0.5f - 0.5f * flm_sin_turns(ph + 0.25f);
        float w1 = flm_sin_turns(ph * (1.0f + (float)iters) + r_idx * 0.45f * m);
        float w2 = flm_sin_turns(mph + asym * 0.5f * w1);
        return (w1 * win + 0.45f * w2 * (1.0f - win)) * 0.95f;
    }
    default: {
        float k_fm = 0.15f + r_idx * 2.4f;
        float mf = flm_sin_turns(ph + 0.25f) * flm_expf(k_fm * (flm_sin_turns(mph + 0.25f) - 1.0f));
        float x = mf + asym * 0.30f * s;
        for (k = 0u; k < (iters > 2u ? 2u : iters); k++)
            x = flm_sin_turns(x * (0.35f + r_idx * 0.32f));
        return x;
    }
    }
}

static inline void fl_itm_render_f32(
    fl_itm_voice_t *vs,
    const fl_orig_voice_in_t *in,
    float a0,
    float a1,
    float tgt_hz,
    float *out_l,
    float *out_r,
    uint32_t n)
{
    if (!vs || !vs->active || !in || !out_l || !out_r || n == 0u) return;
    if (a0 <= 1e-6f && a1 <= 1e-6f && !in->gate) return;

    uint32_t mode   = (uint32_t)flm_clampi(in->p[0], 0, 3);
    float r_idx     = (float)flm_clampi(in->p[1], 0, 127) * (1.0f / 127.0f);
    uint32_t iters  = 1u + (uint32_t)(flm_clampi(in->p[2], 0, 127) >> 5);
    float ratio     = 0.5f + (float)flm_clampi(in->p[3], 0, 127) * (7.5f / 127.0f);
    float asym      = (float)flm_clampi(in->p[4], 0, 127) * (1.0f / 127.0f);
    float damp01    = (float)flm_clampi(in->p[5], 0, 127) * (1.0f / 127.0f);
    float drv01     = (float)flm_clampi(in->p[6], 0, 127) * (1.0f / 127.0f);
    float spread    = (float)flm_clampi(in->p[7], 0, 127) * (1.0f / 127.0f);

    float da = (a1 - a0) / (float)n;
    float gain_cur = a0 * vs->vel_g;
    float gain_step = da * vs->vel_g;

    float fs = in->sample_rate > 1000.0f ? in->sample_rate : 44100.0f;
    float f0 = vs->f0;
    if (tgt_hz > 20.0f && tgt_hz < 6000.0f) f0 = tgt_hz;

    float dt_os = (f0 / fs) * 0.25f;
    float mdt_os = dt_os * ratio;
    float lp_c = flm_clampf(0.18f + (1.0f - damp01) * 0.72f, 0.06f, 0.94f);
    float drv_g = 1.0f + drv01 * 2.2f;
    float drv_comp = 1.0f / (1.0f + drv01 * 0.65f);

    float ph = vs->ph, mph = vs->mod_ph;
    float dclx = vs->dc_lx, dcly = vs->dc_ly, dcrx = vs->dc_rx, dcry = vs->dc_ry;
    float lpl = vs->lp_l, lpr = vs->lp_r;
    uint32_t i, os;
    int mono_fast = (spread <= 1e-4f);
    for (i = 0u; i < n; i++) {
        float sl = 0.0f, sr = 0.0f;
        for (os = 0u; os < 4u; os++) {
            float xl = fl_itm_sample(mode, ph, mph, r_idx, iters, asym) * drv_g;
            float yl_os = flm_softclip_adaa2(xl, &vs->adaa_l);
            sl += yl_os;
            if (mono_fast) {
                sr += yl_os;
            } else {
                float xr = fl_itm_sample(mode, ph, mph + spread * 0.12f, r_idx, iters, asym) * drv_g;
                sr += flm_softclip_adaa2(xr, &vs->adaa_r);
            }
            ph += dt_os; if (ph >= 1.0f) ph -= 1.0f;
            mph += mdt_os; if (mph >= 1.0f) mph -= 1.0f;
        }
        sl *= 0.25f * drv_comp;
        sr *= 0.25f * drv_comp;
        lpl += lp_c * (sl - lpl);
        lpr += lp_c * (sr - lpr);
        float yl = lpl - dclx + 0.996f * dcly; dclx = lpl; dcly = yl;
        float yr = lpr - dcrx + 0.996f * dcry; dcrx = lpr; dcry = yr;
        out_l[i] += yl * 0.85f * gain_cur;
        out_r[i] += yr * 0.85f * gain_cur;
        gain_cur += gain_step;
    }
    vs->ph = ph; vs->mod_ph = mph;
    vs->dc_lx = flm_flush(dclx); vs->dc_ly = flm_flush(dcly);
    vs->dc_rx = flm_flush(dcrx); vs->dc_ry = flm_flush(dcry);
    vs->lp_l = flm_flush(lpl); vs->lp_r = flm_flush(lpr);
}

#ifdef __cplusplus
}
#endif

#endif /* FL_ORIG_ITER_MOD_KERNEL_H */
