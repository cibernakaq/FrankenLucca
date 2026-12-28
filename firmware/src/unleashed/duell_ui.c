/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 OSCILL/R (DUELL 1.5.1), Felucca Unleashed Contributors
 * Virtual 4-knob page cards, knob handlers, and canvas graphs for DUELL v0.14 features:
 *   EDIT : SUB OSC (GR_SUB), TWIN FLT (GR_TWIN1), TWIN 2/2 (GR_TWIN2), VOICE 4 (GR_VOICE4)
 *   ENV  : CYCLE (GR_CYC1), CYCLE 2 (GR_CYC2)
 *   FX   : DLY 3 (GR_DLY3), MASTER 2 (GR_MAS2) + CHORUS/REVERB/MASTER inline slots
 *   HOME : MACROS (GR_MAC1), MACROS 2 (GR_MAC2) */
#ifndef UNLEASHED_DUELL_UI_C
#define UNLEASHED_DUELL_UI_C

static void duell_fmt_signed(char *val, int32_t v)
{
    if (v > 0) {
        char t[8];
        fmt_int(t, v);
        val[0] = '+';
        str_cpy(val + 1, t, 6);
    } else {
        fmt_int(val, v);
    }
}

#include "fumi_ui.c"
#include "skiff_ui.c"
#include "tessera/ts_ui.c"
#include "lote01/ul_smat_ui.c"
#include "lote02/ul_zdf_ui.c"
#include "lote03/ul_modseq_ui.c"
#include "lote04/ul_dual_ui.c"
#include "lote05/ul_perf5_ui.c"
#include "lote08/ul_seq_arp_ui.c"
#include "lote12/ul_l45_ui.c"
#include "lote17/ul_wave3_fx.h"
#include "lote17/ul_wave3_fx.c"
#include "lote17/ul_modpro_ui.c"
#undef UL_WAVE_PRO_DSP_ONLY
#include "lote18/eng_vapro.c"
#include "lote18/ul_wave_pro.c"
#include "lote18/ul_waypoints.c"
#include "lote18/ul_tape_motion.c"
#include "ul_v547_ui.c"

static int duell_ui_page(uint32_t g)
{
    return (g >= GR_SUB && g <= GR_MAC2) || g == GR_MAC3
        || g == GR_FFT_SPEC || g == GR_VAPRO_PRO
        || fumi_ui_page(g) || skiff_ui_page(g) || ts_ui_page(g) || ul_smat_ui_page(g) || ul_zdf_ui_page(g) || ul_modseq_ui_page(g) || ul_dual_ui_page(g) || ul_perf5_ui_page(g) || ul_lote08_ui_page(g) || ul_l45_ui_page(g) || ul_modpro_ui_page(g)
        || ul_wave_pro_ui_page(g) || ul_wp_ui_page(g) || ul_h8_tmpl_ui_page(g) || ul_tape_ui_page(g)
        || ul_v547_ui_page(g);
}

static int duell_ui_card(uint32_t g, uint32_t c, const char **lb, char *val, const char **unit, int32_t *ratio)
{
    if (fumi_ui_page(g))
        return fumi_ui_card(g, c, lb, val, unit, ratio);
    if (skiff_ui_page(g))
        return skiff_ui_card(g, c, lb, val, unit, ratio);
    if (ts_ui_page(g))
        return ts_ui_card(g, c, lb, val, unit, ratio);
    if (ul_smat_ui_page(g))
        return ul_smat_ui_card(g, c, lb, val, unit, ratio);
    if (ul_zdf_ui_page(g))
        return ul_zdf_ui_card(g, c, lb, val, unit, ratio);
    if (ul_modseq_ui_page(g))
        return ul_modseq_ui_card(g, c, lb, val, unit, ratio);
    if (ul_dual_ui_page(g))
        return ul_dual_ui_card(g, c, lb, val, unit, ratio);
    if (ul_perf5_ui_page(g))
        return ul_perf5_ui_card(g, c, lb, val, unit, ratio);
    if (ul_lote08_ui_page(g))
        return ul_lote08_ui_card(g, c, lb, val, unit, ratio);
    if (ul_l45_ui_page(g))
        return ul_l45_ui_card(g, c, lb, val, unit, ratio);
    if (ul_modpro_ui_page(g))
        return ul_modpro_ui_card(g, c, lb, val, unit, ratio);
    if (g == GR_VAPRO_PRO)
        return ul_vapro_ui_card(c, lb, val, unit, ratio);
    if (ul_wave_pro_ui_page(g))
        return ul_wave_pro_ui_card(g, c, lb, val, unit, ratio);
    if (ul_wp_ui_page(g))
        return ul_wp_ui_card(g, c, lb, val, unit, ratio);
    if (ul_h8_tmpl_ui_page(g))
        return ul_h8_tmpl_ui_card(g, c, lb, val, unit, ratio);
    if (ul_tape_ui_page(g))
        return ul_tape_ui_card(g, c, lb, val, unit, ratio);
    if (ul_v547_ui_page(g))
        return ul_v547_ui_card(g, c, lb, val, unit, ratio);
    uint32_t ti = song.sel % NTRK;
    const ul_duell_trk_t *d = &ul_ext.duell[ti];
    *lb = "";
    *unit = "";
    *ratio = -1;
    val[0] = 0;
    c &= 3u;

    switch (g) {
    case GR_SUB: {
        static const char *const L[4] = {"LVL", "WAVE", "OCT", "HARM"};
        *lb = L[c];
        if (c == 0u) {
            fmt_int(val, d->sub_lvl);
            *ratio = (int32_t)d->sub_lvl * 1000 / 127;
            return d->sub_lvl > 0;
        } else if (c == 1u) {
            str_cpy(val, N_SUB_WAVE[d->sub_wave & 3u], 7);
            *ratio = (int32_t)(d->sub_wave & 3u) * 333;
            return d->sub_lvl > 0;
        } else if (c == 2u) {
            uint32_t o = clamp(d->sub_oct, 0, 2);
            str_cpy(val, N_SUB_OCT[o], 7);
            *ratio = (int32_t)o * 500;
            return d->sub_lvl > 0;
        } else {
            fmt_int(val, d->sub_harm);
            *ratio = (int32_t)d->sub_harm * 1000 / 127;
            return d->sub_lvl > 0 && d->sub_harm > 0;
        }
    }
    case GR_TWIN1: {
        static const char *const L[4] = {"TYPE", "CUT", "RES", "DRV"};
        int active = d->f2_type > 0 && d->f2_type < F2_N;
        *lb = L[c];
        if (c == 0u) {
            str_cpy(val, N_F2_TYPE[clamp(d->f2_type, 0, F2_N - 1)], 7);
            *ratio = (int32_t)clamp(d->f2_type, 0, F2_N - 1) * 1000 / (F2_N - 1);
            return active;
        } else if (c == 1u) {
            int32_t cut = duell_f2_cut_get(d);
            fmt_int(val, cut);
            *ratio = cut * 1000 / 127;
            return active;
        } else if (c == 2u) {
            fmt_int(val, d->f2_res);
            *ratio = (int32_t)d->f2_res * 1000 / 127;
            return active && d->f2_res > 0;
        } else {
            fmt_int(val, d->f2_drv);
            *ratio = (int32_t)d->f2_drv * 1000 / 127;
            return active && d->f2_drv > 0;
        }
    }
    case GR_TWIN2: {
        static const char *const L[4] = {"ROUTE", "BLEND", "LINK", "ENV"};
        int active = d->f2_type > 0 && d->f2_type < F2_N;
        *lb = L[c];
        if (c == 0u) {
            str_cpy(val, N_F2_ROUTE[d->f2_route & 1u], 7);
            *ratio = (d->f2_route & 1u) ? 1000 : 0;
            return active;
        } else if (c == 1u) {
            int32_t b = clamp(63 + (int32_t)d->f2_blend, -64, 63);
            duell_fmt_signed(val, b);
            *ratio = ((b + 64) * 1000) / 127;
            return active;
        } else if (c == 2u) {
            uint32_t lm = d->f2_link < F2L_N ? d->f2_link : (uint32_t)F2L_TWIN;
            str_cpy(val, N_F2_LINK[lm], 7);
            *ratio = (int32_t)lm * 1000 / (F2L_N - 1);
            return active && lm != 0u;
        } else {
            duell_fmt_signed(val, d->f2_env);
            *ratio = ((int32_t)d->f2_env + 64) * 1000 / 127;
            return active && d->f2_env != 0;
        }
    }
    case GR_VOICE4: {
        static const char *const L[4] = {"DRIFT", "TRIM", "F2 KTR", "DETUN"};
        *lb = L[c];
        if (c == 0u) {
            fmt_int(val, d->drift);
            *ratio = (int32_t)d->drift * 1000 / 127;
            return d->drift > 0;
        } else if (c == 1u) {
            int32_t tr = duell_trim_get(d) - 64;
            duell_fmt_signed(val, tr);
            *ratio = duell_trim_get(d) * 1000 / 127;
            return tr != 0;
        } else if (c == 2u) {
            fmt_int(val, d->f2_ktrk);
            *ratio = (int32_t)d->f2_ktrk * 1000 / 127;
            return d->f2_type && d->f2_ktrk > 0;
        } else {
            fmt_int(val, TSEL->p[P_DETUNE]);
            *ratio = (int32_t)clamp(TSEL->p[P_DETUNE], 0, 127) * 1000 / 127;
            return TSEL->p[P_DETUNE] > 0;
        }
    }
    case GR_CYC1: {
        static const char *const L[4] = {"MODE", "RISE", "FALL", "CURVE"};
        *lb = L[c];
        if (c == 0u) {
            str_cpy(val, N_CYC_MODE[d->cyc_mode & 1u], 7);
            *ratio = (d->cyc_mode & 1u) ? 1000 : 0;
            return 1;
        } else if (c == 1u) {
            int32_t r = duell_cyc_rise_get(d);
            fmt_int(val, r);
            *ratio = r * 1000 / 127;
            return 1;
        } else if (c == 2u) {
            int32_t f = duell_cyc_fall_get(d);
            fmt_int(val, f);
            *ratio = f * 1000 / 127;
            return 1;
        } else {
            duell_fmt_signed(val, d->cyc_curve);
            *ratio = ((int32_t)d->cyc_curve + 64) * 1000 / 127;
            return d->cyc_curve != 0;
        }
    }
    case GR_CYC2:
        if (c == 0u) {
            *lb = "SYNC";
            str_cpy(val, d->cyc_sync ? "ON" : "OFF", 7);
            *ratio = d->cyc_sync ? 1000 : 0;
            return d->cyc_sync != 0;
        }
        return 0;
    case GR_DLY3:
        if (c == 0u) {
            static const char *const N_EV[3] = {"OFF", "RAND", "OCT+"};
            *lb = "EV";
            str_cpy(val, N_EV[clamp(ul_ext.dly_ev, 0, 2)], 7);
            *ratio = clamp(ul_ext.dly_ev, 0, 2) * 500;
            return ul_ext.dly_ev != 0;
        }
#ifdef UNLEASHED_UL_GURU_B3_EXT_H
        if (c == 1u) {
            uint32_t rm = ul_ext.duell_rsv[0] % (UL_RE201_NMODES + 1u);
            *lb = "TAPE3H";
            str_cpy(val, rm ? N_UL_RE201_MODE[rm - 1u] : "OFF", 7);
            *ratio = (int32_t)rm * 1000 / (int32_t)UL_RE201_NMODES;
            return rm != 0u;
        }
#endif
        return 0;
    case GR_MAS2: {
        static const char *const L[4] = {"DK SRC", "DK CH", "DK NOT", ""};
        static const char *const N_DSRC[4] = {"INT", "MIDI", "ALL", "PUMP"};
        *lb = L[c];
        if (c == 0u) {
            str_cpy(val, N_DSRC[ul_ext.duck_src & 3u], 7);
            *ratio = (int32_t)(ul_ext.duck_src & 3u) * 333;
            return ul_ext.duck_src != 0;
        } else if (c == 1u) {
            if (!ul_ext.duck_ch) str_cpy(val, "OMNI", 7);
            else fmt_int(val, ul_ext.duck_ch);
            *ratio = (int32_t)ul_ext.duck_ch * 1000 / 16;
            return ul_ext.duck_src == 1u || ul_ext.duck_src == 2u;
        } else if (c == 2u) {
            if (!ul_ext.duck_note) str_cpy(val, "ANY", 7);
            else note_name(val, (uint32_t)(ul_ext.duck_note - 1u));
            *ratio = (int32_t)ul_ext.duck_note * 1000 / 128;
            return ul_ext.duck_src == 1u || ul_ext.duck_src == 2u;
        }
        return 0;
    }
    case GR_MAC1: {
        static const char *const L[4] = {"TIMBR", "ENV", "FILTR", "CHAR"};
        int32_t mv = ul_mac_v[ti][c];
        *lb = L[c];
        duell_fmt_signed(val, mv);
        *unit = "%";
        *ratio = ((mv + 100) * 1000) / 200;
        return mv != 0;
    }
    case GR_MAC2: {
        static const char *const L[4] = {"MOTN", "XFADE", "DUEL", "MPH"};
        *lb = L[c];
        if (c == 0u) {
            int32_t mv = ul_mac_v[ti][4];
            duell_fmt_signed(val, mv);
            *unit = "%";
            *ratio = ((mv + 100) * 1000) / 200;
            return mv != 0;
        } else if (c == 1u) {
            fmt_int(val, ul_ext.lyr_xfade);
            *unit = "%";
            *ratio = (int32_t)ul_ext.lyr_xfade * 1000 / 100;
            return ul_ext.lyr_xfade > 0;
        } else if (c == 2u) {
            str_cpy(val, ul_ext.parts_duel ? "ON" : "OFF", 7);
            *ratio = ul_ext.parts_duel ? 1000 : 0;
            return ul_ext.parts_duel != 0;
        } else {
            str_cpy(val, ul_ext.mph_wild ? "WILD" : "SMART", 7);
            *ratio = ul_ext.mph_wild ? 1000 : 0;
            return 1;
        }
    }
    case GR_MAC3: {
        static const char *const L[4] = {"SPACE", "DRIVE", "PITCH", "RESET"};
        *lb = L[c];
        if (c < 3u) {
            int32_t mv = ul_mac_v[ti][5u + c];
            duell_fmt_signed(val, mv);
            *unit = "%";
            *ratio = ((mv + 100) * 1000) / 200;
            return mv != 0;
        } else {
            str_cpy(val, "ZERO", 7);
            *ratio = 0;
            return 0;
        }
    }
    case GR_FFT_SPEC: {
        static const char *const L[4] = {"FFT", "DOM", "L/R", "PEAK"};
        uint8_t ll = 0, rl = 0;
        ul_fft_get_lr(&ll, &rl);
        *lb = L[c];
        if (c == 0u) {
            str_cpy(val, "128PT", 7);
            *ratio = 1000;
            return 1;
        } else if (c == 1u) {
            uint32_t hz = ul_fft_get_dom_hz();
            if (hz) fmt_int(val, (int32_t)hz);
            else str_cpy(val, "--", 7);
            *unit = hz ? "HZ" : "";
            *ratio = hz ? clamp((int32_t)hz * 1000 / 8000, 0, 1000) : 0;
            return hz > 0u;
        } else if (c == 2u) {
            int32_t bal = ((int32_t)rl - (int32_t)ll) / 2;
            duell_fmt_signed(val, bal);
            *ratio = clamp((bal + 64) * 1000 / 127, 0, 1000);
            return ll > 0u || rl > 0u;
        } else {
            str_cpy(val, "RST", 7);
            *ratio = 0;
            return 0;
        }
    }
    default:
        return 0;
    }
}

