/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 FrankenLucca Unleashed Contributors
 *
 * Thin Felucca adapter for the isolated pure C11 Aksak / FS2002 kernel in
 * firmware/src/fl_orig/seq/aksak_kernel.h.
 */
#ifndef UL_AKSAK_H
#define UL_AKSAK_H

#include "../../fl_orig/seq/aksak_kernel.h"

#define UL_AKSAK_OFF   FL_AKSAK_OFF
#define UL_AKSAK_223   FL_AKSAK_223
#define UL_AKSAK_322   FL_AKSAK_322
#define UL_AKSAK_232   FL_AKSAK_232
#define UL_AKSAK_2223  FL_AKSAK_2223
#define UL_AKSAK_3222  FL_AKSAK_3222
#define UL_AKSAK_332   FL_AKSAK_332
#define UL_AKSAK_22322 FL_AKSAK_22322
#define UL_AKSAK_COUNT FL_AKSAK_COUNT

#define N_UL_AKSAK FL_AKSAK_NAMES

static uint8_t ul_aksak_mode[8];
static uint8_t ul_swing_adaptive[8];
static uint8_t ul_step_gate[8][1024] __attribute__((section(".pool")));
static uint8_t ul_motion_smooth[8];
static uint8_t ul_midi_clk_out = 0u;
static uint8_t ul_seq_midi_out_mask = 0u;
static uint8_t ul_last_trig_ok[8];
static uint8_t ul_first_pass[8];

static inline void ul_aksak_reset(void)
{
    for (uint32_t t = 0u; t < 8u; t++) {
        ul_aksak_mode[t] = 0u;
        ul_swing_adaptive[t] = 0u;
        ul_motion_smooth[t] = 0u;
        ul_last_trig_ok[t] = 0u;
        ul_first_pass[t] = 1u;
    }
}

static inline uint32_t ul_aksak_step_len(uint32_t ti, uint32_t idx, uint32_t base_len)
{
    if (ti >= 8u) return base_len;
    return fl_aksak_step_len_for_mode(ul_aksak_mode[ti], idx, base_len);
}

#define ul_fs2002_swing_delta fl_fs2002_swing_delta

#endif /* UL_AKSAK_H */
