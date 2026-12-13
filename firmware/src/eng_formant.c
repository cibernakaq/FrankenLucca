/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* VOICE: formant oscillator, sung vowels from the keyboard. 4 voices.
 * After D. H. Klatt, "Software for a cascade/parallel formant synthesizer",
 * JASA 67 (1980): a glottal source (derivative of a Rosenberg (1971) pulse,
 * no DC) into four two-pole resonators in cascade, F1 -> F2 -> F3 -> F4.
 * Design follows klattsch by Tony Gies (MIT, design reference only, no code
 * copied). Formant data from Klatt (1980) and Hillenbrand et al. (1995).
 *
 *   source  rising half-sine while opening (Tp), falling quarter-sine while
 *           closing (Tn), 0 while closed; the closure step goes through blep()
 *   BUZZ    open quotient 0.9 .. 0.35 and a one-pole spectral tilt
 *   BREATH  noise, louder while the glottis is open, mixed before the
 *           resonators; at the top the voicing fades out (whisper)
 *   F1..F4  y = A x + B y1 + C y2, C = -r^2, B = 2 r cos(2 pi F / FS),
 *           A = 1 - B - C (unity gain at DC), Q30 coefficients per block;
 *           F4 is fixed at 3300 Hz and moves only with SHIFT / key tracking
 *   PRES    out = y + k (y - y[-1]), a first-difference shelf; k follows BUZZ
 *
 * Voice state: ph[0] glottal phase, ph[1..2] F4 y1 / y2, s[0..5] F1..F3
 * y1 / y2, s[6] tilt, s[7] TALK progress (Q24, bits 0..24) and the note's
 * random vowel (bits 25..31). Formant key tracking is fixed at 30 / 127. */
#define FMT_FOLOW 30
#define FMT_TALK_MASK 0x01FFFFFF

/* formants (Hz) of A E I O U: adult male means, Hillenbrand et al., JASA 97
 * (1995) (/a/ hod, /E/ head, /i/ heed, /o/ hoed, /u/ who'd); bandwidths (Hz)
 * in the range of Klatt (1980) and of measured vowel bandwidths */
static const uint16_t VOWEL_F[5][3] = {
    {768, 1333, 2522}, {580, 1799, 2605}, {342, 2322, 3000}, {497, 910, 2459}, {378, 997, 2343},
};
static const uint8_t VOWEL_B[5][3] = {
    {90, 100, 160}, {70, 100, 170}, {50, 120, 200}, {70, 80, 150}, {60, 80, 150},
};
/* 2^(k/12), Q16, k = 0..12 */
static const uint32_t SEMI_Q16[13] = {
    65536, 69433, 73562, 77936, 82570, 87480, 92682, 98193, 104032, 110218, 116772, 123715, 131072,
};

/* 2^(st16 / 192) in Q16 (st16 in 1/16 semitone), clamped to 1/16 .. 16.
 * Divisions by constants are written as multiplies: -Os keeps them as divides */
static uint32_t fmt_ratio(int32_t st16)
{
    int32_t o, k;
    uint32_t r;
    st16 = clamp(st16, -4 * 192, 4 * 192 - 1) + 4 * 192;   /* 0 .. 8 octaves */
    o = (st16 * 2731) >> 19;                            /* / 192, exact for 0 .. 1535 */
    k = st16 - o * 192;
    r = SEMI_Q16[k >> 4] + (((SEMI_Q16[(k >> 4) + 1] - SEMI_Q16[k >> 4]) * (uint32_t)(k & 15)) >> 4);
    return o >= 4 ? r << (o - 4) : r >> (4 - o);
}

/* the three formants of vowel position pos (0..127 << 8, A E I O U), Hz * 16 */
static void vowel_at(int32_t pos, int32_t *f, int32_t *b)
{
    int32_t x = (clamp(pos, 0, 127 << 8) * 33027) >> 20, i = x >> 8, fr = x & 255, j;   /* * 4 / 127 */
    if (i >= 4) {
        i = 3;
        fr = 256;
    }
    for (j = 0; j < 3; j++) {
        f[j] = (VOWEL_F[i][j] << 4) + (((VOWEL_F[i + 1][j] - VOWEL_F[i][j]) * fr) >> 4);
        b[j] = (VOWEL_B[i][j] << 4) + (((VOWEL_B[i + 1][j] - VOWEL_B[i][j]) * fr) >> 4);
    }
}

