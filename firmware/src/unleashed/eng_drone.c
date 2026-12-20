/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 bonszaimusic (Caravel), Optimist contributors, Felucca Unleashed Contributors */
/* DRONE: coupled 4-generator drone network with Caravel CELL modes (CELLPAIR/CELLCHN/CELLRING),
 * binaural beats (BEAT) & HOLD (Caravel 1.2.2 / LYRA-8 inspired).
 * EDIT 1 (NETWORK): SPREAD, COUPLE, TOPO (PAIRS..CELLRING), CHAR
 * EDIT 2 (MOVE):    DRIFT, TONE, BEAT, HOLD */
enum { DR_CPL, DR_TOPO, DR_CHR, DR_DRF, DR_TONE, DR_NC };

typedef struct {
    uint32_t ph[2][4];
    int32_t prev[2][4];
    int32_t low[2], dci[2], dco[2];
    uint32_t dph[4];
    int32_t inc[4], ctl[DR_NC];
    uint32_t ready;
    /* Caravel 1.2.2 CELL mode state (active when TOPO >= 3) */
    int32_t c_drive[4], c_act[4], c_amp[4];
    int32_t c_rough[4], c_pmlp[2][4], c_fcpl[4], c_chrk[4], c_bred[4];
    uint32_t c_breath[4], c_slow, c_ready;
    int32_t bi_cur, st_mix;
    uint8_t last_cell, snap_fade;
    uint16_t xf_rem;
    uint8_t xf_to_cell;
#if !defined(__PI32V2__) && defined(FELUCCA_FASTMATH_H)
    dsp_hiir_2x_t hiir_ear[2];
    fm_adaa2_t adaa_ear[2];
#endif
} drone_pt_t;

typedef struct {
    int32_t side[CTL];
    uint32_t latched;
    uint8_t lnote[NVOICE];
    uint8_t sd;
    uint8_t poly_init;
    int32_t poly_g;
    int32_t poly_tg;
    int32_t poly_prev;
} drone_mem_t;

static drone_mem_t drone_st[NPART];
static drone_pt_t drone_vpt[NPART][NVOICE] __attribute__((section(".pool")));

static const char *const N_DRONE_TOPO[] = {"PAIRS", "CHAIN", "RING", "CELLPR", "CELLCH", "CELLRG"};
static const char *const N_DRONE_OFF[] = {"OFF", 0};
static const param_desc_t DRONE_BEAT_OFF = PN("BEAT", F_INT, 0, 127, 0, N_DRONE_OFF);

#define DRONE_POLY 8u
#define DRONE_BEAT_K ((uint32_t)((4294967296ull + 50ull * FS) / (100ull * FS)))
#define DRONE_MAXINC 0x40000000

static const param_desc_t *drone_desc(const track_t *t, uint32_t k)
{
    return k == 6u && t->p[P_E6] == 0 ? &DRONE_BEAT_OFF : 0;
}

/* Called from voice.c trk_note_off when t->engine == ENGI_DRONE && t->p[P_E7] (HOLD ON) */
static int drone_latch_off(track_t *t, uint32_t note)
{
    uint32_t k, i;
    drone_mem_t *dm;
    int hit = 0;
    if (t < trk || t >= &trk[NPART] || !t->p[P_E7])
        return 0;
    k = (uint32_t)(t - trk);
    dm = &drone_st[k];
    for (i = 0; i < NVOICE; i++) {
        if (t->v[i].gate && t->v[i].note == note) {
            dm->latched |= 1u << i;
            dm->lnote[i] = (uint8_t)note;
            hit = 1;
        }
    }
    return hit;
}

/* Called from voice.c trk_note_on when HOLD ON: pressing the already-latched note releases it */
static int drone_latch_toggle(track_t *t, uint32_t note)
{
    uint32_t k, i;
    drone_mem_t *dm;
    int hit = 0;
    if (t < trk || t >= &trk[NPART] || !t->p[P_E7])
        return 0;
    k = (uint32_t)(t - trk);
    dm = &drone_st[k];
    for (i = 0; i < NVOICE; i++) {
        if (((dm->latched >> i) & 1u) && dm->lnote[i] == note && t->v[i].gate) {
            dm->latched &= ~(1u << i);
            t->v[i].gate = 0;
            t->v[i].stage = 3;
            hit = 1;
        }
    }
    if (hit && t->mono_note == note)
        t->mono_note = 0;
    return hit;
}

static void drone_block(track_t *t)
{
    static const int32_t POLY_G[9] = {
        32768, 32768, 23170, 17900, 14800, 12800, 11300, 10200, 9300
    };
    uint32_t k, i, nact = 0;
    drone_mem_t *dm;
    if (t < trk || t >= &trk[NPART])
        return;
    k = (uint32_t)(t - trk);
    dm = &drone_st[k];
    dm->sd = 0;
    if (dm->latched && !t->p[P_E7]) {
        for (i = 0; i < NVOICE; i++)
            if ((dm->latched >> i) & 1u) {
                uint32_t nt = dm->lnote[i], j, n = 0;
                for (j = 0; j < t->nmono; j++)
                    if (t->mono_stack[j] != nt)
                        t->mono_stack[n++] = t->mono_stack[j];
                t->nmono = (uint8_t)n;
                if (t->v[i].gate && t->v[i].note == nt) {
                    if (t->mono_note == nt)
                        t->mono_note = 0;
                    t->v[i].gate = 0;
                    t->v[i].stage = 3;
                }
            }
        dm->latched = 0;
    }
    for (i = 0; i < NVOICE; i++) {
        const voice_t *v = &t->v[i];
        if (!v->active) {
            drone_vpt[k][i].ready = 0;
            drone_vpt[k][i].c_ready = 0;
            drone_vpt[k][i].xf_rem = 0u;
        } else if (!(v->stage == 2 && !v->env && !v->env_out)) {
            nact++;
        }
    }
    if (!nact) {
        dm->poly_init = 0;
        dm->poly_g = dm->poly_tg = dm->poly_prev = 32768;
    } else {
        int32_t tg = nact <= 8u ? POLY_G[nact] : (9300 * 8) / (int32_t)nact;
        if (tg < 4096)
            tg = 4096;
        dm->poly_tg = tg;
        if (!dm->poly_init) {
            dm->poly_g = tg;
            dm->poly_prev = tg;
            dm->poly_init = 1u;
        } else {
            int32_t d = tg - dm->poly_g;
            int32_t step = d >> 5;
            if (!step && d)
                step = d > 0 ? 1 : -1;
            dm->poly_prev = dm->poly_g;
            dm->poly_g += step;
        }
    }
}

