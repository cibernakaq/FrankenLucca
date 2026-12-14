/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * #83 WAVELET (ENG_WAVELET, ENGI_WAVELET = 83u):
 *   Clean-Room Dyadic Wavelet Packet Synthesizer (float32, zero heap allocations)
 *
 *   DSP Architecture:
 *     1. Multi-Scale Inverse Discrete Wavelet Packet Synthesis (J = 5 dyadic bands):
 *        - Scaling approximation a_5 locked to fundamental f_0 (plus sub-octave warmth)
 *        - Five dyadic octave detail scales d_5..d_1 (2^1..2^5 * f_0) warped via PITCH/OCT
 *        - 6 selectable orthogonal/analytic mother bases:
 *          HAAR (PolyBLEP bipolar step), DB4 (asymmetric Daubechies-4),
 *          SYM4 (near-symmetric Symlet-4), MORLET (Gaussian Gabor cosine packet),
 *          MEXHAT (Ricker 2nd-derivative Gaussian), MEYER (bandlimited spectral taper)
 *     2. Time-Frequency Shaping & Wavelet Shrinkage:
 *        - Per-octave Heisenberg time-frequency decay envelopes (TRANSIENT)
 *        - Cross-scale spectral energy tilt (SCALE TILT)
 *        - Donoho-style soft-threshold detail sparsity gate (THRESHOLD) for crisp
 *          fractal glitch/percussion vs lush pads
 *        - Cross-mother MORPH with inter-scale wavelet packet phase coupling
 *     3. Stereo Dyadic Odd/Even Panning (STEREO W) + 2x HIIR Halfband Decimation
 *        + ADAA2 Soft Saturator + 18 Hz DC Blocker (calibrated ~ -16.5 LUFS, peak <= 0.44).
 */
#ifndef UNLEASHED_ENG_WAVELET_C
#define UNLEASHED_ENG_WAVELET_C

#include "../dsp_float.h"
#include "../ul_vapro_wdf.h"
#include "../ul_dsp_compat.h"

#ifndef ENGI_WAVELET
#define ENGI_WAVELET 83u
#endif

#define WAVELET_MOTHER_N   6u
#define WAVELET_BANDS      5u
#define N_WAVELET_PRESETS  26u

enum {
    WV_HAAR = 0,
    WV_DB4,
    WV_SYM4,
    WV_MORLET,
    WV_MEXHAT,
    WV_MEYER
};

static const char *const N_WAVELET_MOTHER[WAVELET_MOTHER_N] = {
    "HAAR", "DB4", "SYM4", "MORLET", "MEXHAT", "MEYER"
};

typedef struct {
    float           ph[6];         /* [0]=a5 fundamental, [1..5]=d5..d1 dyadic scales */
    float           env_d[WAVELET_BANDS];
    float           tr_ping;
    float           vel01;
    ul_tpt_smooth_t sm_tilt;
    ul_tpt_smooth_t sm_detail;
    ul_tpt_smooth_t sm_thresh;
    ul_tpt_smooth_t sm_morph;
    float           dc_xl;
    float           dc_yl;
    float           dc_xr;
    float           dc_yr;
#if !defined(__PI32V2__)
    dsp_hiir_2x_t   hiir_l;
    dsp_hiir_2x_t   hiir_r;
    fm_adaa2_t      adaa2_l;
    fm_adaa2_t      adaa2_r;
#else
    float           adaa1_lx1, adaa1_lF1;
    float           adaa1_rx1, adaa1_rF1;
#endif
    uint8_t         inited;
    uint8_t         rsv[3];
} wavelet_vst_t;

typedef struct {
    wavelet_vst_t v[NVOICE];
    uint8_t       inited;
} wavelet_part_t;

#ifdef ENG_MEM_FITS
ENG_MEM_FITS("WAVELET", sizeof(wavelet_part_t));
#endif
_Static_assert(sizeof(wavelet_part_t) <= 16384u, "WAVELET state exceeds 16384 B");

static inline float wv_clampf(float x, float lo, float hi)
{
    return x < lo ? lo : (x > hi ? hi : x);
}

static inline float wv_flushf(float x)
{
    if (!(x >= -16.0f && x <= 16.0f))
        return 0.0f;
    return fm_flush(x);
}

