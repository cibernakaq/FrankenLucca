/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 * Engine #51 PHYS 2 (WGUIDE) — Thin Felucca adapter delegating pure C11 DSP
 * to firmware/src/fl_orig/kernels/wguide_kernel.h. */
#ifndef UNLEASHED_ENG_WGUIDE_C
#define UNLEASHED_ENG_WGUIDE_C

#include "../ul_dsp_compat.h"
#include "../../fl_orig/kernels/wguide_kernel.h"

#define WG_POLY       FL_WG_POLY
#define WG_DLEN       FL_WG_DLEN
#define WG_ECHAR_DLEN FL_WG_ECHAR_DLEN
#define WG_SYM_N      FL_WG_SYM_N

enum {
    WG_BOW = FL_WG_BOW,
    WG_JET = FL_WG_JET,
    WG_PLK = FL_WG_PLK,
    WG_BAR = FL_WG_BAR,
    WG_OCARINA = FL_WG_OCARINA,
    WG_EGTR = FL_WG_EGTR,
    WG_ECHAR = FL_WG_ECHAR,
    WG_MOD_N = FL_WG_MOD_N
};
static const char *const N_WG_MODEL[WG_MOD_N] = { "STRBOW", "AIRJET", "PLUCK+", "BARBEL", "OCARNA", "E-GTR", "E-CHAR" };

#define WG_BAR_MODES  FL_WG_BAR_MODES
#define WG_BODY_MODES FL_WG_BODY_MODES

typedef fl_wg_voice_t wg_vst_t;
typedef fl_wg_mem_t   wg_mem_t;
ENG_MEM_FITS("PHYS 2", sizeof(wg_mem_t));

#if !defined(__PI32V2__)
static fl_wg_yb_spring_t yb_sp[NTRK] __attribute__((section(".pool")));
#endif

static inline void wg_fill_in(const track_t *t, const voice_t *v, const vmod_t *m, fl_orig_voice_in_t *in)
{
    uint32_t k;
    in->sample_rate = (float)FS;
    in->freq_hz     = 0.0f;
    in->pitch_mul   = 1.0f;
    in->vel         = (float)clamp((int32_t)v->vel, 0, 127) * (1.0f / 127.0f);
    in->vel_raw     = (float)clamp((int32_t)v->vel, 0, 127);
    in->aftertouch  = (float)clamp((int32_t)t->at, 0, 127) * (1.0f / 127.0f);
    in->mod_cutoff  = m ? m->cutoff : 0;
    in->mod_timbre  = m ? m->shape : (64 << 8);
    in->env_amp_q15 = m ? m->envq15 : 32767;
    for (k = 0u; k < 8u; k++) {
        in->p[k] = t->p[P_E0 + k];
    }
    in->note       = v->note;
    in->preset_idx = t->preset;
    in->gate       = (uint8_t)(v->gate ? 1u : 0u);
    in->pad_       = 0u;
}

static inline void wg_sartic_to_k(const ul_sartic_cfg_t *src, fl_wg_sartic_cfg_t *dst)
{
    dst->tech          = src->tech;
    dst->pick_pos      = src->pick_pos;
    dst->depth         = src->depth;
    dst->flags         = src->flags;
    dst->stroke_tog    = src->stroke_tog;
    dst->oneshot       = src->oneshot;
    dst->pick_override = src->pick_override;
    dst->pad_          = 0u;
}

static void wg_note_on(track_t *t, voice_t *v)
{
    uint32_t p = (uint32_t)(t - trk);
    wg_mem_t *wm = (wg_mem_t *)ENG_MEM(p);
    uint32_t vi = (uint32_t)(v - t->v);
    fl_orig_voice_in_t in;
    fl_wg_sartic_cfg_t sk;
    uint32_t inc;

    if (vi >= WG_POLY) {
        return;
    }
    ul_sartic_ensure_init(p);
    wg_fill_in(t, v, NULL, &in);
    wg_sartic_to_k(&ul_sartic_cfg[p], &sk);
    inc = pitch_inc(v->pitch16);
    fl_wg_note_on(wm, vi, &in, inc, v->age, clamp(t->mw, 0, 127), clamp(t->at, 0, 127), &sk);
    ul_sartic_cfg[p].stroke_tog = sk.stroke_tog;
    ul_sartic_cfg[p].oneshot    = sk.oneshot;
    v->s[0] = 1;
}

static void wg_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    uint32_t p = (uint32_t)(t - trk);
    wg_mem_t *wm = (wg_mem_t *)ENG_MEM(p);
    uint32_t vi = (uint32_t)(v - t->v);
    fl_orig_voice_in_t in;
    fl_wg_sartic_cfg_t sk;
    int32_t raw[CTL];
    uint32_t i;

    if (vi >= WG_POLY || n == 0u || n > CTL) {
        return;
    }
    ul_sartic_ensure_init(p);
    wg_fill_in(t, v, m, &in);
    wg_sartic_to_k(&ul_sartic_cfg[p], &sk);
    fl_wg_render_raw(wm, vi, &in, &sk, clamp(t->mw, 0, 127), clamp(t->at, 0, 127),
                     m ? m->inc : 0u, m ? m->shape : (64 << 8), raw, n);
    for (i = 0u; i < n; i++) {
        out[i] += voice_amp(raw[i], m, i);
    }
}

