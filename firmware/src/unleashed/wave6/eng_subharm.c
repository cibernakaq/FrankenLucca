/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * #75 SUBHARM (ENG_SUBHARM, ENGI_SUBHARM = 75u):
 *   Mixtur-Trautonium & Subharmonicon Undertone Polyrhythmic Synthesizer
 *
 *   DSP Architecture:
 *     1. Primary PolyBLEP Saw/Pulse Master Oscillator + 4 Parallel Subharmonic Dividers:
 *        - Phase-locked integer division f0/N1 .. f0/N4 (N = 1..16) across 16 curated
 *          Undertone Major/Minor, Pelog, Slendro, Bhairav, Just & Polyrhythm sets
 *        - Continuous WAVEFORM morph (PolyBLEP Saw -> Asymmetric Trautonium -> Narrow Pulse)
 *     2. 3-Band Trautonium Parallel Formant Resonator Bank:
 *        - Dual resonant ZDF SVF formant peaks (FORMNT 1, FORMNT 2 + RESO) plus
 *          pitch-tracked warm body resonator
 *     3. Warm Telefunken Tube Saturation (DRIVE) + ADAA1 headroom limiting
 *     4. Mono-Compatible Stereo Subharmonic Spread (SPREAD) across dividers 1..4
 *
 *   Zero heap allocations, zero libm calls (uses dsp_float.h), NaN/denormal guarded,
 *   native ENG_RENDER_F32 float32 + legacy int32 .render wrapper,
 *   sizeof(subharm_part_t) <= 16384 B.
 */
#ifndef UNLEASHED_ENG_SUBHARM_C
#define UNLEASHED_ENG_SUBHARM_C

#include "../dsp_float.h"
#include "../../fl_simd.h"
#include "../ul_vapro_wdf.h"
#include "../ul_dsp_compat.h"

#ifndef ENGI_SUBHARM
#define ENGI_SUBHARM 75u
#endif

#define SH_MIX_N          16u
#define SH_SUB_N           4u
#define N_SUBHARM_PRESETS 38u

static const char *const N_SH_DIV_SET[SH_MIX_N] = {
    "OCT+5TH", "UND MAJ", "UND MIN", "SUB 248",
    "PELOG",   "SLENDRO", "BHAIRAV", "JUST 4",
    "POLY 35", "POLY 57", "BELL 7",  "CHORAL",
    "CATHDRL", "KOTO 5",  "SUS 4",   "DARK 16"
};

/* 4 parallel integer subharmonic dividers N1..N4 in 1..16 */
static const uint8_t SH_DIV_RATIOS[SH_MIX_N][SH_SUB_N] = {
    { 2u,  3u,  4u,  6u }, /* 0  OCT+5TH: classic Mixtur-Trautonium octave + fifths */
    { 4u,  5u,  6u,  8u }, /* 1  UND MAJ: Oskar Sala undertone major/minor inversion */
    { 3u,  4u,  5u,  6u }, /* 2  UND MIN: Just 6:5:4:3 undertone minor triad */
    { 2u,  4u,  8u, 16u }, /* 3  SUB 248: 4-octave subharmonic stack */
    { 3u,  5u,  7u, 11u }, /* 4  PELOG:   Javanese Pelog prime undertone bell mixture */
    { 2u,  5u,  7u,  9u }, /* 5  SLENDRO: Slendro equidistant undertone cluster */
    { 3u,  5u,  8u, 12u }, /* 6  BHAIRAV: Hindustani Bhairav drone undertone ratios */
    { 2u,  3u,  4u,  5u }, /* 7  JUST 4:  First 4 harmonic undertones */
    { 3u,  4u,  5u,  7u }, /* 8  POLY 35: Subharmonicon 3:4:5:7 polyrhythmic ratios */
    { 5u,  6u,  7u,  9u }, /* 9  POLY 57: Subharmonicon 5:6:7:9 dark undertone chord */
    { 4u,  7u,  9u, 11u }, /* 10 BELL 7:  Inharmonic bell / metallic Trautonium */
    { 2u,  4u,  5u, 10u }, /* 11 CHORAL:  Warm vocal subharmonic choir */
    { 1u,  2u,  3u,  4u }, /* 12 CATHDRL: Organ principal + 8'+16'+quint mixture */
    { 2u,  3u,  6u,  9u }, /* 13 KOTO 5:  Japanese pentatonic undertone stack */
    { 2u,  3u,  4u,  9u }, /* 14 SUS 4:   Suspended fourths/fifths harmonic bed */
    { 6u,  8u, 12u, 16u }, /* 15 DARK 16: Subterranean cinema drone dividers */
};

typedef struct {
    uint8_t custom_en;
    uint8_t div[SH_SUB_N];   /* 1..16 */
    uint8_t lvl[SH_SUB_N];   /* 0..127 (100 = 1.0x legacy weight) */
} subharm_trk_cfg_t;

