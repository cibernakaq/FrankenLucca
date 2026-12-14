/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
 * Copyright (C) 2026 Frederic Valente (@fvalente), Guillermo Lauria (Quantum GammaWave)
 * Ported to Felucca Unleashed as engine #33 ADDTV (32-voice additive synthesis). */
#define QGAD_NP 8u
#define QGAD_LO 438304000u       /* ~4.5 kHz: partial fade-out start (band limiting) */
#define QGAD_HI 584366000u       /* ~6.0 kHz: partial stop */

static const uint8_t QGAD_PROF[QGAD_NP][QGAD_NP] = {
    {127,  0, 66,  0, 34,  0, 18,  0},   /* ORGAN */
    {127, 64, 42, 32, 25, 21, 18, 16},   /* SAW */
    {127,  0, 42,  0, 25,  0, 18,  0},   /* SQUARE */
    {127,  0, 26,  0, 62, 34,  0, 46},   /* BELL */
    {127, 18, 48, 74, 92, 60, 34, 22},   /* GLASS */
    {127, 40, 88, 30, 64, 20, 38, 12},   /* REED */
    {127,  0, 96,  0,  0,  0, 22,  0},   /* HOLLOW */
    {127, 96, 74,110, 52, 88, 40, 66},   /* METAL */
};

typedef struct {
    uint32_t ph[QGAD_NP];
    uint16_t dk[QGAD_NP];
    int16_t gp[QGAD_NP];
    uint32_t sub;
    adaa1_q15_t adaa_drv;
    adaa1_q15_t adaa_out;
    int32_t side_ic1, side_ic2, side_dcx, side_dcy;
} qgad_vc_t;

typedef struct {
    int32_t g[QGAD_NP];
    qgad_vc_t vc[NVOICE];
} qgad_part_t;

ENG_MEM_FITS("ADDTV", sizeof(qgad_part_t));

static inline qgad_part_t *qgad_part(const track_t *t)
{
    return (qgad_part_t *)ENG_MEM((uint32_t)(t - trk) % NPART);
}

static inline int32_t qgad_dc_pole(int32_t y)
{
    /* ~5 Hz one-pole DC blocker factor (0.999288 -> 32744 / 32768) */
    return (int32_t)(((int64_t)y * 32744) >> 15);
}

static void qgad_block(track_t *t)
{
    qgad_part_t *P = qgad_part(t);
    const int16_t *p = t->p;
    int32_t pr = clamp(p[P_E0], 0, 127) * (int32_t)(QGAD_NP - 1u);
    int32_t tilt = p[P_E1] - 64, sc[QGAD_NP], sum = 0;
    uint32_t f0 = (uint32_t)(pr / 127), f1 = f0 + 1u < QGAD_NP ? f0 + 1u : f0, k, scale;
    int32_t fx = (pr % 127) * 256 / 127;
    for (k = 0; k < QGAD_NP; k++) {
        int32_t a = QGAD_PROF[f0][k] * 258, b = QGAD_PROF[f1][k] * 258;
        int32_t v = a + (((b - a) * fx) >> 8);
        if (tilt) {
            int32_t q = 1024 + tilt * (int32_t)(k + 1u) * 16;
            v = (v * (q < 96 ? 96 : q > 8192 ? 8192 : q)) >> 10;
        }
        sc[k] = v;
        sum += v;
    }
    scale = sum > 0 ? (32767u << 8) / (uint32_t)sum : 0u;
    for (k = 0; k < QGAD_NP; k++)
        P->g[k] = (int32_t)(((uint32_t)sc[k] * scale) >> 8);
}

static void qgad_note_on(track_t *t, voice_t *v)
{
    qgad_part_t *P = qgad_part(t);
    uint32_t vi = (uint32_t)(v - t->v) % NVOICE, k;
    qgad_vc_t *V = &P->vc[vi];
    for (k = 0; k < QGAD_NP; k++) {
        V->ph[k] = 0;
        V->dk[k] = 65535;
        V->gp[k] = 0;
    }
    V->sub = 0;
    V->adaa_drv.x1 = 0; V->adaa_drv.F1 = 0;
    V->adaa_out.x1 = 0; V->adaa_out.F1 = 0;
    V->side_ic1 = V->side_ic2 = V->side_dcx = V->side_dcy = 0;
    /* Reset filter & DC blocker state on note_on; voice_start() restores s[0..1] on retrigger via .keep */
    v->s[0] = v->s[1] = v->s[2] = v->s[3] = 0;
}

