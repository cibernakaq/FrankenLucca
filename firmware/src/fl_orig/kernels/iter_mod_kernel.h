/* SPDX-License-Identifier: MPL-2.0 OR GPL-3.0-only */
/* FL-Provenance: ORIGINAL_SOLO_AUTHORED */
/* Pure C11 multi-instance kernel: #93 ITER-MOD
 * Di Scipio Functional Iteration Synthesis + Lazzarini ModFM + Wavelet-Packet PM.
 * Zero dependency on core.h, dsp_float.h, or any GPL shell. */
#ifndef FL_ORIG_ITER_MOD_KERNEL_H
#define FL_ORIG_ITER_MOD_KERNEL_H

#include "../fl_orig_dsp.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    float ph;
    float mod_ph;
    flm_adaa2_t adaa_l, adaa_r;
    float dc_lx, dc_ly, dc_rx, dc_ry;
    float lp_l, lp_r;
    float f0;
    float vel_g;
    uint8_t active;
} fl_itm_voice_t;

static inline void fl_itm_note_on(fl_itm_voice_t *vs, uint8_t note, uint8_t vel)
{
    vs->f0 = 440.0f * flm_exp2f(((float)note - 69.0f) * (1.0f / 12.0f));
    vs->vel_g = 0.30f + 0.70f * ((float)(vel ? vel : 100u) * (1.0f / 127.0f));
    vs->ph = 0.0f;
    vs->mod_ph = 0.0f;
    flm_adaa2_init(&vs->adaa_l);
    flm_adaa2_init(&vs->adaa_r);
    vs->dc_lx = vs->dc_ly = vs->dc_rx = vs->dc_ry = 0.0f;
    vs->lp_l = vs->lp_r = 0.0f;
    vs->active = 1u;
}

static inline float fl_itm_sample(uint32_t mode, float ph, float mph, float r_idx, uint32_t iters, float asym)
{
    float s = flm_sin_turns(ph);
    float m = flm_sin_turns(mph);
    uint32_t k;
    switch (mode) {
    case 0u: {
        float x = s + asym * 0.35f * m;
        for (k = 0u; k < iters; k++) {
            float g = 0.25f + r_idx * (0.28f + 0.04f * (float)k);
            x = flm_sin_turns(x * g);
        }
        return x;
    }
    case 1u: {
        float k_fm = 0.2f + r_idx * 3.8f;
        float env = flm_expf(k_fm * (flm_sin_turns(mph + 0.25f) - 1.0f));
        float env2 = flm_expf(k_fm * 0.65f * (flm_sin_turns(mph + 0.25f + asym * 0.5f) - 1.0f));
        return flm_sin_turns(ph + 0.25f) * (0.65f * env + 0.35f * env2);
    }
    case 2u: {
        float win = 0.5f - 0.5f * flm_sin_turns(ph + 0.25f);
        float w1 = flm_sin_turns(ph * (1.0f + (float)iters) + r_idx * 0.45f * m);
        float w2 = flm_sin_turns(mph + asym * 0.5f * w1);
        return (w1 * win + 0.45f * w2 * (1.0f - win)) * 0.95f;
    }
    default: {
        float k_fm = 0.15f + r_idx * 2.4f;
        float mf = flm_sin_turns(ph + 0.25f) * flm_expf(k_fm * (flm_sin_turns(mph + 0.25f) - 1.0f));
        float x = mf + asym * 0.30f * s;
        for (k = 0u; k < (iters > 2u ? 2u : iters); k++)
            x = flm_sin_turns(x * (0.35f + r_idx * 0.32f));
        return x;
    }
    }
}

typedef struct {
    double x1;
    double x2;
    double F2_1;
    double F2_2;
    double D12;
    uint8_t d12_valid;
} fl_itm_adaa2_reg_t;

static inline double fl_itm_softclip_F2_d(double xd)
{
    double ax = xd < 0.0 ? -xd : xd;
    return (ax >= 1.5) ? ((xd < 0.0 ? -1.0 : 1.0) * (ax * (0.5 * ax - 0.5625) + 0.225))
                       : (xd * xd * xd * ((1.0 / 6.0) - (1.0 / 135.0) * xd * xd));
}

