/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * #58 FRODHES (ENG_FRODHES, ENGI_FRODHES = 58u) — thin Felucca adapter
 * delegating pure C11 modal EP & mallet synthesis to
 * firmware/src/fl_orig/kernels/frodhes_kernel.h. */
#ifndef UNLEASHED_ENG_FRODHES_C
#define UNLEASHED_ENG_FRODHES_C

#include "../dsp_float.h"
#include "../../fl_simd.h"
#include "../../fl_orig/kernels/frodhes_kernel.h"

#ifndef ENGI_FRODHES
#define ENGI_FRODHES 58u
#endif

#define FRODHES_POLY  16u
#define FRODHES_MODES FL_FRODHES_MODES

enum {
    FRD_MDL_MK1 = FL_FRD_MDL_MK1,
    FRD_MDL_DYNO = FL_FRD_MDL_DYNO,
    FRD_MDL_WURLI = FL_FRD_MDL_WURLI,
    FRD_MDL_VIBES = FL_FRD_MDL_VIBES,
    FRD_MDL_MARIMBA = FL_FRD_MDL_MARIMBA,
    FRD_MDL_CLAV = FL_FRD_MDL_CLAV,
    FRD_MDL_PIANET = FL_FRD_MDL_PIANET,
    FRD_MDL_CELESTA = FL_FRD_MDL_CELESTA,
    FRD_MDL_RMI368X = FL_FRD_MDL_RMI368X,
    FRD_MDL_TINEFM = FL_FRD_MDL_TINEFM,
    FRD_MDL_N = FL_FRD_MDL_N
};

static const char *const N_FRODHES_MODEL[FRD_MDL_N] = {
    "MK1 TINE", "DYNO", "WURLI", "VIBES", "MARIMBA", "CLAV D6", "PIANET", "CELESTA", "RMI368X", "TINE-FM"
};

typedef fl_frodhes_vst_t frodhes_vst_t;

typedef struct {
    frodhes_vst_t v[FRODHES_POLY];
    uint32_t trem_ph;
    float    trem_lfo_prev;
    float    trem_lfo_cur;
    float    mono_d_cur;
    float    pan_d_cur;
    uint8_t  last_preset;
    uint8_t  preset_valid;
    uint8_t  inited;
} frodhes_mem_t;

#ifdef ENG_MEM_FITS
ENG_MEM_FITS("FRODHES", sizeof(frodhes_mem_t));
#else
_Static_assert(sizeof(frodhes_mem_t) <= 34816u, "FRODHES state over ENG_MEM_PART");
#endif

static int32_t frodhes_side[NPART][CTL];
static uint8_t frodhes_sd[NPART];

static void frodhes_note_on(track_t *t, voice_t *v)
{
    uint32_t p_idx = (uint32_t)(t - trk) % NPART;
    uint32_t vi = (uint32_t)(v - t->v);
    if (vi >= FRODHES_POLY) return;
    frodhes_mem_t *fm = (frodhes_mem_t *)ENG_MEM(p_idx);
    if (!fm->preset_valid || fm->last_preset != t->preset) {
        for (uint32_t j = 0u; j < FRODHES_POLY; j++) {
            memset(&fm->v[j], 0, sizeof(fm->v[j]));
            flm_hiir_2x_init(&fm->v[j].hiir);
            flm_hiir_2x_init(&fm->v[j].hiir_up);
            flm_adaa2_init(&fm->v[j].adaa2_pk);
            flm_adaa2_init(&fm->v[j].adaa2_out);
        }
        fm->last_preset = t->preset;
        fm->preset_valid = 1u;
    }
    uint32_t model = (uint32_t)clamp(t->p[P_E0], 0, FRD_MDL_N - 1);
    float hard01 = (float)clamp(t->p[P_E1], 0, 127) * (1.0f / 127.0f);
    float bell01 = (float)clamp(t->p[P_E2], 0, 127) * (1.0f / 127.0f);
    float dec01  = (float)clamp(t->p[P_E3], 0, 127) * (1.0f / 127.0f);
    float vel01  = flm_clampf((float)v->vel * (1.0f / 127.0f), 0.08f, 1.0f);
    uint32_t seed = (v->age * 2654435761u) ^ ((p_idx + 1u) * 0x9E3779B9u) ^ ((vi + 1u) * 0x85EBCA6Bu) ^ 0x46524401u;
    float f0_hz = 440.0f * flm_exp2f(((float)v->pitch16 * (1.0f / 16.0f) - 69.0f) * (1.0f / 12.0f));
    fl_frodhes_note_on(&fm->v[vi], (float)FS, model, hard01, t->p[P_E1], bell01, dec01,
                       vel01, seed, f0_hz, pitch_inc((uint32_t)v->pitch16));
}