static uint32_t wg_post(track_t *t, int32_t *out, uint32_t n)
{
    uint32_t p = (uint32_t)(t - trk);
    wg_mem_t *wm = (wg_mem_t *)ENG_MEM(p);
    int16_t params[8];
    uint32_t k;
    for (k = 0u; k < 8u; k++) {
        params[k] = t->p[P_E0 + k];
    }
#if !defined(__PI32V2__)
    return fl_wg_post(wm, &yb_sp[p % NTRK], params, t->engine, t->preset, out, n);
#else
    return fl_wg_post(wm, params, t->engine, t->preset, out, n);
#endif
}

static const preset_t PHYS2_PRESETS[] = {
    /* MODEL, EXCT, DISP, POS, DAMP, TIMB, BODY, SYMP | {A D S R}, fenv, mono, FX */
    {"INIT",      {WG_PLK, 80,  24, 32, 92,  48,  64, 24}, { 0, 72,  64, 34}, 16, 0, FX(0,  0,  0,  0), PAT(3)},
    {"SOLO CELLO", {WG_BOW, 88,  18, 26, 78,  42,  96, 36}, {32, 86, 118, 48}, 18, 1, FX(0, 14, 16, 44), PAT(4)},
    {"VIOLIN BOWED", {WG_BOW, 96,  22, 20, 94,  58,  84, 28}, {28, 84, 116, 42}, 22, 0, FX(0, 18, 18, 48), PAT(4)},
    {"ERHU SILK", {WG_BOW, 92,  30, 18, 88,  72,  76, 40}, {24, 80, 120, 44}, 24, 1, FX(0, 16, 28, 52), PAT(4)},
    {"SHAKUHACHI FLUTE", {WG_JET, 94,  34, 48, 82,  76,  62, 20}, {18, 78, 112, 38}, 20, 1, FX(0, 10, 32, 58), PAT(4)},
    {"CONCERT FLUTE", {WG_JET, 84,  24, 40, 92,  26,  54, 18}, {14, 76, 116, 36}, 16, 0, FX(0, 12, 22, 46), PAT(3)},
    {"BAMBOO PANPIPE", {WG_JET, 78,  42, 60, 72,  80,  88, 32}, {10, 74, 108, 34}, 14, 0, FX(0, 18, 28, 44), PAT(6)},
    {"NYLON GUITAR", {WG_PLK, 68,  14, 44, 74,  36,  92, 22}, { 0, 68,  32, 42}, 18, 0, FX(0,  8, 18, 36), PAT(3)},
    {"12-STRING", {WG_PLK, 86,  38, 28, 98,  64,  78, 72}, { 0, 74,  28, 48}, 24, 0, FX(0, 26, 20, 38), PAT(3)},
    {"SITAR SYMPATHETIC", {WG_PLK, 92,  62, 16, 94,  88,  68, 98}, { 0, 78,  36, 54}, 26, 1, FX(4, 12, 26, 44), PAT(4)},
    {"KOTO PLUCK", {WG_PLK, 96,  48, 22, 90,  76,  72, 64}, { 0, 64,  18, 38}, 28, 0, FX(0, 14, 24, 42), PAT(3)},
    {"HARPSICHORD", {WG_PLK, 108, 44, 12, 112, 74,  60, 34}, { 0, 70,  16, 28}, 30, 0, FX(0, 10, 14, 30), PAT(13)},
    {"BOWED BASS", {WG_BOW, 98,  12, 34, 62,  32, 108, 44}, {26, 82, 116, 40}, 20, 1, FX(6,  8, 10, 26), PAT(8)},
    {"GAMELAN 2", {WG_BAR, 102, 54, 40, 96,  96,  48, 52}, { 0, 82,  14, 68}, 22, 0, FX(0, 20, 30, 56), PAT(7)},
    {"MARIMBA WOOD", {WG_BAR, 72,  18, 56, 70,  18,  98, 20}, { 0, 58,   8, 36}, 16, 0, FX(0,  8, 20, 34), PAT(6)},
    {"JAZZ VIBE", {WG_BAR, 82,  28, 46, 86,  44,  62, 36}, { 0, 76,  18, 56}, 18, 0, FX(0, 24, 26, 44), PAT(6)},
    {"TIBETAN BOWL", {WG_BOW, 76,  68, 50, 98,  84,  44, 88}, {38, 92, 110, 78}, 12, 0, FX(0, 28, 34, 68), PAT(5)},
    {"TUBULAR BELL", {WG_BAR, 112, 62, 32, 104, 108, 38, 60}, { 0, 88,  12, 74}, 24, 0, FX(0, 18, 32, 64), PAT(7)},
    {"KALIMBA 2", {WG_BAR, 78,  22, 38, 80,  30,  94, 28}, { 0, 52,  10, 32}, 14, 0, FX(0, 12, 24, 40), PAT(3)},
    {"HURDY GURDY DRONE", {WG_BOW, 102, 46, 20, 84,  78,  86, 86}, {16, 88, 122, 46}, 20, 0, FX(8, 22, 18, 42), PAT(5)},
    {"GLASS FLUTE",  {WG_JET, 88,  48, 36, 106, 32,  40, 56}, {24, 86, 112, 62}, 16, 0, FX(0, 26, 36, 62), PAT(5)},
    {"PEDAL STEEL", {WG_PLK, 76,  32, 42, 88,  40,  72, 68}, {12, 84,  68, 52}, 18, 0, FX(0, 30, 32, 54), PAT(4)},
    {"BOTTLE BLOW", {WG_JET, 70,  16, 64, 68,  34,  90, 24}, {10, 74, 110, 38}, 14, 0, FX(0, 10, 26, 48), PAT(6)},
    {"ICE CELESTA", {WG_BAR, 88,  42, 26, 108, 92,  32, 48}, { 0, 74,  14, 64}, 22, 0, FX(0, 22, 34, 60), PAT(7)},
    {"HELMHOLTZ RESO", {WG_BOW, 96,  28, 22, 94,  68,  96, 68}, {24, 88, 118, 56}, 20, 0, FX(0, 26, 30, 62), PAT(5)},
    {"SHAKUHACHI CLOUD", {WG_JET, 94,  38, 42, 88,  78,  76, 48}, {20, 86, 116, 54}, 18, 0, FX(0, 24, 32, 64), PAT(4)},
    {"ALTO C OCARINA", {WG_OCARINA, 82, 24, 52,  92, 42,  68,  0}, {10, 74, 114, 34}, 14, 0, FX(0,  8, 18, 42), PAT(3)},
    {"SOPRANO OCARINA", {WG_OCARINA, 88, 20, 74, 108, 30,  44,  0}, { 6, 70, 116, 28}, 16, 0, FX(0,  6, 16, 38), PAT(3)},
    {"BASS C OCARINA", {WG_OCARINA, 76, 28, 30,  68, 78,  96, 12}, {18, 82, 112, 44}, 12, 1, FX(0, 10, 20, 46), PAT(4)},
    {"PRE-COLUMBIAN OCARINA", {WG_OCARINA, 96, 52, 22,  64, 98, 104, 18}, {14, 80, 110, 46}, 18, 1, FX(2, 14, 28, 54), PAT(4)},
    {"DOUBLE OCARINA", {WG_OCARINA, 84, 26, 56,  94, 48,  72, 82}, {12, 78, 116, 48}, 16, 0, FX(0, 14, 26, 52), PAT(5)},
    {"FAIRY WIND OCARINA", {WG_OCARINA, 78, 34, 62, 102, 24,  58, 28}, {16, 84, 118, 58}, 14, 0, FX(0, 24, 38, 74), PAT(5)},

    /* 32..39: World Musical Traditions Wind & Bowed Pack */
    {"ANDEAN QUENA FLUTE", {WG_JET, 86, 26, 44, 88, 54, 78, 22}, {12, 76, 114, 38}, 18, 0, FX(0, 12, 26, 54), PAT(4)},
    {"ANDEAN ZAMPONA",   {WG_JET, 92, 32, 52, 84, 62, 82, 38}, {10, 74, 112, 42}, 16, 0, FX(0, 16, 30, 58), PAT(5)},
    {"TARKA REED",{WG_JET, 96, 46, 34, 80, 82, 86, 30}, { 8, 76, 114, 36}, 20, 0, FX(2, 14, 24, 48), PAT(6)},
    {"NEY REED",  {WG_JET, 94, 38, 56, 82, 76, 72, 28}, {16, 80, 116, 46}, 18, 0, FX(0, 14, 32, 62), PAT(4)},
    {"BANSURI FLUTE",{WG_JET, 82, 22, 46, 86, 34, 80, 24}, {18, 78, 116, 44}, 16, 0, FX(0, 12, 28, 58), PAT(5)},
    {"ERHU TWO-STRING", {WG_BOW, 90, 28, 20, 90, 68, 84, 44}, {22, 82, 118, 46}, 22, 0, FX(0, 18, 28, 56), PAT(4)},
    {"SHAKUHACHI MURA",{WG_JET, 96, 40, 50, 84, 84, 68, 24}, {14, 78, 114, 42}, 20, 0, FX(0, 14, 34, 64), PAT(5)},
    {"DUDUK REED",{WG_BOW, 84, 18, 32, 74, 48, 96, 32}, {26, 84, 118, 50}, 16, 0, FX(0, 16, 26, 58), PAT(5)},

    /* 40..45: Pre-Columbian Andean Archaeoacoustic (6) */
    {"CARAL BONE FLUTE",    {WG_JET,     98, 52, 22, 104, 64,  46, 14}, { 6, 70, 108, 30}, 24, 1, FX(0,  8, 22, 56), PAT(4)},
    {"NASCA CLAY ANTARA",   {WG_JET,     80, 18, 66,  70, 42, 108, 42}, {16, 78, 114, 44}, 14, 0, FX(0, 12, 26, 62), PAT(5)},
    {"MOCHE WATER WHISTLE", {WG_OCARINA, 92, 64, 82,  78, 86, 116, 56}, {28, 84, 112, 54}, 16, 1, FX(0, 18, 34, 72), PAT(5)},
    {"ANDEAN PINKUYLLU",    {WG_JET,    106, 68, 18,  96, 78,  74, 24}, { 4, 72, 116, 28}, 22, 1, FX(4, 10, 20, 50), PAT(6)},
    {"SIKU IRA-ARKA",       {WG_JET,     88, 28, 42,  78, 66,  92, 76}, { 8, 76, 110, 36}, 18, 0, FX(0, 20, 36, 58), PAT(5)},
    {"SICAN BRONZE BELL",   {WG_BAR,    116, 78, 20, 112, 118, 42, 72}, { 0, 94,  22, 84}, 26, 0, FX(0, 16, 28, 66), PAT(7)},

    /* 46..55: Living Contemporary Traditional Andean (10) */
    {"QUENACHO DEEP FLUTE", {WG_JET,     90, 22, 58,  64, 66, 114, 30}, {24, 82, 114, 48}, 14, 1, FX(0, 14, 30, 64), PAT(4)},
    {"MOHOCENO ALTIPLANO",  {WG_JET,     74, 14, 76,  52, 30, 120, 48}, {30, 86, 116, 52}, 10, 1, FX(0, 12, 24, 60), PAT(4)},
    {"TOYO BASS ZAMPONA",   {WG_JET,    104, 46, 86,  44, 84, 124, 54}, {26, 84, 108, 50}, 12, 1, FX(2, 10, 22, 56), PAT(8)},
    {"ZANKA SIKU",          {WG_JET,     86, 30, 30,  82, 60,  86, 62}, {10, 74, 112, 34}, 18, 0, FX(0, 22, 28, 52), PAT(5)},
    {"RONDADOR ECUADOR",    {WG_JET,     82, 36, 48,  94, 52,  76, 116}, { 4, 72, 110, 40}, 20, 0, FX(0, 26, 34, 58), PAT(5)},
    {"CHARANGO TREMOLO",    {WG_PLK,    102, 28, 18, 114, 82,  54, 86}, { 0, 52,  14, 24}, 26, 0, FX(0, 20, 16, 36), PAT(3)},
    {"RONROCO BARITONE",    {WG_PLK,     78, 20, 56,  76, 46, 110, 88}, { 0, 78,  28, 46}, 18, 0, FX(0, 18, 22, 46), PAT(3)},
    {"BANDURRIA CUSQUENA",  {WG_PLK,    114, 58, 14, 116, 84,  62, 74}, { 0, 66,  18, 34}, 32, 0, FX(2, 28, 20, 40), PAT(13)},
    {"ARPA ANDINA PERU",    {WG_PLK,     56, 12, 66,  92, 24,  96, 62}, { 4, 92,  46, 74}, 14, 0, FX(0, 18, 30, 62), PAT(4)},
    {"CHILLADOR CHARANGO",  {WG_PLK,    118, 62, 10, 122, 98,  52, 78}, { 0, 56,  16, 28}, 34, 0, FX(4, 24, 16, 34), PAT(13)},

    /* 56..69: Global Traditional Instruments (14) */
    {"ARABIC OUD",          {WG_PLK,     74,  8, 62,  66, 34, 122, 38}, { 2, 74,  28, 44}, 14, 1, FX(0,  8, 20, 44), PAT(4)},
    {"WEST AFRICAN KORA",   {WG_PLK,     84, 16, 38,  92, 48, 110, 78}, { 0, 84,  30, 54}, 20, 0, FX(0, 14, 26, 48), PAT(3)},
    {"TSUGARU SHAMISEN",    {WG_PLK,    124, 74, 18, 102, 92,  98, 46}, { 0, 54,  14, 28}, 34, 1, FX(8,  6, 14, 32), PAT(13)},
    {"CHINESE GUZHENG",     {WG_PLK,     94, 44, 26, 106, 68,  88, 94}, { 0, 88,  34, 62}, 26, 0, FX(0, 18, 28, 52), PAT(3)},
    {"TURKISH SAZ BAGLAMA", {WG_PLK,    104, 52, 16, 110, 78,  74, 80}, { 0, 68,  20, 38}, 28, 1, FX(2, 16, 26, 46), PAT(4)},
    {"GREEK BOUZOUKI",      {WG_PLK,    110, 40, 22, 114, 74,  80, 66}, { 0, 66,  22, 38}, 28, 0, FX(0, 24, 18, 38), PAT(3)},
    {"CELTIC HARP",         {WG_PLK,     76, 12, 42,  96, 30,  94, 68}, { 4, 90,  40, 70}, 16, 0, FX(0, 20, 30, 62), PAT(4)},
    {"PERSIAN SANTOOR",     {WG_BAR,     98, 48, 28, 112, 68,  76, 104}, { 0, 86,  18, 66}, 24, 0, FX(0, 20, 32, 56), PAT(7)},
    {"MANDE BALAFON",       {WG_BAR,     80, 14, 60,  70, 14, 118, 44}, { 0, 62,  14, 38}, 14, 0, FX(2,  8, 18, 36), PAT(6)},
    {"SHONA MBIRA",         {WG_BAR,     90, 50, 34, 102, 92, 104, 86}, { 0, 74,  16, 54}, 20, 0, FX(2, 14, 24, 48), PAT(6)},
    {"GAMELAN GENDER",      {WG_BAR,     72, 64, 36, 114, 114, 68, 104}, { 2, 96,  24, 82}, 18, 0, FX(0, 28, 30, 64), PAT(7)},
    {"MONGOLIAN MORIN KHUUR", {WG_BOW,   94, 24, 30,  70, 62, 112, 64}, {34, 88, 120, 52}, 18, 1, FX(0, 12, 24, 58), PAT(4)},
    {"CHINESE XIAO FLUTE",  {WG_JET,     76, 20, 54,  68, 40,  72, 26}, {22, 80, 116, 46}, 14, 1, FX(0, 10, 28, 66), PAT(4)},
    {"IRISH TIN WHISTLE",   {WG_JET,     94, 16, 28, 114, 18,  38, 16}, { 4, 70, 118, 24}, 20, 0, FX(0, 12, 20, 44), PAT(5)},
    /* 70..79: Electric Guitars (WG_EGTR preamp + 4x12 cab) & Yaybahar (v5.25) */
    {"CLEAN TWIN E-GTR",    {WG_EGTR,    88, 18, 42,  92, 72,  16, 20}, { 0, 82,  46, 52}, 22, 0, FX(0, 24, 24, 52), PAT(3)},
    {"JAZZ HOLLOW GTR",     {WG_EGTR,    74, 12, 86,  52, 68,  34, 14}, { 2, 78,  44, 46}, 14, 0, FX(0, 18, 20, 44), PAT(6)},
    {"CRUNCH HUMBUCKER",    {WG_EGTR,   108, 72, 22,  82, 84,  72, 22}, { 0, 84,  58, 44}, 28, 0, FX(8, 12, 18, 34), PAT(1)},
    {"SURF REVERB GTR",     {WG_EGTR,   102, 26, 16, 106, 76,  20, 18}, { 0, 74,  34, 44}, 26, 0, FX(2, 28, 40, 78), PAT(3)},
    {"YAYBAHAR",            {WG_BOW,     88, 56, 34,  58, 56, 118,116}, {32, 98, 122, 88}, 16, 0, FX(0, 14, 24, 34), PAT(5)},
    {"BLUES TWEED CRUNCH",  {WG_EGTR,    96, 48, 36,  78, 80,  44, 18}, { 0, 82,  52, 46}, 24, 0, FX(6, 12, 20, 38), PAT(2)},
    {"METAL DJENT 4X12",    {WG_EGTR,   118,104, 18,  86, 88, 112, 12}, { 0, 72,  42, 24}, 30, 0, FX(10, 8, 14, 24), PAT(1)},
    {"FUZZ SHOEGAZE",       {WG_EGTR,   106,122, 54,  70, 96,  84, 34}, { 4, 92,  68, 72}, 22, 0, FX(12,32, 42, 76), PAT(4)},
    {"STRAT QUACK FUNK",    {WG_EGTR,   112, 22, 58,  98, 54,  28, 16}, { 0, 62,  26, 30}, 26, 0, FX(0, 18, 16, 28), PAT(13)},
    {"LEAD SUSTAIN SOLO",   {WG_EGTR,   104, 86, 78,  80,108,  78, 28}, { 0, 96,  72, 64}, 24, 1, FX(8, 20, 36, 56), PAT(5)},
    /* 80..89: v5.28 Clean-room Silk & Bamboo (SiZhu-inspired, ZERO AGPL/GPL code) */
    {"DIZI BAMBOO DIMO",    {WG_JET,    102, 42, 46,  92, 92,  76, 36}, { 8, 78, 118, 38}, 22, 1, FX(0, 12, 26, 52), PAT(4)},
    {"PIPA SILK TREMOLO",   {WG_PLK,    108, 46, 16, 108, 78,  68, 84}, { 0, 62,  18, 32}, 28, 0, FX(0, 14, 22, 40), PAT(3)},
    {"ZHENG PENTATONIC",    {WG_PLK,     92, 34, 28, 104, 62,  86, 98}, { 0, 86,  30, 60}, 24, 0, FX(0, 18, 28, 52), PAT(3)},
    {"GAOHU SILK BOW",      {WG_BOW,     94, 28, 22,  96, 74,  72, 48}, {20, 82, 120, 44}, 24, 1, FX(0, 18, 28, 54), PAT(4)},
    {"YANGQIN HAMMER",      {WG_BAR,     96, 44, 24, 112, 72,  78, 96}, { 0, 80,  16, 58}, 22, 0, FX(0, 16, 26, 48), PAT(7)},
    {"SHENG FREE REED",     {WG_JET,     88, 36, 34,  86, 68,  84, 64}, {14, 84, 122, 46}, 18, 0, FX(0, 22, 28, 56), PAT(5)},
    {"SANXIAN PLUCK",       {WG_PLK,    112, 54, 14,  98, 88,  92, 52}, { 0, 56,  14, 28}, 30, 1, FX(4,  8, 16, 32), PAT(13)},
    {"RUAN MOON LUTE",      {WG_PLK,     84, 22, 42,  88, 46, 108, 66}, { 0, 74,  24, 44}, 18, 0, FX(0, 12, 22, 44), PAT(3)},
    {"BAWU FREE REED",      {WG_JET,     78, 20, 52,  68, 38,  94, 34}, {16, 80, 118, 44}, 14, 1, FX(0, 10, 24, 52), PAT(4)},
    {"XUN CLAY VESSEL",     {WG_OCARINA, 80, 26, 44,  72, 48, 110, 22}, {18, 82, 114, 48}, 12, 1, FX(0, 12, 26, 58), PAT(4)},
    /* 90..107: v5.31 Complete Rock Guitar Workstation Pack (+18 ALL-CAPS EN) */
    {"ACOUSTIC ROCK STRUM", {WG_PLK,     94, 24, 26, 106, 62,  82, 56}, { 0, 74,  28, 42}, 26, 0, FX(2, 12, 18, 38), PAT(3)},
    {"ALT ROCK JANGLE",     {WG_EGTR,    96, 30, 38,  98, 68,  26, 22}, { 0, 78,  42, 48}, 24, 0, FX(2, 26, 24, 48), PAT(3)},
    {"ARENA POWER CHORD",   {WG_EGTR,   114, 88, 20,  86, 94,  92, 18}, { 0, 86,  64, 38}, 30, 0, FX(10,16, 20, 44), PAT(1)},
    {"BLUES ROCK OVERDRV",  {WG_EGTR,   100, 58, 34,  82, 84,  52, 20}, { 0, 84,  56, 44}, 26, 0, FX(6, 14, 22, 42), PAT(2)},
    {"CLASSIC MARSHAL CR",  {WG_EGTR,   110, 76, 24,  84, 88,  78, 18}, { 0, 84,  58, 40}, 28, 0, FX(8, 12, 18, 36), PAT(1)},
    {"DOOM SLUDGE FUZZ",    {WG_EGTR,   116,120, 48,  66, 98,  96, 24}, { 2, 92,  76, 64}, 24, 1, FX(14,16, 24, 48), PAT(2)},
    {"GRUNGE SEATTLE DIST", {WG_EGTR,   112, 96, 40,  78, 92,  82, 20}, { 0, 84,  60, 42}, 26, 0, FX(12,18, 20, 42), PAT(1)},
    {"HARD ROCK RIFF",      {WG_EGTR,   116, 92, 18,  88, 92,  96, 14}, { 0, 76,  48, 30}, 30, 0, FX(10, 8, 14, 28), PAT(1)},
    {"HEAVY METAL STACK",   {WG_EGTR,   120,108, 16,  86, 96, 108, 12}, { 0, 78,  52, 28}, 30, 0, FX(12, 8, 16, 30), PAT(1)},
    {"INDIE CHORUS TELE",   {WG_EGTR,    92, 22, 22, 104, 60,  22, 24}, { 0, 72,  36, 44}, 24, 0, FX(0, 34, 26, 52), PAT(3)},
    {"POST ROCK SWELL GTR", {WG_EGTR,    86, 52, 62,  80, 96,  64, 38}, {28, 96,  82, 84}, 20, 0, FX(6, 32, 46, 82), PAT(5)},
    {"PROG ROCK LEAD",      {WG_EGTR,   106, 84, 66,  84,104,  80, 26}, { 0, 92,  68, 56}, 26, 1, FX(8, 22, 34, 54), PAT(4)},
    {"PSYCHEDELIC WAH GTR", {WG_EGTR,   104, 70, 52,  92, 82,  66, 28}, { 0, 78,  48, 46}, 26, 0, FX(8, 24, 32, 56), PAT(6)},
    {"PUNK POWER STRUM",    {WG_EGTR,   122, 94, 14,  94, 88,  90, 14}, { 0, 68,  38, 24}, 32, 0, FX(12, 6, 10, 22), PAT(1)},
    {"SHOEGAZE WALL GTR",   {WG_EGTR,   108,118, 58,  72,102,  88, 38}, {12, 96,  78, 80}, 22, 0, FX(12,38, 48, 82), PAT(5)},
    {"SOUTHERN SLIDE GTR",  {WG_EGTR,    98, 62, 44,  84, 96,  58, 26}, { 4, 88,  66, 54}, 24, 1, FX(6, 16, 26, 48), PAT(4)},
    {"SURF TWANG SPRING",   {WG_EGTR,   104, 24, 14, 108, 72,  18, 20}, { 0, 70,  32, 44}, 26, 0, FX(2, 22, 32, 72), PAT(3)},
    {"THRASH PALM CHUG",    {WG_EGTR,   124,112, 12,  82, 84, 114, 10}, { 0, 64,  28, 18}, 32, 0, FX(14, 4,  8, 18), PAT(1)},
    /* 108..112: v5.32 Articulated String Showcase (+5 ALL-CAPS EN, auto-arms ul_sartic_cfg) */
    {"FLAMENCO RASGUEO",    {WG_PLK,    108, 36, 24, 108, 76,  78, 66}, { 0, 72,  26, 40}, 28, 0, FX(0, 14, 24, 48), PAT(3)},
    {"DJENT PALM MUTE",     {WG_EGTR,   122,108, 14,  82, 90, 116, 10}, { 0, 60,  24, 18}, 32, 0, FX(12, 4, 10, 20), PAT(1)},
    {"SHRED PINCH LEAD",    {WG_EGTR,   116, 96, 18,  88,108,  92, 22}, { 0, 92,  70, 54}, 28, 1, FX(10,20, 32, 52), PAT(4)},
    {"BELL HARMONICS GTR",  {WG_PLK,     92, 48, 82, 116, 86,  64, 88}, { 0, 90,  34, 72}, 22, 0, FX(0, 26, 36, 72), PAT(7)},
    {"DELTA SLIDE BLUES",   {WG_EGTR,   102, 66, 54,  84, 96,  62, 26}, { 4, 88,  66, 52}, 24, 1, FX(6, 18, 28, 52), PAT(4)},
    /* 113..124: v5.34 Electro-Charango Evolution */
    {"E-CHAR PIEZO ACOUSTIC", {WG_ECHAR,  88,  10, 26,  62,  94,  24, 34}, { 0, 74,  24, 34}, 20, 0, FX(0, 12, 16, 36), PAT(3)},
    {"E-CHAR HOLLOW P90",     {WG_ECHAR,  84,  38, 44,  76,  68,  48, 28}, { 0, 80,  34, 42}, 22, 0, FX(4, 18, 22, 44), PAT(3)},
    {"E-CHAR TELE TWANG",     {WG_ECHAR,  90,  58, 16, 108,  42,  86, 20}, { 0, 76,  32, 36}, 26, 0, FX(2, 14, 24, 40), PAT(3)},
    {"E-CHAR STRAT QUACK",    {WG_ECHAR,  86,  62, 64,  98,  52,  84, 22}, { 0, 74,  30, 34}, 24, 0, FX(0, 28, 22, 38), PAT(3)},
    {"E-CHAR JC120 CHORUS",   {WG_ECHAR,  82,  66, 58, 102,  62,  96, 26}, { 0, 78,  38, 46}, 22, 0, FX(0, 48, 26, 50), PAT(5)},
    {"E-CHAR MINI HUMBUCKER", {WG_ECHAR,  88,  82, 82,  84,  48,  98, 24}, { 0, 84,  48, 44}, 24, 0, FX(6, 14, 20, 38), PAT(3)},
    {"E-CHAR CRUNCH ROCK",    {WG_ECHAR,  92,  90, 28,  90,  56, 114, 22}, { 0, 86,  54, 38}, 28, 0, FX(10,12, 18, 30), PAT(1)},
    {"E-CHAR HIGH GAIN LEAD", {WG_ECHAR,  94,  98, 22,  96,  64, 118, 30}, { 0, 92,  66, 48}, 28, 1, FX(12,18, 32, 46), PAT(4)},
    {"E-CHAR FUZZ ANDEAN",    {WG_ECHAR,  92, 100, 48,  78,  92, 112, 32}, { 2, 90,  62, 54}, 24, 0, FX(14,26, 34, 52), PAT(3)},
    {"E-CHAR REPIQUE LIVE",   {WG_ECHAR, 112,  54, 28, 104,  98,  52, 42}, { 0, 88,  96, 42}, 26, 0, FX(2, 20, 22, 42), PAT(3)},
    {"E-CHAR RONROCO OCTAVE", {WG_ECHAR,  86,  72, 74,  76, 112,  62, 46}, { 0, 86,  44, 54}, 20, 0, FX(4, 22, 28, 56), PAT(5)},
    {"E-CHAR SUSTAINIAC BOW", {WG_ECHAR,  84, 118, 60,  94,  96, 116, 104},{18, 96, 118, 76}, 22, 1, FX(8, 32, 40, 68), PAT(5)},
    /* 125..129: v5.34 City Pop & Nu Metal Guitars / Basses (+5 -> 130 total) */
    {"CITY POP JC120 GTR",    {WG_EGTR,   98,  16, 62, 104,  58,  18, 22}, { 0, 72,  34, 42}, 24, 0, FX(0, 46, 22, 40), PAT(3)},
    {"CITY POP SLAP BASS",    {WG_EGTR,  118,  26, 24,  96,  64,  28, 14}, { 0, 58,  22, 20}, 32, 1, FX(4, 12,  4, 12), PAT(2)},
    {"NU METAL 7STR DROP-A",  {WG_EGTR,  124, 114, 14,  84,  88, 118, 10}, { 0, 66,  28, 18}, 34, 0, FX(14, 4,  8, 18), PAT(1)},
    {"DEFTONES CHORUS CLEAN", {WG_EGTR,   88,  22, 46,  92,  76,  24, 28}, { 4, 88,  52, 68}, 22, 0, FX(0, 44, 38, 72), PAT(5)},
    {"NU METAL CLANK BASS",   {WG_EGTR,  122,  52, 12, 116,  54,  96, 10}, { 0, 56,  20, 18}, 34, 1, FX(10, 0,  4, 12), PAT(2)},
};

