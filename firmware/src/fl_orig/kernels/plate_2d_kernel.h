/* SPDX-License-Identifier: MPL-2.0 OR GPL-3.0-only */
/* FL-Provenance: ORIGINAL_SOLO_AUTHORED */
/* Pure C11 multi-instance #82 PLATE-2D: 2D Kirchhoff Stiff-Plate & Circular Drum Membrane FDTD.
 * Zero globals, zero mutable statics, zero heap, zero dependency on core.h / dsp_float.h / ul_dsp_compat.h. */
#ifndef FL_ORIG_PLATE_2D_KERNEL_H
#define FL_ORIG_PLATE_2D_KERNEL_H

#include "../fl_orig_dsp.h"
#include "../fl_orig_wdf.h"

#ifdef __cplusplus
extern "C" {
#endif

#define FL_P2D_NX    20u
#define FL_P2D_NY    20u
#define FL_P2D_MODES 4u
#define FL_P2D_POLY  32u
#define FL_P2D_CTL   32u
#define FL_P2D_MAT_N 10u

enum {
    FL_P2D_MAT_STEEL = 0,
    FL_P2D_MAT_BRONZE,
    FL_P2D_MAT_GLASS,
    FL_P2D_MAT_MYLAR,
    FL_P2D_MAT_CALFSKIN,
    FL_P2D_MAT_GONG,
    FL_P2D_MAT_TAKO,
    FL_P2D_MAT_CYMBAL,
    FL_P2D_MAT_WOODBX,
    FL_P2D_MAT_RATTLE
};

/* Mode frequency ratios per material family */
static const float FL_P2D_MODE_RATIOS[FL_P2D_MAT_N][FL_P2D_MODES] = {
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

/* Immutable 20x20 rectangular [0] and circular [1] FDTD interior masks */
FL_ALIGN16 static const float FL_P2D_MASK[2][FL_P2D_NX][FL_P2D_NY] = {
    /* rectangular */ {
        { 0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0 },
        { 0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0 },
        { 0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0 },
        { 0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0 },
        { 0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0 },
        { 0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0 },
        { 0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0 },
        { 0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0 },
        { 0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0 },
        { 0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0 },
        { 0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0 },
        { 0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0 },
        { 0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0 },
        { 0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0 },
        { 0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0 },
        { 0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0 },
        { 0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0 },
        { 0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0 },
        { 0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0 },
        { 0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0 }
    },
    /* circular */ {
        { 0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0 },
        { 0,0,0,0,0,0,0,0,1,1,1,1,0,0,0,0,0,0,0,0 },
        { 0,0,0,0,0,1,1,1,1,1,1,1,1,1,1,0,0,0,0,0 },
        { 0,0,0,0,1,1,1,1,1,1,1,1,1,1,1,1,0,0,0,0 },
        { 0,0,0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0,0,0 },
        { 0,0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0,0 },
        { 0,0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0,0 },
        { 0,0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0,0 },
        { 0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0 },
        { 0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0 },
        { 0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0 },
        { 0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0 },
        { 0,0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0,0 },
        { 0,0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0,0 },
        { 0,0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0,0 },
        { 0,0,0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0,0,0 },
        { 0,0,0,0,1,1,1,1,1,1,1,1,1,1,1,1,0,0,0,0 },
        { 0,0,0,0,0,1,1,1,1,1,1,1,1,1,1,0,0,0,0,0 },
        { 0,0,0,0,0,0,0,0,1,1,1,1,0,0,0,0,0,0,0,0 },
        { 0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0 }
    }
};

typedef struct {
    float    s1[FL_P2D_MODES];
    float    s2[FL_P2D_MODES];
    float    exc_env;
    float    pitch_drop;
    float    bow_ph;
    float    vel01;
    float    dt;
    float    px;
    float    py;
    float    adaa_l_x1, adaa_l_F1;
    float    adaa_r_x1, adaa_r_F1;
    float    helm_s1, helm_s2;
    float    bordon_s1, bordon_s2;
    float    bordon_env;
    float    rattle_env;
    float    fade_l, fade_r;
    float    last_l, last_r;
    float    rms_sq;
    float    exc_hp_z;
    uint16_t scrape_left;
    uint16_t scrape_cd;
    uint8_t  fade_rem;
    uint8_t  inited;
    uint8_t  rsv[2];
} fl_plate_2d_vst_t;

typedef struct {
    float             u[FL_P2D_NX][FL_P2D_NY];
    float             u1[FL_P2D_NX][FL_P2D_NY];
    float             lap1[FL_P2D_NX][FL_P2D_NY];
    float             exc_grid[FL_P2D_NX][FL_P2D_NY];
    float             blk_l[FL_P2D_CTL];
    float             blk_r[FL_P2D_CTL];
    fl_plate_2d_vst_t v[FL_P2D_POLY];
    fl_tpt_smooth_t   sm_stiff;
    fl_tpt_smooth_t   sm_damp;
    fl_tpt_smooth_t   sm_pos;
    fl_tpt_smooth_t   sm_hard;
    fl_tpt_smooth_t   sm_inharm;
    fl_tpt_smooth_t   sm_pickup;
    fl_tpt_smooth_t   sm_wid;
    float             plate_energy;
    float             lead_dt;
    float             rms_env;
    float             env_gate;
    float             max_amp_blk;
    float             plate_fade_l, plate_fade_r;
    float             last_plate_l, last_plate_r;
    float             dc_xl, dc_yl;
    float             dc_xr, dc_yr;
    float             adaa_l_x1, adaa_l_F1;
    float             adaa_r_x1, adaa_r_F1;
    float             pick_lp_l, pick_lp_r;
    uint32_t          rendered_mask;
    uint32_t          last_blk_id;
    uint32_t          rng;
    uint8_t           last_vi;
    uint8_t           voice_cnt;
    uint8_t           voice_cnt_acc;
    uint8_t           plate_fade_rem;
    uint8_t           lead_vi;
    uint8_t           inited;
} fl_plate_2d_part_t;

static inline float fl_p2d_flushf(float x)
{
    if (!(x >= -32.0f && x <= 32.0f)) {
        return 0.0f;
    }
    return flm_flush(x);
}

static inline float fl_p2d_rng_uni(uint32_t *s)
{
    uint32_t x = *s ? *s : 0x50324432u;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *s = x;
    return (float)(x & 0xFFFFu) * (1.0f / 32768.0f) - 1.0f;
}

static inline int fl_p2d_is_circular(uint32_t mat)
{
    return (mat == FL_P2D_MAT_MYLAR || mat == FL_P2D_MAT_CALFSKIN ||
            mat == FL_P2D_MAT_GONG  || mat == FL_P2D_MAT_TAKO || mat == FL_P2D_MAT_CYMBAL ||
            mat == FL_P2D_MAT_RATTLE);
}

static inline int fl_p2d_is_free_rim(uint32_t mat)
{
    return (mat == FL_P2D_MAT_GONG || mat == FL_P2D_MAT_CYMBAL || mat == FL_P2D_MAT_STEEL);
}

static inline int fl_p2d_node_active(uint32_t ix, uint32_t iy, int circular)
{
    if (ix == 0u || ix == FL_P2D_NX - 1u || iy == 0u || iy == FL_P2D_NY - 1u) {
        return 0;
    }
    if (!circular) {
        return 1;
    }
    {
        float dx = (float)ix - 9.5f;
        float dy = (float)iy - 9.5f;
        return (dx * dx + dy * dy) <= (8.75f * 8.75f);
    }
}

static inline float fl_p2d_sample_grid(const float u[FL_P2D_NX][FL_P2D_NY], float x, float y)
{
    float xc = flm_clampf(x, 1.0f, (float)(FL_P2D_NX - 2u) - 0.001f);
    float yc = flm_clampf(y, 1.0f, (float)(FL_P2D_NY - 2u) - 0.001f);
    uint32_t x0 = (uint32_t)xc;
    uint32_t y0 = (uint32_t)yc;
    float fx = xc - (float)x0;
    float fy = yc - (float)y0;
    float a = u[x0][y0]      + fx * (u[x0 + 1u][y0]      - u[x0][y0]);
    float b = u[x0][y0 + 1u] + fx * (u[x0 + 1u][y0 + 1u] - u[x0][y0 + 1u]);
    return a + fy * (b - a);
}

static inline void fl_p2d_inject_strike(fl_plate_2d_part_t *pm, uint32_t mat,
                                        float px, float py, float hard01, float amp)
{
    int circular = fl_p2d_is_circular(mat);
    float sigma = 3.10f - 2.25f * hard01;
    float inv_2s2 = 1.0f / (2.0f * sigma * sigma);
    float w[FL_P2D_NX][FL_P2D_NY];
    float energy = 0.0f;
    uint32_t ix, iy;

    for (ix = 1u; ix < FL_P2D_NX - 1u; ix++) {
        for (iy = 1u; iy < FL_P2D_NY - 1u; iy++) {
            if (!fl_p2d_node_active(ix, iy, circular)) {
                w[ix][iy] = 0.0f;
                continue;
            }
            float dx = (float)ix - px;
            float dy = (float)iy - py;
            float g = flm_expf(-(dx * dx + dy * dy) * inv_2s2);
            w[ix][iy] = g;
            energy += g * g;
        }
    }
    float norm = amp / flm_sqrtf(energy > 1e-4f ? energy : 1e-4f);
    for (ix = 1u; ix < FL_P2D_NX - 1u; ix++) {
        for (iy = 1u; iy < FL_P2D_NY - 1u; iy++) {
            if (w[ix][iy] > 0.0f) {
                float dv = w[ix][iy] * norm;
                pm->u[ix][iy]  = flm_clampf(pm->u[ix][iy]  + 0.35f * dv, -4.0f, 4.0f);
                pm->u1[ix][iy] = flm_clampf(pm->u1[ix][iy] - 0.65f * dv, -4.0f, 4.0f);
            }
        }
    }
}

static inline void fl_p2d_step_mesh(fl_plate_2d_part_t *pm, uint32_t mat, float lam2, float mu2,
                                    float sig0, float sig1, float inharm01,
                                    float lx, float ly, float rx, float ry,
                                    float *out_l, float *out_r)
{
    float lap[FL_P2D_NX][FL_P2D_NY];
    int circular = fl_p2d_is_circular(mat);
    float edge_refl = fl_p2d_is_free_rim(mat) ? 0.42f : 0.0f;
    uint32_t ix, iy;

    float tension_mod = 1.0f + inharm01 * 0.45f * flm_clampf(pm->plate_energy, 0.0f, 1.5f);
    float lam2_e = lam2 * tension_mod;
    float mu2_e  = mu2;
    float sig1_e = sig1;

    float stab = 2.0f * lam2_e + 16.0f * mu2_e + 8.0f * sig1_e;
    if (stab > 0.90f) {
        float sc = 0.90f / stab;
        lam2_e *= sc;
        mu2_e  *= sc;
        sig1_e *= sc;
    }

    if (edge_refl > 0.0f) {
        if (circular) {
            const float (*cmask)[FL_P2D_NY] = FL_P2D_MASK[1];
            for (ix = 1u; ix < FL_P2D_NX - 1u; ix++) {
                for (iy = 1u; iy < FL_P2D_NY - 1u; iy++) {
                    if (cmask[ix][iy] == 0.0f) {
                        float acc = 0.0f;
                        int cnt = 0;
                        if (cmask[ix - 1u][iy] > 0.0f) {
                            acc += pm->u[ix - 1u][iy];
                            cnt++;
                        }
                        if (cmask[ix + 1u][iy] > 0.0f) {
                            acc += pm->u[ix + 1u][iy];
                            cnt++;
                        }
                        if (cmask[ix][iy - 1u] > 0.0f) {
                            acc += pm->u[ix][iy - 1u];
                            cnt++;
                        }
                        if (cmask[ix][iy + 1u] > 0.0f) {
                            acc += pm->u[ix][iy + 1u];
                            cnt++;
                        }
                        pm->u[ix][iy] = (cnt > 0) ? (edge_refl * acc / (float)cnt) : 0.0f;
                    }
                }
            }
        } else {
            for (ix = 1u; ix < FL_P2D_NX - 1u; ix++) {
                pm->u[ix][0]             = edge_refl * pm->u[ix][1];
                pm->u[ix][FL_P2D_NY - 1u] = edge_refl * pm->u[ix][FL_P2D_NY - 2u];
            }
            for (iy = 1u; iy < FL_P2D_NY - 1u; iy++) {
                pm->u[0][iy]             = edge_refl * pm->u[1][iy];
                pm->u[FL_P2D_NX - 1u][iy] = edge_refl * pm->u[FL_P2D_NX - 2u][iy];
            }
        }
    }

    const float (*mask)[FL_P2D_NY] = FL_P2D_MASK[circular ? 1 : 0];
    for (iy = 0u; iy < FL_P2D_NY; iy++) {
        lap[0][iy] = 0.0f;
        lap[FL_P2D_NX - 1u][iy] = 0.0f;
    }
    const fl_f32x4_t v_m4 = fl_vsplat4(-4.0f);
    for (ix = 1u; ix < FL_P2D_NX - 1u; ix++) {
        lap[ix][0] = 0.0f;
        lap[ix][FL_P2D_NY - 1u] = 0.0f;
        for (iy = 1u; iy <= 13u; iy += 4u) {
            fl_f32x4_t vm = fl_vloadu4(&mask[ix][iy]);
            fl_f32x4_t u0 = fl_vloadu4(&pm->u[ix][iy]);
            fl_f32x4_t s = fl_vadd4(
                fl_vadd4(fl_vloadu4(&pm->u[ix + 1u][iy]), fl_vloadu4(&pm->u[ix - 1u][iy])),
                fl_vadd4(fl_vloadu4(&pm->u[ix][iy + 1u]), fl_vloadu4(&pm->u[ix][iy - 1u])));
            fl_vstoreu4(&lap[ix][iy], fl_vmul4(fl_vfma4(v_m4, u0, s), vm));
        }
        for (iy = 17u; iy < FL_P2D_NY - 1u; iy++) {
            float m_ij = mask[ix][iy];
            float l_ij = pm->u[ix + 1u][iy] + pm->u[ix - 1u][iy]
                       + pm->u[ix][iy + 1u] + pm->u[ix][iy - 1u]
                       - 4.0f * pm->u[ix][iy];
            lap[ix][iy] = l_ij * m_ij;
        }
    }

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

    for (ix = 1u; ix < FL_P2D_NX - 1u; ix++) {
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
        for (iy = 17u; iy < FL_P2D_NY - 1u; iy++) {
            float m_ij = mask[ix][iy];
            if (m_ij == 0.0f) {
                pm->u[ix][iy]        = 0.0f;
                pm->u1[ix][iy]       = 0.0f;
                pm->lap1[ix][iy]     = 0.0f;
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
            un = flm_clampf(un, -5.0f, 5.0f);
            pm->u1[ix][iy]   = u0;
            pm->u[ix][iy]    = un;
            pm->lap1[ix][iy] = l0;
            e_tail += un * un;
        }
    }
    float e_sum = fl_vhsum4(ve_sum) + e_tail;

    pm->plate_energy += 0.015f * (e_sum * (1.0f / 64.0f) - pm->plate_energy);
    *out_l = fl_p2d_sample_grid(pm->u, lx, ly);
    *out_r = fl_p2d_sample_grid(pm->u, rx, ry);
}

static inline void fl_plate_2d_note_on(
    fl_plate_2d_part_t *pm, const int16_t p[8], uint32_t ti, uint32_t vi,
    float fs, uint32_t blk_id, float dt_v, uint8_t vel, int16_t atk_p,
    uint8_t is_mono_or_leg, uint32_t other_held, uint8_t do_fade)
{
    if (!pm || vi >= FL_P2D_POLY) {
        return;
    }

    if (!pm->inited) {
        memset(pm, 0, sizeof(*pm));
        pm->inited = 1u;
        pm->rng = 0x50324432u ^ (ti * 2654435761u);
        pm->last_blk_id = blk_id - 1u;
        pm->lead_vi = (uint8_t)vi;
        pm->lead_dt = 261.63f / fs;
        fl_tpt_smooth_snap(&pm->sm_stiff,  (float)flm_clampi(p[1], 0, 127) * (1.0f / 127.0f));
        fl_tpt_smooth_snap(&pm->sm_damp,   (float)flm_clampi(p[2], 0, 127) * (1.0f / 127.0f));
        fl_tpt_smooth_snap(&pm->sm_pos,    (float)flm_clampi(p[3], 0, 127) * (1.0f / 127.0f));
        fl_tpt_smooth_snap(&pm->sm_hard,   (float)flm_clampi(p[4], 0, 127) * (1.0f / 127.0f));
        fl_tpt_smooth_snap(&pm->sm_inharm, (float)flm_clampi(p[5], 0, 127) * (1.0f / 127.0f));
        fl_tpt_smooth_snap(&pm->sm_pickup, (float)flm_clampi(p[6], 0, 127) * (1.0f / 127.0f));
        fl_tpt_smooth_snap(&pm->sm_wid,    (float)flm_clampi(p[7], 0, 127) * (1.0f / 127.0f));
    }
    pm->lead_vi = (uint8_t)vi;

    fl_plate_2d_vst_t *vs = &pm->v[vi];
    if (!vs->inited) {
        memset(vs, 0, sizeof(*vs));
        vs->inited = 1u;
        vs->fade_rem = 0u;
    } else {
        uint32_t k;
        if (do_fade) {
            vs->fade_l = vs->last_l;
            vs->fade_r = vs->last_r;
            vs->fade_rem = 64u;
        } else {
            vs->fade_rem = 0u;
        }
        for (k = 0u; k < FL_P2D_MODES; k++) {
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

    uint32_t mat  = (uint32_t)flm_clampi(p[0], 0, (int32_t)FL_P2D_MAT_N - 1);
    float pos01   = (float)flm_clampi(p[3], 0, 127) * (1.0f / 127.0f);
    float hard01  = (float)flm_clampi(p[4], 0, 127) * (1.0f / 127.0f);
    float vel01   = flm_clampf((float)vel * (1.0f / 127.0f), 0.14f, 1.0f);

    float pos_v = flm_clampf(pos01 + (vel01 - 0.6f) * 0.14f, 0.0f, 1.0f);
    float voice_jit = ((float)(vi & 3u) - 1.5f) * 0.45f;
    vs->px = flm_clampf(9.5f - 5.2f * pos_v + voice_jit, 2.5f, 16.5f);
    vs->py = flm_clampf(9.5f + 4.4f * pos_v - voice_jit * 0.7f, 2.5f, 16.5f);

    vs->dt = flm_clampf(dt_v, 1e-5f, 0.42f);
    {
        float dt_mesh = flm_clampf(vs->dt, 0.0005f, 0.16f);
        if (pm->plate_energy < 1e-4f) {
            pm->lead_dt = dt_mesh;
        } else {
            int staccato_retrig = (other_held == 0u);
            int big_jump = (dt_mesh > pm->lead_dt * 1.12f) || (pm->lead_dt > dt_mesh * 1.12f);
            if (staccato_retrig || is_mono_or_leg || big_jump) {
                uint32_t gx, gy;
                pm->plate_fade_l = pm->last_plate_l;
                pm->plate_fade_r = pm->last_plate_r;
                pm->plate_fade_rem = 64u;
                for (gx = 0u; gx < FL_P2D_NX; gx++) {
                    for (gy = 0u; gy < FL_P2D_NY; gy++) {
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
    vs->pitch_drop = (mat == FL_P2D_MAT_TAKO || mat == FL_P2D_MAT_CALFSKIN || mat == FL_P2D_MAT_GONG ||
                      mat == FL_P2D_MAT_WOODBX || mat == FL_P2D_MAT_RATTLE) ? 1.0f : 0.0f;
    vs->bow_ph = (float)(vi & 7u) * 0.125f;

    if (mat == FL_P2D_MAT_WOODBX) {
        vs->bordon_env = vel01 * (0.20f + 0.80f * pos01);
        vs->rattle_env = 0.0f;
        vs->scrape_left = 0u;
    } else if (mat == FL_P2D_MAT_RATTLE) {
        float inharm01 = (float)flm_clampi(p[5], 0, 127) * (1.0f / 127.0f);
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

    float strike_amp = 0.56f * vel01;
    if (atk_p > 20) {
        strike_amp /= (1.0f + 0.04f * (float)(atk_p - 20));
    }
    if (pm->voice_cnt >= 4u) {
        strike_amp *= 0.80f;
    }
    pm->rendered_mask = 0u;
    fl_p2d_inject_strike(pm, mat, vs->px, vs->py, hard01, strike_amp);
}

static inline void fl_plate_2d_render_f32(
    fl_plate_2d_part_t *pm, const int16_t p[8], uint32_t vi,
    float fs, uint32_t blk_id, uint8_t in_steal_fade,
    float dt_v_in, float lead_dt_v, float cut_mod, float shp_mod,
    float sus01, float dec01, int16_t atk_p, uint8_t is_mono, uint8_t gate,
    float amp0, float amp1, float voice_fs_scale,
    float *out_l, float *out_r, uint32_t n)
{
    uint32_t i, k;
    if (!pm || !out_l || !out_r || n == 0u || n > FL_P2D_CTL || vi >= FL_P2D_POLY) {
        return;
    }

    fl_audio_ftz_state_t ftz = fl_audio_ftz_enter();
    fl_plate_2d_vst_t *vs = &pm->v[vi];
    float inv_fs = 1.0f / fs;

    uint32_t mat     = (uint32_t)flm_clampi(p[0], 0, (int32_t)FL_P2D_MAT_N - 1);
    float stiff_tgt  = flm_clampf((float)flm_clampi(p[1], 0, 127) * (1.0f / 127.0f) + shp_mod, 0.0f, 1.0f);
    float damp_tgt   = flm_clampf((float)flm_clampi(p[2], 0, 127) * (1.0f / 127.0f) - cut_mod * 0.25f, 0.0f, 1.0f);
    float pos_tgt    = flm_clampf((float)flm_clampi(p[3], 0, 127) * (1.0f / 127.0f) + cut_mod * 0.35f, 0.0f, 1.0f);
    float hard_tgt   = flm_clampf((float)flm_clampi(p[4], 0, 127) * (1.0f / 127.0f) + cut_mod * 0.75f, 0.0f, 1.0f);
    float inharm_tgt = flm_clampf((float)flm_clampi(p[5], 0, 127) * (1.0f / 127.0f) + shp_mod * 0.65f, 0.0f, 1.0f);
    float pickup_tgt = flm_clampf((float)flm_clampi(p[6], 0, 127) * (1.0f / 127.0f), 0.0f, 1.0f);
    float wid_tgt    = is_mono ? 0.0f : flm_clampf((float)flm_clampi(p[7], 0, 127) * (1.0f / 127.0f), 0.0f, 1.0f);

    float dt_v = flm_clampf(dt_v_in, 1e-5f, 0.42f);
    vs->dt = dt_v;

    float d_amp = (amp1 - amp0) / (float)n;
    int is_perc_mat = (mat == FL_P2D_MAT_MYLAR || mat == FL_P2D_MAT_CALFSKIN ||
                       mat == FL_P2D_MAT_TAKO  || mat == FL_P2D_MAT_CYMBAL ||
                       mat == FL_P2D_MAT_WOODBX || mat == FL_P2D_MAT_RATTLE);

    int new_block = (!in_steal_fade) &&
                    ((pm->rendered_mask == 0u) ||
                     (pm->last_blk_id != blk_id) ||
                     ((pm->rendered_mask & (1u << vi)) != 0u));

    if (new_block) {
        pm->rendered_mask = 0u;
        pm->last_blk_id = blk_id;
        pm->voice_cnt = pm->voice_cnt_acc > 0u ? pm->voice_cnt_acc : 1u;
        pm->voice_cnt_acc = 0u;
        {
            float dt_target = flm_clampf(lead_dt_v, 0.0005f, 0.16f);
            if (pm->plate_energy < 1e-4f) {
                pm->lead_dt = dt_target;
            } else {
                pm->lead_dt += 0.008f * (dt_target - pm->lead_dt);
            }
        }

        float g_sm = fl_tpt_smooth_G(90.0f, fs / (float)n);
        float stiff_c  = fl_tpt_smooth_step(&pm->sm_stiff,  stiff_tgt,  g_sm);
        float damp_c   = fl_tpt_smooth_step(&pm->sm_damp,   damp_tgt,   g_sm);
        float pos_c    = fl_tpt_smooth_step(&pm->sm_pos,    pos_tgt,    g_sm);
        float hard_c   = fl_tpt_smooth_step(&pm->sm_hard,   hard_tgt,   g_sm);
        float inharm_c = fl_tpt_smooth_step(&pm->sm_inharm, inharm_tgt, g_sm);
        float pick_c   = fl_tpt_smooth_step(&pm->sm_pickup, pickup_tgt, g_sm);
        float wid_c    = fl_tpt_smooth_step(&pm->sm_wid,    wid_tgt,    g_sm);
        (void)pos_c;

        float omega1 = FLM_TAU * flm_clampf(pm->lead_dt, 0.0005f, 0.16f);
        float mu_max = 0.055f * (0.15f + 0.85f * stiff_c);
        if (mat == FL_P2D_MAT_MYLAR || mat == FL_P2D_MAT_CALFSKIN || mat == FL_P2D_MAT_TAKO) {
            mu_max *= 0.20f;
        }
        float mu2 = mu_max * mu_max;
        float eig1 = fl_p2d_is_circular(mat) ? 0.0755f : 0.0609f;
        float eig1_bih = eig1 * eig1;
        if (eig1_bih * mu2 > 0.65f * omega1 * omega1) {
            mu2 = (0.65f * omega1 * omega1) / eig1_bih;
        }
        float lam2 = flm_clampf((omega1 * omega1 - eig1_bih * mu2) * (1.0f / eig1), 0.0003f, 0.41f);

        float mat_damp = (mat == FL_P2D_MAT_CALFSKIN || mat == FL_P2D_MAT_TAKO) ? 0.78f
                       : (mat == FL_P2D_MAT_MYLAR)                              ? 0.75f
                       : (mat == FL_P2D_MAT_WOODBX)                             ? 0.80f
                       : (mat == FL_P2D_MAT_RATTLE)                             ? 0.84f
                       : (mat == FL_P2D_MAT_GLASS || mat == FL_P2D_MAT_STEEL)   ? 0.45f : 0.65f;
        float sig0 = (0.00012f + 0.0010f * damp_c * damp_c) * mat_damp;
        float sig1 = (0.00035f + 0.0024f * damp_c) * mat_damp;

        float lx = 7.2f - 3.8f * pick_c;
        float ly = 8.4f - 3.6f * pick_c;
        float rx = 11.8f + 3.8f * pick_c;
        float ry = 10.6f + 3.6f * pick_c;

        float env_tgt = flm_maxf(pm->max_amp_blk, flm_maxf(amp0, amp1));
        pm->max_amp_blk = 0.0f;

        for (i = 0u; i < n; i++) {
            float pl, pr;
            fl_p2d_step_mesh(pm, mat, lam2, mu2, sig0, sig1, inharm_c, lx, ly, rx, ry, &pl, &pr);

            float mid = 0.5f * (pl + pr);
            float sid = 0.5f * (pl - pr) * wid_c;
            float sl = mid + sid;
            float sr = mid - sid;

            float eg_rate = (env_tgt > pm->env_gate) ? 0.035f : 0.0045f;
            pm->env_gate += eg_rate * (env_tgt - pm->env_gate);

            float sq = 0.5f * (sl * sl + sr * sr);
            pm->rms_env += 0.0012f * (sq - pm->rms_env);
            if (pm->rms_env < 0.045f) {
                pm->rms_env = 0.045f;
            }
            float rms_cur = flm_sqrtf(pm->rms_env);
            float agc_g = flm_clampf(0.62f / (0.06f + rms_cur), 0.75f, 1.85f);

            float in_l = sl * agc_g;
            float in_r = sr * agc_g;

            float dcl = in_l - pm->dc_xl + 0.9960f * pm->dc_yl;
            pm->dc_xl = in_l;
            pm->dc_yl = dcl;
            float dcr = in_r - pm->dc_xr + 0.9960f * pm->dc_yr;
            pm->dc_xr = in_r;
            pm->dc_yr = dcr;

            float axl = flm_fabsf(dcl);
            float axr = flm_fabsf(dcr);
            float sat_l = (axl <= 0.80f) ? dcl : (dcl < 0.0f ? -(0.80f + 0.20f * flm_tanhf((axl - 0.80f) * 5.0f)) : (0.80f + 0.20f * flm_tanhf((axl - 0.80f) * 5.0f)));
            float sat_r = (axr <= 0.80f) ? dcr : (dcr < 0.0f ? -(0.80f + 0.20f * flm_tanhf((axr - 0.80f) * 5.0f)) : (0.80f + 0.20f * flm_tanhf((axr - 0.80f) * 5.0f)));
            pm->adaa_l_x1 = dcl;
            pm->adaa_r_x1 = dcr;
            float lp_coef = (mat == FL_P2D_MAT_CYMBAL || mat == FL_P2D_MAT_GLASS || mat == FL_P2D_MAT_STEEL || mat == FL_P2D_MAT_BRONZE || mat == FL_P2D_MAT_GONG)
                          ? (0.78f + 0.14f * hard_c)
                          : (mat == FL_P2D_MAT_MYLAR || mat == FL_P2D_MAT_RATTLE)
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

        pm->dc_xl = fl_p2d_flushf(pm->dc_xl);
        pm->dc_yl = fl_p2d_flushf(pm->dc_yl);
        pm->dc_xr = fl_p2d_flushf(pm->dc_xr);
        pm->dc_yr = fl_p2d_flushf(pm->dc_yr);
        pm->rms_env = fl_p2d_flushf(pm->rms_env);
        pm->env_gate = fl_p2d_flushf(pm->env_gate);
    }

    if (!in_steal_fade) {
        pm->rendered_mask |= (1u << vi);
        pm->last_vi = (uint8_t)vi;
        pm->voice_cnt_acc++;
        if (amp1 > pm->max_amp_blk) {
            pm->max_amp_blk = amp1;
        }
        if (amp0 > pm->max_amp_blk) {
            pm->max_amp_blk = amp0;
        }
    }

    uint32_t active_n = pm->voice_cnt > 0u ? pm->voice_cnt : 1u;
    if (pm->voice_cnt_acc > active_n) {
        active_n = pm->voice_cnt_acc;
    }
    float poly_norm = 1.0f / flm_sqrtf(0.45f + 0.55f * (float)active_n);

    uint32_t ix_v = (uint32_t)flm_clampf(vs->px, 2.0f, 17.0f);
    uint32_t iy_v = (uint32_t)flm_clampf(vs->py, 2.0f, 17.0f);
    float exc_dec = flm_expf(-inv_fs / (0.018f + 0.028f * (1.0f - hard_tgt)));
    float drop_dec = flm_expf(-inv_fs / 0.065f);
    float plate_mix = is_perc_mat ? 0.58f : 0.44f;
    float modal_mix = is_perc_mat ? 0.62f : 0.60f;
    float pan_s = ((vi & 1u) ? 1.0f : -1.0f) * wid_tgt * 0.36f;

    float mg[FL_P2D_MODES], ma1[FL_P2D_MODES], mw_taper[FL_P2D_MODES];
    float drop_amt = (mat == FL_P2D_MAT_TAKO) ? 0.48f : (mat == FL_P2D_MAT_CALFSKIN) ? 0.24f : (mat == FL_P2D_MAT_GONG) ? 0.14f : 0.0f;
    float drop_mul = 1.0f + drop_amt * vs->pitch_drop;
    float r_q_avg = 0.0f;
    for (k = 0u; k < FL_P2D_MODES; k++) {
        float ratio = FL_P2D_MODE_RATIOS[mat][k];
        float stretch = 1.0f + (float)(k * k) * (0.045f * stiff_tgt + 0.11f * inharm_tgt);
        float dt_m = dt_v * ratio * stretch * drop_mul;
        if (dt_m >= 0.42f) {
            mw_taper[k] = 0.0f;
            dt_m = 0.42f;
        } else if (dt_m > 0.32f) {
            mw_taper[k] = 1.0f - (dt_m - 0.32f) * 10.0f;
        } else {
            mw_taper[k] = 1.0f;
        }
        float g = flm_tanf(FLM_PI * dt_m);
        float sustain_f = flm_clampf((1.0f - 0.72f * damp_tgt) * (0.36f + 0.64f * dec01), 0.0f, 1.0f);
        float tau_base = 0.165f * flm_exp2f(sustain_f * 4.10f);
        if (mat == FL_P2D_MAT_GONG || mat == FL_P2D_MAT_BRONZE || mat == FL_P2D_MAT_CYMBAL || mat == FL_P2D_MAT_GLASS) {
            tau_base *= 1.25f;
        } else if (mat == FL_P2D_MAT_WOODBX || mat == FL_P2D_MAT_MYLAR || mat == FL_P2D_MAT_CALFSKIN) {
            tau_base *= 0.94f;
        }
        float tau_m = tau_base / (1.0f + (float)k * (0.34f + 1.15f * damp_tgt));
        float r_q = flm_clampf(1.0f / (FLM_PI * dt_m * fs * tau_m), 0.00065f, 0.28f);
        mg[k]  = g;
        ma1[k] = 1.0f / (1.0f + g * (g + r_q));
        r_q_avg += r_q;
    }
    r_q_avg *= 0.25f;

    float vfs_scale_out = voice_fs_scale * 0.85f;

    float bordon_dec = flm_expf(-inv_fs / (0.075f + 0.130f * (1.0f - damp_tgt)));
    float rattle_dec = flm_expf(-inv_fs / (0.095f + 0.145f * dec01 * (1.0f - 0.35f * damp_tgt)));
    float bordon_amt = 0.0f, helm_mix = 0.0f;
    float gh_base = 0.0f, rh_base = 0.24f, a1h_base = 1.0f;
    float gb_wire = 0.0f, rb_wire = 0.42f, a1b_wire = 1.0f;
    if (mat == FL_P2D_MAT_WOODBX) {
        float f_helm = 74.0f + 32.0f * (1.0f - pos_tgt) + 12.0f * stiff_tgt;
        float dt_h = flm_clampf(f_helm * inv_fs, 0.001f, 0.025f);
        gh_base = flm_tanf(FLM_PI * dt_h);
        rh_base = 0.18f + 0.14f * damp_tgt;
        a1h_base = 1.0f / (1.0f + gh_base * (gh_base + rh_base));
        helm_mix = (0.35f + 0.65f * (1.0f - pos_tgt)) * (1.0f - 0.40f * stiff_tgt) * 0.75f;
        bordon_amt = flm_clampf((pos_tgt - 0.22f) * 1.25f, 0.0f, 1.0f)
                   * (0.35f + 0.65f * (1.0f - 0.55f * damp_tgt))
                   * (0.40f + 0.60f * inharm_tgt);
        float dt_b = flm_clampf((2500.0f + 1600.0f * hard_tgt) * inv_fs, 0.01f, 0.25f);
        gb_wire = flm_tanf(FLM_PI * dt_b);
        rb_wire = 0.42f;
        a1b_wire = 1.0f / (1.0f + gb_wire * (gb_wire + rb_wire));
    } else if (mat == FL_P2D_MAT_RATTLE) {
        float f_gourd = 80.0f + 28.0f * stiff_tgt;
        float dt_h = flm_clampf(f_gourd * inv_fs, 0.001f, 0.025f);
        gh_base = flm_tanf(FLM_PI * dt_h);
        rh_base = 0.20f + 0.12f * damp_tgt;
        a1h_base = 1.0f / (1.0f + gh_base * (gh_base + rh_base));
        helm_mix = (inharm_tgt < 0.30f && pos_tgt < 0.45f) ? 0.72f * (1.0f - inharm_tgt * 2.5f) : 0.0f;
        float dt_b = flm_clampf((1800.0f + 1400.0f * hard_tgt) * inv_fs, 0.01f, 0.25f);
        gb_wire = flm_tanf(FLM_PI * dt_b);
        rb_wire = 0.34f;
        a1b_wire = 1.0f / (1.0f + gb_wire * (gb_wire + rb_wire));
    }
    (void)rh_base;
    (void)rb_wire;

    FL_ALIGN16 float mode_w_a[4];
    for (k = 0u; k < FL_P2D_MODES; k++) {
        float mw;
        if (mat == FL_P2D_MAT_CYMBAL || mat == FL_P2D_MAT_RATTLE) {
            static const float wc[4] = { 0.42f, 0.80f, 0.98f, 0.88f };
            mw = wc[k] * (0.65f + 0.65f * (k >= 1u ? pos_tgt : (1.0f - pos_tgt * 0.4f)));
        } else if (mat == FL_P2D_MAT_GONG) {
            static const float wg[4] = { 0.78f, 0.86f, 0.74f, 0.58f };
            mw = wg[k] * (0.70f + 0.55f * pos_tgt);
        } else if (mat == FL_P2D_MAT_GLASS || mat == FL_P2D_MAT_BRONZE || mat == FL_P2D_MAT_STEEL) {
            static const float wm[4] = { 0.72f, 0.68f, 0.62f, 0.52f };
            mw = wm[k] * ((k == 0u) ? (1.0f - 0.32f * pos_tgt) : (0.55f + 0.85f * pos_tgt));
        } else {
            mw = (k == 0u) ? 1.0f : (0.28f + 0.65f * pos_tgt) * (1.0f / (1.0f + 0.35f * (float)k));
        }
        if (k >= 2u && hard_tgt < 0.35f) {
            mw *= (0.35f + 1.85f * hard_tgt);
        }
        mode_w_a[k] = mw * mw_taper[k];
    }
    const fl_f32x4_t v_mg     = fl_vloadu4(mg);
    const fl_f32x4_t v_ma1    = fl_vloadu4(ma1);
    const fl_f32x4_t v_mg_ma1 = fl_vmul4(v_mg, v_ma1);
    const fl_f32x4_t v_mode_w = fl_vload4(mode_w_a);
    const fl_f32x4_t v_m_two  = fl_vsplat4(2.0f);
    const fl_f32x4_t v_m_lo4  = fl_vsplat4(-4.0f);
    const fl_f32x4_t v_m_hi4  = fl_vsplat4(4.0f);
    fl_f32x4_t v_s1 = fl_vloadu4(vs->s1);
    fl_f32x4_t v_s2 = fl_vloadu4(vs->s2);

    for (i = 0u; i < n; i++) {
        float amp_cur = amp0 + d_amp * (float)i;
        float g_voice = amp_cur * vfs_scale_out;

        float n_tap = fl_p2d_rng_uni(&pm->rng);
        float mallet_gain = 1.12f + 0.45f * damp_tgt;
        float m_raw = vs->exc_env * mallet_gain * (0.72f + 0.28f * hard_tgt * n_tap);
        float mallet_exc = m_raw - vs->exc_hp_z;
        vs->exc_hp_z += 0.28f * mallet_exc;
        vs->exc_env *= exc_dec;
        vs->pitch_drop *= drop_dec;

        float rattle_pulse = 0.0f;
        if (mat == FL_P2D_MAT_RATTLE) {
            if (vs->scrape_left > 0u) {
                if (vs->scrape_cd > 0u) {
                    vs->scrape_cd--;
                } else {
                    rattle_pulse += (0.55f + 0.55f * hard_tgt) * vs->vel01;
                    vs->scrape_left--;
                    uint32_t base_gap = (uint32_t)(420.0f + 340.0f * (1.0f - pos_tgt));
                    int32_t j_gap = (int32_t)(n_tap * 110.0f);
                    vs->scrape_cd = (uint16_t)flm_clampi((int32_t)base_gap + j_gap, 180, 1100);
                }
            }
            if (vs->rattle_env > 0.004f) {
                float u_rnd = 0.5f * (fl_p2d_rng_uni(&pm->rng) + 1.0f);
                float prob = (0.014f + 0.042f * inharm_tgt) * vs->rattle_env;
                if (u_rnd < prob) {
                    rattle_pulse += (0.40f + 0.55f * hard_tgt) * vs->rattle_env * (n_tap >= 0.0f ? 1.0f : -0.85f);
                }
                vs->rattle_env *= rattle_dec;
            }
        }

        float bow_exc = 0.0f;
        if ((mat == FL_P2D_MAT_GLASS || mat == FL_P2D_MAT_STEEL || mat == FL_P2D_MAT_BRONZE || mat == FL_P2D_MAT_GONG) &&
            sus01 > 0.88f && gate && atk_p >= 16) {
            vs->bow_ph += dt_v;
            if (vs->bow_ph >= 1.0f) {
                vs->bow_ph -= 1.0f;
            }
            float bow_drv = (sus01 - 0.88f) * (1.0f / 0.12f);
            float pitch_comp = flm_clampf(dt_v / 0.006f, 0.25f, 1.0f);
            float fric = flm_sin_turns(vs->bow_ph) + 0.22f * flm_sin_turns(vs->bow_ph * 2.0f) + 0.025f * n_tap;
            bow_exc = fric * bow_drv * pitch_comp * (0.0018f + 0.90f * r_q_avg) * (0.65f + 0.35f * hard_tgt);
        }

        float mat_burst = 0.0f;
        if (mat == FL_P2D_MAT_MYLAR && pos_tgt > 0.45f && vs->exc_env > 0.002f) {
            float snare_amt = (pos_tgt - 0.45f) * 1.6f * (0.35f + 0.65f * inharm_tgt);
            mat_burst = n_tap * vs->exc_env * snare_amt * 0.85f;
        } else if ((mat == FL_P2D_MAT_CYMBAL || mat == FL_P2D_MAT_GONG) && vs->exc_env > 0.002f) {
            float shim_amt = (mat == FL_P2D_MAT_CYMBAL) ? 0.68f : 0.30f;
            mat_burst = n_tap * vs->exc_env * shim_amt * (0.45f + 0.55f * hard_tgt);
        }

        float exc_in = (mallet_exc + bow_exc) * vs->vel01 + rattle_pulse * 0.55f;
        pm->exc_grid[ix_v][iy_v] = flm_clampf(pm->exc_grid[ix_v][iy_v] + (exc_in + mat_burst * 0.40f) * 0.14f, -0.5f, 0.5f);

        fl_f32x4_t v3 = fl_vfma4(fl_vsplat4(exc_in), v_mode_w, fl_vsub4(fl_vsplat4(0.0f), v_s2));
        fl_f32x4_t v1 = fl_vfma4(v_mg_ma1, v3, fl_vmul4(v_ma1, v_s1));
        fl_f32x4_t v2 = fl_vfma4(v_mg, v1, v_s2);
        v_s1 = fl_vclamp4(fl_vsub4(fl_vmul4(v_m_two, v1), v_s1), v_m_lo4, v_m_hi4);
        v_s2 = fl_vclamp4(fl_vsub4(fl_vmul4(v_m_two, v2), v_s2), v_m_lo4, v_m_hi4);
        float mod_sum = fl_vhsum4(v1);
        float post_noise = mat_burst * vs->vel01;

        if (mat == FL_P2D_MAT_WOODBX) {
            float h_drv = exc_in * (0.65f + 0.35f * (1.0f - pos_tgt));
            float hv3 = h_drv - vs->helm_s2;
            float hv1 = a1h_base * vs->helm_s1 + gh_base * a1h_base * hv3;
            float hv2 = vs->helm_s2 + gh_base * hv1;
            vs->helm_s1 = flm_clampf(2.0f * hv1 - vs->helm_s1, -4.0f, 4.0f);
            vs->helm_s2 = flm_clampf(2.0f * hv2 - vs->helm_s2, -4.0f, 4.0f);
            mod_sum += hv1 * helm_mix;

            if (bordon_amt > 0.001f) {
                float p_vel = flm_fabsf(mod_sum) + 0.35f * vs->bordon_env;
                float wire_in = (p_vel > 0.025f) ? (p_vel - 0.025f) * n_tap * (0.55f + 0.75f * vs->vel01) : 0.0f;
                float bv3 = wire_in - vs->bordon_s2;
                float bv1 = a1b_wire * vs->bordon_s1 + gb_wire * a1b_wire * bv3;
                float bv2 = vs->bordon_s2 + gb_wire * bv1;
                vs->bordon_s1 = flm_clampf(2.0f * bv1 - vs->bordon_s1, -4.0f, 4.0f);
                vs->bordon_s2 = flm_clampf(2.0f * bv2 - vs->bordon_s2, -4.0f, 4.0f);
                post_noise += bv1 * bordon_amt * 0.85f;
            }
            vs->bordon_env *= bordon_dec;
        } else if (mat == FL_P2D_MAT_RATTLE) {
            if (helm_mix > 0.001f) {
                float hv3 = exc_in - vs->helm_s2;
                float hv1 = a1h_base * vs->helm_s1 + gh_base * a1h_base * hv3;
                float hv2 = vs->helm_s2 + gh_base * hv1;
                vs->helm_s1 = flm_clampf(2.0f * hv1 - vs->helm_s1, -4.0f, 4.0f);
                vs->helm_s2 = flm_clampf(2.0f * hv2 - vs->helm_s2, -4.0f, 4.0f);
                mod_sum += hv1 * helm_mix;
            }
            if (inharm_tgt >= 0.25f) {
                float bv3 = rattle_pulse * 1.45f - vs->bordon_s2;
                float bv1 = a1b_wire * vs->bordon_s1 + gb_wire * a1b_wire * bv3;
                float bv2 = vs->bordon_s2 + gb_wire * bv1;
                vs->bordon_s1 = flm_clampf(2.0f * bv1 - vs->bordon_s1, -4.0f, 4.0f);
                vs->bordon_s2 = flm_clampf(2.0f * bv2 - vs->bordon_s2, -4.0f, 4.0f);
                post_noise += bv1 * 0.65f;
            }
        }

        float ms_sq = mod_sum * mod_sum;
        float lvl_coef = (ms_sq > vs->rms_sq) ? 0.0075f : 0.00023f;
        vs->rms_sq += lvl_coef * (ms_sq - vs->rms_sq);
        float g_lvl = flm_clampf(0.64f / (0.12f + flm_sqrtf(vs->rms_sq)), 0.85f, 3.00f);
        float raw_l = (mod_sum * g_lvl + post_noise) * (1.0f + pan_s);
        float raw_r = (mod_sum * g_lvl + post_noise) * (1.0f - pan_s);
        float ar_l = raw_l < 0.0f ? -raw_l : raw_l;
        float ar_r = raw_r < 0.0f ? -raw_r : raw_r;
        float ml = (ar_l <= 0.85f) ? raw_l : (raw_l < 0.0f ? -(0.85f + 0.15f * flm_tanhf((ar_l - 0.85f) * 6.6f)) : (0.85f + 0.15f * flm_tanhf((ar_l - 0.85f) * 6.6f)));
        float mr = (ar_r <= 0.85f) ? raw_r : (raw_r < 0.0f ? -(0.85f + 0.15f * flm_tanhf((ar_r - 0.85f) * 6.6f)) : (0.85f + 0.15f * flm_tanhf((ar_r - 0.85f) * 6.6f)));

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
        float sum_l = p_l + v_l;
        float sum_r = p_r + v_r;
        float as_l = sum_l < 0.0f ? -sum_l : sum_l;
        float as_r = sum_r < 0.0f ? -sum_r : sum_r;
        out_l[i] += (as_l <= 0.55f) ? sum_l : (sum_l < 0.0f ? -(0.55f + 0.055f * flm_tanhf((as_l - 0.55f) * 18.1818f)) : (0.55f + 0.055f * flm_tanhf((as_l - 0.55f) * 18.1818f)));
        out_r[i] += (as_r <= 0.55f) ? sum_r : (sum_r < 0.0f ? -(0.55f + 0.055f * flm_tanhf((as_r - 0.55f) * 18.1818f)) : (0.55f + 0.055f * flm_tanhf((as_r - 0.55f) * 18.1818f)));
    }

    fl_vstoreu4(vs->s1, v_s1);
    fl_vstoreu4(vs->s2, v_s2);
    for (k = 0u; k < FL_P2D_MODES; k++) {
        vs->s1[k] = fl_p2d_flushf(vs->s1[k]);
        vs->s2[k] = fl_p2d_flushf(vs->s2[k]);
    }
    vs->helm_s1    = fl_p2d_flushf(vs->helm_s1);
    vs->helm_s2    = fl_p2d_flushf(vs->helm_s2);
    vs->bordon_s1  = fl_p2d_flushf(vs->bordon_s1);
    vs->bordon_s2  = fl_p2d_flushf(vs->bordon_s2);
    vs->bordon_env = fl_p2d_flushf(vs->bordon_env);
    vs->rattle_env = fl_p2d_flushf(vs->rattle_env);
    fl_audio_ftz_leave(ftz);
}

#ifdef __cplusplus
}
#endif

#endif /* FL_ORIG_PLATE_2D_KERNEL_H */
