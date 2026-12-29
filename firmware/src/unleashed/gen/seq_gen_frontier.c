/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 FrankenLucca Unleashed Contributors
 *
 * v5.55 GEN LAB Frontier Expansion — Block 4B (Engines 27..30, zero heap, pure C11):
 *   27: SGEN_MAP_ELITES     — Mouret & Clune (2015) 6x6 Quality-Diversity Archive
 *   28: SGEN_CHIMERA_SPIKE  — Abrams & Strogatz (2004) Kuramoto Chimera & Izhikevich (2003) SNN
 *   29: SGEN_HILBERT_TONNETZ— Hilbert space-filling curve d2xy(order, d) on 2D Tonnetz/Timbre
 *   30: SGEN_PETRI_NET      — Haus & Sametti (1991, ScoreSynth) concurrent 12-place Petri Net
 */
#ifndef UNLEASHED_SEQ_GEN_FRONTIER_C
#define UNLEASHED_SEQ_GEN_FRONTIER_C

#include <math.h>
#include <stdint.h>
#include <string.h>

#define SGEN_ME_BINS 6u

typedef struct {
    uint8_t  me_dens_bin, me_sync_bin, me_iters, me_mut, me_seed;
    uint8_t  cs_mode, cs_preset, cs_drive, cs_coup, cs_seed;
    uint8_t  hb_order, hb_vel_map, hb_cut_map, hb_oct, hb_seed;
    uint8_t  pn_topo, pn_tokens, pn_prob, pn_oct, pn_seed;
    uint8_t  inited;
} sgen_fr_cfg_t;

static sgen_fr_cfg_t sgen_fr;

typedef struct {
    uint8_t  valid;
    int16_t  fitness;
    uint8_t  hit[16];
    uint8_t  deg[16];
} sgen_me_cell_t;

static sgen_me_cell_t sgen_me_archive[SGEN_ME_BINS][SGEN_ME_BINS] __attribute__((section(".pool")));

static inline uint32_t sgen_fr_rng(uint32_t *s)
{
    uint32_t x = *s ? *s : 0xA3C59AC3u;
    x ^= x << 13; x ^= x >> 17; x ^= x << 5;
    *s = x;
    return x;
}

static inline void sgen_fr_ensure_defaults(void)
{
    if (sgen_fr.inited) return;
    memset(&sgen_fr, 0, sizeof(sgen_fr));
    sgen_fr.me_dens_bin = 3u; sgen_fr.me_sync_bin = 3u; sgen_fr.me_iters = 64u; sgen_fr.me_mut = 25u; sgen_fr.me_seed = 41u;
    sgen_fr.cs_mode = 0u; sgen_fr.cs_preset = 0u; sgen_fr.cs_drive = 55u; sgen_fr.cs_coup = 60u; sgen_fr.cs_seed = 43u;
    sgen_fr.hb_order = 3u; sgen_fr.hb_vel_map = 75u; sgen_fr.hb_cut_map = 60u; sgen_fr.hb_oct = 2u; sgen_fr.hb_seed = 47u;
    sgen_fr.pn_topo = 0u; sgen_fr.pn_tokens = 3u; sgen_fr.pn_prob = 70u; sgen_fr.pn_oct = 2u; sgen_fr.pn_seed = 53u;
    sgen_fr.inited = 1u;
}

/* ============================================================================
 * 27. MAP-ELITES QUALITY-DIVERSITY ARCHIVE — Mouret & Clune (2015)
 * ============================================================================ */
static int16_t sgen_me_eval_fitness(const uint8_t hit[16], const uint8_t deg[16])
{
    int16_t fit = 0;
    int32_t prev = -1;
    for (uint32_t i = 0u; i < 16u; i++) {
        if (!hit[i]) continue;
        if ((i & 3u) == 0u) fit += 8; /* Metric anchor bonus */
        if (deg[i] == 0u || deg[i] == 4u) fit += 6; /* Tonic/dominant fit */
        if (prev >= 0) {
            int32_t iv = (int32_t)deg[i] - prev;
            if (iv < 0) iv = -iv;
            if (iv >= 1 && iv <= 2) fit += 9; /* Smooth stepwise motion */
            else if (iv >= 5) fit -= 4;
        }
        prev = (int32_t)deg[i];
    }
    return fit;
}

