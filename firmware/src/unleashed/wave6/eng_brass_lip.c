/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * #74 BRASS-LIP (ENG_BRASS_LIP, ENGI_BRASS_LIP = 74u) — thin Felucca adapter
 * delegating pure C11 brass lip-reed waveguide synthesis to
 * firmware/src/fl_orig/kernels/brass_lip_kernel.h. */
#ifndef UNLEASHED_ENG_BRASS_LIP_C
#define UNLEASHED_ENG_BRASS_LIP_C

#include "../dsp_float.h"
#include "../ul_vapro_wdf.h"
#include "../ul_dsp_compat.h"
#include "../../fl_orig/kernels/brass_lip_kernel.h"

#ifndef ENGI_BRASS_LIP
#define ENGI_BRASS_LIP 74u
#endif

#if NVOICE < 8u
#define BL_POLY NVOICE
#else
#define BL_POLY 8u
#endif

#define BL_DL           FL_BL_DL
#define BL_HAAS         FL_BL_HAAS
#define N_BRASS_PRESETS 35u

enum {
    BL_MUTE_OPEN = FL_BL_MUTE_OPEN,
    BL_MUTE_STRAIGHT = FL_BL_MUTE_STRAIGHT,
    BL_MUTE_HARMON = FL_BL_MUTE_HARMON,
    BL_MUTE_CUP = FL_BL_MUTE_CUP,
    BL_MUTE_BUCKET = FL_BL_MUTE_BUCKET,
    BL_MUTE_PLUNGER = FL_BL_MUTE_PLUNGER,
    BL_MUTE_ALPHORN = FL_BL_MUTE_ALPHORN,
    BL_MUTE_DIDG = FL_BL_MUTE_DIDG,
    BL_MUTE_N = FL_BL_MUTE_N
};

static const char *const N_BL_MUTE[BL_MUTE_N] = {
    "OPEN", "STRAIGHT", "HARMON", "CUP", "BUCKET", "PLUNGER", "ALPHORN", "DIDG"
};

typedef fl_brass_lip_vst_t brass_lip_vst_t;

typedef struct {
    brass_lip_vst_t v[BL_POLY];
} brass_lip_part_t;

#ifdef ENG_MEM_FITS
ENG_MEM_FITS("BRASS-LIP", sizeof(brass_lip_part_t));
#else
_Static_assert(sizeof(brass_lip_part_t) <= 24576u, "BRASS-LIP state over 24576 B");
#endif

static void brass_lip_note_on(track_t *t, voice_t *v)
{
    uint32_t ti = (uint32_t)(t - trk);
    uint32_t vi = (uint32_t)(v - t->v);
    if (ti >= NPART) ti %= NPART;
    if (vi >= BL_POLY) return;
    brass_lip_part_t *pm = (brass_lip_part_t *)ENG_MEM(ti);
    int16_t pp[8];
    for (int k = 0; k < 8; k++) pp[k] = t->p[P_E0 + k];
    uint32_t inc = pitch_inc((uint32_t)clamp(v->pitch_cur, 0, 2047));
    if (inc == 0u) inc = 1u;
    float dt = (float)inc * (1.0f / 4294967296.0f);
    fl_brass_lip_note_on(&pm->v[vi], pp, vi, v->age, (uint8_t)v->vel, dt);
}

