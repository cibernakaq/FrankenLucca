/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 * v5.26 Continuous Full-Scene Morphing A<->B across all 8 tracks simultaneously.
 * MC-safe: cur_pos is smoothed in mix_block() BEFORE MC_SUBMIT; per-track bak[] is indexed by ti. */
#ifndef UNLEASHED_UL_SCENE_MORPH_H
#define UNLEASHED_UL_SCENE_MORPH_H

#define UL_SM_SLOTS 4u
#define UL_SM_NP    24u

typedef struct {
    uint8_t valid;
    uint8_t rsv[3];
    int16_t p[NTRK][UL_SM_NP];
    uint8_t eng[NTRK];
} ul_scene_snap_t;

typedef struct {
    uint8_t active;
    uint8_t slot_a;
    uint8_t slot_b;
    uint8_t rsv;
    float   target_pos;  /* 0..1 from UI / op 123 */
    float   cur_pos;     /* 0..1 smoothed once per block before MC_SUBMIT */
    float   smat_bias_trk[NTRK]; /* per-track additive bias from SM_DST_SCENE_MORPH (MC-safe) */
    uint8_t bak_valid[NTRK];
    int16_t bak[NTRK][UL_SM_NP];
} ul_scene_morph_t;

static ul_scene_snap_t  ul_scene_snaps[UL_SM_SLOTS] __attribute__((section(".pool")));
static ul_scene_morph_t ul_scene_morph __attribute__((section(".pool")));

static inline uint8_t ul_scene_morph_valid_mask(void)
{
    uint8_t m = 0u, s;
    for (s = 0u; s < UL_SM_SLOTS; s++)
        if (ul_scene_snaps[s].valid)
            m |= (uint8_t)(1u << s);
    return m;
}

#endif /* UNLEASHED_UL_SCENE_MORPH_H */