static void duell_ui_knob(uint32_t g, uint32_t c, int32_t s)
{
    if (fumi_ui_page(g)) {
        fumi_ui_knob(g, c, s);
        return;
    }
    if (skiff_ui_page(g)) {
        skiff_ui_knob(g, c, s);
        return;
    }
    if (ts_ui_page(g)) {
        ts_ui_knob(g, c, s);
        return;
    }
    if (ul_smat_ui_page(g)) {
        ul_smat_ui_knob(g, c, s);
        return;
    }
    if (ul_zdf_ui_page(g)) {
        ul_zdf_ui_knob(g, c, s);
        return;
    }
    if (ul_modseq_ui_page(g)) {
        ul_modseq_ui_knob(g, c, s);
        return;
    }
    if (ul_dual_ui_page(g)) {
        ul_dual_ui_knob(g, c, s);
        return;
    }
    if (ul_perf5_ui_page(g)) {
        ul_perf5_ui_knob(g, c, s);
        return;
    }
    if (ul_lote08_ui_page(g)) {
        ul_lote08_ui_knob(g, c, s);
        return;
    }
    if (ul_l45_ui_page(g)) {
        ul_l45_ui_knob(g, c, s);
        return;
    }
    if (ul_modpro_ui_page(g)) {
        ul_modpro_ui_knob(g, c, s);
        return;
    }
    if (g == GR_VAPRO_PRO) {
        ul_vapro_ui_knob(c, s);
        ui.force = 1;
        return;
    }
    if (ul_wave_pro_ui_page(g)) {
        ul_wave_pro_ui_knob(g, c, s);
        return;
    }
    if (ul_wp_ui_page(g)) {
        ul_wp_ui_knob(g, c, s);
        return;
    }
    if (ul_v547_ui_page(g)) {
        ul_v547_ui_knob(g, c, s);
        return;
    }
    if (ul_h8_tmpl_ui_page(g)) {
        ul_h8_tmpl_ui_knob(g, c, s);
        return;
    }
    if (ul_tape_ui_page(g)) {
        ul_tape_ui_knob(g, c, s);
        return;
    }
    uint32_t ti = song.sel % NTRK;
    ul_duell_trk_t *d = &ul_ext.duell[ti];
    if (!s)
        return;
    c &= 3u;
    switch (g) {
    case GR_SUB:
        if (c == 0u) d->sub_lvl = (uint8_t)clamp((int32_t)d->sub_lvl + s * 2, 0, 127);
        else if (c == 1u) d->sub_wave = (uint8_t)clamp((int32_t)d->sub_wave + (s > 0 ? 1 : -1), 0, 3);
        else if (c == 2u) d->sub_oct = (uint8_t)clamp((int32_t)d->sub_oct + (s > 0 ? 1 : -1), 0, 2);
        else d->sub_harm = (uint8_t)clamp((int32_t)d->sub_harm + s * 2, 0, 127);
        break;
    case GR_TWIN1:
        if (c == 0u) d->f2_type = (uint8_t)clamp((int32_t)d->f2_type + (s > 0 ? 1 : -1), 0, F2_N - 1);
        else if (c == 1u) duell_f2_cut_set(d, duell_f2_cut_get(d) + s * 2);
        else if (c == 2u) d->f2_res = (uint8_t)clamp((int32_t)d->f2_res + s * 2, 0, 127);
        else d->f2_drv = (uint8_t)clamp((int32_t)d->f2_drv + s * 2, 0, 127);
        break;
    case GR_TWIN2:
        if (c == 0u) d->f2_route = (uint8_t)(s > 0 ? 1u : 0u);
        else if (c == 1u) d->f2_blend = (int8_t)(clamp(63 + (int32_t)d->f2_blend + s * 2, -64, 63) - 63);
        else if (c == 2u) d->f2_link = (uint8_t)clamp((int32_t)d->f2_link + (s > 0 ? 1 : -1), 0, F2L_N - 1);
        else d->f2_env = (int8_t)clamp((int32_t)d->f2_env + s * 2, -64, 63);
        break;
    case GR_VOICE4:
        if (c == 0u) d->drift = (uint8_t)clamp((int32_t)d->drift + s * 2, 0, 127);
        else if (c == 1u) duell_trim_set(d, duell_trim_get(d) + s * 2);
        else if (c == 2u) d->f2_ktrk = (uint8_t)clamp((int32_t)d->f2_ktrk + s * 2, 0, 127);
        else TSEL->p[P_DETUNE] = (int16_t)clamp((int32_t)TSEL->p[P_DETUNE] + s * 2, 0, 127);
        break;
    case GR_CYC1:
        if (c == 0u) d->cyc_mode = (uint8_t)(s > 0 ? 1u : 0u);
        else if (c == 1u) duell_cyc_rise_set(d, duell_cyc_rise_get(d) + s * 2);
        else if (c == 2u) duell_cyc_fall_set(d, duell_cyc_fall_get(d) + s * 2);
        else d->cyc_curve = (int8_t)clamp((int32_t)d->cyc_curve + s * 2, -64, 63);
        break;
    case GR_CYC2:
        if (c == 0u) d->cyc_sync = (uint8_t)(s > 0 ? 1u : 0u);
        break;
    case GR_DLY3:
        if (c == 0u) ul_ext.dly_ev = (uint8_t)clamp((int32_t)ul_ext.dly_ev + (s > 0 ? 1 : -1), 0, 2);
#ifdef UNLEASHED_UL_GURU_B3_EXT_H
        else if (c == 1u) ul_ext.duell_rsv[0] = (uint8_t)clamp((int32_t)ul_ext.duell_rsv[0] + (s > 0 ? 1 : -1), 0, (int32_t)UL_RE201_NMODES);
#endif
        break;
    case GR_MAS2:
        if (c == 0u) ul_ext.duck_src = (uint8_t)clamp((int32_t)ul_ext.duck_src + (s > 0 ? 1 : -1), 0, 3);
        else if (c == 1u) ul_ext.duck_ch = (uint8_t)clamp((int32_t)ul_ext.duck_ch + (s > 0 ? 1 : -1), 0, 16);
        else if (c == 2u) ul_ext.duck_note = (uint8_t)clamp((int32_t)ul_ext.duck_note + s, 0, 128);
        break;
    case GR_MAC1: {
        int8_t prev = ul_mac_v[ti][c];
        ul_mac_v[ti][c] = (int8_t)clamp((int32_t)ul_mac_v[ti][c] + s * 3, -100, 100);
        ul_tape_on_macro_edit(ti, c, prev, ul_mac_v[ti][c]);
        break;
    }
    case GR_MAC2:
        if (c == 0u) {
            int8_t prev = ul_mac_v[ti][4];
            ul_mac_v[ti][4] = (int8_t)clamp((int32_t)ul_mac_v[ti][4] + s * 3, -100, 100);
            ul_tape_on_macro_edit(ti, 4u, prev, ul_mac_v[ti][4]);
        }
        else if (c == 1u) ul_ext.lyr_xfade = (uint8_t)clamp((int32_t)ul_ext.lyr_xfade + s * 2, 0, 100);
        else if (c == 2u) ul_ext.parts_duel = (uint8_t)(s > 0 ? 1u : 0u);
        else ul_ext.mph_wild = (uint8_t)(s > 0 ? 1u : 0u);
        break;
    case GR_MAC3:
        if (c < 3u) {
            int8_t prev = ul_mac_v[ti][5u + c];
            ul_mac_v[ti][5u + c] = (int8_t)clamp((int32_t)ul_mac_v[ti][5u + c] + s * 3, -100, 100);
            ul_tape_on_macro_edit(ti, 5u + c, prev, ul_mac_v[ti][5u + c]);
        }
        else if (s != 0) ul_duell_reset_macros(ti);
        break;
    case GR_FFT_SPEC:
        if (c == 3u && s != 0) ul_fft_reset();
        break;
    default:
        break;
    }
    ui.force = 1;
}

/* Inline extra columns on CHORUS (K3/K4), REVERB (K4), MASTER (K3/K4) */
static int duell_inline_slot(const page_t *pg, uint32_t c)
{
    uint32_t id0 = pg->id[0];
    if (id0 == G_CRATE && (c == 2u || c == 3u)) return 1;
    if (id0 == G_RTYPE && c == 3u) return 1;
    if (id0 == G_DRLVL && (c == 2u || c == 3u)) return 1;
#ifdef UNLEASHED_UL_GURU_B3_EXT_H
    if (pg->eng == ENGI_P600 + 1u && id0 == P_FM3_ATK && c == 3u) return 1;
#endif
    return 0;
}

static int duell_inline_card(const page_t *pg, uint32_t c, const char **lb, char *val, const char **unit, int32_t *ratio)
{
    uint32_t id0 = pg->id[0];
    *unit = "";
    if (id0 == G_CRATE && c == 2u) {
        *lb = "MODE";
        str_cpy(val, ul_ext.bbd_on ? "BBD" : "STD", 7);
        *ratio = ul_ext.bbd_on ? 1000 : 0;
        return ul_ext.bbd_on != 0;
    }
    if (id0 == G_CRATE && c == 3u) {
        *lb = "HISS";
        str_cpy(val, ul_ext.bbd_hiss ? "ON" : "OFF", 7);
        *ratio = ul_ext.bbd_hiss ? 1000 : 0;
        return ul_ext.bbd_on && ul_ext.bbd_hiss;
    }
    if (id0 == G_RTYPE && c == 3u) {
        *lb = "LOCUT";
        fmt_int(val, ul_ext.rev_locut);
        *ratio = (int32_t)ul_ext.rev_locut * 1000 / 127;
        return ul_ext.rev_locut > 0;
    }
    if (id0 == G_DRLVL && c == 2u) {
        *lb = "WARM";
        fmt_int(val, ul_ext.warm_amt);
        *unit = "%";
        *ratio = (int32_t)ul_ext.warm_amt * 1000 / 100;
        return ul_ext.warm_amt > 0;
    }
    if (id0 == G_DRLVL && c == 3u) {
        *lb = "BMONO";
        fmt_int(val, ul_ext.bass_mono);
        *unit = "%";
        *ratio = (int32_t)ul_ext.bass_mono * 1000 / 100;
        return ul_ext.bass_mono > 0;
    }
#ifdef UNLEASHED_UL_GURU_B3_EXT_H
    if (pg->eng == ENGI_P600 + 1u && id0 == P_FM3_ATK && c == 3u) {
        uint32_t pm2 = ul_ext.p6[song.sel % NTRK].rsv % UL_PMD2_N;
        *lb = "PM D2";
        str_cpy(val, N_UL_GURU_PMD2[pm2], 7);
        *ratio = (int32_t)pm2 * 1000 / (int32_t)(UL_PMD2_N - 1u);
        return pm2 != 0u;
    }
#endif
    return 0;
}

static void duell_inline_knob(const page_t *pg, uint32_t c, int32_t s)
{
    uint32_t id0 = pg->id[0];
    if (!s) return;
    if (id0 == G_CRATE && c == 2u) ul_ext.bbd_on = (uint8_t)(s > 0 ? 1u : 0u);
    else if (id0 == G_CRATE && c == 3u) ul_ext.bbd_hiss = (uint8_t)(s > 0 ? 1u : 0u);
    else if (id0 == G_RTYPE && c == 3u) ul_ext.rev_locut = (uint8_t)clamp((int32_t)ul_ext.rev_locut + s * 2, 0, 127);
    else if (id0 == G_DRLVL && c == 2u) ul_ext.warm_amt = (uint8_t)clamp((int32_t)ul_ext.warm_amt + s * 2, 0, 100);
    else if (id0 == G_DRLVL && c == 3u) ul_ext.bass_mono = (uint8_t)clamp((int32_t)ul_ext.bass_mono + s * 2, 0, 100);
#ifdef UNLEASHED_UL_GURU_B3_EXT_H
    else if (pg->eng == ENGI_P600 + 1u && id0 == P_FM3_ATK && c == 3u) {
        uint32_t ti = song.sel % NTRK;
        ul_ext.p6[ti].rsv = (uint8_t)clamp((int32_t)ul_ext.p6[ti].rsv + (s > 0 ? 1 : -1), 0, (int32_t)UL_PMD2_N - 1);
    }
#endif
    ui.force = 1;
}

