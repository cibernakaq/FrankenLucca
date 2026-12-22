/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * #64 NOISE PRO (ENG_NOISEPRO, ENGI_NOISEPRO = 64u):
 *   Clean-room modern stateful procedural noise synthesizer for Felucca Unleashed:
 *     0: VELVET   — Decorrelated ternary {-1, 0, +1} velvet-noise grid impulses
 *     1: PERLIN   — Continuous 1D Perlin / fBm aerodynamic turbulence + dual sweeping ZDF resonators
 *     2: WDF-NZ   — Wave-Digital-Filter nonlinear diode/tanh colored noise shaper
 *     3: RESO-3   — 3-band tuned modal Foley resonator bank (impulse + turbulence excited)
 *     4: SHPRD    — 6-band Shepard / Risset endlessly rising or falling spectral noise
 *     5: CRACKL   — Poisson electrical crackle bursts + deep sub-rumble bed
 *     6: BITGLCH  — Sample-accurate chaotic XOR / LFSR glitch bursts + pitch-tracked ring mod
 *     7: DUST3D   — Decorrelated dual-channel micro-particle cloud + Haas micro-diffusion
 *
 * Zero heap allocations, zero libm calls (uses dsp_float.h), NaN/denormal guarded.
 */
#ifndef UNLEASHED_ENG_NOISEPRO_C
#define UNLEASHED_ENG_NOISEPRO_C

#include "../dsp_float.h"

#ifndef ENGI_NOISEPRO
#define ENGI_NOISEPRO 64u
#endif

#define NOISEPRO_POLY    16u
#define NOISEPRO_SH_B    6u
#define NOISEPRO_D3_LEN  32u

enum {
    NP_VELVET = 0,
    NP_PERLIN,
    NP_WDFNZ,
    NP_RESO3,
    NP_SHPRD,
    NP_CRACKL,
    NP_BITGLCH,
    NP_DUST3D,
    NP_ALGO_N
};

static const char *const N_NOISEPRO_ALGO[NP_ALGO_N] = {
    "VELVET", "PERLIN", "WDF-NZ", "RESO-3", "SHPRD", "CRACKL", "BITGLCH", "DUST3D"
};

typedef struct {
    uint32_t rng;
    uint32_t rng2;
    uint32_t lfsr;
    float    velvet_cnt;
    float    velvet_td;
    float    velvet_pos;
    float    velvet_sign;
    float    perlin_ph;
    float    perlin_g0;
    float    perlin_g1;
    float    fbm_ph[3];
    float    fbm_g0[3];
    float    fbm_g1[3];
    float    gust_ph;
    float    gust_g0;
    float    gust_g1;
    float    svf1_s1, svf1_s2;
    float    svf2_s1, svf2_s2;
    float    svf3_s1, svf3_s2;
    float    sh_ph;
    float    sh_s1[NOISEPRO_SH_B];
    float    sh_s2[NOISEPRO_SH_B];
    float    pink_b0, pink_b1, pink_b2;
    float    brown_lp, hp_prev, wdf_c;
    float    crack_env, crack_dec;
    float    rm_ph, bit_ph, bit_hold;
    float    d3_dl[NOISEPRO_D3_LEN];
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
} noisepro_vst_t;

typedef struct {
    noisepro_vst_t v[NOISEPRO_POLY];
} noisepro_mem_t;

#ifdef ENG_MEM_FITS
ENG_MEM_FITS("NOISEPRO", sizeof(noisepro_mem_t));
#else
_Static_assert(sizeof(noisepro_mem_t) <= 34816u, "NOISEPRO state over ENG_MEM_PART");
#endif

static inline float noisepro_flushf(float x)
{
    if (!(x >= -16.0f && x <= 16.0f))
        return 0.0f;
    return fm_flush(x);
}

static inline uint32_t noisepro_rng(uint32_t *s)
{
    uint32_t x = *s ? *s : 0x4E50524Fu;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *s = x;
    return x;
}

static inline float noisepro_uni(uint32_t *s)
{
    return (float)(noisepro_rng(s) >> 8) * (1.0f / 16777216.0f);
}

static inline float noisepro_bipo(uint32_t *s)
{
    return noisepro_uni(s) * 2.0f - 1.0f;
}

static inline float noisepro_fade5(float t)
{
    return t * t * t * (t * (t * 6.0f - 15.0f) + 10.0f);
}

static inline float noisepro_perlin_step(float *ph, float *g0, float *g1, float inc, uint32_t *rng)
{
    float p = *ph + inc;
    while (p >= 1.0f) {
        p -= 1.0f;
        *g0 = *g1;
        *g1 = noisepro_bipo(rng);
    }
    *ph = p;
    float u = noisepro_fade5(p);
    float a = (*g0) * p;
    float b = (*g1) * (p - 1.0f);
    return (a + u * (b - a)) * 1.85f;
}

static inline void noisepro_svf_coef(float fc_hz, float k, float inv_fs, float *a1, float *a2, float *a3)
{
    float fc = fm_clampf(fc_hz, 24.0f, 0.42f / inv_fs);
    float g = fm_tanf(FM_PI * fc * inv_fs);
    float aa1 = 1.0f / (1.0f + g * (g + k));
    *a1 = aa1;
    *a2 = g * aa1;
    *a3 = g * (*a2);
}

static inline void noisepro_svf_step(float x, float a1, float a2, float a3, float *s1, float *s2, float *lp, float *bp)
{
    float v3 = x - *s2;
    float v1 = a1 * (*s1) + a2 * v3;
    float v2 = (*s2) + a2 * (*s1) + a3 * v3;
    *s1 = fm_clampf(2.0f * v1 - (*s1), -12.0f, 12.0f);
    *s2 = fm_clampf(2.0f * v2 - (*s2), -12.0f, 12.0f);
    *bp = v1;
    *lp = v2;
}

