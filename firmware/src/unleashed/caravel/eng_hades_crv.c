/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 bonszaimusic (Caravel)
 * Ported to Felucca Unleashed (#42 HADES, 32 voices).
 *
 * Hades-inspired bass & dark-lead synthesizer:
 *   - Morphable Saw / Pulse main oscillator (or OFF for pure sub-bass)
 *   - Two exact phase-divider sub-oscillators (SUB1 -1 oct, SUB2 -2 oct)
 *   - 3-pole 18 dB/oct resonant low-pass filter (va_lp3)
 *   - 120 Hz bass-boost shelf (BODY) + post-filter soft drive (DRV) */
#ifndef UNLEASHED_CARAVEL_HADES_H
#define UNLEASHED_CARAVEL_HADES_H

static const char *const N_HADES_WAVE[] = {"OFF", "SAW", "PULSE"};
static adaa1_q15_t hades_adaa[NPART][NVOICE] __attribute__((section(".pool")));

static void hades_note_on(track_t *t, voice_t *v)
{
    uint32_t pi = (uint32_t)(t - trk) % NPART;
    uint32_t vi = (uint32_t)(v - t->v) % NVOICE;
    if (v->env_out)
        return;
    hades_adaa[pi][vi].x1 = 0;
    hades_adaa[pi][vi].F1 = 0;
    v->s[0] = v->s[1] = v->s[4] = v->s[5] = 0;
    v->s[2] = va_pair(t->p[P_E2] * 258, t->p[P_E3] * 258);
    v->s[3] = va_pair(t->p[P_E6] * 258, t->p[P_E5] * 258);
    v->s[6] = va_pair(clamp(t->p[P_E1] * 256, 8 * 256, 120 * 256), t->p[P_E7] * 258);
    v->s[7] = va_pair(t->p[P_E4] * 256, t->p[P_E0] * 16384);
}

static void hades_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    const int16_t *p = t->p;
    int32_t z[3], bass;
    int32_t a[8], b[8];
    va_lp3_t f;
    uint32_t phase, inc, reciprocal, j, i;
    adaa1_q15_t *ad = &hades_adaa[(uint32_t)(t - trk) % NPART][(uint32_t)(v - t->v) % NVOICE];

    if (!n)
        return;
    z[0] = v->s[0]; z[1] = v->s[1]; z[2] = v->s[4];
    bass = v->s[5];
    a[0] = va_lo(v->s[2]); a[1] = va_hi(v->s[2]);
    a[2] = va_lo(v->s[3]); a[3] = va_hi(v->s[3]);
    a[4] = va_lo(v->s[6]); a[5] = va_hi(v->s[6]);
    a[6] = va_lo(v->s[7]); a[7] = va_hi(v->s[7]);

    b[0] = p[P_E2] * 258;
    b[1] = p[P_E3] * 258;
    b[2] = p[P_E6] * 258;
    b[3] = p[P_E5] * 258;
    b[4] = clamp(p[P_E1] * 256 + m->shape - 64 * 256, 8 * 256, 120 * 256);
    b[5] = p[P_E7] * 258;
    b[6] = clamp(p[P_E4] * 256 + m->cutoff, 0, 127 * 256);
    b[7] = p[P_E0] * 16384;
    for (j = 0; j < 8u; j++)
        b[j] = va_slew(a[j], b[j]);

    va_lp3_coef(&f, (a[6] + b[6]) / 2, (a[3] + b[3]) / 2);
    phase = v->ph[0];
    inc = m->inc >> 2;
    reciprocal = 65536u / n;

    for (i = 0; i < n; i++) {
        int32_t wave = va_ramp(a[7], b[7], i, reciprocal), s = 0, low;
        uint32_t ph = phase << 2;
        if (wave) {
            int32_t saw = osc_saw(ph, inc << 2);
            if (wave <= 16384) {
                s = (saw * wave) >> 14;
            } else {
                uint32_t pw = (uint32_t)va_ramp(a[4], b[4], i, reciprocal) << 17;
                int32_t pulse = osc_pulse(ph, inc << 2, pw) * 2;
                s = saw + (((pulse - saw) * (wave - 16384)) >> 14);
            }
        }
        if (a[0] || b[0])
            s += mulq15(va_divider(phase, inc, 1), va_ramp(a[0], b[0], i, reciprocal));
        if (a[1] || b[1])
            s += mulq15(va_divider(phase, inc, 0), va_ramp(a[1], b[1], i, reciprocal));
        phase += inc;
        s = va_lp3(&f, s / 4, z);
        /* 120 Hz one-pole shelf: BODY adds up to 75% low-band weight */
        low = va_pole(s, 35, &bass);
        s += mulq15(low, (va_ramp(a[5], b[5], i, reciprocal) * 3) / 4);
        s = va_drive_adaa(s, va_ramp(a[2], b[2], i, reciprocal), ad);
        out[i] += voice_amp(soft_knee(s, 16000) * 2, m, i) * 2;
    }

    v->ph[0] = phase;
    v->s[0] = z[0]; v->s[1] = z[1]; v->s[4] = z[2]; v->s[5] = bass;
    v->s[2] = va_pair(b[0], b[1]);
    v->s[3] = va_pair(b[2], b[3]);
    v->s[6] = va_pair(b[4], b[5]);
    v->s[7] = va_pair(b[6], b[7]);
}

