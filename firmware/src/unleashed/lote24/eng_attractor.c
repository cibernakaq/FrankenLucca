/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * #69 ATTRACTOR (ENG_ATTRACTOR, ENGI_ATTRACTOR = 69u) — Audio-Rate Chaotic ODEs & Cellular Automata:
 *   - 6 Synthesis Systems (P_E0):
 *       0: LORENZ   — RK2 continuous chaotic butterfly, pitch-normalized step rate + soft tanh trap
 *       1: CHUA     — Chua double-scroll circuit with smooth C-inf diode nonlinearity
 *       2: ROSSLER  — Smooth spiral-fold chaos
 *       3: HALVOR   — Halvorsen cyclically symmetric 3-axis harmonic attractor
 *       4: CA-R110  — 1D Elementary Cellular Automata Rule 30/110 wavetable-step osc + cubic smoothing
 *       5: GRAY-RD  — 1D Gray-Scott reaction-diffusion standing wave field -> 16 complex-phasor harmonics
 *   - Stereo 3D-axis decorrelation via ul_voice_side_ptr() / ul_voice_side_commit()
 *   - Key-tracked ZDF SVF damping + 2x-oversampled HIIR / ADAA2 tanh drive stage
 *   - 24 curated factory presets spanning leads, basses, pads, chiptunes, and reaction bells
 *
 * Zero heap allocations, zero libm calls (uses dsp_float.h), NaN/denormal guarded,
 * ENG_MEM <= 34816 B.
 */
#ifndef UNLEASHED_ENG_ATTRACTOR_C
#define UNLEASHED_ENG_ATTRACTOR_C

#include "../dsp_float.h"
#include "../ul_vapro_wdf.h"
#include "../ul_dsp_compat.h"
#include "ul_attractor_vis.h"

#define ATTRACTOR_POLY 16u

typedef struct {
    float           x, y, z;        /* 3D chaotic ODE state */
    float           lx, ly, lz;     /* v5.25 Dedicated LF chaotic modulator (0.35..10 Hz, all 6 systems) */
    float           mod_x, mod_y, mod_z; /* Slow smoothed chaos modulators */
    float           ph;             /* Fundamental phase [0, 1) */
    float           ph_cr, ph_ci;   /* Unit-circle complex phasor for GRAY-RD */
    ul_tpt_smooth_t sm_chaos;
    ul_tpt_smooth_t sm_couple;
    ul_tpt_smooth_t sm_bifurc;
    ul_tpt_smooth_t sm_damp;
    float           svf_s1, svf_s2;
    float           svf_s1_s, svf_s2_s;
    float           dc_x, dc_y;
    float           dc_xs, dc_ys;
#if !defined(__PI32V2__)
    dsp_hiir_2x_t   hiir_l_up;
    dsp_hiir_2x_t   hiir_l_dn;
    dsp_hiir_2x_t   hiir_s_up;
    dsp_hiir_2x_t   hiir_s_dn;
    fm_adaa2_t      adaa_l;
    fm_adaa2_t      adaa_s;
#else
    float           adaa_l_x1, adaa_l_F1;
    float           adaa_s_x1, adaa_s_F1;
#endif
    float           rd_u[16];       /* Gray-Scott activator */
    float           rd_v[16];       /* Gray-Scott inhibitor */
    float           harm_cur[16];   /* Smoothed 16 harmonic weights */
    float           ca_cur[16];     /* Current CA 16-pt zero-DC wavetable */
    float           ca_prev[16];    /* Previous CA 16-pt zero-DC wavetable */
    float           ca_xfade;       /* Crossfade progress [0, 1] */
    uint32_t        rng;
    uint32_t        ca_gen;
    uint16_t        ca_state;
    uint8_t         sys;
    uint8_t         inited;
    float           sub_ph;
} attractor_vst_t;

typedef struct {
    attractor_vst_t v[ATTRACTOR_POLY];
} attractor_mem_t;

#ifdef ENG_MEM_FITS
ENG_MEM_FITS("ATTRACTOR", sizeof(attractor_mem_t));
#else
_Static_assert(sizeof(attractor_mem_t) <= 34816u, "ATTRACTOR state over ENG_MEM_PART");
#endif

/* v5.25 ATTRACTOR CHAOS MOD per-track configuration (6 sonic destinations + master depth/rate). */
typedef struct {
    uint8_t depth;  /* 0..127 master chaos modulation depth (default 84) */
    uint8_t rate;   /* 0..127 LF chaotic orbit speed (0.35..10 Hz, default 52) */
    uint8_t d_pit;  /* 0..127 pitch drift/vibrato depth (default 58) */
    uint8_t d_flt;  /* 0..127 ZDF SVF cutoff & res depth (default 96) */
    uint8_t d_fld;  /* 0..127 wavefold/PM symmetry depth (default 72) */
    uint8_t d_amp;  /* 0..127 amplitude breathing/tremolo depth (default 44) */
    uint8_t d_pan;  /* 0..127 3D orbital stereo pan depth (default 78) */
    uint8_t d_sub;  /* 0..127 chaotic sub-harmonic depth (default 38) */
} ul_attr_mod_cfg_t;

static ul_attr_mod_cfg_t ul_attr_mod_cfg[NTRK];
static uint8_t ul_attr_mod_inited;

static void ul_attr_mod_ensure_init(void)
{
    if (ul_attr_mod_inited) return;
    uint32_t k;
    for (k = 0u; k < NTRK; k++) {
        ul_attr_mod_cfg[k].depth = 84u;
        ul_attr_mod_cfg[k].rate  = 52u;
        ul_attr_mod_cfg[k].d_pit = 58u;
        ul_attr_mod_cfg[k].d_flt = 96u;
        ul_attr_mod_cfg[k].d_fld = 72u;
        ul_attr_mod_cfg[k].d_amp = 44u;
        ul_attr_mod_cfg[k].d_pan = 78u;
        ul_attr_mod_cfg[k].d_sub = 38u;
    }
    ul_attr_mod_inited = 1u;
}

static inline float att_clampf(float x, float lo, float hi)
{
    return x < lo ? lo : (x > hi ? hi : x);
}

static inline float att_flushf(float x)
{
    if (!(x >= -64.0f && x <= 64.0f))
        return 0.0f;
    return fm_flush(x);
}

static inline float att_wrap01(float x)
{
    x -= fm_floorf(x);
    if (x < 0.0f) x += 1.0f;
    if (x >= 1.0f) x -= 1.0f;
    return x;
}

static inline uint32_t att_rng(uint32_t *s)
{
    uint32_t x = *s ? *s : 0x41545452u;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *s = x;
    return x;
}

static inline float att_rand01(uint32_t *s)
{
    return (float)(att_rng(s) >> 8) * (1.0f / 16777216.0f);
}