static void noisepro_vst_reset(noisepro_vst_t *vs, uint32_t seed)
{
    uint32_t k;
    for (k = 0u; k < (uint32_t)sizeof(*vs); k++)
        ((uint8_t *)vs)[k] = 0u;
    vs->rng  = seed ? seed : 0x243F6A88u;
    vs->rng2 = (seed ^ 0xA5A55A5Au) ? (seed ^ 0xA5A55A5Au) : 0x85EBCA6Bu;
    vs->lfsr = (vs->rng & 0x7FFFFFu) | 1u;
    vs->velvet_sign = 1.0f;
    vs->perlin_g0 = noisepro_bipo(&vs->rng);
    vs->perlin_g1 = noisepro_bipo(&vs->rng);
    for (k = 0u; k < 3u; k++) {
        vs->fbm_g0[k] = noisepro_bipo(&vs->rng);
        vs->fbm_g1[k] = noisepro_bipo(&vs->rng);
    }
    vs->gust_g0 = noisepro_bipo(&vs->rng);
    vs->gust_g1 = noisepro_bipo(&vs->rng);
    vs->crack_dec = 0.96f;
    vs->inited = 1u;
}

static void noisepro_note_on(track_t *t, voice_t *v)
{
    uint32_t p = (uint32_t)(t - trk);
    uint32_t vi = (uint32_t)(v - t->v);
    noisepro_mem_t *mem;
    uint32_t seed;
    if (p >= NPART || vi >= NOISEPRO_POLY)
        return;
    mem = (noisepro_mem_t *)ENG_MEM(p);
    seed = ((uint32_t)v->note + 1u) * 0x9E3779B9u ^ (uint32_t)v->fine * 0x85EBCA6Bu;
    noisepro_vst_reset(&mem->v[vi], seed);
}

