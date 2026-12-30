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

/* Continuous 5-window morph over u in [0, 1]:
 *   0.00: Hann -> 0.25: Sinc-Hann -> 0.50: Gaussian -> 0.75: Exp-FOF -> 1.00: Tukey */
static inline float fl_pulsar_window(float u, float shape01)
{
    float uc = flm_clampf(u, 0.0f, 1.0f);
    float s = flm_clampf(shape01, 0.0f, 1.0f) * 4.0f;
    float hann = 0.5f - 0.5f * flm_cosf(FLM_TAU * uc);
    float w0, w1, frac;

    if (s < 1.0f) {
        float x = (uc - 0.5f) * 3.0f * FLM_PI;
        float sinc_v = (flm_fabsf(x) < 1e-3f) ? 1.0f : (flm_sinf(x) / x);
        float w_sinc = flm_clampf(sinc_v * hann * 1.15f, -0.35f, 1.0f);
        w0 = hann;
        w1 = w_sinc;
        frac = s;
    } else if (s < 2.0f) {
        float x = (uc - 0.5f) * 3.0f * FLM_PI;
        float sinc_v = (flm_fabsf(x) < 1e-3f) ? 1.0f : (flm_sinf(x) / x);
        float w_sinc = flm_clampf(sinc_v * hann * 1.15f, -0.35f, 1.0f);
        float g_raw = flm_expf(-11.0f * (uc - 0.5f) * (uc - 0.5f));
        float g_edge = 0.06392786f;
        float w_gauss = flm_clampf((g_raw - g_edge) / (1.0f - g_edge), 0.0f, 1.0f);
        w0 = w_sinc;
        w1 = w_gauss;
        frac = s - 1.0f;
    } else if (s < 3.0f) {
        float g_raw = flm_expf(-11.0f * (uc - 0.5f) * (uc - 0.5f));
        float g_edge = 0.06392786f;
        float w_gauss = flm_clampf((g_raw - g_edge) / (1.0f - g_edge), 0.0f, 1.0f);
        float att = (uc < 0.14f) ? (0.5f - 0.5f * flm_cosf(FLM_PI * (uc / 0.14f))) : 1.0f;
        float tail = (uc > 0.88f) ? (0.5f + 0.5f * flm_cosf(FLM_PI * ((uc - 0.88f) / 0.12f))) : 1.0f;
        float w_exp = att * tail * flm_expf(-3.2f * uc) * 1.42f;
        w0 = w_gauss;
        w1 = w_exp;
        frac = s - 2.0f;
    } else {
        float att = (uc < 0.14f) ? (0.5f - 0.5f * flm_cosf(FLM_PI * (uc / 0.14f))) : 1.0f;
        float tail = (uc > 0.88f) ? (0.5f + 0.5f * flm_cosf(FLM_PI * ((uc - 0.88f) / 0.12f))) : 1.0f;
        float w_exp = att * tail * flm_expf(-3.2f * uc) * 1.42f;
        float w_tuk = 1.0f;
        if (uc < 0.14f) {
            w_tuk = 0.5f - 0.5f * flm_cosf(FLM_PI * (uc / 0.14f));
        } else if (uc > 0.86f) {
            w_tuk = 0.5f - 0.5f * flm_cosf(FLM_PI * ((1.0f - uc) / 0.14f));
        }
        w0 = w_exp;
        w1 = w_tuk;
        frac = s - 3.0f;
    }

    return w0 + (w1 - w0) * frac;
}

/* Multi-waveform pulsaret carrier morphing via SHAPE + DRIVE:
 *   0.00 Pure Sine -> 0.25 Warm Triangle -> 0.50 Harmonic Saw-Fold
 *   -> 0.75 Bandlimited Pulse -> 1.00 FM-Pulsaret */
