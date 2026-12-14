/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * #65 PULSAR (ENG_PULSAR, ENGI_PULSAR = 65u) — Pulsar, IRCAM FOF, VOSIM & Stochastic Microsound:
 *   - 6 Modes: PULSAR (Curtis Roads), FOF (IRCAM Forme d'Onde Formantique), VOSIM (Kaegi),
 *     STOCH-MASK (stochastic/Euclidean cloud), GLISS (chirped formant), DUAL-FORM (F1+F2 choir)
 *   - TPT-smoothed DUTY (0.06..1.0) & FORMANT ratio (0.5x..16x)
 *   - Continuous 5-window morph (Hann -> Sinc -> Gaussian -> Exp-FOF -> Tukey)
 *   - Euclidean + stochastic grain masking (note_on always guarantees unmasked initial grain)
 *   - Dual-pulsaret stereo formant offset via ul_voice_side_ptr() / ul_voice_side_commit()
 *   - 2x-oversampled HIIR + ADAA2 tanh drive stage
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
    float           ph;             /* Fundamental period phase [0, 1) */
    float           fph_l;          /* Left/primary formant phase [0, 1) */
    float           fph_r;          /* Right/offset formant phase [0, 1) */
    float           fph2;           /* Secondary vowel formant phase [0, 1) */
    ul_tpt_smooth_t sm_duty;        /* TPT-smoothed duty ratio */
    ul_tpt_smooth_t sm_form;        /* TPT-smoothed formant ratio */
    float           dc_x, dc_y;
    float           dc_xs, dc_ys;
#if !defined(__PI32V2__)
    dsp_hiir_2x_t   hiir_l;
    dsp_hiir_2x_t   hiir_s;
    fm_adaa2_t      adaa_drv_l;
    fm_adaa2_t      adaa_drv_s;
#else
    float           adaa_l_x1, adaa_l_F1;
    float           adaa_s_x1, adaa_s_F1;
#endif
    uint32_t        rng;
    uint32_t        grain_idx;
    float           grain_j_per;    /* Per-grain period jitter multiplier */
    float           grain_j_frm;    /* Per-grain formant jitter multiplier */
    float           grain_shim;     /* Per-grain stochastic amplitude shimmer */
    uint8_t         grain_masked;   /* 1 = current grain dropped out */
    uint8_t         in_duty_prev;
    uint8_t         inited;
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

/* Continuous 5-window morph over u in [0, 1]:
 *   0.00: Hann -> 0.25: Sinc-Hann -> 0.50: Gaussian -> 0.75: Exp-FOF -> 1.00: Tukey */
static float pulsar_window(float u, float shape01)
{
    float uc = pulsar_clampf(u, 0.0f, 1.0f);
    float s = pulsar_clampf(shape01, 0.0f, 1.0f) * 4.0f;
    float hann = 0.5f - 0.5f * fm_cosf(FM_TWO_PI * uc);
    float w0, w1, frac;

    if (s < 1.0f) {
        /* Hann -> Sinc-Hann */
        float x = (uc - 0.5f) * 3.0f * FM_PI;
        float sinc_v = (fm_fabsf(x) < 1e-3f) ? 1.0f : (fm_sin_pi(fm_clampf(x, -FM_PI * 1.5f, FM_PI * 1.5f) / 1.5f) / x * 1.5f);
        /* Exact windowed sinc using fm_sinf */
        sinc_v = (fm_fabsf(x) < 1e-3f) ? 1.0f : (fm_sinf(x) / x);
        float w_sinc = fm_clampf(sinc_v * hann * 1.15f, -0.35f, 1.0f);
        w0 = hann;
        w1 = w_sinc;
        frac = s;
    } else if (s < 2.0f) {
        /* Sinc-Hann -> Edge-tapered Gaussian */
        float x = (uc - 0.5f) * 3.0f * FM_PI;
        float sinc_v = (fm_fabsf(x) < 1e-3f) ? 1.0f : (fm_sinf(x) / x);
        float w_sinc = fm_clampf(sinc_v * hann * 1.15f, -0.35f, 1.0f);
        float g_raw = fm_expf(-11.0f * (uc - 0.5f) * (uc - 0.5f));
        float g_edge = 0.06392786f; /* exp(-2.75) */
        float w_gauss = fm_clampf((g_raw - g_edge) / (1.0f - g_edge), 0.0f, 1.0f);
        w0 = w_sinc;
        w1 = w_gauss;
        frac = s - 1.0f;
    } else if (s < 3.0f) {
        /* Gaussian -> Exp-FOF */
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
        /* Exp-FOF -> Tukey (alpha = 0.28) */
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

/* Hybrid Euclidean + stochastic burst dropout gating (grain 0 always passes!) */
static uint8_t pulsar_eval_mask(uint32_t grain_idx, float mask01, uint32_t mode, uint32_t *rng)
{
    if (grain_idx == 0u || mask01 < 0.01f)
        return 0u;

    /* Euclidean density on 16-step grid: k active pulses out of 16 */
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

    /* High mask blends Euclidean pattern with stochastic dropout */
    if (!euclid_hit)
        return 1u;
    return (pulsar_rand01(rng) < (mask01 - 0.50f) * 1.15f) ? 1u : 0u;
}

static void pulsar_note_on(track_t *t, voice_t *v)
{
    uint32_t p = (uint32_t)(t - trk) % NPART;
    uint32_t vi = (uint32_t)(v - t->v);
    pulsar_mem_t *pm = (pulsar_mem_t *)ENG_MEM(p);
    pulsar_vst_t *vs;
    float duty_t, frm_t;

    if (vi >= PULSAR_POLY)
        return;
    vs = &pm->v[vi];
    memset(vs, 0, sizeof *vs);

    vs->rng = (v->age * 2654435761u) ^ ((p + 1u) * 0x9E3779B9u) ^ ((vi + 1u) * 0x85EBCA6Bu) ^ 0x50554C31u;
    vs->ph = 0.0f;
    vs->fph_l = 0.0f;
    vs->fph_r = 0.0f;
    vs->fph2 = 0.0f;
    vs->grain_idx = 0u;
    vs->grain_masked = 0u; /* Guarantee unmasked initial attack! */
    vs->grain_j_per = 1.0f;
    vs->grain_j_frm = 1.0f;
    vs->grain_shim = 1.0f;
    vs->in_duty_prev = 1u;

    duty_t = 0.06f + 0.94f * ((float)clamp(t->p[P_E1], 0, 127) * (1.0f / 127.0f));
    frm_t  = 0.5f * fm_exp2f(((float)clamp(t->p[P_E2], 0, 127) * (1.0f / 127.0f)) * 5.0f);
    ul_tpt_smooth_snap(&vs->sm_duty, duty_t);
    ul_tpt_smooth_snap(&vs->sm_form, frm_t);

#if !defined(__PI32V2__)
    dsp_hiir_2x_init(&vs->hiir_l);
    dsp_hiir_2x_init(&vs->hiir_s);
    fm_adaa2_init(&vs->adaa_drv_l);
    fm_adaa2_init(&vs->adaa_drv_s);
#endif
    vs->inited = 1u;

    if (vi == 0u) {
        ul_pulsar_vis[p].mask_hist = (ul_pulsar_vis[p].mask_hist << 1) | 1u;
        ul_pulsar_vis[p].active = 1u;
    }
}

static void pulsar_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    uint32_t ti = (uint32_t)(t - trk) % NPART;
    uint32_t vi = (uint32_t)(v - t->v);
    pulsar_mem_t *pm = (pulsar_mem_t *)ENG_MEM(ti);
    pulsar_vst_t *vs;
    const int16_t *p = t->p;
    int32_t *vside = ul_voice_side_ptr();

    if (vi >= PULSAR_POLY || n == 0u || n > CTL)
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
    float spread01  = (float)clamp(p[P_E6], 0, 127) * (1.0f / 127.0f);
    float drive01   = (float)clamp(p[P_E7], 0, 127) * (1.0f / 127.0f);

    uint32_t base_inc = (m && m->inc) ? m->inc : 1u;
    float fine_mul = m ? (1.0f + (float)m->fine * (1.0f / 4096.0f)) : 1.0f;
    float dt_base = pulsar_clampf((float)base_inc * (1.0f / 4294967296.0f) * fine_mul, 1e-5f, 0.35f);

    float target_duty = 0.06f + 0.94f * duty_p;
    float target_form = 0.5f * fm_exp2f(form_p * 5.0f); /* 0.5x .. 16.0x */

    float fs = (float)FS;
    float g_duty = ul_tpt_smooth_G(48.0f, fs);
    float g_form = ul_tpt_smooth_G(64.0f, fs);
    float drv_gain = 1.0f + 1.35f * drive01;
    float drv_comp = 1.0f / (1.0f + 0.35f * drive01);
    int has_stereo = (spread01 > 0.01f);

    float ph = vs->ph;
    float fph_l = vs->fph_l;
    float fph_r = vs->fph_r;
    float fph2 = vs->fph2;
    float dc_x = vs->dc_x, dc_y = vs->dc_y;
    float dc_xs = vs->dc_xs, dc_ys = vs->dc_ys;
    uint32_t i;

    for (i = 0u; i < n; i++) {
        float duty_cur = pulsar_clampf(ul_tpt_smooth_step(&vs->sm_duty, target_duty, g_duty), 0.05f, 1.0f);
        float form_cur = pulsar_clampf(ul_tpt_smooth_step(&vs->sm_form, target_form, g_form), 0.5f, 16.0f);
        float dt = pulsar_clampf(dt_base * vs->grain_j_per, 1e-5f, 0.42f);

        /* Enforce minimum 2.5 samples inside duty window to avoid Nyquist grain aliasing */
        float min_duty = 2.5f * dt;
        if (min_duty > 0.96f) min_duty = 0.96f;
        if (duty_cur < min_duty) duty_cur = min_duty;

        float ph_next = ph + dt;
        if (ph_next >= 1.0f) {
            ph_next -= fm_floorf(ph_next);
            vs->grain_idx++;
            vs->grain_masked = pulsar_eval_mask(vs->grain_idx, mask01, mode, &vs->rng);
            vs->grain_j_per = 1.0f + 0.16f * jitter01 * pulsar_rand_bi(&vs->rng);
            vs->grain_j_frm = 1.0f + 0.22f * jitter01 * pulsar_rand_bi(&vs->rng);
            vs->grain_shim = (mode == PLS_STOCH_MASK) ? (0.72f + 0.28f * pulsar_rand01(&vs->rng)) : 1.0f;

            /* Smooth phase reset at grain boundary when duty < 0.985 (window is 0 at u=0) */
            if (duty_cur < 0.985f) {
                fph_l = 0.0f;
                fph_r = 0.0f;
                fph2 = 0.0f;
            }
            if (vi == 0u) {
                ul_pulsar_vis[ti].mask_hist = (ul_pulsar_vis[ti].mask_hist << 1) | (vs->grain_masked ? 0u : 1u);
            }
        }
        ph = ph_next;

        float sig_l = 0.0f, sig_r = 0.0f;
        if (!vs->grain_masked && ph < duty_cur) {
            float u = ph / duty_cur;
            float win = pulsar_window(u, shape01);
            float f_eff = form_cur * vs->grain_j_frm;
            float f_dt_base = dt * f_eff * (1.0f + 0.45f * (1.0f - duty_cur));
            float f_dt_l = pulsar_clampf(f_dt_base * (1.0f - 0.16f * spread01), 1e-5f, 0.45f);
            float f_dt_r = pulsar_clampf(f_dt_base * (1.0f + 0.16f * spread01), 1e-5f, 0.45f);
            /* Soft anti-aliasing attenuation as formant frequency nears Nyquist */
            float aa_l = (f_dt_l > 0.34f) ? pulsar_clampf((0.45f - f_dt_l) / 0.11f, 0.0f, 1.0f) : 1.0f;
            float aa_r = (f_dt_r > 0.34f) ? pulsar_clampf((0.45f - f_dt_r) / 0.11f, 0.0f, 1.0f) : 1.0f;

            float g_l = 0.0f, g_r = 0.0f;
            switch (mode) {
            case PLS_FOF: {
                /* IRCAM FOF: cosine attack skirt + exponential formant decay + smooth tail */
                float skirt = (u < 0.10f) ? (0.5f - 0.5f * fm_cosf(FM_PI * (u / 0.10f))) : 1.0f;
                float tail = (u > 0.92f) ? (0.5f + 0.5f * fm_cosf(FM_PI * ((u - 0.92f) / 0.08f))) : 1.0f;
                float env_fof = skirt * tail * fm_expf(-(1.6f + 3.4f * (1.0f - shape01)) * u);
                float fof_g = 2.35f + 0.85f * (1.0f - shape01);
                g_l = fm_sin_turns(fph_l) * env_fof * fof_g;
                g_r = fm_sin_turns(fph_r) * env_fof * fof_g;
                break;
            }
            case PLS_VOSIM: {
                /* Kaegi VOSIM: N squared-sine pulses with decaying step-down */
                float s_l = fm_sin_turns(fph_l * 0.5f);
                float s_r = fm_sin_turns(fph_r * 0.5f);
                float pulse_dec = fm_expf(-(1.0f + 1.8f * shape01) * u);
                float vos_l = (s_l * s_l * 2.0f - 0.72f) * pulse_dec;
                float vos_r = (s_r * s_r * 2.0f - 0.72f) * pulse_dec;
                g_l = vos_l * win * 1.12f;
                g_r = vos_r * win * 1.12f;
                break;
            }
            case PLS_GLISS: {
                /* Formant-glissando pulsar: chirped internal formant frequency */
                float chirp = 1.0f + (shape01 - 0.35f) * 1.20f * (u - 0.5f);
                float dt_gl_l = pulsar_clampf(f_dt_l * chirp, 1e-5f, 0.45f);
                float dt_gl_r = pulsar_clampf(f_dt_r * chirp, 1e-5f, 0.45f);
                f_dt_l = dt_gl_l;
                f_dt_r = dt_gl_r;
                g_l = fm_sin_turns(fph_l) * win * 1.44f;
                g_r = fm_sin_turns(fph_r) * win * 1.44f;
                break;
            }
            case PLS_DUAL_FORM: {
                /* Dual-formant choir / vowel F1 + F2 */
                float f2_dt = pulsar_clampf(f_dt_base * (1.52f + 0.95f * shape01), 1e-5f, 0.45f);
                float aa2 = (f2_dt > 0.34f) ? pulsar_clampf((0.45f - f2_dt) / 0.11f, 0.0f, 1.0f) : 1.0f;
                float v2 = fm_sin_turns(fph2) * aa2;
                fph2 = pulsar_wrap01(fph2 + f2_dt);
                g_l = (fm_sin_turns(fph_l) * 0.82f + v2 * 0.48f) * win;
                g_r = (fm_sin_turns(fph_r) * 0.82f - v2 * 0.48f * (0.4f + 0.6f * spread01)) * win;
                break;
            }
            case PLS_STOCH_MASK: {
                float p_l = fm_sin_turns(fph_l) + 0.22f * shape01 * fm_sin_turns(fph_l * 2.0f);
                float p_r = fm_sin_turns(fph_r) + 0.22f * shape01 * fm_sin_turns(fph_r * 2.0f);
                g_l = p_l * win * vs->grain_shim * 1.25f;
                g_r = p_r * win * vs->grain_shim * 1.25f;
                break;
            }
            case PLS_PULSAR:
            default: {
                float p_l = fm_sin_turns(fph_l) + 0.22f * shape01 * fm_sin_turns(fph_l * 2.0f);
                float p_r = fm_sin_turns(fph_r) + 0.22f * shape01 * fm_sin_turns(fph_r * 2.0f);
                g_l = p_l * win;
                g_r = p_r * win;
                break;
            }
            }

            fph_l = pulsar_wrap01(fph_l + f_dt_l);
            fph_r = pulsar_wrap01(fph_r + f_dt_r);

            /* Duty + Mask RMS compensation so sparse/masked pulsarets stay present */
            float rms_mk = 1.0f / fm_powf(pulsar_clampf(duty_cur, 0.10f, 1.0f), 0.52f);
            if (rms_mk > 2.65f) rms_mk = 2.65f;
            float mask_mk = 1.0f + 0.45f * mask01;
            float mk_scale = 0.86f * rms_mk * mask_mk;
            sig_l = g_l * aa_l * mk_scale;
            sig_r = g_r * aa_r * mk_scale;
        }

        float mid_in  = pulsar_clampf(has_stereo ? (0.5f * (sig_l + sig_r)) : sig_l, -2.0f, 2.0f);
        float side_in = pulsar_clampf(has_stereo ? (0.5f * (sig_r - sig_l)) : 0.0f, -2.0f, 2.0f);

#if !defined(__PI32V2__)
        /* 2x oversampled HIIR + ADAA2 tanh drive stage */
        float u0, u1, d0, d1;
        dsp_hiir_2x_up(&vs->hiir_l, mid_in, &u0, &u1);
        d0 = fm_tanh_adaa2(u0 * drv_gain, &vs->adaa_drv_l) * drv_comp;
        d1 = fm_tanh_adaa2(u1 * drv_gain, &vs->adaa_drv_l) * drv_comp;
        float mid_drv = dsp_hiir_2x_down(&vs->hiir_l, d0, d1);
        float mid_dc = mid_drv - dc_x + 0.9965f * dc_y;
        dc_x = mid_drv; dc_y = mid_dc;
        float y_mid = pulsar_clampf(mid_dc, -0.96f, 0.96f);
#else
        float mid_drv = fm_tanh_adaa1(mid_in * drv_gain, &vs->adaa_l_x1, &vs->adaa_l_F1) * drv_comp;
        float mid_dc = mid_drv - dc_x + 0.9965f * dc_y;
        dc_x = mid_drv; dc_y = mid_dc;
        float y_mid = pulsar_clampf(mid_dc, -0.96f, 0.96f);
#endif
        out[i] += voice_amp((int32_t)(y_mid * 41000.0f), m, i);

        if (has_stereo) {
#if !defined(__PI32V2__)
            float su0, su1, sd0, sd1;
            dsp_hiir_2x_up(&vs->hiir_s, side_in, &su0, &su1);
            sd0 = fm_tanh_adaa2(su0 * drv_gain, &vs->adaa_drv_s) * drv_comp;
            sd1 = fm_tanh_adaa2(su1 * drv_gain, &vs->adaa_drv_s) * drv_comp;
            float side_drv = dsp_hiir_2x_down(&vs->hiir_s, sd0, sd1);
            float side_dc = side_drv - dc_xs + 0.9965f * dc_ys;
            dc_xs = side_drv; dc_ys = side_dc;
            float y_side = pulsar_clampf(side_dc, -0.96f, 0.96f);
#else
            float side_drv = fm_tanh_adaa1(side_in * drv_gain, &vs->adaa_s_x1, &vs->adaa_s_F1) * drv_comp;
            float side_dc = side_drv - dc_xs + 0.9965f * dc_ys;
            dc_xs = side_drv; dc_ys = side_dc;
            float y_side = pulsar_clampf(side_dc, -0.96f, 0.96f);
#endif
            vside[i] = voice_amp((int32_t)(y_side * 41000.0f), m, i);
        }
    }

    if (has_stereo)
        ul_voice_side_commit();

    vs->ph    = ph;
    vs->fph_l = fph_l;
    vs->fph_r = fph_r;
    vs->fph2  = fph2;
    vs->dc_x  = pulsar_flushf(dc_x);
    vs->dc_y  = pulsar_flushf(dc_y);
    vs->dc_xs = pulsar_flushf(dc_xs);
    vs->dc_ys = pulsar_flushf(dc_ys);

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
                pv->wave[k] = pulsar_clampf(fm_sin_turns(u * f_cur) * w, -1.0f, 1.0f);
            } else {
                pv->wave[k] = 0.0f;
            }
        }
        float center = fm_clampf(fm_log2f(f_cur * 2.0f) * 1.45f, 0.3f, 7.2f);
        for (k = 0u; k < 8u; k++) {
            float df = (float)k - center;
            float bw = 0.45f + 0.90f * (1.0f - d_cur);
            float e = fm_expf(-(df * df) / (2.0f * bw * bw));
            if (mode == PLS_DUAL_FORM) {
                float df2 = (float)k - fm_clampf(center + 1.8f + shape01, 0.5f, 7.6f);
                e = pulsar_clampf(e + 0.65f * fm_expf(-(df2 * df2) / (2.0f * bw * bw)), 0.0f, 1.0f);
            }
            pv->spec[k] = 0.06f + 0.92f * e;
        }
    }
}