static inline float wv_wrap01(float x)
{
    x -= fm_floorf(x);
    if (x < 0.0f) x += 1.0f;
    if (x >= 1.0f) x -= 1.0f;
    return x;
}

/* Bandlimited PolyBLEP square for Haar mother wavelet */
static inline float wv_polyblep_haar(float ph, float dt)
{
    float y = (ph < 0.5f) ? 1.0f : -1.0f;
    if (dt > 1e-6f && dt < 0.48f) {
        if (ph < dt) {
            float t = ph / dt;
            y += t + t - t * t - 1.0f;
        } else if (ph > 1.0f - dt) {
            float t = (ph - 1.0f) / dt;
            y += t * t + t + t + 1.0f;
        }
        {
            float p2 = wv_wrap01(ph + 0.5f);
            if (p2 < dt) {
                float t = p2 / dt;
                y -= t + t - t * t - 1.0f;
            } else if (p2 > 1.0f - dt) {
                float t = (p2 - 1.0f) / dt;
                y -= t * t + t + t + 1.0f;
            }
        }
    }
    return y * 0.72f;
}

/* Nyquist taper factor for k-th harmonic of a wavelet atom at normalized frequency dt */
static inline float wv_nyq_w(float k_dt)
{
    if (k_dt >= 0.47f)
        return 0.0f;
    if (k_dt <= 0.34f)
        return 1.0f;
    return (0.47f - k_dt) * (1.0f / 0.13f);
}

/* Evaluate one orthogonal/analytic mother wavelet psi_m(ph) at cell phase ph in [0,1) and dt in (0, 0.48) */
static inline float wv_eval_mother(uint32_t m, float ph, float dt)
{
    float nyq1 = wv_nyq_w(dt);
    if (nyq1 <= 0.0f)
        return 0.0f;

    switch (m) {
    case WV_HAAR:
        return wv_polyblep_haar(ph, dt) * nyq1;

    case WV_DB4: {
        /* Asymmetric 4-vanishing-moment Daubechies-4 packet with Nyquist-tapered partials */
        float g2 = wv_nyq_w(2.0f * dt);
        float g3 = wv_nyq_w(3.0f * dt);
        float g4 = wv_nyq_w(4.0f * dt);
        float s = 0.72f * fm_sin_turns(ph)
                + 0.44f * g2 * fm_sin_turns(wv_wrap01(ph * 2.0f + 0.09f))
                + 0.25f * g3 * fm_sin_turns(wv_wrap01(ph * 3.0f + 0.19f))
                + 0.13f * g4 * fm_sin_turns(wv_wrap01(ph * 4.0f + 0.28f));
        return s * 0.90f * nyq1;
    }

    case WV_SYM4: {
        /* Near-symmetric Symlet-4 oscillatory packet */
        float g2 = wv_nyq_w(2.0f * dt);
        float g3 = wv_nyq_w(3.0f * dt);
        float g4 = wv_nyq_w(4.0f * dt);
        float c = 0.76f * fm_sin_turns(wv_wrap01(ph + 0.25f))
                - 0.36f * g2 * fm_sin_turns(wv_wrap01(ph * 2.0f + 0.25f))
                + 0.19f * g3 * fm_sin_turns(wv_wrap01(ph * 3.0f + 0.25f))
                - 0.08f * g4 * fm_sin_turns(wv_wrap01(ph * 4.0f + 0.25f));
        return c * 0.92f * nyq1;
    }

    case WV_MORLET: {
        /* Analytic Gaussian-windowed Gabor/Morlet packet (zero-DC, Nyquist-adaptive carrier cycles) */
        float d = ph - 0.5f;
        float win = fm_expf(-14.0f * d * d);
        float w2 = wv_nyq_w(2.0f * dt);
        float w3 = wv_nyq_w(3.0f * dt);
        float carrier = (1.0f - 0.55f * w3) * fm_sin_turns(wv_wrap01(ph + 0.25f))
                      + (0.45f * w2 * (1.0f - 0.5f * w3)) * fm_sin_turns(wv_wrap01(ph * 2.0f + 0.25f))
                      + (0.78f * w3) * fm_sin_turns(wv_wrap01(ph * 3.0f + 0.25f));
        float y = (win * carrier - 0.08f * (1.0f - 0.6f * w3)) * 1.18f;
        return y * nyq1;
    }

    case WV_MEXHAT: {
        /* Ricker / Mexican Hat 2nd-derivative Gaussian wavelet (zero-mean corrected) */
        float tau = (ph - 0.5f) * 4.6f;
        float t2 = tau * tau;
        float raw = (1.0f - 2.0f * t2) * fm_expf(-t2);
        /* Subtract periodic window mean (~0.015) and taper smoothly near Nyquist */
        float s1 = fm_sin_turns(wv_wrap01(ph + 0.25f));
        float blend = wv_nyq_w(2.5f * dt);
        float y = ((raw - 0.015f) * blend - s1 * (1.0f - blend) * 0.80f) * 1.05f;
        return y * nyq1;
    }

    default: /* WV_MEYER */ {
        /* Smooth bandlimited Meyer spectral taper */
        float g2 = wv_nyq_w(2.0f * dt);
        float g3 = wv_nyq_w(3.0f * dt);
        float y = 0.68f * fm_sin_turns(ph)
                + 0.46f * g2 * fm_sin_turns(wv_wrap01(ph * 2.0f))
                - 0.22f * g3 * fm_sin_turns(wv_wrap01(ph * 3.0f));
        return y * 0.96f * nyq1;
    }
    }
}

