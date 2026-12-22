/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * #72 WIND-BOW (ENG_WIND_BOW, ENGI_WIND_BOW = 72u) — Coupled Waveguide Winds &
 * Helmholtz Bowed Strings:
 *   - 4 Physical Exciter Topologies (P_E0):
 *       0: AIR JET — Edgetone jet-delay + breath turbulence + open/stopped/vessel
 *                    morph (Flute, Quena, Shakuhachi, Panpipe, Ocarina Pro)
 *       1: REED    — Piecewise cubic nonlinear reed reflection + cylindrical-to-conical
 *                    bore & double-reed formant morph (Clarinet, Sax, Duduk, Oboe, Shenai)
 *       2: LIP BRS — Unconditionally stable TPT 2-pole mass-spring lip valve +
 *                    bell HPF radiation & mute formant (Warm Horn, Muted Tpt, Alp Horn)
 *       3: HLM BOW — Continuous Helmholtz stick-slip Friedlander friction curve +
 *                    split nut/bridge waveguide + 2-pole coupled wooden body /
 *                    sympathetic bridge resonator (Violin, Cello, Erhu, Sarangi,
 *                    Nyckelharpa, Double Bass)
 *   - 2nd-order Thiran allpass fractional delay + 1st-order dispersion allpass with
 *     phase-delay loop compensation + Hermite sub-rate extension for bass notes
 *   - Expressive response to velocity, m->cutoff (Mod Wheel/Env), Aftertouch (t->at),
 *     and Vibrato (m->inc / m->fine)
 *   - Direct float32 stereo render (wind_bow_render_f32 for ENG_RENDER_F32) plus
 *     int32/int16 fallback wrapper (wind_bow_render via ul_voice_side_ptr())
 *   - 40 curated factory presets (incl. Pre-Columbian & Living Andean winds) in the 0.12-0.24 RMS pocket
 *
 * Zero heap allocations, zero libm calls (uses dsp_float.h), NaN/denormal guarded,
 * sizeof(wind_bow_part_t) <= 34816u.
 */
#ifndef UNLEASHED_ENG_WIND_BOW_C
#define UNLEASHED_ENG_WIND_BOW_C

#include "../dsp_float.h"
#include "../ul_vapro_wdf.h"
#include "../ul_dsp_compat.h"

#ifndef ENGI_WIND_BOW
#define ENGI_WIND_BOW 72u
#endif

#define WB_POLY            16u
#define WB_DL_A            288u
#define WB_DL_B            144u
#define WB_BODY_MODES      3u
#define N_WIND_BOW_PRESETS 41u

enum {
    WB_MOD_JET = 0,
    WB_MOD_REED,
    WB_MOD_BRASS,
    WB_MOD_BOW,
    WB_MOD_N
};

static const char *const N_WIND_BOW_MODEL[WB_MOD_N] = {
    "AIR JET", "REED", "LIP BRS", "HLM BOW"
};

typedef struct {
    /* Coupled waveguide delay memory (1728 B/voice):
     * - AIR JET / REED / LIP BRS: dl_a = primary bore, dl_b = jet/bell branch
     * - HLM BOW: dl_a = nut-side string, dl_b = bridge-side string */
    float           dl_a[WB_DL_A];
    float           dl_b[WB_DL_B];
    uint16_t        wp_a;
    uint16_t        wp_b;
    int16_t         d_int_a;
    int16_t         d_int_b;
    uint8_t         k_sub;
    uint8_t         sub_cnt;
    uint8_t         model;
    uint8_t         inited;
    uint32_t        rng;

    /* 2nd-order Thiran fractional delay states (nut/bore + bridge) */
    float           th_x1, th_x2, th_y1, th_y2;
    float           thb_x1, thb_x2, thb_y1, thb_y2;

    /* 1st-order stiffness dispersion allpass + loop filter + DC blocker */
    float           disp_x1, disp_y1;
    float           lp_z1, lp_z2;
    float           dc_x1, dc_y1;
    float           bell_lp;

    /* Physical exciter states */
    float           exc_s1, exc_s2;
    float           jet_lp, breath_nz;
    float           atk_env;
    float           press_env;
    float           rms_env;

    /* Sub-rate cubic Hermite output history + 2-pole anti-imaging LP state */
    float           wg_y0, wg_y1, wg_y2, wg_y3;
    float           ai_s1, ai_s2;

    /* 3 coupled 2-pole wooden body / bell / sympathetic bridge resonators */
    float           b_s1[WB_BODY_MODES];
    float           b_s2[WB_BODY_MODES];
    float           sym_coup;

    /* Stereo acoustic radiation decorrelator */
    float           st_s1, st_s2;

    /* TPT parameter smoothers */
    ul_tpt_smooth_t sm_press;
    ul_tpt_smooth_t sm_bore;
    ul_tpt_smooth_t sm_pos;
    ul_tpt_smooth_t sm_tone;

    /* Output DC blockers & ADAA1 anti-aliased soft limiters */
    float           out_dc_xl, out_dc_yl;
    float           out_dc_xr, out_dc_yr;
    float           adaa_l_x1, adaa_l_F1;
    float           adaa_r_x1, adaa_r_F1;
} wind_bow_vst_t;

typedef struct {
    wind_bow_vst_t v[WB_POLY];
} wind_bow_part_t;

#ifdef ENG_MEM_FITS
ENG_MEM_FITS("WIND-BOW", sizeof(wind_bow_part_t));
#else
_Static_assert(sizeof(wind_bow_part_t) <= 34816u, "WIND-BOW state over ENG_MEM_PART");
#endif

static inline float wb_clampf(float x, float lo, float hi)
{
    return x < lo ? lo : (x > hi ? hi : x);
}

static inline float wb_flushf(float x)
{
    if (!(x >= -16.0f && x <= 16.0f))
        return 0.0f;
    return fm_flush(x);
}

static inline uint32_t wb_rng(uint32_t *s)
{
    uint32_t x = *s ? *s : 0x57424F57u;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *s = x;
    return x;
}

static inline float wb_bipo(uint32_t *s)
{
    return (float)(wb_rng(s) >> 8) * (1.0f / 8388608.0f) - 1.0f;
}

/* Fast atan2 approximation (max error < 0.004 rad) for phase-delay loop tuning */
static inline float wb_atan_pos(float num, float den)
{
    float u;
    if (den < 1e-5f)
        den = 1e-5f;
    u = num / den;
    if (u <= 0.0f)
        return 0.0f;
    if (u <= 1.0f)
        return u / (1.0f + 0.28f * u * u);
    return (FM_PI * 0.5f) - (1.0f / u) / (1.0f + 0.28f / (u * u));
}

static inline float wb_ring_read(const float *buf, uint32_t len, uint32_t wp, int32_t delay_i)
{
    int32_t idx = (int32_t)wp - delay_i;
    while (idx < 0)
        idx += (int32_t)len;
    while ((uint32_t)idx >= len)
        idx -= (int32_t)len;
    return buf[(uint32_t)idx];
}

static inline float wb_ring_read_lin(const float *buf, uint32_t len, uint32_t wp, float delay_f)
{
    int32_t di = (int32_t)fm_floorf(delay_f);
    float frac = delay_f - (float)di;
    float y0 = wb_ring_read(buf, len, wp, di);
    float y1 = wb_ring_read(buf, len, wp, di + 1);
    return y0 + frac * (y1 - y0);
}

