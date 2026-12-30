/* SPDX-License-Identifier: MPL-2.0 OR GPL-3.0-only */
/* FL-Provenance: ORIGINAL_SOLO_AUTHORED */
/* Pure C11 multi-instance #58 FRODHES Physical-Modeling Electric Piano & Mallet Kernel.
 *   - 10 models: MK1 TINE, DYNO, WURLI, VIBES, MARIMBA, CLAV D6, PIANET, CELESTA, RMI368X, TINE-FM
 *   - Nonlinear Hertzian felt/brass hammer exciter
 *   - 10-mode 4-lane SIMD damped complex-phasor resonator
 *   - 2x oversampled velocity-sensitive asymmetric pickup nonlinearity + ADAA2 + HIIR
 *   - Key-tracked ZDF tone filter + motor tremolo / suitcase stereo autopan
 * Zero mutable globals, zero heap, zero dependency on Felucca core headers. */
#ifndef FL_ORIG_FRODHES_KERNEL_H
#define FL_ORIG_FRODHES_KERNEL_H

#include "../fl_orig_dsp.h"

#ifdef __cplusplus
extern "C" {
#endif

#define FL_FRODHES_MODES 10u

enum {
    FL_FRD_MDL_MK1 = 0,
    FL_FRD_MDL_DYNO,
    FL_FRD_MDL_WURLI,
    FL_FRD_MDL_VIBES,
    FL_FRD_MDL_MARIMBA,
    FL_FRD_MDL_CLAV,
    FL_FRD_MDL_PIANET,
    FL_FRD_MDL_CELESTA,
    FL_FRD_MDL_RMI368X,
    FL_FRD_MDL_TINEFM,
    FL_FRD_MDL_N
};

typedef struct {
    float ratio[FL_FRODHES_MODES];
    float amp[FL_FRODHES_MODES];
    float decay[FL_FRODHES_MODES];
    float asym;
    float click_lvl;
    float mono_trem;
    float pan_trem;
    float out_gain;
} fl_frodhes_spec_t;

static const fl_frodhes_spec_t FL_FRODHES_SPEC[FL_FRD_MDL_N] = {
    { { 1.000f, 2.001f, 3.005f, 4.012f, 6.267f, 7.015f, 11.18f, 15.62f, 17.55f, 22.80f },
      { 0.86f,  0.34f,  0.16f,  0.12f,  0.22f,  0.34f,  0.22f,  0.12f,  0.09f,  0.06f  },
      { 1.05f,  0.62f,  0.42f,  0.32f,  0.26f,  0.22f,  0.16f,  0.12f,  0.09f,  0.065f },
      0.32f, 0.16f, 0.34f, 0.66f, 0.90f },
    { { 1.000f, 2.002f, 3.010f, 4.085f, 6.280f, 8.320f, 10.65f, 13.85f, 17.58f, 21.90f },
      { 0.78f,  0.40f,  0.18f,  0.42f,  0.24f,  0.36f,  0.20f,  0.14f,  0.10f,  0.07f  },
      { 1.05f,  0.70f,  0.46f,  0.34f,  0.28f,  0.24f,  0.17f,  0.13f,  0.095f, 0.070f },
      0.26f, 0.22f, 0.32f, 0.68f, 0.88f },
    { { 1.000f, 2.004f, 2.985f, 4.420f, 5.840f, 7.620f, 9.150f, 12.40f, 16.25f, 20.50f },
      { 0.88f,  0.20f,  0.44f,  0.18f,  0.30f,  0.16f,  0.18f,  0.11f,  0.08f,  0.05f  },
      { 0.90f,  0.58f,  0.46f,  0.28f,  0.20f,  0.14f,  0.10f,  0.075f, 0.055f, 0.040f },
      0.46f, 0.24f, 0.78f, 0.22f, 0.88f },
    { { 1.000f, 2.000f, 3.998f, 6.240f, 8.930f, 9.960f, 12.15f, 14.80f, 18.20f, 21.40f },
      { 0.92f,  0.12f,  0.34f,  0.22f,  0.14f,  0.18f,  0.10f,  0.08f,  0.06f,  0.04f  },
      { 1.25f,  0.60f,  0.44f,  0.18f,  0.14f,  0.16f,  0.09f,  0.065f, 0.045f, 0.032f },
      0.08f, 0.12f, 0.76f, 0.24f, 0.90f },
    { { 1.000f, 2.758f, 3.988f, 5.420f, 7.120f, 9.450f, 11.80f, 14.20f, 17.50f, 20.80f },
      { 0.96f,  0.26f,  0.32f,  0.20f,  0.12f,  0.09f,  0.06f,  0.05f,  0.03f,  0.02f  },
      { 0.45f,  0.11f,  0.16f,  0.065f, 0.048f, 0.036f, 0.026f, 0.020f, 0.015f, 0.012f },
      0.08f, 0.26f, 0.68f, 0.32f, 1.00f },
    { { 1.000f, 2.004f, 3.012f, 4.028f, 5.048f, 6.075f, 7.110f, 8.150f, 9.210f, 11.35f },
      { 0.62f,  0.48f,  0.42f,  0.34f,  0.28f,  0.24f,  0.20f,  0.16f,  0.13f,  0.09f  },
      { 0.56f,  0.44f,  0.36f,  0.30f,  0.24f,  0.20f,  0.16f,  0.13f,  0.10f,  0.075f },
      0.54f, 0.32f, 0.20f, 0.16f, 0.88f },
    { { 1.000f, 2.000f, 3.003f, 4.010f, 5.950f, 7.120f, 8.850f, 10.60f, 13.10f, 16.40f },
      { 0.90f,  0.28f,  0.34f,  0.18f,  0.14f,  0.10f,  0.07f,  0.05f,  0.035f, 0.025f },
      { 0.82f,  0.54f,  0.40f,  0.26f,  0.18f,  0.13f,  0.09f,  0.065f, 0.048f, 0.035f },
      0.20f, 0.04f, 0.52f, 0.34f, 0.92f },
    { { 1.000f, 2.000f, 2.756f, 4.000f, 5.404f, 6.810f, 8.930f, 11.20f, 14.40f, 18.20f },
      { 0.78f,  0.36f,  0.44f,  0.28f,  0.32f,  0.18f,  0.16f,  0.12f,  0.09f,  0.06f  },
      { 0.96f,  0.58f,  0.48f,  0.34f,  0.28f,  0.20f,  0.15f,  0.11f,  0.08f,  0.06f  },
      0.10f, 0.18f, 0.24f, 0.44f, 0.88f },
    { { 1.000f, 2.000f, 3.000f, 4.002f, 5.004f, 6.008f, 8.010f, 9.015f, 12.02f, 16.03f },
      { 0.72f,  0.56f,  0.24f,  0.48f,  0.14f,  0.30f,  0.24f,  0.10f,  0.14f,  0.08f  },
      { 0.86f,  0.72f,  0.48f,  0.58f,  0.32f,  0.42f,  0.34f,  0.24f,  0.22f,  0.16f  },
      0.38f, 0.28f, 0.18f, 0.16f, 0.86f },
    { { 1.000f, 2.000f, 3.000f, 7.000f, 11.00f, 13.00f, 14.01f, 15.02f, 19.04f, 23.08f },
      { 0.82f,  0.30f,  0.22f,  0.38f,  0.20f,  0.16f,  0.24f,  0.12f,  0.09f,  0.06f  },
      { 1.02f,  0.66f,  0.48f,  0.28f,  0.22f,  0.18f,  0.16f,  0.12f,  0.09f,  0.06f  },
      0.16f, 0.20f, 0.28f, 0.56f, 0.88f },
};

typedef struct {
    float         re[FL_FRODHES_MODES];
    float         im[FL_FRODHES_MODES];
    float         cs[FL_FRODHES_MODES];
    float         sn[FL_FRODHES_MODES];
    float         rad[FL_FRODHES_MODES];
    float         mgain[FL_FRODHES_MODES];
    float         ham_pos;
    float         ham_step;
    float         ham_amp;
    float         ham_click;
    float         svf_s1, svf_s2;
    float         dc_x, dc_y;
    float         adaa_pk_x1, adaa_pk_F1;
    float         adaa_out_x1, adaa_out_F1;
    float         sum_prev;
    flm_hiir_2x_t hiir;
    flm_adaa2_t   adaa2_pk;
    flm_adaa2_t   adaa2_out;
    uint32_t      cached_inc;
    float         cached_hard, cached_bell, cached_dec;
    float         vel01;
    float         ham_click_lp;
    flm_hiir_2x_t hiir_up;
    uint32_t      rng;
    uint8_t       model;
    uint8_t       cached_model;
    uint8_t       inited;
    uint8_t       damper_fired;
} fl_frodhes_vst_t;

static inline float fl_frodhes_flushf(float x)
{
    if (!(x >= -16.0f && x <= 16.0f)) return 0.0f;
    return flm_flush(x);
}

static inline uint32_t fl_frodhes_rng(uint32_t *s)
{
    uint32_t x = *s ? *s : 0x46524F44u;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *s = x;
    return x;
}

static inline void fl_frodhes_setup_modes(fl_frodhes_vst_t *vs, float fs, uint32_t model,
                                          float f0_hz, float hard01, float bell01, float dec01)
{
    const fl_frodhes_spec_t *sp = &FL_FRODHES_SPEC[model % FL_FRD_MDL_N];
    float f_clamped = (f0_hz > 25.0f ? f0_hz : 25.0f);
    float key_ratio = flm_clampf(261.63f / f_clamped, 0.16f, 3.6f);
    float base_tau  = (0.34f + 4.80f * dec01 * dec01) * flm_powf(key_ratio, 0.68f);
    float hi_reg_atten = flm_clampf(flm_powf(key_ratio, 0.42f), 0.38f, 1.85f);
    float inv_fs    = 1.0f / fs;

    for (uint32_t k = 0u; k < FL_FRODHES_MODES; k++) {
        float fk = f0_hz * sp->ratio[k];
        float nyq = fs * 0.44f;
        float nyq_atten = 1.0f;
        if (fk > fs * 0.36f)
            nyq_atten = flm_clampf((nyq - fk) / (fs * 0.08f), 0.0f, 1.0f);
        if (fk > nyq) fk = nyq;
        float w = FLM_TAU * fk * inv_fs;
        vs->cs[k] = flm_cosf(w);
        vs->sn[k] = flm_sinf(w);

        float tau = base_tau * sp->decay[k];
        if (k >= 2u) tau *= (0.85f + 0.65f * bell01) * hi_reg_atten;
        if (tau < 0.014f) tau = 0.014f;
        vs->rad[k] = flm_expf(-inv_fs / tau);

        float g = sp->amp[k];
        if (k == 1u) g *= (0.72f + 0.65f * bell01);
        else if (k >= 2u) g *= (0.25f + 1.50f * bell01) * (0.58f + 0.85f * hard01);
        vs->mgain[k] = g * nyq_atten;
    }
}

static inline void fl_frodhes_note_on(fl_frodhes_vst_t *vs, float fs, uint32_t model,
                                      float hard01, int16_t hard_raw, float bell01, float dec01,
                                      float vel01_in, uint32_t seed, float f0_hz, uint32_t cached_inc)
{
    if (!vs->inited || vs->model != (uint8_t)model) {
        memset(vs, 0, sizeof(*vs));
        vs->inited = 1u;
        flm_hiir_2x_init(&vs->hiir);
        flm_hiir_2x_init(&vs->hiir_up);
        flm_adaa2_init(&vs->adaa2_pk);
        flm_adaa2_init(&vs->adaa2_out);
    } else {
        for (uint32_t k = 0u; k < FL_FRODHES_MODES; k++) {
            vs->re[k] *= 0.35f;
            vs->im[k] *= 0.35f;
        }
        vs->svf_s1 = 0.0f; vs->svf_s2 = 0.0f;
        vs->dc_x = 0.0f; vs->dc_y = 0.0f;
        flm_hiir_2x_init(&vs->hiir);
        flm_hiir_2x_init(&vs->hiir_up);
        flm_adaa2_init(&vs->adaa2_pk);
        flm_adaa2_init(&vs->adaa2_out);
    }
    vs->model = (uint8_t)model;
    float vel01 = (hard_raw < 24) ? (0.65f + 0.35f * vel01_in) : vel01_in;
    vs->vel01 = vel01;
    vs->rng = seed ? seed : 0x46524401u;

    fl_frodhes_setup_modes(vs, fs, model, f0_hz, hard01, bell01, dec01);
    vs->cached_model = (uint8_t)model;
    vs->cached_inc   = cached_inc;
    vs->cached_hard  = hard01;
    vs->cached_bell  = bell01;
    vs->cached_dec   = dec01;

    float contact_ms = (3.8f - 2.4f * hard01) * (1.0f - 0.35f * vel01);
    if (model == FL_FRD_MDL_MARIMBA || model == FL_FRD_MDL_CLAV) contact_ms *= 0.70f;
    else if (model == FL_FRD_MDL_CELESTA) contact_ms *= 0.62f;
    else if (model == FL_FRD_MDL_DYNO) contact_ms *= 0.82f;
    if (contact_ms < 0.45f) contact_ms = 0.45f;
    float contact_smp = contact_ms * 0.001f * fs;
    vs->ham_pos   = 0.0f;
    vs->ham_step  = 1.0f / contact_smp;
    float norm_c = 18.0f / (contact_smp > 18.0f ? contact_smp : 18.0f);
    vs->ham_amp   = flm_powf(vel01, 1.15f) * (0.72f + 0.42f * hard01) * norm_c;
    vs->ham_click = FL_FRODHES_SPEC[model % FL_FRD_MDL_N].click_lvl * (0.35f + 0.85f * hard01) * vel01;
}

static inline void fl_frodhes_render_voice_f32(fl_frodhes_vst_t *vs, float fs, uint32_t model,
                                               float hard01, int16_t hard_raw, float bell01, float dec01,
                                               float tone_p, float drv01, uint32_t base_inc,
                                               float f0_hz_blk, uint8_t gate, uint8_t stage,
                                               float *out_y, uint32_t n)
{
    if (!vs || !out_y || n == 0u) return;
    const fl_frodhes_spec_t *sp = &FL_FRODHES_SPEC[model % FL_FRD_MDL_N];

    if (vs->cached_model != (uint8_t)model || vs->cached_inc != base_inc ||
        flm_fabsf(vs->cached_hard - hard01) > 1e-4f ||
        flm_fabsf(vs->cached_bell - bell01) > 1e-4f ||
        flm_fabsf(vs->cached_dec  - dec01)  > 1e-4f) {
        float f0_hz = ((float)base_inc * (1.0f / 4294967296.0f)) * fs;
        fl_frodhes_setup_modes(vs, fs, model, f0_hz, hard01, bell01, dec01);
        vs->cached_model = (uint8_t)model;
        vs->cached_inc   = base_inc;
        vs->cached_hard  = hard01;
        vs->cached_bell  = bell01;
        vs->cached_dec   = dec01;
    }

    float tone01 = tone_p * (1.0f / 127.0f);
    float mdl_fc_mul = (model == FL_FRD_MDL_DYNO)    ? 1.45f
                     : (model == FL_FRD_MDL_CELESTA) ? 1.60f
                     : (model == FL_FRD_MDL_CLAV)    ? 1.35f
                     : (model == FL_FRD_MDL_VIBES)   ? 1.10f
                     : (model == FL_FRD_MDL_WURLI)   ? 0.92f
                     : (model == FL_FRD_MDL_MARIMBA) ? 0.62f
                     : 1.00f;
    float fc_hz = 190.0f * mdl_fc_mul * flm_exp2f(tone01 * 6.4f);
    if (fc_hz > fs * 0.42f) fc_hz = fs * 0.42f;
    float g_svf = flm_tanf(FLM_PI * fc_hz / fs);
    float k_svf = (model == FL_FRD_MDL_CLAV)    ? 0.95f
                : (model == FL_FRD_MDL_DYNO)    ? 1.05f
                : (model == FL_FRD_MDL_WURLI)   ? 1.18f
                : (model == FL_FRD_MDL_CELESTA) ? 1.20f
                : (model == FL_FRD_MDL_MARIMBA) ? 1.45f
                : (model == FL_FRD_MDL_VIBES)   ? 1.50f
                : 1.38f;
    float a1_svf = 1.0f / (1.0f + g_svf * (g_svf + k_svf));
    float a2_svf = g_svf * a1_svf;
    float a3_svf = g_svf * a2_svf;

    float vel_bark   = 0.55f + 0.55f * vs->vel01;
    float pickup_drv = (0.48f + 1.85f * drv01 * drv01) * vel_bark;
    float asym_bias  = sp->asym * (drv01 * (0.15f + 0.85f * drv01)) * (vs->vel01 * vs->vel01);
    float drv_comp   = 1.0f / (1.0f + 0.35f * drv01);
    float trb_taper  = (f0_hz_blk > 523.0f) ? flm_clampf(1.0f - (f0_hz_blk - 523.0f) / 1500.0f, 0.15f, 1.0f) : 1.0f;
    float asym_eff   = asym_bias * trb_taper;

    float svf_s1 = vs->svf_s1, svf_s2 = vs->svf_s2;
    float dc_x = vs->dc_x, dc_y = vs->dc_y;

    for (uint32_t i = 0u; i < n; i++) {
        float ex = 0.0f, ex_hi = 0.0f;
        if (vs->ham_pos < 1.0f) {
            float u = vs->ham_pos;
            float s = flm_sin_pi(u * FLM_PI);
            float pulse = s * s;
            float wn = ((int32_t)(fl_frodhes_rng(&vs->rng) >> 16) - 32768) * (1.0f / 32768.0f);
            vs->ham_click_lp += (0.20f + 0.36f * hard01) * (wn - vs->ham_click_lp);
            float mallet = vs->ham_click_lp * vs->ham_click * (1.0f - u);
            ex = pulse * vs->ham_amp * 0.28f + mallet * 0.055f;
            if (u < 0.35f) {
                float u3 = u * (1.0f / 0.35f);
                float sh = flm_sin_pi(u3 * FLM_PI);
                ex_hi = (sh * sh * vs->ham_amp * 0.24f + mallet * 0.08f) * (0.45f + 0.90f * hard01);
            }
            vs->ham_pos += vs->ham_step;
        }

        float ex_lo = ex, ex_md = ex * (0.65f + 0.75f * hard01);
        float ex_hi_m = ex * (0.65f + 0.85f * hard01) + ex_hi * (0.55f + 0.95f * bell01);
        FL_ALIGN16 float ex_buf[4] = { ex_lo, ex_lo, ex_md, ex_hi_m };
        fl_f32x4_t v_ex_hi = fl_vsplat4(ex_hi_m);
        fl_f32x4_t v_sum = fl_vsplat4(0.0f);
        uint32_t k;
        for (k = 0u; k + 4u <= FL_FRODHES_MODES; k += 4u) {
            fl_f32x4_t v_re  = fl_vloadu4(&vs->re[k]);
            fl_f32x4_t v_im  = fl_vloadu4(&vs->im[k]);
            fl_f32x4_t v_cs  = fl_vloadu4(&vs->cs[k]);
            fl_f32x4_t v_sn  = fl_vloadu4(&vs->sn[k]);
            fl_f32x4_t v_rad = fl_vloadu4(&vs->rad[k]);
            fl_f32x4_t v_mg  = fl_vloadu4(&vs->mgain[k]);
            fl_f32x4_t v_ek  = (k == 0u) ? fl_vload4(ex_buf) : v_ex_hi;
            fl_f32x4_t v_rn  = fl_vfma4(v_rad, fl_vsub4(fl_vmul4(v_cs, v_re), fl_vmul4(v_sn, v_im)), v_ek);
            fl_f32x4_t v_in  = fl_vmul4(v_rad, fl_vfma4(v_sn, v_re, fl_vmul4(v_cs, v_im)));
            fl_vstoreu4(&vs->re[k], v_rn);
            fl_vstoreu4(&vs->im[k], v_in);
            v_sum = fl_vfma4(v_rn, v_mg, v_sum);
        }
        float sum = fl_vhsum4(v_sum);
        for (; k < FL_FRODHES_MODES; k++) {
            float re_n = vs->rad[k] * (vs->cs[k] * vs->re[k] - vs->sn[k] * vs->im[k]) + ex_hi_m;
            float im_n = vs->rad[k] * (vs->sn[k] * vs->re[k] + vs->cs[k] * vs->im[k]);
            vs->re[k] = re_n;
            vs->im[k] = im_n;
            sum += re_n * vs->mgain[k];
        }
        sum *= 0.62f;

        float sum_up[2];
        flm_hiir_2x_up(&vs->hiir_up, sum, &sum_up[0], &sum_up[1]);
        float s0 = sum_up[0] * pickup_drv;
        float s1 = sum_up[1] * pickup_drv;
        float a0 = asym_eff * (s0 * s0) / (1.0f + 0.65f * s0 * s0);
        float a1 = asym_eff * (s1 * s1) / (1.0f + 0.65f * s1 * s1);
        float p0 = flm_softclip_adaa2(s0 + a0, &vs->adaa2_pk) * drv_comp;
        float p1 = flm_softclip_adaa2(s1 + a1, &vs->adaa2_pk) * drv_comp;
        float picked = flm_hiir_2x_down(&vs->hiir, p0, p1);

        float v3 = picked - svf_s2;
        float v1 = a1_svf * svf_s1 + a2_svf * v3;
        float v2 = svf_s2 + a2_svf * svf_s1 + a3_svf * v3;
        svf_s1 = 2.0f * v1 - svf_s1;
        svf_s2 = 2.0f * v2 - svf_s2;
        float pres_g = (model == FL_FRD_MDL_WURLI)   ? 0.28f
                     : (model == FL_FRD_MDL_CLAV)    ? 0.26f
                     : (model == FL_FRD_MDL_DYNO)    ? 0.22f
                     : (model == FL_FRD_MDL_CELESTA) ? 0.18f
                     : (model == FL_FRD_MDL_MK1 || model == FL_FRD_MDL_PIANET) ? 0.12f
                     : 0.0f;
        float filtered = v2 + pres_g * v1;
        if (model == FL_FRD_MDL_CLAV) {
            uint32_t pk_sel = (uint32_t)(flm_clampi(hard_raw, 0, 127) >> 5) & 3u;
            float comb_w = (pk_sel == 0u) ? 0.16f : (pk_sel == 1u ? 0.28f : (pk_sel == 2u ? -0.22f : 0.36f));
            filtered += 0.22f * (picked - v2) + comb_w * (v1 - v2);
        }
        if (gate) {
            vs->damper_fired = 0u;
        } else if (!vs->damper_fired && stage == 4u && model <= FL_FRD_MDL_CLAV) {
            float dm = 0.015f * (float)(16u - (i & 15u)) * (1.0f / 16.0f);
            filtered += dm * flm_sin_turns((float)i * 0.08f);
            if (i >= 15u || i + 1u >= n) vs->damper_fired = 1u;
        }

        float dc = filtered - dc_x + 0.9965f * dc_y;
        dc_x = filtered;
        dc_y = dc;
        float y = flm_softclip_adaa2(dc * sp->out_gain * 0.72f, &vs->adaa2_out);
        out_y[i] = flm_clampf(y, -1.0f, 1.0f);
    }

    for (uint32_t k = 0u; k < FL_FRODHES_MODES; k++) {
        vs->re[k] = fl_frodhes_flushf(vs->re[k]);
        vs->im[k] = fl_frodhes_flushf(vs->im[k]);
    }
    vs->svf_s1 = fl_frodhes_flushf(svf_s1);
    vs->svf_s2 = fl_frodhes_flushf(svf_s2);
    vs->dc_x   = fl_frodhes_flushf(dc_x);
    vs->dc_y   = fl_frodhes_flushf(dc_y);
}

#ifdef __cplusplus
}
#endif

#endif /* FL_ORIG_FRODHES_KERNEL_H */
