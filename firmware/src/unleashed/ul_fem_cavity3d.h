/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 FrankenLucca Unleashed Contributors
 *
 * Thin Felucca adapter for the isolated pure C11 3D FEM Cavity kernel in
 * firmware/src/fl_orig/fx/fem_cavity3d_kernel.h.
 */
#ifndef UNLEASHED_UL_FEM_CAVITY3D_H
#define UNLEASHED_UL_FEM_CAVITY3D_H

#include "../fl_orig/fx/fem_cavity3d_kernel.h"

#define UL_FEM_MODES    FL_FEM_MODES
#define UL_FEM_CAVITIES FL_FEM_CAVITIES

#define UL_CAV_VIOLIN      FL_CAV_VIOLIN
#define UL_CAV_DREADNOUGHT FL_CAV_DREADNOUGHT
#define UL_CAV_BELL        FL_CAV_BELL
#define UL_CAV_ORGAN_PIPE  FL_CAV_ORGAN_PIPE
#define UL_CAV_CONCERT     FL_CAV_CONCERT
#define UL_CAV_MARIMBA     FL_CAV_MARIMBA

typedef fl_fem_cavity_def_t   ul_fem_cavity_def_t;
typedef fl_fem_cavity_state_t ul_fem_cavity_state_t;
typedef fl_fem_trk_cfg_t      ul_fem_trk_cfg_t;

#define UL_FEM_CAVITY_BANK FL_FEM_CAVITY_BANK

#define ul_fem_cavity_cfg         fl_fem_cavity_cfg
#define ul_fem_cavity_reset       fl_fem_cavity_reset
#define ul_fem_cavity_process_f32 fl_fem_cavity_process_f32

static ul_fem_trk_cfg_t ul_fem_trk[8];

static inline void ul_fem_trk_init(void)
{
    for (uint32_t i = 0u; i < 8u; i++) fl_fem_trk_reset(&ul_fem_trk[i], i);
}

static inline void ul_fem_cavity_track_f32_ch_mod(uint32_t ti, uint32_t ch_idx, float *buf, uint32_t n, float fs, float size_mod)
{
    fl_fem_cavity_track_f32_ch_mod(&ul_fem_trk[ti & 7u], ch_idx, buf, n, fs, size_mod);
}

static inline void ul_fem_cavity_track_f32_mod(uint32_t ti, float *buf, uint32_t n, float fs, float size_mod)
{
    ul_fem_cavity_track_f32_ch_mod(ti, 0u, buf, n, fs, size_mod);
}

static inline void ul_fem_cavity_track_f32(uint32_t ti, float *buf, uint32_t n, float fs)
{
    ul_fem_cavity_track_f32_mod(ti, buf, n, fs, 0.0f);
}

#endif /* UNLEASHED_UL_FEM_CAVITY3D_H */
