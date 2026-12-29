/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * #65 PULSAR v2 (ENG_PULSAR, ENGI_PULSAR = 65u) — Curtis Roads / IRCAM FOF & Microsound:
 *   - Native ENG_RENDER_F32 stereo DSP path (+ int32 wrapper)
 *   - 2-slot overlapping grain engine per voice (zero truncation clicks at high DUTY / FOF tails)
 *   - Multi-waveform pulsaret morphing (Pure Sine -> Warm Tri -> Saw-Fold -> BL Pulse -> FM-Pulsaret)
 *     combined with continuous 5-window envelope morph (Hann -> Sinc -> Gaussian -> Exp-FOF -> Tukey)
 *   - 8 Modes:
 *       0 PULSAR     (Curtis Roads pulsaret train)
 *       1 FOF        (IRCAM Forme d'Onde Formantique)
 *       2 VOSIM      (Kaegi squared-sine formant train)
 *       3 STOCH      (Euclidean + stochastic cloud)
 *       4 GLISS      (Chirped formant glissando)
 *       5 DUAL-F     (Dual-formant F1+F2 choir)
 *       6 VOWEL-3F   (Absolute-Hz A-E-I-O-U triple formant F1+F2+F3 decoupled from pitch dt)
 *       7 BURST-SUB  (Curtis Roads Burst:Rest b:s subharmonic masking + FM pulsaret)
 *   - 2x-oversampled HIIR + ADAA2 tanh drive stage, 40 curated presets
 *
 * Zero heap allocations, zero libm calls (uses dsp_float.h), NaN/denormal guarded,
 * ENG_MEM <= 34816 B.
 */
#ifndef UNLEASHED_ENG_PULSAR_C
#define UNLEASHED_ENG_PULSAR_C

#include "../dsp_float.h"
#include "../ul_vapro_wdf.h"
#include "../ul_dsp_compat.h"
#include "ul_v220_engines.h"

#define PULSAR_POLY 16u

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
} pulsar_grain_slot_t;

typedef struct {
    float               ph;             /* Fundamental period phase [0, 1) */
    pulsar_grain_slot_t slot[2];        /* 2-slot overlapping grain pool */
    uint8_t             cur_slot;       /* Most recently triggered slot */
    ul_tpt_smooth_t     sm_duty;        /* TPT-smoothed duty ratio */
    ul_tpt_smooth_t     sm_form;        /* TPT-smoothed formant ratio */
    float               dc_xl, dc_yl;
    float               dc_xr, dc_yr;
#if !defined(__PI32V2__)
    dsp_hiir_2x_t       hiir_l_up;
    dsp_hiir_2x_t       hiir_l_dn;
    dsp_hiir_2x_t       hiir_r_up;
    dsp_hiir_2x_t       hiir_r_dn;
    fm_adaa2_t          adaa_drv_l;
    fm_adaa2_t          adaa_drv_r;
#else
    float               adaa_l_x1, adaa_l_F1;
    float               adaa_r_x1, adaa_r_F1;
#endif
    uint32_t            rng;
    uint32_t            grain_idx;
    float               grain_j_per;    /* Per-grain period jitter multiplier */
    float               grain_j_frm;    /* Per-grain formant jitter multiplier */
    float               grain_shim;     /* Per-grain stochastic amplitude shimmer */
    float               sub_ph;         /* Subharmonic oscillator phase for BURST-SUB */
    uint8_t             grain_masked;   /* 1 = current grain dropped out */
    uint8_t             inited;
} pulsar_vst_t;

typedef struct {
    pulsar_vst_t v[PULSAR_POLY];
} pulsar_mem_t;

#ifdef ENG_MEM_FITS
ENG_MEM_FITS("PULSAR", sizeof(pulsar_mem_t));
#else
_Static_assert(sizeof(pulsar_mem_t) <= 34816u, "PULSAR state over ENG_MEM_PART");
#endif

static inline float pulsar_clampf(float x, float lo, float hi)
{
    return x < lo ? lo : (x > hi ? hi : x);
}

static inline float pulsar_flushf(float x)
{
    if (!(x >= -16.0f && x <= 16.0f))
        return 0.0f;
    return fm_flush(x);
}

static inline uint32_t pulsar_rng(uint32_t *s)
{
    uint32_t x = *s ? *s : 0x50554C53u;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *s = x;
    return x;
}

static inline float pulsar_rand01(uint32_t *s)
{
    return (float)(pulsar_rng(s) >> 8) * (1.0f / 16777216.0f);
}

static inline float pulsar_rand_bi(uint32_t *s)
{
    return pulsar_rand01(s) * 2.0f - 1.0f;
}

static inline float pulsar_wrap01(float x)
{
    x -= fm_floorf(x);
    if (x < 0.0f) x += 1.0f;
    if (x >= 1.0f) x -= 1.0f;
    return x;
}

static inline float pulsar_polyblep(float t, float dt)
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
static float pulsar_window(float u, float shape01)
{
    float uc = pulsar_clampf(u, 0.0f, 1.0f);
    float s = pulsar_clampf(shape01, 0.0f, 1.0f) * 4.0f;
    float hann = 0.5f - 0.5f * fm_cosf(FM_TWO_PI * uc);
    float w0, w1, frac;

    if (s < 1.0f) {
        float x = (uc - 0.5f) * 3.0f * FM_PI;
        float sinc_v = (fm_fabsf(x) < 1e-3f) ? 1.0f : (fm_sinf(x) / x);
        float w_sinc = fm_clampf(sinc_v * hann * 1.15f, -0.35f, 1.0f);
        w0 = hann;
        w1 = w_sinc;
        frac = s;
    } else if (s < 2.0f) {
        float x = (uc - 0.5f) * 3.0f * FM_PI;
        float sinc_v = (fm_fabsf(x) < 1e-3f) ? 1.0f : (fm_sinf(x) / x);
        float w_sinc = fm_clampf(sinc_v * hann * 1.15f, -0.35f, 1.0f);
        float g_raw = fm_expf(-11.0f * (uc - 0.5f) * (uc - 0.5f));
        float g_edge = 0.06392786f;
        float w_gauss = fm_clampf((g_raw - g_edge) / (1.0f - g_edge), 0.0f, 1.0f);
        w0 = w_sinc;
        w1 = w_gauss;
        frac = s - 1.0f;
    } else if (s < 3.0f) {
        float g_raw = fm_expf(-11.0f * (uc - 0.5f) * (uc - 0.5f));
        float g_edge = 0.06392786f;
        float w_gauss = fm_clampf((g_raw - g_edge) / (1.0f - g_edge), 0.0f, 1.0f);
        float att = (uc < 0.14f) ? (0.5f - 0.5f * fm_cosf(FM_PI * (uc / 0.14f))) : 1.0f;
        float tail = (uc > 0.88f) ? (0.5f + 0.5f * fm_cosf(FM_PI * ((uc - 0.88f) / 0.12f))) : 1.0f;
        float w_exp = att * tail * fm_expf(-3.2f * uc) * 1.42f;
        w0 = w_gauss;
        w1 = w_exp;
        frac = s - 2.0f;
    } else {
        float att = (uc < 0.14f) ? (0.5f - 0.5f * fm_cosf(FM_PI * (uc / 0.14f))) : 1.0f;
        float tail = (uc > 0.88f) ? (0.5f + 0.5f * fm_cosf(FM_PI * ((uc - 0.88f) / 0.12f))) : 1.0f;
        float w_exp = att * tail * fm_expf(-3.2f * uc) * 1.42f;
        float w_tuk = 1.0f;
        if (uc < 0.14f)
            w_tuk = 0.5f - 0.5f * fm_cosf(FM_PI * (uc / 0.14f));
        else if (uc > 0.86f)
            w_tuk = 0.5f - 0.5f * fm_cosf(FM_PI * ((1.0f - uc) / 0.14f));
        w0 = w_exp;
        w1 = w_tuk;
        frac = s - 3.0f;
    }

    return w0 + (w1 - w0) * frac;
}

