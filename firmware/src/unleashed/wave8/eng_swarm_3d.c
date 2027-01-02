/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * #87 SWARM-3D (ENG_SWARM_3D, ENGI_SWARM_3D = 87u) — thin Felucca adapter
 * delegating pure C11 binaural 3D spatial particle swarm synthesis to
 * firmware/src/fl_orig/kernels/swarm_3d_kernel.h. */
#ifndef UNLEASHED_ENG_SWARM_3D_C
#define UNLEASHED_ENG_SWARM_3D_C

#include "../dsp_float.h"
#include "../ul_vapro_wdf.h"
#include "../ul_dsp_compat.h"
#include "../../fl_simd.h"
#include "../../fl_orig/kernels/swarm_3d_kernel.h"

#ifndef ENGI_SWARM_3D
#define ENGI_SWARM_3D 87u
#endif

#define SWARM3D_POLY         8u
#define SWARM3D_PARTS        FL_SWARM3D_PARTS
#define SWARM3D_ITD_LEN      FL_SWARM3D_ITD_LEN
#define SWARM3D_ITD_MASK     FL_SWARM3D_ITD_MASK
#define SWARM3D_MOT_N        FL_SWARM3D_MOT_N
#define SWARM3D_TMB_N        FL_SWARM3D_TMB_N
#define N_SWARM_3D_PRESETS   40u

enum {
    SW3D_MOT_ORBIT = FL_SW3D_MOT_ORBIT,
    SW3D_MOT_VORTEX = FL_SW3D_MOT_VORTEX,
    SW3D_MOT_FLOCK = FL_SW3D_MOT_FLOCK,
    SW3D_MOT_FLYTHRU = FL_SW3D_MOT_FLYTHRU,
    SW3D_MOT_ABYSSAL = FL_SW3D_MOT_ABYSSAL,
    SW3D_MOT_RAIN3D = FL_SW3D_MOT_RAIN3D
};

enum {
    SW3D_TMB_SUBMASS = FL_SW3D_TMB_SUBMASS,
    SW3D_TMB_VOXFORM = FL_SW3D_TMB_VOXFORM,
    SW3D_TMB_METALFM = FL_SW3D_TMB_METALFM,
    SW3D_TMB_FLUIDDRP = FL_SW3D_TMB_FLUIDDRP,
    SW3D_TMB_CHITIN = FL_SW3D_TMB_CHITIN,
    SW3D_TMB_CHOIRCLD = FL_SW3D_TMB_CHOIRCLD
};

static const char *const N_SW3D_MOTION[SWARM3D_MOT_N] = {
    "ORBIT", "VORTEX", "FLOCK", "FLY-THRU", "ABYSSAL", "RAIN 3D"
};

static const char *const N_SW3D_TIMBRE[SWARM3D_TMB_N] = {
    "SUB MASS", "VOX FORM", "METAL FM", "FLUID DRP", "CHITIN", "CHOIR CLD"
};

typedef fl_swarm3d_p_t    swarm_3d_p_t;
typedef fl_swarm3d_vst_t  swarm_3d_vst_t;
typedef fl_swarm3d_part_t swarm_3d_part_t;

_Static_assert(sizeof(swarm_3d_part_t) <= 28672u, "SWARM-3D state exceeds 28672 B");
_Static_assert(NVOICE <= FL_SWARM3D_MAX_VOICES, "NVOICE exceeds FL_SWARM3D_MAX_VOICES");
_Static_assert(CTL <= FL_SWARM3D_MAX_BLK, "CTL exceeds FL_SWARM3D_MAX_BLK");
#ifdef ENG_MEM_FITS
ENG_MEM_FITS("SWARM-3D", sizeof(swarm_3d_part_t));
#endif

static uint32_t sw3d_active_mask(const track_t *t)
{
    uint32_t k, mask = 0u;
    for (k = 0u; k < NVOICE; k++) {
        if (t->v[k].active)
            mask |= (1u << k);
    }
    return mask;
}

