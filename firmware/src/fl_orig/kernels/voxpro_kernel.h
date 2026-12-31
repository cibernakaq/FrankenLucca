/* SPDX-License-Identifier: MPL-2.0 OR GPL-3.0-only */
/* FL-Provenance: ORIGINAL_SOLO_AUTHORED */
/* Pure C11 multi-instance synthesis kernel: #52 VOX PRO v2
 * Realistic Singing + Polyphonic AUTO-SATB Choir Formant & FOF Vocal Tract Synthesizer.
 * Zero dependency on core.h, dsp_float.h, ul_dsp_compat.h, ul_voxpro_state.h, or any GPL shell;
 * zero mutable static/global variables. */
#ifndef FL_ORIG_VOXPRO_KERNEL_H
#define FL_ORIG_VOXPRO_KERNEL_H

#include "../fl_orig_dsp.h"
#include "../fl_orig_wdf.h"

#ifdef __cplusplus
extern "C" {
#endif

#if !defined(__PI32V2__)
#define FL_VXP_POLY 16u
#else
#define FL_VXP_POLY 12u
#endif

enum {
    FL_VXT_SOPR = 0,
    FL_VXT_ALTO,
    FL_VXT_TENR,
    FL_VXT_BASS,
    FL_VXT_CHLD,
    FL_VXT_ROBT,
    FL_VXT_CYBG,
    FL_VXT_BARITN,
    FL_VXT_CONTRL,
    FL_VXT_MONSTR,
    FL_VXT_SPECTR,
    FL_VXT_N
};

enum {
    FL_VXP2_REG_AUTO     = 0,
    FL_VXP2_REG_CHEST    = 1,
    FL_VXP2_REG_MIXED    = 2,
    FL_VXP2_REG_HEAD     = 3,
    FL_VXP2_REG_FALSETTO = 4,
    FL_VXP2_REG_FRY      = 5,
    FL_VXP2_REG_N        = 6
};

enum {
    FL_VXP2_ARTIC_NONE     = 0,
    FL_VXP2_ARTIC_NASAL    = 1,
    FL_VXP2_ARTIC_LIQUID   = 2,
    FL_VXP2_ARTIC_SIB      = 3,
    FL_VXP2_ARTIC_UNV_PLOS = 4,
    FL_VXP2_ARTIC_VOI_PLOS = 5,
    FL_VXP2_ARTIC_BREATHY  = 6,
    FL_VXP2_ARTIC_N        = 7
};

enum {
    FL_VXP2_DIPH_OFF = 0,
    FL_VXP2_DIPH_AI  = 1,
    FL_VXP2_DIPH_EI  = 2,
    FL_VXP2_DIPH_OI  = 3,
    FL_VXP2_DIPH_AU  = 4,
    FL_VXP2_DIPH_OU  = 5,
    FL_VXP2_DIPH_IA  = 6,
    FL_VXP2_DIPH_UA  = 7,
    FL_VXP2_DIPH_N   = 8
};

enum {
    FL_VXP2_MEL_IN_OFF      = 0,
    FL_VXP2_MEL_IN_SCOOP    = 1,
    FL_VXP2_MEL_IN_GRACE_UP = 2,
    FL_VXP2_MEL_IN_GRACE_DN = 3,
    FL_VXP2_MEL_IN_TURN     = 4,
    FL_VXP2_MEL_IN_N        = 5
};

enum {
    FL_VXP2_MEL_OUT_OFF          = 0,
    FL_VXP2_MEL_OUT_FALL_OFF     = 1,
    FL_VXP2_MEL_OUT_TRAILING_VIB = 2,
    FL_VXP2_MEL_OUT_FLIP_UP      = 3,
    FL_VXP2_MEL_OUT_N            = 4
};

enum {
    FL_VXP2_POLY_SOLO     = 0,
    FL_VXP2_POLY_SATB     = 1,
    FL_VXP2_POLY_SATB_OCT = 2,
    FL_VXP2_POLY_N        = 3
};

typedef struct {
    uint8_t reg_mode;
    uint8_t artic_type;
    uint8_t diphthong_id;
    uint8_t melisma_in;
    uint8_t melisma_out;
    uint8_t melisma_amt;
    uint8_t poly_mode;
    uint8_t stage_pan;
    uint8_t vib_delay;
    uint8_t vib_rate;
    uint8_t vib_depth;
    uint8_t humanize;
} fl_vxp2_cfg_t;

typedef struct {
    uint8_t  inited;
    uint32_t rng;

    float ph, ph_ch1, ph_ch2, ph_oct;
    float sub_ph, rob_ph;
    float vib_ph, drift_ph;
    float drift_g0, drift_g1;
    float fof_p1, fof_p2, fof_e1, fof_e2;
    float ot_ph;

    float s1[5], s2[5];
    float nas_s1, nas_s2;
    float sib_s1, sib_s2, sib2_s1, sib2_s2;
    float ch_s1, ch_s2, ch_lp;

    float tilt_lp, br_lp;
    float pink0, pink1, pink2;
    float rms_env;
    float dc_x, dc_y;
    float fry_x1, fry_F1;
    float adaa_l_x1, adaa_l_F1;
    float adaa_r_x1, adaa_r_F1;

    float age_sec, rel_sec;
    float stagger_sec;
    float pitch_st_cur;
    float vib_env;
    float dip_q;

    float prev_f[5], prev_k[5], prev_w[5];
    uint8_t svf_primed;

    fl_tpt_smooth_t sm_tilt;
    fl_tpt_smooth_t sm_oq;
} fl_vxp2_voice_t;

static const uint16_t FL_VXP_F[8][5] = {
    { 730, 1090, 2440, 3400, 4400 }, /* 0 AA (Father) */
    { 660, 1720, 2410, 3500, 4500 }, /* 1 AE (Cat)    */
    { 530, 1840, 2480, 3500, 4450 }, /* 2 EH (Bed)    */
    { 270, 2290, 3010, 3700, 4600 }, /* 3 IY (See)    */
    { 570,  840, 2410, 3300, 4200 }, /* 4 OH (More)   */
    { 300,  870, 2240, 3200, 4150 }, /* 5 OO (Moon)   */
    { 640, 1190, 2390, 3400, 4350 }, /* 6 AH (Cup)    */
    { 440, 1020, 2240, 3350, 4250 }, /* 7 ER (Bird)   */
};

static const uint16_t FL_VXP_TRACT_SCL[FL_VXT_N] = {
    300u, 274u, 248u, 218u, 336u, 256u, 358u,
    232u, 260u, 172u, 316u
};
static const uint16_t FL_VXP_TRACT_BW[FL_VXT_N] = {
    244u, 256u, 260u, 268u, 236u, 144u, 132u,
    264u, 262u, 304u, 118u
};
static const uint16_t FL_VXP_TRACT_OQ[FL_VXT_N] = {
    38000u, 35400u, 31500u, 27600u, 40600u, 24000u, 21000u,
    29400u, 33800u, 23600u, 43600u
};
static const uint16_t FL_VXP_BASE_BW[5] = { 68u, 96u, 138u, 200u, 280u };

static const uint8_t FL_VXP2_DIPH_V[FL_VXP2_DIPH_N][2] = {
    {0, 0}, /* OFF */
    {0, 3}, /* AI: AA -> IY */
    {2, 3}, /* EI: EH -> IY */
    {4, 3}, /* OI: OH -> IY */
    {0, 5}, /* AU: AA -> OO */
    {4, 5}, /* OU: OH -> OO */
    {3, 0}, /* IA: IY -> AA */
    {5, 0}, /* UA: OO -> AA */
};

static inline uint32_t fl_vxp_rng(uint32_t *s)
{
    uint32_t x = *s ? *s : 0x71D34B9Au;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *s = x;
    return x;
}

static inline float fl_vxp2_flushf(float x)
{
    if (!(x >= -16.0f && x <= 16.0f)) {
        return 0.0f;
    }
    return flm_flush(x);
}

static inline float fl_vxp2_bipo(uint32_t *s)
{
    return (float)(fl_vxp_rng(s) >> 8) * (1.0f / 8388608.0f) - 1.0f;
}

static inline float fl_vxp2_perlin(float *ph, float *g0, float *g1, float inc, uint32_t *rng)
{
    *ph += inc;
    while (*ph >= 1.0f) {
        *ph -= 1.0f;
        *g0 = *g1;
        *g1 = fl_vxp2_bipo(rng);
    }
    float t = *ph;
    float s = t * t * (3.0f - 2.0f * t);
    return *g0 + s * (*g1 - *g0);
}

static inline void fl_vxp2_svf_coef(float fc_hz, float bw_hz, float fs,
                                    float *a1, float *a2, float *a3, float *kq)
{
    float f = flm_clampf(fc_hz, 40.0f, fs * 0.43f);
    float k = flm_clampf(bw_hz / f, 0.03f, 1.45f);
    float g = flm_tanf(FLM_PI * f / fs);
    float den = 1.0f + g * (g + k);
    *kq = k;
    *a1 = 1.0f / (den > 1e-4f ? den : 1e-4f);
    *a2 = g * (*a1);
    *a3 = g * (*a2);
}

static inline void fl_vxp2_svf_step(float in, float a1, float a2, float a3,
                                    float *s1, float *s2, float *lp, float *bp)
{
    float v3 = in - *s2;
    float v1 = a1 * (*s1) + a2 * v3;
    float v2 = (*s2) + a2 * (*s1) + a3 * v3;
    *s1 = flm_clampf(2.0f * v1 - (*s1), -6.0f, 6.0f);
    *s2 = flm_clampf(2.0f * v2 - (*s2), -6.0f, 6.0f);
    *lp = v2;
    *bp = v1;
}

static inline float fl_vxp2_sin_turns(float ph)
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

static inline float fl_vxp2_fast_exp2f(float x)
{
    if (x < -126.0f) {
        return 0.0f;
    }
    if (x > 127.0f) {
        x = 127.0f;
    }
    float fl = flm_floorf(x + 0.5f);
    float f = x - fl;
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

static inline float fl_vxp2_fast_expf(float x)
{
    if (x < -87.3f) {
        return 0.0f;
    }
    if (x > 88.7f) {
        x = 88.7f;
    }
    const float log2e = 1.44269504088896f;
    float n = flm_floorf(x * log2e + 0.5f);
    float red = (x - n * 0.693145752f) - n * 1.42860677e-6f;
    return fl_vxp2_fast_exp2f(n + red * log2e);
}

static inline double fl_vxp2_tanh_F1_d(double x)
{
    double ax = x < 0.0 ? -x : x;
    if (ax < 0.05) {
        double x2 = x * x;
        return x2 * (0.5 + x2 * (-1.0 / 12.0 + x2 * (1.0 / 45.0)));
    }
    if (ax > 18.0) {
        return ax - 0.6931471805599453;
    }
    return ax + log1p(exp(-2.0 * ax)) - 0.6931471805599453;
}

static inline fl_f32x4_t fl_vxp2_ln_cosh4(fl_f32x4_t x)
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

static inline void fl_vxp2_tanh_adaa1_pair(float xl, float xr,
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
    fl_f32x4_t v_fx  = fl_vxp2_ln_cosh4(v_x);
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

static inline float fl_vxp2_asym_tanh_adaa1_hoisted(float x, float bias,
                                                    double tb, double inv_d0, double lb,
                                                    float *x1, double *F1_prev)
{
    double xd = (double)x;
    double x1d = (double)(*x1);
    double b = (double)bias;
    double u0 = xd + b;
    double l0 = fl_vxp2_tanh_F1_d(u0);
    double Fx = (l0 - lb - tb * xd) * inv_d0;
    double dx = xd - x1d;
    double y = ((dx < 0.0 ? -dx : dx) < 5e-3)
        ? (tanh(0.5 * (xd + x1d) + b) - tb) * inv_d0
        : (Fx - *F1_prev) / dx;
    *x1 = x;
    *F1_prev = Fx;
    return (float)y;
}

static inline float fl_vxp2_lf_pulse_fast(float ph, float dt, float tp, float te, float ta,
                                          float inv_tp, float inv_te_tp, float inv_ta, float a_pos)
{
    float e = 0.0f;
    if (ph < tp) {
        e = a_pos * fl_vxp2_sin_turns(0.5f * ph * inv_tp);
    } else if (ph < te) {
        e = -fl_vxp2_sin_turns(0.25f * (ph - tp) * inv_te_tp);
    } else if (ta > 1e-5f && (ph - te) < ta) {
        float u = 1.0f - (ph - te) * inv_ta;
        e = -(u * u);
    }

    if (dt > 1e-5f && ta < 3.5f * dt) {
        float abrupt = (ta <= dt) ? 1.0f : flm_clampf((3.5f * dt - ta) / (2.5f * dt), 0.0f, 1.0f);
        float d_after = ph - te;
        if (d_after < 0.0f) {
            d_after += 1.0f;
        }
        float d_before = te - ph;
        if (d_before < 0.0f) {
            d_before += 1.0f;
        }
        if (d_after < dt) {
            e += 0.5f * abrupt * flm_blep_after(d_after / dt);
        } else if (d_before < dt) {
            e += 0.5f * abrupt * flm_blep_before(-d_before / dt);
        }
    }
    return e;
}

static inline fl_f32x4_t fl_vxp2_lf_pulse4(fl_f32x4_t v_ph, float dt, float tp, float te, float ta,
                                           float inv_tp, float inv_te_tp, float inv_ta, float a_pos)
{
    const fl_f32x4_t v0   = fl_vsplat4(0.0f);
    const fl_f32x4_t v1   = fl_vsplat4(1.0f);
    const fl_f32x4_t v_tp = fl_vsplat4(tp);
    const fl_f32x4_t v_te = fl_vsplat4(te);
    const fl_f32x4_t v_ta = fl_vsplat4(ta);

    fl_f32x4_t v_ptp  = fl_vsub4(v_ph, v_tp);
    fl_f32x4_t v_pte  = fl_vsub4(v_ph, v_te);
    fl_f32x4_t arg_lo = fl_vmul4(v_ph, fl_vsplat4(0.5f * inv_tp));
    fl_f32x4_t arg_md = fl_vmul4(v_ptp, fl_vsplat4(0.25f * inv_te_tp));
    fl_f32x4_t sv     = fl_vsin_turns4(fl_vselect_gt4(v_tp, v_ph, arg_lo, arg_md));

    fl_f32x4_t e_lo = fl_vmul4(fl_vsplat4(a_pos), sv);
    fl_f32x4_t e_md = fl_vsub4(v0, sv);
    fl_f32x4_t u    = fl_vsub4(v1, fl_vmul4(v_pte, fl_vsplat4(inv_ta)));
    fl_f32x4_t e_hi = (ta > 1e-5f) ? fl_vselect_gt4(v_ta, v_pte, fl_vsub4(v0, fl_vmul4(u, u)), v0) : v0;

    fl_f32x4_t e = fl_vselect_gt4(v_tp, v_ph, e_lo, fl_vselect_gt4(v_te, v_ph, e_md, e_hi));

    if (dt > 1e-5f && ta < 3.5f * dt) {
        float abrupt = (ta <= dt) ? 1.0f : flm_clampf((3.5f * dt - ta) / (2.5f * dt), 0.0f, 1.0f);
        float inv_dt = 1.0f / dt;
        fl_f32x4_t v_dt  = fl_vsplat4(dt);
        fl_f32x4_t v_idt = fl_vsplat4(inv_dt);
        fl_f32x4_t v_amp = fl_vsplat4(0.5f * abrupt);

        fl_f32x4_t d_after = fl_vselect_gt4(v0, v_pte, fl_vadd4(v_pte, v1), v_pte);
        fl_f32x4_t d_bef0  = fl_vsub4(v_te, v_ph);
        fl_f32x4_t d_bef   = fl_vselect_gt4(v0, d_bef0, fl_vadd4(d_bef0, v1), d_bef0);

        fl_f32x4_t xa = fl_vmul4(d_after, v_idt);
        fl_f32x4_t ba = fl_vsub4(fl_vsub4(fl_vadd4(xa, xa), fl_vmul4(xa, xa)), v1);
        fl_f32x4_t xb = fl_vsub4(v0, fl_vmul4(d_bef, v_idt));
        fl_f32x4_t bb = fl_vadd4(fl_vfma4(xb, xb, fl_vadd4(xb, xb)), v1);

        fl_f32x4_t corr = fl_vselect_gt4(v_dt, d_after, ba,
                          fl_vselect_gt4(v_dt, d_bef, bb, v0));
        e = fl_vfma4(v_amp, corr, e);
    }
    return e;
}

static inline float fl_vxp2_lf_pulse(float ph, float dt, float tp, float te, float ta)
{
    float inv_tp = 1.0f / tp;
    float inv_te_tp = 1.0f / (te - tp);
    float inv_ta = (ta > 1e-5f) ? (1.0f / ta) : 0.0f;
    float a_pos = ((te - tp) + (FLM_PI / 6.0f) * ta) / (tp > 0.05f ? tp : 0.05f);
    return fl_vxp2_lf_pulse_fast(ph, dt, tp, te, ta, inv_tp, inv_te_tp, inv_ta, a_pos);
}

static inline uint32_t fl_vxp2_resolve_tract(uint32_t base_tract, uint32_t poly_mode, uint8_t note)
{
    if (poly_mode >= FL_VXP2_POLY_SATB) {
        if (note < 52u) {
            return FL_VXT_BASS;
        } else if (note <= 62u) {
            return FL_VXT_TENR;
        } else if (note <= 71u) {
            return FL_VXT_ALTO;
        } else {
            return FL_VXT_SOPR;
        }
    }
    return base_tract;
}

static inline uint32_t fl_vxp2_resolve_reg(const fl_vxp2_cfg_t *cfg, uint32_t eff_tract,
                                           uint8_t note, uint8_t vel, int32_t growl)
{
    if (cfg && cfg->reg_mode >= FL_VXP2_REG_CHEST && cfg->reg_mode <= FL_VXP2_REG_FRY) {
        return cfg->reg_mode;
    }
    if (growl >= 72 || eff_tract == FL_VXT_MONSTR) {
        return FL_VXP2_REG_FRY;
    }
    if (eff_tract == FL_VXT_SPECTR || (vel < 48u && note >= 67u)) {
        return FL_VXP2_REG_FALSETTO;
    }
    if (note < 56u || (note < 65u && vel >= 92u)) {
        return FL_VXP2_REG_CHEST;
    }
    if (note <= 70u) {
        return FL_VXP2_REG_MIXED;
    }
    return (vel < 52u) ? FL_VXP2_REG_FALSETTO : FL_VXP2_REG_HEAD;
}

static inline void fl_vxp2_interp_vowel(float pos07, float f_out[5])
{
    float p = flm_clampf(pos07, 0.0f, 7.0f);
    uint32_t i0 = (uint32_t)p;
    if (i0 > 6u) {
        i0 = 6u;
    }
    float frac = p - (float)i0;
    uint32_t k;
    for (k = 0u; k < 5u; k++) {
        float f0 = (float)FL_VXP_F[i0][k];
        float f1 = (float)FL_VXP_F[i0 + 1u][k];
        f_out[k] = f0 + frac * (f1 - f0);
    }
}

static inline void fl_vxp2_default_cfg(fl_vxp2_cfg_t *cfg)
{
    if (!cfg) {
        return;
    }
    memset(cfg, 0, sizeof(*cfg));
}

static inline void fl_vxp2_note_on(fl_vxp2_voice_t *vs, const fl_vxp2_cfg_t *cfg,
                                   const fl_orig_voice_in_t *in, uint32_t age,
                                   uint32_t ti, uint32_t vi)
{
    if (!vs || !in) {
        return;
    }
#ifdef __cplusplus
    fl_vxp2_cfg_t dflt = {};
#else
    fl_vxp2_cfg_t dflt = {0};
#endif
    if (!cfg) {
        fl_vxp2_default_cfg(&dflt);
        cfg = &dflt;
    }
    memset(vs, 0, sizeof(*vs));
    vs->rng = (age * 2654435761u) ^ ((uint32_t)in->note * 1597334677u)
            ^ ((ti + 1u) * 0x9E3779B9u) ^ ((vi + 1u) * 0x85EBCA6Bu) ^ 0x56505832u;

    float hum = (float)cfg->humanize * (1.0f / 127.0f);
    if (cfg->poly_mode >= FL_VXP2_POLY_SATB && hum < 0.32f) {
        hum = 0.32f;
    }
    vs->vib_ph = (float)(fl_vxp_rng(&vs->rng) & 0xFFFFu) * (1.0f / 65536.0f);
    vs->drift_ph = (float)(fl_vxp_rng(&vs->rng) & 0xFFFFu) * (1.0f / 65536.0f);
    vs->drift_g0 = fl_vxp2_bipo(&vs->rng);
    vs->drift_g1 = fl_vxp2_bipo(&vs->rng);
    vs->stagger_sec = (vi > 0u && hum > 0.05f)
                    ? (0.0012f + 0.0075f * hum * ((float)(fl_vxp_rng(&vs->rng) & 255u) * (1.0f / 255.0f)))
                    : 0.0f;

    vs->dip_q = in->p[2] ? 1.0f : 0.0f;
    vs->rms_env = 0.008f;
    vs->fof_e1 = 1.0f;
    vs->fof_e2 = 1.0f;
    vs->inited = 1u;

    fl_tpt_smooth_snap(&vs->sm_tilt, 2600.0f);
    fl_tpt_smooth_snap(&vs->sm_oq, 0.54f);
}

static inline void fl_vxp2_render_core(fl_vxp2_voice_t *vs, const fl_vxp2_cfg_t *cfg,
                                       const fl_orig_voice_in_t *in,
                                       float f0_base_hz, float amp0, float amp1,
                                       float mw01, uint32_t act_voices, uint32_t ti, uint32_t vi,
                                       float *out_l, float *out_r, uint32_t n)
{
    uint32_t i, k;
    if (!vs || !in || !out_l || !out_r || n == 0u) {
        return;
    }
#ifdef __cplusplus
    fl_vxp2_cfg_t dflt = {};
#else
    fl_vxp2_cfg_t dflt = {0};
#endif
    if (!cfg) {
        fl_vxp2_default_cfg(&dflt);
        cfg = &dflt;
    }
    if (!vs->inited) {
        fl_vxp2_note_on(vs, cfg, in, 1u, ti, vi);
    }

    uint32_t base_tract = (uint32_t)flm_clampi((int32_t)in->p[0], 0, FL_VXT_N - 1);
    float vow_base = flm_clampf((float)in->p[1] + (float)((in->mod_timbre >> 8) - 64), 0.0f, 127.0f);
    int32_t glide_p = flm_clampi((int32_t)in->p[2], 0, 127);
    int32_t nasal_p = flm_clampi((int32_t)in->p[3], 0, 127);
    float fshft_p   = flm_clampf((float)in->p[4] + (float)((in->mod_cutoff >> 8) - 64) * 0.5f, 0.0f, 127.0f);
    int32_t cons_p  = flm_clampi((int32_t)in->p[5], 0, 127);
    int32_t growl_p = flm_clampi((int32_t)in->p[6], 0, 127);
    int32_t choir_p = flm_clampi((int32_t)in->p[7], 0, 127);

    uint8_t vel_u8 = (uint8_t)flm_clampi((int32_t)(in->vel_raw > 0.0f ? in->vel_raw : (in->vel * 127.0f)), 1, 127);
    uint32_t eff_tract = fl_vxp2_resolve_tract(base_tract, cfg->poly_mode, in->note);
    uint32_t reg = fl_vxp2_resolve_reg(cfg, eff_tract, in->note, vel_u8, growl_p);

    const float fs = (in->sample_rate >= 8000.0f) ? in->sample_rate : 44100.0f;
    const float inv_fs = 1.0f / fs;
    const float block_sec = (float)n * inv_fs;

    if (act_voices < 1u) {
        act_voices = 1u;
    }
    float poly_comp = 1.0f / flm_sqrtf(1.0f + 0.45f * (float)(act_voices - 1u));

    float age_now = vs->age_sec;
    if (!in->gate) {
        vs->rel_sec += block_sec;
    } else {
        vs->rel_sec = 0.0f;
    }

    float t_el = age_now - vs->stagger_sec;
    if (t_el < 0.0f) {
        t_el = 0.0f;
    }

    float f_target[5];
    if (cfg->diphthong_id >= FL_VXP2_DIPH_AI && cfg->diphthong_id < FL_VXP2_DIPH_N) {
        float f_v1[5], f_v2[5];
        uint8_t v1 = FL_VXP2_DIPH_V[cfg->diphthong_id][0];
        uint8_t v2 = FL_VXP2_DIPH_V[cfg->diphthong_id][1];
        float dur = 0.20f + 0.30f * ((float)glide_p * (1.0f / 127.0f));
        float u = flm_clampf((t_el - 0.035f) / dur, 0.0f, 1.0f);
        float s = u * u * (3.0f - 2.0f * u);
        fl_vxp2_interp_vowel((float)v1, f_v1);
        fl_vxp2_interp_vowel((float)v2, f_v2);
        for (k = 0u; k < 5u; k++) {
            f_target[k] = f_v1[k] + s * (f_v2[k] - f_v1[k]);
        }
    } else {
        if (vs->dip_q > 0.0f) {
            float rate = 1.8f + 10.0f * (1.0f - (float)glide_p * (1.0f / 127.0f));
            vs->dip_q -= rate * block_sec;
            if (vs->dip_q < 0.0f) {
                vs->dip_q = 0.0f;
            }
        }
        float dip_off = vs->dip_q * (12.0f + (float)glide_p * (44.0f / 127.0f));
        float vpos = flm_clampf(vow_base + (vow_base > 64.0f ? -dip_off : dip_off), 0.0f, 127.0f);
        fl_vxp2_interp_vowel(vpos * (7.0f / 127.0f), f_target);
    }

    uint32_t artic = cfg->artic_type % FL_VXP2_ARTIC_N;
    float cons01 = (float)cons_p * (1.0f / 127.0f);
    float cons_dur = (artic == FL_VXP2_ARTIC_SIB)      ? (0.075f + 0.045f * cons01)
                   : (artic == FL_VXP2_ARTIC_UNV_PLOS) ? (0.068f + 0.036f * cons01)
                   : (artic == FL_VXP2_ARTIC_VOI_PLOS) ? (0.055f + 0.025f * cons01)
                   : (artic == FL_VXP2_ARTIC_NASAL)    ? (0.060f + 0.030f * cons01)
                   : (artic == FL_VXP2_ARTIC_LIQUID)   ? (0.068f + 0.032f * cons01)
                   : (artic == FL_VXP2_ARTIC_BREATHY)  ? (0.070f + 0.045f * cons01) : 0.0f;
    float u_cons = (cons_dur > 0.0f) ? flm_clampf(t_el / cons_dur, 0.0f, 1.0f) : 1.0f;
    float locus_w = (1.0f - u_cons) * (1.0f - u_cons);

    if (artic != FL_VXP2_ARTIC_NONE && locus_w > 0.001f) {
        float l_f1 = 260.0f, l_f2 = 1350.0f, l_f3 = 2450.0f;
        if (artic == FL_VXP2_ARTIC_NASAL) {
            l_f1 = 250.0f; l_f2 = 1220.0f; l_f3 = 2380.0f;
        } else if (artic == FL_VXP2_ARTIC_LIQUID) {
            l_f1 = 340.0f; l_f2 = 980.0f;  l_f3 = 2180.0f;
        } else if (artic == FL_VXP2_ARTIC_SIB) {
            l_f1 = 300.0f; l_f2 = 1780.0f; l_f3 = 2720.0f;
        } else if (artic == FL_VXP2_ARTIC_UNV_PLOS) {
            l_f1 = 240.0f; l_f2 = 1650.0f; l_f3 = 2580.0f;
        } else if (artic == FL_VXP2_ARTIC_VOI_PLOS) {
            l_f1 = 220.0f; l_f2 = 1480.0f; l_f3 = 2480.0f;
        }
        f_target[0] += locus_w * (l_f1 - f_target[0]);
        f_target[1] += locus_w * (l_f2 - f_target[1]);
        f_target[2] += locus_w * (l_f3 - f_target[2]);
    }

    f0_base_hz = flm_clampf(f0_base_hz, 24.0f, 4500.0f);

    float mel_scale = (cfg->melisma_amt > 0u) ? ((float)cfg->melisma_amt * (1.0f / 127.0f)) : 0.55f;
    float mel_in_st = 0.0f;
    if (cfg->melisma_in == FL_VXP2_MEL_IN_SCOOP) {
        float dur = 0.09f + 0.11f * mel_scale;
        float u = flm_clampf(t_el / dur, 0.0f, 1.0f);
        mel_in_st = -(1.2f + 2.2f * mel_scale) * (1.0f - u) * (1.0f - u);
    } else if (cfg->melisma_in == FL_VXP2_MEL_IN_GRACE_UP) {
        float dur = 0.045f + 0.045f * mel_scale;
        if (t_el < dur) {
            mel_in_st = -(1.0f + 1.5f * mel_scale);
        } else if (t_el < dur + 0.028f) {
            float u = (t_el - dur) / 0.028f;
            mel_in_st = -(1.0f + 1.5f * mel_scale) * (1.0f - u);
        }
    } else if (cfg->melisma_in == FL_VXP2_MEL_IN_GRACE_DN) {
        float dur = 0.045f + 0.045f * mel_scale;
        if (t_el < dur) {
            mel_in_st = +(1.0f + 1.5f * mel_scale);
        } else if (t_el < dur + 0.028f) {
            float u = (t_el - dur) / 0.028f;
            mel_in_st = +(1.0f + 1.5f * mel_scale) * (1.0f - u);
        }
    } else if (cfg->melisma_in == FL_VXP2_MEL_IN_TURN) {
        float dur = 0.16f + 0.12f * mel_scale;
        if (t_el < dur) {
            float u = t_el / dur;
            mel_in_st = (1.1f + 1.2f * mel_scale) * flm_sin_turns(u);
        }
    }

    float mel_out_st = 0.0f;
    float rel_vib_boost = 1.0f;
    float rel_falsetto_blend = 0.0f;
    if (!in->gate && cfg->melisma_out != FL_VXP2_MEL_OUT_OFF) {
        float rs = vs->rel_sec;
        if (cfg->melisma_out == FL_VXP2_MEL_OUT_FALL_OFF) {
            float u = flm_clampf(rs / (0.11f + 0.08f * mel_scale), 0.0f, 1.0f);
            mel_out_st = -(2.0f + 3.0f * mel_scale) * u;
        } else if (cfg->melisma_out == FL_VXP2_MEL_OUT_TRAILING_VIB) {
            rel_vib_boost = 1.0f + (0.65f + 1.15f * mel_scale) * flm_clampf(rs / 0.15f, 0.0f, 1.0f);
        } else if (cfg->melisma_out == FL_VXP2_MEL_OUT_FLIP_UP) {
            float u = flm_clampf(rs / 0.08f, 0.0f, 1.0f);
            mel_out_st = (2.2f + 2.8f * mel_scale) * u;
            rel_falsetto_blend = u;
        }
    }

    float hum = (float)cfg->humanize * (1.0f / 127.0f);
    if (cfg->poly_mode >= FL_VXP2_POLY_SATB && hum < 0.32f) {
        hum = 0.32f;
    }
    float det_cents = (vi > 0u) ? ((((float)(vi & 3u) - 1.5f) * 3.5f) * hum) : 0.0f;

    float vib_hz = (cfg->vib_rate > 0u)
                 ? (2.5f + 6.0f * ((float)cfg->vib_rate * (1.0f / 127.0f)))
                 : (5.1f + 1.5f * ((float)choir_p * (1.0f / 127.0f)));
    if (vi > 0u) {
        vib_hz *= (1.0f + (((float)(vi & 3u) - 1.5f) * 0.035f) * (0.3f + 0.7f * hum));
    }

    float vib_depth_st = (cfg->vib_depth > 0u)
                       ? ((float)cfg->vib_depth * (0.80f / 127.0f))
                       : ((float)choir_p * (0.28f / 127.0f));
    vib_depth_st += 0.40f * mw01;
    vib_depth_st *= rel_vib_boost;

    float vib_delay_sec = (cfg->vib_delay > 0u)
                        ? (0.01f + 0.85f * ((float)cfg->vib_delay * (1.0f / 127.0f)))
                        : ((cfg->vib_depth > 0u) ? 0.07f : 0.0f);
    float vib_tgt = (vib_delay_sec > 0.005f)
                  ? flm_clampf((t_el - vib_delay_sec) / (0.12f + 0.25f * vib_delay_sec), 0.0f, 1.0f)
                  : 1.0f;
    vib_tgt = vib_tgt * vib_tgt * (3.0f - 2.0f * vib_tgt);

    float tract_scl = (float)FL_VXP_TRACT_SCL[eff_tract] * (1.0f / 256.0f);
    float shft_scl  = 0.625f + 0.75f * (fshft_p * (1.0f / 127.0f));
    float total_scl = tract_scl * shft_scl;
    float bw_scl    = (float)FL_VXP_TRACT_BW[eff_tract] * (1.0f / 256.0f);
    float f0_est    = f0_base_hz * flm_exp2f((mel_in_st + mel_out_st) * (1.0f / 12.0f));

    float f_hz[5], bw_hz[5], f_w[5];
    static const float BASE_W[5] = { 1.00f, 0.76f, 0.52f, 0.24f, 0.10f };
    for (k = 0u; k < 5u; k++) {
        float f_sc = flm_clampf(f_target[k] * total_scl, 140.0f, fs * 0.42f);
        if (k == 0u && f_sc < f0_est * 1.08f) {
            f_sc = flm_clampf(f0_est * 1.08f, 140.0f, fs * 0.42f);
        }
        f_hz[k] = f_sc;
        bw_hz[k] = flm_clampf((float)FL_VXP_BASE_BW[k] * bw_scl, 28.0f, 650.0f);
        f_w[k] = BASE_W[k];
    }

    float vel01 = (float)vel_u8 * (1.0f / 127.0f);
    float env01 = flm_clampf((float)in->env_amp_q15 * (1.0f / 32768.0f), 0.0f, 1.0f);
    if (in->env_amp_q15 <= 0) {
        env01 = 1.0f;
    }
    float effort = 0.62f * vel01 + 0.38f * env01;

    float reg_oq = 0.54f, reg_ta = 0.045f, reg_tilt_hz = 2600.0f, reg_asp = 0.03f, reg_fry = 0.0f;
    float reg_gain = 1.0f, singers_boost = 0.15f;

    switch (reg) {
    case FL_VXP2_REG_CHEST:
        reg_oq = 0.42f - 0.05f * effort;
        reg_ta = 0.014f + 0.012f * (1.0f - effort);
        reg_tilt_hz = 4400.0f + 900.0f * effort;
        reg_asp = 0.015f;
        reg_gain = 0.86f;
        singers_boost = 0.28f;
        f_w[0] *= 1.12f;
        f_w[1] *= 1.06f;
        break;
    case FL_VXP2_REG_MIXED:
        reg_oq = 0.52f - 0.04f * effort;
        reg_ta = 0.034f + 0.016f * (1.0f - effort);
        reg_tilt_hz = 2750.0f + 650.0f * effort;
        reg_asp = 0.035f;
        reg_gain = 0.96f;
        singers_boost = 0.24f;
        break;
    case FL_VXP2_REG_HEAD:
        reg_oq = 0.64f;
        reg_ta = 0.072f + 0.018f * (1.0f - effort);
        reg_tilt_hz = 1520.0f + 350.0f * effort;
        reg_asp = 0.05f;
        reg_gain = 1.12f;
        singers_boost = 0.32f;
        f_w[0] *= 1.15f;
        f_w[1] *= 0.82f;
        break;
    case FL_VXP2_REG_FALSETTO:
        reg_oq = 0.80f;
        reg_ta = 0.125f;
        reg_tilt_hz = 780.0f + 220.0f * effort;
        reg_asp = 0.22f;
        reg_gain = 1.32f;
        singers_boost = 0.04f;
        f_w[0] *= 1.24f;
        f_w[1] *= 0.68f;
        f_w[2] *= 0.50f;
        break;
    case FL_VXP2_REG_FRY:
        reg_oq = 0.36f;
        reg_ta = 0.016f;
        reg_tilt_hz = 2050.0f + 500.0f * effort;
        reg_asp = 0.02f;
        reg_fry = 0.58f + 0.42f * ((float)growl_p * (1.0f / 127.0f));
        reg_gain = 0.90f;
        singers_boost = 0.14f;
        f_w[0] *= 1.18f;
        break;
    default:
        break;
    }

    if (rel_falsetto_blend > 0.01f) {
        reg_oq += rel_falsetto_blend * (0.80f - reg_oq);
        reg_ta += rel_falsetto_blend * (0.12f - reg_ta);
        reg_tilt_hz += rel_falsetto_blend * (850.0f - reg_tilt_hz);
        reg_asp += rel_falsetto_blend * (0.20f - reg_asp);
    }

    if (eff_tract == FL_VXT_ROBT || eff_tract == FL_VXT_CYBG) {
        reg_ta = 0.004f;
        reg_tilt_hz = 6500.0f;
    } else if (eff_tract == FL_VXT_SPECTR) {
        reg_asp += 0.14f;
        reg_tilt_hz *= 0.78f;
    }

    f_w[2] *= (1.0f + singers_boost);
    f_w[3] *= (1.0f + singers_boost * 1.15f);

    float gv = (cons_p >= 112) ? 0.0f
             : (cons_p > 76 ? flm_clampf(1.0f - (float)((cons_p - 76) * (cons_p - 76)) * 0.00080f, 0.0f, 1.0f) : 1.0f);
    float asp_base = reg_asp + (cons_p > 16 ? (float)(cons_p - 16) * (0.18f / 111.0f) : 0.0f);
    if (gv < 0.05f) {
        asp_base = 0.72f;
    }

    float eff_nasal = (eff_tract == FL_VXT_MONSTR) ? flm_clampf((float)(nasal_p + 44) * (1.0f / 127.0f), 0.0f, 1.0f)
                                                   : ((float)nasal_p * (1.0f / 127.0f));
    float nas_a1, nas_a2, nas_a3, nas_k;
    fl_vxp2_svf_coef((eff_tract == FL_VXT_MONSTR) ? 185.0f : 275.0f,
                     (eff_tract == FL_VXT_MONSTR) ? 95.0f : 72.0f,
                     fs, &nas_a1, &nas_a2, &nas_a3, &nas_k);

    float sib1_a1, sib1_a2, sib1_a3, sib1_k, sib2_a1, sib2_a2, sib2_a3, sib2_k;
    float sib1_fc = (artic == FL_VXP2_ARTIC_UNV_PLOS) ? 2400.0f : 4400.0f;
    float sib2_fc = (artic == FL_VXP2_ARTIC_UNV_PLOS) ? 950.0f  : 2700.0f;
    fl_vxp2_svf_coef(sib1_fc, sib1_fc * 0.32f, fs, &sib1_a1, &sib1_a2, &sib1_a3, &sib1_k);
    fl_vxp2_svf_coef(sib2_fc, sib2_fc * 0.40f, fs, &sib2_a1, &sib2_a2, &sib2_a3, &sib2_k);

    if (!vs->svf_primed) {
        for (k = 0u; k < 5u; k++) {
            vs->prev_f[k] = f_hz[k];
            vs->prev_k[k] = bw_hz[k];
            vs->prev_w[k] = f_w[k];
        }
        vs->svf_primed = 1u;
    }

    float fa1[5], fa2[5], fa3[5], fkq[5];
    for (k = 0u; k < 5u; k++) {
        float fm_hz = 0.5f * (vs->prev_f[k] + f_hz[k]);
        float bm_hz = 0.5f * (vs->prev_k[k] + bw_hz[k]);
        fl_vxp2_svf_coef(fm_hz, bm_hz, fs, &fa1[k], &fa2[k], &fa3[k], &fkq[k]);
    }
    float ch_a1, ch_a2, ch_a3, ch_k;
    fl_vxp2_svf_coef(f_hz[1], bw_hz[1] * 1.15f, fs, &ch_a1, &ch_a2, &ch_a3, &ch_k);

    float choir01 = (float)choir_p * (1.0f / 127.0f);
    float ch_det = 0.0012f + 0.0068f * choir01 + 0.0025f * hum;
    float rob_hz = (eff_tract == FL_VXT_ROBT)   ? 96.0f
                 : (eff_tract == FL_VXT_MONSTR) ? 34.0f
                 : (eff_tract == FL_VXT_SPECTR) ? 4.0f : 210.0f;
    float rob_dt = rob_hz * inv_fs;

    float pan_pos = 0.0f;
    if (cfg->poly_mode >= FL_VXP2_POLY_SATB) {
        float sec_pan = (in->note < 52u)  ? +0.62f
                      : (in->note <= 62u) ? +0.22f
                      : (in->note <= 71u) ? -0.22f
                      :                     -0.62f;
        float micro = ((float)(vi & 3u) - 1.5f) * 0.09f;
        float w = (cfg->stage_pan == 0u) ? 0.72f : ((float)cfg->stage_pan * (1.0f / 127.0f));
        pan_pos = flm_clampf((sec_pan + micro) * w, -0.95f, 0.95f);
    } else if (cfg->stage_pan > 0u) {
        float w = (float)cfg->stage_pan * (1.0f / 127.0f);
        float sgn = (vi & 1u) ? 1.0f : -1.0f;
        float spread = 0.25f + 0.55f * ((float)((vi >> 1) & 3u) * (1.0f / 3.0f));
        pan_pos = flm_clampf(sgn * spread * w, -0.92f, 0.92f);
    }
    float ang = (pan_pos + 1.0f) * 0.25f * FLM_PI;
    float pan_l = flm_cosf(ang) * 1.41421356f;
    float pan_r = flm_sinf(ang) * 1.41421356f;

    float inv_n = 1.0f / (float)n;
    float da = (amp1 - amp0) * inv_n;
    float voice_sc = (24000.0f / 32768.0f) * 1.15f * poly_comp;

    float g_sm = fl_tpt_smooth_G(85.0f, fs);
    float fof_dt1 = flm_clampf(f_hz[0] * inv_fs, 0.002f, 0.42f);
    float fof_dt2 = flm_clampf(f_hz[1] * inv_fs, 0.002f, 0.42f);

    /* Hoisted loop-invariant scalars */
    const float f0_dt_base = f0_base_hz * inv_fs;
    const float vib_inc    = vib_hz * inv_fs;
    const float drift_inc  = (0.65f + 0.8f * hum) * inv_fs;
    const float drift_amp  = 0.14f * hum;
    const float base_st    = mel_in_st + mel_out_st + det_cents * 0.01f;
    const float dt_ch1_mul = 1.0f + ch_det;
    const float dt_ch2_mul = 1.0f - ch_det;
    const float tilt_c_k   = -FLM_TAU * inv_fs;
    const float fry_amt    = (reg_fry > 0.0f) ? reg_fry : ((float)growl_p * (0.65f / 127.0f));
    const float fry_bias   = 0.18f * fry_amt;
    const float fry_drive  = 1.0f + 0.85f * fry_amt;
    const float growl_01   = (float)growl_p * (1.0f / 127.0f);
    const float sub_g_satb = (in->note < 40u) ? 0.0f : (in->note < 48u ? ((float)(in->note - 40u) * (1.0f / 8.0f)) : 1.0f);
    const int   use_choir  = (choir01 > 0.01f);
    const int   use_ot     = (eff_nasal > 0.45f && fshft_p != 64.0f);
    const float ot_mul     = (fshft_p > 64.0f)
                           ? flm_minf((float)((int32_t)(2.0f + (fshft_p - 64.0f) * (11.0f / 63.0f) + mw01 * 3.0f + 0.5f)), 13.0f)
                           : (0.5f + fshft_p * (0.5f / 64.0f));
    const float ot_qw      = (fshft_p > 64.0f) ? (0.48f + 0.34f * mw01) : 0.42f;
    const float ot_nas     = (eff_nasal - 0.42f);
    const float ot_sgn     = (vi & 1u) ? 0.28f : -0.28f;
    const float satb_sgn   = (vi & 1u) ? 0.14f : -0.14f;
    const float side_pan_s = ((vi & 1u) ? -0.16f : 0.16f) * (0.25f + 0.75f * choir01);
    const float c_str      = 0.45f + 0.55f * cons01;
    const int   has_artic  = (artic != FL_VXP2_ARTIC_NONE);
    const int   is_nas_art = (artic == FL_VXP2_ARTIC_NASAL);
    const int   is_liq_art = (artic == FL_VXP2_ARTIC_LIQUID);
    const float f1_nas_static = 1.0f - 0.26f * eff_nasal;
    const float nas_cons_mul  = flm_clampf(eff_nasal + 0.85f * (1.0f - u_cons), 0.0f, 1.0f);
    const float f1_nas_cons_ratio = (1.0f - 0.26f * nas_cons_mul) / f1_nas_static;
    const float liq_f3_mul = (0.45f + 0.55f * u_cons);
    const float tilt_pi6   = FLM_PI / 6.0f;

    /* 4-lane parallel formant SVF state & hoisted coefficients (F1..F4 SIMD, F5 scalar) */
    FL_ALIGN16 static const float FS_PAN[4] = { 0.0f, -0.22f, 0.22f, -0.35f };
    FL_ALIGN16 float fwk_a[4];
    fwk_a[0] = fkq[0] * f_w[0] * f1_nas_static;
    fwk_a[1] = fkq[1] * f_w[1];
    fwk_a[2] = fkq[2] * f_w[2];
    fwk_a[3] = fkq[3] * f_w[3];
    const fl_f32x4_t v_fa1   = fl_vloadu4(fa1);
    const fl_f32x4_t v_fa2   = fl_vloadu4(fa2);
    const fl_f32x4_t v_fa3   = fl_vloadu4(fa3);
    const fl_f32x4_t v_fwk   = fl_vload4(fwk_a);
    const fl_f32x4_t v_fspan = fl_vload4(FS_PAN);
    const fl_f32x4_t v_neg6  = fl_vsplat4(-6.0f);
    const fl_f32x4_t v_pos6  = fl_vsplat4(6.0f);
    fl_f32x4_t v_s1 = fl_vloadu4(vs->s1);
    fl_f32x4_t v_s2 = fl_vloadu4(vs->s2);
    float f5_s1 = vs->s1[4], f5_s2 = vs->s2[4];
    const float f5_a1 = fa1[4], f5_a2 = fa2[4], f5_a3 = fa3[4];
    const float f5_wk = fkq[4] * f_w[4];

    float tilt_cached = -1.0f;
    float tilt_g = 0.25f;
    float adaa_lx1 = vs->adaa_l_x1, adaa_rx1 = vs->adaa_r_x1;
    float adaa_lF1 = (float)fl_vxp2_tanh_F1_d((double)adaa_lx1);
    float adaa_rF1 = (float)fl_vxp2_tanh_F1_d((double)adaa_rx1);
    float dc_x = vs->dc_x, dc_y = vs->dc_y;
    float rms_env = vs->rms_env;

    /* Hoisted asymmetric ADAA constants for MONSTR/FRY */
    const int use_fry = (reg_fry > 0.001f || growl_p > 0);
    const int is_monstr = (eff_tract == FL_VXT_MONSTR);
    const float asym_b = is_monstr ? 0.20f : fry_bias;
    double fry_tb = 0.0, fry_inv_d0 = 1.0, fry_lb = 0.0, fry_F1_d = 0.0;
    float fry_x1 = vs->fry_x1;
    if (is_monstr || use_fry) {
        double bd = (double)flm_clampf(asym_b, -0.55f, 0.55f);
        fry_tb = tanh(bd);
        double d0 = 1.0 - fry_tb * fry_tb;
        if (d0 < 0.25) d0 = 0.25;
        fry_inv_d0 = 1.0 / d0;
        fry_lb = fl_vxp2_tanh_F1_d(bd);
        fry_F1_d = (fl_vxp2_tanh_F1_d((double)fry_x1 + bd) - fry_lb - fry_tb * (double)fry_x1) * fry_inv_d0;
    }

    /* Register-cached oscillator/filter state */
    float age_sec = vs->age_sec;
    float vib_env = vs->vib_env, vib_ph = vs->vib_ph;
    float drift_ph = vs->drift_ph, drift_g0 = vs->drift_g0, drift_g1 = vs->drift_g1;
    float pitch_st_cur = vs->pitch_st_cur;
    float ph = vs->ph, ph_ch1 = vs->ph_ch1, ph_ch2 = vs->ph_ch2;
    float ph_oct = vs->ph_oct, sub_ph = vs->sub_ph, rob_ph = vs->rob_ph, ot_ph = vs->ot_ph;
    float fof_p1 = vs->fof_p1, fof_p2 = vs->fof_p2, fof_e1 = vs->fof_e1, fof_e2 = vs->fof_e2;
    float tilt_lp = vs->tilt_lp, ch_lp = vs->ch_lp;
    float pink0 = vs->pink0, pink1 = vs->pink1, pink2 = vs->pink2, br_lp = vs->br_lp;
    uint32_t rng = vs->rng;

    fl_audio_ftz_state_t ftz = fl_audio_ftz_enter();

    for (i = 0u; i < n; i++) {
        age_sec += inv_fs;
        float samp_el = age_sec - vs->stagger_sec;
        if (samp_el < 0.0f) {
            continue;
        }

        vib_env += (vib_tgt - vib_env) * 0.0045f;
        vib_ph += vib_inc;
        if (vib_ph >= 1.0f) {
            vib_ph -= 1.0f;
        }
        float drift_st = fl_vxp2_perlin(&drift_ph, &drift_g0, &drift_g1,
                                        drift_inc, &rng) * drift_amp;

        float oq_cur   = fl_tpt_smooth_step(&vs->sm_oq, reg_oq, g_sm);
        float tilt_cur = fl_tpt_smooth_step(&vs->sm_tilt, reg_tilt_hz, g_sm);
        float te = flm_clampf(oq_cur, 0.25f, 0.88f);
        float tp = te * 0.65f;
        float ta = flm_clampf(reg_ta, 0.002f, 0.96f - te);
        float inv_tp    = 1.0f / tp;
        float inv_te    = 1.0f / te;
        float inv_te_tp = 1.0f / (te - tp);
        float inv_ta    = (ta > 1e-5f) ? (1.0f / ta) : 0.0f;
        float a_pos     = ((te - tp) + tilt_pi6 * ta) / (tp > 0.05f ? tp : 0.05f);

        if (flm_fabsf(tilt_cur - tilt_cached) > 4.0f) {
            tilt_g = flm_clampf(1.0f - fl_vxp2_fast_expf(tilt_c_k * tilt_cur), 0.02f, 0.85f);
            tilt_cached = tilt_cur;
        }

        FL_ALIGN16 float sp_in[4];
        FL_ALIGN16 float sp_out[4];

        float vib_st = fl_vxp2_sin_turns(vib_ph) * vib_depth_st * vib_env;
        float tgt_st = base_st + vib_st + drift_st;
        pitch_st_cur += (tgt_st - pitch_st_cur) * 0.065f;

        float dt = flm_clampf(f0_dt_base * fl_vxp2_fast_exp2f(pitch_st_cur * (1.0f / 12.0f)), 0.0004f, 0.42f);
        float prev_ph = ph;
        ph += dt;
        if (ph >= 1.0f) {
            ph -= 1.0f;
        }
        ph_ch1 += dt * dt_ch1_mul;
        if (ph_ch1 >= 1.0f) {
            ph_ch1 -= 1.0f;
        }
        ph_ch2 += dt * dt_ch2_mul;
        if (ph_ch2 >= 1.0f) {
            ph_ch2 -= 1.0f;
        }
        ph_oct += dt * 0.5f;
        if (ph_oct >= 1.0f) {
            ph_oct -= 1.0f;
        }
        sub_ph += 0.5f * dt;
        if (sub_ph >= 1.0f) {
            sub_ph -= 1.0f;
        }
        rob_ph += rob_dt;
        if (rob_ph >= 1.0f) {
            rob_ph -= 1.0f;
        }

        if (ph < prev_ph) {
            fof_e1 = 1.0f;
            fof_e2 = 1.0f;
            fof_p1 = 0.0f;
            fof_p2 = 0.0f;
        }
        fof_p1 += fof_dt1;
        if (fof_p1 >= 1.0f) {
            fof_p1 -= 1.0f;
        }
        fof_p2 += fof_dt2;
        if (fof_p2 >= 1.0f) {
            fof_p2 -= 1.0f;
        }
        fof_e1 *= 0.9924f;
        fof_e2 *= 0.9852f;

        /* Evaluate [fof_p1, fof_p2, glot_open_ph, sub_ph] via 1 SIMD sine call */
        sp_in[0] = fof_p1;
        sp_in[1] = fof_p2;
        sp_in[2] = (ph < te) ? (0.5f * ph * inv_te) : 0.0f;
        sp_in[3] = sub_ph;
        fl_vstore4(sp_out, fl_vsin_turns4(fl_vload4(sp_in)));

        float e0, e_side = 0.0f;
        if (use_choir) {
            FL_ALIGN16 float ph_a[4] = { ph, ph_ch1, ph_ch2, 0.0f };
            FL_ALIGN16 float ev_a[4];
            fl_vstore4(ev_a, fl_vxp2_lf_pulse4(fl_vload4(ph_a), dt, tp, te, ta, inv_tp, inv_te_tp, inv_ta, a_pos));
            float ch_m = 0.5f * (ev_a[1] + ev_a[2]);
            e0 = ev_a[0] + choir01 * 0.72f * (ch_m - ev_a[0]);
            e_side = (ev_a[1] - ev_a[2]) * choir01 * 0.5f;
        } else {
            e0 = fl_vxp2_lf_pulse_fast(ph, dt, tp, te, ta, inv_tp, inv_te_tp, inv_ta, a_pos);
        }
        if (cfg->poly_mode == FL_VXP2_POLY_SATB_OCT && sub_g_satb > 0.001f) {
            float ta_o = ta * 1.25f;
            float inv_tao = (ta_o > 1e-5f) ? (1.0f / ta_o) : 0.0f;
            float a_pos_o = ((te - tp) + tilt_pi6 * ta_o) / (tp > 0.05f ? tp : 0.05f);
            float eo = fl_vxp2_lf_pulse_fast(ph_oct, dt * 0.5f, tp, te, ta_o, inv_tp, inv_te_tp, inv_tao, a_pos_o) * sub_g_satb;
            e0 += 0.22f * eo;
            e_side += satb_sgn * eo;
        }
        if (use_ot) {
            float ot_dt = dt * ot_mul;
            if (ot_dt < 0.42f) {
                ot_ph += ot_dt;
                if (ot_ph >= 1.0f) {
                    ot_ph -= flm_floorf(ot_ph);
                }
                float e_b = fl_vxp2_sin_turns(ot_ph) * ot_nas * ot_qw;
                if (eff_tract == FL_VXT_BASS || eff_tract == FL_VXT_BARITN || eff_tract == FL_VXT_MONSTR) {
                    float sub_k = 0.24f * sp_out[3]
                                + 0.12f * fl_vxp2_sin_turns(sub_ph * (2.0f / 3.0f));
                    e_b += sub_k * ot_nas;
                }
                e0 += e_b;
                e_side += ot_sgn * e_b;
            }
        }

        tilt_lp += (e0 - tilt_lp) * tilt_g;
        ch_lp   += (e_side - ch_lp) * tilt_g;
        float glot = tilt_lp;

        if (eff_tract == FL_VXT_ROBT) {
            float sq = (ph < 0.28f) ? 0.72f : -0.28f;
            float rm = sq * fl_vxp2_sin_turns(rob_ph);
            glot = 0.30f * glot + 0.45f * sq + 0.25f * rm;
        } else if (eff_tract == FL_VXT_CYBG) {
            float saw = 1.0f - 2.0f * ph;
            float rm = saw * fl_vxp2_sin_turns(rob_ph);
            glot = 0.45f * glot + 0.25f * saw + 0.40f * rm;
        } else if (is_monstr) {
            float diplo = sp_out[3] * (0.5f + 0.25f * fl_vxp2_sin_turns(rob_ph));
            glot = fl_vxp2_asym_tanh_adaa1_hoisted(glot * 1.35f + diplo * (0.28f + 0.35f * growl_01),
                                                   0.20f, fry_tb, fry_inv_d0, fry_lb, &fry_x1, &fry_F1_d);
        }

        if (use_fry) {
            float sub_lf = fl_vxp2_lf_pulse_fast(sub_ph, 0.5f * dt, 0.42f, 0.64f, 0.04f,
                                                 1.0f / 0.42f, 1.0f / 0.22f, 25.0f, (0.22f + tilt_pi6 * 0.04f) / 0.42f);
            float creak_mod = 0.65f + 0.35f * sp_out[3];
            float combined = glot * creak_mod + fry_amt * 0.48f * sub_lf;
            if (is_monstr) {
                glot = flm_asym_tanh_adaa1(combined * fry_drive, fry_bias, &fry_x1, &vs->fry_F1) * 0.85f;
                fry_F1_d = (double)vs->fry_F1;
            } else {
                glot = fl_vxp2_asym_tanh_adaa1_hoisted(combined * fry_drive, fry_bias,
                                                       fry_tb, fry_inv_d0, fry_lb, &fry_x1, &fry_F1_d) * 0.85f;
            }
        }

        float voi_g = gv;
        float nz_w = fl_vxp2_bipo(&rng);
        pink0 = 0.99765f * pink0 + nz_w * 0.0990460f;
        pink1 = 0.96300f * pink1 + nz_w * 0.2965164f;
        pink2 = 0.57000f * pink2 + nz_w * 1.0526913f;
        float nz_pink = (pink0 + pink1 + pink2 + nz_w * 0.1848f) * 0.24f;
        br_lp += (nz_w - br_lp) * 0.35f;

        float cons_tract_inj = 0.0f;
        float sib_post_inj = 0.0f;
        float nasal_mul = eff_nasal;
        float voice_bar_lp = 0.0f;
        int in_cons = (has_artic && samp_el < cons_dur);

        if (in_cons) {
            if (is_nas_art) {
                float w_n = (1.0f - u_cons);
                nasal_mul = flm_clampf(eff_nasal + 0.85f * w_n, 0.0f, 1.0f);
            } else if (is_liq_art) {
                voi_g *= (0.78f + 0.22f * u_cons);
            } else if (artic == FL_VXP2_ARTIC_SIB) {
                float env_s = fl_vxp2_sin_turns(0.5f * u_cons);
                float lp1, bp1, lp2, bp2;
                fl_vxp2_svf_step(nz_w, sib1_a1, sib1_a2, sib1_a3, &vs->sib_s1, &vs->sib_s2, &lp1, &bp1);
                fl_vxp2_svf_step(nz_w, sib2_a1, sib2_a2, sib2_a3, &vs->sib2_s1, &vs->sib2_s2, &lp2, &bp2);
                sib_post_inj = (bp1 * sib1_k * 0.65f + bp2 * sib2_k * 0.35f) * env_s * c_str * 0.42f;
                voi_g *= flm_clampf((u_cons - 0.35f) / 0.65f, 0.0f, 1.0f);
            } else if (artic == FL_VXP2_ARTIC_UNV_PLOS) {
                if (u_cons < 0.15f) {
                    voi_g = 0.0f;
                } else if (u_cons < 0.32f) {
                    float b_u = (u_cons - 0.15f) / 0.17f;
                    float lp1, bp1, lp2, bp2;
                    fl_vxp2_svf_step(nz_w, sib1_a1, sib1_a2, sib1_a3, &vs->sib_s1, &vs->sib_s2, &lp1, &bp1);
                    fl_vxp2_svf_step(nz_w, sib2_a1, sib2_a2, sib2_a3, &vs->sib2_s1, &vs->sib2_s2, &lp2, &bp2);
                    cons_tract_inj = (bp1 * sib1_k * 0.6f + bp2 * sib2_k * 0.4f) * (1.0f - b_u) * c_str * 1.85f;
                    voi_g = 0.0f;
                } else {
                    float vot_u = (u_cons - 0.32f) / 0.68f;
                    cons_tract_inj = nz_pink * (1.0f - vot_u) * c_str * 0.85f;
                    voi_g *= vot_u;
                }
            } else if (artic == FL_VXP2_ARTIC_VOI_PLOS) {
                if (u_cons < 0.35f) {
                    voice_bar_lp = 1.0f - u_cons * 2.5f;
                } else if (u_cons < 0.52f) {
                    float b_u = (u_cons - 0.35f) / 0.17f;
                    float lp1, bp1;
                    fl_vxp2_svf_step(nz_w, sib2_a1, sib2_a2, sib2_a3, &vs->sib2_s1, &vs->sib2_s2, &lp1, &bp1);
                    cons_tract_inj = bp1 * sib2_k * (1.0f - b_u) * c_str * 0.95f;
                }
            } else if (artic == FL_VXP2_ARTIC_BREATHY) {
                cons_tract_inj = nz_pink * (1.0f - u_cons) * c_str * 0.80f;
                voi_g *= (0.35f + 0.65f * u_cons);
            }
        }

        float glot_open = sp_out[2];
        float asp = nz_pink * asp_base * (0.35f + 0.95f * glot_open);
        if (eff_tract == FL_VXT_SPECTR) {
            asp += (nz_w - br_lp) * (0.04f + 0.08f * cons01);
        }

        float x_in = glot * voi_g + asp + cons_tract_inj;
        if (voice_bar_lp > 0.01f) {
            x_in *= (1.0f - 0.65f * voice_bar_lp);
        }

        /* 4-lane SIMD parallel formant SVFs (F1..F4) + scalar F5 */
        fl_f32x4_t vx = fl_vsplat4(x_in);
        fl_f32x4_t v3 = fl_vsub4(vx, v_s2);
        fl_f32x4_t v1 = fl_vfma4(v_fa1, v_s1, fl_vmul4(v_fa2, v3));
        fl_f32x4_t v2 = fl_vfma4(v_fa2, v_s1, fl_vfma4(v_fa3, v3, v_s2));
        v_s1 = fl_vclamp4(fl_vsub4(fl_vadd4(v1, v1), v_s1), v_neg6, v_pos6);
        v_s2 = fl_vclamp4(fl_vsub4(fl_vadd4(v2, v2), v_s2), v_neg6, v_pos6);
        fl_f32x4_t v_fw = fl_vmul4(v1, v_fwk);
        if (in_cons && (is_nas_art || is_liq_art)) {
            FL_ALIGN16 float tmp_fw[4];
            fl_vstore4(tmp_fw, v_fw);
            if (is_nas_art) {
                tmp_fw[0] *= f1_nas_cons_ratio;
            }
            if (is_liq_art) {
                tmp_fw[2] *= liq_f3_mul;
            }
            v_fw = fl_vload4(tmp_fw);
        }

        float f5_v3 = x_in - f5_s2;
        float f5_v1 = f5_a1 * f5_s1 + f5_a2 * f5_v3;
        float f5_v2 = f5_s2 + f5_a2 * f5_s1 + f5_a3 * f5_v3;
        f5_s1 = flm_clampf(2.0f * f5_v1 - f5_s1, -6.0f, 6.0f);
        f5_s2 = flm_clampf(2.0f * f5_v2 - f5_s2, -6.0f, 6.0f);

        float form_sum = fl_vhsum4(v_fw) + f5_v1 * f5_wk;
        float form_side = fl_vhsum4(fl_vmul4(v_fw, v_fspan));

        float fof_sk = (fof_e1 > 0.90f) ? (1.0f - (fof_e1 - 0.90f) * 10.0f) : 1.0f;
        float fof1 = sp_out[0] * fof_e1 * fof_sk * 0.16f;
        float fof2 = sp_out[1] * fof_e2 * fof_sk * 0.09f;
        float fof_mix = (fof1 + fof2) * voi_g;
        if (eff_tract == FL_VXT_BARITN || eff_tract == FL_VXT_CONTRL) {
            fof_mix += fof1 * 0.45f * voi_g;
        } else if (eff_tract == FL_VXT_SPECTR && fof_dt2 < 0.22f) {
            fof_mix += fl_vxp2_sin_turns(fof_p2 * 2.0f) * fof_e2 * fof_sk
                     * (0.5f + 0.5f * fl_vxp2_sin_turns(rob_ph)) * 0.14f * voi_g;
        }

        float nas_out = 0.0f;
        if (nasal_mul > 0.005f) {
            float nlp, nbp;
            fl_vxp2_svf_step(x_in, nas_a1, nas_a2, nas_a3, &vs->nas_s1, &vs->nas_s2, &nlp, &nbp);
            nas_out = nbp * nas_k * nasal_mul * 0.48f;
        }

        float y_post = (form_sum * 0.56f + fof_mix * 0.36f + nas_out + sib_post_inj) * reg_gain;

        rms_env += 0.00120f * (y_post * y_post - rms_env);
        float rms_cur = flm_sqrtf(rms_env > 1e-6f ? rms_env : 1e-6f);
        float norm_g = flm_clampf(0.39f / (0.065f + rms_cur), 0.72f, 2.60f);
        float y_mono = y_post * norm_g;

        float side_v = form_side * side_pan_s;
        if (use_choir) {
            float clp, cbp;
            fl_vxp2_svf_step(ch_lp * voi_g, ch_a1, ch_a2, ch_a3, &vs->ch_s1, &vs->ch_s2, &clp, &cbp);
            side_v += cbp * ch_k * 0.35f;
        }
        side_v *= norm_g * 0.48f;

        float dc_out = y_mono - dc_x + 0.9915f * dc_y;
        dc_x = y_mono;
        dc_y = dc_out;

        float in_l = dc_out * pan_l + side_v;
        float in_r = dc_out * pan_r - side_v;

        float sat_l, sat_r;
        fl_vxp2_tanh_adaa1_pair(in_l * 1.60f, in_r * 1.60f,
                                &adaa_lx1, &adaa_lF1, &adaa_rx1, &adaa_rF1, &sat_l, &sat_r);
        sat_l *= 0.54f;
        sat_r *= 0.54f;

        float amp = (amp0 + da * (float)i) * voice_sc;
        out_l[i] += flm_clampf(sat_l * amp, -0.92f, 0.92f);
        out_r[i] += flm_clampf(sat_r * amp, -0.92f, 0.92f);
    }

    fl_audio_ftz_leave(ftz);

    vs->age_sec = age_sec;
    vs->vib_env = vib_env; vs->vib_ph = vib_ph;
    vs->drift_ph = drift_ph; vs->drift_g0 = drift_g0; vs->drift_g1 = drift_g1;
    vs->pitch_st_cur = pitch_st_cur;
    vs->ph = ph; vs->ph_ch1 = ph_ch1; vs->ph_ch2 = ph_ch2;
    vs->ph_oct = ph_oct; vs->sub_ph = sub_ph; vs->rob_ph = rob_ph; vs->ot_ph = ot_ph;
    vs->fof_p1 = fof_p1; vs->fof_p2 = fof_p2; vs->fof_e1 = fof_e1; vs->fof_e2 = fof_e2;
    vs->tilt_lp = fl_vxp2_flushf(tilt_lp);
    vs->ch_lp   = fl_vxp2_flushf(ch_lp);
    vs->pink0   = fl_vxp2_flushf(pink0);
    vs->pink1   = fl_vxp2_flushf(pink1);
    vs->pink2   = fl_vxp2_flushf(pink2);
    vs->br_lp   = fl_vxp2_flushf(br_lp);
    vs->rng = rng;
    vs->fry_x1 = fry_x1;
    vs->fry_F1 = (float)fry_F1_d;

    fl_vstoreu4(vs->s1, v_s1);
    fl_vstoreu4(vs->s2, v_s2);
    vs->s1[4] = f5_s1;
    vs->s2[4] = f5_s2;
    vs->adaa_l_x1 = adaa_lx1;
    vs->adaa_r_x1 = adaa_rx1;
    vs->adaa_l_F1 = adaa_lF1;
    vs->adaa_r_F1 = adaa_rF1;
    vs->dc_x = fl_vxp2_flushf(dc_x);
    vs->dc_y = fl_vxp2_flushf(dc_y);
    vs->rms_env = rms_env;

    for (k = 0u; k < 5u; k++) {
        vs->prev_f[k] = f_hz[k];
        vs->prev_k[k] = bw_hz[k];
        vs->prev_w[k] = f_w[k];
        vs->s1[k] = fl_vxp2_flushf(vs->s1[k]);
        vs->s2[k] = fl_vxp2_flushf(vs->s2[k]);
    }
    vs->nas_s1  = fl_vxp2_flushf(vs->nas_s1);
    vs->nas_s2  = fl_vxp2_flushf(vs->nas_s2);
    vs->sib_s1  = fl_vxp2_flushf(vs->sib_s1);
    vs->sib_s2  = fl_vxp2_flushf(vs->sib_s2);
    vs->sib2_s1 = fl_vxp2_flushf(vs->sib2_s1);
    vs->sib2_s2 = fl_vxp2_flushf(vs->sib2_s2);
    vs->ch_s1   = fl_vxp2_flushf(vs->ch_s1);
    vs->ch_s2   = fl_vxp2_flushf(vs->ch_s2);
}

/* Standalone convenience wrapper for pure zero-GPL callers. */
static inline void fl_vxp2_render_f32(fl_vxp2_voice_t *vs, const fl_vxp2_cfg_t *cfg,
                                      const fl_orig_voice_in_t *in,
                                      float *out_l, float *out_r, uint32_t frames)
{
    if (!vs || !in || !out_l || !out_r || frames == 0u) {
        return;
    }
    float pm = (in->pitch_mul > 0.0f) ? in->pitch_mul : 1.0f;
    float f0 = (in->freq_hz > 0.0f ? in->freq_hz : 220.0f) * pm;
    float amp = (in->env_amp_q15 > 0) ? ((float)in->env_amp_q15 * (1.0f / 32768.0f)) : (in->vel > 0.0f ? in->vel : 0.8f);
    fl_vxp2_render_core(vs, cfg, in, f0, amp, amp, 0.0f, 1u, 0u, 0u, out_l, out_r, frames);
}

#ifdef __cplusplus
}
#endif

#endif /* FL_ORIG_VOXPRO_KERNEL_H */
