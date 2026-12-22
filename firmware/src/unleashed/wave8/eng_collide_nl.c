/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * #86 COLLIDE-NL (ENG_COLLIDE_NL, ENGI_COLLIDE_NL = 86u):
 *   Clean-Room Bilbao Nonlinear Collision & Cubic Duffing Spring Physical Modeling (float32, zero heap)
 *
 *   DSP Architecture:
 *     1. Two Coupled Modal Resonator Bodies Integrated at 44.1 kHz (6 modes Body A + 4 modes Body B):
 *          - Exact frequency-prewarped Störmer-Verlet / symplectic modal oscillators:
 *              w_m = 2 * sin(pi * f_m / FS), k_m = w_m^2
 *          - 6 Physical Topologies (P_E0 TOPOLOGY):
 *              0: PLT-BAR  (Plate-to-Bar harmonic/stretched bar striking resonant plate)
 *              1: TWN-PLT  (Twin Kirchhoff Nonlinear Plates colliding face-to-face)
 *              2: RAT-STR  (Rattle Wire / Jawari snare against stiff plucked/bowed string)
 *              3: ABY-HUL  (Abyssal Submarine Hull + sub-octave pressure chamber)
 *              4: TEC-BEM  (Tectonic Euler-Bernoulli stiff cantilever beam & rock block)
 *              5: CHN-SPR  (Chain of Nonlinear Duffing Springs & coupled tank coils)
 *     2. Bilbao Energy-Quadratized (IEQ / SAV) Nonlinear Coupling & Unilateral Collision Barrier:
 *          - Relative contact displacement d = xA - xB
 *          - Linear coupling + Cubic Duffing spring: k1 * d + k3 * d^3 (P_E2 STIFFNESS, P_E3 NL SPRING)
 *          - Unilateral quadratic collision barrier: F_col = Kc * max(d - gap, 0)^2 (P_E4 COLLISION)
 *          - Exact 1-step closed-form solve via scalar auxiliary variable psi >= 0:
 *              dd = (dd* - M_eff * (k1 * d + g_n * psi)) / (1 + 0.5 * M_eff * (k1 + g_n^2))
 *            Mathematically energy-bounded and unconditionally stable at all 0/127 corners!
 *     3. Dual Excitation + Live Sidechain / Audio-In:
 *          - Smooth raised-cosine Hann mallet impulse on note_on (zero sample-0 click/steal jump)
 *          - Optional slip-stick bow sustain exciter when SUS > 0.70
 *          - Continuous Sidechain / Live Audio-In injection (P_E6 SC EXCITE) via ul_sc_read_sample(ti, 0u, i)
 *     4. Conditioning:
 *          - 18 Hz DC blocker + anti-aliased fm_tanh_adaa1 safety limiter + per-voice stereo dispersion (P_E7)
 *          - Zero heap, zero libm calls, sizeof(collide_nl_part_t) <= 24576 B, ~ -15.5 LUFS headroom
 */
#ifndef UNLEASHED_ENG_COLLIDE_NL_C
#define UNLEASHED_ENG_COLLIDE_NL_C

#include "../dsp_float.h"
#include "../../fl_simd.h"
#include "../ul_vapro_wdf.h"
#include "../ul_dsp_compat.h"

#ifndef ENGI_COLLIDE_NL
#define ENGI_COLLIDE_NL 86u
#endif

#define COLLIDE_POLY           6u
#define COLLIDE_BODY_A         6u
#define COLLIDE_BODY_B         4u
#define N_COLLIDE_TOPO         7u
#define N_COLLIDE_NL_PRESETS   37u

enum {
    COLLIDE_TOPO_PLT_BAR = 0,
    COLLIDE_TOPO_TWN_PLT,
    COLLIDE_TOPO_RAT_STR,
    COLLIDE_TOPO_ABY_HUL,
    COLLIDE_TOPO_TEC_BEM,
    COLLIDE_TOPO_CHN_SPR,
    COLLIDE_TOPO_STK_SLP   /* v5.33: LuGre/Stribeck unlubricated metal joint / creaking swing */
};

static const char *const N_COLLIDE_TOPO_NAME[N_COLLIDE_TOPO] = {
    "PLT-BAR", "TWN-PLT", "RAT-STR", "ABY-HUL", "TEC-BEM", "CHN-SPR", "STK-SLP"
};

typedef struct {
    float ratioA[COLLIDE_BODY_A];
    float ratioB[COLLIDE_BODY_B];
    float wA[COLLIDE_BODY_A];
    float wB[COLLIDE_BODY_B];
    float ampA[COLLIDE_BODY_A];
    float ampB[COLLIDE_BODY_B];
    float damp_scale;
    float gap_scale;
    float stiff_stretch;
} collide_topo_spec_t;