typedef struct { int32_t a, b, c; } fres_t;
#if FELUCCA_CPU2
/* breath noise: an xorshift for all a part's voices (one per part, as the two cores render parts at once) */
static int32_t formant_nz[NTRK] = {
    0x2545F491, 0x2545F491, 0x2545F491, 0x2545F491,
#if NTRK >= 8u
    0x2545F491, 0x2545F491, 0x2545F491, 0x2545F491,
#endif
};
#define FORMANT_NZ(t) formant_nz[C1_PI(t)]
#else
static int32_t formant_nz = 0x2545F491;                 /* breath noise, one xorshift for all voices (one core) */
#define FORMANT_NZ(t) formant_nz
#endif

/* Klatt resonator coefficients (Q30) for F, BW in Hz * 16 */
static void fres_coef(fres_t *r, uint32_t f16, uint32_t bw16)
{
    int32_t s = sine_i(f16 * 3044u);                    /* sin(pi F / FS), Q15 (2^32 / (2 FS) / 16) */
    int32_t x = (int32_t)(bw16 * 4781u);                /* pi BW / FS, Q30 (<= 0.2) */
    int32_t x2 = (int32_t)(((int64_t)x * x) >> 30), x3 = (int32_t)(((int64_t)x2 * x) >> 30);
    int32_t x4 = (int32_t)(((int64_t)x3 * x) >> 30);
    int32_t e = (1 << 30) - x + (x2 >> 1) - (int32_t)(((int64_t)x3 * 178956971) >> 30)   /* exp(-x): x^3 / 6, */
                + (int32_t)(((int64_t)x4 * 44739243) >> 30);                            /* x^4 / 24 */
    int32_t cs = (1 << 30) - 2 * s * s;                 /* cos(2 pi F / FS) = 1 - 2 sin^2, Q30 */
    r->b = (int32_t)(((int64_t)e * cs) >> 29);          /* 2 r cos */
    r->c = -(int32_t)(((int64_t)e * e) >> 30);          /* -r^2 */
    r->a = (1 << 30) - r->b - r->c;
}

#if FELUCCA_UNLEASHED
static int32_t formant_blp[NTRK];                       /* pink aspiration 1-pole state per part */
static uint16_t fmt_vph[NTRK][16];                      /* subtle per-voice vocal vibrato phase */
#endif

static void formant_note_on(track_t *t, voice_t *v)
{
    (void)t;
    v->s[7] = (int32_t)((noise32(&FORMANT_NZ(t)) >> 25) << 25);   /* TALK starts over; a random vowel (RAND) */
#if FELUCCA_UNLEASHED
    {
        uint32_t ti = C1_PI(t);
        uint32_t vi = (uint32_t)(v - t->v) & 15u;
        fmt_vph[ti][vi] = (uint16_t)(v->age * 17939u + vi * 8192u);
    }
#endif
    if (!v->env && !v->env_out) {                       /* a fresh voice (not a retrigger): from rest */
        uint32_t i;
        v->ph[0] = 0;                                   /* the opening starts at zero: no click */
        v->ph[1] = v->ph[2] = 0;
        for (i = 0; i < 7u; i++)
            v->s[i] = 0;
    }
}

static void formant_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    const int16_t *p = t->p;
    fres_t r1, r2, r3, r4;
    int32_t fa[3], ba[3], fb[3], bb[3], k, j, buzz, oq, tilt, gv, gn, og, ogk;
    uint32_t inc = m->inc, i, te, tp, rp, rn, ratio, bws, f0;
    uint32_t ph = v->ph[0];
    int32_t y1 = v->s[0], y2 = v->s[1], y3 = v->s[2], y4 = v->s[3], y5 = v->s[4], y6 = v->s[5];
    int32_t y7 = (int32_t)v->ph[1], y8 = (int32_t)v->ph[2], lp = v->s[6], nst = FORMANT_NZ(t);
