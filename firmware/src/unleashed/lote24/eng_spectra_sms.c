/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * #70 SPECTRA (ENG_SPECTRA, ENGI_SPECTRA = 70u) — Sinusoidal + Noise + Transient Spectral Resynthesis (SMS):
 *   - 6 Calibrated Spectral Source Models:
 *       CELLO-SMS, FLUTE-AIR, BRASS-FLR, CHOIR-FRM, BELL-INH, GLASS-RES
 *   - 24-Partial anti-aliased complex-phasor harmonic bank (f_k = f0 * k^(1 + stretch))
 *     with independent Formant Center/Width (FORMANT), Odd/Even Balance (ODD/EVN),
 *     and continuous Phase-Dispersion Smear (SMEAR)
 *   - 4-Band ZDF SVF shaped stochastic residual (NOISE) with decorrelated stereo field
 *   - Sharp physical onset transient generator (TRANSNT) per model (bow bite, breath chiff,
 *     brass lip blip, glottal onset, mallet strike, glass ping)
 *   - Stereo partial odd/even spread (SPREAD) via ul_voice_side_ptr() / ul_voice_side_commit()
 *   - 2x-oversampled HIIR + ADAA2 soft-saturation stage (ADAA1 on __PI32V2__)
 *
 * Zero heap allocations, zero libm calls (uses dsp_float.h), NaN/denormal guarded,
 * ENG_MEM <= 34816 B.
 */
#ifndef UNLEASHED_ENG_SPECTRA_SMS_C
#define UNLEASHED_ENG_SPECTRA_SMS_C

#include "../dsp_float.h"
#include "../ul_vapro_wdf.h"
#include "../../fl_simd.h"
#include "../ul_dsp_compat.h"
#include "ul_spectra_vis.h"

#define SPECTRA_POLY 16u

typedef struct {
    float           re[UL_SPECTRA_HARM_N];      /* Complex phasor real parts */
    float           im[UL_SPECTRA_HARM_N];      /* Complex phasor imag parts */
    float           amp_cur[UL_SPECTRA_HARM_N]; /* Smoothed per-partial amplitudes */
    float           nz_s1[4];                   /* 4-band ZDF SVF mid residual state 1 */
    float           nz_s2[4];                   /* 4-band ZDF SVF mid residual state 2 */
    float           nz_rs1[2];                  /* 2-band stereo residual decorrelation state 1 */
    float           nz_rs2[2];                  /* 2-band stereo residual decorrelation state 2 */
    float           nz_band_cur[4];             /* Smoothed 4-band residual gains */
    float           nz_gain_cur;                /* Smoothed overall residual gain */
    float           tr_env;                     /* Onset transient envelope */
    float           tr_ph;                      /* Onset transient oscillator phase [0, 1) */
    float           tr_nz_s1;                   /* Transient bandpass SVF state 1 */
    float           tr_nz_s2;                   /* Transient bandpass SVF state 2 */
    ul_tpt_smooth_t sm_form;
    ul_tpt_smooth_t sm_stretch;
    ul_tpt_smooth_t sm_oddevn;
    ul_tpt_smooth_t sm_smear;
    ul_tpt_smooth_t sm_noise;
    float           dc_x, dc_y;
    float           dc_xs, dc_ys;
#if !defined(__PI32V2__)
    dsp_hiir_2x_t   hiir_l_up;
    dsp_hiir_2x_t   hiir_l_dn;
    dsp_hiir_2x_t   hiir_s_up;
    dsp_hiir_2x_t   hiir_s_dn;
    fm_adaa2_t      adaa_out_l;
    fm_adaa2_t      adaa_out_s;
#else
    float           adaa_l_x1, adaa_l_F1;
    float           adaa_s_x1, adaa_s_F1;
#endif
    uint32_t        rng;
    uint8_t         model;
    uint8_t         inited;
} spectra_vst_t;

typedef struct {
    spectra_vst_t v[SPECTRA_POLY];
} spectra_mem_t;

#ifdef ENG_MEM_FITS
ENG_MEM_FITS("SPECTRA", sizeof(spectra_mem_t));
#else
_Static_assert(sizeof(spectra_mem_t) <= 34816u, "SPECTRA state over ENG_MEM_PART");
#endif

static inline float spectra_clampf(float x, float lo, float hi)
{
    return x < lo ? lo : (x > hi ? hi : x);
}

static inline float spectra_flushf(float x)
{
    if (!(x >= -16.0f && x <= 16.0f))
        return 0.0f;
    return fm_flush(x);
}

static inline uint32_t spectra_rng(uint32_t *s)
{
    uint32_t x = *s ? *s : 0x53504354u;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *s = x;
    return x;
}

static inline float spectra_rand_bi(uint32_t *s)
{
    return ((int32_t)(spectra_rng(s) >> 16) - 32768) * (1.0f / 32768.0f);
}

