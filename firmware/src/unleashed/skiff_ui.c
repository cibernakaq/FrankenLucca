/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 * Skiff Suite (v0.16) Interactive UI Pages, .pool 1024-Step Note/Range Editor,
 * FEEL Matrix, FREE TAKE BPM Picker, LANE MIX, ENV 2, STRUM/FOLLOW, SONG SND & ALL OPS. */
#ifndef UNLEASHED_SKIFF_UI_C
#define UNLEASHED_SKIFF_UI_C

/* UI-local cursors/state (kept small outside audio ISR) */
static uint8_t  sk_ui_note_slot;     /* selected note slot 0..3 inside step in NOTES */
static uint8_t  sk_ui_lane;          /* selected drum lane 0..7 in LANE MIX */
static uint8_t  sk_ui_take_q = 1u;   /* FREE TAKE quantize/keep-feel toggle */
static uint8_t  sk_ui_song_snd_row;  /* SONG SND row selector */
static uint8_t  sk_ui_fm_op;         /* ALL OPS focused operator 0..5 */

static int skiff_ui_page(uint32_t g)
{
    return g >= GR_SK_NOTES && g <= GR_SK_OPS;
}

/* --------------------- 1024-Step .pool Note / Range Span Editor (NOTES) --- */
/* Edits individual note[slot] inside t->step[cursor] without mutating other voices in polyphony. */
static void sk_notes_get_span(uint32_t ti, uint32_t step_i, uint32_t nslot,
                              uint32_t *out_start, uint32_t *out_len, uint8_t *out_pitch)
{
    const track_t *t = &trk[ti % NTRK];
    uint32_t len = t->p[P_SLEN] > 0 ? (uint32_t)t->p[P_SLEN] : 1u;
    uint32_t i = step_i % len, s = i, e;
    const step_t *st = &t->step[i];
    uint8_t note = (nslot < st->n) ? st->note[nslot] : 0u;
    if (!note && st->time == ST_TIE) {
        /* Walk backward to find owning ST_NOTE */
        uint32_t steps_back = 0u;
        uint32_t p = i;
        while (steps_back < len) {
            p = p ? p - 1u : len - 1u;
            steps_back++;
            if (t->step[p].time == ST_NOTE && t->step[p].n) {
                s = p;
                note = t->step[p].note[nslot < t->step[p].n ? nslot : 0u];
                break;
            }
            if (t->step[p].time != ST_TIE) break;
        }
    }
    if (!note) { *out_start = i; *out_len = 0u; *out_pitch = 0u; return; }
    /* Walk forward while next step either is ST_TIE or has sk_step_ties holding `note` */
    e = 1u;
    while (e < len) {
        uint32_t nx = (s + e) % len;
        const step_t *ns = &t->step[nx];
        if (ns->time == ST_TIE) { e++; continue; }
        if (ns->time == ST_NOTE) {
            uint32_t ties = sk_step_ties(ti, nx, ns), k, found = 0u;
            for (k = 0; k < ns->n && k < 4u; k++)
                if (((ties >> k) & 1u) && ns->note[k] == note) { found = 1u; break; }
            if (found) { e++; continue; }
        }
        break;
    }
    *out_start = s;
    *out_len = e;
    *out_pitch = note;
}

static void sk_notes_resize_span(uint32_t ti, uint32_t start, uint32_t old_len, uint32_t new_len, uint8_t note)
{
    track_t *t = &trk[ti % NTRK];
    uint32_t plen = t->p[P_SLEN] > 0 ? (uint32_t)t->p[P_SLEN] : 1u, k, j;
    if (!note || new_len < 1u || new_len > plen) return;
    /* Copy track steps & ext into .pool buffer (never stack!) */
    memcpy(sk_ed_work, t->step, sizeof sk_ed_work);
    memcpy(sk_ed_ext, sk_step[ti], sizeof sk_ed_ext);
    memset(&sk_ed_keep, 0, sizeof sk_ed_keep);
    for (k = 1u; k < old_len; k++) {
        uint32_t idx = (start + k) % plen;
        step_t *ws = &sk_ed_work[idx];
        if (ws->time == ST_TIE) {
            ws->time = ST_REST;
            sk_ed_ext[idx] = 0u;
        } else if (ws->time == ST_NOTE) {
            uint32_t ties = sk_ed_ext[idx] & SK_TIE_MASK;
            for (j = 0; j < ws->n && j < 4u; j++) {
                if (((ties >> j) & 1u) && ws->note[j] == note) {
                    /* Remove tied duplicate note cleanly */
                    uint32_t r;
                    uint32_t nt = 0u;
                    for (r = 0; r < ws->n; r++) {
                        if (r == j) continue;
                        if (r > j) {
                            ws->note[r - 1u] = ws->note[r];
                            if ((ties >> r) & 1u) nt |= 1u << (r - 1u);
                        } else {
                            if ((ties >> r) & 1u) nt |= 1u << r;
                        }
                    }
                    ws->n--;
                    sk_ed_ext[idx] = (uint16_t)((sk_ed_ext[idx] & ~SK_TIE_MASK) | nt);
                    if (!ws->n && !ws->hit) ws->time = ST_REST;
                    break;
                }
            }
        }
    }
    for (k = 1u; k < new_len; k++) {
        uint32_t idx = (start + k) % plen;
        step_t *ws = &sk_ed_work[idx];
        if (ws->time == ST_REST && !ws->n && !ws->hit) {
            ws->time = ST_TIE;
        } else if (ws->time == ST_NOTE && ws->n < 4u) {
            uint32_t found = 0u;
            for (j = 0; j < ws->n; j++)
                if (ws->note[j] == note) { sk_ed_ext[idx] |= (uint16_t)(1u << j); found = 1u; break; }
            if (!found) {
                ws->note[ws->n] = note;
                sk_ed_ext[idx] |= (uint16_t)(1u << ws->n);
                ws->n++;
            }
        }
        sm_set(&sk_ed_keep, idx);
    }
    memcpy(t->step, sk_ed_work, sizeof t->step);
    memcpy(sk_step[ti], sk_ed_ext, sizeof sk_step[ti]);
    t->seq_active = 1u;
}

