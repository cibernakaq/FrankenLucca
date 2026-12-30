/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 FrankenLucca Unleashed Contributors
 *
 * Thin Felucca adapter for the isolated pure C11 Polyrhythm clock in
 * firmware/src/fl_orig/seq/polyrhythm_kernel.h.
 */
#ifndef UL_POLYRHYTHM_H
#define UL_POLYRHYTHM_H

#include "../../fl_orig/seq/polyrhythm_kernel.h"

typedef fl_poly_clk_t ul_poly_clk_t;

static ul_poly_clk_t ul_poly_clk[8];

static inline void ul_poly_reset(void)
{
    for (uint32_t i = 0u; i < 8u; i++) fl_poly_clk_reset(&ul_poly_clk[i]);
}

static inline void ul_poly_set(uint32_t ti, uint8_t num, uint8_t den)
{
    if (ti >= 8u) return;
    fl_poly_clk_set(&ul_poly_clk[ti], num, den);
}

static inline uint32_t ul_poly_scale_samples(uint32_t ti, uint32_t n)
{
    if (ti >= 8u || n == 0u) return n;
    return fl_poly_clk_scale(&ul_poly_clk[ti], n);
}

#endif /* UL_POLYRHYTHM_H */