static void wavelet_note_on(track_t *t, voice_t *v)
{
    uint32_t ti = (uint32_t)(t - trk);
    uint32_t vi = (uint32_t)(v - t->v);
    wavelet_part_t *pm;
    wavelet_vst_t *vs;
    const int16_t *p = t->p;
    float vel01;
    uint32_t k;

    if (ti >= NPART)
        ti %= NPART;
    if (vi >= NVOICE)
        return;

    pm = (wavelet_part_t *)ENG_MEM(ti);
    vs = &pm->v[vi];
    vel01 = wv_clampf((float)v->vel * (1.0f / 127.0f), 0.10f, 1.0f);

    if (!vs->inited) {
        memset(vs, 0, sizeof *vs);
        vs->inited = 1u;
#if !defined(__PI32V2__)
        dsp_hiir_2x_init(&vs->hiir_l);
        dsp_hiir_2x_init(&vs->hiir_r);
        fm_adaa2_init(&vs->adaa2_l);
        fm_adaa2_init(&vs->adaa2_r);
#endif
        ul_tpt_smooth_snap(&vs->sm_tilt,   (float)clamp(p[P_E1], -64, 63) * (1.0f / 63.0f));
        ul_tpt_smooth_snap(&vs->sm_detail, (float)clamp(p[P_E2], 0, 127)  * (1.0f / 127.0f));
        ul_tpt_smooth_snap(&vs->sm_thresh, (float)clamp(p[P_E3], 0, 127)  * (1.0f / 127.0f));
        ul_tpt_smooth_snap(&vs->sm_morph,  (float)clamp(p[P_E4], 0, 127)  * (1.0f / 127.0f));
    }

    /* Deterministic per-voice initial phase spread prevents chord sum spikes */
    {
        float p0 = wv_wrap01((float)(vi & 7u) * 0.125f);
        vs->ph[0] = p0;
        for (k = 1u; k <= WAVELET_BANDS; k++)
            vs->ph[k] = wv_wrap01(p0 * (float)(1u << k) + (float)k * 0.07f);
    }

    /* Re-excite per-octave time-frequency wavelet detail envelopes */
    for (k = 0u; k < WAVELET_BANDS; k++)
        vs->env_d[k] = 0.65f + 0.35f * vel01;
    vs->tr_ping = 0.55f + 0.45f * vel01;
    vs->vel01 = vel01;
}

