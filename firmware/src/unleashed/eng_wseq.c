/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 3dSam (Clipper), Optimist contributors */
/* WSEQ: wave sequencing (Wavestation-style, Clipper 1.1 via Optimist).
 * EDIT 1 (SEQUENCE): SEQ, RATE, XFADE, LOOP   EDIT 2 (TONE): START, PITCH, CUT, RES */
#define WSEQ_ROM_NSEQ 16u
#define WSEQ_USR_NSEQ 4u
#define WSEQ_NSEQ     (WSEQ_ROM_NSEQ + WSEQ_USR_NSEQ)
#define WSEQ_MAXST    16u
enum { FXW_SINE, FXW_TRI, FXW_SAW, FXW_SQR, FXW_HALF, FXW_ABS, FXW_QUART, FXW_PULSE, FXW_SIN8, FXW_NOISE };
enum { WSEQ_XF_LIN = 0, WSEQ_XF_EXP, WSEQ_XF_LOG, WSEQ_XF_EQPWR, WSEQ_XF_N };
enum { WSEQ_DIV_1X = 0, WSEQ_DIV_D2, WSEQ_DIV_D3, WSEQ_DIV_D4, WSEQ_DIV_X2, WSEQ_DIV_X3, WSEQ_DIV_X4, WSEQ_DIV_FREE, WSEQ_DIV_N };

AINL int32_t wseq_wave(uint32_t w, uint32_t ph, uint32_t inc, uint32_t *rnd)
{
    int32_t s;
    switch (w) {
    case FXW_TRI:
        return ul_osc_tri_blamp(ph - 0x40000000u, inc);
    case FXW_SAW:
        return osc_saw(ph, inc);
    case FXW_SQR:
        return osc_pulse(ph, inc, 0x80000000u);
    case FXW_PULSE:
        return osc_pulse(ph, inc, 0x40000000u);
    case FXW_HALF:
        s = osc_sine(ph);
        return (((s > 0 ? s : 0) - 10430) * 24010) >> 14;
    case FXW_ABS:
        return ((osc_sine(ph >> 1) - 20860) * 25736) >> 14;
    case FXW_QUART:
        s = ph < 0x40000000u ? osc_sine(ph << 1) : 0;
        return ((s - 5215) * 19484) >> 14;
    case FXW_SIN8: {
        int32_t q = osc_sine(ph) >> 12;
        q = clamp(q, -8, 7);
        return (2 * q + 1) * 32767 / 15;
    }
    case FXW_NOISE:
        *rnd = *rnd * 1664525u + 1013904223u;
        return (int32_t)(*rnd >> 16) - 32768;
    default:
        return osc_sine(ph);
    }
}

AINL uint32_t wseq_inc(int32_t pitch16, const vmod_t *m)
{
    return fine_inc(pitch_inc((uint32_t)clamp(pitch16, 0, 2047)), m->fine);
}

typedef struct {
    uint8_t wave;
    int8_t semi;
    uint8_t lvl;
} wseq_step_t;

typedef struct {
    uint8_t n;
    wseq_step_t st[WSEQ_MAXST];
} wseq_seq_t;