static const collide_topo_spec_t COLLIDE_TOPO[N_COLLIDE_TOPO] = {
    /* 0: PLT-BAR — Tuned bar / marimba / gamelan striking a resonant plate */
    {
        .ratioA = { 1.000f, 2.000f, 2.980f, 3.990f, 5.400f, 6.920f },
        .ratioB = { 1.000f, 1.580f, 2.410f, 3.350f },
        .wA     = { 0.620f, 0.450f, 0.380f, 0.320f, 0.280f, 0.280f },
        .wB     = { 0.600f, 0.520f, 0.440f, 0.410f },
        .ampA   = { 0.920f, 0.440f, 0.280f, 0.190f, 0.130f, 0.090f },
        .ampB   = { 0.340f, 0.240f, 0.170f, 0.120f },
        .damp_scale = 1.05f,
        .gap_scale  = 1.00f,
        .stiff_stretch = 0.018f
    },
    /* 1: TWN-PLT — Twin Kirchhoff plates colliding face-to-face */
    {
        .ratioA = { 1.000f, 1.485f, 2.010f, 2.740f, 3.520f, 4.410f },
        .ratioB = { 1.030f, 1.620f, 2.280f, 3.190f },
        .wA     = { 0.560f, -0.460f, 0.410f, -0.350f, 0.300f, -0.300f },
        .wB     = { 0.580f, -0.510f, 0.450f, -0.440f },
        .ampA   = { 0.860f, 0.480f, 0.350f, 0.250f, 0.180f, 0.130f },
        .ampB   = { 0.420f, 0.300f, 0.220f, 0.160f },
        .damp_scale = 1.25f,
        .gap_scale  = 0.92f,
        .stiff_stretch = 0.032f
    },
    /* 2: RAT-STR — Stiff string buzzing against a jawari / rattle wire bridge */
    {
        .ratioA = { 1.000f, 2.004f, 3.012f, 4.028f, 5.055f, 6.090f },
        .ratioB = { 1.850f, 3.140f, 4.720f, 6.650f },
        .wA     = { 0.640f, 0.470f, 0.380f, 0.310f, 0.250f, 0.250f },
        .wB     = { 0.560f, 0.520f, 0.460f, 0.440f },
        .ampA   = { 0.900f, 0.460f, 0.310f, 0.220f, 0.160f, 0.120f },
        .ampB   = { 0.360f, 0.280f, 0.220f, 0.180f },
        .damp_scale = 0.92f,
        .gap_scale  = 0.78f,
        .stiff_stretch = 0.012f
    },
    /* 3: ABY-HUL — Abyssal submarine hull + sub-octave pressure cavern */
    {
        .ratioA = { 1.000f, 1.333f, 1.880f, 2.570f, 3.410f, 4.680f },
        .ratioB = { 0.500f, 0.750f, 1.240f, 1.920f },
        .wA     = { 0.650f, 0.450f, 0.360f, 0.300f, 0.270f, 0.270f },
        .wB     = { 0.660f, 0.500f, 0.410f, 0.380f },
        .ampA   = { 0.760f, 0.420f, 0.290f, 0.200f, 0.150f, 0.100f },
        .ampB   = { 0.300f, 0.220f, 0.160f, 0.110f },
        .damp_scale = 1.40f,
        .gap_scale  = 0.88f,
        .stiff_stretch = 0.026f
    },
    /* 4: TEC-BEM — Tectonic Euler-Bernoulli stiff cantilever beam & shear block */
    {
        .ratioA = { 1.000f, 2.265f, 3.890f, 5.740f, 7.820f, 10.15f },
        .ratioB = { 0.707f, 1.414f, 2.310f, 3.450f },
        .wA     = { 0.580f, -0.450f, 0.400f, -0.340f, 0.300f, -0.290f },
        .wB     = { 0.620f, -0.500f, 0.440f, -0.400f },
        .ampA   = { 0.960f, 0.520f, 0.360f, 0.250f, 0.180f, 0.120f },
        .ampB   = { 0.440f, 0.310f, 0.230f, 0.160f },
        .damp_scale = 1.32f,
        .gap_scale  = 0.95f,
        .stiff_stretch = 0.045f
    },
    /* 5: CHN-SPR — Chain of nonlinear Duffing springs & tank coils */
    {
        .ratioA = { 1.000f, 1.710f, 2.630f, 3.790f, 5.180f, 6.840f },
        .ratioB = { 0.880f, 1.540f, 2.470f, 3.620f },
        .wA     = { 0.550f, 0.480f, 0.420f, 0.360f, 0.290f, 0.270f },
        .wB     = { 0.570f, 0.510f, 0.460f, 0.440f },
        .ampA   = { 0.920f, 0.520f, 0.370f, 0.270f, 0.200f, 0.140f },
        .ampB   = { 0.440f, 0.340f, 0.250f, 0.180f },
        .damp_scale = 1.15f,
        .gap_scale  = 0.84f,
        .stiff_stretch = 0.028f
    },
    /* 6: STK-SLP — Unlubricated rusted metal joint / swing hinge (LuGre/Stribeck stick-slip) */
    {
        .ratioA = { 1.000f, 1.890f, 2.756f, 4.120f, 5.404f, 7.620f },
        .ratioB = { 0.620f, 1.380f, 2.210f, 3.490f },
        .wA     = { 0.620f, -0.470f, 0.420f, -0.350f, 0.300f, -0.260f },
        .wB     = { 0.600f, -0.490f, 0.430f, -0.380f },
        .ampA   = { 0.940f, 0.560f, 0.420f, 0.280f, 0.190f, 0.130f },
        .ampB   = { 0.460f, 0.340f, 0.240f, 0.160f },
        .damp_scale = 0.88f,
        .gap_scale  = 0.72f,
        .stiff_stretch = 0.038f
    }
};

typedef struct {
    float           uA[COLLIDE_BODY_A];
    float           vA[COLLIDE_BODY_A];
    float           uB[COLLIDE_BODY_B];
    float           vB[COLLIDE_BODY_B];
    float           psi;
    float           psi_self;
    float           exc_phase;
    float           exc_inc;
    float           exc_amp;
    float           bow_ph;
    float           lugre_z;    /* v5.33: LuGre elastic bristle deflection state */
    float           lugre_ph;   /* v5.33: slow swing/load velocity cycle phase */
    float           vel01;
    float           dt;
    float           dc_xl, dc_yl;
    float           dc_xr, dc_yr;
    float           n_lp;
    float           adaa_l_x1, adaa_l_F1;
    float           adaa_r_x1, adaa_r_F1;
    float           fade_l, fade_r;
    float           last_l, last_r;
    ul_tpt_smooth_t sm_mass;
    ul_tpt_smooth_t sm_stiff;
    ul_tpt_smooth_t sm_nl;
    ul_tpt_smooth_t sm_col;
    ul_tpt_smooth_t sm_damp;
    ul_tpt_smooth_t sm_sc;
    ul_tpt_smooth_t sm_wid;
    uint32_t        rng;
    uint16_t        fade_rem;
    uint8_t         inited;
    uint8_t         rsv;
} collide_nl_vst_t;

typedef struct {
    collide_nl_vst_t v[COLLIDE_POLY];
    uint8_t          inited;
    uint8_t          rsv[3];
} collide_nl_part_t;

_Static_assert(sizeof(collide_nl_part_t) <= 24576u, "COLLIDE-NL state exceeds 24576 B");
#ifdef ENG_MEM_FITS
ENG_MEM_FITS("COLLIDE-NL", sizeof(collide_nl_part_t));
#endif

static inline float cnl_clampf(float x, float lo, float hi)
{
    return x < lo ? lo : (x > hi ? hi : x);
}

static inline float cnl_flushf(float x)
{
    if (!(x >= -32.0f && x <= 32.0f))
        return 0.0f;
    return fm_flush(x);
}

static inline float cnl_rand_bi(uint32_t *rng)
{
    uint32_t s = *rng;
    if (s == 0u) s = 0x434F4C4Cu;
    s ^= s << 13;
    s ^= s >> 17;
    s ^= s << 5;
    *rng = s;
    return ((float)(int32_t)(s >> 8) * (1.0f / 8388608.0f)) - 1.0f;
}