#if FELUCCA_UNLEASHED
    uint32_t ti = C1_PI(t);
    int32_t blp = formant_blp[ti];
    {   /* subtle per-voice vocal vibrato (block-rate, zero loop cost; off on dry bass/talkbox) */
        uint32_t vi = (uint32_t)(v - t->v) & 15u;
        int32_t vdep = (p[P_E5] > 0 || p[P_E7] > 0) ? clamp(4 + (p[P_E7] >> 3) + (p[P_E5] >> 4), 4, 14) : 0;
        fmt_vph[ti][vi] = (uint16_t)(fmt_vph[ti][vi] + 235u + vi * 7u);
        if (vdep > 0) {
            int32_t vs = (sine_i((uint32_t)fmt_vph[ti][vi] << 16) * vdep) >> 15;
            inc = (uint32_t)clamp((int32_t)inc + (int32_t)(inc >> 12) * vs, 1024, 1 << 30);
        }
    }
#endif

    /* vowel: VOWEL -> VOWL2 over TALK after note-on; ENV / LFO -> FLT move both */
    k = 0;
    if (p[P_E2]) {
        uint32_t g = ((uint32_t)v->s[7] & FMT_TALK_MASK) + ENV_LIN[p[P_E2] & 127];
        g = g > (1u << 24) ? 1u << 24 : g;
        v->s[7] = (int32_t)(((uint32_t)v->s[7] & ~(uint32_t)FMT_TALK_MASK) | g);
        k = (int32_t)(g >> 9);                          /* Q15 */
        k = (k * (65536 - k)) >> 15;                    /* ease out: the mouth opens fast, then settles */
    }
    {   /* RAND: both vowels move towards this note's random vowel (0 = off, 127 = fully random) */
        int32_t rv = (int32_t)(((uint32_t)v->s[7] >> 25) << 8), v0 = p[P_E0] << 8, v1 = p[P_E1] << 8;
        v0 += ((rv - v0) * p[P_E7] * 258) >> 15;
        v1 += ((rv - v1) * p[P_E7] * 258) >> 15;
        vowel_at(v0 + m->cutoff, fa, ba);
        vowel_at(v1 + m->cutoff, fb, bb);
    }
    /* SHIFT (semitones) and FOLOW (key tracking around C4, fixed), one ratio for all four */
    ratio = fmt_ratio(p[P_E3] * 16 + ((FMT_FOLOW * (v->pitch_cur - 60 * 16) * 516) >> 16));   /* FOLOW / 127 */
    bws = fmt_ratio((64 - p[P_E6]) * 4);                /* Q: bandwidth x2.5 .. x0.4 */
    f0 = (uint32_t)(((uint64_t)inc * 705600u) >> 32);   /* F0 in Hz * 16 */
    for (j = 0; j < 3; j++) {
        int32_t f = fa[j] + (((fb[j] - fa[j]) * k) >> 15), b = ba[j] + (((bb[j] - ba[j]) * k) >> 15);
        f = (int32_t)(((int64_t)f * ratio) >> 16);
        b = (int32_t)(((((int64_t)b * ratio) >> 16) * bws) >> 16);
        if (j == 0 && (uint32_t)f < f0 + (f0 >> 4) && f > 0) {   /* sung high: F1 follows F0 (sopranos do), */
            b = (int32_t)(((int64_t)b * (int32_t)(f0 + (f0 >> 4))) / f);   /* same Q: no boom on the fundamental */
            f = (int32_t)(f0 + (f0 >> 4));
        }
        fa[j] = clamp(f, 60 * 16, 7000 * 16);
        ba[j] = clamp(b, 20 * 16, 1500 * 16);
    }
    fres_coef(&r1, (uint32_t)fa[0], (uint32_t)ba[0]);
    fres_coef(&r2, (uint32_t)fa[1], (uint32_t)ba[1]);
    fres_coef(&r3, (uint32_t)fa[2], (uint32_t)ba[2]);
    fres_coef(&r4, (uint32_t)clamp((int32_t)((3300u * 16u * (uint64_t)ratio) >> 16), 60 * 16, 7000 * 16),
              (uint32_t)clamp((int32_t)((((250u * 16u * (uint64_t)ratio) >> 16) * bws) >> 16), 20 * 16, 1500 * 16));

    /* source: BUZZ (+ SHP modulation, + velocity) -> open quotient and tilt */
    buzz = clamp((p[P_E4] << 8) + m->shape - (64 << 8) + (v->vel - 96) * 40, 0, 127 << 8);
    oq = 58982 - ((buzz * 284) >> 8);                   /* Q16: 0.90 .. 0.35 */
