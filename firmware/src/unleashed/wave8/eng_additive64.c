/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * #90 ADDITIVE-64 (ENG_ADDITIVE64, ENGI_ADDITIVE64 = 90u) — thin Felucca adapter
 * delegating pure C11 64-partial / 512-partial SIMD synthesis to
 * firmware/src/fl_orig/kernels/additive64_kernel.h and add512_neon_kernel.h. */
#ifndef UNLEASHED_ENG_ADDITIVE64_C
#define UNLEASHED_ENG_ADDITIVE64_C

#include "../ul_dsp_compat.h"
#include "../../fl_simd.h"
#include "../../fl_orig/kernels/additive64_kernel.h"
#include "ul_add512_neon.h"

#ifndef ENGI_ADDITIVE64
#define ENGI_ADDITIVE64 90u
#endif

#define ADD64_POLY       8u
#define ADD64_PARTIALS   FL_ADD64_PARTIALS
#define ADD64_VEC        (ADD64_PARTIALS / 4u)
#define ADD64_N_PRESETS  31u

static const char *const N_ADD64_SHAPE[] = {
    "SAW", "SQR", "ORG", "BELL", "VOX", "PRSM", "METL", "CHIM", 0
};

typedef fl_add64_voice_t add64_voice_t;

typedef struct {
    add64_voice_t v[ADD64_POLY];
} add64_mem_t;

ENG_MEM_FITS("ADDITIVE-64", sizeof(add64_mem_t));
_Static_assert(sizeof(add64_mem_t) <= 34816u, "ADDITIVE-64 state over ENG_MEM_PART");

static uint8_t ul_add64_sethares[NTRK];

static inline void ul_add64_set_sethares(uint32_t ti, uint8_t on)
{
    ul_add64_sethares[ti % NTRK] = on ? 1u : 0u;
}

static void add64_apply_preset(uint32_t ti, uint32_t pi)
{
    ti %= NTRK;
    ul_add64_sethares[ti] = (pi >= 24u && pi < ADD64_N_PRESETS) ? 1u : 0u;
}

static inline float add64_period_exp(uint32_t ti, uint8_t seth_on)
{
#ifdef UNLEASHED_TS_SCALES_H
    return seth_on ? (ul_micro_period_cents(ti) * (1.0f / 1200.0f)) : 1.0f;
#else
    (void)ti; (void)seth_on;
    return 1.0f;
#endif
}

static inline void add64_pack_p(const track_t *t, int16_t pp[8])
{
    for (int k = 0; k < 8; k++) pp[k] = t->p[P_E0 + k];
}

static void add64_build_partials(add64_voice_t *vs, const track_t *t, float f0)
{
    uint32_t ti = (uint32_t)(t - trk) % NTRK;
    int16_t pp[8];
    add64_pack_p(t, pp);
    uint8_t seth_on = ul_add64_sethares[ti];
    fl_add64_build_partials(vs, pp, (float)FS, f0, seth_on, add64_period_exp(ti, seth_on));
}

static void add64_note_on(track_t *t, voice_t *v)
{
    uint32_t p = (uint32_t)(t - trk);
    uint32_t vi = (uint32_t)(v - t->v) % ADD64_POLY;
    if (p >= NPART) return;
    add64_mem_t *mem = (add64_mem_t *)ENG_MEM(p);
    add64_voice_t *vs = &mem->v[vi];
    int16_t pp[8];
    add64_pack_p(t, pp);
    uint8_t seth = ul_add64_sethares[p % NTRK];
    float pexp = add64_period_exp(p % NTRK, seth);
    fl_add64_note_on(vs, pp, (float)FS, (uint8_t)v->note, (uint8_t)(v->vel ? v->vel : 100u), seth, pexp);

    if (ul_add64_density[p % NTRK] > 0u) {
        uint32_t slot512 = (p % NTRK) * 4u + (vi & 3u);
        uint32_t np = (ul_add64_density[p % NTRK] >= 2u) ? 512u : 256u;
        uint32_t sh = (uint32_t)clamp(t->p[P_E0], 0, 7);
        float tilt01 = (float)clamp(t->p[P_E1], 0, 127) * (1.0f / 127.0f);
        float odd01  = (float)clamp(t->p[P_E2], 0, 127) * (1.0f / 127.0f);
        float st01   = (float)clamp(t->p[P_E3], 0, 127) * (1.0f / 127.0f);
        float comb01 = (float)clamp(t->p[P_E4], 0, 127) * (1.0f / 127.0f);
        float warp01 = (float)clamp(t->p[P_E5], 0, 127) * (1.0f / 127.0f);
        float dec01  = (float)clamp(t->p[P_E6], 0, 127) * (1.0f / 127.0f);
        ul_add512_build_full(slot512, vs->f0, (float)FS, np, sh, tilt01, odd01, st01, comb01, warp01, dec01, seth, pexp, 1);
    }
}

