/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Theo Dainis (Tessera), Felucca Unleashed Contributors
 * Tessera Suite (v0.17): 13 Live Algorithmic Generators, ANSWER, STEP EVOLVE / ACC / SEED + KEYS,
 * TWEAK (FOLLOW / LOGIC / BRANCH), GRAVITY, SEQ DIR (PEND / FOLD / DRUNK) & Print-to-1024-Steps. */
#ifndef UNLEASHED_TS_GEN_C
#define UNLEASHED_TS_GEN_C

static inline uint32_t ts_rng(uint32_t *s)
{
    uint32_t x = *s ? *s : 0x9E3779B9u;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *s = x;
    return x;
}

static uint32_t ts_hash(uint32_t a, uint32_t b)
{
    uint32_t x = a ^ (b * 0x9E3779B1u);
    x ^= x >> 16;
    x *= 0x85EBCA6Bu;
    x ^= x >> 13;
    x *= 0xC2B2AE35u;
    x ^= x >> 16;
    return x;
}

static void ts_reset_track_seed(uint32_t ti)
{
    ti %= NTRK;
    ts_trk_cfg_t *c = &ts_cfg.trk[ti];
    ts_trk_run_t *r = &ts_run[ti];
    uint32_t sd = c->seed ? c->seed : (uint32_t)(101u + ti * 37u);
    r->rng = sd * 2654435761u + 1u;
    r->reg = (ts_hash(sd, ti) | 1u);
    r->step_idx = 0u;
    r->pos_a = r->pos_b = 0u;
    r->poly_idx = 0u;
    r->poly_step = 0u;
    r->sr_n = 0u;
    r->ch_idx = 0u;
    r->ch_bar = 0u;
    r->dir_pos = 0u;
    r->dir_rev = 0u;
    r->step_cnt = 0u;
    r->ev_bar_cnt = r->se_bar_cnt = 0u;
}

/* Convert scale degree (possibly negative or multi-octave) to MIDI note in track's scale */
static uint8_t ts_deg_to_note(const track_t *t, int32_t deg, int32_t base_oct)
{
    uint32_t ti = trk_index(t);
    uint32_t ms = ts_cfg.trk[ti].micro_scl;
    if (ms >= 1u && ms <= TS_MICRO_COUNT) {
        /* Built-in microtonal scales address degrees relative to C4=60 */
        int32_t cnt = (int32_t)(TS_MICRO_SCALE[ms - 1u].count ? TS_MICRO_SCALE[ms - 1u].count : 12u);
        return (uint8_t)clamp(60 + (base_oct - 4) * cnt + deg, 24, 108);
    }
    if (ms >= TS_MICRO_COUNT + 2u) {
        uint32_t sslot = ms - (TS_MICRO_COUNT + 2u);
        if (sslot < ul_scala_count() && ul_scala_bank[sslot].valid && ul_scala_bank[sslot].count) {
            int32_t cnt = (int32_t)ul_scala_bank[sslot].count;
            return (uint8_t)clamp(60 + (base_oct - 4) * cnt + deg, 24, 108);
        }
    }
    uint32_t mask = scale_mask(t), i, c = 0u;
    uint8_t pcs[12];
    if (mask == 0xFFFu) mask = SCALE_MASK[1];
    for (i = 0; i < 12u; i++)
        if ((mask >> i) & 1u) pcs[c++] = (uint8_t)i;
    if (!c) { pcs[0] = 0u; c = 1u; }
    int32_t o = deg >= 0 ? deg / (int32_t)c : -((-deg + (int32_t)c - 1) / (int32_t)c);
    int32_t idx = deg - o * (int32_t)c;
    int32_t semi = (int32_t)t->p[P_ROOT] + t->p[P_TRANS] + (base_oct + 1 + o) * 12 + (int32_t)pcs[idx];
    return (uint8_t)clamp(semi, 24, 108);
}

/* Snapshot pattern/keys into track seed source (STEP AS SEED) */
static void ts_learn_source(uint32_t ti)
{
    ts_trk_cfg_t *c = &ts_cfg.trk[ti];
    ts_trk_run_t *r = &ts_run[ti];
    uint32_t i, cnt = 0u, st;
    if (!c->sd_src) { r->src_len = 0u; return; }
    if (c->sd_src == NTRK + 1u) {
        /* KEYS capture uses ts_run[ti].an_note 64-note buffer */
        cnt = r->an_n > 64u ? 64u : r->an_n;
        for (i = 0; i < cnt; i++) r->src_notes[i] = r->an_note[i];
        r->src_len = (uint8_t)cnt;
    } else {
        uint32_t src_ti = (c->sd_src - 1u) % NTRK;
        const track_t *st_trk = &trk[src_ti];
        uint32_t plen = st_trk->p[P_SLEN] > 0 ? (uint32_t)st_trk->p[P_SLEN] : 16u;
        if (plen > NSTEP) plen = NSTEP;
        for (i = 0; i < plen && cnt < 64u; i++) {
            if (st_trk->step[i].time == ST_NOTE && st_trk->step[i].n)
                r->src_notes[cnt++] = st_trk->step[i].note[0];
        }
        r->src_len = (uint8_t)cnt;
    }
    /* Train 8x4 Markov transition table from source notes */
    for (i = 0; i < 8u; i++)
        for (st = 0; st < 4u; st++)
            r->mk_hist[i][st] = (uint8_t)((i + st + 1u) & 7u);
    if (r->src_len >= 2u) {
        for (i = 0; i + 1u < r->src_len; i++) {
            uint32_t a = r->src_notes[i] % 8u, b = r->src_notes[i + 1u] % 8u;
            r->mk_hist[a][3] = r->mk_hist[a][2];
            r->mk_hist[a][2] = r->mk_hist[a][1];
            r->mk_hist[a][1] = r->mk_hist[a][0];
            r->mk_hist[a][0] = (uint8_t)b;
        }
    }
}

/* Bjorklund Euclidean rhythm hit test */
static inline int ts_euclid_hit(uint32_t step, uint32_t steps, uint32_t pulses, uint32_t rot)
{
    if (!steps || !pulses) return 0;
    if (pulses >= steps) return 1;
    uint32_t s = (step + rot) % steps;
    return (((s * pulses) % steps) < pulses);
}

/* Per Norgard's Infinity Series (integer value for step n >= 0) */
static int32_t ts_infinity_series(uint32_t n)
{
    int32_t acc = 0;
    uint32_t x = n, bit_idx = 0u, bits[20], k;
    for (bit_idx = 0u; bit_idx < 20u && x > 0u; bit_idx++) {
        bits[bit_idx] = x & 1u;
        x >>= 1;
    }
    for (k = bit_idx; k > 0u; k--) {
        if (bits[k - 1u]) acc += 1;
        else              acc = -acc;
    }
    return acc;
}

/* Shared MORPH 16-bit rhythm presets */
static const uint16_t TS_MORPH_PATS[8] = {
    0x8888u, 0xAAAAu, 0x9248u, 0xA5A5u, 0x8421u, 0xDB6Du, 0xFFFFu, 0x8080u
};

/* Chord progression degree tables (degrees 0..6 in scale) */
static const uint8_t TS_CH_PROGS[7][4] = {
    {0, 4, 5, 3}, /* POP I-V-vi-IV */
    {0, 5, 3, 4}, /* 50S I-vi-IV-V */
    {1, 4, 0, 5}, /* 251 ii-V-I-vi */
    {0, 3, 6, 2}, /* CIRCLE I-IV-vii-iii */
    {0, 3, 0, 3}, /* TWO I-IV */
    {0, 0, 4, 0}, /* DRONE I-I-V-I */
    {0, 2, 5, 4}, /* WALK I-iii-vi-V */
};

static uint8_t ts_clamp_oct_note(const track_t *t, uint8_t note, int32_t base_oct, int32_t oct_span)
{
    uint32_t ti = trk_index(t);
    uint32_t ms = ts_cfg.trk[ti].micro_scl;
    if (ms >= 1u && ms <= TS_MICRO_COUNT) {
        int32_t cnt = (int32_t)(TS_MICRO_SCALE[ms - 1u].count ? TS_MICRO_SCALE[ms - 1u].count : 12u);
        int32_t lo = clamp(60 + (base_oct - 4) * cnt, 24, 108);
        int32_t hi = clamp(lo + oct_span * cnt - 1, lo, 108);
        int32_t n = (int32_t)note;
        while (n < lo && n + cnt <= hi) n += cnt;
        while (n > hi && n - cnt >= lo) n -= cnt;
        return (uint8_t)clamp(n, 24, 108);
    }
    if (ms >= TS_MICRO_COUNT + 2u) {
        uint32_t sslot = ms - (TS_MICRO_COUNT + 2u);
        if (sslot < ul_scala_count() && ul_scala_bank[sslot].valid && ul_scala_bank[sslot].count) {
            int32_t cnt = (int32_t)ul_scala_bank[sslot].count;
            int32_t lo = clamp(60 + (base_oct - 4) * cnt, 24, 108);
            int32_t hi = clamp(lo + oct_span * cnt - 1, lo, 108);
            int32_t n = (int32_t)note;
            while (n < lo && n + cnt <= hi) n += cnt;
            while (n > hi && n - cnt >= lo) n -= cnt;
            return (uint8_t)clamp(n, 24, 108);
        }
    }
    int32_t root = t->p[P_ROOT] + t->p[P_TRANS];
    int32_t lo = clamp(root + (base_oct + 1) * 12, 24, 108);
    int32_t hi = clamp(lo + oct_span * 12 - 1, lo, 108);
    int32_t n = (int32_t)note;
    while (n < lo && n + 12 <= hi) n += 12;
    while (n > hi && n - 12 >= lo) n -= 12;
    return (uint8_t)clamp(n, 24, 108);
}

