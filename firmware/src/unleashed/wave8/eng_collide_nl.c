/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * #86 COLLIDE-NL (ENG_COLLIDE_NL, ENGI_COLLIDE_NL = 86u) — thin Felucca adapter
 * delegating pure C11 Bilbao nonlinear collision physics to
 * firmware/src/fl_orig/kernels/collide_nl_kernel.h. */
#ifndef UNLEASHED_ENG_COLLIDE_NL_C
#define UNLEASHED_ENG_COLLIDE_NL_C

#include "../dsp_float.h"
#include "../../fl_simd.h"
#include "../ul_vapro_wdf.h"
#include "../ul_dsp_compat.h"
#include "../../fl_orig/kernels/collide_nl_kernel.h"

#ifndef ENGI_COLLIDE_NL
#define ENGI_COLLIDE_NL 86u
#endif

#define COLLIDE_POLY         6u
#define COLLIDE_BODY_A       FL_COLLIDE_BODY_A
#define COLLIDE_BODY_B       FL_COLLIDE_BODY_B
#define N_COLLIDE_TOPO       FL_COLLIDE_TOPOS
#define N_COLLIDE_NL_PRESETS 37u

#define COLLIDE_TOPO_PLT_BAR FL_COLLIDE_TOPO_PLT_BAR
#define COLLIDE_TOPO_TWN_PLT FL_COLLIDE_TOPO_TWN_PLT
#define COLLIDE_TOPO_RAT_STR FL_COLLIDE_TOPO_RAT_STR
#define COLLIDE_TOPO_ABY_HUL FL_COLLIDE_TOPO_ABY_HUL
#define COLLIDE_TOPO_TEC_BEM FL_COLLIDE_TOPO_TEC_BEM
#define COLLIDE_TOPO_CHN_SPR FL_COLLIDE_TOPO_CHN_SPR
#define COLLIDE_TOPO_STK_SLP FL_COLLIDE_TOPO_STK_SLP

static const char *const N_COLLIDE_TOPO_NAME[N_COLLIDE_TOPO] = {
    "PLT-BAR", "TWN-PLT", "RAT-STR", "ABY-HUL", "TEC-BEM", "CHN-SPR", "STK-SLP"
};

typedef fl_collide_nl_vst_t collide_nl_vst_t;

typedef struct {
    collide_nl_vst_t v[COLLIDE_POLY];
    uint8_t          inited;
    uint8_t          rsv[3];
} collide_nl_part_t;

_Static_assert(sizeof(collide_nl_part_t) <= 24576u, "COLLIDE-NL state exceeds 24576 B");
#ifdef ENG_MEM_FITS
ENG_MEM_FITS("COLLIDE-NL", sizeof(collide_nl_part_t));
#endif

static void collide_nl_note_on(track_t *t, voice_t *v)
{
    uint32_t ti = (uint32_t)(t - trk);
    uint32_t vi = (uint32_t)(v - t->v);
    if (ti >= NPART) ti %= NPART;
    if (vi >= COLLIDE_POLY) return;

    collide_nl_part_t *pm = (collide_nl_part_t *)ENG_MEM(ti);
    if (!pm->inited) {
        memset(pm, 0, sizeof *pm);
        pm->inited = 1u;
    }

    uint32_t b_inc = pitch_inc((uint32_t)clamp(v->pitch_cur, 0, 2047));
    if (b_inc == 0u) b_inc = 1u;
    float dt_v = (float)b_inc * (1.0f / 4294967296.0f);
    int16_t pp[8];
    for (int k = 0; k < 8; k++) pp[k] = t->p[P_E0 + k];
    int do_fade = (v->env != 0 || v->env_out != 0) ? 1 : 0;
    fl_cnl_note_on(&pm->v[vi], pp, dt_v, (uint8_t)v->vel, t->p[P_ATK],
                   0x434F4C4Cu ^ (ti * 2654435761u) ^ (vi * 1597334677u), do_fade);
}

