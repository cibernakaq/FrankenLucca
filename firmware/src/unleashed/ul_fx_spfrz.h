/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 * Thin adapter delegating pure C11 spectral freeze FX DSP to
 * firmware/src/fl_orig/fx/spfrz_kernel.h. */
#ifndef UNLEASHED_UL_FX_SPFRZ_H
#define UNLEASHED_UL_FX_SPFRZ_H

#include <stdint.h>
#include "ul_dsp_compat.h"
#include "../fl_orig/fx/spfrz_kernel.h"

#define UL_SPFRZ_BANDS FL_SPFRZ_BANDS
#ifndef UL_FX_V530_NTRK
#define UL_FX_V530_NTRK 8u
#endif

typedef fl_spfrz_st_t ul_spfrz_st_t;
static ul_spfrz_st_t ul_spfrz_pool[3u * UL_FX_V530_NTRK];

static inline void ul_spfrz_reset(uint32_t slot)
{
    fl_spfrz_reset(&ul_spfrz_pool[slot % (3u * UL_FX_V530_NTRK)]);
}

static inline void ul_spfrz_process(
    uint32_t slot, int32_t *b, uint32_t n,
    int32_t a_frez, int32_t b_blur, int32_t c_shft,
    int32_t *sw, int32_t tw, int32_t sl_slope)
{
    fl_spfrz_process_q15(&ul_spfrz_pool[slot % (3u * UL_FX_V530_NTRK)],
                         b, n, (float)FS, a_frez, b_blur, c_shft, sw, tw, sl_slope);
}

#endif /* UNLEASHED_UL_FX_SPFRZ_H */
