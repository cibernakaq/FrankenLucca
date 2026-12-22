/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * #74 BRASS-LIP (ENG_BRASS_LIP, ENGI_BRASS_LIP = 74u):
 *   Physical-Modeling Brass Lip-Reed Waveguide Synthesizer
 *
 *   DSP Architecture:
 *     1. Elastic Sprung-Mass Lip-Valve Differential Resonator (m*x'' + b*x' + k*x = dP):
 *        - TPT bilinear 2nd-order mass-spring resonator driven by velocity/ADSR breath
 *          pressure + 15-bit LFSR turbulent breath noise & lip-slit collision nonlinearity
 *     2. Bidirectional Air-Column Waveguide Delay Line (44.1 kHz):
 *        - 4-point cubic Lagrange fractional delay interpolation tracking m->pitch16 +
 *          m->inc + m->fine with phase-delay loop compensation
 *        - Cylindrical-to-conical bore profile (BORE SHP), flaring bell reflection LP +
 *          bell radiation HP filter, and overblow partial push (OVERBLOW)
 *     3. 8 Selectable Acoustic Horn & Mute Modes (MUTE):
 *        - OPEN, STRAIGHT, HARMON, CUP, BUCKET, PLUNGER, ALPHORN, DIDG
 *     4. Stereo Haas & Early Brass Hall Room Reflection (HALL W) via out_l / out_r:
 *        - Mono-compatible mid/side early reflection delay taps
 *
 *   Zero heap allocations, zero libm calls (uses dsp_float.h), NaN/denormal guarded,
 *   native ENG_RENDER_F32 float32 + legacy int32 .render wrapper,
 *   sizeof(brass_lip_part_t) <= 24576 B.
 */
#ifndef UNLEASHED_ENG_BRASS_LIP_C
#define UNLEASHED_ENG_BRASS_LIP_C

#include "../dsp_float.h"
#include "../ul_vapro_wdf.h"
#include "../ul_dsp_compat.h"

#ifndef ENGI_BRASS_LIP
#define ENGI_BRASS_LIP 74u
#endif

#if NVOICE < 8u
#define BL_POLY NVOICE
#else
#define BL_POLY 8u
#endif

#define BL_DL            346u
#define BL_HAAS          28u
#define N_BRASS_PRESETS  35u

enum {
    BL_MUTE_OPEN = 0,
    BL_MUTE_STRAIGHT,
    BL_MUTE_HARMON,
    BL_MUTE_CUP,
    BL_MUTE_BUCKET,
    BL_MUTE_PLUNGER,
    BL_MUTE_ALPHORN,
    BL_MUTE_DIDG,
    BL_MUTE_N
};

static const char *const N_BL_MUTE[BL_MUTE_N] = {
    "OPEN", "STRAIGHT", "HARMON", "CUP", "BUCKET", "PLUNGER", "ALPHORN", "DIDG"
};

typedef struct {
    float           dl_fwd[BL_DL];
    float           dl_bwd[BL_DL];
    float           haas_dl[BL_HAAS];
    uint16_t        wp;
    uint16_t        haas_wp;
    uint32_t        lfsr;
    uint8_t         k_sub;
    uint8_t         sub_cnt;
    uint8_t         inited;
    uint8_t         rsv;

    /* Sprung-mass lip-valve TPT states & bore/bell filters */
    float           lip_s1;
    float           lip_s2;
    float           bell_lp;
    float           bore_lp;
    float           bore_dc_x;
    float           bore_dc_y;
    float           rad_lp;
    float           nz_lp;

    /* Mute / acoustic body dual-SVF states */
    float           m1_s1;
    float           m1_s2;
    float           m2_s1;
    float           m2_s2;

    /* Sub-rate Hermite reconstruction history + 2-pole anti-imaging LP */
    float           wg_y0;
    float           wg_y1;
    float           wg_y2;
    float           wg_y3;
    float           ai_s1;
    float           ai_s2;

    /* Envelope, dynamics, DC blocker, ADAA1 headroom & hall LP */
    float           press_env;
    float           rms_env;
    float           vel01;
    float           hall_lp;
    float           dc_xl;
    float           dc_yl;
    float           dc_xr;
    float           dc_yr;
    float           adaa_l_x1;
    float           adaa_l_F1;
    float           adaa_r_x1;
    float           adaa_r_F1;

    /* TPT parameter smoothers */
    ul_tpt_smooth_t sm_press;
    ul_tpt_smooth_t sm_bell;
    ul_tpt_smooth_t sm_over;
    ul_tpt_smooth_t sm_hall;
} brass_lip_vst_t;

typedef struct {
    brass_lip_vst_t v[BL_POLY];
} brass_lip_part_t;

#ifdef ENG_MEM_FITS
ENG_MEM_FITS("BRASS-LIP", sizeof(brass_lip_part_t));
#else
_Static_assert(sizeof(brass_lip_part_t) <= 24576u, "BRASS-LIP state over 24576 B");
#endif

static inline float bl_clampf(float x, float lo, float hi)
{
    return x < lo ? lo : (x > hi ? hi : x);
}

static inline float bl_flushf(float x)
{
    if (!(x >= -16.0f && x <= 16.0f))
        return 0.0f;
    return fm_flush(x);
}

/* 15-bit LFSR turbulent breath noise in [-1, 1] */
static inline float bl_lfsr_noise(uint32_t *st)
{
    uint32_t l = *st ? (*st & 0x7FFFu) : 0x4A31u;
    if (l == 0u)
        l = 0x4A31u;
    l = (l >> 1) | (((l ^ (l >> 1)) & 1u) << 14);
    *st = l;
    return (float)l * (2.0f / 32767.0f) - 1.0f;
}

/* Fast positive atan(num / den) approximation (max error < 0.003 rad) */
static inline float bl_atan_pos(float num, float den)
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

static inline float bl_ring_at(const float *buf, uint32_t len, uint32_t wp, int32_t delay_i)
{
    int32_t idx = (int32_t)wp - delay_i;
    while (idx < 0)
        idx += (int32_t)len;
    while ((uint32_t)idx >= len)
        idx -= (int32_t)len;
    return buf[(uint32_t)idx];
}

/* 4-point cubic Lagrange interpolation on nodes [-1, 0, 1, 2] for delay >= 2.0 */
static inline float bl_lagrange4_read(const float *buf, uint32_t len, uint32_t wp, float delay_f)
{
    float d = bl_clampf(delay_f, 2.0f, (float)(len - 4u));
    int32_t di = (int32_t)fm_floorf(d);
    float mu = d - (float)di;
    float y0 = bl_ring_at(buf, len, wp, di - 1);
    float y1 = bl_ring_at(buf, len, wp, di);
    float y2 = bl_ring_at(buf, len, wp, di + 1);
    float y3 = bl_ring_at(buf, len, wp, di + 2);
    float m_m1 = mu - 1.0f;
    float m_m2 = mu - 2.0f;
    float m_p1 = mu + 1.0f;
    float c0 = (-1.0f / 6.0f) * mu * m_m1 * m_m2;
    float c1 = 0.5f * m_p1 * m_m1 * m_m2;
    float c2 = -0.5f * m_p1 * mu * m_m2;
    float c3 = (1.0f / 6.0f) * m_p1 * mu * m_m1;
    return c0 * y0 + c1 * y1 + c2 * y2 + c3 * y3;
}

static inline void bl_svf_coef(float fc_hz, float fs, float k_damp, float *a1, float *a2, float *a3)
{
    float fc = bl_clampf(fc_hz, 24.0f, fs * 0.43f);
    float g = fm_tanf(FM_PI * fc / fs);
    float k = bl_clampf(k_damp, 0.08f, 2.4f);
    float d = 1.0f / (1.0f + g * (g + k));
    *a1 = d;
    *a2 = g * d;
    *a3 = g * (*a2);
}

static inline void bl_svf_step(float in, float a1, float a2, float a3,
                               float *s1, float *s2, float *lp, float *bp)
{
    float v3 = in - *s2;
    float v1 = a1 * (*s1) + a2 * v3;
    float v2 = (*s2) + a2 * (*s1) + a3 * v3;
    *s1 = bl_clampf(2.0f * v1 - *s1, -6.0f, 6.0f);
    *s2 = bl_clampf(2.0f * v2 - *s2, -6.0f, 6.0f);
    *bp = v1;
    *lp = v2;
}

static void brass_lip_note_on(track_t *t, voice_t *v)
{
    uint32_t ti = (uint32_t)(t - trk);
    uint32_t vi = (uint32_t)(v - t->v);
    brass_lip_part_t *pm;
    brass_lip_vst_t *vs;
    const int16_t *p = t->p;
    uint32_t inc, i;
    float dt, period, vel01;

    if (ti >= NPART)
        ti %= NPART;
    if (vi >= BL_POLY)
        return;

    pm = (brass_lip_part_t *)ENG_MEM(ti);
    vs = &pm->v[vi];
    vel01 = bl_clampf((float)v->vel * (1.0f / 127.0f), 0.14f, 1.0f);

    if (!vs->inited) {
        memset(vs, 0, sizeof *vs);
        vs->inited = 1u;
        ul_tpt_smooth_snap(&vs->sm_press, (float)clamp(p[P_E0], 0, 127) * (1.0f / 127.0f));
        ul_tpt_smooth_snap(&vs->sm_bell, (float)clamp(p[P_E3], 0, 127) * (1.0f / 127.0f));
        ul_tpt_smooth_snap(&vs->sm_over, (float)clamp(p[P_E6], 0, 127) * (1.0f / 127.0f));
        ul_tpt_smooth_snap(&vs->sm_hall, (float)clamp(p[P_E7], 0, 127) * (1.0f / 127.0f));
    } else {
        memset(vs->dl_fwd, 0, sizeof vs->dl_fwd);
        memset(vs->dl_bwd, 0, sizeof vs->dl_bwd);
        vs->lip_s1 = 0.0f;
        vs->lip_s2 = 0.0f;
        vs->bell_lp = 0.0f;
        vs->bore_lp = 0.0f;
        vs->bore_dc_x = 0.0f;
        vs->bore_dc_y = 0.0f;
        vs->rad_lp = 0.0f;
        vs->wg_y0 = vs->wg_y1 = vs->wg_y2 = vs->wg_y3 = 0.0f;
    }

    vs->lfsr = (0x3A5Bu ^ (vi * 0x1F2Du) ^ (v->age * 0x05B3u)) & 0x7FFFu;
    if (vs->lfsr == 0u)
        vs->lfsr = 0x4A31u;
    vs->vel01 = vel01;
    vs->press_env = 0.38f + 0.42f * vel01;
    vs->rms_env = 0.105f;
    vs->wp = 0u;
    vs->sub_cnt = 0u;

    inc = pitch_inc((uint32_t)clamp(v->pitch_cur, 0, 2047));
    if (inc == 0u)
        inc = 1u;
    dt = bl_clampf((float)inc * (1.0f / 4294967296.0f), 1e-5f, 0.45f);
    period = 1.0f / dt;
    if (period <= 680.0f)
        vs->k_sub = 1u;
    else if (period <= 1360.0f)
        vs->k_sub = 2u;
    else
        vs->k_sub = 4u;

    /* Deterministic brass embouchure attack transient to ignite standing wave cleanly across C2..C6 */
    {
        float puff = 0.22f * (0.45f + 0.55f * vel01);
        float ph_ofs = (float)(vi & 3u) * 0.25f;
        uint32_t seed_len = (period > 48.0f) ? 18u : 6u;
        for (i = 0u; i < seed_len; i++) {
            float env = 1.0f - (float)i / (float)seed_len;
            float seed = puff * env * fm_sin_turns(ph_ofs + (float)i / (float)seed_len);
            vs->dl_fwd[(BL_DL - 1u - i) % BL_DL] = seed;
        }
        vs->lip_s1 = 0.16f * vel01;
    }
}

static void brass_lip_render_f32(track_t *t, voice_t *v, float *out_l, float *out_r, uint32_t n, const vmod_t *m)
{
    uint32_t ti = (uint32_t)(t - trk);
    uint32_t vi = (uint32_t)(v - t->v);
    brass_lip_part_t *pm;
    brass_lip_vst_t *vs;
    const int16_t *p = t->p;
    float fs = (float)FS;
    float inv_fs = 1.0f / fs;

    if (!out_l || !out_r || n == 0u || n > CTL || vi >= BL_POLY)
        return;
    if (ti >= NPART)
        ti %= NPART;

    pm = (brass_lip_part_t *)ENG_MEM(ti);
    vs = &pm->v[vi];
    if (!vs->inited)
        brass_lip_note_on(t, v);

    /* Read parameters & performance modulation */
    float at01 = (float)clamp((int)t->at, 0, 127) * (1.0f / 127.0f);
    float mw01 = (float)clamp((int)t->mw, 0, 127) * (1.0f / 127.0f);
    float cut_mod = m ? ((float)m->cutoff * (1.0f / (127.0f * 256.0f))) : 0.0f;
    float shp_mod = m ? ((float)(m->shape - (64 << 8)) * (0.45f / 16384.0f)) : 0.0f;

    float press_tgt = bl_clampf((float)clamp(p[P_E0], 0, 127) * (1.0f / 127.0f) + 0.22f * at01 + 0.16f * mw01, 0.05f, 1.15f);
    float tens_bi   = bl_clampf((float)clamp(p[P_E1], -64, 63) * (1.0f / 63.0f), -1.0f, 1.0f);
    float bore01    = bl_clampf((float)clamp(p[P_E2], 0, 127) * (1.0f / 127.0f) + shp_mod, 0.0f, 1.0f);
    float bell_tgt  = bl_clampf((float)clamp(p[P_E3], 0, 127) * (1.0f / 127.0f) + 0.45f * cut_mod + 0.20f * at01, 0.05f, 1.15f);
    uint32_t mute_mode = (uint32_t)clamp(p[P_E4], 0, (int)BL_MUTE_N - 1);
    float breath01  = bl_clampf((float)clamp(p[P_E5], 0, 127) * (1.0f / 127.0f), 0.0f, 1.0f);
    float over_tgt  = bl_clampf((float)clamp(p[P_E6], 0, 127) * (1.0f / 127.0f) + 0.24f * at01 + 0.16f * cut_mod, 0.0f, 1.15f);
    float hall_tgt  = bl_clampf((float)clamp(p[P_E7], 0, 127) * (1.0f / 127.0f), 0.0f, 1.0f);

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

    float dt_1x = bl_clampf((float)inc * (1.0f / 4294967296.0f), 1e-5f, 0.44f);
    float f0_hz = dt_1x * fs;
    uint32_t k_sub = vs->k_sub ? vs->k_sub : 1u;
    float fs_wg = fs / (float)k_sub;
    float period_wg = bl_clampf(fs_wg / f0_hz, 6.0f, (float)(BL_DL * 2u - 10u));

    float g_sm = ul_tpt_smooth_G(90.0f, fs);
    float env_q15 = m ? bl_clampf((float)m->envq15 * (1.0f / 32768.0f), 0.0f, 1.0f) : 1.0f;
    float atk_ms = 0.0020f + 0.0060f * (1.0f - vs->vel01);
    float atk_g = 1.0f - fm_expf(-inv_fs / atk_ms);
    float rel_g = 1.0f - fm_expf(-inv_fs / 0.024f);

    /* Outer voice_amp ramp calibrated for <= 0.44 solo C4 peak & 0.08..0.22 RMS */
    float a0 = m ? ((float)m->amp0 * (1.0f / 32768.0f)) : 1.0f;
    float a1 = m ? ((float)m->amp1 * (1.0f / 32768.0f)) : 1.0f;
    float da = (a1 - a0) / (float)n;
    float voice_sc = (float)VOICE_FS * (1.0f / 32768.0f) * 0.495f;
    float vel_pre = 0.44f + 0.60f * vs->vel01;

    /* Stereo voice pan + Haas early brass hall width */
    float pan01 = 0.5f + (float)clamp(p[P_PAN], -64, 63) * (0.45f / 64.0f);
    float pan_l = fm_cosf(pan01 * (0.5f * FM_PI));
    float pan_r = fm_sinf(pan01 * (0.5f * FM_PI));
    float hall_lp_g = 1.0f - fm_expf(-inv_fs * FM_TWO_PI * 2600.0f);
    int is_mono = (p[P_VOICE] == V_MONO) ? 1 : 0;

    /* Hoist anti-imaging SVF coefficients outside sample loop */
    float ai_a1 = 0.0f, ai_a2 = 0.0f, ai_a3 = 0.0f;
    if (k_sub > 1u) {
        float ai_fc = bl_clampf(0.42f * (float)FS / (float)k_sub, 1200.0f, (float)FS * 0.42f);
        bl_svf_coef(ai_fc, (float)FS, 1.4142f, &ai_a1, &ai_a2, &ai_a3);
    }

    /* Hoist mute SVF coefficients (updated every 8 samples inside loop for smooth sweeps at 1/8th tanf cost) */
    float ma1 = 0.0f, ma2 = 0.0f, ma3 = 0.0f, mb1 = 0.0f, mb2 = 0.0f, mb3 = 0.0f;

    uint32_t i;
    for (i = 0u; i < n; i++) {
        float press_cur = ul_tpt_smooth_step(&vs->sm_press, press_tgt, g_sm);
        float bell_cur  = ul_tpt_smooth_step(&vs->sm_bell, bell_tgt, g_sm);
        float over_cur  = ul_tpt_smooth_step(&vs->sm_over, over_tgt, g_sm);
        float hall_cur  = ul_tpt_smooth_step(&vs->sm_hall, hall_tgt, g_sm);

        /* Embouchure breath pressure envelope */
        float target_p = v->gate
            ? bl_clampf((0.46f + 0.54f * press_cur) * (0.45f + 0.55f * vs->vel01) * (0.40f + 0.60f * env_q15), 0.12f, 1.15f)
            : bl_clampf(0.32f * env_q15, 0.0f, 1.0f);
        if (target_p > vs->press_env)
            vs->press_env += atk_g * (target_p - vs->press_env);
        else
            vs->press_env += rel_g * (target_p - vs->press_env);

        /* Turbulent LFSR breath noise (1-pole colorized) */
        float raw_nz = bl_lfsr_noise(&vs->lfsr);
        vs->nz_lp += 0.24f * (raw_nz - vs->nz_lp);
        float breath_nz = 0.55f * raw_nz + 0.45f * vs->nz_lp;

        /* Step physical waveguide at fs_wg (1x for C2..C6, sub-rate below 64.8 Hz) */
        if (vs->sub_cnt == 0u) {
            /* Bell reflection lowpass cutoff (key-tracked so C6 keeps oscillation margin) */
            float f_bell_refl = bl_clampf(f0_hz * (2.6f + 4.4f * bell_cur) * (1.15f - 0.35f * bore01),
                                          950.0f, fs_wg * 0.43f);
            float g_bell = 1.0f - fm_expf(-(1.0f / fs_wg) * FM_TWO_PI * f_bell_refl);
            g_bell = bl_clampf(g_bell, 0.12f, 0.86f);

            /* Bore loop damping (cylindrical crisp vs conical warm) */
            float g_bore = bl_clampf(0.76f - 0.38f * bore01 + 0.14f * bell_cur, 0.22f, 0.88f);

            /* Phase-delay compensation at f0 for bell_lp + bore_lp + lip resonator */
            float w0 = bl_clampf(FM_TWO_PI * f0_hz / fs_wg, 1e-4f, FM_PI * 0.85f);
            float sw0 = fm_sinf(w0);
            float cw0 = fm_cosf(w0);
            float a_bell = 1.0f - g_bell;
            float a_bore = 1.0f - g_bore;
            float tau_bell = bl_atan_pos(a_bell * sw0, 1.0f - a_bell * cw0) / w0;
            float tau_bore = bl_atan_pos(a_bore * sw0, 1.0f - a_bore * cw0) / w0;
            float tau_lip = 0.014f * period_wg;
            float d_total = bl_clampf(period_wg - tau_bell - tau_bore - tau_lip, 4.5f, (float)(BL_DL * 2u - 8u));
            float d_fwd = d_total * 0.50f;
            float d_bwd = d_total - d_fwd;

            /* Read bidirectional air-column delay lines via 4-point Lagrange interpolation */
            float p_fwd_end = bl_lagrange4_read(vs->dl_fwd, BL_DL, vs->wp, d_fwd);
            float p_bwd_end = bl_lagrange4_read(vs->dl_bwd, BL_DL, vs->wp, d_bwd);

            /* Bell reflection LP (returns into backward waveguide) & radiated bell energy */
            vs->bell_lp += g_bell * (p_fwd_end - vs->bell_lp);
            float refl_gain = 0.84f + 0.07f * (1.0f - bore01) + 0.03f * press_cur;
            float p_bell_refl = vs->bell_lp * refl_gain;

            /* Subtle bore-shape conical/cylindrical reflection balance */
            vs->bore_lp += g_bore * (p_bell_refl - vs->bore_lp);
            float p_bwd_in = vs->bore_lp * (0.97f - 0.03f * bore01);

            /* Sub-5 Hz DC-block returning mouthpiece pressure wave (negligible phase shift at C2+) */
            float bore_ac = p_bwd_end - vs->bore_dc_x + 0.9992f * vs->bore_dc_y;
            vs->bore_dc_x = p_bwd_end;
            vs->bore_dc_y = bore_ac;

            /* Elastic sprung-mass lip-valve differential resonator: m*x'' + b*x' + k*x = dP */
            float lip_mul = fm_exp2f(tens_bi * (1.5f / 12.0f));
            float f_lip = bl_clampf(f0_hz * lip_mul, 28.0f, fs_wg * 0.41f);
            float lip_k = bl_clampf(0.26f + 0.12f * (1.0f - press_cur) - 0.06f * over_cur, 0.12f, 0.44f);
            float la1, la2, la3;
            bl_svf_coef(f_lip, fs_wg, lip_k, &la1, &la2, &la3);

            float p_mouth = vs->press_env + (0.015f + 0.090f * breath01) * breath_nz * (0.35f + 0.65f * vs->press_env);
            /* Adachi-Sato outward-striking lip valve: pressure difference drives mass-spring */
            float dp_lip = 0.34f * p_mouth - 0.88f * bore_ac;
            float lip_x, lip_v;
            bl_svf_step(0.24f * p_mouth + 0.88f * bore_ac, la1, la2, la3, &vs->lip_s1, &vs->lip_s2, &lip_x, &lip_v);

            /* Asymmetric lip-slit opening & Bernoulli nonlinear flow ~ x_open * sqrt(|dP|) * sgn(dP) */
            float x_slit = lip_x * (0.14f + 0.20f * over_cur) + lip_v * (0.88f + 0.44f * press_cur);
            float x_open = x_slit > -0.18f ? (x_slit + 0.18f) : 0.0f;
            float adp = fm_fabsf(dp_lip);
            float bern_sqrt = fm_sqrtf(adp + 0.04f) - 0.20f;
            if (bern_sqrt < 0.0f) bern_sqrt = 0.0f;
            float bern_sgn = (dp_lip >= 0.0f) ? 1.0f : -1.0f;
            float bern_flow = x_open * bern_sqrt * bern_sgn * 0.55f;
            float tanh_flow = fm_tanhf((0.95f + 0.65f * over_cur) * (x_open - 0.16f));
            float flow_drive = (0.64f + 0.46f * press_cur + 0.34f * over_cur) * (0.65f * tanh_flow + 0.35f * bern_flow);
            float p_fwd_in = fm_tanhf((0.72f * bore_ac + 0.68f * flow_drive + 0.035f * breath01 * breath_nz) * (0.95f + 0.25f * over_cur))
                           * (0.64f + 0.32f * vs->press_env);

            vs->dl_fwd[vs->wp] = bl_clampf(p_fwd_in, -2.5f, 2.5f);
            vs->dl_bwd[vs->wp] = bl_clampf(p_bwd_in, -2.5f, 2.5f);
            vs->wp++;
            if (vs->wp >= BL_DL)
                vs->wp = 0u;

            /* Bell radiation filter: HP complement (transmitted energy) + bore body blend */
            float f_rad = bl_clampf(f0_hz * (0.85f + 1.80f * bell_cur) + 140.0f * (1.0f - bore01), 90.0f, fs_wg * 0.42f);
            float g_rad = 1.0f - fm_expf(-(1.0f / fs_wg) * FM_TWO_PI * f_rad);
            vs->rad_lp += g_rad * (p_fwd_end - vs->rad_lp);
            float p_rad_hp = p_fwd_end - vs->rad_lp;
            float body_w = 0.42f + 0.36f * bore01;
            float rad_w  = 0.72f + 0.58f * bell_cur + 0.25f * over_cur;
            float y_wg_step = (p_fwd_end * body_w + p_rad_hp * rad_w)
                            + 0.024f * breath01 * breath_nz * vs->press_env;

            vs->wg_y3 = vs->wg_y2;
            vs->wg_y2 = vs->wg_y1;
            vs->wg_y1 = vs->wg_y0;
            vs->wg_y0 = bl_clampf(y_wg_step, -2.5f, 2.5f);
        }

        float y_wg;
        if (k_sub == 1u) {
            y_wg = vs->wg_y0;
        } else {
            float frac = (float)vs->sub_cnt / (float)k_sub;
            float y_raw = fm_hermite4(frac, vs->wg_y3, vs->wg_y2, vs->wg_y1, vs->wg_y0);
            float ai_lp, ai_bp;
            bl_svf_step(y_raw, ai_a1, ai_a2, ai_a3, &vs->ai_s1, &vs->ai_s2, &ai_lp, &ai_bp);
            y_wg = ai_lp;
        }
        /* Pre-mute gentle ADAA1 saturation preserves mute SVF differentiation */
        y_wg = fm_tanh_adaa1(y_wg * 1.30f, &vs->adaa_l_x1, &vs->adaa_l_F1) * 0.78f;
        vs->sub_cnt++;
        if (vs->sub_cnt >= k_sub)
            vs->sub_cnt = 0u;

        /* 8 Selectable Acoustic Horn & Mute Modes (dual ZDF SVF shaping, coeffs refreshed every 8 samples) */
        float y_mute = y_wg;
        {
            float lp1, bp1, lp2, bp2;
            float mod_sweep = bl_clampf(0.35f * vs->press_env + 0.45f * bell_cur + 0.35f * cut_mod + 0.25f * at01, 0.0f, 1.2f);
            int upd_m = ((i & 7u) == 0u);
            switch (mute_mode) {
            case BL_MUTE_STRAIGHT:
                if (upd_m) {
                    bl_svf_coef(2150.0f + 700.0f * bell_cur, fs, 0.45f, &ma1, &ma2, &ma3);
                    bl_svf_coef(340.0f, fs, 1.10f, &mb1, &mb2, &mb3);
                }
                bl_svf_step(y_wg, ma1, ma2, ma3, &vs->m1_s1, &vs->m1_s2, &lp1, &bp1);
                bl_svf_step(y_wg, mb1, mb2, mb3, &vs->m2_s1, &vs->m2_s2, &lp2, &bp2);
                y_mute = (y_wg - 0.48f * lp2) * 0.98f + bp1 * 1.06f;
                break;
            case BL_MUTE_HARMON:
                if (upd_m) {
                    bl_svf_coef(1150.0f + 1150.0f * mod_sweep, fs, 0.28f, &ma1, &ma2, &ma3);
                    bl_svf_coef(580.0f, fs, 0.90f, &mb1, &mb2, &mb3);
                }
                bl_svf_step(y_wg, ma1, ma2, ma3, &vs->m1_s1, &vs->m1_s2, &lp1, &bp1);
                bl_svf_step(y_wg - lp1 * 0.25f, mb1, mb2, mb3, &vs->m2_s1, &vs->m2_s2, &lp2, &bp2);
                y_mute = (y_wg - lp2 * 0.65f) * 0.45f + bp1 * 0.92f;
                break;
            case BL_MUTE_CUP:
                if (upd_m) {
                    bl_svf_coef(1350.0f + 650.0f * bell_cur, fs, 0.75f, &ma1, &ma2, &ma3);
                    bl_svf_coef(520.0f, fs, 0.85f, &mb1, &mb2, &mb3);
                }
                bl_svf_step(y_wg, ma1, ma2, ma3, &vs->m1_s1, &vs->m1_s2, &lp1, &bp1);
                bl_svf_step(lp1, mb1, mb2, mb3, &vs->m2_s1, &vs->m2_s2, &lp2, &bp2);
                y_mute = lp1 * 0.78f + bp2 * 0.34f;
                break;
            case BL_MUTE_BUCKET:
                if (upd_m) {
                    bl_svf_coef(880.0f + 420.0f * bell_cur, fs, 0.82f, &ma1, &ma2, &ma3);
                    bl_svf_coef(270.0f, fs, 0.72f, &mb1, &mb2, &mb3);
                }
                bl_svf_step(y_wg, ma1, ma2, ma3, &vs->m1_s1, &vs->m1_s2, &lp1, &bp1);
                bl_svf_step(lp1, mb1, mb2, mb3, &vs->m2_s1, &vs->m2_s2, &lp2, &bp2);
                y_mute = lp1 * 0.76f + bp2 * 0.44f;
                break;
            case BL_MUTE_PLUNGER:
                if (upd_m) {
                    bl_svf_coef(520.0f + 1650.0f * mod_sweep, fs, 0.34f, &ma1, &ma2, &ma3);
                    bl_svf_coef(2800.0f, fs, 0.95f, &mb1, &mb2, &mb3);
                }
                bl_svf_step(y_wg, ma1, ma2, ma3, &vs->m1_s1, &vs->m1_s2, &lp1, &bp1);
                bl_svf_step(lp1 * 0.70f + bp1 * 0.75f, mb1, mb2, mb3, &vs->m2_s1, &vs->m2_s2, &lp2, &bp2);
                y_mute = lp2 * 0.92f;
                break;
            case BL_MUTE_ALPHORN:
                if (upd_m) {
                    bl_svf_coef(240.0f + 120.0f * (1.0f - bore01), fs, 0.65f, &ma1, &ma2, &ma3);
                    bl_svf_coef(720.0f + 500.0f * bell_cur, fs, 0.70f, &mb1, &mb2, &mb3);
                }
                bl_svf_step(y_wg, ma1, ma2, ma3, &vs->m1_s1, &vs->m1_s2, &lp1, &bp1);
                bl_svf_step(y_wg, mb1, mb2, mb3, &vs->m2_s1, &vs->m2_s2, &lp2, &bp2);
                y_mute = y_wg * 0.44f + bp1 * 0.30f + lp2 * 0.28f;
                break;
            case BL_MUTE_DIDG:
                if (upd_m) {
                    bl_svf_coef(420.0f + 260.0f * mod_sweep, fs, 0.32f, &ma1, &ma2, &ma3);
                    bl_svf_coef(1180.0f + 540.0f * mod_sweep, fs, 0.38f, &mb1, &mb2, &mb3);
                }
                bl_svf_step(y_wg, ma1, ma2, ma3, &vs->m1_s1, &vs->m1_s2, &lp1, &bp1);
                bl_svf_step(y_wg, mb1, mb2, mb3, &vs->m2_s1, &vs->m2_s2, &lp2, &bp2);
                y_mute = y_wg * 0.46f + bp1 * 0.72f + bp2 * 0.52f;
                break;
            case BL_MUTE_OPEN:
            default:
                if (upd_m) {
                    bl_svf_coef(bl_clampf(1600.0f + 3600.0f * bell_cur, 800.0f, fs * 0.41f), fs, 0.78f, &ma1, &ma2, &ma3);
                    bl_svf_coef(bl_clampf(f0_hz * 2.2f + 220.0f, 180.0f, 2400.0f), fs, 0.85f, &mb1, &mb2, &mb3);
                }
                bl_svf_step(y_wg, ma1, ma2, ma3, &vs->m1_s1, &vs->m1_s2, &lp1, &bp1);
                bl_svf_step(lp1, mb1, mb2, mb3, &vs->m2_s1, &vs->m2_s2, &lp2, &bp2);
                y_mute = lp1 * 0.80f + bp2 * 0.20f;
                break;
            }
        }

        /* Gentle bounded adaptive RMS leveling (~25 ms) keeping velocity phrasing intact */
        vs->rms_env += 0.0014f * (y_mute * y_mute - vs->rms_env);
        float rms_cur = fm_sqrtf(vs->rms_env > 1e-6f ? vs->rms_env : 1e-6f);
        float norm_g = bl_clampf(0.55f / (0.032f + rms_cur), 0.62f, 2.95f);
        float y_norm = y_mute * norm_g * vel_pre;

        /* Stereo Haas & early brass hall room reflection (mono-compatible L/R) */
        vs->haas_dl[vs->haas_wp] = bl_clampf(y_norm, -2.5f, 2.5f);
        uint32_t tap1 = (vs->haas_wp + BL_HAAS - 17u) % BL_HAAS;
        uint32_t tap2 = (vs->haas_wp + BL_HAAS - 27u) % BL_HAAS;
        vs->haas_wp++;
        if (vs->haas_wp >= BL_HAAS)
            vs->haas_wp = 0u;

        float hall_raw = 0.65f * vs->haas_dl[tap1] - 0.55f * vs->haas_dl[tap2];
        vs->hall_lp += hall_lp_g * (hall_raw - vs->hall_lp);
        float hall_w = is_mono ? 0.0f : (0.10f + 0.30f * hall_cur);
        float pan_sgn = (vi & 1u) ? 1.0f : -1.0f;
        float side_sig = vs->hall_lp * hall_w * pan_sgn;

        float in_l = y_norm * pan_l + side_sig;
        float in_r = y_norm * pan_r - side_sig;

        /* Output DC blocker + clean soft-knee headroom (no ±0.134f brickwall clip) */
        float dcl = in_l - vs->dc_xl + 0.9965f * vs->dc_yl;
        vs->dc_xl = in_l;
        vs->dc_yl = dcl;
        float dcr = in_r - vs->dc_xr + 0.9965f * vs->dc_yr;
        vs->dc_xr = in_r;
        vs->dc_yr = dcr;

        float sat_l = fm_tanhf(dcl * 1.15f) * 0.78f;
        float sat_r = fm_tanhf(dcr * 1.15f) * 0.78f;

        float amp = (a0 + da * (float)i) * voice_sc;
        out_l[i] += bl_clampf(sat_l * amp, -0.92f, 0.92f);
        out_r[i] += bl_clampf(sat_r * amp, -0.92f, 0.92f);
    }

    vs->lip_s1    = bl_flushf(vs->lip_s1);
    vs->lip_s2    = bl_flushf(vs->lip_s2);
    vs->bell_lp   = bl_flushf(vs->bell_lp);
    vs->bore_lp   = bl_flushf(vs->bore_lp);
    vs->bore_dc_x = bl_flushf(vs->bore_dc_x);
    vs->bore_dc_y = bl_flushf(vs->bore_dc_y);
    vs->rad_lp    = bl_flushf(vs->rad_lp);
    vs->nz_lp     = bl_flushf(vs->nz_lp);
    vs->m1_s1     = bl_flushf(vs->m1_s1);
    vs->m1_s2     = bl_flushf(vs->m1_s2);
    vs->m2_s1     = bl_flushf(vs->m2_s1);
    vs->m2_s2     = bl_flushf(vs->m2_s2);
    vs->ai_s1     = bl_flushf(vs->ai_s1);
    vs->ai_s2     = bl_flushf(vs->ai_s2);
    vs->hall_lp   = bl_flushf(vs->hall_lp);
    vs->dc_xl     = bl_flushf(vs->dc_xl);
    vs->dc_yl     = bl_flushf(vs->dc_yl);
    vs->dc_xr     = bl_flushf(vs->dc_xr);
    vs->dc_yr     = bl_flushf(vs->dc_yr);
}

static void brass_lip_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    float fl[CTL], fr[CTL];
    int32_t *vside = ul_voice_side_ptr();
    int has_side = 0;
    uint32_t i;

    if (!out || n == 0u || n > CTL)
        return;

    for (i = 0u; i < n; i++)
        fl[i] = fr[i] = 0.0f;
    brass_lip_render_f32(t, v, fl, fr, n, m);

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

/* 34 Curated World, Andean & Symphonic Brass Presets (ZERO "INIT"):
 * {PRESSURE, LIP_TENS, BORE_SHP, BELL_FLR, MUTE, BREATH, OVERBLOW, HALL_W}, {A,D,S,R}, fenv, mono, FX, PAT */
static const preset_t BRASS_LIP_PRESETS[N_BRASS_PRESETS] = {
    { "FRENCH HORN",  {  84,  -6,  72,  68, BL_MUTE_OPEN,     22,  24,  68 }, { 14, 88, 118, 46 }, 22, 0, FX(0, 14, 24, 62), PAT(5) },
    { "SYMPHONIC TRUMPET", {  96,   8,  22,  98, BL_MUTE_OPEN,     26,  42,  54 }, {  4, 84, 114, 34 }, 26, 1, FX(0, 12, 20, 52), PAT(4) },
    { "MUTED JAZZ",   {  88,  10,  28,  84, BL_MUTE_HARMON,   32,  34,  44 }, {  4, 80, 110, 32 }, 28, 1, FX(2, 10, 26, 48), PAT(4) },
    { "VELVET FLUGELHORN", {  78,  -8,  64,  62, BL_MUTE_CUP,      24,  18,  52 }, { 10, 86, 114, 42 }, 20, 1, FX(0, 16, 24, 54), PAT(4) },
    { "TROMBONE",     {  92,  -4,  42,  92, BL_MUTE_OPEN,     26,  42,  58 }, {  8, 86, 116, 38 }, 24, 0, FX(0, 14, 20, 54), PAT(6) },
    { "SYMPHONIC TUBA",    {  88, -22, 118,  42, BL_MUTE_BUCKET,   16,  14,  52 }, { 18, 90, 118, 48 }, 16, 1, FX(2,  8, 10, 38), PAT(8) },
    { "WAGNER TUBA",  {  86, -10,  78,  68, BL_MUTE_ALPHORN,  24,  28,  76 }, { 14, 88, 118, 52 }, 22, 0, FX(0, 18, 22, 66), PAT(5) },
    { "SERPENT BASS", {  80, -18, 102,  38, BL_MUTE_DIDG,     38,  34,  44 }, { 12, 86, 114, 40 }, 24, 1, FX(2, 12, 14, 44), PAT(8) },

    { "DUNGCHEN",     {  98, -22, 118,  58, BL_MUTE_ALPHORN,  46,  44,  88 }, { 24, 94, 120, 68 }, 18, 1, FX(4, 16, 32, 78), PAT(5) },
    { "SWISS ALPHORN", {  86,  -8,  76,  72, BL_MUTE_ALPHORN,  26,  24,  92 }, { 18, 92, 118, 64 }, 20, 0, FX(0, 18, 40, 82), PAT(5) },
    { "JEWISH SHOFAR", { 104,  14,  52, 104, BL_MUTE_OPEN,     54,  74,  76 }, {  6, 82, 112, 48 }, 28, 1, FX(4, 10, 34, 72), PAT(4) },
    { "DIDGERIDOO",   {  96, -24, 120,  78, BL_MUTE_DIDG,     68,  38,  52 }, { 12, 90, 120, 44 }, 26, 1, FX(2, 14, 22, 52), PAT(8) },
    { "CELTIC CARNYX", { 102,   6,  68,  92, BL_MUTE_OPEN,     48,  68,  78 }, { 10, 86, 116, 52 }, 28, 1, FX(6, 12, 28, 66), PAT(4) },
    { "BALKAN ZURLA", { 104,  18,  18, 112, BL_MUTE_STRAIGHT, 42,  76,  48 }, {  2, 80, 114, 30 }, 30, 1, FX(4, 10, 24, 48), PAT(13) },
    { "CONCH PUTUTO", {  90,  -4,  92,  76, BL_MUTE_ALPHORN,  58,  36,  84 }, { 16, 88, 116, 58 }, 22, 0, FX(0, 14, 36, 76), PAT(5) },
    { "STADIUM VUVUZELA", { 108,  12,  34, 108, BL_MUTE_STRAIGHT, 64,  88,  64 }, {  2, 82, 118, 32 }, 28, 0, FX(6, 22, 24, 58), PAT(4) },

    { "BRASS SECTION",   {  90,  -2,  56,  84, BL_MUTE_OPEN,     26,  34,  96 }, { 12, 90, 118, 48 }, 24, 0, FX(0, 34, 26, 72), PAT(6) },
    { "SYNTH BRASS",  {  94,   4,  38,  92, BL_MUTE_OPEN,     18,  48,  88 }, { 10, 88, 116, 46 }, 28, 0, FX(2, 38, 28, 64), PAT(6) },
    { "LIP SUB BASS", {  96, -32, 126,  32, BL_MUTE_BUCKET,   10,  18,  18 }, {  2, 80, 110, 28 }, 18, 1, FX(6,  6,  0, 18), PAT(2) },
    { "SCREAM LEAD",  { 112,  24,  14, 118, BL_MUTE_OPEN,     36,  96,  62 }, {  2, 82, 114, 34 }, 32, 1, FX(6, 18, 28, 56), PAT(4) },
    { "SUBHARMONIC HORN", { 100, -14,  84,  74, BL_MUTE_DIDG,     38,  62,  64 }, { 10, 86, 116, 44 }, 26, 0, FX(4, 16, 22, 54), PAT(6) },
    { "DARK CINEMA BRASS", {  96, -16,  96,  58, BL_MUTE_BUCKET,   30,  46, 104 }, { 22, 94, 120, 62 }, 24, 0, FX(4, 28, 34, 84), PAT(5) },
    { "PLUNGER WAH",  {  92,   4,  36,  88, BL_MUTE_PLUNGER,  32,  42,  46 }, {  6, 82, 112, 34 }, 34, 1, FX(2, 14, 22, 46), PAT(1) },
    { "BUCKET MUTE VELVET", {  80, -10,  70,  56, BL_MUTE_BUCKET,   22,  20,  54 }, { 12, 88, 116, 44 }, 18, 0, FX(0, 18, 22, 56), PAT(5) },
    { "STRAIGHT MUTE", {  94,  12,  20, 102, BL_MUTE_STRAIGHT, 28,  48,  48 }, {  4, 82, 112, 32 }, 26, 1, FX(0, 12, 20, 48), PAT(4) },
    { "OPHICLEIDE",   {  88, -14,  68,  78, BL_MUTE_CUP,      30,  46,  48 }, {  8, 84, 114, 38 }, 28, 1, FX(2, 10, 14, 42), PAT(8) },

    /* PRE-COLUMBIAN ANDEAN ARCHAEOACOUSTIC (26..30) */
    { "CHAVIN PUTUTU CONCH", {  96, -14, 104,  68, BL_MUTE_ALPHORN,  66,  48, 112 }, { 18, 92, 118, 66 }, 22, 1, FX(2, 16, 38, 86), PAT(5) },
    { "MOCHE CLAY TRUMPET",  {  92,   6,  48,  82, BL_MUTE_CUP,      44,  52,  54 }, {  6, 84, 114, 38 }, 24, 1, FX(2, 10, 22, 48), PAT(4) },
    { "TIWANAKU BONE HORN",  { 100,  16,  26, 106, BL_MUTE_STRAIGHT, 50,  78,  68 }, {  4, 82, 112, 42 }, 28, 1, FX(4, 12, 28, 60), PAT(4) },
    { "PARACAS SHELL CALL",  {  84,  -2,  80,  92, BL_MUTE_OPEN,     62,  32,  98 }, { 14, 90, 118, 60 }, 20, 0, FX(0, 24, 36, 78), PAT(5) },
    { "INCA QQUEPA CONCH",   { 106,  -8,  86,  94, BL_MUTE_DIDG,     54,  68,  88 }, {  6, 86, 116, 48 }, 26, 1, FX(4, 14, 30, 70), PAT(4) },

    /* LIVING TRADITIONAL ANDEAN (31..33) */
    { "WAQRAPUKU SPIRAL",    {  98,  10,  62,  88, BL_MUTE_HARMON,   48,  64,  94 }, {  8, 86, 116, 52 }, 26, 1, FX(2, 18, 34, 74), PAT(4) },
    { "ERKE GIANT HORN",     { 104, -26, 116,  52, BL_MUTE_BUCKET,   56,  44, 100 }, { 20, 92, 120, 64 }, 18, 1, FX(4, 14, 32, 76), PAT(8) },
    { "CLARIN CAJAMARCA",    { 108,  20,  16, 114, BL_MUTE_OPEN,     40,  84,  96 }, {  4, 84, 116, 46 }, 30, 1, FX(2, 16, 38, 76), PAT(4) },
    /* v5.34 City Pop Brass (+1 -> 35) */
    { "CITY POP HORN STAB",  { 112,   0,  30,  96, BL_MUTE_OPEN,     26,  76,  64 }, {  0, 48,  62, 18 }, 38, 0, FX(2, 22, 14, 34), PAT(6) }
};

static const char *const BRASS_LIP_CAT[] = {
    "BRASS", "BRASS", "BRASS", "BRASS", "BRASS", "BASS",  "BRASS", "BASS",
    "WIND",  "WIND",  "WIND",  "BASS",  "WIND",  "LEAD",  "WIND",  "BRASS",
    "PAD",   "PAD",   "BASS",  "LEAD",  "BRASS", "PAD",   "LEAD",  "BRASS",
    "BRASS", "BASS",
    "WIND",  "BRASS", "LEAD",  "PAD",   "BRASS",
    "BRASS", "BASS",  "LEAD", "BRASS"
};
_Static_assert(NELEM(BRASS_LIP_CAT) == NELEM(BRASS_LIP_PRESETS), "BRASS_LIP_CAT matches presets");

static const engine_t ENG_BRASS_LIP = {
    .name       = "BRASS-LIP",
    .page_title = { "LIP REED", "BORE/HALL" },
    .edit = {
        { "PRESSURE", F_PCT,    0, 127,           84, 0,         0 },
        { "LIP TENS", F_BIPCT,-64,  63,            0, 0,         0 },
        { "BORE SHP", F_PCT,    0, 127,           42, 0,         0 },
        { "BELL FLR", F_CUTOFF, 0, 127,           76, 0,         0 },
        { "MUTE",     F_ENUM,   0, BL_MUTE_N - 1,  0, N_BL_MUTE, 0 },
        { "BREATH",   F_PCT,    0, 127,           24, 0,         0 },
        { "OVERBLOW", F_PCT,    0, 127,           28, 0,         0 },
        { "HALL W",   F_PCT,    0, 127,           48, 0,         0 },
    },
    .presets  = BRASS_LIP_PRESETS,
    .npresets = NELEM(BRASS_LIP_PRESETS),
    .knob     = { P_E0, P_E3, P_E4, P_E6 },
    .poly     = BL_POLY,
    .mem      = (uint16_t)sizeof(brass_lip_part_t),
    .keep     = 0u,
    .note_on  = brass_lip_note_on,
    .render   = brass_lip_render,
};

#endif /* UNLEASHED_ENG_BRASS_LIP_C */
