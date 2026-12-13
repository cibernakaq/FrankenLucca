/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 * Lote B (v0.26): Hybrid Sequencer (SEQ MIX) & Modern Arpeggiator (ARP PRO + graph_arp) UI */
#ifndef UNLEASHED_UL_SEQ_ARP_UI_C
#define UNLEASHED_UL_SEQ_ARP_UI_C

static const char *const TS_LYR_NAMES[TS_LYR_N] = {"OVR", "FILL", "HARM", "ACMP"};
static const char *const TS_PRT_NAMES[TS_PRT_N] = {"OVR", "ADD", "APPND"};
static const char *const ARP_CAP_REPS[9] = {"x1", "x2", "x3", "x4", "x5", "x6", "x7", "x8", "FILL"};
static const char *const ARP_CAP_MODE[2] = {"OVR", "APP"};

static inline uint32_t ul_arp_cfg_reps(const ul_arp_cfg_t *ac)
{
    uint32_t r = ac->cap_reps % 9u;
    return r < 8u ? (r + 1u) : 0u;
}

static int ul_lote08_ui_page(uint32_t g)
{
    return g == GR_TS_MIX || g == GR_ARP_PRO || g == GR_ARP_SEQ || g == GR_ARP_TAP;
}

static void graph_arp_visual(const track_t *t, uint16_t c)
{
    uint32_t ti = trk_index(t) % NTRK, i;
    const ul_arp_rt_t *rt = &ul_arp_rt[ti];
    const ul_arp_cfg_t *ac = &ul_arp_cfg[ti];
    uint32_t m = (uint32_t)clamp(t->p[P_AMODE], 0, (int32_t)NELEM(N_AMODE) - 1);
    uint32_t rate = (uint32_t)clamp(t->p[P_ARATE], 0, (int32_t)NELEM(N_DIV) - 1);
    uint32_t oct = (uint32_t)clamp(t->p[P_AOCT], 1, 4);
    int32_t gate_pct = clamp((t->p[P_AGATE] * 100 + 63) / 127, 1, 100);
    int32_t h = (int32_t)graph_h();
    int32_t top = 23, bot = h - 18, area_h = bot - top;
    char info[24], rbuf[20];
    uint16_t mcol = m ? c : T_RAISE;

    /* Header: Mode badge + Rate/Oct + Gate%/MW */
    cv_rrect(8, 3, 56, 15, 3, mcol, T_SURF);
    cv_text_in(8, 4, 56, &AF_S, N_AMODE[m], m ? T_INK : T_TEXT, mcol);

    str_cpy(info, N_DIV[rate], sizeof info);
    str_cpy(info + str_len(info), " ", sizeof info - str_len(info));
    fmt_int(info + str_len(info), (int32_t)oct);
    str_cpy(info + str_len(info), "O", sizeof info - str_len(info));
    cv_text_on(68, 4, &AF_S, info, T_TEXT, T_SURF);

    if (m == AM_STRUM) {
        int32_t mw_pct = ((t->mw > t->at ? t->mw : t->at) * 100 + 63) / 127;
        str_cpy(rbuf, "MW", sizeof rbuf);
        fmt_int(rbuf + 2, mw_pct);
        str_cpy(rbuf + str_len(rbuf), "%", sizeof rbuf - str_len(rbuf));
    } else {
        str_cpy(rbuf, "G", sizeof rbuf);
        fmt_int(rbuf + 1, gate_pct);
        str_cpy(rbuf + str_len(rbuf), "%", sizeof rbuf - str_len(rbuf));
        if (t->nheld) {
            str_cpy(rbuf + str_len(rbuf), " N", sizeof rbuf - str_len(rbuf));
            fmt_int(rbuf + str_len(rbuf), t->nheld);
        }
    }
    cv_text_r(232, 4, &AF_S, rbuf, T_ACCENT, T_SURF);

    if (area_h < 28) area_h = 28;
    /* Octave stack tier lines (1..4 OCT) */
    for (i = 1u; i <= oct; i++) {
        int32_t ty = bot - (int32_t)(i * (uint32_t)area_h / oct);
        cv_rect(10, ty, 220, 1, T_RAISE);
    }

    if (m == AM_STRUM) {
        /* Guitar / Harp 8-string strum diagram driven by Mod Wheel CC#1 / Aftertouch */
        uint32_t ctrl = t->mw > t->at ? (uint32_t)t->mw : (uint32_t)t->at;
        uint32_t act = ctrl ? ((ctrl * 8u) >> 7) : (t->nheld ? (uint32_t)(rt->strum_pos & 7u) : ((ui.frame / 4u) & 7u));
        int32_t prev_x = 0, prev_y = 0;
        if (act >= 8u) act = 7u;
        for (i = 0; i < 8u; i++) {
            int32_t sx = 22 + (int32_t)i * 27;
            int32_t sy = bot - 6 - ((int32_t)i * (area_h - 14)) / 7;
            int is_act = (i == act);
            cv_rect(sx, top + 2, 2, area_h - 4, is_act ? T_ACCENT : T_MID);
            if (i > 0u) cv_line(prev_x + 1, prev_y, sx + 1, sy, T_THEME);
            cv_rrect(sx - 5, sy - 3, 12, 7, 2, is_act ? T_ACCENT : c, T_SURF);
            prev_x = sx;
            prev_y = sy;
        }
        cv_text_on(8, h - 15, &AF_S, "STRUM: MW CC1 / AT SWEEP", T_MID, T_SURF);
        return;
    }

    /* 8-step pedagogical pattern trajectory + GATE % fill + live playhead */
    {
        static const uint8_t TRAJ[26][8] = {
            /* OFF    */ {7, 7, 7, 7, 7, 7, 7, 7},
            /* UP     */ {1, 3, 5, 7, 9, 11, 13, 15},
            /* DN     */ {15, 13, 11, 9, 7, 5, 3, 1},
            /* UPDN   */ {1, 5, 10, 14, 15, 10, 5, 1},
            /* RND    */ {4, 13, 2, 10, 15, 6, 11, 3},
            /* ORD    */ {3, 8, 5, 12, 6, 14, 9, 15},
            /* REPEAT */ {8, 8, 8, 8, 8, 8, 8, 8},
            /* DNUP   */ {15, 10, 5, 1, 2, 6, 11, 15},
            /* UP+8   */ {2, 6, 10, 15, 2, 6, 10, 15},
            /* CONV   */ {1, 15, 3, 13, 5, 11, 7, 9},
            /* DIVG   */ {7, 9, 5, 11, 3, 13, 1, 15},
            /* PINKY  */ {2, 15, 6, 15, 10, 15, 12, 15},
            /* THUMB  */ {1, 5, 1, 9, 1, 12, 1, 15},
            /* WALK   */ {3, 5, 7, 5, 7, 9, 11, 9},
            /* CHORD  */ {3, 6, 9, 12, 3, 6, 9, 12},
            /* TURING */ {5, 11, 3, 14, 7, 9, 2, 13},
            /* INCL   */ {1, 5, 10, 15, 15, 10, 5, 1},
            /* TRILL  */ {6, 9, 6, 9, 6, 9, 6, 9},
            /* OROSHI */ {15, 13, 11, 9, 7, 5, 3, 1},
            /* POLY   */ {1, 4, 11, 4, 8, 1, 4, 11},
            /* EUCLID */ {2, 0, 6, 10, 0, 13, 0, 15},
            /* MARKOV */ {4, 7, 5, 9, 13, 10, 7, 3},
            /* BROKEN */ {1, 8, 4, 12, 8, 15, 12, 4},
            /* HOLLOW */ {1, 15, 1, 15, 1, 15, 3, 15},
            /* SEQARP */ {3, 10, 14, 6, 3, 12, 15, 8},
            /* STRUM  */ {1, 3, 5, 7, 9, 11, 13, 15}
        };
        const uint8_t *pat = TRAJ[m < 26u ? m : 1u];
        uint32_t cur_step = m ? (t->nheld ? ((t->arp_idx - 1u) & 7u) : ((ui.frame / 4u) & 7u)) : 99u;
        int32_t gw = clamp((gate_pct * 22) / 100, 3, 22);
        int32_t prev_cx = 0, prev_cy = 0;

        for (i = 0; i < 8u; i++) {
            int32_t sx = 14 + (int32_t)i * 27;
            uint32_t lv = pat[i];
            int32_t py = bot - 8 - (int32_t)(lv * (uint32_t)(area_h - 12) / 15u);
            int is_cur = (i == cur_step);
            if (m == AM_EUCLID && lv == 0u) {
                cv_rect(sx, bot - 3, 22, 2, T_DIM);
                continue;
            }
            if (i > 0u && !(m == AM_EUCLID && pat[i - 1u] == 0u))
                cv_line(prev_cx, prev_cy, sx + 11, py + 3, T_MID);
            cv_rect(sx, py, 22, 6, T_RAISE);
            cv_rect(sx, py, gw, 6, is_cur ? T_ACCENT : (m ? c : T_DIM));
            if (m == AM_CHORD) {
                cv_rect(sx, py - 5 > top ? py - 5 : top, gw, 3, is_cur ? T_TEXT : T_THEME);
                cv_rect(sx, py + 8 < bot - 3 ? py + 8 : bot - 3, gw, 3, is_cur ? T_TEXT : T_THEME);
            }
            if (is_cur)
                cv_rect(sx + 8, top, 6, 3, T_ACCENT);
            prev_cx = sx + 11;
            prev_cy = py + 3;
        }
    }

    {
        char foot[36];
        const char *hint = (m == AM_OFF) ? "TURN K1 TO PICK MODE"
                         : (m == AM_CONV) ? "OUT->IN"
                         : (m == AM_DIVG) ? "IN->OUT"
                         : (m == AM_PINKY) ? "TOP ANCHOR"
                         : (m == AM_THUMB) ? "BASS ANCHOR"
                         : (m == AM_CHORD) ? "STACK +OCT"
                         : (m == AM_EUCLID) ? "EUCLID GATE"
                         : (ac->euclid_k ? "EUCLID MASK" : "GATE FILL");
        str_cpy(foot, "GATE ", sizeof foot);
        fmt_int(foot + 5, gate_pct);
        str_cpy(foot + str_len(foot), "%  |  ", sizeof foot - str_len(foot));
        str_cpy(foot + str_len(foot), hint, sizeof foot - str_len(foot));
        cv_text_on(8, h - 15, &AF_S, foot, T_MID, T_SURF);
    }
}

