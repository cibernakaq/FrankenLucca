/* SPDX-License-Identifier: MPL-2.0 OR GPL-3.0-only */
/* FL-Provenance: ORIGINAL_SOLO_AUTHORED */
/* Pure C11 Frontier Generative Sequencer Algorithms (MAP-Elites 6x6, Kuramoto Chimera,
 * Izhikevich SNN, Hilbert Curve Tonnetz, Concurrent 12-Place Petri Net).
 * Zero globals, zero heap, zero Felucca core dependency. */
#ifndef FL_ORIG_SEQ_GEN_FRONTIER_KERNEL_H
#define FL_ORIG_SEQ_GEN_FRONTIER_KERNEL_H

#include "seq_gen_acad_kernel.h"

#ifdef __cplusplus
extern "C" {
#endif

#define FL_ME_BINS 6u

typedef struct {
    uint8_t valid;
    int16_t fitness;
    uint8_t hit[16];
    uint8_t deg[16];
} fl_me_cell_t;

static inline uint32_t fl_sgfr_rng(uint32_t *s)
{
    uint32_t x = *s ? *s : 0xA3C59AC3u;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *s = x;
    return x;
}

static inline int16_t fl_me_eval_fitness(const uint8_t hit[16], const uint8_t deg[16])
{
    int16_t fit = 0;
    int32_t prev = -1;
    for (uint32_t i = 0u; i < 16u; i++) {
        if (!hit[i]) continue;
        if ((i & 3u) == 0u) fit += 8;
        if (deg[i] == 0u || deg[i] == 4u) fit += 6;
        if (prev >= 0) {
            int32_t iv = (int32_t)deg[i] - prev;
            if (iv < 0) iv = -iv;
            if (iv >= 1 && iv <= 2) fit += 9;
            else if (iv >= 5) fit -= 4;
        }
        prev = (int32_t)deg[i];
    }
    return fit;
}

static inline void fl_me_populate(fl_me_cell_t archive[FL_ME_BINS][FL_ME_BINS], uint32_t iters, uint32_t seed)
{
    uint32_t rng = 0x517CC1B7u ^ (seed * 2654435761u);
    memset(archive, 0, sizeof(fl_me_cell_t) * FL_ME_BINS * FL_ME_BINS);
    for (uint32_t it = 0u; it < iters; it++) {
        uint8_t hit[16], deg[16];
        uint32_t rx = fl_sgfr_rng(&rng) % FL_ME_BINS;
        uint32_t ry = fl_sgfr_rng(&rng) % FL_ME_BINS;
        if (archive[rx][ry].valid && (fl_sgfr_rng(&rng) % 100u) < 60u) {
            memcpy(hit, archive[rx][ry].hit, 16u);
            memcpy(deg, archive[rx][ry].deg, 16u);
            uint32_t k = 1u + (fl_sgfr_rng(&rng) % 4u);
            for (uint32_t m = 0u; m < k; m++) {
                uint32_t p = fl_sgfr_rng(&rng) & 15u;
                hit[p] ^= 1u;
                deg[p] = (uint8_t)((deg[p] + (fl_sgfr_rng(&rng) % 3u) + 6u) % 7u);
            }
        } else {
            uint32_t dens = 15u + (fl_sgfr_rng(&rng) % 75u);
            for (uint32_t p = 0u; p < 16u; p++) {
                hit[p] = (fl_sgfr_rng(&rng) % 100u) < dens ? 1u : 0u;
                deg[p] = (uint8_t)(fl_sgfr_rng(&rng) % 7u);
            }
        }
        uint32_t nhits = 0u;
        for (uint32_t p = 0u; p < 16u; p++) nhits += hit[p];
        uint32_t dbin = (nhits * (FL_ME_BINS - 1u)) / 16u;
        uint32_t sc = fl_witek_score(hit);
        uint32_t sbin = (sc >= 15u) ? (FL_ME_BINS - 1u) : ((sc * (FL_ME_BINS - 1u)) / 15u);
        int16_t fit = fl_me_eval_fitness(hit, deg);
        if (!archive[dbin][sbin].valid || fit > archive[dbin][sbin].fitness) {
            archive[dbin][sbin].valid = 1u;
            archive[dbin][sbin].fitness = fit;
            memcpy(archive[dbin][sbin].hit, hit, 16u);
            memcpy(archive[dbin][sbin].deg, deg, 16u);
        }
    }
}

static inline const fl_me_cell_t *fl_me_pick_nearest(const fl_me_cell_t archive[FL_ME_BINS][FL_ME_BINS],
                                                     uint32_t bx, uint32_t by)
{
    bx %= FL_ME_BINS;
    by %= FL_ME_BINS;
    const fl_me_cell_t *pick = &archive[bx][by];
    if (!pick->valid) {
        int32_t best_d = 999;
        for (uint32_t x = 0u; x < FL_ME_BINS; x++) {
            for (uint32_t y = 0u; y < FL_ME_BINS; y++) {
                if (!archive[x][y].valid) continue;
                int32_t dx = (int32_t)x - (int32_t)bx;
                int32_t dy = (int32_t)y - (int32_t)by;
                if (dx < 0) dx = -dx;
                if (dy < 0) dy = -dy;
                if (dx + dy < best_d) {
                    best_d = dx + dy;
                    pick = &archive[x][y];
                }
            }
        }
    }
    return pick;
}

static inline uint32_t fl_kuramoto_chimera_step(float ph[8], float coup)
{
    const float alpha = 1.45f;
    float dph[8];
    for (uint32_t k = 0u; k < 8u; k++) {
        float sum = 0.0f;
        for (uint32_t j = 0u; j < 8u; j++) {
            float dist = FLM_TAU * (float)j / 8.0f;
            float g = 1.0f + 0.99f * flm_cosf(dist);
            sum += g * flm_sinf(ph[(k + j) & 7u] - ph[k] - alpha);
        }
        dph[k] = 0.25f + (coup / 8.0f) * sum;
    }
    uint32_t hits = 0u;
    for (uint32_t k = 0u; k < 8u; k++) {
        float prev = ph[k];
        ph[k] += dph[k];
        if (flm_floorf(prev / FLM_TAU) != flm_floorf(ph[k] / FLM_TAU)) {
            hits |= (1u << k);
        }
    }
    return hits;
}

static inline int fl_izhikevich_step(float *v, float *u, uint32_t preset, float I_dc, uint32_t *rng)
{
    static const float A[3] = { 0.02f, 0.02f, 0.02f };
    static const float B[3] = { 0.20f, 0.20f, 0.20f };
    static const float C[3] = { -65.0f, -50.0f, -55.0f };
    static const float D[3] = { 8.0f, 2.0f, 4.0f };
    uint32_t pr = preset % 3u;
    int spiked = 0;
    for (uint32_t sub = 0u; sub < 8u; sub++) {
        float I = I_dc + ((float)(fl_sgfr_rng(rng) & 31u) - 15.0f) * 0.15f;
        *v += 0.5f * (0.04f * (*v) * (*v) + 5.0f * (*v) + 140.0f - *u + I);
        *u += 0.5f * (A[pr] * (B[pr] * (*v) - *u));
        if (*v >= 30.0f) {
            *v = C[pr];
            *u += D[pr];
            spiked = 1;
        }
        if (!(*v >= -120.0f && *v <= 120.0f)) {
            *v = -65.0f;
            *u = B[pr] * (*v);
        }
    }
    return spiked;
}

static inline void fl_hilbert_d2xy(uint32_t n, uint32_t d, uint32_t *x, uint32_t *y)
{
    uint32_t rx, ry, t = d;
    *x = 0u;
    *y = 0u;
    for (uint32_t s = 1u; s < n; s <<= 1) {
        rx = 1u & (t >> 1);
        ry = 1u & (t ^ rx);
        if (ry == 0u) {
            if (rx == 1u) {
                *x = s - 1u - *x;
                *y = s - 1u - *y;
            }
            uint32_t tmp = *x;
            *x = *y;
            *y = tmp;
        }
        *x += s * rx;
        *y += s * ry;
        t >>= 2;
    }
}

static inline uint8_t fl_petri_net_step(uint8_t mark[12], uint32_t stride, uint8_t prob_pct, uint32_t *rng)
{
    uint8_t fired_mask = 0u;
    uint8_t next_mark[12];
    memcpy(next_mark, mark, 12u);
    for (uint32_t p = 0u; p < 12u; p++) {
        if (!mark[p]) continue;
        if ((fl_sgfr_rng(rng) % 100u) >= prob_pct) continue;
        next_mark[p]--;
        uint32_t dst = (p + stride + ((fl_sgfr_rng(rng) & 1u) ? 1u : 0u)) % 12u;
        next_mark[dst]++;
        fired_mask |= (uint8_t)(1u << (dst & 7u));
    }
    memcpy(mark, next_mark, 12u);
    return fired_mask;
}

#ifdef __cplusplus
}
#endif

#endif /* FL_ORIG_SEQ_GEN_FRONTIER_KERNEL_H */
