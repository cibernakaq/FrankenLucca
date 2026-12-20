/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 twochannels (CS-1), Optimist contributors */
/* CS80: dual-channel CS-80 style synth (HPF+LPF in series per channel, ring mod).
 * EDIT 1 (VCO): I, II, II FT, MIX   EDIT 2 (VCF): HPF, LPF, RES, RING */
#define CS80_POLY 16u
enum { CS_SAW, CS_PULSE, CS_BOTH, CS_SSIN, CS_NOISE, CS_NWAVE };
static const char *const N_CS80_W[CS_NWAVE] = {"SAW", "PULSE", "BOTH", "SAW+SIN", "NOISE"};
static const char *const N_CS80_FT[6] = {"16'", "8'", "5.3'", "4'", "2.7'", "2'"};
static const int8_t CS80_FT[6] = {-12, 0, 7, 12, 19, 24};
static adaa1_q15_t cs80_adaa[NPART][CS80_POLY][3];

static void cs80_note_on(track_t *t, voice_t *v)
{
    uint32_t i;
    uint32_t part = (uint32_t)(t - trk) % NPART;
    uint32_t vi = (uint32_t)(v - t->v) % CS80_POLY;
    if (!v->env && !v->env_out) {
        v->ph[0] = 0;
        v->ph[1] = 0x55555555u;
        v->ph[2] = 0;
        for (i = 0; i < 8u; i++)
            v->s[i] = 0;
        for (i = 0; i < 3u; i++) {
            cs80_adaa[part][vi][i].x1 = 0;
            cs80_adaa[part][vi][i].F1 = 0;
        }
    }
}

AINL int32_t cs80_k(int32_t res) { return 8192 - clamp(res, 0, 127) * 54; }

AINL int32_t cs80_noise(uint32_t ph)
{
    uint32_t x = ph ^ (ph >> 15);
    x *= 0x2C1B3C6Du;
    x ^= x >> 12;
    x *= 0x297A2D39u;
    x ^= x >> 15;
    return (int32_t)(x >> 16) - 32768;
}

AINL int32_t cs80_vco(uint32_t w, uint32_t ph, uint32_t inc, uint32_t pw)
{
    int32_t x;
    if (w == CS_NOISE)
        return cs80_noise(ph) >> 1;
    x = osc_saw(ph, inc);
    if (w == CS_PULSE || w == CS_BOTH) {
        int32_t pl = (x - osc_saw(ph + pw, inc)) >> 1;
        x = w == CS_PULSE ? pl : (x + pl) >> 1;
    }
    return x;
}

AINL void cs80_chan(voice_t *v, uint32_t c, uint32_t w, uint32_t inc, uint32_t pw, int32_t gain, const tsvf_t *hp,
                    const tsvf_t *lp, int32_t k, int32_t *acc, adaa1_q15_t *adaa, uint32_t n)
{
    int32_t h1 = v->s[4u * c], h2 = v->s[4u * c + 1u], l1 = v->s[4u * c + 2u], l2 = v->s[4u * c + 3u];
    uint32_t ph = v->ph[c], i;
    for (i = 0; i < n; i++, ph += inc) {
        int32_t x = cs80_vco(w, ph, inc, pw), bp, lo, hi, y;
        lo = tsvf_tick(hp, x, &h1, &h2, &bp);
        hi = x - ((k * bp) >> 12) - lo;
        y = tsvf_tick(lp, clamp(hi, -65535, 65535), &l1, &l2, &bp);
        y = softclip_adaa1(y, adaa);
        if (w == CS_SSIN)
            y -= osc_sine(ph) >> 1;
        acc[i] += mulq15(clamp(y, -65535, 65535), gain);
    }
    v->ph[c] = ph;
    v->s[4u * c] = h1;
    v->s[4u * c + 1u] = h2;
    v->s[4u * c + 2u] = l1;
    v->s[4u * c + 3u] = l2;
}

