/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * #82 PLATE-2D (ENG_PLATE_2D, ENGI_PLATE_2D = 82u):
 *   Clean-Room 2D Kirchhoff Stiff-Plate & Circular Drum Membrane FDTD Physical Model (float32)
 *
 *   DSP Architecture:
 *     - Shared coupled 20x20 (400-node) 2D finite-difference wave mesh solving the
 *       Kirchhoff-Love stiff plate + circular drum membrane PDE:
 *         u_tt = c^2 * lap(u) - kappa^2 * lap(lap(u)) - 2*sig0*u_t + sig1 * lap(u_t)
 *     - Strictly CFL-stabilized (2*lam^2 + 16*mu^2 + 8*sig1 <= 0.90) with zero NaN/blowup
 *     - 8 Physical Materials (P_E0):
 *         STEEL, BRONZE, GLASS (rectangular Kirchhoff plates),
 *         MYLAR, CALFSKIN, TAKO (circular Bessel clamped drum membranes),
 *         GONG, CYMBAL (circular semi-free plates with nonlinear von Karman tension bloom)
 *     - Velocity- & STRIKE POS-tracked 2D Gaussian mallet impulse injection + bow/sustain
 *       exciter + per-voice 4-mode pitch-tracked resonant bridge for polyphonic chords
 *     - Smooth bilinear spatial stereo pickup pair (L_pickup, R_pickup) across the 2D mesh
 *     - DC blocker, adaptive RMS leveling, ADAA1 tanh soft limiter & clean headroom
 *
 *   Zero heap allocations, zero libm calls (uses dsp_float.h), NaN/denormal guarded,
 *   native ENG_RENDER_F32 float32 + legacy int32 .render wrapper, sizeof(plate_2d_part_t) <= 34816 B.
 */
#ifndef UNLEASHED_ENG_PLATE_2D_C
#define UNLEASHED_ENG_PLATE_2D_C

#include "../dsp_float.h"
#include "../ul_vapro_wdf.h"
#include "../ul_dsp_compat.h"

#ifndef ENGI_PLATE_2D
#define ENGI_PLATE_2D 82u
#endif

#define P2D_NX            20u
#define P2D_NY            20u
#define P2D_MODES         4u
#define P2D_POLY          NVOICE
#define P2D_MAT_N         10u
#define N_PLATE_2D_PRESETS 44u

enum {
    P2D_MAT_STEEL = 0,
    P2D_MAT_BRONZE,
    P2D_MAT_GLASS,
    P2D_MAT_MYLAR,
    P2D_MAT_CALFSKIN,
    P2D_MAT_GONG,
    P2D_MAT_TAKO,
    P2D_MAT_CYMBAL,
    P2D_MAT_WOODBX,
    P2D_MAT_RATTLE
};

static const char *const N_P2D_MATERIAL[P2D_MAT_N] = {
    "STEEL", "BRONZE", "GLASS", "MYLAR", "CALFSKIN", "GONG", "TAKO", "CYMBAL", "WOODBX", "RATTLE"
};

/* Mode frequency ratios per material family (Kirchhoff plate, circular Bessel membrane, gong/cymbal, wood/jawbone) */
static const float P2D_MODE_RATIOS[P2D_MAT_N][P2D_MODES] = {
    /* STEEL    */ { 1.000f, 2.000f, 2.985f, 4.070f },
    /* BRONZE   */ { 1.000f, 1.500f, 2.000f, 2.756f },
    /* GLASS    */ { 1.000f, 2.120f, 3.310f, 4.620f },
    /* MYLAR    */ { 1.000f, 1.593f, 2.135f, 2.295f },
    /* CALFSKIN */ { 1.000f, 1.575f, 2.090f, 2.260f },
    /* GONG     */ { 1.000f, 1.414f, 1.930f, 2.680f },
    /* TAKO     */ { 1.000f, 1.540f, 2.040f, 2.380f },
    /* CYMBAL   */ { 1.000f, 1.685f, 2.430f, 3.370f },
    /* WOODBX   */ { 1.000f, 1.580f, 2.340f, 3.120f },
    /* RATTLE   */ { 1.000f, 1.720f, 2.630f, 3.840f }
};

typedef struct {
    float   s1[P2D_MODES];
    float   s2[P2D_MODES];
    float   exc_env;
    float   pitch_drop;
    float   bow_ph;
    float   vel01;
    float   dt;
    float   px;
    float   py;
    float   adaa_l_x1, adaa_l_F1;
    float   adaa_r_x1, adaa_r_F1;
    float   helm_s1, helm_s2;
    float   bordon_s1, bordon_s2;
    float   bordon_env;
    float   rattle_env;
    float   fade_l, fade_r;
    float   last_l, last_r;
    uint16_t scrape_left;
    uint16_t scrape_cd;
    uint8_t fade_rem;
    uint8_t inited;
    uint8_t rsv[2];
} plate_2d_vst_t;

typedef struct {
    float           u[P2D_NX][P2D_NY];
    float           u1[P2D_NX][P2D_NY];
    float           lap1[P2D_NX][P2D_NY];
    float           exc_grid[P2D_NX][P2D_NY];
    float           blk_l[CTL];
    float           blk_r[CTL];
    plate_2d_vst_t  v[P2D_POLY];
    ul_tpt_smooth_t sm_stiff;
    ul_tpt_smooth_t sm_damp;
    ul_tpt_smooth_t sm_pos;
    ul_tpt_smooth_t sm_hard;
    ul_tpt_smooth_t sm_inharm;
    ul_tpt_smooth_t sm_pickup;
    ul_tpt_smooth_t sm_wid;
    float           plate_energy;
    float           lead_dt;
    float           rms_env;
    float           env_gate;
    float           max_amp_blk;
    float           plate_fade_l, plate_fade_r;
    float           last_plate_l, last_plate_r;
    float           dc_xl, dc_yl;
    float           dc_xr, dc_yr;
    float           adaa_l_x1, adaa_l_F1;
    float           adaa_r_x1, adaa_r_F1;
    uint32_t        rendered_mask;
    uint32_t        last_blk_id;
    uint32_t        rng;
    uint8_t         last_vi;
    uint8_t         voice_cnt;
    uint8_t         voice_cnt_acc;
    uint8_t         plate_fade_rem;
    uint8_t         lead_vi;
    uint8_t         inited;
} plate_2d_part_t;

_Static_assert(sizeof(plate_2d_part_t) <= 34816u, "PLATE-2D state over 34816 B");
#ifdef ENG_MEM_FITS
ENG_MEM_FITS("PLATE-2D", sizeof(plate_2d_part_t));
#endif

static inline float p2d_clampf(float x, float lo, float hi)
{
    return x < lo ? lo : (x > hi ? hi : x);
}

static inline float p2d_flushf(float x)
{
    if (!(x >= -32.0f && x <= 32.0f))
        return 0.0f;
    return fm_flush(x);
}

static inline float p2d_rng_uni(uint32_t *s)
{
    uint32_t x = *s ? *s : 0x50324432u;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *s = x;
    return (float)(x & 0xFFFFu) * (1.0f / 32768.0f) - 1.0f;
}

/* Boundary geometry helper: circular membrane/gong/cymbal vs rectangular plate */
static inline int p2d_is_circular(uint32_t mat)
{
    return (mat == P2D_MAT_MYLAR || mat == P2D_MAT_CALFSKIN ||
            mat == P2D_MAT_GONG  || mat == P2D_MAT_TAKO || mat == P2D_MAT_CYMBAL ||
            mat == P2D_MAT_RATTLE);
}

static inline int p2d_is_free_rim(uint32_t mat)
{
    return (mat == P2D_MAT_GONG || mat == P2D_MAT_CYMBAL || mat == P2D_MAT_STEEL);
}