static void graph_arp2_visual(const track_t *t, uint16_t c)
{
    uint32_t i;
    int32_t h = (int32_t)graph_h();
    int32_t swg = clamp(t->p[P_ASWING], 0, 100);
    int32_t prob_pct = clamp((t->p[P_APROB] * 100 + 63) / 127, 0, 100);
    int hold = t->p[P_AHOLD] != 0;
    int ord = t->p[P_AORDER] != 0;
    uint32_t cur_s = t->nheld ? ((t->arp_idx - 1u) & 7u) : ((ui.frame / 4u) & 7u);
    uint32_t phase = t->nheld ? (t->arp_idx >> 3) : (ui.frame >> 5);
    int32_t y_sw0 = 23, y_mid = (h + 6) / 2, y_pr0 = y_mid + 4, y_pr1 = h - 18;
    char sbuf[16], pbuf[16];

    /* Header: Title + HOLD & ORDER badges */
    cv_text_on(8, 4, &AF_S, "GROOVE & PROB", T_TEXT, T_SURF);
    cv_rrect(134, 3, 46, 15, 3, hold ? T_ACCENT : T_RAISE, T_SURF);
    cv_text_in(134, 4, 46, &AF_S, hold ? "HLD:ON" : "HOLD", hold ? T_INK : T_TEXT, hold ? T_ACCENT : T_RAISE);
    cv_rrect(184, 3, 48, 15, 3, ord ? T_THEME : T_RAISE, T_SURF);
    cv_text_in(184, 4, 48, &AF_S, ord ? "PLAYD" : "SORT", ord ? T_INK : T_TEXT, ord ? T_THEME : T_RAISE);

    /* Top Band: 8-Step Swing Groove Timeline (odd steps shifted right by SWING %) */
    str_cpy(sbuf, "SWG ", sizeof sbuf);
    fmt_int(sbuf + 4, swg);
    str_cpy(sbuf + str_len(sbuf), "%", sizeof sbuf - str_len(sbuf));
    cv_text_on(8, y_sw0 + 3, &AF_S, sbuf, swg ? T_THEME : T_MID, T_SURF);

    for (i = 0; i < 8u; i++) {
        int32_t gx = 64 + (int32_t)i * 21;
        int32_t shift = (i & 1u) ? (swg * 10) / 100 : 0;
        int32_t px = gx + shift;
        int is_cur = (i == cur_s);
        cv_rect(gx, y_sw0, 1, 22, T_RAISE);
        if (shift > 0) cv_rect(gx, y_sw0 + 11, shift, 1, T_ACCENT);
        cv_rect(px - 2, y_sw0 + 3, 5, 16, is_cur ? T_ACCENT : ((i & 1u) && swg ? T_THEME : c));
    }

    cv_rect(8, y_mid - 1, 224, 1, T_RAISE);

    /* Bottom Band: Probability Threshold Meter over 8 dice bars */
    str_cpy(pbuf, "PRB ", sizeof pbuf);
    fmt_int(pbuf + 4, prob_pct);
    str_cpy(pbuf + str_len(pbuf), "%", sizeof pbuf - str_len(pbuf));
    cv_text_on(8, y_pr0, &AF_S, pbuf, prob_pct < 100 ? T_ACCENT : T_MID, T_SURF);

    if (y_pr1 > y_pr0 + 8) {
        int32_t ph = y_pr1 - y_pr0;
        int32_t ty = y_pr1 - (prob_pct * ph) / 100;
        for (i = 0; i < 8u; i++) {
            int32_t bx = 62 + (int32_t)i * 21;
            uint32_t dice = ((i * 37u + phase * 19u + 13u) % 91u) + 9u;
            int32_t bh = clamp((int32_t)dice * ph / 100, 3, ph);
            int pass = ((int32_t)dice <= prob_pct);
            uint16_t bcol = (i == cur_s && pass) ? T_ACCENT : (pass ? c : T_RAISE);
            cv_rect(bx, y_pr1 - bh, 14, bh, bcol);
        }
        cv_rect(58, ty, 174, 1, T_ACCENT);
    }

    cv_text_on(8, h - 15, &AF_S, hold ? "LATCH ON  |  DICE <= PROB PASS" : "KEYS LIVE  |  DICE <= PROB PASS", T_MID, T_SURF);
}