static inline void fl_itm_adaa2_load(fl_itm_adaa2_reg_t *r, const flm_adaa2_t *st)
{
    double x1 = (double)st->x1;
    double x2 = (double)st->x2;
    double F2_1 = fl_itm_softclip_F2_d(x1);
    double F2_2 = fl_itm_softclip_F2_d(x2);
    double d12 = x1 - x2;
    double ad12 = d12 < 0.0 ? -d12 : d12;
    r->x1 = x1;
    r->x2 = x2;
    r->F2_1 = F2_1;
    r->F2_2 = F2_2;
    if (ad12 >= 1e-2) {
        r->D12 = (F2_1 - F2_2) / d12;
        r->d12_valid = 1u;
    } else {
        r->D12 = 0.0;
        r->d12_valid = 0u;
    }
}

static inline void fl_itm_adaa2_store(const fl_itm_adaa2_reg_t *r, flm_adaa2_t *st)
{
    st->x1 = (float)r->x1;
    st->x2 = (float)r->x2;
    st->F2_1 = (float)r->F2_1;
    st->F2_2 = (float)r->F2_2;
}

/* Exact double-precision ADAA2 step matching flm_softclip_adaa2, caching F2 and D12
 * in registers (1 F2 evaluation and <= 2 divisions per sample vs 3 F2 and 3 divisions). */
static inline float fl_itm_adaa2_step(fl_itm_adaa2_reg_t *r, float x)
{
    if (!(x <= 1e4f && x >= -1e4f))
        x = (x > 0.0f) ? 1e4f : ((x < 0.0f) ? -1e4f : 0.0f);
    double xd = (double)x;
    double x1 = r->x1, x2 = r->x2;
    double F2_0 = fl_itm_softclip_F2_d(xd);
    double F2_1 = r->F2_1;
    double d01 = xd - x1, d02 = xd - x2;
    double ad01 = d01 < 0.0 ? -d01 : d01;
    double ad02 = d02 < 0.0 ? -d02 : d02;
    double D01 = 0.0;
    uint8_t d01_ok = 0u;
    double y;
    if (ad01 >= 1e-2) {
        D01 = (F2_0 - F2_1) / d01;
        d01_ok = 1u;
    }
    if (ad02 < 1e-2 || !d01_ok || !r->d12_valid) {
        double m = (xd + x1 + x2) * (1.0 / 3.0);
        if (m >= 1.5) y = 1.0;
        else if (m <= -1.5) y = -1.0;
        else y = m * (1.0 - (4.0 / 27.0) * m * m);
    } else {
        y = 2.0 * (D01 - r->D12) / d02;
    }
    r->x2 = x1;
    r->x1 = xd;
    r->F2_2 = F2_1;
    r->F2_1 = F2_0;
    r->D12 = D01;
    r->d12_valid = d01_ok;
    return (float)y;
}

static inline float fl_itm_adaa2_sum4(fl_itm_adaa2_reg_t *r, const float x[4])
{
    float y0 = fl_itm_adaa2_step(r, x[0]);
    float y1 = fl_itm_adaa2_step(r, x[1]);
    float y2 = fl_itm_adaa2_step(r, x[2]);
    float y3 = fl_itm_adaa2_step(r, x[3]);
    return (y0 + y1) + (y2 + y3);
}

