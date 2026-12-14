/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 bonszaimusic (Caravel)
 * Ported to Felucca Unleashed (#43 ENSEMB, 16 voices + 6-tap stereo ensemble).
 *
 * String-machine / Choir / Dark-pad synthesizer with built-in 6-tap stereo ensemble:
 *   - 3 registers: 16' triangle, 8' saw, 4' saw + detuned pulse (DARK) + breath noise (CHOIR)
 *   - Continuous MORPH across STRINGS -> CHOIR (formant bandpass) -> DARK (ring-mod pulse)
 *   - Built-in 6-tap stereo ensemble (3 L taps: 6.0/8.5/11.0 ms; 3 R taps: 6.8/10.1/12.7 ms)
 *     housed in ENG_MEM(part) and routed to stereo via ens_side[part][CTL] in fx.c. */
#ifndef UNLEASHED_CARAVEL_ENSEMBLE_H
#define UNLEASHED_CARAVEL_ENSEMBLE_H

#define ENS_NT 6u
#define ENS_RING 1024u
#define ENS_TAIL_BLOCKS 28u
#define ENS_WET_Q16 26000u
#define ENS_MID_Q16 (ENS_WET_Q16 >> 1)

static const int32_t ENS_BASE[ENS_NT] = {265, 375, 485, 300, 445, 560};

typedef struct {
    int32_t ring[ENS_RING];
    uint32_t w;
    uint32_t slow[ENS_NT];
    uint32_t fast[2];
    int32_t delay[ENS_NT];
    uint32_t live;
    uint32_t seen;
    uint32_t tail;
} ens_t;

ENG_MEM_FITS("ENSEMB", sizeof(ens_t));

static uint32_t ens_blocks;
static int32_t ens_side[NPART][CTL];
static uint8_t ens_sd[NPART];

static void ens_note_on(track_t *t, voice_t *v)
{
    uint32_t lane = (uint32_t)(v - t->v), part = (uint32_t)(t - trk);
    uint32_t seed = 0x1B873593u ^ ((part * NVOICE + lane + 1u) * 0x9E3779B9u);
    v->ph[1] = v->ph[0] + 0x55555555u;
    v->ph[2] = v->ph[0];
    v->s[0] = v->s[1] = v->s[4] = 0;
    v->s[2] = (int32_t)(seed ^ (v->age * 0x85EBCA6Bu));
    if (!v->s[2])
        v->s[2] = 1;
    v->s[3] = 0;
    v->s[5] = (int32_t)(noise32(&v->s[2]) >> 16) - 32768;
    v->s[6] = 0;
    v->s[7] = (int32_t)(seed >> 24) - 128;
}

static inline int32_t ens_idx(int32_t base, int32_t tone, int32_t num, int32_t den)
{
    return base + tone * num / den;
}

static void ens_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    const int16_t *p = t->p;
    int32_t reg = p[P_E0], morph = p[P_E1], tone = p[P_E2], drift = p[P_E3], tex = p[P_E6];
    int32_t wS = morph < 64 ? (64 - morph) * 512 : 0;
    int32_t wD = morph > 64 ? (morph - 64) * 520 : 0;
    int32_t wC = 32768 - (morph > 64 ? morph - 64 : 64 - morph) * 512;
    int32_t g4 = (reg < 64 ? reg : 64) * 160;
    int32_t g16 = reg > 64 ? (reg - 64) * 160 : 0;
    int32_t g8 = 14000;
    int32_t ic1 = v->s[0], ic2 = v->s[1], q20, cut, k, gl, gb, knee, rough, breath;
    uint32_t ph0 = v->ph[0], ph1 = v->ph[1], ph2 = v->ph[2], i;
    uint32_t pw = (uint32_t)clamp(m->shape, 8 * 256, 120 * 256) << 17;
    uint32_t inc0, inc1, inc2;
    tsvf_t f;

    wS = clamp(wS, 0, 32767);
    wD = clamp(wD, 0, 32767);
    wC = clamp(wC, 0, 32767);

    if (++v->s[3] >= 1024) {
        v->s[3] = 0;
        v->s[5] = (int32_t)(noise32(&v->s[2]) >> 16) - 32768;
    }
    v->s[4] += (v->s[5] - v->s[4]) / 256;
    q20 = (v->s[4] * drift / 127) / 8 + (v->s[7] * drift / 127) * 3;
    inc0 = m->inc + (uint32_t)((int32_t)(m->inc >> 11) * q20 / 512);
    inc1 = inc0 + (inc0 >> 6);
    inc2 = inc0 >> 1;

    cut = (mulq15(wS, ens_idx(62, tone, 57, 127) << 8) +
           mulq15(wC, ens_idx(58, tone, 32, 127) << 8) +
           mulq15(wD, ens_idx(44, tone, 51, 127) << 8)) + m->cutoff;
    cut += mulq15(wS + wD, clamp(m->pitch16 - 768, -768, 768) * 5);
    k = mulq15(wS, 6000) + mulq15(wC, 1400) + mulq15(wD, 2600);
    k = clamp(k, 900, 8192);
    tsvf_coef_k(&f, cut, k);

    gl = mulq15(wS + wD, 32767) + mulq15(wC, 11000);
    gb = mulq15(wC, 29000);
    knee = 16000 - tex * 60;
    rough = mulq15(wD, 8192 + tex * 160);
    breath = mulq15(wC, 2200 + tex * 12);

    for (i = 0; i < n; i++) {
        int32_t a = osc_saw(ph0, inc0);
        int32_t b = osc_saw(ph0 << 1, inc0 << 1);
        int32_t c = ul_osc_tri_blamp(ph2, inc2);
        int32_t x = (a * g8 + b * g4 + c * g16) >> 15, v3, bp, lp, y;
        if (rough)
            x += mulq15(mulq15(a, osc_pulse(ph1, inc1, pw)), rough);
        if (breath)
            x += (((int32_t)(noise32(&v->s[2]) >> 17) - 16384) * breath) >> 15;
        v3 = x - ic2;
        bp = (f.a1 * ic1 + f.a2 * v3) >> 13;
        lp = ic2 + ((f.a2 * ic1 + f.a3 * v3) >> 13);
        ic1 = clamp(2 * bp - ic1, -150000, 150000);
        ic2 = clamp(2 * lp - ic2, -150000, 150000);
        y = mulq15(lp, gl) + mulq15((bp * k) >> 12, gb);
        out[i] += voice_amp(soft_knee(y, knee) * 2, m, i) * 2;
        ph0 += inc0;
        ph1 += inc1;
        ph2 += inc2;
    }
    v->ph[0] = ph0;
    v->ph[1] = ph1;
    v->ph[2] = ph2;
    v->s[0] = ic1;
    v->s[1] = ic2;
}