static void additive64_render_f32(track_t *t, voice_t *v, float *out_l, float *out_r, uint32_t n, const vmod_t *m)
{
    uint32_t p = (uint32_t)(t - trk);
    uint32_t vi = (uint32_t)(v - t->v) % ADD64_POLY;
    if (p >= NPART || !out_l || !out_r || n == 0u || n > CTL) return;

    add64_mem_t *mem = (add64_mem_t *)ENG_MEM(p);
    add64_voice_t *vs = &mem->v[vi];
    if (!vs->active) return;

    float spread = (float)clamp(t->p[P_E7], 0, 127) * (1.0f / 127.0f);
    float a0 = m ? ((float)m->amp0 * (1.0f / 32768.0f)) : 1.0f;
    float a1 = m ? ((float)m->amp1 * (1.0f / 32768.0f)) : a0;
    if (a0 <= 1e-6f && a1 <= 1e-6f && !v->gate) return;

    float pitch_mul = 1.0f;
    if (vs->f0 > 1.0f && m && m->inc > 0u) {
        float tgt_hz = (float)m->inc * ((float)FS / 4294967296.0f);
        pitch_mul = flm_clampf(tgt_hz / vs->f0, 0.25f, 4.0f);
    }

    int16_t pp[8];
    add64_pack_p(t, pp);
    uint8_t seth = ul_add64_sethares[p % NTRK];
    float pexp = add64_period_exp(p % NTRK, seth);
    uint32_t scale_tag = (uint32_t)ts_cfg.trk[p % NTRK].micro_scl;
    uint32_t phash = fl_add64_param_hash(pp, seth, scale_tag);

    if (ul_add64_density[p % NTRK] > 0u) {
        uint32_t slot512 = (p % NTRK) * 4u + (vi & 3u);
        if (ul_add512_pool[slot512].active) {
            if (phash != vs->param_hash && vs->f0 > 1.0f) {
                uint32_t np = (ul_add64_density[p % NTRK] >= 2u) ? 512u : 256u;
                uint32_t sh = (uint32_t)clamp(t->p[P_E0], 0, 7);
                float tilt01 = (float)clamp(t->p[P_E1], 0, 127) * (1.0f / 127.0f);
                float odd01  = (float)clamp(t->p[P_E2], 0, 127) * (1.0f / 127.0f);
                float st01   = (float)clamp(t->p[P_E3], 0, 127) * (1.0f / 127.0f);
                float comb01 = (float)clamp(t->p[P_E4], 0, 127) * (1.0f / 127.0f);
                float warp01 = (float)clamp(t->p[P_E5], 0, 127) * (1.0f / 127.0f);
                float dec01  = (float)clamp(t->p[P_E6], 0, 127) * (1.0f / 127.0f);
                ul_add512_build_full(slot512, vs->f0, (float)FS, np, sh, tilt01, odd01, st01, comb01, warp01, dec01, seth, pexp, 0);
                vs->param_hash = phash;
            }
            float bl[CTL], br[CTL];
            float da = (a1 - a0) / (float)n;
            float gain_cur = a0 * vs->vel_g;
            float gain_step = da * vs->vel_g;
            float dclx = vs->dc_lx, dcly = vs->dc_ly, dcrx = vs->dc_rx, dcry = vs->dc_ry;
            memset(bl, 0, n * sizeof(float));
            memset(br, 0, n * sizeof(float));
            ul_add512_render_block_spread_mod(slot512, bl, br, n, spread, pitch_mul);
            for (uint32_t i = 0u; i < n; i++) {
                float sl = flm_tanhf(bl[i] * 1.25f) * 0.85f;
                float sr = flm_tanhf(br[i] * 1.25f) * 0.85f;
                float yl = sl - dclx + 0.996f * dcly; dclx = sl; dcly = yl;
                float yr = sr - dcrx + 0.996f * dcry; dcrx = sr; dcry = yr;
                out_l[i] += yl * gain_cur;
                out_r[i] += yr * gain_cur;
                gain_cur += gain_step;
            }
            vs->dc_lx = flm_flush(dclx);
            vs->dc_ly = flm_flush(dcly);
            vs->dc_rx = flm_flush(dcrx);
            vs->dc_ry = flm_flush(dcry);
            return;
        }
    }

    fl_orig_voice_in_t in;
    memset(&in, 0, sizeof(in));
    in.sample_rate = (float)FS;
    in.gate = (uint8_t)(v->gate ? 1u : 0u);
    for (int k = 0; k < 8; k++) in.p[k] = pp[k];
    fl_add64_render_f32(vs, &in, a0, a1, pitch_mul, seth, pexp, scale_tag, out_l, out_r, n);
}