static const preset_t HADES_PRESETS[] = {
    {"DEEP SUB",  {1, 64,  88, 64, 44,  12,   8, 80}, {0, 70,  96, 34}, 18, 1, FX(0, 0, 0, 0), PAT(8)},
    {"DARK SAW",  {1, 64,  68, 28, 54,  30,  38, 64}, {0, 68,  64, 28}, 36, 1, FX(0, 0, 0, 0), PAT(2)},
    {"PULSE BASS", {2, 48,  76, 34, 48,  42,  28, 48}, {0, 62,  72, 24}, 32, 1, FX(0, 0, 0, 0), PAT(2)},
    {"SUB ONLY",  {0, 64, 100, 68, 72,   8,   0, 64}, {0, 74, 112, 38},  0, 1, FX(0, 0, 0, 0), PAT(8)},
    {"DRIVEN",    {1, 64,  90, 44, 70,  46, 100, 40}, {0, 58,  86, 24}, 22, 1, FX(0, 0, 0, 0), PAT(1)},
    {"RESONANT BASS", {1, 64,  54, 20, 42, 108,  22, 72}, {0, 74,  24, 32}, 52, 1, FX(0, 0, 0, 0), PAT(1)},
    {"DARK PLUCK",  {2, 32,  52, 18, 62,  58,  44, 24}, {0, 58,   0, 30}, 42, 0, FX(0, 0, 0, 0), PAT(3)},
    {"RAW LEAD",  {2, 80,  28,  0, 88,  58,  62,  0}, {2, 66, 104, 36}, 16, 1, FX(0, 0, 0, 0), PAT(4)},
    {"DIODE BASS DRIVE", {1, 64,  86, 48, 58,  46,  64, 68}, {0, 68,  88, 28}, 34, 1, FX(8, 12, 16, 20), PAT(1)},
    {"SUB BASS DRIVE",  {2, 48,  92, 64, 52,  52,  54, 76}, {0, 74,  96, 32}, 38, 1, FX(6, 16, 20, 24), PAT(2)},
};

static const engine_t ENG_HADES = {
    .name = "BASS-DRIVE",
    .page_title = {"OSC SUB", "FLT DRV"},
    .edit = {
        {"WAVE", F_ENUM,   0,   2,  1, N_HADES_WAVE, 0},
        {"PW",   F_PCT,    0, 127, 64, 0, 0},
        {"SUB1", F_PCT,    0, 127, 72, 0, 0},
        {"SUB2", F_PCT,    0, 127, 40, 0, 0},
        {"CUT",  F_CUTOFF, 0, 127, 64, 0, 0},
        {"RES",  F_PCT,    0, 127, 24, 0, 0},
        {"DRV",  F_PCT,    0, 127, 20, 0, 0},
        {"BODY", F_PCT,    0, 127, 48, 0, 0},
    },
    .presets = HADES_PRESETS,
    .npresets = NELEM(HADES_PRESETS),
    .knob = {P_E4, P_E5, P_E6, P_E7},
    .poly = NVOICE,
    .note_on = hades_note_on,
    .render = hades_render,
    .keep = 0xFF,
};

#endif /* UNLEASHED_CARAVEL_HADES_H */