/* Single-step generative synthesis engine: returns step_t to play on this step */
static void ts_gen_step(track_t *t, uint32_t ti, uint32_t step_idx, step_t *out)
{
    ts_trk_cfg_t *c = &ts_cfg.trk[ti];
    ts_trk_run_t *r = &ts_run[ti];
    uint32_t i;
    int32_t base_oct = c->base_oct ? clamp((int32_t)c->base_oct, 1, 6) : 4;
    int32_t oct_span = c->oct_span ? clamp((int32_t)c->oct_span, 1, 4) : 2;
    memset(out, 0, sizeof *out);
    out->time = ST_REST;
    if (!c->mode) return;

    /* Apply source seeding when enabled */
    if (c->sd_src && !r->src_len) ts_learn_source(ti);

    switch (c->mode) {
    case TS_ENG_TURING: {
        uint32_t len = (uint32_t)ts_cord_gen_val(ti, TS_CD_TUR_LEN, (int32_t)clamp(c->tur_len, 2, 32), 2, 32);
        uint32_t prob = (uint32_t)ts_cord_gen_val(ti, TS_CD_TUR_PROB, (int32_t)c->tur_prob, 0, 100);
        int32_t span = (c->tur_span && c->tur_span != 2u) ? clamp((int32_t)c->tur_span, 1, 4) : oct_span;
        uint32_t mask = (len >= 32u) ? 0xFFFFFFFFu : ((1u << len) - 1u);
        uint32_t lsb = (r->reg >> (len - 1u)) & 1u;
        /* Canonical Music Thing Turing Machine (32-bit Whitwell 2012): 0%=locked, 50%=max entropy, 100%=2x inverted */
        if (prob >= 100u || (prob > 0u && (ts_rng(&r->rng) % 100u) < prob))
            lsb ^= 1u;
        r->reg = ((r->reg << 1) | lsb) & mask;
        r->step_idx = (uint8_t)((r->step_idx + 1u) % len);
        uint32_t dac8 = (uint32_t)((r->reg ^ (r->reg >> 1)) & 0xFFu);
        r->cv_q7 = (uint8_t)(dac8 >> 1);
        if (r->reg & 1u) {
            int32_t deg = (int32_t)((dac8 * (uint32_t)(7 * span)) >> 8);
            uint8_t nt = ts_deg_to_note(t, deg, base_oct);
            if (c->sd_src && r->src_len && (c->sd_keep == TS_KEEP_PITCH || (ts_rng(&r->rng) % 100u) < c->sd_gravity))
                nt = ts_clamp_oct_note(t, r->src_notes[r->step_idx % r->src_len], base_oct, span);
            out->note[0] = nt; out->n = 1u; out->time = ST_NOTE;
            step_set_vel(out, 80u + ((dac8 * 47u) >> 8));
        }
        break;
    }
    case TS_ENG_EUCLID: {
        uint32_t steps = clamp(c->euc_steps, 1, 32);
        uint32_t pulses = (uint32_t)ts_cord_gen_val(ti, TS_CD_EUC_PULSES, (int32_t)c->euc_pulses, 0, (int32_t)steps);
        uint32_t rot = (uint32_t)ts_cord_gen_val(ti, TS_CD_EUC_ROT, (int32_t)c->euc_rot, 0, (int32_t)steps);
        int hit = ts_euclid_hit(r->step_idx, steps, pulses, rot);
        if (c->sd_src && r->src_len && c->sd_keep == TS_KEEP_RHY) {
            const track_t *st = &trk[(c->sd_src - 1u) % NTRK];
            hit = (st->step[step_idx % (uint32_t)clamp(st->p[P_SLEN], 1, (int32_t)NSTEP)].time == ST_NOTE);
        }
        if (hit) {
            int32_t deg = (int32_t)(ts_hash(c->seed, r->step_idx) % (uint32_t)(7 * oct_span));
            uint8_t nt = ts_deg_to_note(t, deg, base_oct);
            if (c->sd_src && r->src_len)
                nt = ts_clamp_oct_note(t, r->src_notes[r->step_idx % r->src_len], base_oct, oct_span);
            out->note[0] = nt; out->n = 1u; out->time = ST_NOTE;
            step_set_vel(out, (r->step_idx % 4u == 0u) ? 115u : 92u);
        }
        r->step_idx = (uint8_t)((r->step_idx + 1u) % steps);
        break;
    }
    case TS_ENG_MARKOV: {
        uint32_t dens = (uint32_t)ts_cord_gen_val(ti, TS_CD_MKV_DENS, (int32_t)clamp(c->mkv_dens, 5, 100), 5, 100);
        uint32_t leap = (uint32_t)ts_cord_gen_val(ti, TS_CD_MKV_LEAP, (int32_t)c->mkv_leap, 0, 100);
        int32_t span = (c->mkv_span && c->mkv_span != 2u) ? clamp((int32_t)c->mkv_span, 1, 4) : oct_span;
        if ((ts_rng(&r->rng) % 100u) < dens) {
            uint32_t st = (uint32_t)clamp((int32_t)r->cur_state, 0, 7 * span - 1), nxt;
            if (c->sd_src && r->src_len >= 2u && (ts_rng(&r->rng) % 100u) >= leap / 2u) {
                nxt = r->mk_hist[st & 7u][ts_rng(&r->rng) & 3u] % (uint32_t)(7 * span);
            } else {
                int32_t max_j = 1 + (int32_t)(leap * 6u / 100u);
                int32_t delta = (int32_t)(ts_rng(&r->rng) % (uint32_t)(2 * max_j + 1)) - max_j;
                nxt = (uint32_t)clamp((int32_t)st + delta, 0, 7 * span - 1);
            }
            r->cur_state = (uint8_t)nxt;
            out->note[0] = ts_deg_to_note(t, (int32_t)nxt, base_oct);
            out->n = 1u; out->time = ST_NOTE;
            step_set_vel(out, 80u + (ts_rng(&r->rng) & 39u));
            r->cv_q7 = (uint8_t)((nxt * 16u) & 127u);
        }
        break;
    }
    case TS_ENG_MORPH: {
        /* Toussaint (2005/2013) deterministic 1D Optimal Transport / Necklace Swap-Distance Morph */
        uint16_t ma = TS_MORPH_PATS[c->mrp_a & 7u], mb = TS_MORPH_PATS[c->mrp_b & 7u];
        uint32_t bit = r->step_idx & 15u;
        int32_t pos = ts_cord_gen_val(ti, TS_CD_MRP_POS, (int32_t)c->mrp_pos, 0, 127);
        int32_t span = (c->mrp_span && c->mrp_span != 2u) ? clamp((int32_t)c->mrp_span, 1, 4) : oct_span;
        uint8_t pa[16], pb[16];
        uint32_t na = 0u, nb = 0u, k;
        uint16_t mcur = 0u;
        for (k = 0u; k < 16u; k++) {
            if ((ma >> (15u - k)) & 1u) pa[na++] = (uint8_t)k;
            if ((mb >> (15u - k)) & 1u) pb[nb++] = (uint8_t)k;
        }
        if (na == 0u && nb == 0u) mcur = 0u;
        else if (na == 0u) mcur = (pos >= 64) ? mb : 0u;
        else if (nb == 0u) mcur = (pos <= 64) ? ma : 0u;
        else {
            uint32_t nmax = na > nb ? na : nb;
            for (k = 0u; k < nmax; k++) {
                int32_t ia = (int32_t)pa[(k * na) / nmax];
                int32_t ib = (int32_t)pb[(k * nb) / nmax];
                int32_t d = ib - ia;
                if (d > 8) d -= 16;
                if (d < -8) d += 16;
                int32_t ik = (ia + ((d * pos + 63) / 127) + 16) & 15;
                if (k < na && k < nb) mcur |= (uint16_t)(1u << (15u - (uint32_t)ik));
                else if (k < na && pos < 64) mcur |= (uint16_t)(1u << (15u - (uint32_t)ik));
                else if (k < nb && pos >= 64) mcur |= (uint16_t)(1u << (15u - (uint32_t)ik));
            }
        }
        if ((mcur >> (15u - bit)) & 1u) {
            int32_t deg = (int32_t)(bit % (uint32_t)(7 * span));
            out->note[0] = ts_deg_to_note(t, deg, base_oct);
            out->n = 1u; out->time = ST_NOTE;
            step_set_vel(out, bit % 4u == 0u ? 114u : 90u);
        }
        r->step_idx = (uint8_t)((r->step_idx + 1u) & 15u);
        break;
    }
    case TS_ENG_ATLAS: {
        /* Grids 5x5 topographic map (DG_MAP) + 4th near-miss TOMS lane */
        uint32_t st = r->step_idx & 31u;
        uint32_t gx = (uint32_t)ts_cord_gen_val(ti, TS_CD_GRD_X, (int32_t)c->grd_x, 0, 127) * 8u;
        uint32_t gy = (uint32_t)ts_cord_gen_val(ti, TS_CD_GRD_Y, (int32_t)c->grd_y, 0, 127) * 8u;
        uint32_t gd = (uint32_t)ts_cord_gen_val(ti, TS_CD_GRD_DENS, (int32_t)c->grd_dens, 0, 100);
        uint32_t gt = (uint32_t)ts_cord_gen_val(ti, TS_CD_GRD_TOMS, (int32_t)c->grd_toms, 0, 127);
        uint32_t ix = (uint32_t)clamp((int32_t)(gx >> 8), 0, 3);
        uint32_t iy = (uint32_t)clamp((int32_t)(gy >> 8), 0, 3);
        uint32_t fx = gx & 255u, fy = gy & 255u;
        uint32_t thr = 255u - gd * 255u / 100u, p;
        uint32_t hit_mask = 0u, acc_mask = 0u;
        uint32_t miss_best = 255u;
        uint32_t i00 = DG_MAP[ix][iy], i10 = DG_MAP[ix + 1u][iy];
        uint32_t i01 = DG_MAP[ix][iy + 1u], i11 = DG_MAP[ix + 1u][iy + 1u];
        if (st == 0u)
            for (p = 0; p < 3u; p++) r->grd_perturb[p] = (uint8_t)((ts_rng(&r->rng) & 63u) * c->grd_chaos / 100u);
        for (p = 0; p < 3u; p++) {
            uint32_t off = p * 32u + st;
            uint32_t a = DG_NODE[i00][off], b = DG_NODE[i10][off];
            uint32_t d = DG_NODE[i01][off], e = DG_NODE[i11][off];
            uint32_t t0 = a + (((b - a) * fx) >> 8), t1 = d + (((e - d) * fx) >> 8);
            uint32_t lv = (uint32_t)clamp((int32_t)(t0 + (((t1 - t0) * fy) >> 8)) + r->grd_perturb[p] - (int32_t)c->grd_thin[p] * 2, 0, 255);
            if (lv > thr && gd > 0u) {
                hit_mask |= (1u << p);
                if (lv > 210u) acc_mask |= (1u << p);
            } else if (p < 2u && thr > lv && (thr - lv) < miss_best) {
                miss_best = thr - lv;
            }
        }
        /* 4th part: TOMS triggers on kick/snare near-misses within gt range */
        if (gt > 0u && miss_best <= gt && !(hit_mask & 3u)) {
            static const uint8_t P4_LANE[5] = {5u, 2u, 4u, 6u, 7u}; /* TOM, CLAP, HATOP, RIM, BELL */
            hit_mask |= 1u << P4_LANE[c->grd_part4 % 5u];
        }
        r->grd_last_mask = (uint8_t)hit_mask;
        r->grd_last_acc  = (uint8_t)acc_mask;
        if (hit_mask) {
            out->hit = (uint8_t)hit_mask;
            out->acc = (uint8_t)acc_mask;
            out->time = ST_NOTE;
            step_set_vel(out, 102u);
        }
        r->step_idx = (uint8_t)((st + 1u) & 31u);
        break;
    }
    case TS_ENG_BOUNCE: {
        uint32_t balls = clamp(c->bnc_balls, 1, 5);
        uint32_t spd = (uint32_t)ts_cord_gen_val(ti, TS_CD_BNC_SPD, (int32_t)clamp(c->bnc_speed, 1, 64), 1, 64);
        int32_t bang = ts_cord_gen_val(ti, TS_CD_BNC_ANG, (int32_t)c->bnc_angle, 5, 85);
        r->bnc_hit = 0u;
        if (balls == 5u) {
            /* FALL mode: 8 swaying leaves landing at bottom play notes */
            if (bang > 45 && (ts_rng(&r->rng) % 64u) == 0u) r->gust = 8u;
            for (i = 0; i < 8u && out->n < 4u; i++) {
                if (!r->lv[i]) {
                    r->lx[i] = (uint8_t)(ts_rng(&r->rng) & 255u);
                    r->ly[i] = (uint8_t)(128u + (ts_rng(&r->rng) & 127u));
                    r->lv[i] = (uint8_t)(4u + (ts_rng(&r->rng) & 15u));
                }
                if (r->lt[i]) { r->lt[i]--; continue; }
                uint32_t drop = r->lv[i] + (r->gust ? spd / 2u : 0u);
                int32_t wind = (bang - 45) / 6;
                r->lx[i] = (uint8_t)clamp((int32_t)r->lx[i] + wind + ((int32_t)(ts_rng(&r->rng) % 7u) - 3), 0, 255);
                if (r->ly[i] <= drop) {
                    int32_t deg = (int32_t)(r->lx[i] >> 4) % (7 * oct_span);
                    out->note[out->n++] = ts_deg_to_note(t, deg, base_oct);
                    out->time = ST_NOTE;
                    step_set_vel(out, 72u + (r->lv[i] * 3u));
                    r->ly[i] = 255u;
                    r->lt[i] = (uint8_t)(2u + (ts_rng(&r->rng) & 7u));
                    r->bnc_hit |= 2u;
                } else {
                    r->ly[i] = (uint8_t)(r->ly[i] - drop);
                }
            }
            if (r->gust) r->gust--;
        } else {
            /* Tabachnikov (2005) continuous float32 elastic Euclidean billiard (zero L1 speed loss) */
            for (i = 0; i < balls && out->n < 4u; i++) {
                if (r->bvx[i] == 0.0f && r->bvy[i] == 0.0f) {
                    float rad = (float)clamp(bang + (int32_t)i * 17, 5, 85) * (3.14159265f / 180.0f);
                    r->bfx[i] = 40.0f + (float)i * 47.0f;
                    r->bfy[i] = 60.0f + (float)i * 33.0f;
                    r->bvx[i] = fm_cosf(rad);
                    r->bvy[i] = fm_sinf(rad);
                }
                float nx = r->bfx[i] + r->bvx[i] * (float)spd;
                float ny = r->bfy[i] + r->bvy[i] * (float)spd;
                int hit = 0;
                if (nx <= 0.0f)   { nx = -nx; r->bvx[i] = -r->bvx[i]; hit = 1; r->bnc_hit |= 4u; }
                if (nx >= 255.0f) { nx = 510.0f - nx; r->bvx[i] = -r->bvx[i]; hit = 1; r->bnc_hit |= 8u; }
                if (ny <= 0.0f)   { ny = -ny; r->bvy[i] = -r->bvy[i]; hit = 1; r->bnc_hit |= 1u; }
                if (ny >= 255.0f) { ny = 510.0f - ny; r->bvy[i] = -r->bvy[i]; hit = 1; r->bnc_hit |= 2u; }
                if (nx < 0.0f) nx = 0.0f; else if (nx > 255.0f) nx = 255.0f;
                if (ny < 0.0f) ny = 0.0f; else if (ny > 255.0f) ny = 255.0f;
                r->bfx[i] = nx; r->bfy[i] = ny;
                r->bx[i] = (uint8_t)nx; r->by[i] = (uint8_t)ny;
                if (hit) {
                    int32_t deg = (int32_t)(r->bx[i] >> 4) % (7 * oct_span);
                    out->note[out->n++] = ts_deg_to_note(t, deg, base_oct);
                    out->time = ST_NOTE;
                    step_set_vel(out, 96u + (r->by[i] >> 3));
                }
            }
        }
        break;
    }
    case TS_ENG_AWAKE: {
        uint32_t la = clamp(c->awk_lena, 1, 16), lb = clamp(c->awk_lenb, 1, 16);
        uint32_t pa = r->pos_a % la, pb = r->pos_b % lb;
        uint8_t va = (ts_cfg.awake_a[ti][pa >> 1] >> ((pa & 1u) * 4u)) & 15u;
        uint8_t vb = (ts_cfg.awake_b[ti][pb >> 1] >> ((pb & 1u) * 4u)) & 15u;
        if (!va) va = (uint8_t)((ts_hash(c->seed, pa) % 8u));
        if (va && (ts_rng(&r->rng) % 100u) < c->awk_prob) {
            int32_t deg = (int32_t)(va - 1u + (vb & 7u)) % (7 * oct_span);
            out->note[0] = ts_deg_to_note(t, deg, base_oct);
            out->n = 1u; out->time = ST_NOTE;
            step_set_vel(out, 96u);
        }
        r->pos_a = (uint8_t)((pa + 1u) % la);
        r->pos_b = (uint8_t)((pb + 1u) % lb);
        break;
    }
    case TS_ENG_POLY: {
        /* Pressing (1983) / London (2004): true 4-voice polyphonic coincidence emission */
        uint32_t fires = 0u, k;
        int32_t span = (c->poly_span && c->poly_span != 2u) ? clamp((int32_t)c->poly_span, 1, 4) : oct_span;
        r->poly_step++;
        for (k = 0; k < 4u; k++) {
            if (c->poly_div[k] && (r->poly_step % c->poly_div[k]) == 0u) {
                int32_t deg = c->poly_pitch[k];
                int32_t oct_off = (int32_t)(k % (uint32_t)span);
                uint8_t nt = ts_clamp_oct_note(t, ts_deg_to_note(t, deg, base_oct + oct_off), base_oct, span);
                if (out->n < 4u) out->note[out->n++] = nt;
                fires++;
            }
        }
        if (fires) {
            out->time = ST_NOTE;
            step_set_vel(out, clamp(75 + (int32_t)fires * 18, 60, 127));
            r->poly_idx = (uint8_t)((r->poly_idx + 1u) & 3u);
        }
        break;
    }
    case TS_ENG_QUAD: {
        uint32_t pos = (ts_quad.pos[ti] + ts_cfg.qcol[ti]) & 3u;
        uint32_t qrow = ts_cfg.qcol[ti] & 3u;
        if ((ts_rng(&r->rng) % 100u) < c->qd_prob) {
            int32_t qspan = (c->qd_range == 1u) ? 1 : oct_span;
            int32_t qbase = (c->qd_range == 2u) ? clamp(base_oct - 1, 1, 6) : base_oct;
            int32_t oct = (c->qd_range == 1u) ? qbase : (qbase + (int32_t)(pos % (uint32_t)qspan));
            uint8_t qcell = ul_gen_unified_inited ? ul_gen_quad[ti][qrow][pos] : ts_quad.grid[ti][pos];
            int32_t deg = (int32_t)(qcell % (uint8_t)(7 * qspan));
            out->note[0] = ts_clamp_oct_note(t, ts_deg_to_note(t, deg, oct), qbase, qspan);
            out->n = 1u; out->time = ST_NOTE;
            step_set_vel(out, 95u);
        }
        pos = ts_quad.pos[ti] & 3u;
        if (c->qd_dir == 3u) ts_quad.pos[ti] = (uint8_t)(ts_rng(&r->rng) & 3u);
        else if (c->qd_dir == 1u) ts_quad.pos[ti] = (uint8_t)((pos + 3u) & 3u);
        else if (c->qd_dir == 2u) {
            if (!ts_quad.dir_rev[ti]) { if (pos >= 3u) ts_quad.dir_rev[ti] = 1u; else ts_quad.pos[ti] = (uint8_t)(pos + 1u); }
            else                      { if (!pos) ts_quad.dir_rev[ti] = 0u; else ts_quad.pos[ti] = (uint8_t)(pos - 1u); }
        } else if (c->qd_dir != 4u) {
            ts_quad.pos[ti] = (uint8_t)((pos + 1u) & 3u);
        }
        if (c->qd_link) {
            for (i = 0; i < NTRK; i++)
                if (i != ti && ((c->qd_link >> i) & 1u))
                    ts_quad.pos[i] = (uint8_t)((ts_quad.pos[i] + 1u) & 3u);
        }
        break;
    }
    case TS_ENG_CONSTEL: {
        uint32_t y0 = (uint32_t)ts_cord_gen_val(ti, TS_CD_CS_Y, (int32_t)clamp((int32_t)c->cs_y, 0, 14), 0, 14);
        uint32_t sz = (uint32_t)ts_cord_gen_val(ti, TS_CD_CS_SIZE, (int32_t)clamp((int32_t)c->cs_size, 0, 7), 0, 7);
        uint32_t cdens = (uint32_t)ts_cord_gen_val(ti, TS_CD_CS_DENS, (int32_t)c->cs_dens, 0, 100);
        uint32_t len = (uint32_t)clamp((int32_t)c->cs_len, 1, 64), col = step_idx & 63u;
        uint8_t hit_row = 255u;
        if (c->cs_auto == 2u) {
            /* John Whitney (1980) Digital Harmony: differential polar harmonic orbits */
            for (i = 0u; i < 8u && out->n < 4u; i++) {
                float prev_ph = r->orb_ph[i];
                float omg = 0.0625f * (float)(i + 1u) * (1.0f + (float)sz * 0.08f);
                r->orb_ph[i] += omg;
                if (r->orb_ph[i] >= 1.0f) r->orb_ph[i] -= 1.0f;
                if (r->orb_ph[i] < prev_ph && (ts_hash(c->seed + i, col) % 100u) < cdens) {
                    int32_t deg = (int32_t)(i + y0) % (7 * oct_span);
                    out->note[out->n++] = ts_deg_to_note(t, deg, base_oct);
                    out->time = ST_NOTE;
                    step_set_vel(out, 88u + (uint8_t)((i * 5u) & 31u));
                }
            }
            r->cs_trail_y[r->cs_trail_n & 15u] = (uint8_t)y0;
            if (r->cs_trail_n < 16u) r->cs_trail_n++;
            r->cs_pos = (uint8_t)((r->cs_pos + 1u) % len);
            break;
        }
        if (c->cs_auto == 1u) {
            if ((col & 3u) == 0u) r->cs_auto_y = (uint8_t)(ts_hash(c->seed, col) % 15u);
            y0 = clamp((int32_t)r->cs_auto_y, 0, 14);
        } else {
            r->cs_auto_y = (uint8_t)y0;
        }
        r->cs_trail_y[r->cs_trail_n & 15u] = (uint8_t)y0;
        if (r->cs_trail_n < 16u) r->cs_trail_n++;
        for (i = 0; i < 15u; i++) {
            uint32_t d = i > y0 ? i - y0 : y0 - i;
            if (d <= sz && (ts_hash(c->seed + i * 19u, col) % 100u) < cdens) {
                hit_row = (uint8_t)i;
                break;
            }
        }
        if (hit_row < 15u && (!c->cs_lock || r->cs_cap_n < len)) {
            int32_t deg = (int32_t)hit_row % (7 * oct_span);
            uint8_t nt = ts_deg_to_note(t, deg, base_oct);
            if (r->cs_cap_n < 64u) r->cs_cap[r->cs_cap_n++] = nt;
            else                   r->cs_cap[r->cs_pos % len] = nt;
            out->note[0] = nt; out->n = 1u; out->time = ST_NOTE;
            step_set_vel(out, 98u);
        } else if (r->cs_cap_n && (c->cs_lock || c->cs_arp)) {
            out->note[0] = ts_clamp_oct_note(t, r->cs_cap[r->cs_pos % r->cs_cap_n], base_oct, oct_span);
            out->n = 1u; out->time = ST_NOTE;
            step_set_vel(out, c->cs_lock ? 92u : 78u);
        }
        r->cs_pos = (uint8_t)((r->cs_pos + 1u) % len);
        break;
    }
    case TS_ENG_SERIES: {
        if (c->sr_start >= 64u) {
            /* Mode 1 (Lerdahl 1988): 12-tone P/R/I/RI serialism from ul_gen_row12[ti], scale-quantized */
            ul_gen_unified_ensure_defaults();
            uint32_t xform = (uint32_t)(c->sr_start - 64u) & 3u; /* 0=P, 1=R, 2=I, 3=RI */
            uint32_t lp = c->sr_loop ? (uint32_t)clamp((int32_t)c->sr_loop, 1, 12) : 12u;
            uint32_t k = r->sr_n % lp;
            uint32_t ri = (xform & 1u) ? ((11u - k) % 12u) : k;
            int32_t pc = (int32_t)ul_gen_row12[ti][ri];
            if (xform & 2u) pc = (12 - pc) % 12; /* Inversion */
            int32_t raw_nt = (base_oct + 1) * 12 + (int32_t)t->p[P_ROOT] + pc;
            out->note[0] = ts_snap_to_scale(t, ts_clamp_oct_note(t, (uint8_t)clamp(raw_nt, 24, 108), base_oct, oct_span));
            out->n = 1u; out->time = ST_NOTE;
            step_set_vel(out, (r->sr_n & 3u) == 0u ? 112u : 94u);
            r->sr_n++;
            break;
        }
        uint32_t lp = c->sr_loop ? clamp(c->sr_loop, 1, 16) : 65536u;
        uint32_t idx = (uint32_t)c->sr_start + (r->sr_n % lp);
        int32_t val = ts_infinity_series(idx) * (int32_t)clamp(c->sr_intv, 1, 7);
        int32_t span_deg = 7 * oct_span;
        /* Centered reflective mirror fold preserving Per Norgard OEIS A004718 symmetry around 0 */
        int32_t center = span_deg / 2;
        int32_t raw = center + val;
        int32_t period = 2 * span_deg;
        int32_t m = ((raw % period) + period) % period;
        int32_t deg = (m >= span_deg) ? (period - 1 - m) : m;
        out->note[0] = ts_deg_to_note(t, deg, base_oct);
        out->n = 1u; out->time = ST_NOTE;
        step_set_vel(out, (r->sr_n & 3u) == 0u ? 112u : 94u);
        r->sr_n++;
        break;
    }
    case TS_ENG_CHORD: {
        uint32_t bars = c->ch_bars == 0u ? 1u : (uint32_t)clamp(c->ch_bars, 1, 4);
        uint32_t step_per = bars * (c->ch_hit == 0u ? 16u : c->ch_hit == 1u ? 4u : 1u);
        if ((r->step_cnt % step_per) == 0u || r->ch_cur_n == 0u) {
            uint32_t pr = c->ch_prog % 8u, ci = r->ch_idx & 3u, ni = (ci + 1u) & 3u;
            int32_t root_deg = (pr == 7u && ts_cfg.chord_user_n)
                             ? (int32_t)ts_cfg.chord_user[r->ch_idx % ts_cfg.chord_user_n]
                             : (int32_t)TS_CH_PROGS[pr < 7u ? pr : 0u][ci];
            int32_t next_deg = (pr == 7u && ts_cfg.chord_user_n)
                             ? (int32_t)ts_cfg.chord_user[(r->ch_idx + 1u) % ts_cfg.chord_user_n]
                             : (int32_t)TS_CH_PROGS[pr < 7u ? pr : 0u][ni];
            int32_t oct = clamp(base_oct + clamp((int32_t)c->ch_oct, -2, 2), 1, 6);
            for (i = 0; i < 3u; i++) {
                uint8_t nt = ts_clamp_oct_note(t, ts_deg_to_note(t, root_deg + (int32_t)i * 2 + (int32_t)c->ch_rot, oct), oct, oct_span);
                r->ch_cur_notes[i] = nt;
                r->ch_next_notes[i] = ts_clamp_oct_note(t, ts_deg_to_note(t, next_deg + (int32_t)i * 2 + (int32_t)c->ch_rot, oct), oct, oct_span);
                out->note[i] = nt;
            }
            r->ch_cur_n = 3u;
            out->n = 3u; out->time = ST_NOTE;
            /* BREATH: occasionally drop 1 voice softly in long pads */
            if (c->ch_breath && (ts_rng(&r->rng) % 100u) < (uint32_t)(c->ch_breath / 2u))
                out->n = 2u;
            /* MOVE when/by: ornament final chord of phrase */
            if (c->ch_when && ci == 3u && c->ch_by) {
                out->note[0] = ts_clamp_oct_note(t, (uint8_t)clamp((int32_t)out->note[0] + (int32_t)c->ch_by - 4, 24, 108), oct, oct_span);
            }
            if (c->ch_strum > 0u && out->n > 1u) {
                uint32_t a, b;
                for (a = 0; a < out->n; a++)
                    for (b = a + 1u; b < out->n; b++)
                        if (out->note[b] < out->note[a]) {
                            uint8_t tmp = out->note[a];
                            out->note[a] = out->note[b];
                            out->note[b] = tmp;
                        }
            }
            step_set_vel(out, c->ch_strum ? (uint8_t)(88u + (ci & 1u) * 12u) : 96u);
            r->ch_idx = (uint8_t)((r->ch_idx + 1u) & 3u);
        }
        break;
    }
    case TS_ENG_ANSWER: {
        uint32_t vary = (uint32_t)ts_cord_gen_val(ti, TS_CD_AN_VARY, (int32_t)c->an_vary, 0, 100);
        if (c->an_mode == 1u) {
            uint32_t any_act = 0u;
            /* ANSWER BEND: 16-tap step-delay MIDI repeats with VARY drift and BREAK glitches */
            for (i = 0; i < 16u; i++) {
                if (!ts_bend[ti][i].active) continue;
                any_act++;
                if (ts_bend[ti][i].delay_steps) {
                    ts_bend[ti][i].delay_steps--;
                } else {
                    uint8_t nt = ts_bend[ti][i].note;
                    if (base_oct != 4)
                        nt = (uint8_t)clamp((int32_t)nt + (base_oct - 4) * 12, 24, 108);
                    if (vary && (ts_rng(&r->rng) % 100u) < vary)
                        nt = (uint8_t)clamp((int32_t)nt + (int32_t)(ts_rng(&r->rng) % 5u) - 2, 24, 108);
                    if (c->an_brk && (ts_rng(&r->rng) % 100u) < c->an_brk) {
                        if (ts_rng(&r->rng) & 1u) nt = (uint8_t)clamp((int32_t)nt + 12, 24, 108);
                        else { ts_bend[ti][i].active = 0u; continue; }
                    }
                    nt = ts_clamp_oct_note(t, nt, base_oct, oct_span);
                    if (out->n < 4u) {
                        out->note[out->n++] = nt;
                        out->time = ST_NOTE;
                        step_set_vel(out, (uint8_t)clamp((int32_t)ts_bend[ti][i].vel * 4 / 5, 30, 120));
                    }
                    ts_bend[ti][i].active = 0u;
                }
            }
            r->an_status = any_act ? 2u : 0u;
        } else if (c->an_mode == 2u && r->an_n >= 2u) {
            /* Pachet (2003) Continuator / Assayag & Dubnov (2004) Factor Oracle suffix-jump reply */
            uint32_t cur = r->an_step % r->an_n;
            uint8_t last_pc = r->an_note[cur] % 12u;
            uint32_t next_i = (cur + 1u) % r->an_n;
            if ((ts_rng(&r->rng) % 100u) < vary) {
                for (i = 0u; i < r->an_n; i++) {
                    if (i != cur && (r->an_note[i] % 12u) == last_pc) {
                        next_i = (i + 1u) % r->an_n;
                        break;
                    }
                }
            }
            uint8_t nt = ts_clamp_oct_note(t, r->an_note[next_i], base_oct, oct_span);
            out->note[0] = nt; out->n = 1u; out->time = ST_NOTE;
            step_set_vel(out, (uint8_t)clamp((int32_t)r->an_vel[next_i], 45, 124));
            r->an_step = (uint8_t)next_i;
            r->an_status = 4u;
        } else if (r->an_n) {
            /* ANSWER REPLY / Eno (1978) Music for Airports: 8 distinct prime tape lengths */
            if (!r->an_playing) {
                r->an_status = 1u;
                if (r->an_wait_silence < 16u) r->an_wait_silence++;
                else { r->an_playing = 1u; r->an_pass = 0u; r->an_step = 0u; }
            }
            if (r->an_playing) {
                static const uint8_t AN_ENO[3][8] = {
                    {5, 7, 11, 13, 17, 19, 23, 29},
                    {13, 17, 19, 23, 29, 31, 37, 41},
                    {23, 29, 31, 37, 41, 43, 47, 53}
                };
                uint32_t len = (c->an_fade >= 100u) ? AN_ENO[c->an_len % 3u][ti & 7u] : 16u;
                r->an_status = (c->an_fade >= 100u) ? 3u : 2u;
                for (i = 0; i < r->an_n && out->n < 4u; i++) {
                    uint32_t src_i = (c->an_order == 1u) ? (r->an_n - 1u - i)
                                   : (c->an_order == 2u) ? ((i + r->an_pass * 3u) % r->an_n) : i;
                    uint32_t tgt_step = (c->an_order == 1u) ? ((len - 1u - (r->an_at[src_i] % len)) % len)
                                      : (r->an_at[src_i] % len);
                    if (tgt_step == r->an_step) {
                        uint8_t nt = r->an_note[src_i];
                        if (base_oct != 4)
                            nt = (uint8_t)clamp((int32_t)nt + (base_oct - 4) * 12, 24, 108);
                        if (vary && (ts_rng(&r->rng) % 100u) < vary)
                            nt = (uint8_t)clamp((int32_t)nt + ((int32_t)(ts_rng(&r->rng) % 5u) - 2), 24, 108);
                        if (c->an_shift && (r->an_pass & 1u))
                            nt = (uint8_t)clamp((int32_t)nt + (int32_t)c->an_shift, 24, 108);
                        nt = ts_clamp_oct_note(t, nt, base_oct, oct_span);
                        out->note[out->n++] = nt;
                        out->time = ST_NOTE;
                        if (c->an_echo && out->n < 4u)
                            out->note[out->n++] = ts_clamp_oct_note(t, (uint8_t)clamp((int32_t)nt + 12, 24, 108), base_oct, oct_span);
                        step_set_vel(out, (uint8_t)clamp((int32_t)r->an_vel[src_i] - (int32_t)r->an_pass * 8, 35, 127));
                    }
                }
                r->an_step++;
                if (r->an_step >= len) {
                    r->an_step = 0u;
                    r->an_pass++;
                    if (c->an_fade < 100u && r->an_pass >= clamp(c->an_fade, 1, 16)) {
                        r->an_playing = 0u;
                        r->an_wait_silence = 0u;
                    }
                }
            }
        } else {
            r->an_status = 0u;
        }
        break;
    }
    default:
        break;
    }
    if (out->time == ST_NOTE && out->n) {
        r->last_note = out->note[0];
        r->last_vel = step_vel(out);
        r->gate_on = 1u;
    } else {
        r->gate_on = 0u;
    }
    r->step_cnt++;
}

