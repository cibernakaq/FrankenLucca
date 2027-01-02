/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 FrankenLucca Unleashed Contributors
 *
 * P0 WaveScan — 8-Slot Morphable Wave Chain for #55 HYPER8 & #61 VITALIS.
 * Academic references (docs/ENGINE_ACADEMIC_REFERENCES.md):
 *   - Lane, Hoory, Martinez & Wang (1997), IEEE ICASSP (bandlimited mipmaps)
 *   - Roads (1996), Computer Music Tutorial Ch. 4 (wavetable scanning)
 *   - Valimaki & Huovilainen (2007), IEEE SPM 24(2) (antialiasing)
 * Pure portable C11, zero heap, zero locks, default enabled=0 (bit-identical legacy).
 */
#ifndef UNLEASHED_UL_WAVESCAN_H
#define UNLEASHED_UL_WAVESCAN_H

#include <stdint.h>

#define UL_WS_SLOTS 8u

typedef struct {
    uint8_t enabled;                 /* 0 = legacy single wave, 1 = 8-slot WaveScan */
    uint8_t slots[UL_WS_SLOTS];      /* Catalog wave indices (0..95 H8, 0..63 VTL) */
    uint8_t pos;                     /* 0..127 manual scan position across 0..7.0 */
    int8_t  mod_amt;                 /* -64..+63 LFO/ENV/MW scan depth */
    float   slew_pos;                /* 1-pole smoothed scan coord [0, 7.0] (~1.5 ms) */
} ul_wavescan_t;

static ul_wavescan_t ul_h8_ws[8];
static ul_wavescan_t ul_vtl_ws[8];

static inline void ul_ws_init(void)
{
    uint32_t ti, s;
    for (ti = 0u; ti < 8u; ti++) {
        ul_h8_ws[ti].enabled = 0u;
        ul_h8_ws[ti].pos = 0u;
        ul_h8_ws[ti].mod_amt = 0;
        ul_h8_ws[ti].slew_pos = 0.0f;
        ul_vtl_ws[ti].enabled = 0u;
        ul_vtl_ws[ti].pos = 0u;
        ul_vtl_ws[ti].mod_amt = 0;
        ul_vtl_ws[ti].slew_pos = 0.0f;
        for (s = 0u; s < UL_WS_SLOTS; s++) {
            ul_h8_ws[ti].slots[s] = (uint8_t)(s * 4u);
            ul_vtl_ws[ti].slots[s] = (uint8_t)(s * 8u);
        }
    }
}

/* Smooth scan position [0..7.0] with 1-pole slew (coeff ~0.015 @ 44.1 kHz => ~1.5 ms) */
static inline float ul_ws_update_pos(ul_wavescan_t *ws, float mod_bipolar, float fs, uint32_t n_samp,
                                     uint8_t *out_i0, uint8_t *out_i1, float *out_mu)
{
    float target = (float)ws->pos * (7.0f / 127.0f) + mod_bipolar * ((float)ws->mod_amt * (7.0f / 64.0f));
    if (target < 0.0f) target = 0.0f;
    if (target > 7.0f) target = 7.0f;
    float tau_s = 0.0015f;
    float dt = (float)(n_samp ? n_samp : 1u) / (fs > 1000.0f ? fs : 44100.0f);
    float alpha = dt / (tau_s + dt);
    if (alpha > 1.0f) alpha = 1.0f;
    ws->slew_pos += alpha * (target - ws->slew_pos);
    float sp = ws->slew_pos;
    if (sp < 0.0f) sp = 0.0f;
    if (sp > 7.0f) sp = 7.0f;
    uint32_t i0 = (uint32_t)sp;
    if (i0 >= UL_WS_SLOTS - 1u) i0 = UL_WS_SLOTS - 2u;
    float mu = sp - (float)i0;
    if (mu < 0.0f) mu = 0.0f;
    if (mu > 1.0f) mu = 1.0f;
    if (out_i0) *out_i0 = ws->slots[i0];
    if (out_i1) *out_i1 = ws->slots[i0 + 1u];
    if (out_mu) *out_mu = mu;
    return sp;
}

/* Thread-safe read-only snapshot of smoothed scan position for parallel voice workers. */
static inline void ul_ws_sample_pos(const ul_wavescan_t *ws, float mod_bipolar,
                                    uint8_t *out_i0, uint8_t *out_i1, float *out_mu)
{
    float sp = ws->slew_pos + mod_bipolar * ((float)ws->mod_amt * (7.0f / 64.0f));
    if (sp < 0.0f) sp = 0.0f;
    if (sp > 7.0f) sp = 7.0f;
    uint32_t i0 = (uint32_t)sp;
    if (i0 >= UL_WS_SLOTS - 1u) i0 = UL_WS_SLOTS - 2u;
    float mu = sp - (float)i0;
    if (mu < 0.0f) mu = 0.0f;
    if (mu > 1.0f) mu = 1.0f;
    if (out_i0) *out_i0 = ws->slots[i0];
    if (out_i1) *out_i1 = ws->slots[i0 + 1u];
    if (out_mu) *out_mu = mu;
}

/* Bandlimited 2-slot morph helper: caller evaluates mipmapped wave_fn(slot, phase, inc) */
static inline float ul_ws_eval_morph(const ul_wavescan_t *ws, float mod_bipolar, float fs,
                                     float (*wave_fn)(uint8_t slot, float ph, float inc),
                                     float ph, float inc)
{
    uint8_t s0 = 0u, s1 = 0u;
    float mu = 0.0f;
    ul_ws_update_pos((ul_wavescan_t *)ws, mod_bipolar, fs, 1u, &s0, &s1, &mu);
    float y0 = wave_fn(s0, ph, inc);
    float y1 = wave_fn(s1, ph, inc);
    return y0 + mu * (y1 - y0);
}

#endif /* UNLEASHED_UL_WAVESCAN_H */
