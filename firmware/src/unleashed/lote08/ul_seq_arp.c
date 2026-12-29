/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 * Lote B (v0.26): Modern Arpeggiator Modes (POLY, EUCLID, MARKOV, BROKEN, HOLLOW),
 * Live Ratchet/Octave/Mutate Engine & Multi-Copy 1024-Step ARP -> SEQ Capture. */
#ifndef UNLEASHED_UL_SEQ_ARP_C
#define UNLEASHED_UL_SEQ_ARP_C

static int ul_arp_euclid_hit(uint32_t step, uint32_t k, uint32_t n)
{
    if (!n || !k) return 0;
    if (k >= n) return 1;
    return ((step % n) * k) % n < k;
}

static __attribute__((noinline)) uint32_t ul_arp_pick(track_t *t, uint32_t m, const uint32_t *list, uint32_t len)
{
    uint32_t ti = trk_index(t) % NTRK;
    ul_arp_rt_t *rt = &ul_arp_rt[ti];
    const ul_arp_cfg_t *ac = &ul_arp_cfg[ti];
    uint32_t i = t->arp_idx;
    rt->skip_step = 0u;
    if (!len) return 0u;

    /* Single unified Euclidean gate mask across any Arp mode (uses euclid_n & euclid_rot) */
    if (ac->euclid_k > 0u && m != AM_EUCLID) {
        uint32_t e_n = ul_arp_v536[ti].euclid_n ? (uint32_t)ul_arp_v536[ti].euclid_n : 16u;
        uint32_t e_r = (uint32_t)ul_arp_v536[ti].euclid_rot % e_n;
        if (!ul_arp_euclid_hit((i + e_n - e_r) % e_n, ac->euclid_k, e_n)) {
            rt->skip_step = 1u;
            return i % len;
        }
    }

    switch (m) {
    case AM_POLY: {
        /* 5-step polyrhythmic octave/contour multiplier decoupled from held length */
        static const uint32_t POLY_STEP[5] = {0u, 1u, 3u, 1u, 2u};
        return (i + POLY_STEP[i % 5u]) % len;
    }
    case AM_EUCLID: {
        uint32_t k = ac->euclid_k ? (uint32_t)ac->euclid_k : 5u;
        uint32_t n = ac->euclid_k ? 16u : 8u;
        if (!ul_arp_euclid_hit(i, k, n)) {
            rt->skip_step = 1u;
            return 0u;
        }
        /* Advance pitch only on active Euclidean pulses */
        uint32_t p_idx = (i * k) / n;
        return p_idx % len;
    }
    case AM_MARKOV: {
        uint32_t cur = rt->markov_st % len;
        uint32_t r = rng() % 100u;
        if (len > 1u) {
            if (r < 45u)      cur = (cur + 1u) % len;
            else if (r < 70u) cur = (cur + len - 1u) % len;
            else if (r < 85u) cur = (cur + 2u) % len;
            else if (r < 95u) cur = len - 1u;
            else              cur = 0u;
        }
        rt->markov_st = (uint8_t)cur;
        return cur;
    }
    case AM_BROKEN: {
        /* Broken chord contour: skips thirds/fifths before filling inner voices */
        static const uint8_t BROKEN[8] = {0u, 2u, 1u, 3u, 2u, 4u, 3u, 1u};
        return (uint32_t)BROKEN[i & 7u] % len;
    }
    case AM_HOLLOW: {
        /* Hollow outer-voice emphasis: skips central interval on >= 3 notes */
        if (len <= 2u) return i % len;
        uint32_t phase = i & 5u;
        if ((i & 3u) == 0u) return 0u;
        if ((i & 3u) == 1u) return len - 1u;
        if ((i & 3u) == 2u) return (phase >= 3u) ? (len - 2u) : 0u;
        return len - 1u;
    }
    case AM_STRUM: {
        /* Launchkey MK4 v2.0 Strum: Mod Wheel CC#1 / Aftertouch sweeps chord strings, or smooth harp cycle */
        uint32_t ctrl = t->mw > t->at ? (uint32_t)t->mw : (uint32_t)t->at;
        uint32_t idx;
        if (ctrl > 0u) {
            idx = (ctrl * len) >> 7;
            if (idx >= len) idx = len - 1u;
        } else {
            uint32_t cyc = len > 1u ? 2u * len - 2u : 1u;
            uint32_t k = i % cyc;
            idx = (k < len) ? k : (cyc - k);
        }
        rt->strum_pos = (uint8_t)idx;
        return idx;
    }
    case AM_LSYS: {
        /* v5.24 L-System rewriting motif (A->AB, B->A Fibonacci word -> self-similar golden-ratio contour) */
        static const uint8_t FIB[34] = {
            0,1,0,0,1,0,1,0,0,1,0,0,1,0,1,0,0,1,0,1,0,0,1,0,0,1,0,1,0,0,1,0,0,1
        };
        uint32_t cur = rt->markov_st % len;
        uint32_t sym = FIB[i % 34u];
        cur = sym ? ((cur + 2u) % len) : ((cur + 1u) % len);
        rt->markov_st = (uint8_t)cur;
        return cur;
    }
    case AM_CA1D: {
        /* v5.24 1D Elementary Cellular Automaton (Rule 110 / Rule 30 glide step sequencer) */
        static uint16_t s_ca[NTRK];
        if (s_ca[ti] == 0u) s_ca[ti] = (uint16_t)(0x0249u ^ (ti * 0x131u));
        if ((i & 7u) == 0u) {
            uint16_t cur = s_ca[ti], nxt = 0u;
            uint32_t rule = (ac->mutate > 50u) ? 30u : ((ac->roam > 50u) ? 90u : 110u);
            for (uint32_t b = 0u; b < 16u; b++) {
                uint32_t pat = (((cur >> ((b + 15u) & 15u)) & 1u) << 2)
                             | (((cur >> b) & 1u) << 1)
                             | ((cur >> ((b + 1u) & 15u)) & 1u);
                if ((rule >> pat) & 1u) nxt |= (uint16_t)(1u << b);
            }
            s_ca[ti] = nxt ? nxt : 0x0555u;
        }
        uint32_t bit = i & 15u;
        if (!((s_ca[ti] >> bit) & 1u)) {
            rt->skip_step = 1u;
            return 0u;
        }
        return (bit + ((s_ca[ti] >> ((bit + 3u) & 15u)) & 3u)) % len;
    }
    case AM_MARKOV2: {
        /* v5.24 2nd-order Markov with voice-leading distance cost (prefers stepwise & thirds) */
        static uint8_t s_prev[NTRK];
        uint32_t cur = rt->markov_st % len;
        int32_t vel_dir = (int32_t)cur - (int32_t)(s_prev[ti] % len);
        uint32_t r = rng() % 100u;
        uint32_t best = cur;
        if (len > 1u) {
            if (r < 48u)      best = (cur + (vel_dir >= 0 ? 1u : (len - 1u))) % len; /* momentum */
            else if (r < 76u) best = (cur + (vel_dir >= 0 ? (len - 1u) : 1u)) % len; /* turnaround */
            else if (r < 90u) best = (cur + 2u) % len;
            else              best = (cur + len - 2u) % len;
        }
        s_prev[ti] = (uint8_t)cur;
        rt->markov_st = (uint8_t)best;
        return best;
    }
    case AM_NEUCLID: {
        /* v5.24 Nested Euclidean polyrhythms: E(k,16) AND shifted E(5,12) */
        uint32_t k_a = ac->euclid_k ? (uint32_t)ac->euclid_k : 7u;
        uint32_t h1 = (uint32_t)ul_arp_euclid_hit(i, k_a, 16u);
        uint32_t h2 = (uint32_t)ul_arp_euclid_hit(i + 2u, 5u, 12u);
        if (!h1 && !h2) {
            rt->skip_step = 1u;
            return 0u;
        }
        return ((i * (h1 + 2u * h2)) % len);
    }
    default:
        return i % len;
    }
}

