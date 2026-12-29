/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 * Skiff Suite (v0.16) runtime: CHORD FOLLOW, CHORD STRUM, DIR, per-note ties, NUDGE64, FREE TAKE & SONG SND. */
#ifndef UNLEASHED_SKIFF_RUNTIME_C
#define UNLEASHED_SKIFF_RUNTIME_C

/* ----------------------------------------------------- CHORD FOLLOW --- */
static void sk_fol_step(track_t *t, const uint8_t *nn, uint32_t m)
{
    uint32_t ti = trk_index(t), i;
    sk_fol_t *f = &sk_fol[ti];
    uint16_t mask = 0u;
    uint8_t low = 127u;
    if (!m || ENGINES[t->engine]->oneshot)
        return;
    f->n = (uint8_t)(m > 4u ? 4u : m);
    for (i = 0; i < f->n; i++) {
        f->notes[i] = nn[i];
        mask |= (uint16_t)(1u << (nn[i] % 12u));
        if (nn[i] < low) low = nn[i];
    }
    f->root = (uint8_t)(low % 12u);
    f->pc_mask = mask;
    f->gen++;
}

static uint32_t sk_fol_apply(const track_t *t, uint32_t note)
{
    uint32_t ti = trk_index(t);
    const ul_skiff_trk_t *sk = &ul_ext.sk[ti];
    if (!sk->fol_src || sk->fol_src > NTRK || (sk->fol_src - 1u) == ti)
        return note;
    if (ENGINES[t->engine]->oneshot)
        return note;
    {
        const sk_fol_t *f = &sk_fol[sk->fol_src - 1u];
        int32_t x = (int32_t)note + (int32_t)sk->fol_root;
        if (!f->pc_mask || !f->n)
            return (uint32_t)clamp(x, 0, 127);
        if (sk->fol_map == FOL_KEY) {
            int32_t d = (int32_t)f->root - (int32_t)(t->p[P_ROOT] % 12);
            if (d > 6) d -= 12;
            if (d < -6) d += 12;
            return (uint32_t)clamp(x + d, 0, 127);
        }
        if (sk->fol_map == FOL_FIT) {
            int32_t best = x, best_d = 999, i;
            for (i = 0; i < (int32_t)f->n; i++) {
                int32_t base = (int32_t)f->notes[i] % 12;
                int32_t cand = (x / 12) * 12 + base;
                int32_t k;
                for (k = -12; k <= 12; k += 12) {
                    int32_t c = cand + k;
                    int32_t d = c > x ? c - x : x - c;
                    if (c >= 0 && c <= 127 && d < best_d) { best_d = d; best = c; }
                }
            }
            return (uint32_t)clamp(best, 0, 127);
        }
        /* FOL_SCALE: snap x to source chord pitch-class mask */
        {
            int32_t d;
            for (d = 0; d <= 12; d++) {
                if (x - d >= 0 && ((f->pc_mask >> ((x - d) % 12)) & 1u))
                    return (uint32_t)(x - d);
                if (d && x + d <= 127 && ((f->pc_mask >> ((x + d) % 12)) & 1u))
                    return (uint32_t)(x + d);
            }
            return (uint32_t)clamp(x, 0, 127);
        }
    }
}

/* ------------------------------------------------------ CHORD STRUM --- */
static void sk_strum_clear_track(uint32_t ti)
{
    uint32_t i;
    for (i = 0; i < SK_STRUM_Q; i++)
        if (sk_strum_q[i].active && sk_strum_q[i].trk == ti)
            sk_strum_q[i].active = 0u;
}

static void sk_strum_cancel_note(uint32_t ti, uint32_t note)
{
    uint32_t i;
    for (i = 0; i < SK_STRUM_Q; i++)
        if (sk_strum_q[i].active && sk_strum_q[i].trk == ti && sk_strum_q[i].note == note)
            sk_strum_q[i].active = 0u;
}

static void sk_strum_clear_seq_track(uint32_t ti)
{
    uint32_t i;
    for (i = 0; i < SK_STRUM_Q; i++)
        if (sk_strum_q[i].active == 2u && sk_strum_q[i].trk == ti)
            sk_strum_q[i].active = 0u;
}

