/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 FrankenLucca Contributors
 *
 * Thin Felucca adapter for the isolated pure C11 ITU-R BS.1770-4 / 4x FIR TP kernel in
 * firmware/src/fl_orig/fx/ebur128_tp4x_kernel.h.
 */
#ifndef UNLEASHED_UL_EBUR128_H
#define UNLEASHED_UL_EBUR128_H

#include "../fl_orig/fx/ebur128_tp4x_kernel.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef fl_biquad_f64_t ul_biquad_f64_t;
typedef fl_tp4x_t       ul_tp4x_t;
typedef fl_lufs_state_t ul_lufs_state_t;

#define UL_LUFS_RING_N    FL_LUFS_RING_N
#define UL_LUFS_HIST_BINS FL_LUFS_HIST_BINS

static ul_lufs_state_t ul_lufs_master;

#define ul_bq64_step             fl_bq64_step
#define ul_lufs_setup_filters    fl_lufs_setup_filters
#define ul_lufs_init             fl_lufs_init
#define ul_tp4x_sample           fl_tp4x_sample
#define ul_lufs_push_block100    fl_lufs_push_block100
#define ul_lufs_process_stereo_f32 fl_lufs_process_stereo_f32

#ifdef __cplusplus
}
#endif

#endif /* UNLEASHED_UL_EBUR128_H */