#define S_(w, p, l) {FXW_##w, p, l}
static const wseq_seq_t WSEQ_SEQ[WSEQ_ROM_NSEQ] = {
    {8, {S_(SAW, 0, 15), S_(SQR, 12, 12), S_(PULSE, 7, 13), S_(TRI, 0, 11), S_(SAW, 12, 14), S_(SQR, 0, 12), S_(PULSE, 19, 11), S_(TRI, 7, 12)}},
    {8, {S_(SAW, 0, 15), S_(SAW, 0, 6), S_(SQR, 0, 12), S_(SAW, 0, 6), S_(PULSE, 0, 14), S_(SAW, 0, 6), S_(SQR, 0, 12), S_(HALF, 0, 9)}},
    {6, {S_(SINE, 0, 14), S_(TRI, 0, 14), S_(ABS, 0, 13), S_(PULSE, 0, 12), S_(SQR, 0, 12), S_(SAW, 0, 12)}},
    {4, {S_(TRI, 0, 15), S_(TRI, 7, 13), S_(SINE, 12, 13), S_(TRI, 19, 11)}},
    {8, {S_(SAW, 0, 15), S_(SAW, 3, 13), S_(SAW, 7, 13), S_(SAW, 10, 12), S_(SAW, 12, 14), S_(SAW, 10, 12), S_(SAW, 7, 13), S_(SAW, 3, 13)}},
    {8, {S_(SQR, 0, 15), S_(SQR, 4, 13), S_(SQR, 7, 13), S_(SQR, 11, 12), S_(SQR, 12, 14), S_(SQR, 11, 12), S_(SQR, 7, 13), S_(SQR, 4, 13)}},
    {6, {S_(PULSE, 0, 15), S_(PULSE, 12, 12), S_(SQR, 0, 14), S_(PULSE, 12, 12), S_(PULSE, 24, 10), S_(SQR, 12, 12)}},
    {8, {S_(SAW, 0, 15), S_(SAW, 0, 0), S_(SAW, 0, 15), S_(SAW, 0, 0), S_(SAW, 0, 15), S_(SAW, 0, 15), S_(SAW, 0, 0), S_(SAW, 0, 12)}},
    {4, {S_(SINE, 0, 15), S_(HALF, 12, 12), S_(ABS, 19, 10), S_(SINE, 24, 9)}},
    {8, {S_(SIN8, 0, 15), S_(SQR, 12, 11), S_(SIN8, 7, 13), S_(SQR, 5, 11), S_(SIN8, 0, 14), S_(SQR, 12, 11), S_(SIN8, 3, 13), S_(SQR, 7, 11)}},
    {4, {S_(SINE, 0, 15), S_(ABS, 0, 14), S_(HALF, 0, 14), S_(TRI, 0, 14)}},
    {6, {S_(QUART, 0, 15), S_(HALF, 0, 13), S_(ABS, 12, 12), S_(QUART, 7, 13), S_(HALF, 5, 12), S_(ABS, 0, 13)}},
    {8, {S_(SAW, 0, 15), S_(NOISE, 0, 5), S_(SQR, 0, 13), S_(NOISE, 0, 7), S_(SAW, 0, 15), S_(NOISE, 0, 4), S_(SQR, 0, 13), S_(NOISE, 0, 8)}},
    {4, {S_(SQR, 0, 15), S_(SQR, -12, 14), S_(SQR, 0, 13), S_(SQR, -5, 13)}},
    {8, {S_(SAW, 0, 14), S_(SAW, 2, 13), S_(SAW, 3, 13), S_(SAW, 5, 13), S_(SAW, 7, 14), S_(SAW, 9, 13), S_(SAW, 10, 13), S_(SAW, 12, 14)}},
    {4, {S_(TRI, 0, 15), S_(PULSE, 7, 12), S_(SAW, 12, 13), S_(PULSE, 7, 12)}},
};
#undef S_

static const char *const N_WSEQ[WSEQ_NSEQ] = {
    "STEPS", "RHYTHM", "SWEEP", "FIFTHS", "MINOR", "MAJOR", "OCTAVE", "GATE",
    "BELLS", "8BIT",   "MORPH", "VOX",    "NOISY", "DUB",   "DORIAN", "PING",
    "USR1",  "USR2",   "USR3",  "USR4"
};

typedef struct {
    uint8_t wave;        /* FXW_* */
    int8_t  semi;        /* -24..+24 */
    uint8_t lvl;         /* 0..15 */
    uint8_t xfade_shape; /* WSEQ_XF_* */
    uint8_t dur_q4;      /* 0=1.0x (16), else 2..64 -> dur_q4 / 16.0x step length */
} wseq_usr_step_t;

typedef struct {
    uint8_t n;
    wseq_usr_step_t st[WSEQ_MAXST];
} wseq_usr_seq_t;

typedef struct {
    uint8_t sync_div;    /* WSEQ_DIV_*: independent tempo-sync divider (or FREE) */
} wseq_trk_cfg_t;

static wseq_usr_seq_t wseq_usr_seq[WSEQ_USR_NSEQ] __attribute__((section(".pool")));
static uint8_t        wseq_usr_inited __attribute__((section(".pool")));
static wseq_trk_cfg_t wseq_trk_cfg[NTRK] __attribute__((section(".pool")));