static void att_build_ca_table(uint16_t state, float sync01, float bifurc01, float *out_tbl)
{
    float sum = 0.0f;
    uint32_t k;
    for (k = 0u; k < 16u; k++) {
        float bit = ((state >> k) & 1u) ? 0.78f : -0.78f;
        float fund = (0.35f + 0.55f * sync01) * fm_sin_turns((float)k * (1.0f / 16.0f));
        float fold = (bifurc01 > 0.05f) ? (0.28f * bifurc01 * fm_sin_turns((float)k * (3.0f / 16.0f))) : 0.0f;
        float v = bit + fund + fold;
        out_tbl[k] = v;
        sum += v;
    }
    sum *= (1.0f / 16.0f);
    for (k = 0u; k < 16u; k++)
        out_tbl[k] = att_clampf(out_tbl[k] - sum, -1.35f, 1.35f);
}

static uint16_t att_step_ca(uint16_t cur, float chaos01, float bifurc01, uint32_t *rng)
{
    uint16_t nxt = 0u;
    uint32_t c;
    /* CHAOS morphs continuously from Rule 110 (gliders/complexity) to Rule 30 (chaotic) */
    uint8_t use_r30_prob = (chaos01 > 0.35f) ? 1u : 0u;
    float r30_mix = att_clampf((chaos01 - 0.35f) * 1.65f, 0.0f, 1.0f);

    for (c = 0u; c < 16u; c++) {
        uint32_t l = (cur >> ((c + 15u) & 15u)) & 1u;
        uint32_t m = (cur >> c) & 1u;
        uint32_t r = (cur >> ((c + 1u) & 15u)) & 1u;
        uint32_t pat = (l << 2) | (m << 1) | r;
        uint32_t b110 = (110u >> pat) & 1u;
        uint32_t b30  = (30u >> pat) & 1u;
        uint32_t bit = (use_r30_prob && att_rand01(rng) < r30_mix) ? b30 : b110;
        if (bifurc01 > 0.15f && att_rand01(rng) < (bifurc01 * 0.08f))
            bit ^= 1u;
        if (bit)
            nxt |= (uint16_t)(1u << c);
    }
    if (nxt == 0u || nxt == 0xFFFFu)
        nxt = (uint16_t)(0x2492u ^ (uint16_t)(att_rng(rng) & 0x0FFFu));
    return nxt;
}

static void att_seed_system(attractor_vst_t *vs, uint32_t sys, uint32_t vi, float chaos01, float sync01, float bifurc01)
{
    float jit = ((float)(vi & 7u) - 3.5f) * 0.03f;
    uint32_t k;
    vs->sys = (uint8_t)sys;

    switch (sys) {
    case ATT_LORENZ:
        vs->x = 8.2f + jit * 4.0f;
        vs->y = 9.0f - jit * 3.0f;
        vs->z = 26.5f + jit * 2.0f;
        break;
    case ATT_CHUA:
        vs->x = 1.15f + jit * 0.25f;
        vs->y = 0.08f - jit * 0.05f;
        vs->z = -1.25f + jit * 0.30f;
        break;
    case ATT_ROSSLER:
        vs->x = 4.2f + jit * 1.5f;
        vs->y = -3.4f - jit * 1.2f;
        vs->z = 0.24f;
        break;
    case ATT_HALVOR:
        vs->x = -1.48f + jit * 0.35f;
        vs->y = -1.51f - jit * 0.30f;
        vs->z = 2.04f + jit * 0.25f;
        break;
    case ATT_CA_R110:
        vs->ca_state = (uint16_t)(0x0116u ^ (uint16_t)((vi * 0x1357u) & 0x3FFFu));
        if (vs->ca_state == 0u || vs->ca_state == 0xFFFFu)
            vs->ca_state = 0x2492u;
        att_build_ca_table(vs->ca_state, sync01, bifurc01, vs->ca_cur);
        for (k = 0u; k < 16u; k++)
            vs->ca_prev[k] = vs->ca_cur[k];
        vs->ca_xfade = 1.0f;
        vs->ca_gen = 0u;
        break;
    case ATT_GRAY_RD:
    default:
        for (k = 0u; k < 16u; k++) {
            vs->rd_u[k] = 1.0f;
            vs->rd_v[k] = 0.0f;
        }
        for (k = 5u; k <= 10u; k++) {
            vs->rd_u[k] = 0.48f + 0.06f * jit;
            vs->rd_v[k] = 0.26f + 0.05f * fm_sin_turns((float)k * 0.25f + chaos01);
        }
        for (k = 0u; k < 16u; k++)
            vs->harm_cur[k] = (k == 0u) ? 0.85f : (0.35f / (float)(k + 1u));
        break;
    }
}

/* Step 1D Gray-Scott reaction-diffusion standing wave grid and compute 16 harmonic targets */
static void att_step_gray_rd(attractor_vst_t *vs, float chaos01, float couple01, float bifurc01,
                             float damp01, float sync01, float *out_harm16)
{
    uint32_t step, k;
    float F = 0.022f + 0.036f * chaos01;
    float kk = 0.052f + 0.012f * bifurc01;
    float Du = 0.15f * (0.65f + 0.55f * couple01);
    float Dv = 0.075f * (0.65f + 0.55f * couple01);
    float dt_rd = 0.78f;

    for (step = 0u; step < 4u; step++) {
        float nu[16], nv[16];
        float v_sum = 0.0f;
        for (k = 0u; k < 16u; k++) {
            uint32_t kl = (k + 15u) & 15u;
            uint32_t kr = (k + 1u) & 15u;
            float u = vs->rd_u[k];
            float v = vs->rd_v[k];
            float lu = vs->rd_u[kl] - 2.0f * u + vs->rd_u[kr];
            float lv = vs->rd_v[kl] - 2.0f * v + vs->rd_v[kr];
            float uvv = u * v * v;
            float du = Du * lu - uvv + F * (1.0f - u);
            float dv = Dv * lv + uvv - (F + kk) * v;
            nu[k] = att_clampf(u + dt_rd * du, 0.0f, 1.0f);
            nv[k] = att_clampf(v + dt_rd * dv, 0.0f, 1.0f);
            v_sum += nv[k];
        }
        for (k = 0u; k < 16u; k++) {
            vs->rd_u[k] = nu[k];
            vs->rd_v[k] = nv[k];
        }
        if (v_sum < 0.08f) {
            uint32_t idx = att_rng(&vs->rng) & 15u;
            vs->rd_v[idx] = 0.28f;
            vs->rd_v[(idx + 1u) & 15u] = 0.24f;
            vs->rd_u[idx] = 0.50f;
        }
    }

    float e_sum = 0.0f;
    for (k = 0u; k < 16u; k++) {
        float pat = (1.0f - vs->rd_u[k]) * 0.80f + vs->rd_v[k] * 1.25f;
        float roll = 1.0f / (1.0f + (0.28f + 0.55f * damp01) * (float)k);
        float odd_boost = ((k & 1u) == 0u) ? (1.0f + 0.35f * bifurc01) : (1.0f - 0.18f * bifurc01);
        float h = pat * roll * odd_boost;
        if (k == 0u)
            h = h * 0.45f + 0.55f + 0.35f * sync01;
        out_harm16[k] = att_clampf(h, 0.0f, 1.25f);
        e_sum += out_harm16[k] * out_harm16[k];
    }
    float norm = 0.88f / fm_sqrtf(e_sum > 0.12f ? e_sum : 0.12f);
    if (norm > 1.35f) norm = 1.35f;
    for (k = 0u; k < 16u; k++)
        out_harm16[k] *= norm;
}