static void cs80_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    const int16_t *p = t->p;
    uint32_t part = (uint32_t)(t - trk) % NPART, vi = (uint32_t)(v - t->v) % CS80_POLY;
    uint32_t w1 = (uint32_t)clamp(p[P_E0], 0, CS_NWAVE - 1), w2 = (uint32_t)clamp(p[P_E1], 0, CS_NWAVE - 1);
    int32_t mix = clamp(p[P_E3], -64, 63), ring = clamp(p[P_E7], 0, 127), k = cs80_k(p[P_E6]);
    int32_t g1 = mix <= 0 ? 32767 : (63 - mix) * 520, g2 = mix >= 0 ? 32767 : (64 + mix) * 512;
    int32_t pwq = clamp(16384 - ((m->shape - (64 << 8)) >> 1), 1638, 16384);
    int32_t mod = m->cutoff + ((m->pitch16 - 60 * 16) << 4) + (((int32_t)v->vel - 100) * 24);
    int32_t acc1[CTL], acc2[CTL], side[CTL];
    uint32_t pw = (uint32_t)pwq << 17, i;
    tsvf_t hp, lp;
    if (n == 0 || n > CTL)
        return;
    for (i = 0; i < n; i++) {
        acc1[i] = 0;
        acc2[i] = 0;
    }
    /* v5.28: Subtle deterministic per-voice CS-80 analog card drift */
    int32_t cs_drift = ((int32_t)((vi * 29u + 7u) & 15u) - 8) * 18;
    tsvf_coef_k(&hp, (p[P_E4] << 8) + mod + cs_drift, k);
    tsvf_coef_k(&lp, (p[P_E5] << 8) + mod + cs_drift, k);
    if (g1)
        cs80_chan(v, 0, w1, m->inc, pw, g1, &hp, &lp, k, acc1, &cs80_adaa[part][vi][0], n);
    if (g2) {
        int32_t det = (int32_t)t->p[P_DETUNE] * 20 / 127;
        uint32_t inc2 = det_inc(m->pitch16 + CS80_FT[clamp(p[P_E2], 0, 5)] * 16, det, m->fine);
        cs80_chan(v, 1, w2, inc2, pw, g2, &hp, &lp, k, acc2, &cs80_adaa[part][vi][1], n);
    }
    for (i = 0; i < n; i++) {
        int32_t c1 = acc1[i], c2 = acc2[i];
        acc1[i] = c1 + c2;
        side[i] = (c2 - c1) >> 2; /* subtle analog stereo spread: Ch I slightly L, Ch II slightly R */
    }
    if (ring) {
        uint32_t rinc = pitch_inc((uint32_t)((ring - 1) * 1600 / 126)), rph = v->ph[2];
        for (i = 0; i < n; i++, rph += rinc) {
            int32_t rs = osc_sine(rph);
            acc1[i] = mulq15(acc1[i], 8192) + mulq15(mulq15(acc1[i], rs), 24576);
            side[i] = mulq15(side[i], 8192) + mulq15(mulq15(side[i], rs), 24576);
        }
        v->ph[2] = rph;
    }
    {
        int32_t *vside = ul_voice_side_ptr();
        adaa1_q15_t *out_adaa = &cs80_adaa[part][vi][2];
        for (i = 0; i < n; i++) {
            int32_t amp = amp_at(m, i);
            out[i] += VOICE_OUT(softclip_adaa1(acc1[i] >> 1, out_adaa), amp, 1);
            vside[i] = VOICE_OUT(clamp(side[i] >> 1, -32767, 32767), amp, 1);
        }
        ul_voice_side_commit();
    }
}