static void graph_duell_vocod(uint16_t c)
{
    uint32_t ti = song.sel % NTRK, i;
    const ul_voc_trk_t *vc = &ul_voc_cfg[ti];
    int32_t gw = (int32_t)(cv_w ? cv_w : 240u);
    int32_t h = (int32_t)graph_h();
    int tall = (h >= 165), hd_y = (h >= 280), hd_w = (gw >= 340);
    int32_t cw_full = gw - 20;
    int active = (vc->src != VOC_OFF);
    int muted = ((vc->flags & VOC_F_MUTE_MOD) != 0u);
    int32_t hdr_h = hd_y ? 22 : 15, bdg_w = hd_w ? 84 : 62;
    int32_t fb_y = hd_y ? 28 : 22, fb_h = hd_y ? 24 : 18;
    int32_t well_y = (tall && vc->src == VOC_FILE) ? (fb_y + fb_h + 4) : fb_y;
    int32_t well_bot = tall ? (h - (hd_y ? 62 : 42)) : (h - (hd_y ? 28 : 22));
    int32_t well_h = well_bot - well_y;
    int32_t b_stride = (cw_full - 8) / 20, b_x0 = 10 + (cw_full - b_stride * 20) / 2;
    int32_t bar_w = (b_stride >= 16) ? 6 : 4;
    uint16_t car_col = c ? c : T_THEME;
    char b[28];
    if (well_h < 28) well_h = 28;

    cv_text_on(10, hd_y ? 6 : 4, &AF_S, "20-BAND VOCODER", T_THEME, T_SURF);
    cv_rrect(gw - 10 - bdg_w, 3, bdg_w, hdr_h, 3, active ? T_ACCENT : T_RAISE, T_SURF);
    cv_text_in(gw - 10 - bdg_w, 3 + CAP_IN(S, hdr_h), bdg_w, &AF_S, ul_voc_src_names[vc->src % VOC_SRC_N], active ? T_INK : T_TEXT,
               active ? T_ACCENT : T_RAISE);

    if (tall && vc->src == VOC_FILE) {
        int32_t pb_w = hd_w ? 130 : 74, pb_x = gw - 14 - pb_w;
        cv_rrect(10, fb_y, cw_full, fb_h, 3, T_BG, T_SURF);
        if (ul_voc_file.loaded) {
            str_cpy(b, ul_voc_file.fmt_tag[0] ? ul_voc_file.fmt_tag : "AUD", 5);
            str_cpy(b + str_len(b), " ", 2);
            str_cpy(b + str_len(b), ul_voc_file.name, sizeof b - str_len(b));
            cv_text_fit(14, fb_y + CAP_IN(S, fb_h), &AF_S, b, ul_voc_file.playing ? T_ACCENT : T_TEXT, T_BG, pb_x - 20);
        } else {
            cv_text_fit(14, fb_y + CAP_IN(S, fb_h), &AF_S, "NO FILE (FILES>WAV)", T_DIM, T_BG, pb_x - 20);
        }
        cv_rrect(pb_x, fb_y + (fb_h - 8) / 2, pb_w, 8, 2, T_RAISE, T_BG);
        if (ul_voc_file.loaded && ul_voc_file.len > 0u) {
            int32_t pw = clamp((int32_t)(((uint64_t)ul_voc_file.pos * (uint32_t)pb_w) / ul_voc_file.len), 2, pb_w);
            cv_rrect(pb_x, fb_y + (fb_h - 8) / 2, pw, 8, 2, ul_voc_file.playing ? T_ACCENT : T_THEME, T_RAISE);
        }
    }

    cv_rrect(10, well_y, cw_full, well_h, 4, T_BG, T_SURF);
    {
        int32_t py0 = well_y + 4, bot = well_y + well_h - 4, ph = bot - py0;
        int32_t f_shift = ((int32_t)vc->formant * 4) / 25;
        int32_t f_ctr = clamp(10 + f_shift, 0, 19);
        int32_t f_x = b_x0 + f_ctr * b_stride + bar_w;
        int32_t pk = clamp((int32_t)ul_voc_telem[ti], 0, 32767);
        int has_bands = 0;
        uint32_t fr = ui.frame / 2u;
        uint32_t scan_b = (active && (pk > 0 || song.playing) && song.playing) ? (fr % 20u) : 99u;
        for (i = 0u; i < 20u; i++) {
            if (ul_voc_mod_bands[ti][i] || ul_voc_car_bands[ti][i]) { has_bands = 1; break; }
        }
        cv_rect(14, py0 + ph / 2, cw_full - 8, 1, T_RAISE);
        cv_rect(f_x, py0, 1, ph, T_DIM);
        for (i = 0u; i < 20u; i++) {
            int32_t bx = b_x0 + (int32_t)i * b_stride;
            int32_t mod_e = 0, car_e = 0;
            int is_scan = (i == scan_b);
            if (active && has_bands) {
                mod_e = clamp((int32_t)ul_voc_mod_bands[ti][i], 0, 127);
                car_e = clamp((int32_t)ul_voc_car_bands[ti][i], 0, 127);
            } else if (active && pk > 0) {
                int32_t d_ctr = (int32_t)i - f_ctr;
                int32_t ad = d_ctr < 0 ? -d_ctr : d_ctr;
                int32_t bell = clamp(120 - ad * 8, 20, 120);
                int32_t base_e = clamp((pk * 80 / 32767), 12, 114);
                mod_e = clamp((base_e * bell) / 120 + (int32_t)vc->mix / 6, 4, 120);
                car_e = clamp((mod_e * (55 + (int32_t)vc->release / 3)) / 100, 4, 120);
            }
            int32_t mh = mod_e ? clamp(mod_e * ph / 127, 2, ph) : 2;
            int32_t ch = car_e ? clamp(car_e * ph / 127, 2, ph) : 2;
            cv_rect(bx, bot - mh, bar_w, mh, (active && mod_e) ? (is_scan ? T_TEXT : (muted ? T_MID : T_ACCENT)) : T_DIM);
            cv_rect(bx + bar_w, bot - ch, bar_w, ch, (active && car_e) ? (is_scan ? T_ACCENT : car_col) : T_RAISE);
        }
    }

    if (tall) {
        int32_t ty = h - (hd_y ? 56 : 38);
        int32_t py = h - (hd_y ? 30 : 22), ph_c = hd_y ? 24 : 18;
        int is_mic = (vc->src == VOC_EXT);
        int is_file = (vc->src == VOC_FILE);
        int is_loop = (ul_voc_file.loop != 0u);
        uint16_t file_bg = is_file ? (ul_voc_file.playing ? T_ACCENT : T_THEME) : T_RAISE;

        str_cpy(b, "MIX ", sizeof b);
        fmt_int(b + 4, (int32_t)vc->mix);
        str_cpy(b + str_len(b), "%", sizeof b - str_len(b));
        cv_text_on(10, ty, &AF_S, b, active ? T_TEXT : T_MID, T_SURF);

        str_cpy(b, "FRM ", sizeof b);
        duell_fmt_signed(b + 4, (int32_t)vc->formant);
        cv_text_in(10, ty, cw_full, &AF_S, b, vc->formant ? T_ACCENT : T_MID, T_SURF);

        str_cpy(b, "GN ", sizeof b);
        duell_fmt_signed(b + 3, (int32_t)vc->mod_gain);
        cv_text_r(gw - 10, ty, &AF_S, b, vc->mod_gain ? T_TEXT : T_MID, T_SURF);

        {
            int32_t u_w = (cw_full - 18) / 6;
            int32_t x0 = 10, s = u_w + 3;
            int32_t gw_g = (gw - 10 - (x0 + 4 * s) - 3) / 2;
            cv_rrect(x0, py, u_w, ph_c, 3, is_mic ? T_ACCENT : T_RAISE, T_SURF);
            cv_text_in(x0, py + CAP_IN(S, ph_c), u_w, &AF_S, "MIC", is_mic ? T_INK : T_TEXT, is_mic ? T_ACCENT : T_RAISE);

            cv_rrect(x0 + s, py, u_w, ph_c, 3, file_bg, T_SURF);
            cv_text_in(x0 + s, py + CAP_IN(S, ph_c), u_w, &AF_S, "FILE", is_file ? T_INK : T_TEXT, file_bg);

            cv_rrect(x0 + 2 * s, py, u_w, ph_c, 3, is_loop ? T_THEME : T_RAISE, T_SURF);
            cv_text_in(x0 + 2 * s, py + CAP_IN(S, ph_c), u_w, &AF_S, "LOOP", is_loop ? T_INK : T_TEXT, is_loop ? T_THEME : T_RAISE);

            cv_rrect(x0 + 3 * s, py, u_w, ph_c, 3, muted ? T_WARN : T_RAISE, T_SURF);
            cv_text_in(x0 + 3 * s, py + CAP_IN(S, ph_c), u_w, &AF_S, "MUTE", muted ? T_INK : T_TEXT, muted ? T_WARN : T_RAISE);

            cv_rrect(x0 + 4 * s, py, gw_g, ph_c, 3, T_RAISE, T_SURF);
            cv_text_in(x0 + 4 * s, py + CAP_IN(S, ph_c), gw_g, &AF_S, "G-", T_TEXT, T_RAISE);

            cv_rrect(x0 + 4 * s + gw_g + 3, py, gw_g, ph_c, 3, T_RAISE, T_SURF);
            cv_text_in(x0 + 4 * s + gw_g + 3, py + CAP_IN(S, ph_c), gw_g, &AF_S, "G+", T_TEXT, T_RAISE);
        }
    } else {
        str_cpy(b, "MIX ", sizeof b);
        fmt_int(b + 4, (int32_t)vc->mix);
        str_cpy(b + str_len(b), "%", sizeof b - str_len(b));
        cv_text_on(10, h - 18, &AF_S, b, active ? T_TEXT : T_MID, T_SURF);

        str_cpy(b, "FRM ", sizeof b);
        duell_fmt_signed(b + 4, (int32_t)vc->formant);
        cv_text_in(10, h - 18, cw_full, &AF_S, b, vc->formant ? T_ACCENT : T_MID, T_SURF);

        str_cpy(b, "REL ", sizeof b);
        fmt_int(b + 4, (int32_t)vc->release);
        cv_text_r(gw - 10, h - 18, &AF_S, b, T_MID, T_SURF);
    }
}

static void graph_duell_dly3(uint16_t c)
{
    static const char *const N_EV[3] = {"EV:OFF", "EV:RND", "EV:OCT"};
    int32_t gw = (int32_t)(cv_w ? cv_w : 240u);
    int32_t h = (int32_t)graph_h();
    int32_t hd_y = (h >= 280), hd_w = (gw >= 340), cw_full = gw - 20;
    int32_t ev = clamp(ul_ext.dly_ev, 0, 2);
    int32_t mix = clamp(song.g[G_DMIX], 0, 127);
#ifdef UNLEASHED_UL_GURU_B3_EXT_H
    uint32_t rm = ul_ext.duell_rsv[0] % (UL_RE201_NMODES + 1u);
    uint8_t mask = rm ? UL_RE201_MODE_MASK[rm - 1u] : 0u;
    const char *mn = rm ? N_UL_RE201_MODE[rm - 1u] : "OFF";
#else
    uint32_t rm = 0u;
    uint8_t mask = 0u;
    const char *mn = "OFF";
#endif
    int active = (rm != 0u && mix > 0);
    int32_t tall = (h >= 165);
    int32_t hdr_h = hd_y ? 22 : 15, bdg_w = hd_w ? 76 : 54, y_reel = hd_y ? 30 : 22;
    int32_t reel_h = hd_y ? 156 : (tall ? 88 : (h - 50));
    int32_t cy = y_reel + reel_h / 2 - 2;
    int32_t rad = hd_y ? 46 : (tall ? 26 : 16);
    int32_t cx_l = 10 + cw_full * 27 / 100, cx_r = 10 + cw_full * 73 / 100;
    uint32_t fr = ui.frame / 2u;
    uint32_t rate_spd = 0x04000000u + (uint32_t)(12 - clamp(song.g[G_DTIME], 0, 11)) * 0x00A00000u;
    uint32_t rot = (active && song.playing) ? (fr * rate_spd) : 0u;
    int32_t r_idx, k;

    cv_text_on(10, hd_y ? 6 : 4, &AF_S, "TAPE ECHO 3H", T_THEME, T_SURF);
    cv_rrect(gw - 10 - bdg_w, 3, bdg_w, hdr_h, 3, active ? T_ACCENT : T_RAISE, T_SURF);
    cv_text_in(gw - 10 - bdg_w, 3 + CAP_IN(S, hdr_h), bdg_w, &AF_S, mn, active ? T_INK : T_TEXT, active ? T_ACCENT : T_RAISE);

    cv_rrect(10, y_reel, cw_full, reel_h, 4, T_BG, T_SURF);
    for (r_idx = 0; r_idx < 2; r_idx++) {
        int32_t cx = r_idx == 0 ? cx_l : cx_r;
        int32_t px0 = cx + rad, py0 = cy;
        for (k = 1; k <= 24; k++) {
            uint32_t th = (uint32_t)k * (0xFFFFFFFFu / 24u);
            int32_t nx = cx + ((sine_i(th + 0x40000000u) * rad) >> 15);
            int32_t ny = cy + ((sine_i(th) * rad) >> 15);
            cv_line(px0, py0, nx, ny, active ? (uint16_t)c : T_MID);
            px0 = nx;
            py0 = ny;
        }
        for (k = 0; k < 3; k++) {
            uint32_t sp = rot + (uint32_t)k * 0x55555555u + (uint32_t)r_idx * 0x20000000u;
            int32_t sx = cx + ((sine_i(sp + 0x40000000u) * (rad - 4)) >> 15);
            int32_t sy = cy + ((sine_i(sp) * (rad - 4)) >> 15);
            cv_line(cx, cy, sx, sy, active ? T_ACCENT : T_DIM);
        }
        cv_rrect(cx - 4, cy - 4, 8, 8, 4, T_RAISE, T_BG);
    }
    cv_rect(cx_l, cy + rad, cx_r - cx_l, 2, active ? T_TEXT : T_DIM);

    if (tall) {
        static const char *const HL[3] = {"H1 1.00", "H2 1.94", "H3 2.91"};
        int32_t hy = y_reel + reel_h + (hd_y ? 10 : 6), hh = hd_y ? 56 : 38;
        int32_t hw = (cw_full - 10) / 3;
        for (k = 0; k < 3; k++) {
            int32_t hx = 10 + k * (hw + 5);
            int on = active && (((mask >> k) & 1u) != 0u);
            uint16_t hbg = on ? T_THEME : T_BG;
            uint16_t hfg = on ? T_INK : T_MID;
            cv_rrect(hx, hy, hw, hh, 3, hbg, T_SURF);
            cv_text_in(hx, hy + (hd_y ? 8 : 5), hw, &AF_S, HL[k], hfg, hbg);
            cv_text_in(hx, hy + (hd_y ? 32 : 20), hw, &AF_S, on ? "ACTIVE" : "IDLE", on ? T_INK : T_DIM, hbg);
        }
        {
            int32_t sy = hy + hh + (hd_y ? 10 : 8), sh = h - (hd_y ? 28 : 22) - sy;
            int sp_on = active && ((mask & 0x08u) != 0u);
            int32_t amp = (sp_on && song.playing) ? clamp((mix * (hd_y ? 12 : 6)) / 127, 2, hd_y ? 12 : 6) : 0;
            int32_t k_cnt = 20, ks = (cw_full - 16) / k_cnt;
            cv_rrect(10, sy, cw_full, sh, 4, T_BG, T_SURF);
            cv_text_on(16, sy + 6, &AF_S, "SPRING TANK", sp_on ? T_ACCENT : T_MID, T_BG);
            cv_text_r(gw - 16, sy + 6, &AF_S, sp_on ? "ON" : "OFF", sp_on ? T_ACCENT : T_DIM, T_BG);
            for (k = 0; k < k_cnt; k++) {
                int32_t sx = 18 + k * ks;
                int32_t py_s = sy + (hd_y ? 28 : 20) + (sh - (hd_y ? 32 : 24)) / 2;
                int32_t sy_pt = py_s + (amp ? ((sine_i(((uint32_t)k * 28u + (fr * 4u)) << 24) * amp) >> 15) : ((k & 1) ? -2 : 2));
                cv_rect(sx, sy_pt, ks - 4 > 4 ? ks - 4 : 6, 3, sp_on ? T_ACCENT : T_DIM);
            }
        }
    } else {
        for (k = 0; k < 3; k++) {
            int32_t hx = 34 + k * 66;
            int on = active && (((mask >> k) & 1u) != 0u);
            cv_rrect(hx, y_reel + reel_h + 3, 40, 10, 2, on ? T_ACCENT : T_RAISE, T_SURF);
        }
    }

    cv_text_on(10, h - (hd_y ? 22 : 18), &AF_S, N_EV[ev], ev ? T_ACCENT : T_MID, T_SURF);
    cv_text_r(gw - 10, h - (hd_y ? 22 : 18), &AF_S, active ? "TAPE LOOP" : "BYPASS", active ? T_TEXT : T_DIM, T_SURF);
}