static __attribute__((noinline)) uint32_t ul_arp_strum_vel(const track_t *t)
{
    uint32_t ti = trk_index(t) % NTRK;
    int32_t base = t->m_vel ? (int32_t)t->m_vel : 96;
    int32_t shape = ((int32_t)ul_arp_rt[ti].strum_pos * 4) - 8;
    return (uint32_t)clamp(base + shape, 48, 127);
}

static __attribute__((noinline)) uint8_t ul_arp_process_note(track_t *t, uint8_t note, uint32_t vel, uint32_t period)
{
    uint32_t ti = trk_index(t) % NTRK;
    const ul_arp_cfg_t *ac = &ul_arp_cfg[ti];
    ul_arp_rt_t *rt = &ul_arp_rt[ti];
    int32_t out = (int32_t)note;

    /* Roam (Launchkey MK4 v2.0): controlled octave / inversion wandering */
    if (ac->roam > 0u) {
        if ((rng() % 100u) < ac->roam) {
            int32_t max_o = (ac->roam > 60u) ? 2 : 1;
            int32_t step = (rt->roam_oct > 0) ? (((rng() % 100u) < 60u) ? -1 : 1)
                         : (rt->roam_oct < 0) ? (((rng() % 100u) < 60u) ? 1 : -1)
                         : (((rng() & 1u) == 0u) ? 1 : -1);
            rt->roam_oct = (int8_t)clamp((int32_t)rt->roam_oct + step, -max_o, max_o);
        }
        out = clamp(out + (int32_t)rt->roam_oct * 12, 24, 108);
        if (ac->roam > 45u && (rng() % 100u) < (uint32_t)(ac->roam - 30u)) {
            static const int8_t INV_OFF[4] = {7, -5, 4, -7};
            int32_t inv = (int32_t)INV_OFF[rng() & 3u];
            out = (int32_t)ts_snap_to_scale(t, clamp(out + inv, 24, 108));
        }
    } else {
        rt->roam_oct = 0;
    }

    /* Octave jump probability */
    if (ac->oct_prob && (rng() % 100u) < ac->oct_prob) {
        int32_t dir = ((rng() & 3u) == 0u) ? -12 : 12;
        out = clamp(out + dir, 24, 108);
    }

    /* Mutate (scale-snapped harmonic variation) */
    if (ac->mutate && (rng() % 100u) < ac->mutate) {
        static const int8_t OFF[6] = {2, -2, 4, 7, -5, 5};
        int32_t delta = (int32_t)OFF[rng() % 6u];
        out = (int32_t)ts_snap_to_scale(t, clamp(out + delta, 24, 108));
    }

    /* Micro-ratchet roll (x2 or x3 rapid repeats inside step period) */
    rt->rat_left = 0u;
    if (ac->ratch_prob && period > 256u && (rng() % 100u) < ac->ratch_prob) {
        uint32_t cnt = ((rng() % 100u) < (uint32_t)(ac->ratch_prob / 2u)) ? 3u : 2u;
        rt->rat_left = (uint8_t)(cnt - 1u);
        rt->rat_dur = period / cnt;
        if (rt->rat_dur < 64u) rt->rat_dur = 64u;
        rt->rat_rem = rt->rat_dur;
    }

    /* Push to 16-step live ring buffer for visualizer & ARP -> SEQ capture */
    uint32_t w = rt->hist_w & 15u;
    rt->hist_note[w] = (uint8_t)out;
    rt->hist_vel[w] = (uint8_t)clamp((int32_t)vel, 1, 127);
    rt->hist_rat[w] = (uint8_t)(rt->rat_left + 1u);
    rt->hist_w = (uint8_t)((w + 1u) & 15u);
    if (rt->hist_cnt < 16u) rt->hist_cnt++;

    return (uint8_t)out;
}

