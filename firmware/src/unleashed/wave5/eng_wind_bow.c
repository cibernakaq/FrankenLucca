/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * #72 WIND-BOW (ENG_WIND_BOW, ENGI_WIND_BOW = 72u) — Coupled Waveguide Winds &
 * Helmholtz Bowed Strings:
 *   - 4 Physical Exciter Topologies (P_E0):
 *       0: AIR JET — Edgetone jet-delay + breath turbulence + open/stopped/vessel
 *                    morph (Flute, Quena, Shakuhachi, Panpipe, Ocarina Pro)
 *       1: REED    — Piecewise cubic nonlinear reed reflection + cylindrical-to-conical
 *                    bore & double-reed formant morph (Clarinet, Sax, Duduk, Oboe, Shenai)
 *       2: LIP BRS — Unconditionally stable TPT 2-pole mass-spring lip valve +
 *                    bell HPF radiation & mute formant (Warm Horn, Muted Tpt, Alp Horn)
 *       3: HLM BOW — Continuous Helmholtz stick-slip Friedlander friction curve +
 *                    split nut/bridge waveguide + 2-pole coupled wooden body /
 *                    sympathetic bridge resonator (Violin, Cello, Erhu, Sarangi,
 *                    Nyckelharpa, Double Bass)
 *   - 2nd-order Thiran allpass fractional delay + 1st-order dispersion allpass with
 *     phase-delay loop compensation + Hermite sub-rate extension for bass notes
 *   - Expressive response to velocity, m->cutoff (Mod Wheel/Env), Aftertouch (t->at),
 *     and Vibrato (m->inc / m->fine)
 *   - Direct float32 stereo render (wind_bow_render_f32 for ENG_RENDER_F32) plus
 *     int32/int16 fallback wrapper (wind_bow_render via ul_voice_side_ptr())
 *   - 40 curated factory presets (incl. Pre-Columbian & Living Andean winds) in the 0.12-0.24 RMS pocket
 *
 * Zero heap allocations, zero libm calls (uses dsp_float.h), NaN/denormal guarded,
 * sizeof(wind_bow_part_t) <= 34816u.
 */
#ifndef UNLEASHED_ENG_WIND_BOW_C
#define UNLEASHED_ENG_WIND_BOW_C

#include "../ul_dsp_compat.h"
#include "../../fl_orig/kernels/wind_bow_kernel.h"

#ifndef ENGI_WIND_BOW
#define ENGI_WIND_BOW 72u
#endif

#define WB_POLY            16u
#define WB_DL_A            FL_WB_DL_A
#define WB_DL_B            FL_WB_DL_B
#define WB_BODY_MODES      FL_WB_BODY_MODES
#define N_WIND_BOW_PRESETS 41u

enum {
    WB_MOD_JET   = FL_WB_MOD_JET,
    WB_MOD_REED  = FL_WB_MOD_REED,
    WB_MOD_BRASS = FL_WB_MOD_BRASS,
    WB_MOD_BOW   = FL_WB_MOD_BOW,
    WB_MOD_N     = FL_WB_MOD_N
};

static const char *const N_WIND_BOW_MODEL[WB_MOD_N] = {
    "AIR JET", "REED", "LIP BRS", "HLM BOW"
};

typedef struct {
    fl_wb_voice_t v[WB_POLY];
} wind_bow_part_t;

#ifdef ENG_MEM_FITS
ENG_MEM_FITS("WIND-BOW", sizeof(wind_bow_part_t));
#else
_Static_assert(sizeof(wind_bow_part_t) <= 34816u, "WIND-BOW state over ENG_MEM_PART");
#endif

