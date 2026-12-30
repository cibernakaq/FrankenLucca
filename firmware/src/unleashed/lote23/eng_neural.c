/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * #67 NEURAL (ENG_NEURAL, ENGI_NEURAL = 67u) — Thin Felucca adapter over
 * the pure zero-GPL C11 kernel in firmware/src/fl_orig/kernels/neural_kernel.h.
 */
#ifndef UNLEASHED_ENG_NEURAL_C
#define UNLEASHED_ENG_NEURAL_C

#include "../ul_dsp_compat.h"
#include "ul_v220_engines.h"
#include "../../fl_orig/kernels/neural_kernel.h"

#define NEURAL_POLY 16u

_Static_assert((uint32_t)NRL_MODEL_N == (uint32_t)FL_NRL_MODEL_N, "NEURAL model count mismatch");
_Static_assert((uint32_t)UL_NEURAL_HARM_N == (uint32_t)FL_NEURAL_HARM_N, "NEURAL harm count mismatch");
_Static_assert((uint32_t)UL_NEURAL_CURVE_N == (uint32_t)FL_NEURAL_CURVE_N, "NEURAL curve count mismatch");
_Static_assert((uint32_t)UL_NEURAL_LATENT_N == (uint32_t)FL_NEURAL_LATENT_N, "NEURAL latent count mismatch");
_Static_assert((uint32_t)UL_NEURAL_WT_SIZE == (uint32_t)FL_NEURAL_WT_SIZE, "NEURAL wt size mismatch");

typedef struct {
    fl_neural_vst_t v[NEURAL_POLY];
    float           wt_buf[UL_NEURAL_WT_SIZE];
    float           wt_last_morph;
    uint8_t         wt_inited;
    uint8_t         wt_has_ext;
} neural_mem_t;

#ifdef ENG_MEM_FITS
ENG_MEM_FITS("NEURAL", sizeof(neural_mem_t));
#else
_Static_assert(sizeof(neural_mem_t) <= 34816u, "NEURAL state over ENG_MEM_PART");
#endif

static void neural_note_on(track_t *t, voice_t *v)
{
    uint32_t p = (uint32_t)(t - trk) % NPART;
    uint32_t vi = (uint32_t)(v - t->v);
    neural_mem_t *nm = (neural_mem_t *)ENG_MEM(p);
    int16_t params[8];
    uint32_t k, seed;
    fl_neural_vis_out_t vo;

    if (vi >= NEURAL_POLY)
        return;
    for (k = 0u; k < 8u; k++)
        params[k] = t->p[P_E0 + k];
    seed = (v->age * 2654435761u) ^ ((p + 1u) * 0x9E3779B9u) ^ ((vi + 1u) * 0x85EBCA6Bu) ^ 0x4E455531u;

    if (vi == 0u) {
        memset(&vo, 0, sizeof vo);
        fl_neural_note_on(&nm->v[vi], params, v->note, seed, ul_v220_neural_hooks.ddsp_step, &vo);
        ul_neural_vis[p].model = vo.model;
        for (k = 0u; k < UL_NEURAL_HARM_N; k++)
            ul_neural_vis[p].harm[k] = vo.harm[k];
        ul_neural_vis[p].noise_mix = vo.noise_mix;
        ul_neural_vis[p].active = vo.active;
    } else {
        fl_neural_note_on(&nm->v[vi], params, v->note, seed, ul_v220_neural_hooks.ddsp_step, 0);
    }
}

