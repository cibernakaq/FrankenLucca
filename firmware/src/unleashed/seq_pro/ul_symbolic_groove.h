/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 FrankenLucca Unleashed Contributors
 *
 * v5.55 Portable C11 Symbolic Groove & Masked Inpainting Engine with
 * Fine-Grained Music-Theoretic Guidance (FGG).
 * Moves the non-Kotlin symbolic engine into Core so Android, DAW (VST3/CLAP/LV2),
 * Linux ARM64 SBC, and Wasm /demo/ share ONE portable implementation.
 * Zero heap, zero locks, pure C11.
 */
#ifndef UL_SYMBOLIC_GROOVE_H
#define UL_SYMBOLIC_GROOVE_H

#include <stdint.h>
#include <string.h>

static const int8_t UL_SG_SWING_TICKS[5][16] = {
    {  0,  4, -1,  5,  2,  4, -1,  6,  0,  4, -1,  5,  2,  5, -1,  6 }, /* BOOM-BAP */
    { -2, 12, -3, 15,  5, 11, -2, 14, -2, 12, -3, 15,  6, 10, -2, 13 }, /* DILLA */
    {  0,  2, -1,  3,  1,  2, -1,  3,  0,  2,  1,  4,  1,  3, -1,  3 }, /* TRAP */
    {  0, 14,  0, 14,  2, 14,  0, 14,  0, 14,  1, 14,  2, 14,  0, 14 }, /* JAZZ */
    {  0,  6,  2,  7, -1,  6,  2,  7,  0,  5,  2,  8, -1,  6,  2,  7 }  /* AFRO */
};

static const int8_t UL_SG_ACCENT[5][16] = {
    { 10, -12,  4, -8, 14, -10,  2, -8,  8, -12,  4, -8, 14, -10,  0, -10 },
    {  8, -16,  2,-12, 12, -14, -2,-10,  6, -16,  4,-12, 12, -14,  0, -12 },
    { 12,  -6, -2, -4, 10,  -6,  4, -2, 12,  -8, -2,  0, 10,  -4,  2,  -2 },
    {  6, -12,  2, -8,  8, -10,  2, -8,  6, -12,  2, -8,  8, -10,  2,  -8 },
    { 10,  -8,  6, -6, -2,  10, -6,  8, 10,  -8,  6, -6, -2,  10, -6,   8 }
};

static const uint8_t UL_SG_METRIC_SAL[16] = {
    100, 20, 55, 25, 85, 20, 50, 25, 92, 20, 55, 25, 82, 20, 48, 30
};

/* Humanize 16-step groove offsets with style curve + tempo-aware scaling. */
static inline void ul_sg_humanize_groove(uint8_t style, uint8_t strength_pct,
                                         const uint8_t in_vel[16],
                                         int8_t out_nudge64[16], uint8_t out_vel[16])
{
    uint32_t st = style % 5u;
    int32_t str = (strength_pct > 100u) ? 100 : (int32_t)strength_pct;
    for (uint32_t i = 0u; i < 16u; i++) {
        out_nudge64[i] = (int8_t)((UL_SG_SWING_TICKS[st][i] * str) / 100);
        int32_t v = (int32_t)(in_vel ? in_vel[i] : 96u) + ((UL_SG_ACCENT[st][i] * str) / 100);
        out_vel[i] = (uint8_t)(v < 12 ? 12 : (v > 127 ? 127 : v));
    }
}

/* Masked melodic inpainting with anchor homing & Fine-Grained Music-Theoretic Guidance (FGG). */
static inline uint32_t ul_sg_inpaint(uint32_t slen, uint32_t mask_start, uint32_t mask_end,
                                     uint8_t density_pct, uint8_t root, uint16_t scale_mask,
                                     uint32_t seed, uint8_t *notes_io, uint8_t *vels_io)
{
    if (slen < 1u) return 0u;
    if (slen > 64u) slen = 64u;
    if (mask_start >= slen) return 0u;
    if (mask_end >= slen) mask_end = slen - 1u;
    if (mask_end < mask_start) return 0u;

    uint8_t pcs[12];
    uint32_t npc = ul_aiseq_extract_scale(scale_mask, pcs);
    uint8_t prev_a = (mask_start > 0u && notes_io[mask_start - 1u]) ? notes_io[mask_start - 1u] : (uint8_t)(60u + (root % 12u));
    uint8_t next_a = (mask_end + 1u < slen && notes_io[mask_end + 1u]) ? notes_io[mask_end + 1u] : prev_a;
    uint32_t span = mask_end - mask_start + 1u;
    uint32_t rng = seed ? seed : 0x6C8E9CF5u;
    uint32_t filled = 0u;
    int32_t cur_note = (int32_t)prev_a;

    for (uint32_t i = mask_start; i <= mask_end; i++) {
        uint32_t pos = i - mask_start;
        rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5;
        uint32_t sal = (uint32_t)UL_SG_METRIC_SAL[i & 15u];
        uint32_t thr = ((uint32_t)density_pct * 3u + sal) >> 2;
        if ((rng % 100u) >= thr && i != mask_start) {
            notes_io[i] = 0u;
            vels_io[i] = 0u;
            continue;
        }
        /* Homing pull toward end anchor in second half of masked region */
        int32_t step = (int32_t)((rng >> 8) % 5u) - 2;
        if (pos * 2u >= span) {
            int32_t diff = (int32_t)next_a - cur_note;
            if (diff > 2) step += 2;
            else if (diff < -2) step -= 2;
        }
        cur_note = (int32_t)ul_aiseq_snap_mask(cur_note + step, root, scale_mask);
        if (cur_note < 36) cur_note = 36 + (int32_t)pcs[0];
        if (cur_note > 88) cur_note = 84 + (int32_t)pcs[0];
        notes_io[i] = (uint8_t)cur_note;
        vels_io[i] = (uint8_t)(76u + ((sal * 38u) / 100u) + ((rng >> 16) % 12u));
        if (vels_io[i] > 127u) vels_io[i] = 127u;
        filled++;
    }
    (void)npc;
    return filled;
}

#endif /* UL_SYMBOLIC_GROOVE_H */
