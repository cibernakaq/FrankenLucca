/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 FrankenLucca Unleashed Contributors
 *
 * v5.48 ADDITIVE-512 NEON Full Parameter, Pitch-Bend & 8-Track Pool Isolation QA.
 */
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "../firmware/src/unleashed/wave8/ul_add512_neon.h"

int main(void)
{
    int fails = 0;
    printf("=== ADDITIVE-512 NEON FULL INTEGRATION QA ===\n");

    /* A1: 256p and 512p active_raw > 64 on low note C2 (65.41 Hz) */
    {
        ul_add512_build_full(0u, 65.41f, 44100.0f, 512u, 0u, 0.8f, 0.5f, 0.0f, 0.0f, 0.5f, 0.2f, 0, 1.0f, 1);
        int ok = (ul_add512_pool[0].active && ul_add512_pool[0].active_raw > 250u);
        if (!ok) fails++;
        printf("  [%s] A1_512P_ACTIVE_PARTIALS raw=%u\n", ok ? "PASS" : "FAIL", ul_add512_pool[0].active_raw);
    }

    /* A2: Pitch bend (pitch_mul = 1.5x) measurably shifts omega & waveform */
    {
        float l1[256] = {0}, r1[256] = {0}, l2[256] = {0}, r2[256] = {0};
        ul_add512_build_full(0u, 220.0f, 44100.0f, 256u, 0u, 0.5f, 0.5f, 0.0f, 0.0f, 0.5f, 0.0f, 0, 1.0f, 1);
        ul_add512_render_block_spread_mod(0u, l1, r1, 256u, 0.3f, 1.0f);
        ul_add512_build_full(1u, 220.0f, 44100.0f, 256u, 0u, 0.5f, 0.5f, 0.0f, 0.0f, 0.5f, 0.0f, 0, 1.0f, 1);
        ul_add512_render_block_spread_mod(1u, l2, r2, 256u, 0.3f, 1.5f);
        float diff = 0.0f;
        for (int i = 0; i < 256; i++) diff += fabsf(l1[i] - l2[i]);
        int ok = (diff > 1.0f && isfinite(diff));
        if (!ok) fails++;
        printf("  [%s] A2_PITCH_BEND_LIVE diff=%.3f\n", ok ? "PASS" : "FAIL", diff);
    }

    /* A3: SHAPE/ODD-EVN/COMB/DECAY measurably alter output */
    {
        float la[256] = {0}, ra[256] = {0}, lb[256] = {0}, rb[256] = {0};
        ul_add512_build_full(2u, 110.0f, 44100.0f, 256u, 0u, 0.7f, 0.5f, 0.0f, 0.0f, 0.5f, 0.0f, 0, 1.0f, 1);
        ul_add512_render_block_spread_mod(2u, la, ra, 256u, 0.5f, 1.0f);
        ul_add512_build_full(3u, 110.0f, 44100.0f, 256u, 3u, 0.7f, 0.1f, 0.6f, 0.7f, 0.75f, 0.9f, 1, 1.1f, 1);
        ul_add512_render_block_spread_mod(3u, lb, rb, 256u, 0.5f, 1.0f);
        float diff = 0.0f;
        for (int i = 0; i < 256; i++) diff += fabsf(la[i] - lb[i]);
        int ok = (diff > 1.0f && ul_add512_pool[3].dec_env[50] < 0.99f);
        if (!ok) fails++;
        printf("  [%s] A3_FULL_PARAM_SHAPING diff=%.3f dec_env50=%.4f\n", ok ? "PASS" : "FAIL", diff, ul_add512_pool[3].dec_env[50]);
    }

    /* A4: 8-track pool isolation (slots 0..31 never overwrite across tracks) */
    {
        ul_add512_build_full(0u, 110.0f, 44100.0f, 256u, 0u, 0.5f, 0.5f, 0.0f, 0.0f, 0.5f, 0.0f, 0, 1.0f, 1);
        ul_add512_build_full(4u, 440.0f, 44100.0f, 256u, 1u, 0.8f, 0.2f, 0.0f, 0.0f, 0.5f, 0.0f, 0, 1.0f, 1);
        ul_add512_build_full(28u, 880.0f, 44100.0f, 256u, 2u, 0.9f, 0.9f, 0.0f, 0.3f, 0.6f, 0.0f, 0, 1.0f, 1);
        int ok = (fabsf(ul_add512_pool[0].base_hz[0] - 110.0f) < 0.1f &&
                  fabsf(ul_add512_pool[4].base_hz[0] - 440.0f) < 0.1f &&
                  fabsf(ul_add512_pool[28].base_hz[0] - 880.0f) < 0.1f);
        if (!ok) fails++;
        printf("  [%s] A4_8TRACK_32V_ISOLATION t0=%.1f t1=%.1f t7=%.1f\n",
               ok ? "PASS" : "FAIL", ul_add512_pool[0].base_hz[0], ul_add512_pool[4].base_hz[0], ul_add512_pool[28].base_hz[0]);
    }

    printf("ADD512_QA: total_failures=%d\n", fails);
    return fails ? 1 : 0;
}
