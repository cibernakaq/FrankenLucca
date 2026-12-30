/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * #66 SCANNED (ENG_SCANNED, ENGI_SCANNED = 66u) — Thin Felucca adapter over
 * the pure zero-GPL C11 kernel in firmware/src/fl_orig/kernels/scanned_kernel.h.
 */
#ifndef UNLEASHED_ENG_SCANNED_C
#define UNLEASHED_ENG_SCANNED_C

#include "../ul_dsp_compat.h"
#include "ul_v220_engines.h"
#include "../../fl_orig/kernels/scanned_kernel.h"

#define SCANNED_POLY  16u
#define SCANNED_NODES FL_SCANNED_NODES
#define SCANNED_SUB_N FL_SCANNED_SUB_N

_Static_assert((uint32_t)SCN_TOPO_N == (uint32_t)FL_SCN_TOPO_N, "SCANNED topology count mismatch");

typedef struct {
    fl_scanned_vst_t v[SCANNED_POLY];
    float            idle_pos[SCANNED_NODES];
    float            idle_vel[SCANNED_NODES];
    uint32_t         idle_sub_cnt;
} scanned_mem_t;

#ifdef ENG_MEM_FITS
ENG_MEM_FITS("SCANNED", sizeof(scanned_mem_t));
#else
_Static_assert(sizeof(scanned_mem_t) <= 34816u, "SCANNED state over ENG_MEM_PART");
#endif

static void scanned_note_on(track_t *t, voice_t *v)
{
    uint32_t p = (uint32_t)(t - trk) % NPART;
    uint32_t vi = (uint32_t)(v - t->v);
    scanned_mem_t *sm = (scanned_mem_t *)ENG_MEM(p);
    int16_t params[8];
    uint32_t k, seed;
    fl_scanned_vis_out_t vo;

    if (vi >= SCANNED_POLY)
        return;
    for (k = 0u; k < 8u; k++)
        params[k] = t->p[P_E0 + k];
    seed = (v->age * 2654435761u) ^ ((p + 1u) * 0x9E3779B9u) ^ ((vi + 1u) * 0x85EBCA6Bu) ^ 0x53434E31u;

    if (vi == 0u) {
        memset(&vo, 0, sizeof vo);
        fl_scanned_note_on(&sm->v[vi], params, vi, seed, &vo);
        for (k = 0u; k < SCANNED_NODES; k++)
            ul_scanned_vis[p].node_pos[k] = vo.node_pos[k];
        ul_scanned_vis[p].topo = vo.topo;
        ul_scanned_vis[p].active = vo.active;
    } else {
        fl_scanned_note_on(&sm->v[vi], params, vi, seed, 0);
    }
}

static void scanned_block(track_t *t)
{
    uint32_t ti = (uint32_t)(t - trk) % NPART;
    scanned_mem_t *sm = (scanned_mem_t *)ENG_MEM(ti);
    ul_scanned_vis_t *sv = &ul_scanned_vis[ti];
    uint32_t topo = (uint32_t)clamp(t->p[P_E0], 0, SCN_TOPO_N - 1);
    uint32_t i, any_active = 0u;
    int16_t params[8];

    for (i = 0u; i < 8u; i++)
        params[i] = t->p[P_E0 + i];

    for (i = 0u; i < SCANNED_POLY && i < NVOICE; i++) {
        if (t->v[i].active) {
            any_active = 1u;
            break;
        }
    }

    if (sv->touch_req) {
        float amp = (float)sv->touch_amp * (1.0f / 127.0f);
        if (any_active) {
            for (i = 0u; i < SCANNED_POLY && i < NVOICE; i++) {
                if (t->v[i].active && sm->v[i].inited) {
                    fl_scanned_pluck_nodes(sm->v[i].pos, sm->v[i].vel,
                                           sv->touch_node, amp, 0.7f, topo);
                }
            }
        } else {
            fl_scanned_pluck_nodes(sm->idle_pos, sm->idle_vel,
                                   sv->touch_node, amp, 0.7f, topo);
        }
        sv->touch_req = 0u;
    }

    /* Keep visual membrane responsive even when no voices are currently active */
    if (!any_active) {
        uint32_t will_step = (sm->idle_sub_cnt + CTL >= SCANNED_SUB_N) ? 1u : 0u;
        fl_scanned_vis_out_t vo;
        memset(&vo, 0, sizeof vo);
        fl_scanned_idle_step(sm->idle_pos, sm->idle_vel, &sm->idle_sub_cnt, CTL, params, &vo);
        if (will_step) {
            for (i = 0u; i < SCANNED_NODES; i++)
                sv->node_pos[i] = vo.node_pos[i];
            sv->energy = vo.energy;
            sv->topo = vo.topo;
        }
    }
}

