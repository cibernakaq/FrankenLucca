/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 * v5.33 Insert FX #59 IT_HTUNE: Real-time scale-locked Auto-Tune / Hard-Tune.
 * Lightweight YIN-style autocorrelation F0 estimator + dual-tap crossfaded pitch shifter
 * quantized to active track scale (root + scale bitmask).
 * Pure portable C11 float32, zero heap, zero locks, zero <math.h>.
 */
#ifndef UL_FX_HTUNE_H
#define UL_FX_HTUNE_H

#include <stdint.h>

#define HT_BUF_LEN   1024u
#define HT_BUF_MASK  (HT_BUF_LEN - 1u)
#define HT_MIN_LAG   44u   /* ~1000 Hz @ 44.1 kHz */
#define HT_MAX_LAG   440u  /* ~100 Hz @ 44.1 kHz */
#define HT_WIN       256u

typedef struct {
    float    buf[HT_BUF_LEN];
    uint32_t wp;
    uint32_t hop;
    float    f0_hz;
    float    target_ratio;
    float    cur_ratio;
    float    phase;
    uint8_t  voiced;
    float    voiced_fade;
} ul_htune_state_t;

/* Portable 23-scale 12-bit pitch-class mask matching seq.c SCALE_MASK[] */
static inline uint16_t ul_scale_mask_12(int sc)
{
    static const uint16_t M[23] = {
        0x0FFFu, /* 0  CHR */
        0x0AB5u, /* 1  MAJ */
        0x05ADu, /* 2  MIN */
        0x06ADu, /* 3  DOR */
        0x06B5u, /* 4  MIX */
        0x0295u, /* 5  PEN */
        0x04A9u, /* 6  MPEN */
        0x09ADu, /* 7  HARM */
        0x05ABu, /* 8  PHRY */
        0x0AD5u, /* 9  LYD */
        0x056Bu, /* 10 LOC */
        0x0AADu, /* 11 MEL */
        0x04E9u, /* 12 BLUES */
        0x0555u, /* 13 WHOLE */
        0x06DBu, /* 14 DIMHW */
        0x0B6Du, /* 15 DIMWH */
        0x01A3u, /* 16 IN */
        0x02A5u, /* 17 YO */
        0x04A9u, /* 18 MINYO */
        0x018Du, /* 19 HIRA */
        0x0463u, /* 20 IWATO */
        0x028Du, /* 21 KUMOI */
        0x08B1u, /* 22 RYUKYU */
    };
    if (sc < 0 || sc >= 23) return 0x0AB5u;
    return M[sc];
}

/* Simple branch-free fast log2/exp2 wrappers avoid <math.h> (fm_log2f/fm_exp2f supplied by core). */
static inline float ht_snap_ratio(float f0_hz, int root_pc, uint16_t scale_mask, float humanize01)
{
    if (f0_hz < 65.0f || f0_hz > 1100.0f) return 1.0f;
    float midi = 69.0f + 12.0f * fm_log2f(f0_hz * (1.0f / 440.0f));
    int nearest_i = (int)(midi + (midi >= 0.0f ? 0.5f : -0.5f));
    int best_note = nearest_i;
    float best_dist = 99.0f;
    if (scale_mask == 0u) scale_mask = 0x0AB5u; /* Major fallback */
    for (int d = -6; d <= 6; d++) {
        int cand = nearest_i + d;
        int pc = ((cand - root_pc) % 12 + 12) % 12;
        if ((scale_mask >> pc) & 1u) {
            float dist = midi - (float)cand;
            if (dist < 0.0f) dist = -dist;
            if (dist < best_dist) {
                best_dist = dist;
                best_note = cand;
            }
        }
    }
    float diff_st = (float)best_note - midi;
    if (humanize01 > 0.0f) {
        if (best_dist < 0.08f) diff_st = 0.0f;
        else diff_st *= (1.0f - 0.55f * humanize01);
    }
    if (diff_st > 6.0f) diff_st = 6.0f;
    if (diff_st < -6.0f) diff_st = -6.0f;
    return fm_exp2f(diff_st * (1.0f / 12.0f));
}