static inline int p2d_node_active(uint32_t ix, uint32_t iy, int circular)
{
    if (ix == 0u || ix == P2D_NX - 1u || iy == 0u || iy == P2D_NY - 1u)
        return 0;
    if (!circular)
        return 1;
    float dx = (float)ix - 9.5f;
    float dy = (float)iy - 9.5f;
    return (dx * dx + dy * dy) <= (8.75f * 8.75f);
}

/* Bilinear pickup readout on the 20x20 grid (smooth, zero zipper noise) */
static inline float p2d_sample_grid(const float u[P2D_NX][P2D_NY], float x, float y)
{
    float xc = p2d_clampf(x, 1.0f, (float)(P2D_NX - 2u) - 0.001f);
    float yc = p2d_clampf(y, 1.0f, (float)(P2D_NY - 2u) - 0.001f);
    uint32_t x0 = (uint32_t)xc;
    uint32_t y0 = (uint32_t)yc;
    float fx = xc - (float)x0;
    float fy = yc - (float)y0;
    float a = u[x0][y0]     + fx * (u[x0 + 1u][y0]     - u[x0][y0]);
    float b = u[x0][y0 + 1u] + fx * (u[x0 + 1u][y0 + 1u] - u[x0][y0 + 1u]);
    return a + fy * (b - a);
}

/* Inject a 2D Gaussian mallet velocity impulse onto the grid (zero initial displacement jump) */
static void p2d_inject_strike(plate_2d_part_t *pm, uint32_t mat,
                              float px, float py, float hard01, float amp)
{
    int circular = p2d_is_circular(mat);
    float sigma = 3.10f - 2.25f * hard01; /* 3.10 (soft felt) down to 0.85 (hard metal) */
    float inv_2s2 = 1.0f / (2.0f * sigma * sigma);
    float w[P2D_NX][P2D_NY];
    float energy = 0.0f;
    uint32_t ix, iy;

    for (ix = 1u; ix < P2D_NX - 1u; ix++) {
        for (iy = 1u; iy < P2D_NY - 1u; iy++) {
            if (!p2d_node_active(ix, iy, circular)) {
                w[ix][iy] = 0.0f;
                continue;
            }
            float dx = (float)ix - px;
            float dy = (float)iy - py;
            float g = fm_expf(-(dx * dx + dy * dy) * inv_2s2);
            w[ix][iy] = g;
            energy += g * g;
        }
    }
    float norm = amp / fm_sqrtf(energy > 1e-4f ? energy : 1e-4f);
    for (ix = 1u; ix < P2D_NX - 1u; ix++) {
        for (iy = 1u; iy < P2D_NY - 1u; iy++) {
            if (w[ix][iy] > 0.0f) {
                float dv = w[ix][iy] * norm;
                pm->u[ix][iy]  = p2d_clampf(pm->u[ix][iy]  + 0.35f * dv, -4.0f, 4.0f);
                pm->u1[ix][iy] = p2d_clampf(pm->u1[ix][iy] - 0.65f * dv, -4.0f, 4.0f);
            }
        }
    }
}

/* Step the shared 20x20 2D Kirchhoff Stiff-Plate / Drum Membrane FDTD PDE by 1 sample */
static void p2d_step_mesh(plate_2d_part_t *pm, uint32_t mat, float lam2, float mu2,
                          float sig0, float sig1, float inharm01,
                          float lx, float ly, float rx, float ry,
                          float *out_l, float *out_r)
{
    float lap[P2D_NX][P2D_NY];
    int circular = p2d_is_circular(mat);
    float edge_refl = p2d_is_free_rim(mat) ? 0.42f : 0.0f;
    uint32_t ix, iy;

    /* Nonlinear von Karman tension modulation from plate energy (authentic gong/taiko bloom) */
    float tension_mod = 1.0f + inharm01 * 0.45f * p2d_clampf(pm->plate_energy, 0.0f, 1.5f);
    float lam2_e = lam2 * tension_mod;
    float mu2_e  = mu2;
    float sig1_e = sig1;

    /* Strict CFL stability enforcement: 2*lam^2 + 16*mu^2 + 8*sig1 <= 0.90 */
    float stab = 2.0f * lam2_e + 16.0f * mu2_e + 8.0f * sig1_e;
    if (stab > 0.90f) {
        float sc = 0.90f / stab;
        lam2_e *= sc;
        mu2_e  *= sc;
        sig1_e *= sc;
    }

    /* Apply boundary reflection for semi-free plates vs clamped membranes */
    if (edge_refl > 0.0f) {
        for (ix = 1u; ix < P2D_NX - 1u; ix++) {
            pm->u[ix][0]           = edge_refl * pm->u[ix][1];
            pm->u[ix][P2D_NY - 1u] = edge_refl * pm->u[ix][P2D_NY - 2u];
        }
        for (iy = 1u; iy < P2D_NY - 1u; iy++) {
            pm->u[0][iy]           = edge_refl * pm->u[1][iy];
            pm->u[P2D_NX - 1u][iy] = edge_refl * pm->u[P2D_NX - 2u][iy];
        }
    }

    /* Pass 1: 5-point discrete Laplacian */
    for (ix = 0u; ix < P2D_NX; ix++) {
        for (iy = 0u; iy < P2D_NY; iy++) {
            if (!p2d_node_active(ix, iy, circular)) {
                lap[ix][iy] = 0.0f;
            } else {
                lap[ix][iy] = pm->u[ix + 1u][iy] + pm->u[ix - 1u][iy]
                            + pm->u[ix][iy + 1u] + pm->u[ix][iy - 1u]
                            - 4.0f * pm->u[ix][iy];
            }
        }
    }

    /* Pass 2: Biharmonic operator + Stormer-Verlet update + thermoelastic damping */
    float inv_1p_s0 = 1.0f / (1.0f + sig0);
    float one_m_s0  = 1.0f - sig0;
    float e_sum = 0.0f;

    for (ix = 1u; ix < P2D_NX - 1u; ix++) {
        for (iy = 1u; iy < P2D_NY - 1u; iy++) {
            if (!p2d_node_active(ix, iy, circular)) {
                pm->u[ix][iy]    = 0.0f;
                pm->u1[ix][iy]   = 0.0f;
                pm->lap1[ix][iy] = 0.0f;
                pm->exc_grid[ix][iy] = 0.0f;
                continue;
            }
            float l0  = lap[ix][iy];
            float bih = lap[ix + 1u][iy] + lap[ix - 1u][iy]
                      + lap[ix][iy + 1u] + lap[ix][iy - 1u]
                      - 4.0f * l0;
            float ld  = l0 - pm->lap1[ix][iy];
            float u0  = pm->u[ix][iy];
            float un  = (2.0f * u0 - one_m_s0 * pm->u1[ix][iy]
                      + lam2_e * l0 - mu2_e * bih + sig1_e * ld
                      + pm->exc_grid[ix][iy]) * inv_1p_s0;

            pm->exc_grid[ix][iy] = 0.0f;
            un = p2d_clampf(un, -5.0f, 5.0f);
            pm->u1[ix][iy]   = u0;
            pm->u[ix][iy]    = p2d_flushf(un);
            pm->lap1[ix][iy] = p2d_flushf(l0);
            e_sum += un * un;
        }
    }

    pm->plate_energy += 0.015f * (e_sum * (1.0f / 64.0f) - pm->plate_energy);
    *out_l = p2d_sample_grid(pm->u, lx, ly);
    *out_r = p2d_sample_grid(pm->u, rx, ry);
}