static void noisepro_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    uint32_t ti = (uint32_t)(t - trk);
    uint32_t vi = (uint32_t)(v - t->v);
    const int16_t *p = t->p;
    noisepro_mem_t *mem;
    noisepro_vst_t *vs;
    uint32_t algo, i;
    float fs = (float)FS;
    float inv_fs = 1.0f / fs;
    float color01, dens01, cut_v, res01, trk01, turb01, space01;
    float pitch_st, note_hz, fc_base, fc;
    float ma1, ma2, ma3, mk, mbpg, mmix;
    float fa1 = 0.0f, fa2 = 0.0f, fa3 = 0.0f;
    float fb1 = 0.0f, fb2 = 0.0f, fb3 = 0.0f;
    float fc1 = 0.0f, fc2 = 0.0f, fc3 = 0.0f;
    float sh_a1[NOISEPRO_SH_B], sh_a2[NOISEPRO_SH_B], sh_a3[NOISEPRO_SH_B], sh_w[NOISEPRO_SH_B];
    float sh_k = 0.35f, sh_bpg = 1.0f;
    float r3_gain[3] = {1.0f, 0.72f, 0.52f};
    int32_t *vside = ul_voice_side_ptr();
    int is_dust3d = 0;

    if (ti >= NPART || vi >= NOISEPRO_POLY || n == 0u)
        return;
    mem = (noisepro_mem_t *)ENG_MEM(ti);
    vs = &mem->v[vi];
    if (!vs->inited) {
        uint32_t seed = ((uint32_t)v->note + 1u) * 0x9E3779B9u ^ ((vi + 1u) * 0x243F6A88u);
        noisepro_vst_reset(vs, seed);
    }

    algo    = (uint32_t)clamp(p[P_E0], 0, NP_ALGO_N - 1);
    color01 = fm_clampf(((float)p[P_E1] + (m ? (float)(m->shape - (64 << 8)) * (0.5f / 256.0f) : 0.0f)) * (1.0f / 127.0f), 0.0f, 1.0f);
    dens01  = (float)clamp(p[P_E2], 0, 127) * (1.0f / 127.0f);
    cut_v   = fm_clampf((float)p[P_E3] + (m ? (float)m->cutoff * (1.0f / 256.0f) : 0.0f), 0.0f, 127.0f);
    res01   = (float)clamp(p[P_E4], 0, 127) * (1.0f / 127.0f);
    trk01   = (float)clamp(p[P_E5], 0, 127) * (1.0f / 127.0f);
    turb01  = (float)clamp(p[P_E6], 0, 127) * (1.0f / 127.0f);
    space01 = (float)clamp(p[P_E7], 0, 127) * (1.0f / 127.0f);

    pitch_st = (m ? (float)m->pitch16 * (1.0f / 16.0f) : 60.0f) - 60.0f;
    note_hz  = 440.0f * fm_exp2f((pitch_st + 60.0f - 69.0f) * (1.0f / 12.0f));
    fc_base  = 35.0f * fm_exp2f((cut_v * (1.0f / 127.0f)) * 8.85f);
    fc       = fm_clampf(fc_base * fm_exp2f(pitch_st * trk01 * (1.0f / 12.0f)), 32.0f, fs * 0.42f);

    /* Main SVF (morphs LP -> resonant BP as RES/Q increases) */
    mk   = 2.0f - 1.88f * res01;
    mbpg = fm_sqrtf(mk) * 1.45f;
    mmix = res01;
    noisepro_svf_coef(fc, mk, inv_fs, &ma1, &ma2, &ma3);

    /* Algorithm-specific block setup */
    if (algo == NP_PERLIN) {
        float gust_inc = (0.35f + 3.2f * turb01) * (float)n * inv_fs;
        float gust = noisepro_perlin_step(&vs->gust_ph, &vs->gust_g0, &vs->gust_g1, gust_inc, &vs->rng);
        float k_wind = fm_clampf(1.35f - 1.15f * res01, 0.16f, 1.50f);
        float f1 = fc * (1.0f + 0.34f * turb01 * gust);
        float f2 = fc * (1.52f - 0.28f * turb01 * gust);
        noisepro_svf_coef(f1, k_wind, inv_fs, &fa1, &fa2, &fa3);
        noisepro_svf_coef(f2, k_wind * 1.15f, inv_fs, &fb1, &fb2, &fb3);
    } else if (algo == NP_RESO3) {
        float q_k = fm_clampf(0.55f - 0.49f * res01, 0.055f, 0.60f);
        float ratio2 = color01 < 0.5f ? (1.50f + (2.58f - 1.50f) * (color01 * 2.0f))
                                      : (2.58f + (2.76f - 2.58f) * ((color01 - 0.5f) * 2.0f));
        float ratio3 = color01 < 0.5f ? (2.00f + (4.18f - 2.00f) * (color01 * 2.0f))
                                      : (4.18f + (5.40f - 4.18f) * ((color01 - 0.5f) * 2.0f));
        float gust_inc = (1.2f + 5.0f * turb01) * (float)n * inv_fs;
        float mod = noisepro_perlin_step(&vs->gust_ph, &vs->gust_g0, &vs->gust_g1, gust_inc, &vs->rng);
        float f1 = fc * (1.0f + 0.04f * turb01 * mod);
        float f2 = fc * ratio2 * (1.0f - 0.05f * turb01 * mod);
        float f3 = fc * ratio3 * (1.0f + 0.06f * turb01 * mod);
        noisepro_svf_coef(f1, q_k, inv_fs, &fa1, &fa2, &fa3);
        noisepro_svf_coef(f2, q_k * 1.1f, inv_fs, &fb1, &fb2, &fb3);
        noisepro_svf_coef(f3, q_k * 1.25f, inv_fs, &fc1, &fc2, &fc3);
        float comp = fm_sqrtf(q_k) * 1.55f;
        r3_gain[0] = comp;
        r3_gain[1] = comp * 0.72f;
        r3_gain[2] = comp * 0.52f;
    } else if (algo == NP_SHPRD) {
        uint32_t b;
        float spd = (dens01 - 0.5f) * 0.75f; /* octaves/sec normalized over 6-octave span */
        float f_lo = fm_clampf(fc * 0.14f, 34.0f, 320.0f);
        float mod = noisepro_perlin_step(&vs->gust_ph, &vs->gust_g0, &vs->gust_g1, 1.5f * (float)n * inv_fs, &vs->rng);
        vs->sh_ph += spd * (float)n * inv_fs;
        vs->sh_ph -= fm_floorf(vs->sh_ph);
        sh_k = fm_clampf(0.46f - 0.40f * res01, 0.05f, 0.50f);
        sh_bpg = fm_sqrtf(sh_k) * 1.65f;
        for (b = 0u; b < NOISEPRO_SH_B; b++) {
            float u = vs->sh_ph + (float)b * (1.0f / (float)NOISEPRO_SH_B);
            u -= fm_floorf(u);
            float fk = f_lo * fm_exp2f(u * 6.0f + 0.15f * turb01 * mod);
            float env = 0.5f * (1.0f - fm_cosf(FM_TWO_PI * u));
            float tilt = 1.0f + (color01 - 0.5f) * 1.1f * (u - 0.5f);
            sh_w[b] = env * fm_clampf(tilt, 0.2f, 1.8f);
            noisepro_svf_coef(fk, sh_k, inv_fs, &sh_a1[b], &sh_a2[b], &sh_a3[b]);
        }
    } else if (algo == NP_CRACKL) {
        noisepro_svf_coef(fc, fm_clampf(1.2f - 1.05f * res01, 0.14f, 1.2f), inv_fs, &fa1, &fa2, &fa3);
        noisepro_svf_coef(48.0f + 160.0f * (1.0f - color01), 1.4f, inv_fs, &fb1, &fb2, &fb3);
    } else if (algo == NP_DUST3D) {
        float k3 = fm_clampf(1.2f - 1.04f * res01, 0.14f, 1.2f);
        noisepro_svf_coef(fc * (1.0f - 0.08f * turb01), k3, inv_fs, &fa1, &fa2, &fa3);
        noisepro_svf_coef(fc * (1.0f + 0.09f * turb01), k3, inv_fs, &fb1, &fb2, &fb3);
    }

    is_dust3d = (algo == NP_DUST3D);
    for (i = 0u; i < n; i++) {
        float y = 0.0f;
        float y_side = 0.0f;

        switch (algo) {
        case NP_VELVET: {
            float rate_hz = 38.0f * fm_exp2f(dens01 * 9.5f); /* 38 Hz .. ~27.5 kHz */
            float td = fm_clampf(fs / rate_hz, 1.4f, 1400.0f);
            float imp = 0.0f;
            if (vs->velvet_cnt <= 0.0f) {
                vs->velvet_td = td;
                float jitter = 0.15f + 0.85f * turb01;
                vs->velvet_pos = (0.5f * (1.0f - jitter) + noisepro_uni(&vs->rng) * jitter) * td;
                vs->velvet_sign = (noisepro_rng(&vs->rng) & 1u) ? 1.0f : -1.0f;
            }
            if (vs->velvet_cnt >= vs->velvet_pos && vs->velvet_cnt < vs->velvet_pos + 1.0f) {
                float amp_comp = fm_clampf(fm_sqrtf(td) * 0.42f, 0.80f, 1.05f);
                imp = vs->velvet_sign * amp_comp;
            }
            vs->velvet_cnt += 1.0f;
            if (vs->velvet_cnt >= vs->velvet_td) {
                vs->velvet_cnt -= vs->velvet_td;
                vs->velvet_td = td;
                float jitter = 0.15f + 0.85f * turb01;
                vs->velvet_pos = (0.5f * (1.0f - jitter) + noisepro_uni(&vs->rng) * jitter) * td;
                vs->velvet_sign = (noisepro_rng(&vs->rng) & 1u) ? 1.0f : -1.0f;
            }

            /* Continuous spectral tilt: brown -> white -> bright airy high-shelf */
            vs->brown_lp = vs->brown_lp * 0.96f + imp * 0.20f;
            float hp_v = imp - vs->hp_prev;
            vs->hp_prev = vs->hp_prev * 0.55f + imp * 0.45f;
            float colored = color01 < 0.5f ? (vs->brown_lp * (1.0f - color01 * 2.0f) + imp * (color01 * 2.0f))
                                           : (imp + hp_v * ((color01 - 0.5f) * 0.55f));

            float lp, bp;
            noisepro_svf_step(colored, ma1, ma2, ma3, &vs->svf1_s1, &vs->svf1_s2, &lp, &bp);
            y = lp + (bp * mbpg - lp) * mmix;
            break;
        }

        case NP_PERLIN: {
            float base_hz = (120.0f * fm_exp2f(dens01 * 5.8f)) * fm_exp2f(pitch_st * trk01 * (1.0f / 12.0f));
            float inc0 = fm_clampf(base_hz * inv_fs, 0.0005f, 0.36f);
            float pers = 0.28f + 0.56f * (1.0f - color01);
            float n0 = noisepro_perlin_step(&vs->perlin_ph, &vs->perlin_g0, &vs->perlin_g1, inc0, &vs->rng);
            float n1 = noisepro_perlin_step(&vs->fbm_ph[0], &vs->fbm_g0[0], &vs->fbm_g1[0], fm_minf(inc0 * 2.13f, 0.42f), &vs->rng);
            float n2 = noisepro_perlin_step(&vs->fbm_ph[1], &vs->fbm_g0[1], &vs->fbm_g1[1], fm_minf(inc0 * 4.47f, 0.45f), &vs->rng);
            float wn = noisepro_bipo(&vs->rng);
            float turb = (n0 + pers * n1 + pers * pers * n2) * 0.56f + wn * (0.10f + 0.22f * color01);
            float lp1, bp1, lp2, bp2;
            noisepro_svf_step(turb, fa1, fa2, fa3, &vs->svf1_s1, &vs->svf1_s2, &lp1, &bp1);
            noisepro_svf_step(turb, fb1, fb2, fb3, &vs->svf2_s1, &vs->svf2_s2, &lp2, &bp2);
            float b1 = lp1 + (bp1 * 1.35f - lp1) * (0.25f + 0.75f * res01);
            float b2 = lp2 + (bp2 * 1.35f - lp2) * (0.25f + 0.75f * res01);
            y = 0.62f * b1 + 0.48f * b2;
            break;
        }

        case NP_WDFNZ: {
            float wn = noisepro_bipo(&vs->rng);
            float grit = (noisepro_uni(&vs->rng2) < (0.001f + 0.035f * dens01)) ? noisepro_bipo(&vs->rng2) * (1.2f * dens01) : 0.0f;
            float src = wn * 0.72f + grit;

            /* 3-pole Kellet pink + brown + blue/violet tilt */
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

            /* WDF RC diode nonlinear scattering junction */
            float drv = 0.85f + 2.6f * space01 + 0.8f * turb01;
            float a = col * drv + 0.42f * vs->wdf_c;
            float a_sq = fm_clampf(a, -8.0f, 8.0f);
            float nl = fm_tanh_adaa1(a, &vs->adaa_wdf_x1, &vs->adaa_wdf_F1) + 0.10f * fm_tanhf(a_sq * a_sq);
            vs->wdf_c = fm_clampf(0.72f * vs->wdf_c + 0.28f * (a - 1.35f * nl), -4.0f, 4.0f);

            float lp, bp;
            noisepro_svf_step(nl, ma1, ma2, ma3, &vs->svf1_s1, &vs->svf1_s2, &lp, &bp);
            y = lp + (bp * mbpg - lp) * mmix;
            break;
        }

        case NP_RESO3: {
            float rate_hz = 4.0f * fm_exp2f(dens01 * 9.5f);
            float prob = fm_clampf(rate_hz * inv_fs, 0.0001f, 0.28f);
            float u = noisepro_uni(&vs->rng);
            float imp = (u < prob) ? (noisepro_bipo(&vs->rng2) * fm_clampf(1.8f / fm_sqrtf(prob * 40.0f + 0.25f), 0.7f, 3.2f)) : 0.0f;
            float air = noisepro_bipo(&vs->rng) * (0.09f + 0.55f * turb01);
            float exc = imp + air;
            float l1, b1, l2, b2, l3, b3;
            noisepro_svf_step(exc, fa1, fa2, fa3, &vs->svf1_s1, &vs->svf1_s2, &l1, &b1);
            noisepro_svf_step(exc, fb1, fb2, fb3, &vs->svf2_s1, &vs->svf2_s2, &l2, &b2);
            noisepro_svf_step(exc, fc1, fc2, fc3, &vs->svf3_s1, &vs->svf3_s2, &l3, &b3);
            y = (b1 * r3_gain[0] + b2 * r3_gain[1] + b3 * r3_gain[2]) * 0.56f;
            break;
        }

        case NP_SHPRD: {
            float wn = noisepro_bipo(&vs->rng) * 0.78f;
            float acc = 0.0f;
            uint32_t b;
            for (b = 0u; b < NOISEPRO_SH_B; b++) {
                float lp, bp;
                noisepro_svf_step(wn, sh_a1[b], sh_a2[b], sh_a3[b], &vs->sh_s1[b], &vs->sh_s2[b], &lp, &bp);
                acc += bp * sh_bpg * sh_w[b];
            }
            y = acc * 0.95f;
            break;
        }

        case NP_CRACKL: {
            float wn = noisepro_bipo(&vs->rng);
            /* Sub-rumble bed */
            vs->brown_lp = 0.991f * vs->brown_lp + wn * 0.11f;
            float swell = 0.65f + 0.35f * noisepro_perlin_step(&vs->gust_ph, &vs->gust_g0, &vs->gust_g1, 2.5f * inv_fs, &vs->rng2);
            float l_sub, b_sub;
            noisepro_svf_step(vs->brown_lp * 2.4f * swell, fb1, fb2, fb3, &vs->svf2_s1, &vs->svf2_s2, &l_sub, &b_sub);

            /* Poisson electrical / fire crackle bursts */
            float rate = 2.2f * fm_exp2f(dens01 * 8.5f);
            if (noisepro_uni(&vs->rng) < fm_clampf(rate * inv_fs, 0.00005f, 0.09f)) {
                float amp = (0.55f + 0.65f * noisepro_uni(&vs->rng2)) * ((noisepro_rng(&vs->rng2) & 1u) ? 1.0f : -1.0f);
                vs->crack_env = fm_clampf(vs->crack_env + amp, -1.15f, 1.15f);
                vs->crack_dec = 0.91f + 0.080f * noisepro_uni(&vs->rng2);
            }
            vs->crack_env *= vs->crack_dec;
            float cr_in = vs->crack_env * 1.45f + wn * (0.08f + 0.18f * turb01);
            float l_cr, b_cr;
            noisepro_svf_step(cr_in, fa1, fa2, fa3, &vs->svf1_s1, &vs->svf1_s2, &l_cr, &b_cr);
            float cr_out = b_cr * (1.35f + 0.55f * res01) + l_cr * 0.42f;

            float sub_w = 1.0f - color01 * 0.85f;
            float cr_w  = 0.30f + color01 * 1.05f;
            y = l_sub * sub_w * 1.25f + cr_out * cr_w * 0.95f;
            break;
        }

        case NP_BITGLCH: {
            float clk_hz = fm_clampf(fc * (0.35f + 1.4f * (1.0f - color01)), 60.0f, fs * 0.48f);
            float inc = clk_hz * inv_fs;
            vs->bit_ph += inc;
            if (vs->bit_ph >= 1.0f) {
                vs->bit_ph -= fm_floorf(vs->bit_ph);
                if (noisepro_uni(&vs->rng) < (0.002f + 0.05f * dens01))
                    vs->lfsr ^= (noisepro_rng(&vs->rng) & 0x3FFFFu);
                if (!(vs->lfsr & 0x7FFFFFu))
                    vs->lfsr = 0x5A3C19u;
                uint32_t taps = 0x420000u ^ ((uint32_t)(color01 * 6.0f) << 12);
                uint32_t lsb = vs->lfsr & 1u;
                vs->lfsr = (vs->lfsr >> 1) ^ (lsb ? taps : 0u);
                uint32_t qmask = 0xFFu >> (uint32_t)(color01 * 5.0f);
                uint32_t byte_v = (vs->lfsr ^ (vs->lfsr >> 7)) & (qmask | 1u);
                vs->bit_hold = ((float)byte_v / (float)(qmask | 1u)) * 2.0f - 1.0f;
            }
            float rm_inc = fm_clampf(note_hz * (0.5f + 2.5f * color01) * inv_fs, 0.0002f, 0.45f);
            vs->rm_ph += rm_inc;
            if (vs->rm_ph >= 1.0f)
                vs->rm_ph -= 1.0f;
            float rm = fm_sin_turns(vs->rm_ph);
            float gl = vs->bit_hold * (1.0f - 0.65f * turb01 + 0.65f * turb01 * rm) * 1.15f;
            float lp, bp;
            noisepro_svf_step(gl, ma1, ma2, ma3, &vs->svf1_s1, &vs->svf1_s2, &lp, &bp);
            y = lp + (bp * mbpg - lp) * mmix;
            break;
        }

        case NP_DUST3D:
        default: {
            float rate = 45.0f * fm_exp2f(dens01 * 8.8f);
            float prob = fm_clampf(rate * inv_fs, 0.001f, 0.45f);
            float impA = (noisepro_uni(&vs->rng)  < prob) ? noisepro_bipo(&vs->rng)  * (0.72f / fm_sqrtf(prob * 16.0f + 0.55f)) : 0.0f;
            float impB = (noisepro_uni(&vs->rng2) < prob) ? noisepro_bipo(&vs->rng2) * (0.72f / fm_sqrtf(prob * 16.0f + 0.55f)) : 0.0f;
            float mistA = noisepro_bipo(&vs->rng)  * (0.16f + 0.28f * color01);
            float mistB = noisepro_bipo(&vs->rng2) * (0.16f + 0.28f * color01);

            float lA, bA, lB, bB;
            noisepro_svf_step(impA + mistA, fa1, fa2, fa3, &vs->svf1_s1, &vs->svf1_s2, &lA, &bA);
            noisepro_svf_step(impB + mistB, fb1, fb2, fb3, &vs->svf2_s1, &vs->svf2_s2, &lB, &bB);
            float chA = lA + (bA * 1.45f - lA) * res01;
            float chB = lB + (bB * 1.45f - lB) * res01;

            /* Modulated Haas micro-delay on channel B for 3D stereo-sum depth */
            vs->d3_lfo += (0.4f + 2.8f * turb01) * inv_fs;
            if (vs->d3_lfo >= 1.0f) vs->d3_lfo -= 1.0f;
            float d_tap = 4.0f + (16.0f * space01 + 6.0f * turb01) * (0.5f + 0.5f * fm_sin_turns(vs->d3_lfo));
            int32_t di = (int32_t)d_tap;
            float df = d_tap - (float)di;
            vs->d3_dl[vs->d3_wp & (NOISEPRO_D3_LEN - 1u)] = chB;
            float s0 = vs->d3_dl[(vs->d3_wp - (uint32_t)di) & (NOISEPRO_D3_LEN - 1u)];
            float s1 = vs->d3_dl[(vs->d3_wp - (uint32_t)di - 1u) & (NOISEPRO_D3_LEN - 1u)];
            vs->d3_wp++;
            float chB_del = s0 + df * (s1 - s0);
            float chA_s = chA * 1.18f;
            float chB_s = chB_del * 1.18f;
            y = (chA_s + chB_s) * 0.5f;
            y_side = (chB_s - chA_s) * 0.5f;
            break;
        }
        }

        /* SPACE/SAT: 2-stage allpass micro-diffusion + warm tanh saturation */
        if (space01 > 0.01f) {
            float g_ap = 0.36f * space01;
            float ap1 = -g_ap * y + vs->ap_s1;
            vs->ap_s1 = y + g_ap * ap1;
            float ap2 = -g_ap * ap1 + vs->ap_s2;
            vs->ap_s2 = ap1 + g_ap * ap2;
            y = y * (1.0f - 0.35f * space01) + ap2 * (0.42f * space01);
            y = fm_tanh_adaa1(y * (1.0f + 1.4f * space01), &vs->adaa_sp_x1, &vs->adaa_sp_F1);
        }

        /* DC Blocker & Soft Limiter */
        float dc = y - vs->dc_x + 0.9965f * vs->dc_y;
        vs->dc_x = y;
        vs->dc_y = dc;
        float y_out = fm_tanh_adaa1(dc * 0.96f, &vs->adaa_out_x1, &vs->adaa_out_F1);
        int32_t samp = (int32_t)(y_out * 31000.0f);
        out[i] += voice_amp(samp, m, i);
        if (is_dust3d) {
            float dc_s = y_side - vs->dc_x_s + 0.9965f * vs->dc_y_s;
            vs->dc_x_s = y_side;
            vs->dc_y_s = dc_s;
            float ys_out = fm_tanh_adaa1(dc_s * 1.15f, &vs->adaa_out_s_x1, &vs->adaa_out_s_F1);
            vside[i] = voice_amp((int32_t)(ys_out * 24000.0f), m, i);
        }
    }
    if (is_dust3d)
        ul_voice_side_commit();

    vs->dc_x_s   = noisepro_flushf(vs->dc_x_s);
    vs->dc_y_s   = noisepro_flushf(vs->dc_y_s);

    vs->svf1_s1  = noisepro_flushf(vs->svf1_s1);
    vs->svf1_s2  = noisepro_flushf(vs->svf1_s2);
    vs->svf2_s1  = noisepro_flushf(vs->svf2_s1);
    vs->svf2_s2  = noisepro_flushf(vs->svf2_s2);
    vs->svf3_s1  = noisepro_flushf(vs->svf3_s1);
    vs->svf3_s2  = noisepro_flushf(vs->svf3_s2);
    vs->pink_b0  = noisepro_flushf(vs->pink_b0);
    vs->pink_b1  = noisepro_flushf(vs->pink_b1);
    vs->pink_b2  = noisepro_flushf(vs->pink_b2);
    vs->brown_lp = noisepro_flushf(vs->brown_lp);
    vs->hp_prev  = noisepro_flushf(vs->hp_prev);
    vs->wdf_c    = noisepro_flushf(vs->wdf_c);
    vs->crack_env = noisepro_flushf(vs->crack_env);
    vs->ap_s1    = noisepro_flushf(vs->ap_s1);
    vs->ap_s2    = noisepro_flushf(vs->ap_s2);
    vs->dc_x     = noisepro_flushf(vs->dc_x);
    vs->dc_y     = noisepro_flushf(vs->dc_y);
    for (i = 0u; i < NOISEPRO_SH_B; i++) {
        vs->sh_s1[i] = noisepro_flushf(vs->sh_s1[i]);
        vs->sh_s2[i] = noisepro_flushf(vs->sh_s2[i]);
    }
}

