/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * #79 LPC-BEND (ENG_LPC_BEND, ENGI_LPC_BEND = 79u) — thin Felucca adapter
 * delegating pure C11 10-pole lattice LPC speech synthesis to
 * firmware/src/fl_orig/kernels/lpc_bend_kernel.h. */
#ifndef UNLEASHED_ENG_LPC_BEND_C
#define UNLEASHED_ENG_LPC_BEND_C

#include "../dsp_float.h"
#include "../ul_vapro_wdf.h"
#include "../ul_dsp_compat.h"
#include "../../fl_orig/kernels/lpc_bend_kernel.h"

#ifndef ENGI_LPC_BEND
#define ENGI_LPC_BEND 79u
#endif

#define LPC_WORD_N         FL_LPC_WORD_N
#define LPC_PHONEME_N      FL_LPC_PHONEME_N
#define LPC_ORDER          FL_LPC_ORDER
#define LPC_DLY_LEN        FL_LPC_DLY_LEN
#define N_LPC_BEND_PRESETS 30u

static const char *const N_LPC_WORD[LPC_WORD_N] = {
    "VOWEL-A", "AEIOU",   "SYNTH",   "ROBOT",
    "SPEAK",   "SPELL",   "FELUCCA", "CYBER",
    "TECHNO",  "THROAT",  "ALIEN",   "BEATBOX",
    "DRONE",   "GHOST",   "FUNK",    "ZAP-BND"
};

typedef fl_lpc_bend_vst_t lpc_bend_vst_t;

typedef struct {
    lpc_bend_vst_t v[NVOICE];
} lpc_bend_part_t;

_Static_assert(sizeof(lpc_bend_part_t) <= 16384u, "LPC-BEND state over 16384 B");
#ifdef ENG_MEM_FITS
ENG_MEM_FITS("LPC-BEND", sizeof(lpc_bend_part_t));
#endif

static void lpc_bend_note_on(track_t *t, voice_t *v)
{
    uint32_t ti = (uint32_t)(t - trk) % NPART;
    uint32_t vi = (uint32_t)(v - t->v);
    if (vi >= NVOICE) return;
    lpc_bend_part_t *lp = (lpc_bend_part_t *)ENG_MEM(ti);
    int16_t pp[8];
    for (int k = 0; k < 8; k++) pp[k] = t->p[P_E0 + k];
    fl_lpc_note_on(&lp->v[vi], pp, vi, (uint16_t)(v->age * 251u + vi * 37u + ti * 13u));
}

static void lpc_bend_render_f32(track_t *t, voice_t *v, float *out_l, float *out_r, uint32_t n, const vmod_t *m)
{
    uint32_t ti = (uint32_t)(t - trk) % NPART;
    uint32_t vi = (uint32_t)(v - t->v);
    if (!out_l || !out_r || n == 0u || n > CTL || vi >= NVOICE) return;
    lpc_bend_part_t *lp = (lpc_bend_part_t *)ENG_MEM(ti);
    lpc_bend_vst_t *vs = &lp->v[vi];
    if (!vs->inited) lpc_bend_note_on(t, v);

    int16_t pp[8];
    for (int k = 0; k < 8; k++) pp[k] = t->p[P_E0 + k];
    float shape_mod = m ? ((float)(m->shape - (64 << 8)) * (0.45f / 16384.0f)) : 0.0f;
    float cut_mod   = m ? ((float)m->cutoff * (0.45f / (127.0f * 256.0f))) : 0.0f;
    uint32_t base_inc = (m && m->inc) ? m->inc : pitch_inc((uint32_t)clamp(v->pitch_cur, 0, 2047));
    if (base_inc == 0u) base_inc = 1u;
    float dt_fs = (float)base_inc * (1.0f / 4294967296.0f);
    float a0 = m ? ((float)m->amp0 * (1.0f / 32768.0f)) : 1.0f;
    float a1 = m ? ((float)m->amp1 * (1.0f / 32768.0f)) : 1.0f;
    fl_lpc_render_f32(vs, pp, (float)FS, vi, dt_fs, shape_mod, cut_mod,
                      (uint8_t)(t->p[P_VOICE] == V_MONO ? 1u : 0u),
                      a0, a1, (float)VOICE_FS * (1.0f / 32768.0f), out_l, out_r, n);
}

