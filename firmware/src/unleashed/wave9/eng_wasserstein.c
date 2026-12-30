/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * #91 WASSERSTEIN (ENG_WASSERSTEIN, ENGI_WASSERSTEIN = 91u) — v5.30
 * Clean-room 64-Partial 1D Optimal Transport (Wasserstein-2 CDF Inverse Geodesic)
 * Spectral Morphing Synthesizer:
 *   - 64 complex-phasor harmonic/stretched partials vectorized with fl_simd.h (NEON/SSE2/scalar)
 *   - Exact 1D Wasserstein-2 transport: spectral energy peaks physically *glide* across frequency
 *     from archetype A to archetype B along CDF quantile geodesics (zero linear crossfade hollowness)
 *   - Live Sidechain spectral envelope tilt tracking (ul_sc_read_sample fallback safe)
 *   - Zero heap, zero libm/Android/Win headers, native stereo float32 via ENG_RENDER_F32. */
#ifndef UNLEASHED_ENG_WASSERSTEIN_C
#define UNLEASHED_ENG_WASSERSTEIN_C

#include "../ul_dsp_compat.h"
#include "../../fl_simd.h"

#include "../../fl_orig/kernels/wasserstein_kernel.h"

#ifndef ENGI_WASSERSTEIN
#define ENGI_WASSERSTEIN 91u
#endif

#define WST_POLY      8u
#define WST_PARTIALS  FL_WST_PARTIALS
#define WST_ARCH_N    FL_WST_ARCH_N
#define WST_N_PRESETS 26u

static const char *const N_WST_ARCH[] = {
    "WARM SAW", "REED ODD", "CHOIR AH", "GLASS BL", "CELLO BW", "BRASS FM", "FORM EE", "NOIS AIR", 0
};

typedef fl_wst_voice_t wst_voice_t;

typedef struct {
    wst_voice_t v[WST_POLY];
} wst_mem_t;

ENG_MEM_FITS("WASSERSTEIN", sizeof(wst_mem_t));
_Static_assert(sizeof(wst_mem_t) <= 34816u, "WASSERSTEIN state over ENG_MEM_PART");

static void wst_note_on(track_t *t, voice_t *v)
{
    uint32_t p = (uint32_t)(t - trk);
    uint32_t vi = (uint32_t)(v - t->v) % WST_POLY;
    int16_t params[8];
    uint32_t k;
    if (p >= NPART) return;
    wst_mem_t *mem = (wst_mem_t *)ENG_MEM(p);
    for (k = 0u; k < 8u; k++) params[k] = t->p[P_E0 + k];
    fl_wst_note_on(&mem->v[vi], params, (float)FS, v->note, v->vel,
                   0x57415353u ^ (p * 12289u) ^ (vi * 40503u) ^ ((uint32_t)v->note * 2654435761u));
}

static void wasserstein_render_f32(track_t *t, voice_t *v, float *out_l, float *out_r, uint32_t n, const vmod_t *m)
{
    uint32_t p = (uint32_t)(t - trk);
    uint32_t vi = (uint32_t)(v - t->v) % WST_POLY;
    if (p >= NPART || !out_l || !out_r || n == 0u || n > CTL) return;
    wst_mem_t *mem = (wst_mem_t *)ENG_MEM(p);
    fl_wst_voice_t *vs = &mem->v[vi];
    fl_orig_voice_in_t in;
    uint32_t k;
    memset(&in, 0, sizeof in);
    in.sample_rate = (float)FS;
    in.gate = (uint8_t)(v->gate ? 1u : 0u);
    for (k = 0u; k < 8u; k++) in.p[k] = t->p[P_E0 + k];
    float a0 = m ? ((float)m->amp0 * (1.0f / 32768.0f)) : 1.0f;
    float a1 = m ? ((float)m->amp1 * (1.0f / 32768.0f)) : a0;
    float pitch_mul = 1.0f;
    if (vs->f0 > 1.0f && m && m->inc > 0u) {
        float tgt_hz = (float)m->inc * ((float)FS / 4294967296.0f);
        pitch_mul = tgt_hz / vs->f0;
    }
    float cut_mod = m ? ((float)m->cutoff * (0.45f / (127.0f * 256.0f))) : 0.0f;
    float shp_mod = m ? ((float)(m->shape - (64 << 8)) * (0.55f / 16384.0f)) : 0.0f;
    float mw_mod  = (float)clamp(t->mw, 0, 127) * (0.65f / 127.0f);
    float at_mod  = (float)clamp(t->at, 0, 127) * (0.45f / 127.0f);
    fl_wst_render_f32(vs, &in, a0, a1, pitch_mul, cut_mod, shp_mod, mw_mod, at_mod, out_l, out_r, n);
}