/* Monotonic global sequence counter across tracks for LIVE ACCOMP source=ANY */
static uint32_t ts_live_seq_ctr;

/* Capture live note-on for LIVE ACCOMP guide, ANSWER (REPLY/BEND), and SOURCE KEYS */
static void ts_note_in(uint32_t ti, uint8_t note, uint8_t vel)
{
    ti %= NTRK;
    ts_trk_cfg_t *c = &ts_cfg.trk[ti];
    ts_trk_run_t *r = &ts_run[ti];
    /* Always update 8-slot live melody/chord guide ring */
    {
        uint32_t w = r->live_w & 7u;
        r->live_notes[w] = note;
        r->live_vel[w] = vel ? vel : 96u;
        r->live_w = (uint8_t)((w + 1u) & 7u);
        if (r->live_cnt < 8u) r->live_cnt++;
        r->live_root = note;
        if (r->live_held < 16u) r->live_held++;
        r->live_seq = ++ts_live_seq_ctr;
    }
    if (c->mode == TS_ENG_ANSWER && c->an_mode == 1u) {
        /* Push BEND tap */
        uint32_t i;
        for (i = 0; i < 16u; i++) {
            if (!ts_bend[ti][i].active) {
                ts_bend[ti][i].active = 1u;
                ts_bend[ti][i].note = note;
                ts_bend[ti][i].vel = vel;
                ts_bend[ti][i].delay_steps = (uint16_t)clamp(c->an_time, 1, 16);
                break;
            }
        }
        return;
    }
    if (c->mode == TS_ENG_ANSWER || c->sd_src == NTRK + 1u) {
        if (r->an_n < 64u) {
            r->an_note[r->an_n] = note;
            r->an_vel[r->an_n] = vel;
            r->an_at[r->an_n] = (uint8_t)(r->step_cnt & 63u);
            r->an_n++;
        } else {
            uint32_t idx = r->step_cnt & 63u;
            r->an_note[idx] = note;
            r->an_vel[idx] = vel;
            r->an_at[idx] = (uint8_t)idx;
        }
        r->an_wait_silence = 0u;
        if (c->sd_src == NTRK + 1u) ts_learn_source(ti);
    }
}