static void scanned_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    uint32_t ti = (uint32_t)(t - trk) % NPART;
    uint32_t vi = (uint32_t)(v - t->v);
    scanned_mem_t *sm = (scanned_mem_t *)ENG_MEM(ti);
    const int16_t *p = t->p;
    int32_t *vside = ul_voice_side_ptr();
    float mid[CTL], side[CTL];
    fl_orig_voice_in_t in;
    fl_scanned_vis_out_t vo;
    uint32_t base_inc, i, k, seed;
    float fine_mul, dt, shape_mod, spread01;
    int has_stereo;

    if (vi >= SCANNED_POLY || n == 0u || n > CTL)
        return;

    base_inc  = (m && m->inc) ? m->inc : 1u;
    fine_mul  = m ? (1.0f + (float)m->fine * (1.0f / 4096.0f)) : 1.0f;
    dt        = flm_clampf((float)base_inc * (1.0f / 4294967296.0f) * fine_mul, 1e-5f, 0.38f);
    shape_mod = m ? ((float)(m->shape - (64 << 8)) * (0.4f / 256.0f)) : 0.0f;
    spread01  = (float)clamp(p[P_E6], 0, 127) * (1.0f / 127.0f);
    has_stereo = (spread01 > 0.01f);
    seed      = (v->age * 2654435761u) ^ ((ti + 1u) * 0x9E3779B9u) ^ ((vi + 1u) * 0x85EBCA6Bu) ^ 0x53434E31u;

    memset(&in, 0, sizeof in);
    in.sample_rate = (float)FS;
    in.note        = v->note;
    in.vel_raw     = (float)v->vel;
    in.gate        = v->gate ? 1u : 0u;
    for (k = 0u; k < 8u; k++)
        in.p[k] = p[P_E0 + k];

    if (vi == 0u) {
        memset(&vo, 0, sizeof vo);
        fl_scanned_render_f32(&sm->v[vi], &in, dt, shape_mod, vi, seed, &vo,
                              mid, has_stereo ? side : 0, n);
        ul_scanned_vis_t *sv = &ul_scanned_vis[ti];
        for (k = 0u; k < SCANNED_NODES; k++)
            sv->node_pos[k] = vo.node_pos[k];
        sv->scan_phase01 = vo.scan_phase01;
        sv->scan_phase_r01 = vo.scan_phase_r01;
        sv->energy = vo.energy;
        sv->topo = vo.topo;
        sv->active = vo.active;
    } else {
        fl_scanned_render_f32(&sm->v[vi], &in, dt, shape_mod, vi, seed, 0,
                              mid, has_stereo ? side : 0, n);
    }

    for (i = 0u; i < n; i++) {
        out[i] += voice_amp((int32_t)(mid[i] * 43500.0f), m, i);
        if (has_stereo)
            vside[i] = voice_amp((int32_t)(side[i] * 43500.0f), m, i);
    }
    if (has_stereo)
        ul_voice_side_commit();
}

/* 24 Curated, Level-Matched Factory Presets (ZERO "INIT"):
 * {TOPO, STIFF, DAMP, EXCITE, SCAN-SPD, CENTER, SPREAD, BODY}, {A,D,S,R}, fenv, mono, FX, PAT */