static subharm_trk_cfg_t subharm_trk_cfg[NTRK];

static void ul_subharm_reset(uint32_t ti)
{
    uint32_t t = ti % NTRK;
    subharm_trk_cfg[t].custom_en = 0u;
    subharm_trk_cfg[t].div[0] = 2u; subharm_trk_cfg[t].div[1] = 3u;
    subharm_trk_cfg[t].div[2] = 4u; subharm_trk_cfg[t].div[3] = 6u;
    subharm_trk_cfg[t].lvl[0] = 100u; subharm_trk_cfg[t].lvl[1] = 100u;
    subharm_trk_cfg[t].lvl[2] = 100u; subharm_trk_cfg[t].lvl[3] = 100u;
}

static void ul_subharm_set_cfg(uint32_t ti, uint8_t en, const uint8_t div4[4], const uint8_t lvl4[4])
{
    uint32_t t = ti % NTRK, k;
    subharm_trk_cfg[t].custom_en = en ? 1u : 0u;
    if (div4) {
        for (k = 0u; k < SH_SUB_N; k++) {
            uint8_t d = div4[k];
            subharm_trk_cfg[t].div[k] = d < 1u ? 1u : (d > 16u ? 16u : d);
        }
    }
    if (lvl4) {
        for (k = 0u; k < SH_SUB_N; k++)
            subharm_trk_cfg[t].lvl[k] = lvl4[k] > 127u ? 127u : lvl4[k];
    }
}

typedef struct {
    float           ph_main;
    float           ph_sub[SH_SUB_N];
    float           vel01;
    uint8_t         inited;
    uint8_t         rsv[3];

    /* 3-band Trautonium parallel formant resonator states (L/R stereo) */
    float           f1_s1_l, f1_s2_l, f1_s1_r, f1_s2_r;
    float           f2_s1_l, f2_s2_l, f2_s1_r, f2_s2_r;
    float           f3_s1_l, f3_s2_l, f3_s1_r, f3_s2_r;

    /* DC blocker & ADAA1 tube saturation state */
    float           dc_xl, dc_yl;
    float           dc_xr, dc_yr;
    float           adaa_l_x1, adaa_l_F1;
    float           adaa_r_x1, adaa_r_F1;

    /* TPT parameter smoothers */
    ul_tpt_smooth_t sm_sub;
    ul_tpt_smooth_t sm_f1;
    ul_tpt_smooth_t sm_f2;
    ul_tpt_smooth_t sm_wave;
} subharm_vst_t;

typedef struct {
    subharm_vst_t v[NVOICE];
} subharm_part_t;

#ifdef ENG_MEM_FITS
ENG_MEM_FITS("SUBHARM", sizeof(subharm_part_t));
#else
_Static_assert(sizeof(subharm_part_t) <= 16384u, "SUBHARM state over 16384 B");
#endif

static inline float sh_clampf(float x, float lo, float hi)
{
    return x < lo ? lo : (x > hi ? hi : x);
}

static inline float sh_flushf(float x)
{
    if (!(x >= -16.0f && x <= 16.0f))
        return 0.0f;
    return fm_flush(x);
}

static inline float sh_wrap01(float x)
{
    x -= fm_floorf(x);
    if (x < 0.0f) x += 1.0f;
    if (x >= 1.0f) x -= 1.0f;
    return x;
}

/* Bandlimited PolyBLEP Sawtooth -> Square -> Narrow Pulse Trautonium oscillator */
static inline float sh_osc_blep(float ph, float dt, float wave01)
{
    float dtc = sh_clampf(dt, 1e-6f, 0.45f);
    float saw = 2.0f * ph - 1.0f;
    if (ph < dtc)
        saw -= fm_blep_after(ph / dtc);
    else if (ph > 1.0f - dtc)
        saw -= fm_blep_before((ph - 1.0f) / dtc);

    if (wave01 <= 0.02f)
        return saw;

    float pw = (wave01 <= 0.5f) ? 0.50f : (0.50f - 0.34f * ((wave01 - 0.5f) * 2.0f));
    float pulse = ((ph < pw) ? 1.0f : 0.0f) - pw;
    /* Rising edge at ph = 0 */
    if (ph < dtc)
        pulse += fm_blep_after(ph / dtc);
    else if (ph > 1.0f - dtc)
        pulse += fm_blep_before((ph - 1.0f) / dtc);
    /* Falling edge at ph = pw */
    {
        float dp = ph - pw;
        if (dp < -0.5f) dp += 1.0f;
        else if (dp > 0.5f) dp -= 1.0f;
        if (dp >= 0.0f && dp < dtc)
            pulse -= fm_blep_after(dp / dtc);
        else if (dp < 0.0f && dp > -dtc)
            pulse -= fm_blep_before(dp / dtc);
    }
    float sq_norm = pulse * 1.16f;

    if (wave01 <= 0.5f) {
        float w = wave01 * 2.0f;
        float hyb = 0.45f * saw + 0.55f * sq_norm;
        return saw + w * (hyb - saw);
    }
    {
        float w = (wave01 - 0.5f) * 2.0f;
        float hyb = 0.45f * saw + 0.55f * sq_norm;
        float narrow = pulse * 1.48f;
        return hyb + w * (narrow - hyb);
    }
}

