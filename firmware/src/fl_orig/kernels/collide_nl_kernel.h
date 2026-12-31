/* SPDX-License-Identifier: MPL-2.0 OR GPL-3.0-only */
/* FL-Provenance: ORIGINAL_SOLO_AUTHORED */
/* Pure C11 multi-instance #86 COLLIDE-NL: Bilbao Nonlinear Collision & Cubic Duffing Spring.
 * Zero globals, zero heap, zero dependency on core.h / dsp_float.h / ul_dsp_compat.h. */
#ifndef FL_ORIG_COLLIDE_NL_KERNEL_H
#define FL_ORIG_COLLIDE_NL_KERNEL_H

#include "../fl_orig_dsp.h"
#include "../fl_orig_wdf.h"

#ifdef __cplusplus
extern "C" {
#endif

#define FL_COLLIDE_BODY_A 6u
#define FL_COLLIDE_BODY_B 4u
#define FL_COLLIDE_TOPOS  7u

enum {
    FL_COLLIDE_TOPO_PLT_BAR = 0,
    FL_COLLIDE_TOPO_TWN_PLT,
    FL_COLLIDE_TOPO_RAT_STR,
    FL_COLLIDE_TOPO_ABY_HUL,
    FL_COLLIDE_TOPO_TEC_BEM,
    FL_COLLIDE_TOPO_CHN_SPR,
    FL_COLLIDE_TOPO_STK_SLP
};

typedef struct {
    float ratioA[FL_COLLIDE_BODY_A];
    float ratioB[FL_COLLIDE_BODY_B];
    float wA[FL_COLLIDE_BODY_A];
    float wB[FL_COLLIDE_BODY_B];
    float ampA[FL_COLLIDE_BODY_A];
    float ampB[FL_COLLIDE_BODY_B];
    float damp_scale;
    float gap_scale;
    float stiff_stretch;
} fl_collide_topo_spec_t;

static const fl_collide_topo_spec_t FL_COLLIDE_TOPO[FL_COLLIDE_TOPOS] = {
    { { 1.000f, 2.000f, 2.980f, 3.990f, 5.400f, 6.920f }, { 1.000f, 1.580f, 2.410f, 3.350f },
      { 0.620f, 0.450f, 0.380f, 0.320f, 0.280f, 0.280f }, { 0.600f, 0.520f, 0.440f, 0.410f },
      { 0.920f, 0.440f, 0.280f, 0.190f, 0.130f, 0.090f }, { 0.340f, 0.240f, 0.170f, 0.120f },
      1.05f, 1.00f, 0.018f },
    { { 1.000f, 1.485f, 2.010f, 2.740f, 3.520f, 4.410f }, { 1.030f, 1.620f, 2.280f, 3.190f },
      { 0.560f, -0.460f, 0.410f, -0.350f, 0.300f, -0.300f }, { 0.580f, -0.510f, 0.450f, -0.440f },
      { 0.860f, 0.480f, 0.350f, 0.250f, 0.180f, 0.130f }, { 0.420f, 0.300f, 0.220f, 0.160f },
      1.25f, 0.92f, 0.032f },
    { { 1.000f, 2.004f, 3.012f, 4.028f, 5.055f, 6.090f }, { 1.850f, 3.140f, 4.720f, 6.650f },
      { 0.640f, 0.470f, 0.380f, 0.310f, 0.250f, 0.250f }, { 0.560f, 0.520f, 0.460f, 0.440f },
      { 0.900f, 0.460f, 0.310f, 0.220f, 0.160f, 0.120f }, { 0.360f, 0.280f, 0.220f, 0.180f },
      0.92f, 0.78f, 0.012f },
    { { 1.000f, 1.333f, 1.880f, 2.570f, 3.410f, 4.680f }, { 0.500f, 0.750f, 1.240f, 1.920f },
      { 0.650f, 0.450f, 0.360f, 0.300f, 0.270f, 0.270f }, { 0.660f, 0.500f, 0.410f, 0.380f },
      { 0.760f, 0.420f, 0.290f, 0.200f, 0.150f, 0.100f }, { 0.300f, 0.220f, 0.160f, 0.110f },
      1.40f, 0.88f, 0.026f },
    { { 1.000f, 2.265f, 3.890f, 5.740f, 7.820f, 10.15f }, { 0.707f, 1.414f, 2.310f, 3.450f },
      { 0.580f, -0.450f, 0.400f, -0.340f, 0.300f, -0.290f }, { 0.620f, -0.500f, 0.440f, -0.400f },
      { 0.960f, 0.520f, 0.360f, 0.250f, 0.180f, 0.120f }, { 0.440f, 0.310f, 0.230f, 0.160f },
      1.32f, 0.95f, 0.045f },
    { { 1.000f, 1.710f, 2.630f, 3.790f, 5.180f, 6.840f }, { 0.880f, 1.540f, 2.470f, 3.620f },
      { 0.550f, 0.480f, 0.420f, 0.360f, 0.290f, 0.270f }, { 0.570f, 0.510f, 0.460f, 0.440f },
      { 0.920f, 0.520f, 0.370f, 0.270f, 0.200f, 0.140f }, { 0.440f, 0.340f, 0.250f, 0.180f },
      1.15f, 0.84f, 0.028f },
    { { 1.000f, 1.890f, 2.756f, 4.120f, 5.404f, 7.620f }, { 0.620f, 1.380f, 2.210f, 3.490f },
      { 0.620f, -0.470f, 0.420f, -0.350f, 0.300f, -0.260f }, { 0.600f, -0.490f, 0.430f, -0.380f },
      { 0.940f, 0.560f, 0.420f, 0.280f, 0.190f, 0.130f }, { 0.460f, 0.340f, 0.240f, 0.160f },
      0.88f, 0.72f, 0.038f }
};

typedef struct {
    float           uA[FL_COLLIDE_BODY_A];
    float           vA[FL_COLLIDE_BODY_A];
    float           uB[FL_COLLIDE_BODY_B];
    float           vB[FL_COLLIDE_BODY_B];
    float           psi;
    float           psi_self;
    float           exc_phase;
    float           exc_inc;
    float           exc_amp;
    float           bow_ph;
    float           lugre_z;
    float           lugre_ph;
    float           vel01;
    float           dt;
    float           dc_xl, dc_yl;
    float           dc_xr, dc_yr;
    float           n_lp;
    float           adaa_l_x1, adaa_l_F1;
    float           adaa_r_x1, adaa_r_F1;
    float           fade_l, fade_r;
    float           last_l, last_r;
    float           poly_gain_prev;
    float           bow_env;
    float           stks_env;
    fl_tpt_smooth_t sm_mass;
    fl_tpt_smooth_t sm_stiff;
    fl_tpt_smooth_t sm_nl;
    fl_tpt_smooth_t sm_col;
    fl_tpt_smooth_t sm_damp;
    fl_tpt_smooth_t sm_sc;
    fl_tpt_smooth_t sm_wid;
    uint32_t        rng;
    uint16_t        fade_rem;
    uint8_t         inited;
    uint8_t         rsv;
} fl_collide_nl_vst_t;

static inline float fl_cnl_flushf(float x)
{
    if (!(x >= -32.0f && x <= 32.0f)) return 0.0f;
    return flm_flush(x);
}

static inline float fl_cnl_sin_turns(float ph)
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

static inline float fl_cnl_fast_expf(float x)
{
    if (x < -87.3f) return 0.0f;
    if (x > 88.7f) x = 88.7f;
    const float log2e = 1.44269504088896f;
    float n = flm_floorf(x * log2e + 0.5f);
    float red = (x - n * 0.693145752f) - n * 1.42860677e-6f;
    float y = n + red * log2e;
    if (y < -126.0f) return 0.0f;
    if (y > 127.0f) y = 127.0f;
    float fl = flm_floorf(y + 0.5f);
    float f = y - fl;
    float p = 1.534580891e-04f;
    p = p * f + 1.339993158e-03f;
    p = p * f + 9.618488972e-03f;
    p = p * f + 5.550328776e-02f;
    p = p * f + 2.402264689e-01f;
    p = p * f + 6.931472057e-01f;
    p = p * f + 1.0f;
    uint32_t bits;
    memcpy(&bits, &p, sizeof(bits));
    bits += (uint32_t)((int32_t)fl) << 23;
    memcpy(&p, &bits, sizeof(p));
    return p;
}

static inline float fl_cnl_fast_tanhf(float x)
{
    if (x >= 4.5f) return 1.0f;
    if (x <= -4.5f) return -1.0f;
    float x2 = x * x;
    float num = x * (945.0f + x2 * (105.0f + x2));
    float den = 945.0f + x2 * (420.0f + 15.0f * x2);
    return flm_clampf(num / den, -1.0f, 1.0f);
}

static inline double fl_cnl_tanh_F1_d(double x)
{
    double ax = x < 0.0 ? -x : x;
    if (ax < 0.05) {
        double x2 = x * x;
        return x2 * (0.5 + x2 * (-1.0 / 12.0 + x2 * (1.0 / 45.0)));
    }
    if (ax > 18.0) return ax - 0.6931471805599453;
    return ax + log1p(exp(-2.0 * ax)) - 0.6931471805599453;
}

static inline fl_f32x4_t fl_cnl_ln_cosh4(fl_f32x4_t x)
{
    const fl_f32x4_t ln2 = fl_vsplat4(0.6931471805599453f);
    const fl_f32x4_t two = fl_vsplat4(2.0f);
    const fl_f32x4_t one = fl_vsplat4(1.0f);
    fl_f32x4_t ax = fl_vabs4(x);
    fl_f32x4_t e  = fl_vexp_4(fl_vmul4(fl_vsplat4(-2.0f), ax));
    fl_f32x4_t u  = fl_vdiv4(e, fl_vadd4(e, two));
    fl_f32x4_t u2 = fl_vmul4(u, u);
    fl_f32x4_t p  = fl_vsplat4(1.0f / 9.0f);
    p = fl_vfma4(p, u2, fl_vsplat4(1.0f / 7.0f));
    p = fl_vfma4(p, u2, fl_vsplat4(1.0f / 5.0f));
    p = fl_vfma4(p, u2, fl_vsplat4(1.0f / 3.0f));
    p = fl_vfma4(p, u2, one);
    fl_f32x4_t lp = fl_vmul4(fl_vadd4(u, u), p);
    return fl_vsub4(fl_vadd4(ax, lp), ln2);
}

static inline void fl_cnl_tanh_adaa1_pair(float xl, float xr,
                                          float *lx1, float *lF1,
                                          float *rx1, float *rF1,
                                          float *yl, float *yr)
{
    FL_ALIGN16 float xin[4]  = { xl, xr, 0.0f, 0.0f };
    FL_ALIGN16 float x1[4]   = { *lx1, *rx1, 0.0f, 0.0f };
    FL_ALIGN16 float f1p[4]  = { *lF1, *rF1, 0.0f, 0.0f };
    FL_ALIGN16 float f1o[4], yo[4];
    fl_f32x4_t v_x   = fl_vload4(xin);
    fl_f32x4_t v_x1  = fl_vload4(x1);
    fl_f32x4_t v_f1p = fl_vload4(f1p);
    fl_f32x4_t v_fx  = fl_cnl_ln_cosh4(v_x);
    fl_f32x4_t v_dx  = fl_vsub4(v_x, v_x1);
    fl_f32x4_t v_adx = fl_vabs4(v_dx);
    fl_f32x4_t v_mid = fl_vmul4(fl_vadd4(v_x, v_x1), fl_vsplat4(0.5f));
    fl_f32x4_t v_fb  = fl_vfast_tanh4(v_mid);
    fl_f32x4_t v_saf = fl_vselect_gt4(v_adx, fl_vsplat4(1e-2f), v_dx, fl_vsplat4(1.0f));
    fl_f32x4_t v_quo = fl_vdiv4(fl_vsub4(v_fx, v_f1p), v_saf);
    fl_f32x4_t v_y   = fl_vselect_gt4(v_adx, fl_vsplat4(1e-2f), v_quo, v_fb);
    fl_vstore4(f1o, v_fx);
    fl_vstore4(yo, v_y);
    *lx1 = xl; *lF1 = f1o[0]; *yl = yo[0];
    *rx1 = xr; *rF1 = f1o[1]; *yr = yo[1];
}

static inline float fl_cnl_rand_bi(uint32_t *rng)
{
    uint32_t s = *rng;
    if (s == 0u) s = 0x434F4C4Cu;
    s ^= s << 13;
    s ^= s >> 17;
    s ^= s << 5;
    *rng = s;
    return ((float)(int32_t)(s >> 8) * (1.0f / 8388608.0f)) - 1.0f;
}

static inline void fl_cnl_note_on(fl_collide_nl_vst_t *vs, const int16_t p[8],
                                  float dt_v, uint8_t vel, int16_t atk_p, uint32_t init_seed,
                                  int do_fade)
{
    float prev_l = vs->inited ? vs->last_l : 0.0f;
    float prev_r = vs->inited ? vs->last_r : 0.0f;
    float prev_poly = vs->inited ? vs->poly_gain_prev : 1.0f;
    uint32_t seed = vs->inited ? vs->rng : init_seed;

    memset(vs, 0, sizeof(*vs));
    vs->inited = 1u;
    vs->rng = seed ? seed : 0x434F4C4Cu;
    vs->poly_gain_prev = (prev_poly > 0.0f) ? prev_poly : 1.0f;

    if (do_fade && (flm_fabsf(prev_l) > 1e-5f || flm_fabsf(prev_r) > 1e-5f)) {
        vs->fade_l = prev_l;
        vs->fade_r = prev_r;
        vs->fade_rem = 128u;
    }

    fl_tpt_smooth_snap(&vs->sm_mass,  (float)flm_clampi(p[1], 0, 127) * (1.0f / 127.0f));
    fl_tpt_smooth_snap(&vs->sm_stiff, (float)flm_clampi(p[2], 0, 127) * (1.0f / 127.0f));
    fl_tpt_smooth_snap(&vs->sm_nl,    (float)flm_clampi(p[3], 0, 127) * (1.0f / 127.0f));
    fl_tpt_smooth_snap(&vs->sm_col,   (float)flm_clampi(p[4], 0, 127) * (1.0f / 127.0f));
    fl_tpt_smooth_snap(&vs->sm_damp,  (float)flm_clampi(p[5], 0, 127) * (1.0f / 127.0f));
    fl_tpt_smooth_snap(&vs->sm_sc,    (float)flm_clampi(p[6], 0, 127) * (1.0f / 127.0f));
    fl_tpt_smooth_snap(&vs->sm_wid,   (float)flm_clampi(p[7], 0, 127) * (1.0f / 127.0f));

    vs->dt = flm_clampf(dt_v, 1e-5f, 0.38f);
    vs->vel01 = flm_clampf((float)vel * (1.0f / 127.0f), 0.14f, 1.0f);
    vs->bow_ph = (float)(init_seed & 3u) * 0.25f;
    vs->lugre_z = 0.0f;
    vs->lugre_ph = 0.0f;

    float stiff01 = (float)flm_clampi(p[2], 0, 127) * (1.0f / 127.0f);
    float atk_extra = (atk_p > 18) ? (float)(atk_p - 18) * 0.35f : 0.0f;
    float pulse_len = flm_clampf(30.0f - 12.0f * (0.5f * vs->vel01 + 0.5f * stiff01) + atk_extra, 18.0f, 88.0f);
    vs->exc_phase = 0.0f;
    vs->exc_inc   = 1.0f / pulse_len;

    float w0 = 2.0f * flm_sinf(FLM_PI * flm_clampf(vs->dt, 0.0005f, 0.34f));
    float disp_scale = flm_sqrtf(flm_clampf(vs->dt / 0.004f, 0.50f, 1.0f));
    float disp_tgt = 0.40f * (0.58f + 0.42f * vs->vel01) * disp_scale;
    if (atk_p > 24) disp_tgt /= (1.0f + 0.006f * (float)(atk_p - 24));
    vs->exc_amp = (disp_tgt * w0) / (0.5f * pulse_len);
}

static inline void fl_cnl_render_f32(
    fl_collide_nl_vst_t *vs, const int16_t p[8], float fs, uint32_t voice_idx,
    float dt_v, float cut_mod, float shp_mod, float sus01, float dec01, uint8_t is_mono, uint8_t gate,
    float amp0, float amp1, uint32_t n_act, float voice_fs_scale,
    const float *sc_buf, float *out_l, float *out_r, uint32_t n)
{
    if (!vs || !out_l || !out_r || n == 0u) return;

    float inv_fs = 1.0f / fs;
    uint32_t topo_idx = (uint32_t)flm_clampi(p[0], 0, (int32_t)FL_COLLIDE_TOPOS - 1);
    const fl_collide_topo_spec_t *topo = &FL_COLLIDE_TOPO[topo_idx];

    float mass_tgt  = flm_clampf((float)flm_clampi(p[1], 0, 127) * (1.0f / 127.0f), 0.0f, 1.0f);
    float stiff_tgt = flm_clampf((float)flm_clampi(p[2], 0, 127) * (1.0f / 127.0f) + shp_mod, 0.0f, 1.0f);
    float nl_tgt    = flm_clampf((float)flm_clampi(p[3], 0, 127) * (1.0f / 127.0f) + cut_mod, 0.0f, 1.0f);
    float col_tgt   = flm_clampf((float)flm_clampi(p[4], 0, 127) * (1.0f / 127.0f), 0.0f, 1.0f);
    float damp_tgt  = flm_clampf((float)flm_clampi(p[5], 0, 127) * (1.0f / 127.0f), 0.0f, 1.0f);
    float sc_tgt    = flm_clampf((float)flm_clampi(p[6], 0, 127) * (1.0f / 127.0f), 0.0f, 1.0f);
    float wid_tgt   = is_mono ? 0.0f : flm_clampf((float)flm_clampi(p[7], 0, 127) * (1.0f / 127.0f), 0.0f, 1.0f);

    float g_sm = fl_tpt_smooth_G(40.0f, fs / (float)n);
    float g_wid = fl_tpt_smooth_G(45.0f, fs);
    float mass_c  = flm_clampf(fl_tpt_smooth_step(&vs->sm_mass,  mass_tgt,  g_sm), 0.0f, 1.0f);
    float stiff_c = flm_clampf(fl_tpt_smooth_step(&vs->sm_stiff, stiff_tgt, g_sm), 0.0f, 1.0f);
    float nl_c    = flm_clampf(fl_tpt_smooth_step(&vs->sm_nl,    nl_tgt,    g_sm), 0.0f, 1.0f);
    float col_c   = flm_clampf(fl_tpt_smooth_step(&vs->sm_col,   col_tgt,   g_sm), 0.0f, 1.0f);
    float damp_c  = flm_clampf(fl_tpt_smooth_step(&vs->sm_damp,  damp_tgt,  g_sm), 0.0f, 1.0f);
    float sc_c    = flm_clampf(fl_tpt_smooth_step(&vs->sm_sc,    sc_tgt,    g_sm), 0.0f, 1.0f);

    vs->dt = flm_clampf(dt_v, 1e-5f, 0.38f);
    float f0 = vs->dt * fs;

    float kA[FL_COLLIDE_BODY_A], wA_rad[FL_COLLIDE_BODY_A], dampA[FL_COLLIDE_BODY_A];
    float kB[FL_COLLIDE_BODY_B], wB_rad[FL_COLLIDE_BODY_B], dampB[FL_COLLIDE_BODY_B];
    float sum_wA2 = 0.0f, sum_wB2 = 0.0f;

    float base_tau = 0.48f + 2.85f * (1.0f - 0.68f * damp_c) * (0.45f + 0.55f * dec01);
    base_tau *= topo->damp_scale;
    if ((sus01 > 0.70f || sc_c > 0.05f) && base_tau < 0.55f) base_tau = 0.55f;

    float fB_scale = (0.65f + 0.70f * stiff_c) * (1.25f - 0.50f * mass_c);
    for (uint32_t k = 0u; k < FL_COLLIDE_BODY_A; k++) {
        float stretch = 1.0f + (float)(k * k) * stiff_c * topo->stiff_stretch;
        float fm = flm_clampf(f0 * topo->ratioA[k] * stretch, 16.0f, fs * 0.36f);
        float w = 2.0f * flm_sinf(FLM_PI * fm * inv_fs);
        float tau_k = base_tau / (1.0f + 0.28f * (float)k * (0.30f + 0.70f * damp_c));
        wA_rad[k] = w;
        kA[k]     = w * w;
        dampA[k]  = flm_expf(-inv_fs / tau_k);
        sum_wA2  += topo->wA[k] * topo->wA[k];
    }
    for (uint32_t k = 0u; k < FL_COLLIDE_BODY_B; k++) {
        float fm = flm_clampf(f0 * topo->ratioB[k] * fB_scale, 14.0f, fs * 0.36f);
        float w = 2.0f * flm_sinf(FLM_PI * fm * inv_fs);
        float tau_k = base_tau * (0.65f + 0.55f * mass_c) / (1.0f + 0.32f * (float)k * (0.35f + 0.65f * damp_c));
        wB_rad[k] = w;
        kB[k]     = w * w;
        dampB[k]  = flm_expf(-inv_fs / tau_k);
        sum_wB2  += topo->wB[k] * topo->wB[k];
    }

    float w_ref = 2.0f * flm_sinf(FLM_PI * flm_clampf(f0, 24.0f, fs * 0.30f) * inv_fs);
    float k_ref = w_ref * w_ref;
    float inv_massB = 0.25f + 2.25f * (1.0f - mass_c);
    float M_eff = sum_wA2 + inv_massB * sum_wB2;

    float k1 = k_ref * (0.015f + 0.220f * stiff_c);
    float k3 = (nl_c > 0.002f) ? (k_ref * (1.50f + 56.0f * nl_c * nl_c)) : 0.0f;
    float k3_self = (nl_c > 0.002f) ? (k_ref * (1.20f + 42.0f * nl_c * nl_c)) : 0.0f;
    float Kc = (col_c > 0.002f) ? (k_ref * (3.50f + 28.0f * col_c * col_c)) : 0.0f;
    float gap_base = (0.068f - 0.042f * col_c) * topo->gap_scale;

    float poly_tgt = (n_act > 1u) ? flm_rsqrtf(1.0f + 0.85f * (float)(n_act - 1u)) : 1.0f;
    float poly_cur = (vs->poly_gain_prev > 0.0f) ? vs->poly_gain_prev : poly_tgt;
    float poly_next = poly_cur + (poly_tgt - poly_cur) * 0.20f;
    float inv_n = 1.0f / (float)n;
    float d_poly = (poly_next - poly_cur) * inv_n;
    vs->poly_gain_prev = poly_next;

    float d_amp = (amp1 - amp0) * inv_n;
    float topo_gain = (p[0] == FL_COLLIDE_TOPO_STK_SLP) ? 1.55f : 3.90f;
    float vfs_base = voice_fs_scale * topo_gain;
    float vfs_tanh_m = vfs_base * 1.15f;

    float bow_tgt = (sus01 > 0.70f && gate) ? ((sus01 - 0.70f) * (1.0f / 0.30f)) : 0.0f;
    float stks_tgt = gate ? (0.30f + 0.70f * vs->vel01) : 0.0f;
    float g_bow = 1.0f - flm_expf(-inv_fs / 0.006f);
    float bow_env = vs->bow_env;
    float stks_env = vs->stks_env;
    float bow_gain_k = 0.48f * w_ref * ((1.0f - dampA[0]) + 0.00026f);

    float dc_r = 1.0f - (FLM_TAU * 18.0f * inv_fs);
    float pan_sgn = (voice_idx & 1u) ? 1.0f : -1.0f;

    /* Hoisted loop-invariant constants */
    const int   is_stk_slp    = (topo_idx == FL_COLLIDE_TOPO_STK_SLP);
    const int   use_k3_self   = (k3_self > 0.0f);
    const int   use_sc        = (sc_c > 0.002f && sc_buf != NULL);
    const float sc_f_c        = sc_c * k_ref * 0.14f;
    const float sc_gap_c      = 0.016f * sc_c;
    const float sc_dir_c      = 0.06f * sc_c;
    const float half_sum_wA2  = 0.5f * sum_wA2;
    const float half_M_eff    = 0.5f * M_eff;
    const float M_eff_k1      = M_eff * k1;
    const float inv_lin_den   = 1.0f / (1.0f + half_M_eff * k1);
    const float inv_k_ref_eps = 1.0f / (k_ref + 1e-6f);
    const float buzz_pitch    = flm_clampf(vs->dt / 0.005f, 0.20f, 1.0f);
    const float col_buzz_c    = col_c * buzz_pitch * 0.028f;
    const float one_third     = 1.0f / 3.0f;
    const float stk_swing_inc = (0.45f + 2.4f * (0.35f * stiff_c + 0.65f * sc_c)) * inv_fs;
    const float stk_load_k    = 0.55f + 0.90f * col_c;
    const float stk_v_mul     = 0.4f + 0.6f * (1.0f - mass_c);
    const float stk_Fc        = 0.14f + 0.18f * col_c;
    const float stk_dF        = 0.28f + 0.44f * col_c;
    const float stk_inv_vstr  = 1.0f / (0.055f + 0.09f * (1.0f - stiff_c));
    const float stk_z_rate    = 0.14f + 0.20f * stiff_c;
    const float stk_f_scale   = k_ref * (0.28f + 0.65f * nl_c);
    const float stk_strike_n  = 0.10f * stiff_c;
    const float stk_dt        = vs->dt;

    /* 4-lane SIMD modal bank setup: Body A (0..3, 4..5 padded) & Body B (0..3) */
    FL_ALIGN16 float wA0_a[4], dA0_a[4], kA0_a[4], ampA0_a[4], vgA0_a[4];
    FL_ALIGN16 float wA1_a[4] = {0}, dA1_a[4] = {0}, kA1_a[4] = {0}, ampA1_a[4] = {0}, vgA1_a[4] = {0};
    FL_ALIGN16 float uA1_a[4] = {0}, vA1_a[4] = {0};
    FL_ALIGN16 float vgB_a[4];
    for (uint32_t k = 0u; k < 4u; k++) {
        wA0_a[k]   = topo->wA[k];
        dA0_a[k]   = dampA[k];
        kA0_a[k]   = kA[k];
        ampA0_a[k] = topo->ampA[k];
        vgA0_a[k]  = 0.11f / (wA_rad[k] + 0.02f);
        vgB_a[k]   = 0.10f / (wB_rad[k] + 0.02f);
    }
    for (uint32_t k = 0u; k < 2u; k++) {
        wA1_a[k]   = topo->wA[4u + k];
        dA1_a[k]   = dampA[4u + k];
        kA1_a[k]   = kA[4u + k];
        ampA1_a[k] = topo->ampA[4u + k];
        vgA1_a[k]  = 0.11f / (wA_rad[4u + k] + 0.02f);
        uA1_a[k]   = vs->uA[4u + k];
        vA1_a[k]   = vs->vA[4u + k];
    }
    FL_ALIGN16 static const float SIDE_WA0[4] = { -0.30f, 1.0f, -0.30f, 1.0f };
    FL_ALIGN16 static const float SIDE_WA1[4] = { -0.30f, 1.0f,  0.00f, 0.0f };
    FL_ALIGN16 static const float MONO_WB[4]  = {  1.00f, 0.0f,  1.00f, 0.0f };
    FL_ALIGN16 static const float SIDE_WB[4]  = {  0.00f, 2.0f,  0.00f, 2.0f };

    const fl_f32x4_t v_wA0     = fl_vload4(wA0_a);
    const fl_f32x4_t v_dA0     = fl_vload4(dA0_a);
    const fl_f32x4_t v_kA0     = fl_vload4(kA0_a);
    const fl_f32x4_t v_ampA0   = fl_vload4(ampA0_a);
    const fl_f32x4_t v_vgA0    = fl_vload4(vgA0_a);
    const fl_f32x4_t v_wA1     = fl_vload4(wA1_a);
    const fl_f32x4_t v_dA1     = fl_vload4(dA1_a);
    const fl_f32x4_t v_kA1     = fl_vload4(kA1_a);
    const fl_f32x4_t v_ampA1   = fl_vload4(ampA1_a);
    const fl_f32x4_t v_vgA1    = fl_vload4(vgA1_a);
    const fl_f32x4_t v_sideWA0 = fl_vload4(SIDE_WA0);
    const fl_f32x4_t v_sideWA1 = fl_vload4(SIDE_WA1);

    const fl_f32x4_t v_wB      = fl_vloadu4(topo->wB);
    const fl_f32x4_t v_imB_wB  = fl_vmul4(fl_vsplat4(inv_massB), v_wB);
    const fl_f32x4_t v_dB      = fl_vloadu4(dampB);
    const fl_f32x4_t v_kB      = fl_vloadu4(kB);
    const fl_f32x4_t v_ampB    = fl_vloadu4(topo->ampB);
    const fl_f32x4_t v_vgB     = fl_vload4(vgB_a);
    const fl_f32x4_t v_monoWB  = fl_vload4(MONO_WB);
    const fl_f32x4_t v_sideWB  = fl_vload4(SIDE_WB);

    const fl_f32x4_t v_neg4    = fl_vsplat4(-4.0f);
    const fl_f32x4_t v_pos4    = fl_vsplat4(4.0f);

    fl_f32x4_t v_uA0 = fl_vloadu4(vs->uA);
    fl_f32x4_t v_vA0 = fl_vloadu4(vs->vA);
    fl_f32x4_t v_uA1 = fl_vload4(uA1_a);
    fl_f32x4_t v_vA1 = fl_vload4(vA1_a);
    fl_f32x4_t v_uB  = fl_vloadu4(vs->uB);
    fl_f32x4_t v_vB  = fl_vloadu4(vs->vB);
    float vA0_cur = vs->vA[0];
    float vB0_cur = vs->vB[0];

    float psi = vs->psi, psi_self = vs->psi_self;
    float exc_phase = vs->exc_phase, exc_inc = vs->exc_inc, exc_amp = vs->exc_amp;
    float bow_ph = vs->bow_ph;
    float lugre_ph = vs->lugre_ph, lugre_z = vs->lugre_z;
    float dc_xl = vs->dc_xl, dc_yl = vs->dc_yl, dc_xr = vs->dc_xr, dc_yr = vs->dc_yr;
    float adaa_lx1 = vs->adaa_l_x1, adaa_rx1 = vs->adaa_r_x1;
    float adaa_lF1 = (float)fl_cnl_tanh_F1_d((double)adaa_lx1);
    float adaa_rF1 = (float)fl_cnl_tanh_F1_d((double)adaa_rx1);
    float fade_l = vs->fade_l, fade_r = vs->fade_r;
    uint16_t fade_rem = vs->fade_rem;
    float last_l = vs->last_l, last_r = vs->last_r;
    float n_lp = vs->n_lp;
    uint32_t rng = vs->rng;

    fl_audio_ftz_state_t ftz = fl_audio_ftz_enter();

    for (uint32_t i = 0u; i < n; i++) {
        float n_tap = fl_cnl_rand_bi(&rng);
        n_lp += 0.08f * (n_tap - n_lp);

        float strike_f = 0.0f;
        if (exc_phase < 1.0f) {
            float hann = 0.5f * (1.0f - fl_cnl_sin_turns(exc_phase + 0.25f));
            strike_f = exc_amp * hann * (1.0f + stk_strike_n * n_tap);
            exc_phase += exc_inc;
        }

        bow_env += g_bow * (bow_tgt - bow_env);
        stks_env += g_bow * (stks_tgt - stks_env);
        float bow_f = 0.0f;
        if (is_stk_slp) {
            lugre_ph += stk_swing_inc;
            if (lugre_ph >= 1.0f) lugre_ph -= 1.0f;
            float v_swing = 0.38f + 0.62f * fl_cnl_sin_turns(lugre_ph);
            float load_drive = stks_env * stk_load_k;
            if (load_drive > 1e-4f) {
                float v_drv = (0.045f + 0.22f * v_swing * stk_v_mul) * load_drive;
                float v_rel = v_drv - ((vA0_cur - vB0_cur) * 6.0f);
                float vn = v_rel * stk_inv_vstr;
                float g_v = stk_Fc + stk_dF * fl_cnl_fast_expf(-vn * vn);
                float rust = 1.0f + 0.18f * n_lp;
                float z = lugre_z;
                float dz = v_rel - ((v_rel < 0.0f ? -v_rel : v_rel) / (g_v > 0.02f ? g_v : 0.02f)) * z;
                z = flm_clampf(z + dz * stk_z_rate, -1.5f, 1.5f);
                lugre_z = fl_cnl_flushf(z);
                float f_fric = (1.15f * z + 0.22f * dz + 0.04f * v_rel) * rust;
                bow_f = flm_clampf(f_fric, -1.2f, 1.2f) * stk_f_scale * (1.0f + 0.45f * bow_env) * (0.35f + 0.65f * stks_env);
            }
        } else if (bow_env > 1e-4f) {
            bow_ph += stk_dt;
            if (bow_ph >= 1.0f) bow_ph -= 1.0f;
            FL_ALIGN16 float bp_in[4] = { bow_ph, bow_ph * 2.0f, bow_ph * 3.0f, 0.0f };
            FL_ALIGN16 float bp_out[4];
            fl_vstore4(bp_out, fl_vsin_turns4(fl_vload4(bp_in)));
            float slip = bp_out[0] + 0.28f * bp_out[1] + 0.10f * bp_out[2] + 0.005f * n_lp;
            bow_f = (bow_env * bow_gain_k) * slip;
        }

        float sc_in = 0.0f, sc_f = 0.0f;
        if (use_sc) {
            sc_in = flm_clampf(sc_buf[i], -1.0f, 1.0f);
            sc_f = sc_in * sc_f_c;
        }
        float gap_eff = gap_base - sc_gap_c * sc_in;
        if (gap_eff < 0.002f) gap_eff = 0.002f;
        float exc_tot = strike_f + bow_f + sc_f;
        float exc_B   = sc_f * 0.65f + strike_f * 0.20f;

        /* 4-lane SIMD modal predictor for Body A (0..3, 4..5) and Body B (0..3) */
        fl_f32x4_t v_excA = fl_vsplat4(exc_tot);
        fl_f32x4_t v_excB = fl_vsplat4(exc_B);

        fl_f32x4_t v_vA0s = fl_vsub4(fl_vfma4(v_dA0, v_vA0, fl_vmul4(v_excA, v_wA0)), fl_vmul4(v_kA0, v_uA0));
        fl_f32x4_t v_vA1s = fl_vsub4(fl_vfma4(v_dA1, v_vA1, fl_vmul4(v_excA, v_wA1)), fl_vmul4(v_kA1, v_uA1));
        fl_f32x4_t v_vBs  = fl_vsub4(fl_vfma4(v_dB,  v_vB,  fl_vmul4(v_excB, v_wB)),  fl_vmul4(v_kB,  v_uB));

        float xA_cur   = fl_vhsum4(fl_vfma4(v_wA0, v_uA0,  fl_vmul4(v_wA1, v_uA1)));
        float dxA_star = fl_vhsum4(fl_vfma4(v_wA0, v_vA0s, fl_vmul4(v_wA1, v_vA1s)));
        float xB_cur   = fl_vhsum4(fl_vmul4(v_wB, v_uB));
        float dd_star  = dxA_star - fl_vhsum4(fl_vmul4(v_wB, v_vBs));

        /* Signed SAV Duffing self-nonlinearity (exact passivity preserved) */
        float F_dufA = 0.0f;
        if (use_k3_self) {
            float xA_mid = xA_cur + 0.5f * dxA_star;
            float xA2 = xA_mid * xA_mid;
            float V_s = 0.25f * k3_self * xA2 * xA2;
            float gA = (V_s > 1e-14f) ? (k3_self * xA2 * xA_mid / flm_sqrtf(2.0f * V_s + 1e-10f)) : 0.0f;
            float dxA = (dxA_star - sum_wA2 * gA * psi_self) / (1.0f + half_sum_wA2 * gA * gA);
            F_dufA = (psi_self + 0.5f * gA * dxA) * gA;
            psi_self += gA * dxA;
            float xAn = xA_cur + dxA;
            float xAn2 = xAn * xAn;
            float V_sn = 0.25f * k3_self * xAn2 * xAn2;
            float psi_sex = (V_sn > 1e-14f) ? flm_sqrtf(2.0f * V_sn) : 0.0f;
            float psi_stgt = (psi_self >= 0.0f) ? psi_sex : -psi_sex;
            psi_self = flm_clampf(psi_self + 0.008f * (psi_stgt - psi_self), -32.0f, 32.0f);
            dd_star -= sum_wA2 * F_dufA;
        } else {
            psi_self = 0.0f;
        }

        /* Signed SAV coupled collision + Duffing spring (exact passivity preserved) */
        float d_cur = xA_cur - xB_cur;
        float dd_lin = (dd_star - M_eff_k1 * d_cur) * inv_lin_den;
        float d_mid = d_cur + 0.5f * dd_lin;

        float pen = d_mid - gap_eff;
        float pen_p = (pen > 0.0f) ? pen : 0.0f;
        float d2 = d_mid * d_mid;
        float V_nl = 0.25f * k3 * d2 * d2 + one_third * Kc * pen_p * pen_p * pen_p;
        float dV_nl = k3 * d2 * d_mid + Kc * pen_p * pen_p;
        float g_n = (V_nl > 1e-14f) ? (dV_nl / flm_sqrtf(2.0f * V_nl + 1e-10f)) : 0.0f;

        float denom = 1.0f + half_M_eff * (k1 + g_n * g_n);
        float dd = (dd_star - M_eff * (k1 * d_cur + g_n * psi)) / denom;
        float d_new = d_cur + dd;

        float F_cpl = k1 * (d_cur + 0.5f * dd) + (psi + 0.5f * g_n * dd) * g_n;
        float pen_norm = (pen_p > 0.0f && Kc > 0.0f) ? (pen_p / (pen_p + 0.022f)) : 0.0f;

        psi += g_n * dd;
        {
            float pen_n = d_new - gap_eff;
            float pen_np = (pen_n > 0.0f) ? pen_n : 0.0f;
            float dn2 = d_new * d_new;
            float V_new = 0.25f * k3 * dn2 * dn2 + one_third * Kc * pen_np * pen_np * pen_np;
            float psi_ex = (V_new > 1e-14f) ? flm_sqrtf(2.0f * V_new) : 0.0f;
            float psi_tgt = (psi >= 0.0f) ? psi_ex : -psi_ex;
            psi = flm_clampf(psi + 0.008f * (psi_tgt - psi), -32.0f, 32.0f);
        }

        /* 4-lane SIMD modal corrector & stereo pickup */
        fl_f32x4_t v_FA = fl_vsplat4(F_cpl + F_dufA);
        fl_f32x4_t v_FB = fl_vsplat4(F_cpl);

        v_vA0 = fl_vclamp4(fl_vsub4(v_vA0s, fl_vmul4(v_FA, v_wA0)), v_neg4, v_pos4);
        v_uA0 = fl_vclamp4(fl_vadd4(v_uA0, v_vA0), v_neg4, v_pos4);
        v_vA1 = fl_vclamp4(fl_vsub4(v_vA1s, fl_vmul4(v_FA, v_wA1)), v_neg4, v_pos4);
        v_uA1 = fl_vclamp4(fl_vadd4(v_uA1, v_vA1), v_neg4, v_pos4);
        v_vB  = fl_vclamp4(fl_vfma4(v_FB, v_imB_wB, v_vBs), v_neg4, v_pos4);
        v_uB  = fl_vclamp4(fl_vadd4(v_uB, v_vB), v_neg4, v_pos4);

        if (is_stk_slp) {
            FL_ALIGN16 float tva[4], tvb[4];
            fl_vstore4(tva, v_vA0);
            fl_vstore4(tvb, v_vB);
            vA0_cur = tva[0];
            vB0_cur = tvb[0];
        }

        fl_f32x4_t v_mA0 = fl_vmul4(v_ampA0, fl_vfma4(v_vgA0, v_vA0, v_uA0));
        fl_f32x4_t v_mA1 = fl_vmul4(v_ampA1, fl_vfma4(v_vgA1, v_vA1, v_uA1));
        fl_f32x4_t v_mB  = fl_vmul4(v_ampB,  fl_vfma4(v_vgB,  v_vB,  v_uB));

        float mono_A = fl_vhsum4(fl_vadd4(v_mA0, v_mA1));
        float side_A = fl_vhsum4(fl_vfma4(v_mA0, v_sideWA0, fl_vmul4(v_mA1, v_sideWA1)));
        float mono_B = fl_vhsum4(fl_vmul4(v_mB, v_monoWB));
        float side_B = fl_vhsum4(fl_vmul4(v_mB, v_sideWB));

        float wid_c = flm_clampf(fl_tpt_smooth_step(&vs->sm_wid, wid_tgt, g_wid), 0.0f, 1.0f);
        float voice_pan = pan_sgn * wid_c * 0.26f;
        float buzz_gate = flm_clampf(pen_norm * 0.35f, 0.0f, 0.35f);
        float contact_buzz = (col_buzz_c > 0.0f && buzz_gate > 0.0f)
                           ? (col_buzz_c * buzz_gate * fl_cnl_fast_tanhf(F_cpl * inv_k_ref_eps))
                           : 0.0f;
        float mono_sig = mono_A + mono_B + contact_buzz + sc_dir_c * sc_in;
        float side_sig = wid_c * (0.42f * side_A + 0.58f * side_B + 0.25f * contact_buzz * voice_pan)
                       + voice_pan * mono_sig;
        float raw_l = mono_sig + side_sig;
        float raw_r = mono_sig - side_sig;

        float dcl = raw_l - dc_xl + dc_r * dc_yl; dc_xl = raw_l; dc_yl = dcl;
        float dcr = raw_r - dc_xr + dc_r * dc_yr; dc_xr = raw_r; dc_yr = dcr;

        float sat_l, sat_r;
        fl_cnl_tanh_adaa1_pair(dcl * 0.92f, dcr * 0.92f,
                               &adaa_lx1, &adaa_lF1, &adaa_rx1, &adaa_rF1, &sat_l, &sat_r);

        float amp_cur = amp0 + d_amp * (float)i;
        float poly_i = poly_cur + d_poly * (float)i;
        float g_voice_m = amp_cur * vfs_tanh_m * poly_i;

        FL_ALIGN16 float th_in[4] = { sat_l * g_voice_m, sat_r * g_voice_m, 0.0f, 0.0f };
        FL_ALIGN16 float th_out[4];
        fl_vstore4(th_out, fl_vfast_tanh4(fl_vload4(th_in)));
        float yl = th_out[0] * 0.80f;
        float yr = th_out[1] * 0.80f;

        if (fade_rem > 0u) {
            float fw = (float)fade_rem * (1.0f / 128.0f);
            float w = 0.5f * (1.0f - fl_cnl_sin_turns(0.5f * fw + 0.25f));
            yl = yl * (1.0f - w) + fade_l * w;
            yr = yr * (1.0f - w) + fade_r * w;
            fade_rem--;
        }

        last_l = yl; last_r = yr;
        out_l[i] += yl; out_r[i] += yr;
    }

    fl_audio_ftz_leave(ftz);

    fl_vstoreu4(vs->uA, v_uA0);
    fl_vstoreu4(vs->vA, v_vA0);
    {
        FL_ALIGN16 float tu[4], tv[4];
        fl_vstore4(tu, v_uA1);
        fl_vstore4(tv, v_vA1);
        vs->uA[4] = tu[0]; vs->uA[5] = tu[1];
        vs->vA[4] = tv[0]; vs->vA[5] = tv[1];
    }
    fl_vstoreu4(vs->uB, v_uB);
    fl_vstoreu4(vs->vB, v_vB);

    vs->rng = rng;
    vs->lugre_ph = lugre_ph;
    vs->lugre_z = lugre_z;
    vs->bow_env = fl_cnl_flushf(bow_env);
    vs->stks_env = fl_cnl_flushf(stks_env);

    for (uint32_t k = 0u; k < FL_COLLIDE_BODY_A; k++) {
        vs->uA[k] = fl_cnl_flushf(vs->uA[k]);
        vs->vA[k] = fl_cnl_flushf(vs->vA[k]);
    }
    for (uint32_t k = 0u; k < FL_COLLIDE_BODY_B; k++) {
        vs->uB[k] = fl_cnl_flushf(vs->uB[k]);
        vs->vB[k] = fl_cnl_flushf(vs->vB[k]);
    }
    vs->psi = fl_cnl_flushf(psi);
    vs->psi_self = fl_cnl_flushf(psi_self);
    vs->exc_phase = exc_phase;
    vs->bow_ph = bow_ph;
    vs->dc_xl = fl_cnl_flushf(dc_xl); vs->dc_yl = fl_cnl_flushf(dc_yl);
    vs->dc_xr = fl_cnl_flushf(dc_xr); vs->dc_yr = fl_cnl_flushf(dc_yr);
    vs->n_lp = fl_cnl_flushf(n_lp);
    vs->adaa_l_x1 = adaa_lx1; vs->adaa_l_F1 = adaa_lF1;
    vs->adaa_r_x1 = adaa_rx1; vs->adaa_r_F1 = adaa_rF1;
    vs->fade_rem = fade_rem;
    vs->last_l = last_l; vs->last_r = last_r;
}

#ifdef __cplusplus
}
#endif

#endif /* FL_ORIG_COLLIDE_NL_KERNEL_H */