static void collide_nl_render_f32(track_t *t, voice_t *v, float *out_l, float *out_r, uint32_t n, const vmod_t *m)
{
    uint32_t ti = (uint32_t)(t - trk);
    uint32_t vi = (uint32_t)(v - t->v);
    if (!out_l || !out_r || n == 0u || n > CTL || vi >= COLLIDE_POLY) return;
    if (ti >= NPART) ti %= NPART;

    collide_nl_part_t *pm = (collide_nl_part_t *)ENG_MEM(ti);
    collide_nl_vst_t *vs = &pm->v[vi];
    if (!pm->inited || !vs->inited) collide_nl_note_on(t, v);

    const int16_t *p = t->p;
    int16_t pp[8];
    for (int k = 0; k < 8; k++) pp[k] = p[P_E0 + k];

    float cut_mod = m ? ((float)m->cutoff * (0.35f / (127.0f * 256.0f))) : 0.0f;
    float shp_mod = m ? ((float)(m->shape - (64 << 8)) * (0.35f / 16384.0f)) : 0.0f;

    uint32_t base_inc = (m && m->inc) ? m->inc : pitch_inc((uint32_t)clamp(v->pitch_cur, 0, 2047));
    if (base_inc == 0u) base_inc = 1u;
    float dt_v = flm_clampf((float)base_inc * (1.0f / 4294967296.0f), 1e-5f, 0.38f);
    if (m && m->fine) dt_v = flm_clampf(dt_v * (1.0f + (float)m->fine * (1.0f / 4096.0f)), 1e-5f, 0.38f);

    uint32_t n_act = 0u;
    for (uint32_t k = 0u; k < COLLIDE_POLY; k++) {
        if (t->v[k].active) n_act++;
    }

    float sc_buf[CTL];
    const float *sc_ptr = NULL;
    if (p[P_E6] > 0) {
        for (uint32_t i = 0u; i < n; i++) sc_buf[i] = ul_sc_read_sample(ti, 0u, i);
        sc_ptr = sc_buf;
    }

    float amp0 = m ? ((float)m->amp0 * (1.0f / 32768.0f)) : 1.0f;
    float amp1 = m ? ((float)m->amp1 * (1.0f / 32768.0f)) : 1.0f;
    float sus01 = (float)clamp(p[P_SUS], 0, 127) * (1.0f / 127.0f);
    float dec01 = (float)clamp(p[P_DEC], 0, 127) * (1.0f / 127.0f);
    uint8_t is_mono = (uint8_t)(p[P_VOICE] == V_MONO ? 1u : 0u);
    uint8_t gate = (uint8_t)(v->gate ? 1u : 0u);

    fl_cnl_render_f32(vs, pp, (float)FS, vi, dt_v, cut_mod, shp_mod, sus01, dec01,
                      is_mono, gate, amp0, amp1, n_act,
                      (float)VOICE_FS * (1.0f / 32768.0f), sc_ptr, out_l, out_r, n);
}

static void collide_nl_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    float fl[CTL], fr[CTL];
    int32_t *vside = ul_voice_side_ptr();
    int has_side = 0;
    if (!out || n == 0u || n > CTL) return;

    for (uint32_t i = 0u; i < n; i++) { fl[i] = 0.0f; fr[i] = 0.0f; }
    collide_nl_render_f32(t, v, fl, fr, n, m);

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