static void drone_note_on(track_t *t, voice_t *v)
{
    uint32_t k, vi;
    drone_mem_t *dm;
    drone_pt_t *d;
    if (t < trk || t >= &trk[NPART] || !v)
        return;
    k = (uint32_t)(t - trk);
    vi = (uint32_t)(v - t->v) % NVOICE;
    dm = &drone_st[k];
    d = &drone_vpt[k][vi];
    dm->latched &= ~(1u << vi);
    if (!v->env && !v->env_out) {
        d->ready = 0;
        d->c_ready = 0;
    }
}

static void drone_targets(const int16_t *p, const vmod_t *m, int32_t *c)
{
    int32_t topo = clamp(p[P_E2], 0, 5);
    c[DR_CPL] = clamp((p[P_E1] << 8) + m->shape - (64 << 8), 0, 32512);
    c[DR_TOPO] = (topo % 3) << 15;
    c[DR_CHR] = clamp(p[P_E3], 0, 127) * 258;
    c[DR_DRF] = clamp(p[P_E4], 0, 127) * 258;
    c[DR_TONE] = clamp((p[P_E5] << 8) + m->cutoff, 0, 32512);
}

static inline int32_t drone_div2s(int32_t d, uint32_t s)
{
    return (d + ((d >> 31) & (int32_t)((1u << s) - 1u))) >> s;
}

AINL int32_t drone_follow(int32_t a, int32_t b)
{
    int32_t d = b - a, s = d >> 10;
    return a + (s ? s : (d > 0) - (d < 0));
}

static inline int32_t drone_follow_s(int32_t a, int32_t b, uint32_t sh)
{
    int32_t d = b - a, s = drone_div2s(d, sh);
    return a + (s ? s : (d > 0) - (d < 0));
}

static inline int32_t drone_cell_follow(int32_t a, int32_t b, uint32_t s, uint32_t m)
{
    static const uint16_t RECIP[6] = {0, 0, 32768, 21846, 16384, 13108};
    int32_t d = b - a, q = drone_div2s(d, s);
    int32_t step = drone_div2s(q * (int32_t)RECIP[m], 16);
    return a + (step ? step : (d > 0) - (d < 0));
}

AINL int32_t drone_src(const int32_t *x, uint32_t g, int32_t topo)
{
    static const uint8_t PAIRS[4] = {1, 0, 3, 2}, RING[4] = {3, 0, 1, 2};
    int32_t a = x[PAIRS[g]], b = g ? x[g - 1u] : 0, c = x[RING[g]];
    return topo <= 32768 ? a + mulq15(b - a, topo) : b + mulq15(c - b, topo - 32768);
}

static inline int32_t drone_oct_cents(uint32_t f)
{
    static const uint16_t L[17] = {0, 105, 204, 298, 386, 471, 551, 628, 702, 773, 841, 906, 969, 1030, 1088, 1145, 1200};
    uint32_t m = f << __builtin_clz(f | 1u);
    uint32_t i = (m >> 27) & 15u, fr = (m >> 15) & 0xFFFu;
    return L[i] + (int32_t)(((uint32_t)(L[i + 1] - L[i]) * fr) >> 12);
}

static int32_t drone_rough_of(int32_t cents)
{
    static const int16_t R[13] = {0, 32767, 19661, 9830, 8192, 6554, 26214, 3277, 9830, 9830, 19661, 32767, 0};
    int32_t i, fr;
    if (cents <= 0 || cents >= 1200)
        return 0;
    i = (cents * 5243) >> 19;
    if (i >= 12)
        return 0;
    fr = cents - i * 100;
    return R[i] + (((R[i + 1] - R[i]) * fr * 41) >> 12);
}

static inline int32_t drone_hf_damp(uint32_t inc)
{
    if (inc <= 0x0C000000u)
        return 32768;
    if (inc >= (uint32_t)DRONE_MAXINC)
        return 8192;
    return 32768 - (int32_t)(((inc - 0x0C000000u) >> 16) * 24576u / (((uint32_t)DRONE_MAXINC - 0x0C000000u) >> 16));
}

static void drone_cell_slow_tick(drone_pt_t *d, const int32_t *rough_goal, int32_t drift)
{
    static const uint16_t BREATH_INC[4] = {16556u, 22400u, 30191u, 41878u};
    int32_t bdepth = mulq15(8192, drift);
    uint32_t k;
    for (k = 0; k < 4u; k++) {
        int32_t qb;
        d->c_breath[k] += 8u * BREATH_INC[k];
        qb = (int32_t)(d->c_breath[k] >> 16);
        d->c_bred[k] = mulq15(bdepth, qb < 32768 ? qb : 65535 - qb);
        if (!k)
            continue;
        d->c_rough[k] = drone_follow_s(d->c_rough[k], rough_goal[k], 7);
        d->c_fcpl[k] = 29491 + mulq15(22938, d->c_rough[k]);
        {
            int32_t c = (d->ctl[DR_CHR] * (26214 + mulq15(19661, d->c_rough[k]))) >> 15;
            d->c_chrk[k] = c > 32512 ? 32512 : c;
        }
    }
}

