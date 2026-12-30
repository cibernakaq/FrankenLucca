/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * #69 ATTRACTOR (ENG_ATTRACTOR, ENGI_ATTRACTOR = 69u) — thin Felucca adapter
 * delegating pure C11 chaotic ODE & cellular automata synthesis to
 * firmware/src/fl_orig/kernels/attractor_kernel.h. */
#ifndef UNLEASHED_ENG_ATTRACTOR_C
#define UNLEASHED_ENG_ATTRACTOR_C

#include "../dsp_float.h"
#include "../ul_vapro_wdf.h"
#include "../ul_dsp_compat.h"
#include "ul_attractor_vis.h"
#include "../../fl_orig/kernels/attractor_kernel.h"

#define ATTRACTOR_POLY 16u

_Static_assert((int)FL_ATT_LORENZ  == (int)ATT_LORENZ,  "ATTRACTOR enum mismatch");
_Static_assert((int)FL_ATT_CHUA    == (int)ATT_CHUA,    "ATTRACTOR enum mismatch");
_Static_assert((int)FL_ATT_ROSSLER == (int)ATT_ROSSLER, "ATTRACTOR enum mismatch");
_Static_assert((int)FL_ATT_HALVOR  == (int)ATT_HALVOR,  "ATTRACTOR enum mismatch");
_Static_assert((int)FL_ATT_CA_R110 == (int)ATT_CA_R110, "ATTRACTOR enum mismatch");
_Static_assert((int)FL_ATT_GRAY_RD == (int)ATT_GRAY_RD, "ATTRACTOR enum mismatch");
_Static_assert((int)FL_ATT_SYS_N   == (int)ATT_SYS_N,   "ATTRACTOR enum mismatch");

typedef fl_attractor_vst_t attractor_vst_t;

typedef struct {
    attractor_vst_t v[ATTRACTOR_POLY];
} attractor_mem_t;

#ifdef ENG_MEM_FITS
ENG_MEM_FITS("ATTRACTOR", sizeof(attractor_mem_t));
#else
_Static_assert(sizeof(attractor_mem_t) <= 34816u, "ATTRACTOR state over ENG_MEM_PART");
#endif

/* v5.25 ATTRACTOR CHAOS MOD per-track configuration (6 sonic destinations + master depth/rate). */
typedef fl_attractor_mod_cfg_t ul_attr_mod_cfg_t;

static ul_attr_mod_cfg_t ul_attr_mod_cfg[NTRK];
static uint8_t ul_attr_mod_inited;

static void ul_attr_mod_ensure_init(void)
{
    uint32_t k;
    if (ul_attr_mod_inited) return;
    for (k = 0u; k < NTRK; k++)
        fl_att_mod_cfg_default(&ul_attr_mod_cfg[k]);
    ul_attr_mod_inited = 1u;
}

static void attractor_note_on(track_t *t, voice_t *v)
{
    uint32_t p = (uint32_t)(t - trk) % NPART;
    uint32_t vi = (uint32_t)(v - t->v);
    attractor_mem_t *am = (attractor_mem_t *)ENG_MEM(p);
    attractor_vst_t *vs;
    uint32_t sys, rng_seed;
    float chaos01, couple01, bifurc01, damp01, sync01;

    if (vi >= ATTRACTOR_POLY)
        return;
    vs = &am->v[vi];

    rng_seed = (v->age * 2654435761u) ^ ((p + 1u) * 0x9E3779B9u) ^ ((vi + 1u) * 0x85EBCA6Bu) ^ 0x41545431u;
    sys      = (uint32_t)clamp((int32_t)t->p[P_E0], 0, ATT_SYS_N - 1);
    chaos01  = (float)clamp((int32_t)t->p[P_E1], 0, 127) * (1.0f / 127.0f);
    couple01 = (float)clamp((int32_t)t->p[P_E2], 0, 127) * (1.0f / 127.0f);
    bifurc01 = (float)clamp((int32_t)t->p[P_E3], 0, 127) * (1.0f / 127.0f);
    damp01   = (float)clamp((int32_t)t->p[P_E4], 0, 127) * (1.0f / 127.0f);
    sync01   = (float)clamp((int32_t)t->p[P_E5], 0, 127) * (1.0f / 127.0f);

    ul_attr_mod_ensure_init();
    fl_attractor_note_on(vs, vi, rng_seed, sys, chaos01, couple01, bifurc01, damp01, sync01);

    if (vi == 0u) {
        ul_attractor_vis_t *av = &ul_attractor_vis[p % UL_VIS_NTRK];
        av->system = (uint8_t)sys;
        av->bifurc = bifurc01;
        av->ca_row = vs->ca_state;
        av->active = 1u;
    }
}

