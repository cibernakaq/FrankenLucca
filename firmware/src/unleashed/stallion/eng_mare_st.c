/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Eberon Limited (John Gorman / Stallion), Felucca Unleashed Contributors
 * Ported to Felucca Unleashed (#45 MARE, 16 voices + stereo dual-ladder + 4-VCO paraphonic mode).
 *
 * Moog Matriarch inspired semi-modular voice:
 *   - Continuous morphing VCOs: TRI (0) -> SAW (42) -> SQR (85) -> 5% PULSE (127), up to 4 VCOs
 *   - Hard Sync (band-limited polyBLEP) & linear audio-rate FM between VCO 2 and VCO 1
 *   - Dual 4-pole Zavalishin TPT transistor ladders in STER, PARA, SERI, SPLT (+Noise variants)
 *     with SPACE stereo cutoff offset, automatic L/R energy balancing, and stereo side hook in fx.c
 *   - Paraphonic chord-sharing across active VCOs in LEGATO voice mode + AC-coupled analog path. */
#ifndef UNLEASHED_STALLION_MARE_C
#define UNLEASHED_STALLION_MARE_C

#define MAR_MAX_V 16u
#define MAR_VOFF (-25)
#define MAR_SATB 12000
#define MAR_AC_K 96
#define MAR_AP_C (-30515)

enum { MTW_TRI = 0, MTW_SAW = 42, MTW_SQR = 85, MTW_PLS = 127 };
enum { MTM_ST, MTM_PAR, MTM_SER, MTM_STN, MTM_PARN, MTM_SERN, MTM_SPLT, MTM_SPLN };
enum { MTF_ST, MTF_PAR, MTF_SER, MTF_SPL };
enum { MWK_TRI, MWK_TS, MWK_SAW, MWK_SS, MWK_PLS };

static const char *const N_MTWAVE[] = {"TRI", "T>SAW", "SAW", "S>SQR", "SQR", "S>PLS", "PLS", 0};
static const char *const N_MTM[] = {"STER", "PARA", "SERI", "STR+N", "PAR+N", "SER+N", "SPLT", "SPL+N"};
static const struct { uint8_t fil, nz; } MTM_DEC[8] = {
    {MTF_ST, 0}, {MTF_PAR, 0}, {MTF_SER, 0}, {MTF_ST, 1},
    {MTF_PAR, 1}, {MTF_SER, 1}, {MTF_SPL, 0}, {MTF_SPL, 1},
};

static const param_desc_t MAR_FM   = {"FM",    F_INT, -64, 63, 0, 0, 0};
static const param_desc_t MAR_SYFM = {"SY/FM", F_INT, -64, 63, 0, 0, 0};
static const param_desc_t MAR_SYNC = {"SYNC",  F_INT, -64, 63, 0, 0, 0};

static const param_desc_t *mare_desc(const track_t *t, uint32_t k)
{
    return k == 3u ? (t->p[P_E3] < 0 ? &MAR_FM : t->p[P_E3] > 0 ? &MAR_SYNC : &MAR_SYFM) : 0;
}

typedef struct {
    uint32_t ph[MAR_MAX_V][2];       /* VCO 3, VCO 4 phases */
    int32_t  fs[MAR_MAX_V][4];       /* [0..1] delayed sync samples, [2..3] L/R energy trackers */
    int32_t  bx[MAR_MAX_V];          /* L/R cross-energy tracker */
    int32_t  ac[MAR_MAX_V][3];       /* AC coupling + 500 Hz all-pass state */
    int16_t  bg[MAR_MAX_V][3];       /* stereo balance gain/mix ramp state */
    adaa1_q15_t adaa[MAR_MAX_V][4];  /* ADAA1 anti-aliased saturation: [0..1] pre-filter, [2..3] post-filter */
    uint32_t clk;                    /* block clock for independent analog VCO drift */
    int32_t  pq[4];                  /* paraphonic per-VCO pitch (1/4096 st) */
    int32_t  gs[4];                  /* paraphonic TIME glide step */
    uint8_t  pn[4];                  /* paraphonic target notes */
    uint8_t  pk, pnk;
} mar_part_t;

ENG_MEM_FITS("MARE", sizeof(mar_part_t));

/* Stereo side output buffer mixed into L/R in fx.c alongside ens_side */
static int32_t mare_side[NPART][CTL];
static uint8_t mare_sd[NPART];

/* Per-preset authentic 3rd/4th VCO intervals matching Stallion's Matriarch patch bank (-25 = OFF) */
static const int8_t MARE_V34[43][2] = {
    {MAR_VOFF, MAR_VOFF}, /*  0 INIT */
    {-12,       7},       /*  1 HANGING RIFF */
    {  0,      24},       /*  2 RIFF ECHOES */
    { 12,      24},       /*  3 PEDAL SEQ */
    {-12,      24},       /*  4 FAT HUG PAD */
    {-12,      24},       /*  5 SPACE DRIFT */
    {-12,       7},       /*  6 GLIDE STRING */
    {-12,      24},       /*  7 HIGH SWITCH */
    {MAR_VOFF, MAR_VOFF}, /*  8 SPLIT CHORDS */
    {-12,      24},       /*  9 TRAVEL PARA */
    {MAR_VOFF, 24},       /* 10 SLOW BLOOM */
    {-12,      MAR_VOFF}, /* 11 PWM LEAD */
    {-12,      MAR_VOFF}, /* 12 SQUARE LEAD */
    {  0,      12},       /* 13 SPACE SEQ */
    {-12,      24},       /* 14 SHRED LEAD */
    { 12,      24},       /* 15 SWITCH SEQ */
    {-12,      19},       /* 16 FIFTH PEDAL */
    {MAR_VOFF, MAR_VOFF}, /* 17 RUBBER BASS */
    {-12,      MAR_VOFF}, /* 18 PIPE BASS */
    {MAR_VOFF, MAR_VOFF}, /* 19 STACK BASS */
    {MAR_VOFF, MAR_VOFF}, /* 20 SWEEP BASS */
    {-12,      MAR_VOFF}, /* 21 PARA BASS */
    {-12,      MAR_VOFF}, /* 22 FIFTH SEQ */
    {-12,      24},       /* 23 BRASS SWELL */
    {-12,      MAR_VOFF}, /* 24 BERLIN SEQ */
    {-12,      24},       /* 25 PARA BRASS */
    {-12,     -12},       /* 26 WIDE PEDAL */
    {-12,      24},       /* 27 WHEEL KEYS */
    {-12,      24},       /* 28 BENDY ORGAN */
    {MAR_VOFF, MAR_VOFF}, /* 29 SPACE STRING */
    {-12,      12},       /* 30 VOYAGE PLUCK */
    {-12,      24},       /* 31 DARK CHORDS */
    {MAR_VOFF, MAR_VOFF}, /* 32 MARE TAPE RETRO */
    /* 33..42 (+10): Matriarch / Memorymoog Classics */
    {-12,      12},       /* 33 MATRIARCH 4-VCO */
    {  0,       7},       /* 34 MEMORYMOOG BRASS */
    {-12,      24},       /* 35 MEMORYMOOG STRINGS */
    { 12,      19},       /* 36 PARAPHONIC ORGAN */
    {-12,      MAR_VOFF}, /* 37 LADDER STEREO BS */
    {  7,      24},       /* 38 SERI-DUAL LEAD */
    {-12,       0},       /* 39 ANALOG CHOIR PAD */
    { 12,      24},       /* 40 SYNC PARAPHONIC */
    {-12,      12},       /* 41 MATRIARCH PLUCK */
    {-12,     -24},       /* 42 SUB MONOLITH 4X */
};

static inline void mare_get_v34(const track_t *t, int32_t *v3, int32_t *v4)
{
    uint32_t pi = t->preset;
    if (pi < (uint32_t)NELEM(MARE_V34)) {
        *v3 = MARE_V34[pi][0];
        *v4 = MARE_V34[pi][1];
    } else {
        *v3 = *v4 = MAR_VOFF;
    }
}

static inline mar_part_t *mar_arena(track_t *t)
{
    uint32_t p = (uint32_t)(t - trk);
    return p < NPART ? (mar_part_t *)ENG_MEM(p) : 0;
}

static uint32_t mar_instep(const voice_t *v, uint32_t p1, int32_t iv)
{
    iv = clamp(iv, -24, 24);
    return iv ? st_uni_turns(p1, v->pitch16, iv * 16) + 0x20000000u : p1;
}

static void mare_note_on(track_t *t, voice_t *v)
{
    uint32_t k;
    mar_part_t *A = mar_arena(t);
    int32_t v3, v4;
    mare_get_v34(t, &v3, &v4);
    if (v->env < (1 << 17)) {
        for (k = 0; k < 8u; k++)
            v->s[k] = 0;
        if (!v->ph[2]) {
            v->ph[2] = 0x6A09E667u + v->note * 2654435761u;
            v->ph[0] = v->ph[2] * 2246822519u;
        }
        v->ph[1] = mar_instep(v, v->ph[0], t->p[P_E3] > 0 ? 0 : t->p[P_E1]);
        if (A) {
            uint32_t vi = (uint32_t)(v - t->v) % MAR_MAX_V;
            A->fs[vi][0] = A->fs[vi][1] = A->fs[vi][2] = A->fs[vi][3] = 0;
            A->bx[vi] = 0;
            A->ph[vi][0] = mar_instep(v, v->ph[0], v3 > MAR_VOFF ? v3 : 0);
            A->ph[vi][1] = mar_instep(v, v->ph[0], v4 > MAR_VOFF ? v4 : 0);
            A->ac[vi][0] = A->ac[vi][1] = A->ac[vi][2] = 0;
            A->bg[vi][0] = A->bg[vi][1] = 256;
            A->bg[vi][2] = 0;
            A->adaa[vi][0].x1 = 0; A->adaa[vi][0].F1 = 0;
            A->adaa[vi][1].x1 = 0; A->adaa[vi][1].F1 = 0;
            A->adaa[vi][2].x1 = 0; A->adaa[vi][2].F1 = 0;
            A->adaa[vi][3].x1 = 0; A->adaa[vi][3].F1 = 0;
        }
    }
}

typedef struct { uint32_t kind, pw; int32_t f, g; } mtw_t;

static inline void mtw_set(mtw_t *w, int32_t pos)
{
    pos = clamp(pos, 0, 127 << 8);
    w->pw = 0x80000000u + 0x00F00000u; /* subtle warm analog skew */
    w->g = 1024;
    if (pos < (MTW_SAW << 8)) {
        w->f = pos * 1024 / (MTW_SAW << 8);
        w->kind = w->f ? MWK_TS : MWK_TRI;
    } else if (pos < (MTW_SQR << 8)) {
        w->f = (pos - (MTW_SAW << 8)) * 1024 / ((MTW_SQR - MTW_SAW) << 8);
        w->kind = w->f ? MWK_SS : MWK_SAW;
    } else {
        w->f = (pos - (MTW_SQR << 8)) * 1024 / ((MTW_PLS - MTW_SQR) << 8);
        w->kind = MWK_PLS;
        w->pw = 0x80000000u - (uint32_t)w->f * 1887437u;
    }
}

static inline int32_t mtw_ts(uint32_t ph, uint32_t inc, int32_t f)
{
    int32_t b = st_osc_tri_bl(ph, inc);
    return b + (((osc_saw(ph, inc) - b) * f) >> 10);
}

static int32_t mtw_osc(const mtw_t *w, uint32_t ph, uint32_t inc)
{
    switch (w->kind) {
    case MWK_TRI: return st_osc_tri_bl(ph, inc);
    case MWK_TS:  return mtw_ts(ph, inc, w->f);
    case MWK_SAW: return osc_saw(ph, inc);
    case MWK_SS:  return ((osc_saw(ph, inc) - ((osc_saw(ph + w->pw, inc) * w->f) >> 10)) * w->g) >> 10;
    default:      return ((osc_saw(ph, inc) - osc_saw(ph + w->pw, inc)) * w->g) >> 10;
    }
}

static inline int32_t mtw_naive(const mtw_t *w, uint32_t ph)
{
    int32_t a = (int32_t)(ph >> 16) - 32768, b;
    switch (w->kind) {
    case MWK_TRI:
    case MWK_TS:
        b = ul_osc_tri_blamp(ph, 0u);
        return b + (((a - b) * w->f) >> 10);
    case MWK_SAW:
    case MWK_SS:
        return ((a - ((((int32_t)((ph + w->pw) >> 16) - 32768) * w->f) >> 10)) * w->g) >> 10;
    default:
        return ((a - ((int32_t)((ph + w->pw) >> 16) - 32768)) * w->g) >> 10;
    }
}

static inline uint32_t mar_fminc(uint32_t inc, int32_t y, int32_t fmd)
{
    int64_t d = (int64_t)inc + (((int64_t)inc * y * fmd) >> 26);
    return d < 0 ? 0u : d > 0x60000000 ? 0x60000000u : (uint32_t)d;
}

#define MTV_LOOP(WAVE) \
    if (!fm) \
        for (i = 0; i < n; i++) { const uint32_t inc = inc0; ph += inc; y[i] = (WAVE); } \
    else \
        for (i = 0; i < n; i++) { const uint32_t inc = mar_fminc(inc0, fm[i], fmd); ph += inc; y[i] = (WAVE); } \
    break

static void mar_vco(const mtw_t *w, uint32_t *php, uint32_t inc0, int32_t *y, uint32_t n,
                    const int32_t *fm, int32_t fmd)
{
    uint32_t i, ph = *php, pw = w->pw;
    int32_t f = w->f, g = w->g;
    switch (w->kind) {
    case MWK_TRI: MTV_LOOP(st_osc_tri_bl(ph, inc));
    case MWK_TS:  MTV_LOOP(mtw_ts(ph, inc, f));
    case MWK_SAW: MTV_LOOP(osc_saw(ph, inc));
    case MWK_SS:  MTV_LOOP(((osc_saw(ph, inc) - ((osc_saw(ph + pw, inc) * f) >> 10)) * g) >> 10);
    default:      MTV_LOOP(((osc_saw(ph, inc) - osc_saw(ph + pw, inc)) * g) >> 10);
    }
    *php = ph;
}
#undef MTV_LOOP

static void mar_vco_sync(const mtw_t *w, uint32_t ph1, uint32_t inc1, uint32_t *php, uint32_t inc,
                         int32_t *y, uint32_t n, int32_t *prev)
{
    uint32_t i, ph = *php;
    for (i = 0; i < n; i++) {
        uint32_t old1 = ph1;
        int32_t corr = 0;
        ph1 += inc1;
        ph += inc;
        if (ph1 < old1 && inc1 >= 4096u) {
            uint32_t q12 = ph1 / (inc1 >> 12), at;
            int32_t h, tq, b;
            q12 = q12 > 4095u ? 4095u : q12;
            at = ph - (inc >> 12) * q12;
            ph = (inc >> 12) * q12;
            h = mtw_naive(w, 0) - mtw_naive(w, at);
            tq = (int32_t)(q12 << 3);
            b = 32768 - tq;
            corr = -((((b * b) >> 16) * h) >> 15);
            if (i)
                y[i - 1] += (((tq * tq) >> 16) * h) >> 15;
            else
                *prev += (((tq * tq) >> 16) * h) >> 16;
        }
        y[i] = mtw_osc(w, ph, inc) + corr;
    }
    *php = ph;
}

typedef struct { int32_t G, H, G4, kinv, k; } mtl_t;

static inline void mtl_coef(mtl_t *c, int32_t cut, int32_t res)
{
    st_ladder_t l;
    st_ladder_coef(&l, cut, res);
    c->G = l.G;
    c->H = l.H;
    c->G4 = l.G4;
    c->k = l.k;
    c->kinv = (int32_t)(((uint32_t)l.k * (uint32_t)l.inv) >> 12);
}

static inline int32_t mar_mul16(int32_t a, int32_t b)
{
    return (int32_t)(((int64_t)a * b) >> 16);
}

static inline int32_t mar_pole(int32_t G, int32_t x, int32_t *s)
{
    int32_t v = (int32_t)(((int64_t)G * (x - *s)) >> 16), y = v + *s;
    *s = y + v;
    return y;
}

static inline int32_t mar_u(const mtl_t *c, int32_t in, const int32_t *s)
{
    int32_t S = mar_mul16(c->G, mar_mul16(c->G, mar_mul16(c->G, s[0]) + s[1]) + s[2]) + s[3], q;
    int64_t u = in - (((int64_t)(mar_mul16(c->G4, in) + mar_mul16(c->H, S)) * c->kinv) >> 16);
    q = (int32_t)(u >> 12);
    if (q <= -65536 || q >= 65536)
        return softclip(q < 0 ? -65536 : 65536) << 12;
    {
        int32_t y0 = softclip(q);
        int32_t y1 = softclip(q + 1);
        int32_t frac = (int32_t)u & 4095;
        return (y0 << 12) + (y1 - y0) * frac;
    }
}

static void mar_lp(const mtl_t *c, const int32_t *x, int32_t *y, uint32_t n, int32_t *s)
{
    int32_t G = c->G, k = c->k, st[4] = {s[0], s[1], s[2], s[3]};
    uint32_t i;
    for (i = 0; i < n; i++) {
        int32_t in = clamp(x[i], -131072, 131072) << 11;
        in += (int32_t)(((int64_t)in * k) >> 15);
        in = mar_pole(G, mar_pole(G, mar_pole(G, mar_u(c, in, st), st), st + 1), st + 2);
        y[i] = (mar_pole(G, in, st + 3) + 1024) >> 11;
    }
    s[0] = st[0]; s[1] = st[1]; s[2] = st[2]; s[3] = st[3];
}

static void mar_hp(const mtl_t *c, const int32_t *x, int32_t *y, uint32_t n, int32_t *s)
{
    int32_t G = c->G, st[4] = {s[0], s[1], s[2], s[3]};
    uint32_t i;
    for (i = 0; i < n; i++) {
        int32_t uq = mar_u(c, clamp(x[i], -131072, 131072) << 11, st);
        int32_t h = (uq + 1024) >> 11;
        uq = mar_pole(G, uq, st);     h -= 4 * ((uq + 1024) >> 11);
        uq = mar_pole(G, uq, st + 1); h += 6 * ((uq + 1024) >> 11);
        uq = mar_pole(G, uq, st + 2); h -= 4 * ((uq + 1024) >> 11);
        y[i] = h + ((mar_pole(G, uq, st + 3) + 1024) >> 11);
    }
    s[0] = st[0]; s[1] = st[1]; s[2] = st[2]; s[3] = st[3];
}

static inline int32_t mar_sat(int32_t z)
{
    return (softclip(clamp((z + MAR_SATB) >> 1, -65536, 65536)) - softclip(MAR_SATB >> 1)) << 1;
}

static inline int32_t mar_sat_adaa(int32_t z, adaa1_q15_t *st)
{
    if (!st) return mar_sat(z);
    return (softclip_adaa1(clamp((z + MAR_SATB) >> 1, -65536, 65536), st) - softclip(MAR_SATB >> 1)) << 1;
}

static void mar_mix_spl(int32_t *xb, const int32_t *yb, int32_t *zb, uint32_t n,
                        int nzon, uint32_t *nzp, int32_t dist, adaa1_q15_t *ad)
{
    uint32_t i, nz = *nzp;
    for (i = 0; i < n; i++) {
        xb[i + 1] >>= 1;
        zb[i + 1] = yb[i] >> 1;
    }
    for (i = 0; i < n; i++) {
        int32_t z = 0;
        if (nzon) {
            nz = nz * 1664525u + 1013904223u;
            z = ((((int32_t)(nz >> 16) - 32768) * 23) >> 5) >> 1;
        }
        xb[i] = ((xb[i] * 23) >> 4) + z;
        zb[i] = ((zb[i] * 23) >> 4) + z;
    }
    if (dist) {
        int32_t dg = 256 + dist * 12;
        for (i = 0; i < n; i++) {
            xb[i] = mar_sat_adaa((xb[i] * dg) >> 8, ad ? &ad[0] : 0);
            zb[i] = mar_sat_adaa((zb[i] * dg) >> 8, ad ? &ad[1] : 0);
        }
    }
    *nzp = nz;
}

static void mar_bal_gains(uint32_t fl, uint32_t fr, uint32_t pl, uint32_t pr, int32_t px, int32_t *c)
{
    uint32_t j = 0, at, gl, gr;
    int64_t el = fl, er = fr;
    if (el > 7 * er || er > 7 * el) {
        uint32_t sq = isqrt32(pl) * isqrt32(pr);
        int64_t rho, fx;
        while (px >= 32768 || px <= -32768) {
            px >>= 1;
            sq >>= 1;
        }
        rho = sq ? clamp(px * 32768 / (int32_t)sq, -32768, 32768) : 0;
        fx = (rho * (int64_t)isqrt32(fl) * (int64_t)isqrt32(fr)) >> 15;
        for (j = 1; j < 8u; j++) {
            int64_t a = (int64_t)(16 - j) * (16 - j), b = (int64_t)j * j;
            int64_t x = 2 * (int64_t)j * (16 - j) * fx;
            el = (a * fl + b * fr + x) >> 8;
            er = (a * fr + b * fl + x) >> 8;
            if (el < 1) el = 1;
            if (er < 1) er = 1;
            if (el <= 7 * er && er <= 7 * el)
                break;
        }
        if (j == 8u)
            el = er = ((int64_t)fl + fr) >> 1;
    }
    at = isqrt32((uint32_t)((el >> 1) + (er >> 1))) << 8;
    gl = (uint32_t)clamp((int32_t)(at / (isqrt32((uint32_t)el) + 1u)), 1, 512);
    gr = (uint32_t)clamp((int32_t)(at / (isqrt32((uint32_t)er) + 1u)), 1, 512);
    c[0] = (int32_t)gl;
    c[1] = (int32_t)gr;
    c[2] = (int32_t)j;
}

static const uint8_t MAR_RCP[5] = {0, 0, 128, 86, 64};

static void mar_para(track_t *t, mar_part_t *A)
{
    const int16_t *p = t->p;
    int32_t v3, v4;
    uint8_t idx[4];
    uint32_t nv = 2u, nk = t->nmono, j;
    int32_t g = p[P_GLIDE];
    uint32_t top = nk ? t->mono_stack[nk - 1u] : A->pk;
    uint32_t down = nk > A->pnk || (nk == A->pnk && top != A->pk);
    mare_get_v34(t, &v3, &v4);
    idx[0] = 0; idx[1] = 1;
    if (v3 > MAR_VOFF) idx[nv++] = 2;
    if (v4 > MAR_VOFF) idx[nv++] = 3;
    A->pk = (uint8_t)top;
    if (nk && (down || !A->pq[idx[0]])) {
        uint32_t k0 = nk > nv ? nk - nv : 0u;
        uint32_t nuse = nk - k0;
        int32_t tk = 1;
        if (p[P_GLMODE] == 1 && ENV_LIN[g & 127])
            tk = (int32_t)((1u << 24) / ENV_LIN[g & 127]);
        for (j = 0; j < nv; j++) {
            uint32_t c = idx[j];
            uint32_t note = t->mono_stack[k0 + ((j * nuse * MAR_RCP[nv]) >> 8)];
            if (A->pn[c] != note || !A->pq[c]) {
                int32_t d = ((int32_t)note << 12) - A->pq[c];
                A->pn[c] = (uint8_t)note;
                if (!A->pq[c] || !g) {
                    A->pq[c] = (int32_t)note << 12;
                    d = 0;
                }
                d = d < 0 ? -d : d;
                A->gs[c] = (p[P_GLMODE] == 1) ? (d / tk > 0 ? d / tk : 1) : 0;
            }
        }
    }
    A->pnk = t->nmono;
    for (j = 0; j < 4u; j++) {
        int32_t q = A->pq[j], d = ((int32_t)A->pn[j] << 12) - q, st;
        if (!d || !q)
            continue;
        st = A->gs[j] ? A->gs[j] : (int32_t)((ENV_LIN[g & 127] * 3u) >> 10);
        if (st < 1) st = 1;
        A->pq[j] = q + (d > 0 ? (d < st ? d : st) : (-d < st ? d : -st));
    }
}

static void mare_block(track_t *t)
{
    uint32_t part = (uint32_t)(t - trk);
    mar_part_t *A = mar_arena(t);
    if (part < NPART) {
        mare_sd[part] = 0;
        memset(mare_side[part], 0, sizeof(mare_side[part]));
    }
    if (!A)
        return;
    A->clk++;
    if (t->p[P_VOICE] == V_LEGATO)
        mar_para(t, A);
}

static const uint32_t MAR_DRA[4] = {221000, 352000, 277000, 427000};
static const uint32_t MAR_DRB[4] = {717000, 966000, 592000, 842000};

static inline int32_t mar_tri(uint32_t ph)
{
    return (int32_t)((ph & 0x80000000u ? ~ph : ph) >> 14) - 65536;
}

static int32_t mar_drift(uint32_t clk, uint32_t vi, uint32_t k, int32_t dd)
{
    uint32_t s = (vi * 4u + k) * 0x9E3779B9u;
    int32_t a = mar_tri(clk * MAR_DRA[k] + s);
    int32_t b = mar_tri(clk * MAR_DRB[k] + (s << 7));
    return (((a * 3 + b * 2) >> 7) * dd) >> 12;
}

static void mar_post(int32_t *yl, int32_t *yr, uint32_t nr, uint32_t nl, int32_t dist, adaa1_q15_t *ad)
{
    int32_t dg = 256 + dist * 4;
    int32_t inv = (int32_t)((256u << 16) / (uint32_t)dg);
    uint32_t i;
    for (i = 0; i < nl; i++)
        yl[i] = (int32_t)(((int64_t)mar_sat_adaa((yl[i] * dg) >> 8, ad ? &ad[0] : 0) * inv) >> 16);
    for (i = 0; i < nr; i++)
        yr[i] = (int32_t)(((int64_t)mar_sat_adaa((yr[i] * dg) >> 8, ad ? &ad[1] : 0) * inv) >> 16);
}

static void mar_ac(int32_t *x, uint32_t n, int32_t *st)
{
    int32_t lp = st[0], x1 = st[1], y1 = st[2];
    uint32_t i;
    for (i = 0; i < n; i++) {
        int32_t h, y;
        lp += (int32_t)((((int64_t)x[i] << 8) - lp) * MAR_AC_K >> 16);
        h = x[i] - (lp >> 8);
        y = (int32_t)(((int64_t)MAR_AP_C * (h - y1)) >> 15) + x1;
        x1 = h;
        y1 = y;
        x[i] = y;
    }
    st[0] = lp; st[1] = x1; st[2] = y1;
}

static void mare_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    const int16_t *p = t->p;
    const int16_t *ev = p + P_E0;
    uint32_t part = (uint32_t)(t - trk);
    uint32_t mode = (uint32_t)clamp(ev[7], MTM_ST, MTM_SPLN), i;
    uint32_t ph1 = v->ph[0], ph2 = v->ph[1], nz = v->ph[2];
    uint32_t inc = m->inc, inc2, inc3 = 0, inc4 = 0;
    uint32_t fil = MTM_DEC[mode].fil, nzon = MTM_DEC[mode].nz;
    uint32_t lp2 = (fil == MTF_ST || fil == MTF_SPL);
    int32_t dt = clamp(ev[2], 0, 127), sf = clamp(ev[3], -64, 63);
    int32_t sp = clamp(ev[6], -64, 63) * 84;
    int32_t off = (dt * dt * 52) >> 10, sync = sf > 0, fmd = sf < 0 ? sf * sf : 0;
    int32_t dev = m->shape - (64 << 8);
    int32_t cut = (ev[4] << 8) + m->cutoff + ((v->pitch16 - 60 * 16) << 3);
    int32_t res = clamp(ev[5], 0, 127), k;
    int one = (fil == MTF_ST && !sp);
    int bal;
    int32_t *sd = 0;
    int32_t xb[CTL + 1], yb[CTL], zb[CTL + 1];
    int32_t sl[4], sr[4], bc[3];
    uint32_t pl = 0, pr = 0;
    int32_t px = 0;
    mtl_t cl, cr;
    mtw_t w;
    mar_part_t *A = mar_arena(t);
    uint32_t vi = (uint32_t)(v - t->v) % MAR_MAX_V;
    int32_t v3, v4, po[4] = {0, 0, 0, 0}, dr[4] = {0, 0, 0, 0};
    int32_t dk = (p[P_DIST] * clamp(256 - ((v->pitch16 - 72 * 16) >> 1), 64, 256)) >> 8;

    if (n > CTL)
        n = CTL;
    if (one && (uint32_t)(v->s[3] - v->s[7] + 4) > 8u)
        one = 0;
    bal = !one && fil != MTF_SER && fil != MTF_PAR;
    if (part < NPART && (fil == MTF_SPL || (fil == MTF_ST && !one))) {
        sd = mare_side[part];
        mare_sd[part] = 1;
    }

    for (k = 0; k < 4; k++) {
        sl[k] = clamp(v->s[k], -500000000, 500000000);
        sr[k] = clamp(v->s[4 + k], -500000000, 500000000);
    }
    mtw_set(&w, (clamp(ev[0], 0, 127) << 8) + (sync ? 0 : dev));
    mare_get_v34(t, &v3, &v4);
    if (A) {
        int32_t dd = dt * 2 + 30;
        for (k = 0; k < 4; k++)
            dr[k] = mar_drift(A->clk, vi, (uint32_t)k, dd > 600 ? 600 : dd);
        if (p[P_VOICE] == V_LEGATO) {
            int32_t base = v->pitch_cur << 8;
            for (k = 0; k < 4; k++)
                po[k] = A->pq[k] ? A->pq[k] - base : 0;
        }
    } else {
        v3 = v4 = MAR_VOFF;
    }

    if (off || po[0] || dr[0])
        inc = st_hy_inc(m->pitch16, m->fine, -off + po[0] + dr[0]);
    inc2 = st_hy_inc(m->pitch16 + clamp(ev[1], -24, 24) * 16 +
                     (sync ? (sf - 1) * 36 * 16 / 62 + (dev >> 5) : 0),
                     m->fine, off + po[1] + dr[1]);
    if (v3 > MAR_VOFF)
        inc3 = st_hy_inc(m->pitch16 + clamp(v3, -24, 24) * 16, m->fine, -((off * 297) >> 10) + po[2] + dr[2]);
    if (v4 > MAR_VOFF)
        inc4 = st_hy_inc(m->pitch16 + clamp(v4, -24, 24) * 16, m->fine, ((off * 584) >> 10) + po[3] + dr[3]);

    xb[0] = A ? A->fs[vi][0] : 0;
    if (fmd) {
        mar_vco(&w, &ph2, inc2, yb, n, 0, 0);
        mar_vco(&w, &ph1, inc, xb + 1, n, yb, fmd);
    } else if (sync) {
        if (fil == MTF_SPL)
            zb[0] = A ? A->fs[vi][1] : 0;
        mar_vco_sync(&w, ph1, inc, &ph2, inc2, yb, n, fil == MTF_SPL ? &zb[0] : &xb[0]);
        mar_vco(&w, &ph1, inc, xb + 1, n, 0, 0);
    } else {
        mar_vco(&w, &ph1, inc, xb + 1, n, 0, 0);
        mar_vco(&w, &ph2, inc2, yb, n, 0, 0);
    }
    if (inc3 && A) {
        mar_vco(&w, &A->ph[vi][0], inc3, zb + 1, n, 0, 0);
        for (i = 0; i < n; i++)
            xb[i + 1] += zb[i + 1];
    }
    if (inc4 && A) {
        mar_vco(&w, &A->ph[vi][1], inc4, zb + 1, n, 0, 0);
        for (i = 0; i < n; i++)
            yb[i] += zb[i + 1];
    }

    if (fil == MTF_SPL) {
        if (!sync)
            zb[0] = A ? A->fs[vi][1] : 0;
        mar_mix_spl(xb, yb, zb, n, (int)nzon, &nz, dk, A ? A->adaa[vi] : 0);
        if (A) {
            A->fs[vi][0] = xb[n];
            A->fs[vi][1] = zb[n];
        }
    } else if (nzon) {
        for (i = 0; i < n; i++) {
            nz = nz * 1664525u + 1013904223u;
            xb[i + 1] = (xb[i + 1] + yb[i] + ((((int32_t)(nz >> 16) - 32768) * 23) >> 5)) >> 1;
        }
    } else {
        for (i = 0; i < n; i++)
            xb[i + 1] = (xb[i + 1] + yb[i]) >> 1;
    }

    if (A && fil != MTF_SPL)
        mar_ac(xb + 1, n, A->ac[vi]);
    if (A && fil != MTF_SPL)
        A->fs[vi][0] = xb[n];
    if (dk && fil != MTF_SPL) {
        int32_t dg = 256 + dk * 12;
        adaa1_q15_t *ad = A ? &A->adaa[vi][0] : 0;
        for (i = 0; i < n; i++)
            xb[i] = mar_sat_adaa((xb[i] * dg) >> 8, ad);
    }

    mtl_coef(&cl, cut + 2 * sp, res);
    if (!one)
        mtl_coef(&cr, cut, res);
    if (lp2)
        mar_lp(&cl, xb, yb, n, sl);
    else
        mar_hp(&cl, xb, yb, n, sl);
    if (fil == MTF_SPL)
        mar_lp(&cr, zb, xb, n, sr);
    else if (fil == MTF_SER)
        mar_lp(&cr, yb, yb, n, sr);
    else if (!one)
        mar_lp(&cr, xb, xb, n, sr);

    if (dk && fil != MTF_SPL)
        mar_post(yb, xb, (one || fil == MTF_SER) ? 0u : n, n, dk, A ? &A->adaa[vi][2] : 0);

    for (i = 0; i < n; i++) {
        int32_t yl = soft_knee(fil == MTF_SER ? yb[i] : yb[i] >> 1, 21000);
        int32_t yr = (one || fil == MTF_SER) ? yl : soft_knee(xb[i] >> 1, 21000);
        yb[i] = yl;
        xb[i] = yr;
        if (bal) {
            pl += (uint32_t)(yl * yl) >> 5;
            pr += (uint32_t)(yr * yr) >> 5;
            px += (yl * yr) >> 5;
        }
    }

    if (bal && A) {
        uint32_t fl = (uint32_t)A->fs[vi][2], fr = (uint32_t)A->fs[vi][3];
        int fresh = !fl && !fr;
        int32_t bx = A->bx[vi];
        int16_t *g = A->bg[vi];
        int32_t o0 = g[0], o1 = g[1], o2 = g[2];
        pl >>= 4; pr >>= 4; px >>= 4;
        if (fresh) {
            fl = pl << 5;
            fr = pr << 5;
            bx = px << 5;
        }
        fl += pl - (fl >> 5);
        fr += pr - (fr >> 5);
        if (fl < (pl << 3)) fl = pl << 3;
        if (fr < (pr << 3)) fr = pr << 3;
        bx += px - (bx >> 5);
        A->fs[vi][2] = (int32_t)fl;
        A->fs[vi][3] = (int32_t)fr;
        A->bx[vi] = bx;
        mar_bal_gains(fl, fr, fl, fr, bx, bc);
        for (i = 0; i < n; i++) {
            int32_t rk = (int32_t)i + 1;
            int32_t d = ((xb[i] - yb[i]) * ((o2 << 5) + (bc[2] - o2) * rk)) >> 9;
            yb[i] = ((yb[i] + d) * ((o0 << 5) + (bc[0] - o0) * rk)) >> 13;
            xb[i] = ((xb[i] - d) * ((o1 << 5) + (bc[1] - o1) * rk)) >> 13;
        }
        g[0] = (int16_t)bc[0];
        g[1] = (int16_t)bc[1];
        g[2] = (int16_t)bc[2];
    }

    for (i = 0; i < n; i++) {
        int32_t yl = yb[i], yr = xb[i], a = (amp_at(m, i) * VOICE_FS) >> 15;
        out[i] += (((yl + yr) * a) >> 15) * 3 / 2;
        if (sd)
            sd[i] += (((yl - yr) * a) >> 15) * 3 / 2;
    }

    v->ph[0] = ph1;
    v->ph[1] = ph2;
    v->ph[2] = nz;
    for (k = 0; k < 4; k++) {
        v->s[k] = sl[k];
        v->s[4 + k] = one ? sl[k] : sr[k];
    }
}