/* 2nd-order Thiran allpass step for fractional delay delta in [1.30, 2.70] */
static inline float wb_thiran2_step(float x, float delta, float *x1, float *x2, float *y1, float *y2)
{
    float dm2 = delta - 2.0f;
    float dp1 = delta + 1.0f;
    float a1 = -2.0f * dm2 / dp1;
    float a2 = ((delta - 1.0f) * dm2) / (dp1 * (delta + 2.0f));
    float y = a2 * x + a1 * (*x1) + (*x2) - a1 * (*y1) - a2 * (*y2);
    *x2 = *x1;
    *x1 = x;
    *y2 = *y1;
    *y1 = wb_clampf(y, -4.0f, 4.0f);
    return *y1;
}

/* TPT State Variable Filter step: computes LP and BP cleanly at any cutoff <= 0.45*fs */
static inline void wb_svf_coef(float fc_hz, float fs, float k_damp, float *a1, float *a2, float *a3)
{
    float f = wb_clampf(fc_hz, 20.0f, fs * 0.44f);
    float g = fm_tanf(FM_PI * f / fs);
    float den = 1.0f + g * (g + k_damp);
    *a1 = 1.0f / (den > 1e-4f ? den : 1e-4f);
    *a2 = g * (*a1);
    *a3 = g * (*a2);
}

static inline void wb_svf_step(float in, float a1, float a2, float a3, float *s1, float *s2, float *lp, float *bp)
{
    float v3 = in - *s2;
    float v1 = a1 * (*s1) + a2 * v3;
    float v2 = (*s2) + a2 * (*s1) + a3 * v3;
    *s1 = wb_clampf(2.0f * v1 - (*s1), -4.0f, 4.0f);
    *s2 = wb_clampf(2.0f * v2 - (*s2), -4.0f, 4.0f);
    *lp = v2;
    *bp = v1;
}

static void wind_bow_note_on(track_t *t, voice_t *v)
{
    uint32_t p = (uint32_t)(t - trk) % NPART;
    uint32_t vi = (uint32_t)(v - t->v);
    wind_bow_part_t *wp = (wind_bow_part_t *)ENG_MEM(p);
    wind_bow_vst_t *vs;
    uint32_t i, model;
    float f_note, vel01, press01, bore01, pos01, tone01, turb01;
    float seed_amp, nz_prev = 0.0f;

    if (vi >= WB_POLY)
        return;
    vs = &wp->v[vi];
    memset(vs, 0, sizeof *vs);

    model   = (uint32_t)clamp(t->p[P_E0], 0, WB_MOD_N - 1);
    press01 = (float)clamp(t->p[P_E1], 0, 127) * (1.0f / 127.0f);
    bore01  = (float)clamp(t->p[P_E2], 0, 127) * (1.0f / 127.0f);
    pos01   = (float)clamp(t->p[P_E3], 0, 127) * (1.0f / 127.0f);
    tone01  = (float)clamp(t->p[P_E5], 0, 127) * (1.0f / 127.0f);
    turb01  = (float)clamp(t->p[P_E7], 0, 127) * (1.0f / 127.0f);
    vel01   = (float)clamp((int32_t)v->vel, 1, 127) * (1.0f / 127.0f);

    vs->rng = (v->age * 2654435761u) ^ ((p + 1u) * 0x9E3779B9u) ^ ((vi + 1u) * 0x85EBCA6Bu) ^ 0x57423137u;
    vs->model = (uint8_t)model;

    /* Select sub-rate divisor k_sub (1, 2, 4, 8) so delay fits comfortably with -4 st bend headroom */
    f_note = (float)pitch_inc((uint32_t)clamp((int32_t)v->note * 16, 0, 2047)) * ((float)FS / 4294967296.0f);
    if (f_note >= 185.0f)
        vs->k_sub = 1u;
    else if (f_note >= 92.0f)
        vs->k_sub = 2u;
    else if (f_note >= 46.0f)
        vs->k_sub = 4u;
    else
        vs->k_sub = 8u;

    vs->sub_cnt = 0u;
    vs->d_int_a = -1;
    vs->d_int_b = -1;
    vs->atk_env = 0.0f;
    vs->press_env = (model == WB_MOD_BOW) ? 0.45f : 0.62f;
    vs->rms_env = 0.02f;

    ul_tpt_smooth_snap(&vs->sm_press, press01);
    ul_tpt_smooth_snap(&vs->sm_bore,  bore01);
    ul_tpt_smooth_snap(&vs->sm_pos,   pos01);
    ul_tpt_smooth_snap(&vs->sm_tone,  tone01);

    /* Gentle acoustic startup seed inside waveguide for instant lock-on without click */
    seed_amp = (0.12f + 0.12f * vel01) * (0.70f + 0.30f * turb01);
    for (i = 0u; i < WB_DL_A; i++) {
        float n = wb_bipo(&vs->rng);
        nz_prev = nz_prev + 0.32f * (n - nz_prev);
        vs->dl_a[i] = nz_prev * seed_amp;
    }
    for (i = 0u; i < WB_DL_B; i++) {
        float n = wb_bipo(&vs->rng);
        nz_prev = nz_prev + 0.32f * (n - nz_prev);
        vs->dl_b[i] = nz_prev * seed_amp * 0.80f;
    }
    vs->inited = 1u;
}

