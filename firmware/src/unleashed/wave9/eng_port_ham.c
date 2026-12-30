/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * #95 PORT-HAM (ENG_PORT_HAM, ENGI_PORT_HAM = 95u) — v5.37
 * Clean-room IRCAM Falaize-Helie Port-Hamiltonian Coupled Nonlinear Multiphysics
 * Resonator Synthesizer (Applied Sciences 2016, JSV 2017, Acta Acustica 2020):
 *
 *   v5.37 Mathematical & DSP Overhaul:
 *     - 6 truly distinct Port-Hamiltonian ODEs (no longer sharing one Duffing ODE!):
 *         0 DUFF STR : Coupled stiff cubic string with pitch-compensated hardening
 *         1 GONG NL  : Von Karman cubic cross-coupled inharmonic gong modes
 *         2 MEMB CAV : Circular drum membrane coupled to Helmholtz air cavity
 *         3 MAG FLUX : Unit-slope-normalized saturable magnetic flux (+/-0 cents!)
 *         4 BOW NL   : Stribeck stick-slip bowed oscillator (sustains cleanly C2..C6)
 *         5 DBL PEND : Trigonometric coupled double pendulum (sin(q1), sin(q1-q2))
 *     - Implicit-midpoint (2-iter fixed-point) energy-conserving integration +
 *       2x HIIR polyphase halfband decimation over BOTH oversampled substeps.
 *     - f0-independent damping time, SART_PINCH_HARM/NAT_HARM applied BEFORE dt,
 *       wired m->cutoff & m->shape modulation, and 26 maximally diverse presets.
 *
 *   Zero heap, zero libm/Android/Win headers, native stereo float32 via ENG_RENDER_F32. */
#ifndef UNLEASHED_ENG_PORT_HAM_C
#define UNLEASHED_ENG_PORT_HAM_C

#include "../ul_dsp_compat.h"
#include "../../fl_orig/kernels/port_ham_kernel.h"

#ifndef ENGI_PORT_HAM
#define ENGI_PORT_HAM 95u
#endif

#define PHM_POLY      8u
#define PHM_N_SYS     FL_PHM_N_SYS
#define PHM_N_PRESETS 26u

static const char *const N_PHM_SYS[] = {
    "DUFF STR", "GONG NL", "MEMB CAV", "MAG FLUX", "BOW NL", "DBL PEND", 0
};

typedef struct {
    fl_phm_voice_t v[PHM_POLY];
} phm_mem_t;

ENG_MEM_FITS("PORT-HAM", sizeof(phm_mem_t));
_Static_assert(sizeof(phm_mem_t) <= 34816u, "PORT-HAM state over ENG_MEM_PART");

static void phm_note_on(track_t *t, voice_t *v)
{
    uint32_t p = (uint32_t)(t - trk);
    uint32_t vi = (uint32_t)(v - t->v) % PHM_POLY;
    if (p >= NPART) return;
    phm_mem_t *mem = (phm_mem_t *)ENG_MEM(p);
    int16_t params[8];
    uint32_t k;
    for (k = 0u; k < 8u; k++) params[k] = t->p[P_E0 + k];
    fl_phm_note_on(&mem->v[vi], params, (uint8_t)v->note, (uint8_t)v->vel);
}

