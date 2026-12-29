/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * #93 ITER-MOD (ENG_ITER_MOD, ENGI_ITER_MOD = 93u) — v5.30
 * Clean-room Functional Iteration Synthesis (Di Scipio FIS) + Closed-Form
 * Bessel ModFM (Lazzarini) + DAFx 2024-2025 Wavelet-Packet Phase Modulation:
 *   - 4x oversampled nonlinear core with ADAA2 anti-aliasing & DC guard
 *   - Zero heap, zero libm/Android/Win headers, native stereo float32 via ENG_RENDER_F32. */
#ifndef UNLEASHED_ENG_ITER_MOD_C
#define UNLEASHED_ENG_ITER_MOD_C

#include "../ul_dsp_compat.h"
#include "../../fl_simd.h"

#ifndef ENGI_ITER_MOD
#define ENGI_ITER_MOD 93u
#endif

#define ITM_POLY      8u
#define ITM_N_PRESETS 24u

static const char *const N_ITM_MODE[] = {
    "FIS SIN", "MOD-FM", "WPPM", "DUAL HYB", 0
};

typedef struct {
    float ph;
    float mod_ph;
    fm_adaa2_t adaa_l, adaa_r;
    float dc_lx, dc_ly, dc_rx, dc_ry;
    float lp_l, lp_r;
    float f0;
    float vel_g;
    uint8_t active;
} itm_voice_t;

typedef struct {
    itm_voice_t v[ITM_POLY];
} itm_mem_t;

ENG_MEM_FITS("ITER-MOD", sizeof(itm_mem_t));
_Static_assert(sizeof(itm_mem_t) <= 34816u, "ITER-MOD state over ENG_MEM_PART");

static void itm_note_on(track_t *t, voice_t *v)
{
    uint32_t p = (uint32_t)(t - trk);
    uint32_t vi = (uint32_t)(v - t->v) % ITM_POLY;
    if (p >= NPART) return;
    itm_mem_t *mem = (itm_mem_t *)ENG_MEM(p);
    itm_voice_t *vs = &mem->v[vi];
    vs->f0 = 440.0f * fm_exp2f(((float)v->note - 69.0f) * (1.0f / 12.0f));
    vs->vel_g = 0.30f + 0.70f * ((float)(v->vel ? v->vel : 100u) * (1.0f / 127.0f));
    vs->ph = 0.0f;
    vs->mod_ph = 0.0f;
    fm_adaa2_init(&vs->adaa_l);
    fm_adaa2_init(&vs->adaa_r);
    vs->dc_lx = vs->dc_ly = vs->dc_rx = vs->dc_ry = 0.0f;
    vs->lp_l = vs->lp_r = 0.0f;
    vs->active = 1u;
}

static inline float itm_sample(uint32_t mode, float ph, float mph, float r_idx, uint32_t iters, float asym)
{
    float s = fm_sin_turns(ph);
    float m = fm_sin_turns(mph);
    uint32_t k;
    switch (mode) {
    case 0u: { /* Di Scipio Functional Iteration Synthesis: y = sin(r * sin(...)) */
        float x = s + asym * 0.35f * m;
        for (k = 0u; k < iters; k++) {
            float g = 0.25f + r_idx * (0.28f + 0.04f * (float)k);
            x = fm_sin_turns(x * g);
        }
        return x;
    }
    case 1u: { /* Lazzarini ModFM: exp(k * (cos(mph) - 1)) * cos(ph) */
        float k_fm = 0.2f + r_idx * 3.8f;
        float env = fm_expf(k_fm * (fm_sin_turns(mph + 0.25f) - 1.0f));
        float env2 = fm_expf(k_fm * 0.65f * (fm_sin_turns(mph + 0.25f + asym * 0.5f) - 1.0f));
        return fm_sin_turns(ph + 0.25f) * (0.65f * env + 0.35f * env2);
    }
    case 2u: { /* DAFx 24-25 Wavelet-Packet Phase Modulation */
        float win = 0.5f - 0.5f * fm_sin_turns(ph + 0.25f);
        float w1 = fm_sin_turns(ph * (1.0f + (float)iters) + r_idx * 0.45f * m);
        float w2 = fm_sin_turns(mph + asym * 0.5f * w1);
        return (w1 * win + 0.45f * w2 * (1.0f - win)) * 0.95f;
    }
    default: { /* DUAL HYB: ModFM feeding 2-step FIS */
        float k_fm = 0.15f + r_idx * 2.4f;
        float mf = fm_sin_turns(ph + 0.25f) * fm_expf(k_fm * (fm_sin_turns(mph + 0.25f) - 1.0f));
        float x = mf + asym * 0.30f * s;
        for (k = 0u; k < (iters > 2u ? 2u : iters); k++)
            x = fm_sin_turns(x * (0.35f + r_idx * 0.32f));
        return x;
    }
    }
}

