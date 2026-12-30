/* SPDX-License-Identifier: MPL-2.0 OR GPL-3.0-only */
/* FL-Provenance: ORIGINAL_SOLO_AUTHORED */
/* Pure C11 16-dim normalized embedding cosine index for neural audio mosaicking.
 * Zero globals, zero heap, zero Felucca core dependency. */
#ifndef FL_ORIG_MOSAIC_EMBED_KERNEL_H
#define FL_ORIG_MOSAIC_EMBED_KERNEL_H

#include "../fl_orig_dsp.h"

#ifdef __cplusplus
extern "C" {
#endif

#define FL_MOSAIC_EMBED_DIM  16u
#define FL_MOSAIC_CORPUS_MAX 128u

typedef struct {
    float    vec[FL_MOSAIC_CORPUS_MAX][FL_MOSAIC_EMBED_DIM];
    uint16_t count;
    uint8_t  npu_ready;
} fl_mosaic_embed_index_t;

static inline void fl_mosaic_embed_reset(fl_mosaic_embed_index_t *idx)
{
    if (!idx) return;
    idx->count = 0u;
    idx->npu_ready = 0u;
}

static inline int fl_mosaic_embed_put(fl_mosaic_embed_index_t *idx, uint32_t slot, const float *v16)
{
    if (!idx || slot >= FL_MOSAIC_CORPUS_MAX || !v16) return -1;
    float norm2 = 0.0f;
    for (uint32_t d = 0u; d < FL_MOSAIC_EMBED_DIM; d++) {
        norm2 += v16[d] * v16[d];
    }
    float inv = (norm2 > 1e-8f) ? (1.0f / flm_sqrtf(norm2)) : 0.0f;
    for (uint32_t d = 0u; d < FL_MOSAIC_EMBED_DIM; d++) {
        idx->vec[slot][d] = v16[d] * inv;
    }
    if (slot + 1u > idx->count) {
        idx->count = (uint16_t)(slot + 1u);
    }
    idx->npu_ready = 1u;
    return 0;
}

static inline int fl_mosaic_embed_nearest(const fl_mosaic_embed_index_t *idx, const float *query16)
{
    if (!idx || !idx->npu_ready || idx->count == 0u || !query16) return -1;
    float qn = 0.0f;
    for (uint32_t d = 0u; d < FL_MOSAIC_EMBED_DIM; d++) {
        qn += query16[d] * query16[d];
    }
    if (qn < 1e-8f) return -1;
    float inv_q = 1.0f / flm_sqrtf(qn);
    int best = 0;
    float best_dot = -2.0f;
    for (uint32_t i = 0u; i < idx->count; i++) {
        float dot = 0.0f;
        for (uint32_t d = 0u; d < FL_MOSAIC_EMBED_DIM; d++) {
            dot += idx->vec[i][d] * query16[d] * inv_q;
        }
        if (dot > best_dot) {
            best_dot = dot;
            best = (int)i;
        }
    }
    return best;
}

static inline int fl_mosaic_embed_topk(const fl_mosaic_embed_index_t *idx,
                                       const float *query16, uint32_t k_max, int *out_idx)
{
    if (!idx || !idx->npu_ready || idx->count == 0u || !query16 || !out_idx || k_max == 0u) {
        return 0;
    }
    if (k_max > 6u) k_max = 6u;
    float qn = 0.0f;
    for (uint32_t d = 0u; d < FL_MOSAIC_EMBED_DIM; d++) {
        qn += query16[d] * query16[d];
    }
    if (qn < 1e-8f) return 0;
    float inv_q = 1.0f / flm_sqrtf(qn);
    float best_dot[6] = { -2.0f, -2.0f, -2.0f, -2.0f, -2.0f, -2.0f };
    int   best_id[6]  = { -1, -1, -1, -1, -1, -1 };
    int found = 0;
    for (uint32_t i = 0u; i < idx->count; i++) {
        float dot = 0.0f;
        for (uint32_t d = 0u; d < FL_MOSAIC_EMBED_DIM; d++) {
            dot += idx->vec[i][d] * query16[d] * inv_q;
        }
        if (dot > best_dot[k_max - 1u]) {
            uint32_t ins = k_max - 1u;
            while (ins > 0u && dot > best_dot[ins - 1u]) {
                best_dot[ins] = best_dot[ins - 1u];
                best_id[ins] = best_id[ins - 1u];
                ins--;
            }
            best_dot[ins] = dot;
            best_id[ins] = (int)i;
            if ((uint32_t)found < k_max) found++;
        }
    }
    for (int k = 0; k < found; k++) {
        out_idx[k] = best_id[k];
    }
    return found;
}

#ifdef __cplusplus
}
#endif

#endif /* FL_ORIG_MOSAIC_EMBED_KERNEL_H */