static int ul_lote08_ui_card(uint32_t g, uint32_t c, const char **lb, char *val, const char **unit, int32_t *ratio)
{
    uint32_t ti = song.sel % NTRK;
    *unit = "";

    if (g == GR_TS_MIX) {
        const ts_trk_cfg_t *tc = &ts_cfg.trk[ti];
        const ts_trk_run_t *tr = &ts_run[ti];
        if (c == 0u) {
            *lb = "LAYER";
            str_cpy(val, TS_LYR_NAMES[tc->lyr_mode % TS_LYR_N], 7);
            *ratio = (int32_t)(tc->lyr_mode % TS_LYR_N) * 1000 / (TS_LYR_N - 1u);
            return tc->lyr_mode != TS_LYR_OVR;
        }
        if (c == 1u) {
            static const char *const SRC_N[6] = {"SELF", "TRK1", "TRK2", "TRK3", "TRK4", "ANY"};
            *lb = "KEYS<-";
            str_cpy(val, SRC_N[tc->live_src % 6u], 7);
            *ratio = (int32_t)(tc->live_src % 6u) * 1000 / 5;
            return tc->lyr_mode == TS_LYR_ACCOMP || tc->live_src != 0u;
        }
        if (c == 2u) {
            *lb = "COMMIT";
            str_cpy(val, TS_PRT_NAMES[tc->prt_mode % TS_PRT_N], 7);
            *ratio = (int32_t)(tc->prt_mode % TS_PRT_N) * 1000 / (TS_PRT_N - 1u);
            return tc->prt_mode != TS_PRT_OVR;
        }
        *lb = tr->undo_valid ? "CMT/UN" : "ADD>SQ";
        if (tr->last_commit) {
            fmt_int(val, tr->last_commit);
            str_cpy(val + str_len(val), "S", 2);
        } else {
            str_cpy(val, "TURN >", 7);
        }
        *ratio = tr->undo_valid ? 1000 : 500;
        return tr->undo_valid != 0u || tc->mode != TS_ENG_OFF;
    }

    if (g == GR_ARP_PRO) {
        const ul_arp_cfg_t *ac = &ul_arp_cfg[ti];
        const ul_arp_rt_t *rt = &ul_arp_rt[ti];
        uint32_t sub = rt->arp_sub_pg % 3u;
        if (sub == 1u) {
            if (c == 0u) { *lb = "ROAM"; fmt_int(val, ac->roam); *unit = "%"; *ratio = (int32_t)ac->roam * 10; return ac->roam > 0u; }
            if (c == 1u) {
                *lb = "EUCLID";
                if (ac->euclid_k) fmt_int(val, ac->euclid_k);
                else str_cpy(val, "OFF", 7);
                *ratio = (int32_t)ac->euclid_k * 1000 / 16;
                return ac->euclid_k > 0u;
            }
            if (c == 2u) {
                uint32_t sl = rt->snap_sel & 7u;
                *lb = "SNAP";
                val[0] = 'S'; val[1] = (char)('1' + sl);
                val[2] = ul_arp_snap[ti][sl].valid ? '*' : '-';
                val[3] = 0;
                *ratio = (int32_t)sl * 1000 / 7;
                return ul_arp_snap[ti][sl].valid != 0u;
            }
            *lb = "SV/LD";
            str_cpy(val, ul_arp_snap[ti][rt->snap_sel & 7u].valid ? "LD<>SV" : "TURN+>", 7);
            *ratio = ul_arp_snap[ti][rt->snap_sel & 7u].valid ? 1000 : 250;
            return ul_arp_snap[ti][rt->snap_sel & 7u].valid != 0u;
        }
        if (sub == 2u) {
            if (c == 0u) {
                uint32_t ri = ac->cap_reps % 9u;
                *lb = "COPY";
                str_cpy(val, ARP_CAP_REPS[ri], 7);
                *ratio = (int32_t)ri * 1000 / 8;
                return ri != 0u;
            }
            if (c == 1u) {
                uint32_t mi = ac->cap_mode ? 1u : 0u;
                *lb = "MODE";
                str_cpy(val, ARP_CAP_MODE[mi], 7);
                *ratio = mi ? 1000 : 0;
                return mi != 0u;
            }
            if (c == 2u) {
                int32_t sl = clamp(trk[ti].p[P_SLEN], 1, (int32_t)NSTEP);
                *lb = "PATLEN";
                fmt_int(val, sl);
                *unit = "S";
                *ratio = (sl - 1) * 1000 / (int32_t)(NSTEP - 1u);
                return sl != 16;
            }
            *lb = rt->undo_valid ? "CAP/UN" : "ARP>SQ";
            if (rt->last_cap) {
                fmt_int(val, rt->last_cap);
                str_cpy(val + str_len(val), "S", 2);
            } else {
                str_cpy(val, ARP_CAP_REPS[ac->cap_reps % 9u], 7);
            }
            *ratio = rt->undo_valid ? 1000 : 500;
            return rt->undo_valid != 0u;
        }
        if (c == 0u) { *lb = "RATCH"; fmt_int(val, ac->ratch_prob); *unit = "%"; *ratio = (int32_t)ac->ratch_prob * 10; return ac->ratch_prob > 0u; }
        if (c == 1u) { *lb = "OCT+";  fmt_int(val, ac->oct_prob);   *unit = "%"; *ratio = (int32_t)ac->oct_prob * 10;   return ac->oct_prob > 0u; }
        if (c == 2u) { *lb = "MUTAT"; fmt_int(val, ac->mutate);     *unit = "%"; *ratio = (int32_t)ac->mutate * 10;     return ac->mutate > 0u; }
        *lb = rt->undo_valid ? "CAP/UN" : "ARP>SQ";
        if (ac->euclid_k) {
            val[0] = 'E';
            fmt_int(val + 1, ac->euclid_k);
        } else if (rt->last_cap) {
            fmt_int(val, rt->last_cap);
            str_cpy(val + str_len(val), "S", 2);
        } else {
            str_cpy(val, ARP_CAP_REPS[ac->cap_reps % 9u], 7);
        }
        *ratio = rt->undo_valid ? 1000 : 500;
        return rt->undo_valid != 0u || ac->euclid_k > 0u || ac->cap_reps > 0u || ac->cap_mode > 0u;
    }

    if (g == GR_ARP_SEQ) {
        const ul_arp_cfg_t *ac = &ul_arp_cfg[ti];
        uint32_t ucnt = up_pat_count();
        uint32_t total_src = 1u + NPATTERNS + ucnt;
        if (c == 0u) {
            *lb = "SRC";
            if (ac->pat_src == 0u) str_cpy(val, "TRK", 7);
            else if (ac->pat_src <= NPATTERNS) {
                val[0] = 'P';
                if (ac->pat_src < 10u) { val[1] = '0'; val[2] = (char)('0' + ac->pat_src); val[3] = 0; }
                else { fmt_int(val + 1, ac->pat_src); }
            } else {
                uint32_t u = ac->pat_src - NPATTERNS;
                val[0] = 'U';
                if (u < 10u) { val[1] = '0'; val[2] = (char)('0' + u); val[3] = 0; }
                else { fmt_int(val + 1, (int32_t)u); }
            }
            *ratio = total_src > 1u ? (int32_t)(ac->pat_src % total_src) * 1000 / (int32_t)(total_src - 1u) : 0;
            return ac->pat_src > 0u;
        }
        if (c == 1u) {
            static const char *const R_NM[12] = {
                "LOW", "1ST", "C4", "LOW+S", "1ST+S", "C4+S",
                "LOW/C", "1ST/C", "C4/C", "LW+SC", "1S+SC", "C4+SC"
            };
            uint32_t ridx = (ac->root_mode % 3u) + ((ac->seq_flags & ARPSF_SCALE) ? 3u : 0u) +
                            ((ac->seq_flags & ARPSF_CONT) ? 6u : 0u);
            *lb = "ROOT";
            str_cpy(val, R_NM[ridx % 12u], 7);
            *ratio = (int32_t)ridx * 1000 / 11;
            return ridx != 0u;
        }
        if (c == 2u) {
            *lb = "OFST";
            fmt_int(val, ac->step_off);
            *ratio = ((int32_t)ac->step_off + 16) * 1000 / 32;
            return ac->step_off != 0;
        }
        *lb = "ENTR";
        fmt_int(val, ac->entropy);
        *unit = "%";
        *ratio = (int32_t)ac->entropy * 10;
        return ac->entropy > 0u;
    }

    if (g == GR_ARP_TAP) {
        const ul_arp_cfg_t *ac = &ul_arp_cfg[ti];
        const ul_arp_rt_t *rt = &ul_arp_rt[ti];
        if (c == 0u) {
            *lb = "DRIFT";
            fmt_int(val, ac->step_drift);
            *unit = "%";
            *ratio = (int32_t)ac->step_drift * 10;
            return ac->step_drift > 0u;
        }
        if (c == 1u) {
            *lb = "TAP";
            if (rt->tap_bpm) {
                fmt_int(val, rt->tap_bpm);
                *unit = "B";
                *ratio = clamp(((int32_t)rt->tap_bpm - 40) * 1000 / 200, 0, 1000);
                return 1;
            }
            str_cpy(val, "HIT >", 7);
            *ratio = 0;
            return 0;
        }
        if (c == 2u) {
            *lb = "SWING";
            fmt_int(val, trk[ti].p[P_ASWING]);
            *unit = "%";
            *ratio = clamp((int32_t)trk[ti].p[P_ASWING] * 10, 0, 1000);
            return trk[ti].p[P_ASWING] != 0;
        }
        *lb = "RESET";
        str_cpy(val, "ZERO", 7);
        *ratio = 0;
        return 0;
    }
    return 0;
}