static void sk_strum_play_chord_ex(track_t *t, uint8_t *notes, uint32_t n, uint32_t vel,
                                   uint32_t ms, uint32_t dir, int is_seq, int apply_fol)
{
    uint32_t ti = trk_index(t), i;
    int up;
    if (!n) return;
    if (apply_fol) {
        for (i = 0; i < n; i++)
            notes[i] = (uint8_t)sk_fol_apply(t, notes[i]);
    }
    if (!ms || n <= 1u || (!is_seq && t->p[P_AMODE])) {
        for (i = 0; i < n; i++) {
            if (is_seq) trk_note_on(t, notes[i], vel);
            else input_on(t, notes[i], vel);
        }
        return;
    }
    if (dir == STRUM_UP) up = 1;
    else if (dir == STRUM_ALT) { up = sk_strum_alt[ti]; sk_strum_alt[ti] ^= 1u; }
    else up = 0;
    {
        uint32_t total_samp = (ms * (uint32_t)FS) / 1000u; /* ms FS-invariant */
        uint32_t idx0 = up ? (n - 1u) : 0u;
        if (is_seq) trk_note_on(t, notes[idx0], vel);
        else input_on(t, notes[idx0], vel);
        for (i = 1; i < n; i++) {
            uint32_t ni = up ? (n - 1u - i) : i;
            uint32_t ds = total_samp * i / (n - 1u);
            uint32_t q;
            if (!ds) {
                if (is_seq) trk_note_on(t, notes[ni], vel);
                else input_on(t, notes[ni], vel);
                continue;
            }
            for (q = 0; q < SK_STRUM_Q; q++)
                if (!sk_strum_q[q].active) {
                    sk_strum_q[q].active = is_seq ? 2u : 1u;
                    sk_strum_q[q].trk = (uint8_t)ti;
                    sk_strum_q[q].note = notes[ni];
                    sk_strum_q[q].vel = (uint8_t)vel;
                    sk_strum_q[q].samp_left = ds;
                    break;
                }
            if (q == SK_STRUM_Q) {
                if (is_seq) trk_note_on(t, notes[ni], vel);
                else input_on(t, notes[ni], vel);
            }
        }
    }
}

static void sk_strum_play_chord(track_t *t, uint8_t *notes, uint32_t n, uint32_t vel)
{
    uint32_t ti = trk_index(t);
    sk_strum_play_chord_ex(t, notes, n, vel, ul_ext.sk[ti].strum, ul_ext.sk[ti].strum_dir, 0, 1);
}

static void sk_strum_tick(uint32_t n)
{
    uint32_t i;
    for (i = 0; i < SK_STRUM_Q; i++) {
        sk_strum_ev_t *ev = &sk_strum_q[i];
        if (!ev->active) continue;
        if (ev->samp_left <= n) {
            uint8_t kind = ev->active;
            ev->active = 0u;
            if (ev->trk < NTRK) {
                if (kind == 2u) trk_note_on(&trk[ev->trk], ev->note, ev->vel);
                else input_on(&trk[ev->trk], ev->note, ev->vel);
            }
        } else {
            ev->samp_left -= n;
        }
    }
}

/* ------------------------------------------- DIR & PER-NOTE OVERLAP TIES --- */
static uint32_t sk_seq_after(uint32_t dir, uint32_t cur, uint8_t *rev, uint32_t len)
{
    if (len <= 1u) return 0u;
    switch (dir) {
    case DIR_REV:
        return cur ? cur - 1u : len - 1u;
    case DIR_PING:
        if (!*rev) {
            if (cur + 1u < len) return cur + 1u;
            *rev = 1u;
            return cur ? cur - 1u : 0u;
        } else {
            if (cur > 0u) return cur - 1u;
            *rev = 0u;
            return cur + 1u < len ? cur + 1u : 0u;
        }
    case DIR_RAND:
        return rng() % len;
    default:
        return (cur + 1u) % len;
    }
}

static uint32_t sk_seq_peek(const track_t *t, uint32_t len)
{
    uint32_t ti = trk_index(t);
    uint8_t r = sk_seq_rev[ti];
    return sk_seq_after(ul_ext.sk[ti].dir, t->seq_idx % len, &r, len);
}

static void sk_seq_keep_only(track_t *t, uint32_t keep)
{
    uint32_t k = trk_index(t), i, n = 0, km = 0, tm = 0;
    for (i = 0; i < t->seq_n; i++) {
        if (!((keep >> i) & 1u)) {
            trk_note_off(t, t->seq_notes[i]);
            continue;
        }
        km |= ((sk_seq_k[k] >> i) & 1u) << n;
        tm |= ((sk_seq_tm[k] >> i) & 1u) << n;
        t->seq_notes[n++] = t->seq_notes[i];
    }
    t->seq_n = (uint8_t)n;
    sk_seq_k[k] = (uint8_t)km;
    sk_seq_tm[k] = (uint8_t)tm;
}

static void sk_seq_gate_end(track_t *t)
{
    uint32_t k = trk_index(t);
    sk_seq_keep_only(t, sk_seq_k[k] | (sk_seq_h2[k] ? sk_seq_tm[k] : 0u));
    if (sk_seq_h2[k] && (sk_seq_tm[k] & ~sk_seq_k[k])) {
        t->seq_off = sk_seq_h2[k];
        sk_seq_h2[k] = 0u;
        return;
    }
    sk_seq_h2[k] = 0u;
    t->seq_hold = t->seq_n ? 2u : 0u;
}