static void wst_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    float fl[CTL], fr[CTL];
    uint32_t i;
    if (!out || n == 0u || n > CTL) return;
    memset(fl, 0, n * sizeof(float));
    memset(fr, 0, n * sizeof(float));
    wasserstein_render_f32(t, v, fl, fr, n, m);
    for (i = 0u; i < n; i++)
        out[i] += clamp((int32_t)(0.5f * (fl[i] + fr[i]) * 32768.0f), -32767, 32767);
}

/* 24 ALL-CAPS English Factory Presets (alphabetical) */
static const preset_t WST_PRESETS[WST_N_PRESETS] = {
    { "AIR CHOIR MORPH",  { 2, 7, 48,  4, 82, 64, 18, 92 }, { 38, 92, 112, 78 }, 16, 0, FX(0, 28, 28, 76), PAT(5) },
    { "BELL TO BRASS",    { 3, 5, 52, 26, 78, 62, 22, 86 }, {  4, 88,  72, 66 }, 18, 0, FX(0, 22, 26, 70), PAT(4) },
    { "BRASS TO AIR",     { 5, 7, 44,  6, 74, 58, 20, 88 }, { 14, 90, 108, 68 }, 20, 0, FX(2, 24, 24, 68), PAT(3) },
    { "CELLO FORMANT",    { 4, 2, 46,  4, 70, 60, 16, 78 }, { 28, 94, 114, 72 }, 14, 0, FX(0, 22, 20, 68), PAT(5) },
    { "CHOIR GEODESIC",   { 2, 6, 56,  2, 80, 64, 16, 94 }, { 42, 96, 118, 82 }, 14, 0, FX(0, 32, 26, 80), PAT(5) },
    { "CRYSTAL GLIDE",    { 3, 6, 62, 34, 92, 72, 26, 98 }, {  2, 86,  48, 74 }, 16, 0, FX(0, 28, 34, 82), PAT(7) },
    { "DARK TRANSPORT",   { 0, 4, 50,  8, 44, 52, 34, 72 }, { 24, 90, 104, 64 }, 18, 0, FX(0, 18, 18, 62), PAT(5) },
    { "EE TO AH DRIFT",   { 6, 2, 50,  4, 76, 64, 18, 88 }, { 32, 92, 114, 74 }, 14, 0, FX(0, 28, 24, 74), PAT(5) },
    { "GLASS HARMONICA",  { 3, 2, 36, 18, 84, 68, 24, 96 }, { 16, 94,  96, 80 }, 16, 0, FX(0, 30, 32, 84), PAT(7) },
    { "HOLLOW REED OT",   { 1, 6, 40,  4, 68, 56, 22, 76 }, { 10, 88,  98, 54 }, 18, 0, FX(0, 16, 20, 56), PAT(6) },
    { "LIQUID BRASS",     { 5, 4, 48,  6, 80, 66, 16, 84 }, { 12, 90, 104, 58 }, 20, 0, FX(2, 22, 22, 62), PAT(4) },
    { "METAL MASS SHIFT", { 3, 5, 68, 62, 88, 78, 30, 96 }, {  2, 84,  42, 70 }, 22, 0, FX(4, 24, 30, 76), PAT(12) },
    { "OBOE TO CHOIR",    { 1, 2, 54,  4, 74, 62, 20, 84 }, { 22, 92, 110, 68 }, 16, 0, FX(0, 24, 22, 72), PAT(5) },
    { "OPTIMAL BASS",     { 0, 1, 38,  0, 58, 48, 28, 38 }, {  0, 78,  84, 36 }, 24, 1, FX(6,  8,  6, 28), PAT(2) },
    { "PRISM TRANSPORT",  { 3, 7, 58, 22, 86, 74, 24, 104},{  8, 92,  82, 76 }, 16, 0, FX(0, 30, 34, 80), PAT(7) },
    { "REED TO GLASS",    { 1, 3, 60, 28, 78, 66, 24, 90 }, {  6, 88,  66, 68 }, 18, 0, FX(0, 24, 28, 72), PAT(6) },
    { "SAW TO CHOIR",     { 0, 2, 52,  4, 76, 60, 18, 88 }, { 26, 94, 112, 74 }, 16, 0, FX(0, 28, 24, 74), PAT(5) },
    { "SILK GEODESIC",    { 4, 7, 42,  6, 68, 60, 16, 92 }, { 34, 94, 116, 78 }, 14, 0, FX(0, 30, 24, 78), PAT(5) },
    { "SPECTRAL WIND",    { 7, 6, 46, 12, 78, 68, 22, 96 }, { 46, 96, 114, 84 }, 16, 0, FX(0, 34, 30, 82), PAT(5) },
    { "STRETCHED BELL",   { 3, 3, 24, 76, 84, 72, 32, 92 }, {  0, 88,  26, 78 }, 18, 0, FX(0, 26, 36, 84), PAT(7) },
    { "SUB CELLO SWEEP",  { 4, 0, 30,  2, 48, 52, 24, 62 }, { 18, 90, 108, 54 }, 20, 0, FX(2, 16, 14, 48), PAT(2) },
    { "VELVET FORMANT",   { 2, 4, 38,  4, 62, 58, 22, 86 }, { 30, 92, 112, 72 }, 14, 0, FX(0, 26, 22, 70), PAT(5) },
    { "VOCAL MONOLITH",   { 6, 5, 60,  8, 72, 64, 20, 90 }, { 24, 94, 116, 76 }, 16, 0, FX(0, 28, 28, 78), PAT(5) },
    { "WARP ORGAN OT",    { 1, 5, 34,  6, 76, 70, 14, 82 }, {  4, 86, 116, 42 }, 14, 0, FX(2, 22, 18, 58), PAT(3) },
    /* 24..25: v5.32 Xenharmonic Spectral Transport (+2) */
    { "SEPTIMAL MORPH",   { 2, 4, 48, 24, 78, 70, 18, 98 }, { 22, 94, 116, 78 }, 16, 0, FX(0, 30, 32, 80), PAT(5) },
    { "XEN SPECTRAL DRIFT",{ 3, 7, 56, 38, 84, 76, 20,108 }, { 34, 96, 118, 86 }, 16, 0, FX(0, 34, 38, 86), PAT(5) },
};