static void lpc_bend_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    float fl[CTL], fr[CTL];
    int32_t *vside = ul_voice_side_ptr();
    int has_side = 0;
    if (!out || n == 0u || n > CTL) return;
    for (uint32_t i = 0u; i < n; i++) fl[i] = fr[i] = 0.0f;
    lpc_bend_render_f32(t, v, fl, fr, n, m);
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

static const preset_t LPC_BEND_PRESETS[N_LPC_BEND_PRESETS] = {
    { "RETRO TALK",     {  4,  54,   6,   0,  18,  64,  28,  68 }, {  2, 84, 114, 42 }, 18, 0, FX(0, 18, 28, 56), PAT(4)  },
    { "VOWEL CHOIR",    {  1,  28,   0,  -4,  10,  22,   8,  96 }, { 24, 94, 118, 76 }, 14, 0, FX(0, 36, 32, 78), PAT(5)  },
    { "CIRCUIT BEND",   { 15,  88,  96,  14,  34,  92,  76,  84 }, {  0, 86, 112, 36 }, 26, 0, FX(6, 22, 34, 52), PAT(13) },
    { "SPEAKING ROBOT", {  3,  62,  14, -12,  12, 108,  48,  52 }, {  0, 82, 116, 32 }, 20, 1, FX(4, 14, 24, 44), PAT(1)  },
    { "TUVAN THROAT",   {  9,  24,   4, -26,   8,  48,   6,  72 }, { 14, 92, 118, 64 }, 16, 1, FX(0, 22, 30, 72), PAT(5)  },
    { "TALKBOX LEAD",   { 14,  68,   8,  10,  16,  98,  18,  64 }, {  2, 84, 114, 38 }, 28, 1, FX(6, 18, 26, 48), PAT(4)  },
    { "CONSONANT BITE", { 11, 104,  28,   4,  64,  76,  42,  74 }, {  0, 82,  92, 28 }, 24, 0, FX(4, 12, 24, 40), PAT(12) },
    { "ATARI VOX",      {  5,  72,  24,   8,  20, 118,  86,  48 }, {  0, 80, 112, 30 }, 22, 1, FX(6, 10, 22, 38), PAT(3)  },
    { "ALIEN TRANSMIT", { 10,  80,  72,  32,  28,  62,  58, 108 }, {  6, 90, 114, 62 }, 24, 0, FX(2, 32, 42, 78), PAT(13) },
    { "WHISPER FORMANT",{  2,  38,   6,   6, 108,  24,  14,  92 }, { 18, 92, 116, 68 }, 12, 0, FX(0, 30, 34, 76), PAT(5)  },
    { "VOCODE PAD",     { 12,  20,   4,  -8,  18,  56,  16, 104 }, { 32, 96, 120, 82 }, 16, 0, FX(0, 40, 36, 84), PAT(5)  },
    { "BEATBOX SYNTH",  { 11, 114,  42,  -6,  52,  84,  54,  68 }, {  0, 80,  96, 26 }, 26, 0, FX(4, 12, 22, 36), PAT(12) },
    { "HAUNT DOLL",     { 13,  44,  64,  22,  38,  34,  62,  96 }, { 12, 92, 114, 74 }, 20, 0, FX(2, 30, 40, 82), PAT(6)  },
    { "FUNK FORMANT",   { 14,  76,  12,  14,  14, 104,  22,  58 }, {  0, 82, 110, 32 }, 30, 1, FX(8, 16, 22, 42), PAT(1)  },
    { "CYBER SPELL",    {  7,  68,  36,  12,  26,  86,  44,  86 }, {  2, 86, 114, 48 }, 22, 0, FX(4, 24, 30, 58), PAT(4)  },
    { "FELUCCA VOX",    {  6,  58,   8,   2,  22,  60,  20,  78 }, {  4, 88, 116, 52 }, 18, 0, FX(0, 24, 30, 64), PAT(4)  },
    { "GLITCH BOT",     {  3,  94, 108, -10,  32, 112,  96,  88 }, {  0, 84, 110, 34 }, 24, 0, FX(6, 20, 34, 48), PAT(13) },
    { "NASAL DRONE",    { 12,  12,  10, -18,  10,  72,  14,  82 }, { 22, 94, 118, 72 }, 16, 1, FX(2, 28, 28, 68), PAT(2)  },
    { "CHIPMUNK FX",    {  1,  84,  22,  48,  20,  58,  32,  94 }, {  2, 86, 112, 46 }, 22, 0, FX(0, 26, 34, 62), PAT(7)  },
    { "GIANT BASS",     {  0,  18,  14, -46,  12,  94,  26,  38 }, {  4, 84, 116, 36 }, 24, 1, FX(6, 10, 14, 32), PAT(8)  },
    { "CHOIR SYNTH",    {  0,  16,   0,   4,  14,  18,   8, 106 }, { 28, 96, 120, 80 }, 14, 0, FX(0, 38, 34, 82), PAT(5)  },
    { "BIT TALKER",     {  4,  70,  44,  -4,  24,  92,  92,  76 }, {  0, 82, 110, 36 }, 22, 0, FX(4, 18, 28, 50), PAT(3)  },
    { "TECHNO VOX",     {  8,  92,  20,   8,  28, 106,  46,  72 }, {  0, 82, 112, 34 }, 26, 0, FX(6, 18, 26, 46), PAT(1)  },
    { "GLASS VOWEL",    {  1,  34,   4,  26,  12,  32,  12,  98 }, { 12, 94, 114, 74 }, 18, 0, FX(0, 30, 36, 80), PAT(6)  },
    { "SUB THROAT",     {  9,  16,   8, -36,   6,  78,  16,  42 }, {  6, 86, 116, 44 }, 20, 1, FX(6, 12, 16, 38), PAT(8)  },
    { "ZAP SPEECH",     { 15,  96,  84,  18,  36, 102,  68,  92 }, {  0, 84, 108, 42 }, 28, 0, FX(6, 22, 36, 56), PAT(13) },
    { "CLEAN VOWEL",    {  0,  22,   0,   2,   4,  16,   0,  84 }, { 10, 90, 118, 56 }, 14, 0, FX(0, 24, 28, 68), PAT(4)  },
    { "SOFT FORMANT",   { 12,  32,   0, -12,   8,  34,   2,  96 }, { 26, 94, 120, 78 }, 16, 0, FX(0, 34, 34, 78), PAT(5)  },
    { "WARM SPEECH",    {  6,  54,   0,  -6,  10,  52,   4,  64 }, {  4, 86, 116, 40 }, 18, 1, FX(0, 14, 24, 54), PAT(4)  },
    { "SILK CHOIR",     {  1,  14,   0,  10,   6,   6,   0, 112 }, { 36, 98, 122, 86 }, 12, 0, FX(0, 42, 36, 86), PAT(5)  }
};

