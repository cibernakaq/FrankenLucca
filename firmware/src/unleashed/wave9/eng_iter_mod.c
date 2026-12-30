/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * #93 ITER-MOD (ENG_ITER_MOD, ENGI_ITER_MOD = 93u) — v5.30
 * Clean-room Functional Iteration Synthesis (Di Scipio FIS) + Closed-Form
 * Bessel ModFM (Lazzarini) + DAFx 2024-2025 Wavelet-Packet Phase Modulation:
 *   - 4x oversampled nonlinear core with ADAA2 anti-aliasing & DC guard
 *   - Zero heap, zero libm/Android/Win headers, native stereo float32 via ENG_RENDER_F32. */
#ifndef UNLEASHED_ENG_ITER_MOD_C
#define UNLEASHED_ENG_ITER_MOD_C

#include "../ul_dsp_compat.h"
#include "../../fl_simd.h"

#include "../../fl_orig/kernels/iter_mod_kernel.h"

#ifndef ENGI_ITER_MOD
#define ENGI_ITER_MOD 93u
#endif

#define ITM_POLY      8u
#define ITM_N_PRESETS 24u

static const char *const N_ITM_MODE[] = {
    "FIS SIN", "MOD-FM", "WPPM", "DUAL HYB", 0
};

typedef fl_itm_voice_t itm_voice_t;

typedef struct {
    itm_voice_t v[ITM_POLY];
} itm_mem_t;

ENG_MEM_FITS("ITER-MOD", sizeof(itm_mem_t));
_Static_assert(sizeof(itm_mem_t) <= 34816u, "ITER-MOD state over ENG_MEM_PART");

static void itm_note_on(track_t *t, voice_t *v)
{
    uint32_t p = (uint32_t)(t - trk);
    uint32_t vi = (uint32_t)(v - t->v) % ITM_POLY;
    if (p >= NPART) return;
    itm_mem_t *mem = (itm_mem_t *)ENG_MEM(p);
    fl_itm_note_on(&mem->v[vi], v->note, v->vel);
}

static void iter_mod_render_f32(track_t *t, voice_t *v, float *out_l, float *out_r, uint32_t n, const vmod_t *m)
{
    uint32_t p = (uint32_t)(t - trk);
    uint32_t vi = (uint32_t)(v - t->v) % ITM_POLY;
    if (p >= NPART || !out_l || !out_r || n == 0u || n > CTL) return;
    itm_mem_t *mem = (itm_mem_t *)ENG_MEM(p);
    fl_orig_voice_in_t in;
    uint32_t k;
    memset(&in, 0, sizeof in);
    in.sample_rate = (float)FS;
    in.gate = (uint8_t)(v->gate ? 1u : 0u);
    for (k = 0u; k < 8u; k++) in.p[k] = t->p[P_E0 + k];
    float a0 = m ? ((float)m->amp0 * (1.0f / 32768.0f)) : 1.0f;
    float a1 = m ? ((float)m->amp1 * (1.0f / 32768.0f)) : a0;
    float tgt_hz = (m && m->inc > 0u) ? ((float)m->inc * ((float)FS / 4294967296.0f)) : 0.0f;
    fl_itm_render_f32(&mem->v[vi], &in, a0, a1, tgt_hz, out_l, out_r, n);
}

static void itm_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    float fl[CTL], fr[CTL];
    uint32_t i;
    if (!out || n == 0u || n > CTL) return;
    memset(fl, 0, n * sizeof(float));
    memset(fr, 0, n * sizeof(float));
    iter_mod_render_f32(t, v, fl, fr, n, m);
    for (i = 0u; i < n; i++)
        out[i] += clamp((int32_t)(0.5f * (fl[i] + fr[i]) * 32768.0f), -32767, 32767);
}

