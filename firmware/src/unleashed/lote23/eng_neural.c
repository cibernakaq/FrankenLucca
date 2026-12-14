/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * #67 NEURAL (ENG_NEURAL, ENGI_NEURAL = 67u) — Real-Time Neural DDSP Resonator:
 *   - 8 Calibrated Timbre Models: CELLO BOW, NEUR BRS, MARIMBA, WARM MOOG,
 *     VOCL REED, TABLA SKN, FM MORPH, BIOMECH
 *   - 16-Harmonic anti-aliased DDSP additive bank (complex-phasor recurrence) +
 *     key-tracked ZDF SVF noise exciter
 *   - RTNeural::ModelT DDSP & audio-rate neural waveshaper via ul_v220_neural_hooks
 *     (with clean pure-C11 Chebyshev/ADAA2 fallback when built standalone without mi_dsp)
 *   - Hexagon NPU / LiteRT live latent offset bridge (HEX-MIX)
 *
 * Zero heap allocations, zero libm calls (uses dsp_float.h), NaN/denormal guarded,
 * ENG_MEM <= 34816 B.
 */
#ifndef UNLEASHED_ENG_NEURAL_C
#define UNLEASHED_ENG_NEURAL_C

#include "../dsp_float.h"
#include "../ul_vapro_wdf.h"
#include "../ul_dsp_compat.h"
#include "ul_v220_engines.h"

#define NEURAL_POLY    16u
#define NRL_PERC_MODES 24u

typedef struct {
    float       ph;
    float       lat_ph;
    float       harm_cur[UL_NEURAL_HARM_N];
    float       noise_cur;
    float       svf_s1, svf_s2;
    float       svf_s1_r, svf_s2_r;
    float       dc_x, dc_y;
    float       dc_xs, dc_ys;
    float       wt_lp;
    float       perc_burst;
    float       modal_re[NRL_PERC_MODES];
    float       modal_im[NRL_PERC_MODES];
#if !defined(__PI32V2__)
    fm_adaa2_t  adaa_drv_l;
    fm_adaa2_t  adaa_drv_s;
    fm_adaa2_t  adaa_out_l;
    fm_adaa2_t  adaa_out_s;
#else
    float       adaa_l_x1, adaa_l_F1;
    float       adaa_s_x1, adaa_s_F1;
#endif
    uint32_t    rng;
    uint8_t     model;
    uint8_t     inited;
} neural_vst_t;

typedef struct {
    neural_vst_t v[NEURAL_POLY];
    float        wt_buf[UL_NEURAL_WT_SIZE];
    float        wt_last_morph;
    uint8_t      wt_inited;
    uint8_t      wt_has_ext;
} neural_mem_t;

#ifdef ENG_MEM_FITS
ENG_MEM_FITS("NEURAL", sizeof(neural_mem_t));
#else
_Static_assert(sizeof(neural_mem_t) <= 34816u, "NEURAL state over ENG_MEM_PART");
#endif

static inline float neural_clampf(float x, float lo, float hi)
{
    return x < lo ? lo : (x > hi ? hi : x);
}

static inline float neural_flushf(float x)
{
    if (!(x >= -16.0f && x <= 16.0f))
        return 0.0f;
    return fm_flush(x);
}

static inline uint32_t neural_rng(uint32_t *s)
{
    uint32_t x = *s ? *s : 0x4E455552u;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *s = x;
    return x;
}