static const preset_t MARE_PRESETS[] = {
    /* {WAVE, VCO2, DTUNE, SY/FM, CUT, RES, SPACE, MODE}, {A D S R}, fenv, mono, fx */
    {"INIT",         {     72,   0, 10,  0, 66, 25,  4, MTM_ST  }, {21,  80, 127,  70},  0, 0, FX( 0, 0,  0,  0)},
    {"HANGING RIFF", {MTW_SAW,  12, 24,  0, 48, 25,  6, MTM_ST  }, {21,  80, 127,  85}, 18, 0, FX(10, 0,  0,  0)},
    {"RIFF ECHOES",  {MTW_SAW,  12, 24,  0, 66, 20,  8, MTM_ST  }, {21,  80, 127,  70},  8, 0, FX(10, 0, 22,  0)},
    {"PEDAL SEQUENCE",    {MTW_SAW,  12, 24,  0, 50, 60,  8, MTM_ST  }, {21,  80, 127,  70}, 12, 0, FX(10, 0, 20,  0)},
    {"FAT HUG PAD",  {MTW_SAW,  12, 24,  0, 50, 60,  4, MTM_ST  }, {21,  80, 127, 116}, 14, 0, FX(10, 0,  0,  0)},
    {"SPACE DRIFT",  {MTW_SAW,  12, 24,  0, 48, 60, 10, MTM_ST  }, {21,  80, 127, 116}, 14, 0, FX(10, 0, 20,  0)},
    {"GLIDE STRINGS", {MTW_SAW,  12, 30,  0, 56, 95,  0, MTM_ST  }, {72, 100, 110, 116},  8, 0, FX(20, 0,  0, 12)},
    {"HIGH SWITCH",  {MTW_SAW,  12, 24,  0, 50, 60,  8, MTM_ST  }, {21,  80, 127,  70}, 12, 0, FX(10, 0, 24,  0)},
    {"SPLIT CHORDS", {MTW_SAW,  12, 24,  0, 38, 30,  8, MTM_SPLT}, {56,  97, 108, 116}, 20, 0, FX(10, 0,  0,  0)},
    {"TRAVEL PARALLEL",  {MTW_SAW,  12, 24,  0, 50, 60,  8, MTM_ST  }, {21,  80, 127, 116}, 22, 0, FX(10, 0,  0,  0)},
    {"SLOW BLOOM",   {MTW_SAW,  12, 24,  0, 50, 60,  8, MTM_ST  }, {56, 100, 127, 116}, 16, 0, FX(10, 0, 20,  0)},
    {"PWM LEAD",     {    100,   0, 30,  0, 60, 45,  6, MTM_ST  }, {24,  80, 120,  45},  8, 1, FX(10, 0,  0,  0)},
    {"SQUARE LEAD",  {     66,   0, 30,  0, 60, 45,  6, MTM_ST  }, { 0,  57, 127,  68},  8, 1, FX(10, 0,  0,  0)},
    {"SPACE SEQUENCE",    {MTW_SAW, -12, 24,  0, 50, 45,  8, MTM_ST  }, {21,  80, 127,  70}, 12, 0, FX(10, 0,  0,  0)},
    {"SHRED LEAD",   {MTW_SAW,  12, 40, 30, 66, 45,  4, MTM_ST  }, { 2,  70, 110,  24}, 14, 1, FX(22, 0,  0,  0)},
    {"SWITCH SEQUENCE",   {MTW_SAW,  12, 24,  0, 50, 60,  8, MTM_ST  }, {21,  80, 127,  70}, 12, 0, FX(10, 0,  0,  0)},
    {"FIFTH PEDAL",  {MTW_SAW,   7, 24,  0, 54, 45,  8, MTM_ST  }, {21,  80, 127, 116}, 16, 0, FX(10, 0,  0,  0)},
    {"RUBBER BASS",  {     64,   0, 30,  0, 56, 44, 10, MTM_ST  }, { 0,  33, 127,  62}, 18, 1, FX(10, 0,  0,  0)},
    {"PIPE BASS",    {MTW_SAW,   0, 24,  0, 40, 35,  4, MTM_ST  }, { 0,  80, 127, 116}, 24, 1, FX(10, 0,  0,  0)},
    {"STACK BASS",   {MTW_SAW,  12, 24,  0, 54, 60,  8, MTM_ST  }, { 0,  80, 120,  57}, 16, 1, FX(10, 0,  0,  0)},
    {"SWEEP BASS",   {MTW_SAW,  12, 24,  0, 42, 30,  8, MTM_ST  }, { 0,  64, 110, 116}, 34, 1, FX( 5, 0,  0,  0)},
    {"PARALLEL BASS",    {MTW_SAW,  12, 24,  0, 44, 60,  4, MTM_ST  }, { 0,  80, 127, 116}, 26, 0, FX(10, 0,  0,  0)},
    {"FIFTH SEQUENCE",    {MTW_SAW,  12, 24,  0, 44, 60,  8, MTM_ST  }, { 0,  80, 127,  57}, 16, 1, FX(10, 0,  0,  0)},
    {"BRASS SWELL",  {MTW_SAW,  12, 24,  0, 36, 22,  4, MTM_ST  }, {68,  90, 115, 116}, 36, 0, FX(10, 0, 25,  0)},
    {"BERLIN SEQUENCE",   {MTW_SAW,  12, 24,  0, 74, 40,  8, MTM_ST  }, { 0,  80, 127, 127}, 12, 1, FX(10, 0, 18,  0)},
    {"PARALLEL BRASS",   {MTW_SAW,   0, 24,  0, 57, 15,  5, MTM_ST  }, { 0,  70, 110,  45}, 34, 0, FX(30, 0,  0,  0)},
    {"WIDE PEDAL",   {MTW_SAW,   0, 40,  0, 56, 40,  8, MTM_SPLT}, {21,  80, 127, 116}, 14, 0, FX(10, 0, 18,  0)},
    {"WHEEL KEYS",   {MTW_SAW,  12, 24,  0, 44, 35,  6, MTM_ST  }, {15,  90,  50, 116}, 20, 0, FX(10, 0,  0,  0)},
    {"BENDY ORGAN",  {MTW_SAW,  12, 24,  0, 54, 50,  6, MTM_ST  }, { 0,  40, 127,  60}, 12, 0, FX(10, 0, 30,  0)},
    {"SPACE STRINGS", {MTW_SAW,   0, 24,  0, 48, 50,  8, MTM_SPLT}, {56,  92,  70, 116}, 22, 0, FX( 0, 0, 40,  0)},
    {"VOYAGE PLUCK", {MTW_SAW,   0, 24,  0, 48, 45,  6, MTM_ST  }, { 0,  94,  20,  80}, 32, 0, FX(10, 0,  0,  0)},
    {"DARK CHORDS",  {MTW_SAW,  12, 24,  0, 46, 30, -6, MTM_ST  }, { 0,  21, 127, 116}, 24, 0, FX(20, 0,  0,  0)},
    {"MARE TAPE RETRO",    {MTW_SAW,  12, 28,  0, 62, 28,  6, MTM_ST  }, {22,  86, 118,  78}, 18, 0, FX(10, 0, 24,  0)},
    /* 33..42 (+10): Matriarch / Memorymoog Classics */
    {"MATRIARCH 4-VCO",    {     30,   0, 32,  0, 50, 28,  8, MTM_ST  }, {12,  84, 116,  72}, 22, 0, FX( 8, 22, 24, 38), PAT(5)},
    {"MEMORYMOOG BRASS",   {     32,   0, 26,  0, 40, 20,  4, MTM_ST  }, {18,  80, 112,  48}, 26, 0, FX( 6, 20, 18, 34), PAT(6)},
    {"MEMORYMOOG STRINGS", {MTW_SAW,  12, 34,  0, 62, 18, 10, MTM_SPLT}, {44,  92, 118,  92}, 16, 0, FX( 4, 38, 24, 52), PAT(5)},
    {"PARAPHONIC ORGAN",   {MTW_SQR,  12, 18,  0, 68, 28,  6, MTM_PAR }, { 0,  64, 127,  36}, 14, 0, FX( 6, 28, 14, 32), PAT(6)},
    {"LADDER STEREO BS",   {MTW_SAW, -12, 22,  0, 38, 48,  6, MTM_ST  }, { 0,  72, 104,  24}, 44, 1, FX(12,  8,  0,  8), PAT(2)},
    {"SERI-DUAL LEAD",     {MTW_SAW,   7, 20, -24,64, 52,  4, MTM_SER }, { 2,  76, 114,  34}, 30, 1, FX(10, 16, 26, 28), PAT(4)},
    {"ANALOG CHOIR PAD",   {MTW_TRI,  12, 28,  0, 52, 40, 10, MTM_PARN}, {40,  94, 118,  88}, 20, 0, FX( 0, 36, 28, 56), PAT(5)},
    {"SYNC PARAPHONIC",    {MTW_SAW,  12, 24, 36, 54, 28,  6, MTM_ST  }, { 0,  78, 108,  38}, 22, 0, FX( 8, 20, 26, 34), PAT(4)},
    {"MATRIARCH PLUCK",    {MTW_PLS,  12, 20,  0, 42, 44,  8, MTM_SPLT}, { 0,  70,  18,  46}, 40, 0, FX( 4, 18, 28, 40), PAT(3)},
    {"SUB MONOLITH 4X",    {     28, -12, 18,  0, 28, 22,  2, MTM_ST  }, { 0,  74, 112,  26}, 24, 1, FX(12,  0,  0, 10), PAT(8)},
};