static void frodhes_block(track_t *t)
{
    uint32_t p_idx = (uint32_t)(t - trk) % NPART;
    frodhes_mem_t *fm = (frodhes_mem_t *)ENG_MEM(p_idx);
    float rate01 = (float)clamp(t->p[P_E4], 0, 127) * (1.0f / 127.0f);
    float hz = 0.40f + 11.10f * rate01 * rate01;
    uint32_t inc = (uint32_t)(hz * ((float)CTL / (float)FS) * 4294967296.0f);
    if (!fm->inited) {
        fm->trem_ph = 0u;
        fm->trem_lfo_prev = 0.0f;
        fm->trem_lfo_cur = 0.0f;
        fm->inited = 1u;
    }
    fm->trem_lfo_prev = fm->trem_lfo_cur;
    fm->trem_ph += inc;
    fm->trem_lfo_cur = flm_sin_turns((float)fm->trem_ph * (1.0f / 4294967296.0f));
}

static void frodhes_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    uint32_t p_idx = (uint32_t)(t - trk) % NPART;
    uint32_t vi = (uint32_t)(v - t->v);
    if (vi >= FRODHES_POLY || n == 0u || n > CTL) return;
    frodhes_mem_t *fm = (frodhes_mem_t *)ENG_MEM(p_idx);
    const int16_t *p = t->p;

    uint32_t model = (uint32_t)clamp(p[P_E0], 0, FRD_MDL_N - 1);
    float hard01 = (float)clamp(p[P_E1], 0, 127) * (1.0f / 127.0f);
    float bell01 = (float)clamp(p[P_E2], 0, 127) * (1.0f / 127.0f);
    float dec01  = (float)clamp(p[P_E3], 0, 127) * (1.0f / 127.0f);
    float tone_p = flm_clampf((float)p[P_E6] + (float)m->cutoff * (1.0f / 256.0f), 0.0f, 127.0f);
    float drv01  = flm_clampf(((float)p[P_E7] + (float)(m->shape - (64 << 8)) * (1.0f / 256.0f)) * (1.0f / 127.0f), 0.0f, 1.0f);
    uint32_t base_inc = m->inc ? m->inc : 1u;
    float f0_hz_blk = (m && m->inc > 0u)
        ? ((float)m->inc * ((float)FS / 4294967296.0f))
        : (440.0f * flm_exp2f(((float)v->note - 69.0f) * (1.0f / 12.0f)));

    float y_buf[CTL];
    fl_frodhes_render_voice_f32(&fm->v[vi], (float)FS, model, hard01, p[P_E1], bell01, dec01,
                                tone_p, drv01, base_inc, f0_hz_blk,
                                (uint8_t)(v->gate ? 1u : 0u), (uint8_t)v->stage, y_buf, n);
    for (uint32_t i = 0u; i < n; i++)
        out[i] += voice_amp((int32_t)(y_buf[i] * 34000.0f), m, i);
}

