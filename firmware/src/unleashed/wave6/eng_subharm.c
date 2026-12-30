/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * #75 SUBHARM (ENG_SUBHARM, ENGI_SUBHARM = 75u) — thin Felucca adapter
 * delegating pure C11 subharmonic synthesis to
 * firmware/src/fl_orig/kernels/subharm_kernel.h. */
#ifndef UNLEASHED_ENG_SUBHARM_C
#define UNLEASHED_ENG_SUBHARM_C

#include "../dsp_float.h"
#include "../../fl_simd.h"
#include "../ul_vapro_wdf.h"
#include "../ul_dsp_compat.h"
#include "../../fl_orig/kernels/subharm_kernel.h"

#ifndef ENGI_SUBHARM
#define ENGI_SUBHARM 75u
#endif

#define SH_MIX_N          FL_SH_MIX_N
#define SH_SUB_N          FL_SH_SUB_N
#define SH_DIV_RATIOS     FL_SH_DIV_RATIOS
#define N_SUBHARM_PRESETS 38u

static const char *const N_SH_DIV_SET[SH_MIX_N] = {
    "OCT+5TH", "UND MAJ", "UND MIN", "SUB 248",
    "PELOG",   "SLENDRO", "BHAIRAV", "JUST 4",
    "POLY 35", "POLY 57", "BELL 7",  "CHORAL",
    "CATHDRL", "KOTO 5",  "SUS 4",   "DARK 16"
};

typedef fl_subharm_cfg_t subharm_trk_cfg_t;
typedef fl_subharm_vst_t subharm_vst_t;

static subharm_trk_cfg_t subharm_trk_cfg[NTRK];

static void ul_subharm_reset(uint32_t ti)
{
    uint32_t t = ti % NTRK;
    subharm_trk_cfg[t].custom_en = 0u;
    subharm_trk_cfg[t].div[0] = 2u; subharm_trk_cfg[t].div[1] = 3u;
    subharm_trk_cfg[t].div[2] = 4u; subharm_trk_cfg[t].div[3] = 6u;
    subharm_trk_cfg[t].lvl[0] = 100u; subharm_trk_cfg[t].lvl[1] = 100u;
    subharm_trk_cfg[t].lvl[2] = 100u; subharm_trk_cfg[t].lvl[3] = 100u;
}

static void ul_subharm_set_cfg(uint32_t ti, uint8_t en, const uint8_t div4[4], const uint8_t lvl4[4])
{
    uint32_t t = ti % NTRK;
    subharm_trk_cfg[t].custom_en = en ? 1u : 0u;
    if (div4) {
        for (uint32_t k = 0u; k < SH_SUB_N; k++) {
            uint8_t d = div4[k];
            subharm_trk_cfg[t].div[k] = d < 1u ? 1u : (d > 16u ? 16u : d);
        }
    }
    if (lvl4) {
        for (uint32_t k = 0u; k < SH_SUB_N; k++)
            subharm_trk_cfg[t].lvl[k] = lvl4[k] > 127u ? 127u : lvl4[k];
    }
}

typedef struct {
    subharm_vst_t v[NVOICE];
} subharm_part_t;

#ifdef ENG_MEM_FITS
ENG_MEM_FITS("SUBHARM", sizeof(subharm_part_t));
#else
_Static_assert(sizeof(subharm_part_t) <= 16384u, "SUBHARM state over 16384 B");
#endif

static void subharm_note_on(track_t *t, voice_t *v)
{
    uint32_t ti = (uint32_t)(t - trk);
    uint32_t vi = (uint32_t)(v - t->v);
    if (ti >= NPART) ti %= NPART;
    if (vi >= NVOICE) return;
    subharm_part_t *pm = (subharm_part_t *)ENG_MEM(ti);
    int16_t pp[8];
    for (int k = 0; k < 8; k++) pp[k] = t->p[P_E0 + k];
    fl_subharm_note_on(&pm->v[vi], pp, vi, (uint8_t)v->vel);
}