static void port_ham_render_f32(track_t *t, voice_t *v, float *out_l, float *out_r, uint32_t n, const vmod_t *m)
{
    uint32_t p = (uint32_t)(t - trk);
    uint32_t vi = (uint32_t)(v - t->v) % PHM_POLY;
    if (p >= NPART || !out_l || !out_r || n == 0u || n > CTL) return;
    phm_mem_t *mem = (phm_mem_t *)ENG_MEM(p);
    fl_phm_voice_t *vs = &mem->v[vi];
    if (!vs->active) return;

    float cut_mod   = m ? ((float)m->cutoff * (1.0f / (127.0f * 256.0f))) : 0.0f;
    float shape_mod = m ? ((float)(m->shape - (64 << 8)) * (0.45f / 16384.0f)) : 0.0f;
    float a0 = m ? ((float)m->amp0 * (1.0f / 32768.0f)) : 1.0f;
    float a1 = m ? ((float)m->amp1 * (1.0f / 32768.0f)) : a0;
    float tgt = (m && m->inc > 0u) ? ((float)m->inc * ((float)FS / 4294967296.0f)) : 0.0f;

    float sartic_pitch_mul = 1.0f, damp_add = 0.0f, damp_mul = 1.0f;
    ul_sartic_ensure_init(p);
    {
        uint8_t ht = ul_sartic_effective_tech(p, (uint32_t)clamp(t->mw, 0, 127), (uint32_t)clamp(t->at, 0, 127));
        if (ht == SART_PALM_MUTE) damp_add = 0.045f;
        else if (ht == SART_TREM_DEAD) damp_add = 0.085f;
        else if (ht == SART_PINCH_HARM) sartic_pitch_mul = 2.0f;
        else if (ht == SART_NAT_HARM) { sartic_pitch_mul = 2.0f; damp_mul = 0.55f; }
    }

    fl_orig_voice_in_t in;
    uint32_t k;
    memset(&in, 0, sizeof(in));
    in.sample_rate = (float)FS;
    in.gate = v->gate ? 1u : 0u;
    for (k = 0u; k < 8u; k++) in.p[k] = t->p[P_E0 + k];

    fl_phm_render_f32(vs, &in, a0, a1, tgt, cut_mod, shape_mod,
                      sartic_pitch_mul, damp_add, damp_mul, out_l, out_r, n);
}

static void phm_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    float fl[CTL], fr[CTL];
    uint32_t i;
    if (!out || n == 0u || n > CTL) return;
    memset(fl, 0, n * sizeof(float));
    memset(fr, 0, n * sizeof(float));
    port_ham_render_f32(t, v, fl, fr, n, m);
    for (i = 0u; i < n; i++)
        out[i] += clamp((int32_t)(0.5f * (fl[i] + fr[i]) * 32768.0f), -32767, 32767);
}