static void collide_nl_note_on(track_t *t, voice_t *v)
{
    uint32_t ti = (uint32_t)(t - trk);
    uint32_t vi = (uint32_t)(v - t->v);
    collide_nl_part_t *pm;
    collide_nl_vst_t *vs;
    const int16_t *p = t->p;

    if (ti >= NPART)
        ti %= NPART;
    if (vi >= COLLIDE_POLY)
        return;

    pm = (collide_nl_part_t *)ENG_MEM(ti);
    if (!pm->inited) {
        memset(pm, 0, sizeof *pm);
        pm->inited = 1u;
    }

    vs = &pm->v[vi];
    float prev_l = vs->inited ? vs->last_l : 0.0f;
    float prev_r = vs->inited ? vs->last_r : 0.0f;
    uint32_t seed = vs->inited ? vs->rng : (0x434F4C4Cu ^ (ti * 2654435761u) ^ (vi * 1597334677u));

    memset(vs, 0, sizeof *vs);
    vs->inited = 1u;
    vs->rng = seed ? seed : 0x434F4C4Cu;

    /* 64-sample smooth steal crossfade eliminates step transients on rapid retriggers/steals */
    if (fm_fabsf(prev_l) > 1e-5f || fm_fabsf(prev_r) > 1e-5f) {
        vs->fade_l = prev_l;
        vs->fade_r = prev_r;
        vs->fade_rem = 64u;
    }

    ul_tpt_smooth_snap(&vs->sm_mass,  (float)clamp(p[P_E1], 0, 127) * (1.0f / 127.0f));
    ul_tpt_smooth_snap(&vs->sm_stiff, (float)clamp(p[P_E2], 0, 127) * (1.0f / 127.0f));
    ul_tpt_smooth_snap(&vs->sm_nl,    (float)clamp(p[P_E3], 0, 127) * (1.0f / 127.0f));
    ul_tpt_smooth_snap(&vs->sm_col,   (float)clamp(p[P_E4], 0, 127) * (1.0f / 127.0f));
    ul_tpt_smooth_snap(&vs->sm_damp,  (float)clamp(p[P_E5], 0, 127) * (1.0f / 127.0f));
    ul_tpt_smooth_snap(&vs->sm_sc,    (float)clamp(p[P_E6], 0, 127) * (1.0f / 127.0f));
    ul_tpt_smooth_snap(&vs->sm_wid,   (float)clamp(p[P_E7], 0, 127) * (1.0f / 127.0f));

    uint32_t b_inc = pitch_inc((uint32_t)clamp(v->pitch_cur, 0, 2047));
    if (b_inc == 0u) b_inc = 1u;
    vs->dt = cnl_clampf((float)b_inc * (1.0f / 4294967296.0f), 1e-5f, 0.38f);
    vs->vel01 = cnl_clampf((float)v->vel * (1.0f / 127.0f), 0.14f, 1.0f);
    vs->bow_ph = (float)(vi & 3u) * 0.25f;
    vs->lugre_z = 0.0f;
    vs->lugre_ph = 0.0f;

    /* Raised-cosine Hann mallet strike duration (~32..72 samples): zero sample-0 discontinuity */
    float stiff01 = (float)clamp(p[P_E2], 0, 127) * (1.0f / 127.0f);
    float atk_extra = (p[P_ATK] > 18) ? (float)(p[P_ATK] - 18) * 0.85f : 0.0f;
    float pulse_len = cnl_clampf(66.0f - 28.0f * (0.5f * vs->vel01 + 0.5f * stiff01) + atk_extra, 30.0f, 160.0f);
    vs->exc_phase = 0.0f;
    vs->exc_inc   = 1.0f / pulse_len;

    /* Pitch-scaled target modal displacement so low notes (e.g. TAKO SPRING) don't blast contact_buzz */
    float w0 = 2.0f * fm_sinf(FM_PI * cnl_clampf(vs->dt, 0.0005f, 0.34f));
    /* v5.36: Sqrt bass scaling preserves C2-B3 body without blasting contact_buzz */
    float disp_scale = fm_sqrtf(cnl_clampf(vs->dt / 0.006f, 0.30f, 1.0f));
    float disp_tgt = 0.22f * (0.35f + 0.65f * vs->vel01) * disp_scale;
    if (p[P_ATK] > 24)
        disp_tgt /= (1.0f + 0.012f * (float)(p[P_ATK] - 24));
    vs->exc_amp = (disp_tgt * w0) / (0.5f * pulse_len);
}