static const preset_t COLLIDE_NL_PRESETS[N_COLLIDE_NL_PRESETS] = {
    { "GAMELAN COLLIDE",      { COLLIDE_TOPO_PLT_BAR, 48,  56,  64,  72,  26,   0,  94 }, {  0, 96,  86, 74 }, 14, 0, FX(0, 24, 34, 78), PAT(7)  },
    { "DUFFING MARIMBA",      { COLLIDE_TOPO_PLT_BAR, 36,  42,  46,  18,  44,   0,  76 }, {  0, 92,  82, 54 }, 16, 0, FX(0, 18, 28, 58), PAT(3)  },
    { "STEEL SPRING EP",      { COLLIDE_TOPO_PLT_BAR, 44,  48,  54,  28,  32,   0,  86 }, {  0, 94,  90, 62 }, 14, 0, FX(0, 26, 30, 64), PAT(6)  },
    { "TAKO SPRING",          { COLLIDE_TOPO_CHN_SPR, 64,  58,  78,  84,  42,   0,  78 }, {  0, 92,  84, 52 }, 22, 0, FX(2, 14, 24, 56), PAT(12) },
    { "AFRO RATTLE WIRE",     { COLLIDE_TOPO_RAT_STR, 28,  66,  72, 108,  38,   0,  82 }, {  0, 92,  84, 50 }, 20, 0, FX(0, 12, 22, 52), PAT(12) },
    { "SUB MONOLITH NL",      { COLLIDE_TOPO_ABY_HUL, 96,  44,  86,  42,  34,   0,  28 }, {  0, 92, 106, 46 }, 24, 1, FX(4, 10, 14, 34), PAT(2)  },
    { "TECTONIC PLATE PAD",   { COLLIDE_TOPO_TWN_PLT, 78,  62,  68,  48,  24,   0, 114 }, { 34, 98, 120, 88 }, 12, 0, FX(0, 38, 40, 88), PAT(5)  },
    { "METALLIC BOW DRONE",   { COLLIDE_TOPO_TWN_PLT, 68,  54,  74,  58,  20,   0, 110 }, { 28, 98, 122, 86 }, 14, 0, FX(2, 34, 38, 86), PAT(5)  },
    { "SIDECHAIN HULL",       { COLLIDE_TOPO_ABY_HUL, 84,  58,  82,  92,  20, 112,  96 }, {  4, 96, 120, 74 }, 18, 0, FX(2, 24, 32, 72), PAT(8)  },
    { "COSMIC:ABYSS HULL",    { COLLIDE_TOPO_ABY_HUL,  88, 54,  94,  62,  14,   0, 118 }, { 18, 98, 122, 92 }, 14, 0, FX(4, 36, 42, 90), PAT(5)  },
    { "COSMIC:AZATHOTH",      { COLLIDE_TOPO_TEC_BEM, 62,  88, 116, 114,  16,   0, 122 }, { 32, 98, 120, 92 }, 18, 0, FX(6, 38, 44, 92), PAT(13) },
    { "COSMIC:SHOGGOTH",      { COLLIDE_TOPO_CHN_SPR, 42,  76, 108, 118,  22,   0, 118 }, { 26, 98, 118, 88 }, 20, 0, FX(6, 34, 42, 86), PAT(13) },
    { "COSMIC:TECTONIC RIFT", { COLLIDE_TOPO_TEC_BEM, 92,  74,  98,  86,  18,   0, 120 }, { 40, 98, 122, 94 }, 14, 0, FX(4, 40, 44, 92), PAT(5)  },
    { "KINETIC ANVIL",        { COLLIDE_TOPO_PLT_BAR, 88,  84,  92, 116,  28,   0,  74 }, {  0, 94,  86, 60 }, 24, 0, FX(4, 16, 26, 62), PAT(12) },
    { "SITAR JAWARI NL",      { COLLIDE_TOPO_RAT_STR, 34,  52,  62,  88,  32,   0,  78 }, {  0, 94,  88, 56 }, 16, 0, FX(0, 18, 30, 62), PAT(3)  },
    { "BASS CLANG MONO",      { COLLIDE_TOPO_ABY_HUL, 74,  58,  86,  64,  34,   0,  24 }, {  0, 90,  98, 40 }, 26, 1, FX(6, 12, 16, 32), PAT(1)  },
    { "SPRING TANK PLUCK",    { COLLIDE_TOPO_CHN_SPR, 38,  46,  66,  48,  34,   0,  92 }, {  0, 92,  86, 58 }, 16, 0, FX(0, 22, 34, 68), PAT(3)  },
    { "CRYSTAL BEAM KEYS",    { COLLIDE_TOPO_TEC_BEM, 42,  38,  36,  16,  24,   0,  98 }, {  0, 96,  94, 72 }, 12, 0, FX(0, 28, 34, 76), PAT(6)  },
    { "SAWDUST RATTLE",       { COLLIDE_TOPO_RAT_STR, 22,  78,  84, 120,  46,   0,  84 }, {  0, 90,  82, 46 }, 22, 0, FX(2, 12, 22, 48), PAT(12) },
    { "CYMBAL COLLIDER",      { COLLIDE_TOPO_TWN_PLT, 32,  92,  96, 112,  30,   0, 112 }, {  0, 96,  86, 74 }, 20, 0, FX(0, 22, 32, 78), PAT(12) },
    { "SAV LEAD WARP",        { COLLIDE_TOPO_PLT_BAR, 40,  60,  88,  62,  30,   0,  36 }, {  2, 92, 108, 48 }, 20, 1, FX(4, 18, 26, 48), PAT(4)  },
    { "DUFFING BOW LEAD",     { COLLIDE_TOPO_RAT_STR, 46,  56,  82,  54,  28,   0,  42 }, { 10, 94, 118, 56 }, 18, 1, FX(2, 22, 30, 58), PAT(4)  },
    { "SEISMIC SUB BASS",     { COLLIDE_TOPO_TEC_BEM, 104, 36,  76,  38,  36,   0,  22 }, {  0, 92, 104, 44 }, 24, 1, FX(4, 10, 14, 34), PAT(2)  },
    { "GLASS HARP COLLIDE",   { COLLIDE_TOPO_TWN_PLT, 48,  32,  32,  14,  22,   0, 104 }, {  4, 96,  98, 76 }, 12, 0, FX(0, 30, 36, 80), PAT(6)  },
    { "TENSION COIL BASS",    { COLLIDE_TOPO_CHN_SPR, 82,  64,  92,  68,  38,   0,  26 }, {  0, 90, 100, 42 }, 24, 1, FX(6, 12, 16, 36), PAT(1)  },
    { "JAWBONE BUZZER",       { COLLIDE_TOPO_RAT_STR, 26,  62,  76, 114,  42,   0,  80 }, {  0, 92,  84, 52 }, 20, 0, FX(0, 14, 24, 54), PAT(12) },
    { "PLATE RESONATOR",      { COLLIDE_TOPO_TWN_PLT, 54,  48,  52,  36,  32,   0,  94 }, {  0, 92,  86, 62 }, 16, 0, FX(0, 24, 32, 68), PAT(3)  },
    { "CANTILEVER BELL",      { COLLIDE_TOPO_TEC_BEM, 58,  52,  48,  26,  20,   0, 102 }, {  0, 96,  94, 80 }, 14, 0, FX(0, 26, 36, 82), PAT(7)  },
    { "MAGNETIC SPRING",      { COLLIDE_TOPO_CHN_SPR, 50,  58,  86,  64,  26,   0,  46 }, {  8, 94, 116, 54 }, 18, 1, FX(2, 22, 32, 56), PAT(4)  },
    { "SONAR HULL PING",      { COLLIDE_TOPO_ABY_HUL, 66,  42,  44,  22,  24,   0,  96 }, {  0, 96,  92, 74 }, 14, 0, FX(0, 28, 40, 84), PAT(7)  },
    { "COLLISION PAD SC",     { COLLIDE_TOPO_TWN_PLT, 64,  56,  72,  76,  24,  88, 112 }, { 26, 98, 116, 84 }, 14, 0, FX(0, 34, 38, 84), PAT(5)  },
    { "CHAOS BARRAGE",        { COLLIDE_TOPO_CHN_SPR, 30,  96, 120, 122,  28,   0, 118 }, {  0, 96,  96, 78 }, 24, 0, FX(6, 28, 38, 82), PAT(8)  },
    { "RUSTY SWING CREAK",    { COLLIDE_TOPO_STK_SLP, 64,  58,  76,  88,  34,  18,  86 }, {  8, 96, 118, 56 }, 18, 0, FX(4, 14, 24, 58), PAT(5)  },
    { "DRY IRON HINGE",       { COLLIDE_TOPO_STK_SLP, 52,  72,  82,  96,  42,   8,  72 }, {  4, 94, 116, 48 }, 20, 0, FX(6, 12, 20, 52), PAT(5)  },
    { "STRAINED BOLT GROAN",  { COLLIDE_TOPO_STK_SLP, 86,  66,  98, 106,  38,  28,  64 }, { 12, 98, 120, 62 }, 22, 1, FX(8, 10, 18, 46), PAT(2)  },
    { "CRANE WINCH SQUEAL",   { COLLIDE_TOPO_STK_SLP, 44,  92,  88, 112,  28,  46,  94 }, {  6, 96, 122, 54 }, 20, 0, FX(6, 18, 28, 66), PAT(5)  },
    { "OXIDIZED METAL JOINT", { COLLIDE_TOPO_STK_SLP, 68,  64,  84,  94,  36,  24,  90 }, { 10, 96, 120, 58 }, 18, 0, FX(6, 16, 26, 60), PAT(5)  }
};