static void wseq_ensure_usr_defaults(void)
{
    uint32_t u, k;
    if (wseq_usr_inited) return;
    wseq_usr_inited = 1u;
    for (u = 0u; u < WSEQ_USR_NSEQ; u++) {
        const wseq_seq_t *src = &WSEQ_SEQ[u % WSEQ_ROM_NSEQ];
        wseq_usr_seq[u].n = 16u;
        for (k = 0u; k < WSEQ_MAXST; k++) {
            const wseq_step_t *st = &src->st[k % src->n];
            wseq_usr_seq[u].st[k].wave        = st->wave;
            wseq_usr_seq[u].st[k].semi        = st->semi;
            wseq_usr_seq[u].st[k].lvl         = st->lvl;
            wseq_usr_seq[u].st[k].xfade_shape = (uint8_t)(u % WSEQ_XF_N);
            wseq_usr_seq[u].st[k].dur_q4      = 16u;
        }
    }
}

static void ul_wseq_set_step(uint32_t usr_idx, uint32_t step, uint8_t wave, int8_t semi,
                             uint8_t lvl, uint8_t xfade_shape, uint8_t dur_q4)
{
    wseq_ensure_usr_defaults();
    if (usr_idx >= WSEQ_USR_NSEQ || step >= WSEQ_MAXST) return;
    wseq_usr_step_t *st = &wseq_usr_seq[usr_idx].st[step];
    st->wave        = (uint8_t)(wave <= FXW_NOISE ? wave : FXW_SAW);
    st->semi        = (int8_t)clamp((int32_t)semi, -24, 24);
    st->lvl         = (uint8_t)(lvl > 15u ? 15u : lvl);
    st->xfade_shape = (uint8_t)(xfade_shape % WSEQ_XF_N);
    st->dur_q4      = (uint8_t)(dur_q4 == 0u ? 16u : clamp((int32_t)dur_q4, 2, 64));
}

static void ul_wseq_set_seq_len(uint32_t usr_idx, uint8_t len_1_to_16)
{
    wseq_ensure_usr_defaults();
    if (usr_idx >= WSEQ_USR_NSEQ) return;
    wseq_usr_seq[usr_idx].n = (uint8_t)clamp((int32_t)len_1_to_16, 1, (int32_t)WSEQ_MAXST);
}

static void ul_wseq_set_sync_div(uint32_t ti, uint8_t div)
{
    wseq_trk_cfg[ti % NTRK].sync_div = (uint8_t)(div % WSEQ_DIV_N);
}

static inline void wseq_get_step_info(uint32_t seq_idx, int32_t step,
                                      uint8_t *wave, int8_t *semi, uint8_t *lvl,
                                      uint8_t *xf_shape, uint8_t *dur_q4, uint8_t *n_steps)
{
    if (seq_idx < WSEQ_ROM_NSEQ) {
        const wseq_seq_t *q = &WSEQ_SEQ[seq_idx];
        int32_t k = clamp(step, 0, (int32_t)q->n - 1);
        if (wave) *wave = q->st[k].wave;
        if (semi) *semi = q->st[k].semi;
        if (lvl)  *lvl  = q->st[k].lvl;
        if (xf_shape) *xf_shape = WSEQ_XF_LIN;
        if (dur_q4)   *dur_q4   = 16u;
        if (n_steps)  *n_steps  = q->n;
    } else {
        wseq_ensure_usr_defaults();
        const wseq_usr_seq_t *uq = &wseq_usr_seq[(seq_idx - WSEQ_ROM_NSEQ) % WSEQ_USR_NSEQ];
        uint8_t n = uq->n ? (uq->n <= WSEQ_MAXST ? uq->n : WSEQ_MAXST) : 16u;
        int32_t k = clamp(step, 0, (int32_t)n - 1);
        if (wave) *wave = uq->st[k].wave;
        if (semi) *semi = uq->st[k].semi;
        if (lvl)  *lvl  = uq->st[k].lvl;
        if (xf_shape) *xf_shape = uq->st[k].xfade_shape;
        if (dur_q4)   *dur_q4   = uq->st[k].dur_q4 ? uq->st[k].dur_q4 : 16u;
        if (n_steps)  *n_steps  = n;
    }
}

