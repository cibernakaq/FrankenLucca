/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Kerem Kilic (Ellic Studio), Optimist contributors */
/* PROPHET: Prophet-5 Rev 4 style dual-osc + Poly-Mod + Curtis 4-pole filter (Melodee via Optimist,
 * ported to Felucca Unleashed).
 * EDIT 1 (OSC): A, B, B FRQ, MIX   EDIT 2 (VCF): CUT, RES, PMOD, PW */
#include "p5_dsp.h"
#include "dsp_float.h"
#if !defined(__PI32V2__)
#include "p5_dsp.c"
#endif

#define P5_POLY 16u
#define P5_NOCUT INT32_MIN
static const char *const N_P5_A[] = {"SAW", "PULSE", "BOTH", "SAW.S", "PULS.S", "BOTH.S"};
static const char *const N_P5_B[] = {"SAW", "TRI", "PULSE", "S+T", "S+P", "T+P", "ALL"};
static const uint8_t P5_BWAVE[7] = {1, 2, 4, 3, 5, 6, 7};
static dsp_hiir_2x_t p5_hiir[NPART][NVOICE] __attribute__((section(".pool")));

static void prophet_note_on(track_t *t, voice_t *v)
{
    uint32_t ti = (uint32_t)(t - trk) % NPART;
    uint32_t vi = (uint32_t)(v - t->v) % NVOICE;
    if (!v->env && !v->env_out) {
        v->ph[0] = 0;
        v->ph[1] = 0x55555555u;
        v->s[0] = v->s[1] = v->s[2] = v->s[3] = v->s[4] = v->s[5] = 0;
        dsp_hiir_2x_init(&p5_hiir[ti][vi]);
    }
    v->s[6] = P5_NOCUT;
}

static FAST(prophet) void prophet_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    const int16_t *p = t->p;
    uint32_t ti = (uint32_t)(t - trk) % NPART;
    uint32_t vi = (uint32_t)(v - t->v) % NVOICE;
    uint32_t a = (uint32_t)clamp(p[P_E0], 0, 5), bw = P5_BWAVE[(uint32_t)clamp(p[P_E1], 0, 6)];
    int32_t mix = clamp(p[P_E3], -64, 63), pm = clamp(p[P_E6], -64, 63), res = clamp(p[P_E5], 0, 127);
    int32_t pw = 16384 - clamp(p[P_E7], 0, 127) * 116 - ((m->shape - (64 << 8)) >> 1);
    int32_t cut = (p[P_E4] << 8) + m->cutoff + ((v->pitch16 - 60 * 16) << 3), c0 = v->s[6] == P5_NOCUT ? cut : v->s[6];
    int32_t buf2x[2 * CTL];
    uint32_t i;
    p5_args_t g;
    if (n == 0 || n > CTL)
        return;
    pw = clamp(pw, 1024, 31744);
    g.inc_a = m->inc >> 1;
    g.inc_b = fine_inc(pitch_inc((uint32_t)clamp(m->pitch16 + clamp(p[P_E2], -24, 24) * 16, 0, 2047)), m->fine) >> 1;
    g.pw_a = g.pw_b = (uint32_t)pw << 17;
    g.mix = mix;
    g.pmod = pm;
    g.cut0 = c0;
    g.cut1 = cut;
    g.res = res;
    g.scale = 2 * VOICE_FS;
    g.amp0 = m->amp0;
    g.amp1 = m->amp1;
    g.saw_a = a % 3u != 1u, g.pulse_a = a % 3u != 0u, g.sync = a >= 3u;
    g.saw_b = bw & 1u, g.tri_b = (bw >> 1) & 1u, g.pulse_b = (bw >> 2) & 1u;
    for (i = 0; i < 2u * n; i++)
        buf2x[i] = 0;
    FAR(p5_render)(buf2x, 2u * n, v->ph, v->s, &g);
    {
        dsp_hiir_2x_t *hr = &p5_hiir[ti][vi];
        for (i = 0; i < n; i++) {
            float s0 = (float)buf2x[2u * i] * (1.0f / 65536.0f);
            float s1 = (float)buf2x[2u * i + 1u] * (1.0f / 65536.0f);
            out[i] += (int32_t)(dsp_hiir_2x_down(hr, s0, s1) * 65536.0f);
        }
    }
    v->s[6] = cut;
}