/* Pure-C11 DDSP spectral & Chebyshev fallback (used when mi_dsp / RTNeural is not linked) */
static void neural_c_ddsp_eval(uint32_t model, const float *ctrl6, float *out_harm16, float *out_noise)
{
    static const float BASE_PROF[NRL_MODEL_N][16] = {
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
    static const float FORM_C[NRL_MODEL_N] = { 3.2f, 5.0f, 4.0f, 2.5f, 6.2f, 3.8f, 7.4f, 8.5f, 4.4f, 5.6f };
    static const float NZ_B[NRL_MODEL_N]   = { 0.14f, 0.10f, 0.08f, 0.06f, 0.22f, 0.28f, 0.12f, 0.26f, 0.10f, 0.32f };

    uint32_t m = model % NRL_MODEL_N;
    float pitch_n = ctrl6[0];
    float morph01 = ctrl6[1];
    float res01   = ctrl6[2];
    float bright01 = ctrl6[3];
    float env01   = ctrl6[4];
    float hex_lat = ctrl6[5];
    float fc_c = FORM_C[m] + (morph01 - 0.5f) * 4.5f + hex_lat * 2.2f;
    uint32_t k;

    for (k = 0u; k < 16u; k++) {
        float kf = (float)(k + 1u);
        float d = kf - fc_c;
        float form = fm_expf(-0.18f * d * d);
        float tilt = 1.0f - (1.0f - bright01) * 0.65f * ((float)k / 15.0f);
        float pitch_damp = 1.0f - neural_clampf(pitch_n * 0.32f * ((float)k / 15.0f), -0.15f, 0.45f);
        float h = BASE_PROF[m][k] * (0.55f + 0.45f * env01) * tilt * pitch_damp;
        h += res01 * 0.42f * form;
        h += 0.18f * morph01 * (0.5f + 0.5f * fm_sin_turns(kf * 0.16f + hex_lat * 0.5f));
        out_harm16[k] = neural_clampf(h, 0.0f, 1.0f);
    }
    *out_noise = neural_clampf(NZ_B[m] * (0.55f + 0.65f * bright01), 0.02f, 0.85f);
}

static inline float neural_c_waveshape(uint32_t model, float x, float morph01, float drive01, float hex_lat)
{
    static const float ASYM[NRL_MODEL_N] = { 0.22f, 0.12f, 0.04f, 0.18f, 0.34f, 0.26f, 0.08f, 0.28f, 0.14f, 0.16f };
    static const float FOLD[NRL_MODEL_N] = { 0.10f, 0.24f, 0.06f, 0.18f, 0.16f, 0.28f, 0.68f, 0.82f, 0.22f, 0.34f };
    uint32_t m = model % NRL_MODEL_N;
    float g = 1.0f + 2.4f * drive01;
    float bias = ASYM[m] * (0.25f + 0.75f * morph01) + 0.15f * hex_lat;
    float u = x * g;
    float t = fm_tanhf(u + bias) - fm_tanhf(bias);
    float f = FOLD[m] * drive01 * 0.32f * fm_sin_pi(fm_clampf(u, -2.5f, 2.5f));
    return neural_clampf(t + f, -1.25f, 1.25f);
}

static void neural_note_on(track_t *t, voice_t *v)
{
    uint32_t p = (uint32_t)(t - trk) % NPART;
    uint32_t vi = (uint32_t)(v - t->v);
    neural_mem_t *nm = (neural_mem_t *)ENG_MEM(p);
    neural_vst_t *vs;
    uint32_t k;

    if (vi >= NEURAL_POLY)
        return;
    vs = &nm->v[vi];
    memset(vs, 0, sizeof *vs);

    vs->rng = (v->age * 2654435761u) ^ ((p + 1u) * 0x9E3779B9u) ^ ((vi + 1u) * 0x85EBCA6Bu) ^ 0x4E455531u;
    vs->model = (uint8_t)clamp(t->p[P_E0], 0, NRL_MODEL_N - 1);
    vs->ph = 0.0f;
    vs->lat_ph = 0.0f;
    vs->perc_burst = 1.0f;

    /* Seed initial harmonic envelope cleanly so first sample has zero ramp delay */
    float ctrl[6] = {
        neural_clampf(((float)v->note - 60.0f) * (1.0f / 36.0f), -1.0f, 1.0f),
        (float)clamp(t->p[P_E1], 0, 127) * (1.0f / 127.0f),
        (float)clamp(t->p[P_E2], 0, 127) * (1.0f / 127.0f),
        (float)clamp(t->p[P_E4], 0, 127) * (1.0f / 127.0f),
        1.0f,
        0.0f
    };
    if (ul_v220_neural_hooks.ddsp_step) {
        ul_v220_neural_hooks.ddsp_step(vs->model, ctrl, 0.0f, vs->harm_cur, &vs->noise_cur, 0);
    } else {
        neural_c_ddsp_eval(vs->model, ctrl, vs->harm_cur, &vs->noise_cur);
    }

#if !defined(__PI32V2__)
    fm_adaa2_init(&vs->adaa_drv_l);
    fm_adaa2_init(&vs->adaa_drv_s);
    fm_adaa2_init(&vs->adaa_out_l);
    fm_adaa2_init(&vs->adaa_out_s);
#endif
    vs->inited = 1u;

    if (vi == 0u) {
        ul_neural_vis[p].model = vs->model;
        for (k = 0u; k < UL_NEURAL_HARM_N; k++)
            ul_neural_vis[p].harm[k] = vs->harm_cur[k];
        ul_neural_vis[p].noise_mix = vs->noise_cur;
        ul_neural_vis[p].active = 1u;
    }
}

static void neural_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    uint32_t ti = (uint32_t)(t - trk) % NPART;
    uint32_t vi = (uint32_t)(v - t->v);
    neural_mem_t *nm = (neural_mem_t *)ENG_MEM(ti);
    neural_vst_t *vs;
    const int16_t *p = t->p;
    int32_t *vside = ul_voice_side_ptr();

    if (vi >= NEURAL_POLY || n == 0u || n > CTL)
        return;
    vs = &nm->v[vi];
    if (!vs->inited)
        neural_note_on(t, v);

    uint32_t model  = (uint32_t)clamp(p[P_E0], 0, NRL_MODEL_N - 1);
    float morph01   = neural_clampf(((float)p[P_E1] + (m ? (float)(m->shape - (64 << 8)) * (0.5f / 256.0f) : 0.0f)) * (1.0f / 127.0f), 0.0f, 1.0f);
    float res01     = (float)clamp(p[P_E2], 0, 127) * (1.0f / 127.0f);
    float noise01   = (float)clamp(p[P_E3], 0, 127) * (1.0f / 127.0f);
    float bright01  = neural_clampf(((float)p[P_E4] + (m ? (float)(m->cutoff - (64 << 8)) * (0.5f / 256.0f) : 0.0f)) * (1.0f / 127.0f), 0.0f, 1.0f);
    float drive01   = (float)clamp(p[P_E5], 0, 127) * (1.0f / 127.0f);
    float hex_mix01 = (float)clamp(p[P_E6], 0, 127) * (1.0f / 127.0f);
    float stereo01  = (float)clamp(p[P_E7], 0, 127) * (1.0f / 127.0f);

    uint32_t base_inc = (m && m->inc) ? m->inc : 1u;
    float fine_mul = m ? (1.0f + (float)m->fine * (1.0f / 4096.0f)) : 1.0f;
    float dt = neural_clampf((float)base_inc * (1.0f / 4294967296.0f) * fine_mul, 1e-5f, 0.42f);
    float env01 = m ? neural_clampf((float)m->envq15 * (1.0f / 32768.0f), 0.0f, 1.0f) : 0.8f;

    /* Read live Android Hexagon NPU / LiteRT latent offset if active */
    float hex_lat[4] = {0.0f, 0.0f, 0.0f, 0.0f};
    uint32_t hex_act = 0u;
    ul_v220_get_hexagon_latent(ti, hex_lat, &hex_act);

    vs->lat_ph += 0.45f * ((float)n / (float)FS);
    if (vs->lat_ph >= 1.0f) vs->lat_ph -= 1.0f;
    float local_lat = fm_sin_turns(vs->lat_ph) * 0.5f;
    float hex_eff = hex_mix01 * (hex_act ? hex_lat[0] : local_lat);
    float morph_eff = neural_clampf(morph01 + 0.35f * hex_eff, 0.0f, 1.0f);
    float pitch_norm = neural_clampf(((float)v->note - 60.0f) * (1.0f / 36.0f), -1.0f, 1.0f);

    float ctrl6[6] = { pitch_norm, morph_eff, res01, bright01, env01, hex_eff };
    float tgt_harm[UL_NEURAL_HARM_N];
    float tgt_noise = 0.0f;

    if (ul_v220_neural_hooks.ddsp_step) {
        ul_v220_neural_hooks.ddsp_step(model, ctrl6, 0.0f, tgt_harm, &tgt_noise, 0);
    } else {
        neural_c_ddsp_eval(model, ctrl6, tgt_harm, &tgt_noise);
    }

    uint32_t k, i;
    float h_eff[UL_NEURAL_HARM_N];
    float h_energy = 0.0f;
    float res_center = 1.5f + morph_eff * 8.0f;

    for (k = 0u; k < UL_NEURAL_HARM_N; k++) {
        vs->harm_cur[k] += 0.35f * (tgt_harm[k] - vs->harm_cur[k]);
        /* Anti-aliasing rolloff above 0.36 * FS */
        float h_dt = dt * (float)(k + 1u);
        float aa = (h_dt >= 0.46f) ? 0.0f : ((h_dt > 0.34f) ? ((0.46f - h_dt) / 0.12f) : 1.0f);
        float bright_w = 1.0f - (1.0f - bright01) * 0.72f * ((float)k / 15.0f);
        float d_res = (float)(k + 1u) - res_center;
        float res_w = 1.0f + res01 * 0.85f * fm_expf(-0.22f * d_res * d_res);
        float w = vs->harm_cur[k] * aa * bright_w * res_w;
        h_eff[k] = w;
        h_energy += w * w;
    }
    vs->noise_cur += 0.35f * (tgt_noise - vs->noise_cur);

    /* Normalize harmonic bank energy so every model maintains consistent loudness */
    float norm_h = 0.54f / fm_sqrtf(h_energy > 0.08f ? h_energy : 0.08f);
    if (norm_h > 1.10f) norm_h = 1.10f;
    for (k = 0u; k < UL_NEURAL_HARM_N; k++)
        h_eff[k] *= norm_h;

    /* Filtered Noise Exciter ZDF SVF */
    float fc_nz = neural_clampf((180.0f + 5600.0f * bright01) * fm_exp2f(pitch_norm * 1.1f), 90.0f, (float)FS * 0.42f);
    float g_nz = fm_tanf(FM_PI * fc_nz / (float)FS);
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
    int use_rtneural = (ul_v220_neural_hooks.ddsp_step != 0);

    /* Mode-specific block setup for NEUR-WT (8) & DDSP-PERC (9) */
    if (model == NRL_NEUR_WT) {
        uint32_t wt_act = 0u;
        ul_v220_get_wt256(ti, nm->wt_buf, &wt_act);
        if (!wt_act) {
            if (!nm->wt_inited || nm->wt_has_ext || fm_fabsf(morph_eff - nm->wt_last_morph) > 0.015f) {
                float wt32[UL_NEURAL_WT_CTRL_N];
                float s_freq = 1.0f + 3.0f * morph_eff + 1.2f * hex_eff;
                float s_phase = 0.25f + 1.5f * bright01;
                for (k = 0u; k < UL_NEURAL_WT_CTRL_N; k++) {
                    float th = (float)k * (1.0f / (float)UL_NEURAL_WT_CTRL_N);
                    float carrier = fm_sin_turns(th);
                    float siren_mod = fm_sin_turns(th * 2.0f + 0.15f * s_freq * fm_sin_turns(th * 3.0f + s_phase * 0.2f));
                    float harm3 = 0.35f * fm_sin_turns(th * 3.0f + 0.3f * morph_eff);
                    wt32[k] = carrier * (0.65f + 0.35f * morph_eff) + 0.45f * siren_mod + harm3;
                }
                ul_v220_expand_wt32_to_256(wt32, nm->wt_buf);
                nm->wt_last_morph = morph_eff;
                nm->wt_inited = 1u;
                nm->wt_has_ext = 0u;
            }
        } else {
            nm->wt_has_ext = 1u;
            nm->wt_inited = 1u;
        }
    }

    float perc_cm[NRL_PERC_MODES], perc_sm[NRL_PERC_MODES];
    float perc_damp[NRL_PERC_MODES], perc_gain[NRL_PERC_MODES];
    if (model == NRL_DDSP_PERC) {
        static const float PERC_RATIOS[NRL_PERC_MODES] = {
            1.000f, 1.500f, 2.000f, 2.756f, 3.000f, 3.872f,
            4.000f, 5.404f, 5.950f, 6.820f, 7.210f, 8.180f,
            8.920f, 9.760f, 10.65f, 11.42f, 12.31f, 13.18f,
            14.07f, 14.95f, 15.84f, 16.73f, 17.62f, 18.51f
        };
        float inharm = 0.25f + 0.75f * morph_eff;
        float decay_base = 0.9920f + 0.0068f * res01;
        float p_energy = 0.0f;
        for (k = 0u; k < NRL_PERC_MODES; k++) {
            float hk = (float)(k + 1u);
            float ratio = hk * (1.0f - inharm) + PERC_RATIOS[k] * inharm;
            float m_dt = dt * ratio;
            float aa = (m_dt >= 0.45f) ? 0.0f : ((m_dt > 0.33f) ? ((0.45f - m_dt) / 0.12f) : 1.0f);
            uint32_t h_idx = (k * (UL_NEURAL_HARM_N - 1u)) / (NRL_PERC_MODES - 1u);
            float lat_k = hex_act ? hex_lat[k & 3u] : hex_eff;
            float sparse_w = 0.55f + 0.45f * fm_cosf(FM_TWO_PI * ((float)k * 0.21f + lat_k * 0.5f));
            float bright_w = 1.0f - (1.0f - bright01) * 0.72f * ((float)k / (float)(NRL_PERC_MODES - 1u));
            float g = vs->harm_cur[h_idx] * aa * sparse_w * bright_w * (1.0f / (1.0f + 0.08f * (float)k));
            float d = neural_clampf(decay_base - (0.0025f * (1.0f - 0.5f * bright01)) * ((float)k / (float)(NRL_PERC_MODES - 1u)),
                                    0.9750f, 0.9990f);
            perc_cm[k] = fm_cosf(FM_TWO_PI * m_dt);
            perc_sm[k] = fm_sin_turns(m_dt);
            perc_damp[k] = d;
            perc_gain[k] = g;
            p_energy += g * g;
        }
        {
            float inv_p = 1.0f / fm_sqrtf(p_energy > 0.04f ? p_energy : 0.04f);
            for (k = 0u; k < NRL_PERC_MODES; k++) {
                float d = perc_damp[k];
                float bw_scale = fm_sqrtf(1.0f - d * d);
                perc_gain[k] *= inv_p * bw_scale * 3.10f;
            }
        }
    }

    float wt_lp = vs->wt_lp;
    float perc_burst = vs->perc_burst;

    for (i = 0u; i < n; i++) {
        /* Complex-phasor recurrence generates all 16 harmonics with 1 sin + 1 cos */
        float c1 = fm_cosf(FM_TWO_PI * ph);
        float s1 = fm_sin_turns(ph);
        float c_k = c1;
        float s_k = s1;
        float h_sum = 0.0f;
        float h_side = 0.0f;

        for (k = 0u; k < UL_NEURAL_HARM_N; k++) {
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
        float wn = ((int32_t)(neural_rng(&vs->rng) >> 16) - 32768) * (1.0f / 32768.0f);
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

        if (model == NRL_NEUR_WT) {
            float pos = ph * (float)UL_NEURAL_WT_SIZE;
            uint32_t i1 = ((uint32_t)pos) & (UL_NEURAL_WT_SIZE - 1u);
            float frac = pos - (float)((uint32_t)pos);
            float y0 = nm->wt_buf[(i1 + UL_NEURAL_WT_SIZE - 1u) & (UL_NEURAL_WT_SIZE - 1u)];
            float y1 = nm->wt_buf[i1];
            float y2 = nm->wt_buf[(i1 + 1u) & (UL_NEURAL_WT_SIZE - 1u)];
            float y3 = nm->wt_buf[(i1 + 2u) & (UL_NEURAL_WT_SIZE - 1u)];
            float f2 = frac * frac;
            float f3 = f2 * frac;
            float wt_s = 0.5f * ((2.0f * y1) + (-y0 + y2) * frac +
                                 (2.0f * y0 - 5.0f * y1 + 4.0f * y2 - y3) * f2 +
                                 (-y0 + 3.0f * y1 - 3.0f * y2 + y3) * f3);
            float aa_lp_a = neural_clampf(1.0f - (dt - 0.025f) * 4.5f, 0.25f, 1.0f);
            wt_lp += aa_lp_a * (wt_s - wt_lp);
            {
                float wt_clean = (dt > 0.025f) ? wt_lp : wt_s;
                float aa_wt = 1.0f - neural_clampf((dt - 0.045f) * 6.5f, 0.0f, 0.85f);
                float wt_share = (0.85f - 0.55f * morph_eff) * aa_wt;
                osc_l = wt_share * (wt_clean * 0.92f) + (1.0f - wt_share) * h_sum;
                if (has_stereo) {
                    uint32_t i1r = (i1 + 64u) & (UL_NEURAL_WT_SIZE - 1u);
                    float wt_r = nm->wt_buf[i1r];
                    osc_side = wt_share * ((wt_r - wt_clean) * 0.48f) + (1.0f - wt_share) * h_side;
                }
            }
        } else if (model == NRL_DDSP_PERC) {
            float burst_exc = perc_burst * (wn * 0.72f + svf_band * 0.62f) * (0.65f + 0.55f * noise01);
            float sust_exc = (0.58f + 0.52f * env01) * (0.50f + 0.50f * noise01) * svf_band;
            float exc = burst_exc * 0.92f + sust_exc;
            float m_sum = 0.0f;
            float m_side = 0.0f;
            perc_burst *= 0.9945f;
            for (k = 0u; k < NRL_PERC_MODES; k++) {
                float r_old = vs->modal_re[k];
                float i_old = vs->modal_im[k];
                float d = perc_damp[k];
                float r_new = d * (r_old * perc_cm[k] - i_old * perc_sm[k]) + exc * perc_gain[k];
                float i_new = d * (i_old * perc_cm[k] + r_old * perc_sm[k]);
                vs->modal_re[k] = neural_clampf(r_new, -4.0f, 4.0f);
                vs->modal_im[k] = neural_clampf(i_new, -4.0f, 4.0f);
                m_sum += i_new;
                if (has_stereo)
                    m_side += (k & 1u) ? -i_new : i_new;
            }
            osc_l = m_sum;
            osc_side = m_side;
            nz_mix_w = 0.28f;
        }

        ph += dt;
        if (ph >= 1.0f) ph -= fm_floorf(ph);

        float raw_l = osc_l * 0.62f + nz_sig * nz_mix_w;
        float y_shaped;

        if (use_rtneural) {
            float nw = 0.0f;
            ul_v220_neural_hooks.ddsp_step(model, ctrl_wave, raw_l * drv_gain, 0, 0, &nw);
            y_shaped = raw_l * (1.0f - 0.85f * drive01) + nw * (0.15f + 0.85f * drive01) * drv_comp;
        } else {
            float cw = neural_c_waveshape(model, raw_l, morph_eff, drive01, hex_eff);
#if !defined(__PI32V2__)
            cw = fm_tanh_adaa2(cw * 1.15f, &vs->adaa_drv_l);
#else
            cw = fm_tanhf(cw * 1.15f);
#endif
            y_shaped = raw_l * (1.0f - 0.85f * drive01) + cw * (0.15f + 0.85f * drive01) * drv_comp;
        }

        float mid_dc = y_shaped - dc_x + 0.9965f * dc_y;
        dc_x = y_shaped; dc_y = mid_dc;
#if !defined(__PI32V2__)
        float y_mid = fm_tanh_adaa2(mid_dc * 1.15f, &vs->adaa_out_l);
#else
        float y_mid = fm_tanhf(mid_dc * 1.15f);
#endif
        out[i] += voice_amp((int32_t)(y_mid * 36500.0f), m, i);

        if (has_stereo) {
            float wn_r = ((int32_t)(neural_rng(&vs->rng) >> 16) - 32768) * (1.0f / 32768.0f);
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
            float y_side = fm_tanh_adaa2(side_dc * 1.15f, &vs->adaa_out_s);
#else
            float y_side = fm_tanhf(side_dc * 1.15f);
#endif
            vside[i] = voice_amp((int32_t)(y_side * 36500.0f), m, i);
        }
    }

    if (has_stereo)
        ul_voice_side_commit();

    vs->ph         = ph;
    vs->wt_lp      = neural_flushf(wt_lp);
    vs->perc_burst = neural_flushf(perc_burst);
    if (model == NRL_DDSP_PERC) {
        for (k = 0u; k < NRL_PERC_MODES; k++) {
            vs->modal_re[k] = neural_flushf(vs->modal_re[k]);
            vs->modal_im[k] = neural_flushf(vs->modal_im[k]);
        }
    }
    vs->svf_s1   = neural_flushf(svf_s1);
    vs->svf_s2   = neural_flushf(svf_s2);
    vs->svf_s1_r = neural_flushf(svf_s1_r);
    vs->svf_s2_r = neural_flushf(svf_s2_r);
    vs->dc_x     = neural_flushf(dc_x);
    vs->dc_y     = neural_flushf(dc_y);
    vs->dc_xs    = neural_flushf(dc_xs);
    vs->dc_ys    = neural_flushf(dc_ys);

    if (vi == 0u) {
        ul_neural_vis_t *nv = &ul_neural_vis[ti];
        for (k = 0u; k < UL_NEURAL_HARM_N; k++)
            nv->harm[k] = neural_clampf(vs->harm_cur[k], 0.0f, 1.0f);
        nv->noise_mix = neural_clampf(nz_gain, 0.0f, 1.0f);
        nv->drive01 = drive01;
        nv->model = (uint8_t)model;
        nv->npu_active = hex_act ? 1u : 0u;
        nv->latent[0] = hex_act ? hex_lat[0] : (morph_eff * 2.0f - 1.0f);
        nv->latent[1] = hex_act ? hex_lat[1] : (res01 * 2.0f - 1.0f);
        nv->latent[2] = hex_act ? hex_lat[2] : (bright01 * 2.0f - 1.0f);
        nv->latent[3] = hex_act ? hex_lat[3] : (drive01 * 2.0f - 1.0f);
        nv->active = 1u;

        if (ul_v220_neural_hooks.eval_curve) {
            ul_v220_neural_hooks.eval_curve(model, morph_eff, drive01, nv->latent, nv->curve);
        } else {
            for (k = 0u; k < UL_NEURAL_CURVE_N; k++) {
                float xi = -1.0f + 2.0f * (float)k / (float)(UL_NEURAL_CURVE_N - 1u);
                nv->curve[k] = neural_c_waveshape(model, xi, morph_eff, drive01, hex_eff);
            }
        }
    }
}

/* 24 Curated, Level-Matched Factory Presets (ZERO "INIT"):
 * {MODEL, MORPH, RESO, NOISE, BRIGHT, DRIVE, HEX-MIX, STEREO}, {A,D,S,R}, fenv, mono, FX, PAT */
static const preset_t NEURAL_PRESETS[N_NEURAL_PRESETS] = {
    { "CELLO BOW",    { NRL_CELLO,    42,  48,  26,  76,  28,  34,  48 }, { 26, 92, 118, 66 }, 14, 0, FX(0, 30, 24, 66), PAT(5)  },
    { "NEURAL BRASS", { NRL_BRASS,    56,  54,  18,  88,  46,  28,  42 }, {  8, 86, 114, 48 }, 22, 0, FX(4, 22, 20, 52), PAT(4)  },
    { "GLASS MARIMBA", { NRL_MARIMBA,  34,  62,  14,  96,  16,  22,  58 }, {  0, 78,  34, 56 }, 18, 0, FX(0, 24, 34, 62), PAT(7)  },
    { "WARM MOOG",    { NRL_MOOG,     48,  68,  10,  72,  58,  24,  28 }, {  0, 76, 108, 32 }, 28, 1, FX(6, 14, 16, 28), PAT(2)  },
    { "VOCAL REED",   { NRL_REED,     64,  58,  38,  82,  36,  44,  52 }, { 14, 88, 112, 58 }, 16, 0, FX(0, 32, 28, 64), PAT(5)  },
    { "TABLA SKIN",   { NRL_TABLA,    52,  66,  48,  86,  42,  30,  36 }, {  0, 70,  28, 40 }, 24, 0, FX(2, 16, 26, 48), PAT(12) },
    { "FM MORPH",     { NRL_FM_MORPH, 74,  52,  16,  98,  52,  68,  66 }, {  2, 84,  88, 54 }, 22, 0, FX(0, 34, 32, 64), PAT(3)  },
    { "BIOMECH",      { NRL_BIOMECH,  82,  76,  44,  94,  78,  64,  72 }, {  0, 78,  96, 42 }, 30, 1, FX(8, 24, 28, 52), PAT(1)  },

    { "HEX CELLO",    { NRL_CELLO,    68,  56,  32,  84,  34,  96,  64 }, { 32, 94, 120, 74 }, 14, 0, FX(0, 38, 30, 72), PAT(5)  },
    { "BRASS SWELL",  { NRL_BRASS,    44,  48,  22,  78,  38,  52,  54 }, { 34, 92, 118, 68 }, 18, 0, FX(0, 34, 26, 66), PAT(5)  },
    { "CRYSTAL BAR",  { NRL_MARIMBA,  62,  74,  18, 112,  12,  48,  74 }, {  0, 88,  46, 72 }, 16, 0, FX(0, 30, 40, 74), PAT(7)  },
    { "ACID NEURAL",  { NRL_MOOG,     78,  84,  14,  86,  86,  36,  24 }, {  0, 68,  84, 26 }, 38, 1, FX(8, 10, 20, 26), PAT(1)  },
    { "CHOIR REED",   { NRL_REED,     48,  64,  42,  76,  24,  74,  84 }, { 38, 96, 120, 82 }, 12, 0, FX(0, 44, 36, 78), PAT(5)  },
    { "PERC TABLA",   { NRL_TABLA,    38,  58,  62,  92,  48,  20,  44 }, {  0, 64,   0, 34 }, 26, 1, FX(4, 12, 22, 42), PAT(12) },
    { "BELL MORPH",   { NRL_FM_MORPH, 46,  66,  12, 104,  32,  82,  78 }, {  0, 92,  54, 76 }, 18, 0, FX(0, 32, 42, 74), PAT(7)  },
    { "CYBER LEAD",   { NRL_BIOMECH,  64,  72,  28,  98,  84,  58,  48 }, {  0, 76, 108, 34 }, 32, 1, FX(8, 18, 24, 40), PAT(4)  },

    { "SILK PAD",     { NRL_CELLO,    54,  44,  34,  72,  18,  76,  88 }, { 46, 96, 122, 88 }, 12, 0, FX(0, 46, 38, 82), PAT(5)  },
    { "SUB ANALOG",   { NRL_MOOG,     28,  52,   8,  56,  64,  18,  16 }, {  0, 74, 114, 28 }, 28, 1, FX(6,  8,  0, 16), PAT(2)  },
    { "BREATHY FLUTE",  { NRL_REED,     32,  42,  68,  84,  14,  46,  52 }, { 16, 88, 112, 62 }, 14, 0, FX(0, 26, 30, 66), PAT(4)  },
    { "RESONANT PLUCK",   { NRL_MARIMBA,  72,  82,  22,  92,  36,  40,  46 }, {  0, 72,  38, 44 }, 24, 0, FX(0, 22, 30, 52), PAT(3)  },
    { "METAL VOX",    { NRL_FM_MORPH, 92,  76,  24,  96,  62,  72,  68 }, { 10, 86, 104, 58 }, 20, 0, FX(4, 30, 32, 62), PAT(6)  },
    { "WARM STRINGS",    { NRL_CELLO,    36,  38,  20,  68,  22,  58,  76 }, { 34, 94, 118, 76 }, 12, 0, FX(0, 42, 28, 70), PAT(5)  },
    { "LATENT BASS",  { NRL_BIOMECH,   48,  62,  18,  70,  72,  92,  28 }, {  0, 72, 110, 28 }, 30, 1, FX(8, 12, 14, 24), PAT(2)  },
    { "NEURAL DRONE",   { NRL_BRASS,     86,  74,  36,  74,  54,  88,  86 }, { 48, 98, 122, 92 }, 16, 0, FX(2, 44, 42, 84), PAT(5)  },

    { "SIREN WT",     { NRL_NEUR_WT,   46,  52,  16,  88,  34,  62,  58 }, {  4, 86, 108, 56 }, 20, 0, FX(0, 32, 28, 64), PAT(3)  },
    { "HEX WT PAD",   { NRL_NEUR_WT,   64,  48,  22,  76,  24,  84,  82 }, { 38, 94, 120, 78 }, 14, 0, FX(0, 42, 36, 76), PAT(5)  },
    { "DDSP MALLET",  { NRL_DDSP_PERC, 42,  68,  44,  92,  28,  48,  54 }, {  0, 78,  46, 52 }, 22, 0, FX(0, 24, 30, 58), PAT(7)  },
    { "MODAL BELL",   { NRL_DDSP_PERC, 76,  82,  26,  98,  22,  66,  74 }, {  0, 92,  68, 76 }, 18, 0, FX(0, 30, 38, 70), PAT(7)  },
};

static const engine_t ENG_NEURAL = {
    .name       = "NEURAL",
    .page_title = { "NEURAL", "DDSP-NPU" },
    .edit = {
        { "MODEL",   F_ENUM,   0, NRL_MODEL_N - 1,  0, N_NEURAL_MODEL, 0 },
        { "MORPH",   F_PCT,    0, 127,             48, 0,              0 },
        { "RESO",    F_PCT,    0, 127,             52, 0,              0 },
        { "NOISE",   F_PCT,    0, 127,             24, 0,              0 },
        { "BRIGHT",  F_CUTOFF, 0, 127,             84, 0,              0 },
        { "DRIVE",   F_PCT,    0, 127,             36, 0,              0 },
        { "HEX-MIX", F_PCT,    0, 127,             40, 0,              0 },
        { "STEREO",  F_PCT,    0, 127,             42, 0,              0 },
    },
    .presets  = NEURAL_PRESETS,
    .npresets = NELEM(NEURAL_PRESETS),
    .knob     = { P_E1, P_E4, P_E5, P_E6 },
    .poly     = NEURAL_POLY,
    .mem      = (uint16_t)sizeof(neural_mem_t),
    .keep     = 0u,
    .note_on  = neural_note_on,
    .render   = neural_render,
};

#endif /* UNLEASHED_ENG_NEURAL_C */