AINL int32_t drone_ear(drone_pt_t *d, uint32_t e, const uint32_t *st, int32_t off, int32_t g1)
{
#if !defined(__PI32V2__) && defined(FELUCCA_FASTMATH_H)
    const float inv32 = 1.0f / 4294967296.0f;
    const float q15_inv = 1.0f / 32768.0f;
    float sub[2] = {0.0f, 0.0f};
    uint32_t os, g;
    float cpl = (float)d->ctl[DR_CPL] * q15_inv;
    float chr_base = (float)d->ctl[DR_CHR] * q15_inv;
    for (os = 0u; os < 2u; os++) {
        int32_t nx[4];
        float acc = 0.0f;
        for (g = 0u; g < 4u; g++) {
            int32_t hf = drone_hf_damp(st[g]);
            float hff = (float)hf * q15_inv;
            float pm = (float)drone_src(d->prev[e], g, d->ctl[DR_TOPO]) * q15_inv * cpl * hff;
            float chr = chr_base * hff;
            uint32_t ph = d->ph[e][g] + (uint32_t)(int32_t)(pm * 32768.0f) * 32768u;
            float y = fm_sin_turns((float)ph * inv32);
            float y2 = y * y;
            float shaped = y + 0.5f * (y - y2 * y) * chr;
            nx[g] = (int32_t)(shaped * 32767.0f);
            acc += shaped;
            uint32_t inc_u = (uint32_t)clamp((int32_t)st[g] + off, 0, DRONE_MAXINC);
            d->ph[e][g] += (os == 0u) ? (inc_u >> 1) : (inc_u - (inc_u >> 1));
        }
        for (g = 0u; g < 4u; g++)
            d->prev[e][g] = nx[g];
        sub[os] = fm_tanh_adaa2(acc * 0.25f, &d->adaa_ear[e]);
    }
    int32_t x = (int32_t)(dsp_hiir_2x_down(&d->hiir_ear[e], sub[0], sub[1]) * 32767.0f);
    int32_t hp = x - d->dci[e] + d->dco[e] - (d->dco[e] >> 9);
    d->dci[e] = x;
    d->dco[e] = hp;
    d->low[e] += (int32_t)(((int64_t)(hp - d->low[e]) * g1) >> 15);
    return soft_knee(d->low[e], 16000);
#else
    int32_t nx[4], sum = 0, x, hp;
    uint32_t g;
    for (g = 0; g < 4u; g++) {
        int32_t hf = drone_hf_damp(st[g]);
        int32_t pm = mulq15(drone_src(d->prev[e], g, d->ctl[DR_TOPO]), d->ctl[DR_CPL]);
        int32_t chr = d->ctl[DR_CHR];
        int32_t y, cube;
        uint32_t inc_u;
        if (hf < 32768) {
            pm = mulq15(pm, hf);
            chr = mulq15(chr, hf);
        }
        y = sine_i(d->ph[e][g] + (uint32_t)pm * 32768u);
        cube = mulq15(mulq15(y, y), y);
        nx[g] = y + mulq15((y - cube) >> 1, chr);
        sum += nx[g];
        inc_u = (uint32_t)clamp((int32_t)st[g] + off, 0, DRONE_MAXINC);
        d->ph[e][g] += inc_u;
    }
    for (g = 0; g < 4u; g++)
        d->prev[e][g] = nx[g];
    x = sum >> 2;
    hp = x - d->dci[e] + d->dco[e] - (d->dco[e] >> 9);
    d->dci[e] = x;
    d->dco[e] = hp;
    d->low[e] += (int32_t)(((int64_t)(hp - d->low[e]) * g1) >> 15);
    return soft_knee(d->low[e], 16000);
#endif
}

AINL void drone_sync_ear1(drone_pt_t *d)
{
    uint32_t g;
    for (g = 0; g < 4u; g++) {
        d->ph[1][g] = d->ph[0][g];
        d->prev[1][g] = d->prev[0][g];
        d->c_pmlp[1][g] = d->c_pmlp[0][g];
    }
    d->low[1] = d->low[0];
    d->dci[1] = d->dci[0];
    d->dco[1] = d->dco[0];
#if !defined(__PI32V2__) && defined(FELUCCA_FASTMATH_H)
    d->hiir_ear[1] = d->hiir_ear[0];
    d->adaa_ear[1] = d->adaa_ear[0];
#endif
}

#if !defined(__PI32V2__) && defined(FELUCCA_FASTMATH_H)
AINL float drone_cell_osc_f(drone_pt_t *d, uint32_t e, uint32_t g, uint32_t inc,
                            const int32_t *tri, int32_t sh, int32_t pmdep,
                            int32_t swing, uint32_t os, int32_t *pmsrc_out, float *gainf_out)
{
    int32_t src = drone_src(d->prev[e], g, d->ctl[DR_TOPO]);
    int32_t cple = d->ctl[DR_CPL] - mulq15(d->ctl[DR_CPL], mulq15(pmdep, 32767 - ((tri[g] + 32768) >> 1)));
    int32_t chr = d->ctl[DR_CHR];
    int32_t hf = drone_hf_damp(inc);
    int32_t sh_g = hf < 32768 ? mulq15(sh, hf) : sh;
    if (g) {
        cple = (cple * d->c_fcpl[g]) >> 15;
        if (cple > 32512) cple = 32512;
        chr = d->c_chrk[g];
    }
    if (hf < 32768) chr = mulq15(chr, hf);
    int32_t pm = mulq15(src, cple);
    if (hf < 32768) pm = mulq15(pm, hf);
    uint32_t ph = d->ph[e][g] + (uint32_t)pm * 32768u;
    float valf = fm_sin_turns((float)ph * (1.0f / 4294967296.0f));
    if (sh_g) {
        float ph_t = (float)((ph >> 16) + 16384u) * (1.0f / 65536.0f);
        float tw = fm_tri_blamp(ph_t - fm_floorf(ph_t), (float)inc * (0.5f / 4294967296.0f));
        float shf = (float)sh_g * (1.0f / 32768.0f);
        float sd_g = shf > 0.5f ? 1.0f + 4.0f * (shf - 0.5f) : 0.0f;
        float sc_g = 1.0f - 0.25f * shf;
        if (sd_g <= 0.0f) {
            valf += (tw - valf) * (2.0f * shf);
        } else {
            float sat_k = fm_clampf((shf - 0.5f) * (1.0f / 0.3f), 0.0f, 1.0f);
            float y = fm_clampf(tw * sd_g, -1.0f, 1.0f);
            valf = y + 0.5f * sat_k * (y - y * y * y);
        }
        valf *= sc_g;
    }
    float chrf = (float)chr * (1.0f / 32768.0f);
    valf += 0.5f * (valf - valf * valf * valf) * chrf;
    int32_t val = (int32_t)(fm_clampf(valf, -1.5f, 1.5f) * 32767.0f);
    int32_t gain = clamp(drone_div2s(d->c_amp[g], 8), 0, 32767);
    gain -= mulq15(gain, mulq15(swing, (tri[(g + 1u) & 3u] + 32768) >> 1));
    gain -= mulq15(gain, d->c_bred[g]);
    int32_t pm_raw = mulq15(val, gain > 8191 ? 32767 : gain * 4);
    d->c_pmlp[e][g] += (pm_raw - d->c_pmlp[e][g]) >> 1;
    *pmsrc_out = d->c_pmlp[e][g];
    d->ph[e][g] += (os == 0u) ? (inc >> 1) : (inc - (inc >> 1));
    *gainf_out = (float)gain * (1.0f / 32768.0f);
    return valf;
}
#else
AINL int32_t drone_cell_osc_i(drone_pt_t *d, uint32_t e, uint32_t g, uint32_t inc,
                              const int32_t *tri, int32_t sh, int32_t pmdep,
                              int32_t swing, int32_t *pmsrc_out)
{
    int32_t hf = drone_hf_damp(inc);
    int32_t sh_g = hf < 32768 ? mulq15(sh, hf) : sh;
    int32_t src = drone_src(d->prev[e], g, d->ctl[DR_TOPO]);
    int32_t cple = d->ctl[DR_CPL] - mulq15(d->ctl[DR_CPL], mulq15(pmdep, 32767 - ((tri[g] + 32768) >> 1)));
    int32_t chr = d->ctl[DR_CHR];
    int32_t pm, val, cube, gain, pm_raw;
    uint32_t ph;
    if (g) {
        cple = (cple * d->c_fcpl[g]) >> 15;
        if (cple > 32512)
            cple = 32512;
        chr = d->c_chrk[g];
    }
    if (hf < 32768)
        chr = mulq15(chr, hf);
    pm = mulq15(src, cple);
    if (hf < 32768)
        pm = mulq15(pm, hf);
    ph = d->ph[e][g] + (uint32_t)pm * 32768u;
    val = sine_i(ph);
    if (sh_g) {
        uint32_t qs = ((ph >> 16) + 16384u) & 0xFFFFu;
        int32_t tw = qs < 32768u ? (int32_t)qs * 2 - 32768 : 98303 - (int32_t)qs * 2;
        int32_t sd_g = sh_g > 16384 ? 32768 + 4 * (sh_g - 16384) : 0;
        int32_t sc_g = 32768 - (sh_g >> 2);
        if (!sd_g) {
            val += mulq15(tw - val, sh_g * 2);
        } else {
            int32_t sat_q15 = clamp(((sh_g - 16384) * 32768) / 9830, 0, 32768);
            int32_t y = (tw >> 1) * (sd_g >> 1) >> 13;
            y = clamp(y, -32767, 32767);
            val = y + mulq15(drone_div2s(y - mulq15(mulq15(y, y), y), 1), sat_q15);
        }
        val = mulq15(val, sc_g);
    }
    cube = mulq15(mulq15(val, val), val);
    val += mulq15(drone_div2s(val - cube, 1), chr);
    gain = clamp(drone_div2s(d->c_amp[g], 8), 0, 32767);
    gain -= mulq15(gain, mulq15(swing, (tri[(g + 1u) & 3u] + 32768) >> 1));
    gain -= mulq15(gain, d->c_bred[g]);
    pm_raw = mulq15(val, gain > 8191 ? 32767 : gain * 4);
    d->c_pmlp[e][g] += (pm_raw - d->c_pmlp[e][g]) >> 1;
    *pmsrc_out = d->c_pmlp[e][g];
    d->ph[e][g] += inc;
    return mulq15(val, gain);
}
#endif