static void swarm_3d_note_on(track_t *t, voice_t *v)
{
    uint32_t ti = (uint32_t)(t - trk);
    uint32_t vi = (uint32_t)(v - t->v);
    swarm_3d_part_t *pm;
    int16_t p8[8];
    uint32_t k, p_inc, rng_seed;
    float dt_v;

    if (ti >= NPART)
        ti %= NPART;
    if (vi >= NVOICE)
        return;

    pm = (swarm_3d_part_t *)ENG_MEM(ti);
    for (k = 0u; k < 8u; k++)
        p8[k] = t->p[P_E0 + k];
    p_inc = pitch_inc((uint32_t)clamp(v->pitch_cur, 0, 2047));
    dt_v = fl_sw3d_clampf((float)p_inc * (1.0f / 4294967296.0f), 1e-5f, 0.42f);
    rng_seed = (v->age * 2654435761u) ^ (vi * 2246822519u) ^ 0x57334431u;

    fl_swarm3d_note_on(pm, vi, sw3d_active_mask(t), NVOICE,
                       (uint8_t)v->vel, rng_seed, dt_v, p8);
}

static void swarm_3d_render_f32(track_t *t, voice_t *v, float *out_l, float *out_r, uint32_t n, const vmod_t *m)
{
    uint32_t ti = (uint32_t)(t - trk);
    uint32_t vi = (uint32_t)(v - t->v);
    swarm_3d_part_t *pm;
    const int16_t *p = t->p;
    float vl_blk[CTL], vr_blk[CTL];
    uint32_t motion, timbre, base_inc, active_mask, i;
    float cut_mod, shp_mod, dens_tgt, scale_tgt, doppler_tgt, air_tgt, mic_tgt, stereo_tgt;
    float dt_v, amp0, amp1, vfs_scale;

    if (!out_l || !out_r || n == 0u || n > CTL || vi >= NVOICE)
        return;
    if (ti >= NPART)
        ti %= NPART;

    pm = (swarm_3d_part_t *)ENG_MEM(ti);
    if (!pm->inited) {
        int16_t p8[8];
        uint32_t k;
        for (k = 0u; k < 8u; k++)
            p8[k] = p[P_E0 + k];
        fl_swarm3d_init_part(pm, p8);
    }
    if (!pm->v[vi].inited)
        swarm_3d_note_on(t, v);

    motion      = (uint32_t)clamp(p[P_E0], 0, (int)SWARM3D_MOT_N - 1);
    timbre      = (uint32_t)clamp(p[P_E1], 0, (int)SWARM3D_TMB_N - 1);
    cut_mod     = m ? ((float)m->cutoff * (0.45f / (127.0f * 256.0f))) : 0.0f;
    shp_mod     = m ? ((float)(m->shape - (64 << 8)) * (0.40f / 16384.0f)) : 0.0f;
    dens_tgt    = fl_sw3d_clampf((float)clamp(p[P_E2], 0, 127) * (1.0f / 127.0f), 0.0f, 1.0f);
    scale_tgt   = fl_sw3d_clampf((float)clamp(p[P_E3], 0, 127) * (1.0f / 127.0f), 0.0f, 1.0f);
    doppler_tgt = fl_sw3d_clampf((float)clamp(p[P_E4], 0, 127) * (1.0f / 127.0f) + shp_mod, 0.0f, 1.0f);
    air_tgt     = fl_sw3d_clampf((float)clamp(p[P_E5], 0, 127) * (1.0f / 127.0f) - cut_mod * 0.45f, 0.0f, 1.0f);
    mic_tgt     = fl_sw3d_clampf((float)clamp(p[P_E6], 0, 127) * (1.0f / 127.0f), 0.0f, 1.0f);
    stereo_tgt  = (p[P_VOICE] == V_MONO)
                ? 0.0f
                : fl_sw3d_clampf((float)clamp(p[P_E7], 0, 127) * (1.0f / 127.0f), 0.0f, 1.0f);

    base_inc = (m && m->inc) ? m->inc : pitch_inc((uint32_t)clamp(v->pitch_cur, 0, 2047));
    if (base_inc == 0u)
        base_inc = 1u;
    dt_v        = fl_sw3d_clampf((float)base_inc * (1.0f / 4294967296.0f), 1e-5f, 0.42f);
    amp0        = m ? ((float)m->amp0 * (1.0f / 32768.0f)) : 1.0f;
    amp1        = m ? ((float)m->amp1 * (1.0f / 32768.0f)) : 1.0f;
    vfs_scale   = (float)VOICE_FS * (1.0f / 32768.0f) * 0.54f;
    active_mask = sw3d_active_mask(t);

    fl_swarm3d_render_f32(pm, vi, active_mask, NVOICE, (float)FS, dt_v,
                          motion, timbre, dens_tgt, scale_tgt, doppler_tgt,
                          air_tgt, mic_tgt, stereo_tgt, (p[P_VOICE] == V_MONO),
                          amp0, amp1, vfs_scale, vl_blk, vr_blk, n);

    for (i = 0u; i < n; i++) {
        float vl = vl_blk[i];
        float vr = vr_blk[i];
#ifdef UNLEASHED_UL_AMBI_VBAP_H
        {
            uint32_t sp_ti = ti & 7u;
            uint8_t sp_m = ul_spatial_cfg[sp_ti].mode;
            if (sp_m != 0u) {
                fl_foa_t foa;
                fl_swarm3d_apply_spatial(&vl, &vr, sp_m,
                                         ul_spatial_cfg[sp_ti].az_q7,
                                         ul_spatial_cfg[sp_ti].el_q7,
                                         &ul_spatial_cfg[sp_ti].magls,
                                         &foa);
                if (sp_m == 1u && i < UL_FOA_BUS_MAX) {
                    ul_foa_trk_bus[sp_ti][0][i] += foa.w;
                    ul_foa_trk_bus[sp_ti][1][i] += foa.y;
                    ul_foa_trk_bus[sp_ti][2][i] += foa.z;
                    ul_foa_trk_bus[sp_ti][3][i] += foa.x;
                }
            }
        }
#endif
        out_l[i] += vl;
        out_r[i] += vr;
    }
}

