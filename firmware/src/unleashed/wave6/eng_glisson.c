/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * #78 GLISSON (ENG_GLISSON, ENGI_GLISSON = 78u) — thin Felucca adapter
 * delegating pure C11 Glissando Microsound Swarm synthesis to
 * firmware/src/fl_orig/kernels/glisson_kernel.h. */
#ifndef UNLEASHED_ENG_GLISSON_C
#define UNLEASHED_ENG_GLISSON_C

#include "../dsp_float.h"
#include "../ul_vapro_wdf.h"
#include "../ul_dsp_compat.h"
#include "../../fl_simd.h"
#include "../../fl_orig/kernels/glisson_kernel.h"

#ifndef ENGI_GLISSON
#define ENGI_GLISSON 78u
#endif

#define GLISSON_POLY      16u
#define GLISSON_GRAINS    FL_GLISSON_GRAINS
#define GLISSON_TIMBRE_N  FL_GLISSON_TIMBRE_N
#define GLISSON_DIR_N     FL_GLISSON_DIR_N
#define N_GLISSON_PRESETS 26u

enum {
    GL_TMB_SINE = FL_GL_TMB_SINE,
    GL_TMB_FORMNT = FL_GL_TMB_FORMNT,
    GL_TMB_BELL = FL_GL_TMB_BELL,
    GL_TMB_BRASS = FL_GL_TMB_BRASS,
    GL_TMB_PULSAR = FL_GL_TMB_PULSAR
};

enum {
    GL_DIR_UP = FL_GL_DIR_UP,
    GL_DIR_DOWN = FL_GL_DIR_DOWN,
    GL_DIR_BIPOL = FL_GL_DIR_BIPOL,
    GL_DIR_CHORD = FL_GL_DIR_CHORD,
    GL_DIR_RAND = FL_GL_DIR_RAND,
    GL_DIR_FALL = FL_GL_DIR_FALL
};

static const char *const N_GLISSON_TIMBRE[GLISSON_TIMBRE_N] = {
    "SINE", "FORMNT", "BELL", "BRASS", "PULSAR"
};

static const char *const N_GLISSON_DIR[GLISSON_DIR_N] = {
    "UP", "DOWN", "BIPOL", "CHORD", "RAND", "FALL"
};

typedef fl_glisson_grain_t glisson_grain_t;
typedef fl_glisson_vst_t   glisson_vst_t;

typedef struct {
    glisson_vst_t v[GLISSON_POLY];
    uint32_t      part_seq;
} glisson_part_t;

_Static_assert(sizeof(glisson_part_t) <= 16384u, "GLISSON state over 16384 B");
#ifdef ENG_MEM_FITS
ENG_MEM_FITS("GLISSON", sizeof(glisson_part_t));
#endif

static void glisson_note_on(track_t *t, voice_t *v)
{
    uint32_t ti = (uint32_t)(t - trk) % NPART;
    uint32_t vi = (uint32_t)(v - t->v);
    if (vi >= GLISSON_POLY) return;
    glisson_part_t *gp = (glisson_part_t *)ENG_MEM(ti);
    gp->part_seq++;
    uint32_t seed = (v->age * 2654435761u) ^ ((ti + 1u) * 0x9E3779B9u)
                  ^ ((vi + 1u) * 0x85EBCA6Bu) ^ (gp->part_seq * 0x517CC1B7u) ^ 0x474C4953u;
    int16_t pp[8];
    for (int k = 0; k < 8; k++) pp[k] = t->p[P_E0 + k];
    uint32_t inc = pitch_inc((uint32_t)clamp(v->pitch_cur, 0, 2047));
    float base_dt = (float)inc * (1.0f / 4294967296.0f);
    fl_glisson_note_on(&gp->v[vi], pp, (float)FS, seed, base_dt,
                       (uint8_t)(t->p[P_VOICE] == V_MONO ? 1u : 0u));
}