#if FELUCCA_UNLEASHED
    {
        int32_t bz = buzz >> 8;
        /* Quadratic glottal tilt: velvety warm choir at low BUZZ, crisp bite at high BUZZ */
        tilt = clamp(850 + ((bz * bz * 14) >> 4), 850, 15000);
        te = (uint32_t)oq << 16;
        tp = (te >> 8) * 166u;
        rp = (1u << 30) / ((tp >> 16) | 1u);
        rn = (1u << 30) / (((te - tp) >> 16) | 1u);
        gv = p[P_E5] >= 116 ? 0
           : clamp(32767 - p[P_E5] * p[P_E5] * 2 - (p[P_E5] > 90 ? (p[P_E5] - 90) * 320 : 0), 0, 32767);
        gn = p[P_E5] * (gv ? 258 : 340);
        og = 6300 - ((p[P_E6] - 64) * 10) + ((64 - bz) * 8);
        og = clamp(og, 5000, 8200);
        /* Compensate cascade F1 rolloff on closed vowels (IY / OO) so F2/F3 balance evenly */
        og = (int32_t)(((int64_t)og * (32768 + clamp((768 * 16 - fa[0]) >> 1, -4000, 10000))) >> 15);
        og = (int32_t)(((int64_t)og * fmt_ratio((60 * 16 - v->pitch_cur) / 4)) >> 16);
        ogk = (og >> 2) * (4 + (buzz >> 11));           /* presence k = 1.0 .. 4.75 (F2/F3 vocal formants) */
        if (fa[0] < 600 * 16)
            ogk += (ogk * clamp((600 * 16 - fa[0]) >> 8, 0, 20)) >> 5;
    }
#else
    tilt = 2500 + ((buzz * 109) >> 8);                  /* one-pole coefficient Q14: dark .. open */
    te = (uint32_t)oq << 16;                            /* closure (end of the open phase) */
    tp = (te >> 8) * 166u;                              /* opening: 65 % of it, closing 35 % */
    rp = (1u << 30) / ((tp >> 16) | 1u);
    rn = (1u << 30) / (((te - tp) >> 16) | 1u);
    gv = 32767 - p[P_E5] * p[P_E5] * 2;                 /* BREATH: voicing fades at the top */
    gn = p[P_E5] * 258;                                 /* noise: Q15, up to 1.0 */
    og = 13000 - ((p[P_E6] - 64) * 50);                 /* output: narrower bands ring louder */
    og = (int32_t)(((int64_t)og * fmt_ratio((60 * 16 - v->pitch_cur) / 4)) >> 16);   /* 1.5 dB / oct: low notes are sparse pulses */
    ogk = (og >> 2) * (4 + (buzz >> 10));               /* presence k = 1 .. 4.9 */
