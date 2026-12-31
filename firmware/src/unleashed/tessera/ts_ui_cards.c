/* SPDX-License-Identifier: GPL-3.0-only */
/* Tessera card labels & knob handlers — extracted from ts_ui.c (Ola R8 unity-build split). */

static int ts_ui_card(uint32_t g, uint32_t c, const char **lb, char *val, const char **unit, int32_t *ratio)
{
    uint32_t ti = song.sel % NTRK;
    const ts_trk_cfg_t *tc = &ts_cfg.trk[ti];
    ts_ensure_defaults();
    *unit = "";
    *ratio = 0;

    switch (g) {
    case GR_TS_GEN:
        if (ts_ui_sublayer) {
            if (c == 0u) {
                uint8_t bo = tc->base_oct ? (uint8_t)clamp((int32_t)tc->base_oct, 1, 6) : 4u;
                *lb = "OCT";
                fmt_int(val, bo);
                *ratio = (int32_t)(bo - 1) * 1000 / 5;
                return bo != 4u;
            }
            if (c == 1u) {
                uint8_t sp = tc->oct_span ? (uint8_t)clamp((int32_t)tc->oct_span, 1, 4) : 2u;
                *lb = "SPAN";
                fmt_int(val, sp);
                *ratio = (int32_t)(sp - 1) * 1000 / 3;
                return sp != 2u;
            }
            if (c == 2u) {
                switch (tc->mode) {
                case TS_ENG_TURING:  *lb = "TSPAN"; fmt_int(val, clamp(tc->tur_span, 1, 4)); *ratio = (clamp(tc->tur_span, 1, 4) - 1) * 333; return 1;
                case TS_ENG_EUCLID:  *lb = "ROT";   fmt_int(val, tc->euc_rot); *ratio = (int32_t)tc->euc_rot * 1000 / 31; return tc->euc_rot > 0;
                case TS_ENG_MARKOV:  *lb = "MSPAN"; fmt_int(val, clamp(tc->mkv_span, 1, 4)); *ratio = (clamp(tc->mkv_span, 1, 4) - 1) * 333; return 1;
                case TS_ENG_MORPH:   *lb = "PAT A"; fmt_int(val, tc->mrp_a & 7u); *ratio = (int32_t)(tc->mrp_a & 7u) * 1000 / 7; return 1;
                case TS_ENG_ATLAS:   *lb = "MAP Y"; fmt_int(val, tc->grd_y); *ratio = (int32_t)tc->grd_y * 1000 / 255; return 1;
                case TS_ENG_BOUNCE:  *lb = "ANGLE"; fmt_int(val, tc->bnc_angle); *ratio = (int32_t)tc->bnc_angle * 1000 / 85; return 1;
                case TS_ENG_AWAKE:   *lb = "LEN B"; fmt_int(val, tc->awk_lenb); *ratio = (int32_t)tc->awk_lenb * 1000 / 16; return 1;
                case TS_ENG_POLY:    *lb = "DIV 2"; fmt_int(val, tc->poly_div[1]); *ratio = (int32_t)tc->poly_div[1] * 1000 / 16; return 1;
                case TS_ENG_QUAD:    *lb = "QCOL";  fmt_int(val, ts_cfg.qcol[ti] & 3u); *ratio = (int32_t)(ts_cfg.qcol[ti] & 3u) * 333; return ts_cfg.qcol[ti] != 0u;
                case TS_ENG_CONSTEL: *lb = "AUTO";  str_cpy(val, tc->cs_auto ? "ON" : "OFF", 7); *ratio = tc->cs_auto ? 1000 : 0; return tc->cs_auto != 0u;
                case TS_ENG_SERIES:  *lb = "LOOP";  if (!tc->sr_loop) str_cpy(val, "FREE", 7); else fmt_int(val, tc->sr_loop); *ratio = (int32_t)tc->sr_loop * 1000 / 16; return tc->sr_loop > 0u;
                case TS_ENG_CHORD:   *lb = "CHOCT"; fmt_int(val, tc->ch_oct); *ratio = (tc->ch_oct + 2) * 250; return tc->ch_oct != 0;
                case TS_ENG_ANSWER: { static const char *const AO[3] = {"FWD", "REV", "ROT"}; *lb = "ORDER"; str_cpy(val, AO[tc->an_order % 3u], 7); *ratio = (int32_t)(tc->an_order % 3u) * 500; return tc->an_order > 0u; }
                default: { static const char *const PRT[TS_PRT_N] = {"OVR", "ADD", "APPND"}; *lb = "CMTMD"; str_cpy(val, PRT[tc->prt_mode % TS_PRT_N], 7); *ratio = (int32_t)tc->prt_mode * 500; return tc->prt_mode != 0u; }
                }
            }
            switch (tc->mode) {
            case TS_ENG_TURING:  *lb = "LEN";   fmt_int(val, tc->tur_len); *ratio = (int32_t)tc->tur_len * 1000 / 16; return 1;
            case TS_ENG_EUCLID:  *lb = "PULSE"; fmt_int(val, tc->euc_pulses); *ratio = (int32_t)tc->euc_pulses * 1000 / 32; return 1;
            case TS_ENG_MARKOV:  *lb = "LEAP";  fmt_int(val, tc->mkv_leap); *ratio = (int32_t)tc->mkv_leap * 1000 / 7; return 1;
            case TS_ENG_MORPH:   *lb = "PAT B"; fmt_int(val, tc->mrp_b & 7u); *ratio = (int32_t)(tc->mrp_b & 7u) * 1000 / 7; return 1;
            case TS_ENG_ATLAS:   *lb = "CHAOS"; fmt_int(val, tc->grd_chaos); *unit = "%"; *ratio = (int32_t)tc->grd_chaos * 10; return tc->grd_chaos > 0u;
            case TS_ENG_BOUNCE:  *lb = tc->bnc_balls == 5u ? "FALL" : "BALLS"; fmt_int(val, tc->bnc_balls); *ratio = (int32_t)tc->bnc_balls * 200; return 1;
            case TS_ENG_AWAKE:   *lb = "LEN A"; fmt_int(val, tc->awk_lena); *ratio = (int32_t)tc->awk_lena * 1000 / 16; return 1;
            case TS_ENG_POLY:    *lb = "DIV 3"; fmt_int(val, tc->poly_div[2]); *ratio = (int32_t)tc->poly_div[2] * 1000 / 16; return 1;
            case TS_ENG_QUAD:    { static const char *const QR[3] = {"WIDE", "1OCT", "LOW"}; *lb = "RANGE"; str_cpy(val, QR[tc->qd_range % 3u], 7); *ratio = (int32_t)(tc->qd_range % 3u) * 500; return tc->qd_range > 0u; }
            case TS_ENG_CONSTEL: *lb = "LOCK";  str_cpy(val, tc->cs_lock ? "ON" : "OFF", 7); *ratio = tc->cs_lock ? 1000 : 0; return tc->cs_lock != 0u;
            case TS_ENG_SERIES:  *lb = "INTV";  fmt_int(val, tc->sr_intv); *ratio = (int32_t)tc->sr_intv * 1000 / 7; return 1;
            case TS_ENG_CHORD:   { static const char *const SD[3] = {"DOWN", "UP", "ALT"}; *lb = "S DIR"; str_cpy(val, SD[tc->ch_sdir % 3u], 7); *ratio = (int32_t)(tc->ch_sdir % 3u) * 500; return tc->ch_sdir > 0u; }
            case TS_ENG_ANSWER:  *lb = "SHIFT"; fmt_int(val, tc->an_shift); *unit = "st"; *ratio = (int32_t)tc->an_shift * 1000 / 24; return tc->an_shift > 0u;
            default:             *lb = "GUIDE"; if (!tc->live_src) str_cpy(val, "OWN", 7); else if (tc->live_src <= NTRK) { val[0] = 'T'; fmt_int(val + 1, tc->live_src); } else str_cpy(val, "ANY", 7); *ratio = (int32_t)tc->live_src * 200; return tc->live_src > 0u;
            }
        }
        if (c == 0u) {
            *lb = "MODE";
            str_cpy(val, TS_ENG_NAMES[tc->mode % TS_ENG_COUNT], 7);
            *ratio = (int32_t)tc->mode * 1000 / (TS_ENG_COUNT - 1u);
            return tc->mode != 0u;
        }
        if (c == 1u) {
            *lb = "SEED";
            fmt_int(val, tc->seed);
            *ratio = (int32_t)(tc->seed % 1000u);
            return tc->mode != 0u;
        }
        if (c == 2u) {
            int32_t v = 0, mx = 100;
            switch (tc->mode) {
            case TS_ENG_TURING:  *lb = "LEN";   v = tc->tur_len; mx = 16; break;
            case TS_ENG_EUCLID:  *lb = "STEPS"; v = tc->euc_steps; mx = 32; break;
            case TS_ENG_MARKOV:  *lb = "LEAP";  v = tc->mkv_leap; mx = 7; break;
            case TS_ENG_MORPH:   *lb = "POS";   v = tc->mrp_pos; mx = 100; *unit = "%"; break;
            case TS_ENG_ATLAS:   *lb = "MAP X"; v = tc->grd_x; mx = 255; break;
            case TS_ENG_BOUNCE:  *lb = "SPEED"; v = tc->bnc_speed; mx = 32; break;
            case TS_ENG_AWAKE:   *lb = "LEN A"; v = tc->awk_lena; mx = 16; break;
            case TS_ENG_POLY:    *lb = "SPAN";  v = clamp(tc->poly_span, 1, 4); mx = 4; break;
            case TS_ENG_QUAD:    *lb = "DIR";   v = tc->qd_dir; mx = 4; break;
            case TS_ENG_CONSTEL: *lb = "SIZE";  v = tc->cs_size; mx = 7; break;
            case TS_ENG_SERIES:  *lb = "START"; v = tc->sr_start; mx = 64; break;
            case TS_ENG_CHORD:   *lb = "PROG";  v = tc->ch_prog % 8u; mx = 7; break;
            case TS_ENG_ANSWER:  *lb = "STYLE"; v = tc->an_mode; mx = 1; break;
            default:             *lb = "PARAM"; v = 0; mx = 100; break;
            }
            if (tc->mode == TS_ENG_ANSWER) {
                str_cpy(val, tc->an_mode ? "BEND" : "REPLY", 7);
            } else {
                fmt_int(val, v);
            }
            *ratio = v * 1000 / (mx ? mx : 1);
            return tc->mode != 0u;
        }
        {
            int32_t v = 0, mx = 100;
            switch (tc->mode) {
            case TS_ENG_TURING:  *lb = "PROB";  v = tc->tur_prob; mx = 100; *unit = "%"; break;
            case TS_ENG_EUCLID:  *lb = "PULSE"; v = tc->euc_pulses; mx = 32; break;
            case TS_ENG_MARKOV:  *lb = "DENS";  v = tc->mkv_dens; mx = 100; *unit = "%"; break;
            case TS_ENG_MORPH:   *lb = "SPAN";  v = clamp(tc->mrp_span, 1, 4); mx = 4; break;
            case TS_ENG_ATLAS:   *lb = "DENS";  v = tc->grd_dens; mx = 100; *unit = "%"; break;
            case TS_ENG_BOUNCE:  *lb = tc->bnc_balls == 5u ? "FALL" : "BALLS"; v = tc->bnc_balls; mx = 5; break;
            case TS_ENG_AWAKE:   *lb = "PROB";  v = tc->awk_prob; mx = 100; *unit = "%"; break;
            case TS_ENG_POLY:    *lb = "DIV 1"; v = tc->poly_div[0]; mx = 16; break;
            case TS_ENG_QUAD:    *lb = "PROB";  v = tc->qd_prob; mx = 100; *unit = "%"; break;
            case TS_ENG_CONSTEL: *lb = "DENS";  v = tc->cs_dens; mx = 100; *unit = "%"; break;
            case TS_ENG_SERIES:  *lb = "INTV";  v = tc->sr_intv; mx = 7; break;
            case TS_ENG_CHORD:   *lb = "BRETH"; v = tc->ch_breath; mx = 8; break;
            case TS_ENG_ANSWER:  *lb = "VARY";  v = tc->an_vary; mx = 100; *unit = "%"; break;
            default:             *lb = "DENS";  v = 0; mx = 100; break;
            }
            fmt_int(val, v);
            *ratio = v * 1000 / (mx ? mx : 1);
            return tc->mode != 0u;
        }

    case GR_TS_GEN2:
        if (ts_ui_sublayer) {
            if (c == 0u) {
                uint8_t bo = tc->base_oct ? (uint8_t)clamp((int32_t)tc->base_oct, 1, 6) : 4u;
                *lb = "OCT"; fmt_int(val, bo); *ratio = (int32_t)(bo - 1) * 200; return bo != 4u;
            }
            if (c == 1u) {
                uint8_t sp = tc->oct_span ? (uint8_t)clamp((int32_t)tc->oct_span, 1, 4) : 2u;
                *lb = "SPAN"; fmt_int(val, sp); *ratio = (int32_t)(sp - 1) * 333; return sp != 2u;
            }
            if (c == 2u) {
                if (tc->mode == TS_ENG_MORPH) { *lb = "PAT B"; fmt_int(val, tc->mrp_b & 7u); *ratio = (int32_t)(tc->mrp_b & 7u) * 1000 / 7; return 1; }
                if (tc->mode == TS_ENG_ATLAS) { *lb = "CHAOS"; fmt_int(val, tc->grd_chaos); *unit = "%"; *ratio = (int32_t)tc->grd_chaos * 10; return tc->grd_chaos > 0u; }
                if (tc->mode == TS_ENG_CHORD) { *lb = "CHOCT"; fmt_int(val, tc->ch_oct); *ratio = (tc->ch_oct + 2) * 250; return tc->ch_oct != 0; }
                if (tc->mode == TS_ENG_ANSWER) { static const char *const AO[3] = {"FWD", "REV", "ROT"}; *lb = "ORDER"; str_cpy(val, AO[tc->an_order % 3u], 7); *ratio = (int32_t)(tc->an_order % 3u) * 500; return tc->an_order > 0u; }
                *lb = "SD SRC";
                if (!tc->sd_src) str_cpy(val, "OFF", 7); else if (tc->sd_src <= NTRK) { val[0] = 'T'; fmt_int(val + 1, tc->sd_src); } else str_cpy(val, "KEYS", 7);
                *ratio = (int32_t)tc->sd_src * 200; return tc->sd_src > 0u;
            }
            if (tc->mode == TS_ENG_CHORD) { static const char *const SD[3] = {"DOWN", "UP", "ALT"}; *lb = "S DIR"; str_cpy(val, SD[tc->ch_sdir % 3u], 7); *ratio = (int32_t)(tc->ch_sdir % 3u) * 500; return tc->ch_sdir > 0u; }
            if (tc->mode == TS_ENG_ANSWER) { *lb = "SHIFT"; fmt_int(val, tc->an_shift); *unit = "st"; *ratio = (int32_t)tc->an_shift * 1000 / 24; return tc->an_shift > 0u; }
            if (tc->mode == TS_ENG_ATLAS) { *lb = "TOMS"; fmt_int(val, tc->grd_toms); *unit = "%"; *ratio = (int32_t)tc->grd_toms * 10; return tc->grd_toms > 0u; }
            { static const char *const PRT[TS_PRT_N] = {"OVR", "ADD", "APPND"}; *lb = "CMTMD"; str_cpy(val, PRT[tc->prt_mode % TS_PRT_N], 7); *ratio = (int32_t)tc->prt_mode * 500; return tc->prt_mode != 0u; }
        }
        if (c == 0u) {
            switch (tc->mode) {
            case TS_ENG_TURING:  *lb = "TSPAN"; fmt_int(val, clamp(tc->tur_span, 1, 4)); *ratio = (clamp(tc->tur_span, 1, 4) - 1) * 333; return 1;
            case TS_ENG_EUCLID:  *lb = "ROT";   fmt_int(val, tc->euc_rot); *ratio = (int32_t)tc->euc_rot * 1000 / 31; return tc->euc_rot > 0;
            case TS_ENG_MARKOV:  *lb = "MSPAN"; fmt_int(val, clamp(tc->mkv_span, 1, 4)); *ratio = (clamp(tc->mkv_span, 1, 4) - 1) * 333; return 1;
            case TS_ENG_MORPH:   *lb = "PAT A"; fmt_int(val, tc->mrp_a & 7u); *ratio = (int32_t)(tc->mrp_a & 7u) * 1000 / 7; return 1;
            case TS_ENG_ATLAS:   *lb = "MAP Y"; fmt_int(val, tc->grd_y); *ratio = (int32_t)tc->grd_y * 1000 / 255; return 1;
            case TS_ENG_BOUNCE:  *lb = "ANGLE"; fmt_int(val, tc->bnc_angle); *ratio = (int32_t)tc->bnc_angle * 1000 / 85; return 1;
            case TS_ENG_AWAKE:   *lb = "LEN B"; fmt_int(val, tc->awk_lenb); *ratio = (int32_t)tc->awk_lenb * 1000 / 16; return 1;
            case TS_ENG_POLY:    *lb = "DIV 2"; fmt_int(val, tc->poly_div[1]); *ratio = (int32_t)tc->poly_div[1] * 1000 / 16; return 1;
            case TS_ENG_QUAD:    { static const char *const QR[3] = {"WIDE", "1OCT", "LOW"}; *lb = "RANGE"; str_cpy(val, QR[tc->qd_range % 3u], 7); *ratio = (int32_t)(tc->qd_range % 3u) * 500; return tc->qd_range > 0u; }
            case TS_ENG_CONSTEL: *lb = "ROW Y"; fmt_int(val, tc->cs_y); *ratio = (int32_t)tc->cs_y * 1000 / 14; return 1;
            case TS_ENG_SERIES:  *lb = "LOOP";  if (!tc->sr_loop) str_cpy(val, "FREE", 7); else fmt_int(val, tc->sr_loop); *ratio = (int32_t)tc->sr_loop * 1000 / 16; return tc->sr_loop > 0u;
            case TS_ENG_CHORD:   *lb = "STRUM"; fmt_int(val, tc->ch_strum); *unit = "ms"; *ratio = (int32_t)tc->ch_strum * 10; return tc->ch_strum > 0;
            case TS_ENG_ANSWER:  *lb = "ECHO";  fmt_int(val, tc->an_echo); *unit = "%"; *ratio = (int32_t)tc->an_echo * 10; return tc->an_echo > 0;
            default: {
                uint8_t bo = tc->base_oct ? (uint8_t)clamp((int32_t)tc->base_oct, 1, 6) : 4u;
                *lb = "OCT"; fmt_int(val, bo); *ratio = (int32_t)(bo - 1) * 200; return bo != 4u;
            }
            }
        }
        if (c == 1u) {
            *lb = "DIR";
            str_cpy(val, TS_DIR_NAMES[tc->seq_dir % TS_DIR_N], 7);
            *ratio = (int32_t)tc->seq_dir * 1000 / (TS_DIR_N - 1u);
            return tc->seq_dir != 0u;
        }
        if (c == 2u) {
            *lb = "LAYER";
            static const char *const LYR[TS_LYR_N] = {"OVR", "FILL", "HARM", "ACCMP"};
            str_cpy(val, LYR[tc->lyr_mode % TS_LYR_N], 7);
            *ratio = (int32_t)tc->lyr_mode * 1000 / (TS_LYR_N - 1u);
            return tc->lyr_mode != 0u;
        }
        *lb = "CMMT";
        fmt_int(val, ts_ui_print_bars);
        *unit = "b";
        *ratio = (int32_t)ts_ui_print_bars * 1000 / (int32_t)(NSTEP / 16u);
        return tc->mode != 0u;

    case GR_TS_SEVO:
        if (ts_ui_sublayer) {
            if (c == 0u) {
                uint8_t ev = tc->mode ? tc->ev_every : tc->se_every;
                *lb = "EVERY";
                if (ev <= 1u) str_cpy(val, "ALL", 7); else fmt_int(val, ev);
                *ratio = (int32_t)ev * 1000 / 16;
                return ev > 1u;
            }
            if (c == 1u) {
                static const char *const AM[TS_ACC_N] = {"WRAP", "PING", "CLAMP"};
                *lb = "ACC MD";
                str_cpy(val, AM[tc->acc_mode % TS_ACC_N], 7);
                *ratio = (int32_t)(tc->acc_mode % TS_ACC_N) * 500;
                return tc->acc_mode > 0u;
            }
            if (c == 2u) {
                static const char *const HOW[TS_SEVO_N] = {"DRIFT", "ORNMT", "RETRO", "INVRT", "ROTAT", "AUGMT"};
                *lb = "EV HOW";
                str_cpy(val, HOW[tc->ev_how % TS_SEVO_N], 7);
                *ratio = (int32_t)tc->ev_how * 1000 / (TS_SEVO_N - 1u);
                return tc->ev_how > 0u;
            }
            *lb = "ACCLIM";
            fmt_int(val, tc->acc_lim);
            *ratio = (int32_t)tc->acc_lim * 1000 / 14;
            return tc->acc_lim != 7u;
        }
        if (c == 0u) {
            uint8_t amt = tc->mode ? tc->ev_amount : tc->se_amount;
            *lb = tc->mode ? "EV AMT" : "SE AMT";
            fmt_int(val, amt); *unit = "%"; *ratio = (int32_t)amt * 10;
            return amt > 0u;
        }
        if (c == 1u) {
            uint8_t lck = tc->mode ? tc->ev_lock : tc->se_lock;
            *lb = "LOCK";
            fmt_int(val, lck); *unit = "%"; *ratio = (int32_t)lck * 10;
            return lck > 0u;
        }
        if (c == 2u) {
            static const char *const HOW[TS_SEVO_N] = {"DRIFT", "ORNMT", "RETRO", "INVRT", "ROTAT", "AUGMT"};
            *lb = "SE HOW";
            str_cpy(val, HOW[tc->se_how % TS_SEVO_N], 7);
            *ratio = (int32_t)tc->se_how * 1000 / (TS_SEVO_N - 1u);
            return tc->se_how > 0u;
        }
        *lb = "ACCLIM";
        fmt_int(val, tc->acc_lim);
        *ratio = (int32_t)tc->acc_lim * 1000 / 14;
        return tc->acc_lim != 7u;

    case GR_TS_FORM:
        if (ts_ui_sublayer) {
            if (c == 0u) { *lb = "FORM"; str_cpy(val, TS_FORM_NAMES[tc->form % TS_FORM_N], 7); *ratio = (int32_t)tc->form * 1000 / (TS_FORM_N - 1u); return tc->form > 0u; }
            if (c == 1u) { *lb = "FLRSH"; fmt_int(val, tc->flourish); *unit = "st"; *ratio = (tc->flourish + 12) * 1000 / 24; return tc->flourish != 0; }
            if (c == 2u) { *lb = "EV SKP"; fmt_int(val, tc->ev_skip); *unit = "%"; *ratio = (int32_t)tc->ev_skip * 10; return tc->ev_skip > 0u; }
            { static const char *const FLW[4] = {"OWN", "CHAIN", "SKIP", "ROLE"}; uint8_t fm = ts_cfg.fm_follow[ti] & 3u; *lb = "FOLLOW"; str_cpy(val, FLW[fm], 7); *ratio = (int32_t)fm * 333; return fm > 0u; }
        }
        if (c == 0u) {
            *lb = "FORM";
            str_cpy(val, TS_FORM_NAMES[tc->form % TS_FORM_N], 7);
            *ratio = (int32_t)tc->form * 1000 / (TS_FORM_N - 1u);
            return tc->form > 0u;
        }
        if (c == 1u) {
            *lb = "CNTRST";
            fmt_int(val, tc->contrast); *unit = "%";
            *ratio = (int32_t)tc->contrast * 10;
            return tc->contrast > 0u;
        }
        if (c == 2u) {
            *lb = "DEVLP";
            fmt_int(val, tc->develop); *unit = "%";
            *ratio = (int32_t)tc->develop * 10;
            return tc->develop > 0u;
        }
        {
            static const char *const FLW[4] = {"OWN", "CHAIN", "SKIP", "ROLE"};
            uint8_t fm = ts_cfg.fm_follow[ti] & 3u;
            *lb = "FOLLOW";
            str_cpy(val, FLW[fm], 7);
            *ratio = (int32_t)fm * 333;
            return fm > 0u;
        }

    case GR_TS_TWK1:
        if (c == 0u) { *lb = "SHIFT"; fmt_int(val, tc->tw_shift); *unit = "st"; *ratio = (tc->tw_shift + 24) * 1000 / 48; return tc->tw_shift != 0; }
        if (c == 1u) { *lb = "DROP";  fmt_int(val, tc->tw_drop); *unit = "%"; *ratio = (int32_t)tc->tw_drop * 10; return tc->tw_drop > 0; }
        if (c == 2u) { *lb = "HUMAN"; fmt_int(val, tc->tw_human); *unit = "%"; *ratio = (int32_t)tc->tw_human * 10; return tc->tw_human > 0; }
        {
            static const char *const FOL[TS_FOL_N] = {"OFF", "SAME", "CHORD", "CNTRA", "BASS", "CANON", "HARM"};
            *lb = "FOLLOW";
            str_cpy(val, FOL[tc->tw_fol % TS_FOL_N], 7);
            *ratio = (int32_t)tc->tw_fol * 1000 / (TS_FOL_N - 1u);
            return tc->tw_fol > 0;
        }

    case GR_TS_TWK2:
        if (c == 0u) {
            static const char *const LOG[TS_LOG_N] = {"OFF", "AND", "OR", "XOR", "NOT"};
            *lb = "LOGIC";
            str_cpy(val, LOG[tc->tw_logic % TS_LOG_N], 7);
            *ratio = (int32_t)tc->tw_logic * 1000 / (TS_LOG_N - 1u);
            return tc->tw_logic > 0;
        }
        if (c == 1u) {
            *lb = "L SRC";
            if (!tc->tw_logic_src) str_cpy(val, "OFF", 7);
            else { val[0] = 'T'; fmt_int(val + 1, tc->tw_logic_src); }
            *ratio = (int32_t)tc->tw_logic_src * 1000 / NTRK;
            return tc->tw_logic_src > 0;
        }
        if (c == 2u) {
            static const char *const BR[TS_BR_N] = {"OFF", "COIN", "TOGGL", "LATCH"};
            *lb = "BRANCH";
            str_cpy(val, BR[tc->tw_branch % TS_BR_N], 7);
            *ratio = (int32_t)tc->tw_branch * 1000 / (TS_BR_N - 1u);
            return tc->tw_branch > 0;
        }
        {
            static const char *const CND[5] = {"ALWYS", "1/2", "1/4", "FILL", "!FILL"};
            uint8_t cd = ts_cfg.tw_cond[ti] % 5u;
            *lb = "COND";
            str_cpy(val, CND[cd], 7);
            *ratio = (int32_t)cd * 250;
            return cd > 0u;
        }

    case GR_TS_LEN: {
        static const char *const NLM[6] = {"STEP", "FIXED", "GROW", "RAND", "STACC", "LEGAT"};
        if (c == 0u) {
            *lb = "MODE";
            str_cpy(val, NLM[ts_cfg.nl_shape[ti] % 6u], 7);
            *ratio = (int32_t)(ts_cfg.nl_shape[ti] % 6u) * 200;
            return ts_cfg.nl_shape[ti] > 0u;
        }
        if (c == 1u) {
            *lb = "LEN";
            fmt_int(val, tc->nl_len ? tc->nl_len : 2);
            *unit = "s";
            *ratio = (int32_t)tc->nl_len * 1000 / 64;
            return tc->nl_len > 0u;
        }
        if (c == 2u) {
            *lb = "KEYS";
            str_cpy(val, ts_cfg.nl_keys[ti] ? "HOLD" : "OWN", 7);
            *ratio = ts_cfg.nl_keys[ti] ? 1000 : 0;
            return ts_cfg.nl_keys[ti] != 0u;
        }
        *lb = "GATE";
        fmt_int(val, trk[ti].p[P_SGATE]);
        *unit = "%";
        *ratio = trk[ti].p[P_SGATE] * 10;
        return trk[ti].p[P_SGATE] != 80;
    }

    case GR_TS_TIMING:
        if (ts_ui_sublayer) {
            if (c == 0u) {
                *lb = "SPLIT";
                fmt_int(val, tc->sub_split); *unit = "%";
                *ratio = (int32_t)tc->sub_split * 10;
                return tc->sub_split > 0u;
            }
            if (c == 1u) {
                static const char *const SHW[3] = {"OCT", "SCALE", "CYCLE"};
                *lb = "HOW";
                str_cpy(val, SHW[ts_cfg.sub_split_how[ti] % 3u], 7);
                *ratio = (int32_t)(ts_cfg.sub_split_how[ti] % 3u) * 500;
                return ts_cfg.sub_split_how[ti] > 0u;
            }
        }
        if (c == 0u) {
            *lb = "SUB";
            fmt_int(val, (int32_t)ts_cfg.sub_div[ti] + 1);
            *ratio = (int32_t)ts_cfg.sub_div[ti] * 1000 / 7;
            return ts_cfg.sub_div[ti] > 0u;
        }
        if (c == 1u) {
            *lb = "RATCH";
            fmt_int(val, tc->sub_ratch);
            *ratio = (int32_t)tc->sub_ratch * 250;
            return tc->sub_ratch > 0u;
        }
        if (c == 2u) {
            *lb = "CHANC";
            fmt_int(val, tc->sub_chance); *unit = "%";
            *ratio = (int32_t)tc->sub_chance * 10;
            return tc->sub_chance > 0u;
        }
        *lb = "HUMAN";
        fmt_int(val, ts_cfg.sub_human[ti]); *unit = "%";
        *ratio = (int32_t)ts_cfg.sub_human[ti] * 10;
        return ts_cfg.sub_human[ti] > 0u;

    case GR_TS_ENERGY:
        if (c == 0u) { *lb = "ARC";   fmt_int(val, ts_cfg.lf.en_arc);   *unit = "%"; *ratio = (int32_t)ts_cfg.lf.en_arc * 10; return ts_cfg.lf.en_arc > 0u; }
        if (c == 1u) { *lb = "LEVEL"; fmt_int(val, ts_cfg.lf.en_level); *unit = "%"; *ratio = ((int32_t)ts_cfg.lf.en_level + 100) * 5; return ts_cfg.lf.en_level != 0; }
        if (c == 2u) { *lb = "RESTS"; fmt_int(val, ts_cfg.lf.en_rests);  *unit = "%"; *ratio = (int32_t)ts_cfg.lf.en_rests * 10;  return ts_cfg.lf.en_rests > 0u; }
        {
            uint8_t dep = (ts_cfg.en_depth_set & (1u << ti)) ? ts_cfg.lf.en_depth[ti] : 100u;
            *lb = "DEPTH";
            fmt_int(val, dep); *unit = "%"; *ratio = (int32_t)dep * 10;
            return dep != 100u;
        }

    case GR_TS_CORDS: {
        uint32_t ci = ts_ui_cord_sel % TS_CORD_LIVE;
        const ts_cord_t *cd = &ts_cfg.cords[ci];
        ts_rt.sc_cord = (uint8_t)ci;
        if (c == 0u) {
            *lb = "CORD";
            val[0] = 'M';
            fmt_int(val + 1, (int32_t)(ci + 1u));
            *ratio = (int32_t)ci * 1000 / (TS_CORD_LIVE - 1u);
            return cd->on != 0u;
        }
        if (c == 1u) {
            *lb = "SRC";
            str_cpy(val, TS_SRC_NAMES[cd->src % TS_CS_N], 7);
            *ratio = (int32_t)cd->src * 1000 / (TS_CS_N - 1u);
            return cd->src != 0u;
        }
        if (c == 2u) {
            *lb = "DST";
            ts_dst_label(cd->dst, val);
            *ratio = (int32_t)cd->dst * 1000 / (TS_CD_N - 1u);
            return cd->dst != 0u;
        }
        *lb = "AMT";
        fmt_int(val, cd->amt); *unit = "%";
        *ratio = (cd->amt + 100) * 1000 / 200;
        return cd->on && cd->amt != 0;
    }

    case GR_TS_MATRIX: {
        uint32_t midx = TS_CORD_LIVE;
        uint32_t cnt = ts_mx_cell(ts_ui_mx_from, ts_ui_mx_to, ts_ui_mx_k, &midx);
        if (c == 0u) {
            *lb = "FROM";
            val[0] = 'T'; val[1] = (char)('1' + (ts_ui_mx_from % NTRK)); val[2] = 0;
            *ratio = (int32_t)(ts_ui_mx_from % NTRK) * 1000 / (int32_t)(NTRK > 1u ? NTRK - 1u : 1u);
            return 1;
        }
        if (c == 1u) {
            *lb = "TO";
            val[0] = 'T'; val[1] = (char)('1' + (ts_ui_mx_to % NTRK)); val[2] = 0;
            *ratio = (int32_t)(ts_ui_mx_to % NTRK) * 1000 / (int32_t)(NTRK > 1u ? NTRK - 1u : 1u);
            return 1;
        }
        if (c == 2u) {
            *lb = "MOD";
            if (!cnt) { str_cpy(val, "NONE", 7); *ratio = 0; return 0; }
            val[0] = 'M'; fmt_int(val + 1, (int32_t)(midx + 1u));
            *ratio = (int32_t)midx * 1000 / (TS_CORD_LIVE - 1u);
            return 1;
        }
        if (!cnt || midx >= TS_CORD_LIVE) {
            *lb = "ADD";
            str_cpy(val, "TURN+", 7);
            *ratio = 0;
            return 0;
        }
        *lb = "AMT";
        fmt_int(val, ts_cfg.cords[midx].amt); *unit = "%";
        *ratio = (ts_cfg.cords[midx].amt + 100) * 1000 / 200;
        return ts_cfg.cords[midx].amt != 0;
    }

    case GR_TS_ORG:
        if (c == 0u) { uint8_t s = tc->org_speed ? tc->org_speed : 50u; *lb = "TIDE SP"; fmt_int(val, s); *ratio = (int32_t)s * 10; return s != 50u; }
        if (c == 1u) { uint8_t r = tc->org_rate  ? tc->org_rate  : 50u; *lb = "SWRM RT"; fmt_int(val, r); *ratio = (int32_t)r * 10; return r != 50u; }
        if (c == 2u) {
            static const char *const BM[TS_BUS_N] = {"SUM", "MAX", "MIN", "DIFF"};
            uint32_t bi = ts_ui_sublayer & 1u;
            *lb = bi ? "BUS B" : "BUS A";
            str_cpy(val, BM[ts_cfg.bus[bi].mode % TS_BUS_N], 7);
            *ratio = (int32_t)ts_cfg.bus[bi].mode * 1000 / 3;
            return ts_cfg.bus[bi].mode != 0u;
        }
        {
            uint32_t bi = ts_ui_sublayer & 1u;
            *lb = bi ? "B LAG" : "A LAG";
            fmt_int(val, ts_cfg.bus[bi].lag);
            *ratio = (int32_t)ts_cfg.bus[bi].lag * 1000 / 12;
            return ts_cfg.bus[bi].lag > 0u;
        }

    case GR_FM6_DX7:
        if (c == 0u) {
            *lb = "DX7USR";
            if (!ts_dx7_sel[ti]) str_cpy(val, "OFF", 7);
            else { val[0] = 'U'; fmt_int(val + 1, ts_dx7_sel[ti]); }
            *ratio = (int32_t)ts_dx7_sel[ti] * 1000 / 32;
            return ts_dx7_sel[ti] != 0u;
        }
        if (c == 1u) {
            *lb = "USED";
            uint32_t u = ts_dx7_used, cnt = 0u;
            while (u) { cnt += u & 1u; u >>= 1; }
            fmt_int(val, (int32_t)cnt); *unit = "/32";
            *ratio = (int32_t)cnt * 1000 / 32;
            return cnt > 0u;
        }
        if (c == 2u) {
            *lb = "ACTION";
            str_cpy(val, ts_dx7_sel[ti] ? "LOAD" : "BANK", 7);
            *ratio = ts_dx7_sel[ti] ? 1000 : 0;
            return ts_dx7_sel[ti] != 0u;
        }
        *lb = "ENGINE";
        str_cpy(val, "FM6", 7);
        *ratio = 1000;
        return 1;

    case GR_GEN_EDIT:
        ul_gen_unified_ensure_defaults();
        if (c == 0u) {
            static const char *const ET[3] = {"CODE", "GRID", "TABLE"};
            *lb = "TAB";
            str_cpy(val, ET[ul_gen_trk[ti].edit_tab % 3u], 7);
            *ratio = (int32_t)(ul_gen_trk[ti].edit_tab % 3u) * 500;
            return 1;
        }
        if (c == 1u) {
            *lb = "ENGINE";
            str_cpy(val, N_SGEN[ul_gen_trk[ti].engine % SGEN_N], 7);
            *ratio = (int32_t)(ul_gen_trk[ti].engine % SGEN_N) * 1000 / (int32_t)(SGEN_N - 1u);
            return 1;
        }
        if (c == 2u) {
            *lb = "MODE";
            str_cpy(val, N_UGRUN[ul_gen_trk[ti].run_mode % UGRUN_N], 7);
            *ratio = (int32_t)(ul_gen_trk[ti].run_mode % UGRUN_N) * 500;
            return ul_gen_trk[ti].run_mode != 0u;
        }
        *lb = "STATUS";
        str_cpy(val, ul_gedit_last[ti].ok ? "OK" : (ul_gedit_last[ti].err_code ? "ERR" : "READY"), 7);
        *ratio = ul_gedit_last[ti].ok ? 1000 : 0;
        return ul_gedit_last[ti].ok != 0;

    case GR_TS_SCL:
        if (c == 0u) {
            uint32_t total = TS_MICRO_COUNT + 2u + ul_scala_count();
            *lb = "MICRO";
            if (tc->micro_scl == 0u) str_cpy(val, "12-TET", 7);
            else if (tc->micro_scl <= TS_MICRO_COUNT) str_cpy(val, TS_MICRO_NAMES[tc->micro_scl - 1u], 7);
            else if (tc->micro_scl == TS_MICRO_COUNT + 1u) str_cpy(val, "USER", 7);
            else str_cpy(val, ul_scala_name(tc->micro_scl - (TS_MICRO_COUNT + 2u)), 7);
            *ratio = total > 1u ? (int32_t)tc->micro_scl * 1000 / (int32_t)(total - 1u) : 0;
            return tc->micro_scl != 0u;
        }
        if (c == 1u) {
            *lb = "BANK";
            fmt_int(val, (int32_t)(TS_MICRO_COUNT + ul_scala_count()));
            *unit = "s";
            *ratio = 1000;
            return 1;
        }
        if (c == 2u) {
            *lb = "KEY";
            fmt_int(val, ts_ui_usr_deg + 1u);
            *ratio = (int32_t)ts_ui_usr_deg * 1000 / 11;
            return tc->micro_scl == TS_MICRO_COUNT + 1u;
        }
        if (tc->micro_scl == TS_MICRO_COUNT + 1u) {
            *lb = "CENTS";
            fmt_int(val, ts_cfg.user_scale_c10[ts_ui_usr_deg % 12u] / 10);
            *unit = "c";
            *ratio = (ts_cfg.user_scale_c10[ts_ui_usr_deg % 12u] / 10 + 100) * 1000 / 200;
            return ts_cfg.user_scale_c10[ts_ui_usr_deg % 12u] != 0;
        }
        {
            uint32_t kcnt = ul_kbm_count();
            uint32_t ksel = ul_kbm_sel[ti % NTRK];
            *lb = "KBM";
            str_cpy(val, ksel ? ul_kbm_name(ksel - 1u) : "LINEAR", 7);
            *ratio = kcnt ? (int32_t)ksel * 1000 / (int32_t)kcnt : 0;
            return ksel != 0u;
        }

    case GR_TS_KEY:
        if (c == 0u) {
            static const char *const KL[4] = {"OWN", "TRK 1", "5THS", "REL"};
            *lb = "LINK";
            str_cpy(val, KL[ts_cfg.key_link & 3u], 7);
            *ratio = (int32_t)(ts_cfg.key_link & 3u) * 333;
            return ts_cfg.key_link != 0u;
        }
        if (c == 1u) {
            *lb = "QNT";
            str_cpy(val, ts_cfg.qnt_own[ti] ? "OWN" : "GLOBAL", 7);
            *ratio = ts_cfg.qnt_own[ti] ? 1000 : 0;
            return ts_cfg.qnt_own[ti] != 0u;
        }
        if (c == 2u) {
            uint32_t rt = (uint32_t)clamp(trk[ti].p[P_ROOT], 0, 11);
            *lb = "ROOT";
            str_cpy(val, N_NOTE[rt], 7);
            *ratio = (int32_t)rt * 1000 / 11;
            return rt != 0u;
        }
        {
            int32_t smax = (int32_t)TP[P_SCALE].max;
            int32_t sc = clamp(trk[ti].p[P_SCALE], 0, smax);
            *lb = "SCALE";
            str_cpy(val, N_SCALE[sc], 7);
            *ratio = smax ? sc * 1000 / smax : 0;
            return sc != 0;
        }

    case GR_TS_PIECE:
        if (c == 0u) {
            *lb = "LENGTH";
            if (ts_cfg.lf.pl_len_idx == 0u) str_cpy(val, "FREE", 7);
            else { fmt_int(val, TS_PL_MINS[ts_cfg.lf.pl_len_idx % 22u]); *unit = "m"; }
            *ratio = (int32_t)ts_cfg.lf.pl_len_idx * 1000 / 21;
            return ts_cfg.lf.pl_len_idx > 0u;
        }
        if (c == 1u) {
            *lb = "SHAPE";
            str_cpy(val, TS_SHAPE_NAMES[ts_cfg.lf.pl_shape % TS_PL_N], 7);
            *ratio = (int32_t)ts_cfg.lf.pl_shape * 1000 / (TS_PL_N - 1u);
            return ts_cfg.lf.pl_shape > 0u;
        }
        if (c == 2u) {
            *lb = "PEAK";
            fmt_int(val, ts_cfg.lf.pl_peak); *unit = "%";
            *ratio = (int32_t)ts_cfg.lf.pl_peak * 10;
            return ts_cfg.lf.pl_peak != 60u;
        }
        *lb = "END";
        str_cpy(val, TS_END_NAMES[ts_cfg.lf.pl_end % TS_END_N], 7);
        *ratio = (int32_t)ts_cfg.lf.pl_end * 1000 / (TS_END_N - 1u);
        return ts_cfg.lf.pl_end > 0u;

    case GR_TS_CHAIN:
        if (c == 0u) {
            *lb = "FORM";
            str_cpy(val, TS_FORM_NAMES[ts_cfg.lf.ch_form % TS_FORM_N], 7);
            *ratio = (int32_t)ts_cfg.lf.ch_form * 1000 / (TS_FORM_N - 1u);
            return ts_cfg.lf.ch_form > 0u;
        }
        if (c == 1u) {
            static const uint8_t PB[5] = {4u, 8u, 16u, 32u, 64u};
            uint8_t idx = ts_cfg.lf.ch_phrase % 5u;
            *lb = "PHRASE";
            fmt_int(val, PB[idx]); *unit = "b";
            *ratio = (int32_t)idx * 250;
            return idx != 1u;
        }
        if (c == 2u) {
            *lb = "WANDR";
            fmt_int(val, ts_cfg.lf.ch_wander); *unit = "%";
            *ratio = (int32_t)ts_cfg.lf.ch_wander * 10;
            return ts_cfg.lf.ch_wander > 0u;
        }
        {
            uint32_t pos = ts_ui_chain_pos & 3u;
            uint8_t rep = ts_ch_rep_get(pos);
            static char rl[6] = "REP A";
            rl[4] = (char)('A' + pos);
            *lb = rl;
            fmt_int(val, rep); *unit = "x";
            *ratio = (int32_t)(rep - 1u) * 1000 / 7;
            return rep != 1u;
        }

    case GR_TS_LONG:
        if (c == 0u) {
            *lb = "CHAIN";
            str_cpy(val, TS_FORM_NAMES[ts_cfg.lf.ch_form % TS_FORM_N], 7);
            *ratio = (int32_t)ts_cfg.lf.ch_form * 1000 / (TS_FORM_N - 1u);
            return ts_cfg.lf.ch_form > 0u;
        }
        if (c == 1u) { *lb = "ENTRIE"; fmt_int(val, ts_cfg.lf.ent_amt); *unit = "%"; *ratio = (int32_t)ts_cfg.lf.ent_amt * 10; return ts_cfg.lf.ent_amt > 0u; }
        if (c == 2u) { *lb = "DWELL"; fmt_int(val, ts_cfg.lf.ent_dwell); *unit = "p"; *ratio = (int32_t)ts_cfg.lf.ent_dwell * 1000 / 8; return ts_cfg.lf.ent_dwell != 2u; }
        {
            static const char *const EST[2] = {"CUT", "FADE"};
            *lb = "STYLE";
            str_cpy(val, EST[ts_cfg.lf.ent_style & 1u], 7);
            *ratio = (int32_t)(ts_cfg.lf.ent_style & 1u) * 1000;
            return ts_cfg.lf.ent_style > 0u;
        }

    case GR_TS_MAKE:
        if (c == 0u) { *lb = "STYLE"; str_cpy(val, TS_GEN_STYLE_NAMES[ts_cfg.lf.gen_style % 15u], 7); *ratio = (int32_t)(ts_cfg.lf.gen_style % 15u) * 1000 / 14; return 1; }
        if (c == 1u) { *lb = "SEED";  fmt_int(val, ts_cfg.lf.gen_seed ? ts_cfg.lf.gen_seed : 1337); *ratio = (int32_t)(ts_cfg.lf.gen_seed % 1000u); return 1; }
        if (c == 2u) { uint8_t v = ts_cfg.lf.gen_var ? ts_cfg.lf.gen_var : 100u; *lb = "VAR"; fmt_int(val, v); *unit = "%"; *ratio = (int32_t)v * 10; return 1; }
        *lb = ts_gen_bak.valid ? "GO/SWP" : "CREATE";
        str_cpy(val, "TURN >", 7);
        *ratio = ts_gen_bak.valid ? 1000 : 500;
        return ts_gen_bak.valid != 0u;

    case GR_TS_LAND:
        ts_rt.land_open = 1u;
        *lb = c == 0u ? "SKY" : c == 1u ? "MOON" : c == 2u ? "RAIN" : "WATER";
        str_cpy(val, "LIVE", 7);
        *ratio = 500;
        return 1;

    case GR_TS_PERF: {
        int8_t v = ts_cfg.perf_macro[c & 3u];
        static const char *const MLB[4] = {"MAC 1", "MAC 2", "MAC 3", "MAC 4"};
        *lb = MLB[c & 3u];
        fmt_int(val, v);
        *unit = "%";
        *ratio = ((int32_t)v + 100) * 1000 / 200;
        return v != 0;
    }

    default:
        return 0;
    }
}

