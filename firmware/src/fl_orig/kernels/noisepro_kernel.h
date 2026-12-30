/* SPDX-License-Identifier: MPL-2.0 OR GPL-3.0-only */
/* FL-Provenance: ORIGINAL_SOLO_AUTHORED */
/* Pure C11 multi-instance #64 NOISE PRO Procedural Noise Synthesizer Kernel.
 *   0: VELVET  1: PERLIN  2: WDF-NZ  3: RESO-3
 *   4: SHPRD   5: CRACKL  6: BITGLCH 7: DUST3D
 * Zero mutable globals, zero heap, zero dependency on Felucca core headers. */
#ifndef FL_ORIG_NOISEPRO_KERNEL_H
#define FL_ORIG_NOISEPRO_KERNEL_H

#include "../fl_orig_dsp.h"

#ifdef __cplusplus
extern "C" {
#endif

#define FL_NOISEPRO_SH_B   6u
#define FL_NOISEPRO_D3_LEN 32u

enum {
    FL_NP_VELVET = 0,
    FL_NP_PERLIN,
    FL_NP_WDFNZ,
    FL_NP_RESO3,
    FL_NP_SHPRD,
    FL_NP_CRACKL,
    FL_NP_BITGLCH,
    FL_NP_DUST3D,
    FL_NP_ALGO_N
};

typedef struct {
    uint32_t rng;
    uint32_t rng2;
    uint32_t lfsr;
    float    velvet_cnt, velvet_td, velvet_pos, velvet_sign;
    float    perlin_ph, perlin_g0, perlin_g1;
    float    fbm_ph[3], fbm_g0[3], fbm_g1[3];
    float    gust_ph, gust_g0, gust_g1;
    float    svf1_s1, svf1_s2;
    float    svf2_s1, svf2_s2;
    float    svf3_s1, svf3_s2;
    float    sh_ph;
    float    sh_s1[FL_NOISEPRO_SH_B], sh_s2[FL_NOISEPRO_SH_B];
    float    pink_b0, pink_b1, pink_b2;
    float    brown_lp, hp_prev, wdf_c;
    float    crack_env, crack_dec;
    float    rm_ph, bit_ph, bit_hold;
    float    d3_dl[FL_NOISEPRO_D3_LEN];
    uint32_t d3_wp;
    float    d3_lfo;
    float    ap_s1, ap_s2;
    float    dc_x, dc_y;
    float    dc_x_s, dc_y_s;
    float    adaa_wdf_x1, adaa_wdf_F1;
    float    adaa_sp_x1, adaa_sp_F1;
    float    adaa_out_x1, adaa_out_F1;
    float    adaa_out_s_x1, adaa_out_s_F1;
    uint8_t  inited;
} fl_noisepro_vst_t;

static inline float fl_np_flushf(float x)
{
    if (!(x >= -16.0f && x <= 16.0f)) return 0.0f;
    return flm_flush(x);
}

static inline uint32_t fl_np_rng(uint32_t *s)
{
    uint32_t x = *s ? *s : 0x4E50524Fu;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *s = x;
    return x;
}

static inline float fl_np_uni(uint32_t *s) { return (float)(fl_np_rng(s) >> 8) * (1.0f / 16777216.0f); }
static inline float fl_np_bipo(uint32_t *s) { return fl_np_uni(s) * 2.0f - 1.0f; }
static inline float fl_np_fade5(float t) { return t * t * t * (t * (t * 6.0f - 15.0f) + 10.0f); }

static inline float fl_np_perlin_step(float *ph, float *g0, float *g1, float inc, uint32_t *rng)
{
    float p = *ph + inc;
    while (p >= 1.0f) {
        p -= 1.0f;
        *g0 = *g1;
        *g1 = fl_np_bipo(rng);
    }
    *ph = p;
    float u = fl_np_fade5(p);
    float a = (*g0) * p;
    float b = (*g1) * (p - 1.0f);
    return (a + u * (b - a)) * 1.85f;
}

static inline void fl_np_svf_coef(float fc_hz, float k, float inv_fs, float *a1, float *a2, float *a3)
{
    float fc = flm_clampf(fc_hz, 24.0f, 0.42f / inv_fs);
    float g = flm_tanf(FLM_PI * fc * inv_fs);
    float aa1 = 1.0f / (1.0f + g * (g + k));
    *a1 = aa1;
    *a2 = g * aa1;
    *a3 = g * (*a2);
}

static inline void fl_np_svf_step(float x, float a1, float a2, float a3, float *s1, float *s2, float *lp, float *bp)
{
    float v3 = x - *s2;
    float v1 = a1 * (*s1) + a2 * v3;
    float v2 = (*s2) + a2 * (*s1) + a3 * v3;
    *s1 = flm_clampf(2.0f * v1 - (*s1), -12.0f, 12.0f);
    *s2 = flm_clampf(2.0f * v2 - (*s2), -12.0f, 12.0f);
    *bp = v1;
    *lp = v2;
}

static inline void fl_noisepro_vst_reset(fl_noisepro_vst_t *vs, uint32_t seed)
{
    memset(vs, 0, sizeof(*vs));
    vs->rng  = seed ? seed : 0x243F6A88u;
    vs->rng2 = (seed ^ 0xA5A55A5Au) ? (seed ^ 0xA5A55A5Au) : 0x85EBCA6Bu;
    vs->lfsr = (vs->rng & 0x7FFFFFu) | 1u;
    vs->velvet_sign = 1.0f;
    vs->perlin_g0 = fl_np_bipo(&vs->rng);
    vs->perlin_g1 = fl_np_bipo(&vs->rng);
    for (uint32_t k = 0u; k < 3u; k++) {
        vs->fbm_g0[k] = fl_np_bipo(&vs->rng);
        vs->fbm_g1[k] = fl_np_bipo(&vs->rng);
    }
    vs->gust_g0 = fl_np_bipo(&vs->rng);
    vs->gust_g1 = fl_np_bipo(&vs->rng);
    vs->crack_dec = 0.96f;
    vs->inited = 1u;
}

static inline void fl_noisepro_render_f32(fl_noisepro_vst_t *vs, float fs, uint32_t algo,
                                          float color01, float dens01, float cut_v, float res01,
                                          float trk01, float turb01, float space01,
                                          float pitch_st, float *out_mid, float *out_side, uint32_t n)
{
    if (!vs || !out_mid || n == 0u) return;
    float inv_fs = 1.0f / fs;
    float note_hz = 440.0f * flm_exp2f((pitch_st + 60.0f - 69.0f) * (1.0f / 12.0f));
    float fc_base = 35.0f * flm_exp2f((cut_v * (1.0f / 127.0f)) * 8.85f);
    float fc      = flm_clampf(fc_base * flm_exp2f(pitch_st * trk01 * (1.0f / 12.0f)), 32.0f, fs * 0.42f);

    float mk   = 2.0f - 1.88f * res01;
    float mbpg = flm_sqrtf(mk) * 1.45f;
    float mmix = res01;
    float ma1, ma2, ma3;
    fl_np_svf_coef(fc, mk, inv_fs, &ma1, &ma2, &ma3);

    float fa1 = 0.0f, fa2 = 0.0f, fa3 = 0.0f;
    float fb1 = 0.0f, fb2 = 0.0f, fb3 = 0.0f;
    float fc1 = 0.0f, fc2 = 0.0f, fc3 = 0.0f;
    float sh_a1[FL_NOISEPRO_SH_B], sh_a2[FL_NOISEPRO_SH_B], sh_a3[FL_NOISEPRO_SH_B], sh_w[FL_NOISEPRO_SH_B];
    float sh_k = 0.35f, sh_bpg = 1.0f;
    float r3_gain[3] = {1.0f, 0.72f, 0.52f};

    if (algo == FL_NP_PERLIN) {
        float gust_inc = (0.35f + 3.2f * turb01) * (float)n * inv_fs;
        float gust = fl_np_perlin_step(&vs->gust_ph, &vs->gust_g0, &vs->gust_g1, gust_inc, &vs->rng);
        float k_wind = flm_clampf(1.35f - 1.15f * res01, 0.16f, 1.50f);
        fl_np_svf_coef(fc * (1.0f + 0.34f * turb01 * gust), k_wind, inv_fs, &fa1, &fa2, &fa3);
        fl_np_svf_coef(fc * (1.52f - 0.28f * turb01 * gust), k_wind * 1.15f, inv_fs, &fb1, &fb2, &fb3);
    } else if (algo == FL_NP_RESO3) {
        float q_k = flm_clampf(0.55f - 0.49f * res01, 0.055f, 0.60f);
        float ratio2 = color01 < 0.5f ? (1.50f + (2.58f - 1.50f) * (color01 * 2.0f))
                                      : (2.58f + (2.76f - 2.58f) * ((color01 - 0.5f) * 2.0f));
        float ratio3 = color01 < 0.5f ? (2.00f + (4.18f - 2.00f) * (color01 * 2.0f))
                                      : (4.18f + (5.40f - 4.18f) * ((color01 - 0.5f) * 2.0f));
        float gust_inc = (1.2f + 5.0f * turb01) * (float)n * inv_fs;
        float mod = fl_np_perlin_step(&vs->gust_ph, &vs->gust_g0, &vs->gust_g1, gust_inc, &vs->rng);
        fl_np_svf_coef(fc * (1.0f + 0.04f * turb01 * mod), q_k, inv_fs, &fa1, &fa2, &fa3);
        fl_np_svf_coef(fc * ratio2 * (1.0f - 0.05f * turb01 * mod), q_k * 1.1f, inv_fs, &fb1, &fb2, &fb3);
        fl_np_svf_coef(fc * ratio3 * (1.0f + 0.06f * turb01 * mod), q_k * 1.25f, inv_fs, &fc1, &fc2, &fc3);
        float comp = flm_sqrtf(q_k) * 1.55f;
        r3_gain[0] = comp; r3_gain[1] = comp * 0.72f; r3_gain[2] = comp * 0.52f;
    } else if (algo == FL_NP_SHPRD) {
        float spd = (dens01 - 0.5f) * 0.75f;
        float f_lo = flm_clampf(fc * 0.14f, 34.0f, 320.0f);
        float mod = fl_np_perlin_step(&vs->gust_ph, &vs->gust_g0, &vs->gust_g1, 1.5f * (float)n * inv_fs, &vs->rng);
        vs->sh_ph += spd * (float)n * inv_fs;
        vs->sh_ph -= flm_floorf(vs->sh_ph);
        sh_k = flm_clampf(0.46f - 0.40f * res01, 0.05f, 0.50f);
        sh_bpg = flm_sqrtf(sh_k) * 1.65f;
        for (uint32_t b = 0u; b < FL_NOISEPRO_SH_B; b++) {
            float u = vs->sh_ph + (float)b * (1.0f / (float)FL_NOISEPRO_SH_B);
            u -= flm_floorf(u);
            float fk = f_lo * flm_exp2f(u * 6.0f + 0.15f * turb01 * mod);
            float env = 0.5f * (1.0f - flm_cosf(FLM_TAU * u));
            float tilt = 1.0f + (color01 - 0.5f) * 1.1f * (u - 0.5f);
            sh_w[b] = env * flm_clampf(tilt, 0.2f, 1.8f);
            fl_np_svf_coef(fk, sh_k, inv_fs, &sh_a1[b], &sh_a2[b], &sh_a3[b]);
        }
    } else if (algo == FL_NP_CRACKL) {
        fl_np_svf_coef(fc, flm_clampf(1.2f - 1.05f * res01, 0.14f, 1.2f), inv_fs, &fa1, &fa2, &fa3);
        fl_np_svf_coef(48.0f + 160.0f * (1.0f - color01), 1.4f, inv_fs, &fb1, &fb2, &fb3);
    } else if (algo == FL_NP_DUST3D) {
        float k3 = flm_clampf(1.2f - 1.04f * res01, 0.14f, 1.2f);
        fl_np_svf_coef(fc * (1.0f - 0.08f * turb01), k3, inv_fs, &fa1, &fa2, &fa3);
        fl_np_svf_coef(fc * (1.0f + 0.09f * turb01), k3, inv_fs, &fb1, &fb2, &fb3);
    }

    int is_dust3d = (algo == FL_NP_DUST3D);
    for (uint32_t i = 0u; i < n; i++) {
        float y = 0.0f, y_side = 0.0f;
        switch (algo) {
        case FL_NP_VELVET: {
            float rate_hz = 38.0f * flm_exp2f(dens01 * 9.5f);
            float td = flm_clampf(fs / rate_hz, 1.4f, 1400.0f);
            float imp = 0.0f;
            if (vs->velvet_cnt <= 0.0f) {
                vs->velvet_td = td;
                float jitter = 0.15f + 0.85f * turb01;
                vs->velvet_pos = (0.5f * (1.0f - jitter) + fl_np_uni(&vs->rng) * jitter) * td;
                vs->velvet_sign = (fl_np_rng(&vs->rng) & 1u) ? 1.0f : -1.0f;
            }
            if (vs->velvet_cnt >= vs->velvet_pos && vs->velvet_cnt < vs->velvet_pos + 1.0f) {
                float amp_comp = flm_clampf(flm_sqrtf(td) * 0.42f, 0.80f, 1.05f);
                imp = vs->velvet_sign * amp_comp;
            }
            vs->velvet_cnt += 1.0f;
            if (vs->velvet_cnt >= vs->velvet_td) {
                vs->velvet_cnt -= vs->velvet_td;
                vs->velvet_td = td;
                float jitter = 0.15f + 0.85f * turb01;
                vs->velvet_pos = (0.5f * (1.0f - jitter) + fl_np_uni(&vs->rng) * jitter) * td;
                vs->velvet_sign = (fl_np_rng(&vs->rng) & 1u) ? 1.0f : -1.0f;
            }
            vs->brown_lp = vs->brown_lp * 0.96f + imp * 0.20f;
            float hp_v = imp - vs->hp_prev;
            vs->hp_prev = vs->hp_prev * 0.55f + imp * 0.45f;
            float colored = color01 < 0.5f ? (vs->brown_lp * (1.0f - color01 * 2.0f) + imp * (color01 * 2.0f))
                                           : (imp + hp_v * ((color01 - 0.5f) * 0.55f));
            float lp, bp;
            fl_np_svf_step(colored, ma1, ma2, ma3, &vs->svf1_s1, &vs->svf1_s2, &lp, &bp);
            y = lp + (bp * mbpg - lp) * mmix;
            break;
        }
        case FL_NP_PERLIN: {
            float base_hz = (120.0f * flm_exp2f(dens01 * 5.8f)) * flm_exp2f(pitch_st * trk01 * (1.0f / 12.0f));
            float inc0 = flm_clampf(base_hz * inv_fs, 0.0005f, 0.36f);
            float pers = 0.28f + 0.56f * (1.0f - color01);
            float n0 = fl_np_perlin_step(&vs->perlin_ph, &vs->perlin_g0, &vs->perlin_g1, inc0, &vs->rng);
            float n1 = fl_np_perlin_step(&vs->fbm_ph[0], &vs->fbm_g0[0], &vs->fbm_g1[0], flm_minf(inc0 * 2.13f, 0.42f), &vs->rng);
            float n2 = fl_np_perlin_step(&vs->fbm_ph[1], &vs->fbm_g0[1], &vs->fbm_g1[1], flm_minf(inc0 * 4.47f, 0.45f), &vs->rng);
            float wn = fl_np_bipo(&vs->rng);
            float turb = (n0 + pers * n1 + pers * pers * n2) * 0.56f + wn * (0.10f + 0.22f * color01);
            float lp1, bp1, lp2, bp2;
            fl_np_svf_step(turb, fa1, fa2, fa3, &vs->svf1_s1, &vs->svf1_s2, &lp1, &bp1);
            fl_np_svf_step(turb, fb1, fb2, fb3, &vs->svf2_s1, &vs->svf2_s2, &lp2, &bp2);
            float b1 = lp1 + (bp1 * 1.35f - lp1) * (0.25f + 0.75f * res01);
            float b2 = lp2 + (bp2 * 1.35f - lp2) * (0.25f + 0.75f * res01);
            y = 0.62f * b1 + 0.48f * b2;
            break;
        }
        case FL_NP_WDFNZ: {
            float wn = fl_np_bipo(&vs->rng);
            float grit = (fl_np_uni(&vs->rng2) < (0.001f + 0.035f * dens01)) ? fl_np_bipo(&vs->rng2) * (1.2f * dens01) : 0.0f;
            float src = wn * 0.72f + grit;
            vs->pink_b0 = 0.99765f * vs->pink_b0 + src * 0.0990460f;
            vs->pink_b1 = 0.96300f * vs->pink_b1 + src * 0.2965164f;
            vs->pink_b2 = 0.57000f * vs->pink_b2 + src * 1.0526913f;
            float pink = (vs->pink_b0 + vs->pink_b1 + vs->pink_b2 + src * 0.1848f) * 0.25f;
            vs->brown_lp = 0.986f * vs->brown_lp + src * 0.14f;
            float violet = src - vs->hp_prev;
            vs->hp_prev = src * 0.85f + vs->hp_prev * 0.15f;
            float col;
            if (color01 < 0.34f) {
                float t_c = color01 * (1.0f / 0.34f);
                col = vs->brown_lp * 1.35f * (1.0f - t_c) + pink * 1.15f * t_c;
            } else if (color01 < 0.67f) {
                float t_c = (color01 - 0.34f) * (1.0f / 0.33f);
                col = pink * 1.15f * (1.0f - t_c) + src * t_c;
            } else {
                float t_c = (color01 - 0.67f) * (1.0f / 0.33f);
                col = src * (1.0f - t_c) + violet * 0.72f * t_c;
            }
            float drv = 0.85f + 2.6f * space01 + 0.8f * turb01;
            float a = col * drv + 0.42f * vs->wdf_c;
            float a_sq = flm_clampf(a, -8.0f, 8.0f);
            float nl = flm_tanh_adaa1(a, &vs->adaa_wdf_x1, &vs->adaa_wdf_F1) + 0.10f * flm_tanhf(a_sq * a_sq);
            vs->wdf_c = flm_clampf(0.72f * vs->wdf_c + 0.28f * (a - 1.35f * nl), -4.0f, 4.0f);
            float lp, bp;
            fl_np_svf_step(nl, ma1, ma2, ma3, &vs->svf1_s1, &vs->svf1_s2, &lp, &bp);
            y = lp + (bp * mbpg - lp) * mmix;
            break;
        }
        case FL_NP_RESO3: {
            float rate_hz = 4.0f * flm_exp2f(dens01 * 9.5f);
            float prob = flm_clampf(rate_hz * inv_fs, 0.0001f, 0.28f);
            float imp = (fl_np_uni(&vs->rng) < prob) ? (fl_np_bipo(&vs->rng2) * flm_clampf(1.8f / flm_sqrtf(prob * 40.0f + 0.25f), 0.7f, 3.2f)) : 0.0f;
            float exc = imp + fl_np_bipo(&vs->rng) * (0.09f + 0.55f * turb01);
            float l1, b1, l2, b2, l3, b3;
            fl_np_svf_step(exc, fa1, fa2, fa3, &vs->svf1_s1, &vs->svf1_s2, &l1, &b1);
            fl_np_svf_step(exc, fb1, fb2, fb3, &vs->svf2_s1, &vs->svf2_s2, &l2, &b2);
            fl_np_svf_step(exc, fc1, fc2, fc3, &vs->svf3_s1, &vs->svf3_s2, &l3, &b3);
            y = (b1 * r3_gain[0] + b2 * r3_gain[1] + b3 * r3_gain[2]) * 0.56f;
            break;
        }
        case FL_NP_SHPRD: {
            float wn = fl_np_bipo(&vs->rng) * 0.78f;
            float acc = 0.0f;
            for (uint32_t b = 0u; b < FL_NOISEPRO_SH_B; b++) {
                float lp, bp;
                fl_np_svf_step(wn, sh_a1[b], sh_a2[b], sh_a3[b], &vs->sh_s1[b], &vs->sh_s2[b], &lp, &bp);
                acc += bp * sh_bpg * sh_w[b];
            }
            y = acc * 0.95f;
            break;
        }
        case FL_NP_CRACKL: {
            float wn = fl_np_bipo(&vs->rng);
            vs->brown_lp = 0.991f * vs->brown_lp + wn * 0.11f;
            float swell = 0.65f + 0.35f * fl_np_perlin_step(&vs->gust_ph, &vs->gust_g0, &vs->gust_g1, 2.5f * inv_fs, &vs->rng2);
            float l_sub, b_sub;
            fl_np_svf_step(vs->brown_lp * 2.4f * swell, fb1, fb2, fb3, &vs->svf2_s1, &vs->svf2_s2, &l_sub, &b_sub);
            float rate = 2.2f * flm_exp2f(dens01 * 8.5f);
            if (fl_np_uni(&vs->rng) < flm_clampf(rate * inv_fs, 0.00005f, 0.09f)) {
                float amp = (0.55f + 0.65f * fl_np_uni(&vs->rng2)) * ((fl_np_rng(&vs->rng2) & 1u) ? 1.0f : -1.0f);
                vs->crack_env = flm_clampf(vs->crack_env + amp, -1.15f, 1.15f);
                vs->crack_dec = 0.91f + 0.080f * fl_np_uni(&vs->rng2);
            }
            vs->crack_env *= vs->crack_dec;
            float l_cr, b_cr;
            fl_np_svf_step(vs->crack_env * 1.45f + wn * (0.08f + 0.18f * turb01), fa1, fa2, fa3, &vs->svf1_s1, &vs->svf1_s2, &l_cr, &b_cr);
            float cr_out = b_cr * (1.35f + 0.55f * res01) + l_cr * 0.42f;
            y = l_sub * (1.0f - color01 * 0.85f) * 1.25f + cr_out * (0.30f + color01 * 1.05f) * 0.95f;
            break;
        }
        case FL_NP_BITGLCH: {
            float clk_hz = flm_clampf(fc * (0.35f + 1.4f * (1.0f - color01)), 60.0f, fs * 0.48f);
            vs->bit_ph += clk_hz * inv_fs;
            if (vs->bit_ph >= 1.0f) {
                vs->bit_ph -= flm_floorf(vs->bit_ph);
                if (fl_np_uni(&vs->rng) < (0.002f + 0.05f * dens01))
                    vs->lfsr ^= (fl_np_rng(&vs->rng) & 0x3FFFFu);
                if (!(vs->lfsr & 0x7FFFFFu)) vs->lfsr = 0x5A3C19u;
                uint32_t taps = 0x420000u ^ ((uint32_t)(color01 * 6.0f) << 12);
                uint32_t lsb = vs->lfsr & 1u;
                vs->lfsr = (vs->lfsr >> 1) ^ (lsb ? taps : 0u);
                uint32_t qmask = 0xFFu >> (uint32_t)(color01 * 5.0f);
                uint32_t byte_v = (vs->lfsr ^ (vs->lfsr >> 7)) & (qmask | 1u);
                vs->bit_hold = ((float)byte_v / (float)(qmask | 1u)) * 2.0f - 1.0f;
            }
            float rm_inc = flm_clampf(note_hz * (0.5f + 2.5f * color01) * inv_fs, 0.0002f, 0.45f);
            vs->rm_ph += rm_inc;
            if (vs->rm_ph >= 1.0f) vs->rm_ph -= 1.0f;
            float rm = flm_sin_turns(vs->rm_ph);
            float gl = vs->bit_hold * (1.0f - 0.65f * turb01 + 0.65f * turb01 * rm) * 1.15f;
            float lp, bp;
            fl_np_svf_step(gl, ma1, ma2, ma3, &vs->svf1_s1, &vs->svf1_s2, &lp, &bp);
            y = lp + (bp * mbpg - lp) * mmix;
            break;
        }
        case FL_NP_DUST3D:
        default: {
            float rate = 45.0f * flm_exp2f(dens01 * 8.8f);
            float prob = flm_clampf(rate * inv_fs, 0.001f, 0.45f);
            float impA = (fl_np_uni(&vs->rng)  < prob) ? fl_np_bipo(&vs->rng)  * (0.72f / flm_sqrtf(prob * 16.0f + 0.55f)) : 0.0f;
            float impB = (fl_np_uni(&vs->rng2) < prob) ? fl_np_bipo(&vs->rng2) * (0.72f / flm_sqrtf(prob * 16.0f + 0.55f)) : 0.0f;
            float lA, bA, lB, bB;
            fl_np_svf_step(impA + fl_np_bipo(&vs->rng)  * (0.16f + 0.28f * color01), fa1, fa2, fa3, &vs->svf1_s1, &vs->svf1_s2, &lA, &bA);
            fl_np_svf_step(impB + fl_np_bipo(&vs->rng2) * (0.16f + 0.28f * color01), fb1, fb2, fb3, &vs->svf2_s1, &vs->svf2_s2, &lB, &bB);
            float chA = lA + (bA * 1.45f - lA) * res01;
            float chB = lB + (bB * 1.45f - lB) * res01;
            vs->d3_lfo += (0.4f + 2.8f * turb01) * inv_fs;
            if (vs->d3_lfo >= 1.0f) vs->d3_lfo -= 1.0f;
            float d_tap = 4.0f + (16.0f * space01 + 6.0f * turb01) * (0.5f + 0.5f * flm_sin_turns(vs->d3_lfo));
            int32_t di = (int32_t)d_tap;
            float df = d_tap - (float)di;
            vs->d3_dl[vs->d3_wp & (FL_NOISEPRO_D3_LEN - 1u)] = chB;
            float s0 = vs->d3_dl[(vs->d3_wp - (uint32_t)di) & (FL_NOISEPRO_D3_LEN - 1u)];
            float s1 = vs->d3_dl[(vs->d3_wp - (uint32_t)di - 1u) & (FL_NOISEPRO_D3_LEN - 1u)];
            vs->d3_wp++;
            float chA_s = chA * 1.18f;
            float chB_s = (s0 + df * (s1 - s0)) * 1.18f;
            y = (chA_s + chB_s) * 0.5f;
            y_side = (chB_s - chA_s) * 0.5f;
            break;
        }
        }

        if (space01 > 0.01f) {
            float g_ap = 0.36f * space01;
            float ap1 = -g_ap * y + vs->ap_s1;
            vs->ap_s1 = y + g_ap * ap1;
            float ap2 = -g_ap * ap1 + vs->ap_s2;
            vs->ap_s2 = ap1 + g_ap * ap2;
            y = y * (1.0f - 0.35f * space01) + ap2 * (0.42f * space01);
            y = flm_tanh_adaa1(y * (1.0f + 1.4f * space01), &vs->adaa_sp_x1, &vs->adaa_sp_F1);
        }

        float dc = y - vs->dc_x + 0.9965f * vs->dc_y;
        vs->dc_x = y; vs->dc_y = dc;
        out_mid[i] = flm_tanh_adaa1(dc * 0.96f, &vs->adaa_out_x1, &vs->adaa_out_F1);
        if (is_dust3d && out_side) {
            float dc_s = y_side - vs->dc_x_s + 0.9965f * vs->dc_y_s;
            vs->dc_x_s = y_side; vs->dc_y_s = dc_s;
            out_side[i] = flm_tanh_adaa1(dc_s * 1.15f, &vs->adaa_out_s_x1, &vs->adaa_out_s_F1);
        }
    }

    vs->dc_x_s   = fl_np_flushf(vs->dc_x_s);   vs->dc_y_s   = fl_np_flushf(vs->dc_y_s);
    vs->svf1_s1  = fl_np_flushf(vs->svf1_s1);  vs->svf1_s2  = fl_np_flushf(vs->svf1_s2);
    vs->svf2_s1  = fl_np_flushf(vs->svf2_s1);  vs->svf2_s2  = fl_np_flushf(vs->svf2_s2);
    vs->svf3_s1  = fl_np_flushf(vs->svf3_s1);  vs->svf3_s2  = fl_np_flushf(vs->svf3_s2);
    vs->pink_b0  = fl_np_flushf(vs->pink_b0);  vs->pink_b1  = fl_np_flushf(vs->pink_b1); vs->pink_b2 = fl_np_flushf(vs->pink_b2);
    vs->brown_lp = fl_np_flushf(vs->brown_lp); vs->hp_prev  = fl_np_flushf(vs->hp_prev);
    vs->wdf_c    = fl_np_flushf(vs->wdf_c);    vs->crack_env = fl_np_flushf(vs->crack_env);
    vs->ap_s1    = fl_np_flushf(vs->ap_s1);    vs->ap_s2    = fl_np_flushf(vs->ap_s2);
    vs->dc_x     = fl_np_flushf(vs->dc_x);     vs->dc_y     = fl_np_flushf(vs->dc_y);
    for (uint32_t i = 0u; i < FL_NOISEPRO_SH_B; i++) {
        vs->sh_s1[i] = fl_np_flushf(vs->sh_s1[i]);
        vs->sh_s2[i] = fl_np_flushf(vs->sh_s2[i]);
    }
}

#ifdef __cplusplus
}
#endif

#endif /* FL_ORIG_NOISEPRO_KERNEL_H */