/* Multi-waveform pulsaret carrier morphing via SHAPE + DRIVE:
 *   0.00 Pure Sine -> 0.25 Warm Triangle -> 0.50 Harmonic Saw-Fold
 *   -> 0.75 Bandlimited Pulse -> 1.00 FM-Pulsaret */
static float pulsar_carrier_stage(uint32_t stage, float ph, float f_dt, float shape01, float drive01, float u)
{
    switch (stage) {
    case 0u:
        return fm_sin_turns(ph);
    case 1u: {
        float nyq3 = (f_dt < 0.14f) ? 1.0f : pulsar_clampf((0.16f - f_dt) * 20.0f, 0.0f, 1.0f);
        float nyq5 = (f_dt < 0.08f) ? 1.0f : pulsar_clampf((0.10f - f_dt) * 20.0f, 0.0f, 1.0f);
        return 1.08f * (fm_sin_turns(ph)
                        - 0.111111f * nyq3 * fm_sin_turns(ph * 3.0f)
                        + 0.04f * nyq5 * fm_sin_turns(ph * 5.0f));
    }
    case 2u: {
        float nyq2 = (f_dt < 0.21f) ? 1.0f : pulsar_clampf((0.24f - f_dt) * 16.0f, 0.0f, 1.0f);
        float nyq3 = (f_dt < 0.14f) ? 1.0f : pulsar_clampf((0.16f - f_dt) * 20.0f, 0.0f, 1.0f);
        float nyq4 = (f_dt < 0.10f) ? 1.0f : pulsar_clampf((0.12f - f_dt) * 20.0f, 0.0f, 1.0f);
        float raw_saw = fm_sin_turns(ph)
                      + 0.500f * nyq2 * fm_sin_turns(ph * 2.0f)
                      + 0.333f * nyq3 * fm_sin_turns(ph * 3.0f)
                      + 0.250f * nyq4 * fm_sin_turns(ph * 4.0f);
        float fold_drv = 1.32f + 0.88f * drive01;
        return fm_sinf(raw_saw * fold_drv) * 0.94f;
    }
    case 3u: {
        float pw = 0.50f - 0.24f * shape01;
        float pl = (ph < pw ? 1.0f : -1.0f)
                 + pulsar_polyblep(ph, f_dt)
                 - pulsar_polyblep(pulsar_wrap01(ph - pw), f_dt)
                 - (2.0f * pw - 1.0f);
        float aa_p = (f_dt < 0.30f) ? 1.0f : pulsar_clampf((0.42f - f_dt) / 0.12f, 0.0f, 1.0f);
        return pl * 0.86f * aa_p + fm_sin_turns(ph) * (1.0f - aa_p);
    }
    case 4u:
    default: {
        float nyq_fm = (f_dt < 0.16f) ? 1.0f : pulsar_clampf((0.36f - f_dt) / 0.20f, 0.08f, 1.0f);
        float mod_r = 1.5f + 1.5f * shape01;
        float mod_idx = (0.18f + 0.32f * drive01) * nyq_fm * (1.0f - 0.22f * u);
        return fm_sin_turns(pulsar_wrap01(ph + mod_idx * fm_sin_turns(ph * mod_r)));
    }
    }
}

static inline float pulsar_carrier(float ph, float f_dt, float shape01, float drive01, float u)
{
    float wm = pulsar_clampf(0.65f * shape01 + 0.55f * drive01, 0.0f, 1.0f);
    if (wm <= 0.002f)
        return fm_sin_turns(ph);
    float s = wm * 4.0f;
    uint32_t i0 = (uint32_t)s;
    if (i0 >= 4u)
        return pulsar_carrier_stage(4u, ph, f_dt, shape01, drive01, u);
    float frac = s - (float)i0;
    float c0 = pulsar_carrier_stage(i0, ph, f_dt, shape01, drive01, u);
    float c1 = pulsar_carrier_stage(i0 + 1u, ph, f_dt, shape01, drive01, u);
    return c0 + (c1 - c0) * frac;
}

/* Hybrid Euclidean + stochastic burst dropout gating (grain 0 always passes!) */
static uint8_t pulsar_eval_mask(uint32_t grain_idx, float mask01, uint32_t mode, uint32_t *rng)
{
    if (grain_idx == 0u || mask01 < 0.01f)
        return 0u;

    uint32_t step = grain_idx & 15u;
    uint32_t k = (uint32_t)(16.0f - mask01 * 12.5f + 0.5f);
    if (k < 2u) k = 2u;
    if (k > 16u) k = 16u;
    uint32_t euclid_hit = (((step * k) & 15u) < k) ? 1u : 0u;

    if (mode == PLS_STOCH_MASK) {
        float prob = 1.0f - mask01 * 0.72f;
        return (pulsar_rand01(rng) > prob && !euclid_hit) ? 1u : (pulsar_rand01(rng) > (1.0f - mask01 * 0.48f) ? 1u : 0u);
    }
    if (mask01 < 0.50f)
        return euclid_hit ? 0u : 1u;

    if (!euclid_hit)
        return 1u;
    return (pulsar_rand01(rng) < (mask01 - 0.50f) * 1.15f) ? 1u : 0u;
}

/* Curtis Roads Burst:Rest (b:s) subharmonic masking ratios */
static void pulsar_burst_ratio(float mask01, uint32_t *out_b, uint32_t *out_s)
{
    static const uint8_t B_TBL[10] = { 1, 4, 3, 3, 2, 5, 1, 2, 1, 1 };
    static const uint8_t S_TBL[10] = { 0, 1, 1, 2, 1, 3, 1, 3, 2, 3 };
    uint32_t idx;
    if (mask01 < 0.03f) {
        idx = 0u;
    } else {
        idx = 1u + (uint32_t)(pulsar_clampf((mask01 - 0.03f) / 0.97f, 0.0f, 0.9999f) * 9.0f);
        if (idx > 9u) idx = 9u;
    }
    *out_b = (uint32_t)B_TBL[idx];
    *out_s = (uint32_t)S_TBL[idx];
}