static void ul_lote08_ui_knob(uint32_t g, uint32_t c, int32_t s)
{
    uint32_t ti = song.sel % NTRK;
    int32_t step = s > 0 ? 1 : -1;
    if (!s) return;

    if (g == GR_TS_MIX) {
        ts_trk_cfg_t *tc = &ts_cfg.trk[ti];
        if (c == 0u) tc->lyr_mode = (uint8_t)((tc->lyr_mode + TS_LYR_N + step) % TS_LYR_N);
        else if (c == 1u) tc->live_src = (uint8_t)((tc->live_src + 6u + step) % 6u);
        else if (c == 2u) tc->prt_mode = (uint8_t)((tc->prt_mode + TS_PRT_N + step) % TS_PRT_N);
        else {
            if (s > 0) {
                uint32_t w = ts_commit_to_steps(ti, 1u, tc->prt_mode);
                char b[16];
                fmt_int(b, (int32_t)w);
                str_cpy(b + str_len(b), " ADDED", 7);
                ui_say("SEQ MIX: ", b);
            } else if (ts_undo_commit(ti)) {
                ui_say("SEQ MIX: ", "UNDONE");
            }
        }
    } else if (g == GR_ARP_PRO) {
        ul_arp_cfg_t *ac = &ul_arp_cfg[ti];
        ul_arp_rt_t *rt = &ul_arp_rt[ti];
        uint32_t sub = rt->arp_sub_pg % 3u;
        if (sub == 1u) {
            if (c == 0u) ac->roam = (uint8_t)clamp((int32_t)ac->roam + s * 5, 0, 100);
            else if (c == 1u) ac->euclid_k = (uint8_t)clamp((int32_t)ac->euclid_k + s, 0, 16);
            else if (c == 2u) {
                uint32_t sl = (uint32_t)((int32_t)rt->snap_sel + 8 + step) & 7u;
                rt->snap_sel = (uint8_t)sl;
                if (ul_arp_snap_recall(ti, sl)) {
                    char msg[12] = "SNAP S1";
                    msg[6] = (char)('1' + sl);
                    ui_say("ARP ", msg);
                }
            } else {
                uint32_t sl = rt->snap_sel & 7u;
                char msg[12] = "SAVED S1";
                msg[7] = (char)('1' + sl);
                if (s > 0) {
                    ul_arp_snap_save(ti, sl);
                    ui_say("ARP ", msg);
                } else if (ul_arp_snap_recall(ti, sl)) {
                    msg[0] = 'L'; msg[1] = 'O'; msg[2] = 'A'; msg[3] = 'D'; msg[4] = ' ';
                    ui_say("ARP ", msg);
                }
            }
        } else if (sub == 2u) {
            if (c == 0u) {
                ac->cap_reps = (uint8_t)clamp((int32_t)(ac->cap_reps % 9u) + step, 0, 8);
            } else if (c == 1u) {
                ac->cap_mode = (uint8_t)((ac->cap_mode + (s > 0 ? 1 : 1)) & 1u);
            } else if (c == 2u) {
                trk[ti].p[P_SLEN] = (int16_t)clamp((int32_t)trk[ti].p[P_SLEN] + s, 1, (int32_t)NSTEP);
            } else {
                if (s > 0) {
                    uint32_t n = ul_arp_capture_to_seq_ex(ti, ul_arp_cfg_reps(ac), ac->cap_mode);
                    char b[16];
                    fmt_int(b, (int32_t)n);
                    str_cpy(b + str_len(b), " STEPS", 7);
                    ui_say("ARP -> SEQ ", b);
                } else if (ul_arp_undo_capture(ti)) {
                    ui_say("ARP -> SEQ ", "UNDONE");
                }
            }
        } else {
            if (c == 0u) ac->ratch_prob = (uint8_t)clamp((int32_t)ac->ratch_prob + s * 5, 0, 100);
            else if (c == 1u) ac->oct_prob = (uint8_t)clamp((int32_t)ac->oct_prob + s * 5, 0, 100);
            else if (c == 2u) ac->mutate = (uint8_t)clamp((int32_t)ac->mutate + s * 5, 0, 100);
            else {
                if (s > 0) {
                    uint32_t n = ul_arp_capture_to_seq_ex(ti, ul_arp_cfg_reps(ac), ac->cap_mode);
                    char b[16];
                    fmt_int(b, (int32_t)n);
                    str_cpy(b + str_len(b), " STEPS", 7);
                    ui_say("ARP -> SEQ ", b);
                } else if (ul_arp_undo_capture(ti)) {
                    ui_say("ARP -> SEQ ", "UNDONE");
                } else {
                    ac->euclid_k = (uint8_t)clamp((int32_t)ac->euclid_k + s, 0, 16);
                }
            }
        }
    } else if (g == GR_ARP_SEQ) {
        ul_arp_cfg_t *ac = &ul_arp_cfg[ti];
        uint32_t total_src = 1u + NPATTERNS + up_pat_count();
        if (c == 0u) {
            int32_t cur = (int32_t)ac->pat_src + s;
            if (cur < 0) cur = (int32_t)total_src - 1;
            if (cur >= (int32_t)total_src) cur = 0;
            ac->pat_src = (uint8_t)cur;
        } else if (c == 1u) {
            int32_t ridx = (int32_t)((ac->root_mode % 3u) + ((ac->seq_flags & ARPSF_SCALE) ? 3u : 0u) +
                                     ((ac->seq_flags & ARPSF_CONT) ? 6u : 0u));
            ridx = (ridx + 12 + (s > 0 ? 1 : -1)) % 12;
            ac->root_mode = (uint8_t)(ridx % 3);
            ac->seq_flags = (uint8_t)((ac->seq_flags & ~(ARPSF_SCALE | ARPSF_CONT)) |
                                      ((ridx >= 3 && (ridx % 6) >= 3) ? ARPSF_SCALE : 0u) |
                                      (ridx >= 6 ? ARPSF_CONT : 0u));
        } else if (c == 2u) {
            ac->step_off = (int8_t)clamp((int32_t)ac->step_off + s, -16, 16);
        } else {
            ac->entropy = (uint8_t)clamp((int32_t)ac->entropy + s * 5, 0, 100);
        }
    } else if (g == GR_ARP_TAP) {
        ul_arp_cfg_t *ac = &ul_arp_cfg[ti];
        ul_arp_rt_t *rt = &ul_arp_rt[ti];
        if (c == 0u) {
            ac->step_drift = (uint8_t)clamp((int32_t)ac->step_drift + s * 5, 0, 100);
        } else if (c == 1u) {
            ul_arp_rhythm_tap(&trk[ti]);
        } else if (c == 2u) {
            trk[ti].p[P_ASWING] = (int16_t)clamp((int32_t)trk[ti].p[P_ASWING] + s * 2, 0, 100);
        } else {
            ac->step_drift = 0u;
            ac->entropy = 0u;
            ac->step_off = 0;
            rt->drift_q8 = 0;
            rt->tap_bpm = 0u;
        }
    }
    ui.force = 1;
}