static inline float fl_pulsar_carrier_stage(uint32_t stage, float ph, float f_dt,
                                            float shape01, float drive01, float u)
{
    switch (stage) {
    case 0u:
        return flm_sin_turns(ph);
    case 1u: {
        float nyq3 = (f_dt < 0.14f) ? 1.0f : flm_clampf((0.16f - f_dt) * 20.0f, 0.0f, 1.0f);
        float nyq5 = (f_dt < 0.08f) ? 1.0f : flm_clampf((0.10f - f_dt) * 20.0f, 0.0f, 1.0f);
        return 1.08f * (flm_sin_turns(ph)
                        - 0.111111f * nyq3 * flm_sin_turns(ph * 3.0f)
                        + 0.04f * nyq5 * flm_sin_turns(ph * 5.0f));
    }
    case 2u: {
        float nyq2 = (f_dt < 0.21f) ? 1.0f : flm_clampf((0.24f - f_dt) * 16.0f, 0.0f, 1.0f);
        float nyq3 = (f_dt < 0.14f) ? 1.0f : flm_clampf((0.16f - f_dt) * 20.0f, 0.0f, 1.0f);
        float nyq4 = (f_dt < 0.10f) ? 1.0f : flm_clampf((0.12f - f_dt) * 20.0f, 0.0f, 1.0f);
        float raw_saw = flm_sin_turns(ph)
                      + 0.500f * nyq2 * flm_sin_turns(ph * 2.0f)
                      + 0.333f * nyq3 * flm_sin_turns(ph * 3.0f)
                      + 0.250f * nyq4 * flm_sin_turns(ph * 4.0f);
        float fold_drv = 1.32f + 0.88f * drive01;
        return flm_sinf(raw_saw * fold_drv) * 0.94f;
    }
    case 3u: {
        float pw = 0.50f - 0.24f * shape01;
        float pl = (ph < pw ? 1.0f : -1.0f)
                 + fl_pulsar_polyblep(ph, f_dt)
                 - fl_pulsar_polyblep(fl_pulsar_wrap01(ph - pw), f_dt)
                 - (2.0f * pw - 1.0f);
        float aa_p = (f_dt < 0.30f) ? 1.0f : flm_clampf((0.42f - f_dt) / 0.12f, 0.0f, 1.0f);
        return pl * 0.86f * aa_p + flm_sin_turns(ph) * (1.0f - aa_p);
    }
    case 4u:
    default: {
        float nyq_fm = (f_dt < 0.16f) ? 1.0f : flm_clampf((0.36f - f_dt) / 0.20f, 0.08f, 1.0f);
        float mod_r = 1.5f + 1.5f * shape01;
        float mod_idx = (0.18f + 0.32f * drive01) * nyq_fm * (1.0f - 0.22f * u);
        return flm_sin_turns(fl_pulsar_wrap01(ph + mod_idx * flm_sin_turns(ph * mod_r)));
    }
    }
}

