/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * #96 MORPHO-RD (ENG_MORPHO_RD, ENGI_MORPHO_RD = 96u) — v5.30 (2D Morphogenesis)
 * True 2D Toroidal Reaction-Diffusion + Excitable Media + Cellular Automata +
 * Band-Limited Fast Walsh-Hadamard (True Sequency Order) Continuous Morphing:
 *   - 8x8 toroidal PDE grid (Gray-Scott & FitzHugh-Nagumo) with 5-point Laplacian
 *     and continuous micro-excitation so patterns evolve organically and never freeze.
 *   - Continuous 2D rotating bilinear pickup head (90 deg quadrature stereo R)
 *     sweeping the morphogenetic surface across 0.5..12 s even on held chords.
 *   - Wolfram 1D/toroidal CA (Rules 30, 90, 110, 150) with 3-tap spatial smoothing
 *     so harsh step noise is eliminated while preserving cellular evolution.
 *   - True Walsh-Sequency ordering (Gray decode of 6-bit bit-reversed index) +
 *     dynamic f0-aware anti-aliasing cutoff (zero Nyquist squeal/hiss).
 *   - Double-buffered per-sample wavetable crossfade (35..650 ms musical periods).
 *   - Zero heap, zero libm/Android/Win headers, native stereo float32 via ENG_RENDER_F32. */
#ifndef UNLEASHED_ENG_MORPHO_RD_C
#define UNLEASHED_ENG_MORPHO_RD_C

#include "../ul_dsp_compat.h"
#include "../../fl_orig/kernels/morpho_rd_kernel.h"

#ifndef ENGI_MORPHO_RD
#define ENGI_MORPHO_RD 96u
#endif

#define MRD_POLY      8u
#define MRD_N         FL_MRD_N
#define MRD_DIM       FL_MRD_DIM
#define MRD_MASK      FL_MRD_MASK
#define MRD_DMASK     FL_MRD_DMASK
#define MRD_N_MODE    FL_MRD_N_MODE
#define MRD_N_PRESETS 34u

static const char *const N_MRD_MODE[] = {
    "GRAY-SC", "FITZHUG", "CA R30", "CA R90", "CA R110", "CA R150", 0
};

typedef struct {
    fl_mrd_voice_t v[MRD_POLY];
} mrd_mem_t;

ENG_MEM_FITS("MORPHO-RD", sizeof(mrd_mem_t));
_Static_assert(sizeof(mrd_mem_t) <= 34816u, "MORPHO-RD state over ENG_MEM_PART");

/* v5.31 MORPHO-RD Impact & Oscillating A<->B Trajectory config (in static BSS, keeps mrd_mem_t small) */
typedef struct {
    uint8_t impact;      /* 0..127, def 88: depth of PDE contrast, orbit radius & harmonic sweep */
    uint8_t traj;        /* 0=EVOLVE, 1=PING-PONG A<->B, 2=SINE A<->B, 3=MANUAL A<->B */
    uint8_t manual_pos;  /* 0..127, def 64 */
    uint8_t inited;
} ul_mrd_cfg_t;

static ul_mrd_cfg_t ul_mrd_cfg[NTRK];

static inline void ul_mrd_ensure_init(uint32_t ti)
{
    ti %= NTRK;
    if (!ul_mrd_cfg[ti].inited) {
        ul_mrd_cfg[ti].impact = 88u;
        ul_mrd_cfg[ti].traj = 0u;
        ul_mrd_cfg[ti].manual_pos = 64u;
        ul_mrd_cfg[ti].inited = 1u;
    }
}

static fl_mrd_ab_t mrd_ab[NPART][MRD_POLY];

static void mrd_note_on(track_t *t, voice_t *v)
{
    uint32_t p = (uint32_t)(t - trk);
    uint32_t vi = (uint32_t)(v - t->v) % MRD_POLY;
    if (p >= NPART) return;
    mrd_mem_t *mem = (mrd_mem_t *)ENG_MEM(p);
    ul_mrd_ensure_init(p);
    int16_t params[8];
    uint32_t k;
    for (k = 0u; k < 8u; k++) params[k] = t->p[P_E0 + k];
    fl_mrd_note_on(&mem->v[vi], &mrd_ab[p][vi], params, (float)FS,
                   (uint8_t)v->note, (uint8_t)v->vel,
                   ul_mrd_cfg[p].impact, ul_mrd_cfg[p].traj, ul_mrd_cfg[p].manual_pos);
}

