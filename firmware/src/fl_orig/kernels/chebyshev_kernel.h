/* SPDX-License-Identifier: MPL-2.0 OR GPL-3.0-only */
/* FL-Provenance: ORIGINAL_SOLO_AUTHORED */
/* Pure C11 multi-instance #77 CHEBYSHEV Polynomial Waveshaper Morph Synthesizer.
 *   - 2x oversampled cosine/sine quadrature oscillator + PolyBLAMP triangle morph
 *   - Exact 4-lane Chebyshev T_1..T_8 & U_0..U_7 quadrature recurrence
 *   - Guarded 2nd-order ADAA cubic soft-saturator (flm_softclip_adaa2) + HIIR 2x decimator
 * Zero globals, zero heap, zero dependency on core.h / dsp_float.h / ul_dsp_compat.h. */
#ifndef FL_ORIG_CHEBYSHEV_KERNEL_H
#define FL_ORIG_CHEBYSHEV_KERNEL_H

#include "../fl_orig_dsp.h"
#include "../fl_orig_wdf.h"

#ifdef __cplusplus
extern "C" {
#endif

#define FL_CHEBY_BANKS 4u
#define FL_CHEBY_SNAPS 4u
#define FL_CHEBY_ORDER 8u

static const float FL_CHEBY_TABLES[FL_CHEBY_BANKS][FL_CHEBY_SNAPS][FL_CHEBY_ORDER] = {
    { { 1.00f, 0.22f, 0.14f, 0.06f, 0.03f, 0.00f, 0.00f, 0.00f },
      { 0.88f, 0.62f, 0.46f, 0.34f, 0.24f, 0.16f, 0.10f, 0.06f },
      { 0.92f, 0.06f, 0.54f, 0.05f, 0.34f, 0.04f, 0.20f, 0.02f },
      { 0.78f, 0.56f, 0.42f, 0.44f, 0.36f, 0.30f, 0.28f, 0.24f } },
    { { 0.95f, 0.48f, 0.14f, 0.05f, 0.02f, 0.00f, 0.00f, 0.00f },
      { 0.72f, 0.58f, 0.78f, 0.44f, 0.20f, 0.10f, 0.06f, 0.03f },
      { 0.78f, 0.22f, 0.14f, 0.26f, 0.58f, 0.66f, 0.42f, 0.20f },
      { 0.86f, 0.64f, 0.38f, 0.24f, 0.12f, 0.08f, 0.14f, 0.10f } },
    { { 0.92f, 0.10f, 0.06f, 0.42f, 0.14f, 0.04f, 0.18f, 0.06f },
      { 0.74f, 0.18f, 0.44f, 0.12f, 0.52f, 0.16f, 0.38f, 0.28f },
      { 0.62f, 0.34f, 0.12f, 0.48f, 0.22f, 0.58f, 0.44f, 0.52f },
      { 0.68f, 0.46f, 0.38f, 0.34f, 0.42f, 0.46f, 0.48f, 0.44f } },
    { { 0.94f, 0.72f, 0.08f, 0.24f, 0.00f, 0.08f, 0.00f, 0.04f },
      { 0.88f, 0.68f, 0.56f, 0.52f, 0.06f, 0.22f, 0.00f, 0.14f },
      { 0.84f, 0.52f, 0.42f, 0.54f, 0.24f, 0.36f, 0.14f, 0.30f },
      { 0.78f, 0.64f, 0.58f, 0.52f, 0.44f, 0.40f, 0.34f, 0.30f } }
};

typedef struct {
    float           ph1;
    float           ph2;
    fl_tpt_smooth_t sm_morph;
    fl_tpt_smooth_t sm_drv;
    fl_tpt_smooth_t sm_oe;
    fl_tpt_smooth_t sm_tilt;
    float           dc_xl, dc_yl;
    float           dc_xr, dc_yr;
    float           vel01;
    flm_hiir_2x_t   hiir_l;
    flm_hiir_2x_t   hiir_r;
    flm_adaa2_t     adaa2_l;
    flm_adaa2_t     adaa2_r;
    uint8_t         inited;
    uint8_t         rsv[3];
} fl_chebyshev_vst_t;

static inline float fl_ch_flushf(float x)
{
    if (!(x >= -16.0f && x <= 16.0f)) return 0.0f;
    return flm_flush(x);
}

static inline float fl_ch_wrap01(float x)
{
    x -= flm_floorf(x);
    if (x < 0.0f) x += 1.0f;
    if (x >= 1.0f) x -= 1.0f;
    return x;
}

static inline float fl_ch_detune_mul(int16_t det_raw)
{
    float d = (float)flm_clampi(det_raw, -64, 63);
    if (d == 0.0f) return 1.0f;
    float ad = flm_fabsf(d);
    float semis = (ad <= 24.0f) ? ((d / 24.0f) * 0.28f)
                                : (((d > 0.0f) ? 1.0f : -1.0f) * (0.28f + ((ad - 24.0f) / 40.0f) * 0.85f));
    return flm_exp2f(semis * (1.0f / 12.0f));
}

static inline fl_f32x4_t fl_ch_eval_cheby8_4(fl_f32x4_t x, const float w[FL_CHEBY_ORDER])
{
    FL_ALIGN16 float xf[4], yf[4];
    fl_vstore4(xf, x);
    float c0 = xf[0], s0 = xf[1], c1 = xf[2], s1 = xf[3];
    float t0_0 = 1.0f, t1_0 = c0, t0_1 = 1.0f, t1_1 = c1;
    float u0_0 = 0.0f, u1_0 = 1.0f, u0_1 = 0.0f, u1_1 = 1.0f;
    float sum_c0 = w[0] * t1_0, sum_s0 = w[0] * u1_0 * s0;
    float sum_c1 = w[0] * t1_1, sum_s1 = w[0] * u1_1 * s1;
    float two_c0 = c0 + c0, two_c1 = c1 + c1;
    for (uint32_t k = 1u; k < FL_CHEBY_ORDER; k++) {
        float tn0 = two_c0 * t1_0 - t0_0; t0_0 = t1_0; t1_0 = tn0;
        float tn1 = two_c1 * t1_1 - t0_1; t0_1 = t1_1; t1_1 = tn1;
        float un0 = two_c0 * u1_0 - u0_0; u0_0 = u1_0; u1_0 = un0;
        float un1 = two_c1 * u1_1 - u0_1; u0_1 = u1_1; u1_1 = un1;
        sum_c0 += w[k] * tn0;
        sum_c1 += w[k] * tn1;
        sum_s0 += w[k] * (un0 * s0);
        sum_s1 += w[k] * (un1 * s1);
    }
    yf[0] = sum_c0; yf[1] = sum_s0; yf[2] = sum_c1; yf[3] = sum_s1;
    return fl_vload4(yf);
}

static inline void fl_cheby_note_on(fl_chebyshev_vst_t *vs, const int16_t p[8], uint32_t voice_idx, uint8_t vel)
{
    float vel01 = flm_clampf((float)vel * (1.0f / 127.0f), 0.12f, 1.0f);
    if (!vs->inited) {
        memset(vs, 0, sizeof(*vs));
        vs->inited = 1u;
        fl_tpt_smooth_snap(&vs->sm_morph, flm_clampf((float)flm_clampi(p[1], 0, 127) * (1.0f / 127.0f), 0.0f, 1.0f));
        fl_tpt_smooth_snap(&vs->sm_drv,   flm_clampf((float)flm_clampi(p[2], 0, 127) * (1.0f / 127.0f), 0.0f, 1.0f));
        fl_tpt_smooth_snap(&vs->sm_oe,    (float)flm_clampi(p[3], -64, 63) * (1.0f / 63.0f));
        fl_tpt_smooth_snap(&vs->sm_tilt,  (float)flm_clampi(p[4], -64, 63) * (1.0f / 63.0f));
    }
    flm_hiir_2x_init(&vs->hiir_l);
    flm_hiir_2x_init(&vs->hiir_r);
    flm_adaa2_init(&vs->adaa2_l);
    flm_adaa2_init(&vs->adaa2_r);
    vs->ph1 = fl_ch_wrap01((float)voice_idx * 0.381966f);
    vs->ph2 = fl_ch_wrap01(vs->ph1 + ((p[6] != 0) ? 0.173f : 0.0f));
    vs->vel01 = vel01;
}

static inline void fl_cheby_render_f32(
    fl_chebyshev_vst_t *vs, const int16_t p[8], float fs, uint32_t voice_idx,
    float dt_1x, float shape_mod, float cut_mod, uint8_t is_mono,
    float amp0, float amp1, uint32_t n_act, float voice_fs_scale,
    float *out_l, float *out_r, uint32_t n)
{
    if (!vs || !out_l || !out_r || n == 0u) return;

    uint32_t bank   = (uint32_t)flm_clampi(p[0], 0, (int32_t)FL_CHEBY_BANKS - 1);
    float morph_tgt = flm_clampf((float)flm_clampi(p[1], 0, 127) * (1.0f / 127.0f) + shape_mod * 0.65f, 0.0f, 1.0f);
    float drv_tgt   = flm_clampf((float)flm_clampi(p[2], 0, 127) * (1.0f / 127.0f) + cut_mod * 0.35f, 0.0f, 1.25f);
    float oe_tgt    = flm_clampf((float)flm_clampi(p[3], -64, 63) * (1.0f / 63.0f), -1.0f, 1.0f);
    float tilt_tgt  = flm_clampf((float)flm_clampi(p[4], -64, 63) * (1.0f / 63.0f) + cut_mod * 0.45f, -1.0f, 1.0f);
    float env_drv   = flm_clampf((float)flm_clampi(p[5], -64, 63) * (1.0f / 63.0f), -1.0f, 1.0f);
    float det_mul   = fl_ch_detune_mul(p[6]);
    int   has_det   = (p[6] != 0);
    float stereo01  = is_mono ? 0.0f : flm_clampf((float)flm_clampi(p[7], 0, 127) * (1.0f / 127.0f), 0.0f, 1.0f);

    float dt_c   = flm_clampf(dt_1x, 1e-5f, 0.42f);
    float dt1_os = 0.5f * dt_c;
    float dt2_os = flm_clampf(dt1_os * det_mul, 1e-5f, 0.44f);

    FL_ALIGN16 float aa_h[FL_CHEBY_ORDER];
    aa_h[0] = 1.0f;
    for (uint32_t k = 1u; k < FL_CHEBY_ORDER; k++) {
        float fh = (float)(k + 1u) * dt_c;
        aa_h[k] = (fh >= 0.47f) ? 0.0f : ((fh > 0.36f) ? ((0.47f - fh) * (1.0f / 0.11f)) : 1.0f);
    }
    const fl_f32x4_t v_aa0 = fl_vload4(&aa_h[0]);
    const fl_f32x4_t v_aa1 = fl_vload4(&aa_h[4]);

    float g_sm = fl_tpt_smooth_G(85.0f, fs);
    float poly_comp = (n_act > 1u) ? flm_rsqrtf(1.0f + 0.85f * (float)(n_act - 1u)) : 1.0f;
    float d_amp = (amp1 - amp0) / (float)n;
    float env_cur = amp0;
    float vfs_scale = voice_fs_scale * 0.54f * poly_comp;
    float pan_sgn = (voice_idx & 1u) ? 1.0f : -1.0f;

    float ph1 = vs->ph1, ph2 = vs->ph2;
    float dc_xl = vs->dc_xl, dc_yl = vs->dc_yl, dc_xr = vs->dc_xr, dc_yr = vs->dc_yr;
    float pre_sat = 1.0f, inv_pre_tanh = 1.0f, tri_mix = 0.0f;
    FL_ALIGN16 float w[FL_CHEBY_ORDER] = { 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f };

    for (uint32_t i = 0u; i < n; i++) {
        if ((i & 3u) == 0u) {
            float env_s = flm_clampf(env_cur, 0.0f, 1.0f);
            env_cur += d_amp * 4.0f;
            float g_sm4 = flm_clampf(g_sm * 4.0f, 0.0f, 0.99f);
            float morph_cur = flm_clampf(fl_tpt_smooth_step(&vs->sm_morph, morph_tgt, g_sm4), 0.0f, 1.0f);
            float drv_cur   = flm_clampf(fl_tpt_smooth_step(&vs->sm_drv,   drv_tgt,   g_sm4), 0.0f, 1.25f);
            float oe_cur    = flm_clampf(fl_tpt_smooth_step(&vs->sm_oe,    oe_tgt,    g_sm4), -1.0f, 1.0f);
            float tilt_cur  = flm_clampf(fl_tpt_smooth_step(&vs->sm_tilt,  tilt_tgt,  g_sm4), -1.0f, 1.0f);

            float drv_eff = flm_clampf(drv_cur + env_drv * (env_s * (0.65f + 0.35f * vs->vel01) - 0.12f), 0.02f, 1.35f);
            pre_sat = 0.55f + 2.35f * drv_eff * drv_eff;
            inv_pre_tanh = 1.0f / flm_tanhf(pre_sat);
            tri_mix = flm_clampf((drv_eff - 0.18f) * 0.36f, 0.0f, 0.32f);

            float mf = morph_cur * (float)(FL_CHEBY_SNAPS - 1u);
            uint32_t s0 = (uint32_t)mf;
            if (s0 >= FL_CHEBY_SNAPS - 1u) s0 = FL_CHEBY_SNAPS - 2u;
            uint32_t s1 = s0 + 1u;
            float frac = mf - (float)s0;

            float odd_g  = (oe_cur > 0.0f) ? (1.0f - 0.72f * oe_cur) : (1.0f + 0.35f * (-oe_cur));
            float even_g = (oe_cur < 0.0f) ? (1.0f - 0.92f * (-oe_cur)) : (1.0f + 0.65f * oe_cur);
            float drv_bloom = flm_clampf(0.18f + 0.92f * drv_eff, 0.12f, 1.15f);

            float sl_step = flm_exp2f(tilt_cur * 0.24f);
            float sl0 = flm_exp2f(tilt_cur * (-1.5f * 0.24f));
            float bl_step = flm_powf(drv_bloom, 0.26f);
            float sl1 = sl0 * sl_step, sl2 = sl1 * sl_step, sl3 = sl2 * sl_step;
            float sl4 = sl3 * sl_step, sl5 = sl4 * sl_step, sl6 = sl5 * sl_step, sl7 = sl6 * sl_step;
            float bl1 = bl_step, bl2 = bl1 * bl_step, bl3 = bl2 * bl_step;
            float bl4 = bl3 * bl_step, bl5 = bl4 * bl_step, bl6 = bl5 * bl_step, bl7 = bl6 * bl_step;
            FL_ALIGN16 float g_scale0[4] = { (0.35f + 0.65f * odd_g) * sl0, even_g * sl1 * bl1, odd_g * sl2 * bl2, even_g * sl3 * bl3 };
            FL_ALIGN16 float g_scale1[4] = { odd_g * sl4 * bl4, even_g * sl5 * bl5, odd_g * sl6 * bl6, even_g * sl7 * bl7 };

            const fl_f32x4_t v_frac = fl_vsplat4(frac);
            fl_f32x4_t a0_0 = fl_vloadu4(&FL_CHEBY_TABLES[bank][s0][0]);
            fl_f32x4_t a1_0 = fl_vloadu4(&FL_CHEBY_TABLES[bank][s1][0]);
            fl_f32x4_t a0_1 = fl_vloadu4(&FL_CHEBY_TABLES[bank][s0][4]);
            fl_f32x4_t a1_1 = fl_vloadu4(&FL_CHEBY_TABLES[bank][s1][4]);
            fl_f32x4_t vw0 = fl_vmul4(fl_vfma4(v_frac, fl_vsub4(a1_0, a0_0), a0_0), fl_vmul4(fl_vload4(g_scale0), v_aa0));
            fl_f32x4_t vw1 = fl_vmul4(fl_vfma4(v_frac, fl_vsub4(a1_1, a0_1), a0_1), fl_vmul4(fl_vload4(g_scale1), v_aa1));
            float w_sq = fl_vhsum4(fl_vfma4(vw0, vw0, fl_vmul4(vw1, vw1)));
            fl_f32x4_t v_wnorm = fl_vsplat4(flm_rsqrtf(w_sq + 0.06f) * 1.15f);
            fl_vstore4(&w[0], fl_vmul4(vw0, v_wnorm));
            fl_vstore4(&w[4], fl_vmul4(vw1, v_wnorm));
        }

        float os_l[2], os_r[2];
        float side_w = stereo01 * 0.58f;
        float side_norm = (stereo01 > 0.002f) ? flm_rsqrtf(1.0f + side_w * side_w * 0.85f) : 1.0f;

        float ph1_0 = fl_ch_wrap01(ph1 + dt1_os);
        float ph1_1 = fl_ch_wrap01(ph1_0 + dt1_os);
        ph1 = ph1_1;
        FL_ALIGN16 float qph1[4] = { ph1_0 + 0.25f, ph1_0, ph1_1 + 0.25f, ph1_1 };
        fl_f32x4_t v_sc1 = fl_vsin_turns4(fl_vload4(qph1));
        if (tri_mix > 0.001f) {
            FL_ALIGN16 float sc1[4];
            fl_vstore4(sc1, v_sc1);
            sc1[0] += tri_mix * (flm_tri_blamp(fl_ch_wrap01(ph1_0 + 0.25f), dt1_os) - sc1[0]);
            sc1[1] += tri_mix * (flm_tri_blamp(ph1_0, dt1_os) - sc1[1]);
            sc1[2] += tri_mix * (flm_tri_blamp(fl_ch_wrap01(ph1_1 + 0.25f), dt1_os) - sc1[2]);
            sc1[3] += tri_mix * (flm_tri_blamp(ph1_1, dt1_os) - sc1[3]);
            v_sc1 = fl_vload4(sc1);
        }
        if (has_det) {
            float ph2_0 = fl_ch_wrap01(ph2 + dt2_os);
            float ph2_1 = fl_ch_wrap01(ph2_0 + dt2_os);
            ph2 = ph2_1;
            FL_ALIGN16 float qph2[4] = { ph2_0 + 0.25f, ph2_0, ph2_1 + 0.25f, ph2_1 };
            fl_f32x4_t v_sc2 = fl_vsin_turns4(fl_vload4(qph2));
            if (tri_mix > 0.001f) {
                FL_ALIGN16 float sc2[4];
                fl_vstore4(sc2, v_sc2);
                sc2[0] += tri_mix * (flm_tri_blamp(fl_ch_wrap01(ph2_0 + 0.25f), dt2_os) - sc2[0]);
                sc2[1] += tri_mix * (flm_tri_blamp(ph2_0, dt2_os) - sc2[1]);
                sc2[2] += tri_mix * (flm_tri_blamp(fl_ch_wrap01(ph2_1 + 0.25f), dt2_os) - sc2[2]);
                sc2[3] += tri_mix * (flm_tri_blamp(ph2_1, dt2_os) - sc2[3]);
                v_sc2 = fl_vload4(sc2);
            }
            v_sc1 = fl_vfma4(fl_vsplat4(0.66f), v_sc1, fl_vmul4(fl_vsplat4(0.34f), v_sc2));
        }

        fl_f32x4_t v_x = fl_vclamp4(
            fl_vmul4(fl_vfast_tanh4(fl_vmul4(v_sc1, fl_vsplat4(pre_sat))), fl_vsplat4(inv_pre_tanh)),
            fl_vsplat4(-0.999f), fl_vsplat4(0.999f));
        FL_ALIGN16 float y_out[4];
        fl_vstore4(y_out, fl_ch_eval_cheby8_4(v_x, w));

        /* CRITICAL: dsp_float.h fm_tanh_adaa2 IS the cubic soft-clipper -> flm_softclip_adaa2 */
        if (stereo01 > 0.002f) {
            float y_side0 = y_out[1] * side_w * pan_sgn;
            float y_side1 = y_out[3] * side_w * pan_sgn;
            os_l[0] = flm_softclip_adaa2((y_out[0] + y_side0) * side_norm * 1.52f, &vs->adaa2_l);
            os_r[0] = flm_softclip_adaa2((y_out[0] - y_side0) * side_norm * 1.52f, &vs->adaa2_r);
            os_l[1] = flm_softclip_adaa2((y_out[2] + y_side1) * side_norm * 1.52f, &vs->adaa2_l);
            os_r[1] = flm_softclip_adaa2((y_out[2] - y_side1) * side_norm * 1.52f, &vs->adaa2_r);
        } else {
            os_l[0] = os_r[0] = flm_softclip_adaa2(y_out[0] * 1.52f, &vs->adaa2_l);
            os_l[1] = os_r[1] = flm_softclip_adaa2(y_out[2] * 1.52f, &vs->adaa2_l);
        }

        float y_l_1x = flm_hiir_2x_down(&vs->hiir_l, os_l[0], os_l[1]);
        float y_r_1x = (stereo01 > 0.002f) ? flm_hiir_2x_down(&vs->hiir_r, os_r[0], os_r[1]) : y_l_1x;

        float dc_l = y_l_1x - dc_xl + 0.9965f * dc_yl; dc_xl = y_l_1x; dc_yl = dc_l;
        float dc_r = y_r_1x - dc_xr + 0.9965f * dc_yr; dc_xr = y_r_1x; dc_yr = dc_r;

        float out_lf = flm_tanhf(dc_l * 1.10f) * 0.92f;
        float out_rf = (stereo01 > 0.002f) ? (flm_tanhf(dc_r * 1.10f) * 0.92f) : out_lf;
        float g_voice = (amp0 + d_amp * (float)i) * vfs_scale;
        out_l[i] += out_lf * g_voice;
        out_r[i] += out_rf * g_voice;
    }

    vs->ph1 = ph1; vs->ph2 = ph2;
    vs->dc_xl = fl_ch_flushf(dc_xl); vs->dc_yl = fl_ch_flushf(dc_yl);
    vs->dc_xr = fl_ch_flushf(dc_xr); vs->dc_yr = fl_ch_flushf(dc_yr);
}

#ifdef __cplusplus
}
#endif

#endif /* FL_ORIG_CHEBYSHEV_KERNEL_H */