static inline uint32_t wseq_step_len(uint32_t base_len, uint8_t dur_q4, uint8_t sync_div)
{
    static const uint8_t DIV_NUM[WSEQ_DIV_N] = { 1, 1, 1, 1, 2, 3, 4, 1 };
    static const uint8_t DIV_DEN[WSEQ_DIV_N] = { 1, 2, 3, 4, 1, 1, 1, 1 };
    uint32_t b = (sync_div == WSEQ_DIV_FREE) ? ((uint32_t)FS / 4u) : base_len;
    uint32_t d = (uint32_t)(dur_q4 ? dur_q4 : 16u);
    uint32_t l = (uint32_t)(((uint64_t)b * d * DIV_NUM[sync_div % WSEQ_DIV_N]) /
                            (16u * (uint64_t)DIV_DEN[sync_div % WSEQ_DIV_N]));
    return l < 64u ? 64u : l;
}

static inline int32_t wseq_shape_xf(int32_t f_0_256, uint8_t shape)
{
    int32_t f = clamp(f_0_256, 0, 256);
    switch (shape % WSEQ_XF_N) {
    case WSEQ_XF_EXP:   return (f * f) >> 8;
    case WSEQ_XF_LOG:   return 256 - (((256 - f) * (256 - f)) >> 8);
    case WSEQ_XF_EQPWR: {
        /* True equal-power quarter-sine curve: sin(pi/2 * f) in Q8 */
        float t = (float)f * (1.0f / 256.0f);
        float s = fm_sin_turns(t * 0.25f);
        return clamp((int32_t)(s * 256.0f + 0.5f), 0, 256);
    }
    default:            return f;
    }
}
static const char *const N_WSEQ_RATE[] = {"1/32", "16T", "1/16", "8T", "1/8", "1/4", "1/2", "BAR", 0};
/* Step duration in 1/24ths of a quarter note: 1/32, 16T, 1/16, 8T, 1/8, 1/4, 1/2, BAR */
static const uint8_t WSEQ_Q24[8] = {3, 4, 6, 8, 12, 24, 48, 96};
static const char *const N_WSEQ_LOOP[] = {"FWD", "BACK", "PING", "ONCE"};
enum { WL_FWD, WL_BACK, WL_PING, WL_ONCE };
#define WSEQ_STOP 0x100

static int32_t wseq_next(int32_t k, int32_t n, uint32_t lp, int32_t *dir)
{
    switch (lp) {
    case WL_BACK:
        return k ? k - 1 : n - 1;
    case WL_PING:
        if (n < 2)
            return 0;
        if (k + *dir < 0 || k + *dir >= n)
            *dir = -*dir;
        return k + *dir;
    case WL_ONCE:
        return k + 1 < n ? k + 1 : k;
    default:
        return k + 1 < n ? k + 1 : 0;
    }
}

static float wseq_pan_cur[NPART][NVOICE] __attribute__((section(".pool")));
static int32_t wseq_fmod_cur[NPART][NVOICE] __attribute__((section(".pool")));

static void wseq_note_on(track_t *t, voice_t *v)
{
    uint32_t ti_w = (uint32_t)(t - trk) % NPART;
    uint32_t vi_w = (uint32_t)(v - t->v) % NVOICE;
    if (!v->env && !v->env_out) {
        wseq_pan_cur[ti_w][vi_w] = 0.0f;
        wseq_fmod_cur[ti_w][vi_w] = 0;
    }
    uint32_t seq_idx = (uint32_t)clamp(t->p[P_E0], 0, (int32_t)WSEQ_NSEQ - 1);
    uint8_t lvl0 = 15u, n_st = 8u;
    wseq_get_step_info(seq_idx, 0, 0, 0, &lvl0, 0, 0, &n_st);
    v->ph[0] = v->ph[1] = 0;
    v->ph[2] = 0;
    v->s[2] = clamp(t->p[P_E4], 0, 127) * (int32_t)n_st / 128;
    wseq_get_step_info(seq_idx, v->s[2], 0, 0, &lvl0, 0, 0, 0);
    v->s[3] = 1;
    v->s[5] = (int32_t)lvl0 * 2184;
    if (!v->env && !v->env_out)
        v->s[0] = v->s[1] = 0;
    if (!v->s[4])
        v->s[4] = (int32_t)(0x2545F491u ^ ((uint32_t)v->note * 2654435761u));
}

