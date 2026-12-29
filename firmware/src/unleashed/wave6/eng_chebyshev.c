/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * #77 CHEBYSHEV (ENG_CHEBYSHEV, ENGI_CHEBYSHEV = 77u):
 *   Clean-Room Harmonic Chebyshev Polynomial Waveshaper Morph Synthesizer
 *
 *   DSP Architecture:
 *     1. 2x Oversampled Dual-Oscillator Sine + PolyBLAMP Triangle-Morph Core:
 *        - Cosine carrier + 90-deg Sine quadrature carrier with continuous
 *          sine-to-triangle morph and musical DETUNE beating/interval spread.
 *     2. Exact Chebyshev Polynomials of the First Kind (T_1..T_8):
 *        - T_0(x) = 1, T_1(x) = x, T_n(x) = 2x T_{n-1}(x) - T_{n-2}(x)
 *        - 4 selectable harmonic BANKS (HARMONIC, VOCAL, METALLIC, ORGAN), each
 *          with 4 morphable T_1..T_8 harmonic snapshots (MORPH 0..100%).
 *        - Continuous ODD/EVEN harmonic balance, spectral TILT, and dynamic
 *          DRIVE + ENV->DRV harmonic bloom with Nyquist partial tapering.
 *     3. Stereo Chebyshev Phase Quadrature (STEREO W):
 *        - Orthogonal quadrature harmonic projection (cos(n*w*t) vs sin-quadrature)
 *          with energy-compensated Mid/Side width (100% mono-compatible).
 *     4. ADAA2 Soft-Saturator + HIIR 4-Coeff Polyphase Halfband 2x->1x Decimation
 *        + 18 Hz DC Blocker, calibrated around -16.5 LUFS (solo C4 peak <= 0.44).
 *
 *   Zero heap allocations, zero libm calls (uses dsp_float.h), NaN/denormal guarded,
 *   native ENG_RENDER_F32 float32 + legacy int32 .render wrapper, sizeof(chebyshev_part_t) <= 16384 B.
 */
#ifndef UNLEASHED_ENG_CHEBYSHEV_C
#define UNLEASHED_ENG_CHEBYSHEV_C

#include "../dsp_float.h"
#include "../ul_vapro_wdf.h"
#include "../ul_dsp_compat.h"
#include "../../fl_simd.h"

#ifndef ENGI_CHEBYSHEV
#define ENGI_CHEBYSHEV 77u
#endif

#define CHEBY_BANKS          4u
#define CHEBY_SNAPS          4u
#define CHEBY_ORDER          8u
#define N_CHEBYSHEV_PRESETS  26u

enum {
    CHEBY_BANK_HARM = 0,
    CHEBY_BANK_VOCAL,
    CHEBY_BANK_METAL,
    CHEBY_BANK_ORGAN
};

static const char *const N_CHEBYSHEV_BANK[CHEBY_BANKS] = {
    "HARMONIC", "VOCAL", "METALLIC", "ORGAN"
};

/* 4 Banks x 4 Snapshots x 8 Chebyshev Harmonic Weights (T_1..T_8) */
static const float CHEBY_TABLES[CHEBY_BANKS][CHEBY_SNAPS][CHEBY_ORDER] = {
    /* 0: HARMONIC — Warm fundamental -> Rich brass -> Hollow reed -> Bright bell-saw */
    {
        { 1.00f, 0.22f, 0.14f, 0.06f, 0.03f, 0.00f, 0.00f, 0.00f },
        { 0.88f, 0.62f, 0.46f, 0.34f, 0.24f, 0.16f, 0.10f, 0.06f },
        { 0.92f, 0.06f, 0.54f, 0.05f, 0.34f, 0.04f, 0.20f, 0.02f },
        { 0.78f, 0.56f, 0.42f, 0.44f, 0.36f, 0.30f, 0.28f, 0.24f },
    },
    /* 1: VOCAL — Formant vowel clusters ("OO" -> "AH" -> "EE" -> "OH") */
    {
        { 0.95f, 0.48f, 0.14f, 0.05f, 0.02f, 0.00f, 0.00f, 0.00f },
        { 0.72f, 0.58f, 0.78f, 0.44f, 0.20f, 0.10f, 0.06f, 0.03f },
        { 0.78f, 0.22f, 0.14f, 0.26f, 0.58f, 0.66f, 0.42f, 0.20f },
        { 0.86f, 0.64f, 0.38f, 0.24f, 0.12f, 0.08f, 0.14f, 0.10f },
    },
    /* 2: METALLIC — Tines, marimba, gamelan, chime & sitar shimmer */
    {
        { 0.92f, 0.10f, 0.06f, 0.42f, 0.14f, 0.04f, 0.18f, 0.06f },
        { 0.74f, 0.18f, 0.44f, 0.12f, 0.52f, 0.16f, 0.38f, 0.28f },
        { 0.62f, 0.34f, 0.12f, 0.48f, 0.22f, 0.58f, 0.44f, 0.52f },
        { 0.68f, 0.46f, 0.38f, 0.34f, 0.42f, 0.46f, 0.48f, 0.44f },
    },
    /* 3: ORGAN — Drawbar & reed harmonic registrations */
    {
        { 0.94f, 0.72f, 0.08f, 0.24f, 0.00f, 0.08f, 0.00f, 0.04f },
        { 0.88f, 0.68f, 0.56f, 0.52f, 0.06f, 0.22f, 0.00f, 0.14f },
        { 0.84f, 0.52f, 0.42f, 0.54f, 0.24f, 0.36f, 0.14f, 0.30f },
        { 0.78f, 0.64f, 0.58f, 0.52f, 0.44f, 0.40f, 0.34f, 0.30f },
    }
};