static void graph_duell_master(const track_t *t, uint16_t c, int is_mas2)
{
    static uint8_t pk_l, pk_r;
    static const char *const N_DSRC[4] = {"INT", "MIDI", "ALL", "PUMP"};
    int32_t gw = (int32_t)(cv_w ? cv_w : 240u);
    int32_t h = (int32_t)graph_h();
    int32_t hd_y = (h >= 280), hd_w = (gw >= 340), cw_full = gw - 20;
    int32_t comp_mode = clamp(song.g[G_DRLVL], 0, 5);
    int32_t duck_amt = clamp(song.g[G_DRREV], 0, 127);
    int32_t tall = (h >= 165);
    uint8_t fl = 0u, fr = 0u;
    int32_t lvl, lvr, gr_w, lim_on = (ul_mlim.on && ul_mlim.s8 > 0);
    uint32_t fr_t = ui.frame / 2u;
    int32_t i;
    char b[28];

    ul_fft_get_lr(&fl, &fr);
    {
        int32_t mq = (int32_t)clamp(song.master_q12 >> 5, 0, 100);
        int32_t tp = t ? (int32_t)clamp(t->peak * 100 / 32767, 0, 100) : 0;
#ifdef UNLEASHED_UL_EBUR128_H
        int32_t ebu_pk = ul_lufs_master.sample_rate ? (int32_t)clamp((int32_t)(ul_lufs_master.true_peak_lin * 100.0f), 0, 100) : 0;
        if (ebu_pk > mq) mq = ebu_pk;
#endif
        lvl = clamp(fl > mq ? (int32_t)fl : (mq > tp ? mq : tp), 0, 100);
        lvr = clamp(fr > mq ? (int32_t)fr : (mq > tp ? mq : tp), 0, 100);
    }
    if (lvl >= (int32_t)pk_l) pk_l = (uint8_t)lvl;
    else if (pk_l > 1u) pk_l -= 2u;
    if (lvr >= (int32_t)pk_r) pk_r = (uint8_t)lvr;
    else if (pk_r > 1u) pk_r -= 2u;

    cv_text_on(10, hd_y ? 6 : 4, &AF_S, is_mas2 ? "SIDECHAIN DUCK" : "MASTER DYNAMICS", T_THEME, T_SURF);
    {
        const char *badge = is_mas2 ? N_DSRC[ul_ext.duck_src & 3u] : N_MCOMP[comp_mode];
        int hot = is_mas2 ? (ul_ext.duck_src != 0) : (comp_mode != 0);
        int32_t hdr_h = hd_y ? 22 : 15, bdg_w = hd_w ? 76 : 58;
        cv_rrect(gw - 10 - bdg_w, 3, bdg_w, hdr_h, 3, hot ? T_ACCENT : T_RAISE, T_SURF);
        cv_text_in(gw - 10 - bdg_w, 3 + CAP_IN(S, hdr_h), bdg_w, &AF_S, badge, hot ? T_INK : T_TEXT, hot ? T_ACCENT : T_RAISE);
    }

    int32_t vy = hd_y ? 30 : 24, vh = hd_y ? 64 : (tall ? 44 : 32);
    {
        int32_t mx = 28, mw = cw_full - 24, db2_x = mx + (mw * 88) / 100;
        int32_t lw = (lvl * mw) / 100, rw = (lvr * mw) / 100;
        int32_t plx = mx + ((int32_t)pk_l * mw) / 100, prx = mx + ((int32_t)pk_r * mw) / 100;
        int32_t y_l = hd_y ? (vy + 10) : (vy + 5), y_r = hd_y ? (vy + 36) : (vy + (tall ? 24 : 18));
        cv_rrect(10, vy, cw_full, vh, 4, T_BG, T_SURF);
        cv_text_on(15, y_l, &AF_S, "L", T_MID, T_BG);
        cv_text_on(15, y_r, &AF_S, "R", T_MID, T_BG);
        cv_rect(mx, y_l + 3, mw, hd_y ? 10 : 7, T_RAISE);
        if (lw > 0) cv_rect(mx, y_l + 3, lw, hd_y ? 10 : 7, c);
        cv_rect(mx, y_r + 3, mw, hd_y ? 10 : 7, T_RAISE);
        if (rw > 0) cv_rect(mx, y_r + 3, rw, hd_y ? 10 : 7, T_THEME);
        cv_rect(db2_x, vy + 3, 1, vh - 6, T_ACCENT);
        if (pk_l > 2u) cv_rect(clamp(plx, mx, mx + mw - 2), y_l + 2, 2, hd_y ? 12 : 9, T_TEXT);
        if (pk_r > 2u) cv_rect(clamp(prx, mx, mx + mw - 2), y_r + 2, 2, hd_y ? 12 : 9, T_TEXT);
        if (tall)
            cv_text_r(gw - 14, vy + (hd_y ? 22 : 15), &AF_S, "-2dB", T_ACCENT, T_BG);
    }

    int32_t gy = vy + vh + (hd_y ? 10 : 6), gh_c = hd_y ? 30 : 22;
    {
        int32_t g_x = hd_w ? 96 : 72, g_span = cw_full - (g_x - 10) - 8;
        gr_w = clamp((ul_mc.gr16 >> 6) + (ul_mlim.s8 * 4), 0, g_span);
        cv_rrect(10, gy, cw_full, gh_c, 3, T_BG, T_SURF);
        cv_text_on(15, gy + CAP_IN(S, gh_c), &AF_S, "COMP GR", T_MID, T_BG);
        cv_rect(g_x, gy + (gh_c - 6) / 2, g_span, 6, T_RAISE);
        if (gr_w > 0)
            cv_rect(g_x + g_span - gr_w, gy + (gh_c - 6) / 2, gr_w, 6, lim_on ? T_ACCENT : T_THEME);
    }

    if (tall) {
        int32_t dy0 = gy + gh_c + (hd_y ? 10 : 6), dh = h - (hd_y ? 28 : 24) - dy0;
        int32_t py = dy0 + (hd_y ? 26 : 18), ph = dh - (hd_y ? 32 : 24);
        int32_t px0 = 16, pw = cw_full - 12, prev_x = px0, prev_y = py + 2;
        int32_t duck_pct = (duck_amt * 100 + 63) / 127;
        int32_t live_dip = clamp((32768 - ul_duck_gain) * 31 / 32768, 0, 31);
        cv_rrect(10, dy0, cw_full, dh, 4, T_BG, T_SURF);
        cv_text_on(16, dy0 + 4, &AF_S, "SIDECHAIN DUCK TRACE", T_MID, T_BG);
        str_cpy(b, "DK ", sizeof b);
        fmt_int(b + 3, duck_pct);
        str_cpy(b + str_len(b), "%", sizeof b - str_len(b));
        cv_text_r(gw - 16, dy0 + 4, &AF_S, b, duck_amt ? T_ACCENT : T_DIM, T_BG);
        for (i = 0; i <= 26; i++) {
            int32_t beat_u = (int32_t)(((uint32_t)i * 2u) % 26u);
            int32_t dip = (duck_amt > 0) ? ((25 - beat_u) * 31 / 25 * duck_amt / 127) : 0;
            int32_t total_dip = clamp(dip > live_dip ? dip : live_dip, 0, 31);
            int32_t xx = px0 + (i * pw) / 26;
            int32_t yy = py + 2 + (total_dip * (ph - 6)) / 31;
            if (i > 0)
                cv_line_t(prev_x, prev_y, xx, yy, duck_amt ? T_ACCENT : T_DIM, 2);
            prev_x = xx;
            prev_y = yy;
        }
        if (song.playing) {
            int32_t cur_x = px0 + (int32_t)(((fr_t * 2u) % 27u) * (uint32_t)pw / 26u);
            cv_rect(cur_x, py, 2, ph, T_ACCENT);
        }
    }

    if (is_mas2) {
        str_cpy(b, "CH:", sizeof b);
        if (!ul_ext.duck_ch) str_cpy(b + 3, "OMNI", sizeof b - 3);
        else fmt_int(b + 3, ul_ext.duck_ch);
        cv_text_on(10, h - (hd_y ? 22 : 18), &AF_S, b, T_MID, T_SURF);
        str_cpy(b, "NOTE:", sizeof b);
        if (!ul_ext.duck_note) str_cpy(b + 5, "ANY", sizeof b - 5);
        else note_name(b + 5, (uint32_t)(ul_ext.duck_note - 1u));
        cv_text_r(gw - 10, h - (hd_y ? 22 : 18), &AF_S, b, T_TEXT, T_SURF);
    } else {
        str_cpy(b, "WARM ", sizeof b);
        fmt_int(b + 5, (int32_t)ul_ext.warm_amt);
        str_cpy(b + str_len(b), "%", sizeof b - str_len(b));
        cv_text_on(10, h - (hd_y ? 22 : 18), &AF_S, b, ul_ext.warm_amt ? T_ACCENT : T_MID, T_SURF);
        str_cpy(b, "BMONO ", sizeof b);
        fmt_int(b + 6, (int32_t)ul_ext.bass_mono);
        str_cpy(b + str_len(b), "%", sizeof b - str_len(b));
        cv_text_r(gw - 10, h - (hd_y ? 22 : 18), &AF_S, b, ul_ext.bass_mono ? T_THEME : T_MID, T_SURF);
    }
}

static void graph_duell_sub(uint32_t ti, uint16_t c)
{
    const ul_duell_trk_t *d = &ul_ext.duell[ti];
    int32_t gw = (int32_t)(cv_w ? cv_w : 240u);
    int32_t h = (int32_t)graph_h();
    int32_t wide = (h >= 150), hd_y = (h >= 280), hd_w = (gw >= 340), cw_full = gw - 20;
    int32_t lvl = clamp((int32_t)d->sub_lvl, 0, 127);
    int32_t harm = clamp((int32_t)d->sub_harm, 0, 127);
    uint32_t sw = d->sub_wave & 3u;
    uint32_t so = (uint32_t)clamp((int32_t)d->sub_oct, 0, 2);
    int32_t hdr_h = hd_y ? 22 : 15, bdg_w = hd_w ? 76 : 54;
    int32_t wtop = wide ? (hd_y ? 30 : 22) : 4;
    int32_t wh = wide ? (hd_y ? 168 : (h >= 210 ? 90 : (h - 60))) : (h - 10);
    int32_t wcy = wtop + wh / 2, wamp = wh / 2 - 6;
    int32_t x, py = wcy, w_span = cw_full - 8;
    char b[24];

    if (wide) {
        cv_text_on(10, hd_y ? 6 : 4, &AF_S, "SUB OSCILLATOR", T_THEME, T_SURF);
        cv_rrect(gw - 10 - bdg_w, 3, bdg_w, hdr_h, 3, lvl ? T_ACCENT : T_RAISE, T_SURF);
        cv_text_in(gw - 10 - bdg_w, 3 + CAP_IN(S, hdr_h), bdg_w, &AF_S, lvl ? N_SUB_WAVE[sw] : "OFF", lvl ? T_INK : T_TEXT, lvl ? T_ACCENT : T_RAISE);
        cv_rrect(10, wtop, cw_full, wh, 4, T_BG, T_SURF);
    }
    cv_rect(14, wcy, w_span, 1, T_RAISE);
    for (x = 0; x < w_span; x += 2) {
        uint32_t cyc = 1u + so;
        uint32_t ph = (uint32_t)x * (0xFFFFFFFFu / ((uint32_t)w_span / cyc));
        int32_t w = 0;
        if (sw == 0u) w = sine_i(ph);
        else if (sw == 1u) { int32_t t = (int32_t)(ph >> 16); w = (t < 32768 ? t * 2 - 32768 : 98304 - t * 2); }
        else if (sw == 2u) w = ph < 0x80000000u ? 32767 : -32767;
        else w = (int32_t)(ph >> 16) - 32768;
        if (harm > 0) {
            int32_t h2 = sine_i(ph * 2u);
            w = w + (((h2 - w) * harm) / 256);
        }
        int32_t sc = lvl ? (24 + lvl * 76 / 127) : 14;
        int32_t yy = clamp(wcy - ((w * wamp / 32768) * sc / 100), wtop + 4, wtop + wh - 4);
        if (x > 0) cv_line_t(14 + x - 2, py, 14 + x, yy, lvl ? c : T_DIM, 2);
        py = yy;
    }

    if (wide && h >= 210) {
        int32_t sy = wtop + wh + (hd_y ? 12 : 8), sh = h - (hd_y ? 28 : 24) - sy;
        int32_t nd_w = hd_w ? 72 : 44, sum_w = hd_w ? 82 : 50;
        int32_t nd_h = hd_y ? 28 : 18, sum_h = hd_y ? 34 : 22;
        int32_t sum_x = 16 + nd_w + (hd_w ? 64 : 38), flt_x = gw - 18 - nd_w;
        int32_t y_m = sy + (hd_y ? 32 : 20), y_o = y_m + nd_h + (hd_y ? 10 : 6);
        int32_t y_s = (y_m + y_o + nd_h - sum_h) / 2;
        cv_rrect(10, sy, cw_full, sh, 4, T_BG, T_SURF);
        cv_text_on(16, sy + 6, &AF_S, "OCTAVE MIXER FLOW", T_MID, T_BG);
        cv_rrect(16, y_m, nd_w, nd_h, 2, T_RAISE, T_BG);
        cv_text_in(16, y_m + CAP_IN(S, nd_h), nd_w, &AF_S, "MAIN", T_TEXT, T_RAISE);
        cv_rrect(16, y_o, nd_w, nd_h, 2, lvl ? T_ACCENT : T_RAISE, T_BG);
        cv_text_in(16, y_o + CAP_IN(S, nd_h), nd_w, &AF_S, N_SUB_OCT[so], lvl ? T_INK : T_DIM, lvl ? T_ACCENT : T_RAISE);
        cv_line(16 + nd_w, y_m + nd_h / 2, sum_x, y_s + sum_h / 2, T_MID);
        cv_line(16 + nd_w, y_o + nd_h / 2, sum_x, y_s + sum_h / 2, lvl ? T_ACCENT : T_DIM);
        cv_rrect(sum_x, y_s, sum_w, sum_h, 3, lvl ? c : T_RAISE, T_BG);
        cv_text_in(sum_x, y_s + CAP_IN(S, sum_h), sum_w, &AF_S, "SUM", lvl ? ((c == T_DIM) ? T_TEXT : T_INK) : T_DIM, lvl ? c : T_RAISE);
        cv_line(sum_x + sum_w, y_s + sum_h / 2, flt_x, y_s + sum_h / 2, T_MID);
        cv_rrect(flt_x, y_s, nd_w, sum_h, 3, T_RAISE, T_BG);
        cv_text_in(flt_x, y_s + CAP_IN(S, sum_h), nd_w, &AF_S, "FLT", T_TEXT, T_RAISE);
        {
            int32_t bar_w = cw_full - (hd_w ? 96 : 64);
            int32_t bw = clamp(lvl * bar_w / 127, 2, bar_w);
            cv_rect(16, sy + sh - (hd_y ? 14 : 10), bar_w, hd_y ? 8 : 5, T_RAISE);
            if (lvl > 0) cv_rect(16, sy + sh - (hd_y ? 14 : 10), bw, hd_y ? 8 : 5, T_ACCENT);
            fmt_int(b, (lvl * 100 + 63) / 127);
            str_cpy(b + str_len(b), "%", sizeof b - str_len(b));
            cv_text_r(gw - 16, sy + sh - (hd_y ? 20 : 12), &AF_S, b, lvl ? T_ACCENT : T_DIM, T_BG);
        }
    }
    if (wide) {
        str_cpy(b, "OCT ", sizeof b);
        str_cpy(b + 4, N_SUB_OCT[so], sizeof b - 4);
        cv_text_on(10, h - (hd_y ? 22 : 18), &AF_S, b, T_MID, T_SURF);
        str_cpy(b, "HARM ", sizeof b);
        fmt_int(b + 5, harm);
        cv_text_r(gw - 10, h - (hd_y ? 22 : 18), &AF_S, b, harm ? T_ACCENT : T_MID, T_SURF);
    }
}

static void graph_duell_voice4(uint32_t ti, uint16_t c)
{
    const track_t *t = &trk[ti];
    const ul_duell_trk_t *d = &ul_ext.duell[ti];
    int32_t gw = (int32_t)(cv_w ? cv_w : 240u);
    int32_t h = (int32_t)graph_h(), wide = (h >= 150), hd_y = (h >= 280), hd_w = (gw >= 340);
    int32_t cw_full = gw - 20;
    int32_t vmode = clamp(t->p[P_VOICE], 0, 3);
    static const char *const VM[4] = {"POLY", "MONO", "LEG", "UNIS"};
    uint32_t i, vc = 0u;
    char b[24];

    for (i = 0u; i < NVOICE; i++)
        if (t->v[i].active) vc++;

    if (wide) {
        int32_t hdr_h = hd_y ? 22 : 15, bdg_w = hd_w ? 76 : 54;
        cv_text_on(10, hd_y ? 6 : 4, &AF_S, "VOICE ALLOCATION", T_THEME, T_SURF);
        cv_rrect(gw - 10 - bdg_w, 3, bdg_w, hdr_h, 3, vc ? T_ACCENT : T_RAISE, T_SURF);
        cv_text_in(gw - 10 - bdg_w, 3 + CAP_IN(S, hdr_h), bdg_w, &AF_S, VM[vmode], vc ? T_INK : T_TEXT, vc ? T_ACCENT : T_RAISE);
    }

    /* 8x4 (32-voice) polyphony allocation grid */
    int32_t gy = wide ? (hd_y ? 30 : 22) : 6, gh_box = hd_y ? 148 : (wide ? 78 : (h - 14));
    {
        int32_t ch = clamp((gh_box - 14) / 4, 10, hd_y ? 32 : 16);
        int32_t cs = (cw_full - 12) / 8, x0 = 10 + (cw_full - cs * 8) / 2;
        cv_rrect(10, gy, cw_full, gh_box, 4, T_BG, T_SURF);
        for (i = 0u; i < NVOICE && i < 32u; i++) {
            int32_t col_i = (int32_t)(i & 7u), row_i = (int32_t)(i >> 3);
            int32_t vx = x0 + col_i * cs + 2, vy = gy + 6 + row_i * (ch + 2);
            int act = t->v[i].active != 0u;
            uint16_t vc_col = act ? (i == t->m_vi ? T_ACCENT : c) : T_RAISE;
            cv_rrect(vx, vy, cs - 4, ch, 2, vc_col, T_BG);
        }
    }

    if (wide) {
        int32_t dy = gy + gh_box + (hd_y ? 10 : 6), dh = h - (hd_y ? 28 : 24) - dy;
        int32_t drift = clamp((int32_t)d->drift, 0, 127);
        int32_t detune = clamp((int32_t)t->p[P_DETUNE], 0, 127);
        int32_t mid_y = dy + (hd_y ? 28 : 22) + (dh - (hd_y ? 34 : 28)) / 2;
        int32_t cs_b = (cw_full - 16) / 8, x0_b = 10 + (cw_full - cs_b * 8) / 2;
        cv_rrect(10, dy, cw_full, dh, 4, T_BG, T_SURF);
        cv_text_on(16, dy + 4, &AF_S, "ANALOG DRIFT & DETUNE", T_MID, T_BG);
        str_cpy(b, "V:", sizeof b);
        fmt_int(b + 2, (int32_t)vc);
        str_cpy(b + str_len(b), "/32", sizeof b - str_len(b));
        cv_text_r(gw - 16, dy + 4, &AF_S, b, vc ? T_ACCENT : T_DIM, T_BG);
        cv_rect(16, mid_y, cw_full - 12, 1, T_RAISE);
        for (i = 0u; i < 8u; i++) {
            int32_t bx = x0_b + (int32_t)i * cs_b + 4;
            int32_t sp = ((int32_t)i - 3) * (8 + detune * 24 / 127 + drift * 12 / 127) / 4;
            int32_t bh = clamp(sp < 0 ? -sp : sp, 3, (dh - (hd_y ? 40 : 32)) / 2);
            int32_t top = sp >= 0 ? mid_y - bh : mid_y;
            cv_rrect(bx, top, cs_b - 8, bh, 2, (t->v[i].active) ? T_ACCENT : c, T_BG);
        }

        str_cpy(b, "DRF ", sizeof b); fmt_int(b + 4, drift);
        cv_text_on(10, h - (hd_y ? 22 : 18), &AF_S, b, drift ? T_TEXT : T_MID, T_SURF);
        str_cpy(b, "TRM ", sizeof b); duell_fmt_signed(b + 4, duell_trim_get(d) - 64);
        cv_text_in(10, h - (hd_y ? 22 : 18), cw_full, &AF_S, b, T_MID, T_SURF);
        str_cpy(b, "DTN ", sizeof b); fmt_int(b + 4, detune);
        cv_text_r(gw - 10, h - (hd_y ? 22 : 18), &AF_S, b, detune ? T_ACCENT : T_MID, T_SURF);
    }
}

