/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 FrankenLucca Contributors
 *
 * Thin Felucca adapter for the isolated pure C11 #60 IT_DISPR kernel in
 * firmware/src/fl_orig/fx/dispr_kernel.h.
 */
#ifndef UNLEASHED_UL_FX_DISPR_H
#define UNLEASHED_UL_FX_DISPR_H

#include <stdint.h>
#include <string.h>
#include "../fl_orig/fx/dispr_kernel.h"
#include "ul_dsp_compat.h"

#define UL_DISPR_MAX_STAGES FL_DISPR_MAX_STAGES
#ifndef UL_DISPR_NTRK
#define UL_DISPR_NTRK 8u
#endif

typedef fl_dispr_st_t ul_dispr_st_t;

static ul_dispr_st_t ul_dispr_pool[3u * UL_DISPR_NTRK];

static inline void ul_dispr_reset(uint32_t slot)
{
    fl_dispr_reset(&ul_dispr_pool[slot % (3u * UL_DISPR_NTRK)]);
}

static inline void ul_dispr_process(
    uint32_t slot, int32_t *b, uint32_t n,
    int32_t a_freq, int32_t b_pnch, int32_t c_stag,
    int32_t *sw, int32_t tw, int32_t sl_slope)
{
    fl_dispr_process_q15(
        &ul_dispr_pool[slot % (3u * UL_DISPR_NTRK)],
        b, n, (float)FS, a_freq, b_pnch, c_stag, sw, tw, sl_slope);
}

static inline void ul_dispr_params_from_abc(
    int32_t a_freq, int32_t b_pnch, int32_t c_stag, float fs,
    float *fc_out, float *r_out, uint32_t *m_out)
{
    fl_dispr_params_from_abc(a_freq, b_pnch, c_stag, fs, fc_out, r_out, m_out);
}

static inline float ul_dispr_group_delay_ms(
    float fc_hz, float r, uint32_t stages, float freq_hz, float fs)
{
    return fl_dispr_group_delay_ms(fc_hz, r, stages, freq_hz, fs);
}

#endif /* UNLEASHED_UL_FX_DISPR_H */
