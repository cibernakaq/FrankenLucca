/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Optimist contributors */
#include "dsp_float.h"

/* TONE: 4-operator FM with 8 Digitone-style dual-output X/Y crossfaded routings (T1..T8)
 * (via Optimist DIGITAL TONE, ported to Felucca Unleashed as a standalone engine).
 * Wave 2 DSP: 2x oversampled FM synthesis with HIIR elliptic halfband decimation and ADAA2 feedback limiting.
 * EDIT 1 (OPS): ALG, C, A, B   EDIT 2 (MOD): A LEV, B LEV, FDBK, MIX */
static const char *const N_TONE_ALG[] = {"T1", "T2", "T3", "T4", "T5", "T6", "T7", "T8"};
static const char *const N_TONE_RATIO[] = {".5", "1", "2", "3", "4", "5", "6", "7", "8", "9", "10", "11", "12", "14", "16"};
static const uint16_t TONE_RATIO_Q8[15] = {128, 256, 512, 768, 1024, 1280, 1536, 1792, 2048, 2304, 2560, 2816,
                                           3072, 3584, 4096};
static dsp_hiir_2x_t tone_hiir[NPART][NVOICE] __attribute__((section(".pool")));

AINL uint32_t tone_ratio_inc(uint32_t inc, uint32_t r)
{
    uint32_t lim = 0x3E000000u / r;
    return (inc >> 8) > lim ? 0x3E000000u : (inc >> 8) * r;
}
AINL uint32_t tone_mod(int32_t x, int32_t idx) { return (uint32_t)(x * idx) * 516u; }

static void tone_note_on(track_t *t, voice_t *v)
{
    uint32_t ti = (uint32_t)(t - trk) % NPART;
    uint32_t vi = (uint32_t)(v - t->v) % NVOICE;
    if (!v->env && !v->env_out) {
        v->ph[0] = v->ph[1] = v->ph[2] = 0;
        v->s[7] = 0;
        v->s[5] = v->s[6] = 0;
        dsp_hiir_2x_init(&tone_hiir[ti][vi]);
    }
}

