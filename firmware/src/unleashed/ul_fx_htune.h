/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 * Thin adapter delegating pure C11 Auto-Tune / Hard-Tune FX DSP to
 * firmware/src/fl_orig/fx/htune_kernel.h. */
#ifndef UL_FX_HTUNE_H
#define UL_FX_HTUNE_H

#include <stdint.h>
#include "../fl_orig/fx/htune_kernel.h"

#define HT_BUF_LEN   FL_HT_BUF_LEN
#define HT_BUF_MASK  FL_HT_BUF_MASK
#define HT_MIN_LAG   44u
#define HT_MAX_LAG   440u
#define HT_WIN       FL_HT_WIN

typedef fl_htune_state_t ul_htune_state_t;

static inline uint16_t ul_scale_mask_12(int sc)
{
    return fl_ht_scale_mask_12(sc);
}

static inline float ht_snap_ratio(float f0_hz, int root_pc, uint16_t scale_mask, float humanize01)
{
    return fl_ht_snap_ratio(f0_hz, root_pc, scale_mask, humanize01);
}

static inline void ul_htune_estimate(ul_htune_state_t *s, float sr, int root_pc, uint16_t scale_mask, float humanize01)
{
    fl_htune_estimate(s, sr, root_pc, scale_mask, humanize01);
}

static inline void ul_htune_process(ul_htune_state_t *s, float *io_l, float *io_r, uint32_t n,
                                    float sr, float retune01, float humanize01, float mix01,
                                    int root_pc, uint16_t scale_mask)
{
    fl_htune_process(s, io_l, io_r, n, sr, retune01, humanize01, mix01, root_pc, scale_mask);
}

#endif /* UL_FX_HTUNE_H */