static void drone_cell_render(drone_mem_t *dm, drone_pt_t *d, const int16_t *p, const vmod_t *m,
                              int32_t *out, int32_t *sd, uint32_t n, const int32_t *tg,
                              const int32_t *fq, uint32_t bi)
{
    int32_t rough_goal[4] = {0, 0, 0, 0};
    int32_t c0 = drone_oct_cents((uint32_t)fq[0]);
    int32_t pg0 = dm->poly_init ? dm->poly_prev : 32768;
    int32_t pg1 = dm->poly_init ? dm->poly_g : 32768;
    uint32_t i, g, e;

    if (!d->c_ready) {
        for (g = 0; g < 4u; g++) {
            d->c_drive[g] = 28000 * 192;
            d->c_amp[g] = 28000 * 192;
            d->c_act[g] = 16000 * 192;
            d->c_rough[g] = 0;
            d->c_pmlp[0][g] = 0;
            d->c_pmlp[1][g] = 0;
            d->c_fcpl[g] = 32768;
            d->c_chrk[g] = d->ctl[DR_CHR];
            d->c_bred[g] = 0;
            d->c_breath[g] = g * 0x3A170000u;
        }
        d->c_slow = 0;
        d->c_ready = 1u;
    }
    for (g = 1u; g < 4u; g++) {
        int32_t c = drone_oct_cents((uint32_t)fq[g]) - c0;
        rough_goal[g] = drone_rough_of(c < 0 ? c + 1200 : c);
    }

    const int32_t hold_g = 28000 * 192;
    int32_t dmt = d->ctl[DR_DRF], swing = mulq15(dmt, 22938), pmdep = mulq15(dmt, 19660);
    int32_t sh = (int32_t)(((uint32_t)d->ctl[DR_CHR] * 60791u) >> 16);
    if (sh > 26214) sh = 26214;
    int32_t g1 = 128 + ((d->ctl[DR_TONE] * 30236) >> 15);
    uint32_t rate = 1461u + (((uint32_t)dmt * 9u) >> 5);
    int was_run_r = (d->bi_cur > 0 || d->st_mix > 0);

    for (i = 0; i < n; i++) {
        int32_t pg = (pg0 == pg1) ? pg1 : (pg0 + (((pg1 - pg0) * (int32_t)i) >> CTL_LOG2));
        int32_t a = mulq15(mulq15(amp_at(m, i), VOICE_FS), pg);
        int32_t tri[4], act[4], pmsrc_l[4], pmsrc_r[4];
        int32_t x, hp, yl, yr;
        uint32_t st[4];
        int ctl_chg = 0;
        int32_t bi_s, st_tgt;
        int run_r;
#if !defined(__PI32V2__) && defined(FELUCCA_FASTMATH_H)
        float os_l[2] = {0.0f, 0.0f}, os_r[2] = {0.0f, 0.0f};
        uint32_t os;
#endif
        if (d->snap_fade)
            a = mulq15(a, (int32_t)((i * 32768u) / n));

        if (d->bi_cur != (int32_t)bi)
            d->bi_cur = drone_follow_s(d->bi_cur, (int32_t)bi, 8);
        bi_s = d->bi_cur < 0 ? 0 : d->bi_cur;
        /* v5.24: Preserve subtle stereo width & ear phase spread even when BEAT=0 (unless V_MONO). */
        st_tgt = (bi || bi_s) ? 32768 : ((p[P_VOICE] == V_MONO) ? 0 : 12288);
        if (d->st_mix != st_tgt)
            d->st_mix = drone_follow_s(d->st_mix, st_tgt, 6);
        run_r = (bi_s > 0 || d->st_mix > 0);
        if (run_r && !was_run_r) {
            drone_sync_ear1(d);
            if (!bi && !bi_s) {
                d->ph[1][0] += 0x18000000u;
                d->ph[1][1] += 0x3C000000u;
                d->ph[1][2] += 0x62000000u;
                d->ph[1][3] += 0xA8000000u;
            }
        }

        for (e = 0; e < DR_NC; e++) {
            if (d->ctl[e] != tg[e]) {
                d->ctl[e] = drone_follow(d->ctl[e], tg[e]);
                ctl_chg = 1;
            }
        }
        if (ctl_chg) {
            dmt = d->ctl[DR_DRF];
            rate = 1461u + (((uint32_t)dmt * 9u) >> 5);
            swing = mulq15(dmt, 22938);
            pmdep = mulq15(dmt, 19660);
            sh = (int32_t)(((uint32_t)d->ctl[DR_CHR] * 60791u) >> 16);
            if (sh > 26214) sh = 26214;
            g1 = 128 + ((d->ctl[DR_TONE] * 30236) >> 15);
        }

        if (!(d->c_slow++ & 7u))
            drone_cell_slow_tick(d, rough_goal, dmt);

        for (g = 0; g < 4u; g++) {
            uint32_t q = d->dph[g] >> 16;
            int32_t s;
            tri[g] = q < 32768u ? (int32_t)q * 2 - 32768 : 98303 - (int32_t)q * 2;
            act[g] = drone_div2s(d->c_act[g], 8);
            if (d->inc[g] != fq[g])
                d->inc[g] = drone_follow(d->inc[g], fq[g]);
            s = d->inc[g] + drone_div2s((d->inc[g] >> 16) * mulq15(tri[g], dmt), 7);
            st[g] = (uint32_t)clamp(s, 0, DRONE_MAXINC);
            d->dph[g] += (rate * (8u + g)) >> 3;
        }

#if !defined(__PI32V2__) && defined(FELUCCA_FASTMATH_H)
        for (g = 0; g < 4u; g++) {
            int32_t neighbor = clamp(drone_src(act, g, d->ctl[DR_TOPO]), 0, 32767);
            int32_t inhib = drone_div2s(mulq15(neighbor, d->ctl[DR_CPL]), 1);
            d->c_drive[g] = drone_cell_follow(d->c_drive[g], hold_g, 15, 2 + g);
            int32_t goal = mulq15(drone_div2s(d->c_drive[g], 8), 32767 - inhib) * 256;
            d->c_amp[g] = drone_follow(d->c_amp[g], goal);
            d->c_act[g] = drone_cell_follow(d->c_act[g], d->c_amp[g], 13, 2 + g);
        }
        for (os = 0u; os < 2u; os++) {
            float sub_l = 0.0f, sub_r = 0.0f;
            for (g = 0; g < 4u; g++) {
                float gainf_l, gainf_r;
                uint32_t half_bi = (uint32_t)(bi_s >> 1);
                uint32_t inc_l = st[g] > half_bi ? st[g] - half_bi : 0u;
                if (inc_l > (uint32_t)DRONE_MAXINC) inc_l = (uint32_t)DRONE_MAXINC;
                float valf_l = drone_cell_osc_f(d, 0u, g, inc_l, tri, sh, pmdep, swing, os,
                                                &pmsrc_l[g], &gainf_l);
                sub_l += valf_l * gainf_l;
                if (run_r) {
                    uint32_t inc_r = st[g] + half_bi;
                    if (inc_r > (uint32_t)DRONE_MAXINC) inc_r = (uint32_t)DRONE_MAXINC;
                    float valf_r = drone_cell_osc_f(d, 1u, g, inc_r, tri, sh, pmdep, swing, os,
                                                    &pmsrc_r[g], &gainf_r);
                    sub_r += valf_r * gainf_r;
                }
            }
            for (g = 0; g < 4u; g++) {
                d->prev[0][g] = pmsrc_l[g];
                if (run_r)
                    d->prev[1][g] = pmsrc_r[g];
            }
            os_l[os] = fm_tanh_adaa2(sub_l * 0.25f, &d->adaa_ear[0]);
            if (run_r) os_r[os] = fm_tanh_adaa2(sub_r * 0.25f, &d->adaa_ear[1]);
        }
        x = (int32_t)(dsp_hiir_2x_down(&d->hiir_ear[0], os_l[0], os_l[1]) * 32767.0f);
        hp = x - d->dci[0] + d->dco[0] - drone_div2s(d->dco[0], 9);
        d->dci[0] = x;
        d->dco[0] = hp;
        d->low[0] += (int32_t)(((int64_t)(hp - d->low[0]) * g1) >> 15);
        yl = soft_knee(d->low[0], 16000);
        if (run_r) {
            int32_t xr = (int32_t)(dsp_hiir_2x_down(&d->hiir_ear[1], os_r[0], os_r[1]) * 32767.0f);
            int32_t hpr = xr - d->dci[1] + d->dco[1] - drone_div2s(d->dco[1], 9);
            d->dci[1] = xr;
            d->dco[1] = hpr;
            d->low[1] += (int32_t)(((int64_t)(hpr - d->low[1]) * g1) >> 15);
            yr = soft_knee(d->low[1], 16000);
            if (d->st_mix < 32768)
                yr = yl + mulq15(yr - yl, d->st_mix);
            sd[i] += mulq15(((yl - yr) * 23593) >> 15, a);
            out[i] += mulq15(((yl + yr) * 23593) >> 15, a);
        } else {
            if (was_run_r)
                drone_sync_ear1(d);
            out[i] += mulq15((yl * 47186) >> 15, a);
        }
#else
        int32_t sum_l = 0, sum_r = 0;
        for (g = 0; g < 4u; g++) {
            int32_t neighbor = clamp(drone_src(act, g, d->ctl[DR_TOPO]), 0, 32767);
            int32_t inhib = drone_div2s(mulq15(neighbor, d->ctl[DR_CPL]), 1);
            int32_t goal;
            uint32_t half_bi = (uint32_t)(bi_s >> 1);
            uint32_t inc_l = st[g] > half_bi ? st[g] - half_bi : 0u;
            if (inc_l > (uint32_t)DRONE_MAXINC)
                inc_l = (uint32_t)DRONE_MAXINC;

            d->c_drive[g] = drone_cell_follow(d->c_drive[g], hold_g, 15, 2 + g);
            goal = mulq15(drone_div2s(d->c_drive[g], 8), 32767 - inhib) * 256;
            d->c_amp[g] = drone_follow(d->c_amp[g], goal);
            d->c_act[g] = drone_cell_follow(d->c_act[g], d->c_amp[g], 13, 2 + g);

            sum_l += drone_cell_osc_i(d, 0u, g, inc_l, tri, sh, pmdep, swing, &pmsrc_l[g]);
            if (run_r) {
                uint32_t inc_r = st[g] + half_bi;
                if (inc_r > (uint32_t)DRONE_MAXINC)
                    inc_r = (uint32_t)DRONE_MAXINC;
                sum_r += drone_cell_osc_i(d, 1u, g, inc_r, tri, sh, pmdep, swing, &pmsrc_r[g]);
            }
        }
        for (g = 0; g < 4u; g++) {
            d->prev[0][g] = pmsrc_l[g];
            if (run_r)
                d->prev[1][g] = pmsrc_r[g];
        }
        x = drone_div2s(sum_l, 2);
        hp = x - d->dci[0] + d->dco[0] - drone_div2s(d->dco[0], 9);
        d->dci[0] = x;
        d->dco[0] = hp;
        d->low[0] += (int32_t)(((int64_t)(hp - d->low[0]) * g1) >> 15);
        yl = soft_knee(d->low[0], 16000);
        if (run_r) {
            int32_t xr = drone_div2s(sum_r, 2);
            int32_t hpr = xr - d->dci[1] + d->dco[1] - drone_div2s(d->dco[1], 9);
            d->dci[1] = xr;
            d->dco[1] = hpr;
            d->low[1] += (int32_t)(((int64_t)(hpr - d->low[1]) * g1) >> 15);
            yr = soft_knee(d->low[1], 16000);
            if (d->st_mix < 32768)
                yr = yl + mulq15(yr - yl, d->st_mix);
            sd[i] += mulq15(((yl - yr) * 23593) >> 15, a);
            out[i] += mulq15(((yl + yr) * 23593) >> 15, a);
        } else {
            if (was_run_r)
                drone_sync_ear1(d);
            out[i] += mulq15((yl * 47186) >> 15, a);
        }
#endif
        was_run_r = run_r;
    }
    if (!bi && !d->bi_cur && !d->st_mix)
        drone_sync_ear1(d);
    (void)p;
}