typedef struct {
    float           ph1;
    float           ph2;
    ul_tpt_smooth_t sm_morph;
    ul_tpt_smooth_t sm_drv;
    ul_tpt_smooth_t sm_oe;
    ul_tpt_smooth_t sm_tilt;
    float           dc_xl;
    float           dc_yl;
    float           dc_xr;
    float           dc_yr;
    float           vel01;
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
} chebyshev_vst_t;

typedef struct {
    chebyshev_vst_t v[NVOICE];
    uint8_t         inited;
} chebyshev_part_t;

#ifdef ENG_MEM_FITS
ENG_MEM_FITS("CHEBYSHEV", sizeof(chebyshev_part_t));
#endif
_Static_assert(sizeof(chebyshev_part_t) <= 16384u, "CHEBYSHEV state exceeds 16384 B");

static inline float ch_clampf(float x, float lo, float hi)
{
    return x < lo ? lo : (x > hi ? hi : x);
}

static inline float ch_flushf(float x)
{
    if (!(x >= -16.0f && x <= 16.0f))
        return 0.0f;
    return fm_flush(x);
}

static inline float ch_wrap01(float x)
{
    x -= fm_floorf(x);
    if (x < 0.0f) x += 1.0f;
    if (x >= 1.0f) x -= 1.0f;
    return x;
}

static inline float ch_detune_mul(int16_t det_raw)
{
    float d = (float)clamp(det_raw, -64, 63);
    if (d == 0.0f)
        return 1.0f;
    float ad = fm_fabsf(d);
    float semis;
    if (ad <= 24.0f) {
        semis = (d / 24.0f) * 0.28f;
    } else {
        float sgn = (d > 0.0f) ? 1.0f : -1.0f;
        semis = sgn * (0.28f + ((ad - 24.0f) / 40.0f) * 0.85f);
    }
    return fm_exp2f(semis * (1.0f / 12.0f));
}

/* 4-lane exact Chebyshev recurrence:
 *   even lanes (0, 2): cos(n*theta) = T_n(cos(theta))
 *   odd  lanes (1, 3): sin(n*theta) = U_{n-1}(cos(theta)) * sin(theta)
 * Expects x = {cos0, sin0, cos1, sin1}. True quadrature for ALL n=1..8 (incl. even n!). */
static inline fl_f32x4_t ch_eval_cheby8_4(fl_f32x4_t x, const float w[CHEBY_ORDER])
{
    FL_ALIGN16 float xf[4], yf[4];
    fl_vstore4(xf, x);
    float c0 = xf[0], s0 = xf[1], c1 = xf[2], s1 = xf[3];
    /* T recurrence on cos */
    float t0_0 = 1.0f, t1_0 = c0, t0_1 = 1.0f, t1_1 = c1;
    /* U recurrence on cos (sin(n*theta) = U_{n-1}(cos)*sin) */
    float u0_0 = 0.0f, u1_0 = 1.0f, u0_1 = 0.0f, u1_1 = 1.0f;
    float sum_c0 = w[0] * t1_0, sum_s0 = w[0] * u1_0 * s0;
    float sum_c1 = w[0] * t1_1, sum_s1 = w[0] * u1_1 * s1;
    float two_c0 = c0 + c0, two_c1 = c1 + c1;
    uint32_t k;
    for (k = 1u; k < CHEBY_ORDER; k++) {
        float tn0 = two_c0 * t1_0 - t0_0; t0_0 = t1_0; t1_0 = tn0;
        float tn1 = two_c1 * t1_1 - t0_1; t0_1 = t1_1; t1_1 = tn1;
        float un0 = two_c0 * u1_0 - u0_0; u0_0 = u1_0; u1_0 = un0;
        float un1 = two_c1 * u1_1 - u0_1; u0_1 = u1_1; u1_1 = un1;
        sum_c0 += w[k] * tn0;
        sum_c1 += w[k] * tn1;
        sum_s0 += w[k] * (un0 * s0);
        sum_s1 += w[k] * (un1 * s1);
    }
    yf[0] = sum_c0; yf[1] = sum_s0; yf[2] = sum_c1; yf[3] = sum_s1;
    return fl_vload4(yf);
}

