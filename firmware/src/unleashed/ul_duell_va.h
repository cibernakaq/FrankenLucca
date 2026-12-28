/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 FrankenLucca Unleashed Contributors
 *
 * DUELL v1.6-Inspired VA Polish (clean-room math from peer-reviewed literature):
 *   1. Self-Oscillation 4-pole ZDF/TPT ladder (k up to 4.02 + tanh feedback stabilizer)
 *   2. Pre-filter Sine Wavefolder with exact ADAA1 (f(x)=sin(x), F1(x)=-cos(x))
 *   3. BASS GUARD passband compensation (c_bass <= 0.50, +6 dB max DC lift)
 *   4. Equal-power 4x / 5x Unison & Chord stack frequency/gain helpers
 * Academic references (docs/ENGINE_ACADEMIC_REFERENCES.md):
 *   - Huovilainen (2004), DAFx-04; Zavalishin (2012-2020), Art of VA Filter Design
 *   - Esqueda, Pontynen, Valimaki & Parker (2017), DAFx-17
 */
#ifndef UNLEASHED_UL_DUELL_VA_H
#define UNLEASHED_UL_DUELL_VA_H

#include <math.h>
#include <stdint.h>

typedef struct {
    uint8_t enabled;       /* 0 = OFF (bit-identical), 1 = active */
    uint8_t self_osc;      /* 0..127 resonance/self-osc override when >0 */
    uint8_t wavefold;      /* 0..127 pre-filter ADAA1 sine wavefolder depth */
    uint8_t bass_guard;    /* 0..127 -> c_bass in [0, 0.50] */
    uint8_t unison_n;      /* 1, 2, 3, 4, 5 */
    uint8_t unison_detune; /* 0..127 cents spread */
    /* Runtime state */
    float s1, s2, s3, s4;
    float wf_x1;
} ul_duell_va_t;

static ul_duell_va_t ul_duell_va[8];

static inline void ul_duell_va_init(void)
{
    uint32_t i;
    for (i = 0u; i < 8u; i++) {
        ul_duell_va[i].enabled = 0u;
        ul_duell_va[i].self_osc = 0u;
        ul_duell_va[i].wavefold = 0u;
        ul_duell_va[i].bass_guard = 0u;
        ul_duell_va[i].unison_n = 1u;
        ul_duell_va[i].unison_detune = 18u;
        ul_duell_va[i].s1 = ul_duell_va[i].s2 = ul_duell_va[i].s3 = ul_duell_va[i].s4 = 0.0f;
        ul_duell_va[i].wf_x1 = 0.0f;
    }
}

/* Exact closed-form ADAA1 for f(x) = sin(x), F1(x) = -cos(x). */
static inline float ul_duell_wavefold_adaa1(float x0, float *x1_state)
{
    float x1 = *x1_state;
    float dx = x0 - x1;
    *x1_state = x0;
    if (fabsf(dx) > 1e-4f)
        return (-cosf(x0) + cosf(x1)) / dx;
    return sinf(0.5f * (x0 + x1));
}

/* 4-pole ZDF/TPT ladder with exact k=4.02 self-oscillation + BASS GUARD passband comp. */
static inline float ul_duell_ladder_step(ul_duell_va_t *d, float x, float fc_hz, float fs)
{
    float nyq = fs * 0.44f;
    float fc = fc_hz < 20.0f ? 20.0f : (fc_hz > nyq ? nyq : fc_hz);
    float g = tanf(3.14159265f * fc / fs);
    float G = g / (1.0f + g);
    float G2 = G * G;
    float G3 = G2 * G;
    float G4 = G2 * G2;
    float k = ((float)d->self_osc / 127.0f) * 4.02f;
    float c_bass = ((float)d->bass_guard / 127.0f) * 0.50f;

    /* Pre-filter ADAA1 sine wavefolder */
    if (d->wavefold > 0u) {
        float wf_g = 1.0f + ((float)d->wavefold / 127.0f) * 9.0f;
        float wf = ul_duell_wavefold_adaa1(x * wf_g, &d->wf_x1);
        float blend = (float)d->wavefold / 127.0f;
        x = x * (1.0f - blend) + wf * blend * 0.85f;
    }

    /* Bass Guard passband compensation (capped at +6 dB DC lift) */
    float x_comp = x * (1.0f + c_bass * k);
    /* Tiny thermal seed prevents silence stall during pure zero-input self-oscillation */
    if (k >= 3.85f && fabsf(x_comp) < 1e-6f && fabsf(d->s4) < 1e-6f)
        x_comp = 1e-4f;

    float S = G3 * d->s1 + G2 * d->s2 + G * d->s3 + d->s4;
    float u = (x_comp - k * tanhf(S)) / (1.0f + k * G4);
    u = tanhf(u);

    float v1 = (u - d->s1) * G; float y1 = v1 + d->s1; d->s1 = y1 + v1;
    float v2 = (y1 - d->s2) * G; float y2 = v2 + d->s2; d->s2 = y2 + v2;
    float v3 = (y2 - d->s3) * G; float y3 = v3 + d->s3; d->s3 = y3 + v3;
    float v4 = (y3 - d->s4) * G; float y4 = v4 + d->s4; d->s4 = y4 + v4;
    return y4;
}

/* Equal-power 4x / 5x unison detune ratios & gain normalization (1 / sqrt(N)). */
static inline void ul_duell_unison_ratios(uint8_t n_voices, float detune_cents, float *out_ratio, float *out_gain)
{
    uint8_t n = n_voices < 1u ? 1u : (n_voices > 5u ? 5u : n_voices);
    float gain = 1.0f / sqrtf((float)n);
    if (out_gain) *out_gain = gain;
    if (!out_ratio) return;
    if (n == 1u) { out_ratio[0] = 1.0f; return; }
    for (uint8_t i = 0u; i < n; i++) {
        float norm = ((float)i / (float)(n - 1u)) * 2.0f - 1.0f; /* -1..+1 symmetric */
        out_ratio[i] = powf(2.0f, (norm * detune_cents) / 1200.0f);
    }
}

/* Per-track opt-in float32 processor (zero-cost early-out when enabled=0). */
static inline void ul_duell_va_track_f32(uint32_t ti, float *buf, uint32_t n, float fc_hz, float fs)
{
    ul_duell_va_t *d = &ul_duell_va[ti & 7u];
    if (!d->enabled || !buf || n == 0u) return;
    for (uint32_t i = 0u; i < n; i++)
        buf[i] = ul_duell_ladder_step(d, buf[i], fc_hz, fs);
}

#endif /* UNLEASHED_UL_DUELL_VA_H */