static void graph_duell_voice5(uint32_t ti, uint16_t c)
{
    const ul_lv_cfg_t *lv = &ul_lv_cfg[ti];
    const ul_lv_rt_t *rt = &ul_lv_rt[ti];
    int32_t gw = (int32_t)(cv_w ? cv_w : 240u);
    int32_t h = (int32_t)graph_h(), wide = (h >= 150), hd_y = (h >= 280), hd_w = (gw >= 340);
    int32_t cw_full = gw - 20;
    int32_t top_y = wide ? (hd_y ? 30 : 22) : 4, top_h = hd_y ? 148 : (wide ? 76 : (h - 8)), top_mid = top_y + top_h / 2;
    int32_t cs_16 = (cw_full - 12) / 16, x0_16 = 10 + (cw_full - cs_16 * 16) / 2;
    uint32_t i;
    char b[24];
    (void)c;

    if (wide) {
        int32_t hdr_h = hd_y ? 22 : 15, bdg_w = hd_w ? 84 : 62;
        cv_text_on(10, hd_y ? 6 : 4, &AF_S, rt->sost_on ? "VOICE PRO [SOST]" : "VOICE PRO MATRIX", T_THEME, T_SURF);
        cv_rrect(gw - 10 - bdg_w, 3, bdg_w, hdr_h, 3, lv->snap_mode ? T_ACCENT : T_RAISE, T_SURF);
        cv_text_in(gw - 10 - bdg_w, 3 + CAP_IN(S, hdr_h), bdg_w, &AF_S, lv->snap_mode ? "SNAP DCA" : "VCA ENV",
                   lv->snap_mode ? T_INK : T_TEXT, lv->snap_mode ? T_ACCENT : T_RAISE);
        cv_rrect(10, top_y, cw_full, top_h, 4, T_BG, T_SURF);
    }
    cv_line(14, top_mid, gw - 14, top_mid, T_DIM);
    for (i = 0u; i < 16u; i++) {
        int32_t x = x0_16 + (int32_t)i * cs_16 + (cs_16 - 7) / 2;
        int32_t py = top_mid - ((int32_t)rt->v_pan[i] * (top_h / 2 - 8)) / 64;
        int live = trk[ti].v[i].active != 0u;
        cv_line(x + 3, top_mid, x + 3, py, live ? T_THEME : T_DIM);
        cv_rrect(x, py - 3, hd_w ? 9 : 7, 6, 2, live ? T_ACCENT : T_RAISE, wide ? T_BG : T_SURF);
    }
    if (wide) {
        int32_t my = top_y + top_h + (hd_y ? 10 : 6), mh = h - (hd_y ? 28 : 24) - my;
        int32_t ymid = my + (hd_y ? 26 : 18) + (mh - (hd_y ? 30 : 22)) / 2;
        cv_rrect(10, my, cw_full, mh, 4, T_BG, T_SURF);
        cv_text_on(16, my + 4, &AF_S, "VOICEMOD 1..16", T_MID, T_BG);
        cv_text_r(gw - 16, my + 4, &AF_S, N_VMOD[lv->vmod_mode % VMOD_N], lv->vmod_mode ? T_ACCENT : T_DIM, T_BG);
        cv_line(14, ymid, gw - 14, ymid, T_RAISE);
        for (i = 0u; i < 16u; i++) {
            int32_t x = x0_16 + (int32_t)i * cs_16 + 1;
            int32_t bw = cs_16 - 4 > 4 ? cs_16 - 4 : 6;
            int32_t vv = ((int32_t)lv->vmod_val[i] * (int32_t)lv->vmod_amt) / 100;
            int32_t max_b = (mh - (hd_y ? 36 : 26)) / 2;
            int32_t bh = clamp(vv * max_b / 64, -max_b, max_b);
            if (bh >= 0) cv_rrect(x, ymid - bh, bw, bh + 2, 1, T_THEME, T_BG);
            else         cv_rrect(x, ymid, bw, (-bh) + 2, 1, T_ACCENT, T_BG);
        }
        str_cpy(b, "PAN ", sizeof b);
        str_cpy(b + 4, N_PMAP[lv->pan_map % PMAP_N], sizeof b - 4);
        cv_text_on(10, h - (hd_y ? 22 : 18), &AF_S, b, lv->pan_map ? T_TEXT : T_MID, T_SURF);
        str_cpy(b, "AMT ", sizeof b);
        fmt_int(b + 4, lv->vmod_amt);
        str_cpy(b + str_len(b), "%", sizeof b - str_len(b));
        cv_text_r(gw - 10, h - (hd_y ? 22 : 18), &AF_S, b, lv->vmod_amt ? T_ACCENT : T_MID, T_SURF);
    }
}

static void graph_duell_sk_env2(uint32_t ti, uint16_t c)
{
    const ul_skiff_trk_t *sk = &ul_ext.sk[ti];
    int32_t gw = (int32_t)(cv_w ? cv_w : 240u);
    int32_t h = (int32_t)graph_h(), wide = (h >= 150), hd_y = (h >= 280), cw_full = gw - 20;
    int32_t span_w = cw_full - 10;
    int32_t top = wide ? (hd_y ? 34 : 26) : 24, bot = wide ? (h - (hd_y ? 30 : 24)) : 88;
    int32_t a = 6 + sk->eg2_atk * (span_w * 22 / 100) / 127;
    int32_t d = 8 + sk->eg2_dec * (span_w * 22 / 100) / 127;
    int32_t r = 8 + sk->eg2_rel * (span_w * 26 / 100) / 127;
    int32_t sy = bot - sk->eg2_sus * (bot - top) / 127;
    int32_t x0 = 14, x3 = x0 + span_w - r, x1 = x0 + a, x2 = x1 + d;
    uint16_t fill = ux_mix(wide ? T_BG : T_SURF, c, 24);
    uint32_t vi, act_vi = 0u;
    int found = 0;
    char b[24];
    if (x2 > x3) x2 = x3;

    if (wide) {
        cv_text_on(10, hd_y ? 6 : 4, &AF_S, "ENV 2 -> MOD MATRIX", T_THEME, T_SURF);
        cv_rrect(10, hd_y ? 28 : 22, cw_full, h - (hd_y ? 56 : 46), 4, T_BG, T_SURF);
    } else {
        cv_text(8, 4, &AF_S, "ENV 2 -> MOD MATRIX", c);
    }
    cv_rect(x0, bot + 2, span_w, 1, T_RAISE);
    if (x1 > x0) {
        int32_t ix;
        for (ix = 1; ix <= a; ix++) {
            int32_t yy = bot - (bot - top) * ix / a;
            if (yy < bot) cv_rect(x0 + ix, yy, 1, bot - yy, fill);
        }
    }
    cv_line_t(x0, bot, x1, top, c, 2);
    cv_line_t(x1, top, x2, sy, c, 2);
    cv_line_t(x2, sy, x3, sy, c, 2);
    cv_line_t(x3, sy, x0 + span_w, bot, c, 2);

    /* Live ENV 2 stage/level playhead dot */
    for (vi = 0u; vi < NVOICE; vi++) {
        if (trk[ti].v[vi].active && sk_v_stage2[ti][vi] > 0u) { act_vi = vi; found = 1; break; }
    }
    if (found) {
        uint8_t stg = sk_v_stage2[ti][act_vi];
        int32_t lvl1000 = clamp((int32_t)((int64_t)sk_v_env2[ti][act_vi] * 1000 >> 24), 0, 1000);
        int32_t sus1000 = (int32_t)sk->eg2_sus * 1000 / 127;
        int32_t dy = clamp(bot - lvl1000 * (bot - top) / 1000, top, bot);
        int32_t dx = x2;
        if (stg == 1u) dx = x0 + (a * lvl1000) / 1000;
        else if (stg == 2u) {
            dx = (lvl1000 > sus1000 + 12 && (1000 - sus1000) > 0)
               ? (x1 + ((1000 - lvl1000) * (x2 - x1)) / (1000 - sus1000))
               : ((x2 + x3) / 2);
        } else if (stg == 3u) {
            int32_t rf = sus1000 > 0 ? clamp(1000 - lvl1000 * 1000 / sus1000, 0, 1000) : 1000;
            dx = x3 + (r * rf) / 1000;
        }
        cv_rect(dx, top, 1, bot - top, T_ACCENT);
        cv_rrect(dx - 3, dy - 3, 7, 7, 3, T_ACCENT, wide ? T_BG : T_SURF);
    }
    if (wide) {
        cv_text_r(gw - 10, hd_y ? 6 : 4, &AF_S, found ? (sk_v_stage2[ti][act_vi] == 1u ? "ATK" : sk_v_stage2[ti][act_vi] == 2u ? "DEC" : "REL") : "IDLE",
                  found ? T_ACCENT : T_DIM, T_SURF);
        str_cpy(b, "A:", sizeof b); fmt_int(b + 2, sk->eg2_atk);
        str_cpy(b + str_len(b), " D:", sizeof b - str_len(b)); fmt_int(b + str_len(b), sk->eg2_dec);
        cv_text_on(10, h - (hd_y ? 22 : 18), &AF_S, b, T_MID, T_SURF);
        str_cpy(b, "S:", sizeof b); fmt_int(b + 2, sk->eg2_sus);
        str_cpy(b + str_len(b), " R:", sizeof b - str_len(b)); fmt_int(b + str_len(b), sk->eg2_rel);
        cv_text_r(gw - 10, h - (hd_y ? 22 : 18), &AF_S, b, T_TEXT, T_SURF);
    }
}

static void graph_duell_tides(uint32_t ti, uint16_t c)
{
    const ul_ar_trk_t *ar = &ul_ar_cfg[ti];
    int32_t gw = (int32_t)(cv_w ? cv_w : 240u);
    int32_t h = (int32_t)graph_h(), wide = (h >= 150), hd_y = (h >= 280), hd_w = (gw >= 340);
    int32_t cw_full = gw - 20, pw = cw_full - 12;
    int32_t top = wide ? (hd_y ? 34 : 26) : 18, bot = wide ? (h - (hd_y ? 30 : 24)) : (h - 8), mid = (top + bot) / 2;
    int32_t amp = (bot - top) / 2 - 4;
    float pw_f = ul_clampf((float)(ar->t2_slope ? ar->t2_slope : 50u) * 0.01f, 0.02f, 0.98f);
    float fold01 = ar->t2_smooth > 50u ? ((float)(ar->t2_smooth - 50u) * 0.02f) : 0.0f;
    int32_t px = 16, py = mid;
    uint32_t i, vi, act_vi = 0u;
    int found = 0;

    if (wide) {
        int32_t hdr_h = hd_y ? 22 : 15, bdg_w = hd_w ? 84 : 62;
        cv_text_on(10, hd_y ? 6 : 4, &AF_S, "TIDES 2 SLOPE GEN", T_THEME, T_SURF);
        cv_rrect(gw - 10 - bdg_w, 3, bdg_w, hdr_h, 3, T_ACCENT, T_SURF);
        cv_text_in(gw - 10 - bdg_w, 3 + CAP_IN(S, hdr_h), bdg_w, &AF_S, T2M_NAMES[ar->t2_mode % T2M_N], T_INK, T_ACCENT);
        cv_rrect(10, hd_y ? 28 : 22, cw_full, h - (hd_y ? 56 : 46), 4, T_BG, T_SURF);
    } else {
        cv_text(8, 4, &AF_S, "TIDES 2 SLOPE", c);
        cv_text_r(gw - 10, 4, &AF_S, T2M_NAMES[ar->t2_mode % T2M_N], T_ACCENT, T_SURF);
    }
    cv_line(16, mid, 16 + pw, mid, T_DIM);
    for (i = 0u; i <= 52u; i++) {
        float ph = (float)i / 52.0f;
        float u = t2_shape_ramp(t2_skewed_ramp(ph, pw_f), ar->t2_shape);
        float b = u * 2.0f - 1.0f;
        if (fold01 > 0.0f) b = t2_fold_wave(b, fold01);
        int32_t x = 16 + (int32_t)(i * (uint32_t)pw / 52u);
        int32_t yy = clamp(mid - (int32_t)(ul_clampf(b, -1.0f, 1.0f) * (float)amp), top + 2, bot - 2);
        if (i > 0u) cv_line_t(px, py, x, yy, c, 2);
        px = x; py = yy;
    }
    /* Live Tides2 phase playhead */
    for (vi = 0u; vi < NVOICE; vi++) {
        if (trk[ti].v[vi].active) { act_vi = vi; found = 1; break; }
    }
    if (found) {
        float ph = ul_clampf(ul_zdf_v[ti][act_vi].phase, 0.0f, 1.0f);
        float u = t2_shape_ramp(t2_skewed_ramp(ph, pw_f), ar->t2_shape);
        float b = u * 2.0f - 1.0f;
        if (fold01 > 0.0f) b = t2_fold_wave(b, fold01);
        int32_t cx = clamp(16 + (int32_t)(ph * (float)pw), 16, 16 + pw);
        int32_t cy = clamp(mid - (int32_t)(ul_clampf(b, -1.0f, 1.0f) * (float)amp), top + 2, bot - 2);
        cv_rect(cx, top + 2, 1, bot - top - 4, T_ACCENT);
        cv_rrect(cx - 3, cy - 3, 7, 7, 3, T_ACCENT, wide ? T_BG : T_SURF);
    }
    if (wide) {
        char ft[24];
        str_cpy(ft, "SLP ", sizeof ft); fmt_int(ft + 4, ar->t2_slope);
        str_cpy(ft + str_len(ft), "%", sizeof ft - str_len(ft));
        cv_text_on(10, h - (hd_y ? 22 : 18), &AF_S, ft, T_MID, T_SURF);
        str_cpy(ft, "SHP ", sizeof ft); fmt_int(ft + 4, ar->t2_shape);
        cv_text_r(gw - 10, h - (hd_y ? 22 : 18), &AF_S, ft, T_TEXT, T_SURF);
    }
}