/* 64 Curated, Level-Matched Presets (ZERO "INIT"):
 * {ALGO, COLOR, DENS, CUT, RES, TRK, TURB, SPACE}, {A,D,S,R}, fenv, mono, FX(dst,cho,dly,rev), PAT */
static const preset_t NOISEPRO_PRESETS[] = {
    { "VELVET AIR",   { NP_VELVET,  88, 112, 104,  18,  48,  34,  46 }, { 42, 90, 118, 82 }, 12, 0, FX(0, 32, 24, 72), PAT(5)  },
    { "SILK WIND",  { NP_PERLIN,  44,  58,  72,  82,  96,  64,  38 }, { 64, 92, 116, 88 }, 18, 0, FX(0, 28, 30, 76), PAT(5)  },
    { "WDF VINYL",  { NP_WDFNZ,   24,  48,  82,  26,  16,  32,  68 }, {  8, 78, 116, 58 },  8, 0, FX(4, 12, 16, 42), PAT(5)  },
    { "GLASS FRIC", { NP_RESO3,  112,  86,  92, 108, 116,  48,  44 }, { 14, 86, 104, 74 }, 16, 0, FX(0, 26, 36, 72), PAT(7)  },
    { "RISER SHEPARD", { NP_SHPRD,   84, 108,  76,  84,  64,  42,  52 }, { 48, 94, 120, 78 }, 22, 0, FX(0, 38, 34, 78), PAT(5)  },
    { "HEARTH FIRE", { NP_CRACKL,  64,  54,  86,  42,  12,  56,  34 }, { 18, 88, 118, 72 }, 10, 0, FX(4, 14, 20, 56), PAT(5)  },
    { "XOR TELEMETRY",  { NP_BITGLCH, 42,  76,  96,  52, 118,  72,  28 }, {  0, 68,  82, 42 }, 24, 0, FX(6, 18, 34, 44), PAT(3)  },
    { "3D SPARKS",  { NP_DUST3D,  92,  74, 102,  66,  84,  62,  84 }, { 12, 86, 112, 76 }, 14, 0, FX(0, 44, 38, 80), PAT(7)  },

    { "VELVET SNARE", { NP_VELVET,  74, 118,  98,  34,  32,  48,  52 }, {  0, 44,   0, 28 }, 34, 0, FX(12, 0, 12, 36), PAT(12) },
    { "CANYON BREEZE", { NP_PERLIN,  32,  42,  58,  94,  88,  86,  54 }, { 56, 94, 118, 92 }, 16, 0, FX(0, 36, 36, 82), PAT(5)  },
    { "TUBE NOISE", { NP_WDFNZ,   38,  28,  74,  22,  24,  28,  96 }, { 28, 86, 118, 68 }, 12, 0, FX(8, 20, 22, 54), PAT(5)  },
    { "BAMBOO RAIN",  { NP_RESO3,   64,  72,  84,  96, 104,  38,  36 }, {  0, 74,  88, 56 }, 22, 0, FX(0, 22, 30, 62), PAT(6)  },
    { "FALL ABYSS", { NP_SHPRD,   28,  20,  64,  78,  48,  46,  62 }, { 16, 98,  92, 94 }, 20, 0, FX(4, 34, 40, 84), PAT(8)  },
    { "DISTANT THUNDER", { NP_CRACKL,  14,  38,  44,  38,  16,  92,  48 }, { 14, 96,  64, 96 }, 28, 0, FX(10, 12, 32, 86), PAT(8) },
    { "CYBER GLITCH", { NP_BITGLCH, 86,  94, 108,  68, 124,  96,  42 }, {  0, 62,  64, 36 }, 28, 0, FX(8, 22, 32, 48), PAT(1)  },
    { "AURORA CLOUD", { NP_DUST3D,  78,  96,  88,  72,  92,  76,  96 }, { 46, 94, 120, 88 }, 14, 0, FX(0, 48, 42, 84), PAT(5)  },

    { "CRISP HAT",  { NP_VELVET, 114, 124, 116,  28,  24,  54,  24 }, {  0, 32,   0, 22 }, 18, 0, FX(4,  0,  8, 26), PAT(12) },
    { "BREATH PAD", { NP_PERLIN,  68,  72,  84,  74, 112,  52,  48 }, { 48, 92, 118, 84 }, 14, 0, FX(0, 34, 28, 72), PAT(5)  },
    { "VIOLET SATURATION", { NP_WDFNZ,  118,  64, 106,  44,  76,  40,  88 }, {  6, 78, 108, 52 }, 24, 0, FX(8, 24, 26, 54), PAT(3)  },
    { "TURBINE",    { NP_RESO3,  104, 118,  78, 102,  92,  74,  58 }, { 38, 90, 116, 78 }, 26, 0, FX(6, 28, 26, 66), PAT(5)  },
    { "HOVER MIST", { NP_SHPRD,   54,  64,  72,  68,  72,  64,  68 }, { 52, 94, 120, 90 }, 12, 0, FX(0, 42, 36, 82), PAT(5)  },
    { "GEIGER CLICK", { NP_CRACKL, 112,  68,  98,  84,  20,  28,  18 }, {  0, 56, 104, 34 }, 16, 0, FX(0,  0, 18, 38), PAT(12) },
    { "RING ZAP",   { NP_BITGLCH, 24,  48,  92,  46, 127, 118,  34 }, {  0, 52,  32, 32 }, 32, 1, FX(8, 16, 24, 40), PAT(1)  },
    { "COSMIC DUST", { NP_DUST3D,  58,  52,  76,  86,  64,  84, 104 }, { 34, 92, 118, 86 }, 16, 0, FX(0, 46, 44, 86), PAT(5)  },
    /* Folded NOISE presets */
    { "WIND ANALOG",  { NP_PERLIN,  64,  64,  70,  96, 118,  72,  44 }, { 80, 90, 110, 90 }, 16, 0, FX(0, 30, 20, 80), PAT(5)  },
    { "RAIN DUST",  { NP_DUST3D,  30, 105,  88,  80,  64,  40,  52 }, { 10, 90, 127, 70 }, 14, 0, FX(0,  0, 20, 70), PAT(5)  },
    { "ARCADE 7-BIT",  { NP_BITGLCH, 16, 112, 118,  24, 127,  84,  28 }, {  0, 80,   0, 50 }, 24, 0, FX(0,  0, 10, 20), PAT(3)  },
    { "METAL NOISE",  { NP_RESO3,   24,  44, 100,  48, 100,  36,  38 }, {  0, 75,  40, 60 }, 20, 0, FX(0, 20, 30, 45), PAT(7)  },
    /* T2-D Bizarre, Sci-Fi, Psychoacoustic & Experimental Foley Expansion (28..47) */
    { "NUMBERS STATION",    { NP_BITGLCH,  58,  34,  76,  78, 120, 110,  72 }, {  4, 84, 108, 52 }, 18, 1, FX(0, 14, 42, 68), PAT(3)  },
    { "ALIEN CICADA HIVE",  { NP_RESO3,   118, 102,  96,  94, 108,  92,  68 }, {  2, 76, 112, 54 }, 28, 0, FX(0, 34, 28, 64), PAT(7)  },
    { "ESCHER VORTEX",      { NP_SHPRD,    96, 116,  82,  70,  96,  68,  40 }, { 46, 96, 112, 86 }, 24, 0, FX(0, 34, 32, 74), PAT(5)  },
    { "MRI MAGNETRON",      { NP_RESO3,    38,  66,  52,  84,  88,  46,  62 }, {  0, 82, 118, 44 }, 20, 0, FX(0, 18, 22, 62), PAT(1)  },
    { "GLACIER FRACTURE",   { NP_CRACKL,   42,  46,  64,  76,  36,  82,  54 }, { 16, 98,  96, 102 }, 22, 0, FX(0, 22, 36, 90), PAT(8)  },
    { "EVP SHORTWAVE",      { NP_WDFNZ,    52,  78,  70,  96,  74,  58,  68 }, { 22, 88, 108, 74 }, 16, 0, FX(0, 28, 44, 78), PAT(5)  },
    { "TESLA PLASMA ARC",   { NP_BITGLCH, 106, 112, 114,  44,  96, 122,  76 }, {  0, 72, 106, 38 }, 26, 0, FX(4, 24, 18, 48), PAT(1)  },
    { "BIOMECH HEARTBEAT",  { NP_PERLIN,   18,  20,  50,  78,  64, 112,  84 }, {  4, 72, 108, 64 }, 36, 1, FX(0, 12, 24, 58), PAT(12) },
    { "ZERO-G GLASS SHARD", { NP_DUST3D,   24,  78, 116,  76, 118,  92,  98 }, {  0, 84, 102, 88 }, 24, 0, FX(0, 42, 46, 86), PAT(7)  },
    { "MODEM HANDSHAKE",    { NP_BITGLCH, 122,  72, 102,  86, 127,  88,  58 }, {  0, 64, 102, 28 }, 30, 1, FX(0,  8, 16, 28), PAT(3)  },
    { "ABYSSAL HYDROPHONE", { NP_PERLIN,   10,  26,  40,  62,  42,  94,  72 }, { 74, 98, 122, 98 }, 14, 0, FX(0, 38, 36, 88), PAT(8)  },
    { "GEIGER DRONE",       { NP_CRACKL,   98,  62, 104, 102,  86,  24,  38 }, { 10, 86, 118, 68 }, 12, 0, FX(0, 16, 28, 66), PAT(6)  },
    { "MARTIAN DUST DEVIL", { NP_DUST3D,   86, 118,  66,  76,  54, 122,  86 }, { 54, 94, 118, 88 }, 20, 0, FX(0, 46, 38, 82), PAT(5)  },
    { "QUANTUM STATIC",     { NP_VELVET,  124,  82, 120,  68,  92,  12,  62 }, {  6, 74,  96, 56 }, 18, 0, FX(0, 32, 34, 70), PAT(7)  },
    { "STEAM VALVE HISS",   { NP_VELVET,   96, 126, 100,  26,  28,  98,  78 }, {  2, 78, 116, 52 }, 32, 0, FX(0, 10, 14, 54), PAT(12) },
    { "NEURAL FEEDBACK",    { NP_SHPRD,    46,  14,  60,  74, 108, 104,  42 }, { 38, 96, 110, 92 }, 26, 0, FX(0, 30, 34, 74), PAT(5)  },
    { "RADIO JUPITER",      { NP_WDFNZ,    22, 114,  54, 104, 112, 116,  88 }, { 38, 94, 120, 86 }, 22, 0, FX(0, 36, 40, 84), PAT(5)  },
    { "INSECT MANDIBLES",   { NP_CRACKL,  120, 102, 112,  58,  48,  92,  74 }, {  0, 72,  86, 38 }, 28, 0, FX(0,  8, 18, 36), PAT(12) },
    { "SONAR PING VOID",    { NP_RESO3,    16,  42,  84,  96, 127,  58,  86 }, {  0, 86,  88, 94 }, 20, 0, FX(0, 26, 56, 94), PAT(6)  },
    { "SOLAR WIND CORONA",  { NP_DUST3D,  114,  90,  94,  48,  76, 106, 110 }, { 62, 98, 124, 96 }, 14, 0, FX(0, 48, 42, 90), PAT(5)  },
    /* T2-A Natural Phenomena & Atmospheric Expansion (48..63) */
    { "ARCTIC WHITEOUT",    { NP_PERLIN,   78,  88,  90,  92,  72, 108,  66 }, { 52, 96, 122, 94 }, 18, 0, FX(0, 38, 34, 86), PAT(5)  },
    { "HAIL ON GLASS",      { NP_CRACKL,  108,  86, 106, 104,  96,  44,  42 }, {  0, 74,  88, 62 }, 22, 0, FX(0, 22, 32, 72), PAT(7)  },
    { "TORNADO FUNNEL",     { NP_SHPRD,    36,  90,  62,  88,  54, 112,  78 }, { 44, 96, 120, 92 }, 26, 0, FX(4, 34, 36, 84), PAT(8)  },
    { "SAHARA SIROCCO",     { NP_PERLIN,   56,  66,  76,  76,  84,  96,  58 }, { 64, 94, 118, 90 }, 16, 0, FX(0, 32, 38, 82), PAT(5)  },
    { "VOLCANIC FISSURE",   { NP_WDFNZ,    12,  48,  46,  62,  24,  88, 112 }, { 32, 96, 122, 94 }, 24, 1, FX(10, 14, 28, 84), PAT(8) },
    { "GEYSER ERUPTION",    { NP_VELVET,   96,  94, 106,  32,  36,  96,  94 }, {  4, 86, 108, 76 }, 30, 0, FX(4, 18, 24, 74), PAT(12) },
    { "WATERFALL MIST",     { NP_DUST3D,   64, 114,  84,  34,  42,  68,  96 }, { 42, 94, 122, 88 }, 12, 0, FX(0, 36, 32, 84), PAT(5)  },
    { "STALACTITE DRIPS",   { NP_RESO3,    78,  46,  86,  98, 112,  48,  86 }, {  0, 82,  96, 84 }, 14, 0, FX(0, 16, 48, 92), PAT(7)  },
    { "ALPINE AVALANCHE",   { NP_CRACKL,   24,  74,  58,  52,  28, 116,  78 }, { 28, 98, 118, 98 }, 26, 1, FX(8, 16, 26, 86), PAT(8)  },
    { "OCEAN SQUALL",       { NP_PERLIN,   42,  52,  68,  64,  56, 118,  74 }, { 68, 98, 120, 96 }, 22, 0, FX(0, 34, 34, 88), PAT(5)  },
    { "LIGHTNING CRACK",    { NP_CRACKL,   68,  56,  78,  62,  18, 104,  88 }, {  0, 42,  48, 108 }, 38, 0, FX(10, 12, 38, 92), PAT(12) },
    { "TROPICAL MONSOON",   { NP_VELVET,   62,  76,  96,  24,  32,  94,  82 }, { 24, 92, 124, 82 }, 10, 0, FX(0, 30, 28, 80), PAT(5)  },
    { "POLAR AURORA HISS",  { NP_DUST3D,  102,  92,  96,  48,  96,  86, 114 }, { 58, 96, 122, 94 }, 16, 0, FX(0, 46, 44, 90), PAT(5)  },
    { "CANYON WIND SHEAR",  { NP_SHPRD,    72,  46,  84, 106,  94, 114,  58 }, { 48, 94, 116, 88 }, 20, 0, FX(0, 34, 42, 86), PAT(5)  },
    { "WILDFIRE UPDRAFT",   { NP_WDFNZ,    48,  98,  80,  54,  42,  96,  98 }, { 24, 92, 120, 84 }, 24, 0, FX(6, 18, 22, 72), PAT(8)  },
    { "TECTONIC TREMOR",    { NP_PERLIN,    6,  14,  36,  52,  16, 102,  82 }, { 36, 98, 124, 96 }, 18, 1, FX(8, 10, 20, 78), PAT(8)  },
};

