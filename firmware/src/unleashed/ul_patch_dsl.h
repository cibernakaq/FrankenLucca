/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * v5.30 FL-SCRIPT — Human-Readable Declarative Patch DSL for ALL 73 Engines:
 *   patch "NAME" {
 *     engine WASSERSTEIN
 *     spec_a = 1; spec_b = 4; morph = 42%; spread = rand(65, 95)
 *     env attack=35ms decay=420ms sustain=78% release=680ms
 *     filter type=LP cutoff=72% res=35% env=+40%
 *     lfo1 sine 0.45Hz -> morph +38%
 *     smat VEL -> CUT +45%
 *     fx1 SHFDN a=48 b=62 c=74 mix=34%
 *     fx2 NWDF model=TAPE a=32 b=48 c=64 mix=28%
 *   }
 *
 * Zero heap allocations, zero Android/JNI/Windows headers.
 */
#ifndef UNLEASHED_UL_PATCH_DSL_H
#define UNLEASHED_UL_PATCH_DSL_H

#include <stdint.h>

typedef struct {
    int      ok;
    uint32_t line;
    uint32_t applied;
    char     error[96];
} ul_patch_dsl_res_t;

#endif /* UNLEASHED_UL_PATCH_DSL_H */