/* Calibrated 32-partial spectral magnitude profiles for the 6 SMS source models */
static float spectra_model_partial(uint32_t model, uint32_t k)
{
    static const float BASE_HARM[SPC_MODEL_N][24] = {
        /* 0: CELLO-SMS — warm bowed string with rich mid harmonics */
        { 1.00f, 0.84f, 0.68f, 0.46f, 0.44f, 0.36f, 0.28f, 0.23f,
          0.19f, 0.16f, 0.13f, 0.11f, 0.09f, 0.075f, 0.064f, 0.055f,
          0.047f, 0.040f, 0.035f, 0.030f, 0.026f, 0.022f, 0.019f, 0.016f },
        /* 1: FLUTE-AIR — fundamental-heavy + odd woodwind hollowness */
        { 1.00f, 0.46f, 0.38f, 0.14f, 0.16f, 0.07f, 0.08f, 0.045f,
          0.052f, 0.030f, 0.034f, 0.020f, 0.022f, 0.014f, 0.015f, 0.010f,
          0.010f, 0.007f, 0.007f, 0.005f, 0.005f, 0.004f, 0.004f, 0.003f },
        /* 2: BRASS-FLR — strong 2nd..7th brass flare partials */
        { 0.78f, 0.96f, 0.92f, 0.84f, 0.72f, 0.58f, 0.46f, 0.36f,
          0.28f, 0.22f, 0.17f, 0.14f, 0.11f, 0.088f, 0.070f, 0.056f,
          0.045f, 0.036f, 0.029f, 0.023f, 0.018f, 0.014f, 0.011f, 0.009f },
        /* 3: CHOIR-FRM — smooth 1/k^0.65 glottal source shaped by vowel formants */
        { 0.96f, 0.74f, 0.62f, 0.52f, 0.44f, 0.38f, 0.32f, 0.27f,
          0.23f, 0.19f, 0.16f, 0.135f, 0.115f, 0.098f, 0.084f, 0.072f,
          0.062f, 0.054f, 0.046f, 0.040f, 0.034f, 0.029f, 0.025f, 0.021f },
        /* 4: BELL-INH — modal metallic partial weights */
        { 0.94f, 0.58f, 0.34f, 0.76f, 0.22f, 0.48f, 0.18f, 0.56f,
          0.14f, 0.36f, 0.12f, 0.28f, 0.10f, 0.22f, 0.08f, 0.18f,
          0.07f, 0.14f, 0.06f, 0.11f, 0.05f, 0.08f, 0.04f, 0.06f },
        /* 5: GLASS-RES — sparse crystalline upper partials */
        { 0.92f, 0.18f, 0.64f, 0.12f, 0.48f, 0.10f, 0.38f, 0.30f,
          0.09f, 0.26f, 0.22f, 0.08f, 0.18f, 0.07f, 0.15f, 0.06f,
          0.12f, 0.05f, 0.10f, 0.04f, 0.08f, 0.03f, 0.06f, 0.025f }
    };
    uint32_t m = model % SPC_MODEL_N;
    if (k < 24u)
        return BASE_HARM[m][k];
    /* Smooth tail extrapolation for 32-partial visualizer bins 25..32 */
    return BASE_HARM[m][23] * (24.0f / (float)(k + 1u));
}

static void spectra_eval_envelope(uint32_t model, float f0_hz, float form01,
                                  float stretch, float odd_evn01,
                                  float *out_part32, float *out_band4)
{
    /* Dual formant center frequencies (Hz) and octave bandwidths per model */
    static const float F1_NOM[SPC_MODEL_N]  = { 260.0f, 420.0f, 520.0f, 420.0f, 640.0f, 880.0f };
    static const float F2_NOM[SPC_MODEL_N]  = { 960.0f, 1550.0f, 1480.0f, 1280.0f, 2350.0f, 3100.0f };
    static const float FW_OCT[SPC_MODEL_N]  = { 1.15f, 1.05f, 1.22f, 0.74f, 1.28f, 1.12f };
    /* 4-band residual weighting: [240 Hz, 820 Hz, 2350 Hz, 5800 Hz] */
    static const float NZ_PROF[SPC_MODEL_N][4] = {
        { 0.55f, 0.92f, 0.72f, 0.38f }, /* CELLO-SMS: rosin body + bow air */
        { 0.28f, 0.62f, 0.96f, 0.78f }, /* FLUTE-AIR: upper-mid breath chiff */
        { 0.42f, 0.85f, 0.78f, 0.44f }, /* BRASS-FLR: reed/lip buzz air */
        { 0.34f, 0.76f, 0.88f, 0.66f }, /* CHOIR-FRM: vocal aspiration */
        { 0.22f, 0.46f, 0.82f, 0.94f }, /* BELL-INH: metallic shimmer */
        { 0.16f, 0.32f, 0.76f, 1.00f }  /* GLASS-RES: crystalline air */
    };

    uint32_t m = model % SPC_MODEL_N;
    float f_shift = fm_exp2f((form01 - 0.5f) * 3.2f);
    float f1_hz = spectra_clampf(F1_NOM[m] * f_shift, 120.0f, 6500.0f);
    float f2_hz = spectra_clampf(F2_NOM[m] * fm_exp2f((form01 - 0.5f) * 2.6f), 260.0f, 11000.0f);
    /* Vowel trajectory enhancement for CHOIR-FRM */
    if (m == SPC_CHOIR) {
        f1_hz = 320.0f + 460.0f * (1.0f - fm_fabsf(form01 * 2.0f - 1.0f));
        f2_hz = 820.0f + 1650.0f * form01;
    }
    float width_oct = FW_OCT[m] * (0.72f + 0.62f * form01);
    float inv_w1 = 1.0f / width_oct;
    float inv_w2 = 1.0f / (width_oct * 1.15f);
    float bal = (odd_evn01 - 0.5f) * 2.0f;
    float e_sum = 0.0f;
    uint32_t k;

    for (k = 0u; k < UL_SPECTRA_VIS_N; k++) {
        float kf = (float)(k + 1u);
        float ratio = (stretch < 1e-4f) ? kf : fm_powf(kf, 1.0f + stretch);
        float fk_hz = f0_hz * ratio;
        if (fk_hz < 20.0f) fk_hz = 20.0f;

        float d1 = fm_log2f(fk_hz / f1_hz) * inv_w1;
        float d2 = fm_log2f(fk_hz / f2_hz) * inv_w2;
        float f_env = 0.24f + 0.72f * fm_expf(-0.92f * d1 * d1) + 0.50f * fm_expf(-1.08f * d2 * d2);
        if (k == 0u)
            f_env += 0.44f; /* Anchor fundamental so extreme formant sweeps stay grounded */

        float oe_w;
        if (k == 0u) {
            oe_w = (bal < 0.0f) ? (1.0f + 0.52f * bal) : (1.0f + 0.16f * bal);
        } else if ((k & 1u) == 0u) {
            oe_w = (bal >= 0.0f) ? (1.0f + 0.62f * bal) : (1.0f + 0.86f * bal);
        } else {
            oe_w = (bal <= 0.0f) ? (1.0f - 0.62f * bal) : (1.0f - 0.88f * bal);
        }

        float dt_k = fk_hz / (float)FS;
        float aa = (dt_k >= 0.45f) ? 0.0f : ((dt_k > 0.32f) ? ((0.45f - dt_k) / 0.13f) : 1.0f);
        float raw = spectra_model_partial(m, k) * f_env * oe_w * aa;
        out_part32[k] = raw;
        if (k < UL_SPECTRA_HARM_N)
            e_sum += raw * raw;
    }

    /* Smooth energy normalization keeps all models & formant positions in balanced RMS pocket */
    float norm = 0.72f / fm_sqrtf(0.16f + e_sum);
    if (norm > 1.45f) norm = 1.45f;
    for (k = 0u; k < UL_SPECTRA_VIS_N; k++)
        out_part32[k] = spectra_clampf(out_part32[k] * norm, 0.0f, 1.0f);

    /* Shape the 4 stochastic residual bands alongside FORMANT */
    static const float BAND_HZ[4] = { 240.0f, 820.0f, 2350.0f, 5800.0f };
    for (k = 0u; k < 4u; k++) {
        float db1 = fm_log2f(BAND_HZ[k] / f1_hz) * inv_w1;
        float db2 = fm_log2f(BAND_HZ[k] / f2_hz) * inv_w2;
        float bf = 0.32f + 0.68f * fm_expf(-0.75f * db1 * db1) + 0.48f * fm_expf(-0.85f * db2 * db2);
        out_band4[k] = spectra_clampf(NZ_PROF[m][k] * bf, 0.05f, 1.25f);
    }
}