static uint32_t frodhes_post(track_t *t, int32_t *out, uint32_t n)
{
    uint32_t p_idx = (uint32_t)(t - trk) % NPART;
    frodhes_mem_t *fm = (frodhes_mem_t *)ENG_MEM(p_idx);
    uint32_t model = (uint32_t)clamp(t->p[P_E0], 0, FRD_MDL_N - 1);
    const fl_frodhes_spec_t *sp = &FL_FRODHES_SPEC[model];
    float dep01 = (float)clamp(t->p[P_E5], 0, 127) * (1.0f / 127.0f);
    float mono_d_tgt = (dep01 > 0.004f) ? (dep01 * sp->mono_trem * 0.55f) : 0.0f;
    float pan_d_tgt  = (dep01 > 0.004f) ? (dep01 * sp->pan_trem  * 0.85f) : 0.0f;
    int any = 0;

    frodhes_sd[p_idx] = 0u;
    if (n == 0u || n > CTL) return 0u;
    if (dep01 <= 0.004f && fm->mono_d_cur <= 1e-4f && fm->pan_d_cur <= 1e-4f) {
        fm->mono_d_cur = 0.0f; fm->pan_d_cur = 0.0f; return 0u;
    }
    for (uint32_t i = 0u; i < n; i++) { if (out[i] != 0) { any = 1; break; } }
    if (!any) {
        fm->mono_d_cur += (mono_d_tgt - fm->mono_d_cur) * 0.5f;
        fm->pan_d_cur  += (pan_d_tgt  - fm->pan_d_cur)  * 0.5f;
        if (fm->mono_d_cur <= 1e-4f) fm->mono_d_cur = 0.0f;
        if (fm->pan_d_cur  <= 1e-4f) fm->pan_d_cur  = 0.0f;
        return 0u;
    }

    float lfo0 = fm->trem_lfo_prev;
    float d_lfo = (fm->trem_lfo_cur - lfo0) / (float)n;
    float mono_d = fm->mono_d_cur, pan_d = fm->pan_d_cur;
    for (uint32_t i = 0u; i < n; i++) {
        float lfo = lfo0 + d_lfo * (float)i;
        float x = (float)out[i];
        mono_d += 0.04f * (mono_d_tgt - mono_d);
        pan_d  += 0.04f * (pan_d_tgt  - pan_d);
        float am = 1.0f - mono_d * (0.5f * (1.0f - lfo));
        out[i] = (int32_t)(x * am);
        frodhes_side[p_idx][i] = (int32_t)(x * (pan_d * lfo * 0.65f));
    }
    if (mono_d <= 1e-4f) mono_d = 0.0f;
    if (pan_d  <= 1e-4f) pan_d  = 0.0f;
    fm->mono_d_cur = mono_d;
    fm->pan_d_cur  = pan_d;
    frodhes_sd[p_idx] = (pan_d > 1e-4f || pan_d_tgt > 1e-4f) ? 1u : 0u;
    return 0u;
}