static void wavelet_render_f32(track_t *t, voice_t *v, float *out_l, float *out_r, uint32_t n, const vmod_t *m)
{
    uint32_t ti = (uint32_t)(t - trk);
    uint32_t vi = (uint32_t)(v - t->v);
    wavelet_part_t *pm;
    wavelet_vst_t *vs;
    const int16_t *p = t->p;
    float fs = (float)FS;
    float inv_fs = 1.0f / fs;

    if (!out_l || !out_r || n == 0u || n > CTL || vi >= NVOICE)
        return;
    if (ti >= NPART)
        ti %= NPART;

    pm = (wavelet_part_t *)ENG_MEM(ti);
    vs = &pm->v[vi];
    if (!vs->inited)
        wavelet_note_on(t, v);

    uint32_t m0 = (uint32_t)clamp(p[P_E0], 0, (int)WAVELET_MOTHER_N - 1);
    uint32_t m1 = (m0 + 1u) % WAVELET_MOTHER_N;

    float shape_mod = m ? ((float)(m->shape - (64 << 8)) * (0.45f / 16384.0f)) : 0.0f;
    float cut_mod   = m ? ((float)m->cutoff * (0.50f / (127.0f * 256.0f))) : 0.0f;

    float tilt_tgt   = wv_clampf((float)clamp(p[P_E1], -64, 63) * (1.0f / 63.0f) + cut_mod, -1.0f, 1.0f);
    float detail_tgt = wv_clampf((float)clamp(p[P_E2], 0, 127)  * (1.0f / 127.0f) + shape_mod * 0.5f, 0.0f, 1.0f);
    float thresh_tgt = wv_clampf((float)clamp(p[P_E3], 0, 127)  * (1.0f / 127.0f), 0.0f, 1.0f);
    float morph_tgt  = wv_clampf((float)clamp(p[P_E4], 0, 127)  * (1.0f / 127.0f) + shape_mod * 0.5f, 0.0f, 1.0f);
    float trans_01   = wv_clampf((float)clamp(p[P_E5], 0, 127)  * (1.0f / 127.0f), 0.0f, 1.0f);
    float poct_bi    = wv_clampf((float)clamp(p[P_E6], -64, 63) * (1.0f / 63.0f), -1.0f, 1.0f);
    float stereo01   = wv_clampf((float)clamp(p[P_E7], 0, 127)  * (1.0f / 127.0f), 0.0f, 1.0f);

    uint32_t base_inc = (m && m->inc) ? m->inc : pitch_inc((uint32_t)clamp(v->pitch_cur, 0, 2047));
    if (base_inc == 0u)
        base_inc = 1u;
    float dt_1x = wv_clampf((float)base_inc * (1.0f / 4294967296.0f), 1e-5f, 0.42f);
    float dt_os = 0.5f * dt_1x;
    float f0_hz = dt_1x * fs;

    /* Detail packet octave shift: -1..+1 octave smoothly relative to f0 */
    float detail_oct_mul = fm_exp2f(poct_bi * 1.0f);

    /* Polyphony headroom guard */
    uint32_t n_act = 0u, vi_k;
    for (vi_k = 0u; vi_k < NVOICE; vi_k++) {
        if (t->v[vi_k].active)
            n_act++;
    }
    float poly_comp = (n_act > 1u) ? fm_rsqrtf(1.0f + 0.85f * (float)(n_act - 1u)) : 1.0f;
    float vel_gain  = 0.28f + 0.72f * vs->vel01;

    float amp0 = m ? ((float)m->amp0 * (1.0f / 32768.0f)) : 1.0f;
    float amp1 = m ? ((float)m->amp1 * (1.0f / 32768.0f)) : 1.0f;
    float d_amp = (amp1 - amp0) / (float)n;
    float vfs_scale = (float)VOICE_FS * (1.0f / 32768.0f) * 0.48f * poly_comp * vel_gain;

    if (p[P_VOICE] == V_MONO || f0_hz < 80.0f)
        stereo01 *= 0.15f;

    float g_sm = ul_tpt_smooth_G(90.0f, fs);

    /* Per-octave Heisenberg time-frequency decay multipliers */
    float dec_01 = (float)clamp(p[P_DEC], 0, 127) * (1.0f / 127.0f);
    float tau_base = 0.06f + 0.75f * dec_01 * dec_01 + 0.25f * (1.0f - trans_01);
    float band_dec[WAVELET_BANDS];
    uint32_t k;
    for (k = 0u; k < WAVELET_BANDS; k++) {
        float tau_k = tau_base * fm_exp2f(-0.48f * (float)k);
        if (tau_k < 0.012f) tau_k = 0.012f;
        band_dec[k] = fm_expf(-inv_fs / tau_k);
    }
    float tr_dec = fm_expf(-inv_fs / (0.008f + 0.025f * (1.0f - trans_01)));

    float ph[6];
    float env_d[WAVELET_BANDS];
    for (k = 0u; k < 6u; k++) ph[k] = vs->ph[k];
    for (k = 0u; k < WAVELET_BANDS; k++) env_d[k] = vs->env_d[k];
    float tr_ping = vs->tr_ping;
    float dc_xl = vs->dc_xl, dc_yl = vs->dc_yl;
    float dc_xr = vs->dc_xr, dc_yr = vs->dc_yr;
    float pan_sgn = (vi & 1u) ? 1.0f : -1.0f;
    uint32_t i;

    for (i = 0u; i < n; i++) {
        float tilt_cur   = wv_clampf(ul_tpt_smooth_step(&vs->sm_tilt,   tilt_tgt,   g_sm), -1.0f, 1.0f);
        float detail_cur = wv_clampf(ul_tpt_smooth_step(&vs->sm_detail, detail_tgt, g_sm),  0.0f, 1.0f);
        float thresh_cur = wv_clampf(ul_tpt_smooth_step(&vs->sm_thresh, thresh_tgt, g_sm),  0.0f, 1.0f);
        float morph_cur  = wv_clampf(ul_tpt_smooth_step(&vs->sm_morph,  morph_tgt,  g_sm),  0.0f, 1.0f);

        /* Step per-octave time-frequency wavelet envelopes */
        for (k = 0u; k < WAVELET_BANDS; k++)
            env_d[k] *= band_dec[k];
        tr_ping *= tr_dec;

        /* Compute scaling approximation a_5 & detail d_5..d_1 spectral weights */
        float w_a5 = 0.56f + 0.24f * fm_maxf(0.0f, -tilt_cur) + 0.16f * (1.0f - detail_cur);
        float w_d[WAVELET_BANDS];
        float w_sq = w_a5 * w_a5;

        for (k = 0u; k < WAVELET_BANDS; k++) {
            float dt_k_1x = dt_1x * (float)(2u << k) * detail_oct_mul;
            float nyq_k = (dt_k_1x >= 0.47f) ? 0.0f :
                          (dt_k_1x > 0.34f ? (0.47f - dt_k_1x) * (1.0f / 0.13f) : 1.0f);
            float tilt_w = fm_exp2f(tilt_cur * ((float)k - 1.4f) * 0.52f);
            float base_oct = 0.65f / (1.0f + 0.45f * (float)k);
            /* Mix sustained detail + decaying Heisenberg transient envelope */
            float tf_env = (1.0f - 0.72f * trans_01) + (0.72f * trans_01 + 0.35f * tr_ping) * env_d[k];
            float wk = detail_cur * base_oct * tilt_w * tf_env * nyq_k;
            w_d[k] = wk;
            w_sq += wk * wk;
        }
        float band_norm = fm_rsqrtf(w_sq + 0.12f) * 0.96f;

        /* Donoho wavelet shrinkage threshold lambda */
        float lam = thresh_cur * thresh_cur * 0.52f;
        float lam_comp = 1.0f / (1.0f - 0.55f * thresh_cur);
        float side_w = stereo01 * 0.55f;
        float side_norm = (stereo01 > 0.002f) ? fm_rsqrtf(1.0f + side_w * side_w * 0.65f) : 1.0f;

        float os_l[2], os_r[2];
        uint32_t s;
        for (s = 0u; s < 2u; s++) {
            /* Scaling approximation a_5 at 1*f0 */
            ph[0] = wv_wrap01(ph[0] + dt_os);
            float a5_sig = fm_sin_turns(ph[0]);
            if (poct_bi < -0.15f) {
                /* Warm sub-scaling support when PITCH/OCT shifts negative */
                float sub_w = (-poct_bi - 0.15f) * 0.40f;
                a5_sig = a5_sig * (1.0f - 0.3f * sub_w) + sub_w * fm_sin_turns(wv_wrap01(ph[0] * 0.5f));
            }

            float sum_mid = a5_sig * w_a5;
            float sum_side = 0.0f;
            float pm_coup = 0.0f;

            for (k = 0u; k < WAVELET_BANDS; k++) {
                float dt_k_os = dt_os * (float)(2u << k) * detail_oct_mul;
                if (w_d[k] <= 1e-4f || dt_k_os >= 0.46f)
                    continue;
                ph[1u + k] = wv_wrap01(ph[1u + k] + dt_k_os);

                /* Cross-band wavelet packet phase coupling driven by MORPH */
                float ph_mod = wv_wrap01(ph[1u + k] + pm_coup * morph_cur * 0.14f);
                float psi0 = wv_eval_mother(m0, ph_mod, dt_k_os);
                float psi1 = (morph_cur > 0.002f) ? wv_eval_mother(m1, ph_mod, dt_k_os) : psi0;
                float psi  = psi0 + morph_cur * (psi1 - psi0);
                pm_coup = psi;

                /* Wavelet shrinkage soft-threshold gate */
                if (lam > 1e-4f) {
                    float ap = fm_fabsf(psi);
                    psi = (ap > lam) ? ((psi > 0.0f ? 1.0f : -1.0f) * (ap - lam) * lam_comp) : 0.0f;
                }

                float dj = psi * w_d[k];
                sum_mid += dj;
                sum_side += ((k & 1u) ? -dj : dj) * side_w * pan_sgn;
            }

            float l_s = (sum_mid + sum_side) * band_norm * side_norm;
            float r_s = (sum_mid - sum_side) * band_norm * side_norm;
            /* Transient ping accent */
            float tr_boost = 1.0f + 0.35f * trans_01 * tr_ping;
            os_l[s] = l_s * tr_boost;
            os_r[s] = r_s * tr_boost;
        }

#if !defined(__PI32V2__)
        float y_l_raw = dsp_hiir_2x_down(&vs->hiir_l, os_l[0], os_l[1]);
        float y_r_raw = (stereo01 > 0.002f) ? dsp_hiir_2x_down(&vs->hiir_r, os_r[0], os_r[1]) : y_l_raw;
        float y_l_sat = fm_tanh_adaa2(y_l_raw * 1.15f, &vs->adaa2_l);
        float y_r_sat = (stereo01 > 0.002f) ? fm_tanh_adaa2(y_r_raw * 1.15f, &vs->adaa2_r) : y_l_sat;
#else
        float y_l_raw = 0.5f * (os_l[0] + os_l[1]);
        float y_r_raw = (stereo01 > 0.002f) ? 0.5f * (os_r[0] + os_r[1]) : y_l_raw;
        float y_l_sat = fm_tanh_adaa1(y_l_raw * 1.15f, &vs->adaa1_lx1, &vs->adaa1_lF1);
        float y_r_sat = (stereo01 > 0.002f) ? fm_tanh_adaa1(y_r_raw * 1.15f, &vs->adaa1_rx1, &vs->adaa1_rF1) : y_l_sat;
#endif

        /* 18 Hz DC blocker */
        float dc_l = y_l_sat - dc_xl + 0.9965f * dc_yl;
        dc_xl = y_l_sat;
        dc_yl = dc_l;

        float dc_r = y_r_sat - dc_xr + 0.9965f * dc_yr;
        dc_xr = y_r_sat;
        dc_yr = dc_r;

        float out_lf = fm_tanhf(dc_l * 1.08f) * 0.90f;
        float out_rf = (stereo01 > 0.002f) ? (fm_tanhf(dc_r * 1.08f) * 0.90f) : out_lf;

        float amp_cur = amp0 + d_amp * (float)i;
        float g_voice = amp_cur * vfs_scale;

        out_l[i] += out_lf * g_voice;
        out_r[i] += out_rf * g_voice;
    }

    for (k = 0u; k < 6u; k++) vs->ph[k] = ph[k];
    for (k = 0u; k < WAVELET_BANDS; k++) vs->env_d[k] = wv_flushf(env_d[k]);
    vs->tr_ping = wv_flushf(tr_ping);
    vs->dc_xl = wv_flushf(dc_xl);
    vs->dc_yl = wv_flushf(dc_yl);
    vs->dc_xr = wv_flushf(dc_xr);
    vs->dc_yr = wv_flushf(dc_yr);
}