static void spectra_note_on(track_t *t, voice_t *v)
{
    uint32_t p = (uint32_t)(t - trk) % NPART;
    uint32_t vi = (uint32_t)(v - t->v);
    spectra_mem_t *sm = (spectra_mem_t *)ENG_MEM(p);
    spectra_vst_t *vs;
    float form01, str_p, oddevn01, smear01, noise01, trans01;
    uint32_t k;

    if (vi >= SPECTRA_POLY)
        return;
    vs = &sm->v[vi];
    memset(vs, 0, sizeof *vs);

    vs->rng = (v->age * 2654435761u) ^ ((p + 1u) * 0x9E3779B9u) ^ ((vi + 1u) * 0x85EBCA6Bu) ^ 0x53504331u;
    vs->model = (uint8_t)clamp(t->p[P_E0], 0, SPC_MODEL_N - 1);

    /* Schroeder phase initialization lowers crest factor (~4.5 dB) while amp_cur=0 prevents onset step */
    for (k = 0u; k < UL_SPECTRA_HARM_N; k++) {
        float phi = (float)(k * (k + 1u)) * (0.5f / (float)UL_SPECTRA_HARM_N);
        vs->re[k] = fm_cosf(FM_TWO_PI * phi);
        vs->im[k] = fm_sin_turns(phi);
        vs->amp_cur[k] = 0.0f;
    }

    form01   = (float)clamp(t->p[P_E1], 0, 127) * (1.0f / 127.0f);
    str_p    = (float)clamp(t->p[P_E2], 0, 127) * (1.0f / 127.0f);
    oddevn01 = (float)clamp(t->p[P_E3], 0, 127) * (1.0f / 127.0f);
    smear01  = (float)clamp(t->p[P_E4], 0, 127) * (1.0f / 127.0f);
    noise01  = (float)clamp(t->p[P_E5], 0, 127) * (1.0f / 127.0f);
    trans01  = (float)clamp(t->p[P_E6], 0, 127) * (1.0f / 127.0f);

    ul_tpt_smooth_snap(&vs->sm_form, form01);
    ul_tpt_smooth_snap(&vs->sm_stretch, str_p);
    ul_tpt_smooth_snap(&vs->sm_oddevn, oddevn01);
    ul_tpt_smooth_snap(&vs->sm_smear, smear01);
    ul_tpt_smooth_snap(&vs->sm_noise, noise01);

    /* Seed initial spectral gains cleanly */
    {
        float part32[UL_SPECTRA_VIS_N], band4[4];
        float f0_hz = 440.0f * fm_exp2f(((float)v->note - 69.0f) * (1.0f / 12.0f));
        float stretch = 0.35f * (str_p * str_p * 0.72f + str_p * 0.28f);
        spectra_eval_envelope(vs->model, f0_hz, form01, stretch, oddevn01, part32, band4);
        /* Keep amp_cur[0..23] at 0.0f so first block ramps in smoothly over Schroeder phases */
        for (k = 0u; k < 4u; k++)
            vs->nz_band_cur[k] = band4[k];
        vs->nz_gain_cur = 0.45f * noise01 * noise01;

        /* Trigger sharp physical onset transient */
        float vel01 = spectra_clampf((float)v->vel * (1.0f / 127.0f), 0.25f, 1.0f);
        vs->tr_env = trans01 * vel01;
        vs->tr_ph = 0.0f;

        if (vi == 0u) {
            ul_spectra_vis_t *sv = &ul_spectra_vis[p];
            for (k = 0u; k < UL_SPECTRA_VIS_N; k++)
                sv->part32[k] = part32[k];
            for (k = 0u; k < 4u; k++)
                sv->band4[k] = spectra_clampf(band4[k] * (0.15f + 0.85f * noise01), 0.0f, 1.0f);
            sv->residual_lvl = noise01;
            sv->transient_spike = vs->tr_env;
            sv->stretch_ratio = stretch;
            sv->formant01 = form01;
            sv->odd_even01 = oddevn01;
            sv->smear01 = smear01;
            sv->model = vs->model;
            sv->active = 1u;
        }
    }

#if !defined(__PI32V2__)
    dsp_hiir_2x_init(&vs->hiir_l_up);
    dsp_hiir_2x_init(&vs->hiir_l_dn);
    dsp_hiir_2x_init(&vs->hiir_s_up);
    dsp_hiir_2x_init(&vs->hiir_s_dn);
    fm_adaa2_init(&vs->adaa_out_l);
    fm_adaa2_init(&vs->adaa_out_s);
#endif
    vs->inited = 1u;
}