static void morpho_rd_render_f32(track_t *t, voice_t *v, float *out_l, float *out_r, uint32_t n, const vmod_t *m)
{
    uint32_t p = (uint32_t)(t - trk);
    uint32_t vi = (uint32_t)(v - t->v) % MRD_POLY;
    if (p >= NPART || !out_l || !out_r || n == 0u || n > CTL) return;
    mrd_mem_t *mem = (mrd_mem_t *)ENG_MEM(p);
    fl_mrd_voice_t *vs = &mem->v[vi];
    if (!vs->active) return;
    ul_mrd_ensure_init(p);

    float a0 = m ? ((float)m->amp0 * (1.0f / 32768.0f)) : 1.0f;
    float a1 = m ? ((float)m->amp1 * (1.0f / 32768.0f)) : a0;
    float cut_mod = m ? ((float)m->cutoff * (0.45f / (127.0f * 256.0f))) : 0.0f;
    float shp_mod = m ? ((float)(m->shape - (64 << 8)) * (0.55f / 16384.0f)) : 0.0f;
    float tgt = (m && m->inc > 0u) ? ((float)m->inc * ((float)FS / 4294967296.0f)) : 0.0f;

    fl_orig_voice_in_t in;
    uint32_t k;
    memset(&in, 0, sizeof(in));
    in.sample_rate = (float)FS;
    in.gate = v->gate ? 1u : 0u;
    for (k = 0u; k < 8u; k++) in.p[k] = t->p[P_E0 + k];

    fl_mrd_render_f32(vs, &mrd_ab[p][vi], &in, a0, a1, tgt, cut_mod, shp_mod,
                      ul_mrd_cfg[p].impact, ul_mrd_cfg[p].traj, ul_mrd_cfg[p].manual_pos,
                      out_l, out_r, n);
}

static void mrd_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    float fl[CTL], fr[CTL];
    uint32_t i;
    if (!out || n == 0u || n > CTL) return;
    memset(fl, 0, n * sizeof(float));
    memset(fr, 0, n * sizeof(float));
    morpho_rd_render_f32(t, v, fl, fr, n, m);
    for (i = 0u; i < n; i++)
        out[i] += clamp((int32_t)(0.5f * (fl[i] + fr[i]) * 32768.0f), -32767, 32767);
}