static void neural_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    uint32_t ti = (uint32_t)(t - trk) % NPART;
    uint32_t vi = (uint32_t)(v - t->v);
    neural_mem_t *nm = (neural_mem_t *)ENG_MEM(ti);
    fl_neural_vst_t *vs;
    const int16_t *p = t->p;
    int32_t *vside = ul_voice_side_ptr();
    float mid[CTL], side[CTL];
    float hex_lat[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
    uint32_t hex_act = 0u;
    fl_orig_voice_in_t in;
    fl_neural_vis_out_t vo;
    uint32_t model, base_inc, k, i, seed;
    float fine_mul, dt, shape_mod, cutoff_mod, env01, stereo01;
    const float *wt_ptr = 0;
    int has_stereo;

    if (vi >= NEURAL_POLY || n == 0u || n > CTL)
        return;
    vs = &nm->v[vi];

    model      = (uint32_t)clamp(p[P_E0], 0, NRL_MODEL_N - 1);
    shape_mod  = m ? ((float)(m->shape - (64 << 8)) * (0.5f / 256.0f)) : 0.0f;
    cutoff_mod = m ? ((float)(m->cutoff - (64 << 8)) * (0.5f / 256.0f)) : 0.0f;
    stereo01   = (float)clamp(p[P_E7], 0, 127) * (1.0f / 127.0f);
    has_stereo = (stereo01 > 0.01f);

    base_inc = (m && m->inc) ? m->inc : 1u;
    fine_mul = m ? (1.0f + (float)m->fine * (1.0f / 4096.0f)) : 1.0f;
    dt       = flm_clampf((float)base_inc * (1.0f / 4294967296.0f) * fine_mul, 1e-5f, 0.42f);
    env01    = m ? flm_clampf((float)m->envq15 * (1.0f / 32768.0f), 0.0f, 1.0f) : 0.8f;
    seed     = (v->age * 2654435761u) ^ ((ti + 1u) * 0x9E3779B9u) ^ ((vi + 1u) * 0x85EBCA6Bu) ^ 0x4E455531u;

    /* Read live Android Hexagon NPU / LiteRT latent offset if active */
    ul_v220_get_hexagon_latent(ti, hex_lat, &hex_act);

    /* Prepare 256-sample wavetable buffer for NEUR-WT (8) in adapter */
    if (model == NRL_NEUR_WT) {
        uint32_t wt_act = 0u;
        ul_v220_get_wt256(ti, nm->wt_buf, &wt_act);
        if (!wt_act) {
            float lat_ph_next = vs->inited ? vs->lat_ph : 0.0f;
            lat_ph_next += 0.45f * ((float)n / (float)FS);
            if (lat_ph_next >= 1.0f)
                lat_ph_next -= 1.0f;
            float morph01   = flm_clampf(((float)p[P_E1] + shape_mod) * (1.0f / 127.0f), 0.0f, 1.0f);
            float bright01  = flm_clampf(((float)p[P_E4] + cutoff_mod) * (1.0f / 127.0f), 0.0f, 1.0f);
            float hex_mix01 = (float)clamp(p[P_E6], 0, 127) * (1.0f / 127.0f);
            float local_lat = flm_sin_turns(lat_ph_next) * 0.5f;
            float hex_eff   = hex_mix01 * (hex_act ? hex_lat[0] : local_lat);
            float morph_eff = flm_clampf(morph01 + 0.35f * hex_eff, 0.0f, 1.0f);
            if (!nm->wt_inited || nm->wt_has_ext || flm_fabsf(morph_eff - nm->wt_last_morph) > 0.015f) {
                float wt32[UL_NEURAL_WT_CTRL_N];
                float s_freq = 1.0f + 3.0f * morph_eff + 1.2f * hex_eff;
                float s_phase = 0.25f + 1.5f * bright01;
                for (k = 0u; k < UL_NEURAL_WT_CTRL_N; k++) {
                    float th = (float)k * (1.0f / (float)UL_NEURAL_WT_CTRL_N);
                    float carrier = flm_sin_turns(th);
                    float siren_mod = flm_sin_turns(th * 2.0f + 0.15f * s_freq * flm_sin_turns(th * 3.0f + s_phase * 0.2f));
                    float harm3 = 0.35f * flm_sin_turns(th * 3.0f + 0.3f * morph_eff);
                    wt32[k] = carrier * (0.65f + 0.35f * morph_eff) + 0.45f * siren_mod + harm3;
                }
                ul_v220_expand_wt32_to_256(wt32, nm->wt_buf);
                nm->wt_last_morph = morph_eff;
                nm->wt_inited = 1u;
                nm->wt_has_ext = 0u;
            }
        } else {
            nm->wt_has_ext = 1u;
            nm->wt_inited = 1u;
        }
        wt_ptr = nm->wt_buf;
    }

    memset(&in, 0, sizeof in);
    in.sample_rate = (float)FS;
    in.note        = v->note;
    in.vel_raw     = (float)v->vel;
    in.gate        = v->gate ? 1u : 0u;
    for (k = 0u; k < 8u; k++)
        in.p[k] = p[P_E0 + k];

    if (vi == 0u) {
        memset(&vo, 0, sizeof vo);
        fl_neural_render_f32(vs, &in, dt, shape_mod, cutoff_mod, env01, seed,
                             wt_ptr, hex_act ? hex_lat : 0,
                             ul_v220_neural_hooks.ddsp_step, &vo,
                             mid, has_stereo ? side : 0, n);
        ul_neural_vis_t *nv = &ul_neural_vis[ti];
        for (k = 0u; k < UL_NEURAL_HARM_N; k++)
            nv->harm[k] = vo.harm[k];
        nv->noise_mix = vo.noise_mix;
        nv->drive01 = vo.drive01;
        nv->model = vo.model;
        nv->npu_active = vo.npu_active;
        for (k = 0u; k < UL_NEURAL_LATENT_N; k++)
            nv->latent[k] = vo.latent[k];
        nv->active = vo.active;

        if (ul_v220_neural_hooks.eval_curve) {
            ul_v220_neural_hooks.eval_curve(model, vo.morph_eff, vo.drive01, nv->latent, nv->curve);
        } else {
            for (k = 0u; k < UL_NEURAL_CURVE_N; k++) {
                float xi = -1.0f + 2.0f * (float)k / (float)(UL_NEURAL_CURVE_N - 1u);
                nv->curve[k] = fl_neural_c_waveshape(model, xi, vo.morph_eff, vo.drive01, vo.hex_eff);
            }
        }
    } else {
        fl_neural_render_f32(vs, &in, dt, shape_mod, cutoff_mod, env01, seed,
                             wt_ptr, hex_act ? hex_lat : 0,
                             ul_v220_neural_hooks.ddsp_step, 0,
                             mid, has_stereo ? side : 0, n);
    }

    for (i = 0u; i < n; i++) {
        out[i] += voice_amp((int32_t)(mid[i] * 36500.0f), m, i);
        if (has_stereo)
            vside[i] = voice_amp((int32_t)(side[i] * 36500.0f), m, i);
    }
    if (has_stereo)
        ul_voice_side_commit();
}