static void spectra_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    /* Prime-inspired partial phase-dispersion detune pattern (k=0 fixed at 0 for pitch lock) */
    static const float SMEAR_DET[UL_SPECTRA_HARM_N] = {
         0.0000f,  0.0014f, -0.0021f,  0.0029f, -0.0036f,  0.0043f, -0.0051f,  0.0058f,
        -0.0064f,  0.0070f, -0.0075f,  0.0080f, -0.0084f,  0.0088f, -0.0091f,  0.0094f,
        -0.0097f,  0.0099f, -0.0102f,  0.0104f, -0.0106f,  0.0108f, -0.0110f,  0.0112f
    };
    /* 4-band ZDF SVF center frequencies (Hz) & damping */
    static const float BAND_FC[4]   = { 240.0f, 820.0f, 2350.0f, 5800.0f };
    static const float BAND_K[4]    = { 1.15f,  1.05f,  0.95f,   1.05f };
    static const float BAND_NORM[4] = { 2.40f,  1.55f,  1.08f,   0.82f };

    uint32_t ti = (uint32_t)(t - trk) % NPART;
    uint32_t vi = (uint32_t)(v - t->v);
    spectra_mem_t *sm = (spectra_mem_t *)ENG_MEM(ti);
    spectra_vst_t *vs;
    const int16_t *p = t->p;
    int32_t *vside = ul_voice_side_ptr();

    if (vi >= SPECTRA_POLY || n == 0u || n > CTL)
        return;
    vs = &sm->v[vi];
    if (!vs->inited)
        spectra_note_on(t, v);

    uint32_t model  = (uint32_t)clamp(p[P_E0], 0, SPC_MODEL_N - 1);
    float form_tgt  = spectra_clampf(((float)p[P_E1] + (m ? (float)m->cutoff * (0.45f / 256.0f) : 0.0f)) * (1.0f / 127.0f), 0.0f, 1.0f);
    float str_tgt   = (float)clamp(p[P_E2], 0, 127) * (1.0f / 127.0f);
    float oe_tgt    = spectra_clampf(((float)p[P_E3] + (m ? (float)(m->shape  - (64 << 8)) * (0.45f / 256.0f) : 0.0f)) * (1.0f / 127.0f), 0.0f, 1.0f);
    float smear_tgt = (float)clamp(p[P_E4], 0, 127) * (1.0f / 127.0f);
    float noise_tgt = (float)clamp(p[P_E5], 0, 127) * (1.0f / 127.0f);
    float spread01  = (float)clamp(p[P_E7], 0, 127) * (1.0f / 127.0f);

    float fs = (float)FS;
    float fs_blk = fs / (float)n;
    float g_blk = ul_tpt_smooth_G(32.0f, fs_blk);

    float form01   = spectra_clampf(ul_tpt_smooth_step(&vs->sm_form, form_tgt, g_blk), 0.0f, 1.0f);
    float str_p    = spectra_clampf(ul_tpt_smooth_step(&vs->sm_stretch, str_tgt, g_blk), 0.0f, 1.0f);
    float oddevn01 = spectra_clampf(ul_tpt_smooth_step(&vs->sm_oddevn, oe_tgt, g_blk), 0.0f, 1.0f);
    float smear01  = spectra_clampf(ul_tpt_smooth_step(&vs->sm_smear, smear_tgt, g_blk), 0.0f, 1.0f);
    float noise01  = spectra_clampf(ul_tpt_smooth_step(&vs->sm_noise, noise_tgt, g_blk), 0.0f, 1.0f);

    float stretch = 0.35f * (str_p * str_p * 0.72f + str_p * 0.28f);

    uint32_t base_inc = (m && m->inc) ? m->inc : 1u;
    float fine_mul = m ? (1.0f + (float)m->fine * (1.0f / 4096.0f)) : 1.0f;
    float dt_base = spectra_clampf((float)base_inc * (1.0f / 4294967296.0f) * fine_mul, 1e-5f, 0.35f);
    float f0_hz = dt_base * fs;

    float part32[UL_SPECTRA_VIS_N], band4_tgt[4];
    spectra_eval_envelope(model, f0_hz, form01, stretch, oddevn01, part32, band4_tgt);

    float inv_n = 1.0f / (float)n;
    float cr[UL_SPECTRA_HARM_N], ci[UL_SPECTRA_HARM_N];
    float amp_cur[UL_SPECTRA_HARM_N], amp_step[UL_SPECTRA_HARM_N];
    uint32_t k, i;

    for (k = 0u; k < UL_SPECTRA_HARM_N; k++) {
        float kf = (float)(k + 1u);
        float ratio = (stretch < 1e-4f) ? kf : fm_powf(kf, 1.0f + stretch);
        float dt_k = dt_base * ratio * (1.0f + smear01 * SMEAR_DET[k]);

        if (dt_k >= 0.46f)
            dt_k = 0.46f;

        cr[k] = fm_cosf(FM_TWO_PI * dt_k);
        ci[k] = fm_sin_turns(dt_k);

        /* Unit-circle drift stabilization once per block */
        float r2 = vs->re[k] * vs->re[k] + vs->im[k] * vs->im[k];
        if (r2 > 0.25f && r2 < 4.0f) {
            float g_renorm = 1.5f - 0.5f * r2;
            vs->re[k] *= g_renorm;
            vs->im[k] *= g_renorm;
        } else {
            vs->re[k] = 1.0f;
            vs->im[k] = 0.0f;
        }

        amp_cur[k] = vs->amp_cur[k];
        amp_step[k] = (part32[k] - amp_cur[k]) * inv_n;
    }

    /* 4-band ZDF SVF coefficients + linear per-sample band gain ramps */
    float a1_b[4], a2_b[4], a3_b[4];
    float b_cur[4], b_step[4];
    for (k = 0u; k < 4u; k++) {
        float fc = spectra_clampf(BAND_FC[k], 40.0f, fs * 0.42f);
        float g_svf = fm_tanf(FM_PI * fc / fs);
        a1_b[k] = 1.0f / (1.0f + g_svf * (g_svf + BAND_K[k]));
        a2_b[k] = g_svf * a1_b[k];
        a3_b[k] = g_svf * a2_b[k];
        b_cur[k] = vs->nz_band_cur[k];
        b_step[k] = (band4_tgt[k] - b_cur[k]) * inv_n;
    }

    float nz_gain_tgt = 0.45f * noise01 * noise01;
    float nz_g_cur = vs->nz_gain_cur;
    float nz_g_step = (nz_gain_tgt - nz_g_cur) * inv_n;

    /* Onset transient model parameters */
    static const float TR_DECAY_MS[SPC_MODEL_N] = { 26.0f, 34.0f, 18.0f, 24.0f, 14.0f, 11.0f };
    static const float TR_FREQ_MUL[SPC_MODEL_N] = { 1.45f, 3.20f, 2.10f, 1.85f, 4.10f, 5.40f };
    static const float TR_NZ_MIX[SPC_MODEL_N]   = { 0.68f, 0.88f, 0.42f, 0.82f, 0.35f, 0.25f };
    float tr_decay = fm_expf(-1000.0f / (TR_DECAY_MS[model] * fs));
    float tr_dt = spectra_clampf(dt_base * TR_FREQ_MUL[model] * (1.0f + 0.5f * vs->tr_env), 1e-4f, 0.42f);
    float tr_fc = spectra_clampf(900.0f + 3600.0f * form01, 200.0f, fs * 0.40f);
    float tr_g = fm_tanf(FM_PI * tr_fc / fs);
    float tr_a1 = 1.0f / (1.0f + tr_g * (tr_g + 0.90f));
    float tr_a2 = tr_g * tr_a1;
    float tr_a3 = tr_g * tr_a2;

    int has_stereo = (spread01 > 0.01f);
    float tr_env = vs->tr_env;
    float tr_ph = vs->tr_ph;
    float tr_nz1 = vs->tr_nz_s1, tr_nz2 = vs->tr_nz_s2;
    float dc_x = vs->dc_x, dc_y = vs->dc_y;
    float dc_xs = vs->dc_xs, dc_ys = vs->dc_ys;

    for (i = 0u; i < n; i++) {
        float h_sum = 0.0f;
        float h_side = 0.0f;

        /* v5.28: 4-lane SIMD 24-partial complex phasor bank */
        fl_f32x4_t v_sum = fl_vsplat4(0.0f);
        fl_f32x4_t v_side = fl_vsplat4(0.0f);
        FL_ALIGN16 static const float PW_EVEN_ODD[4] = { -0.72f, 0.72f, -0.72f, 0.72f };
        FL_ALIGN16 static const float PW_FIRST4[4]   = { -0.22f, 0.72f, -0.72f, 0.72f };
        fl_f32x4_t v_pw0 = fl_vload4(PW_FIRST4);
        fl_f32x4_t v_pwN = fl_vload4(PW_EVEN_ODD);
        for (k = 0u; k + 4u <= UL_SPECTRA_HARM_N; k += 4u) {
            fl_f32x4_t v_re = fl_vloadu4(&vs->re[k]);
            fl_f32x4_t v_im = fl_vloadu4(&vs->im[k]);
            fl_f32x4_t v_cr = fl_vloadu4(&cr[k]);
            fl_f32x4_t v_ci = fl_vloadu4(&ci[k]);
            fl_f32x4_t v_nr = fl_vsub4(fl_vmul4(v_re, v_cr), fl_vmul4(v_im, v_ci));
            fl_f32x4_t v_ni = fl_vfma4(v_im, v_cr, fl_vmul4(v_re, v_ci));
            fl_vstoreu4(&vs->re[k], v_nr);
            fl_vstoreu4(&vs->im[k], v_ni);
            fl_f32x4_t v_a  = fl_vloadu4(&amp_cur[k]);
            fl_f32x4_t v_as = fl_vloadu4(&amp_step[k]);
            fl_vstoreu4(&amp_cur[k], fl_vadd4(v_a, v_as));
            fl_f32x4_t v_term = fl_vmul4(v_ni, v_a);
            v_sum = fl_vadd4(v_sum, v_term);
            if (has_stereo) {
                v_side = fl_vfma4(v_term, k == 0u ? v_pw0 : v_pwN, v_side);
            }
        }
        h_sum = fl_vhsum4(v_sum);
        if (has_stereo) h_side = fl_vhsum4(v_side);

        /* 4-band shaped stochastic residual */
        float wn = spectra_rand_bi(&vs->rng);
        float nz_mid = 0.0f;
        float nz_side = 0.0f;
        for (k = 0u; k < 4u; k++) {
            float v3 = wn - vs->nz_s2[k];
            float v1 = a1_b[k] * vs->nz_s1[k] + a2_b[k] * v3;
            float v2 = vs->nz_s2[k] + a2_b[k] * vs->nz_s1[k] + a3_b[k] * v3;
            vs->nz_s1[k] = 2.0f * v1 - vs->nz_s1[k];
            vs->nz_s2[k] = 2.0f * v2 - vs->nz_s2[k];
            float band_sig = v1 * BAND_NORM[k] * b_cur[k];
            b_cur[k] += b_step[k];
            nz_mid += band_sig;
            if (has_stereo)
                nz_side += (k & 1u) ? -band_sig : band_sig;
        }
        nz_mid *= nz_g_cur * 0.72f;
        if (has_stereo) {
            /* Decorrelated stereo noise shaper */
            float wn_r = spectra_rand_bi(&vs->rng);
            float v3r = wn_r - vs->nz_rs2[0];
            float v1r = a1_b[1] * vs->nz_rs1[0] + a2_b[1] * v3r;
            float v2r = vs->nz_rs2[0] + a2_b[1] * vs->nz_rs1[0] + a3_b[1] * v3r;
            vs->nz_rs1[0] = 2.0f * v1r - vs->nz_rs1[0];
            vs->nz_rs2[0] = 2.0f * v2r - vs->nz_rs2[0];

            float v3r2 = wn_r - vs->nz_rs2[1];
            float v1r2 = a1_b[2] * vs->nz_rs1[1] + a2_b[2] * v3r2;
            float v2r2 = vs->nz_rs2[1] + a2_b[2] * vs->nz_rs1[1] + a3_b[2] * v3r2;
            vs->nz_rs1[1] = 2.0f * v1r2 - vs->nz_rs1[1];
            vs->nz_rs2[1] = 2.0f * v2r2 - vs->nz_rs2[1];

            nz_side = (nz_side * 0.45f + (v1r * b_cur[1] + v1r2 * b_cur[2]) * 0.75f) * nz_g_cur * 0.54f;
        }
        nz_g_cur += nz_g_step;

        /* Sharp physical onset transient */
        float tr_sig = 0.0f;
        if (tr_env > 1e-4f) {
            float tr_tone = fm_sin_turns(tr_ph);
            tr_ph += tr_dt;
            if (tr_ph >= 1.0f) tr_ph -= fm_floorf(tr_ph);

            float t_wn = spectra_rand_bi(&vs->rng);
            float tv3 = t_wn - tr_nz2;
            float tv1 = tr_a1 * tr_nz1 + tr_a2 * tv3;
            float tv2 = tr_nz2 + tr_a2 * tr_nz1 + tr_a3 * tv3;
            tr_nz1 = 2.0f * tv1 - tr_nz1;
            tr_nz2 = 2.0f * tv2 - tr_nz2;

            float nmix = TR_NZ_MIX[model];
            tr_sig = (tr_tone * (1.0f - nmix) + tv1 * 1.45f * nmix) * tr_env * 0.65f;
            tr_env *= tr_decay;
        }

        /* Sin + Noise + Transient sum, smear slightly widens stereo & body presence */
        float sin_scale = 0.88f * (1.0f - 0.14f * noise01);
        float raw_mid = h_sum * sin_scale + nz_mid + tr_sig;
        raw_mid = spectra_clampf(raw_mid, -2.0f, 2.0f);

#if !defined(__PI32V2__)
        float u0, u1, d0, d1;
        dsp_hiir_2x_up(&vs->hiir_l_up, raw_mid * 1.32f, &u0, &u1);
        d0 = fm_tanh_adaa2(u0, &vs->adaa_out_l);
        d1 = fm_tanh_adaa2(u1, &vs->adaa_out_l);
        float drv_mid = dsp_hiir_2x_down(&vs->hiir_l_dn, d0, d1);
#else
        float drv_mid = fm_tanh_adaa1(raw_mid * 1.32f, &vs->adaa_l_x1, &vs->adaa_l_F1);
#endif
        float mid_dc = drv_mid - dc_x + 0.9965f * dc_y;
        dc_x = drv_mid;
        dc_y = mid_dc;
        float y_mid = spectra_clampf(mid_dc, -0.92f, 0.92f);
        out[i] += voice_amp((int32_t)(y_mid * 33000.0f), m, i);

        if (has_stereo) {
            float raw_side = (h_side * 0.62f + nz_side * 0.34f + tr_sig * 0.22f) * spread01;
            raw_side = spectra_clampf(raw_side, -1.8f, 1.8f);
#if !defined(__PI32V2__)
            float su0, su1, sd0, sd1;
            dsp_hiir_2x_up(&vs->hiir_s_up, raw_side * 1.15f, &su0, &su1);
            sd0 = fm_tanh_adaa2(su0, &vs->adaa_out_s);
            sd1 = fm_tanh_adaa2(su1, &vs->adaa_out_s);
            float drv_side = dsp_hiir_2x_down(&vs->hiir_s_dn, sd0, sd1);
#else
            float drv_side = fm_tanh_adaa1(raw_side * 1.15f, &vs->adaa_s_x1, &vs->adaa_s_F1);
#endif
            float side_dc = drv_side - dc_xs + 0.9965f * dc_ys;
            dc_xs = drv_side;
            dc_ys = side_dc;
            float y_side = spectra_clampf(side_dc, -0.92f, 0.92f);
            vside[i] = voice_amp((int32_t)(y_side * 33000.0f), m, i);
        }
    }

    if (has_stereo)
        ul_voice_side_commit();

    for (k = 0u; k < UL_SPECTRA_HARM_N; k++)
        vs->amp_cur[k] = spectra_flushf(amp_cur[k]);
    for (k = 0u; k < 4u; k++) {
        vs->nz_s1[k] = spectra_flushf(vs->nz_s1[k]);
        vs->nz_s2[k] = spectra_flushf(vs->nz_s2[k]);
        vs->nz_band_cur[k] = spectra_flushf(b_cur[k]);
    }
    vs->nz_rs1[0] = spectra_flushf(vs->nz_rs1[0]);
    vs->nz_rs1[1] = spectra_flushf(vs->nz_rs1[1]);
    vs->nz_rs2[0] = spectra_flushf(vs->nz_rs2[0]);
    vs->nz_rs2[1] = spectra_flushf(vs->nz_rs2[1]);
    vs->nz_gain_cur = spectra_flushf(nz_g_cur);
    vs->tr_env = spectra_flushf(tr_env);
    vs->tr_ph = tr_ph;
    vs->tr_nz_s1 = spectra_flushf(tr_nz1);
    vs->tr_nz_s2 = spectra_flushf(tr_nz2);
    vs->dc_x = spectra_flushf(dc_x);
    vs->dc_y = spectra_flushf(dc_y);
    vs->dc_xs = spectra_flushf(dc_xs);
    vs->dc_ys = spectra_flushf(dc_ys);
    vs->model = (uint8_t)model;

    /* Update live 240x241 visualizer telemetry on primary sounding voice */
    if (vi == 0u) {
        ul_spectra_vis_t *sv = &ul_spectra_vis[ti % UL_VIS_NTRK];
        for (k = 0u; k < UL_SPECTRA_VIS_N; k++)
            sv->part32[k] = part32[k];
        for (k = 0u; k < 4u; k++)
            sv->band4[k] = spectra_clampf(band4_tgt[k] * (0.15f + 0.85f * noise01), 0.0f, 1.0f);
        sv->residual_lvl = noise01;
        sv->transient_spike = spectra_clampf(tr_env, 0.0f, 1.0f);
        sv->stretch_ratio = stretch;
        sv->formant01 = form01;
        sv->odd_even01 = oddevn01;
        sv->smear01 = smear01;
        sv->model = (uint8_t)model;
        sv->active = 1u;
    }
}

