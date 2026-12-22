/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Kerem Kilic (Ellic Studio) */
/* PROPHET's voice: Melodee's Prophet-5 Rev 4 oscillators and filter (keremimo/melodee firmware/src/eng_prophet_test.c,
 * 398ada1, GPL-3.0-only), float, its own unit: the FM-1's FPU is on only in units built with the FPU flags
 * (tools/build.py), the host tests include it into the one unit. Kept from Melodee: the polyBLEP saws and pulses, B's
 * triangle (the leaky integral of its square), hard sync with its BLEP-like correction, Poly-Mod from oscillator B to A's
 * pitch and to the cutoff, the Curtis (Rev 3 / 4) 4-pole: four trapezoidal one-poles with the algebraic feedback, a soft
 * clip at the input and the output. Left out (Optimist's track does them): Melodee's native patch and its envelopes,
 * the LFO and wheel, the SSM (Rev 1 / 2) stages, the noise source, the voice drift, the dual-core batching. */
#include "p5_dsp.h"
#include "dsp_float.h"
/* PROPHET "on, code in RAM" (the builder, FAST_RAM_prophet; core.h FAST): p5_render in the RAM code's section (.ram_hot;
 * the release's opt_fpu_p5.c: .app_ram, FAST_SECTION); eng_prophet.c's prophet_render with it */
#if defined(__PI32V2__) && defined(FAST_RAM_prophet) && FAST_RAM_prophet
#ifndef FAST_SECTION
#define FAST_SECTION ".ram_hot"
#endif
#define P5_FAST __attribute__((section(FAST_SECTION)))
/* and its tables (P5_TANH 4 KB, P5_EXP2 2 KB, P5_TPT_G 0.5 KB: read every sample) in RAM, .data: no flash-cache
 * misses on them, the same values */
#define P5_TAB __attribute__((section(".data.p5_tab")))
#else
#define P5_FAST
#endif
#include "p5_tables.h"

typedef union { float f; uint32_t u; int32_t i; } p5_bits_t;

static inline P5_FAST float p5_absf(float x) { return x < 0.0f ? -x : x; }
static inline P5_FAST float p5_minf(float a, float b) { return a < b ? a : b; }
static inline P5_FAST float p5_clampf(float x, float lo, float hi) { return x < lo ? lo : x > hi ? hi : x; }
static inline P5_FAST float p5_ld(const int32_t *s) { p5_bits_t b; b.i = *s; return b.f; }
static inline P5_FAST void p5_st(int32_t *s, float f) { p5_bits_t b; b.f = f; *s = b.i; }

/* Melodee's p5_fast_blep / p5_fast_osc_saw: the integer phase, everything after it normalised float */
static inline P5_FAST float p5_blep(uint32_t ph, uint32_t inc)
{
    if (!inc)
        return 0.0f;
    if (ph < inc) {
        float x = (float)ph / (float)inc;
        return x + x - x * x - 1.0f;
    }
    if (ph > 0xFFFFFFFFu - inc) {
        float x = -(float)(0xFFFFFFFFu - ph) / (float)inc;
        return x * x + x + x + 1.0f;
    }
    return 0.0f;
}
static inline P5_FAST float p5_blep_inv(uint32_t ph, uint32_t inc, float inv_inc)
{
    if (!inc)
        return 0.0f;
    if (ph < inc) {
        float x = (float)ph * inv_inc;
        return x + x - x * x - 1.0f;
    }
    if (ph > 0xFFFFFFFFu - inc) {
        float x = -(float)(0xFFFFFFFFu - ph) * inv_inc;
        return x * x + x + x + 1.0f;
    }
    return 0.0f;
}
static inline P5_FAST float p5_saw(uint32_t ph, uint32_t inc) { return (float)ph * (1.0f / 2147483648.0f) - 1.0f - p5_blep(ph, inc); }
static inline P5_FAST float p5_saw_inv(uint32_t ph, uint32_t inc, float inv_inc)
{
    return (float)ph * (1.0f / 2147483648.0f) - 1.0f - p5_blep_inv(ph, inc, inv_inc);
}

/* tanh from P5_TANH (|x| < 8), linearly interpolated */
static inline P5_FAST float p5_softclip(float x)
{
    float a = p5_absf(x) * 128.0f, y;
    uint32_t i;
    if (a >= 1024.0f)
        return x < 0.0f ? -1.0f : 1.0f;
    i = (uint32_t)a;
    y = P5_TANH[i] + (P5_TANH[i + 1u] - P5_TANH[i]) * (a - (float)i);
    return x < 0.0f ? -y : y;
}