/* Legacy wrapper preserving API: routes to selected Commit mode (OVR / ADD / APPND) */
static uint32_t ts_print_to_steps(uint32_t ti, uint32_t bars)
{
    return ts_commit_to_steps(ti, bars, ts_cfg.trk[ti % NTRK].prt_mode);
}

/* STEP EVOLVE + STEP ACC + TWEAK 1/2 overlay on written STEP track */
static void ts_step_post_process(track_t *t, uint32_t ti, uint32_t idx, step_t *s)
{
    ts_trk_cfg_t *c = &ts_cfg.trk[ti];
    ts_trk_run_t *r = &ts_run[ti];
    uint32_t i;

    /* STEP ACC: per-step pitch climb on loop */
    int8_t acc = ts_step_acc[ti][idx % NSTEP];
    if (acc && s->time == ST_NOTE && s->n) {
        uint8_t cur = ts_acc_cur[ti][idx % NSTEP];
        int32_t lim = clamp(c->acc_lim, 1, 14);
        int32_t offset = (int32_t)cur * acc;
        if (c->acc_mode == TS_ACC_CLAMP)      offset = clamp(offset, -lim, lim);
        else if (c->acc_mode == TS_ACC_PING) {
            int32_t span2 = lim * 2;
            int32_t m = ((offset % span2) + span2) % span2;
            offset = (m > lim) ? (span2 - m) : m;
        }
        else if (c->acc_mode == TS_ACC_WRAP)  offset = ((offset % lim) + lim) % lim;
        for (i = 0; i < s->n; i++)
            s->note[i] = (uint8_t)clamp((int32_t)s->note[i] + offset, 24, 108);
        ts_acc_cur[ti][idx % NSTEP] = (uint8_t)((cur + 1u) & 15u);
    }

    /* STEP EVOLVE: non-destructive DRIFT / ORNAMENT / SERIAL mutations (active on BOTH live gen & step tracks) */
    uint8_t ev_ev = c->mode ? c->ev_every : c->se_every;
    uint8_t ev_amt = c->mode ? c->ev_amount : c->se_amount;
    uint8_t ev_lck = c->mode ? c->ev_lock : c->se_lock;
    uint8_t ev_hw = c->mode ? c->ev_how : c->se_how;
    if (ev_amt && (ev_ev <= 1u || ((r->step_cnt / 16u) % ev_ev) == 0u) &&
        (ts_rng(&r->rng) % 100u) >= ev_lck) {
        if ((ts_rng(&r->rng) % 100u) < ev_amt) {
            if (ev_hw == TS_SEVO_DRIFT && s->time == ST_NOTE && s->n) {
                int32_t d = (int32_t)(ts_rng(&r->rng) % 5u) - 2;
                s->note[0] = (uint8_t)clamp((int32_t)s->note[0] + d, 24, 108);
            } else if (ev_hw == TS_SEVO_ORN && s->time == ST_REST) {
                int32_t boct = c->base_oct ? clamp((int32_t)c->base_oct, 1, 6) : 4;
                s->note[0] = ts_deg_to_note(t, (int32_t)(ts_rng(&r->rng) & 7u), boct);
                s->n = 1u; s->time = ST_NOTE;
                step_set_vel(s, 68u);
            } else if (ev_hw >= TS_SEVO_SER_RET && s->time == ST_NOTE && s->n) {
                /* SERIAL: Retrograde, Invert, Rotate, Augment */
                if (ev_hw == TS_SEVO_SER_INV)
                    s->note[0] = (uint8_t)clamp(120 - (int32_t)s->note[0], 24, 108);
                else if (ev_hw == TS_SEVO_SER_RET) {
                    uint32_t len_s = (uint32_t)clamp(t->p[P_SLEN], 1, NSTEP);
                    const step_t *rs = &seq_eff_steps(t)[(len_s - 1u - (idx % len_s))];
                    if (rs->time == ST_NOTE && rs->n) s->note[0] = rs->note[0];
                } else if (ev_hw == TS_SEVO_SER_ROT) {
                    uint32_t len_s = (uint32_t)clamp(t->p[P_SLEN], 1, NSTEP);
                    const step_t *rs = &seq_eff_steps(t)[(idx + (r->step_cnt / 16u)) % len_s];
                    if (rs->time == ST_NOTE && rs->n) s->note[0] = rs->note[0];
                } else if (ev_hw == TS_SEVO_SER_AUG) {
                    if (idx & 1u) { s->time = ST_REST; }
                    else {
                        uint32_t len_s = (uint32_t)clamp(t->p[P_SLEN], 1, NSTEP);
                        const step_t *rs = &seq_eff_steps(t)[(idx >> 1) % len_s];
                        if (rs->time == ST_NOTE && rs->n) s->note[0] = rs->note[0];
                    }
                }
            }
        }
    }

    /* FORM FLOURISH on phrase boundary */
    if (c->flourish && (idx & 15u) == 15u && s->time == ST_NOTE && s->n) {
        s->note[0] = (uint8_t)clamp((int32_t)s->note[0] + (int32_t)c->flourish, 24, 108);
    }

    /* TWEAK 1: DROP / SHIFT / FOLLOW (SAME, CHORD, CONTRA, BASS, CANON2, HARM) */
    if (c->tw_drop && s->time == ST_NOTE && (ts_rng(&r->rng) % 100u) < c->tw_drop) {
        s->time = ST_REST;
        return;
    }
    if (c->tw_fol && c->tw_fol_src && c->tw_fol_src <= NTRK) {
        uint32_t src = c->tw_fol_src - 1u;
        const ts_trk_run_t *sr = &ts_run[src];
        if (sr->last_note) {
            uint8_t fn = sr->last_note;
            if (c->tw_fol == TS_FOL_CHORD)       fn = (uint8_t)clamp((int32_t)fn + ((idx & 1u) ? 4 : 7), 24, 108);
            else if (c->tw_fol == TS_FOL_CONTRA) fn = (uint8_t)clamp(120 - (int32_t)fn, 24, 108);
            else if (c->tw_fol == TS_FOL_BASS)   fn = (uint8_t)clamp((int32_t)(fn % 12u) + 36, 24, 60);
            else if (c->tw_fol == TS_FOL_CANON2) fn = sr->canon_ring[(sr->canon_w + 6u) & 7u] ? sr->canon_ring[(sr->canon_w + 6u) & 7u] : fn;
            else if (c->tw_fol == TS_FOL_HARM)   fn = ts_snap_to_scale(t, clamp((int32_t)fn + ((idx & 1u) ? 3 : 4), 24, 108));
            if (s->time != ST_NOTE) { s->time = ST_NOTE; s->n = 1u; step_set_vel(s, 88u); }
            s->note[0] = fn;
        }
    }
    if (c->tw_shift && s->time == ST_NOTE && s->n) {
        for (i = 0; i < s->n; i++)
            s->note[i] = (uint8_t)clamp((int32_t)s->note[i] + c->tw_shift, 24, 108);
    }

    /* TWEAK 2: Inter-track LOGIC (AND / OR / XOR / NOT against partner track) */
    if (c->tw_logic && c->tw_logic_src && c->tw_logic_src <= NTRK) {
        int a = (s->time == ST_NOTE);
        int b = (ts_run[c->tw_logic_src - 1u].gate_on != 0u);
        int keep = a;
        if (c->tw_logic == TS_LOG_AND)      keep = (a && b);
        else if (c->tw_logic == TS_LOG_OR)  keep = (a || b);
        else if (c->tw_logic == TS_LOG_XOR) keep = (a ^ b);
        else if (c->tw_logic == TS_LOG_NOT) keep = (a && !b);
        if (!keep) s->time = ST_REST;
        else if (!a) { s->time = ST_NOTE; s->n = 1u; s->note[0] = ts_deg_to_note(t, 0, 4); step_set_vel(s, 90u); }
    }

    /* Conditional trigger (LOGIC page COND: ALWAYS, 1/2, 1/4, FILL, !FILL) incl. ITPRA auto_fill */
    {
        uint8_t cond = ts_cfg.tw_cond[ti];
        int fill_now = (ts_rt.cord_fill || ts_rt.auto_fill || seq_fill) ? 1 : 0;
        if (cond == 1u && (r->step_cnt & 1u)) { r->gate_on = 0u; r->step_cnt++; s->time = ST_REST; return; }
        if (cond == 2u && (r->step_cnt & 3u)) { r->gate_on = 0u; r->step_cnt++; s->time = ST_REST; return; }
        if (cond == 3u && !fill_now)          { r->gate_on = 0u; r->step_cnt++; s->time = ST_REST; return; }
        if (cond == 4u && fill_now)           { r->gate_on = 0u; r->step_cnt++; s->time = ST_REST; return; }
    }

    /* TWEAK humanize velocity + timing telemetry */
    if ((c->tw_human || ts_cfg.sub_human[ti]) && s->time == ST_NOTE) {
        int32_t hm = (int32_t)ts_cord_gen_val(ti, TS_CD_SUB_HUM, (int32_t)(c->tw_human ? c->tw_human : ts_cfg.sub_human[ti]), 0, 100);
        int32_t dv = (((int32_t)(ts_rng(&r->rng) & 31u) - 16) * hm) / 100;
        uint8_t nv = (uint8_t)clamp((int32_t)(step_vel(s) ? step_vel(s) : 96u) + dv, 16, 127);
        step_set_vel(s, nv);
    }

    /* TWEAK branch: probabilistic alternate-track jump/trigger hint */
    if (c->tw_branch && s->time == ST_NOTE && c->tw_branch_dst && c->tw_branch_dst <= NTRK) {
        int do_br = (c->tw_branch == TS_BR_COIN) ? ((ts_rng(&r->rng) & 1u) != 0u)
                  : (c->tw_branch == TS_BR_TOG)  ? ((r->branch_tog ^= 1u) != 0u)
                  : ((r->step_cnt & 7u) == 0u);
        if (do_br) {
            uint32_t dst_ti = (c->tw_branch_dst - 1u) % NTRK;
            if (dst_ti != ti && ts_run[dst_ti].an_n < 64u)
                ts_run[dst_ti].last_note = s->note[0];
        }
    }

    /* Update Canon ring & telemetry (also keeps step_cnt/gate_on/last_note alive on STEP tracks) */
    r->step_cnt++;
    r->gate_on = (s->time == ST_NOTE && (s->n || s->hit)) ? 1u : 0u;
    if (s->time == ST_NOTE && s->n) {
        r->last_note = s->note[0];
        r->canon_ring[r->canon_w] = s->note[0];
        r->canon_w = (uint8_t)((r->canon_w + 1u) & 7u);
        r->nl_last_dur = (uint8_t)ts_nl_dur_32nds(ti, idx, s->note[0], r->live_held);
        r->sub_last_off = (int8_t)(ts_cfg.sub_human[ti] ? (((int32_t)(r->rng & 31u) - 16) * (int32_t)ts_cfg.sub_human[ti]) / 100 : 0);
    }
}