typedef struct {
    uint8_t notes[4];
    uint8_t n;
    uint8_t time;   /* ST_NOTE, ST_TIE, ST_REST */
    uint8_t vel;
    uint8_t slide;
    uint8_t ratchet;
} ul_seqarp_step_t;

/* Resolve pattern length (1..NSTEP) and extract step k from TRK SEQ, PATTERNS[], or USR preset. */
static uint32_t ul_arp_pat_len(const track_t *t, const ul_arp_cfg_t *ac)
{
    uint32_t src = ac->pat_src;
    if (src == 0u) {
        uint32_t sl = (uint32_t)clamp(t->p[P_SLEN], 1, NSTEP);
        uint32_t k, any = 0u;
        for (k = 0; k < sl; k++) {
            if (t->step[k].time == ST_NOTE && t->step[k].n > 0u) { any = 1u; break; }
        }
        return any ? sl : 16u;
    }
    return 16u;
}

static void ul_arp_pat_read_step(const track_t *t, const ul_arp_cfg_t *ac, uint32_t idx,
                                 ul_seqarp_step_t *out, char *src_name12)
{
    memset(out, 0, sizeof(*out));
    out->time = ST_REST;
    out->vel = 100u;
    out->ratchet = 1u;
    uint32_t src = ac->pat_src;

    /* 1..NPATTERNS: Factory PATTERNS[] */
    if (src >= 1u && src <= NPATTERNS) {
        uint32_t pi = src - 1u;
        uint32_t k = idx & 15u;
        uint8_t nte = PATTERNS[pi].note[k];
        uint8_t fl = PATTERNS[pi].flags[k];
        if (src_name12) str_cpy(src_name12, PATTERNS[pi].name, 12);
        if (fl & 4u) {
            out->time = ST_TIE;
        } else if (nte > 0u && nte <= 127u) {
            out->time = ST_NOTE;
            out->notes[0] = nte;
            out->n = 1u;
            out->vel = (fl & 1u) ? 127u : 96u;
            out->slide = (fl & 2u) ? 1u : 0u;
            out->ratchet = (uint8_t)(((fl >> 3) & 3u) + 1u);
        }
        return;
    }

    /* >= 14: User Preset Pattern slot if any exist, else fallback to TRK SEQ */
    if (src > NPATTERNS) {
        uint32_t ucnt = up_pat_count();
        if (ucnt > 0u) {
            uint8_t nte = 0u, fl = 0u;
            uint32_t rank = (src - NPATTERNS - 1u) % ucnt;
            if (ul_up_pat_read(rank, idx & 15u, &nte, &fl, src_name12)) {
                if (fl & 4u) {
                    out->time = ST_TIE;
                } else if (nte > 0u && nte <= 127u) {
                    out->time = ST_NOTE;
                    out->notes[0] = nte;
                    out->n = 1u;
                    out->vel = (fl & 1u) ? 127u : 96u;
                    out->slide = (fl & 2u) ? 1u : 0u;
                    out->ratchet = (uint8_t)(((fl >> 3) & 3u) + 1u);
                }
                return;
            }
        }
    }

    /* 0 (or fallback): Current Track Sequencer t->step[] */
    if (src_name12) str_cpy(src_name12, "TRK SEQ", 12);
    uint32_t sl = (uint32_t)clamp(t->p[P_SLEN], 1, NSTEP);
    const step_t *s = &t->step[idx % sl];
    if (s->time == ST_TIE) {
        out->time = ST_TIE;
        return;
    }
    if (s->time == ST_NOTE && s->n > 0u) {
        uint32_t k, nn = s->n > 4u ? 4u : s->n;
        out->time = ST_NOTE;
        out->n = (uint8_t)nn;
        for (k = 0; k < nn; k++) out->notes[k] = s->note[k];
        out->vel = (s->flags & SF_ACCENT) ? 127u : (uint8_t)(step_vel(s) ? step_vel(s) : 96u);
        out->slide = (s->flags & SF_SLIDE) ? 1u : 0u;
        out->ratchet = (uint8_t)clamp((int32_t)step_ratchet(s), 1, 4);
    }
}