static void chebyshev_note_on(track_t *t, voice_t *v)
{
    uint32_t ti = (uint32_t)(t - trk);
    uint32_t vi = (uint32_t)(v - t->v);
    chebyshev_part_t *pm;
    chebyshev_vst_t *vs;
    const int16_t *p = t->p;
    float vel01;

    if (ti >= NPART)
        ti %= NPART;
    if (vi >= NVOICE)
        return;

    pm = (chebyshev_part_t *)ENG_MEM(ti);
    vs = &pm->v[vi];
    vel01 = ch_clampf((float)v->vel * (1.0f / 127.0f), 0.12f, 1.0f);

    if (!vs->inited) {
        memset(vs, 0, sizeof *vs);
        vs->inited = 1u;
        ul_tpt_smooth_snap(&vs->sm_morph, ch_clampf((float)clamp(p[P_E1], 0, 127) * (1.0f / 127.0f), 0.0f, 1.0f));
        ul_tpt_smooth_snap(&vs->sm_drv, ch_clampf((float)clamp(p[P_E2], 0, 127) * (1.0f / 127.0f), 0.0f, 1.0f));
        ul_tpt_smooth_snap(&vs->sm_oe, (float)clamp(p[P_E3], -64, 63) * (1.0f / 63.0f));
        ul_tpt_smooth_snap(&vs->sm_tilt, (float)clamp(p[P_E4], -64, 63) * (1.0f / 63.0f));
    }
#if !defined(__PI32V2__)
    /* Always reset ADAA2 & HIIR filter history on retrigger to prevent stale phase clicks */
    dsp_hiir_2x_init(&vs->hiir_l);
    dsp_hiir_2x_init(&vs->hiir_r);
    fm_adaa2_init(&vs->adaa2_l);
    fm_adaa2_init(&vs->adaa2_r);
#else
    vs->adaa1_lx1 = vs->adaa1_lF1 = 0.0f;
    vs->adaa1_rx1 = vs->adaa1_rF1 = 0.0f;
#endif

    /* Deterministic golden-ratio phase spread prevents coherent chord peak spikes */
    vs->ph1 = ch_wrap01((float)vi * 0.381966f);
    vs->ph2 = ch_wrap01(vs->ph1 + ((p[P_E6] != 0) ? 0.173f : 0.0f));
    vs->vel01 = vel01;
}

