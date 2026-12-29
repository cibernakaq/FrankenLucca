/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Theo Dainis (Tessera), Thomas Bradley (Lemonade Sandwich), Felucca Unleashed Contributors
 * Tessera Suite: Long-Form Architecture & One-Button Piece Generator:
 *   - Track FORM (AB..AABC, CONTRAST, DEVELOP, FLOURISH)
 *   - Project CHAIN (WANDER Markov transitions, 4/8/16 bar phrases)
 *   - ENTRIES (AUTO Role detection Bass/Rhythm/Harmony/Melody/Anchor, Cut/Fade layering)
 *   - ENERGY (3-6 min Parabolic Tide + Rests + Level + Per-track Depth)
 *   - PIECE Planner (1..240 min, 10 Shapes, Peak/Count, 15% Return-to-A, 5% Resolution)
 *   - GENERATE (15 Styles + Non-destructive RAM Undo/Swap)
 *   - LANDSCAPE Note Ring Feeder */
#ifndef UNLEASHED_TS_LONGFORM_H
#define UNLEASHED_TS_LONGFORM_H

static const uint8_t TS_FORM_LEN[TS_FORM_N] = {0, 2, 4, 4, 4, 4, 4};
static const uint8_t TS_FORMS[TS_FORM_N][4] = {
    {0, 0, 0, 0}, /* OFF */
    {0, 1, 0, 1}, /* AB */
    {0, 1, 0, 2}, /* ABAC */
    {0, 1, 2, 1}, /* ABCB */
    {0, 0, 1, 0}, /* AABA */
    {0, 1, 2, 0}, /* ABCA */
    {0, 0, 1, 2}, /* AABC */
};

static const uint16_t TS_PL_MINS[22] = {
    0, 1, 2, 3, 4, 5, 6, 8, 10, 12, 15, 20, 25, 30, 40, 45, 60, 75, 90, 120, 180, 240
};

static const char *const TS_GEN_STYLE_NAMES[15] = {
    "AUTUMN", "SHORE", "WOZZA", "ORBIT", "LOOPS",
    "HALO", "MIRROR", "INTERLK", "CRATE", "COSMIC",
    "STATIC", "FORGE", "CHAOS", "FRACTUR", "WILD"
};

/* Snapshot buffer in .pool for Before/After Generate Undo */
typedef struct {
    uint8_t valid;
    int16_t bpm, g_swing;
    uint8_t engines[NTRK], presets[NTRK];
    int16_t tp[NTRK][P_COUNT];
    step_t  steps[NTRK][NSTEP];
    ts_cfg_t cfg;
} ts_gen_bak_t;
static ts_gen_bak_t ts_gen_bak __attribute__((section(".pool")));

static inline uint32_t ts_lf_hash(uint32_t seed, uint32_t step, uint32_t salt)
{
    uint32_t k = seed ^ (step * 0x9E3779B9u) ^ (salt * 0x85EBCA6Bu);
    k = (k ^ (k >> 16)) * 0x7FEB352Du;
    k = (k ^ (k >> 15)) * 0x846CA68Bu;
    return k ^ (k >> 16);
}

static uint32_t ts_lf_proj_seed(void)
{
    uint32_t h = 0x54455353u, i;
    for (i = 0; i < NTRK; i++)
        h = (h ^ (uint32_t)ts_cfg.trk[i].seed) * 16777619u + (i + 1u) * 31u;
    return h;
}

static uint32_t ts_lf_phrase_bars(void)
{
    static const uint8_t PB[5] = {4u, 8u, 16u, 32u, 64u};
    return PB[ts_cfg.lf.ch_phrase % 5u];
}

static int ts_has_active_gen(uint32_t ti)
{
    ti %= NTRK;
    return ts_cfg.trk[ti].mode != TS_ENG_OFF;
}

/* ----------------------------- PIECE SHAPE EVALUATION ----------------------------- */
static int32_t ts_pl_smooth(int32_t t)
{
    if (t <= 0) return 0;
    if (t >= 32767) return 32767;
    return (int32_t)(((uint32_t)((t * t) >> 15) * (uint32_t)(98301 - 2 * t)) >> 15);
}

static int32_t ts_pl_ramp(uint32_t x, uint32_t a, uint32_t b)
{
    if (x <= a) return 0;
    if (x >= b || b <= a) return 32767;
    return ts_pl_smooth((int32_t)(((x - a) * 32767u) / (b - a)));
}

