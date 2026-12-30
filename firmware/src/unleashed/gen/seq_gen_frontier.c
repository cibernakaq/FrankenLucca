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
#include "../../fl_orig/seq/seq_gen_frontier_kernel.h"

#define SGEN_ME_BINS FL_ME_BINS

typedef struct {
    uint8_t  me_dens_bin, me_sync_bin, me_iters, me_mut, me_seed;
    uint8_t  cs_mode, cs_preset, cs_drive, cs_coup, cs_seed;
    uint8_t  hb_order, hb_vel_map, hb_cut_map, hb_oct, hb_seed;
    uint8_t  pn_topo, pn_tokens, pn_prob, pn_oct, pn_seed;
    uint8_t  inited;
} sgen_fr_cfg_t;

static sgen_fr_cfg_t sgen_fr;

typedef fl_me_cell_t sgen_me_cell_t;

static sgen_me_cell_t sgen_me_archive[SGEN_ME_BINS][SGEN_ME_BINS] __attribute__((section(".pool")));

static inline uint32_t sgen_fr_rng(uint32_t *s) { return fl_sgfr_rng(s); }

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
static void sgen_me_populate(uint32_t iters, uint32_t seed)
{
    fl_me_populate(sgen_me_archive, iters, seed);
}

static void sgen_run_map_elites(track_t *t)
{
    uint32_t len = (uint32_t)clamp(t->p[P_SLEN], 1, NSTEP);
    uint32_t iters = (uint32_t)clamp(sgen_fr.me_iters, 16, 127) * 2u;
    sgen_me_populate(iters, sgen_fr.me_seed);
    const sgen_me_cell_t *pick = fl_me_pick_nearest(sgen_me_archive, sgen_fr.me_dens_bin, sgen_fr.me_sync_bin);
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
        float ph[8];
        for (uint32_t k = 0u; k < 8u; k++) ph[k] = ((float)(sgen_fr_rng(&rng) & 0xFFu) / 256.0f) * FLM_TAU;
        float coup = 0.05f + (float)sgen_fr.cs_coup * 0.008f;
        for (uint32_t i = 0u; i < len; i++) {
            uint32_t hits = fl_kuramoto_chimera_step(ph, coup);
            uint8_t notes[4], nc = 0u;
            for (uint32_t k = 0u; k < 8u; k++) {
                if ((hits >> k) & 1u) {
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
        uint32_t pr = sgen_fr.cs_preset % 3u;
        float v = -65.0f, u = 0.20f * v;
        float I_dc = 4.0f + (float)sgen_fr.cs_drive * 0.14f;
        for (uint32_t i = 0u; i < len; i++) {
            int spiked = fl_izhikevich_step(&v, &u, pr, I_dc, &rng);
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
    fl_hilbert_d2xy(n, d, x, y);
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

    uint32_t stride = 1u + (sgen_fr.pn_topo % 5u);
    for (uint32_t i = 0u; i < len; i++) {
        uint8_t fired_mask = fl_petri_net_step(mark, stride, sgen_fr.pn_prob, &rng);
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