static void drone_std_render(drone_mem_t *dm, drone_pt_t *d, const int16_t *p, const vmod_t *m,
                             int32_t *out, int32_t *sd, uint32_t n, const int32_t *tg,
                             const int32_t *fq, uint32_t bi)
{
    uint32_t st[4];
    uint32_t i, g, e;
    int32_t pg0 = dm->poly_init ? dm->poly_prev : 32768;
    int32_t pg1 = dm->poly_init ? dm->poly_g : 32768;
    int32_t g1 = 128 + ((d->ctl[DR_TONE] * 30236) >> 15);
    uint32_t rate = 1461u + (((uint32_t)d->ctl[DR_DRF] * 9u) >> 5);
    int was_run_r = (d->bi_cur > 0 || d->st_mix > 0);
    (void)p;
    for (i = 0; i < n; i++) {
        int32_t pg = (pg0 == pg1) ? pg1 : (pg0 + (((pg1 - pg0) * (int32_t)i) >> CTL_LOG2));
        int32_t a = mulq15(mulq15(amp_at(m, i), VOICE_FS), pg), yl;
        int ctl_chg = 0;
        int32_t bi_s, st_tgt;
        int run_r;
        if (d->snap_fade)
            a = mulq15(a, (int32_t)((i * 32768u) / n));
        if (d->bi_cur != (int32_t)bi)
            d->bi_cur = drone_follow_s(d->bi_cur, (int32_t)bi, 8);
        bi_s = d->bi_cur < 0 ? 0 : d->bi_cur;
        /* v5.24: Preserve subtle stereo width & ear phase spread even when BEAT=0 (unless V_MONO). */
        st_tgt = (bi || bi_s) ? 32768 : ((p[P_VOICE] == V_MONO) ? 0 : 12288);
        if (d->st_mix != st_tgt)
            d->st_mix = drone_follow_s(d->st_mix, st_tgt, 6);
        run_r = (bi_s > 0 || d->st_mix > 0);
        if (run_r && !was_run_r) {
            drone_sync_ear1(d);
            if (!bi && !bi_s) {
                d->ph[1][0] += 0x18000000u;
                d->ph[1][1] += 0x3C000000u;
                d->ph[1][2] += 0x62000000u;
                d->ph[1][3] += 0xA8000000u;
            }
        }
        for (e = 0; e < DR_NC; e++) {
            if (d->ctl[e] != tg[e]) {
                d->ctl[e] = drone_follow(d->ctl[e], tg[e]);
                ctl_chg = 1;
            }
        }
        if (ctl_chg) {
            rate = 1461u + (((uint32_t)d->ctl[DR_DRF] * 9u) >> 5);
            g1 = 128 + ((d->ctl[DR_TONE] * 30236) >> 15);
        }
        for (g = 0; g < 4u; g++) {
            uint32_t q = d->dph[g] >> 16;
            int32_t tri = q < 32768u ? (int32_t)q * 2 - 32768 : 98303 - (int32_t)q * 2;
            int32_t s;
            if (d->inc[g] != fq[g])
                d->inc[g] = drone_follow(d->inc[g], fq[g]);
            s = d->inc[g] + (((d->inc[g] >> 16) * mulq15(tri, d->ctl[DR_DRF])) >> 7);
            st[g] = (uint32_t)clamp(s, 0, DRONE_MAXINC);
            d->dph[g] += (rate * (8u + g)) >> 3;
        }
        if (run_r) {
            int32_t yr;
            int32_t off = bi_s >> 1;
            yl = drone_ear(d, 0, st, -off, g1);
            yr = drone_ear(d, 1, st, off, g1);
            if (d->st_mix < 32768)
                yr = yl + mulq15(yr - yl, d->st_mix);
            sd[i] += mulq15(((yl - yr) * 23593) >> 15, a);
            out[i] += mulq15(((yl + yr) * 23593) >> 15, a);
        } else {
            if (was_run_r)
                drone_sync_ear1(d);
            yl = drone_ear(d, 0, st, 0, g1);
            out[i] += mulq15((yl * 47186) >> 15, a);
        }
        was_run_r = run_r;
    }
    if (!bi && !d->bi_cur && !d->st_mix)
        drone_sync_ear1(d);
}

