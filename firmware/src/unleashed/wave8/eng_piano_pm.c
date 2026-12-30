/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * #89 PIANO-PM (ENG_PIANO_PM, ENGI_PIANO_PM = 89u) — thin Felucca adapter
 * delegating pure C11 stiff-string physical modeling to
 * firmware/src/fl_orig/kernels/piano_pm_kernel.h. */
#ifndef UNLEASHED_ENG_PIANO_PM_C
#define UNLEASHED_ENG_PIANO_PM_C

#include "../ul_dsp_compat.h"
#include "../../fl_simd.h"
#include "../../fl_orig/kernels/piano_pm_kernel.h"

#ifndef ENGI_PIANO_PM
#define ENGI_PIANO_PM 89u
#endif

#define PPM_POLY      8u
#define PPM_STRINGS   FL_PPM_STRINGS
#define PPM_DL_LEN    FL_PPM_DL_LEN
#define PPM_DL_MASK   FL_PPM_DL_MASK
#define PPM_N_PRESETS 26u

static const char *const N_PPM_MODEL[] = {
    "GRAND", "UPRGHT", "FELT", "PREP", "TACK", "TINE", 0
};

static float ppm_dl[NPART][PPM_POLY][PPM_STRINGS][PPM_DL_LEN] __attribute__((section(".pool")));

typedef fl_ppm_voice_t ppm_voice_t;

typedef struct {
    ppm_voice_t v[PPM_POLY];
} piano_pm_mem_t;

ENG_MEM_FITS("PIANO-PM", sizeof(piano_pm_mem_t));
_Static_assert(sizeof(piano_pm_mem_t) <= 34816u, "PIANO-PM state over ENG_MEM_PART");

static void ppm_note_on(track_t *t, voice_t *v)
{
    uint32_t p = (uint32_t)(t - trk);
    uint32_t vi = (uint32_t)(v - t->v) % PPM_POLY;
    if (p >= NPART) return;
    piano_pm_mem_t *mem = (piano_pm_mem_t *)ENG_MEM(p);
    int16_t pp[8];
    for (int k = 0; k < 8; k++) pp[k] = t->p[P_E0 + k];
    fl_ppm_note_on(&mem->v[vi], ppm_dl[p][vi], pp, (float)FS,
                   (uint8_t)v->note, (uint8_t)(v->vel ? v->vel : 100u));
}

static void piano_pm_render_f32(track_t *t, voice_t *v, float *out_l, float *out_r, uint32_t n, const vmod_t *m)
{
    uint32_t p = (uint32_t)(t - trk);
    uint32_t vi = (uint32_t)(v - t->v) % PPM_POLY;
    if (p >= NPART || !out_l || !out_r || n == 0u || n > CTL) return;
    piano_pm_mem_t *mem = (piano_pm_mem_t *)ENG_MEM(p);
    ppm_voice_t *vs = &mem->v[vi];
    if (!vs->active) return;

    float f0 = vs->f0;
    if (m && m->inc > 0u) {
        float tgt = (float)m->inc * ((float)FS / 4294967296.0f);
        if (tgt > 20.0f && tgt < 6000.0f) f0 = tgt;
    }
    float a0 = m ? ((float)m->amp0 * (1.0f / 32768.0f)) : 1.0f;
    float a1 = m ? ((float)m->amp1 * (1.0f / 32768.0f)) : a0;
    fl_orig_voice_in_t in;
    memset(&in, 0, sizeof(in));
    in.sample_rate = (float)FS;
    in.gate = (uint8_t)(v->gate ? 1u : 0u);
    for (int k = 0; k < 8; k++) in.p[k] = t->p[P_E0 + k];
    fl_ppm_render_f32(vs, ppm_dl[p][vi], &in, a0, a1, f0, out_l, out_r, n);
}