/* ----------------------------------------------------- Card Definitions --- */
static int skiff_ui_card(uint32_t g, uint32_t c, const char **lb, char *val, const char **unit, int32_t *ratio)
{
    static const char *const DIR_N_STR[DIR_N] = {"FWD", "REV", "PING", "RAND"};
    static const char *const STRUM_N_STR[STRUM_N] = {"DOWN", "UP", "ALT"};
    static const char *const FOL_N_STR[FOL_N] = {"KEY", "SCAL", "FIT"};
    static const char *const THR_N_STR[THR_N] = {"SNAP", "1BT", "4BT"};
    static const char *const LN_NAME[8] = {"BD", "SD", "CP", "CH", "OH", "TM", "RS", "CB"};
    uint32_t ti = song.sel % NTRK;
    const ul_skiff_trk_t *sk = &ul_ext.sk[ti];
    track_t *t = &trk[ti];
    *lb = "";
    *unit = "";
    *ratio = -1;
    val[0] = 0;
    c &= 3u;

    switch (g) {
    case GR_SK_NOTES: {
        uint32_t st_i = ui.cursor % NSTEP, s_start, s_len;
        uint8_t pitch = 0u;
        step_t *st = &t->step[st_i];
        sk_notes_get_span(ti, st_i, sk_ui_note_slot, &s_start, &s_len, &pitch);
        if (c == 0u) {
            *lb = "VOICE";
            if (!pitch) str_cpy(val, "--", 4);
            else {
                fmt_int(val, (int32_t)sk_ui_note_slot + 1);
                str_cpy(val + str_len(val), "/", 2);
                fmt_int(val + str_len(val), st->n ? (int32_t)st->n : 1);
            }
            *ratio = pitch ? (int32_t)sk_ui_note_slot * 333 : 0;
            return 1;
        }
        if (c == 1u) {
            *lb = "LEN";
            fmt_int(val, (int32_t)s_len);
            *unit = "ST";
            *ratio = clamp((int32_t)s_len * 1000 / 16, 0, 1000);
            return s_len > 0u;
        }
        if (c == 2u) {
            *lb = "PITCH";
            if (!pitch) str_cpy(val, "--", 4);
            else {
                str_cpy(val, N_NOTE[pitch % 12u], 4);
                fmt_int(val + str_len(val), (int32_t)(pitch / 12u) - 1);
            }
            *ratio = pitch ? (int32_t)pitch * 1000 / 127 : 0;
            return pitch != 0u;
        }
        *lb = "TIE";
        if (!st->n || sk_ui_note_slot >= st->n) str_cpy(val, "--", 4);
        else {
            uint32_t tied = (sk_step_ties(ti, st_i, st) >> sk_ui_note_slot) & 1u;
            str_cpy(val, tied ? "ON" : "OFF", 4);
            *ratio = tied ? 1000 : 0;
            return tied != 0u;
        }
        return 0;
    }
    case GR_SK_FEEL: {
        uint32_t st_i = ui.cursor % NSTEP;
        const step_t *st = &t->step[st_i];
        int32_t n64 = sk_step_nudge64(ti, st_i, st);
        if (c == 0u) {
            *lb = "NUDGE";
            duell_fmt_signed(val, n64);
            *ratio = (n64 - SK_NUDGE_MIN) * 1000 / 63;
            return n64 != 0;
        }
        if (c == 1u) {
            uint32_t v = step_vel(st) ? step_vel(st) : 96u;
            *lb = "VEL";
            fmt_int(val, (int32_t)v);
            *ratio = (int32_t)v * 1000 / 127;
            return v != 96u;
        }
        if (c == 2u) {
            uint32_t fl = sk_step_flam(ti, st_i);
            *lb = "FLAM";
            str_cpy(val, fl ? "ON" : "OFF", 4);
            *ratio = fl ? 1000 : 0;
            return fl != 0u;
        }
        *lb = "DIR";
        str_cpy(val, DIR_N_STR[sk->dir % DIR_N], 6);
        *ratio = (int32_t)(sk->dir % DIR_N) * 333;
        return sk->dir != 0u;
    }
    case GR_SK_TAKE: {
        if (c == 0u) {
            *lb = "BPM";
            fmt_int(val, (int32_t)sk_free_bpm);
            *ratio = clamp(((int32_t)sk_free_bpm - 40) * 1000 / 200, 0, 1000);
            return 1;
        }
        if (c == 1u) {
            *lb = "OFFSET";
            fmt_int(val, sk_free_off_samp / 44);
            *unit = "MS";
            *ratio = 500;
            return sk_free_off_samp != 0;
        }
        if (c == 2u) {
            *lb = "BARS";
            fmt_int(val, (int32_t)(sk_free_bars ? sk_free_bars : 1u));
            *ratio = clamp((int32_t)sk_free_bars * 1000 / 32, 0, 1000);
            return 1;
        }
        *lb = "TAKE";
        str_cpy(val, sk_take_cnt ? "[OCT+]" : "--", 8);
        return sk_take_cnt > 0u;
    }
    case GR_SK_LANE: {
        uint32_t ln = sk_ui_lane & 7u;
        if (c == 0u) {
            *lb = "LANE";
            str_cpy(val, LN_NAME[ln], 4);
            *ratio = (int32_t)ln * 1000 / 7;
            return 1;
        }
        if (c == 1u) {
            int32_t pan = sk->dlane_pan[ln];
            *lb = "PAN";
            if (!pan) str_cpy(val, "C", 3);
            else { val[0] = pan < 0 ? 'L' : 'R'; fmt_int(val + 1, pan < 0 ? -pan : pan); }
            *ratio = (pan + 63) * 1000 / 126;
            return pan != 0;
        }
        if (c == 2u) {
            int32_t tu = sk->dlane_tune[ln];
            *lb = "TUNE";
            duell_fmt_signed(val, tu);
            *unit = "ST";
            *ratio = (tu + 24) * 1000 / 48;
            return tu != 0;
        }
        {
            int32_t dc = sk->dlane_decay[ln];
            *lb = "DECAY";
            duell_fmt_signed(val, dc);
            *ratio = (dc + 64) * 1000 / 127;
            return dc != 0;
        }
    }
    case GR_SK_ENV2: {
        static const char *const L[4] = {"ATK2", "DEC2", "SUS2", "REL2"};
        const uint8_t *ev = &sk->eg2_atk;
        *lb = L[c];
        fmt_int(val, ev[c]);
        *ratio = (int32_t)ev[c] * 1000 / 127;
        return ev[c] != 0u;
    }
    case GR_SK_STRUM: {
        if (c == 0u) {
            *lb = "STRUM";
            if (!sk->strum) str_cpy(val, "OFF", 4);
            else { fmt_int(val, sk->strum); *unit = "MS"; }
            *ratio = (int32_t)sk->strum * 10;
            return sk->strum > 0u;
        }
        if (c == 1u) {
            *lb = "ORDER";
            str_cpy(val, STRUM_N_STR[sk->strum_dir % STRUM_N], 6);
            *ratio = (int32_t)(sk->strum_dir % STRUM_N) * 500;
            return sk->strum_dir != 0u;
        }
        if (c == 2u) {
            *lb = "RECFL";
            str_cpy(val, ul_ext.sk_rec_feel ? "ON" : "OFF", 4);
            *ratio = ul_ext.sk_rec_feel ? 1000 : 0;
            return ul_ext.sk_rec_feel != 0u;
        }
        *lb = "THROW";
        str_cpy(val, THR_N_STR[sk->thr_ret % THR_N], 6);
        *ratio = (int32_t)(sk->thr_ret % THR_N) * 500;
        return sk->thr_ret != 0u;
    }
    case GR_SK_FOL: {
        if (c == 0u) {
            *lb = "FOLLOW";
            if (!sk->fol_src) str_cpy(val, "OFF", 4);
            else { val[0] = 'T'; fmt_int(val + 1, sk->fol_src); }
            *ratio = (int32_t)sk->fol_src * 250;
            return sk->fol_src != 0u;
        }
        if (c == 1u) {
            *lb = "MODE";
            str_cpy(val, FOL_N_STR[sk->fol_map % FOL_N], 6);
            *ratio = (int32_t)(sk->fol_map % FOL_N) * 500;
            return sk->fol_map != 0u;
        }
        if (c == 2u) {
            *lb = "SHIFT";
            duell_fmt_signed(val, sk->fol_root);
            *unit = "ST";
            *ratio = (sk->fol_root + 12) * 1000 / 24;
            return sk->fol_root != 0;
        }
        *lb = "SRC";
        if (sk->fol_src && sk->fol_src <= NTRK && sk_fol[sk->fol_src - 1u].n)
            str_cpy(val, N_NOTE[sk_fol[sk->fol_src - 1u].root % 12u], 4);
        else
            str_cpy(val, "--", 4);
        return 0;
    }
    case GR_SK_SONG: {
        uint32_t r = ui.song_row < CHAIN_ROWS ? ui.song_row : 0u;
        uint32_t st = ui.song_trk % NTRK;
        const sk_song_snd_t *ss = &sk_song_snd[r][st];
        if (c == 0u) {
            *lb = "ROW";
            fmt_int(val, (int32_t)r + 1);
            *ratio = (int32_t)r * 1000 / 15;
            return 1;
        }
        if (c == 1u) {
            *lb = "TRACK";
            val[0] = 'T'; fmt_int(val + 1, (int32_t)st + 1);
            *ratio = (int32_t)st * 333;
            return 1;
        }
        if (c == 2u) {
            *lb = "ENG";
            if (!ss->on) str_cpy(val, "KEEP", 5);
            else str_cpy(val, ENGINES[ss->engine % NENGINES]->name, 7);
            *ratio = ss->on ? ((int32_t)ss->engine * 1000 / (int32_t)NENGINES) : 0;
            return ss->on != 0u;
        }
        *lb = "PRESET";
        if (!ss->on) str_cpy(val, "--", 4);
        else { fmt_int(val, (int32_t)ss->preset + 1); *ratio = (int32_t)ss->preset * 1000 / 32; }
        return ss->on != 0u;
    }
    case GR_SK_OPS: {
        uint32_t opi = sk_ui_fm_op % 6u;
        const uint8_t *op = fm6_patch[ti] + (5u - opi) * FP_OP;
        if (c == 0u) {
            *lb = "OP";
            val[0] = 'O'; val[1] = 'P'; fmt_int(val + 2, (int32_t)opi + 1);
            *ratio = (int32_t)opi * 200;
            return 1;
        }
        if (c == 1u) {
            *lb = "LEVEL";
            fmt_int(val, op[FP_OL]);
            *ratio = (int32_t)op[FP_OL] * 1000 / 99;
            return 1;
        }
        if (c == 2u) {
            *lb = "CRS";
            fmt_int(val, op[FP_FC]);
            *ratio = (int32_t)op[FP_FC] * 1000 / 31;
            return 1;
        }
        *lb = "DET";
        duell_fmt_signed(val, (int32_t)op[FP_DET] - 7);
        *ratio = (int32_t)op[FP_DET] * 1000 / 14;
        return op[FP_DET] != 7u;
    }
    default:
        break;
    }
    return 0;
}