static uint8_t ul_arp_pat_root(const track_t *t, const ul_arp_cfg_t *ac, uint32_t pat_len)
{
    if (ac->root_mode == ARPR_C4) return 60u;
    uint32_t i, j;
    uint8_t lowest = 127u, first = 0u;
    int found = 0;
    ul_seqarp_step_t st;
    for (i = 0; i < pat_len; i++) {
        ul_arp_pat_read_step(t, ac, i, &st, 0);
        if (st.time == ST_NOTE && st.n > 0u) {
            for (j = 0; j < st.n; j++) {
                uint8_t nt = st.notes[j];
                if (!found) { first = nt; found = 1; }
                if (nt < lowest) lowest = nt;
            }
            if (ac->root_mode == ARPR_FIRST && found) return first;
        }
    }
    return found ? lowest : 60u;
}

static int ul_arp_seq_fire(track_t *t, const uint32_t *list, uint32_t len, uint32_t cnt, uint32_t period)
{
    uint32_t ti = trk_index(t) % NTRK;
    const ul_arp_cfg_t *ac = &ul_arp_cfg[ti];
    ul_arp_rt_t *rt = &ul_arp_rt[ti];
    if (!cnt || !len) {
        if (t->arp_note) arp_off(t);
        return 1;
    }

    uint32_t plen = ul_arp_pat_len(t, ac);
    if (!plen) plen = 16u;
    rt->seq_pat_len = (uint8_t)(plen > 255u ? 255u : plen);

    /* KEY SYNC (default): reset pattern pointer on fresh keypress unless ARPSF_CONT */
    if (t->arp_idx == 0u && !(ac->seq_flags & ARPSF_CONT)) {
        int32_t off = (int32_t)ac->step_off % (int32_t)plen;
        if (off < 0) off += (int32_t)plen;
        rt->seq_step = (uint16_t)off;
    }

    /* Optional global Euclidean gate mask */
    if (ac->euclid_k > 0u && !ul_arp_euclid_hit(t->arp_idx, ac->euclid_k, 16u)) {
        if (t->arp_note) arp_off(t);
        rt->seq_step = (uint16_t)((rt->seq_step + 1u) % plen);
        return 1;
    }

    uint32_t step_idx = (uint32_t)rt->seq_step % plen;
    uint32_t loop_cnt = t->arp_idx / plen;
    rt->seq_step = (uint16_t)((step_idx + 1u) % plen);

    /* Entropy Shuffle: musically jump to another step inside the pattern */
    if (ac->entropy > 0u && plen > 1u && (rng() % 100u) < ac->entropy) {
        uint32_t span = plen > 4u ? 4u : plen;
        int32_t delta = (int32_t)(rng() % (span * 2u + 1u)) - (int32_t)span;
        int32_t j = ((int32_t)step_idx + delta) % (int32_t)plen;
        if (j < 0) j += (int32_t)plen;
        step_idx = (uint32_t)j;
    }

    ul_seqarp_step_t st;
    ul_arp_pat_read_step(t, ac, step_idx, &st, 0);

    /* When TRK SEQ is selected and STEP is completely empty, arpeggiate held keys cleanly (no phantom motif) */
    uint8_t step_empty_held = 0u;
    if (ac->pat_src == 0u && st.time == ST_REST) {
        uint32_t any = 0u, k;
        for (k = 0; k < plen; k++) {
            if (t->step[k].time == ST_NOTE && t->step[k].n > 0u) { any = 1u; break; }
        }
        if (!any) {
            uint32_t oct_s = t->p[P_AOCT] > 0 ? (uint32_t)t->p[P_AOCT] : 1u;
            uint32_t hidx = step_idx % cnt;
            uint32_t hoct = (step_idx / cnt) % oct_s;
            st.time = ST_NOTE;
            st.notes[0] = (uint8_t)clamp((int32_t)list[hidx] + (int32_t)hoct * 12, 0, 127);
            st.n = 1u;
            st.vel = 100u;
            step_empty_held = 1u;
        }
    }

    uint8_t pat_root = step_empty_held ? (uint8_t)list[0] : ul_arp_pat_root(t, ac, plen);
    rt->seq_root_note = pat_root;
    /* Held key target pitch: list[0] (sorted lowest note, or first pressed in ORD) */
    uint32_t aoct = t->p[P_AOCT] > 0 ? (uint32_t)t->p[P_AOCT] : 1u;
    int32_t oct_up = step_empty_held ? 0 : (int32_t)(loop_cnt % aoct) * 12;
    int32_t key_target = (int32_t)list[0] + oct_up;
    int32_t trans = step_empty_held ? 0 : (key_target - (int32_t)pat_root);
    rt->seq_last_trans = (int8_t)clamp(trans, -64, 63);

    /* Smooth TIE extension if note is already active and rest is not hit */
    if (st.time == ST_TIE && t->arp_note) {
        t->arp_off = period * (uint32_t)t->p[P_AGATE] / 128u;
        return 1;
    }

    if (t->arp_note) arp_off(t);
    t->slide_glide = 0u; /* v5.35: never leak glide onto subsequent non-slide steps */
    if (st.time != ST_NOTE || st.n == 0u) return 1;

    if (t->p[P_APROB] <= 0 || (t->p[P_APROB] < 127 && (uint32_t)(rng() & 127u) >= (uint32_t)t->p[P_APROB])) return 1;

    t->arp_off = period * (uint32_t)t->p[P_AGATE] / 128u;
    if (st.slide) t->slide_glide = 1u;

    uint32_t k, played = 0u;
    for (k = 0; k < st.n && k < 4u; k++) {
        int32_t np = clamp((int32_t)st.notes[k] + trans, 0, 127);
        if (ac->seq_flags & ARPSF_SCALE)
            np = (int32_t)ts_snap_to_scale(t, np);
        uint8_t out_n;
        if (k == 0u) {
            out_n = ul_arp_process_note(t, (uint8_t)np, st.vel, period);
            if (st.ratchet > 1u && rt->rat_left == 0u && period > 256u) {
                rt->rat_left = (uint8_t)(st.ratchet - 1u);
                rt->rat_dur = period / st.ratchet;
                if (rt->rat_dur < 64u) rt->rat_dur = 64u;
                rt->rat_rem = rt->rat_dur;
            }
            t->arp_note = out_n;
        } else {
            out_n = (uint8_t)np;
            t->arp_ch[k - 1u] = out_n;
        }
        if (rec_on(t)) rec_note(t, out_n, st.vel);
        trk_note_on(t, out_n, st.vel);
        rt->seq_last_notes[played++] = out_n;
    }
    rt->seq_last_n = (uint8_t)played;
    return 1;
}