/* Absolute-frequency (Hz) A-E-I-O-U triple formant table for VOWEL-3F */
static const float PULSAR_VOWEL_F[5][3] = {
    { 730.0f, 1090.0f, 2440.0f }, /* A (/a/) */
    { 530.0f, 1840.0f, 2480.0f }, /* E (/e/) */
    { 270.0f, 2290.0f, 3010.0f }, /* I (/i/) */
    { 570.0f,  840.0f, 2410.0f }, /* O (/o/) */
    { 300.0f,  870.0f, 2240.0f }, /* U (/u/) */
};

static inline void pulsar_eval_vowel_hz(float form_p, float shape01, float *f1, float *f2, float *f3)
{
    float vp = pulsar_clampf(form_p, 0.0f, 1.0f) * 4.0f;
    uint32_t v0 = (uint32_t)vp;
    if (v0 >= 4u) v0 = 3u;
    float vf = vp - (float)v0;
    float tract = 0.84f + 0.34f * pulsar_clampf(shape01, 0.0f, 1.0f);
    *f1 = (PULSAR_VOWEL_F[v0][0] + vf * (PULSAR_VOWEL_F[v0 + 1u][0] - PULSAR_VOWEL_F[v0][0])) * tract;
    *f2 = (PULSAR_VOWEL_F[v0][1] + vf * (PULSAR_VOWEL_F[v0 + 1u][1] - PULSAR_VOWEL_F[v0][1])) * tract;
    *f3 = (PULSAR_VOWEL_F[v0][2] + vf * (PULSAR_VOWEL_F[v0 + 1u][2] - PULSAR_VOWEL_F[v0][2])) * tract;
}

static inline float pulsar_compute_span(uint32_t mode, float duty_cur)
{
    if (mode == PLS_FOF || mode == PLS_VOWEL_3F) {
        float ov = pulsar_clampf((duty_cur - 0.35f) * (1.0f / 0.65f), 0.0f, 1.0f);
        return pulsar_clampf(duty_cur * (1.0f + 0.55f * ov), 0.06f, 1.65f);
    }
    if (duty_cur > 0.70f) {
        float ov = (duty_cur - 0.70f) * (1.0f / 0.30f);
        return pulsar_clampf(duty_cur * (1.0f + 0.45f * ov), 0.06f, 1.45f);
    }
    return duty_cur;
}

static void pulsar_note_on(track_t *t, voice_t *v)
{
    uint32_t p = (uint32_t)(t - trk) % NPART;
    uint32_t vi = (uint32_t)(v - t->v);
    pulsar_mem_t *pm = (pulsar_mem_t *)ENG_MEM(p);
    pulsar_vst_t *vs;
    float duty_t, frm_t;
    uint32_t mode;

    if (vi >= PULSAR_POLY)
        return;
    vs = &pm->v[vi];
    memset(vs, 0, sizeof *vs);

    vs->rng = (v->age * 2654435761u) ^ ((p + 1u) * 0x9E3779B9u) ^ ((vi + 1u) * 0x85EBCA6Bu) ^ 0x50554C31u;
    vs->ph = 0.0f;
    vs->grain_idx = 0u;
    vs->grain_masked = 0u; /* Guarantee unmasked initial attack! */
    vs->grain_j_per = 1.0f;
    vs->grain_j_frm = 1.0f;
    vs->grain_shim = 1.0f;
    vs->sub_ph = 0.0f;

    mode = (uint32_t)clamp(t->p[P_E0], 0, PLS_MODE_N - 1);
    duty_t = 0.06f + 0.94f * ((float)clamp(t->p[P_E1], 0, 127) * (1.0f / 127.0f));
    frm_t  = 0.5f * fm_exp2f(((float)clamp(t->p[P_E2], 0, 127) * (1.0f / 127.0f)) * 5.0f);
    ul_tpt_smooth_snap(&vs->sm_duty, duty_t);
    ul_tpt_smooth_snap(&vs->sm_form, frm_t);

    /* Launch grain 0 immediately in slot[0] */
    vs->slot[0].active = 1u;
    vs->slot[0].u = 0.0f;
    vs->slot[0].span = pulsar_compute_span(mode, duty_t);
    vs->slot[0].fph_l = 0.0f;
    vs->slot[0].fph_r = 0.0f;
    vs->slot[0].fph2 = 0.0f;
    vs->slot[0].fph3 = 0.0f;
    vs->slot[0].j_frm = 1.0f;
    vs->slot[0].shim = 1.0f;
    vs->slot[1].active = 0u;
    vs->cur_slot = 0u;

#if !defined(__PI32V2__)
    dsp_hiir_2x_init(&vs->hiir_l_up);
    dsp_hiir_2x_init(&vs->hiir_l_dn);
    dsp_hiir_2x_init(&vs->hiir_r_up);
    dsp_hiir_2x_init(&vs->hiir_r_dn);
    fm_adaa2_init(&vs->adaa_drv_l);
    fm_adaa2_init(&vs->adaa_drv_r);
#endif
    vs->inited = 1u;

    if (vi == 0u) {
        ul_pulsar_vis[p].mask_hist = (ul_pulsar_vis[p].mask_hist << 1) | 1u;
        ul_pulsar_vis[p].active = 1u;
    }
}

