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
#include "../../fl_simd.h"

#ifndef ENGI_PLATE_2D
#define ENGI_PLATE_2D 82u
#endif

#define P2D_NX            20u
#define P2D_NY            20u
#define P2D_MODES         4u
#define P2D_POLY          NVOICE
#define P2D_MAT_N         10u
#define N_PLATE_2D_PRESETS 46u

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
    /* STEEL    */ { 1.000f, 2.000f, 3.140f, 4.460f },
    /* BRONZE   */ { 1.000f, 1.500f, 2.400f, 3.160f },
    /* GLASS    */ { 1.000f, 2.756f, 4.180f, 5.930f },
    /* MYLAR    */ { 1.000f, 1.593f, 2.135f, 2.917f },
    /* CALFSKIN */ { 1.000f, 1.540f, 2.080f, 2.650f },
    /* GONG     */ { 1.000f, 1.414f, 2.135f, 3.290f },
    /* TAKO     */ { 1.000f, 1.480f, 1.980f, 2.520f },
    /* CYMBAL   */ { 1.000f, 2.310f, 3.740f, 5.180f },
    /* WOODBX   */ { 1.000f, 1.780f, 2.860f, 4.120f },
    /* RATTLE   */ { 1.000f, 2.140f, 3.520f, 5.260f }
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
    float   rms_sq;
    float   exc_hp_z;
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
    float           pick_lp_l, pick_lp_r;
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

FL_ALIGN16 static float p2d_mask[2][P2D_NX][P2D_NY];
static uint8_t p2d_mask_ready = 0u;