static inline void sh_svf_coef(float fc_hz, float fs, float k_damp, float *a1, float *a2, float *a3)
{
    float fc = sh_clampf(fc_hz, 24.0f, fs * 0.43f);
    float g = fm_tanf(FM_PI * fc / fs);
    float k = sh_clampf(k_damp, 0.12f, 2.2f);
    float d = 1.0f / (1.0f + g * (g + k));
    *a1 = d;
    *a2 = g * d;
    *a3 = g * (*a2);
}

static inline void sh_svf_step(float in, float a1, float a2, float a3,
                               float *s1, float *s2, float *lp, float *bp)
{
    float v3 = in - *s2;
    float v1 = a1 * (*s1) + a2 * v3;
    float v2 = (*s2) + a2 * (*s1) + a3 * v3;
    *s1 = sh_clampf(2.0f * v1 - *s1, -8.0f, 8.0f);
    *s2 = sh_clampf(2.0f * v2 - *s2, -8.0f, 8.0f);
    *bp = v1;
    *lp = v2;
}

static void subharm_note_on(track_t *t, voice_t *v)
{
    uint32_t ti = (uint32_t)(t - trk);
    uint32_t vi = (uint32_t)(v - t->v);
    subharm_part_t *pm;
    subharm_vst_t *vs;
    const int16_t *p = t->p;
    float ph0;
    uint32_t k;

    if (ti >= NPART)
        ti %= NPART;
    if (vi >= NVOICE)
        return;

    pm = (subharm_part_t *)ENG_MEM(ti);
    vs = &pm->v[vi];

    if (!vs->inited) {
        memset(vs, 0, sizeof *vs);
        vs->inited = 1u;
        ul_tpt_smooth_snap(&vs->sm_sub,  (float)clamp(p[P_E0], 0, 127) * (1.0f / 127.0f));
        ul_tpt_smooth_snap(&vs->sm_f1,   (float)clamp(p[P_E2], 0, 127) * (1.0f / 127.0f));
        ul_tpt_smooth_snap(&vs->sm_f2,   (float)clamp(p[P_E3], 0, 127) * (1.0f / 127.0f));
        ul_tpt_smooth_snap(&vs->sm_wave, (float)clamp(p[P_E5], 0, 127) * (1.0f / 127.0f));
    }

    /* Deterministic per-voice phase stagger keeps 4-note chords saturation-free */
    ph0 = sh_wrap01((float)(vi & 7u) * 0.137f);
    vs->ph_main = ph0;
    for (k = 0u; k < SH_SUB_N; k++)
        vs->ph_sub[k] = sh_wrap01(ph0 + (float)k * 0.09f);
    vs->vel01 = sh_clampf((float)v->vel * (1.0f / 127.0f), 0.14f, 1.0f);
}