static void chebyshev_render_f32(track_t *t, voice_t *v, float *out_l, float *out_r, uint32_t n, const vmod_t *m)
{
    uint32_t ti = (uint32_t)(t - trk);
    uint32_t vi = (uint32_t)(v - t->v);
    chebyshev_part_t *pm;
    chebyshev_vst_t *vs;
    const int16_t *p = t->p;
    float fs = (float)FS;

    if (!out_l || !out_r || n == 0u || n > CTL || vi >= NVOICE)
        return;
    if (ti >= NPART)
        ti %= NPART;

    fl_audio_ftz_state_t ftz = fl_audio_ftz_enter();

    pm = (chebyshev_part_t *)ENG_MEM(ti);
    vs = &pm->v[vi];
    if (!vs->inited)
        chebyshev_note_on(t, v);

    uint32_t bank = (uint32_t)clamp(p[P_E0], 0, (int)CHEBY_BANKS - 1);
    float shape_mod = m ? ((float)(m->shape - (64 << 8)) * (0.45f / 16384.0f)) : 0.0f;
    float cut_mod   = m ? ((float)m->cutoff * (1.0f / (127.0f * 256.0f))) : 0.0f;

    float morph_tgt = ch_clampf((float)clamp(p[P_E1], 0, 127) * (1.0f / 127.0f) + shape_mod * 0.65f, 0.0f, 1.0f);
    float drv_tgt   = ch_clampf((float)clamp(p[P_E2], 0, 127) * (1.0f / 127.0f) + cut_mod * 0.35f, 0.0f, 1.25f);
    float oe_tgt    = ch_clampf((float)clamp(p[P_E3], -64, 63) * (1.0f / 63.0f), -1.0f, 1.0f);
    float tilt_tgt  = ch_clampf((float)clamp(p[P_E4], -64, 63) * (1.0f / 63.0f) + cut_mod * 0.45f, -1.0f, 1.0f);
    float env_drv   = ch_clampf((float)clamp(p[P_E5], -64, 63) * (1.0f / 63.0f), -1.0f, 1.0f);
    float det_mul   = ch_detune_mul(p[P_E6]);
    int   has_det   = (p[P_E6] != 0);
    float stereo01  = (p[P_VOICE] == V_MONO) ? 0.0f : ch_clampf((float)clamp(p[P_E7], 0, 127) * (1.0f / 127.0f), 0.0f, 1.0f);

    uint32_t base_inc = (m && m->inc) ? m->inc : pitch_inc((uint32_t)clamp(v->pitch_cur, 0, 2047));
    if (base_inc == 0u)
        base_inc = 1u;
    float dt_1x = ch_clampf((float)base_inc * (1.0f / 4294967296.0f), 1e-5f, 0.42f);
    float dt1_os = 0.5f * dt_1x;
    float dt2_os = ch_clampf(dt1_os * det_mul, 1e-5f, 0.44f);

    /* Nyquist anti-aliasing harmonic gain per order T_1..T_8 */
    FL_ALIGN16 float aa_h[CHEBY_ORDER];
    uint32_t k;
    aa_h[0] = 1.0f;
    for (k = 1u; k < CHEBY_ORDER; k++) {
        float fh = (float)(k + 1u) * dt_1x;
        if (fh >= 0.47f)
            aa_h[k] = 0.0f;
        else if (fh > 0.36f)
            aa_h[k] = (0.47f - fh) * (1.0f / 0.11f);
        else
            aa_h[k] = 1.0f;
    }
    const fl_f32x4_t v_aa0 = fl_vload4(&aa_h[0]);
    const fl_f32x4_t v_aa1 = fl_vload4(&aa_h[4]);

    float env_01 = m ? ch_clampf((float)m->envq15 * (1.0f / 32768.0f), 0.0f, 1.0f) : 1.0f;
    float g_sm = ul_tpt_smooth_G(85.0f, fs);

    /* Polyphony headroom compensation (1.0f solo, ~0.53f on 4-chord) + VOICE_FS scale */
    uint32_t n_act = 0u, vi_k;
    for (vi_k = 0u; vi_k < NVOICE; vi_k++) {
        if (t->v[vi_k].active)
            n_act++;
    }
    float poly_comp = (n_act > 1u) ? fm_rsqrtf(1.0f + 0.85f * (float)(n_act - 1u)) : 1.0f;

    /* Outer voice_amp ramp matching voice.c VOICE_FS scale (calibrated around -16.5 LUFS, peak <= 0.44) */
    float amp0 = m ? ((float)m->amp0 * (1.0f / 32768.0f)) : 1.0f;
    float amp1 = m ? ((float)m->amp1 * (1.0f / 32768.0f)) : 1.0f;
    float d_amp = (amp1 - amp0) / (float)n;
    float env_cur = amp0;
    float d_env = d_amp;
    float vfs_scale = (float)VOICE_FS * (1.0f / 32768.0f) * 0.54f * poly_comp;
    float pan_sgn = (vi & 1u) ? 1.0f : -1.0f;

    float ph1 = vs->ph1;
    float ph2 = vs->ph2;
    float dc_xl = vs->dc_xl, dc_yl = vs->dc_yl;
    float dc_xr = vs->dc_xr, dc_yr = vs->dc_yr;
    float pre_sat = 1.0f, inv_pre_tanh = 1.0f, tri_mix = 0.0f;
    FL_ALIGN16 float w[CHEBY_ORDER] = { 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f };
    (void)env_01;
    uint32_t i;

    for (i = 0u; i < n; i++) {
        /* 4-sample control decimation for smoothers, pre-sat & Chebyshev weights (~4x fewer exp2/pow/tanh) */
        if ((i & 3u) == 0u) {
            float env_s = ch_clampf(env_cur, 0.0f, 1.0f);
            env_cur += d_env * 4.0f;
            float g_sm4 = ch_clampf(g_sm * 4.0f, 0.0f, 0.99f);
            float morph_cur = ch_clampf(ul_tpt_smooth_step(&vs->sm_morph, morph_tgt, g_sm4), 0.0f, 1.0f);
            float drv_cur   = ch_clampf(ul_tpt_smooth_step(&vs->sm_drv, drv_tgt, g_sm4), 0.0f, 1.25f);
            float oe_cur    = ch_clampf(ul_tpt_smooth_step(&vs->sm_oe, oe_tgt, g_sm4), -1.0f, 1.0f);
            float tilt_cur  = ch_clampf(ul_tpt_smooth_step(&vs->sm_tilt, tilt_tgt, g_sm4), -1.0f, 1.0f);

            float drv_eff = ch_clampf(drv_cur + env_drv * (env_s * (0.65f + 0.35f * vs->vel01) - 0.12f), 0.02f, 1.35f);
            pre_sat = 0.55f + 2.35f * drv_eff * drv_eff;
            inv_pre_tanh = 1.0f / fm_tanhf(pre_sat);
            tri_mix = ch_clampf((drv_eff - 0.18f) * 0.36f, 0.0f, 0.32f);

            float mf = morph_cur * (float)(CHEBY_SNAPS - 1u);
            uint32_t s0 = (uint32_t)mf;
            if (s0 >= CHEBY_SNAPS - 1u)
                s0 = CHEBY_SNAPS - 2u;
            uint32_t s1 = s0 + 1u;
            float frac = mf - (float)s0;

            float odd_g  = (oe_cur > 0.0f) ? (1.0f - 0.72f * oe_cur) : (1.0f + 0.35f * (-oe_cur));
            float even_g = (oe_cur < 0.0f) ? (1.0f - 0.92f * (-oe_cur)) : (1.0f + 0.65f * oe_cur);
            float drv_bloom = ch_clampf(0.18f + 0.92f * drv_eff, 0.12f, 1.15f);

            float sl_step = fm_exp2f(tilt_cur * 0.24f);
            float sl0 = fm_exp2f(tilt_cur * (-1.5f * 0.24f));
            float bl_step = fm_powf(drv_bloom, 0.26f);
            float sl1 = sl0 * sl_step, sl2 = sl1 * sl_step, sl3 = sl2 * sl_step;
            float sl4 = sl3 * sl_step, sl5 = sl4 * sl_step, sl6 = sl5 * sl_step, sl7 = sl6 * sl_step;
            float bl1 = bl_step, bl2 = bl1 * bl_step, bl3 = bl2 * bl_step;
            float bl4 = bl3 * bl_step, bl5 = bl4 * bl_step, bl6 = bl5 * bl_step, bl7 = bl6 * bl_step;
            FL_ALIGN16 float g_scale0[4] = { (0.35f + 0.65f * odd_g) * sl0, even_g * sl1 * bl1, odd_g * sl2 * bl2, even_g * sl3 * bl3 };
            FL_ALIGN16 float g_scale1[4] = { odd_g * sl4 * bl4, even_g * sl5 * bl5, odd_g * sl6 * bl6, even_g * sl7 * bl7 };

            const fl_f32x4_t v_frac = fl_vsplat4(frac);
            fl_f32x4_t a0_0 = fl_vloadu4(&CHEBY_TABLES[bank][s0][0]);
            fl_f32x4_t a1_0 = fl_vloadu4(&CHEBY_TABLES[bank][s1][0]);
            fl_f32x4_t a0_1 = fl_vloadu4(&CHEBY_TABLES[bank][s0][4]);
            fl_f32x4_t a1_1 = fl_vloadu4(&CHEBY_TABLES[bank][s1][4]);
            fl_f32x4_t vw0 = fl_vmul4(fl_vfma4(v_frac, fl_vsub4(a1_0, a0_0), a0_0), fl_vmul4(fl_vload4(g_scale0), v_aa0));
            fl_f32x4_t vw1 = fl_vmul4(fl_vfma4(v_frac, fl_vsub4(a1_1, a0_1), a0_1), fl_vmul4(fl_vload4(g_scale1), v_aa1));
            float w_sq = fl_vhsum4(fl_vfma4(vw0, vw0, fl_vmul4(vw1, vw1)));
            fl_f32x4_t v_wnorm = fl_vsplat4(fm_rsqrtf(w_sq + 0.06f) * 1.15f);
            fl_vstore4(&w[0], fl_vmul4(vw0, v_wnorm));
            fl_vstore4(&w[4], fl_vmul4(vw1, v_wnorm));
        }

        /* 2x Oversampled Sine/Tri Core + 4-lane Fast Tanh + Chebyshev T_1..T_8 + ADAA2 */
        float os_l[2], os_r[2];
        float side_w = stereo01 * 0.58f;
        float side_norm = (stereo01 > 0.002f) ? fm_rsqrtf(1.0f + side_w * side_w * 0.85f) : 1.0f;

        float ph1_0 = ch_wrap01(ph1 + dt1_os);
        float ph1_1 = ch_wrap01(ph1_0 + dt1_os);
        ph1 = ph1_1;
        FL_ALIGN16 float qph1[4] = { ph1_0 + 0.25f, ph1_0, ph1_1 + 0.25f, ph1_1 };
        fl_f32x4_t v_sc1 = fl_vsin_turns4(fl_vload4(qph1));
        if (tri_mix > 0.001f) {
            FL_ALIGN16 float sc1[4];
            fl_vstore4(sc1, v_sc1);
            float tc0 = fm_tri_blamp(ch_wrap01(ph1_0 + 0.25f), dt1_os);
            float ts0 = fm_tri_blamp(ph1_0, dt1_os);
            float tc1 = fm_tri_blamp(ch_wrap01(ph1_1 + 0.25f), dt1_os);
            float ts1 = fm_tri_blamp(ph1_1, dt1_os);
            sc1[0] += tri_mix * (tc0 - sc1[0]);
            sc1[1] += tri_mix * (ts0 - sc1[1]);
            sc1[2] += tri_mix * (tc1 - sc1[2]);
            sc1[3] += tri_mix * (ts1 - sc1[3]);
            v_sc1 = fl_vload4(sc1);
        }
        if (has_det) {
            float ph2_0 = ch_wrap01(ph2 + dt2_os);
            float ph2_1 = ch_wrap01(ph2_0 + dt2_os);
            ph2 = ph2_1;
            FL_ALIGN16 float qph2[4] = { ph2_0 + 0.25f, ph2_0, ph2_1 + 0.25f, ph2_1 };
            fl_f32x4_t v_sc2 = fl_vsin_turns4(fl_vload4(qph2));
            if (tri_mix > 0.001f) {
                FL_ALIGN16 float sc2[4];
                fl_vstore4(sc2, v_sc2);
                float tc0 = fm_tri_blamp(ch_wrap01(ph2_0 + 0.25f), dt2_os);
                float ts0 = fm_tri_blamp(ph2_0, dt2_os);
                float tc1 = fm_tri_blamp(ch_wrap01(ph2_1 + 0.25f), dt2_os);
                float ts1 = fm_tri_blamp(ph2_1, dt2_os);
                sc2[0] += tri_mix * (tc0 - sc2[0]);
                sc2[1] += tri_mix * (ts0 - sc2[1]);
                sc2[2] += tri_mix * (tc1 - sc2[2]);
                sc2[3] += tri_mix * (ts1 - sc2[3]);
                v_sc2 = fl_vload4(sc2);
            }
            v_sc1 = fl_vfma4(fl_vsplat4(0.66f), v_sc1, fl_vmul4(fl_vsplat4(0.34f), v_sc2));
        }

        /* Single 4-lane pre-saturator + strict [-0.999, 0.999] clamp before Chebyshev T_1..T_8 */
        fl_f32x4_t v_x = fl_vclamp4(
            fl_vmul4(fl_vfast_tanh4(fl_vmul4(v_sc1, fl_vsplat4(pre_sat))), fl_vsplat4(inv_pre_tanh)),
            fl_vsplat4(-0.999f), fl_vsplat4(0.999f));
        FL_ALIGN16 float y_out[4];
        fl_vstore4(y_out, ch_eval_cheby8_4(v_x, w));

        if (stereo01 > 0.002f) {
            float y_side0 = y_out[1] * side_w * pan_sgn;
            float y_side1 = y_out[3] * side_w * pan_sgn;
#if !defined(__PI32V2__)
            os_l[0] = fm_tanh_adaa2((y_out[0] + y_side0) * side_norm * 1.52f, &vs->adaa2_l);
            os_r[0] = fm_tanh_adaa2((y_out[0] - y_side0) * side_norm * 1.52f, &vs->adaa2_r);
            os_l[1] = fm_tanh_adaa2((y_out[2] + y_side1) * side_norm * 1.52f, &vs->adaa2_l);
            os_r[1] = fm_tanh_adaa2((y_out[2] - y_side1) * side_norm * 1.52f, &vs->adaa2_r);
#else
            os_l[0] = fm_tanh_adaa1((y_out[0] + y_side0) * side_norm * 1.52f, &vs->adaa1_lx1, &vs->adaa1_lF1);
            os_r[0] = fm_tanh_adaa1((y_out[0] - y_side0) * side_norm * 1.52f, &vs->adaa1_rx1, &vs->adaa1_rF1);
            os_l[1] = fm_tanh_adaa1((y_out[2] + y_side1) * side_norm * 1.52f, &vs->adaa1_lx1, &vs->adaa1_lF1);
            os_r[1] = fm_tanh_adaa1((y_out[2] - y_side1) * side_norm * 1.52f, &vs->adaa1_rx1, &vs->adaa1_rF1);
#endif
        } else {
#if !defined(__PI32V2__)
            os_l[0] = os_r[0] = fm_tanh_adaa2(y_out[0] * 1.52f, &vs->adaa2_l);
            os_l[1] = os_r[1] = fm_tanh_adaa2(y_out[2] * 1.52f, &vs->adaa2_l);
#else
            os_l[0] = os_r[0] = fm_tanh_adaa1(y_out[0] * 1.52f, &vs->adaa1_lx1, &vs->adaa1_lF1);
            os_l[1] = os_r[1] = fm_tanh_adaa1(y_out[2] * 1.52f, &vs->adaa1_lx1, &vs->adaa1_lF1);
#endif
        }

#if !defined(__PI32V2__)
        float y_l_1x = dsp_hiir_2x_down(&vs->hiir_l, os_l[0], os_l[1]);
        float y_r_1x = (stereo01 > 0.002f) ? dsp_hiir_2x_down(&vs->hiir_r, os_r[0], os_r[1]) : y_l_1x;
#else
        float y_l_1x = 0.5f * (os_l[0] + os_l[1]);
        float y_r_1x = 0.5f * (os_r[0] + os_r[1]);
#endif

        /* DC Blocker (18 Hz corner) */
        float dc_l = y_l_1x - dc_xl + 0.9965f * dc_yl;
        dc_xl = y_l_1x;
        dc_yl = dc_l;

        float dc_r = y_r_1x - dc_xr + 0.9965f * dc_yr;
        dc_xr = y_r_1x;
        dc_yr = dc_r;

        /* Soft post-DC headroom guard (tames HIIR/DC transient overshoot cleanly) */
        float out_lf = fm_tanhf(dc_l * 1.10f) * 0.92f;
        float out_rf = (stereo01 > 0.002f) ? (fm_tanhf(dc_r * 1.10f) * 0.92f) : out_lf;

        float amp_cur = amp0 + d_amp * (float)i;
        float g_voice = amp_cur * vfs_scale;

        out_l[i] += out_lf * g_voice;
        out_r[i] += out_rf * g_voice;
    }

    vs->ph1   = ph1;
    vs->ph2   = ph2;
    vs->dc_xl = ch_flushf(dc_xl);
    vs->dc_yl = ch_flushf(dc_yl);
    vs->dc_xr = ch_flushf(dc_xr);
    vs->dc_yr = ch_flushf(dc_yr);
    fl_audio_ftz_leave(ftz);
}

