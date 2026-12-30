/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * #70 SPECTRA (ENG_SPECTRA, ENGI_SPECTRA = 70u) — Thin Felucca adapter over
 * the pure zero-GPL C11 kernel in firmware/src/fl_orig/kernels/spectra_sms_kernel.h.
 */
#ifndef UNLEASHED_ENG_SPECTRA_SMS_C
#define UNLEASHED_ENG_SPECTRA_SMS_C

#include "../ul_dsp_compat.h"
#include "ul_spectra_vis.h"
#include "../../fl_orig/kernels/spectra_sms_kernel.h"

#define SPECTRA_POLY 16u

_Static_assert((uint32_t)SPC_MODEL_N == (uint32_t)FL_SPC_MODEL_N, "SPECTRA model count mismatch");
_Static_assert((uint32_t)UL_SPECTRA_HARM_N == (uint32_t)FL_SPECTRA_HARM_N, "SPECTRA harm count mismatch");
_Static_assert((uint32_t)UL_SPECTRA_VIS_N == (uint32_t)FL_SPECTRA_VIS_N, "SPECTRA vis count mismatch");

typedef struct {
    fl_spectra_vst_t v[SPECTRA_POLY];
} spectra_mem_t;

#ifdef ENG_MEM_FITS
ENG_MEM_FITS("SPECTRA", sizeof(spectra_mem_t));
#else
_Static_assert(sizeof(spectra_mem_t) <= 34816u, "SPECTRA state over ENG_MEM_PART");
#endif

static void spectra_note_on(track_t *t, voice_t *v)
{
    uint32_t p = (uint32_t)(t - trk) % NPART;
    uint32_t vi = (uint32_t)(v - t->v);
    spectra_mem_t *sm = (spectra_mem_t *)ENG_MEM(p);
    int16_t params[8];
    uint32_t k, seed;
    fl_spectra_vis_out_t vo;

    if (vi >= SPECTRA_POLY)
        return;
    for (k = 0u; k < 8u; k++)
        params[k] = t->p[P_E0 + k];
    seed = (v->age * 2654435761u) ^ ((p + 1u) * 0x9E3779B9u) ^ ((vi + 1u) * 0x85EBCA6Bu) ^ 0x53504331u;

    if (vi == 0u) {
        memset(&vo, 0, sizeof vo);
        fl_spectra_note_on(&sm->v[vi], params, (float)FS, v->note, (uint8_t)v->vel, seed, &vo);
        ul_spectra_vis_t *sv = &ul_spectra_vis[p];
        for (k = 0u; k < UL_SPECTRA_VIS_N; k++)
            sv->part32[k] = vo.part32[k];
        for (k = 0u; k < 4u; k++)
            sv->band4[k] = vo.band4[k];
        sv->residual_lvl = vo.residual_lvl;
        sv->transient_spike = vo.transient_spike;
        sv->stretch_ratio = vo.stretch_ratio;
        sv->formant01 = vo.formant01;
        sv->odd_even01 = vo.odd_even01;
        sv->smear01 = vo.smear01;
        sv->model = vo.model;
        sv->active = vo.active;
    } else {
        fl_spectra_note_on(&sm->v[vi], params, (float)FS, v->note, (uint8_t)v->vel, seed, 0);
    }
}

static void spectra_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    uint32_t ti = (uint32_t)(t - trk) % NPART;
    uint32_t vi = (uint32_t)(v - t->v);
    spectra_mem_t *sm = (spectra_mem_t *)ENG_MEM(ti);
    const int16_t *p = t->p;
    int32_t *vside = ul_voice_side_ptr();
    float mid[CTL], side[CTL];
    fl_orig_voice_in_t in;
    fl_spectra_vis_out_t vo;
    uint32_t base_inc, i, k, seed;
    float fine_mul, dt_base, cutoff_mod, shape_mod, spread01;
    int has_stereo;

    if (vi >= SPECTRA_POLY || n == 0u || n > CTL)
        return;

    base_inc   = (m && m->inc) ? m->inc : 1u;
    fine_mul   = m ? (1.0f + (float)m->fine * (1.0f / 4096.0f)) : 1.0f;
    dt_base    = flm_clampf((float)base_inc * (1.0f / 4294967296.0f) * fine_mul, 1e-5f, 0.35f);
    cutoff_mod = m ? ((float)m->cutoff * (0.45f / 256.0f)) : 0.0f;
    shape_mod  = m ? ((float)(m->shape - (64 << 8)) * (0.45f / 256.0f)) : 0.0f;
    spread01   = (float)clamp(p[P_E7], 0, 127) * (1.0f / 127.0f);
    has_stereo = (spread01 > 0.01f);
    seed       = (v->age * 2654435761u) ^ ((ti + 1u) * 0x9E3779B9u) ^ ((vi + 1u) * 0x85EBCA6Bu) ^ 0x53504331u;

    memset(&in, 0, sizeof in);
    in.sample_rate = (float)FS;
    in.note        = v->note;
    in.vel_raw     = (float)v->vel;
    in.gate        = v->gate ? 1u : 0u;
    for (k = 0u; k < 8u; k++)
        in.p[k] = p[P_E0 + k];

    if (vi == 0u) {
        memset(&vo, 0, sizeof vo);
        fl_spectra_render_f32(&sm->v[vi], &in, dt_base, cutoff_mod, shape_mod, seed, &vo,
                              mid, has_stereo ? side : 0, n);
        ul_spectra_vis_t *sv = &ul_spectra_vis[ti % UL_VIS_NTRK];
        for (k = 0u; k < UL_SPECTRA_VIS_N; k++)
            sv->part32[k] = vo.part32[k];
        for (k = 0u; k < 4u; k++)
            sv->band4[k] = vo.band4[k];
        sv->residual_lvl = vo.residual_lvl;
        sv->transient_spike = vo.transient_spike;
        sv->stretch_ratio = vo.stretch_ratio;
        sv->formant01 = vo.formant01;
        sv->odd_even01 = vo.odd_even01;
        sv->smear01 = vo.smear01;
        sv->model = vo.model;
        sv->active = vo.active;
    } else {
        fl_spectra_render_f32(&sm->v[vi], &in, dt_base, cutoff_mod, shape_mod, seed, 0,
                              mid, has_stereo ? side : 0, n);
    }

    for (i = 0u; i < n; i++) {
        out[i] += voice_amp((int32_t)(mid[i] * 33000.0f), m, i);
        if (has_stereo)
            vside[i] = voice_amp((int32_t)(side[i] * 33000.0f), m, i);
    }
    if (has_stereo)
        ul_voice_side_commit();
}