static __attribute__((noinline)) void qgad_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    static const uint8_t QGAD_K2M1[QGAD_NP] = {0u, 3u, 8u, 15u, 24u, 35u, 48u, 63u};
    qgad_part_t *P = qgad_part(t);
    uint32_t vi = (uint32_t)(v - t->v) % NVOICE;
    qgad_vc_t *V = &P->vc[vi];
    const int16_t *p = t->p;
    int32_t acc[CTL], side_acc[CTL], ic1 = v->s[0], ic2 = v->s[1], dcx = v->s[2], dcy = v->s[3];
    int32_t sic1 = V->side_ic1, sic2 = V->side_ic2, sdcx = V->side_dcx, sdcy = V->side_dcy;
    int32_t cut = (p[P_E4] << 8) + m->cutoff + ((v->pitch16 - 60 * 16) * 4);
    int32_t res = clamp(p[P_E5], 0, 127);
    int32_t drv = clamp(p[P_E6], 0, 127), drive = 32768 + drv * 512;
    int32_t sub = clamp(p[P_E7], 0, 127) * 258;
    int32_t stretch = clamp(p[P_E3], 0, 127), dec = clamp(p[P_E2], 0, 127);
    uint32_t str_q12 = stretch ? (((uint32_t)stretch * 48u) << 12) / 127u : 0u;
    uint32_t i, k, sph = V->sub;
    tsvf_t flt;
    if (n > CTL)
        n = CTL;
    for (i = 0; i < n; i++) {
        acc[i] = 0;
        side_acc[i] = 0;
    }
    tsvf_coef(&flt, cut, res);
    for (k = 0; k < QGAD_NP; k++) {
        int32_t pg = P->g[k], g0 = V->gp[k], g1;
        uint32_t d = V->dk[k], ph = V->ph[k], inc;
        uint64_t inc64;
        int32_t side_sgn = (k == 0u) ? 0 : ((k & 1u) ? -1 : 1);
        if (dec && k) {
            d -= (d * (uint32_t)((dec * (int32_t)k) >> 2)) >> 15;
            V->dk[k] = (uint16_t)d;
        }
        if (!pg && !g0)
            continue;
        inc64 = (uint64_t)m->inc;
        if (k) {
            uint32_t rq = (k + 1u) * 1024u + ((uint32_t)QGAD_K2M1[k] * str_q12 >> 12);
            inc64 = (inc64 * rq) >> 10;
        }
        /* Check 64-bit inc64 before narrowing to uint32_t to prevent ultrasonic wraparound aliasing */
        if (inc64 >= QGAD_HI) {
            inc = QGAD_HI;
            g1 = 0;
        } else {
            inc = (uint32_t)inc64;
            g1 = mulq15(pg, (int32_t)(d >> 1));
            if (inc > QGAD_LO)
                g1 = (int32_t)(((uint32_t)g1 * ((QGAD_HI - inc) >> 19) * 234u) >> 16);
        }
        V->gp[k] = (int16_t)g1;
        if (!g0 && !g1) {
            if (inc64 < QGAD_HI)
                V->ph[k] = ph + inc * n;
            continue;
        }
        if (g0 == g1) {
            for (i = 0; i < n; i++) {
                int32_t ps;
                ph += inc;
                ps = (sine_i(ph) * g1) >> 15;
                acc[i] += ps;
                if (side_sgn)
                    side_acc[i] += (side_sgn > 0) ? (ps >> 2) : -(ps >> 2);
            }
        } else {
            int32_t gq = g0 << 5, dg = g1 - g0;
            for (i = 0; i < n; i++) {
                int32_t ps;
                ph += inc;
                gq += dg;
                ps = (sine_i(ph) * (gq >> 5)) >> 15;
                acc[i] += ps;
                if (side_sgn)
                    side_acc[i] += (side_sgn > 0) ? (ps >> 2) : -(ps >> 2);
            }
        }
        V->ph[k] = ph;
    }
    if (sub) {
        uint32_t inc = m->inc >> 1;
        for (i = 0; i < n; i++) {
            sph += inc;
            acc[i] += (sine_i(sph) * sub) >> 15;
        }
    }
    V->sub = sph;
    {
        int32_t *vside = ul_voice_side_ptr();
        for (i = 0; i < n; i++) {
            int32_t s = acc[i];
            int32_t ss = side_acc[i];
            if (drv) {
                s = softclip_adaa1(((s >> 2) * (drive >> 2)) >> 11, &V->adaa_drv);
                ss = clamp(((ss >> 2) * (drive >> 2)) >> 11, -32767, 32767);
            }
            s = softclip_adaa1(tsvf_lp(&flt, s >> 1, &ic1, &ic2) << 1, &V->adaa_out);
            ss = clamp(tsvf_lp(&flt, ss >> 1, &sic1, &sic2) << 1, -32767, 32767);
            {
                int32_t y = s - dcx + qgad_dc_pole(dcy);
                int32_t ys = ss - sdcx + qgad_dc_pole(sdcy);
                dcx = s;
                dcy = y;
                s = y;
                sdcx = ss;
                sdcy = ys;
                ss = ys;
            }
            out[i] += voice_amp(s, m, i);
            vside[i] = voice_amp(ss, m, i);
        }
        ul_voice_side_commit();
    }
    v->s[0] = ic1;
    v->s[1] = ic2;
    v->s[2] = dcx;
    v->s[3] = dcy;
    V->side_ic1 = sic1;
    V->side_ic2 = sic2;
    V->side_dcx = sdcx;
    V->side_dcy = sdcy;
}