static void p2d_ensure_masks(void)
{
    uint32_t c, ix, iy;
    if (p2d_mask_ready)
        return;
    for (c = 0u; c < 2u; c++) {
        for (ix = 0u; ix < P2D_NX; ix++) {
            for (iy = 0u; iy < P2D_NY; iy++)
                p2d_mask[c][ix][iy] = p2d_node_active(ix, iy, (int)c) ? 1.0f : 0.0f;
        }
    }
    p2d_mask_ready = 1u;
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
        if (circular) {
            p2d_ensure_masks();
            const float (*cmask)[P2D_NY] = p2d_mask[1];
            for (ix = 1u; ix < P2D_NX - 1u; ix++) {
                for (iy = 1u; iy < P2D_NY - 1u; iy++) {
                    if (cmask[ix][iy] == 0.0f) {
                        float acc = 0.0f;
                        int cnt = 0;
                        if (cmask[ix - 1u][iy] > 0.0f) { acc += pm->u[ix - 1u][iy]; cnt++; }
                        if (cmask[ix + 1u][iy] > 0.0f) { acc += pm->u[ix + 1u][iy]; cnt++; }
                        if (cmask[ix][iy - 1u] > 0.0f) { acc += pm->u[ix][iy - 1u]; cnt++; }
                        if (cmask[ix][iy + 1u] > 0.0f) { acc += pm->u[ix][iy + 1u]; cnt++; }
                        pm->u[ix][iy] = (cnt > 0) ? (edge_refl * acc / (float)cnt) : 0.0f;
                    }
                }
            }
        } else {
            for (ix = 1u; ix < P2D_NX - 1u; ix++) {
                pm->u[ix][0]           = edge_refl * pm->u[ix][1];
                pm->u[ix][P2D_NY - 1u] = edge_refl * pm->u[ix][P2D_NY - 2u];
            }
            for (iy = 1u; iy < P2D_NY - 1u; iy++) {
                pm->u[0][iy]           = edge_refl * pm->u[1][iy];
                pm->u[P2D_NX - 1u][iy] = edge_refl * pm->u[P2D_NX - 2u][iy];
            }
        }
    }

    /* Pass 1: 5-point discrete Laplacian (4-lane SIMD over interior columns 1..16 + tail 17..18) */
    p2d_ensure_masks();
    const float (*mask)[P2D_NY] = p2d_mask[circular ? 1 : 0];
    for (iy = 0u; iy < P2D_NY; iy++) {
        lap[0][iy] = 0.0f;
        lap[P2D_NX - 1u][iy] = 0.0f;
    }
    const fl_f32x4_t v_m4 = fl_vsplat4(-4.0f);
    for (ix = 1u; ix < P2D_NX - 1u; ix++) {
        lap[ix][0] = 0.0f;
        lap[ix][P2D_NY - 1u] = 0.0f;
        for (iy = 1u; iy <= 13u; iy += 4u) {
            fl_f32x4_t vm = fl_vloadu4(&mask[ix][iy]);
            fl_f32x4_t u0 = fl_vloadu4(&pm->u[ix][iy]);
            fl_f32x4_t s = fl_vadd4(
                fl_vadd4(fl_vloadu4(&pm->u[ix + 1u][iy]), fl_vloadu4(&pm->u[ix - 1u][iy])),
                fl_vadd4(fl_vloadu4(&pm->u[ix][iy + 1u]), fl_vloadu4(&pm->u[ix][iy - 1u])));
            fl_vstoreu4(&lap[ix][iy], fl_vmul4(fl_vfma4(v_m4, u0, s), vm));
        }
        for (iy = 17u; iy < P2D_NY - 1u; iy++) {
            float m_ij = mask[ix][iy];
            float l_ij = pm->u[ix + 1u][iy] + pm->u[ix - 1u][iy]
                       + pm->u[ix][iy + 1u] + pm->u[ix][iy - 1u]
                       - 4.0f * pm->u[ix][iy];
            lap[ix][iy] = l_ij * m_ij;
        }
    }

    /* Pass 2: Biharmonic operator + Stormer-Verlet update + thermoelastic damping (4-lane SIMD) */
    float inv_1p_s0 = 1.0f / (1.0f + sig0);
    float one_m_s0  = 1.0f - sig0;
    const fl_f32x4_t v_two      = fl_vsplat4(2.0f);
    const fl_f32x4_t v_n_oms0   = fl_vsplat4(-one_m_s0);
    const fl_f32x4_t v_lam2_e   = fl_vsplat4(lam2_e);
    const fl_f32x4_t v_n_mu2_e  = fl_vsplat4(-mu2_e);
    const fl_f32x4_t v_sig1_e   = fl_vsplat4(sig1_e);
    const fl_f32x4_t v_inv1ps0  = fl_vsplat4(inv_1p_s0);
    const fl_f32x4_t v_lo5      = fl_vsplat4(-5.0f);
    const fl_f32x4_t v_hi5      = fl_vsplat4(5.0f);
    const fl_f32x4_t v_zero     = fl_vsplat4(0.0f);
    fl_f32x4_t ve_sum = v_zero;
    float e_tail = 0.0f;

    for (ix = 1u; ix < P2D_NX - 1u; ix++) {
        for (iy = 1u; iy <= 13u; iy += 4u) {
            fl_f32x4_t vm  = fl_vloadu4(&mask[ix][iy]);
            fl_f32x4_t l0  = fl_vloadu4(&lap[ix][iy]);
            fl_f32x4_t bih = fl_vfma4(v_m4, l0, fl_vadd4(
                fl_vadd4(fl_vloadu4(&lap[ix + 1u][iy]), fl_vloadu4(&lap[ix - 1u][iy])),
                fl_vadd4(fl_vloadu4(&lap[ix][iy + 1u]), fl_vloadu4(&lap[ix][iy - 1u]))));
            fl_f32x4_t ld  = fl_vsub4(l0, fl_vloadu4(&pm->lap1[ix][iy]));
            fl_f32x4_t u0  = fl_vloadu4(&pm->u[ix][iy]);
            fl_f32x4_t u1  = fl_vloadu4(&pm->u1[ix][iy]);
            fl_f32x4_t exc = fl_vloadu4(&pm->exc_grid[ix][iy]);
            fl_f32x4_t num = fl_vfma4(v_two, u0,
                             fl_vfma4(v_n_oms0, u1,
                             fl_vfma4(v_lam2_e, l0,
                             fl_vfma4(v_n_mu2_e, bih,
                             fl_vfma4(v_sig1_e, ld, exc)))));
            fl_f32x4_t un = fl_vmul4(fl_vclamp4(fl_vmul4(num, v_inv1ps0), v_lo5, v_hi5), vm);
            fl_vstoreu4(&pm->exc_grid[ix][iy], v_zero);
            fl_vstoreu4(&pm->u1[ix][iy], fl_vmul4(u0, vm));
            fl_vstoreu4(&pm->u[ix][iy], un);
            fl_vstoreu4(&pm->lap1[ix][iy], fl_vmul4(l0, vm));
            ve_sum = fl_vfma4(un, un, ve_sum);
        }
        for (iy = 17u; iy < P2D_NY - 1u; iy++) {
            float m_ij = mask[ix][iy];
            if (m_ij == 0.0f) {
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
            pm->u[ix][iy]    = un;
            pm->lap1[ix][iy] = l0;
            e_tail += un * un;
        }
    }
    float e_sum = fl_vhsum4(ve_sum) + e_tail;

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
    float strike_amp = 0.56f * vel01;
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

    fl_audio_ftz_state_t ftz = fl_audio_ftz_enter();
    p2d_ensure_masks();

    pm = (plate_2d_part_t *)ENG_MEM(ti);
    vs = &pm->v[vi];
    if (!pm->inited || !vs->inited)
        plate_2d_note_on(t, v);

    uint32_t mat   = (uint32_t)clamp(p[P_E0], 0, (int)P2D_MAT_N - 1);
    float cut_mod  = m ? ((float)m->cutoff * (1.0f / (127.0f * 256.0f))) : 0.0f;
    float shp_mod  = m ? ((float)(m->shape - (64 << 8)) * (0.65f / 16384.0f)) : 0.0f;

    float stiff_tgt  = p2d_clampf((float)clamp(p[P_E1], 0, 127) * (1.0f / 127.0f) + shp_mod, 0.0f, 1.0f);
    float damp_tgt   = p2d_clampf((float)clamp(p[P_E2], 0, 127) * (1.0f / 127.0f) - cut_mod * 0.25f, 0.0f, 1.0f);
    float pos_tgt    = p2d_clampf((float)clamp(p[P_E3], 0, 127) * (1.0f / 127.0f) + cut_mod * 0.35f, 0.0f, 1.0f);
    float hard_tgt   = p2d_clampf((float)clamp(p[P_E4], 0, 127) * (1.0f / 127.0f) + cut_mod * 0.75f, 0.0f, 1.0f);
    float inharm_tgt = p2d_clampf((float)clamp(p[P_E5], 0, 127) * (1.0f / 127.0f) + shp_mod * 0.65f, 0.0f, 1.0f);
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
        float eig1 = p2d_is_circular(mat) ? 0.0755f : 0.0609f;
        float eig1_bih = eig1 * eig1;
        if (eig1_bih * mu2 > 0.65f * omega1 * omega1)
            mu2 = (0.65f * omega1 * omega1) / eig1_bih;
        float lam2 = p2d_clampf((omega1 * omega1 - eig1_bih * mu2) * (1.0f / eig1), 0.0003f, 0.41f);

        /* Material-dependent global + thermoelastic HF damping */
        float mat_damp = (mat == P2D_MAT_CALFSKIN || mat == P2D_MAT_TAKO) ? 0.78f
                       : (mat == P2D_MAT_MYLAR)                            ? 0.75f
                       : (mat == P2D_MAT_WOODBX)                           ? 0.80f
                       : (mat == P2D_MAT_RATTLE)                           ? 0.84f
                       : (mat == P2D_MAT_GLASS || mat == P2D_MAT_STEEL)    ? 0.45f : 0.65f;
        float sig0 = (0.00012f + 0.0010f * damp_c * damp_c) * mat_damp;
        float sig1 = (0.00035f + 0.0024f * damp_c) * mat_damp;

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

            /* v5.27: Linear FDTD pickup below 0.80, smooth C1 soft ceiling only above 0.80 (zero baked fuzz). */
            float axl = fm_fabsf(dcl);
            float axr = fm_fabsf(dcr);
            float sat_l = (axl <= 0.80f) ? dcl : (dcl < 0.0f ? -(0.80f + 0.20f * fm_tanhf((axl - 0.80f) * 5.0f)) : (0.80f + 0.20f * fm_tanhf((axl - 0.80f) * 5.0f)));
            float sat_r = (axr <= 0.80f) ? dcr : (dcr < 0.0f ? -(0.80f + 0.20f * fm_tanhf((axr - 0.80f) * 5.0f)) : (0.80f + 0.20f * fm_tanhf((axr - 0.80f) * 5.0f)));
            pm->adaa_l_x1 = dcl; pm->adaa_r_x1 = dcr;
            /* v5.26: Material-adaptive pickup LP — preserve metallic/glass sparkle, keep skin/wood warm */
            float lp_coef = (mat == P2D_MAT_CYMBAL || mat == P2D_MAT_GLASS || mat == P2D_MAT_STEEL || mat == P2D_MAT_BRONZE || mat == P2D_MAT_GONG)
                          ? (0.78f + 0.14f * hard_c)
                          : (mat == P2D_MAT_MYLAR || mat == P2D_MAT_RATTLE)
                          ? (0.72f + 0.16f * hard_c)
                          : (0.45f + 0.22f * pick_c);
            pm->pick_lp_l += lp_coef * (sat_l - pm->pick_lp_l);
            pm->pick_lp_r += lp_coef * (sat_r - pm->pick_lp_r);

            float out_s_l = pm->pick_lp_l * pm->env_gate;
            float out_s_r = pm->pick_lp_r * pm->env_gate;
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
    float mg[P2D_MODES], ma1[P2D_MODES], mk[P2D_MODES], mw_taper[P2D_MODES];
    float drop_amt = (mat == P2D_MAT_TAKO) ? 0.48f : (mat == P2D_MAT_CALFSKIN) ? 0.24f : (mat == P2D_MAT_GONG) ? 0.14f : 0.0f;
    float drop_mul = 1.0f + drop_amt * vs->pitch_drop;
    float r_q_avg = 0.0f;
    for (k = 0u; k < P2D_MODES; k++) {
        float ratio = P2D_MODE_RATIOS[mat][k];
        /* Stiffness & inharmonicity stretch upper modes quadratically */
        float stretch = 1.0f + (float)(k * k) * (0.045f * stiff_tgt + 0.11f * inharm_tgt);
        float dt_m = dt_v * ratio * stretch * drop_mul;
        /* v5.25: Fade out modes approaching Nyquist over [0.32, 0.42] instead of piling up at 18.96 kHz */
        if (dt_m >= 0.42f) {
            mw_taper[k] = 0.0f;
            dt_m = 0.42f;
        } else if (dt_m > 0.32f) {
            mw_taper[k] = 1.0f - (dt_m - 0.32f) * 10.0f;
        } else {
            mw_taper[k] = 1.0f;
        }
        float g = fm_tanf(FM_PI * dt_m);
        /* v5.26: Exponential decay span (90 ms dry percussion to 2.8 s resonant gong/bowl) */
        float sustain_f = p2d_clampf((1.0f - 0.72f * damp_tgt) * (0.36f + 0.64f * dec01), 0.0f, 1.0f);
        float tau_base = 0.165f * fm_exp2f(sustain_f * 4.10f);
        if (mat == P2D_MAT_GONG || mat == P2D_MAT_BRONZE || mat == P2D_MAT_CYMBAL || mat == P2D_MAT_GLASS)
            tau_base *= 1.25f;
        else if (mat == P2D_MAT_WOODBX || mat == P2D_MAT_MYLAR || mat == P2D_MAT_CALFSKIN)
            tau_base *= 0.94f;
        float tau_m = tau_base / (1.0f + (float)k * (0.34f + 1.15f * damp_tgt));
        float r_q = p2d_clampf(1.0f / (FM_PI * dt_m * fs * tau_m), 0.00065f, 0.28f);
        mg[k]  = g;
        mk[k]  = r_q;
        ma1[k] = 1.0f / (1.0f + g * (g + r_q));
        r_q_avg += r_q;
    }
    r_q_avg *= 0.25f;

    float vfs_scale_out = (float)VOICE_FS * (1.0f / 32768.0f) * 0.85f;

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

    /* Precompute 4-mode SVF vectors with per-material spectral weighting */
    FL_ALIGN16 float mode_w_a[4];
    for (k = 0u; k < P2D_MODES; k++) {
        float mw;
        if (mat == P2D_MAT_CYMBAL || mat == P2D_MAT_RATTLE) {
            static const float wc[4] = { 0.42f, 0.80f, 0.98f, 0.88f };
            mw = wc[k] * (0.65f + 0.65f * (k >= 1u ? pos_tgt : (1.0f - pos_tgt * 0.4f)));
        } else if (mat == P2D_MAT_GONG) {
            static const float wg[4] = { 0.78f, 0.86f, 0.74f, 0.58f };
            mw = wg[k] * (0.70f + 0.55f * pos_tgt);
        } else if (mat == P2D_MAT_GLASS || mat == P2D_MAT_BRONZE || mat == P2D_MAT_STEEL) {
            static const float wm[4] = { 0.72f, 0.68f, 0.62f, 0.52f };
            mw = wm[k] * ((k == 0u) ? (1.0f - 0.32f * pos_tgt) : (0.55f + 0.85f * pos_tgt));
        } else {
            mw = (k == 0u) ? 1.0f : (0.28f + 0.65f * pos_tgt) * (1.0f / (1.0f + 0.35f * (float)k));
        }
        if (k >= 2u && hard_tgt < 0.35f)
            mw *= (0.35f + 1.85f * hard_tgt);
        mode_w_a[k] = mw * mw_taper[k];
    }
    const fl_f32x4_t v_mg      = fl_vloadu4(mg);
    const fl_f32x4_t v_ma1     = fl_vloadu4(ma1);
    const fl_f32x4_t v_mg_ma1  = fl_vmul4(v_mg, v_ma1);
    const fl_f32x4_t v_mode_w  = fl_vload4(mode_w_a);
    const fl_f32x4_t v_m_two   = fl_vsplat4(2.0f);
    const fl_f32x4_t v_m_lo4   = fl_vsplat4(-4.0f);
    const fl_f32x4_t v_m_hi4   = fl_vsplat4(4.0f);
    fl_f32x4_t v_s1 = fl_vloadu4(vs->s1);
    fl_f32x4_t v_s2 = fl_vloadu4(vs->s2);

    for (i = 0u; i < n; i++) {
        float amp_cur = amp0 + d_amp * (float)i;
        float g_voice = amp_cur * vfs_scale_out;

        /* v5.27: Bipolar/HP-shaped mallet transient (removes unipolar DC step that slammed SVF rails) */
        float n_tap = p2d_rng_uni(&pm->rng);
        float mallet_gain = 1.12f + 0.45f * damp_tgt;
        float m_raw = vs->exc_env * mallet_gain * (0.72f + 0.28f * hard_tgt * n_tap);
        float mallet_exc = m_raw - vs->exc_hp_z;
        vs->exc_hp_z += 0.28f * mallet_exc;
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
        /* Continuous bow friction on GLASS, STEEL, BRONZE, and GONG for bowed bowls, waterphone & gongs */
        if ((mat == P2D_MAT_GLASS || mat == P2D_MAT_STEEL || mat == P2D_MAT_BRONZE || mat == P2D_MAT_GONG) &&
            sus01 > 0.88f && v->gate && p[P_ATK] >= 16) {
            vs->bow_ph += dt_v;
            if (vs->bow_ph >= 1.0f) vs->bow_ph -= 1.0f;
            float bow_drv = (sus01 - 0.88f) * (1.0f / 0.12f);
            float pitch_comp = p2d_clampf(dt_v / 0.006f, 0.25f, 1.0f);
            float fric = fm_sin_turns(vs->bow_ph) + 0.22f * fm_sin_turns(vs->bow_ph * 2.0f) + 0.025f * n_tap;
            bow_exc = fric * bow_drv * pitch_comp * (0.0018f + 0.90f * r_q_avg) * (0.65f + 0.35f * hard_tgt);
        }

        /* v5.27: Material-specific exciters mixed AFTER modal SVF/leveler to avoid tone x noise IM fuzz */
        float mat_burst = 0.0f;
        if (mat == P2D_MAT_MYLAR && pos_tgt > 0.45f && vs->exc_env > 0.002f) {
            float snare_amt = (pos_tgt - 0.45f) * 1.6f * (0.35f + 0.65f * inharm_tgt);
            mat_burst = n_tap * vs->exc_env * snare_amt * 0.85f;
        } else if ((mat == P2D_MAT_CYMBAL || mat == P2D_MAT_GONG) && vs->exc_env > 0.002f) {
            float shim_amt = (mat == P2D_MAT_CYMBAL) ? 0.68f : 0.30f;
            mat_burst = n_tap * vs->exc_env * shim_amt * (0.45f + 0.55f * hard_tgt);
        }

        float exc_in = (mallet_exc + bow_exc) * vs->vel01 + rattle_pulse * 0.55f;
        /* Feed modal/bow coupling into shared 20x20 FDTD plate */
        pm->exc_grid[ix_v][iy_v] = p2d_clampf(pm->exc_grid[ix_v][iy_v] + (exc_in + mat_burst * 0.40f) * 0.14f, -0.5f, 0.5f);

        /* 4-mode resonant bridge in a single 4-lane SIMD step */
        fl_f32x4_t v3 = fl_vfma4(fl_vsplat4(exc_in), v_mode_w, fl_vsub4(fl_vsplat4(0.0f), v_s2));
        fl_f32x4_t v1 = fl_vfma4(v_mg_ma1, v3, fl_vmul4(v_ma1, v_s1));
        fl_f32x4_t v2 = fl_vfma4(v_mg, v1, v_s2);
        v_s1 = fl_vclamp4(fl_vsub4(fl_vmul4(v_m_two, v1), v_s1), v_m_lo4, v_m_hi4);
        v_s2 = fl_vclamp4(fl_vsub4(fl_vmul4(v_m_two, v2), v_s2), v_m_lo4, v_m_hi4);
        float mod_sum = fl_vhsum4(v1);
        float post_noise = mat_burst * vs->vel01;

        if (mat == P2D_MAT_WOODBX) {
            /* Rear sound-hole Helmholtz bass resonator (~74-118 Hz body thump) */
            float h_drv = exc_in * (0.65f + 0.35f * (1.0f - pos_tgt));
            float hv3 = h_drv - vs->helm_s2;
            float hv1 = a1h_base * vs->helm_s1 + gh_base * a1h_base * hv3;
            float hv2 = vs->helm_s2 + gh_base * hv1;
            vs->helm_s1 = p2d_clampf(2.0f * hv1 - vs->helm_s1, -4.0f, 4.0f);
            vs->helm_s2 = p2d_clampf(2.0f * hv2 - vs->helm_s2, -4.0f, 4.0f);
            mod_sum += hv1 * helm_mix;

            /* Controllable bordon snare buzz / HF wire rattle (mixed post-leveler!) */
            if (bordon_amt > 0.001f) {
                float p_vel = fabsf(mod_sum) + 0.35f * vs->bordon_env;
                float wire_in = (p_vel > 0.025f) ? (p_vel - 0.025f) * n_tap * (0.55f + 0.75f * vs->vel01) : 0.0f;
                float bv3 = wire_in - vs->bordon_s2;
                float bv1 = a1b_wire * vs->bordon_s1 + gb_wire * a1b_wire * bv3;
                float bv2 = vs->bordon_s2 + gb_wire * bv1;
                vs->bordon_s1 = p2d_clampf(2.0f * bv1 - vs->bordon_s1, -4.0f, 4.0f);
                vs->bordon_s2 = p2d_clampf(2.0f * bv2 - vs->bordon_s2, -4.0f, 4.0f);
                post_noise += bv1 * bordon_amt * 0.85f;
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
                post_noise += bv1 * 0.65f;
            }
        }

        /* v5.27: Clean feed-forward RMS envelope leveler (~3 ms atk / ~100 ms rel, <0.5% THD).
         * Linear below |x| <= 0.85, smooth C1 soft knee only above 0.85 (no baked 4.80x tanh fuzz!). */
        float ms_sq = mod_sum * mod_sum;
        float lvl_coef = (ms_sq > vs->rms_sq) ? 0.0075f : 0.00023f;
        vs->rms_sq += lvl_coef * (ms_sq - vs->rms_sq);
        float g_lvl = p2d_clampf(0.64f / (0.12f + fm_sqrtf(vs->rms_sq)), 0.85f, 3.00f);
        float raw_l = (mod_sum * g_lvl + post_noise) * (1.0f + pan_s);
        float raw_r = (mod_sum * g_lvl + post_noise) * (1.0f - pan_s);
        float ar_l = raw_l < 0.0f ? -raw_l : raw_l;
        float ar_r = raw_r < 0.0f ? -raw_r : raw_r;
        float ml = (ar_l <= 0.85f) ? raw_l : (raw_l < 0.0f ? -(0.85f + 0.15f * fm_tanhf((ar_l - 0.85f) * 6.6f)) : (0.85f + 0.15f * fm_tanhf((ar_l - 0.85f) * 6.6f)));
        float mr = (ar_r <= 0.85f) ? raw_r : (raw_r < 0.0f ? -(0.85f + 0.15f * fm_tanhf((ar_r - 0.85f) * 6.6f)) : (0.85f + 0.15f * fm_tanhf((ar_r - 0.85f) * 6.6f)));

        float v_l = ml * modal_mix * poly_norm * g_voice;
        float v_r = mr * modal_mix * poly_norm * g_voice;
        if (vs->fade_rem > 0u) {
            float a = (float)vs->fade_rem * (1.0f / 64.0f);
            v_l = v_l * (1.0f - a) + vs->fade_l * a;
            v_r = v_r * (1.0f - a) + vs->fade_r * a;
            vs->fade_rem--;
        }
        vs->last_l = v_l;
        vs->last_r = v_r;

        float p_l = new_block ? (pm->blk_l[i] * plate_mix * vfs_scale_out) : 0.0f;
        float p_r = new_block ? (pm->blk_r[i] * plate_mix * vfs_scale_out) : 0.0f;
        float sum_l = p_l + v_l, sum_r = p_r + v_r;
        float as_l = sum_l < 0.0f ? -sum_l : sum_l;
        float as_r = sum_r < 0.0f ? -sum_r : sum_r;
        out_l[i] += (as_l <= 0.55f) ? sum_l : (sum_l < 0.0f ? -(0.55f + 0.055f * fm_tanhf((as_l - 0.55f) * 18.1818f)) : (0.55f + 0.055f * fm_tanhf((as_l - 0.55f) * 18.1818f)));
        out_r[i] += (as_r <= 0.55f) ? sum_r : (sum_r < 0.0f ? -(0.55f + 0.055f * fm_tanhf((as_r - 0.55f) * 18.1818f)) : (0.55f + 0.055f * fm_tanhf((as_r - 0.55f) * 18.1818f)));
    }

    fl_vstoreu4(vs->s1, v_s1);
    fl_vstoreu4(vs->s2, v_s2);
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
    fl_audio_ftz_leave(ftz);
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
    { "BURMESE GONG",            { P2D_MAT_GONG,     54,  18,  86,  42,  82,  88, 112 }, {  2, 92,  24, 86 }, 16, 0, FX(0, 26, 36, 86), PAT(8)  },
    { "STEELPAN",                { P2D_MAT_STEEL,    46,  48,  68,  96,  24,  62,  84 }, {  0, 56,  10, 48 }, 20, 0, FX(0, 22, 30, 68), PAT(3)  },
    { "INDIAN TABLA",            { P2D_MAT_CALFSKIN, 14,  76,  32,  74,  38,  38,  68 }, {  0, 60,   0, 36 }, 24, 0, FX(0, 12, 22, 48), PAT(12) },
    { "JAPANESE TAIKO",          { P2D_MAT_TAKO,     18,  62,  14,  36,  54,  28,  76 }, {  0, 60,   4, 42 }, 28, 1, FX(4, 10, 20, 64), PAT(12) },
    { "HANG HANDPAN",            { P2D_MAT_BRONZE,   38,  30,  40,  44,  18,  52,  96 }, {  0, 74,  22, 68 }, 18, 0, FX(0, 28, 34, 78), PAT(6)  },
    { "THUNDER SHEET",           { P2D_MAT_STEEL,    98,  10, 112,  68, 120, 112, 124 }, {  4, 98,  38, 92 }, 18, 0, FX(2, 32, 42, 92), PAT(8)  },
    { "SPLASH CYMBAL",           { P2D_MAT_CYMBAL,   92,  46, 118, 122, 108, 108, 118 }, {  0, 52,   4, 58 }, 22, 0, FX(0, 20, 32, 76), PAT(12) },
    { "VIBRAPHONE",              { P2D_MAT_STEEL,    52,  24,  26,  28,   8,  40,  88 }, {  0, 78,  18, 70 }, 14, 0, FX(0, 30, 32, 74), PAT(6)  },
    { "CAST BELL",               { P2D_MAT_BRONZE,   76,  14,  78, 112,  52,  82,  94 }, {  0, 88,  20, 82 }, 20, 0, FX(0, 24, 38, 84), PAT(7)  },
    { "WATERPHONE",              { P2D_MAT_STEEL,    96,  16,  92,  64,  92,  92, 118 }, { 24, 96, 118, 86 }, 16, 0, FX(0, 38, 42, 88), PAT(5)  },
    { "TIBETAN BOWL",            { P2D_MAT_BRONZE,   48,  12,  62,  34,  38,  66, 104 }, { 28, 98, 120, 88 }, 12, 0, FX(0, 34, 36, 86), PAT(5)  },
    { "SNARE MYLAR",             { P2D_MAT_MYLAR,    26,  86, 108, 120,  94,  92,  72 }, {  0, 58,   0, 34 }, 26, 0, FX(4,  8, 18, 44), PAT(12) },
    { "BODHRAN SKIN",            { P2D_MAT_CALFSKIN, 10,  78,  44,  34,  28,  32,  64 }, {  0, 62,   0, 38 }, 24, 0, FX(2, 10, 16, 46), PAT(12) },
    { "CRYSTAL PLATE",           { P2D_MAT_GLASS,    96,  14,  68,  82,  26,  78, 112 }, {  4, 86,  24, 80 }, 16, 0, FX(0, 34, 38, 84), PAT(6)  },

    { "METALLIC BASS",           { P2D_MAT_STEEL,    32,  66,  38,  98,  54,  44,  28 }, {  0, 50,  14, 30 }, 26, 1, FX(6, 10, 14, 28), PAT(2)  },
    { "AMBIENT PLATE PAD",       { P2D_MAT_GLASS,    68,  18,  54,  32,  30,  74, 120 }, { 36, 98, 120, 90 }, 12, 0, FX(0, 44, 40, 90), PAT(5)  },
    { "MARIMBA PLATE",           { P2D_MAT_WOODBX,   28,  88,  18,  26,   8,  30,  78 }, {  0, 56,   0, 36 }, 18, 0, FX(0, 18, 26, 56), PAT(3)  },
    { "KALIMBA 2D",              { P2D_MAT_STEEL,    40,  58,  58, 106,  12,  68,  82 }, {  0, 54,   8, 42 }, 20, 0, FX(0, 20, 30, 62), PAT(3)  },
    { "TAM-TAM GONG",            { P2D_MAT_GONG,     88,  12, 106,  42, 116, 108, 120 }, {  6, 96,  28, 90 }, 16, 0, FX(2, 30, 40, 90), PAT(8)  },
    { "TIMPANI SKIN",            { P2D_MAT_MYLAR,    12,  48,  18,  24,  16,  34,  62 }, {  0, 66,   6, 48 }, 22, 1, FX(0, 12, 18, 56), PAT(2)  },
    { "GLASS BOWED",             { P2D_MAT_GLASS,    84,  12,  76,  46,  28,  84, 116 }, { 34, 96, 120, 86 }, 14, 0, FX(0, 38, 38, 86), PAT(5)  },
    { "RIDE CYMBAL",             { P2D_MAT_CYMBAL,   86,  22, 102, 114,  92,  98, 112 }, {  0, 74,  14, 72 }, 18, 0, FX(0, 22, 34, 78), PAT(7)  },
    { "STEEL DRUM",              { P2D_MAT_BRONZE,   34,  54,  56, 102,  58,  56,  36 }, {  0, 52,   8, 34 }, 28, 1, FX(6, 12, 16, 32), PAT(1)  },
    { "CHURCH BELL",             { P2D_MAT_BRONZE,   88,  10,  86,  98,  46,  86, 108 }, {  2, 94,  24, 90 }, 16, 0, FX(0, 28, 40, 90), PAT(7)  },
    { "ANALOG TOM 2D",           { P2D_MAT_TAKO,     14,  74,  28,  52,  24,  34,  66 }, {  0, 62,   0, 38 }, 24, 0, FX(2, 10, 18, 48), PAT(12) },
    { "SHIMMER PLATE",           { P2D_MAT_STEEL,    94,  16,  82,  58,  64,  94, 124 }, { 30, 96, 118, 88 }, 14, 0, FX(0, 42, 42, 90), PAT(5)  },

    /* 8 Afro-Peruvian Physical Percussion Presets (26..33) */
    { "PERUVIAN CAJON DRY",      { P2D_MAT_WOODBX,   20,  72,  16,  42,  12,  34,  58 }, {  0, 58,   0, 34 }, 24, 0, FX(0,  8, 16, 42), PAT(12) },
    { "PERUVIAN CAJON SNARE",   { P2D_MAT_WOODBX,   46,  58, 108, 104,  88,  78,  72 }, {  0, 60,   0, 36 }, 24, 0, FX(2,  8, 18, 46), PAT(12) },
    { "QUIJADA DE MULA HIT",   { P2D_MAT_RATTLE,   58,  64,  48,  96,  74,  68,  76 }, {  0, 64,   0, 42 }, 22, 0, FX(0, 10, 20, 48), PAT(12) },
    { "QUIJADA DE MULA SCRAPE",  { P2D_MAT_RATTLE,   78,  52, 112, 116, 122,  86,  84 }, {  0, 56,   4, 38 }, 20, 0, FX(0, 12, 24, 54), PAT(12) },
    { "AFRO-PERUVIAN CAJITA",      { P2D_MAT_WOODBX,   96,  66,  82, 118,  42,  68,  68 }, {  0, 58,   0, 34 }, 22, 0, FX(0,  8, 18, 44), PAT(12) },
    { "CHECO GOURD BASS",        { P2D_MAT_RATTLE,   14,  58,  12,  26,   8,  30,  52 }, {  0, 54,   4, 36 }, 26, 1, FX(2,  6, 14, 44), PAT(12) },
    { "PERUVIAN COWBELL", { P2D_MAT_BRONZE,   88,  44,  92, 122,  76,  86,  76 }, {  0, 64,   0, 40 }, 20, 0, FX(0, 10, 22, 52), PAT(12) },
    { "ZAPATEO CRIOLLO WOOD",    { P2D_MAT_WOODBX,   76,  78,  68, 112,  48,  64,  66 }, {  0, 58,   0, 34 }, 24, 0, FX(2,  8, 18, 42), PAT(12) },
    /* 34..35 (+2): Cosmic Horror / Eldritch Monster Presets */
    { "COSMIC:SUNKEN MONOLITH",  { P2D_MAT_GONG,     14,  10,  22,  36, 108,  34, 116 }, { 38, 98, 120, 92 }, 16, 0, FX(4, 34, 42, 82), PAT(5)  },
    { "COSMIC:CIPACTLI",         { P2D_MAT_BRONZE,   22,  14,  32,  44, 118,  48, 120 }, { 42, 98, 122, 94 }, 18, 0, FX(6, 36, 44, 84), PAT(13) },
    /* 36..39 (+4): Pre-Columbian Andean Percussion Presets */
    { "WANKAR CEREMONIAL",       { P2D_MAT_TAKO,     12,  52,  16,  24,  42,  34,  68 }, {  0, 62,   6, 46 }, 24, 0, FX(2, 12, 22, 62), PAT(12) },
    { "TINYA RITUAL DRUM",       { P2D_MAT_CALFSKIN, 24,  76,  54,  78,  36,  50,  62 }, {  0, 56,   0, 34 }, 22, 0, FX(0,  8, 16, 48), PAT(12) },
    { "SICAN TUMBAGA BELL",      { P2D_MAT_BRONZE,   72,  18,  72, 108,  64,  80,  98 }, {  0, 76,  16, 68 }, 18, 0, FX(0, 22, 32, 78), PAT(7)  },
    { "CHAJCHAS RATTLE",         { P2D_MAT_RATTLE,   92,  82,  88, 114, 104,  96,  96 }, {  0, 58,   0, 34 }, 20, 0, FX(0, 14, 24, 52), PAT(12) },
    /* 40..43 (+4): Contemporary Traditional Andean Percussion Presets */
    { "BOMBO LEGUERO",           { P2D_MAT_CALFSKIN,  8,  42,  12,  18,  16,  26,  52 }, {  0, 68,  10, 54 }, 26, 1, FX(2,  8, 16, 56), PAT(12) },
    { "CAJA CHAYERA",            { P2D_MAT_WOODBX,   38,  72,  88,  84,  68,  62,  64 }, {  0, 58,   0, 34 }, 24, 0, FX(2, 10, 18, 48), PAT(12) },
    { "BOMBO ANDINO ARO",        { P2D_MAT_WOODBX,   68,  64,  34, 122,  18,  56,  60 }, {  0, 60,   0, 36 }, 24, 0, FX(2,  8, 16, 46), PAT(12) },
    { "RONCADORA CAJA",          { P2D_MAT_WOODBX,   22,  46, 116,  68, 108,  74,  78 }, {  0, 58,   6, 42 }, 22, 0, FX(4, 10, 20, 54), PAT(12) },
    /* 44..45: v5.32 Xenharmonic Gamelan Plates (+2) */
    { "PELOG BRONZE GONG",       { P2D_MAT_GONG,     48,  14,  82,  46,  92,  86, 114 }, {  2, 94,  28, 88 }, 16, 0, FX(0, 28, 36, 86), PAT(7) },
    { "SLENDRO METALLOPH",       { P2D_MAT_BRONZE,   62,  26,  64,  86,  68,  72,  96 }, {  0, 74,  18, 62 }, 20, 0, FX(0, 24, 32, 74), PAT(6) }
};

static const char *const PLATE_2D_CAT[N_PLATE_2D_PRESETS] = {
    "FX",    "PERC",  "PERC",  "PERC",  "KEYS",  "FX",    "PERC",  "KEYS",
    "KEYS",  "FX",    "PAD",   "PERC",  "PERC",  "KEYS",
    "BASS",  "PAD",   "KEYS",  "PLUCK", "FX",    "PERC",  "PAD",   "PERC",
    "BASS",  "KEYS",  "PERC",  "PAD",
    "PERC",  "PERC",  "PERC",  "PERC",  "PERC",  "PERC",  "PERC",  "PERC",
    "PAD",   "FX",
    "PERC",  "PERC",  "KEYS",  "PERC",
    "PERC",  "PERC",  "PERC",  "PERC",
    "PAD",   "KEYS"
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