static void pulsar_render_f32(track_t *t, voice_t *v, float *out_l, float *out_r, uint32_t n, const vmod_t *m)
{
    uint32_t ti = (uint32_t)(t - trk) % NPART;
    uint32_t vi = (uint32_t)(v - t->v);
    pulsar_mem_t *pm = (pulsar_mem_t *)ENG_MEM(ti);
    pulsar_vst_t *vs;
    const int16_t *p = t->p;

    if (!t || !v || !out_l || !out_r || vi >= PULSAR_POLY || n == 0u || n > CTL)
        return;
    vs = &pm->v[vi];
    if (!vs->inited)
        pulsar_note_on(t, v);

    uint32_t mode   = (uint32_t)clamp(p[P_E0], 0, PLS_MODE_N - 1);
    float duty_p    = pulsar_clampf(((float)p[P_E1] + (m ? (float)(m->shape - (64 << 8)) * (0.5f / 256.0f) : 0.0f)) * (1.0f / 127.0f), 0.0f, 1.0f);
    float form_p    = pulsar_clampf(((float)p[P_E2] + (m ? (float)(m->cutoff - (64 << 8)) * (0.4f / 256.0f) : 0.0f)) * (1.0f / 127.0f), 0.0f, 1.0f);
    float shape01   = (float)clamp(p[P_E3], 0, 127) * (1.0f / 127.0f);
    float mask01    = (float)clamp(p[P_E4], 0, 127) * (1.0f / 127.0f);
    float jitter01  = (float)clamp(p[P_E5], 0, 127) * (1.0f / 127.0f);
    float spread01  = (p[P_VOICE] == V_MONO) ? 0.0f : ((float)clamp(p[P_E6], 0, 127) * (1.0f / 127.0f));
    float drive01   = (float)clamp(p[P_E7], 0, 127) * (1.0f / 127.0f);

    uint32_t base_inc = (m && m->inc) ? m->inc : pitch_inc((uint32_t)clamp(v->pitch_cur, 0, 2047));
    if (base_inc == 0u) base_inc = 1u;
    float fine_mul = m ? (1.0f + (float)m->fine * (1.0f / 4096.0f)) : 1.0f;
    float dt_base = pulsar_clampf((float)base_inc * (1.0f / 4294967296.0f) * fine_mul, 1e-5f, 0.35f);

    float target_duty = 0.06f + 0.94f * duty_p;
    float target_form = 0.5f * fm_exp2f(form_p * 5.0f); /* 0.5x .. 16.0x */

    float fs = (float)FS;
    float inv_fs = 1.0f / fs;
    float g_duty = ul_tpt_smooth_G(48.0f, fs);
    float g_form = ul_tpt_smooth_G(64.0f, fs);
    float drv_gain = 1.0f + 1.35f * drive01;
    float drv_comp = 1.0f / (1.0f + 0.35f * drive01);
    int has_stereo = (spread01 > 0.01f);

    uint32_t burst_b = 1u, burst_s = 0u;
    float burst_mk = 1.0f;
    if (mode == PLS_BURST_SUB) {
        pulsar_burst_ratio(mask01, &burst_b, &burst_s);
        burst_mk = fm_sqrtf((float)(burst_b + burst_s) / (float)burst_b);
        if (burst_mk > 2.15f) burst_mk = 2.15f;
    }

    float f1_hz_base = 500.0f, f2_hz_base = 1500.0f, f3_hz_base = 2500.0f;
    if (mode == PLS_VOWEL_3F)
        pulsar_eval_vowel_hz(form_p, shape01, &f1_hz_base, &f2_hz_base, &f3_hz_base);

    float amp0 = m ? ((float)m->amp0 * (1.0f / 32768.0f)) : 1.0f;
    float amp1 = m ? ((float)m->amp1 * (1.0f / 32768.0f)) : 1.0f;
    float d_amp = (amp1 - amp0) / (float)n;
    float vfs_scale = (float)VOICE_FS * (1.0f / 32768.0f) * 1.46f;

    float ph = vs->ph;
    float dc_xl = vs->dc_xl, dc_yl = vs->dc_yl;
    float dc_xr = vs->dc_xr, dc_yr = vs->dc_yr;
    uint32_t i, si;

    for (i = 0u; i < n; i++) {
        float duty_cur = pulsar_clampf(ul_tpt_smooth_step(&vs->sm_duty, target_duty, g_duty), 0.05f, 1.0f);
        float form_cur = pulsar_clampf(ul_tpt_smooth_step(&vs->sm_form, target_form, g_form), 0.5f, 16.0f);
        float dt = pulsar_clampf(dt_base * vs->grain_j_per, 1e-5f, 0.42f);

        /* Enforce minimum 2.5 samples inside duty window to avoid Nyquist grain aliasing */
        float min_duty = 2.5f * dt;
        if (min_duty > 0.96f) min_duty = 0.96f;
        if (duty_cur < min_duty) duty_cur = min_duty;

        float span_cur = pulsar_compute_span(mode, duty_cur);

        if (mode == PLS_BURST_SUB) {
            float sub_dt = dt / (float)(burst_b + burst_s);
            vs->sub_ph = pulsar_wrap01(vs->sub_ph + sub_dt);
        }

        float ph_next = ph + dt;
        uint32_t spawned_slot = 2u;
        if (ph_next >= 1.0f) {
            ph_next -= fm_floorf(ph_next);
            vs->grain_idx++;
            if (mode == PLS_BURST_SUB) {
                uint32_t pos = vs->grain_idx % (burst_b + burst_s);
                vs->grain_masked = (pos >= burst_b) ? 1u : 0u;
            } else {
                vs->grain_masked = pulsar_eval_mask(vs->grain_idx, mask01, mode, &vs->rng);
            }
            vs->grain_j_per = 1.0f + 0.16f * jitter01 * pulsar_rand_bi(&vs->rng);
            vs->grain_j_frm = 1.0f + 0.22f * jitter01 * pulsar_rand_bi(&vs->rng);
            vs->grain_shim = (mode == PLS_STOCH_MASK || mode == PLS_BURST_SUB)
                           ? (0.74f + 0.26f * pulsar_rand01(&vs->rng)) : 1.0f;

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
                float f_dt_init = pulsar_clampf(dt_base * form_cur * vs->grain_j_frm, 1e-5f, 0.45f);
                float c_ph0 = pulsar_wrap01(frac_t * f_dt_init);
                vs->slot[s_idx].active = 1u;
                vs->slot[s_idx].u = pulsar_clampf(ph_next / span_cur, 0.0f, 0.99f);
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
            if (vi == 0u) {
                ul_pulsar_vis[ti].mask_hist = (ul_pulsar_vis[ti].mask_hist << 1) | (vs->grain_masked ? 0u : 1u);
            }
        }
        ph = ph_next;

        float sum_l = 0.0f, sum_r = 0.0f;
        for (si = 0u; si < 2u; si++) {
            pulsar_grain_slot_t *sl = &vs->slot[si];
            if (!sl->active)
                continue;

            if (si != spawned_slot)
                sl->u += dt / sl->span;

            if (sl->u >= 1.0f) {
                sl->active = 0u;
                continue;
            }

            float u = sl->u;
            float win = pulsar_window(u, shape01);
            float f_eff = form_cur * sl->j_frm;
            float f_dt_base = dt * f_eff * (1.0f + 0.45f * (1.0f - duty_cur));
            float f_dt_l = pulsar_clampf(f_dt_base * (1.0f - 0.16f * spread01), 1e-5f, 0.45f);
            float f_dt_r = pulsar_clampf(f_dt_base * (1.0f + 0.16f * spread01), 1e-5f, 0.45f);
            float aa_l = (f_dt_l > 0.34f) ? pulsar_clampf((0.45f - f_dt_l) / 0.11f, 0.0f, 1.0f) : 1.0f;
            float aa_r = (f_dt_r > 0.34f) ? pulsar_clampf((0.45f - f_dt_r) / 0.11f, 0.0f, 1.0f) : 1.0f;

            float g_l = 0.0f, g_r = 0.0f;
            switch (mode) {
            case PLS_FOF: {
                float skirt = (u < 0.10f) ? (0.5f - 0.5f * fm_sin_turns(0.25f + 5.0f * u)) : 1.0f;
                float tail = (u > 0.90f) ? (0.5f + 0.5f * fm_sin_turns(0.25f + 5.0f * (u - 0.90f))) : 1.0f;
                float env_fof = skirt * tail * fm_expf(-(1.6f + 3.2f * (1.0f - shape01)) * u);
                float fof_g = 2.05f + 0.70f * (1.0f - shape01);
                float c_l = pulsar_carrier(sl->fph_l, f_dt_l, shape01, drive01, u);
                float c_r = has_stereo ? pulsar_carrier(sl->fph_r, f_dt_r, shape01, drive01, u) : c_l;
                g_l = c_l * env_fof * fof_g;
                g_r = c_r * env_fof * fof_g;
                break;
            }
            case PLS_VOSIM: {
                float s_l = fm_sin_turns(sl->fph_l * 0.5f);
                float s_r = has_stereo ? fm_sin_turns(sl->fph_r * 0.5f) : s_l;
                float pulse_dec = fm_expf(-(1.0f + 1.8f * shape01) * u);
                float vos_l = (s_l * s_l * 2.0f - 1.0f) * pulse_dec;
                float vos_r = (s_r * s_r * 2.0f - 1.0f) * pulse_dec;
                g_l = vos_l * win * 1.12f;
                g_r = vos_r * win * 1.12f;
                break;
            }
            case PLS_GLISS: {
                float chirp = 1.0f + (shape01 - 0.35f) * 1.20f * (u - 0.5f);
                f_dt_l = pulsar_clampf(f_dt_l * chirp, 1e-5f, 0.45f);
                f_dt_r = pulsar_clampf(f_dt_r * chirp, 1e-5f, 0.45f);
                float c_l = pulsar_carrier(sl->fph_l, f_dt_l, shape01, drive01, u);
                float c_r = has_stereo ? pulsar_carrier(sl->fph_r, f_dt_r, shape01, drive01, u) : c_l;
                g_l = c_l * win * 1.40f;
                g_r = c_r * win * 1.40f;
                break;
            }
            case PLS_DUAL_FORM: {
                float f2_dt = pulsar_clampf(f_dt_base * (1.52f + 0.95f * shape01), 1e-5f, 0.45f);
                float aa2 = (f2_dt > 0.34f) ? pulsar_clampf((0.45f - f2_dt) / 0.11f, 0.0f, 1.0f) : 1.0f;
                float v2 = fm_sin_turns(sl->fph2) * aa2;
                float c_l = pulsar_carrier(sl->fph_l, f_dt_l, shape01, drive01, u);
                float c_r = has_stereo ? pulsar_carrier(sl->fph_r, f_dt_r, shape01, drive01, u) : c_l;
                sl->fph2 = pulsar_wrap01(sl->fph2 + f2_dt);
                g_l = (c_l * 0.84f + v2 * 0.48f) * win;
                g_r = (c_r * 0.84f + v2 * (0.48f * (1.0f - 0.65f * spread01))) * win;
                break;
            }
            case PLS_VOWEL_3F: {
                /* Absolute-frequency (Hz) triple formant decoupled from pitch dt */
                float f1_dt_l = pulsar_clampf(f1_hz_base * sl->j_frm * inv_fs * (1.0f - 0.03f * spread01), 1e-5f, 0.45f);
                float f1_dt_r = pulsar_clampf(f1_hz_base * sl->j_frm * inv_fs * (1.0f + 0.03f * spread01), 1e-5f, 0.45f);
                float f2_dt   = pulsar_clampf(f2_hz_base * sl->j_frm * inv_fs, 1e-5f, 0.45f);
                float f3_dt   = pulsar_clampf(f3_hz_base * sl->j_frm * inv_fs, 1e-5f, 0.45f);
                f_dt_l = f1_dt_l;
                f_dt_r = f1_dt_r;
                aa_l = (f1_dt_l > 0.34f) ? pulsar_clampf((0.45f - f1_dt_l) / 0.11f, 0.0f, 1.0f) : 1.0f;
                aa_r = (f1_dt_r > 0.34f) ? pulsar_clampf((0.45f - f1_dt_r) / 0.11f, 0.0f, 1.0f) : 1.0f;
                float aa2 = (f2_dt > 0.34f) ? pulsar_clampf((0.45f - f2_dt) / 0.11f, 0.0f, 1.0f) : 1.0f;
                float aa3 = (f3_dt > 0.34f) ? pulsar_clampf((0.45f - f3_dt) / 0.11f, 0.0f, 1.0f) : 1.0f;

                float skirt = (u < 0.09f) ? (0.5f - 0.5f * fm_sin_turns(0.25f + (0.5f / 0.09f) * u)) : 1.0f;
                float tail  = (u > 0.90f) ? (0.5f + 0.5f * fm_sin_turns(0.25f + 5.0f * (u - 0.90f))) : 1.0f;
                float dec_b = 1.6f + 1.8f * (1.0f - shape01);
                float env1 = skirt * tail * fm_expf(-dec_b * u);
                float env2 = skirt * tail * fm_expf(-(dec_b * 1.35f) * u);
                float env3 = skirt * tail * fm_expf(-(dec_b * 1.75f) * u);

                float c1_l = pulsar_carrier(sl->fph_l, f1_dt_l, shape01 * 0.45f, drive01 * 0.50f, u);
                float c1_r = has_stereo ? pulsar_carrier(sl->fph_r, f1_dt_r, shape01 * 0.45f, drive01 * 0.50f, u) : c1_l;
                float c2 = fm_sin_turns(sl->fph2) * aa2;
                float c3 = fm_sin_turns(sl->fph3) * aa3;
                sl->fph2 = pulsar_wrap01(sl->fph2 + f2_dt);
                sl->fph3 = pulsar_wrap01(sl->fph3 + f3_dt);

                float f2_l = c2 * (1.0f + 0.32f * spread01);
                float f2_r = c2 * (1.0f - 0.32f * spread01);
                float f3_l = c3 * (1.0f - 0.45f * spread01);
                float f3_r = c3 * (1.0f + 0.45f * spread01);
                g_l = (c1_l * env1 * 1.10f + f2_l * env2 * 0.64f + f3_l * env3 * 0.38f) * 1.35f;
                g_r = (c1_r * env1 * 1.10f + f2_r * env2 * 0.64f + f3_r * env3 * 0.38f) * 1.35f;
                break;
            }
            case PLS_BURST_SUB: {
                float fm_rat = 1.0f + 3.0f * shape01 + 0.37f * jitter01 * (sl->j_frm - 1.0f);
                if (fm_rat < 0.5f) fm_rat = 0.5f;
                float fm_nyq_l = (f_dt_l < 0.18f) ? 1.0f : pulsar_clampf((0.38f - f_dt_l) / 0.20f, 0.08f, 1.0f);
                float fm_nyq_r = (f_dt_r < 0.18f) ? 1.0f : pulsar_clampf((0.38f - f_dt_r) / 0.20f, 0.08f, 1.0f);
                float fm_idx = 0.18f + 0.34f * drive01 + 0.12f * shape01;
                float ph_m_l = pulsar_wrap01(sl->fph_l + fm_idx * fm_nyq_l * fm_sin_turns(sl->fph_l * fm_rat));
                float ph_m_r = has_stereo
                             ? pulsar_wrap01(sl->fph_r + fm_idx * fm_nyq_r * fm_sin_turns(sl->fph_r * fm_rat))
                             : ph_m_l;
                float car_l = pulsar_carrier(ph_m_l, f_dt_l, shape01, drive01, u);
                float car_r = has_stereo ? pulsar_carrier(ph_m_r, f_dt_r, shape01, drive01, u) : car_l;
                float sub_add = (burst_s > 0u) ? (0.24f * fm_sin_turns(vs->sub_ph)) : 0.0f;
                g_l = (car_l + sub_add) * win * sl->shim * burst_mk;
                g_r = (car_r + sub_add) * win * sl->shim * burst_mk;
                break;
            }
            case PLS_STOCH_MASK: {
                float c_l = pulsar_carrier(sl->fph_l, f_dt_l, shape01, drive01, u);
                float c_r = has_stereo ? pulsar_carrier(sl->fph_r, f_dt_r, shape01, drive01, u) : c_l;
                g_l = c_l * win * sl->shim * 1.20f;
                g_r = c_r * win * sl->shim * 1.20f;
                break;
            }
            case PLS_PULSAR:
            default: {
                float c_l = pulsar_carrier(sl->fph_l, f_dt_l, shape01, drive01, u);
                float c_r = has_stereo ? pulsar_carrier(sl->fph_r, f_dt_r, shape01, drive01, u) : c_l;
                g_l = c_l * win;
                g_r = c_r * win;
                break;
            }
            }

            sl->fph_l = pulsar_wrap01(sl->fph_l + f_dt_l);
            sl->fph_r = has_stereo ? pulsar_wrap01(sl->fph_r + f_dt_r) : sl->fph_l;

            float eff_span = pulsar_clampf(sl->span, 0.10f, 1.55f);
            float rms_mk = fm_rsqrtf(eff_span);
            if (rms_mk > 2.45f) rms_mk = 2.45f;
            float mask_mk = (mode == PLS_BURST_SUB) ? 1.0f : (1.0f + 0.30f * mask01);
            float mk_scale = 0.84f * rms_mk * mask_mk;
            sum_l += g_l * aa_l * mk_scale;
            sum_r += g_r * aa_r * mk_scale;
        }

        float in_l = pulsar_clampf(sum_l, -2.0f, 2.0f);
        float in_r = pulsar_clampf(has_stereo ? sum_r : in_l, -2.0f, 2.0f);

#if !defined(__PI32V2__)
        float u0, u1, d0, d1;
        dsp_hiir_2x_up(&vs->hiir_l_up, in_l, &u0, &u1);
        d0 = fm_tanh_adaa2(u0 * drv_gain, &vs->adaa_drv_l) * drv_comp;
        d1 = fm_tanh_adaa2(u1 * drv_gain, &vs->adaa_drv_l) * drv_comp;
        float drv_l = dsp_hiir_2x_down(&vs->hiir_l_dn, d0, d1);
        float dc_l = drv_l - dc_xl + 0.9965f * dc_yl;
        dc_xl = drv_l; dc_yl = dc_l;
        float y_l = pulsar_clampf(dc_l, -0.84f, 0.84f);

        float y_r;
        if (has_stereo) {
            float ru0, ru1, rd0, rd1;
            dsp_hiir_2x_up(&vs->hiir_r_up, in_r, &ru0, &ru1);
            rd0 = fm_tanh_adaa2(ru0 * drv_gain, &vs->adaa_drv_r) * drv_comp;
            rd1 = fm_tanh_adaa2(ru1 * drv_gain, &vs->adaa_drv_r) * drv_comp;
            float drv_r = dsp_hiir_2x_down(&vs->hiir_r_dn, rd0, rd1);
            float dc_r = drv_r - dc_xr + 0.9965f * dc_yr;
            dc_xr = drv_r; dc_yr = dc_r;
            y_r = pulsar_clampf(dc_r, -0.84f, 0.84f);
        } else {
            vs->hiir_r_up = vs->hiir_l_up;
            vs->hiir_r_dn = vs->hiir_l_dn;
            vs->adaa_drv_r = vs->adaa_drv_l;
            dc_xr = dc_xl; dc_yr = dc_yl;
            y_r = y_l;
        }
#else
        float drv_l = fm_tanh_adaa1(in_l * drv_gain, &vs->adaa_l_x1, &vs->adaa_l_F1) * drv_comp;
        float dc_l = drv_l - dc_xl + 0.9965f * dc_yl;
        dc_xl = drv_l; dc_yl = dc_l;
        float y_l = pulsar_clampf(dc_l, -0.84f, 0.84f);
        float y_r;
        if (has_stereo) {
            float drv_r = fm_tanh_adaa1(in_r * drv_gain, &vs->adaa_r_x1, &vs->adaa_r_F1) * drv_comp;
            float dc_r = drv_r - dc_xr + 0.9965f * dc_yr;
            dc_xr = drv_r; dc_yr = dc_r;
            y_r = pulsar_clampf(dc_r, -0.84f, 0.84f);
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
    vs->dc_xl = pulsar_flushf(dc_xl);
    vs->dc_yl = pulsar_flushf(dc_yl);
    vs->dc_xr = pulsar_flushf(dc_xr);
    vs->dc_yr = pulsar_flushf(dc_yr);

    /* Update live 240x241 visualizer telemetry on primary sounding voice */
    if (vi == 0u) {
        ul_pulsar_vis_t *pv = &ul_pulsar_vis[ti];
        float d_cur = pulsar_clampf(vs->sm_duty.y, 0.05f, 1.0f);
        float f_cur = pulsar_clampf(vs->sm_form.y, 0.5f, 16.0f);
        uint32_t k;
        pv->duty01 = d_cur;
        pv->formant_ratio = f_cur;
        pv->drive01 = drive01;
        pv->mode = (uint8_t)mode;
        pv->active = 1u;
        for (k = 0u; k < 64u; k++) {
            float pt = (float)k * (1.0f / 63.0f);
            if (pt < d_cur) {
                float u = pt / d_cur;
                float w = pulsar_window(u, shape01);
                if (mode == PLS_VOWEL_3F) {
                    float f1r = f1_hz_base * inv_fs / dt_base;
                    float f2r = f2_hz_base * inv_fs / dt_base;
                    float f3r = f3_hz_base * inv_fs / dt_base;
                    float v = 0.55f * fm_sin_turns(u * f1r * d_cur)
                            + 0.30f * fm_sin_turns(u * f2r * d_cur)
                            + 0.18f * fm_sin_turns(u * f3r * d_cur);
                    pv->wave[k] = pulsar_clampf(v * w, -1.0f, 1.0f);
                } else {
                    float ph_v = u * f_cur;
                    if (mode == PLS_BURST_SUB) {
                        float fm_r = 1.0f + 3.0f * shape01;
                        ph_v = pulsar_wrap01(ph_v + (0.18f + 0.30f * drive01) * fm_sin_turns(ph_v * fm_r));
                    } else {
                        ph_v = pulsar_wrap01(ph_v);
                    }
                    float c_v = pulsar_carrier(ph_v, 0.02f, shape01, drive01, u);
                    pv->wave[k] = pulsar_clampf(c_v * w, -1.0f, 1.0f);
                }
            } else {
                pv->wave[k] = 0.0f;
            }
        }
        if (mode == PLS_VOWEL_3F) {
            float b1 = fm_clampf(fm_log2f(f1_hz_base / 180.0f) * 1.507f, 0.2f, 7.2f);
            float b2 = fm_clampf(fm_log2f(f2_hz_base / 180.0f) * 1.507f, 0.2f, 7.2f);
            float b3 = fm_clampf(fm_log2f(f3_hz_base / 180.0f) * 1.507f, 0.2f, 7.2f);
            for (k = 0u; k < 8u; k++) {
                float d1 = (float)k - b1;
                float d2 = (float)k - b2;
                float d3 = (float)k - b3;
                float e = fm_expf(-1.25f * d1 * d1)
                        + 0.72f * fm_expf(-1.15f * d2 * d2)
                        + 0.46f * fm_expf(-1.05f * d3 * d3);
                pv->spec[k] = pulsar_clampf(0.06f + 0.90f * e, 0.04f, 1.0f);
            }
        } else {
            float center = fm_clampf(fm_log2f(f_cur * 2.0f) * 1.45f, 0.3f, 7.2f);
            float wm = pulsar_clampf(0.65f * shape01 + 0.55f * drive01, 0.0f, 1.0f);
            for (k = 0u; k < 8u; k++) {
                float df = (float)k - center;
                float bw = 0.45f + 0.90f * (1.0f - d_cur) + 0.28f * wm;
                float e = fm_expf(-(df * df) / (2.0f * bw * bw));
                if (mode == PLS_DUAL_FORM) {
                    float df2 = (float)k - fm_clampf(center + 1.8f + shape01, 0.5f, 7.6f);
                    e = pulsar_clampf(e + 0.65f * fm_expf(-(df2 * df2) / (2.0f * bw * bw)), 0.0f, 1.0f);
                } else if (mode == PLS_BURST_SUB) {
                    float df_sub = (float)k - fm_clampf(center - 2.0f, 0.1f, 6.5f);
                    e = pulsar_clampf(e + 0.48f * fm_expf(-(df_sub * df_sub) / 0.85f), 0.0f, 1.0f);
                }
                pv->spec[k] = 0.06f + 0.92f * e;
            }
        }
    }
}

static void pulsar_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    float fl[CTL], fr[CTL];
    int32_t *vside = ul_voice_side_ptr();
    int has_side = 0;
    uint32_t i;

    if (!out || n == 0u || n > CTL)
        return;
    for (i = 0u; i < n; i++)
        fl[i] = fr[i] = 0.0f;
    pulsar_render_f32(t, v, fl, fr, n, m);
    for (i = 0u; i < n; i++) {
        float mf = 0.5f * (fl[i] + fr[i]);
        float sf = 0.5f * (fr[i] - fl[i]);
        out[i] += (int32_t)(mf >= 0.0f ? (mf * 32768.0f + 0.5f) : (mf * 32768.0f - 0.5f));
        if (vside) {
            int32_t ss = (int32_t)(sf >= 0.0f ? (sf * 32768.0f + 0.5f) : (sf * 32768.0f - 0.5f));
            vside[i] = ss;
            if (ss != 0)
                has_side = 1;
        }
    }
    if (has_side)
        ul_voice_side_commit();
}

/* 40 Curated, Level-Matched Factory Presets (ZERO "INIT"):
 * {MODE, DUTY, FORMANT, SHAPE, MASK, JITTER, SPREAD, DRIVE}, {A,D,S,R}, fenv, mono, FX, PAT */
static const preset_t PULSAR_PRESETS[N_PULSAR_PRESETS] = {
    { "PULSAR CHOIR",    { PLS_DUAL_FORM,  78,  48,  34,   0,  22,  64,  18 }, { 26, 94, 118, 72 }, 14, 0, FX(0, 38, 28, 70), PAT(5)  },
    { "ACID FORMANTS",   { PLS_PULSAR,     34,  76,  62,   0,   8,  28,  72 }, {  0, 74,  92, 30 }, 34, 1, FX(8, 12, 22, 32), PAT(1)  },
    { "GLASS PULSAR",    { PLS_FOF,        38,  92,  24,   0,  14,  54,  18 }, {  2, 88,  82, 66 }, 18, 0, FX(0, 32, 38, 74), PAT(7)  },
    { "SUB RHYTHM",      { PLS_PULSAR,     52,  16,  84,  48,  10,  22,  58 }, {  0, 78, 112, 32 }, 26, 1, FX(6,  8, 18, 24), PAT(2)  },
    { "EUCLID BELL",     { PLS_FOF,        40,  86,  52,  56,  16,  62,  32 }, {  0, 92,  86, 76 }, 16, 0, FX(0, 26, 42, 72), PAT(7)  },
    { "CLOUD TRAIN",     { PLS_STOCH_MASK, 64,  62,  52,  68,  74,  88,  20 }, { 34, 96, 116, 84 }, 12, 0, FX(0, 44, 44, 82), PAT(5)  },
    { "VOSIM BRASS",     { PLS_VOSIM,      66,  54,  40,   0,  12,  36,  42 }, {  8, 86, 112, 46 }, 24, 0, FX(4, 22, 20, 48), PAT(4)  },
    { "FOF SOPRANO",     { PLS_FOF,        82,  64,  58,   0,  20,  48,  14 }, { 22, 92, 116, 68 }, 14, 0, FX(0, 30, 32, 68), PAT(5)  },

    { "GLISSANDO LIQUID",{ PLS_GLISS,      58,  72, 108,   0,  18,  72,  26 }, {  6, 86, 108, 54 }, 22, 0, FX(0, 36, 36, 64), PAT(3)  },
    { "STOCH SPARK",     { PLS_STOCH_MASK, 36, 104,  38,  68,  88,  94,  38 }, {  0, 84,  94, 56 }, 20, 0, FX(0, 28, 46, 76), PAT(7)  },
    { "TAPE GRANULE",    { PLS_PULSAR,     74,  38,  44,  24,  48,  58,  46 }, { 16, 90, 114, 62 }, 16, 0, FX(4, 26, 28, 60), PAT(5)  },
    { "WARM VOWEL",      { PLS_DUAL_FORM,  88,  42,  68,   0,  14,  44,  22 }, { 18, 90, 118, 64 }, 16, 0, FX(0, 34, 24, 62), PAT(5)  },
    { "CHIRP PLUCK",     { PLS_GLISS,      38,  96,  26,   0,  10,  40,  34 }, {  0, 86,  64, 48 }, 26, 0, FX(0, 20, 32, 52), PAT(3)  },
    { "CYBER REED",      { PLS_VOSIM,      44,  78,  82,  16,  12,  52,  64 }, {  2, 80, 102, 40 }, 28, 0, FX(6, 24, 26, 46), PAT(6)  },
    { "HOLLOW PIPE",     { PLS_FOF,        72,  34,  96,   0,  18,  32,  24 }, { 12, 90, 114, 58 }, 14, 0, FX(0, 22, 30, 64), PAT(4)  },
    { "CELLO GRAIN",     { PLS_PULSAR,     84,  28,  28,   0,  26,  42,  32 }, { 28, 94, 118, 68 }, 14, 0, FX(0, 28, 22, 60), PAT(5)  },

    { "DRONE SWARM",     { PLS_DUAL_FORM,  94,  58,  48,  34,  56,  96,  38 }, { 48, 98, 122, 92 }, 12, 0, FX(0, 48, 40, 84), PAT(5)  },
    { "STEP STUTTER",    { PLS_STOCH_MASK, 46,  66,  72,  76,  28,  68,  48 }, {  0, 76,  96, 36 }, 24, 0, FX(4, 18, 34, 48), PAT(13) },
    { "ROBOT TALK",      { PLS_VOSIM,      54,  44, 104,   0,   6,  24,  54 }, {  0, 74, 106, 34 }, 22, 1, FX(4, 14, 24, 38), PAT(6)  },
    { "CRYSTAL DROP",    { PLS_GLISS,      46, 108,  86,  18,  24,  76,  30 }, {  0, 92,  80, 68 }, 18, 0, FX(0, 30, 44, 78), PAT(7)  },
    { "DEEP PULSE",      { PLS_PULSAR,     38,  12, 112,   0,   8,  18,  68 }, {  0, 76, 114, 30 }, 28, 1, FX(8, 10, 12, 22), PAT(2)  },
    { "DUAL CHORD",      { PLS_DUAL_FORM,  72,  68,  22,   0,  18,  82,  20 }, { 14, 92, 114, 66 }, 16, 0, FX(0, 40, 34, 72), PAT(5)  },
    { "LASER FOF",       { PLS_FOF,        36, 114,  72,   0,  10,  46,  52 }, {  0, 84,  84, 42 }, 32, 1, FX(4, 16, 28, 42), PAT(1)  },
    { "MICRO RAIN",      { PLS_STOCH_MASK, 42,  88,  42,  74,  96, 104,  28 }, {  8, 90, 102, 78 }, 14, 0, FX(0, 36, 48, 86), PAT(7)  },

    /* VOWEL-3F: Absolute-Hz A-E-I-O-U Triple-Formant Vocal & Choir Presets */
    { "FOF BARITONE",    { PLS_VOWEL_3F,   76,  18,  22,   0,  14,  48,  16 }, { 22, 92, 118, 66 }, 14, 0, FX(0, 34, 24, 68), PAT(5)  },
    { "FOF ALTO CHOIR",  { PLS_VOWEL_3F,   84,  52,  96,   0,  20,  76,  14 }, { 28, 94, 120, 76 }, 12, 0, FX(0, 42, 32, 78), PAT(5)  },
    { "VOWEL MORPH 3F",  { PLS_VOWEL_3F,   68,  72,  64,   0,  16,  62,  26 }, { 12, 88, 112, 58 }, 22, 0, FX(0, 36, 34, 66), PAT(6)  },
    { "GREGORIAN FOF",   { PLS_VOWEL_3F,   92, 108,  36,   0,  18,  86,  18 }, { 38, 96, 120, 88 }, 10, 0, FX(0, 38, 38, 88), PAT(5)  },

    /* BURST-SUB: Curtis Roads Burst:Rest (b:s) Subharmonic & Syncopated FM Presets */
    { "BURST SUB 3:2",   { PLS_BURST_SUB,  54,  42,  58,  39,  10,  44,  52 }, {  0, 82, 112, 36 }, 24, 1, FX(4, 16, 26, 36), PAT(2)  },
    { "POLYRHYTHM 5:3",  { PLS_BURST_SUB,  48,  68,  74,  70,  18,  68,  44 }, {  0, 84, 108, 44 }, 20, 0, FX(0, 26, 36, 54), PAT(3)  },
    { "SUBHARM BASS",    { PLS_BURST_SUB,  66,  20,  34,  86,   6,  20,  68 }, {  0, 78, 116, 28 }, 30, 1, FX(8,  8, 12, 22), PAT(2)  },
    { "SYNCOPATED FOF",  { PLS_BURST_SUB,  44,  82,  92, 100,  14,  72,  46 }, {  0, 86, 102, 48 }, 22, 0, FX(2, 28, 38, 62), PAT(13) },

    /* Multi-Waveform Pulsaret Morph & Overlapping FOF Showcase Presets */
    { "FM PULSAR BELL",  { PLS_PULSAR,     42,  94, 116,   0,  12,  66,  86 }, {  0, 94,  76, 80 }, 18, 0, FX(0, 28, 40, 76), PAT(7)  },
    { "METALLIC FORMANT",{ PLS_BURST_SUB,  38,  86, 112,  24,  62,  78,  92 }, {  0, 88,  96, 56 }, 26, 0, FX(4, 24, 34, 64), PAT(1)  },
    { "CRYSTAL SWARM",   { PLS_STOCH_MASK, 60, 106,  98,  48,  76,  98,  74 }, { 24, 94, 114, 82 }, 14, 0, FX(0, 44, 44, 84), PAT(7)  },
    { "DIDG PULSAR",     { PLS_FOF,        74,  24,  88,  18,  28,  34,  78 }, {  6, 86, 116, 46 }, 24, 1, FX(6, 16, 22, 44), PAT(2)  },
    { "ANALOG TALK",     { PLS_DUAL_FORM,  64,  56,  82,   0,   8,  42,  64 }, {  2, 84, 110, 42 }, 28, 0, FX(4, 24, 26, 50), PAT(6)  },
    { "GLITCH CLOUD",    { PLS_STOCH_MASK, 32,  92, 120,  78, 104, 108,  88 }, {  0, 82,  92, 52 }, 22, 0, FX(6, 30, 46, 70), PAT(13) },
    { "ALIEN INSECT",    { PLS_GLISS,      40, 112, 114,  32,  68,  86,  82 }, {  0, 84,  98, 48 }, 24, 0, FX(4, 26, 38, 62), PAT(3)  },
    { "GLASS HARMONICA", { PLS_FOF,        86,  78,  16,   0,  10,  64,  12 }, { 18, 92, 118, 78 }, 12, 0, FX(0, 38, 36, 82), PAT(5)  },
};

static const engine_t ENG_PULSAR = {
    .name       = "PULSAR",
    .page_title = { "PULSAR", "MICRO" },
    .edit = {
        { "MODE",    F_ENUM, 0, PLS_MODE_N - 1,  0, N_PULSAR_MODE, 0 },
        { "DUTY",    F_PCT,  0, 127,            64, 0,             0 },
        { "FORMANT", F_PCT,  0, 127,            52, 0,             0 },
        { "SHAPE",   F_PCT,  0, 127,            44, 0,             0 },
        { "MASK",    F_PCT,  0, 127,             0, 0,             0 },
        { "JITTER",  F_PCT,  0, 127,            18, 0,             0 },
        { "SPREAD",  F_PCT,  0, 127,            36, 0,             0 },
        { "DRIVE",   F_PCT,  0, 127,            24, 0,             0 },
    },
    .presets  = PULSAR_PRESETS,
    .npresets = NELEM(PULSAR_PRESETS),
    .knob     = { P_E1, P_E2, P_E3, P_E4 },
    .poly     = PULSAR_POLY,
    .mem      = (uint16_t)sizeof(pulsar_mem_t),
    .keep     = 0u,
    .note_on  = pulsar_note_on,
    .render   = pulsar_render,
};

#endif /* UNLEASHED_ENG_PULSAR_C */
