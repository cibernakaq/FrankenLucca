/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 zvenson (OberVave), 3dSam (Clipper), Eberon Limited (John Gorman / Stallion)
 * Ported to Felucca Unleashed (#44 RODEO, 32 voices).
 *
 * Oberheim OB-Xa / OB-8 inspired 2-VCO polyphonic voice:
 *   - 2 oscillators (OFF/SAW/PLS/BOTH, plus NOISE & Hard Sync SYSAW/SYPLS/SYBTH on OSC 2)
 *   - Bipolar DTUNE (right) / Linear Audio-Rate X-MOD (left) with dynamic EDIT label
 *   - 6-mode Simper SVF (LP12, HP12, BP12, NOTCH, LP24 4-pole ladder feedback, MORPH)
 *     with genuine self-oscillation at RES 124..127 bounded by soft saturation. */
#ifndef UNLEASHED_STALLION_RODEO_C
#define UNLEASHED_STALLION_RODEO_C

#include "../dsp_float.h"

enum { OW_OFF, OW_SAW, OW_PLS, OW_BOTH, OW_NOISE, OW_SYSAW, OW_SYPLS, OW_SYBTH };
enum { OM_LP12, OM_HP12, OM_BP12, OM_NOTCH, OM_LP24, OM_MORPH };

static dsp_hiir_2x_t rod_hiir[NPART][NVOICE] __attribute__((section(".pool")));
static fm_adaa2_t    rod_adaa[NPART][NVOICE] __attribute__((section(".pool")));

static const char *const N_OW1[] = {"OFF", "SAW", "PLS", "BOTH"};
static const char *const N_OW2[] = {"OFF", "SAW", "PLS", "BOTH", "NOISE", "SYSAW", "SYPLS", "SYBTH"};
static const char *const N_OM[] = {"LP12", "HP12", "BP12", "NOTCH", "LP24", "MORPH"};

static const param_desc_t ROD_DTUNE = {"DTUNE", F_INT, -64, 63, 19, 0, 0};
static const param_desc_t ROD_XMOD = {"XMOD", F_INT, -64, 63, 19, 0, 0};

static const param_desc_t *rodeo_desc(const track_t *t, uint32_t k)
{
    return k == 3u ? (t->p[P_E3] < 0 ? &ROD_XMOD : &ROD_DTUNE) : 0;
}

static void rodeo_note_on(track_t *t, voice_t *v)
{
    uint32_t ti = (uint32_t)(t - trk) % NPART;
    uint32_t vi = (uint32_t)(v - t->v) % NVOICE;
    if (v->env < (1 << 17)) {
        v->s[0] = v->s[1] = v->s[2] = v->s[3] = v->s[4] = v->s[5] = v->s[6] = 0;
        if (!v->ph[2]) {
            v->ph[2] = 0x12345678u * (v->note + 1u) + 0x9E3779B9u;
            v->ph[0] = noise32((int32_t *)&v->ph[2]);
            v->ph[1] = noise32((int32_t *)&v->ph[2]);
        }
        v->ph[1] = v->ph[0] + 0x40000000u;
        dsp_hiir_2x_init(&rod_hiir[ti][vi]);
        fm_adaa2_init(&rod_adaa[ti][vi]);
    }
}

static inline int32_t rod_naive(uint32_t ph, uint32_t pw, uint32_t w)
{
    int32_t x = 0;
    if (w & 1u)
        x = (int32_t)(ph >> 16) - 32768;
    if (w & 2u)
        x += (int32_t)(ph >> 16) - (int32_t)((ph + pw) >> 16);
    return x;
}

static inline void rod_event(int32_t *prev, int32_t *cur, int32_t h, int32_t t)
{
    int32_t u = 32767 - t, h16 = h >> 4;
    *prev += (h16 * ((t * t) >> 15)) >> 12;
    *cur -= (h16 * ((u * u) >> 15)) >> 12;
}

static inline int32_t rod_step(uint32_t *php, int32_t *pv, uint32_t inc, uint32_t d, uint32_t pw,
                               uint32_t w, int32_t hw, int32_t rt)
{
    uint32_t old = *php, ph = old + inc;
    int32_t cur, out = *pv, q;
    if (rt < 0 || !d) {
        cur = rod_naive(ph, pw, w);
        if (ph < inc && d) {
            q = (int32_t)(ph / d);
            rod_event(&out, &cur, hw, q > 32767 ? 32767 : q);
        }
        if ((w & 2u) && ph + pw < inc && d) {
            q = (int32_t)((ph + pw) / d);
            rod_event(&out, &cur, 65536, q > 32767 ? 32767 : q);
        }
    } else {
        uint32_t at = ph - d * (uint32_t)rt;
        ph = d * (uint32_t)rt;
        cur = rod_naive(ph, pw, w);
        if (at < old) {
            q = (int32_t)(at / d) + rt;
            rod_event(&out, &cur, hw, q > 32767 ? 32767 : q);
        }
        if ((w & 2u) && at + pw < old + pw) {
            q = (int32_t)((at + pw) / d) + rt;
            rod_event(&out, &cur, 65536, q > 32767 ? 32767 : q);
        }
        rod_event(&out, &cur, rod_naive(0, pw, w) - rod_naive(at, pw, w), rt);
    }
    *php = ph;
    *pv = cur;
    return out;
}

typedef struct { int32_t a1, a2, a3, k; } rod_svf_t;

static inline void rod_coef(rod_svf_t *c, int32_t cut, int32_t k)
{
    int32_t i, g, den;
    cut = clamp(cut, 0, 127 << 8);
    i = cut >> 8;
    g = SVF_G[i];
    if (i < 127)
        g += ((SVF_G[i + 1] - g) * (cut & 255)) >> 8;
    /* Exact half-angle tangent for 2x OS SVF */
    {
        float gf = (float)g * (1.0f / 4096.0f);
        g = (int32_t)(4096.0f * (gf / (1.0f + fm_sqrtf(1.0f + gf * gf))) + 0.5f);
        if (g < 1) g = 1;
    }
    den = 4096 + ((g * (g + k)) >> 12);
    if (den < 64)
        den = 64;
    c->a1 = (int32_t)((4096u << 13) / (uint32_t)den);
    c->a2 = (c->a1 * g) >> 12;
    c->a3 = (c->a2 * g) >> 12;
    c->k = k;
}

static inline void rod_svf(const rod_svf_t *c, int32_t *s, int32_t in, int32_t *lp, int32_t *bp, int32_t *hp)
{
    int32_t v3 = in - s[1];
    int32_t v1 = (c->a1 * s[0] + c->a2 * v3) >> 13;
    int32_t v2 = s[1] + ((c->a2 * s[0] + c->a3 * v3) >> 13);
    int32_t n1 = 2 * v1 - s[0];
    s[0] = (uint32_t)(n1 + 24576) < 49152u ? n1 : softclip(n1 >> 1) << 1;
    s[1] = 2 * v2 - s[1];
    *lp = v2;
    *bp = v1;
    *hp = in - ((c->k * v1) >> 12) - v2;
}

static inline int32_t rod_svf_lp(const rod_svf_t *c, int32_t *s, int32_t in)
{
    int32_t v3 = in - s[1];
    int32_t v1 = (c->a1 * s[0] + c->a2 * v3) >> 13;
    int32_t v2 = s[1] + ((c->a2 * s[0] + c->a3 * v3) >> 13);
    s[0] = 2 * v1 - s[0];
    s[1] = 2 * v2 - s[1];
    return v2;
}

#define ROD_PW0   0x7EB851ECu /* 49.5% classic OB pulse width */
#define ROD_RESK  8400
#define ROD_KF    30
#define ROD_SOSC2 80
#define ROD_SOSC4 450

static void rodeo_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    const int16_t *ev = t->p + P_E0;
    uint32_t ti = (uint32_t)(t - trk) % NPART;
    uint32_t vi = (uint32_t)(v - t->v) % NVOICE;
    dsp_hiir_2x_t *hr = &rod_hiir[ti][vi];
    fm_adaa2_t *adaa = &rod_adaa[ti][vi];
    uint32_t w1 = (uint32_t)clamp(ev[0], 0, 3);
    uint32_t w2 = (uint32_t)clamp(ev[1], 0, 7);
    uint32_t mode = (uint32_t)clamp(ev[7], 0, 5);
    uint32_t sync = w2 >= OW_SYSAW, nois = w2 == OW_NOISE, i, inc2, pw, d2;
    uint32_t inc1 = m->inc >> 1, d1 = inc1 >> 15;
    uint32_t ph1 = v->ph[0], ph2 = v->ph[1], nz = v->ph[2];
    int32_t dev = m->shape - (64 << 8), adev = dev < 0 ? -dev : dev;
    int32_t dt = clamp(ev[3], -64, 63), mix = clamp(ev[4], -64, 63);
    int32_t xq = dt < 0 ? clamp((dt * dt) >> 5, 0, 127) : 0;
    int32_t mq = mode == OM_MORPH ? (adev >> 7 > 128 ? 128 : adev >> 7) : 0;
    int32_t g1 = clamp(mix <= 0 ? 11469 - mix * 77 : 11469 - mix * 182, 0, 16384);
    int32_t g2 = clamp(mix >= 0 ? 11469 + mix * 78 : 11469 + mix * 179, 0, 16384);
    int32_t cut = (ev[5] << 8) + m->cutoff;
    int32_t pv1 = v->s[4], pv2 = v->s[5], hw1, hw2, kf;
    int32_t res = clamp(ev[6], 0, 127), top = res > 121 ? res - 121 : 0;
    rod_svf_t c1, c2;

    if (sync)
        w2 -= 4u;
    else if (nois)
        w2 = 0;
    hw1 = (w1 & 1u ? -65536 : 0) + (w1 & 2u ? -65536 : 0);
    hw2 = (w2 & 1u ? -65536 : 0) + (w2 & 2u ? -65536 : 0);
    pw = ROD_PW0 + (sync || mode == OM_MORPH ? 0u : (uint32_t)(clamp(dev, -8192, 8192) * 241000));
    inc2 = st_hy_inc(m->pitch16 + clamp(ev[2], -24, 24) * 16 + (sync ? dev >> 5 : 0), m->fine,
                     dt > 0 ? dt * dt * 2048 / 3969 : 0) >> 1;
    d2 = inc2 >> 15;
    res -= top;
    rod_coef(&c1, cut, mode == OM_LP24 ? 8192 : 8192 - res * ROD_RESK / 127 - top * ROD_SOSC2);
    if (mode == OM_LP24)
        rod_coef(&c2, cut, 8192);
    kf = mode == OM_LP24 ? res * ROD_KF + top * ROD_SOSC4 : 0;

    for (i = 0; i < n; i++) {
        float os2x[2];
        uint32_t sub;
        for (sub = 0; sub < 2u; sub++) {
            int32_t s1, s2, x, lp, bp, hp, y, rt = -1;
            uint32_t ie = inc1, d = d1;
            if (xq) {
                int64_t k = (int64_t)(inc1 >> 8 > 0x200000u ? 0x200000 : (int32_t)(inc1 >> 8)) *
                            (((pv2 >> 8) * xq) >> 6) + inc1;
                ie = k < (int64_t)(inc1 >> 4) ? inc1 >> 4 : k > 0x70000000 ? 0x70000000u : (uint32_t)k;
                d = ie >> 15;
            }
            s1 = rod_step(&ph1, &pv1, ie, d, pw, w1, hw1, -1);
            if (sync && ph1 < ie && d) {
                rt = (int32_t)(ph1 / d);
                rt = rt > 32767 ? 32767 : rt;
            }
            if (nois) {
                s2 = pv2;
                pv2 = (int32_t)(noise32((int32_t *)&nz) >> 16) - 32768;
            } else {
                s2 = rod_step(&ph2, &pv2, inc2, d2, pw, w2, hw2, rt);
            }
            x = ((s1 * g1) >> 14) + ((s2 * g2) >> 14) - ((kf * v->s[6]) >> 10);
            x = soft_knee(x, 49152);
            rod_svf(&c1, v->s, x, &lp, &bp, &hp);
            switch (mode) {
            case OM_LP12: y = lp; break;
            case OM_HP12: y = hp; break;
            case OM_BP12: y = bp; break;
            case OM_NOTCH: y = hp + lp; break;
            case OM_MORPH: y = lp + (((hp - lp) * mq) >> 7); break;
            default: y = v->s[6] = rod_svf_lp(&c2, v->s + 2, lp); break;
            }
            os2x[sub] = fm_tanh_adaa2((float)y * (0.50f / 32768.0f), adaa) * 2.0f;
        }
        {
            float yd = dsp_hiir_2x_down(hr, os2x[0], os2x[1]);
            int32_t yi = clamp((int32_t)(yd * 32768.0f), -65000, 65000);
            out[i] += voice_amp(yi, m, i);
        }
    }
    v->ph[0] = ph1;
    v->ph[1] = ph2;
    v->ph[2] = nz;
    v->s[4] = pv1;
    v->s[5] = pv2;
}