static void attractor_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    uint32_t ti = (uint32_t)(t - trk) % NPART;
    uint32_t vi = (uint32_t)(v - t->v);
    attractor_mem_t *am = (attractor_mem_t *)ENG_MEM(ti);
    attractor_vst_t *vs;
    const int16_t *p = t->p;
    int32_t *vside = ul_voice_side_ptr();
    float mid_blk[CTL], side_blk[CTL];
    fl_attractor_vis_out_t vout;
    uint32_t i, sys, base_inc;
    float tgt_chaos, tgt_couple, tgt_bifurc, cut_mod, tgt_damp, sync01, spread01, drive01, mw01;
    float fine_mul, dt_base;
    int has_stereo;

    if (vi >= ATTRACTOR_POLY || n == 0u || n > CTL)
        return;
    vs = &am->v[vi];
    if (!vs->inited)
        attractor_note_on(t, v);

    ul_attr_mod_ensure_init();

    sys        = (uint32_t)clamp((int32_t)p[P_E0], 0, ATT_SYS_N - 1);
    tgt_chaos  = fl_att_clampf(((float)p[P_E1] + (m ? (float)(m->shape - (64 << 8)) * (0.45f / 256.0f) : 0.0f)) * (1.0f / 127.0f), 0.0f, 1.0f);
    tgt_couple = (float)clamp((int32_t)p[P_E2], 0, 127) * (1.0f / 127.0f);
    tgt_bifurc = (float)clamp((int32_t)p[P_E3], 0, 127) * (1.0f / 127.0f);
    cut_mod    = m ? ((float)(m->cutoff - (64 << 8)) * (0.45f / 256.0f) * (1.0f / 127.0f)) : 0.0f;
    tgt_damp   = fl_att_clampf((float)clamp((int32_t)p[P_E4], 0, 127) * (1.0f / 127.0f) - cut_mod * 0.65f, 0.0f, 1.0f);
    sync01     = (float)clamp((int32_t)p[P_E5], 0, 127) * (1.0f / 127.0f);
    spread01   = (float)clamp((int32_t)p[P_E6], 0, 127) * (1.0f / 127.0f);
    drive01    = (float)clamp((int32_t)p[P_E7], 0, 127) * (1.0f / 127.0f);
    mw01       = (float)t->mw * (1.0f / 127.0f);

    base_inc = (m && m->inc) ? m->inc : 1u;
    fine_mul = m ? (1.0f + (float)m->fine * (1.0f / 4096.0f)) : 1.0f;
    dt_base  = fl_att_clampf((float)base_inc * (1.0f / 4294967296.0f) * fine_mul, 1e-5f, 0.25f);
    has_stereo = (spread01 > 0.01f);

    fl_attractor_render(vs, (float)FS, dt_base, sys,
                        tgt_chaos, tgt_couple, tgt_bifurc, tgt_damp,
                        sync01, spread01, drive01, mw01,
                        &ul_attr_mod_cfg[(uint32_t)(t - trk) % NTRK],
                        vi, mid_blk, has_stereo ? side_blk : 0, n, &vout);

    for (i = 0u; i < n; i++) {
        out[i] += voice_amp((int32_t)(mid_blk[i] * 38000.0f), m, i);
        if (has_stereo)
            vside[i] = voice_amp((int32_t)(side_blk[i] * 38000.0f), m, i);
    }

    if (has_stereo)
        ul_voice_side_commit();

    /* Update live 240px visualizer telemetry from first active voice */
    {
        uint32_t first_vi = 0u;
        while (first_vi < ATTRACTOR_POLY && !t->v[first_vi].active)
            first_vi++;
        if (vi == first_vi || (first_vi >= ATTRACTOR_POLY && vi == 0u)) {
            ul_attractor_vis_t *av = &ul_attractor_vis[ti % UL_VIS_NTRK];
            uint32_t k;
            uint8_t h = (uint8_t)((av->head + 1u) & (UL_ATTRACTOR_ORBIT_N - 1u));
            av->ox[h] = vout.ox;
            av->oy[h] = vout.oy;
            av->head = h;
            av->system = vout.sys;
            av->bifurc = vout.bifurc;
            av->active = 1u;

            if (vout.sys == ATT_CA_R110) {
                av->ca_row = vout.ca_state;
                if (vout.ca_pushed || av->ca_hist[UL_ATTRACTOR_CA_ROWS - 1u] != vout.ca_state) {
                    for (k = 0u; k + 1u < UL_ATTRACTOR_CA_ROWS; k++)
                        av->ca_hist[k] = av->ca_hist[k + 1u];
                    av->ca_hist[UL_ATTRACTOR_CA_ROWS - 1u] = vout.ca_state;
                }
            } else if (vout.sys == ATT_GRAY_RD) {
                for (k = 0u; k < 16u; k++)
                    av->rd_u[k] = vout.rd_u[k];
                av->ca_row = vout.rd_mask;
            }
        }
    }
}