static const char *const LPC_BEND_CAT[] = {
    "VOCAL", "VOCAL", "FX",    "VOCAL", "VOCAL", "LEAD",  "PERC",  "LEAD",
    "FX",    "VOCAL", "PAD",   "PERC",  "FX",    "LEAD",
    "VOCAL", "VOCAL", "FX",    "BASS",  "FX",    "BASS",  "PAD",   "KEYS",
    "LEAD",  "KEYS",  "BASS",  "FX",
    "VOCAL", "PAD",   "VOCAL", "PAD"
};
_Static_assert(NELEM(LPC_BEND_CAT) == NELEM(LPC_BEND_PRESETS), "LPC_BEND_CAT matches presets");

static const engine_t ENG_LPC_BEND = {
    .name       = "LPC-BEND",
    .page_title = { "PHONEME", "CIRCUIT-BEND" },
    .edit = {
        { "WORD/PHN",  F_ENUM,  0, LPC_WORD_N - 1,  1, N_LPC_WORD, 0 },
        { "SPEED",     F_PCT,   0, 127,            56, 0,          0 },
        { "BEND",      F_PCT,   0, 127,             0, 0,          0 },
        { "FORMANT",   F_BIPCT,-64, 63,             0, 0,          0 },
        { "UNVOICED",  F_PCT,   0, 127,            24, 0,          0 },
        { "BUZZ SHP",  F_PCT,   0, 127,            48, 0,          0 },
        { "BITGLITCH", F_PCT,   0, 127,            18, 0,          0 },
        { "SPACE W",   F_PCT,   0, 127,            68, 0,          0 },
    },
    .presets  = LPC_BEND_PRESETS,
    .npresets = NELEM(LPC_BEND_PRESETS),
    .knob     = { P_E0, P_E2, P_E3, P_E1 },
    .poly     = NVOICE,
    .mem      = (uint16_t)sizeof(lpc_bend_part_t),
    .keep     = 0u,
    .note_on  = lpc_bend_note_on,
    .render   = lpc_bend_render,
};

#endif /* UNLEASHED_ENG_LPC_BEND_C */