static void attractor_note_on(track_t *t, voice_t *v)
{
    uint32_t p = (uint32_t)(t - trk) % NPART;
    uint32_t vi = (uint32_t)(v - t->v);
    attractor_mem_t *am = (attractor_mem_t *)ENG_MEM(p);
    attractor_vst_t *vs;
    uint32_t sys;
    float chaos01, couple01, bifurc01, damp01, sync01;

    if (vi >= ATTRACTOR_POLY)
        return;
    vs = &am->v[vi];
    memset(vs, 0, sizeof *vs);

    vs->rng = (v->age * 2654435761u) ^ ((p + 1u) * 0x9E3779B9u) ^ ((vi + 1u) * 0x85EBCA6Bu) ^ 0x41545431u;
    sys = (uint32_t)clamp((int32_t)t->p[P_E0], 0, ATT_SYS_N - 1);
    chaos01  = (float)clamp((int32_t)t->p[P_E1], 0, 127) * (1.0f / 127.0f);
    couple01 = (float)clamp((int32_t)t->p[P_E2], 0, 127) * (1.0f / 127.0f);
    bifurc01 = (float)clamp((int32_t)t->p[P_E3], 0, 127) * (1.0f / 127.0f);
    damp01   = (float)clamp((int32_t)t->p[P_E4], 0, 127) * (1.0f / 127.0f);
    sync01   = (float)clamp((int32_t)t->p[P_E5], 0, 127) * (1.0f / 127.0f);

    ul_tpt_smooth_snap(&vs->sm_chaos, chaos01);
    ul_tpt_smooth_snap(&vs->sm_couple, couple01);
    ul_tpt_smooth_snap(&vs->sm_bifurc, bifurc01);
    ul_tpt_smooth_snap(&vs->sm_damp, damp01);

    vs->ph = 0.0f;
    vs->ph_cr = 1.0f;
    vs->ph_ci = 0.0f;
    /* v5.25: Seed LF chaotic Lorenz modulator uniquely per voice for lush stereo orbital drift */
    vs->lx = 0.8f + 0.45f * (float)((vi & 3u) + 1u);
    vs->ly = -1.1f + 0.35f * (float)(vi % 5u);
    vs->lz = 18.0f + 1.5f * (float)(vi & 3u);
    ul_attr_mod_ensure_init();

    att_seed_system(vs, sys, vi, chaos01, sync01, bifurc01);

#if !defined(__PI32V2__)
    dsp_hiir_2x_init(&vs->hiir_l_up);
    dsp_hiir_2x_init(&vs->hiir_l_dn);
    dsp_hiir_2x_init(&vs->hiir_s_up);
    dsp_hiir_2x_init(&vs->hiir_s_dn);
    fm_adaa2_init(&vs->adaa_l);
    fm_adaa2_init(&vs->adaa_s);
#endif
    vs->inited = 1u;

    if (vi == 0u) {
        ul_attractor_vis_t *av = &ul_attractor_vis[p % UL_VIS_NTRK];
        av->system = (uint8_t)sys;
        av->bifurc = bifurc01;
        av->ca_row = vs->ca_state;
        av->active = 1u;
    }
}

static inline float att_sample_ca_hermite(const float *tbl, float ph)
{
    float pos = att_wrap01(ph) * 16.0f;
    uint32_t i1 = (uint32_t)pos & 15u;
    float frac = pos - (float)(uint32_t)pos;
    uint32_t i0 = (i1 + 15u) & 15u;
    uint32_t i2 = (i1 + 1u) & 15u;
    uint32_t i3 = (i1 + 2u) & 15u;
    return fm_hermite4(frac, tbl[i0], tbl[i1], tbl[i2], tbl[i3]);
}