static const preset_t CS80_PRESETS[] = {
    /* {I, II, II FT, MIX, HPF, LPF, RES, RING}, {A D S R}, fenv, mono */
    {"CS BRASS",   {0, 0, 1,   0,  0,  46, 24,  0}, {22,  72, 100,  44}, 40, 0, FX( 0, 30,  4, 14), PAT(6)},
    {"CS BLADE",   {0, 1, 1,   0,  8,  58, 30,  0}, {44,  92, 112,  96}, 26, 0, FX( 0, 60,  8, 22), PAT(5)},
    {"CS STRINGS", {1, 0, 1, -10, 16,  70, 10,  0}, {70, 100, 115,  90}, 10, 0, FX( 0, 70,  4, 18), PAT(5)},
    {"CS PAD",     {2, 3, 3,  10, 18,  54, 20,  0}, {90, 100, 120, 100}, 16, 0, FX( 0, 60,  6, 20), PAT(5)},
    {"CS BELL",    {1, 3, 2,   0, 30,  92, 10, 92}, { 0,  90,   0,  90},  0, 0, FX( 0, 20,  8, 16), PAT(7)},
    {"CS RING",    {0, 1, 1,   0,  0,  80, 40, 60}, { 0,  80,  90,  50}, 20, 0, FX( 0, 10,  6, 12), PAT(3)},
    {"CS BASS",    {0, 1, 0, -20,  0,  34, 50,  0}, { 0,  60,  70,  20}, 46, 1, FX(10,  0,  0,  6), PAT(2)},
    {"CS LEAD",    {0, 0, 3,   0, 10,  70, 40,  0}, { 0,  70, 110,  40}, 20, 1, FX( 0, 20,  8, 10), PAT(4)},
    {"CS ORGAN",   {1, 1, 4,   0, 20, 100,  0,  0}, { 0,  64, 127,  20},  0, 0, FX( 0, 30,  0, 12), PAT(6)},
    {"CS WIND",    {4, 4, 1,   0, 40,  70, 90,  0}, {90, 100, 110, 100}, 30, 0, FX( 0,  0,  6, 20), PAT(5)},
    {"CS CLAV",    {1, 0, 3, -30, 40,  86, 30,  0}, { 0,  50,   0,  30}, 40, 0, FX( 0, 10,  4,  8), PAT(6)},
    {"CS CHOIR",   {3, 3, 1,   0, 30,  50, 60,  0}, {80, 100, 120,  90}, 10, 0, FX( 0, 60,  4, 20), PAT(5)},
    {"CS BLADE RUNNER",   {2, 2, 0,  14, 24,  76, 36, 18}, {54, 104, 122,  96}, 24, 0, FX( 0, 42,  8, 22), PAT(5)},
    {"CS MSEG SWELL", {1, 3, 2,  18, 12,  82, 44, 24}, {26,  92, 114,  76}, 28, 0, FX( 0, 34,  8, 18), PAT(5)},
    /* 14..35: Expressive CS-80 Brass, Strings, Leads, Pads & Keys */
    {"VANGELIS BRASS", {0, 0, 1,   6,  6,  42, 28,  0}, {26,  78, 104,  52}, 44, 0, FX( 0, 36, 10, 24), PAT(6)},
    {"TOTO HORN",      {0, 2, 1,  -8,  8,  52, 22,  0}, {16,  74,  98,  42}, 38, 0, FX( 0, 28,  8, 18), PAT(6)},
    {"FAT CS BRASS",   {2, 0, 0,  12,  0,  48, 30,  0}, {18,  72, 102,  40}, 42, 0, FX( 4, 34,  6, 16), PAT(6)},
    {"MUTE TRUMPET",   {1, 0, 3,  16, 28,  56, 46,  0}, { 8,  66,  86,  34}, 36, 1, FX( 0, 18,  8, 16), PAT(4)},
    {"SOFT FLUGEL",    {3, 3, 1,  -6,  4,  44, 16,  0}, {14,  76,  96,  44}, 26, 0, FX( 0, 26,  6, 18), PAT(6)},
    {"CS LUSH STR",    {0, 1, 1,   8, 14,  66, 14,  0}, {64,  98, 116,  88}, 14, 0, FX( 0, 68, 10, 24), PAT(5)},
    {"SOLINA CS",      {1, 2, 3,  10, 24,  74, 18,  0}, {56,  94, 118,  84}, 12, 0, FX( 0, 76,  8, 22), PAT(5)},
    {"ANALOG CHOIR",   {3, 1, 2,  14, 20,  58, 34, 12}, {74, 100, 118,  92}, 16, 0, FX( 0, 64, 12, 26), PAT(5)},
    {"COSMIC SWELL",   {2, 3, 0,  16, 12,  52, 38, 28}, {68, 102, 116,  94}, 28, 0, FX( 0, 58, 16, 28), PAT(5)},
    {"WARM RIBBON",    {3, 0, 1, -12,  6,  62, 20,  0}, {40,  90, 114,  78}, 22, 0, FX( 0, 52, 10, 22), PAT(5)},
    {"NOCTURNE PAD",   {1, 3, 1,   4, 10,  48, 26,  8}, {80, 102, 120,  96}, 18, 0, FX( 0, 62, 14, 28), PAT(5)},
    {"DRIFTING FIFTH", {0, 3, 2,  12, 14,  64, 24,  0}, {48,  96, 114,  82}, 20, 0, FX( 0, 56, 14, 24), PAT(5)},
    {"RIBBON LEAD",    {0, 2, 1,  -8,  8,  72, 42,  0}, { 2,  74, 112,  36}, 28, 1, FX( 6, 28, 14, 16), PAT(4)},
    {"SYNCOPATED LD",  {1, 0, 3,   6, 16,  78, 48,  0}, { 0,  68, 106,  32}, 32, 1, FX( 8, 22, 12, 14), PAT(4)},
    {"PWM SOLO CS",    {1, 1, 1,   4, 12,  68, 34,  0}, { 4,  72, 110,  38}, 24, 1, FX( 4, 34, 14, 18), PAT(4)},
    {"RING SOLO",      {0, 3, 2,   8, 10,  76, 36, 48}, { 0,  74, 102,  40}, 26, 1, FX( 6, 18, 16, 18), PAT(4)},
    {"SUB OCT LEAD",   {2, 0, 0,  18,  4,  64, 38,  0}, { 0,  70, 108,  32}, 34, 1, FX( 8, 20, 10, 14), PAT(4)},
    {"CS HARPSICHORD", {1, 2, 3, -10, 34,  88, 26,  0}, { 0,  56,  16,  36}, 36, 0, FX( 0, 24,  8, 16), PAT(6)},
    {"CS VIBRAPHONE",  {3, 3, 4,  12, 18,  66, 18, 36}, { 0,  76,  12,  68}, 14, 0, FX( 0, 32, 14, 22), PAT(7)},
    {"RING MARIMBA",   {0, 3, 2,  16, 22,  74, 22, 68}, { 0,  58,   0,  46}, 24, 0, FX( 0, 18, 12, 18), PAT(3)},
    {"CS EP TINE",     {3, 1, 3, -18, 14,  68, 20, 24}, { 0,  78,  48,  48}, 22, 0, FX( 0, 38, 10, 18), PAT(6)},
    {"CS HARP",        {2, 3, 3,  10, 24,  80, 18, 16}, { 0,  72,  18,  58}, 20, 0, FX( 0, 30, 16, 24), PAT(3)},
};

static const engine_t ENG_CS80 = {
    .name = "CS-POLY",
    .page_title = {"VCO", "VCF"},
    .edit = {
        PN("I",     F_ENUM,   0, CS_NWAVE - 1, 0, N_CS80_W),
        PN("II",    F_ENUM,   0, CS_NWAVE - 1, 0, N_CS80_W),
        PN("II FT", F_ENUM,   0, 5,            1, N_CS80_FT),
        PU("MIX",   F_BIPCT,-64, 63,           0, 0),
        PU("HPF",   F_CUTOFF, 0, 127,          0, 0),
        PU("LPF",   F_CUTOFF, 0, 127,         70, 0),
        PU("RES",   F_PCT,    0, 127,         20, 0),
        PU("RING",  F_PCT,    0, 127,          0, 0),
    },
    .presets = CS80_PRESETS,
    .npresets = NELEM(CS80_PRESETS),
    .knob = {P_E5, P_E6, P_E3, P_E4},
    .poly = CS80_POLY,
    .keep = 0xF3,
    .note_on = cs80_note_on,
    .render = cs80_render,
};