static void subharm_render_f32(track_t *t, voice_t *v, float *out_l, float *out_r, uint32_t n, const vmod_t *m)
{
    uint32_t ti = (uint32_t)(t - trk);
    uint32_t vi = (uint32_t)(v - t->v);
    if (!out_l || !out_r || n == 0u || n > CTL || vi >= NVOICE) return;
    if (ti >= NPART) ti %= NPART;
    subharm_part_t *pm = (subharm_part_t *)ENG_MEM(ti);
    subharm_vst_t *vs = &pm->v[vi];
    if (!vs->inited) subharm_note_on(t, v);

    int16_t pp[8];
    for (int k = 0; k < 8; k++) pp[k] = t->p[P_E0 + k];
    float at01 = (float)clamp((int)t->at, 0, 127) * (1.0f / 127.0f);
    float mw01 = (float)clamp((int)t->mw, 0, 127) * (1.0f / 127.0f);
    float cut_mod = m ? ((float)m->cutoff * (1.0f / (127.0f * 256.0f))) : 0.0f;
    float shp_mod = m ? ((float)(m->shape - (64 << 8)) * (0.55f / 16384.0f)) : 0.0f;

    uint32_t inc;
    if (m && m->inc) inc = m->inc;
    else inc = pitch_inc((uint32_t)(m ? clamp(m->pitch16, 0, 2047) : clamp(v->pitch_cur, 0, 2047)));
    if (m && m->fine) inc += (uint32_t)((int32_t)(inc >> 12) * m->fine);
    if (inc == 0u) inc = 1u;

    float dt = (float)inc * (1.0f / 4294967296.0f);
    float pan01 = 0.5f + (float)clamp(t->p[P_PAN], -64, 63) * (0.45f / 64.0f);
    float a0 = m ? ((float)m->amp0 * (1.0f / 32768.0f)) : 1.0f;
    float a1 = m ? ((float)m->amp1 * (1.0f / 32768.0f)) : 1.0f;
    fl_subharm_render_f32(vs, &subharm_trk_cfg[ti % NTRK], pp, (float)FS, dt,
                          at01, mw01, cut_mod, shp_mod, pan01,
                          (uint8_t)(t->p[P_VOICE] == V_MONO ? 1u : 0u),
                          a0, a1, (float)VOICE_FS * (1.0f / 32768.0f), out_l, out_r, n);
}

static void subharm_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    float fl[CTL], fr[CTL];
    int32_t *vside = ul_voice_side_ptr();
    int has_side = 0;
    if (!out || n == 0u || n > CTL) return;
    for (uint32_t i = 0u; i < n; i++) fl[i] = fr[i] = 0.0f;
    subharm_render_f32(t, v, fl, fr, n, m);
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