static const preset_t FRODHES_PRESETS[32] = {
    { "SUITCASE",        { FRD_MDL_MK1,     54,  52,  86, 44, 62,  76,  14 }, { 0,  94,  90, 52 }, 16, 0, FX(0, 22, 18, 38), PAT(6) },
    { "MARK I BARK",     { FRD_MDL_MK1,    104,  78,  72, 34, 18,  98,  88 }, { 0,  84,  76, 40 }, 22, 0, FX(4, 12, 14, 28), PAT(6) },
    { "MARK II BRIGHT",  { FRD_MDL_MK1,     96, 108,  76, 38, 30, 120,  18 }, { 0,  90,  82, 48 }, 18, 0, FX(0, 26, 20, 40), PAT(6) },
    { "LO-FI EP",        { FRD_MDL_MK1,     26,  22,  84, 26, 48,  42,  36 }, { 0,  96,  92, 58 }, 10, 0, FX(2, 30, 24, 48), PAT(5) },
    { "BELL TINE EP",    { FRD_MDL_MK1,     92, 118,  82, 52, 26, 116,   8 }, { 0,  90,  72, 50 }, 18, 0, FX(0, 24, 28, 44), PAT(7) },
    { "DYNO 80S",        { FRD_MDL_DYNO,    94, 106,  80, 48, 46, 122,  14 }, { 0,  92,  86, 52 }, 18, 0, FX(0, 44, 24, 48), PAT(6) },
    { "CHORUS E-PIANO",  { FRD_MDL_DYNO,    62,  76,  88, 36, 62,  94,  10 }, { 0,  96,  94, 58 }, 14, 0, FX(0, 52, 26, 52), PAT(5) },
    { "GLASS DYNO EP",   { FRD_MDL_DYNO,   114, 124,  74, 60, 32, 126,  16 }, { 0,  86,  64, 46 }, 20, 0, FX(0, 36, 32, 50), PAT(7) },
    { "NEOSOUL",         { FRD_MDL_DYNO,    44,  58,  90, 42, 68,  66,  18 }, { 0,  94,  92, 56 }, 14, 0, FX(0, 34, 24, 46), PAT(6) },
    { "WURLITZER 200A",  { FRD_MDL_WURLI,   78,  64,  66, 60, 58,  88,  38 }, { 0,  80,  76, 38 }, 20, 0, FX(0, 16, 14, 30), PAT(6) },
    { "SUPERTRAMP REED", { FRD_MDL_WURLI,  106,  86,  64, 68, 66, 108,  82 }, { 0,  78,  72, 34 }, 24, 0, FX(4,  8, 12, 24), PAT(6) },
    { "REED GRIT EP",    { FRD_MDL_WURLI,   96,  72,  58, 52, 36,  84,  96 }, { 0,  74,  68, 32 }, 26, 0, FX(6,  0, 10, 22), PAT(4) },
    { "SOUL RED",        { FRD_MDL_WURLI,   64,  48,  70, 74, 76,  78,  44 }, { 0,  82,  80, 40 }, 20, 0, FX(0, 18, 16, 32), PAT(6) },
    { "CLAV D6",         { FRD_MDL_CLAV,   108,  98,  46,  0,  0, 120,  42 }, { 0,  58,  28, 20 }, 24, 0, FX(0,  6, 12, 20), PAT(4) },
    { "FUNKY CLAVINET",  { FRD_MDL_CLAV,   122, 114,  38, 36, 18, 126,  68 }, { 0,  50,  18, 16 }, 28, 0, FX(4,  0, 10, 18), PAT(2) },
    { "PIANET N",        { FRD_MDL_PIANET,  56,  44,  72, 30, 22,  80,  12 }, { 0,  84,  72, 42 }, 14, 0, FX(0, 18, 18, 34), PAT(6) },
    { "ZOMBIE PIANO",    { FRD_MDL_PIANET,  86,  70,  68, 46, 42,  98,  44 }, { 0,  80,  66, 38 }, 18, 0, FX(2, 14, 16, 30), PAT(6) },
    { "CELESTA",         { FRD_MDL_CELESTA, 82, 112,  84, 22, 16, 120,   4 }, { 0,  88,  48, 60 }, 10, 0, FX(0, 16, 30, 56), PAT(7) },
    { "TOY PIANO",       { FRD_MDL_CELESTA,122, 124,  52,  0,  0, 126,  18 }, { 0,  56,  14, 30 }, 16, 0, FX(0,  8, 24, 42), PAT(7) },
    { "JAZZ VIBES",      { FRD_MDL_VIBES,   52,  66,  96, 42, 72,  94,   4 }, { 0,  98,  80, 68 }, 10, 0, FX(0, 14, 24, 52), PAT(7) },
    { "SLOW VIBRAPHONE", { FRD_MDL_VIBES,   38,  48, 110, 22, 82,  76,   2 }, { 0, 108,  92, 78 },  8, 0, FX(0, 18, 30, 60), PAT(5) },
    { "ROSEWOOD MARIMBA",{ FRD_MDL_MARIMBA, 58,  42,  42,  0,  0,  64,   4 }, { 0,  52,  16, 26 }, 16, 0, FX(0,  8, 18, 36), PAT(3) },
    { "BALAFON",         { FRD_MDL_MARIMBA, 98,  96,  48, 34, 22, 108,  16 }, { 0,  56,  18, 28 }, 20, 0, FX(0, 12, 22, 38), PAT(3) },
    { "DREAM E-PIANO",   { FRD_MDL_MK1,     62,  92, 102, 32, 86,  86,  14 }, { 2, 102,  94, 74 }, 16, 0, FX(0, 46, 36, 62), PAT(5) },
    { "RMI 368X PIANO",  { FRD_MDL_RMI368X, 88,  76,  78, 28, 18, 108,  18 }, { 0,  86,  68, 44 }, 16, 0, FX(0, 18, 16, 34), PAT(6) },
    { "RMI HARPSICHORD", { FRD_MDL_RMI368X,118, 104,  58,  0,  0, 124,  26 }, { 0,  68,  34, 28 }, 20, 0, FX(0, 12, 14, 26), PAT(6) },
    { "RMI PROG ORGAN",  { FRD_MDL_RMI368X, 74,  88,  98, 46, 48, 102,  42 }, { 0,  94,  92, 48 }, 14, 0, FX(4, 32, 20, 42), PAT(4) },
    { "TINE FM CRYSTAL", { FRD_MDL_TINEFM,  96, 118,  88, 38, 34, 122,  10 }, { 0,  92,  76, 56 }, 18, 0, FX(0, 38, 28, 54), PAT(7) },
    { "TINE FM BALLAD",  { FRD_MDL_TINEFM,  58,  84,  96, 32, 56,  92,   8 }, { 2,  98,  88, 62 }, 14, 0, FX(0, 44, 30, 58), PAT(5) },
    { "TINE FM GROOVE",  { FRD_MDL_TINEFM, 108,  96,  70, 52, 28, 114,  28 }, { 0,  80,  62, 36 }, 22, 0, FX(0, 20, 18, 32), PAT(6) },
    { "ROCK WURLI BARK", { FRD_MDL_WURLI,  112,  94,  68, 48, 32, 116,  72 }, { 0,  78,  60, 32 }, 24, 0, FX(4, 14, 16, 28), PAT(6) },
    { "PROG CLAV DRIVE", { FRD_MDL_CLAV,   118, 110,  44, 34, 16, 124,  78 }, { 0,  54,  24, 18 }, 28, 0, FX(4, 12, 14, 24), PAT(4) },
};