static void attractor_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    uint32_t ti = (uint32_t)(t - trk) % NPART;
    uint32_t vi = (uint32_t)(v - t->v);
    attractor_mem_t *am = (attractor_mem_t *)ENG_MEM(ti);
    attractor_vst_t *vs;
    const int16_t *p = t->p;
    int32_t *vside = ul_voice_side_ptr();

    if (vi >= ATTRACTOR_POLY || n == 0u || n > CTL)
        return;
    vs = &am->v[vi];
    if (!vs->inited)
        attractor_note_on(t, v);

    uint32_t sys      = (uint32_t)clamp((int32_t)p[P_E0], 0, ATT_SYS_N - 1);
    float tgt_chaos   = att_clampf(((float)p[P_E1] + (m ? (float)(m->shape - (64 << 8)) * (0.45f / 256.0f) : 0.0f)) * (1.0f / 127.0f), 0.0f, 1.0f);
    float tgt_couple  = (float)clamp((int32_t)p[P_E2], 0, 127) * (1.0f / 127.0f);
    float tgt_bifurc  = (float)clamp((int32_t)p[P_E3], 0, 127) * (1.0f / 127.0f);
    float cut_mod     = m ? ((float)(m->cutoff - (64 << 8)) * (0.45f / 256.0f) * (1.0f / 127.0f)) : 0.0f;
    float tgt_damp    = att_clampf((float)clamp((int32_t)p[P_E4], 0, 127) * (1.0f / 127.0f) - cut_mod * 0.65f, 0.0f, 1.0f);
    float sync01      = (float)clamp((int32_t)p[P_E5], 0, 127) * (1.0f / 127.0f);
    float spread01    = (float)clamp((int32_t)p[P_E6], 0, 127) * (1.0f / 127.0f);
    float drive01     = (float)clamp((int32_t)p[P_E7], 0, 127) * (1.0f / 127.0f);

    if (sys != vs->sys)
        att_seed_system(vs, sys, vi, tgt_chaos, sync01, tgt_bifurc);

    uint32_t base_inc = (m && m->inc) ? m->inc : 1u;
    float fine_mul = m ? (1.0f + (float)m->fine * (1.0f / 4096.0f)) : 1.0f;
    float dt_base = att_clampf((float)base_inc * (1.0f / 4294967296.0f) * fine_mul, 1e-5f, 0.25f);
    float fs = (float)FS;
    float f0_hz = dt_base * fs;

    float g_sm = ul_tpt_smooth_G(55.0f, fs);
    int has_stereo = (spread01 > 0.01f);
    float drv_gain = 1.0f + 1.55f * drive01;
    float drv_comp = 1.0f / (1.0f + 0.42f * drive01);
    float k_sync = 0.04f + 0.72f * sync01;

    /* For GRAY-RD, step reaction-diffusion once per control block and prepare phasor rotation */
    float tgt_harm[16];
    float h_eff[16];
    float cos_dt = 1.0f, sin_dt = 0.0f;
    if (sys == ATT_GRAY_RD) {
        uint32_t k;
        att_step_gray_rd(vs, tgt_chaos, tgt_couple, tgt_bifurc, tgt_damp, sync01, tgt_harm);
        for (k = 0u; k < 16u; k++) {
            vs->harm_cur[k] += 0.30f * (tgt_harm[k] - vs->harm_cur[k]);
            float h_dt = dt_base * (float)(k + 1u);
            float aa = (h_dt >= 0.46f) ? 0.0f : ((h_dt > 0.34f) ? ((0.46f - h_dt) / 0.12f) : 1.0f);
            h_eff[k] = vs->harm_cur[k] * aa;
        }
        cos_dt = fm_cosf(FM_TWO_PI * dt_base);
        sin_dt = fm_sin_turns(dt_base);
    }

    float ph = vs->ph;
    float x = vs->x, y = vs->y, z = vs->z;
    float ph_cr = vs->ph_cr, ph_ci = vs->ph_ci;
    float svf_s1 = vs->svf_s1, svf_s2 = vs->svf_s2;
    float svf_s1_s = vs->svf_s1_s, svf_s2_s = vs->svf_s2_s;
    float dc_x = vs->dc_x, dc_y = vs->dc_y;
    float dc_xs = vs->dc_xs, dc_ys = vs->dc_ys;

    float vis_ox = 0.0f, vis_oy = 0.0f;
    uint8_t ca_pushed = 0u;
    float a1_svf = 0.0f, a2_svf = 0.0f, a3_svf = 0.0f;
    uint32_t i;

    for (i = 0u; i < n; i++) {
        float chaos  = att_clampf(ul_tpt_smooth_step(&vs->sm_chaos,  tgt_chaos,  g_sm), 0.0f, 1.0f);
        float couple = att_clampf(ul_tpt_smooth_step(&vs->sm_couple, tgt_couple, g_sm), 0.0f, 1.0f);
        float bifurc = att_clampf(ul_tpt_smooth_step(&vs->sm_bifurc, tgt_bifurc, g_sm), 0.0f, 1.0f);
        float damp   = att_clampf(ul_tpt_smooth_step(&vs->sm_damp,   tgt_damp,   g_sm), 0.0f, 1.0f);

        /* v5.25: Dedicated LF Chaotic Lorenz Modulator (0.35..10 Hz) driving 6 vivid sonic dimensions! */
        ul_attr_mod_ensure_init();
        const ul_attr_mod_cfg_t *amc = &ul_attr_mod_cfg[(uint32_t)(t - trk) % NTRK];
        float lf_rate_hz = 0.35f * fm_exp2f(((float)amc->rate * (1.0f / 127.0f)) * 4.8f);
        float lh = (lf_rate_hz / fs) * 1.45f;
        float lx = vs->lx, ly = vs->ly, lz = vs->lz;
        float ldx = 10.0f * (ly - lx);
        float ldy = lx * ((27.0f + 4.0f * chaos) - lz) - ly;
        float ldz = lx * ly - 2.6667f * lz;
        lx = att_clampf(lx + lh * ldx, -32.0f, 32.0f);
        ly = att_clampf(ly + lh * ldy, -36.0f, 36.0f);
        lz = att_clampf(lz + lh * ldz,  0.0f, 54.0f);
        vs->lx = lx; vs->ly = ly; vs->lz = lz;
        float mx = att_clampf(lx * 0.055f, -1.0f, 1.0f);
        float my = att_clampf(ly * 0.048f, -1.0f, 1.0f);
        float mz = att_clampf((lz - 25.0f) * 0.055f, -1.0f, 1.0f);
        vs->mod_x += 0.008f * (mx - vs->mod_x);
        vs->mod_y += 0.008f * (my - vs->mod_y);
        vs->mod_z += 0.008f * (mz - vs->mod_z);
        float c_depth = att_clampf(((float)amc->depth * (1.0f / 127.0f)) * (0.45f + 0.55f * chaos) *
                                   (1.0f - 0.55f * sync01) + 0.35f * ((float)t->mw * (1.0f / 127.0f)), 0.0f, 1.25f);
        float d_pit = c_depth * ((float)amc->d_pit * (1.0f / 127.0f));
        float d_flt = c_depth * ((float)amc->d_flt * (1.0f / 127.0f));
        float d_fld = c_depth * ((float)amc->d_fld * (1.0f / 127.0f));
        float d_amp = c_depth * ((float)amc->d_amp * (1.0f / 127.0f));
        float d_pan = c_depth * ((float)amc->d_pan * (1.0f / 127.0f));
        float d_sub = c_depth * ((float)amc->d_sub * (1.0f / 127.0f));
        /* Pitch drift: +-18..90 cents alive chaotic pitch vibrato (tracks tightly at high SYNC) */
        float pitch_drift = 1.0f + (0.042f * d_pit * (1.0f - 0.72f * sync01)) * vs->mod_x;
        float ph_next = ph + dt_base * pitch_drift;
        uint8_t wrapped = 0u;
        if (ph_next >= 1.0f) {
            ph_next -= fm_floorf(ph_next);
            wrapped = 1u;
        }
        ph = ph_next;

        float sig_l = 0.0f, sig_r = 0.0f;

        if (sys <= ATT_HALVOR) {
            /* Continuous Chaotic ODE RK2 integration with pitch-normalized step & soft tanh trap */
            float t_nat = (sys == ATT_LORENZ) ? 0.76f :
                          (sys == ATT_CHUA)   ? 2.65f :
                          (sys == ATT_ROSSLER)? 6.08f : 2.15f;
            float speed_mul = 1.0f + 0.30f * (bifurc - 0.5f);
            float h_tot = dt_base * t_nat * speed_mul;
            uint32_t n_sub = (uint32_t)(h_tot / 0.014f) + 1u;
            if (n_sub < 2u) n_sub = 2u;
            if (n_sub > 12u) n_sub = 12u;
            float h = att_clampf(h_tot / (float)n_sub, 1e-5f, 0.018f);
            float s_ph = fm_sin_turns(ph);
            float c_ph = fm_cosf(FM_TWO_PI * ph);
            uint32_t s_i;

            if (!(x >= -40.0f && x <= 40.0f && y >= -40.0f && y <= 40.0f && z >= -20.0f && z <= 80.0f)) {
                att_seed_system(vs, sys, vi, chaos, sync01, bifurc);
                x = vs->x; y = vs->y; z = vs->z;
            }

            if (sys == ATT_LORENZ) {
                float sigma = 10.0f + 4.5f * couple;
                float rho   = 20.5f + 26.0f * chaos;
                float beta  = 2.6666667f + 0.8f * (bifurc - 0.5f);
                float fx = k_sync * 22.0f * s_ph;
                float fy = k_sync * 16.0f * c_ph;
                float z_eq = rho - 1.0f;

                for (s_i = 0u; s_i < n_sub; s_i++) {
                    float dz0 = z - z_eq;
                    float r2 = x * x + y * y + dz0 * dz0;
                    float trap = (r2 > 750.0f) ? (12.0f * fm_tanhf((r2 - 750.0f) * 0.002f)) : 0.0f;
                    float k1x = sigma * (y - x) + fx - trap * x;
                    float k1y = x * (rho - z) - y + fy - trap * y;
                    float k1z = x * y - beta * z - trap * dz0;

                    float mx = x + h * k1x;
                    float my = y + h * k1y;
                    float mz = z + h * k1z;
                    float mdz = mz - z_eq;
                    float mr2 = mx * mx + my * my + mdz * mdz;
                    float mtrap = (mr2 > 750.0f) ? (12.0f * fm_tanhf((mr2 - 750.0f) * 0.002f)) : 0.0f;
                    float k2x = sigma * (my - mx) + fx - mtrap * mx;
                    float k2y = mx * (rho - mz) - my + fy - mtrap * my;
                    float k2z = mx * my - beta * mz - mtrap * mdz;

                    x = att_clampf(x + 0.5f * h * (k1x + k2x), -36.0f, 36.0f);
                    y = att_clampf(y + 0.5f * h * (k1y + k2y), -38.0f, 38.0f);
                    z = att_clampf(z + 0.5f * h * (k1z + k2z), -6.0f, 72.0f);
                }
                float ox = x * (1.0f / 11.8f);
                float oy = y * (1.0f / 14.8f);
                float oz = (z - z_eq) * (1.0f / 12.0f);
                sig_l = 0.72f * ox + 0.28f * oz;
                sig_r = 0.68f * oy - 0.32f * oz;
                vis_ox = ox;
                vis_oy = oz;
            } else if (sys == ATT_CHUA) {
                float alpha = 14.6f + 1.35f * chaos;
                float beta  = 25.2f + 2.6f * couple + 1.8f * chaos;
                float m0    = -1.143f - 0.06f * bifurc;
                float m1    = -0.714f;
                float dm    = 0.5f * (m0 - m1);
                float fx    = k_sync * 5.8f * s_ph;
                float fy    = k_sync * 3.4f * c_ph;

                for (s_i = 0u; s_i < n_sub; s_i++) {
                    float ap = fm_sqrtf((x + 1.0f) * (x + 1.0f) + 0.0025f);
                    float am = fm_sqrtf((x - 1.0f) * (x - 1.0f) + 0.0025f);
                    float hx = m1 * x + dm * (ap - am);
                    float r2 = x * x + y * y + z * z;
                    float trap = (r2 > 14.0f) ? (8.0f * fm_tanhf((r2 - 14.0f) * 0.12f)) : 0.0f;
                    float k1x = alpha * (y - x - hx) + fx - trap * x;
                    float k1y = x - y + z + fy - trap * y;
                    float k1z = -beta * y - trap * z;

                    float mx = x + h * k1x;
                    float my = y + h * k1y;
                    float mz = z + h * k1z;
                    float map = fm_sqrtf((mx + 1.0f) * (mx + 1.0f) + 0.0025f);
                    float mam = fm_sqrtf((mx - 1.0f) * (mx - 1.0f) + 0.0025f);
                    float mhx = m1 * mx + dm * (map - mam);
                    float mr2 = mx * mx + my * my + mz * mz;
                    float mtrap = (mr2 > 14.0f) ? (8.0f * fm_tanhf((mr2 - 14.0f) * 0.12f)) : 0.0f;
                    float k2x = alpha * (my - mx - mhx) + fx - mtrap * mx;
                    float k2y = mx - my + mz + fy - mtrap * my;
                    float k2z = -beta * my - mtrap * mz;

                    x = att_clampf(x + 0.5f * h * (k1x + k2x), -4.5f, 4.5f);
                    y = att_clampf(y + 0.5f * h * (k1y + k2y), -2.5f, 2.5f);
                    z = att_clampf(z + 0.5f * h * (k1z + k2z), -5.5f, 5.5f);
                }
                float ox = x * 0.62f;
                float oy = y * 1.75f;
                float oz = z * 0.48f;
                sig_l = 0.66f * ox - 0.34f * oz;
                sig_r = 0.55f * oy + 0.45f * ox;
                vis_ox = ox;
                vis_oy = oz;
            } else if (sys == ATT_ROSSLER) {
                float a = 0.12f + 0.16f * chaos;
                float b = 0.20f + 0.32f * couple;
                float c = 2.8f + 4.4f * bifurc;
                float fx = k_sync * 3.8f * s_ph;
                float fy = k_sync * 3.8f * c_ph;

                for (s_i = 0u; s_i < n_sub; s_i++) {
                    float r2 = x * x + y * y + z * z;
                    float trap = (r2 > 220.0f) ? (6.0f * fm_tanhf((r2 - 220.0f) * 0.008f)) : 0.0f;
                    float k1x = -y - z + fx - trap * x;
                    float k1y = x + a * y + fy - trap * y;
                    float k1z = b + z * (x - c) - trap * z;

                    float mx = x + h * k1x;
                    float my = y + h * k1y;
                    float mz = z + h * k1z;
                    float mr2 = mx * mx + my * my + mz * mz;
                    float mtrap = (mr2 > 220.0f) ? (6.0f * fm_tanhf((mr2 - 220.0f) * 0.008f)) : 0.0f;
                    float k2x = -my - mz + fx - mtrap * mx;
                    float k2y = mx + a * my + fy - mtrap * my;
                    float k2z = b + mz * (mx - c) - mtrap * mz;

                    x = att_clampf(x + 0.5f * h * (k1x + k2x), -22.0f, 22.0f);
                    y = att_clampf(y + 0.5f * h * (k1y + k2y), -22.0f, 22.0f);
                    z = att_clampf(z + 0.5f * h * (k1z + k2z), -4.0f, 28.0f);
                }
                float ox = x * 0.135f;
                float oy = y * 0.135f;
                float oz = (z - 1.5f) * 0.14f;
                sig_l = 0.72f * ox + 0.28f * oz;
                sig_r = 0.72f * oy - 0.28f * oz;
                vis_ox = ox;
                vis_oy = oy;
            } else {
                /* ATT_HALVOR */
                float a = 1.28f + 0.62f * (1.0f - chaos);
                float cp = 0.16f * couple;
                float fx = k_sync * 5.2f * s_ph;
                float fy = k_sync * 5.2f * c_ph;
                float fz = k_sync * 2.6f * (s_ph - c_ph);

                for (s_i = 0u; s_i < n_sub; s_i++) {
                    float r2 = x * x + y * y + z * z;
                    float trap = (r2 > 110.0f) ? (10.0f * fm_tanhf((r2 - 110.0f) * 0.015f)) : 0.0f;
                    float k1x = -a * x - 4.0f * y - 4.0f * z - y * y + cp * z + fx - trap * x;
                    float k1y = -a * y - 4.0f * z - 4.0f * x - z * z + cp * x + fy - trap * y;
                    float k1z = -a * z - 4.0f * x - 4.0f * y - x * x + cp * y + fz - trap * z;

                    float mx = x + h * k1x;
                    float my = y + h * k1y;
                    float mz = z + h * k1z;
                    float mr2 = mx * mx + my * my + mz * mz;
                    float mtrap = (mr2 > 110.0f) ? (10.0f * fm_tanhf((mr2 - 110.0f) * 0.015f)) : 0.0f;
                    float k2x = -a * mx - 4.0f * my - 4.0f * mz - my * my + cp * mz + fx - mtrap * mx;
                    float k2y = -a * my - 4.0f * mz - 4.0f * mx - mz * mz + cp * mx + fy - mtrap * my;
                    float k2z = -a * mz - 4.0f * mx - 4.0f * my - mx * mx + cp * my + fz - mtrap * mz;

                    x = att_clampf(x + 0.5f * h * (k1x + k2x), -14.0f, 14.0f);
                    y = att_clampf(y + 0.5f * h * (k1y + k2y), -14.0f, 14.0f);
                    z = att_clampf(z + 0.5f * h * (k1z + k2z), -14.0f, 14.0f);
                }
                float ox = (x + 1.0f) * 0.145f;
                float oy = (y + 1.0f) * 0.145f;
                float oz = (z + 1.0f) * 0.145f;
                sig_l = 0.65f * ox - 0.35f * oz;
                sig_r = 0.65f * oy - 0.35f * oz;
                vis_ox = ox;
                vis_oy = oz;
            }

            /* Gentle bifurcation harmonic wavefold modulated asymmetrically by chaotic state */
            if (bifurc > 0.08f) {
                float fld_amt = 0.38f * bifurc;
                float fld_bias = 0.28f * d_fld * vs->mod_z;
                sig_l = sig_l * (1.0f - 0.35f * bifurc) + fld_amt * fm_sin_pi(fm_clampf(sig_l * 2.2f + fld_bias, -2.5f, 2.5f));
                sig_r = sig_r * (1.0f - 0.35f * bifurc) + fld_amt * fm_sin_pi(fm_clampf(sig_r * 2.2f - fld_bias, -2.5f, 2.5f));
            }
        } else if (sys == ATT_CA_R110) {
            /* 1D Elementary Cellular Automata Rule 30/110 wavetable-step osc + cubic smoothing */
            if (wrapped) {
                uint32_t gen_div = 1u + (uint32_t)((1.0f - couple) * 7.0f + 0.5f);
                vs->ca_gen++;
                if (vs->ca_gen >= gen_div) {
                    uint32_t k;
                    vs->ca_gen = 0u;
                    for (k = 0u; k < 16u; k++)
                        vs->ca_prev[k] = vs->ca_cur[k];
                    vs->ca_state = att_step_ca(vs->ca_state, chaos, bifurc, &vs->rng);
                    att_build_ca_table(vs->ca_state, sync01, bifurc, vs->ca_cur);
                    vs->ca_xfade = 0.0f;
                    ca_pushed = 1u;
                }
            }
            vs->ca_xfade = att_clampf(vs->ca_xfade + dt_base * 1.1f, 0.0f, 1.0f);
            float v_prev = att_sample_ca_hermite(vs->ca_prev, ph);
            float v_cur  = att_sample_ca_hermite(vs->ca_cur,  ph);
            float ca_m = (v_prev + (v_cur - v_prev) * vs->ca_xfade) * 0.70f;
            float vr_prev = att_sample_ca_hermite(vs->ca_prev, ph + 0.25f + 0.20f * bifurc);
            float vr_cur  = att_sample_ca_hermite(vs->ca_cur,  ph + 0.25f + 0.20f * bifurc);
            float ca_r = (vr_prev + (vr_cur - vr_prev) * vs->ca_xfade) * 0.70f;
            sig_l = ca_m;
            sig_r = ca_r;
            vis_ox = ca_m;
            vis_oy = ca_r;
        } else {
            /* ATT_GRAY_RD: 16 complex-phasor harmonics driven by Gray-Scott RD field + Lorenz pitch drift */
            float dt_eff = dt_base * pitch_drift;
            if (dt_eff > 0.44f) dt_eff = 0.44f;
            float c_dt = fm_cosf(FM_TWO_PI * dt_eff);
            float s_dt = fm_sin_turns(dt_eff);
            float ncr = ph_cr * c_dt - ph_ci * s_dt;
            float nci = ph_cr * s_dt + ph_ci * c_dt;
            float r2 = ncr * ncr + nci * nci;
            float renorm = 1.5f - 0.5f * r2;
            ph_cr = ncr * renorm;
            ph_ci = nci * renorm;

            float c_k = ph_cr;
            float s_k = ph_ci;
            float sum_l = 0.0f;
            float sum_r = 0.0f;
            uint32_t k;
            for (k = 0u; k < 16u; k++) {
                float w = h_eff[k];
                sum_l += s_k * w;
                if (has_stereo)
                    sum_r += ((k & 1u) ? -c_k : s_k) * w;
                float cn = c_k * ph_cr - s_k * ph_ci;
                float sn = c_k * ph_ci + s_k * ph_cr;
                c_k = cn;
                s_k = sn;
            }
            sig_l = sum_l * 0.72f;
            sig_r = has_stereo ? (sum_r * 0.72f) : sig_l;
            vis_ox = sig_l;
            vis_oy = sig_r;
        }

        /* Key-tracked ZDF SVF spectral damping + v5.28 sub-block chaotic cutoff/res update every 8 samples */
        if ((i & 7u) == 0u) {
            float bright = att_clampf(1.0f - damp * 0.86f, 0.05f, 1.0f);
            float fc_base = 240.0f * fm_exp2f(bright * 5.8f);
            float fc_kt = f0_hz * (1.8f + 4.2f * bright);
            float fc_c = (fc_base > fc_kt ? fc_base : fc_kt) * fm_exp2f(vs->mod_y * 1.85f * d_flt);
            float fc = att_clampf(fc_c, 95.0f, fs * 0.42f);
            float g_svf = fm_tanf(FM_PI * fc / fs);
            float k_svf = att_clampf((1.50f - 0.55f * couple) - 0.50f * d_flt * vs->mod_z, 0.25f, 1.85f);
            a1_svf = 1.0f / (1.0f + g_svf * (g_svf + k_svf));
            a2_svf = g_svf * a1_svf;
            a3_svf = g_svf * a2_svf;
        }

        float v3_l = sig_l - svf_s2;
        float v1_l = a1_svf * svf_s1 + a2_svf * v3_l;
        float v2_l = svf_s2 + a2_svf * svf_s1 + a3_svf * v3_l;
        svf_s1 = 2.0f * v1_l - svf_s1;
        svf_s2 = 2.0f * v2_l - svf_s2;
        float filt_l = v2_l + 0.12f * couple * v1_l;

        float filt_r = filt_l;
        if (has_stereo) {
            float v3_r = sig_r - svf_s2_s;
            float v1_r = a1_svf * svf_s1_s + a2_svf * v3_r;
            float v2_r = svf_s2_s + a2_svf * svf_s1_s + a3_svf * v3_r;
            svf_s1_s = 2.0f * v1_r - svf_s1_s;
            svf_s2_s = 2.0f * v2_r - svf_s2_s;
            filt_r = v2_r + 0.12f * couple * v1_r;
        }

        /* v5.25: Chaotic amplitude breathing, 3D orbital stereo pan, wavefold bias & sub-harmonic companion */
        float fold_drv = drv_gain * (1.0f + 0.65f * d_fld * (0.5f + 0.5f * vs->mod_z));
        float fold_bias = 0.28f * d_fld * vs->mod_x;
        float amp_mod = 1.0f - 0.28f * d_amp * (0.5f - 0.5f * vs->mod_z);
        float sub_s = 0.0f;
        if (d_sub > 0.01f) {
            vs->sub_ph += 0.5f * dt_base * pitch_drift;
            if (vs->sub_ph >= 1.0f) vs->sub_ph -= fm_floorf(vs->sub_ph);
            sub_s = fm_sin_turns(vs->sub_ph) * 0.22f * d_sub * (0.4f + 0.6f * (vs->mod_z > 0.0f ? vs->mod_z : -vs->mod_z));
        }
        float mid_in  = att_clampf((has_stereo ? (filt_l + 0.5f * spread01 * (filt_r - filt_l)) : filt_l) + sub_s, -2.0f, 2.0f);
        float pan_orb = 0.55f * d_pan * vs->mod_x + 0.25f * d_pan * vs->mod_y;
        float side_in = att_clampf((has_stereo ? (0.5f * spread01 * (filt_r - filt_l)) : 0.0f) + mid_in * pan_orb, -2.0f, 2.0f);

#if !defined(__PI32V2__)
        float u0, u1, d0, d1;
        dsp_hiir_2x_up(&vs->hiir_l_up, mid_in, &u0, &u1);
        d0 = fm_tanh_adaa2(u0 * fold_drv + fold_bias, &vs->adaa_l) * drv_comp * amp_mod;
        d1 = fm_tanh_adaa2(u1 * fold_drv + fold_bias, &vs->adaa_l) * drv_comp * amp_mod;
        float mid_drv = dsp_hiir_2x_down(&vs->hiir_l_dn, d0, d1);
#else
        float mid_drv = fm_tanh_adaa1(mid_in * fold_drv + fold_bias, &vs->adaa_l_x1, &vs->adaa_l_F1) * drv_comp * amp_mod;
#endif
        float mid_dc = mid_drv - dc_x + 0.9965f * dc_y;
        dc_x = mid_drv; dc_y = mid_dc;
        float y_mid = att_clampf(mid_dc, -0.96f, 0.96f);
        out[i] += voice_amp((int32_t)(y_mid * 38000.0f), m, i);

        if (has_stereo) {
#if !defined(__PI32V2__)
            float su0, su1, sd0, sd1;
            dsp_hiir_2x_up(&vs->hiir_s_up, side_in, &su0, &su1);
            sd0 = fm_tanh_adaa2(su0 * drv_gain, &vs->adaa_s) * drv_comp;
            sd1 = fm_tanh_adaa2(su1 * drv_gain, &vs->adaa_s) * drv_comp;
            float side_drv = dsp_hiir_2x_down(&vs->hiir_s_dn, sd0, sd1);
#else
            float side_drv = fm_tanh_adaa1(side_in * drv_gain, &vs->adaa_s_x1, &vs->adaa_s_F1) * drv_comp;
#endif
            float side_dc = side_drv - dc_xs + 0.9965f * dc_ys;
            dc_xs = side_drv; dc_ys = side_dc;
            float y_side = att_clampf(side_dc, -0.96f, 0.96f);
            vside[i] = voice_amp((int32_t)(y_side * 38000.0f), m, i);
        }
    }

    if (has_stereo)
        ul_voice_side_commit();

    vs->ph       = ph;
    vs->x        = att_flushf(x);
    vs->y        = att_flushf(y);
    vs->z        = att_flushf(z);
    vs->ph_cr    = ph_cr;
    vs->ph_ci    = ph_ci;
    vs->svf_s1   = att_flushf(svf_s1);
    vs->svf_s2   = att_flushf(svf_s2);
    vs->svf_s1_s = att_flushf(svf_s1_s);
    vs->svf_s2_s = att_flushf(svf_s2_s);
    vs->dc_x     = att_flushf(dc_x);
    vs->dc_y     = att_flushf(dc_y);
    vs->dc_xs    = att_flushf(dc_xs);
    vs->dc_ys    = att_flushf(dc_ys);

    /* Update live 240px visualizer telemetry from first active voice */
    {
        uint32_t first_vi = 0u;
        while (first_vi < ATTRACTOR_POLY && !t->v[first_vi].active)
            first_vi++;
        if (vi == first_vi || (first_vi >= ATTRACTOR_POLY && vi == 0u)) {
            ul_attractor_vis_t *av = &ul_attractor_vis[ti % UL_VIS_NTRK];
            uint32_t k;
            uint8_t h = (uint8_t)((av->head + 1u) & (UL_ATTRACTOR_ORBIT_N - 1u));
            av->ox[h] = att_clampf(vis_ox, -1.0f, 1.0f);
            av->oy[h] = att_clampf(vis_oy, -1.0f, 1.0f);
            av->head = h;
            av->system = (uint8_t)sys;
            av->bifurc = tgt_bifurc;
            av->active = 1u;

            if (sys == ATT_CA_R110) {
                av->ca_row = vs->ca_state;
                if (ca_pushed || av->ca_hist[UL_ATTRACTOR_CA_ROWS - 1u] != vs->ca_state) {
                    for (k = 0u; k + 1u < UL_ATTRACTOR_CA_ROWS; k++)
                        av->ca_hist[k] = av->ca_hist[k + 1u];
                    av->ca_hist[UL_ATTRACTOR_CA_ROWS - 1u] = vs->ca_state;
                }
            } else if (sys == ATT_GRAY_RD) {
                uint16_t mask = 0u;
                for (k = 0u; k < 16u; k++) {
                    av->rd_u[k] = att_clampf(vs->rd_u[k], 0.0f, 1.0f);
                    if (vs->rd_v[k] > 0.14f)
                        mask |= (uint16_t)(1u << k);
                }
                av->ca_row = mask;
            }
        }
    }
}

