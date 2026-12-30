/* SPDX-License-Identifier: MPL-2.0 OR GPL-3.0-only */
/* FL-Provenance: ORIGINAL_SOLO_AUTHORED */
/* Pure C11 multi-instance #78 GLISSON Microsound Swarm Synthesizer (float32).
 *   - Up to 16 overlapping pitched microsound grains per voice
 *   - Hann, Gaussian, and Tukey microsound windows
 *   - Independent per-grain linear/exp/parabolic glissando trajectories
 *   - 5 timbres: SINE, FORMNT, BELL, BRASS, PULSAR + FREEZE shimmer mode
 *   - Stereo panning jitter, DC blocker, adaptive cloud RMS leveling & ADAA1 limiter
 * Zero globals, zero heap, zero dependency on Felucca core headers. */
#ifndef FL_ORIG_GLISSON_KERNEL_H
#define FL_ORIG_GLISSON_KERNEL_H

#include "../fl_orig_dsp.h"
#include "../fl_orig_wdf.h"

#ifdef __cplusplus
extern "C" {
#endif

#define FL_GLISSON_GRAINS   16u
#define FL_GLISSON_TIMBRE_N 5u
#define FL_GLISSON_DIR_N    6u

enum {
    FL_GL_TMB_SINE = 0,
    FL_GL_TMB_FORMNT,
    FL_GL_TMB_BELL,
    FL_GL_TMB_BRASS,
    FL_GL_TMB_PULSAR
};

enum {
    FL_GL_DIR_UP = 0,
    FL_GL_DIR_DOWN,
    FL_GL_DIR_BIPOL,
    FL_GL_DIR_CHORD,
    FL_GL_DIR_RAND,
    FL_GL_DIR_FALL
};

enum {
    FL_GL_TRAJ_EXP = 0,
    FL_GL_TRAJ_LIN,
    FL_GL_TRAJ_PARA_UP,
    FL_GL_TRAJ_PARA_DN
};

static const float FL_GL_FORMANT_TAB[128] = {
     0.000000f,  0.228612f,  0.435714f,  0.602117f,  0.713004f,  0.760072f,  0.742913f,  0.668868f,
     0.551595f,  0.409018f,  0.260852f,  0.125909f,  0.019553f, -0.049302f, -0.078932f, -0.074415f,
    -0.045786f, -0.005619f,  0.033290f,  0.060405f,  0.069546f,  0.059534f,  0.034183f,  0.001053f,
    -0.031522f, -0.055825f, -0.066402f, -0.060902f, -0.040595f, -0.010252f,  0.023061f,  0.051822f,
     0.069713f,  0.073143f,  0.062003f,  0.039321f,  0.010315f, -0.018991f, -0.043183f, -0.058415f,
    -0.063195f, -0.058438f, -0.047010f, -0.032842f, -0.019801f, -0.010716f, -0.006743f, -0.007243f,
    -0.010143f, -0.012711f, -0.012465f, -0.008005f,  0.000433f,  0.011066f,  0.021167f,  0.028024f,
     0.029842f,  0.026288f,  0.018412f,  0.008161f, -0.002096f, -0.010075f, -0.014320f, -0.014517f,
    -0.011343f, -0.006055f,  0.000108f,  0.006262f,  0.012013f,  0.017254f,  0.021869f,  0.025525f,
     0.027603f,  0.027351f,  0.024189f,  0.018007f,  0.009386f, -0.000376f, -0.009565f, -0.016557f,
    -0.020162f, -0.019937f, -0.016310f, -0.010402f, -0.003681f,  0.002325f,  0.006423f,  0.008023f,
     0.007213f,  0.004628f,  0.001208f, -0.002165f, -0.005018f, -0.007228f, -0.008944f, -0.010427f,
    -0.011906f, -0.013493f, -0.015206f, -0.017045f, -0.018987f, -0.020994f, -0.023027f, -0.025064f,
    -0.027119f, -0.029252f, -0.031582f, -0.034292f, -0.037625f, -0.041862f, -0.047281f, -0.054112f,
    -0.062467f, -0.072271f, -0.083226f, -0.094769f, -0.106072f, -0.116060f, -0.123493f, -0.127084f,
    -0.125634f, -0.118193f, -0.104198f, -0.083585f, -0.056845f, -0.025033f,  0.010200f,  0.046750f
};

static const float FL_GL_CHORD_SEMI[8] = {
    -12.0f, 0.0f, 3.0f, 7.0f, 12.0f, 15.0f, 19.0f, 24.0f
};

typedef struct {
    float   ph;
    float   frm_ph;
    float   f0;
    float   f1;
    float   t;
    float   dt;
    float   pan_l;
    float   pan_r;
    float   amp;
    uint8_t active;
    uint8_t traj;
    uint8_t win;
    uint8_t rsv;
} fl_glisson_grain_t;

typedef struct {
    fl_glisson_grain_t g[FL_GLISSON_GRAINS];
    uint32_t           rng;
    float              spawn_acc;
    float              shep_ph;
    float              freeze_drift;
    float              rms_env;
    float              dc_xl, dc_yl;
    float              dc_xr, dc_yr;
    float              adaa_l_x1, adaa_l_F1;
    float              adaa_r_x1, adaa_r_F1;
    fl_tpt_smooth_t    sm_dens;
    fl_tpt_smooth_t    sm_glide;
    fl_tpt_smooth_t    sm_spread;
    fl_tpt_smooth_t    sm_stereo;
    uint8_t            next_slot;
    uint8_t            inited;
    uint8_t            rsv[2];
} fl_glisson_vst_t;

static inline float fl_gl_flushf(float x)
{
    if (!(x >= -16.0f && x <= 16.0f)) return 0.0f;
    return flm_flush(x);
}

static inline float fl_gl_wrap01(float x)
{
    x -= flm_floorf(x);
    if (x < 0.0f) x += 1.0f;
    if (x >= 1.0f) x -= 1.0f;
    return x;
}

/* Branchless wrap for ph in [0, 1) incremented by dt in [0, 0.5) */
static inline float fl_gl_wrap01_fast(float x)
{
    return (x >= 1.0f) ? (x - 1.0f) : x;
}

/* Single-precision turn sine matching fl_vsin_turns4 / flm_sin_pi (max err < 2e-7) */
static inline float fl_gl_sin_turns_f32(float ph)
{
    float x = (ph - flm_floorf(ph + 0.5f)) * FLM_TAU;
    return flm_sin_pi(x);
}

/* Fast scalar expf matching fl_vexp_4 for Gaussian window */
static inline float fl_gl_exp_f32(float x)
{
    return flm_expf(x);
}

static inline uint32_t fl_gl_rng(uint32_t *s)
{
    uint32_t x = *s ? *s : 0x474C4953u;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *s = x;
    return x;
}

static inline float fl_gl_uni(uint32_t *s)
{
    return (float)(fl_gl_rng(s) >> 8) * (1.0f / 16777216.0f);
}

static inline float fl_gl_bipo(uint32_t *s)
{
    return fl_gl_uni(s) * 2.0f - 1.0f;
}

static inline float fl_gl_window(float t, uint8_t win_type)
{
    if (t <= 0.0f || t >= 1.0f) return 0.0f;
    if (win_type == 1u) {
        float u = 2.0f * t - 1.0f;
        float u2 = u * u;
        float edge = 1.0f - u2 * u2;
        return fl_gl_exp_f32(-4.2f * u2) * (edge > 0.0f ? edge : 0.0f);
    }
    if (win_type == 2u) {
        if (t < 0.25f) {
            float s = fl_gl_sin_turns_f32(t);
            return s * s;
        }
        if (t > 0.75f) {
            float s = fl_gl_sin_turns_f32(1.0f - t);
            return s * s;
        }
        return 1.0f;
    }
    {
        float s = fl_gl_sin_turns_f32(t * 0.5f);
        return s * s;
    }
}

/* 4-lane SIMD window evaluator (uniform win_type fast path) */
static inline fl_f32x4_t fl_gl_window4_same(fl_f32x4_t v_t, uint8_t win_type)
{
    const fl_f32x4_t v_zero = fl_vsplat4(0.0f);
    const fl_f32x4_t v_one  = fl_vsplat4(1.0f);
    fl_f32x4_t v_w;
    if (win_type == 1u) {
        fl_f32x4_t v_u = fl_vfma4(fl_vsplat4(2.0f), v_t, fl_vsplat4(-1.0f));
        fl_f32x4_t v_u2 = fl_vmul4(v_u, v_u);
        fl_f32x4_t v_edge = fl_vmax4(fl_vfma4(fl_vsplat4(-1.0f), fl_vmul4(v_u2, v_u2), v_one), v_zero);
        v_w = fl_vmul4(fl_vexp_4(fl_vmul4(fl_vsplat4(-4.2f), v_u2)), v_edge);
    } else if (win_type == 2u) {
        fl_f32x4_t v_arg = fl_vmin4(v_t, fl_vsub4(v_one, v_t));
        fl_f32x4_t v_s = fl_vsin_turns4(v_arg);
        v_w = fl_vselect_gt4(fl_vsplat4(0.25f), v_arg, fl_vmul4(v_s, v_s), v_one);
    } else {
        fl_f32x4_t v_s = fl_vsin_turns4(fl_vmul4(v_t, fl_vsplat4(0.5f)));
        v_w = fl_vmul4(v_s, v_s);
    }
    v_w = fl_vselect_gt4(v_t, v_zero, v_w, v_zero);
    return fl_vselect_gt4(v_one, v_t, v_w, v_zero);
}

static inline float fl_gl_formant_lerp(float ph)
{
    float pos = ph * 128.0f;
    uint32_t idx = (uint32_t)pos & 127u;
    uint32_t nxt = (idx + 1u) & 127u;
    float frac = pos - (float)(uint32_t)pos;
    return FL_GL_FORMANT_TAB[idx] + frac * (FL_GL_FORMANT_TAB[nxt] - FL_GL_FORMANT_TAB[idx]);
}

static inline fl_f32x4_t fl_gl_formant_lerp4(fl_f32x4_t v_ph)
{
    FL_ALIGN16 float p_arr[4];
    FL_ALIGN16 float y_arr[4];
    fl_vstore4(p_arr, fl_vmul4(v_ph, fl_vsplat4(128.0f)));
    for (uint32_t j = 0u; j < 4u; j++) {
        float pos = p_arr[j];
        int32_t ip = (int32_t)pos;
        uint32_t idx = (uint32_t)ip & 127u;
        uint32_t nxt = (idx + 1u) & 127u;
        float frac = pos - (float)ip;
        y_arr[j] = FL_GL_FORMANT_TAB[idx] + frac * (FL_GL_FORMANT_TAB[nxt] - FL_GL_FORMANT_TAB[idx]);
    }
    return fl_vload4(y_arr);
}

static inline float fl_gl_grain_osc(float ph, float frm_ph, float dt, uint8_t timbre)
{
    if (timbre == FL_GL_TMB_SINE)
        return fl_gl_sin_turns_f32(ph);
    if (timbre == FL_GL_TMB_FORMNT) {
        float tbl = fl_gl_formant_lerp(ph) * 2.15f;
        if (dt > 0.14f) {
            float s1 = fl_gl_sin_turns_f32(ph);
            float k = flm_clampf((0.40f - dt) * (1.0f / 0.26f), 0.0f, 1.0f);
            return s1 + k * (tbl - s1);
        }
        return tbl;
    }
    if (timbre == FL_GL_TMB_BELL) {
        float s1 = fl_gl_sin_turns_f32(ph);
        float out = 0.78f * s1;
        if (dt < 0.16f) {
            float g2 = flm_clampf((0.16f - dt) * 14.0f, 0.0f, 1.0f);
            out += 0.34f * g2 * fl_gl_sin_turns_f32(frm_ph * 2.756f);
            if (dt < 0.09f) {
                float g3 = flm_clampf((0.09f - dt) * 20.0f, 0.0f, 1.0f);
                out += 0.20f * g3 * fl_gl_sin_turns_f32(frm_ph * 5.404f);
            }
        }
        return out;
    }
    if (timbre == FL_GL_TMB_BRASS) {
        float s1 = fl_gl_sin_turns_f32(ph);
        float out = 0.72f * s1;
        if (dt < 0.22f) {
            float c1 = fl_gl_sin_turns_f32(ph + 0.25f);
            float g2 = flm_clampf((0.22f - dt) * 10.0f, 0.0f, 1.0f);
            float s2 = 2.0f * s1 * c1;
            out += 0.36f * g2 * s2;
            if (dt < 0.14f) {
                float g3 = flm_clampf((0.14f - dt) * 14.0f, 0.0f, 1.0f);
                float s3 = s1 * (3.0f - 4.0f * s1 * s1);
                out += 0.24f * g3 * s3;
                if (dt < 0.10f) {
                    float g4 = flm_clampf((0.10f - dt) * 18.0f, 0.0f, 1.0f);
                    float s4 = 2.0f * s2 * (2.0f * c1 * c1 - 1.0f);
                    out += 0.16f * g4 * s4;
                }
            }
        }
        return out;
    }
    {
        float duty = (dt < 0.08f) ? 0.54f : flm_clampf(0.54f + (dt - 0.08f) * 2.0f, 0.54f, 0.96f);
        if (ph >= duty) return 0.0f;
        float u = ph / duty;
        float env = fl_gl_sin_turns_f32(u * 0.5f);
        float p_env = env * env;
        float g_frm = (dt < 0.12f) ? flm_clampf((0.12f - dt) * 16.0f, 0.0f, 1.0f) : 0.0f;
        float car = fl_gl_sin_turns_f32(u * (1.0f + 2.0f * g_frm));
        return p_env * car * (1.42f * flm_rsqrtf(duty));
    }
}

/* 4-lane SIMD grain oscillator evaluator */
static inline fl_f32x4_t fl_gl_grain_osc4(fl_f32x4_t v_ph, fl_f32x4_t v_frm_ph,
                                          fl_f32x4_t v_dt, const float dt_arr[4],
                                          uint8_t timbre)
{
    const fl_f32x4_t v_zero = fl_vsplat4(0.0f);
    const fl_f32x4_t v_one  = fl_vsplat4(1.0f);
    if (timbre == FL_GL_TMB_SINE) {
        return fl_vsin_turns4(v_ph);
    }
    if (timbre == FL_GL_TMB_FORMNT) {
        fl_f32x4_t v_tbl = fl_vmul4(fl_gl_formant_lerp4(v_ph), fl_vsplat4(2.15f));
        if (dt_arr[0] > 0.14f || dt_arr[1] > 0.14f || dt_arr[2] > 0.14f || dt_arr[3] > 0.14f) {
            fl_f32x4_t v_s1 = fl_vsin_turns4(v_ph);
            fl_f32x4_t v_k = fl_vclamp4(fl_vmul4(fl_vsub4(fl_vsplat4(0.40f), v_dt), fl_vsplat4(1.0f / 0.26f)),
                                        v_zero, v_one);
            return fl_vfma4(v_k, fl_vsub4(v_tbl, v_s1), v_s1);
        }
        return v_tbl;
    }
    if (timbre == FL_GL_TMB_BELL) {
        fl_f32x4_t v_s1 = fl_vsin_turns4(v_ph);
        fl_f32x4_t v_out = fl_vmul4(fl_vsplat4(0.78f), v_s1);
        if (dt_arr[0] < 0.16f || dt_arr[1] < 0.16f || dt_arr[2] < 0.16f || dt_arr[3] < 0.16f) {
            fl_f32x4_t v_g2 = fl_vclamp4(fl_vmul4(fl_vsub4(fl_vsplat4(0.16f), v_dt), fl_vsplat4(14.0f)),
                                         v_zero, v_one);
            fl_f32x4_t v_h2 = fl_vsin_turns4(fl_vmul4(v_frm_ph, fl_vsplat4(2.756f)));
            v_out = fl_vfma4(fl_vmul4(fl_vsplat4(0.34f), v_g2), v_h2, v_out);
            if (dt_arr[0] < 0.09f || dt_arr[1] < 0.09f || dt_arr[2] < 0.09f || dt_arr[3] < 0.09f) {
                fl_f32x4_t v_g3 = fl_vclamp4(fl_vmul4(fl_vsub4(fl_vsplat4(0.09f), v_dt), fl_vsplat4(20.0f)),
                                             v_zero, v_one);
                fl_f32x4_t v_h3 = fl_vsin_turns4(fl_vmul4(v_frm_ph, fl_vsplat4(5.404f)));
                v_out = fl_vfma4(fl_vmul4(fl_vsplat4(0.20f), v_g3), v_h3, v_out);
            }
        }
        return v_out;
    }
    if (timbre == FL_GL_TMB_BRASS) {
        fl_f32x4_t v_s1 = fl_vsin_turns4(v_ph);
        fl_f32x4_t v_out = fl_vmul4(fl_vsplat4(0.72f), v_s1);
        if (dt_arr[0] < 0.22f || dt_arr[1] < 0.22f || dt_arr[2] < 0.22f || dt_arr[3] < 0.22f) {
            fl_f32x4_t v_c1 = fl_vsin_turns4(fl_vadd4(v_ph, fl_vsplat4(0.25f)));
            fl_f32x4_t v_two = fl_vsplat4(2.0f);
            fl_f32x4_t v_s2 = fl_vmul4(fl_vmul4(v_two, v_s1), v_c1);
            fl_f32x4_t v_g2 = fl_vclamp4(fl_vmul4(fl_vsub4(fl_vsplat4(0.22f), v_dt), fl_vsplat4(10.0f)),
                                         v_zero, v_one);
            v_out = fl_vfma4(fl_vmul4(fl_vsplat4(0.36f), v_g2), v_s2, v_out);
            if (dt_arr[0] < 0.14f || dt_arr[1] < 0.14f || dt_arr[2] < 0.14f || dt_arr[3] < 0.14f) {
                fl_f32x4_t v_s3 = fl_vmul4(v_s1, fl_vfma4(fl_vsplat4(-4.0f), fl_vmul4(v_s1, v_s1), fl_vsplat4(3.0f)));
                fl_f32x4_t v_g3 = fl_vclamp4(fl_vmul4(fl_vsub4(fl_vsplat4(0.14f), v_dt), fl_vsplat4(14.0f)),
                                             v_zero, v_one);
                v_out = fl_vfma4(fl_vmul4(fl_vsplat4(0.24f), v_g3), v_s3, v_out);
                if (dt_arr[0] < 0.10f || dt_arr[1] < 0.10f || dt_arr[2] < 0.10f || dt_arr[3] < 0.10f) {
                    fl_f32x4_t v_c2 = fl_vfma4(v_two, fl_vmul4(v_c1, v_c1), fl_vsplat4(-1.0f));
                    fl_f32x4_t v_s4 = fl_vmul4(fl_vmul4(v_two, v_s2), v_c2);
                    fl_f32x4_t v_g4 = fl_vclamp4(fl_vmul4(fl_vsub4(fl_vsplat4(0.10f), v_dt), fl_vsplat4(18.0f)),
                                                 v_zero, v_one);
                    v_out = fl_vfma4(fl_vmul4(fl_vsplat4(0.16f), v_g4), v_s4, v_out);
                }
            }
        }
        return v_out;
    }
    /* FL_GL_TMB_PULSAR */
    {
        fl_f32x4_t v_duty = fl_vclamp4(fl_vfma4(fl_vsub4(v_dt, fl_vsplat4(0.08f)), fl_vsplat4(2.0f), fl_vsplat4(0.54f)),
                                       fl_vsplat4(0.54f), fl_vsplat4(0.96f));
        fl_f32x4_t v_u = fl_vdiv4(v_ph, v_duty);
        fl_f32x4_t v_env = fl_vsin_turns4(fl_vmul4(v_u, fl_vsplat4(0.5f)));
        fl_f32x4_t v_penv = fl_vmul4(v_env, v_env);
        fl_f32x4_t v_gfrm = fl_vclamp4(fl_vmul4(fl_vsub4(fl_vsplat4(0.12f), v_dt), fl_vsplat4(16.0f)),
                                       v_zero, v_one);
        fl_f32x4_t v_car = fl_vsin_turns4(fl_vmul4(v_u, fl_vfma4(fl_vsplat4(2.0f), v_gfrm, v_one)));
        fl_f32x4_t v_sig = fl_vmul4(fl_vmul4(v_penv, v_car), fl_vmul4(fl_vsplat4(1.42f), fl_vrsqrt4(v_duty)));
        return fl_vselect_gt4(v_duty, v_ph, v_sig, v_zero);
    }
}

static inline uint32_t fl_glisson_spawn_grain_idx(fl_glisson_vst_t *vs, float fs, float base_dt,
                                                  float grain_ms, float glide_semi, float spread01,
                                                  uint32_t dir_mode, uint32_t timbre, float stereo01,
                                                  float init_t)
{
    uint32_t idx = vs->next_slot % FL_GLISSON_GRAINS;
    for (uint32_t k = 0u; k < FL_GLISSON_GRAINS; k++) {
        uint32_t cand = (vs->next_slot + k) % FL_GLISSON_GRAINS;
        if (!vs->g[cand].active) { idx = cand; break; }
    }
    vs->next_slot = (uint8_t)((idx + 1u) % FL_GLISSON_GRAINS);
    fl_glisson_grain_t *gr = &vs->g[idx];

    float scatter_semi;
    if (dir_mode == FL_GL_DIR_CHORD) {
        uint32_t ci = (fl_gl_rng(&vs->rng) >> 24) & 7u;
        float max_span = (spread01 < 0.25f) ? 2.0f : (spread01 < 0.60f ? 5.0f : 8.0f);
        uint32_t c_idx = (uint32_t)((float)ci * max_span * (1.0f / 8.0f));
        float det = fl_gl_bipo(&vs->rng) * (0.08f * spread01);
        scatter_semi = FL_GL_CHORD_SEMI[c_idx & 7u] + det;
    } else if (dir_mode == FL_GL_DIR_UP || dir_mode == FL_GL_DIR_DOWN) {
        float oct_k = (spread01 > 0.20f) ? flm_floorf(fl_gl_uni(&vs->rng) * 3.0f - 1.0f) : 0.0f;
        scatter_semi = oct_k * 12.0f + fl_gl_bipo(&vs->rng) * (0.06f * spread01);
    } else {
        scatter_semi = fl_gl_bipo(&vs->rng) * (spread01 * 18.0f);
    }

    float g_semi;
    uint8_t traj = FL_GL_TRAJ_EXP;
    uint8_t win = 0u;
    if (dir_mode == FL_GL_DIR_UP) {
        g_semi = flm_fabsf(glide_semi);
        traj = FL_GL_TRAJ_EXP;
        win = 0u;
    } else if (dir_mode == FL_GL_DIR_DOWN) {
        g_semi = -flm_fabsf(glide_semi);
        traj = FL_GL_TRAJ_EXP;
        win = 0u;
    } else if (dir_mode == FL_GL_DIR_BIPOL) {
        float sgn = (idx & 1u) ? 1.0f : -1.0f;
        g_semi = glide_semi * sgn * (0.55f + 0.55f * fl_gl_uni(&vs->rng));
        traj = (idx & 2u) ? FL_GL_TRAJ_EXP : FL_GL_TRAJ_LIN;
        win = 1u;
    } else if (dir_mode == FL_GL_DIR_CHORD) {
        float sgn = ((fl_gl_rng(&vs->rng) >> 16) & 1u) ? 1.0f : -1.0f;
        g_semi = glide_semi * 0.45f * sgn;
        traj = FL_GL_TRAJ_PARA_DN;
        win = 2u;
    } else if (dir_mode == FL_GL_DIR_FALL) {
        g_semi = -flm_fabsf(glide_semi) * (0.65f + 0.65f * fl_gl_uni(&vs->rng));
        traj = FL_GL_TRAJ_PARA_UP;
        win = 1u;
    } else {
        g_semi = glide_semi * fl_gl_bipo(&vs->rng) * 1.25f;
        traj = (uint8_t)(fl_gl_rng(&vs->rng) & 3u);
        win = (uint8_t)((fl_gl_rng(&vs->rng) >> 8) % 3u);
    }
    if (timbre == FL_GL_TMB_PULSAR) win = 2u;

    float f0 = flm_clampf(base_dt * flm_exp2f(scatter_semi * (1.0f / 12.0f)), 0.00018f, 0.43f);
    float f1 = flm_clampf(f0 * flm_exp2f(g_semi * (1.0f / 12.0f)), 0.00018f, 0.43f);
    float dur_smp = flm_clampf(grain_ms * (0.82f + 0.36f * fl_gl_uni(&vs->rng)) * 0.001f * fs, 128.0f, 16000.0f);
    float pan = flm_clampf(0.5f + 0.46f * stereo01 * fl_gl_bipo(&vs->rng), 0.03f, 0.97f);

    gr->ph     = fl_gl_uni(&vs->rng);
    gr->frm_ph = fl_gl_uni(&vs->rng);
    gr->f0     = f0;
    gr->f1     = f1;
    gr->t      = flm_clampf(init_t, 0.0f, 0.92f);
    gr->dt     = 1.0f / dur_smp;
    gr->pan_l  = flm_cosf(pan * (FLM_PI * 0.5f));
    gr->pan_r  = flm_sinf(pan * (FLM_PI * 0.5f));
    gr->amp    = 0.72f + 0.40f * fl_gl_uni(&vs->rng);
    gr->active = 1u;
    gr->traj   = traj;
    gr->win    = win;
    return idx;
}

static inline void fl_glisson_spawn_grain(fl_glisson_vst_t *vs, float fs, float base_dt,
                                          float grain_ms, float glide_semi, float spread01,
                                          uint32_t dir_mode, uint32_t timbre, float stereo01,
                                          float init_t)
{
    (void)fl_glisson_spawn_grain_idx(vs, fs, base_dt, grain_ms, glide_semi, spread01,
                                     dir_mode, timbre, stereo01, init_t);
}

static inline void fl_glisson_note_on(fl_glisson_vst_t *vs, const int16_t p[8], float fs,
                                      uint32_t seed, float base_dt, uint8_t is_mono)
{
    memset(vs, 0, sizeof(*vs));
    vs->rng = seed ? seed : 0x474C4953u;
    vs->rms_env = 0.08f;
    vs->inited = 1u;

    float dens01   = (float)flm_clampi(p[0], 0, 127) * (1.0f / 127.0f);
    float grain_ms = 14.0f + 220.0f * flm_powf((float)flm_clampi(p[1], 0, 127) * (1.0f / 127.0f), 1.45f);
    float glide_s  = (float)flm_clampi(p[2], -64, 63) * (24.0f / 63.0f);
    float spread01 = (float)flm_clampi(p[3], 0, 127) * (1.0f / 127.0f);
    uint32_t tmb   = (uint32_t)flm_clampi(p[4], 0, (int32_t)FL_GLISSON_TIMBRE_N - 1);
    uint32_t dir   = (uint32_t)flm_clampi(p[5], 0, (int32_t)FL_GLISSON_DIR_N - 1);
    float ster01   = is_mono ? 0.0f : ((float)flm_clampi(p[7], 0, 127) * (1.0f / 127.0f));

    fl_tpt_smooth_snap(&vs->sm_dens,   dens01);
    fl_tpt_smooth_snap(&vs->sm_glide,  glide_s);
    fl_tpt_smooth_snap(&vs->sm_spread, spread01);
    fl_tpt_smooth_snap(&vs->sm_stereo, ster01);

    float dt_cl = flm_clampf(base_dt, 0.00025f, 0.40f);
    for (uint32_t k = 0u; k < 4u; k++)
        fl_glisson_spawn_grain(vs, fs, dt_cl, grain_ms, glide_s, spread01, dir, tmb, ster01, (float)k * 0.18f);
    vs->spawn_acc = 0.5f;
}

static inline void fl_gl_soa_load(uint32_t m, uint32_t slot, const fl_glisson_grain_t *gr,
                                  uint8_t *slot_map, uint8_t *traj_a, uint8_t *win_a,
                                  float *k_off, float *ph_a, float *frm_a,
                                  float *f0_a, float *df_a, float *t_a, float *dt_a,
                                  float *pan_l_a, float *pan_r_a, float *amp_a,
                                  float *exp_cur_a, float *exp_mul_a, float *frz_dt_a)
{
    float ph0 = fl_gl_wrap01(gr->ph);
    float fp0 = fl_gl_wrap01(gr->frm_ph);
    float df = gr->f1 - gr->f0;
    float ratio = gr->f1 / (gr->f0 > 1e-5f ? gr->f0 : 1e-5f);
    float log2_r = flm_log2f(ratio > 1e-3f ? ratio : 1e-3f);

    slot_map[m]  = (uint8_t)slot;
    traj_a[m]    = gr->traj;
    win_a[m]     = gr->win;
    k_off[m]     = (float)slot * 0.0625f;
    ph_a[m]      = ph0;
    frm_a[m]     = fp0;
    f0_a[m]      = gr->f0;
    df_a[m]      = df;
    t_a[m]       = gr->t;
    dt_a[m]      = gr->dt;
    pan_l_a[m]   = gr->pan_l;
    pan_r_a[m]   = gr->pan_r;
    amp_a[m]     = gr->amp;
    exp_cur_a[m] = gr->f0 * flm_exp2f(gr->t * log2_r);
    exp_mul_a[m] = flm_exp2f(gr->dt * log2_r);
    frz_dt_a[m]  = flm_clampf(gr->f0 + df * gr->t, 0.00018f, 0.43f);
}

static inline void fl_glisson_render_f32(fl_glisson_vst_t *vs, const int16_t p[8], float fs,
                                         float base_dt, float shape_mod, float cut_mod,
                                         uint8_t is_mono, float amp0, float amp1, float vfs_norm,
                                         float *out_l, float *out_r, uint32_t n)
{
    if (!out_l || !out_r || n == 0u) return;
    fl_audio_ftz_state_t ftz = fl_audio_ftz_enter();
    float inv_fs = 1.0f / fs;

    float dens_tgt   = flm_clampf((float)flm_clampi(p[0], 0, 127) * (1.0f / 127.0f) + shape_mod * 0.35f, 0.0f, 1.0f);
    float gm_norm    = (float)flm_clampi(p[1], 0, 127) * (1.0f / 127.0f);
    float grain_ms   = 14.0f + 220.0f * gm_norm * flm_sqrtf(gm_norm + 0.001f);
    float glide_tgt  = flm_clampf((float)flm_clampi(p[2], -64, 63) * (24.0f / 63.0f), -24.0f, 24.0f);
    float brt_mod    = flm_clampf(0.85f + cut_mod * 0.45f, 0.50f, 1.35f);
    float spread_tgt = flm_clampf((float)flm_clampi(p[3], 0, 127) * (1.0f / 127.0f), 0.0f, 1.0f);
    uint32_t timbre  = (uint32_t)flm_clampi(p[4], 0, (int32_t)FL_GLISSON_TIMBRE_N - 1);
    uint32_t dir_mode = (uint32_t)flm_clampi(p[5], 0, (int32_t)FL_GLISSON_DIR_N - 1);
    float freeze01   = (float)flm_clampi(p[6], 0, 127) * (1.0f / 127.0f);
    float stereo_tgt = is_mono ? 0.0f : ((float)flm_clampi(p[7], 0, 127) * (1.0f / 127.0f));
    const int frozen = (freeze01 >= 0.50f);

    float dt_cl = flm_clampf(base_dt, 0.00025f, 0.40f);
    float g_sm = fl_tpt_smooth_G(65.0f, fs);
    float d_amp = (amp1 - amp0) / (float)n;
    float vfs_scale = vfs_norm * 0.235f;

    float dc_xl = vs->dc_xl, dc_yl = vs->dc_yl;
    float dc_xr = vs->dc_xr, dc_yr = vs->dc_yr;
    float rms_env = vs->rms_env;
    float spawn_acc = vs->spawn_acc;
    float freeze_drift = vs->freeze_drift;
    float amp_cur = amp0;

    /* Compact active grains into 16-byte-aligned SoA scratch arrays */
    uint8_t slot_map[FL_GLISSON_GRAINS];
    uint8_t traj_a[FL_GLISSON_GRAINS];
    uint8_t win_a[FL_GLISSON_GRAINS];
    FL_ALIGN16 float k_off[FL_GLISSON_GRAINS];
    FL_ALIGN16 float ph_a[FL_GLISSON_GRAINS];
    FL_ALIGN16 float frm_a[FL_GLISSON_GRAINS];
    FL_ALIGN16 float f0_a[FL_GLISSON_GRAINS];
    FL_ALIGN16 float df_a[FL_GLISSON_GRAINS];
    FL_ALIGN16 float t_a[FL_GLISSON_GRAINS];
    FL_ALIGN16 float dt_a[FL_GLISSON_GRAINS];
    FL_ALIGN16 float pan_l_a[FL_GLISSON_GRAINS];
    FL_ALIGN16 float pan_r_a[FL_GLISSON_GRAINS];
    FL_ALIGN16 float amp_a[FL_GLISSON_GRAINS];
    FL_ALIGN16 float exp_cur_a[FL_GLISSON_GRAINS];
    FL_ALIGN16 float exp_mul_a[FL_GLISSON_GRAINS];
    FL_ALIGN16 float frz_dt_a[FL_GLISSON_GRAINS];

    uint32_t n_act = 0u;
    for (uint32_t k = 0u; k < FL_GLISSON_GRAINS; k++) {
        if (!vs->g[k].active) continue;
        fl_gl_soa_load(n_act, k, &vs->g[k], slot_map, traj_a, win_a,
                       k_off, ph_a, frm_a, f0_a, df_a, t_a, dt_a,
                       pan_l_a, pan_r_a, amp_a, exp_cur_a, exp_mul_a, frz_dt_a);
        n_act++;
    }

    const fl_f32x4_t v_zero  = fl_vsplat4(0.0f);
    const fl_f32x4_t v_one   = fl_vsplat4(1.0f);
    const fl_f32x4_t v_half  = fl_vsplat4(0.5f);
    const fl_f32x4_t v_dt_lo = fl_vsplat4(0.00018f);
    const fl_f32x4_t v_dt_hi = fl_vsplat4(0.43f);
    const fl_f32x4_t v_frz_min = fl_vsplat4(0.72f);
    const fl_f32x4_t v_frz_b = fl_vsplat4(0.32f + 0.36f * 0.5f);
    const fl_f32x4_t v_frz_a = fl_vsplat4(0.36f * 0.5f);

    for (uint32_t i = 0u; i < n; i++) {
        float dens_cur   = fl_tpt_smooth_step(&vs->sm_dens,   dens_tgt,   g_sm);
        float glide_cur  = fl_tpt_smooth_step(&vs->sm_glide,  glide_tgt,  g_sm);
        float spread_cur = fl_tpt_smooth_step(&vs->sm_spread, spread_tgt, g_sm);
        float stereo_cur = fl_tpt_smooth_step(&vs->sm_stereo, stereo_tgt, g_sm);

        if (!frozen) {
            float spawn_hz = 8.0f + 107.0f * dens_cur * dens_cur;
            spawn_acc += spawn_hz * inv_fs;
            if (spawn_acc >= 1.0f) {
                spawn_acc -= 1.0f;
                if (spawn_acc > 1.0f) spawn_acc = 0.0f;
                uint32_t sp_idx = fl_glisson_spawn_grain_idx(vs, fs, dt_cl, grain_ms, glide_cur,
                                                             spread_cur, dir_mode, timbre,
                                                             stereo_cur, 0.0f);
                uint32_t dst = n_act;
                for (uint32_t m = 0u; m < n_act; m++) {
                    if (slot_map[m] == (uint8_t)sp_idx) { dst = m; break; }
                }
                if (dst == n_act && n_act < FL_GLISSON_GRAINS) {
                    n_act++;
                }
                if (dst < FL_GLISSON_GRAINS) {
                    fl_gl_soa_load(dst, sp_idx, &vs->g[sp_idx], slot_map, traj_a, win_a,
                                   k_off, ph_a, frm_a, f0_a, df_a, t_a, dt_a,
                                   pan_l_a, pan_r_a, amp_a, exp_cur_a, exp_mul_a, frz_dt_a);
                }
            }
        } else {
            freeze_drift += 0.35f * inv_fs;
            if (freeze_drift >= 1.0f) freeze_drift -= 1.0f;
        }

        fl_f32x4_t v_sum_l = v_zero, v_sum_r = v_zero, v_act_w = v_zero;
        float sum_l_s = 0.0f, sum_r_s = 0.0f, act_w_s = 0.0f;
        uint32_t dead_mask = 0u;
        uint32_t m = 0u;

        if (frozen) {
            const fl_f32x4_t v_fdrift = fl_vsplat4(freeze_drift);
            for (; m + 4u <= n_act; m += 4u) {
                fl_f32x4_t v_thold = fl_vfma4(v_frz_a,
                                              fl_vsin_turns4(fl_vadd4(v_fdrift, fl_vload4(&k_off[m]))),
                                              v_frz_b);
                uint8_t w0 = win_a[m], w1 = win_a[m + 1u], w2 = win_a[m + 2u], w3 = win_a[m + 3u];
                fl_f32x4_t v_env;
                if (w0 == w1 && w1 == w2 && w2 == w3) {
                    v_env = fl_vmax4(fl_gl_window4_same(v_thold, w0), v_frz_min);
                } else {
                    FL_ALIGN16 float th_arr[4], env_arr[4];
                    fl_vstore4(th_arr, v_thold);
                    env_arr[0] = flm_maxf(fl_gl_window(th_arr[0], w0), 0.72f);
                    env_arr[1] = flm_maxf(fl_gl_window(th_arr[1], w1), 0.72f);
                    env_arr[2] = flm_maxf(fl_gl_window(th_arr[2], w2), 0.72f);
                    env_arr[3] = flm_maxf(fl_gl_window(th_arr[3], w3), 0.72f);
                    v_env = fl_vload4(env_arr);
                }

                fl_f32x4_t v_dti = fl_vload4(&frz_dt_a[m]);
                fl_f32x4_t v_ph = fl_vadd4(fl_vload4(&ph_a[m]), v_dti);
                v_ph = fl_vselect_gt4(v_one, v_ph, v_ph, fl_vsub4(v_ph, v_one));
                fl_f32x4_t v_fp = fl_vadd4(fl_vload4(&frm_a[m]), v_dti);
                v_fp = fl_vselect_gt4(v_one, v_fp, v_fp, fl_vsub4(v_fp, v_one));
                fl_vstore4(&ph_a[m], v_ph);
                fl_vstore4(&frm_a[m], v_fp);

                fl_f32x4_t v_osc = fl_gl_grain_osc4(v_ph, v_fp, v_dti, &frz_dt_a[m], (uint8_t)timbre);
                fl_f32x4_t v_sig = fl_vmul4(fl_vmul4(v_osc, v_env), fl_vload4(&amp_a[m]));
                v_sum_l = fl_vfma4(v_sig, fl_vload4(&pan_l_a[m]), v_sum_l);
                v_sum_r = fl_vfma4(v_sig, fl_vload4(&pan_r_a[m]), v_sum_r);
                v_act_w = fl_vfma4(v_env, v_env, v_act_w);
            }
            for (; m < n_act; m++) {
                float t_hold = 0.32f + 0.36f * (0.5f + 0.5f * fl_gl_sin_turns_f32(freeze_drift + k_off[m]));
                float env = flm_maxf(fl_gl_window(t_hold, win_a[m]), 0.72f);
                float dt_inst = frz_dt_a[m];
                float ph = fl_gl_wrap01_fast(ph_a[m] + dt_inst);
                float fp = fl_gl_wrap01_fast(frm_a[m] + dt_inst);
                ph_a[m] = ph;
                frm_a[m] = fp;
                float sig = fl_gl_grain_osc(ph, fp, dt_inst, (uint8_t)timbre) * env * amp_a[m];
                sum_l_s += sig * pan_l_a[m];
                sum_r_s += sig * pan_r_a[m];
                act_w_s += env * env;
            }
        } else {
            for (; m + 4u <= n_act; m += 4u) {
                fl_f32x4_t v_t = fl_vload4(&t_a[m]);
                uint8_t w0 = win_a[m], w1 = win_a[m + 1u], w2 = win_a[m + 2u], w3 = win_a[m + 3u];
                fl_f32x4_t v_env;
                if (w0 == w1 && w1 == w2 && w2 == w3) {
                    v_env = fl_gl_window4_same(v_t, w0);
                } else {
                    FL_ALIGN16 float env_arr[4];
                    env_arr[0] = fl_gl_window(t_a[m],      w0);
                    env_arr[1] = fl_gl_window(t_a[m + 1u], w1);
                    env_arr[2] = fl_gl_window(t_a[m + 2u], w2);
                    env_arr[3] = fl_gl_window(t_a[m + 3u], w3);
                    v_env = fl_vload4(env_arr);
                }

                uint8_t tr0 = traj_a[m], tr1 = traj_a[m + 1u], tr2 = traj_a[m + 2u], tr3 = traj_a[m + 3u];
                fl_f32x4_t v_dti;
                if (tr0 == tr1 && tr1 == tr2 && tr2 == tr3) {
                    if (tr0 == FL_GL_TRAJ_EXP) {
                        v_dti = fl_vload4(&exp_cur_a[m]);
                        fl_vstore4(&exp_cur_a[m], fl_vmul4(v_dti, fl_vload4(&exp_mul_a[m])));
                    } else if (tr0 == FL_GL_TRAJ_LIN) {
                        v_dti = fl_vfma4(fl_vload4(&df_a[m]), v_t, fl_vload4(&f0_a[m]));
                    } else if (tr0 == FL_GL_TRAJ_PARA_UP) {
                        v_dti = fl_vfma4(fl_vload4(&df_a[m]), fl_vmul4(v_t, v_t), fl_vload4(&f0_a[m]));
                    } else {
                        fl_f32x4_t v_r = fl_vsub4(v_one, v_t);
                        v_dti = fl_vfma4(fl_vload4(&df_a[m]),
                                         fl_vfma4(fl_vsplat4(-1.0f), fl_vmul4(v_r, v_r), v_one),
                                         fl_vload4(&f0_a[m]));
                    }
                } else {
                    FL_ALIGN16 float dti_arr[4];
                    for (uint32_t j = 0u; j < 4u; j++) {
                        uint32_t q = m + j;
                        uint8_t tr = traj_a[q];
                        float tc = t_a[q];
                        if (tr == FL_GL_TRAJ_EXP) {
                            dti_arr[j] = exp_cur_a[q];
                            exp_cur_a[q] *= exp_mul_a[q];
                        } else if (tr == FL_GL_TRAJ_LIN) {
                            dti_arr[j] = f0_a[q] + df_a[q] * tc;
                        } else if (tr == FL_GL_TRAJ_PARA_UP) {
                            dti_arr[j] = f0_a[q] + df_a[q] * (tc * tc);
                        } else {
                            float r = 1.0f - tc;
                            dti_arr[j] = f0_a[q] + df_a[q] * (1.0f - r * r);
                        }
                    }
                    v_dti = fl_vload4(dti_arr);
                }

                fl_f32x4_t v_tn = fl_vadd4(v_t, fl_vload4(&dt_a[m]));
                fl_vstore4(&t_a[m], v_tn);
                if (t_a[m] >= 1.0f)      dead_mask |= 1u << m;
                if (t_a[m + 1u] >= 1.0f) dead_mask |= 1u << (m + 1u);
                if (t_a[m + 2u] >= 1.0f) dead_mask |= 1u << (m + 2u);
                if (t_a[m + 3u] >= 1.0f) dead_mask |= 1u << (m + 3u);

                v_dti = fl_vclamp4(v_dti, v_dt_lo, v_dt_hi);
                FL_ALIGN16 float dt_arr[4];
                if (timbre != FL_GL_TMB_SINE) {
                    fl_vstore4(dt_arr, v_dti);
                }
                fl_f32x4_t v_ph = fl_vadd4(fl_vload4(&ph_a[m]), v_dti);
                v_ph = fl_vselect_gt4(v_one, v_ph, v_ph, fl_vsub4(v_ph, v_one));
                fl_f32x4_t v_fp = fl_vadd4(fl_vload4(&frm_a[m]), v_dti);
                v_fp = fl_vselect_gt4(v_one, v_fp, v_fp, fl_vsub4(v_fp, v_one));
                fl_vstore4(&ph_a[m], v_ph);
                fl_vstore4(&frm_a[m], v_fp);

                fl_f32x4_t v_osc = fl_gl_grain_osc4(v_ph, v_fp, v_dti, dt_arr, (uint8_t)timbre);
                fl_f32x4_t v_sig = fl_vmul4(fl_vmul4(v_osc, v_env), fl_vload4(&amp_a[m]));
                v_sum_l = fl_vfma4(v_sig, fl_vload4(&pan_l_a[m]), v_sum_l);
                v_sum_r = fl_vfma4(v_sig, fl_vload4(&pan_r_a[m]), v_sum_r);
                v_act_w = fl_vfma4(v_env, v_env, v_act_w);
            }
            for (; m < n_act; m++) {
                float t_cur = t_a[m];
                float env = fl_gl_window(t_cur, win_a[m]);
                float dt_inst;
                uint8_t tr = traj_a[m];
                if (tr == FL_GL_TRAJ_EXP) {
                    dt_inst = exp_cur_a[m];
                    exp_cur_a[m] *= exp_mul_a[m];
                } else if (tr == FL_GL_TRAJ_LIN) {
                    dt_inst = f0_a[m] + df_a[m] * t_cur;
                } else if (tr == FL_GL_TRAJ_PARA_UP) {
                    dt_inst = f0_a[m] + df_a[m] * (t_cur * t_cur);
                } else {
                    float r = 1.0f - t_cur;
                    dt_inst = f0_a[m] + df_a[m] * (1.0f - r * r);
                }
                float t_next = t_cur + dt_a[m];
                t_a[m] = t_next;
                if (t_next >= 1.0f) dead_mask |= 1u << m;

                dt_inst = flm_clampf(dt_inst, 0.00018f, 0.43f);
                float ph = fl_gl_wrap01_fast(ph_a[m] + dt_inst);
                float fp = fl_gl_wrap01_fast(frm_a[m] + dt_inst);
                ph_a[m] = ph;
                frm_a[m] = fp;
                float sig = fl_gl_grain_osc(ph, fp, dt_inst, (uint8_t)timbre) * env * amp_a[m];
                sum_l_s += sig * pan_l_a[m];
                sum_r_s += sig * pan_r_a[m];
                act_w_s += env * env;
            }
        }

        if (dead_mask != 0u) {
            /* Write back finished grains and compact SoA list */
            uint32_t w = 0u;
            for (uint32_t q = 0u; q < n_act; q++) {
                if ((dead_mask >> q) & 1u) {
                    uint32_t sl = slot_map[q];
                    vs->g[sl].ph = ph_a[q];
                    vs->g[sl].frm_ph = frm_a[q];
                    vs->g[sl].t = t_a[q];
                    vs->g[sl].active = 0u;
                } else {
                    if (w != q) {
                        slot_map[w]  = slot_map[q];
                        traj_a[w]    = traj_a[q];
                        win_a[w]     = win_a[q];
                        k_off[w]     = k_off[q];
                        ph_a[w]      = ph_a[q];
                        frm_a[w]     = frm_a[q];
                        f0_a[w]      = f0_a[q];
                        df_a[w]      = df_a[q];
                        t_a[w]       = t_a[q];
                        dt_a[w]      = dt_a[q];
                        pan_l_a[w]   = pan_l_a[q];
                        pan_r_a[w]   = pan_r_a[q];
                        amp_a[w]     = amp_a[q];
                        exp_cur_a[w] = exp_cur_a[q];
                        exp_mul_a[w] = exp_mul_a[q];
                        frz_dt_a[w]  = frz_dt_a[q];
                    }
                    w++;
                }
            }
            n_act = w;
        }

        float sum_l = sum_l_s + fl_vhsum4(v_sum_l);
        float sum_r = sum_r_s + fl_vhsum4(v_sum_r);
        float active_w = act_w_s + fl_vhsum4(v_act_w);
        (void)v_half;

        float norm_ov = flm_rsqrtf(active_w > 0.35f ? (active_w + 0.40f) : 0.75f);
        float raw_l = sum_l * norm_ov;
        float raw_r = sum_r * norm_ov;

        float sq_cur = 0.5f * (raw_l * raw_l + raw_r * raw_r);
        rms_env += 0.00085f * (sq_cur - rms_env);
        float rms_cur = flm_sqrtf(rms_env > 1e-6f ? rms_env : 1e-6f);
        float agc_g = flm_clampf(0.58f / (0.08f + rms_cur), 0.75f, 2.25f) * brt_mod;

        float in_l = raw_l * agc_g;
        float in_r = raw_r * agc_g;
        float dcl = in_l - dc_xl + 0.9965f * dc_yl; dc_xl = in_l; dc_yl = dcl;
        float dcr = in_r - dc_xr + 0.9965f * dc_yr; dc_xr = in_r; dc_yr = dcr;

        float sat_l = flm_tanh_adaa1(dcl * 1.45f, &vs->adaa_l_x1, &vs->adaa_l_F1);
        float sat_r = flm_tanh_adaa1(dcr * 1.45f, &vs->adaa_r_x1, &vs->adaa_r_F1);

        float g_voice = amp_cur * vfs_scale;
        amp_cur += d_amp;
        out_l[i] += flm_clampf(sat_l * g_voice, -0.50f, 0.50f);
        out_r[i] += flm_clampf(sat_r * g_voice, -0.50f, 0.50f);
    }

    /* Write back all still-active grains */
    for (uint32_t m = 0u; m < n_act; m++) {
        uint32_t sl = slot_map[m];
        vs->g[sl].ph = ph_a[m];
        vs->g[sl].frm_ph = frm_a[m];
        vs->g[sl].t = t_a[m];
    }
    vs->spawn_acc = spawn_acc;
    vs->freeze_drift = freeze_drift;
    vs->rms_env = fl_gl_flushf(rms_env);
    vs->dc_xl = fl_gl_flushf(dc_xl); vs->dc_yl = fl_gl_flushf(dc_yl);
    vs->dc_xr = fl_gl_flushf(dc_xr); vs->dc_yr = fl_gl_flushf(dc_yr);
    fl_audio_ftz_leave(ftz);
}

#ifdef __cplusplus
}
#endif

#endif /* FL_ORIG_GLISSON_KERNEL_H */