static __attribute__((noinline)) void ul_arp_ratchet_tick(track_t *t, uint32_t n)
{
    uint32_t ti = trk_index(t) % NTRK;
    ul_arp_rt_t *rt = &ul_arp_rt[ti];
    if (!rt->rat_left) return;
    if (rt->rat_rem > n) {
        rt->rat_rem -= n;
        return;
    }
    if (!t->arp_note && !t->arp_ch[0] && !t->arp_ch[1] && !t->arp_ch[2]) {
        rt->rat_left = 0u;
        return;
    }
    /* Re-trigger full arp chord with gate-respecting micro-ratchet hit */
    uint8_t nte = t->arp_note;
    uint8_t vel = (rt->seq_last_n > 0u) ? 96u : 100u;
    uint32_t gate_q = (uint32_t)clamp(t->p[P_AGATE], 16, 120);
    rt->rat_left--;
    rt->rat_rem = rt->rat_dur;
    if (nte) trk_note_off(t, nte);
    for (uint32_t ck = 0u; ck < 3u; ck++)
        if (t->arp_ch[ck]) trk_note_off(t, t->arp_ch[ck]);
    if (nte) {
        trk_note_on(t, nte, vel);
        if (rec_on(t)) rec_note(t, nte, vel);
    }
    for (uint32_t ck = 0u; ck < 3u; ck++) {
        if (t->arp_ch[ck]) {
            trk_note_on(t, t->arp_ch[ck], vel);
            if (rec_on(t)) rec_note(t, t->arp_ch[ck], vel);
        }
    }
    t->arp_off = (rt->rat_dur * gate_q) >> 7;
    if (!t->arp_off) t->arp_off = 1u;
}

