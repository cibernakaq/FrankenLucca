/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 FrankenLucca Unleashed Contributors
 *
 * Thin Felucca adapter for the isolated pure C11 TUBE RACK kernel in
 * firmware/src/fl_orig/fx/tube_rack_kernel.h.
 */
#ifndef UNLEASHED_UL_TUBE_RACK_H
#define UNLEASHED_UL_TUBE_RACK_H

#include "../fl_orig/fx/tube_rack_kernel.h"

#define UL_TUBE_OFF        FL_TUBE_OFF
#define UL_TUBE_12AX7_WARM FL_TUBE_12AX7_WARM
#define UL_TUBE_EL34_PENT  FL_TUBE_EL34_PENT
#define UL_TUBE_6L6_GRID   FL_TUBE_6L6_GRID
#define UL_TUBE_STARVED    FL_TUBE_STARVED
#define UL_TUBE_CASCODE    FL_TUBE_CASCODE
#define UL_TUBE_N          FL_TUBE_N

#define UL_HR_MACRO_ABYSS    FL_HR_MACRO_ABYSS
#define UL_HR_MACRO_WARP     FL_HR_MACRO_WARP
#define UL_HR_MACRO_FRACTURE FL_HR_MACRO_FRACTURE
#define UL_HR_MACRO_SPYRAL   FL_HR_MACRO_SPYRAL
#define UL_HR_MACRO_N        FL_HR_MACRO_N

typedef fl_tube_rack_t ul_tube_rack_t;

static ul_tube_rack_t ul_tube_rack[8];

#define ul_tube_shape_f    fl_tube_shape_f
#define ul_tube_lncosh     fl_tube_lncosh
#define ul_tube_F1         fl_tube_F1
#define ul_tube_F2         fl_tube_F2
#define ul_tube_model_gain fl_tube_model_gain

static inline void ul_tube_rack_init(void)
{
    for (uint32_t i = 0u; i < 8u; i++) fl_tube_rack_reset(&ul_tube_rack[i]);
}

static inline void ul_tube_apply_macro(uint32_t ti, uint32_t macro, uint8_t amt)
{
    fl_tube_apply_macro(&ul_tube_rack[ti & 7u], macro, amt);
}

static inline void ul_tube_rack_process_f32_ch_mod(uint32_t ti, uint32_t ch, float *buf, uint32_t n, float drv_mod)
{
    fl_tube_rack_process_f32_ch_mod(&ul_tube_rack[ti & 7u], ch, buf, n, drv_mod);
}

static inline void ul_tube_rack_process_f32_mod(uint32_t ti, float *buf, uint32_t n, float drv_mod)
{
    ul_tube_rack_process_f32_ch_mod(ti, 0u, buf, n, drv_mod);
}

static inline void ul_tube_rack_process_f32(uint32_t ti, float *buf, uint32_t n)
{
    ul_tube_rack_process_f32_mod(ti, buf, n, 0.0f);
}

#endif /* UNLEASHED_UL_TUBE_RACK_H */