static const engine_t ENG_MARE = {
    .name = "MARE",
    .page_title = {"VCO", "VCF"},
    .edit = {
        {"WAVE",  F_INT,     0, 127, MTW_SAW, N_MTWAVE, 0},
        {"VCO2",  F_SEMI,  -24,  24,       0,        0, 0},
        {"DTUNE", F_PCT,     0, 127,      40,        0, 0},
        {"SY/FM", F_INT,   -64,  63,       0,        0, 0},
        {"CUT",   F_CUTOFF,  0, 127,      80,        0, 0},
        {"RES",   F_PCT,     0, 127,      30,        0, 0},
        {"SPACE", F_INT,   -64,  63,       0,        0, 0},
        {"MODE",  F_ENUM,    0,   7,  MTM_ST,    N_MTM, 0},
    },
    .presets = MARE_PRESETS,
    .npresets = NELEM(MARE_PRESETS),
    .knob = {P_E4, P_E5, P_E6, P_E0},
    .poly = MAR_MAX_V,
    .keep = 0xFFu,
    .note_on = mare_note_on,
    .render = mare_render,
    .desc = mare_desc,
    .block = mare_block,
    .mem = (uint16_t)sizeof(mar_part_t),
};

#endif /* UNLEASHED_STALLION_MARE_C */