/* 2^x for x in -8..6: one octave interpolated, the power of two in the exponent bits */
static inline P5_FAST float p5_ratio(float x)
{
    int32_t oct = (int32_t)x;
    float pos;
    uint32_t i;
    p5_bits_t sc;
    if ((float)oct > x)
        oct--;
    pos = (x - (float)oct) * 512.0f;
    i = (uint32_t)pos;
    sc.u = (uint32_t)(oct + 127) << 23;
    return (P5_EXP2[i] + (P5_EXP2[i + 1u] - P5_EXP2[i]) * (pos - (float)i)) * sc.f;
}
static inline P5_FAST uint32_t p5_inc(uint32_t base, float x)
{
    if (x == 0.0f)
        return base;
    return (uint32_t)p5_clampf((float)base * p5_ratio(p5_clampf(x, -8.0f, 6.0f)), 1.0f, 1932735232.0f);
}

/* the Curtis 4-pole (Melodee's p5_filter_core, curtis): z[0..3] the stages, exact 2x oversampled g */
static inline P5_FAST void p5_filter_coefs(float cutoff, float k, float *g_out, float *g2_out, float *g3_out, float *one_m_g_out, float *rec_out)
{
    float g, g2, g3, g4;
    uint32_t i;
    cutoff = p5_clampf(cutoff, 0.0f, 127.0f);
    i = (uint32_t)cutoff;
    g = P5_TPT_G[i];
    if (i < 127u)
        g += (P5_TPT_G[i + 1u] - g) * (cutoff - (float)i);
    /* Convert G = g/(1+g) back to g = G/(1-G), apply exact half-angle tan(theta/2), then back to G2 */
    g = g / (1.0f - g + 1e-6f);
    g = g / (1.0f + fm_sqrtf(1.0f + g * g));
    g = g / (1.0f + g);
    g2 = g * g, g3 = g2 * g, g4 = g3 * g;
    *g_out = g;
    *g2_out = g2;
    *g3_out = g3;
    *one_m_g_out = 1.0f - g;
    *rec_out = 1.0f / (1.0f + k * g4);
}
static inline P5_FAST float p5_filter_step(float *z, float in, float g, float g2, float g3, float one_m_g, float rec, float k, float gain)
{
    float sigma = one_m_g * (g3 * z[0] + g2 * z[1] + g * z[2] + z[3]);
    float u = p5_softclip((in * gain - k * sigma) * rec);
    uint32_t j;
    for (j = 0; j < 4u; j++) {
        float d = g * (u - z[j]), y = z[j] + d;
        z[j] = p5_clampf(y + d, -1.83105469f, 1.83105469f);
        if (p5_absf(z[j]) < 1e-20f)
            z[j] = 0.0f;
        u = y;
    }
    return p5_softclip(u);
}
static inline P5_FAST float p5_filter(float *z, float in, float cutoff, float k, float gain)
{
    float g, g2, g3, one_m_g, rec;
    p5_filter_coefs(cutoff, k, &g, &g2, &g3, &one_m_g, &rec);
    return p5_filter_step(z, in, g, g2, g3, one_m_g, rec, k, gain);
}

/* one oscillator: saw / pulse / triangle (the triangle integrates the square: tri its state), each half scale */
static inline P5_FAST float p5_wave_inv(uint32_t ph, uint32_t inc, float inv_inc, uint32_t pw, int saw, int pulse, int tri, float *tr)
{
    float y = 0.0f, a, sq = 0.0f;
    if (!saw && !pulse && !tri)
        return 0.0f;
    a = p5_saw_inv(ph, inc, inv_inc);
    if (saw)
        y += a * 0.5f;
    if (pulse) {
        sq = (a - p5_saw_inv(ph + pw, inc, inv_inc)) * 0.5f;
        y += sq;
    }
    if (tri) {
        if (!pulse || pw != 0x80000000u)
            sq = (a - p5_saw_inv(ph + 0x80000000u, inc, inv_inc)) * 0.5f;
        *tr = p5_clampf(*tr * (65535.0f / 65536.0f) + sq * (float)inc * (8.0f / 4294967296.0f), -1.220703125f, 1.220703125f);
        y += *tr * 0.5f;
    }
    return y;
}
static inline P5_FAST float p5_wave(uint32_t ph, uint32_t inc, uint32_t pw, int saw, int pulse, int tri, float *tr)
{
    return p5_wave_inv(ph, inc, inc ? 1.0f / (float)inc : 0.0f, pw, saw, pulse, tri, tr);
}

