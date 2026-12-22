/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * v5.30 GENO-DNA — Portable C11 Genetic Preset Evolution & Audio-to-Patch Engine:
 *   - Works across ALL 73 consolidated engines (#0..#96)
 *   - Schema-preserving safe genome (OSC/FLT/ENV/FX) with 4 GEN-LOCK bitmasks
 *   - Interactive radial colony: Seed + 8 Branches (B0..B7), BLX-alpha crossover,
 *     adaptive Gaussian mutation, elitism (starred branches survive), 4-level UNDO
 *   - Continuous radial morphing (Seed <-> Branch)
 *   - Multi-resolution STFT (256 + 1024) + 16 log-Mel bands + 8 MFCC + ADSR + F0
 *     Audio-to-Patch signature extractor & (mu+lambda)-ES fitness matcher
 *     (runs strictly on a headless worker thread, NEVER on the RT audio thread!)
 *
 * Zero heap allocations, zero Android/JNI/Windows headers.
 */
#ifndef UNLEASHED_UL_GENO_EVOLVE_H
#define UNLEASHED_UL_GENO_EVOLVE_H

#include <stdint.h>

#define UL_GENO_BRANCHES   8u
#define UL_GENO_GENES      20u
#define UL_GENO_UNDO_DEPTH 4u
#define UL_GENO_MEL_BANDS  16u
#define UL_GENO_MFCC_N     8u
#define UL_GENO_ADSR_BINS  8u

/* GEN-LOCK bitmasks */
#define UL_GENO_LOCK_OSC   (1u << 0)  /* P_E0..P_E7 */
#define UL_GENO_LOCK_FLT   (1u << 1)  /* P_FLT, P_CUT, P_RES, P_FENV */
#define UL_GENO_LOCK_ENV   (1u << 2)  /* P_ATK, P_DEC, P_SUS, P_REL */
#define UL_GENO_LOCK_FX    (1u << 3)  /* P_INS1..P_INS4 / sends */

/* Compact genome (20 int16 genes mapping to core track_t.p[] slots) */
typedef struct {
    int16_t g[UL_GENO_GENES]; /* [0..7]=E0..E7, [8..11]=FTYPE,CUT,RES,FENV, [12..15]=A,D,S,R, [16..19]=FX/MOD */
    uint8_t engine;
    uint8_t starred;
    uint16_t fitness_q10;     /* 0..1000 => 0.0% .. 100.0% match */
} ul_geno_genome_t;

typedef struct {
    float mel[UL_GENO_MEL_BANDS];
    float mfcc[UL_GENO_MFCC_N];
    float adsr[UL_GENO_ADSR_BINS];
    float centroid;
    float flatness;
    float f0_hz;
    uint8_t valid;
} ul_geno_sig_t;

typedef struct {
    ul_geno_genome_t seed;
    ul_geno_genome_t parent_a;
    ul_geno_genome_t parent_b;
    ul_geno_genome_t branch[UL_GENO_BRANCHES];
    ul_geno_genome_t undo[UL_GENO_UNDO_DEPTH];
    uint8_t undo_head;
    uint8_t undo_count;
    uint8_t generation;
    uint8_t has_parents;
    uint8_t lock_mask;
    uint8_t active_branch;
    uint8_t inited;
    uint32_t rng;
} ul_geno_colony_t;

#endif /* UNLEASHED_UL_GENO_EVOLVE_H */