typedef struct {
    uint8_t tech;
    uint8_t pick_pos;
    uint8_t depth;
} wg_preset_artic_t;

static const wg_preset_artic_t WG_PRESET_ARTIC[5] = {
    { SART_RASGUEO,     24u, 118u }, /* 108: FLAMENCO RASGUEO */
    { SART_PALM_MUTE,   14u, 122u }, /* 109: DJENT PALM MUTE */
    { SART_PINCH_HARM,  18u, 120u }, /* 110: SHRED PINCH LEAD */
    { SART_NAT_HARM,    82u, 116u }, /* 111: BELL HARMONICS GTR */
    { SART_SLIDE_GLISS, 54u, 114u }, /* 112: DELTA SLIDE BLUES */
};

static void wg_apply_preset(uint32_t ti, uint32_t pi)
{
    ti %= NTRK;
    ul_sartic_ensure_init(ti);
    if (pi >= 108u && pi < 113u) {
        const wg_preset_artic_t *ex = &WG_PRESET_ARTIC[pi - 108u];
        ul_sartic_set_cfg(ti, ex->tech, ex->pick_pos, ex->depth,
                          SART_FLAG_LATCH | SART_FLAG_AT_PM | SART_FLAG_MW_PINCH);
    } else if (pi == 122u) { /* E-CHAR REPIQUE LIVE */
        ul_sartic_set_cfg(ti, SART_TREM_DEAD, 28u, 112u,
                          SART_FLAG_LATCH | SART_FLAG_AT_PM | SART_FLAG_MW_PINCH);
    } else if (pi == 127u) { /* NU METAL 7STR DROP-A */
        ul_sartic_set_cfg(ti, SART_PALM_MUTE, 14u, 108u,
                          SART_FLAG_LATCH | SART_FLAG_AT_PM | SART_FLAG_MW_PINCH);
    } else {
        ul_sartic_cfg[ti].tech = SART_PICK_ALT;
        ul_sartic_cfg[ti].pick_pos = 48u;
        ul_sartic_cfg[ti].depth = 96u;
        ul_sartic_cfg[ti].pick_override = 0u;
        ul_sartic_cfg[ti].oneshot = 0u;
        ul_sartic_cfg[ti].flags = SART_FLAG_LATCH | SART_FLAG_AT_PM | SART_FLAG_MW_PINCH;
    }
}

