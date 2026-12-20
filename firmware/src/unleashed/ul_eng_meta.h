/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * Canonical per-engine capability & metadata flags (v5.25 Batch 0).
 * Keeps felucca_engine.h ABI completely unchanged while unifying
 * parallel-voice safety, float32 bus capability, and preset FX tiers. */
#ifndef UNLEASHED_UL_ENG_META_H
#define UNLEASHED_UL_ENG_META_H

#include <stdint.h>

enum {
    UL_EM_NONE           = 0u,
    UL_EM_NO_PAR_VOICES  = 1u << 0, /* Mutates shared per-part/global state in render */
    UL_EM_F32_BUS        = 1u << 1, /* Has native ENG_RENDER_F32 stereo callback */
    UL_EM_HAS_ON_PRESET  = 1u << 2, /* Requires per-engine preset sync hook */
    UL_EM_ACOUSTIC_DRY   = 1u << 3, /* Natural/acoustic preset defaults */
    UL_EM_DUAL_TIER_D    = 1u << 4, /* Incompatible with DUAL ENG B secondary */
};

typedef struct {
    uint16_t flags;
    uint8_t  flt_slot_enc; /* hi nibble: cutoff slot+1, lo nibble: res slot+1 */
    uint8_t  poly_headroom_pct; /* 100 = default, <100 = extra polyphonic scaling */
} ul_eng_meta_t;

#endif /* UNLEASHED_UL_ENG_META_H */