static void subharm_render_f32(track_t *t, voice_t *v, float *out_l, float *out_r, uint32_t n, const vmod_t *m)
{
    uint32_t ti = (uint32_t)(t - trk);
    uint32_t vi = (uint32_t)(v - t->v);
    subharm_part_t *pm;
    subharm_vst_t *vs;
    const int16_t *p = t->p;
    float fs = (float)FS;

    if (!out_l || !out_r || n == 0u || n > CTL || vi >= NVOICE)
        return;
    if (ti >= NPART)
        ti %= NPART;

    pm = (subharm_part_t *)ENG_MEM(ti);
    vs = &pm->v[vi];
    if (!vs->inited)
        subharm_note_on(t, v);

    float at01 = (float)clamp((int)t->at, 0, 127) * (1.0f / 127.0f);
    float mw01 = (float)clamp((int)t->mw, 0, 127) * (1.0f / 127.0f);
    float cut_mod = m ? ((float)m->cutoff * (1.0f / (127.0f * 256.0f))) : 0.0f;
    float shp_mod = m ? ((float)(m->shape - (64 << 8)) * (0.55f / 16384.0f)) : 0.0f;

    float sub_tgt  = sh_clampf((float)clamp(p[P_E0], 0, 127) * (1.0f / 127.0f), 0.0f, 1.0f);
    uint32_t div_set = (uint32_t)clamp(p[P_E1], 0, (int)SH_MIX_N - 1);
    float f1_tgt   = sh_clampf((float)clamp(p[P_E2], 0, 127) * (1.0f / 127.0f) + 0.55f * cut_mod + 0.22f * at01, 0.0f, 1.25f);
    float f2_tgt   = sh_clampf((float)clamp(p[P_E3], 0, 127) * (1.0f / 127.0f) + 0.42f * cut_mod + 0.18f * mw01, 0.0f, 1.25f);
    float reso01   = sh_clampf((float)clamp(p[P_E4], 0, 127) * (1.0f / 127.0f), 0.0f, 1.0f);
    float wave_tgt = sh_clampf((float)clamp(p[P_E5], 0, 127) * (1.0f / 127.0f) + shp_mod, 0.0f, 1.0f);
    float drive01  = sh_clampf((float)clamp(p[P_E6], 0, 127) * (1.0f / 127.0f) + 0.20f * at01, 0.0f, 1.0f);
    float spread01 = (p[P_VOICE] == V_MONO) ? 0.0f : sh_clampf((float)clamp(p[P_E7], 0, 127) * (1.0f / 127.0f), 0.0f, 1.0f);

    /* Pitch tracking from m->pitch16 / m->inc / m->fine */
    uint32_t inc;
    if (m && m->inc)
        inc = m->inc;
    else {
        int32_t p16 = m ? clamp(m->pitch16, 0, 2047) : clamp(v->pitch_cur, 0, 2047);
        inc = pitch_inc((uint32_t)p16);
    }
    if (m && m->fine)
        inc += (uint32_t)((int32_t)(inc >> 12) * m->fine);
    if (inc == 0u)
        inc = 1u;

    float dt = sh_clampf((float)inc * (1.0f / 4294967296.0f), 1e-5f, 0.44f);
    float f0_hz = dt * fs;

    /* Subharmonic divider increments f0 / N1..N4 */
    float dt_sub[SH_SUB_N];
    float sub_w[SH_SUB_N];
    float sub_pan_l[SH_SUB_N];
    float sub_pan_r[SH_SUB_N];
    static const float PAN_OFS[SH_SUB_N] = { -0.78f, 0.78f, -0.38f, 0.38f };
    static const float SUB_WEIGHT[SH_SUB_N] = { 0.38f, 0.28f, 0.20f, 0.14f };
    uint32_t k;
    const subharm_trk_cfg_t *shc = &subharm_trk_cfg[ti % NTRK];
    for (k = 0u; k < SH_SUB_N; k++) {
        float nk = shc->custom_en
                       ? (float)(shc->div[k] < 1u ? 1u : (shc->div[k] > 16u ? 16u : shc->div[k]))
                       : (float)SH_DIV_RATIOS[div_set][k];
        float lw = shc->custom_en ? ((float)shc->lvl[k] * 0.01f) : 1.0f;
        dt_sub[k] = dt / nk;
        sub_w[k]  = SUB_WEIGHT[k] * lw;
        float p_val = 0.5f + 0.44f * spread01 * PAN_OFS[k];
        sub_pan_l[k] = fm_cosf(p_val * (0.5f * FM_PI));
        sub_pan_r[k] = fm_sinf(p_val * (0.5f * FM_PI));
    }

    float g_sm = ul_tpt_smooth_G(85.0f, fs);
    float a0 = m ? ((float)m->amp0 * (1.0f / 32768.0f)) : 1.0f;
    float a1 = m ? ((float)m->amp1 * (1.0f / 32768.0f)) : 1.0f;
    float da = (a1 - a0) / (float)n;
    float voice_sc = (float)VOICE_FS * (1.0f / 32768.0f) * 0.47f;
    float vel_drv = 0.68f + 0.36f * vs->vel01;
    float vel_out = 0.56f + 0.48f * vs->vel01;

    float pan01 = 0.5f + (float)clamp(p[P_PAN], -64, 63) * (0.45f / 64.0f);
    float main_pl = fm_cosf(pan01 * (0.5f * FM_PI));
    float main_pr = fm_sinf(pan01 * (0.5f * FM_PI));

    /* Formant SVF Q & body resonator tuning */
    float k_fmt1 = sh_clampf(0.95f - 0.72f * reso01, 0.20f, 1.05f);
    float k_fmt2 = sh_clampf(0.90f - 0.66f * reso01, 0.22f, 1.00f);
    float fc_body = sh_clampf(150.0f + 0.45f * f0_hz, 160.0f, 760.0f);
    float ba1, ba2, ba3;
    sh_svf_coef(fc_body, fs, 0.78f, &ba1, &ba2, &ba3);
    float drv_gain = 0.68f + 1.95f * drive01 * drive01;
    float drv_comp = 1.0f / (1.0f + 0.42f * drive01);
    float q_gain_comp = 1.0f / (1.0f + 0.22f * reso01);

    float ph_main = vs->ph_main;
    float ph_s0 = vs->ph_sub[0], ph_s1 = vs->ph_sub[1], ph_s2 = vs->ph_sub[2], ph_s3 = vs->ph_sub[3];
    float fa1 = 0.0f, fa2 = 0.0f, fa3 = 0.0f, fb1 = 0.0f, fb2 = 0.0f, fb3 = 0.0f;
    uint32_t i;

    for (i = 0u; i < n; i++) {
        float sub_cur  = ul_tpt_smooth_step(&vs->sm_sub,  sub_tgt,  g_sm);
        float f1_cur   = sh_clampf(ul_tpt_smooth_step(&vs->sm_f1, f1_tgt, g_sm), 0.0f, 1.25f);
        float f2_cur   = sh_clampf(ul_tpt_smooth_step(&vs->sm_f2, f2_tgt, g_sm), 0.0f, 1.25f);
        float wave_cur = ul_tpt_smooth_step(&vs->sm_wave, wave_tgt, g_sm);

        /* Master PolyBLEP oscillator + 4 parallel subharmonic dividers */
        ph_main += dt;
        if (ph_main >= 1.0f) ph_main -= fm_floorf(ph_main);
        float osc_main = sh_osc_blep(ph_main, dt, wave_cur);

        /* v5.28: 4-lane SIMD sub-oscillator phase advance & wrap */
        FL_ALIGN16 float sp_arr[4] = { ph_s0, ph_s1, ph_s2, ph_s3 };
        fl_f32x4_t v_sp = fl_vwrap01_4(fl_vadd4(fl_vload4(sp_arr), fl_vloadu4(dt_sub)));
        fl_vstore4(sp_arr, v_sp);
        ph_s0 = sp_arr[0]; ph_s1 = sp_arr[1]; ph_s2 = sp_arr[2]; ph_s3 = sp_arr[3];

        float s0 = sh_osc_blep(ph_s0, dt_sub[0], wave_cur) * sub_w[0];
        float s1 = sh_osc_blep(ph_s1, dt_sub[1], wave_cur) * sub_w[1];
        float s2 = sh_osc_blep(ph_s2, dt_sub[2], wave_cur) * sub_w[2];
        float s3 = sh_osc_blep(ph_s3, dt_sub[3], wave_cur) * sub_w[3];

        float main_w = 0.85f - 0.52f * sub_cur;
        float sub_g  = sub_cur * 1.45f;

        float mix_l = osc_main * main_w * main_pl
                    + sub_g * (s0 * sub_pan_l[0] + s1 * sub_pan_l[1] + s2 * sub_pan_l[2] + s3 * sub_pan_l[3]);
        float mix_r = osc_main * main_w * main_pr
                    + sub_g * (s0 * sub_pan_r[0] + s1 * sub_pan_r[1] + s2 * sub_pan_r[2] + s3 * sub_pan_r[3]);

        /* 3-Band Trautonium Parallel Formant Resonator Bank (v5.28: sub-block every 8 samples) */
        if ((i & 7u) == 0u) {
            float fc1 = 175.0f * fm_exp2f(f1_cur * 3.85f);
            float fc2 = 490.0f * fm_exp2f(f2_cur * 3.35f);
            sh_svf_coef(fc1, fs, k_fmt1, &fa1, &fa2, &fa3);
            sh_svf_coef(fc2, fs, k_fmt2, &fb1, &fb2, &fb3);
        }

        float l_lp1, l_bp1, l_lp2, l_bp2, l_lp3, l_bp3;
        float r_lp1, r_bp1, r_lp2, r_bp2, r_lp3, r_bp3;
        sh_svf_step(mix_l, fa1, fa2, fa3, &vs->f1_s1_l, &vs->f1_s2_l, &l_lp1, &l_bp1);
        sh_svf_step(mix_l, fb1, fb2, fb3, &vs->f2_s1_l, &vs->f2_s2_l, &l_lp2, &l_bp2);
        sh_svf_step(mix_l, ba1, ba2, ba3, &vs->f3_s1_l, &vs->f3_s2_l, &l_lp3, &l_bp3);

        sh_svf_step(mix_r, fa1, fa2, fa3, &vs->f1_s1_r, &vs->f1_s2_r, &r_lp1, &r_bp1);
        sh_svf_step(mix_r, fb1, fb2, fb3, &vs->f2_s1_r, &vs->f2_s2_r, &r_lp2, &r_bp2);
        sh_svf_step(mix_r, ba1, ba2, ba3, &vs->f3_s1_r, &vs->f3_s2_r, &r_lp3, &r_bp3);

        /* v5.38: reduce fixed dry/body dominance when FORMNT1/2 & RESO are active */
        float dry_w  = 0.34f * (1.0f - 0.58f * reso01);
        float body_w = 0.58f * (1.0f - 0.45f * reso01);
        float fmt_w1 = 1.42f + 0.85f * reso01;
        float fmt_w2 = 1.18f + 0.78f * reso01;
        float fmt_l = (mix_l * dry_w
                     + (l_bp1 * 0.78f + l_lp1 * 0.22f) * fmt_w1
                     + l_bp2 * fmt_w2
                     + (l_lp3 * 0.70f + l_bp3 * 0.30f) * body_w) * q_gain_comp;
        float fmt_r = (mix_r * dry_w
                     + (r_bp1 * 0.78f + r_lp1 * 0.22f) * fmt_w1
                     + r_bp2 * fmt_w2
                     + (r_lp3 * 0.70f + r_bp3 * 0.30f) * body_w) * q_gain_comp;

        /* Warm Telefunken Tube ADAA1 Saturation -> DC Blocker (v5.38: clean linear Trautonium at low DRIVE, matched loudness) */
        float bias = 0.05f * drive01;
        float sat_l = fm_asym_tanh_adaa1(fmt_l * 1.45f * drv_gain * vel_drv, bias, &vs->adaa_l_x1, &vs->adaa_l_F1) * drv_comp * 1.18f;
        float sat_r = fm_asym_tanh_adaa1(fmt_r * 1.45f * drv_gain * vel_drv, bias, &vs->adaa_r_x1, &vs->adaa_r_F1) * drv_comp * 1.18f;

        float dcl = sat_l - vs->dc_xl + 0.9965f * vs->dc_yl;
        vs->dc_xl = sat_l;
        vs->dc_yl = dcl;
        float dcr = sat_r - vs->dc_xr + 0.9965f * vs->dc_yr;
        vs->dc_xr = sat_r;
        vs->dc_yr = dcr;

        float amp = (a0 + da * (float)i) * voice_sc * vel_out;
        out_l[i] += sh_clampf(dcl * amp, -0.138f, 0.138f);
        out_r[i] += sh_clampf(dcr * amp, -0.138f, 0.138f);
    }

    vs->ph_main   = ph_main;
    vs->ph_sub[0] = ph_s0;
    vs->ph_sub[1] = ph_s1;
    vs->ph_sub[2] = ph_s2;
    vs->ph_sub[3] = ph_s3;
    vs->f1_s1_l = sh_flushf(vs->f1_s1_l); vs->f1_s2_l = sh_flushf(vs->f1_s2_l);
    vs->f1_s1_r = sh_flushf(vs->f1_s1_r); vs->f1_s2_r = sh_flushf(vs->f1_s2_r);
    vs->f2_s1_l = sh_flushf(vs->f2_s1_l); vs->f2_s2_l = sh_flushf(vs->f2_s2_l);
    vs->f2_s1_r = sh_flushf(vs->f2_s1_r); vs->f2_s2_r = sh_flushf(vs->f2_s2_r);
    vs->f3_s1_l = sh_flushf(vs->f3_s1_l); vs->f3_s2_l = sh_flushf(vs->f3_s2_l);
    vs->f3_s1_r = sh_flushf(vs->f3_s1_r); vs->f3_s2_r = sh_flushf(vs->f3_s2_r);
    vs->dc_xl = sh_flushf(vs->dc_xl); vs->dc_yl = sh_flushf(vs->dc_yl);
    vs->dc_xr = sh_flushf(vs->dc_xr); vs->dc_yr = sh_flushf(vs->dc_yr);
}