static void graph_duell_shaper(uint32_t ti, uint16_t c)
{
    uint32_t tgt = ul_ui_shp_tgt[ti] & 1u;
    uint32_t nd = ul_ui_shp_node[ti] % UL_SHP_NODES;
    const ul_shaper_t *sp = &ul_lfo_shp[ti][tgt];
    int32_t gw = (int32_t)(cv_w ? cv_w : 240u);
    int32_t h = (int32_t)graph_h(), wide = (h >= 150), hd_y = (h >= 280), hd_w = (gw >= 340);
    int32_t cw_full = gw - 20, pw = cw_full - 12;
    int32_t top = wide ? (hd_y ? 34 : 26) : 18, bot = wide ? (h - (hd_y ? 30 : 24)) : (h - 8), mid = (top + bot) / 2;
    int32_t amp = (bot - top) / 2 - 4;
    int32_t px = 16, py = mid;
    uint32_t i;

    if (wide) {
        int32_t hdr_h = hd_y ? 22 : 15, bdg_w = hd_w ? 76 : 54;
        cv_text_on(10, hd_y ? 6 : 4, &AF_S, tgt ? "SHAPER LFO 2" : "SHAPER LFO 1", T_THEME, T_SURF);
        cv_rrect(gw - 10 - bdg_w, 3, bdg_w, hdr_h, 3, T_ACCENT, T_SURF);
        cv_text_in(gw - 10 - bdg_w, 3 + CAP_IN(S, hdr_h), bdg_w, &AF_S, SHP_MODE_NAMES[sp->mode % SHP_MODE_N], T_INK, T_ACCENT);
        cv_rrect(10, hd_y ? 28 : 22, cw_full, h - (hd_y ? 56 : 46), 4, T_BG, T_SURF);
    } else {
        cv_text(8, 4, &AF_S, tgt ? "SHAPER LFO2" : "SHAPER LFO1", c);
    }
    cv_line(16, mid, 16 + pw, mid, T_DIM);
    for (i = 0u; i <= 52u; i++) {
        uint32_t ph = (uint32_t)(((uint64_t)i * 0xFFFFFFFFu) / 52u);
        int32_t yv = ul_shaper_eval(ti, tgt, ph);
        int32_t x = 16 + (int32_t)(i * (uint32_t)pw / 52u);
        int32_t y = clamp(mid - (yv * amp) / 32767, top + 2, bot - 2);
        if (i > 0u) cv_line_t(px, py, x, y, c, 2);
        px = x; py = y;
    }
    for (i = 0u; i < UL_SHP_NODES; i++) {
        int32_t nx = 16 + (int32_t)(i * (uint32_t)pw / UL_SHP_NODES);
        int32_t ny = clamp(mid - ((int32_t)sp->val[i] * amp) / 100, top + 2, bot - 2);
        cv_rrect(nx - 2, ny - 2, 5, 5, 1, i == nd ? T_ACCENT : T_TEXT, wide ? T_BG : T_SURF);
    }
    {
        uint32_t cur_ph = tgt ? lfo2_st[ti].ph : trk[ti].lfo_ph;
        int32_t cur_v = ul_shaper_eval(ti, tgt, cur_ph);
        int32_t cx = clamp(16 + (int32_t)(((uint64_t)cur_ph * (uint32_t)pw) >> 32), 16, 16 + pw);
        int32_t cy = clamp(mid - (cur_v * amp) / 32767, top + 2, bot - 2);
        cv_rect(cx, top + 2, 1, bot - top - 4, T_ACCENT);
        cv_rrect(cx - 3, cy - 3, 7, 7, 3, T_ACCENT, wide ? T_BG : T_SURF);
    }
    if (wide) {
        char ft[24];
        str_cpy(ft, "NODE ", sizeof ft); fmt_int(ft + 5, (int32_t)nd + 1);
        cv_text_on(10, h - (hd_y ? 22 : 18), &AF_S, ft, T_MID, T_SURF);
        str_cpy(ft, "VAL ", sizeof ft); duell_fmt_signed(ft + 4, sp->val[nd]);
        cv_text_r(gw - 10, h - (hd_y ? 22 : 18), &AF_S, ft, T_ACCENT, T_SURF);
    }
}

static void graph_duell_mseg(uint32_t ti, uint16_t c)
{
    const ul_mseg_t *cfg = &ul_mseg_cfg[ti];
    uint32_t pt = ul_ui_mseg_pt[ti] % UL_MSEG_PTS;
    uint32_t pts = (cfg->pts >= 2u && cfg->pts <= UL_MSEG_PTS) ? cfg->pts : UL_MSEG_PTS;
    int32_t gw = (int32_t)(cv_w ? cv_w : 240u);
    int32_t h = (int32_t)graph_h(), wide = (h >= 150), hd_y = (h >= 280), hd_w = (gw >= 340);
    int32_t cw_full = gw - 20, pw = cw_full - 12;
    int32_t top = wide ? (hd_y ? 34 : 26) : 18, bot = wide ? (h - (hd_y ? 30 : 24)) : (h - 8), mid = (top + bot) / 2;
    int32_t amp = (bot - top) / 2 - 4;
    int32_t nx[UL_MSEG_PTS], ny[UL_MSEG_PTS];
    uint32_t total_dur = 0u, acc = 0u, i, s;
    const ul_mseg_rt_t *act_rt = 0;

    for (i = 0u; i + 1u < pts; i++)
        total_dur += cfg->dur[i] ? (uint32_t)cfg->dur[i] : 32u;
    if (!total_dur) total_dur = 1u;

    for (i = 0u; i < NVOICE; i++) {
        if (ul_mseg_rt[ti][i].active) { act_rt = &ul_mseg_rt[ti][i]; break; }
    }

    if (wide) {
        int32_t hdr_h = hd_y ? 22 : 15, bdg_w = hd_w ? 76 : 54;
        cv_text_on(10, hd_y ? 6 : 4, &AF_S, "MSEG ENVELOPE", T_THEME, T_SURF);
        cv_rrect(gw - 10 - bdg_w, 3, bdg_w, hdr_h, 3, cfg->mode ? T_ACCENT : T_RAISE, T_SURF);
        cv_text_in(gw - 10 - bdg_w, 3 + CAP_IN(S, hdr_h), bdg_w, &AF_S, MSEG_MODE_NAMES[cfg->mode % MSEG_MODE_N],
                   cfg->mode ? T_INK : T_TEXT, cfg->mode ? T_ACCENT : T_RAISE);
        cv_rrect(10, hd_y ? 28 : 22, cw_full, h - (hd_y ? 56 : 46), 4, T_BG, T_SURF);
    } else {
        cv_text(8, 4, &AF_S, "MSEG 8-PT", c);
    }
    cv_line(16, mid, 16 + pw, mid, T_DIM);

    for (i = 0u; i < pts; i++) {
        nx[i] = 16 + (int32_t)((acc * (uint32_t)pw) / total_dur);
        ny[i] = clamp(mid - ((int32_t)cfg->lvl[i] * amp) / 100, top + 4, bot - 4);
        if (i + 1u < pts)
            acc += cfg->dur[i] ? (uint32_t)cfg->dur[i] : 32u;
    }

    /* Loop region bracket */
    if ((cfg->mode == MSEG_LOOP || cfg->mode == MSEG_PING) && cfg->loop_s < pts && cfg->loop_e < pts && cfg->loop_e > cfg->loop_s) {
        int32_t lx0 = nx[cfg->loop_s], lx1 = nx[cfg->loop_e];
        cv_rect(lx0, top + 2, lx1 - lx0 + 1, 2, T_ACCENT);
        cv_rect(lx0, top + 2, 1, bot - top - 4, T_DIM);
        cv_rect(lx1, top + 2, 1, bot - top - 4, T_DIM);
    }

    /* Draw curved segments using real dur[] & crv[] */
    for (i = 0u; i + 1u < pts; i++) {
        int32_t seg_crv = cfg->crv[i];
        int is_act_seg = (act_rt && act_rt->seg == i) || (!act_rt && i == pt);
        uint16_t scol = is_act_seg ? T_ACCENT : c;
        int32_t px = nx[i], py = ny[i];
        for (s = 1u; s <= 12u; s++) {
            int32_t t_q15 = (int32_t)(s * 32767u / 12u);
            int32_t ct = ul_mseg_curve(t_q15, seg_crv);
            int32_t xx = nx[i] + ((nx[i + 1u] - nx[i]) * (int32_t)s) / 12;
            int32_t yy = clamp(ny[i] + (((ny[i + 1u] - ny[i]) * ct) >> 15), top + 2, bot - 2);
            cv_line_t(px, py, xx, yy, scol, 2);
            px = xx; py = yy;
        }
    }

    for (i = 0u; i < pts; i++)
        cv_rrect(nx[i] - 3, ny[i] - 3, 6, 6, 1, i == pt ? T_ACCENT : c, wide ? T_BG : T_SURF);

    if (act_rt && act_rt->seg + 1u < pts) {
        uint32_t sg = act_rt->seg;
        int32_t px = nx[sg] + (int32_t)(((int64_t)(nx[sg + 1u] - nx[sg]) * (int32_t)act_rt->seg_pos) >> 16);
        int32_t py = clamp(mid - ((int32_t)act_rt->val_q15 * amp) / 32767, top + 2, bot - 2);
        cv_rect(clamp(px, 16, 16 + pw), top + 2, 1, bot - top - 4, T_ACCENT);
        cv_rrect(clamp(px, 16, 16 + pw) - 3, py - 3, 7, 7, 3, T_ACCENT, wide ? T_BG : T_SURF);
    }

    if (wide) {
        char ft[28];
        str_cpy(ft, "PT ", sizeof ft); fmt_int(ft + 3, (int32_t)pt + 1);
        str_cpy(ft + str_len(ft), " DUR:", sizeof ft - str_len(ft));
        fmt_int(ft + str_len(ft), cfg->dur[pt] ? cfg->dur[pt] : 32);
        cv_text_on(10, h - (hd_y ? 22 : 18), &AF_S, ft, T_MID, T_SURF);
        str_cpy(ft, "CRV ", sizeof ft); duell_fmt_signed(ft + 4, cfg->crv[pt]);
        cv_text_r(gw - 10, h - (hd_y ? 22 : 18), &AF_S, ft, cfg->crv[pt] ? T_ACCENT : T_TEXT, T_SURF);
    }
}

static void graph_duell_lfo_step(uint32_t ti, uint16_t c)
{
    const ul_lv_cfg_t *lv = &ul_lv_cfg[ti];
    const ul_lv_rt_t *rt = &ul_lv_rt[ti];
    uint32_t ln = clamp(lv->step_lfo_len ? (int32_t)lv->step_lfo_len : 16, 2, (int32_t)UL_LFO_STEP_N);
    int32_t gw = (int32_t)(cv_w ? cv_w : 240u);
    int32_t h = (int32_t)graph_h(), wide = (h >= 150), hd_y = (h >= 280), hd_w = (gw >= 340);
    int32_t cw_full = gw - 20, span_w = cw_full - 8;
    int32_t top_y = wide ? (hd_y ? 28 : 22) : 16, top_h = hd_y ? 168 : (wide ? 86 : (h - 24));
    int32_t top_mid = top_y + top_h / 2, max_b = top_h / 2 - 6;
    uint32_t cur_pos = rt->step_pos % ln;
    uint32_t i;
    int32_t prev_sx = 0, prev_sy = top_mid;
    char b[28];
    (void)c;

    if (wide) {
        int32_t hdr_h = hd_y ? 22 : 15, bdg_w = hd_w ? 76 : 54;
        cv_text_on(10, hd_y ? 6 : 4, &AF_S, lv->step_lfo_mode == 2u ? "STEP LFO [SEMI]" : "STEP LFO 64P", T_THEME, T_SURF);
        str_cpy(b, "LEN ", sizeof b); fmt_int(b + 4, (int32_t)ln);
        cv_rrect(gw - 10 - bdg_w, 3, bdg_w, hdr_h, 3, lv->step_lfo_mode ? T_ACCENT : T_RAISE, T_SURF);
        cv_text_in(gw - 10 - bdg_w, 3 + CAP_IN(S, hdr_h), bdg_w, &AF_S, b, lv->step_lfo_mode ? T_INK : T_TEXT, lv->step_lfo_mode ? T_ACCENT : T_RAISE);
        cv_rrect(10, top_y, cw_full, top_h, 4, T_BG, T_SURF);
    } else {
        cv_text(8, 2, &AF_S, lv->step_lfo_mode == 2u ? "STEP LFO [SEMI]" : "STEP LFO", T_TRK(ti));
    }
    cv_line(14, top_mid, 14 + span_w, top_mid, T_DIM);

    for (i = 0u; i < ln; i++) {
        int32_t bx0 = 14 + (int32_t)(i * (uint32_t)span_w / ln);
        int32_t bx1 = 14 + (int32_t)((i + 1u) * (uint32_t)span_w / ln);
        int32_t bw = (bx1 - bx0) > 2 ? (bx1 - bx0 - 1) : (bx1 - bx0);
        int32_t val = lv->step_lfo_val[i];
        int32_t yv = clamp((val * max_b) / 64, -max_b, max_b);
        int cur = (i == cur_pos);
        uint16_t bcol = cur ? T_ACCENT : T_THEME;
        if (bw < 1) bw = 1;
        if (cur)
            cv_rect(bx0, top_y + 2, bw, 3, T_ACCENT);
        if (yv >= 0) cv_rrect(bx0, top_mid - yv, bw, yv + 2, 1, bcol, wide ? T_BG : T_SURF);
        else         cv_rrect(bx0, top_mid, bw, (-yv) + 2, 1, bcol, wide ? T_BG : T_SURF);
        /* Step glide / smooth trajectory overlay */
        if (lv->step_lfo_slew > 0u) {
            int32_t cx = bx0 + bw / 2;
            int32_t sy = top_mid - yv;
            if (i > 0u)
                cv_line(prev_sx, prev_sy, cx, sy, T_TEXT);
            prev_sx = cx;
            prev_sy = sy;
        }
    }

    if (wide) {
        int32_t sy = top_y + top_h + (hd_y ? 10 : 6), sh = h - (hd_y ? 28 : 24) - sy;
        int32_t cs_8 = (cw_full - 12) / 8, x0_8 = 10 + (cw_full - cs_8 * 8) / 2;
        cv_rrect(10, sy, cw_full, sh, 4, T_BG, T_SURF);
        cv_text_on(16, sy + 4, &AF_S, "STAGGER V1-8", T_MID, T_BG);
        str_cpy(b, "GLD:", sizeof b); fmt_int(b + 4, lv->step_lfo_slew);
        str_cpy(b + str_len(b), "%", sizeof b - str_len(b));
        cv_text_r(gw - 16, sy + 4, &AF_S, b, lv->step_lfo_slew ? T_ACCENT : T_DIM, T_BG);
        for (i = 0u; i < 8u; i++) {
            int32_t x = x0_8 + (int32_t)i * cs_8 + 2;
            int32_t box_h = sh - (hd_y ? 34 : 26);
            int32_t ph = ((int32_t)i * (int32_t)lv->lfo_stagger * (box_h - 6)) / 800;
            cv_frame(x, sy + (hd_y ? 26 : 20), cs_8 - 4, box_h, T_RAISE);
            cv_rrect(x + 2, sy + (hd_y ? 26 : 20) + box_h - 4 - clamp(ph, 4, box_h - 6), cs_8 - 8, 4, 1, T_ACCENT, T_BG);
        }
        cv_text_on(10, h - (hd_y ? 22 : 18), &AF_S, lv->env_loop ? "ELOOP:ON" : "ELOOP:OFF", lv->env_loop ? T_ACCENT : T_MID, T_SURF);
        str_cpy(b, "ENVQ ", sizeof b); fmt_int(b + 5, lv->env_quant);
        cv_text_r(gw - 10, h - (hd_y ? 22 : 18), &AF_S, b, lv->env_quant ? T_TEXT : T_MID, T_SURF);
    }
}