static void glisson_render_f32(track_t *t, voice_t *v, float *out_l, float *out_r, uint32_t n, const vmod_t *m)
{
    uint32_t ti = (uint32_t)(t - trk) % NPART;
    uint32_t vi = (uint32_t)(v - t->v);
    if (!out_l || !out_r || n == 0u || n > CTL || vi >= GLISSON_POLY) return;
    glisson_part_t *gp = (glisson_part_t *)ENG_MEM(ti);
    glisson_vst_t *vs = &gp->v[vi];
    if (!vs->inited) glisson_note_on(t, v);

    int16_t pp[8];
    for (int k = 0; k < 8; k++) pp[k] = t->p[P_E0 + k];
    float shape_mod = m ? ((float)(m->shape - (64 << 8)) * (0.45f / 16384.0f)) : 0.0f;
    float cut_mod   = m ? ((float)m->cutoff * (0.40f / (127.0f * 256.0f))) : 0.0f;
    uint32_t base_inc = (m && m->inc) ? m->inc : pitch_inc((uint32_t)clamp(v->pitch_cur, 0, 2047));
    if (base_inc == 0u) base_inc = 1u;
    float base_dt = (float)base_inc * (1.0f / 4294967296.0f);
    float amp0 = m ? ((float)m->amp0 * (1.0f / 32768.0f)) : 1.0f;
    float amp1 = m ? ((float)m->amp1 * (1.0f / 32768.0f)) : 1.0f;
    fl_glisson_render_f32(vs, pp, (float)FS, base_dt, shape_mod, cut_mod,
                          (uint8_t)(t->p[P_VOICE] == V_MONO ? 1u : 0u),
                          amp0, amp1, (float)VOICE_FS * (1.0f / 32768.0f), out_l, out_r, n);
}

static void glisson_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    float fl[CTL], fr[CTL];
    int32_t *vside = ul_voice_side_ptr();
    int has_side = 0;
    if (!out || n == 0u || n > CTL) return;
    for (uint32_t i = 0u; i < n; i++) fl[i] = fr[i] = 0.0f;
    glisson_render_f32(t, v, fl, fr, n, m);
    for (uint32_t i = 0u; i < n; i++) {
        float mf = 0.5f * (fl[i] + fr[i]);
        float sf = 0.5f * (fr[i] - fl[i]);
        out[i] += (int32_t)(mf >= 0.0f ? (mf * 32768.0f + 0.5f) : (mf * 32768.0f - 0.5f));
        if (vside) {
            int32_t ss = (int32_t)(sf >= 0.0f ? (sf * 32768.0f + 0.5f) : (sf * 32768.0f - 0.5f));
            vside[i] = ss;
            if (ss != 0) has_side = 1;
        }
    }
    if (has_side) ul_voice_side_commit();
}