/* 34 ALL-CAPS English Factory Presets (0..23 baseline + 24..33 v5.32 A<->B & High-Impact Showcase) */
static const preset_t MRD_PRESETS[MRD_N_PRESETS] = {
    { "BRAINWAVE FHN",   { 1, 58, 46, 62, 74, 62, 34, 92 }, { 24, 94, 114, 74 }, 16, 0, FX(0, 26, 26, 76), PAT(5) },
    { "CA RULE 110",     { 4, 52, 46, 62, 108, 78, 42, 88 }, {  8, 88,  98, 56 }, 18, 0, FX(0, 20, 26, 66), PAT(4) },
    { "CA RULE 150",     { 5, 76, 32, 50, 118,108, 16, 98 }, {  4, 92,  84, 78 }, 18, 0, FX(0, 24, 30, 74), PAT(7) },
    { "CA RULE 30",      { 2, 92, 24, 84,  54, 64, 26, 84 }, {  2, 74,  62, 42 }, 22, 0, FX(4, 14, 20, 52), PAT(12) },
    { "CA RULE 90",      { 3, 26, 78, 36, 116, 44, 64, 92 }, { 24, 94, 114, 76 }, 14, 0, FX(0, 28, 30, 76), PAT(7) },
    { "CELLULAR BASS",   { 4, 28, 88, 28,  62, 16, 96, 24 }, {  0, 72,  86, 26 }, 24, 1, FX(8,  6,  4, 18), PAT(2) },
    { "CELLULAR BELL",   { 5, 44, 22, 42, 124,118, 10, 104}, {  0, 88,  16, 82 }, 18, 0, FX(0, 28, 38, 84), PAT(7) },
    { "CELLULAR ORGAN",  { 3, 20, 74, 22, 122, 52, 58, 74 }, {  1, 127,127, 24 }, 14, 0, FX(0, 26, 14, 48), PAT(3) },
    { "CORAL TURING",    { 0, 74, 58, 58, 66, 60, 32, 96 }, { 32, 96, 116, 80 }, 14, 0, FX(0, 30, 28, 78), PAT(5) },
    { "DIFFUSION DRIFT", { 0, 66, 54, 72, 60, 62, 32, 94 }, { 26, 94, 114, 78 }, 16, 0, FX(0, 28, 28, 76), PAT(5) },
    { "FHN PULSE",       { 1, 78, 44, 74, 62, 66, 38, 84 }, {  4, 86,  86, 52 }, 20, 0, FX(2, 18, 22, 58), PAT(4) },
    { "FHN SPIKE LEAD",  { 1, 90, 50, 78, 58, 74, 34, 76 }, {  2, 82,  96, 44 }, 22, 1, FX(4, 16, 24, 46), PAT(4) },
    { "GRAY-SCOTT PAD",  { 0, 62, 54, 58, 70, 58, 34, 96 }, { 38, 96, 120, 84 }, 14, 0, FX(0, 32, 30, 82), PAT(5) },
    { "HADAMARD CHOIR",  { 5, 60, 58, 54, 108,62, 42, 94 }, { 34, 94, 116, 78 }, 14, 0, FX(0, 30, 28, 78), PAT(5) },
    { "MITOSIS SWEEP",   { 0, 84, 48, 80, 64, 66, 28, 98 }, { 18, 92, 108, 72 }, 18, 0, FX(0, 26, 30, 76), PAT(5) },
    { "MORPHO PLUCK",    { 2, 68, 52, 66, 92, 66, 36, 78 }, {  0, 66,  16, 34 }, 22, 0, FX(0, 14, 20, 50), PAT(6) },
    { "NEURAL TISSUE",   { 1, 68, 58, 66, 76, 60, 34, 92 }, { 22, 94, 112, 74 }, 16, 0, FX(0, 28, 26, 76), PAT(5) },
    { "SEQUENCY GLASS",  { 3, 72, 42, 58, 110,84, 24, 98 }, {  4, 92,  68, 74 }, 16, 0, FX(0, 28, 34, 82), PAT(7) },
    { "SPORE CLOUD",     { 0, 86, 64, 84, 72, 70, 30, 98 }, { 28, 94, 110, 80 }, 16, 0, FX(0, 30, 32, 82), PAT(7) },
    { "TURING SUB",      { 0, 50, 62, 40, 74, 42, 52, 36 }, {  0, 78,  94, 34 }, 20, 1, FX(6,  6,  4, 22), PAT(2) },
    { "WALSH CLAV",      { 5, 58, 56, 52, 110,76, 28, 72 }, {  0, 64,  18, 30 }, 20, 0, FX(2, 12, 16, 38), PAT(6) },
    { "WALSH MONOLITH",  { 4, 66, 58, 54, 116,70, 32, 92 }, { 24, 94, 112, 74 }, 18, 0, FX(0, 26, 26, 74), PAT(5) },
    { "WOLFRAM KEYS",    { 3, 54, 52, 48, 96, 66, 38, 84 }, {  2, 84,  88, 52 }, 18, 0, FX(0, 18, 22, 58), PAT(3) },
    { "WOLFRAM PERC",    { 2, 86, 64, 86, 92, 68, 38, 88 }, {  0, 58,  10, 28 }, 24, 0, FX(4, 14, 20, 48), PAT(12) },
    /* 24..33: v5.32 MORPHO-RD Impact & Oscillating A<->B Showcase (+10 ALL-CAPS EN) */
    { "AB PINGPONG PAD",   { 0, 78, 52, 68, 76, 70, 28,104 }, { 28, 96, 120, 82 }, 16, 0, FX(0, 32, 30, 82), PAT(5) },
    { "AB SINE CATHEDRAL", { 1, 74, 48, 54, 82, 74, 26,108 }, { 34, 98, 122, 88 }, 16, 0, FX(0, 36, 36, 86), PAT(5) },
    { "AB MANUAL WALSH",   { 5, 80, 50, 62,118, 82, 26, 96 }, {  6, 90, 108, 62 }, 18, 0, FX(0, 24, 28, 72), PAT(4) },
    { "AB CELLULAR PULSE", { 4, 86, 38, 94, 106, 92, 28, 96 }, {  0, 78,  88, 44 }, 22, 0, FX(4, 20, 26, 64), PAT(6) },
    { "AB TURING MONSTER", { 0, 92, 46, 72, 88, 68, 36, 86 }, {  2, 86, 104, 46 }, 24, 1, FX(6, 14, 18, 42), PAT(2) },
    { "AB SPIRAL VOICES",  { 1, 82, 44, 60, 94, 72, 30,112 }, { 30, 96, 118, 80 }, 16, 0, FX(0, 34, 32, 84), PAT(5) },
    { "AB RULE 30 GLITCH", { 2, 96, 60, 98,104, 78, 34, 98 }, {  0, 68,  36, 32 }, 24, 0, FX(4, 18, 28, 58), PAT(12) },
    { "AB RULE 90 PRISM",  { 3, 76, 42, 66,112, 88, 22,106 }, {  4, 92,  86, 76 }, 18, 0, FX(0, 28, 34, 80), PAT(7) },
    { "AB BIO SWARM LEAD", { 1, 96, 48, 86, 84, 80, 28, 82 }, {  2, 88, 108, 48 }, 24, 1, FX(4, 22, 28, 56), PAT(4) },
    { "AB DEEP MORPH DRONE",{ 0, 68, 56, 26, 78, 64, 30,116 }, { 42, 98, 124, 92 }, 14, 0, FX(0, 38, 38, 88), PAT(5) },
};