static uint32_t ens_post(track_t *t, int32_t *b, uint32_t n)
{
    uint32_t part = (uint32_t)(t - trk), j, i;
    ens_t *s;
    const int16_t *p = t->p;
    int32_t depth = p[P_E4], mix = p[P_E7] * 516, tgt[ENS_NT], step[ENS_NT];
    uint32_t slow_inc, fast_inc, slow_inc_b, fast_inc_b;
    int stereo, any_in = 0;

    if (part >= NPART)
        return 0u;
    ens_sd[part] = 0;
    if (eng_mem_owner[part] != ENGI_ENSEMBLE + 1u || !n)
        return 0u;

    s = (ens_t *)ENG_MEM(part);
    if (s->seen != ens_blocks && s->seen + 1u != ens_blocks)
        memset(s, 0, sizeof *s);
    s->seen = ens_blocks;

    for (i = 0; i < n; i++) {
        if (b[i]) {
            any_in = 1;
            break;
        }
    }
    if (any_in) {
        s->tail = ENS_TAIL_BLOCKS;
    } else if (s->tail) {
        s->tail--;
    } else {
        return 0u;
    }

    slow_inc = 19500u + (uint32_t)p[P_E5] * 1075u;
    fast_inc = 584000u + (uint32_t)p[P_E5] * 2000u;
    slow_inc_b = (slow_inc * 165u) >> 7;
    fast_inc_b = (fast_inc * 150u) >> 7;

    if (!s->live) {
        for (j = 0; j < ENS_NT; j++)
            s->slow[j] = (j % 3u) * 0x55555555u + (j / 3u) * 0x2AAAAAAAu;
        s->fast[1] = 0x2AAAAAAAu;
    }
    for (j = 0; j < ENS_NT; j++) {
        int32_t lfo = (sine_i(s->slow[j]) * 3 + sine_i(s->fast[j / 3u] + (j % 3u) * 0x55555555u)) >> 2;
        s->slow[j] += (j < 3u ? slow_inc : slow_inc_b) * n;
        tgt[j] = (ENS_BASE[j] << 8) + ((lfo * depth) >> 7);
    }
    s->fast[0] += fast_inc * n;
    s->fast[1] += fast_inc_b * n;
    if (!s->live) {
        for (j = 0; j < ENS_NT; j++)
            s->delay[j] = tgt[j];
        s->live = 1;
    }
    for (j = 0; j < ENS_NT; j++)
        step[j] = (tgt[j] - s->delay[j]) / (int32_t)n;

    /* Stereo 6-tap ensemble whenever MIX > 0 and track is POLY or UNISON */
    stereo = mix > 0 && (t->p[P_VOICE] == V_POLY || t->p[P_VOICE] == V_UNISON);
    if (stereo)
        ens_sd[part] = 1;

    for (i = 0; i < n; i++) {
        int32_t dry = b[i], sum = 0;
        s->ring[s->w] = dry;
        for (j = 0; j < 3u; j++) {
            int32_t d = s->delay[j] + step[j] * (int32_t)(i + 1u);
            uint32_t di = (uint32_t)d >> 8;
            if (di < 2u) di = 2u;
            uint32_t idx1 = (s->w - di) & (ENS_RING - 1u);
            uint32_t idx0 = (idx1 + 1u) & (ENS_RING - 1u);
            uint32_t idx2 = (idx1 - 1u) & (ENS_RING - 1u);
            uint32_t idx3 = (idx1 - 2u) & (ENS_RING - 1u);
            int32_t f_q15 = (d & 255) << 7;
            sum += hermite4_q15(f_q15, s->ring[idx0], s->ring[idx1], s->ring[idx2], s->ring[idx3]);
        }
        if (stereo) {
            int32_t sumr = 0;
            for (j = 3u; j < ENS_NT; j++) {
                int32_t d = s->delay[j] + step[j] * (int32_t)(i + 1u);
                uint32_t di = (uint32_t)d >> 8;
                if (di < 2u) di = 2u;
                uint32_t idx1 = (s->w - di) & (ENS_RING - 1u);
                uint32_t idx0 = (idx1 + 1u) & (ENS_RING - 1u);
                uint32_t idx2 = (idx1 - 1u) & (ENS_RING - 1u);
                uint32_t idx3 = (idx1 - 2u) & (ENS_RING - 1u);
                int32_t f_q15 = (d & 255) << 7;
                sumr += hermite4_q15(f_q15, s->ring[idx0], s->ring[idx1], s->ring[idx2], s->ring[idx3]);
            }
            s->w = (s->w + 1u) & (ENS_RING - 1u);
            b[i] = dry + mulq16(mulq16(sum + sumr, ENS_MID_Q16) - dry, (uint32_t)mix);
            ens_side[part][i] = mulq16(mulq16(sum - sumr, ENS_WET_Q16), (uint32_t)mix);
        } else {
            s->w = (s->w + 1u) & (ENS_RING - 1u);
            b[i] = dry + mulq16(mulq16(sum, ENS_WET_Q16) - dry, (uint32_t)mix);
        }
    }
    for (j = 0; j < ENS_NT; j++)
        s->delay[j] += step[j] * (int32_t)n;

    return s->tail > 0u ? 1u : 0u;
}