static void wavelet_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    float fl[CTL], fr[CTL];
    int32_t *vside = ul_voice_side_ptr();
    int has_side = 0;
    uint32_t i;

    if (!out || n == 0u || n > CTL)
        return;

    for (i = 0u; i < n; i++) {
        fl[i] = 0.0f;
        fr[i] = 0.0f;
    }
    wavelet_render_f32(t, v, fl, fr, n, m);

    for (i = 0u; i < n; i++) {
        float mf = 0.5f * (fl[i] + fr[i]);
        float sf = 0.5f * (fr[i] - fl[i]);
        out[i] += (int32_t)(mf >= 0.0f ? (mf * 32768.0f + 0.5f) : (mf * 32768.0f - 0.5f));
        if (sf != 0.0f) {
            vside[i] = (int32_t)(sf >= 0.0f ? (sf * 32768.0f + 0.5f) : (sf * 32768.0f - 0.5f));
            has_side = 1;
        } else {
            vside[i] = 0;
        }
    }
    if (has_side)
        ul_voice_side_commit();
}

/* 26 Curated Dyadic Wavelet Presets (ZERO "INIT"):
 * {MOTHER, SCALE TILT, DETAIL, THRESHOLD, MORPH, TRANSIENT, PITCH/OCT, STEREO W}, {A,D,S,R}, fenv, mono, FX, PAT */