static void wind_bow_render_f32(track_t *t, voice_t *v, float *out_l, float *out_r, uint32_t n, const vmod_t *m)
{
    uint32_t p = (uint32_t)(t - trk) % NPART;
    uint32_t vi = (uint32_t)(v - t->v);
    wind_bow_part_t *wp = (wind_bow_part_t *)ENG_MEM(p);
    wind_bow_vst_t *vs;
    const int16_t *pr = t->p;
    uint32_t i, k;

    if (!out_l || !out_r || n == 0u || n > CTL)
        return;
    if (vi >= WB_POLY)
        return;
    vs = &wp->v[vi];
    if (!vs->inited)
        wind_bow_note_on(t, v);

    /* Parameters + direct expressive modulation (velocity, m->cutoff, Aftertouch, Mod Wheel) */
    uint32_t model = (uint32_t)clamp(pr[P_E0], 0, WB_MOD_N - 1);
    float vel01   = (float)clamp((int32_t)v->vel, 1, 127) * (1.0f / 127.0f);
    float at01    = (float)clamp((int32_t)t->at, 0, 127) * (1.0f / 127.0f);
    float mw01    = (float)clamp((int32_t)t->mw, 0, 127) * (1.0f / 127.0f);
    float cut_mod = (float)m->cutoff * (1.0f / (127.0f * 256.0f));
    float shp_mod = (float)((m->shape >> 8) - 64) * (1.0f / 127.0f);

    float press_tgt = wb_clampf((float)clamp(pr[P_E1], 0, 127) * (1.0f / 127.0f)
                                + 0.22f * at01 + 0.14f * (vel01 - 0.5f) + 0.18f * cut_mod, 0.05f, 1.0f);
    float bore_tgt  = wb_clampf((float)clamp(pr[P_E2], 0, 127) * (1.0f / 127.0f) + 0.15f * shp_mod, 0.0f, 1.0f);
    float pos_tgt   = wb_clampf((float)clamp(pr[P_E3], 0, 127) * (1.0f / 127.0f) - 0.15f * at01, 0.0f, 1.0f);
    float disp01    = (float)clamp(pr[P_E4], 0, 127) * (1.0f / 127.0f);
    float tone_tgt  = wb_clampf((float)clamp(pr[P_E5], 0, 127) * (1.0f / 127.0f)
                                + 0.72f * cut_mod + 0.24f * at01 + 0.16f * (vel01 - 0.5f), 0.04f, 1.0f);
    float body01    = (float)clamp(pr[P_E6], 0, 127) * (1.0f / 127.0f);
    float turb01    = wb_clampf((float)clamp(pr[P_E7], 0, 127) * (1.0f / 127.0f) + 0.18f * mw01, 0.0f, 1.0f);

    uint32_t inc = m->inc ? m->inc : pitch_inc((uint32_t)clamp(m->pitch16, 0, 2047));
    float f0_hz = wb_clampf((float)inc * ((float)FS / 4294967296.0f), 20.0f, 7500.0f);
    float fs_wg = (float)FS / (float)vs->k_sub;
    float w0_wg = wb_clampf(FM_TWO_PI * f0_hz / fs_wg, 0.002f, 2.2f);
    float sin_w0 = fm_sinf(w0_wg);
    float cos_w0 = fm_cosf(w0_wg);

    float g_sm = ul_tpt_smooth_G(120.0f, (float)FS);
    float gate_on = v->gate ? 1.0f : 0.0f;

    /* 3 coupled 2-pole wooden body / bell / formant resonators at audio rate FS */
    float b_a1[WB_BODY_MODES], b_a2[WB_BODY_MODES], b_a3[WB_BODY_MODES];
    float bf0 = 260.0f, bf1 = 540.0f, bf2 = 2150.0f;
    float bq0 = 0.28f,  bq1 = 0.24f,  bq2 = 0.34f;
    float bw0 = 0.45f,  bw1 = 0.50f,  bw2 = 0.35f;

    if (model == WB_MOD_JET) {
        /* Flute/Bamboo/Ocarina air cavity & tube formants */
        bf0 = wb_clampf(f0_hz * 1.00f, 120.0f, 1600.0f);
        bf1 = 680.0f + 420.0f * (1.0f - bore_tgt);
        bf2 = 2400.0f - 700.0f * bore_tgt;
        bq0 = (bore_tgt > 0.65f) ? 0.22f : 0.36f; /* Ocarina vessel Helmholtz resonance */
        bq1 = 0.38f;
        bq2 = 0.44f;
        bw0 = (0.25f + 0.45f * bore_tgt) * fm_sqrtf(bq0 / 0.30f);
        bw1 = 0.38f;
        bw2 = 0.22f;
    } else if (model == WB_MOD_REED) {
        /* Clarinet / Sax / Duduk / Oboe bore & double-reed formants */
        float nasal = wb_clampf((bore_tgt - 0.45f) * 1.82f, 0.0f, 1.0f);
        bf0 = 320.0f + 140.0f * (1.0f - bore_tgt);
        bf1 = 980.0f + 560.0f * pos_tgt + 220.0f * nasal;
        bf2 = 2250.0f + 750.0f * nasal;
        bq0 = 0.34f;
        bq1 = 0.34f - 0.14f * nasal;
        bq2 = 0.38f;
        bw0 = 0.42f;
        bw1 = 0.35f + 0.42f * nasal;
        bw2 = 0.30f + 0.20f * nasal;
    } else if (model == WB_MOD_BRASS) {
        /* Warm Horn / Alp Horn / Muted Trumpet bell formants */
        float mute = wb_clampf((bore_tgt - 0.55f) * 2.22f, 0.0f, 1.0f);
        bf0 = 240.0f + 180.0f * bore_tgt;
        bf1 = 820.0f + 720.0f * mute;
        bf2 = 1950.0f + 950.0f * mute;
        bq0 = 0.38f;
        bq1 = 0.30f - 0.12f * mute;
        bq2 = 0.28f - 0.10f * mute;
        bw0 = 0.46f * (1.0f - 0.45f * mute);
        bw1 = 0.34f + 0.38f * mute;
        bw2 = 0.32f + 0.45f * mute;
    } else {
        /* HLM BOW: Violin/Cello/Bass A0 & B1 wooden plates, Erhu skin, Sarangi bridge */
        float reg_sc = wb_clampf(f0_hz * (1.0f / 261.6f), 0.28f, 1.35f);
        float erhu = wb_clampf(1.0f - fm_fabsf(bore_tgt - 0.55f) * 3.2f, 0.0f, 1.0f);
        float symp = wb_clampf((bore_tgt - 0.65f) * 2.86f, 0.0f, 1.0f);
        bf0 = wb_clampf(275.0f * (0.55f + 0.45f * reg_sc), 65.0f, 420.0f);   /* A0 air cavity */
        bf1 = wb_clampf(520.0f * (0.62f + 0.38f * reg_sc) + 430.0f * erhu, 140.0f, 1250.0f); /* B1 wood / Erhu */
        bf2 = 2180.0f + 620.0f * symp - 300.0f * (1.0f - reg_sc);             /* Bridge hill */
        bq0 = 0.24f;
        bq1 = 0.22f - 0.06f * erhu;
        bq2 = 0.30f - 0.10f * symp;
        bw0 = 0.58f;
        bw1 = 0.55f + 0.28f * erhu;
        bw2 = 0.36f + 0.38f * symp;
    }

    wb_svf_coef(bf0, (float)FS, bq0, &b_a1[0], &b_a2[0], &b_a3[0]);
    wb_svf_coef(bf1, (float)FS, bq1, &b_a1[1], &b_a2[1], &b_a3[1]);
    wb_svf_coef(bf2, (float)FS, bq2, &b_a1[2], &b_a2[2], &b_a3[2]);

    /* Stereo acoustic stage pan (gentle voice spread scaled by TURB) */
    float pan_off = (((float)(vi & 3u) - 1.5f) * 0.085f) * (0.25f + 0.75f * turb01);
    float pan_l = wb_clampf(1.0f - pan_off, 0.75f, 1.25f);
    float pan_r = wb_clampf(1.0f + pan_off, 0.75f, 1.25f);

    /* Amplitude envelope ramp over block (VOICE_FS / 32768 = 0.732421875f) */
    float inv_n = 1.0f / (float)n;
    float a0 = (float)m->amp0 * (1.0f / 32768.0f);
    float da = ((float)m->amp1 * (1.0f / 32768.0f) - a0) * inv_n;
    float vel_pre  = 0.72f + 0.28f * vel01;
    float vel_post = 0.42f + 0.58f * vel01;
    float voice_sc = (float)VOICE_FS * (1.0f / 32768.0f) * vel_post;

    /* Stereo early-reflection decorrelator SVF */
    float st_a1, st_a2, st_a3;
    float ai_a1 = 0.0f, ai_a2 = 0.0f, ai_a3 = 0.0f;
    if (vs->k_sub > 1u) {
        float ai_fc = wb_clampf(0.42f * (float)FS / (float)vs->k_sub, 1200.0f, (float)FS * 0.42f);
        wb_svf_coef(ai_fc, (float)FS, 1.4142f, &ai_a1, &ai_a2, &ai_a3);
    }
    wb_svf_coef(1150.0f + 900.0f * tone_tgt, (float)FS, 0.75f, &st_a1, &st_a2, &st_a3);

    for (i = 0u; i < n; i++) {
        float press = ul_tpt_smooth_step(&vs->sm_press, press_tgt, g_sm);
        float bore  = ul_tpt_smooth_step(&vs->sm_bore,  bore_tgt,  g_sm);
        float pos   = ul_tpt_smooth_step(&vs->sm_pos,   pos_tgt,   g_sm);
        float tone  = ul_tpt_smooth_step(&vs->sm_tone,  tone_tgt,  g_sm);

        /* Smooth attack & gate-release pressure envelope */
        float atk_rate = (model == WB_MOD_BOW) ? (0.0028f + 0.0040f * vel01) : (0.0055f + 0.0080f * vel01);
        if (vs->atk_env < 1.0f)
            vs->atk_env = wb_clampf(vs->atk_env + atk_rate, 0.0f, 1.0f);

        float tgt_p = gate_on * (0.34f + 0.66f * press) * vs->atk_env;
        float p_rate = gate_on > 0.5f ? 0.0110f : 0.0022f;
        vs->press_env += p_rate * (tgt_p - vs->press_env);

        /* Breath / rosin turbulence noise at audio rate */
        float nz_raw = wb_bipo(&vs->rng);
        vs->breath_nz += (0.14f + 0.36f * tone) * (nz_raw - vs->breath_nz);

        /* Advance waveguide step at fs_wg = FS / k_sub */
        if (vs->sub_cnt == 0u) {
            float y_wg_step = 0.0f;

            /* 1st-order stiffness dispersion allpass coefficient (negative = stiff HF speedup) + phase delay */
            float c_disp = -0.42f * disp01;
            float tau_disp = wb_atan_pos((1.0f - c_disp * c_disp) * sin_w0,
                                         2.0f * c_disp + (1.0f + c_disp * c_disp) * cos_w0) / w0_wg;

            /* Loop lowpass damping coefficient + phase delay compensation */
            float g_lp = wb_clampf(0.42f + 0.52f * tone, 0.38f, 0.96f);
            float a_lp = 1.0f - g_lp;
            float tau_lp = wb_atan_pos(a_lp * sin_w0, 1.0f - a_lp * cos_w0) / w0_wg;

            float d_total = fs_wg / f0_hz;
            float d_rem = d_total - tau_lp - tau_disp;

            if (model == WB_MOD_BOW) {
                /* ---- TOPOLOGY 3: HELMHOLTZ STICK-SLIP BOWED STRING ---- */
                float beta = 0.06f + 0.34f * pos; /* bridge ratio (sul ponticello .. sul tasto) */
                float d_brg = wb_clampf(beta * d_total - 0.5f * tau_lp, 2.0f, (float)(WB_DL_B - 4u));
                float d_nut = wb_clampf(d_rem - d_brg, 2.5f, (float)(WB_DL_A - 4u));

                /* Nut-side 2nd-order Thiran delay with click-free integer hop */
                int32_t da_i = vs->d_int_a;
                if (da_i < 1) {
                    da_i = (int32_t)fm_floorf(d_nut - 1.5f);
                    if (da_i < 1) da_i = 1;
                }
                float delta_a = d_nut - (float)da_i;
                if (delta_a < 1.35f && da_i > 1) {
                    da_i--;
                    delta_a += 1.0f;
                    vs->th_x1 = wb_ring_read(vs->dl_a, WB_DL_A, vs->wp_a, da_i + 1);
                    vs->th_x2 = wb_ring_read(vs->dl_a, WB_DL_A, vs->wp_a, da_i + 2);
                } else if (delta_a > 2.65f && da_i < (int32_t)(WB_DL_A - 4u)) {
                    da_i++;
                    delta_a -= 1.0f;
                    vs->th_x1 = wb_ring_read(vs->dl_a, WB_DL_A, vs->wp_a, da_i + 1);
                    vs->th_x2 = wb_ring_read(vs->dl_a, WB_DL_A, vs->wp_a, da_i + 2);
                }
                delta_a = wb_clampf(delta_a, 1.35f, 2.65f);
                vs->d_int_a = (int16_t)da_i;

                /* Bridge-side 2nd-order Thiran delay */
                int32_t db_i = vs->d_int_b;
                if (db_i < 1) {
                    db_i = (int32_t)fm_floorf(d_brg - 1.5f);
                    if (db_i < 1) db_i = 1;
                }
                float delta_b = d_brg - (float)db_i;
                if (delta_b < 1.35f && db_i > 1) {
                    db_i--;
                    delta_b += 1.0f;
                    vs->thb_x1 = wb_ring_read(vs->dl_b, WB_DL_B, vs->wp_b, db_i + 1);
                    vs->thb_x2 = wb_ring_read(vs->dl_b, WB_DL_B, vs->wp_b, db_i + 2);
                } else if (delta_b > 2.65f && db_i < (int32_t)(WB_DL_B - 4u)) {
                    db_i++;
                    delta_b -= 1.0f;
                    vs->thb_x1 = wb_ring_read(vs->dl_b, WB_DL_B, vs->wp_b, db_i + 1);
                    vs->thb_x2 = wb_ring_read(vs->dl_b, WB_DL_B, vs->wp_b, db_i + 2);
                }
                delta_b = wb_clampf(delta_b, 1.35f, 2.65f);
                vs->d_int_b = (int16_t)db_i;

                /* Read nut and bridge incoming waves */
                float raw_nut = wb_ring_read(vs->dl_a, WB_DL_A, vs->wp_a, da_i);
                float v_nut_in = wb_thiran2_step(raw_nut, delta_a, &vs->th_x1, &vs->th_x2, &vs->th_y1, &vs->th_y2);
                float raw_brg = wb_ring_read(vs->dl_b, WB_DL_B, vs->wp_b, db_i);
                float v_brg_in = wb_thiran2_step(raw_brg, delta_b, &vs->thb_x1, &vs->thb_x2, &vs->thb_y1, &vs->thb_y2);

                /* Stiffness dispersion allpass on nut side */
                float disp_out = c_disp * v_nut_in + vs->disp_x1 - c_disp * vs->disp_y1;
                vs->disp_x1 = v_nut_in;
                vs->disp_y1 = wb_clampf(disp_out, -4.0f, 4.0f);
                v_nut_in = vs->disp_y1;

                /* Bridge reflection: inverting (-1) * string loss + sympathetic bridge coupling */
                float loss = 0.992f - (1.0f - tone) * 0.010f;
                vs->lp_z1 = vs->lp_z1 + g_lp * (v_brg_in - vs->lp_z1);
                float sym_inj = body01 * 0.030f * (0.35f + 0.65f * bore) * vs->sym_coup;
                float v_brg_refl = -vs->lp_z1 * loss + sym_inj;

                /* Nut reflection: inverting (-1) * gentle finger loss */
                vs->lp_z2 = vs->lp_z2 + (0.72f + 0.24f * tone) * (v_nut_in - vs->lp_z2);
                float v_nut_refl = -vs->lp_z2 * 0.996f;

                /* Friedlander / STK stick-slip bow friction junction */
                float v_bow = vs->press_env * (0.28f + 0.36f * press + 0.06f * turb01 * vs->breath_nz);
                float v_str = v_nut_refl + v_brg_refl;
                float dv = v_bow - v_str;
                float bx = fm_fabsf(dv) * (2.6f + 2.4f * (1.0f - press)) + 0.12f;
                float mu = 0.95f / (1.0f + bx * bx * bx);
                float f_bow = (0.45f + 0.95f * vs->press_env) * dv * mu;
                f_bow = fm_tanhf(f_bow * 1.15f) * 0.72f;

                if (!v->gate && vs->press_env < 0.02f)
                    f_bow *= vs->press_env * 50.0f; /* Seamless free-string ringdown on release */

                float v_nut_out = wb_clampf(v_brg_refl + f_bow, -2.5f, 2.5f);
                float v_brg_out = wb_clampf(v_nut_refl + f_bow, -2.5f, 2.5f);

                vs->dl_a[vs->wp_a] = v_nut_out;
                vs->wp_a = (vs->wp_a + 1u) % WB_DL_A;
                vs->dl_b[vs->wp_b] = v_brg_out;
                vs->wp_b = (vs->wp_b + 1u) % WB_DL_B;

                /* Bridge velocity pickup + DC blocker */
                float brg_sig = v_brg_in - vs->dc_x1 + 0.994f * vs->dc_y1;
                vs->dc_x1 = v_brg_in;
                vs->dc_y1 = brg_sig;
                y_wg_step = brg_sig * 1.85f;
            } else {
                /* ---- TOPOLOGIES 0..2: COUPLED WIND WAVEGUIDES (AIR JET / REED / LIP BRASS) ---- */
                float d_bore = wb_clampf(d_rem, 3.0f, (float)(WB_DL_A - 4u));
                int32_t da_i = vs->d_int_a;
                if (da_i < 1) {
                    da_i = (int32_t)fm_floorf(d_bore - 1.5f);
                    if (da_i < 1) da_i = 1;
                }
                float delta_a = d_bore - (float)da_i;
                if (delta_a < 1.35f && da_i > 1) {
                    da_i--;
                    delta_a += 1.0f;
                    vs->th_x1 = wb_ring_read(vs->dl_a, WB_DL_A, vs->wp_a, da_i + 1);
                    vs->th_x2 = wb_ring_read(vs->dl_a, WB_DL_A, vs->wp_a, da_i + 2);
                } else if (delta_a > 2.65f && da_i < (int32_t)(WB_DL_A - 4u)) {
                    da_i++;
                    delta_a -= 1.0f;
                    vs->th_x1 = wb_ring_read(vs->dl_a, WB_DL_A, vs->wp_a, da_i + 1);
                    vs->th_x2 = wb_ring_read(vs->dl_a, WB_DL_A, vs->wp_a, da_i + 2);
                }
                delta_a = wb_clampf(delta_a, 1.35f, 2.65f);
                vs->d_int_a = (int16_t)da_i;

                float raw_bore = wb_ring_read(vs->dl_a, WB_DL_A, vs->wp_a, da_i);
                float y_bore = wb_thiran2_step(raw_bore, delta_a, &vs->th_x1, &vs->th_x2, &vs->th_y1, &vs->th_y2);

                /* Stiffness/bore dispersion allpass */
                float disp_out = c_disp * y_bore + vs->disp_x1 - c_disp * vs->disp_y1;
                vs->disp_x1 = y_bore;
                vs->disp_y1 = wb_clampf(disp_out, -4.0f, 4.0f);
                y_bore = vs->disp_y1;

                /* Bore round-trip lowpass loss */
                vs->lp_z1 = vs->lp_z1 + g_lp * (y_bore - vs->lp_z1);
                float bore_lp = vs->lp_z1;

                if (model == WB_MOD_JET) {
                    /* AIR JET: jet-delay line in dl_b + AC-centered edgetone + open/stopped/ocarina morph */
                    float d_jet = wb_clampf(d_total * (0.34f + 0.28f * pos), 2.0f, (float)(WB_DL_B - 3u));
                    float jet_drive = vs->press_env * (0.65f + 0.45f * press);
                    float chiff = turb01 * (0.14f + 0.28f * (1.0f - vs->atk_env)) * vs->breath_nz;
                    float jet_in = -0.85f * bore_lp + chiff;
                    vs->dl_b[vs->wp_b] = wb_clampf(jet_in, -2.5f, 2.5f);
                    float y_jet = wb_ring_read_lin(vs->dl_b, WB_DL_B, vs->wp_b, d_jet);
                    vs->wp_b = (vs->wp_b + 1u) % WB_DL_B;

                    /* Center jet deflection with small embouchure asymmetry for rich 2nd harmonic */
                    float asym = 0.24f * (1.0f - wb_clampf(bore * 1.45f, 0.0f, 1.0f));
                    float jx = wb_clampf(y_jet * (1.65f + 0.95f * jet_drive) + asym, -2.5f, 2.5f);
                    float jet_nl = (jx - (jx * jx * jx) * 0.16f);
                    jet_nl = fm_tanhf(jet_nl * 1.18f) * (0.42f + 0.38f * jet_drive);

                    float j_dc = jet_nl - vs->dc_x1 + 0.992f * vs->dc_y1;
                    vs->dc_x1 = jet_nl;
                    vs->dc_y1 = j_dc;

                    float new_bore = wb_clampf(0.960f * bore_lp + 0.50f * j_dc, -2.5f, 2.5f);
                    vs->dl_a[vs->wp_a] = new_bore;
                    vs->wp_a = (vs->wp_a + 1u) % WB_DL_A;

                    float oca = wb_clampf((bore - 0.60f) * 2.5f, 0.0f, 1.0f);
                    float bell_rad = (new_bore - bore_lp) * 0.45f + new_bore * 0.78f;
                    y_wg_step = bell_rad * (1.0f - 0.40f * oca) + bore_lp * (0.55f * oca);
                } else if (model == WB_MOD_REED) {
                    /* REED: Negative-resistance reed flow + Cylindrical Clarinet (-D/2) <-> Conical Sax/Oboe (+D) */
                    float y_half = wb_ring_read_lin(vs->dl_a, WB_DL_A, vs->wp_a, wb_clampf(d_bore * 0.5f, 1.5f, (float)(WB_DL_A - 3u)));
                    /* v5.38 Valimaki & Karjalainen (ICMC 1994) / Smith (2010):
                     * Truncated-cone bell reflection R(s) = -(s + beta)/(s + alpha), alpha > beta > 0:
                     * HF gain = -0.94 (full reed bounce on DUDUK/OBOE/SHENAI/SAX), DC gain = -0.52 < 0 (zero DC latch cliff!). */
                    float cyl_mix = wb_clampf(1.0f - bore * 2.0f, 0.0f, 1.0f);
                    float a_cone = fm_expf(-6.2831853f * wb_clampf(f0_hz * 0.65f, 80.0f, 4000.0f) / (float)FS);
                    vs->jet_lp = (1.0f - a_cone) * bore_lp + a_cone * vs->jet_lp;
                    float cone_refl = -0.82f * (bore_lp - 0.45f * vs->jet_lp);
                    float bore_refl = cyl_mix * (-y_half * 0.964f) + (1.0f - cyl_mix) * cone_refl;

                    float p_mouth = vs->press_env * (0.56f + 0.44f * press) + 0.045f * turb01 * vs->breath_nz;
                    float dp = p_mouth - bore_refl;
                    float reed_open = wb_clampf(1.0f - dp * (0.95f + 0.42f * pos), -0.45f, 1.12f);
                    float reed_flow = (1.50f + 0.80f * press) * dp * reed_open;
                    float y_in = bore_refl + 0.68f * reed_flow;
                    y_in = fm_tanhf(y_in * 0.95f) * 0.92f;

                    vs->dl_a[vs->wp_a] = wb_clampf(y_in, -2.5f, 2.5f);
                    vs->wp_a = (vs->wp_a + 1u) % WB_DL_A;

                    float reed_ac = bore_refl - vs->dc_x1 + 0.994f * vs->dc_y1;
                    vs->dc_x1 = bore_refl;
                    vs->dc_y1 = reed_ac;
                    float flare = reed_ac - vs->bell_lp;
                    vs->bell_lp += (0.14f + 0.22f * tone) * (reed_ac - vs->bell_lp);
                    float y_raw = (reed_ac * (0.85f - 0.16f * (1.0f - cyl_mix)) + flare * (0.55f + 0.60f * (1.0f - cyl_mix))) * 1.40f;
                    /* v5.43 Viscothermal 1-pole reed bore HF loss (Fletcher & Rossing / Scavone, FS-invariant) */
                    float a_vt = 1.0f - fm_expf(-6.2831853f * (5200.0f + 4200.0f * tone) / fs_wg);
                    vs->exc_s1 += a_vt * (y_raw - vs->exc_s1);
                    y_wg_step = vs->exc_s1;
                } else {
                    /* LIP BRASS: Unconditionally stable TPT 2-pole blown-open lip valve (0-phase BP at f0) */
                    float f_lip = f0_hz * (0.98f + 0.04f * pos);
                    float la1, la2, la3;
                    wb_svf_coef(f_lip, fs_wg, 0.24f + 0.14f * (1.0f - press), &la1, &la2, &la3);

                    vs->jet_lp += 0.0035f * (bore_lp - vs->jet_lp);
                    float bore_ac = bore_lp - vs->jet_lp;
                    float p_mouth = vs->press_env * (0.56f + 0.44f * press) + 0.035f * turb01 * vs->breath_nz;
                    /* Outward-striking lip valve opens in-phase with positive bore pressure */
                    float dp_lip = 0.25f * p_mouth + 0.88f * bore_ac;
                    float lip_lp, lip_bp;
                    wb_svf_step(dp_lip, la1, la2, la3, &vs->exc_s1, &vs->exc_s2, &lip_lp, &lip_bp);

                    /* Zero-phase bandpass lip valve reinforces bore wave cleanly at f0 */
                    float lip_drv = lip_bp * (0.85f + 0.55f * press) + bore_ac * (0.68f + 0.16f * press);
                    float bore_new = fm_tanhf(lip_drv * 1.25f) * (0.65f + 0.30f * vs->press_env);

                    vs->dl_a[vs->wp_a] = wb_clampf(bore_new, -2.5f, 2.5f);
                    vs->wp_a = (vs->wp_a + 1u) % WB_DL_A;

                    /* Bell HPF radiation reflection */
                    float bell_cut = 0.07f + 0.18f * bore + 0.14f * tone;
                    vs->bell_lp += bell_cut * (bore_new - vs->bell_lp);
                    float bell_hp = bore_new - vs->bell_lp;
                    float br_ac = (bore_new * 0.65f + bell_hp * 0.95f) - vs->dc_x1 + 0.994f * vs->dc_y1;
                    vs->dc_x1 = bore_new * 0.65f + bell_hp * 0.95f;
                    vs->dc_y1 = br_ac;
                    y_wg_step = br_ac * 1.38f;
                }
            }

            vs->wg_y3 = vs->wg_y2;
            vs->wg_y2 = vs->wg_y1;
            vs->wg_y1 = vs->wg_y0;
            vs->wg_y0 = wb_clampf(y_wg_step, -2.5f, 2.5f);
        }

        /* Sub-rate output reconstruction: direct when k_sub == 1, Hermite4 + 2-pole anti-imaging LP when k_sub > 1 */
        float y_wg;
        if (vs->k_sub == 1u) {
            y_wg = vs->wg_y0;
        } else {
            float frac = (float)vs->sub_cnt / (float)vs->k_sub;
            float y_raw = fm_hermite4(frac, vs->wg_y3, vs->wg_y2, vs->wg_y1, vs->wg_y0);
            float ai_lp, ai_bp;
            wb_svf_step(y_raw, ai_a1, ai_a2, ai_a3, &vs->ai_s1, &vs->ai_s2, &ai_lp, &ai_bp);
            y_wg = ai_lp;
        }
        vs->sub_cnt++;
        if (vs->sub_cnt >= vs->k_sub)
            vs->sub_cnt = 0u;

        /* 2-pole coupled wooden body / bell / sympathetic bridge resonator bank (3 modes) */
        float body_sum = 0.0f;
        for (k = 0u; k < WB_BODY_MODES; k++) {
            float blp, bbp;
            float bw = (k == 0u) ? bw0 : ((k == 1u) ? bw1 : bw2);
            wb_svf_step(y_wg, b_a1[k], b_a2[k], b_a3[k], &vs->b_s1[k], &vs->b_s2[k], &blp, &bbp);
            body_sum += (bbp * 0.72f + blp * 0.28f) * bw;
        }
        vs->sym_coup = wb_clampf(body_sum, -1.5f, 1.5f);

        float body_mix = 0.14f + 0.86f * body01;
        float y_post = y_wg * (1.0f - 0.22f * body01) + body_sum * body_mix * 0.75f;

        /* Gentle bounded adaptive RMS leveling (~40 ms) keeping dynamic phrasing intact */
        vs->rms_env += 0.00075f * (y_post * y_post - vs->rms_env);
        float rms_cur = fm_sqrtf(vs->rms_env > 1e-6f ? vs->rms_env : 1e-6f);
        float norm_g = wb_clampf(0.58f / (0.045f + rms_cur), 0.90f, 3.80f);
        float y_norm = y_post * norm_g * vel_pre;

        /* Stereo acoustic radiation & early room bloom scaled by TURB */
        float st_lp, st_bp;
        wb_svf_step(y_norm, st_a1, st_a2, st_a3, &vs->st_s1, &vs->st_s2, &st_lp, &st_bp);
        float st_side = (st_bp * 0.25f + 0.040f * turb01 * vs->breath_nz) * (0.20f + 0.80f * turb01);

        float in_l = y_norm * pan_l + st_side;
        float in_r = y_norm * pan_r - st_side;

        /* DC blocker before ADAA1 soft-knee saturation so per-voice peak is strictly bounded */
        float dcl = in_l - vs->out_dc_xl + 0.9965f * vs->out_dc_yl;
        vs->out_dc_xl = in_l;
        vs->out_dc_yl = dcl;
        float dcr = in_r - vs->out_dc_xr + 0.9965f * vs->out_dc_yr;
        vs->out_dc_xr = in_r;
        vs->out_dc_yr = dcr;

        float sat_l = fm_tanh_adaa1(dcl * 1.28f, &vs->adaa_l_x1, &vs->adaa_l_F1) * 0.80f;
        float sat_r = fm_tanh_adaa1(dcr * 1.28f, &vs->adaa_r_x1, &vs->adaa_r_F1) * 0.80f;

        float amp = (a0 + da * (float)i) * voice_sc;
        out_l[i] += wb_clampf(sat_l * amp, -0.92f, 0.92f);
        out_r[i] += wb_clampf(sat_r * amp, -0.92f, 0.92f);
    }

    vs->th_x1 = wb_flushf(vs->th_x1); vs->th_x2 = wb_flushf(vs->th_x2);
    vs->th_y1 = wb_flushf(vs->th_y1); vs->th_y2 = wb_flushf(vs->th_y2);
    vs->thb_x1 = wb_flushf(vs->thb_x1); vs->thb_x2 = wb_flushf(vs->thb_x2);
    vs->thb_y1 = wb_flushf(vs->thb_y1); vs->thb_y2 = wb_flushf(vs->thb_y2);
    vs->disp_x1 = wb_flushf(vs->disp_x1); vs->disp_y1 = wb_flushf(vs->disp_y1);
    vs->lp_z1 = wb_flushf(vs->lp_z1); vs->lp_z2 = wb_flushf(vs->lp_z2);
    vs->dc_x1 = wb_flushf(vs->dc_x1); vs->dc_y1 = wb_flushf(vs->dc_y1);
    vs->bell_lp = wb_flushf(vs->bell_lp);
    vs->exc_s1 = wb_flushf(vs->exc_s1); vs->exc_s2 = wb_flushf(vs->exc_s2);
    vs->breath_nz = wb_flushf(vs->breath_nz);
    vs->sym_coup = wb_flushf(vs->sym_coup);
    vs->st_s1 = wb_flushf(vs->st_s1); vs->st_s2 = wb_flushf(vs->st_s2);
    vs->ai_s1 = wb_flushf(vs->ai_s1); vs->ai_s2 = wb_flushf(vs->ai_s2);
    vs->out_dc_xl = wb_flushf(vs->out_dc_xl); vs->out_dc_yl = wb_flushf(vs->out_dc_yl);
    vs->out_dc_xr = wb_flushf(vs->out_dc_xr); vs->out_dc_yr = wb_flushf(vs->out_dc_yr);
    for (k = 0u; k < WB_BODY_MODES; k++) {
        vs->b_s1[k] = wb_flushf(vs->b_s1[k]);
        vs->b_s2[k] = wb_flushf(vs->b_s2[k]);
    }
}