/* Capture ARP history ring into sequencer steps (0..NSTEP-1).
 *   reps: 1..8 explicit repetitions, or 0 = FILL.
 *   append_mode == 0 (OVERWRITE): saves full NSTEP undo snapshot, writes from step 0;
 *     - reps 1..8: writes min(cnt * reps, NSTEP) steps, sets P_SLEN = write_cnt.
 *     - reps 0 (FILL): fills 0..target-1 modulo cnt where target = clamp(max(P_SLEN, cnt), cnt, NSTEP), sets P_SLEN = target.
 *   append_mode == 1 (APPEND): saves full NSTEP undo snapshot, writes starting at base = clamp(P_SLEN, 0, NSTEP);
 *     - reps 1..8: writes min(cnt * reps, NSTEP - base) steps, sets P_SLEN = base + write_cnt.
 *     - reps 0 (FILL): fills remaining steps [base..NSTEP-1] modulo cnt, sets P_SLEN = NSTEP.
 *     - returns 0 without modifying Undo if base >= NSTEP. */
static uint32_t ul_arp_capture_to_seq_ex(uint32_t ti, uint32_t reps, uint32_t append_mode)
{
    ti %= NTRK;
    track_t *t = &trk[ti];
    ul_arp_rt_t *rt = &ul_arp_rt[ti];
    uint32_t cnt = rt->hist_cnt ? (uint32_t)rt->hist_cnt : 0u;
    uint32_t i, start, base, cur_slen, write_cnt, new_slen;
    if (!cnt && !ul_arp_poly_cnt[ti]) return 0u;
    if (cnt > 16u) cnt = 16u;
    if (reps > 8u) reps = 8u;
    append_mode = append_mode ? 1u : 0u;

    cur_slen = (uint32_t)clamp(t->p[P_SLEN], 0, (int32_t)NSTEP);
    if (append_mode) {
        base = cur_slen;
        if (base >= NSTEP) return 0u;
        uint32_t rem = NSTEP - base;
        if (reps == 0u) {
            write_cnt = rem;
        } else {
            uint32_t want = cnt * reps;
            write_cnt = (want < rem) ? want : rem;
        }
        new_slen = base + write_cnt;
    } else {
        base = 0u;
        if (reps == 0u) {
            uint32_t target = (cur_slen >= cnt) ? cur_slen : cnt;
            if (target > NSTEP) target = NSTEP;
            write_cnt = target;
        } else {
            uint32_t want = cnt * reps;
            write_cnt = (want < NSTEP) ? want : NSTEP;
        }
        new_slen = write_cnt;
    }

    /* Save full NSTEP undo snapshot before mutating steps or P_SLEN */
    for (i = 0u; i < NSTEP; i++) {
        rt->undo_step[i] = t->step[i];
        rt->undo_sk[i] = sk_step[ti][i];
    }
    rt->undo_slen = (uint16_t)t->p[P_SLEN];
    rt->undo_valid = 1u;

    if (ul_arp_poly_cnt[ti] > 0u) {
        uint32_t pcnt = (uint32_t)ul_arp_poly_cnt[ti];
        if (pcnt > 32u) pcnt = 32u;
        uint32_t pstart = (pcnt >= 32u) ? (uint32_t)ul_arp_poly_w[ti] : 0u;
        uint32_t cur_slen = (uint32_t)clamp((int32_t)t->p[P_SLEN], 1, (int32_t)NSTEP);
        uint32_t fill_max = (base < cur_slen) ? (cur_slen - base) : (NSTEP - base);
        uint32_t pw_cnt = reps ? ((pcnt * reps < NSTEP - base) ? (pcnt * reps) : (NSTEP - base)) : fill_max;
        for (i = 0u; i < pw_cnt; i++) {
            uint32_t dst = base + i;
            uint32_t si = (pstart + (i % pcnt)) & 31u;
            step_t *s = &t->step[dst];
            uint8_t meta = ul_arp_poly_meta[ti][si];
            memset(s, 0, sizeof(*s));
            if (meta & 1u) {
                s->time = ST_REST;
            } else if ((meta & 2u) && i > 0u) {
                s->time = ST_TIE;
            } else {
                s->time = ST_NOTE;
                uint8_t nc = 0u;
                for (uint32_t ci = 0u; ci < 4u; ci++)
                    if (ul_arp_poly_notes[ti][si][ci]) s->note[nc++] = ul_arp_poly_notes[ti][si][ci];
                if (!nc) { s->note[0] = 60u; nc = 1u; }
                s->n = nc;
                step_set_vel(s, (meta & 8u) ? 120u : (rt->hist_vel[i & 15u] ? rt->hist_vel[i & 15u] : 100u));
            }
            sk_step[ti][dst] = 0u;
        }
        t->p[P_SLEN] = (int16_t)(base + pw_cnt);
        t->seq_active = 1u;
        rt->last_cap = (uint16_t)pw_cnt;
        return pw_cnt;
    }

    start = (rt->hist_cnt >= 16u) ? (uint32_t)rt->hist_w : 0u;
    for (i = 0u; i < write_cnt; i++) {
        uint32_t dst = base + i;
        uint32_t src_i = (start + (i % cnt)) & 15u;
        step_t *s = &t->step[dst];
        memset(s, 0, sizeof(*s));
        s->time = ST_NOTE;
        s->n = 1u;
        s->note[0] = rt->hist_note[src_i] ? rt->hist_note[src_i] : 60u;
        step_set_vel(s, rt->hist_vel[src_i] ? rt->hist_vel[src_i] : 100u);
        if (rt->hist_rat[src_i] > 1u)
            step_set_ratchet(s, clamp((int32_t)rt->hist_rat[src_i], 1, 4));
        sk_step[ti][dst] = 0u;
    }
    t->p[P_SLEN] = (int16_t)new_slen;
    t->seq_active = 1u;
    rt->last_cap = (uint16_t)write_cnt;
    return write_cnt;
}