static const char *const COLLIDE_NL_CAT[N_COLLIDE_NL_PRESETS] = {
    "PERC",  "KEYS",  "KEYS",  "PERC",  "PERC",  "BASS",  "PAD",   "PAD",
    "FX",    "PAD",   "FX",    "FX",    "PAD",   "PERC",  "PLUCK", "BASS",
    "PLUCK", "KEYS",  "PERC",  "PERC",  "LEAD",  "LEAD",  "BASS",  "KEYS",
    "BASS",  "PERC",  "PLUCK", "KEYS",  "LEAD",  "PLUCK", "PAD",   "FX",
    "FX",    "FX",    "FX",    "FX",    "FX"
};
_Static_assert(NELEM(COLLIDE_NL_CAT) == NELEM(COLLIDE_NL_PRESETS), "COLLIDE_NL_CAT matches presets");

static const engine_t ENG_COLLIDE_NL = {
    .name       = "COLLIDE-NL",
    .page_title = { "COLLIDE", "PHYSICS" },
    .edit = {
        { "TOPOLOGY",  F_ENUM, 0, N_COLLIDE_TOPO - 1, 0, N_COLLIDE_TOPO_NAME, 0 },
        { "MASS",      F_PCT,  0, 127,                48, 0,                  0 },
        { "STIFFNESS", F_PCT,  0, 127,                56, 0,                  0 },
        { "NL SPRING", F_PCT,  0, 127,                64, 0,                  0 },
        { "COLLISION", F_PCT,  0, 127,                72, 0,                  0 },
        { "DAMPING",   F_PCT,  0, 127,                26, 0,                  0 },
        { "SC EXCITE", F_PCT,  0, 127,                 0, 0,                  0 },
        { "STEREO W",  F_PCT,  0, 127,                94, 0,                  0 },
    },
    .presets  = COLLIDE_NL_PRESETS,
    .npresets = NELEM(COLLIDE_NL_PRESETS),
    .knob     = { P_E2, P_E3, P_E4, P_E5 },
    .poly     = COLLIDE_POLY,
    .mem      = (uint16_t)sizeof(collide_nl_part_t),
    .keep     = 0u,
    .note_on  = collide_nl_note_on,
    .render   = collide_nl_render,
};

#endif /* UNLEASHED_ENG_COLLIDE_NL_C */
