/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * #60 GRIMM (ENG_GRIMM, ENGI_GRIMM = 60u) — thin Felucca adapter delegating
 * pure C11 dark ambient & FDN cavern synthesis to
 * firmware/src/fl_orig/kernels/grimm_kernel.h. */
#ifndef UNLEASHED_ENG_GRIMM_C
#define UNLEASHED_ENG_GRIMM_C

#include "../dsp_float.h"
#include "../../fl_simd.h"
#include "../../fl_orig/kernels/grimm_kernel.h"

#ifndef ENGI_GRIMM
#define ENGI_GRIMM 60u
#endif

#define GRIMM_POLY     12u
#define GRIMM_TAPE_LEN FL_GRIMM_TAPE_LEN
#define GRIMM_L0       FL_GRIMM_L0
#define GRIMM_L1       FL_GRIMM_L1
#define GRIMM_L2       FL_GRIMM_L2
#define GRIMM_L3       FL_GRIMM_L3
#define GRIMM_FDN_LEN  FL_GRIMM_FDN_LEN
#define GRIMM_TAIL_MAX FL_GRIMM_TAIL_MAX

enum {
    GRM_MDL_ABYSS = FL_GRM_MDL_ABYSS,
    GRM_MDL_CRYPT = FL_GRM_MDL_CRYPT,
    GRM_MDL_DREAM = FL_GRM_MDL_DREAM,
    GRM_MDL_CHOIR = FL_GRM_MDL_CHOIR,
    GRM_MDL_N = FL_GRM_MDL_N
};

static const char *const N_GRIMM_MODE[GRM_MDL_N] = {
    "ABYSS", "CRYPT", "DREAM", "CHOIR"
};

typedef fl_grimm_vst_t grimm_vst_t;

typedef struct {
    grimm_vst_t     v[GRIMM_POLY];
    fl_grimm_post_t post;
} grimm_mem_t;

#ifdef ENG_MEM_FITS
ENG_MEM_FITS("GRIMM", sizeof(grimm_mem_t));
#else
_Static_assert(sizeof(grimm_mem_t) <= 34816u, "GRIMM state over ENG_MEM_PART");
#endif

static int32_t grimm_side[NPART][CTL];
static uint8_t grimm_sd[NPART];

static void grimm_note_on(track_t *t, voice_t *v)
{
    uint32_t p_idx = (uint32_t)(t - trk) % NPART;
    uint32_t vi = (uint32_t)(v - t->v);
    if (vi >= GRIMM_POLY) return;
    grimm_mem_t *gm = (grimm_mem_t *)ENG_MEM(p_idx);
    uint32_t seed = (v->age * 2654435761u) ^ ((p_idx + 1u) * 0x9E3779B9u) ^ ((vi + 1u) * 0x85EBCA6Bu) ^ 0x60606752u;
    fl_grimm_note_on(&gm->v[vi], (float)v->ph[0] * (1.0f / 4294967296.0f), seed);
}

static void grimm_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    uint32_t p_idx = (uint32_t)(t - trk) % NPART;
    uint32_t vi = (uint32_t)(v - t->v);
    if (vi >= GRIMM_POLY || n == 0u || n > CTL) return;
    grimm_mem_t *gm = (grimm_mem_t *)ENG_MEM(p_idx);
    const int16_t *p = t->p;

    uint32_t mode = (uint32_t)clamp(p[P_E7], 0, GRM_MDL_N - 1);
    float dark01  = flm_clampf(((float)p[P_E0] + (float)(m->shape - (64 << 8)) * (1.0f / 256.0f)) * (1.0f / 127.0f), 0.0f, 1.0f);
    float det01   = (float)clamp(p[P_E1], 0, 127) * (1.0f / 127.0f);
    float ghost01 = (float)clamp(p[P_E2], 0, 127) * (1.0f / 127.0f);
    float dust01  = (float)clamp(p[P_E3], 0, 127) * (1.0f / 127.0f);
    int32_t cut_q8 = (p[P_E4] << 8) + m->cutoff + ((v->pitch16 - 54 * 16) << 1);
    float cut_c = flm_clampf((float)cut_q8 * (1.0f / 256.0f), 0.0f, 127.0f);
    uint32_t base_inc = m->inc ? m->inc : 1u;
    float dt_base = (float)base_inc * (1.0f / 4294967296.0f);

    float y_buf[CTL];
    fl_grimm_render_voice_f32(&gm->v[vi], (float)FS, mode, dark01, det01, ghost01, dust01, cut_c, dt_base, y_buf, n);
    for (uint32_t i = 0u; i < n; i++)
        out[i] += voice_amp((int32_t)(y_buf[i] * 29000.0f), m, i);
}