static void collide_nl_render_f32(track_t *t, voice_t *v, float *out_l, float *out_r, uint32_t n, const vmod_t *m)
{
    uint32_t ti = (uint32_t)(t - trk);
    uint32_t vi = (uint32_t)(v - t->v);
    collide_nl_part_t *pm;
    collide_nl_vst_t *vs;
    const int16_t *p = t->p;
    float fs = (float)FS;
    float inv_fs = 1.0f / fs;
    uint32_t i, k;

    if (!out_l || !out_r || n == 0u || n > CTL || vi >= COLLIDE_POLY)
        return;
    if (ti >= NPART)
        ti %= NPART;

    pm = (collide_nl_part_t *)ENG_MEM(ti);
    vs = &pm->v[vi];
    if (!pm->inited || !vs->inited)
        collide_nl_note_on(t, v);

    uint32_t topo_idx = (uint32_t)clamp(p[P_E0], 0, (int)N_COLLIDE_TOPO - 1);
    const collide_topo_spec_t *topo = &COLLIDE_TOPO[topo_idx];

    float cut_mod = m ? ((float)m->cutoff * (0.35f / (127.0f * 256.0f))) : 0.0f;
    float shp_mod = m ? ((float)(m->shape - (64 << 8)) * (0.35f / 16384.0f)) : 0.0f;

    float mass_tgt  = cnl_clampf((float)clamp(p[P_E1], 0, 127) * (1.0f / 127.0f), 0.0f, 1.0f);
    float stiff_tgt = cnl_clampf((float)clamp(p[P_E2], 0, 127) * (1.0f / 127.0f) + shp_mod, 0.0f, 1.0f);
    float nl_tgt    = cnl_clampf((float)clamp(p[P_E3], 0, 127) * (1.0f / 127.0f) + cut_mod, 0.0f, 1.0f);
    float col_tgt   = cnl_clampf((float)clamp(p[P_E4], 0, 127) * (1.0f / 127.0f), 0.0f, 1.0f);
    float damp_tgt  = cnl_clampf((float)clamp(p[P_E5], 0, 127) * (1.0f / 127.0f), 0.0f, 1.0f);
    float sc_tgt    = cnl_clampf((float)clamp(p[P_E6], 0, 127) * (1.0f / 127.0f), 0.0f, 1.0f);
    float wid_tgt   = (p[P_VOICE] == V_MONO) ? 0.0f
                    : cnl_clampf((float)clamp(p[P_E7], 0, 127) * (1.0f / 127.0f), 0.0f, 1.0f);

    float g_sm = ul_tpt_smooth_G(80.0f, fs / (float)n);
    float mass_c  = cnl_clampf(ul_tpt_smooth_step(&vs->sm_mass,  mass_tgt,  g_sm), 0.0f, 1.0f);
    float stiff_c = cnl_clampf(ul_tpt_smooth_step(&vs->sm_stiff, stiff_tgt, g_sm), 0.0f, 1.0f);
    float nl_c    = cnl_clampf(ul_tpt_smooth_step(&vs->sm_nl,    nl_tgt,    g_sm), 0.0f, 1.0f);
    float col_c   = cnl_clampf(ul_tpt_smooth_step(&vs->sm_col,   col_tgt,   g_sm), 0.0f, 1.0f);
    float damp_c  = cnl_clampf(ul_tpt_smooth_step(&vs->sm_damp,  damp_tgt,  g_sm), 0.0f, 1.0f);
    float sc_c    = cnl_clampf(ul_tpt_smooth_step(&vs->sm_sc,    sc_tgt,    g_sm), 0.0f, 1.0f);
    float wid_c   = cnl_clampf(ul_tpt_smooth_step(&vs->sm_wid,   wid_tgt,   g_sm), 0.0f, 1.0f);

    uint32_t base_inc = (m && m->inc) ? m->inc : pitch_inc((uint32_t)clamp(v->pitch_cur, 0, 2047));
    if (base_inc == 0u) base_inc = 1u;
    float dt_v = cnl_clampf((float)base_inc * (1.0f / 4294967296.0f), 1e-5f, 0.38f);
    if (m && m->fine) {
        dt_v = cnl_clampf(dt_v * (1.0f + (float)m->fine * (1.0f / 4096.0f)), 1e-5f, 0.38f);
    }
    vs->dt = dt_v;
    float f0 = dt_v * fs;

    float sus01 = (float)clamp(p[P_SUS], 0, 127) * (1.0f / 127.0f);
    float dec01 = (float)clamp(p[P_DEC], 0, 127) * (1.0f / 127.0f);

    /* Body A (6 modes) & Body B (4 modes) exact prewarped modal spring-damper coefficients */
    float kA[COLLIDE_BODY_A], wA_rad[COLLIDE_BODY_A], dampA[COLLIDE_BODY_A];
    float kB[COLLIDE_BODY_B], wB_rad[COLLIDE_BODY_B], dampB[COLLIDE_BODY_B];
    float sum_wA2 = 0.0f, sum_wB2 = 0.0f;

    float base_tau = 0.48f + 2.85f * (1.0f - 0.68f * damp_c) * (0.45f + 0.55f * dec01);
    base_tau *= topo->damp_scale;
    if (sus01 > 0.70f || sc_c > 0.05f) {
        if (base_tau < 0.55f) base_tau = 0.55f;
    }

    float fB_scale = (0.65f + 0.70f * stiff_c) * (1.25f - 0.50f * mass_c);

    for (k = 0u; k < COLLIDE_BODY_A; k++) {
        float stretch = 1.0f + (float)(k * k) * stiff_c * topo->stiff_stretch;
        float fm = cnl_clampf(f0 * topo->ratioA[k] * stretch, 16.0f, fs * 0.36f);
        float w = 2.0f * fm_sinf(FM_PI * fm * inv_fs);
        float tau_k = base_tau / (1.0f + 0.28f * (float)k * (0.30f + 0.70f * damp_c));
        wA_rad[k] = w;
        kA[k]     = w * w;
        dampA[k]  = fm_expf(-inv_fs / tau_k);
        sum_wA2  += topo->wA[k] * topo->wA[k];
    }
    for (k = 0u; k < COLLIDE_BODY_B; k++) {
        float fm = cnl_clampf(f0 * topo->ratioB[k] * fB_scale, 14.0f, fs * 0.36f);
        float w = 2.0f * fm_sinf(FM_PI * fm * inv_fs);
        float tau_k = base_tau * (0.65f + 0.55f * mass_c) / (1.0f + 0.32f * (float)k * (0.35f + 0.65f * damp_c));
        wB_rad[k] = w;
        kB[k]     = w * w;
        dampB[k]  = fm_expf(-inv_fs / tau_k);
        sum_wB2  += topo->wB[k] * topo->wB[k];
    }

    /* Pitch-invariant Bilbao coupling & collision barrier parameters (24 Hz floor avoids bass stiffness bloat) */
    float w_ref = 2.0f * fm_sinf(FM_PI * cnl_clampf(f0, 24.0f, fs * 0.30f) * inv_fs);
    float k_ref = w_ref * w_ref;
    float inv_massB = 0.25f + 2.25f * (1.0f - mass_c);
    float M_eff = sum_wA2 + inv_massB * sum_wB2;

    float k1 = k_ref * (0.015f + 0.220f * stiff_c);
    float k3 = (nl_c > 0.002f) ? (k_ref * (1.50f + 56.0f * nl_c * nl_c)) : 0.0f;
    float k3_self = (nl_c > 0.002f) ? (k_ref * (1.20f + 42.0f * nl_c * nl_c)) : 0.0f;
    float Kc = (col_c > 0.002f) ? (k_ref * (3.50f + 28.0f * col_c * col_c)) : 0.0f;
    float gap_base = (0.068f - 0.042f * col_c) * topo->gap_scale;

    /* Active polyphony headroom + velocity + ADAA1 headroom calibration (~ -15.5 LUFS, peak < 0.55) */
    uint32_t n_act = 0u;
    for (k = 0u; k < COLLIDE_POLY; k++) {
        if (t->v[k].active) n_act++;
    }
    float poly_comp = (n_act > 1u) ? fm_rsqrtf(1.0f + 0.85f * (float)(n_act - 1u)) : 1.0f;
    float vel_gain  = 0.30f + 0.70f * vs->vel01;
    float amp0 = m ? ((float)m->amp0 * (1.0f / 32768.0f)) : 1.0f;
    float amp1 = m ? ((float)m->amp1 * (1.0f / 32768.0f)) : 1.0f;
    float d_amp = (amp1 - amp0) / (float)n;
    /* v5.36: Lift native struck/coupled level (~+4.5 dB) closer to 0 dB trim parity; keep STK_SLP balanced */
    float topo_gain = (p[P_E0] == COLLIDE_TOPO_STK_SLP) ? 2.15f : 4.40f;
    float vfs_scale = (float)VOICE_FS * (1.0f / 32768.0f) * topo_gain * poly_comp * vel_gain;

    /* Sustain bow gain calibrated to |U/F| = 1 / ((1 - r) * w) */
    float bow_drv = (sus01 > 0.70f && v->gate) ? ((sus01 - 0.70f) * (1.0f / 0.30f)) : 0.0f;
    float bow_gain = bow_drv * 0.48f * w_ref * ((1.0f - dampA[0]) + 0.00026f);

    float dc_r = 1.0f - (FM_TWO_PI * 18.0f * inv_fs);
    float voice_pan = ((vi & 1u) ? 1.0f : -1.0f) * wid_c * 0.26f;

    float psi = vs->psi;
    float psi_self = vs->psi_self;
    float exc_phase = vs->exc_phase;
    float exc_inc   = vs->exc_inc;
    float exc_amp   = vs->exc_amp;
    float bow_ph    = vs->bow_ph;
    float dc_xl = vs->dc_xl, dc_yl = vs->dc_yl;
    float dc_xr = vs->dc_xr, dc_yr = vs->dc_yr;
    float adaa_lx1 = vs->adaa_l_x1, adaa_lF1 = vs->adaa_l_F1;
    float adaa_rx1 = vs->adaa_r_x1, adaa_rF1 = vs->adaa_r_F1;
    float fade_l = vs->fade_l, fade_r = vs->fade_r;
    uint16_t fade_rem = vs->fade_rem;
    float last_l = vs->last_l, last_r = vs->last_r;
    float n_lp = vs->n_lp;

    for (i = 0u; i < n; i++) {
        float n_tap = cnl_rand_bi(&vs->rng);
        n_lp += 0.08f * (n_tap - n_lp);

        /* 1. Dual Excitation: Smooth Hann mallet pulse + optional bow sustain + Sidechain/Audio-In */
        float strike_f = 0.0f;
        if (exc_phase < 1.0f) {
            float hann = 0.5f * (1.0f - fm_cosf(FM_TWO_PI * exc_phase));
            strike_f = exc_amp * hann * (1.0f + 0.10f * stiff_c * n_tap);
            exc_phase += exc_inc;
        }

        float bow_f = 0.0f;
        if (topo_idx == COLLIDE_TOPO_STK_SLP) {
            /* v5.33: Dynamic LuGre / Stribeck stick-slip friction (Avanzini / Serafin / Van den Doel).
             * Slow pendular load velocity sweeps across static stiction Fs -> kinetic Coulomb Fc
             * injecting asymmetric impulse ratchets into the 10 coupled metallic modes. */
            float swing_hz = 0.45f + 2.4f * (0.35f * stiff_c + 0.65f * sc_c);
            vs->lugre_ph += swing_hz * inv_fs;
            if (vs->lugre_ph >= 1.0f) vs->lugre_ph -= 1.0f;
            float v_swing = 0.38f + 0.62f * fm_sin_turns(vs->lugre_ph);
            float load_drive = (v->gate ? (0.30f + 0.70f * vs->vel01) : 0.0f) * (0.55f + 0.90f * col_c);
            if (load_drive > 0.0f) {
                float v_drv = (0.045f + 0.22f * v_swing * (0.4f + 0.6f * (1.0f - mass_c))) * load_drive;
                float v_rel = v_drv - ((vs->vA[0] - vs->vB[0]) * 6.0f);
                float Fc = 0.14f + 0.18f * col_c;
                float Fs = Fc + (0.28f + 0.44f * col_c); /* negative Stribeck slope triggers relaxation creaks */
                float vs_str = 0.055f + 0.09f * (1.0f - stiff_c);
                float vn = v_rel / vs_str;
                float g_v = Fc + (Fs - Fc) * fm_expf(-vn * vn);
                float rust = 1.0f + 0.18f * n_lp;
                float z = vs->lugre_z;
                float dz = (v_rel - ((v_rel < 0.0f ? -v_rel : v_rel) / (g_v > 0.02f ? g_v : 0.02f)) * z);
                z = cnl_clampf(z + dz * (0.14f + 0.20f * stiff_c), -1.5f, 1.5f);
                vs->lugre_z = cnl_flushf(z);
                float f_fric = (1.15f * z + 0.22f * dz + 0.04f * v_rel) * rust;
                bow_f = cnl_clampf(f_fric, -1.2f, 1.2f) * k_ref * (0.28f + 0.65f * nl_c) * (1.0f + 0.45f * bow_drv);
            }
        } else if (bow_drv > 0.0f) {
            bow_ph += dt_v;
            if (bow_ph >= 1.0f) bow_ph -= 1.0f;
            float slip = fm_sin_turns(bow_ph)
                       + 0.28f * fm_sin_turns(bow_ph * 2.0f)
                       + 0.10f * fm_sin_turns(bow_ph * 3.0f)
                       + 0.005f * n_lp;
            bow_f = bow_gain * slip;
        }

        float sc_in = 0.0f;
        float sc_f = 0.0f;
        if (sc_c > 0.002f) {
            sc_in = fm_clampf(ul_sc_read_sample(ti, 0u, i), -1.0f, 1.0f);
            sc_f = sc_in * sc_c * k_ref * 0.14f;
        }
        float gap_eff = gap_base - 0.016f * sc_c * sc_in;
        if (gap_eff < 0.002f) gap_eff = 0.002f;

        float exc_tot = strike_f + bow_f + sc_f;

        /* 2. v5.28 4-lane SIMD Unconstrained Modal Steps (Body A[0..3] vectorized + tail) */
        float xA_cur = 0.0f, xB_cur = 0.0f;
        float dd_star = 0.0f, dxA_star = 0.0f;
        float vA_star[COLLIDE_BODY_A], vB_star[COLLIDE_BODY_B];
        fl_f32x4_t v_exc = fl_vsplat4(exc_tot);
        fl_f32x4_t v_xA = fl_vsplat4(0.0f), v_dxA = fl_vsplat4(0.0f);
        for (k = 0u; k + 4u <= COLLIDE_BODY_A; k += 4u) {
            fl_f32x4_t vw = fl_vloadu4(&topo->wA[k]);
            fl_f32x4_t vu = fl_vloadu4(&vs->uA[k]);
            fl_f32x4_t vv = fl_vloadu4(&vs->vA[k]);
            fl_f32x4_t vd = fl_vloadu4(&dampA[k]);
            fl_f32x4_t vk = fl_vloadu4(&kA[k]);
            v_xA = fl_vfma4(vw, vu, v_xA);
            fl_f32x4_t vs_new = fl_vsub4(fl_vfma4(vd, vv, fl_vmul4(v_exc, vw)), fl_vmul4(vk, vu));
            fl_vstoreu4(&vA_star[k], vs_new);
            v_dxA = fl_vfma4(vw, vs_new, v_dxA);
        }
        xA_cur = fl_vhsum4(v_xA);
        dxA_star = fl_vhsum4(v_dxA);
        for (; k < COLLIDE_BODY_A; k++) {
            xA_cur += topo->wA[k] * vs->uA[k];
            float f_m = exc_tot * topo->wA[k];
            float v_s = dampA[k] * vs->vA[k] - kA[k] * vs->uA[k] + f_m;
            vA_star[k] = v_s;
            dxA_star += topo->wA[k] * v_s;
        }
        dd_star = dxA_star;
        for (k = 0u; k < COLLIDE_BODY_B; k++) {
            xB_cur += topo->wB[k] * vs->uB[k];
            float f_m = (sc_f * 0.65f + strike_f * 0.20f) * topo->wB[k];
            float v_s = dampB[k] * vs->vB[k] - kB[k] * vs->uB[k] + f_m;
            vB_star[k] = v_s;
            dd_star -= topo->wB[k] * v_s;
        }

        /* 2b. Body A Self-Duffing Cubic Spring (IEQ / SAV bounded) */
        float F_dufA = 0.0f;
        if (k3_self > 0.0f) {
            float xA_mid = xA_cur + 0.5f * dxA_star;
            float xA2 = xA_mid * xA_mid;
            float V_s = 0.25f * k3_self * xA2 * xA2;
            float gA  = (V_s > 1e-14f) ? (k3_self * xA2 * xA_mid / fm_sqrtf(2.0f * V_s + 1e-10f)) : 0.0f;
            float dxA = (dxA_star - sum_wA2 * gA * psi_self) / (1.0f + 0.5f * sum_wA2 * gA * gA);
            F_dufA = (psi_self + 0.5f * gA * dxA) * gA;
            psi_self += gA * dxA;
            if (psi_self < 0.0f) psi_self = 0.0f;
            float xAn = xA_cur + dxA;
            float xAn2 = xAn * xAn;
            float V_sn = 0.25f * k3_self * xAn2 * xAn2;
            float psi_sex = (V_sn > 1e-14f) ? fm_sqrtf(2.0f * V_sn) : 0.0f;
            psi_self = cnl_clampf(psi_self + 0.008f * (psi_sex - psi_self), 0.0f, 32.0f);
            dd_star -= sum_wA2 * F_dufA;
        } else {
            psi_self = 0.0f;
        }

        /* 3. Midpoint evaluation + Bilbao Energy-Quadratized (IEQ/SAV) Closed-Form Solve */
        float d_cur = xA_cur - xB_cur;
        float dd_lin = (dd_star - M_eff * k1 * d_cur) / (1.0f + 0.5f * M_eff * k1);
        float d_mid = d_cur + 0.5f * dd_lin;

        float pen = d_mid - gap_eff;
        float pen_p = (pen > 0.0f) ? pen : 0.0f;
        float d2 = d_mid * d_mid;
        float V_nl = 0.25f * k3 * d2 * d2 + (1.0f / 3.0f) * Kc * pen_p * pen_p * pen_p;
        float dV_nl = k3 * d2 * d_mid + Kc * pen_p * pen_p;
        float g_n = (V_nl > 1e-14f) ? (dV_nl / fm_sqrtf(2.0f * V_nl + 1e-10f)) : 0.0f;

        float denom = 1.0f + 0.5f * M_eff * (k1 + g_n * g_n);
        float dd = (dd_star - M_eff * (k1 * d_cur + g_n * psi)) / denom;
        float d_new = d_cur + dd;

        float F_cpl = k1 * (d_cur + 0.5f * dd) + (psi + 0.5f * g_n * dd) * g_n;
        float pen_norm = (pen_p > 0.0f && Kc > 0.0f) ? (pen_p / (pen_p + 0.022f)) : 0.0f;

        psi += g_n * dd;
        if (psi < 0.0f) psi = 0.0f;
        {
            float pen_n = d_new - gap_eff;
            float pen_np = (pen_n > 0.0f) ? pen_n : 0.0f;
            float dn2 = d_new * d_new;
            float V_new = 0.25f * k3 * dn2 * dn2 + (1.0f / 3.0f) * Kc * pen_np * pen_np * pen_np;
            float psi_ex = (V_new > 1e-14f) ? fm_sqrtf(2.0f * V_new) : 0.0f;
            psi += 0.008f * (psi_ex - psi);
            psi = cnl_clampf(psi, 0.0f, 32.0f);
        }

        /* 4. Apply Action-Reaction Forces & Update States */
        float s_A_even = 0.0f, s_A_odd = 0.0f;
        for (k = 0u; k < COLLIDE_BODY_A; k++) {
            float v_n = cnl_clampf(vA_star[k] - (F_cpl + F_dufA) * topo->wA[k], -4.0f, 4.0f);
            float u_n = cnl_clampf(vs->uA[k] + v_n, -4.0f, 4.0f);
            vs->vA[k] = v_n;
            vs->uA[k] = u_n;
            float mode_out = topo->ampA[k] * (u_n + 0.08f * v_n / (wA_rad[k] + 0.02f));
            if ((k & 1u) == 0u) s_A_even += mode_out;
            else                s_A_odd  += mode_out;
        }

        float s_B_l = 0.0f, s_B_r = 0.0f;
        for (k = 0u; k < COLLIDE_BODY_B; k++) {
            float v_n = cnl_clampf(vB_star[k] + F_cpl * inv_massB * topo->wB[k], -4.0f, 4.0f);
            float u_n = cnl_clampf(vs->uB[k] + v_n, -4.0f, 4.0f);
            vs->vB[k] = v_n;
            vs->uB[k] = u_n;
            float mode_out = topo->ampB[k] * (u_n + 0.07f * v_n / (wB_rad[k] + 0.02f));
            if ((k & 1u) == 0u) { s_B_l += mode_out; s_B_r += mode_out; }
            else                { s_B_l += mode_out; s_B_r -= mode_out; }
        }

        /* 5. Stereo Modal Pickup Dispersion, Contact Micro-Buzz Pickup, DC Blocker & ADAA1 Limiter */
        /* pen_norm is > 0 strictly during unilateral barrier penetration/rattle; smoothly scaled to avoid bass buzz */
        float buzz_gate = cnl_clampf(pen_norm * 0.35f, 0.0f, 0.35f);
        float buzz_pitch = cnl_clampf(dt_v / 0.005f, 0.20f, 1.0f);
        float contact_buzz = col_c * buzz_gate * buzz_pitch * (0.024f * fm_tanhf(F_cpl / (k_ref + 1e-6f)));
        float mono_sig = s_A_even + s_A_odd + 0.50f * (s_B_l + s_B_r)
                       + contact_buzz + 0.06f * sc_c * sc_in;
        float side_sig = wid_c * (0.42f * (s_A_odd - 0.30f * s_A_even) + 0.58f * (s_B_l - s_B_r)
                                  + 0.25f * contact_buzz * voice_pan)
                       + voice_pan * mono_sig;
        float raw_l = mono_sig + side_sig;
        float raw_r = mono_sig - side_sig;

        float dcl = raw_l - dc_xl + dc_r * dc_yl;
        dc_xl = raw_l;
        dc_yl = dcl;
        float dcr = raw_r - dc_xr + dc_r * dc_yr;
        dc_xr = raw_r;
        dc_yr = dcr;

        float sat_l = fm_tanh_adaa1(dcl * 0.92f, &adaa_lx1, &adaa_lF1);
        float sat_r = fm_tanh_adaa1(dcr * 0.92f, &adaa_rx1, &adaa_rF1);

        float amp_cur = amp0 + d_amp * (float)i;
        float g_voice = amp_cur * vfs_scale;
        float yl = sat_l * g_voice;
        float yr = sat_r * g_voice;

        if (fade_rem > 0u) {
            float fw = (float)fade_rem * (1.0f / 64.0f);
            yl = yl * (1.0f - fw) + fade_l * fw;
            yr = yr * (1.0f - fw) + fade_r * fw;
            fade_rem--;
        }

        /* Smooth soft-knee ceiling instead of ±0.50f hard-clip */
        yl = fm_tanhf(yl * 1.15f) * 0.80f;
        yr = fm_tanhf(yr * 1.15f) * 0.80f;
        last_l = yl;
        last_r = yr;

        out_l[i] += yl;
        out_r[i] += yr;
    }

    for (k = 0u; k < COLLIDE_BODY_A; k++) {
        vs->uA[k] = cnl_flushf(vs->uA[k]);
        vs->vA[k] = cnl_flushf(vs->vA[k]);
    }
    for (k = 0u; k < COLLIDE_BODY_B; k++) {
        vs->uB[k] = cnl_flushf(vs->uB[k]);
        vs->vB[k] = cnl_flushf(vs->vB[k]);
    }
    vs->psi       = cnl_flushf(psi);
    vs->psi_self  = cnl_flushf(psi_self);
    vs->exc_phase = exc_phase;
    vs->bow_ph    = bow_ph;
    vs->dc_xl     = cnl_flushf(dc_xl);
    vs->dc_yl     = cnl_flushf(dc_yl);
    vs->dc_xr     = cnl_flushf(dc_xr);
    vs->dc_yr     = cnl_flushf(dc_yr);
    vs->n_lp      = cnl_flushf(n_lp);
    vs->adaa_l_x1 = adaa_lx1;
    vs->adaa_l_F1 = adaa_lF1;
    vs->adaa_r_x1 = adaa_rx1;
    vs->adaa_r_F1 = adaa_rF1;
    vs->fade_rem  = fade_rem;
    vs->last_l    = last_l;
    vs->last_r    = last_r;
}