static void swarm_3d_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    float fl[CTL], fr[CTL];
    int32_t *vside = ul_voice_side_ptr();
    int has_side = 0;
    uint32_t i;

    if (!out || n == 0u || n > CTL)
        return;

    for (i = 0u; i < n; i++) {
        fl[i] = 0.0f;
        fr[i] = 0.0f;
    }
    swarm_3d_render_f32(t, v, fl, fr, n, m);

    for (i = 0u; i < n; i++) {
        float mf = 0.5f * (fl[i] + fr[i]);
        float sf = 0.5f * (fr[i] - fl[i]);
        out[i] += (int32_t)(mf >= 0.0f ? (mf * 32768.0f + 0.5f) : (mf * 32768.0f - 0.5f));
        if (vside) {
            int32_t ss = (int32_t)(sf >= 0.0f ? (sf * 32768.0f + 0.5f) : (sf * 32768.0f - 0.5f));
            vside[i] = ss;
            if (ss != 0)
                has_side = 1;
        }
    }
    if (has_side)
        ul_voice_side_commit();
}

/* 40 Curated Binaural 3D Spatial Particle Swarm Presets (ZERO "INIT"):
 * {MOTION, TIMBRE, DENSITY, SCALE 3D, DOPPLER, AIR ABS, MIC MOVE, STEREO 3D}, {A,D,S,R}, fenv, mono, FX, PAT */