/* Extended helpers: FORM clear, KEY LINK, TIMING sub, NOTE LENGTH */
static void ts_form_clear(uint32_t ti)
{
    ti %= NTRK;
    ts_cfg.trk[ti].form = TS_FORM_OFF;
    ts_cfg.trk[ti].contrast = 0u;
    ts_cfg.trk[ti].develop = 0u;
    ts_cfg.fm_follow[ti] = 0u;
    ts_run[ti].fm_sec = 0u;
    ts_run[ti].fm_rep = 0u;
    ts_reset_track_seed(ti);
}

static void ts_key_link_sync(uint32_t src_ti)
{
    uint32_t i;
    src_ti %= NTRK;
    if (!ts_cfg.key_link) return;
    int32_t root = trk[src_ti].p[P_ROOT];
    int32_t scl  = trk[src_ti].p[P_SCALE];
    for (i = 0; i < NTRK; i++) {
        if (i == src_ti) continue;
        if (ts_cfg.key_link == 1u) {
            trk[i].p[P_ROOT] = (int16_t)root;
            trk[i].p[P_SCALE] = (int16_t)scl;
        } else if (ts_cfg.key_link == 2u) {
            trk[i].p[P_ROOT] = (int16_t)((root + (int32_t)i * 7) % 12);
            trk[i].p[P_SCALE] = (int16_t)scl;
        } else if (ts_cfg.key_link == 3u) {
            trk[i].p[P_ROOT] = (int16_t)((root + ((i & 1u) ? 9 : 0)) % 12);
            trk[i].p[P_SCALE] = (int16_t)((scl == 1 && (i & 1u)) ? 2 : (scl == 2 && (i & 1u)) ? 1 : scl);
        }
    }
}

