/* SPDX-License-Identifier: MPL-2.0 OR GPL-3.0-only */
/* FL-Provenance: ORIGINAL_SOLO_AUTHORED */
/* Pure C11 multi-instance kernel: #70 SPECTRA SMS
 * Sinusoidal + Noise + Transient Spectral Resynthesis:
 *   - 6 Calibrated Spectral Source Models (CELLO, FLUTE, BRASS, CHOIR, BELL, GLASS)
 *   - 24-Partial anti-aliased SIMD complex-phasor bank (f_k = f0 * k^(1 + stretch))
 *     with Formant Center/Width, Odd/Even Balance, and Phase-Dispersion Smear
 *   - 4-Band ZDF SVF shaped stochastic residual with decorrelated stereo field
 *   - Sharp physical onset transient generator per model
 *   - 2x-oversampled HIIR + ADAA2 cubic soft-clip stage (ADAA1 tanh on __PI32V2__)
 * Zero dependency on core.h, dsp_float.h, or any GPL shell; zero mutable static globals. */
#ifndef FL_ORIG_SPECTRA_SMS_KERNEL_H
#define FL_ORIG_SPECTRA_SMS_KERNEL_H

#include "../fl_orig_dsp.h"

#ifdef __cplusplus
extern "C" {
#endif

#define FL_SPECTRA_HARM_N 24u
#define FL_SPECTRA_VIS_N  32u

enum {
    FL_SPC_CELLO = 0,
    FL_SPC_FLUTE,
    FL_SPC_BRASS,
    FL_SPC_CHOIR,
    FL_SPC_BELL,
    FL_SPC_GLASS,
    FL_SPC_MODEL_N
};

typedef struct {
    float            re[FL_SPECTRA_HARM_N];      /* Complex phasor real parts */
    float            im[FL_SPECTRA_HARM_N];      /* Complex phasor imag parts */
    float            amp_cur[FL_SPECTRA_HARM_N]; /* Smoothed per-partial amplitudes */
    float            nz_s1[4];                   /* 4-band ZDF SVF mid residual state 1 */
    float            nz_s2[4];                   /* 4-band ZDF SVF mid residual state 2 */
    float            nz_rs1[2];                  /* 2-band stereo residual decorrelation state 1 */
    float            nz_rs2[2];                  /* 2-band stereo residual decorrelation state 2 */
    float            nz_band_cur[4];             /* Smoothed 4-band residual gains */
    float            nz_gain_cur;                /* Smoothed overall residual gain */
    float            tr_env;                     /* Onset transient envelope */
    float            tr_ph;                      /* Onset transient oscillator phase [0, 1) */
    float            tr_nz_s1;                   /* Transient bandpass SVF state 1 */
    float            tr_nz_s2;                   /* Transient bandpass SVF state 2 */
    flm_tpt_smooth_t sm_form;
    flm_tpt_smooth_t sm_stretch;
    flm_tpt_smooth_t sm_oddevn;
    flm_tpt_smooth_t sm_smear;
    flm_tpt_smooth_t sm_noise;
    float            dc_x, dc_y;
    float            dc_xs, dc_ys;
#if !defined(__PI32V2__)
    flm_hiir_2x_t    hiir_l_up;
    flm_hiir_2x_t    hiir_l_dn;
    flm_hiir_2x_t    hiir_s_up;
    flm_hiir_2x_t    hiir_s_dn;
    flm_adaa2_t      adaa_out_l;
    flm_adaa2_t      adaa_out_s;
#else
    float            adaa_l_x1, adaa_l_F1;
    float            adaa_s_x1, adaa_s_F1;
#endif
    uint32_t         rng;
    uint8_t          model;
    uint8_t          inited;
} fl_spectra_vst_t;

typedef struct {
    float   part32[FL_SPECTRA_VIS_N];
    float   band4[4];
    float   residual_lvl;
    float   transient_spike;
    float   stretch_ratio;
    float   formant01;
    float   odd_even01;
    float   smear01;
    uint8_t model;
    uint8_t active;
} fl_spectra_vis_out_t;

static inline float fl_spectra_flushf(float x)
{
    if (!(x >= -16.0f && x <= 16.0f))
        return 0.0f;
    return flm_flush(x);
}

static inline uint32_t fl_spectra_rng(uint32_t *s)
{
    uint32_t x = *s ? *s : 0x53504354u;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *s = x;
    return x;
}

static inline float fl_spectra_rand_bi(uint32_t *s)
{
    return ((int32_t)(fl_spectra_rng(s) >> 16) - 32768) * (1.0f / 32768.0f);
}

/* Calibrated 32-partial spectral magnitude profiles for the 6 SMS source models */
static inline float fl_spectra_model_partial(uint32_t model, uint32_t k)
{
    static const float BASE_HARM[FL_SPC_MODEL_N][24] = {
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
    uint32_t m = model % FL_SPC_MODEL_N;
    if (k < 24u)
        return BASE_HARM[m][k];
    /* Smooth tail extrapolation for 32-partial visualizer bins 25..32 */
    return BASE_HARM[m][23] * (24.0f / (float)(k + 1u));
}

static inline void fl_spectra_eval_envelope(uint32_t model, float fs, float f0_hz,
                                            float form01, float stretch, float odd_evn01,
                                            float *out_part32, float *out_band4)
{
    /* Dual formant center frequencies (Hz) and octave bandwidths per model */
    static const float F1_NOM[FL_SPC_MODEL_N] = { 260.0f, 420.0f, 520.0f, 420.0f, 640.0f, 880.0f };
    static const float F2_NOM[FL_SPC_MODEL_N] = { 960.0f, 1550.0f, 1480.0f, 1280.0f, 2350.0f, 3100.0f };
    static const float FW_OCT[FL_SPC_MODEL_N] = { 1.15f, 1.05f, 1.22f, 0.74f, 1.28f, 1.12f };
    /* 4-band residual weighting: [240 Hz, 820 Hz, 2350 Hz, 5800 Hz] */
    static const float NZ_PROF[FL_SPC_MODEL_N][4] = {
        { 0.55f, 0.92f, 0.72f, 0.38f }, /* CELLO-SMS: rosin body + bow air */
        { 0.28f, 0.62f, 0.96f, 0.78f }, /* FLUTE-AIR: upper-mid breath chiff */
        { 0.42f, 0.85f, 0.78f, 0.44f }, /* BRASS-FLR: reed/lip buzz air */
        { 0.34f, 0.76f, 0.88f, 0.66f }, /* CHOIR-FRM: vocal aspiration */
        { 0.22f, 0.46f, 0.82f, 0.94f }, /* BELL-INH: metallic shimmer */
        { 0.16f, 0.32f, 0.76f, 1.00f }  /* GLASS-RES: crystalline air */
    };
    static const float BAND_HZ[4] = { 240.0f, 820.0f, 2350.0f, 5800.0f };

    uint32_t m = model % FL_SPC_MODEL_N;
    float f_shift = flm_exp2f((form01 - 0.5f) * 3.2f);
    float f1_hz = flm_clampf(F1_NOM[m] * f_shift, 120.0f, 6500.0f);
    float f2_hz = flm_clampf(F2_NOM[m] * flm_exp2f((form01 - 0.5f) * 2.6f), 260.0f, 11000.0f);
    if (m == FL_SPC_CHOIR) {
        f1_hz = 320.0f + 460.0f * (1.0f - flm_fabsf(form01 * 2.0f - 1.0f));
        f2_hz = 820.0f + 1650.0f * form01;
    }
    float width_oct = FW_OCT[m] * (0.72f + 0.62f * form01);
    float inv_w1 = 1.0f / width_oct;
    float inv_w2 = 1.0f / (width_oct * 1.15f);
    float bal = (odd_evn01 - 0.5f) * 2.0f;
    float inv_fs = 1.0f / fs;
    float e_sum = 0.0f;
    uint32_t k;

    for (k = 0u; k < FL_SPECTRA_VIS_N; k++) {
        float kf = (float)(k + 1u);
        float ratio = (stretch < 1e-4f) ? kf : flm_powf(kf, 1.0f + stretch);
        float fk_hz = f0_hz * ratio;
        if (fk_hz < 20.0f) fk_hz = 20.0f;

        float d1 = flm_log2f(fk_hz / f1_hz) * inv_w1;
        float d2 = flm_log2f(fk_hz / f2_hz) * inv_w2;
        float f_env = 0.24f + 0.72f * flm_expf(-0.92f * d1 * d1) + 0.50f * flm_expf(-1.08f * d2 * d2);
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

        float dt_k = fk_hz * inv_fs;
        float aa = (dt_k >= 0.45f) ? 0.0f : ((dt_k > 0.32f) ? ((0.45f - dt_k) / 0.13f) : 1.0f);
        float raw = fl_spectra_model_partial(m, k) * f_env * oe_w * aa;
        out_part32[k] = raw;
        if (k < FL_SPECTRA_HARM_N)
            e_sum += raw * raw;
    }

    /* Smooth energy normalization keeps all models & formant positions in balanced RMS pocket */
    float norm = 0.72f / flm_sqrtf(0.16f + e_sum);
    if (norm > 1.45f) norm = 1.45f;
    for (k = 0u; k < FL_SPECTRA_VIS_N; k++)
        out_part32[k] = flm_clampf(out_part32[k] * norm, 0.0f, 1.0f);

    /* Shape the 4 stochastic residual bands alongside FORMANT */
    for (k = 0u; k < 4u; k++) {
        float db1 = flm_log2f(BAND_HZ[k] / f1_hz) * inv_w1;
        float db2 = flm_log2f(BAND_HZ[k] / f2_hz) * inv_w2;
        float bf = 0.32f + 0.68f * flm_expf(-0.75f * db1 * db1) + 0.48f * flm_expf(-0.85f * db2 * db2);
        out_band4[k] = flm_clampf(NZ_PROF[m][k] * bf, 0.05f, 1.25f);
    }
}

static inline void fl_spectra_note_on(fl_spectra_vst_t *vs, const int16_t p[8],
                                      float fs, uint8_t note, uint8_t vel,
                                      uint32_t seed, fl_spectra_vis_out_t *vis)
{
    float form01, str_p, oddevn01, smear01, noise01, trans01;
    uint32_t k;

    if (!vs || !p)
        return;

    if (fs <= 1000.0f) fs = 44100.0f;
    memset(vs, 0, sizeof *vs);
    vs->rng = seed ? seed : 0x53504331u;
    vs->model = (uint8_t)flm_clampi(p[0], 0, (int32_t)FL_SPC_MODEL_N - 1);

    /* Schroeder phase initialization lowers crest factor (~4.5 dB) while amp_cur=0 prevents onset step */
    for (k = 0u; k < FL_SPECTRA_HARM_N; k++) {
        float phi = (float)(k * (k + 1u)) * (0.5f / (float)FL_SPECTRA_HARM_N);
        vs->re[k] = flm_cosf(FLM_TAU * phi);
        vs->im[k] = flm_sin_turns(phi);
        vs->amp_cur[k] = 0.0f;
    }

    form01   = (float)flm_clampi(p[1], 0, 127) * (1.0f / 127.0f);
    str_p    = (float)flm_clampi(p[2], 0, 127) * (1.0f / 127.0f);
    oddevn01 = (float)flm_clampi(p[3], 0, 127) * (1.0f / 127.0f);
    smear01  = (float)flm_clampi(p[4], 0, 127) * (1.0f / 127.0f);
    noise01  = (float)flm_clampi(p[5], 0, 127) * (1.0f / 127.0f);
    trans01  = (float)flm_clampi(p[6], 0, 127) * (1.0f / 127.0f);

    flm_tpt_smooth_snap(&vs->sm_form, form01);
    flm_tpt_smooth_snap(&vs->sm_stretch, str_p);
    flm_tpt_smooth_snap(&vs->sm_oddevn, oddevn01);
    flm_tpt_smooth_snap(&vs->sm_smear, smear01);
    flm_tpt_smooth_snap(&vs->sm_noise, noise01);

    /* Seed initial spectral gains cleanly */
    {
        float part32[FL_SPECTRA_VIS_N], band4[4];
        float f0_hz = 440.0f * flm_exp2f(((float)note - 69.0f) * (1.0f / 12.0f));
        float stretch = 0.35f * (str_p * str_p * 0.72f + str_p * 0.28f);
        fl_spectra_eval_envelope(vs->model, fs, f0_hz, form01, stretch, oddevn01, part32, band4);
        /* Keep amp_cur[0..23] at 0.0f so first block ramps in smoothly over Schroeder phases */
        for (k = 0u; k < 4u; k++)
            vs->nz_band_cur[k] = band4[k];
        vs->nz_gain_cur = 0.45f * noise01 * noise01;

        /* Trigger sharp physical onset transient */
        float vel01 = flm_clampf((float)vel * (1.0f / 127.0f), 0.25f, 1.0f);
        vs->tr_env = trans01 * vel01;
        vs->tr_ph = 0.0f;

        if (vis) {
            for (k = 0u; k < FL_SPECTRA_VIS_N; k++)
                vis->part32[k] = part32[k];
            for (k = 0u; k < 4u; k++)
                vis->band4[k] = flm_clampf(band4[k] * (0.15f + 0.85f * noise01), 0.0f, 1.0f);
            vis->residual_lvl = noise01;
            vis->transient_spike = vs->tr_env;
            vis->stretch_ratio = stretch;
            vis->formant01 = form01;
            vis->odd_even01 = oddevn01;
            vis->smear01 = smear01;
            vis->model = vs->model;
            vis->active = 1u;
        }
    }

#if !defined(__PI32V2__)
    flm_hiir_2x_init(&vs->hiir_l_up);
    flm_hiir_2x_init(&vs->hiir_l_dn);
    flm_hiir_2x_init(&vs->hiir_s_up);
    flm_hiir_2x_init(&vs->hiir_s_dn);
    flm_adaa2_init(&vs->adaa_out_l);
    flm_adaa2_init(&vs->adaa_out_s);
#endif
    vs->inited = 1u;
}

static inline void fl_spectra_render_f32(
    fl_spectra_vst_t *vs,
    const fl_orig_voice_in_t *in,
    float dt_base,
    float cutoff_mod,
    float shape_mod,
    uint32_t seed,
    fl_spectra_vis_out_t *vis,
    float *out_mid,
    float *out_side,
    uint32_t n)
{
    /* Prime-inspired partial phase-dispersion detune pattern (k=0 fixed at 0 for pitch lock) */
    static const float SMEAR_DET[FL_SPECTRA_HARM_N] = {
         0.0000f,  0.0014f, -0.0021f,  0.0029f, -0.0036f,  0.0043f, -0.0051f,  0.0058f,
        -0.0064f,  0.0070f, -0.0075f,  0.0080f, -0.0084f,  0.0088f, -0.0091f,  0.0094f,
        -0.0097f,  0.0099f, -0.0102f,  0.0104f, -0.0106f,  0.0108f, -0.0110f,  0.0112f
    };
    /* 4-band ZDF SVF center frequencies (Hz) & damping */
    static const float BAND_FC[4]     = { 240.0f, 820.0f, 2350.0f, 5800.0f };
    static const float BAND_K[4]      = { 1.15f,  1.05f,  0.95f,   1.05f };
    static const float BAND_NORM[4]   = { 2.40f,  1.55f,  1.08f,   0.82f };
    static const float TR_DECAY_MS[FL_SPC_MODEL_N] = { 26.0f, 34.0f, 18.0f, 24.0f, 14.0f, 11.0f };
    static const float TR_FREQ_MUL[FL_SPC_MODEL_N] = { 1.45f, 3.20f, 2.10f, 1.85f, 4.10f, 5.40f };
    static const float TR_NZ_MIX[FL_SPC_MODEL_N]   = { 0.68f, 0.88f, 0.42f, 0.82f, 0.35f, 0.25f };
    FL_ALIGN16 static const float PW_EVEN_ODD[4] = { -0.72f, 0.72f, -0.72f, 0.72f };
    FL_ALIGN16 static const float PW_FIRST4[4]   = { -0.22f, 0.72f, -0.72f, 0.72f };

    if (!vs || !in || !out_mid || n == 0u)
        return;

    float fs = in->sample_rate > 1000.0f ? in->sample_rate : 44100.0f;
    float inv_fs = 1.0f / fs;
    if (!vs->inited)
        fl_spectra_note_on(vs, in->p, fs, in->note, (uint8_t)in->vel_raw, seed, vis);

    const int16_t *p = in->p;
    uint32_t model  = (uint32_t)flm_clampi(p[0], 0, (int32_t)FL_SPC_MODEL_N - 1);
    float form_tgt  = flm_clampf(((float)p[1] + cutoff_mod) * (1.0f / 127.0f), 0.0f, 1.0f);
    float str_tgt   = (float)flm_clampi(p[2], 0, 127) * (1.0f / 127.0f);
    float oe_tgt    = flm_clampf(((float)p[3] + shape_mod) * (1.0f / 127.0f), 0.0f, 1.0f);
    float smear_tgt = (float)flm_clampi(p[4], 0, 127) * (1.0f / 127.0f);
    float noise_tgt = (float)flm_clampi(p[5], 0, 127) * (1.0f / 127.0f);
    float spread01  = (float)flm_clampi(p[7], 0, 127) * (1.0f / 127.0f);

    float fs_blk = fs / (float)n;
    float g_blk = flm_tpt_smooth_G(32.0f, fs_blk);

    float form01   = flm_clampf(flm_tpt_smooth_step(&vs->sm_form, form_tgt, g_blk), 0.0f, 1.0f);
    float str_p    = flm_clampf(flm_tpt_smooth_step(&vs->sm_stretch, str_tgt, g_blk), 0.0f, 1.0f);
    float oddevn01 = flm_clampf(flm_tpt_smooth_step(&vs->sm_oddevn, oe_tgt, g_blk), 0.0f, 1.0f);
    float smear01  = flm_clampf(flm_tpt_smooth_step(&vs->sm_smear, smear_tgt, g_blk), 0.0f, 1.0f);
    float noise01  = flm_clampf(flm_tpt_smooth_step(&vs->sm_noise, noise_tgt, g_blk), 0.0f, 1.0f);

    float stretch = 0.35f * (str_p * str_p * 0.72f + str_p * 0.28f);

    if (dt_base <= 0.0f) {
        dt_base = (in->freq_hz * (in->pitch_mul > 0.0f ? in->pitch_mul : 1.0f)) * inv_fs;
    }
    dt_base = flm_clampf(dt_base, 1e-5f, 0.35f);
    float f0_hz = dt_base * fs;

    float part32[FL_SPECTRA_VIS_N], band4_tgt[4];
    fl_spectra_eval_envelope(model, fs, f0_hz, form01, stretch, oddevn01, part32, band4_tgt);

    float inv_n = 1.0f / (float)n;
    float cr[FL_SPECTRA_HARM_N], ci[FL_SPECTRA_HARM_N];
    float amp_cur[FL_SPECTRA_HARM_N], amp_step[FL_SPECTRA_HARM_N];
    uint32_t k, i;

    for (k = 0u; k < FL_SPECTRA_HARM_N; k++) {
        float kf = (float)(k + 1u);
        float ratio = (stretch < 1e-4f) ? kf : flm_powf(kf, 1.0f + stretch);
        float dt_k = dt_base * ratio * (1.0f + smear01 * SMEAR_DET[k]);

        if (dt_k >= 0.46f)
            dt_k = 0.46f;

        cr[k] = flm_cosf(FLM_TAU * dt_k);
        ci[k] = flm_sin_turns(dt_k);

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
        float fc = flm_clampf(BAND_FC[k], 40.0f, fs * 0.42f);
        float g_svf = flm_tanf(FLM_PI * fc * inv_fs);
        a1_b[k] = 1.0f / (1.0f + g_svf * (g_svf + BAND_K[k]));
        a2_b[k] = g_svf * a1_b[k];
        a3_b[k] = g_svf * a2_b[k];
        b_cur[k] = vs->nz_band_cur[k];
        b_step[k] = (band4_tgt[k] - b_cur[k]) * inv_n;
    }

    float nz_gain_tgt = 0.45f * noise01 * noise01;
    float nz_g_cur = vs->nz_gain_cur;
    float nz_g_step = (nz_gain_tgt - nz_g_cur) * inv_n;

    float tr_decay = flm_expf(-1000.0f / (TR_DECAY_MS[model] * fs));
    float tr_dt = flm_clampf(dt_base * TR_FREQ_MUL[model] * (1.0f + 0.5f * vs->tr_env), 1e-4f, 0.42f);
    float tr_fc = flm_clampf(900.0f + 3600.0f * form01, 200.0f, fs * 0.40f);
    float tr_g = flm_tanf(FLM_PI * tr_fc * inv_fs);
    float tr_a1 = 1.0f / (1.0f + tr_g * (tr_g + 0.90f));
    float tr_a2 = tr_g * tr_a1;
    float tr_a3 = tr_g * tr_a2;

    int has_stereo = (spread01 > 0.01f);
    float tr_env = vs->tr_env;
    float tr_ph = vs->tr_ph;
    float tr_nz1 = vs->tr_nz_s1, tr_nz2 = vs->tr_nz_s2;
    float dc_x = vs->dc_x, dc_y = vs->dc_y;
    float dc_xs = vs->dc_xs, dc_ys = vs->dc_ys;

    fl_f32x4_t v_pw0 = fl_vload4(PW_FIRST4);
    fl_f32x4_t v_pwN = fl_vload4(PW_EVEN_ODD);

    for (i = 0u; i < n; i++) {
        float h_sum = 0.0f;
        float h_side = 0.0f;

        /* 4-lane SIMD 24-partial complex phasor bank */
        fl_f32x4_t v_sum = fl_vsplat4(0.0f);
        fl_f32x4_t v_side = fl_vsplat4(0.0f);
        for (k = 0u; k + 4u <= FL_SPECTRA_HARM_N; k += 4u) {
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
        if (has_stereo)
            h_side = fl_vhsum4(v_side);

        /* 4-band shaped stochastic residual */
        float wn = fl_spectra_rand_bi(&vs->rng);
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
            float wn_r = fl_spectra_rand_bi(&vs->rng);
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
            float tr_tone = flm_sin_turns(tr_ph);
            tr_ph += tr_dt;
            if (tr_ph >= 1.0f) tr_ph -= flm_floorf(tr_ph);

            float t_wn = fl_spectra_rand_bi(&vs->rng);
            float tv3 = t_wn - tr_nz2;
            float tv1 = tr_a1 * tr_nz1 + tr_a2 * tv3;
            float tv2 = tr_nz2 + tr_a2 * tr_nz1 + tr_a3 * tv3;
            tr_nz1 = 2.0f * tv1 - tr_nz1;
            tr_nz2 = 2.0f * tv2 - tr_nz2;

            float nmix = TR_NZ_MIX[model];
            tr_sig = (tr_tone * (1.0f - nmix) + tv1 * 1.45f * nmix) * tr_env * 0.65f;
            tr_env *= tr_decay;
        }

        /* Sin + Noise + Transient sum */
        float sin_scale = 0.88f * (1.0f - 0.14f * noise01);
        float raw_mid = h_sum * sin_scale + nz_mid + tr_sig;
        raw_mid = flm_clampf(raw_mid, -2.0f, 2.0f);

#if !defined(__PI32V2__)
        float u0, u1, d0, d1;
        flm_hiir_2x_up(&vs->hiir_l_up, raw_mid * 1.32f, &u0, &u1);
        d0 = flm_softclip_adaa2(u0, &vs->adaa_out_l);
        d1 = flm_softclip_adaa2(u1, &vs->adaa_out_l);
        float drv_mid = flm_hiir_2x_down(&vs->hiir_l_dn, d0, d1);
#else
        float drv_mid = flm_tanh_adaa1(raw_mid * 1.32f, &vs->adaa_l_x1, &vs->adaa_l_F1);
#endif
        float mid_dc = drv_mid - dc_x + 0.9965f * dc_y;
        dc_x = drv_mid;
        dc_y = mid_dc;
        out_mid[i] = flm_clampf(mid_dc, -0.92f, 0.92f);

        if (has_stereo && out_side) {
            float raw_side = (h_side * 0.62f + nz_side * 0.34f + tr_sig * 0.22f) * spread01;
            raw_side = flm_clampf(raw_side, -1.8f, 1.8f);
#if !defined(__PI32V2__)
            float su0, su1, sd0, sd1;
            flm_hiir_2x_up(&vs->hiir_s_up, raw_side * 1.15f, &su0, &su1);
            sd0 = flm_softclip_adaa2(su0, &vs->adaa_out_s);
            sd1 = flm_softclip_adaa2(su1, &vs->adaa_out_s);
            float drv_side = flm_hiir_2x_down(&vs->hiir_s_dn, sd0, sd1);
#else
            float drv_side = flm_tanh_adaa1(raw_side * 1.15f, &vs->adaa_s_x1, &vs->adaa_s_F1);
#endif
            float side_dc = drv_side - dc_xs + 0.9965f * dc_ys;
            dc_xs = drv_side;
            dc_ys = side_dc;
            out_side[i] = flm_clampf(side_dc, -0.92f, 0.92f);
        } else if (out_side) {
            out_side[i] = 0.0f;
        }
    }

    for (k = 0u; k < FL_SPECTRA_HARM_N; k++)
        vs->amp_cur[k] = fl_spectra_flushf(amp_cur[k]);
    for (k = 0u; k < 4u; k++) {
        vs->nz_s1[k] = fl_spectra_flushf(vs->nz_s1[k]);
        vs->nz_s2[k] = fl_spectra_flushf(vs->nz_s2[k]);
        vs->nz_band_cur[k] = fl_spectra_flushf(b_cur[k]);
    }
    vs->nz_rs1[0] = fl_spectra_flushf(vs->nz_rs1[0]);
    vs->nz_rs1[1] = fl_spectra_flushf(vs->nz_rs1[1]);
    vs->nz_rs2[0] = fl_spectra_flushf(vs->nz_rs2[0]);
    vs->nz_rs2[1] = fl_spectra_flushf(vs->nz_rs2[1]);
    vs->nz_gain_cur = fl_spectra_flushf(nz_g_cur);
    vs->tr_env = fl_spectra_flushf(tr_env);
    vs->tr_ph = tr_ph;
    vs->tr_nz_s1 = fl_spectra_flushf(tr_nz1);
    vs->tr_nz_s2 = fl_spectra_flushf(tr_nz2);
    vs->dc_x = fl_spectra_flushf(dc_x);
    vs->dc_y = fl_spectra_flushf(dc_y);
    vs->dc_xs = fl_spectra_flushf(dc_xs);
    vs->dc_ys = fl_spectra_flushf(dc_ys);
    vs->model = (uint8_t)model;

    if (vis) {
        for (k = 0u; k < FL_SPECTRA_VIS_N; k++)
            vis->part32[k] = part32[k];
        for (k = 0u; k < 4u; k++)
            vis->band4[k] = flm_clampf(band4_tgt[k] * (0.15f + 0.85f * noise01), 0.0f, 1.0f);
        vis->residual_lvl = noise01;
        vis->transient_spike = flm_clampf(tr_env, 0.0f, 1.0f);
        vis->stretch_ratio = stretch;
        vis->formant01 = form01;
        vis->odd_even01 = oddevn01;
        vis->smear01 = smear01;
        vis->model = (uint8_t)model;
        vis->active = 1u;
    }
}

#ifdef __cplusplus
}
#endif

#endif /* FL_ORIG_SPECTRA_SMS_KERNEL_H */