static uint32_t ul_arp_capture_to_seq(uint32_t ti)
{
    return ul_arp_capture_to_seq_ex(ti, 1u, 0u);
}

static int ul_arp_undo_capture(uint32_t ti)
{
    ti %= NTRK;
    track_t *t = &trk[ti];
    ul_arp_rt_t *rt = &ul_arp_rt[ti];
    uint32_t i;
    if (!rt->undo_valid) return 0;
    for (i = 0u; i < NSTEP; i++) {
        t->step[i] = rt->undo_step[i];
        sk_step[ti][i] = rt->undo_sk[i];
    }
    t->p[P_SLEN] = (int16_t)rt->undo_slen;
    rt->undo_valid = 0u;
    return 1;
}

static void ul_arp_rhythm_tap(track_t *t)
{
    uint32_t ti = trk_index(t) % NTRK;
    ul_arp_rt_t *rt = &ul_arp_rt[ti];
    uint32_t now = fm1_ms;
    uint32_t dt = now - rt->tap_last_ms;
    rt->tap_last_ms = now;
    rt->tap_cnt++;
    rt->tap_flash = 8u;
    if (dt >= 80u && dt <= 2500u) {
        uint32_t bpm = (uint32_t)clamp(song.g[G_BPM], 40, 240);
        uint32_t prod = dt * bpm;
        uint32_t div = 3u; /* 1/32 default fast */
        if (prod >= 90000u)      div = 6u; /* 1/2 */
        else if (prod >= 45000u) div = 0u; /* 1/4 */
        else if (prod >= 25000u) div = 1u; /* 1/8 */
        else if (prod >= 17500u) div = 4u; /* 8T */
        else if (prod >= 12500u) div = 2u; /* 1/16 */
        else if (prod >=  8800u) div = 5u; /* 16T */
        t->p[P_ARATE] = (int16_t)div;
        rt->tap_bpm = (uint16_t)clamp((int32_t)(60000u / dt), 40, 240);
    }
}