/* 30 Curated, Level-Matched Factory Presets (ZERO "INIT"):
 * {MODEL, FORMANT, STRETCH, ODD/EVN, SMEAR, NOISE, TRANSNT, SPREAD}, {A,D,S,R}, fenv, mono, FX, PAT */
static const preset_t SPECTRA_PRESETS[] = {
    { "CELLO SMS",    { SPC_CELLO,  52,  6, 58, 22, 28, 48, 42 }, { 24, 92, 118, 66 }, 14, 0, FX(0, 28, 22, 64), PAT(5)  },
    { "FLUTE CHIFF",  { SPC_FLUTE,  58,  0, 82, 16, 46, 68, 38 }, { 12, 88, 114, 58 }, 16, 0, FX(0, 26, 28, 68), PAT(4)  },
    { "SPECTRAL BRASS",  { SPC_BRASS,  64,  4, 48, 18, 22, 64, 36 }, {  8, 86, 114, 46 }, 24, 0, FX(4, 22, 18, 50), PAT(4)  },
    { "CHOIR FORMANT", { SPC_CHOIR,  48,  2, 62, 34, 32, 24, 68 }, { 34, 94, 120, 78 }, 12, 0, FX(0, 40, 32, 74), PAT(5)  },
    { "STRETCH BELL", { SPC_BELL,   72, 48, 66, 28, 18, 76, 64 }, {  0, 96,  86, 76 }, 18, 0, FX(0, 28, 40, 74), PAT(7)  },
    { "GLASS RESONATOR",   { SPC_GLASS,  78, 36, 74, 32, 24, 82, 72 }, {  0, 94,  82, 74 }, 16, 0, FX(0, 32, 42, 78), PAT(7)  },
    { "BARITONE BOW", { SPC_CELLO,  36,  4, 44, 18, 24, 54, 32 }, { 20, 90, 116, 60 }, 16, 0, FX(2, 24, 18, 56), PAT(5)  },
    { "AIRY PANPIPE", { SPC_FLUTE,  46,  2, 92, 24, 62, 72, 54 }, { 10, 86, 112, 62 }, 14, 0, FX(0, 30, 34, 72), PAT(4)  },

    { "HORN SWELL",   { SPC_BRASS,  50,  2, 40, 24, 18, 38, 48 }, { 32, 92, 118, 68 }, 18, 0, FX(0, 32, 24, 64), PAT(5)  },
    { "SOPRANO CHOIR AHH",  { SPC_CHOIR,  62,  0, 56, 38, 28, 28, 74 }, { 28, 92, 118, 74 }, 14, 0, FX(0, 36, 30, 72), PAT(5)  },
    { "INHARMONIC CHIME", { SPC_BELL,   84, 64, 78, 36, 14, 84, 76 }, {  0, 94,  80, 78 }, 16, 0, FX(0, 30, 44, 78), PAT(7)  },
    { "CRYSTAL BOWL", { SPC_GLASS,  66, 22, 68, 48, 20, 52, 82 }, { 18, 96, 108, 86 }, 12, 0, FX(0, 42, 38, 82), PAT(5)  },
    { "ODD CLARINET", { SPC_FLUTE,  54,  0,114, 14, 34, 56, 34 }, {  6, 86, 114, 48 }, 20, 0, FX(2, 22, 24, 54), PAT(4)  },
    { "EVEN ORGAN",   { SPC_CHOIR,  42,  0, 14, 16, 16, 32, 44 }, {  2, 84, 116, 42 }, 18, 0, FX(0, 28, 20, 52), PAT(5)  },
    { "SPECTRAL SMEAR PAD",    { SPC_CELLO,  56, 14, 64, 96, 38, 16, 88 }, { 44, 96, 122, 88 }, 12, 0, FX(0, 46, 38, 84), PAT(5)  },
    { "STOCHASTIC BREATH", { SPC_CHOIR,  68,  8, 72, 58, 78, 42, 76 }, { 26, 92, 116, 76 }, 14, 0, FX(0, 38, 36, 78), PAT(5)  },

    { "TROMBONE SPECTRAL", { SPC_BRASS,  38,  4, 36, 14, 26, 74, 28 }, {  6, 84, 114, 44 }, 26, 1, FX(6, 18, 16, 42), PAT(2)  },
    { "METALLIC HIT", { SPC_BELL,   76, 82, 84, 24, 32, 98, 68 }, {  0, 92,  78, 68 }, 22, 0, FX(4, 22, 36, 66), PAT(12) },
    { "SHATTERED GLASS", { SPC_GLASS,  92, 54, 92, 42, 38, 96, 84 }, {  0, 92,  78, 72 }, 20, 0, FX(0, 30, 44, 78), PAT(7)  },
    { "CELLO BASS",   { SPC_CELLO,  28,  0, 52, 12, 22, 58, 18 }, {  4, 82, 116, 36 }, 24, 1, FX(6, 12, 12, 28), PAT(2)  },
    { "GHOST VOWEL",  { SPC_CHOIR,  32, 18, 86, 88, 52, 18, 92 }, { 42, 96, 120, 88 }, 12, 0, FX(0, 44, 42, 86), PAT(5)  },
    { "CYBER REED",   { SPC_BRASS,  82, 12, 98, 28, 36, 78, 52 }, {  2, 82, 108, 40 }, 28, 1, FX(8, 20, 26, 48), PAT(6)  },
    { "ICE HARP",     { SPC_GLASS,  60, 16, 62, 20, 16, 86, 64 }, {  0, 94,  80, 70 }, 18, 0, FX(0, 28, 36, 72), PAT(3)  },
    { "SOLO FLUTE",   { SPC_FLUTE,  64,  0, 76, 18, 42, 60, 26 }, { 14, 88, 116, 52 }, 16, 1, FX(0, 20, 28, 62), PAT(4)  },
    /* Folded standout ADDTV presets */
    { "DRAW ORGAN",   { SPC_CHOIR,  44,  0, 24, 12,  8, 36, 48 }, {  0, 64, 127, 45 },  8, 0, FX(0, 26,  8, 28), PAT(5)  },
    { "PLUCK HARP",   { SPC_GLASS,  68, 18, 72, 20, 14, 78, 56 }, {  0, 76,  14, 40 }, 18, 0, FX(8, 20, 40, 34), PAT(3)  },
    { "SOLAR PAD",    { SPC_CELLO,  54, 10, 60, 74, 24, 22, 78 }, { 52, 88, 120, 92 }, 12, 0, FX(0, 52, 32, 84), PAT(5)  },
    { "INHARMONIC BELL",    { SPC_BELL,   74, 76, 92, 32, 18, 68, 66 }, {  0, 84,  18, 96 }, 14, 0, FX(6, 34, 30, 88), PAT(7)  },
    { "METAL CLANG",   { SPC_BELL,   88, 58, 98, 24, 34, 94, 62 }, {  2, 70,  30, 58 }, 22, 0, FX(24,12, 28, 44), PAT(1)  },
    { "QUANTUM PAD",   { SPC_CHOIR,  72, 28, 66, 68, 30, 28, 84 }, { 48, 84, 118, 88 }, 14, 0, FX(4, 54, 42, 86), PAT(5)  },
};