static void sgen_me_populate(uint32_t iters, uint32_t seed)
{
    uint32_t rng = 0x517CC1B7u ^ (seed * 2654435761u);
    memset(sgen_me_archive, 0, sizeof(sgen_me_archive));
    for (uint32_t it = 0u; it < iters; it++) {
        uint8_t hit[16], deg[16];
        /* Pick existing cell to mutate 60% of the time, else fresh candidate */
        uint32_t rx = sgen_fr_rng(&rng) % SGEN_ME_BINS;
        uint32_t ry = sgen_fr_rng(&rng) % SGEN_ME_BINS;
        if (sgen_me_archive[rx][ry].valid && (sgen_fr_rng(&rng) % 100u) < 60u) {
            memcpy(hit, sgen_me_archive[rx][ry].hit, 16u);
            memcpy(deg, sgen_me_archive[rx][ry].deg, 16u);
            uint32_t k = 1u + (sgen_fr_rng(&rng) % 4u);
            for (uint32_t m = 0u; m < k; m++) {
                uint32_t p = sgen_fr_rng(&rng) & 15u;
                hit[p] ^= 1u;
                deg[p] = (uint8_t)((deg[p] + (sgen_fr_rng(&rng) % 3u) + 6u) % 7u);
            }
        } else {
            uint32_t dens = 15u + (sgen_fr_rng(&rng) % 75u);
            for (uint32_t p = 0u; p < 16u; p++) {
                hit[p] = (sgen_fr_rng(&rng) % 100u) < dens ? 1u : 0u;
                deg[p] = (uint8_t)(sgen_fr_rng(&rng) % 7u);
            }
        }
        uint32_t nhits = 0u;
        for (uint32_t p = 0u; p < 16u; p++) nhits += hit[p];
        uint32_t dbin = (nhits * (SGEN_ME_BINS - 1u)) / 16u;
        uint32_t sc = sgen_witek_score(hit);
        uint32_t sbin = sc >= 15u ? (SGEN_ME_BINS - 1u) : ((sc * (SGEN_ME_BINS - 1u)) / 15u);
        int16_t fit = sgen_me_eval_fitness(hit, deg);
        if (!sgen_me_archive[dbin][sbin].valid || fit > sgen_me_archive[dbin][sbin].fitness) {
            sgen_me_archive[dbin][sbin].valid = 1u;
            sgen_me_archive[dbin][sbin].fitness = fit;
            memcpy(sgen_me_archive[dbin][sbin].hit, hit, 16u);
            memcpy(sgen_me_archive[dbin][sbin].deg, deg, 16u);
        }
    }
}

static void sgen_run_map_elites(track_t *t)
{
    uint32_t len = (uint32_t)clamp(t->p[P_SLEN], 1, NSTEP);
    uint32_t iters = (uint32_t)clamp(sgen_fr.me_iters, 16, 127) * 2u;
    sgen_me_populate(iters, sgen_fr.me_seed);

    uint32_t bx = sgen_fr.me_dens_bin % SGEN_ME_BINS;
    uint32_t by = sgen_fr.me_sync_bin % SGEN_ME_BINS;
    /* Find nearest populated elite cell if exact bin empty */
    const sgen_me_cell_t *pick = &sgen_me_archive[bx][by];
    if (!pick->valid) {
        int32_t best_d = 999;
        for (uint32_t x = 0u; x < SGEN_ME_BINS; x++) {
            for (uint32_t y = 0u; y < SGEN_ME_BINS; y++) {
                if (!sgen_me_archive[x][y].valid) continue;
                int32_t dx = (int32_t)x - (int32_t)bx; if (dx < 0) dx = -dx;
                int32_t dy = (int32_t)y - (int32_t)by; if (dy < 0) dy = -dy;
                if (dx + dy < best_d) { best_d = dx + dy; pick = &sgen_me_archive[x][y]; }
            }
        }
    }
    int is_drum = drum_track(t);
    for (uint32_t i = 0u; i < len; i++) {
        step_t *s = &t->step[i];
        uint32_t p = i & 15u;
        memset(s, 0, sizeof(*s));
        if (pick->valid && pick->hit[p]) {
            s->time = ST_NOTE;
            if (is_drum) s->hit = (uint8_t)(1u << (pick->deg[p] & 7u));
            else { s->n = 1u; s->note[0] = sgen_ac_deg_to_midi(t, pick->deg[p], 3); }
            step_set_vel(s, (p & 3u) == 0u ? 114u : 92u);
        } else {
            s->time = ST_REST;
        }
    }
    sgen_mark_active(t);
}

/* ============================================================================
 * 28. KURAMOTO CHIMERA (2004) & IZHIKEVICH SPIKING NEURAL OSCILLATORS (2003)
 * ============================================================================ */
