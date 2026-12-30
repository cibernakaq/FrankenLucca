/* SPDX-License-Identifier: MPL-2.0 OR GPL-3.0-only */
/* FL-Provenance: ORIGINAL_SOLO_AUTHORED */
/* Pure C11 True M:N Polyrhythm Rational Clock (exact Bresenham multiplier).
 * Zero globals, zero heap, zero locks, zero Felucca dependencies. */
#ifndef FL_ORIG_SEQ_POLYRHYTHM_H
#define FL_ORIG_SEQ_POLYRHYTHM_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    uint8_t  num;
    uint8_t  den;
    uint32_t acc;
} fl_poly_clk_t;

static inline void fl_poly_clk_reset(fl_poly_clk_t *p)
{
    p->num = 1u;
    p->den = 1u;
    p->acc = 0u;
}

static inline void fl_poly_clk_set(fl_poly_clk_t *p, uint8_t num, uint8_t den)
{
    p->num = (uint8_t)(num < 1u ? 1u : (num > 16u ? 16u : num));
    p->den = (uint8_t)(den < 1u ? 1u : (den > 16u ? 16u : den));
    p->acc = 0u;
}

static inline uint32_t fl_poly_clk_scale(fl_poly_clk_t *p, uint32_t n)
{
    if (!p || n == 0u || p->num == p->den) return n;
    uint32_t prod = n * (uint32_t)p->num + p->acc;
    uint32_t out = prod / (uint32_t)p->den;
    p->acc = prod % (uint32_t)p->den;
    return out;
}

#ifdef __cplusplus
}
#endif

#endif /* FL_ORIG_SEQ_POLYRHYTHM_H */