static void graph_duell(uint32_t g, uint32_t c)
{
    uint32_t ti = song.sel % NTRK;
    if (fumi_ui_page(g)) {
        graph_fumi(g, c);
        return;
    }
    if (ul_v547_ui_page(g)) {
        ul_v547_ui_graph_left(g, (uint16_t)c);
        return;
    }
    if (g == GR_SK_ENV2) {
        graph_duell_sk_env2(ti, T_TRK(ti));
        return;
    }
    if (skiff_ui_page(g)) {
        skiff_ui_graph(g, (uint16_t)c);
        return;
    }
    if (ts_ui_page(g)) {
        ts_ui_graph(g, c);
        return;
    }
    if (ul_smat_ui_page(g)) {
        ul_smat_ui_graph(g, c);
        return;
    }
    if (g == GR_TIDES) {
        graph_duell_tides(ti, T_TRK(ti));
        return;
    }
    if (ul_zdf_ui_page(g)) {
        ul_zdf_ui_graph(g, c);
        return;
    }
    if (g == GR_SHAPER) {
        graph_duell_shaper(ti, T_TRK(ti));
        return;
    }
    if (g == GR_MSEG) {
        graph_duell_mseg(ti, T_TRK(ti));
        return;
    }
    if (ul_modseq_ui_page(g)) {
        ul_modseq_ui_graph(g, c);
        return;
    }
    if (ul_dual_ui_page(g)) {
        ul_dual_ui_graph(g, c);
        return;
    }
    if (g == GR_VOCOD) {
        graph_duell_vocod((uint16_t)c);
        return;
    }
    if (ul_perf5_ui_page(g)) {
        ul_perf5_ui_graph(g, c);
        return;
    }
    if (ul_lote08_ui_page(g)) {
        ul_lote08_ui_graph(g, c);
        return;
    }
    if (g == GR_VOICE5) {
        graph_duell_voice5(ti, (uint16_t)c);
        return;
    }
    if (g == GR_LFO_STEP) {
        graph_duell_lfo_step(ti, (uint16_t)c);
        return;
    }
    if (ul_l45_ui_page(g)) {
        ul_l45_ui_graph(g, c);
        return;
    }
    if (ul_modpro_ui_page(g)) {
        ul_modpro_ui_graph(g, c);
        return;
    }
    if (g == GR_VAPRO_PRO) {
        ul_vapro_ui_graph(c);
        return;
    }
    if (ul_wave_pro_ui_page(g)) {
        ul_wave_pro_ui_graph(g, c);
        return;
    }
    if (ul_wp_ui_page(g)) {
        ul_wp_ui_graph(g, c);
        return;
    }
    if (ul_h8_tmpl_ui_page(g)) {
        ul_h8_tmpl_ui_graph(g, c);
        return;
    }
    if (ul_tape_ui_page(g)) {
        ul_tape_ui_graph(c);
        return;
    }
    if (g == GR_DLY3) {
        graph_duell_dly3((uint16_t)c);
        return;
    }
    if (g == GR_MAS2) {
        graph_duell_master(TSEL, (uint16_t)c, 1);
        return;
    }
    if (g == GR_SUB) {
        graph_duell_sub(ti, (uint16_t)c);
        return;
    }
    if (g == GR_VOICE4) {
        graph_duell_voice4(ti, (uint16_t)c);
        return;
    }
    const ul_duell_trk_t *d = &ul_ext.duell[ti];
    int32_t gw = (int32_t)(cv_w ? cv_w : 240u);
    int32_t h = (int32_t)graph_h(), mid = h / 2, x;
    int32_t hd_w = (gw >= 340), hd_y = (h >= 280), cw_full = gw - 20;
    if (g == GR_MAC1 || g == GR_MAC2 || g == GR_MAC3) {
        static const char *const MN[8] = {"TIMB", "ENV", "FILT", "CHAR", "MOTN", "SPAC", "DRIV", "PTCH"};
        uint32_t i;
        int32_t wide = (h >= 150);
        if (wide) {
            int32_t hdr_h = hd_y ? 28 : 22;
            int32_t foot_h = hd_y ? 26 : 24;
            int32_t box_h = h - hdr_h - foot_h, wmid = hdr_h + box_h / 2;
            int32_t label_w = cw_full / 8 - 2;
            cv_text_on(10, hd_y ? 6 : 4, &AF_S, "8 HARDWARE MACROS (CC56-63)", T_THEME, T_SURF);
            cv_rrect(10, hdr_h, cw_full, box_h, 4, T_BG, T_SURF);
            cv_line(14, wmid, gw - 14, wmid, T_RAISE);
            for (i = 0; i < 8u; i++) {
                int32_t bx = 10 + ((2 * (int32_t)i + 1) * cw_full) / 16;
                int32_t mv = ul_mac_v[ti][i];
                int32_t py = wmid - (mv * (box_h / 2 - 12)) / 100;
                uint16_t col = mv ? T_THEME : T_DIM;
                cv_line(bx, wmid, bx, py, col);
                cv_rrect(bx - (hd_w ? 9 : 7), py - 3, hd_w ? 18 : 14, 6, 2, col, T_BG);
                cv_text_in(bx - label_w / 2, h - (hd_y ? 22 : 18), label_w, &AF_S, MN[i], mv ? T_TEXT : T_DIM, T_SURF);
            }
        } else {
            for (i = 0; i < 8u; i++) {
                int32_t bx = 10 + ((2 * (int32_t)i + 1) * cw_full) / 16;
                int32_t mv = ul_mac_v[ti][i];
                int32_t py = mid - (mv * (h / 2 - 8)) / 100;
                cv_line(bx, mid, bx, py, mv ? T_THEME : T_DIM);
                cv_rrect(bx - 5, py - 3, 10, 6, 2, mv ? T_THEME : T_SURF, T_SURF);
            }
        }
        (void)c;
        return;
    }
    if (g == GR_CYC1 || g == GR_CYC2) {
        int32_t wide = (h >= 150);
        int32_t hdr_h = hd_y ? 28 : 22, foot_h = hd_y ? 26 : 24;
        int32_t top = wide ? (hdr_h + 4) : 8, bot = wide ? (h - foot_h - 4) : (h - 8);
        int32_t x0 = 20, x1 = gw - 24, span = x1 - x0;
        int32_t r = duell_cyc_rise_get(d), f = duell_cyc_fall_get(d), cv = d->cyc_curve;
        int32_t split = x0 + (r * (span - 6)) / (r + f + 1);
        int32_t prev_y = bot;
        uint16_t fill = ux_mix(wide ? T_BG : T_SURF, T_THEME, 24);
        uint32_t vi, act_vi = 0u;
        int found = 0;
        if (wide) {
            int32_t pill_w = hd_w ? 72 : 54, pill_h = hd_y ? 21 : 15;
            cv_text_on(10, hd_y ? 6 : 4, &AF_S, "CYCLE ENVELOPE", T_THEME, T_SURF);
            cv_rrect(gw - 10 - pill_w, 3, pill_w, pill_h, 3, d->cyc_mode ? T_RAISE : T_ACCENT, T_SURF);
            cv_text_in(gw - 10 - pill_w, 4, pill_w, &AF_S, N_CYC_MODE[d->cyc_mode & 1u],
                       d->cyc_mode ? T_TEXT : T_INK, d->cyc_mode ? T_RAISE : T_ACCENT);
            cv_rrect(10, hdr_h, cw_full, h - hdr_h - foot_h, 4, T_BG, T_SURF);
        }
        cv_rect(14, bot + 1, gw - 28, 1, T_RAISE);
        for (x = x0 + 1; x <= x1; x += 2) {
            int32_t p = x <= split ? ((x - x0) * 32768) / (split - x0 > 0 ? split - x0 : 1)
                                   : ((x1 - x) * 32768) / (x1 - split > 0 ? x1 - split : 1);
            int32_t yv = clamp(cy_curve(p, cv * 256), 0, 32768);
            int32_t yy = bot - ((yv * (bot - top)) >> 15);
            if (yy < bot) cv_rect(x, yy, 2, bot - yy, fill);
            cv_line_t(x - 2, prev_y, x, yy, T_THEME, 2);
            prev_y = yy;
        }
        for (vi = 0u; vi < NVOICE; vi++) {
            if (trk[ti].v[vi].active && cy_st[ti][vi] > 0u) { act_vi = vi; found = 1; break; }
        }
        if (found) {
            int32_t lin_x = clamp(cy_lin[ti][act_vi] >> 9, 0, 32768);
            int32_t dx = (cy_st[ti][act_vi] == 1u) ? (x0 + (lin_x * (split - x0)) / 32768)
                                                   : (x1 - (lin_x * (x1 - split)) / 32768);
            int32_t dy = clamp(bot - (((int32_t)cy_y[ti][act_vi] * (bot - top)) >> 15), top, bot);
            cv_rect(dx, top, 1, bot - top, T_ACCENT);
            cv_rrect(dx - 3, dy - 3, 7, 7, 3, T_ACCENT, wide ? T_BG : T_SURF);
        }
        if (wide) {
            char ft[24];
            str_cpy(ft, "R:", sizeof ft); fmt_int(ft + 2, r);
            str_cpy(ft + str_len(ft), " F:", sizeof ft - str_len(ft)); fmt_int(ft + str_len(ft), f);
            cv_text_on(10, h - (hd_y ? 22 : 18), &AF_S, ft, T_MID, T_SURF);
            cv_text_r(gw - 10, h - (hd_y ? 22 : 18), &AF_S, d->cyc_sync ? "SYNC ON" : "FREE", d->cyc_sync ? T_ACCENT : T_MID, T_SURF);
        }
        return;
    }
    if (g == GR_TWIN1 || g == GR_TWIN2) {
        int32_t f1_cut = duell_f1_cut_get(TSEL);
        uint32_t lm = d->f2_link < F2L_N ? d->f2_link : (uint32_t)F2L_TWIN;
        int32_t raw_cut = duell_f2_cut_get(d);
        int32_t eff_cut = raw_cut;
        int32_t res = d->f2_res;
        int32_t f1_res = (TSEL->engine < NELEM(ENG_RES_SLOT) && ENG_RES_SLOT[TSEL->engine] < 8u)
                       ? clamp(TSEL->p[P_E0 + ENG_RES_SLOT[TSEL->engine]], 0, 127) : 0;
        int32_t f1_ty = (TSEL->engine == 0u) ? clamp(TSEL->p[P_FTYPE], 0, 2) : 0;
        int32_t tall = (h >= 150);
        int32_t x0 = 14, w = gw - 28;
        int32_t top = tall ? (hd_y ? 30 : 24) : 8, bot = tall ? (h - (hd_y ? 26 : 24)) : (h - 8), hgt = bot - top;
        int32_t i, px1 = x0, py1 = bot, px2 = x0, py2 = bot;
        if (lm == F2L_TWIN) eff_cut = clamp(raw_cut + (f1_cut - 64) / 2, 0, 127);
        else if (lm == F2L_ESC || lm == F2L_OPP) eff_cut = clamp(raw_cut - (f1_cut - 64), 0, 127);
        else if (lm == F2L_BST) { eff_cut = clamp(raw_cut + (f1_cut - 64) / 2 + 7, 0, 127); res = clamp(res + 18, 0, 127); }

        if (tall) {
            cv_text_on(10, hd_y ? 6 : 4, &AF_S, "TWIN FILTER", T_THEME, T_SURF);
#ifdef UNLEASHED_UL_V100_SERUM2_H
            {
                uint32_t ti = trk_index(TSEL) % NTRK;
                const ul_draw_flt_t *df = &ul_draw_flt[ti];
                int32_t dw = hd_w ? 60 : 48, dh = hd_y ? 20 : 13;
                int32_t dx = hd_w ? ((gw - dw) / 2) : 94;
                cv_rrect(dx, 2, dw, dh, 2, df->on ? T_ACCENT : T_BG, T_SURF);
                cv_text_in(dx, hd_y ? 3 : 4, dw, &AF_S, df->on ? "DRAW*" : "DRAW",
                           df->on ? T_INK : T_MID, df->on ? T_ACCENT : T_BG);
            }
#endif
            cv_text_r(gw - 12, hd_y ? 6 : 4, &AF_S, N_F2_LINK_LONG[lm], lm ? T_ACCENT : T_DIM, T_SURF);
        }
        cv_rect(x0, bot + 1, w, 1, T_RAISE);
        ul_fft_draw_overlay(x0, top, w, hgt, (uint16_t)c);

#ifdef UNLEASHED_UL_V100_SERUM2_H
        {
            uint32_t ti = trk_index(TSEL) % NTRK;
            const ul_draw_flt_t *df = &ul_draw_flt[ti];
            if (df->on) {
                int32_t b, pbx = x0, pby = bot - hgt / 2;
                int32_t mid_y = top + hgt / 2;
                cv_rect(x0, mid_y, w, 1, T_RAISE);
                for (b = 0; b < (int32_t)UL_DRAW_FLT_BANDS; b++) {
                    int32_t g50 = clamp((int32_t)df->gain_p50[b], 0, 100);
                    int32_t bx = x0 + (b * (w - 1)) / ((int32_t)UL_DRAW_FLT_BANDS - 1);
                    int32_t by = clamp(bot - (g50 * hgt) / 100, top, bot);
                    int32_t bar_y = by < mid_y ? by : mid_y;
                    int32_t bar_h = by < mid_y ? (mid_y - by) : (by - mid_y);
                    if (bar_h > 0)
                        cv_rect(bx - 2, bar_y, 5, bar_h, ux_mix(T_SURF, T_ACCENT, 40));
                    if (b > 0)
                        cv_line_t(pbx, pby, bx, by, T_ACCENT, 2);
                    cv_rect(bx - 1, by - 1, 3, 3, T_TEXT);
                    pbx = bx; pby = by;
                }
            }
        }
#endif

        for (i = 0; i < w; i += 2) {
            int32_t f = i * 1000 / w;
            int32_t d1 = f - (f1_cut * 1000 / 127), ad1 = d1 < 0 ? -d1 : d1;
            int32_t db1 = (f1_ty == 0 ? (d1 <= 0 ? 0 : -(ad1 * 18) / 10)
                        : f1_ty == 2 ? (d1 >= 0 ? 0 : -(ad1 * 18) / 10)
                        : -(ad1 * 15) / 10) + (f1_res * 200 / 127) * 1000 / (1000 + (ad1 * ad1) / 4);
            int32_t y1 = clamp(bot - (db1 + 480) * hgt / 720, top, bot);

            int32_t d2 = f - (eff_cut * 1000 / 127), ad2 = d2 < 0 ? -d2 : d2;
            int32_t db2 = 0, y2;
            if (!d->f2_type) db2 = 0;
            else if (d->f2_type == F2_8POLE) db2 = d2 <= 0 ? 0 : -(ad2 * 36) / 10;
            else if (d->f2_type == F2_HP) db2 = d2 >= 0 ? 0 : -(ad2 * 18) / 10;
            else if (d->f2_type == F2_BP || d->f2_type == F2_VOWEL) db2 = -(ad2 * 15) / 10;
            else if (d->f2_type == F2_NOTCH) db2 = -clamp(360 - ad2 * 2, 0, 360);
            else if (d->f2_type == F2_COMB || d->f2_type == F2_COMB_BIP) db2 = ((i * 5) % 40 < 20) ? -40 : -240;
            else db2 = d2 <= 0 ? 0 : -(ad2 * 22) / 10;
            db2 += d->f2_type ? ((res * 220 / 127) * 1000 / (1000 + (ad2 * ad2) / 4)) : 0;
            y2 = clamp(bot - (db2 + 480) * hgt / 720, top, bot);

            if (i > 0) {
                cv_line(px1, py1, x0 + i, y1, T_MID);
                cv_line_t(px2, py2, x0 + i, y2, d->f2_type ? (uint16_t)c : T_DIM, 2);
            }
            px1 = x0 + i; py1 = y1;
            px2 = x0 + i; py2 = y2;
        }
        if (tall) {
            int32_t bld = clamp(63 + (int32_t)d->f2_blend, -64, 63);
            char foot[24];
            str_cpy(foot, d->f2_route ? "PARA  BLD:" : "SERI  BLD:", sizeof foot);
            duell_fmt_signed(foot + str_len(foot), bld);
            cv_text_on(10, h - (hd_y ? 22 : 16), &AF_S, foot, T_MID, T_SURF);
            cv_text_r(gw - 12, h - (hd_y ? 22 : 16), &AF_S, N_F2_TYPE[clamp(d->f2_type, 0, F2_N - 1)], d->f2_type ? T_ACCENT : T_DIM, T_SURF);
        }
        return;
    }
    if (g == GR_FFT_SPEC) {
        ul_fft_draw_page(c);
        return;
    }
    /* Generic clean bar visualizer for SUB / VOICE4 / DLY3 / MAS2 */
    for (x = 0; x < 4; x++) {
        const char *lb, *u;
        char val[8];
        int32_t bw = hd_w ? 36 : 22;
        int32_t r = 0, bx = 10 + ((2 * x + 1) * cw_full) / 8 - bw / 2, bh;
        if (!duell_ui_card(g, (uint32_t)x, &lb, val, &u, &r))
            continue;
        if (r < 0) r = 0;
        bh = (r * (h - 14)) / 1000;
        cv_rrect(bx, (h - 7) - bh, bw, bh + 1, 2, (uint32_t)x == c ? T_THEME : T_DIM, T_SURF);
    }
}

/* 480x360 / 800x600 right-pane visualizer for TWIN FLT / TWIN 2/2 / AUDIO FM / DIGI FORMER:
 *   1. Routing diagram (OSC -> F1 -> F2 Series vs Parallel + Blend + Link vectors)
 *   2. Combined F1+F2 magnitude curves + optional live FFT overlay
 *   3. 6-curve Digital Former transfer plot (with active curve + bitcrush staircasing) */