static uint32_t sk_seq_ties_of(track_t *t, uint32_t nx, const step_t *s, uint32_t qseq, int32_t qtrn)
{
    uint32_t ti = trk_index(t);
    uint32_t ties = (chain.running || s->time == ST_TIE) ? 0u : sk_step_ties(ti, nx, s), i, j, x, m = 0u;
    for (i = 0; ties && i < s->n && i < 4u; i++) {
        if (!((ties >> i) & 1u)) continue;
        x = qseq ? (uint32_t)clamp(scale_snap(t, (int32_t)s->note[i] + qtrn), 0, 127) : s->note[i];
        x = sk_fol_apply(t, x);
        for (j = 0; j < t->seq_n; j++)
            if (t->seq_notes[j] == x) m |= 1u << j;
    }
    return m;
}

/* ----------------------------------------------------- FREE TAKE (BPM) --- */
static void sk_take_clear(void)
{
    sk_take_head = sk_take_cnt = 0u;
    sk_take_samp_acc = sk_take_last_samp = 0u;
}

static void sk_take_record_ev(uint32_t ti, uint32_t note, uint32_t vel, uint32_t on)
{
    uint32_t pos;
    if (song.playing) return;
    if (sk_take_cnt && sk_take_samp_acc > sk_take_last_samp + (uint32_t)FS * 12u)
        sk_take_clear(); /* > 12s silence starts a fresh free take */
    pos = (sk_take_head + sk_take_cnt) % SK_TAKE_EV;
    if (sk_take_cnt == SK_TAKE_EV) {
        sk_take_head = (sk_take_head + 1u) % SK_TAKE_EV;
    } else {
        sk_take_cnt++;
    }
    sk_take_buf[pos].samp = sk_take_samp_acc;
    sk_take_buf[pos].trk = (uint8_t)ti;
    sk_take_buf[pos].note = (uint8_t)note;
    sk_take_buf[pos].vel = (uint8_t)vel;
    sk_take_buf[pos].on = (uint8_t)on;
    sk_take_last_samp = sk_take_samp_acc;
}

static void sk_take_analyze(uint32_t *out_bpm, int32_t *out_off_samp, uint32_t *out_bars)
{
    uint32_t i, bpm, best_bpm = 120u, best_score = 0u, first_on = 0u, last_on = 0u, n_on = 0u;
    int32_t best_off = 0;
    for (i = 0; i < sk_take_cnt; i++) {
        const sk_take_ev_t *e = &sk_take_buf[(sk_take_head + i) % SK_TAKE_EV];
        if (e->on) {
            if (!n_on) first_on = e->samp;
            last_on = e->samp;
            n_on++;
        }
    }
    if (n_on < 2u) {
        *out_bpm = sk_free_bpm ? sk_free_bpm : 120u;
        *out_off_samp = (int32_t)first_on;
        *out_bars = 1u;
        return;
    }
    for (bpm = 40u; bpm <= 240u; bpm++) {
        int64_t sx1 = 0, sy1 = 0, sx2 = 0, sy2 = 0, sx4 = 0, sy4 = 0;
        for (i = 0; i < sk_take_cnt; i++) {
            const sk_take_ev_t *e = &sk_take_buf[(sk_take_head + i) % SK_TAKE_EV];
            if (!e->on) continue;
            uint64_t rel = (uint64_t)(e->samp - first_on);
            uint32_t ph1 = (uint32_t)(((rel * (uint64_t)bpm << 20) / ((uint64_t)FS * 60u)) << 12);
            uint32_t ph2 = ph1 << 1, ph4 = ph2 << 1;
            sx1 += sine_i(ph1 + 0x40000000u); sy1 += sine_i(ph1);
            sx2 += sine_i(ph2 + 0x40000000u); sy2 += sine_i(ph2);
            sx4 += sine_i(ph4 + 0x40000000u); sy4 += sine_i(ph4);
        }
        uint64_t m1 = (uint64_t)(sx1 * sx1 + sy1 * sy1) >> 20;
        uint64_t m2 = (uint64_t)(sx2 * sx2 + sy2 * sy2) >> 20;
        uint64_t m4 = (uint64_t)(sx4 * sx4 + sy4 * sy4) >> 20;
        uint32_t sc = (uint32_t)(m1 * 4u + m2 * 2u + m4);
        if (bpm >= 80u && bpm <= 165u)
            sc += sc >> 4; /* gentle human-groove prior to break 60/120/240 octave ties */
        if (sc > best_score) {
            best_score = sc;
            best_bpm = bpm;
        }
    }
    {
        uint32_t bar_s = ((uint32_t)FS * 60u * 4u) / best_bpm;
        uint32_t bars = (last_on - first_on + bar_s - 1u) / bar_s;
        if (!bars) bars = 1u;
        if (bars > NSTEP / 16u) bars = NSTEP / 16u;
        *out_bpm = best_bpm;
        *out_off_samp = best_off + (int32_t)first_on;
        *out_bars = bars;
    }
    sk_free_bpm = (uint16_t)*out_bpm;
    sk_free_off_samp = *out_off_samp;
    sk_free_bars = (uint8_t)*out_bars;
}