static void wseq_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    uint32_t ti = (uint32_t)(t - trk) % NTRK;
    const int16_t *p = t->p;
    uint32_t seq_idx = (uint32_t)clamp(p[P_E0], 0, (int32_t)WSEQ_NSEQ - 1);
    uint8_t sync_div = wseq_trk_cfg[ti].sync_div % WSEQ_DIV_N;
    uint32_t lp = (uint32_t)clamp(p[P_E3], 0, 3), i, rate = (uint32_t)clamp(p[P_E1], 0, 127) * 8u / 128u;
    uint32_t base_len = (uint32_t)(((uint64_t)beat_samples() * WSEQ_Q24[rate]) / 24u);
    uint8_t st_wave = 0, st_lvl = 15, st_xf = 0, st_dur = 16, n_st = 8;
    int8_t  st_semi = 0;
    uint8_t nk_wave = 0, nk_lvl = 15, nk_xf = 0, nk_dur = 16;
    int8_t  nk_semi = 0;
    uint32_t len, xf, xinv = 0, pos = v->ph[2], into;
    int32_t k = v->s[2], dir = v->s[3] & 0x80 ? -1 : 1, stopped = (v->s[3] & WSEQ_STOP) != 0;
    int32_t pscale = clamp(p[P_E5], 0, 127), ic1 = v->s[0], ic2 = v->s[1], nk, gs = v->s[5];
    uint32_t pa = v->ph[0], pb = v->ph[1], ia, ib, rnd = (uint32_t)v->s[4];
    int32_t *vside = ul_voice_side_ptr();
    int has_side = 0;
    tsvf_t flt;
    /* v5.25 WSEQ v2: resolve n_st FIRST so 4 polyrhythmic lanes stay aligned across block/mid-block transitions */
    wseq_get_step_info(seq_idx, k, &st_wave, &st_semi, &st_lvl, &st_xf, &st_dur, &n_st);
    if (k >= (int32_t)n_st || k < 0) {
        k = 0;
        wseq_get_step_info(seq_idx, k, &st_wave, &st_semi, &st_lvl, &st_xf, &st_dur, &n_st);
    }
    uint32_t p_step = (uint32_t)(k % (n_st > 3u ? (n_st - 1u) : n_st));
    uint32_t f_step = (uint32_t)(k % (n_st > 4u ? (n_st - 2u) : n_st));
    uint8_t lane_wave = st_wave, lane_lvl = st_lvl, lane_xf = st_xf, lane_dur = st_dur;
    int8_t lane_semi = st_semi;
    int32_t f_lane_mod = (int32_t)((f_step & 3u) * 6 - 9) << 8;
    float pan_tgt = ((k & 1u) ? 0.30f : -0.30f) * ((p[P_VOICE] == V_MONO) ? 0.0f : 1.0f);
    uint32_t ti_w = (uint32_t)(t - trk) % NPART;
    uint32_t vi_w = (uint32_t)(v - t->v) % NVOICE;
    float pan_v = wseq_pan_cur[ti_w][vi_w];
    int32_t fmod_s = wseq_fmod_cur[ti_w][vi_w];
    wseq_get_step_info(seq_idx, (int32_t)p_step, &lane_wave, &lane_semi, &lane_lvl, &lane_xf, &lane_dur, 0);
    if (p[P_E4] > 0) st_semi = lane_semi; /* START > 0 activates polyrhythmic pitch lane offset */
    len = wseq_step_len(base_len, st_dur, sync_div);
    /* v5.25: Enforce minimum 3 ms (~128-sample) crossfade even when XFADE == 0 to kill step clicks */
    xf = len * (uint32_t)clamp(p[P_E2], 0, 127) / 128u;
    if (xf < 128u && len > 256u) xf = 128u;
    if (xf)
        xinv = (256u << 16) / xf;
    into = len - xf;
    {
        int32_t d2 = dir;
        nk = stopped ? k : wseq_next(k, (int32_t)n_st, lp, &d2);
    }
    wseq_get_step_info(seq_idx, nk, &nk_wave, &nk_semi, &nk_lvl, &nk_xf, &nk_dur, 0);
    if (p[P_E4] > 0) {
        uint32_t np_step = (uint32_t)(nk % (n_st > 3u ? (n_st - 1u) : n_st));
        uint8_t dw, dl, dx, dd; int8_t ds = nk_semi;
        wseq_get_step_info(seq_idx, (int32_t)np_step, &dw, &ds, &dl, &dx, &dd, 0);
        nk_semi = ds;
    }
    ia = wseq_inc(m->pitch16 + (int32_t)st_semi * 16 * pscale / 64, m);
    ib = wseq_inc(m->pitch16 + (int32_t)nk_semi * 16 * pscale / 64, m);
    fmod_s += ((p[P_E4] > 0 ? f_lane_mod : 0) - fmod_s) >> 2;
    wseq_fmod_cur[ti_w][vi_w] = fmod_s;
    tsvf_coef(&flt, (p[P_E6] << 8) + m->cutoff + ((v->pitch16 - 60 * 16) << 3) + fmod_s, p[P_E7]);
    for (i = 0; i < n; i++) {
        int32_t ya = wseq_wave(st_wave, pa, ia, &rnd), y, x;
        int32_t ga = (int32_t)st_lvl * 2184;
        if (xf && pos >= into && !stopped) {
            int32_t f_lin = (int32_t)(((pos - into) * xinv) >> 16);
            int32_t f = wseq_shape_xf(f_lin, st_xf);
            int32_t gb = (int32_t)nk_lvl * 2184;
            int32_t yb = wseq_wave(nk_wave, pb, ib, &rnd);
            y = ((ya * ((gs * (256 - f)) >> 8)) >> 15) + ((yb * ((gb * f) >> 8)) >> 15);
            pb += ib;
        } else {
            gs += (ga - gs) >> 5;
            y = (ya * gs) >> 15;
        }
        pa += ia;
        if (++pos >= len) {
            pos = 0;
            if (!stopped) {
                int32_t d2 = dir, k2 = wseq_next(k, (int32_t)n_st, lp, &d2);
                if (lp == WL_ONCE && k2 == k) {
                    stopped = 1;
                } else {
                    dir = d2;
                    k = k2;
                    wseq_get_step_info(seq_idx, k, &st_wave, &st_semi, &st_lvl, &st_xf, &st_dur, 0);
                    len = wseq_step_len(base_len, st_dur, sync_div);
                    xf = len * (uint32_t)clamp(p[P_E2], 0, 127) / 128u;
                    if (xf < 128u && len > 256u) xf = 128u;
                    xinv = xf ? ((256u << 16) / xf) : 0u;
                    into = len - xf;
                    if (xf) {
                        pa = pb;
                        gs = (int32_t)st_lvl * 2184;
                    }
                    pb = 0;
                    ia = ib;
                    {
                        int32_t d3 = dir;
                        nk = wseq_next(k, (int32_t)n_st, lp, &d3);
                    }
                    wseq_get_step_info(seq_idx, nk, &nk_wave, &nk_semi, &nk_lvl, &nk_xf, &nk_dur, 0);
    if (p[P_E4] > 0) {
        uint32_t np_step = (uint32_t)(nk % (n_st > 3u ? (n_st - 1u) : n_st));
        uint8_t dw, dl, dx, dd; int8_t ds = nk_semi;
        wseq_get_step_info(seq_idx, (int32_t)np_step, &dw, &ds, &dl, &dx, &dd, 0);
        nk_semi = ds;
    }
                    ib = wseq_inc(m->pitch16 + (int32_t)nk_semi * 16 * pscale / 64, m);
                }
            }
        }
        x = tsvf_lp(&flt, (y * 3) >> 2, &ic1, &ic2);
        {
            /* v5.25: Smooth per-sample stereo pan + tamed output scaling (no step-pan click or pre_pk > 0.62) */
            pan_v += 0.010f * (pan_tgt - pan_v);
            int32_t xs = (int32_t)(fm_tanhf((float)x * (1.0f / 22000.0f)) * 16500.0f);
            int32_t xo = VOICE_OUT(xs, amp_at(m, i), 1);
            out[i] += xo;
            if (vside && (pan_v > 0.002f || pan_v < -0.002f)) {
                vside[i] = (int32_t)((float)xo * pan_v);
                has_side = 1;
            }
        }
    }
    wseq_pan_cur[ti_w][vi_w] = pan_v;
    if (has_side)
        ul_voice_side_commit();
    v->ph[0] = pa;
    v->ph[1] = pb;
    v->ph[2] = pos;
    v->s[0] = ic1;
    v->s[1] = ic2;
    v->s[2] = k;
    v->s[3] = (dir < 0 ? 0x80 : 0x01) | (stopped ? WSEQ_STOP : 0);
    v->s[4] = (int32_t)rnd;
    v->s[5] = gs;
}