static const preset_t SUBHARM_PRESETS[N_SUBHARM_PRESETS] = {
    { "ACID SUBHARMONIC", {  86,  1,  58,  98,  98,  14,  88,  36 }, {  0, 58,  20, 22 }, 48, 1, FX(8, 10, 24, 30), PAT(1) },
    { "BARITONE FORMANT", {  82,  2,  26,  62,  92,  42,  16,  52 }, { 14, 88, 112, 46 }, 24, 1, FX(0, 18, 22, 58), PAT(4) },
    { "BHAIRAV DRONE",    {  94,  6,  48,  88,  86,  78,  38,  78 }, { 22, 90, 118, 62 }, 22, 1, FX(2, 18, 30, 68), PAT(5) },
    { "BIRD CRY FORMANT", {  64,  7,  86, 118, 112,  94,  18,  48 }, {  4, 72,  68, 38 }, 42, 1, FX(0, 16, 32, 62), PAT(4) },
    { "BRONZE CHIME",     {  92, 10,  78, 116,  94, 104,  10, 108 }, {  0, 76,   0, 64 }, 26, 0, FX(0, 26, 38, 78), PAT(7) },
    { "CATHEDRAL PEDAL",  { 108,  3,  16,  38,  52,  20,  34,  44 }, { 16, 90, 118, 62 }, 14, 1, FX(2, 14, 18, 74), PAT(8) },
    { "CELLO UNDERTONE",  {  88,  0,  32,  68,  76,  18,  14,  66 }, { 28, 92, 116, 56 }, 18, 0, FX(0, 20, 24, 62), PAT(5) },
    { "CINEMA DRONE",     { 112, 15,  20,  46,  72,  34,  52, 104 }, { 42, 96, 122, 86 }, 18, 0, FX(4, 34, 36, 86), PAT(5) },
    { "CLEAN SUB SINE",   {  96,  3,  14,  28,  22,   0,   0,  12 }, {  0, 74, 116, 28 }, 10, 1, FX(4,  4,  0, 14), PAT(2) },
    { "CLOCKWORK PLUCK",  {  98,  8,  66, 102,  88,  98,  22,  92 }, {  0, 52,   0, 26 }, 38, 0, FX(0, 14, 34, 48), PAT(13) },
    { "CRYSTAL BELL",     {  86, 10,  94, 124, 102,  84,   0, 112 }, {  0, 82,   0, 72 }, 22, 0, FX(0, 28, 42, 82), PAT(7) },
    { "DARK SUS 4",       {  94, 14,  28,  58,  72,  40,  38,  86 }, { 26, 92, 118, 68 }, 18, 0, FX(2, 28, 30, 74), PAT(5) },
    { "FORMANT PLUCK",    {  84,  8,  58,  94,  92,  48,  32,  72 }, {  0, 62,   0, 36 }, 40, 0, FX(0, 18, 28, 52), PAT(3) },
    { "GAMELAN SUB",      {  98,  5,  68, 104,  94,  76,  14, 102 }, {  0, 78,   0, 62 }, 24, 0, FX(0, 24, 36, 70), PAT(7) },
    { "GLASS TRAUTONIUM", {  78, 10,  78, 112,  88,  82,   6,  92 }, {  2, 80,  48, 58 }, 20, 0, FX(0, 24, 34, 70), PAT(6) },
    { "HOLLOW REED",      {  76,  2,  34,  64,  86, 108,  20,  54 }, {  8, 84, 114, 38 }, 22, 1, FX(0, 14, 24, 52), PAT(4) },
    { "INDUSTRIAL SUB",   { 102, 15,  38,  78,  96,  26, 108,  68 }, {  0, 76,  96, 30 }, 44, 1, FX(10, 12, 24, 38), PAT(1) },
    { "JUST FIFTHS",      {  88,  7,  48,  76,  56,  32,  12,  76 }, { 10, 88, 114, 48 }, 20, 0, FX(0, 22, 26, 58), PAT(6) },
    { "KOTO UNDERTONE",   {  84, 13,  56,  92,  74,  66,  26,  68 }, {  0, 60,   0, 42 }, 32, 0, FX(0, 16, 28, 52), PAT(3) },
    { "MIXTURE CHOIR",    {  94, 11,  36,  78,  92,  54,   8,  96 }, { 30, 92, 118, 68 }, 18, 0, FX(0, 26, 28, 72), PAT(5) },
    { "NASAL OBOE SUB",   {  72,  7,  52,  96, 104, 116,  16,  42 }, {  6, 82, 110, 34 }, 26, 1, FX(0, 12, 20, 46), PAT(4) },
    { "ORGAN MIXTURE",    {  84, 12,  44,  78,  48,  46,  18,  64 }, {  2, 86, 118, 38 }, 14, 0, FX(0, 18, 16, 54), PAT(6) },
    { "PELOG SUB BELL",   {  92,  4,  72, 106,  96,  72,  10,  94 }, {  0, 74,   0, 58 }, 26, 0, FX(0, 22, 34, 68), PAT(7) },
    { "POLY RHYTHM",      { 104,  9,  60,  96,  84,  92,  28,  88 }, {  0, 66,  38, 32 }, 36, 0, FX(2, 18, 38, 54), PAT(13) },
    { "QUARTAL CHORD",    {  90, 14,  50,  86,  78,  58,  12, 102 }, { 18, 90, 112, 66 }, 20, 0, FX(0, 26, 32, 74), PAT(6) },
    { "SALA TRAUTONIUM",  {  82,  0,  48,  84,  78,  38,  22,  58 }, {  6, 86, 114, 42 }, 24, 1, FX(0, 14, 24, 54), PAT(4) },
    { "SLENDRO PAD",      {  90,  5,  46,  74,  76,  44,  10,  98 }, { 32, 92, 118, 76 }, 18, 0, FX(0, 34, 32, 76), PAT(5) },
    { "SOPRANO AH SUB",   {  78, 11,  62, 108, 108,  60,   6,  88 }, { 24, 92, 116, 68 }, 20, 0, FX(0, 28, 32, 76), PAT(5) },
    { "SUB HARP PLUCK",   {  88,  1,  54,  88,  82,  30,   8,  86 }, {  0, 68,   0, 50 }, 28, 0, FX(0, 22, 30, 64), PAT(3) },
    { "SUB PULSE",        {  96,  9,  36,  64,  76, 118,  48,  42 }, {  0, 68,  72, 26 }, 38, 1, FX(6, 10, 22, 32), PAT(2) },
    { "SUBHARMONICON",    {  96,  8,  52,  86,  78,  22,  36,  76 }, {  0, 72,  46, 30 }, 36, 0, FX(2, 16, 36, 52), PAT(13) },
    { "THUNDER SUB",      { 118, 15,  14,  34,  48,   8,  72,  32 }, {  2, 82, 108, 36 }, 30, 1, FX(8,  6,  8, 28), PAT(8) },
    { "TRAUTONIUM KEYS",  {  78,  0,  54,  86,  64,  52,  24,  66 }, {  0, 74,  56, 42 }, 22, 0, FX(0, 20, 24, 54), PAT(6) },
    { "TUBE TRAUTONIUM",  {  78,  0,  40,  72,  66,  28,  98,  48 }, {  4, 82, 112, 34 }, 26, 1, FX(8, 12, 18, 42), PAT(4) },
    { "UNDERTONE BASS",   {  88,  3,  24,  48,  58,  16,  54,  18 }, {  0, 72,  92, 26 }, 30, 1, FX(6,  8,  0, 18), PAT(2) },
    { "UNDERTONE MAJOR",  {  92,  1,  44,  76,  68,  36,  14,  82 }, { 14, 88, 114, 52 }, 20, 0, FX(0, 24, 24, 62), PAT(6) },
    { "VOCAL LEAD",       {  74,  2,  44,  88,  98,  62,  18,  52 }, {  6, 84, 114, 40 }, 26, 1, FX(2, 18, 26, 56), PAT(4) },
    { "VOWEL CHOIR",      {  88, 11,  30,  82, 102,  58,  10,  94 }, { 28, 92, 118, 70 }, 20, 0, FX(0, 30, 28, 74), PAT(5) }
};

