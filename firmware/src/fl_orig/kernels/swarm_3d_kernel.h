/* SPDX-License-Identifier: MPL-2.0 OR GPL-3.0-only */
/* FL-Provenance: ORIGINAL_SOLO_AUTHORED */
/* Pure C11 multi-instance #87 SWARM-3D Binaural 3D Spatial Particle Swarm Synthesizer Kernel:
 *   - O(1) 24-particle 3D spatial pool smoothly shared across active voices
 *   - 6 continuous 3D motion trajectories: ORBIT, VORTEX, FLOCK, FLY-THRU, ABYSSAL, RAIN 3D
 *   - 6 Nyquist-safe particle timbres: SUB MASS, VOX FORM, METAL FM, FLUID DRP, CHITIN, CHOIR CLD
 *   - Physical binaural 3D acoustic renderer (Doppler, distance attenuation, air absorption,
 *     ILD, contralateral head shadow, 4-point Hermite fractional ITD delay line)
 *   - 4-lane portable SIMD kinematics, oscillator, and Catmull-Rom ITD accumulation
 *   - Includes ../fx/ambi_vbap_kernel.h for optional FOA (MagLS binaural) / 2D VBAP spatialization
 * Zero mutable globals, zero heap, zero dependency on Felucca core headers. */
#ifndef FL_ORIG_SWARM_3D_KERNEL_H
#define FL_ORIG_SWARM_3D_KERNEL_H

#include "../fl_orig_dsp.h"
#include "../fl_orig_wdf.h"
#include "../fx/ambi_vbap_kernel.h"

