/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 * v5.35 Portable C11 AI SEQ + Hybrid NPU Groove Feel (ED_CRV op 104).
 * Replaces Kotlin-side AI SEQ coroutine loop (Thin-Host Contract).
 * Pure portable C11, zero heap, zero locks.
 */
#ifndef UL_AI_SEQ_H
#define UL_AI_SEQ_H

#include <stdint.h>
#include <string.h>

#define UL_AISEQ_GENRES  8u
#define UL_GROOVE_FEELS 12u

enum {
    UL_AISEQ_ROLE_DRUM   = 0,
    UL_AISEQ_ROLE_BASS   = 1,
    UL_AISEQ_ROLE_CHORD  = 2,
    UL_AISEQ_ROLE_MELODY = 3
};

static const char *const N_UL_AISEQ_GENRE[UL_AISEQ_GENRES] = {
    "BOOM-BAP", "TRAP", "CITY POP", "NU METAL",
    "TECHNO", "HOUSE", "NEO-SOUL", "AMBIENT"
};

static const char *const N_UL_GROOVE_FEEL[UL_GROOVE_FEELS] = {
    "STRAIGHT", "BOOM-BAP", "DILLA", "MPC 58%", "MPC 64%", "TRAP BNC",
    "NEO-SOUL", "SAMBA", "AFROBEAT", "CITY POP", "NU METAL", "JAZZ SWG"
};

/* Lock-free seqlock tensor fed by optional Hexagon/NeuroPilot NPU or CPU fallback */
typedef struct {
    volatile uint32_t seq;         /* even = stable, odd = writer updating */
    uint8_t           npu_active;  /* 1 = NPU coprocessor tensor live, 0 = CPU fallback */
    uint8_t           feel_idx;    /* 0..11 */
    uint8_t           intensity;   /* 0..100 % */
    uint8_t           rsv;
    int8_t            nudge64[16]; /* non-destructive per-16th offset (-24..+24) */
    int8_t            vel_off[16]; /* non-destructive per-16th vel delta (-40..+40) */
} ul_npu_groove_tensor_t;

static ul_npu_groove_tensor_t ul_groove_tensor;

/* 12 deterministic CPU Groove Feel latent tables (used when NPU absent or disabled) */
static const int8_t UL_GROOVE_NUDGE[UL_GROOVE_FEELS][16] = {
    {  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0 }, /* STRAIGHT */
    {  0,  6, -2,  8,  3,  6, -1,  9,  0,  5, -2,  8,  4,  7, -1, 10 }, /* BOOM-BAP */
    { -3, 14, -4, 18,  7, 13, -3, 17, -2, 15, -4, 19,  8, 12, -2, 16 }, /* DILLA */
    {  0, 10,  0, 10,  0, 10,  0, 10,  0, 10,  0, 10,  0, 10,  0, 10 }, /* MPC 58% */
    {  0, 18,  0, 18,  0, 18,  0, 18,  0, 18,  0, 18,  0, 18,  0, 18 }, /* MPC 64% */
    {  0,  3, -1,  4,  2,  3, -2,  5,  0,  2,  1,  6,  2,  4, -1,  5 }, /* TRAP BNC */
    { -2,  9,  1, 12,  5, 10, -2, 13, -1, 11,  2, 14,  6,  9, -1, 12 }, /* NEO-SOUL */
    {  0,  7, -3,  4,  0,  6, -4,  5,  0,  8, -3,  4,  0,  6, -4,  5 }, /* SAMBA */
    {  0,  5,  2,  8, -2,  6,  3,  7,  0,  5,  2,  9, -1,  6,  3,  8 }, /* AFROBEAT */
    {  0,  4, -1,  5,  1,  4, -1,  5,  0,  4, -1,  5,  1,  4, -1,  5 }, /* CITY POP */
    {  0, -2,  0, -2,  3, -2,  0, -2,  0, -2,  0, -2,  4, -2,  0, -2 }, /* NU METAL */
    {  0, 16,  0, 16,  2, 16,  0, 16,  0, 16,  1, 16,  2, 16,  0, 16 }  /* JAZZ SWG */
};

static const int8_t UL_GROOVE_VEL[UL_GROOVE_FEELS][16] = {
    {  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0 },
    { 10,-14,  4,-10, 14,-12,  2,-10,  8,-14,  4,-10, 16,-12,  0,-12 },
    {  8,-18,  2,-14, 12,-16, -2,-12,  6,-18,  4,-14, 14,-16,  0,-14 },
    {  6, -8,  2, -8,  6, -8,  2, -8,  6, -8,  2, -8,  6, -8,  2, -8 },
    {  8,-12,  2,-12,  8,-12,  2,-12,  8,-12,  2,-12,  8,-12,  2,-12 },
    { 12, -8, -4, -6, 10, -8,  4, -4, 12,-10, -4, -2, 10, -6,  2, -4 },
    {  6,-12,  4, -8,  8,-14,  4, -6,  6,-12,  6, -8, 10,-14,  2,-10 },
    {  8, -6,  6,-10,  4, -8,  8, -6,  8, -6,  6,-10,  4, -8,  8, -6 },
    { 10, -8,  6, -6, -4, 10, -6,  8, 10, -8,  6, -6, -4, 10, -6,  8 },
    {  8, -4,  4, -4, 10, -4,  4, -2,  8, -4,  4, -4, 10, -4,  4, -2 },
    { 16, -6,  8, -4, 18, -6,  6, -4, 16, -6,  8, -4, 18, -6,  6, -2 },
    {  6,-14,  2,-10,  8,-12,  2,-10,  6,-14,  2,-10,  8,-12,  2,-10 }
};

