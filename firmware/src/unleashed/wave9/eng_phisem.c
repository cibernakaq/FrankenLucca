/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * #92 PHISEM (ENG_PHISEM, ENGI_PHISEM = 92u) — v5.37
 * Clean-room Perry Cook Physically Informed Stochastic Event Modeling (CMJ 1997):
 *
 *   v5.37 Mathematical & DSP Overhaul:
 *     - Removed 176 Hz Poisson collision floor so DENS=0 produces pure discrete
 *       one-shot strikes (bamboo, glass, water drops, wood blocks) and higher DENS
 *       scales smoothly from sparse clicks to lush granular shakers/rainsticks.
 *     - Added Cook's 2nd envelope (sndLevel += energy; sndLevel *= snd_dec;
 *       exc = sndLevel * white_noise) for authentic micro-burst particle physics.
 *     - Replaced post-resonator pan-jumping (which caused broadband stereo AM crackle)
 *       with independent L/R 4-mode SIMD bandpass biquad banks (fl_simd.h).
 *     - True bandpass biquad H(z) = b0*(1 - z^-2) / (1 - c1*z^-1 - c2*z^-2) removes
 *       DC/sub rumble and unlocks BRIGHT control cleanly.
 *     - Live parameter & pitch-bend tracking in render + FS-invariant rates.
 *     - Redesigned 24 diverse ALL-CAPS EN presets (dry one-shots + shakers/rain/bells).
 *
 *   Zero heap, zero libm/Android/Win headers, native stereo float32 via ENG_RENDER_F32. */
#ifndef UNLEASHED_ENG_PHISEM_C
#define UNLEASHED_ENG_PHISEM_C

#include "../ul_dsp_compat.h"
#include "../../fl_orig/kernels/phisem_kernel.h"

#ifndef ENGI_PHISEM
#define ENGI_PHISEM 92u
#endif

#define PHS_POLY      8u
#define PHS_N_MDL     FL_PHS_N_MDL
#define PHS_N_PRESETS 24u

static const char *const N_PHS_MDL[] = {
    "MARACA", "CABASA", "RAINSTK", "BAMBOO", "SLEIGH", "SHARD", "GRAVEL", "TAMBOUR", 0
};

typedef struct {
    fl_phs_voice_t v[PHS_POLY];
} phs_mem_t;

ENG_MEM_FITS("PHISEM", sizeof(phs_mem_t));
_Static_assert(sizeof(phs_mem_t) <= 34816u, "PHISEM state over ENG_MEM_PART");

static void phs_note_on(track_t *t, voice_t *v)
{
    uint32_t p = (uint32_t)(t - trk);
    uint32_t vi = (uint32_t)(v - t->v) % PHS_POLY;
    if (p >= NPART) return;
    phs_mem_t *mem = (phs_mem_t *)ENG_MEM(p);
    int16_t params[8];
    uint32_t k;
    for (k = 0u; k < 8u; k++) params[k] = t->p[P_E0 + k];
    uint32_t seed = 0x91A7B35Du ^ ((uint32_t)v->note * 2654435761u) ^ (vi * 40503u + 1u) ^ (p * 12289u);
    fl_phs_note_on(&mem->v[vi], params, (float)FS, (uint8_t)v->note, (uint8_t)v->vel, seed);
}

