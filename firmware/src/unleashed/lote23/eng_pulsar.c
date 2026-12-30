/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * #65 PULSAR v2 (ENG_PULSAR, ENGI_PULSAR = 65u) — Thin Felucca adapter over
 * the pure zero-GPL C11 kernel in firmware/src/fl_orig/kernels/pulsar_kernel.h.
 */
#ifndef UNLEASHED_ENG_PULSAR_C
#define UNLEASHED_ENG_PULSAR_C

#include "../ul_dsp_compat.h"
#include "ul_v220_engines.h"
#include "../../fl_orig/kernels/pulsar_kernel.h"

#define PULSAR_POLY 16u

_Static_assert((uint32_t)PLS_MODE_N == (uint32_t)FL_PLS_MODE_N, "PULSAR mode count mismatch");

typedef struct {
    fl_pulsar_vst_t v[PULSAR_POLY];
} pulsar_mem_t;

#ifdef ENG_MEM_FITS
ENG_MEM_FITS("PULSAR", sizeof(pulsar_mem_t));
#else
_Static_assert(sizeof(pulsar_mem_t) <= 34816u, "PULSAR state over ENG_MEM_PART");
#endif

static void pulsar_note_on(track_t *t, voice_t *v)
{
    uint32_t p = (uint32_t)(t - trk) % NPART;
    uint32_t vi = (uint32_t)(v - t->v);
    pulsar_mem_t *pm = (pulsar_mem_t *)ENG_MEM(p);
    int16_t params[8];
    uint32_t k, seed;
    fl_pulsar_vis_out_t vo;

    if (vi >= PULSAR_POLY)
        return;
    for (k = 0u; k < 8u; k++)
        params[k] = t->p[P_E0 + k];
    seed = (v->age * 2654435761u) ^ ((p + 1u) * 0x9E3779B9u) ^ ((vi + 1u) * 0x85EBCA6Bu) ^ 0x50554C31u;

    if (vi == 0u) {
        memset(&vo, 0, sizeof vo);
        vo.mask_hist = ul_pulsar_vis[p].mask_hist;
        fl_pulsar_note_on(&pm->v[vi], params, seed, &vo);
        ul_pulsar_vis[p].mask_hist = vo.mask_hist;
        ul_pulsar_vis[p].active = vo.active;
    } else {
        fl_pulsar_note_on(&pm->v[vi], params, seed, 0);
    }
}

static void pulsar_render_f32(track_t *t, voice_t *v, float *out_l, float *out_r, uint32_t n, const vmod_t *m)
{
    uint32_t ti = (uint32_t)(t - trk) % NPART;
    uint32_t vi = (uint32_t)(v - t->v);
    pulsar_mem_t *pm = (pulsar_mem_t *)ENG_MEM(ti);
    fl_orig_voice_in_t in;
    fl_pulsar_vis_out_t vo;
    uint32_t base_inc, k, seed;
    float fine_mul, dt_base, amp0, amp1, vfs_scale, shape_mod, cutoff_mod;
    int is_mono;

    if (!t || !v || !out_l || !out_r || vi >= PULSAR_POLY || n == 0u || n > CTL)
        return;

    base_inc = (m && m->inc) ? m->inc : pitch_inc((uint32_t)clamp(v->pitch_cur, 0, 2047));
    if (base_inc == 0u)
        base_inc = 1u;
    fine_mul   = m ? (1.0f + (float)m->fine * (1.0f / 4096.0f)) : 1.0f;
    dt_base    = flm_clampf((float)base_inc * (1.0f / 4294967296.0f) * fine_mul, 1e-5f, 0.35f);
    amp0       = m ? ((float)m->amp0 * (1.0f / 32768.0f)) : 1.0f;
    amp1       = m ? ((float)m->amp1 * (1.0f / 32768.0f)) : 1.0f;
    vfs_scale  = (float)VOICE_FS * (1.0f / 32768.0f) * 1.46f;
    shape_mod  = m ? ((float)(m->shape - (64 << 8)) * (0.5f / 256.0f)) : 0.0f;
    cutoff_mod = m ? ((float)(m->cutoff - (64 << 8)) * (0.4f / 256.0f)) : 0.0f;
    is_mono    = (t->p[P_VOICE] == V_MONO) ? 1 : 0;
    seed       = (v->age * 2654435761u) ^ ((ti + 1u) * 0x9E3779B9u) ^ ((vi + 1u) * 0x85EBCA6Bu) ^ 0x50554C31u;

    memset(&in, 0, sizeof in);
    in.sample_rate = (float)FS;
    in.note        = v->note;
    in.vel_raw     = (float)v->vel;
    in.gate        = v->gate ? 1u : 0u;
    for (k = 0u; k < 8u; k++)
        in.p[k] = t->p[P_E0 + k];

    if (vi == 0u) {
        memset(&vo, 0, sizeof vo);
        vo.mask_hist = ul_pulsar_vis[ti].mask_hist;
        fl_pulsar_render_f32(&pm->v[vi], &in, dt_base, amp0, amp1, vfs_scale,
                             shape_mod, cutoff_mod, is_mono, seed, &vo, out_l, out_r, n);
        ul_pulsar_vis_t *pv = &ul_pulsar_vis[ti];
        pv->duty01 = vo.duty01;
        pv->formant_ratio = vo.formant_ratio;
        pv->drive01 = vo.drive01;
        pv->mask_hist = vo.mask_hist;
        pv->mode = vo.mode;
        pv->active = vo.active;
        for (k = 0u; k < 64u; k++)
            pv->wave[k] = vo.wave[k];
        for (k = 0u; k < 8u; k++)
            pv->spec[k] = vo.spec[k];
    } else {
        fl_pulsar_render_f32(&pm->v[vi], &in, dt_base, amp0, amp1, vfs_scale,
                             shape_mod, cutoff_mod, is_mono, seed, 0, out_l, out_r, n);
    }
}