static void ppm_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    float fl[CTL], fr[CTL];
    uint32_t i;
    if (!out || n == 0u || n > CTL) return;
    memset(fl, 0, n * sizeof(float));
    memset(fr, 0, n * sizeof(float));
    piano_pm_render_f32(t, v, fl, fr, n, m);
    for (i = 0u; i < n; i++) {
        float mf = 0.5f * (fl[i] + fr[i]) * 32768.0f;
        out[i] += clamp((int32_t)mf, -32767, 32767);
    }
}

static const preset_t PPM_PRESETS[PPM_N_PRESETS] = {
    { "CONCERT GRAND",    { 0, 58, 42, 34, 66, 48, 28, 78 }, {  0, 94,  58, 62 }, 18, 0, FX(0, 14, 18, 56), PAT(3) },
    { "INTIMATE FELT",    { 2, 22, 30, 26, 72, 56, 42, 42 }, {  4, 92,  46, 68 }, 14, 0, FX(0, 12, 16, 64), PAT(5) },
    { "BRIGHT POP GRAND", { 0, 96, 48, 38, 58, 36, 22,108 }, {  0, 90,  64, 52 }, 22, 0, FX(0, 18, 22, 48), PAT(4) },
    { "WARM UPRIGHT",     { 1, 46, 52, 44, 78, 42, 38, 62 }, {  0, 88,  52, 54 }, 16, 0, FX(0, 14, 14, 48), PAT(6) },
    { "JAZZ CLUB GRAND",  { 0, 52, 38, 28, 62, 54, 34, 70 }, {  0, 92,  56, 58 }, 18, 0, FX(0, 16, 20, 62), PAT(3) },
    { "SALOON HONKY TONK",{ 1, 88, 62,118, 72, 32, 34, 96 }, {  0, 84,  48, 44 }, 20, 0, FX(2, 16, 18, 40), PAT(6) },
    { "TACK PIANO",       { 4,114, 58, 52, 54, 24, 42,116 }, {  0, 80,  36, 38 }, 24, 0, FX(2, 12, 16, 38), PAT(6) },
    { "PREPARED BOLT",    { 3, 98,108, 92, 84, 62, 26, 94 }, {  0, 96,  28, 72 }, 22, 0, FX(0, 18, 28, 68), PAT(12) },
    { "CINEMATIC SOFT",   { 2, 28, 34, 30, 82, 74, 36, 48 }, {  6, 98,  52, 84 }, 14, 0, FX(0, 22, 28, 82), PAT(5) },
    { "HARP GRAND",       { 0, 72, 22, 18, 74, 88, 18, 86 }, {  0, 96,  42, 78 }, 16, 0, FX(0, 18, 30, 76), PAT(7) },
    { "MODERN BALLAD",    { 0, 64, 40, 32, 68, 58, 26, 84 }, {  0, 94,  62, 66 }, 18, 0, FX(0, 20, 26, 68), PAT(3) },
    { "STUDIO GRAND",     { 0, 68, 44, 28, 60, 42, 30, 88 }, {  0, 92,  60, 56 }, 18, 0, FX(0, 12, 14, 42), PAT(4) },
    { "VINTAGE ELECTRO",  { 5, 76, 32, 42, 48, 30, 32, 92 }, {  0, 88,  66, 48 }, 20, 0, FX(2, 28, 24, 52), PAT(4) },
    { "DUSTY LOFI FELT",  { 2, 18, 58, 74, 76, 46, 52, 36 }, {  6, 88,  40, 60 }, 16, 0, FX(4, 20, 28, 66), PAT(5) },
    { "GLASS HAMMER",     { 5,112, 76, 22, 56, 64, 20,118 }, {  0, 94,  38, 74 }, 20, 0, FX(0, 24, 34, 78), PAT(7) },
    { "CRYSTAL GRAND",    { 0, 88, 66, 30, 62, 72, 18,112 }, {  0, 96,  44, 76 }, 18, 0, FX(0, 22, 30, 76), PAT(7) },
    { "DARK CHAMBER",     { 2, 36, 46, 36, 84, 60, 40, 44 }, {  4, 94,  48, 72 }, 16, 0, FX(0, 16, 24, 72), PAT(5) },
    { "ORCHESTRAL GRAND", { 0, 62, 44, 40, 78, 66, 24, 82 }, {  0, 96,  62, 70 }, 18, 0, FX(0, 20, 26, 78), PAT(3) },
    { "STAGE ROCK GRAND", { 0,104, 52, 44, 52, 28, 26,114 }, {  0, 88,  68, 48 }, 24, 0, FX(4, 14, 18, 42), PAT(4) },
    { "NEOCLASSICAL FELT",{ 2, 26, 28, 24, 80, 68, 38, 52 }, {  4, 96,  50, 76 }, 14, 0, FX(0, 18, 26, 78), PAT(5) },
    { "MUTED PALM PIANO", { 1, 34, 42, 28, 64, 14, 88, 46 }, {  0, 62,  16, 28 }, 20, 0, FX(0, 10, 16, 36), PAT(6) },
    { "RESONANT SOUNDING",{ 0, 48, 82, 48, 96,112, 14, 74 }, {  6, 98,  46, 88 }, 16, 0, FX(0, 26, 36, 86), PAT(5) },
    { "TOY CONCERT",      { 4,106, 94, 62, 46, 18, 58,118 }, {  0, 70,  18, 34 }, 22, 0, FX(0, 14, 20, 44), PAT(6) },
    { "METALLIC WIRE",    { 3,118,116, 78, 72, 70, 20,114 }, {  0, 96,  24, 80 }, 22, 0, FX(4, 22, 32, 74), PAT(12) },
    { "HONKY TONK ROCK",  { 1, 98, 68, 64, 58, 36, 30,108 }, {  0, 82,  54, 42 }, 26, 0, FX(6, 16, 14, 34), PAT(6) },
    { "ROCK BALLAD GRAND",{ 0, 74, 46, 32, 66, 60, 22, 92 }, {  0, 94,  64, 68 }, 20, 0, FX(2, 20, 26, 66), PAT(4) },
};