static void brass_lip_render_f32(track_t *t, voice_t *v, float *out_l, float *out_r, uint32_t n, const vmod_t *m)
{
    uint32_t ti = (uint32_t)(t - trk);
    uint32_t vi = (uint32_t)(v - t->v);
    if (!out_l || !out_r || n == 0u || n > CTL || vi >= BL_POLY) return;
    if (ti >= NPART) ti %= NPART;
    brass_lip_part_t *pm = (brass_lip_part_t *)ENG_MEM(ti);
    brass_lip_vst_t *vs = &pm->v[vi];
    if (!vs->inited) brass_lip_note_on(t, v);

    int16_t pp[8];
    for (int k = 0; k < 8; k++) pp[k] = t->p[P_E0 + k];
    float at01 = (float)clamp((int)t->at, 0, 127) * (1.0f / 127.0f);
    float mw01 = (float)clamp((int)t->mw, 0, 127) * (1.0f / 127.0f);
    float cut_mod = m ? ((float)m->cutoff * (1.0f / (127.0f * 256.0f))) : 0.0f;
    float shp_mod = m ? ((float)(m->shape - (64 << 8)) * (0.45f / 16384.0f)) : 0.0f;

    uint32_t inc;
    if (m && m->inc) inc = m->inc;
    else {
        int32_t p16 = m ? clamp(m->pitch16, 0, 2047) : clamp(v->pitch_cur, 0, 2047);
        inc = pitch_inc((uint32_t)p16);
    }
    if (m && m->fine) inc += (uint32_t)((int32_t)(inc >> 12) * m->fine);
    if (inc == 0u) inc = 1u;
    float dt_1x = (float)inc * (1.0f / 4294967296.0f);
    float env_q15 = m ? ((float)m->envq15 * (1.0f / 32768.0f)) : 1.0f;
    if (env_q15 < 0.0f) env_q15 = 0.0f;
    if (env_q15 > 1.0f) env_q15 = 1.0f;
    float a0 = m ? ((float)m->amp0 * (1.0f / 32768.0f)) : 1.0f;
    float a1 = m ? ((float)m->amp1 * (1.0f / 32768.0f)) : 1.0f;
    fl_brass_lip_render_f32(vs, pp, (float)FS, vi, dt_1x, at01, mw01, cut_mod, shp_mod,
                            env_q15, (uint8_t)(v->gate ? 1u : 0u),
                            (float)clamp(t->p[P_PAN], -64, 63),
                            (uint8_t)(t->p[P_VOICE] == V_MONO ? 1u : 0u),
                            a0, a1, (float)VOICE_FS * (1.0f / 32768.0f), out_l, out_r, n);
}

static void brass_lip_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    float fl[CTL], fr[CTL];
    int32_t *vside = ul_voice_side_ptr();
    int has_side = 0;
    if (!out || n == 0u || n > CTL) return;
    for (uint32_t i = 0u; i < n; i++) fl[i] = fr[i] = 0.0f;
    brass_lip_render_f32(t, v, fl, fr, n, m);
    for (uint32_t i = 0u; i < n; i++) {
        float mid  = 0.5f * (fl[i] + fr[i]);
        float side = 0.5f * (fr[i] - fl[i]);
        out[i] += (int32_t)(mid * 32768.0f + (mid >= 0.0f ? 0.5f : -0.5f));
        if (vside) {
            int32_t ss = (int32_t)(side * 32768.0f + (side >= 0.0f ? 0.5f : -0.5f));
            vside[i] = ss;
            if (ss != 0) has_side = 1;
        }
    }
    if (has_side) ul_voice_side_commit();
}