static uint32_t ts_sub_at(uint32_t ti, uint32_t step_idx)
{
    ti %= NTRK;
    const ts_trk_cfg_t *c = &ts_cfg.trk[ti];
    uint32_t d = (uint32_t)clamp((int32_t)ts_cfg.sub_div[ti] + 1, 1, 8);
    if (d <= 1u) return 1u;
    if (c->sub_chance && (ts_hash(c->seed, step_idx + 17u) % 100u) >= c->sub_chance)
        return 1u;
    if (c->sub_ratch)
        return (uint32_t)clamp((int32_t)d + (int32_t)(c->sub_ratch & 3u), 1, 8);
    return d;
}

static uint32_t ts_nl_dur_32nds(uint32_t ti, uint32_t step_idx, uint8_t note, uint8_t held)
{
    ti %= NTRK;
    const ts_trk_cfg_t *c = &ts_cfg.trk[ti];
    uint32_t base = c->nl_len ? (uint32_t)clamp((int32_t)c->nl_len, 1, 64) : 2u;
    uint32_t shp = ts_cfg.nl_shape[ti];
    uint32_t d = base;
    if (shp == 0u) {
        d = (c->nl_mode == TS_NL_STEP) ? 2u : base;
    } else if (shp == 4u) {
        d = 1u;
    } else if (shp == 5u) {
        d = base < 8u ? 8u : base;
    } else if (shp == 2u) {
        int32_t td = (ts_organic_out(ti, 0u) + 32768) >> 11;
        d = (uint32_t)clamp(1 + ((int32_t)base * td) / 24, 1, 64);
    } else if (shp == 3u) {
        d = 1u + (ts_hash(c->seed ^ note, step_idx) % base);
    }
    if (ts_cfg.nl_keys[ti] && held) {
        d = (uint32_t)clamp((int32_t)d + (int32_t)held * 2, 1, 64);
    }
    return d;
}