static const char *const SUBHARM_CAT[N_SUBHARM_PRESETS] = {
    "BASS",  "VOCAL", "FX",    "FX",    "KEYS",  "BASS",  "STRING","PAD",
    "BASS",  "PLUCK", "KEYS",  "PAD",   "PLUCK", "PLUCK", "KEYS",  "LEAD",
    "BASS",  "KEYS",  "PLUCK", "VOCAL", "LEAD",  "ORGAN", "PLUCK", "SEQ",
    "CHORD", "LEAD",  "PAD",   "VOCAL", "PLUCK", "BASS",  "SEQ",   "BASS",
    "KEYS",  "LEAD",  "BASS",  "PAD",   "VOCAL", "VOCAL"
};
_Static_assert(NELEM(SUBHARM_CAT) == NELEM(SUBHARM_PRESETS), "SUBHARM_CAT matches presets");

static const engine_t ENG_SUBHARM = {
    .name       = "SUBHARM",
    .page_title = { "SUBHARM", "FORMANT" },
    .edit = {
        { "SUB MIX",  F_PCT,    0, 127,           84, 0,            0 },
        { "DIV SET",  F_ENUM,   0, SH_MIX_N - 1,   0, N_SH_DIV_SET, 0 },
        { "FORMNT 1", F_CUTOFF, 0, 127,           52, 0,            0 },
        { "FORMNT 2", F_CUTOFF, 0, 127,           78, 0,            0 },
        { "RESO",     F_PCT,    0, 127,           58, 0,            0 },
        { "WAVEFORM", F_PCT,    0, 127,           36, 0,            0 },
        { "DRIVE",    F_PCT,    0, 127,           32, 0,            0 },
        { "SPREAD",   F_PCT,    0, 127,           64, 0,            0 },
    },
    .presets  = SUBHARM_PRESETS,
    .npresets = NELEM(SUBHARM_PRESETS),
    .knob     = { P_E0, P_E2, P_E3, P_E1 },
    .poly     = NVOICE,
    .mem      = (uint16_t)sizeof(subharm_part_t),
    .keep     = 0u,
    .note_on  = subharm_note_on,
    .render   = subharm_render,
};

#endif /* UNLEASHED_ENG_SUBHARM_C */