static uint32_t sk_take_commit(uint32_t ti, uint32_t bpm, int32_t off_samp, uint32_t bars, int keep_feel)
{
    track_t *t = &trk[ti % NTRK];
    uint32_t len = clamp((int32_t)(bars * 16u), 1, (int32_t)NSTEP);
    uint32_t step_samp = (44100u * 60u) / (clamp((int32_t)bpm, 40, 240) * 4u);
    uint32_t i, j, written = 0u;
    for (i = 0; i < NSTEP; i++) {
        memset(&t->step[i], 0, sizeof(step_t));
        t->step[i].time = ST_REST;
        sk_step_clear_ext(ti, i);
    }
    t->p[P_SLEN] = (int16_t)len;
    t->p[P_SDIV] = 2; /* 1/16 */
    for (i = 0; i < sk_take_cnt; i++) {
        const sk_take_ev_t *on_e = &sk_take_buf[(sk_take_head + i) % SK_TAKE_EV];
        if (!on_e->on || on_e->trk != (uint8_t)ti) continue;
        int32_t rel = (int32_t)on_e->samp - off_samp;
        if (rel < -(int32_t)(step_samp / 2u)) continue;
        int32_t st_raw = (rel + (int32_t)(step_samp / 2u)) / (int32_t)step_samp;
        if (st_raw < 0 || (uint32_t)st_raw >= len) continue;
        uint32_t st = (uint32_t)st_raw;
        step_t *s = &t->step[st];
        if (drum_track(t)) {
            uint32_t ln = (uint32_t)(on_e->note % NLANE);
            s->hit |= (uint8_t)(1u << ln);
            if (on_e->vel > 110u) s->acc |= (uint8_t)(1u << ln);
            s->time = ST_NOTE;
            step_set_vel(s, on_e->vel);
            if (keep_feel && step_samp > 0u) {
                int32_t err = rel - (int32_t)(st * step_samp);
                sk_step_set_nudge64(ti, st, s, err * 64 / (int32_t)step_samp);
            }
            written++;
            continue;
        }
        {
            uint32_t dk, dup = 0u;
            for (dk = 0u; dk < s->n && dk < 4u; dk++)
                if (s->note[dk] == on_e->note) { dup = 1u; break; }
            if (dup) continue;
        }
        if (s->n < 4u) {
            uint32_t slot = s->n;
            s->note[s->n++] = on_e->note;
            s->time = ST_NOTE;
            step_set_vel(s, on_e->vel);
            if (on_e->vel > 110u) s->flags |= SF_ACCENT;
            if (keep_feel && step_samp > 0u) {
                int32_t err = rel - (int32_t)(st * step_samp);
                int32_t n64 = err * 64 / (int32_t)step_samp;
                sk_step_set_nudge64(ti, st, s, n64);
            }
            written++;
            /* Check matching note-off to synthesize per-note overlapping ties! */
            uint32_t end_samp = on_e->samp + step_samp;
            for (j = i + 1u; j < sk_take_cnt; j++) {
                const sk_take_ev_t *off_e = &sk_take_buf[(sk_take_head + j) % SK_TAKE_EV];
                if (!off_e->on && off_e->note == on_e->note) {
                    end_samp = off_e->samp;
                    break;
                }
            }
            int32_t dur_steps = (int32_t)(end_samp - on_e->samp + step_samp / 2u) / (int32_t)step_samp;
            if (dur_steps > 1) {
                uint32_t sp;
                for (sp = 1u; sp < (uint32_t)dur_steps && st + sp < len; sp++) {
                    step_t *ts = &t->step[st + sp];
                    if (ts->time == ST_REST && !ts->n && !ts->hit) {
                        ts->time = ST_TIE;
                    } else if (ts->time == ST_NOTE && ts->n < 4u) {
                        uint32_t k, found = 0u;
                        for (k = 0; k < ts->n; k++)
                            if (ts->note[k] == on_e->note) { sk_step[ti][st + sp] |= (uint16_t)(1u << k); found = 1u; break; }
                        if (!found) {
                            ts->note[ts->n] = on_e->note;
                            sk_step[ti][st + sp] |= (uint16_t)(1u << ts->n);
                            ts->n++;
                        }
                    }
                }
            }
            (void)slot;
        }
    }
    t->seq_active = written ? 1u : 0u;
    song.g[G_BPM] = (int16_t)clamp((int32_t)bpm, 40, 240);
    return written;
}

#endif