static void pulsar_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    float fl[CTL], fr[CTL];
    int32_t *vside = ul_voice_side_ptr();
    int has_side = 0;
    uint32_t i;

    if (!out || n == 0u || n > CTL)
        return;
    for (i = 0u; i < n; i++)
        fl[i] = fr[i] = 0.0f;
    pulsar_render_f32(t, v, fl, fr, n, m);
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

/* 40 Curated, Level-Matched Factory Presets (ZERO "INIT"):
 * {MODE, DUTY, FORMANT, SHAPE, MASK, JITTER, SPREAD, DRIVE}, {A,D,S,R}, fenv, mono, FX, PAT */
static const preset_t PULSAR_PRESETS[N_PULSAR_PRESETS] = {
    { "PULSAR CHOIR",    { PLS_DUAL_FORM,  78,  48,  34,   0,  22,  64,  18 }, { 26, 94, 118, 72 }, 14, 0, FX(0, 38, 28, 70), PAT(5)  },
    { "ACID FORMANTS",   { PLS_PULSAR,     34,  76,  62,   0,   8,  28,  72 }, {  0, 74,  92, 30 }, 34, 1, FX(8, 12, 22, 32), PAT(1)  },
    { "GLASS PULSAR",    { PLS_FOF,        38,  92,  24,   0,  14,  54,  18 }, {  2, 88,  82, 66 }, 18, 0, FX(0, 32, 38, 74), PAT(7)  },
    { "SUB RHYTHM",      { PLS_PULSAR,     52,  16,  84,  48,  10,  22,  58 }, {  0, 78, 112, 32 }, 26, 1, FX(6,  8, 18, 24), PAT(2)  },
    { "EUCLID BELL",     { PLS_FOF,        40,  86,  52,  56,  16,  62,  32 }, {  0, 92,  86, 76 }, 16, 0, FX(0, 26, 42, 72), PAT(7)  },
    { "CLOUD TRAIN",     { PLS_STOCH_MASK, 64,  62,  52,  68,  74,  88,  20 }, { 34, 96, 116, 84 }, 12, 0, FX(0, 44, 44, 82), PAT(5)  },
    { "VOSIM BRASS",     { PLS_VOSIM,      66,  54,  40,   0,  12,  36,  42 }, {  8, 86, 112, 46 }, 24, 0, FX(4, 22, 20, 48), PAT(4)  },
    { "FOF SOPRANO",     { PLS_FOF,        82,  64,  58,   0,  20,  48,  14 }, { 22, 92, 116, 68 }, 14, 0, FX(0, 30, 32, 68), PAT(5)  },

    { "GLISSANDO LIQUID",{ PLS_GLISS,      58,  72, 108,   0,  18,  72,  26 }, {  6, 86, 108, 54 }, 22, 0, FX(0, 36, 36, 64), PAT(3)  },
    { "STOCH SPARK",     { PLS_STOCH_MASK, 36, 104,  38,  68,  88,  94,  38 }, {  0, 84,  94, 56 }, 20, 0, FX(0, 28, 46, 76), PAT(7)  },
    { "TAPE GRANULE",    { PLS_PULSAR,     74,  38,  44,  24,  48,  58,  46 }, { 16, 90, 114, 62 }, 16, 0, FX(4, 26, 28, 60), PAT(5)  },
    { "WARM VOWEL",      { PLS_DUAL_FORM,  88,  42,  68,   0,  14,  44,  22 }, { 18, 90, 118, 64 }, 16, 0, FX(0, 34, 24, 62), PAT(5)  },
    { "CHIRP PLUCK",     { PLS_GLISS,      38,  96,  26,   0,  10,  40,  34 }, {  0, 86,  64, 48 }, 26, 0, FX(0, 20, 32, 52), PAT(3)  },
    { "CYBER REED",      { PLS_VOSIM,      44,  78,  82,  16,  12,  52,  64 }, {  2, 80, 102, 40 }, 28, 0, FX(6, 24, 26, 46), PAT(6)  },
    { "HOLLOW PIPE",     { PLS_FOF,        72,  34,  96,   0,  18,  32,  24 }, { 12, 90, 114, 58 }, 14, 0, FX(0, 22, 30, 64), PAT(4)  },
    { "CELLO GRAIN",     { PLS_PULSAR,     84,  28,  28,   0,  26,  42,  32 }, { 28, 94, 118, 68 }, 14, 0, FX(0, 28, 22, 60), PAT(5)  },

    { "DRONE SWARM",     { PLS_DUAL_FORM,  94,  58,  48,  34,  56,  96,  38 }, { 48, 98, 122, 92 }, 12, 0, FX(0, 48, 40, 84), PAT(5)  },
    { "STEP STUTTER",    { PLS_STOCH_MASK, 46,  66,  72,  76,  28,  68,  48 }, {  0, 76,  96, 36 }, 24, 0, FX(4, 18, 34, 48), PAT(13) },
    { "ROBOT TALK",      { PLS_VOSIM,      54,  44, 104,   0,   6,  24,  54 }, {  0, 74, 106, 34 }, 22, 1, FX(4, 14, 24, 38), PAT(6)  },
    { "CRYSTAL DROP",    { PLS_GLISS,      46, 108,  86,  18,  24,  76,  30 }, {  0, 92,  80, 68 }, 18, 0, FX(0, 30, 44, 78), PAT(7)  },
    { "DEEP PULSE",      { PLS_PULSAR,     38,  12, 112,   0,   8,  18,  68 }, {  0, 76, 114, 30 }, 28, 1, FX(8, 10, 12, 22), PAT(2)  },
    { "DUAL CHORD",      { PLS_DUAL_FORM,  72,  68,  22,   0,  18,  82,  20 }, { 14, 92, 114, 66 }, 16, 0, FX(0, 40, 34, 72), PAT(5)  },
    { "LASER FOF",       { PLS_FOF,        36, 114,  72,   0,  10,  46,  52 }, {  0, 84,  84, 42 }, 32, 1, FX(4, 16, 28, 42), PAT(1)  },
    { "MICRO RAIN",      { PLS_STOCH_MASK, 42,  88,  42,  74,  96, 104,  28 }, {  8, 90, 102, 78 }, 14, 0, FX(0, 36, 48, 86), PAT(7)  },

    /* VOWEL-3F: Absolute-Hz A-E-I-O-U Triple-Formant Vocal & Choir Presets */
    { "FOF BARITONE",    { PLS_VOWEL_3F,   76,  18,  22,   0,  14,  48,  16 }, { 22, 92, 118, 66 }, 14, 0, FX(0, 34, 24, 68), PAT(5)  },
    { "FOF ALTO CHOIR",  { PLS_VOWEL_3F,   84,  52,  96,   0,  20,  76,  14 }, { 28, 94, 120, 76 }, 12, 0, FX(0, 42, 32, 78), PAT(5)  },
    { "VOWEL MORPH 3F",  { PLS_VOWEL_3F,   68,  72,  64,   0,  16,  62,  26 }, { 12, 88, 112, 58 }, 22, 0, FX(0, 36, 34, 66), PAT(6)  },
    { "GREGORIAN FOF",   { PLS_VOWEL_3F,   92, 108,  36,   0,  18,  86,  18 }, { 38, 96, 120, 88 }, 10, 0, FX(0, 38, 38, 88), PAT(5)  },

    /* BURST-SUB: Curtis Roads Burst:Rest (b:s) Subharmonic & Syncopated FM Presets */
    { "BURST SUB 3:2",   { PLS_BURST_SUB,  54,  42,  58,  39,  10,  44,  52 }, {  0, 82, 112, 36 }, 24, 1, FX(4, 16, 26, 36), PAT(2)  },
    { "POLYRHYTHM 5:3",  { PLS_BURST_SUB,  48,  68,  74,  70,  18,  68,  44 }, {  0, 84, 108, 44 }, 20, 0, FX(0, 26, 36, 54), PAT(3)  },
    { "SUBHARM BASS",    { PLS_BURST_SUB,  66,  20,  34,  86,   6,  20,  68 }, {  0, 78, 116, 28 }, 30, 1, FX(8,  8, 12, 22), PAT(2)  },
    { "SYNCOPATED FOF",  { PLS_BURST_SUB,  44,  82,  92, 100,  14,  72,  46 }, {  0, 86, 102, 48 }, 22, 0, FX(2, 28, 38, 62), PAT(13) },

    /* Multi-Waveform Pulsaret Morph & Overlapping FOF Showcase Presets */
    { "FM PULSAR BELL",  { PLS_PULSAR,     42,  94, 116,   0,  12,  66,  86 }, {  0, 94,  76, 80 }, 18, 0, FX(0, 28, 40, 76), PAT(7)  },
    { "METALLIC FORMANT",{ PLS_BURST_SUB,  38,  86, 112,  24,  62,  78,  92 }, {  0, 88,  96, 56 }, 26, 0, FX(4, 24, 34, 64), PAT(1)  },
    { "CRYSTAL SWARM",   { PLS_STOCH_MASK, 60, 106,  98,  48,  76,  98,  74 }, { 24, 94, 114, 82 }, 14, 0, FX(0, 44, 44, 84), PAT(7)  },
    { "DIDG PULSAR",     { PLS_FOF,        74,  24,  88,  18,  28,  34,  78 }, {  6, 86, 116, 46 }, 24, 1, FX(6, 16, 22, 44), PAT(2)  },
    { "ANALOG TALK",     { PLS_DUAL_FORM,  64,  56,  82,   0,   8,  42,  64 }, {  2, 84, 110, 42 }, 28, 0, FX(4, 24, 26, 50), PAT(6)  },
    { "GLITCH CLOUD",    { PLS_STOCH_MASK, 32,  92, 120,  78, 104, 108,  88 }, {  0, 82,  92, 52 }, 22, 0, FX(6, 30, 46, 70), PAT(13) },
    { "ALIEN INSECT",    { PLS_GLISS,      40, 112, 114,  32,  68,  86,  82 }, {  0, 84,  98, 48 }, 24, 0, FX(4, 26, 38, 62), PAT(3)  },
    { "GLASS HARMONICA", { PLS_FOF,        86,  78,  16,   0,  10,  64,  12 }, { 18, 92, 118, 78 }, 12, 0, FX(0, 38, 36, 82), PAT(5)  },
};