/* 24 Curated, Level-Matched Factory Presets (ZERO "INIT"):
 * {MODE, DUTY, FORMANT, SHAPE, MASK, JITTER, SPREAD, DRIVE}, {A,D,S,R}, fenv, mono, FX, PAT */
static const preset_t PULSAR_PRESETS[N_PULSAR_PRESETS] = {
    { "PULSAR CHOIR", { PLS_DUAL_FORM,  78,  48,  34,   0,  22,  64,  18 }, { 26, 94, 118, 72 }, 14, 0, FX(0, 38, 28, 70), PAT(5)  },
    { "ACID FORMANTS",{ PLS_PULSAR,     34,  76,  62,   0,   8,  28,  72 }, {  0, 74,  92, 30 }, 34, 1, FX(8, 12, 22, 32), PAT(1)  },
    { "GLASS PULSAR", { PLS_FOF,        38,  92,  24,   0,  14,  54,  18 }, {  2, 88,  82, 66 }, 18, 0, FX(0, 32, 38, 74), PAT(7)  },
    { "SUB RHYTHM",   { PLS_PULSAR,     52,  16,  84,  48,  10,  22,  58 }, {  0, 78, 112, 32 }, 26, 1, FX(6,  8, 18, 24), PAT(2)  },
    { "EUCLID BELL",  { PLS_FOF,        40,  86,  52,  56,  16,  62,  32 }, {  0, 92,  86, 76 }, 16, 0, FX(0, 26, 42, 72), PAT(7)  },
    { "CLOUD TRAIN",  { PLS_STOCH_MASK, 64,  62,  52,  68,  74,  88,  20 }, { 34, 96, 116, 84 }, 12, 0, FX(0, 44, 44, 82), PAT(5)  },
    { "VOSIM BRASS",  { PLS_VOSIM,      66,  54,  40,   0,  12,  36,  42 }, {  8, 86, 112, 46 }, 24, 0, FX(4, 22, 20, 48), PAT(4)  },
    { "FOF SOPRANO",  { PLS_FOF,        82,  64,  58,   0,  20,  48,  14 }, { 22, 92, 116, 68 }, 14, 0, FX(0, 30, 32, 68), PAT(5)  },

    { "GLISSANDO LIQUID", { PLS_GLISS,      58,  72, 108,   0,  18,  72,  26 }, {  6, 86, 108, 54 }, 22, 0, FX(0, 36, 36, 64), PAT(3)  },
    { "STOCH SPARK",  { PLS_STOCH_MASK, 36, 104,  38,  68,  88,  94,  38 }, {  0, 84,  94, 56 }, 20, 0, FX(0, 28, 46, 76), PAT(7)  },
    { "TAPE GRANULE", { PLS_PULSAR,     74,  38,  44,  24,  48,  58,  46 }, { 16, 90, 114, 62 }, 16, 0, FX(4, 26, 28, 60), PAT(5)  },
    { "WARM VOWEL",   { PLS_DUAL_FORM,  88,  42,  68,   0,  14,  44,  22 }, { 18, 90, 118, 64 }, 16, 0, FX(0, 34, 24, 62), PAT(5)  },
    { "CHIRP PLUCK",  { PLS_GLISS,      38,  96,  26,   0,  10,  40,  34 }, {  0, 86,  64, 48 }, 26, 0, FX(0, 20, 32, 52), PAT(3)  },
    { "CYBER REED",   { PLS_VOSIM,      44,  78,  82,  16,  12,  52,  64 }, {  2, 80, 102, 40 }, 28, 0, FX(6, 24, 26, 46), PAT(6)  },
    { "HOLLOW PIPE",  { PLS_FOF,        72,  34,  96,   0,  18,  32,  24 }, { 12, 90, 114, 58 }, 14, 0, FX(0, 22, 30, 64), PAT(4)  },
    { "CELLO GRAIN",  { PLS_PULSAR,     84,  28,  28,   0,  26,  42,  32 }, { 28, 94, 118, 68 }, 14, 0, FX(0, 28, 22, 60), PAT(5)  },

    { "DRONE SWARM",  { PLS_DUAL_FORM,  94,  58,  48,  34,  56,  96,  38 }, { 48, 98, 122, 92 }, 12, 0, FX(0, 48, 40, 84), PAT(5)  },
    { "STEP STUTTER", { PLS_STOCH_MASK, 46,  66,  72,  76,  28,  68,  48 }, {  0, 76,  96, 36 }, 24, 0, FX(4, 18, 34, 48), PAT(13) },
    { "ROBOT TALK",   { PLS_VOSIM,      54,  44, 104,   0,   6,  24,  54 }, {  0, 74, 106, 34 }, 22, 1, FX(4, 14, 24, 38), PAT(6)  },
    { "CRYSTAL DROP", { PLS_GLISS,      46, 108,  86,  18,  24,  76,  30 }, {  0, 92,  80, 68 }, 18, 0, FX(0, 30, 44, 78), PAT(7)  },
    { "DEEP PULSE",   { PLS_PULSAR,     38,  12, 112,   0,   8,  18,  68 }, {  0, 76, 114, 30 }, 28, 1, FX(8, 10, 12, 22), PAT(2)  },
    { "DUAL CHORD",   { PLS_DUAL_FORM,  72,  68,  22,   0,  18,  82,  20 }, { 14, 92, 114, 66 }, 16, 0, FX(0, 40, 34, 72), PAT(5)  },
    { "LASER FOF",    { PLS_FOF,        36, 114,  72,   0,  10,  46,  52 }, {  0, 84,  84, 42 }, 32, 1, FX(4, 16, 28, 42), PAT(1)  },
    { "MICRO RAIN",   { PLS_STOCH_MASK, 42,  88,  42,  74,  96, 104,  28 }, {  8, 90, 102, 78 }, 14, 0, FX(0, 36, 48, 86), PAT(7)  },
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