static uint32_t ppm_post(track_t *t, int32_t *out, uint32_t n)
{
    static float ppm_symp_bus[NPART][128];
    static uint8_t ppm_symp_wp[NPART];
    uint32_t p = (uint32_t)(t - trk) % NPART;
    if (n == 0u || n > CTL) return 0u;
    fl_ppm_symp_post_q15(ppm_symp_bus[p], &ppm_symp_wp[p], out, n, t->p[P_E5]);
    return 0u;
}

static const engine_t ENG_PIANO_PM = {
    .name       = "PIANO-PM",
    .page_title = { "PIANO-PM", "SOUNDBOARD" },
    .edit = {
        { "MODEL",  F_ENUM,   0,   5,  0, N_PPM_MODEL, 0 },
        { "HAMMER", F_PCT,    0, 127, 58, 0,           0 },
        { "STIFF",  F_PCT,    0, 127, 42, 0,           0 },
        { "UNISON", F_PCT,    0, 127, 34, 0,           0 },
        { "BODY",   F_PCT,    0, 127, 66, 0,           0 },
        { "SYMP",   F_PCT,    0, 127, 48, 0,           0 },
        { "DAMP",   F_PCT,    0, 127, 28, 0,           0 },
        { "TONE",   F_CUTOFF, 0, 127, 78, 0,           0 },
    },
    .presets  = PPM_PRESETS,
    .npresets = NELEM(PPM_PRESETS),
    .knob     = { P_E1, P_E2, P_E4, P_E7 },
    .poly     = PPM_POLY,
    .mem      = (uint16_t)sizeof(piano_pm_mem_t),
    .keep     = 0u,
    .note_on  = ppm_note_on,
    .render   = ppm_render,
    .post     = ppm_post,
};

#endif /* UNLEASHED_ENG_PIANO_PM_C */