static const preset_t ENS_PRESETS[] = {
    {"VINTAGE STR",  { 64,   0,  80,  40,  70,  50,  10, 100}, { 60,  90, 112,  80},  0, 0, FX( 0, 12, 10, 50), PAT(5)},
    {"GLASS CHOIR",  { 40,  64,  60,  50,  60,  40,  15,  90}, { 80,  90, 115,  95},  0, 0, FX( 0, 10, 20, 60), PAT(5)},
    {"DUSK ORCHESTRA",    {100,  40,  70,  60,  85,  35,  30, 100}, { 75,  95, 115,  90},  0, 0, FX( 0, 14, 24, 56), PAT(5)},
    {"ABYSS PAD",    { 80, 110,  40,  90,  75,  20,  90,  95}, {100, 100, 120, 105},  0, 0, FX( 0, 10, 30, 70), PAT(5)},
    {"PROFILE A",    {120,  15,  80,  60,  70,  71,  31, 126}, { 85,  90, 112,  95},  0, 0, FX( 0,  8,  8, 40), PAT(5)},
    {"STRING MACHINE",  { 64,   0, 127,  25, 100,  22,   0, 127}, { 85,  90, 115,  95},  0, 0, FX( 0, 12, 12, 45), PAT(5)},
    {"BREATHY CHOIR",  { 64,  64,  90,  35,  40,  45, 127, 100}, { 90,  95, 115, 100},  0, 0, FX( 0,  6, 20, 65), PAT(5)},
    {"DEEP DRONE",   {127,   0,   0,  60,  80,   8,   0, 110}, {105, 100, 120, 115},  0, 0, FX( 0,  8, 24, 75), PAT(5)},
    {"GLASS SHIM",   { 64, 127, 127,  15,  10,  60, 127, 100}, { 55,  70,  60, 100},  0, 0, FX( 0,  4, 30, 70), PAT(5)},
    {"SLOW SWELL",   { 90,  10,  70,  40,  80,  10,   0, 100}, {120, 100, 120, 112}, 40, 0, FX( 0, 10, 16, 60), PAT(5)},
    {"ROUGH PULSE",  {127, 127, 110,  50,  70, 110, 127, 127}, { 50,  70,  70,  60},  0, 0, FX(10,  6, 10, 30), PAT(5)},
    {"SOLO DRIFT",   { 70,  20,  95, 127,  25,  60,   0, 100}, { 60,  90, 112,  70},  0, 1, FX( 0,  8, 28, 40), PAT(5)},
    {"HUGE ENSEMBLE",  { 64,   0, 110,  50, 127,   6,   0, 127}, { 70,  90, 115, 100},  0, 0, FX( 0,  0, 10, 50), PAT(5)},
    {"RUNNING PAD",  { 40,  30, 100,  40, 127, 127,   0, 127}, { 95,  90, 115, 100},  0, 0, FX( 0,  6, 12, 45), PAT(5)},
};

static const engine_t ENG_ENSEMBLE = {
    .name = "ENSEMB",
    .page_title = {"TIMBRE", "ENSEMBLE"},
    .edit = {
        {"REG",   F_PCT, 0, 127,  64, 0, 0},
        {"MORPH", F_PCT, 0, 127,   0, 0, 0},
        {"TONE",  F_PCT, 0, 127,  80, 0, 0},
        {"DRIFT", F_PCT, 0, 127,  30, 0, 0},
        {"ENS",   F_PCT, 0, 127,  64, 0, 0},
        {"RATE",  F_PCT, 0, 127,  50, 0, 0},
        {"TEXT",  F_PCT, 0, 127,  10, 0, 0},
        {"MIX",   F_PCT, 0, 127, 100, 0, 0},
    },
    .presets = ENS_PRESETS,
    .npresets = NELEM(ENS_PRESETS),
    .knob = {P_E1, P_E4, P_E2, P_E7},
    .poly = 16,
    .note_on = ens_note_on,
    .render = ens_render,
    .post = ens_post,
    .keep = 0xF3,
    .mem = sizeof(ens_t),
};

#endif /* UNLEASHED_CARAVEL_ENSEMBLE_H */