static const preset_t SCANNED_PRESETS[N_SCANNED_PRESETS] = {
    { "ELASTIC BASS", { SCN_RING,   48, 42, 46, 36, 38, 22, 68 }, {  0, 74,  96, 30 }, 28, 1, FX(6, 12,  0, 18), PAT(2)  },
    { "SCANNED MEMBRANE",  { SCN_MEMB2D, 66, 34, 72, 58, 52, 64, 48 }, {  4, 86, 108, 58 }, 18, 0, FX(0, 32, 28, 66), PAT(5)  },
    { "BOWED TORUS",  { SCN_TORUS,  56, 26, 94, 48, 44, 76, 42 }, { 28, 94, 120, 78 }, 14, 0, FX(0, 42, 34, 76), PAT(5)  },
    { "LIVING BELL",  { SCN_MEMB2D, 96, 16, 36, 62, 78, 58, 24 }, {  0, 96,  42, 74 }, 16, 0, FX(0, 26, 38, 72), PAT(7)  },
    { "LIQUID STRING",  { SCN_PINNED, 72, 24, 88, 64, 42, 62, 36 }, { 22, 92, 118, 72 }, 14, 0, FX(0, 38, 30, 68), PAT(5)  },
    { "PLUCKED SKIN", { SCN_MEMB2D, 54, 58, 32, 28, 48, 38, 54 }, {  0, 72,  36, 44 }, 24, 0, FX(0, 18, 24, 46), PAT(3)  },
    { "CYMATICS PAD", { SCN_TORUS,  44, 20, 98, 76, 34, 88, 38 }, { 44, 96, 122, 86 }, 12, 0, FX(0, 46, 40, 82), PAT(5)  },
    { "SPRING PLATE", { SCN_MEMB2D, 86, 22, 68, 84, 62, 72, 52 }, {  2, 88,  98, 64 }, 20, 0, FX(4, 28, 36, 70), PAT(6)  },

    { "GLASS RIBBON", { SCN_PINNED, 88, 18, 82, 74, 68, 66, 18 }, { 14, 92, 114, 68 }, 16, 0, FX(0, 34, 34, 72), PAT(7)  },
    { "RUBBER SUB",   { SCN_RING,   32, 64, 38, 22, 28, 16, 78 }, {  0, 70, 108, 26 }, 30, 1, FX(8,  8,  0, 14), PAT(2)  },
    { "KOTO MESH",    { SCN_PINNED, 78, 46, 28, 42, 56, 44, 46 }, {  0, 76,  38, 48 }, 22, 0, FX(0, 22, 32, 56), PAT(3)  },
    { "SOLAR WIND",   { SCN_RING,   38, 22, 92, 96, 26, 94, 34 }, { 42, 96, 120, 88 }, 10, 0, FX(0, 44, 44, 84), PAT(5)  },
    { "RESO DRUM",    { SCN_MEMB2D, 62, 72, 24, 18, 64, 28, 62 }, {  0, 66,   0, 36 }, 28, 1, FX(4, 10, 18, 36), PAT(12) },
    { "TENSION LEAD", { SCN_RING,   82, 30, 84, 68, 58, 42, 64 }, {  2, 82, 110, 42 }, 24, 1, FX(6, 20, 26, 44), PAT(4)  },
    { "ORBIT ORGAN",  { SCN_TORUS,  64, 28, 86, 52, 54, 68, 44 }, {  4, 86, 116, 48 }, 16, 0, FX(0, 36, 24, 54), PAT(6)  },
    { "AQUA HARP",    { SCN_RING,   74, 38, 34, 54, 46, 56, 28 }, {  0, 84,  44, 62 }, 18, 0, FX(0, 28, 38, 68), PAT(7)  },

    { "SYNTH CELLO",  { SCN_PINNED, 58, 28, 90, 38, 40, 48, 56 }, { 24, 92, 116, 62 }, 14, 0, FX(0, 30, 22, 58), PAT(5)  },
    { "DARK GONG",    { SCN_TORUS,  92, 14, 42, 78, 72, 74, 62 }, {  2, 98,  52, 84 }, 20, 0, FX(4, 24, 40, 78), PAT(8)  },
    { "CELLULAR",     { SCN_TORUS,  76, 36, 76, 92, 66, 82, 48 }, { 12, 88, 106, 60 }, 18, 0, FX(0, 36, 34, 68), PAT(13) },
    { "PLUCK CLAV",   { SCN_PINNED, 84, 54, 26, 34, 62, 32, 58 }, {  0, 74,  46, 38 }, 26, 0, FX(4, 18, 20, 38), PAT(6)  },
    { "AIRY CHOIR",   { SCN_RING,   46, 24, 96, 44, 32, 86, 26 }, { 36, 94, 120, 82 }, 12, 0, FX(0, 44, 36, 78), PAT(5)  },
    { "METAL BOW",    { SCN_MEMB2D, 94, 20, 92, 62, 74, 64, 54 }, { 18, 92, 114, 72 }, 18, 0, FX(2, 32, 34, 70), PAT(4)  },
    { "PINNED ZITHER", { SCN_PINNED, 68, 44, 30, 48, 50, 52, 38 }, {  0, 80,  40, 52 }, 20, 0, FX(0, 24, 30, 58), PAT(3)  },
    { "VORTEX BASS",  { SCN_TORUS,  52, 48, 72, 86, 44, 38, 76 }, {  0, 74, 108, 28 }, 32, 1, FX(8, 16, 18, 24), PAT(1)  },
};

static const engine_t ENG_SCANNED = {
    .name       = "SCANNED",
    .page_title = { "SCANNED", "MEMBRANE" },
    .edit = {
        { "TOPO",     F_ENUM, 0, SCN_TOPO_N - 1,  0, N_SCANNED_TOPO, 0 },
        { "STIFF",    F_PCT,  0, 127,            58, 0,              0 },
        { "DAMP",     F_PCT,  0, 127,            36, 0,              0 },
        { "EXCITE",   F_PCT,  0, 127,            64, 0,              0 },
        { "SCAN-SPD", F_PCT,  0, 127,            48, 0,              0 },
        { "CENTER",   F_PCT,  0, 127,            44, 0,              0 },
        { "SPREAD",   F_PCT,  0, 127,            48, 0,              0 },
        { "BODY",     F_PCT,  0, 127,            40, 0,              0 },
    },
    .presets  = SCANNED_PRESETS,
    .npresets = NELEM(SCANNED_PRESETS),
    .knob     = { P_E1, P_E2, P_E3, P_E4 },
    .poly     = SCANNED_POLY,
    .mem      = (uint16_t)sizeof(scanned_mem_t),
    .keep     = 0u,
    .note_on  = scanned_note_on,
    .render   = scanned_render,
    .block    = scanned_block,
};

#endif /* UNLEASHED_ENG_SCANNED_C */