static void tone_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    const int16_t *p = t->p;
    uint32_t ti = (uint32_t)(t - trk) % NPART;
    uint32_t vi = (uint32_t)(v - t->v) % NVOICE;
    dsp_hiir_2x_t *hr = &tone_hiir[ti][vi];
    uint32_t alg = (uint32_t)p[P_E0] & 7u, i;
    uint32_t inc2x = m->inc >> 1;
    uint32_t ic = tone_ratio_inc(inc2x, TONE_RATIO_Q8[(uint32_t)p[P_E1] % 15u]);
    uint32_t ia = tone_ratio_inc(inc2x, TONE_RATIO_Q8[(uint32_t)p[P_E2] % 15u]);
    uint32_t ib = tone_ratio_inc(inc2x, TONE_RATIO_Q8[(uint32_t)p[P_E3] % 15u]);
    int32_t mod = ((m->cutoff + m->shape - (64 << 8)) >> 8) + (v->vel - 96) / 4;
    uint32_t max_inc = ic > ia ? ic : ia;
    if (ib > max_inc) max_inc = ib;
    /* Band-limit FM modulation index cleanly above ~7.5 kHz to avoid Nyquist foldover without damping normal chords */
    int32_t nyq_scale_q8 = 256;
    if (max_inc > 0x14000000u) {
        uint32_t over = (max_inc - 0x14000000u) >> 20;
        nyq_scale_q8 = over >= 200u ? 56 : (int32_t)(256u - over);
    }
    int32_t la = (clamp(p[P_E4] + mod, 0, 127) * nyq_scale_q8) >> 8;
    int32_t lb = (clamp(((p[P_E5] * (m->envq15 >> 7)) >> 8) + mod, 0, 127) * nyq_scale_q8) >> 8;
    int32_t fb = (p[P_E6] * nyq_scale_q8) >> 8;
    int32_t mix = clamp(p[P_E7], -64, 63), gy = (mix + 64) * 256, gx = 32767 - gy;
    static int32_t tone_lb_prev[NPART][NVOICE];
    int32_t lb_cur_q8 = tone_lb_prev[ti][vi] << 8;
    int32_t lb_step_q8 = ((lb << 8) - lb_cur_q8) / (int32_t)(n ? n : 1u);
    tone_lb_prev[ti][vi] = lb;
    uint32_t pc = v->ph[0], pa = v->ph[1], p1 = v->ph[2], p2 = (uint32_t)v->s[7];
    int32_t fb1 = v->s[5], fb2 = v->s[6];
    for (i = 0; i < n; i++) {
        lb_cur_q8 += lb_step_q8;
        int32_t lb_i = clamp(lb_cur_q8 >> 8, 0, 127);
        float os2x[2];
        uint32_t sub;
        for (sub = 0; sub < 2u; sub++) {
            int32_t a, b1, b2, c, x, y, f = tone_mod((fb1 + fb2) >> 1, fb);
            switch (alg) {
            case 0:  a = sine_i(pa + f); fb2 = fb1; fb1 = a;
                     c = sine_i(pc + tone_mod(a, la)); b2 = sine_i(p2); b1 = sine_i(p1 + tone_mod(b2, lb_i));
                     x = c; y = b1; break;
            case 1:  b2 = sine_i(p2 + f); fb2 = fb1; fb1 = b2;
                     b1 = sine_i(p1 + tone_mod(b2, lb_i)); a = sine_i(pa + tone_mod(b1, lb_i));
                     c = sine_i(pc + tone_mod(a, la)); x = c; y = a; break;
            case 2:  b2 = sine_i(p2 + f); fb2 = fb1; fb1 = b2;
                     b1 = sine_i(p1 + tone_mod(b2, lb_i)); a = sine_i(pa);
                     c = sine_i(pc + tone_mod(a, la) + tone_mod(b1, lb_i)); x = c; y = b1; break;
            case 3:  a = sine_i(pa + f); fb2 = fb1; fb1 = a; b2 = sine_i(p2); b1 = sine_i(p1 + tone_mod(b2, lb_i));
                     c = sine_i(pc + tone_mod(a, la) + tone_mod(b1, lb_i)); x = c; y = b2; break;
            case 4:  b2 = sine_i(p2 + f); fb2 = fb1; fb1 = b2;
                     c = sine_i(pc + tone_mod(b2, la)); a = sine_i(pa + tone_mod(b2, lb_i)); b1 = sine_i(p1 + tone_mod(b2, lb_i));
                     x = c; y = (a + b1) >> 1; break;
            case 5:  a = sine_i(pa + f); fb2 = fb1; fb1 = a; c = sine_i(pc + tone_mod(a, la));
                     b1 = sine_i(p1); b2 = sine_i(p2); x = c; y = mulq15((b1 + b2) >> 1, lb_i << 8); break;
            case 6:  b2 = sine_i(p2 + f); fb2 = fb1; fb1 = b2; a = sine_i(pa);
                     b1 = sine_i(p1 + tone_mod(a, la));
                     c = sine_i(pc + tone_mod((b1 + b2) >> 1, lb)); x = c; y = b1; break;
            default: b2 = sine_i(p2 + f); fb2 = fb1; fb1 = b2; a = sine_i(pa); b1 = sine_i(p1); c = sine_i(pc);
                     x = (c + mulq15(a, la << 8)) >> 1; y = mulq15((b1 + b2) >> 1, lb << 8); break;
            }
            pc += ic;
            pa += ia;
            p1 += ib;
            p2 += ib;
            os2x[sub] = (float)(mulq15(x, gx) + mulq15(y, gy)) * (1.0f / 32768.0f);
        }
        {
            float yd = dsp_hiir_2x_down(hr, os2x[0], os2x[1]);
            int32_t yi = (int32_t)fm_clampf(yd * 32768.0f, -32767.0f, 32767.0f);
            out[i] += VOICE_OUT(yi, amp_at(m, i), 0);
        }
    }
    v->ph[0] = pc;
    v->ph[1] = pa;
    v->ph[2] = p1;
    v->s[7] = (int32_t)p2;
    v->s[5] = fb1;
    v->s[6] = fb2;
}