#endif

    for (i = 0; i < n; i++) {
        int32_t e, x, a, s;
        if (ph < tp)                                    /* opening: + sin(pi u) * Tn / Tp */
            e = (sine_i(((ph >> 16) * rp) << 1) * 17644) >> 15;
        else if (ph < te)                               /* closing: - sin(pi / 2 u) */
            e = -sine_i(((ph - tp) >> 16) * rn);
        else
            e = 0;
        e += blep(ph - te, inc) >> 1;                   /* the closure step, band-limited */
        lp += ((e - lp) * tilt) >> 14;
        x = (lp * gv) >> 15;
        if (gn) {
            int32_t nz = (((int32_t)(noise32(&nst) >> 16) - 32768) * gn) >> 15;
#if FELUCCA_UNLEASHED
            blp += (nz - blp) >> 1;                     /* pink-tilted aspiration (~4.8 kHz 1-pole) */
            x += ph < te ? blp : blp >> 1;
#else
            x += ph < te ? nz : nz >> 1;                /* aspiration follows the glottal opening */
#endif
        }
        /* F1 -> F2 -> F3 -> F4, Q30, rounded; the signal x 64 inside: the rounding
         * dead band of F1 (+-0.5 / A, ~340 at 270 Hz) stays below 6 LSB */
        a = (int32_t)(((int64_t)r1.a * (x << 6) + (int64_t)r1.b * y1 + (int64_t)r1.c * y2 + (1 << 29)) >> 30);
        y2 = y1;
        y1 = a;
        a = (int32_t)(((int64_t)r2.a * a + (int64_t)r2.b * y3 + (int64_t)r2.c * y4 + (1 << 29)) >> 30);
        y4 = y3;
        y3 = a;
        a = (int32_t)(((int64_t)r3.a * a + (int64_t)r3.b * y5 + (int64_t)r3.c * y6 + (1 << 29)) >> 30);
        y6 = y5;
        y5 = a;
        a = (int32_t)(((int64_t)r4.a * a + (int64_t)r4.b * y7 + (int64_t)r4.c * y8 + (1 << 29)) >> 30);
        y8 = y7;
        y7 = clamp(a, -(1 << 28), 1 << 28);             /* int32 state stays far from overflow */
#if FELUCCA_UNLEASHED
        s = soft_knee(clamp((int32_t)(((int64_t)y7 * og + (int64_t)(y7 - y8) * ogk) >> 21), -200000, 200000), 17500);
#else
        s = soft_knee(clamp((int32_t)(((int64_t)y7 * og + (int64_t)(y7 - y8) * ogk) >> 21), -200000, 200000), 24000);
#endif
        ph += inc;
        out[i] += voice_amp(s, m, i) << 1;
    }
    v->ph[0] = ph;
    v->ph[1] = (uint32_t)y7;
    v->ph[2] = (uint32_t)y8;
    FORMANT_NZ(t) = nst;
    v->s[0] = y1;
    v->s[1] = y2;
    v->s[2] = y3;
    v->s[3] = y4;
    v->s[4] = y5;
    v->s[5] = y6;
    v->s[6] = lp;
#if FELUCCA_UNLEASHED
    formant_blp[ti] = blp;
#endif
}