static int32_t ts_pl_shape_eval(uint32_t x) /* x in 0..65536 -> 0..32767 */
{
    uint32_t pk_pct = ts_cfg.lf.pl_peak < 10u ? 10u : ts_cfg.lf.pl_peak > 90u ? 90u : ts_cfg.lf.pl_peak;
    uint32_t pk = (pk_pct * 65536u) / 100u;
    uint32_t n = ts_cfg.lf.pl_cnt < 2u ? 2u : ts_cfg.lf.pl_cnt > 8u ? 8u : ts_cfg.lf.pl_cnt;
    uint32_t u, a, b;
    int32_t env_u = ts_pl_ramp(x, 0u, 7864u);
    int32_t env_d = ts_pl_ramp(65536u - (x > 65536u ? 65536u : x), 0u, 7864u);
    int32_t env = env_u < env_d ? env_u : env_d;

    if (x > 65536u) x = 65536u;
    switch (ts_cfg.lf.pl_shape) {
    case TS_PL_RISE:
        return 3277 + ((29490 * ts_pl_ramp(x, 0u, 65536u)) / 32767);
    case TS_PL_FALL:
        return 32767 - ((29490 * ts_pl_ramp(x, 0u, 65536u)) / 32767);
    case TS_PL_PLAT:
        a = pk > 22938u ? pk - 16384u : 6554u;
        b = pk + 16384u < 58982u ? pk + 16384u : 58982u;
        return x < a ? ts_pl_ramp(x, 0u, a) : x > b ? 32767 - ts_pl_ramp(x, b, 65536u) : 32767;
    case TS_PL_VALLEY:
        a = x > pk ? x - pk : pk - x;
        return ((a < 13107u ? (32767 - (24575 * (32767 - ts_pl_ramp(a, 0u, 13107u))) / 32767) : 32767) * env) / 32767;
    case TS_PL_WAVES:
        u = (x * n) & 0xFFFFu;
        return ((9830 + ((22937 * (int32_t)((u * (65536u - u)) >> 15)) / 32767)) * env) / 32767;
    case TS_PL_BUILDS:
        u = (x * n) & 0xFFFFu;
        return ((8192 + ((24575 * (int32_t)(u >> 1)) / 32767)) * env) / 32767;
    case TS_PL_STEPS: {
        int32_t arch = x < pk ? ts_pl_ramp(x, 0u, pk) : 32767 - ts_pl_ramp(x, pk, 65536u);
        int32_t q = (arch * (int32_t)n + 16383) / 32767;
        return (q < 1 ? 1 : q) * 32767 / (int32_t)n;
    }
    case TS_PL_FLAT:
        return (env * 4) / 5;
    case TS_PL_USER: {
        uint32_t seg = x * 7u, i = seg >> 16;
        if (i >= 7u) return (int32_t)(ts_cfg.lf.pl_user[7] > 100u ? 100u : ts_cfg.lf.pl_user[7]) * 32767 / 100;
        int32_t v0 = (int32_t)(ts_cfg.lf.pl_user[i] > 100u ? 100u : ts_cfg.lf.pl_user[i]) * 32767 / 100;
        int32_t v1 = (int32_t)(ts_cfg.lf.pl_user[i + 1u] > 100u ? 100u : ts_cfg.lf.pl_user[i + 1u]) * 32767 / 100;
        return v0 + ((v1 - v0) * (int32_t)((seg & 0xFFFFu) >> 1)) / 32767;
    }
    default: /* TS_PL_ARCH */
        return x < pk ? ts_pl_ramp(x, 0u, pk) : 32767 - ts_pl_ramp(x, pk, 65536u);
    }
}

static uint32_t ts_pl_total_blocks(void)
{
    uint32_t mins = ts_cfg.lf.pl_len_idx < 22u ? TS_PL_MINS[ts_cfg.lf.pl_len_idx] : 0u;
    if (!mins) return 0u;
    return mins * 60u * (FS / 32u);
}

static uint32_t ts_pl_x_q16(void)
{
    uint32_t tot = ts_pl_total_blocks();
    if (!tot) return 0u;
    uint32_t cur = ts_rt.pl_blk;
    if (cur >= tot) return 65536u;
    return (uint32_t)(((uint64_t)cur << 16) / tot);
}

/* ----------------------------- ENTRIES ROLE GUESS ----------------------------- */
static uint32_t ts_guess_role(uint32_t ti)
{
    ti %= NTRK;
    uint8_t r = ts_cfg.lf.ent_role[ti];
    if (r != TS_ROLE_AUTO && r < TS_ROLE_N) return r;
    const track_t *t = &trk[ti];
    const ts_trk_cfg_t *c = &ts_cfg.trk[ti];
    if (c->mode == TS_ENG_CHORD || t->p[P_CHRD]) return TS_ROLE_HARM;
    if (c->mode == TS_ENG_ATLAS || t->engine == ENGI_DRUM || t->engine == ENGI_DRUMX ||
        t->engine == ENGI_NOISEPRO || t->engine == ENGI_HEX ||
        t->engine == ENGI_PHISEM || t->engine == ENGI_PLATE_2D || t->engine == ENGI_COLLIDE_NL)
        return TS_ROLE_RHY;
    if (t->p[P_TRANS] <= -12 || (ts_run[ti].last_note && ts_run[ti].last_note < 48u))
        return TS_ROLE_BASS;
    return TS_ROLE_MEL;
}