/* 26 Highly Diverse ALL-CAPS English Factory Presets (alphabetical) */
static const preset_t PHM_PRESETS[PHM_N_PRESETS] = {
    { "BOWED DUFFING",   { 4,  58,  48,  42,  48,  14,  86,  86 }, { 24, 94, 118, 72 }, 16, 0, FX(0, 22, 22, 70), PAT(5)  },
    { "BOWED METAL",     { 4,  58,  52,  76,  84,  10, 108,  98 }, { 14, 94, 114, 76 }, 18, 0, FX(0, 24, 28, 78), PAT(5)  },
    { "BRONZE GONG NL",  { 1, 118, 112, 104,  56,   4,   0, 112 }, {  0, 98,   0, 96 }, 24, 0, FX(2, 26, 36, 88), PAT(5)  },
    { "COUPLED DRUM",    { 2, 106,  72,  76,  28,  78,   0,  62 }, {  0, 56,   0, 26 }, 26, 0, FX(2, 10, 14, 42), PAT(12) },
    { "DARK CAVITY",     { 2,  34,  28,  96,  14,  42,  46,  88 }, { 22, 92, 104, 68 }, 14, 0, FX(0, 22, 24, 72), PAT(5)  },
    { "DOUBLE PENDULUM", { 5, 112, 118, 106,  68,  12,  34, 114 }, {  2, 94,  58, 78 }, 18, 0, FX(0, 26, 32, 80), PAT(7)  },
    { "DUFFING BASS",    { 0,  94,  88,  32,  16,  52,   0,  20 }, {  0, 72,  74, 24 }, 28, 1, FX(6,  6,  4, 20), PAT(2)  },
    { "DUFFING HARP",    { 0,  68,  26,  62,  78,  12,   0,  96 }, {  0, 88,   0, 74 }, 18, 0, FX(0, 24, 30, 74), PAT(7)  },
    { "DUFFING PITCH",   { 0, 124, 122,  24,  42,  16,   0,  76 }, {  0, 78,   0, 52 }, 22, 0, FX(2, 18, 24, 62), PAT(6)  },
    { "ELASTIC STRING",  { 0,  52,  58,  74,  54,  28,  48,  84 }, {  6, 90,  86, 56 }, 18, 0, FX(0, 18, 22, 58), PAT(6)  },
    { "FLUX CORE LEAD",  { 3, 104, 108,  46,  32,  22,  92,  62 }, {  0, 86, 108, 42 }, 24, 1, FX(4, 16, 22, 46), PAT(4)  },
    { "GONG GLIDE",      { 1, 126, 124, 116,  84,   6,   0, 118 }, {  0, 98,   0, 98 }, 22, 0, FX(2, 26, 38, 90), PAT(5)  },
    { "HARMONIC 7-LIMIT",{ 0,  88,  44,  68,  98,  10,  22, 106 }, {  6, 92,  76, 76 }, 18, 0, FX(0, 24, 30, 78), PAT(7)  },
    { "HELMHOLTZ BELL",  { 2,  92,  48, 108, 112,   8,   0, 102 }, {  0, 92,   0, 82 }, 18, 0, FX(0, 22, 32, 78), PAT(7)  },
    { "IRON PENDULUM",   { 5, 120,  96,  92, 108,  20,  18, 108 }, {  0, 90,  34, 72 }, 22, 0, FX(4, 22, 28, 72), PAT(12) },
    { "MAGNETIC BRASS",  { 3,  78,  86,  58,  52,  32,  84,  74 }, { 12, 88, 112, 52 }, 20, 0, FX(2, 18, 18, 56), PAT(4)  },
    { "MAGNETIC COIL",   { 3, 116, 118,  82,  76,  14,  78,  96 }, {  6, 90, 100, 62 }, 22, 0, FX(4, 22, 24, 64), PAT(5)  },
    { "MAGNETIC SUB",    { 3,  42,  64,  18,   8,  62,  64,  16 }, {  0, 76, 102, 24 }, 20, 1, FX(6,  4,  2, 16), PAT(2)  },
    { "MEMBRANE THUMP",  { 2, 124,  92,  32,  12,  96,   0,  38 }, {  0, 48,   0, 18 }, 28, 0, FX(4,  6,  6, 26), PAT(12) },
    { "MICRO DUFFING BOW",{ 4,  74,  68,  64,  76,  16,  96,  98 }, { 28, 94, 118, 80 }, 16, 0, FX(0, 26, 26, 76), PAT(5)  },
    { "PASSIVE CELLO",   { 4,  44,  28,  48,  26,  34,  88,  76 }, { 32, 94, 116, 70 }, 14, 0, FX(0, 22, 18, 66), PAT(5)  },
    { "PASSIVE CHIME",   { 1,  84,  42,  78, 118,   6,   0, 112 }, {  0, 92,   0, 88 }, 16, 0, FX(0, 26, 38, 86), PAT(7)  },
    { "PENDULUM DRONE",  { 5,  48,  84, 112,  32,   8,  88, 116 }, { 40, 96, 122, 90 }, 16, 0, FX(0, 30, 34, 86), PAT(5)  },
    { "RESONANT TIMP",   { 2,  78,  46,  64,  22,  64,   0,  58 }, {  0, 68,   0, 40 }, 24, 0, FX(0, 14, 18, 54), PAT(12) },
    { "STEEL WIRE NL",   { 0, 118, 108,  68,  92,   8,   0,  98 }, {  0, 88,   0, 72 }, 20, 0, FX(2, 20, 28, 68), PAT(6)  },
    { "TEMPLE GONG PH",  { 1,  92,  82,  94,  42,   4,  22, 114 }, {  2, 98,   0, 96 }, 20, 0, FX(0, 28, 38, 90), PAT(5)  },
};

static const engine_t ENG_PORT_HAM = {
    .name       = "PORT-HAM",
    .page_title = { "HAMILTON", "COUPLING" },
    .edit = {
        { "SYSTEM", F_ENUM, 0, (int16_t)(PHM_N_SYS - 1u), 0, N_PHM_SYS, 0 },
        { "STRIKE", F_PCT,  0, 127, 72, 0, 0 },
        { "NONLIN", F_PCT,  0, 127, 68, 0, 0 },
        { "COUPLE", F_PCT,  0, 127, 56, 0, 0 },
        { "RATIO",  F_PCT,  0, 127, 48, 0, 0 },
        { "DAMP",   F_PCT,  0, 127, 24, 0, 0 },
        { "BOWDRV", F_PCT,  0, 127,  0, 0, 0 },
        { "SPREAD", F_PCT,  0, 127, 88, 0, 0 },
    },
    .presets  = PHM_PRESETS,
    .npresets = NELEM(PHM_PRESETS),
    .knob     = { P_E2, P_E3, P_E5, P_E6 },
    .poly     = PHM_POLY,
    .mem      = (uint16_t)sizeof(phm_mem_t),
    .note_on  = phm_note_on,
    .render   = phm_render,
};

#endif /* UNLEASHED_ENG_PORT_HAM_C */