static const engine_t ENG_FRODHES = {
    .name       = "FRODHES",
    .page_title = { "TINE MDL", "PICKUP" },
    .edit = {
        { "MODEL",  F_ENUM,   0, FRD_MDL_N - 1,  0, N_FRODHES_MODEL, 0 },
        { "HARD",   F_PCT,    0, 127,           64, 0,               0 },
        { "BELL",   F_PCT,    0, 127,           56, 0,               0 },
        { "DECAY",  F_PCT,    0, 127,           74, 0,               0 },
        { "TRM RT", F_LFOHZ,  0, 127,           44, 0,               0 },
        { "TRM DP", F_PCT,    0, 127,           42, 0,               0 },
        { "TONE",   F_CUTOFF, 0, 127,           92, 0,               0 },
        { "DRIVE",  F_PCT,    0, 127,           26, 0,               0 },
    },
    .presets  = FRODHES_PRESETS,
    .npresets = NELEM(FRODHES_PRESETS),
    .knob     = { P_E0, P_E1, P_E5, P_E6 },
    .poly     = FRODHES_POLY,
    .mem      = (uint16_t)sizeof(frodhes_mem_t),
    .keep     = 0u,
    .note_on  = frodhes_note_on,
    .render   = frodhes_render,
    .block    = frodhes_block,
    .post     = frodhes_post,
};

#endif /* UNLEASHED_ENG_FRODHES_C */