static void drone_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    static const uint32_t IV[4] = {0, 16384, 32768, 65536};
    static const int8_t DT[4] = {-3, -1, 1, 3};
    const int16_t *p = t->p;
    uint32_t k = (uint32_t)(t - trk) % NPART;
    uint32_t vi = (uint32_t)(v - t->v) % NVOICE;
    uint32_t i, g;
    drone_mem_t *dm = &drone_st[k];
    drone_pt_t *d = &drone_vpt[k][vi];
    uint32_t bi = p[P_E6] > 0 ? LFO_HZ_X100[p[P_E6] & 127] * DRONE_BEAT_K : 0u;
    uint32_t spr = (uint32_t)clamp(p[P_E0], 0, 127), det = (uint32_t)clamp(p[P_DETUNE], 0, 127);
    int32_t tg[DR_NC], fq[4], *sd;
    uint8_t want_cell = (uint8_t)(p[P_E2] >= 3);
    if (!n)
        return;
    if (n > CTL)
        n = CTL;
    drone_targets(p, m, tg);
    for (g = 0; g < 4u; g++) {
        uint64_t hz = ((uint64_t)m->inc * (65536u + IV[g] * spr / 127u)) >> 16;
        hz = (hz * (uint32_t)(65536 + DT[g] * (int32_t)det * 252 / 127)) >> 16;
        fq[g] = (int32_t)(hz > DRONE_MAXINC ? DRONE_MAXINC : hz);
    }
    if (!d->ready) {
        memset(d, 0, sizeof *d);
        for (g = 0; g < 4u; g++) {
            d->ph[0][g] = d->ph[1][g] = g * 0x19234567u;
            d->dph[g] = g * 0x39123457u;
            d->inc[g] = fq[g];
        }
        for (i = 0; i < DR_NC; i++)
            d->ctl[i] = tg[i];
        d->bi_cur = (int32_t)bi;
        d->st_mix = bi ? 32768 : 0;
        d->last_cell = want_cell;
        d->snap_fade = (m->amp0 > 0) ? 1u : 0u;
        d->ready = 1;
    }
    sd = dm->side + (CTL - n);
    if ((bi || d->bi_cur || d->st_mix || p[P_VOICE] != V_MONO) && !dm->sd) {
        for (i = 0; i < CTL; i++)
            dm->side[i] = 0;
        dm->sd = 1;
    }
    if (want_cell != d->last_cell && d->xf_rem == 0u) {
        d->xf_rem = 256u;
        d->xf_to_cell = want_cell;
    }
    if (d->xf_rem == 0u) {
        if (want_cell)
            drone_cell_render(dm, d, p, m, out, sd, n, tg, fq, bi);
        else
            drone_std_render(dm, d, p, m, out, sd, n, tg, fq, bi);
    } else {
        /* v5.27: Smooth 256-sample (5.8 ms) crossfade between STD and CELL topologies */
        drone_pt_t d_old = *d;
        int32_t tmp_old[CTL], tmp_new[CTL], sd_old[CTL], sd_new[CTL];
        for (i = 0; i < n; i++)
            tmp_old[i] = tmp_new[i] = sd_old[i] = sd_new[i] = 0;
        if (d->last_cell) {
            drone_cell_render(dm, &d_old, p, m, tmp_old, sd_old, n, tg, fq, bi);
            drone_std_render(dm, d, p, m, tmp_new, sd_new, n, tg, fq, bi);
        } else {
            drone_std_render(dm, &d_old, p, m, tmp_old, sd_old, n, tg, fq, bi);
            drone_cell_render(dm, d, p, m, tmp_new, sd_new, n, tg, fq, bi);
        }
        uint32_t rem = d->xf_rem;
        for (i = 0; i < n; i++) {
            uint32_t done = (rem <= 256u) ? (256u - rem) : 256u;
            int32_t w = (int32_t)((done * 32768u) / 256u);
            out[i] += tmp_old[i] + mulq15(tmp_new[i] - tmp_old[i], w);
            sd[i] += sd_old[i] + mulq15(sd_new[i] - sd_old[i], w);
            if (rem > 0u) rem--;
        }
        d->xf_rem = (uint16_t)rem;
        if (rem == 0u)
            d->last_cell = d->xf_to_cell;
    }
    d->snap_fade = 0u;
}