static inline void fl_itm_render_f32(
    fl_itm_voice_t *vs,
    const fl_orig_voice_in_t *in,
    float a0,
    float a1,
    float tgt_hz,
    float *out_l,
    float *out_r,
    uint32_t n)
{
    if (!vs || !vs->active || !in || !out_l || !out_r || n == 0u) return;
    if (a0 <= 1e-6f && a1 <= 1e-6f && !in->gate) return;

    uint32_t mode   = (uint32_t)flm_clampi(in->p[0], 0, 3);
    float r_idx     = (float)flm_clampi(in->p[1], 0, 127) * (1.0f / 127.0f);
    uint32_t iters  = 1u + (uint32_t)(flm_clampi(in->p[2], 0, 127) >> 5);
    float ratio     = 0.5f + (float)flm_clampi(in->p[3], 0, 127) * (7.5f / 127.0f);
    float asym      = (float)flm_clampi(in->p[4], 0, 127) * (1.0f / 127.0f);
    float damp01    = (float)flm_clampi(in->p[5], 0, 127) * (1.0f / 127.0f);
    float drv01     = (float)flm_clampi(in->p[6], 0, 127) * (1.0f / 127.0f);
    float spread    = (float)flm_clampi(in->p[7], 0, 127) * (1.0f / 127.0f);

    float da = (a1 - a0) / (float)n;
    float gain_cur = a0 * vs->vel_g * 0.85f;
    float gain_step = da * vs->vel_g * 0.85f;

    float fs = in->sample_rate > 1000.0f ? in->sample_rate : 44100.0f;
    float f0 = vs->f0;
    if (tgt_hz > 20.0f && tgt_hz < 6000.0f) f0 = tgt_hz;

    float dt_1x = f0 / fs;
    float dt_os = dt_1x * 0.25f;
    float mdt_os = dt_os * ratio;
    float mdt_1x = dt_1x * ratio;
    float lp_c = flm_clampf(0.18f + (1.0f - damp01) * 0.72f, 0.06f, 0.94f);
    float drv_g = 1.0f + drv01 * 2.2f;
    float os_scale = 0.25f / (1.0f + drv01 * 0.65f);

    FL_ALIGN16 const float ph_ramp[4] = { 0.0f, 1.0f, 2.0f, 3.0f };
    fl_f32x4_t v_ramp    = fl_vload4(ph_ramp);
    fl_f32x4_t v_ph_off  = fl_vmul4(v_ramp, fl_vsplat4(dt_os));
    fl_f32x4_t v_mph_off = fl_vmul4(v_ramp, fl_vsplat4(mdt_os));
    fl_f32x4_t v_drv_g   = fl_vsplat4(drv_g);
    fl_f32x4_t v_qtr     = fl_vsplat4(0.25f);
    fl_f32x4_t v_one     = fl_vsplat4(1.0f);
    fl_f32x4_t v_spr_off = fl_vsplat4(spread * 0.12f);

    /* Hoisted per-mode SIMD parameters */
    fl_f32x4_t v_giter[4];
    uint32_t k;
    for (k = 0u; k < iters && k < 4u; k++) {
        v_giter[k] = fl_vsplat4(0.25f + r_idx * (0.28f + 0.04f * (float)k));
    }
    fl_f32x4_t v_asym035  = fl_vsplat4(asym * 0.35f);
    fl_f32x4_t v_asym030  = fl_vsplat4(asym * 0.30f);
    fl_f32x4_t v_asym050  = fl_vsplat4(asym * 0.5f);
    fl_f32x4_t v_kfm1     = fl_vsplat4(0.2f + r_idx * 3.8f);
    fl_f32x4_t v_kfm1_2   = fl_vsplat4((0.2f + r_idx * 3.8f) * 0.65f);
    fl_f32x4_t v_mph_aoff = fl_vsplat4(0.25f + asym * 0.5f);
    fl_f32x4_t v_kfm3     = fl_vsplat4(0.15f + r_idx * 2.4f);
    fl_f32x4_t v_g3       = fl_vsplat4(0.35f + r_idx * 0.32f);
    fl_f32x4_t v_harm     = fl_vsplat4(1.0f + (float)iters);
    fl_f32x4_t v_r045     = fl_vsplat4(r_idx * 0.45f);
    uint32_t iters3       = (iters > 2u) ? 2u : iters;
    int asym_zero         = (asym <= 1e-6f);
    int mono_fast         = (spread <= 1e-4f);

    fl_itm_adaa2_reg_t adaa_l = {0}, adaa_r = {0};
    fl_itm_adaa2_load(&adaa_l, &vs->adaa_l);
    if (!mono_fast) {
        fl_itm_adaa2_load(&adaa_r, &vs->adaa_r);
    }

    float ph = vs->ph, mph = vs->mod_ph;
    float dclx = vs->dc_lx, dcly = vs->dc_ly, dcrx = vs->dc_rx, dcry = vs->dc_ry;
    float lpl = vs->lp_l, lpr = vs->lp_r;
    FL_ALIGN16 float xl[4], xr[4];
    uint32_t i;

    for (i = 0u; i < n; i++) {
        fl_f32x4_t v_ph  = fl_vadd4(fl_vsplat4(ph), v_ph_off);
        fl_f32x4_t v_mph = fl_vadd4(fl_vsplat4(mph), v_mph_off);
        fl_f32x4_t v_out_l, v_out_r;

        if (mode == 0u) {
            fl_f32x4_t v_s = fl_vsin_turns4(v_ph);
            fl_f32x4_t v_m = fl_vsin_turns4(v_mph);
            fl_f32x4_t v_x = fl_vfma4(v_asym035, v_m, v_s);
            for (k = 0u; k < iters; k++) {
                v_x = fl_vsin_turns4(fl_vmul4(v_x, v_giter[k]));
            }
            v_out_l = fl_vmul4(v_x, v_drv_g);
            if (!mono_fast) {
                fl_f32x4_t v_mr = fl_vsin_turns4(fl_vadd4(v_mph, v_spr_off));
                fl_f32x4_t v_xr = fl_vfma4(v_asym035, v_mr, v_s);
                for (k = 0u; k < iters; k++) {
                    v_xr = fl_vsin_turns4(fl_vmul4(v_xr, v_giter[k]));
                }
                v_out_r = fl_vmul4(v_xr, v_drv_g);
            } else {
                v_out_r = v_out_l;
            }
        } else if (mode == 1u) {
            const fl_f32x4_t v_w1 = fl_vsplat4(0.65f);
            const fl_f32x4_t v_w2 = fl_vsplat4(0.35f);
            fl_f32x4_t v_car = fl_vsin_turns4(fl_vadd4(v_ph, v_qtr));
            fl_f32x4_t v_cm  = fl_vsub4(fl_vsin_turns4(fl_vadd4(v_mph, v_qtr)), v_one);
            fl_f32x4_t v_e1  = fl_vexp_4(fl_vmul4(v_kfm1, v_cm));
            fl_f32x4_t v_cm2 = asym_zero ? v_cm : fl_vsub4(fl_vsin_turns4(fl_vadd4(v_mph, v_mph_aoff)), v_one);
            fl_f32x4_t v_e2  = fl_vexp_4(fl_vmul4(v_kfm1_2, v_cm2));
            v_out_l = fl_vmul4(fl_vmul4(v_car, fl_vfma4(v_w1, v_e1, fl_vmul4(v_w2, v_e2))), v_drv_g);
            if (!mono_fast) {
                fl_f32x4_t v_mphr = fl_vadd4(v_mph, v_spr_off);
                fl_f32x4_t v_cmr  = fl_vsub4(fl_vsin_turns4(fl_vadd4(v_mphr, v_qtr)), v_one);
                fl_f32x4_t v_e1r  = fl_vexp_4(fl_vmul4(v_kfm1, v_cmr));
                fl_f32x4_t v_cm2r = asym_zero ? v_cmr : fl_vsub4(fl_vsin_turns4(fl_vadd4(v_mphr, v_mph_aoff)), v_one);
                fl_f32x4_t v_e2r  = fl_vexp_4(fl_vmul4(v_kfm1_2, v_cm2r));
                v_out_r = fl_vmul4(fl_vmul4(v_car, fl_vfma4(v_w1, v_e1r, fl_vmul4(v_w2, v_e2r))), v_drv_g);
            } else {
                v_out_r = v_out_l;
            }
        } else if (mode == 2u) {
            const fl_f32x4_t v_half = fl_vsplat4(0.5f);
            const fl_f32x4_t v_c45  = fl_vsplat4(0.45f);
            const fl_f32x4_t v_c95  = fl_vsplat4(0.95f);
            fl_f32x4_t v_ph_w = fl_vwrap01_4(v_ph);
            fl_f32x4_t v_win  = fl_vfma4(fl_vsplat4(-0.5f), fl_vsin_turns4(fl_vadd4(v_ph_w, v_qtr)), v_half);
            fl_f32x4_t v_iwin = fl_vsub4(v_one, v_win);
            fl_f32x4_t v_pbase = fl_vmul4(v_ph_w, v_harm);
            fl_f32x4_t v_m    = fl_vsin_turns4(v_mph);
            fl_f32x4_t v_w1   = fl_vsin_turns4(fl_vfma4(v_r045, v_m, v_pbase));
            fl_f32x4_t v_w2   = fl_vsin_turns4(fl_vfma4(v_asym050, v_w1, v_mph));
            v_out_l = fl_vmul4(fl_vmul4(fl_vfma4(v_w1, v_win, fl_vmul4(v_c45, fl_vmul4(v_w2, v_iwin))), v_c95), v_drv_g);
            if (!mono_fast) {
                fl_f32x4_t v_mphr = fl_vadd4(v_mph, v_spr_off);
                fl_f32x4_t v_mr   = fl_vsin_turns4(v_mphr);
                fl_f32x4_t v_w1r  = fl_vsin_turns4(fl_vfma4(v_r045, v_mr, v_pbase));
                fl_f32x4_t v_w2r  = fl_vsin_turns4(fl_vfma4(v_asym050, v_w1r, v_mphr));
                v_out_r = fl_vmul4(fl_vmul4(fl_vfma4(v_w1r, v_win, fl_vmul4(v_c45, fl_vmul4(v_w2r, v_iwin))), v_c95), v_drv_g);
            } else {
                v_out_r = v_out_l;
            }
        } else {
            fl_f32x4_t v_s   = fl_vsin_turns4(v_ph);
            fl_f32x4_t v_car = fl_vsin_turns4(fl_vadd4(v_ph, v_qtr));
            fl_f32x4_t v_as  = fl_vmul4(v_asym030, v_s);
            fl_f32x4_t v_cm  = fl_vsub4(fl_vsin_turns4(fl_vadd4(v_mph, v_qtr)), v_one);
            fl_f32x4_t v_mf  = fl_vmul4(v_car, fl_vexp_4(fl_vmul4(v_kfm3, v_cm)));
            fl_f32x4_t v_x   = fl_vadd4(v_mf, v_as);
            for (k = 0u; k < iters3; k++) {
                v_x = fl_vsin_turns4(fl_vmul4(v_x, v_g3));
            }
            v_out_l = fl_vmul4(v_x, v_drv_g);
            if (!mono_fast) {
                fl_f32x4_t v_cmr = fl_vsub4(fl_vsin_turns4(fl_vadd4(fl_vadd4(v_mph, v_spr_off), v_qtr)), v_one);
                fl_f32x4_t v_mfr = fl_vmul4(v_car, fl_vexp_4(fl_vmul4(v_kfm3, v_cmr)));
                fl_f32x4_t v_xr  = fl_vadd4(v_mfr, v_as);
                for (k = 0u; k < iters3; k++) {
                    v_xr = fl_vsin_turns4(fl_vmul4(v_xr, v_g3));
                }
                v_out_r = fl_vmul4(v_xr, v_drv_g);
            } else {
                v_out_r = v_out_l;
            }
        }

        fl_vstore4(xl, v_out_l);
        float sl = fl_itm_adaa2_sum4(&adaa_l, xl) * os_scale;
        float sr;
        if (mono_fast) {
            sr = sl;
        } else {
            fl_vstore4(xr, v_out_r);
            sr = fl_itm_adaa2_sum4(&adaa_r, xr) * os_scale;
        }

        ph += dt_1x;
        if (ph >= 1.0f) ph -= 1.0f;
        mph += mdt_1x;
        while (mph >= 1.0f) mph -= 1.0f;

        lpl += lp_c * (sl - lpl);
        lpr += lp_c * (sr - lpr);
        float yl = lpl - dclx + 0.996f * dcly; dclx = lpl; dcly = yl;
        float yr = lpr - dcrx + 0.996f * dcry; dcrx = lpr; dcry = yr;
        out_l[i] += yl * gain_cur;
        out_r[i] += yr * gain_cur;
        gain_cur += gain_step;
    }

    fl_itm_adaa2_store(&adaa_l, &vs->adaa_l);
    if (!mono_fast) {
        fl_itm_adaa2_store(&adaa_r, &vs->adaa_r);
    }
    vs->ph = ph; vs->mod_ph = mph;
    vs->dc_lx = flm_flush(dclx); vs->dc_ly = flm_flush(dcly);
    vs->dc_rx = flm_flush(dcrx); vs->dc_ry = flm_flush(dcry);
    vs->lp_l = flm_flush(lpl); vs->lp_r = flm_flush(lpr);
}

#ifdef __cplusplus
}
#endif

#endif /* FL_ORIG_ITER_MOD_KERNEL_H */