static void subharm_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    float fl[CTL], fr[CTL];
    int32_t *vside = ul_voice_side_ptr();
    int has_side = 0;
    uint32_t i;

    if (!out || n == 0u || n > CTL)
        return;

    for (i = 0u; i < n; i++)
        fl[i] = fr[i] = 0.0f;
    subharm_render_f32(t, v, fl, fr, n, m);

    for (i = 0u; i < n; i++) {
        float mid  = 0.5f * (fl[i] + fr[i]);
        float side = 0.5f * (fr[i] - fl[i]);
        out[i] += (int32_t)(mid * 32768.0f + (mid >= 0.0f ? 0.5f : -0.5f));
        if (vside) {
            int32_t ss = (int32_t)(side * 32768.0f + (side >= 0.0f ? 0.5f : -0.5f));
            vside[i] = ss;
            if (ss != 0)
                has_side = 1;
        }
    }
    if (has_side)
        ul_voice_side_commit();
}

/* 38 Curated Mixtur-Trautonium & World Subharmonic Presets (v5.38: strictly alphabetical ALL-CAPS EN):
 * {SUB_MIX, DIV_SET, FORMNT1, FORMNT2, RESO, WAVEFORM, DRIVE, SPREAD}, {A,D,S,R}, fenv, mono, FX, PAT */