static const preset_t DRONE_PRESETS[] = {
    /* {SPREAD, COUPLE, TOPO, CHAR, DRIFT, TONE, BEAT, HOLD}, {A D S R}, fenv, mono */
    {"STILL AIR",  {  0,  12, 0,  18,  32,  76,   0, 0}, { 82,  90, 112,  96}, 0, 1, FX(0,  0, 20, 60), PAT(5)},
    {"OPEN FIFTH", {127,  28, 0,  28,  24,  88,   0, 0}, { 76,  88, 116,  94}, 0, 1, FX(0,  0, 20, 60), PAT(5)},
    {"SLOW CHAIN", { 72,  54, 1,  48,  64,  62,   0, 0}, { 90,  96, 120, 104}, 0, 1, FX(0, 20,  0, 70), PAT(5)},
    {"DARK RING",  {108,  78, 2,  74,  48,  42,   0, 0}, { 72,  92, 110, 100}, 0, 1, FX(0,  0, 30, 80), PAT(5)},
    {"SWARM",      {  8,  42, 0,  40,  90,  80,   0, 0}, { 84,  94, 118, 108}, 0, 1, FX(0, 30,  0, 60), PAT(5)},
    {"THETA",      {  0,   0, 0,   0,   0, 100,  91, 0}, { 80,  60, 127,  90}, 0, 1, FX(0,  0,  0, 30), PAT(5)},
    {"ALPHA",      {  0,  20, 2,   0,  10,  90, 101, 0}, { 80,  60, 127,  90}, 0, 1, FX(0,  0,  0, 40), PAT(5)},
    {"DELTA",      { 64,  10, 1,  10,  10,  70,  70, 0}, { 90,  60, 127, 100}, 0, 1, FX(0,  0,  0, 40), PAT(5)},
    {"GAMMA",      {  0,   0, 0,  20,   0, 110, 127, 0}, { 60,  60, 127,  80}, 0, 1, FX(0,  0,  0, 20), PAT(5)},
    /* Caravel 1.2.2 CELL mode presets (indices 9..19) */
    {"CELL AIR",   {127,  63, 3,   2,  80,  75,   0, 0}, { 96,  90, 118, 110}, 0, 1, FX(0,  0, 20, 65), PAT(5)},
    {"CELL CHAIN",   { 68,   0, 4,   0,  19,  35,   0, 0}, { 84,  90, 112, 100}, 0, 1, FX(0,  0, 20, 60), PAT(5)},
    {"CELL RING",   { 31, 107, 5,  20,  33,  31,   0, 0}, { 70,  90, 108,  92}, 0, 1, FX(0,  0, 25, 65), PAT(5)},
    {"GLASS CHOIR", {  0,  91, 3,  89,  53, 127,   0, 0}, {100,  90, 118, 112}, 0, 1, FX(0, 12, 24, 70), PAT(5)},
    {"TIDE",       { 78,  24, 5,   0,  23,  59,   0, 0}, {105,  90, 120, 115}, 0, 1, FX(0, 10, 20, 75), PAT(5)},
    {"IRON BELLS", {113, 127, 5,  47,  14, 103,   0, 0}, { 40, 100, 100, 110}, 0, 1, FX(0,  0, 30, 70), PAT(5)},
    {"SUB FOG",    {  0,   8, 4,  70, 127,  15,   0, 0}, { 95,  90, 125, 100}, 0, 1, FX(0,  0, 20, 70), PAT(5)},
    {"CELL SWARM", { 30,  42, 3,  88, 123,  63,   0, 0}, { 80,  90, 112,  90}, 0, 1, FX(0, 15, 20, 60), PAT(5)},
    {"STATIC",     { 15, 127, 3,  90,  13, 120,   0, 0}, { 75,  90, 112,  95}, 0, 1, FX(0,  0, 25, 65), PAT(5)},
    {"RUST",       { 75,  70, 5, 102,  45, 127,   0, 0}, { 60,  90, 110, 100}, 0, 1, FX(0,  0, 20, 60), PAT(5)},
    {"MOON PULSE", {  0,  89, 5,   0,  19,  26,   0, 0}, { 85,  90, 115, 105}, 0, 1, FX(0,  0, 30, 75), PAT(5)},
    /* v5.26 Expansion: 18 distinct polyphonic, CELL+BEAT, sub-bass, metallic/chaotic & HOLD=1 presets (20..37) */
    {"POLY GLASS PAD", { 92,  36, 0,  24,  58, 116,   0, 0}, { 88,  94, 118, 106}, 0, 0, FX(0, 28, 30, 82), PAT(5)},
    {"POLY BRASS DRN", {118,  64, 1,  82,  42,  68,   0, 0}, { 68,  86, 114,  92}, 0, 0, FX(4, 18, 16, 64), PAT(5)},
    {"POLY CHORD CEL", {104,  52, 3,  44,  66,  94,   0, 0}, { 82,  92, 116, 104}, 0, 0, FX(0, 32, 28, 86), PAT(5)},
    {"POLY SHIMMER",   {127,  88, 5,  62,  98, 124,   0, 0}, { 96,  98, 120, 112}, 0, 0, FX(0, 40, 38, 92), PAT(5)},
    {"CELL THETA",     { 18,  34, 3,  26,  38,  86,  91, 0}, { 84,  88, 122,  96}, 0, 1, FX(0, 16, 22, 68), PAT(5)},
    {"CELL ALPHA",     { 42,  58, 4,  34,  28,  98, 101, 0}, { 78,  84, 124,  94}, 0, 1, FX(0, 22, 26, 72), PAT(5)},
    {"CELL DELTA",     { 84,  22, 5,  48,  52,  64,  70, 0}, { 92,  94, 126, 108}, 0, 1, FX(0, 14, 24, 78), PAT(5)},
    {"CELL GAMMA",     { 28,  76, 3,  56,  44, 118, 127, 0}, { 54,  72, 120,  86}, 0, 1, FX(2, 20, 18, 62), PAT(5)},
    {"ABYSS SUB",      { 12,  18, 1,  38,  16,  12,   0, 0}, { 72,  96, 127,  98}, 0, 1, FX(8,  0, 10, 48), PAT(5)},
    {"TECTONIC BASS",  { 64,  84, 2,  92,  32,  24,  54, 0}, { 62,  90, 122,  90}, 0, 1, FX(14, 8, 14, 52), PAT(2)},
    {"SUB REACTOR",    { 36,  96, 4,  68,  24,  18,  82, 0}, { 80,  94, 126, 100}, 0, 1, FX(12, 0, 18, 60), PAT(5)},
    {"FERRO RING",     {122, 118, 2, 114,  84, 108,   0, 0}, { 36,  88, 108,  96}, 0, 1, FX(16, 18, 32, 74), PAT(7)},
    {"VOID SCRAPE",    { 96, 127, 4, 122, 116,  88,  46, 0}, { 48,  92, 112, 102}, 0, 1, FX(18, 24, 28, 78), PAT(8)},
    {"PLASMA SWARM",   { 44, 106, 5, 108, 127, 114, 112, 0}, { 58,  88, 114,  94}, 0, 0, FX(10, 34, 34, 82), PAT(5)},
    {"HOLD CATHEDRAL", {116,  48, 3,  32,  54,  96,   0, 1}, {108,  96, 124, 118}, 0, 0, FX(0, 36, 42, 96), PAT(5)},
    {"HOLD FACTORY",   { 88, 112, 4, 116,  68,  52,  86, 1}, { 52,  90, 120, 104}, 0, 1, FX(22, 14, 26, 70), PAT(8)},
    {"HOLD VAPOR",     {127,  26, 0,  14,  86,  82,   0, 1}, {112,  98, 122, 116}, 0, 0, FX(0, 42, 38, 94), PAT(5)},
    {"HOLD MONOLITH",  { 52, 124, 2,  98,  22,  34,  62, 1}, { 86,  94, 126, 112}, 0, 1, FX(16, 12, 32, 84), PAT(5)},
};

static const engine_t ENG_DRONE = {
    .name = "DRONE",
    .page_title = {"NETWORK", "MOVE"},
    .edit = {
        PU("SPREAD", F_PCT,   0, 127,  0, 0),
        PU("COUPLE", F_PCT,   0, 127, 12, 0),
        PN("TOPO",   F_ENUM,  0, 5,    0, N_DRONE_TOPO),
        PU("CHAR",   F_PCT,   0, 127, 18, 0),
        PU("DRIFT",  F_PCT,   0, 127, 32, 0),
        PU("TONE",   F_PCT,   0, 127, 76, 0),
        PU("BEAT",   F_LFOHZ, 0, 127,  0, 0),
        PU("HOLD",   F_ONOFF, 0, 1,    0, 0),
    },
    .presets = DRONE_PRESETS,
    .npresets = NELEM(DRONE_PRESETS),
    .knob = {P_E1, P_E3, P_E4, P_E5},
    .poly = DRONE_POLY,
    .note_on = drone_note_on,
    .render = drone_render,
    .desc = drone_desc,
    .block = drone_block,
};
