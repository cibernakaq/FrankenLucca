/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 * v5.35 True M:N Polyrhythm Rational Clock (ED_CRV op 102 sub 2).
 * Exact Bresenham rational multiplier per track (3:2, 5:4, 7:4, 9:8, ...).
 * Pure portable C11, zero heap, zero locks.
 */
#ifndef UL_POLYRHYTHM_H
#define UL_POLYRHYTHM_H

#include <stdint.h>
#include <string.h>

typedef struct {
    uint8_t  num; /* 1..16 (default 1) */
    uint8_t  den; /* 1..16 (default 1) */
    uint32_t acc; /* Bresenham remainder */
} ul_poly_clk_t;

static ul_poly_clk_t ul_poly_clk[8];

static inline void ul_poly_reset(void)
{
    uint32_t i;
    for (i = 0u; i < 8u; i++) {
        ul_poly_clk[i].num = 1u;
        ul_poly_clk[i].den = 1u;
        ul_poly_clk[i].acc = 0u;
    }
}

static inline void ul_poly_set(uint32_t ti, uint8_t num, uint8_t den)
{
    if (ti >= 8u) return;
    ul_poly_clk[ti].num = (uint8_t)(num < 1u ? 1u : (num > 16u ? 16u : num));
    ul_poly_clk[ti].den = (uint8_t)(den < 1u ? 1u : (den > 16u ? 16u : den));
    ul_poly_clk[ti].acc = 0u;
}

static inline uint32_t ul_poly_scale_samples(uint32_t ti, uint32_t n)
{
    if (ti >= 8u || n == 0u) return n;
    ul_poly_clk_t *p = &ul_poly_clk[ti];
    if (p->num == p->den) return n;
    uint32_t prod = n * (uint32_t)p->num + p->acc;
    uint32_t out = prod / (uint32_t)p->den;
    p->acc = prod % (uint32_t)p->den;
    return out;
}

#endif /* UL_POLYRHYTHM_H */