/* 24 Curated, Level-Matched Factory Presets (ZERO "INIT"):
 * {MODEL, FORMANT, STRETCH, ODD/EVN, SMEAR, NOISE, TRANSNT, SPREAD}, {A,D,S,R}, fenv, mono, FX, PAT */
static const preset_t SPECTRA_PRESETS[] = {
    { "CELLO SMS",    { SPC_CELLO,  52,  6, 58, 22, 28, 48, 42 }, { 24, 92, 118, 66 }, 14, 0, FX(0, 28, 22, 64), PAT(5)  },
    { "FLUTE CHIFF",  { SPC_FLUTE,  58,  0, 82, 16, 46, 68, 38 }, { 12, 88, 114, 58 }, 16, 0, FX(0, 26, 28, 68), PAT(4)  },
    { "SPECTRAL BRASS",  { SPC_BRASS,  64,  4, 48, 18, 22, 64, 36 }, {  8, 86, 114, 46 }, 24, 0, FX(4, 22, 18, 50), PAT(4)  },
    { "CHOIR FORMANT", { SPC_CHOIR,  48,  2, 62, 34, 32, 24, 68 }, { 34, 94, 120, 78 }, 12, 0, FX(0, 40, 32, 74), PAT(5)  },
    { "STRETCH BELL", { SPC_BELL,   72, 48, 66, 28, 18, 76, 64 }, {  0, 96,  86, 76 }, 18, 0, FX(0, 28, 40, 74), PAT(7)  },
    { "GLASS RESONATOR",   { SPC_GLASS,  78, 36, 74, 32, 24, 82, 72 }, {  0, 94,  82, 74 }, 16, 0, FX(0, 32, 42, 78), PAT(7)  },
    { "BARITONE BOW", { SPC_CELLO,  36,  4, 44, 18, 24, 54, 32 }, { 20, 90, 116, 60 }, 16, 0, FX(2, 24, 18, 56), PAT(5)  },
    { "AIRY PANPIPE", { SPC_FLUTE,  46,  2, 92, 24, 62, 72, 54 }, { 10, 86, 112, 62 }, 14, 0, FX(0, 30, 34, 72), PAT(4)  },

    { "HORN SWELL",   { SPC_BRASS,  50,  2, 40, 24, 18, 38, 48 }, { 32, 92, 118, 68 }, 18, 0, FX(0, 32, 24, 64), PAT(5)  },
    { "SOPRANO CHOIR AHH",  { SPC_CHOIR,  62,  0, 56, 38, 28, 28, 74 }, { 28, 92, 118, 74 }, 14, 0, FX(0, 36, 30, 72), PAT(5)  },
    { "INHARMONIC CHIME", { SPC_BELL,   84, 64, 78, 36, 14, 84, 76 }, {  0, 94,  80, 78 }, 16, 0, FX(0, 30, 44, 78), PAT(7)  },
    { "CRYSTAL BOWL", { SPC_GLASS,  66, 22, 68, 48, 20, 52, 82 }, { 18, 96, 108, 86 }, 12, 0, FX(0, 42, 38, 82), PAT(5)  },
    { "ODD CLARINET", { SPC_FLUTE,  54,  0,114, 14, 34, 56, 34 }, {  6, 86, 114, 48 }, 20, 0, FX(2, 22, 24, 54), PAT(4)  },
    { "EVEN ORGAN",   { SPC_CHOIR,  42,  0, 14, 16, 16, 32, 44 }, {  2, 84, 116, 42 }, 18, 0, FX(0, 28, 20, 52), PAT(5)  },
    { "SPECTRAL SMEAR PAD",    { SPC_CELLO,  56, 14, 64, 96, 38, 16, 88 }, { 44, 96, 122, 88 }, 12, 0, FX(0, 46, 38, 84), PAT(5)  },
    { "STOCHASTIC BREATH", { SPC_CHOIR,  68,  8, 72, 58, 78, 42, 76 }, { 26, 92, 116, 76 }, 14, 0, FX(0, 38, 36, 78), PAT(5)  },

    { "TROMBONE SPECTRAL", { SPC_BRASS,  38,  4, 36, 14, 26, 74, 28 }, {  6, 84, 114, 44 }, 26, 1, FX(6, 18, 16, 42), PAT(2)  },
    { "METALLIC HIT", { SPC_BELL,   76, 82, 84, 24, 32, 98, 68 }, {  0, 92,  78, 68 }, 22, 0, FX(4, 22, 36, 66), PAT(12) },
    { "SHATTERED GLASS", { SPC_GLASS,  92, 54, 92, 42, 38, 96, 84 }, {  0, 92,  78, 72 }, 20, 0, FX(0, 30, 44, 78), PAT(7)  },
    { "CELLO BASS",   { SPC_CELLO,  28,  0, 52, 12, 22, 58, 18 }, {  4, 82, 116, 36 }, 24, 1, FX(6, 12, 12, 28), PAT(2)  },
    { "GHOST VOWEL",  { SPC_CHOIR,  32, 18, 86, 88, 52, 18, 92 }, { 42, 96, 120, 88 }, 12, 0, FX(0, 44, 42, 86), PAT(5)  },
    { "CYBER REED",   { SPC_BRASS,  82, 12, 98, 28, 36, 78, 52 }, {  2, 82, 108, 40 }, 28, 1, FX(8, 20, 26, 48), PAT(6)  },
    { "ICE HARP",     { SPC_GLASS,  60, 16, 62, 20, 16, 86, 64 }, {  0, 94,  80, 70 }, 18, 0, FX(0, 28, 36, 72), PAT(3)  },
    { "SOLO FLUTE",   { SPC_FLUTE,  64,  0, 76, 18, 42, 60, 26 }, { 14, 88, 116, 52 }, 16, 1, FX(0, 20, 28, 62), PAT(4)  },
    /* Folded standout ADDTV presets */
    { "DRAW ORGAN",   { SPC_CHOIR,  44,  0, 24, 12,  8, 36, 48 }, {  0, 64, 127, 45 },  8, 0, FX(0, 26,  8, 28), PAT(5)  },
    { "PLUCK HARP",   { SPC_GLASS,  68, 18, 72, 20, 14, 78, 56 }, {  0, 76,  14, 40 }, 18, 0, FX(8, 20, 40, 34), PAT(3)  },
    { "SOLAR PAD",    { SPC_CELLO,  54, 10, 60, 74, 24, 22, 78 }, { 52, 88, 120, 92 }, 12, 0, FX(0, 52, 32, 84), PAT(5)  },
    { "INHARMONIC BELL",    { SPC_BELL,   74, 76, 92, 32, 18, 68, 66 }, {  0, 84,  18, 96 }, 14, 0, FX(6, 34, 30, 88), PAT(7)  },
    { "METAL CLANG",   { SPC_BELL,   88, 58, 98, 24, 34, 94, 62 }, {  2, 70,  30, 58 }, 22, 0, FX(24,12, 28, 44), PAT(1)  },
    { "QUANTUM PAD",   { SPC_CHOIR,  72, 28, 66, 68, 30, 28, 84 }, { 48, 84, 118, 88 }, 14, 0, FX(4, 54, 42, 86), PAT(5)  },
};