static const preset_t GLISSON_PRESETS[N_GLISSON_PRESETS] = {
    { "CURTIS CLOUDS", {  84,  68,  26,  42, GL_TMB_FORMNT, GL_DIR_BIPOL,  0,  96 }, { 28, 94, 118, 82 }, 18, 0, FX(0, 34, 38, 80), PAT(5)  },
    { "SWARM SHIMMER", { 112,  52,  34,  58, GL_TMB_SINE,   GL_DIR_UP,     0, 108 }, { 32, 96, 120, 86 }, 14, 0, FX(0, 42, 40, 86), PAT(5)  },
    { "RISER SHEPARD", {  96, 118,  20,  84, GL_TMB_SINE,   GL_DIR_UP,     0,  96 }, { 24, 94, 118, 74 }, 22, 0, FX(2, 30, 34, 76), PAT(6)  },
    { "RAINDROPS",   {  48,  28, -22,  64, GL_TMB_SINE,   GL_DIR_FALL,   0, 112 }, {  0, 68,   0, 44 }, 16, 0, FX(0, 24, 44, 78), PAT(7)  },
    { "LASER INSECTS", {  92,  22, -52,  52, GL_TMB_PULSAR, GL_DIR_RAND,   0, 104 }, {  2, 88, 112, 48 }, 28, 0, FX(4, 22, 36, 60), PAT(13) },
    { "CRYSTAL CHIME", {  62,  64,  10,  58, GL_TMB_BELL,   GL_DIR_CHORD,  0, 100 }, {  0, 82,   0, 72 }, 20, 0, FX(0, 28, 38, 84), PAT(7)  },
    { "HARP GLISS",  {  78,  46,  14,  68, GL_TMB_BELL,   GL_DIR_CHORD,  0,  92 }, {  0, 78,   0, 56 }, 24, 0, FX(0, 24, 34, 72), PAT(3)  },
    { "VIOLIN ARC",  {  88,  92,  12,  22, GL_TMB_FORMNT, GL_DIR_BIPOL,  0,  74 }, { 24, 92, 118, 64 }, 16, 0, FX(0, 28, 24, 68), PAT(5)  },
    { "WATERFALL",   { 118,  42, -38,  84, GL_TMB_FORMNT, GL_DIR_FALL,   0, 116 }, { 14, 94, 118, 76 }, 18, 0, FX(0, 32, 36, 82), PAT(5)  },
    { "PULSAR GLISS", {  76,  38,  40,  28, GL_TMB_PULSAR, GL_DIR_UP,     0,  84 }, {  4, 88, 114, 46 }, 26, 1, FX(4, 22, 30, 54), PAT(4)  },
    { "MARTIAN CHOIR", {  86,  84,  16,  34, GL_TMB_FORMNT, GL_DIR_CHORD,  0,  96 }, { 26, 94, 118, 76 }, 18, 0, FX(0, 36, 36, 80), PAT(5)  },
    { "ICE SHARDS",  {  68,  32,  44,  76, GL_TMB_BELL,   GL_DIR_RAND,   0, 118 }, {  0, 90, 102, 72 }, 22, 0, FX(0, 26, 42, 82), PAT(7)  },
    { "MONSOON BREEZE", { 104, 102, -16,  62, GL_TMB_SINE,   GL_DIR_BIPOL,  0, 112 }, { 34, 96, 120, 86 }, 12, 0, FX(0, 38, 34, 84), PAT(5)  },
    { "GLASS PLUCK", {  56,  30, -24,  32, GL_TMB_BELL,   GL_DIR_DOWN,   0,  88 }, {  0, 62,   0, 42 }, 24, 0, FX(0, 20, 34, 68), PAT(3)  },
    { "COSMIC DRIFT", {  74, 114,  20,  68, GL_TMB_SINE,   GL_DIR_BIPOL,  0, 108 }, { 40, 98, 122, 92 }, 14, 0, FX(0, 44, 42, 88), PAT(5)  },
    { "BUBBLE SWARM", {  98,  26,  38,  54, GL_TMB_SINE,   GL_DIR_UP,     0, 102 }, {  4, 90, 114, 54 }, 20, 0, FX(0, 26, 36, 70), PAT(4)  },
    { "CHORD CLOUD", {  90,  76,  10,  78, GL_TMB_BRASS,  GL_DIR_CHORD,  0, 104 }, { 22, 94, 118, 74 }, 18, 0, FX(0, 34, 32, 76), PAT(6)  },
    { "SUB GLIDE",   {  64,  66, -28,  16, GL_TMB_BRASS,  GL_DIR_DOWN,   0,  36 }, {  4, 84, 114, 38 }, 26, 1, FX(6, 12, 14, 30), PAT(2)  },
    { "NEON PULSAR", {  82,  34, -36,  42, GL_TMB_PULSAR, GL_DIR_BIPOL,  0,  94 }, {  2, 88, 114, 48 }, 28, 0, FX(4, 28, 36, 62), PAT(1)  },
    { "FROST BELL",  {  54,  72,  14,  38, GL_TMB_BELL,   GL_DIR_UP,     0,  96 }, {  2, 94, 110, 80 }, 18, 0, FX(0, 30, 38, 84), PAT(7)  },
    { "SILK BOWS",   {  94, 108,   8,  28, GL_TMB_FORMNT, GL_DIR_UP,     0,  82 }, { 32, 96, 120, 78 }, 14, 0, FX(0, 34, 28, 74), PAT(5)  },
    { "CYBER BIRDS", {  66,  24,  54,  88, GL_TMB_PULSAR, GL_DIR_RAND,   0, 120 }, {  2, 90, 110, 56 }, 24, 0, FX(2, 24, 42, 74), PAT(13) },
    { "STARDUST",    { 108,  48,  24,  92, GL_TMB_BELL,   GL_DIR_CHORD,  0, 118 }, { 24, 96, 118, 84 }, 16, 0, FX(0, 40, 44, 88), PAT(5)  },
    { "WIND HARP",   {  72,  80,  16,  60, GL_TMB_FORMNT, GL_DIR_CHORD,  0,  98 }, { 20, 94, 116, 76 }, 18, 0, FX(0, 32, 36, 78), PAT(6)  },
    { "FREEZE MIST", {  90,  88,  18,  52, GL_TMB_FORMNT, GL_DIR_BIPOL, 96, 108 }, { 26, 96, 120, 86 }, 14, 0, FX(0, 40, 38, 86), PAT(5)  },
    { "TEARDROP",    {  52,  40, -32,  26, GL_TMB_SINE,   GL_DIR_FALL,   0,  90 }, {  0, 66,   0, 46 }, 20, 0, FX(0, 24, 38, 76), PAT(3)  }
};