static inline void ul_groove_feel_set(uint8_t feel_idx, uint8_t intensity)
{
    uint32_t fi = feel_idx % UL_GROOVE_FEELS;
    uint32_t inten = intensity > 100u ? 100u : intensity;
    ul_groove_tensor.seq++;
    ul_groove_tensor.npu_active = 0u;
    ul_groove_tensor.feel_idx = (uint8_t)fi;
    ul_groove_tensor.intensity = (uint8_t)inten;
    for (uint32_t i = 0u; i < 16u; i++) {
        ul_groove_tensor.nudge64[i] = (int8_t)((UL_GROOVE_NUDGE[fi][i] * (int32_t)inten) / 100);
        ul_groove_tensor.vel_off[i] = (int8_t)((UL_GROOVE_VEL[fi][i] * (int32_t)inten) / 100);
    }
    ul_groove_tensor.seq++;
}

static inline void ul_groove_feel_reset(void)
{
    memset(&ul_groove_tensor, 0, sizeof(ul_groove_tensor));
}

static inline void ul_groove_feel_read_step(uint32_t step16, int32_t *nudge64_out, int32_t *vel_off_out)
{
    uint32_t s = step16 & 15u;
    if (ul_groove_tensor.intensity == 0u) {
        if (nudge64_out) *nudge64_out = 0;
        if (vel_off_out) *vel_off_out = 0;
        return;
    }
    uint32_t s0, s1;
    int32_t nd = 0, vo = 0;
    for (uint32_t tries = 0u; tries < 3u; tries++) {
        s0 = ul_groove_tensor.seq;
        if (s0 & 1u) continue;
        nd = (int32_t)ul_groove_tensor.nudge64[s];
        vo = (int32_t)ul_groove_tensor.vel_off[s];
        s1 = ul_groove_tensor.seq;
        if (s0 == s1) break;
    }
    if (nudge64_out) *nudge64_out = nd;
    if (vel_off_out) *vel_off_out = vo;
}

static inline uint32_t ul_aiseq_rng(uint32_t *s)
{
    uint32_t x = *s ? *s : 0x9E3779B9u;
    x ^= x << 13; x ^= x >> 17; x ^= x << 5;
    *s = x;
    return x;
}

/* Generate deterministic symbolic pattern (16..64 steps) in portable C11.
 * out_note[i]: MIDI note (or drum hit bitmask if role == DRUM), 0 = rest.
 * out_vel[i]: velocity 1..127. */
static inline uint32_t ul_aiseq_generate(uint8_t role, uint8_t genre, uint8_t density,
                                         uint8_t root, uint8_t seed, uint32_t slen,
                                         uint8_t *out_note, uint8_t *out_vel)
{
    static const uint8_t SCALE[7] = { 0, 2, 3, 5, 7, 8, 10 }; /* natural minor */
    uint32_t st = 0xA511E9B3u ^ ((uint32_t)genre * 2654435761u) ^ ((uint32_t)seed * 40503u) ^ role;
    uint32_t len = slen < 1u ? 16u : (slen > 64u ? 64u : slen);
    uint32_t dens = density > 100u ? 100u : density;
    uint32_t hits = 0u;
    uint8_t prev_deg = 0u;

    for (uint32_t i = 0u; i < len; i++) {
        out_note[i] = 0u;
        out_vel[i] = 96u;
        uint32_t m = i & 15u;
        uint32_t r = ul_aiseq_rng(&st);
        if (role == UL_AISEQ_ROLE_DRUM) {
            uint8_t hit = 0u;
            if (genre == 1u) { /* TRAP */
                if (m == 0u || m == 6u || m == 10u || (m == 14u && (r % 100u) < dens)) hit |= 1u;
                if (m == 8u) hit |= 2u;
                if ((m & 1u) == 0u || (r % 100u) < dens) hit |= 8u;
            } else if (genre == 4u || genre == 5u) { /* TECHNO / HOUSE */
                if ((m & 3u) == 0u) hit |= 1u;
                if (m == 4u || m == 12u) hit |= 2u;
                if (m == 2u || m == 6u || m == 10u || m == 14u) hit |= 16u;
            } else if (genre == 3u) { /* NU METAL */
                if (m == 0u || m == 3u || m == 6u || m == 10u) hit |= 1u;
                if (m == 4u || m == 12u) hit |= 2u;
                if ((m & 1u) == 0u) hit |= 8u;
            } else { /* BOOM-BAP / CITY POP / NEO-SOUL / AMBIENT */
                if (m == 0u || m == 7u || m == 10u) hit |= 1u;
                if (m == 4u || m == 12u) hit |= 2u;
                if ((m & 1u) == 0u || (r % 100u) < (dens >> 1)) hit |= 8u;
            }
            if (hit) {
                out_note[i] = hit;
                out_vel[i] = (uint8_t)((m == 0u || m == 4u || m == 12u) ? 118u : 88u);
                hits++;
            }
        } else {
            uint32_t thr = (m % 4u == 0u) ? (dens + 25u) : dens;
            if ((r % 100u) < thr) {
                /* Markov-biased melodic contour */
                int32_t step = (int32_t)((r >> 8) % 5u) - 2;
                int32_t deg = (int32_t)prev_deg + step;
                if (deg < 0) deg = 0;
                if (deg > 6) deg = 6;
                prev_deg = (uint8_t)deg;
                uint32_t oct = (role == UL_AISEQ_ROLE_BASS) ? 2u : ((role == UL_AISEQ_ROLE_CHORD) ? 3u : 4u);
                out_note[i] = (uint8_t)(12u * (oct + 1u) + (root % 12u) + SCALE[deg]);
                out_vel[i] = (uint8_t)((m % 4u == 0u) ? 112u : 76u + ((r >> 16) % 34u));
                hits++;
            }
        }
    }
    return hits;
}

#endif /* UL_AI_SEQ_H */
