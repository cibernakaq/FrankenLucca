/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 bonszaimusic (Caravel)
 * Ported to Felucca Unleashed (#41 SEM, 32 voices).
 *
 * SEM-inspired virtual analogue:
 *   Two independently selected BLEP oscillators (SAW / PULSE / TRI / PWM),
 *   per-voice vintage calibration & slow drift (VINT), and a two-pole TPT
 *   state-variable filter with continuous STATE morph (LP -> Notch -> HP). */
#ifndef UNLEASHED_CARAVEL_SEM_H
#define UNLEASHED_CARAVEL_SEM_H

static const char *const N_SEM_WAVE[] = {"SAW", "PULSE", "TRI", "PWM"};

static int32_t sem_state(int32_t v)
{
    return v <= 64 ? v * 256 : 16384 + (v - 64) * 16384 / 63;
}

static void sem_note_on(track_t *t, voice_t *v)
{
    uint32_t lane = (uint32_t)(v - t->v), part = (uint32_t)(t - trk);
    uint32_t seed = 0x6D2B79F5u ^ ((part * NVOICE + lane + 1u) * 0x9E3779B9u);
    v->ph[1] = v->ph[0] + 0x40000000u;
    v->s[0] = v->s[1] = v->s[4] = 0;
    v->s[2] = (int32_t)(seed ^ (v->age * 0x85EBCA6Bu));
    if (!v->s[2])
        v->s[2] = 1;
    v->s[3] = 0;
    v->s[5] = (int32_t)(noise32(&v->s[2]) >> 16) - 32768;
    v->s[6] = sem_state(t->p[P_E6]);
    v->s[7] = (int32_t)(seed >> 24) - 128; /* fixed calibration of this voice slot */
}

static inline int32_t sem_osc(uint32_t wave, uint32_t ph, uint32_t inc, uint32_t pw)
{
    if (wave == 2u)
        return ul_osc_tri_blamp(ph, inc);
    if (wave == 1u || wave == 3u)
        return osc_pulse(ph, inc, wave == 3u ? pw : 0x80000000u);
    return osc_saw(ph, inc);
}

static uint32_t sem_tune(uint32_t inc, int32_t q20)
{
    return inc + (uint32_t)((int32_t)(inc >> 11) * q20 / 512);
}

static void sem_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    const int16_t *p = t->p;
    int32_t vint = p[P_E7], drift, fixed, cut, k;
    int32_t state0 = v->s[6], state1, delta;
    int32_t ic1 = v->s[0], ic2 = v->s[1];
    uint32_t ph0 = v->ph[0], ph1 = v->ph[1], i, ft = (uint32_t)p[P_FTYPE];
    uint32_t w0 = (uint32_t)p[P_E0], w1 = (uint32_t)p[P_E1];
    uint32_t pw = (uint32_t)clamp(m->shape, 8 * 256, 120 * 256) << 17;
    int32_t mix = p[P_E3] * 258, gain0 = 32767 - mix;
    uint32_t inc0, inc1;
    tsvf_t f;

    if (++v->s[3] >= 1024) {
        v->s[3] = 0;
        v->s[5] = (int32_t)(noise32(&v->s[2]) >> 16) - 32768;
    }
    v->s[4] += (v->s[5] - v->s[4]) / 256;
    drift = (v->s[4] * vint / 127) / 27;
    fixed = v->s[7] * vint * 10 / 127;
    inc0 = sem_tune(m->inc, fixed + drift);
    inc1 = sem_tune(cents_inc(m->pitch16, p[P_E2], m->fine), -fixed + drift / 2);
    cut = p[P_E4] * 256 + m->cutoff + (v->s[7] * vint / 64);
    k = 8192 - p[P_E5] * 6500 / 127; /* finite resonance: musical without runaway self-osc */
    tsvf_coef_k(&f, cut, k);

    state1 = state0 + clamp(sem_state(p[P_E6]) - state0, -768, 768);
    v->s[6] = state1;
    delta = (state1 - state0) / (int32_t)(n ? n : 1u);

    for (i = 0; i < n; i++) {
        int32_t a = sem_osc(w0, ph0, inc0, pw);
        int32_t b = sem_osc(w1, ph1, inc1, pw);
        int32_t in = (mulq15(a, gain0) + mulq15(b, mix)) >> 1;
        int32_t v3 = in - ic2;
        int32_t bp = (f.a1 * ic1 + f.a2 * v3) >> 13;
        int32_t lp = ic2 + ((f.a2 * ic1 + f.a3 * v3) >> 13);
        int32_t hp = in - ((k * bp) >> 12) - lp, s;
        ic1 = clamp(2 * bp - ic1, -150000, 150000);
        ic2 = clamp(2 * lp - ic2, -150000, 150000);
        ph0 += inc0;
        ph1 += inc1;
        if (ft == 1u) {
            s = bp;
        } else if (ft == 2u) {
            s = hp;
        } else {
            int32_t state = state0 + delta * (int32_t)(i + 1u);
            /* Q14: exact LP at 0, LP+HP notch at 64, exact HP at 127 */
            s = state <= 16384 ? lp + ((hp * state) >> 14)
                               : hp + ((lp * (32768 - state)) >> 14);
        }
        out[i] += voice_amp(soft_knee(s, 16000) * 2, m, i) * 2;
    }
    v->ph[0] = ph0;
    v->ph[1] = ph1;
    v->s[0] = ic1;
    v->s[1] = ic2;
}