static inline float fl_pulsar_carrier(float ph, float f_dt, float shape01, float drive01, float u)
{
    float wm = flm_clampf(0.65f * shape01 + 0.55f * drive01, 0.0f, 1.0f);
    if (wm <= 0.002f)
        return flm_sin_turns(ph);
    float s = wm * 4.0f;
    uint32_t i0 = (uint32_t)s;
    if (i0 >= 4u)
        return fl_pulsar_carrier_stage(4u, ph, f_dt, shape01, drive01, u);
    float frac = s - (float)i0;
    float c0 = fl_pulsar_carrier_stage(i0, ph, f_dt, shape01, drive01, u);
    float c1 = fl_pulsar_carrier_stage(i0 + 1u, ph, f_dt, shape01, drive01, u);
    return c0 + (c1 - c0) * frac;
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

    uint32_t burst_b = 1u, burst_s = 0u;
    float burst_mk = 1.0f;
    if (mode == FL_PLS_BURST_SUB) {
        fl_pulsar_burst_ratio(mask01, &burst_b, &burst_s);
        burst_mk = flm_sqrtf((float)(burst_b + burst_s) / (float)burst_b);
        if (burst_mk > 2.15f) burst_mk = 2.15f;
    }

    float f1_hz_base = 500.0f, f2_hz_base = 1500.0f, f3_hz_base = 2500.0f;
    if (mode == FL_PLS_VOWEL_3F)
        fl_pulsar_eval_vowel_hz(form_p, shape01, &f1_hz_base, &f2_hz_base, &f3_hz_base);

    float d_amp = (amp1 - amp0) / (float)n;
    float ph = vs->ph;
    float dc_xl = vs->dc_xl, dc_yl = vs->dc_yl;
    float dc_xr = vs->dc_xr, dc_yr = vs->dc_yr;
    uint32_t i, si;

    for (i = 0u; i < n; i++) {
        float duty_cur = flm_clampf(flm_tpt_smooth_step(&vs->sm_duty, target_duty, g_duty), 0.05f, 1.0f);
        float form_cur = flm_clampf(flm_tpt_smooth_step(&vs->sm_form, target_form, g_form), 0.5f, 16.0f);
        float dt = flm_clampf(dt_base * vs->grain_j_per, 1e-5f, 0.42f);

        /* Enforce minimum 2.5 samples inside duty window to avoid Nyquist grain aliasing */
        float min_duty = 2.5f * dt;
        if (min_duty > 0.96f) min_duty = 0.96f;
        if (duty_cur < min_duty) duty_cur = min_duty;

        float span_cur = fl_pulsar_compute_span(mode, duty_cur);

        if (mode == FL_PLS_BURST_SUB) {
            float sub_dt = dt / (float)(burst_b + burst_s);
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
                sl->u += dt / sl->span;

            if (sl->u >= 1.0f) {
                sl->active = 0u;
                continue;
            }

            float u = sl->u;
            float win = fl_pulsar_window(u, shape01);
            float f_eff = form_cur * sl->j_frm;
            float f_dt_base = dt * f_eff * (1.0f + 0.45f * (1.0f - duty_cur));
            float f_dt_l = flm_clampf(f_dt_base * (1.0f - 0.16f * spread01), 1e-5f, 0.45f);
            float f_dt_r = flm_clampf(f_dt_base * (1.0f + 0.16f * spread01), 1e-5f, 0.45f);
            float aa_l = (f_dt_l > 0.34f) ? flm_clampf((0.45f - f_dt_l) / 0.11f, 0.0f, 1.0f) : 1.0f;
            float aa_r = (f_dt_r > 0.34f) ? flm_clampf((0.45f - f_dt_r) / 0.11f, 0.0f, 1.0f) : 1.0f;

            float g_l = 0.0f, g_r = 0.0f;
            switch (mode) {
            case FL_PLS_FOF: {
                float skirt = (u < 0.10f) ? (0.5f - 0.5f * flm_sin_turns(0.25f + 5.0f * u)) : 1.0f;
                float tail = (u > 0.90f) ? (0.5f + 0.5f * flm_sin_turns(0.25f + 5.0f * (u - 0.90f))) : 1.0f;
                float env_fof = skirt * tail * flm_expf(-(1.6f + 3.2f * (1.0f - shape01)) * u);
                float fof_g = 2.05f + 0.70f * (1.0f - shape01);
                float c_l = fl_pulsar_carrier(sl->fph_l, f_dt_l, shape01, drive01, u);
                float c_r = has_stereo ? fl_pulsar_carrier(sl->fph_r, f_dt_r, shape01, drive01, u) : c_l;
                g_l = c_l * env_fof * fof_g;
                g_r = c_r * env_fof * fof_g;
                break;
            }
            case FL_PLS_VOSIM: {
                float s_l = flm_sin_turns(sl->fph_l * 0.5f);
                float s_r = has_stereo ? flm_sin_turns(sl->fph_r * 0.5f) : s_l;
                float pulse_dec = flm_expf(-(1.0f + 1.8f * shape01) * u);
                float vos_l = (s_l * s_l * 2.0f - 1.0f) * pulse_dec;
                float vos_r = (s_r * s_r * 2.0f - 1.0f) * pulse_dec;
                g_l = vos_l * win * 1.12f;
                g_r = vos_r * win * 1.12f;
                break;
            }
            case FL_PLS_GLISS: {
                float chirp = 1.0f + (shape01 - 0.35f) * 1.20f * (u - 0.5f);
                f_dt_l = flm_clampf(f_dt_l * chirp, 1e-5f, 0.45f);
                f_dt_r = flm_clampf(f_dt_r * chirp, 1e-5f, 0.45f);
                float c_l = fl_pulsar_carrier(sl->fph_l, f_dt_l, shape01, drive01, u);
                float c_r = has_stereo ? fl_pulsar_carrier(sl->fph_r, f_dt_r, shape01, drive01, u) : c_l;
                g_l = c_l * win * 1.40f;
                g_r = c_r * win * 1.40f;
                break;
            }
            case FL_PLS_DUAL_FORM: {
                float f2_dt = flm_clampf(f_dt_base * (1.52f + 0.95f * shape01), 1e-5f, 0.45f);
                float aa2 = (f2_dt > 0.34f) ? flm_clampf((0.45f - f2_dt) / 0.11f, 0.0f, 1.0f) : 1.0f;
                float v2 = flm_sin_turns(sl->fph2) * aa2;
                float c_l = fl_pulsar_carrier(sl->fph_l, f_dt_l, shape01, drive01, u);
                float c_r = has_stereo ? fl_pulsar_carrier(sl->fph_r, f_dt_r, shape01, drive01, u) : c_l;
                sl->fph2 = fl_pulsar_wrap01(sl->fph2 + f2_dt);
                g_l = (c_l * 0.84f + v2 * 0.48f) * win;
                g_r = (c_r * 0.84f + v2 * (0.48f * (1.0f - 0.65f * spread01))) * win;
                break;
            }
            case FL_PLS_VOWEL_3F: {
                /* Absolute-frequency (Hz) triple formant decoupled from pitch dt */
                float f1_dt_l = flm_clampf(f1_hz_base * sl->j_frm * inv_fs * (1.0f - 0.03f * spread01), 1e-5f, 0.45f);
                float f1_dt_r = flm_clampf(f1_hz_base * sl->j_frm * inv_fs * (1.0f + 0.03f * spread01), 1e-5f, 0.45f);
                float f2_dt   = flm_clampf(f2_hz_base * sl->j_frm * inv_fs, 1e-5f, 0.45f);
                float f3_dt   = flm_clampf(f3_hz_base * sl->j_frm * inv_fs, 1e-5f, 0.45f);
                f_dt_l = f1_dt_l;
                f_dt_r = f1_dt_r;
                aa_l = (f1_dt_l > 0.34f) ? flm_clampf((0.45f - f1_dt_l) / 0.11f, 0.0f, 1.0f) : 1.0f;
                aa_r = (f1_dt_r > 0.34f) ? flm_clampf((0.45f - f1_dt_r) / 0.11f, 0.0f, 1.0f) : 1.0f;
                float aa2 = (f2_dt > 0.34f) ? flm_clampf((0.45f - f2_dt) / 0.11f, 0.0f, 1.0f) : 1.0f;
                float aa3 = (f3_dt > 0.34f) ? flm_clampf((0.45f - f3_dt) / 0.11f, 0.0f, 1.0f) : 1.0f;

                float skirt = (u < 0.09f) ? (0.5f - 0.5f * flm_sin_turns(0.25f + (0.5f / 0.09f) * u)) : 1.0f;
                float tail  = (u > 0.90f) ? (0.5f + 0.5f * flm_sin_turns(0.25f + 5.0f * (u - 0.90f))) : 1.0f;
                float dec_b = 1.6f + 1.8f * (1.0f - shape01);
                float env1 = skirt * tail * flm_expf(-dec_b * u);
                float env2 = skirt * tail * flm_expf(-(dec_b * 1.35f) * u);
                float env3 = skirt * tail * flm_expf(-(dec_b * 1.75f) * u);

                float c1_l = fl_pulsar_carrier(sl->fph_l, f1_dt_l, shape01 * 0.45f, drive01 * 0.50f, u);
                float c1_r = has_stereo ? fl_pulsar_carrier(sl->fph_r, f1_dt_r, shape01 * 0.45f, drive01 * 0.50f, u) : c1_l;
                float c2 = flm_sin_turns(sl->fph2) * aa2;
                float c3 = flm_sin_turns(sl->fph3) * aa3;
                sl->fph2 = fl_pulsar_wrap01(sl->fph2 + f2_dt);
                sl->fph3 = fl_pulsar_wrap01(sl->fph3 + f3_dt);

                float f2_l = c2 * (1.0f + 0.32f * spread01);
                float f2_r = c2 * (1.0f - 0.32f * spread01);
                float f3_l = c3 * (1.0f - 0.45f * spread01);
                float f3_r = c3 * (1.0f + 0.45f * spread01);
                g_l = (c1_l * env1 * 1.10f + f2_l * env2 * 0.64f + f3_l * env3 * 0.38f) * 1.35f;
                g_r = (c1_r * env1 * 1.10f + f2_r * env2 * 0.64f + f3_r * env3 * 0.38f) * 1.35f;
                break;
            }
            case FL_PLS_BURST_SUB: {
                float fm_rat = 1.0f + 3.0f * shape01 + 0.37f * jitter01 * (sl->j_frm - 1.0f);
                if (fm_rat < 0.5f) fm_rat = 0.5f;
                float fm_nyq_l = (f_dt_l < 0.18f) ? 1.0f : flm_clampf((0.38f - f_dt_l) / 0.20f, 0.08f, 1.0f);
                float fm_nyq_r = (f_dt_r < 0.18f) ? 1.0f : flm_clampf((0.38f - f_dt_r) / 0.20f, 0.08f, 1.0f);
                float fm_idx = 0.18f + 0.34f * drive01 + 0.12f * shape01;
                float ph_m_l = fl_pulsar_wrap01(sl->fph_l + fm_idx * fm_nyq_l * flm_sin_turns(sl->fph_l * fm_rat));
                float ph_m_r = has_stereo
                             ? fl_pulsar_wrap01(sl->fph_r + fm_idx * fm_nyq_r * flm_sin_turns(sl->fph_r * fm_rat))
                             : ph_m_l;
                float car_l = fl_pulsar_carrier(ph_m_l, f_dt_l, shape01, drive01, u);
                float car_r = has_stereo ? fl_pulsar_carrier(ph_m_r, f_dt_r, shape01, drive01, u) : car_l;
                float sub_add = (burst_s > 0u) ? (0.24f * flm_sin_turns(vs->sub_ph)) : 0.0f;
                g_l = (car_l + sub_add) * win * sl->shim * burst_mk;
                g_r = (car_r + sub_add) * win * sl->shim * burst_mk;
                break;
            }
            case FL_PLS_STOCH_MASK: {
                float c_l = fl_pulsar_carrier(sl->fph_l, f_dt_l, shape01, drive01, u);
                float c_r = has_stereo ? fl_pulsar_carrier(sl->fph_r, f_dt_r, shape01, drive01, u) : c_l;
                g_l = c_l * win * sl->shim * 1.20f;
                g_r = c_r * win * sl->shim * 1.20f;
                break;
            }
            case FL_PLS_PULSAR:
            default: {
                float c_l = fl_pulsar_carrier(sl->fph_l, f_dt_l, shape01, drive01, u);
                float c_r = has_stereo ? fl_pulsar_carrier(sl->fph_r, f_dt_r, shape01, drive01, u) : c_l;
                g_l = c_l * win;
                g_r = c_r * win;
                break;
            }
            }

            sl->fph_l = fl_pulsar_wrap01(sl->fph_l + f_dt_l);
            sl->fph_r = has_stereo ? fl_pulsar_wrap01(sl->fph_r + f_dt_r) : sl->fph_l;

            float eff_span = flm_clampf(sl->span, 0.10f, 1.55f);
            float rms_mk = flm_rsqrtf(eff_span);
            if (rms_mk > 2.45f) rms_mk = 2.45f;
            float mask_mk = (mode == FL_PLS_BURST_SUB) ? 1.0f : (1.0f + 0.30f * mask01);
            float mk_scale = 0.84f * rms_mk * mask_mk;
            sum_l += g_l * aa_l * mk_scale;
            sum_r += g_r * aa_r * mk_scale;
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
                float w_v = fl_pulsar_window(u_v, shape01);
                if (mode == FL_PLS_VOWEL_3F) {
                    float f1r = f1_hz_base * inv_fs / dt_base;
                    float f2r = f2_hz_base * inv_fs / dt_base;
                    float f3r = f3_hz_base * inv_fs / dt_base;
                    float vv = 0.55f * flm_sin_turns(u_v * f1r * d_cur)
                             + 0.30f * flm_sin_turns(u_v * f2r * d_cur)
                             + 0.18f * flm_sin_turns(u_v * f3r * d_cur);
                    vis->wave[k] = flm_clampf(vv * w_v, -1.0f, 1.0f);
                } else {
                    float ph_v = u_v * f_cur;
                    if (mode == FL_PLS_BURST_SUB) {
                        float fm_r = 1.0f + 3.0f * shape01;
                        ph_v = fl_pulsar_wrap01(ph_v + (0.18f + 0.30f * drive01) * flm_sin_turns(ph_v * fm_r));
                    } else {
                        ph_v = fl_pulsar_wrap01(ph_v);
                    }
                    float c_v = fl_pulsar_carrier(ph_v, 0.02f, shape01, drive01, u_v);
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
                float e = flm_expf(-1.25f * d1 * d1)
                        + 0.72f * flm_expf(-1.15f * d2 * d2)
                        + 0.46f * flm_expf(-1.05f * d3 * d3);
                vis->spec[k] = flm_clampf(0.06f + 0.90f * e, 0.04f, 1.0f);
            }
        } else {
            float center = flm_clampf(flm_log2f(f_cur * 2.0f) * 1.45f, 0.3f, 7.2f);
            float wm = flm_clampf(0.65f * shape01 + 0.55f * drive01, 0.0f, 1.0f);
            for (k = 0u; k < 8u; k++) {
                float df = (float)k - center;
                float bw = 0.45f + 0.90f * (1.0f - d_cur) + 0.28f * wm;
                float e = flm_expf(-(df * df) / (2.0f * bw * bw));
                if (mode == FL_PLS_DUAL_FORM) {
                    float df2 = (float)k - flm_clampf(center + 1.8f + shape01, 0.5f, 7.6f);
                    e = flm_clampf(e + 0.65f * flm_expf(-(df2 * df2) / (2.0f * bw * bw)), 0.0f, 1.0f);
                } else if (mode == FL_PLS_BURST_SUB) {
                    float df_sub = (float)k - flm_clampf(center - 2.0f, 0.1f, 6.5f);
                    e = flm_clampf(e + 0.48f * flm_expf(-(df_sub * df_sub) / 0.85f), 0.0f, 1.0f);
                }
                vis->spec[k] = 0.06f + 0.92f * e;
            }
        }
    }
}

#ifdef __cplusplus
}
#endif

#endif /* FL_ORIG_PULSAR_KERNEL_H */
