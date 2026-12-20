/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 3dSam (Clipper), Optimist contributors */
/* TERRAIN: wave terrain synthesis (Clipper 1.1 via Optimist, ported to Felucca Unleashed).
 * EDIT 1 (ORBIT): TERR, RAD, X, Y   EDIT 2 (MOTION): ORB, DRIFT, CUT, RES */
#include "dsp_float.h"
#include "terrain_tables.h"

/* Wave 2 DSP: Bicubic Hermite4 2D terrain lookup + 2x OS SVF/ADAA2 + HIIR halfband decimation */
static dsp_hiir_2x_t ter_hiir[NPART][NVOICE] __attribute__((section(".pool")));
static fm_adaa2_t    ter_adaa[NPART][NVOICE] __attribute__((section(".pool")));

AINL int32_t ter_at(const int16_t *T, uint32_t x, uint32_t y)
{
    uint32_t x1 = x >> 27, y1 = y >> 27;
    uint32_t x0 = (x1 - 1u) & 31u, x2 = (x1 + 1u) & 31u, x3 = (x1 + 2u) & 31u;
    uint32_t y0 = ((y1 - 1u) & 31u) << 5, ym = y1 << 5, y2 = ((y1 + 1u) & 31u) << 5, y3 = ((y1 + 2u) & 31u) << 5;
    int32_t fx = (int32_t)((x >> 12) & 32767u), fy = (int32_t)((y >> 12) & 32767u);
    int32_t r0 = hermite4_q15(fx, T[y0 + x0], T[y0 + x1], T[y0 + x2], T[y0 + x3]);
    int32_t r1 = hermite4_q15(fx, T[ym + x0], T[ym + x1], T[ym + x2], T[ym + x3]);
    int32_t r2 = hermite4_q15(fx, T[y2 + x0], T[y2 + x1], T[y2 + x2], T[y2 + x3]);
    int32_t r3 = hermite4_q15(fx, T[y3 + x0], T[y3 + x1], T[y3 + x2], T[y3 + x3]);
    return hermite4_q15(fy, r0, r1, r2, r3);
}

static void terrain_note_on(track_t *t, voice_t *v)
{
    uint32_t ti = (uint32_t)(t - trk) % NPART;
    uint32_t vi = (uint32_t)(v - t->v) % NVOICE;
    if (!v->env && !v->env_out) {
        v->ph[0] = 0;
        v->ph[1] = (uint32_t)v->note * 0x9E3779B9u;
        v->s[0] = v->s[1] = v->s[2] = 0;
        v->s[3] = 1400;
        dsp_hiir_2x_init(&ter_hiir[ti][vi]);
        fm_adaa2_init(&ter_adaa[ti][vi]);
    }
}

static void terrain_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    const int16_t *p = t->p;
    uint32_t ti = (uint32_t)(t - trk) % NPART;
    uint32_t vi = (uint32_t)(v - t->v) % NVOICE;
    dsp_hiir_2x_t *hr = &ter_hiir[ti][vi];
    fm_adaa2_t *adaa = &ter_adaa[ti][vi];
    const int16_t *T = TERRAIN[(uint32_t)p[P_E0] % TER_COUNT];
    int32_t r = p[P_E1] * 129 + (m->shape - (64 << 8)), orb = p[P_E4], ry, a8 = 0;
    int32_t ic1 = v->s[0], ic2 = v->s[1], dc = v->s[2], over = m->pitch16 - 84 * 16;
    int32_t env_abs = v->s[3] > 350 ? v->s[3] : 1400;
    int32_t gain_q8 = clamp((5400 * 256) / env_abs, 128, 2200);
    int32_t abs_sum = 0;
    uint32_t i, ph = v->ph[0], inc = m->inc >> 1, cx = (uint32_t)p[P_E2] << 25, cy = (uint32_t)p[P_E3] << 25;
    tsvf_t flt;
    if (p[P_E5]) {
        uint32_t dinc = (uint32_t)p[P_E5] * (uint32_t)p[P_E5] * 6u + 2400u;
        v->ph[1] += dinc * n;
        cx += (uint32_t)(osc_sine(v->ph[1]) * 16384);
        cy += (uint32_t)(osc_sine(v->ph[1] + 0x40000000u) * 16384);
    }
    r = clamp(r, 0, 16383);
    if (over > 0) {
        uint32_t oc = (uint32_t)over / 192u, ro = oc >= 15u ? 0u : (uint32_t)r >> oc;
        r = (int32_t)(ro - ro * ((uint32_t)over % 192u) / 384u);
    }
    if (orb <= 64) {
        ry = r * orb >> 6;
    } else {
        ry = r;
        a8 = (orb - 64) * 4;
    }
    /* Exact half-angle tangent SVF coefficients for 2x OS */
    {
        int32_t cut = clamp((p[P_E6] << 8) + m->cutoff + ((v->pitch16 - 60 * 16) << 3), 0, 127 << 8);
        int32_t ci = cut >> 8;
        int32_t g1x = SVF_G[ci];
        if (ci < 127)
            g1x += ((SVF_G[ci + 1] - g1x) * (cut & 255)) >> 8;
        float gf = (float)g1x * (1.0f / 4096.0f);
        int32_t g = (int32_t)(4096.0f * (gf / (1.0f + fm_sqrtf(1.0f + gf * gf))) + 0.5f);
        int32_t k = 8192 - clamp(p[P_E7], 0, 127) * 7600 / 127;
        int32_t den = 4096 + ((g * (g + k)) >> 12);
        flt.a1 = (int32_t)((4096u << 13) / (uint32_t)(den > 0 ? den : 1));
        flt.a2 = (flt.a1 * g) >> 12;
        flt.a3 = (flt.a2 * g) >> 12;
    }
    for (i = 0; i < n; i++) {
        float os2x[2];
        uint32_t sub;
        for (sub = 0; sub < 2u; sub++, ph += inc) {
            int32_t sy = osc_sine(ph), y, x;
            if (a8)
                sy += ((osc_sine(ph << 1) - sy) * a8) >> 8;
            y = ter_at(T, cx + ((uint32_t)(osc_sine(ph + 0x40000000u) * r) << 1), cy + ((uint32_t)(sy * ry) << 1));
            dc += y - (dc >> 9);
            x = tsvf_lp(&flt, y - (dc >> 9), &ic1, &ic2);
            if (sub == 0u)
                abs_sum += (x < 0 ? -x : x);
            os2x[sub] = fm_tanh_adaa2((float)x * ((float)gain_q8 * (1.0f / (128.0f * 32768.0f))), adaa) * 0.88f;
        }
        {
            float yd = dsp_hiir_2x_down(hr, os2x[0], os2x[1]);
            int32_t x = clamp((int32_t)(yd * 32768.0f), -32767, 32767);
            int32_t amp = amp_at(m, i);
            if (v->stage != 3u && amp > 0 && amp < 32768)
                amp = clamp(amp + ((amp * (32768 - amp)) >> 14), 0, 32768);
            out[i] += VOICE_OUT(x, amp, 0);
        }
    }
    v->ph[0] = ph;
    v->s[0] = ic1;
    v->s[1] = ic2;
    v->s[2] = dc;
    if (n > 0u)
        v->s[3] = env_abs + (((abs_sum / (int32_t)n) - env_abs) >> 3);
}