static const preset_t WAVELET_PRESETS[N_WAVELET_PRESETS] = {
    { "MORLET BELL",   { WV_MORLET,  14,  86,  18,  24,  76,   0,  68 }, {  0, 96,  78, 78 }, 22, 0, FX(0, 22, 34, 72), PAT(7)  },
    { "DB4 PAD",       { WV_DB4,    -16,  72,   6,  42,  12,   0,  86 }, { 40, 96, 120, 84 }, 14, 0, FX(0, 44, 34, 80), PAT(5)  },
    { "HAAR ACID",     { WV_HAAR,    26,  98,  28,  18,  64, -12,  24 }, {  0, 74,  82, 26 }, 42, 1, FX(10,12, 20, 26), PAT(1)  },
    { "FRACTAL PLUCK",   { WV_DB4,     18,  92,  46,  38,  84,  12,  62 }, {  0, 92,  66, 48 }, 32, 0, FX(2, 20, 32, 54), PAT(3)  },
    { "SYMLET FLUTE",   { WV_SYM4,   -10,  58,   8,  22,  24,   0,  36 }, { 14, 88, 114, 46 }, 18, 1, FX(0, 18, 26, 56), PAT(4)  },
    { "RICKER SUB",    { WV_MEXHAT, -38,  52,  10,  14,  48, -32,   8 }, {  0, 78,  98, 28 }, 28, 1, FX(6,  6,  4, 16), PAT(8)  },
    { "DYADIC CHOIR",   { WV_MEYER,    6,  76,  12,  52,  18,   0,  90 }, { 34, 96, 120, 78 }, 16, 0, FX(0, 40, 32, 78), PAT(5)  },
    { "SPARSE CRYSTAL",   { WV_MORLET,  34, 102,  62,  44,  68,  28,  82 }, {  0, 96,  76, 80 }, 24, 0, FX(0, 30, 38, 78), PAT(7)  },

    { "WAVELET PERC",    { WV_HAAR,    16,  94,  54,  34, 108,  -8,  48 }, {  0, 92,  58, 38 }, 30, 0, FX(4, 12, 24, 46), PAT(12) },
    { "BRASS TRANSIENT",   { WV_DB4,     12,  82,  14,  28,  56,   0,  46 }, {  8, 86, 114, 44 }, 28, 0, FX(2, 20, 22, 48), PAT(4)  },
    { "GLASS HARP",    { WV_MORLET,  24,  78,  26,  32,  72,  16,  74 }, {  0, 96,  74, 68 }, 22, 0, FX(0, 26, 32, 68), PAT(3)  },
    { "SPECTRAL ORGAN",   { WV_SYM4,     4,  84,   4,  36,  10,   0,  58 }, {  0, 84, 122, 36 }, 12, 0, FX(0, 28, 18, 52), PAT(6)  },
    { "GLITCH GRAIN",    { WV_HAAR,    30, 108,  72,  64,  96,  24,  78 }, {  0, 90,  72, 44 }, 34, 0, FX(6, 24, 36, 56), PAT(13) },
    { "SILK PAD",      { WV_MEYER,  -12,  66,   4,  46,  14,  -6,  88 }, { 42, 96, 120, 86 }, 14, 0, FX(0, 44, 34, 82), PAT(5)  },
    { "BAMBOO PIPE",   { WV_SYM4,    -4,  62,  22,  16,  64,   8,  42 }, {  2, 88,  98, 44 }, 22, 1, FX(0, 14, 24, 52), PAT(4)  },
    { "TIBET CHIME",   { WV_MORLET,  20,  90,  30,  58,  82,  20,  84 }, {  0, 98,  72, 88 }, 24, 0, FX(0, 32, 40, 84), PAT(7)  },

    { "MODULAR FOLD",   { WV_DB4,     28, 104,  34,  78,  52,  12,  64 }, {  2, 86, 108, 44 }, 32, 1, FX(6, 24, 28, 48), PAT(4)  },
    { "WAVE BASS",     { WV_MEXHAT, -24,  78,  16,  24,  58, -24,  12 }, {  0, 76,  92, 28 }, 32, 1, FX(6,  8,  8, 18), PAT(2)  },
    { "MEYER STRINGS",   { WV_MEYER,    2,  74,   8,  34,  16,   0,  84 }, { 34, 94, 120, 76 }, 16, 0, FX(0, 38, 28, 76), PAT(5)  },
    { "HAAR CLAVI",    { WV_HAAR,    18,  86,  24,  16,  76,   0,  44 }, {  0, 88,  66, 38 }, 30, 0, FX(2, 16, 22, 44), PAT(3)  },
    { "DB4 LEAD",      { WV_DB4,     22,  90,  20,  48,  46,   8,  52 }, {  2, 84, 112, 42 }, 28, 1, FX(4, 22, 26, 48), PAT(4)  },
    { "SHIMMER DWT",   { WV_MORLET,  38,  96,  38,  62,  44,  32,  96 }, { 36, 96, 120, 86 }, 18, 0, FX(0, 46, 38, 86), PAT(5)  },
    { "KOTO PACKET",   { WV_MEXHAT,  12,  84,  42,  26,  88,   6,  56 }, {  0, 94,  68, 54 }, 28, 0, FX(0, 18, 30, 56), PAT(3)  },
    { "CYBER REED",    { WV_SYM4,    24,  96,  28,  72,  42,  14,  60 }, {  4, 86, 110, 44 }, 30, 1, FX(4, 24, 28, 50), PAT(4)  },

    { "KALIMBA DWT",   { WV_MEXHAT,   6,  74,  34,  20,  92,   0,  50 }, {  0, 94,  64, 52 }, 24, 0, FX(0, 18, 28, 54), PAT(12) },
    { "VOCAL PACKET",   { WV_MEYER,   10,  82,  18,  64,  28,   6,  76 }, { 18, 92, 116, 62 }, 22, 0, FX(0, 32, 30, 68), PAT(5)  },
};