static const preset_t SWARM_3D_PRESETS[N_SWARM_3D_PRESETS] = {
    { "COSMIC:DEITY SCALE", { SW3D_MOT_ORBIT,   SW3D_TMB_CHOIRCLD, 120, 108,  48,  36,  52, 118 }, { 34, 96, 122, 88 }, 14, 0, FX(0, 32, 38, 86), PAT(5)  },
    { "COSMIC:LEVIATHAN 3D",{ SW3D_MOT_ABYSSAL, SW3D_TMB_SUBMASS,  112, 116,  38,  72,  64, 114 }, { 38, 98, 124, 90 }, 16, 0, FX(2, 26, 32, 82), PAT(2)  },
    { "COSMIC:VOID VORTEX", { SW3D_MOT_VORTEX,  SW3D_TMB_METALFM,  124,  92, 106,  48,  78, 122 }, { 22, 94, 118, 82 }, 18, 0, FX(2, 34, 42, 84), PAT(13) },
    { "ORBITING CHOIR 3D",  { SW3D_MOT_ORBIT,   SW3D_TMB_VOXFORM,  108,  64,  44,  28,  46, 116 }, { 28, 96, 120, 78 }, 12, 0, FX(0, 36, 34, 80), PAT(5)  },
    { "ABYSSAL FLUID 3D",   { SW3D_MOT_ABYSSAL, SW3D_TMB_FLUIDDRP, 102,  84,  54,  68,  58, 112 }, { 18, 92, 114, 76 }, 14, 0, FX(0, 28, 44, 82), PAT(7)  },
    { "DOPPLER METEORS",    { SW3D_MOT_FLYTHRU, SW3D_TMB_METALFM,   96,  96, 122,  56,  42, 124 }, {  4, 90, 108, 68 }, 20, 0, FX(2, 24, 48, 74), PAT(13) },
    { "BINAURAL RAIN",      { SW3D_MOT_RAIN3D,  SW3D_TMB_FLUIDDRP, 118,  74,  34,  44,  28, 120 }, {  2, 92, 112, 72 }, 12, 0, FX(0, 26, 42, 84), PAT(7)  },
    { "CHITIN SWARM 3D",    { SW3D_MOT_FLOCK,   SW3D_TMB_CHITIN,   122,  58,  84,  32,  66, 118 }, {  4, 88, 110, 58 }, 22, 0, FX(4, 22, 36, 66), PAT(13) },

    { "SUB ORBITAL MASS",   { SW3D_MOT_ORBIT,   SW3D_TMB_SUBMASS,   84,  42,  24,  34,  18,  92 }, {  2, 84, 112, 38 }, 18, 1, FX(4, 14, 18, 42), PAT(2)  },
    { "KRAKEN TRENCH BASS", { SW3D_MOT_ABYSSAL, SW3D_TMB_SUBMASS,   72,  78,  32,  82,  24,  86 }, {  4, 86, 116, 44 }, 20, 1, FX(6, 16, 20, 48), PAT(2)  },
    { "DARK VORTEX SUB",    { SW3D_MOT_VORTEX,  SW3D_TMB_SUBMASS,   92,  48,  64,  46,  32,  96 }, {  2, 84, 110, 36 }, 22, 1, FX(6, 18, 22, 46), PAT(1)  },
    { "BASS MURMURATION",   { SW3D_MOT_FLOCK,   SW3D_TMB_SUBMASS,   68,  34,  28,  26,  16,  82 }, {  0, 82, 108, 34 }, 16, 1, FX(2, 14, 16, 38), PAT(1)  },

    { "ANGELIC HEADSPACE",  { SW3D_MOT_ORBIT,   SW3D_TMB_CHOIRCLD, 114,  52,  26,  22,  38, 114 }, { 32, 96, 120, 84 }, 10, 0, FX(0, 38, 36, 86), PAT(5)  },
    { "SIREN FLOCK VOX",    { SW3D_MOT_FLOCK,   SW3D_TMB_VOXFORM,  104,  68,  52,  30,  54, 110 }, { 20, 92, 118, 72 }, 14, 0, FX(0, 34, 38, 78), PAT(5)  },
    { "MONK VORTEX 3D",     { SW3D_MOT_VORTEX,  SW3D_TMB_VOXFORM,   96,  88,  42,  62,  36, 106 }, { 26, 94, 120, 76 }, 12, 0, FX(0, 30, 32, 82), PAT(5)  },
    { "HALO FLY-BY CHOIR",  { SW3D_MOT_FLYTHRU, SW3D_TMB_CHOIRCLD, 110,  82,  94,  38,  48, 120 }, { 24, 94, 118, 80 }, 14, 0, FX(0, 36, 44, 84), PAT(6)  },

    { "GLASS ORBIT KEYS",   { SW3D_MOT_ORBIT,   SW3D_TMB_METALFM,   76,  36,  18,  18,  22, 102 }, {  0, 88,  84, 58 }, 16, 0, FX(0, 26, 34, 64), PAT(7)  },
    { "CELESTIAL CHIME 3D", { SW3D_MOT_RAIN3D,  SW3D_TMB_METALFM,   88,  54,  28,  24,  30, 112 }, {  0, 90,  76, 66 }, 14, 0, FX(0, 28, 42, 72), PAT(7)  },
    { "AQUA MARIMBA KEYS",  { SW3D_MOT_FLOCK,   SW3D_TMB_FLUIDDRP,  74,  32,  22,  20,  24,  98 }, {  0, 86,  72, 54 }, 16, 0, FX(0, 24, 36, 62), PAT(7)  },
    { "SPATIAL EP CLOUD",   { SW3D_MOT_ORBIT,   SW3D_TMB_CHOIRCLD,  82,  28,  14,  24,  20,  94 }, {  0, 88,  90, 56 }, 14, 0, FX(0, 28, 30, 60), PAT(5)  },

    { "BINAURAL PLUCK 3D",  { SW3D_MOT_ORBIT,   SW3D_TMB_CHITIN,    64,  38,  34,  22,  26, 108 }, {  0, 82,  58, 52 }, 20, 0, FX(0, 20, 38, 56), PAT(3)  },
    { "DROPLET PLUCK SWM",  { SW3D_MOT_RAIN3D,  SW3D_TMB_FLUIDDRP,  78,  46,  42,  28,  18, 114 }, {  0, 82,  56, 54 }, 18, 0, FX(0, 22, 44, 64), PAT(3)  },
    { "METALLIC HARP 3D",   { SW3D_MOT_FLOCK,   SW3D_TMB_METALFM,   68,  44,  26,  16,  22, 104 }, {  0, 82,  54, 56 }, 18, 0, FX(0, 24, 40, 66), PAT(3)  },
    { "LOCUST PLUCK 3D",    { SW3D_MOT_FLYTHRU, SW3D_TMB_CHITIN,    86,  62,  76,  26,  34, 116 }, {  0, 80,  54, 50 }, 22, 0, FX(2, 18, 36, 54), PAT(3)  },

    { "SWARM LEAD 3D",      { SW3D_MOT_VORTEX,  SW3D_TMB_CHITIN,    88,  40,  58,  20,  44, 104 }, {  4, 88, 114, 46 }, 20, 1, FX(4, 24, 34, 58), PAT(4)  },
    { "HYPERION FLY LEAD",  { SW3D_MOT_FLYTHRU, SW3D_TMB_SUBMASS,   94,  58,  88,  26,  52, 110 }, {  4, 90, 116, 48 }, 22, 1, FX(4, 26, 38, 60), PAT(4)  },
    { "VOX SOLO ORBIT",     { SW3D_MOT_ORBIT,   SW3D_TMB_VOXFORM,   76,  34,  36,  18,  38, 102 }, {  8, 90, 116, 52 }, 16, 1, FX(2, 28, 36, 62), PAT(4)  },
    { "NEURAL BELL LEAD",   { SW3D_MOT_FLOCK,   SW3D_TMB_METALFM,   70,  48,  48,  22,  34,  98 }, {  2, 86, 110, 48 }, 18, 1, FX(2, 24, 38, 58), PAT(4)  },

    { "3D CLOUD CHORDS",    { SW3D_MOT_ORBIT,   SW3D_TMB_CHOIRCLD, 108,  56,  30,  26,  42, 116 }, { 12, 92, 118, 70 }, 14, 0, FX(0, 34, 38, 78), PAT(6)  },
    { "FLOCK BRASS CHORD",  { SW3D_MOT_FLOCK,   SW3D_TMB_SUBMASS,   98,  46,  40,  24,  36, 108 }, { 10, 90, 116, 62 }, 16, 0, FX(2, 28, 30, 68), PAT(6)  },
    { "RAIN CATHEDRAL CHD", { SW3D_MOT_RAIN3D,  SW3D_TMB_VOXFORM,  112,  70,  26,  38,  32, 118 }, { 16, 94, 120, 74 }, 12, 0, FX(0, 32, 40, 84), PAT(6)  },
    { "STARFIELD CHORD 3D", { SW3D_MOT_FLYTHRU, SW3D_TMB_FLUIDDRP, 104,  86,  82,  42,  58, 122 }, { 14, 92, 118, 72 }, 14, 0, FX(0, 34, 44, 80), PAT(6)  },

    { "3D THUNDERCELL",       { SW3D_MOT_VORTEX,  SW3D_TMB_SUBMASS,  120, 112,  84,  74,  68, 120 }, { 18, 98, 114, 92 }, 20, 0, FX(2, 34, 44, 86), PAT(13) },
    { "3D BLIZZARD SWIRL",    { SW3D_MOT_FLYTHRU, SW3D_TMB_CHITIN,   118,  88, 112,  54,  76, 122 }, { 14, 94, 116, 80 }, 18, 0, FX(4, 28, 40, 78), PAT(13) },
    { "3D WATERFALL CAVE",    { SW3D_MOT_RAIN3D,  SW3D_TMB_FLUIDDRP, 126,  94,  24,  62,  22, 116 }, { 10, 96, 120, 86 }, 12, 0, FX(0, 34, 48, 88), PAT(7)  },
    { "3D AURORA CURTAIN",    { SW3D_MOT_ORBIT,   SW3D_TMB_CHOIRCLD, 112,  98,  32,  18,  44, 122 }, { 42, 98, 124, 96 }, 12, 0, FX(0, 38, 44, 90), PAT(5)  },
    { "3D DUST STORM",        { SW3D_MOT_FLOCK,   SW3D_TMB_CHITIN,   116, 102,  72,  68,  58, 114 }, { 28, 94, 114, 84 }, 16, 0, FX(2, 26, 38, 76), PAT(13) },
    { "3D OCEAN DEPTHS",      { SW3D_MOT_ABYSSAL, SW3D_TMB_SUBMASS,  104, 118,  22,  88,  34, 108 }, { 46, 100,126, 98 }, 10, 0, FX(0, 30, 36, 86), PAT(5)  },
    { "3D METEOR SHOWER",     { SW3D_MOT_FLYTHRU, SW3D_TMB_METALFM,  116, 114, 126,  36,  64, 126 }, {  6, 92, 104, 78 }, 22, 0, FX(2, 32, 52, 82), PAT(13) },
    { "3D RAINFOREST CANOPY", { SW3D_MOT_RAIN3D,  SW3D_TMB_FLUIDDRP, 108,  82,  28,  48,  38, 118 }, { 30, 96, 118, 88 }, 14, 0, FX(0, 32, 42, 86), PAT(5)  },
};