/* 24 Diverse Musical Factory Presets (ZERO "INIT"):
 * {SYSTEM, CHAOS, COUPLE, BIFURC, DAMP, SYNC, SPREAD, DRIVE}, {A,D,S,R}, fenv, mono, FX, PAT */
static const preset_t ATTRACTOR_PRESETS[N_ATTRACTOR_PRESETS] = {
    { "WARM LORENZ",   { ATT_LORENZ,   74,  58,  48,  40,  28,  68,  34 }, {  2, 88, 112, 46 }, 22, 0, FX(2, 28, 26, 62), PAT(4)  },
    { "CHUA CIRCUIT",  { ATT_CHUA,     68,  62,  72,  36,  34,  48,  52 }, {  0, 76, 108, 28 }, 30, 1, FX(6, 14, 18, 24), PAT(2)  },
    { "HALVORSEN PAD", { ATT_HALVOR,   76,  74,  54,  48,  20,  94,  24 }, { 34, 96, 118, 82 }, 14, 0, FX(0, 44, 38, 78), PAT(5)  },
    { "RULE110 CHIP",  { ATT_CA_R110,  42,  96,  36,  22,  46,  56,  38 }, {  0, 74,  96, 30 }, 24, 0, FX(4, 18, 32, 42), PAT(13) },
    { "REACTION BELL", { ATT_GRAY_RD,  68,  72,  58,  18,  38,  80,  24 }, {  0, 94,  72, 78 }, 16, 0, FX(0, 32, 42, 76), PAT(7)  },
    { "SUB ATTRACTOR", { ATT_ROSSLER,  52,  44,  34,  74,  52,  32,  56 }, {  0, 72, 114, 26 }, 28, 1, FX(8,  8,  0, 16), PAT(2)  },
    { "BUTTERFLY LEAD",  { ATT_LORENZ,   86,  66,  64,  28,  32,  58,  44 }, {  2, 82, 106, 40 }, 26, 1, FX(4, 24, 28, 48), PAT(1)  },
    { "DOUBLE SCROLL", { ATT_CHUA,     80,  68,  56,  34,  24,  74,  48 }, {  4, 84, 110, 48 }, 24, 0, FX(4, 30, 26, 54), PAT(6)  },

    { "ROSSLER SPIRAL",{ ATT_ROSSLER,  78,  58,  68,  34,  26,  82,  28 }, { 16, 90, 114, 66 }, 18, 0, FX(0, 36, 34, 70), PAT(5)  },
    { "CYCLIC ORBIT",  { ATT_HALVOR,   82,  54,  74,  30,  28,  72,  42 }, {  4, 86, 104, 52 }, 22, 0, FX(2, 28, 30, 58), PAT(3)  },
    { "RULE30 MATRIX", { ATT_CA_R110,  90,  88,  54,  30,  36,  74,  44 }, {  0, 78,  92, 34 }, 26, 0, FX(4, 22, 36, 48), PAT(12) },
    { "MORPHOGENESIS", { ATT_GRAY_RD,  84,  80,  46,  32,  24,  88,  26 }, { 26, 94, 118, 76 }, 14, 0, FX(0, 42, 36, 74), PAT(5)  },
    { "ATTRACTOR BASS",  { ATT_CHUA,     60,  52,  76,  62,  54,  34,  62 }, {  0, 74, 104, 24 }, 32, 1, FX(8, 12, 14, 22), PAT(1)  },
    { "STRANGE DRIFT", { ATT_LORENZ,   94,  78,  72,  42,  16,  92,  36 }, { 28, 94, 120, 80 }, 14, 0, FX(0, 44, 40, 80), PAT(5)  },
    { "SPIRAL PLUCK",  { ATT_ROSSLER,  66,  68,  62,  24,  40,  62,  38 }, {  0, 90,  76, 56 }, 22, 0, FX(0, 24, 34, 62), PAT(3)  },
    { "TREFOIL BRASS", { ATT_HALVOR,   64,  64,  66,  40,  38,  56,  48 }, {  6, 86, 112, 44 }, 24, 0, FX(4, 22, 22, 46), PAT(4)  },

    { "GLIDER CHORD",  { ATT_CA_R110,  38,  72,  30,  38,  48,  78,  24 }, { 10, 88, 112, 58 }, 16, 0, FX(0, 34, 30, 64), PAT(5)  },
    { "TURING CHOIR",  { ATT_GRAY_RD,  74,  86,  68,  44,  30,  94,  22 }, { 32, 96, 120, 82 }, 12, 0, FX(0, 46, 38, 82), PAT(5)  },
    { "BIFURCATION ACID",   { ATT_LORENZ,   90,  50,  96,  32,  34,  44,  66 }, {  0, 74,  90, 28 }, 34, 1, FX(8, 14, 24, 34), PAT(1)  },
    { "DIODE FOLD",    { ATT_CHUA,     76,  66,  92,  28,  36,  68,  58 }, {  2, 80, 102, 38 }, 28, 0, FX(6, 20, 28, 44), PAT(6)  },
    { "FOLDED FLUTE",  { ATT_ROSSLER,  54,  62,  54,  48,  44,  54,  20 }, { 14, 90, 114, 60 }, 16, 0, FX(0, 26, 32, 66), PAT(4)  },
    { "CHAOS ORGAN",   { ATT_HALVOR,   58,  68,  80,  34,  42,  76,  34 }, {  2, 86, 116, 42 }, 18, 0, FX(0, 34, 22, 52), PAT(6)  },
    { "BIT CELLULAR",  { ATT_CA_R110,  76, 108,  68,  26,  34,  66,  52 }, {  0, 72,  86, 32 }, 26, 1, FX(6, 18, 30, 38), PAT(13) },
    { "MITOSIS KEYS",  { ATT_GRAY_RD,  60,  66,  52,  28,  42,  74,  26 }, {  0, 84,  76, 60 }, 20, 0, FX(0, 28, 36, 68), PAT(7)  },
    /* 24..25 (+2): Cosmic Horror / Eldritch Monster Presets */
    { "COSMIC:CHAOS NUCLEUS", { ATT_LORENZ,  98,  82,  88,  58,  14, 110,  52 }, { 42, 98, 122, 92 }, 18, 0, FX(4, 42, 44, 82), PAT(13) },
    { "COSMIC:BAKUNAWA",      { ATT_GRAY_RD, 92,  94,  82,  68,  18, 104,  48 }, { 46, 98, 124, 94 }, 16, 1, FX(6, 36, 42, 80), PAT(5)  },
};