static void ul_lote08_ui_graph(uint32_t g, uint32_t c)
{
    uint32_t ti = song.sel % NTRK, i;
    const track_t *t = &trk[ti];
    int32_t h = (int32_t)graph_h();

    if (g == GR_ARP_PRO) {
        /* Circular 16-step Euclidean polygon + Ratch forks + Oct+ arcs + Mutate/Roam + 8 Snapshots */
        static const int16_t COS16[16] = {0, 98, 181, 237, 256, 237, 181, 98, 0, -98, -181, -237, -256, -237, -181, -98};
        static const int16_t SIN16[16] = {-256, -237, -181, -98, 0, 98, 181, 237, 256, 237, 181, 98, 0, -98, -181, -237};
        const ul_arp_cfg_t *ac = &ul_arp_cfg[ti];
        const ul_arp_rt_t *rt = &ul_arp_rt[ti];
        uint32_t ek = ac->euclid_k ? (uint32_t)ac->euclid_k : (t->p[P_AMODE] == AM_EUCLID ? 5u : 16u);
        uint32_t cur_s = t->nheld ? ((t->arp_idx - 1u) & 15u) : ((ui.frame / 3u) & 15u);
        int32_t cx = 54, cy = 22 + (h - 28) / 2;
        int32_t rad = clamp((h - 40) / 2, 22, 36);
        int32_t px[16], py[16], first_i = -1, prev_i = -1;
        char ebuf[12], mbuf[16];
        uint32_t sl = rt->snap_sel & 7u;

        /* Header: PRO/LK4/CAP pill + Euclid badge + Capture Copy/Mode pills + Active Snap badge */
        {
            uint32_t sub = rt->arp_sub_pg % 3u;
            uint32_t ri = ac->cap_reps % 9u;
            uint32_t mi = ac->cap_mode ? 1u : 0u;
            static const char *const SUB_NM[3] = {"PRO", "LK4", "CAP"};
            uint16_t scol = (sub == 0u) ? T_THEME : T_ACCENT;
            cv_rrect(8, 3, 38, 15, 3, scol, T_SURF);
            cv_text_in(8, 4, 38, &AF_S, SUB_NM[sub], T_INK, scol);
            str_cpy(ebuf, "E", sizeof ebuf);
            fmt_int(ebuf + 1, (int32_t)ek);
            str_cpy(ebuf + str_len(ebuf), "/16", sizeof ebuf - str_len(ebuf));
            cv_text_on(50, 4, &AF_S, ebuf, ac->euclid_k ? T_THEME : T_MID, T_SURF);
            cv_rrect(92, 3, 34, 15, 3, ri ? T_THEME : T_RAISE, T_SURF);
            cv_text_in(92, 4, 34, &AF_S, ARP_CAP_REPS[ri], ri ? T_INK : T_TEXT, ri ? T_THEME : T_RAISE);
            cv_rrect(129, 3, 34, 15, 3, mi ? T_ACCENT : T_RAISE, T_SURF);
            cv_text_in(129, 4, 34, &AF_S, ARP_CAP_MODE[mi], mi ? T_INK : T_TEXT, mi ? T_ACCENT : T_RAISE);
        }
        str_cpy(mbuf, "S", sizeof mbuf);
        mbuf[1] = (char)('1' + sl);
        mbuf[2] = ul_arp_snap[ti][sl].valid ? '*' : ' ';
        mbuf[3] = 0;
        cv_rrect(192, 3, 40, 15, 3, ul_arp_snap[ti][sl].valid ? T_ACCENT : T_RAISE, T_SURF);
        cv_text_in(192, 4, 40, &AF_S, mbuf, ul_arp_snap[ti][sl].valid ? T_INK : T_TEXT,
                   ul_arp_snap[ti][sl].valid ? T_ACCENT : T_RAISE);

        /* Left: 16-step Euclidean polygon */
        for (i = 0; i < 16u; i++) {
            px[i] = cx + (rad * COS16[i]) / 256;
            py[i] = cy + (rad * SIN16[i]) / 256;
        }
        for (i = 0; i < 16u; i++) {
            if (ul_arp_euclid_hit(i, ek, 16u)) {
                if (first_i < 0) first_i = (int32_t)i;
                if (prev_i >= 0) cv_line(px[prev_i], py[prev_i], px[i], py[i], ac->euclid_k ? c : T_MID);
                prev_i = (int32_t)i;
            }
        }
        if (first_i >= 0 && prev_i >= 0 && first_i != prev_i)
            cv_line(px[prev_i], py[prev_i], px[first_i], py[first_i], ac->euclid_k ? c : T_MID);
        for (i = 0; i < 16u; i++) {
            int hit = ul_arp_euclid_hit(i, ek, 16u);
            int cur = (i == cur_s);
            if (cur) cv_rect(px[i] - 2, py[i] - 2, 5, 5, T_ACCENT);
            else if (hit) cv_rect(px[i] - 1, py[i] - 1, 3, 3, c);
            else cv_rect(px[i], py[i], 2, 2, T_DIM);
        }
        cv_text_in(cx - 14, cy - 7, 28, &AF_S, ac->euclid_k ? ebuf : "ALL", T_TEXT, T_SURF);

        /* Right: 4 Pedagogical Effect Meters (RATCH forks, OCT+ arcs, MUTAT, ROAM) */
        {
            static const char *const ML[4] = {"RTC", "OCT", "MUT", "ROM"};
            uint8_t mv[4] = {ac->ratch_prob, ac->oct_prob, ac->mutate, ac->roam};
            int32_t ry0 = (h >= 115) ? 22 : 20;
            int32_t rstep = (h >= 140) ? 20 : (h >= 115) ? 16 : 13;
            for (i = 0; i < 4u; i++) {
                int32_t ry = ry0 + (int32_t)i * rstep;
                int32_t mw = (mv[i] * 58) / 100;
                uint16_t mcol = (i == 3u && mv[i]) ? T_ACCENT : (mv[i] ? c : T_DIM);
                cv_text_on(104, ry, &AF_S, ML[i], mv[i] ? T_TEXT : T_MID, T_SURF);
                cv_rect(134, ry + 3, 58, 6, T_RAISE);
                if (mw > 0) cv_rect(134, ry + 3, mw, 6, mcol);
                if (i == 0u) {
                    /* Ratch split fork diagram */
                    cv_line(198, ry + 7, 206, ry + 7, mv[0] ? T_ACCENT : T_DIM);
                    cv_line(206, ry + 7, 214, ry + 2, mv[0] ? T_ACCENT : T_DIM);
                    cv_line(206, ry + 7, 214, ry + 11, mv[0] ? T_ACCENT : T_DIM);
                } else if (i == 1u) {
                    /* Oct+ jump arc */
                    cv_line(198, ry + 10, 206, ry + 2, mv[1] ? T_THEME : T_DIM);
                    cv_line(206, ry + 2, 214, ry + 7, mv[1] ? T_THEME : T_DIM);
                } else if (i == 3u && rt->roam_oct) {
                    char ob[6];
                    ob[0] = rt->roam_oct > 0 ? '+' : '-';
                    ob[1] = (char)('0' + (rt->roam_oct > 0 ? rt->roam_oct : -rt->roam_oct));
                    ob[2] = 'O'; ob[3] = 0;
                    cv_text_on(196, ry, &AF_S, ob, T_ACCENT, T_SURF);
                } else {
                    fmt_int(mbuf, (int32_t)mv[i]);
                    cv_text_r(232, ry, &AF_S, mbuf, mv[i] ? T_TEXT : T_MID, T_SURF);
                }
            }
        }

        /* Bottom right: SV button + 8 Instant Arp Snapshot pills */
        {
            int32_t sy = h - 19;
            cv_rrect(104, sy, 22, 15, 3, T_RAISE, T_SURF);
            cv_text_in(104, sy + 1, 22, &AF_S, "SV", T_TEXT, T_RAISE);
            for (i = 0; i < UL_ARP_SNAP_N; i++) {
                int32_t sx = 128 + (int32_t)i * 13;
                int sel = (i == sl), val_ok = ul_arp_snap[ti][i].valid != 0u;
                uint16_t scol = sel ? T_ACCENT : (val_ok ? T_THEME : T_RAISE);
                char num[2] = {(char)('1' + i), 0};
                cv_rrect(sx, sy, 12, 15, 2, scol, T_SURF);
                cv_text_in(sx, sy + 1, 12, &AF_S, num, (sel || val_ok) ? T_INK : T_TEXT, scol);
            }
        }
        return;
    }

    if (g == GR_ARP_SEQ) {
        const ul_arp_cfg_t *ac = &ul_arp_cfg[ti];
        const ul_arp_rt_t *rt = &ul_arp_rt[ti];
        static const char *const RNM[3] = {"LOW", "1ST", "C4"};
        int32_t top = 24, bot = h - 20;
        char hdr[28], sname[14], foot[32];
        ul_seqarp_step_t tmp;
        sname[0] = 0;
        ul_arp_pat_read_step(t, ac, 0u, &tmp, sname);
        str_cpy(hdr, "SEQ ", 5);
        str_cpy(hdr + 4, sname[0] ? sname : "TRK", 12);
        cv_text_on(8, 4, &AF_S, hdr, T_TRK(ti), T_SURF);

        /* Root Anchor + Scale + Cont/Sync pills */
        cv_rrect(126, 3, 34, 15, 3, T_THEME, T_SURF);
        cv_text_in(126, 4, 34, &AF_S, RNM[ac->root_mode % 3u], T_INK, T_THEME);
        cv_rrect(163, 3, 34, 15, 3, (ac->seq_flags & ARPSF_SCALE) ? T_ACCENT : T_RAISE, T_SURF);
        cv_text_in(163, 4, 34, &AF_S, (ac->seq_flags & ARPSF_SCALE) ? "+SCL" : "RAW",
                   (ac->seq_flags & ARPSF_SCALE) ? T_INK : T_TEXT, (ac->seq_flags & ARPSF_SCALE) ? T_ACCENT : T_RAISE);
        cv_rrect(200, 3, 32, 15, 3, (ac->seq_flags & ARPSF_CONT) ? T_THEME : T_RAISE, T_SURF);
        cv_text_in(200, 4, 32, &AF_S, (ac->seq_flags & ARPSF_CONT) ? "CNT" : "SYN",
                   (ac->seq_flags & ARPSF_CONT) ? T_INK : T_TEXT, (ac->seq_flags & ARPSF_CONT) ? T_THEME : T_RAISE);

        /* Multi-note chord / poly step lane with OFST start marker */
        uint32_t plen = ul_arp_pat_len(t, ac);
        if (!plen) plen = 16u;
        uint32_t show_n = plen > 16u ? 16u : plen;
        uint32_t cur_s = (t->p[P_AMODE] == AM_SEQARP && t->nheld)
                       ? (rt->seq_step ? (rt->seq_step - 1u) % show_n : 0u)
                       : ((ui.frame / 4u) % show_n);
        int32_t off = (int32_t)ac->step_off % (int32_t)plen;
        if (off < 0) off += (int32_t)plen;
        int step_empty = 0;
        if (ac->pat_src == 0u) {
            uint32_t k, any_n = 0u;
            for (k = 0; k < plen; k++) {
                ul_seqarp_step_t chk;
                ul_arp_pat_read_step(t, ac, k, &chk, 0);
                if (chk.time == ST_NOTE && chk.n > 0u) { any_n = 1u; break; }
            }
            if (!any_n) step_empty = 1;
        }
        cv_rect(8, top - 3, 14, 2, T_ACCENT);
        for (i = 0; i < show_n; i++) {
            int32_t bx = 10 + (int32_t)i * 14;
            uint32_t si = (i + (uint32_t)off) % plen;
            ul_seqarp_step_t ps;
            ul_arp_pat_read_step(t, ac, si, &ps, 0);
            int is_cur = (i == cur_s);
            if (ps.time == ST_TIE) {
                cv_rect(bx, (top + bot) / 2 - 2, 10, 4, is_cur ? T_ACCENT : T_MID);
            } else if (ps.time != ST_NOTE || ps.n == 0u) {
                cv_rect(bx, bot - 2, 10, 2, is_cur ? T_ACCENT : T_DIM);
            } else {
                uint32_t k;
                for (k = 0; k < ps.n && k < 4u; k++) {
                    int32_t nt = clamp((int32_t)ps.notes[k] + (t->p[P_AMODE] == AM_SEQARP ? rt->seq_last_trans : 0), 24, 108);
                    int32_t py = clamp(bot - 6 - ((nt - 36) * (bot - top - 6) / 48), top, bot - 6);
                    uint16_t col = is_cur ? T_ACCENT : (k == 0u ? T_TRK(ti) : T_THEME);
                    cv_rect(bx, py, 10, 5, col);
                    if (ps.slide && k == 0u && i + 1u < show_n)
                        cv_line(bx + 10, py + 2, bx + 14, py - 2 > top ? py - 2 : top, T_TEXT);
                }
            }
        }
        if (step_empty) {
            int32_t cy = (top + bot) / 2 - 10;
            cv_rrect(24, cy, 192, 20, 4, T_BG, T_SURF);
            cv_frame(24, cy, 192, 20, T_THEME);
            cv_text_in(24, cy + 4, 192, &AF_S, "STEP EMPTY -> HELD", T_THEME, T_BG);
        }

        /* Footer: OFST + Transpose + ENTR % */
        if (step_empty) {
            str_cpy(foot, "EMPTY: PLAYS HELD", sizeof foot);
            cv_text_on(8, h - 15, &AF_S, foot, T_THEME, T_SURF);
        } else {
            str_cpy(foot, "OFS ", sizeof foot);
            fmt_int(foot + 4, (int32_t)ac->step_off);
            if (t->p[P_AMODE] == AM_SEQARP && rt->seq_root_note) {
                str_cpy(foot + str_len(foot), "  ", sizeof foot - str_len(foot));
                if (rt->seq_last_trans >= 0) str_cpy(foot + str_len(foot), "+", sizeof foot - str_len(foot));
                fmt_int(foot + str_len(foot), rt->seq_last_trans);
                str_cpy(foot + str_len(foot), "st", sizeof foot - str_len(foot));
            }
            cv_text_on(8, h - 15, &AF_S, foot, T_MID, T_SURF);
        }

        str_cpy(foot, "ENT ", sizeof foot);
        fmt_int(foot + 4, (int32_t)ac->entropy);
        str_cpy(foot + str_len(foot), "%", sizeof foot - str_len(foot));
        cv_text_r(232, h - 15, &AF_S, foot, ac->entropy ? T_ACCENT : T_MID, T_SURF);
        return;
    }

    if (g == GR_ARP_TAP) {
        const ul_arp_cfg_t *ac = &ul_arp_cfg[ti];
        ul_arp_rt_t *rt = &ul_arp_rt[ti];
        uint32_t rate = (uint32_t)clamp(t->p[P_ARATE], 0, (int32_t)NELEM(N_DIV) - 1);
        uint32_t eff_bpm = rt->tap_bpm ? (uint32_t)rt->tap_bpm : (uint32_t)clamp(song.g[G_BPM], 40, 240);
        int32_t mid = (h + 6) / 2;
        int32_t px0 = 54, py0 = 23, plen = clamp(mid - 20, 20, 38);
        uint32_t ph = (uint32_t)(((fm1_ms + ui.frame * 16u) * eff_bpm / 60u) % 2000u);
        int32_t dx = (ph < 1000u) ? ((int32_t)ph - 500) * 26 / 500 : (1500 - (int32_t)ph) * 26 / 500;
        int32_t dy = plen - (dx * dx) / (2 * plen);
        int near_center = (dx >= -4 && dx <= 4);
        int flash = (rt->tap_flash > 0u);
        uint16_t bob_col = (flash || near_center) ? T_ACCENT : T_THEME;
        char hdr[32], sub[32];

        if (rt->tap_flash > 0u) rt->tap_flash--;
        str_cpy(hdr, "TAP ", sizeof hdr);
        fmt_int(hdr + 4, (int32_t)eff_bpm);
        str_cpy(hdr + str_len(hdr), "B ", sizeof hdr - str_len(hdr));
        str_cpy(hdr + str_len(hdr), N_DIV[rate], sizeof hdr - str_len(hdr));
        cv_text_on(8, 4, &AF_S, hdr, T_THEME, T_SURF);
        cv_text_r(232, 4, &AF_S, rt->tap_bpm ? "TAP LOCK" : "FREE CLK", rt->tap_bpm ? T_ACCENT : T_MID, T_SURF);

        /* Swinging Tap BPM Pendulum */
        cv_rect(px0 - 22, py0 + plen - 2, 3, 3, T_RAISE);
        cv_rect(px0 + 20, py0 + plen - 2, 3, 3, T_RAISE);
        cv_line_t(px0, py0, px0 + dx, py0 + dy, T_TEXT, 2);
        cv_rect(px0 - 2, py0 - 2, 5, 5, T_MID);
        cv_rrect(px0 + dx - 5, py0 + dy - 5, 10, 10, -5, bob_col, T_SURF);

        /* Beat-Tap Pulse Ledger (B1..B4) + Tap Hit badge */
        {
            uint32_t act_b = (rt->tap_cnt ? (rt->tap_cnt - 1u) : (t->arp_idx >> 2)) & 3u;
            for (i = 0; i < 4u; i++) {
                int32_t bx = 112 + (int32_t)i * 30;
                char btxt[3] = {'B', (char)('1' + i), 0};
                uint16_t bcol = (i == act_b) ? T_ACCENT : T_RAISE;
                cv_rrect(bx, 24, 27, 17, 3, bcol, T_SURF);
                cv_text_in(bx, 25, 27, &AF_S, btxt, (i == act_b) ? T_INK : T_TEXT, bcol);
            }
            cv_rrect(112, 45, 56, 15, 3, flash ? T_ACCENT : T_RAISE, T_SURF);
            cv_text_in(112, 46, 56, &AF_S, flash ? "TAP HIT" : "HIT TAP", flash ? T_INK : T_TEXT, flash ? T_ACCENT : T_RAISE);
            cv_text_r(232, 46, &AF_S, N_DIV[rate], T_TEXT, T_SURF);
        }

        /* Bottom Half: DRIFT % timing-jitter scatter envelope around 16 step ticks */
        {
            int32_t env_mid = (mid + 8 + h - 18) / 2;
            int32_t ew = ((int32_t)ac->step_drift * 5) / 100;
            cv_rect(12, env_mid, 216, 1, T_DIM);
            for (i = 0; i < 16u; i++) {
                int32_t gx = 18 + (int32_t)i * 13;
                uint32_t hsh = (i * 73u + 19u) & 15u;
                int32_t jit = (((int32_t)hsh - 8) * (int32_t)ac->step_drift) / 140;
                int32_t px = clamp(gx + jit, 10, 228);
                if (ew > 0) cv_rect(gx - ew, env_mid - 7, ew * 2 + 1, 14, T_RAISE);
                cv_rect(gx, env_mid - 9, 1, 18, T_MID);
                cv_rect(px - 1, env_mid - 6, 3, 12, ac->step_drift ? T_ACCENT : c);
            }
        }

        str_cpy(sub, "DRIFT ", sizeof sub);
        fmt_int(sub + 6, (int32_t)ac->step_drift);
        str_cpy(sub + str_len(sub), "%  |  SWG ", sizeof sub - str_len(sub));
        fmt_int(sub + str_len(sub), t->p[P_ASWING]);
        str_cpy(sub + str_len(sub), "%", sizeof sub - str_len(sub));
        cv_text_on(8, h - 15, &AF_S, sub, ac->step_drift ? T_ACCENT : T_MID, T_SURF);
        return;
    }

    if (g == GR_TS_MIX) {
        const ts_trk_cfg_t *tc = &ts_cfg.trk[ti];
        const ts_trk_run_t *tr = &ts_run[ti];
        char hdr[28];
        str_cpy(hdr, "SKIFF + ", 9);
        str_cpy(hdr + str_len(hdr), TS_ENG_NAMES[tc->mode % TS_ENG_COUNT], 8);
        str_cpy(hdr + str_len(hdr), " [", 3);
        str_cpy(hdr + str_len(hdr), TS_LYR_NAMES[tc->lyr_mode % TS_LYR_N], 6);
        str_cpy(hdr + str_len(hdr), "]", 2);
        cv_text(8, 2, &AF_S, hdr, T_TRK(ti));

        /* Row 1 (top): Skiff base 16 steps */
        cv_text(8, 20, &AF_S, "SKF", T_MID);
        for (i = 0; i < 16u; i++) {
            int32_t bx = 36 + (int32_t)i * 12;
            uint32_t si = (ui.bank * 16u + i) % NSTEP;
            int has = (t->step[si].time == ST_NOTE);
            int cur = song.playing && (t->seq_idx == si);
            cv_rrect(bx, has ? 18 : 24, 9, has ? 14 : 6, 2, cur ? T_TEXT : (has ? T_TRK(ti) : T_DIM), T_SURF);
        }

        /* Row 2 (mid): Live Key Guide notes */
        cv_text(8, 44, &AF_S, "KEY", T_MID);
        for (i = 0; i < 8u; i++) {
            int32_t bx = 36 + (int32_t)i * 24;
            int on = i < tr->live_cnt && tr->live_notes[i];
            cv_rrect(bx, 44, 18, 10, 2, on ? T_ACCENT : T_DIM, T_SURF);
        }

        /* Row 3 (bot): Tessera Layer / Commit action pills */
        {
            int32_t lw = ul_view_wide() ? 228 : 186;
            int32_t bw = (lw - 42) / 2;
            cv_text(8, h - 18, &AF_S, tc->mode ? "GEN" : "OFF", tc->mode ? T_THEME : T_DIM);
            cv_rrect(36, h - 22, bw, 18, 4, tc->mode ? T_ACCENT : T_SURF, T_BG);
            cv_frame(36, h - 22, bw, 18, tc->mode ? T_ACCENT : T_DIM);
            cv_text_on(42, h - 17, &AF_S, "ADD>SQ", tc->mode ? T_BG : T_TEXT, tc->mode ? T_ACCENT : T_SURF);
            cv_rrect(42 + bw, h - 22, bw, 18, 4, tr->undo_valid ? T_THEME : T_SURF, T_BG);
            cv_frame(42 + bw, h - 22, bw, 18, tr->undo_valid ? T_THEME : T_DIM);
            cv_text_on(48 + bw, h - 17, &AF_S, tr->undo_valid ? "UNDO CMMT" : "UNDO (--)",
                       tr->undo_valid ? T_BG : T_MID, tr->undo_valid ? T_THEME : T_SURF);
        }
    }
    (void)c;
}