/* 28 Curated, Level-Matched Factory Presets (ZERO "INIT"):
 * {MODEL, MORPH, RESO, NOISE, BRIGHT, DRIVE, HEX-MIX, STEREO}, {A,D,S,R}, fenv, mono, FX, PAT */
static const preset_t NEURAL_PRESETS[N_NEURAL_PRESETS] = {
    { "CELLO BOW",    { NRL_CELLO,    42,  48,  26,  76,  28,  34,  48 }, { 26, 92, 118, 66 }, 14, 0, FX(0, 30, 24, 66), PAT(5)  },
    { "NEURAL BRASS", { NRL_BRASS,    56,  54,  18,  88,  46,  28,  42 }, {  8, 86, 114, 48 }, 22, 0, FX(4, 22, 20, 52), PAT(4)  },
    { "GLASS MARIMBA", { NRL_MARIMBA,  34,  62,  14,  96,  16,  22,  58 }, {  0, 78,  34, 56 }, 18, 0, FX(0, 24, 34, 62), PAT(7)  },
    { "WARM MOOG",    { NRL_MOOG,     48,  68,  10,  72,  58,  24,  28 }, {  0, 76, 108, 32 }, 28, 1, FX(6, 14, 16, 28), PAT(2)  },
    { "VOCAL REED",   { NRL_REED,     64,  58,  38,  82,  36,  44,  52 }, { 14, 88, 112, 58 }, 16, 0, FX(0, 32, 28, 64), PAT(5)  },
    { "TABLA SKIN",   { NRL_TABLA,    52,  66,  48,  86,  42,  30,  36 }, {  0, 70,  28, 40 }, 24, 0, FX(2, 16, 26, 48), PAT(12) },
    { "FM MORPH",     { NRL_FM_MORPH, 74,  52,  16,  98,  52,  68,  66 }, {  2, 84,  88, 54 }, 22, 0, FX(0, 34, 32, 64), PAT(3)  },
    { "BIOMECH",      { NRL_BIOMECH,  82,  76,  44,  94,  78,  64,  72 }, {  0, 78,  96, 42 }, 30, 1, FX(8, 24, 28, 52), PAT(1)  },

    { "HEX CELLO",    { NRL_CELLO,    68,  56,  32,  84,  34,  96,  64 }, { 32, 94, 120, 74 }, 14, 0, FX(0, 38, 30, 72), PAT(5)  },
    { "BRASS SWELL",  { NRL_BRASS,    44,  48,  22,  78,  38,  52,  54 }, { 34, 92, 118, 68 }, 18, 0, FX(0, 34, 26, 66), PAT(5)  },
    { "CRYSTAL BAR",  { NRL_MARIMBA,  62,  74,  18, 112,  12,  48,  74 }, {  0, 88,  46, 72 }, 16, 0, FX(0, 30, 40, 74), PAT(7)  },
    { "ACID NEURAL",  { NRL_MOOG,     78,  84,  14,  86,  86,  36,  24 }, {  0, 68,  84, 26 }, 38, 1, FX(8, 10, 20, 26), PAT(1)  },
    { "CHOIR REED",   { NRL_REED,     48,  64,  42,  76,  24,  74,  84 }, { 38, 96, 120, 82 }, 12, 0, FX(0, 44, 36, 78), PAT(5)  },
    { "PERC TABLA",   { NRL_TABLA,    38,  58,  62,  92,  48,  20,  44 }, {  0, 64,   0, 34 }, 26, 1, FX(4, 12, 22, 42), PAT(12) },
    { "BELL MORPH",   { NRL_FM_MORPH, 46,  66,  12, 104,  32,  82,  78 }, {  0, 92,  54, 76 }, 18, 0, FX(0, 32, 42, 74), PAT(7)  },
    { "CYBER LEAD",   { NRL_BIOMECH,  64,  72,  28,  98,  84,  58,  48 }, {  0, 76, 108, 34 }, 32, 1, FX(8, 18, 24, 40), PAT(4)  },

    { "SILK PAD",     { NRL_CELLO,    54,  44,  34,  72,  18,  76,  88 }, { 46, 96, 122, 88 }, 12, 0, FX(0, 46, 38, 82), PAT(5)  },
    { "SUB ANALOG",   { NRL_MOOG,     28,  52,   8,  56,  64,  18,  16 }, {  0, 74, 114, 28 }, 28, 1, FX(6,  8,  0, 16), PAT(2)  },
    { "BREATHY FLUTE",  { NRL_REED,     32,  42,  68,  84,  14,  46,  52 }, { 16, 88, 112, 62 }, 14, 0, FX(0, 26, 30, 66), PAT(4)  },
    { "RESONANT PLUCK",   { NRL_MARIMBA,  72,  82,  22,  92,  36,  40,  46 }, {  0, 72,  38, 44 }, 24, 0, FX(0, 22, 30, 52), PAT(3)  },
    { "METAL VOX",    { NRL_FM_MORPH, 92,  76,  24,  96,  62,  72,  68 }, { 10, 86, 104, 58 }, 20, 0, FX(4, 30, 32, 62), PAT(6)  },
    { "WARM STRINGS",    { NRL_CELLO,    36,  38,  20,  68,  22,  58,  76 }, { 34, 94, 118, 76 }, 12, 0, FX(0, 42, 28, 70), PAT(5)  },
    { "LATENT BASS",  { NRL_BIOMECH,   48,  62,  18,  70,  72,  92,  28 }, {  0, 72, 110, 28 }, 30, 1, FX(8, 12, 14, 24), PAT(2)  },
    { "NEURAL DRONE",   { NRL_BRASS,     86,  74,  36,  74,  54,  88,  86 }, { 48, 98, 122, 92 }, 16, 0, FX(2, 44, 42, 84), PAT(5)  },

    { "SIREN WT",     { NRL_NEUR_WT,   46,  52,  16,  88,  34,  62,  58 }, {  4, 86, 108, 56 }, 20, 0, FX(0, 32, 28, 64), PAT(3)  },
    { "HEX WT PAD",   { NRL_NEUR_WT,   64,  48,  22,  76,  24,  84,  82 }, { 38, 94, 120, 78 }, 14, 0, FX(0, 42, 36, 76), PAT(5)  },
    { "DDSP MALLET",  { NRL_DDSP_PERC, 42,  68,  44,  92,  28,  48,  54 }, {  0, 78,  46, 52 }, 22, 0, FX(0, 24, 30, 58), PAT(7)  },
    { "MODAL BELL",   { NRL_DDSP_PERC, 76,  82,  26,  98,  22,  66,  74 }, {  0, 92,  68, 76 }, 18, 0, FX(0, 30, 38, 70), PAT(7)  },
};