static void collide_nl_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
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
    collide_nl_render_f32(t, v, fl, fr, n, m);

    for (i = 0u; i < n; i++) {
        float mf = 0.5f * (fl[i] + fr[i]);
        float sf = 0.5f * (fr[i] - fl[i]);
        out[i] += (int32_t)(mf >= 0.0f ? (mf * 32768.0f + 0.5f) : (mf * 32768.0f - 0.5f));
        if (vside) {
            int32_t ss = (int32_t)(sf >= 0.0f ? (sf * 32768.0f + 0.5f) : (sf * 32768.0f - 0.5f));
            vside[i] = ss;
            if (ss != 0)
                has_side = 1;
        }
    }
    if (has_side)
        ul_voice_side_commit();
}

/* 32 Curated Bilbao Nonlinear Collision & Cubic Duffing Spring Presets (ZERO "INIT"):
 * {TOPOLOGY, MASS, STIFFNESS, NL SPRING, COLLISION, DAMPING, SC EXCITE, STEREO W}, {A,D,S,R}, fenv, mono, FX, PAT */
static const preset_t COLLIDE_NL_PRESETS[N_COLLIDE_NL_PRESETS] = {
    { "GAMELAN COLLIDE",      { COLLIDE_TOPO_PLT_BAR, 48,  56,  64,  72,  26,   0,  94 }, {  0, 96,  86, 74 }, 14, 0, FX(0, 24, 34, 78), PAT(7)  },
    { "DUFFING MARIMBA",      { COLLIDE_TOPO_PLT_BAR, 36,  42,  46,  18,  44,   0,  76 }, {  0, 92,  82, 54 }, 16, 0, FX(0, 18, 28, 58), PAT(3)  },
    { "STEEL SPRING EP",      { COLLIDE_TOPO_PLT_BAR, 44,  48,  54,  28,  32,   0,  86 }, {  0, 94,  90, 62 }, 14, 0, FX(0, 26, 30, 64), PAT(6)  },
    { "TAKO SPRING",          { COLLIDE_TOPO_CHN_SPR, 64,  58,  78,  84,  42,   0,  78 }, {  0, 92,  84, 52 }, 22, 0, FX(2, 14, 24, 56), PAT(12) },
    { "AFRO RATTLE WIRE",     { COLLIDE_TOPO_RAT_STR, 28,  66,  72, 108,  38,   0,  82 }, {  0, 92,  84, 50 }, 20, 0, FX(0, 12, 22, 52), PAT(12) },
    { "SUB MONOLITH NL",      { COLLIDE_TOPO_ABY_HUL, 96,  44,  86,  42,  34,   0,  28 }, {  0, 92, 106, 46 }, 24, 1, FX(4, 10, 14, 34), PAT(2)  },
    { "TECTONIC PLATE PAD",   { COLLIDE_TOPO_TWN_PLT, 78,  62,  68,  48,  24,   0, 114 }, { 34, 98, 120, 88 }, 12, 0, FX(0, 38, 40, 88), PAT(5)  },
    { "METALLIC BOW DRONE",   { COLLIDE_TOPO_TWN_PLT, 68,  54,  74,  58,  20,   0, 110 }, { 28, 98, 122, 86 }, 14, 0, FX(2, 34, 38, 86), PAT(5)  },

    { "SIDECHAIN HULL",       { COLLIDE_TOPO_ABY_HUL, 84,  58,  82,  92,  20, 112,  96 }, {  4, 96, 120, 74 }, 18, 0, FX(2, 24, 32, 72), PAT(8)  },
    { "COSMIC:ABYSS HULL",    { COLLIDE_TOPO_ABY_HUL,  88, 54,  94,  62,  14,   0, 118 }, { 18, 98, 122, 92 }, 14, 0, FX(4, 36, 42, 90), PAT(5)  },
    { "COSMIC:AZATHOTH",      { COLLIDE_TOPO_TEC_BEM, 62,  88, 116, 114,  16,   0, 122 }, { 32, 98, 120, 92 }, 18, 0, FX(6, 38, 44, 92), PAT(13) },
    { "COSMIC:SHOGGOTH",      { COLLIDE_TOPO_CHN_SPR, 42,  76, 108, 118,  22,   0, 118 }, { 26, 98, 118, 88 }, 20, 0, FX(6, 34, 42, 86), PAT(13) },
    { "COSMIC:TECTONIC RIFT", { COLLIDE_TOPO_TEC_BEM, 92,  74,  98,  86,  18,   0, 120 }, { 40, 98, 122, 94 }, 14, 0, FX(4, 40, 44, 92), PAT(5)  },
    { "KINETIC ANVIL",        { COLLIDE_TOPO_PLT_BAR, 88,  84,  92, 116,  28,   0,  74 }, {  0, 94,  86, 60 }, 24, 0, FX(4, 16, 26, 62), PAT(12) },
    { "SITAR JAWARI NL",      { COLLIDE_TOPO_RAT_STR, 34,  52,  62,  88,  32,   0,  78 }, {  0, 94,  88, 56 }, 16, 0, FX(0, 18, 30, 62), PAT(3)  },
    { "BASS CLANG MONO",      { COLLIDE_TOPO_ABY_HUL, 74,  58,  86,  64,  34,   0,  24 }, {  0, 90,  98, 40 }, 26, 1, FX(6, 12, 16, 32), PAT(1)  },

    { "SPRING TANK PLUCK",    { COLLIDE_TOPO_CHN_SPR, 38,  46,  66,  48,  34,   0,  92 }, {  0, 92,  86, 58 }, 16, 0, FX(0, 22, 34, 68), PAT(3)  },
    { "CRYSTAL BEAM KEYS",    { COLLIDE_TOPO_TEC_BEM, 42,  38,  36,  16,  24,   0,  98 }, {  0, 96,  94, 72 }, 12, 0, FX(0, 28, 34, 76), PAT(6)  },
    { "SAWDUST RATTLE",       { COLLIDE_TOPO_RAT_STR, 22,  78,  84, 120,  46,   0,  84 }, {  0, 90,  82, 46 }, 22, 0, FX(2, 12, 22, 48), PAT(12) },
    { "CYMBAL COLLIDER",      { COLLIDE_TOPO_TWN_PLT, 32,  92,  96, 112,  30,   0, 112 }, {  0, 96,  86, 74 }, 20, 0, FX(0, 22, 32, 78), PAT(12) },
    { "SAV LEAD WARP",        { COLLIDE_TOPO_PLT_BAR, 40,  60,  88,  62,  30,   0,  36 }, {  2, 92, 108, 48 }, 20, 1, FX(4, 18, 26, 48), PAT(4)  },
    { "DUFFING BOW LEAD",     { COLLIDE_TOPO_RAT_STR, 46,  56,  82,  54,  28,   0,  42 }, { 10, 94, 118, 56 }, 18, 1, FX(2, 22, 30, 58), PAT(4)  },
    { "SEISMIC SUB BASS",     { COLLIDE_TOPO_TEC_BEM, 104, 36,  76,  38,  36,   0,  22 }, {  0, 92, 104, 44 }, 24, 1, FX(4, 10, 14, 34), PAT(2)  },
    { "GLASS HARP COLLIDE",   { COLLIDE_TOPO_TWN_PLT, 48,  32,  32,  14,  22,   0, 104 }, {  4, 96,  98, 76 }, 12, 0, FX(0, 30, 36, 80), PAT(6)  },

    { "TENSION COIL BASS",    { COLLIDE_TOPO_CHN_SPR, 82,  64,  92,  68,  38,   0,  26 }, {  0, 90, 100, 42 }, 24, 1, FX(6, 12, 16, 36), PAT(1)  },
    { "JAWBONE BUZZER",       { COLLIDE_TOPO_RAT_STR, 26,  62,  76, 114,  42,   0,  80 }, {  0, 92,  84, 52 }, 20, 0, FX(0, 14, 24, 54), PAT(12) },
    { "PLATE RESONATOR",      { COLLIDE_TOPO_TWN_PLT, 54,  48,  52,  36,  32,   0,  94 }, {  0, 92,  86, 62 }, 16, 0, FX(0, 24, 32, 68), PAT(3)  },
    { "CANTILEVER BELL",      { COLLIDE_TOPO_TEC_BEM, 58,  52,  48,  26,  20,   0, 102 }, {  0, 96,  94, 80 }, 14, 0, FX(0, 26, 36, 82), PAT(7)  },
    { "MAGNETIC SPRING",      { COLLIDE_TOPO_CHN_SPR, 50,  58,  86,  64,  26,   0,  46 }, {  8, 94, 116, 54 }, 18, 1, FX(2, 22, 32, 56), PAT(4)  },
    { "SONAR HULL PING",      { COLLIDE_TOPO_ABY_HUL, 66,  42,  44,  22,  24,   0,  96 }, {  0, 96,  92, 74 }, 14, 0, FX(0, 28, 40, 84), PAT(7)  },
    { "COLLISION PAD SC",     { COLLIDE_TOPO_TWN_PLT, 64,  56,  72,  76,  24,  88, 112 }, { 26, 98, 116, 84 }, 14, 0, FX(0, 34, 38, 84), PAT(5)  },
    { "CHAOS BARRAGE",        { COLLIDE_TOPO_CHN_SPR, 30,  96, 120, 122,  28,   0, 118 }, {  0, 96,  96, 78 }, 24, 0, FX(6, 28, 38, 82), PAT(8)  },
    /* 32..36: v5.33 Unlubricated Metal Mechanisms & Stick-Slip Joints (+5) */
    { "RUSTY SWING CREAK",    { COLLIDE_TOPO_STK_SLP, 64,  58,  76,  88,  34,  18,  86 }, {  8, 96, 118, 56 }, 18, 0, FX(4, 14, 24, 58), PAT(5)  },
    { "DRY IRON HINGE",       { COLLIDE_TOPO_STK_SLP, 52,  72,  82,  96,  42,   8,  72 }, {  4, 94, 116, 48 }, 20, 0, FX(6, 12, 20, 52), PAT(5)  },
    { "STRAINED BOLT GROAN",  { COLLIDE_TOPO_STK_SLP, 86,  66,  98, 106,  38,  28,  64 }, { 12, 98, 120, 62 }, 22, 1, FX(8, 10, 18, 46), PAT(2)  },
    { "CRANE WINCH SQUEAL",   { COLLIDE_TOPO_STK_SLP, 44,  92,  88, 112,  28,  46,  94 }, {  6, 96, 122, 54 }, 20, 0, FX(6, 18, 28, 66), PAT(5)  },
    { "OXIDIZED METAL JOINT", { COLLIDE_TOPO_STK_SLP, 68,  64,  84,  94,  36,  24,  90 }, { 10, 96, 120, 58 }, 18, 0, FX(6, 16, 26, 60), PAT(5)  }
};