static __attribute__((noinline)) void ul_arp_snap_save(uint32_t ti, uint32_t slot)
{
    ti %= NTRK;
    slot &= (UL_ARP_SNAP_N - 1u);
    const track_t *t = &trk[ti];
    const ul_arp_cfg_t *ac = &ul_arp_cfg[ti];
    ul_arp_snap_t *sn = &ul_arp_snap[ti][slot];
    sn->mode       = (uint8_t)clamp(t->p[P_AMODE], 0, (int32_t)NELEM(N_AMODE) - 1);
    sn->rate       = (uint8_t)clamp(t->p[P_ARATE], 0, (int32_t)NELEM(N_DIV) - 1);
    sn->oct        = (uint8_t)clamp(t->p[P_AOCT], 1, 4);
    sn->gate       = (uint8_t)clamp(t->p[P_AGATE], 1, 127);
    sn->swing      = (uint8_t)clamp(t->p[P_ASWING], 0, 100);
    sn->prob       = (uint8_t)clamp(t->p[P_APROB], 0, 127);
    sn->ratch_prob = ac->ratch_prob;
    sn->oct_prob   = ac->oct_prob;
    sn->mutate     = ac->mutate;
    sn->roam       = ac->roam;
    sn->euclid_k   = ac->euclid_k;
    sn->valid      = 1u;
    ul_arp_rt[ti].snap_sel = (uint8_t)slot;
}

static __attribute__((noinline)) int ul_arp_snap_recall(uint32_t ti, uint32_t slot)
{
    ti %= NTRK;
    slot &= (UL_ARP_SNAP_N - 1u);
    ul_arp_rt[ti].snap_sel = (uint8_t)slot;
    const ul_arp_snap_t *sn = &ul_arp_snap[ti][slot];
    if (!sn->valid)
        return 0;
    track_t *t = &trk[ti];
    ul_arp_cfg_t *ac = &ul_arp_cfg[ti];
    t->p[P_AMODE]  = (int16_t)clamp((int32_t)sn->mode, 0, (int32_t)NELEM(N_AMODE) - 1);
    t->p[P_ARATE]  = (int16_t)clamp((int32_t)sn->rate, 0, (int32_t)NELEM(N_DIV) - 1);
    t->p[P_AOCT]   = (int16_t)clamp((int32_t)sn->oct, 1, 4);
    t->p[P_AGATE]  = (int16_t)clamp((int32_t)sn->gate, 1, 127);
    t->p[P_ASWING] = (int16_t)clamp((int32_t)sn->swing, 0, 100);
    t->p[P_APROB]  = (int16_t)clamp((int32_t)sn->prob, 0, 127);
    ac->ratch_prob = (uint8_t)clamp((int32_t)sn->ratch_prob, 0, 100);
    ac->oct_prob   = (uint8_t)clamp((int32_t)sn->oct_prob, 0, 100);
    ac->mutate     = (uint8_t)clamp((int32_t)sn->mutate, 0, 100);
    ac->roam       = (uint8_t)clamp((int32_t)sn->roam, 0, 100);
    ac->euclid_k   = (uint8_t)clamp((int32_t)sn->euclid_k, 0, 16);
    return 1;
}

#endif /* UNLEASHED_UL_SEQ_ARP_C */