static void plate_2d_note_on(track_t *t, voice_t *v)
{
    uint32_t ti = (uint32_t)(t - trk);
    uint32_t vi = (uint32_t)(v - t->v);
    plate_2d_part_t *pm;
    plate_2d_vst_t *vs;
    const int16_t *p = t->p;

    if (ti >= NPART)
        ti %= NPART;
    if (vi >= P2D_POLY)
        return;

    pm = (plate_2d_part_t *)ENG_MEM(ti);
    if (!pm->inited) {
        memset(pm, 0, sizeof *pm);
        pm->inited = 1u;
        pm->rng = 0x50324432u ^ (ti * 2654435761u);
        pm->last_blk_id = ul_blk_id - 1u;
        pm->lead_vi = (uint8_t)vi;
        pm->lead_dt = 261.63f / (float)FS;
        ul_tpt_smooth_snap(&pm->sm_stiff,  (float)clamp(p[P_E1], 0, 127) * (1.0f / 127.0f));
        ul_tpt_smooth_snap(&pm->sm_damp,   (float)clamp(p[P_E2], 0, 127) * (1.0f / 127.0f));
        ul_tpt_smooth_snap(&pm->sm_pos,    (float)clamp(p[P_E3], 0, 127) * (1.0f / 127.0f));
        ul_tpt_smooth_snap(&pm->sm_hard,   (float)clamp(p[P_E4], 0, 127) * (1.0f / 127.0f));
        ul_tpt_smooth_snap(&pm->sm_inharm, (float)clamp(p[P_E5], 0, 127) * (1.0f / 127.0f));
        ul_tpt_smooth_snap(&pm->sm_pickup, (float)clamp(p[P_E6], 0, 127) * (1.0f / 127.0f));
        ul_tpt_smooth_snap(&pm->sm_wid,    (float)clamp(p[P_E7], 0, 127) * (1.0f / 127.0f));
    }
    pm->lead_vi = (uint8_t)vi;

    vs = &pm->v[vi];
    if (!vs->inited) {
        memset(vs, 0, sizeof *vs);
        vs->inited = 1u;
        vs->fade_rem = 0u;
    } else {
        uint32_t k;
        vs->fade_l = vs->last_l;
        vs->fade_r = vs->last_r;
        vs->fade_rem = 64u;
        for (k = 0u; k < P2D_MODES; k++) {
            vs->s1[k] = 0.0f;
            vs->s2[k] = 0.0f;
        }
        vs->helm_s1 = 0.0f;
        vs->helm_s2 = 0.0f;
        vs->bordon_s1 = 0.0f;
        vs->bordon_s2 = 0.0f;
        vs->adaa_l_x1 = 0.0f;
        vs->adaa_l_F1 = 0.0f;
        vs->adaa_r_x1 = 0.0f;
        vs->adaa_r_F1 = 0.0f;
    }

    uint32_t mat   = (uint32_t)clamp(p[P_E0], 0, (int)P2D_MAT_N - 1);
    float pos01    = (float)clamp(p[P_E3], 0, 127) * (1.0f / 127.0f);
    float hard01   = (float)clamp(p[P_E4], 0, 127) * (1.0f / 127.0f);
    float vel01    = p2d_clampf((float)v->vel * (1.0f / 127.0f), 0.14f, 1.0f);

    /* Velocity-dependent strike offset across the 2D plate */
    float pos_v = p2d_clampf(pos01 + (vel01 - 0.6f) * 0.14f, 0.0f, 1.0f);
    float voice_jit = ((float)(vi & 3u) - 1.5f) * 0.45f;
    vs->px = p2d_clampf(9.5f - 5.2f * pos_v + voice_jit, 2.5f, 16.5f);
    vs->py = p2d_clampf(9.5f + 4.4f * pos_v - voice_jit * 0.7f, 2.5f, 16.5f);

    uint32_t b_inc = pitch_inc((uint32_t)clamp(v->pitch_cur, 0, 2047));
    vs->dt = p2d_clampf((float)b_inc * (1.0f / 4294967296.0f), 1e-5f, 0.42f);
    {
        float dt_mesh = p2d_clampf(vs->dt, 0.0005f, 0.16f);
        uint32_t other_held = 0u;
        uint32_t k;
        for (k = 0u; k < P2D_POLY; k++) {
            if (k != vi && t->v[k].active && t->v[k].stage != 0u && t->v[k].gate)
                other_held++;
        }
        if (pm->plate_energy < 1e-4f) {
            pm->lead_dt = dt_mesh;
        } else {
            int is_mono = (p[P_VOICE] == V_MONO || p[P_VOICE] == V_LEGATO);
            int staccato_retrig = (other_held == 0u);
            int big_jump = (dt_mesh > pm->lead_dt * 1.12f) || (pm->lead_dt > dt_mesh * 1.12f);
            if (staccato_retrig || is_mono || big_jump) {
                uint32_t gx, gy;
                pm->plate_fade_l = pm->last_plate_l;
                pm->plate_fade_r = pm->last_plate_r;
                pm->plate_fade_rem = 64u;
                for (gx = 0u; gx < P2D_NX; gx++) {
                    for (gy = 0u; gy < P2D_NY; gy++) {
                        pm->u[gx][gy]    *= 0.35f;
                        pm->u1[gx][gy]   *= 0.35f;
                        pm->lap1[gx][gy] *= 0.35f;
                    }
                }
                pm->plate_energy *= 0.1225f;
                pm->lead_dt = dt_mesh;
            }
        }
    }

    vs->vel01 = vel01;
    vs->exc_env = 1.0f;
    vs->pitch_drop = (mat == P2D_MAT_TAKO || mat == P2D_MAT_CALFSKIN || mat == P2D_MAT_GONG ||
                      mat == P2D_MAT_WOODBX || mat == P2D_MAT_RATTLE) ? 1.0f : 0.0f;
    vs->bow_ph = (float)(vi & 7u) * 0.125f;

    if (mat == P2D_MAT_WOODBX) {
        vs->bordon_env = vel01 * (0.20f + 0.80f * pos01);
        vs->rattle_env = 0.0f;
        vs->scrape_left = 0u;
    } else if (mat == P2D_MAT_RATTLE) {
        float inharm01 = (float)clamp(p[P_E5], 0, 127) * (1.0f / 127.0f);
        vs->bordon_env = 0.0f;
        if (inharm01 >= 0.72f && pos01 >= 0.65f) {
            vs->scrape_left = (uint16_t)(8u + (uint32_t)(inharm01 * 8.0f));
            vs->scrape_cd = 1u;
            vs->rattle_env = 0.85f * vel01;
        } else if (inharm01 >= 0.30f) {
            vs->scrape_left = 0u;
            vs->scrape_cd = 0u;
            vs->rattle_env = (0.45f + 0.55f * inharm01) * vel01;
        } else {
            vs->scrape_left = 0u;
            vs->scrape_cd = 0u;
            vs->rattle_env = 0.0f;
        }
    } else {
        vs->bordon_env = 0.0f;
        vs->rattle_env = 0.0f;
        vs->scrape_left = 0u;
    }

    /* Inject physical mallet impulse directly into the shared 20x20 2D FDTD plate */
    float strike_amp = 0.85f * vel01;
    if (p[P_ATK] > 20)
        strike_amp /= (1.0f + 0.04f * (float)(p[P_ATK] - 20));
    if (pm->voice_cnt >= 4u)
        strike_amp *= 0.80f;
    pm->rendered_mask = 0u;
    p2d_inject_strike(pm, mat, vs->px, vs->py, hard01, strike_amp);
}