static const preset_t SEM_PRESETS[] = {
    {"SEM BRASS", {0, 0,  8, 64, 48, 24,   0, 28}, {12, 76,  88, 48},  36, 0, FX(0, 12, 12, 28), PAT(6)},
    {"WARM PAD",  {0, 0, 14, 60, 64, 14,   0, 44}, {76, 90, 108, 94},  12, 0, FX(0, 38, 16, 56), PAT(5)},
    {"OB STRING", {3, 0, 10, 64, 82, 12,   0, 38}, {58, 88, 112, 84},   8, 0, FX(0, 44, 12, 46), PAT(5)},
    {"ROUND BASS", {1, 0,  3, 38, 38, 34,   0, 18}, { 0, 70,  58, 34},  42, 1, FX(0,  0,  0, 10), PAT(2)},
    {"NOTCH PAD", {0, 3, 12, 64, 70, 32,  64, 32}, {72, 90, 110, 96},  14, 0, FX(0, 32, 22, 54), PAT(5)},
    {"SEM LEAD",  {0, 1,  6, 58, 76, 38,   0, 24}, { 2, 72, 100, 44},  22, 1, FX(0, 10, 34, 24), PAT(4)},
    {"HIGH AIR",  {0, 0, 18, 64, 60, 20, 127, 48}, {82, 92, 112, 98}, -10, 0, FX(0, 36, 18, 64), PAT(5)},
    {"SOFT KEY",  {2, 0,  5, 34, 72, 16,   0, 16}, { 2, 76,  38, 62},  18, 0, FX(0, 14, 24, 26), PAT(6)},
    {"SEM K35 FILTER", {0, 0, 12, 58, 68, 32,  16, 36}, {16, 86, 114, 62},  24, 0, FX(0, 30, 22, 52), PAT(5)},
    {"SEM WAVESHAPER", {1, 0,  8, 52, 74, 40,   0, 28}, { 4, 78, 108, 48},  30, 0, FX(4, 24, 26, 46), PAT(3)},
    /* 10..25: SVF Notch / BP / LP Analog Brass, Basses, Pads, Plucks & Sweeps */
    {"OBERHEIM BRASS", {0, 1, 10, 62, 46, 28,   0, 34}, {14, 74,  96, 44},  42, 0, FX(0, 28,  8, 22), PAT(6)},
    {"NOTCH PHASER",   {0, 3, 14, 64, 58, 68,  64, 40}, {48, 90, 114, 84},  28, 0, FX(0, 46, 16, 48), PAT(5)},
    {"SEM SUB BASS",   {2, 1,  4, 44, 34, 38,   0, 16}, { 0, 62,  66, 24},  44, 1, FX(4,  0,  0,  8), PAT(2)},
    {"SEM ACID NOTCH", {0, 0,  6, 56, 40, 96,  42, 22}, { 0, 58,  34, 22},  54, 1, FX(8, 12, 10, 14), PAT(1)},
    {"BP RESO SWEEP",  {1, 3, 16, 60, 52, 84,  88, 36}, {22, 84, 102, 66},  36, 0, FX(0, 38, 20, 46), PAT(13)},
    {"SEM PLUCK 80S",  {0, 2,  7, 48, 42, 44,   0, 20}, { 0, 54,   8, 36},  48, 0, FX(0, 22, 18, 30), PAT(3)},
    {"VINTAGE PWM",    {3, 3, 12, 64, 66, 22,  12, 46}, {56, 92, 118, 86},  16, 0, FX(0, 48, 14, 44), PAT(5)},
    {"HP SHIMMER PAD", {0, 1, 18, 58, 48, 48, 112, 42}, {74, 94, 116, 92},  24, 0, FX(0, 52, 22, 58), PAT(5)},
    {"SEM SYNC LEAD",  {1, 0,  4, 72, 70, 54,   0, 20}, { 0, 70, 108, 34},  34, 1, FX(6, 24, 16, 26), PAT(4)},
    {"FOUR-VOICE STR", {0, 0, 15, 64, 78, 18,  20, 52}, {62, 90, 116, 88},  12, 0, FX(0, 56, 12, 48), PAT(5)},
    {"SEM FUNK BASS",  {1, 2,  5, 40, 36, 52,   0, 18}, { 0, 52,  32, 20},  50, 1, FX(6,  0,  4, 10), PAT(2)},
    {"SEM CLAV PLUCK", {3, 1,  6, 52, 46, 58,  28, 22}, { 0, 50,  12, 26},  46, 0, FX(4, 18, 12, 20), PAT(6)},
    {"NOTCH HORN",     {0, 0,  9, 64, 52, 46,  54, 30}, {18, 78, 100, 48},  34, 0, FX(0, 26, 12, 28), PAT(6)},
    {"DARK TRI BASS",  {2, 2,  3, 64, 42, 28,   0, 14}, { 0, 66,  86, 28},  32, 1, FX(4,  0,  0, 10), PAT(2)},
    {"SVF AIR FLUTE",  {2, 3,  8, 50, 62, 62,  76, 32}, {20, 82, 110, 56},  18, 1, FX(0, 32, 18, 42), PAT(6)},
    {"SEM BELL KEYS",  {1, 2, 11, 56, 58, 72,  48, 26}, { 0, 74,  24, 58},  32, 0, FX(0, 30, 22, 44), PAT(7)},
};

static const engine_t ENG_SEM = {
    .name = "SVF-ANALOG",
    .page_title = {"OSC", "SEM FLT"},
    .edit = {
        {"OSC1",  F_ENUM,   0,   3,  0, N_SEM_WAVE, 0},
        {"OSC2",  F_ENUM,   0,   3,  0, N_SEM_WAVE, 0},
        {"DTN",   F_INT,    0,  50,  8, 0, "ct"},
        {"MIX",   F_PCT,    0, 127, 64, 0, 0},
        {"CUT",   F_CUTOFF, 0, 127, 80, 0, 0},
        {"RES",   F_PCT,    0, 127, 24, 0, 0},
        {"STATE", F_PCT,    0, 127,  0, 0, 0},
        {"VINT",  F_PCT,    0, 127, 24, 0, 0},
    },
    .presets = SEM_PRESETS,
    .npresets = NELEM(SEM_PRESETS),
    .knob = {P_E4, P_E5, P_E6, P_E7},
    .poly = NVOICE,
    .note_on = sem_note_on,
    .render = sem_render,
    .keep = 0xF3,
};

#endif /* UNLEASHED_CARAVEL_SEM_H */