static void add64_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    float fl[CTL], fr[CTL];
    uint32_t i;
    if (!out || n == 0u || n > CTL) return;
    memset(fl, 0, n * sizeof(float));
    memset(fr, 0, n * sizeof(float));
    additive64_render_f32(t, v, fl, fr, n, m);
    for (i = 0u; i < n; i++) {
        float mf = 0.5f * (fl[i] + fr[i]) * 32768.0f;
        out[i] += clamp((int32_t)mf, -32767, 32767);
    }
}

static const preset_t ADD64_PRESETS[ADD64_N_PRESETS] = {
    { "HARMONIC GRAND",   { 0, 74, 52, 12,  0, 64, 52, 48 }, {  2, 86,  64, 56 }, 18, 0, FX(0, 16, 22, 54), PAT(3) },
    { "GLASS PRISM 64",   { 5, 96, 60, 28, 36, 72, 44, 92 }, {  4, 90,  48, 72 }, 16, 0, FX(0, 28, 34, 78), PAT(7) },
    { "CHURCH ORGAN 64",  { 2, 70, 50,  0,  0, 64,  6, 64 }, {  8, 84, 124, 42 }, 12, 0, FX(0, 32, 20, 82), PAT(5) },
    { "CYBER CHIME",      { 7,104, 72, 42, 22, 78, 38, 96 }, {  0, 88,  24, 76 }, 18, 0, FX(0, 26, 36, 78), PAT(7) },
    { "SPECTRAL CHOIR",   { 4, 82, 48,  6, 18, 64, 14, 86 }, { 34, 96, 118, 82 }, 16, 0, FX(0, 38, 30, 84), PAT(5) },
    { "SILK STRINGS",     { 0, 66, 46,  4,  0, 68, 12, 98 }, { 42, 96, 120, 84 }, 14, 0, FX(0, 42, 28, 80), PAT(5) },
    { "CRYSTAL BELL",     { 3, 98, 66, 54, 12, 74, 46, 88 }, {  0, 92,  20, 80 }, 16, 0, FX(0, 28, 38, 82), PAT(7) },
    { "METALLIC GONG",    { 6, 88, 58, 78, 42, 86, 62, 94 }, {  2, 98,  18, 92 }, 18, 0, FX(2, 24, 34, 88), PAT(5) },
    { "WARM SAW STACK",   { 0, 68, 50,  8,  0, 64, 24, 78 }, {  8, 88, 112, 48 }, 20, 0, FX(2, 30, 22, 56), PAT(4) },
    { "HOLLOW SQUARE",    { 1, 72, 16,  0,  0, 64, 26, 62 }, {  4, 84, 108, 42 }, 22, 0, FX(0, 24, 24, 52), PAT(4) },
    { "SOLAR PAD 64",     { 5, 84, 54, 16, 48, 70, 16,104 }, { 44, 98, 122, 88 }, 16, 0, FX(0, 40, 36, 88), PAT(5) },
    { "ICE SHIMMER",      { 7,112, 78, 36, 28, 66, 30,112 }, { 16, 94,  92, 86 }, 14, 0, FX(0, 36, 40, 90), PAT(7) },
    { "SUB HARMONIC BASS",{ 0, 48, 38,  0,  0, 64, 44, 24 }, {  0, 76, 104, 28 }, 28, 1, FX(6, 10,  0, 20), PAT(2) },
    { "PLUCKED HARP 64",  { 0, 88, 60, 10, 16, 64, 68, 74 }, {  0, 82,  26, 58 }, 20, 0, FX(0, 20, 32, 68), PAT(3) },
    { "FORMANT VOWEL",    { 4, 86, 52,  2, 24, 60, 20, 68 }, { 14, 88, 114, 54 }, 22, 0, FX(0, 26, 26, 64), PAT(4) },
    { "BRONZE CARILLON",  { 3, 94, 44, 62, 18, 76, 54, 84 }, {  0, 94,  18, 86 }, 18, 0, FX(0, 24, 34, 84), PAT(7) },
    { "QUANTUM DRONE",    { 6, 78, 64, 46, 64, 82,  8,108 }, { 48, 98, 124, 92 }, 14, 0, FX(0, 38, 42, 90), PAT(5) },
    { "ELECTRIC HARPSI",  { 1, 92, 68, 14, 32, 64, 58, 56 }, {  0, 80,  34, 42 }, 22, 0, FX(0, 18, 22, 48), PAT(6) },
    { "CELLO BOW 64",     { 0, 60, 42,  6, 10, 64, 18, 58 }, { 32, 92, 118, 66 }, 18, 0, FX(0, 24, 22, 68), PAT(5) },
    { "NEBULA SWEEP",     { 5, 90, 56, 22, 74, 74, 22,110 }, { 28, 94, 114, 80 }, 18, 0, FX(0, 36, 38, 84), PAT(5) },
    { "STRETCH MARIMBA",  { 7, 82, 28, 38,  8, 64, 54, 52 }, {  0, 78,  42, 40 }, 22, 0, FX(0, 16, 24, 48), PAT(6) },
    { "COMB RESO LEAD",   { 0, 94, 58,  8, 86, 64, 32, 62 }, {  2, 84, 110, 38 }, 24, 1, FX(4, 22, 28, 50), PAT(4) },
    { "PURE SINE ORGAN",  { 2, 56, 34,  0,  0, 64,  4, 44 }, {  6, 82, 122, 36 }, 10, 0, FX(0, 22, 16, 60), PAT(5) },
    { "COSMIC CATHEDRAL", { 3, 90, 52, 28, 52, 72, 16,118 }, { 42, 98, 124, 92 }, 16, 0, FX(0, 44, 44, 94), PAT(5) },
    { "BOHLEN TRITAVE",   { 1, 78, 10,  4, 18, 64, 22, 84 }, {  6, 88, 112, 54 }, 16, 0, FX(0, 26, 30, 74), PAT(5) },
    { "SETHARES GLASS",   { 5, 98, 58, 18, 32, 70, 38,104 }, {  8, 92,  76, 78 }, 16, 0, FX(0, 32, 36, 82), PAT(7) },
    { "JI PURE ORGAN",    { 2, 66, 46,  0,  0, 64,  4, 62 }, {  6, 84, 124, 40 }, 12, 0, FX(0, 24, 18, 64), PAT(5) },
    { "CARLOS ALPHA BELL",{ 3,102, 64, 34, 24, 72, 46, 98 }, {  0, 92,  26, 82 }, 16, 0, FX(0, 30, 38, 84), PAT(7) },
    { "CARILLON MINOR 3RD",{ 3, 96, 54,116, 14, 64, 58, 92 }, {  0, 96,  22, 88 }, 16, 0, FX(0, 28, 36, 86), PAT(7) },
    { "GAMELAN OMBAK 64",  { 7, 90, 62,108, 22, 66, 48,108 }, {  0, 94,  34, 82 }, 16, 0, FX(0, 32, 34, 82), PAT(7) },
    { "BESSEL MEMBRANE 64",{ 6, 84, 56,112, 18, 62, 66, 86 }, {  0, 92,  20, 74 }, 18, 0, FX(2, 20, 26, 72), PAT(12) },
};