static const engine_t ENG_SPECTRA = {
    .name       = "SPECTRA",
    .page_title = { "SPECTR", "SMS" },
    .edit = {
        { "MODEL",   F_ENUM,   0, SPC_MODEL_N - 1,  0, N_SPECTRA_MODEL, 0 },
        { "FORMANT", F_CUTOFF, 0, 127,             54, 0,               0 },
        { "STRETCH", F_PCT,    0, 127,             10, 0,               0 },
        { "ODD/EVN", F_PCT,    0, 127,             64, 0,               0 },
        { "SMEAR",   F_PCT,    0, 127,             22, 0,               0 },
        { "NOISE",   F_PCT,    0, 127,             30, 0,               0 },
        { "TRANSNT", F_PCT,    0, 127,             52, 0,               0 },
        { "SPREAD",  F_PCT,    0, 127,             44, 0,               0 },
    },
    .presets  = SPECTRA_PRESETS,
    .npresets = NELEM(SPECTRA_PRESETS),
    .knob     = { P_E1, P_E2, P_E3, P_E5 },
    .poly     = SPECTRA_POLY,
    .mem      = (uint16_t)sizeof(spectra_mem_t),
    .keep     = 0u,
    .note_on  = spectra_note_on,
    .render   = spectra_render,
};

#endif /* UNLEASHED_ENG_SPECTRA_SMS_C */