static const engine_t ENG_SPECTRA = {
    .name       = "SPECTRA",
    .page_title = { "SPECTR", "SMS" },
    .edit = {
        { "MODEL",   F_ENUM,   0, SPC_MODEL_N - 1,  0, N_SPECTRA_MODEL, 0 },
        { "FORMANT", F_CUTOFF, 0, 127,             54, 0,               0 },
        { "STRETCH", F_PCT,    0, 127,             10, 0,               0 },
        { "ODD/EVN", F_PCT,    0, 127,             64, 0,               0 },
        { "SMEAR",   F_PCT,    0, 127,             22, 0,               0 },
        { "NOISE",   F_PCT,    0, 127,             30, 0,               0 },
        { "TRANSNT", F_PCT,    0, 127,             52, 0,               0 },
        { "SPREAD",  F_PCT,    0, 127,             44, 0,               0 },
    },
    .presets  = SPECTRA_PRESETS,
    .npresets = NELEM(SPECTRA_PRESETS),
    .knob     = { P_E1, P_E2, P_E3, P_E5 },
    .poly     = SPECTRA_POLY,
    .mem      = (uint16_t)sizeof(spectra_mem_t),
    .keep     = 0u,
    .note_on  = spectra_note_on,
    .render   = spectra_render,
};

#endif /* UNLEASHED_ENG_SPECTRA_SMS_C */