static const preset_t FORMANT_PRESETS[] = {
    /* VOWEL VOWL2 TALK SHIFT | BUZZ BREATH Q RAND */
#if FELUCCA_UNLEASHED
    {"CHOIR AAH",   {  0,  12,  76,  0,  54,  22, 74, 8}, {44, 90, 118, 86}, 0, 0, FX(0, 62, 16, 78), PAT(5)},
    {"VOX LEAD",    { 28,   4,  68,  2,  78,  10, 82, 0}, { 6, 72, 112, 48}, 0, 1, FX(0, 20, 38, 42), PAT(4)},
    {"WOW BASS",    {112,   4,  74, -2,  94,   0, 88, 0}, { 0, 74,  82, 28}, 0, 1, FX(10, 0, 10, 14), PAT(8)},
    {"WHISPER",     {  4,  96,  88,  3,  48, 122, 66, 12},{36, 90, 114, 84}, 0, 0, FX(0, 44, 28, 72), PAT(5)},
    {"CHOIR OOH",   {127, 116,  76,  0,  46,  20, 72, 6}, {44, 90, 118, 88}, 0, 0, FX(0, 60, 16, 78), PAT(5)},
    {"SOUL OOH",    { 98, 122,  76,  1,  60,  22, 76, 0}, {30, 88, 118, 76}, 0, 0, FX(0, 46, 22, 68), PAT(5)},
    {"MALE CHOIR",  {  6,  94,  82, -3,  64,  16, 74, 10},{46, 90, 118, 88}, 0, 0, FX(0, 56, 14, 74), PAT(5)},
    {"FEMALE AAH",  {  2,  16,  74,  3,  56,  26, 78, 8}, {40, 90, 118, 88}, 0, 0, FX(0, 62, 18, 78), PAT(5)},
    {"BOY CHOIR",   { 24,   6,  78,  6,  50,  14, 80, 6}, {38, 90, 118, 88}, 0, 0, FX(0, 58, 18, 76), PAT(5)},
    {"CHOIR OH",    { 92,  98,  72,  0,  54,  18, 76, 6}, {44, 90, 118, 88}, 0, 0, FX(0, 58, 16, 76), PAT(5)},
    {"BASSO AAH",   {  4,  92,  78, -4,  76,  12, 76, 4}, {36, 90, 120, 78}, 0, 0, FX(0, 42, 12, 66), PAT(5)},
    {"SYNTH CHOIR", { 22,  54,  82,  0,  82,  10, 86, 4}, {34, 90, 118, 82}, 0, 0, FX(4, 76, 24, 68), PAT(5)},
    {"CHOIR EH",    { 34,  42,  72,  0,  56,  20, 78, 6}, {42, 90, 118, 86}, 0, 0, FX(0, 58, 16, 74), PAT(5)},
    {"DARK CHOIR",  { 96, 124,  86, -3,  38,  20, 68, 10},{50, 90, 118, 92}, 0, 0, FX(0, 52, 20, 82), PAT(5)},
    {"CHANT",       {116,  94,  84, -3,  64,  16, 76, 0}, {34, 90, 120, 78}, 0, 0, FX(0, 28, 22, 86), PAT(5)},
    {"ANGEL CHOIR", { 60,  38,  92,  5,  48,  36, 82, 8}, {52, 90, 118, 96}, 0, 0, FX(0, 70, 28, 88), PAT(5)},
    {"BREATHY AAH", {  2,  14,  74,  2,  46,  64, 72, 4}, {38, 90, 116, 84}, 0, 0, FX(0, 50, 20, 74), PAT(5)},
    {"HUMMING",     {127, 125,   0, -3,  28,   6, 62, 0}, {34, 90, 120, 68}, 0, 0, FX(0, 26, 12, 54), PAT(5)},
    {"VOX PAD",     {  8,  98,  92,  0,  56,  24, 76, 8}, {48, 90, 118, 86}, 0, 0, FX(0, 66, 26, 80), PAT(5)},
    {"VOX HUMANA",  { 26,  18,  76,  0,  74,  12, 84, 4}, {24, 90, 118, 64}, 0, 0, FX(0, 82, 20, 68), PAT(5)},
    {"AAH OOH PAD", {  0, 127,  94,  0,  54,  20, 76, 0}, {46, 90, 118, 88}, 0, 0, FX(0, 62, 24, 78), PAT(5)},
    {"EEH PAD",     { 64,  58,  74,  1,  64,  18, 80, 6}, {44, 90, 118, 88}, 0, 0, FX(0, 60, 22, 76), PAT(5)},
    {"VOCODER PAD", { 32,  64,  84,  0,  96,   6, 92, 0}, {28, 90, 118, 60}, 0, 0, FX(6, 56, 28, 62), PAT(5)},
    {"ALTO AAH",    {  2,  10,  68,  2,  58,  18, 76, 0}, {18, 70, 120, 44}, 0, 1, FX(0, 24, 24, 54), PAT(4)},
    {"OH LEAD",     { 95,  88,  68,  2,  62,  14, 80, 0}, {14, 70, 118, 42}, 0, 1, FX(0, 22, 32, 46), PAT(4)},
    {"AAH LEAD",    {  0,   8,  64,  0,  78,  10, 80, 0}, { 4, 70, 115, 40}, 0, 1, FX(0, 18, 36, 44), PAT(4)},
    {"OOH LEAD",    {126, 118,  66,  0,  56,  14, 78, 0}, {10, 70, 118, 42}, 0, 1, FX(0, 20, 32, 46), PAT(4)},
    {"WAH LEAD",    {124,   2,  68,  0,  88,   6, 90, 0}, { 4, 70, 115, 34}, 0, 1, FX(6, 16, 36, 36), PAT(4)},
    {"TALKBOX",     { 96,  24,  76,  1, 100,   4, 92, 0}, { 2, 72, 112, 36}, 0, 1, FX(16, 12, 28, 30), PAT(1)},
    {"BUZZ LEAD",   { 26,  62,  70,  0, 110,   0, 96, 0}, { 0, 64, 112, 26}, 0, 1, FX(14, 16, 30, 32), PAT(1)},
    {"VOWEL LEAD",  { 64,   4,  74,  0,  76,  10, 84, 0}, { 6, 70, 115, 36}, 0, 1, FX(0, 24, 36, 44), PAT(4)},
    {"UH BASS",     {118, 127,  64, -3,  88,   0, 84, 0}, { 0, 70,  92, 26}, 0, 1, FX(8,  0,  8, 12), PAT(8)},
    {"BARITONE",    {  8,  94,  74, -3,  68,  14, 74, 4}, {26, 88, 120, 62}, 0, 0, FX(0, 36, 18, 62), PAT(5)},
    {"CONTRALTO",   { 96,  10,  76, -1,  58,  22, 72, 6}, {34, 90, 120, 72}, 0, 0, FX(0, 48, 22, 70), PAT(5)},
    {"GREGO DEEP",  {102, 122,  84, -5,  48,  18, 70, 4}, {48, 92, 122, 86}, 0, 0, FX(0, 44, 28, 90), PAT(5)},
    {"SPECTRAL",    { 62, 118,  90,  4,  42,  78, 92, 14},{48, 94, 118, 92}, 0, 0, FX(0, 64, 38, 88), PAT(5)},
    {"GORILLA",     {114,  12,  66,-10, 108,  42, 64, 8}, { 4, 78, 110, 38}, 0, 1, FX(8, 14, 14, 40), PAT(8)},
    {"ALIEN VOX",   { 34,  76,  86,  7,  88,  34, 96, 56},{16, 84, 114, 62}, 0, 0, FX(4, 48, 42, 72), PAT(3)},
#else
    {"CHOIR AAH", {0, 0, 0, 0, 40, 22, 60, 0}, {85, 90, 115, 95}, 0, 0, FX(0, 70, 15, 90), PAT(5)},
    {"VOX LEAD", {32, 0, 0, 2, 90, 8, 72, 0}, {6, 70, 105, 55}, 0, 1, FX(0, 20, 45, 40), PAT(4)},
    {"WOW BASS", {95, 0, 68, 0, 100, 0, 80, 0}, {0, 70, 70, 30}, 0, 1, FX(10, 0, 10, 10), PAT(8)},
    {"WHISPER", {0, 95, 88, 3, 50, 120, 50, 0}, {50, 90, 110, 90}, 0, 0, FX(0, 40, 30, 70), PAT(5)},
#endif
};

static const engine_t ENG_FORMANT = {
    .name = "VOICE",
    .page_title = {"VOWL", "TONE"},
    .edit = {
        {"VOWL", F_INT, 0, 127, 0, 0, 0},
        {"VOWL2", F_INT, 0, 127, 64, 0, 0},
        {"TALK", F_TIME, 0, 127, 0, 0, 0},
        {"SHIFT", F_SEMI, -12, 12, 0, 0, 0},
        {"BUZZ", F_PCT, 0, 127, 64, 0, 0},
        {"BRTH", F_PCT, 0, 127, 10, 0, 0},
        {"Q", F_PCT, 0, 127, 64, 0, 0},
        {"RAND", F_PCT, 0, 127, 0, 0, 0},
    },
    .presets = FORMANT_PRESETS,
    .npresets = NELEM(FORMANT_PRESETS),
    .note_on = formant_note_on,
    .render = formant_render,
    .knob = {P_E0, P_E4, P_E5, P_E2},
#if FELUCCA_UNLEASHED
    .poly = 16,
#else
    .poly = 4,
#endif
};
