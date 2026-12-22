/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * Clean-room Dark Ambient, Dungeon Synth & Deathdream Synthesizer for Felucca Unleashed:
 *   #60 GRIMM (ENG_GRIMM, ENGI_GRIMM = 60u)
 *   Credits: inspired by and crediting GRiMMBIENT/grimm (GPL-3.0-only)
 *
 * Zero heap, zero libm calls (uses dsp_float.h), NaN/denormal guarded:
 *   - Twin detuned dark oscillators + sub-octave shadow & random thermal drift
 *   - 3-band spectral formant ghost-choir bank (OO -> OH -> AH -> AE -> EE)
 *   - Tape hiss & vinyl crackle/dust generator
 *   - Part-level slow wow/flutter tape saturator + 4-line cavernous harmonic feedback FDN
 *
 * Stereo Integration Note:
 *   grimm_post() writes Mid (L+R)/2 to out[] and Side (L-R)/2 to grimm_side[part][CTL]
 *   (guarded by grimm_sd[part]) for fx.c stereo widening.
 */
#ifndef UNLEASHED_ENG_GRIMM_C
#define UNLEASHED_ENG_GRIMM_C

#include "../dsp_float.h"
#include "../../fl_simd.h"

#ifndef ENGI_GRIMM
#define ENGI_GRIMM 60u
#endif

#define GRIMM_POLY      12u
#define GRIMM_TAPE_LEN  256u
#define GRIMM_L0        787u
#define GRIMM_L1        1061u
#define GRIMM_L2        1429u
#define GRIMM_L3        1877u
#define GRIMM_FDN_LEN   (GRIMM_L0 + GRIMM_L1 + GRIMM_L2 + GRIMM_L3)
#define GRIMM_TAIL_MAX  320u

enum {
    GRM_MDL_ABYSS = 0,
    GRM_MDL_CRYPT,
    GRM_MDL_DREAM,
    GRM_MDL_CHOIR,
    GRM_MDL_N
};

static const char *const N_GRIMM_MODE[GRM_MDL_N] = {
    "ABYSS", "CRYPT", "DREAM", "CHOIR"
};

/* Dark ghost-choir formant frequencies (Hz) across 5 spectral vowels */
static const float GRIMM_FMT_HZ[5][3] = {
    { 300.0f,  820.0f, 2240.0f }, /* OO */
    { 410.0f,  760.0f, 2320.0f }, /* OH */
    { 620.0f, 1080.0f, 2450.0f }, /* AH */
    { 530.0f, 1520.0f, 2560.0f }, /* AE */
    { 340.0f, 1980.0f, 2780.0f }, /* EE */
};

typedef struct {
    float    ph1, ph2, sub_ph;
    float    drift1, drift2;
    float    fmt_s1[3], fmt_s2[3];
    float    svf_s1, svf_s2;
    float    dust_lp, dust_bp1, dust_bp2;
    float    dc_x, dc_y;
    fm_adaa2_t    adaa_out;
    dsp_hiir_2x_t hiir_up;
    dsp_hiir_2x_t hiir_dn;
    uint32_t rng;
    uint8_t  inited;
} grimm_vst_t;

typedef struct {
    grimm_vst_t v[GRIMM_POLY];
    float    tape_buf[GRIMM_TAPE_LEN];
    float    fdn_buf[GRIMM_FDN_LEN];
    float    fdn_lp[4];
    float    shim_ph;
    float    tape_dc_x, tape_dc_y;
    fm_adaa2_t    tape_adaa, mid_adaa, side_adaa;
    dsp_hiir_2x_t tape_up, tape_dn;
    uint32_t tape_w;
    uint32_t fdn_w[4];
    uint32_t wow_ph, flt_ph;
    uint32_t tail_left;
    uint8_t  inited;
} grimm_mem_t;

#ifdef ENG_MEM_FITS
ENG_MEM_FITS("GRIMM", sizeof(grimm_mem_t));
#else
_Static_assert(sizeof(grimm_mem_t) <= 34816u, "GRIMM state over ENG_MEM_PART");
#endif

static int32_t grimm_side[NPART][CTL];
static uint8_t grimm_sd[NPART];