static const engine_t ENG_PHYS2 = {
    .name = "PHYS 2",
    .page_title = {"WAVEGUIDE", "BODY / SYM"},
    .edit = {
        {"MODEL", F_ENUM, 0, WG_MOD_N - 1, WG_PLK, N_WG_MODEL, 0},
        {"EXCT",  F_PCT,  0, 127, 80, 0, 0},
        {"DISP",  F_PCT,  0, 127, 24, 0, 0},
        {"POS",   F_PCT,  0, 127, 32, 0, 0},
        {"DAMP",  F_PCT,  0, 127, 92, 0, 0},
        {"TIMB",  F_PCT,  0, 127, 48, 0, 0},
        {"BODY",  F_PCT,  0, 127, 64, 0, 0},
        {"SYMP",  F_PCT,  0, 127, 24, 0, 0},
    },
    .presets = PHYS2_PRESETS,
    .npresets = NELEM(PHYS2_PRESETS),
    .knob = {P_E1, P_E4, P_E6, P_E7},
    .poly = WG_POLY,
    .keep = 0,
    .note_on = wg_note_on,
    .render = wg_render,
    .mem = (uint16_t)sizeof(wg_mem_t),
    .post = wg_post,
};

#endif /* UNLEASHED_ENG_WGUIDE_C */