static void chebyshev_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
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
    chebyshev_render_f32(t, v, fl, fr, n, m);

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

/* 26 Curated Musical CHEBYSHEV Presets (ZERO "INIT"):
 * {BANK, MORPH, DRIVE, ODD/EVEN, TILT, ENV->DRV, DETUNE, STEREO W}, {A,D,S,R}, fenv, mono, FX, PAT */
static const preset_t CHEBYSHEV_PRESETS[N_CHEBYSHEV_PRESETS] = {
    { "POLY BELL",     { CHEBY_BANK_METAL,   38,  68, -12,  16,  38,  14,  68 }, {  0, 96,  86, 78 }, 22, 0, FX(0, 24, 34, 72), PAT(7)  },
    { "CHEBYSHEV BRASS",   { CHEBY_BANK_HARM,    44,  64,  18,  14,  48,  12,  46 }, { 10, 86, 114, 44 }, 28, 0, FX(2, 20, 22, 48), PAT(4)  },
    { "EP TINES",      { CHEBY_BANK_METAL,   14,  42,   8,   6,  42,   6,  54 }, {  0, 92,  76, 62 }, 20, 0, FX(0, 28, 24, 56), PAT(6)  },
    { "WEST SHAPER",   { CHEBY_BANK_HARM,    92,  92, -18,  22,  52,  16,  58 }, {  0, 88,  82, 48 }, 34, 0, FX(4, 22, 28, 52), PAT(3)  },
    { "VOWEL MORPH",   { CHEBY_BANK_VOCAL,   54,  58,   6,   8,  32,  14,  74 }, { 18, 92, 116, 62 }, 24, 0, FX(0, 32, 30, 68), PAT(5)  },
    { "ORGAN HARMONICS",    { CHEBY_BANK_ORGAN,   36,  46,  14,   4,   8,   8,  52 }, {  0, 84, 120, 36 }, 12, 0, FX(0, 30, 18, 50), PAT(6)  },
    { "SILKY LEAD",    { CHEBY_BANK_HARM,    28,  54, -22, -10,  28,  10,  42 }, {  4, 86, 112, 44 }, 20, 1, FX(0, 22, 28, 52), PAT(4)  },
    { "FM CLAVINET",      { CHEBY_BANK_METAL,   68,  78, -28,  20,  56,   0,  38 }, {  0, 86,  66, 36 }, 34, 0, FX(2, 16, 20, 40), PAT(3)  },

    { "HOLLOW REED",   { CHEBY_BANK_HARM,    82,  76, -38,  -4,  30,   4,  34 }, {  8, 86, 114, 44 }, 22, 1, FX(0, 16, 22, 48), PAT(4)  },
    { "HARMONIC BASS",     { CHEBY_BANK_HARM,    48,  76, -16, -18,  46,   8,  12 }, {  0, 76,  92, 28 }, 32, 1, FX(6,  8,  8, 18), PAT(2)  },
    { "CRYSTAL PAD",   { CHEBY_BANK_METAL,   52,  38,  24,  26,  24,  22,  96 }, { 38, 96, 120, 84 }, 16, 0, FX(0, 42, 36, 82), PAT(5)  },
    { "ACID SHAPER",   { CHEBY_BANK_HARM,   110, 108,  26,  18,  58,   0,  20 }, {  0, 74,  78, 24 }, 42, 1, FX(10,12, 20, 26), PAT(1)  },
    { "BAMBOO MARIMBA",   { CHEBY_BANK_METAL,    8,  44, -36, -12,  40,   0,  48 }, {  0, 90,  54, 42 }, 26, 0, FX(0, 14, 24, 48), PAT(12) },
    { "KOTO HARMONICS",     { CHEBY_BANK_METAL,   74,  68,  -8,  18,  50,   6,  52 }, {  0, 96,  84, 58 }, 30, 0, FX(0, 18, 28, 56), PAT(3)  },
    { "SITAR BUZZ",    { CHEBY_BANK_METAL,  118,  98,  12,  28,  42,  28,  58 }, {  2, 92,  86, 56 }, 28, 1, FX(4, 18, 32, 58), PAT(4)  },
    { "ERHU HARMONICS",     { CHEBY_BANK_VOCAL,   66,  62, -24,  12,  34,  10,  44 }, { 20, 88, 116, 48 }, 22, 1, FX(0, 20, 26, 54), PAT(4)  },

    { "CHOIR MORPH",   { CHEBY_BANK_VOCAL,   36,  44,  10,  -6,  20,  20,  88 }, { 32, 96, 120, 78 }, 14, 0, FX(0, 38, 32, 78), PAT(5)  },
    { "DUB CHORD",     { CHEBY_BANK_ORGAN,   54,  68, -14, -20,  44,  16,  72 }, {  0, 92,  84, 62 }, 30, 0, FX(2, 26, 44, 72), PAT(6)  },
    { "CHURCH ORGAN",   { CHEBY_BANK_ORGAN,   88,  78,  20,  12,   8,  14,  68 }, {  2, 88, 122, 46 }, 10, 0, FX(0, 24, 20, 72), PAT(6)  },
    { "GLASS PLUCK",   { CHEBY_BANK_METAL,   48,  60,  18,  24,  46,   8,  64 }, {  0, 96,  84, 62 }, 28, 0, FX(0, 22, 32, 64), PAT(3)  },
    { "SOLO FLUTE",    { CHEBY_BANK_VOCAL,   10,  46, -44,  -8,  22,   4,  32 }, { 14, 88, 114, 44 }, 16, 1, FX(0, 16, 24, 54), PAT(4)  },
    { "CYBER LEAD",    { CHEBY_BANK_HARM,   116,  96,  22,  26,  48,  24,  64 }, {  2, 84, 108, 42 }, 32, 1, FX(6, 26, 30, 48), PAT(13) },
    { "SUB OCTAVE",    { CHEBY_BANK_ORGAN,    6,  54, -34, -36,  28,   0,   8 }, {  0, 80,  96, 30 }, 24, 1, FX(6,  6,  4, 16), PAT(8)  },
    { "STEEL DRUM",    { CHEBY_BANK_METAL,   86,  66,  32,  14,  50,  12,  56 }, {  0, 96,  82, 54 }, 26, 0, FX(0, 20, 28, 54), PAT(12) },

    { "WARM STRINGS",  { CHEBY_BANK_HARM,    34,  46,   8,  -8,  18,  24,  86 }, { 34, 94, 120, 76 }, 14, 0, FX(0, 38, 26, 74), PAT(5)  },
    { "NEON KEYS",     { CHEBY_BANK_VOCAL,   84,  68,  28,  16,  42,  12,  66 }, {  0, 90,  84, 56 }, 26, 0, FX(0, 28, 28, 60), PAT(6)  },
};