static inline float grimm_clampf(float x, float lo, float hi)
{
    return x < lo ? lo : (x > hi ? hi : x);
}

static inline float grimm_flushf(float x)
{
    if (!(x >= -16.0f && x <= 16.0f))
        return 0.0f;
    return fm_flush(x);
}

static inline float grimm_wrap01(float p)
{
    return p - fm_floorf(p);
}

static inline float grimm_tanhf(float x)
{
    if (x >= 3.0f) return 1.0f;
    if (x <= -3.0f) return -1.0f;
    float x2 = x * x;
    return x * (27.0f + x2) / (27.0f + 9.0f * x2);
}

static inline uint32_t grimm_rng(uint32_t *s)
{
    uint32_t x = *s ? *s : 0x6752494Du;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *s = x;
    return x;
}

static inline float grimm_blep(float p, float dt)
{
    if (dt <= 1e-6f || dt >= 0.45f)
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

static inline float grimm_dark_wave(float p, float dt, float dark01, uint32_t mode)
{
    float s_sin = fm_sin_turns(p);
    float s_tri = fm_tri_blamp(p, dt);
    float s_saw = (2.0f * p - 1.0f) - grimm_blep(p, dt);
    float warm_saw = 0.62f * s_saw + 0.38f * s_sin;

    switch (mode) {
    default:
    case GRM_MDL_ABYSS: {
        float base = s_tri + (1.0f - dark01) * 0.45f * (warm_saw - s_tri);
        return 0.72f * base + 0.28f * s_sin;
    }
    case GRM_MDL_CRYPT: {
        float sq = (p < 0.42f ? 1.0f : -1.0f) + grimm_blep(p, dt);
        float p2 = p - 0.42f;
        if (p2 < 0.0f) p2 += 1.0f;
        sq -= grimm_blep(p2, dt);
        return (0.58f * warm_saw + 0.42f * sq * (0.45f + 0.55f * (1.0f - dark01)));
    }
    case GRM_MDL_DREAM: {
        return s_tri + (0.35f + 0.55f * (1.0f - dark01)) * (warm_saw - s_tri);
    }
    case GRM_MDL_CHOIR: {
        float h2 = fm_sin_turns(p * 2.0f) * (dt * 2.0f < 0.42f ? 1.0f : 0.0f);
        return 0.68f * warm_saw + 0.22f * s_tri + 0.20f * h2;
    }
    }
}

static void grimm_note_on(track_t *t, voice_t *v)
{
    uint32_t p_idx = (uint32_t)(t - trk) % NPART;
    uint32_t vi = (uint32_t)(v - t->v);
    grimm_mem_t *gm = (grimm_mem_t *)ENG_MEM(p_idx);
    grimm_vst_t *vs;

    if (vi >= GRIMM_POLY)
        return;
    vs = &gm->v[vi];
    memset(vs, 0, sizeof *vs);
    vs->ph1 = (float)v->ph[0] * (1.0f / 4294967296.0f);
    vs->ph2 = grimm_wrap01(vs->ph1 + 0.37f);
    vs->sub_ph = grimm_wrap01(vs->ph1 * 0.5f + 0.11f);
    vs->rng = (v->age * 2654435761u) ^ ((p_idx + 1u) * 0x9E3779B9u) ^ ((vi + 1u) * 0x85EBCA6Bu) ^ 0x60606752u;
    if (!vs->rng) vs->rng = 0x60606752u;
    vs->inited = 1u;
}

static void grimm_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    uint32_t p_idx = (uint32_t)(t - trk) % NPART;
    uint32_t vi = (uint32_t)(v - t->v);
    grimm_mem_t *gm = (grimm_mem_t *)ENG_MEM(p_idx);
    grimm_vst_t *vs;
    const int16_t *p = t->p;

    if (vi >= GRIMM_POLY || n == 0u || n > CTL)
        return;
    vs = &gm->v[vi];

    uint32_t mode   = (uint32_t)clamp(p[P_E7], 0, GRM_MDL_N - 1);
    float dark01    = grimm_clampf(((float)p[P_E0] + (float)(m->shape - (64 << 8)) * (1.0f / 256.0f)) * (1.0f / 127.0f), 0.0f, 1.0f);
    float det01     = (float)clamp(p[P_E1], 0, 127) * (1.0f / 127.0f);
    float ghost01   = (float)clamp(p[P_E2], 0, 127) * (1.0f / 127.0f);
    float dust01    = (float)clamp(p[P_E3], 0, 127) * (1.0f / 127.0f);

    /* Slow analog pitch wander on twin dark oscillators */
    float r1 = ((int32_t)(grimm_rng(&vs->rng) >> 16) - 32768) * (1.0f / 32768.0f);
    float r2 = ((int32_t)(grimm_rng(&vs->rng) >> 16) - 32768) * (1.0f / 32768.0f);
    vs->drift1 = grimm_clampf(vs->drift1 * 0.992f + r1 * 0.032f, -1.0f, 1.0f);
    vs->drift2 = grimm_clampf(vs->drift2 * 0.992f + r2 * 0.032f, -1.0f, 1.0f);

    uint32_t base_inc = m->inc ? m->inc : 1u;
    float dt_base = (float)base_inc * (1.0f / 4294967296.0f);
    if (dt_base > 0.42f) dt_base = 0.42f;

    float spread_cents = 3.0f + 38.0f * det01;
    float dt1 = dt_base * fm_exp2f((-spread_cents * 0.5f + vs->drift1 * (3.0f + 8.0f * det01)) * (1.0f / 1200.0f));
    float dt2 = dt_base * fm_exp2f(( spread_cents * 0.5f + vs->drift2 * (3.0f + 8.0f * det01)) * (1.0f / 1200.0f));
    float dt_sub = dt_base * 0.50f;
    if (dt1 > 0.43f) dt1 = 0.43f;
    if (dt2 > 0.43f) dt2 = 0.43f;

    /* 3-band spectral formant ghost-choir coefficients */
    float fpos = ghost01 * 4.0f;
    uint32_t fseg = (uint32_t)fpos;
    if (fseg > 3u) fseg = 3u;
    float ffrac = fpos - (float)fseg;

    float fa1[3], fa2[3], fa3[3];
    uint32_t f;
    for (f = 0; f < 3u; f++) {
        float fhz = GRIMM_FMT_HZ[fseg][f] + ffrac * (GRIMM_FMT_HZ[fseg + 1u][f] - GRIMM_FMT_HZ[fseg][f]);
        if (fhz > (float)FS * 0.38f) fhz = (float)FS * 0.38f;
        float g = fm_tanf(FM_PI * fhz / (float)FS);
        float k = (f == 0u) ? 0.24f : (f == 1u) ? 0.20f : 0.28f;
        fa1[f] = 1.0f / (1.0f + g * (g + k));
        fa2[f] = g * fa1[f];
        fa3[f] = g * fa2[f];
    }
    float ghost_mix = (mode == GRM_MDL_CHOIR) ? (0.35f + 0.65f * ghost01) : (0.12f + 0.72f * ghost01);

    /* Dark lowpass ZDF tone filter */
    int32_t cut_q8 = (p[P_E4] << 8) + m->cutoff + ((v->pitch16 - 54 * 16) << 1);
    float cut_c = grimm_clampf((float)cut_q8 * (1.0f / 256.0f), 0.0f, 127.0f);
    float fc_hz = 75.0f * fm_exp2f(cut_c * (7.2f / 127.0f));
    if (fc_hz > (float)FS * 0.40f) fc_hz = (float)FS * 0.40f;
    float g_lp = fm_tanf(FM_PI * fc_hz / (float)FS);
    float k_lp = (mode == GRM_MDL_CRYPT) ? 1.28f : 1.55f;
    float a1_lp = 1.0f / (1.0f + g_lp * (g_lp + k_lp));
    float a2_lp = g_lp * a1_lp;
    float a3_lp = g_lp * a2_lp;

    /* Vinyl dust bandpass resonator (~2.4 kHz) */
    float dg = fm_tanf(FM_PI * 2400.0f / (float)FS);
    float da1 = 1.0f / (1.0f + dg * (dg + 0.38f));
    float da2 = dg * da1;
    float da3 = dg * da2;

    float sub_w = (mode == GRM_MDL_ABYSS) ? (0.48f + 0.24f * dark01) : (0.18f + 0.32f * dark01);
    float hiss_gain = 0.045f * dust01;
    float dust_prob = 0.0006f + 0.0032f * dust01;

    float svf_s1 = vs->svf_s1, svf_s2 = vs->svf_s2;
    float dust_lp = vs->dust_lp, dust_bp1 = vs->dust_bp1, dust_bp2 = vs->dust_bp2;
    float dc_x = vs->dc_x, dc_y = vs->dc_y;
    uint32_t i;

    for (i = 0; i < n; i++) {
        float o1 = grimm_dark_wave(vs->ph1, dt1, dark01, mode);
        float o2 = grimm_dark_wave(vs->ph2, dt2, dark01, mode);
        float os = fm_sin_turns(vs->sub_ph);
        vs->ph1    = grimm_wrap01(vs->ph1 + dt1);
        vs->ph2    = grimm_wrap01(vs->ph2 + dt2);
        vs->sub_ph = grimm_wrap01(vs->sub_ph + dt_sub);

        float osc_mix = (0.50f * o1 + 0.50f * o2 + sub_w * os) / (1.0f + 0.45f * sub_w);

        /* v5.28: 4-lane SIMD spectral formant ghost-choir bank */
        float choir = 0.0f;
        if (ghost_mix > 0.01f) {
            FL_ALIGN16 float fv1_a[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
            FL_ALIGN16 static const float FW[4] = { 0.55f, 0.42f, 0.25f, 0.0f };
            for (f = 0; f < 3u; f++) {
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

        /* Dark lowpass ZDF filter */
        float v3 = body - svf_s2;
        float v1 = a1_lp * svf_s1 + a2_lp * v3;
        float v2 = svf_s2 + a2_lp * svf_s1 + a3_lp * v3;
        svf_s1 = 2.0f * v1 - svf_s1;
        svf_s2 = 2.0f * v2 - svf_s2;
        float filtered = v2;

        /* Tape hiss & vinyl dust */
        if (dust01 > 0.005f) {
            uint32_t r = grimm_rng(&vs->rng);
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
        dsp_hiir_2x_up(&vs->hiir_up, dc * 1.45f, &u0, &u1);
        u0 = fm_tanh_adaa2(u0, &vs->adaa_out);
        u1 = fm_tanh_adaa2(u1, &vs->adaa_out);
        float y = dsp_hiir_2x_down(&vs->hiir_dn, u0, u1);
        int32_t samp = (int32_t)(y * 29000.0f);
        out[i] += voice_amp(samp, m, i);
    }

    for (f = 0; f < 3u; f++) {
        vs->fmt_s1[f] = grimm_flushf(vs->fmt_s1[f]);
        vs->fmt_s2[f] = grimm_flushf(vs->fmt_s2[f]);
    }
    vs->svf_s1   = grimm_flushf(svf_s1);
    vs->svf_s2   = grimm_flushf(svf_s2);
    vs->dust_lp  = grimm_flushf(dust_lp);
    vs->dust_bp1 = grimm_flushf(dust_bp1);
    vs->dust_bp2 = grimm_flushf(dust_bp2);
    vs->dc_x     = grimm_flushf(dc_x);
    vs->dc_y     = grimm_flushf(dc_y);
}

static uint32_t grimm_post(track_t *t, int32_t *out, uint32_t n)
{
    uint32_t p_idx = (uint32_t)(t - trk) % NPART;
    grimm_mem_t *gm = (grimm_mem_t *)ENG_MEM(p_idx);
    float wow01 = (float)clamp(t->p[P_E5], 0, 127) * (1.0f / 127.0f);
    float cav01 = (float)clamp(t->p[P_E6], 0, 127) * (1.0f / 127.0f);
    uint32_t i;
    int any_in = 0;

    grimm_sd[p_idx] = 0u;
    if (n == 0u || n > CTL)
        return 0u;

    for (i = 0; i < n; i++) {
        if (out[i] != 0) {
            any_in = 1;
            break;
        }
    }

    if (any_in) {
        gm->tail_left = (cav01 > 0.02f) ? GRIMM_TAIL_MAX : 12u;
    } else if (gm->tail_left > 0u) {
        gm->tail_left--;
    } else {
        return 0u;
    }

    if (!gm->inited) {
        gm->inited = 1u;
    }

    static const uint32_t FDN_LEN[4] = { GRIMM_L0, GRIMM_L1, GRIMM_L2, GRIMM_L3 };
    static const uint32_t FDN_OFF[4] = { 0u, GRIMM_L0, GRIMM_L0 + GRIMM_L1, GRIMM_L0 + GRIMM_L1 + GRIMM_L2 };

    uint32_t wow_inc = (uint32_t)(0.34f / (float)FS * 4294967296.0f);
    uint32_t flt_inc = (uint32_t)(4.60f / (float)FS * 4294967296.0f);
    float fb_gain = 0.25f + 0.56f * cav01; /* * 0.5 Hadamard norm -> <= 0.405 * 2 = 0.81 stable */
    float damp_a  = 0.32f + 0.42f * (1.0f - cav01 * 0.5f);
    float cav_mix = cav01 * 0.58f;
    float tape_drv = 1.0f + 1.15f * wow01;

    for (i = 0; i < n; i++) {
        float x = (float)out[i] * (1.0f / 32768.0f);

        /* 1. Slow tape wow/flutter delay & magnetic hysteresis saturation */
        gm->tape_buf[gm->tape_w & (GRIMM_TAPE_LEN - 1u)] = x;
        gm->wow_ph += wow_inc;
        gm->flt_ph += flt_inc;
        float wow = fm_sin_turns((float)gm->wow_ph * (1.0f / 4294967296.0f));
        float flt = fm_sin_turns((float)gm->flt_ph * (1.0f / 4294967296.0f));
        float d_smp = 16.0f + wow01 * (34.0f * (0.5f + 0.5f * wow) + 6.5f * flt);
        int32_t d_i = (int32_t)d_smp;
        float d_f = d_smp - (float)d_i;
        uint32_t mask = GRIMM_TAPE_LEN - 1u;
        float tm1 = gm->tape_buf[(gm->tape_w - (uint32_t)d_i + 1u) & mask];
        float t0  = gm->tape_buf[(gm->tape_w - (uint32_t)d_i) & mask];
        float t1  = gm->tape_buf[(gm->tape_w - (uint32_t)d_i - 1u) & mask];
        float t2  = gm->tape_buf[(gm->tape_w - (uint32_t)d_i - 2u) & mask];
        float xt = fm_hermite4(d_f, tm1, t0, t1, t2);
        gm->tape_w++;

        float tu0, tu1;
        dsp_hiir_2x_up(&gm->tape_up, (xt + 0.10f * wow01 * xt * xt) * tape_drv, &tu0, &tu1);
        tu0 = fm_tanh_adaa2(tu0, &gm->tape_adaa);
        tu1 = fm_tanh_adaa2(tu1, &gm->tape_adaa);
        float tape_sat = dsp_hiir_2x_down(&gm->tape_dn, tu0, tu1) / (1.0f + 0.35f * wow01);
        float tdc = tape_sat - gm->tape_dc_x + 0.9965f * gm->tape_dc_y;
        gm->tape_dc_x = tape_sat;
        gm->tape_dc_y = tdc;
        float dry_tape = x + wow01 * (tdc - x);

        /* 2. Cavernous 4-line Hadamard harmonic feedback FDN */
        float rd[4];
        uint32_t k;
        for (k = 0; k < 4u; k++) {
            uint32_t idx = gm->fdn_w[k];
            float raw = gm->fdn_buf[FDN_OFF[k] + idx];
            gm->fdn_lp[k] = grimm_flushf(gm->fdn_lp[k] * (1.0f - damp_a) + raw * damp_a);
            rd[k] = gm->fdn_lp[k];
        }

        /* Dual-tap 180-degree Hann-windowed ghost harmonic feedback tap (click-free wrap!) */
        gm->shim_ph = grimm_wrap01(gm->shim_ph + 0.00085f);
        float sh_a_ph = gm->shim_ph;
        float sh_b_ph = grimm_wrap01(gm->shim_ph + 0.5f);
        float sh_a_w  = 0.5f - 0.5f * fm_cosf(FM_TWO_PI * sh_a_ph);
        float sh_b_w  = 1.0f - sh_a_w;
        float sh_span = (float)(GRIMM_L1 - 4u);
        float pos_a = (float)gm->fdn_w[1] + sh_a_ph * sh_span;
        float pos_b = (float)gm->fdn_w[1] + sh_b_ph * sh_span;
        uint32_t a1 = (uint32_t)pos_a % GRIMM_L1;
        uint32_t a0 = (a1 + GRIMM_L1 - 1u) % GRIMM_L1;
        uint32_t a2 = (a1 + 1u) % GRIMM_L1;
        uint32_t a3 = (a1 + 2u) % GRIMM_L1;
        float fa = pos_a - (float)(uint32_t)pos_a;
        uint32_t b1 = (uint32_t)pos_b % GRIMM_L1;
        uint32_t b0 = (b1 + GRIMM_L1 - 1u) % GRIMM_L1;
        uint32_t b2 = (b1 + 1u) % GRIMM_L1;
        uint32_t b3 = (b1 + 2u) % GRIMM_L1;
        float fb = pos_b - (float)(uint32_t)pos_b;
        float sa = fm_hermite4(fa,
                               gm->fdn_buf[FDN_OFF[1] + a0],
                               gm->fdn_buf[FDN_OFF[1] + a1],
                               gm->fdn_buf[FDN_OFF[1] + a2],
                               gm->fdn_buf[FDN_OFF[1] + a3]);
        float sb = fm_hermite4(fb,
                               gm->fdn_buf[FDN_OFF[1] + b0],
                               gm->fdn_buf[FDN_OFF[1] + b1],
                               gm->fdn_buf[FDN_OFF[1] + b2],
                               gm->fdn_buf[FDN_OFF[1] + b3]);
        float shim = (sa * sh_a_w + sb * sh_b_w) * 0.16f * cav01;

        /* 4x4 Hadamard orthogonal mixing (* 0.5) */
        float h0 = 0.5f * ( rd[0] + rd[1] + rd[2] + rd[3]);
        float h1 = 0.5f * ( rd[0] - rd[1] + rd[2] - rd[3]);
        float h2 = 0.5f * ( rd[0] + rd[1] - rd[2] - rd[3]);
        float h3 = 0.5f * ( rd[0] - rd[1] - rd[2] + rd[3]);

        float fdin = dry_tape * 0.45f;
        float in_l[4] = {
            grimm_tanhf(fdin + fb_gain * h0 + shim),
            grimm_tanhf(fdin + fb_gain * h1 - shim * 0.7f),
            grimm_tanhf(fdin + fb_gain * h2 + shim * 0.5f),
            grimm_tanhf(fdin + fb_gain * h3)
        };
        for (k = 0; k < 4u; k++) {
            gm->fdn_buf[FDN_OFF[k] + gm->fdn_w[k]] = grimm_flushf(in_l[k]);
            gm->fdn_w[k]++;
            if (gm->fdn_w[k] >= FDN_LEN[k])
                gm->fdn_w[k] = 0u;
        }

        float wet_l = 0.5f * (rd[0] + rd[2]);
        float wet_r = 0.5f * (rd[1] + rd[3]);
        float mid_wet  = 0.5f * (wet_l + wet_r);
        float side_wet = 0.5f * (wet_l - wet_r);

        float mid_out  = fm_tanh_adaa2((dry_tape * (1.0f - 0.25f * cav_mix) + mid_wet * cav_mix * 1.45f) * 1.85f, &gm->mid_adaa);
        float side_out = fm_tanh_adaa2((side_wet * cav_mix * 1.65f + (wow * 0.08f * wow01 * dry_tape)) * 1.85f, &gm->side_adaa);

        out[i] = (int32_t)(mid_out * 29000.0f);
        grimm_side[p_idx][i] = (int32_t)(side_out * 29000.0f);
    }

    gm->tape_dc_x = grimm_flushf(gm->tape_dc_x);
    gm->tape_dc_y = grimm_flushf(gm->tape_dc_y);
    grimm_sd[p_idx] = 1u;
    return (gm->tail_left > 0u) ? 1u : 0u;
}

/* ---------------------------------------------------------------------------
 * 24 Dark Atmospheric, Dungeon Synth & Deathdream Presets
 * {DARKNS, DETUNE, GHOST, DUST, TONE, WOW/FL, CAVERN, MODE}, {A,D,S,R}, fenv, mono, FX, PAT
 * --------------------------------------------------------------------------- */
static const preset_t GRIMM_PRESETS[27] = {
    { "VOID DRONE", { 84, 58, 56, 36, 68, 46, 86, GRM_MDL_ABYSS }, { 42, 92, 118, 86 }, 14, 0, FX(0, 32, 34, 68), PAT(5) },
    { "CATACOMB", { 66, 48, 72, 28, 74, 34, 92, GRM_MDL_CRYPT }, { 24, 88, 114, 78 }, 18, 0, FX(0, 26, 38, 72), PAT(5) },
    { "DEATH DRUM", { 72, 62, 64, 78, 70, 74, 84, GRM_MDL_DREAM }, { 36, 90, 116, 82 }, 16, 0, FX(0, 38, 42, 66), PAT(5) },
    { "GHOST CHOIR", { 54, 44,108, 22, 86, 42, 88, GRM_MDL_CHOIR }, { 46, 94, 120, 88 }, 14, 0, FX(0, 34, 36, 74), PAT(5) },
    { "CRYPTS",   { 62, 36, 42, 18, 80, 24, 76, GRM_MDL_CRYPT }, { 12, 84, 112, 64 }, 20, 0, FX(0, 22, 30, 62), PAT(6) },
    { "VHS FOG",  { 78, 68, 52, 96, 62, 92, 78, GRM_MDL_DREAM }, { 32, 88, 114, 76 }, 12, 0, FX(0, 42, 46, 64), PAT(5) },

    { "OBSIDIAN", { 96, 52, 34, 24, 60, 32, 96, GRM_MDL_ABYSS }, { 38, 92, 118, 84 }, 16, 0, FX(0, 28, 36, 70), PAT(5) },
    { "NOCTURNE", { 58, 46, 82, 30, 78, 48, 82, GRM_MDL_CHOIR }, { 28, 88, 114, 74 }, 18, 0, FX(0, 30, 34, 66), PAT(6) },
    { "MOSS TOMB", { 74, 40, 60, 44, 68, 54, 90, GRM_MDL_CRYPT }, { 20, 86, 112, 70 }, 16, 0, FX(0, 24, 38, 68), PAT(5) },
    { "TAPE ROT", { 82, 74, 48,112, 58,116, 74, GRM_MDL_DREAM }, { 26, 84, 110, 68 }, 14, 0, FX(4, 36, 48, 60), PAT(5) },
    { "BLACK WAVEGUIDE", { 88, 64, 38, 20, 72, 38, 86, GRM_MDL_ABYSS }, { 14, 84, 110, 66 }, 22, 1, FX(6, 20, 28, 58), PAT(2) },
    { "SPECTRAL TOMB", { 48, 56,118, 26, 92, 52, 94, GRM_MDL_CHOIR }, { 40, 92, 118, 86 }, 14, 0, FX(0, 38, 40, 76), PAT(5) },

    { "DEEP SEA", { 98, 50, 68, 18, 56, 58, 98, GRM_MDL_ABYSS }, { 48, 96, 120, 90 }, 12, 0, FX(0, 34, 42, 78), PAT(5) },
    { "RUST ORGAN", { 52, 34, 46, 48, 84, 64, 72, GRM_MDL_CRYPT }, {  6, 80, 114, 56 }, 18, 0, FX(4, 24, 30, 56), PAT(6) },
    { "HOLLOW METAL", { 68, 54, 92, 34, 76, 44, 88, GRM_MDL_CHOIR }, { 34, 90, 116, 80 }, 16, 0, FX(0, 32, 36, 70), PAT(5) },
    { "ASH WIND", { 76, 78, 74, 88, 74, 68, 92, GRM_MDL_DREAM }, { 44, 92, 116, 84 }, 14, 0, FX(0, 40, 44, 72), PAT(13) },

    { "DUNGEON",  { 60, 32, 54, 24, 82, 28, 78, GRM_MDL_CRYPT }, {  8, 82, 110, 58 }, 20, 0, FX(0, 20, 32, 62), PAT(6) },
    { "WRAITH",   { 64, 66,112, 40, 88, 60, 96, GRM_MDL_CHOIR }, { 36, 90, 116, 82 }, 16, 0, FX(0, 36, 44, 76), PAT(13) },
    { "DUSK PAD", { 70, 52, 62, 52, 72, 62, 82, GRM_MDL_DREAM }, { 38, 90, 118, 80 }, 14, 0, FX(0, 38, 38, 66), PAT(5) },
    { "SUB ABYSS", {110, 42, 28, 16, 54, 30, 84, GRM_MDL_ABYSS }, { 16, 86, 114, 68 }, 24, 1, FX(4, 18, 24, 54), PAT(2) },

    { "BELL CRY", { 46, 48, 84, 32, 94, 46, 90, GRM_MDL_CRYPT }, {  4, 88,  86, 72 }, 22, 0, FX(0, 28, 40, 72), PAT(7) },
    { "STATIC MIST", { 80, 70, 58,120, 66, 84, 80, GRM_MDL_DREAM }, { 30, 88, 114, 74 }, 14, 0, FX(4, 34, 42, 64), PAT(13) },
    { "WINTER VOID", { 66, 58, 98, 46, 80, 56, 94, GRM_MDL_CHOIR }, { 42, 92, 118, 86 }, 16, 0, FX(0, 36, 42, 74), PAT(5) },
    { "ETERNUM",  { 90, 60, 76, 38, 70, 50,104, GRM_MDL_ABYSS }, { 48, 94, 120, 92 }, 14, 0, FX(0, 40, 46, 80), PAT(5) },
    /* 24..26 (+3): Cosmic Horror / Eldritch Monster Presets */
    { "COSMIC:ABYSSAL CALL", {118, 68, 96, 44, 52, 64,116, GRM_MDL_ABYSS }, { 52, 98, 122, 96 }, 14, 0, FX(0, 38, 46, 84), PAT(5) },
    { "COSMIC:UMIBOZU",      {106, 76,114, 58, 60, 72,120, GRM_MDL_CHOIR }, { 48, 98, 124, 94 }, 12, 0, FX(0, 42, 48, 86), PAT(5) },
    { "COSMIC:NIDHOGG",      {122, 62, 84, 38, 48, 54,112, GRM_MDL_CRYPT }, { 44, 96, 122, 92 }, 16, 1, FX(4, 34, 42, 82), PAT(2) },
};

static const engine_t ENG_GRIMM = {
    .name       = "GRIMM",
    .page_title = { "DARK OSC", "CAVERN" },
    .edit = {
        { "DARKNS", F_PCT,    0, 127,          64, 0,            0 },
        { "DETUNE", F_PCT,    0, 127,          48, 0,            0 },
        { "GHOST",  F_PCT,    0, 127,          68, 0,            0 },
        { "DUST",   F_PCT,    0, 127,          36, 0,            0 },
        { "TONE",   F_CUTOFF, 0, 127,          74, 0,            0 },
        { "WOW/FL", F_PCT,    0, 127,          44, 0,            0 },
        { "CAVERN", F_PCT,    0, 127,          78, 0,            0 },
        { "MODE",   F_ENUM,   0, GRM_MDL_N - 1, 0, N_GRIMM_MODE, 0 },
    },
    .presets  = GRIMM_PRESETS,
    .npresets = NELEM(GRIMM_PRESETS),
    .knob     = { P_E2, P_E3, P_E5, P_E6 },
    .poly     = GRIMM_POLY,
    .mem      = (uint16_t)sizeof(grimm_mem_t),
    .keep     = 0u,
    .note_on  = grimm_note_on,
    .render   = grimm_render,
    .post     = grimm_post,
};

#endif /* UNLEASHED_ENG_GRIMM_C */
