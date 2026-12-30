/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 FrankenLucca Unleashed Contributors
 *
 * Thin Felucca adapter for the isolated pure C11 ADDITIVE-512 SIMD kernel in
 * firmware/src/fl_orig/kernels/add512_neon_kernel.h.
 */
#ifndef UNLEASHED_UL_ADD512_NEON_H
#define UNLEASHED_UL_ADD512_NEON_H

#include "../../fl_orig/kernels/add512_neon_kernel.h"

#define UL_ADD512_VOICES   32u
#define UL_ADD512_PARTIALS FL_ADD512_PARTIALS

typedef fl_add512_voice_t ul_add512_voice_t;

static ul_add512_voice_t ul_add512_pool[UL_ADD512_VOICES];
static uint8_t ul_add64_density[8];

static inline float ul_add512_absf(float x) { return fl_add512_absf(x); }

static inline void ul_add512_update_omega(ul_add512_voice_t *v, float pitch_mul)
{
    fl_add512_update_omega(v, pitch_mul);
}

static inline void ul_add512_build_full(uint32_t slot, float f0_hz, float fs, uint32_t max_partials,
                                        uint32_t shape, float tilt01, float oddev01, float stretch01,
                                        float comb01, float warp01, float decay01,
                                        int seth_on, float period_exp, int reset_phase)
{
    fl_add512_build_full(&ul_add512_pool[slot % UL_ADD512_VOICES], f0_hz, fs, max_partials,
                         shape, tilt01, oddev01, stretch01, comb01, warp01, decay01,
                         seth_on, period_exp, reset_phase);
}

static inline void ul_add512_note_on(uint32_t vi, float f0_hz, float fs, uint32_t max_partials,
                                     float tilt, float stretch_b)
{
    float st01 = stretch_b > 0.0f ? flm_sqrtf(stretch_b / 0.025f) : 0.0f;
    if (st01 > 1.0f) st01 = 1.0f;
    ul_add512_build_full(vi, f0_hz, fs, max_partials, 0u, tilt, 0.5f, st01, 0.0f, 0.5f, 0.0f, 0, 1.0f, 1);
}

static inline void ul_add512_render_block_spread_mod(uint32_t slot, float *out_l, float *out_r,
                                                     uint32_t n, float spread01, float pitch_mul)
{
    fl_add512_render_block_spread_mod(&ul_add512_pool[slot % UL_ADD512_VOICES], out_l, out_r, n, spread01, pitch_mul);
}

static inline void ul_add512_render_block_spread(uint32_t vi, float *out_l, float *out_r, uint32_t n, float spread01)
{
    ul_add512_render_block_spread_mod(vi, out_l, out_r, n, spread01, 1.0f);
}

static inline void ul_add512_render_block(uint32_t vi, float *out_l, float *out_r, uint32_t n)
{
    ul_add512_render_block_spread_mod(vi, out_l, out_r, n, 0.0f, 1.0f);
}

#endif /* UNLEASHED_UL_ADD512_NEON_H */