static void ts_entries_eval_phrase(uint32_t phrase_idx, int is_section_edge, uint32_t cur_letter)
{
    uint32_t i, amt = ts_cfg.lf.ent_amt;
    if (!amt) {
        for (i = 0; i < NTRK; i++) ts_rt.ent_mute[i] = 0u;
        return;
    }
    uint32_t seed = ts_lf_proj_seed();
    uint32_t present = 0u, anchors = 0u, cnt = 0u;
    for (i = 0; i < NTRK; i++) {
        if (ts_has_active_gen(i) || trk[i].seq_active) {
            present |= 1u << i;
            if (ts_guess_role(i) == TS_ROLE_ANCHOR) anchors |= 1u << i;
            cnt++;
        }
    }
    if (cnt <= 1u) {
        for (i = 0; i < NTRK; i++) ts_rt.ent_mute[i] = 0u;
        return;
    }
    /* Never leave 0 active tracks */
    uint32_t max_out = (cnt * amt) / 100u;
    if (cur_letter != 0u && max_out < cnt - 1u) max_out++;
    if (max_out >= cnt) max_out = cnt - 1u;

    /* At planned piece climax or home return, open all tracks if section A */
    if (cur_letter == 0u && is_section_edge) max_out = 0u;
    uint32_t tot_blk = ts_pl_total_blocks();
    if (tot_blk) {
        int32_t shp = ts_pl_shape_eval(ts_pl_x_q16());
        uint32_t pl_want = (uint32_t)(((32767 - shp) * (int32_t)(cnt - 1u)) / 32767);
        if (pl_want < max_out || cur_letter == 0u) max_out = (pl_want > cnt - 1u) ? (cnt - 1u) : pl_want;
    }

    if (is_section_edge) {
        /* Layer out: MEL -> HARM -> RHY -> BASS */
        static const uint8_t OUT_ORD[4] = {TS_ROLE_MEL, TS_ROLE_HARM, TS_ROLE_RHY, TS_ROLE_BASS};
        uint32_t out_now = 0u;
        for (i = 0; i < NTRK; i++) ts_rt.ent_mute[i] = 0u;
        for (uint32_t r = 0; r < 4u && out_now < max_out; r++) {
            uint32_t pick = (ts_lf_hash(seed, phrase_idx, 10u + r) % NTRK);
            for (uint32_t k = 0; k < NTRK && out_now < max_out; k++) {
                uint32_t tr = (pick + k) % NTRK;
                if (!(present & (1u << tr)) || (anchors & (1u << tr))) continue;
                if (ts_guess_role(tr) == OUT_ORD[r]) {
                    ts_rt.ent_mute[tr] = 1u;
                    out_now++;
                }
            }
        }
    } else {
        /* Between sections: bring 1 muted track back in (BASS/RHY before MEL) */
        static const uint8_t IN_ORD[4] = {TS_ROLE_BASS, TS_ROLE_RHY, TS_ROLE_HARM, TS_ROLE_MEL};
        for (uint32_t r = 0; r < 4u; r++) {
            for (i = 0; i < NTRK; i++) {
                if (ts_rt.ent_mute[i] && ts_guess_role(i) == IN_ORD[r]) {
                    ts_rt.ent_mute[i] = 0u;
                    return;
                }
            }
        }
    }
}

/* ----------------------------- FORM & CHAIN PLAY/BAR ------------------------------ */
static void ts_longform_play(void)
{
    uint32_t i;
    ts_ensure_defaults();
    ts_rt.lf_blk = 0u;
    ts_rt.pl_blk = 0u;
    ts_rt.ch_sec = 0u;
    ts_rt.ch_rep_cnt = 0u;
    ts_rt.ch_phrase_bar = 0u;
    ts_rt.energy_ph = 0u;
    ts_rt.energy_rest = 0u;
    ts_rt.energy_q15 = 0;
    ts_rt.auto_fill = 0u;
    ts_rt.speac_state = 0u;
    ts_rt.gen_dirty_mask = 0u;
    for (i = 0; i < NTRK; i++) {
        ts_rt.ent_mute[i] = 0u;
        ts_rt.ent_fade_q12[i] = 4096;
        ts_run[i].fm_sec = 0u;
        ts_run[i].fm_rep = 0u;
    }
    ts_organic_play();
}

static void ts_apply_section(uint32_t ti, uint32_t sec_letter, uint32_t contrast_extra)
{
    ti %= NTRK;
    ts_trk_cfg_t *c = &ts_cfg.trk[ti];
    ts_trk_run_t *r = &ts_run[ti];
    uint16_t orig = c->seed ? c->seed : (uint16_t)(101u + ti * 37u);
    uint32_t ctr = (uint32_t)c->contrast + contrast_extra;
    r->fm_sec = (uint8_t)sec_letter;
    if (sec_letter == 0u) {
        r->rng = (uint32_t)orig * 2654435761u + 1u;
    } else {
        uint32_t salt = (uint32_t)orig + sec_letter * (1009u + ctr * 13u) + ((uint32_t)c->develop * r->fm_rep * 37u);
        r->rng = salt * 2654435761u + 1u;
    }
    r->step_idx = 0u;
}

static uint8_t ts_ch_rep_get(uint32_t pos)
{
    uint32_t p = pos & 3u;
    uint8_t v = (p < 3u) ? ts_cfg.lf.ch_rep[p] : ts_cfg.ch_rep4;
    return (v < 1u) ? 1u : (v > 8u ? 8u : v);
}

static void ts_ch_rep_set(uint32_t pos, uint8_t val)
{
    uint32_t p = pos & 3u;
    uint8_t v = (val < 1u) ? 1u : (val > 8u ? 8u : val);
    if (p < 3u) ts_cfg.lf.ch_rep[p] = v;
    else        ts_cfg.ch_rep4 = v;
}