#ifdef __cplusplus
extern "C" {
#endif

#define FL_SWARM3D_PARTS      24u
#define FL_SWARM3D_ITD_LEN    128u
#define FL_SWARM3D_ITD_MASK   (FL_SWARM3D_ITD_LEN - 1u)
#define FL_SWARM3D_MOT_N      6u
#define FL_SWARM3D_TMB_N      6u
#ifndef FL_SWARM3D_MAX_VOICES
#define FL_SWARM3D_MAX_VOICES 32u
#endif
#define FL_SWARM3D_MAX_BLK    128u

enum {
    FL_SW3D_MOT_ORBIT = 0,
    FL_SW3D_MOT_VORTEX,
    FL_SW3D_MOT_FLOCK,
    FL_SW3D_MOT_FLYTHRU,
    FL_SW3D_MOT_ABYSSAL,
    FL_SW3D_MOT_RAIN3D
};

enum {
    FL_SW3D_TMB_SUBMASS = 0,
    FL_SW3D_TMB_VOXFORM,
    FL_SW3D_TMB_METALFM,
    FL_SW3D_TMB_FLUIDDRP,
    FL_SW3D_TMB_CHITIN,
    FL_SW3D_TMB_CHOIRCLD
};

typedef struct {
    float    dly[FL_SWARM3D_ITD_LEN];
    float    x, y, z;
    float    vx, vy, vz;
    float    ph, mod_ph, sub_ph;
    float    air_lp, hs_lp_l, hs_lp_r;
    float    env, env_tgt;
    float    seed_u, seed_v, orbit_mul, pitch_off;
    float    itd_cur, itd_prev;
    float    g_l_cur, g_l_prev;
    float    g_r_cur, g_r_prev;
    float    dop_cur, dop_prev;
    float    att_cur, att_prev;
    float    g_air, g_hs_l, g_hs_r;
    uint32_t widx;
    uint8_t  owner_vi;
    uint8_t  pending_vi;
    uint8_t  kin_inited;
    uint8_t  rsv;
} fl_swarm3d_p_t;

typedef struct {
    float    dt;
    float    vel01;
    float    poly_sm;
    float    rms_env;
    float    dc_xl, dc_yl;
    float    dc_xr, dc_yr;
    float    adaa_l_x1, adaa_l_F1;
    float    adaa_r_x1, adaa_r_F1;
    uint32_t rng;
    uint8_t  inited;
    uint8_t  rsv[3];
} fl_swarm3d_vst_t;

typedef struct {
    fl_swarm3d_p_t   p[FL_SWARM3D_PARTS];
    fl_swarm3d_vst_t v[FL_SWARM3D_MAX_VOICES];
    fl_tpt_smooth_t  sm_dens;
    fl_tpt_smooth_t  sm_scale;
    fl_tpt_smooth_t  sm_doppler;
    fl_tpt_smooth_t  sm_air;
    fl_tpt_smooth_t  sm_mic;
    fl_tpt_smooth_t  sm_stereo;
    float            swarm_t;
    float            mic_ph;
    uint32_t         rendered_mask;
    uint32_t         rng;
    uint8_t          last_vi;
    uint8_t          active_v_cnt;
    uint8_t          inited;
    uint8_t          prev_motion;
} fl_swarm3d_part_t;

static inline float fl_sw3d_clampf(float x, float lo, float hi)
{
    return x < lo ? lo : (x > hi ? hi : x);
}

static inline float fl_sw3d_flushf(float x)
{
    if (!(x >= -32.0f && x <= 32.0f))
        return 0.0f;
    return flm_flush(x);
}

static inline float fl_sw3d_wrap01(float x)
{
    x -= flm_floorf(x);
    if (x < 0.0f) x += 1.0f;
    if (x >= 1.0f) x -= 1.0f;
    return x;
}

static inline float fl_sw3d_sin_turns_fast(float ph)
{
    float x = (ph - flm_floorf(ph + 0.5f)) * FLM_TAU;
    float x2 = x * x;
    float p = 1.345176048e-10f;
    p = p * x2 - 2.467706523e-08f;
    p = p * x2 + 2.752946668e-06f;
    p = p * x2 - 1.984015614e-04f;
    p = p * x2 + 8.333310417e-03f;
    p = p * x2 - 1.666666459e-01f;
    p = p * x2 + 9.999999946e-01f;
    return p * x;
}

static inline float fl_sw3d_cos_turns(float ph)
{
    return fl_sw3d_sin_turns_fast(ph + 0.25f);
}

static inline fl_f32x4_t fl_sw3d_vcos_turns4(fl_f32x4_t ph)
{
    return fl_vsin_turns4(fl_vadd4(ph, fl_vsplat4(0.25f)));
}

/* Exact 4-lane one-pole TPT coefficient G = tan(pi*fc/fs) / (1 + tan(pi*fc/fs)) = sin / (sin + cos). */
static inline fl_f32x4_t fl_sw3d_tpt_g4(fl_f32x4_t fc_hz, float inv_fs)
{
    fl_f32x4_t ph = fl_vmul4(fc_hz, fl_vsplat4(0.5f * inv_fs));
    fl_f32x4_t s = fl_vsin_turns4(ph);
    fl_f32x4_t c = fl_sw3d_vcos_turns4(ph);
    return fl_vdiv4(s, fl_vadd4(s, c));
}

static inline float fl_sw3d_fast_tanh_scalar(float x)
{
    if (x >= 4.5f) return 1.0f;
    if (x <= -4.5f) return -1.0f;
    float x2 = x * x;
    return (x * (945.0f + x2 * (105.0f + x2))) / (945.0f + x2 * (420.0f + 15.0f * x2));
}

/* 4-lane F1(x) = |x| + log1p(exp(-2|x|)) - ln(2) using fast float32 exp + artanh log1p. */
static inline fl_f32x4_t fl_sw3d_tanh_F1_4(fl_f32x4_t x)
{
    const fl_f32x4_t v_ln2 = fl_vsplat4(0.69314718f);
    const fl_f32x4_t v_2   = fl_vsplat4(2.0f);
    fl_f32x4_t ax = fl_vabs4(x);
    fl_f32x4_t x2 = fl_vmul4(x, x);
    fl_f32x4_t taylor = fl_vmul4(x2, fl_vfma4(x2, fl_vfma4(x2, fl_vsplat4(1.0f / 45.0f), fl_vsplat4(-1.0f / 12.0f)), fl_vsplat4(0.5f)));
    fl_f32x4_t u = fl_vexp_4(fl_vmul4(fl_vsplat4(-2.0f), ax));
    fl_f32x4_t v = fl_vdiv4(u, fl_vadd4(v_2, u));
    fl_f32x4_t v2 = fl_vmul4(v, v);
    fl_f32x4_t p = fl_vfma4(v2, fl_vsplat4(1.0f / 9.0f), fl_vsplat4(1.0f / 7.0f));
    p = fl_vfma4(v2, p, fl_vsplat4(1.0f / 5.0f));
    p = fl_vfma4(v2, p, fl_vsplat4(1.0f / 3.0f));
    p = fl_vfma4(v2, p, fl_vsplat4(1.0f));
    fl_f32x4_t lp = fl_vmul4(fl_vmul4(v_2, v), p);
    fl_f32x4_t mid = fl_vsub4(fl_vadd4(ax, lp), v_ln2);
    fl_f32x4_t big = fl_vsub4(ax, v_ln2);
    fl_f32x4_t res = fl_vselect_gt4(fl_vsplat4(0.05f), ax, taylor, mid);
    return fl_vselect_gt4(ax, fl_vsplat4(18.0f), big, res);
}

/* Cached-F1 ADAA1 tanh using fast float32 exp + artanh log1p (< 3e-7 error, zero double libm). */
static inline float fl_sw3d_tanh_adaa1_with_F1(float x, float Fx, float *x1, float *F1_prev)
{
    float dx = x - *x1;
    float y;
    if (flm_fabsf(dx) < 2e-2f) {
        y = fl_sw3d_fast_tanh_scalar(0.5f * (x + *x1));
    } else {
        y = (Fx - *F1_prev) / dx;
        if (y > 1.0f) y = 1.0f;
        else if (y < -1.0f) y = -1.0f;
    }
    *x1 = x;
    *F1_prev = Fx;
    return y;
}

static inline float fl_sw3d_tanh_adaa1(float x, float *x1, float *F1_prev)
{
    FL_ALIGN16 float fa[4] = {0.0f, 0.0f, 0.0f, 0.0f};
    fl_vstore4(fa, fl_sw3d_tanh_F1_4(fl_vsplat4(x)));
    return fl_sw3d_tanh_adaa1_with_F1(x, fa[0], x1, F1_prev);
}

static inline fl_f32x4_t fl_sw3d_vpolyblep4(fl_f32x4_t p, fl_f32x4_t dt)
{
    const fl_f32x4_t v_0 = fl_vsplat4(0.0f);
    const fl_f32x4_t v_1 = fl_vsplat4(1.0f);
    const fl_f32x4_t v_2 = fl_vsplat4(2.0f);
    fl_f32x4_t safe_dt = fl_vmax4(dt, fl_vsplat4(1e-6f));
    fl_f32x4_t inv_dt = fl_vdiv4(v_1, safe_dt);
    fl_f32x4_t t0 = fl_vmul4(p, inv_dt);
    fl_f32x4_t b0 = fl_vsub4(fl_vmul4(t0, fl_vsub4(v_2, t0)), v_1);
    fl_f32x4_t t1 = fl_vmul4(fl_vsub4(p, v_1), inv_dt);
    fl_f32x4_t b1 = fl_vfma4(t1, fl_vadd4(t1, v_2), v_1);
    fl_f32x4_t r = fl_vselect_gt4(dt, p, b0, v_0);
    r = fl_vselect_gt4(p, fl_vsub4(v_1, dt), b1, r);
    fl_f32x4_t valid_hi = fl_vselect_gt4(fl_vsplat4(0.49f), dt, r, v_0);
    return fl_vselect_gt4(dt, fl_vsplat4(1e-6f), valid_hi, v_0);
}

static inline float fl_sw3d_polyblep(float p, float dt)
{
    if (dt <= 1e-6f || dt >= 0.49f)
        return 0.0f;
    if (p < dt) {
        float t = p / dt;
        return t + t - t * t - 1.0f;
    }
    if (p > 1.0f - dt) {
        float t = (p - 1.0f) / dt;
        return t * t + t + t + 1.0f;
    }
    return 0.0f;
}

static inline float fl_sw3d_saw_blep(float p, float dt)
{
    return (2.0f * p - 1.0f) - fl_sw3d_polyblep(p, dt);
}

static inline float fl_sw3d_pulse_blep(float p, float dt, float pw)
{
    float s = (p < pw) ? 1.0f : -1.0f;
    float p2 = fl_sw3d_wrap01(p - pw);
    s += fl_sw3d_polyblep(p, dt);
    s -= fl_sw3d_polyblep(p2, dt);
    return s;
}

static inline void fl_swarm3d_init_part(fl_swarm3d_part_t *pm, const int16_t p8[8])
{
    uint32_t j;
    if (!pm)
        return;
    memset(pm, 0, sizeof *pm);
    pm->inited = 1u;
    pm->rng = 0x53573344u;
    pm->prev_motion = (uint8_t)flm_clampi(p8 ? (int32_t)p8[0] : 0, 0, (int32_t)FL_SWARM3D_MOT_N - 1);

    fl_tpt_smooth_snap(&pm->sm_dens,    (float)flm_clampi(p8 ? (int32_t)p8[2] : 96, 0, 127) * (1.0f / 127.0f));
    fl_tpt_smooth_snap(&pm->sm_scale,   (float)flm_clampi(p8 ? (int32_t)p8[3] : 56, 0, 127) * (1.0f / 127.0f));
    fl_tpt_smooth_snap(&pm->sm_doppler, (float)flm_clampi(p8 ? (int32_t)p8[4] : 48, 0, 127) * (1.0f / 127.0f));
    fl_tpt_smooth_snap(&pm->sm_air,     (float)flm_clampi(p8 ? (int32_t)p8[5] : 42, 0, 127) * (1.0f / 127.0f));
    fl_tpt_smooth_snap(&pm->sm_mic,     (float)flm_clampi(p8 ? (int32_t)p8[6] : 36, 0, 127) * (1.0f / 127.0f));
    fl_tpt_smooth_snap(&pm->sm_stereo,  (float)flm_clampi(p8 ? (int32_t)p8[7] : 108, 0, 127) * (1.0f / 127.0f));

    for (j = 0u; j < FL_SWARM3D_PARTS; j++) {
        fl_swarm3d_p_t *pt = &pm->p[j];
        float u = ((float)j + 0.5f) / (float)FL_SWARM3D_PARTS;
        float v = fl_sw3d_wrap01((float)j * 0.6180339887f + 0.137f);
        float cents = ((v * 2.0f - 1.0f) * 14.0f) + ((j & 1u) ? 2.5f : -2.5f);
        pt->seed_u = u;
        pt->seed_v = v;
        pt->orbit_mul = 0.58f + 0.88f * fl_sw3d_wrap01((float)j * 0.38196601f);
        pt->pitch_off = flm_exp2f(cents * (1.0f / 1200.0f));
        pt->ph = fl_sw3d_wrap01((float)j * 0.2931f);
        pt->mod_ph = fl_sw3d_wrap01((float)j * 0.4717f);
        pt->sub_ph = fl_sw3d_wrap01((float)j * 0.1729f);
        pt->owner_vi = 0xFFu;
        pt->pending_vi = 0xFFu;
        pt->dop_cur = pt->dop_prev = 1.0f;
        pt->g_l_cur = pt->g_l_prev = 0.707f;
        pt->g_r_cur = pt->g_r_prev = 0.707f;
        pt->att_cur = pt->att_prev = 1.0f;
        pt->g_air = 0.75f;
        pt->g_hs_l = 0.85f;
        pt->g_hs_r = 0.85f;
    }
}

static inline void fl_swarm3d_assign_particles(fl_swarm3d_part_t *pm,
                                               uint32_t active_mask,
                                               uint32_t n_voices,
                                               uint32_t focus_vi,
                                               int allow_immediate)
{
    uint32_t k, j, quota;
    uint32_t active_vis[FL_SWARM3D_MAX_VOICES];
    uint32_t owned[FL_SWARM3D_MAX_VOICES];
    uint32_t n_act = 0u;
    uint32_t nv = (n_voices > FL_SWARM3D_MAX_VOICES) ? FL_SWARM3D_MAX_VOICES : n_voices;

    for (k = 0u; k < nv; k++) {
        owned[k] = 0u;
        if ((active_mask & (1u << k)) != 0u)
            active_vis[n_act++] = k;
    }
    if (n_act == 0u)
        return;

    for (j = 0u; j < FL_SWARM3D_PARTS; j++) {
        uint8_t o = pm->p[j].owner_vi;
        if (o < nv && (active_mask & (1u << o)) != 0u) {
            owned[o]++;
        } else {
            pm->p[j].owner_vi = 0xFFu;
            pm->p[j].pending_vi = 0xFFu;
            pm->p[j].env = 0.0f;
            pm->p[j].env_tgt = 0.0f;
        }
    }

    quota = FL_SWARM3D_PARTS / n_act;
    if (quota < 1u)
        quota = 1u;

    for (j = 0u; j < FL_SWARM3D_PARTS; j++) {
        uint32_t best_a = 0u, dst;
        if (pm->p[j].owner_vi != 0xFFu)
            continue;
        for (k = 1u; k < n_act; k++) {
            if (owned[active_vis[k]] < owned[active_vis[best_a]])
                best_a = k;
        }
        dst = active_vis[best_a];
        pm->p[j].owner_vi = (uint8_t)dst;
        pm->p[j].pending_vi = 0xFFu;
        pm->p[j].env = 0.0f;
        pm->p[j].env_tgt = 1.0f;
        owned[dst]++;
    }

    for (k = 0u; k < n_act; k++) {
        uint32_t dst = (k == 0u && focus_vi < nv && (active_mask & (1u << focus_vi)) != 0u)
                     ? focus_vi
                     : active_vis[k];
        uint32_t pending_for_dst = 0u;
        uint32_t cur_plus_pend;
        for (j = 0u; j < FL_SWARM3D_PARTS; j++) {
            if (pm->p[j].pending_vi == dst)
                pending_for_dst++;
        }
        cur_plus_pend = owned[dst] + pending_for_dst;
        while (cur_plus_pend < quota) {
            uint32_t donor_vi = 0xFFu;
            uint32_t donor_cnt = 1u;
            uint32_t a, pick = FL_SWARM3D_PARTS;
            for (a = 0u; a < n_act; a++) {
                uint32_t avi = active_vis[a];
                if (avi != dst && owned[avi] > donor_cnt) {
                    donor_cnt = owned[avi];
                    donor_vi = avi;
                }
            }
            if (donor_vi == 0xFFu)
                break;

            for (j = 0u; j < FL_SWARM3D_PARTS; j++) {
                if (pm->p[j].owner_vi == donor_vi && pm->p[j].pending_vi == 0xFFu) {
                    pick = j;
                    break;
                }
            }
            if (pick == FL_SWARM3D_PARTS)
                break;

            if (allow_immediate && owned[dst] < 2u) {
                pm->p[pick].owner_vi = (uint8_t)dst;
                pm->p[pick].pending_vi = 0xFFu;
                pm->p[pick].env = 0.0f;
                pm->p[pick].env_tgt = 1.0f;
                owned[donor_vi]--;
                owned[dst]++;
            } else {
                pm->p[pick].pending_vi = (uint8_t)dst;
                pm->p[pick].env_tgt = 0.0f;
            }
            cur_plus_pend++;
        }
    }
    pm->active_v_cnt = (uint8_t)n_act;
}

static inline void fl_sw3d_eval_trajectory(const fl_swarm3d_p_t *pt, uint32_t motion, float t_sec,
                                           float scale_m, float *ox, float *oy, float *oz,
                                           float *ovx, float *ovy, float *ovz)
{
    float u = pt->seed_u;
    float v = pt->seed_v;
    float om = pt->orbit_mul;

    if (motion == FL_SW3D_MOT_VORTEX) {
        float w = (1.65f + 2.35f / (0.28f + u)) * (0.75f + 0.50f * om);
        float ph = t_sec * (w * (1.0f / FLM_TAU)) + v;
        float br_ph = t_sec * 0.36f + u;
        float br = 0.5f + 0.5f * fl_sw3d_sin_turns_fast(br_ph);
        float d_br = 0.5f * FLM_TAU * 0.36f * fl_sw3d_cos_turns(br_ph);
        float r_rad = scale_m * (0.14f + 0.82f * br);
        float dr_dt = scale_m * 0.82f * d_br;
        float c = fl_sw3d_cos_turns(ph);
        float s = fl_sw3d_sin_turns_fast(ph);
        float z_ph = t_sec * (0.48f * om) + v * 1.3f;
        *ox = r_rad * c;
        *oy = r_rad * s;
        *oz = scale_m * 0.42f * fl_sw3d_sin_turns_fast(z_ph);
        *ovx = dr_dt * c - r_rad * w * s;
        *ovy = dr_dt * s + r_rad * w * c;
        *ovz = scale_m * 0.42f * FLM_TAU * (0.48f * om) * fl_sw3d_cos_turns(z_ph);
        return;
    }

    if (motion == FL_SW3D_MOT_FLOCK) {
        float fc_x = scale_m * 0.42f * fl_sw3d_sin_turns_fast(t_sec * 0.19f);
        float fc_y = scale_m * 0.42f * fl_sw3d_sin_turns_fast(t_sec * 0.14f + 0.25f);
        float fc_z = scale_m * 0.24f * fl_sw3d_sin_turns_fast(t_sec * 0.23f + 0.12f);
        float dfc_x = scale_m * 0.42f * FLM_TAU * 0.19f * fl_sw3d_cos_turns(t_sec * 0.19f);
        float dfc_y = scale_m * 0.42f * FLM_TAU * 0.14f * fl_sw3d_cos_turns(t_sec * 0.14f + 0.25f);
        float dfc_z = scale_m * 0.24f * FLM_TAU * 0.23f * fl_sw3d_cos_turns(t_sec * 0.23f + 0.12f);
        float f1 = 0.55f * om;
        float f2 = 0.72f * (1.4f - 0.4f * u);
        float f3 = 0.41f + 0.35f * v;
        float amp = scale_m * (0.18f + 0.38f * u);
        *ox = fc_x + amp * fl_sw3d_sin_turns_fast(t_sec * f1 + v);
        *oy = fc_y + amp * fl_sw3d_sin_turns_fast(t_sec * f2 + u + 0.25f);
        *oz = fc_z + amp * 0.65f * fl_sw3d_sin_turns_fast(t_sec * f3 + u * 0.5f + v);
        *ovx = dfc_x + amp * FLM_TAU * f1 * fl_sw3d_cos_turns(t_sec * f1 + v);
        *ovy = dfc_y + amp * FLM_TAU * f2 * fl_sw3d_cos_turns(t_sec * f2 + u + 0.25f);
        *ovz = dfc_z + amp * 0.65f * FLM_TAU * f3 * fl_sw3d_cos_turns(t_sec * f3 + u * 0.5f + v);
        return;
    }

    if (motion == FL_SW3D_MOT_FLYTHRU) {
        float f = 0.46f + 0.58f * om;
        float ph = t_sec * f + u * 1.13f + v * 0.71f;
        float s = fl_sw3d_sin_turns_fast(ph);
        float c = fl_sw3d_cos_turns(ph);
        float ux = fl_sw3d_cos_turns(u);
        float uy = fl_sw3d_sin_turns_fast(u);
        float px = -uy;
        float py = ux;
        float miss = (0.75f + 0.16f * scale_m) * (v * 2.0f - 1.0f);
        float along = scale_m * 1.05f * s;
        float d_along = scale_m * 1.05f * FLM_TAU * f * c;
        float lat = miss + scale_m * 0.18f * fl_sw3d_sin_turns_fast(ph * 2.0f);
        float d_lat = scale_m * 0.18f * FLM_TAU * (2.0f * f) * fl_sw3d_cos_turns(ph * 2.0f);
        *ox = ux * along + px * lat;
        *oy = uy * along + py * lat;
        *oz = scale_m * 0.28f * fl_sw3d_sin_turns_fast(ph + 0.18f);
        *ovx = ux * d_along + px * d_lat;
        *ovy = uy * d_along + py * d_lat;
        *ovz = scale_m * 0.28f * FLM_TAU * f * fl_sw3d_cos_turns(ph + 0.18f);
        return;
    }

    if (motion == FL_SW3D_MOT_ABYSSAL) {
        float f = 0.11f + 0.16f * om;
        float ph = t_sec * f + v;
        float ph_z = t_sec * (0.09f + 0.11f * u) + u;
        float r_rad = scale_m * (0.34f + 0.62f * u);
        float s = fl_sw3d_sin_turns_fast(ph);
        float c = fl_sw3d_cos_turns(ph);
        *ox = r_rad * c + scale_m * 0.18f * fl_sw3d_sin_turns_fast(ph * 2.0f + u);
        *oy = r_rad * s + scale_m * 0.18f * fl_sw3d_cos_turns(ph * 1.5f + v);
        *oz = scale_m * 0.52f * fl_sw3d_sin_turns_fast(ph_z);
        *ovx = -r_rad * FLM_TAU * f * s + scale_m * 0.18f * FLM_TAU * (2.0f * f) * fl_sw3d_cos_turns(ph * 2.0f + u);
        *ovy =  r_rad * FLM_TAU * f * c - scale_m * 0.18f * FLM_TAU * (1.5f * f) * fl_sw3d_sin_turns_fast(ph * 1.5f + v);
        *ovz = scale_m * 0.52f * FLM_TAU * (0.09f + 0.11f * u) * fl_sw3d_cos_turns(ph_z);
        return;
    }

    if (motion == FL_SW3D_MOT_RAIN3D) {
        float fall_f = 0.35f + 0.45f * om;
        float frac = fl_sw3d_wrap01(t_sec * fall_f + u * 1.37f + v * 0.53f);
        float ang = v + t_sec * (0.20f + 0.18f * om);
        float r_rad = scale_m * (0.18f + 0.78f * flm_sqrtf(u));
        float c = fl_sw3d_cos_turns(ang);
        float s = fl_sw3d_sin_turns_fast(ang);
        float w_ang = FLM_TAU * (0.20f + 0.18f * om);
        *ox = r_rad * c;
        *oy = r_rad * s;
        *oz = scale_m * (0.85f - 1.70f * frac);
        *ovx = -r_rad * w_ang * s;
        *ovy =  r_rad * w_ang * c;
        *ovz = -scale_m * 1.70f * fall_f;
        return;
    }

    {
        float f = (0.34f + 0.52f * om) / (0.65f + 0.55f * u);
        float ph = t_sec * f + v;
        float r_a = scale_m * (0.26f + 0.72f * u);
        float r_b = r_a * (0.62f + 0.34f * v);
        float tilt = (u - 0.5f) * 1.15f;
        float ct = fl_sw3d_cos_turns(tilt * 0.25f);
        float st = fl_sw3d_sin_turns_fast(tilt * 0.25f);
        float c = fl_sw3d_cos_turns(ph);
        float s = fl_sw3d_sin_turns_fast(ph);
        float lx = r_a * c;
        float ly = r_b * s;
        float dlx = -r_a * FLM_TAU * f * s;
        float dly =  r_b * FLM_TAU * f * c;
        float cy = fl_sw3d_cos_turns(v);
        float sy = fl_sw3d_sin_turns_fast(v);
        float ty = ly * ct;
        float tz = ly * st;
        float dty = dly * ct;
        float dtz = dly * st;
        *ox = lx * cy - ty * sy;
        *oy = lx * sy + ty * cy;
        *oz = tz;
        *ovx = dlx * cy - dty * sy;
        *ovy = dlx * sy + dty * cy;
        *ovz = dtz;
    }
}

/* 4-lane vectorized trajectory evaluation for a contiguous group of 4 particles. */
static inline void fl_sw3d_eval_trajectory4(const fl_swarm3d_p_t *pts, uint32_t motion, float t_sec,
                                            float scale_m, float fc_x, float fc_y, float fc_z,
                                            float dfc_x, float dfc_y, float dfc_z,
                                            fl_f32x4_t *ox, fl_f32x4_t *oy, fl_f32x4_t *oz,
                                            fl_f32x4_t *ovx, fl_f32x4_t *ovy, fl_f32x4_t *ovz)
{
    FL_ALIGN16 float ua[4] = { pts[0].seed_u, pts[1].seed_u, pts[2].seed_u, pts[3].seed_u };
    FL_ALIGN16 float va[4] = { pts[0].seed_v, pts[1].seed_v, pts[2].seed_v, pts[3].seed_v };
    FL_ALIGN16 float oa[4] = { pts[0].orbit_mul, pts[1].orbit_mul, pts[2].orbit_mul, pts[3].orbit_mul };
    fl_f32x4_t u  = fl_vload4(ua);
    fl_f32x4_t v  = fl_vload4(va);
    fl_f32x4_t om = fl_vload4(oa);
    const fl_f32x4_t vt = fl_vsplat4(t_sec);
    const fl_f32x4_t vsm = fl_vsplat4(scale_m);
    const fl_f32x4_t vtau = fl_vsplat4(FLM_TAU);
    const fl_f32x4_t vzero = fl_vsplat4(0.0f);
    const fl_f32x4_t vhalf = fl_vsplat4(0.5f);

    if (motion == FL_SW3D_MOT_VORTEX) {
        fl_f32x4_t w = fl_vmul4(fl_vadd4(fl_vsplat4(1.65f), fl_vdiv4(fl_vsplat4(2.35f), fl_vadd4(fl_vsplat4(0.28f), u))),
                                fl_vfma4(fl_vsplat4(0.50f), om, fl_vsplat4(0.75f)));
        fl_f32x4_t ph = fl_vfma4(vt, fl_vmul4(w, fl_vsplat4(1.0f / FLM_TAU)), v);
        fl_f32x4_t br_ph = fl_vfma4(vt, fl_vsplat4(0.36f), u);
        fl_f32x4_t br = fl_vfma4(vhalf, fl_vsin_turns4(br_ph), vhalf);
        fl_f32x4_t d_br = fl_vmul4(fl_vsplat4(0.5f * FLM_TAU * 0.36f), fl_sw3d_vcos_turns4(br_ph));
        fl_f32x4_t r_rad = fl_vmul4(vsm, fl_vfma4(fl_vsplat4(0.82f), br, fl_vsplat4(0.14f)));
        fl_f32x4_t dr_dt = fl_vmul4(vsm, fl_vmul4(fl_vsplat4(0.82f), d_br));
        fl_f32x4_t c = fl_sw3d_vcos_turns4(ph);
        fl_f32x4_t s = fl_vsin_turns4(ph);
        fl_f32x4_t wf = fl_vmul4(fl_vsplat4(0.48f), om);
        fl_f32x4_t z_ph = fl_vfma4(vt, wf, fl_vmul4(v, fl_vsplat4(1.3f)));
        *ox = fl_vmul4(r_rad, c);
        *oy = fl_vmul4(r_rad, s);
        *oz = fl_vmul4(fl_vmul4(vsm, fl_vsplat4(0.42f)), fl_vsin_turns4(z_ph));
        *ovx = fl_vsub4(fl_vmul4(dr_dt, c), fl_vmul4(fl_vmul4(r_rad, w), s));
        *ovy = fl_vfma4(dr_dt, s, fl_vmul4(fl_vmul4(r_rad, w), c));
        *ovz = fl_vmul4(fl_vmul4(fl_vmul4(vsm, fl_vsplat4(0.42f * FLM_TAU)), wf), fl_sw3d_vcos_turns4(z_ph));
        return;
    }

    if (motion == FL_SW3D_MOT_FLOCK) {
        fl_f32x4_t f1 = fl_vmul4(fl_vsplat4(0.55f), om);
        fl_f32x4_t f2 = fl_vmul4(fl_vsplat4(0.72f), fl_vfma4(fl_vsplat4(-0.4f), u, fl_vsplat4(1.4f)));
        fl_f32x4_t f3 = fl_vfma4(fl_vsplat4(0.35f), v, fl_vsplat4(0.41f));
        fl_f32x4_t amp = fl_vmul4(vsm, fl_vfma4(fl_vsplat4(0.38f), u, fl_vsplat4(0.18f)));
        fl_f32x4_t p1 = fl_vfma4(vt, f1, v);
        fl_f32x4_t p2 = fl_vfma4(vt, f2, fl_vadd4(u, fl_vsplat4(0.25f)));
        fl_f32x4_t p3 = fl_vfma4(vt, f3, fl_vfma4(vhalf, u, v));
        fl_f32x4_t amp_z = fl_vmul4(amp, fl_vsplat4(0.65f));
        *ox = fl_vfma4(amp, fl_vsin_turns4(p1), fl_vsplat4(fc_x));
        *oy = fl_vfma4(amp, fl_vsin_turns4(p2), fl_vsplat4(fc_y));
        *oz = fl_vfma4(amp_z, fl_vsin_turns4(p3), fl_vsplat4(fc_z));
        *ovx = fl_vfma4(fl_vmul4(amp, fl_vmul4(vtau, f1)), fl_sw3d_vcos_turns4(p1), fl_vsplat4(dfc_x));
        *ovy = fl_vfma4(fl_vmul4(amp, fl_vmul4(vtau, f2)), fl_sw3d_vcos_turns4(p2), fl_vsplat4(dfc_y));
        *ovz = fl_vfma4(fl_vmul4(amp_z, fl_vmul4(vtau, f3)), fl_sw3d_vcos_turns4(p3), fl_vsplat4(dfc_z));
        return;
    }

    if (motion == FL_SW3D_MOT_FLYTHRU) {
        fl_f32x4_t f = fl_vfma4(fl_vsplat4(0.58f), om, fl_vsplat4(0.46f));
        fl_f32x4_t ph = fl_vfma4(vt, f, fl_vfma4(u, fl_vsplat4(1.13f), fl_vmul4(v, fl_vsplat4(0.71f))));
        fl_f32x4_t s = fl_vsin_turns4(ph);
        fl_f32x4_t c = fl_sw3d_vcos_turns4(ph);
        fl_f32x4_t ux = fl_sw3d_vcos_turns4(u);
        fl_f32x4_t uy = fl_vsin_turns4(u);
        fl_f32x4_t px = fl_vsub4(vzero, uy);
        fl_f32x4_t py = ux;
        fl_f32x4_t miss = fl_vmul4(fl_vsplat4(0.75f + 0.16f * scale_m), fl_vfma4(v, fl_vsplat4(2.0f), fl_vsplat4(-1.0f)));
        fl_f32x4_t sm105 = fl_vmul4(vsm, fl_vsplat4(1.05f));
        fl_f32x4_t along = fl_vmul4(sm105, s);
        fl_f32x4_t d_along = fl_vmul4(fl_vmul4(sm105, fl_vmul4(vtau, f)), c);
        fl_f32x4_t sm018 = fl_vmul4(vsm, fl_vsplat4(0.18f));
        fl_f32x4_t lat = fl_vfma4(sm018, fl_vsin_turns4(fl_vadd4(ph, ph)), miss);
        fl_f32x4_t d_lat = fl_vmul4(fl_vmul4(sm018, fl_vmul4(fl_vsplat4(2.0f * FLM_TAU), f)), fl_sw3d_vcos_turns4(fl_vadd4(ph, ph)));
        fl_f32x4_t sm028 = fl_vmul4(vsm, fl_vsplat4(0.28f));
        fl_f32x4_t pz = fl_vadd4(ph, fl_vsplat4(0.18f));
        *ox = fl_vfma4(ux, along, fl_vmul4(px, lat));
        *oy = fl_vfma4(uy, along, fl_vmul4(py, lat));
        *oz = fl_vmul4(sm028, fl_vsin_turns4(pz));
        *ovx = fl_vfma4(ux, d_along, fl_vmul4(px, d_lat));
        *ovy = fl_vfma4(uy, d_along, fl_vmul4(py, d_lat));
        *ovz = fl_vmul4(fl_vmul4(sm028, fl_vmul4(vtau, f)), fl_sw3d_vcos_turns4(pz));
        return;
    }

    if (motion == FL_SW3D_MOT_ABYSSAL) {
        fl_f32x4_t f = fl_vfma4(fl_vsplat4(0.16f), om, fl_vsplat4(0.11f));
        fl_f32x4_t fz = fl_vfma4(fl_vsplat4(0.11f), u, fl_vsplat4(0.09f));
        fl_f32x4_t ph = fl_vfma4(vt, f, v);
        fl_f32x4_t ph_z = fl_vfma4(vt, fz, u);
        fl_f32x4_t r_rad = fl_vmul4(vsm, fl_vfma4(fl_vsplat4(0.62f), u, fl_vsplat4(0.34f)));
        fl_f32x4_t s = fl_vsin_turns4(ph);
        fl_f32x4_t c = fl_sw3d_vcos_turns4(ph);
        fl_f32x4_t sm018 = fl_vmul4(vsm, fl_vsplat4(0.18f));
        fl_f32x4_t px2 = fl_vfma4(ph, fl_vsplat4(2.0f), u);
        fl_f32x4_t py15 = fl_vfma4(ph, fl_vsplat4(1.5f), v);
        fl_f32x4_t rtf = fl_vmul4(r_rad, fl_vmul4(vtau, f));
        fl_f32x4_t stf = fl_vmul4(sm018, fl_vmul4(vtau, f));
        *ox = fl_vfma4(r_rad, c, fl_vmul4(sm018, fl_vsin_turns4(px2)));
        *oy = fl_vfma4(r_rad, s, fl_vmul4(sm018, fl_sw3d_vcos_turns4(py15)));
        *oz = fl_vmul4(fl_vmul4(vsm, fl_vsplat4(0.52f)), fl_vsin_turns4(ph_z));
        *ovx = fl_vfma4(fl_vsplat4(2.0f), fl_vmul4(stf, fl_sw3d_vcos_turns4(px2)), fl_vsub4(vzero, fl_vmul4(rtf, s)));
        *ovy = fl_vsub4(fl_vmul4(rtf, c), fl_vmul4(fl_vsplat4(1.5f), fl_vmul4(stf, fl_vsin_turns4(py15))));
        *ovz = fl_vmul4(fl_vmul4(fl_vmul4(vsm, fl_vsplat4(0.52f * FLM_TAU)), fz), fl_sw3d_vcos_turns4(ph_z));
        return;
    }

    if (motion == FL_SW3D_MOT_RAIN3D) {
        fl_f32x4_t fall_f = fl_vfma4(fl_vsplat4(0.45f), om, fl_vsplat4(0.35f));
        fl_f32x4_t frac = fl_vwrap01_4(fl_vfma4(vt, fall_f, fl_vfma4(u, fl_vsplat4(1.37f), fl_vmul4(v, fl_vsplat4(0.53f)))));
        fl_f32x4_t f_ang = fl_vfma4(fl_vsplat4(0.18f), om, fl_vsplat4(0.20f));
        fl_f32x4_t ang = fl_vfma4(vt, f_ang, v);
        fl_f32x4_t inv_su = fl_vrsqrt4(fl_vmax4(u, fl_vsplat4(1e-8f)));
        fl_f32x4_t r_rad = fl_vmul4(vsm, fl_vfma4(fl_vsplat4(0.78f), fl_vmul4(u, inv_su), fl_vsplat4(0.18f)));
        fl_f32x4_t c = fl_sw3d_vcos_turns4(ang);
        fl_f32x4_t s = fl_vsin_turns4(ang);
        fl_f32x4_t w_ang = fl_vmul4(vtau, f_ang);
        *ox = fl_vmul4(r_rad, c);
        *oy = fl_vmul4(r_rad, s);
        *oz = fl_vmul4(vsm, fl_vfma4(fl_vsplat4(-1.70f), frac, fl_vsplat4(0.85f)));
        *ovx = fl_vsub4(vzero, fl_vmul4(fl_vmul4(r_rad, w_ang), s));
        *ovy = fl_vmul4(fl_vmul4(r_rad, w_ang), c);
        *ovz = fl_vmul4(fl_vmul4(vsm, fl_vsplat4(-1.70f)), fall_f);
        return;
    }

    {
        fl_f32x4_t f = fl_vdiv4(fl_vfma4(fl_vsplat4(0.52f), om, fl_vsplat4(0.34f)),
                                fl_vfma4(fl_vsplat4(0.55f), u, fl_vsplat4(0.65f)));
        fl_f32x4_t ph = fl_vfma4(vt, f, v);
        fl_f32x4_t r_a = fl_vmul4(vsm, fl_vfma4(fl_vsplat4(0.72f), u, fl_vsplat4(0.26f)));
        fl_f32x4_t r_b = fl_vmul4(r_a, fl_vfma4(fl_vsplat4(0.34f), v, fl_vsplat4(0.62f)));
        fl_f32x4_t tq = fl_vmul4(fl_vsub4(u, vhalf), fl_vsplat4(1.15f * 0.25f));
        fl_f32x4_t ct = fl_sw3d_vcos_turns4(tq);
        fl_f32x4_t st = fl_vsin_turns4(tq);
        fl_f32x4_t c = fl_sw3d_vcos_turns4(ph);
        fl_f32x4_t s = fl_vsin_turns4(ph);
        fl_f32x4_t lx = fl_vmul4(r_a, c);
        fl_f32x4_t ly = fl_vmul4(r_b, s);
        fl_f32x4_t tf = fl_vmul4(vtau, f);
        fl_f32x4_t dlx = fl_vsub4(vzero, fl_vmul4(fl_vmul4(r_a, tf), s));
        fl_f32x4_t dly = fl_vmul4(fl_vmul4(r_b, tf), c);
        fl_f32x4_t cy = fl_sw3d_vcos_turns4(v);
        fl_f32x4_t sy = fl_vsin_turns4(v);
        fl_f32x4_t ty = fl_vmul4(ly, ct);
        fl_f32x4_t dty = fl_vmul4(dly, ct);
        *ox = fl_vsub4(fl_vmul4(lx, cy), fl_vmul4(ty, sy));
        *oy = fl_vfma4(lx, sy, fl_vmul4(ty, cy));
        *oz = fl_vmul4(ly, st);
        *ovx = fl_vsub4(fl_vmul4(dlx, cy), fl_vmul4(dty, sy));
        *ovy = fl_vfma4(dlx, sy, fl_vmul4(dty, cy));
        *ovz = fl_vmul4(dly, st);
    }
}

static inline void fl_sw3d_update_kinematics(fl_swarm3d_part_t *pm, uint32_t motion, float scale_cur,
                                             float dop_cur, float air_cur, float mic_cur,
                                             float stereo_cur, float fs, float inv_fs, float dt_blk,
                                             int is_mono_voice)
{
    uint32_t j;
    float scale_m = 1.0f + 79.0f * scale_cur * scale_cur;
    float eff_stereo = is_mono_voice ? 0.0f : stereo_cur;
    float mic_f = 0.14f + 0.46f * mic_cur;
    float mx = 0.0f, my = 0.0f, mz = 0.0f;
    float mvx = 0.0f, mvy = 0.0f, mvz = 0.0f;
    float yaw = 0.0f;
    float cos_y, sin_y, c_eff, itd_max;

    pm->mic_ph = fl_sw3d_wrap01(pm->mic_ph + mic_f * dt_blk);
    if (mic_cur > 0.004f) {
        float amp_m = mic_cur * scale_m * 0.28f;
        FL_ALIGN16 float mph4[4] = { pm->mic_ph, pm->mic_ph * 0.75f, pm->mic_ph * 0.50f, pm->mic_ph * 0.40f };
        FL_ALIGN16 float ms4[4] = {0.0f, 0.0f, 0.0f, 0.0f};
        FL_ALIGN16 float mc4[4] = {0.0f, 0.0f, 0.0f, 0.0f};
        fl_f32x4_t v_mph = fl_vload4(mph4);
        fl_vstore4(ms4, fl_vsin_turns4(v_mph));
        fl_vstore4(mc4, fl_sw3d_vcos_turns4(v_mph));
        mx = amp_m * ms4[0];
        my = amp_m * 0.80f * mc4[1];
        mz = amp_m * 0.45f * ms4[2];
        mvx = amp_m * FLM_TAU * mic_f * mc4[0];
        mvy = -amp_m * 0.80f * FLM_TAU * (mic_f * 0.75f) * ms4[1];
        mvz = amp_m * 0.45f * FLM_TAU * (mic_f * 0.50f) * mc4[2];
        yaw = mic_cur * 0.35f * ms4[3];
    }
    cos_y = fl_sw3d_cos_turns(yaw);
    sin_y = fl_sw3d_sin_turns_fast(yaw);
    c_eff = 105.0f + 1.55f * scale_m;
    itd_max = flm_clampf(0.00033f * fs, 8.0f, 30.0f);

    /* Hoist FLOCK center across all 24 particles */
    float fc_x = 0.0f, fc_y = 0.0f, fc_z = 0.0f;
    float dfc_x = 0.0f, dfc_y = 0.0f, dfc_z = 0.0f;
    if (motion == FL_SW3D_MOT_FLOCK) {
        float t = pm->swarm_t;
        FL_ALIGN16 float fp4[4] = { t * 0.19f, t * 0.14f + 0.25f, t * 0.23f + 0.12f, 0.0f };
        FL_ALIGN16 float fs4[4] = {0.0f, 0.0f, 0.0f, 0.0f};
        FL_ALIGN16 float fc4[4] = {0.0f, 0.0f, 0.0f, 0.0f};
        fl_f32x4_t v_fp = fl_vload4(fp4);
        fl_vstore4(fs4, fl_vsin_turns4(v_fp));
        fl_vstore4(fc4, fl_sw3d_vcos_turns4(v_fp));
        fc_x = scale_m * 0.42f * fs4[0];
        fc_y = scale_m * 0.42f * fs4[1];
        fc_z = scale_m * 0.24f * fs4[2];
        dfc_x = scale_m * (0.42f * FLM_TAU * 0.19f) * fc4[0];
        dfc_y = scale_m * (0.42f * FLM_TAU * 0.14f) * fc4[1];
        dfc_z = scale_m * (0.24f * FLM_TAU * 0.23f) * fc4[2];
    }

    {
        const fl_f32x4_t v_mx = fl_vsplat4(mx);
        const fl_f32x4_t v_my = fl_vsplat4(my);
        const fl_f32x4_t v_mz = fl_vsplat4(mz);
        const fl_f32x4_t v_mvx = fl_vsplat4(mvx);
        const fl_f32x4_t v_mvy = fl_vsplat4(mvy);
        const fl_f32x4_t v_mvz = fl_vsplat4(mvz);
        const fl_f32x4_t v_cy = fl_vsplat4(cos_y);
        const fl_f32x4_t v_sy = fl_vsplat4(sin_y);
        const fl_f32x4_t v_eff_st = fl_vsplat4(eff_stereo);
        const fl_f32x4_t v_itd_max = fl_vsplat4(itd_max);
        const fl_f32x4_t v_scale_comp = fl_vsplat4(flm_sqrtf(1.0f + 0.055f * scale_m));
        const fl_f32x4_t v_air_k = fl_vsplat4(-air_cur * 0.068f);
        const fl_f32x4_t v_fs_max = fl_vsplat4(fs * 0.42f);
        const fl_f32x4_t v_zero = fl_vsplat4(0.0f);
        const fl_f32x4_t v_one  = fl_vsplat4(1.0f);
        const fl_f32x4_t v_neg1 = fl_vsplat4(-1.0f);
        const fl_f32x4_t v_inv_r2 = fl_vsplat4(0.70710678f);
        const fl_f32x4_t v_ild_k = fl_vsplat4(0.56f);
        const fl_f32x4_t v_dop_k = fl_vsplat4((1.35f * dop_cur) / c_eff);

        for (j = 0u; j < FL_SWARM3D_PARTS; j += 4u) {
            FL_ALIGN16 float px[4] = {0.0f}, py[4] = {0.0f}, pz[4] = {0.0f};
            FL_ALIGN16 float att_a[4] = {0.0f}, gl_a[4] = {0.0f}, gr_a[4] = {0.0f}, dop_a[4] = {0.0f}, itd_a[4] = {0.0f};
            FL_ALIGN16 float g_air_a[4] = {0.0f}, g_hsl_a[4] = {0.0f}, g_hsr_a[4] = {0.0f};
            fl_f32x4_t vpx, vpy, vpz, vpvx, vpvy, vpvz;
            fl_f32x4_t vrx, vry, vrz, vhx, vhy, vr2, vinv_r, vr, vsin_az;
            fl_f32x4_t vrvx, vrvy, vrvz, vv_rad, vdop, vatt, vfc_air, vaz, vback;
            fl_f32x4_t vild_l, vild_r, vpnorm, vgl, vgr, vsh_l, vsh_r, vfc_hsl, vfc_hsr, vitd;
            uint32_t lane;

            fl_sw3d_eval_trajectory4(&pm->p[j], motion, pm->swarm_t, scale_m,
                                     fc_x, fc_y, fc_z, dfc_x, dfc_y, dfc_z,
                                     &vpx, &vpy, &vpz, &vpvx, &vpvy, &vpvz);
            fl_vstore4(px, vpx);
            fl_vstore4(py, vpy);
            fl_vstore4(pz, vpz);
            {
                FL_ALIGN16 float pvx[4] = {0.0f}, pvy[4] = {0.0f}, pvz[4] = {0.0f};
                fl_vstore4(pvx, vpvx);
                fl_vstore4(pvy, vpvy);
                fl_vstore4(pvz, vpvz);
                for (lane = 0u; lane < 4u; lane++) {
                    fl_swarm3d_p_t *pt = &pm->p[j + lane];
                    pt->x = px[lane]; pt->y = py[lane]; pt->z = pz[lane];
                    pt->vx = pvx[lane]; pt->vy = pvy[lane]; pt->vz = pvz[lane];
                }
            }

            vrx = fl_vsub4(vpx, v_mx);
            vry = fl_vsub4(vpy, v_my);
            vrz = fl_vsub4(vpz, v_mz);
            vhx = fl_vfma4(vrx, v_cy, fl_vmul4(vry, v_sy));
            vhy = fl_vfma4(vry, v_cy, fl_vmul4(fl_vsub4(v_zero, vrx), v_sy));
            vr2 = fl_vfma4(vhx, vhx, fl_vfma4(vhy, vhy, fl_vfma4(vrz, vrz, fl_vsplat4(0.25f))));
            vinv_r = fl_vrsqrt4(vr2);
            vr = fl_vmul4(vr2, vinv_r);
            vsin_az = fl_vclamp4(fl_vmul4(vhx, vinv_r), v_neg1, v_one);

            vrvx = fl_vsub4(vpvx, v_mvx);
            vrvy = fl_vsub4(vpvy, v_mvy);
            vrvz = fl_vsub4(vpvz, v_mvz);
            vv_rad = fl_vmul4(fl_vfma4(vrx, vrvx, fl_vfma4(vry, vrvy, fl_vmul4(vrz, vrvz))), vinv_r);
            vdop = v_one;
            if (dop_cur > 0.002f) {
                fl_f32x4_t vden = fl_vmax4(fl_vsplat4(0.25f), fl_vfma4(vv_rad, v_dop_k, v_one));
                vdop = fl_vclamp4(fl_vdiv4(v_one, vden), fl_vsplat4(0.72f), fl_vsplat4(1.38f));
            }

            vatt = fl_vmul4(fl_vdiv4(v_one, fl_vfma4(vr, fl_vsplat4(0.12f), v_one)), v_scale_comp);
            vfc_air = (air_cur <= 0.01f)
                ? fl_vsplat4(16000.0f)
                : fl_vmul4(fl_vsplat4(11500.0f), fl_vexp_4(fl_vmul4(v_air_k, vr)));
            vfc_air = fl_vclamp4(vfc_air, fl_vsplat4(650.0f), v_fs_max);

            vaz = fl_vmul4(vsin_az, v_eff_st);
            vback = fl_vclamp4(fl_vmul4(fl_vmul4(fl_vsub4(v_zero, vhy), vinv_r), fl_vmul4(fl_vsplat4(0.25f), v_eff_st)),
                               v_zero, fl_vsplat4(0.25f));
            vback = fl_vselect_gt4(v_zero, vhy, vback, v_zero);

            vild_l = fl_vmul4(v_inv_r2, fl_vsub4(v_one, fl_vmul4(v_ild_k, vaz)));
            vild_r = fl_vmul4(v_inv_r2, fl_vfma4(v_ild_k, vaz, v_one));
            vpnorm = fl_vrsqrt4(fl_vfma4(vild_l, vild_l, fl_vfma4(vild_r, vild_r, fl_vsplat4(1e-6f))));
            vgl = fl_vmul4(vild_l, vpnorm);
            vgr = fl_vmul4(vild_r, vpnorm);

            vsh_l = fl_vclamp4(fl_vadd4(fl_vmax4(vaz, v_zero), vback), v_zero, v_one);
            vsh_r = fl_vclamp4(fl_vadd4(fl_vmax4(fl_vsub4(v_zero, vaz), v_zero), vback), v_zero, v_one);
            vfc_hsl = fl_vclamp4(fl_vfma4(fl_vsplat4(-14000.0f), vsh_l, fl_vsplat4(16000.0f)), fl_vsplat4(1600.0f), v_fs_max);
            vfc_hsr = fl_vclamp4(fl_vfma4(fl_vsplat4(-14000.0f), vsh_r, fl_vsplat4(16000.0f)), fl_vsplat4(1600.0f), v_fs_max);
            vitd = fl_vmul4(vaz, v_itd_max);

            fl_vstore4(att_a, vatt);
            fl_vstore4(gl_a, vgl);
            fl_vstore4(gr_a, vgr);
            fl_vstore4(dop_a, vdop);
            fl_vstore4(itd_a, vitd);
            /* Vectorized exact TPT one-pole gains (zero tanf calls) */
            fl_vstore4(g_air_a, fl_sw3d_tpt_g4(vfc_air, inv_fs));
            fl_vstore4(g_hsl_a, fl_sw3d_tpt_g4(vfc_hsl, inv_fs));
            fl_vstore4(g_hsr_a, fl_sw3d_tpt_g4(vfc_hsr, inv_fs));

            for (lane = 0u; lane < 4u; lane++) {
                fl_swarm3d_p_t *pt = &pm->p[j + lane];
                float atten = att_a[lane];
                if (motion == FL_SW3D_MOT_RAIN3D) {
                    float z_norm = flm_fabsf(pt->z) / (scale_m > 1.0f ? scale_m : 1.0f);
                    atten *= fl_sw3d_clampf((0.86f - z_norm) * 5.0f, 0.0f, 1.0f);
                }
                pt->g_air  = g_air_a[lane];
                pt->g_hs_l = g_hsl_a[lane];
                pt->g_hs_r = g_hsr_a[lane];

                if (!pt->kin_inited) {
                    pt->kin_inited = 1u;
                    pt->itd_prev = pt->itd_cur = itd_a[lane];
                    pt->g_l_prev = pt->g_l_cur = gl_a[lane];
                    pt->g_r_prev = pt->g_r_cur = gr_a[lane];
                    pt->dop_prev = pt->dop_cur = dop_a[lane];
                    pt->att_prev = pt->att_cur = atten;
                } else {
                    pt->itd_prev = pt->itd_cur;
                    pt->g_l_prev = pt->g_l_cur;
                    pt->g_r_prev = pt->g_r_cur;
                    pt->dop_prev = pt->dop_cur;
                    pt->att_prev = pt->att_cur;
                    pt->itd_cur  = itd_a[lane];
                    pt->g_l_cur  = gl_a[lane];
                    pt->g_r_cur  = gr_a[lane];
                    pt->dop_cur  = dop_a[lane];
                    pt->att_cur  = atten;
                }
            }
        }
    }
}

static inline float fl_sw3d_particle_osc(fl_swarm3d_p_t *pt, float dt, uint32_t timbre)
{
    float dt_c = fl_sw3d_clampf(dt, 0.00018f, 0.43f);
    float ph, s1;
    pt->ph = fl_sw3d_wrap01(pt->ph + dt_c);
    ph = pt->ph;
    s1 = flm_sin_turns(ph);

    if (timbre == FL_SW3D_TMB_SUBMASS) {
        float saw, g2, sub;
        pt->sub_ph = fl_sw3d_wrap01(pt->sub_ph + dt_c * 0.5f);
        saw = fl_sw3d_saw_blep(ph, dt_c);
        g2 = (dt_c < 0.22f) ? fl_sw3d_clampf((0.22f - dt_c) * 10.0f, 0.0f, 1.0f) : 0.0f;
        sub = flm_sin_turns(pt->sub_ph);
        return 0.58f * s1 + 0.34f * sub + 0.36f * g2 * saw;
    }

    if (timbre == FL_SW3D_TMB_VOXFORM) {
        float f_ratio1 = 2.6f + 1.4f * pt->seed_u;
        float f_ratio2 = 5.2f + 2.1f * pt->seed_v;
        float g1 = (dt_c * f_ratio1 < 0.42f) ? 1.0f : fl_sw3d_clampf((0.46f - dt_c * f_ratio1) * 16.0f, 0.0f, 1.0f);
        float g2 = (dt_c * f_ratio2 < 0.42f) ? 1.0f : fl_sw3d_clampf((0.46f - dt_c * f_ratio2) * 16.0f, 0.0f, 1.0f);
        float win = 0.5f * (1.0f - fl_sw3d_cos_turns(ph));
        float c1, c2;
        win = win * win;
        c1 = flm_sin_turns(fl_sw3d_wrap01(ph * f_ratio1));
        c2 = flm_sin_turns(fl_sw3d_wrap01(ph * f_ratio2));
        return 0.52f * s1 + win * (0.62f * g1 * c1 + 0.36f * g2 * c2);
    }

    if (timbre == FL_SW3D_TMB_METALFM) {
        float ratio = 1.41421356f + 0.35f * pt->seed_u;
        float dt_m = fl_sw3d_clampf(dt_c * ratio, 0.0002f, 0.44f);
        float nyq_k, mod, fm1, p3;
        pt->mod_ph = fl_sw3d_wrap01(pt->mod_ph + dt_m);
        nyq_k = fl_sw3d_clampf((0.36f - dt_c) * 4.5f, 0.0f, 1.0f);
        mod = flm_sin_turns(pt->mod_ph);
        fm1 = flm_sin_turns(fl_sw3d_wrap01(ph + 0.24f * nyq_k * mod));
        p3 = (dt_c * 2.756f < 0.42f) ? (0.28f * flm_sin_turns(fl_sw3d_wrap01(ph * 2.756f + 0.12f * mod))) : 0.0f;
        return 0.78f * fm1 + p3;
    }

    if (timbre == FL_SW3D_TMB_FLUIDDRP) {
        float chirp, f_bump, s_ch, g2, s2;
        pt->mod_ph = fl_sw3d_wrap01(pt->mod_ph + dt_c * (0.25f + 0.15f * pt->seed_v));
        chirp = 1.0f - ph;
        f_bump = 0.32f * chirp * chirp;
        s_ch = flm_sin_turns(fl_sw3d_wrap01(ph + f_bump));
        g2 = (dt_c < 0.18f) ? fl_sw3d_clampf((0.18f - dt_c) * 12.0f, 0.0f, 1.0f) : 0.0f;
        s2 = flm_sin_turns(fl_sw3d_wrap01(ph * 2.0f + 0.25f * flm_sin_turns(pt->mod_ph)));
        return 0.72f * s_ch + 0.34f * g2 * s2;
    }

    if (timbre == FL_SW3D_TMB_CHITIN) {
        float pw = 0.16f + 0.14f * pt->seed_u;
        float pls = fl_sw3d_pulse_blep(ph, dt_c, pw);
        float ratio = 3.5f + 1.5f * pt->seed_v;
        float dt_m = fl_sw3d_clampf(dt_c * ratio, 0.0002f, 0.43f);
        float g_hi, burst;
        pt->mod_ph = fl_sw3d_wrap01(pt->mod_ph + dt_m);
        g_hi = (dt_c < 0.14f) ? fl_sw3d_clampf((0.14f - dt_c) * 14.0f, 0.0f, 1.0f) : 0.0f;
        burst = flm_sin_turns(pt->mod_ph) * (ph < 0.35f ? 1.0f : 0.25f);
        return 0.54f * pls + 0.58f * g_hi * burst + 0.32f * s1;
    }

    {
        float s_sub, g15, g2, s_15, s_2;
        pt->sub_ph = fl_sw3d_wrap01(pt->sub_ph + dt_c * 0.5f);
        pt->mod_ph = fl_sw3d_wrap01(pt->mod_ph + dt_c * 1.5f);
        s_sub = flm_sin_turns(pt->sub_ph);
        g15 = (dt_c < 0.28f) ? fl_sw3d_clampf((0.28f - dt_c) * 10.0f, 0.0f, 1.0f) : 0.0f;
        g2  = (dt_c < 0.20f) ? fl_sw3d_clampf((0.20f - dt_c) * 12.0f, 0.0f, 1.0f) : 0.0f;
        s_15 = flm_sin_turns(pt->mod_ph);
        s_2  = flm_sin_turns(fl_sw3d_wrap01(ph * 2.0f));
        return 0.52f * s1 + 0.32f * s_sub + 0.26f * g15 * s_15 + 0.22f * g2 * s_2;
    }
}

static inline fl_f32x4_t fl_sw3d_particle_osc4(fl_swarm3d_p_t *pt,
                                               float dt0, float dt1, float dt2, float dt3,
                                               uint32_t timbre)
{
    const fl_f32x4_t v_lo  = fl_vsplat4(0.00018f);
    const fl_f32x4_t v_hi  = fl_vsplat4(0.43f);
    const fl_f32x4_t v_0   = fl_vsplat4(0.0f);
    const fl_f32x4_t v_1   = fl_vsplat4(1.0f);
    FL_ALIGN16 float dt_raw[4] = { dt0, dt1, dt2, dt3 };
    fl_f32x4_t v_dt = fl_vclamp4(fl_vload4(dt_raw), v_lo, v_hi);
    FL_ALIGN16 float dt_a[4], ph_a[4];
    float ph0, ph1, ph2, ph3;
    fl_f32x4_t v_ph, v_s1;

    fl_vstore4(dt_a, v_dt);
    ph0 = pt->ph + dt_a[0];
    ph1 = ph0 + dt_a[1];
    ph2 = ph1 + dt_a[2];
    ph3 = ph2 + dt_a[3];
    pt->ph = fl_sw3d_wrap01(ph3);
    ph_a[0] = ph0; ph_a[1] = ph1; ph_a[2] = ph2; ph_a[3] = ph3;
    v_ph = fl_vload4(ph_a);
    v_s1 = fl_vsin_turns4(v_ph);

    if (timbre == FL_SW3D_TMB_SUBMASS) {
        float sp0 = pt->sub_ph + dt_a[0] * 0.5f;
        float sp1 = sp0 + dt_a[1] * 0.5f;
        float sp2 = sp1 + dt_a[2] * 0.5f;
        float sp3 = sp2 + dt_a[3] * 0.5f;
        FL_ALIGN16 float sp_a[4] = { sp0, sp1, sp2, sp3 };
        fl_f32x4_t v_sub, v_phw, v_saw, v_g2;
        pt->sub_ph = fl_sw3d_wrap01(sp3);
        v_sub = fl_vsin_turns4(fl_vload4(sp_a));
        v_phw = fl_vwrap01_4(v_ph);
        v_saw = fl_vsub4(fl_vfma4(fl_vsplat4(2.0f), v_phw, fl_vsplat4(-1.0f)), fl_sw3d_vpolyblep4(v_phw, v_dt));
        v_g2 = fl_vclamp4(fl_vmul4(fl_vsub4(fl_vsplat4(0.22f), v_dt), fl_vsplat4(10.0f)), v_0, v_1);
        return fl_vfma4(fl_vsplat4(0.58f), v_s1,
               fl_vfma4(fl_vsplat4(0.34f), v_sub,
                        fl_vmul4(fl_vmul4(fl_vsplat4(0.36f), v_g2), v_saw)));
    }

    if (timbre == FL_SW3D_TMB_VOXFORM) {
        float fr1 = 2.6f + 1.4f * pt->seed_u;
        float fr2 = 5.2f + 2.1f * pt->seed_v;
        fl_f32x4_t v_phw = fl_vwrap01_4(v_ph);
        fl_f32x4_t v_g1 = fl_vclamp4(fl_vmul4(fl_vsub4(fl_vsplat4(0.46f), fl_vmul4(v_dt, fl_vsplat4(fr1))), fl_vsplat4(16.0f)), v_0, v_1);
        fl_f32x4_t v_g2 = fl_vclamp4(fl_vmul4(fl_vsub4(fl_vsplat4(0.46f), fl_vmul4(v_dt, fl_vsplat4(fr2))), fl_vsplat4(16.0f)), v_0, v_1);
        fl_f32x4_t v_win = fl_vmul4(fl_vsplat4(0.5f), fl_vsub4(v_1, fl_vsin_turns4(fl_vadd4(v_phw, fl_vsplat4(0.25f)))));
        fl_f32x4_t v_c1, v_c2;
        v_win = fl_vmul4(v_win, v_win);
        v_c1 = fl_vsin_turns4(fl_vmul4(v_phw, fl_vsplat4(fr1)));
        v_c2 = fl_vsin_turns4(fl_vmul4(v_phw, fl_vsplat4(fr2)));
        return fl_vfma4(fl_vsplat4(0.52f), v_s1,
                        fl_vmul4(v_win, fl_vfma4(fl_vmul4(fl_vsplat4(0.62f), v_g1), v_c1,
                                                 fl_vmul4(fl_vmul4(fl_vsplat4(0.36f), v_g2), v_c2))));
    }

    if (timbre == FL_SW3D_TMB_METALFM) {
        float ratio = 1.41421356f + 0.35f * pt->seed_u;
        FL_ALIGN16 float dtm_a[4] = {0.0f, 0.0f, 0.0f, 0.0f};
        float mp0, mp1, mp2, mp3;
        fl_f32x4_t v_phw, v_mod, v_nyq, v_fm1, v_p3m, v_p3;
        fl_vstore4(dtm_a, fl_vclamp4(fl_vmul4(v_dt, fl_vsplat4(ratio)), fl_vsplat4(0.0002f), fl_vsplat4(0.44f)));
        mp0 = pt->mod_ph + dtm_a[0];
        mp1 = mp0 + dtm_a[1];
        mp2 = mp1 + dtm_a[2];
        mp3 = mp2 + dtm_a[3];
        pt->mod_ph = fl_sw3d_wrap01(mp3);
        v_phw = fl_vwrap01_4(v_ph);
        {
            FL_ALIGN16 float mp_a[4] = { mp0, mp1, mp2, mp3 };
            v_mod = fl_vsin_turns4(fl_vload4(mp_a));
        }
        v_nyq = fl_vclamp4(fl_vmul4(fl_vsub4(fl_vsplat4(0.36f), v_dt), fl_vsplat4(4.5f)), v_0, v_1);
        v_fm1 = fl_vsin_turns4(fl_vfma4(fl_vmul4(fl_vsplat4(0.24f), v_nyq), v_mod, v_phw));
        v_p3m = fl_vselect_gt4(fl_vsplat4(0.42f), fl_vmul4(v_dt, fl_vsplat4(2.756f)), fl_vsplat4(0.28f), v_0);
        v_p3  = fl_vmul4(v_p3m, fl_vsin_turns4(fl_vfma4(fl_vsplat4(2.756f), v_phw, fl_vmul4(fl_vsplat4(0.12f), v_mod))));
        return fl_vfma4(fl_vsplat4(0.78f), v_fm1, v_p3);
    }

    if (timbre == FL_SW3D_TMB_FLUIDDRP) {
        float mr = 0.25f + 0.15f * pt->seed_v;
        float mp0 = pt->mod_ph + dt_a[0] * mr;
        float mp1 = mp0 + dt_a[1] * mr;
        float mp2 = mp1 + dt_a[2] * mr;
        float mp3 = mp2 + dt_a[3] * mr;
        FL_ALIGN16 float mp_a[4] = { mp0, mp1, mp2, mp3 };
        fl_f32x4_t v_phw, v_env, v_ch, v_sch, v_g2, v_s2;
        pt->mod_ph = fl_sw3d_wrap01(mp3);
        v_phw = fl_vwrap01_4(v_ph);
        v_env = fl_vsin_turns4(fl_vmul4(v_phw, fl_vsplat4(0.5f)));
        v_ch = fl_vsub4(v_1, v_phw);
        v_sch = fl_vmul4(v_env, fl_vsin_turns4(fl_vfma4(fl_vmul4(fl_vsplat4(0.32f), v_ch), v_ch, v_phw)));
        v_g2 = fl_vclamp4(fl_vmul4(fl_vsub4(fl_vsplat4(0.18f), v_dt), fl_vsplat4(12.0f)), v_0, v_1);
        v_s2 = fl_vsin_turns4(fl_vfma4(fl_vsplat4(2.0f), v_phw, fl_vmul4(fl_vsplat4(0.25f), fl_vsin_turns4(fl_vload4(mp_a)))));
        return fl_vfma4(fl_vsplat4(0.72f), v_sch, fl_vmul4(fl_vmul4(fl_vsplat4(0.34f), v_g2), v_s2));
    }

    if (timbre == FL_SW3D_TMB_CHITIN) {
        float pw = 0.16f + 0.14f * pt->seed_u;
        float ratio = 3.5f + 1.5f * pt->seed_v;
        FL_ALIGN16 float dtm_a[4] = {0.0f, 0.0f, 0.0f, 0.0f};
        float mp0, mp1, mp2, mp3;
        fl_f32x4_t v_phw, v_pw, v_pls, v_ghi, v_bw, v_bu;
        fl_vstore4(dtm_a, fl_vclamp4(fl_vmul4(v_dt, fl_vsplat4(ratio)), fl_vsplat4(0.0002f), v_hi));
        v_phw = fl_vwrap01_4(v_ph);
        v_pw  = fl_vsplat4(pw);
        v_pls = fl_vsub4(fl_vadd4(fl_vselect_gt4(v_pw, v_phw, v_1, fl_vsplat4(-1.0f)),
                                  fl_sw3d_vpolyblep4(v_phw, v_dt)),
                         fl_sw3d_vpolyblep4(fl_vwrap01_4(fl_vsub4(v_phw, v_pw)), v_dt));
        mp0 = pt->mod_ph + dtm_a[0];
        mp1 = mp0 + dtm_a[1];
        mp2 = mp1 + dtm_a[2];
        mp3 = mp2 + dtm_a[3];
        pt->mod_ph = fl_sw3d_wrap01(mp3);
        v_ghi = fl_vclamp4(fl_vmul4(fl_vsub4(fl_vsplat4(0.14f), v_dt), fl_vsplat4(14.0f)), v_0, v_1);
        v_bw = fl_vclamp4(fl_vfma4(fl_vsplat4(0.375f), fl_vsin_turns4(fl_vadd4(v_ph, fl_vsplat4(0.25f))), fl_vsplat4(0.625f)), fl_vsplat4(0.25f), v_1);
        {
            FL_ALIGN16 float mp_a[4] = { mp0, mp1, mp2, mp3 };
            v_bu = fl_vmul4(fl_vsin_turns4(fl_vload4(mp_a)), v_bw);
        }
        return fl_vfma4(fl_vsplat4(0.54f), v_pls,
               fl_vfma4(fl_vmul4(fl_vsplat4(0.58f), v_ghi), v_bu, fl_vmul4(fl_vsplat4(0.32f), v_s1)));
    }

    {
        float sp0 = pt->sub_ph + dt_a[0] * 0.5f;
        float sp1 = sp0 + dt_a[1] * 0.5f;
        float sp2 = sp1 + dt_a[2] * 0.5f;
        float sp3 = sp2 + dt_a[3] * 0.5f;
        float mp0 = pt->mod_ph + dt_a[0] * 1.5f;
        float mp1 = mp0 + dt_a[1] * 1.5f;
        float mp2 = mp1 + dt_a[2] * 1.5f;
        float mp3 = mp2 + dt_a[3] * 1.5f;
        FL_ALIGN16 float sp_a[4] = { sp0, sp1, sp2, sp3 };
        FL_ALIGN16 float mp_a[4] = { mp0, mp1, mp2, mp3 };
        fl_f32x4_t v_sub, v_15, v_s2, v_g15, v_g2;
        pt->sub_ph = fl_sw3d_wrap01(sp3);
        pt->mod_ph = fl_sw3d_wrap01(mp3);
        v_sub = fl_vsin_turns4(fl_vload4(sp_a));
        v_15  = fl_vsin_turns4(fl_vload4(mp_a));
        v_s2  = fl_vsin_turns4(fl_vadd4(v_ph, v_ph));
        v_g15 = fl_vclamp4(fl_vmul4(fl_vsub4(fl_vsplat4(0.28f), v_dt), fl_vsplat4(10.0f)), v_0, v_1);
        v_g2  = fl_vclamp4(fl_vmul4(fl_vsub4(fl_vsplat4(0.20f), v_dt), fl_vsplat4(12.0f)), v_0, v_1);
        return fl_vfma4(fl_vsplat4(0.52f), v_s1,
               fl_vfma4(fl_vsplat4(0.32f), v_sub,
               fl_vfma4(fl_vmul4(fl_vsplat4(0.26f), v_g15), v_15,
                        fl_vmul4(fl_vmul4(fl_vsplat4(0.22f), v_g2), v_s2))));
    }
}

static inline void fl_swarm3d_apply_spatial(float *vl, float *vr,
                                            uint8_t sp_mode, uint8_t az_q7, uint8_t el_q7,
                                            fl_magls_state_t *magls,
                                            fl_foa_t *foa_out)
{
    if (foa_out) {
        foa_out->w = 0.0f;
        foa_out->y = 0.0f;
        foa_out->z = 0.0f;
        foa_out->x = 0.0f;
    }
    if (sp_mode == 1u && magls) {
        float mono = 0.5f * (*vl + *vr);
        float az_t = ((float)az_q7 - 64.0f) * (1.0f / 128.0f);
        float el_t = ((float)el_q7 - 64.0f) * (1.0f / 256.0f);
        FL_ALIGN16 float trig_in[4] = { az_t, el_t, az_t + 0.25f, el_t + 0.25f };
        FL_ALIGN16 float trig_out[4] = {0.0f, 0.0f, 0.0f, 0.0f};
        fl_vstore4(trig_out, fl_vsin_turns4(fl_vload4(trig_in)));
        fl_foa_t foa = { mono, mono * (trig_out[0] * trig_out[3]), mono * trig_out[1], mono * (trig_out[2] * trig_out[3]) };
        if (foa_out)
            *foa_out = foa;
        fl_foa_decode_magls_stereo(&foa, magls, vl, vr);
    } else if (sp_mode == 2u) {
        float mono = 0.5f * (*vl + *vr);
        float az_t = ((float)az_q7 - 64.0f) * (1.0471975f / (64.0f * FLM_TAU));
        FL_ALIGN16 float az_in[4] = { az_t, az_t + 0.25f, 0.0f, 0.0f };
        FL_ALIGN16 float az_out[4] = {0.0f, 0.0f, 0.0f, 0.0f};
        float g1 = 0.7071068f, g2 = 0.7071068f;
        fl_vstore4(az_out, fl_vsin_turns4(fl_vload4(az_in)));
        (void)fl_vbap_2d(az_out[1], az_out[0], 0.8660254f, 0.5f, 0.8660254f, -0.5f, &g1, &g2);
        *vl = mono * g1;
        *vr = mono * g2;
    }
}

static inline void fl_swarm3d_note_on(fl_swarm3d_part_t *pm,
                                      uint32_t vi,
                                      uint32_t active_mask,
                                      uint32_t n_voices,
                                      uint8_t vel_u8,
                                      uint32_t rng_seed,
                                      float dt_v,
                                      const int16_t init_p8[8])
{
    fl_swarm3d_vst_t *vs;
    float vel01;
    uint32_t nv = (n_voices > FL_SWARM3D_MAX_VOICES) ? FL_SWARM3D_MAX_VOICES : n_voices;
    if (!pm || vi >= nv)
        return;
    if (!pm->inited)
        fl_swarm3d_init_part(pm, init_p8);

    vs = &pm->v[vi];
    vel01 = fl_sw3d_clampf((float)vel_u8 * (1.0f / 127.0f), 0.10f, 1.0f);
    if (!vs->inited) {
        memset(vs, 0, sizeof *vs);
        vs->inited = 1u;
        vs->rms_env = 0.04f;
        vs->poly_sm = 0.0f;
    } else {
        vs->dc_xl = vs->dc_yl = vs->dc_xr = vs->dc_yr = 0.0f;
    }
    vs->vel01 = vel01;
    vs->rng = rng_seed ? rng_seed : 0x13572468u;
    vs->dt = fl_sw3d_clampf(dt_v, 1e-5f, 0.42f);

    fl_swarm3d_assign_particles(pm, active_mask, nv, vi, 1);
}

/* Renders this voice's stereo float32 signal into out_l[0..n-1] and out_r[0..n-1] (overwrite). */
static inline void fl_swarm3d_render_f32(fl_swarm3d_part_t *pm,
                                         uint32_t vi,
                                         uint32_t active_mask,
                                         uint32_t n_voices,
                                         float sample_rate,
                                         float dt_v_in,
                                         uint32_t motion,
                                         uint32_t timbre,
                                         float dens_tgt,
                                         float scale_tgt,
                                         float doppler_tgt,
                                         float air_tgt,
                                         float mic_tgt,
                                         float stereo_tgt,
                                         int is_mono_voice,
                                         float amp0,
                                         float amp1,
                                         float vfs_scale,
                                         float *out_l,
                                         float *out_r,
                                         uint32_t n)
{
    uint32_t nv = (n_voices > FL_SWARM3D_MAX_VOICES) ? FL_SWARM3D_MAX_VOICES : n_voices;
    float fs = sample_rate > 1.0f ? sample_rate : 44100.0f;
    float inv_fs = 1.0f / fs;
    fl_audio_ftz_state_t ftz;
    fl_swarm3d_vst_t *vs;
    float dt_v;
    uint32_t active_cnt = 0u, my_parts = 0u, my_cnt = 0u;
    uint32_t i, j, k, mi;
    int new_block;
    float d_amp, inv_n, env_rate, vel_g, poly_tgt, poly_rate;
    float dc_xl, dc_yl, dc_xr, dc_yr, rms_env, poly_sm;
    FL_ALIGN16 float sum_l_blk[FL_SWARM3D_MAX_BLK];
    FL_ALIGN16 float sum_r_blk[FL_SWARM3D_MAX_BLK];
    FL_ALIGN16 float act_w_blk[FL_SWARM3D_MAX_BLK];
    uint8_t my_idx[FL_SWARM3D_PARTS];

    if (!pm || !out_l || !out_r || n == 0u || n > FL_SWARM3D_MAX_BLK || vi >= nv)
        return;

    ftz = fl_audio_ftz_enter();

    if (!pm->inited)
        fl_swarm3d_init_part(pm, 0);
    vs = &pm->v[vi];
    if (!vs->inited) {
        fl_swarm3d_note_on(pm, vi, active_mask | (1u << vi), nv, 100u,
                           (vi * 2246822519u) ^ 0x57334431u, dt_v_in, 0);
    }

    if (motion >= FL_SWARM3D_MOT_N) motion = FL_SW3D_MOT_ORBIT;
    if (timbre >= FL_SWARM3D_TMB_N) timbre = FL_SW3D_TMB_SUBMASS;
    dt_v = fl_sw3d_clampf(dt_v_in, 1e-5f, 0.42f);
    vs->dt = dt_v;

    for (k = 0u; k < nv; k++) {
        if ((active_mask & (1u << k)) != 0u)
            active_cnt++;
    }
    if (active_cnt == 0u) {
        active_mask = (1u << vi);
        active_cnt = 1u;
    }

    new_block = (pm->rendered_mask == 0u) ||
                ((pm->rendered_mask & (1u << vi)) != 0u) ||
                (vi <= pm->last_vi) ||
                ((pm->rendered_mask & active_mask) == 0u);

    if (new_block) {
        float dt_blk = (float)n * inv_fs;
        int need_rebalance;
        float g_sm, dens_c, scale_c, doppler_c, air_c, mic_c, stereo_c;
        uint32_t target_parts;

        pm->rendered_mask = 0u;
        pm->swarm_t += dt_blk;
        if (pm->swarm_t > 8192.0f)
            pm->swarm_t -= 8192.0f;

        if ((uint8_t)motion != pm->prev_motion) {
            pm->prev_motion = (uint8_t)motion;
            for (j = 0u; j < FL_SWARM3D_PARTS; j++)
                pm->p[j].kin_inited = 0u;
        }

        need_rebalance = (active_cnt != pm->active_v_cnt);
        if (!need_rebalance) {
            for (j = 0u; j < FL_SWARM3D_PARTS; j++) {
                uint8_t ov = pm->p[j].owner_vi;
                if (ov >= nv || (active_mask & (1u << ov)) == 0u) {
                    need_rebalance = 1;
                    break;
                }
            }
        }
        if (need_rebalance)
            fl_swarm3d_assign_particles(pm, active_mask, nv, vi, 0);

        g_sm = fl_tpt_smooth_G(55.0f, fs / (float)n);
        dens_c    = fl_tpt_smooth_step(&pm->sm_dens,    dens_tgt,    g_sm);
        scale_c   = fl_tpt_smooth_step(&pm->sm_scale,   scale_tgt,   g_sm);
        doppler_c = fl_tpt_smooth_step(&pm->sm_doppler, doppler_tgt, g_sm);
        air_c     = fl_tpt_smooth_step(&pm->sm_air,     air_tgt,     g_sm);
        mic_c     = fl_tpt_smooth_step(&pm->sm_mic,     mic_tgt,     g_sm);
        stereo_c  = fl_tpt_smooth_step(&pm->sm_stereo,  stereo_tgt,  g_sm);

        target_parts = 3u + (uint32_t)(dens_c * (float)(FL_SWARM3D_PARTS - 3u) + 0.5f);
        if (target_parts < active_cnt)
            target_parts = active_cnt;
        if (target_parts > FL_SWARM3D_PARTS)
            target_parts = FL_SWARM3D_PARTS;

        for (j = 0u; j < FL_SWARM3D_PARTS; j++) {
            if (pm->p[j].pending_vi == 0xFFu)
                pm->p[j].env_tgt = (j < target_parts) ? 1.0f : 0.0f;
        }

        fl_sw3d_update_kinematics(pm, motion, scale_c, doppler_c, air_c, mic_c, stereo_c,
                                  fs, inv_fs, dt_blk, is_mono_voice);
    }

    pm->rendered_mask |= (1u << vi);
    pm->last_vi = (uint8_t)vi;

    for (j = 0u; j < FL_SWARM3D_PARTS; j++) {
        if (pm->p[j].owner_vi == vi)
            my_parts++;
    }
    if (my_parts == 0u)
        fl_swarm3d_assign_particles(pm, active_mask, nv, vi, 1);

    d_amp = (amp1 - amp0) / (float)n;
    inv_n = 1.0f / (float)n;
    env_rate = 1.0f - flm_expf(-inv_fs / 0.0028f);
    vel_g = 0.35f + 0.65f * vs->vel01;
    poly_tgt = 1.0f / flm_sqrtf(0.10f + 0.90f * (float)active_cnt * (1.0f + 0.05f * (float)(active_cnt - 1u)));
    poly_rate = 1.0f - flm_expf(-inv_fs / 0.008f);

    if (vs->poly_sm <= 0.0f)
        vs->poly_sm = poly_tgt;
    dc_xl = vs->dc_xl; dc_yl = vs->dc_yl;
    dc_xr = vs->dc_xr; dc_yr = vs->dc_yr;
    rms_env = vs->rms_env;
    poly_sm = vs->poly_sm;

    memset(sum_l_blk, 0, n * sizeof(float));
    memset(sum_r_blk, 0, n * sizeof(float));
    memset(act_w_blk, 0, n * sizeof(float));
    memset(my_idx, 0, sizeof(my_idx));
    for (j = 0u; j < FL_SWARM3D_PARTS; j++) {
        if (pm->p[j].owner_vi == vi)
            my_idx[my_cnt++] = (uint8_t)j;
    }

    {
        const fl_f32x4_t v_half = fl_vsplat4(0.5f);
        const fl_f32x4_t v_c15  = fl_vsplat4(1.5f);
        const fl_f32x4_t v_c20  = fl_vsplat4(2.0f);
        const fl_f32x4_t v_c25  = fl_vsplat4(2.5f);
        const fl_f32x4_t v_dlo  = fl_vsplat4(2.0f);
        const fl_f32x4_t v_dhi  = fl_vsplat4(124.0f);
        const fl_f32x4_t v_d64  = fl_vsplat4(64.0f);

        for (mi = 0u; mi < my_cnt; mi++) {
            fl_swarm3d_p_t *pt = &pm->p[my_idx[mi]];
            float d_dop = (pt->dop_cur - pt->dop_prev) * inv_n;
            float d_att = (pt->att_cur - pt->att_prev) * inv_n;
            float d_gl  = (pt->g_l_cur - pt->g_l_prev) * inv_n;
            float d_gr  = (pt->g_r_cur - pt->g_r_prev) * inv_n;
            float d_itd = (pt->itd_cur - pt->itd_prev) * inv_n;
            float base_dt_pt = dt_v * pt->pitch_off;
            float g_air = pt->g_air, g_hsl = pt->g_hs_l, g_hsr = pt->g_hs_r;
            float air_lp = pt->air_lp, hs_lp_l = pt->hs_lp_l, hs_lp_r = pt->hs_lp_r;
            float env_pt = pt->env, env_tgt = pt->env_tgt;
            uint32_t widx = pt->widx;

            if (pt->pending_vi == 0xFFu && env_pt > 1e-4f && env_tgt > 0.5f && (n & 3u) == 0u) {
                float dop_i = pt->dop_prev;
                float att_i = pt->att_prev;
                float gl_i  = pt->g_l_prev;
                float gr_i  = pt->g_r_prev;
                float itd_i = pt->itd_prev;

                for (i = 0u; i < n; i += 4u) {
                    FL_ALIGN16 float osc_a[4], env_a[4], att_a[4], gl_a[4], gr_a[4], itd_a[4];
                    FL_ALIGN16 float raw_l_a[4], raw_r_a[4], hsl_a[4], hsr_a[4];
                    FL_ALIGN16 float dl_y0[4], dl_y1[4], dl_y2[4], dl_y3[4], dl_mu[4];
                    FL_ALIGN16 float dr_y0[4], dr_y1[4], dr_y2[4], dr_y3[4], dr_mu[4];
                    FL_ALIGN16 float dl_a[4], dr_a[4];
                    fl_f32x4_t v_itd, v_env;
                    uint32_t lane;

                    for (lane = 0u; lane < 4u; lane++) {
                        env_pt += env_rate * (env_tgt - env_pt);
                        dop_i += d_dop;
                        att_i += d_att;
                        gl_i  += d_gl;
                        gr_i  += d_gr;
                        itd_i += d_itd;
                        env_a[lane] = env_pt;
                        att_a[lane] = att_i;
                        gl_a[lane]  = gl_i;
                        gr_a[lane]  = gr_i;
                        itd_a[lane] = itd_i;
                    }
                    fl_vstore4(osc_a, fl_sw3d_particle_osc4(pt,
                        base_dt_pt * (dop_i - 3.0f * d_dop),
                        base_dt_pt * (dop_i - 2.0f * d_dop),
                        base_dt_pt * (dop_i - d_dop),
                        base_dt_pt * dop_i,
                        timbre));

                    for (lane = 0u; lane < 4u; lane++) {
                        float sig_att = osc_a[lane] * att_a[lane] * env_a[lane];
                        float v_air = (sig_att - air_lp) * g_air;
                        float y_air = v_air + air_lp;
                        air_lp = y_air + v_air;
                        pt->dly[(widx + lane) & FL_SWARM3D_ITD_MASK] = y_air;
                    }

                    v_itd = fl_vload4(itd_a);
                    fl_vstore4(dl_a, fl_vclamp4(fl_vadd4(v_d64, v_itd), v_dlo, v_dhi));
                    fl_vstore4(dr_a, fl_vclamp4(fl_vsub4(v_d64, v_itd), v_dlo, v_dhi));
                    for (lane = 0u; lane < 4u; lane++) {
                        uint32_t wl = (widx + lane) & FL_SWARM3D_ITD_MASK;
                        float pos_l = (float)wl - dl_a[lane];
                        uint32_t il1, ir1;
                        float pos_r;
                        if (pos_l < 0.0f) pos_l += (float)FL_SWARM3D_ITD_LEN;
                        il1 = (uint32_t)pos_l;
                        dl_mu[lane] = pos_l - (float)il1;
                        il1 &= FL_SWARM3D_ITD_MASK;
                        dl_y0[lane] = pt->dly[(il1 - 1u) & FL_SWARM3D_ITD_MASK];
                        dl_y1[lane] = pt->dly[il1];
                        dl_y2[lane] = pt->dly[(il1 + 1u) & FL_SWARM3D_ITD_MASK];
                        dl_y3[lane] = pt->dly[(il1 + 2u) & FL_SWARM3D_ITD_MASK];

                        pos_r = (float)wl - dr_a[lane];
                        if (pos_r < 0.0f) pos_r += (float)FL_SWARM3D_ITD_LEN;
                        ir1 = (uint32_t)pos_r;
                        dr_mu[lane] = pos_r - (float)ir1;
                        ir1 &= FL_SWARM3D_ITD_MASK;
                        dr_y0[lane] = pt->dly[(ir1 - 1u) & FL_SWARM3D_ITD_MASK];
                        dr_y1[lane] = pt->dly[ir1];
                        dr_y2[lane] = pt->dly[(ir1 + 1u) & FL_SWARM3D_ITD_MASK];
                        dr_y3[lane] = pt->dly[(ir1 + 2u) & FL_SWARM3D_ITD_MASK];
                    }
                    widx = (widx + 4u) & FL_SWARM3D_ITD_MASK;

                    {
                        fl_f32x4_t y0 = fl_vload4(dl_y0), y1 = fl_vload4(dl_y1), y2 = fl_vload4(dl_y2), y3 = fl_vload4(dl_y3);
                        fl_f32x4_t mu = fl_vload4(dl_mu);
                        fl_f32x4_t c1 = fl_vmul4(v_half, fl_vsub4(y2, y0));
                        fl_f32x4_t c2 = fl_vsub4(fl_vfma4(v_c20, y2, fl_vsub4(y0, fl_vmul4(v_c25, y1))), fl_vmul4(v_half, y3));
                        fl_f32x4_t c3 = fl_vfma4(v_half, fl_vsub4(y3, y0), fl_vmul4(v_c15, fl_vsub4(y1, y2)));
                        fl_vstore4(raw_l_a, fl_vfma4(fl_vfma4(fl_vfma4(c3, mu, c2), mu, c1), mu, y1));
                    }
                    {
                        fl_f32x4_t y0 = fl_vload4(dr_y0), y1 = fl_vload4(dr_y1), y2 = fl_vload4(dr_y2), y3 = fl_vload4(dr_y3);
                        fl_f32x4_t mu = fl_vload4(dr_mu);
                        fl_f32x4_t c1 = fl_vmul4(v_half, fl_vsub4(y2, y0));
                        fl_f32x4_t c2 = fl_vsub4(fl_vfma4(v_c20, y2, fl_vsub4(y0, fl_vmul4(v_c25, y1))), fl_vmul4(v_half, y3));
                        fl_f32x4_t c3 = fl_vfma4(v_half, fl_vsub4(y3, y0), fl_vmul4(v_c15, fl_vsub4(y1, y2)));
                        fl_vstore4(raw_r_a, fl_vfma4(fl_vfma4(fl_vfma4(c3, mu, c2), mu, c1), mu, y1));
                    }

                    for (lane = 0u; lane < 4u; lane++) {
                        float v_hsl = (raw_l_a[lane] - hs_lp_l) * g_hsl;
                        float y_hsl = v_hsl + hs_lp_l;
                        float v_hsr, y_hsr;
                        hs_lp_l = y_hsl + v_hsl;
                        hsl_a[lane] = y_hsl;

                        v_hsr = (raw_r_a[lane] - hs_lp_r) * g_hsr;
                        y_hsr = v_hsr + hs_lp_r;
                        hs_lp_r = y_hsr + v_hsr;
                        hsr_a[lane] = y_hsr;
                    }

                    v_env = fl_vload4(env_a);
                    fl_vstoreu4(&sum_l_blk[i], fl_vfma4(fl_vload4(hsl_a), fl_vload4(gl_a), fl_vloadu4(&sum_l_blk[i])));
                    fl_vstoreu4(&sum_r_blk[i], fl_vfma4(fl_vload4(hsr_a), fl_vload4(gr_a), fl_vloadu4(&sum_r_blk[i])));
                    fl_vstoreu4(&act_w_blk[i], fl_vfma4(v_env, v_env, fl_vloadu4(&act_w_blk[i])));
                }
                pt->env = env_pt;
                pt->air_lp = fl_sw3d_flushf(air_lp);
                pt->hs_lp_l = fl_sw3d_flushf(hs_lp_l);
                pt->hs_lp_r = fl_sw3d_flushf(hs_lp_r);
                pt->widx = widx;
            } else {
                for (i = 0u; i < n; i++) {
                    float t_blk = ((float)i + 1.0f) * inv_n;
                    float dop_i, att_i, gl_i, gr_i, itd_i;
                    float osc, sig_att, v_air, y_air;
                    uint32_t wl, il1, ir1;
                    float d_l, d_r, pos_l, mul, raw_l, pos_r, mur, raw_r;
                    float v_hsl, y_hsl, v_hsr, y_hsr;

                    pt->env += env_rate * (pt->env_tgt - pt->env);
                    if (pt->pending_vi != 0xFFu && pt->env <= 0.004f) {
                        pt->owner_vi = pt->pending_vi;
                        pt->pending_vi = 0xFFu;
                        pt->env = 0.0f;
                        pt->env_tgt = 1.0f;
                        break;
                    }
                    if (pt->env < 1e-4f && pt->env_tgt < 1e-4f) {
                        pt->env = 0.0f;
                        continue;
                    }

                    dop_i = pt->dop_prev + (pt->dop_cur - pt->dop_prev) * t_blk;
                    att_i = pt->att_prev + (pt->att_cur - pt->att_prev) * t_blk;
                    gl_i  = pt->g_l_prev + (pt->g_l_cur - pt->g_l_prev) * t_blk;
                    gr_i  = pt->g_r_prev + (pt->g_r_cur - pt->g_r_prev) * t_blk;
                    itd_i = pt->itd_prev + (pt->itd_cur - pt->itd_prev) * t_blk;

                    osc = fl_sw3d_particle_osc(pt, base_dt_pt * dop_i, timbre);
                    sig_att = osc * att_i * pt->env;

                    v_air = (sig_att - pt->air_lp) * pt->g_air;
                    y_air = v_air + pt->air_lp;
                    pt->air_lp = fl_sw3d_flushf(y_air + v_air);

                    wl = pt->widx;
                    pt->dly[wl] = y_air;

                    d_l = fl_sw3d_clampf(64.0f + itd_i, 2.0f, 124.0f);
                    d_r = fl_sw3d_clampf(64.0f - itd_i, 2.0f, 124.0f);

                    pos_l = (float)wl - d_l;
                    if (pos_l < 0.0f) pos_l += (float)FL_SWARM3D_ITD_LEN;
                    il1 = (uint32_t)pos_l & FL_SWARM3D_ITD_MASK;
                    mul = pos_l - flm_floorf(pos_l);
                    raw_l = flm_hermite4(mul,
                                         pt->dly[(il1 - 1u) & FL_SWARM3D_ITD_MASK],
                                         pt->dly[il1],
                                         pt->dly[(il1 + 1u) & FL_SWARM3D_ITD_MASK],
                                         pt->dly[(il1 + 2u) & FL_SWARM3D_ITD_MASK]);

                    pos_r = (float)wl - d_r;
                    if (pos_r < 0.0f) pos_r += (float)FL_SWARM3D_ITD_LEN;
                    ir1 = (uint32_t)pos_r & FL_SWARM3D_ITD_MASK;
                    mur = pos_r - flm_floorf(pos_r);
                    raw_r = flm_hermite4(mur,
                                         pt->dly[(ir1 - 1u) & FL_SWARM3D_ITD_MASK],
                                         pt->dly[ir1],
                                         pt->dly[(ir1 + 1u) & FL_SWARM3D_ITD_MASK],
                                         pt->dly[(ir1 + 2u) & FL_SWARM3D_ITD_MASK]);

                    pt->widx = (wl + 1u) & FL_SWARM3D_ITD_MASK;

                    v_hsl = (raw_l - pt->hs_lp_l) * pt->g_hs_l;
                    y_hsl = v_hsl + pt->hs_lp_l;
                    pt->hs_lp_l = fl_sw3d_flushf(y_hsl + v_hsl);

                    v_hsr = (raw_r - pt->hs_lp_r) * pt->g_hs_r;
                    y_hsr = v_hsr + pt->hs_lp_r;
                    pt->hs_lp_r = fl_sw3d_flushf(y_hsr + v_hsr);

                    sum_l_blk[i] += y_hsl * gl_i;
                    sum_r_blk[i] += y_hsr * gr_i;
                    act_w_blk[i] += pt->env * pt->env;
                }
            }
        }
    }

    i = 0u;
    if ((n & 3u) == 0u) {
        const fl_f32x4_t v_aw_th = fl_vsplat4(0.35f);
        const fl_f32x4_t v_045   = fl_vsplat4(0.45f);
        const fl_f32x4_t v_080   = fl_vsplat4(0.80f);
        const fl_f32x4_t v_half  = fl_vsplat4(0.5f);
        for (; i < n; i += 4u) {
            fl_f32x4_t v_aw = fl_vloadu4(&act_w_blk[i]);
            fl_f32x4_t v_den = fl_vselect_gt4(v_aw, v_aw_th, fl_vadd4(v_aw, v_045), v_080);
            fl_f32x4_t v_nd = fl_vrsqrt4(v_den);
            fl_f32x4_t v_rl = fl_vmul4(fl_vloadu4(&sum_l_blk[i]), v_nd);
            fl_f32x4_t v_rr = fl_vmul4(fl_vloadu4(&sum_r_blk[i]), v_nd);
            fl_f32x4_t v_sq = fl_vmul4(v_half, fl_vfma4(v_rl, v_rl, fl_vmul4(v_rr, v_rr)));
            FL_ALIGN16 float rl_a[4] = {0.0f}, rr_a[4] = {0.0f}, sq_a[4] = {0.0f};
            FL_ALIGN16 float rms_a[4] = {0.0f}, inv_rms_a[4] = {0.0f};
            uint32_t lane;
            fl_vstore4(rl_a, v_rl);
            fl_vstore4(rr_a, v_rr);
            fl_vstore4(sq_a, v_sq);
            for (lane = 0u; lane < 4u; lane++) {
                rms_env += 0.00055f * (sq_a[lane] - rms_env);
                rms_a[lane] = rms_env > 1e-6f ? rms_env : 1e-6f;
            }
            {
                fl_f32x4_t v_re = fl_vload4(rms_a);
                fl_vstore4(inv_rms_a, fl_vmul4(v_re, fl_vrsqrt4(v_re)));
            }
            FL_ALIGN16 float xl_a[4] = {0.0f}, xr_a[4] = {0.0f}, g_a[4] = {0.0f};
            FL_ALIGN16 float fl_a[4] = {0.0f}, fr_a[4] = {0.0f};
            for (lane = 0u; lane < 4u; lane++) {
                float agc_g = fl_sw3d_clampf(0.64f / (0.08f + inv_rms_a[lane]), 0.75f, 2.75f);
                float in_l = rl_a[lane] * agc_g;
                float in_r = rr_a[lane] * agc_g;
                float dcl, dcr;
                poly_sm += poly_rate * (poly_tgt - poly_sm);
                dcl = in_l - dc_xl + 0.9965f * dc_yl;
                dc_xl = in_l;
                dc_yl = dcl;
                dcr = in_r - dc_xr + 0.9965f * dc_yr;
                dc_xr = in_r;
                dc_yr = dcr;
                xl_a[lane] = dcl * 1.45f;
                xr_a[lane] = dcr * 1.45f;
                g_a[lane]  = (amp0 + d_amp * (float)(i + lane)) * vel_g * poly_sm * vfs_scale;
            }
            /* Batch 4x L and 4x R ADAA1 antiderivatives (2 vector exp calls instead of 8!) */
            fl_vstore4(fl_a, fl_sw3d_tanh_F1_4(fl_vload4(xl_a)));
            fl_vstore4(fr_a, fl_sw3d_tanh_F1_4(fl_vload4(xr_a)));
            for (lane = 0u; lane < 4u; lane++) {
                float sat_l = fl_sw3d_tanh_adaa1_with_F1(xl_a[lane], fl_a[lane], &vs->adaa_l_x1, &vs->adaa_l_F1);
                float sat_r = fl_sw3d_tanh_adaa1_with_F1(xr_a[lane], fr_a[lane], &vs->adaa_r_x1, &vs->adaa_r_F1);
                out_l[i + lane] = fl_sw3d_clampf(sat_l * g_a[lane], -0.45f, 0.45f);
                out_r[i + lane] = fl_sw3d_clampf(sat_r * g_a[lane], -0.45f, 0.45f);
            }
        }
    }
    for (; i < n; i++) {
        float active_w = act_w_blk[i];
        float norm_d = 1.0f / flm_sqrtf(active_w > 0.35f ? (active_w + 0.45f) : 0.80f);
        float raw_l = sum_l_blk[i] * norm_d;
        float raw_r = sum_r_blk[i] * norm_d;
        float sq_cur = 0.5f * (raw_l * raw_l + raw_r * raw_r);
        float rms_cur, agc_g, in_l, in_r, dcl, dcr, sat_l, sat_r, amp_cur, g_voice;

        rms_env += 0.00055f * (sq_cur - rms_env);
        rms_cur = flm_sqrtf(rms_env > 1e-6f ? rms_env : 1e-6f);
        agc_g = fl_sw3d_clampf(0.64f / (0.08f + rms_cur), 0.75f, 2.75f);

        poly_sm += poly_rate * (poly_tgt - poly_sm);
        in_l = raw_l * agc_g;
        in_r = raw_r * agc_g;

        dcl = in_l - dc_xl + 0.9965f * dc_yl;
        dc_xl = in_l;
        dc_yl = dcl;
        dcr = in_r - dc_xr + 0.9965f * dc_yr;
        dc_xr = in_r;
        dc_yr = dcr;

        sat_l = fl_sw3d_tanh_adaa1(dcl * 1.45f, &vs->adaa_l_x1, &vs->adaa_l_F1);
        sat_r = fl_sw3d_tanh_adaa1(dcr * 1.45f, &vs->adaa_r_x1, &vs->adaa_r_F1);

        amp_cur = amp0 + d_amp * (float)i;
        g_voice = amp_cur * vel_g * poly_sm * vfs_scale;
        out_l[i] = fl_sw3d_clampf(sat_l * g_voice, -0.45f, 0.45f);
        out_r[i] = fl_sw3d_clampf(sat_r * g_voice, -0.45f, 0.45f);
    }

    vs->poly_sm = poly_sm;
    vs->rms_env = fl_sw3d_flushf(rms_env);
    vs->dc_xl = fl_sw3d_flushf(dc_xl);
    vs->dc_yl = fl_sw3d_flushf(dc_yl);
    vs->dc_xr = fl_sw3d_flushf(dc_xr);
    vs->dc_yr = fl_sw3d_flushf(dc_yr);
    fl_audio_ftz_leave(ftz);
}

#ifdef __cplusplus
}
#endif

#endif /* FL_ORIG_SWARM_3D_KERNEL_H */
