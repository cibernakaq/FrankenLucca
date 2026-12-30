/* SPDX-License-Identifier: MPL-2.0 OR GPL-3.0-only */
/* FL-Provenance: ORIGINAL_SOLO_AUTHORED */
/* Pure C11 multi-instance #60 GRIMM Dark Ambient, Dungeon Synth & Deathdream Kernel.
 *   - Twin detuned dark oscillators + sub-octave shadow & thermal drift
 *   - 3-band 4-lane SIMD spectral formant ghost-choir bank
 *   - Tape hiss & vinyl crackle/dust generator
 *   - Part-level slow wow/flutter tape saturator + 4-line Hadamard harmonic feedback FDN
 * Zero mutable globals, zero heap, zero dependency on Felucca core headers. */
#ifndef FL_ORIG_GRIMM_KERNEL_H
#define FL_ORIG_GRIMM_KERNEL_H

#include "../fl_orig_dsp.h"

#ifdef __cplusplus
extern "C" {
#endif

#define FL_GRIMM_TAPE_LEN 256u
#define FL_GRIMM_L0       787u
#define FL_GRIMM_L1       1061u
#define FL_GRIMM_L2       1429u
#define FL_GRIMM_L3       1877u
#define FL_GRIMM_FDN_LEN  (FL_GRIMM_L0 + FL_GRIMM_L1 + FL_GRIMM_L2 + FL_GRIMM_L3)
#define FL_GRIMM_TAIL_MAX 320u

enum {
    FL_GRM_MDL_ABYSS = 0,
    FL_GRM_MDL_CRYPT,
    FL_GRM_MDL_DREAM,
    FL_GRM_MDL_CHOIR,
    FL_GRM_MDL_N
};

static const float FL_GRIMM_FMT_HZ[5][3] = {
    { 300.0f,  820.0f, 2240.0f },
    { 410.0f,  760.0f, 2320.0f },
    { 620.0f, 1080.0f, 2450.0f },
    { 530.0f, 1520.0f, 2560.0f },
    { 340.0f, 1980.0f, 2780.0f },
};

typedef struct {
    float         ph1, ph2, sub_ph;
    float         drift1, drift2;
    float         fmt_s1[3], fmt_s2[3];
    float         svf_s1, svf_s2;
    float         dust_lp, dust_bp1, dust_bp2;
    float         dc_x, dc_y;
    flm_adaa2_t   adaa_out;
    flm_hiir_2x_t hiir_up;
    flm_hiir_2x_t hiir_dn;
    uint32_t      rng;
    uint8_t       inited;
} fl_grimm_vst_t;

typedef struct {
    float         tape_buf[FL_GRIMM_TAPE_LEN];
    float         fdn_buf[FL_GRIMM_FDN_LEN];
    float         fdn_lp[4];
    float         shim_ph;
    float         tape_dc_x, tape_dc_y;
    flm_adaa2_t   tape_adaa, mid_adaa, side_adaa;
    flm_hiir_2x_t tape_up, tape_dn;
    uint32_t      tape_w;
    uint32_t      fdn_w[4];
    uint32_t      wow_ph, flt_ph;
    uint32_t      tail_left;
    uint8_t       inited;
} fl_grimm_post_t;

static inline float fl_grimm_flushf(float x)
{
    if (!(x >= -16.0f && x <= 16.0f)) return 0.0f;
    return flm_flush(x);
}

static inline float fl_grimm_wrap01(float p) { return p - flm_floorf(p); }

static inline float fl_grimm_tanhf(float x)
{
    if (x >= 3.0f) return 1.0f;
    if (x <= -3.0f) return -1.0f;
    float x2 = x * x;
    return x * (27.0f + x2) / (27.0f + 9.0f * x2);
}

static inline uint32_t fl_grimm_rng(uint32_t *s)
{
    uint32_t x = *s ? *s : 0x6752494Du;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *s = x;
    return x;
}

static inline float fl_grimm_blep(float p, float dt)
{
    if (dt <= 1e-6f || dt >= 0.45f) return 0.0f;
    if (p < dt) { float t = p / dt; return t + t - t * t - 1.0f; }
    if (p > 1.0f - dt) { float t = (p - 1.0f) / dt; return t * t + t + t + 1.0f; }
    return 0.0f;
}

static inline float fl_grimm_dark_wave(float p, float dt, float dark01, uint32_t mode)
{
    float s_sin = flm_sin_turns(p);
    float s_tri = flm_tri_blamp(p, dt);
    float s_saw = (2.0f * p - 1.0f) - fl_grimm_blep(p, dt);
    float warm_saw = 0.62f * s_saw + 0.38f * s_sin;

    switch (mode) {
    default:
    case FL_GRM_MDL_ABYSS: {
        float base = s_tri + (1.0f - dark01) * 0.45f * (warm_saw - s_tri);
        return 0.72f * base + 0.28f * s_sin;
    }
    case FL_GRM_MDL_CRYPT: {
        float sq = (p < 0.42f ? 1.0f : -1.0f) + fl_grimm_blep(p, dt);
        float p2 = p - 0.42f;
        if (p2 < 0.0f) p2 += 1.0f;
        sq -= fl_grimm_blep(p2, dt);
        return (0.58f * warm_saw + 0.42f * sq * (0.45f + 0.55f * (1.0f - dark01)));
    }
    case FL_GRM_MDL_DREAM:
        return s_tri + (0.35f + 0.55f * (1.0f - dark01)) * (warm_saw - s_tri);
    case FL_GRM_MDL_CHOIR: {
        float h2 = flm_sin_turns(p * 2.0f) * (dt * 2.0f < 0.42f ? 1.0f : 0.0f);
        return 0.68f * warm_saw + 0.22f * s_tri + 0.20f * h2;
    }
    }
}

static inline void fl_grimm_note_on(fl_grimm_vst_t *vs, float init_ph01, uint32_t seed)
{
    memset(vs, 0, sizeof(*vs));
    vs->ph1 = init_ph01;
    vs->ph2 = fl_grimm_wrap01(vs->ph1 + 0.37f);
    vs->sub_ph = fl_grimm_wrap01(vs->ph1 * 0.5f + 0.11f);
    vs->rng = seed ? seed : 0x60606752u;
    vs->inited = 1u;
}

static inline void fl_grimm_render_voice_f32(fl_grimm_vst_t *vs, float fs, uint32_t mode,
                                             float dark01, float det01, float ghost01, float dust01,
                                             float cut_c, float dt_base_in,
                                             float *out_y, uint32_t n)
{
    if (!vs || !out_y || n == 0u) return;

    float r1 = ((int32_t)(fl_grimm_rng(&vs->rng) >> 16) - 32768) * (1.0f / 32768.0f);
    float r2 = ((int32_t)(fl_grimm_rng(&vs->rng) >> 16) - 32768) * (1.0f / 32768.0f);
    vs->drift1 = flm_clampf(vs->drift1 * 0.992f + r1 * 0.032f, -1.0f, 1.0f);
    vs->drift2 = flm_clampf(vs->drift2 * 0.992f + r2 * 0.032f, -1.0f, 1.0f);

    float dt_base = dt_base_in > 0.42f ? 0.42f : dt_base_in;
    float spread_cents = 3.0f + 38.0f * det01;
    float dt1 = dt_base * flm_exp2f((-spread_cents * 0.5f + vs->drift1 * (3.0f + 8.0f * det01)) * (1.0f / 1200.0f));
    float dt2 = dt_base * flm_exp2f(( spread_cents * 0.5f + vs->drift2 * (3.0f + 8.0f * det01)) * (1.0f / 1200.0f));
    float dt_sub = dt_base * 0.50f;
    if (dt1 > 0.43f) dt1 = 0.43f;
    if (dt2 > 0.43f) dt2 = 0.43f;

    float fpos = ghost01 * 4.0f;
    uint32_t fseg = (uint32_t)fpos;
    if (fseg > 3u) fseg = 3u;
    float ffrac = fpos - (float)fseg;

    float fa1[3], fa2[3], fa3[3];
    for (uint32_t f = 0u; f < 3u; f++) {
        float fhz = FL_GRIMM_FMT_HZ[fseg][f] + ffrac * (FL_GRIMM_FMT_HZ[fseg + 1u][f] - FL_GRIMM_FMT_HZ[fseg][f]);
        if (fhz > fs * 0.38f) fhz = fs * 0.38f;
        float g = flm_tanf(FLM_PI * fhz / fs);
        float k = (f == 0u) ? 0.24f : (f == 1u) ? 0.20f : 0.28f;
        fa1[f] = 1.0f / (1.0f + g * (g + k));
        fa2[f] = g * fa1[f];
        fa3[f] = g * fa2[f];
    }
    float ghost_mix = (mode == FL_GRM_MDL_CHOIR) ? (0.35f + 0.65f * ghost01) : (0.12f + 0.72f * ghost01);

    float fc_hz = 75.0f * flm_exp2f(cut_c * (7.2f / 127.0f));
    if (fc_hz > fs * 0.40f) fc_hz = fs * 0.40f;
    float g_lp = flm_tanf(FLM_PI * fc_hz / fs);
    float k_lp = (mode == FL_GRM_MDL_CRYPT) ? 1.28f : 1.55f;
    float a1_lp = 1.0f / (1.0f + g_lp * (g_lp + k_lp));
    float a2_lp = g_lp * a1_lp;
    float a3_lp = g_lp * a2_lp;

    float dg = flm_tanf(FLM_PI * 2400.0f / fs);
    float da1 = 1.0f / (1.0f + dg * (dg + 0.38f));
    float da2 = dg * da1;
    float da3 = dg * da2;

    float sub_w = (mode == FL_GRM_MDL_ABYSS) ? (0.48f + 0.24f * dark01) : (0.18f + 0.32f * dark01);
    float hiss_gain = 0.045f * dust01;
    float dust_prob = 0.0006f + 0.0032f * dust01;

    float svf_s1 = vs->svf_s1, svf_s2 = vs->svf_s2;
    float dust_lp = vs->dust_lp, dust_bp1 = vs->dust_bp1, dust_bp2 = vs->dust_bp2;
    float dc_x = vs->dc_x, dc_y = vs->dc_y;

    for (uint32_t i = 0u; i < n; i++) {
        float o1 = fl_grimm_dark_wave(vs->ph1, dt1, dark01, mode);
        float o2 = fl_grimm_dark_wave(vs->ph2, dt2, dark01, mode);
        float os = flm_sin_turns(vs->sub_ph);
        vs->ph1    = fl_grimm_wrap01(vs->ph1 + dt1);
        vs->ph2    = fl_grimm_wrap01(vs->ph2 + dt2);
        vs->sub_ph = fl_grimm_wrap01(vs->sub_ph + dt_sub);

        float osc_mix = (0.50f * o1 + 0.50f * o2 + sub_w * os) / (1.0f + 0.45f * sub_w);

        float choir = 0.0f;
        if (ghost_mix > 0.01f) {
            FL_ALIGN16 float fv1_a[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
            FL_ALIGN16 static const float FW[4] = { 0.55f, 0.42f, 0.25f, 0.0f };
            for (uint32_t f = 0u; f < 3u; f++) {
                float fv3 = osc_mix - vs->fmt_s2[f];
                float fv1 = fa1[f] * vs->fmt_s1[f] + fa2[f] * fv3;
                float fv2 = vs->fmt_s2[f] + fa2[f] * vs->fmt_s1[f] + fa3[f] * fv3;
                vs->fmt_s1[f] = 2.0f * fv1 - vs->fmt_s1[f];
                vs->fmt_s2[f] = 2.0f * fv2 - vs->fmt_s2[f];
                fv1_a[f] = fv1;
            }
            choir = fl_vhsum4(fl_vmul4(fl_vload4(fv1_a), fl_vload4(FW)));
        }

        float body = osc_mix * (1.0f - 0.35f * ghost_mix) + choir * (0.95f * ghost_mix);

        float v3 = body - svf_s2;
        float v1 = a1_lp * svf_s1 + a2_lp * v3;
        float v2 = svf_s2 + a2_lp * svf_s1 + a3_lp * v3;
        svf_s1 = 2.0f * v1 - svf_s1;
        svf_s2 = 2.0f * v2 - svf_s2;
        float filtered = v2;

        if (dust01 > 0.005f) {
            uint32_t r = fl_grimm_rng(&vs->rng);
            float wn = ((int32_t)(r >> 16) - 32768) * (1.0f / 32768.0f);
            float ur = (float)(r & 0xFFFFu) * (1.0f / 65536.0f);
            dust_lp = dust_lp * 0.78f + wn * 0.22f;
            float crack = (ur < dust_prob) ? (((r & 0x10000u) ? 1.0f : -1.0f) * (0.35f + 0.55f * dust01)) : 0.0f;
            float dv3 = crack - dust_bp2;
            float dv1 = da1 * dust_bp1 + da2 * dv3;
            float dv2 = dust_bp2 + da2 * dust_bp1 + da3 * dv3;
            dust_bp1 = 2.0f * dv1 - dust_bp1;
            dust_bp2 = 2.0f * dv2 - dust_bp2;
            filtered += dust_lp * hiss_gain + dv1 * (0.22f * dust01);
        }

        float dc = filtered - dc_x + 0.9965f * dc_y;
        dc_x = filtered;
        dc_y = dc;

        float u0, u1;
        flm_hiir_2x_up(&vs->hiir_up, dc * 1.45f, &u0, &u1);
        u0 = flm_softclip_adaa2(u0, &vs->adaa_out);
        u1 = flm_softclip_adaa2(u1, &vs->adaa_out);
        out_y[i] = flm_hiir_2x_down(&vs->hiir_dn, u0, u1);
    }

    for (uint32_t f = 0u; f < 3u; f++) {
        vs->fmt_s1[f] = fl_grimm_flushf(vs->fmt_s1[f]);
        vs->fmt_s2[f] = fl_grimm_flushf(vs->fmt_s2[f]);
    }
    vs->svf_s1   = fl_grimm_flushf(svf_s1);
    vs->svf_s2   = fl_grimm_flushf(svf_s2);
    vs->dust_lp  = fl_grimm_flushf(dust_lp);
    vs->dust_bp1 = fl_grimm_flushf(dust_bp1);
    vs->dust_bp2 = fl_grimm_flushf(dust_bp2);
    vs->dc_x     = fl_grimm_flushf(dc_x);
    vs->dc_y     = fl_grimm_flushf(dc_y);
}

static inline uint32_t fl_grimm_post_f32(fl_grimm_post_t *gm, float fs,
                                         float wow01, float cav01,
                                         const float *in_x, float *out_mid, float *out_side,
                                         uint32_t n)
{
    static const uint32_t FDN_LEN[4] = { FL_GRIMM_L0, FL_GRIMM_L1, FL_GRIMM_L2, FL_GRIMM_L3 };
    static const uint32_t FDN_OFF[4] = { 0u, FL_GRIMM_L0, FL_GRIMM_L0 + FL_GRIMM_L1, FL_GRIMM_L0 + FL_GRIMM_L1 + FL_GRIMM_L2 };

    if (!gm || !in_x || !out_mid || !out_side || n == 0u) return 0u;
    if (!gm->inited) gm->inited = 1u;

    uint32_t wow_inc = (uint32_t)(0.34f / fs * 4294967296.0f);
    uint32_t flt_inc = (uint32_t)(4.60f / fs * 4294967296.0f);
    float fb_gain = 0.25f + 0.56f * cav01;
    float damp_a  = 0.32f + 0.42f * (1.0f - cav01 * 0.5f);
    float cav_mix = cav01 * 0.58f;
    float tape_drv = 1.0f + 1.15f * wow01;

    for (uint32_t i = 0u; i < n; i++) {
        float x = in_x[i];
        gm->tape_buf[gm->tape_w & (FL_GRIMM_TAPE_LEN - 1u)] = x;
        gm->wow_ph += wow_inc;
        gm->flt_ph += flt_inc;
        float wow = flm_sin_turns((float)gm->wow_ph * (1.0f / 4294967296.0f));
        float flt = flm_sin_turns((float)gm->flt_ph * (1.0f / 4294967296.0f));
        float d_smp = 16.0f + wow01 * (34.0f * (0.5f + 0.5f * wow) + 6.5f * flt);
        int32_t d_i = (int32_t)d_smp;
        float d_f = d_smp - (float)d_i;
        uint32_t mask = FL_GRIMM_TAPE_LEN - 1u;
        float tm1 = gm->tape_buf[(gm->tape_w - (uint32_t)d_i + 1u) & mask];
        float t0  = gm->tape_buf[(gm->tape_w - (uint32_t)d_i) & mask];
        float t1  = gm->tape_buf[(gm->tape_w - (uint32_t)d_i - 1u) & mask];
        float t2  = gm->tape_buf[(gm->tape_w - (uint32_t)d_i - 2u) & mask];
        float xt = flm_hermite4(d_f, tm1, t0, t1, t2);
        gm->tape_w++;

        float tu0, tu1;
        flm_hiir_2x_up(&gm->tape_up, (xt + 0.10f * wow01 * xt * xt) * tape_drv, &tu0, &tu1);
        tu0 = flm_softclip_adaa2(tu0, &gm->tape_adaa);
        tu1 = flm_softclip_adaa2(tu1, &gm->tape_adaa);
        float tape_sat = flm_hiir_2x_down(&gm->tape_dn, tu0, tu1) / (1.0f + 0.35f * wow01);
        float tdc = tape_sat - gm->tape_dc_x + 0.9965f * gm->tape_dc_y;
        gm->tape_dc_x = tape_sat;
        gm->tape_dc_y = tdc;
        float dry_tape = x + wow01 * (tdc - x);

        float rd[4];
        for (uint32_t k = 0u; k < 4u; k++) {
            float raw = gm->fdn_buf[FDN_OFF[k] + gm->fdn_w[k]];
            gm->fdn_lp[k] = fl_grimm_flushf(gm->fdn_lp[k] * (1.0f - damp_a) + raw * damp_a);
            rd[k] = gm->fdn_lp[k];
        }

        gm->shim_ph = fl_grimm_wrap01(gm->shim_ph + 0.00085f);
        float sh_a_ph = gm->shim_ph;
        float sh_b_ph = fl_grimm_wrap01(gm->shim_ph + 0.5f);
        float sh_a_w  = 0.5f - 0.5f * flm_cosf(FLM_TAU * sh_a_ph);
        float sh_b_w  = 1.0f - sh_a_w;
        float sh_span = (float)(FL_GRIMM_L1 - 4u);
        float pos_a = (float)gm->fdn_w[1] + sh_a_ph * sh_span;
        float pos_b = (float)gm->fdn_w[1] + sh_b_ph * sh_span;
        uint32_t a1 = (uint32_t)pos_a % FL_GRIMM_L1;
        uint32_t a0 = (a1 + FL_GRIMM_L1 - 1u) % FL_GRIMM_L1;
        uint32_t a2 = (a1 + 1u) % FL_GRIMM_L1;
        uint32_t a3 = (a1 + 2u) % FL_GRIMM_L1;
        float fa = pos_a - (float)(uint32_t)pos_a;
        uint32_t b1 = (uint32_t)pos_b % FL_GRIMM_L1;
        uint32_t b0 = (b1 + FL_GRIMM_L1 - 1u) % FL_GRIMM_L1;
        uint32_t b2 = (b1 + 1u) % FL_GRIMM_L1;
        uint32_t b3 = (b1 + 2u) % FL_GRIMM_L1;
        float fb = pos_b - (float)(uint32_t)pos_b;
        float sa = flm_hermite4(fa,
                                gm->fdn_buf[FDN_OFF[1] + a0],
                                gm->fdn_buf[FDN_OFF[1] + a1],
                                gm->fdn_buf[FDN_OFF[1] + a2],
                                gm->fdn_buf[FDN_OFF[1] + a3]);
        float sb = flm_hermite4(fb,
                                gm->fdn_buf[FDN_OFF[1] + b0],
                                gm->fdn_buf[FDN_OFF[1] + b1],
                                gm->fdn_buf[FDN_OFF[1] + b2],
                                gm->fdn_buf[FDN_OFF[1] + b3]);
        float shim = (sa * sh_a_w + sb * sh_b_w) * 0.16f * cav01;

        float h0 = 0.5f * ( rd[0] + rd[1] + rd[2] + rd[3]);
        float h1 = 0.5f * ( rd[0] - rd[1] + rd[2] - rd[3]);
        float h2 = 0.5f * ( rd[0] + rd[1] - rd[2] - rd[3]);
        float h3 = 0.5f * ( rd[0] - rd[1] - rd[2] + rd[3]);

        float fdin = dry_tape * 0.45f;
        float in_l[4] = {
            fl_grimm_tanhf(fdin + fb_gain * h0 + shim),
            fl_grimm_tanhf(fdin + fb_gain * h1 - shim * 0.7f),
            fl_grimm_tanhf(fdin + fb_gain * h2 + shim * 0.5f),
            fl_grimm_tanhf(fdin + fb_gain * h3)
        };
        for (uint32_t k = 0u; k < 4u; k++) {
            gm->fdn_buf[FDN_OFF[k] + gm->fdn_w[k]] = fl_grimm_flushf(in_l[k]);
            gm->fdn_w[k]++;
            if (gm->fdn_w[k] >= FDN_LEN[k]) gm->fdn_w[k] = 0u;
        }

        float wet_l = 0.5f * (rd[0] + rd[2]);
        float wet_r = 0.5f * (rd[1] + rd[3]);
        float mid_wet  = 0.5f * (wet_l + wet_r);
        float side_wet = 0.5f * (wet_l - wet_r);

        out_mid[i]  = flm_softclip_adaa2((dry_tape * (1.0f - 0.25f * cav_mix) + mid_wet * cav_mix * 1.45f) * 1.85f, &gm->mid_adaa);
        out_side[i] = flm_softclip_adaa2((side_wet * cav_mix * 1.65f + (wow * 0.08f * wow01 * dry_tape)) * 1.85f, &gm->side_adaa);
    }

    gm->tape_dc_x = fl_grimm_flushf(gm->tape_dc_x);
    gm->tape_dc_y = fl_grimm_flushf(gm->tape_dc_y);
    return (gm->tail_left > 0u) ? 1u : 0u;
}

#ifdef __cplusplus
}
#endif

#endif /* FL_ORIG_GRIMM_KERNEL_H */
