/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 FrankenLucca Unleashed Contributors
 * Thin adapter delegating pure C11 16D cosine embedding search to
 * firmware/src/fl_orig/fx/mosaic_embed_kernel.h. */
#ifndef UNLEASHED_UL_MOSAIC_EMBED_H
#define UNLEASHED_UL_MOSAIC_EMBED_H

#include "../fl_orig/fx/mosaic_embed_kernel.h"

#define UL_MOSAIC_EMBED_DIM  FL_MOSAIC_EMBED_DIM
#define UL_MOSAIC_CORPUS_MAX FL_MOSAIC_CORPUS_MAX

typedef fl_mosaic_embed_index_t ul_mosaic_embed_index_t;

static ul_mosaic_embed_index_t ul_mosaic_embed;

static inline void ul_mosaic_embed_reset(void)
{
    fl_mosaic_embed_reset(&ul_mosaic_embed);
}

static inline int ul_mosaic_embed_put(uint32_t slot, const float *v16)
{
    return fl_mosaic_embed_put(&ul_mosaic_embed, slot, v16);
}

static inline int ul_mosaic_embed_nearest(const float *query16)
{
    return fl_mosaic_embed_nearest(&ul_mosaic_embed, query16);
}

static inline int ul_mosaic_embed_topk(const float *query16, uint32_t k_max, int *out_idx)
{
    return fl_mosaic_embed_topk(&ul_mosaic_embed, query16, k_max, out_idx);
}

#endif /* UNLEASHED_UL_MOSAIC_EMBED_H */