/* 24 Diverse Musical Factory Presets (ZERO "INIT"):
 * {SYSTEM, CHAOS, COUPLE, BIFURC, DAMP, SYNC, SPREAD, DRIVE}, {A,D,S,R}, fenv, mono, FX, PAT */
static const preset_t ATTRACTOR_PRESETS[N_ATTRACTOR_PRESETS] = {
    { "WARM LORENZ",   { ATT_LORENZ,   74,  58,  48,  40,  28,  68,  34 }, {  2, 88, 112, 46 }, 22, 0, FX(2, 28, 26, 62), PAT(4)  },
    { "CHUA CIRCUIT",  { ATT_CHUA,     68,  62,  72,  36,  34,  48,  52 }, {  0, 76, 108, 28 }, 30, 1, FX(6, 14, 18, 24), PAT(2)  },
    { "HALVORSEN PAD", { ATT_HALVOR,   76,  74,  54,  48,  20,  94,  24 }, { 34, 96, 118, 82 }, 14, 0, FX(0, 44, 38, 78), PAT(5)  },
    { "RULE110 CHIP",  { ATT_CA_R110,  42,  96,  36,  22,  46,  56,  38 }, {  0, 74,  96, 30 }, 24, 0, FX(4, 18, 32, 42), PAT(13) },
    { "REACTION BELL", { ATT_GRAY_RD,  68,  72,  58,  18,  38,  80,  24 }, {  0, 94,  72, 78 }, 16, 0, FX(0, 32, 42, 76), PAT(7)  },
    { "SUB ATTRACTOR", { ATT_ROSSLER,  52,  44,  34,  74,  52,  32,  56 }, {  0, 72, 114, 26 }, 28, 1, FX(8,  8,  0, 16), PAT(2)  },
    { "BUTTERFLY LEAD",  { ATT_LORENZ,   86,  66,  64,  28,  32,  58,  44 }, {  2, 82, 106, 40 }, 26, 1, FX(4, 24, 28, 48), PAT(1)  },
    { "DOUBLE SCROLL", { ATT_CHUA,     80,  68,  56,  34,  24,  74,  48 }, {  4, 84, 110, 48 }, 24, 0, FX(4, 30, 26, 54), PAT(6)  },

    { "ROSSLER SPIRAL",{ ATT_ROSSLER,  78,  58,  68,  34,  26,  82,  28 }, { 16, 90, 114, 66 }, 18, 0, FX(0, 36, 34, 70), PAT(5)  },
    { "CYCLIC ORBIT",  { ATT_HALVOR,   82,  54,  74,  30,  28,  72,  42 }, {  4, 86, 104, 52 }, 22, 0, FX(2, 28, 30, 58), PAT(3)  },
    { "RULE30 MATRIX", { ATT_CA_R110,  90,  88,  54,  30,  36,  74,  44 }, {  0, 78,  92, 34 }, 26, 0, FX(4, 22, 36, 48), PAT(12) },
    { "MORPHOGENESIS", { ATT_GRAY_RD,  84,  80,  46,  32,  24,  88,  26 }, { 26, 94, 118, 76 }, 14, 0, FX(0, 42, 36, 74), PAT(5)  },
    { "ATTRACTOR BASS",  { ATT_CHUA,     60,  52,  76,  62,  54,  34,  62 }, {  0, 74, 104, 24 }, 32, 1, FX(8, 12, 14, 22), PAT(1)  },
    { "STRANGE DRIFT", { ATT_LORENZ,   94,  78,  72,  42,  16,  92,  36 }, { 28, 94, 120, 80 }, 14, 0, FX(0, 44, 40, 80), PAT(5)  },
    { "SPIRAL PLUCK",  { ATT_ROSSLER,  66,  68,  62,  24,  40,  62,  38 }, {  0, 90,  76, 56 }, 22, 0, FX(0, 24, 34, 62), PAT(3)  },
    { "TREFOIL BRASS", { ATT_HALVOR,   64,  64,  66,  40,  38,  56,  48 }, {  6, 86, 112, 44 }, 24, 0, FX(4, 22, 22, 46), PAT(4)  },

    { "GLIDER CHORD",  { ATT_CA_R110,  38,  72,  30,  38,  48,  78,  24 }, { 10, 88, 112, 58 }, 16, 0, FX(0, 34, 30, 64), PAT(5)  },
    { "TURING CHOIR",  { ATT_GRAY_RD,  74,  86,  68,  44,  30,  94,  22 }, { 32, 96, 120, 82 }, 12, 0, FX(0, 46, 38, 82), PAT(5)  },
    { "BIFURCATION ACID",   { ATT_LORENZ,   90,  50,  96,  32,  34,  44,  66 }, {  0, 74,  90, 28 }, 34, 1, FX(8, 14, 24, 34), PAT(1)  },
    { "DIODE FOLD",    { ATT_CHUA,     76,  66,  92,  28,  36,  68,  58 }, {  2, 80, 102, 38 }, 28, 0, FX(6, 20, 28, 44), PAT(6)  },
    { "FOLDED FLUTE",  { ATT_ROSSLER,  54,  62,  54,  48,  44,  54,  20 }, { 14, 90, 114, 60 }, 16, 0, FX(0, 26, 32, 66), PAT(4)  },
    { "CHAOS ORGAN",   { ATT_HALVOR,   58,  68,  80,  34,  42,  76,  34 }, {  2, 86, 116, 42 }, 18, 0, FX(0, 34, 22, 52), PAT(6)  },
    { "BIT CELLULAR",  { ATT_CA_R110,  76, 108,  68,  26,  34,  66,  52 }, {  0, 72,  86, 32 }, 26, 1, FX(6, 18, 30, 38), PAT(13) },
    { "MITOSIS KEYS",  { ATT_GRAY_RD,  60,  66,  52,  28,  42,  74,  26 }, {  0, 84,  76, 60 }, 20, 0, FX(0, 28, 36, 68), PAT(7)  },
    /* 24..25 (+2): Cosmic Horror / Eldritch Monster Presets */
    { "COSMIC:CHAOS NUCLEUS", { ATT_LORENZ,  98,  82,  88,  58,  14, 110,  52 }, { 42, 98, 122, 92 }, 18, 0, FX(4, 42, 44, 82), PAT(13) },
    { "COSMIC:BAKUNAWA",      { ATT_GRAY_RD, 92,  94,  82,  68,  18, 104,  48 }, { 46, 98, 124, 94 }, 16, 1, FX(6, 36, 42, 80), PAT(5)  },
};