static const preset_t QGAD_PRESETS[] = {
    /* name, {SPCT, TILT, DECY, STRC, CUT, RES, DRV, SUB}, {A D S R}, fenv, mono */
    {"DRAW ORGAN",  {  0, 64,  0,  0, 108, 10,  0,  0}, { 0, 64, 127, 45},   0, 0, FX( 0, 26,  8, 28), PAT(5)},
    {"GLASS BELL",  { 55, 78, 78, 42, 118, 14,  0,  0}, { 0, 72,  24, 66},   8, 0, FX( 0, 30, 26, 62), PAT(3)},
    {"PLUCK HARP",  { 44, 90, 56, 20, 110, 26, 22, 28}, { 0, 76,  14, 40},  18, 0, FX( 8, 20, 40, 34), PAT(3)},
    {"SOLAR PAD",   { 14, 54,  8, 12,  82, 24,  4, 12}, {52, 88, 120, 92},   0, 0, FX( 0, 52, 32, 84), PAT(5)},
    {"WARM KEYS",   { 24, 66, 58,  0, 100,  8,  2,  0}, { 0, 66,  40, 44},  20, 0, FX( 0, 16, 22, 32), PAT(3)},
    {"INHARMONIC",  { 62, 40, 48, 96,  92, 18, 10, 24}, { 0, 84,  18, 96},   6, 0, FX( 6, 34, 30, 88), PAT(7)},
    {"SUB ORGAN",   {  1, 44, 26,  0,  68, 30, 26, 92}, { 0, 58, 112, 30},   0, 1, FX(22,  0,  0,  8), PAT(2)},
    {"METAL CLANG",  {127, 96, 64, 74, 114, 40, 40, 26}, { 2, 70,  30, 58},  22, 0, FX(24, 12, 28, 44), PAT(1)},
    {"REED LEAD",   {  8, 92, 20, 30,  76, 44, 18, 20}, {18, 80, 100, 50},  35, 1, FX( 0, 18, 24, 30), PAT(6)},
    {"CHOIR HARM",  { 26, 30, 10, 74,  96, 12,  0,  0}, {60, 92, 116, 96}, -20, 0, FX( 0, 58, 36, 80), PAT(4)},
    {"CRYSTAL EP",  { 76, 84, 68, 16, 112, 12,  6, 18}, { 0, 70,  32, 52},  14, 0, FX( 0, 36, 24, 54), PAT(6)},
    {"HOLLOW FL",   {108, 48, 18,  4,  90, 16,  0,  0}, {24, 68, 108, 48},  10, 0, FX( 0, 24, 28, 56), PAT(4)},
    {"SAW STACK",   { 18, 82, 14,  6,  94, 28, 16, 36}, { 4, 64, 104, 42},  24, 0, FX( 6, 42, 16, 38), PAT(1)},
    {"TUBULAR",     { 58, 74, 82, 86, 120, 10,  4, 12}, { 0, 80,  16, 78},   4, 0, FX( 0, 22, 34, 72), PAT(7)},
    {"DARK BASS",   { 36, 32, 42,  0,  64, 36, 32, 96}, { 0, 54,  96, 24},  28, 1, FX(18,  0,  0, 10), PAT(2)},
    {"QUANTUM PAD",  { 92, 72, 24, 52,  88, 22,  8, 28}, {48, 84, 118, 88},  12, 0, FX( 4, 54, 42, 86), PAT(5)},
};

static const engine_t ENG_ADDTV = {
    .name = "ADDTV",
    .page_title = {"PARTIAL", "TONE"},
    .edit = {
        {"SPCT", F_PCT, 0, 127,   0, 0, 0},
        {"TILT", F_PCT, 0, 127,  64, 0, 0},
        {"DECY", F_PCT, 0, 127,   0, 0, 0},
        {"STRC", F_PCT, 0, 127,   0, 0, 0},
        {"CUT",  F_PCT, 0, 127, 110, 0, 0},
        {"RES",  F_PCT, 0, 127,   8, 0, 0},
        {"DRV",  F_PCT, 0, 127,   0, 0, 0},
        {"SUB",  F_PCT, 0, 127,   0, 0, 0},
    },
    .presets = QGAD_PRESETS,
    .npresets = NELEM(QGAD_PRESETS),
    .note_on = qgad_note_on,
    .render = qgad_render,
    .knob = {P_E0, P_E1, P_E4, P_E7},
    .block = qgad_block,
    .poly = NVOICE,
    .keep = 0x03,
    .mem = (uint16_t)sizeof(qgad_part_t),
};