static const char *const SWARM_3D_CAT[N_SWARM_3D_PRESETS] = {
    "PAD",   "FX",    "FX",    "VOCAL", "PAD",   "FX",    "FX",    "FX",
    "BASS",  "BASS",  "BASS",  "BASS",  "VOCAL", "VOCAL", "VOCAL", "VOCAL",
    "KEYS",  "KEYS",  "KEYS",  "KEYS",  "PLUCK", "PLUCK", "PLUCK", "PLUCK",
    "LEAD",  "LEAD",  "LEAD",  "LEAD",  "CHORD", "CHORD", "CHORD", "CHORD",
    "FX",    "FX",    "FX",    "PAD",   "FX",    "PAD",   "FX",    "PAD"
};
_Static_assert(NELEM(SWARM_3D_CAT) == NELEM(SWARM_3D_PRESETS), "SWARM_3D_CAT matches presets");

static const engine_t ENG_SWARM_3D = {
    .name       = "SWARM-3D",
    .page_title = { "SWARM-3D", "BINAURAL" },
    .edit = {
        { "MOTION",    F_ENUM, 0, SWARM3D_MOT_N - 1,   0, N_SW3D_MOTION, 0 },
        { "TIMBRE",    F_ENUM, 0, SWARM3D_TMB_N - 1,   0, N_SW3D_TIMBRE, 0 },
        { "DENSITY",   F_PCT,  0, 127,                96, 0,             0 },
        { "SCALE 3D",  F_PCT,  0, 127,                56, 0,             0 },
        { "DOPPLER",   F_PCT,  0, 127,                48, 0,             0 },
        { "AIR ABS",   F_PCT,  0, 127,                42, 0,             0 },
        { "MIC MOVE",  F_PCT,  0, 127,                36, 0,             0 },
        { "STEREO 3D", F_PCT,  0, 127,               108, 0,             0 },
    },
    .presets  = SWARM_3D_PRESETS,
    .npresets = NELEM(SWARM_3D_PRESETS),
    .knob     = { P_E2, P_E3, P_E4, P_E7 },
    .poly     = SWARM3D_POLY,
    .mem      = (uint16_t)sizeof(swarm_3d_part_t),
    .keep     = 0u,
    .note_on  = swarm_3d_note_on,
    .render   = swarm_3d_render,
};

#endif /* UNLEASHED_ENG_SWARM_3D_C */