static const char *const GLISSON_CAT[N_GLISSON_PRESETS] = {
    "PAD",   "PAD",  "FX",    "PLUCK", "FX",    "KEYS",  "PLUCK", "STRING",
    "FX",    "LEAD", "VOCAL", "KEYS",  "PAD",   "PLUCK",
    "PAD",   "FX",   "CHORD", "BASS",  "LEAD",  "KEYS",  "STRING","FX",
    "PAD",   "KEYS", "PAD",   "PLUCK"
};
_Static_assert(NELEM(GLISSON_CAT) == NELEM(GLISSON_PRESETS), "GLISSON_CAT matches presets");

static const engine_t ENG_GLISSON = {
    .name       = "GLISSON",
    .page_title = { "SWARM", "TRAJECTORY" },
    .edit = {
        { "DENSITY",  F_PCT,   0,                127, 68, 0,               0 },
        { "GRAIN MS", F_PCT,   0,                127, 54, 0,               0 },
        { "GLIDEAMT", F_BIPCT,-64,                63, 32, 0,               0 },
        { "SPREAD",   F_PCT,   0,                127, 36, 0,               0 },
        { "TIMBRE",   F_ENUM,  0, GLISSON_TIMBRE_N - 1, 1, N_GLISSON_TIMBRE, 0 },
        { "DIR",      F_ENUM,  0, GLISSON_DIR_N - 1,    0, N_GLISSON_DIR,    0 },
        { "FREEZE",   F_PCT,   0,                127,  0, 0,               0 },
        { "STEREO",   F_PCT,   0,                127, 84, 0,               0 },
    },
    .presets  = GLISSON_PRESETS,
    .npresets = NELEM(GLISSON_PRESETS),
    .knob     = { P_E0, P_E2, P_E3, P_E1 },
    .poly     = GLISSON_POLY,
    .mem      = (uint16_t)sizeof(glisson_part_t),
    .keep     = 0u,
    .note_on  = glisson_note_on,
    .render   = glisson_render,
};

#endif /* UNLEASHED_ENG_GLISSON_C */