static const preset_t TERRAIN_PRESETS[] = {
    /* {TERR, RAD, X, Y, ORB, DRIFT, CUT, RES}, {A D S R}, fenv, mono */
    {"TERRAIN",     {0,  50,  0,  0,  64,  20, 110,  0}, {60, 100, 120,  90},  0, 0, FX( 0, 20, 10, 60), PAT(5)},
    {"RIPPLE PAD",  {1,  70, 20, 40,  64,  30, 100, 10}, {80, 100, 120, 100},  0, 0, FX( 0, 30, 10, 70), PAT(5)},
    {"CRYSTAL",     {2,  60, 10, 30,  64,  10, 120,  0}, { 0,  80,  40,  70},  0, 0, FX( 0, 10, 20, 50), PAT(7)},
    {"BUMPY BASS",  {3,  70,  0,  0,  40,   0,  84, 20}, { 0,  70, 100,  30}, 10, 1, FX(10,  0,  0, 10), PAT(2)},
    {"SADDLE LEAD", {4,  70, 30, 20,  90,   0, 110, 10}, { 0,  80, 110,  40},  0, 1, FX( 0,  0, 20, 30), PAT(4)},
    {"FOLD DRONE",  {5,  90,  0, 64, 100,  60, 100, 20}, {24, 100, 125, 110},  0, 0, FX( 0, 20, 20, 80), PAT(5)},
    {"TWISTER",     {6,  80, 40, 10, 120,  40, 110, 10}, {20,  90, 110,  60},  0, 0, FX( 0, 10, 20, 50), PAT(4)},
    {"CHAOS FX",    {7, 110,  0,  0, 127, 100, 127, 30}, {40, 100, 110,  90},  0, 0, FX(10,  0, 30, 70), PAT(5)},
    {"ORBIT KEYS",  {2,  75, 20, 44,  50,  15, 104,  0}, { 0,  80,  70,  50},  0, 0, FX( 0, 20, 10, 40), PAT(6)},
    {"TERRA PLUCK", {1,  60, 40,  0,  80,   0, 115, 10}, { 0,  74,  20,  56},  0, 0, FX( 0,  0, 20, 40), PAT(3)},
#ifdef STALLION_BANK_TERRAIN
    STALLION_BANK_TERRAIN
#endif
};

static const engine_t ENG_TERRAIN = {
    .name = "TERRAIN",
    .page_title = {"ORBIT", "MOTION"},
    .edit = {
        PN("TERR",  F_ENUM,   0, TER_COUNT - 1,   0, N_TERRAIN),
        PU("RAD",   F_PCT,    0, 127,            50, 0),
        PU("X",     F_PCT,    0, 127,             0, 0),
        PU("Y",     F_PCT,    0, 127,             0, 0),
        PU("ORB",   F_PCT,    0, 127,            64, 0),
        PU("DRIFT", F_PCT,    0, 127,            20, 0),
        PU("CUT",   F_CUTOFF, 0, 127,           110, 0),
        PU("RES",   F_PCT,    0, 127,             0, 0),
    },
    .presets = TERRAIN_PRESETS,
    .npresets = NELEM(TERRAIN_PRESETS),
    .knob = {P_E1, P_E2, P_E3, P_E5},
    .keep = 0x03,
    .note_on = terrain_note_on,
    .render = terrain_render,
};
