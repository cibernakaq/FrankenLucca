/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 bonszaimusic (Caravel), Felucca Unleashed Contributors
 *
 * Independent per-track LFO 2 (LFO > LFO 2A & LFO 2B, plus MOD sources LFO2 / S&H2 / SLEW2):
 *   - Lives outside track_t.p[] so P_COUNT and project formats remain 100% compatible.
 *   - Own xorshift32 RNG (never disturbs Felucca's shared rng() or golden renders). */
#ifndef UNLEASHED_CARAVEL_LFO2_H
#define UNLEASHED_CARAVEL_LFO2_H

enum { L2_RATE, L2_WAVE, L2_PHASE, L2_FADE, L2_SYNC, L2_TRIG, L2_POL, L2_N };

typedef struct {
    uint8_t p[L2_N]; /* RATE 0..127, WAVE 0..4, PHASE 0..127, FADE 0..127, SYNC 0..10, TRIG 0..1, POL 0..1 */
} lfo2_cfg_t;

typedef struct {
    uint32_t ph, rnd;
    int32_t val, fade;
    int16_t prev;
    int16_t chao_y;
    uint16_t chao_cx;
    uint8_t done;
} lfo2_st_t;

static lfo2_cfg_t lfo2_cfg[NTRK];
static lfo2_st_t lfo2_st[NTRK];
static uint32_t lfo2_perlin_cyc[NTRK];
static uint8_t lfo2_inited;

static void lfo2_ensure_defaults(void)
{
    if (!lfo2_inited) {
        uint32_t i;
        for (i = 0; i < NTRK; i++) {
            memset(&lfo2_cfg[i], 0, sizeof(lfo2_cfg_t));
            lfo2_cfg[i].p[L2_RATE] = 48u;
            lfo2_st[i].ph = 0;
            lfo2_st[i].rnd = 0x517CC1B7u ^ ((i + 1u) * 0x9E3779B9u);
            lfo2_st[i].val = 0;
            lfo2_st[i].fade = 32767;
            lfo2_st[i].prev = 0;
            lfo2_st[i].chao_y = 0;
            lfo2_st[i].chao_cx = (uint16_t)(0x3A17u + i * 1973u);
        }
        lfo2_inited = 1u;
    }
}

static int32_t lfo2_sh_of(uint32_t ti)
{
    uint32_t r = lfo2_st[ti % NTRK].rnd;
    return r ? (int32_t)(r >> 16) - 32768 : 0;
}

static int32_t lfo2_val_of(uint32_t ti)
{
    uint32_t k = ti % NTRK;
    const lfo2_st_t *s = &lfo2_st[k];
    int32_t v = mulq15(s->val, s->fade);
    return (ul_smat_has[k] & 4u) && ul_smat_ldep2[k] < 32767 ? mulq15(v, ul_smat_ldep2[k]) : v;
}

static int32_t lfo2_slew_of(uint32_t ti)
{
    const lfo2_st_t *s = &lfo2_st[ti % NTRK];
    int32_t sh = lfo2_sh_of(ti);
    return s->prev + (((sh - s->prev) * (int32_t)(s->ph >> 17)) >> 15);
}

static int lfo2_is_uni(uint32_t ti)
{
    return lfo2_cfg[ti % NTRK].p[L2_POL] != 0u;
}

static void lfo2_retrig(uint32_t ti)
{
    lfo2_cfg_t *c;
    lfo2_st_t *s;
    lfo2_ensure_defaults();
    if (ti >= NTRK)
        return;
    c = &lfo2_cfg[ti];
    if (c->p[L2_TRIG]) /* FREE */
        return;
    s = &lfo2_st[ti];
    s->ph = (uint32_t)c->p[L2_PHASE] << 25;
    s->fade = c->p[L2_FADE] ? 0 : 32767;
    s->done = 0u;
    lfo2_perlin_cyc[ti] = 0u;
    ul_lfo2_dly_rem[ti] = (uint16_t)(((uint32_t)ul_lfo_pro[ti][1].delay_ms * 10u * (FS / 100u)) / (100u * CTL));
}

static int32_t lfo2_perlin_wave(uint32_t ti, uint32_t ph)
{
    uint32_t seg = (lfo2_perlin_cyc[ti] << 2) + (ph >> 30);
    int32_t t = (int32_t)((ph >> 15) & 32767u);
    int32_t t2 = (t * t) >> 15;
    int32_t t3 = (t2 * t) >> 15;
    int32_t p = 6 * t2 - 15 * t + 10 * 32768;
    int32_t w = ((t3 >> 4) * p) >> 11;
    int32_t g0 = lfo_perlin_grad(ti + NTRK, seg), g1 = lfo_perlin_grad(ti + NTRK, seg + 1u);
    int32_t d0 = (g0 * t) >> 15;
    int32_t d1 = (g1 * (t - 32768)) >> 15;
    return clamp(d0 + (((d1 - d0) * w) >> 15), -32767, 32767);
}

static uint32_t lfo2_sync_inc(uint32_t ti, uint32_t sync_val)
{
    uint32_t cyc = div_samples(LSYNC_DIV[sync_val % NELEM(LSYNC_DIV)]);
    uint8_t dot = ul_lfo_pro[ti % NTRK][1].dotted;
    if (dot == 1u) cyc = cyc * 3u / 2u;
    else if (dot == 2u) cyc = cyc * 3u / 4u;
    else if (dot == 3u) cyc = cyc * 3u / 8u;
    uint32_t q, r;
    cyc = cyc ? cyc : 1u;
    q = 0xFFFFFFFFu / cyc;
    r = 0xFFFFFFFFu % cyc;
    return q * CTL + (r * CTL + CTL) / cyc;
}

static void lfo2_tick(uint32_t ti)
{
    lfo2_cfg_t *c;
    lfo2_st_t *s;
    uint32_t old, inc;
    int32_t v;

    lfo2_ensure_defaults();
    if (ti >= NTRK)
        return;
    c = &lfo2_cfg[ti];
    s = &lfo2_st[ti];
    old = s->ph;
    inc = c->p[L2_SYNC] ? lfo2_sync_inc(ti, c->p[L2_SYNC]) : LFO_INC[c->p[L2_RATE] & 127u];
    if (ul_lfo2_dly_rem[ti] > 0u) {
        ul_lfo2_dly_rem[ti]--;
        s->val = c->p[L2_POL] ? 16384 : 0;
        return;
    }
    if (ul_lfo_pro[ti][1].oneshot && s->done) {
        return;
    }
    s->ph += inc;
    if (s->ph < old) {
        if (ul_lfo_pro[ti][1].oneshot) {
            s->ph = 0xFFFFFFFFu;
            s->done = 1u;
        }
        uint32_t r = s->rnd ? s->rnd : 0x9E3779B9u;
        s->prev = (int16_t)lfo2_sh_of(ti);
        r ^= r << 13;
        r ^= r >> 17;
        r ^= r << 5;
        s->rnd = r;
        lfo2_perlin_cyc[ti]++;
    }
    if (c->p[L2_WAVE] == 5u && ((s->ph ^ old) >> 31))
        st_lfo_chao_step(&s->chao_y, &s->chao_cx);
    switch (c->p[L2_WAVE]) {
    case 1u:  v = ul_osc_tri_blamp(s->ph, 0u); break;
    case 2u:  v = (int32_t)(s->ph >> 16) - 32768; break;
    case 3u:  v = s->ph < 0x80000000u ? 32767 : -32767; break;
    case 4u:  v = lfo2_sh_of(ti); break;
    case 5u:  v = st_chao_wave(s->ph, s->chao_y, s->chao_cx); break;
    case 6u:  v = ul_shaper_eval(ti, 1u, s->ph); break;
    case 7u:  v = lfo2_perlin_wave(ti, s->ph); break;
    case 8u:  v = ul_lfo_v100_wave_lorenz(ti, 1u, s->ph); break;
    case 9u:  v = ul_lfo_v100_wave_rossler(ti, 1u, s->ph); break;
    case 10u: v = ul_lfo_v100_wave_path2d(ti, 1u, s->ph); break;
    default:  v = osc_sine(s->ph); break;
    }
    if (c->p[L2_POL])
        v = (v + 32768) >> 1;
    s->val = v;
    if (s->fade < 32767) {
        int32_t step = (int32_t)(ENV_LIN[c->p[L2_FADE] & 127u] >> 9);
        s->fade = c->p[L2_FADE] ? clamp(s->fade + (step ? step : 1), 0, 32767) : 32767;
    }
}

#endif /* UNLEASHED_CARAVEL_LFO2_H */
