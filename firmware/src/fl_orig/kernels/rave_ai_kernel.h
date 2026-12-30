/* SPDX-License-Identifier: MPL-2.0 OR GPL-3.0-only */
/* FL-Provenance: ORIGINAL_SOLO_AUTHORED */
/* Pure C11 multi-instance kernel: #84 RAVE-AI
 * Neural Latent-Space Timbre Synthesizer (8-D latent MLP + 16H/64H complex phasors + 4-band SVF).
 * Zero dependency on core.h, dsp_float.h, or any GPL shell; zero static globals. */
#ifndef FL_ORIG_RAVE_AI_KERNEL_H
#define FL_ORIG_RAVE_AI_KERNEL_H

#include "../fl_orig_dsp.h"

#ifdef __cplusplus
extern "C" {
#endif

#define FL_RAVE_MODELS      12u
#define FL_RAVE_LATENT_DIM  8u
#define FL_RAVE_MLP_IN      10u
#define FL_RAVE_MLP_HID     12u
#define FL_RAVE_HARMONICS   16u
#define FL_RAVE_NOISE_BANDS 4u

enum {
    FL_RAVE_VIOLIN = 0,
    FL_RAVE_TENOR,
    FL_RAVE_GLASS,
    FL_RAVE_TAKO,
    FL_RAVE_SYNTH,
    FL_RAVE_GUITAR,
    FL_RAVE_BRASS,
    FL_RAVE_CHOIR,
    FL_RAVE_ABYSS_H2O,
    FL_RAVE_SCRAP_MTL,
    FL_RAVE_CHITIN,
    FL_RAVE_ELDRITCH
};

static const float FL_RAVE_MODEL_Z[FL_RAVE_MODELS][FL_RAVE_LATENT_DIM] = {
    {  0.65f,  0.85f,  0.45f, -0.30f,  0.55f,  0.40f, -0.45f,  0.35f },
    {  0.25f, -0.80f,  0.70f, -0.40f,  0.65f, -0.55f,  0.15f, -0.15f },
    {  0.90f,  0.20f, -0.25f,  1.25f, -0.55f,  0.75f,  0.60f,  0.80f },
    { -0.55f, -0.35f, -0.85f,  0.85f,  1.05f, -0.70f,  1.25f, -0.60f },
    {  0.80f,  1.05f, -0.15f, -0.60f, -0.80f,  0.15f,  0.30f,  0.50f },
    {  0.10f,  0.40f, -0.35f, -0.20f,  0.25f, -0.95f,  0.85f,  0.15f },
    {  0.75f,  0.95f,  0.35f, -0.45f,  0.20f,  0.55f,  0.45f, -0.25f },
    { -0.10f,  0.15f,  1.20f,  0.10f,  0.50f,  0.25f, -0.70f,  1.10f },
    { -0.90f, -0.45f, -0.95f,  0.55f,  0.65f,  0.75f, -0.70f,  1.35f },
    {  1.15f, -0.55f,  0.45f,  1.45f,  1.10f, -1.05f,  1.05f, -0.75f },
    {  0.95f, -0.90f,  0.65f,  0.95f,  1.35f,  1.15f,  1.45f, -0.95f },
    { -0.45f, -0.75f,  1.35f,  0.65f,  0.75f, -0.85f, -0.35f,  1.15f },
};

static const float FL_RAVE_V2_H_BIAS[4][FL_RAVE_HARMONICS] = {
    {  0.85f,  0.45f, -0.15f, -0.55f, -0.85f, -1.05f, -1.20f, -1.30f, -1.35f, -1.40f, -1.45f, -1.50f, -1.55f, -1.60f, -1.65f, -1.70f },
    { -0.10f, -0.45f,  0.55f, -0.35f,  0.70f, -0.25f,  0.85f, -0.20f,  0.90f,  0.10f,  0.85f,  0.15f,  0.75f,  0.20f,  0.65f,  0.15f },
    { -0.25f, -0.55f,  0.20f,  0.45f, -0.40f,  0.65f,  0.75f, -0.35f,  0.80f,  0.85f, -0.30f,  0.75f,  0.70f, -0.25f,  0.60f,  0.55f },
    {  0.60f,  0.25f,  0.75f, -0.20f,  0.55f, -0.45f,  0.30f, -0.60f, -0.40f, -0.75f, -0.65f, -0.85f, -0.90f, -1.00f, -1.05f, -1.10f },
};

static const float FL_RAVE_V2_N_BIAS[4][FL_RAVE_NOISE_BANDS] = {
    {  0.95f,  0.25f, -0.65f, -0.95f },
    { -0.35f,  0.35f,  0.90f,  0.80f },
    { -0.50f,  0.15f,  0.95f,  1.15f },
    {  0.75f,  0.85f,  0.15f,  0.25f },
};

static const float FL_RAVE_W1[FL_RAVE_MLP_HID][FL_RAVE_MLP_IN] = {
    {  0.75f,  0.20f, -0.15f,  0.10f,  0.00f,  0.05f,  0.25f, -0.20f, -0.25f,  0.35f },
    { -0.20f,  0.88f,  0.10f, -0.10f,  0.00f,  0.15f,  0.10f,  0.00f, -0.10f,  0.20f },
    {  0.15f, -0.82f,  0.20f,  0.15f,  0.05f, -0.10f,  0.10f,  0.10f,  0.00f,  0.15f },
    {  0.10f,  0.05f,  0.92f, -0.10f,  0.15f,  0.20f, -0.15f,  0.25f, -0.15f,  0.10f },
    {  0.45f, -0.10f,  0.35f,  0.72f, -0.10f,  0.30f,  0.20f,  0.15f, -0.20f,  0.30f },
    { -0.40f,  0.10f, -0.35f,  0.15f,  0.10f, -0.25f, -0.10f,  0.78f,  0.15f, -0.10f },
    {  0.05f,  0.15f,  0.10f, -0.15f,  0.10f,  0.90f,  0.20f,  0.00f,  0.05f,  0.15f },
    { -0.25f,  0.00f, -0.20f,  0.25f,  0.88f, -0.15f,  0.45f, -0.20f, -0.05f,  0.35f },
    {  0.35f, -0.10f,  0.40f,  0.15f,  0.85f,  0.15f,  0.20f,  0.30f,  0.10f,  0.30f },
    {  0.20f,  0.15f,  0.05f,  0.85f, -0.10f,  0.20f,  0.30f,  0.45f,  0.05f,  0.15f },
    {  0.55f,  0.45f, -0.25f, -0.20f, -0.10f,  0.10f,  0.65f, -0.10f, -0.20f,  0.45f },
    { -0.15f,  0.20f,  0.65f,  0.30f,  0.15f, -0.35f, -0.40f,  0.65f, -0.10f,  0.10f },
};

static const float FL_RAVE_B1[FL_RAVE_MLP_HID] = {
    -0.10f,  0.05f,  0.10f,  0.00f, -0.20f,  0.25f,  0.00f, -0.15f, -0.20f, -0.15f, -0.10f,  0.05f
};

static const float FL_RAVE_W2_H[FL_RAVE_HARMONICS][FL_RAVE_MLP_HID] = {
    { -0.15f,  0.05f,  0.20f, -0.10f, -0.15f,  0.75f,  0.10f, -0.10f, -0.05f,  0.00f, -0.10f,  0.30f },
    {  0.25f,  0.72f, -0.45f,  0.15f, -0.10f,  0.45f,  0.25f,  0.05f,  0.00f,  0.00f,  0.25f,  0.35f },
    {  0.35f,  0.15f,  0.70f,  0.35f,  0.15f,  0.15f, -0.35f,  0.00f,  0.05f,  0.05f,  0.35f,  0.40f },
    {  0.45f,  0.68f, -0.50f,  0.45f,  0.25f, -0.10f, -0.20f,  0.00f,  0.05f,  0.15f,  0.40f,  0.25f },
    {  0.55f,  0.20f,  0.62f,  0.55f,  0.35f, -0.20f,  0.30f,  0.00f,  0.10f,  0.15f,  0.45f,  0.20f },
    {  0.62f,  0.65f, -0.45f,  0.40f,  0.42f, -0.25f,  0.25f,  0.00f,  0.10f,  0.20f,  0.42f,  0.10f },
    {  0.68f,  0.15f,  0.58f,  0.25f,  0.52f, -0.30f, -0.30f,  0.05f,  0.15f,  0.25f,  0.40f,  0.05f },
    {  0.72f,  0.60f, -0.40f,  0.15f,  0.60f, -0.35f, -0.20f,  0.05f,  0.15f,  0.30f,  0.38f, -0.05f },
    {  0.75f,  0.15f,  0.52f,  0.10f,  0.65f, -0.35f,  0.25f,  0.05f,  0.18f,  0.32f,  0.35f, -0.10f },
    {  0.78f,  0.55f, -0.35f,  0.05f,  0.70f, -0.40f,  0.20f,  0.05f,  0.18f,  0.35f,  0.32f, -0.15f },
    {  0.80f,  0.10f,  0.48f,  0.00f,  0.74f, -0.40f, -0.25f,  0.05f,  0.20f,  0.38f,  0.30f, -0.15f },
    {  0.82f,  0.50f, -0.32f, -0.05f,  0.76f, -0.42f, -0.15f,  0.05f,  0.20f,  0.40f,  0.28f, -0.20f },
    {  0.84f,  0.10f,  0.42f, -0.08f,  0.78f, -0.45f,  0.20f,  0.05f,  0.22f,  0.42f,  0.25f, -0.20f },
    {  0.85f,  0.46f, -0.28f, -0.10f,  0.80f, -0.45f,  0.15f,  0.05f,  0.22f,  0.44f,  0.22f, -0.22f },
    {  0.86f,  0.08f,  0.36f, -0.12f,  0.82f, -0.48f, -0.20f,  0.05f,  0.24f,  0.45f,  0.20f, -0.25f },
    {  0.88f,  0.42f, -0.24f, -0.15f,  0.84f, -0.48f, -0.15f,  0.05f,  0.25f,  0.46f,  0.18f, -0.25f },
};

static const float FL_RAVE_B2_H[FL_RAVE_HARMONICS] = {
     0.95f,  0.35f,  0.15f, -0.10f, -0.25f, -0.40f, -0.52f, -0.64f,
    -0.74f, -0.84f, -0.92f, -1.00f, -1.08f, -1.14f, -1.20f, -1.26f
};

static const float FL_RAVE_W2_N[FL_RAVE_NOISE_BANDS][FL_RAVE_MLP_HID] = {
    { -0.25f,  0.00f,  0.05f, -0.20f, -0.15f,  0.35f, -0.20f,  0.90f,  0.10f,  0.10f,  0.35f, -0.10f },
    {  0.10f,  0.05f,  0.15f,  0.45f,  0.05f,  0.10f, -0.25f,  0.75f,  0.35f,  0.15f,  0.20f,  0.25f },
    {  0.35f,  0.00f,  0.10f,  0.65f,  0.25f, -0.20f,  0.15f,  0.25f,  0.85f,  0.20f,  0.10f,  0.30f },
    {  0.55f, -0.05f,  0.05f,  0.25f,  0.55f, -0.35f,  0.10f, -0.10f,  0.95f,  0.40f,  0.25f,  0.15f },
};

static const float FL_RAVE_B2_N[FL_RAVE_NOISE_BANDS] = { -0.45f, -0.35f, -0.30f, -0.40f };

typedef struct {
    float            ph, ph_inh, imp_env, lfo_ph;
    float            z_jit[FL_RAVE_LATENT_DIM];
    float            hw_cur[FL_RAVE_HARMONICS];
    float            nw_cur[FL_RAVE_NOISE_BANDS];
    float            noise_s1[FL_RAVE_NOISE_BANDS];
    float            noise_s2[FL_RAVE_NOISE_BANDS];
    float            ap1, ap2;
    float            dc_xl, dc_yl, dc_xr, dc_yr;
    flm_tpt_smooth_t sm_lx, sm_ly, sm_harm, sm_noise, sm_fmt;
    flm_adaa2_t      adaa2_l, adaa2_r;
    uint32_t         rng;
    float            vel01, atk_burst;
    uint8_t          inited, rsv[3];
} fl_rave_voice_t;

typedef struct {
    const float *ext_latent8;      /* optional external 8-D latent vector (NULL = use archetype) */
    const float *ext_harm64;       /* optional external 64-harmonic spectral weights */
    const float *ext_noise16;      /* optional external 16-band noise weights */
    float        ext_disp64;
    float        sc_rms, sc_zcr, sc_flux, sc_lfo_ph;
    uint8_t      has_ext_latent;
    uint8_t      has_ext_64h;
} fl_rave_ext_in_t;

static inline float fl_rv_flushf(float x) { return (!(x >= -16.0f && x <= 16.0f)) ? 0.0f : flm_flush(x); }

static inline float fl_rv_wrap01(float x)
{
    x -= flm_floorf(x);
    if (x < 0.0f) x += 1.0f;
    if (x >= 1.0f) x -= 1.0f;
    return x;
}

static inline float fl_rv_rand_bi(uint32_t *rng)
{
    uint32_t s = *rng;
    if (s == 0u) s = 0x9E3779B9u;
    s ^= s << 13; s ^= s >> 17; s ^= s << 5;
    *rng = s;
    return ((float)(int32_t)(s >> 8) * (1.0f / 8388608.0f)) - 1.0f;
}

static inline void fl_rave_note_on(fl_rave_voice_t *vs, const int16_t p[8], uint32_t vi, uint8_t vel, uint32_t seed)
{
    float vel01 = flm_clampf((float)vel * (1.0f / 127.0f), 0.10f, 1.0f);
    uint32_t k;
    if (!vs->inited) {
        memset(vs, 0, sizeof *vs);
        vs->inited = 1u;
        flm_adaa2_init(&vs->adaa2_l);
        flm_adaa2_init(&vs->adaa2_r);
        flm_tpt_smooth_snap(&vs->sm_lx,    (float)flm_clampi(p[1], -64, 63) * (1.0f / 63.0f));
        flm_tpt_smooth_snap(&vs->sm_ly,    (float)flm_clampi(p[2], -64, 63) * (1.0f / 63.0f));
        flm_tpt_smooth_snap(&vs->sm_harm,  (float)flm_clampi(p[4], 0, 127)  * (1.0f / 127.0f));
        flm_tpt_smooth_snap(&vs->sm_noise, (float)flm_clampi(p[5], 0, 127)  * (1.0f / 127.0f));
        flm_tpt_smooth_snap(&vs->sm_fmt,   (float)flm_clampi(p[6], -64, 63) * (1.0f / 63.0f));
        vs->hw_cur[0] = 0.70f;
    }
    vs->ph = fl_rv_wrap01((float)(vi & 7u) * 0.125f);
    vs->ph_inh = fl_rv_wrap01((float)(vi & 7u) * 0.19f);
    vs->lfo_ph = fl_rv_wrap01((float)(vi & 3u) * 0.25f);
    vs->rng = seed ? seed : 0x13572468u;
    for (k = 0u; k < FL_RAVE_LATENT_DIM; k++) vs->z_jit[k] *= 0.25f;
    vs->vel01 = vel01;
    vs->atk_burst = 0.65f + 0.35f * vel01;
    vs->imp_env = ((uint32_t)flm_clampi(p[0], 0, (int32_t)FL_RAVE_MODELS - 1) == FL_RAVE_CHITIN) ? (0.75f + 0.25f * vel01) : 0.0f;
}

static inline void fl_rave_render_f32(
    fl_rave_voice_t *vs,
    const fl_orig_voice_in_t *in,
    const fl_rave_ext_in_t *ext,
    uint32_t vi,
    float dt_1x,
    float cut_mod,
    float shape_mod,
    float env_01,
    float amp0,
    float amp1,
    float vfs_scale,
    float poly_comp,
    int is_mono,
    float *out_l,
    float *out_r,
    uint32_t n)
{
    if (!vs || !in || !out_l || !out_r || n == 0u) return;
    if (!vs->inited) fl_rave_note_on(vs, in->p, vi, (uint8_t)in->vel_raw, 0x13572468u ^ vi);

    const int16_t *p = in->p;
    float fs = in->sample_rate > 1000.0f ? in->sample_rate : 44100.0f;
    float inv_fs = 1.0f / fs;

    uint32_t model  = (uint32_t)flm_clampi(p[0], 0, (int32_t)FL_RAVE_MODELS - 1);
    float lx_tgt    = flm_clampf((float)flm_clampi(p[1], -64, 63) * (1.0f / 63.0f) + shape_mod * 0.5f, -1.0f, 1.0f);
    float ly_tgt    = flm_clampf((float)flm_clampi(p[2], -64, 63) * (1.0f / 63.0f), -1.0f, 1.0f);
    float diff_01   = flm_clampf((float)flm_clampi(p[3], 0, 127)  * (1.0f / 127.0f), 0.0f, 1.0f);
    float harm_tgt  = flm_clampf((float)flm_clampi(p[4], 0, 127)  * (1.0f / 127.0f), 0.0f, 1.0f);
    float noise_tgt = flm_clampf((float)flm_clampi(p[5], 0, 127)  * (1.0f / 127.0f), 0.0f, 1.0f);
    float fmt_tgt   = flm_clampf((float)flm_clampi(p[6], -64, 63) * (1.0f / 63.0f) + cut_mod, -1.0f, 1.0f);
    float stereo01  = flm_clampf((float)flm_clampi(p[7], 0, 127)  * (1.0f / 127.0f), 0.0f, 1.0f);

    dt_1x = flm_clampf(dt_1x, 1e-5f, 0.42f);
    float f0_hz = dt_1x * fs;

    float g_sm = flm_tpt_smooth_G(85.0f, fs);
    float lx_cur    = flm_clampf(flm_tpt_smooth_step(&vs->sm_lx,    lx_tgt,    g_sm), -1.0f, 1.0f);
    float ly_cur    = flm_clampf(flm_tpt_smooth_step(&vs->sm_ly,    ly_tgt,    g_sm), -1.0f, 1.0f);
    float harm_cur  = flm_clampf(flm_tpt_smooth_step(&vs->sm_harm,  harm_tgt,  g_sm),  0.0f, 1.0f);
    float noise_cur = flm_clampf(flm_tpt_smooth_step(&vs->sm_noise, noise_tgt, g_sm),  0.0f, 1.0f);
    float fmt_cur   = flm_clampf(flm_tpt_smooth_step(&vs->sm_fmt,   fmt_tgt,   g_sm), -1.0f, 1.0f);

    float sc_rms = ext ? ext->sc_rms : 0.0f;
    float sc_zcr = ext ? ext->sc_zcr : 0.0f;
    float sc_flux = ext ? ext->sc_flux : 0.0f;
    float sc_lfo_ph = ext ? ext->sc_lfo_ph : 0.0f;

    vs->lfo_ph = fl_rv_wrap01(vs->lfo_ph + (float)n * inv_fs * 0.42f);
    float lfo_s = flm_sin_turns(fl_rv_wrap01(vs->lfo_ph + sc_lfo_ph * 0.5f));
    float lfo_c = flm_sin_turns(fl_rv_wrap01(vs->lfo_ph + sc_lfo_ph * 0.5f + 0.25f));

    uint32_t j, k;
    float jit_step = diff_01 * diff_01 * 0.14f;
    for (j = 0u; j < FL_RAVE_LATENT_DIM; j++) {
        vs->z_jit[j] = flm_clampf(vs->z_jit[j] * 0.96f + fl_rv_rand_bi(&vs->rng) * jit_step, -0.65f, 0.65f);
    }

    float z_vec[FL_RAVE_LATENT_DIM];
    float v2_w[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
    if (ext && ext->has_ext_latent && ext->ext_latent8) {
        for (j = 0u; j < FL_RAVE_LATENT_DIM; j++) {
            float xy_off = (j < 4u) ? (lx_cur * 0.45f) : (ly_cur * 0.45f);
            z_vec[j] = flm_clampf(ext->ext_latent8[j] + xy_off + vs->z_jit[j], -3.0f, 3.0f);
        }
    } else {
        uint32_t m_nb = (lx_cur >= 0.0f) ? ((model + 1u) % FL_RAVE_MODELS) : ((model + FL_RAVE_MODELS - 1u) % FL_RAVE_MODELS);
        float lx_a = flm_fabsf(lx_cur);
        if (model >= 8u) v2_w[model - 8u] += (1.0f - lx_a);
        if (m_nb >= 8u) v2_w[m_nb - 8u] += lx_a;
        for (j = 0u; j < FL_RAVE_LATENT_DIM; j++) {
            float z_base = FL_RAVE_MODEL_Z[model][j] + lx_a * (FL_RAVE_MODEL_Z[m_nb][j] - FL_RAVE_MODEL_Z[model][j]);
            float y_axis = 0.0f;
            if (j == 0u) y_axis =  0.55f * ly_cur;
            if (j == 2u) y_axis =  0.85f * ly_cur;
            if (j == 3u) y_axis =  0.75f * ly_cur;
            if (j == 4u) y_axis =  0.40f * ly_cur;
            if (j == 7u) y_axis = -0.50f * ly_cur;
            z_vec[j] = flm_clampf(z_base + y_axis + vs->z_jit[j], -3.0f, 3.0f);
        }
    }

    float sc_env = 0.0f, xfer = 0.0f;
    if (sc_rms > 0.008f) {
        sc_env = flm_clampf((sc_rms - 0.008f) * 3.2f, 0.0f, 1.0f);
        float xfer_boost = (p[3] >= 40 || model >= 8u) ? 1.35f : 0.78f;
        xfer = flm_clampf(sc_env * (0.45f + 0.65f * diff_01) * xfer_boost, 0.0f, 1.35f);
        z_vec[0] = flm_clampf(z_vec[0] + xfer * (sc_zcr * 2.2f - 0.55f), -3.0f, 3.0f);
        z_vec[1] = flm_clampf(z_vec[1] + xfer * ((sc_zcr - 0.25f) * 1.1f), -3.0f, 3.0f);
        z_vec[2] = flm_clampf(z_vec[2] + xfer * ((sc_zcr - 0.18f) * 1.65f + sc_flux * 0.45f), -3.0f, 3.0f);
        z_vec[3] = flm_clampf(z_vec[3] + xfer * (sc_flux * 1.25f), -3.0f, 3.0f);
        z_vec[4] = flm_clampf(z_vec[4] + xfer * (sc_flux * 1.40f + sc_zcr * 0.65f), -3.0f, 3.0f);
        z_vec[5] = flm_clampf(z_vec[5] + xfer * ((0.35f - sc_zcr) * 0.85f), -3.0f, 3.0f);
        z_vec[6] = flm_clampf(z_vec[6] + xfer * (sc_flux * 1.35f), -3.0f, 3.0f);
        z_vec[7] = flm_clampf(z_vec[7] + xfer * (sc_env * 0.90f - sc_zcr * 0.55f), -3.0f, 3.0f);
    }

    float abyss_w = v2_w[0], metal_w = v2_w[1], chitin_w = v2_w[2], eld_w = v2_w[3];

    float x_in[FL_RAVE_MLP_IN];
    for (j = 0u; j < FL_RAVE_LATENT_DIM; j++) x_in[j] = z_vec[j];
    x_in[8] = flm_clampf(((float)in->note - 60.0f) * (1.0f / 36.0f), -1.0f, 1.0f);
    x_in[9] = (vs->vel01 * 2.0f - 1.0f) * (0.65f + 0.35f * env_01);

    float h_hid[FL_RAVE_MLP_HID];
    for (j = 0u; j < FL_RAVE_MLP_HID; j++) {
        fl_f32x4_t v_acc = fl_vfma4(fl_vloadu4(&FL_RAVE_W1[j][0]), fl_vloadu4(&x_in[0]),
                                    fl_vmul4(fl_vloadu4(&FL_RAVE_W1[j][4]), fl_vloadu4(&x_in[4])));
        float acc = FL_RAVE_B1[j] + fl_vhsum4(v_acc) + FL_RAVE_W1[j][8] * x_in[8] + FL_RAVE_W1[j][9] * x_in[9];
        h_hid[j] = flm_tanhf(acc);
    }

    float h_tgt[FL_RAVE_HARMONICS];
    float sc_fmt_shift = xfer * (sc_zcr - 0.20f) * 0.75f;
    float fmt_center_hz = f0_hz * flm_exp2f(1.6f + fmt_cur * 2.2f + z_vec[2] * 0.65f + sc_fmt_shift);
    if (abyss_w > 0.001f) fmt_center_hz *= (1.0f - 0.42f * abyss_w) * flm_exp2f(0.28f * abyss_w * lfo_s);
    if (eld_w > 0.001f) fmt_center_hz *= (1.0f - 0.35f * eld_w) * flm_exp2f(0.55f * eld_w * lfo_s);
    fmt_center_hz = flm_clampf(fmt_center_hz, f0_hz * 1.05f, 9500.0f);
    float fmt2_hz = flm_clampf(f0_hz * flm_exp2f(2.15f + fmt_cur * 1.35f + 0.65f * lfo_c), 160.0f, 2400.0f);

    float harm_bloom = 0.25f + 1.05f * harm_cur * (0.65f + 0.35f * env_01);
    if (xfer > 0.001f) harm_bloom += xfer * (0.25f * sc_zcr + 0.20f * sc_flux);
    float h_sq = 0.0f;

    for (k = 0u; k < FL_RAVE_HARMONICS; k++) {
        float fh_dt = (float)(k + 1u) * dt_1x;
        float aa = (fh_dt >= 0.46f) ? 0.0f : (fh_dt > 0.34f ? (0.46f - fh_dt) * (1.0f / 0.12f) : 1.0f);
        float acc = FL_RAVE_B2_H[k];
        for (j = 0u; j < FL_RAVE_MLP_HID; j++) acc += FL_RAVE_W2_H[k][j] * h_hid[j];
        for (j = 0u; j < 4u; j++) { if (v2_w[j] > 0.0001f) acc += v2_w[j] * FL_RAVE_V2_H_BIAS[j][k]; }
        float raw = 0.5f * (1.0f + flm_tanhf(acc));
        float fk_hz = (float)(k + 1u) * f0_hz;
        float oct_d = flm_log2f((fk_hz + 1.0f) / (fmt_center_hz + 1.0f));
        float fmt_bump = 0.72f + 0.78f * flm_expf(-0.95f * oct_d * oct_d);
        if (eld_w > 0.001f) {
            float oct_d2 = flm_log2f((fk_hz + 1.0f) / (fmt2_hz + 1.0f));
            fmt_bump += 0.52f * eld_w * flm_expf(-1.25f * oct_d2 * oct_d2);
        }
        float w = raw * fmt_bump * aa;
        if (k == 0u) w = flm_maxf(w, 0.52f);
        else w *= flm_powf(flm_clampf(harm_bloom, 0.08f, 1.35f), (float)k * 0.28f) * (0.18f + 0.95f * harm_cur);
        h_tgt[k] = w;
        h_sq += w * w;
    }

    float h_norm = flm_rsqrtf(h_sq + 0.08f) * 1.18f;
    for (k = 0u; k < FL_RAVE_HARMONICS; k++) h_tgt[k] *= h_norm;

    float n_tgt[FL_RAVE_NOISE_BANDS];
    float noise_scale = (0.04f + 0.62f * noise_cur * noise_cur) * (0.45f + 0.55f * vs->atk_burst);
    if (xfer > 0.001f) noise_scale = flm_clampf(noise_scale * (1.0f + xfer * (0.35f * sc_env + 0.95f * sc_flux)), 0.0f, 0.95f);
    for (k = 0u; k < FL_RAVE_NOISE_BANDS; k++) {
        float acc = FL_RAVE_B2_N[k];
        for (j = 0u; j < FL_RAVE_MLP_HID; j++) acc += FL_RAVE_W2_N[k][j] * h_hid[j];
        for (j = 0u; j < 4u; j++) { if (v2_w[j] > 0.0001f) acc += v2_w[j] * FL_RAVE_V2_N_BIAS[j][k]; }
        n_tgt[k] = 0.5f * (1.0f + flm_tanhf(acc)) * noise_scale;
    }

    float disp_c = flm_clampf(0.12f + 0.36f * (0.5f * (1.0f + h_hid[9])) + 0.14f * stereo01 + 0.12f * metal_w, 0.05f, 0.66f);
    float npu_disp = 0.0f;
    uint8_t npu_64h_ok = (uint8_t)(ext && ext->has_ext_64h && ext->ext_harm64);
    if (npu_64h_ok) {
        npu_disp = flm_clampf(ext->ext_disp64, 0.0f, 1.0f);
        if (ext->ext_noise16) {
            for (k = 0u; k < FL_RAVE_NOISE_BANDS; k++) {
                uint32_t b0 = k * 4u;
                float nb = 0.25f * (ext->ext_noise16[b0] + ext->ext_noise16[b0 + 1u] + ext->ext_noise16[b0 + 2u] + ext->ext_noise16[b0 + 3u]);
                n_tgt[k] = flm_clampf(n_tgt[k] + nb * 0.28f * (0.25f + 0.75f * noise_cur), 0.0f, 0.95f);
            }
        }
        disp_c = flm_clampf(disp_c * (1.0f - 0.5f * npu_disp) + 0.35f * npu_disp, 0.05f, 0.72f);
    }

    static const float NOISE_BASE_HZ[FL_RAVE_NOISE_BANDS] = { 290.0f, 880.0f, 2400.0f, 5800.0f };
    float fmt_mul = flm_exp2f(fmt_cur * 1.1f + sc_fmt_shift * 0.6f);
    if (abyss_w > 0.001f) fmt_mul *= (1.0f - 0.45f * abyss_w);
    if (eld_w > 0.001f) fmt_mul *= (1.0f - 0.28f * eld_w * (0.5f + 0.5f * lfo_c));
    float qk_res = flm_clampf(0.32f - 0.16f * chitin_w - 0.10f * metal_w, 0.14f, 0.35f);
    float svf_a1[FL_RAVE_NOISE_BANDS], svf_a2[FL_RAVE_NOISE_BANDS], svf_a3[FL_RAVE_NOISE_BANDS];
    for (k = 0u; k < FL_RAVE_NOISE_BANDS; k++) {
        float fc = flm_clampf(NOISE_BASE_HZ[k] * fmt_mul, 80.0f, fs * 0.40f);
        float g  = flm_tanf(FLM_PI * fc * inv_fs);
        float a1 = 1.0f / (1.0f + g * (g + qk_res));
        svf_a1[k] = a1; svf_a2[k] = g * a1; svf_a3[k] = g * svf_a2[k];
    }

    float v2_m_sum = metal_w + chitin_w;
    float inh_ratio = (v2_m_sum > 0.001f) ? ((1.41421356f * metal_w + 2.319f * chitin_w) / v2_m_sum) : 1.41421356f;
    float dt_inh = dt_1x * inh_ratio;
    float inh_aa1 = (dt_inh >= 0.45f) ? 0.0f : (dt_inh > 0.34f ? (0.45f - dt_inh) * (1.0f / 0.11f) : 1.0f);
    float dt_inh2 = dt_1x * 2.0f;
    float inh_aa2 = (dt_inh2 >= 0.45f) ? 0.0f : (dt_inh2 > 0.34f ? (0.45f - dt_inh2) * (1.0f / 0.11f) : 1.0f);
    float metal_blend = (metal_w * 0.46f + chitin_w * 0.18f) * (0.28f + 0.58f * harm_cur);
    float eld_growl_depth = 0.16f * eld_w;

    float imp_dec = flm_expf(-inv_fs / 0.0038f);
    float click_thr = flm_clampf(0.9965f - 0.015f * diff_01 - 0.008f * noise_cur - 0.006f * xfer, 0.960f, 0.998f);
    float d_amp = (amp1 - amp0) / (float)n;
    float vfs_sc = vfs_scale * poly_comp * (0.28f + 0.72f * vs->vel01);

    if (is_mono || f0_hz < 80.0f) stereo01 *= 0.15f;
    float side_w = stereo01 * 0.56f;
    float side_norm = (stereo01 > 0.002f) ? flm_rsqrtf(1.0f + side_w * side_w * 0.75f) : 1.0f;
    float pan_sgn = (vi & 1u) ? 1.0f : -1.0f;
    float atk_dec = flm_expf(-inv_fs / 0.045f);
    float smooth_s = 1.0f - flm_expf(-inv_fs / 0.006f);
    float exc_mod = 1.0f + xfer * (0.35f * sc_env + 0.65f * sc_flux);

    float ph = vs->ph, ph_inh = vs->ph_inh, imp_env = vs->imp_env;
    float ap1 = vs->ap1, ap2 = vs->ap2;
    float dc_xl = vs->dc_xl, dc_yl = vs->dc_yl, dc_xr = vs->dc_xr, dc_yr = vs->dc_yr;
    float atk_burst = vs->atk_burst;
    uint32_t i;

    for (i = 0u; i < n; i++) {
        atk_burst *= atk_dec;
        ph = fl_rv_wrap01(ph + dt_1x);
        float c1 = flm_sin_turns(fl_rv_wrap01(ph + 0.25f));
        float s1 = flm_sin_turns(ph);
        float cr = c1, sr = s1, sum_mid = 0.0f, sum_side = 0.0f;

        for (k = 0u; k < FL_RAVE_HARMONICS; k++) {
            float hw = vs->hw_cur[k] + smooth_s * (h_tgt[k] - vs->hw_cur[k]);
            vs->hw_cur[k] = hw;
            float hk = sr * hw;
            sum_mid += hk;
            if (k > 0u) sum_side += ((k & 1u) ? -hk : hk) * side_w * pan_sgn;
            if (k + 1u < FL_RAVE_HARMONICS) {
                float cr_next = cr * c1 - sr * s1;
                float sr_next = sr * c1 + cr * s1;
                cr = cr_next; sr = sr_next;
            }
        }
        if (npu_64h_ok) {
            float cr_e = cr * c1 - sr * s1, sr_e = sr * c1 + cr * s1;
            float ext_mid = 0.0f, ext_side = 0.0f, disp_tilt = 1.0f - 0.32f * npu_disp;
            uint32_t ke;
            for (ke = FL_RAVE_HARMONICS; ke < 64u; ke++) {
                float fdt = (float)(ke + 1u) * dt_1x;
                if (fdt >= 0.44f) break;
                float aa_e = (fdt > 0.36f) ? ((0.44f - fdt) * (1.0f / 0.08f)) : 1.0f;
                float hk_e = sr_e * ext->ext_harm64[ke] * 0.36f * aa_e * disp_tilt;
                ext_mid += hk_e;
                ext_side += ((ke & 1u) ? -hk_e : hk_e) * side_w * pan_sgn;
                float cr_n = cr_e * c1 - sr_e * s1;
                float sr_n = sr_e * c1 + cr_e * s1;
                cr_e = cr_n; sr_e = sr_n;
            }
            sum_mid += ext_mid; sum_side += ext_side;
        }

        float s_inh1 = 0.0f;
        if (v2_m_sum > 0.001f) {
            ph_inh = fl_rv_wrap01(ph_inh + dt_inh);
            s_inh1 = flm_sin_turns(ph_inh) * inh_aa1;
            float s_inh2 = flm_sin_turns(fl_rv_wrap01(ph * 2.0f + s_inh1 * 0.22f)) * inh_aa2;
            float m_sig = (s_inh1 * 0.62f + s_inh2 * 0.38f) * metal_blend;
            sum_mid = sum_mid * (1.0f - 0.22f * metal_w) + m_sig;
            sum_side += m_sig * 0.65f * side_w * pan_sgn;
        }
        if (eld_growl_depth > 0.001f) sum_mid *= (1.0f + eld_growl_depth * lfo_s * s1);

        float wn = fl_rv_rand_bi(&vs->rng);
        float wn_exc = wn * exc_mod;
        if (metal_w > 0.001f) wn_exc *= (1.0f - 0.45f * metal_w) + 0.85f * metal_w * flm_fabsf(s_inh1);
        if (chitin_w > 0.001f) {
            imp_env *= imp_dec;
            if (wn > click_thr) imp_env = 0.72f + 0.28f * vs->vel01;
            wn_exc += (wn >= 0.0f ? 1.0f : -1.0f) * imp_env * chitin_w * (0.65f + 0.70f * noise_cur);
        }
        float n_sum = 0.0f, n_side = 0.0f;
        for (k = 0u; k < FL_RAVE_NOISE_BANDS; k++) {
            float nw = vs->nw_cur[k] + smooth_s * (n_tgt[k] - vs->nw_cur[k]);
            vs->nw_cur[k] = nw;
            float v3 = wn_exc - vs->noise_s2[k];
            float v1 = svf_a1[k] * vs->noise_s1[k] + svf_a2[k] * v3;
            float v2 = vs->noise_s2[k] + svf_a2[k] * vs->noise_s1[k] + svf_a3[k] * v3;
            vs->noise_s1[k] = flm_clampf(2.0f * v1 - vs->noise_s1[k], -4.0f, 4.0f);
            vs->noise_s2[k] = flm_clampf(2.0f * v2 - vs->noise_s2[k], -4.0f, 4.0f);
            float nb = v1 * nw * 0.45f;
            n_sum += nb;
            n_side += ((k & 1u) ? nb : -nb) * side_w * pan_sgn;
        }

        float ap_in = sum_mid * 0.55f + n_sum * 0.35f;
        float y_ap1 = -disp_c * ap_in + ap1; ap1 = ap_in + disp_c * y_ap1;
        float y_ap2 = -disp_c * y_ap1 + ap2; ap2 = y_ap1 + disp_c * y_ap2;

        float sig_mid = (sum_mid * 0.84f + (y_ap2 - ap_in) * 0.22f + n_sum) * side_norm;
        float sig_side = (sum_side * 0.75f + (y_ap2 - ap_in) * 0.25f * side_w * pan_sgn + n_side) * side_norm;
        float l_in = sig_mid + sig_side;
        float r_in = (stereo01 > 0.002f) ? (sig_mid - sig_side) : l_in;

        float y_l_sat = flm_softclip_adaa2(l_in * 1.12f, &vs->adaa2_l);
        float y_r_sat = (stereo01 > 0.002f) ? flm_softclip_adaa2(r_in * 1.12f, &vs->adaa2_r) : y_l_sat;

        float dc_l = y_l_sat - dc_xl + 0.9965f * dc_yl; dc_xl = y_l_sat; dc_yl = dc_l;
        float dc_r = y_r_sat - dc_xr + 0.9965f * dc_yr; dc_xr = y_r_sat; dc_yr = dc_r;

        float out_lf = flm_tanhf(dc_l * 1.08f) * 0.90f;
        float out_rf = (stereo01 > 0.002f) ? (flm_tanhf(dc_r * 1.08f) * 0.90f) : out_lf;
        float g_voice = (amp0 + d_amp * (float)i) * vfs_sc;

        out_l[i] += out_lf * g_voice;
        out_r[i] += out_rf * g_voice;
    }

    vs->ph = ph; vs->ph_inh = ph_inh; vs->imp_env = fl_rv_flushf(imp_env);
    vs->ap1 = fl_rv_flushf(ap1); vs->ap2 = fl_rv_flushf(ap2);
    vs->dc_xl = fl_rv_flushf(dc_xl); vs->dc_yl = fl_rv_flushf(dc_yl);
    vs->dc_xr = fl_rv_flushf(dc_xr); vs->dc_yr = fl_rv_flushf(dc_yr);
    vs->atk_burst = fl_rv_flushf(atk_burst);
    for (k = 0u; k < FL_RAVE_NOISE_BANDS; k++) {
        vs->noise_s1[k] = fl_rv_flushf(vs->noise_s1[k]);
        vs->noise_s2[k] = fl_rv_flushf(vs->noise_s2[k]);
    }
}

#ifdef __cplusplus
}
#endif

#endif /* FL_ORIG_RAVE_AI_KERNEL_H */