static void iter_mod_render_f32(track_t *t, voice_t *v, float *out_l, float *out_r, uint32_t n, const vmod_t *m)
{
    uint32_t p = (uint32_t)(t - trk);
    uint32_t vi = (uint32_t)(v - t->v) % ITM_POLY;
    if (p >= NPART || !out_l || !out_r || n == 0u || n > CTL) return;
    itm_mem_t *mem = (itm_mem_t *)ENG_MEM(p);
    itm_voice_t *vs = &mem->v[vi];
    if (!vs->active) return;

    uint32_t mode   = (uint32_t)clamp(t->p[P_E0], 0, 3);
    float r_idx     = (float)clamp(t->p[P_E1], 0, 127) * (1.0f / 127.0f);
    uint32_t iters  = 1u + (uint32_t)(clamp(t->p[P_E2], 0, 127) >> 5); /* 1..4 */
    float ratio     = 0.5f + (float)clamp(t->p[P_E3], 0, 127) * (7.5f / 127.0f);
    float asym      = (float)clamp(t->p[P_E4], 0, 127) * (1.0f / 127.0f);
    float damp01    = (float)clamp(t->p[P_E5], 0, 127) * (1.0f / 127.0f);
    float drv01     = (float)clamp(t->p[P_E6], 0, 127) * (1.0f / 127.0f);
    float spread    = (float)clamp(t->p[P_E7], 0, 127) * (1.0f / 127.0f);

    float a0 = m ? ((float)m->amp0 * (1.0f / 32768.0f)) : 1.0f;
    float a1 = m ? ((float)m->amp1 * (1.0f / 32768.0f)) : a0;
    float da = (a1 - a0) / (float)n;
    float gain_cur = a0 * vs->vel_g;
    float gain_step = da * vs->vel_g;
    if (a0 <= 1e-6f && a1 <= 1e-6f && !v->gate) return;

    float f0 = vs->f0;
    if (m && m->inc > 0u) {
        float tgt = (float)m->inc * ((float)FS / 4294967296.0f);
        if (tgt > 20.0f && tgt < 6000.0f) f0 = tgt;
    }
    /* 4x oversampled phase increment */
    float dt_os = (f0 / (float)FS) * 0.25f;
    float mdt_os = dt_os * ratio;
    float lp_c = fm_clampf(0.18f + (1.0f - damp01) * 0.72f, 0.06f, 0.94f);
    float drv_g = 1.0f + drv01 * 2.2f;
    float drv_comp = 1.0f / (1.0f + drv01 * 0.65f);

    float ph = vs->ph, mph = vs->mod_ph;
    float dclx = vs->dc_lx, dcly = vs->dc_ly, dcrx = vs->dc_rx, dcry = vs->dc_ry;
    float lpl = vs->lp_l, lpr = vs->lp_r;
    uint32_t i, os;
    int mono_fast = (spread <= 1e-4f);
    for (i = 0u; i < n; i++) {
        float sl = 0.0f, sr = 0.0f;
        for (os = 0u; os < 4u; os++) {
            float xl = itm_sample(mode, ph, mph, r_idx, iters, asym) * drv_g;
            float yl_os = fm_tanh_adaa2(xl, &vs->adaa_l);
            sl += yl_os;
            if (mono_fast) {
                sr += yl_os;
            } else {
                float xr = itm_sample(mode, ph, mph + spread * 0.12f, r_idx, iters, asym) * drv_g;
                sr += fm_tanh_adaa2(xr, &vs->adaa_r);
            }
            ph += dt_os; if (ph >= 1.0f) ph -= 1.0f;
            mph += mdt_os; if (mph >= 1.0f) mph -= 1.0f;
        }
        sl *= 0.25f * drv_comp;
        sr *= 0.25f * drv_comp;
        lpl += lp_c * (sl - lpl);
        lpr += lp_c * (sr - lpr);
        float yl = lpl - dclx + 0.996f * dcly; dclx = lpl; dcly = yl;
        float yr = lpr - dcrx + 0.996f * dcry; dcrx = lpr; dcry = yr;
        out_l[i] += yl * 0.85f * gain_cur;
        out_r[i] += yr * 0.85f * gain_cur;
        gain_cur += gain_step;
    }
    vs->ph = ph; vs->mod_ph = mph;
    vs->dc_lx = fm_flush(dclx); vs->dc_ly = fm_flush(dcly);
    vs->dc_rx = fm_flush(dcrx); vs->dc_ry = fm_flush(dcry);
    vs->lp_l = fm_flush(lpl); vs->lp_r = fm_flush(lpr);
}