static const preset_t SUBHARM_PRESETS[N_SUBHARM_PRESETS] = {
    { "ACID SUBHARMONIC", {  86,  1,  58,  98,  98,  14,  88,  36 }, {  0, 58,  20, 22 }, 48, 1, FX(8, 10, 24, 30), PAT(1) },
    { "BARITONE FORMANT", {  82,  2,  26,  62,  92,  42,  16,  52 }, { 14, 88, 112, 46 }, 24, 1, FX(0, 18, 22, 58), PAT(4) },
    { "BHAIRAV DRONE",    {  94,  6,  48,  88,  86,  78,  38,  78 }, { 22, 90, 118, 62 }, 22, 1, FX(2, 18, 30, 68), PAT(5) },
    { "BIRD CRY FORMANT", {  64,  7,  86, 118, 112,  94,  18,  48 }, {  4, 72,  68, 38 }, 42, 1, FX(0, 16, 32, 62), PAT(4) },
    { "BRONZE CHIME",     {  92, 10,  78, 116,  94, 104,  10, 108 }, {  0, 76,   0, 64 }, 26, 0, FX(0, 26, 38, 78), PAT(7) },
    { "CATHEDRAL PEDAL",  { 108,  3,  16,  38,  52,  20,  34,  44 }, { 16, 90, 118, 62 }, 14, 1, FX(2, 14, 18, 74), PAT(8) },
    { "CELLO UNDERTONE",  {  88,  0,  32,  68,  76,  18,  14,  66 }, { 28, 92, 116, 56 }, 18, 0, FX(0, 20, 24, 62), PAT(5) },
    { "CINEMA DRONE",     { 112, 15,  20,  46,  72,  34,  52, 104 }, { 42, 96, 122, 86 }, 18, 0, FX(4, 34, 36, 86), PAT(5) },
    { "CLEAN SUB SINE",   {  96,  3,  14,  28,  22,   0,   0,  12 }, {  0, 74, 116, 28 }, 10, 1, FX(4,  4,  0, 14), PAT(2) },
    { "CLOCKWORK PLUCK",  {  98,  8,  66, 102,  88,  98,  22,  92 }, {  0, 52,   0, 26 }, 38, 0, FX(0, 14, 34, 48), PAT(13) },
    { "CRYSTAL BELL",     {  86, 10,  94, 124, 102,  84,   0, 112 }, {  0, 82,   0, 72 }, 22, 0, FX(0, 28, 42, 82), PAT(7) },
    { "DARK SUS 4",       {  94, 14,  28,  58,  72,  40,  38,  86 }, { 26, 92, 118, 68 }, 18, 0, FX(2, 28, 30, 74), PAT(5) },
    { "FORMANT PLUCK",    {  84,  8,  58,  94,  92,  48,  32,  72 }, {  0, 62,   0, 36 }, 40, 0, FX(0, 18, 28, 52), PAT(3) },
    { "GAMELAN SUB",      {  98,  5,  68, 104,  94,  76,  14, 102 }, {  0, 78,   0, 62 }, 24, 0, FX(0, 24, 36, 70), PAT(7) },
    { "GLASS TRAUTONIUM", {  78, 10,  78, 112,  88,  82,   6,  92 }, {  2, 80,  48, 58 }, 20, 0, FX(0, 24, 34, 70), PAT(6) },
    { "HOLLOW REED",      {  76,  2,  34,  64,  86, 108,  20,  54 }, {  8, 84, 114, 38 }, 22, 1, FX(0, 14, 24, 52), PAT(4) },
    { "INDUSTRIAL SUB",   { 102, 15,  38,  78,  96,  26, 108,  68 }, {  0, 76,  96, 30 }, 44, 1, FX(10, 12, 24, 38), PAT(1) },
    { "JUST FIFTHS",      {  88,  7,  48,  76,  56,  32,  12,  76 }, { 10, 88, 114, 48 }, 20, 0, FX(0, 22, 26, 58), PAT(6) },
    { "KOTO UNDERTONE",   {  84, 13,  56,  92,  74,  66,  26,  68 }, {  0, 60,   0, 42 }, 32, 0, FX(0, 16, 28, 52), PAT(3) },
    { "MIXTURE CHOIR",    {  94, 11,  36,  78,  92,  54,   8,  96 }, { 30, 92, 118, 68 }, 18, 0, FX(0, 26, 28, 72), PAT(5) },
    { "NASAL OBOE SUB",   {  72,  7,  52,  96, 104, 116,  16,  42 }, {  6, 82, 110, 34 }, 26, 1, FX(0, 12, 20, 46), PAT(4) },
    { "ORGAN MIXTURE",    {  84, 12,  44,  78,  48,  46,  18,  64 }, {  2, 86, 118, 38 }, 14, 0, FX(0, 18, 16, 54), PAT(6) },
    { "PELOG SUB BELL",   {  92,  4,  72, 106,  96,  72,  10,  94 }, {  0, 74,   0, 58 }, 26, 0, FX(0, 22, 34, 68), PAT(7) },
    { "POLY RHYTHM",      { 104,  9,  60,  96,  84,  92,  28,  88 }, {  0, 66,  38, 32 }, 36, 0, FX(2, 18, 38, 54), PAT(13) },
    { "QUARTAL CHORD",    {  90, 14,  50,  86,  78,  58,  12, 102 }, { 18, 90, 112, 66 }, 20, 0, FX(0, 26, 32, 74), PAT(6) },
    { "SALA TRAUTONIUM",  {  82,  0,  48,  84,  78,  38,  22,  58 }, {  6, 86, 114, 42 }, 24, 1, FX(0, 14, 24, 54), PAT(4) },
    { "SLENDRO PAD",      {  90,  5,  46,  74,  76,  44,  10,  98 }, { 32, 92, 118, 76 }, 18, 0, FX(0, 34, 32, 76), PAT(5) },
    { "SOPRANO AH SUB",   {  78, 11,  62, 108, 108,  60,   6,  88 }, { 24, 92, 116, 68 }, 20, 0, FX(0, 28, 32, 76), PAT(5) },
    { "SUB HARP PLUCK",   {  88,  1,  54,  88,  82,  30,   8,  86 }, {  0, 68,   0, 50 }, 28, 0, FX(0, 22, 30, 64), PAT(3) },
    { "SUB PULSE",        {  96,  9,  36,  64,  76, 118,  48,  42 }, {  0, 68,  72, 26 }, 38, 1, FX(6, 10, 22, 32), PAT(2) },
    { "SUBHARMONICON",    {  96,  8,  52,  86,  78,  22,  36,  76 }, {  0, 72,  46, 30 }, 36, 0, FX(2, 16, 36, 52), PAT(13) },
    { "THUNDER SUB",      { 118, 15,  14,  34,  48,   8,  72,  32 }, {  2, 82, 108, 36 }, 30, 1, FX(8,  6,  8, 28), PAT(8) },
    { "TRAUTONIUM KEYS",  {  78,  0,  54,  86,  64,  52,  24,  66 }, {  0, 74,  56, 42 }, 22, 0, FX(0, 20, 24, 54), PAT(6) },
    { "TUBE TRAUTONIUM",  {  78,  0,  40,  72,  66,  28,  98,  48 }, {  4, 82, 112, 34 }, 26, 1, FX(8, 12, 18, 42), PAT(4) },
    { "UNDERTONE BASS",   {  88,  3,  24,  48,  58,  16,  54,  18 }, {  0, 72,  92, 26 }, 30, 1, FX(6,  8,  0, 18), PAT(2) },
    { "UNDERTONE MAJOR",  {  92,  1,  44,  76,  68,  36,  14,  82 }, { 14, 88, 114, 52 }, 20, 0, FX(0, 24, 24, 62), PAT(6) },
    { "VOCAL LEAD",       {  74,  2,  44,  88,  98,  62,  18,  52 }, {  6, 84, 114, 40 }, 26, 1, FX(2, 18, 26, 56), PAT(4) },
    { "VOWEL CHOIR",      {  88, 11,  30,  82, 102,  58,  10,  94 }, { 28, 92, 118, 70 }, 20, 0, FX(0, 30, 28, 74), PAT(5) }
};