static const engine_t ENG_PULSAR = {
    .name       = "PULSAR",
    .page_title = { "PULSAR", "MICRO" },
    .edit = {
        { "MODE",    F_ENUM, 0, PLS_MODE_N - 1,  0, N_PULSAR_MODE, 0 },
        { "DUTY",    F_PCT,  0, 127,            64, 0,             0 },
        { "FORMANT", F_PCT,  0, 127,            52, 0,             0 },
        { "SHAPE",   F_PCT,  0, 127,            44, 0,             0 },
        { "MASK",    F_PCT,  0, 127,             0, 0,             0 },
        { "JITTER",  F_PCT,  0, 127,            18, 0,             0 },
        { "SPREAD",  F_PCT,  0, 127,            36, 0,             0 },
        { "DRIVE",   F_PCT,  0, 127,            24, 0,             0 },
    },
    .presets  = PULSAR_PRESETS,
    .npresets = NELEM(PULSAR_PRESETS),
    .knob     = { P_E1, P_E2, P_E3, P_E4 },
    .poly     = PULSAR_POLY,
    .mem      = (uint16_t)sizeof(pulsar_mem_t),
    .keep     = 0u,
    .note_on  = pulsar_note_on,
    .render   = pulsar_render,
};

#endif /* UNLEASHED_ENG_PULSAR_C */