static void plate_2d_render_f32(track_t *t, voice_t *v, float *out_l, float *out_r, uint32_t n, const vmod_t *m)
{
    uint32_t ti = (uint32_t)(t - trk);
    uint32_t vi = (uint32_t)(v - t->v);
    plate_2d_part_t *pm;
    plate_2d_vst_t *vs;
    const int16_t *p = t->p;
    float fs = (float)FS;
    float inv_fs = 1.0f / fs;
    uint32_t i, k;

    if (!out_l || !out_r || n == 0u || n > CTL || vi >= P2D_POLY)
        return;
    if (ti >= NPART)
        ti %= NPART;

    pm = (plate_2d_part_t *)ENG_MEM(ti);
    vs = &pm->v[vi];
    if (!pm->inited || !vs->inited)
        plate_2d_note_on(t, v);

    uint32_t mat   = (uint32_t)clamp(p[P_E0], 0, (int)P2D_MAT_N - 1);
    float cut_mod  = m ? ((float)m->cutoff * (1.0f / (127.0f * 256.0f))) : 0.0f;
    float shp_mod  = m ? ((float)(m->shape - (64 << 8)) * (0.45f / 16384.0f)) : 0.0f;

    float stiff_tgt  = p2d_clampf((float)clamp(p[P_E1], 0, 127) * (1.0f / 127.0f) + shp_mod, 0.0f, 1.0f);
    float damp_tgt   = p2d_clampf((float)clamp(p[P_E2], 0, 127) * (1.0f / 127.0f), 0.0f, 1.0f);
    float pos_tgt    = p2d_clampf((float)clamp(p[P_E3], 0, 127) * (1.0f / 127.0f), 0.0f, 1.0f);
    float hard_tgt   = p2d_clampf((float)clamp(p[P_E4], 0, 127) * (1.0f / 127.0f) + cut_mod * 0.45f, 0.0f, 1.0f);
    float inharm_tgt = p2d_clampf((float)clamp(p[P_E5], 0, 127) * (1.0f / 127.0f), 0.0f, 1.0f);
    float pickup_tgt = p2d_clampf((float)clamp(p[P_E6], 0, 127) * (1.0f / 127.0f), 0.0f, 1.0f);
    float wid_tgt    = (p[P_VOICE] == V_MONO) ? 0.0f : p2d_clampf((float)clamp(p[P_E7], 0, 127) * (1.0f / 127.0f), 0.0f, 1.0f);

    uint32_t base_inc = (m && m->inc) ? m->inc : pitch_inc((uint32_t)clamp(v->pitch_cur, 0, 2047));
    if (base_inc == 0u)
        base_inc = 1u;
    float dt_v = p2d_clampf((float)base_inc * (1.0f / 4294967296.0f), 1e-5f, 0.42f);
    vs->dt = dt_v;

    float amp0 = m ? ((float)m->amp0 * (1.0f / 32768.0f)) : 1.0f;
    float amp1 = m ? ((float)m->amp1 * (1.0f / 32768.0f)) : 1.0f;
    float d_amp = (amp1 - amp0) / (float)n;

    float sus01 = (float)clamp(p[P_SUS], 0, 127) * (1.0f / 127.0f);
    float dec01 = (float)clamp(p[P_DEC], 0, 127) * (1.0f / 127.0f);
    int is_perc_mat = (mat == P2D_MAT_MYLAR || mat == P2D_MAT_CALFSKIN ||
                       mat == P2D_MAT_TAKO  || mat == P2D_MAT_CYMBAL ||
                       mat == P2D_MAT_WOODBX || mat == P2D_MAT_RATTLE);

    /* Detect new audio block across active voices */
    int new_block = (!ul_in_steal_fade) &&
                    ((pm->rendered_mask == 0u) ||
                     (pm->last_blk_id != ul_blk_id) ||
                     ((pm->rendered_mask & (1u << vi)) != 0u));

    if (new_block) {
        pm->rendered_mask = 0u;
        pm->last_blk_id = ul_blk_id;
        pm->voice_cnt = pm->voice_cnt_acc > 0u ? pm->voice_cnt_acc : 1u;
        pm->voice_cnt_acc = 0u;
        {
            float lead_dt_v = dt_v;
            if (pm->lead_vi != vi && pm->lead_vi < P2D_POLY && t->v[pm->lead_vi].active && pm->v[pm->lead_vi].inited) {
                uint32_t l_inc = pitch_inc((uint32_t)clamp(t->v[pm->lead_vi].pitch_cur, 0, 2047));
                if (l_inc == 0u)
                    l_inc = 1u;
                lead_dt_v = p2d_clampf((float)l_inc * (1.0f / 4294967296.0f), 1e-5f, 0.42f);
            }
            float dt_target = p2d_clampf(lead_dt_v, 0.0005f, 0.16f);
            if (pm->plate_energy < 1e-4f)
                pm->lead_dt = dt_target;
            else
                pm->lead_dt += 0.008f * (dt_target - pm->lead_dt);
        }

        float g_sm = ul_tpt_smooth_G(90.0f, fs / (float)n);
        float stiff_c  = ul_tpt_smooth_step(&pm->sm_stiff,  stiff_tgt,  g_sm);
        float damp_c   = ul_tpt_smooth_step(&pm->sm_damp,   damp_tgt,   g_sm);
        float pos_c    = ul_tpt_smooth_step(&pm->sm_pos,    pos_tgt,    g_sm);
        float hard_c   = ul_tpt_smooth_step(&pm->sm_hard,   hard_tgt,   g_sm);
        float inharm_c = ul_tpt_smooth_step(&pm->sm_inharm, inharm_tgt, g_sm);
        float pick_c   = ul_tpt_smooth_step(&pm->sm_pickup, pickup_tgt, g_sm);
        float wid_c    = ul_tpt_smooth_step(&pm->sm_wid,    wid_tgt,    g_sm);
        (void)pos_c;
        (void)hard_c;

        /* Tune 20x20 2D FDTD mesh to primary pitch & material physics */
        float omega1 = FM_TWO_PI * p2d_clampf(pm->lead_dt, 0.0005f, 0.16f);
        float mu_max = 0.055f * (0.15f + 0.85f * stiff_c);
        if (mat == P2D_MAT_MYLAR || mat == P2D_MAT_CALFSKIN || mat == P2D_MAT_TAKO)
            mu_max *= 0.20f; /* Membranes have low bending stiffness */
        float mu2 = mu_max * mu_max;
        if (0.00371f * mu2 > 0.65f * omega1 * omega1)
            mu2 = (0.65f * omega1 * omega1) / 0.00371f;
        float lam2 = p2d_clampf((omega1 * omega1 - 0.00371f * mu2) * (1.0f / 0.0609f), 0.0003f, 0.41f);

        /* Material-dependent global + thermoelastic HF damping */
        float mat_damp = (mat == P2D_MAT_CALFSKIN || mat == P2D_MAT_TAKO) ? 0.78f
                       : (mat == P2D_MAT_MYLAR)                            ? 0.75f
                       : (mat == P2D_MAT_WOODBX)                           ? 0.80f
                       : (mat == P2D_MAT_RATTLE)                           ? 0.84f
                       : (mat == P2D_MAT_GLASS || mat == P2D_MAT_STEEL)    ? 0.45f : 0.65f;
        float sig0 = (0.00005f + 0.0010f * damp_c * damp_c) * mat_damp;
        float sig1 = (0.00008f + 0.0022f * damp_c) * mat_damp;

        /* Spatial pickup pair (L_pickup, R_pickup) smoothly swept by PICKUP & STEREO W */
        float lx = 7.2f - 3.8f * pick_c;
        float ly = 8.4f - 3.6f * pick_c;
        float rx = 11.8f + 3.8f * pick_c;
        float ry = 10.6f + 3.6f * pick_c;

        float env_tgt = fm_maxf(pm->max_amp_blk, fm_maxf(amp0, amp1));
        pm->max_amp_blk = 0.0f;

        for (i = 0u; i < n; i++) {
            float pl, pr;
            p2d_step_mesh(pm, mat, lam2, mu2, sig0, sig1, inharm_c, lx, ly, rx, ry, &pl, &pr);

            float mid = 0.5f * (pl + pr);
            float sid = 0.5f * (pl - pr) * wid_c;
            float sl = mid + sid;
            float sr = mid - sid;

            float eg_rate = (env_tgt > pm->env_gate) ? 0.035f : 0.0045f;
            pm->env_gate += eg_rate * (env_tgt - pm->env_gate);

            float sq = 0.5f * (sl * sl + sr * sr);
            pm->rms_env += 0.0012f * (sq - pm->rms_env);
            if (pm->rms_env < 0.045f)
                pm->rms_env = 0.045f;
            float rms_cur = fm_sqrtf(pm->rms_env);
            float agc_g = p2d_clampf(0.62f / (0.06f + rms_cur), 0.75f, 1.85f);

            float in_l = sl * agc_g;
            float in_r = sr * agc_g;

            float dcl = in_l - pm->dc_xl + 0.9960f * pm->dc_yl;
            pm->dc_xl = in_l;
            pm->dc_yl = dcl;
            float dcr = in_r - pm->dc_xr + 0.9960f * pm->dc_yr;
            pm->dc_xr = in_r;
            pm->dc_yr = dcr;

            float sat_l = fm_tanh_adaa1(dcl * 1.20f, &pm->adaa_l_x1, &pm->adaa_l_F1);
            float sat_r = fm_tanh_adaa1(dcr * 1.20f, &pm->adaa_r_x1, &pm->adaa_r_F1);

            float out_s_l = sat_l * pm->env_gate;
            float out_s_r = sat_r * pm->env_gate;
            if (pm->plate_fade_rem > 0u) {
                float a = (float)pm->plate_fade_rem * (1.0f / 64.0f);
                out_s_l = out_s_l * (1.0f - a) + pm->plate_fade_l * a;
                out_s_r = out_s_r * (1.0f - a) + pm->plate_fade_r * a;
                pm->plate_fade_rem--;
            }
            pm->blk_l[i] = out_s_l;
            pm->blk_r[i] = out_s_r;
            pm->last_plate_l = out_s_l;
            pm->last_plate_r = out_s_r;
        }

        pm->dc_xl = p2d_flushf(pm->dc_xl);
        pm->dc_yl = p2d_flushf(pm->dc_yl);
        pm->dc_xr = p2d_flushf(pm->dc_xr);
        pm->dc_yr = p2d_flushf(pm->dc_yr);
        pm->rms_env = p2d_flushf(pm->rms_env);
        pm->env_gate = p2d_flushf(pm->env_gate);
    }

    if (!ul_in_steal_fade) {
        pm->rendered_mask |= (1u << vi);
        pm->last_vi = (uint8_t)vi;
        pm->voice_cnt_acc++;
        if (amp1 > pm->max_amp_blk) pm->max_amp_blk = amp1;
        if (amp0 > pm->max_amp_blk) pm->max_amp_blk = amp0;
    }

    /* Polyphonic shared-plate headroom compensation (1.00 for 1V, ~0.62 for 4V chord) */
    uint32_t active_n = pm->voice_cnt > 0u ? pm->voice_cnt : 1u;
    if (pm->voice_cnt_acc > active_n) active_n = pm->voice_cnt_acc;
    float poly_norm = 1.0f / fm_sqrtf(0.45f + 0.55f * (float)active_n);

    /* Per-voice 4-mode polyphonic plate/membrane bridge coupled into the shared 20x20 mesh */
    uint32_t ix_v = (uint32_t)p2d_clampf(vs->px, 2.0f, 17.0f);
    uint32_t iy_v = (uint32_t)p2d_clampf(vs->py, 2.0f, 17.0f);
    float exc_dec = fm_expf(-inv_fs / (0.018f + 0.028f * (1.0f - hard_tgt)));
    float drop_dec = fm_expf(-inv_fs / 0.065f);
    float plate_mix = is_perc_mat ? 0.58f : 0.44f;
    float modal_mix = is_perc_mat ? 0.62f : 0.60f;
    float pan_s = ((vi & 1u) ? 1.0f : -1.0f) * wid_tgt * 0.36f;

    /* Precompute frequency-normalized 4-mode SVF coeffs for this voice */
    float mg[P2D_MODES], ma1[P2D_MODES], mk[P2D_MODES];
    float drop_amt = (mat == P2D_MAT_TAKO) ? 0.48f : (mat == P2D_MAT_CALFSKIN) ? 0.24f : (mat == P2D_MAT_GONG) ? 0.14f : 0.0f;
    float drop_mul = 1.0f + drop_amt * vs->pitch_drop;
    float r_q_avg = 0.0f;
    for (k = 0u; k < P2D_MODES; k++) {
        float ratio = P2D_MODE_RATIOS[mat][k];
        /* Stiffness & inharmonicity stretch upper modes quadratically */
        float stretch = 1.0f + (float)(k * k) * (0.025f * stiff_tgt + 0.055f * inharm_tgt);
        float dt_m = dt_v * ratio * stretch * drop_mul;
        if (dt_m > 0.43f)
            dt_m = 0.43f;
        float g = fm_tanf(FM_PI * dt_m);
        float tau_m = (1.15f + 2.00f * (1.0f - 0.50f * damp_tgt) * (0.45f + 0.55f * dec01))
                    / (1.0f + 0.34f * (float)k * (0.4f + 0.6f * damp_tgt));
        float r_q = p2d_clampf(1.0f / (FM_PI * dt_m * fs * tau_m), 0.00024f, 0.045f);
        mg[k]  = g;
        mk[k]  = r_q;
        ma1[k] = 1.0f / (1.0f + g * (g + r_q));
        r_q_avg += r_q;
    }
    r_q_avg *= 0.25f;

    float vfs_scale_out = (float)VOICE_FS * (1.0f / 32768.0f) * 0.49f;

    /* Afro-Peruvian physical acoustics precomputed parameters for WOODBX & RATTLE */
    float bordon_dec = fm_expf(-inv_fs / (0.075f + 0.130f * (1.0f - damp_tgt)));
    float rattle_dec = fm_expf(-inv_fs / (0.095f + 0.145f * dec01 * (1.0f - 0.35f * damp_tgt)));
    float bordon_amt = 0.0f, helm_mix = 0.0f;
    float gh_base = 0.0f, rh_base = 0.24f, a1h_base = 1.0f;
    float gb_wire = 0.0f, rb_wire = 0.42f, a1b_wire = 1.0f;
    if (mat == P2D_MAT_WOODBX) {
        float f_helm = 74.0f + 32.0f * (1.0f - pos_tgt) + 12.0f * stiff_tgt;
        float dt_h = p2d_clampf(f_helm * inv_fs, 0.001f, 0.025f);
        gh_base = fm_tanf(FM_PI * dt_h);
        rh_base = 0.18f + 0.14f * damp_tgt;
        a1h_base = 1.0f / (1.0f + gh_base * (gh_base + rh_base));
        helm_mix = (0.35f + 0.65f * (1.0f - pos_tgt)) * (1.0f - 0.40f * stiff_tgt) * 0.75f;
        bordon_amt = p2d_clampf((pos_tgt - 0.22f) * 1.25f, 0.0f, 1.0f)
                   * (0.35f + 0.65f * (1.0f - 0.55f * damp_tgt))
                   * (0.40f + 0.60f * inharm_tgt);
        float dt_b = p2d_clampf((2500.0f + 1600.0f * hard_tgt) * inv_fs, 0.01f, 0.25f);
        gb_wire = fm_tanf(FM_PI * dt_b);
        rb_wire = 0.42f;
        a1b_wire = 1.0f / (1.0f + gb_wire * (gb_wire + rb_wire));
    } else if (mat == P2D_MAT_RATTLE) {
        float f_gourd = 80.0f + 28.0f * stiff_tgt;
        float dt_h = p2d_clampf(f_gourd * inv_fs, 0.001f, 0.025f);
        gh_base = fm_tanf(FM_PI * dt_h);
        rh_base = 0.20f + 0.12f * damp_tgt;
        a1h_base = 1.0f / (1.0f + gh_base * (gh_base + rh_base));
        helm_mix = (inharm_tgt < 0.30f && pos_tgt < 0.45f) ? 0.72f * (1.0f - inharm_tgt * 2.5f) : 0.0f;
        float dt_b = p2d_clampf((1800.0f + 1400.0f * hard_tgt) * inv_fs, 0.01f, 0.25f);
        gb_wire = fm_tanf(FM_PI * dt_b);
        rb_wire = 0.34f;
        a1b_wire = 1.0f / (1.0f + gb_wire * (gb_wire + rb_wire));
    }

    for (i = 0u; i < n; i++) {
        float amp_cur = amp0 + d_amp * (float)i;
        float g_voice = amp_cur * vfs_scale_out;

        /* Strike impulse + gentle bow/sustain harmonic driver when SUS > 0.72 (Q-compensated) */
        float n_tap = p2d_rng_uni(&pm->rng);
        float mallet_gain = 1.85f + 0.85f * damp_tgt;
        float mallet_exc = vs->exc_env * mallet_gain * (0.68f + 0.32f * hard_tgt * n_tap);
        vs->exc_env *= exc_dec;
        vs->pitch_drop *= drop_dec;

        float rattle_pulse = 0.0f;
        if (mat == P2D_MAT_RATTLE) {
            if (vs->scrape_left > 0u) {
                if (vs->scrape_cd > 0u) {
                    vs->scrape_cd--;
                } else {
                    rattle_pulse += (0.55f + 0.55f * hard_tgt) * vs->vel01;
                    vs->scrape_left--;
                    uint32_t base_gap = (uint32_t)(420.0f + 340.0f * (1.0f - pos_tgt));
                    int32_t j_gap = (int32_t)(n_tap * 110.0f);
                    vs->scrape_cd = (uint16_t)clamp((int32_t)base_gap + j_gap, 180, 1100);
                }
            }
            if (vs->rattle_env > 0.004f) {
                float u_rnd = 0.5f * (p2d_rng_uni(&pm->rng) + 1.0f);
                float prob = (0.014f + 0.042f * inharm_tgt) * vs->rattle_env;
                if (u_rnd < prob) {
                    rattle_pulse += (0.40f + 0.55f * hard_tgt) * vs->rattle_env * (n_tap >= 0.0f ? 1.0f : -0.85f);
                }
                vs->rattle_env *= rattle_dec;
            }
        }

        float bow_exc = 0.0f;
        if (sus01 > 0.72f && v->gate) {
            vs->bow_ph += dt_v;
            if (vs->bow_ph >= 1.0f) vs->bow_ph -= 1.0f;
            float bow_drv = (sus01 - 0.72f) * (1.0f / 0.28f);
            float fric = fm_sin_turns(vs->bow_ph) + 0.22f * fm_sin_turns(vs->bow_ph * 2.0f) + 0.05f * n_tap;
            bow_exc = fric * bow_drv * (0.0022f + 1.65f * r_q_avg) * (0.65f + 0.35f * hard_tgt);
        }

        float exc_in = (mallet_exc + bow_exc) * vs->vel01 + rattle_pulse * 0.55f;
        /* Feed modal/bow coupling into shared 20x20 FDTD plate */
        pm->exc_grid[ix_v][iy_v] = p2d_clampf(pm->exc_grid[ix_v][iy_v] + exc_in * 0.14f, -0.5f, 0.5f);

        float mod_sum = 0.0f;
        for (k = 0u; k < P2D_MODES; k++) {
            /* Strike position controls even/odd modal balance */
            float mode_w = (k == 0u) ? 1.0f : (0.34f + 0.55f * pos_tgt) * (1.0f / (1.0f + 0.45f * (float)k));
            if (k >= 2u && hard_tgt < 0.3f)
                mode_w *= (0.4f + 2.0f * hard_tgt);
            float v3 = exc_in * mode_w - vs->s2[k];
            float v1 = ma1[k] * vs->s1[k] + mg[k] * ma1[k] * v3;
            float v2 = vs->s2[k] + mg[k] * v1;
            vs->s1[k] = p2d_clampf(2.0f * v1 - vs->s1[k], -4.0f, 4.0f);
            vs->s2[k] = p2d_clampf(2.0f * v2 - vs->s2[k], -4.0f, 4.0f);
            mod_sum += v1;
        }

        if (mat == P2D_MAT_WOODBX) {
            /* Rear sound-hole Helmholtz bass resonator (~74-118 Hz body thump) */
            float h_drv = exc_in * (0.65f + 0.35f * (1.0f - pos_tgt));
            float hv3 = h_drv - vs->helm_s2;
            float hv1 = a1h_base * vs->helm_s1 + gh_base * a1h_base * hv3;
            float hv2 = vs->helm_s2 + gh_base * hv1;
            vs->helm_s1 = p2d_clampf(2.0f * hv1 - vs->helm_s1, -4.0f, 4.0f);
            vs->helm_s2 = p2d_clampf(2.0f * hv2 - vs->helm_s2, -4.0f, 4.0f);
            mod_sum += hv1 * helm_mix;

            /* Controllable bordon snare buzz / HF wire rattle */
            if (bordon_amt > 0.001f) {
                float p_vel = fabsf(mod_sum) + 0.35f * vs->bordon_env;
                float wire_in = (p_vel > 0.025f) ? (p_vel - 0.025f) * n_tap * (0.55f + 0.75f * vs->vel01) : 0.0f;
                float bv3 = wire_in - vs->bordon_s2;
                float bv1 = a1b_wire * vs->bordon_s1 + gb_wire * a1b_wire * bv3;
                float bv2 = vs->bordon_s2 + gb_wire * bv1;
                vs->bordon_s1 = p2d_clampf(2.0f * bv1 - vs->bordon_s1, -4.0f, 4.0f);
                vs->bordon_s2 = p2d_clampf(2.0f * bv2 - vs->bordon_s2, -4.0f, 4.0f);
                mod_sum += bv1 * bordon_amt * 1.15f;
            }
            vs->bordon_env *= bordon_dec;
        } else if (mat == P2D_MAT_RATTLE) {
            if (helm_mix > 0.001f) {
                float hv3 = exc_in - vs->helm_s2;
                float hv1 = a1h_base * vs->helm_s1 + gh_base * a1h_base * hv3;
                float hv2 = vs->helm_s2 + gh_base * hv1;
                vs->helm_s1 = p2d_clampf(2.0f * hv1 - vs->helm_s1, -4.0f, 4.0f);
                vs->helm_s2 = p2d_clampf(2.0f * hv2 - vs->helm_s2, -4.0f, 4.0f);
                mod_sum += hv1 * helm_mix;
            }
            if (inharm_tgt >= 0.25f) {
                float bv3 = rattle_pulse * 1.45f - vs->bordon_s2;
                float bv1 = a1b_wire * vs->bordon_s1 + gb_wire * a1b_wire * bv3;
                float bv2 = vs->bordon_s2 + gb_wire * bv1;
                vs->bordon_s1 = p2d_clampf(2.0f * bv1 - vs->bordon_s1, -4.0f, 4.0f);
                vs->bordon_s2 = p2d_clampf(2.0f * bv2 - vs->bordon_s2, -4.0f, 4.0f);
                mod_sum += bv1 * 0.78f;
            }
        }

        float ml = fm_tanh_adaa1(mod_sum * (1.0f + pan_s) * 0.95f, &vs->adaa_l_x1, &vs->adaa_l_F1);
        float mr = fm_tanh_adaa1(mod_sum * (1.0f - pan_s) * 0.95f, &vs->adaa_r_x1, &vs->adaa_r_F1);

        float v_l = p2d_clampf(ml * modal_mix * poly_norm * g_voice, -0.40f, 0.40f);
        float v_r = p2d_clampf(mr * modal_mix * poly_norm * g_voice, -0.40f, 0.40f);
        if (vs->fade_rem > 0u) {
            float a = (float)vs->fade_rem * (1.0f / 64.0f);
            v_l = v_l * (1.0f - a) + vs->fade_l * a;
            v_r = v_r * (1.0f - a) + vs->fade_r * a;
            vs->fade_rem--;
        }
        vs->last_l = v_l;
        vs->last_r = v_r;

        float p_l = new_block ? p2d_clampf(pm->blk_l[i] * plate_mix * vfs_scale_out, -0.40f, 0.40f) : 0.0f;
        float p_r = new_block ? p2d_clampf(pm->blk_r[i] * plate_mix * vfs_scale_out, -0.40f, 0.40f) : 0.0f;

        out_l[i] += p2d_clampf(p_l + v_l, -0.42f, 0.42f);
        out_r[i] += p2d_clampf(p_r + v_r, -0.42f, 0.42f);
    }

    for (k = 0u; k < P2D_MODES; k++) {
        vs->s1[k] = p2d_flushf(vs->s1[k]);
        vs->s2[k] = p2d_flushf(vs->s2[k]);
    }
    vs->helm_s1   = p2d_flushf(vs->helm_s1);
    vs->helm_s2   = p2d_flushf(vs->helm_s2);
    vs->bordon_s1 = p2d_flushf(vs->bordon_s1);
    vs->bordon_s2 = p2d_flushf(vs->bordon_s2);
    vs->bordon_env = p2d_flushf(vs->bordon_env);
    vs->rattle_env = p2d_flushf(vs->rattle_env);
}