/* Extended SEQ DIR step advancement (PEND, FOLD, RAND, DRUNK) */
static uint32_t ts_seq_next_idx(uint32_t ti, uint32_t idx, uint32_t len)
{
    if (!len) return 0u;
    ts_trk_cfg_t *c = &ts_cfg.trk[ti];
    ts_trk_run_t *r = &ts_run[ti];
    switch (c->seq_dir) {
    case TS_DIR_BACK:
        return idx ? idx - 1u : len - 1u;
    case TS_DIR_PEND:
        if (len < 2u) return 0u;
        if (!r->dir_rev) {
            if (idx + 1u >= len) { r->dir_rev = 1u; return len - 2u; }
            return idx + 1u;
        } else {
            if (idx == 0u) { r->dir_rev = 0u; return 1u; }
            return idx - 1u;
        }
    case TS_DIR_FOLD: {
        uint32_t p = (r->dir_pos + 1u) % len;
        r->dir_pos = (uint16_t)p;
        return (p & 1u) ? (len - 1u - (p >> 1)) : (p >> 1);
    }
    case TS_DIR_RAND:
        return ts_rng(&r->rng) % len;
    case TS_DIR_DRUNK: {
        int32_t step = (int32_t)(ts_rng(&r->rng) % 3u) - 1;
        return (uint32_t)(((int32_t)idx + step + (int32_t)len) % (int32_t)len);
    }
    default:
        return (idx + 1u) % len;
    }
}

/* Batch B: Scale snapper + Live keyboard guide + Skiff/Tessera Hybrid Combiner + Commit/Undo */
static void ts_note_off(uint32_t ti, uint8_t note)
{
    (void)note;
    ti %= NTRK;
    if (ts_run[ti].live_held) ts_run[ti].live_held--;
}

static uint8_t ts_snap_to_scale(const track_t *t, int32_t note)
{
    uint32_t mask = scale_mask(t);
    int32_t n = clamp(note, 24, 108), root = t->p[P_ROOT] + t->p[P_TRANS];
    int32_t d, best = n, best_d = 99;
    if (mask == 0xFFFu) return (uint8_t)n;
    for (d = -6; d <= 6; d++) {
        int32_t cand = clamp(n + d, 24, 108);
        int32_t pc = ((cand - root) % 12 + 12) % 12;
        if ((mask >> pc) & 1u) {
            int32_t ad = d < 0 ? -d : d;
            if (ad < best_d) { best_d = ad; best = cand; }
        }
    }
    return (uint8_t)best;
}

static int ts_live_guide(uint32_t ti, uint8_t *out_note, uint8_t *out_vel, uint8_t *out_cnt)
{
    ti %= NTRK;
    uint32_t src = ts_cfg.trk[ti].live_src;
    uint32_t pick = ti, k;
    if (src >= 1u && src <= NTRK) {
        pick = src - 1u;
    } else if (src > NTRK) {
        uint32_t best_seq = 0u;
        for (k = 0; k < NTRK; k++) {
            if (ts_run[k].live_seq > best_seq) {
                best_seq = ts_run[k].live_seq;
                pick = k;
            }
        }
    }
    const ts_trk_run_t *r = &ts_run[pick];
    if (!r->live_cnt || !r->live_root) return 0;
    if (out_note) *out_note = r->live_root;
    if (out_vel)  *out_vel  = r->live_vel[(r->live_w ? r->live_w - 1u : 7u) & 7u];
    if (out_cnt)  *out_cnt  = r->live_cnt;
    return 1;
}

