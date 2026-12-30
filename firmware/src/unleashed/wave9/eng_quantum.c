/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * #94 QUANTUM (ENG_QUANTUM, ENGI_QUANTUM = 94u) — v5.30
 * Clean-room 1D Time-Dependent Schrodinger Equation Synthesizer:
 *   - Unitary 64-point complex Split-Step Fourier Method (SSFM):
 *       psi <- exp(-i V(x) dt/2) * IFFT(exp(-i k^2 dt) * FFT(exp(-i V(x) dt/2) * psi))
 *   - Strictly energy-conserving (||psi|| = 1 -> impossible to diverge or blow up)
 *   - 6 sculptable quantum potentials: HARMONIC, DBL WELL, QUARTIC, LATTICE, BARRIER, COULOMB
 *   - Physical stereo field derived from probability current J(x) = Im(psi* dpsi/dx)
 *   - Zero heap, zero libm/Android/Win headers, native stereo float32 via ENG_RENDER_F32. */
#ifndef UNLEASHED_ENG_QUANTUM_C
#define UNLEASHED_ENG_QUANTUM_C

#include "../ul_dsp_compat.h"
#include "../../fl_orig/kernels/quantum_kernel.h"

#ifndef ENGI_QUANTUM
#define ENGI_QUANTUM 94u
#endif

#define QNT_POLY      8u
#define QNT_N         FL_QNT_N
#define QNT_MASK      FL_QNT_MASK
#define QNT_N_POT     FL_QNT_N_POT
#define QNT_N_PRESETS 24u

static const char *const N_QNT_POT[] = {
    "HARMONIC", "DBL WELL", "QUARTIC", "LATTICE", "BARRIER", "COULOMB", 0
};

typedef struct {
    fl_qnt_voice_t v[QNT_POLY];
} qnt_mem_t;

ENG_MEM_FITS("QUANTUM", sizeof(qnt_mem_t));
_Static_assert(sizeof(qnt_mem_t) <= 34816u, "QUANTUM state over ENG_MEM_PART");

static void qnt_note_on(track_t *t, voice_t *v)
{
    uint32_t p = (uint32_t)(t - trk);
    uint32_t vi = (uint32_t)(v - t->v) % QNT_POLY;
    if (p >= NPART) return;
    qnt_mem_t *mem = (qnt_mem_t *)ENG_MEM(p);
    int16_t params[8];
    uint32_t k;
    for (k = 0u; k < 8u; k++) params[k] = t->p[P_E0 + k];
    fl_qnt_note_on(&mem->v[vi], params, (float)FS, (uint8_t)v->note, (uint8_t)v->vel);
}

static void quantum_render_f32(track_t *t, voice_t *v, float *out_l, float *out_r, uint32_t n, const vmod_t *m)
{
    uint32_t p = (uint32_t)(t - trk);
    uint32_t vi = (uint32_t)(v - t->v) % QNT_POLY;
    if (p >= NPART || !out_l || !out_r || n == 0u || n > CTL) return;
    qnt_mem_t *mem = (qnt_mem_t *)ENG_MEM(p);
    fl_qnt_voice_t *vs = &mem->v[vi];
    if (!vs->active) return;

    float a0 = m ? ((float)m->amp0 * (1.0f / 32768.0f)) : 1.0f;
    float a1 = m ? ((float)m->amp1 * (1.0f / 32768.0f)) : a0;
    float cut_mod = m ? ((float)m->cutoff * (0.45f / (127.0f * 256.0f))) : 0.0f;
    float shp_mod = m ? ((float)(m->shape - (64 << 8)) * (0.40f / 16384.0f)) : 0.0f;
    float tgt = (m && m->inc > 0u) ? ((float)m->inc * ((float)FS / 4294967296.0f)) : 0.0f;

    fl_orig_voice_in_t in;
    uint32_t k;
    memset(&in, 0, sizeof(in));
    in.sample_rate = (float)FS;
    in.gate = v->gate ? 1u : 0u;
    for (k = 0u; k < 8u; k++) in.p[k] = t->p[P_E0 + k];

    fl_qnt_render_f32(vs, &in, a0, a1, tgt, cut_mod, shp_mod, out_l, out_r, n);
}

static void qnt_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    float fl[CTL], fr[CTL];
    uint32_t i;
    if (!out || n == 0u || n > CTL) return;
    memset(fl, 0, n * sizeof(float));
    memset(fr, 0, n * sizeof(float));
    quantum_render_f32(t, v, fl, fr, n, m);
    for (i = 0u; i < n; i++)
        out[i] += clamp((int32_t)(0.5f * (fl[i] + fr[i]) * 32768.0f), -32767, 32767);
}