static const preset_t BRASS_LIP_PRESETS[N_BRASS_PRESETS] = {
    { "FRENCH HORN",  {  84,  -6,  72,  68, BL_MUTE_OPEN,     22,  24,  68 }, { 14, 88, 118, 46 }, 22, 0, FX(0, 14, 24, 62), PAT(5) },
    { "SYMPHONIC TRUMPET", {  96,   8,  22,  98, BL_MUTE_OPEN,     26,  42,  54 }, {  4, 84, 114, 34 }, 26, 1, FX(0, 12, 20, 52), PAT(4) },
    { "MUTED JAZZ",   {  88,  10,  28,  84, BL_MUTE_HARMON,   32,  34,  44 }, {  4, 80, 110, 32 }, 28, 1, FX(2, 10, 26, 48), PAT(4) },
    { "VELVET FLUGELHORN", {  78,  -8,  64,  62, BL_MUTE_CUP,      24,  18,  52 }, { 10, 86, 114, 42 }, 20, 1, FX(0, 16, 24, 54), PAT(4) },
    { "TROMBONE",     {  92,  -4,  42,  92, BL_MUTE_OPEN,     26,  42,  58 }, {  8, 86, 116, 38 }, 24, 0, FX(0, 14, 20, 54), PAT(6) },
    { "SYMPHONIC TUBA",    {  88, -22, 118,  42, BL_MUTE_BUCKET,   16,  14,  52 }, { 18, 90, 118, 48 }, 16, 1, FX(2,  8, 10, 38), PAT(8) },
    { "WAGNER TUBA",  {  86, -10,  78,  68, BL_MUTE_ALPHORN,  24,  28,  76 }, { 14, 88, 118, 52 }, 22, 0, FX(0, 18, 22, 66), PAT(5) },
    { "SERPENT BASS", {  80, -18, 102,  38, BL_MUTE_DIDG,     38,  34,  44 }, { 12, 86, 114, 40 }, 24, 1, FX(2, 12, 14, 44), PAT(8) },
    { "DUNGCHEN",     {  98, -22, 118,  58, BL_MUTE_ALPHORN,  46,  44,  88 }, { 24, 94, 120, 68 }, 18, 1, FX(4, 16, 32, 78), PAT(5) },
    { "SWISS ALPHORN", {  86,  -8,  76,  72, BL_MUTE_ALPHORN,  26,  24,  92 }, { 18, 92, 118, 64 }, 20, 0, FX(0, 18, 40, 82), PAT(5) },
    { "JEWISH SHOFAR", { 104,  14,  52, 104, BL_MUTE_OPEN,     54,  74,  76 }, {  6, 82, 112, 48 }, 28, 1, FX(4, 10, 34, 72), PAT(4) },
    { "DIDGERIDOO",   {  96, -24, 120,  78, BL_MUTE_DIDG,     68,  38,  52 }, { 12, 90, 120, 44 }, 26, 1, FX(2, 14, 22, 52), PAT(8) },
    { "CELTIC CARNYX", { 102,   6,  68,  92, BL_MUTE_OPEN,     48,  68,  78 }, { 10, 86, 116, 52 }, 28, 1, FX(6, 12, 28, 66), PAT(4) },
    { "BALKAN ZURLA", { 104,  18,  18, 112, BL_MUTE_STRAIGHT, 42,  76,  48 }, {  2, 80, 114, 30 }, 30, 1, FX(4, 10, 24, 48), PAT(13) },
    { "CONCH PUTUTO", {  90,  -4,  92,  76, BL_MUTE_ALPHORN,  58,  36,  84 }, { 16, 88, 116, 58 }, 22, 0, FX(0, 14, 36, 76), PAT(5) },
    { "STADIUM VUVUZELA", { 108,  12,  34, 108, BL_MUTE_STRAIGHT, 64,  88,  64 }, {  2, 82, 118, 32 }, 28, 0, FX(6, 22, 24, 58), PAT(4) },
    { "BRASS SECTION",   {  90,  -2,  56,  84, BL_MUTE_OPEN,     26,  34,  96 }, { 12, 90, 118, 48 }, 24, 0, FX(0, 34, 26, 72), PAT(6) },
    { "SYNTH BRASS",  {  94,   4,  38,  92, BL_MUTE_OPEN,     18,  48,  88 }, { 10, 88, 116, 46 }, 28, 0, FX(2, 38, 28, 64), PAT(6) },
    { "LIP SUB BASS", {  96, -32, 126,  32, BL_MUTE_BUCKET,   10,  18,  18 }, {  2, 80, 110, 28 }, 18, 1, FX(6,  6,  0, 18), PAT(2) },
    { "SCREAM LEAD",  { 112,  24,  14, 118, BL_MUTE_OPEN,     36,  96,  62 }, {  2, 82, 114, 34 }, 32, 1, FX(6, 18, 28, 56), PAT(4) },
    { "SUBHARMONIC HORN", { 100, -14,  84,  74, BL_MUTE_DIDG,     38,  62,  64 }, { 10, 86, 116, 44 }, 26, 0, FX(4, 16, 22, 54), PAT(6) },
    { "DARK CINEMA BRASS", {  96, -16,  96,  58, BL_MUTE_BUCKET,   30,  46, 104 }, { 22, 94, 120, 62 }, 24, 0, FX(4, 28, 34, 84), PAT(5) },
    { "PLUNGER WAH",  {  92,   4,  36,  88, BL_MUTE_PLUNGER,  32,  42,  46 }, {  6, 82, 112, 34 }, 34, 1, FX(2, 14, 22, 46), PAT(1) },
    { "BUCKET MUTE VELVET", {  80, -10,  70,  56, BL_MUTE_BUCKET,   22,  20,  54 }, { 12, 88, 116, 44 }, 18, 0, FX(0, 18, 22, 56), PAT(5) },
    { "STRAIGHT MUTE", {  94,  12,  20, 102, BL_MUTE_STRAIGHT, 28,  48,  48 }, {  4, 82, 112, 32 }, 26, 1, FX(0, 12, 20, 48), PAT(4) },
    { "OPHICLEIDE",   {  88, -14,  68,  78, BL_MUTE_CUP,      30,  46,  48 }, {  8, 84, 114, 38 }, 28, 1, FX(2, 10, 14, 42), PAT(8) },
    { "CHAVIN PUTUTU CONCH", {  96, -14, 104,  68, BL_MUTE_ALPHORN,  66,  48, 112 }, { 18, 92, 118, 66 }, 22, 1, FX(2, 16, 38, 86), PAT(5) },
    { "MOCHE CLAY TRUMPET",  {  92,   6,  48,  82, BL_MUTE_CUP,      44,  52,  54 }, {  6, 84, 114, 38 }, 24, 1, FX(2, 10, 22, 48), PAT(4) },
    { "TIWANAKU BONE HORN",  { 100,  16,  26, 106, BL_MUTE_STRAIGHT, 50,  78,  68 }, {  4, 82, 112, 42 }, 28, 1, FX(4, 12, 28, 60), PAT(4) },
    { "PARACAS SHELL CALL",  {  84,  -2,  80,  92, BL_MUTE_OPEN,     62,  32,  98 }, { 14, 90, 118, 60 }, 20, 0, FX(0, 24, 36, 78), PAT(5) },
    { "INCA QQUEPA CONCH",   { 106,  -8,  86,  94, BL_MUTE_DIDG,     54,  68,  88 }, {  6, 86, 116, 48 }, 26, 1, FX(4, 14, 30, 70), PAT(4) },
    { "WAQRAPUKU SPIRAL",    {  98,  10,  62,  88, BL_MUTE_HARMON,   48,  64,  94 }, {  8, 86, 116, 52 }, 26, 1, FX(2, 18, 34, 74), PAT(4) },
    { "ERKE GIANT HORN",     { 104, -26, 116,  52, BL_MUTE_BUCKET,   56,  44, 100 }, { 20, 92, 120, 64 }, 18, 1, FX(4, 14, 32, 76), PAT(8) },
    { "CLARIN CAJAMARCA",    { 108,  20,  16, 114, BL_MUTE_OPEN,     40,  84,  96 }, {  4, 84, 116, 46 }, 30, 1, FX(2, 16, 38, 76), PAT(4) },
    { "CITY POP HORN STAB",  { 112,   0,  30,  96, BL_MUTE_OPEN,     26,  76,  64 }, {  0, 48,  62, 18 }, 38, 0, FX(2, 22, 14, 34), PAT(6) }
};