/* int16/int32 bus fallback wrapper using ul_voice_side_ptr() / ul_voice_side_commit() */
static void wind_bow_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    float fl[CTL], fr[CTL];
    uint32_t i;
    int32_t *vside = ul_voice_side_ptr();
    int has_side = 0;

    if (!out || n == 0u || n > CTL)
        return;
    for (i = 0u; i < n; i++)
        fl[i] = fr[i] = 0.0f;
    wind_bow_render_f32(t, v, fl, fr, n, m);
    for (i = 0u; i < n; i++) {
        float mid  = 0.5f * (fl[i] + fr[i]);
        float side = 0.5f * (fr[i] - fl[i]);
        int32_t ms = (int32_t)(mid * 32768.0f + (mid >= 0.0f ? 0.5f : -0.5f));
        out[i] += ms;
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

/* 40 Expressive Multi-Cultural Wind, Brass & Bowed String Presets (ZERO "INIT"):
 * {MODEL, PRESS, BORE, POS, DISP, TONE, BODY, TURB}, {A,D,S,R}, fenv, mono, FX, PAT */
static const preset_t WIND_BOW_PRESETS[N_WIND_BOW_PRESETS] = {
    /* AIR JET (0..6) */
    { "CONCERT FLUTE", { WB_MOD_JET,    82,  18,  46,  16,  94,  58,  34 }, {  8, 84, 114, 38 }, 16, 0, FX(0, 14, 24, 52), PAT(4) },
    { "ANDEAN QUENA",  { WB_MOD_JET,    86,  28,  52,  22,  86,  72,  48 }, { 10, 82, 112, 40 }, 18, 1, FX(0, 12, 28, 56), PAT(4) },
    { "SHAKUHACHI",    { WB_MOD_JET,    92,  22,  58,  28,  84,  68,  84 }, { 14, 80, 110, 44 }, 20, 1, FX(0, 10, 32, 62), PAT(4) },
    { "PANPIPE BREATH",  { WB_MOD_JET,    78,  58,  44,  20,  80,  76,  64 }, {  8, 80, 110, 42 }, 16, 0, FX(0, 16, 28, 54), PAT(3) },
    { "OCARINA PRO",   { WB_MOD_JET,    80, 116,  38,  10,  76,  92,  24 }, { 12, 82, 116, 36 }, 14, 0, FX(0, 12, 22, 50), PAT(3) },
    { "BASS FLUTE",    { WB_MOD_JET,    84,  34,  54,  18,  66,  86,  58 }, { 16, 86, 116, 48 }, 16, 1, FX(0, 14, 22, 54), PAT(8) },
    { "GLASS WHISTLE", { WB_MOD_JET,    90,  92,  32,  32, 108,  64,  30 }, {  6, 84, 112, 52 }, 20, 0, FX(0, 24, 34, 66), PAT(7) },

    /* REED (7..13) */
    { "CLARINET WOOD", { WB_MOD_REED,   82,  10,  42,  14,  82,  66,  28 }, {  6, 84, 114, 36 }, 18, 0, FX(0, 12, 20, 48), PAT(4) },
    { "TENOR SAX",     { WB_MOD_REED,   92,  76,  38,  20,  94,  74,  44 }, {  6, 82, 112, 34 }, 24, 1, FX(2, 14, 20, 44), PAT(4) },
    { "ARMENIAN DUDUK", { WB_MOD_REED,   80,  96,  46,  18,  70,  94,  36 }, { 18, 88, 118, 48 }, 16, 1, FX(0, 14, 28, 60), PAT(5) },
    { "SOLO OBOE",     { WB_MOD_REED,   86, 110,  28,  22,  98,  72,  26 }, {  6, 82, 114, 32 }, 20, 1, FX(0, 12, 22, 48), PAT(4) },
    { "ROYAL SHENAI",  { WB_MOD_REED,   96, 122,  20,  28, 108,  84,  38 }, {  4, 80, 114, 34 }, 26, 1, FX(2, 16, 26, 54), PAT(4) },
    { "BASS CLARINET", { WB_MOD_REED,   88,  14,  48,  16,  68,  84,  32 }, {  8, 86, 116, 40 }, 20, 1, FX(2, 10, 14, 38), PAT(8) },
    { "BARI SAX GROWL", { WB_MOD_REED,  102,  82,  24,  24,  86,  78,  52 }, {  4, 82, 114, 30 }, 28, 1, FX(6, 12, 14, 34), PAT(2) },

    /* LIP BRASS (14..19) */
    { "WARM HORN",     { WB_MOD_BRASS,  84,  22,  48,  16,  78,  74,  24 }, { 14, 88, 116, 44 }, 24, 0, FX(0, 18, 22, 54), PAT(5) },
    { "MUTED TRUMPET", { WB_MOD_BRASS,  90, 114,  34,  22,  96,  92,  32 }, {  4, 80, 108, 30 }, 28, 1, FX(2, 12, 26, 52), PAT(4) },
    { "ALPINE HORN",   { WB_MOD_BRASS,  86,  14,  54,  20,  82,  88,  28 }, { 18, 90, 118, 56 }, 20, 0, FX(0, 16, 36, 72), PAT(5) },
    { "VELVET FLUGEL", { WB_MOD_BRASS,  80,  32,  52,  14,  74,  76,  26 }, { 10, 86, 114, 40 }, 22, 1, FX(0, 14, 24, 52), PAT(4) },
    { "BRASS TROMBONE", { WB_MOD_BRASS,  94,  64,  36,  20,  94,  70,  30 }, {  8, 84, 114, 36 }, 26, 0, FX(2, 14, 18, 46), PAT(6) },
    { "TUBA SUB BORE", { WB_MOD_BRASS,  92,  18,  58,  16,  64,  84,  22 }, { 12, 86, 116, 42 }, 22, 1, FX(4,  8, 10, 32), PAT(8) },

    /* HELMHOLTZ BOW (20..27) */
    { "SOLO VIOLIN",   { WB_MOD_BOW,    88,  18,  26,  22,  96,  84,  34 }, { 22, 86, 118, 46 }, 20, 0, FX(0, 16, 22, 52), PAT(4) },
    { "WARM CELLO",    { WB_MOD_BOW,    84,  24,  34,  18,  80,  96,  30 }, { 26, 88, 118, 52 }, 18, 1, FX(0, 16, 20, 54), PAT(5) },
    { "SILK ERHU",     { WB_MOD_BOW,    90,  68,  22,  26,  92,  88,  38 }, { 20, 84, 118, 44 }, 22, 1, FX(0, 14, 28, 56), PAT(4) },
    { "SARANGI SYMPATHETIC",  { WB_MOD_BOW,    86, 112,  28,  30,  90, 108,  42 }, { 22, 88, 118, 54 }, 20, 0, FX(0, 20, 30, 60), PAT(4) },
    { "NYCKELHARPA",   { WB_MOD_BOW,    90, 118,  24,  34,  94, 112,  46 }, { 16, 86, 118, 50 }, 22, 0, FX(0, 22, 26, 56), PAT(3) },
    { "DOUBLE BASS",   { WB_MOD_BOW,    92,  16,  42,  16,  68, 104,  36 }, { 24, 86, 116, 46 }, 18, 1, FX(4,  8, 10, 34), PAT(8) },
    { "CHAMBER STRINGS", { WB_MOD_BOW,    82,  28,  44,  24,  86,  92,  68 }, { 34, 92, 120, 68 }, 16, 0, FX(0, 34, 24, 68), PAT(5) },
    { "SUL PONTICELLO", { WB_MOD_BOW,    94,  36,   6,  44, 108,  88,  52 }, { 28, 90, 118, 62 }, 24, 0, FX(0, 26, 32, 66), PAT(5) },

    /* PRE-COLUMBIAN ANDEAN ARCHAEOACOUSTIC (28..33) */
    { "CARAL CONDOR FLUTE",  { WB_MOD_JET,  94,  14,  24,  34, 104,  62,  54 }, {  6, 82, 110, 44 }, 22, 1, FX(0, 10, 34, 68), PAT(4) },
    { "NASCA CERAMIC ANTARA",{ WB_MOD_JET,  80,  68,  48,  26,  78,  88,  42 }, { 10, 84, 114, 46 }, 16, 0, FX(0, 18, 30, 58), PAT(3) },
    { "TARKA SONIDO RAJADO", { WB_MOD_REED,106,  38,  26,  42,  92,  82,  68 }, {  4, 80, 112, 34 }, 26, 1, FX(4, 14, 24, 52), PAT(4) },
    { "PINKILLO RAIN FLUTE", { WB_MOD_JET,  72,  44,  64,  14,  72,  70,  74 }, { 14, 86, 112, 50 }, 14, 0, FX(0, 22, 32, 64), PAT(5) },
    { "SICAN WHISTLE VESSEL",{ WB_MOD_JET,  76, 124,  74,   8,  64, 108,  36 }, { 20, 88, 116, 58 }, 12, 0, FX(0, 26, 40, 74), PAT(5) },
    { "SIKU HOCKETING",      { WB_MOD_JET,  88,  52,  34,  24,  90,  64,  56 }, {  3, 76, 102, 32 }, 20, 0, FX(0, 14, 38, 52), PAT(3) },

    /* LIVING TRADITIONAL ANDEAN (34..39) */
    { "QUENACHO WOOD",       { WB_MOD_JET,  78,  36,  60,  18,  62,  94,  52 }, { 16, 86, 116, 50 }, 16, 1, FX(0, 12, 26, 62), PAT(5) },
    { "QUENA DE BONE",       { WB_MOD_JET,  98,  12,  30,  30, 112,  50,  38 }, {  5, 82, 112, 36 }, 24, 1, FX(0,  8, 28, 56), PAT(4) },
    { "MOHOCENO BASS FLUTE", { WB_MOD_JET,  86,  48,  78,  22,  48, 104,  64 }, { 24, 90, 118, 56 }, 14, 1, FX(2, 10, 18, 54), PAT(8) },
    { "TOYO GIANT SIKU",     { WB_MOD_JET,  92,  82,  68,  28,  52, 112,  82 }, { 18, 88, 116, 60 }, 18, 1, FX(2, 16, 28, 66), PAT(8) },
    { "RONDADOR CHORD PIPE", { WB_MOD_JET,  76,  62,  42,  16,  96,  78,  48 }, { 14, 86, 116, 54 }, 18, 0, FX(0, 32, 34, 68), PAT(5) },
    { "ERKENCHO REED HORN",  { WB_MOD_REED,102, 104,  22,  36, 102,  92,  46 }, {  4, 82, 114, 38 }, 28, 1, FX(4, 10, 26, 58), PAT(4) },
    /* v5.34 City Pop Sax (+1 -> 41) */
    { "TOKYO ALTO SAX",      { WB_MOD_REED, 88,  42,  48,  24,  78,  84,  54 }, {  8, 84, 114, 40 }, 24, 1, FX(0, 18, 24, 46), PAT(4) }
};

static const char *const WIND_BOW_CAT[] = {
    "WIND", "WIND", "WIND", "WIND", "WIND", "BASS", "LEAD",
    "WIND", "WIND", "WIND", "WIND", "LEAD", "BASS", "BASS",
    "BRASS", "BRASS", "BRASS", "BRASS", "BRASS", "BASS",
    "STRING", "STRING", "STRING", "STRING", "STRING", "BASS", "PAD", "PAD",
    "WIND", "WIND", "LEAD", "WIND", "FX", "WIND",
    "WIND", "LEAD", "BASS", "BASS", "PAD", "LEAD", "WIND"
};
_Static_assert(NELEM(WIND_BOW_CAT) == NELEM(WIND_BOW_PRESETS), "WIND_BOW_CAT matches presets");

static const engine_t ENG_WIND_BOW = {
    .name       = "WIND-BOW",
    .page_title = { "EXCITER", "BORE / BODY" },
    .edit = {
        { "MODEL",  F_ENUM,   0, WB_MOD_N - 1, 0, N_WIND_BOW_MODEL, 0 },
        { "PRESS",  F_PCT,    0, 127,         84, 0, 0 },
        { "BORE",   F_PCT,    0, 127,         36, 0, 0 },
        { "POS",    F_PCT,    0, 127,         32, 0, 0 },
        { "DISP",   F_PCT,    0, 127,         24, 0, 0 },
        { "TONE",   F_CUTOFF, 0, 127,         86, 0, 0 },
        { "BODY",   F_PCT,    0, 127,         72, 0, 0 },
        { "TURB",   F_PCT,    0, 127,         40, 0, 0 },
    },
    .presets  = WIND_BOW_PRESETS,
    .npresets = NELEM(WIND_BOW_PRESETS),
    .knob     = { P_E1, P_E5, P_E6, P_E3 },
    .poly     = WB_POLY,
    .mem      = (uint16_t)sizeof(wind_bow_part_t),
    .keep     = 0u,
    .note_on  = wind_bow_note_on,
    .render   = wind_bow_render,
};

#endif /* UNLEASHED_ENG_WIND_BOW_C */