static const engine_t ENG_NOISEPRO = {
    .name       = "NOISE PRO",
    .page_title = { "NOISE PRO", "SPACE" },
    .edit = {
        { "ALGO",  F_ENUM,   0, NP_ALGO_N - 1, 0, N_NOISEPRO_ALGO, 0 },
        { "COLOR", F_PCT,    0, 127,          64, 0,               0 },
        { "DENS",  F_PCT,    0, 127,          64, 0,               0 },
        { "CUT",   F_CUTOFF, 0, 127,          84, 0,               0 },
        { "RES",   F_PCT,    0, 127,          32, 0,               0 },
        { "TRK",   F_PCT,    0, 127,          64, 0,               0 },
        { "TURB",  F_PCT,    0, 127,          36, 0,               0 },
        { "SPACE", F_PCT,    0, 127,          32, 0,               0 },
    },
    .presets  = NOISEPRO_PRESETS,
    .npresets = NELEM(NOISEPRO_PRESETS),
    .knob     = { P_E3, P_E4, P_E1, P_E2 },
    .poly     = NOISEPRO_POLY,
    .mem      = (uint16_t)sizeof(noisepro_mem_t),
    .keep     = 0u,
    .note_on  = noisepro_note_on,
    .render   = noisepro_render,
};

#endif /* UNLEASHED_ENG_NOISEPRO_C */