static const engine_t ENG_ATTRACTOR = {
    .name       = "ATTRACTOR",
    .page_title = { "ATTRCT", "CHAOS" },
    .edit = {
        { "SYSTEM", F_ENUM, 0, ATT_SYS_N - 1,  0, N_ATTRACTOR_SYSTEM, 0 },
        { "CHAOS",  F_PCT,  0, 127,           62, 0,                  0 },
        { "COUPLE", F_PCT,  0, 127,           48, 0,                  0 },
        { "BIFURC", F_PCT,  0, 127,           52, 0,                  0 },
        { "DAMP",   F_PCT,  0, 127,           38, 0,                  0 },
        { "SYNC",   F_PCT,  0, 127,           78, 0,                  0 },
        { "SPREAD", F_PCT,  0, 127,           54, 0,                  0 },
        { "DRIVE",  F_PCT,  0, 127,           34, 0,                  0 },
    },
    .presets  = ATTRACTOR_PRESETS,
    .npresets = NELEM(ATTRACTOR_PRESETS),
    .knob     = { P_E1, P_E2, P_E3, P_E4 },
    .poly     = ATTRACTOR_POLY,
    .mem      = (uint16_t)sizeof(attractor_mem_t),
    .keep     = 0u,
    .note_on  = attractor_note_on,
    .render   = attractor_render,
};

#endif /* UNLEASHED_ENG_ATTRACTOR_C */