static void sgen_run_chimera_spike(track_t *t)
{
    uint32_t len = (uint32_t)clamp(t->p[P_SLEN], 1, NSTEP);
    uint32_t rng = 0xB7E15162u ^ ((uint32_t)sgen_fr.cs_seed * 2654435761u);
    int is_drum = drum_track(t);

    if (sgen_fr.cs_mode == 0u) {
        /* Abrams & Strogatz (2004) nonlocal Kuramoto Chimera (8 oscillators, alpha = 1.45) */
        float ph[8];
        for (uint32_t k = 0u; k < 8u; k++) ph[k] = ((float)(sgen_fr_rng(&rng) & 0xFFu) / 256.0f) * 6.2831853f;
        float coup = 0.05f + (float)sgen_fr.cs_coup * 0.008f;
        float alpha = 1.45f;
        for (uint32_t i = 0u; i < len; i++) {
            float dph[8];
            for (uint32_t k = 0u; k < 8u; k++) {
                float sum = 0.0f;
                for (uint32_t j = 0u; j < 8u; j++) {
                    float dist = 6.2831853f * (float)j / 8.0f;
                    float g = 1.0f + 0.99f * cosf(dist); /* Nonlocal cosine kernel */
                    sum += g * sinf(ph[(k + j) & 7u] - ph[k] - alpha);
                }
                dph[k] = 0.25f + (coup / 8.0f) * sum;
            }
            uint32_t hits = 0u;
            uint8_t notes[4], nc = 0u;
            for (uint32_t k = 0u; k < 8u; k++) {
                float prev = ph[k];
                ph[k] += dph[k];
                if (floorf(prev / 6.2831853f) != floorf(ph[k] / 6.2831853f)) {
                    hits |= (1u << k);
                    if (nc < 4u) notes[nc++] = sgen_ac_deg_to_midi(t, (int32_t)k, 3);
                }
            }
            step_t *s = &t->step[i];
            memset(s, 0, sizeof(*s));
            if (hits) {
                s->time = ST_NOTE;
                if (is_drum) s->hit = (uint8_t)(hits & 0xFFu);
                else { s->n = nc; for (uint32_t c = 0u; c < nc; c++) s->note[c] = notes[c]; }
                step_set_vel(s, (uint8_t)clamp(82 + (int32_t)nc * 12, 60, 127));
            } else {
                s->time = ST_REST;
            }
        }
    } else {
        /* Izhikevich (2003) Spiking Neurons: Regular / Chattering / Bursting */
        static const float A[3] = { 0.02f, 0.02f, 0.02f };
        static const float B[3] = { 0.20f, 0.20f, 0.20f };
        static const float C[3] = { -65.0f, -50.0f, -55.0f };
        static const float D[3] = { 8.0f, 2.0f, 4.0f };
        uint32_t pr = sgen_fr.cs_preset % 3u;
        float v = -65.0f, u = B[pr] * v;
        float I_dc = 4.0f + (float)sgen_fr.cs_drive * 0.14f;
        for (uint32_t i = 0u; i < len; i++) {
            int spiked = 0;
            for (uint32_t sub = 0u; sub < 8u; sub++) {
                float I = I_dc + ((float)(sgen_fr_rng(&rng) & 31u) - 15.0f) * 0.15f;
                v += 0.5f * (0.04f * v * v + 5.0f * v + 140.0f - u + I);
                u += 0.5f * (A[pr] * (B[pr] * v - u));
                if (v >= 30.0f) { v = C[pr]; u += D[pr]; spiked = 1; }
                if (!isfinite(v) || v < -120.0f) { v = -65.0f; u = B[pr] * v; }
            }
            step_t *s = &t->step[i];
            memset(s, 0, sizeof(*s));
            if (spiked) {
                s->time = ST_NOTE;
                if (is_drum) s->hit = (uint8_t)((i & 3u) == 0u ? 1u : 8u);
                else {
                    s->n = 1u;
                    s->note[0] = sgen_ac_deg_to_midi(t, (int32_t)((int32_t)(v + 70.0f) % 14), 3);
                }
                step_set_vel(s, 108u);
                s->flags |= SF_ACCENT;
            } else {
                s->time = ST_REST;
            }
        }
    }
    sgen_mark_active(t);
}

/* ============================================================================
 * 29. HILBERT SPACE-FILLING CURVE ON 2D TONNETZ / VELOCITY
 * ============================================================================ */