static void duell_ui_graph_right(uint32_t g, uint32_t c)
{
    uint32_t ti = song.sel % NTRK;
    const track_t *t = &trk[ti];
    const ul_duell_trk_t *d = &ul_ext.duell[ti];
    const ul_ar_trk_t *ar = &ul_ar_cfg[ti];
    int32_t gw = (int32_t)(cv_w ? cv_w : 240u);
    int32_t h = (int32_t)graph_h();
    int32_t hd_w = (gw >= 340), hd_y = (h >= 280), cw_full = gw - 20;
    uint32_t lm = d->f2_link < F2L_N ? d->f2_link : (uint32_t)F2L_TWIN;
    int32_t f1_cut = duell_f1_cut_get(t);
    int32_t f1_res = (t->engine < NELEM(ENG_RES_SLOT) && ENG_RES_SLOT[t->engine] < 8u)
                   ? clamp(t->p[P_E0 + ENG_RES_SLOT[t->engine]], 0, 127) : 0;
    int32_t f1_ty = (t->engine == 0u) ? clamp(t->p[P_FTYPE], 0, 2) : 0;
    int32_t f2_raw = duell_f2_cut_get(d);
    int32_t f2_eff = f2_raw;
    int32_t f2_res = d->f2_res;
    int32_t blend = clamp(63 + (int32_t)d->f2_blend, -64, 63);
    int32_t wt = clamp((blend + 64) * 1000 / 127, 0, 1000);
    int32_t filt_y = hd_y ? 74 : 58;
    int32_t filt_h = hd_y ? 148 : ((h >= 210) ? 76 : 58);
    int32_t df_hdr_y = filt_y + filt_h + (hd_y ? 8 : 6);
    int32_t df_y = df_hdr_y + (hd_y ? 22 : 14);
    int32_t df_h = (h - 6) - df_y;
    uint16_t prev_bg = cv_bg;
    char bld_str[16];
    (void)g;

    if (lm == F2L_TWIN) f2_eff = clamp(f2_raw + (f1_cut - 64) / 2, 0, 127);
    else if (lm == F2L_ESC || lm == F2L_OPP) f2_eff = clamp(f2_raw - (f1_cut - 64), 0, 127);
    else if (lm == F2L_BST) { f2_eff = clamp(f2_raw + (f1_cut - 64) / 2 + 7, 0, 127); f2_res = clamp(f2_res + 18, 0, 127); }

    cv_bg = T_SURF;

    /* 1. Header & Routing Diagram */
    cv_text_on(10, 5, &AF_S, d->f2_route ? "PARA ROUTING" : "SERI ROUTING", T_THEME, T_SURF);
    cv_text_r(gw - 12, 5, &AF_S, N_F2_LINK_LONG[lm], lm ? T_ACCENT : T_DIM, T_SURF);
    cv_rect(10, hd_y ? 25 : 20, cw_full, 1, T_RAISE);

    str_cpy(bld_str, "BLD ", sizeof bld_str);
    fmt_int(bld_str + 4, wt / 10);
    str_cpy(bld_str + str_len(bld_str), "%", sizeof bld_str - str_len(bld_str));

    if (!d->f2_route) {
        if (hd_w) {
            int32_t bld_x = 206, bld_w = gw - 12 - bld_x;
            int32_t bw = clamp(wt * (bld_w - 10) / 1000, 2, bld_w - 10);
            int32_t ry = hd_y ? 29 : 24, rh = hd_y ? 22 : 16;
            int32_t ly = ry + rh / 2;
            cv_rrect(10, ry, 54, rh, 3, T_RAISE, T_SURF);
            cv_text_in(10, ry + 2, 54, &AF_S, "OSC", T_TEXT, T_RAISE);
            cv_line(66, ly, 80, ly, T_MID);
            cv_rrect(82, ry, 44, rh, 3, (uint16_t)c, T_SURF);
            cv_text_in(82, ry + 2, 44, &AF_S, "F1", T_INK, (uint16_t)c);
            cv_line(128, ly, 142, ly, T_MID);
            cv_rrect(144, ry, 44, rh, 3, d->f2_type ? T_ACCENT : T_BG, T_SURF);
            cv_text_in(144, ry + 2, 44, &AF_S, "F2", d->f2_type ? T_INK : T_DIM, d->f2_type ? T_ACCENT : T_BG);
            cv_line(190, ly, 204, ly, T_MID);
            cv_rrect(bld_x, ry, bld_w, rh, 3, T_BG, T_SURF);
            cv_text_in(bld_x, ry + 1, bld_w, &AF_S, bld_str, T_TEXT, T_BG);
            cv_rect(bld_x + 5, ry + rh - 3, bw, 2, T_ACCENT);
        } else {
            int32_t bw = clamp(wt * 81 / 1000, 2, 81);
            cv_rrect(10, 24, 34, 16, 3, T_RAISE, T_SURF);
            cv_text_in(10, 26, 34, &AF_S, "OSC", T_TEXT, T_RAISE);
            cv_line(45, 32, 54, 32, T_MID);
            cv_rrect(56, 24, 28, 16, 3, (uint16_t)c, T_SURF);
            cv_text_in(56, 26, 28, &AF_S, "F1", T_INK, (uint16_t)c);
            cv_line(85, 32, 94, 32, T_MID);
            cv_rrect(96, 24, 28, 16, 3, d->f2_type ? T_ACCENT : T_BG, T_SURF);
            cv_text_in(96, 26, 28, &AF_S, "F2", d->f2_type ? T_INK : T_DIM, d->f2_type ? T_ACCENT : T_BG);
            cv_line(125, 32, 134, 32, T_MID);
            cv_rrect(136, 24, 92, 16, 3, T_BG, T_SURF);
            cv_text_in(136, 25, 92, &AF_S, bld_str, T_TEXT, T_BG);
            cv_rect(140, 38, bw, 2, T_ACCENT);
        }
    } else {
        if (hd_w) {
            int32_t bld_x = 186, bld_w = gw - 12 - bld_x;
            int32_t bw = clamp(wt * (bld_w - 12) / 1000, 2, bld_w - 12);
            int32_t cy = hd_y ? 49 : 38;
            cv_rrect(10, cy - 10, 54, 20, 3, T_RAISE, T_SURF);
            cv_text_in(10, cy - 8, 54, &AF_S, "OSC", T_TEXT, T_RAISE);
            cv_line(66, cy, 92, cy - 12, T_MID);
            cv_line(66, cy, 92, cy + 12, T_MID);
            cv_rrect(94, cy - 21, 52, 18, 3, (uint16_t)c, T_SURF);
            cv_text_in(94, cy - 20, 52, &AF_S, "F1", T_INK, (uint16_t)c);
            cv_rrect(94, cy + 3, 52, 18, 3, d->f2_type ? T_ACCENT : T_BG, T_SURF);
            cv_text_in(94, cy + 4, 52, &AF_S, "F2", d->f2_type ? T_INK : T_DIM, d->f2_type ? T_ACCENT : T_BG);
            cv_line(148, cy - 12, 184, cy, T_MID);
            cv_line(148, cy + 12, 184, cy, T_MID);
            cv_rrect(bld_x, cy - 10, bld_w, 20, 3, T_BG, T_SURF);
            cv_text_in(bld_x, cy - 9, bld_w, &AF_S, bld_str, T_TEXT, T_BG);
            cv_rect(bld_x + 6, cy + 6, bw, 2, T_ACCENT);
        } else {
            int32_t bw = clamp(wt * 104 / 1000, 2, 104);
            cv_rrect(10, 30, 34, 16, 3, T_RAISE, T_SURF);
            cv_text_in(10, 32, 34, &AF_S, "OSC", T_TEXT, T_RAISE);
            cv_line(45, 38, 56, 29, T_MID);
            cv_line(45, 38, 56, 46, T_MID);
            cv_rrect(58, 22, 32, 14, 3, (uint16_t)c, T_SURF);
            cv_text_in(58, 23, 32, &AF_S, "F1", T_INK, (uint16_t)c);
            cv_rrect(58, 40, 32, 14, 3, d->f2_type ? T_ACCENT : T_BG, T_SURF);
            cv_text_in(58, 41, 32, &AF_S, "F2", d->f2_type ? T_INK : T_DIM, d->f2_type ? T_ACCENT : T_BG);
            cv_line(91, 29, 106, 38, T_MID);
            cv_line(91, 46, 106, 38, T_MID);
            cv_rrect(108, 30, 120, 16, 3, T_BG, T_SURF);
            cv_text_in(108, 31, 120, &AF_S, bld_str, T_TEXT, T_BG);
            cv_rect(114, 44, bw, 2, T_ACCENT);
        }
    }

    /* Link vector arrows between F1 and F2 */
    if (!d->f2_route) {
        uint16_t lcol = lm ? T_ACCENT : T_DIM;
        int32_t lx0 = hd_w ? 104 : 70, lx1 = hd_w ? 166 : 110;
        int32_t ly = hd_y ? 60 : 46;
        cv_line(lx0, ly, lx1, ly, lcol);
        if (lm == F2L_TWIN || lm == F2L_BST) {
            cv_line(lx1 - 4, ly - 3, lx1, ly, lcol); cv_line(lx1 - 4, ly + 3, lx1, ly, lcol);
            cv_line(lx0 - 4, ly - 3, lx0, ly, lcol); cv_line(lx0 - 4, ly + 3, lx0, ly, lcol);
        } else if (lm == F2L_ESC || lm == F2L_OPP) {
            cv_line(lx0 + 4, ly - 3, lx0, ly, lcol); cv_line(lx0 + 4, ly + 3, lx0, ly, lcol);
            cv_line(lx1 - 4, ly - 3, lx1, ly, lcol); cv_line(lx1 - 4, ly + 3, lx1, ly, lcol);
        }
        cv_text_on(hd_w ? 178 : 120, hd_y ? 52 : 43, &AF_S, lm ? N_F2_LINK[lm] : "UNLNK", lcol, T_SURF);
    }

    /* 2. Combined F1+F2 Magnitude Plot + Live FFT Overlay */
    cv_rrect(10, filt_y, cw_full, filt_h, 4, T_BG, T_SURF);
    cv_bg = T_BG;
    {
        int32_t x0 = 14, w = cw_full - 8, top = filt_y + 4, bot = filt_y + filt_h - 4, hgt = bot - top;
        int32_t fx1 = x0 + f1_cut * (w - 1) / 127;
        int32_t fx2 = x0 + f2_eff * (w - 1) / 127;
        int32_t i, px1 = x0, py1 = bot, px2 = x0, py2 = bot, pxc = x0, pyc = bot;
        ul_fft_draw_overlay(x0, top, w, hgt, (uint16_t)c);
        cv_rect(fx1, top, 1, hgt, T_DIM);
        if (d->f2_type) {
            cv_rect(fx2, top, 1, hgt, T_ACCENT);
            if (lm) cv_line(fx1, top + 2, fx2, top + 2, T_ACCENT);
        }
        for (i = 0; i < w; i += 2) {
            int32_t f = i * 1000 / w;
            int32_t d1 = f - (f1_cut * 1000 / 127), ad1 = d1 < 0 ? -d1 : d1;
            int32_t db1 = (f1_ty == 0 ? (d1 <= 0 ? 0 : -(ad1 * 18) / 10)
                        : f1_ty == 2 ? (d1 >= 0 ? 0 : -(ad1 * 18) / 10)
                        : -(ad1 * 15) / 10) + (f1_res * 200 / 127) * 1000 / (1000 + (ad1 * ad1) / 4);
            int32_t d2 = f - (f2_eff * 1000 / 127), ad2 = d2 < 0 ? -d2 : d2;
            int32_t db2 = 0;
            if (d->f2_type) {
                if (d->f2_type == F2_8POLE) db2 = d2 <= 0 ? 0 : -(ad2 * 36) / 10;
                else if (d->f2_type == F2_HP) db2 = d2 >= 0 ? 0 : -(ad2 * 18) / 10;
                else if (d->f2_type == F2_BP || d->f2_type == F2_VOWEL) db2 = -(ad2 * 15) / 10;
                else if (d->f2_type == F2_NOTCH) db2 = -clamp(360 - ad2 * 2, 0, 360);
                else if (d->f2_type == F2_COMB || d->f2_type == F2_COMB_BIP) db2 = ((i * 5) % 40 < 20) ? -40 : -240;
                else db2 = d2 <= 0 ? 0 : -(ad2 * 22) / 10;
                db2 += (f2_res * 220 / 127) * 1000 / (1000 + (ad2 * ad2) / 4);
            }
            int32_t dbc = !d->f2_type ? db1
                        : d->f2_route ? (db1 + (((db2 - db1) * wt) / 1000))
                                      : (db1 + ((db2 * wt) / 1000));
            int32_t y1 = clamp(bot - (db1 + 480) * hgt / 720, top, bot);
            int32_t y2 = clamp(bot - (db2 + 480) * hgt / 720, top, bot);
            int32_t yc = clamp(bot - (dbc + 480) * hgt / 720, top, bot);
            if (i > 0) {
                cv_line(px1, py1, x0 + i, y1, T_MID);
                if (d->f2_type) cv_line(px2, py2, x0 + i, y2, T_ACCENT);
                cv_line_t(pxc, pyc, x0 + i, yc, T_THEME, 2);
            }
            px1 = x0 + i; py1 = y1;
            px2 = x0 + i; py2 = y2;
            pxc = x0 + i; pyc = yc;
        }
    }

    /* 3. 6-Curve Digital Former Transfer Plot */
    cv_bg = T_SURF;
    if (df_h >= 24) {
        char hdr[28], cr_b[12];
        uint32_t k, act_k = ar->fold_type % AR_SHP_N;
        str_cpy(hdr, "DIGI: ", sizeof hdr);
        str_cpy(hdr + 6, AR_SHP_NAMES[act_k], sizeof hdr - 6);
        cv_text_on(10, df_hdr_y, &AF_S, hdr, T_THEME, T_SURF);
        str_cpy(cr_b, "CR:", sizeof cr_b);
        fmt_int(cr_b + 3, ar->bit_crush);
        cv_text_r(gw - 12, df_hdr_y, &AF_S, cr_b, ar->bit_crush ? T_ACCENT : T_DIM, T_SURF);

        cv_rrect(10, df_y, cw_full, df_h, 4, T_BG, T_SURF);
        cv_bg = T_BG;
        {
            int32_t x0 = 16, w = cw_full - 12, top = df_y + 4, bot = df_y + df_h - 4, mid = (top + bot) / 2;
            float drv = 1.0f + (float)(ar->fold_amt ? ar->fold_amt : 45u) * 0.055f;
            float mix = ul_clampf((float)(ar->fold_amt ? ar->fold_amt : 50u) * 0.02f, 0.0f, 1.0f);
            cv_rect(x0, mid, w, 1, T_GRID);
            cv_rect(x0 + w / 2, top, 1, bot - top, T_GRID);
            for (k = 0u; k < AR_SHP_N; k++) {
                uint32_t step = (k == act_k) ? 2u : 6u;
                int32_t px = x0, py = mid, i;
                uint16_t lcol = (k == act_k) ? T_ACCENT : T_RAISE;
                for (i = 0; i <= 48; i += (int32_t)step) {
                    float dry = -1.0f + 2.0f * ((float)i / 48.0f);
                    float f, ad;
                    ul_ws_eval((uint8_t)k, dry * drv, &f, &ad);
                    float y = dry + mix * (f - dry);
                    if (k == act_k && ar->bit_crush)
                        y = ul_bitcrush_quant(y, ar->bit_crush);
                    y = ul_clampf(y, -1.0f, 1.0f);
                    int32_t xx = x0 + (i * w) / 48;
                    int32_t yy = clamp(mid - (int32_t)(y * (float)((bot - top) / 2 - 1)), top, bot);
                    if (i > 0) {
                        if (k == act_k) cv_line_t(px, py, xx, yy, lcol, 2);
                        else cv_line(px, py, xx, yy, lcol);
                    }
                    px = xx; py = yy;
                }
            }
        }
    }
    cv_bg = prev_bg;
}

#endif /* UNLEASHED_DUELL_UI_C */