P5_FAST void p5_render(int32_t *__restrict out, uint32_t n, uint32_t *ph, int32_t *st, const p5_args_t *a)
{
    float z[4] = {p5_ld(&st[0]), p5_ld(&st[1]), p5_ld(&st[2]), p5_ld(&st[3])};
    float tr = p5_ld(&st[4]), tail = p5_ld(&st[5]), unused = 0.0f;
    float rn = n ? 1.0f / (float)n : 0.0f;
    float la = a->mix > 0 ? (float)(64 - a->mix) * (1.0f / 64.0f) : 1.0f;
    float lb = a->mix < 0 ? (float)(64 + a->mix) * (1.0f / 64.0f) : 1.0f;
    float pm_freq = a->pmod > 0 ? (float)a->pmod * (1.085f / 63.0f) : 0.0f;   /* (Melodee: POLY B 127 = 1.085 octaves) */
    float pm_filt = a->pmod < 0 ? (float)-a->pmod * (112.0f / 64.0f) : 0.0f;  /* (Melodee: 112 cutoff steps) */
    float cut0 = (float)a->cut0 * (1.0f / 256.0f), cut1 = (float)a->cut1 * (1.0f / 256.0f);
    float dfc = (cut1 - cut0) * rn;
    float k = (float)a->res * (19200.0f / (127.0f * 4096.0f)), gain = 1.0f - (float)a->res * (100.0f / 32768.0f);
    float scale = (float)a->scale;
    float amp = (float)a->amp0 * (1.0f / 32768.0f);
    float damp = (float)(a->amp1 - a->amp0) * (rn * (1.0f / 32768.0f));
    uint32_t i, pa = ph[0], pb = ph[1], ib = a->inc_b;
    float inv_ia = a->inc_a ? 1.0f / (float)a->inc_a : 0.0f;
    float inv_ib = ib ? 1.0f / (float)ib : 0.0f;
    int static_flt = (cut0 == cut1 && pm_filt == 0.0f);
    float fg = 0.0f, fg2 = 0.0f, fg3 = 0.0f, f1mg = 0.0f, frec = 0.0f;
    float fc = cut0;
    if (static_flt)
        p5_filter_coefs(cut0, k, &fg, &fg2, &fg3, &f1mg, &frec);
    for (i = 0; i < n; i++) {
        float b, bn, xa, x, y;
        uint32_t da, nb, na;
        b = p5_wave_inv(pb, ib, inv_ib, a->pw_b, a->saw_b, a->pulse_b, a->tri_b, &tr);
        bn = b * 2.0f;
        if (pm_freq != 0.0f) {
            da = p5_inc(a->inc_a, bn * pm_freq);
            xa = p5_wave(pa, da, a->pw_a, a->saw_a, a->pulse_a, 0, &unused) + tail;
        } else {
            da = a->inc_a;
            xa = p5_wave_inv(pa, da, inv_ia, a->pw_a, a->saw_a, a->pulse_a, 0, &unused) + tail;
        }
        tail = 0.0f;
        nb = pb + ib, na = pa + da;
        if (a->sync && ib && nb < pb) {              /* B wrapped inside this sample: A restarts there */
            float frac = p5_minf((float)(0u - pb) * inv_ib, 1.0f), rem = 1.0f - frac;
            uint32_t at = pa + (uint32_t)((float)da * frac);
            float before = p5_wave(at, 0, a->pw_a, a->saw_a, a->pulse_a, 0, &unused);
            float after = p5_wave(0, 0, a->pw_a, a->saw_a, a->pulse_a, 0, &unused);
            float jump = (after - before) * 0.5f;
            xa += jump * rem * rem;
            tail = -jump * frac * frac;
            na = (uint32_t)((float)da * rem);
        }
        pa = na, pb = nb;
        x = xa * la + b * lb;
        if (static_flt) {
            y = p5_filter_step(z, p5_softclip(x), fg, fg2, fg3, f1mg, frec, k, gain);
        } else {
            y = p5_filter(z, p5_softclip(x), fc + bn * pm_filt, k, gain);
            fc += dfc;
        }
        out[i] += (int32_t)(y * amp * scale);
        amp += damp;
    }
    ph[0] = pa, ph[1] = pb;
    p5_st(&st[0], z[0]), p5_st(&st[1], z[1]), p5_st(&st[2], z[2]), p5_st(&st[3], z[3]);
    p5_st(&st[4], tr), p5_st(&st[5], tail);
}