static const char *const WAVELET_CAT[N_WAVELET_PRESETS] = {
    "KEYS",   "PAD",    "BASS",   "PLUCK",  "WIND",   "BASS",   "VOCAL",  "KEYS",
    "PERC",   "BRASS",  "PLUCK",  "ORGAN",  "FX",     "PAD",    "WIND",   "KEYS",
    "LEAD",   "BASS",   "STRING", "KEYS",   "LEAD",   "PAD",    "PLUCK",  "LEAD",
    "PERC",   "VOCAL"
};
_Static_assert(NELEM(WAVELET_CAT) == NELEM(WAVELET_PRESETS), "WAVELET_CAT matches presets");

static const engine_t ENG_WAVELET = {
    .name       = "WAVELET",
    .page_title = { "WAVELET", "PACKET" },
    .edit = {
        { "MOTHER",     F_ENUM,  0,  WAVELET_MOTHER_N - 1,  3, N_WAVELET_MOTHER, 0 },
        { "SCALE TILT", F_BIPCT,-64,                   63,  0, 0,                0 },
        { "DETAIL",     F_PCT,   0,                   127, 64, 0,                0 },
        { "THRESHOLD",  F_PCT,   0,                   127, 18, 0,                0 },
        { "MORPH",      F_PCT,   0,                   127, 24, 0,                0 },
        { "TRANSIENT",  F_PCT,   0,                   127, 40, 0,                0 },
        { "PITCH/OCT",  F_BIPCT,-64,                   63,  0, 0,                0 },
        { "STEREO W",   F_PCT,   0,                   127, 56, 0,                0 },
    },
    .presets  = WAVELET_PRESETS,
    .npresets = NELEM(WAVELET_PRESETS),
    .knob     = { P_E1, P_E2, P_E3, P_E4 },
    .poly     = NVOICE,
    .mem      = (uint16_t)sizeof(wavelet_part_t),
    .keep     = 0u,
    .note_on  = wavelet_note_on,
    .render   = wavelet_render,
};

#endif /* UNLEASHED_ENG_WAVELET_C */