static void plate_2d_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    float fl[CTL], fr[CTL];
    int32_t *vside = ul_voice_side_ptr();
    int has_side = 0;
    uint32_t i;

    if (!out || n == 0u || n > CTL)
        return;
    for (i = 0u; i < n; i++)
        fl[i] = fr[i] = 0.0f;
    plate_2d_render_f32(t, v, fl, fr, n, m);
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

/* 44 Curated World Percussion, Melodic Plate, Physical Membrane, Afro-Peruvian & Andean Presets (ZERO "INIT"):
 * {MATERIAL, STIFFNESS, DAMPING, STRIKE_POS, MALLET_HRD, INHARMON, PICKUP, STEREO_W}, {A,D,S,R}, fenv, mono, FX, PAT */
static const preset_t PLATE_2D_PRESETS[N_PLATE_2D_PRESETS] = {
    { "BURMESE GONG", { P2D_MAT_GONG,     54,  28,  72,  46,  68,  84, 108 }, {  2, 96,  92, 86 }, 16, 0, FX(0, 26, 36, 86), PAT(8)  },
    { "STEELPAN",    { P2D_MAT_STEEL,    46,  42,  48,  78,  26,  52,  84 }, {  0, 92,  88, 62 }, 20, 0, FX(0, 22, 30, 68), PAT(3)  },
    { "INDIAN TABLA",  { P2D_MAT_CALFSKIN, 18,  56,  38,  68,  42,  44,  68 }, {  0, 90,  72, 42 }, 24, 0, FX(0, 12, 22, 48), PAT(12) },
    { "JAPANESE TAIKO",  { P2D_MAT_TAKO,     24,  48,  24,  42,  64,  34,  76 }, {  0, 94,  78, 58 }, 28, 1, FX(4, 10, 20, 64), PAT(12) },
    { "HANG HANDPAN", { P2D_MAT_BRONZE,   42,  36,  36,  48,  22,  58,  96 }, {  0, 94,  96, 74 }, 18, 0, FX(0, 28, 34, 78), PAT(6)  },
    { "THUNDER SHEET", { P2D_MAT_STEEL,    88,  18,  96,  56, 112, 102, 120 }, {  4, 98,  98, 92 }, 18, 0, FX(2, 32, 42, 92), PAT(8)  },
    { "SPLASH CYMBAL",  { P2D_MAT_CYMBAL,   74,  34, 104, 108,  94,  92, 112 }, {  0, 92,  80, 74 }, 22, 0, FX(0, 20, 32, 76), PAT(12) },
    { "VIBRAPHONE",  { P2D_MAT_STEEL,    52,  26,  28,  34,  12,  42,  88 }, {  0, 94,  98, 76 }, 14, 0, FX(0, 30, 32, 74), PAT(6)  },
    { "CAST BELL",   { P2D_MAT_BRONZE,   68,  22,  64,  96,  44,  74,  94 }, {  0, 96,  94, 84 }, 20, 0, FX(0, 24, 38, 84), PAT(7)  },
    { "WATERPHONE",  { P2D_MAT_STEEL,    92,  20,  86,  62,  84,  88, 116 }, { 24, 96, 118, 86 }, 16, 0, FX(0, 38, 42, 88), PAT(5)  },
    { "TIBETAN BOWL",  { P2D_MAT_BRONZE,   48,  18,  56,  32,  34,  62, 102 }, { 28, 98, 120, 88 }, 12, 0, FX(0, 34, 36, 86), PAT(5)  },
    { "SNARE MYLAR", { P2D_MAT_MYLAR,    22,  64,  82, 112,  58,  78,  72 }, {  0, 86,  64, 34 }, 26, 0, FX(4,  8, 18, 44), PAT(12) },
    { "BODHRAN SKIN", { P2D_MAT_CALFSKIN, 14,  62,  46,  44,  38,  38,  64 }, {  0, 90,  70, 40 }, 24, 0, FX(2, 10, 16, 46), PAT(12) },
    { "CRYSTAL PLATE", { P2D_MAT_GLASS,    84,  20,  52,  68,  18,  66, 108 }, {  4, 94, 112, 82 }, 16, 0, FX(0, 34, 38, 84), PAT(6)  },

    { "METALLIC BASS", { P2D_MAT_STEEL,    38,  52,  42,  88,  46,  48,  32 }, {  0, 86,  94, 36 }, 26, 1, FX(6, 10, 14, 28), PAT(2)  },
    { "AMBIENT PLATE PAD", { P2D_MAT_GLASS,    66,  24,  48,  28,  28,  72, 118 }, { 36, 98, 120, 90 }, 12, 0, FX(0, 44, 40, 90), PAT(5)  },
    { "MARIMBA PLATE", { P2D_MAT_CALFSKIN, 36,  54,  26,  38,  10,  36,  78 }, {  0, 90,  84, 52 }, 18, 0, FX(0, 18, 26, 56), PAT(3)  },
    { "KALIMBA 2D",  { P2D_MAT_STEEL,    40,  46,  34,  82,  16,  54,  82 }, {  0, 92,  86, 58 }, 20, 0, FX(0, 20, 30, 62), PAT(3)  },
    { "TAM-TAM GONG", { P2D_MAT_GONG,     76,  22,  88,  38,  98,  96, 116 }, {  6, 98,  96, 90 }, 16, 0, FX(2, 30, 40, 90), PAT(8)  },
    { "TIMPANI SKIN", { P2D_MAT_MYLAR,    16,  38,  32,  34,  24,  40,  62 }, {  0, 92,  82, 54 }, 22, 1, FX(0, 12, 18, 56), PAT(2)  },
    { "GLASS BOWED", { P2D_MAT_GLASS,    72,  16,  62,  42,  22,  76, 112 }, { 34, 96, 120, 86 }, 14, 0, FX(0, 38, 38, 86), PAT(5)  },
    { "RIDE CYMBAL", { P2D_MAT_CYMBAL,   64,  28,  78,  94,  76,  84, 104 }, {  0, 94,  86, 78 }, 18, 0, FX(0, 22, 34, 78), PAT(7)  },
    { "STEEL DRUM",  { P2D_MAT_BRONZE,   34,  48,  44,  92,  52,  50,  36 }, {  0, 88,  96, 38 }, 28, 1, FX(6, 12, 16, 32), PAT(1)  },
    { "CHURCH BELL", { P2D_MAT_BRONZE,   78,  18,  68,  84,  38,  78, 106 }, {  2, 98, 100, 90 }, 16, 0, FX(0, 28, 40, 90), PAT(7)  },
    { "ANALOG TOM 2D", { P2D_MAT_TAKO,     18,  52,  36,  58,  32,  42,  66 }, {  0, 90,  76, 44 }, 24, 0, FX(2, 10, 18, 48), PAT(12) },
    { "SHIMMER PLATE", { P2D_MAT_STEEL,    82,  22,  58,  52,  48,  82, 122 }, { 30, 96, 118, 88 }, 14, 0, FX(0, 42, 42, 90), PAT(5)  },

    /* 8 Afro-Peruvian Physical Percussion Presets (26..33) */
    { "Peruvian Cajon Dry",      { P2D_MAT_WOODBX,  28,  42,  24,  48,  18,  42,  58 }, {  0, 92,  82, 44 }, 24, 0, FX(0,  8, 16, 42), PAT(12) },
    { "Peruvian Cajon Bordon",   { P2D_MAT_WOODBX,  46,  32,  92,  86,  74,  68,  72 }, {  0, 92,  84, 48 }, 24, 0, FX(2,  8, 18, 46), PAT(12) },
    { "Quijada de Mula Golpe",   { P2D_MAT_RATTLE,  54,  40,  42,  84,  64,  62,  76 }, {  0, 92,  84, 52 }, 22, 0, FX(0, 10, 20, 48), PAT(12) },
    { "Quijada de Mula Scrape",  { P2D_MAT_RATTLE,  68,  34,  96, 104, 112,  74,  84 }, {  0, 94,  86, 56 }, 20, 0, FX(0, 12, 24, 54), PAT(12) },
    { "Cajita Afroperuana",      { P2D_MAT_WOODBX,  84,  38,  64, 102,  36,  58,  68 }, {  0, 90,  80, 44 }, 22, 0, FX(0,  8, 18, 44), PAT(12) },
    { "Checo Gourd Bass",        { P2D_MAT_RATTLE,  18,  36,  18,  32,  10,  36,  52 }, {  0, 94,  86, 54 }, 26, 1, FX(2,  6, 14, 44), PAT(12) },
    { "Campana Peruana Cowbell", { P2D_MAT_BRONZE,  74,  30,  68, 108,  62,  72,  76 }, {  0, 92,  84, 54 }, 20, 0, FX(0, 10, 22, 52), PAT(12) },
    { "Zapateo Criollo Wood",    { P2D_MAT_WOODBX,  66,  44,  52,  92,  42,  54,  66 }, {  0, 90,  80, 42 }, 24, 0, FX(2,  8, 18, 42), PAT(12) },
    /* 34..35 (+2): Cosmic Horror / Eldritch Monster Presets */
    { "COSMIC:SUNKEN MONOLITH",  { P2D_MAT_GONG,    14,  10,  22,  36, 108,  34, 116 }, { 38, 98, 120, 92 }, 16, 0, FX(4, 34, 42, 82), PAT(5)  },
    { "COSMIC:CIPACTLI",         { P2D_MAT_BRONZE,  22,  14,  32,  44, 118,  48, 120 }, { 42, 98, 122, 94 }, 18, 0, FX(6, 36, 44, 84), PAT(13) },
    /* 36..39 (+4): Pre-Columbian Andean Percussion Presets */
    { "WANKAR CEREMONIAL",       { P2D_MAT_TAKO,    16,  38,  22,  30,  48,  40,  68 }, {  0, 94,  82, 60 }, 24, 0, FX(2, 12, 22, 62), PAT(12) },
    { "TINYA RITUAL DRUM",       { P2D_MAT_CALFSKIN, 24, 54,  48,  64,  34,  46,  62 }, {  0, 88,  72, 42 }, 22, 0, FX(0,  8, 16, 48), PAT(12) },
    { "SICAN TUMBAGA BELL",      { P2D_MAT_BRONZE,  62,  20,  58,  92,  56,  70,  98 }, {  0, 96,  94, 80 }, 18, 0, FX(0, 22, 32, 78), PAT(7)  },
    { "CHAJCHAS RATTLE",         { P2D_MAT_RATTLE,  78,  62,  58,  96,  86,  80,  96 }, {  0, 82,  66, 36 }, 20, 0, FX(0, 14, 24, 52), PAT(12) },
    /* 40..43 (+4): Contemporary Traditional Andean Percussion Presets */
    { "BOMBO LEGUERO",           { P2D_MAT_CALFSKIN, 10, 26,  16,  22,  20,  32,  52 }, {  0, 96,  86, 68 }, 26, 1, FX(2,  8, 16, 56), PAT(12) },
    { "CAJA CHAYERA",            { P2D_MAT_WOODBX,  34,  50,  74,  72,  58,  56,  64 }, {  0, 86,  74, 44 }, 24, 0, FX(2, 10, 18, 48), PAT(12) },
    { "BOMBO ANDINO ARO",        { P2D_MAT_WOODBX,  58,  46,  26, 114,  16,  50,  60 }, {  0, 88,  76, 46 }, 24, 0, FX(2,  8, 16, 46), PAT(12) },
    { "RONCADORA CAJA",          { P2D_MAT_WOODBX,  22,  28, 108,  56,  96,  66,  78 }, {  0, 94,  88, 58 }, 22, 0, FX(4, 10, 20, 54), PAT(12) }
};