static inline void ul_htune_estimate(ul_htune_state_t *s, float sr, int root_pc, uint16_t scale_mask, float humanize01)
{
    float e = 0.0f;
    uint32_t i;
    for (i = 0u; i < HT_WIN; i++) {
        float x = s->buf[(s->wp - 1u - i) & HT_BUF_MASK];
        e += x * x;
    }
    if (e < 0.0004f) {
        s->voiced = 0u;
        s->target_ratio = 1.0f;
        return;
    }
    /* Step-1 YIN difference function with local-minimum search and sample-rate scaling */
    uint32_t min_lag = (uint32_t)(sr * 0.001f); /* ~1000 Hz */
    uint32_t max_lag = (uint32_t)(sr * 0.010f); /* ~100 Hz */
    if (min_lag < 16u) min_lag = 16u;
    if (max_lag > HT_BUF_LEN - HT_WIN - 4u) max_lag = HT_BUF_LEN - HT_WIN - 4u;
    float best_d = 1e9f;
    uint32_t best_lag = 0u;
    float running = 0.0f;
    int in_dip = 0;
    for (uint32_t lag = min_lag; lag <= max_lag; lag++) {
        float d = 0.0f;
        for (i = 0u; i < HT_WIN; i += 4u) {
            float a = s->buf[(s->wp - 1u - i) & HT_BUF_MASK];
            float b = s->buf[(s->wp - 1u - i - lag) & HT_BUF_MASK];
            float df = a - b;
            d += df * df;
        }
        running += d;
        float cmnd = (running > 1e-6f) ? (d * (float)(lag - min_lag + 1u) / running) : 1.0f;
        if (cmnd < best_d) {
            best_d = cmnd;
            best_lag = lag;
        }
        if (cmnd < 0.14f) {
            in_dip = 1;
        } else if (in_dip && cmnd > best_d + 0.02f) {
            break; /* exited first strong local minimum */
        }
    }
    if (best_lag >= min_lag && best_d < 0.45f) {
        s->f0_hz = sr / (float)best_lag;
        s->voiced = 1u;
        s->target_ratio = ht_snap_ratio(s->f0_hz, root_pc, scale_mask, humanize01);
    } else {
        s->voiced = 0u;
        s->target_ratio = 1.0f;
    }
}

static inline void ul_htune_process(ul_htune_state_t *s, float *io_l, float *io_r, uint32_t n,
                                    float sr, float retune01, float humanize01, float mix01,
                                    int root_pc, uint16_t scale_mask)
{
    /* retune01: 0 = slow natural (~120 ms), 1 = instant robotic Hard-Tune (~2 ms) */
    float slew = 0.0006f + retune01 * retune01 * 0.045f;
    if (s->cur_ratio < 0.5f || s->cur_ratio > 2.0f) s->cur_ratio = 1.0f;
    if (s->target_ratio < 0.5f || s->target_ratio > 2.0f) s->target_ratio = 1.0f;

    for (uint32_t i = 0u; i < n; i++) {
        float x = 0.5f * (io_l[i] + io_r[i]);
        s->buf[s->wp & HT_BUF_MASK] = x;
        s->wp = (s->wp + 1u) & HT_BUF_MASK;
        if (++s->hop >= 128u) {
            s->hop = 0u;
            ul_htune_estimate(s, sr, root_pc, scale_mask, humanize01);
        }
        s->cur_ratio += (s->target_ratio - s->cur_ratio) * slew;
        /* Dual-tap rotating-delay granular pitch shifter (zero-click raised-triangle window) */
        const float span = 512.0f;
        float speed = 1.0f - s->cur_ratio;
        s->phase += speed / span;
        while (s->phase >= 1.0f) s->phase -= 1.0f;
        while (s->phase < 0.0f)  s->phase += 1.0f;

        float ph2 = s->phase + 0.5f;
        if (ph2 >= 1.0f) ph2 -= 1.0f;
        float d1 = 32.0f + s->phase * span;
        float d2 = 32.0f + ph2 * span;
        float w1 = s->phase < 0.5f ? (2.0f * s->phase) : (2.0f * (1.0f - s->phase));
        float w2 = 1.0f - w1;

        uint32_t p1 = (s->wp - 1u - (uint32_t)d1) & HT_BUF_MASK;
        uint32_t p1n = (p1 - 1u) & HT_BUF_MASK;
        float f1 = d1 - (float)(uint32_t)d1;
        float y1 = s->buf[p1] + (s->buf[p1n] - s->buf[p1]) * f1;

        uint32_t p2 = (s->wp - 1u - (uint32_t)d2) & HT_BUF_MASK;
        uint32_t p2n = (p2 - 1u) & HT_BUF_MASK;
        float f2 = d2 - (float)(uint32_t)d2;
        float y2 = s->buf[p2] + (s->buf[p2n] - s->buf[p2]) * f2;

        /* 64-sample smooth voiced/unvoiced crossfade (zero transition clicks) */
        float vt = s->voiced ? 1.0f : 0.0f;
        s->voiced_fade += (vt - s->voiced_fade) * (1.0f / 64.0f);
        float wet = x * (1.0f - s->voiced_fade) + (y1 * w1 + y2 * w2) * s->voiced_fade;
        float dry = 1.0f - mix01;
        io_l[i] = io_l[i] * dry + wet * mix01;
        io_r[i] = io_r[i] * dry + wet * mix01;
    }
}

#endif /* UL_FX_HTUNE_H */
