/* SPDX-License-Identifier: MPL-2.0 OR GPL-3.0-only */
/* FL-Provenance: ORIGINAL_SOLO_AUTHORED */
/* Pure C11 multi-instance kernel: #73 TEXTURA
 * Procedural Biome, Nature, Foley & Harmonic Soundscape Synthesizer (8 biomes, 3 layers).
 * Zero dependency on core.h, dsp_float.h, or any GPL shell; zero static globals. */
#ifndef FL_ORIG_TEXTURA_KERNEL_H
#define FL_ORIG_TEXTURA_KERNEL_H

#include "../fl_orig_dsp.h"

#ifdef __cplusplus
extern "C" {
#endif

#define FL_TX_EV_SLOTS 6u
#define FL_TX_MODES    6u

enum {
    FL_TX_BIOME_RAIN = 0,
    FL_TX_BIOME_STORM,
    FL_TX_BIOME_WIND,
    FL_TX_BIOME_FIRE,
    FL_TX_BIOME_STREAM,
    FL_TX_BIOME_OCEAN,
    FL_TX_BIOME_FOREST,
    FL_TX_BIOME_URBAN,
    FL_TX_BIOME_N
};

enum {
    FL_TX_EV_NONE = 0,
    FL_TX_EV_BUBBLE,
    FL_TX_EV_CRACKLE,
    FL_TX_EV_SNAP,
    FL_TX_EV_LEAF_TIN,
    FL_TX_EV_THUMP,
    FL_TX_EV_CHIME,
    FL_TX_EV_GUST,
    FL_TX_EV_FOAM,
    FL_TX_EV_HUM,
    FL_TX_EV_SHIMMER,
    FL_TX_EV_DROPLET
};

typedef struct {
    float    ph, inc, dinc, env, att, dec;
    float    bp_s1, bp_s2, pan_l, pan_r, amp;
    uint8_t  type;
    uint8_t  rsv[3];
} fl_tx_ev_t;

typedef struct {
    uint32_t         rng_l, rng_r;
    float            pk_l[3], pk_r[3];
    float            perlin_ph[3], perlin_g0[3], perlin_g1[3];
    float            perlin_r_ph[2], perlin_r_g0[2], perlin_r_g1[2];
    float            brown_l, brown_r;
    float            swell_ph, wind_ph;
    float            shear1_s1_l, shear1_s2_l, shear1_s1_r, shear1_s2_r;
    float            shear2_s1_l, shear2_s2_l, shear2_s1_r, shear2_s2_r;
    float            sub_lp_l, sub_lp_r;
    float            halo_ph[4];
    float            velvet_cnt, velvet_hold_l, velvet_hold_r;
    float            ev_timer;
    fl_tx_ev_t       ev[FL_TX_EV_SLOTS];
    float            mod_s1_l[FL_TX_MODES], mod_s2_l[FL_TX_MODES];
    float            mod_s1_r[FL_TX_MODES], mod_s2_r[FL_TX_MODES];
    flm_tpt_smooth_t sm_dens, sm_tone, sm_atmos, sm_bright, sm_reso, sm_motion, sm_spread;
    float            dc_x_l, dc_y_l, dc_x_r, dc_y_r;
    float            adaa_l_x1, adaa_l_F1, adaa_r_x1, adaa_r_F1;
    uint8_t          biome, inited, rsv[2];
} fl_tx_voice_t;

typedef struct {
    float bed_pink_w, bed_brown_w, bed_velvet_w;
    float shear1_hz, shear1_span, shear1_k;
    float shear2_hz, shear2_span, shear2_k;
    float gust_hz, swell_hz, swell_depth;
    float ev_base_hz, ev_gain, res_gain, norm_gain;
    float mode_hz[FL_TX_MODES];
} fl_tx_biome_cfg_t;

static const fl_tx_biome_cfg_t FL_TX_BIOMES[FL_TX_BIOME_N] = {
    { 0.74f, 0.30f, 0.08f,  360.0f, 460.0f, 1.15f, 1850.0f, 2200.0f, 1.25f, 0.28f, 0.14f, 0.24f, 28.0f, 1.15f, 0.85f, 1.48f, { 220.0f, 440.0f, 780.0f, 1320.0f, 2400.0f, 4100.0f } },
    { 0.62f, 0.56f, 0.06f,  190.0f, 340.0f, 0.90f, 1250.0f, 1900.0f, 0.85f, 0.44f, 0.19f, 0.44f, 22.0f, 1.15f, 0.82f, 0.98f, {  72.0f, 135.0f, 290.0f,  620.0f, 1480.0f, 3100.0f } },
    { 0.80f, 0.38f, 0.00f,  280.0f, 620.0f, 0.64f, 1100.0f, 2400.0f, 0.55f, 0.36f, 0.16f, 0.48f, 11.0f, 0.95f, 0.96f, 1.68f, { 165.0f, 310.0f, 560.0f,  980.0f, 1850.0f, 3400.0f } },
    { 0.58f, 0.52f, 0.26f,  210.0f, 260.0f, 1.10f, 1600.0f, 2100.0f, 0.95f, 0.65f, 0.32f, 0.34f, 30.0f, 1.25f, 0.76f, 1.18f, {  95.0f, 210.0f, 470.0f, 1150.0f, 2600.0f, 5200.0f } },
    { 0.62f, 0.28f, 0.32f,  460.0f, 540.0f, 0.92f, 2150.0f, 1800.0f, 0.90f, 0.52f, 0.26f, 0.24f, 34.0f, 1.25f, 0.92f, 1.50f, { 280.0f, 510.0f, 890.0f, 1450.0f, 2300.0f, 3800.0f } },
    { 0.64f, 0.62f, 0.00f,  145.0f, 420.0f, 0.95f, 1380.0f, 2600.0f, 1.05f, 0.22f, 0.13f, 0.52f, 15.0f, 0.95f, 0.80f, 1.02f, {  58.0f, 118.0f, 240.0f,  540.0f, 1280.0f, 2900.0f } },
    { 0.66f, 0.34f, 0.03f,  320.0f, 380.0f, 1.00f, 1700.0f, 1600.0f, 0.82f, 0.30f, 0.15f, 0.30f, 24.0f, 1.20f, 0.96f, 1.44f, { 261.6f, 392.0f, 523.3f,  659.3f,  784.0f, 1174.7f } },
    { 0.60f, 0.52f, 0.015f, 160.0f, 300.0f, 0.78f, 1950.0f, 2400.0f, 0.72f, 0.25f, 0.18f, 0.28f, 20.0f, 1.10f, 0.92f, 1.14f, {  64.0f, 128.0f, 320.0f,  960.0f, 2150.0f, 4800.0f } }
};

static const float FL_TX_PENTATONIC[8] = { 1.0f, 1.125f, 1.25f, 1.5f, 1.666667f, 2.0f, 2.5f, 3.0f };
static const float FL_TX_HARMONIC_RATIOS[FL_TX_MODES] = { 1.0f, 1.5f, 2.0f, 2.5f, 3.0f, 4.0f };

static inline float fl_tx_flushf(float x) { return (!(x >= -16.0f && x <= 16.0f)) ? 0.0f : flm_flush(x); }
static inline uint32_t fl_tx_rng(uint32_t *s)
{
    uint32_t x = *s ? *s : 0x54455854u;
    x ^= x << 13; x ^= x >> 17; x ^= x << 5;
    *s = x;
    return x;
}
static inline float fl_tx_uni(uint32_t *s) { return (float)(fl_tx_rng(s) >> 8) * (1.0f / 16777216.0f); }
static inline float fl_tx_bipo(uint32_t *s) { return fl_tx_uni(s) * 2.0f - 1.0f; }
static inline float fl_tx_fade5(float t) { return t * t * t * (t * (t * 6.0f - 15.0f) + 10.0f); }

static inline float fl_tx_perlin_step(float *ph, float *g0, float *g1, float inc, uint32_t *rng)
{
    float p = *ph + inc;
    while (p >= 1.0f) { p -= 1.0f; *g0 = *g1; *g1 = fl_tx_bipo(rng); }
    *ph = p;
    float u = fl_tx_fade5(p);
    float a = (*g0) * p;
    float b = (*g1) * (p - 1.0f);
    return (a + u * (b - a)) * 1.85f;
}

static inline float fl_tx_sin_turns_fast(float ph)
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

static inline fl_f32x4_t fl_tx_vcos_turns4(fl_f32x4_t ph)
{
    return fl_vsin_turns4(fl_vadd4(ph, fl_vsplat4(0.25f)));
}

static inline float fl_tx_fast_tanh_scalar(float x)
{
    if (x >= 4.5f) return 1.0f;
    if (x <= -4.5f) return -1.0f;
    float x2 = x * x;
    return (x * (945.0f + x2 * (105.0f + x2))) / (945.0f + x2 * (420.0f + 15.0f * x2));
}

/* 4-lane F1(x) = |x| + log1p(exp(-2|x|)) - ln(2) using fast float32 exp + artanh log1p. */
static inline fl_f32x4_t fl_tx_tanh_F1_4(fl_f32x4_t x)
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

static inline float fl_tx_tanh_adaa1_with_F1(float x, float Fx, float *x1, float *F1_prev)
{
    float dx = x - *x1;
    float y;
    if (flm_fabsf(dx) < 2e-2f) {
        y = fl_tx_fast_tanh_scalar(0.5f * (x + *x1));
    } else {
        y = (Fx - *F1_prev) / dx;
        if (y > 1.0f) y = 1.0f;
        else if (y < -1.0f) y = -1.0f;
    }
    *x1 = x;
    *F1_prev = Fx;
    return y;
}

/* Cached-F1 ADAA1 tanh (zero double libm; preserves Parker et al. 2016 continuous antiderivative). */
static inline float fl_tx_tanh_adaa1(float x, float *x1, float *F1_prev)
{
    FL_ALIGN16 float fa[4] = {0.0f, 0.0f, 0.0f, 0.0f};
    fl_vstore4(fa, fl_tx_tanh_F1_4(fl_vsplat4(x)));
    return fl_tx_tanh_adaa1_with_F1(x, fa[0], x1, F1_prev);
}

/* Exact trig-identity TPT SVF coefficients (zero tanf calls):
 *   a1 = c^2 / (1 + k*s*c), a2 = s*c / (1 + k*s*c), a3 = s^2 / (1 + k*s*c) */
static inline void fl_tx_svf_coef(float fc_hz, float k, float inv_fs, float *a1, float *a2, float *a3)
{
    float fc = flm_clampf(fc_hz, 24.0f, 0.42f / inv_fs);
    float ph = 0.5f * fc * inv_fs;
    float s = fl_tx_sin_turns_fast(ph);
    float c = fl_tx_sin_turns_fast(ph + 0.25f);
    float sc = s * c;
    float inv_d = 1.0f / (1.0f + k * sc);
    *a1 = (c * c) * inv_d;
    *a2 = sc * inv_d;
    *a3 = (s * s) * inv_d;
}

static inline void fl_tx_svf_coef4(fl_f32x4_t fc_hz, fl_f32x4_t k, float inv_fs,
                                   fl_f32x4_t *a1, fl_f32x4_t *a2, fl_f32x4_t *a3)
{
    fl_f32x4_t fc = fl_vclamp4(fc_hz, fl_vsplat4(24.0f), fl_vsplat4(0.42f / inv_fs));
    fl_f32x4_t ph = fl_vmul4(fc, fl_vsplat4(0.5f * inv_fs));
    fl_f32x4_t s = fl_vsin_turns4(ph);
    fl_f32x4_t c = fl_tx_vcos_turns4(ph);
    fl_f32x4_t sc = fl_vmul4(s, c);
    fl_f32x4_t inv_d = fl_vdiv4(fl_vsplat4(1.0f), fl_vfma4(k, sc, fl_vsplat4(1.0f)));
    *a1 = fl_vmul4(fl_vmul4(c, c), inv_d);
    *a2 = fl_vmul4(sc, inv_d);
    *a3 = fl_vmul4(fl_vmul4(s, s), inv_d);
}

static inline void fl_tx_svf_step4(fl_f32x4_t x, fl_f32x4_t a1, fl_f32x4_t a2, fl_f32x4_t a3,
                                   fl_f32x4_t *s1, fl_f32x4_t *s2,
                                   fl_f32x4_t *lp, fl_f32x4_t *bp)
{
    const fl_f32x4_t v_lo = fl_vsplat4(-12.0f);
    const fl_f32x4_t v_hi = fl_vsplat4(12.0f);
    const fl_f32x4_t v_2  = fl_vsplat4(2.0f);
    fl_f32x4_t v3 = fl_vsub4(x, *s2);
    fl_f32x4_t v1 = fl_vfma4(a1, *s1, fl_vmul4(a2, v3));
    fl_f32x4_t v2 = fl_vfma4(a2, *s1, fl_vfma4(a3, v3, *s2));
    *s1 = fl_vclamp4(fl_vsub4(fl_vmul4(v_2, v1), *s1), v_lo, v_hi);
    *s2 = fl_vclamp4(fl_vsub4(fl_vmul4(v_2, v2), *s2), v_lo, v_hi);
    *bp = v1;
    *lp = v2;
}

static inline void fl_tx_svf_step(float x, float a1, float a2, float a3, float *s1, float *s2, float *lp, float *bp)
{
    float v3 = x - *s2;
    float v1 = a1 * (*s1) + a2 * v3;
    float v2 = (*s2) + a2 * (*s1) + a3 * v3;
    *s1 = flm_clampf(2.0f * v1 - (*s1), -12.0f, 12.0f);
    *s2 = flm_clampf(2.0f * v2 - (*s2), -12.0f, 12.0f);
    *bp = v1; *lp = v2;
}

static inline void fl_tx_spawn_event(fl_tx_voice_t *vs, uint32_t biome, float f0_hz, float tone_trk,
                                     float bright01, float spread01, float inv_fs)
{
    uint32_t i, slot = 0u;
    float min_env = 1e9f;
    int found_free = 0;
    for (i = 0u; i < FL_TX_EV_SLOTS; i++) {
        if (vs->ev[i].type == FL_TX_EV_NONE || vs->ev[i].env < 1e-4f) {
            slot = i; found_free = 1; break;
        }
        if (vs->ev[i].env < min_env) { min_env = vs->ev[i].env; slot = i; }
    }
    if (!found_free && min_env > 0.05f) return;

    fl_tx_ev_t *e = &vs->ev[slot];
    float r_type = fl_tx_uni(&vs->rng_l);
    float r_pitch = fl_tx_uni(&vs->rng_r);
    float r_pan = fl_tx_bipo(&vs->rng_l);
    float r_amp = 0.65f + 0.55f * fl_tx_uni(&vs->rng_r);
    uint8_t etype = FL_TX_EV_LEAF_TIN;
    switch (biome) {
    case FL_TX_BIOME_RAIN:   etype = (r_type < 0.58f) ? FL_TX_EV_DROPLET : (r_type < 0.90f ? FL_TX_EV_LEAF_TIN : (r_type < 0.97f ? FL_TX_EV_SNAP : FL_TX_EV_BUBBLE)); break;
    case FL_TX_BIOME_STORM:  etype = (r_type < 0.42f) ? FL_TX_EV_DROPLET : (r_type < 0.66f ? FL_TX_EV_GUST : (r_type < 0.84f ? FL_TX_EV_THUMP : FL_TX_EV_SNAP)); break;
    case FL_TX_BIOME_WIND:   etype = (r_type < 0.72f) ? FL_TX_EV_GUST : (r_type < 0.90f ? FL_TX_EV_SHIMMER : FL_TX_EV_CHIME); break;
    case FL_TX_BIOME_FIRE:   etype = (r_type < 0.62f) ? FL_TX_EV_CRACKLE : (r_type < 0.90f ? FL_TX_EV_SNAP : FL_TX_EV_THUMP); break;
    case FL_TX_BIOME_STREAM: etype = (r_type < 0.52f) ? FL_TX_EV_DROPLET : (r_type < 0.74f ? FL_TX_EV_FOAM : (r_type < 0.88f ? FL_TX_EV_LEAF_TIN : FL_TX_EV_BUBBLE)); break;
    case FL_TX_BIOME_OCEAN:  etype = (r_type < 0.58f) ? FL_TX_EV_FOAM : (r_type < 0.84f ? FL_TX_EV_THUMP : FL_TX_EV_DROPLET); break;
    case FL_TX_BIOME_FOREST: etype = (r_type < 0.46f) ? FL_TX_EV_SHIMMER : (r_type < 0.74f ? FL_TX_EV_CHIME : (r_type < 0.90f ? FL_TX_EV_GUST : FL_TX_EV_SNAP)); break;
    default:                 etype = (r_type < 0.52f) ? FL_TX_EV_HUM : (r_type < 0.76f ? FL_TX_EV_CHIME : (r_type < 0.90f ? FL_TX_EV_THUMP : FL_TX_EV_GUST)); break;
    }

    float pan_turn = (r_pan * spread01 + 1.0f) * 0.125f;
    e->pan_l = flm_sin_turns(0.25f - pan_turn);
    e->pan_r = flm_sin_turns(pan_turn);
    e->type = etype; e->ph = 0.0f; e->bp_s1 = 0.0f; e->bp_s2 = 0.0f; e->env = 1.0f;

    float bright_scale = 0.55f + 1.15f * bright01;
    float f_mus = f0_hz * FL_TX_PENTATONIC[(uint32_t)(r_pitch * 7.99f) & 7u];

    if (etype == FL_TX_EV_BUBBLE) {
        float f_nat = (420.0f + 1280.0f * r_pitch * r_pitch) * bright_scale;
        float f_use = f_nat + tone_trk * (flm_clampf(f_mus * 2.0f, 180.0f, 6400.0f) - f_nat);
        float dur_s = 0.010f + 0.018f * fl_tx_uni(&vs->rng_l);
        e->inc = flm_clampf(f_use * inv_fs, 0.002f, 0.30f);
        e->dinc = 1.0f + (0.14f + 0.16f * (1.0f - tone_trk * 0.6f)) * inv_fs / (dur_s * 1.6f);
        e->att = 0.12f; e->dec = flm_expf(-1.0f / (dur_s / inv_fs)); e->amp = 0.20f * r_amp;
    } else if (etype == FL_TX_EV_DROPLET) {
        float dur_s = 0.005f + 0.013f * fl_tx_uni(&vs->rng_l);
        e->inc = flm_clampf((1200.0f + 3400.0f * r_pitch) * bright_scale * inv_fs, 0.01f, 0.36f);
        e->dinc = 1.0f; e->att = 0.22f; e->dec = flm_expf(-1.0f / (dur_s / inv_fs)); e->amp = 0.48f * r_amp;
    } else if (etype == FL_TX_EV_CRACKLE) {
        float dur_s = 0.004f + 0.014f * fl_tx_uni(&vs->rng_l);
        e->inc = flm_clampf((1400.0f + 4200.0f * r_pitch) * bright_scale * inv_fs, 0.01f, 0.38f);
        e->dinc = 1.0f; e->att = 0.35f; e->dec = flm_expf(-1.0f / (dur_s / inv_fs)); e->amp = 0.72f * r_amp;
    } else if (etype == FL_TX_EV_SNAP) {
        float dur_s = 0.006f + 0.018f * fl_tx_uni(&vs->rng_l);
        e->inc = flm_clampf((850.0f + 2600.0f * r_pitch) * bright_scale * inv_fs, 0.008f, 0.35f);
        e->dinc = 0.9995f; e->att = 0.30f; e->dec = flm_expf(-1.0f / (dur_s / inv_fs)); e->amp = 0.62f * r_amp;
    } else if (etype == FL_TX_EV_LEAF_TIN) {
        float f_nat = (650.0f + 3200.0f * r_pitch) * bright_scale;
        float f_use = f_nat + tone_trk * (flm_clampf(f_mus * 2.0f, 220.0f, 6500.0f) - f_nat);
        float dur_s = 0.008f + 0.026f * fl_tx_uni(&vs->rng_l);
        e->inc = flm_clampf(f_use * inv_fs, 0.005f, 0.36f);
        e->dinc = 1.0f; e->att = 0.18f; e->dec = flm_expf(-1.0f / (dur_s / inv_fs)); e->amp = 0.56f * r_amp;
    } else if (etype == FL_TX_EV_THUMP) {
        float f_nat = 44.0f + 56.0f * r_pitch;
        float f_use = f_nat + tone_trk * (flm_clampf(f0_hz * 0.5f, 34.0f, 180.0f) - f_nat);
        float dur_s = 0.14f + 0.26f * fl_tx_uni(&vs->rng_l);
        e->inc = flm_clampf(f_use * inv_fs, 0.0006f, 0.04f);
        e->dinc = 1.0f - 0.35f * inv_fs / dur_s; e->att = 0.015f; e->dec = flm_expf(-1.0f / (dur_s / inv_fs)); e->amp = 0.78f * r_amp;
    } else if (etype == FL_TX_EV_GUST) {
        float f_nat = (180.0f + 620.0f * r_pitch) * bright_scale;
        float f_use = f_nat + tone_trk * (flm_clampf(f_mus, 110.0f, 2400.0f) - f_nat);
        float dur_s = 0.14f + 0.24f * fl_tx_uni(&vs->rng_l);
        e->inc = flm_clampf(f_use * inv_fs, 0.002f, 0.18f);
        e->dinc = 1.0f + (0.14f * fl_tx_bipo(&vs->rng_r)) * inv_fs / dur_s;
        e->att = 0.01f; e->dec = flm_expf(-1.0f / (dur_s / inv_fs)); e->amp = 0.36f * r_amp;
    } else if (etype == FL_TX_EV_FOAM) {
        float f_nat = (280.0f + 920.0f * r_pitch) * bright_scale;
        float f_use = f_nat + tone_trk * (flm_clampf(f_mus * 1.5f, 140.0f, 3200.0f) - f_nat);
        float dur_s = 0.16f + 0.28f * fl_tx_uni(&vs->rng_l);
        e->inc = flm_clampf(f_use * inv_fs, 0.003f, 0.22f);
        e->dinc = 1.0f - 0.16f * inv_fs / dur_s; e->att = 0.01f; e->dec = flm_expf(-1.0f / (dur_s / inv_fs)); e->amp = 0.32f * r_amp;
    } else if (etype == FL_TX_EV_HUM) {
        float f_nat = (90.0f + 240.0f * r_pitch) * (0.75f + 0.50f * bright01);
        float f_use = f_nat + tone_trk * (flm_clampf(f_mus, 65.0f, 1600.0f) - f_nat);
        float dur_s = 0.14f + 0.24f * fl_tx_uni(&vs->rng_l);
        e->inc = flm_clampf(f_use * inv_fs, 0.0012f, 0.12f);
        e->dinc = 1.0f; e->att = 0.008f; e->dec = flm_expf(-1.0f / (dur_s / inv_fs)); e->amp = 0.36f * r_amp;
    } else if (etype == FL_TX_EV_SHIMMER) {
        float f_nat = (480.0f + 1250.0f * r_pitch) * bright_scale;
        float f_use = f_nat + tone_trk * (flm_clampf(f_mus * 2.0f, 220.0f, 4200.0f) - f_nat);
        float dur_s = 0.11f + 0.20f * fl_tx_uni(&vs->rng_l);
        e->inc = flm_clampf(f_use * inv_fs, 0.004f, 0.24f);
        e->dinc = 1.0f + (0.08f * fl_tx_bipo(&vs->rng_r)) * inv_fs / dur_s;
        e->att = 0.01f; e->dec = flm_expf(-1.0f / (dur_s / inv_fs)); e->amp = 0.34f * r_amp;
    } else {
        float f_nat = (380.0f + 980.0f * r_pitch) * bright_scale;
        float f_use = f_nat + tone_trk * (flm_clampf(f_mus * 2.0f, 160.0f, 5200.0f) - f_nat);
        float dur_s = 0.085f + 0.22f * fl_tx_uni(&vs->rng_l);
        e->inc = flm_clampf(f_use * inv_fs, 0.002f, 0.30f);
        e->dinc = 1.0f; e->att = 0.04f; e->dec = flm_expf(-1.0f / (dur_s / inv_fs)); e->amp = 0.52f * r_amp;
    }
}

static inline void fl_tx_note_on(fl_tx_voice_t *vs, const int16_t p[8], float fs, uint8_t note, uint32_t seed)
{
    uint32_t k;
    memset(vs, 0, sizeof *vs);
    vs->rng_l = seed ? seed : 0x54585452u;
    vs->rng_r = (seed ^ 0xA5A55A5Au) ? (seed ^ 0xA5A55A5Au) : 0x2468ACE1u;

    for (k = 0u; k < 3u; k++) {
        vs->perlin_g0[k] = fl_tx_bipo(&vs->rng_l);
        vs->perlin_g1[k] = fl_tx_bipo(&vs->rng_l);
        vs->perlin_ph[k] = fl_tx_uni(&vs->rng_l);
    }
    for (k = 0u; k < 2u; k++) {
        vs->perlin_r_g0[k] = fl_tx_bipo(&vs->rng_r);
        vs->perlin_r_g1[k] = fl_tx_bipo(&vs->rng_r);
        vs->perlin_r_ph[k] = fl_tx_uni(&vs->rng_r);
    }

    vs->swell_ph = fl_tx_uni(&vs->rng_l);
    vs->wind_ph = fl_tx_uni(&vs->rng_r);
    vs->ev_timer = 16.0f + 180.0f * fl_tx_uni(&vs->rng_l);
    vs->biome = (uint8_t)flm_clampi((int32_t)p[0], 0, FL_TX_BIOME_N - 1);

    flm_tpt_smooth_snap(&vs->sm_dens,   (float)flm_clampi((int32_t)p[1], 0, 127) * (1.0f / 127.0f));
    flm_tpt_smooth_snap(&vs->sm_tone,   (float)flm_clampi((int32_t)p[2], 0, 127) * (1.0f / 127.0f));
    flm_tpt_smooth_snap(&vs->sm_atmos,  (float)flm_clampi((int32_t)p[3], 0, 127) * (1.0f / 127.0f));
    flm_tpt_smooth_snap(&vs->sm_bright, (float)flm_clampi((int32_t)p[4], 0, 127) * (1.0f / 127.0f));
    flm_tpt_smooth_snap(&vs->sm_reso,   (float)flm_clampi((int32_t)p[5], 0, 127) * (1.0f / 127.0f));
    flm_tpt_smooth_snap(&vs->sm_motion, (float)flm_clampi((int32_t)p[6], 0, 127) * (1.0f / 127.0f));
    flm_tpt_smooth_snap(&vs->sm_spread, (float)flm_clampi((int32_t)p[7], 0, 127) * (1.0f / 127.0f));

    for (k = 0u; k < 4u; k++) vs->halo_ph[k] = fl_tx_uni(&vs->rng_l) * 0.25f;
    if (vs->sm_dens.y > 0.005f) {
        float f0_hz = 440.0f * flm_exp2f(((float)note - 69.0f) * (1.0f / 12.0f));
        fl_tx_spawn_event(vs, vs->biome, f0_hz, vs->sm_tone.y, vs->sm_bright.y, vs->sm_spread.y, 1.0f / fs);
    }
    vs->inited = 1u;
}

static inline void fl_tx_render_f32(
    fl_tx_voice_t *vs,
    const fl_orig_voice_in_t *in,
    float f0_hz,
    float cut_mod,
    float shp_mod,
    float a0,
    float a1,
    float voice_sc,
    float *out_l,
    float *out_r,
    uint32_t n)
{
    if (!vs || !in || !out_l || !out_r || n == 0u) return;

    fl_audio_ftz_state_t ftz = fl_audio_ftz_enter();

    float fs = in->sample_rate > 1000.0f ? in->sample_rate : 44100.0f;
    if (!vs->inited) fl_tx_note_on(vs, in->p, fs, in->note, 0x54585452u);

    const int16_t *p = in->p;
    uint32_t biome = (uint32_t)flm_clampi((int32_t)p[0], 0, FL_TX_BIOME_N - 1);
    vs->biome = (uint8_t)biome;
    const fl_tx_biome_cfg_t *bc = &FL_TX_BIOMES[biome];

    /* Hoist biome constants */
    const float bc_pink_w   = bc->bed_pink_w;
    const float bc_brown_w  = bc->bed_brown_w;
    const float bc_velvet_w = bc->bed_velvet_w;
    const float bc_sh1_hz   = bc->shear1_hz, bc_sh1_span = bc->shear1_span, bc_sh1_k = bc->shear1_k;
    const float bc_sh2_hz   = bc->shear2_hz, bc_sh2_span = bc->shear2_span, bc_sh2_k = bc->shear2_k;
    const float bc_sw_depth = bc->swell_depth;
    const float bc_ev_base  = bc->ev_base_hz;
    const float bc_ev_gain  = bc->ev_gain;
    const float bc_norm_g   = bc->norm_gain;
    const float halo_r1 = (biome == FL_TX_BIOME_FOREST || biome == FL_TX_BIOME_OCEAN) ? 1.5f : 2.0f;
    const float halo_r3 = (biome == FL_TX_BIOME_URBAN || biome == FL_TX_BIOME_WIND) ? 4.0f : 5.0f;

    float tgt_dens   = flm_clampf((float)flm_clampi((int32_t)p[1], 0, 127) * (1.0f / 127.0f) + shp_mod, 0.0f, 1.0f);
    float tgt_tone   = (float)flm_clampi((int32_t)p[2], 0, 127) * (1.0f / 127.0f);
    float tgt_atmos  = (float)flm_clampi((int32_t)p[3], 0, 127) * (1.0f / 127.0f);
    float tgt_bright = flm_clampf((float)flm_clampi((int32_t)p[4], 0, 127) * (1.0f / 127.0f) + cut_mod, 0.02f, 1.0f);
    float tgt_reso   = (float)flm_clampi((int32_t)p[5], 0, 127) * (1.0f / 127.0f);
    float tgt_motion = (float)flm_clampi((int32_t)p[6], 0, 127) * (1.0f / 127.0f);
    float tgt_spread = (float)flm_clampi((int32_t)p[7], 0, 127) * (1.0f / 127.0f);

    float inv_fs = 1.0f / fs;
    float sm_g = flm_tpt_smooth_G(28.0f, fs);
    f0_hz = flm_clampf(f0_hz, 24.0f, 4800.0f);
    float dt_halo = f0_hz * inv_fs;
    float da = (a1 - a0) / (float)n;

    float cur_bright = vs->sm_bright.y, cur_tone = vs->sm_tone.y;
    float cur_reso = vs->sm_reso.y, cur_spread = vs->sm_spread.y;

    /* 4-lane SoA 6-mode resonant filter bank (2 x 4-lane vectors for L and R; lanes 6,7 zero-weighted) */
    float mod_k = 0.24f - 0.185f * cur_reso;
    float mod_tilt = 0.55f + 0.95f * cur_bright;
    float res_scale = bc->res_gain * (0.45f + 0.62f * flm_sqrtf(0.28f / mod_k));
    FL_ALIGN16 float fc_ml_a[8] = {0.0f};
    FL_ALIGN16 float fc_mr_a[8] = {0.0f};
    FL_ALIGN16 float mod_w_a[8] = {0.0f};
    uint32_t k;
    for (k = 0u; k < FL_TX_MODES; k++) {
        float fc_nat = bc->mode_hz[k] * (0.65f + 0.70f * cur_bright);
        float fc_mus = f0_hz * FL_TX_HARMONIC_RATIOS[k];
        if (fc_mus < 36.0f) fc_mus *= 2.0f;
        float fc_m = fc_nat + cur_tone * (flm_clampf(fc_mus, 36.0f, fs * 0.38f) - fc_nat);
        float det = 1.0f + ((k & 1u) ? -1.0f : 1.0f) * (0.016f * cur_spread);
        fc_ml_a[k] = fc_m;
        fc_mr_a[k] = fc_m * det;
        mod_w_a[k] = mod_k * (0.35f + 0.12f * (float)(5u - k)) * (k < 3u ? 1.0f : mod_tilt);
    }
    fc_ml_a[6] = fc_ml_a[7] = 1000.0f;
    fc_mr_a[6] = fc_mr_a[7] = 1000.0f;

    fl_f32x4_t v_mod_k = fl_vsplat4(mod_k);
    fl_f32x4_t ma1_l0, ma2_l0, ma3_l0, ma1_l1, ma2_l1, ma3_l1;
    fl_f32x4_t ma1_r0, ma2_r0, ma3_r0, ma1_r1, ma2_r1, ma3_r1;
    fl_tx_svf_coef4(fl_vload4(&fc_ml_a[0]), v_mod_k, inv_fs, &ma1_l0, &ma2_l0, &ma3_l0);
    fl_tx_svf_coef4(fl_vload4(&fc_ml_a[4]), v_mod_k, inv_fs, &ma1_l1, &ma2_l1, &ma3_l1);
    fl_tx_svf_coef4(fl_vload4(&fc_mr_a[0]), v_mod_k, inv_fs, &ma1_r0, &ma2_r0, &ma3_r0);
    fl_tx_svf_coef4(fl_vload4(&fc_mr_a[4]), v_mod_k, inv_fs, &ma1_r1, &ma2_r1, &ma3_r1);
    fl_f32x4_t v_mw0 = fl_vload4(&mod_w_a[0]);
    fl_f32x4_t v_mw1 = fl_vload4(&mod_w_a[4]);

    FL_ALIGN16 float ms1_la[8] = {0.0f}, ms2_la[8] = {0.0f};
    FL_ALIGN16 float ms1_ra[8] = {0.0f}, ms2_ra[8] = {0.0f};
    for (k = 0u; k < FL_TX_MODES; k++) {
        ms1_la[k] = vs->mod_s1_l[k]; ms2_la[k] = vs->mod_s2_l[k];
        ms1_ra[k] = vs->mod_s1_r[k]; ms2_ra[k] = vs->mod_s2_r[k];
    }
    fl_f32x4_t v_ms1_l0 = fl_vload4(&ms1_la[0]), v_ms2_l0 = fl_vload4(&ms2_la[0]);
    fl_f32x4_t v_ms1_l1 = fl_vload4(&ms1_la[4]), v_ms2_l1 = fl_vload4(&ms2_la[4]);
    fl_f32x4_t v_ms1_r0 = fl_vload4(&ms1_ra[0]), v_ms2_r0 = fl_vload4(&ms2_ra[0]);
    fl_f32x4_t v_ms1_r1 = fl_vload4(&ms1_ra[4]), v_ms2_r1 = fl_vload4(&ms2_ra[4]);

    /* Pack 4 shear SVF filters [sh1_l, sh1_r, sh2_l, sh2_r] into 1x 4-lane vector */
    FL_ALIGN16 float sh_k_a[4] = { bc_sh1_k, bc_sh1_k, bc_sh2_k, bc_sh2_k };
    FL_ALIGN16 float sh_s1_a[4] = { vs->shear1_s1_l, vs->shear1_s1_r, vs->shear2_s1_l, vs->shear2_s1_r };
    FL_ALIGN16 float sh_s2_a[4] = { vs->shear1_s2_l, vs->shear1_s2_r, vs->shear2_s2_l, vs->shear2_s2_r };
    fl_f32x4_t v_sh_k  = fl_vload4(sh_k_a);
    fl_f32x4_t v_sh_s1 = fl_vload4(sh_s1_a);
    fl_f32x4_t v_sh_s2 = fl_vload4(sh_s2_a);
    fl_f32x4_t v_sha1 = fl_vsplat4(0.0f), v_sha2 = fl_vsplat4(0.0f), v_sha3 = fl_vsplat4(0.0f);

    /* Stack-local SoA cache for active biome events (cached SVF coeffs when dinc == 1.0f) */
    FL_ALIGN16 float ev_a1[FL_TX_EV_SLOTS] = {0.0f};
    FL_ALIGN16 float ev_a2[FL_TX_EV_SLOTS] = {0.0f};
    FL_ALIGN16 float ev_a3[FL_TX_EV_SLOTS] = {0.0f};
    FL_ALIGN16 float ev_k[FL_TX_EV_SLOTS]  = {0.0f};
    uint8_t ev_need_svf[FL_TX_EV_SLOTS] = {0u};
    uint8_t ev_const_svf[FL_TX_EV_SLOTS] = {0u};
    uint32_t s;
    for (s = 0u; s < FL_TX_EV_SLOTS; s++) {
        const fl_tx_ev_t *e = &vs->ev[s];
        uint8_t t = e->type;
        if (t == FL_TX_EV_NONE) continue;
        if (t == FL_TX_EV_THUMP || t == FL_TX_EV_CHIME || t == FL_TX_EV_HUM) continue;
        ev_need_svf[s] = 1u;
        ev_k[s] = (t == FL_TX_EV_GUST) ? 0.28f
                : ((t == FL_TX_EV_FOAM) ? 0.72f
                : ((t == FL_TX_EV_SHIMMER) ? 0.55f
                : ((t == FL_TX_EV_CRACKLE) ? 0.32f
                : ((t == FL_TX_EV_DROPLET || t == FL_TX_EV_BUBBLE) ? 0.78f : 0.52f))));
        if (e->dinc == 1.0f) {
            ev_const_svf[s] = 1u;
            fl_tx_svf_coef(e->inc * fs, ev_k[s], inv_fs, &ev_a1[s], &ev_a2[s], &ev_a3[s]);
        }
    }

    float pk_l0 = vs->pk_l[0], pk_l1 = vs->pk_l[1], pk_l2 = vs->pk_l[2];
    float pk_r0 = vs->pk_r[0], pk_r1 = vs->pk_r[1], pk_r2 = vs->pk_r[2];
    float brown_l = vs->brown_l, brown_r = vs->brown_r;
    float sub_lp_l = vs->sub_lp_l, sub_lp_r = vs->sub_lp_r;
    float dc_xl = vs->dc_x_l, dc_yl = vs->dc_y_l, dc_xr = vs->dc_x_r, dc_yr = vs->dc_y_r;

    float cur_motion = vs->sm_motion.y;
    float gust_inc = (bc->gust_hz * (0.45f + 1.55f * cur_motion)) * inv_fs;
    float turb_inc = (7.5f + 16.0f * cur_motion) * inv_fs;
    float flut_inc = (38.0f + 44.0f * cur_bright) * inv_fs;
    float swell_inc = (bc->swell_hz * (0.50f + 1.25f * cur_motion)) * inv_fs;

    FL_ALIGN16 float halo_ph_a[4] = { vs->halo_ph[0], vs->halo_ph[1], vs->halo_ph[2], vs->halo_ph[3] };
    fl_f32x4_t v_halo_ph = fl_vload4(halo_ph_a);

    FL_ALIGN16 float xl_q[4] = {0.0f}, xr_q[4] = {0.0f};
    uint32_t qn = 0u;
    uint32_t i;
    for (i = 0u; i < n; i++) {
        float dens   = flm_tpt_smooth_step(&vs->sm_dens,   tgt_dens,   sm_g);
        float tone   = flm_tpt_smooth_step(&vs->sm_tone,   tgt_tone,   sm_g);
        float atmos  = flm_tpt_smooth_step(&vs->sm_atmos,  tgt_atmos,  sm_g);
        float bright = flm_tpt_smooth_step(&vs->sm_bright, tgt_bright, sm_g);
        float reso   = flm_tpt_smooth_step(&vs->sm_reso,   tgt_reso,   sm_g);
        float motion = flm_tpt_smooth_step(&vs->sm_motion, tgt_motion, sm_g);
        float spread = flm_tpt_smooth_step(&vs->sm_spread, tgt_spread, sm_g);

        float g_l = fl_tx_perlin_step(&vs->perlin_ph[0], &vs->perlin_g0[0], &vs->perlin_g1[0], gust_inc, &vs->rng_l);
        float t_l = fl_tx_perlin_step(&vs->perlin_ph[1], &vs->perlin_g0[1], &vs->perlin_g1[1], turb_inc, &vs->rng_l);
        float f_l = fl_tx_perlin_step(&vs->perlin_ph[2], &vs->perlin_g0[2], &vs->perlin_g1[2], flut_inc, &vs->rng_l);
        float g_r = fl_tx_perlin_step(&vs->perlin_r_ph[0], &vs->perlin_r_g0[0], &vs->perlin_r_g1[0], gust_inc * 1.07f, &vs->rng_r);
        float t_r = fl_tx_perlin_step(&vs->perlin_r_ph[1], &vs->perlin_r_g0[1], &vs->perlin_r_g1[1], turb_inc * 0.94f, &vs->rng_r);

        vs->swell_ph += swell_inc;
        if (vs->swell_ph >= 1.0f) vs->swell_ph -= 1.0f;
        float swell_s = 0.5f + 0.5f * fl_tx_sin_turns_fast(vs->swell_ph);
        float sw_d = bc_sw_depth * (0.4f + 0.6f * motion);
        float swell_mod = (1.0f - sw_d) + sw_d * (swell_s * swell_s);
        float gust_l = flm_clampf(0.58f + 0.42f * g_l * (0.35f + 0.65f * motion), 0.18f, 1.35f);
        float gust_r = flm_clampf(0.58f + 0.42f * g_r * (0.35f + 0.65f * motion), 0.18f, 1.35f);

        float wl = fl_tx_bipo(&vs->rng_l);
        float wr = wl + spread * (fl_tx_bipo(&vs->rng_r) - wl);

        pk_l0 = 0.99765f * pk_l0 + wl * 0.0990460f;
        pk_l1 = 0.96300f * pk_l1 + wl * 0.2965164f;
        pk_l2 = 0.57000f * pk_l2 + wl * 1.0526913f;
        float pink_l = (pk_l0 + pk_l1 + pk_l2 + wl * 0.1848f) * 0.22f;

        pk_r0 = 0.99765f * pk_r0 + wr * 0.0990460f;
        pk_r1 = 0.96300f * pk_r1 + wr * 0.2965164f;
        pk_r2 = 0.57000f * pk_r2 + wr * 1.0526913f;
        float pink_r = (pk_r0 + pk_r1 + pk_r2 + wr * 0.1848f) * 0.22f;

        brown_l = brown_l * 0.992f + wl * 0.055f;
        brown_r = brown_r * 0.992f + wr * 0.055f;

        vs->velvet_cnt += (220.0f + 2800.0f * dens) * inv_fs;
        float vel_l = 0.0f, vel_r = 0.0f;
        if (vs->velvet_cnt >= 1.0f) {
            vs->velvet_cnt -= 1.0f;
            float sgn = (fl_tx_rng(&vs->rng_l) & 1u) ? 1.0f : -1.0f;
            float side = fl_tx_bipo(&vs->rng_r) * spread;
            vel_l = sgn * (0.75f - 0.35f * side);
            vel_r = sgn * (0.75f + 0.35f * side);
        }
        vs->velvet_hold_l = vs->velvet_hold_l * 0.72f + vel_l * 0.42f;
        vs->velvet_hold_r = vs->velvet_hold_r * 0.72f + vel_r * 0.42f;

        float src_l = pink_l * bc_pink_w + brown_l * bc_brown_w + vs->velvet_hold_l * bc_velvet_w + f_l * 0.14f;
        float src_r = pink_r * bc_pink_w + brown_r * bc_brown_w + vs->velvet_hold_r * bc_velvet_w + t_r * 0.14f;

        if ((i & 7u) == 0u) {
            float br_m1 = 0.25f + 0.65f * bright;
            float br_s1 = 0.55f + 0.85f * bright;
            float br_s2 = 0.45f + 0.90f * bright;
            float fc1_l = (bc_sh1_hz + bc_sh1_span * br_m1 * (0.5f + 0.45f * g_l)) * br_s1;
            float fc1_r = (bc_sh1_hz + bc_sh1_span * br_m1 * (0.5f + 0.45f * (g_r * spread + g_l * (1.0f - spread)))) * br_s1;
            float fc2_l = (bc_sh2_hz + bc_sh2_span * br_m1 * (0.5f + 0.45f * t_l)) * br_s2;
            float fc2_r = (bc_sh2_hz + bc_sh2_span * br_m1 * (0.5f + 0.45f * (t_r * spread + t_l * (1.0f - spread)))) * br_s2;
            FL_ALIGN16 float sh_fc_a[4] = { fc1_l, fc1_r, fc2_l, fc2_r };
            fl_tx_svf_coef4(fl_vload4(sh_fc_a), v_sh_k, inv_fs, &v_sha1, &v_sha2, &v_sha3);
        }

        /* 4-lane shear SVF step [sh1_l, sh1_r, sh2_l, sh2_r] */
        FL_ALIGN16 float sh_src_a[4] = { src_l, src_r, src_l, src_r };
        FL_ALIGN16 float sh_lp_a[4] = {0.0f}, sh_bp_a[4] = {0.0f};
        fl_f32x4_t v_sh_lp, v_sh_bp;
        fl_tx_svf_step4(fl_vload4(sh_src_a), v_sha1, v_sha2, v_sha3, &v_sh_s1, &v_sh_s2, &v_sh_lp, &v_sh_bp);
        fl_vstore4(sh_lp_a, v_sh_lp);
        fl_vstore4(sh_bp_a, v_sh_bp);

        sub_lp_l = sub_lp_l * 0.985f + brown_l * 0.045f;
        sub_lp_r = sub_lp_r * 0.985f + brown_r * 0.045f;
        float bp2_w = 0.35f + 0.55f * bright;
        float bed_l = (sh_lp_a[0] * 0.72f + sh_bp_a[0] * 0.45f + sh_bp_a[2] * bp2_w + sub_lp_l * bc_brown_w) * gust_l * swell_mod;
        float bed_r = (sh_lp_a[1] * 0.72f + sh_bp_a[1] * 0.45f + sh_bp_a[3] * bp2_w + sub_lp_r * bc_brown_w) * gust_r * swell_mod;

        float halo_l = 0.0f, halo_r = 0.0f;
        if (tone > 0.002f) {
            float det_off = 0.0028f * spread + 0.0012f * g_l * motion;
            FL_ALIGN16 float inc4[4] = { dt_halo, dt_halo * halo_r1 * (1.0f + det_off), dt_halo * 3.0f * (1.0f - det_off), dt_halo * halo_r3 * (1.0f + 1.4f * det_off) };
            v_halo_ph = fl_vwrap01_4(fl_vadd4(v_halo_ph, fl_vload4(inc4)));
            fl_f32x4_t v_s = fl_vsin_turns4(v_halo_ph);
            float w1 = 0.42f * (0.4f + 0.6f * bright);
            float w2 = 0.24f * bright;
            float w3 = 0.14f * bright * (0.35f + 0.65f * reso);
            FL_ALIGN16 float wm[4] = { 0.56f, w1, w2, w3 };
            FL_ALIGN16 float ws[4] = { 0.0f, w1 * spread, -w2 * spread, w3 * 0.7f * spread };
            float h_m = fl_vhsum4(fl_vmul4(v_s, fl_vload4(wm)));
            float h_s = fl_vhsum4(fl_vmul4(v_s, fl_vload4(ws)));
            float h_sw = (0.75f + 0.25f * swell_mod) * 0.56f;
            halo_l = (h_m - h_s) * h_sw;
            halo_r = (h_m + h_s) * h_sw;
        }

        if (dens > 0.005f) {
            float rate_hz = bc_ev_base * (0.10f + 1.90f * dens) * (0.65f + 0.70f * swell_s);
            vs->ev_timer -= 1.0f;
            if (vs->ev_timer <= 0.0f) {
                fl_tx_spawn_event(vs, biome, f0_hz, tone, bright, spread, inv_fs);
                for (s = 0u; s < FL_TX_EV_SLOTS; s++) {
                    const fl_tx_ev_t *e = &vs->ev[s];
                    uint8_t t = e->type;
                    if (t == FL_TX_EV_NONE) { ev_need_svf[s] = 0u; continue; }
                    if (t == FL_TX_EV_THUMP || t == FL_TX_EV_CHIME || t == FL_TX_EV_HUM) {
                        ev_need_svf[s] = 0u;
                        continue;
                    }
                    ev_need_svf[s] = 1u;
                    ev_k[s] = (t == FL_TX_EV_GUST) ? 0.28f
                            : ((t == FL_TX_EV_FOAM) ? 0.72f
                            : ((t == FL_TX_EV_SHIMMER) ? 0.55f
                            : ((t == FL_TX_EV_CRACKLE) ? 0.32f
                            : ((t == FL_TX_EV_DROPLET || t == FL_TX_EV_BUBBLE) ? 0.78f : 0.52f))));
                    if (e->dinc == 1.0f) {
                        if (!ev_const_svf[s] || e->env == 1.0f) {
                            ev_const_svf[s] = 1u;
                            fl_tx_svf_coef(e->inc * fs, ev_k[s], inv_fs, &ev_a1[s], &ev_a2[s], &ev_a3[s]);
                        }
                    } else {
                        ev_const_svf[s] = 0u;
                    }
                }
                float u = flm_clampf(fl_tx_uni(&vs->rng_l), 1e-4f, 0.9999f);
                vs->ev_timer = flm_clampf(-flm_logf(u) * (fs / rate_hz), 12.0f, fs * 2.0f);
            }
        }

        /* Pack active biome events that need dynamic SVF into stack-local 4-lane SoA */
        float ev_l = 0.0f, ev_r = 0.0f;
        uint8_t dyn_idx[FL_TX_EV_SLOTS] = {0u};
        uint32_t dyn_n = 0u;
        FL_ALIGN16 float dyn_fc[4] = { 1000.0f, 1000.0f, 1000.0f, 1000.0f };
        FL_ALIGN16 float dyn_k[4]  = { 0.7f, 0.7f, 0.7f, 0.7f };

        for (s = 0u; s < FL_TX_EV_SLOTS; s++) {
            fl_tx_ev_t *e = &vs->ev[s];
            if (e->type == FL_TX_EV_NONE) continue;
            e->env *= e->dec;
            if (e->env < 1e-4f) { e->type = FL_TX_EV_NONE; ev_need_svf[s] = 0u; continue; }
            e->ph += e->inc;
            if (e->ph >= 1.0f) e->ph -= 1.0f;
            e->inc = flm_clampf(e->inc * e->dinc, 0.0005f, 0.42f);
            if (ev_need_svf[s] && !ev_const_svf[s]) {
                if (dyn_n < 4u) {
                    dyn_fc[dyn_n] = e->inc * fs;
                    dyn_k[dyn_n]  = ev_k[s];
                    dyn_idx[dyn_n] = (uint8_t)s;
                    dyn_n++;
                } else {
                    fl_tx_svf_coef(e->inc * fs, ev_k[s], inv_fs, &ev_a1[s], &ev_a2[s], &ev_a3[s]);
                }
            }
        }
        if (dyn_n > 0u) {
            FL_ALIGN16 float da1[4] = {0.0f}, da2[4] = {0.0f}, da3[4] = {0.0f};
            fl_f32x4_t va1, va2, va3;
            uint32_t d;
            fl_tx_svf_coef4(fl_vload4(dyn_fc), fl_vload4(dyn_k), inv_fs, &va1, &va2, &va3);
            fl_vstore4(da1, va1); fl_vstore4(da2, va2); fl_vstore4(da3, va3);
            for (d = 0u; d < dyn_n; d++) {
                uint32_t si = dyn_idx[d];
                ev_a1[si] = da1[d]; ev_a2[si] = da2[d]; ev_a3[si] = da3[d];
            }
        }

        for (s = 0u; s < FL_TX_EV_SLOTS; s++) {
            fl_tx_ev_t *e = &vs->ev[s];
            uint8_t t = e->type;
            if (t == FL_TX_EV_NONE) continue;

            float sig = 0.0f;
            if (t == FL_TX_EV_BUBBLE || t == FL_TX_EV_THUMP || t == FL_TX_EV_CHIME) {
                float osc = fl_tx_sin_turns_fast(e->ph);
                float over = (t == FL_TX_EV_CHIME) ? 0.25f * fl_tx_sin_turns_fast(e->ph * 2.756f) : 0.0f;
                float shape_env = e->env * (1.0f - e->env * e->env * (1.0f - e->att));
                if (t == FL_TX_EV_BUBBLE) {
                    float elp, ebp;
                    fl_tx_svf_step(fl_tx_bipo(&vs->rng_l) * e->env, ev_a1[s], ev_a2[s], ev_a3[s], &e->bp_s1, &e->bp_s2, &elp, &ebp);
                    sig = (osc * 0.75f * shape_env + (ebp * 0.7f + elp * 0.3f) * 0.25f) * e->amp;
                } else {
                    sig = (osc + over) * shape_env * e->amp;
                }
            } else if (t == FL_TX_EV_DROPLET) {
                float onset = (e->env > 0.86f) ? ((1.0f - e->env) * (1.0f / 0.14f)) : 1.0f;
                float elp, ebp;
                fl_tx_svf_step(fl_tx_bipo(&vs->rng_l) * e->env * onset, ev_a1[s], ev_a2[s], ev_a3[s], &e->bp_s1, &e->bp_s2, &elp, &ebp);
                sig = (ebp * 0.62f + elp * 0.25f) * e->amp;
            } else if (t == FL_TX_EV_HUM) {
                float bell = 2.598f * e->env * (1.0f - e->env * e->env);
                sig = (fl_tx_sin_turns_fast(e->ph) + 0.32f * fl_tx_sin_turns_fast(e->ph * 2.0f)) * bell * e->amp;
            } else if (t == FL_TX_EV_GUST || t == FL_TX_EV_FOAM || t == FL_TX_EV_SHIMMER) {
                float bell = 2.598f * e->env * (1.0f - e->env * e->env);
                float elp, ebp;
                fl_tx_svf_step(fl_tx_bipo(&vs->rng_l) * bell, ev_a1[s], ev_a2[s], ev_a3[s], &e->bp_s1, &e->bp_s2, &elp, &ebp);
                if (t == FL_TX_EV_FOAM) sig = (elp * 0.55f + ebp * 0.45f) * e->amp;
                else if (t == FL_TX_EV_SHIMMER) sig = (ebp * 0.75f + elp * 0.20f + 0.22f * fl_tx_sin_turns_fast(e->ph) * bell) * e->amp;
                else sig = (ebp * 0.85f + elp * 0.20f) * e->amp;
            } else {
                float onset = (e->env > 0.88f) ? ((1.0f - e->env) * (1.0f / 0.12f)) : 1.0f;
                float elp, ebp;
                fl_tx_svf_step(fl_tx_bipo(&vs->rng_l) * e->env * onset, ev_a1[s], ev_a2[s], ev_a3[s], &e->bp_s1, &e->bp_s2, &elp, &ebp);
                sig = (ebp * 0.72f + elp * 0.18f) * e->amp;
            }
            ev_l += sig * e->pan_l;
            ev_r += sig * e->pan_r;
        }
        ev_l *= bc_ev_gain; ev_r *= bc_ev_gain;

        /* 4-lane SIMD 6-mode resonant filter bank (L0..3, L4..5, R0..3, R4..5) */
        float ev_exc = flm_clampf(dens * 1.6f, 0.0f, 1.0f);
        fl_f32x4_t v_excl = fl_vsplat4(bed_l * 0.50f + ev_l * (0.90f * ev_exc) + pink_l * 0.14f);
        fl_f32x4_t v_excr = fl_vsplat4(bed_r * 0.50f + ev_r * (0.90f * ev_exc) + pink_r * 0.14f);
        fl_f32x4_t lp0, bp0, lp1, bp1, lp2, bp2, lp3, bp3;
        fl_tx_svf_step4(v_excl, ma1_l0, ma2_l0, ma3_l0, &v_ms1_l0, &v_ms2_l0, &lp0, &bp0);
        fl_tx_svf_step4(v_excl, ma1_l1, ma2_l1, ma3_l1, &v_ms1_l1, &v_ms2_l1, &lp1, &bp1);
        fl_tx_svf_step4(v_excr, ma1_r0, ma2_r0, ma3_r0, &v_ms1_r0, &v_ms2_r0, &lp2, &bp2);
        fl_tx_svf_step4(v_excr, ma1_r1, ma2_r1, ma3_r1, &v_ms1_r1, &v_ms2_r1, &lp3, &bp3);
        float can_l = fl_vhsum4(fl_vfma4(bp0, v_mw0, fl_vmul4(bp1, v_mw1))) * res_scale;
        float can_r = fl_vhsum4(fl_vfma4(bp2, v_mw0, fl_vmul4(bp3, v_mw1))) * res_scale;

        float bed_mix = (0.42f + 0.58f * atmos) * (1.0f - 0.32f * tone);
        float ev_mix  = dens * (0.45f + 0.55f * dens) * (1.0f - 0.22f * tone);
        float res_mix = 0.26f + 0.96f * reso;
        float halo_mix = tone * (0.76f + 0.24f * atmos);

        float mix_l = (bed_l * bed_mix + ev_l * ev_mix + can_l * res_mix) * bc_norm_g + halo_l * halo_mix;
        float mix_r = (bed_r * bed_mix + ev_r * ev_mix + can_r * res_mix) * bc_norm_g + halo_r * halo_mix;

        xl_q[qn] = mix_l * 1.65f;
        xr_q[qn] = mix_r * 1.65f;
        qn++;
        if (qn == 4u || i + 1u == n) {
            FL_ALIGN16 float fl_a[4] = {0.0f}, fr_a[4] = {0.0f};
            uint32_t qi, base_i = (i + 1u) - qn;
            fl_vstore4(fl_a, fl_tx_tanh_F1_4(fl_vload4(xl_q)));
            fl_vstore4(fr_a, fl_tx_tanh_F1_4(fl_vload4(xr_q)));
            for (qi = 0u; qi < qn; qi++) {
                float sat_l = fl_tx_tanh_adaa1_with_F1(xl_q[qi], fl_a[qi], &vs->adaa_l_x1, &vs->adaa_l_F1) * 0.84f;
                float sat_r = fl_tx_tanh_adaa1_with_F1(xr_q[qi], fr_a[qi], &vs->adaa_r_x1, &vs->adaa_r_F1) * 0.84f;
                float dcl = sat_l - dc_xl + 0.9965f * dc_yl; dc_xl = sat_l; dc_yl = dcl;
                float dcr = sat_r - dc_xr + 0.9965f * dc_yr; dc_xr = sat_r; dc_yr = dcr;
                float amp = (a0 + da * (float)(base_i + qi)) * voice_sc;
                out_l[base_i + qi] += flm_clampf(dcl * amp, -0.92f, 0.92f);
                out_r[base_i + qi] += flm_clampf(dcr * amp, -0.92f, 0.92f);
            }
            qn = 0u;
        }
    }

    fl_vstoreu4(vs->halo_ph, v_halo_ph);
    fl_vstore4(&ms1_la[0], v_ms1_l0); fl_vstore4(&ms2_la[0], v_ms2_l0);
    fl_vstore4(&ms1_la[4], v_ms1_l1); fl_vstore4(&ms2_la[4], v_ms2_l1);
    fl_vstore4(&ms1_ra[0], v_ms1_r0); fl_vstore4(&ms2_ra[0], v_ms2_r0);
    fl_vstore4(&ms1_ra[4], v_ms1_r1); fl_vstore4(&ms2_ra[4], v_ms2_r1);
    for (k = 0u; k < FL_TX_MODES; k++) {
        vs->mod_s1_l[k] = fl_tx_flushf(ms1_la[k]);
        vs->mod_s2_l[k] = fl_tx_flushf(ms2_la[k]);
        vs->mod_s1_r[k] = fl_tx_flushf(ms1_ra[k]);
        vs->mod_s2_r[k] = fl_tx_flushf(ms2_ra[k]);
    }
    fl_vstore4(sh_s1_a, v_sh_s1);
    fl_vstore4(sh_s2_a, v_sh_s2);
    vs->pk_l[0] = fl_tx_flushf(pk_l0); vs->pk_l[1] = fl_tx_flushf(pk_l1); vs->pk_l[2] = fl_tx_flushf(pk_l2);
    vs->pk_r[0] = fl_tx_flushf(pk_r0); vs->pk_r[1] = fl_tx_flushf(pk_r1); vs->pk_r[2] = fl_tx_flushf(pk_r2);
    vs->brown_l = fl_tx_flushf(brown_l); vs->brown_r = fl_tx_flushf(brown_r);
    vs->shear1_s1_l = fl_tx_flushf(sh_s1_a[0]); vs->shear1_s2_l = fl_tx_flushf(sh_s2_a[0]);
    vs->shear1_s1_r = fl_tx_flushf(sh_s1_a[1]); vs->shear1_s2_r = fl_tx_flushf(sh_s2_a[1]);
    vs->shear2_s1_l = fl_tx_flushf(sh_s1_a[2]); vs->shear2_s2_l = fl_tx_flushf(sh_s2_a[2]);
    vs->shear2_s1_r = fl_tx_flushf(sh_s1_a[3]); vs->shear2_s2_r = fl_tx_flushf(sh_s2_a[3]);
    vs->sub_lp_l = fl_tx_flushf(sub_lp_l); vs->sub_lp_r = fl_tx_flushf(sub_lp_r);
    vs->dc_x_l = fl_tx_flushf(dc_xl); vs->dc_y_l = fl_tx_flushf(dc_yl);
    vs->dc_x_r = fl_tx_flushf(dc_xr); vs->dc_y_r = fl_tx_flushf(dc_yr);

    fl_audio_ftz_leave(ftz);
}

#ifdef __cplusplus
}
#endif

#endif /* FL_ORIG_TEXTURA_KERNEL_H */