static const char *const PLATE_2D_CAT[N_PLATE_2D_PRESETS] = {
    "FX",    "PERC",  "PERC",  "PERC",  "KEYS",  "FX",    "PERC",  "KEYS",
    "KEYS",  "FX",    "PAD",   "PERC",  "PERC",  "KEYS",
    "BASS",  "PAD",   "KEYS",  "PLUCK", "FX",    "PERC",  "PAD",   "PERC",
    "BASS",  "KEYS",  "PERC",  "PAD",
    "PERC",  "PERC",  "PERC",  "PERC",  "PERC",  "PERC",  "PERC",  "PERC",
    "PAD",   "FX",
    "PERC",  "PERC",  "KEYS",  "PERC",
    "PERC",  "PERC",  "PERC",  "PERC"
};
_Static_assert(NELEM(PLATE_2D_CAT) == NELEM(PLATE_2D_PRESETS), "PLATE_2D_CAT matches presets");

static const engine_t ENG_PLATE_2D = {
    .name       = "PLATE-2D",
    .page_title = { "PLATE-2D", "MEMBRANE" },
    .edit = {
        { "MATERIAL",   F_ENUM, 0, P2D_MAT_N - 1, 0, N_P2D_MATERIAL, 0 },
        { "STIFFNESS",  F_PCT,  0, 127,          52, 0,              0 },
        { "DAMPING",    F_PCT,  0, 127,          36, 0,              0 },
        { "STRIKE POS", F_PCT,  0, 127,          48, 0,              0 },
        { "MALLET HRD", F_PCT,  0, 127,          64, 0,              0 },
        { "INHARMON",   F_PCT,  0, 127,          34, 0,              0 },
        { "PICKUP",     F_PCT,  0, 127,          56, 0,              0 },
        { "STEREO W",   F_PCT,  0, 127,          88, 0,              0 },
    },
    .presets  = PLATE_2D_PRESETS,
    .npresets = NELEM(PLATE_2D_PRESETS),
    .knob     = { P_E1, P_E2, P_E3, P_E4 },
    .poly     = P2D_POLY,
    .mem      = (uint16_t)sizeof(plate_2d_part_t),
    .keep     = 0u,
    .note_on  = plate_2d_note_on,
    .render   = plate_2d_render,
};

#endif /* UNLEASHED_ENG_PLATE_2D_C */
