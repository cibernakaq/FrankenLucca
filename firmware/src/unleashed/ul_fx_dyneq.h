/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 FrankenLucca Contributors
 *
 * Thin Felucca adapter for the isolated pure C11 #61 IT_DYNEQ kernel in
 * firmware/src/fl_orig/fx/dyneq_kernel.h.
 */
#ifndef UNLEASHED_UL_FX_DYNEQ_H
#define UNLEASHED_UL_FX_DYNEQ_H

#include <stdint.h>
#include <string.h>
#include "../fl_orig/fx/dyneq_kernel.h"
#include "ul_dsp_compat.h"

#define UL_DYNEQ_BANDS FL_DYNEQ_BANDS
#ifndef UL_DYNEQ_NTRK
#define UL_DYNEQ_NTRK 8u
#endif

typedef fl_dyneq_st_t ul_dyneq_st_t;

static ul_dyneq_st_t ul_dyneq_pool[3u * UL_DYNEQ_NTRK];

static inline void ul_dyneq_reset(uint32_t slot)
{
    fl_dyneq_reset(&ul_dyneq_pool[slot % (3u * UL_DYNEQ_NTRK)]);
}

static inline void ul_dyneq_update_sc_coefs(ul_dyneq_st_t *st, int32_t b_freq, int32_t c_shrp, float fs)
{
    fl_dyneq_update_sc_coefs(st, b_freq, c_shrp, fs);
}

static inline void ul_dyneq_process(
    uint32_t slot, int32_t *b, uint32_t n,
    int32_t a_dpth, int32_t b_freq, int32_t c_shrp,
    int32_t *sw, int32_t tw, int32_t sl_slope)
{
    fl_dyneq_process_q15(
        &ul_dyneq_pool[slot % (3u * UL_DYNEQ_NTRK)],
        b, n, (float)FS, a_dpth, b_freq, c_shrp, sw, tw, sl_slope);
}

static inline void ul_dyneq_get_telemetry(uint32_t slot, float out_gr_db[UL_DYNEQ_BANDS], uint8_t *act_mask)
{
    fl_dyneq_get_telemetry(&ul_dyneq_pool[slot % (3u * UL_DYNEQ_NTRK)], out_gr_db, act_mask);
}

#endif /* UNLEASHED_UL_FX_DYNEQ_H */