static uint32_t grimm_post(track_t *t, int32_t *out, uint32_t n)
{
    uint32_t p_idx = (uint32_t)(t - trk) % NPART;
    grimm_mem_t *gm = (grimm_mem_t *)ENG_MEM(p_idx);
    float wow01 = (float)clamp(t->p[P_E5], 0, 127) * (1.0f / 127.0f);
    float cav01 = (float)clamp(t->p[P_E6], 0, 127) * (1.0f / 127.0f);
    int any_in = 0;

    grimm_sd[p_idx] = 0u;
    if (n == 0u || n > CTL) return 0u;
    for (uint32_t i = 0u; i < n; i++) { if (out[i] != 0) { any_in = 1; break; } }
    if (any_in) gm->post.tail_left = (cav01 > 0.02f) ? GRIMM_TAIL_MAX : 12u;
    else if (gm->post.tail_left > 0u) gm->post.tail_left--;
    else return 0u;

    float in_x[CTL], mid_out[CTL], side_out[CTL];
    for (uint32_t i = 0u; i < n; i++) in_x[i] = (float)out[i] * (1.0f / 32768.0f);
    uint32_t res = fl_grimm_post_f32(&gm->post, (float)FS, wow01, cav01, in_x, mid_out, side_out, n);
    for (uint32_t i = 0u; i < n; i++) {
        out[i] = (int32_t)(mid_out[i] * 29000.0f);
        grimm_side[p_idx][i] = (int32_t)(side_out[i] * 29000.0f);
    }
    grimm_sd[p_idx] = 1u;
    return res;
}