/* 24 ALL-CAPS English Factory Presets (alphabetical) */
static const preset_t ITM_PRESETS[ITM_N_PRESETS] = {
    { "BESSEL BRASS",    { 1, 74,  32, 12, 22, 34, 24, 62 }, {  8, 86,  92, 48 }, 22, 0, FX(2, 16, 18, 52), PAT(4) },
    { "BESSEL ORGAN",    { 1, 58,  16, 24, 18, 28,  8, 72 }, {  2, 82, 118, 38 }, 16, 0, FX(0, 18, 20, 56), PAT(3) },
    { "CHAOS CASCADE",   { 0, 112,110, 48, 76, 30, 48, 86 }, {  4, 88,  72, 62 }, 24, 0, FX(6, 18, 26, 68), PAT(12) },
    { "CLANGOROUS BELL", { 0, 96,  92, 62, 54, 22, 32, 92 }, {  0, 90,  22, 74 }, 22, 0, FX(2, 24, 34, 78), PAT(7) },
    { "DARK ITERATOR",   { 0, 68,  84, 18, 42, 64, 36, 64 }, { 14, 90,  96, 56 }, 18, 0, FX(4, 14, 16, 54), PAT(2) },
    { "DUAL HYB BASS",   { 3, 72,  48, 12, 28, 44, 42, 38 }, {  0, 74,  82, 30 }, 24, 1, FX(6,  6,  8, 24), PAT(2) },
    { "FIS GLASS",       { 0, 82,  64, 34, 38, 18, 14, 94 }, {  2, 88,  48, 72 }, 18, 0, FX(0, 26, 32, 78), PAT(7) },
    { "FIS MONOLITH",    { 0, 90,  78, 24, 62, 38, 28, 82 }, { 26, 94, 112, 74 }, 18, 0, FX(2, 22, 24, 72), PAT(5) },
    { "FRACTAL PLUCK",   { 0, 78,  98, 28, 48, 28, 22, 74 }, {  0, 66,  14, 34 }, 24, 0, FX(2, 16, 24, 52), PAT(6) },
    { "GLASS MOD-FM",    { 1, 98,  40, 42, 64, 16, 10, 96 }, {  0, 90,  34, 76 }, 18, 0, FX(0, 28, 36, 82), PAT(7) },
    { "HARMONIC REED",   { 1, 64,  24, 18, 36, 38, 18, 68 }, {  8, 86, 104, 46 }, 18, 0, FX(0, 14, 16, 48), PAT(6) },
    { "HYBRID CHOIR",    { 3, 56,  52, 26, 48, 42, 14, 90 }, { 34, 94, 116, 78 }, 16, 0, FX(0, 30, 28, 78), PAT(5) },
    { "HYBRID METAL",    { 3, 108, 88, 56, 74, 24, 44, 92 }, {  2, 86,  42, 68 }, 24, 0, FX(4, 22, 28, 72), PAT(12) },
    { "MODFM CELLO",     { 1, 52,  20, 10, 32, 46, 20, 76 }, { 28, 92, 112, 68 }, 16, 0, FX(0, 22, 18, 64), PAT(5) },
    { "MODFM LEAD",      { 1, 88,  30, 24, 44, 22, 34, 72 }, {  2, 82,  98, 44 }, 22, 1, FX(4, 18, 24, 46), PAT(4) },
    { "MODFM SUB",       { 1, 38,  10, 12, 16, 62, 28, 24 }, {  0, 76,  92, 32 }, 20, 1, FX(4,  4,  4, 20), PAT(2) },
    { "PACKET CLAV",     { 2, 74,  72, 36, 48, 24, 28, 68 }, {  0, 62,  16, 28 }, 22, 0, FX(2, 12, 16, 36), PAT(6) },
    { "PACKET DRIFT",    { 2, 62,  86, 22, 66, 36, 18, 94 }, { 32, 94, 114, 78 }, 16, 0, FX(0, 28, 30, 78), PAT(5) },
    { "PACKET FLUTE",    { 2, 44,  42, 14, 28, 48, 12, 78 }, { 14, 88, 102, 54 }, 16, 0, FX(0, 18, 22, 58), PAT(5) },
    { "PACKET PERC",     { 2, 104, 96, 52, 82, 26, 40, 84 }, {  0, 56,  10, 26 }, 24, 0, FX(4, 14, 22, 46), PAT(12) },
    { "QUARTIC SINE",    { 0, 104,116, 32, 68, 28, 36, 88 }, {  6, 90,  86, 62 }, 22, 0, FX(4, 20, 26, 66), PAT(4) },
    { "RESONANT FIS",    { 0, 72,  70, 16, 28, 34, 20, 78 }, { 18, 90, 106, 64 }, 18, 0, FX(0, 22, 22, 68), PAT(5) },
    { "SHIMMER WPPM",    { 2, 86,  64, 48, 58, 18, 16, 102},{ 12, 92,  88, 76 }, 18, 0, FX(0, 30, 34, 82), PAT(7) },
    { "TUBULAR ITER",    { 3, 94,  68, 46, 62, 26, 26, 88 }, {  0, 92,  24, 78 }, 20, 0, FX(0, 24, 34, 80), PAT(7) },
};

static const engine_t ENG_ITER_MOD = {
    .name       = "ITER-MOD",
    .page_title = { "ITERATION", "TONE" },
    .edit = {
        { "MODE",   F_ENUM, 0, 3, 0, N_ITM_MODE, 0 },
        { "INDEX",  F_PCT,  0, 127, 74, 0, 0 },
        { "ITERS",  F_PCT,  0, 127, 48, 0, 0 },
        { "RATIO",  F_PCT,  0, 127, 24, 0, 0 },
        { "ASYM",   F_PCT,  0, 127, 36, 0, 0 },
        { "DAMP",   F_PCT,  0, 127, 32, 0, 0 },
        { "DRIVE",  F_PCT,  0, 127, 22, 0, 0 },
        { "SPREAD", F_PCT,  0, 127, 78, 0, 0 },
    },
    .presets  = ITM_PRESETS,
    .npresets = NELEM(ITM_PRESETS),
    .knob     = { P_E1, P_E2, P_E3, P_E5 },
    .poly     = ITM_POLY,
    .mem      = (uint16_t)sizeof(itm_mem_t),
    .note_on  = itm_note_on,
    .render   = itm_render,
};

#endif /* UNLEASHED_ENG_ITER_MOD_C */