/* ------------------------------------------------------ Knob Handlers --- */
static void skiff_ui_knob(uint32_t g, uint32_t c, int32_t s)
{
    uint32_t ti = song.sel % NTRK;
    ul_skiff_trk_t *sk = &ul_ext.sk[ti];
    track_t *t = &trk[ti];
    c &= 3u;

    switch (g) {
    case GR_SK_NOTES: {
        uint32_t st_i = ui.cursor % NSTEP, s_start, s_len;
        uint8_t pitch = 0u;
        step_t *st = &t->step[st_i];
        sk_notes_get_span(ti, st_i, sk_ui_note_slot, &s_start, &s_len, &pitch);
        if (c == 0u) {
            uint32_t max_n = st->n ? st->n : 1u;
            sk_ui_note_slot = (uint8_t)((sk_ui_note_slot + max_n + (s > 0 ? 1u : max_n - 1u)) % max_n);
        } else if (c == 1u && pitch) {
            uint32_t plen = t->p[P_SLEN] > 0 ? (uint32_t)t->p[P_SLEN] : 1u;
            uint32_t nl = (uint32_t)clamp((int32_t)s_len + s, 1, (int32_t)plen);
            sk_notes_resize_span(ti, s_start, s_len, nl, pitch);
        } else if (c == 2u && st->n && sk_ui_note_slot < st->n) {
            st->note[sk_ui_note_slot] = (uint8_t)clamp((int32_t)st->note[sk_ui_note_slot] + s, 0, 127);
        } else if (c == 3u && st->n && sk_ui_note_slot < st->n) {
            uint32_t ties = sk_step_ties(ti, st_i, st);
            ties ^= 1u << sk_ui_note_slot;
            sk_step_set_ties(ti, st_i, ties);
        }
        break;
    }
    case GR_SK_FEEL: {
        uint32_t st_i = ui.cursor % NSTEP;
        step_t *st = &t->step[st_i];
        if (c == 0u) {
            int32_t v = clamp(sk_step_nudge64(ti, st_i, st) + s, SK_NUDGE_MIN, SK_NUDGE_MAX);
            sk_step_set_nudge64(ti, st_i, st, v);
            t->p[P_SQNT] = 0; /* reveal microtiming immediately when nudged */
        } else if (c == 1u) {
            uint32_t v = (uint32_t)clamp((int32_t)(step_vel(st) ? step_vel(st) : 96u) + s * 4, 1, 127);
            step_set_vel(st, v);
        } else if (c == 2u) {
            sk_step_set_flam(ti, st_i, (s > 0) ? 1u : (s < 0 ? 0u : (sk_step_flam(ti, st_i) ^ 1u)));
        } else {
            sk->dir = (uint8_t)((sk->dir + DIR_N + (s > 0 ? 1 : -1)) % DIR_N);
        }
        break;
    }
    case GR_SK_TAKE: {
        if (c == 0u) sk_free_bpm = (uint16_t)clamp((int32_t)sk_free_bpm + s, 40, 240);
        else if (c == 1u) sk_free_off_samp += s * 441;
        else if (c == 2u) sk_free_bars = (uint8_t)clamp((int32_t)(sk_free_bars ? sk_free_bars : 1) + s, 1, (int32_t)(NSTEP / 16u));
        else if (c == 3u && s > 0 && sk_take_cnt) {
            uint32_t n = sk_take_commit(ti, sk_free_bpm, sk_free_off_samp, sk_free_bars ? sk_free_bars : 1u, 1);
            ui_message(n ? "FREE TAKE APPLIED" : "NO NOTES FOUND");
        }
        break;
    }
    case GR_SK_LANE: {
        uint32_t ln = sk_ui_lane & 7u;
        if (c == 0u) sk_ui_lane = (uint8_t)((sk_ui_lane + 8u + (s > 0 ? 1 : -1)) & 7u);
        else if (c == 1u) sk->dlane_pan[ln] = (int8_t)clamp((int32_t)sk->dlane_pan[ln] + s * 4, -63, 63);
        else if (c == 2u) sk->dlane_tune[ln] = (int8_t)clamp((int32_t)sk->dlane_tune[ln] + s, -24, 24);
        else sk->dlane_decay[ln] = (int8_t)clamp((int32_t)sk->dlane_decay[ln] + s * 4, -64, 63);
        break;
    }
    case GR_SK_ENV2: {
        uint8_t *ev = &sk->eg2_atk;
        ev[c] = (uint8_t)clamp((int32_t)ev[c] + s * 4, 0, 127);
        break;
    }
    case GR_SK_STRUM: {
        if (c == 0u) sk->strum = (uint8_t)clamp((int32_t)sk->strum + s * 5, 0, 100);
        else if (c == 1u) sk->strum_dir = (uint8_t)((sk->strum_dir + STRUM_N + (s > 0 ? 1 : -1)) % STRUM_N);
        else if (c == 2u) ul_ext.sk_rec_feel = (s > 0) ? 1u : 0u;
        else sk->thr_ret = (uint8_t)((sk->thr_ret + THR_N + (s > 0 ? 1 : -1)) % THR_N);
        break;
    }
    case GR_SK_FOL: {
        if (c == 0u) sk->fol_src = (uint8_t)clamp((int32_t)sk->fol_src + s, 0, NTRK);
        else if (c == 1u) sk->fol_map = (uint8_t)((sk->fol_map + FOL_N + (s > 0 ? 1 : -1)) % FOL_N);
        else sk->fol_root = (int8_t)clamp((int32_t)sk->fol_root + s, -12, 12);
        break;
    }
    case GR_SK_SONG: {
        uint32_t r = ui.song_row < CHAIN_ROWS ? ui.song_row : 0u;
        uint32_t st = ui.song_trk % NTRK;
        sk_song_snd_t *ss = &sk_song_snd[r][st];
        if (c == 0u) ui.song_row = (uint8_t)clamp((int32_t)ui.song_row + s, 0, (int32_t)CHAIN_ROWS - 1);
        else if (c == 1u) ui.song_trk = (uint8_t)((ui.song_trk + NTRK + (s > 0 ? 1 : -1)) % NTRK);
        else if (c == 2u) {
            if (!ss->on && s > 0) {
                ss->on = 1u;
                ss->engine = trk[st].eng_req;
                ss->preset = trk[st].preset;
                ul_ext.sk_song_snd_on = 1u;
            } else if (ss->on) {
                int32_t ne = (int32_t)ss->engine + s;
                if (ne < 0) ss->on = 0u;
                else ss->engine = (uint8_t)(ne % NENGINES);
                if (ENGINES[ss->engine]->npresets) ss->preset %= ENGINES[ss->engine]->npresets;
            }
        } else if (ss->on && ENGINES[ss->engine]->npresets) {
            uint32_t np = ENGINES[ss->engine]->npresets;
            ss->preset = (uint8_t)((ss->preset + np + (s > 0 ? 1 : -1)) % np);
        }
        break;
    }
    case GR_SK_OPS: {
        uint32_t opi = sk_ui_fm_op % 6u;
        uint8_t *op = fm6_patch[ti] + (5u - opi) * FP_OP;
        if (c == 0u) sk_ui_fm_op = (uint8_t)((sk_ui_fm_op + 6u + (s > 0 ? 1 : -1)) % 6u);
        else if (c == 1u) { op[FP_OL] = (uint8_t)clamp((int32_t)op[FP_OL] + s * 2, 0, 99); fm6_adopt(ti); }
        else if (c == 2u) { op[FP_FC] = (uint8_t)clamp((int32_t)op[FP_FC] + s, 0, 31); fm6_adopt(ti); }
        else { op[FP_DET] = (uint8_t)clamp((int32_t)op[FP_DET] + s, 0, 14); fm6_adopt(ti); }
        break;
    }
    default:
        break;
    }
    ui.force = 1;
}