static const char *const CHEBYSHEV_CAT[N_CHEBYSHEV_PRESETS] = {
    "KEYS",   "BRASS",  "KEYS",   "LEAD",   "VOCAL",  "ORGAN",  "LEAD",   "KEYS",
    "WIND",   "BASS",   "PAD",    "BASS",   "PERC",   "PLUCK",  "PLUCK",  "STRING",
    "VOCAL",  "CHORD",  "ORGAN",  "PLUCK",  "WIND",   "LEAD",   "BASS",   "PERC",
    "STRING", "KEYS"
};
_Static_assert(NELEM(CHEBYSHEV_CAT) == NELEM(CHEBYSHEV_PRESETS), "CHEBYSHEV_CAT matches presets");

static const engine_t ENG_CHEBYSHEV = {
    .name       = "CHEBYSHEV",
    .page_title = { "SHAPER", "HARMONICS" },
    .edit = {
        { "BANK",     F_ENUM,  0,   CHEBY_BANKS - 1, 0, N_CHEBYSHEV_BANK, 0 },
        { "MORPH",    F_PCT,   0,   127,            36, 0,                0 },
        { "DRIVE",    F_PCT,   0,   127,            48, 0,                0 },
        { "ODD/EVEN", F_BIPCT,-64,   63,             0, 0,                0 },
        { "TILT",     F_BIPCT,-64,   63,             0, 0,                0 },
        { "ENV->DRV", F_BIPCT,-64,   63,            28, 0,                0 },
        { "DETUNE",   F_BIPCT,-64,   63,            10, 0,                0 },
        { "STEREO W", F_PCT,   0,   127,            48, 0,                0 },
    },
    .presets  = CHEBYSHEV_PRESETS,
    .npresets = NELEM(CHEBYSHEV_PRESETS),
    .knob     = { P_E1, P_E2, P_E4, P_E5 },
    .poly     = NVOICE,
    .mem      = (uint16_t)sizeof(chebyshev_part_t),
    .keep     = 0u,
    .note_on  = chebyshev_note_on,
    .render   = chebyshev_render,
};

#endif /* UNLEASHED_ENG_CHEBYSHEV_C */