static void ts_step_append_unique(step_t *dst, uint8_t note)
{
    uint32_t i;
    if (!note || dst->n >= 4u) return;
    for (i = 0; i < dst->n; i++)
        if (dst->note[i] == note) return;
    dst->note[dst->n++] = note;
}

static inline int ts_step_is_empty(const step_t *s)
{
    return s->time == ST_REST || (s->time == ST_NOTE && s->n == 0u && !s->hit);
}

static uint32_t ts_commit_to_steps(uint32_t ti, uint32_t bars, uint32_t prt_mode)
{
    ti %= NTRK;
    track_t *t = &trk[ti];
    ts_trk_run_t *r = &ts_run[ti];
    uint32_t written = 0u, i, old_len;
    step_t tmp;
    ts_ensure_defaults();
    if (!ts_cfg.trk[ti].mode && ts_cfg.trk[ti].lyr_mode != TS_LYR_ACCOMP) return 0u;

    /* Snapshot current Skiff steps + extended masks for per-track Undo */
    memcpy(ts_undo_buf[ti], t->step, sizeof ts_undo_buf[ti]);
    memcpy(ts_undo_ext[ti], sk_step[ti], sizeof ts_undo_ext[ti]);
    r->undo_plen = (uint16_t)clamp(t->p[P_SLEN], 1, (int32_t)NSTEP);
    r->undo_valid = 1u;

    if (prt_mode == TS_PRT_OVR) {
        uint32_t plen = (uint32_t)clamp((int32_t)(bars * 16u), 1, (int32_t)NSTEP);
        ts_reset_track_seed(ti);
        t->p[P_SLEN] = (int16_t)plen;
        for (i = 0; i < plen; i++) {
            ts_gen_step(t, ti, i, &tmp);
            t->step[i] = tmp;
            sk_step[ti][i] = 0u;
            if (tmp.time == ST_NOTE) written++;
        }
    } else if (prt_mode == TS_PRT_ADD) {
        /* ADD / MERGE: keep all existing Skiff notes & sk_step attributes; fill rests & add harmony */
        uint32_t base_len = (uint32_t)clamp(t->p[P_SLEN] > 0 ? t->p[P_SLEN] : 16, 1, (int32_t)NSTEP);
        uint32_t req_len = (uint32_t)clamp((int32_t)(bars * 16u), 1, (int32_t)NSTEP);
        uint32_t plen = req_len > base_len ? req_len : base_len;
        t->p[P_SLEN] = (int16_t)plen;
        for (i = 0; i < plen; i++) {
            int skip = 0;
            step_t merged;
            ts_hybrid_step(t, ti, i, &t->step[i], &merged, &skip);
            if (!skip && merged.time == ST_NOTE && merged.n) {
                if (ts_step_is_empty(&t->step[i])) {
                    t->step[i] = merged;
                    written++;
                } else if (t->step[i].time == ST_NOTE) {
                    uint8_t prev_n = t->step[i].n, k;
                    for (k = 0; k < merged.n; k++)
                        ts_step_append_unique(&t->step[i], merged.note[k]);
                    if (t->step[i].n > prev_n) written++;
                }
            }
        }
    } else {
        /* APPEND: keep old pattern 0..old_len-1 intact, append new phrase after it */
        old_len = (uint32_t)clamp(t->p[P_SLEN] > 0 ? t->p[P_SLEN] : 16, 1, (int32_t)NSTEP);
        uint32_t add = (uint32_t)clamp((int32_t)(bars * 16u), 1, (int32_t)(NSTEP - old_len));
        if (add > 0u) {
            t->p[P_SLEN] = (int16_t)(old_len + add);
            for (i = 0; i < add; i++) {
                uint32_t dst_i = old_len + i;
                ts_gen_step(t, ti, dst_i, &tmp);
                t->step[dst_i] = tmp;
                sk_step[ti][dst_i] = 0u;
                if (tmp.time == ST_NOTE) written++;
            }
        }
    }
    if (written) t->seq_active = 1u;
    r->last_commit = (uint16_t)written;
    return written;
}

static int ts_undo_commit(uint32_t ti)
{
    ti %= NTRK;
    track_t *t = &trk[ti];
    ts_trk_run_t *r = &ts_run[ti];
    if (!r->undo_valid) return 0;
    memcpy(t->step, ts_undo_buf[ti], sizeof ts_undo_buf[ti]);
    memcpy(sk_step[ti], ts_undo_ext[ti], sizeof ts_undo_ext[ti]);
    t->p[P_SLEN] = (int16_t)clamp(r->undo_plen, 1, (int32_t)NSTEP);
    r->undo_valid = 0u;
    return 1;
}

static void ts_hybrid_step(track_t *t, uint32_t ti, uint32_t idx, const step_t *sk_s, step_t *out, int *skip_hit)
{
    const ts_trk_cfg_t *c = &ts_cfg.trk[ti];
    uint32_t lyr = c->lyr_mode;
    uint8_t guide_n = 0u, guide_v = 96u, guide_c = 0u;
    step_t gen_s;
    *skip_hit = 0;

    if (lyr == TS_LYR_OVR) {
        if (c->mode != TS_ENG_OFF) {
            ts_gen_step(t, ti, idx, out);
            ts_step_post_process(t, ti, idx, out);
            uint8_t ev_vel = step_vel(out) ? step_vel(out) : 96u;
            if (!ts_energy_allow_hit(ti, c->mode == TS_ENG_CHORD, &ev_vel))
                *skip_hit = 1;
            else if (out->time == ST_NOTE)
                step_set_vel(out, ev_vel);
        } else {
            *out = *sk_s;
        }
        return;
    }

    /* Base starts with the Skiff step (preserving sequence notes, flags, ties) */
    *out = *sk_s;
    if (c->mode != TS_ENG_OFF) {
        ts_gen_step(t, ti, idx, &gen_s);
    } else {
        memset(&gen_s, 0, sizeof gen_s);
        gen_s.time = ST_REST;
    }

    if (lyr == TS_LYR_FILL) {
        /* FILL RESTS: keep every Skiff note/tie untouched; fill rests/empty steps from Tessera */
        if (ts_step_is_empty(sk_s) && gen_s.time == ST_NOTE && gen_s.n) {
            uint8_t ev_vel = step_vel(&gen_s) ? step_vel(&gen_s) : 88u;
            if (ts_energy_allow_hit(ti, c->mode == TS_ENG_CHORD, &ev_vel)) {
                *out = gen_s;
                step_set_vel(out, ev_vel);
            }
        }
        ts_step_post_process(t, ti, idx, out);
        return;
    }

    if (lyr == TS_LYR_HARM) {
        /* HARMONY: add scale-snapped Tessera harmony onto Skiff steps, or fill rests gently */
        if (sk_s->time == ST_NOTE && sk_s->n) {
            uint8_t hnote = (gen_s.time == ST_NOTE && gen_s.n)
                ? gen_s.note[0]
                : (uint8_t)(sk_s->note[0] + ((idx & 1u) ? 7 : 4));
            hnote = ts_snap_to_scale(t, hnote);
            if (hnote == sk_s->note[0])
                hnote = ts_snap_to_scale(t, (int32_t)sk_s->note[0] + 7);
            ts_step_append_unique(out, hnote);
        } else if (ts_step_is_empty(sk_s) && gen_s.time == ST_NOTE && gen_s.n) {
            uint8_t ev_vel = (uint8_t)clamp((int32_t)step_vel(&gen_s) - 16, 48, 110);
            if (ts_energy_allow_hit(ti, c->mode == TS_ENG_CHORD, &ev_vel)) {
                *out = gen_s;
                step_set_vel(out, ev_vel);
            }
        }
        ts_step_post_process(t, ti, idx, out);
        return;
    }

    /* TS_LYR_ACCOMP: Live keyboard-following accompaniment layered over Skiff */
    int has_guide = ts_live_guide(ti, &guide_n, &guide_v, &guide_c);
    if (has_guide) {
        if (c->mode != TS_ENG_OFF && gen_s.time == ST_NOTE && gen_s.n) {
            int32_t rel = (int32_t)gen_s.note[0] - 60;
            uint32_t k;
            for (k = 0; k < gen_s.n; k++) {
                int32_t shifted = (int32_t)guide_n - 12 + (k == 0u ? (rel % 12) : ((int32_t)gen_s.note[k] - (int32_t)gen_s.note[0] + (rel % 12)));
                gen_s.note[k] = ts_snap_to_scale(t, shifted);
            }
        } else if ((idx & 3u) == 0u || (idx & 3u) == 2u) {
            /* Even with engine OFF, synthesize rhythmic bass/5th companion following live melody */
            int32_t ivl = (idx & 3u) == 0u ? -12 : -5;
            gen_s.time = ST_NOTE;
            gen_s.n = 1u;
            gen_s.note[0] = ts_snap_to_scale(t, (int32_t)guide_n + ivl);
            step_set_vel(&gen_s, (uint8_t)clamp((int32_t)guide_v - 16, 52, 112));
        }
    }
    if (gen_s.time == ST_NOTE && gen_s.n) {
        if (ts_step_is_empty(out)) {
            *out = gen_s;
        } else if (out->time == ST_NOTE) {
            uint32_t k;
            for (k = 0; k < gen_s.n; k++)
                ts_step_append_unique(out, gen_s.note[k]);
        }
    }
    ts_step_post_process(t, ti, idx, out);
}

#endif /* UNLEASHED_TS_GEN_C */