static const preset_t PROPHET_PRESETS[] = {
    /* {A, B, B FRQ, MIX, CUT, RES, PMOD, PW}, {A D S R}, fenv, mono */
    {"P5 INIT",       {0, 0,   0, -64, 127,  0,   0,  0}, { 0,  64, 127, 30},  0, 0, FX( 0,  0,  0,  0), PAT(4)},
    {"P5 BRASS",      {0, 0,   0,   0,  52, 20,   0,  0}, {14,  70,  96, 40}, 34, 0, FX( 0, 20,  4, 10), PAT(6)},
    {"P5 STRINGS",    {2, 4,   0, -10,  70, 10,   0, 60}, {64,  80, 110, 80}, 10, 0, FX( 0, 50,  4, 14), PAT(5)},
    {"P5 SYNC LEAD",  {3, 0,  12, -64,  90, 30,   0,  0}, { 0,  70, 110, 40}, 20, 1, FX(10,  0,  8, 10), PAT(4)},
    {"P5 PMOD BELL",  {0, 1,  19, -64, 100, 10,  40,  0}, { 0,  90,   0, 80},  0, 0, FX( 0, 10,  8, 16), PAT(7)},
    {"P5 BASS",       {2, 0, -12,   0,  30, 40,   0, 30}, { 0,  60,  60, 20}, 50, 1, FX(10,  0,  0,  6), PAT(2)},
    {"P5 PAD",        {0, 1,   7,   0,  60, 15,   0,  0}, {90, 100, 115, 95}, 20, 0, FX( 0, 50,  6, 18), PAT(5)},
    {"P5 CLAV",       {1, 2,   0,   0,  70, 30,   0, 90}, { 0,  50,   0, 30}, 40, 0, FX( 0, 10,  4,  8), PAT(6)},
    {"P5 GROWL",      {0, 0,   7, -40,  45, 70,  30,  0}, { 0,  70,  90, 30}, 30, 1, FX(20,  0,  4,  6), PAT(2)},
    {"P5 WAH SWEEP",  {2, 0,   0, -20,  30, 90, -40, 40}, {10,  80,  90, 50}, 40, 0, FX( 0, 20,  8, 12), PAT(4)},
    {"P5 SYNC SWEEP", {3, 1,   7, -64, 100, 20,  30,  0}, { 0,  90,  80, 50}, 10, 1, FX( 0,  0,  8, 10), PAT(4)},
    {"P5 HOLLOW",     {1, 1,  12,  10,  80, 20,   0, 20}, {20,  80, 100, 70}, 10, 0, FX( 0, 30,  6, 14), PAT(6)},
    {"OBERHEIM PROPHET",     {2, 2,   7,  16,  92, 34,  10, 38}, {28,  92, 116, 68}, 22, 0, FX( 0, 36,  8, 16), PAT(5)},
    {"PROPHET TIDES PAD",    {3, 2,  12,  24,  78, 42,  22, 46}, { 4,  80, 102, 52}, 30, 0, FX( 4, 24,  8, 14), PAT(3)},
};

static const engine_t ENG_PROPHET = {
    .name = "PROPHET",
    .page_title = {"OSC", "VCF"},
    .edit = {
        PN("A",     F_ENUM,   0,  5,   0, N_P5_A),
        PN("B",     F_ENUM,   0,  6,   0, N_P5_B),
        PU("B FRQ", F_SEMI, -24, 24,   0, 0),
        PU("MIX",   F_BIPCT,-64, 63,   0, 0),
        PU("CUT",   F_CUTOFF, 0, 127, 100, 0),
        PU("RES",   F_PCT,    0, 127,  0, 0),
        PU("PMOD",  F_BIPCT,-64, 63,   0, 0),
        PU("PW",    F_PCT,    0, 127,  0, 0),
    },
    .presets = PROPHET_PRESETS,
    .npresets = NELEM(PROPHET_PRESETS),
    .knob = {P_E4, P_E5, P_E6, P_E3},
    .poly = P5_POLY,
    .note_on = prophet_note_on,
    .render = prophet_render,
};