static const engine_t ENG_WASSERSTEIN = {
    .name       = "WASSERSTEIN",
    .page_title = { "TRANSPORT", "SPECTRUM" },
    .edit = {
        { "SPEC A", F_ENUM, 0, (int16_t)(WST_ARCH_N - 1u), 0, N_WST_ARCH, 0 },
        { "SPEC B", F_ENUM, 0, (int16_t)(WST_ARCH_N - 1u), 2, N_WST_ARCH, 0 },
        { "MORPH",  F_PCT,  0, 127, 50, 0, 0 },
        { "STRTCH", F_PCT,  0, 127,  4, 0, 0 },
        { "TILT",   F_PCT,  0, 127, 74, 0, 0 },
        { "WARP",   F_PCT,  0, 127, 64, 0, 0 },
        { "DAMP",   F_PCT,  0, 127, 20, 0, 0 },
        { "SPREAD", F_PCT,  0, 127, 86, 0, 0 },
    },
    .presets  = WST_PRESETS,
    .npresets = NELEM(WST_PRESETS),
    .knob     = { P_E2, P_E4, P_E3, P_E7 },
    .poly     = WST_POLY,
    .mem      = (uint16_t)sizeof(wst_mem_t),
    .note_on  = wst_note_on,
    .render   = wst_render,
};

#endif /* UNLEASHED_ENG_WASSERSTEIN_C */