static const engine_t ENG_ADDITIVE64 = {
    .name       = "ADDITIVE-64",
    .page_title = { "ADDITIVE-64", "SPECTRUM" },
    .edit = {
        { "SHAPE",   F_ENUM, 0,   7,  0, N_ADD64_SHAPE, 0 },
        { "TILT",    F_PCT,  0, 127, 74, 0,             0 },
        { "ODD/EVN", F_PCT,  0, 127, 52, 0,             0 },
        { "STRETCH", F_PCT,  0, 127, 12, 0,             0 },
        { "COMB",    F_PCT,  0, 127,  0, 0,             0 },
        { "WARP",    F_PCT,  0, 127, 64, 0,             0 },
        { "DECAY",   F_PCT,  0, 127, 52, 0,             0 },
        { "SPREAD",  F_PCT,  0, 127, 48, 0,             0 },
    },
    .presets  = ADD64_PRESETS,
    .npresets = NELEM(ADD64_PRESETS),
    .knob     = { P_E1, P_E3, P_E4, P_E7 },
    .poly     = ADD64_POLY,
    .mem      = (uint16_t)sizeof(add64_mem_t),
    .keep     = 0u,
    .note_on  = add64_note_on,
    .render   = add64_render,
};

#endif /* UNLEASHED_ENG_ADDITIVE64_C */