static const preset_t WSEQ_PRESETS[] = {
    /* {SEQ, RATE, XFADE, LOOP, START, PITCH, CUT, RES}, {A D S R}, fenv, mono */
    {"WAVE STEPS",  { 0,  40,  20, WL_FWD,  0, 64, 110, 10}, { 0,  90, 110,  50},  0, 0, FX( 0, 20, 30, 40), PAT(5)},
    {"RHYTHM SEQUENCE",  { 1,  40,  10, WL_FWD,  0, 64, 104, 20}, { 0,  90, 120,  40},  0, 0, FX( 0, 10, 30, 30), PAT(5)},
    {"SWEEP PAD",   { 2, 110, 127, WL_PING, 0, 64, 100, 10}, {80, 100, 120, 100},  0, 0, FX( 0, 50, 20, 70), PAT(5)},
    {"FIFTH STAB",  { 3,  40,   0, WL_FWD,  0, 64, 112, 10}, { 0,  80, 100,  40},  0, 0, FX( 0, 20, 30, 40), PAT(6)},
    {"MINOR SEQUENCE",   { 4,  40,   0, WL_FWD,  0, 64, 100, 30}, { 0,  90, 110,  40}, 10, 1, FX( 0, 10, 40, 30), PAT(5)},
    {"MAJOR SEQUENCE",   { 5,  40,   0, WL_FWD,  0, 64, 104, 20}, { 0,  90, 110,  40},  0, 0, FX( 0, 20, 40, 40), PAT(5)},
    {"OCTAVE BASS", { 6,  40,   0, WL_FWD,  0, 64,  84, 30}, { 0,  80, 110,  20}, 10, 1, FX(10,  0,  0, 10), PAT(8)},
    {"TRANCE GATE", { 7,  40,   8, WL_FWD,  0, 64, 110, 10}, {20,  90, 120,  60},  0, 0, FX( 0, 30, 30, 50), PAT(5)},
    {"BELL STEPS",  { 8,  40,  20, WL_FWD,  0, 64, 120,  0}, { 0,  90,  90,  70},  0, 0, FX( 0, 10, 40, 60), PAT(7)},
    {"8-BIT SEQUENCE",    { 9,  24,   0, WL_FWD,  0, 64, 127,  0}, { 0,  80, 110,  30},  0, 1, FX( 0,  0, 30, 20), PAT(13)},
    {"MORPH PAD",   {10, 127, 127, WL_PING, 0, 64,  96, 10}, {90, 100, 120, 110},  0, 0, FX( 0, 50, 20, 80), PAT(5)},
    {"VOCAL STEPS",   {11,  56,  60, WL_FWD,  0, 64, 104, 20}, {10,  90, 110,  60},  0, 0, FX( 0, 30, 30, 60), PAT(5)},
    {"NOISY SEQUENCE",   {12,  40,   0, WL_FWD,  0, 64, 110, 10}, { 0,  80, 110,  30},  0, 0, FX( 0,  0, 30, 30), PAT(5)},
    {"DUB STEPS",   {13,  56,  30, WL_FWD,  0, 64,  90, 40}, { 0,  80, 110,  30}, 10, 1, FX(10,  0, 40, 30), PAT(2)},
    {"DORIAN RUN",  {14,  24,   0, WL_PING, 0, 64, 108, 10}, { 0,  80, 110,  30},  0, 1, FX( 0, 10, 40, 30), PAT(4)},
    {"PING PONG",   {15,  40,  30, WL_PING, 0, 64, 110, 10}, { 0,  90, 110,  50},  0, 0, FX( 0, 20, 40, 50), PAT(5)},
    /* v5.25: 10 Polyrhythmic 4-Lane Stereo WSEQ Presets (START > 0 activates poly lanes) */
    {"POLY WAVE ORBIT",   { 0,  42,  64, WL_PING, 16, 64, 108, 22}, {12,  94, 118,  64}, 18, 0, FX( 0, 34, 38, 66), PAT(5)},
    {"WAVESTATION GLASS", { 8,  56, 110, WL_PING, 32, 64, 114, 12}, {48, 102, 122,  92}, 10, 0, FX( 0, 46, 44, 84), PAT(5)},
    {"EUCLIDEAN PLUCK",   { 3,  32,  14, WL_FWD,  48, 64, 106, 28}, { 0,  78,  86,  42}, 24, 0, FX( 0, 22, 36, 52), PAT(3)},
    {"BERLIN POLY SEQ",   {14,  28,  18, WL_FWD,  24, 64, 102, 34}, { 0,  84, 106,  38}, 22, 1, FX( 6, 18, 42, 46), PAT(4)},
    {"FORMANT DRIFT PAD", {11,  96, 124, WL_PING, 40, 64,  98, 26}, {64, 108, 124,  96}, 12, 0, FX( 0, 48, 40, 82), PAT(5)},
    {"DUB CHORD MATRIX",  {13,  48,  36, WL_BACK, 36, 64,  88, 44}, { 0,  82,  92,  46}, 26, 0, FX( 8, 24, 52, 64), PAT(2)},
    {"CYBER TRANCE GATE", { 7,  36,  12, WL_FWD,  20, 64, 112, 24}, { 6,  88, 116,  44}, 16, 0, FX( 4, 32, 38, 56), PAT(5)},
    {"CHIP POLYRHYTHM",   { 9,  24,   8, WL_PING, 52, 64, 118, 10}, { 0,  76, 108,  30},  8, 0, FX( 0, 14, 32, 36), PAT(13)},
    {"SPECTRAL MORPH BED",{10, 116, 127, WL_PING, 64, 64,  94, 18}, {86, 112, 126, 108},  8, 0, FX( 0, 52, 44, 88), PAT(5)},
    {"INDUSTRIAL PERC",   {12,  28,  16, WL_FWD,  44, 64, 104, 38}, { 0,  72,  74,  28}, 28, 0, FX(14, 12, 28, 38), PAT(1)},
#ifdef STALLION_BANK_WSEQ
    STALLION_BANK_WSEQ
#endif
};

static const engine_t ENG_WSEQ = {
    .name = "WSEQ",
    .page_title = {"SEQUENCE", "TONE"},
    .edit = {
        PN("SEQ",   F_ENUM,   0, WSEQ_NSEQ - 1, 0, N_WSEQ),
        PN("RATE",  F_INT,    0, 127,          40, N_WSEQ_RATE),
        PU("XFADE", F_PCT,    0, 127,          20, 0),
        PN("LOOP",  F_ENUM,   0, 3,             0, N_WSEQ_LOOP),
        PU("START", F_INT,    0, 127,           0, 0),
        PU("PITCH", F_PCT,    0, 127,          64, 0),
        PU("CUT",   F_CUTOFF, 0, 127,         110, 0),
        PU("RES",   F_PCT,    0, 127,          10, 0),
    },
    .presets = WSEQ_PRESETS,
    .npresets = NELEM(WSEQ_PRESETS),
    .knob = {P_E0, P_E1, P_E2, P_E6},
    .keep = 0x03,
    .note_on = wseq_note_on,
    .render = wseq_render,
};