static const char *const SUBHARM_CAT[N_SUBHARM_PRESETS] = {
    "BASS",  "VOCAL", "FX",    "FX",    "KEYS",  "BASS",  "STRING","PAD",
    "BASS",  "PLUCK", "KEYS",  "PAD",   "PLUCK", "PLUCK", "KEYS",  "LEAD",
    "BASS",  "KEYS",  "PLUCK", "VOCAL", "LEAD",  "ORGAN", "PLUCK", "SEQ",
    "CHORD", "LEAD",  "PAD",   "VOCAL", "PLUCK", "BASS",  "SEQ",   "BASS",
    "KEYS",  "LEAD",  "BASS",  "PAD",   "VOCAL", "VOCAL"
};
_Static_assert(NELEM(SUBHARM_CAT) == NELEM(SUBHARM_PRESETS), "SUBHARM_CAT matches presets");

static const engine_t ENG_SUBHARM = {
    .name       = "SUBHARM",
    .page_title = { "SUBHARM", "FORMANT" },
    .edit = {
        { "SUB MIX",  F_PCT,    0, 127,           84, 0,            0 },
        { "DIV SET",  F_ENUM,   0, SH_MIX_N - 1,   0, N_SH_DIV_SET, 0 },
        { "FORMNT 1", F_CUTOFF, 0, 127,           52, 0,            0 },
        { "FORMNT 2", F_CUTOFF, 0, 127,           78, 0,            0 },
        { "RESO",     F_PCT,    0, 127,           58, 0,            0 },
        { "WAVEFORM", F_PCT,    0, 127,           36, 0,            0 },
        { "DRIVE",    F_PCT,    0, 127,           32, 0,            0 },
        { "SPREAD",   F_PCT,    0, 127,           64, 0,            0 },
    },
    .presets  = SUBHARM_PRESETS,
    .npresets = NELEM(SUBHARM_PRESETS),
    .knob     = { P_E0, P_E2, P_E3, P_E1 },
    .poly     = NVOICE,
    .mem      = (uint16_t)sizeof(subharm_part_t),
    .keep     = 0u,
    .note_on  = subharm_note_on,
    .render   = subharm_render,
};

#endif /* UNLEASHED_ENG_SUBHARM_C */