typedef struct {
    uint8_t impact;
    uint8_t traj;
    uint8_t manual_pos;
} mrd_preset_ext_t;

static const mrd_preset_ext_t MRD_PRESET_EXT[10] = {
    { 122u, 1u, 64u }, /* 24: AB PINGPONG PAD   (PING-PONG A<->B) */
    { 118u, 2u, 64u }, /* 25: AB SINE CATHEDRAL (SINE A<->B) */
    { 124u, 3u, 64u }, /* 26: AB MANUAL WALSH   (MANUAL A<->B) */
    { 120u, 1u, 64u }, /* 27: AB CELLULAR PULSE (PING-PONG A<->B) */
    { 127u, 2u, 64u }, /* 28: AB TURING MONSTER (SINE A<->B) */
    { 116u, 1u, 64u }, /* 29: AB SPIRAL VOICES  (PING-PONG A<->B) */
    { 126u, 1u, 64u }, /* 30: AB RULE 30 GLITCH (PING-PONG A<->B) */
    { 114u, 2u, 64u }, /* 31: AB RULE 90 PRISM  (SINE A<->B) */
    { 127u, 0u, 64u }, /* 32: AB BIO SWARM LEAD (EVOLVE MAX) */
    { 124u, 2u, 64u }, /* 33: AB DEEP MORPH DRONE (SINE A<->B) */
};

static void mrd_apply_preset(uint32_t ti, uint32_t pi)
{
    ti %= NTRK;
    if (pi >= 24u && pi < MRD_N_PRESETS) {
        const mrd_preset_ext_t *ex = &MRD_PRESET_EXT[pi - 24u];
        ul_mrd_cfg[ti].impact = ex->impact;
        ul_mrd_cfg[ti].traj = ex->traj;
        ul_mrd_cfg[ti].manual_pos = ex->manual_pos;
    } else {
        ul_mrd_cfg[ti].impact = 88u;
        ul_mrd_cfg[ti].traj = 0u;
        ul_mrd_cfg[ti].manual_pos = 64u;
    }
    ul_mrd_cfg[ti].inited = 1u;
}

static const engine_t ENG_MORPHO_RD = {
    .name       = "MORPHO-RD",
    .page_title = { "MORPHOGEN", "WALSH" },
    .edit = {
        { "MODE",   F_ENUM, 0, (int16_t)(MRD_N_MODE - 1u), 0, N_MRD_MODE, 0 },
        { "FEED",   F_PCT,  0, 127, 64, 0, 0 },
        { "KILL",   F_PCT,  0, 127, 54, 0, 0 },
        { "RATE",   F_PCT,  0, 127, 58, 0, 0 },
        { "WALSH",  F_PCT,  0, 127, 76, 0, 0 },
        { "SEQFLT", F_PCT,  0, 127, 62, 0, 0 },
        { "DAMP",   F_PCT,  0, 127, 34, 0, 0 },
        { "SPREAD", F_PCT,  0, 127, 92, 0, 0 },
    },
    .presets  = MRD_PRESETS,
    .npresets = NELEM(MRD_PRESETS),
    .knob     = { P_E1, P_E3, P_E4, P_E5 },
    .poly     = MRD_POLY,
    .mem      = (uint16_t)sizeof(mrd_mem_t),
    .note_on  = mrd_note_on,
    .render   = mrd_render,
};

#endif /* UNLEASHED_ENG_MORPHO_RD_C */