static void sgen_hilbert_d2xy(uint32_t n, uint32_t d, uint32_t *x, uint32_t *y)
{
    uint32_t rx, ry, t = d;
    *x = 0u; *y = 0u;
    for (uint32_t s = 1u; s < n; s <<= 1) {
        rx = 1u & (t >> 1);
        ry = 1u & (t ^ rx);
        if (ry == 0u) {
            if (rx == 1u) { *x = s - 1u - *x; *y = s - 1u - *y; }
            uint32_t tmp = *x; *x = *y; *y = tmp;
        }
        *x += s * rx;
        *y += s * ry;
        t >>= 2;
    }
}

static void sgen_run_hilbert_tonnetz(track_t *t)
{
    uint32_t len = (uint32_t)clamp(t->p[P_SLEN], 1, NSTEP);
    uint32_t ord = (sgen_fr.hb_order == 4u) ? 4u : 3u;
    uint32_t grid_n = 1u << ord; /* 8 or 16 */
    uint32_t npts = grid_n * grid_n;
    uint32_t off = sgen_fr.hb_seed % npts;
    int is_drum = drum_track(t);

    for (uint32_t i = 0u; i < len; i++) {
        uint32_t x = 0u, y = 0u;
        sgen_hilbert_d2xy(grid_n, (i + off) % npts, &x, &y);
        step_t *s = &t->step[i];
        memset(s, 0, sizeof(*s));
        /* Tonnetz coordinate (x = fifths, y = thirds) */
        int32_t deg = (int32_t)((x * 4u + y * 2u) % (uint32_t)(7 * clamp(sgen_fr.hb_oct, 1, 3)));
        uint32_t vel = 60u + ((y * 67u * sgen_fr.hb_vel_map) / ((grid_n - 1u) * 100u));
        s->time = ST_NOTE;
        if (is_drum) s->hit = (uint8_t)(1u << (deg & 7));
        else { s->n = 1u; s->note[0] = sgen_ac_deg_to_midi(t, deg, 3); }
        step_set_vel(s, (uint8_t)clamp((int32_t)vel, 32, 127));
    }
    sgen_mark_active(t);
}

/* ============================================================================
 * 30. CONCURRENT PETRI NET SEQUENCER — Haus & Sametti (1991, ScoreSynth)
 * ============================================================================ */
static void sgen_run_petri_net(track_t *t)
{
    uint32_t len = (uint32_t)clamp(t->p[P_SLEN], 1, NSTEP);
    uint32_t rng = 0x6A09E667u ^ ((uint32_t)sgen_fr.pn_seed * 2654435761u);
    uint8_t mark[12];
    memset(mark, 0, sizeof(mark));
    uint32_t ntok = clamp(sgen_fr.pn_tokens, 1, 6);
    for (uint32_t k = 0u; k < ntok; k++) mark[(k * 2u) % 12u] = 1u;
    int is_drum = drum_track(t);

    /* 12 transitions across 6 musical topologies: token moves src -> dst0/dst1 */
    uint32_t stride = 1u + (sgen_fr.pn_topo % 5u);
    for (uint32_t i = 0u; i < len; i++) {
        uint8_t fired_mask = 0u;
        uint8_t next_mark[12];
        memcpy(next_mark, mark, 12u);
        for (uint32_t p = 0u; p < 12u; p++) {
            if (!mark[p]) continue;
            if ((sgen_fr_rng(&rng) % 100u) >= sgen_fr.pn_prob) continue;
            next_mark[p]--;
            uint32_t dst = (p + stride + ((sgen_fr_rng(&rng) & 1u) ? 1u : 0u)) % 12u;
            next_mark[dst]++;
            fired_mask |= (uint8_t)(1u << (dst & 7u));
        }
        memcpy(mark, next_mark, 12u);
        step_t *s = &t->step[i];
        memset(s, 0, sizeof(*s));
        if (fired_mask) {
            s->time = ST_NOTE;
            if (is_drum) s->hit = fired_mask;
            else {
                uint8_t nc = 0u;
                for (uint32_t b = 0u; b < 8u && nc < 4u; b++)
                    if ((fired_mask >> b) & 1u) s->note[nc++] = sgen_ac_deg_to_midi(t, (int32_t)b, 3);
                s->n = nc ? nc : 1u;
            }
            step_set_vel(s, (uint8_t)clamp(86 + (int32_t)(fired_mask & 31u), 48, 127));
        } else {
            s->time = ST_REST;
        }
    }
    sgen_mark_active(t);
}

#endif /* UNLEASHED_SEQ_GEN_FRONTIER_C */
