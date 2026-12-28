/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 FrankenLucca Unleashed Contributors
 *
 * P4 Neural Audio Mosaicking (#68 MOSAIC v2) — Lock-free 16-dim Embedding Index.
 * Frame-rate NPU/CPU writes normalized embeddings; audio-rate performs cosine lookup.
 * Gracefully falls back to classical spectral distance when npu_ready == 0.
 * Pure portable C11, zero heap, zero locks.
 */
#ifndef UNLEASHED_UL_MOSAIC_EMBED_H
#define UNLEASHED_UL_MOSAIC_EMBED_H

#include <math.h>
#include <stdint.h>

#define UL_MOSAIC_EMBED_DIM 16u
#define UL_MOSAIC_CORPUS_MAX 128u

typedef struct {
    float    vec[UL_MOSAIC_CORPUS_MAX][UL_MOSAIC_EMBED_DIM];
    uint16_t count;
    uint8_t  npu_ready; /* 0 = spectral fallback, 1 = NPU latent embeddings active */
} ul_mosaic_embed_index_t;

static ul_mosaic_embed_index_t ul_mosaic_embed;

static inline void ul_mosaic_embed_reset(void)
{
    ul_mosaic_embed.count = 0u;
    ul_mosaic_embed.npu_ready = 0u;
}

static inline int ul_mosaic_embed_put(uint32_t slot, const float *v16)
{
    if (slot >= UL_MOSAIC_CORPUS_MAX || !v16) return -1;
    float norm2 = 0.0f;
    for (uint32_t d = 0u; d < UL_MOSAIC_EMBED_DIM; d++) norm2 += v16[d] * v16[d];
    float inv = (norm2 > 1e-8f) ? (1.0f / sqrtf(norm2)) : 0.0f;
    for (uint32_t d = 0u; d < UL_MOSAIC_EMBED_DIM; d++) ul_mosaic_embed.vec[slot][d] = v16[d] * inv;
    if (slot + 1u > ul_mosaic_embed.count) ul_mosaic_embed.count = (uint16_t)(slot + 1u);
    ul_mosaic_embed.npu_ready = 1u;
    return 0;
}

/* Returns best-matching corpus index by cosine similarity, or -1 if fallback required. */
static inline int ul_mosaic_embed_nearest(const float *query16)
{
    if (!ul_mosaic_embed.npu_ready || ul_mosaic_embed.count == 0u || !query16) return -1;
    float qn = 0.0f;
    for (uint32_t d = 0u; d < UL_MOSAIC_EMBED_DIM; d++) qn += query16[d] * query16[d];
    if (qn < 1e-8f) return -1;
    float inv_q = 1.0f / sqrtf(qn);
    int best = 0;
    float best_dot = -2.0f;
    for (uint32_t i = 0u; i < ul_mosaic_embed.count; i++) {
        float dot = 0.0f;
        for (uint32_t d = 0u; d < UL_MOSAIC_EMBED_DIM; d++)
            dot += ul_mosaic_embed.vec[i][d] * query16[d] * inv_q;
        if (dot > best_dot) { best_dot = dot; best = (int)i; }
    }
    return best;
}

#endif /* UNLEASHED_UL_MOSAIC_EMBED_H */