/* ----------------------------- KNOB HANDLING --------------------------------- */
static void ts_ui_knob(uint32_t g, uint32_t c, int32_t s)
{
    uint32_t ti = song.sel % NTRK;
    ts_trk_cfg_t *tc = &ts_cfg.trk[ti];
    int32_t step = s > 0 ? 1 : -1;
    ts_ensure_defaults();
    if (!s) return;

    switch (g) {
    case GR_TS_GEN:
        if (ts_ui_sublayer) {
            if (c == 0u) {
                uint8_t bo = tc->base_oct ? (uint8_t)clamp((int32_t)tc->base_oct, 1, 6) : 4u;
                tc->base_oct = (uint8_t)clamp((int32_t)bo + step, 1, 6);
            } else if (c == 1u) {
                uint8_t sp = tc->oct_span ? (uint8_t)clamp((int32_t)tc->oct_span, 1, 4) : 2u;
                sp = (uint8_t)clamp((int32_t)sp + step, 1, 4);
                tc->oct_span = tc->tur_span = tc->mkv_span = tc->mrp_span = tc->poly_span = sp;
            } else if (c == 2u) {
                switch (tc->mode) {
                case TS_ENG_TURING:  tc->tur_span = tc->oct_span = (uint8_t)clamp((int32_t)tc->tur_span + step, 1, 4); break;
                case TS_ENG_EUCLID:  tc->euc_rot  = (uint8_t)clamp((int32_t)tc->euc_rot + step, 0, 31); break;
                case TS_ENG_MARKOV:  tc->mkv_span = tc->oct_span = (uint8_t)clamp((int32_t)tc->mkv_span + step, 1, 4); break;
                case TS_ENG_MORPH:   tc->mrp_a    = (uint8_t)((tc->mrp_a + 8u + step) & 7u); break;
                case TS_ENG_ATLAS:   tc->grd_y    = (uint8_t)clamp((int32_t)tc->grd_y + s * 4, 0, 255); break;
                case TS_ENG_BOUNCE:  tc->bnc_angle= (uint8_t)clamp((int32_t)tc->bnc_angle + s * 2, 5, 85); break;
                case TS_ENG_AWAKE:   tc->awk_lenb = (uint8_t)clamp((int32_t)tc->awk_lenb + step, 1, 16); break;
                case TS_ENG_POLY:    tc->poly_div[1] = (uint8_t)clamp((int32_t)tc->poly_div[1] + step, 1, 16); break;
                case TS_ENG_QUAD:    ts_cfg.qcol[ti] = (uint8_t)((ts_cfg.qcol[ti] + 4u + step) & 3u); break;
                case TS_ENG_CONSTEL: tc->cs_auto  = (uint8_t)(tc->cs_auto ? 0u : 1u); break;
                case TS_ENG_SERIES:  tc->sr_loop  = (uint8_t)clamp((int32_t)tc->sr_loop + step, 0, 16); break;
                case TS_ENG_CHORD:   tc->ch_oct   = (int8_t)clamp((int32_t)tc->ch_oct + step, -2, 2); break;
                case TS_ENG_ANSWER:  tc->an_order = (uint8_t)((tc->an_order + 3u + step) % 3u); break;
                default:             tc->prt_mode = (uint8_t)((tc->prt_mode + TS_PRT_N + step) % TS_PRT_N); break;
                }
            } else {
                switch (tc->mode) {
                case TS_ENG_TURING:  tc->tur_len   = (uint8_t)clamp((int32_t)tc->tur_len + step, 2, 16); break;
                case TS_ENG_EUCLID:  tc->euc_pulses= (uint8_t)clamp((int32_t)tc->euc_pulses + step, 0, tc->euc_steps ? tc->euc_steps : 16); break;
                case TS_ENG_MARKOV:  tc->mkv_leap  = (uint8_t)clamp((int32_t)tc->mkv_leap + step, 1, 7); break;
                case TS_ENG_MORPH:   tc->mrp_b     = (uint8_t)((tc->mrp_b + 8u + step) & 7u); break;
                case TS_ENG_ATLAS:   tc->grd_chaos = (uint8_t)clamp((int32_t)tc->grd_chaos + s * 2, 0, 100); break;
                case TS_ENG_BOUNCE:  tc->bnc_balls = (uint8_t)clamp((int32_t)tc->bnc_balls + step, 1, 5); break;
                case TS_ENG_AWAKE:   tc->awk_lena  = (uint8_t)clamp((int32_t)tc->awk_lena + step, 1, 16); break;
                case TS_ENG_POLY:    tc->poly_div[2] = (uint8_t)clamp((int32_t)tc->poly_div[2] + step, 1, 16); break;
                case TS_ENG_QUAD:    tc->qd_range  = (uint8_t)((tc->qd_range + 3u + step) % 3u); break;
                case TS_ENG_CONSTEL: tc->cs_lock   = (uint8_t)(tc->cs_lock ? 0u : 1u); break;
                case TS_ENG_SERIES:  tc->sr_intv   = (uint8_t)clamp((int32_t)tc->sr_intv + step, 1, 7); break;
                case TS_ENG_CHORD:   tc->ch_sdir   = (uint8_t)((tc->ch_sdir + 3u + step) % 3u); break;
                case TS_ENG_ANSWER:  tc->an_shift  = (uint8_t)clamp((int32_t)tc->an_shift + step, 0, 24); break;
                default:             tc->live_src  = (uint8_t)((tc->live_src + 6u + step) % 6u); break;
                }
            }
            break;
        }
        if (c == 0u) {
            tc->mode = (uint8_t)((tc->mode + TS_ENG_COUNT + step) % TS_ENG_COUNT);
            ts_reset_track_seed(ti);
        } else if (c == 1u) {
            tc->seed = (uint16_t)clamp((int32_t)tc->seed + s, 1, 9999);
            ts_reset_track_seed(ti);
        } else if (c == 2u) {
            switch (tc->mode) {
            case TS_ENG_TURING:  tc->tur_len   = (uint8_t)clamp((int32_t)tc->tur_len + step, 2, 16); break;
            case TS_ENG_EUCLID:  tc->euc_steps = (uint8_t)clamp((int32_t)tc->euc_steps + step, 1, 32); break;
            case TS_ENG_MARKOV:  tc->mkv_leap  = (uint8_t)clamp((int32_t)tc->mkv_leap + step, 1, 7); break;
            case TS_ENG_MORPH:   tc->mrp_pos   = (uint8_t)clamp((int32_t)tc->mrp_pos + s * 2, 0, 100); break;
            case TS_ENG_ATLAS:   tc->grd_x     = (uint8_t)clamp((int32_t)tc->grd_x + s * 4, 0, 255); break;
            case TS_ENG_BOUNCE:  tc->bnc_speed = (uint8_t)clamp((int32_t)tc->bnc_speed + step, 1, 32); break;
            case TS_ENG_AWAKE:   tc->awk_lena  = (uint8_t)clamp((int32_t)tc->awk_lena + step, 1, 16); break;
            case TS_ENG_POLY:    tc->poly_span = tc->oct_span = (uint8_t)clamp((int32_t)tc->poly_span + step, 1, 4); break;
            case TS_ENG_QUAD:    tc->qd_dir    = (uint8_t)((tc->qd_dir + 5u + step) % 5u); break;
            case TS_ENG_CONSTEL: tc->cs_size   = (uint8_t)clamp((int32_t)tc->cs_size + step, 0, 7); break;
            case TS_ENG_SERIES:  tc->sr_start  = (uint8_t)clamp((int32_t)tc->sr_start + step, 0, 64); break;
            case TS_ENG_CHORD:   tc->ch_prog   = (uint8_t)((tc->ch_prog + 8u + step) % 8u); break;
            case TS_ENG_ANSWER:  tc->an_mode   = (uint8_t)(tc->an_mode ? 0u : 1u); break;
            default: break;
            }
        } else {
            switch (tc->mode) {
            case TS_ENG_TURING:  tc->tur_prob   = (uint8_t)clamp((int32_t)tc->tur_prob + s * 2, 0, 100); break;
            case TS_ENG_EUCLID:  tc->euc_pulses = (uint8_t)clamp((int32_t)tc->euc_pulses + step, 0, tc->euc_steps ? tc->euc_steps : 16); break;
            case TS_ENG_MARKOV:  tc->mkv_dens   = (uint8_t)clamp((int32_t)tc->mkv_dens + s * 2, 0, 100); break;
            case TS_ENG_MORPH:   tc->mrp_span   = tc->oct_span = (uint8_t)clamp((int32_t)tc->mrp_span + step, 1, 4); break;
            case TS_ENG_ATLAS:   tc->grd_dens   = (uint8_t)clamp((int32_t)tc->grd_dens + s * 2, 0, 100); break;
            case TS_ENG_BOUNCE:  tc->bnc_balls  = (uint8_t)clamp((int32_t)tc->bnc_balls + step, 1, 5); break;
            case TS_ENG_AWAKE:   tc->awk_prob   = (uint8_t)clamp((int32_t)tc->awk_prob + s * 2, 0, 100); break;
            case TS_ENG_POLY:    tc->poly_div[0]= (uint8_t)clamp((int32_t)tc->poly_div[0] + step, 1, 16); break;
            case TS_ENG_QUAD:    tc->qd_prob    = (uint8_t)clamp((int32_t)tc->qd_prob + s * 2, 0, 100); break;
            case TS_ENG_CONSTEL: tc->cs_dens    = (uint8_t)clamp((int32_t)tc->cs_dens + s * 2, 0, 100); break;
            case TS_ENG_SERIES:  tc->sr_intv    = (uint8_t)clamp((int32_t)tc->sr_intv + step, 1, 7); break;
            case TS_ENG_CHORD:   tc->ch_breath  = (uint8_t)clamp((int32_t)tc->ch_breath + step, 0, 8); break;
            case TS_ENG_ANSWER:  tc->an_vary    = (uint8_t)clamp((int32_t)tc->an_vary + s * 2, 0, 100); break;
            default: break;
            }
        }
        break;

    case GR_TS_GEN2:
        if (ts_ui_sublayer) {
            if (c == 0u) {
                uint8_t bo = tc->base_oct ? (uint8_t)clamp((int32_t)tc->base_oct, 1, 6) : 4u;
                tc->base_oct = (uint8_t)clamp((int32_t)bo + step, 1, 6);
            } else if (c == 1u) {
                uint8_t sp = tc->oct_span ? (uint8_t)clamp((int32_t)tc->oct_span, 1, 4) : 2u;
                sp = (uint8_t)clamp((int32_t)sp + step, 1, 4);
                tc->oct_span = tc->tur_span = tc->mkv_span = tc->mrp_span = tc->poly_span = sp;
            } else if (c == 2u) {
                if (tc->mode == TS_ENG_MORPH) tc->mrp_b = (uint8_t)((tc->mrp_b + 8u + step) & 7u);
                else if (tc->mode == TS_ENG_ATLAS) tc->grd_chaos = (uint8_t)clamp((int32_t)tc->grd_chaos + s * 2, 0, 100);
                else if (tc->mode == TS_ENG_CHORD) tc->ch_oct = (int8_t)clamp((int32_t)tc->ch_oct + step, -2, 2);
                else if (tc->mode == TS_ENG_ANSWER) tc->an_order = (uint8_t)((tc->an_order + 3u + step) % 3u);
                else { tc->sd_src = (uint8_t)((tc->sd_src + 6u + step) % 6u); ts_learn_source(ti); }
            } else {
                if (tc->mode == TS_ENG_CHORD) tc->ch_sdir = (uint8_t)((tc->ch_sdir + 3u + step) % 3u);
                else if (tc->mode == TS_ENG_ANSWER) tc->an_shift = (uint8_t)clamp((int32_t)tc->an_shift + step, 0, 24);
                else if (tc->mode == TS_ENG_ATLAS) tc->grd_toms = (uint8_t)clamp((int32_t)tc->grd_toms + s * 2, 0, 100);
                else tc->prt_mode = (uint8_t)((tc->prt_mode + TS_PRT_N + step) % TS_PRT_N);
            }
            break;
        }
        if (c == 0u) {
            switch (tc->mode) {
            case TS_ENG_TURING:  tc->tur_span   = tc->oct_span = (uint8_t)clamp((int32_t)tc->tur_span + step, 1, 4); break;
            case TS_ENG_EUCLID:  tc->euc_rot    = (uint8_t)clamp((int32_t)tc->euc_rot + step, 0, 31); break;
            case TS_ENG_MARKOV:  tc->mkv_span   = tc->oct_span = (uint8_t)clamp((int32_t)tc->mkv_span + step, 1, 4); break;
            case TS_ENG_MORPH:   tc->mrp_a      = (uint8_t)((tc->mrp_a + 8u + step) & 7u); break;
            case TS_ENG_ATLAS:   tc->grd_y      = (uint8_t)clamp((int32_t)tc->grd_y + s * 4, 0, 255); break;
            case TS_ENG_BOUNCE:  tc->bnc_angle  = (uint8_t)clamp((int32_t)tc->bnc_angle + s * 2, 5, 85); break;
            case TS_ENG_AWAKE:   tc->awk_lenb   = (uint8_t)clamp((int32_t)tc->awk_lenb + step, 1, 16); break;
            case TS_ENG_POLY:    tc->poly_div[1]= (uint8_t)clamp((int32_t)tc->poly_div[1] + step, 1, 16); break;
            case TS_ENG_QUAD:    tc->qd_range   = (uint8_t)((tc->qd_range + 3u + step) % 3u); break;
            case TS_ENG_CONSTEL: tc->cs_y       = (uint8_t)clamp((int32_t)tc->cs_y + step, 0, 14); break;
            case TS_ENG_SERIES:  tc->sr_loop    = (uint8_t)clamp((int32_t)tc->sr_loop + step, 0, 16); break;
            case TS_ENG_CHORD:   tc->ch_strum   = (uint8_t)clamp((int32_t)tc->ch_strum + s * 2, 0, 100); break;
            case TS_ENG_ANSWER:  tc->an_echo    = (uint8_t)clamp((int32_t)tc->an_echo + s * 2, 0, 100); break;
            default: {
                uint8_t bo = tc->base_oct ? (uint8_t)clamp((int32_t)tc->base_oct, 1, 6) : 4u;
                tc->base_oct = (uint8_t)clamp((int32_t)bo + step, 1, 6);
                break;
            }
            }
        } else if (c == 1u) {
            tc->seq_dir = (uint8_t)((tc->seq_dir + TS_DIR_N + step) % TS_DIR_N);
        } else if (c == 2u) {
            tc->lyr_mode = (uint8_t)((tc->lyr_mode + TS_LYR_N + step) % TS_LYR_N);
        } else {
            ts_ui_print_bars = (uint8_t)clamp((int32_t)ts_ui_print_bars + step, 1, (int32_t)(NSTEP / 16u));
        }
        break;

    case GR_TS_SEVO:
        if (ts_ui_sublayer) {
            if (c == 0u) {
                if (tc->mode) tc->ev_every = (uint8_t)clamp((int32_t)tc->ev_every + step, 0, 16);
                else          tc->se_every = (uint8_t)clamp((int32_t)tc->se_every + step, 0, 16);
            } else if (c == 1u) {
                tc->acc_mode = (uint8_t)((tc->acc_mode + TS_ACC_N + step) % TS_ACC_N);
            } else if (c == 2u) {
                tc->ev_how = (uint8_t)((tc->ev_how + TS_SEVO_N + step) % TS_SEVO_N);
            } else {
                tc->acc_lim = (uint8_t)clamp((int32_t)tc->acc_lim + step, 1, 14);
            }
            break;
        }
        if (c == 0u) {
            if (tc->mode) tc->ev_amount = (uint8_t)clamp((int32_t)tc->ev_amount + s * 2, 0, 100);
            else          tc->se_amount = (uint8_t)clamp((int32_t)tc->se_amount + s * 2, 0, 100);
        } else if (c == 1u) {
            if (tc->mode) tc->ev_lock = (uint8_t)clamp((int32_t)tc->ev_lock + s * 2, 0, 100);
            else          tc->se_lock = (uint8_t)clamp((int32_t)tc->se_lock + s * 2, 0, 100);
        } else if (c == 2u) {
            tc->se_how = (uint8_t)((tc->se_how + TS_SEVO_N + step) % TS_SEVO_N);
        } else {
            tc->acc_lim = (uint8_t)clamp((int32_t)tc->acc_lim + step, 1, 14);
        }
        break;

    case GR_TS_FORM:
        if (ts_ui_sublayer) {
            if (c == 0u) {
                tc->form = (uint8_t)((tc->form + TS_FORM_N + step) % TS_FORM_N);
                ts_run[ti].fm_sec = 0u;
                ts_run[ti].fm_rep = 0u;
            } else if (c == 1u) {
                tc->flourish = (int8_t)clamp((int32_t)tc->flourish + step, -12, 12);
            } else if (c == 2u) {
                tc->ev_skip = (uint8_t)clamp((int32_t)tc->ev_skip + s * 2, 0, 100);
            } else {
                ts_cfg.fm_follow[ti] = (uint8_t)((ts_cfg.fm_follow[ti] + 4u + step) % 4u);
            }
            break;
        }
        if (c == 0u) {
            tc->form = (uint8_t)((tc->form + TS_FORM_N + step) % TS_FORM_N);
            ts_run[ti].fm_sec = 0u;
            ts_run[ti].fm_rep = 0u;
        } else if (c == 1u) {
            tc->contrast = (uint8_t)clamp((int32_t)tc->contrast + s * 2, 0, 100);
        } else if (c == 2u) {
            tc->develop = (uint8_t)clamp((int32_t)tc->develop + s * 2, 0, 100);
        } else {
            ts_cfg.fm_follow[ti] = (uint8_t)((ts_cfg.fm_follow[ti] + 4u + step) % 4u);
        }
        break;

    case GR_TS_TWK1:
        if (c == 0u) tc->tw_shift = (int8_t)clamp((int32_t)tc->tw_shift + step, -24, 24);
        else if (c == 1u) tc->tw_drop = (uint8_t)clamp((int32_t)tc->tw_drop + s * 2, 0, 100);
        else if (c == 2u) tc->tw_human = (uint8_t)clamp((int32_t)tc->tw_human + s * 2, 0, 100);
        else { tc->tw_fol = (uint8_t)((tc->tw_fol + TS_FOL_N + step) % TS_FOL_N); if (!tc->tw_fol_src) tc->tw_fol_src = 1u; }
        break;

    case GR_TS_TWK2:
        if (c == 0u) { tc->tw_logic = (uint8_t)((tc->tw_logic + TS_LOG_N + step) % TS_LOG_N); if (!tc->tw_logic_src) tc->tw_logic_src = 1u; }
        else if (c == 1u) tc->tw_logic_src = (uint8_t)((tc->tw_logic_src + NTRK + 1u + step) % (NTRK + 1u));
        else if (c == 2u) { tc->tw_branch = (uint8_t)((tc->tw_branch + TS_BR_N + step) % TS_BR_N); if (!tc->tw_branch_dst) tc->tw_branch_dst = (uint8_t)(((ti + 1u) % NTRK) + 1u); }
        else ts_cfg.tw_cond[ti] = (uint8_t)((ts_cfg.tw_cond[ti] + 5u + step) % 5u);
        break;

    case GR_TS_LEN:
        if (c == 0u) {
            ts_cfg.nl_shape[ti] = (uint8_t)((ts_cfg.nl_shape[ti] + 6u + step) % 6u);
            tc->nl_mode = ts_cfg.nl_shape[ti] == 0u ? TS_NL_STEP : TS_NL_FIXED;
        }
        else if (c == 1u) tc->nl_len = (uint8_t)clamp((int32_t)(tc->nl_len ? tc->nl_len : 2u) + step, 1, 64);
        else if (c == 2u) ts_cfg.nl_keys[ti] = (uint8_t)(ts_cfg.nl_keys[ti] ? 0u : 1u);
        else trk[ti].p[P_SGATE] = (int16_t)clamp((int32_t)trk[ti].p[P_SGATE] + s * 2, 5, 100);
        break;

    case GR_TS_TIMING:
        if (ts_ui_sublayer && c == 0u) {
            tc->sub_split = (uint8_t)clamp((int32_t)tc->sub_split + s * 2, 0, 100);
        } else if (ts_ui_sublayer && c == 1u) {
            ts_cfg.sub_split_how[ti] = (uint8_t)((ts_cfg.sub_split_how[ti] + 3u + step) % 3u);
        } else if (c == 0u) {
            ts_cfg.sub_div[ti] = (uint8_t)clamp((int32_t)ts_cfg.sub_div[ti] + step, 0, 7);
        } else if (c == 1u) {
            tc->sub_ratch = (uint8_t)clamp((int32_t)tc->sub_ratch + step, 0, 4);
        } else if (c == 2u) {
            tc->sub_chance = (uint8_t)clamp((int32_t)tc->sub_chance + s * 2, 0, 100);
        } else {
            ts_cfg.sub_human[ti] = (uint8_t)clamp((int32_t)ts_cfg.sub_human[ti] + s * 2, 0, 100);
        }
        break;

    case GR_TS_ENERGY:
        if (c == 0u) ts_cfg.lf.en_arc = (uint8_t)clamp((int32_t)ts_cfg.lf.en_arc + s * 2, 0, 100);
        else if (c == 1u) ts_cfg.lf.en_level = (int8_t)clamp((int32_t)ts_cfg.lf.en_level + s * 2, -100, 100);
        else if (c == 2u) ts_cfg.lf.en_rests = (uint8_t)clamp((int32_t)ts_cfg.lf.en_rests + s * 2, 0, 100);
        else {
            uint8_t cur = (ts_cfg.en_depth_set & (1u << ti)) ? ts_cfg.lf.en_depth[ti] : 100u;
            ts_cfg.lf.en_depth[ti] = (uint8_t)clamp((int32_t)cur + s * 2, 0, 100);
            ts_cfg.en_depth_set |= (uint8_t)(1u << ti);
        }
        break;

    case GR_TS_CORDS: {
        ts_cord_t *cd = &ts_cfg.cords[ts_ui_cord_sel % TS_CORD_LIVE];
        if (c == 0u) {
            ts_ui_cord_sel = (uint8_t)((ts_ui_cord_sel + TS_CORD_LIVE + step) % TS_CORD_LIVE);
        } else if (c == 1u) {
            cd->src = (uint8_t)((cd->src + TS_CS_N + step) % TS_CS_N);
            cd->src_trk = (uint8_t)ti;
            cd->on = (cd->src != 0u);
        } else if (c == 2u) {
            cd->dst = (uint8_t)((cd->dst + TS_CD_N + step) % TS_CD_N);
            cd->dst_trk = (uint8_t)ti;
            if (cd->dst) cd->on = 1u;
        } else {
            cd->amt = (int8_t)clamp((int32_t)cd->amt + s * 2, -100, 100);
            if (cd->amt) cd->on = 1u;
        }
        break;
    }

    case GR_TS_MATRIX: {
        uint32_t midx = TS_CORD_LIVE;
        uint32_t cnt = ts_mx_cell(ts_ui_mx_from, ts_ui_mx_to, ts_ui_mx_k, &midx);
        if (c == 0u) {
            ts_ui_mx_from = (uint8_t)((ts_ui_mx_from + NTRK + step) % NTRK);
            ts_ui_mx_k = 0u;
        } else if (c == 1u) {
            ts_ui_mx_to = (uint8_t)((ts_ui_mx_to + NTRK + step) % NTRK);
            ts_ui_mx_k = 0u;
        } else if (c == 2u) {
            if (cnt) ts_ui_mx_k = (uint8_t)((ts_ui_mx_k + cnt + step) % cnt);
        } else {
            if (cnt && midx < TS_CORD_LIVE) {
                ts_cfg.cords[midx].amt = (int8_t)clamp((int32_t)ts_cfg.cords[midx].amt + s * 2, -100, 100);
                ts_ui_cord_sel = (uint8_t)midx;
            } else if (s > 0) {
                /* Find free cord and wire FROM -> TO -> CUTOFF */
                uint32_t j;
                for (j = 0u; j < TS_CORD_LIVE; j++) {
                    if (!ts_cfg.cords[j].on || !ts_cfg.cords[j].src) {
                        ts_cfg.cords[j].on = 1u;
                        ts_cfg.cords[j].src = TS_CS_LFO;
                        ts_cfg.cords[j].src_trk = ts_ui_mx_from;
                        ts_cfg.cords[j].dst = TS_CD_CUT;
                        ts_cfg.cords[j].dst_trk = ts_ui_mx_to;
                        ts_cfg.cords[j].amt = 25;
                        ts_ui_cord_sel = (uint8_t)j;
                        break;
                    }
                }
            }
        }
        break;
    }

    case GR_TS_ORG:
        if (c == 0u) { uint8_t v = tc->org_speed ? tc->org_speed : 50u; tc->org_speed = (uint8_t)clamp((int32_t)v + s * 2, 1, 100); }
        else if (c == 1u) { uint8_t v = tc->org_rate ? tc->org_rate : 50u; tc->org_rate = (uint8_t)clamp((int32_t)v + s * 2, 1, 100); }
        else if (c == 2u) { uint32_t bi = ts_ui_sublayer & 1u; ts_cfg.bus[bi].mode = (uint8_t)((ts_cfg.bus[bi].mode + TS_BUS_N + step) % TS_BUS_N); }
        else { uint32_t bi = ts_ui_sublayer & 1u; ts_cfg.bus[bi].lag = (uint8_t)clamp((int32_t)ts_cfg.bus[bi].lag + step, 0, 12); }
        break;

    case GR_FM6_DX7:
        if (c == 0u || c == 2u) {
            uint8_t nx = (uint8_t)clamp((int32_t)ts_dx7_sel[ti] + step, 0, 32);
            ts_dx7_sel[ti] = nx;
            if (nx && (ts_dx7_used & (1u << (nx - 1u)))) fm6_load_dx7_user(ti, nx - 1u);
        }
        break;

    case GR_GEN_EDIT:
        ul_gen_unified_ensure_defaults();
        if (c == 0u) ul_gen_trk[ti].edit_tab = (uint8_t)((ul_gen_trk[ti].edit_tab + 3u + step) % 3u);
        else if (c == 1u) ul_gen_trk[ti].engine = (uint8_t)((ul_gen_trk[ti].engine + SGEN_N + step) % SGEN_N);
        else if (c == 2u) ul_gen_trk[ti].run_mode = (uint8_t)((ul_gen_trk[ti].run_mode + UGRUN_N + step) % UGRUN_N);
        else { (void)ul_gedit_compile_code(ti, ul_gen_trk[ti].engine, ul_gen_expr[ti], (uint32_t)str_len(ul_gen_expr[ti])); }
        break;

    case GR_TS_SCL:
        if (c == 0u) {
            uint32_t total = TS_MICRO_COUNT + 2u + ul_scala_count();
            tc->micro_scl = (uint8_t)((tc->micro_scl + total + step) % total);
        } else if (c == 1u) {
            tc->oct_span = (uint8_t)clamp((int32_t)(tc->oct_span ? tc->oct_span : 2u) + step, 1, 4);
        } else if (c == 2u) ts_ui_usr_deg = (uint8_t)((ts_ui_usr_deg + 12u + step) % 12u);
        else if (tc->micro_scl == TS_MICRO_COUNT + 1u) {
            ts_cfg.user_scale_c10[ts_ui_usr_deg % 12u] = (int16_t)clamp((int32_t)ts_cfg.user_scale_c10[ts_ui_usr_deg % 12u] + s * 50, -1000, 1000);
        } else {
            uint32_t total_k = 1u + ul_kbm_count();
            ul_kbm_sel[ti % NTRK] = (uint8_t)((ul_kbm_sel[ti % NTRK] + total_k + step) % total_k);
        }
        break;

    case GR_TS_KEY:
        if (c == 0u) {
            ts_cfg.key_link = (uint8_t)((ts_cfg.key_link + 4u + step) % 4u);
            ts_key_link_sync(ti);
        } else if (c == 1u) {
            ts_cfg.qnt_own[ti] = (uint8_t)(ts_cfg.qnt_own[ti] ? 0u : 1u);
        } else if (c == 2u) {
            trk[ti].p[P_ROOT] = (int16_t)((trk[ti].p[P_ROOT] + 12 + step) % 12);
            ts_key_link_sync(ti);
        } else {
            int32_t smax = (int32_t)TP[P_SCALE].max + 1;
            trk[ti].p[P_SCALE] = (int16_t)((trk[ti].p[P_SCALE] + smax + step) % smax);
            ts_key_link_sync(ti);
        }
        break;

    case GR_TS_PIECE:
        if (c == 0u) ts_cfg.lf.pl_len_idx = (uint8_t)clamp((int32_t)ts_cfg.lf.pl_len_idx + step, 0, 21);
        else if (c == 1u) ts_cfg.lf.pl_shape = (uint8_t)((ts_cfg.lf.pl_shape + TS_PL_N + step) % TS_PL_N);
        else if (c == 2u) ts_cfg.lf.pl_peak = (uint8_t)clamp((int32_t)ts_cfg.lf.pl_peak + s * 2, 10, 90);
        else ts_cfg.lf.pl_end = (uint8_t)((ts_cfg.lf.pl_end + TS_END_N + step) % TS_END_N);
        break;

    case GR_TS_CHAIN:
        if (c == 0u) ts_cfg.lf.ch_form = (uint8_t)((ts_cfg.lf.ch_form + TS_FORM_N + step) % TS_FORM_N);
        else if (c == 1u) ts_cfg.lf.ch_phrase = (uint8_t)((ts_cfg.lf.ch_phrase + 5u + step) % 5u);
        else if (c == 2u) ts_cfg.lf.ch_wander = (uint8_t)clamp((int32_t)ts_cfg.lf.ch_wander + s * 2, 0, 100);
        else ts_ch_rep_set(ts_ui_chain_pos, (uint8_t)clamp((int32_t)ts_ch_rep_get(ts_ui_chain_pos) + step, 1, 8));
        break;

    case GR_TS_LONG:
        if (c == 0u) ts_cfg.lf.ch_form = (uint8_t)((ts_cfg.lf.ch_form + TS_FORM_N + step) % TS_FORM_N);
        else if (c == 1u) ts_cfg.lf.ent_amt = (uint8_t)clamp((int32_t)ts_cfg.lf.ent_amt + s * 2, 0, 100);
        else if (c == 2u) ts_cfg.lf.ent_dwell = (uint8_t)clamp((int32_t)ts_cfg.lf.ent_dwell + step, 1, 8);
        else ts_cfg.lf.ent_style = (uint8_t)((ts_cfg.lf.ent_style + 2u + step) % 2u);
        break;

    case GR_TS_MAKE:
        if (c == 0u) ts_cfg.lf.gen_style = (uint8_t)((ts_cfg.lf.gen_style + 15u + step) % 15u);
        else if (c == 1u) { int32_t v = (ts_cfg.lf.gen_seed ? (int32_t)ts_cfg.lf.gen_seed : 1337) + s; ts_cfg.lf.gen_seed = (uint16_t)clamp(v, 1, 9999); }
        else if (c == 2u) { int32_t v = (ts_cfg.lf.gen_var ? (int32_t)ts_cfg.lf.gen_var : 100) + s * 2; ts_cfg.lf.gen_var = (uint8_t)clamp(v, 5, 100); }
        else { if (s > 0) ts_generate_piece(); else ts_generate_swap(); }
        break;

    case GR_TS_PERF:
        ts_cfg.perf_macro[c & 3u] = (int8_t)clamp((int32_t)ts_cfg.perf_macro[c & 3u] + s * 2, -100, 100);
        break;

    default:
        break;
    }
    ui.force = 1;
}