static const engine_t ENG_NEURAL = {
    .name       = "NEURAL",
    .page_title = { "NEURAL", "DDSP-NPU" },
    .edit = {
        { "MODEL",   F_ENUM,   0, NRL_MODEL_N - 1,  0, N_NEURAL_MODEL, 0 },
        { "MORPH",   F_PCT,    0, 127,             48, 0,              0 },
        { "RESO",    F_PCT,    0, 127,             52, 0,              0 },
        { "NOISE",   F_PCT,    0, 127,             24, 0,              0 },
        { "BRIGHT",  F_CUTOFF, 0, 127,             84, 0,              0 },
        { "DRIVE",   F_PCT,    0, 127,             36, 0,              0 },
        { "HEX-MIX", F_PCT,    0, 127,             40, 0,              0 },
        { "STEREO",  F_PCT,    0, 127,             42, 0,              0 },
    },
    .presets  = NEURAL_PRESETS,
    .npresets = NELEM(NEURAL_PRESETS),
    .knob     = { P_E1, P_E4, P_E5, P_E6 },
    .poly     = NEURAL_POLY,
    .mem      = (uint16_t)sizeof(neural_mem_t),
    .keep     = 0u,
    .note_on  = neural_note_on,
    .render   = neural_render,
};

#endif /* UNLEASHED_ENG_NEURAL_C */