static void ts_longform_bar(uint32_t bar_idx)
{
    uint32_t ti;
    uint32_t pbars = ts_lf_phrase_bars();
    ts_ensure_defaults();
    for (ti = 0; ti < NTRK; ti++) ts_cord_hold_bar(ti);

    /* Huron (2006) ITPRA cadential anticipation fill on final bar N-1 of each phrase */
    ts_rt.auto_fill = (pbars >= 2u && ((bar_idx + 1u) % pbars) == 0u && ts_cfg.speac_en) ? 1u : 0u;

    if (bar_idx == 0u || (bar_idx % pbars) != 0u) return;

    uint32_t phrase_idx = bar_idx / pbars;
    int sec_moved = 0;
    uint32_t global_letter = 0u;
    /* SPEAC (Cope 1987-2005) + HSMM dwell state tracking */
    uint32_t speac_next = 0u;

    /* Project CHAIN progression */
    if (ts_cfg.lf.ch_form && ts_cfg.lf.ch_form < TS_FORM_N) {
        uint32_t flen = TS_FORM_LEN[ts_cfg.lf.ch_form];
        uint32_t rep = ts_ch_rep_get(ts_rt.ch_sec % flen);
        ts_rt.ch_rep_cnt++;
        if (ts_rt.ch_rep_cnt >= rep) {
            ts_rt.ch_rep_cnt = 0u;
            sec_moved = 1;
            uint32_t xq = ts_pl_x_q16();
            if (ts_pl_total_blocks() && xq >= 55705u) { /* last 15%: Return home to A (CONS) */
                ts_rt.ch_sec = 0u;
                speac_next = 4u;
            } else if (ts_cfg.lf.ch_wander && (ts_lf_hash(ts_lf_proj_seed(), phrase_idx, 77u) % 100u) < ts_cfg.lf.ch_wander) {
                ts_rt.ch_sec = (uint8_t)(ts_lf_hash(ts_lf_proj_seed(), phrase_idx, 88u) % flen);
                speac_next = 2u; /* ANT */
            } else {
                ts_rt.ch_sec = (uint8_t)((ts_rt.ch_sec + 1u) % flen);
                speac_next = (ts_rt.ch_sec == 0u) ? 0u : (ts_rt.ch_sec == 1u ? 1u : (ts_rt.ch_sec == 2u ? 2u : 3u));
            }
        } else {
            speac_next = (ts_rt.ch_rep_cnt + 1u >= rep) ? 2u : 1u;
        }
        global_letter = TS_FORMS[ts_cfg.lf.ch_form][ts_rt.ch_sec % flen];
    } else if ((phrase_idx % 4u) == 0u) {
        sec_moved = 1;
        speac_next = 0u;
    }
    ts_rt.speac_state = (uint8_t)speac_next;
    if (sec_moved)
        ts_rt.gen_dirty_mask = (uint8_t)((1u << NTRK) - 1u);

    for (ti = 0; ti < NTRK; ti++) {
        ts_trk_cfg_t *c = &ts_cfg.trk[ti];
        if (ts_cfg.fm_follow[ti] == 2u) continue; /* SKIP */
        if (ts_cfg.lf.ch_form && (c->form == TS_FORM_OFF || ts_cfg.fm_follow[ti] == 1u)) {
            ts_apply_section(ti, global_letter, sec_moved ? 10u : 0u);
        } else if (c->form && c->form < TS_FORM_N) {
            uint32_t fl = TS_FORM_LEN[c->form];
            uint32_t pos = phrase_idx % fl;
            uint32_t let = TS_FORMS[c->form][pos];
            if (let != ts_run[ti].fm_sec) {
                ts_run[ti].fm_rep++;
                ts_apply_section(ti, let, 0u);
            }
        }
    }
    ts_entries_eval_phrase(phrase_idx, sec_moved, global_letter);
}