static const preset_t TONE_PRESETS[] = {
    /* {ALG (0..7 = T1..T8), C, A, B, A LEV, B LEV, FDBK, MIX}, {A D S R}, fenv, mono */
    {"TONE KEYS",  {0, 1, 1, 13, 40,  70,  0, -20}, { 0, 84,  36, 56}, 0, 0, FX( 0, 30, 14, 28), PAT(6)},
    {"TONE BELL",  {1, 1, 6,  9, 50,  90, 10,  20}, { 0, 92,   0, 74}, 0, 0, FX( 0, 10, 30, 50), PAT(7)},
    {"TONE BASS",  {3, 1, 1,  2, 70,  60, 30, -30}, { 0, 62,  70, 24}, 0, 1, FX(10,  0,  0,  8), PAT(2)},
    {"TONE PAD",   {5, 1, 2,  3, 30,  80,  0,  30}, {70, 96, 112, 90}, 0, 0, FX( 0, 50, 22, 64), PAT(5)},
    {"TONE ORGAN", {7, 1, 2,  4, 90,  80, 20,   0}, { 0, 64, 127, 20}, 0, 0, FX( 0, 30,  0, 30), PAT(6)},
    {"TONE GROWL", {2, 1, 2,  1, 80, 100, 60,  40}, { 0, 70,  90, 30}, 0, 1, FX(20,  0, 10, 15), PAT(1)},
    /* 6..19: Additive/FM Tone-Bar Keys, Bells, Organs, Pads & Basses */
    {"TONEBAR EPIANO", {5, 1, 2,  4, 52,  84, 10,  16}, { 0, 82,  48, 52}, 0, 0, FX( 0, 36, 16, 32), PAT(6)},
    {"FM MARIMBA",     {0, 1, 1,  2, 42,  52,  6, -12}, { 6, 72,  48, 42}, 0, 0, FX( 0, 18, 14, 24), PAT(3)},
    {"CRYSTAL CHIME",  {5, 1, 2,  3, 34,  48,  6,  14}, { 8, 90,  56, 76}, 0, 0, FX( 0, 28, 28, 56), PAT(7)},
    {"DRAWBAR JAZZ",   {7, 1, 0,  3, 86,  72,  8, -10}, { 0, 64, 127, 24}, 0, 0, FX( 4, 42,  6, 26), PAT(6)},
    {"FM PUNCH BASS",  {3, 1, 1,  2, 82,  88, 42, -24}, { 3, 54,  44, 20}, 0, 1, FX( 8,  0,  0,  8), PAT(2)},
    {"LATTICE PAD",    {4, 1, 2,  5, 38,  74, 16,  24}, {56, 94, 114, 86}, 0, 0, FX( 0, 52, 24, 62), PAT(5)},
    {"WOODEN CLAV",    {6, 1, 3,  2, 74,  92, 34,  12}, { 2, 52,  22, 24}, 0, 0, FX( 6, 18, 10, 16), PAT(6)},
    {"GOSPEL TONEBAR", {7, 0, 2,  6, 96,  84, 16,  10}, { 2, 64, 127, 28}, 0, 0, FX( 6, 48,  8, 38), PAT(6)},
    {"GLOCKEN BELL",   {5, 1, 2,  3, 32,  44,  4,  18}, { 8, 86,  52, 68}, 0, 0, FX( 0, 22, 26, 52), PAT(7)},
    {"DEEP SUB FM",    {3, 0, 1,  1, 68,  52, 22, -40}, { 2, 66,  92, 26}, 0, 1, FX( 6,  0,  0,  8), PAT(8)},
    {"BRASS STACK FM", {2, 1, 1,  2, 66,  96, 38,  -8}, {14, 78, 106, 44}, 0, 0, FX( 4, 30, 12, 26), PAT(6)},
    {"WARM CHOIR FM",  {5, 1, 3,  5, 36,  68, 12,  36}, {48, 92, 116, 82}, 0, 0, FX( 0, 48, 20, 56), PAT(5)},
    {"SLAP BASS FM",   {6, 1, 2,  4, 88, 104, 48, -14}, { 2, 48,  32, 18}, 0, 1, FX(10,  0,  0, 10), PAT(2)},
    {"GLASS HARP FM",  {5, 1, 1,  2, 44,  56,  4,  12}, {10, 84,  68, 60}, 0, 0, FX( 0, 32, 24, 48), PAT(7)},
};

static const engine_t ENG_TONE = {
    .name = "TONE",
    .page_title = {"OPS", "MOD"},
    .edit = {
        PN("ALG",   F_ENUM,   0,  7,  0, N_TONE_ALG),
        PN("C",     F_ENUM,   0, 14,  1, N_TONE_RATIO),
        PN("A",     F_ENUM,   0, 14,  1, N_TONE_RATIO),
        PN("B",     F_ENUM,   0, 14,  1, N_TONE_RATIO),
        PU("A LEV", F_PCT,    0, 127, 60, 0),
        PU("B LEV", F_PCT,    0, 127, 60, 0),
        PU("FDBK",  F_PCT,    0, 127,  0, 0),
        PU("MIX",   F_BIPCT,-64, 63,  0, 0),
    },
    .presets = TONE_PRESETS,
    .npresets = NELEM(TONE_PRESETS),
    .knob = {P_E4, P_E5, P_E6, P_E7},
    .keep = 0xE0,
    .note_on = tone_note_on,
    .render = tone_render,
};