static void wind_bow_note_on(track_t *t, voice_t *v)
{
    uint32_t p = (uint32_t)(t - trk) % NPART;
    uint32_t vi = (uint32_t)(v - t->v);
    if (vi >= WB_POLY) return;
    wind_bow_part_t *wp = (wind_bow_part_t *)ENG_MEM(p);
    int16_t params[8];
    uint32_t k;
    for (k = 0u; k < 8u; k++) params[k] = t->p[P_E0 + k];
    float f_note = (float)pitch_inc((uint32_t)clamp((int32_t)v->note * 16, 0, 2047)) * ((float)FS / 4294967296.0f);
    uint32_t seed = (v->age * 2654435761u) ^ ((p + 1u) * 0x9E3779B9u) ^ ((vi + 1u) * 0x85EBCA6Bu) ^ 0x57423137u;
    fl_wb_note_on(&wp->v[vi], params, f_note, (uint8_t)v->vel, seed);
}

static void wind_bow_render_f32(track_t *t, voice_t *v, float *out_l, float *out_r, uint32_t n, const vmod_t *m)
{
    uint32_t p = (uint32_t)(t - trk) % NPART;
    uint32_t vi = (uint32_t)(v - t->v);
    if (!out_l || !out_r || n == 0u || n > CTL || vi >= WB_POLY) return;
    wind_bow_part_t *wp = (wind_bow_part_t *)ENG_MEM(p);
    fl_wb_voice_t *vs = &wp->v[vi];
    if (!vs->inited) wind_bow_note_on(t, v);

    float mw01    = (float)clamp((int32_t)t->mw, 0, 127) * (1.0f / 127.0f);
    float cut_mod = (float)m->cutoff * (1.0f / (127.0f * 256.0f));
    float shp_mod = (float)((m->shape >> 8) - 64) * (1.0f / 127.0f);
    uint32_t inc  = m->inc ? m->inc : pitch_inc((uint32_t)clamp(m->pitch16, 0, 2047));
    float f0_hz   = (float)inc * ((float)FS / 4294967296.0f);
    float a0      = (float)m->amp0 * (1.0f / 32768.0f);
    float a1      = (float)m->amp1 * (1.0f / 32768.0f);
    float vfs_sc  = (float)VOICE_FS * (1.0f / 32768.0f);

    fl_orig_voice_in_t in;
    uint32_t k;
    memset(&in, 0, sizeof(in));
    in.sample_rate = (float)FS;
    in.vel_raw = (float)v->vel;
    in.aftertouch = (float)clamp((int32_t)t->at, 0, 127) * (1.0f / 127.0f);
    in.gate = v->gate ? 1u : 0u;
    for (k = 0u; k < 8u; k++) in.p[k] = t->p[P_E0 + k];

    fl_wb_render_f32(vs, &in, vi, f0_hz, mw01, cut_mod, shp_mod, a0, a1, vfs_sc, out_l, out_r, n);
}

/* int16/int32 bus fallback wrapper using ul_voice_side_ptr() / ul_voice_side_commit() */
static void wind_bow_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    float fl[CTL], fr[CTL];
    uint32_t i;
    int32_t *vside = ul_voice_side_ptr();
    int has_side = 0;

    if (!out || n == 0u || n > CTL)
        return;
    for (i = 0u; i < n; i++)
        fl[i] = fr[i] = 0.0f;
    wind_bow_render_f32(t, v, fl, fr, n, m);
    for (i = 0u; i < n; i++) {
        float mid  = 0.5f * (fl[i] + fr[i]);
        float side = 0.5f * (fr[i] - fl[i]);
        int32_t ms = (int32_t)(mid * 32768.0f + (mid >= 0.0f ? 0.5f : -0.5f));
        out[i] += ms;
        if (vside) {
            int32_t ss = (int32_t)(side * 32768.0f + (side >= 0.0f ? 0.5f : -0.5f));
            vside[i] = ss;
            if (ss != 0)
                has_side = 1;
        }
    }
    if (has_side)
        ul_voice_side_commit();
}

/* 40 Expressive Multi-Cultural Wind, Brass & Bowed String Presets (ZERO "INIT"):
 * {MODEL, PRESS, BORE, POS, DISP, TONE, BODY, TURB}, {A,D,S,R}, fenv, mono, FX, PAT */