/* ----------------------------------------------------- Canvas Graphs --- */
static void skiff_ui_graph(uint32_t g, uint16_t c)
{
    static const char *const LN_NAME[8] = {"BD", "SD", "CP", "CH", "OH", "TM", "RS", "CB"};
    static const char *const DIR_N_STR[DIR_N] = {"FWD", "REV", "PING", "RAND"};
    static const char *const STRUM_N_STR[STRUM_N] = {"DOWN", "UP", "ALT"};
    static const char *const FOL_N_STR[FOL_N] = {"KEY", "SCAL", "FIT"};
    static const char *const THR_N_STR[THR_N] = {"SNAP", "1BT", "4BT"};
    uint32_t ti = song.sel % NTRK, i;
    const track_t *t = &trk[ti];
    uint16_t tc = T_TRK(ti);
    int32_t h = (int32_t)graph_h();
    int32_t tall = (h >= 150);
    char b[28];
    (void)c;
    cv_oy = 0;

    switch (g) {
    case GR_SK_NOTES: {
        uint32_t base = (ui.cursor / 16u) * 16u, len = t->p[P_SLEN] ? (uint32_t)t->p[P_SLEN] : 1u;
        uint32_t st_i = ui.cursor % NSTEP, s_start = 0u, s_len = 0u;
        uint8_t pitch = 0u;
        int32_t grid_h = tall ? 156 : (h - 26);
        int32_t row_h = (grid_h - 10) / 4;
        cv_text_on(8, 3, &AF_S, "NOTES SPAN / TIES", tc, T_SURF);
        sk_notes_get_span(ti, st_i, sk_ui_note_slot, &s_start, &s_len, &pitch);
        str_cpy(b, "LEN:", sizeof b); fmt_int(b + 4, (int32_t)s_len);
        cv_text_r(232, 3, &AF_S, b, s_len ? T_ACCENT : T_DIM, T_SURF);

        for (i = 0u; i < 16u && base + i < len; i++) {
            uint32_t si = base + i;
            int32_t x = 8 + (int32_t)i * 14;
            const step_t *st = &t->step[si];
            uint32_t ties = sk_step_ties(ti, si, st), k;
            uint16_t sbg = (si == ui.cursor) ? T_RAISE : T_BG;
            cv_rect(x, 22, 12, grid_h, sbg);
            if (si == ui.cursor) cv_frame(x, 22, 12, grid_h, tc);
            for (k = 0u; k < st->n && k < 4u; k++) {
                int32_t y = 22 + grid_h - 6 - (int32_t)(k + 1u) * row_h + (row_h - 10) / 2;
                uint16_t bc = (si == ui.cursor && k == sk_ui_note_slot) ? T_ACCENT : tc;
                if ((ties >> k) & 1u)
                    cv_rect(x - 3, y + 2, 14, 6, bc);
                else
                    cv_rrect(x + 1, y, 10, 10, 2, bc, sbg);
            }
            if (st->time == ST_TIE)
                cv_rect(x - 3, 22 + grid_h / 2 - 3, 14, 6, T_MID);
        }
        if (tall) {
            int32_t iy = 184;
            cv_rrect(8, iy, 224, 34, 4, T_BG, T_SURF);
            cv_frame(8, iy, 224, 34, T_LINE);
            str_cpy(b, "ST:", sizeof b); fmt_int(b + 3, (int32_t)st_i + 1);
            str_cpy(b + str_len(b), "  V", sizeof b - str_len(b));
            fmt_int(b + str_len(b), (int32_t)sk_ui_note_slot + 1);
            cv_text_on(14, iy + 3, &AF_S, b, T_TEXT, T_BG);
            if (pitch) {
                str_cpy(b, N_NOTE[pitch % 12u], sizeof b);
                fmt_int(b + str_len(b), (int32_t)(pitch / 12u) - 1);
            } else {
                str_cpy(b, "--", sizeof b);
            }
            cv_text_r(226, iy + 3, &AF_S, b, pitch ? T_ACCENT : T_DIM, T_BG);
            cv_text_on(14, iy + 18, &AF_S, "K1:VOI K2:LEN K3:PIT K4:TIE", T_MID, T_BG);
            cv_text_on(8, h - 17, &AF_S, "1024-STEP .POOL POLY EDITOR", T_DIM, T_SURF);
        }
        break;
    }
    case GR_SK_FEEL: {
        uint32_t base = (ui.cursor / 16u) * 16u;
        const ul_skiff_trk_t *sk = &ul_ext.sk[ti];
        int32_t th = tall ? 76 : 38;
        int32_t row_gap = 6;
        cv_text_on(8, 3, &AF_S, "FEEL MATRIX 1/64", tc, T_SURF);
        cv_text_r(232, 3, &AF_S, DIR_N_STR[sk->dir % DIR_N], T_ACCENT, T_SURF);

        for (i = 0u; i < 16u; i++) {
            uint32_t si = base + i;
            const step_t *st = &t->step[si];
            int32_t tx = 8 + (int32_t)(i & 7u) * 28;
            int32_t ty = 20 + (int32_t)(i >> 3) * (th + row_gap);
            int32_t n64 = sk_step_nudge64(ti, si, st);
            uint32_t vel = step_vel(st) ? step_vel(st) : 96u;
            uint32_t fl = sk_step_flam(ti, si);
            uint16_t tbg = (si == ui.cursor) ? T_RAISE : T_BG;
            int32_t v_max = th - (tall ? 26 : 14);
            cv_rrect(tx, ty, 24, th, 3, tbg, T_SURF);
            if (si == ui.cursor) cv_frame(tx, ty, 24, th, tc);
            if (tall) {
                fmt_int(b, (int32_t)(i + 1u));
                cv_text_on(tx + 2, ty + 1, &AF_S, b, (si == ui.cursor) ? T_TEXT : T_MID, tbg);
            }
            if (st->time == ST_NOTE) {
                int32_t vh = clamp((int32_t)vel * v_max / 127, 3, v_max);
                cv_rect(tx + 4, ty + th - 10 - vh, 16, vh, (st->flags & SF_ACCENT) ? T_ACCENT : tc);
            }
            cv_rect(tx + 2, ty + th - 5, 20, 1, T_LINE);
            cv_rect(tx + 11 + n64 * 9 / 32, ty + th - 7, 3, 4, n64 ? T_ACCENT : T_TEXT);
            if (fl) cv_rect(tx + 18, ty + 3, 4, 4, T_ACCENT);
        }
        if (tall) {
            uint32_t st_i = ui.cursor % NSTEP;
            const step_t *cs = &t->step[st_i];
            int32_t n64 = sk_step_nudge64(ti, st_i, cs);
            int32_t iy = 186;
            cv_rrect(8, iy, 224, 32, 4, T_BG, T_SURF);
            cv_frame(8, iy, 224, 32, T_LINE);
            str_cpy(b, "NUDGE:", sizeof b); duell_fmt_signed(b + 6, n64);
            cv_text_on(14, iy + 3, &AF_S, b, n64 ? T_ACCENT : T_TEXT, T_BG);
            str_cpy(b, "VEL:", sizeof b); fmt_int(b + 4, (int32_t)(step_vel(cs) ? step_vel(cs) : 96u));
            cv_text_in(98, iy + 3, 66, &AF_S, b, T_TEXT, T_BG);
            cv_text_r(226, iy + 3, &AF_S, sk_step_flam(ti, st_i) ? "FLAM" : "FLAT",
                      sk_step_flam(ti, st_i) ? T_ACCENT : T_DIM, T_BG);
            cv_text_on(14, iy + 17, &AF_S, "1/64 MICROTIMING + ACCENT", T_MID, T_BG);
            cv_text_on(8, h - 17, &AF_S, "K1:NUDGE K2:VEL K3:FLAM K4:DIR", T_DIM, T_SURF);
        }
        break;
    }
    case GR_SK_TAKE: {
        uint32_t bars = sk_free_bars ? sk_free_bars : 1u;
        uint32_t bpm = sk_free_bpm ? sk_free_bpm : 120u;
        uint32_t total_samp = (bars * 4u * 60u * 44100u) / bpm;
        int32_t roll_y = 20, roll_h = tall ? 118 : (h - 56);
        int32_t gx0 = 12, gw = 216, gy0 = roll_y + 6, gh = roll_h - 12;
        uint32_t beats = bars * 4u, k;

        cv_text_on(8, 3, &AF_S, "FREE TAKE RECORDER", tc, T_SURF);
        str_cpy(b, "EV:", sizeof b); fmt_int(b + 3, sk_take_cnt);
        cv_text_r(232, 3, &AF_S, b, sk_take_cnt ? T_ACCENT : T_DIM, T_SURF);

        /* Captured Note Piano-Roll Timeline + BPM Quantize Grid */
        cv_rrect(8, roll_y, 224, roll_h, 4, T_BG, T_SURF);
        cv_frame(8, roll_y, 224, roll_h, T_LINE);
        if (total_samp < 4410u) total_samp = 4410u;
        for (k = 1u; k < beats && k < 64u; k++) {
            int32_t bx = gx0 + (int32_t)(k * (uint32_t)gw / beats);
            cv_rect(bx, gy0, 1, gh, (k & 3u) == 0u ? T_LINE : T_GRID);
        }
        if (sk_free_off_samp != 0) {
            int32_t ox = gx0 + clamp((int32_t)((int64_t)sk_free_off_samp * gw / (int32_t)total_samp), 0, gw - 2);
            cv_rect(ox, gy0, 2, gh, T_ACCENT);
        }

        if (sk_take_cnt > 0u) {
            uint32_t t0 = sk_take_buf[sk_take_head % SK_TAKE_EV].samp;
            uint8_t min_n = 127u, max_n = 0u;
            for (k = 0u; k < sk_take_cnt; k++) {
                const sk_take_ev_t *ev = &sk_take_buf[(sk_take_head + k) % SK_TAKE_EV];
                if (ev->on) {
                    if (ev->note < min_n) min_n = ev->note;
                    if (ev->note > max_n) max_n = ev->note;
                }
            }
            if (max_n <= min_n) { min_n = min_n > 6u ? min_n - 6u : 0u; max_n = min_n + 12u; }
            for (k = 0u; k < sk_take_cnt; k++) {
                const sk_take_ev_t *ev = &sk_take_buf[(sk_take_head + k) % SK_TAKE_EV];
                uint32_t end_s = ev->samp + total_samp / (bars * 16u);
                uint32_t j;
                int32_t nx0, nx1, ny;
                if (!ev->on) continue;
                for (j = k + 1u; j < sk_take_cnt; j++) {
                    const sk_take_ev_t *ev2 = &sk_take_buf[(sk_take_head + j) % SK_TAKE_EV];
                    if (!ev2->on && ev2->note == ev->note && ev2->trk == ev->trk) {
                        end_s = ev2->samp;
                        break;
                    }
                }
                nx0 = gx0 + clamp((int32_t)((uint64_t)(ev->samp - t0) * (uint32_t)gw / total_samp), 0, gw - 4);
                nx1 = gx0 + clamp((int32_t)((uint64_t)(end_s - t0) * (uint32_t)gw / total_samp), 0, gw);
                if (nx1 - nx0 < 5) nx1 = clamp(nx0 + 5, 0, gx0 + gw);
                ny = gy0 + gh - 6 - ((int32_t)(ev->note - min_n) * (gh - 10) / (int32_t)(max_n - min_n));
                cv_rrect(nx0, clamp(ny, gy0 + 1, gy0 + gh - 6), nx1 - nx0, 5, 1,
                         ev->trk == ti ? T_ACCENT : T_TRK(ev->trk), T_BG);
            }
        } else {
            cv_text_in(8, roll_y + roll_h / 2 - 7, 224, &AF_S, "PLAY KEYS STOPPED TO CAPTURE", T_MID, T_BG);
        }

        if (tall) {
            int32_t my = roll_y + roll_h + 4;
            cv_rrect(8, my, 224, 38, 4, T_BG, T_SURF);
            cv_frame(8, my, 224, 38, T_LINE);
            str_cpy(b, "BPM:", sizeof b); fmt_int(b + 4, (int32_t)bpm);
            cv_text_on(14, my + 3, &AF_S, b, tc, T_BG);
            str_cpy(b, "BARS:", sizeof b); fmt_int(b + 5, (int32_t)bars);
            cv_text_in(84, my + 3, 72, &AF_S, b, T_TEXT, T_BG);
            str_cpy(b, "OFF:", sizeof b); fmt_int(b + 4, sk_free_off_samp / 44);
            str_cpy(b + str_len(b), "ms", sizeof b - str_len(b));
            cv_text_r(226, my + 3, &AF_S, b, sk_free_off_samp ? T_ACCENT : T_MID, T_BG);

            /* 16-step quantize preview ruler */
            for (k = 0u; k < 16u; k++) {
                int32_t qx = 14 + (int32_t)k * 13;
                cv_rect(qx, my + 24, 9, 6, (k & 3u) == 0u ? tc : T_RAISE);
            }

            /* Clear Commit Status Pill */
            {
                uint16_t pbg = sk_take_cnt ? T_ACCENT : T_RAISE;
                uint16_t pfg = sk_take_cnt ? T_INK : T_TEXT;
                cv_rrect(8, my + 42, 224, 28, 4, pbg, T_SURF);
                cv_text_in(8, my + 42 + CAP_IN(S, 28), 224, &AF_S,
                           sk_take_cnt ? "TURN K4> OR [OCT+] TO COMMIT" : "WAITING FOR STOPPED INPUT",
                           pfg, pbg);
            }
            str_cpy(b, "TARGET: T", sizeof b); b[9] = (char)('1' + ti); b[10] = 0;
            cv_text_on(8, h - 17, &AF_S, b, T_MID, T_SURF);
            cv_text_r(232, h - 17, &AF_S, "1/16 QUANT", T_DIM, T_SURF);
        } else {
            str_cpy(b, "BPM ", sizeof b); fmt_int(b + 4, (int32_t)bpm);
            cv_text_on(8, h - 32, &AF_S, b, tc, T_SURF);
            cv_text_r(232, h - 32, &AF_S, sk_take_cnt ? "[OCT+] COMMIT" : "STOPPED REC",
                      sk_take_cnt ? T_ACCENT : T_MID, T_SURF);
            cv_text_on(8, h - 16, &AF_S, "K1:BPM K2:OFF K3:BARS K4:GO", T_DIM, T_SURF);
        }
        break;
    }
    case GR_SK_LANE: {
        uint32_t ln = sk_ui_lane & 7u;
        const ul_skiff_trk_t *sk = &ul_ext.sk[ti];
        int32_t lh = tall ? 148 : (h - 38);
        cv_text_on(8, 3, &AF_S, "DRUM LANE MIX", tc, T_SURF);
        cv_text_r(232, 3, &AF_S, LN_NAME[ln], T_ACCENT, T_SURF);
        for (i = 0u; i < 8u; i++) {
            int32_t bx = 8 + (int32_t)i * 28;
            int32_t pan = sk->dlane_pan[i];
            int32_t tu = sk->dlane_tune[i];
            int32_t dec = sk->dlane_decay[i];
            int32_t bar_h = lh - (tall ? 54 : 30);
            int32_t bh = clamp((dec + 64) * bar_h / 127, 4, bar_h);
            uint16_t lbg = (i == ln) ? T_RAISE : T_BG;
            cv_rrect(bx, 20, 24, lh, 3, lbg, T_SURF);
            if (i == ln) cv_frame(bx, 20, 24, lh, T_ACCENT);
            cv_text_in(bx, 22, 24, &AF_S, LN_NAME[i], (i == ln) ? T_ACCENT : T_TEXT, lbg);
            cv_rrect(bx + 6, 38 + bar_h - bh, 12, bh, 2, (i == ln) ? T_ACCENT : tc, lbg);
            if (tall) {
                /* Tune & Pan ticks */
                cv_rect(bx + 3, 20 + lh - 22, 18, 1, T_LINE);
                cv_rect(bx + 11 + tu * 7 / 24, 20 + lh - 24, 3, 4, tu ? T_THEME : T_MID);
                cv_rect(bx + 3, 20 + lh - 10, 18, 1, T_LINE);
                cv_rect(bx + 11 + pan * 7 / 64, 20 + lh - 12, 3, 4, pan ? T_ACCENT : T_TEXT);
            } else {
                cv_rect(bx + 10 + pan * 8 / 64, 20 + lh - 8, 3, 4, T_TEXT);
            }
        }
        if (tall) {
            int32_t iy = 172;
            int32_t pan = sk->dlane_pan[ln];
            cv_rrect(8, iy, 224, 46, 4, T_BG, T_SURF);
            cv_frame(8, iy, 224, 46, T_LINE);
            str_cpy(b, "LANE:", sizeof b); str_cpy(b + 5, LN_NAME[ln], sizeof b - 5);
            cv_text_on(14, iy + 4, &AF_S, b, T_ACCENT, T_BG);
            if (!pan) str_cpy(b, "PAN:C", sizeof b);
            else { str_cpy(b, "PAN:", sizeof b); b[4] = pan < 0 ? 'L' : 'R'; fmt_int(b + 5, pan < 0 ? -pan : pan); }
            cv_text_r(226, iy + 4, &AF_S, b, T_TEXT, T_BG);

            str_cpy(b, "TUNE:", sizeof b); duell_fmt_signed(b + 5, sk->dlane_tune[ln]);
            str_cpy(b + str_len(b), "st", sizeof b - str_len(b));
            cv_text_on(14, iy + 24, &AF_S, b, T_TEXT, T_BG);
            str_cpy(b, "DEC:", sizeof b); duell_fmt_signed(b + 4, sk->dlane_decay[ln]);
            cv_text_r(226, iy + 24, &AF_S, b, T_MID, T_BG);
            cv_text_on(8, h - 17, &AF_S, "K1:LANE K2:PAN K3:TUNE K4:DEC", T_DIM, T_SURF);
        }
        break;
    }
    case GR_SK_ENV2: {
        const ul_skiff_trk_t *sk = &ul_ext.sk[ti];
        int32_t bot = tall ? 168 : (h - 14);
        int32_t top = 26;
        int32_t a = 8 + sk->eg2_atk * 46 / 127, d = 8 + sk->eg2_dec * 46 / 127;
        int32_t r = 8 + sk->eg2_rel * 54 / 127, sy = bot - sk->eg2_sus * (bot - top - 4) / 127;
        int32_t x0 = 14, x1 = x0 + a, x2 = x1 + d, x3 = 226 - r;
        if (x2 > x3) x2 = x3;
        cv_text_on(8, 3, &AF_S, "ENV 2 -> MOD MATRIX", tc, T_SURF);
        cv_rrect(8, 20, 224, bot - 14, 4, T_BG, T_SURF);
        cv_frame(8, 20, 224, bot - 14, T_LINE);
        cv_rect(14, bot, 212, 1, T_LINE);
        cv_line_t(x0, bot, x1, top, tc, 2);
        cv_line_t(x1, top, x2, sy, tc, 2);
        cv_line_t(x2, sy, x3, sy, tc, 2);
        cv_line_t(x3, sy, 226, bot, tc, 2);
        if (tall) {
            int32_t iy = bot + 12;
            cv_rrect(8, iy, 224, 38, 4, T_BG, T_SURF);
            str_cpy(b, "A:", sizeof b); fmt_int(b + 2, sk->eg2_atk);
            cv_text_on(14, iy + 11, &AF_S, b, T_TEXT, T_BG);
            str_cpy(b, "D:", sizeof b); fmt_int(b + 2, sk->eg2_dec);
            cv_text_on(70, iy + 11, &AF_S, b, T_TEXT, T_BG);
            str_cpy(b, "S:", sizeof b); fmt_int(b + 2, sk->eg2_sus);
            cv_text_on(126, iy + 11, &AF_S, b, T_TEXT, T_BG);
            str_cpy(b, "R:", sizeof b); fmt_int(b + 2, sk->eg2_rel);
            cv_text_r(226, iy + 11, &AF_S, b, T_TEXT, T_BG);
            cv_text_on(8, h - 17, &AF_S, "POLYPHONIC MOD ENVELOPE", T_DIM, T_SURF);
        }
        break;
    }
    case GR_SK_STRUM: {
        const ul_skiff_trk_t *sk = &ul_ext.sk[ti];
        int32_t box_h = tall ? 116 : (h - 32);
        cv_text_on(8, 3, &AF_S, "CHORD STRUM / THROW", tc, T_SURF);
        if (!sk->strum) str_cpy(b, "OFF", sizeof b);
        else { fmt_int(b, sk->strum); str_cpy(b + str_len(b), "ms", sizeof b - str_len(b)); }
        cv_text_r(232, 3, &AF_S, b, sk->strum ? T_ACCENT : T_DIM, T_SURF);

        cv_rrect(8, 20, 224, box_h, 4, T_BG, T_SURF);
        cv_frame(8, 20, 224, box_h, T_LINE);
        for (i = 0u; i < 4u; i++) {
            int32_t ord = (sk->strum_dir == STRUM_UP) ? (int32_t)(3u - i)
                        : (sk->strum_dir == STRUM_ALT && (i & 1u)) ? (int32_t)(3u - i) : (int32_t)i;
            int32_t x = 18 + (int32_t)i * (8 + (int32_t)sk->strum * 3 / 10);
            int32_t y = 20 + box_h - 22 - ord * (tall ? 22 : 13);
            if (x > 192) x = 192;
            cv_rrect(x, y, 30, 12, 2, i == 0u ? T_ACCENT : tc, T_BG);
            if (i > 0u) cv_line(18 + (int32_t)(i - 1u) * 8 + 15, y + 6, x, y + 6, T_MID);
        }
        if (tall) {
            int32_t iy = 140;
            cv_rrect(8, iy, 224, 78, 4, T_BG, T_SURF);
            cv_frame(8, iy, 224, 78, T_LINE);
            str_cpy(b, "ORDER: ", sizeof b);
            str_cpy(b + 7, STRUM_N_STR[sk->strum_dir % STRUM_N], sizeof b - 7);
            cv_text_on(14, iy + 5, &AF_S, b, T_TEXT, T_BG);
            cv_text_r(226, iy + 5, &AF_S, ul_ext.sk_rec_feel ? "REC FEEL" : "QUANT REC",
                      ul_ext.sk_rec_feel ? T_ACCENT : T_MID, T_BG);
            str_cpy(b, "THROW RET: ", sizeof b);
            str_cpy(b + 11, THR_N_STR[sk->thr_ret % THR_N], sizeof b - 11);
            cv_text_on(14, iy + 25, &AF_S, b, T_THEME, T_BG);
            /* Live throw offsets */
            for (i = 0u; i < 4u; i++) {
                int32_t tx = 18 + (int32_t)i * 52;
                int32_t off_v = clamp(sk_thr_off[ti][i], -12, 12);
                cv_rrect(tx, iy + 48, 42, 20, 2, T_RAISE, T_BG);
                cv_text_in(tx, iy + 50, 42, &AF_S, off_v ? "THRW" : "--", off_v ? T_ACCENT : T_TEXT, T_RAISE);
            }
            cv_text_on(8, h - 17, &AF_S, "K1:MS K2:ORD K3:FEEL K4:THROW", T_DIM, T_SURF);
        }
        break;
    }
    case GR_SK_FOL: {
        const ul_skiff_trk_t *sk = &ul_ext.sk[ti];
        int32_t box_h = tall ? 88 : (h - 32);
        cv_text_on(8, 3, &AF_S, "CHORD FOLLOW", tc, T_SURF);
        cv_text_r(232, 3, &AF_S, FOL_N_STR[sk->fol_map % FOL_N], T_ACCENT, T_SURF);

        cv_rrect(8, 20, 224, box_h, 4, T_BG, T_SURF);
        cv_frame(8, 20, 224, box_h, T_LINE);
        for (i = 0u; i < NTRK; i++) {
            int32_t rx = 14 + (int32_t)i * 54;
            int is_src = (sk->fol_src == i + 1u);
            int is_dst = (i == ti);
            uint16_t rbg = is_src ? T_ACCENT : (is_dst ? T_TRK(i) : T_RAISE);
            uint16_t rfg = (is_src || is_dst) ? T_INK : T_TEXT;
            char tb[4] = {'T', (char)('1' + i), 0, 0};
            cv_rrect(rx, 20 + (box_h - 42) / 2, 46, 42, 4, rbg, T_BG);
            cv_text_in(rx, 20 + (box_h - 42) / 2 + CAP_IN(M, 42), 46, &AF_M, tb, rfg, rbg);
        }
        if (tall) {
            int32_t iy = 112;
            uint16_t mask = (sk->fol_src && sk->fol_src <= NTRK) ? sk_fol[sk->fol_src - 1u].pc_mask : 0u;
            cv_rrect(8, iy, 224, 106, 4, T_BG, T_SURF);
            cv_frame(8, iy, 224, 106, T_LINE);
            str_cpy(b, "SRC: ", sizeof b);
            if (!sk->fol_src) str_cpy(b + 5, "OFF", sizeof b - 5);
            else { b[5] = 'T'; b[6] = (char)('0' + sk->fol_src); b[7] = 0; }
            cv_text_on(14, iy + 4, &AF_S, b, sk->fol_src ? T_ACCENT : T_DIM, T_BG);
            str_cpy(b, "SHIFT:", sizeof b); duell_fmt_signed(b + 6, sk->fol_root);
            cv_text_r(226, iy + 4, &AF_S, b, sk->fol_root ? T_TEXT : T_MID, T_BG);
            /* 12-semitone chord tone pitch-class strip */
            for (i = 0u; i < 12u; i++) {
                int32_t kx = 14 + (int32_t)i * 18;
                int hit = ((mask >> i) & 1u) != 0u;
                uint16_t kbg = hit ? T_ACCENT : T_RAISE;
                uint16_t kfg = hit ? T_INK : T_TEXT;
                cv_rrect(kx, iy + 28, 16, 44, 2, kbg, T_BG);
                cv_text_in(kx, iy + 42, 16, &AF_S, N_NOTE[i], kfg, kbg);
            }
            cv_text_on(14, iy + 82, &AF_S, mask ? "LIVE CHORD DETECTED" : "PLAY CHORD ON SRC TRACK",
                       mask ? T_TEXT : T_DIM, T_BG);
            cv_text_on(8, h - 17, &AF_S, "K1:SRC K2:MODE K3:SHIFT", T_DIM, T_SURF);
        }
        break;
    }
    case GR_SK_SONG: {
        uint32_t r = ui.song_row < CHAIN_ROWS ? ui.song_row : 0u;
        int32_t row_h = tall ? 40 : 19;
        int32_t step_y = tall ? 46 : 22;
        cv_text_on(8, 3, &AF_S, "SONG SECTION PRESETS", tc, T_SURF);
        str_cpy(b, "ROW:", sizeof b); fmt_int(b + 4, (int32_t)r + 1);
        cv_text_r(232, 3, &AF_S, b, T_ACCENT, T_SURF);
        for (i = 0u; i < NTRK; i++) {
            const sk_song_snd_t *ss = &sk_song_snd[r][i];
            int32_t y = 22 + (int32_t)i * step_y;
            uint16_t rbg = (i == ui.song_trk % NTRK) ? T_RAISE : T_BG;
            char line[24];
            line[0] = 'T'; line[1] = (char)('1' + i); line[2] = ' '; line[3] = 0;
            str_cpy(line + 3, ss->on ? ENGINES[ss->engine % NENGINES]->name : "KEEP", 12);
            cv_rrect(8, y, 224, row_h, 3, rbg, T_SURF);
            cv_rect(10, y + 3, 4, row_h - 6, T_TRK(i));
            cv_text_on(18, y + (tall ? 5 : 2), &AF_S, line, ss->on ? T_TEXT : T_MID, rbg);
            if (ss->on) {
                str_cpy(b, "P:", sizeof b); fmt_int(b + 2, (int32_t)ss->preset + 1);
            } else {
                str_cpy(b, "--", sizeof b);
            }
            cv_text_r(224, y + (tall ? 5 : 2), &AF_S, b, ss->on ? T_ACCENT : T_MID, rbg);
            if (tall) {
                cv_text_on(18, y + 22, &AF_S, ss->on ? "PROGRAM CHANGE ON" : "FOLLOW LIVE SOUND",
                           T_MID, rbg);
            }
        }
        if (tall) cv_text_on(8, h - 17, &AF_S, "K1:ROW K2:TRK K3:ENG K4:PRST", T_DIM, T_SURF);
        break;
    }
    case GR_SK_OPS: {
        const uint8_t *pt = fm6_patch[ti];
        uint32_t sel = sk_ui_fm_op % 6u;
        int32_t ch = tall ? 148 : (h - 30);
        cv_text_on(8, 3, &AF_S, "FM6 ALL OPERATORS", tc, T_SURF);
        str_cpy(b, "OP", sizeof b); fmt_int(b + 2, (int32_t)sel + 1);
        cv_text_r(232, 3, &AF_S, b, T_ACCENT, T_SURF);
        for (i = 0u; i < 6u; i++) {
            const uint8_t *op = pt + (5u - i) * FP_OP;
            int32_t bx = 10 + (int32_t)i * 37;
            int32_t max_b = ch - 28;
            int32_t lvl = clamp((int32_t)op[FP_OL] * max_b / 99, 2, max_b);
            uint16_t obg = (i == sel) ? T_RAISE : T_BG;
            char onm[3] = {(char)('1' + i), 0, 0};
            cv_rrect(bx, 22, 32, ch, 3, obg, T_SURF);
            if (i == sel) cv_frame(bx, 22, 32, ch, T_ACCENT);
            cv_rect(bx + 7, 22 + ch - 18 - lvl, 18, lvl, (i == sel) ? T_ACCENT : tc);
            cv_text_in(bx, 22 + ch - 15, 32, &AF_S, onm, (i == sel) ? T_TEXT : T_MID, obg);
        }
        if (tall) {
            const uint8_t *op = pt + (5u - sel) * FP_OP;
            int32_t iy = 176;
            cv_rrect(8, iy, 224, 38, 4, T_BG, T_SURF);
            str_cpy(b, "LVL:", sizeof b); fmt_int(b + 4, op[FP_OL]);
            cv_text_on(14, iy + 11, &AF_S, b, T_ACCENT, T_BG);
            str_cpy(b, "CRS:", sizeof b); fmt_int(b + 4, op[FP_FC]);
            cv_text_in(82, iy + 11, 72, &AF_S, b, T_TEXT, T_BG);
            str_cpy(b, "DET:", sizeof b); duell_fmt_signed(b + 4, (int32_t)op[FP_DET] - 7);
            cv_text_r(226, iy + 11, &AF_S, b, T_MID, T_BG);
            cv_text_on(8, h - 17, &AF_S, "K1:OP K2:LVL K3:CRS K4:DET", T_DIM, T_SURF);
        }
        break;
    }
    default:
        break;
    }
}

#endif /* UNLEASHED_SKIFF_UI_C */