static const preset_t GRIMM_PRESETS[27] = {
    { "VOID DRONE", { 84, 58, 56, 36, 68, 46, 86, GRM_MDL_ABYSS }, { 42, 92, 118, 86 }, 14, 0, FX(0, 32, 34, 68), PAT(5) },
    { "CATACOMB", { 66, 48, 72, 28, 74, 34, 92, GRM_MDL_CRYPT }, { 24, 88, 114, 78 }, 18, 0, FX(0, 26, 38, 72), PAT(5) },
    { "DEATH DRUM", { 72, 62, 64, 78, 70, 74, 84, GRM_MDL_DREAM }, { 36, 90, 116, 82 }, 16, 0, FX(0, 38, 42, 66), PAT(5) },
    { "GHOST CHOIR", { 54, 44,108, 22, 86, 42, 88, GRM_MDL_CHOIR }, { 46, 94, 120, 88 }, 14, 0, FX(0, 34, 36, 74), PAT(5) },
    { "CRYPTS",   { 62, 36, 42, 18, 80, 24, 76, GRM_MDL_CRYPT }, { 12, 84, 112, 64 }, 20, 0, FX(0, 22, 30, 62), PAT(6) },
    { "VHS FOG",  { 78, 68, 52, 96, 62, 92, 78, GRM_MDL_DREAM }, { 32, 88, 114, 76 }, 12, 0, FX(0, 42, 46, 64), PAT(5) },
    { "OBSIDIAN", { 96, 52, 34, 24, 60, 32, 96, GRM_MDL_ABYSS }, { 38, 92, 118, 84 }, 16, 0, FX(0, 28, 36, 70), PAT(5) },
    { "NOCTURNE", { 58, 46, 82, 30, 78, 48, 82, GRM_MDL_CHOIR }, { 28, 88, 114, 74 }, 18, 0, FX(0, 30, 34, 66), PAT(6) },
    { "MOSS TOMB", { 74, 40, 60, 44, 68, 54, 90, GRM_MDL_CRYPT }, { 20, 86, 112, 70 }, 16, 0, FX(0, 24, 38, 68), PAT(5) },
    { "TAPE ROT", { 82, 74, 48,112, 58,116, 74, GRM_MDL_DREAM }, { 26, 84, 110, 68 }, 14, 0, FX(4, 36, 48, 60), PAT(5) },
    { "BLACK WAVEGUIDE", { 88, 64, 38, 20, 72, 38, 86, GRM_MDL_ABYSS }, { 14, 84, 110, 66 }, 22, 1, FX(6, 20, 28, 58), PAT(2) },
    { "SPECTRAL TOMB", { 48, 56,118, 26, 92, 52, 94, GRM_MDL_CHOIR }, { 40, 92, 118, 86 }, 14, 0, FX(0, 38, 40, 76), PAT(5) },
    { "DEEP SEA", { 98, 50, 68, 18, 56, 58, 98, GRM_MDL_ABYSS }, { 48, 96, 120, 90 }, 12, 0, FX(0, 34, 42, 78), PAT(5) },
    { "RUST ORGAN", { 52, 34, 46, 48, 84, 64, 72, GRM_MDL_CRYPT }, {  6, 80, 114, 56 }, 18, 0, FX(4, 24, 30, 56), PAT(6) },
    { "HOLLOW METAL", { 68, 54, 92, 34, 76, 44, 88, GRM_MDL_CHOIR }, { 34, 90, 116, 80 }, 16, 0, FX(0, 32, 36, 70), PAT(5) },
    { "ASH WIND", { 76, 78, 74, 88, 74, 68, 92, GRM_MDL_DREAM }, { 44, 92, 116, 84 }, 14, 0, FX(0, 40, 44, 72), PAT(13) },
    { "DUNGEON",  { 60, 32, 54, 24, 82, 28, 78, GRM_MDL_CRYPT }, {  8, 82, 110, 58 }, 20, 0, FX(0, 20, 32, 62), PAT(6) },
    { "WRAITH",   { 64, 66,112, 40, 88, 60, 96, GRM_MDL_CHOIR }, { 36, 90, 116, 82 }, 16, 0, FX(0, 36, 44, 76), PAT(13) },
    { "DUSK PAD", { 70, 52, 62, 52, 72, 62, 82, GRM_MDL_DREAM }, { 38, 90, 118, 80 }, 14, 0, FX(0, 38, 38, 66), PAT(5) },
    { "SUB ABYSS", {110, 42, 28, 16, 54, 30, 84, GRM_MDL_ABYSS }, { 16, 86, 114, 68 }, 24, 1, FX(4, 18, 24, 54), PAT(2) },
    { "BELL CRY", { 46, 48, 84, 32, 94, 46, 90, GRM_MDL_CRYPT }, {  4, 88,  86, 72 }, 22, 0, FX(0, 28, 40, 72), PAT(7) },
    { "STATIC MIST", { 80, 70, 58,120, 66, 84, 80, GRM_MDL_DREAM }, { 30, 88, 114, 74 }, 14, 0, FX(4, 34, 42, 64), PAT(13) },
    { "WINTER VOID", { 66, 58, 98, 46, 80, 56, 94, GRM_MDL_CHOIR }, { 42, 92, 118, 86 }, 16, 0, FX(0, 36, 42, 74), PAT(5) },
    { "ETERNUM",  { 90, 60, 76, 38, 70, 50,104, GRM_MDL_ABYSS }, { 48, 94, 120, 92 }, 14, 0, FX(0, 40, 46, 80), PAT(5) },
    { "COSMIC:ABYSSAL CALL", {118, 68, 96, 44, 52, 64,116, GRM_MDL_ABYSS }, { 52, 98, 122, 96 }, 14, 0, FX(0, 38, 46, 84), PAT(5) },
    { "COSMIC:UMIBOZU",      {106, 76,114, 58, 60, 72,120, GRM_MDL_CHOIR }, { 48, 98, 124, 94 }, 12, 0, FX(0, 42, 48, 86), PAT(5) },
    { "COSMIC:NIDHOGG",      {122, 62, 84, 38, 48, 54,112, GRM_MDL_CRYPT }, { 44, 96, 122, 92 }, 16, 1, FX(4, 34, 42, 82), PAT(2) },
};

static const engine_t ENG_GRIMM = {
    .name       = "GRIMM",
    .page_title = { "DARK OSC", "CAVERN" },
    .edit = {
        { "DARKNS", F_PCT,    0, 127,          64, 0,            0 },
        { "DETUNE", F_PCT,    0, 127,          48, 0,            0 },
        { "GHOST",  F_PCT,    0, 127,          68, 0,            0 },
        { "DUST",   F_PCT,    0, 127,          36, 0,            0 },
        { "TONE",   F_CUTOFF, 0, 127,          74, 0,            0 },
        { "WOW/FL", F_PCT,    0, 127,          44, 0,            0 },
        { "CAVERN", F_PCT,    0, 127,          78, 0,            0 },
        { "MODE",   F_ENUM,   0, GRM_MDL_N - 1, 0, N_GRIMM_MODE, 0 },
    },
    .presets  = GRIMM_PRESETS,
    .npresets = NELEM(GRIMM_PRESETS),
    .knob     = { P_E2, P_E3, P_E5, P_E6 },
    .poly     = GRIMM_POLY,
    .mem      = (uint16_t)sizeof(grimm_mem_t),
    .keep     = 0u,
    .note_on  = grimm_note_on,
    .render   = grimm_render,
    .post     = grimm_post,
};

#endif /* UNLEASHED_ENG_GRIMM_C */
