/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 * v5.55 Portable C11 AI SEQ + Hybrid GPU/CPU Groove Feel Seqlock + Fine-Grained Guidance.
 * Replaces Kotlin-side AI SEQ & SymbolicGroove duplication (Thin-Host Contract).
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

/* Lock-free seqlock tensor fed by optional LiteRT 2.4.1 GPU (Adreno/Mali) / P7 pack or CPU fallback */
typedef struct {
    volatile uint32_t seq;         /* even = stable, odd = writer updating */
    uint8_t           npu_active;  /* 1 = external GPU/AI tensor (P7) live, 0 = CPU table */
    uint8_t           feel_idx;    /* 0..11 */
    uint8_t           intensity;   /* 0..100 % */
    uint8_t           rsv;
    int8_t            nudge64[16]; /* non-destructive per-16th offset (-24..+24) */
    int8_t            vel_off[16]; /* non-destructive per-16th vel delta (-40..+40) */
} ul_npu_groove_tensor_t;

static ul_npu_groove_tensor_t ul_groove_tensor;

/* 12 deterministic CPU Groove Feel latent tables (used when P7 AI pack absent or disabled) */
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

/* External AI tensor push (e.g. LiteRT 2.4.1 GPU P7 symbolic_groove_v2.tflite). */
static inline void ul_groove_feel_push_external(uint8_t gpu_active, uint8_t intensity,
                                                const int8_t nudge64[16], const int8_t vel_off[16])
{
    uint32_t inten = intensity > 100u ? 100u : intensity;
    ul_groove_tensor.seq++;
    ul_groove_tensor.npu_active = gpu_active ? 1u : 0u;
    ul_groove_tensor.intensity = (uint8_t)inten;
    for (uint32_t i = 0u; i < 16u; i++) {
        int32_t nd = nudge64 ? (int32_t)nudge64[i] : 0;
        int32_t vo = vel_off ? (int32_t)vel_off[i] : 0;
        if (nd < -24) nd = -24; if (nd > 24) nd = 24;
        if (vo < -40) vo = -40; if (vo > 40) vo = 40;
        ul_groove_tensor.nudge64[i] = (int8_t)((nd * (int32_t)inten) / 100);
        ul_groove_tensor.vel_off[i] = (int8_t)((vo * (int32_t)inten) / 100);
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

static inline uint32_t ul_aiseq_extract_scale(uint16_t scale_mask, uint8_t pcs[12])
{
    uint32_t n = 0u;
    if (!scale_mask) scale_mask = 0x0AD5u; /* Natural Minor fallback */
    for (uint32_t i = 0u; i < 12u; i++)
        if ((scale_mask >> i) & 1u) pcs[n++] = (uint8_t)i;
    if (!n) { pcs[0] = 0u; n = 1u; }
    return n;
}

/* Fine-Grained Music-Theoretic Guidance (FGG): snap arbitrary pitch into active scale mask. */
static inline uint8_t ul_aiseq_snap_mask(int32_t midi, uint8_t root, uint16_t scale_mask)
{
    if (midi < 12) midi = 12;
    if (midi > 115) midi = 115;
    if (!scale_mask || scale_mask == 0x0FFFu) return (uint8_t)midi;
    int32_t r = (int32_t)(root % 12u);
    for (int32_t d = 0; d <= 6; d++) {
        int32_t up = midi + d, dn = midi - d;
        if (up <= 115 && ((scale_mask >> (((up - r) % 12 + 12) % 12)) & 1u)) return (uint8_t)up;
        if (dn >= 12  && ((scale_mask >> (((dn - r) % 12 + 12) % 12)) & 1u)) return (uint8_t)dn;
    }
    return (uint8_t)midi;
}

/* Extended symbolic generator respecting active scale mask & producing real polyphonic chords. */
static inline uint32_t ul_aiseq_generate_ex(uint8_t role, uint8_t genre, uint8_t density,
                                            uint8_t root, uint16_t scale_mask, uint8_t seed,
                                            uint32_t slen, uint8_t out_chord[64][4],
                                            uint8_t out_nc[64], uint8_t *out_vel)
{
    uint8_t pcs[12];
    uint32_t npc = ul_aiseq_extract_scale(scale_mask, pcs);
    uint32_t st = 0xA511E9B3u ^ ((uint32_t)genre * 2654435761u) ^ ((uint32_t)seed * 40503u) ^ role;
    uint32_t len = slen < 1u ? 16u : (slen > 64u ? 64u : slen);
    uint32_t dens = density > 100u ? 100u : density;
    uint32_t hits = 0u;
    uint32_t prev_deg = 0u;
    static const uint8_t CHORD_PROGS[8][4] = {
        {0, 5, 3, 4}, {0, 5, 1, 4}, {3, 4, 2, 5}, {0, 6, 5, 4},
        {0, 0, 3, 4}, {0, 3, 5, 4}, {1, 4, 0, 5}, {0, 4, 5, 3}
    };

    for (uint32_t i = 0u; i < len; i++) {
        out_nc[i] = 0u;
        out_chord[i][0] = out_chord[i][1] = out_chord[i][2] = out_chord[i][3] = 0u;
        out_vel[i] = 96u;
        uint32_t m = i & 15u;
        uint32_t r = ul_aiseq_rng(&st);
        if (role == UL_AISEQ_ROLE_DRUM) {
            uint8_t hit = 0u;
            switch (genre & 7u) {
            case 0u: /* BOOM-BAP */
                if (m == 0u || m == 7u || m == 10u) hit |= 1u;
                if (m == 4u || m == 12u) hit |= 2u;
                if ((m & 1u) == 0u || (r % 100u) < (dens >> 1)) hit |= 8u;
                break;
            case 1u: /* TRAP */
                if (m == 0u || m == 6u || m == 10u || (m == 14u && (r % 100u) < dens)) hit |= 1u;
                if (m == 8u) hit |= 2u;
                if ((m & 1u) == 0u || (r % 100u) < dens) hit |= 8u;
                break;
            case 2u: /* CITY POP */
                if (m == 0u || m == 3u || m == 8u || m == 14u) hit |= 1u;
                if (m == 4u || m == 12u) hit |= 2u;
                if (m == 2u || m == 6u || m == 10u || m == 14u) hit |= 16u;
                if ((m & 1u) == 0u) hit |= 8u;
                break;
            case 3u: /* NU METAL */
                if (m == 0u || m == 3u || m == 6u || m == 10u) hit |= 1u;
                if (m == 4u || m == 12u) hit |= 2u;
                if ((m & 1u) == 0u || m == 15u) hit |= 8u;
                break;
            case 4u: /* TECHNO */
                if ((m & 3u) == 0u) hit |= 1u;
                if (m == 4u || m == 12u) hit |= 2u;
                if (m == 2u || m == 6u || m == 10u || m == 14u) hit |= 16u;
                if ((r % 100u) < (dens >> 2)) hit |= 32u;
                break;
            case 5u: /* HOUSE */
                if ((m & 3u) == 0u) hit |= 1u;
                if (m == 4u || m == 12u) hit |= 4u; /* clap */
                if (m == 2u || m == 6u || m == 10u || m == 14u) hit |= 16u;
                break;
            case 6u: /* NEO-SOUL */
                if (m == 0u || m == 5u || m == 10u) hit |= 1u;
                if (m == 4u || m == 12u || (m == 15u && (r % 100u) < dens)) hit |= 2u;
                if (m == 0u || m == 3u || m == 6u || m == 9u || m == 12u) hit |= 8u;
                break;
            default: /* AMBIENT */
                if (m == 0u || (m == 11u && (r % 100u) < dens)) hit |= 1u;
                if (m == 8u && (r % 100u) < dens) hit |= 32u;
                if ((r % 100u) < (dens / 3u)) hit |= 64u;
                break;
            }
            if (hit) {
                out_chord[i][0] = hit;
                out_nc[i] = 1u;
                out_vel[i] = (uint8_t)((m == 0u || m == 4u || m == 12u) ? 116u : 84u + ((r >> 12) % 20u));
                hits++;
            }
        } else if (role == UL_AISEQ_ROLE_CHORD) {
            int stab = (genre == 7u) ? (m == 0u)
                     : (genre == 2u || genre == 6u) ? (m == 0u || m == 6u || m == 12u)
                     : (m == 0u || m == 8u || (m == 12u && (r % 100u) < dens));
            if (stab) {
                uint32_t deg0 = CHORD_PROGS[genre & 7u][(i >> 2) & 3u] % npc;
                uint32_t nv = (npc >= 4u) ? 4u : 3u;
                out_nc[i] = (uint8_t)nv;
                for (uint32_t v = 0u; v < nv; v++) {
                    uint32_t dk = deg0 + v * 2u;
                    uint32_t oct_k = 4u + (dk / npc);
                    uint32_t midi = 12u * oct_k + (root % 12u) + pcs[dk % npc];
                    out_chord[i][v] = (uint8_t)(midi > 108u ? 108u : midi);
                }
                out_vel[i] = (uint8_t)((m == 0u) ? 104u : 86u);
                hits++;
            }
        } else {
            uint32_t thr = (m % 4u == 0u) ? (dens + 25u) : dens;
            if ((r % 100u) < thr) {
                int32_t step = (int32_t)((r >> 8) % 5u) - 2;
                int32_t deg = (int32_t)prev_deg + step;
                if (deg < 0) deg = 0;
                if (deg >= (int32_t)npc) deg = (int32_t)npc - 1;
                prev_deg = (uint32_t)deg;
                uint32_t oct = (role == UL_AISEQ_ROLE_BASS) ? 2u : 4u;
                out_chord[i][0] = (uint8_t)(12u * (oct + 1u) + (root % 12u) + pcs[prev_deg]);
                out_nc[i] = 1u;
                out_vel[i] = (uint8_t)((m % 4u == 0u) ? 112u : 76u + ((r >> 16) % 34u));
                hits++;
            }
        }
    }
    return hits;
}

/* Legacy wrapper preserving exact signature */
static inline uint32_t ul_aiseq_generate(uint8_t role, uint8_t genre, uint8_t density,
                                         uint8_t root, uint8_t seed, uint32_t slen,
                                         uint8_t *out_note, uint8_t *out_vel)
{
    uint8_t ch[64][4], nc[64];
    uint32_t len = slen < 1u ? 16u : (slen > 64u ? 64u : slen);
    uint32_t h = ul_aiseq_generate_ex(role, genre, density, root, 0x0AD5u, seed, len, ch, nc, out_vel);
    for (uint32_t i = 0u; i < len; i++)
        out_note[i] = nc[i] ? ch[i][0] : 0u;
    return h;
}

#endif /* UL_AI_SEQ_H */