/* ----------------------------- ENERGY & PIECE TICK ------------------------------ */
static void ts_longform_tick(uint32_t n)
{
    uint32_t i;
    if (!song.playing) return;
    ts_ensure_defaults();
    uint32_t step32 = (n + 16u) / 32u;
    if (!step32) step32 = 1u;
    ts_rt.lf_blk += step32;
    ts_rt.pl_blk += step32;

    uint32_t tot_pl = ts_pl_total_blocks();
    if (tot_pl && ts_rt.pl_blk >= tot_pl) {
        if (ts_cfg.lf.pl_end == TS_END_LOOP) {
            ts_longform_play();
        } else if (ts_cfg.lf.pl_end == TS_END_NEW) {
            for (i = 0; i < NTRK; i++)
                ts_cfg.trk[i].seed = (uint16_t)(1u + (ts_lf_hash(ts_cfg.trk[i].seed, ts_rt.pl_blk, i) & 0x7FFFu));
            ts_longform_play();
        } else if (ts_cfg.lf.pl_end == TS_END_STOP) {
            for (i = 0; i < NTRK; i++) ts_rt.ent_mute[i] = 1u;
        }
    }

    /* Parabolic tide (4 min default cycle = 330750 x 32-sample blocks at 44.1 kHz) */
    int32_t tide = 0;
    if (tot_pl) {
        tide = 2 * ts_pl_shape_eval(ts_pl_x_q16()) - 32767;
    } else if (ts_cfg.lf.en_arc) {
        uint32_t per = 330750u;
        ts_rt.energy_ph = (ts_rt.energy_ph + step32) % per;
        uint32_t x = (uint32_t)(((uint64_t)ts_rt.energy_ph << 16) / per);
        uint32_t h = x & 32767u;
        int32_t v = (int32_t)((h * (32768u - h)) >> 13);
        if (v > 32767) v = 32767;
        tide = (x & 32768u) ? -v : v;
    }
    int32_t e = (tide * (int32_t)ts_cfg.lf.en_arc) / 100 + ((int32_t)ts_cfg.lf.en_level * 32767) / 100;
    if (e < -32767) e = -32767; else if (e > 32767) e = 32767;
    ts_rt.energy_q15 = (int16_t)e;

    /* Periodic silent rests (8..18s every ~4..20 min) */
    if (ts_cfg.lf.en_rests) {
        uint32_t r = ts_cfg.lf.en_rests;
        uint32_t interval_blk = (240u + (100u - r) * 9u) * (FS / 32u);
        uint32_t pos = ts_rt.lf_blk % interval_blk;
        uint32_t rest_dur = 12u * (FS / 32u);
        ts_rt.energy_rest = (pos > (interval_blk - rest_dur)) ? 1u : 0u;
    } else {
        ts_rt.energy_rest = 0u;
    }

    /* Smooth ENTRIES cut/fade envelope per track */
    uint32_t fade_div = (ts_cfg.lf.ent_style == TS_STYLE_CUT) ? 1u : (uint32_t)(ts_cfg.lf.ent_fade ? ts_cfg.lf.ent_fade : 1u) * 96u;
    for (i = 0; i < NTRK; i++) {
        int32_t tgt = ts_rt.ent_mute[i] ? 0 : 4096;
        int32_t cur = ts_rt.ent_fade_q12[i];
        if (cur != tgt) {
            if (fade_div <= 1u) cur = tgt;
            else {
                int32_t step = 4096 / (int32_t)fade_div;
                if (step < 1) step = 1;
                if (cur < tgt) cur = (cur + step > tgt) ? tgt : (cur + step);
                else           cur = (cur - step < tgt) ? tgt : (cur - step);
            }
            ts_rt.ent_fade_q12[i] = (int16_t)cur;
        }
    }
}

static int ts_energy_allow_hit(uint32_t ti, int is_chord, uint8_t *vel)
{
    ti %= NTRK;
    uint32_t dep = (ts_cfg.en_depth_set & (1u << ti)) ? (uint32_t)ts_cfg.lf.en_depth[ti] : 100u;
    if (dep == 0u) return 1;
    if (ts_rt.energy_rest && !is_chord) return 0;
    int32_t e = ((int32_t)ts_rt.energy_q15 * (int32_t)dep) / 100;
    if (e > 0) {
        if (vel) {
            int32_t v = (int32_t)*vel + (e * 12) / 32767;
            *vel = (uint8_t)(v > 127 ? 127 : v);
        }
        return 1;
    }
    if (e < 0) {
        uint32_t s = (uint32_t)(-e);
        if ((ts_lf_hash(ts_run[ti].rng, ts_rt.lf_blk, 55u) & 32767u) < (s * 7u) / 10u)
            return 0;
        if (vel) {
            int32_t v = (int32_t)*vel - (int32_t)((s * 16u) / 32767u);
            *vel = (uint8_t)(v < 1 ? 1 : v);
        }
    }
    return 1;
}

/* ----------------------------- GENERATE (15 STYLES) ------------------------------ */
static void ts_generate_snapshot(void)
{
    uint32_t i;
    ts_gen_bak.valid = 1u;
    ts_gen_bak.bpm = song.g[G_BPM];
    ts_gen_bak.g_swing = song.g[G_SWING];
    memcpy(&ts_gen_bak.cfg, &ts_cfg, sizeof ts_cfg);
    for (i = 0; i < NTRK; i++) {
        ts_gen_bak.engines[i] = trk[i].eng_req;
        ts_gen_bak.presets[i] = trk[i].preset;
        memcpy(ts_gen_bak.tp[i], trk[i].p, sizeof ts_gen_bak.tp[i]);
        memcpy(ts_gen_bak.steps[i], trk[i].step, sizeof ts_gen_bak.steps[i]);
    }
}

static void set_engine_of(track_t *t, uint32_t ei);

/* Zero-large-stack in-place swap (< 256 B stack; fixes previous ~94 KB stack overflow risk) */
static void ts_mem_swap(void *a, void *b, uint32_t n)
{
    uint8_t *pa = (uint8_t *)a, *pb = (uint8_t *)b;
    uint8_t buf[64];
    while (n > 0u) {
        uint32_t k = n > 64u ? 64u : n;
        memcpy(buf, pa, k);
        memcpy(pa, pb, k);
        memcpy(pb, buf, k);
        pa += k; pb += k; n -= k;
    }
}