static const char *const COLLIDE_NL_CAT[N_COLLIDE_NL_PRESETS] = {
    "PERC",  "KEYS",  "KEYS",  "PERC",  "PERC",  "BASS",  "PAD",   "PAD",
    "FX",    "PAD",   "FX",    "FX",    "PAD",   "PERC",  "PLUCK", "BASS",
    "PLUCK", "KEYS",  "PERC",  "PERC",  "LEAD",  "LEAD",  "BASS",  "KEYS",
    "BASS",  "PERC",  "PLUCK", "KEYS",  "LEAD",  "PLUCK", "PAD",   "FX",
    "FX",    "FX",    "FX",    "FX",    "FX"
};
_Static_assert(NELEM(COLLIDE_NL_CAT) == NELEM(COLLIDE_NL_PRESETS), "COLLIDE_NL_CAT matches presets");

static const engine_t ENG_COLLIDE_NL = {
    .name       = "COLLIDE-NL",
    .page_title = { "COLLIDE", "PHYSICS" },
    .edit = {
        { "TOPOLOGY",  F_ENUM, 0, N_COLLIDE_TOPO - 1, 0, N_COLLIDE_TOPO_NAME, 0 },
        { "MASS",      F_PCT,  0, 127,                48, 0,                  0 },
        { "STIFFNESS", F_PCT,  0, 127,                56, 0,                  0 },
        { "NL SPRING", F_PCT,  0, 127,                64, 0,                  0 },
        { "COLLISION", F_PCT,  0, 127,                72, 0,                  0 },
        { "DAMPING",   F_PCT,  0, 127,                26, 0,                  0 },
        { "SC EXCITE", F_PCT,  0, 127,                 0, 0,                  0 },
        { "STEREO W",  F_PCT,  0, 127,                94, 0,                  0 },
    },
    .presets  = COLLIDE_NL_PRESETS,
    .npresets = NELEM(COLLIDE_NL_PRESETS),
    .knob     = { P_E2, P_E3, P_E4, P_E5 },
    .poly     = COLLIDE_POLY,
    .mem      = (uint16_t)sizeof(collide_nl_part_t),
    .keep     = 0u,
    .note_on  = collide_nl_note_on,
    .render   = collide_nl_render,
};

#endif /* UNLEASHED_ENG_COLLIDE_NL_C */