static const preset_t WIND_BOW_PRESETS[N_WIND_BOW_PRESETS] = {
    /* AIR JET (0..6) */
    { "CONCERT FLUTE", { WB_MOD_JET,    82,  18,  46,  16,  94,  58,  34 }, {  8, 84, 114, 38 }, 16, 0, FX(0, 14, 24, 52), PAT(4) },
    { "ANDEAN QUENA",  { WB_MOD_JET,    86,  28,  52,  22,  86,  72,  48 }, { 10, 82, 112, 40 }, 18, 1, FX(0, 12, 28, 56), PAT(4) },
    { "SHAKUHACHI",    { WB_MOD_JET,    92,  22,  58,  28,  84,  68,  84 }, { 14, 80, 110, 44 }, 20, 1, FX(0, 10, 32, 62), PAT(4) },
    { "PANPIPE BREATH",  { WB_MOD_JET,    78,  58,  44,  20,  80,  76,  64 }, {  8, 80, 110, 42 }, 16, 0, FX(0, 16, 28, 54), PAT(3) },
    { "OCARINA PRO",   { WB_MOD_JET,    80, 116,  38,  10,  76,  92,  24 }, { 12, 82, 116, 36 }, 14, 0, FX(0, 12, 22, 50), PAT(3) },
    { "BASS FLUTE",    { WB_MOD_JET,    84,  34,  54,  18,  66,  86,  58 }, { 16, 86, 116, 48 }, 16, 1, FX(0, 14, 22, 54), PAT(8) },
    { "GLASS WHISTLE", { WB_MOD_JET,    90,  92,  32,  32, 108,  64,  30 }, {  6, 84, 112, 52 }, 20, 0, FX(0, 24, 34, 66), PAT(7) },

    /* REED (7..13) */
    { "CLARINET WOOD", { WB_MOD_REED,   82,  10,  42,  14,  82,  66,  28 }, {  6, 84, 114, 36 }, 18, 0, FX(0, 12, 20, 48), PAT(4) },
    { "TENOR SAX",     { WB_MOD_REED,   92,  76,  38,  20,  94,  74,  44 }, {  6, 82, 112, 34 }, 24, 1, FX(2, 14, 20, 44), PAT(4) },
    { "ARMENIAN DUDUK", { WB_MOD_REED,   80,  96,  46,  18,  70,  94,  36 }, { 18, 88, 118, 48 }, 16, 1, FX(0, 14, 28, 60), PAT(5) },
    { "SOLO OBOE",     { WB_MOD_REED,   86, 110,  28,  22,  98,  72,  26 }, {  6, 82, 114, 32 }, 20, 1, FX(0, 12, 22, 48), PAT(4) },
    { "ROYAL SHENAI",  { WB_MOD_REED,   96, 122,  20,  28, 108,  84,  38 }, {  4, 80, 114, 34 }, 26, 1, FX(2, 16, 26, 54), PAT(4) },
    { "BASS CLARINET", { WB_MOD_REED,   88,  14,  48,  16,  68,  84,  32 }, {  8, 86, 116, 40 }, 20, 1, FX(2, 10, 14, 38), PAT(8) },
    { "BARI SAX GROWL", { WB_MOD_REED,  102,  82,  24,  24,  86,  78,  52 }, {  4, 82, 114, 30 }, 28, 1, FX(6, 12, 14, 34), PAT(2) },

    /* LIP BRASS (14..19) */
    { "WARM HORN",     { WB_MOD_BRASS,  84,  22,  48,  16,  78,  74,  24 }, { 14, 88, 116, 44 }, 24, 0, FX(0, 18, 22, 54), PAT(5) },
    { "MUTED TRUMPET", { WB_MOD_BRASS,  90, 114,  34,  22,  96,  92,  32 }, {  4, 80, 108, 30 }, 28, 1, FX(2, 12, 26, 52), PAT(4) },
    { "ALPINE HORN",   { WB_MOD_BRASS,  86,  14,  54,  20,  82,  88,  28 }, { 18, 90, 118, 56 }, 20, 0, FX(0, 16, 36, 72), PAT(5) },
    { "VELVET FLUGEL", { WB_MOD_BRASS,  80,  32,  52,  14,  74,  76,  26 }, { 10, 86, 114, 40 }, 22, 1, FX(0, 14, 24, 52), PAT(4) },
    { "BRASS TROMBONE", { WB_MOD_BRASS,  94,  64,  36,  20,  94,  70,  30 }, {  8, 84, 114, 36 }, 26, 0, FX(2, 14, 18, 46), PAT(6) },
    { "TUBA SUB BORE", { WB_MOD_BRASS,  92,  18,  58,  16,  64,  84,  22 }, { 12, 86, 116, 42 }, 22, 1, FX(4,  8, 10, 32), PAT(8) },

    /* HELMHOLTZ BOW (20..27) */
    { "SOLO VIOLIN",   { WB_MOD_BOW,    88,  18,  26,  22,  96,  84,  34 }, { 22, 86, 118, 46 }, 20, 0, FX(0, 16, 22, 52), PAT(4) },
    { "WARM CELLO",    { WB_MOD_BOW,    84,  24,  34,  18,  80,  96,  30 }, { 26, 88, 118, 52 }, 18, 1, FX(0, 16, 20, 54), PAT(5) },
    { "SILK ERHU",     { WB_MOD_BOW,    90,  68,  22,  26,  92,  88,  38 }, { 20, 84, 118, 44 }, 22, 1, FX(0, 14, 28, 56), PAT(4) },
    { "SARANGI SYMPATHETIC",  { WB_MOD_BOW,    86, 112,  28,  30,  90, 108,  42 }, { 22, 88, 118, 54 }, 20, 0, FX(0, 20, 30, 60), PAT(4) },
    { "NYCKELHARPA",   { WB_MOD_BOW,    90, 118,  24,  34,  94, 112,  46 }, { 16, 86, 118, 50 }, 22, 0, FX(0, 22, 26, 56), PAT(3) },
    { "DOUBLE BASS",   { WB_MOD_BOW,    92,  16,  42,  16,  68, 104,  36 }, { 24, 86, 116, 46 }, 18, 1, FX(4,  8, 10, 34), PAT(8) },
    { "CHAMBER STRINGS", { WB_MOD_BOW,    82,  28,  44,  24,  86,  92,  68 }, { 34, 92, 120, 68 }, 16, 0, FX(0, 34, 24, 68), PAT(5) },
    { "SUL PONTICELLO", { WB_MOD_BOW,    94,  36,   6,  44, 108,  88,  52 }, { 28, 90, 118, 62 }, 24, 0, FX(0, 26, 32, 66), PAT(5) },

    /* PRE-COLUMBIAN ANDEAN ARCHAEOACOUSTIC (28..33) */
    { "CARAL CONDOR FLUTE",  { WB_MOD_JET,  94,  14,  24,  34, 104,  62,  54 }, {  6, 82, 110, 44 }, 22, 1, FX(0, 10, 34, 68), PAT(4) },
    { "NASCA CERAMIC ANTARA",{ WB_MOD_JET,  80,  68,  48,  26,  78,  88,  42 }, { 10, 84, 114, 46 }, 16, 0, FX(0, 18, 30, 58), PAT(3) },
    { "TARKA SONIDO RAJADO", { WB_MOD_REED,106,  38,  26,  42,  92,  82,  68 }, {  4, 80, 112, 34 }, 26, 1, FX(4, 14, 24, 52), PAT(4) },
    { "PINKILLO RAIN FLUTE", { WB_MOD_JET,  72,  44,  64,  14,  72,  70,  74 }, { 14, 86, 112, 50 }, 14, 0, FX(0, 22, 32, 64), PAT(5) },
    { "SICAN WHISTLE VESSEL",{ WB_MOD_JET,  76, 124,  74,   8,  64, 108,  36 }, { 20, 88, 116, 58 }, 12, 0, FX(0, 26, 40, 74), PAT(5) },
    { "SIKU HOCKETING",      { WB_MOD_JET,  88,  52,  34,  24,  90,  64,  56 }, {  3, 76, 102, 32 }, 20, 0, FX(0, 14, 38, 52), PAT(3) },

    /* LIVING TRADITIONAL ANDEAN (34..39) */
    { "QUENACHO WOOD",       { WB_MOD_JET,  78,  36,  60,  18,  62,  94,  52 }, { 16, 86, 116, 50 }, 16, 1, FX(0, 12, 26, 62), PAT(5) },
    { "QUENA DE BONE",       { WB_MOD_JET,  98,  12,  30,  30, 112,  50,  38 }, {  5, 82, 112, 36 }, 24, 1, FX(0,  8, 28, 56), PAT(4) },
    { "MOHOCENO BASS FLUTE", { WB_MOD_JET,  86,  48,  78,  22,  48, 104,  64 }, { 24, 90, 118, 56 }, 14, 1, FX(2, 10, 18, 54), PAT(8) },
    { "TOYO GIANT SIKU",     { WB_MOD_JET,  92,  82,  68,  28,  52, 112,  82 }, { 18, 88, 116, 60 }, 18, 1, FX(2, 16, 28, 66), PAT(8) },
    { "RONDADOR CHORD PIPE", { WB_MOD_JET,  76,  62,  42,  16,  96,  78,  48 }, { 14, 86, 116, 54 }, 18, 0, FX(0, 32, 34, 68), PAT(5) },
    { "ERKENCHO REED HORN",  { WB_MOD_REED,102, 104,  22,  36, 102,  92,  46 }, {  4, 82, 114, 38 }, 28, 1, FX(4, 10, 26, 58), PAT(4) },
    /* v5.34 City Pop Sax (+1 -> 41) */
    { "TOKYO ALTO SAX",      { WB_MOD_REED, 86,  42,  48,  24,  34,  76,  22 }, {  8, 84, 114, 40 }, 24, 1, FX(0, 18, 24, 46), PAT(4) }
};