static void phisem_render_f32(track_t *t, voice_t *v, float *out_l, float *out_r, uint32_t n, const vmod_t *m)
{
    uint32_t p = (uint32_t)(t - trk);
    uint32_t vi = (uint32_t)(v - t->v) % PHS_POLY;
    if (p >= NPART || !out_l || !out_r || n == 0u || n > CTL) return;
    phs_mem_t *mem = (phs_mem_t *)ENG_MEM(p);
    fl_phs_voice_t *vs = &mem->v[vi];
    if (!vs->active) return;

    float fs = (float)FS;
    float tgt = (m && m->inc > 0u) ? ((float)m->inc * (fs / 4294967296.0f)) : 0.0f;
    float cut_mod   = m ? ((float)m->cutoff * (1.0f / (127.0f * 256.0f))) : 0.0f;
    float shape_mod = m ? ((float)(m->shape - (64 << 8)) * (0.45f / 16384.0f)) : 0.0f;
    float a0 = m ? ((float)m->amp0 * (1.0f / 32768.0f)) : 1.0f;
    float a1 = m ? ((float)m->amp1 * (1.0f / 32768.0f)) : a0;
    uint32_t n_act = 0u, k;
    for (k = 0u; k < PHS_POLY; k++) {
        if (mem->v[k].active && (t->v[k].gate || t->v[k].env_out > 0 || t->v[k].env > 0))
            n_act++;
    }
    float poly_scl = (n_act > 1u) ? flm_rsqrtf(0.40f + 0.60f * (float)n_act) : 1.0f;

    fl_orig_voice_in_t in;
    memset(&in, 0, sizeof(in));
    in.sample_rate = fs;
    in.gate = v->gate ? 1u : 0u;
    for (k = 0u; k < 8u; k++) in.p[k] = t->p[P_E0 + k];

    fl_phs_render_f32(vs, &in, a0, a1, tgt, cut_mod, shape_mod, poly_scl, out_l, out_r, n);
}

static void phs_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    float fl[CTL], fr[CTL];
    uint32_t i;
    if (!out || n == 0u || n > CTL) return;
    memset(fl, 0, n * sizeof(float));
    memset(fr, 0, n * sizeof(float));
    phisem_render_f32(t, v, fl, fr, n, m);
    for (i = 0u; i < n; i++)
        out[i] += clamp((int32_t)(0.5f * (fl[i] + fr[i]) * 32768.0f), -32767, 32767);
}