static const char *const BRASS_LIP_CAT[] = {
    "BRASS", "BRASS", "BRASS", "BRASS", "BRASS", "BASS",  "BRASS", "BASS",
    "WIND",  "WIND",  "WIND",  "BASS",  "WIND",  "LEAD",  "WIND",  "BRASS",
    "PAD",   "PAD",   "BASS",  "LEAD",  "BRASS", "PAD",   "LEAD",  "BRASS",
    "BRASS", "BASS",
    "WIND",  "BRASS", "LEAD",  "PAD",   "BRASS",
    "BRASS", "BASS",  "LEAD", "BRASS"
};
_Static_assert(NELEM(BRASS_LIP_CAT) == NELEM(BRASS_LIP_PRESETS), "BRASS_LIP_CAT matches presets");

static const engine_t ENG_BRASS_LIP = {
    .name       = "BRASS-LIP",
    .page_title = { "LIP REED", "BORE/HALL" },
    .edit = {
        { "PRESSURE", F_PCT,    0, 127,           84, 0,         0 },
        { "LIP TENS", F_BIPCT,-64,  63,            0, 0,         0 },
        { "BORE SHP", F_PCT,    0, 127,           42, 0,         0 },
        { "BELL FLR", F_CUTOFF, 0, 127,           76, 0,         0 },
        { "MUTE",     F_ENUM,   0, BL_MUTE_N - 1,  0, N_BL_MUTE, 0 },
        { "BREATH",   F_PCT,    0, 127,           24, 0,         0 },
        { "OVERBLOW", F_PCT,    0, 127,           28, 0,         0 },
        { "HALL W",   F_PCT,    0, 127,           48, 0,         0 },
    },
    .presets  = BRASS_LIP_PRESETS,
    .npresets = NELEM(BRASS_LIP_PRESETS),
    .knob     = { P_E0, P_E3, P_E4, P_E6 },
    .poly     = BL_POLY,
    .mem      = (uint16_t)sizeof(brass_lip_part_t),
    .keep     = 0u,
    .note_on  = brass_lip_note_on,
    .render   = brass_lip_render,
};

#endif /* UNLEASHED_ENG_BRASS_LIP_C */