static const char *const WIND_BOW_CAT[] = {
    "WIND", "WIND", "WIND", "WIND", "WIND", "BASS", "LEAD",
    "WIND", "WIND", "WIND", "WIND", "LEAD", "BASS", "BASS",
    "BRASS", "BRASS", "BRASS", "BRASS", "BRASS", "BASS",
    "STRING", "STRING", "STRING", "STRING", "STRING", "BASS", "PAD", "PAD",
    "WIND", "WIND", "LEAD", "WIND", "FX", "WIND",
    "WIND", "LEAD", "BASS", "BASS", "PAD", "LEAD", "WIND"
};
_Static_assert(NELEM(WIND_BOW_CAT) == NELEM(WIND_BOW_PRESETS), "WIND_BOW_CAT matches presets");

static const engine_t ENG_WIND_BOW = {
    .name       = "WIND-BOW",
    .page_title = { "EXCITER", "BORE / BODY" },
    .edit = {
        { "MODEL",  F_ENUM,   0, WB_MOD_N - 1, 0, N_WIND_BOW_MODEL, 0 },
        { "PRESS",  F_PCT,    0, 127,         84, 0, 0 },
        { "BORE",   F_PCT,    0, 127,         36, 0, 0 },
        { "POS",    F_PCT,    0, 127,         32, 0, 0 },
        { "DISP",   F_PCT,    0, 127,         24, 0, 0 },
        { "TONE",   F_CUTOFF, 0, 127,         86, 0, 0 },
        { "BODY",   F_PCT,    0, 127,         72, 0, 0 },
        { "TURB",   F_PCT,    0, 127,         40, 0, 0 },
    },
    .presets  = WIND_BOW_PRESETS,
    .npresets = NELEM(WIND_BOW_PRESETS),
    .knob     = { P_E1, P_E5, P_E6, P_E3 },
    .poly     = WB_POLY,
    .mem      = (uint16_t)sizeof(wind_bow_part_t),
    .keep     = 0u,
    .note_on  = wind_bow_note_on,
    .render   = wind_bow_render,
};

#endif /* UNLEASHED_ENG_WIND_BOW_C */