#define ROD_FX0 FX(0, 0, 0, 0)
static const preset_t RODEO_PRESETS[] = {
    /* {W1, W2, OSC2, DT/XM, MIX, CUT, RES, MODE}, {A D S R}, fenv, mono, fx */
    {"INIT",         {OW_SAW,  OW_OFF,    0,  0,   0, 127,  0, OM_LP24},  { 0,  64, 127,  20},  0, 0, ROD_FX0},
    {"BRASS ENSEMBLE", {OW_SAW,  OW_SAW,    0, 22,  -6,  38,  0, OM_LP24},  {54,  86, 100,  60}, 44, 0, ROD_FX0},
    {"SAW STAB",     {OW_SAW,  OW_SAW,    0, 36,  -6, 104, 18, OM_LP12},  { 0, 112,   0,  70}, 18, 0, ROD_FX0},
    {"FUNK STAB",    {OW_SAW,  OW_SAW,   12, 18,  -6,  68,  8, OM_LP12},  { 4,  80,  80,  50}, 38, 0, ROD_FX0},
    {"SWELL BRASS",  {OW_SAW,  OW_SAW,    0, 18,  -6,  38, 26, OM_LP12},  {80,  96, 110,  80}, 40, 0, ROD_FX0},
    {"COMPRESSED BRASS",   {OW_SAW,  OW_SAW,    0, 24,  -6,  62, 18, OM_LP24},  {30,  76, 110,  50}, 28, 0, ROD_FX0},
    {"TOUCH BRASS",  {OW_SAW,  OW_SAW,    0, 22,  -6,  42, 22, OM_LP12},  {48,  86, 110,  60}, 38, 0, ROD_FX0},
    {"STRING ENSEMBLE",   {OW_SAW,  OW_SAW,    0, 34,  -6,  70,  8, OM_LP12},  {64, 100, 118,  96},  6, 0, ROD_FX0},
    {"WHEEL STRINGS", {OW_SAW,  OW_SAW,    0, 16,  -6,  82, 24, OM_LP12},  {42,  96, 116,  76}, 12, 0, ROD_FX0},
    {"SLOW STRINGS", {OW_SAW,  OW_PLS,    0, 30,  -6,  70, 14, OM_LP24},  {70, 104, 120, 104},  6, 0, ROD_FX0},
    {"XMOD KEYS",    {OW_PLS,  OW_SAW,   19, -8, -64,  86, 28, OM_LP12},  { 0,  96,  30,  70}, 38, 0, ROD_FX0},
    {"PWM PAD",      {OW_PLS,  OW_PLS,    0, 22,  -6,  78, 26, OM_LP24},  {56, 100, 118, 108}, 24, 0, ROD_FX0},
    {"SUSTAIN PAD",      {OW_SAW,  OW_PLS,    0, 26,  -6,  60, 20, OM_LP24},  {40, 100, 116,  90}, 18, 0, ROD_FX0},
    {"VINTAGE PAD",   {OW_SAW,  OW_SAW,    0, 24,  -6,  47, 15, OM_LP24},  {55,  72, 100,  93}, 30, 0, FX(0, 27, 0, 31)},
    {"HOLLOW PAD",   {OW_PLS,  OW_SAW,    0, 30,  -6,  64, 40, OM_MORPH}, {70, 104, 118, 100}, 10, 0, ROD_FX0},
    {"POWER STAB",   {OW_SAW,  OW_SAW,    0, 30,  -6,  70, 22, OM_LP24},  { 0,  88,  50,  40}, 30, 0, ROD_FX0},
    {"BRASS STAB",   {OW_SAW,  OW_SAW,    0, 24,  -6,  66, 16, OM_LP24},  { 0,  92,  70,  46}, 34, 0, ROD_FX0},
    {"CHORD STAB",   {OW_SAW,  OW_SAW,   12, 30,  -6,  96, 20, OM_LP12},  { 0,  96,  30,  50}, 20, 0, ROD_FX0},
    {"PULSE KEYS",   {OW_PLS,  OW_PLS,    0, 20,  -6,  60, 24, OM_LP12},  { 0,  92,  40,  50}, 30, 0, ROD_FX0},
    {"BANDPASS SWEEP PAD", {OW_SAW,  OW_PLS,    0, 24,  -6,  52, 66, OM_BP12},  {66, 100, 118, 108}, 12, 0, ROD_FX0},
    {"DRIVE LEAD",   {OW_OFF,  OW_SYSAW, 12,  0,  63,  80, 20, OM_LP12},  { 0,  80, 110,  44}, 20, 1, ROD_FX0},
    {"POLY SWEEP",   {OW_SAW,  OW_SAW,    0, 30,  -6,  52, 36, OM_LP24},  {44, 100, 118,  82}, 32, 0, ROD_FX0},
    {"GRIT BASS",    {OW_SAW,  OW_SAW,  -12, 20,  -6,  50, 18, OM_LP24},  { 0,  76,  90,  24}, 40, 1, ROD_FX0},
    {"SOLO LEAD",    {OW_SAW,  OW_SAW,    0, 20,  -6,  68, 18, OM_LP12},  { 0,  80,  90,  40}, 30, 1, ROD_FX0},
    {"UNISON LEAD",  {OW_SAW,  OW_SAW,    0, 10,  -6,  82, 33, OM_LP12},  { 0,  72, 110,  50}, 25, 1, ROD_FX0},
    {"PULSE LEAD",   {OW_PLS,  OW_PLS,    0, 10,  -6,  86, 28, OM_LP12},  { 4,  80, 110,  44}, 16, 1, ROD_FX0},
    {"SYNTH BASS",   {OW_SAW,  OW_PLS,  -12, 23,  -6,  52, 12, OM_LP12},  { 0,  72,  80,  26}, 54, 1, ROD_FX0},
    {"STATE VAR BASS",     {OW_PLS,  OW_SAW,    0, 14, -20,  62, 48, OM_LP12},  { 0,  70,  90,  20}, 36, 1, ROD_FX0},
    {"FAT BASS",     {OW_BOTH, OW_SAW,  -12, 26,  -6,  66, 12, OM_LP24},  { 0,  72,  70,  24}, 54, 1, ROD_FX0},
    {"SYNC PLUCK",   {OW_OFF,  OW_SYSAW,  7,  0,  63,  78, 26, OM_LP12},  { 0,  96,  20,  70}, 24, 0, ROD_FX0},
    {"BRIGHT PLUCK", {OW_BOTH, OW_SAW,    0, 28,  -6,  56, 24, OM_LP24},  { 0,  90,  16,  64}, 36, 0, ROD_FX0},
    {"MORPH PLUCK",  {OW_SAW,  OW_PLS,   12, 16, -10,  68, 50, OM_MORPH}, { 0,  84,  10,  64}, 36, 0, ROD_FX0},
    {"RODEO SYNC 80S",    {OW_BOTH, OW_BOTH,   7, 24,   0,  64, 34, OM_LP24},  { 4,  88, 114,  54}, 28, 0, FX(0, 32, 24, 54)},
    {"RODEO Z-PLANE",    {OW_SAW,  OW_SYSAW,  0, 32,   8,  72, 42, OM_LP12},  {18,  92, 118,  68}, 24, 0, FX(0, 24, 30, 62)},
    {"RODEO CHORD WARP",     {OW_BOTH, OW_SYSAW, 12, 24,   4,  78, 38, OM_LP24},  { 8,  88, 112,  56}, 26, 0, FX(0, 24, 26, 48)},
};
#undef ROD_FX0

static const engine_t ENG_RODEO = {
    .name = "RODEO",
    .page_title = {"OSC", "VCF"},
    .edit = {
        {"W1",    F_ENUM,   0,   3, OW_SAW,  N_OW1, 0},
        {"W2",    F_ENUM,   0,   7, OW_SAW,  N_OW2, 0},
        {"OSC2",  F_SEMI, -24,  24,      0,      0, 0},
        {"DT/XM", F_INT,  -64,  63,     19,      0, 0},
        {"MIX",   F_BIPCT,-64,  63,     -6,      0, 0},
        {"CUT",   F_CUTOFF, 0, 127,     80,      0, 0},
        {"RES",   F_PCT,    0, 127,     20,      0, 0},
        {"MODE",  F_ENUM,   0,   5, OM_LP24, N_OM,  0},
    },
    .presets = RODEO_PRESETS,
    .npresets = NELEM(RODEO_PRESETS),
    .knob = {P_E5, P_E6, P_ED_FLT, P_REL},
    .poly = 0,
    .keep = 0x7Fu,
    .note_on = rodeo_note_on,
    .render = rodeo_render,
    .desc = rodeo_desc,
};

#endif /* UNLEASHED_STALLION_RODEO_C */
