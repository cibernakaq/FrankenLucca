/* SPDX-License-Identifier: MPL-2.0 OR GPL-3.0-only */
/* FL-Provenance: ORIGINAL_SOLO_AUTHORED */
/* Pure C11 multi-instance kernel: #67 NEURAL
 * Real-Time Neural DDSP Resonator:
 *   - 10 Calibrated Timbre Models (CELLO, BRASS, MARIMBA, MOOG, REED, TABLA,
 *     FM MORPH, BIOMECH, NEUR-WT, DDSP-PERC)
 *   - 16-Harmonic anti-aliased DDSP additive bank (complex-phasor recurrence) +
 *     key-tracked ZDF SVF noise exciter
 *   - Optional RTNeural/DDSP hook callback with pure-C11 spectral/Chebyshev fallback
 *   - Optional 256-sample wavetable & 4D Hexagon latent vector inputs
 * Zero dependency on core.h, dsp_float.h, or any GPL shell; zero mutable static globals. */
#ifndef FL_ORIG_NEURAL_KERNEL_H
#define FL_ORIG_NEURAL_KERNEL_H

#include "../fl_orig_dsp.h"

#ifdef __cplusplus
extern "C" {
#endif

#define FL_NEURAL_HARM_N    16u
#define FL_NEURAL_CURVE_N   33u
#define FL_NEURAL_CTRL_N    6u
#define FL_NEURAL_LATENT_N  4u
#define FL_NEURAL_WT_SIZE   256u
#define FL_NRL_PERC_MODES   24u

enum {
    FL_NRL_CELLO = 0,
    FL_NRL_BRASS,
    FL_NRL_MARIMBA,
    FL_NRL_MOOG,
    FL_NRL_REED,
    FL_NRL_TABLA,
    FL_NRL_FM_MORPH,
    FL_NRL_BIOMECH,
    FL_NRL_NEUR_WT,
    FL_NRL_DDSP_PERC,
    FL_NRL_MODEL_N
};

typedef void (*fl_neural_ddsp_step_fn)(uint32_t model_id, const float *in_ctrl6,
                                       float x_audio, float *out_harm16,
                                       float *out_noise_amt, float *out_wave_sample);

typedef struct {
    float       ph;
    float       lat_ph;
    float       harm_cur[FL_NEURAL_HARM_N];
    float       noise_cur;
    float       svf_s1, svf_s2;
    float       svf_s1_r, svf_s2_r;
    float       dc_x, dc_y;
    float       dc_xs, dc_ys;
    float       wt_lp;
    float       perc_burst;
    float       modal_re[FL_NRL_PERC_MODES];
    float       modal_im[FL_NRL_PERC_MODES];
#if !defined(__PI32V2__)
    flm_adaa2_t adaa_drv_l;
    flm_adaa2_t adaa_drv_s;
    flm_adaa2_t adaa_out_l;
    flm_adaa2_t adaa_out_s;
#else
    float       adaa_l_x1, adaa_l_F1;
    float       adaa_s_x1, adaa_s_F1;
#endif
    uint32_t    rng;
    uint8_t     model;
    uint8_t     inited;
} fl_neural_vst_t;

typedef struct {
    float   harm[FL_NEURAL_HARM_N];
    float   noise_mix;
    float   drive01;
    float   morph_eff;
    float   hex_eff;
    float   latent[FL_NEURAL_LATENT_N];
    uint8_t model;
    uint8_t npu_active;
    uint8_t active;
} fl_neural_vis_out_t;

static inline float fl_neural_flushf(float x)
{
    if (!(x >= -16.0f && x <= 16.0f))
        return 0.0f;
    return flm_flush(x);
}

static inline uint32_t fl_neural_rng(uint32_t *s)
{
    uint32_t x = *s ? *s : 0x4E455552u;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *s = x;
    return x;
}

/* Pure-C11 DDSP spectral & Chebyshev fallback (used when RTNeural hook is NULL) */
static inline void fl_neural_c_ddsp_eval(uint32_t model, const float *ctrl6,
                                         float *out_harm16, float *out_noise)
{
    static const float BASE_PROF[FL_NRL_MODEL_N][16] = {
        { 0.96f, 0.78f, 0.62f, 0.48f, 0.36f, 0.28f, 0.22f, 0.16f, 0.12f, 0.09f, 0.07f, 0.05f, 0.04f, 0.03f, 0.02f, 0.015f },
        { 0.84f, 0.88f, 0.82f, 0.72f, 0.58f, 0.46f, 0.34f, 0.25f, 0.18f, 0.13f, 0.09f, 0.06f, 0.04f, 0.03f, 0.02f, 0.015f },
        { 0.98f, 0.14f, 0.18f, 0.72f, 0.10f, 0.12f, 0.08f, 0.14f, 0.09f, 0.46f, 0.06f, 0.05f, 0.04f, 0.08f, 0.03f, 0.02f },
        { 0.96f, 0.68f, 0.52f, 0.42f, 0.34f, 0.28f, 0.24f, 0.20f, 0.17f, 0.14f, 0.12f, 0.10f, 0.08f, 0.07f, 0.06f, 0.05f },
        { 0.90f, 0.24f, 0.78f, 0.28f, 0.62f, 0.22f, 0.48f, 0.20f, 0.34f, 0.14f, 0.22f, 0.10f, 0.14f, 0.06f, 0.09f, 0.04f },
        { 0.94f, 0.66f, 0.56f, 0.24f, 0.48f, 0.18f, 0.16f, 0.36f, 0.12f, 0.10f, 0.22f, 0.08f, 0.07f, 0.12f, 0.05f, 0.04f },
        { 0.76f, 0.54f, 0.68f, 0.42f, 0.58f, 0.64f, 0.36f, 0.48f, 0.42f, 0.28f, 0.32f, 0.22f, 0.18f, 0.14f, 0.11f, 0.08f },
        { 0.86f, 0.44f, 0.74f, 0.66f, 0.32f, 0.58f, 0.68f, 0.42f, 0.26f, 0.48f, 0.52f, 0.30f, 0.22f, 0.32f, 0.24f, 0.16f },
        { 0.92f, 0.72f, 0.56f, 0.44f, 0.34f, 0.26f, 0.20f, 0.16f, 0.13f, 0.10f, 0.08f, 0.06f, 0.05f, 0.04f, 0.03f, 0.02f },
        { 0.96f, 0.28f, 0.68f, 0.18f, 0.54f, 0.42f, 0.14f, 0.46f, 0.12f, 0.34f, 0.10f, 0.26f, 0.08f, 0.18f, 0.06f, 0.12f }
    };
    static const float FORM_C[FL_NRL_MODEL_N] = { 3.2f, 5.0f, 4.0f, 2.5f, 6.2f, 3.8f, 7.4f, 8.5f, 4.4f, 5.6f };
    static const float NZ_B[FL_NRL_MODEL_N]   = { 0.14f, 0.10f, 0.08f, 0.06f, 0.22f, 0.28f, 0.12f, 0.26f, 0.10f, 0.32f };

    uint32_t m = model % FL_NRL_MODEL_N;
    float pitch_n  = ctrl6[0];
    float morph01  = ctrl6[1];
    float res01    = ctrl6[2];
    float bright01 = ctrl6[3];
    float env01    = ctrl6[4];
    float hex_lat  = ctrl6[5];
    float fc_c = FORM_C[m] + (morph01 - 0.5f) * 4.5f + hex_lat * 2.2f;
    uint32_t k;

    for (k = 0u; k < 16u; k++) {
        float kf = (float)(k + 1u);
        float d = kf - fc_c;
        float form = flm_expf(-0.18f * d * d);
        float tilt = 1.0f - (1.0f - bright01) * 0.65f * ((float)k / 15.0f);
        float pitch_damp = 1.0f - flm_clampf(pitch_n * 0.32f * ((float)k / 15.0f), -0.15f, 0.45f);
        float h = BASE_PROF[m][k] * (0.55f + 0.45f * env01) * tilt * pitch_damp;
        h += res01 * 0.42f * form;
        h += 0.18f * morph01 * (0.5f + 0.5f * flm_sin_turns(kf * 0.16f + hex_lat * 0.5f));
        out_harm16[k] = flm_clampf(h, 0.0f, 1.0f);
    }
    *out_noise = flm_clampf(NZ_B[m] * (0.55f + 0.65f * bright01), 0.02f, 0.85f);
}

static inline float fl_neural_c_waveshape(uint32_t model, float x, float morph01,
                                          float drive01, float hex_lat)
{
    static const float ASYM[FL_NRL_MODEL_N] = { 0.22f, 0.12f, 0.04f, 0.18f, 0.34f, 0.26f, 0.08f, 0.28f, 0.14f, 0.16f };
    static const float FOLD[FL_NRL_MODEL_N] = { 0.10f, 0.24f, 0.06f, 0.18f, 0.16f, 0.28f, 0.68f, 0.82f, 0.22f, 0.34f };
    uint32_t m = model % FL_NRL_MODEL_N;
    float g = 1.0f + 2.4f * drive01;
    float bias = ASYM[m] * (0.25f + 0.75f * morph01) + 0.15f * hex_lat;
    float u = x * g;
    float t = flm_tanhf(u + bias) - flm_tanhf(bias);
    float f = FOLD[m] * drive01 * 0.32f * flm_sin_pi(flm_clampf(u, -2.5f, 2.5f));
    return flm_clampf(t + f, -1.25f, 1.25f);
}

static inline void fl_neural_note_on(fl_neural_vst_t *vs, const int16_t p[8],
                                     uint8_t note, uint32_t seed,
                                     fl_neural_ddsp_step_fn ddsp_step,
                                     fl_neural_vis_out_t *vis)
{
    uint32_t k;

    if (!vs || !p)
        return;

    memset(vs, 0, sizeof *vs);
    vs->rng = seed ? seed : 0x4E455531u;
    vs->model = (uint8_t)flm_clampi(p[0], 0, (int32_t)FL_NRL_MODEL_N - 1);
    vs->ph = 0.0f;
    vs->lat_ph = 0.0f;
    vs->perc_burst = 1.0f;

    /* Seed initial harmonic envelope cleanly so first sample has zero ramp delay */
    float ctrl[6] = {
        flm_clampf(((float)note - 60.0f) * (1.0f / 36.0f), -1.0f, 1.0f),
        (float)flm_clampi(p[1], 0, 127) * (1.0f / 127.0f),
        (float)flm_clampi(p[2], 0, 127) * (1.0f / 127.0f),
        (float)flm_clampi(p[4], 0, 127) * (1.0f / 127.0f),
        1.0f,
        0.0f
    };
    if (ddsp_step) {
        ddsp_step(vs->model, ctrl, 0.0f, vs->harm_cur, &vs->noise_cur, 0);
    } else {
        fl_neural_c_ddsp_eval(vs->model, ctrl, vs->harm_cur, &vs->noise_cur);
    }

#if !defined(__PI32V2__)
    flm_adaa2_init(&vs->adaa_drv_l);
    flm_adaa2_init(&vs->adaa_drv_s);
    flm_adaa2_init(&vs->adaa_out_l);
    flm_adaa2_init(&vs->adaa_out_s);
#endif
    vs->inited = 1u;

    if (vis) {
        vis->model = vs->model;
        for (k = 0u; k < FL_NEURAL_HARM_N; k++)
            vis->harm[k] = vs->harm_cur[k];
        vis->noise_mix = vs->noise_cur;
        vis->active = 1u;
    }
}

static inline void fl_neural_render_f32(
    fl_neural_vst_t *vs,
    const fl_orig_voice_in_t *in,
    float dt,
    float shape_mod,
    float cutoff_mod,
    float env01,
    uint32_t seed,
    const float *wt256,
    const float *hex_lat4,
    fl_neural_ddsp_step_fn ddsp_step,
    fl_neural_vis_out_t *vis,
    float *out_mid,
    float *out_side,
    uint32_t n)
{
    if (!vs || !in || !out_mid || n == 0u)
        return;
    if (!vs->inited)
        fl_neural_note_on(vs, in->p, in->note, seed, ddsp_step, vis);

    const int16_t *p = in->p;
    uint32_t model  = (uint32_t)flm_clampi(p[0], 0, (int32_t)FL_NRL_MODEL_N - 1);
    float morph01   = flm_clampf(((float)p[1] + shape_mod) * (1.0f / 127.0f), 0.0f, 1.0f);
    float res01     = (float)flm_clampi(p[2], 0, 127) * (1.0f / 127.0f);
    float noise01   = (float)flm_clampi(p[3], 0, 127) * (1.0f / 127.0f);
    float bright01  = flm_clampf(((float)p[4] + cutoff_mod) * (1.0f / 127.0f), 0.0f, 1.0f);
    float drive01   = (float)flm_clampi(p[5], 0, 127) * (1.0f / 127.0f);
    float hex_mix01 = (float)flm_clampi(p[6], 0, 127) * (1.0f / 127.0f);
    float stereo01  = (float)flm_clampi(p[7], 0, 127) * (1.0f / 127.0f);

    float fs = in->sample_rate > 1000.0f ? in->sample_rate : 44100.0f;
    float inv_fs = 1.0f / fs;
    if (dt <= 0.0f) {
        dt = (in->freq_hz * (in->pitch_mul > 0.0f ? in->pitch_mul : 1.0f)) * inv_fs;
    }
    dt = flm_clampf(dt, 1e-5f, 0.42f);
    env01 = flm_clampf(env01, 0.0f, 1.0f);

    int hex_act = (hex_lat4 != 0);
    vs->lat_ph += 0.45f * ((float)n * inv_fs);
    if (vs->lat_ph >= 1.0f) vs->lat_ph -= 1.0f;
    float local_lat = flm_sin_turns(vs->lat_ph) * 0.5f;
    float hex_eff = hex_mix01 * (hex_act ? hex_lat4[0] : local_lat);
    float morph_eff = flm_clampf(morph01 + 0.35f * hex_eff, 0.0f, 1.0f);
    float pitch_norm = flm_clampf(((float)in->note - 60.0f) * (1.0f / 36.0f), -1.0f, 1.0f);

    float ctrl6[6] = { pitch_norm, morph_eff, res01, bright01, env01, hex_eff };
    float tgt_harm[FL_NEURAL_HARM_N];
    float tgt_noise = 0.0f;

    if (ddsp_step) {
        ddsp_step(model, ctrl6, 0.0f, tgt_harm, &tgt_noise, 0);
    } else {
        fl_neural_c_ddsp_eval(model, ctrl6, tgt_harm, &tgt_noise);
    }

    uint32_t k, i;
    float h_eff[FL_NEURAL_HARM_N];
    float h_energy = 0.0f;
    float res_center = 1.5f + morph_eff * 8.0f;

    for (k = 0u; k < FL_NEURAL_HARM_N; k++) {
        vs->harm_cur[k] += 0.35f * (tgt_harm[k] - vs->harm_cur[k]);
        /* Anti-aliasing rolloff above 0.36 * FS */
        float h_dt = dt * (float)(k + 1u);
        float aa = (h_dt >= 0.46f) ? 0.0f : ((h_dt > 0.34f) ? ((0.46f - h_dt) / 0.12f) : 1.0f);
        float bright_w = 1.0f - (1.0f - bright01) * 0.72f * ((float)k / 15.0f);
        float d_res = (float)(k + 1u) - res_center;
        float res_w = 1.0f + res01 * 0.85f * flm_expf(-0.22f * d_res * d_res);
        float w = vs->harm_cur[k] * aa * bright_w * res_w;
        h_eff[k] = w;
        h_energy += w * w;
    }
    vs->noise_cur += 0.35f * (tgt_noise - vs->noise_cur);

    /* Normalize harmonic bank energy so every model maintains consistent loudness */
    float norm_h = 0.54f / flm_sqrtf(h_energy > 0.08f ? h_energy : 0.08f);
    if (norm_h > 1.10f) norm_h = 1.10f;
    for (k = 0u; k < FL_NEURAL_HARM_N; k++)
        h_eff[k] *= norm_h;

    /* Filtered Noise Exciter ZDF SVF */
    float fc_nz = flm_clampf((180.0f + 5600.0f * bright01) * flm_exp2f(pitch_norm * 1.1f), 90.0f, fs * 0.42f);
    float g_nz = flm_tanf(FLM_PI * fc_nz * inv_fs);
    float k_nz = 1.55f - 1.25f * res01;
    float a1_nz = 1.0f / (1.0f + g_nz * (g_nz + k_nz));
    float a2_nz = g_nz * a1_nz;
    float a3_nz = g_nz * a2_nz;
    float nz_gain = vs->noise_cur * (0.12f + 0.85f * noise01);

    float ph = vs->ph;
    float svf_s1 = vs->svf_s1, svf_s2 = vs->svf_s2;
    float svf_s1_r = vs->svf_s1_r, svf_s2_r = vs->svf_s2_r;
    float dc_x = vs->dc_x, dc_y = vs->dc_y;
    float dc_xs = vs->dc_xs, dc_ys = vs->dc_ys;
    int has_stereo = (stereo01 > 0.01f);
    float drv_gain = 0.90f + 2.20f * drive01;
    float drv_comp = 1.0f / (1.0f + 0.38f * drive01);
    float ctrl_wave[6] = { pitch_norm, morph_eff, drive01, bright01, env01, hex_eff };
    int use_rtneural = (ddsp_step != 0);

    float perc_cm[FL_NRL_PERC_MODES], perc_sm[FL_NRL_PERC_MODES];
    float perc_damp[FL_NRL_PERC_MODES], perc_gain[FL_NRL_PERC_MODES];
    if (model == FL_NRL_DDSP_PERC) {
        static const float PERC_RATIOS[FL_NRL_PERC_MODES] = {
            1.000f, 1.500f, 2.000f, 2.756f, 3.000f, 3.872f,
            4.000f, 5.404f, 5.950f, 6.820f, 7.210f, 8.180f,
            8.920f, 9.760f, 10.65f, 11.42f, 12.31f, 13.18f,
            14.07f, 14.95f, 15.84f, 16.73f, 17.62f, 18.51f
        };
        float inharm = 0.25f + 0.75f * morph_eff;
        float decay_base = 0.9920f + 0.0068f * res01;
        float p_energy = 0.0f;
        for (k = 0u; k < FL_NRL_PERC_MODES; k++) {
            float hk = (float)(k + 1u);
            float ratio = hk * (1.0f - inharm) + PERC_RATIOS[k] * inharm;
            float m_dt = dt * ratio;
            float aa = (m_dt >= 0.45f) ? 0.0f : ((m_dt > 0.33f) ? ((0.45f - m_dt) / 0.12f) : 1.0f);
            uint32_t h_idx = (k * (FL_NEURAL_HARM_N - 1u)) / (FL_NRL_PERC_MODES - 1u);
            float lat_k = hex_act ? hex_lat4[k & 3u] : hex_eff;
            float sparse_w = 0.55f + 0.45f * flm_cosf(FLM_TAU * ((float)k * 0.21f + lat_k * 0.5f));
            float bright_w = 1.0f - (1.0f - bright01) * 0.72f * ((float)k / (float)(FL_NRL_PERC_MODES - 1u));
            float g = vs->harm_cur[h_idx] * aa * sparse_w * bright_w * (1.0f / (1.0f + 0.08f * (float)k));
            float d = flm_clampf(decay_base - (0.0025f * (1.0f - 0.5f * bright01)) * ((float)k / (float)(FL_NRL_PERC_MODES - 1u)),
                                 0.9750f, 0.9990f);
            perc_cm[k] = flm_cosf(FLM_TAU * m_dt);
            perc_sm[k] = flm_sin_turns(m_dt);
            perc_damp[k] = d;
            perc_gain[k] = g;
            p_energy += g * g;
        }
        {
            float inv_p = 1.0f / flm_sqrtf(p_energy > 0.04f ? p_energy : 0.04f);
            for (k = 0u; k < FL_NRL_PERC_MODES; k++) {
                float d = perc_damp[k];
                float bw_scale = flm_sqrtf(1.0f - d * d);
                perc_gain[k] *= inv_p * bw_scale * 3.10f;
            }
        }
    }

    float wt_lp = vs->wt_lp;
    float perc_burst = vs->perc_burst;

    for (i = 0u; i < n; i++) {
        /* Complex-phasor recurrence generates all 16 harmonics with 1 sin + 1 cos */
        float c1 = flm_cosf(FLM_TAU * ph);
        float s1 = flm_sin_turns(ph);
        float c_k = c1;
        float s_k = s1;
        float h_sum = 0.0f;
        float h_side = 0.0f;

        for (k = 0u; k < FL_NEURAL_HARM_N; k++) {
            float term = s_k * h_eff[k];
            h_sum += term;
            if (has_stereo)
                h_side += (k & 1u) ? -term : term;
            float c_next = c_k * c1 - s_k * s1;
            float s_next = s_k * c1 + c_k * s1;
            c_k = c_next;
            s_k = s_next;
        }

        /* ZDF SVF filtered noise exciter (left/mid + decorrelated stereo) */
        float wn = ((int32_t)(fl_neural_rng(&vs->rng) >> 16) - 32768) * (1.0f / 32768.0f);
        float v3 = wn - svf_s2;
        float v1 = a1_nz * svf_s1 + a2_nz * v3;
        float v2 = svf_s2 + a2_nz * svf_s1 + a3_nz * v3;
        svf_s1 = 2.0f * v1 - svf_s1;
        svf_s2 = 2.0f * v2 - svf_s2;
        float svf_band = v1 * 0.72f + v2 * 0.38f;
        float nz_sig = svf_band * nz_gain;

        float osc_l = h_sum;
        float osc_side = h_side;
        float nz_mix_w = 0.48f;

        if (model == FL_NRL_NEUR_WT && wt256) {
            float pos = ph * (float)FL_NEURAL_WT_SIZE;
            uint32_t i1 = ((uint32_t)pos) & (FL_NEURAL_WT_SIZE - 1u);
            float frac = pos - (float)((uint32_t)pos);
            float y0 = wt256[(i1 + FL_NEURAL_WT_SIZE - 1u) & (FL_NEURAL_WT_SIZE - 1u)];
            float y1 = wt256[i1];
            float y2 = wt256[(i1 + 1u) & (FL_NEURAL_WT_SIZE - 1u)];
            float y3 = wt256[(i1 + 2u) & (FL_NEURAL_WT_SIZE - 1u)];
            float f2 = frac * frac;
            float f3 = f2 * frac;
            float wt_s = 0.5f * ((2.0f * y1) + (-y0 + y2) * frac +
                                 (2.0f * y0 - 5.0f * y1 + 4.0f * y2 - y3) * f2 +
                                 (-y0 + 3.0f * y1 - 3.0f * y2 + y3) * f3);
            float aa_lp_a = flm_clampf(1.0f - (dt - 0.025f) * 4.5f, 0.25f, 1.0f);
            wt_lp += aa_lp_a * (wt_s - wt_lp);
            {
                float wt_clean = (dt > 0.025f) ? wt_lp : wt_s;
                float aa_wt = 1.0f - flm_clampf((dt - 0.045f) * 6.5f, 0.0f, 0.85f);
                float wt_share = (0.85f - 0.55f * morph_eff) * aa_wt;
                osc_l = wt_share * (wt_clean * 0.92f) + (1.0f - wt_share) * h_sum;
                if (has_stereo) {
                    uint32_t i1r = (i1 + 64u) & (FL_NEURAL_WT_SIZE - 1u);
                    float wt_r = wt256[i1r];
                    osc_side = wt_share * ((wt_r - wt_clean) * 0.48f) + (1.0f - wt_share) * h_side;
                }
            }
        } else if (model == FL_NRL_DDSP_PERC) {
            float burst_exc = perc_burst * (wn * 0.72f + svf_band * 0.62f) * (0.65f + 0.55f * noise01);
            float sust_exc = (0.58f + 0.52f * env01) * (0.50f + 0.50f * noise01) * svf_band;
            float exc = burst_exc * 0.92f + sust_exc;
            float m_sum = 0.0f;
            float m_side = 0.0f;
            perc_burst *= 0.9945f;
            for (k = 0u; k < FL_NRL_PERC_MODES; k++) {
                float r_old = vs->modal_re[k];
                float i_old = vs->modal_im[k];
                float d = perc_damp[k];
                float r_new = d * (r_old * perc_cm[k] - i_old * perc_sm[k]) + exc * perc_gain[k];
                float i_new = d * (i_old * perc_cm[k] + r_old * perc_sm[k]);
                vs->modal_re[k] = flm_clampf(r_new, -4.0f, 4.0f);
                vs->modal_im[k] = flm_clampf(i_new, -4.0f, 4.0f);
                m_sum += i_new;
                if (has_stereo)
                    m_side += (k & 1u) ? -i_new : i_new;
            }
            osc_l = m_sum;
            osc_side = m_side;
            nz_mix_w = 0.28f;
        }

        ph += dt;
        if (ph >= 1.0f) ph -= flm_floorf(ph);

        float raw_l = osc_l * 0.62f + nz_sig * nz_mix_w;
        float y_shaped;

        if (use_rtneural) {
            float nw = 0.0f;
            ddsp_step(model, ctrl_wave, raw_l * drv_gain, 0, 0, &nw);
            y_shaped = raw_l * (1.0f - 0.85f * drive01) + nw * (0.15f + 0.85f * drive01) * drv_comp;
        } else {
            float cw = fl_neural_c_waveshape(model, raw_l, morph_eff, drive01, hex_eff);
#if !defined(__PI32V2__)
            cw = flm_softclip_adaa2(cw * 1.15f, &vs->adaa_drv_l);
#else
            cw = flm_tanhf(cw * 1.15f);
#endif
            y_shaped = raw_l * (1.0f - 0.85f * drive01) + cw * (0.15f + 0.85f * drive01) * drv_comp;
        }

        float mid_dc = y_shaped - dc_x + 0.9965f * dc_y;
        dc_x = y_shaped; dc_y = mid_dc;
#if !defined(__PI32V2__)
        float y_mid = flm_softclip_adaa2(mid_dc * 1.15f, &vs->adaa_out_l);
#else
        float y_mid = flm_tanhf(mid_dc * 1.15f);
#endif
        out_mid[i] = y_mid;

        if (has_stereo && out_side) {
            float wn_r = ((int32_t)(fl_neural_rng(&vs->rng) >> 16) - 32768) * (1.0f / 32768.0f);
            float v3r = wn_r - svf_s2_r;
            float v1r = a1_nz * svf_s1_r + a2_nz * v3r;
            float v2r = svf_s2_r + a2_nz * svf_s1_r + a3_nz * v3r;
            svf_s1_r = 2.0f * v1r - svf_s1_r;
            svf_s2_r = 2.0f * v2r - svf_s2_r;
            float nz_s = (v1r * 0.72f + v2r * 0.38f - (v1 * 0.72f + v2 * 0.38f)) * 0.5f * nz_gain;
            float side_raw = (osc_side * 0.34f + nz_s * 0.45f) * stereo01;
            float side_dc = side_raw - dc_xs + 0.9965f * dc_ys;
            dc_xs = side_raw; dc_ys = side_dc;
#if !defined(__PI32V2__)
            float y_side = flm_softclip_adaa2(side_dc * 1.15f, &vs->adaa_out_s);
#else
            float y_side = flm_tanhf(side_dc * 1.15f);
#endif
            out_side[i] = y_side;
        } else if (out_side) {
            out_side[i] = 0.0f;
        }
    }

    vs->ph         = ph;
    vs->wt_lp      = fl_neural_flushf(wt_lp);
    vs->perc_burst = fl_neural_flushf(perc_burst);
    if (model == FL_NRL_DDSP_PERC) {
        for (k = 0u; k < FL_NRL_PERC_MODES; k++) {
            vs->modal_re[k] = fl_neural_flushf(vs->modal_re[k]);
            vs->modal_im[k] = fl_neural_flushf(vs->modal_im[k]);
        }
    }
    vs->svf_s1   = fl_neural_flushf(svf_s1);
    vs->svf_s2   = fl_neural_flushf(svf_s2);
    vs->svf_s1_r = fl_neural_flushf(svf_s1_r);
    vs->svf_s2_r = fl_neural_flushf(svf_s2_r);
    vs->dc_x     = fl_neural_flushf(dc_x);
    vs->dc_y     = fl_neural_flushf(dc_y);
    vs->dc_xs    = fl_neural_flushf(dc_xs);
    vs->dc_ys    = fl_neural_flushf(dc_ys);

    if (vis) {
        for (k = 0u; k < FL_NEURAL_HARM_N; k++)
            vis->harm[k] = flm_clampf(vs->harm_cur[k], 0.0f, 1.0f);
        vis->noise_mix = flm_clampf(nz_gain, 0.0f, 1.0f);
        vis->drive01 = drive01;
        vis->morph_eff = morph_eff;
        vis->hex_eff = hex_eff;
        vis->model = (uint8_t)model;
        vis->npu_active = hex_act ? 1u : 0u;
        vis->latent[0] = hex_act ? hex_lat4[0] : (morph_eff * 2.0f - 1.0f);
        vis->latent[1] = hex_act ? hex_lat4[1] : (res01 * 2.0f - 1.0f);
        vis->latent[2] = hex_act ? hex_lat4[2] : (bright01 * 2.0f - 1.0f);
        vis->latent[3] = hex_act ? hex_lat4[3] : (drive01 * 2.0f - 1.0f);
        vis->active = 1u;
    }
}

#ifdef __cplusplus
}
#endif

#endif /* FL_ORIG_NEURAL_KERNEL_H */
