/* SPDX-License-Identifier: MPL-2.0 OR GPL-3.0-only */
/* FL-Provenance: ORIGINAL_SOLO_AUTHORED */
/* Pure C11 multi-instance kernel: #65 PULSAR v2
 * Curtis Roads / IRCAM FOF & Microsound Pulsar Synthesis:
 *   - 2-slot overlapping grain pool per voice
 *   - Multi-waveform pulsaret morph (Sine -> Tri -> Saw-Fold -> BL Pulse -> FM-Pulsaret)
 *   - Continuous 5-window envelope morph (Hann -> Sinc -> Gaussian -> Exp-FOF -> Tukey)
 *   - 8 Modes: PULSAR, FOF, VOSIM, STOCH, GLISS, DUAL-F, VOWEL-3F, BURST-SUB
 *   - 2x-oversampled HIIR + ADAA2 cubic soft-clip drive stage (ADAA1 tanh on __PI32V2__)
 * Zero dependency on core.h, dsp_float.h, or any GPL shell; zero mutable static globals. */
#ifndef FL_ORIG_PULSAR_KERNEL_H
#define FL_ORIG_PULSAR_KERNEL_H

#include "../fl_orig_dsp.h"

#ifdef __cplusplus
extern "C" {
#endif

enum {
    FL_PLS_PULSAR = 0,
    FL_PLS_FOF,
    FL_PLS_VOSIM,
    FL_PLS_STOCH_MASK,
    FL_PLS_GLISS,
    FL_PLS_DUAL_FORM,
    FL_PLS_VOWEL_3F,
    FL_PLS_BURST_SUB,
    FL_PLS_MODE_N
};

/* Absolute-frequency (Hz) A-E-I-O-U triple formant table for VOWEL-3F */
static const float FL_PULSAR_VOWEL_F[5][3] = {
    { 730.0f, 1090.0f, 2440.0f }, /* A (/a/) */
    { 530.0f, 1840.0f, 2480.0f }, /* E (/e/) */
    { 270.0f, 2290.0f, 3010.0f }, /* I (/i/) */
    { 570.0f,  840.0f, 2410.0f }, /* O (/o/) */
    { 300.0f,  870.0f, 2240.0f }, /* U (/u/) */
};

typedef struct {
    float   u;          /* Normalized grain envelope phase [0, 1) */
    float   span;       /* Grain duration in fundamental periods */
    float   fph_l;      /* Left/primary formant phase [0, 1) */
    float   fph_r;      /* Right/offset formant phase [0, 1) */
    float   fph2;       /* Secondary formant F2 phase [0, 1) */
    float   fph3;       /* Tertiary formant F3 phase [0, 1) */
    float   j_frm;      /* Per-grain formant jitter multiplier */
    float   shim;       /* Per-grain stochastic amplitude shimmer */
    uint8_t active;     /* 1 = grain slot currently sounding */
} fl_pulsar_grain_slot_t;

typedef struct {
    float                  ph;             /* Fundamental period phase [0, 1) */
    fl_pulsar_grain_slot_t slot[2];        /* 2-slot overlapping grain pool */
    uint8_t                cur_slot;       /* Most recently triggered slot */
    flm_tpt_smooth_t       sm_duty;        /* TPT-smoothed duty ratio */
    flm_tpt_smooth_t       sm_form;        /* TPT-smoothed formant ratio */
    float                  dc_xl, dc_yl;
    float                  dc_xr, dc_yr;
#if !defined(__PI32V2__)
    flm_hiir_2x_t          hiir_l_up;
    flm_hiir_2x_t          hiir_l_dn;
    flm_hiir_2x_t          hiir_r_up;
    flm_hiir_2x_t          hiir_r_dn;
    flm_adaa2_t            adaa_drv_l;
    flm_adaa2_t            adaa_drv_r;
#else
    float                  adaa_l_x1, adaa_l_F1;
    float                  adaa_r_x1, adaa_r_F1;
#endif
    uint32_t               rng;
    uint32_t               grain_idx;
    float                  grain_j_per;    /* Per-grain period jitter multiplier */
    float                  grain_j_frm;    /* Per-grain formant jitter multiplier */
    float                  grain_shim;     /* Per-grain stochastic amplitude shimmer */
    float                  sub_ph;         /* Subharmonic oscillator phase for BURST-SUB */
    uint8_t                grain_masked;   /* 1 = current grain dropped out */
    uint8_t                inited;
} fl_pulsar_vst_t;

typedef struct {
    float    wave[64];
    float    spec[8];
    float    duty01;
    float    formant_ratio;
    float    drive01;
    uint32_t mask_hist;
    uint8_t  mode;
    uint8_t  active;
} fl_pulsar_vis_out_t;

static inline float fl_pulsar_flushf(float x)
{
    if (!(x >= -16.0f && x <= 16.0f))
        return 0.0f;
    return flm_flush(x);
}

static inline uint32_t fl_pulsar_rng(uint32_t *s)
{
    uint32_t x = *s ? *s : 0x50554C53u;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *s = x;
    return x;
}

static inline float fl_pulsar_rand01(uint32_t *s)
{
    return (float)(fl_pulsar_rng(s) >> 8) * (1.0f / 16777216.0f);
}

static inline float fl_pulsar_rand_bi(uint32_t *s)
{
    return fl_pulsar_rand01(s) * 2.0f - 1.0f;
}

static inline float fl_pulsar_wrap01(float x)
{
    x -= flm_floorf(x);
    if (x < 0.0f) x += 1.0f;
    if (x >= 1.0f) x -= 1.0f;
    return x;
}

/* Fast portable single-precision sin(2*pi*ph) matching fl_vsin_turns4 (<1e-6 error). */
static inline float fl_pulsar_sin_turns_fast(float ph)
{
    float x = (ph - flm_floorf(ph + 0.5f)) * FLM_TAU;
    float x2 = x * x;
    float p = 1.345176048e-10f;
    p = p * x2 - 2.467706523e-08f;
    p = p * x2 + 2.752946668e-06f;
    p = p * x2 - 1.984015614e-04f;
    p = p * x2 + 8.333310417e-03f;
    p = p * x2 - 1.666666459e-01f;
    p = p * x2 + 9.999999946e-01f;
    return p * x;
}

static inline float fl_pulsar_cos_turns_fast(float ph)
{
    return fl_pulsar_sin_turns_fast(ph + 0.25f);
}

static inline float fl_pulsar_exp_fast(float x)
{
    fl_f32x4_t v = fl_vexp_4(fl_vsplat4(x));
    FL_ALIGN16 float a[4] = {0.0f, 0.0f, 0.0f, 0.0f};
    fl_vstore4(a, v);
    return a[0];
}

static inline fl_f32x4_t fl_pulsar_vcos_turns4(fl_f32x4_t ph)
{
    return fl_vsin_turns4(fl_vadd4(ph, fl_vsplat4(0.25f)));
}

static inline fl_f32x4_t fl_pulsar_vpolyblep4(fl_f32x4_t t, fl_f32x4_t dt)
{
    const fl_f32x4_t v_0 = fl_vsplat4(0.0f);
    const fl_f32x4_t v_1 = fl_vsplat4(1.0f);
    const fl_f32x4_t v_eps = fl_vsplat4(1e-6f);
    fl_f32x4_t inv_dt = fl_vdiv4(v_1, fl_vmax4(dt, v_eps));
    fl_f32x4_t x0 = fl_vmul4(t, inv_dt);
    fl_f32x4_t p0 = fl_vsub4(fl_vfma4(x0, fl_vsub4(fl_vsplat4(2.0f), x0), v_0), v_1);
    fl_f32x4_t x1 = fl_vmul4(fl_vsub4(t, v_1), inv_dt);
    fl_f32x4_t p1 = fl_vfma4(x1, fl_vadd4(x1, fl_vsplat4(2.0f)), v_1);
    fl_f32x4_t r = fl_vselect_gt4(dt, t, p0, v_0);
    r = fl_vselect_gt4(t, fl_vsub4(v_1, dt), p1, r);
    return fl_vselect_gt4(dt, v_eps, r, v_0);
}

static inline float fl_pulsar_polyblep(float t, float dt)
{
    if (dt <= 1e-6f)
        return 0.0f;
    if (t < dt) {
        float x = t / dt;
        return x + x - x * x - 1.0f;
    }
    if (t > 1.0f - dt) {
        float x = (t - 1.0f) / dt;
        return x * x + x + x + 1.0f;
    }
    return 0.0f;
}

/* Continuous 5-window morph over u in [0, 1] with hoisted (seg, frac):
 *   0: Hann -> Sinc-Hann | 1: Sinc-Hann -> Gaussian | 2: Gaussian -> Exp-FOF | 3: Exp-FOF -> Tukey */
static inline float fl_pulsar_window_seg(float u, uint32_t seg, float frac)
{
    float uc = flm_clampf(u, 0.0f, 1.0f);
    float w0, w1;

    if (seg == 0u) {
        float hann = 0.5f - 0.5f * fl_pulsar_cos_turns_fast(uc);
        float x = (uc - 0.5f) * 3.0f * FLM_PI;
        float sinc_v = (flm_fabsf(x) < 1e-3f) ? 1.0f : (fl_pulsar_sin_turns_fast((uc - 0.5f) * 1.5f) / x);
        w0 = hann;
        w1 = flm_clampf(sinc_v * hann * 1.15f, -0.35f, 1.0f);
    } else if (seg == 1u) {
        float hann = 0.5f - 0.5f * fl_pulsar_cos_turns_fast(uc);
        float x = (uc - 0.5f) * 3.0f * FLM_PI;
        float sinc_v = (flm_fabsf(x) < 1e-3f) ? 1.0f : (fl_pulsar_sin_turns_fast((uc - 0.5f) * 1.5f) / x);
        float d = uc - 0.5f;
        float g_raw = fl_pulsar_exp_fast(-11.0f * d * d);
        const float inv_g = 1.0f / (1.0f - 0.06392786f);
        w0 = flm_clampf(sinc_v * hann * 1.15f, -0.35f, 1.0f);
        w1 = flm_clampf((g_raw - 0.06392786f) * inv_g, 0.0f, 1.0f);
    } else if (seg == 2u) {
        float d = uc - 0.5f;
        float g_raw = fl_pulsar_exp_fast(-11.0f * d * d);
        const float inv_g = 1.0f / (1.0f - 0.06392786f);
        float att = (uc < 0.14f) ? (0.5f - 0.5f * fl_pulsar_cos_turns_fast(uc * (0.5f / 0.14f))) : 1.0f;
        float tail = (uc > 0.88f) ? (0.5f + 0.5f * fl_pulsar_cos_turns_fast((uc - 0.88f) * (0.5f / 0.12f))) : 1.0f;
        w0 = flm_clampf((g_raw - 0.06392786f) * inv_g, 0.0f, 1.0f);
        w1 = att * tail * fl_pulsar_exp_fast(-3.2f * uc) * 1.42f;
    } else {
        float att = (uc < 0.14f) ? (0.5f - 0.5f * fl_pulsar_cos_turns_fast(uc * (0.5f / 0.14f))) : 1.0f;
        float tail = (uc > 0.88f) ? (0.5f + 0.5f * fl_pulsar_cos_turns_fast((uc - 0.88f) * (0.5f / 0.12f))) : 1.0f;
        float w_tuk = 1.0f;
        if (uc < 0.14f) {
            w_tuk = 0.5f - 0.5f * fl_pulsar_cos_turns_fast(uc * (0.5f / 0.14f));
        } else if (uc > 0.86f) {
            w_tuk = 0.5f - 0.5f * fl_pulsar_cos_turns_fast((1.0f - uc) * (0.5f / 0.14f));
        }
        w0 = att * tail * fl_pulsar_exp_fast(-3.2f * uc) * 1.42f;
        w1 = w_tuk;
    }

    return w0 + (w1 - w0) * frac;
}

static inline float fl_pulsar_window(float u, float shape01)
{
    float s = flm_clampf(shape01, 0.0f, 1.0f) * 4.0f;
    uint32_t seg = (s < 1.0f) ? 0u : ((s < 2.0f) ? 1u : ((s < 3.0f) ? 2u : 3u));
    return fl_pulsar_window_seg(u, seg, s - (float)seg);
}

static inline fl_f32x4_t fl_pulsar_window4(fl_f32x4_t u, uint32_t seg, float frac)
{
    const fl_f32x4_t v_0 = fl_vsplat4(0.0f);
    const fl_f32x4_t v_1 = fl_vsplat4(1.0f);
    const fl_f32x4_t v_half = fl_vsplat4(0.5f);
    fl_f32x4_t uc = fl_vclamp4(u, v_0, v_1);
    fl_f32x4_t w0, w1;

    if (seg == 0u) {
        fl_f32x4_t hann = fl_vfma4(fl_vsplat4(-0.5f), fl_pulsar_vcos_turns4(uc), v_half);
        fl_f32x4_t d = fl_vsub4(uc, v_half);
        fl_f32x4_t x = fl_vmul4(d, fl_vsplat4(3.0f * FLM_PI));
        fl_f32x4_t sx = fl_vsin_turns4(fl_vmul4(d, fl_vsplat4(1.5f)));
        fl_f32x4_t safe_x = fl_vselect_gt4(fl_vabs4(x), fl_vsplat4(1e-3f), x, v_1);
        fl_f32x4_t sinc_v = fl_vselect_gt4(fl_vabs4(x), fl_vsplat4(1e-3f), fl_vdiv4(sx, safe_x), v_1);
        w0 = hann;
        w1 = fl_vclamp4(fl_vmul4(fl_vmul4(sinc_v, hann), fl_vsplat4(1.15f)), fl_vsplat4(-0.35f), v_1);
    } else if (seg == 1u) {
        fl_f32x4_t hann = fl_vfma4(fl_vsplat4(-0.5f), fl_pulsar_vcos_turns4(uc), v_half);
        fl_f32x4_t d = fl_vsub4(uc, v_half);
        fl_f32x4_t x = fl_vmul4(d, fl_vsplat4(3.0f * FLM_PI));
        fl_f32x4_t sx = fl_vsin_turns4(fl_vmul4(d, fl_vsplat4(1.5f)));
        fl_f32x4_t safe_x = fl_vselect_gt4(fl_vabs4(x), fl_vsplat4(1e-3f), x, v_1);
        fl_f32x4_t sinc_v = fl_vselect_gt4(fl_vabs4(x), fl_vsplat4(1e-3f), fl_vdiv4(sx, safe_x), v_1);
        fl_f32x4_t g_raw = fl_vexp_4(fl_vmul4(fl_vsplat4(-11.0f), fl_vmul4(d, d)));
        const fl_f32x4_t v_ge = fl_vsplat4(0.06392786f);
        const fl_f32x4_t v_ig = fl_vsplat4(1.0f / (1.0f - 0.06392786f));
        w0 = fl_vclamp4(fl_vmul4(fl_vmul4(sinc_v, hann), fl_vsplat4(1.15f)), fl_vsplat4(-0.35f), v_1);
        w1 = fl_vclamp4(fl_vmul4(fl_vsub4(g_raw, v_ge), v_ig), v_0, v_1);
    } else if (seg == 2u) {
        fl_f32x4_t d = fl_vsub4(uc, v_half);
        fl_f32x4_t g_raw = fl_vexp_4(fl_vmul4(fl_vsplat4(-11.0f), fl_vmul4(d, d)));
        const fl_f32x4_t v_ge = fl_vsplat4(0.06392786f);
        const fl_f32x4_t v_ig = fl_vsplat4(1.0f / (1.0f - 0.06392786f));
        fl_f32x4_t att_v = fl_vfma4(fl_vsplat4(-0.5f), fl_pulsar_vcos_turns4(fl_vmul4(uc, fl_vsplat4(0.5f / 0.14f))), v_half);
        fl_f32x4_t att = fl_vselect_gt4(fl_vsplat4(0.14f), uc, att_v, v_1);
        fl_f32x4_t tail_v = fl_vfma4(v_half, fl_pulsar_vcos_turns4(fl_vmul4(fl_vsub4(uc, fl_vsplat4(0.88f)), fl_vsplat4(0.5f / 0.12f))), v_half);
        fl_f32x4_t tail = fl_vselect_gt4(uc, fl_vsplat4(0.88f), tail_v, v_1);
        w0 = fl_vclamp4(fl_vmul4(fl_vsub4(g_raw, v_ge), v_ig), v_0, v_1);
        w1 = fl_vmul4(fl_vmul4(att, tail), fl_vmul4(fl_vexp_4(fl_vmul4(fl_vsplat4(-3.2f), uc)), fl_vsplat4(1.42f)));
    } else {
        fl_f32x4_t att_v = fl_vfma4(fl_vsplat4(-0.5f), fl_pulsar_vcos_turns4(fl_vmul4(uc, fl_vsplat4(0.5f / 0.14f))), v_half);
        fl_f32x4_t att = fl_vselect_gt4(fl_vsplat4(0.14f), uc, att_v, v_1);
        fl_f32x4_t tail_v = fl_vfma4(v_half, fl_pulsar_vcos_turns4(fl_vmul4(fl_vsub4(uc, fl_vsplat4(0.88f)), fl_vsplat4(0.5f / 0.12f))), v_half);
        fl_f32x4_t tail = fl_vselect_gt4(uc, fl_vsplat4(0.88f), tail_v, v_1);
        fl_f32x4_t tuk_hi = fl_vfma4(fl_vsplat4(-0.5f), fl_pulsar_vcos_turns4(fl_vmul4(fl_vsub4(v_1, uc), fl_vsplat4(0.5f / 0.14f))), v_half);
        fl_f32x4_t w_tuk = fl_vselect_gt4(fl_vsplat4(0.14f), uc, att_v, fl_vselect_gt4(uc, fl_vsplat4(0.86f), tuk_hi, v_1));
        w0 = fl_vmul4(fl_vmul4(att, tail), fl_vmul4(fl_vexp_4(fl_vmul4(fl_vsplat4(-3.2f), uc)), fl_vsplat4(1.42f)));
        w1 = w_tuk;
    }

    return fl_vfma4(fl_vsub4(w1, w0), fl_vsplat4(frac), w0);
}

/* Multi-waveform pulsaret carrier morphing via SHAPE + DRIVE:
 *   0.00 Pure Sine -> 0.25 Warm Triangle -> 0.50 Harmonic Saw-Fold
 *   -> 0.75 Bandlimited Pulse -> 1.00 FM-Pulsaret */
static inline float fl_pulsar_carrier_stage(uint32_t stage, float ph, float f_dt,
                                            float shape01, float drive01, float u)
{
    switch (stage) {
    case 0u:
        return fl_pulsar_sin_turns_fast(ph);
    case 1u: {
        float nyq3 = (f_dt < 0.14f) ? 1.0f : flm_clampf((0.16f - f_dt) * 20.0f, 0.0f, 1.0f);
        float nyq5 = (f_dt < 0.08f) ? 1.0f : flm_clampf((0.10f - f_dt) * 20.0f, 0.0f, 1.0f);
        return 1.08f * (fl_pulsar_sin_turns_fast(ph)
                        - 0.111111f * nyq3 * fl_pulsar_sin_turns_fast(ph * 3.0f)
                        + 0.04f * nyq5 * fl_pulsar_sin_turns_fast(ph * 5.0f));
    }
    case 2u: {
        float nyq2 = (f_dt < 0.21f) ? 1.0f : flm_clampf((0.24f - f_dt) * 16.0f, 0.0f, 1.0f);
        float nyq3 = (f_dt < 0.14f) ? 1.0f : flm_clampf((0.16f - f_dt) * 20.0f, 0.0f, 1.0f);
        float nyq4 = (f_dt < 0.10f) ? 1.0f : flm_clampf((0.12f - f_dt) * 20.0f, 0.0f, 1.0f);
        float raw_saw = fl_pulsar_sin_turns_fast(ph)
                      + 0.500f * nyq2 * fl_pulsar_sin_turns_fast(ph * 2.0f)
                      + 0.333f * nyq3 * fl_pulsar_sin_turns_fast(ph * 3.0f)
                      + 0.250f * nyq4 * fl_pulsar_sin_turns_fast(ph * 4.0f);
        float fold_drv = 1.32f + 0.88f * drive01;
        return fl_pulsar_sin_turns_fast(raw_saw * (fold_drv * (1.0f / FLM_TAU))) * 0.94f;
    }
    case 3u: {
        float pw = 0.50f - 0.24f * shape01;
        float pl = (ph < pw ? 1.0f : -1.0f)
                 + fl_pulsar_polyblep(ph, f_dt)
                 - fl_pulsar_polyblep(fl_pulsar_wrap01(ph - pw), f_dt)
                 - (2.0f * pw - 1.0f);
        float aa_p = (f_dt < 0.30f) ? 1.0f : flm_clampf((0.42f - f_dt) / 0.12f, 0.0f, 1.0f);
        return pl * 0.86f * aa_p + fl_pulsar_sin_turns_fast(ph) * (1.0f - aa_p);
    }
    case 4u:
    default: {
        float nyq_fm = (f_dt < 0.16f) ? 1.0f : flm_clampf((0.36f - f_dt) / 0.20f, 0.08f, 1.0f);
        float mod_r = 1.5f + 1.5f * shape01;
        float mod_idx = (0.18f + 0.32f * drive01) * nyq_fm * (1.0f - 0.22f * u);
        return fl_pulsar_sin_turns_fast(ph + mod_idx * fl_pulsar_sin_turns_fast(ph * mod_r));
    }
    }
}

static inline float fl_pulsar_carrier_hoisted(float ph, float f_dt, float u,
                                              uint32_t i0, float frac, int raw_sine,
                                              float shape01, float drive01)
{
    if (raw_sine)
        return fl_pulsar_sin_turns_fast(ph);
    if (i0 >= 4u)
        return fl_pulsar_carrier_stage(4u, ph, f_dt, shape01, drive01, u);
    float c0 = fl_pulsar_carrier_stage(i0, ph, f_dt, shape01, drive01, u);
    float c1 = fl_pulsar_carrier_stage(i0 + 1u, ph, f_dt, shape01, drive01, u);
    return c0 + (c1 - c0) * frac;
}

static inline float fl_pulsar_carrier(float ph, float f_dt, float shape01, float drive01, float u)
{
    float wm = flm_clampf(0.65f * shape01 + 0.55f * drive01, 0.0f, 1.0f);
    if (wm <= 0.002f)
        return fl_pulsar_sin_turns_fast(ph);
    float s = wm * 4.0f;
    uint32_t i0 = (uint32_t)s;
    return fl_pulsar_carrier_hoisted(ph, f_dt, u, i0, s - (float)i0, 0, shape01, drive01);
}

static inline fl_f32x4_t fl_pulsar_carrier_stage4(uint32_t stage, fl_f32x4_t ph, fl_f32x4_t f_dt,
                                                  fl_f32x4_t u, float fold_drv, float pw,
                                                  float mod_r, float mod_idx_base)
{
    const fl_f32x4_t v_0 = fl_vsplat4(0.0f);
    const fl_f32x4_t v_1 = fl_vsplat4(1.0f);
    switch (stage) {
    case 0u:
        return fl_vsin_turns4(ph);
    case 1u: {
        fl_f32x4_t nyq3 = fl_vclamp4(fl_vmul4(fl_vsub4(fl_vsplat4(0.16f), f_dt), fl_vsplat4(20.0f)), v_0, v_1);
        fl_f32x4_t nyq5 = fl_vclamp4(fl_vmul4(fl_vsub4(fl_vsplat4(0.10f), f_dt), fl_vsplat4(20.0f)), v_0, v_1);
        fl_f32x4_t s1 = fl_vsin_turns4(ph);
        fl_f32x4_t s3 = fl_vsin_turns4(fl_vmul4(ph, fl_vsplat4(3.0f)));
        fl_f32x4_t s5 = fl_vsin_turns4(fl_vmul4(ph, fl_vsplat4(5.0f)));
        fl_f32x4_t sum = fl_vfma4(fl_vmul4(fl_vsplat4(-0.111111f), nyq3), s3,
                         fl_vfma4(fl_vmul4(fl_vsplat4(0.04f), nyq5), s5, s1));
        return fl_vmul4(fl_vsplat4(1.08f), sum);
    }
    case 2u: {
        fl_f32x4_t nyq2 = fl_vclamp4(fl_vmul4(fl_vsub4(fl_vsplat4(0.24f), f_dt), fl_vsplat4(16.0f)), v_0, v_1);
        fl_f32x4_t nyq3 = fl_vclamp4(fl_vmul4(fl_vsub4(fl_vsplat4(0.16f), f_dt), fl_vsplat4(20.0f)), v_0, v_1);
        fl_f32x4_t nyq4 = fl_vclamp4(fl_vmul4(fl_vsub4(fl_vsplat4(0.12f), f_dt), fl_vsplat4(20.0f)), v_0, v_1);
        fl_f32x4_t raw_saw = fl_vsin_turns4(ph);
        raw_saw = fl_vfma4(fl_vmul4(fl_vsplat4(0.500f), nyq2), fl_vsin_turns4(fl_vadd4(ph, ph)), raw_saw);
        raw_saw = fl_vfma4(fl_vmul4(fl_vsplat4(0.333f), nyq3), fl_vsin_turns4(fl_vmul4(ph, fl_vsplat4(3.0f))), raw_saw);
        raw_saw = fl_vfma4(fl_vmul4(fl_vsplat4(0.250f), nyq4), fl_vsin_turns4(fl_vmul4(ph, fl_vsplat4(4.0f))), raw_saw);
        return fl_vmul4(fl_vsin_turns4(fl_vmul4(raw_saw, fl_vsplat4(fold_drv * (1.0f / FLM_TAU)))), fl_vsplat4(0.94f));
    }
    case 3u: {
        fl_f32x4_t phw = fl_vwrap01_4(ph);
        fl_f32x4_t v_pw = fl_vsplat4(pw);
        fl_f32x4_t sq = fl_vselect_gt4(v_pw, phw, v_1, fl_vsplat4(-1.0f));
        fl_f32x4_t pl = fl_vsub4(fl_vadd4(sq, fl_pulsar_vpolyblep4(phw, f_dt)),
                                 fl_pulsar_vpolyblep4(fl_vwrap01_4(fl_vsub4(phw, v_pw)), f_dt));
        pl = fl_vsub4(pl, fl_vsplat4(2.0f * pw - 1.0f));
        fl_f32x4_t aa_p = fl_vclamp4(fl_vmul4(fl_vsub4(fl_vsplat4(0.42f), f_dt), fl_vsplat4(1.0f / 0.12f)), v_0, v_1);
        return fl_vfma4(fl_vmul4(pl, fl_vsplat4(0.86f)), aa_p, fl_vmul4(fl_vsin_turns4(ph), fl_vsub4(v_1, aa_p)));
    }
    case 4u:
    default: {
        fl_f32x4_t nyq_fm = fl_vclamp4(fl_vmul4(fl_vsub4(fl_vsplat4(0.36f), f_dt), fl_vsplat4(5.0f)), fl_vsplat4(0.08f), v_1);
        fl_f32x4_t mod_idx = fl_vmul4(fl_vmul4(fl_vsplat4(mod_idx_base), nyq_fm), fl_vfma4(fl_vsplat4(-0.22f), u, v_1));
        fl_f32x4_t mod = fl_vsin_turns4(fl_vmul4(ph, fl_vsplat4(mod_r)));
        return fl_vsin_turns4(fl_vfma4(mod_idx, mod, ph));
    }
    }
}

static inline fl_f32x4_t fl_pulsar_carrier4(fl_f32x4_t ph, fl_f32x4_t f_dt, fl_f32x4_t u,
                                            uint32_t i0, float frac, int raw_sine,
                                            float fold_drv, float pw, float mod_r, float mod_idx_base)
{
    if (raw_sine)
        return fl_vsin_turns4(ph);
    if (i0 >= 4u)
        return fl_pulsar_carrier_stage4(4u, ph, f_dt, u, fold_drv, pw, mod_r, mod_idx_base);
    fl_f32x4_t c0 = fl_pulsar_carrier_stage4(i0, ph, f_dt, u, fold_drv, pw, mod_r, mod_idx_base);
    fl_f32x4_t c1 = fl_pulsar_carrier_stage4(i0 + 1u, ph, f_dt, u, fold_drv, pw, mod_r, mod_idx_base);
    return fl_vfma4(fl_vsub4(c1, c0), fl_vsplat4(frac), c0);
}

/* Hybrid Euclidean + stochastic burst dropout gating (grain 0 always passes) */
static inline uint8_t fl_pulsar_eval_mask(uint32_t grain_idx, float mask01, uint32_t mode, uint32_t *rng)
{
    if (grain_idx == 0u || mask01 < 0.01f)
        return 0u;

    uint32_t step = grain_idx & 15u;
    uint32_t k = (uint32_t)(16.0f - mask01 * 12.5f + 0.5f);
    if (k < 2u) k = 2u;
    if (k > 16u) k = 16u;
    uint32_t euclid_hit = (((step * k) & 15u) < k) ? 1u : 0u;

    if (mode == FL_PLS_STOCH_MASK) {
        float prob = 1.0f - mask01 * 0.72f;
        return (fl_pulsar_rand01(rng) > prob && !euclid_hit) ? 1u
             : (fl_pulsar_rand01(rng) > (1.0f - mask01 * 0.48f) ? 1u : 0u);
    }
    if (mask01 < 0.50f)
        return euclid_hit ? 0u : 1u;

    if (!euclid_hit)
        return 1u;
    return (fl_pulsar_rand01(rng) < (mask01 - 0.50f) * 1.15f) ? 1u : 0u;
}

/* Curtis Roads Burst:Rest (b:s) subharmonic masking ratios */
static inline void fl_pulsar_burst_ratio(float mask01, uint32_t *out_b, uint32_t *out_s)
{
    static const uint8_t B_TBL[10] = { 1, 4, 3, 3, 2, 5, 1, 2, 1, 1 };
    static const uint8_t S_TBL[10] = { 0, 1, 1, 2, 1, 3, 1, 3, 2, 3 };
    uint32_t idx;
    if (mask01 < 0.03f) {
        idx = 0u;
    } else {
        idx = 1u + (uint32_t)(flm_clampf((mask01 - 0.03f) / 0.97f, 0.0f, 0.9999f) * 9.0f);
        if (idx > 9u) idx = 9u;
    }
    *out_b = (uint32_t)B_TBL[idx];
    *out_s = (uint32_t)S_TBL[idx];
}

static inline void fl_pulsar_eval_vowel_hz(float form_p, float shape01, float *f1, float *f2, float *f3)
{
    float vp = flm_clampf(form_p, 0.0f, 1.0f) * 4.0f;
    uint32_t v0 = (uint32_t)vp;
    if (v0 >= 4u) v0 = 3u;
    float vf = vp - (float)v0;
    float tract = 0.84f + 0.34f * flm_clampf(shape01, 0.0f, 1.0f);
    *f1 = (FL_PULSAR_VOWEL_F[v0][0] + vf * (FL_PULSAR_VOWEL_F[v0 + 1u][0] - FL_PULSAR_VOWEL_F[v0][0])) * tract;
    *f2 = (FL_PULSAR_VOWEL_F[v0][1] + vf * (FL_PULSAR_VOWEL_F[v0 + 1u][1] - FL_PULSAR_VOWEL_F[v0][1])) * tract;
    *f3 = (FL_PULSAR_VOWEL_F[v0][2] + vf * (FL_PULSAR_VOWEL_F[v0 + 1u][2] - FL_PULSAR_VOWEL_F[v0][2])) * tract;
}

static inline float fl_pulsar_compute_span(uint32_t mode, float duty_cur)
{
    if (mode == FL_PLS_FOF || mode == FL_PLS_VOWEL_3F) {
        float ov = flm_clampf((duty_cur - 0.35f) * (1.0f / 0.65f), 0.0f, 1.0f);
        return flm_clampf(duty_cur * (1.0f + 0.55f * ov), 0.06f, 1.65f);
    }
    if (duty_cur > 0.70f) {
        float ov = (duty_cur - 0.70f) * (1.0f / 0.30f);
        return flm_clampf(duty_cur * (1.0f + 0.45f * ov), 0.06f, 1.45f);
    }
    return duty_cur;
}

static inline void fl_pulsar_note_on(fl_pulsar_vst_t *vs, const int16_t p[8],
                                     uint32_t seed, fl_pulsar_vis_out_t *vis)
{
    uint32_t mode;
    float duty_t, frm_t;

    if (!vs || !p)
        return;

    memset(vs, 0, sizeof *vs);
    vs->rng = seed ? seed : 0x50554C31u;
    vs->ph = 0.0f;
    vs->grain_idx = 0u;
    vs->grain_masked = 0u; /* Guarantee unmasked initial attack */
    vs->grain_j_per = 1.0f;
    vs->grain_j_frm = 1.0f;
    vs->grain_shim = 1.0f;
    vs->sub_ph = 0.0f;

    mode = (uint32_t)flm_clampi(p[0], 0, (int32_t)FL_PLS_MODE_N - 1);
    duty_t = 0.06f + 0.94f * ((float)flm_clampi(p[1], 0, 127) * (1.0f / 127.0f));
    frm_t  = 0.5f * flm_exp2f(((float)flm_clampi(p[2], 0, 127) * (1.0f / 127.0f)) * 5.0f);
    flm_tpt_smooth_snap(&vs->sm_duty, duty_t);
    flm_tpt_smooth_snap(&vs->sm_form, frm_t);

    /* Launch grain 0 immediately in slot[0] */
    vs->slot[0].active = 1u;
    vs->slot[0].u = 0.0f;
    vs->slot[0].span = fl_pulsar_compute_span(mode, duty_t);
    vs->slot[0].fph_l = 0.0f;
    vs->slot[0].fph_r = 0.0f;
    vs->slot[0].fph2 = 0.0f;
    vs->slot[0].fph3 = 0.0f;
    vs->slot[0].j_frm = 1.0f;
    vs->slot[0].shim = 1.0f;
    vs->slot[1].active = 0u;
    vs->cur_slot = 0u;

#if !defined(__PI32V2__)
    flm_hiir_2x_init(&vs->hiir_l_up);
    flm_hiir_2x_init(&vs->hiir_l_dn);
    flm_hiir_2x_init(&vs->hiir_r_up);
    flm_hiir_2x_init(&vs->hiir_r_dn);
    flm_adaa2_init(&vs->adaa_drv_l);
    flm_adaa2_init(&vs->adaa_drv_r);
#endif
    vs->inited = 1u;

    if (vis) {
        vis->mask_hist = (vis->mask_hist << 1) | 1u;
        vis->active = 1u;
    }
}

static inline void fl_pulsar_render_f32(
    fl_pulsar_vst_t *vs,
    const fl_orig_voice_in_t *in,
    float dt_base,
    float amp0,
    float amp1,
    float vfs_scale,
    float shape_mod,
    float cutoff_mod,
    int is_mono,
    uint32_t seed,
    fl_pulsar_vis_out_t *vis,
    float *out_l,
    float *out_r,
    uint32_t n)
{
    if (!vs || !in || !out_l || !out_r || n == 0u)
        return;

    fl_audio_ftz_state_t ftz = fl_audio_ftz_enter();

    if (!vs->inited)
        fl_pulsar_note_on(vs, in->p, seed, vis);

    const int16_t *p = in->p;
    uint32_t mode   = (uint32_t)flm_clampi(p[0], 0, (int32_t)FL_PLS_MODE_N - 1);
    float duty_p    = flm_clampf(((float)p[1] + shape_mod) * (1.0f / 127.0f), 0.0f, 1.0f);
    float form_p    = flm_clampf(((float)p[2] + cutoff_mod) * (1.0f / 127.0f), 0.0f, 1.0f);
    float shape01   = (float)flm_clampi(p[3], 0, 127) * (1.0f / 127.0f);
    float mask01    = (float)flm_clampi(p[4], 0, 127) * (1.0f / 127.0f);
    float jitter01  = (float)flm_clampi(p[5], 0, 127) * (1.0f / 127.0f);
    float spread01  = is_mono ? 0.0f : ((float)flm_clampi(p[6], 0, 127) * (1.0f / 127.0f));
    float drive01   = (float)flm_clampi(p[7], 0, 127) * (1.0f / 127.0f);

    float fs = in->sample_rate > 1000.0f ? in->sample_rate : 44100.0f;
    float inv_fs = 1.0f / fs;
    if (dt_base <= 0.0f) {
        dt_base = (in->freq_hz * (in->pitch_mul > 0.0f ? in->pitch_mul : 1.0f)) * inv_fs;
    }
    dt_base = flm_clampf(dt_base, 1e-5f, 0.35f);

    float target_duty = 0.06f + 0.94f * duty_p;
    float target_form = 0.5f * flm_exp2f(form_p * 5.0f); /* 0.5x .. 16.0x */

    float g_duty = flm_tpt_smooth_G(48.0f, fs);
    float g_form = flm_tpt_smooth_G(64.0f, fs);
    float drv_gain = 1.0f + 1.35f * drive01;
    float drv_comp = 1.0f / (1.0f + 0.35f * drive01);
    int has_stereo = (spread01 > 0.01f);
    int uses_win = (mode != FL_PLS_FOF && mode != FL_PLS_VOWEL_3F);

    /* Hoist window morph segment/fraction */
    float win_s = flm_clampf(shape01, 0.0f, 1.0f) * 4.0f;
    uint32_t win_seg = (win_s < 1.0f) ? 0u : ((win_s < 2.0f) ? 1u : ((win_s < 3.0f) ? 2u : 3u));
    float win_frac = win_s - (float)win_seg;

    /* Hoist carrier morph parameters */
    float car_wm = flm_clampf(0.65f * shape01 + 0.55f * drive01, 0.0f, 1.0f);
    int car_raw_sine = (car_wm <= 0.002f);
    float car_s = car_wm * 4.0f;
    uint32_t car_i0 = (uint32_t)car_s;
    float car_frac = car_s - (float)car_i0;
    float car_fold_drv = 1.32f + 0.88f * drive01;
    float car_pw = 0.50f - 0.24f * shape01;
    float car_mod_r = 1.5f + 1.5f * shape01;
    float car_mod_idx = 0.18f + 0.32f * drive01;

    /* Hoist vowel-mode carrier morph parameters (shape*0.45, drive*0.50) */
    float v_shape01 = shape01 * 0.45f;
    float v_drive01 = drive01 * 0.50f;
    float v_car_wm = flm_clampf(0.65f * v_shape01 + 0.55f * v_drive01, 0.0f, 1.0f);
    int v_car_raw_sine = (v_car_wm <= 0.002f);
    float v_car_s = v_car_wm * 4.0f;
    uint32_t v_car_i0 = (uint32_t)v_car_s;
    float v_car_frac = v_car_s - (float)v_car_i0;
    float v_car_fold_drv = 1.32f + 0.88f * v_drive01;
    float v_car_pw = 0.50f - 0.24f * v_shape01;
    float v_car_mod_r = 1.5f + 1.5f * v_shape01;
    float v_car_mod_idx = 0.18f + 0.32f * v_drive01;

    /* Hoist mode constants */
    float st_l_mul = 1.0f - 0.16f * spread01;
    float st_r_mul = 1.0f + 0.16f * spread01;
    float mask_mk = (mode == FL_PLS_BURST_SUB) ? 1.0f : (1.0f + 0.30f * mask01);
    float fof_dec = -(1.6f + 3.2f * (1.0f - shape01));
    float fof_g   = 2.05f + 0.70f * (1.0f - shape01);
    float vos_dec = -(1.0f + 1.8f * shape01);
    float gliss_k = (shape01 - 0.35f) * 1.20f;
    float dual_f2_r = 1.52f + 0.95f * shape01;
    float dual_r_gain = 0.48f * (1.0f - 0.65f * spread01);
    float vow_dec_b = -(1.6f + 1.8f * (1.0f - shape01));
    float vow_f2_gl = 0.64f * (1.0f + 0.32f * spread01);
    float vow_f2_gr = 0.64f * (1.0f - 0.32f * spread01);
    float vow_f3_gl = 0.38f * (1.0f - 0.45f * spread01);
    float vow_f3_gr = 0.38f * (1.0f + 0.45f * spread01);
    float burst_fm_rat_base = 1.0f + 3.0f * shape01;
    float burst_fm_idx = 0.18f + 0.34f * drive01 + 0.12f * shape01;

    uint32_t burst_b = 1u, burst_s = 0u;
    float burst_mk = 1.0f;
    float inv_burst_len = 1.0f;
    if (mode == FL_PLS_BURST_SUB) {
        fl_pulsar_burst_ratio(mask01, &burst_b, &burst_s);
        inv_burst_len = 1.0f / (float)(burst_b + burst_s);
        burst_mk = flm_sqrtf((float)(burst_b + burst_s) / (float)burst_b);
        if (burst_mk > 2.15f) burst_mk = 2.15f;
    }

    float f1_hz_base = 500.0f, f2_hz_base = 1500.0f, f3_hz_base = 2500.0f;
    if (mode == FL_PLS_VOWEL_3F)
        fl_pulsar_eval_vowel_hz(form_p, shape01, &f1_hz_base, &f2_hz_base, &f3_hz_base);

    /* Hoist per-slot span reciprocals & RMS makeup gains */
    float inv_span[2] = { 1.0f, 1.0f };
    float mk_scale[2] = { 0.84f * mask_mk, 0.84f * mask_mk };
    uint32_t si;
    for (si = 0u; si < 2u; si++) {
        float sp = vs->slot[si].span;
        if (sp > 1e-6f) {
            float eff_sp = flm_clampf(sp, 0.10f, 1.55f);
            float rms_mk = flm_rsqrtf(eff_sp);
            if (rms_mk > 2.45f) rms_mk = 2.45f;
            inv_span[si] = 1.0f / sp;
            mk_scale[si] = 0.84f * rms_mk * mask_mk;
        }
    }

    float d_amp = (amp1 - amp0) / (float)n;
    float ph = vs->ph;
    float dc_xl = vs->dc_xl, dc_yl = vs->dc_yl;
    float dc_xr = vs->dc_xr, dc_yr = vs->dc_yr;
    uint32_t i = 0u;

    FL_ALIGN16 const float ramp0123[4] = { 0.0f, 1.0f, 2.0f, 3.0f };
    const fl_f32x4_t v_0 = fl_vsplat4(0.0f);
    const fl_f32x4_t v_1 = fl_vsplat4(1.0f);
    const fl_f32x4_t v_half = fl_vsplat4(0.5f);
    const fl_f32x4_t v_fdt_lo = fl_vsplat4(1e-5f);
    const fl_f32x4_t v_fdt_hi = fl_vsplat4(0.45f);
    const fl_f32x4_t v_aa_th  = fl_vsplat4(0.34f);
    const fl_f32x4_t v_inv_aa = fl_vsplat4(1.0f / 0.11f);
    const fl_f32x4_t v_ramp0123 = fl_vload4(ramp0123);

    while (i < n) {
        float dt_est = flm_clampf(dt_base * vs->grain_j_per, 1e-5f, 0.42f);

        /* Fast 4-sample SIMD chunk when no fundamental grain wrap occurs inside [i..i+3] */
        if (i + 4u <= n && (ph + 4.0f * dt_est) < 0.9999f) {
            FL_ALIGN16 float duty_a[4] = {0.0f, 0.0f, 0.0f, 0.0f};
            FL_ALIGN16 float form_a[4] = {0.0f, 0.0f, 0.0f, 0.0f};
            FL_ALIGN16 float sum_l_a[4] = {0.0f, 0.0f, 0.0f, 0.0f};
            FL_ALIGN16 float sum_r_a[4] = {0.0f, 0.0f, 0.0f, 0.0f};
            float min_duty = 2.5f * dt_est;
            uint32_t lane;
            if (min_duty > 0.96f) min_duty = 0.96f;

            for (lane = 0u; lane < 4u; lane++) {
                float dc = flm_clampf(flm_tpt_smooth_step(&vs->sm_duty, target_duty, g_duty), 0.05f, 1.0f);
                if (dc < min_duty) dc = min_duty;
                duty_a[lane] = dc;
                form_a[lane] = flm_clampf(flm_tpt_smooth_step(&vs->sm_form, target_form, g_form), 0.5f, 16.0f);
            }
            ph += 4.0f * dt_est;

            fl_f32x4_t v_sub_ph = v_0;
            if (mode == FL_PLS_BURST_SUB) {
                float sub_dt = dt_est * inv_burst_len;
                v_sub_ph = fl_vfma4(v_ramp0123, fl_vsplat4(sub_dt), fl_vsplat4(vs->sub_ph + sub_dt));
                vs->sub_ph = fl_pulsar_wrap01(vs->sub_ph + 4.0f * sub_dt);
            }

            fl_f32x4_t v_duty = fl_vload4(duty_a);
            fl_f32x4_t v_form = fl_vload4(form_a);
            fl_f32x4_t v_dt   = fl_vsplat4(dt_est);
            fl_f32x4_t v_duty_fm = fl_vfma4(fl_vsplat4(0.45f), fl_vsub4(v_1, v_duty), v_1);
            fl_f32x4_t v_sum_l = v_0, v_sum_r = v_0;

            for (si = 0u; si < 2u; si++) {
                fl_pulsar_grain_slot_t *sl = &vs->slot[si];
                if (!sl->active)
                    continue;

                float du = dt_est * inv_span[si];
                if (sl->u + 4.0f * du < 0.9999f) {
                    fl_f32x4_t v_u = fl_vfma4(v_ramp0123, fl_vsplat4(du), fl_vsplat4(sl->u + du));
                    sl->u += 4.0f * du;

                    fl_f32x4_t v_win = uses_win ? fl_pulsar_window4(v_u, win_seg, win_frac) : v_1;
                    fl_f32x4_t v_fdb = fl_vmul4(fl_vmul4(v_dt, fl_vmul4(v_form, fl_vsplat4(sl->j_frm))), v_duty_fm);
                    fl_f32x4_t v_fdt_l = fl_vclamp4(fl_vmul4(v_fdb, fl_vsplat4(st_l_mul)), v_fdt_lo, v_fdt_hi);
                    fl_f32x4_t v_fdt_r = has_stereo
                        ? fl_vclamp4(fl_vmul4(v_fdb, fl_vsplat4(st_r_mul)), v_fdt_lo, v_fdt_hi)
                        : v_fdt_l;
                    fl_f32x4_t v_aa_l = fl_vselect_gt4(v_fdt_l, v_aa_th, fl_vclamp4(fl_vmul4(fl_vsub4(v_fdt_hi, v_fdt_l), v_inv_aa), v_0, v_1), v_1);
                    fl_f32x4_t v_aa_r = has_stereo
                        ? fl_vselect_gt4(v_fdt_r, v_aa_th, fl_vclamp4(fl_vmul4(fl_vsub4(v_fdt_hi, v_fdt_r), v_inv_aa), v_0, v_1), v_1)
                        : v_aa_l;

                    if (mode == FL_PLS_GLISS) {
                        fl_f32x4_t v_chirp = fl_vfma4(fl_vsplat4(gliss_k), fl_vsub4(v_u, v_half), v_1);
                        v_fdt_l = fl_vclamp4(fl_vmul4(v_fdt_l, v_chirp), v_fdt_lo, v_fdt_hi);
                        v_fdt_r = has_stereo ? fl_vclamp4(fl_vmul4(v_fdt_r, v_chirp), v_fdt_lo, v_fdt_hi) : v_fdt_l;
                    } else if (mode == FL_PLS_VOWEL_3F) {
                        float jfs = sl->j_frm * inv_fs;
                        v_fdt_l = fl_vsplat4(flm_clampf(f1_hz_base * jfs * (1.0f - 0.03f * spread01), 1e-5f, 0.45f));
                        v_fdt_r = fl_vsplat4(flm_clampf(f1_hz_base * jfs * (1.0f + 0.03f * spread01), 1e-5f, 0.45f));
                        v_aa_l = fl_vselect_gt4(v_fdt_l, v_aa_th, fl_vclamp4(fl_vmul4(fl_vsub4(v_fdt_hi, v_fdt_l), v_inv_aa), v_0, v_1), v_1);
                        v_aa_r = has_stereo
                            ? fl_vselect_gt4(v_fdt_r, v_aa_th, fl_vclamp4(fl_vmul4(fl_vsub4(v_fdt_hi, v_fdt_r), v_inv_aa), v_0, v_1), v_1)
                            : v_aa_l;
                    }

                    FL_ALIGN16 float fdtl_a[4] = {0.0f, 0.0f, 0.0f, 0.0f};
                    FL_ALIGN16 float fdtr_a[4] = {0.0f, 0.0f, 0.0f, 0.0f};
                    fl_vstore4(fdtl_a, v_fdt_l);
                    fl_vstore4(fdtr_a, v_fdt_r);
                    float pl0 = sl->fph_l;
                    float pl1 = pl0 + fdtl_a[0];
                    float pl2 = pl1 + fdtl_a[1];
                    float pl3 = pl2 + fdtl_a[2];
                    sl->fph_l = fl_pulsar_wrap01(pl3 + fdtl_a[3]);
                    FL_ALIGN16 float phl_a[4] = { pl0, pl1, pl2, pl3 };
                    fl_f32x4_t v_phl = fl_vwrap01_4(fl_vload4(phl_a));
                    fl_f32x4_t v_phr = v_phl;
                    if (has_stereo) {
                        float pr0 = sl->fph_r;
                        float pr1 = pr0 + fdtr_a[0];
                        float pr2 = pr1 + fdtr_a[1];
                        float pr3 = pr2 + fdtr_a[2];
                        sl->fph_r = fl_pulsar_wrap01(pr3 + fdtr_a[3]);
                        FL_ALIGN16 float phr_a[4] = { pr0, pr1, pr2, pr3 };
                        v_phr = fl_vwrap01_4(fl_vload4(phr_a));
                    } else {
                        sl->fph_r = sl->fph_l;
                    }

                    fl_f32x4_t v_gl = v_0, v_gr = v_0;
                    switch (mode) {
                    case FL_PLS_FOF: {
                        fl_f32x4_t sk_v = fl_vfma4(fl_vsplat4(-0.5f), fl_vsin_turns4(fl_vfma4(fl_vsplat4(5.0f), v_u, fl_vsplat4(0.25f))), v_half);
                        fl_f32x4_t tl_v = fl_vfma4(v_half, fl_vsin_turns4(fl_vfma4(fl_vsplat4(5.0f), fl_vsub4(v_u, fl_vsplat4(0.90f)), fl_vsplat4(0.25f))), v_half);
                        fl_f32x4_t sk = fl_vselect_gt4(fl_vsplat4(0.10f), v_u, sk_v, v_1);
                        fl_f32x4_t tl = fl_vselect_gt4(v_u, fl_vsplat4(0.90f), tl_v, v_1);
                        fl_f32x4_t env = fl_vmul4(fl_vmul4(sk, tl), fl_vmul4(fl_vexp_4(fl_vmul4(fl_vsplat4(fof_dec), v_u)), fl_vsplat4(fof_g)));
                        fl_f32x4_t c_l = fl_pulsar_carrier4(v_phl, v_fdt_l, v_u, car_i0, car_frac, car_raw_sine, car_fold_drv, car_pw, car_mod_r, car_mod_idx);
                        fl_f32x4_t c_r = has_stereo
                            ? fl_pulsar_carrier4(v_phr, v_fdt_r, v_u, car_i0, car_frac, car_raw_sine, car_fold_drv, car_pw, car_mod_r, car_mod_idx)
                            : c_l;
                        v_gl = fl_vmul4(c_l, env);
                        v_gr = fl_vmul4(c_r, env);
                        break;
                    }
                    case FL_PLS_VOSIM: {
                        fl_f32x4_t s_l = fl_vsin_turns4(fl_vmul4(v_phl, v_half));
                        fl_f32x4_t s_r = has_stereo ? fl_vsin_turns4(fl_vmul4(v_phr, v_half)) : s_l;
                        fl_f32x4_t env = fl_vmul4(fl_vmul4(fl_vexp_4(fl_vmul4(fl_vsplat4(vos_dec), v_u)), v_win), fl_vsplat4(1.12f));
                        v_gl = fl_vmul4(fl_vfma4(fl_vmul4(s_l, s_l), fl_vsplat4(2.0f), fl_vsplat4(-1.0f)), env);
                        v_gr = fl_vmul4(fl_vfma4(fl_vmul4(s_r, s_r), fl_vsplat4(2.0f), fl_vsplat4(-1.0f)), env);
                        break;
                    }
                    case FL_PLS_GLISS: {
                        fl_f32x4_t env = fl_vmul4(v_win, fl_vsplat4(1.40f));
                        fl_f32x4_t c_l = fl_pulsar_carrier4(v_phl, v_fdt_l, v_u, car_i0, car_frac, car_raw_sine, car_fold_drv, car_pw, car_mod_r, car_mod_idx);
                        fl_f32x4_t c_r = has_stereo
                            ? fl_pulsar_carrier4(v_phr, v_fdt_r, v_u, car_i0, car_frac, car_raw_sine, car_fold_drv, car_pw, car_mod_r, car_mod_idx)
                            : c_l;
                        v_gl = fl_vmul4(c_l, env);
                        v_gr = fl_vmul4(c_r, env);
                        break;
                    }
                    case FL_PLS_DUAL_FORM: {
                        fl_f32x4_t v_f2_dt = fl_vclamp4(fl_vmul4(v_fdb, fl_vsplat4(dual_f2_r)), v_fdt_lo, v_fdt_hi);
                        fl_f32x4_t v_aa2 = fl_vselect_gt4(v_f2_dt, v_aa_th, fl_vclamp4(fl_vmul4(fl_vsub4(v_fdt_hi, v_f2_dt), v_inv_aa), v_0, v_1), v_1);
                        FL_ALIGN16 float f2dt_a[4] = {0.0f, 0.0f, 0.0f, 0.0f};
                        fl_vstore4(f2dt_a, v_f2_dt);
                        float p20 = sl->fph2;
                        float p21 = p20 + f2dt_a[0];
                        float p22 = p21 + f2dt_a[1];
                        float p23 = p22 + f2dt_a[2];
                        sl->fph2 = fl_pulsar_wrap01(p23 + f2dt_a[3]);
                        FL_ALIGN16 float p2_a[4] = { p20, p21, p22, p23 };
                        fl_f32x4_t v_v2 = fl_vmul4(fl_vsin_turns4(fl_vload4(p2_a)), v_aa2);
                        fl_f32x4_t c_l = fl_pulsar_carrier4(v_phl, v_fdt_l, v_u, car_i0, car_frac, car_raw_sine, car_fold_drv, car_pw, car_mod_r, car_mod_idx);
                        fl_f32x4_t c_r = has_stereo
                            ? fl_pulsar_carrier4(v_phr, v_fdt_r, v_u, car_i0, car_frac, car_raw_sine, car_fold_drv, car_pw, car_mod_r, car_mod_idx)
                            : c_l;
                        v_gl = fl_vmul4(fl_vfma4(c_l, fl_vsplat4(0.84f), fl_vmul4(v_v2, fl_vsplat4(0.48f))), v_win);
                        v_gr = fl_vmul4(fl_vfma4(c_r, fl_vsplat4(0.84f), fl_vmul4(v_v2, fl_vsplat4(dual_r_gain))), v_win);
                        break;
                    }
                    case FL_PLS_VOWEL_3F: {
                        float jfs = sl->j_frm * inv_fs;
                        float f2_dt = flm_clampf(f2_hz_base * jfs, 1e-5f, 0.45f);
                        float f3_dt = flm_clampf(f3_hz_base * jfs, 1e-5f, 0.45f);
                        float aa2 = (f2_dt > 0.34f) ? flm_clampf((0.45f - f2_dt) * (1.0f / 0.11f), 0.0f, 1.0f) : 1.0f;
                        float aa3 = (f3_dt > 0.34f) ? flm_clampf((0.45f - f3_dt) * (1.0f / 0.11f), 0.0f, 1.0f) : 1.0f;
                        fl_f32x4_t v_p2 = fl_vfma4(v_ramp0123, fl_vsplat4(f2_dt), fl_vsplat4(sl->fph2));
                        fl_f32x4_t v_p3 = fl_vfma4(v_ramp0123, fl_vsplat4(f3_dt), fl_vsplat4(sl->fph3));
                        sl->fph2 = fl_pulsar_wrap01(sl->fph2 + 4.0f * f2_dt);
                        sl->fph3 = fl_pulsar_wrap01(sl->fph3 + 4.0f * f3_dt);

                        fl_f32x4_t sk_v = fl_vfma4(fl_vsplat4(-0.5f), fl_vsin_turns4(fl_vfma4(fl_vsplat4(0.5f / 0.09f), v_u, fl_vsplat4(0.25f))), v_half);
                        fl_f32x4_t tl_v = fl_vfma4(v_half, fl_vsin_turns4(fl_vfma4(fl_vsplat4(5.0f), fl_vsub4(v_u, fl_vsplat4(0.90f)), fl_vsplat4(0.25f))), v_half);
                        fl_f32x4_t st = fl_vmul4(fl_vselect_gt4(fl_vsplat4(0.09f), v_u, sk_v, v_1),
                                                 fl_vselect_gt4(v_u, fl_vsplat4(0.90f), tl_v, v_1));
                        fl_f32x4_t env1 = fl_vmul4(st, fl_vexp_4(fl_vmul4(fl_vsplat4(vow_dec_b), v_u)));
                        fl_f32x4_t env2 = fl_vmul4(st, fl_vexp_4(fl_vmul4(fl_vsplat4(vow_dec_b * 1.35f), v_u)));
                        fl_f32x4_t env3 = fl_vmul4(st, fl_vexp_4(fl_vmul4(fl_vsplat4(vow_dec_b * 1.75f), v_u)));

                        fl_f32x4_t c1_l = fl_pulsar_carrier4(v_phl, v_fdt_l, v_u, v_car_i0, v_car_frac, v_car_raw_sine, v_car_fold_drv, v_car_pw, v_car_mod_r, v_car_mod_idx);
                        fl_f32x4_t c1_r = has_stereo
                            ? fl_pulsar_carrier4(v_phr, v_fdt_r, v_u, v_car_i0, v_car_frac, v_car_raw_sine, v_car_fold_drv, v_car_pw, v_car_mod_r, v_car_mod_idx)
                            : c1_l;
                        fl_f32x4_t c2 = fl_vmul4(fl_vsin_turns4(v_p2), fl_vsplat4(aa2));
                        fl_f32x4_t c3 = fl_vmul4(fl_vsin_turns4(v_p3), fl_vsplat4(aa3));
                        fl_f32x4_t s1l = fl_vmul4(c1_l, fl_vmul4(env1, fl_vsplat4(1.10f)));
                        fl_f32x4_t s1r = fl_vmul4(c1_r, fl_vmul4(env1, fl_vsplat4(1.10f)));
                        v_gl = fl_vmul4(fl_vfma4(c3, fl_vmul4(env3, fl_vsplat4(vow_f3_gl)),
                                        fl_vfma4(c2, fl_vmul4(env2, fl_vsplat4(vow_f2_gl)), s1l)), fl_vsplat4(1.35f));
                        v_gr = fl_vmul4(fl_vfma4(c3, fl_vmul4(env3, fl_vsplat4(vow_f3_gr)),
                                        fl_vfma4(c2, fl_vmul4(env2, fl_vsplat4(vow_f2_gr)), s1r)), fl_vsplat4(1.35f));
                        break;
                    }
                    case FL_PLS_BURST_SUB: {
                        float fm_rat = burst_fm_rat_base + 0.37f * jitter01 * (sl->j_frm - 1.0f);
                        if (fm_rat < 0.5f) fm_rat = 0.5f;
                        fl_f32x4_t v_fm_r = fl_vsplat4(fm_rat);
                        fl_f32x4_t v_nyq_l = fl_vclamp4(fl_vmul4(fl_vsub4(fl_vsplat4(0.38f), v_fdt_l), fl_vsplat4(5.0f)), fl_vsplat4(0.08f), v_1);
                        fl_f32x4_t v_nyq_r = has_stereo
                            ? fl_vclamp4(fl_vmul4(fl_vsub4(fl_vsplat4(0.38f), v_fdt_r), fl_vsplat4(5.0f)), fl_vsplat4(0.08f), v_1)
                            : v_nyq_l;
                        fl_f32x4_t v_ph_ml = fl_vwrap01_4(fl_vfma4(fl_vmul4(fl_vsplat4(burst_fm_idx), v_nyq_l), fl_vsin_turns4(fl_vmul4(v_phl, v_fm_r)), v_phl));
                        fl_f32x4_t v_ph_mr = has_stereo
                            ? fl_vwrap01_4(fl_vfma4(fl_vmul4(fl_vsplat4(burst_fm_idx), v_nyq_r), fl_vsin_turns4(fl_vmul4(v_phr, v_fm_r)), v_phr))
                            : v_ph_ml;
                        fl_f32x4_t car_l = fl_pulsar_carrier4(v_ph_ml, v_fdt_l, v_u, car_i0, car_frac, car_raw_sine, car_fold_drv, car_pw, car_mod_r, car_mod_idx);
                        fl_f32x4_t car_r = has_stereo
                            ? fl_pulsar_carrier4(v_ph_mr, v_fdt_r, v_u, car_i0, car_frac, car_raw_sine, car_fold_drv, car_pw, car_mod_r, car_mod_idx)
                            : car_l;
                        fl_f32x4_t sub_add = (burst_s > 0u) ? fl_vmul4(fl_vsplat4(0.24f), fl_vsin_turns4(v_sub_ph)) : v_0;
                        fl_f32x4_t env = fl_vmul4(v_win, fl_vsplat4(sl->shim * burst_mk));
                        v_gl = fl_vmul4(fl_vadd4(car_l, sub_add), env);
                        v_gr = fl_vmul4(fl_vadd4(car_r, sub_add), env);
                        break;
                    }
                    case FL_PLS_STOCH_MASK: {
                        fl_f32x4_t env = fl_vmul4(v_win, fl_vsplat4(sl->shim * 1.20f));
                        fl_f32x4_t c_l = fl_pulsar_carrier4(v_phl, v_fdt_l, v_u, car_i0, car_frac, car_raw_sine, car_fold_drv, car_pw, car_mod_r, car_mod_idx);
                        fl_f32x4_t c_r = has_stereo
                            ? fl_pulsar_carrier4(v_phr, v_fdt_r, v_u, car_i0, car_frac, car_raw_sine, car_fold_drv, car_pw, car_mod_r, car_mod_idx)
                            : c_l;
                        v_gl = fl_vmul4(c_l, env);
                        v_gr = fl_vmul4(c_r, env);
                        break;
                    }
                    case FL_PLS_PULSAR:
                    default: {
                        fl_f32x4_t c_l = fl_pulsar_carrier4(v_phl, v_fdt_l, v_u, car_i0, car_frac, car_raw_sine, car_fold_drv, car_pw, car_mod_r, car_mod_idx);
                        fl_f32x4_t c_r = has_stereo
                            ? fl_pulsar_carrier4(v_phr, v_fdt_r, v_u, car_i0, car_frac, car_raw_sine, car_fold_drv, car_pw, car_mod_r, car_mod_idx)
                            : c_l;
                        v_gl = fl_vmul4(c_l, v_win);
                        v_gr = fl_vmul4(c_r, v_win);
                        break;
                    }
                    }

                    fl_f32x4_t v_mk = fl_vsplat4(mk_scale[si]);
                    v_sum_l = fl_vfma4(fl_vmul4(v_gl, v_aa_l), v_mk, v_sum_l);
                    v_sum_r = fl_vfma4(fl_vmul4(v_gr, v_aa_r), v_mk, v_sum_r);
                } else {
                    /* Rare: grain slot ends inside this 4-sample chunk -> scalar slot step */
                    for (lane = 0u; lane < 4u; lane++) {
                        if (!sl->active)
                            break;
                        sl->u += dt_est * inv_span[si];
                        if (sl->u >= 1.0f) {
                            sl->active = 0u;
                            break;
                        }
                        float u = sl->u;
                        float duty_cur = duty_a[lane];
                        float form_cur = form_a[lane];
                        float win = uses_win ? fl_pulsar_window_seg(u, win_seg, win_frac) : 1.0f;
                        float f_eff = form_cur * sl->j_frm;
                        float f_dt_base = dt_est * f_eff * (1.0f + 0.45f * (1.0f - duty_cur));
                        float f_dt_l = flm_clampf(f_dt_base * st_l_mul, 1e-5f, 0.45f);
                        float f_dt_r = has_stereo ? flm_clampf(f_dt_base * st_r_mul, 1e-5f, 0.45f) : f_dt_l;
                        float aa_l = (f_dt_l > 0.34f) ? flm_clampf((0.45f - f_dt_l) * (1.0f / 0.11f), 0.0f, 1.0f) : 1.0f;
                        float aa_r = has_stereo ? ((f_dt_r > 0.34f) ? flm_clampf((0.45f - f_dt_r) * (1.0f / 0.11f), 0.0f, 1.0f) : 1.0f) : aa_l;
                        float g_l = 0.0f, g_r = 0.0f;
                        switch (mode) {
                        case FL_PLS_FOF: {
                            float skirt = (u < 0.10f) ? (0.5f - 0.5f * fl_pulsar_sin_turns_fast(0.25f + 5.0f * u)) : 1.0f;
                            float tail = (u > 0.90f) ? (0.5f + 0.5f * fl_pulsar_sin_turns_fast(0.25f + 5.0f * (u - 0.90f))) : 1.0f;
                            float env_fof = skirt * tail * fl_pulsar_exp_fast(fof_dec * u) * fof_g;
                            float c_l = fl_pulsar_carrier_hoisted(sl->fph_l, f_dt_l, u, car_i0, car_frac, car_raw_sine, shape01, drive01);
                            float c_r = has_stereo ? fl_pulsar_carrier_hoisted(sl->fph_r, f_dt_r, u, car_i0, car_frac, car_raw_sine, shape01, drive01) : c_l;
                            g_l = c_l * env_fof; g_r = c_r * env_fof;
                            break;
                        }
                        case FL_PLS_VOSIM: {
                            float s_l = fl_pulsar_sin_turns_fast(sl->fph_l * 0.5f);
                            float s_r = has_stereo ? fl_pulsar_sin_turns_fast(sl->fph_r * 0.5f) : s_l;
                            float env = fl_pulsar_exp_fast(vos_dec * u) * win * 1.12f;
                            g_l = (s_l * s_l * 2.0f - 1.0f) * env;
                            g_r = (s_r * s_r * 2.0f - 1.0f) * env;
                            break;
                        }
                        case FL_PLS_GLISS: {
                            float chirp = 1.0f + gliss_k * (u - 0.5f);
                            f_dt_l = flm_clampf(f_dt_l * chirp, 1e-5f, 0.45f);
                            f_dt_r = has_stereo ? flm_clampf(f_dt_r * chirp, 1e-5f, 0.45f) : f_dt_l;
                            float c_l = fl_pulsar_carrier_hoisted(sl->fph_l, f_dt_l, u, car_i0, car_frac, car_raw_sine, shape01, drive01);
                            float c_r = has_stereo ? fl_pulsar_carrier_hoisted(sl->fph_r, f_dt_r, u, car_i0, car_frac, car_raw_sine, shape01, drive01) : c_l;
                            g_l = c_l * win * 1.40f; g_r = c_r * win * 1.40f;
                            break;
                        }
                        case FL_PLS_DUAL_FORM: {
                            float f2_dt = flm_clampf(f_dt_base * dual_f2_r, 1e-5f, 0.45f);
                            float aa2 = (f2_dt > 0.34f) ? flm_clampf((0.45f - f2_dt) * (1.0f / 0.11f), 0.0f, 1.0f) : 1.0f;
                            float v2 = fl_pulsar_sin_turns_fast(sl->fph2) * aa2;
                            float c_l = fl_pulsar_carrier_hoisted(sl->fph_l, f_dt_l, u, car_i0, car_frac, car_raw_sine, shape01, drive01);
                            float c_r = has_stereo ? fl_pulsar_carrier_hoisted(sl->fph_r, f_dt_r, u, car_i0, car_frac, car_raw_sine, shape01, drive01) : c_l;
                            sl->fph2 = fl_pulsar_wrap01(sl->fph2 + f2_dt);
                            g_l = (c_l * 0.84f + v2 * 0.48f) * win;
                            g_r = (c_r * 0.84f + v2 * dual_r_gain) * win;
                            break;
                        }
                        case FL_PLS_VOWEL_3F: {
                            float jfs = sl->j_frm * inv_fs;
                            float f1_dt_l = flm_clampf(f1_hz_base * jfs * (1.0f - 0.03f * spread01), 1e-5f, 0.45f);
                            float f1_dt_r = flm_clampf(f1_hz_base * jfs * (1.0f + 0.03f * spread01), 1e-5f, 0.45f);
                            float f2_dt   = flm_clampf(f2_hz_base * jfs, 1e-5f, 0.45f);
                            float f3_dt   = flm_clampf(f3_hz_base * jfs, 1e-5f, 0.45f);
                            f_dt_l = f1_dt_l; f_dt_r = f1_dt_r;
                            aa_l = (f1_dt_l > 0.34f) ? flm_clampf((0.45f - f1_dt_l) * (1.0f / 0.11f), 0.0f, 1.0f) : 1.0f;
                            aa_r = (f1_dt_r > 0.34f) ? flm_clampf((0.45f - f1_dt_r) * (1.0f / 0.11f), 0.0f, 1.0f) : 1.0f;
                            float aa2 = (f2_dt > 0.34f) ? flm_clampf((0.45f - f2_dt) * (1.0f / 0.11f), 0.0f, 1.0f) : 1.0f;
                            float aa3 = (f3_dt > 0.34f) ? flm_clampf((0.45f - f3_dt) * (1.0f / 0.11f), 0.0f, 1.0f) : 1.0f;
                            float skirt = (u < 0.09f) ? (0.5f - 0.5f * fl_pulsar_sin_turns_fast(0.25f + (0.5f / 0.09f) * u)) : 1.0f;
                            float tail  = (u > 0.90f) ? (0.5f + 0.5f * fl_pulsar_sin_turns_fast(0.25f + 5.0f * (u - 0.90f))) : 1.0f;
                            float st = skirt * tail;
                            float env1 = st * fl_pulsar_exp_fast(vow_dec_b * u);
                            float env2 = st * fl_pulsar_exp_fast((vow_dec_b * 1.35f) * u);
                            float env3 = st * fl_pulsar_exp_fast((vow_dec_b * 1.75f) * u);
                            float c1_l = fl_pulsar_carrier_hoisted(sl->fph_l, f1_dt_l, u, v_car_i0, v_car_frac, v_car_raw_sine, v_shape01, v_drive01);
                            float c1_r = has_stereo ? fl_pulsar_carrier_hoisted(sl->fph_r, f1_dt_r, u, v_car_i0, v_car_frac, v_car_raw_sine, v_shape01, v_drive01) : c1_l;
                            float c2 = fl_pulsar_sin_turns_fast(sl->fph2) * aa2;
                            float c3 = fl_pulsar_sin_turns_fast(sl->fph3) * aa3;
                            sl->fph2 = fl_pulsar_wrap01(sl->fph2 + f2_dt);
                            sl->fph3 = fl_pulsar_wrap01(sl->fph3 + f3_dt);
                            g_l = (c1_l * env1 * 1.10f + c2 * env2 * vow_f2_gl + c3 * env3 * vow_f3_gl) * 1.35f;
                            g_r = (c1_r * env1 * 1.10f + c2 * env2 * vow_f2_gr + c3 * env3 * vow_f3_gr) * 1.35f;
                            break;
                        }
                        case FL_PLS_BURST_SUB: {
                            float fm_rat = burst_fm_rat_base + 0.37f * jitter01 * (sl->j_frm - 1.0f);
                            if (fm_rat < 0.5f) fm_rat = 0.5f;
                            float fm_nyq_l = (f_dt_l < 0.18f) ? 1.0f : flm_clampf((0.38f - f_dt_l) * 5.0f, 0.08f, 1.0f);
                            float fm_nyq_r = has_stereo ? ((f_dt_r < 0.18f) ? 1.0f : flm_clampf((0.38f - f_dt_r) * 5.0f, 0.08f, 1.0f)) : fm_nyq_l;
                            float ph_m_l = fl_pulsar_wrap01(sl->fph_l + burst_fm_idx * fm_nyq_l * fl_pulsar_sin_turns_fast(sl->fph_l * fm_rat));
                            float ph_m_r = has_stereo ? fl_pulsar_wrap01(sl->fph_r + burst_fm_idx * fm_nyq_r * fl_pulsar_sin_turns_fast(sl->fph_r * fm_rat)) : ph_m_l;
                            float car_l = fl_pulsar_carrier_hoisted(ph_m_l, f_dt_l, u, car_i0, car_frac, car_raw_sine, shape01, drive01);
                            float car_r = has_stereo ? fl_pulsar_carrier_hoisted(ph_m_r, f_dt_r, u, car_i0, car_frac, car_raw_sine, shape01, drive01) : car_l;
                            float sub_add = 0.0f;
                            if (burst_s > 0u) {
                                FL_ALIGN16 float sa[4] = {0.0f, 0.0f, 0.0f, 0.0f};
                                fl_vstore4(sa, v_sub_ph);
                                sub_add = 0.24f * fl_pulsar_sin_turns_fast(sa[lane]);
                            }
                            float env = win * sl->shim * burst_mk;
                            g_l = (car_l + sub_add) * env; g_r = (car_r + sub_add) * env;
                            break;
                        }
                        case FL_PLS_STOCH_MASK: {
                            float c_l = fl_pulsar_carrier_hoisted(sl->fph_l, f_dt_l, u, car_i0, car_frac, car_raw_sine, shape01, drive01);
                            float c_r = has_stereo ? fl_pulsar_carrier_hoisted(sl->fph_r, f_dt_r, u, car_i0, car_frac, car_raw_sine, shape01, drive01) : c_l;
                            float env = win * sl->shim * 1.20f;
                            g_l = c_l * env; g_r = c_r * env;
                            break;
                        }
                        case FL_PLS_PULSAR:
                        default: {
                            float c_l = fl_pulsar_carrier_hoisted(sl->fph_l, f_dt_l, u, car_i0, car_frac, car_raw_sine, shape01, drive01);
                            float c_r = has_stereo ? fl_pulsar_carrier_hoisted(sl->fph_r, f_dt_r, u, car_i0, car_frac, car_raw_sine, shape01, drive01) : c_l;
                            g_l = c_l * win; g_r = c_r * win;
                            break;
                        }
                        }
                        sl->fph_l = fl_pulsar_wrap01(sl->fph_l + f_dt_l);
                        sl->fph_r = has_stereo ? fl_pulsar_wrap01(sl->fph_r + f_dt_r) : sl->fph_l;
                        sum_l_a[lane] += g_l * aa_l * mk_scale[si];
                        sum_r_a[lane] += g_r * aa_r * mk_scale[si];
                    }
                }
            }

            {
                FL_ALIGN16 float vl[4] = {0.0f, 0.0f, 0.0f, 0.0f};
                FL_ALIGN16 float vr[4] = {0.0f, 0.0f, 0.0f, 0.0f};
                fl_vstore4(vl, fl_vadd4(fl_vload4(sum_l_a), v_sum_l));
                fl_vstore4(vr, fl_vadd4(fl_vload4(sum_r_a), v_sum_r));
                for (lane = 0u; lane < 4u; lane++) {
                    float in_l = flm_clampf(vl[lane], -2.0f, 2.0f);
                    float in_r = flm_clampf(has_stereo ? vr[lane] : in_l, -2.0f, 2.0f);
#if !defined(__PI32V2__)
                    float u0, u1, d0, d1;
                    flm_hiir_2x_up(&vs->hiir_l_up, in_l, &u0, &u1);
                    d0 = flm_softclip_adaa2(u0 * drv_gain, &vs->adaa_drv_l) * drv_comp;
                    d1 = flm_softclip_adaa2(u1 * drv_gain, &vs->adaa_drv_l) * drv_comp;
                    float drv_l = flm_hiir_2x_down(&vs->hiir_l_dn, d0, d1);
                    float dc_l = drv_l - dc_xl + 0.9965f * dc_yl;
                    dc_xl = drv_l; dc_yl = dc_l;
                    float y_l = flm_clampf(dc_l, -0.84f, 0.84f);
                    float y_r;
                    if (has_stereo) {
                        float ru0, ru1, rd0, rd1;
                        flm_hiir_2x_up(&vs->hiir_r_up, in_r, &ru0, &ru1);
                        rd0 = flm_softclip_adaa2(ru0 * drv_gain, &vs->adaa_drv_r) * drv_comp;
                        rd1 = flm_softclip_adaa2(ru1 * drv_gain, &vs->adaa_drv_r) * drv_comp;
                        float drv_r = flm_hiir_2x_down(&vs->hiir_r_dn, rd0, rd1);
                        float dc_r = drv_r - dc_xr + 0.9965f * dc_yr;
                        dc_xr = drv_r; dc_yr = dc_r;
                        y_r = flm_clampf(dc_r, -0.84f, 0.84f);
                    } else {
                        vs->hiir_r_up = vs->hiir_l_up;
                        vs->hiir_r_dn = vs->hiir_l_dn;
                        vs->adaa_drv_r = vs->adaa_drv_l;
                        dc_xr = dc_xl; dc_yr = dc_yl;
                        y_r = y_l;
                    }
#else
                    float drv_l = flm_tanh_adaa1(in_l * drv_gain, &vs->adaa_l_x1, &vs->adaa_l_F1) * drv_comp;
                    float dc_l = drv_l - dc_xl + 0.9965f * dc_yl;
                    dc_xl = drv_l; dc_yl = dc_l;
                    float y_l = flm_clampf(dc_l, -0.84f, 0.84f);
                    float y_r;
                    if (has_stereo) {
                        float drv_r = flm_tanh_adaa1(in_r * drv_gain, &vs->adaa_r_x1, &vs->adaa_r_F1) * drv_comp;
                        float dc_r = drv_r - dc_xr + 0.9965f * dc_yr;
                        dc_xr = drv_r; dc_yr = dc_r;
                        y_r = flm_clampf(dc_r, -0.84f, 0.84f);
                    } else {
                        vs->adaa_r_x1 = vs->adaa_l_x1;
                        vs->adaa_r_F1 = vs->adaa_l_F1;
                        dc_xr = dc_xl; dc_yr = dc_yl;
                        y_r = y_l;
                    }
#endif
                    float amp_cur = amp0 + d_amp * (float)(i + lane);
                    float g_voice = amp_cur * vfs_scale;
                    out_l[i + lane] += y_l * g_voice;
                    out_r[i + lane] += y_r * g_voice;
                }
            }
            i += 4u;
            continue;
        }

        /* Exact single-sample path for grain-wrap / tail samples */
        {
            float duty_cur = flm_clampf(flm_tpt_smooth_step(&vs->sm_duty, target_duty, g_duty), 0.05f, 1.0f);
            float form_cur = flm_clampf(flm_tpt_smooth_step(&vs->sm_form, target_form, g_form), 0.5f, 16.0f);
            float dt = dt_est;

            /* Enforce minimum 2.5 samples inside duty window to avoid Nyquist grain aliasing */
            float min_duty = 2.5f * dt;
            if (min_duty > 0.96f) min_duty = 0.96f;
            if (duty_cur < min_duty) duty_cur = min_duty;

            float span_cur = fl_pulsar_compute_span(mode, duty_cur);

            if (mode == FL_PLS_BURST_SUB) {
                float sub_dt = dt * inv_burst_len;
                vs->sub_ph = fl_pulsar_wrap01(vs->sub_ph + sub_dt);
            }

            float ph_next = ph + dt;
            uint32_t spawned_slot = 2u;
            if (ph_next >= 1.0f) {
                ph_next -= flm_floorf(ph_next);
                vs->grain_idx++;
                if (mode == FL_PLS_BURST_SUB) {
                    uint32_t pos = vs->grain_idx % (burst_b + burst_s);
                    vs->grain_masked = (pos >= burst_b) ? 1u : 0u;
                } else {
                    vs->grain_masked = fl_pulsar_eval_mask(vs->grain_idx, mask01, mode, &vs->rng);
                }
                vs->grain_j_per = 1.0f + 0.16f * jitter01 * fl_pulsar_rand_bi(&vs->rng);
                vs->grain_j_frm = 1.0f + 0.22f * jitter01 * fl_pulsar_rand_bi(&vs->rng);
                vs->grain_shim = (mode == FL_PLS_STOCH_MASK || mode == FL_PLS_BURST_SUB)
                               ? (0.74f + 0.26f * fl_pulsar_rand01(&vs->rng)) : 1.0f;

                if (!vs->grain_masked) {
                    uint32_t s_idx;
                    if (!vs->slot[0].active) {
                        s_idx = 0u;
                    } else if (!vs->slot[1].active) {
                        s_idx = 1u;
                    } else {
                        s_idx = (vs->slot[0].u >= vs->slot[1].u) ? 0u : 1u;
                    }
                    /* Sub-sample aligned carrier phase init prevents pitched jitter on fractional wraps */
                    float frac_t = ph_next / (dt > 1e-6f ? dt : 1e-6f);
                    float f_dt_init = flm_clampf(dt_base * form_cur * vs->grain_j_frm, 1e-5f, 0.45f);
                    float c_ph0 = fl_pulsar_wrap01(frac_t * f_dt_init);
                    vs->slot[s_idx].active = 1u;
                    vs->slot[s_idx].u = flm_clampf(ph_next / span_cur, 0.0f, 0.99f);
                    vs->slot[s_idx].span = span_cur;
                    vs->slot[s_idx].fph_l = c_ph0;
                    vs->slot[s_idx].fph_r = c_ph0;
                    vs->slot[s_idx].fph2 = c_ph0;
                    vs->slot[s_idx].fph3 = c_ph0;
                    vs->slot[s_idx].j_frm = vs->grain_j_frm;
                    vs->slot[s_idx].shim = vs->grain_shim;
                    inv_span[s_idx] = 1.0f / span_cur;
                    {
                        float eff_sp = flm_clampf(span_cur, 0.10f, 1.55f);
                        float rms_mk = flm_rsqrtf(eff_sp);
                        if (rms_mk > 2.45f) rms_mk = 2.45f;
                        mk_scale[s_idx] = 0.84f * rms_mk * mask_mk;
                    }
                    vs->cur_slot = (uint8_t)s_idx;
                    spawned_slot = s_idx;
                }
                if (vis) {
                    vis->mask_hist = (vis->mask_hist << 1) | (vs->grain_masked ? 0u : 1u);
                }
            }
            ph = ph_next;

            float sum_l = 0.0f, sum_r = 0.0f;
            for (si = 0u; si < 2u; si++) {
                fl_pulsar_grain_slot_t *sl = &vs->slot[si];
                if (!sl->active)
                    continue;

                if (si != spawned_slot)
                    sl->u += dt * inv_span[si];

                if (sl->u >= 1.0f) {
                    sl->active = 0u;
                    continue;
                }

                float u = sl->u;
                float win = uses_win ? fl_pulsar_window_seg(u, win_seg, win_frac) : 1.0f;
                float f_eff = form_cur * sl->j_frm;
                float f_dt_base = dt * f_eff * (1.0f + 0.45f * (1.0f - duty_cur));
                float f_dt_l = flm_clampf(f_dt_base * st_l_mul, 1e-5f, 0.45f);
                float f_dt_r = has_stereo ? flm_clampf(f_dt_base * st_r_mul, 1e-5f, 0.45f) : f_dt_l;
                float aa_l = (f_dt_l > 0.34f) ? flm_clampf((0.45f - f_dt_l) * (1.0f / 0.11f), 0.0f, 1.0f) : 1.0f;
                float aa_r = has_stereo ? ((f_dt_r > 0.34f) ? flm_clampf((0.45f - f_dt_r) * (1.0f / 0.11f), 0.0f, 1.0f) : 1.0f) : aa_l;

                float g_l = 0.0f, g_r = 0.0f;
                switch (mode) {
                case FL_PLS_FOF: {
                    float skirt = (u < 0.10f) ? (0.5f - 0.5f * fl_pulsar_sin_turns_fast(0.25f + 5.0f * u)) : 1.0f;
                    float tail = (u > 0.90f) ? (0.5f + 0.5f * fl_pulsar_sin_turns_fast(0.25f + 5.0f * (u - 0.90f))) : 1.0f;
                    float env_fof = skirt * tail * fl_pulsar_exp_fast(fof_dec * u) * fof_g;
                    float c_l = fl_pulsar_carrier_hoisted(sl->fph_l, f_dt_l, u, car_i0, car_frac, car_raw_sine, shape01, drive01);
                    float c_r = has_stereo ? fl_pulsar_carrier_hoisted(sl->fph_r, f_dt_r, u, car_i0, car_frac, car_raw_sine, shape01, drive01) : c_l;
                    g_l = c_l * env_fof;
                    g_r = c_r * env_fof;
                    break;
                }
                case FL_PLS_VOSIM: {
                    float s_l = fl_pulsar_sin_turns_fast(sl->fph_l * 0.5f);
                    float s_r = has_stereo ? fl_pulsar_sin_turns_fast(sl->fph_r * 0.5f) : s_l;
                    float pulse_dec = fl_pulsar_exp_fast(vos_dec * u);
                    float vos_l = (s_l * s_l * 2.0f - 1.0f) * pulse_dec;
                    float vos_r = (s_r * s_r * 2.0f - 1.0f) * pulse_dec;
                    g_l = vos_l * win * 1.12f;
                    g_r = vos_r * win * 1.12f;
                    break;
                }
                case FL_PLS_GLISS: {
                    float chirp = 1.0f + gliss_k * (u - 0.5f);
                    f_dt_l = flm_clampf(f_dt_l * chirp, 1e-5f, 0.45f);
                    f_dt_r = has_stereo ? flm_clampf(f_dt_r * chirp, 1e-5f, 0.45f) : f_dt_l;
                    float c_l = fl_pulsar_carrier_hoisted(sl->fph_l, f_dt_l, u, car_i0, car_frac, car_raw_sine, shape01, drive01);
                    float c_r = has_stereo ? fl_pulsar_carrier_hoisted(sl->fph_r, f_dt_r, u, car_i0, car_frac, car_raw_sine, shape01, drive01) : c_l;
                    g_l = c_l * win * 1.40f;
                    g_r = c_r * win * 1.40f;
                    break;
                }
                case FL_PLS_DUAL_FORM: {
                    float f2_dt = flm_clampf(f_dt_base * dual_f2_r, 1e-5f, 0.45f);
                    float aa2 = (f2_dt > 0.34f) ? flm_clampf((0.45f - f2_dt) * (1.0f / 0.11f), 0.0f, 1.0f) : 1.0f;
                    float v2 = fl_pulsar_sin_turns_fast(sl->fph2) * aa2;
                    float c_l = fl_pulsar_carrier_hoisted(sl->fph_l, f_dt_l, u, car_i0, car_frac, car_raw_sine, shape01, drive01);
                    float c_r = has_stereo ? fl_pulsar_carrier_hoisted(sl->fph_r, f_dt_r, u, car_i0, car_frac, car_raw_sine, shape01, drive01) : c_l;
                    sl->fph2 = fl_pulsar_wrap01(sl->fph2 + f2_dt);
                    g_l = (c_l * 0.84f + v2 * 0.48f) * win;
                    g_r = (c_r * 0.84f + v2 * dual_r_gain) * win;
                    break;
                }
                case FL_PLS_VOWEL_3F: {
                    float jfs = sl->j_frm * inv_fs;
                    float f1_dt_l = flm_clampf(f1_hz_base * jfs * (1.0f - 0.03f * spread01), 1e-5f, 0.45f);
                    float f1_dt_r = flm_clampf(f1_hz_base * jfs * (1.0f + 0.03f * spread01), 1e-5f, 0.45f);
                    float f2_dt   = flm_clampf(f2_hz_base * jfs, 1e-5f, 0.45f);
                    float f3_dt   = flm_clampf(f3_hz_base * jfs, 1e-5f, 0.45f);
                    f_dt_l = f1_dt_l;
                    f_dt_r = f1_dt_r;
                    aa_l = (f1_dt_l > 0.34f) ? flm_clampf((0.45f - f1_dt_l) * (1.0f / 0.11f), 0.0f, 1.0f) : 1.0f;
                    aa_r = (f1_dt_r > 0.34f) ? flm_clampf((0.45f - f1_dt_r) * (1.0f / 0.11f), 0.0f, 1.0f) : 1.0f;
                    float aa2 = (f2_dt > 0.34f) ? flm_clampf((0.45f - f2_dt) * (1.0f / 0.11f), 0.0f, 1.0f) : 1.0f;
                    float aa3 = (f3_dt > 0.34f) ? flm_clampf((0.45f - f3_dt) * (1.0f / 0.11f), 0.0f, 1.0f) : 1.0f;

                    float skirt = (u < 0.09f) ? (0.5f - 0.5f * fl_pulsar_sin_turns_fast(0.25f + (0.5f / 0.09f) * u)) : 1.0f;
                    float tail  = (u > 0.90f) ? (0.5f + 0.5f * fl_pulsar_sin_turns_fast(0.25f + 5.0f * (u - 0.90f))) : 1.0f;
                    float st = skirt * tail;
                    float env1 = st * fl_pulsar_exp_fast(vow_dec_b * u);
                    float env2 = st * fl_pulsar_exp_fast((vow_dec_b * 1.35f) * u);
                    float env3 = st * fl_pulsar_exp_fast((vow_dec_b * 1.75f) * u);

                    float c1_l = fl_pulsar_carrier_hoisted(sl->fph_l, f1_dt_l, u, v_car_i0, v_car_frac, v_car_raw_sine, v_shape01, v_drive01);
                    float c1_r = has_stereo ? fl_pulsar_carrier_hoisted(sl->fph_r, f1_dt_r, u, v_car_i0, v_car_frac, v_car_raw_sine, v_shape01, v_drive01) : c1_l;
                    float c2 = fl_pulsar_sin_turns_fast(sl->fph2) * aa2;
                    float c3 = fl_pulsar_sin_turns_fast(sl->fph3) * aa3;
                    sl->fph2 = fl_pulsar_wrap01(sl->fph2 + f2_dt);
                    sl->fph3 = fl_pulsar_wrap01(sl->fph3 + f3_dt);

                    g_l = (c1_l * env1 * 1.10f + c2 * env2 * vow_f2_gl + c3 * env3 * vow_f3_gl) * 1.35f;
                    g_r = (c1_r * env1 * 1.10f + c2 * env2 * vow_f2_gr + c3 * env3 * vow_f3_gr) * 1.35f;
                    break;
                }
                case FL_PLS_BURST_SUB: {
                    float fm_rat = burst_fm_rat_base + 0.37f * jitter01 * (sl->j_frm - 1.0f);
                    if (fm_rat < 0.5f) fm_rat = 0.5f;
                    float fm_nyq_l = (f_dt_l < 0.18f) ? 1.0f : flm_clampf((0.38f - f_dt_l) * 5.0f, 0.08f, 1.0f);
                    float fm_nyq_r = has_stereo ? ((f_dt_r < 0.18f) ? 1.0f : flm_clampf((0.38f - f_dt_r) * 5.0f, 0.08f, 1.0f)) : fm_nyq_l;
                    float ph_m_l = fl_pulsar_wrap01(sl->fph_l + burst_fm_idx * fm_nyq_l * fl_pulsar_sin_turns_fast(sl->fph_l * fm_rat));
                    float ph_m_r = has_stereo
                                 ? fl_pulsar_wrap01(sl->fph_r + burst_fm_idx * fm_nyq_r * fl_pulsar_sin_turns_fast(sl->fph_r * fm_rat))
                                 : ph_m_l;
                    float car_l = fl_pulsar_carrier_hoisted(ph_m_l, f_dt_l, u, car_i0, car_frac, car_raw_sine, shape01, drive01);
                    float car_r = has_stereo ? fl_pulsar_carrier_hoisted(ph_m_r, f_dt_r, u, car_i0, car_frac, car_raw_sine, shape01, drive01) : car_l;
                    float sub_add = (burst_s > 0u) ? (0.24f * fl_pulsar_sin_turns_fast(vs->sub_ph)) : 0.0f;
                    g_l = (car_l + sub_add) * win * sl->shim * burst_mk;
                    g_r = (car_r + sub_add) * win * sl->shim * burst_mk;
                    break;
                }
                case FL_PLS_STOCH_MASK: {
                    float c_l = fl_pulsar_carrier_hoisted(sl->fph_l, f_dt_l, u, car_i0, car_frac, car_raw_sine, shape01, drive01);
                    float c_r = has_stereo ? fl_pulsar_carrier_hoisted(sl->fph_r, f_dt_r, u, car_i0, car_frac, car_raw_sine, shape01, drive01) : c_l;
                    g_l = c_l * win * sl->shim * 1.20f;
                    g_r = c_r * win * sl->shim * 1.20f;
                    break;
                }
                case FL_PLS_PULSAR:
                default: {
                    float c_l = fl_pulsar_carrier_hoisted(sl->fph_l, f_dt_l, u, car_i0, car_frac, car_raw_sine, shape01, drive01);
                    float c_r = has_stereo ? fl_pulsar_carrier_hoisted(sl->fph_r, f_dt_r, u, car_i0, car_frac, car_raw_sine, shape01, drive01) : c_l;
                    g_l = c_l * win;
                    g_r = c_r * win;
                    break;
                }
                }

                sl->fph_l = fl_pulsar_wrap01(sl->fph_l + f_dt_l);
                sl->fph_r = has_stereo ? fl_pulsar_wrap01(sl->fph_r + f_dt_r) : sl->fph_l;

                sum_l += g_l * aa_l * mk_scale[si];
                sum_r += g_r * aa_r * mk_scale[si];
            }

            float in_l = flm_clampf(sum_l, -2.0f, 2.0f);
            float in_r = flm_clampf(has_stereo ? sum_r : in_l, -2.0f, 2.0f);

#if !defined(__PI32V2__)
            float u0, u1, d0, d1;
            flm_hiir_2x_up(&vs->hiir_l_up, in_l, &u0, &u1);
            d0 = flm_softclip_adaa2(u0 * drv_gain, &vs->adaa_drv_l) * drv_comp;
            d1 = flm_softclip_adaa2(u1 * drv_gain, &vs->adaa_drv_l) * drv_comp;
            float drv_l = flm_hiir_2x_down(&vs->hiir_l_dn, d0, d1);
            float dc_l = drv_l - dc_xl + 0.9965f * dc_yl;
            dc_xl = drv_l; dc_yl = dc_l;
            float y_l = flm_clampf(dc_l, -0.84f, 0.84f);

            float y_r;
            if (has_stereo) {
                float ru0, ru1, rd0, rd1;
                flm_hiir_2x_up(&vs->hiir_r_up, in_r, &ru0, &ru1);
                rd0 = flm_softclip_adaa2(ru0 * drv_gain, &vs->adaa_drv_r) * drv_comp;
                rd1 = flm_softclip_adaa2(ru1 * drv_gain, &vs->adaa_drv_r) * drv_comp;
                float drv_r = flm_hiir_2x_down(&vs->hiir_r_dn, rd0, rd1);
                float dc_r = drv_r - dc_xr + 0.9965f * dc_yr;
                dc_xr = drv_r; dc_yr = dc_r;
                y_r = flm_clampf(dc_r, -0.84f, 0.84f);
            } else {
                vs->hiir_r_up = vs->hiir_l_up;
                vs->hiir_r_dn = vs->hiir_l_dn;
                vs->adaa_drv_r = vs->adaa_drv_l;
                dc_xr = dc_xl; dc_yr = dc_yl;
                y_r = y_l;
            }
#else
            float drv_l = flm_tanh_adaa1(in_l * drv_gain, &vs->adaa_l_x1, &vs->adaa_l_F1) * drv_comp;
            float dc_l = drv_l - dc_xl + 0.9965f * dc_yl;
            dc_xl = drv_l; dc_yl = dc_l;
            float y_l = flm_clampf(dc_l, -0.84f, 0.84f);
            float y_r;
            if (has_stereo) {
                float drv_r = flm_tanh_adaa1(in_r * drv_gain, &vs->adaa_r_x1, &vs->adaa_r_F1) * drv_comp;
                float dc_r = drv_r - dc_xr + 0.9965f * dc_yr;
                dc_xr = drv_r; dc_yr = dc_r;
                y_r = flm_clampf(dc_r, -0.84f, 0.84f);
            } else {
                vs->adaa_r_x1 = vs->adaa_l_x1;
                vs->adaa_r_F1 = vs->adaa_l_F1;
                dc_xr = dc_xl; dc_yr = dc_yl;
                y_r = y_l;
            }
#endif
            float amp_cur = amp0 + d_amp * (float)i;
            float g_voice = amp_cur * vfs_scale;
            out_l[i] += y_l * g_voice;
            out_r[i] += y_r * g_voice;
            i++;
        }
    }

    vs->ph    = ph;
    vs->dc_xl = fl_pulsar_flushf(dc_xl);
    vs->dc_yl = fl_pulsar_flushf(dc_yl);
    vs->dc_xr = fl_pulsar_flushf(dc_xr);
    vs->dc_yr = fl_pulsar_flushf(dc_yr);

    if (vis) {
        float d_cur = flm_clampf(vs->sm_duty.y, 0.05f, 1.0f);
        float f_cur = flm_clampf(vs->sm_form.y, 0.5f, 16.0f);
        uint32_t k;
        vis->duty01 = d_cur;
        vis->formant_ratio = f_cur;
        vis->drive01 = drive01;
        vis->mode = (uint8_t)mode;
        vis->active = 1u;
        for (k = 0u; k < 64u; k++) {
            float pt = (float)k * (1.0f / 63.0f);
            if (pt < d_cur) {
                float u_v = pt / d_cur;
                float w_v = fl_pulsar_window_seg(u_v, win_seg, win_frac);
                if (mode == FL_PLS_VOWEL_3F) {
                    float f1r = f1_hz_base * inv_fs / dt_base;
                    float f2r = f2_hz_base * inv_fs / dt_base;
                    float f3r = f3_hz_base * inv_fs / dt_base;
                    float vv = 0.55f * fl_pulsar_sin_turns_fast(u_v * f1r * d_cur)
                             + 0.30f * fl_pulsar_sin_turns_fast(u_v * f2r * d_cur)
                             + 0.18f * fl_pulsar_sin_turns_fast(u_v * f3r * d_cur);
                    vis->wave[k] = flm_clampf(vv * w_v, -1.0f, 1.0f);
                } else {
                    float ph_v = u_v * f_cur;
                    if (mode == FL_PLS_BURST_SUB) {
                        float fm_r = 1.0f + 3.0f * shape01;
                        ph_v = fl_pulsar_wrap01(ph_v + (0.18f + 0.30f * drive01) * fl_pulsar_sin_turns_fast(ph_v * fm_r));
                    } else {
                        ph_v = fl_pulsar_wrap01(ph_v);
                    }
                    float c_v = fl_pulsar_carrier_hoisted(ph_v, 0.02f, u_v, car_i0, car_frac, car_raw_sine, shape01, drive01);
                    vis->wave[k] = flm_clampf(c_v * w_v, -1.0f, 1.0f);
                }
            } else {
                vis->wave[k] = 0.0f;
            }
        }
        if (mode == FL_PLS_VOWEL_3F) {
            float b1 = flm_clampf(flm_log2f(f1_hz_base / 180.0f) * 1.507f, 0.2f, 7.2f);
            float b2 = flm_clampf(flm_log2f(f2_hz_base / 180.0f) * 1.507f, 0.2f, 7.2f);
            float b3 = flm_clampf(flm_log2f(f3_hz_base / 180.0f) * 1.507f, 0.2f, 7.2f);
            for (k = 0u; k < 8u; k++) {
                float d1 = (float)k - b1;
                float d2 = (float)k - b2;
                float d3 = (float)k - b3;
                float e = fl_pulsar_exp_fast(-1.25f * d1 * d1)
                        + 0.72f * fl_pulsar_exp_fast(-1.15f * d2 * d2)
                        + 0.46f * fl_pulsar_exp_fast(-1.05f * d3 * d3);
                vis->spec[k] = flm_clampf(0.06f + 0.90f * e, 0.04f, 1.0f);
            }
        } else {
            float center = flm_clampf(flm_log2f(f_cur * 2.0f) * 1.45f, 0.3f, 7.2f);
            for (k = 0u; k < 8u; k++) {
                float df = (float)k - center;
                float bw = 0.45f + 0.90f * (1.0f - d_cur) + 0.28f * car_wm;
                float e = fl_pulsar_exp_fast(-(df * df) / (2.0f * bw * bw));
                if (mode == FL_PLS_DUAL_FORM) {
                    float df2 = (float)k - flm_clampf(center + 1.8f + shape01, 0.5f, 7.6f);
                    e = flm_clampf(e + 0.65f * fl_pulsar_exp_fast(-(df2 * df2) / (2.0f * bw * bw)), 0.0f, 1.0f);
                } else if (mode == FL_PLS_BURST_SUB) {
                    float df_sub = (float)k - flm_clampf(center - 2.0f, 0.1f, 6.5f);
                    e = flm_clampf(e + 0.48f * fl_pulsar_exp_fast(-(df_sub * df_sub) / 0.85f), 0.0f, 1.0f);
                }
                vis->spec[k] = 0.06f + 0.92f * e;
            }
        }
    }

    fl_audio_ftz_leave(ftz);
}

#ifdef __cplusplus
}
#endif

#endif /* FL_ORIG_PULSAR_KERNEL_H */
