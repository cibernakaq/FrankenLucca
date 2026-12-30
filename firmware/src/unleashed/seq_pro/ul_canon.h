/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * Thin Felucca adapter for the isolated pure C11 Canon 4-playhead engine in
 * firmware/src/fl_orig/seq/canon_kernel.h.
 */
#ifndef UL_CANON_H
#define UL_CANON_H

#include "../../fl_orig/seq/canon_kernel.h"

#define UL_CANON_HEADS FL_CANON_HEADS
#define UL_CANON_FWD   FL_CANON_FWD
#define UL_CANON_REV   FL_CANON_REV
#define UL_CANON_PING  FL_CANON_PING

typedef fl_canon_head_t ul_canon_head_t;
typedef fl_canon_lane_t ul_canon_trk_t;

#define UL_CANON_SPEED_Q8  FL_CANON_SPEED_Q8
#define ul_canon_speed_q16 fl_canon_speed_q16
#define ul_canon_step_next fl_canon_step_next

static ul_canon_trk_t ul_canon[8];

static inline void ul_canon_reset(void)
{
    for (uint32_t t = 0u; t < 8u; t++) fl_canon_lane_reset(&ul_canon[t]);
}

static inline void ul_canon_reset_rt(void)
{
    for (uint32_t t = 0u; t < 8u; t++) fl_canon_lane_reset_rt(&ul_canon[t]);
}

static inline int ul_canon_advance_samples(uint32_t ti, uint32_t hi, uint32_t n,
                                           uint32_t period_samp, uint32_t slen, uint16_t *step_out)
{
    if (ti >= 8u) return 0;
    return fl_canon_lane_advance_samples(&ul_canon[ti], hi, n, period_samp, slen, step_out);
}

static inline int ul_canon_advance_head(uint32_t ti, uint32_t hi, uint32_t slen, uint16_t *step_out)
{
    if (ti >= 8u) return 0;
    return fl_canon_lane_advance_head(&ul_canon[ti], hi, slen, step_out);
}

#endif /* UL_CANON_H */