static void ts_generate_swap(void)
{
    uint32_t i;
    if (!ts_gen_bak.valid) return;
    { int16_t tb = song.g[G_BPM]; song.g[G_BPM] = ts_gen_bak.bpm; ts_gen_bak.bpm = tb; }
    { int16_t ts = song.g[G_SWING]; song.g[G_SWING] = ts_gen_bak.g_swing; ts_gen_bak.g_swing = ts; }
    ts_mem_swap(&ts_cfg, &ts_gen_bak.cfg, (uint32_t)sizeof ts_cfg);
    for (i = 0; i < NTRK; i++) {
        uint8_t te = trk[i].eng_req, tp = trk[i].preset;
        trk[i].eng_req = ts_gen_bak.engines[i];
        trk[i].engine  = ts_gen_bak.engines[i];
        trk[i].preset  = ts_gen_bak.presets[i];
        ts_gen_bak.engines[i] = te;
        ts_gen_bak.presets[i] = tp;
        ts_mem_swap(trk[i].p, ts_gen_bak.tp[i], (uint32_t)sizeof trk[i].p);
        ts_mem_swap(trk[i].step, ts_gen_bak.steps[i], (uint32_t)sizeof trk[i].step);
    }
    ts_longform_play();
}

static void ts_generate_piece(void)
{
    uint32_t i;
    uint32_t style = ts_cfg.lf.gen_style % 15u;
    uint32_t seed  = ts_cfg.lf.gen_seed ? ts_cfg.lf.gen_seed : 1337u;
    uint32_t var   = ts_cfg.lf.gen_var ? ts_cfg.lf.gen_var : 100u;
    uint32_t st    = (seed * 2654435761u) ^ (style * 0x9E3779B9u);

    ts_ensure_defaults();
    ts_generate_snapshot();

    #define TS_GRND() (st ^= st << 13, st ^= st >> 17, st ^= st << 5)
    #define TS_GRR(lo, hi) ((lo) + (int32_t)(((int64_t)(32768 + (((int32_t)(TS_GRND() >> 16) - 32768) * (int32_t)var) / 100) * ((hi) - (lo) + 1)) >> 16))

    static const int16_t STYLE_BPM[15][2] = {
        {64, 78}, {72, 92}, {90, 115}, {80, 108}, {108, 126},
        {58, 76}, {76, 98}, {116, 134}, {82, 96}, {68, 90},
        {120, 140}, {88, 108}, {105, 145}, {92, 128}, {70, 135}
    };
    static const uint8_t STYLE_MODES[15][8] = {
        {TS_ENG_TURING, TS_ENG_EUCLID, TS_ENG_CHORD, TS_ENG_AWAKE,   TS_ENG_CONSTEL, TS_ENG_ANSWER, TS_ENG_MORPH,  TS_ENG_SERIES},  /* 0 AUTUMN */
        {TS_ENG_CHORD,  TS_ENG_CONSTEL,TS_ENG_MORPH, TS_ENG_ANSWER,  TS_ENG_AWAKE,   TS_ENG_SERIES, TS_ENG_EUCLID, TS_ENG_TURING},  /* 1 SHORE */
        {TS_ENG_AWAKE,  TS_ENG_EUCLID, TS_ENG_TURING,TS_ENG_CHORD,   TS_ENG_CONSTEL, TS_ENG_ATLAS,  TS_ENG_QUAD,   TS_ENG_MORPH},   /* 2 WOZZA */
        {TS_ENG_BOUNCE, TS_ENG_CONSTEL,TS_ENG_BOUNCE,TS_ENG_CHORD,   TS_ENG_AWAKE,   TS_ENG_SERIES, TS_ENG_TURING, TS_ENG_EUCLID},  /* 3 ORBIT */
        {TS_ENG_EUCLID, TS_ENG_EUCLID, TS_ENG_EUCLID,TS_ENG_EUCLID,  TS_ENG_POLY,    TS_ENG_MORPH,  TS_ENG_CHORD,  TS_ENG_MARKOV},  /* 4 LOOPS */
        {TS_ENG_CHORD,  TS_ENG_SERIES, TS_ENG_AWAKE, TS_ENG_CHORD,   TS_ENG_ANSWER,  TS_ENG_MORPH,  TS_ENG_TURING, TS_ENG_BOUNCE},  /* 5 HALO */
        {TS_ENG_SERIES, TS_ENG_SERIES, TS_ENG_CHORD, TS_ENG_ATLAS,   TS_ENG_POLY,    TS_ENG_QUAD,   TS_ENG_AWAKE,  TS_ENG_EUCLID},  /* 6 MIRROR */
        {TS_ENG_POLY,   TS_ENG_POLY,   TS_ENG_QUAD,  TS_ENG_EUCLID,  TS_ENG_ATLAS,   TS_ENG_TURING, TS_ENG_MORPH,  TS_ENG_CHORD},   /* 7 INTERLOCK */
        {TS_ENG_ATLAS,  TS_ENG_TURING, TS_ENG_CHORD, TS_ENG_MARKOV,  TS_ENG_EUCLID,  TS_ENG_AWAKE,  TS_ENG_QUAD,   TS_ENG_ANSWER},  /* 8 CRATE */
        {TS_ENG_CONSTEL,TS_ENG_BOUNCE, TS_ENG_ANSWER,TS_ENG_CHORD,   TS_ENG_MORPH,   TS_ENG_SERIES, TS_ENG_AWAKE,  TS_ENG_TURING},  /* 9 COSMIC */
        {TS_ENG_ATLAS,  TS_ENG_MORPH,  TS_ENG_TURING,TS_ENG_EUCLID,  TS_ENG_POLY,    TS_ENG_QUAD,   TS_ENG_MARKOV, TS_ENG_CHORD},   /* 10 STATIC */
        {TS_ENG_QUAD,   TS_ENG_ATLAS,  TS_ENG_POLY,  TS_ENG_CHORD,   TS_ENG_EUCLID,  TS_ENG_TURING, TS_ENG_MORPH,  TS_ENG_MARKOV},  /* 11 FORGE */
        {TS_ENG_TURING, TS_ENG_MARKOV, TS_ENG_ATLAS, TS_ENG_ANSWER,  TS_ENG_BOUNCE,  TS_ENG_POLY,   TS_ENG_MORPH,  TS_ENG_QUAD},    /* 12 CHAOS */
        {TS_ENG_MORPH,  TS_ENG_POLY,   TS_ENG_SERIES,TS_ENG_MARKOV,  TS_ENG_QUAD,    TS_ENG_ATLAS,  TS_ENG_CONSTEL,TS_ENG_CHORD},   /* 13 FRACTURED */
        {TS_ENG_MARKOV, TS_ENG_BOUNCE, TS_ENG_QUAD,  TS_ENG_CONSTEL, TS_ENG_TURING,  TS_ENG_ATLAS,  TS_ENG_POLY,   TS_ENG_ANSWER}   /* 14 WILD */
    };
    static const uint8_t STYLE_ROOTS[6] = {0, 2, 5, 7, 9, 10};
    static const uint8_t STYLE_SCALES[5] = {1, 2, 5, 6, 12}; /* MAJ, MIN, PENTA_MAJ, PENTA_MIN, DORIAN */

    uint8_t root = STYLE_ROOTS[(TS_GRND()) % 6u];
    uint8_t scale = STYLE_SCALES[(TS_GRND()) % 5u];
    song.g[G_BPM] = (int16_t)TS_GRR(STYLE_BPM[style][0], STYLE_BPM[style][1]);

    /* Configure all 8 tracks coherently via set_engine_of() so presets never carry garbage params */
    static const uint8_t ENG_POOL[8] = {ENGI_DRUM, ENGI_VAPRO, 0u /* ANALOG */, 12u /* FM6 */, ENGI_WAVE, ENGI_PLAITS, ENGI_PHISEM, ENGI_VITALIS};
    static const uint8_t POLY_SLEN[4] = {12u, 16u, 20u, 28u};
    for (i = 0; i < NTRK; i++) {
        uint8_t mode = STYLE_MODES[style][i & 7u];
        uint8_t eng = (mode == TS_ENG_ATLAS) ? ENGI_DRUM : ENG_POOL[(i + style) & 7u];
        ts_trk_cfg_t *c = &ts_cfg.trk[i];
        memset(c, 0, sizeof *c);
        c->mode = mode;
        c->seed = (uint16_t)(1u + (TS_GRND() & 0x7FFFu));
        c->tur_len = 8u; c->tur_prob = (uint8_t)TS_GRR(15, 45); c->tur_span = 2u;
        c->euc_steps = (uint8_t)(ts_cfg.meter_mode == 1u ? POLY_SLEN[i & 3u] : (style == 4u ? (9u + i * 2u) : 16u));
        c->euc_pulses = (uint8_t)TS_GRR(3, 7);
        c->euc_rot = (uint8_t)TS_GRR(0, 7);
        c->mkv_leap = (uint8_t)TS_GRR(2, 5); c->mkv_dens = (uint8_t)TS_GRR(60, 88); c->mkv_span = 2u;
        c->mrp_pos = (uint8_t)TS_GRR(20, 80); c->mrp_a = (uint8_t)i; c->mrp_b = (uint8_t)((i + 3u) % 6u); c->mrp_span = 2u;
        c->grd_x = (uint8_t)TS_GRR(40, 200); c->grd_y = (uint8_t)TS_GRR(40, 200); c->grd_dens = 70u; c->grd_toms = 30u;
        c->bnc_speed = (uint8_t)TS_GRR(10, 24); c->bnc_angle = (uint8_t)TS_GRR(20, 65); c->bnc_balls = (uint8_t)(style == 0u ? 5u : 2u);
        c->awk_lena = 5u; c->awk_lenb = 7u; c->awk_prob = 85u;
        c->poly_div[0] = 3u; c->poly_div[1] = 4u; c->poly_div[2] = 5u; c->poly_div[3] = 7u;
        c->poly_pitch[0] = 0u; c->poly_pitch[1] = 2u; c->poly_pitch[2] = 4u; c->poly_pitch[3] = 7u;
        c->poly_span = 2u;
        c->qd_dir = (uint8_t)TS_GRR(0, 3); c->qd_prob = 85u; c->qd_range = 2u;
        c->cs_y = 7u; c->cs_size = 3u; c->cs_dens = 60u; c->cs_auto = (uint8_t)(ts_cfg.meter_mode == 3u ? 2u : 1u); c->cs_len = 8u;
        c->sr_start = (uint8_t)TS_GRR(0, 32); c->sr_intv = 1u; c->sr_loop = 8u;
        c->ch_prog = (uint8_t)TS_GRR(0, 7); c->ch_bars = 2u; c->ch_hit = 1u; c->ch_breath = (uint8_t)(i == 0u ? 0u : 2u);
        c->an_mode = (uint8_t)(ts_cfg.meter_mode == 3u ? 0u : 1u); c->an_vary = 35u; c->an_time = 4u; c->an_len = 4u; c->an_fade = (uint8_t)(ts_cfg.meter_mode == 3u ? 100u : 4u);
        c->acc_lim = 7u;
        c->ev_every = 4u; c->ev_amount = (uint8_t)TS_GRR(10, 35); c->ev_lock = 40u;
        c->org_speed = (uint8_t)TS_GRR(35, 65); c->org_rate = (uint8_t)TS_GRR(35, 65);
        c->tw_human = (uint8_t)TS_GRR(15, 40);
        c->nl_mode = TS_NL_STEP; c->nl_len = 2u;
        c->form = TS_FORM_OFF; c->contrast = 45u; c->develop = 25u;

        set_engine_of(&trk[i], eng);
        trk[i].p[P_ROOT]  = (int16_t)root;
        trk[i].p[P_SCALE] = (int16_t)scale;
        trk[i].p[P_TRANS] = (int16_t)(i == 0u ? -12 : (i == 3u || i == 7u) ? 12 : 0);
        trk[i].p[P_LEVEL] = (int16_t)(i == 0u ? 92 : 76);
        trk[i].p[P_PAN]   = (int16_t)((i & 1u) ? -22 - (int32_t)(i * 3u) : 22 + (int32_t)(i * 3u));
        trk[i].p[P_DLY]   = (int16_t)(mode == TS_ENG_ATLAS ? 8 : TS_GRR(18, 48));
        trk[i].p[P_REV]   = (int16_t)(mode == TS_ENG_ATLAS ? 18 : TS_GRR(32, 68));
        trk[i].p[P_SLEN]  = (int16_t)(ts_cfg.meter_mode == 1u ? POLY_SLEN[i & 3u] : 16);
        trk[i].p[P_SDIV]  = (int16_t)(ts_cfg.meter_mode == 3u ? 0 : ((i == 2u || i == 6u) ? 1 : 2));
        trk[i].p[P_MUTE]  = 0;
        ul_aksak_mode[i]  = (uint8_t)(ts_cfg.meter_mode == 2u ? (1u + (i % 4u)) : 0u);
        ts_reset_track_seed(i);
    }

    /* Long-form architecture & duration mode */
    ts_cfg.lf.ch_form   = (uint8_t)TS_GRR(1, 6);
    ts_cfg.lf.ch_phrase = (uint8_t)(ts_cfg.dur_mode == 0u ? 0u : ts_cfg.dur_mode == 1u ? 1u : ts_cfg.dur_mode == 2u ? 2u : 1u);
    ts_cfg.lf.ch_wander = (uint8_t)TS_GRR(20, 55);
    ts_cfg.lf.ent_amt   = (uint8_t)TS_GRR(35, 70);
    ts_cfg.lf.ent_dwell = 2u;
    ts_cfg.lf.ent_style = TS_STYLE_FADE;
    ts_cfg.lf.ent_fade  = 1u;
    ts_cfg.lf.en_arc    = (uint8_t)TS_GRR(30, 65);
    ts_cfg.lf.en_rests  = (uint8_t)(style == 1u || style == 5u ? 35u : 15u);
    if (ts_cfg.dur_mode == 3u && !ts_cfg.lf.pl_len_idx) ts_cfg.lf.pl_len_idx = 5u; /* 5 min planned piece */

    /* Wire 8 organic cords across all 8 tracks (TIDE/SWARM -> CUT/SHP/PAN/DLY/REV/GEN) */
    for (i = 0; i < TS_CORD_LIVE; i++) ts_cfg.cords[i].on = 0u;
    for (i = 0; i < NTRK && i < TS_CORD_LIVE; i++) {
        static const uint8_t CD_POOL[8] = {
            TS_CD_CUT, TS_CD_SHP, TS_CD_PAN, TS_CD_DLY,
            TS_CD_REV, TS_CD_LFO_RTE, TS_CD_CUT, TS_CD_PAN
        };
        ts_cfg.cords[i].on = 1u;
        ts_cfg.cords[i].src = (uint8_t)(i < 3u ? (TS_CS_TIDE1 + i) : (TS_CS_SWARM1 + (i - 3u)));
        ts_cfg.cords[i].src_trk = (uint8_t)i;
        ts_cfg.cords[i].dst = CD_POOL[i & 7u];
        ts_cfg.cords[i].dst_trk = (uint8_t)i;
        ts_cfg.cords[i].kind = TS_CK_BI;
        ts_cfg.cords[i].amt = (int8_t)TS_GRR(22, 48);
    }
    ts_longform_play();
    #undef TS_GRND
    #undef TS_GRR
}

/* ----------------------------- LANDSCAPE NOTE RING ----------------------------- */
static void ts_land_push(uint32_t ti, uint8_t note, uint8_t vel)
{
    if (!ts_rt.land_open || trk[ti % NTRK].p[P_MUTE]) return;
    uint32_t w = ts_rt.land_w & 15u;
    ts_rt.land_t[w] = (uint8_t)(ti % NTRK);
    ts_rt.land_n[w] = note;
    ts_rt.land_v[w] = vel;
    ts_rt.land_w = (uint8_t)(w + 1u);
}

#endif /* UNLEASHED_TS_LONGFORM_H */