static void itm_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    float fl[CTL], fr[CTL];
    uint32_t i;
    if (!out || n == 0u || n > CTL) return;
    memset(fl, 0, n * sizeof(float));
    memset(fr, 0, n * sizeof(float));
    iter_mod_render_f32(t, v, fl, fr, n, m);
    for (i = 0u; i < n; i++)
        out[i] += clamp((int32_t)(0.5f * (fl[i] + fr[i]) * 32768.0f), -32767, 32767);
}

/* 24 ALL-CAPS English Factory Presets (alphabetical) */
static const preset_t ITM_PRESETS[ITM_N_PRESETS] = {
    { "BESSEL BRASS",    { 1, 74,  32, 12, 22, 34, 24, 62 }, {  8, 86,  92, 48 }, 22, 0, FX(2, 16, 18, 52), PAT(4) },
    { "BESSEL ORGAN",    { 1, 58,  16, 24, 18, 28,  8, 72 }, {  2, 82, 118, 38 }, 16, 0, FX(0, 18, 20, 56), PAT(3) },
    { "CHAOS CASCADE",   { 0, 112,110, 48, 76, 30, 48, 86 }, {  4, 88,  72, 62 }, 24, 0, FX(6, 18, 26, 68), PAT(12) },
    { "CLANGOROUS BELL", { 0, 96,  92, 62, 54, 22, 32, 92 }, {  0, 90,  22, 74 }, 22, 0, FX(2, 24, 34, 78), PAT(7) },
    { "DARK ITERATOR",   { 0, 68,  84, 18, 42, 64, 36, 64 }, { 14, 90,  96, 56 }, 18, 0, FX(4, 14, 16, 54), PAT(2) },
    { "DUAL HYB BASS",   { 3, 72,  48, 12, 28, 44, 42, 38 }, {  0, 74,  82, 30 }, 24, 1, FX(6,  6,  8, 24), PAT(2) },
    { "FIS GLASS",       { 0, 82,  64, 34, 38, 18, 14, 94 }, {  2, 88,  48, 72 }, 18, 0, FX(0, 26, 32, 78), PAT(7) },
    { "FIS MONOLITH",    { 0, 90,  78, 24, 62, 38, 28, 82 }, { 26, 94, 112, 74 }, 18, 0, FX(2, 22, 24, 72), PAT(5) },
    { "FRACTAL PLUCK",   { 0, 78,  98, 28, 48, 28, 22, 74 }, {  0, 66,  14, 34 }, 24, 0, FX(2, 16, 24, 52), PAT(6) },
    { "GLASS MOD-FM",    { 1, 98,  40, 42, 64, 16, 10, 96 }, {  0, 90,  34, 76 }, 18, 0, FX(0, 28, 36, 82), PAT(7) },
    { "HARMONIC REED",   { 1, 64,  24, 18, 36, 38, 18, 68 }, {  8, 86, 104, 46 }, 18, 0, FX(0, 14, 16, 48), PAT(6) },
    { "HYBRID CHOIR",    { 3, 56,  52, 26, 48, 42, 14, 90 }, { 34, 94, 116, 78 }, 16, 0, FX(0, 30, 28, 78), PAT(5) },
    { "HYBRID METAL",    { 3, 108, 88, 56, 74, 24, 44, 92 }, {  2, 86,  42, 68 }, 24, 0, FX(4, 22, 28, 72), PAT(12) },
    { "MODFM CELLO",     { 1, 52,  20, 10, 32, 46, 20, 76 }, { 28, 92, 112, 68 }, 16, 0, FX(0, 22, 18, 64), PAT(5) },
    { "MODFM LEAD",      { 1, 88,  30, 24, 44, 22, 34, 72 }, {  2, 82,  98, 44 }, 22, 1, FX(4, 18, 24, 46), PAT(4) },
    { "MODFM SUB",       { 1, 38,  10, 12, 16, 62, 28, 24 }, {  0, 76,  92, 32 }, 20, 1, FX(4,  4,  4, 20), PAT(2) },
    { "PACKET CLAV",     { 2, 74,  72, 36, 48, 24, 28, 68 }, {  0, 62,  16, 28 }, 22, 0, FX(2, 12, 16, 36), PAT(6) },
    { "PACKET DRIFT",    { 2, 62,  86, 22, 66, 36, 18, 94 }, { 32, 94, 114, 78 }, 16, 0, FX(0, 28, 30, 78), PAT(5) },
    { "PACKET FLUTE",    { 2, 44,  42, 14, 28, 48, 12, 78 }, { 14, 88, 102, 54 }, 16, 0, FX(0, 18, 22, 58), PAT(5) },
    { "PACKET PERC",     { 2, 104, 96, 52, 82, 26, 40, 84 }, {  0, 56,  10, 26 }, 24, 0, FX(4, 14, 22, 46), PAT(12) },
    { "QUARTIC SINE",    { 0, 104,116, 32, 68, 28, 36, 88 }, {  6, 90,  86, 62 }, 22, 0, FX(4, 20, 26, 66), PAT(4) },
    { "RESONANT FIS",    { 0, 72,  70, 16, 28, 34, 20, 78 }, { 18, 90, 106, 64 }, 18, 0, FX(0, 22, 22, 68), PAT(5) },
    { "SHIMMER WPPM",    { 2, 86,  64, 48, 58, 18, 16, 102},{ 12, 92,  88, 76 }, 18, 0, FX(0, 30, 34, 82), PAT(7) },
    { "TUBULAR ITER",    { 3, 94,  68, 46, 62, 26, 26, 88 }, {  0, 92,  24, 78 }, 20, 0, FX(0, 24, 34, 80), PAT(7) },
};

static const engine_t ENG_ITER_MOD = {
    .name       = "ITER-MOD",
    .page_title = { "ITERATION", "TONE" },
    .edit = {
        { "MODE",   F_ENUM, 0, 3, 0, N_ITM_MODE, 0 },
        { "INDEX",  F_PCT,  0, 127, 74, 0, 0 },
        { "ITERS",  F_PCT,  0, 127, 48, 0, 0 },
        { "RATIO",  F_PCT,  0, 127, 24, 0, 0 },
        { "ASYM",   F_PCT,  0, 127, 36, 0, 0 },
        { "DAMP",   F_PCT,  0, 127, 32, 0, 0 },
        { "DRIVE",  F_PCT,  0, 127, 22, 0, 0 },
        { "SPREAD", F_PCT,  0, 127, 78, 0, 0 },
    },
    .presets  = ITM_PRESETS,
    .npresets = NELEM(ITM_PRESETS),
    .knob     = { P_E1, P_E2, P_E3, P_E5 },
    .poly     = ITM_POLY,
    .mem      = (uint16_t)sizeof(itm_mem_t),
    .note_on  = itm_note_on,
    .render   = itm_render,
};

#endif /* UNLEASHED_ENG_ITER_MOD_C */