static int ul_arp_ui_key(uint32_t g, uint32_t btn)
{
    uint32_t ti = song.sel % NTRK;
    ul_arp_rt_t *rt = &ul_arp_rt[ti];
    if (g == GR_ARP_PRO) {
        if (btn == B_OCTUP) {
            rt->arp_sub_pg = (uint8_t)((rt->arp_sub_pg + 1u) % 3u);
            ui.force = 1;
            return 1;
        }
        if (btn == B_OCTDN) {
            uint32_t sl = rt->snap_sel & 7u;
            char msg[12] = "SAVED S1";
            msg[7] = (char)('1' + sl);
            ul_arp_snap_save(ti, sl);
            ui_say("ARP ", msg);
            ui.force = 1;
            return 1;
        }
    } else if (g == GR_ARP_TAP && btn == B_OCTUP) {
        ul_arp_rhythm_tap(&trk[ti]);
        ui.force = 1;
        return 1;
    }
    return 0;
}

static int ul_arp_ui_touch(uint32_t g, int32_t kind, int32_t gx, int32_t gy, int32_t gw, int32_t gh)
{
    uint32_t ti = song.sel % NTRK;
    ul_arp_rt_t *rt = &ul_arp_rt[ti];
    if (g != GR_ARP_PRO && g != GR_ARP_TAP && g != GR_TS_MIX) return 0;
    if (kind != 0 /* UL_TOUCH_DOWN */) return 1;
    (void)gw;
    if (g == GR_TS_MIX) {
        const ts_trk_cfg_t *tc = &ts_cfg.trk[ti];
        int32_t lw = ul_view_wide() ? 228 : 186;
        int32_t bw = (lw - 42) / 2;
        if (gy >= gh - 26 && gy <= gh) {
            if (gx >= 36 && gx < 36 + bw) {
                uint32_t w = ts_commit_to_steps(ti, 1u, tc->prt_mode);
                char b[16];
                fmt_int(b, (int32_t)w);
                str_cpy(b + str_len(b), " ADDED", 7);
                ui_say("SEQ MIX: ", b);
                ui.force = 1;
                return 1;
            }
            if (gx >= 42 + bw && gx <= 44 + lw && ts_undo_commit(ti)) {
                ui_say("SEQ MIX: ", "UNDONE");
                ui.force = 1;
                return 1;
            }
        }
        return 0;
    }
    if (g == GR_ARP_PRO) {
        ul_arp_cfg_t *ac = &ul_arp_cfg[ti];
        if (gx >= 6 && gx <= 50 && gy >= 0 && gy <= 22) {
            rt->arp_sub_pg = (uint8_t)((rt->arp_sub_pg + 1u) % 3u);
            ui.force = 1;
            return 1;
        }
        if (gx >= 90 && gx <= 126 && gy >= 0 && gy <= 22) {
            ac->cap_reps = (uint8_t)((ac->cap_reps + 1u) % 9u);
            ui.force = 1;
            return 1;
        }
        if (gx >= 127 && gx <= 165 && gy >= 0 && gy <= 22) {
            ac->cap_mode ^= 1u;
            ui.force = 1;
            return 1;
        }
        if (gy >= gh - 24) {
            if (gx >= 100 && gx <= 126) {
                uint32_t sl = rt->snap_sel & 7u;
                char msg[12] = "SAVED S1";
                msg[7] = (char)('1' + sl);
                ul_arp_snap_save(ti, sl);
                ui_say("ARP ", msg);
                ui.force = 1;
                return 1;
            }
            if (gx >= 127 && gx <= 234) {
                uint32_t sl = (uint32_t)clamp((gx - 128) / 13, 0, (int32_t)UL_ARP_SNAP_N - 1);
                rt->snap_sel = (uint8_t)sl;
                if (ul_arp_snap_recall(ti, sl)) {
                    char msg[12] = "SNAP S1";
                    msg[6] = (char)('1' + sl);
                    ui_say("ARP ", msg);
                } else {
                    char msg[12] = "SAVED S1";
                    msg[7] = (char)('1' + sl);
                    ul_arp_snap_save(ti, sl);
                    ui_say("ARP ", msg);
                }
                ui.force = 1;
                return 1;
            }
        }
    } else if (g == GR_ARP_TAP) {
        if (gy <= (gh / 2) + 8) {
            ul_arp_rhythm_tap(&trk[ti]);
            ui.force = 1;
            return 1;
        }
    }
    return 0;
}

#endif /* UNLEASHED_UL_SEQ_ARP_UI_C */