static const engine_t ENG_ATTRACTOR = {
    .name       = "ATTRACTOR",
    .page_title = { "ATTRCT", "CHAOS" },
    .edit = {
        { "SYSTEM", F_ENUM, 0, ATT_SYS_N - 1,  0, N_ATTRACTOR_SYSTEM, 0 },
        { "CHAOS",  F_PCT,  0, 127,           62, 0,                  0 },
        { "COUPLE", F_PCT,  0, 127,           48, 0,                  0 },
        { "BIFURC", F_PCT,  0, 127,           52, 0,                  0 },
        { "DAMP",   F_PCT,  0, 127,           38, 0,                  0 },
        { "SYNC",   F_PCT,  0, 127,           78, 0,                  0 },
        { "SPREAD", F_PCT,  0, 127,           54, 0,                  0 },
        { "DRIVE",  F_PCT,  0, 127,           34, 0,                  0 },
    },
    .presets  = ATTRACTOR_PRESETS,
    .npresets = NELEM(ATTRACTOR_PRESETS),
    .knob     = { P_E1, P_E2, P_E3, P_E4 },
    .poly     = ATTRACTOR_POLY,
    .mem      = (uint16_t)sizeof(attractor_mem_t),
    .keep     = 0u,
    .note_on  = attractor_note_on,
    .render   = attractor_render,
};

#endif /* UNLEASHED_ENG_ATTRACTOR_C */