/* 24 ALL-CAPS English Factory Presets (alphabetical, v5.39 full TILT 8..118 + distinct roles) */
static const preset_t QNT_PRESETS[QNT_N_PRESETS] = {
    { "ATOMIC COULOMB",  { 5,  84,  28,  86,  62,  92, 102, 104 }, {  0, 88,  46, 70 }, 18, 0, FX(0, 26, 30, 76), PAT(5) },
    { "BARRIER ECHO",    { 4, 106,  22, 114,  88, 104,  92, 108 }, {  2, 82,  64, 62 }, 22, 0, FX(2, 22, 42, 78), PAT(7) },
    { "BLOCH LATTICE",   { 3,  96,  68,  34,  48,  66,  62,  92 }, {  2, 86, 116, 46 }, 14, 0, FX(0, 22, 22, 54), PAT(5) },
    { "COHERENT STATE",  { 0,  36,  92,  48,  18,  22,  18,  64 }, { 28, 96, 120, 78 }, 10, 0, FX(0, 20, 18, 66), PAT(5) },
    { "DOUBLE WELL PAD", { 1,  88,  76,  72,  42,  54,  34, 112 }, { 42, 98, 122, 88 }, 14, 0, FX(0, 36, 32, 84), PAT(5) },
    { "EIGEN BASS",      { 0,  58,  84,  24,  16,  14,  12,  18 }, {  0, 72,  84, 24 }, 24, 1, FX(8,  4,  6, 18), PAT(2) },
    { "ENERGY DRIFT",    { 2,  76,  54,  92,  74,  78,  58,  98 }, { 24, 94, 110, 76 }, 16, 0, FX(0, 28, 28, 76), PAT(5) },
    { "FERMI CRYSTAL",   { 3, 118,  18, 102,  84, 114, 116, 110 }, {  0, 84,  28, 74 }, 18, 0, FX(0, 28, 38, 84), PAT(7) },
    { "HARMONIC WELL",   { 0,  46,  66,  58,  32,  36,  30,  78 }, { 14, 92, 108, 64 }, 14, 0, FX(0, 18, 16, 56), PAT(5) },
    { "KRONIG ORGAN",    { 3,  82,  94,  14,  22,  52,  54,  72 }, {  1, 127, 127, 22 }, 12, 0, FX(0, 28, 12, 46), PAT(3) },
    { "ORBITAL BELL",    { 5, 112,  16, 108,  76, 108, 118, 102 }, {  0, 90,  14, 80 }, 18, 0, FX(0, 28, 36, 86), PAT(7) },
    { "PACKET SCATTER",  { 4, 122,  12, 126, 124, 122, 118, 124 }, {  0, 58,  18, 36 }, 24, 0, FX(4, 20, 34, 68), PAT(12) },
    { "PHASE CURRENT",   { 1,  98,  32, 106,  94, 116,  98, 118 }, { 10, 92, 106, 72 }, 18, 0, FX(0, 34, 34, 80), PAT(5) },
    { "PLANCK PLUCK",    { 2,  92,  20,  84,  58,  86,  84,  68 }, {  0, 56,   8, 26 }, 22, 0, FX(2, 12, 18, 42), PAT(6) },
    { "QUARTIC CHOIR",   { 2,  66,  86,  42,  34,  48,  44, 106 }, { 40, 98, 120, 84 }, 14, 0, FX(0, 34, 30, 82), PAT(5) },
    { "QUARTIC LEAD",    { 2, 116,  26,  96,  86, 102, 106,  54 }, {  0, 78,  96, 34 }, 24, 1, FX(8, 14, 22, 42), PAT(4) },
    { "RYDBERG PAD",     { 5,  54, 112,  52,  28,  42,  24, 114 }, { 48, 98, 122, 90 }, 12, 0, FX(0, 38, 34, 88), PAT(5) },
    { "SCHRODINGER SUB", { 0,  32, 116,  10,  12,   8,   8,  12 }, {  0, 78,  98, 28 }, 18, 1, FX(6,  2,  4, 16), PAT(2) },
    { "SOLITON DRIFT",   { 1,  72,  48,  94,  68,  72,  48,  96 }, { 22, 94, 110, 72 }, 16, 0, FX(0, 26, 28, 72), PAT(5) },
    { "SUPERPOSITION",   { 1, 108,  38, 112,  92,  88,  76, 114 }, {  8, 90,  98, 66 }, 20, 0, FX(2, 30, 36, 78), PAT(5) },
    { "TUNNEL BEATS",    { 1,  94,  58,  42, 118,  44,  34,  72 }, { 16, 86,  92, 54 }, 18, 0, FX(0, 24, 30, 68), PAT(5) },
    { "TUNNEL BARRIER",  { 4, 114,  30, 104,  72,  76,  74,  92 }, { 14, 90, 102, 66 }, 20, 0, FX(4, 24, 30, 70), PAT(5) },
    { "UNITARY GLASS",   { 3,  90,  26,  78,  54, 112, 112, 108 }, {  4, 88,  68, 74 }, 16, 0, FX(0, 30, 36, 82), PAT(7) },
    { "WAVEFUNCTION",    { 5,  78,  62,  70,  46,  60,  38,  98 }, { 28, 94, 112, 78 }, 14, 0, FX(0, 28, 28, 76), PAT(5) },
};

static const engine_t ENG_QUANTUM = {
    .name       = "QUANTUM",
    .page_title = { "POTENTIAL", "PACKET" },
    .edit = {
        { "POTENT", F_ENUM, 0, (int16_t)(QNT_N_POT - 1u), 1, N_QNT_POT, 0 },
        { "DEPTH",  F_PCT,  0, 127, 82, 0, 0 },
        { "WIDTH",  F_PCT,  0, 127, 50, 0, 0 },
        { "MOMENT", F_PCT,  0, 127, 74, 0, 0 },
        { "EVOLVE", F_PCT,  0, 127, 52, 0, 0 },
        { "CURRNT", F_PCT,  0, 127, 64, 0, 0 },
        { "TILT",   F_PCT,  0, 127, 24, 0, 0 },
        { "SPREAD", F_PCT,  0, 127, 94, 0, 0 },
    },
    .presets  = QNT_PRESETS,
    .npresets = NELEM(QNT_PRESETS),
    .knob     = { P_E1, P_E3, P_E4, P_E5 },
    .poly     = QNT_POLY,
    .mem      = (uint16_t)sizeof(qnt_mem_t),
    .note_on  = qnt_note_on,
    .render   = qnt_render,
};

#endif /* UNLEASHED_ENG_QUANTUM_C */