/* 24 Diverse ALL-CAPS English Factory Presets (alphabetical: dry one-shots + shakers + rain + bells) */
static const preset_t PHS_PRESETS[PHS_N_PRESETS] = {
    { "BAMBOO CHIMES",   { 3,  26, 48, 16, 86,  78,  0, 102 }, { 0, 88,   0, 74 }, 10, 0, FX(0, 18, 28, 74), PAT(12) },
    { "BAMBOO DROP",     { 3,   0, 62,  8, 74,  72,  0,  86 }, { 0, 86,   0, 68 },  8, 0, FX(0, 16, 24, 62), PAT(12) },
    { "BROKEN GLASS",    { 5,  48, 36, 10, 112, 58,  0, 108 }, { 0, 80,   0, 58 }, 12, 0, FX(2, 16, 30, 76), PAT(12) },
    { "CABASA GROOVE",   { 1,  86, 56, 68,  88, 38, 44,  68 }, { 0, 68,  42, 24 }, 14, 0, FX(0,  8, 12, 34), PAT(12) },
    { "CAVE DRIPS",      { 3,  18, 92, 12,  52, 88, 16,  94 }, { 0, 96,   0, 82 }, 10, 0, FX(0, 26, 38, 88), PAT(7)  },
    { "CLAY POT HIT",    { 6,   0, 98, 26,  38, 62,  0,  42 }, { 0, 74,   0, 40 }, 16, 0, FX(0, 10, 14, 42), PAT(12) },
    { "CRYSTAL PING",    { 5,   0, 24,  6, 120, 84,  0,  96 }, { 0, 92,   0, 84 },  8, 0, FX(0, 28, 38, 86), PAT(7)  },
    { "DESERT GRAVEL",   { 6,  64, 72, 74,  52, 58, 56,  86 }, { 0, 78,  68, 42 }, 16, 0, FX(2, 12, 16, 42), PAT(12) },
    { "FROST BELLS",     { 4,  32, 22,  8, 114, 88, 20, 104 }, { 0, 94,   0, 80 }, 10, 0, FX(0, 24, 34, 84), PAT(7)  },
    { "GOURD MARACA",    { 0,  78, 54, 62,  74, 24,  0,  58 }, { 0, 56,   0, 18 }, 12, 0, FX(0,  6,  8, 26), PAT(12) },
    { "ICE SHOWER",      { 5,  88, 18, 12, 118, 80, 72, 112 }, { 2, 90,  80, 72 }, 10, 0, FX(0, 26, 36, 82), PAT(7)  },
    { "JUNGLE SHAKER",   { 0, 102, 42, 48,  88, 46, 68,  92 }, { 0, 74,  72, 34 }, 12, 0, FX(0, 10, 16, 40), PAT(12) },
    { "METAL RAIN",      { 7,  72, 34, 18, 102, 86, 76,  98 }, { 4, 92,  84, 70 }, 12, 0, FX(0, 20, 28, 74), PAT(7)  },
    { "MONSOON STICK",   { 2,  94, 66, 34,  76, 98, 92, 104 }, { 8, 98,  98, 80 },  8, 0, FX(0, 22, 30, 80), PAT(5)  },
    { "PORCELAIN WIND",  { 3,  38, 30, 10, 106, 90, 52, 106 }, { 4, 96,  62, 78 }, 10, 0, FX(0, 26, 36, 82), PAT(7)  },
    { "RAIN ON TIN",     { 7,  82, 42, 30,  94, 78, 82,  94 }, { 2, 90,  88, 62 }, 12, 0, FX(0, 18, 26, 68), PAT(5)  },
    { "RAINSTICK LONG",  { 2,  62, 78, 24,  68, 96, 84,  96 }, { 6, 98,  92, 82 },  8, 0, FX(0, 24, 32, 82), PAT(5)  },
    { "SAND SHAKER",     { 6, 118, 26, 70,  84, 38, 62,  76 }, { 0, 72,  66, 30 }, 14, 0, FX(0,  8, 12, 36), PAT(12) },
    { "SHARP TAMBOUR",   { 7,  52, 44, 24, 108, 34,  0,  72 }, { 0, 62,   0, 28 }, 14, 0, FX(0, 10, 14, 38), PAT(12) },
    { "SLEIGH BELLS",    { 4,  74, 38, 14, 104, 52, 32,  90 }, { 0, 74,  34, 48 }, 10, 0, FX(0, 16, 22, 60), PAT(12) },
    { "SOFT MARACA",     { 0,  62, 70, 78,  54, 20,  0,  52 }, { 0, 50,   0, 16 }, 10, 0, FX(0,  6,  8, 22), PAT(12) },
    { "TEMPLE WIND",     { 3,  24, 74, 16,  72, 94, 78, 102 }, { 8, 98,  88, 84 }, 10, 0, FX(0, 26, 36, 86), PAT(5)  },
    { "WINTER CHIME",    { 4,   0, 18,  8, 124, 92,  0, 108 }, { 0, 94,   0, 86 }, 10, 0, FX(0, 26, 38, 86), PAT(7)  },
    { "WOOD BLOCK",      { 3,   0, 84, 46,  62, 28,  0,  46 }, { 0, 52,   0, 22 }, 14, 0, FX(0,  8, 12, 32), PAT(12) },
};

static const engine_t ENG_PHISEM = {
    .name       = "PHISEM",
    .page_title = { "PARTICLES", "RESONATOR" },
    .edit = {
        { "MODEL",  F_ENUM, 0, (int16_t)(PHS_N_MDL - 1u), 0, N_PHS_MDL, 0 },
        { "DENS",   F_PCT,  0, 127, 48, 0, 0 },
        { "SIZE",   F_PCT,  0, 127, 50, 0, 0 },
        { "DAMP",   F_PCT,  0, 127, 28, 0, 0 },
        { "BRIGHT", F_PCT,  0, 127, 86, 0, 0 },
        { "DECAY",  F_PCT,  0, 127, 64, 0, 0 },
        { "SHAKE",  F_PCT,  0, 127, 24, 0, 0 },
        { "SPREAD", F_PCT,  0, 127, 86, 0, 0 },
    },
    .presets  = PHS_PRESETS,
    .npresets = NELEM(PHS_PRESETS),
    .knob     = { P_E1, P_E2, P_E3, P_E6 },
    .poly     = PHS_POLY,
    .mem      = (uint16_t)sizeof(phs_mem_t),
    .note_on  = phs_note_on,
    .render   = phs_render,
};

#endif /* UNLEASHED_ENG_PHISEM_C */
