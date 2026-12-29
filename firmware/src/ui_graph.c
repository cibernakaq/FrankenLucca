/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* Felucca UI: the panel (Y_GRAPH .. Y_GRAPH + H_GRAPH) between the cards and the footer: a SURF area
 * (rounded, on BG) holding the page graphs (ADSR, LFO, steps, piano roll, drum grid, scale, FX, SLICER,
 * MOD, lists: presets, user presets, patterns, project slots, song), the HOME oscilloscope, the
 * instrument diagrams; the MIXER page draws four SURF columns instead. Each graph is redrawn only when
 * graph_signature() changes. The look:
 * curves THEME (2 px), guides and empty marks RAISE, captions MID / DIM, the active thing ACCENT,
 * bars rounded; a list's selected row is a THEME bar with INK text. */
#define PANEL_X0 10                                  /* the graphs' inner area: x 10..230 */
#define PANEL_W 220
#define UIG_GX (ul_lay.graph_x)
#define GOY 11                                       /* graphs drawn on a 100 px scale sit at y 11..111 */
/* the height ADSR and LFO are drawn on: 100 px, or (MENU > LARGE's strip: draw_graph) the strip's ~ 56 */
static int32_t graph_ht = 100;
#if FELUCCA_UNLEASHED
static uint32_t uig_host_w(void)
{
    return ul_lay.scr_w ? ul_lay.scr_w : (ul_lay.host_w ? ul_lay.host_w : UL_NATIVE_W);
}
#endif
#include "ui_fm6op.c"                                /* EDIT > OPERATOR, OP ENV, OPERATOR 2: FM6's operators (their charts below) */
#if FELUCCA_UNLEASHED
#include "unleashed/p5_saadet/ui_p5.c"               /* EDIT > P5 OSC, P5 FLT, P5 ENV, P5 MOD: P5 REV4 deep edit */
#include "unleashed/qg/ui_qg.c"                      /* FX > DLY 2: Quantum GammaWave extended delay */
#include "unleashed/mi/ui_mi.c"                      /* FX > MI FX: Mutable Instruments Clouds/Beads deep controls */
#include "unleashed/gen/ui_gen.c"                    /* SEQ > GEN / GEN 2: Grids, Marbles, TB-3PO, Harmony */
#include "unleashed/caravel/ui_crv.c"                /* FX > AFTER & INSERT 2 FILT (Caravel) */
static const char *eng_abbr(const char *name);
static void trk_short_name(uint32_t c, char *b);
#include "unleashed/skiff_theme_widgets.c"
#include "unleashed/ui_parts.c"                      /* HOME > PARTS / PARTS 2 (Lote 18) */
#include "unleashed/duell_ui.c"                      /* DUELL 1.5.1 Suite (v0.14) */
#include "unleashed/mi/ui_mi_pro.c"                  /* Mutable Instruments PLAITS+ & BRAIDS+ deep edit */
#include "unleashed/lote24/ul_v230_ui_panels.h"     /* v2.30 Serum 2 Multi-Mode Osc View [W|3D|SP|XY], Dual-Filter & Mixer Bus */
#include "unleashed/lote21/ul_vitalis_ui.c"          /* VITALIS 480x360 Wave Lines & Harmonic Editor */
#include "unleashed/lote24/ul_mosaic_vis.h"        /* #68 MOSAIC Scatter Visualizer */
#include "unleashed/lote24/ul_attractor_vis.h"     /* #69 ATTRACTOR Phase Orbit & CA Visualizer */
#include "unleashed/lote24/ul_spectra_vis.h"       /* #70 SPECTRA SMS Partial + Noise Visualizer */
#include "unleashed/lote23/ul_v220_engines.h"        /* #65..#70 Visualizers */
#endif

/* Matches voice.c: attack is linear, decay and release are exponential
 * (env += (target - env) * k each tick, ~99 % after the set time). Time
 * axis is the parameter value (the times themselves are exponential). */
static void graph_adsr(const track_t *t, uint16_t c)
{
    const page_t *pg = cur_page();
    int32_t hd = (cv_w >= 640u && graph_ht >= 240);
    int32_t wide = (graph_ht > 150);
    int32_t a = hd ? (16 + t->p[pg->id[0]] * 136 / 127)
                   : (4 + t->p[pg->id[0]] * 50 / 127);
    int32_t d = hd ? (18 + t->p[pg->id[1]] * 136 / 127)
                   : (6 + t->p[pg->id[1]] * 50 / 127);
    int32_t r = hd ? (18 + t->p[pg->id[3]] * 156 / 127)
                   : (6 + t->p[pg->id[3]] * 60 / 127);
    int32_t top = hd ? 54 : (wide ? 26 : (6 * graph_ht / 100));
    int32_t bot = hd ? (graph_ht - 72) : (wide ? (graph_ht - 24) : (88 * graph_ht / 100));
    int32_t sus = t->p[pg->id[2]] * 1000 / 127;   /* 0..1000 */
    int32_t x0 = hd ? 28 : 14, x1 = x0 + a, x_end = hd ? 548 : 224, x3 = x_end - r, i, px, py;
    int32_t e = 32768;                                                  /* exp(-4.6 u), Q15 */
    uint16_t fill = ux_mix(wide ? T_BG : T_SURF, c, 24);
    const voice_t *av = 0;
    uint32_t vi;
#define EGY(lvl) (bot - (lvl) * (bot - top) / 1000)
    if (hd) {
        int32_t gy;
        cv_text_on(18, 10, &AF_M, "ADSR ENVELOPE", T_THEME, T_SURF);
        cv_rrect(16, 40, 548, graph_ht - 78, 6, T_BG, T_SURF);
        for (gy = 1; gy <= 3; gy++) {
            int32_t yy = top + (bot - top) * gy / 4;
            cv_rect(22, yy, 536, 1, ux_mix(T_BG, T_RAISE, 40));
        }
        cv_rect(22, bot + 2, 536, 1, T_RAISE);
    } else if (wide) {
        cv_text_on(10, 4, &AF_S, "ADSR ENVELOPE", T_THEME, T_SURF);
        cv_rrect(10, 22, 220, graph_ht - 46, 4, T_BG, T_SURF);
    }
    for (i = 1; i <= a; i++) {
        int32_t ay = bot - (bot - top) * i / a;
        if (ay < bot) cv_rect(x0 + i, ay, 1, bot - ay, fill);
    }
    if (!hd)
        cv_rect(PANEL_X0 + 4, bot + 2, PANEL_W - 8, 1, T_RAISE);
    cv_line_t(x0, bot, x1, top, c, hd ? 3 : 2);                        /* attack: linear */
    px = x1;
    py = top;
    for (i = 1; i <= d; i++) {                                          /* decay: exponential to SUS */
        int32_t lvl, dy;
        e = (e * (32768 - 150733 / d)) >> 15;           /* k^d = exp(-4.6) */
        lvl = sus + ((1000 - sus) * e >> 15);
        dy = EGY(lvl);
        if (dy < bot) cv_rect(x1 + i, dy, 1, bot - dy, fill);
        cv_line_t(px, py, x1 + i, dy, c, hd ? 3 : 2);
        px = x1 + i;
        py = dy;
    }
    if (x3 > px && EGY(sus) < bot)
        cv_rect(px, EGY(sus), x3 - px, bot - EGY(sus), fill);
    cv_line_t(px, py, x3, EGY(sus), c, hd ? 3 : 2);                    /* sustain */
    cv_rect(x3, top, 1, bot - top, ux_mix(wide ? T_BG : T_SURF, T_DIM, 45)); /* gate-off guide */
    px = x3;
    py = EGY(sus);
    e = 32768;
    for (i = 1; i <= r; i++) {                                          /* release: exponential to 0 */
        int32_t ry;
        e = (e * (32768 - 150733 / r)) >> 15;
        ry = EGY(sus * e >> 15);
        if (ry < bot) cv_rect(x3 + i, ry, 1, bot - ry, fill);
        cv_line_t(px, py, x3 + i, ry, c, hd ? 3 : 2);
        px = x3 + i;
        py = ry;
    }
    if (t->v[t->m_vi % NVOICE].active && t->v[t->m_vi % NVOICE].stage >= 1u && t->v[t->m_vi % NVOICE].stage <= 3u)
        av = &t->v[t->m_vi % NVOICE];
    else {
        for (vi = 0u; vi < NVOICE; vi++) {
            if (t->v[vi].active && t->v[vi].stage >= 1u && t->v[vi].stage <= 3u) { av = &t->v[vi]; break; }
        }
    }
    if (av) {
        int32_t lvl1000 = clamp((int32_t)(((int64_t)av->env * 1000) >> 24), 0, 1000);
        int32_t dy = clamp(EGY(lvl1000), top, bot);
        int32_t dx = x0;
        int32_t rsz = hd ? 9 : 7;
        if (av->stage == 1u) {
            dx = x0 + (a * lvl1000) / 1000;
        } else if (av->stage == 2u) {
            dx = (lvl1000 > sus + 12 && (1000 - sus) > 0)
               ? (x1 + ((1000 - lvl1000) * d) / (1000 - sus))
               : ((x1 + d + x3) / 2);
        } else {
            int32_t rf = sus > 0 ? clamp(1000 - (lvl1000 * 1000) / sus, 0, 1000) : 1000;
            dx = x3 + (r * rf) / 1000;
        }
        cv_rect(clamp(dx, x0, x_end), top, hd ? 2 : 1, bot - top, T_ACCENT);
        cv_rrect(clamp(dx, x0, x_end) - rsz / 2, dy - rsz / 2, rsz, rsz, rsz / 2, T_ACCENT, wide ? T_BG : T_SURF);
    }
    if (hd) {
        static const char *const k_lbl[4] = { "ATTACK", "DECAY", "SUSTAIN", "RELEASE" };
        char b[48];
        const char *st_s = !av ? "IDLE" : av->stage == 1u ? "ATTACK" : av->stage == 2u ? "DECAY/SUS" : "RELEASE";
        int32_t sx_panel = 578, sw_panel = (int32_t)cv_w - sx_panel - 16;
        int32_t act_v = 0, env_pct = av ? clamp((int32_t)(((int64_t)av->env * 100) >> 24), 0, 100) : 0;
        uint32_t k;
        for (vi = 0u; vi < NVOICE; vi++) if (t->v[vi].active) act_v++;
        cv_text_r(562, 12, &AF_S, st_s, av ? T_ACCENT : T_DIM, T_SURF);
        cv_text_on(x0, bot + 10, &AF_S, "ATK", T_DIM, T_BG);
        cv_text_on((x1 + x1 + d) / 2 - 12, bot + 10, &AF_S, "DEC", T_DIM, T_BG);
        cv_text_on((x1 + d + x3) / 2 - 12, bot + 10, &AF_S, "SUS", T_DIM, T_BG);
        cv_text_on(x3 + r / 2 - 12, bot + 10, &AF_S, "REL", T_DIM, T_BG);
        cv_rrect(sx_panel, 40, sw_panel, graph_ht - 56, 6, T_BG, T_SURF);
        cv_text_on(sx_panel + 14, 52, &AF_S, "ENV TELEMETRY", T_ACCENT, T_BG);
        cv_rect(sx_panel + 14, 76, sw_panel - 28, 1, T_RAISE);
        for (k = 0u; k < 4u; k++) {
            int32_t ry = 88 + (int32_t)k * 52;
            uint8_t val = t->p[pg->id[k]];
            char vb[8];
            fmt_int(vb, val);
            cv_text_on(sx_panel + 14, ry, &AF_S, k_lbl[k], T_MID, T_BG);
            cv_text_r(sx_panel + sw_panel - 14, ry, &AF_S, vb, T_TEXT, T_BG);
            cv_rrect(sx_panel + 14, ry + 24, sw_panel - 28, 10, 4, T_SURF, T_BG);
            if (val > 0u)
                cv_rrect(sx_panel + 14, ry + 24, clamp((int32_t)(sw_panel - 28) * val / 127, 6, sw_panel - 28), 10, 4, c, T_BG);
        }
        cv_rect(sx_panel + 14, 304, sw_panel - 28, 1, T_RAISE);
        cv_text_on(sx_panel + 14, 316, &AF_S, "LIVE ENV", T_MID, T_BG);
        fmt_int(b, env_pct); str_cpy(b + str_len(b), "%  (", sizeof b - str_len(b));
        fmt_int(b + str_len(b), act_v); str_cpy(b + str_len(b), "v)", sizeof b - str_len(b));
        cv_text_r(sx_panel + sw_panel - 14, 316, &AF_S, b, av ? T_ACCENT : T_DIM, T_BG);
        cv_rrect(sx_panel + 14, 342, sw_panel - 28, 12, 5, T_SURF, T_BG);
        if (env_pct > 0)
            cv_rrect(sx_panel + 14, 342, clamp((sw_panel - 28) * env_pct / 100, 6, sw_panel - 28), 12, 5, T_ACCENT, T_BG);
        str_cpy(b, "A:", sizeof b); fmt_int(b + 2, t->p[pg->id[0]]);
        str_cpy(b + str_len(b), "   D:", sizeof b - str_len(b)); fmt_int(b + str_len(b), t->p[pg->id[1]]);
        str_cpy(b + str_len(b), "   S:", sizeof b - str_len(b)); fmt_int(b + str_len(b), t->p[pg->id[2]]);
        str_cpy(b + str_len(b), "   R:", sizeof b - str_len(b)); fmt_int(b + str_len(b), t->p[pg->id[3]]);
        cv_text_on(18, graph_ht - 30, &AF_S, b, T_TEXT, T_SURF);
    } else if (wide) {
        char b[28];
        const char *st_s = !av ? "IDLE" : av->stage == 1u ? "ATK" : av->stage == 2u ? "DEC/S" : "REL";
        cv_text_r(230, 4, &AF_S, st_s, av ? T_ACCENT : T_DIM, T_SURF);
        str_cpy(b, "A:", sizeof b); fmt_int(b + 2, t->p[pg->id[0]]);
        str_cpy(b + str_len(b), " D:", sizeof b - str_len(b)); fmt_int(b + str_len(b), t->p[pg->id[1]]);
        cv_text_on(10, graph_ht - 18, &AF_S, b, T_MID, T_SURF);
        str_cpy(b, "S:", sizeof b); fmt_int(b + 2, t->p[pg->id[2]]);
        str_cpy(b + str_len(b), " R:", sizeof b - str_len(b)); fmt_int(b + str_len(b), t->p[pg->id[3]]);
        cv_text_r(230, graph_ht - 18, &AF_S, b, T_TEXT, T_SURF);
    }
#undef EGY
}

#if FELUCCA_UNLEASHED
/* NanoFreak-inspired live Bode filter response graph (LP / BP / HP + Res + Ktr) */
static void graph_filt(const track_t *t, uint16_t c)
{
    int32_t ftype = clamp(t->p[P_FTYPE], 0, 2);
    int32_t cut = clamp(t->p[P_E4], 0, 127);
    int32_t res = clamp(t->p[P_E5], 0, 127);
    int32_t gh = graph_ht;
    int32_t pw = (int32_t)(cv_w ? cv_w : 240u);
    int32_t hd = (pw >= 340 && gh >= 240);
    int32_t wide = (gh >= 150);
    int32_t x0 = hd ? 18 : (PANEL_X0 + 4), w = hd ? (pw - 36) : (PANEL_W - 8);
    int32_t top = hd ? 48 : (wide ? 8 : (8 * gh / 100));
    int32_t bot = hd ? 186 : (wide ? 96 : (88 * gh / 100));
    int32_t hgt = bot - top, i, px = 0, py = 0;
    int32_t cut_x = x0 + cut * (w - 1) / 127;
    uint16_t fill = ux_mix(hd ? T_BG : T_SURF, c, 24);
    if (hd) {
        cv_text_on(14, 10, &AF_M, "FILTER 1 BODE", T_THEME, T_SURF);
        cv_rect(14, 38, pw - 28, 1, T_RAISE);
        cv_rrect(12, 42, pw - 24, 154, 6, T_BG, T_SURF);
    }
    cv_rect(x0, bot + 2, w, 1, T_RAISE);
    cv_rect(cut_x, top, 1, hgt, ux_mix(hd ? T_BG : T_SURF, T_DIM, 55));
    for (i = 0; i < w; i++) {
        int32_t f = i * 1000 / w, fc = cut * 1000 / 127, d = f - fc, ad = d < 0 ? -d : d, db10, bump, y;
        if (ftype == 0)      db10 = d <= 0 ? 0 : -(ad * 18) / 10;
        else if (ftype == 2) db10 = d >= 0 ? 0 : -(ad * 18) / 10;
        else                 db10 = -(ad * 15) / 10;
        bump = (res * 220 / 127) * 1000 / (1000 + (ad * ad) / 4);
        db10 += bump;
        y = bot - (db10 + 480) * hgt / 720;
        y = clamp(y, top, bot);
        if (bot > y) cv_rect(x0 + i, y, 1, bot - y, fill);
        if (i) cv_line_t(px, py, x0 + i, y, c, hd ? 3 : 2);
        px = x0 + i;
        py = y;
    }
    if (wide) {
        const ul_duell_trk_t *d2 = &ul_ext.duell[trk_index(t) % NTRK];
        uint32_t f2ty = d2->f2_type < F2_N ? d2->f2_type : 0u;
        int32_t f2c = duell_f2_cut_get(d2), f2r = d2->f2_res;
        int32_t top2 = hd ? 242 : 114, bot2 = hd ? (gh - 22) : (gh - 12), h2 = bot2 - top2;
        int32_t f2x = x0 + clamp(f2c, 0, 127) * (w - 1) / 127;
        char hdr[32];
        str_cpy(hdr, "TWIN F2: ", 10);
        str_cpy(hdr + 9, N_F2_TYPE[f2ty], 8);
        cv_text_on(hd ? 14 : x0, hd ? 206 : 102, &AF_S, hdr, f2ty ? T_ACCENT : T_DIM, T_SURF);
#ifdef UNLEASHED_UL_V100_SERUM2_H
        {
            const ul_draw_flt_t *df = &ul_draw_flt[trk_index(t) % NTRK];
            if (hd) {
                cv_rrect(pw - 92, 8, 80, 26, 4, df->on ? T_ACCENT : T_BG, T_SURF);
                cv_text_in(pw - 92, 8 + CAP_IN(S, 26), 80, &AF_S, df->on ? "DRAW*" : "DRAW",
                           df->on ? T_INK : T_MID, df->on ? T_ACCENT : T_BG);
            } else {
                cv_rrect(174, 99, 52, 13, 2, df->on ? T_ACCENT : T_BG, T_SURF);
                cv_text_in(174, 101, 52, &AF_S, df->on ? "DRAW*" : "DRAW",
                           df->on ? T_INK : T_MID, df->on ? T_ACCENT : T_BG);
            }
        }
#endif
        if (hd)
            cv_rrect(12, 232, pw - 24, gh - 244, 6, T_BG, T_SURF);
        cv_rect(x0, bot2 + 2, w, 1, T_RAISE);
        cv_rect(f2x, top2, 1, h2, ux_mix(hd ? T_BG : T_SURF, T_ACCENT, 40));
        px = x0; py = bot2;
        for (i = 0; i < w; i++) {
            int32_t f = i * 1000 / w, fc = clamp(f2c, 0, 127) * 1000 / 127, diff = f - fc, ad = diff < 0 ? -diff : diff;
            int32_t db10 = 0, bump, y;
            if (!f2ty) db10 = 0;
            else if (f2ty == F2_8POLE) db10 = diff <= 0 ? 0 : -(ad * 36) / 10;
            else if (f2ty == F2_HP) db10 = diff >= 0 ? 0 : -(ad * 18) / 10;
            else if (f2ty == F2_BP || f2ty == F2_VOWEL) db10 = -(ad * 15) / 10;
            else if (f2ty == F2_NOTCH) db10 = -clamp(360 - ad * 2, 0, 360);
            else if (f2ty == F2_COMB || f2ty == F2_COMB_BIP) db10 = ((i * 5) % 40 < 20) ? -40 : -240;
            else db10 = diff <= 0 ? 0 : -(ad * 22) / 10;
            bump = f2ty ? ((f2r * 220 / 127) * 1000 / (1000 + (ad * ad) / 4)) : 0;
            y = clamp(bot2 - (db10 + bump + 480) * h2 / 720, top2, bot2);
            if (i) cv_line_t(px, py, x0 + i, y, f2ty ? T_ACCENT : T_DIM, hd ? 3 : 2);
            px = x0 + i; py = y;
        }
    }
#ifdef UNLEASHED_UL_V100_SERUM2_H
    {
        const ul_draw_flt_t *df = &ul_draw_flt[trk_index(t) % NTRK];
        if (!wide) {
            cv_rrect(174, 4, 52, 12, 2, df->on ? T_ACCENT : T_BG, T_SURF);
            cv_text_in(174, 5, 52, &AF_S, df->on ? "DRAW*" : "DRAW",
                       df->on ? T_INK : T_MID, df->on ? T_ACCENT : T_BG);
        }
        if (df->on) {
            int32_t b, pbx = x0, pby = bot - hgt / 2, mid_y = top + hgt / 2;
            cv_rect(x0, mid_y, w, 1, T_RAISE);
            for (b = 0; b < (int32_t)UL_DRAW_FLT_BANDS; b++) {
                int32_t g50 = clamp((int32_t)df->gain_p50[b], 0, 100);
                int32_t bx = x0 + (b * (w - 1)) / ((int32_t)UL_DRAW_FLT_BANDS - 1);
                int32_t by = clamp(bot - (g50 * hgt) / 100, top, bot);
                int32_t bar_y = by < mid_y ? by : mid_y;
                int32_t bar_h = by < mid_y ? (mid_y - by) : (by - mid_y);
                if (bar_h > 0)
                    cv_rect(bx - 2, bar_y, 5, bar_h, ux_mix(hd ? T_BG : T_SURF, T_ACCENT, 40));
                if (b > 0)
                    cv_line_t(pbx, pby, bx, by, T_ACCENT, 2);
                cv_rect(bx - 1, by - 1, 3, 3, T_TEXT);
                pbx = bx; pby = by;
            }
        }
    }
#endif
}
#endif

static void graph_lfo(const track_t *t, uint16_t c)
{
    const page_t *pg = cur_page();
    int32_t pw_cv = (int32_t)(cv_w ? cv_w : 240u);
    int32_t hd = (pw_cv >= 640 && graph_ht >= 240);
    int32_t wide = (graph_ht > 150);
    int32_t top = hd ? 50 : (wide ? (pw_cv >= 340 ? 40 : 24) : 4);
    int32_t bot = hd ? (graph_ht - 48) : (wide ? (graph_ht - (pw_cv >= 340 ? 36 : 24)) : (graph_ht - 4));
    int32_t x, cy = (top + bot) / 2;
    int32_t a = hd ? ((bot - top) * 40 / 100) : (wide ? ((bot - top) * 42 / 100) : (38 * graph_ht / 100));
    int32_t py = cy, uni = t->p[P_LPOL] != 0;
    uint32_t ph = (uint32_t)t->p[P_LPHASE] << 25;
    int32_t z = uni ? cy + a : cy;                   /* the zero line: POL UNI (LFO 2) draws 0..+1 over it */
    int32_t x0 = hd ? 26 : (wide ? (pw_cv >= 340 ? 16 : 14) : PANEL_X0);
    int32_t pw = hd ? 528 : (wide ? (pw_cv - 2 * x0) : PANEL_W);
    int32_t lthick = hd ? 3 : 2;
    if (hd) {
        cv_text_on(18, 10, &AF_M, "LFO 1 MODULATOR", T_THEME, T_SURF);
        cv_text_r(562, 12, &AF_S, N_LWAVE[t->p[P_LWAVE] % NELEM(N_LWAVE)], T_ACCENT, T_SURF);
        cv_rrect(16, 40, 548, graph_ht - 78, 6, T_BG, T_SURF);
        cv_rect(x0, top + (bot - top) / 4, pw, 1, ux_mix(T_BG, T_RAISE, 36));
        cv_rect(x0, top + 3 * (bot - top) / 4, pw, 1, ux_mix(T_BG, T_RAISE, 36));
        cv_rect(x0 + pw / 2, top + 4, 1, bot - top - 8, ux_mix(T_BG, T_RAISE, 40));
    } else if (wide) {
        int32_t hd_s = (pw_cv >= 340);
        cv_text_on(12, hd_s ? 10 : 4, hd_s ? &AF_M : &AF_S, "LFO 1 WAVE", T_THEME, T_SURF);
        cv_text_r(pw_cv - 12, hd_s ? 12 : 4, &AF_S, N_LWAVE[t->p[P_LWAVE] % NELEM(N_LWAVE)], T_ACCENT, T_SURF);
        cv_rrect(10, hd_s ? 38 : 22, pw_cv - 20, graph_ht - (hd_s ? 72 : 46), 4, T_BG, T_SURF);
    }
    cv_rect(x0, z, pw, 1, T_RAISE);
#if FELUCCA_UNLEASHED && defined(UNLEASHED_UL_V100_SERUM2_H)
    if (t->p[P_LWAVE] == 8 || t->p[P_LWAVE] == 9) {
        uint32_t ti = trk_index(t) % NTRK;
        ul_lfo_v100_ensure(ti, 0u);
        float lx = ul_lfo_v100[ti][0].lx, ly = ul_lfo_v100[ti][0].ly, lz = ul_lfo_v100[ti][0].lz;
        float rx = ul_lfo_v100[ti][0].rx, ry = ul_lfo_v100[ti][0].ry, rz = ul_lfo_v100[ti][0].rz;
        float dt_l = hd ? 0.006f : 0.014f, dt_r = hd ? 0.019f : 0.045f;
        for (x = 0; x < pw; x++) {
            int32_t w, y;
            if (t->p[P_LWAVE] == 8) {
                float k1x = 10.0f * (ly - lx), k1y = lx * (28.0f - lz) - ly, k1z = lx * ly - 2.6666667f * lz;
                float mx = lx + dt_l * k1x, my = ly + dt_l * k1y, mz = lz + dt_l * k1z;
                float k2x = 10.0f * (my - mx), k2y = mx * (28.0f - mz) - my, k2z = mx * my - 2.6666667f * mz;
                lx = fm_clampf(lx + 0.5f * dt_l * (k1x + k2x), -50.0f, 50.0f);
                ly = fm_clampf(ly + 0.5f * dt_l * (k1y + k2y), -50.0f, 50.0f);
                lz = fm_clampf(lz + 0.5f * dt_l * (k1z + k2z), -5.0f, 75.0f);
                w = clamp((int32_t)(fm_clampf(lx * (1.0f / 21.0f), -1.0f, 1.0f) * 32767.0f), -32767, 32767);
            } else {
                float k1x = -ry - rz, k1y = rx + 0.2f * ry, k1z = 0.2f + rz * (rx - 5.7f);
                float mx = rx + dt_r * k1x, my = ry + dt_r * k1y, mz = rz + dt_r * k1z;
                float k2x = -my - mz, k2y = mx + 0.2f * my, k2z = 0.2f + mz * (mx - 5.7f);
                rx = fm_clampf(rx + 0.5f * dt_r * (k1x + k2x), -30.0f, 30.0f);
                ry = fm_clampf(ry + 0.5f * dt_r * (k1y + k2y), -30.0f, 30.0f);
                rz = fm_clampf(rz + 0.5f * dt_r * (k1z + k2z), -2.0f, 45.0f);
                w = clamp((int32_t)(fm_clampf(rx * (1.0f / 11.5f), -1.0f, 1.0f) * 32767.0f), -32767, 32767);
            }
            y = uni ? z - (w + 32768) * a / 32768 : cy - w * a / 32768;
            y = clamp(y, top + 2, bot - 2);
            if (x)
                cv_line_t(x0 + x - 1, py, x0 + x, y, c, lthick);
            py = y;
        }
        if (hd) {
            char b[48];
            int32_t sx_panel = 578, sw_panel = (int32_t)cv_w - sx_panel - 16;
            uint32_t k;
            cv_rrect(sx_panel, 40, sw_panel, graph_ht - 56, 6, T_BG, T_SURF);
            cv_text_on(sx_panel + 14, 52, &AF_S, "LFO TELEMETRY", T_ACCENT, T_BG);
            cv_rect(sx_panel + 14, 76, sw_panel - 28, 1, T_RAISE);
            static const char *const lfo_lbl[4] = { "WAVE", "RATE", "PHASE", "POL" };
            for (k = 0u; k < 4u; k++) {
                int32_t ry = 88 + (int32_t)k * 52;
                uint8_t val = t->p[pg->id[k]];
                char vb[8];
                fmt_int(vb, val);
                cv_text_on(sx_panel + 14, ry, &AF_S, lfo_lbl[k], T_MID, T_BG);
                cv_text_r(sx_panel + sw_panel - 14, ry, &AF_S, vb, T_TEXT, T_BG);
                cv_rrect(sx_panel + 14, ry + 24, sw_panel - 28, 10, 4, T_SURF, T_BG);
                if (val > 0u)
                    cv_rrect(sx_panel + 14, ry + 24, clamp((int32_t)(sw_panel - 28) * val / 127, 6, sw_panel - 28), 10, 4, c, T_BG);
            }
            str_cpy(b, "CHAOS ATTRACTOR  |  RATE ", sizeof b); fmt_int(b + str_len(b), t->p[P_LRATE]);
            cv_text_on(18, graph_ht - 30, &AF_S, b, T_MID, T_SURF);
            cv_text_r(562, graph_ht - 30, &AF_S, uni ? "UNIPOLAR" : "BIPOLAR", T_TEXT, T_SURF);
        } else if (wide) {
            char b[24];
            int32_t pw_w = (int32_t)(cv_w ? cv_w : 240u);
            str_cpy(b, "RATE ", sizeof b); fmt_int(b + 5, t->p[P_LRATE]);
            cv_text_on(12, graph_ht - (pw_w >= 340 ? 28 : 18), &AF_S, b, T_MID, T_SURF);
            cv_text_r(pw_w - 12, graph_ht - (pw_w >= 340 ? 28 : 18), &AF_S, uni ? "UNI" : "BIP", T_TEXT, T_SURF);
        }
        return;
    }
#endif
    for (x = 0; x < pw; x++) {                  /* two cycles (lfo_wave only reads the track) */
        int32_t w = lfo_wave((track_t *)t, ph + (uint32_t)x * (0xFFFFFFFFu / (uint32_t)(pw / 2))), y;
        if (t->p[P_LWAVE] == 4) {
            int32_t step_px = hd ? 50 : 20;
            w = (int32_t)((x / step_px * 2654435761u) >> 16) - 32768;
        }
#if FELUCCA_UNLEASHED
        else if (t->p[P_LWAVE] == 5)
            w = st_chao_wave(ph + (uint32_t)x * (0xFFFFFFFFu / (uint32_t)(pw / 2)),
                             (int16_t)(((x / (hd ? 60 : 24)) * 19433) - 10000), (uint16_t)(x * 97 + 13));
        else if (t->p[P_LWAVE] == 6)
            w = ul_shaper_eval(song.sel % NTRK, 0u, ph + (uint32_t)x * (0xFFFFFFFFu / (uint32_t)(pw / 2)));
#endif
        y = uni ? z - (w + 32768) * a / 32768 : cy - w * a / 32768;
        y = clamp(y, top + 2, bot - 2);
        if (x)
            cv_line_t(x0 + x - 1, py, x0 + x, y, c, lthick);
        py = y;
    }
    {
        uint32_t rel_ph = t->lfo_ph - ph;
        int32_t cx = clamp(x0 + (int32_t)(((uint64_t)rel_ph * (uint64_t)(pw / 2)) >> 32), x0, x0 + pw - 1);
        int32_t ly = uni ? z - (t->lfo_val + 32768) * a / 32768 : cy - t->lfo_val * a / 32768;
        int32_t rsz = hd ? 9 : 7;
        ly = clamp(ly, top + 2, bot - 2);
        cv_rect(cx, top + 2, hd ? 2 : 1, bot - top - 4, T_ACCENT);
        cv_rrect(cx - rsz / 2, ly - rsz / 2, rsz, rsz, rsz / 2, T_ACCENT, wide ? T_BG : T_SURF);
    }
    if (hd) {
        char b[48];
        int32_t sx_panel = 578, sw_panel = (int32_t)cv_w - sx_panel - 16;
        int32_t out_pct = clamp((t->lfo_val * 100) / 32768, -100, 100);
        uint32_t k;
        cv_rrect(sx_panel, 40, sw_panel, graph_ht - 56, 6, T_BG, T_SURF);
        cv_text_on(sx_panel + 14, 52, &AF_S, "LFO TELEMETRY", T_ACCENT, T_BG);
        cv_rect(sx_panel + 14, 76, sw_panel - 28, 1, T_RAISE);
        static const char *const lfo_lbl[4] = { "WAVE", "RATE", "PHASE", "POL" };
        for (k = 0u; k < 4u; k++) {
            int32_t ry = 88 + (int32_t)k * 52;
            uint8_t val = t->p[pg->id[k]];
            char vb[8];
            fmt_int(vb, val);
            cv_text_on(sx_panel + 14, ry, &AF_S, lfo_lbl[k], T_MID, T_BG);
            cv_text_r(sx_panel + sw_panel - 14, ry, &AF_S, vb, T_TEXT, T_BG);
            cv_rrect(sx_panel + 14, ry + 24, sw_panel - 28, 10, 4, T_SURF, T_BG);
            if (val > 0u)
                cv_rrect(sx_panel + 14, ry + 24, clamp((int32_t)(sw_panel - 28) * val / 127, 6, sw_panel - 28), 10, 4, c, T_BG);
        }
        cv_rect(sx_panel + 14, 304, sw_panel - 28, 1, T_RAISE);
        cv_text_on(sx_panel + 14, 316, &AF_S, "MOD OUTPUT", T_MID, T_BG);
        fmt_int(b, out_pct); str_cpy(b + str_len(b), "%", sizeof b - str_len(b));
        cv_text_r(sx_panel + sw_panel - 14, 316, &AF_S, b, T_ACCENT, T_BG);
        cv_rrect(sx_panel + 14, 342, sw_panel - 28, 12, 5, T_SURF, T_BG);
        {
            int32_t mw = sw_panel - 28, mid = sx_panel + 14 + mw / 2;
            int32_t bw = clamp((mw / 2) * (out_pct < 0 ? -out_pct : out_pct) / 100, 3, mw / 2);
            cv_rect(mid, 340, 1, 16, T_RAISE);
            cv_rrect(out_pct >= 0 ? mid : (mid - bw), 342, bw, 12, 4, T_ACCENT, T_BG);
        }
        str_cpy(b, "2 CYCLES  |  RATE ", sizeof b); fmt_int(b + str_len(b), t->p[P_LRATE]);
        str_cpy(b + str_len(b), "  |  PHASE ", sizeof b - str_len(b)); fmt_int(b + str_len(b), t->p[P_LPHASE]);
        cv_text_on(18, graph_ht - 30, &AF_S, b, T_MID, T_SURF);
        cv_text_r(562, graph_ht - 30, &AF_S, uni ? "UNIPOLAR" : "BIPOLAR", T_TEXT, T_SURF);
    } else if (wide) {
        char b[24];
        str_cpy(b, "RATE ", sizeof b); fmt_int(b + 5, t->p[P_LRATE]);
        cv_text_on(10, graph_ht - 18, &AF_S, b, T_MID, T_SURF);
        cv_text_r(230, graph_ht - 18, &AF_S, uni ? "UNI" : "BIP", T_TEXT, T_SURF);
    }
}
#if FELUCCA_UNLEASHED
static void graph_lfo2(uint16_t c)
{
    uint32_t ti = song.sel % NTRK;
    const lfo2_cfg_t *cfg;
    int32_t pw_cv = (int32_t)(cv_w ? cv_w : 240u);
    int32_t hd = (pw_cv >= 340 && graph_ht >= 240);
    int32_t wide = (graph_ht > 150);
    int32_t top = hd ? 54 : (wide ? 24 : 4), bot = hd ? (graph_ht - 48) : (wide ? (graph_ht - 24) : (graph_ht - 4));
    int32_t x, cy = (top + bot) / 2, a = hd ? ((bot - top) * 40 / 100) : (wide ? ((bot - top) * 42 / 100) : (38 * graph_ht / 100));
    int32_t py = cy, uni, z, x0 = hd ? 20 : (wide ? 14 : PANEL_X0), pw = hd ? (pw_cv - 40) : (wide ? 212 : PANEL_W);
    uint32_t ph;
    lfo2_ensure_defaults();
    cfg = &lfo2_cfg[ti];
    uni = cfg->p[L2_POL] != 0u;
    ph = (uint32_t)cfg->p[L2_PHASE] << 25;
    z = uni ? cy + a : cy;
    if (hd) {
        cv_text_on(14, 10, &AF_M, "LFO 2 WAVE", T_THEME, T_SURF);
        cv_text_r(pw_cv - 14, 12, &AF_S, N_LWAVE[cfg->p[L2_WAVE] % NELEM(N_LWAVE)], T_ACCENT, T_SURF);
        cv_rect(14, 40, pw_cv - 28, 1, T_RAISE);
        cv_rrect(12, 46, pw_cv - 24, graph_ht - 88, 6, T_BG, T_SURF);
    } else if (wide) {
        cv_text_on(10, 4, &AF_S, "LFO 2 WAVE", T_THEME, T_SURF);
        cv_text_r(230, 4, &AF_S, N_LWAVE[cfg->p[L2_WAVE] % NELEM(N_LWAVE)], T_ACCENT, T_SURF);
        cv_rrect(10, 22, 220, graph_ht - 46, 4, T_BG, T_SURF);
    }
    cv_rect(x0, z, pw, 1, T_RAISE);
    for (x = 0; x < pw; x++) {
        uint32_t p = ph + (uint32_t)x * (0xFFFFFFFFu / (uint32_t)(pw / 2));
        int32_t w, y;
        switch (cfg->p[L2_WAVE]) {
        case 1u: w = ul_osc_tri_blamp(p, 0u); break;
        case 2u: w = (int32_t)(p >> 16) - 32768; break;
        case 3u: w = p < 0x80000000u ? 32767 : -32767; break;
        case 4u: w = (int32_t)((x / (hd ? 36 : 20) * 2654435761u) >> 16) - 32768; break;
        case 5u: w = st_chao_wave(p, (int16_t)(((x / (hd ? 42 : 24)) * 19433) - 10000), (uint16_t)(x * 97 + 13)); break;
        case 6u: w = ul_shaper_eval(ti, 1u, p); break;
        default: w = osc_sine(p); break;
        }
        y = uni ? z - (w + 32768) * a / 32768 : cy - w * a / 32768;
        y = clamp(y, top + 2, bot - 2);
        if (x)
            cv_line_t(x0 + x - 1, py, x0 + x, y, c, hd ? 3 : 2);
        py = y;
    }
    {
        uint32_t rel_ph = lfo2_st[ti].ph - ph;
        int32_t cx = clamp(x0 + (int32_t)(((uint64_t)rel_ph * (uint64_t)(pw / 2)) >> 32), x0, x0 + pw - 1);
        int32_t ly = uni ? z - (lfo2_st[ti].val + 32768) * a / 32768 : cy - lfo2_st[ti].val * a / 32768;
        int32_t rsz = hd ? 9 : 7;
        ly = clamp(ly, top + 2, bot - 2);
        cv_rect(cx, top + 2, hd ? 2 : 1, bot - top - 4, T_ACCENT);
        cv_rrect(cx - rsz / 2, ly - rsz / 2, rsz, rsz, rsz / 2, T_ACCENT, wide ? T_BG : T_SURF);
    }
    if (hd) {
        char b[24];
        str_cpy(b, "RATE ", sizeof b); fmt_int(b + 5, cfg->p[L2_RATE]);
        cv_text_on(14, graph_ht - 30, &AF_S, b, T_MID, T_SURF);
        cv_text_r(pw_cv - 14, graph_ht - 30, &AF_S, uni ? "UNIPOLAR" : "BIPOLAR", T_TEXT, T_SURF);
    } else if (wide) {
        char b[24];
        str_cpy(b, "RATE ", sizeof b); fmt_int(b + 5, cfg->p[L2_RATE]);
        cv_text_on(10, graph_ht - 18, &AF_S, b, T_MID, T_SURF);
        cv_text_r(230, graph_ht - 18, &AF_S, uni ? "UNI" : "BIP", T_TEXT, T_SURF);
    }
}
#endif

/* step bar x of step i of a 16-step row: 4 groups, as the footer (9 px bars, 13 px apart, 4 px between groups),
 * the row centred: x 12 .. 228 */
static int32_t bar_x(uint32_t i) { return 12 + (int32_t)(i % 16u) * 13 + (int32_t)(i % 16u / 4u) * 4; }

/* STEP page (a melodic track): a piano roll of the cursor's 16-step page. PR_ROWS semitone rows of PR_RH px,
 * the highest on top; on the left the C rows named (S, DIM) and a keyboard strip (white keys RAISE, black keys a
 * shorter DIM; a key held on the track: its row ACCENT). Rows in the track's scale (SCL ROOT / SCALE; CHR: the white
 * keys) are tinted LANE, a C row closes with a RAISE line; step lines GRID, every 4th RAISE. A note is a 9 x 3 bar in
 * its column (an accent: TEXT, the row's full height; the cursor step's notes: ACCENT), chords stacked, lane hits as
 * their notes (a RATCH step's bars in its 2..4 parts, 1 px apart); a TIE carries the bars of the note before through
 * its column; a REST is empty; a slide is a TEXT diagonal from the end of its bar into the next note (not from a
 * RATCH step: it never slides out). Notes outside
 * the view: a 1 px mark on the edge. The cursor: a TEXT column frame; the playhead: a 1 px ACCENT line. The view
 * (proll.lo, the bottom row) fits the notes of the page, else centres on the cursor's note, and follows in steps (a
 * third of the way per frame); graph_signature() holds it, so a page that does not change is not drawn again. */
#define PR_ROWS 21                                  /* semitones shown (1.75 octaves) */
#define PR_RH 5                                     /* px per row */
#define PR_Y0 9                                     /* the top row (canvas y) */
#define PR_X0 35                                    /* the first step column */
#define PR_CW 12                                    /* px per step */
#define PR_KX 24                                    /* the keyboard strip, 9 px */
static struct {
    uint8_t lo, trk, init, moving;                    /* lo: the note of the bottom row; moving: on its way */
    uint32_t frame;
} proll;
static const uint8_t KEY_BLACK[12] = {0, 1, 0, 1, 0, 0, 1, 0, 1, 0, 1, 0};

static int32_t pr_note(const step_t *st, uint32_t j)   /* the step's note j (0..3), then its lane hits (-1: none) */
{
    if (j < 4u)
        return j < st->n ? st->note[j] : -1;
    return (st->hit >> (j - 4u)) & 1u ? DRUM_LANE_NOTE[j - 4u] : -1;
}
static uint32_t pr_src(const track_t *t, uint32_t si, uint32_t len)   /* the step whose notes sound at si (NSTEP: none) */
{
    uint32_t k;
    for (k = 0; k < len && seq_steps(t)[si].time == ST_TIE; k++)
        si = (si + len - 1u) % len;
    return step_on(&seq_steps(t)[si]) ? si : NSTEP;
}
/* the rows lit by keys held on the selected track (bit r: row r from the top) */
static uint32_t pr_held(void)
{
    uint32_t k, i, m = 0;
#if FELUCCA_UNLEASHED
    for (k = 0; k < 27u; k++)
        if ((kb_tmask[k] >> song.sel) & 1u)
            for (i = 0; i < kb_chn_m[k][song.sel]; i++) {
                int32_t r = (int32_t)proll.lo + PR_ROWS - 1 - kb_chord_m[k][song.sel][i];
                if (r >= 0 && r < PR_ROWS)
                    m |= 1u << r;
            }
#else
    for (k = 0; k < 27u; k++)
        if (kb_chn[k] && kb_trk[k] == song.sel)
            for (i = 0; i < kb_chn[k]; i++) {
                int32_t r = (int32_t)proll.lo + PR_ROWS - 1 - kb_chord[k][i];
                if (r >= 0 && r < PR_ROWS)
                    m |= 1u << r;
            }
#endif
    return m;
}
/* once a frame: the view toward the page's notes (centred; once there it stays while they fit); at once on a redraw
 * forced, a gap in the frames, another track or MENU > ANIM OFF */
static void pr_follow(const track_t *t)
{
    uint32_t i, j, len = (uint32_t)t->p[P_SLEN], base = ui.bank * 16u;
    int32_t lo = 127, hi = -1, tgt, d, cur = proll.lo;
    int snap = ui.force || !proll.init || proll.trk != song.sel || ui.frame != proll.frame + 1u || (ui_prefs & PREF_ANIM_OFF);
    if (proll.init && proll.frame == ui.frame)
        return;
    for (i = 0; i < 16u && base + i < len; i++) {
        uint32_t s = pr_src(t, base + i, len);
        for (j = 0; s < NSTEP && j < 4u + NLANE; j++) {
            int32_t n = pr_note(&seq_steps(t)[s], j);
            if (n < 0)
                continue;
            lo = n < lo ? n : lo;
            hi = n > hi ? n : hi;
        }
    }
    if (hi < 0)
        lo = hi = last_note;
    if (hi - lo <= PR_ROWS - 1)                     /* all fit: centred, then kept while they fit */
        tgt = !snap && !proll.moving && lo >= cur && hi <= cur + PR_ROWS - 1 ? cur : (lo + hi + 1) / 2 - PR_ROWS / 2;
    else {                                            /* too wide: the cursor's (lowest) note in the middle */
        const step_t *st = &seq_steps(t)[ui.cursor];
        tgt = (st->n ? st->note[0] : (lo + hi) / 2) - PR_ROWS / 2;
    }
    tgt = clamp(tgt, 0, 128 - PR_ROWS);
    d = tgt - cur;
    proll.lo = (uint8_t)(snap ? tgt : cur + (d / 3 ? d / 3 : d > 0 ? 1 : d < 0 ? -1 : 0));
    proll.moving = proll.lo != tgt;
    proll.trk = (uint8_t)song.sel;
    proll.frame = ui.frame;
    proll.init = 1;
}
static int32_t pr_row_y(int32_t n) { return PR_Y0 + ((int32_t)proll.lo + PR_ROWS - 1 - n) * PR_RH; }
/* a bar w px wide in `hits` equal parts, 1 px apart (a RATCH step; 1: the bar) */
static void pr_split(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t c, uint32_t hits)
{
    uint32_t vh = hits > 5u ? 5u : hits;
    int32_t k, pw = (w - (int32_t)vh + 1) / (int32_t)vh;
    if (vh < 2u || pw < 1) {
        cv_rect(x, y, w, h, c);
        return;
    }
    for (k = 0; k < (int32_t)vh; k++)
        cv_rect(x + k * (pw + 1), y, pw, h, c);
}
/* the bars of step s in column x (in its RATCH parts, hits; a TIE's carried bars: 1): a 1 px edge mark for a note
 * out of view; first: row y of the step's first note */
static void pr_bars(const step_t *st, int32_t x, int32_t w, uint16_t c, int acc_all, int32_t *first, uint32_t hits)
{
    uint32_t j;
    int32_t ybot = PR_Y0 + PR_ROWS * PR_RH;
    for (j = 0; j < 4u + NLANE; j++) {
        int32_t n = pr_note(st, j), y;
        int acc;
        if (n < 0)
            continue;
        acc = acc_all || (j >= 4u && ((st->acc >> (j - 4u)) & 1u));
        y = pr_row_y(n);
        if (*first < -1000)
            *first = y;
        if (y < PR_Y0)
            pr_split(x, PR_Y0, w, 1, c, hits);
        else if (y >= ybot)
            pr_split(x, ybot - 1, w, 1, c, hits);
        else if (acc)
            pr_split(x, y, w, PR_RH, c == T_ACCENT ? c : T_TEXT, hits);
        else
            pr_split(x, y + 1, w, PR_RH - 2, c, hits);
    }
}
static void graph_roll(const track_t *t, uint16_t c)
{
    uint32_t i, len = (uint32_t)t->p[P_SLEN], base = ui.bank * 16u, ncol, mask = scale_mask(t), held = pr_held();
    uint32_t trk_i = trk_index(t);
    int32_t pw_cv = (int32_t)(cv_w ? cv_w : 240u), gh_cv = (int32_t)graph_h();
    int32_t hd = (pw_cv >= 340 && gh_cv >= 240);
    int32_t x0 = hd ? 58 : PR_X0, kx = hd ? 42 : PR_KX, cw = hd ? ((pw_cv - 70) / 16) : PR_CW;
    int32_t y0 = hd ? 16 : PR_Y0, rh = hd ? 11 : PR_RH;
    int32_t r, ybot = y0 + PR_ROWS * rh, gw;
    char nb[8];
    ncol = base < len ? (len - base < 16u ? len - base : 16u) : 0u;
    gw = (int32_t)ncol * cw + 1;
    for (r = 0; r < PR_ROWS; r++) {                 /* rows: the lane, the key, the C names */
        int32_t n = (int32_t)proll.lo + PR_ROWS - 1 - r, y = y0 + r * rh;
        uint32_t pc = (uint32_t)n % 12u;
        int in = mask == 0xFFFu ? !KEY_BLACK[pc] : (int)((mask >> ((uint32_t)(n - t->p[P_ROOT] + 120) % 12u)) & 1u);
        if (in)
            cv_rect(x0, y, gw, rh, T_LANE);
        if ((held >> r) & 1u)
            cv_rect(kx, y, hd ? 12 : 9, rh - 1, T_ACCENT);
        else
            cv_rect(kx, y, KEY_BLACK[pc] ? (hd ? 7 : 5) : (hd ? 12 : 9), rh - 1, KEY_BLACK[pc] ? T_DIM : T_RAISE);
        if (pc == 0u) {
            cv_rect(x0, y + rh - 1, gw, 1, T_RAISE);
            note_name(nb, (uint32_t)n);
            GFX_HOOK_ALIGN(0, y, kx - 1, y + rh, AL_V, "piano roll C label on its row");
            GFX_HOOK_ALIGN(0, y, kx - 1, y + rh, AL_R | AL_PASS, "piano roll C labels' right edge");
            {
                int32_t b[4];
                text_ink(&AF_S, nb, b);
                cv_text_on((kx - 2) - b[2], y - (hd ? 3 : 5), &AF_S, nb, T_DIM, T_SURF);
            }
        }
    }
    for (i = 0; i <= ncol; i++)                       /* step lines, the beats brighter */
        cv_rect(x0 + (int32_t)i * cw, y0, 1, ybot - y0, i % 4u ? T_GRID : T_RAISE);
    for (i = 0; i < ncol; i++) {
        uint32_t si = base + i;
        int32_t x = x0 + (int32_t)i * cw;
        if (si == ui.cursor)
            cv_frame(x, y0 - 2, cw + 1, ybot - y0 + 4, T_TEXT);
        if (song.playing && si == t->seq_idx)
            cv_rect(x + cw / 2, y0, 1, ybot - y0, T_ACCENT);
        if (motion_step_locked(trk_i, si))            /* a parameter lock: a mark under the step */
            cv_rect(x + 3, ybot + 3, cw - 5, 2, T_ACCENT);
        if (step_detailed(&seq_steps(t)[si]))         /* 1.5.1: CHANCE / RATCH / NUDGE set: a mark over it (DETAIL) */
            cv_rect(x + 4, 2, cw - 7, 3, c);
    }
#if FELUCCA_UNLEASHED
    for (i = 0; i < ncol; i++) {                      /* the notes (T_TRK track color + per-note ties + FLAM) */
        uint32_t si = base + i, s = pr_src(t, si, len), nx = (si + 1u) % len;
        const step_t *st, *ns = &seq_steps(t)[nx];
        int32_t x = x0 + (int32_t)i * cw, y = -10000;
        uint16_t tc = (T_TRK(trk_i) == T_ACCENT) ? c : T_TRK(trk_i);
        uint16_t col;
        if (sk_step_flam(trk_i, si))
            cv_rect(x + 2, y0, 2, 3, tc);
        if (s == NSTEP)
            continue;
        st = &seq_steps(t)[s];
        col = s == ui.cursor || si == ui.cursor ? T_ACCENT : tc;
        {
            uint32_t hits = (s == si) ? step_ratchet(st) : 1u, j;
            int32_t bx = (s == si) ? x + 2 : x - 1, bw = (s == si) ? (cw - 3) : cw;
            for (j = 0; j < 4u + NLANE; j++) {
                int32_t n = pr_note(st, j), ny;
                int acc;
                if (n < 0) continue;
                acc = (st->flags & SF_ACCENT) != 0u || (j >= 4u && ((st->acc >> (j - 4u)) & 1u));
                ny = y0 + ((int32_t)proll.lo + PR_ROWS - 1 - n) * rh;
                if (y < -1000) y = ny;
                if (ny < y0) pr_split(bx, y0, bw, 1, col, hits);
                else if (ny >= ybot) pr_split(bx, ybot - 1, bw, 1, col, hits);
                else if (acc) pr_split(bx, ny, bw, rh, col == T_ACCENT ? col : T_TEXT, hits);
                else pr_split(bx, ny + 1, bw, rh - 2, col, hits);
            }
            if (s == si) {
                uint32_t ties = sk_step_ties(trk_i, si, st), k;
                for (k = 0; ties && k < st->n && k < 4u; k++)
                    if ((ties >> k) & 1u) {
                        int32_t ty = y0 + ((int32_t)proll.lo + PR_ROWS - 1 - st->note[k]) * rh;
                        if (ty >= y0 && ty < ybot)
                            cv_rect(x - 2, ty + 1, 5, rh - 3, col);
                    }
            }
        }
        if ((st->flags & SF_SLIDE) && step_ratchet(st) == 1u &&
            ns->time == ST_NOTE && ns->n && y >= y0 && y < ybot) {
            int32_t ny = clamp(y0 + ((int32_t)proll.lo + PR_ROWS - 1 - (int32_t)ns->note[0]) * rh, y0, ybot - rh);
            cv_line(x + cw - 2, y + 2, x + cw + 2, ny + 2, T_TEXT);
        }
    }
    if (gh_cv >= 150) {
        int32_t vy0 = ybot + (hd ? 24 : 14), vy_bot = gh_cv - (hd ? 14 : 8), vh = vy_bot - vy0;
        if (vh >= 24) {
            cv_text(hd ? 12 : 6, ybot + (hd ? 6 : 3), &AF_S, "VEL / RATCHET", T_DIM);
            cv_rect(x0, vy_bot, (int32_t)ncol * cw, 1, T_RAISE);
            for (i = 0; i < ncol; i++) {
                uint32_t si = base + i;
                const step_t *st = &seq_steps(t)[si];
                int32_t bx = x0 + (int32_t)i * cw + 2, bw = cw - 4;
                int32_t vel = (st->time == ST_NOTE) ? step_vel(st) : 0;
                int32_t bh = vel ? clamp(vel * (vh - 10) / 127, 3, vh - 10) : 2;
                uint16_t bc = si == ui.cursor ? T_ACCENT : (vel ? c : T_DIM);
                uint32_t rat = (st->time == ST_NOTE) ? step_ratchet(st) : 0u;
                cv_rrect(bx, vy_bot - bh, bw, bh, 1, bc, T_SURF);
                if (rat > 1u) {
                    uint32_t r2;
                    for (r2 = 0u; r2 < rat && r2 < 4u; r2++)
                        cv_rect(bx + (int32_t)r2 * 2, vy0, 1, 3, T_THEME);
                }
            }
        }
    }
#else
    for (i = 0; i < ncol; i++) {                      /* the notes */
        uint32_t si = base + i, s = pr_src(t, si, len), nx = (si + 1u) % len;
        const step_t *st, *ns = &seq_steps(t)[nx];
        int32_t x = PR_X0 + (int32_t)i * PR_CW, y = -10000;
        uint16_t col;
        if (s == NSTEP)
            continue;                                 /* a REST, empty, or a TIE after one */
        st = &seq_steps(t)[s];
        col = s == ui.cursor || si == ui.cursor ? T_ACCENT : c;
        if (s == si)
            pr_bars(st, x + 2, 9, col, (st->flags & SF_ACCENT) != 0u, &y, step_ratchet(st));
        else                                          /* a TIE: the bars on through the gap before */
            pr_bars(st, x - 1, 12, col, (st->flags & SF_ACCENT) != 0u, &y, 1u);
        if ((st->flags & SF_SLIDE) && step_ratchet(st) == 1u &&   /* (a ratcheted step never slides out) */
            ns->time == ST_NOTE && ns->n && y >= PR_Y0 && y < ybot) {
            int32_t ny = clamp(pr_row_y(ns->note[0]), PR_Y0, ybot - PR_RH);
            cv_line(x + 10, y + 2, x + 14, ny + 2, T_TEXT);   /* the slide into the next note */
        }
    }
#endif
}
/* SEQ > STEP on a DRUM track: the grid, 8 lanes x the 16 steps of the page shown. Lanes by their two-letter
 * names (BD SD CP CH OH TM RS CB; CG CL CY on the other kits). A hit is a rounded square (accented: the
 * accent; a RATCH step's: its 2..4 parts as bars), an empty step a dot (brighter on the beats and on the selected lane); the selected lane is
 * underlaid RAISE, the cursor framed in TEXT; a TEXT bar over the step playing. 1.4.1: a muted lane (the EDIT layer's
 * black keys, eng_drum.c drum_mute): its name DIM, the MUTE icon after it, its hits DIM */
static void graph_grid(const track_t *t, uint16_t c)
{
    uint32_t l, i, len = (uint32_t)t->p[P_SLEN], base = ui.bank * 16u, mute = drum_mute[trk_index(t) % NPART];
    uint32_t trk_i = trk_index(t);
    int32_t pw_cv = (int32_t)(cv_w ? cv_w : 240u), gh_cv = (int32_t)graph_h();
    int32_t hd = (pw_cv >= 340 && gh_cv >= 240);
#if FELUCCA_UNLEASHED
    int is_afro = (t->engine == ENGI_DRUM && drum_kit_plays(t->p[P_E0]) == DK_AFROPERU);
#else
    int is_afro = 0;
#endif
    int32_t y0 = hd ? 48 : 6;
    int32_t x_step0 = hd ? 96 : 40;
    int32_t cw = hd ? ((pw_cv - x_step0 - 12) / 16) : 12;
    int32_t row_pitch = hd ? 42 : 14;
    if (hd) {
        cv_text_on(14, 10, &AF_M, is_afro ? "AFROPR 8-LANE GRID" : "DRUM 8-LANE GRID", T_THEME, T_SURF);
        cv_text_r(pw_cv - 14, 12, &AF_S, is_afro ? "AFROPR" : ENGINES[t->eng_req % NENGINES]->name,
                  is_afro ? T_ACCENT : T_MID, T_SURF);
        cv_rect(14, 38, pw_cv - 28, 1, T_RAISE);
    }
    for (i = 0; i < 16u && base + i < len; i++) {   /* a parameter lock: a mark over the step; CHANCE / RATCH / */
        if (motion_step_locked(trk_i, base + i))      /* NUDGE set (1.5.1, DETAIL): a dot under it */
            cv_rect(x_step0 + 1 + (int32_t)i * cw, hd ? 42 : 1, cw - 4, 2, T_ACCENT);
        if (step_detailed(&seq_steps(t)[base + i]))
            cv_rect(x_step0 + 3 + (int32_t)i * cw, hd ? 45 : 3, cw - 8 > 3 ? cw - 8 : 3, 2, c);
    }
    for (l = 0; l < NLANE; l++) {
        int32_t y = y0 + (hd ? 0 : 4) + (int32_t)l * row_pitch;
        int sel = l == ui.lane, mu = (mute >> l) & 1u;
        uint16_t row = sel ? T_RAISE : T_SURF, hc = mu ? T_DIM : c, ac = mu ? T_DIM : T_ACCENT;
        int32_t box_h = hd ? 36 : 14;
        if (sel) {
            GFX_HOOK_ALIGN(0, 0, pw_cv, 0, AL_H | AL_CELLS, "drum lane fill centred");
            cv_rrect(hd ? 10 : 6, y, pw_cv - (hd ? 20 : 12), box_h, 3, T_RAISE, T_SURF);
        }
        GFX_HOOK_ALIGN(0, y + 2, 0, y + box_h - 2, AL_V, "drum lane label on its hits' line");
        if (hd) {
            cv_text_on(16, y + CAP_IN(S, box_h), &AF_S, drum_lane_name(t, l), mu ? T_DIM : sel ? T_ACCENT : T_MID, row);
            if (mu)
                cv_icon_in(76, y, 0, box_h, 12, ICON_MUTE, T_DIM, row);
        } else {
            cv_text_on(10, y - 1, &AF_S, drum_lane_abbr(t, l), mu ? T_DIM : sel ? T_ACCENT : T_MID, row);
            if (mu) {
                GFX_HOOK_ALIGN(0, y, 0, y + 14, AL_V, "drum lane mute icon centred up/down");
                cv_icon_in(27, y, 0, 14, 12, ICON_MUTE, T_DIM, row);
            }
        }
        for (i = 0; i < 16u && base + i < len; i++) {
            const step_t *st = &seq_steps(t)[base + i];
            uint32_t b = 1u << l;
            int32_t x = x_step0 + (int32_t)i * cw;
            int32_t pw = hd ? (cw - 3) : 10, py = y + (hd ? 7 : 2), ph = hd ? 22 : 10;
            if ((step_lanes(st) & b) && step_ratchet(st) > 1u)
                pr_split(x, py, pw, ph, (step_accents(st) & b) ? ac : hc, step_ratchet(st));
            else if (step_lanes(st) & b)
                cv_rrect(x, py, pw, ph, hd ? 3 : 2, (step_accents(st) & b) ? ac : hc, row);
            else
                cv_rect(x + pw / 2 - 1, y + box_h / 2 - 1, hd ? 3 : 2, hd ? 3 : 2, i % 4u == 0u || sel ? T_MID : T_DIM);
            if (sel && base + i == ui.cursor)
                cv_frame(x - 1, py - 1, pw + 2, ph + 2, T_TEXT);
        }
    }
    if (song.playing && t->seq_idx < len && t->seq_idx / 16u == ui.bank)
        cv_rect(x_step0 + (int32_t)(t->seq_idx % 16u) * cw, y0 - 4, cw - 2, 3, T_TEXT);
}
/* SEQ > DETAIL (1.5.1, Discussion #199): the cursor's 16 steps as four lanes, the knobs' order top to bottom, each
 * named on the left (the lane of the knob just turned in the accent): CHANCE a bar as high as the chance, RATCH the
 * step's bar in its 2..4 parts (as the roll draws a ratchet), NUDGE a tick left / right of the step's middle, VEL a bar
 * as high as the velocity (an ACC step's full, TEXT). Off its default a value is bright (THEME, the cursor's ACCENT),
 * at it faint (RAISE: 100 %, x1, 0, a VEL never set); DIM where it does not play (a NUDGE with QUANTIZE ON or on a
 * ratchet, a VEL under ACC). A step that plays nothing: a dot (a value left on it DIM); past LEN nothing. The cursor
 * framed through the lanes, the step playing a line */
#define SD_X0 36                                    /* the first step column (12 px each) */
static void graph_detail(const track_t *t, uint16_t c)
{
    static const char *const NAME[4] = {"CHN", "RAT", "NDG", "VEL"};
    static const uint8_t LY_SD[4] = {4, 38, 62, 86}, LH_SD[4] = {28, 18, 18, 28};
    static const uint16_t LY_HD[4] = {48, 152, 232, 312}, LH_HD[4] = {88, 64, 64, 88};
    int32_t pw_cv = (int32_t)(cv_w ? cv_w : 240u), gh_cv = (int32_t)graph_h();
    int32_t hd = (pw_cv >= 340 && gh_cv >= 240);
    int32_t x0 = hd ? 60 : SD_X0, cw = hd ? ((pw_cv - 72) / 16) : 12;
    uint32_t i, l, len = (uint32_t)t->p[P_SLEN], base = ui.bank * 16u, ncol;
    ncol = base < len ? (len - base < 16u ? len - base : 16u) : 0u;
    if (hd) {
        cv_text_on(14, 10, &AF_M, "STEP DETAIL", T_THEME, T_SURF);
        cv_rect(14, 38, pw_cv - 28, 1, T_RAISE);
    }
    for (l = 0; l < 4u; l++) {
        int32_t ly = hd ? (int32_t)LY_HD[l] : (int32_t)LY_SD[l];
        int32_t lh = hd ? (int32_t)LH_HD[l] : (int32_t)LH_SD[l];
        int32_t yb = ly + lh;
        cv_rect(x0, yb, (int32_t)ncol * cw + 1, 1, T_GRID);
        cv_text_on(hd ? 14 : 8, ly + lh / 2 - 8, &AF_S, NAME[l], ui.hot_t && ui.hot_col == l ? T_ACCENT : T_MID, T_SURF);
    }
    for (i = 0; i < ncol; i++) {
        uint32_t si = base + i;
        const step_t *st = &seq_steps(t)[si];
        int32_t x = x0 + (int32_t)i * cw;
        uint16_t hi = si == ui.cursor ? T_ACCENT : c;
        if (si == ui.cursor)
            cv_frame(x, hd ? 44 : 1, cw + 1, hd ? 360 : 116, T_TEXT);
        if (song.playing && si == t->seq_idx)
            cv_rect(x + cw / 2, hd ? 45 : 2, 1, hd ? 358 : 114, T_ACCENT);
        for (l = 0; l < 4u; l++) {
            uint32_t k = SD_KIND[l];
            int32_t v = ev_sval(st, k), y = hd ? (int32_t)LY_HD[l] : (int32_t)LY_SD[l];
            int32_t h = hd ? (int32_t)LH_HD[l] : (int32_t)LH_SD[l], set = v != ev_sdefv(k), bh;
            int32_t bw = cw - 3;
            uint16_t col;
            if (!sd_takes(st, k) && !set) {           /* nothing plays there */
                cv_rect(x + cw / 2 - 1, y + h - 3, 2, 2, T_DIM);
                continue;
            }
            col = !sd_takes(st, k) ? T_DIM : set ? hi : T_RAISE;
            if (k == EVK_CHANCE && v > 100) {
                int32_t cd = v - 100, j, nb = cd < 10 ? COND_B[cd - 1] : 0;
                int32_t step_h = hd ? 12 : 7;
                for (j = 0; j < nb; j++)
                    cv_rect(x + 2, y + h - (step_h + 1) - step_h * j, bw, step_h - 2, j == COND_A[cd - 1] - 1 ? col : T_GRID);
                if (!nb)
                    cv_frame(x + 2, y + 2, bw, h - 2, col);
                if (cd == (int32_t)COND_NFILL)
                    cv_rect(x + 2, y + h / 2, bw, 1, col);
            } else if (k == EVK_CHANCE) {
                bh = v * h / 100;
                cv_rect(x + 2, y + h - (bh < 2 ? 2 : bh), bw, bh < 2 ? 2 : bh, col);
            } else if (k == EVK_RATCH) {
                pr_split(x + 2, y + (hd ? 18 : 5), bw, hd ? 24 : 8, col, (uint32_t)v);
            } else if (k == EVK_NUDGE) {
                if (set && (t->p[P_SQNT] || !ev_nudge_plays(t, st)))
                    col = T_DIM;
                cv_rect(x + cw / 2, y + 2, 1, h - 4, T_GRID);
                if (!set)
                    cv_rect(x + cw / 2 - 1, y + h / 2 - 1, 3, 3, col);
                else
                    cv_rect(x + cw / 2 - 1 + v * (cw / 2 - 2) / 8, y + 3, 3, h - 6, col);
            } else if (st->flags & SF_ACCENT) {
                cv_rect(x + 2, y, bw, h, sd_takes(st, k) ? T_TEXT : T_DIM);
            } else {
                bh = v * h / 127;
                cv_rect(x + 2, y + h - (bh < 2 ? 2 : bh), bw, bh < 2 ? 2 : bh, col);
            }
        }
    }
}
/* SCL: the 12 keys as rounded bars (black keys high, white keys low): in the scale THEME, the root the
 * accent, out of the scale RAISE */
static void graph_scale(const track_t *t, uint16_t c)
{
    static const uint8_t BLACK[12] = {0, 1, 0, 1, 0, 0, 1, 0, 1, 0, 1, 0};
    uint32_t i, mask = scale_mask(t);
    int32_t pw_cv = (int32_t)(cv_w ? cv_w : 240u);
    int32_t hd = (pw_cv >= 340 && graph_ht >= 240);
    int32_t wide = (graph_ht > 120);
    if (hd) {
        int32_t top_y = 48, box_h = graph_ht - 92;
        int32_t kh = clamp(box_h * 58 / 100, 84, 184);
        int32_t ky_b = top_y + 18, ky_w = top_y + box_h - kh - 18;
        int32_t col_w = (pw_cv - 36) / 12;
        char b[28];
        str_cpy(b, "SCALE: ", sizeof b);
        str_cpy(b + 7, N_NOTE[(uint32_t)t->p[P_ROOT] % 12u], sizeof b - 7);
        str_cpy(b + str_len(b), " ", sizeof b - str_len(b));
        str_cpy(b + str_len(b), N_SCALE[clamp(t->p[P_SCALE], 0, (int32_t)NELEM(N_SCALE) - 1)], sizeof b - str_len(b));
        cv_text_on(14, 10, &AF_M, b, T_THEME, T_SURF);
        cv_text_r(pw_cv - 14, 12, &AF_S, N_QUANT[t->p[P_QUANT] % NELEM(N_QUANT)], T_ACCENT, T_SURF);
        cv_rect(14, 40, pw_cv - 28, 1, T_RAISE);
        cv_rrect(12, top_y, pw_cv - 24, box_h, 6, T_BG, T_SURF);
        for (i = 0; i < 12u; i++) {
            uint32_t deg = (i + 12u - (uint32_t)t->p[P_ROOT]) % 12u;
            int32_t x = 18 + (int32_t)i * col_w + 3;
            uint16_t col = (mask >> deg) & 1u ? (deg == 0u ? T_ACCENT : c) : T_RAISE;
            cv_rrect(x, BLACK[i] ? ky_b : ky_w, col_w - 6, kh, 4, col, T_BG);
        }
        str_cpy(b, "CHRD: ", sizeof b);
        str_cpy(b + 6, N_CHRD[t->p[P_CHRD] % NELEM(N_CHRD)], sizeof b - 6);
        cv_text_on(14, graph_ht - 30, &AF_S, b, T_MID, T_SURF);
        cv_text_r(pw_cv - 14, graph_ht - 30, &AF_S, "ROOT:ACCENT", T_TEXT, T_SURF);
        return;
    }
    if (wide) {
        int32_t top_y = 22, box_h = graph_ht - 46;
        int32_t kh = clamp(box_h * 58 / 100, 48, 112);
        int32_t ky_b = top_y + 10, ky_w = top_y + box_h - kh - 10;
        char b[28];
        str_cpy(b, "SCALE: ", sizeof b);
        str_cpy(b + 7, N_NOTE[(uint32_t)t->p[P_ROOT] % 12u], sizeof b - 7);
        str_cpy(b + str_len(b), " ", sizeof b - str_len(b));
        str_cpy(b + str_len(b), N_SCALE[clamp(t->p[P_SCALE], 0, (int32_t)NELEM(N_SCALE) - 1)], sizeof b - str_len(b));
        cv_text_on(10, 4, &AF_S, b, T_THEME, T_SURF);
        cv_text_r(230, 4, &AF_S, N_QUANT[t->p[P_QUANT] % NELEM(N_QUANT)], T_ACCENT, T_SURF);
        cv_rrect(10, top_y, 220, box_h, 4, T_BG, T_SURF);
        for (i = 0; i < 12u; i++) {
            uint32_t deg = (i + 12u - (uint32_t)t->p[P_ROOT]) % 12u;
            int32_t x = 13 + (int32_t)i * 18;
            uint16_t col = (mask >> deg) & 1u ? (deg == 0u ? T_ACCENT : c) : T_RAISE;
            cv_rrect(x + 3, BLACK[i] ? ky_b : ky_w, 12, kh, 3, col, T_BG);
        }
        str_cpy(b, "CHRD: ", sizeof b);
        str_cpy(b + 6, N_CHRD[t->p[P_CHRD] % NELEM(N_CHRD)], sizeof b - 6);
        cv_text_on(10, graph_ht - 18, &AF_S, b, T_MID, T_SURF);
        cv_text_r(230, graph_ht - 18, &AF_S, "ROOT:ACCENT", T_TEXT, T_SURF);
        return;
    }
    for (i = 0; i < 12u; i++) {
        uint32_t deg = (i + 12u - (uint32_t)t->p[P_ROOT]) % 12u;
        int32_t x = 13 + (int32_t)i * 18;
        uint16_t col = (mask >> deg) & 1u ? (deg == 0u ? T_ACCENT : c) : T_RAISE;
        cv_rrect(x + 3, BLACK[i] ? 6 : 38, 10, 52, 3, col, T_SURF);
    }
}
/* CHORD (SCL 2): the chord's name ("Cm7": the last one the track played; before any, the one on its ROOT from
 * C4) over the keys from the C below its lowest note (two octaves, three for a wide one): its notes THEME, its
 * root's ACCENT, the others RAISE. OFF or a kit: what to do instead */
static void panel_note(const char *a, const char *b, const char *c);
static void panel_alert(uint32_t id, const char *a);
static void graph_chord(const track_t *t, uint16_t c)
{
    static const uint8_t BLACK[12] = {0, 1, 0, 1, 0, 0, 1, 0, 1, 0, 1, 0};
    uint8_t nn[CHORD_MAX];
    uint32_t n, i, j, k = trk_index(t), lo, cnt, w;
    int32_t r;
    uint16_t mask;
    char b[12];
    const char *cap = "LAST";
    if (ui.cl_on) {
        static uint8_t ln[CHORD_MAX];
        for (n = 0; n < ui.cl_n && n < CHORD_MAX; n++)
            ln[n] = ui.cl_note[n];
        if (!n) {
            panel_note("PLAY THE NOTES", "[OCT+] KEEP THE CHORD", 0);
            return;
        }
        for (i = 1; i < n; i++)
            for (j = i; j > 0u && ln[j] < ln[j - 1u]; j--) {
                uint8_t x = ln[j];
                ln[j] = ln[j - 1u];
                ln[j - 1u] = x;
            }
        for (i = 0; i < n; i++)
            nn[i] = ln[i];
        r = nn[0];
        mask = 0;
        for (i = 0; i < n; i++)
            mask |= (uint16_t)(1u << ((nn[i] - nn[0]) % 12u));
        cap = "LEARNING";
        goto draw;
    }
    if (!t->p[P_CHRD]) {
        panel_note("CHORD KEYS OFF", "[K1] DIA3: IN-KEY CHORDS", 0);   /* (the title says what they are) */
        return;
    }
    if (chord_kit(t)) {
        panel_note("NO CHORDS ON KITS", 0, 0);
        return;
    }
    if (chord_last[k].n) {
        r = chord_last[k].root;
        mask = chord_last[k].mask;
        n = chord_last[k].n;
        for (i = 0; i < n; i++)
            nn[i] = chord_last[k].note[i];
    } else {
        n = chord_make(t, (uint32_t)(60 + t->p[P_ROOT]), nn, &r, &mask);
        cap = "ON ROOT";
    }
    if (trk_vmode(t) != V_POLY)
        cap = "ROOT ONLY";                              /* MONO / LEGATO / UNISON */
draw:
    {
    int32_t pw_cv = (int32_t)(cv_w ? cv_w : 240u), gh = (int32_t)graph_h();
    int32_t hd = (pw_cv >= 340 && gh >= 240);
    int32_t wide = (gh > 150);
    int32_t hdr_y = hd ? 10 : 8;
    chord_name(b, (uint32_t)r, mask);
    cv_text_on(14, hdr_y, &AF_M, b, T_TEXT, T_SURF);
    GFX_HOOK_ALIGN(0, 0, 0, hdr_y + AF_M.asc, AL_B, "chord caption on the name's baseline");
    cv_text_r(hd ? (pw_cv - 14) : 226, hdr_y + AF_M.asc - AF_S.asc, &AF_S, cap, T_MID, T_SURF);
    lo = nn[0] - nn[0] % 12u;
    cnt = nn[n - 1u] - lo < 24u ? 24u : 36u;
    w = (uint32_t)((hd ? (pw_cv - 36) : 216) / (int32_t)cnt);
    {
        int32_t kh = hd ? clamp((gh - 120) * 58 / 100, 80, 176)
                        : (wide ? clamp((gh - 82) * 58 / 100, 48, 102) : 48);
        int32_t ky_b = hd ? 56 : (wide ? 34 : 36);
        int32_t ky_w = hd ? (gh - 52 - kh) : (wide ? (gh - 34 - kh) : 62);
        if (hd) {
            cv_rect(14, 40, pw_cv - 28, 1, T_RAISE);
            cv_rrect(12, 46, pw_cv - 24, gh - 88, 6, T_BG, T_SURF);
        } else if (wide) {
            cv_rrect(10, 30, 220, gh - 56, 4, T_BG, T_SURF);
        }
        GFX_HOOK_ALIGN(0, 0, pw_cv, 0, AL_H | AL_CELLS | AL_N(cnt), "chord keys centred");
        for (i = 0; i < cnt; i++) {
            uint32_t note = lo + i, on = 0;
            int32_t x = (hd ? 18 : 13) + (int32_t)(i * w);
            for (j = 0; j < n; j++)
                on |= nn[j] == note;
            cv_rrect(x, BLACK[note % 12u] ? ky_b : ky_w, (int32_t)w - 2, kh, w > 6u ? 3 : 2,
                     !on ? T_RAISE : note % 12u == (uint32_t)r % 12u ? T_ACCENT : c, wide ? T_BG : T_SURF);
        }
        if (wide) {
            char nb[32];
            uint32_t pos = 0u;
            nb[0] = 0;
            for (i = 0; i < n && pos + 5u < sizeof nb; i++) {
                if (i) nb[pos++] = ' ';
                note_name(nb + pos, nn[i]);
                pos = (uint32_t)str_len(nb);
            }
            cv_text_on(hd ? 14 : 12, gh - (hd ? 30 : 20), &AF_S, nb, T_TEXT, T_SURF);
        }
    }
    }
}
/* the four sends as faders under their cards: a RAISE slot, the THEME fill from the bottom, a cap.
 * On 480x360 (graph_h() > 140), upgrades to 4 modern vertical segmented LED faders with calibrated ticks. */
#if FELUCCA_UNLEASHED
#define GFX_FADER_WELL_Y 14
#define GFX_FADER_WELL_W 24
#define GFX_FADER_NSEG 24

static int32_t graph_fx_well_bot(int32_t gh)
{
    return gh >= 280 ? (gh - 42) : (gh > 224 ? 210 : gh - 22);
}
#endif

static void graph_fx(const track_t *t, uint16_t c)
{
    uint32_t i;
#if FELUCCA_UNLEASHED
    int32_t gh = (int32_t)graph_h();
    int32_t pw_cv = (int32_t)(cv_w ? cv_w : 240u);
    int32_t hd = (pw_cv >= 340 && gh >= 240);
    if (gh > 140) {
        static const char *const FX_LBL[4] = {"DIST", "CHOR", "DLY", "REV"};
        int32_t well_y = hd ? 38 : GFX_FADER_WELL_Y;
        int32_t well_bot = graph_fx_well_bot(gh);
        int32_t well_h = well_bot - well_y;
        int32_t well_w = hd ? 34 : GFX_FADER_WELL_W;
        int32_t inner_y = well_y + 4;
        int32_t inner_bot = well_bot - 4;
        int32_t inner_h = inner_bot - inner_y;
        int32_t seg_pitch = inner_h / GFX_FADER_NSEG;
        int32_t seg_h = seg_pitch > 2 ? seg_pitch - 2 : 1;
        uint16_t dim_seg = ux_mix(T_BG, T_RAISE, 40);
        int32_t col_w = hd ? ((pw_cv - 24) / 4) : CARD_W;
        for (i = 0u; i < 4u; i++) {
            int32_t val = clamp(t->p[P_DIST + i], 0, 127);
            int32_t pct = (val * 100 + 63) / 127;
            int32_t col_x = hd ? (12 + (int32_t)i * col_w) : CARD_X(i);
            int32_t cx = col_x + col_w / 2;
            int32_t wx = cx - well_w / 2;
            int32_t tick_i, seg_i, knob_y;
            uint16_t fcol = (i == 0u) ? T_ACCENT : c;
            char pbuf[8];

            /* Top parameter label */
            cv_text_in(col_x + 2, hd ? 10 : 2, col_w - 4, &AF_S, FX_LBL[i], val ? fcol : T_MID, T_SURF);

            /* Calibrated 0 / 25 / 50 / 75 / 100% tick marks flanking the well */
            for (tick_i = 0; tick_i <= 4; tick_i++) {
                int32_t ty = inner_bot - (tick_i * inner_h) / 4;
                int32_t tw = (tick_i == 0 || tick_i == 2 || tick_i == 4) ? (hd ? 8 : 5) : (hd ? 5 : 3);
                uint16_t tc = (tick_i == 0 || tick_i == 2 || tick_i == 4) ? T_MID : T_DIM;
                cv_rect(wx - 3 - tw, ty, tw, 1, tc);
                cv_rect(wx + well_w + 3, ty, tw, 1, tc);
            }

            /* Rounded recessed well */
            cv_rrect(wx, well_y, well_w, well_h, 4, T_BG, T_SURF);

            /* 24 segmented backlit LED bars */
            for (seg_i = 0; seg_i < GFX_FADER_NSEG; seg_i++) {
                int32_t sy = inner_bot - (seg_i + 1) * seg_pitch + 1;
                int lit = val > 0 && ((seg_i * 127) / (GFX_FADER_NSEG - 1) <= val);
                uint16_t scol = dim_seg;
                if (lit) {
                    scol = (seg_i >= 18) ? ux_mix(fcol, T_ACCENT, 70) : fcol;
                    cv_rect(wx + 3, sy, well_w - 6, seg_h, scol);
                    if (seg_h >= 4)
                        cv_rect(wx + 4, sy, well_w - 8, 1, ux_mix(scol, T_TEXT, 30));
                } else {
                    cv_rect(wx + 4, sy, well_w - 8, seg_h, scol);
                }
            }

            /* Glowing thumb slider cap */
            {
                int32_t cap_hw = hd ? 22 : 15;
                int32_t cap_h = hd ? 14 : 10;
                knob_y = inner_bot - (val * (inner_h - cap_h) / 127) - cap_h / 2;
                knob_y = clamp(knob_y, inner_y, inner_bot - cap_h);
                cv_rrect(cx - cap_hw - 1, knob_y - 1, (cap_hw + 1) * 2, cap_h + 2, 3, val ? ux_mix(fcol, T_TEXT, 25) : T_MID, T_SURF);
                cv_rrect(cx - cap_hw, knob_y, cap_hw * 2, cap_h, 2, val ? fcol : T_RAISE, T_SURF);
                cv_rect(cx - cap_hw + 4, knob_y + cap_h / 2 - 1, cap_hw * 2 - 8, 2, val ? T_INK : T_TEXT);
            }

            /* Bottom numeric % readout */
            fmt_int(pbuf, pct);
            str_cpy(pbuf + str_len(pbuf), "%", sizeof pbuf - str_len(pbuf));
            cv_text_in(col_x + 2, well_bot + (hd ? 10 : 6), col_w - 4, &AF_S, pbuf, val ? T_TEXT : T_MID, T_SURF);
        }
        return;
    }
#endif
    for (i = 0; i < 4u; i++) {
        int32_t h = t->p[P_DIST + i] * 76 / 127, x = CARD_X(i) + 26;
        cv_rrect(x, 6, 4, 82, 2, T_RAISE, T_SURF);
        if (h > 3)
            cv_rrect(x, 88 - h, 4, h, 2, c, T_RAISE);
        cv_rrect(x - 4, 85 - h, 12, 6, 3, c, T_SURF);
    }
}

#if FELUCCA_UNLEASHED
static int graph_fx_touch(uint32_t kind, int32_t rx, int32_t ry, int32_t gw, int32_t gh)
{
    static int8_t fx_touch_col = -1;
    int32_t well_y, well_bot, inner_y, inner_bot, span, val;
    int32_t pw = gw > 0 ? gw : 240;
    int32_t hd = (pw >= 340 && gh >= 240);
    uint32_t i;
    if (kind >= 2u) {
        int was = fx_touch_col >= 0;
        fx_touch_col = -1;
        return was;
    }
    if (gh <= 140)
        return 0;
    well_y = hd ? 38 : GFX_FADER_WELL_Y;
    well_bot = graph_fx_well_bot(gh);
    inner_y = well_y + 4;
    inner_bot = well_bot - 4;
    span = inner_bot - inner_y;
    if (span <= 0)
        return 0;
    if (kind == 0u) {
        if (rx < 0 || rx >= pw || ry < 0 || ry >= gh)
            return 0;
        fx_touch_col = -1;
        if (hd) {
            int32_t col_w = (pw - 24) / 4;
            for (i = 0u; i < 4u; i++) {
                int32_t cx = 12 + (int32_t)i * col_w + col_w / 2;
                if (rx >= cx - col_w / 2 && rx <= cx + col_w / 2) {
                    fx_touch_col = (int8_t)i;
                    break;
                }
            }
        } else {
            for (i = 0u; i < 4u; i++) {
                int32_t cx = CARD_X(i) + 28;
                if (rx >= cx - 26 && rx <= cx + 26) {
                    fx_touch_col = (int8_t)i;
                    break;
                }
            }
        }
        if (fx_touch_col < 0)
            return 0;
    } else if (fx_touch_col < 0) {
        return 0;
    }
    val = clamp(((inner_bot - ry) * 127 + span / 2) / span, 0, 127);
    TSEL->p[P_DIST + (uint32_t)fx_touch_col] = (int16_t)val;
    motion_capture(TSEL, P_DIST + (uint32_t)fx_touch_col, (int16_t)val);
    ui.hot_col = (uint8_t)fx_touch_col;
    ui.hot_t = 40;
    ui.force = 1;
    return 1;
}
#endif
/* INSERT pages (1.5, fx.c track_insert): the drives and CRUSH as their curve, input (-1.5 .. +1.5 of a voice's full
 * scale) across, output up, dry and wet blended by MIX (fx.c ins_shape: the same shape; the dry diagonal RAISE); the
 * swept ones as two cycles of their sweep, as deep as DEPTH (FLANG the squared triangle, CHOR a sine, PHASR a
 * triangle). OFF: the dry diagonal, dim */
static void graph_insert_vals(int32_t ty, int32_t pa, int32_t pb, int32_t pc, int32_t mix, uint16_t c)
{
    int32_t x, cy = graph_ht / 2, a = 38 * graph_ht / 100, py = cy;
    int32_t m = ins_mixq(mix), g = 4096 + pa * pa * 3, lvl = LEVEL_Q12[pc & 127];
    uint32_t sh = ins_bits_sh(pa);
    int32_t is_shp = (ty >= IT_SOFT && ty <= IT_CRUSH)
#if FELUCCA_UNLEASHED
                     || (ty >= IT_SFLD && ty <= IT_HARM)
#endif
        ;
    ty = clamp(ty, 0, IT_N - 1);
    cv_rect(PANEL_X0, cy, PANEL_W, 1, T_RAISE);
    cv_line(PANEL_X0 + PANEL_W / 2, cy - a, PANEL_X0 + PANEL_W / 2, cy + a, T_RAISE);
    if (ty == IT_OFF || !is_shp || !m)
        cv_line(PANEL_X0 + PANEL_W / 6, cy + a, PANEL_X0 + PANEL_W * 5 / 6, cy - a, ty ? T_RAISE : T_DIM);
    if (ty == IT_OFF)
        return;
    for (x = 0; x < PANEL_W; x++) {
        int32_t y, w;
        if (!is_shp) {                               /* sweep / response curve */
            uint32_t ph = (uint32_t)x * (0xFFFFFFFFu / (PANEL_W / 2u))
#if FELUCCA_UNLEASHED
                        + ((mix > 0 && song.playing) ? ((ui.frame / 2u) << 25) : 0u)
#endif
                ;
            uint32_t tr = pf_tri(ph);
            w = ty == IT_CHORUS ? osc_sine(ph) * 2 : ty == IT_FLANGER ? (int32_t)((tr * tr) >> 16) * 2 - 65536 : (int32_t)tr * 2 - 65536;
            y = cy - (w >> 1) * a / 32768 * pb / 127;
        } else {                                     /* the curve: v in, dry v, wet shaped */
            int32_t v = (x - PANEL_W / 2) * 49152 / (PANEL_W / 2), o;
            o = ty == IT_CRUSH ? ins_shape(IT_CRUSH, v, sh) : (ins_shape((uint32_t)ty, ((v >> 3) * g) >> 9, 0) * lvl) >> 12;
            w = v + mulq16(o - v, (uint32_t)m << 1);
            y = cy - clamp(w, -49152, 49152) * a / 49152;
        }
        if (x)
            cv_line_t(PANEL_X0 + x - 1, py, PANEL_X0 + x, y, c, 2);
        py = y;
    }
}
#if FELUCCA_UNLEASHED
static void graph_insert_wide_slot(int slot_idx, int32_t ty, int32_t pa, int32_t pb, int32_t pc, int32_t mix,
                                   const track_t *t, uint16_t c)
{
    int32_t gh = (int32_t)graph_h();
    int32_t pw_cv = (int32_t)(cv_w ? cv_w : 240u);
    int32_t hd = (pw_cv >= 340 && gh >= 240);
    uint32_t ti = trk_index(t) % NTRK;
    int32_t dj = clamp((int32_t)crv_filt[ti], -64, 63);
    int32_t m = ins_mixq(mix), g = 4096 + pa * pa * 3, lvl = LEVEL_Q12[pc & 127];
    uint32_t sh = ins_bits_sh(pa);
    int32_t is_shp = (ty >= IT_SOFT && ty <= IT_CRUSH) || (ty >= IT_SFLD && ty <= IT_HARM);
    int on = (ty > 0 && mix > 0);
    int32_t box_x = hd ? 14 : 10, box_w = pw_cv - (hd ? 28 : 20);
    int32_t plot_y = hd ? 48 : 24, plot_h = hd ? (gh - 172) : (gh - 84);
    int32_t cy = plot_y + plot_h / 2, amp = (plot_h - 14) / 2;
    int32_t span = box_w - (hd ? 16 : 8), x0 = box_x + (hd ? 8 : 4);
    int32_t x, py = cy;
    char hdr[16], mb[12];
    ty = clamp(ty, 0, IT_N - 1);
    if (gh < 150) {
        graph_insert_vals(ty, pa, pb, pc, mix, c);
        return;
    }
    str_cpy(hdr, "INS ", sizeof hdr);
    hdr[4] = (char)('1' + clamp(slot_idx, 0, 2));
    hdr[5] = ':'; hdr[6] = ' ';
    str_cpy(hdr + 7, N_ITYPE[ty], sizeof hdr - 7);
    cv_text_on(hd ? 14 : 10, hd ? 10 : 4, hd ? &AF_M : &AF_S, hdr, on ? c : T_MID, T_SURF);

    if (on) {
        fmt_int(mb, (mix * 100 + 63) / 127);
        str_cpy(mb + str_len(mb), "%", sizeof mb - str_len(mb));
    } else {
        str_cpy(mb, "BYP", sizeof mb);
    }
    if (hd) {
        cv_rrect(pw_cv - 98, 9, 84, 26, 4, on ? T_ACCENT : T_RAISE, T_SURF);
        cv_text_in(pw_cv - 98, 9 + CAP_IN(S, 26), 84, &AF_S, mb, on ? T_INK : T_TEXT, on ? T_ACCENT : T_RAISE);
        cv_rect(14, 40, box_w, 1, T_RAISE);
    } else {
        cv_rrect(180, 3, 50, 15, 3, on ? T_ACCENT : T_RAISE, T_SURF);
        cv_text_in(180, 4, 50, &AF_S, mb, on ? T_INK : T_TEXT, on ? T_ACCENT : T_RAISE);
    }

    cv_rrect(box_x, plot_y, box_w, plot_h, hd ? 6 : 4, T_BG, T_SURF);
    cv_rect(x0, cy, span, 1, T_RAISE);
    cv_rect(pw_cv / 2, plot_y + 4, 1, plot_h - 8, T_RAISE);
    cv_line(x0 + span / 8, cy + amp, x0 + span * 7 / 8, cy - amp, T_DIM);
    if (ty != IT_OFF) {
        for (x = 0; x < span; x++) {
            int32_t y, w;
            if (!is_shp) {
                uint32_t ph = (uint32_t)x * (0xFFFFFFFFu / (uint32_t)(span / 2)) + ((on && song.playing) ? ((ui.frame / 2u) << 25) : 0u);
                uint32_t tr = pf_tri(ph);
                w = ty == IT_CHORUS ? osc_sine(ph) * 2
                  : ty == IT_FLANGER ? (int32_t)((tr * tr) >> 16) * 2 - 65536
                  : (int32_t)tr * 2 - 65536;
                y = cy - (w >> 1) * amp / 32768 * pb / 127;
            } else {
                int32_t half_s = span / 2;
                int32_t v = (x - half_s) * 49152 / half_s, o;
                o = ty == IT_CRUSH ? ins_shape(IT_CRUSH, v, sh)
                                   : (ins_shape((uint32_t)ty, ((v >> 3) * g) >> 9, 0) * lvl) >> 12;
                w = v + mulq16(o - v, (uint32_t)m << 1);
                y = cy - clamp(w, -49152, 49152) * amp / 49152;
            }
            y = clamp(y, plot_y + 4, plot_y + plot_h - 4);
            if (x > 0) cv_line_t(x0 + x - 1, py, x0 + x, y, on ? c : T_MID, hd ? 3 : 2);
            py = y;
        }
    }

    /* Track Bipolar DJ Filter Strip (LP < 0, HP > 0) */
    {
        int32_t fy = plot_y + plot_h + (hd ? 10 : 6), fh = gh - (hd ? 12 : 8) - fy;
        int32_t fx0 = box_x + (hd ? 10 : 6), fw = box_w - (hd ? 20 : 12);
        int32_t ftop = fy + (hd ? 28 : 16), fbot = fy + fh - (hd ? 8 : 4), fhgt = fbot - ftop;
        int32_t fcut = (dj < 0) ? (64 + dj) * 1000 / 64 : (dj > 0) ? dj * 1000 / 63 : 500;
        int32_t pfx = fx0, pfy = fbot;
        cv_rrect(box_x, fy, box_w, fh, hd ? 6 : 4, T_BG, T_SURF);
        cv_text_on(box_x + (hd ? 10 : 5), fy + (hd ? 6 : 2), &AF_S, "TRACK DJ FILT", dj ? T_ACCENT : T_MID, T_BG);
        if (dj == 0) str_cpy(mb, "FLAT", sizeof mb);
        else if (dj < 0) { str_cpy(mb, "LP ", sizeof mb); fmt_int(mb + 3, (-dj * 100 + 32) / 64); str_cpy(mb + str_len(mb), "%", 2); }
        else { str_cpy(mb, "HP ", sizeof mb); fmt_int(mb + 3, (dj * 100 + 31) / 63); str_cpy(mb + str_len(mb), "%", 2); }
        cv_text_r(box_x + box_w - (hd ? 10 : 6), fy + (hd ? 6 : 2), &AF_S, mb, dj ? T_TEXT : T_DIM, T_BG);
        if (fhgt >= 10) {
            for (x = 0; x <= 52; x++) {
                int32_t f = x * 1000 / 52, d = f - fcut, ad = d < 0 ? -d : d, db = 0, yy;
                if (dj < 0 && d > 0) db = -(ad * 20) / 10;
                else if (dj > 0 && d < 0) db = -(ad * 20) / 10;
                yy = clamp(fbot - (db + 420) * fhgt / 520, ftop, fbot);
                if (x > 0) cv_line_t(pfx, pfy, fx0 + (x * fw) / 52, yy, dj ? T_ACCENT : T_DIM, 2);
                pfx = fx0 + (x * fw) / 52; pfy = yy;
            }
        }
    }
}
#endif
static void graph_insert(const track_t *t, uint16_t c)
{
#if FELUCCA_UNLEASHED
    if (graph_h() >= 150u) {
        graph_insert_wide_slot(0, t->p[P_ITYPE], t->p[P_IA], t->p[P_IB], t->p[P_IC], t->p[P_IMIX], t, c);
        return;
    }
#endif
    graph_insert_vals(t->p[P_ITYPE], t->p[P_IA], t->p[P_IB], t->p[P_IC], t->p[P_IMIX], c);
}
/* SLICER page: the pattern's 16 steps, a 'x' step a full bar; a '.' step: GATE a bar as high as it stays
 * open (DEPTH), STUT hatched (it repeats the last 'x'); the step playing underlined. Grey when OFF. */
static void graph_slicer(const track_t *t, uint16_t c)
{
    uint32_t i, pat = sl_pattern(t), mode = (uint32_t)t->p[P_SLCR], cur = sl[t - trk].idx;
    int32_t pw_cv = (int32_t)(cv_w ? cv_w : 240u);
    int32_t hd = (pw_cv >= 340 && graph_ht >= 240);
    int32_t top = hd ? 48 : (8 * graph_ht / 100), bot = hd ? (graph_ht - 48) : (80 * graph_ht / 100), bh = bot - top;
    int32_t open = (bh - 2) - t->p[P_SLDEPTH] * (bh - 2) / 127;
    uint16_t col = mode == SL_OFF ? T_DIM : c;
    int32_t cw = hd ? ((pw_cv - 32) / 16) : 13, bw = hd ? (cw - 5) : 9;
    if (hd) {
        cv_text_on(14, 10, &AF_M, "SLICER GATE", T_THEME, T_SURF);
        cv_rect(14, 38, pw_cv - 28, 1, T_RAISE);
    }
    for (i = 0; i < 16u; i++) {
        int32_t x = hd ? (16 + (int32_t)i * cw) : bar_x(i), y;
        if ((pat >> i) & 1u) {
            cv_rrect(x, top, bw, bh, 2, mode == SL_OFF ? T_RAISE : col, T_SURF);
        } else if (mode == SL_STUT) {
            for (y = top; y < bot; y += 4)
                cv_rect(x, y, bw, 1, col);
        } else {
            cv_rrect(x, bot - 3, bw, 3, 1, T_RAISE, T_SURF);
            if (open > 3)
                cv_rrect(x, bot - open, bw, open, 2, T_RAISE, T_SURF);
        }
        if (mode != SL_OFF && i == cur)
            cv_rect(x, bot + 4, bw, 2, T_ACCENT);
    }
}
/* MOD page: the four slots as rows "1 LFO > CUT +50%" */
static void graph_mod(const track_t *t, uint16_t c)
{
    uint32_t k;
    int32_t pw_cv = (int32_t)(cv_w ? cv_w : 240u);
    int32_t hd = (pw_cv >= 340);
    for (k = 0; k < NMSLOT; k++) {
        const int16_t *p = &t->p[P_M1SRC + 3u * k];
        int32_t y = (hd ? 20 : 14) + (int32_t)k * (hd ? 48 : 24), rh = hd ? 36 : 17;
        int32_t on = p[0] && p[1] && p[2], sel = k == mod_ui_slot, x;
        uint16_t bg = sel ? T_THEME : T_SURF, col = sel ? T_INK : on ? c : T_DIM;
        char b[8];
        const char *unit;
        if (sel)
            cv_rrect(hd ? 12 : 6, y, pw_cv - (hd ? 24 : 12), rh, 4, T_THEME, T_SURF);
        b[0] = (char)('1' + k);
        b[1] = 0;
        GFX_HOOK_ALIGN(0, y, 0, y + rh, AL_V, "mod row text centred up/down");
        cv_text_on(hd ? 20 : 14, y + CAP_IN(M, rh), &AF_M, b, sel ? T_INK : T_MID, bg);
        GFX_HOOK_ALIGN(0, y, 0, y + rh, AL_V, "mod row text centred up/down");
        cv_text_on(hd ? 46 : 30, y + CAP_IN(M, rh), &AF_M, N_MSRC[clamp(p[0], 0, MS_N - 1)], col, bg);
        {
            int32_t ax0 = hd ? 136 : 84, ax1 = hd ? 158 : 98, ay = y + rh / 2;
            cv_line(ax0, ay, ax1, ay, col);
            cv_line(ax1 - 4, ay - 4, ax1, ay, col);
            cv_line(ax1 - 4, ay + 4, ax1, ay, col);
        }
        cv_text_on(hd ? 170 : 106, y + CAP_IN(M, rh), &AF_M, mod_dst_name(t, p[1]), col, bg);
        param_format(&TP[P_M1AMT], p[2], b, &unit);
        GFX_HOOK_ALIGN(0, y, 0, y + rh, AL_V, "mod row text centred up/down");
        x = cv_text_on(hd ? (pw_cv - 96) : 172, y + CAP_IN(M, rh), &AF_M, b, col, bg) + 2;
        GFX_HOOK_ALIGN(0, 0, 0, y + CAP_IN(M, rh) + AF_M.asc, AL_B, "mod row unit on its amount's baseline");
        cv_text_on(x, y + CAP_IN(M, rh) + AF_M.asc - AF_S.asc, &AF_S, unit, sel ? T_INK : T_DIM, bg);
    }
}

static uint32_t steps_hash(const track_t *t)
{
    uint32_t h = 2166136261u, i;
    for (i = 0; i < NSTEP; i++) {
        const step_t *st = &seq_steps(t)[i];
        h = (h ^ (st->note[0] + st->n * 128u + st->time * 1024u + st->flags * 4096u + st->note[1] * 65536u)) *
            16777619u;
        h = (h ^ (st->hit | (uint32_t)st->acc << 8 | (uint32_t)st->note[2] << 16 | (uint32_t)st->note[3] << 24)) * 16777619u;
        h = (h ^ (st->vel | (uint32_t)st->probability << 8)) * 16777619u;   /* (1.5.1: DETAIL, the marks) */
    }
    return h;
}

static uint32_t str_hash(uint32_t h, const char *s)
{
    while (*s)
        h = (h ^ (uint8_t)*s++) * 16777619u;
    return h;
}

/* One shared, reduced sample display. Decode only in the UI/main loop with a
 * private IMA state, 512 samples per frame; no audio voice state is touched.
 * Cache follows the sample zone, selected note and user-slot generation. */
#define SAMPLE_WAVE_COLS 96u
static struct {
    int16_t lo[SAMPLE_WAVE_COLS], hi[SAMPLE_WAVE_COLS];
    const smp_zone_t *zone;
    uint32_t key, gen, pos;
    int32_t pred, index, peak;
    uint8_t ready;
} sample_wave;

static uint32_t sample_wave_zone(const track_t *t)
{
    uint32_t si = (uint32_t)t->p[P_E0] % SMP_NALL, i, zi = 0xFFFFu;
    if (si < SMP_NSETS) {
        const smp_set_t *set = &SMP_SETS[si];
        for (i = 0; i < set->nz; i++)
            if (last_note >= SMP_ZONES[set->z0 + i].lo && last_note <= SMP_ZONES[set->z0 + i].hi) zi = set->z0 + i;
        if (zi == 0xFFFFu && set->nz) zi = set->z0;
    } else {
        uint32_t k = si - SMP_NSETS;
        for (i = 0; i < usr_nz[k]; i++)
            if (last_note >= usr_zone[k][i].lo && last_note <= usr_zone[k][i].hi) zi = 0x8000u | k << 5 | i;
        if (zi == 0xFFFFu && usr_nz[k]) zi = 0x8000u | k << 5;
    }
    return zi;
}

static void sample_wave_tick(const track_t *t)
{
    uint32_t zi = sample_wave_zone(t), key = zi + ((uint32_t)last_note << 16), i;
    if (key != sample_wave.key || sample_wave.gen != smp_user_gen || !sample_wave.zone) {
        sample_wave.key = key; sample_wave.gen = smp_user_gen;
        sample_wave.zone = zi == 0xFFFFu ? 0 : smp_zone(zi);
        sample_wave.pos = 0; sample_wave.pred = sample_wave.index = 0;
        sample_wave.peak = 1; sample_wave.ready = 0;
        for (i = 0; i < SAMPLE_WAVE_COLS; i++) sample_wave.lo[i] = sample_wave.hi[i] = 0;
    }
    const smp_zone_t *z = sample_wave.zone;
    if (!z || !z->n || sample_wave.ready) return;
    for (i = 0; i < 512u && sample_wave.pos < z->n; i++) {
        uint32_t pos = sample_wave.pos, b = SMP_DATA[z->off + (pos >> 1)];
        uint32_t code = (pos & 1u) ? b >> 4 : b & 15u;
        int32_t step = IMA_STEP[sample_wave.index], d = step >> 3;
        if (code & 4u) d += step;
        if (code & 2u) d += step >> 1;
        if (code & 1u) d += step >> 2;
        sample_wave.pred = clamp(sample_wave.pred + ((code & 8u) ? -d : d), -32768, 32767);
        sample_wave.index = clamp(sample_wave.index + IMA_IDX[code & 7u], 0, 88);
        uint32_t col = pos * SAMPLE_WAVE_COLS / z->n;
        int32_t v = sample_wave.pred, a = v < 0 ? -v : v;
        if (v < sample_wave.lo[col]) sample_wave.lo[col] = (int16_t)v;
        if (v > sample_wave.hi[col]) sample_wave.hi[col] = (int16_t)v;
        if (a > sample_wave.peak) sample_wave.peak = a;
        sample_wave.pos++;
    }
    sample_wave.ready = sample_wave.pos == z->n;
}

static void graph_sample(uint16_t c)
{
    uint32_t i;
    const smp_zone_t *z = sample_wave.zone;
    int32_t pw_cv = (int32_t)(cv_w ? cv_w : 240u);
    int32_t hd = (pw_cv >= 340 && graph_ht >= 240);
    int32_t wide = (graph_ht > 120);
    int32_t box_x = hd ? 14 : 10, box_w = hd ? (pw_cv - 28) : 220;
    int32_t x0 = hd ? 20 : 14, span = hd ? (pw_cv - 40) : 212;
    int32_t top = hd ? 48 : (wide ? 24 : 4), bot = hd ? (graph_ht - 48) : (wide ? (graph_ht - 24) : 90);
    int32_t cy = (top + bot) / 2, amp = (bot - top) / 2 - 4;
    if (hd) {
        cv_text_on(14, 10, &AF_M, "SAMPLE WAVEFORM", T_THEME, T_SURF);
        cv_text_r(pw_cv - 14, 12, &AF_S, (z->looped && TSEL->p[P_E3]) ? "LOOP ON" : "1-SHOT",
                  (z->looped && TSEL->p[P_E3]) ? T_ACCENT : T_DIM, T_SURF);
        cv_rect(14, 40, box_w, 1, T_RAISE);
        cv_rrect(box_x, 46, box_w, graph_ht - 88, 6, T_BG, T_SURF);
    } else if (wide) {
        cv_text_on(10, 4, &AF_S, "SAMPLE WAVEFORM", T_THEME, T_SURF);
        cv_text_r(230, 4, &AF_S, (z->looped && TSEL->p[P_E3]) ? "LOOP ON" : "1-SHOT",
                  (z->looped && TSEL->p[P_E3]) ? T_ACCENT : T_DIM, T_SURF);
        cv_rrect(10, 22, 220, graph_ht - 46, 4, T_BG, T_SURF);
    }
    cv_rect(x0, cy, span, 1, T_RAISE);
    for (i = 0; i < SAMPLE_WAVE_COLS; i++) {
        int32_t x = x0 + (int32_t)i * span / (SAMPLE_WAVE_COLS - 1u);
        cv_line(x, cy - sample_wave.hi[i] * amp / sample_wave.peak,
                x, cy - sample_wave.lo[i] * amp / sample_wave.peak, c);
    }
    if (z->looped && TSEL->p[P_E3]) {
        int32_t left = x0 + (int32_t)(z->ls * (uint32_t)span / z->n), right = x0 + (int32_t)(z->le * (uint32_t)span / z->n);
        cv_line(left, top + 2, left, bot - 2, T_ACCENT);
        cv_line(right, top + 2, right, bot - 2, T_ACCENT);
    }
    if (wide) {
        char b[24];
        str_cpy(b, "SET ", sizeof b); fmt_int(b + 4, TSEL->p[P_E0] + 1);
        cv_text_on(hd ? 14 : 10, graph_ht - (hd ? 30 : 18), &AF_S, b, T_MID, T_SURF);
        str_cpy(b, "LEN ", sizeof b); fmt_int(b + 4, (int32_t)(z->n / 1000u));
        str_cpy(b + str_len(b), "k", sizeof b - str_len(b));
        cv_text_r(hd ? (pw_cv - 14) : 230, graph_ht - (hd ? 30 : 18), &AF_S, b, T_TEXT, T_SURF);
    }
}

#if FELUCCA_SLICE
/* SLICES (ui_slice.c): the waveform from the marker before the selected one to the one after it */
static void graph_slices(void)
{
    uint32_t a, b, len, n = slice_count(), j = slice_sel(), i, src, div, ma, mb;
    int32_t pw_cv = (int32_t)(cv_w ? cv_w : 240u), gh = (int32_t)graph_h();
    int32_t hd = (pw_cv >= 340 && gh >= 240);
    int32_t wide = (gh > 140);
    int32_t x0_p = hd ? 16 : 12, span = hd ? (pw_cv - 32) : (int32_t)SP_COLS;
    int32_t top = hd ? 48 : (wide ? 8 : 6), bot = hd ? (gh - 82) : (wide ? (gh - 48) : 86);
    int32_t cy = (top + bot) / 2, amp = (bot - top) / 2 - 4;
    int32_t ov_y = hd ? (gh - 60) : (wide ? (gh - 36) : 96);
    int32_t vw_y = hd ? (gh - 50) : (wide ? (gh - 29) : 103);
    int32_t ft_y = hd ? (gh - 32) : (wide ? (gh - 20) : 104);
    char t[20], u[12];
    if (!slice_src(&src, &div) || !n) {             /* (it plays a sine: eng_slice.c) */
        panel_alert(ICON_X_NOFILE, "SAMPLE NOT FOUND");
        return;
    }
    slice_view(&a, &b, &len);
    slice_env(a, b);
    ma = slice_mark(0);
    mb = slice_mark(n);
    if (hd) {
        cv_text_on(16, 10, &AF_M, "SLICE MARKERS", T_THEME, T_SURF);
        cv_rect(16, 38, span, 1, T_RAISE);
    }
#define SPX(p) (x0_p + (int32_t)((uint32_t)((p) - a) * (uint32_t)span / (b - a)))   /* p in [a, b] */
    if (j < n) {                                     /* the selected slice */
        uint32_t s0 = slice_mark(j), s1 = slice_mark(j + 1u);
        int32_t x0 = SPX(s0 > a ? s0 : a), x1 = SPX(s1 < b ? s1 : b);
        if (x1 > x0)
            cv_rect(x0, top, x1 - x0, bot - top, T_TINT);
    }
    for (i = 0; i < (uint32_t)span; i++) {
        uint32_t sc = (uint32_t)((uint64_t)i * SP_COLS / (uint32_t)span);
        uint32_t p = a + (uint32_t)((uint64_t)i * (b - a) / (uint64_t)span);
        if (sc >= SP_COLS) sc = SP_COLS - 1u;
        cv_line(x0_p + (int32_t)i, cy - sp.hi[sc] * amp / 64, x0_p + (int32_t)i, cy - sp.lo[sc] * amp / 64,
                p >= ma && p < mb ? T_THEME : T_DIM);
    }
    for (i = 0; i <= n; i++) {                       /* the markers in the view (the selected one last: on top) */
        uint32_t p = slice_mark(i);
        if (i != j && p >= a && p <= b)
            cv_rect(SPX(p), top - 2, 1, (bot - top) + 4, T_MID);
    }
    {
        uint32_t p = slice_mark(j);
        if (p >= a && p <= b) {
            int32_t mx = SPX(p);
            if (mx > x0_p + span - 2) mx = x0_p + span - 2;
            cv_rect(mx, top - 4, 2, (bot - top) + 8, T_ACCENT);
        }
    }
#undef SPX
    cv_rrect(x0_p, ov_y, span, hd ? 5 : 3, 1, T_RAISE, T_SURF);   /* the whole: every marker, the view */
    for (i = 0; i <= n; i++)
        cv_rect(x0_p + (int32_t)((uint64_t)slice_mark(i) * (uint64_t)(span - 1) / len), ov_y - 2, 1, hd ? 9 : 7, i == j ? T_ACCENT : T_MID);
    {
        int32_t x0 = x0_p + (int32_t)((uint64_t)a * (uint64_t)span / len), x1 = x0_p + (int32_t)((uint64_t)b * (uint64_t)span / len);
        cv_rect(x0, vw_y, x1 - x0 < 2 ? 2 : x1 - x0, hd ? 3 : 2, T_THEME);
    }
    str_cpy(t, "LEN ", sizeof t);
    slice_time(u, j < n ? slice_mark(j + 1u) - slice_mark(j) : len - mb);
    str_cpy(t + 4, u, sizeof t - 4);
    str_cpy(t + str_len(t), " S", sizeof t - str_len(t));
    cv_text(x0_p, ft_y, &AF_M, t, T_MID);
    cv_text_r(pw_cv - x0_p, ft_y, &AF_M, N_SLC_SRC[src], src && src != SLC_SRC_PIANO ? T_THEME : T_DIM, T_SURF);
}
#endif

/* WHEEL: the nine drawbars as rounded bars over RAISE slots */
static void graph_wheel(const track_t *t, uint16_t c)
{
    uint32_t k;
    static const char *const names[9] = {"16", "5.3", "8", "4", "2.7", "2", "1.6", "1.3", "1"};
    int32_t pw_cv = (int32_t)(cv_w ? cv_w : 240u);
    int32_t hd = (pw_cv >= 340 && graph_ht >= 240);
    int32_t wide = (graph_ht > 120);
    int32_t top = hd ? 50 : (wide ? 24 : 2), bot = hd ? (graph_ht - 40) : (wide ? (graph_ht - 24) : 75), slot_h = bot - top;
    int32_t lbl_y = hd ? (graph_ht - 28) : (wide ? (graph_ht - 16) : 82);
    int32_t col_w = hd ? ((pw_cv - 28) / 9) : 25;
    if (hd) {
        cv_text_on(14, 10, &AF_M, "TONEWHEEL DRAWBARS", T_THEME, T_SURF);
        cv_text_r(pw_cv - 14, 12, &AF_S, t->p[P_E4] ? "PERC ON" : "FULL 9", t->p[P_E4] ? T_ACCENT : T_MID, T_SURF);
        cv_rect(14, 40, pw_cv - 28, 1, T_RAISE);
    } else if (wide) {
        cv_text_on(10, 4, &AF_S, "TONEWHEEL DRAWBARS", T_THEME, T_SURF);
        cv_text_r(230, 4, &AF_S, t->p[P_E4] ? "PERC ON" : "FULL 9", t->p[P_E4] ? T_ACCENT : T_MID, T_SURF);
        cv_rect(10, 19, 220, 1, T_RAISE);
    }
    for (k = 0; k < 9u; k++) {
#if FELUCCA_UNLEASHED
        int32_t x = (hd ? 14 : 11) + (int32_t)k * col_w, level = wheel_ul_level_trk(trk_index(t), t->p, k);
#else
        int32_t x = (hd ? 14 : 11) + (int32_t)k * col_w, level = drw_level(t->p, k);
#endif
        if (t->p[P_E4] && k == 8u) level = 0; /* DSP's percussion cancels the 1-foot bar. */
        int hot = ui.hot_t && cur_page()->id[0] == P_E0 &&
                  (ui.hot_col == 0u || ui.hot_col == (k < 2u ? 1u : k < 4u ? 2u : 3u));
        int32_t bar_h = level * (slot_h - 4) / 8;
        int32_t cx = hd ? (x + col_w / 2) : (x + 9);
        int32_t sw = hd ? 8 : 4, bw = hd ? 26 : 12;
        cv_rrect(cx - sw / 2, top, sw, slot_h, hd ? 4 : 2, T_RAISE, T_SURF);
        if (level) cv_rrect(cx - bw / 2, bot - bar_h, bw, bar_h, hd ? 4 : 3, hot ? T_ACCENT : c, T_SURF);
        else cv_rrect(cx - bw / 2, bot - 3, bw, 3, 1, hot ? T_ACCENT : T_DIM, T_SURF);
        GFX_HOOK_ALIGN(x + 7, 0, x + 11, 0, AL_H, "wheel footage under its drawbar");
        cv_text_in(hd ? x : (x + 3), lbl_y, hd ? col_w : 12, &AF_S, names[k], T_MID, T_SURF);
    }
}
/* The FM charts' parts: an operator box 21 x 17 (rows 23 px apart, columns 24), junction dots, Manhattan routes */
#define FM_BH 17
static void fm_dot(int32_t x, int32_t y, uint16_t c) { cv_rect(x - 1, y - 1, 3, 3, c); }
/* a Manhattan route, 1 px: down from (x0, y0) to the jog row jy, across to x1, down to y1 */
static void fm_route(int32_t x0, int32_t y0, int32_t x1, int32_t jy, int32_t y1, uint16_t c)
{
    cv_rect(x0, y0, 1, jy - y0, c);
    cv_rect(x0 < x1 ? x0 : x1, jy, (x0 < x1 ? x1 - x0 : x0 - x1) + 1, 1, c);
    cv_rect(x1, jy, 1, y1 - jy, c);
}
/* a feedback loop on the operator box at (x, y): out of its right side, up, back in on top with an arrow */
static void fm_loop(int32_t x, int32_t y, uint16_t c)
{
    cv_rect(x + 11, y + 5, 5, 1, c);
    cv_rect(x + 15, y - 4, 1, 9, c);
    cv_rect(x, y - 4, 15, 1, c);
    cv_rect(x, y - 4, 1, 4, c);
    cv_line(x - 2, y - 3, x - 1, y - 2, c); cv_line(x + 2, y - 3, x + 1, y - 2, c);
}
/* the output bus under the carriers (the leftmost at cl, the rightmost at cr) at y bus, an arrow out on the right */
static void fm_bus(int32_t cl, int32_t cr, int32_t bus)
{
    cv_rect(cl, bus, cr + 24 - cl, 1, T_MID);
    cv_line(cr + 20, bus - 3, cr + 23, bus, T_MID); cv_line(cr + 20, bus + 3, cr + 23, bus, T_MID);
}

#ifndef FM6_CHART_HOOK
#define FM6_CHART_HOOK(kind, a, b) ((void)0)   /* ui_render.c (host tests): the chart's parts one by one (its lint) */
#endif
enum { FMH_BOX, FMH_ROUTE, FMH_CAR, FMH_BUS, FMH_FB, FMH_LABEL, FMH_END };
/* FM6's 32 algorithms as charts. FM6_CELL: per operator 1..6 its cell, the column in 24 px steps (bits 0..2) and
 * the row above the output bus (bits 4..5; row 0 = the carriers). The routes, the carriers and the feedback
 * operator are fm6_core.c's FM6_ALG itself (fm6_routes, fm6_car_ops, fm6_fb_op). ui_test.c checks the cells
 * against them (a modulator one row above what it modulates, the carriers on the bottom row and only they, one
 * operator per cell) and the routes against the 32 algorithms written out; ui_render.c lints every chart as drawn
 * (no route through a box or touching another route, no two boxes overlapping, all inside the panel). The cells:
 * a search for the fewest and shortest bends, the operators numbered left to right. */
static const uint8_t FM6_CELL[32][6] = {
    {0x00, 0x10, 0x01, 0x11, 0x21, 0x31}, {0x00, 0x10, 0x02, 0x12, 0x22, 0x32}, {0x00, 0x10, 0x20, 0x01, 0x11, 0x21},
    {0x00, 0x10, 0x20, 0x01, 0x11, 0x21}, {0x00, 0x10, 0x01, 0x11, 0x02, 0x12}, {0x00, 0x10, 0x01, 0x11, 0x02, 0x12},
    {0x00, 0x10, 0x01, 0x11, 0x12, 0x22}, {0x00, 0x10, 0x01, 0x12, 0x11, 0x21}, {0x00, 0x10, 0x02, 0x12, 0x13, 0x23},
    {0x00, 0x10, 0x20, 0x01, 0x11, 0x12}, {0x00, 0x10, 0x20, 0x01, 0x11, 0x12}, {0x00, 0x10, 0x03, 0x12, 0x13, 0x14},
    {0x00, 0x10, 0x02, 0x11, 0x12, 0x13}, {0x00, 0x10, 0x01, 0x11, 0x20, 0x21}, {0x00, 0x10, 0x02, 0x12, 0x21, 0x22},
    {0x01, 0x10, 0x11, 0x21, 0x12, 0x22}, {0x01, 0x12, 0x10, 0x20, 0x11, 0x21}, {0x01, 0x10, 0x12, 0x11, 0x21, 0x31},
    {0x00, 0x10, 0x20, 0x01, 0x02, 0x11}, {0x00, 0x01, 0x10, 0x02, 0x12, 0x13}, {0x00, 0x01, 0x10, 0x02, 0x03, 0x12},
    {0x00, 0x10, 0x01, 0x02, 0x03, 0x12}, {0x00, 0x01, 0x11, 0x02, 0x03, 0x12}, {0x00, 0x01, 0x02, 0x03, 0x04, 0x13},
    {0x00, 0x01, 0x02, 0x03, 0x04, 0x13}, {0x00, 0x01, 0x11, 0x02, 0x12, 0x13}, {0x00, 0x01, 0x11, 0x03, 0x13, 0x14},
    {0x00, 0x10, 0x01, 0x11, 0x21, 0x02}, {0x00, 0x01, 0x02, 0x12, 0x03, 0x13}, {0x00, 0x01, 0x02, 0x12, 0x22, 0x03},
    {0x00, 0x01, 0x02, 0x03, 0x04, 0x14}, {0x00, 0x01, 0x02, 0x03, 0x04, 0x05}};
/* algorithm a's routes: m[i] bit j: operator j + 1 modulates operator i + 1. FM6_ALG runs the operators sixth
 * first, each reading a bus (or none) and writing one (or adding to it): who wrote a bus modulates its reader */
static void fm6_routes(uint32_t a, uint8_t *m)
{
    const uint8_t *f = FM6_ALG[a & 31u];
    uint8_t bus[4] = {0, 0, 0, 0};
    uint32_t k;
    for (k = 0; k < 6u; k++) {
        uint32_t op = 5u - k, in = (f[k] >> 4) & 3u, o = f[k] & 3u;
        m[op] = in ? bus[in] : 0u;
        bus[o] = (uint8_t)(((f[k] & FM6_OADD) ? bus[o] : 0u) | 1u << op);
    }
}
/* the operator with feedback in algorithm a (0..5: operator 1..6) */
static uint32_t fm6_fb_op(uint32_t a)
{
    uint32_t k;
    for (k = 0; k < 5u && (FM6_ALG[a & 31u][5u - k] & 0xC0u) != 0xC0u; k++)
        ;
    return k;
}
/* the carriers of algorithm a: bit k operator k + 1 (fm6_carriers counts the sixth first) */
static uint32_t fm6_car_ops(uint32_t a)
{
    uint32_t c = fm6_carriers(a), r = 0, k;
    for (k = 0; k < 6u; k++)
        r |= (c >> (5u - k) & 1u) << k;
    return r;
}
/* the algorithm FM6 plays on track t (0..31): ALG, or the patch's at PAT */
static uint32_t fm6_alg_of(const track_t *t)
{
    return t->p[P_E0] >= 1 && t->p[P_E0] <= 32 ? (uint32_t)t->p[P_E0] - 1u : fm6_patch[(t - trk) % NTRK][FP_ALG] & 31u;
}
/* FM6's EDIT pages: the algorithm, drawn as graph_fm draws DIGITAL's, "ALG 05" top left; SLOT on a bank voice (B1..B32,
 * 1.4.1): its name top right. Carriers THEME with INK
 * numerals, modulators RAISE with THEME ones; an operator at output level 0: a DIM numeral (a carrier on RAISE).
 * Routes THEME, the feedback loop MID (DIM at feedback 0), the output bus MID. The knob just turned in ACCENT:
 * ALG and PTCH the label, FB the loop, MLVL the routes, MRAT MEG VMOD the modulators, DTUN the carriers.
 * sel < 6 (the OPERATOR pages, ui_fm6op.c): that operator's box ACCENT with an INK numeral, its frequency top right */
static void graph_fm6(const track_t *t, uint16_t c, uint32_t sel)
{
    uint32_t alg = fm6_alg_of(t), k, j, car = fm6_car_ops(alg), top = 0, hi = 0, fbop = fm6_fb_op(alg), hotset = 0;
    uint32_t hot = ui.hot_t ? (uint32_t)cur_page()->id[ui.hot_col & 3u] : 0u;
    const uint8_t *pt = fm6_patch[(t - trk) % NTRK];
    int32_t pw_cv = (int32_t)(cv_w ? cv_w : 240u);
    int32_t hd = (pw_cv >= 340 && graph_ht >= 240);
    int32_t col_step = hd ? 36 : 24, row_step = hd ? 34 : 23, bh_box = hd ? 24 : FM_BH, bw_box = hd ? 30 : 21;
    int32_t x[6], y[6], bus, cl = pw_cv, cr = 0, fb = clamp(pt[FP_FB] + t->p[P_E1], 0, 7);
    uint8_t m[6], fan[6] = {0, 0, 0, 0, 0, 0};
    uint16_t rc = hot == P_E2 ? T_ACCENT : c;
    char b[7] = {'A', 'L', 'G', ' ', (char)('0' + (alg + 1u) / 10u), (char)('0' + (alg + 1u) % 10u), 0};
    if (hot == P_E3 || hot == P_E4 || hot == P_E5)
        hotset = 63u & ~car;
    else if (hot == P_E6)
        hotset = car;
    fm6_routes(alg, m);
    for (k = 0; k < 6u; k++) {
        uint32_t col = FM6_CELL[alg][k] & 7u, row = FM6_CELL[alg][k] >> 4;
        hi = col > hi ? col : hi;
        top = row > top ? row : top;
        for (j = 0; j < 6u; j++)
            fan[j] += (uint8_t)(m[k] >> j & 1u);
    }
    {
        int32_t cy = hd ? ((graph_ht - 48) / 2 + 24) : (graph_ht > 120) ? ((graph_ht - 16) / 2 + 6) : 50;
        bus = cy + ((hd ? 34 : 27) + row_step * (int32_t)top) / 2;
    }
    for (k = 0; k < 6u; k++) {
        x[k] = pw_cv / 2 + (int32_t)(FM6_CELL[alg][k] & 7u) * col_step - (int32_t)hi * (col_step / 2);
        y[k] = bus - 8 - bh_box - row_step * (int32_t)(FM6_CELL[alg][k] >> 4);
        if (car >> k & 1u) { cl = x[k] < cl ? x[k] : cl; cr = x[k] > cr ? x[k] : cr; }
    }
    for (k = 0; k < 6u; k++) {                       /* into k: its sources down to its jog row, across, down */
        for (j = 0; j < 6u; j++)
            if (m[k] >> j & 1u) {
                FM6_CHART_HOOK(FMH_ROUTE, j, k);
                fm_route(x[j], y[j] + bh_box, x[k], y[k] - 4, y[k], rc);
                if (fan[j] > 1u) fm_dot(x[j], y[k] - 4, rc);
                if (m[k] & (m[k] - 1u)) fm_dot(x[k], y[k] - 4, rc);
            }
        if (car >> k & 1u) {
            FM6_CHART_HOOK(FMH_CAR, k, 0);
            cv_rect(x[k], y[k] + bh_box, 1, bus - y[k] - bh_box, T_MID);
            if (x[k] != cl) fm_dot(x[k], bus, T_MID);
        }
    }
    FM6_CHART_HOOK(FMH_BUS, 0, 0);
    fm_bus(cl, cr, bus);
    FM6_CHART_HOOK(FMH_FB, fbop, 0);
    fm_loop(x[fbop], y[fbop], hot == P_E1 ? T_ACCENT : fb ? T_MID : T_DIM);
    for (k = 0; k < 6u; k++) {
        uint32_t on = pt[(5u - k) * FP_OP + FP_OL] != 0, fill_c = (car >> k & 1u) && on;
#if FELUCCA_UNLEASHED
        uint16_t heat_c = c;
        if (fill_c && !ux.style) {
            uint16_t ramp[12];
            uint16_t st5[5];
            uint32_t nst = 2u, mod_b = 0u, jj;
            if (ux.crypt) { st5[0] = T_DIM; st5[1] = ux_mix(T_SURF, T_REC, 65); st5[2] = T_REC; st5[3] = ux_mix(T_REC, T_ACCENT, 55); st5[4] = T_ACCENT; nst = 5u; }
            else if (ux.neon) { st5[0] = T_ACCENT; st5[1] = ux_mix(T_ACCENT, T_THEME, 50); st5[2] = T_THEME; st5[3] = ux_mix(T_THEME, T_REC, 50); st5[4] = ux_mix(T_ACCENT, T_TEXT, 40); nst = 5u; }
            else if (ux.quark) { st5[0] = ux_mix(T_SURF, T_THEME, 40); st5[1] = T_THEME; st5[2] = T_TEXT; st5[3] = T_ACCENT; nst = 4u; }
            else { st5[0] = ux_mix(T_SURF, T_THEME, 80); st5[1] = T_ACCENT; st5[2] = T_REC; nst = 3u; }
            for (jj = 0; jj < 12u; jj++) ramp[jj] = ne_ramp(st5, nst, (int32_t)jj * 1000 / 11);
            for (jj = 0; jj < 6u; jj++)
                if (m[k] >> jj & 1u) {
                    uint32_t ml = pt[(5u - jj) * FP_OP + FP_OL];
                    if (ml > mod_b) mod_b = ml;
                }
            if (k == fbop && (uint32_t)fb * 14u > mod_b) mod_b = (uint32_t)fb * 14u;
            heat_c = ramp[clamp((int32_t)mod_b * 11 / 99, 0, 11)];
        }
        uint16_t f = hotset >> k & 1u ? T_ACCENT : heat_c, fill = k == sel ? T_ACCENT : fill_c ? f : T_RAISE;
#else
        uint16_t f = hotset >> k & 1u ? T_ACCENT : c, fill = k == sel ? T_ACCENT : fill_c ? f : T_RAISE;
#endif
        char n[2] = {(char)('1' + k), 0};
        FM6_CHART_HOOK(FMH_BOX, k, 0);
        cv_rrect(x[k] - bw_box / 2, y[k], bw_box, bh_box, 3, fill, T_SURF);
        GFX_HOOK_ALIGN(x[k] - bw_box / 2, y[k], x[k] - bw_box / 2 + bw_box, y[k] + bh_box, AL_HV, "FM6 operator number in its box");
        cv_text_in(x[k] - bw_box / 2, y[k] + CAP_IN(S, bh_box), bw_box, &AF_S, n, fill_c || k == sel ? T_INK : on ? f : T_DIM, fill);
    }
    FM6_CHART_HOOK(FMH_LABEL, 0, 0);
    {
        int32_t hdr_y = hd ? 10 : (graph_ht > 120) ? 4 : (4 - GOY);
        const aafont_t *hf = hd ? &AF_M : &AF_S;
        cv_text(hd ? 14 : 10, hdr_y, hf, b, hot == P_E0 || hot == P_E7 ? T_ACCENT : T_MID);
        if (sel < 6u) {
            char fq[16] = {'O', 'P', (char)('1' + sel), ' ', 0};
            fop_freq(pt + (5u - sel) * FP_OP, fq + 4);
            cv_text_r(hd ? (pw_cv - 14) : 228, hdr_y, hf, fq, T_TEXT, T_SURF);
        } else if (fm6_bank_slot(fm6_slot[(t - trk) % NTRK]) >= 0) {
            char nm[11];
            for (k = 0; k < 10u; k++)
                nm[k] = (char)pt[FP_NAME + k];
            for (nm[10] = 0; k && nm[k - 1] == ' '; k--)
                nm[k - 1] = 0;
            cv_text_r(hd ? (pw_cv - 14) : 228, hdr_y, hf, nm, T_TEXT, T_SURF);
        }
        if (hd) {
            int32_t step_b = (pw_cv - 28) / 6;
            cv_rect(14, 40, pw_cv - 28, 1, T_RAISE);
            for (k = 0; k < 6u; k++) {
                int32_t bx = 14 + (int32_t)k * step_b + 4;
                int32_t bw = step_b - 8;
                uint32_t ol = pt[(5u - k) * FP_OP + FP_OL];
                int32_t bbw = (int32_t)(ol * (uint32_t)bw / 99u);
                cv_rect(bx, graph_ht - 24, bw, 8, T_RAISE);
                if (bbw > 0) cv_rect(bx, graph_ht - 24, bbw, 8, (car >> k & 1u) ? T_ACCENT : c);
            }
        } else if (graph_ht > 150) {
            for (k = 0; k < 6u; k++) {
                int32_t bx = 14 + (int32_t)k * 36;
                uint32_t ol = pt[(5u - k) * FP_OP + FP_OL];
                int32_t bw = (int32_t)(ol * 28u / 99u);
                cv_rect(bx, graph_ht - 16, 28, 5, T_RAISE);
                if (bw > 0) cv_rect(bx, graph_ht - 16, bw, 5, (car >> k & 1u) ? T_ACCENT : c);
            }
        }
    }
    FM6_CHART_HOOK(FMH_END, alg, 0);
}

/* OP ENV (ui_fm6op.c) */
static void graph_fm6env(const track_t *t, uint16_t c)
{
    static const char *const STG[4] = {"ATK", "DEC", "SUS", "REL"};
    const uint8_t *op = fop_bytes((uint32_t)(t - trk));
    int32_t pw_cv = (int32_t)(cv_w ? cv_w : 240u);
    int32_t hd = (pw_cv >= 340 && graph_ht >= 240);
    int32_t wide = (graph_ht > 120);
    int32_t hdr_y = hd ? 10 : wide ? 4 : (4 - GOY);
    int32_t top = hd ? 54 : wide ? 26 : 24, bot = hd ? (graph_ht - 52) : wide ? (graph_ht - 24) : 88, x[6], y[6], k;
    uint32_t sg = fop_stg & 3u;
    char b[24] = {'O', 'P', (char)('1' + fop_op % 6u), 0};
#define FEGY(l) (bot - (int32_t)(l) * (bot - top) / 99)
#define FEGW(r) ((hd ? 12 : 4) + (99 - (int32_t)(r)) * (99 - (int32_t)(r)) * (hd ? 72 : 44) / 9801)
    if (hd) {
        cv_rect(14, 40, pw_cv - 28, 1, T_RAISE);
        cv_rrect(12, 46, pw_cv - 24, graph_ht - 88, 6, T_BG, T_SURF);
    } else if (wide) {
        cv_rrect(10, 22, 220, graph_ht - 46, 4, T_BG, T_SURF);
    }
    x[0] = hd ? 22 : 14;
    y[0] = FEGY(op[FP_L1 + 3]);
    for (k = 0; k < 3; k++) {
        x[k + 1] = x[k] + FEGW(op[FP_R1 + k]);
        y[k + 1] = FEGY(op[FP_L1 + k]);
    }
    x[5] = hd ? (pw_cv - 22) : 224;
    x[4] = x[5] - FEGW(op[FP_R1 + 3]);
    y[4] = y[3];
    y[5] = y[0];
    cv_rect(hd ? 20 : (PANEL_X0 + 4), bot + 2, hd ? (pw_cv - 40) : (PANEL_W - 8), 1, T_RAISE);
    cv_rect(x[4], top, 1, bot - top + 1, T_RAISE);
    for (k = 0; k < 5; k++)
        cv_line_t(x[k], y[k], x[k + 1], y[k + 1], k != 3 && (uint32_t)(k < 3 ? k : 3) == sg ? T_ACCENT : c, hd ? 3 : 2);
    k = sg < 3u ? (int32_t)sg + 1 : 5;
    fm_dot(x[k], y[k], T_ACCENT);
#undef FEGY
#undef FEGW
    cv_text(hd ? 14 : 10, hdr_y, hd ? &AF_M : &AF_S, b, wide ? T_THEME : T_MID);
    str_cpy(b, STG[sg], sizeof b);
    str_cpy(b + str_len(b), "  R ", 5);
    fmt_int(b + str_len(b), op[FP_R1 + sg]);
    str_cpy(b + str_len(b), "  L ", 5);
    fmt_int(b + str_len(b), op[FP_L1 + sg]);
    cv_text_r(hd ? (pw_cv - 14) : 228, hdr_y, hd ? &AF_S : &AF_S, b, T_TEXT, T_SURF);
    if (wide) {
        cv_text_on(hd ? 14 : 10, graph_ht - (hd ? 30 : 18), &AF_S, "FM6 OP RATE/LEVEL", T_MID, T_SURF);
    }
}

#if FELUCCA_FM4
static const uint8_t FM_CELL[8][4] = {
    {0x00, 0x10, 0x20, 0x30}, {0x01, 0x11, 0x20, 0x22}, {0x01, 0x10, 0x20, 0x12}, {0x01, 0x12, 0x10, 0x20},
    {0x00, 0x10, 0x02, 0x12}, {0x00, 0x02, 0x04, 0x12}, {0x00, 0x02, 0x04, 0x14}, {0x00, 0x02, 0x04, 0x06}};
static const uint16_t FM_MOD[8] = {0x0842, 0x00C2, 0x004A, 0x0806, 0x0802, 0x0888, 0x0800, 0x0000};
static void graph_fm(const track_t *t, uint16_t c)
{
    uint32_t alg = (uint32_t)t->p[P_E0] & 7u, k, j, mods = FM_MOD[alg], car = 0, hop = 9;
    uint32_t hot = ui.hot_t ? (uint32_t)cur_page()->id[ui.hot_col & 3u] : 0u;
    int32_t pw_cv = (int32_t)(cv_w ? cv_w : 240u);
    int32_t hd = (pw_cv >= 340 && graph_ht >= 240);
    int32_t col_step = hd ? 34 : 24, row_step = hd ? 32 : 23, bh_box = hd ? 24 : FM_BH, bw_box = hd ? 28 : 21;
    int32_t x[4], y[4], lo = 7, hi = 0, top = 0, bus, cl = pw_cv, cr = 0, idx = t->p[P_E4];
    uint16_t ec = hot == P_E4 ? T_ACCENT : !idx ? T_DIM : idx < 64 ? T_MID : c;
    if (hot >= P_E1 && hot <= P_E3) hop = hot - P_E1 + 1u;
    else if (hot >= P_FM1_ATK && hot < P_E0) hop = (hot - P_FM1_ATK) / 5u;
    for (k = 0; k < 4u; k++) {
        int32_t col = FM_CELL[alg][k] & 7, row = FM_CELL[alg][k] >> 4;
        lo = col < lo ? col : lo; hi = col > hi ? col : hi; top = row > top ? row : top;
    }
    if (hd) {
        char ab[12] = {'A', 'L', 'G', ' ', (char)('1' + alg), 0};
        cv_text_on(14, 10, &AF_M, "DIGITAL FM4", T_THEME, T_SURF);
        cv_text_r(pw_cv - 14, 12, &AF_S, ab, T_ACCENT, T_SURF);
        cv_rect(14, 40, pw_cv - 28, 1, T_RAISE);
    }
    {
        int32_t cy = hd ? ((graph_ht - 36) / 2 + 24) : (graph_ht > 120) ? ((graph_ht - 16) / 2 + 4) : 50;
        bus = cy + ((hd ? 34 : 27) + row_step * top) / 2;
    }
    for (k = 0; k < 4u; k++) {
        x[k] = pw_cv / 2 + (FM_CELL[alg][k] & 7) * col_step - (lo + hi) * (col_step / 2);
        y[k] = bus - 8 - bh_box - row_step * (FM_CELL[alg][k] >> 4);
        if (FM_CELL[alg][k] < 0x10) { car |= 1u << k; cl = x[k] < cl ? x[k] : cl; cr = x[k] > cr ? x[k] : cr; }
    }
    for (k = 0; k < 4u; k++) {
        uint32_t m = (mods >> (4u * k)) & 15u;
        for (j = 0; j < 4u; j++) if (m >> j & 1u) {
            uint32_t fan = mods & (0x1111u << j);
            fm_route(x[j], y[j] + bh_box, x[k], y[k] - 4, y[k], ec);
            if (fan & (fan - 1u)) fm_dot(x[j], y[k] - 4, ec);
        }
        if (m & (m - 1u)) fm_dot(x[k], y[k] - 4, ec);
        if (car >> k & 1u) {
            cv_rect(x[k], y[k] + bh_box, 1, bus - y[k] - bh_box, T_MID);
            if (x[k] != cl) fm_dot(x[k], bus, T_MID);
        }
    }
    fm_bus(cl, cr, bus);
    fm_loop(x[3], y[3], hot == P_E6 ? T_ACCENT : t->p[P_E6] ? T_MID : T_DIM);
    for (k = 0; k < 4u; k++) {
        char b[2] = {(char)('1' + k), 0};
        uint32_t on = t->p[P_FM1_LEVEL + k * 5u] != 0, fill_c = (car >> k & 1u) && on;
        uint16_t f = k == hop ? T_ACCENT : c, fill = fill_c ? f : T_RAISE;
        cv_rrect(x[k] - bw_box / 2, y[k], bw_box, bh_box, 3, fill, T_SURF);
        GFX_HOOK_ALIGN(x[k] - bw_box / 2, y[k], x[k] - bw_box / 2 + bw_box, y[k] + bh_box, AL_HV, "DIGITAL operator number in its box");
        cv_text_in(x[k] - bw_box / 2, y[k] + CAP_IN(S, bh_box), bw_box, &AF_S, b, fill_c ? T_INK : on ? f : T_DIM, fill);
    }
}
#endif
/* Save-bank validity is expensive (CRC/import). Refresh it once per redraw or
 * twice per second, rather than parsing four projects on every UI frame. */
static char graph_pname[PROJ_SLOTS][13];              /* .. and the slots' names ("" none) */
static uint16_t graph_plen[PROJ_SLOTS][NTRK];         /* .. each track's pattern length (project_info: 1/48 quarters) */
static uint32_t graph_pden[PROJ_SLOTS][NTRK];         /* .. and its picture for SONG (project.c proj_density: 2 bits a cell) */
static uint8_t graph_pcell[PROJ_SLOTS][NTRK];         /* .. in this many cells (min(LEN, 16)) */
static uint32_t graph_pname_sig;
static int graph_project_used(uint32_t slot)
{
    static uint32_t ms, frame;
    static uint16_t mask;
    static uint8_t ready;
    if (!ready || fm1_ms - ms >= 500u || (ui.force && frame != ui.frame)) {
        uint32_t i; mask = 0;
        for (i = 0; i < PROJ_SLOTS; i++)
            mask |= (uint16_t)((project_info(i, graph_pname[i], graph_plen[i], graph_pden[i], graph_pcell[i]) != 0) << i);
        graph_pname_sig = fnv(fnv(2166136261u, graph_pname, sizeof graph_pname), graph_plen, sizeof graph_plen);
        graph_pname_sig = fnv(fnv(graph_pname_sig, graph_pden, sizeof graph_pden), graph_pcell, sizeof graph_pcell);
        ready = 1; ms = fm1_ms; frame = ui.frame;
    }
    return (mask >> (slot % PROJ_SLOTS)) & 1u;
}
static const char *graph_project_name(uint32_t slot)  /* (after graph_project_used) */
{
    return graph_pname[slot % PROJ_SLOTS];
}

/* SONG's timeline (graph_song): the sections left to right, each as wide as it plays: REPS x its clock track's pattern
 * (song_chain.c chain_clock: the first track not silent there; project_info: that track's LEN x DIV in its slot, what
 * chain_tick counts; a slot not saved, or every track silent: one bar). A short song is stretched over the strip
 * (fitted); a section under SG_MINW gets SG_MINW and the rest is shared out again; when the sections would get under
 * SG_FITBAR px a bar the song scrolls at SG_BAR px a bar, the view following the cursor's section and, playing, the
 * playing one. + ADD's slot (count < CHAIN_ROWS) at the end. Content px: 0 .. the width. Four lanes, T1 at the top */
static int sg_is_hd(void) { return graph_h() >= 240u && (cv_w >= 340u || ul_is_hd()); }
static int32_t sg_x0(void) { return sg_is_hd() ? 38 : 24; }
static int32_t sg_w(void) { return sg_is_hd() ? 350 : 210; }
static int32_t sg_y(void) { return sg_is_hd() ? 44 : 3; }
static int32_t sg_lh(void) { return sg_is_hd() ? 34 : 20; }
static int32_t sg_lg(void) { return sg_is_hd() ? 4 : 2; }
#define SG_X0 (sg_x0())                                /* the strip left edge */
#define SG_W (sg_w())
#define SG_Y (sg_y())                                  /* the lanes top */
#define SG_LH (sg_lh())                                /* a lane's height, SG_LG between two */
#define SG_LG (sg_lg())
#define SG_H ((int32_t)NTRK * (SG_LH + SG_LG) - SG_LG)
#define SG_LY(k) (SG_Y + (int32_t)(k) * (SG_LH + SG_LG))   /* lane k's top */
#define SG_GAP (sg_is_hd() ? 3 : 2)                    /* between two blocks (in a block's width) */
#define SG_MINW (sg_is_hd() ? 24 : 16)                 /* a block's least width, its gap included: a letter in it */
#define SG_ADDW (sg_is_hd() ? 30 : 20)                 /* + ADD's slot */
#define SG_BAR (sg_is_hd() ? 10 : 6)                   /* scrolled: px a bar */
#define SG_FITBAR (sg_is_hd() ? 5 : 3)                 /* fitted: at least this many px a bar */
#define SG_BARU 192u                                   /* a 4/4 bar in 1/48 quarters */
#define SG_RY (SG_Y + SG_H + (sg_is_hd() ? 5 : 3))     /* the ruler's line; its ticks and numbers under it */
typedef struct {
    uint32_t n, add, fit;                              /* the rows, + ADD shown, fitted (no scrolling) */
    uint32_t u0[CHAIN_ROWS + 1u];                      /* each row's start in 1/48 quarters; u0[n]: the song's length */
    int32_t x[CHAIN_ROWS + 2u];                        /* each row's left edge (content px); x[n]: + ADD's; x[n + 1]: the end */
} song_lay_t;
static struct { int32_t off; uint32_t frame; uint8_t init, cur, play, last; } sgv;   /* the view (scrolled) */
/* a * b / c without a 64-bit divide: a and c halved alike until a * b fits */
static uint32_t sg_muldiv(uint32_t a, uint32_t b, uint32_t c)
{
    while (b && a > 0xFFFFFFFFu / b) { a >>= 1; c >>= 1; }
    return c ? a * b / c : 0u;
}
static uint32_t song_unit(const chain_row_t *r)        /* one pass of a section: its clock track's (1/48 quarters) */
{
    uint32_t k = chain_clock(r), s = r->slot[k];
    return s < PROJ_SLOTS && graph_project_used(s) && graph_plen[s][k] ? graph_plen[s][k] : SG_BARU;
}
static void song_layout(song_lay_t *L)
{
    uint32_t i, n = chain_config.count <= CHAIN_ROWS ? chain_config.count : CHAIN_ROWS, nf = 0, uf = 0, chg = 1;
    uint64_t forced[2] = {0, 0};
    uint32_t wb;
    L->n = n;
    L->add = n < CHAIN_ROWS;
    L->u0[0] = 0;
    for (i = 0; i < n; i++)
        L->u0[i + 1u] = L->u0[i] + chain_config.row[i].repeat * song_unit(&chain_config.row[i]);
    wb = (uint32_t)SG_W - (L->add ? (uint32_t)SG_ADDW : 0u);
    while (chg) {                                      /* fitted: shared by length, SG_MINW the least */
        chg = 0; nf = 0; uf = 0;
        for (i = 0; i < n; i++)
            if ((forced[i >> 6] >> (i & 63u)) & 1u) nf++;
            else uf += L->u0[i + 1u] - L->u0[i];
        if (nf * (uint32_t)SG_MINW > wb)
            break;
        for (i = 0; i < n; i++)
            if (!((forced[i >> 6] >> (i & 63u)) & 1u) &&
                sg_muldiv(L->u0[i + 1u] - L->u0[i], wb - nf * (uint32_t)SG_MINW, uf) < (uint32_t)SG_MINW) {
                forced[i >> 6] |= (uint64_t)1 << (i & 63u);
                chg = 1;
            }
    }
    L->fit = nf * (uint32_t)SG_MINW <= wb && (!uf || sg_muldiv(SG_BARU, wb - nf * (uint32_t)SG_MINW, uf) >= (uint32_t)SG_FITBAR);
    if (L->fit) {
        uint32_t nb = 0, ub = 0;
        for (i = 0; i <= n; i++) {
            L->x[i] = (int32_t)(nb * (uint32_t)SG_MINW + (uf ? sg_muldiv(ub, wb - nf * (uint32_t)SG_MINW, uf) : 0u));
            if (i < n && ((forced[i >> 6] >> (i & 63u)) & 1u)) nb++;
            else if (i < n) ub += L->u0[i + 1u] - L->u0[i];
        }
    } else {
        L->x[0] = 0;
        for (i = 0; i < n; i++) {
            uint32_t w = ((L->u0[i + 1u] - L->u0[i]) * (uint32_t)SG_BAR + SG_BARU / 2u) / SG_BARU;
            L->x[i + 1u] = L->x[i] + (int32_t)(w > (uint32_t)SG_MINW ? w : (uint32_t)SG_MINW);
        }
    }
    L->x[n + 1u] = L->x[n] + (L->add ? SG_ADDW : 0);
}
static int32_t song_ux(const song_lay_t *L, uint32_t u)   /* 1/48 quarters -> content px (the blocks' scale) */
{
    uint32_t i = 0;
    while (i + 1u < L->n && u >= L->u0[i + 1u])
        i++;
    if (!L->n)
        return 0;
    return L->x[i] + (int32_t)sg_muldiv(u - L->u0[i], (uint32_t)(L->x[i + 1u] - L->x[i]), L->u0[i + 1u] - L->u0[i]);
}
static uint32_t song_cur(void) { return ui.song_row < chain_config.count ? ui.song_row : chain_config.count; }
/* the playhead, content px: the playing section's repeats played and its clock track's step in its pattern (-1: none) */
static int32_t song_playx(const song_lay_t *L)
{
    uint32_t r = chain.row, len, idx, reps;
    const track_t *t = &trk[chain.clk % NTRK];
    if (!chain.running || r >= L->n)
        return -1;
    len = t->p[P_SLEN] > 0 ? (uint32_t)t->p[P_SLEN] : 1u;
    idx = t->seq_pos >= 0x7FFFFFFFu ? 0u : t->seq_idx % len;
    reps = chain.config.row[r].repeat ? chain.config.row[r].repeat : 1u;
    return L->x[r] + (int32_t)sg_muldiv((reps - (chain.remaining <= reps ? chain.remaining : reps)) * len + idx,
                                        (uint32_t)(L->x[r + 1u] - L->x[r] - SG_GAP), reps * len);
}
/* once a frame: the view toward the cursor's block and the playing one (both when they fit, else the one that moved
 * last), a block's margin round them; halving the way with MENU > ANIM ON, at once on a redraw forced, a gap in
 * the frames or ANIM OFF. Returns the view's left edge */
static int32_t song_follow(const song_lay_t *L)
{
    uint32_t c = song_cur(), p = chain.running && chain.row < L->n ? chain.row : 0xFFu;
    int32_t a = L->x[c], b = c < L->n ? L->x[c + 1u] - SG_GAP : L->x[c] + SG_ADDW, tgt = sgv.off, d, m, end;
    int fresh = !sgv.init || ui.frame != sgv.frame + 1u, snap = fresh || ui.force || (ui_prefs & PREF_ANIM_OFF);
    if (sgv.init && sgv.frame == ui.frame)
        return sgv.off;
    if (fresh) {                                     /* the page (re)entered: the playing row first */
        sgv.off = 0;
        sgv.last = p != 0xFFu;
    } else if (p != sgv.play) {
        sgv.last = 1;
    } else if (c != sgv.cur) {
        sgv.last = 0;
    }
    if (p != 0xFFu) {
        int32_t pa = L->x[p], pb = L->x[p + 1u] - SG_GAP;
        if ((pb > b ? pb : b) - (pa < a ? pa : a) <= SG_W) {
            a = pa < a ? pa : a;
            b = pb > b ? pb : b;
        } else if (sgv.last) {
            a = pa;
            b = pb;
        }
    }
    m = (SG_W - (b - a)) / 2;
    m = m > SG_MINW ? SG_MINW : m < 0 ? 0 : m;
    if (a - m < tgt) tgt = a - m;
    if (b + m > tgt + SG_W) tgt = b + m - SG_W;
    end = L->x[L->n + 1u] - SG_W;
    tgt = L->fit || end < 0 ? 0 : tgt < 0 ? 0 : tgt > end ? end : tgt;
    d = tgt - sgv.off;
    sgv.off = snap ? tgt : sgv.off + (d / 3 ? d / 3 : d > 0 ? 1 : d < 0 ? -1 : 0);
    sgv.cur = (uint8_t)c;
    sgv.play = (uint8_t)p;
    sgv.frame = ui.frame;
    sgv.init = 1;
    return sgv.off;
}

/* MENU > LARGE's strip under the tall cards (ui.c LK_TALL): HOME's scope, ENV's ADSR, LFO's wave,
 * MIXER's tracks drawn small; on the other pages the page's title and number (their charts need the whole panel) */
enum { SK_NONE, SK_SCOPE, SK_ADSR, SK_LFO, SK_TRK, SK_TITLE };
static uint32_t strip_kind(void)
{
    uint32_t g;
    if (large_kind() != LK_TALL)
        return SK_NONE;
    if (ui.home)
        return SK_SCOPE;
    g = cur_page()->graph;
    return g == GR_ADSR ? SK_ADSR : g == GR_LFO ? SK_LFO : g == GR_TRK ? SK_TRK : SK_TITLE;
}
/* the page's title and its number in its family ("ENV DEST 2/2", EDIT: the engine's "OSC 1/2"); the piano roll: its
 * scale ("C MIN"); ti holds 20 (the footer, the strip) */
static void page_title(char *ti)
{
    const page_t *pg = cur_page();
    const track_t *t = TSEL;
    const engine_t *e = ENGINES[t->eng_req % NENGINES];
    uint32_t i, n = 0, k = 0;
    const char *pt = pg->scope == SC_ENGINE ? e->page_title[pg->id[0] != P_E0] : 0;   /* EDIT: the engine's */
    for (i = 0; i < NPAGES; i++)
        if (PAGES[i].fam == pg->fam && page_visible(i)) {
            n++;
            if (i == ui.page)
                k = n;
        }
    str_cpy(ti, pt ? pt : grid_on() && !detail_on() ? "GRID" : pg->title, 12);
    if (n > 1) {
        str_cpy(ti + str_len(ti), " ", 4);
        fmt_int(ti + str_len(ti), (int32_t)k);
        str_cpy(ti + str_len(ti), "/", 4);
        fmt_int(ti + str_len(ti), (int32_t)n);
    }
    if (pg->graph == GR_ROLL && !drum_track(t) && !detail_on()) {   /* the piano roll: its tinted rows' scale ("C MIN") */
        str_cpy(ti, N_NOTE[(uint32_t)t->p[P_ROOT] % 12u], 4);
        str_cpy(ti + str_len(ti), " ", 4);
        str_cpy(ti + str_len(ti), N_SCALE[clamp(t->p[P_SCALE], 0, (int32_t)(sizeof N_SCALE / sizeof N_SCALE[0]) - 1)], 8);
    }
}
/* the strip's title: L centred (M when L lacks a glyph or is too wide) */
static void graph_title(void)
{
    char ti[20];
    const aafont_t *f = &AF_L;
    int32_t y;
    page_title(ti);
    if (!large_face_has(ti) || text_w(f, ti) > 220)
        f = &AF_M;
    y = f == &AF_L ? CAP_IN(L, LG_H_GRAPH) : CAP_IN(M, LG_H_GRAPH);
    GFX_HOOK_ALIGN(0, 0, 240, LG_H_GRAPH, AL_HV, "large strip title centred");
    cv_text_in(0, y, 240, f, ti, T_THEME, T_SURF);
}

#if FELUCCA_UNLEASHED
static uint32_t g3_kind(void);                  /* (unleashed/ui_graph3d.c: 11-mode Q16 3D visualizer) */
#endif
static uint32_t graph_signature(void)
{
    const page_t *pg = cur_page();
    const track_t *t = TSEL;
    uint32_t h = 2166136261u, i;
    if (ui.home)
        return h ^ (ui.frame / 2u);                  /* scope: redraw every other frame */
#if FELUCCA_UNLEASHED
    if (g3_kind())                                   /* (3D: animate every other frame) */
        h ^= (ui.frame / 2u) * 2654435761u + (uint32_t)ui_ul_g3d * 131u;
    h ^= (uint32_t)graph_h() * 65537u + (uint32_t)ul_lay.graph_w * 131u + (uint32_t)ul_lay.view_mode * 257u;
    h ^= (uint32_t)ui.cursor * 40503u + (uint32_t)ui.bank * 997u;
#endif
    h ^= (uint32_t)pg->graph * 131u + TSEL->eng_req + song.sel * 7777u + ui.page * 1291u;
    if (strip_kind() == SK_TITLE)                    /* MENU > LARGE: the page's title (its engine, its number) */
        return h ^ 0x5A17u;
    if (pg->graph == GR_NONE || pg->graph == GR_ARP || pg->graph == GR_ARP2 || pg->graph == GR_ARP_TAP || pg->graph == GR_MORPH) h ^= ui.frame / 2u;
#if FELUCCA_UNLEASHED
    if (pg->fam == FAM_FX || pg->fam == FAM_ARP || pg->graph == GR_CEXT ||
        pg->graph == GR_LFO || pg->graph == GR_LFO2A || pg->graph == GR_LFO2B ||
        pg->graph == GR_SHAPER || pg->graph == GR_ADSR || pg->graph == GR_SK_ENV2 ||
        pg->graph == GR_CYC1 || pg->graph == GR_CYC2 || pg->graph == GR_TIDES ||
        pg->graph == GR_MSEG || pg->graph == GR_LFO_STEP)
        h ^= (ui.frame / 2u) * 2654435761u;
    {
        uint32_t ti = song.sel % NTRK;
        if (pg->graph == GR_ADSR)
            h ^= (uint32_t)t->m_env ^ ((uint32_t)t->v[t->m_vi % NVOICE].stage << 16);
        else if (pg->graph == GR_SK_ENV2)
            h ^= (uint32_t)sk_m_env2[ti];
        else if (pg->graph == GR_MSEG)
            h ^= (uint32_t)ul_mseg_rt[ti][t->m_vi % NVOICE].val_q15 ^ ((uint32_t)ul_mseg_rt[ti][t->m_vi % NVOICE].seg << 16);
        else if (pg->graph == GR_LFO_STEP)
            h ^= (uint32_t)ul_lv_rt[ti].step_pos ^ ((uint32_t)ul_lv_rt[ti].step_q15 << 8);
    }
    if (pg->graph == GR_CLOCK) h ^= ui.frame;
    if (pg->graph == GR_XYZ || pg->graph == GR_XYZ_MAP) {
        const ul_xyz_trk_t *xc = &ul_xyz_cfg[song.sel % NTRK];
        h ^= ((uint32_t)(uint8_t)xc->x_off << 24) ^ ((uint32_t)(uint8_t)xc->y_off << 16) ^
             ((uint32_t)xc->z << 8) ^ (uint32_t)xc->hold;
    }
#endif
    for (i = 0; i < P_COUNT; i++)
        h = (h ^ (uint32_t)t->p[i]) * 16777619u;
    h ^= (uint32_t)TSEL->preset * 7u + (uint32_t)song.g[G_SLOT] * 13u + TSEL->user * 257u + up_gen * 7919u + ui.uslot * 104729u +
#if FELUCCA_UNLEASHED
         ((uint32_t)trk_ext_lib[song.sel % NTRK] * 31337u) +
         ((uint32_t)(ul_phr_prev.active ? (ul_phr_prev.pat_idx + 1u) : 0u) * 19997u) +
#endif
         ui.ppick * 1299709u;
    if (pg->graph == GR_CHORD) {                     /* the last chord played */
        h = (h ^ (chord_last[song.sel].root + 131u * chord_last[song.sel].mask)) * 16777619u;
        for (i = 0; i < CHORD_MAX; i++)
            h = (h ^ chord_last[song.sel].note[i]) * 16777619u;
        h ^= (uint32_t)t->engine * 389u;             /* (MONO and kits follow the sounding engine) */
        h ^= (uint32_t)ui.cl_on * 65537u + (uint32_t)ui.cl_n * 257u;
        for (i = 0; i < ui.cl_n && i < 4u; i++)
            h = (h ^ ui.cl_note[i]) * 16777619u;
    }
    if (pg->graph == GR_SONG) {
        h ^= ui.song_row * 40503u + chain_config.count * 7919u + ui.song_trk * 3571u;
        h = fnv(h, chain_config.row, sizeof chain_config.row);
        h ^= chain.running ? (chain.row + 1u) * 104729u + chain.remaining * 1299709u : 0u;
        for (i = 0; i < 4u; i++) h ^= (uint32_t)graph_project_used(i) << (24u + i);
        h += graph_pname_sig;
        {                                            /* the timeline: its view (following, ui_graph.c song_follow), the playhead */
            song_lay_t L;
            song_layout(&L);
            h = (h ^ (uint32_t)song_follow(&L)) * 16777619u;
            h = (h ^ (uint32_t)(song_playx(&L) + 1)) * 16777619u;
            h ^= (ui_prefs & PREF_LARGE) ? 0x2545F491u : 0u;
        }
    }
    if (pg->graph == GR_MOD)
        h ^= (mod_ui_slot + 1u) * 40503u;
    if (pg->graph == GR_SLCR && t->p[P_SLCR])        /* the SLICER's step playing */
        h ^= (sl[song.sel].idx + 1u) * 2654435761u;
    if (pg->graph == GR_SLOTS) {                     /* (a checksum over each slot) */
        for (i = 0; i < PROJ_SLOTS; i++)
            h ^= (uint32_t)graph_project_used(i) << (20u + i);
        h += graph_pname_sig;
    }
#if FELUCCA_UNLEASHED
    if (pg->graph == GR_FILES)
        h ^= fs1_ui_sig();
#endif
    if (pg->graph == GR_EVENTS)                      /* AUTOMATION: the rows, the one selected, + ADD's place, PLAY,
                                                      * QUANTIZE */
        h = (h ^ ev_sig()) * 16777619u;
#if FELUCCA_SLICE
    if (pg->graph == GR_SLICES && slice_page_ok()) h ^= slice_sig();
#endif
    if (pg->scope == SC_ENGINE && (t->eng_req % NENGINES == 7u || t->eng_req % NENGINES == ENGI_FM6 ||
                                   (FELUCCA_FM4 && t->eng_req % NENGINES == ENGI_DIGITAL)))
        h ^= (ui.hot_t ? ui.hot_col + 1u : 0u) * 65537u;
    if ((pg->scope == SC_ENGINE || fop_page(pg->graph)) && t->eng_req % NENGINES == ENGI_FM6)   /* the patch (PAT's algorithm,
                                                     * levels, FB; the operator pages: the operator, the stage) */
        h ^= (fm6_pgen[(t - trk) % NTRK] + 1u) * 2246822519u + (fop_op + 1u) * 40503u + (fop_stg + 1u) * 7919u;
#if FELUCCA_UNLEASHED
    if (pg->graph == GR_QGDLY)
        h ^= (uint32_t)(uint16_t)song.g[G_MIDI] * 40503u;
    if (pg->fam == FAM_FX) {
        uint32_t ti = song.sel % NTRK;
        const ul_ins2_cfg_t *c2 = &ul_ext.ins2[ti];
        const ul_ins2_cfg_t *c3 = &ul_ins3[ti];
        uint8_t fl = 0u, fr = 0u;
        ul_fft_get_lr(&fl, &fr);
        h ^= (((uint32_t)c2->type << 24) ^ ((uint32_t)c2->mix << 16) ^
              ((uint32_t)c3->type << 8) ^ (uint32_t)c3->mix) * 40503u;
        h ^= (((uint32_t)ul_voc_cfg[ti].src << 28) ^ ((uint32_t)ul_voc_cfg[ti].mix << 20) ^
              ((uint32_t)(uint8_t)(ul_voc_cfg[ti].formant + 50) << 12) ^
              ((uint32_t)ul_voc_cfg[ti].release << 4) ^ (uint32_t)(uint16_t)ul_voc_telem[ti]) * 131u;
        h ^= (((uint32_t)(uint8_t)(ul_voc_cfg[ti].mod_gain + 50) << 24) ^
              ((uint32_t)ul_voc_cfg[ti].flags << 16) ^ ((uint32_t)ul_voc_file.loaded << 8) ^
              ((uint32_t)ul_voc_file.playing << 9) ^ ((uint32_t)ul_voc_file.loop << 10) ^
              ((uint32_t)(ul_voc_ext_active_frames > 0u) << 11) ^
              (ul_voc_file.pos >> 8)) * 7919u;
        h ^= (((uint32_t)afb_cfg.on << 24) ^ ((uint32_t)afb_cfg.time << 16) ^
              ((uint32_t)afb_cfg.amt << 8) ^ (uint32_t)afb_cfg.damp) * 16777619u;
        h ^= ((uint32_t)(uint16_t)song.g[G_DRLVL] << 24) ^ ((uint32_t)(uint16_t)song.g[G_DRREV] << 16) ^
             ((uint32_t)(uint16_t)song.g[G_RTYPE] << 8) ^ (uint32_t)(uint16_t)song.g[G_DMIX];
        h ^= ((uint32_t)(uint16_t)song.g[G_DTIME] << 20) ^ ((uint32_t)(uint16_t)song.g[G_DFDBK] << 12) ^
             ((uint32_t)(uint16_t)song.g[G_DCOLOR] << 4) ^ (uint32_t)(uint16_t)song.g[G_BPM];
        h ^= ((uint32_t)(uint16_t)song.g[G_CRATE] << 16) ^ ((uint32_t)(uint16_t)song.g[G_CDEPTH] << 8) ^
             ((uint32_t)(uint16_t)song.g[G_RSIZE] << 24) ^ (uint32_t)(uint16_t)song.g[G_RDAMP];
        h ^= ((uint32_t)ul_duck_gain * 7919u) ^ ((uint32_t)ul_mc.gr16 * 31u) ^
             ((uint32_t)ul_mlim.on << 20) ^ ((uint32_t)ul_mlim.s8 << 12) ^ (perf_act * 65537u) ^
             ((uint32_t)fl << 8) ^ (uint32_t)fr ^ (uint32_t)song.master_q12 ^
             ((uint32_t)ul_ext.dly_ev << 26) ^ ((uint32_t)ul_ext.duell_rsv[0] << 14) ^
             ((uint32_t)ul_ext.duck_src << 6) ^ ((uint32_t)ul_ext.duck_ch << 18) ^
             (uint32_t)ul_ext.duck_note ^ ((uint32_t)ul_ext.bbd_hiss << 29) ^
             ((uint32_t)ul_ext.rev_locut << 22);
    }
    if (pg->graph == GR_MIFX)
        h ^= (((uint32_t)(uint8_t)(mifx.pitch + 24) << 16) ^ ((uint32_t)mifx.dens << 8) ^
              (uint32_t)mifx.pos ^ ((uint32_t)mifx.freeze << 24)) * 40503u;
    if (pg->graph == GR_MORPH)
        h ^= ((uint32_t)ui.mph_b << 16) ^ ((uint32_t)ui.mph_pos << 8) ^ (uint32_t)(ui.mph_amt ? ui.mph_amt : 40u) ^
             ((uint32_t)ul_mut_sect << 20) ^ ((uint32_t)ul_ext.mph_wild << 24) ^
             ((uint32_t)ul_mut_undo_avail(song.sel) << 25) ^ (ul_mut_count * 7919u);
    if (pg->graph == GR_INS2 || pg->graph == GR_INS2M ||
        pg->graph == GR_INS3 || pg->graph == GR_INS3M) {
        const ul_ins2_cfg_t *c2 = (pg->graph == GR_INS3 || pg->graph == GR_INS3M)
            ? &ul_ins3[song.sel % NTRK] : &ul_ext.ins2[song.sel % NTRK];
        h ^= (((uint32_t)c2->type << 24) ^ ((uint32_t)c2->a << 16) ^
              ((uint32_t)c2->b << 8) ^ (uint32_t)c2->c ^ ((uint32_t)c2->mix * 31u)) * 40503u;
    }
    if (pg->graph == GR_AFTER)
        h ^= (((uint32_t)afb_cfg.on << 24) ^ ((uint32_t)afb_cfg.time << 16) ^
              ((uint32_t)afb_cfg.amt << 8) ^ (uint32_t)afb_cfg.damp) * 40503u;
    if (pg->graph == GR_LFO2A || pg->graph == GR_LFO2B) {
        const lfo2_cfg_t *c2 = &lfo2_cfg[song.sel % NTRK];
        h ^= (((uint32_t)c2->p[L2_WAVE] << 24) ^ ((uint32_t)c2->p[L2_PHASE] << 16) ^
              ((uint32_t)c2->p[L2_POL] << 8) ^ (uint32_t)c2->p[L2_RATE]) * 40503u;
    }
    if (pg->graph == GR_CEXT) {
        uint32_t ti = song.sel % NTRK;
        uint32_t si = cext_cfg[ti].src ? ((uint32_t)(cext_cfg[ti].src - 1u) % NTRK) : ti;
        h ^= (((uint32_t)cext_cfg[ti].src << 24) ^ ((uint32_t)cext_cfg[ti].ext << 16) ^
              ((uint32_t)(uint8_t)(cext_cfg[ti].oct + 2) << 8) ^ (uint32_t)cext_cfg[ti].mode ^
              ((uint32_t)cext_st[ti].nactive << 4) ^ ((uint32_t)cext_st[si].det_valid << 12) ^
              ((uint32_t)cext_st[si].det_root << 20) ^ ((uint32_t)cext_st[si].det_minor << 28)) * 40503u;
    }
    if (pg->graph == GR_CAP) {
        uint32_t ti = song.sel % NTRK;
        h ^= (((uint32_t)cap.state[ti] << 24) ^ ((uint32_t)cap.len_idx[ti] << 16) ^
              ((uint32_t)cap.quant[ti] << 8) ^ (uint32_t)cap.ln[ti]) * 40503u;
    }
    if (pg->graph == GR_INS2 || pg->graph == GR_INS2M ||
        pg->graph == GR_INS3 || pg->graph == GR_INS3M ||
        (pg->graph == GR_INS && pg->id[0] == P_IMIX))
        h ^= (uint32_t)(uint8_t)(crv_filt[song.sel % NTRK] + 64) * 7919u;
    if (pg->graph == GR_GEN || pg->graph == GR_GEN2 || pg->graph == GR_GEN3 || pg->graph == GR_GEN4) {
        h ^= steps_hash(t) ^ ((uint32_t)sgen.mode * 7919u) ^ ((uint32_t)sgen.g_x << 8) ^
             ((uint32_t)sgen.g_y << 16) ^ ((uint32_t)sgen.m_seed << 20) ^ ((uint32_t)sgen.t_seed << 12) ^
             ((uint32_t)sgen.h_seed << 4) ^ ((uint32_t)sgen.h_prog * 104723u) ^
             ((uint32_t)sgen.ca_rule << 2) ^ ((uint32_t)sgen.ca_seed << 10) ^
             ((uint32_t)sgen.em_pulses << 14) ^ ((uint32_t)sgen.em_seed << 22) ^
             ((uint32_t)sgen.cp_motion << 6) ^ ((uint32_t)sgen.cp_seed << 18) ^
             ((uint32_t)sgen_th.tn_root * 313u) ^ ((uint32_t)sgen_th.tn_rule << 5) ^ ((uint32_t)sgen_th.ls_gen << 9) ^
             ((uint32_t)sgen_th.tt_mode << 13) ^ ((uint32_t)sgen_ma.sv_expr << 17) ^ ((uint32_t)sgen_ma.ms_mode << 21) ^
             ((uint32_t)sgen_ma.vl_prog << 25) ^ ((uint32_t)sgen_sp.l2_rule << 3) ^ ((uint32_t)sgen_sp.pd_count << 7) ^
             ((uint32_t)sgen_sp.bd_attr_x << 11) ^ ((uint32_t)sgen_sp.bd_attr_y << 15) ^ ((uint32_t)sgen_ch.rg_chaos << 19) ^
             ((uint32_t)sgen_ch.gn_gen << 23) ^ ((uint32_t)sgen_ch.gn_lock_mask * 40503u) ^
             ((uint32_t)sgen_l2d_grid[0] | ((uint32_t)sgen_l2d_grid[7] << 16));
    }
    if (p5u_page(pg->graph) && t->eng_req % NENGINES == ENGI_P5) {
        const uint8_t *rp = p5s_patch_of(t)->raw;
        uint32_t pi = pg->graph - GR_P5OSC, k;
        h ^= (p5u_sec[pi] + 1u) * 40503u;
        for (k = 0; k < 56u; k++)
            h = (h ^ rp[k]) * 16777619u;
    }
    if (pg->graph == GR_PARTS || pg->graph == GR_PARTS2)
        h ^= ((uint32_t)(uint16_t)song.g[G_ENGGO] << 16) ^ ((uint32_t)(uint8_t)song.g[G_SYNC] << 8) ^
             ((uint32_t)(uint8_t)(song.g[G_INFO] + 64)) ^ ((uint32_t)parts_ui_part << 28) ^ (song.sel * 7919u) ^
             ((uint32_t)trk[0].eng_req | ((uint32_t)trk[1].eng_req << 8) | ((uint32_t)trk[2].eng_req << 16) | ((uint32_t)trk[3].eng_req << 24));
    if (duell_ui_page(pg->graph) || pg->id[0] == G_CRATE || pg->id[0] == G_RTYPE || pg->id[0] == G_DRLVL) {
        const ul_duell_trk_t *dt = &ul_ext.duell[song.sel % NTRK];
        const ul_fumi_trk_t *ft = &ul_ext.fumi[song.sel % NTRK];
        h ^= ((uint32_t)dt->sub_lvl << 24) ^ ((uint32_t)dt->f2_type << 16) ^ ((uint32_t)(uint8_t)dt->f2_cut_off << 8) ^
             ((uint32_t)dt->cyc_mode << 4) ^ ((uint32_t)ul_ext.bbd_on << 1) ^ ((uint32_t)ul_ext.warm_amt << 10) ^
             ((uint32_t)ul_ext.bass_mono << 18) ^ ((uint32_t)(uint8_t)ul_mac_v[song.sel % NTRK][0] << 2) ^
             ((uint32_t)ul_ext.fumi_temper << 20) ^ ((uint32_t)ul_ext.fumi_depth_raw << 12) ^
             ((uint32_t)ft->yoin << 3) ^ ((uint32_t)ft->hikiiro << 9) ^ ((uint32_t)ft->atooshi << 15) ^
             ((uint32_t)ft->oshide << 22) ^ ((uint32_t)ft->oro_len << 27) ^ ((uint32_t)fumi_ui_deg << 19);
    }
    if (pg->scope != SC_GLOBAL && part_off(song.sel))
        h ^= 0x5A5A5A5Au;
#endif
    if (pg->scope == SC_ENGINE && ENGINES[t->eng_req % NENGINES] == &ENG_SAMPLE) h ^= sample_wave.pos * 13u + sample_wave.key;
    if (pg->graph == GR_ROLL) {
        uint32_t eff_len = seq_eff_len(t);
        uint32_t show_ph = (song.playing || song.paused) ? 1u : 0u;
        uint32_t ph = show_ph ? (t->seq_idx % eff_len) : 0xFFFFu;
        uint32_t disp_b = (show_ph && !follow.hold) ? (ph / (eff_len > 16u ? 32u : 16u)) : ui.bank;
        h ^= steps_hash(t) + ph * 31u + (uint32_t)song.paused * 19997u + ui.cursor * 7919u + ui.lane * 104723u +
             disp_b * 613u + eff_len * 4099u + drum_mute[trk_index(t) % NPART] * 2654435761u;
        {                                            /* the parameter locks' marks (the roll, the grid) */
            uint32_t ti = trk_index(t), lh = 2166136261u, si, l = (uint32_t)clamp(t->p[P_SLEN], 1, NSTEP);
            for (si = 0; si < l; si++)
                if (motion_step_locked(ti, si))
                    lh = (lh ^ (si + 1u)) * 16777619u;
            h = (h ^ lh) * 16777619u;
        }
        if (detail_on())                             /* DETAIL: QUANTIZE (NUDGE's DIM), the lane named in the accent */
            h = (h ^ (0xD1u + (uint32_t)t->p[P_SQNT] * 31u + (ui.hot_t ? ui.hot_col + 1u : 0u) * 977u)) * 2654435761u;
        else if (!drum_track(t)) {                   /* the roll: its view and the keys held */
            pr_follow(t);
            h = (h ^ (proll.lo + 1u)) * 16777619u;
            h = (h ^ pr_held()) * 16777619u;
        }
    }
#if FELUCCA_UNLEASHED
    if (pg->graph == GR_BFIND || pg->graph == GR_BROWSE)
        h ^= ((uint32_t)br_sort_az << 28) ^ ((uint32_t)br_eng_only << 27) ^ ((uint32_t)(TSEL->eng_req % NENGINES) << 20) ^
             ((uint32_t)br_tax_cat << 23) ^ ((uint32_t)br_tax_sub << 17) ^ ((uint32_t)br_tax_tag << 11) ^
             ((uint32_t)br_find[0] << 21) ^ ((uint32_t)br_find[1] << 14) ^
             ((uint32_t)br_find[2] << 7) ^ (uint32_t)br_find[3] ^ ((uint32_t)list_mode() * 977u) ^
             (fs1_lib_count() * 131u);
    if (pg->fam == FAM_ARP)
        h ^= ((uint32_t)ul_arp_rt[song.sel % NTRK].hist_w << 24) ^ ((uint32_t)ul_arp_cfg[song.sel % NTRK].ratch_prob << 16) ^
             ((uint32_t)ul_arp_cfg[song.sel % NTRK].oct_prob << 8) ^ (uint32_t)ul_arp_cfg[song.sel % NTRK].mutate ^
             ((uint32_t)ul_arp_cfg[song.sel % NTRK].euclid_k << 20) ^
             ((uint32_t)ul_arp_cfg[song.sel % NTRK].pat_src << 12) ^
             ((uint32_t)ul_arp_cfg[song.sel % NTRK].root_mode << 1) ^
             ((uint32_t)ul_arp_cfg[song.sel % NTRK].seq_flags << 3) ^
             ((uint32_t)(uint8_t)(ul_arp_cfg[song.sel % NTRK].step_off + 16) << 7) ^
             ((uint32_t)ul_arp_cfg[song.sel % NTRK].entropy << 4) ^
             ((uint32_t)ul_arp_cfg[song.sel % NTRK].step_drift << 10) ^
             ((uint32_t)ul_arp_cfg[song.sel % NTRK].roam << 6) ^
             ((uint32_t)ul_arp_rt[song.sel % NTRK].snap_sel << 18) ^
             ((uint32_t)ul_arp_rt[song.sel % NTRK].arp_sub_pg << 28) ^
             ((uint32_t)ul_arp_cfg[song.sel % NTRK].cap_reps << 19) ^
             ((uint32_t)ul_arp_cfg[song.sel % NTRK].cap_mode << 27) ^
             ((uint32_t)ul_arp_rt[song.sel % NTRK].last_cap << 5) ^
             ((uint32_t)ul_arp_rt[song.sel % NTRK].undo_valid << 29) ^
             ((uint32_t)ul_arp_rt[song.sel % NTRK].tap_flash << 2) ^
             ((uint32_t)ul_arp_rt[song.sel % NTRK].seq_step << 15) ^
             ((uint32_t)t->mw << 14) ^ ((uint32_t)t->arp_idx << 11) ^ ((uint32_t)t->nheld << 22) ^
             ((uint32_t)ul_ext.fumi[song.sel % NTRK].pair_gap << 9) ^
             ((uint32_t)ul_ext.fumi[song.sel % NTRK].ta_lvl << 17) ^
             ((uint32_t)ul_ext.fumi[song.sel % NTRK].jitter << 25) ^
             (uint32_t)ul_arp_rt[song.sel % NTRK].tap_bpm;
    if (pg->graph == GR_TS_MIX)
        h ^= ts_run[song.sel % NTRK].live_seq ^ ((uint32_t)ts_cfg.trk[song.sel % NTRK].lyr_mode << 16) ^
             ((uint32_t)ts_cfg.trk[song.sel % NTRK].live_src << 20) ^ ((uint32_t)ts_cfg.trk[song.sel % NTRK].prt_mode << 24) ^
             ((uint32_t)ts_run[song.sel % NTRK].last_commit << 8);
    if (ts_ui_page(pg->graph))
        h ^= ts_ui_sig(pg->graph);
    if (pg->scope == SC_ENGINE && trk[song.sel % NTRK].eng_req % NENGINES == ENGI_VOXSING)
        h ^= ((uint32_t)ul_sing_rt[song.sel % NTRK].last_unit << 16) ^
             ((uint32_t)ul_sing_cfg[song.sel % NTRK].unit_cnt << 8) ^
             (uint32_t)ul_sing_cfg[song.sel % NTRK].txt_len ^
             ((uint32_t)ul_sing_cfg[song.sel % NTRK].lang << 24);
    if (pg->scope == SC_ENGINE && trk[song.sel % NTRK].eng_req % NENGINES == ENGI_HYPER8)
        h ^= ((uint32_t)trk[song.sel % NTRK].p[P_E1] << 16) ^
             ((uint32_t)trk[song.sel % NTRK].p[P_E4] << 8) ^
             ((uint32_t)ul_h8_cfg[song.sel % NTRK].active_custom << 24) ^
             h8_ui_sig(song.sel % NTRK);
    if (pg->scope == SC_ENGINE && trk[song.sel % NTRK].eng_req % NENGINES == ENGI_VECTOR) {
        uint32_t ti = song.sel % NTRK;
        const track_t *vt = &trk[ti];
        h ^= ((uint32_t)vt->p[P_E0] << 24) ^ ((uint32_t)vt->p[P_E1] << 20) ^
             ((uint32_t)vt->p[P_E2] << 16) ^ ((uint32_t)vt->p[P_E3] << 12) ^
             ((uint32_t)(uint8_t)vt->p[P_E4] << 8) ^ ((uint32_t)(uint8_t)vt->p[P_E5] << 4) ^
             ((uint32_t)vt->p[P_E6]) ^ ((uint32_t)(uint8_t)vec_trk_cfg[ti].live_x << 28) ^
             ((uint32_t)(uint8_t)vec_trk_cfg[ti].live_y << 21) ^ (ui.frame / 2u);
    }
    if (pg->scope == SC_ENGINE && trk[song.sel % NTRK].eng_req % NENGINES >= ENGI_PULSAR)
        h ^= ((uint32_t)trk[song.sel % NTRK].p[P_E0] << 20) ^
             ((uint32_t)trk[song.sel % NTRK].p[P_E1] << 14) ^
             ((uint32_t)trk[song.sel % NTRK].p[P_E2] << 8) ^
             (ui.frame / 2u);
    if (pg->graph == GR_VITALIS ||
        (pg->scope == SC_ENGINE && trk[song.sel % NTRK].eng_req % NENGINES == ENGI_VITALIS)) {
        const track_t *vt = &trk[song.sel % NTRK];
        h ^= ((uint32_t)vt->p[P_E0] << 24) ^ ((uint32_t)vt->p[P_E1] << 20) ^
             ((uint32_t)vt->p[P_E2] << 12) ^ ((uint32_t)vt->p[P_E3] << 8) ^
             ((uint32_t)vt->p[P_E4]) ^ ul_vitalis_ui_sig(song.sel % NTRK) ^
             ((uint32_t)ul_osc_view_mode[song.sel % NTRK] << 29) ^ (ui.frame / 2u);
    }
    if (pg->graph == GR_SK_NOTES || pg->graph == GR_SK_FEEL || pg->graph == GR_SK_TAKE)
        h ^= ((uint32_t)sk_ui_note_slot << 12) ^ ((uint32_t)sk_take_cnt << 16) ^
             ((uint32_t)sk_free_bpm << 20) ^ steps_hash(t);
    if (pg->graph == GR_MLANES || pg->graph == GR_SPICE) {
        uint32_t ti = song.sel % NTRK;
        h ^= ((uint32_t)ul_ui_ml_lane[ti] << 8) ^ ((uint32_t)ul_ui_ml_step[ti] << 12) ^
             ((uint32_t)ul_spice_cfg[ti].spice << 16) ^ ((uint32_t)ul_spice_cfg[ti].locked << 24) ^
             (uint32_t)ul_spice_cfg[ti].dice_seed;
    }
    if (pg->graph == GR_TS_GEN || pg->graph == GR_TS_GEN2 || pg->graph == GR_TS_SEVO ||
        pg->graph == GR_TS_TWK1 || pg->graph == GR_TS_TWK2 || pg->graph == GR_OPQ) {
        uint32_t ti = song.sel % NTRK;
        h ^= ((uint32_t)ts_cfg.trk[ti].mode << 8) ^ ((uint32_t)ts_run[ti].step_idx << 16) ^
             (uint32_t)ts_run[ti].reg ^ ((uint32_t)ts_cfg.trk[ti].se_amount << 24);
    }
    if (pg->graph == GR_SMAT || pg->graph == GR_SMGRID ||
        pg->graph == GR_KOMPLEX || pg->graph == GR_NLOCK ||
        pg->graph == GR_FFT_SPEC || pg->graph == GR_DIGI_FRM ||
        pg->graph == GR_TWIN1 || pg->graph == GR_TWIN2 || pg->graph == GR_AR_FM)
        h ^= (ui.frame / 2u);
    if (mi_pro_ui_page(pg->graph))
        h ^= mi_pro_ui_sig(song.sel % NTRK);
    if (pg->graph == GR_VAPRO_PRO) {
        uint32_t ti = song.sel % NTRK;
        const ul_vapro_cfg_t *vc = &ul_vapro_cfg[ti];
        h ^= ((uint32_t)vc->flt_model << 4) ^ ((uint32_t)vc->wdf_drive << 8) ^
             ((uint32_t)vc->wdf_bias << 16) ^ ((uint32_t)vc->drift << 24) ^
             ((uint32_t)vc->bass_comp << 1) ^ ((uint32_t)vc->slope << 12) ^
             ((uint32_t)vc->sub_pg << 28) ^
             ((uint32_t)vc->vco2_shape << 3) ^ ((uint32_t)vc->vco3_shape << 10) ^
             ((uint32_t)(uint8_t)vc->vco3_semi << 17) ^ ((uint32_t)vc->vco3_detune << 25) ^
             ((uint32_t)vc->vco3_level << 6) ^ ((uint32_t)vc->noise_level << 14) ^
             ((uint32_t)vc->xmod << 21) ^ ((uint32_t)vc->vco3_mode << 30);
    }
    if (pg->graph == GR_WAVE_PRO)
        h ^= ul_wave_pro_ui_sig(song.sel % NTRK);
    if (pg->graph == GR_WAYPNTS || pg->graph == GR_H8_TMPL) {
        uint32_t ti = song.sel % NTRK;
        h ^= ((uint32_t)ul_wpt_cfg[ti].eff_x << 4) ^ ((uint32_t)ul_wpt_cfg[ti].eff_y << 12) ^
             ((uint32_t)ul_wpt_cfg[ti].sel_corner << 20) ^ ((uint32_t)ul_wpt_cfg[ti].orbit_on << 24) ^
             ((uint32_t)ul_h8_tmpl_cfg[ti].tmpl << 26) ^ ((uint32_t)(uint8_t)ul_h8_tmpl_cfg[ti].pot[0] << 1) ^
             ((uint32_t)ul_h8_tmpl_ui_bank[ti] << 28) ^ h8_ui_sig(ti) ^
             (ui.frame / 2u);
    }
    if (pg->graph == GR_TAPE_MOT)
        h ^= ul_tape_ui_sig(song.sel % NTRK) ^ (song.playing ? (ui.frame / 2u) : 0u);
    if (ul_v547_ui_page(pg->graph))
        h ^= ul_v547_ui_sig(pg->graph);
#ifdef UNLEASHED_UL_FAUNA2_STATE_H
    if (pg->graph == GR_FAUNA_PRO) {
        uint32_t ti = song.sel % NTRK;
        h ^= fnv(0x811C9DC5u, &ul_fna2_cfg[ti], sizeof ul_fna2_cfg[ti]);
    }
#endif
#ifdef UNLEASHED_UL_V100_SERUM2_H
    if (pg->graph == GR_FILT || pg->graph == GR_TWIN1) {
        uint32_t ti = song.sel % NTRK;
        h ^= ((uint32_t)ul_draw_flt[ti].on << 28) ^
             ((uint32_t)ul_ext.duell[ti].f2_route << 24) ^
             ((uint32_t)ul_ext.duell[ti].f2_link << 20) ^
             fnv(0x811C9DC5u, ul_draw_flt[ti].gain_p50, sizeof ul_draw_flt[ti].gain_p50);
    }
    if (pg->graph == GR_LFO && t->p[P_LWAVE] >= 8) {
        uint32_t ti = song.sel % NTRK;
        h ^= ((uint32_t)ul_lfo_v100[ti][0].preset << 20) ^
             ((uint32_t)ul_lfo_v100[ti][0].rate << 12) ^
             fnv(0x811C9DC5u, ul_lfo_v100[ti][0].x, UL_PATH2D_NODES) ^
             fnv(0x811C9DC5u, ul_lfo_v100[ti][0].y, UL_PATH2D_NODES);
    }
    if (pg->graph == GR_PATS) {
#if FELUCCA_UNLEASHED
        h ^= (uint32_t)ul_phr_genre * 131u + (uint32_t)ul_phr_auto_prev * 257u +
             (uint32_t)ul_phr_prev.active * 521u + (uint32_t)ul_phr_prev.pat_idx * 977u +
             (uint32_t)pat_pick() * 31u +
             (ul_phr_prev.active ? (uint32_t)trk[ul_phr_prev.trk % NTRK].seq_idx * 61u : 0u);
#endif
    }
    if (pg->graph == GR_MIDI_LIB || pg->graph == GR_MIDI_MIX || pg->graph == GR_MIDI_SEQ) {
#if FELUCCA_UNLEASHED
        h ^= ul_mlib_ui_sig() ^ ((uint32_t)ui.frame / 4u);
#endif
    }
    if (pg->graph == GR_SONG || pg->graph == GR_TS_MIX) {
        h ^= fnv(0x811C9DC5u, &ul_scene_mat, sizeof ul_scene_mat);
    }
#endif
#endif
    return h;
}
/* 4-letter engine tags of the preset list (<= 4 chars so they never overlap LIST_NX=64) */
static const char *eng_abbr(const char *name)
{
    static const char *const A[][2] = {{"ANALOG", "ANLG"},
#if FELUCCA_FM4
                                       {"DIGITAL", "DGTL"},
#endif
                                       {"PHASE", "PHAS"}, {"LOFI", "LOFI"},
                                       {"SAMPLE", "SMPL"}, {"VOICE", "VOCL"}, {"TRIO", "TRIO"}, {"WHEEL", "WHEL"},
                                       {"GRAIN", "GRAN"}, {"PHYS", "PHYS"}, {"DRUM", "DRUM"},
                                       {"NOISE", "NOIS"}, {"FM6", "FM6"}, {"SLICE", "SLCE"},
                                       {"ADPCM", "ADPC"}
#if FELUCCA_UNLEASHED
                                       , {"STRINGS", "STRG"}, {"STRETCH", "STRC"}, {"TERRAIN", "TERR"},
                                       {"VECTOR", "VECT"}, {"PROPHET", "PRPH"}, {"P5 REV4", "P5R4"},
                                       {"PL:LIT", "PLIT"}, {"DRONE", "DRON"}, {"SUPER", "SUPR"},
                                       {"ADDTV", "ADDT"}, {"DRUM-X", "DRMX"}, {"PLAITS", "PLTS"},
                                       {"RINGS", "RNGS"}, {"BRAIDS", "BRDS"}, {"BEADS", "BEDS"},
                                       {"HADES", "HADS"}, {"ENSEMB", "ENSM"},
                                       {"RODEO", "RODO"}, {"HYBRID", "HYBR"}, {"P600", "P600"}, {"DWAVE", "DWAV"}, {"GRNSM", "GRNS"}, {"PHYS 2", "PHY2"}, {"VOX PRO", "VOXP"}, {"SURGE", "SURG"}, {"LYRIC-VOX", "LYRC"}, {"VOX SING", "LYRC"}, {"HYPER8", "HYP8"}, {"VA PRO", "VAPR"}, {"FRODHES", "FRDH"}, {"BS-MONO", "BSMN"}, {"GRIMM", "GRIM"}, {"VITALIS", "VITL"}, {"FAUNA", "FAUN"}, {"PULSAR", "PLSR"}, {"SCANNED", "SCAN"}, {"NEURAL", "NRL"}, {"MOSAIC", "MOSC"}, {"ATTRACTOR", "ATTR"}, {"SPECTRA", "SPCT"}, {"MODULAR-X", "MODX"}, {"PIANO-PM", "PIAN"}, {"ADDITIVE-64", "AD64"}, {"WASSERSTEIN", "WASS"}, {"PHISEM", "PHIS"}, {"ITER-MOD", "ITER"}, {"QUANTUM", "QNTU"}, {"PORT-HAM", "PHAM"}, {"MORPHO-RD", "MRPH"}
#endif
    };
    uint32_t i;
    for (i = 0; i < sizeof A / sizeof A[0]; i++)
        if (str_eq(name, A[i][0]))
            return A[i][1];
    return name;
}

/* a list row (17 px), in M as every list's (PRESETS, USER, PHRASES, PROJECT, AUTOMATION, MOD, the MENU): the selected
 * one a THEME bar with INK text; tag at x 14 (the widest, DRUM, to x 57), free text from x LIST_NX to x1 */
#define LIST_Y(k) (3 + 17 * (int32_t)(k))
#define LIST_TY CAP_IN(M, 16)                           /* a row's text: its capitals rows 2 .. 12 of the row */
#define LIST_NX 64
#define LIST_HD (cv_w >= 640u)
#define LIST_HD_H 26
#define LIST_HD_PITCH 28
#define LIST_HD_TY CAP_IN(M, LIST_HD_H)
#define LIST_HD_NX 104
static void list_row(int32_t y, int sel, const char *tag, uint16_t tc, const char *name, uint16_t nc, int32_t x1)
{
    uint16_t bg = sel ? T_THEME : T_SURF;
    if (LIST_HD) {
        if (sel)
            cv_rrect(12, y, (int32_t)cv_w - 24, LIST_HD_H, 5, T_THEME, T_SURF);
        cv_text_on(24, y + LIST_HD_TY, &AF_M, tag, sel ? T_INK : tc, bg);
        if (name[0])
            cv_free_text(LIST_HD_NX, y + LIST_HD_TY, &AF_M, name, sel ? T_INK : nc, bg, x1 - LIST_HD_NX);
        return;
    }
    if (sel)
        cv_rrect(6, y, 228, 16, 4, T_THEME, T_SURF);
    GFX_HOOK_ALIGN(0, y, 0, y + 16, AL_V, "list row text centred up/down");
    cv_text_on(14, y + LIST_TY, &AF_M, tag, sel ? T_INK : tc, bg);
    if (name[0])
        GFX_HOOK_ALIGN(0, y, 0, y + 16, AL_V, "list row text centred up/down");
    cv_free_text(LIST_NX, y + LIST_TY, &AF_M, name, sel ? T_INK : nc, bg, x1 - LIST_NX);
}
/* an empty list: a title and a hint, centred */
static void note_line(int32_t y, const char *s, uint16_t fg)   /* centred S; "[K2] ADD PATTERN": a key hint */
{
    uint32_t n;
    int32_t id = kc_tag(s, &n);
    int32_t w = (int32_t)cv_w;
    if (id < 0) {
        GFX_HOOK_ALIGN(0, 0, w, 0, AL_H, "panel note centred");
        cv_text_in(0, y, w, &AF_S, s, fg, T_SURF);
        return;
    }
    s += n;
    while (*s == ' ')
        s++;
    GFX_HOOK_ALIGN(0, 0, w, 0, AL_H | AL_N(2), "panel note hint centred");
    cv_text_on(cv_keycap(HALF_UP(w - kh_ink((uint32_t)id, s)), y + 1, (uint32_t)id, T_KEY, T_INK, T_SURF) + KH_GAP, y,
               &AF_S, s, fg, T_SURF);
}
static void panel_note(const char *a, const char *b, const char *c)
{
    int32_t w = (int32_t)cv_w;
    int32_t y0 = LIST_HD ? ((int32_t)cv_h / 2 - 56) : 30;
    GFX_HOOK_ALIGN(0, 0, w, 0, AL_H, "panel note centred");
    cv_text_in(0, y0, w, &AF_M, a, T_TEXT, T_SURF);
    if (b) note_line(y0 + (LIST_HD ? 42 : 30), b, T_MID);
    if (c) note_line(y0 + (LIST_HD ? 76 : 52), c, T_DIM);
}
/* the same title led by an icon (16 px, the accent's: the header message's, ui_draw.c draw_head) in the middle of
 * the panel: the title's capitals centred up and down in it, the icon's ink on them; across, the pair centred by
 * its ink */
#define PA_GAP 6                                        /* icon ink -> title ink (setup_title's) */
static void panel_alert(uint32_t id, const char *a)
{
    int32_t w = (int32_t)cv_w;
    int32_t bi[4], bt[4], x, y = CAP_IN(M, (int32_t)graph_h());
    icon_ink(16, id, bi);
    text_ink(&AF_M, a, bt);
    x = HALF_UP(w - (bi[2] - bi[0] + PA_GAP + bt[2] - bt[0])) - bi[0];
    GFX_HOOK_ALIGN(0, 0, w, 0, AL_H | AL_N(2), "panel alert centred");
    GFX_HOOK_ALIGN(0, y + AF_M_CAP_Y, 0, y + AF_M_CAP_Y + AF_M_CAP_H, AL_V | AL_PASS, "panel alert icon on its title's line");
    cv_icon_in(x, y + AF_M_CAP_Y, 0, AF_M_CAP_H, 16, id, T_ACCENT, T_SURF);
    GFX_HOOK_ALIGN(0, 0, 0, (int32_t)graph_h(), AL_V | AL_PASS, "panel alert title in the panel's middle");
    cv_text_on(x + bi[2] + PA_GAP - bt[0], y, &AF_M, a, T_TEXT, T_SURF);
}

/* preset browser: the global list (every engine), the current one selected; tag DIM, name TEXT,
 * favourites starred (the accent), the selected row's suggested pattern at its right */
static void graph_browse_rows(uint32_t cur, uint32_t total, int32_t y0, int32_t nrows)
{
    int32_t row, hd = LIST_HD ? 1 : 0, pitch = hd ? LIST_HD_PITCH : 17;
    int32_t rh = hd ? LIST_HD_H : 16, ty = hd ? LIST_HD_TY : LIST_TY;
    int32_t w = (int32_t)cv_w;
    for (row = 0; row < nrows; row++) {
        int32_t y = y0 + pitch * row;
        int32_t x_star = hd ? (w - 34) : 214;
        int32_t x_hint_r = hd ? (w - 46) : 206;
        int32_t x1 = hd ? (w - 42) : 212;
        char tag[6], nm[UL_PNAME_MAX], pt[4], pn[UL_PNAME_MAX];
        const char *badge = 0;
        uint32_t index = preset_visible_n(cur, total, (uint32_t)row, (uint32_t)nrows), e, k;
        int sel, fav;
        int32_t hint;
        uint16_t tc = T_DIM;
        if (index >= total) continue;
        sel = index == cur;
        hint = sel ? preset_pat_hint() : -1;
        e = preset_at(index, &k);
        fav = favorite_has(e, k);
        if (e == NENGINES) {
            up_slot_label(tag, k);
            up_name(k, nm);
#if FELUCCA_UNLEASHED
        } else if (e == NENGINES + 1u) {
            const ul_ulp1_rec_t *lr = fs1_lib_rec(k);
            const ul_lib_meta_t *lm = fs1_lib_meta(k);
            if (lr && lr->engine < NENGINES)
                str_cpy(tag, lr->engine == ENGI_SURGE ? "SX" : eng_abbr(ENGINES[lr->engine]->name), sizeof tag);
            else
                str_cpy(tag, "LIB", sizeof tag);
            br_entry_name_cap(e, k, nm, sizeof nm);
            if (hd && lm && lm->cat2 > 0u && lm->cat2 < CAT2_N)
                badge = CAT2_NAME[lm->cat2];
            tc = T_THEME;
#endif
        } else {
            str_cpy(tag, eng_abbr(ENGINES[e]->name), sizeof tag);
#if FELUCCA_UNLEASHED
            if (k == PRESET_INIT_SLOT)
                str_cpy(nm, "INIT", sizeof nm);
            else
#endif
                str_cpy(nm, ENGINES[e]->presets[k].name, sizeof nm);
        }
        if (hint >= 0) {
            pat_label((uint32_t)hint, pt, pn);
            x1 = x_hint_r - text_w(&AF_M, pt) - (hd ? 12 : 6);
        } else if (!fav) {
            x1 = hd ? (w - 22) : 228;
        }
        if (hd && badge) {
            int32_t bx_lim = (hint >= 0 ? x1 : x_hint_r) - text_w(&AF_S, badge) - 18;
            if (bx_lim < x1) x1 = bx_lim;
        }
        list_row(y, sel, tag, tc, nm, T_TEXT, x1);
        if (hd && badge) {
            int32_t bx_r = (hint >= 0) ? (x_hint_r - text_w(&AF_M, pt) - 14) : x_hint_r;
            cv_text_r(bx_r, y + CAP_IN(S, rh), &AF_S, badge, sel ? T_INK : T_ACCENT, sel ? T_THEME : T_SURF);
        }
        if (hint >= 0) {
            GFX_HOOK_ALIGN(0, y, 0, y + rh, AL_V, "list row text centred up/down");
            cv_text_r(x_hint_r, y + ty, &AF_M, pt, T_INK, T_THEME);
        }
        if (fav) {
            GFX_HOOK_ALIGN(0, y, 0, y + rh, AL_V, "list row star centred up/down");
            cv_icon_in(x_star, y, 0, rh, 12, ICON_X_STAR, sel ? T_INK : T_ACCENT, sel ? T_THEME : T_SURF);
        }
    }
}

static void graph_browse(void)
{
    uint32_t total, cur = preset_pos(&total);
    if (!total) {
        char b[24];
#if FELUCCA_UNLEASHED
        if (br_has_find()) {
            panel_note("NO MATCH", "[OCT+] CLEAR ON FIND", "[K4] ANOTHER LIST");
            return;
        }
#endif
        if (list_mode() == 1u) {
            panel_note("NO FAVORITES", "LIST ALL TO ADD SOUNDS", 0);
            return;
        }
        str_cpy(b, "NO ", sizeof b);
        str_cpy(b + 3, list_name(list_mode()), sizeof b - 3);
        str_cpy(b + str_len(b), " SOUNDS", sizeof b - str_len(b));
        panel_note(b, "[K4] ANOTHER LIST", "TAG YOURS WHEN SAVING");
        return;
    }
    if (LIST_HD) {
        char hdr[48], pos[24];
        int32_t nrows = clamp(((int32_t)graph_h() - 50) / LIST_HD_PITCH, 6, 13);
        str_cpy(hdr, "PRESET BROWSER  [", sizeof hdr);
        str_cpy(hdr + str_len(hdr), list_name(list_mode()), sizeof hdr - str_len(hdr));
        str_cpy(hdr + str_len(hdr), "]", sizeof hdr - str_len(hdr));
        cv_text_on(18, 10, &AF_M, hdr, T_THEME, T_SURF);
        /* v5.28: 1-tap [ENG | ALL] scope pill */
        cv_rrect(360, 8, 92, 26, 4, br_eng_only ? T_ACCENT : T_RAISE, T_SURF);
        cv_text_in(360, 8 + CAP_IN(S, 26), 92, &AF_S, br_eng_only ? "SCOPE: ENG" : "SCOPE: ALL",
                   br_eng_only ? T_INK : T_TEXT, br_eng_only ? T_ACCENT : T_RAISE);
#ifdef PRESET_TAXONOMY_LUT_H
        {
            char tbuf[24];
            snprintf(tbuf, sizeof tbuf, "CAT:%s", br_tax_cat ? UL_TAX_CAT_NAMES[(br_tax_cat - 1u) % UL_TAX_CAT_N] : "ALL");
            cv_rrect(458, 8, 96, 26, 4, br_tax_cat ? T_THEME : T_RAISE, T_SURF);
            cv_text_in(458, 8 + CAP_IN(S, 26), 96, &AF_S, tbuf, br_tax_cat ? T_INK : T_TEXT, br_tax_cat ? T_THEME : T_RAISE);
            snprintf(tbuf, sizeof tbuf, "SUB:%s", br_tax_sub ? UL_TAX_SUB_NAMES[(br_tax_sub - 1u) % UL_TAX_SUB_N] : "ALL");
            cv_rrect(558, 8, 96, 26, 4, br_tax_sub ? T_THEME : T_RAISE, T_SURF);
            cv_text_in(558, 8 + CAP_IN(S, 26), 96, &AF_S, tbuf, br_tax_sub ? T_INK : T_TEXT, br_tax_sub ? T_THEME : T_RAISE);
            snprintf(tbuf, sizeof tbuf, "TAG:%s", br_tax_tag ? UL_TAX_TAG_NAMES[(br_tax_tag - 1u) % UL_TAX_TAG_N] : "ALL");
            cv_rrect(658, 8, 72, 26, 4, br_tax_tag ? T_ACCENT : T_RAISE, T_SURF);
            cv_text_in(658, 8 + CAP_IN(S, 26), 72, &AF_S, tbuf, br_tax_tag ? T_INK : T_TEXT, br_tax_tag ? T_ACCENT : T_RAISE);
        }
#endif
        fmt_int(pos, (int32_t)(cur + 1u));
        str_cpy(pos + str_len(pos), " / ", sizeof pos - str_len(pos));
        fmt_int(pos + str_len(pos), (int32_t)total);
        cv_text_r((int32_t)cv_w - 18, 12, &AF_S, pos, T_MID, T_SURF);
        cv_rect(16, 38, (int32_t)cv_w - 32, 1, T_RAISE);
        graph_browse_rows(cur, total, 44, nrows);
        return;
    }
    {
        int32_t nrows = clamp(((int32_t)graph_h() - 6) / 17, 7, 18);
        graph_browse_rows(cur, total, 3, nrows);
    }
}

#if FELUCCA_UNLEASHED
static void graph_bfind(void)
{
    uint32_t total, cur = preset_pos(&total), i;
    char cnt[16];
    if (LIST_HD) {
        int32_t nrows = clamp(((int32_t)graph_h() - 56) / LIST_HD_PITCH, 6, 12);
        for (i = 0; i < 4u; i++) {
            int32_t bx = 18 + (int32_t)i * 48;
            uint8_t idx = br_find[i] % (uint8_t)BR_ALPHA_N;
            char ch[2] = {idx ? BR_ALPHA[idx] : '_', 0};
            cv_rrect(bx, 8, 40, 28, 4, idx ? T_THEME : T_RAISE, T_SURF);
            cv_text_in(bx, 8 + CAP_IN(M, 28), 40, &AF_M, ch, idx ? T_INK : T_DIM, idx ? T_THEME : T_RAISE);
        }
        cv_rrect(218, 8, 96, 28, 4, br_sort_az ? T_ACCENT : T_RAISE, T_SURF);
        cv_text_in(218, 8 + CAP_IN(S, 28), 96, &AF_S, br_sort_az ? "SORT: A-Z" : "SORT: ORIG",
                   br_sort_az ? T_INK : T_TEXT, br_sort_az ? T_ACCENT : T_RAISE);
        cv_rrect(322, 8, 88, 28, 4, br_eng_only ? T_ACCENT : T_RAISE, T_SURF);
        cv_text_in(322, 8 + CAP_IN(S, 28), 88, &AF_S, br_eng_only ? "ENG ONLY" : "ALL ENG",
                   br_eng_only ? T_INK : T_TEXT, br_eng_only ? T_ACCENT : T_RAISE);
        fmt_int(cnt, (int32_t)total);
        str_cpy(cnt + str_len(cnt), " HITS", sizeof cnt - str_len(cnt));
        cv_text_r((int32_t)cv_w - 18, 13, &AF_S, cnt, T_MID, T_SURF);
        cv_rect(16, 42, (int32_t)cv_w - 32, 1, T_RAISE);
        if (!total) {
            panel_note("NO MATCH", "[OCT-] CLEAR FIND", "TURN K1-K4 TO FILTER");
            return;
        }
        graph_browse_rows(cur, total, 48, nrows);
        return;
    }
    {
        int32_t nrows = clamp(((int32_t)graph_h() - 25) / 17, 5, 16);
        for (i = 0; i < 4u; i++) {
            int32_t bx = 10 + (int32_t)i * 25;
            uint8_t idx = br_find[i] % (uint8_t)BR_ALPHA_N;
            char ch[2] = {idx ? BR_ALPHA[idx] : '_', 0};
            cv_rrect(bx, 2, 22, 17, 3, idx ? T_THEME : T_RAISE, T_SURF);
            cv_text_in(bx, 4, 22, &AF_M, ch, idx ? T_INK : T_DIM, idx ? T_THEME : T_RAISE);
        }
        cv_rrect(116, 2, 46, 17, 3, br_sort_az ? T_ACCENT : T_RAISE, T_SURF);
        cv_text_in(116, 5, 46, &AF_S, br_sort_az ? "A-Z" : "ORIG", br_sort_az ? T_INK : T_TEXT, br_sort_az ? T_ACCENT : T_RAISE);
        cv_rrect(164, 2, 32, 17, 3, br_eng_only ? T_ACCENT : T_RAISE, T_SURF);
        cv_text_in(164, 5, 32, &AF_S, br_eng_only ? "ENG" : "ALL", br_eng_only ? T_INK : T_TEXT, br_eng_only ? T_ACCENT : T_RAISE);
        fmt_int(cnt, (int32_t)total);
        str_cpy(cnt + str_len(cnt), " HITS", sizeof cnt - str_len(cnt));
        cv_text_r(230, 5, &AF_S, cnt, T_MID, T_SURF);
        if (!total) {
            panel_note("NO MATCH", "[OCT-] CLEAR FIND", "TURN K1-K4 TO FILTER");
            return;
        }
        graph_browse_rows(cur, total, 23, nrows);
    }
}
#endif
/* the EDIT layer (ui_layer.c): the sound loaded, as the browser's selected row: "03" (its place in KNOB 2's list,
 * the engine's sounds) or "U07", the name, the star of a favourite */
static void engine_sound_row(int32_t y)
{
    const engine_t *e = ENGINES[TSEL->eng_req % NENGINES];
    uint32_t total, cur = eng_list_pos(&total), u = user_of(TSEL);
    char tag[6], nm[UL_PNAME_MAX];
    int fav = preset_favorite();
    if (u < UP_SLOTS) {
        up_slot_label(tag, u);
        up_name(u, nm);
#if FELUCCA_UNLEASHED
    } else if (ext_lib_of(TSEL) < fs1_lib_count()) {
        str_cpy(tag, (TSEL->eng_req % NENGINES) == ENGI_SURGE ? "SX" : "LB", sizeof tag);
        br_entry_name_cap(NENGINES + 1u, ext_lib_of(TSEL), nm, sizeof nm);
#endif
    } else {
        tag[0] = (char)('0' + (cur + 1u) / 10u % 10u);
        tag[1] = (char)('0' + (cur + 1u) % 10u);
        tag[2] = 0;
#if FELUCCA_UNLEASHED
        if (trk_init_flag[song.sel % NTRK])
            str_cpy(nm, "INIT", sizeof nm);
        else
#endif
            str_cpy(nm, e->npresets ? e->presets[TSEL->preset % e->npresets].name : "", sizeof nm);
    }
    list_row(y, 1, tag, T_DIM, nm, T_TEXT, fav ? 212 : 232);
    if (fav) {
        GFX_HOOK_ALIGN(0, y, 0, y + 16, AL_V, "list row star centred up/down");
        cv_icon_in(214, y, 0, 16, 12, ICON_X_STAR, T_INK, T_THEME);
    }
    (void)total;
}
/* user preset slots around the selected one: "U07  NAME" / EMPTY */
static void graph_user(void)
{
    int32_t hd = LIST_HD ? 1 : 0;
    int32_t nrows = hd ? clamp(((int32_t)graph_h() - 50) / LIST_HD_PITCH, 6, 13)
                       : clamp(((int32_t)graph_h() - 6) / 17, 7, 18);
    int32_t half = nrows / 2;
    int32_t max_first = (int32_t)UP_SLOTS > nrows ? (int32_t)UP_SLOTS - nrows : 0;
    int32_t row, first = clamp((int32_t)ui.uslot - half, 0, max_first);
    if (hd) {
        char hdr[24];
        up_slot_label(hdr, ui.uslot);
        cv_text_on(18, 10, &AF_M, "USER PRESET SLOTS", T_THEME, T_SURF);
        cv_text_r((int32_t)cv_w - 18, 12, &AF_S, hdr, T_ACCENT, T_SURF);
        cv_rect(16, 38, (int32_t)cv_w - 32, 1, T_RAISE);
    }
    for (row = 0; row < nrows && (uint32_t)(first + row) < UP_SLOTS; row++) {
        uint32_t k = (uint32_t)(first + row);
        char tag[4], nm[UL_PNAME_MAX];
        int used = up_used(k);
        int32_t y = hd ? (44 + row * LIST_HD_PITCH) : LIST_Y(row);
        int32_t x1 = hd ? ((int32_t)cv_w - 24) : 232;
        up_slot_label(tag, k);
        if (used)
            up_name(k, nm);
        else
            str_cpy(nm, "--", sizeof nm);
        list_row(y, k == ui.uslot, tag, T_MID, nm, used ? T_TEXT : T_DIM, x1);
    }
}
/* SAVE/SEQ > PHRASES: filterable pattern list + live preview badge (v5.41 native Core UI) */
static const char *const UL_PG_SHORT[10] = { "ALL", "ELC", "HIP", "FNK", "RCK", "JAZ", "LAT", "WRL", "CLS", "USR" };
static void graph_pats(void)
{
#if FELUCCA_UNLEASHED
    uint32_t n = pat_filt_count(), cur = pat_pick();
    int32_t hd = (ul_is_hd() || LIST_HD) ? 1 : 0;
    int32_t y0 = hd ? 82 : 3;
    int32_t pitch = hd ? 26 : 17;
    int32_t nrows = hd ? clamp(((int32_t)graph_h() - 88) / pitch, 5, 12)
                       : clamp(((int32_t)graph_h() - 6) / 17, 7, 18);
    int32_t half = nrows / 2;
    int32_t row, first = clamp((int32_t)cur - half, 0, (int32_t)n > nrows ? (int32_t)n - nrows : 0);
    if (hd) {
        char pos[24];
        int32_t gw = (int32_t)cv_w;
        int32_t cw = (gw - 24 - 12) / 5;
        int32_t gi;
        cv_text_on(12, 8, &AF_M, "PATTERN PHRASES", T_THEME, T_SURF);
        if (n > 0u) {
            fmt_int(pos, (int32_t)(cur + 1u));
            str_cpy(pos + str_len(pos), " / ", sizeof pos - str_len(pos));
            fmt_int(pos + str_len(pos), (int32_t)n);
        } else {
            str_cpy(pos, "0 / 0", sizeof pos);
        }
        cv_text_r(gw - 12, 10, &AF_S, pos, T_MID, T_SURF);
        for (gi = 0; gi < 10; gi++) {
            int32_t cx = 12 + (gi % 5) * (cw + 3);
            int32_t cy = (gi < 5) ? 33 : 54;
            int sel = ((uint32_t)gi == ul_phr_genre);
            uint16_t bg = sel ? T_THEME : T_RAISE;
            uint16_t fg = sel ? T_INK : T_TEXT;
            cv_rrect(cx, cy, cw, 18, 3, bg, T_SURF);
            cv_text_in(cx, cy + CAP_IN(S, 18), cw, &AF_S, UL_PG_SHORT[gi], fg, bg);
        }
        cv_rect(12, 76, gw - 24, 1, T_RAISE);
    }
    if (n == 0u) {
        cv_text_on(18, y0 + 16, &AF_S, "NO PHRASES IN THIS GENRE", T_DIM, T_SURF);
        return;
    }
    for (row = 0; row < nrows && (uint32_t)(first + row) < n; row++) {
        uint32_t fp = (uint32_t)(first + row);
        uint32_t gk = pat_filt_idx(fp);
        char tag[4], nm[UL_PNAME_MAX], disp[UL_PNAME_MAX + 3];
        int32_t y = hd ? (y0 + row * pitch) : LIST_Y(row);
        int32_t x1 = hd ? ((int32_t)cv_w - 14) : 232;
        int is_prev = ul_phr_prev.active && ul_phr_prev.pat_idx == (uint16_t)gk;
        pat_label(gk, tag, nm);
        if (is_prev) {
            str_cpy(disp, "> ", sizeof disp);
            str_cpy(disp + 2, nm, sizeof disp - 2);
        } else {
            str_cpy(disp, nm, sizeof disp);
        }
        list_row(y, fp == cur, tag, is_prev ? T_WARN : T_MID, disp, is_prev ? T_ACCENT : T_TEXT, x1);
    }
#else
    uint32_t n = pat_count(), cur = pat_pick();
    int32_t hd = LIST_HD ? 1 : 0;
    int32_t nrows = hd ? clamp(((int32_t)graph_h() - 50) / LIST_HD_PITCH, 6, 13)
                       : clamp(((int32_t)graph_h() - 6) / 17, 7, 18);
    int32_t half = nrows / 2;
    int32_t row, first = clamp((int32_t)cur - half, 0, (int32_t)n > nrows ? (int32_t)n - nrows : 0);
    if (hd) {
        char pos[24];
        cv_text_on(18, 10, &AF_M, "PATTERN PHRASES", T_THEME, T_SURF);
        fmt_int(pos, (int32_t)(cur + 1u));
        str_cpy(pos + str_len(pos), " / ", sizeof pos - str_len(pos));
        fmt_int(pos + str_len(pos), (int32_t)n);
        cv_text_r((int32_t)cv_w - 18, 12, &AF_S, pos, T_MID, T_SURF);
        cv_rect(16, 38, (int32_t)cv_w - 32, 1, T_RAISE);
    }
    for (row = 0; row < nrows && (uint32_t)(first + row) < n; row++) {
        uint32_t k = (uint32_t)(first + row);
        char tag[4], nm[UL_PNAME_MAX];
        int32_t y = hd ? (44 + row * LIST_HD_PITCH) : LIST_Y(row);
        int32_t x1 = hd ? ((int32_t)cv_w - 24) : 232;
        pat_label(k, tag, nm);
        list_row(y, k == cur, tag, T_MID, nm, T_TEXT, x1);
    }
#endif
}
/* the AUTOMATION rows' columns (M): the kind at 14 (LOCK AUTO STEP PLAY, to x 54), the step / PLAY's ON at EV_SX, the
 * name / QUANTIZE's ON at EV_NX (QUANTIZE ends at x 86), the value right at 226 */
#define EV_SX 60
#define EV_NX 92
/* a row's value (M) and its unit (S, on the value's baseline, as a card's) ending at rx; the value's left x */
static int32_t ev_value_r(int32_t y, int32_t ty, int32_t rx, const char *v, const char *unit, uint16_t fg, uint16_t bg)
{
    int32_t x = rx;
    if (unit && unit[0]) {
        GFX_HOOK_ALIGN(0, 0, 0, y + ty + AF_M.asc, AL_B, "list row unit on its value's baseline");
        x = cv_text_r(x, y + ty + AF_M.asc - AF_S.asc, &AF_S, unit, fg, bg) - 2;
    }
    return cv_text_r(x, y + ty, &AF_M, v, fg, bg);
}
/* SEQ > AUTOMATION (ui_events.c): the track's rows around the one selected */
static void graph_events(void)
{
    const track_t *t = TSEL;
    uint16_t *rw = ev_rw_buf;
    uint32_t n = ev_list(rw), cur = ev_row(n), k;
    int32_t hd = LIST_HD ? 1 : 0;
    int32_t nrows = hd ? clamp(((int32_t)graph_h() - 52) / LIST_HD_PITCH, 6, 13)
                       : clamp(((int32_t)graph_h() - 6) / 17, 7, 18);
    int32_t half = nrows / 2;
    int32_t row, first = clamp((int32_t)cur - half, 0, (int32_t)n > nrows ? (int32_t)n - nrows : 0);
    int32_t px_x = hd ? 12 : 6, px_w = hd ? 494 : 228, rh = hd ? LIST_HD_H : 16, ty = hd ? LIST_HD_TY : LIST_TY;
    int32_t c_kind = hd ? 22 : 14, c_step = hd ? 114 : EV_SX, c_name = hd ? 168 : EV_NX, c_val_r = hd ? 494 : 226;
    if (hd) {
        char hb[40];
        cv_text_on(18, 10, &AF_M, "SEQ AUTOMATION & STEP LOCKS", T_THEME, T_SURF);
        str_cpy(hb, "EVENTS ", sizeof hb);
        fmt_int(hb + str_len(hb), (int32_t)(motion_count(t) - motion_lock_count(t)));
        str_cpy(hb + str_len(hb), "  |  LOCKS ", sizeof hb - str_len(hb));
        fmt_int(hb + str_len(hb), (int32_t)motion_lock_count(t));
        cv_text_r((int32_t)cv_w - 18, 12, &AF_S, hb, T_MID, T_SURF);
        cv_rect(16, 38, (int32_t)cv_w - 32, 1, T_RAISE);
    }
    for (row = 0; row < nrows && (uint32_t)(first + row) < n; row++) {
        int32_t y = hd ? (44 + row * LIST_HD_PITCH) : LIST_Y(row);
        int sel;
        uint16_t bg, c;
        k = (uint32_t)(first + row);
        c = rw[k];
        sel = k == cur;
        bg = sel ? T_THEME : T_SURF;
        if (sel)
            cv_rrect(px_x, y, px_w, rh, hd ? 5 : 4, T_THEME, T_SURF);
        if (EVC_K(c) == EVK_ADD) {
            ev_fix();
            GFX_HOOK_ALIGN(0, y, 0, y + rh, AL_V, "list row text centred up/down");
            cv_text_on(c_kind, y + ty, &AF_M, ui.ev_id == EV_CHANCE ? "+ ADD CHANCE" : ui.ev_id == EV_RATCH ?
                       "+ ADD RATCH" : ui.ev_id == EV_NUDGE ? "+ ADD NUDGE" : ui.ev_id == EV_VEL ?
                       (ui.ev_vel ? "+ HIDE VEL" : "+ SHOW VEL") : "+ ADD LOCK", sel ? T_INK : T_DIM, bg);
            break;
        }
        if (EVC_K(c) == EVK_TOP) {                     /* PLAY ON / OFF, the counts: "EVENT 3  LOCK 2" */
            char b[24];
            str_cpy(b, "EVENT ", sizeof b);
            fmt_int(b + str_len(b), (int32_t)(motion_count(t) - motion_lock_count(t)));
            str_cpy(b + str_len(b), "  LOCK ", sizeof b - str_len(b));
            fmt_int(b + str_len(b), (int32_t)motion_lock_count(t));
            GFX_HOOK_ALIGN(0, y, 0, y + rh, AL_V, "list row text centred up/down");
            cv_text_on(c_kind, y + ty, &AF_M, "PLAY", sel ? T_INK : T_MID, bg);
            GFX_HOOK_ALIGN(0, y, 0, y + rh, AL_V, "list row text centred up/down");
            cv_text_on(c_step, y + ty, &AF_M, motion_enabled(t) ? "ON" : "OFF",
                       sel ? T_INK : motion_enabled(t) ? T_TEXT : T_DIM, bg);
            GFX_HOOK_ALIGN(0, y, 0, y + rh, AL_V, "list row text centred up/down");
            cv_text_r(c_val_r, y + ty, &AF_M, b, sel ? T_INK : T_MID, bg);
            continue;
        }
        if (EVC_K(c) == EVK_QNT) {                     /* QUANTIZE ON / OFF (1.2), the steps nudged: "NUDGED 3" */
            char b[UL_PNAME_MAX];
            str_cpy(b, "NUDGED ", sizeof b);
            fmt_int(b + str_len(b), (int32_t)ev_nudged(t));
            GFX_HOOK_ALIGN(0, y, 0, y + rh, AL_V, "list row text centred up/down");
            cv_text_on(c_kind, y + ty, &AF_M, "QUANTIZE", sel ? T_INK : T_MID, bg);
            GFX_HOOK_ALIGN(0, y, 0, y + rh, AL_V, "list row text centred up/down");
            cv_text_on(hd ? 152 : EV_NX, y + ty, &AF_M, t->p[P_SQNT] ? "ON" : "OFF", sel ? T_INK : T_TEXT, bg);
            GFX_HOOK_ALIGN(0, y, 0, y + rh, AL_V, "list row text centred up/down");
            cv_text_r(c_val_r, y + ty, &AF_M, b, sel ? T_INK : T_MID, bg);
            continue;
        }
        if (EVC_K(c) != EVK_REC) {                     /* a step's CHANCE / RATCH / NUDGE: "STEP 05 CHANCE  50%" */
            uint32_t s = EVC_A(c), kd = EVC_K(c);
            int32_t v = ev_sval(&t->step[s], kd);
            uint16_t vc = (kd == EVK_NUDGE && !ev_nudge_plays(t, &t->step[s])) ||   /* (QUANTIZE ON ..) */
                          (kd == EVK_VEL && !ev_vel_plays(&t->step[s])) ? T_DIM : T_TEXT;
            char b[8];
            if (s + 1u < 10u) {
                b[0] = '0'; b[1] = (char)('1' + s); b[2] = 0;
            } else {
                fmt_int(b, (int32_t)(s + 1u));
            }
            GFX_HOOK_ALIGN(0, y, 0, y + rh, AL_V, "list row text centred up/down");
            cv_text_on(c_kind, y + ty, &AF_M, "STEP", sel ? T_INK : T_MID, bg);
            GFX_HOOK_ALIGN(0, y, 0, y + rh, AL_V, "list row text centred up/down");
            cv_text_on(c_step, y + ty, &AF_M, b, sel ? T_INK : T_MID, bg);
            GFX_HOOK_ALIGN(0, y, 0, y + rh, AL_V, "list row text centred up/down");
            cv_text_on(c_name, y + ty, &AF_M, kd == EVK_CHANCE ? (v > 100 ? "COND" : "CHANCE") : kd == EVK_RATCH ? "RATCH" :
                       kd == EVK_VEL ? "VEL" : "NUDGE", sel ? T_INK : vc, bg);
            if (kd == EVK_CHANCE) {                  /* (1.5.5: "STEP 05 COND  1:4") */
                ev_value_r(y, ty, c_val_r, b, ev_chance_fmt(b, v), sel ? T_INK : vc, bg);
                continue;
            } else if (kd == EVK_VEL) {
                fmt_int(b, v);
            } else if (kd == EVK_RATCH) {
                b[0] = 'x';
                b[1] = (char)('0' + v);
                b[2] = 0;
            } else {                                 /* "+3" "/16" */
                ev_nudge_fmt(b, v);
            }
            ev_value_r(y, ty, c_val_r, b, kd == EVK_CHANCE ? "%" : kd == EVK_NUDGE ? "/16" : "", sel ? T_INK : vc, bg);
            continue;
        }
        {
            const motion_event_t *e = &motion.event[EVC_A(c)];
            uint32_t id = MOTION_ID(e), lock = (e->param & MOTION_LOCK) != 0u, st = MOTION_STEP(e);
            char b[16], nm[12];
            const char *unit;
            const param_desc_t *d = track_desc(t, id);
            int32_t x;
            if (st + 1u < 10u) {
                b[0] = '0'; b[1] = (char)('1' + st); b[2] = 0;
            } else {
                fmt_int(b, (int32_t)(st + 1u));
            }
            GFX_HOOK_ALIGN(0, y, 0, y + rh, AL_V, "list row text centred up/down");
            cv_text_on(c_kind, y + ty, &AF_M, lock ? "LOCK" : "AUTO", sel ? T_INK : lock ? T_ACCENT : T_MID, bg);
            GFX_HOOK_ALIGN(0, y, 0, y + rh, AL_V, "list row text centred up/down");
            cv_text_on(c_step, y + ty, &AF_M, b, sel ? T_INK : T_MID, bg);
            param_format(d, e->value, b, &unit);
            ev_name(t, id, nm);
            x = ev_value_r(y, ty, c_val_r, b, unit, sel ? T_INK : T_TEXT, bg);
            GFX_HOOK_ALIGN(0, y, 0, y + rh, AL_V, "list row text centred up/down");
            cv_free_text(c_name, y + ty, &AF_M, nm, sel ? T_INK : T_TEXT, bg, x - 8 - c_name);
        }
    }
    if (hd) {
        int32_t rx = 518, rw2 = (int32_t)cv_w - rx - 14, rh2 = (int32_t)graph_h() - 56;
        int32_t bx0 = rx + 14, by = 112, bh = 136, s;
        const step_t *steps = seq_steps(t);
        char sb[24];
        cv_rrect(rx, 44, rw2, rh2, 6, T_BG, T_SURF);
        cv_text_on(rx + 14, 56, &AF_S, "16-STEP VEL & LOCK MAP", T_ACCENT, T_BG);
        cv_rect(rx + 14, 80, rw2 - 28, 1, T_RAISE);
        for (s = 0; s < 16; s++) {
            int32_t x = bx0 + s * 15;
            int has = (steps[s].time == ST_NOTE && (steps[s].n || steps[s].hit));
            int32_t v = clamp((int32_t)steps[s].vel, 0, 127);
            int32_t bar_h = has ? clamp(v * bh / 127, 10, bh) : 4;
            uint16_t bc = has ? ((steps[s].flags & SF_ACCENT) ? T_ACCENT : T_THEME) : T_RAISE;
            cv_rrect(x, by, 11, bh, 3, T_SURF, T_BG);
            cv_rrect(x, by + bh - bar_h, 11, bar_h, 3, bc, T_SURF);
        }
        cv_rect(rx + 14, by + bh + 18, rw2 - 28, 1, T_RAISE);
        cv_text_on(rx + 14, by + bh + 30, &AF_S, "MOTION PLAY", T_MID, T_BG);
        cv_text_r(rx + rw2 - 14, by + bh + 30, &AF_S, motion_enabled(t) ? "ON" : "OFF",
                  motion_enabled(t) ? T_ACCENT : T_DIM, T_BG);
        cv_text_on(rx + 14, by + bh + 58, &AF_S, "QUANTIZE", T_MID, T_BG);
        cv_text_r(rx + rw2 - 14, by + bh + 58, &AF_S, t->p[P_SQNT] ? "ON" : "OFF",
                  t->p[P_SQNT] ? T_TEXT : T_DIM, T_BG);
        cv_text_on(rx + 14, by + bh + 86, &AF_S, "NUDGED STEPS", T_MID, T_BG);
        fmt_int(sb, (int32_t)ev_nudged(t));
        cv_text_r(rx + rw2 - 14, by + bh + 86, &AF_S, sb, T_TEXT, T_BG);
    }
}
/* project slots: the name (none: USED) / EMPTY, the selected one filled */
static void graph_slots(void)
{
    int32_t hd = LIST_HD ? 1 : 0;
    int32_t pitch = hd ? 38 : 26;
    int32_t nrows = hd ? clamp(((int32_t)graph_h() - 52) / pitch, 4, (int32_t)PROJ_SLOTS)
                       : clamp(((int32_t)graph_h() - 16) / 26, 4, (int32_t)PROJ_SLOTS);
    int32_t half = nrows / 2;
    uint32_t first = (uint32_t)clamp((song.g[G_SLOT] - 1) - half, 0, (int32_t)PROJ_SLOTS - nrows), row;
    if (hd) {
        char sl[16];
        sl[0] = (char)('A' + clamp(song.g[G_SLOT] - 1, 0, (int32_t)PROJ_SLOTS - 1));
        sl[1] = 0;
        cv_text_on(18, 10, &AF_M, "PROJECT SLOTS", T_THEME, T_SURF);
        cv_text_r((int32_t)cv_w - 18, 12, &AF_S, sl, T_ACCENT, T_SURF);
        cv_rect(16, 38, (int32_t)cv_w - 32, 1, T_RAISE);
    }
    for (row = 0; row < (uint32_t)nrows && (first + row) < PROJ_SLOTS; row++) {
        uint32_t i = first + row;
        int32_t y = (hd ? 46 : 12) + (int32_t)row * pitch;
        char b[4];
        int sel = (int32_t)i + 1 == song.g[G_SLOT], used = graph_project_used(i);
        const char *n = graph_project_name(i);
        b[0] = (char)('A' + i);
        b[1] = 0;
        list_row(y, sel, b, T_MID, !used ? "--" : n[0] ? n : "USED", used ? T_TEXT : T_DIM,
                 hd ? ((int32_t)cv_w - 110) : 232);
        if (hd) {
            const char *st = sel ? "ACTIVE" : used ? "SAVED" : "EMPTY";
            uint16_t bg = sel ? T_THEME : T_SURF;
            cv_text_r((int32_t)cv_w - 22, y + CAP_IN(S, LIST_HD_H), &AF_S, st,
                      sel ? T_INK : used ? T_ACCENT : T_DIM, bg);
        }
    }
}
#if FELUCCA_UNLEASHED
static void graph_files(void)
{
    static const char *const TABS[FS1_KIND_N] = {"PRJ", "PAT", "SNG", "P60", "WTB", "SMP", "PRS", "TXT", "TUN", "MID", "PHR"};
    uint32_t kind = fs1_ui_kind() % FS1_KIND_N, cnt = fs1_ui_count(), cur = fs1_ui_cur();
    uint32_t bopen = (uint32_t)fs1_ui_bank_open(), total = bopen ? cnt : cnt + 1u, i;
    int32_t hd = LIST_HD ? 1 : 0;
    int32_t nrows = hd ? clamp(((int32_t)graph_h() - 56) / LIST_HD_PITCH, 6, 12)
                       : clamp(((int32_t)graph_h() - 30) / 23, 4, 12);
    int32_t half = nrows / 2;
    int32_t first;
    for (i = 0; i < FS1_KIND_N; i++) {
        int32_t x = hd ? (16 + (int32_t)i * 70) : (4 + (int32_t)i * 21);
        int32_t tw = hd ? 66 : 20, th = hd ? 26 : 16, ty = hd ? 8 : 4;
        uint16_t bg = i == kind ? T_THEME : T_RAISE, fg = i == kind ? T_INK : T_MID;
        cv_rrect(x, ty, tw, th, hd ? 4 : 3, bg, T_SURF);
        cv_text_in(x, ty + CAP_IN(S, th), tw, &AF_S, TABS[i], fg, bg);
    }
    if (hd)
        cv_rect(16, 40, (int32_t)cv_w - 32, 1, T_RAISE);
    if (!fs1_ui_avail()) {
        cv_text_in(6, hd ? 160 : 56, (int32_t)cv_w - 12, &AF_M, "NO /data FOLDER", T_DIM, T_SURF);
        return;
    }
    first = clamp((int32_t)cur - half, 0, (int32_t)total > nrows ? (int32_t)total - nrows : 0);
    for (i = 0; i < (uint32_t)nrows && (uint32_t)(first + (int32_t)i) < total; i++) {
        uint32_t idx = (uint32_t)(first + (int32_t)i);
        int32_t y = hd ? (48 + (int32_t)i * LIST_HD_PITCH) : (26 + (int32_t)i * 23);
        int32_t x1 = hd ? ((int32_t)cv_w - 24) : 232;
        char num[6], rname[32];
        const char *badge = 0;
        uint32_t li = bopen ? fs1_row_lib_idx(idx, cnt) : 0xFFFFFFFFu;
        str_cpy(rname, fs1_ui_name(idx), sizeof rname);
        if (bopen && idx == 0u) str_cpy(num, "<", sizeof num);
        else if (!bopen && fs1_ui_is_virtual(idx)) str_cpy(num, "*", sizeof num);
        else if (li < fs1_lib_count()) {
            const ul_ulp1_rec_t *lr = fs1_lib_rec(li);
            const ul_lib_meta_t *lm = fs1_lib_meta(li);
            if (lr && lr->engine < NENGINES)
                str_cpy(num, lr->engine == ENGI_SURGE ? "SX" : eng_abbr(ENGINES[lr->engine]->name), sizeof num);
            else
                fmt_int(num, (int32_t)idx);
            if (lm && lm->cat2 > 0u && lm->cat2 < CAT2_N)
                badge = CAT2_NAME[lm->cat2];
        } else if (idx < cnt) fmt_int(num, (int32_t)(bopen ? idx : idx + 1u));
        else str_cpy(num, "+", sizeof num);
        if (badge)
            x1 = (hd ? ((int32_t)cv_w - 24) : 228) - text_w(&AF_S, badge) - (hd ? 12 : 6);
        list_row(y, idx == cur, num,
                 ((!bopen && fs1_ui_is_virtual(idx)) || li < fs1_lib_count()) ? T_THEME : (idx < cnt ? T_MID : T_ACCENT),
                 rname, (!bopen && fs1_ui_is_virtual(idx)) ? T_THEME : (idx < cnt ? T_TEXT : T_ACCENT), x1);
        if (badge) {
            uint16_t bg = (idx == cur) ? T_THEME : T_SURF;
            cv_text_r(hd ? ((int32_t)cv_w - 22) : 228, y + CAP_IN(S, hd ? LIST_HD_H : 16), &AF_S, badge,
                      (idx == cur) ? T_INK : T_ACCENT, bg);
        }
    }
}
static void graph_voxsing(const track_t *t, uint16_t col)
{
    uint32_t ti = (uint32_t)(t - trk) % NTRK;
    ul_sing_ensure_default(ti);
    const ul_sing_cfg_t *cfg = &ul_sing_cfg[ti];
    const ul_sing_rt_t *rt = &ul_sing_rt[ti];
    uint32_t cnt = cfg->unit_cnt ? cfg->unit_cnt : 1u;
    uint32_t act = rt->last_unit % cnt;
    int32_t pw_cv = (int32_t)(cv_w ? cv_w : 240u), gh = (int32_t)graph_h();
    int32_t hd = (pw_cv >= 340 && gh >= 240);
    char hdr[32], ln1[36], ln2[36], syl[24];
    uint32_t c1_cap = hd ? 32u : 24u;
    uint32_t tlen = (uint32_t)str_len(cfg->text), c1 = tlen > c1_cap ? c1_cap : tlen;

    str_cpy(hdr, "LYRIC-VOX [", 12);
    str_cpy(hdr + 11, cfg->lang == SING_LANG_ES ? "ES] " : "EN] ", 5);
    fmt_int(hdr + str_len(hdr), (int32_t)(act + 1u));
    str_cpy(hdr + str_len(hdr), "/", 2);
    fmt_int(hdr + str_len(hdr), (int32_t)cnt);
    cv_text(hd ? 14 : 8, hd ? 10 : 2, hd ? &AF_M : &AF_S, hdr, col);

    str_cpy(syl, "NOW: ", 6);
    str_cpy(syl + 5, cfg->units[act].lbl, 6);
    cv_text_r(pw_cv - (hd ? 14 : 8), hd ? 12 : 2, &AF_S, syl, T_ACCENT, T_SURF);
    if (hd) cv_rect(14, 38, pw_cv - 28, 1, T_RAISE);

    memcpy(ln1, cfg->text, c1);
    ln1[c1] = 0;
    cv_free_text(hd ? 14 : 8, hd ? 44 : 20, &AF_S, ln1, T_TEXT, T_SURF, pw_cv - (hd ? 28 : 16));
    if (tlen > c1_cap) {
        uint32_t c2 = tlen - c1_cap > c1_cap ? c1_cap : tlen - c1_cap;
        memcpy(ln2, cfg->text + c1_cap, c2);
        ln2[c2] = 0;
        cv_free_text(hd ? 14 : 8, hd ? 66 : 36, &AF_S, ln2, T_MID, T_SURF, pw_cv - (hd ? 28 : 16));
    }

    if (hd) {
        uint32_t i, show = cnt > 32u ? 32u : cnt;
        int32_t gy = 94, gbh = gh - 134, cw = (pw_cv - 40) / 8, rh = (gbh - 16) / 4;
        if (rh > 48) rh = 48;
        cv_rrect(12, gy, pw_cv - 24, gbh, 6, T_BG, T_SURF);
        for (i = 0u; i < show; i++) {
            int32_t col_i = (int32_t)(i & 7u), row_i = (int32_t)(i >> 3);
            int32_t x = 20 + col_i * cw, y = gy + 10 + row_i * rh;
            int cur = (i == act);
            if (y + rh - 4 > gy + gbh) break;
            cv_rrect(x, y, cw - 6, rh - 6, 3, cur ? T_ACCENT : T_RAISE, T_BG);
            cv_free_text(x + 4, y + CAP_IN(S, rh - 6), &AF_S, cfg->units[i].lbl, cur ? T_INK : T_TEXT, cur ? T_ACCENT : T_RAISE, cw - 12);
        }
    } else if (gh > 140) {
        uint32_t i, show = cnt > 32u ? 32u : cnt;
        int32_t gy = 54, gbh = gh - 74;
        cv_rrect(8, gy, 224, gbh, 4, T_BG, T_SURF);
        for (i = 0u; i < show; i++) {
            int32_t col_i = (int32_t)(i & 7u), row_i = (int32_t)(i >> 3);
            int32_t x = 14 + col_i * 27, y = gy + 8 + row_i * 26;
            int cur = (i == act);
            if (y + 20 > gy + gbh) break;
            cv_rrect(x, y, 24, 20, 2, cur ? T_ACCENT : T_RAISE, T_BG);
            cv_free_text(x + 2, y + 5, &AF_S, cfg->units[i].lbl, cur ? T_INK : T_TEXT, cur ? T_ACCENT : T_RAISE, 20);
        }
    } else {
        uint32_t show = cnt > 12u ? 12u : cnt, start = act >= 12u ? act - 11u : 0u, i;
        int32_t y_bar = gh - 28;
        for (i = 0; i < show; i++) {
            uint32_t idx = start + i;
            int32_t x = 8 + (int32_t)i * 19;
            int cur = (idx == act);
            cv_rrect(x, y_bar, 17, 14, 2, cur ? T_ACCENT : T_RAISE, T_SURF);
            cv_free_text(x + 2, y_bar + 2, &AF_S, cfg->units[idx].lbl, cur ? T_INK : T_TEXT, cur ? T_ACCENT : T_RAISE, 14);
        }
    }
    cv_text(hd ? 14 : 8, gh - (hd ? 28 : 14), &AF_S, "FILES>TXT: EDIT / LOAD .TXT", T_DIM);
}
static void graph_hyper8(const track_t *t, uint16_t col)
{
    uint32_t ti = (uint32_t)(t - trk) % NTRK;
    const ul_h8_trk_t *c = &ul_h8_cfg[ti];
    int32_t pw_cv = (int32_t)(cv_w ? cv_w : 240u), gh = (int32_t)graph_h();
    int32_t hd = (pw_cv >= 340 && gh >= 240);
    int32_t morph = clamp(t->p[P_E1], 0, 127);
    int32_t m_q8 = (morph * (int32_t)((H8_MORPH_SLOTS - 1u) << 8)) / 127;
    uint32_t sl0 = (uint32_t)clamp(m_q8 >> 8, 0, (int32_t)H8_MORPH_SLOTS - 2);
    int32_t frac = m_q8 & 255;
    uint32_t a0 = c->morph_algs[sl0] % H8_NALG, a1 = c->morph_algs[sl0 + 1u] % H8_NALG;
    uint32_t d, s;
    char hdr[32], mrp[16];
    str_cpy(hdr, c->active_custom ? "HYPER8 [8x8 GRID]" : "HYPER8 MORPH ", 18);
    if (!c->active_custom) {
        int32_t m100 = 100 + (morph * 700) / 127;
        fmt_int(mrp, m100 / 100);
        mrp[1] = '.';
        mrp[2] = (char)('0' + (m100 / 10) % 10);
        mrp[3] = (char)('0' + m100 % 10);
        mrp[4] = 0;
        str_cpy(hdr + str_len(hdr), mrp, 6);
    }
    cv_text(hd ? 14 : 8, hd ? 10 : 2, hd ? &AF_M : &AF_S, hdr, col);
    if (hd) cv_rect(14, 38, pw_cv - 28, 1, T_RAISE);

    /* 8x8 Modulation Matrix heatmap (left) */
    for (d = 0; d < H8_NOP; d++) {
        for (s = 0; s < H8_NOP; s++) {
            int32_t w = c->active_custom ? c->mat[d][s]
                      : ((((H8_ALGS[a0][d] >> s) & 1u) ? (256 - frac) : 0) +
                         (((H8_ALGS[a1][d] >> s) & 1u) ? frac : 0)) >> 2;
            uint16_t cell = w > 40 ? T_ACCENT : (w > 8 ? col : T_RAISE);
            int32_t cw = hd ? 20 : 11, ch = hd ? 18 : 10, x0 = hd ? 14 : 10, y0 = hd ? 46 : 18;
            cv_rrect(x0 + (int32_t)s * cw, y0 + (int32_t)d * ch, cw - 3, ch - 2, 2, cell, T_SURF);
        }
    }

    /* Op status & modes (right) */
    static const char *const MD[H8M_N] = {"PM", "FM", "PW", "SY", "P1", "P2", "P3"};
    for (d = 0; d < H8_NOP; d++) {
        int32_t ry = (hd ? 46 : 18) + (int32_t)d * (hd ? 18 : 10);
        uint32_t md = c->op[d].mode % H8M_N;
        int is_car = c->active_custom ? (c->direct_out[d] > 4) : ((((H8_ALGS[a0][8] | H8_ALGS[a1][8]) >> d) & 1u) || c->direct_out[d] > 4);
        char ln[16];
        int32_t lx = hd ? 184 : 106, bx = hd ? 242 : 146, bmax = hd ? (pw_cv - bx - 24) : 70;
        ln[0] = (char)('1' + d);
        ln[1] = ':';
        str_cpy(ln + 2, MD[md], 4);
        cv_text(lx, ry, &AF_S, ln, is_car ? T_ACCENT : T_MID);
        int32_t bw = clamp((int32_t)c->op[d].level * bmax / 127, 3, bmax);
        cv_rrect(bx, ry + (hd ? 4 : 1), bw, hd ? 10 : 6, 2, is_car ? col : T_DIM, T_SURF);
        if (c->op[d].delay || c->op[d].hold || c->op[d].env_loop || c->op[d].env_quant)
            cv_rrect(pw_cv - (hd ? 20 : 20), ry + (hd ? 4 : 1), hd ? 10 : 8, hd ? 10 : 6, 2, T_ACCENT, T_SURF);
    }
    if (hd) {
        int32_t y0 = 224, y_bot = gh - 34, mh = y_bot - y0, step_w = (pw_cv - 28) / 8;
        cv_line(14, 196, pw_cv - 14, 196, T_RAISE);
        cv_text(14, 202, &AF_S, "OP OUTPUTS + CARRIERS", col);
        for (d = 0; d < H8_NOP; d++) {
            int32_t bx = 14 + (int32_t)d * step_w + 4, bw = step_w - 8;
            int is_car = c->active_custom ? (c->direct_out[d] > 4) : ((((H8_ALGS[a0][8] | H8_ALGS[a1][8]) >> d) & 1u) || c->direct_out[d] > 4);
            int32_t bh = clamp((int32_t)c->op[d].level * (mh - 12) / 127, 4, mh - 12);
            char lb[4] = {'O', (char)('1' + d), 0, 0};
            cv_rrect(bx, y_bot - bh, bw, bh, 3, is_car ? T_ACCENT : col, T_SURF);
            cv_text_in(bx, gh - 28, bw, &AF_S, lb, is_car ? T_TEXT : T_MID, T_SURF);
        }
    } else if (gh >= 150) {
        int32_t y0 = 114, y_bot = gh - 16, mh = y_bot - y0;
        cv_line(8, 102, 232, 102, T_RAISE);
        cv_text(8, 105, &AF_S, "OP OUTPUTS + CARRIERS", col);
        for (d = 0; d < H8_NOP; d++) {
            int32_t bx = 14 + (int32_t)d * 27;
            int is_car = c->active_custom ? (c->direct_out[d] > 4) : ((((H8_ALGS[a0][8] | H8_ALGS[a1][8]) >> d) & 1u) || c->direct_out[d] > 4);
            int32_t bh = clamp((int32_t)c->op[d].level * (mh - 8) / 127, 3, mh - 8);
            char lb[4] = {'O', (char)('1' + d), 0, 0};
            cv_rrect(bx, y_bot - bh, 18, bh, 2, is_car ? T_ACCENT : col, T_SURF);
            cv_text_in(bx - 2, gh - 14, 22, &AF_S, lb, is_car ? T_TEXT : T_MID, T_SURF);
        }
    }
}
static void graph_vitalis(const track_t *t, uint16_t col)
{
    ul_v230_osc_view_draw(t, col, (int32_t)graph_h());
}

/* VECTOR live animated XY vector diamond + moving crosshair + touch/knob graphic on VECTOR EDIT */
static void graph_vector(const track_t *t, uint16_t col)
{
    uint32_t ti = (uint32_t)(t - trk) % NTRK;
    int32_t pw_cv = (int32_t)(cv_w ? cv_w : 240u), gh = (int32_t)graph_h();
    int32_t hd = (pw_cv >= 340 && gh >= 240);
    int32_t r = hd ? 124 : (gh >= 150) ? 74 : 44;
    int32_t cx = pw_cv / 2;
    int32_t cy = hd ? (gh / 2 + 12) : (gh >= 150) ? (gh / 2 + 2) : (gh / 2);
    int32_t x_k = clamp(t->p[P_E4], -64, 63);
    int32_t y_k = clamp(t->p[P_E5], -64, 63);
    uint32_t mv = (uint32_t)clamp(t->p[P_E6], 0, VM_N - 1);
    vec_ensure_cfg(ti);
    const vec_trk_cfg_t *vc = &vec_trk_cfg[ti];

    /* Animated preview offset when MOVE != OFF and no live voice updated recently */
    int32_t lx = x_k, ly = y_k;
    if (vc->live_valid) {
        lx = vc->live_x;
        ly = vc->live_y;
    } else if (mv != VM_OFF) {
        uint32_t ph = (ui.frame * ((mv & 1u) ? 90u : 180u)) & 1023u;
        int32_t dx = (SINE[(ph + 256u) & 1023u] * 26) >> 15;
        int32_t dy = (SINE[(mv == VM_EIGHT || mv == VM_EIGHTF) ? ((ph * 2u) & 1023u) : ph] * 26) >> 15;
        lx = clamp(x_k + dx, -64, 63);
        ly = clamp(y_k + dy, -64, 63);
    }

    /* Header */
    cv_text_on(hd ? 14 : 10, hd ? 10 : 6, hd ? &AF_M : &AF_S, "VECTOR XY", col, T_SURF);
    cv_text_r(pw_cv - (hd ? 14 : 10), hd ? 12 : 6, &AF_S, N_VMOVE[mv], T_ACCENT, T_SURF);
    if (hd) cv_rect(14, 38, pw_cv - 28, 1, T_RAISE);

    /* Outer box + inner diamond geometry */
    cv_line(cx, cy - r, cx + r, cy, col);
    cv_line(cx + r, cy, cx, cy + r, col);
    cv_line(cx, cy + r, cx - r, cy, col);
    cv_line(cx - r, cy, cx, cy - r, col);

    /* Subtle cross axes & inner grid diamond */
    cv_line(cx - r + 4, cy, cx + r - 4, cy, T_RAISE);
    cv_line(cx, cy - r + 4, cx, cy + r - 4, T_RAISE);
    int32_t r2 = r / 2;
    cv_line(cx, cy - r2, cx + r2, cy, T_DIM);
    cv_line(cx + r2, cy, cx, cy + r2, T_DIM);
    cv_line(cx, cy + r2, cx - r2, cy, T_DIM);
    cv_line(cx - r2, cy, cx, cy - r2, T_DIM);

    /* Corner labels (A, B, C, D) */
    if (gh >= 150) {
        char la[16], lb[16], lc[16], ld[16];
        str_cpy(la, "A:", 3); str_cpy(la + 2, N_VEC_WAVE[t->p[P_E0] % VEC_NW], 8);
        str_cpy(lb, "B:", 3); str_cpy(lb + 2, N_VEC_WAVE[t->p[P_E1] % VEC_NW], 8);
        str_cpy(lc, "C:", 3); str_cpy(lc + 2, N_VEC_WAVE[t->p[P_E2] % VEC_NW], 8);
        str_cpy(ld, "D:", 3); str_cpy(ld + 2, N_VEC_WAVE[t->p[P_E3] % VEC_NW], 8);
        cv_text_in(cx - 48, cy - r - (hd ? 22 : 12), 96, &AF_S, la, T_TEXT, T_SURF);
        cv_text_on(cx + r + 4, cy - (hd ? 8 : 4), &AF_S, lb, T_TEXT, T_SURF);
        cv_text_in(cx - 48, cy + r + (hd ? 6 : 3), 96, &AF_S, lc, T_TEXT, T_SURF);
        cv_text_r(cx - r - 4, cy - (hd ? 8 : 4), &AF_S, ld, T_TEXT, T_SURF);
    }

    /* 4-Stage XY Trajectory Envelope overlay when ENV4 active */
    if (mv == VM_ENV4 || vc->env4_en) {
        int32_t s, ppx = 0, ppy = 0;
        for (s = 0; s < 4; s++) {
            int32_t nx = cx + (vc->env4_x[s] * (r - 8)) / 64;
            int32_t ny = cy - (vc->env4_y[s] * (r - 8)) / 64;
            cv_rrect(nx - 2, ny - 2, 5, 5, 2, T_THEME, T_SURF);
            if (s > 0) cv_line(ppx, ppy, nx, ny, T_THEME);
            ppx = nx; ppy = ny;
        }
    }

    /* Knob anchor dot + live animated XY crosshair clamped cleanly inside diamond */
    int32_t kx = cx + (x_k * (r - 6)) / 64;
    int32_t ky = cy - (y_k * (r - 6)) / 64;
    int32_t px = cx + (lx * (r - 6)) / 64;
    int32_t py = cy - (ly * (r - 6)) / 64;
    cv_rrect(kx - 3, ky - 3, 6, 6, 3, T_DIM, T_SURF);
    cv_line(px - 6, py, px + 6, py, T_ACCENT);
    cv_line(px, py - 6, px, py + 6, T_ACCENT);
    cv_rrect(px - 4, py - 4, 8, 8, 4, T_ACCENT, T_SURF);
    cv_rrect(px - 1, py - 1, 2, 2, 1, T_INK, T_ACCENT);
}

static int graph_vector_touch(track_t *t, uint32_t kind, int32_t rx, int32_t ry, int32_t gw, int32_t gh)
{
    int32_t hd = (gw >= 340 && gh >= 240);
    int32_t r = hd ? 124 : (gh >= 150) ? 74 : 44;
    int32_t cx = gw > 0 ? (gw / 2) : 120;
    int32_t cy = hd ? (gh / 2 + 12) : (gh >= 150) ? (gh / 2 + 2) : (gh / 2);
    if (!t || kind > 2u || r <= 8) return 0;
    if (rx >= cx - r && rx <= cx + r && ry >= cy - r && ry <= cy + r) {
        t->p[P_E4] = (int16_t)clamp(((rx - cx) * 64) / (r - 6), -64, 63);
        t->p[P_E5] = (int16_t)clamp(((cy - ry) * 64) / (r - 6), -64, 63);
        ui.force = 1;
        return 1;
    }
    return 0;
}
#endif
/* MIXER page: four SURF columns, one under each card: the track number on its cushion (in the accent:
 * the selected track) with a REC / ARM / MUTE badge (P_MUTE, KNOB 1), the sound's short name (a MUTE badge
 * when armed and muted), the LEVEL knob (dB inside) with the output meter beside it, then the PAN and REV
 * knobs with their values. Knobs: a 270 degree ring, the track RAISE, the value arc THEME (the knob just
 * turned: ACCENT; muted: DIM); PAN from 12 o'clock. Each column is its own canvas with its own signature:
 * while the transport runs only the meters move. */
#define TS_MY 39                                     /* meter slot: column rows 39 .. 70 */
#define TS_MH 32
#define KB_X 4                                       /* LEVEL knob: box 4..37 x 37..70, centre (21, 54) */
#define KB_Y 37
#define KS_Y 86                                      /* PAN / REV knobs: boxes 86..105, centres x 15 and 42 */
static struct {
    uint32_t col[NTRK];
    uint8_t meter[NTRK];
} ts;

static int32_t meter_px(int32_t a)                   /* |sample| (Q15) -> px: 60 dB over the slot */
{
    int32_t lg = 0, v;
    if (a < 64)
        return 0;
    while ((a >> lg) > 1)
        lg++;
    v = lg * 8 + (((a << 3) >> lg) & 7);             /* 8 log2(a): 48 (-54 dB) .. 128 (+6 dB) */
    return clamp((v - 48) * (TS_MH - 2) / 80, 0, TS_MH - 2);
}

/* a knob's ring: 270 degrees (7:30 .. 4:30 o'clock), 2 px, anti-aliased, from the quadrant mask of its size
 * (tools/gen_aa_keycaps.py: coverage and angle; the other three quadrants mirror it, no trigonometry here).
 * Box top-left (x, y), outer radius r. Angles: 1/1024 turn from 12 o'clock, clockwise, -384 .. 384; the value
 * arc is lo .. hi (in vc), the rest of the ring the track (tr); bg lies under the ring */
#define KA_END 384
static void knob_arc(int32_t x, int32_t y, int32_t r, const uint8_t *cov, const uint8_t *ang, int32_t lo, int32_t hi,
                     uint16_t tr, uint16_t vc, uint16_t bg)
{
    const uint16_t *rt = ramp(tr, bg), *rv = ramp(vc, bg);
    int32_t i, j, m;
    for (j = 0; j < r; j++)
        for (i = 0; i < r; i++) {
            uint32_t k = (uint32_t)(j * r + i), a = (cov[k >> 1] >> ((k & 1u) ? 0 : 4)) & 15u;
            int32_t q = ang[k];
            if (!a)
                continue;
            for (m = 0; m < 4; m++) {                /* top right, bottom right, bottom left, top left */
                int32_t s = m == 0 ? q : m == 1 ? 512 - q : m == 2 ? q - 512 : -q;
                int32_t px = m < 2 ? x + r + i : x + r - 1 - i, py = (m == 0 || m == 3 ? y + r - 1 - j : y + r + j) + cv_oy;
                if (s < -KA_END || s > KA_END || (uint32_t)px >= cv_w || (uint32_t)py >= cv_h)
                    continue;
                cv_px[(uint32_t)py * cv_w + (uint32_t)px] = (s >= lo && s <= hi ? rv : rt)[a];
            }
        }
}
/* value v of lo..hi as an arc: from the start, or (bipolar, lo < 0) from 12 o'clock with a 1 px nub at 0 */
static void knob(int32_t x, int32_t y, int32_t r, const uint8_t *cov, const uint8_t *ang, int32_t v, int32_t lo,
                 int32_t hi, uint16_t vc)
{
    int32_t a0, a1;
    if (lo < 0) {
        int32_t s = v * KA_END / (v < 0 ? -lo : hi);
        a0 = (s < 0 ? s : 0) - 8;
        a1 = (s > 0 ? s : 0) + 8;
    } else {
        a0 = -KA_END;
        a1 = v > lo ? -KA_END + (v - lo) * 2 * KA_END / (hi - lo) : -KA_END - 1;
    }
    knob_arc(x, y, r, cov, ang, a0, a1, T_RAISE, vc, T_SURF);
}

static uint32_t trk_level(uint32_t c) { return (uint32_t)trk[c].p[P_LEVEL] & 127u; }   /* LEVEL 0..127 */

static void trk_short_name(uint32_t c, char *b)      /* the track's sound, b holds UL_PNAME_MAX */
{
    const track_t *t = &trk[c];
    const engine_t *e = ENGINES[t->eng_req % NENGINES];
    if (user_of(t) < UP_SLOTS)
        up_name(user_of(t), b);
    else if (e->npresets)
        str_cpy(b, e->presets[t->preset % e->npresets].name, UL_PNAME_MAX);
    else
        str_cpy(b, e->name, UL_PNAME_MAX);
}

/* MENU > LARGE: the four tracks in the strip under the tall cards (57 x LG_H_GRAPH each): the cushion (the selected
 * one the accent), REC / ARM / MUTE as on the full mixer, the sound's name, LEVEL as a gauge (THEME: the cards'),
 * the output meter under it (MID); a muted track DIM */
#define TSS_GY 40                                    /* the LEVEL gauge, 3 px */
#define TSS_MY 48                                    /* the meter, 3 px */
static void track_strip(uint32_t c, uint32_t sel, uint32_t st, uint32_t mute, uint32_t arm, uint32_t hot, uint32_t lvl,
                        const char *b, uint32_t lit)
{
    int32_t gw = CARD_W - 10, m = ts.meter[c] * gw / (TS_MH - 2), fx = (int32_t)lvl * gw / 127;
    uint16_t vc = mute ? T_DIM : T_THEME;
    cv_begin(CARD_W, LG_H_GRAPH, T_BG);
    cv_rrect(0, 0, CARD_W, LG_H_GRAPH, 5, T_SURF, T_BG);
    cv_icon_on(4, 4, 16, trk_icon(c, sel), lit ? (sel ? T_TEXT : T_ACCENT) : sel ? T_ACCENT : T_MID, T_SURF);
    if (st)
        GFX_HOOK_ALIGN(0, 4, 0, 20, AL_V, "mixer badge on the cushion's line");
    if (st == 1u || st == 2u)
        cv_keycap(53 - kc_w(st == 1u ? KC_REC : KC_ARM), 5, st == 1u ? KC_REC : KC_ARM, st == 1u ? T_REC : T_ACCENT,
                  T_INK, T_SURF);
    else if (st)
        cv_keycap(53 - kc_w(KC_MUTE), 5, KC_MUTE, hot == 4u ? T_ACCENT : T_KEY, T_INK, T_SURF);
    if (mute && arm)                                 /* armed and muted: MUTE in place of the name */
        GFX_HOOK_ALIGN(0, 22 + AF_S_CAP_Y, 0, 22 + AF_S_CAP_Y + AF_S_CAP_H, AL_V, "mixer MUTE badge on the name's line");
    if (mute && arm)
        cv_keycap(5, 22 + AF_S_CAP_Y + HALF_UP(AF_S_CAP_H - KC_H), KC_MUTE, hot == 4u ? T_ACCENT : T_KEY, T_INK, T_SURF);
    else
        cv_free_text(5, 22, &AF_S, b, mute ? T_DIM : sel ? T_TEXT : T_MID, T_SURF, CARD_W - 10);
    cv_rrect(5, TSS_GY, gw, 3, 1, ux.style ? T_LINE : T_BG, T_SURF);
    cv_rrect(5, TSS_GY, fx < 3 ? 3 : fx, 3, 1, hot == 1u ? T_ACCENT : vc, T_BG);
    cv_rrect(5, TSS_MY, gw, 3, 1, T_RAISE, T_SURF);
    if (m)
        cv_rrect(5, TSS_MY, m < 3 ? 3 : m, 3, 1, T_MID, T_RAISE);
    cv_blit((uint32_t)CARD_X(c), LG_Y_GRAPH);
}
static void draw_tracks(void)
{
    uint32_t c, sk = strip_kind() == SK_TRK;
#if FELUCCA_UNLEASHED
    int hd = !sk && ul_is_hd();
    uint32_t col_w = hd ? ul_card_w() : (uint32_t)CARD_W;
#else
    int hd = 0;
    uint32_t col_w = (uint32_t)CARD_W;
#endif
    if (ui.force) {                                  /* the BG beside the columns only, they cover the rest (#181: */
        draw_gaps(graph_y(), graph_h());             /* the whole panel cleared first flashed on every sound load and
                                                      * track change); LINE: divided as the cards above */
        for (c = 0; c < 4u; c++)
            ts.meter[c] = 0;
    }
    for (c = 0; c < 4u; c++) {
        uint32_t ti = ui_bank_trk(c);
        track_t *t = &trk[ti];
        uint32_t sel = ti == song.sel, lvl = trk_level(ti), mute = t->p[P_MUTE] != 0, lit = (uint32_t)midi_lit(ti);
#if FELUCCA_UNLEASHED
        uint32_t poff = (uint32_t)part_off(ti);
        uint32_t ti2 = ti ^ 4u;
        const track_t *t2 = &trk[ti2];
        uint32_t blit_x = UIG_GX + (hd ? (uint32_t)ul_card_x(c) : (uint32_t)CARD_X(c));
#else
        uint32_t poff = 0u;
        uint32_t blit_x = UIG_GX + (uint32_t)CARD_X(c);
#endif
        uint32_t arm = poff ? 0u : ((song.rec >> ti) & 1u), st = poff ? 4u : arm ? (song.playing ? 1u : 2u) : mute ? 3u : 0u, sig;
        uint32_t hot = sel && ui.hot_t && !poff ? ui.hot_col + 1u : 0u;
        int32_t pk = t->peak, m, pan = clamp(t->p[P_PAN], -64, 63), rv = clamp(t->p[P_REV], 0, 127);
        uint16_t vc = (mute || poff) ? T_DIM : T_THEME;
        char b[UL_PNAME_MAX];
        t->peak = 0;
        trk_short_name(ti, b);
        m = (mute || poff) ? 0 : meter_px(pk);
        if (m < ts.meter[c] - 1)
            m = ts.meter[c] - 1;                     /* falls ~2 dB a frame */
        ts.meter[c] = (uint8_t)(m < 0 ? 0 : m);
        sig = str_hash(1u + sel + st * 2u + (mute && arm) * 16u + hot * 32u + poff * 64u + (uint32_t)hd * 256u, b) + lvl * 7919u +
              ts.meter[c] * 131u + (uint32_t)(pan + 128) * 104729u + (uint32_t)rv * 1299709u + mute * 3u + sk * 0x9E37u +
              lit * 15485863u + ti * 2654435761u;
#if FELUCCA_UNLEASHED
        if (hd)
            sig ^= ((uint32_t)t2->p[P_LEVEL] << 8) ^ ((uint32_t)t2->p[P_MUTE] << 16) ^
                   ((uint32_t)(t2->eng_req % NENGINES) << 20) ^ ((uint32_t)(ti2 == song.sel) << 28);
#endif
        if (!ui.force && sig == ts.col[c])
            continue;
        ts.col[c] = sig;
        if (sk) {
            track_strip(c, sel, st, mute || poff, arm, hot, lvl, b, lit);
            continue;
        }
        cv_begin(col_w, graph_h(), T_BG);
        cv_oy = 0;
        cv_rrect(0, 0, (int32_t)col_w, (int32_t)graph_h(), hd ? 6 : 5, T_SURF, T_BG);
#if FELUCCA_UNLEASHED
        if (!mute && !poff) {
            vc = T_TRK(ti);
            cv_rect(4, 1, (int32_t)col_w - 8, hd ? 3 : 2, vc);
        }
        if (hd) {
            char b2[UL_PNAME_MAX], lb2[8], v[12];
            int32_t gh = (int32_t)graph_h();
            int32_t kb_x = 12, kb_y = 76;
            int32_t m_h = 80, m_fill = ts.meter[c] * (m_h - 2) / (TS_MH - 2);
            uint16_t pc = hot == 2u ? T_ACCENT : vc, rc = hot == 3u ? T_ACCENT : vc;
            cv_icon_on(6, 10, 16, trk_icon(ti, sel), poff ? T_DIM : lit ? (sel ? T_TEXT : T_ACCENT) : sel ? T_ACCENT : T_MID, T_SURF);
            if (st == 4u) {
                cv_rrect((int32_t)col_w - 38, 10, 32, 16, 3, T_RAISE, T_SURF);
                cv_text_in((int32_t)col_w - 38, 10 + CAP_IN(S, 16), 32, &AF_S, "OFF", T_DIM, T_RAISE);
            } else if (st == 1u || st == 2u) {
                cv_keycap((int32_t)col_w - 6 - kc_w(st == 1u ? KC_REC : KC_ARM), 10,
                          st == 1u ? KC_REC : KC_ARM, st == 1u ? T_REC : T_ACCENT, T_INK, T_SURF);
            } else if (st) {
                cv_keycap((int32_t)col_w - 6 - kc_w(KC_MUTE), 10, KC_MUTE, hot == 4u ? T_ACCENT : T_KEY, T_INK, T_SURF);
            }
            if (mute && arm && !poff)
                cv_keycap(6, 32, KC_MUTE, hot == 4u ? T_ACCENT : T_KEY, T_INK, T_SURF);
            else
                cv_free_text(6, 32, &AF_S, b, (mute || poff) ? T_DIM : sel ? T_TEXT : T_MID, T_SURF, (int32_t)col_w - 12);

            cv_text_in(6, 56, 46, &AF_S, "LVL", T_DIM, T_SURF);
            knob(kb_x, kb_y, KNOB_BIG_R, KNOB_BIG_COV, KNOB_BIG_ANG, (int32_t)lvl, 0, 127, hot == 1u ? T_ACCENT : vc);
            if (lvl) {
                int32_t d = ul_level_db10((int32_t)lvl);
                fmt_int(v, (d + (d < 0 ? -5 : 5)) / 10);
                cv_text_in(kb_x, kb_y + KNOB_BIG_R + 6, 2 * KNOB_BIG_R, &AF_S, "dB", T_DIM, T_SURF);
            } else {
                str_cpy(v, "OFF", sizeof v);
            }
            cv_text_in(kb_x, kb_y + CAP_IN(S, 2 * KNOB_BIG_R), 2 * KNOB_BIG_R, &AF_S, v,
                       hot == 1u ? T_ACCENT : lvl ? vc : T_DIM, T_SURF);
            cv_rrect(68, 70, 8, m_h, 3, T_RAISE, T_SURF);
            if (m_fill > 0)
                cv_rrect(68, 70 + m_h - 1 - m_fill, 8, m_fill + 1, m_fill >= 4 ? 2 : 0, vc, T_RAISE);

            /* PAN & REV in cleanly separated 42px columns (2..44 and 48..90) */
            cv_text_in(2, 168, 42, &AF_S, "PAN", T_DIM, T_SURF);
            cv_text_in(48, 168, 42, &AF_S, "REV", T_DIM, T_SURF);
            knob(23 - KNOB_SMALL_R, 190, KNOB_SMALL_R, KNOB_SMALL_COV, KNOB_SMALL_ANG, pan, -64, 63, pc);
            knob(69 - KNOB_SMALL_R, 190, KNOB_SMALL_R, KNOB_SMALL_COV, KNOB_SMALL_ANG, rv, 0, 127, rc);
            v[0] = '+';
            fmt_int(pan > 0 ? v + 1 : v, pan * 100 / (pan > 0 ? 63 : 64));
            cv_text_in(2, 214, 42, &AF_S, v, pc, T_SURF);
            fmt_int(v, (rv * 100 + 63) / 127);
            cv_text_in(48, 214, 42, &AF_S, v, rc, T_SURF);

            /* Companion bank track card (T5..T8 / T1..T4) so all 8 tracks render cleanly */
            if (gh >= 340) {
                int32_t cy2 = 248, ch2 = gh - cy2 - 8;
                int m2 = (t2->p[P_MUTE] != 0) || part_off(ti2);
                uint16_t c2 = m2 ? T_DIM : T_TRK(ti2);
                int32_t lv2 = clamp(t2->p[P_LEVEL], 0, 127), fw2 = lv2 * ((int32_t)col_w - 20) / 127;
                int32_t pan2 = clamp(t2->p[P_PAN], -64, 63), rv2 = clamp(t2->p[P_REV], 0, 127);
                cv_rrect(5, cy2, (int32_t)col_w - 10, ch2, 4, T_BG, T_SURF);
                lb2[0] = 'T'; lb2[1] = (char)('1' + ti2); lb2[2] = 0;
                cv_text_on(10, cy2 + 6, &AF_S, lb2, c2, T_BG);
                cv_text_r((int32_t)col_w - 10, cy2 + 6, &AF_S, part_off(ti2) ? "OFF" : m2 ? "MUTE" : "ON",
                          m2 ? T_DIM : T_ACCENT, T_BG);
                trk_short_name(ti2, b2);
                cv_free_text(10, cy2 + 30, &AF_S, b2, m2 ? T_DIM : T_TEXT, T_BG, (int32_t)col_w - 20);
                cv_rrect(10, cy2 + 58, (int32_t)col_w - 20, 8, 2, T_RAISE, T_BG);
                if (fw2 > 0)
                    cv_rrect(10, cy2 + 58, fw2 < 3 ? 3 : fw2, 8, 2, c2, T_RAISE);
                fmt_int(v, (lv2 * 100 + 63) / 127);
                str_cpy(v + str_len(v), "%", 2);
                cv_text_on(10, cy2 + 76, &AF_S, "LVL", T_DIM, T_BG);
                cv_text_r((int32_t)col_w - 10, cy2 + 76, &AF_S, v, T_TEXT, T_BG);
                if (ch2 >= 132) {
                    v[0] = pan2 == 0 ? 'C' : (pan2 < 0 ? 'L' : 'R');
                    if (pan2 == 0) v[1] = 0; else fmt_int(v + 1, pan2 < 0 ? -pan2 : pan2);
                    cv_text_on(10, cy2 + 102, &AF_S, v, T_MID, T_BG);
                    str_cpy(v, "R:", 3);
                    fmt_int(v + 2, (rv2 * 100 + 63) / 127);
                    cv_text_r((int32_t)col_w - 10, cy2 + 102, &AF_S, v, T_MID, T_BG);
                }
            }
            cv_oy = 0;
            cv_blit(blit_x, graph_y());
            continue;
        }
#endif
        cv_icon_on(4, 5, 16, trk_icon(ti, sel), poff ? T_DIM : lit ? (sel ? T_TEXT : T_ACCENT) : sel ? T_ACCENT : T_MID, T_SURF);
        if (st && st != 4u)
            GFX_HOOK_ALIGN(0, 5, 0, 21, AL_V, "mixer badge on the cushion's line");
        if (st == 4u) {                              /* PART OFF badge (Lote 18) */
            cv_rrect(28, 6, 25, 13, 2, T_RAISE, T_SURF);
            cv_text_in(28, 7, 25, &AF_S, "OFF", T_DIM, T_RAISE);
        } else if (st == 1u || st == 2u)             /* REC (recording) / ARM (armed, stopped) */
            cv_keycap(53 - kc_w(st == 1u ? KC_REC : KC_ARM), 6, st == 1u ? KC_REC : KC_ARM, st == 1u ? T_REC : T_ACCENT,
                      T_INK, T_SURF);
        else if (st)                                 /* muted (K4 just turned: lit) */
            cv_keycap(53 - kc_w(KC_MUTE), 6, KC_MUTE, hot == 4u ? T_ACCENT : T_KEY, T_INK, T_SURF);
        if (mute && arm && !poff)                    /* armed and muted: MUTE in place of the name */
            GFX_HOOK_ALIGN(0, 21 + AF_S_CAP_Y, 0, 21 + AF_S_CAP_Y + AF_S_CAP_H, AL_V,
                           "mixer MUTE badge on the name's line");
        if (mute && arm && !poff)                    /* (on the name's capitals) */
            cv_keycap(5, 21 + AF_S_CAP_Y + HALF_UP(AF_S_CAP_H - KC_H), KC_MUTE, hot == 4u ? T_ACCENT : T_KEY, T_INK, T_SURF);
        else
            cv_free_text(5, 21, &AF_S, b, (mute || poff) ? T_DIM : sel ? T_TEXT : T_MID, T_SURF, CARD_W - 10);
        if (graph_h() > H_GRAPH)
            cv_oy = (int32_t)((graph_h() - H_GRAPH) / 2u);
        {   /* LEVEL: the knob, its dB inside (OFF at 0), and the meter of the output */
            char v[8];
            knob(KB_X, KB_Y, KNOB_BIG_R, KNOB_BIG_COV, KNOB_BIG_ANG, (int32_t)lvl, 0, 127, hot == 1u ? T_ACCENT : vc);
            if (lvl) {
#if FELUCCA_UNLEASHED
                int32_t d = ul_level_db10((int32_t)lvl);
#else
                int32_t d = LEVEL_DB_X10[lvl];
#endif
                fmt_int(v, (d + (d < 0 ? -5 : 5)) / 10);
                GFX_HOOK_ALIGN(KB_X, 0, KB_X + 2 * KNOB_BIG_R, 0, AL_H, "mixer level text centred across");
                cv_text_in(KB_X, KB_Y + KNOB_BIG_R + 5, 2 * KNOB_BIG_R, &AF_S, "dB", T_DIM, T_SURF);
            } else {
                str_cpy(v, "OFF", sizeof v);
            }
            GFX_HOOK_ALIGN(KB_X, KB_Y, KB_X + 2 * KNOB_BIG_R, KB_Y + 2 * KNOB_BIG_R, AL_HV, "mixer level value in its knob");
            cv_text_in(KB_X, KB_Y + CAP_IN(S, 2 * KNOB_BIG_R), 2 * KNOB_BIG_R, &AF_S, v, hot == 1u ? T_ACCENT : lvl ? vc : T_DIM, T_SURF);
            cv_rrect(45, TS_MY, 4, TS_MH, 2, T_RAISE, T_SURF);
            if (ts.meter[c])
                cv_rrect(45, TS_MY + TS_MH - 1 - ts.meter[c], 4, ts.meter[c] + 1, ts.meter[c] >= 4 ? 2 : 0, T_MID, T_RAISE);
        }
        {   /* PAN (from the centre) and the REV send: captions, knobs, values */
            char v[8];
            uint16_t pc = hot == 2u ? T_ACCENT : vc, rc = hot == 3u ? T_ACCENT : vc;
            GFX_HOOK_ALIGN(15 - KNOB_SMALL_R, 0, 15 + KNOB_SMALL_R, 0, AL_H, "mixer caption over its knob");
            cv_text_in(15 - KNOB_SMALL_R, 72, 2 * KNOB_SMALL_R, &AF_S, "PAN", T_DIM, T_SURF);   /* (by their ink) */
            GFX_HOOK_ALIGN(42 - KNOB_SMALL_R, 0, 42 + KNOB_SMALL_R, 0, AL_H, "mixer caption over its knob");
            cv_text_in(42 - KNOB_SMALL_R, 72, 2 * KNOB_SMALL_R, &AF_S, "REV", T_DIM, T_SURF);
            knob(15 - KNOB_SMALL_R, KS_Y, KNOB_SMALL_R, KNOB_SMALL_COV, KNOB_SMALL_ANG, pan, -64, 63, pc);
            knob(42 - KNOB_SMALL_R, KS_Y, KNOB_SMALL_R, KNOB_SMALL_COV, KNOB_SMALL_ANG, rv, 0, 127, rc);
            v[0] = '+';                              /* the cards' numbers, without the % */
            fmt_int(pan > 0 ? v + 1 : v, pan * 100 / (pan > 0 ? 63 : 64));   /* (+100 at the top: param_format) */
            GFX_HOOK_ALIGN(15 - KNOB_SMALL_R, 0, 15 + KNOB_SMALL_R, 0, AL_H, "mixer value under its knob");
            cv_text_in(15 - KNOB_SMALL_R, KS_Y + 17, 2 * KNOB_SMALL_R, &AF_S, v, pc, T_SURF);
            fmt_int(v, (rv * 100 + 63) / 127);
            GFX_HOOK_ALIGN(42 - KNOB_SMALL_R, 0, 42 + KNOB_SMALL_R, 0, AL_H, "mixer value under its knob");
            cv_text_in(42 - KNOB_SMALL_R, KS_Y + 17, 2 * KNOB_SMALL_R, &AF_S, v, rc, T_SURF);
        }
        cv_oy = 0;
        cv_blit(blit_x, graph_y());
    }
}
/* HOME > TRACKS (1.3, Discussions #112 / #134: MENU > DISPLAY > HOME TRACKS): the four tracks as rows in the panel, one
 * under the other (29 px, 2 apart), in place of the scope; the cards above stay HOME's four (the selected track's). A row:
 * the track's cushion at the left; on its first line the engine's icon and the sound's name (MENU > LARGE: the name in M,
 * no icon), a MUTE badge at its right when muted; under it the 16 steps of the page of the track's pattern that plays
 * (stopped: the selected track's cursor page, the others' first): a note a bar (accented: taller, the accent), a TIE after
 * a note the bar carried on from the one before, DRUM hits a pad (two hits or more: two pads), an empty step or a REST a
 * stub (a TIE with nothing to carry: brighter); the step playing on a raised cell. LEN > 16: a pip per page right of the
 * steps (the page shown THEME). At the right the track's output meter. The selected track's row is the selection (THEME,
 * its ink INK, as a list's selected row); a muted track's steps DIM. Each row is its own canvas with its own signature
 * (ts.col, the MIXER's: the two never show together); a meter that moved alone redraws its slot only. LINE: the rows on
 * BG, 1 px rules between them */
#define TR_H 29                                      /* a row; rows TR_PITCH apart from Y_GRAPH, 3 .. 237 across */
#define TR_PITCH 31
#define TR_W 234
#define TR_NY(lg) ((lg) ? 2 : 4)                     /* the name line's capitals from row 4 (LARGE, M: 2) */
#define TR_SB 26                                     /* the steps: bars standing on row 25 */
#define TR_BW 9                                      /* a step's bar, 11 px apart, 4 more between groups of 4 */
#define TR_PX 216                                    /* the page pips */
#define TR_MX 226                                    /* the meter: 4 x 22 from row 4 */
#define TR_MY 4
#define TR_MH 22
static int32_t tr_bx(uint32_t i) { return 24 + (int32_t)i * 11 + (int32_t)(i / 4u) * 4; }
static void tr_meter_ex(int32_t x, int32_t y, int32_t w, int32_t h, uint32_t c, uint16_t slot, uint16_t fill, uint16_t under)
{
    int32_t m = ts.meter[c] * h / (TS_MH - 2);
    if (m > h) m = h;
    cv_rrect(x, y, w, h, w >= 6 ? 3 : 2, slot, under);
    if (m > 0)
        cv_rrect(x, y + h - m, w, m, m >= 4 ? 2 : 0, fill, slot);
}
static void home_track_row(uint32_t slot)
{
    uint32_t c = ui_bank_trk(slot);
    track_t *t = &trk[c];
    const step_t *s = seq_steps(t);
    uint32_t sel = c == song.sel, mute = t->p[P_MUTE] != 0, large = (ui_prefs & PREF_LARGE) != 0u, lit = (uint32_t)midi_lit(c);
#if FELUCCA_UNLEASHED
    uint32_t poff = (uint32_t)part_off(c);
    uint32_t gw = (ul_is_hd() && ul_lay.graph_w) ? ul_lay.graph_w : 240u;
    int32_t hd = (gw >= 360u);
    mute = mute || poff;
#else
    uint32_t poff = 0u, gw = 240u;
    int32_t hd = 0;
#endif
    uint32_t len = (uint32_t)clamp(t->p[P_SLEN], 1, NSTEP), np = (len + 15u) / 16u, pg, p0, ph, i, sig, carry = 0;
    uint32_t gh = graph_h(), pitch = gh >= 160u ? gh / 4u : TR_PITCH;
    int32_t rw = hd ? (int32_t)(gw - 12u) : TR_W;
    int32_t rh = hd ? (int32_t)(pitch > 10u ? pitch - 6u : 94u) : TR_H;
    int32_t y = (int32_t)graph_y() + (int32_t)slot * (int32_t)pitch + (int32_t)(pitch > (uint32_t)rh ? (pitch - (uint32_t)rh) / 2u : 0u);
    int32_t m, x, xr = hd ? (rw - 24) : 222, ch = (hd || large) ? AF_M_CAP_H : AF_S_CAP_H;
    int32_t mx = hd ? (rw - 14) : TR_MX, my = hd ? 10 : TR_MY, mw = hd ? 6 : 4, mh = hd ? (rh - 20) : TR_MH;
    uint16_t bg = (sel && !poff) ? T_THEME : T_SURF, half = ux_mix(T_THEME, T_INK, 35);
#if FELUCCA_UNLEASHED
    uint16_t tcol = T_TRK(c);
    uint16_t cn = (sel && !poff) ? (mute ? ux_mix(T_THEME, T_INK, 55) : T_INK) : mute ? T_DIM : tcol;   /* a note (T_TRK) */
#else
    uint16_t cn = (sel && !poff) ? (mute ? ux_mix(T_THEME, T_INK, 55) : T_INK) : mute ? T_DIM : T_THEME;   /* a note */
#endif
    uint16_t ca = (sel && !poff) || mute ? cn : T_ACCENT, cs = (sel && !poff) ? half : T_RAISE;   /* accented; a stub */
    uint16_t cp = (sel && !poff) ? ux_mix(T_THEME, T_INK, 20) : T_RAISE, cpl = (sel && !poff) ? T_INK : mute ? T_MID : T_TEXT;   /* playing */
    char b[UL_PNAME_MAX];
    pg = song.playing ? t->seq_idx / 16u : sel ? ui.cursor / 16u : 0u;
    if (pg >= np)
        pg = np - 1u;
    p0 = pg * 16u;
    ph = song.playing && !poff && t->seq_idx / 16u == pg ? t->seq_idx % 16u : 0xFFu;
    trk_short_name(c, b);
    m = mute ? 0 : meter_px(t->peak);
    t->peak = 0;
    if (m < ts.meter[slot] - 1)
        m = ts.meter[slot] - 1;                         /* (falls as the MIXER's) */
    sig = str_hash(1u + sel + mute * 2u + large * 4u + t->eng_req * 8u + poff * 64u + (uint32_t)hd * 128u, b) + steps_hash(t) * 31u + pg * 7919u +
          ph * 104729u + len * 1299709u + lit * 15485863u + c * 2654435761u;   /* (1.5.5: MIDI IN lights the cushion) */
    if (!ui.force && sig == ts.col[slot]) {
        if (m != ts.meter[slot]) {                      /* the meter alone: its slot */
            ts.meter[slot] = (uint8_t)m;
            cv_begin((uint32_t)mw, (uint32_t)mh, bg);
            tr_meter_ex(0, 0, mw, mh, slot, cs, (sel && !poff) ? T_INK : T_MID, bg);
            cv_blit((hd ? 6u : 3u) + (uint32_t)mx, (uint32_t)(y + my));
        }
        return;
    }
    ts.col[slot] = sig;
    ts.meter[slot] = (uint8_t)m;
    cv_begin((uint32_t)rw, (uint32_t)rh, T_BG);
    cv_rrect(0, 0, rw, rh, hd ? 6 : 5, bg, T_BG);
#if FELUCCA_UNLEASHED
    if (!sel && !mute) cv_rect(1, hd ? 8 : 4, hd ? 3 : 2, rh - (hd ? 16 : 8), tcol);
#endif
    cv_icon_mid(hd ? 10 : 4, hd ? 22 : (TR_H / 2), 16, trk_icon(c, 1), poff ? T_DIM : lit ? (sel ? half : T_ACCENT) : sel ? T_INK : mute ? T_DIM : T_MID, bg);
    if (poff) {
        int32_t ny = hd ? 12 : TR_NY(large);
        xr -= hd ? 36 : 25;
        cv_rrect(xr, ny + (ch - (hd ? 16 : 11)) / 2, hd ? 36 : 25, hd ? 16 : 11, 3, T_RAISE, bg);
        cv_text_in(xr, ny + (ch - (hd ? 16 : 11)) / 2, hd ? 36 : 25, &AF_S, "OFF", T_DIM, T_RAISE);
        xr -= 8;
    } else if (mute) {                               /* MUTE: its badge at the name line's end */
        int32_t ny = hd ? 12 : TR_NY(large);
        xr -= kc_w(KC_MUTE);
        GFX_HOOK_ALIGN(0, ny, 0, ny + ch, AL_V, "tracks row badge on the name's line");
        cv_keycap(xr, ny + (ch - KC_H) / 2, KC_MUTE, sel ? T_INK : T_KEY, sel ? T_THEME : T_INK, bg);
        xr -= 8;
    }
    x = hd ? 34 : 24;
    if (FELUCCA_ICONS && (hd || !large)) {           /* the engine's icon on the name's capitals */
        uint32_t ei = engine_icon(ENGINES[t->eng_req % NENGINES]->name);
        int32_t ny = hd ? 14 : TR_NY(large);
        if (ei != ICON_NONE)
            GFX_HOOK_ALIGN(0, ny, 0, ny + ch, AL_V, "tracks row icon on the name's line");
        x += cv_icon_in(x, ny, 0, ch, 12, ei, sel ? T_INK : T_MID, bg) + (hd ? 7 : 5);
    }
    {
        int32_t ny = hd ? 14 : TR_NY(large);
        const aafont_t *fn = (hd || large) ? &AF_M : &AF_S;
        int32_t cy_off = (hd || large) ? AF_M_CAP_Y : AF_S_CAP_Y;
        cv_free_text(x, ny - cy_off, fn, b, sel ? T_INK : mute ? T_DIM : T_TEXT, bg, xr - x);
    }
    for (i = p0; i-- > 0u;)                          /* a TIE at the page's start: carried from a note before it? */
        if (s[i].time != ST_TIE) {
            carry = s[i].time == ST_NOTE && s[i].n;
            break;
        }
    {
        int32_t sb = hd ? (rh - 14) : TR_SB;
        int32_t bw = hd ? 17 : TR_BW;
        for (i = 0; i < 16u && p0 + i < len; i++) {
            const step_t *st = &s[p0 + i];
            int32_t bx = hd ? (14 + (int32_t)i * 20 + (int32_t)(i / 4u) * 5) : tr_bx(i);
            uint16_t under = i == ph ? cp : bg;
            if (i == ph)                             /* the step playing: a raised cell */
                cv_rrect(bx - 2, hd ? (sb - 32) : 15, bw + 4, hd ? 36 : 13, 3, cp, bg);
            if (st->time == ST_TIE && carry) {       /* carried on: joined to the bar before */
                int32_t th = hd ? 16 : 7;
                int32_t x0 = i ? (hd ? (14 + (int32_t)(i - 1u) * 20 + (int32_t)((i - 1u) / 4u) * 5) + bw : tr_bx(i - 1u) + TR_BW) : bx - 2;
                cv_rect(x0, sb - th, bx + 2 - x0, th, i == ph ? cpl : cn);
                cv_rrect(bx, sb - th, bw, th, 2, i == ph ? cpl : cn, under);
            } else if (st->time == ST_NOTE && st->n) { /* notes: a bar, accented taller */
                int acc = (st->flags & SF_ACCENT) != 0u;
                int32_t nh = hd ? (acc ? 26 : 18) : (acc ? 10 : 7);
                cv_rrect(bx, sb - nh, bw, nh, 2, i == ph ? cpl : acc ? ca : cn, under);
                carry = 1;
                continue;
            } else if (st->time == ST_NOTE && st->hit) { /* DRUM hits: a pad, two for two hits or more */
                uint16_t pc = i == ph ? cpl : (st->acc & st->hit) ? ca : cn;
                int32_t dh = hd ? 9 : 4, gap = hd ? 12 : 5;
                cv_rrect(bx, sb - dh, bw, dh, 2, pc, under);
                if (st->hit & (st->hit - 1u))
                    cv_rrect(bx, sb - dh - gap, bw, dh, 2, pc, under);
            } else {                                 /* empty, a REST, a TIE carrying nothing */
                cv_rect(bx, sb - (hd ? 4 : 2), bw, hd ? 4 : 2, i == ph ? (sel ? T_INK : T_MID) : st->time == ST_TIE ? (sel ? T_INK : T_MID) : cs);
            }
            carry = st->time == ST_TIE && carry;
        }
        if (np > 1u) {                               /* LEN > 16: the pages, clamped to visible max (1024-step safe) */
            int32_t px = hd ? (mx - 9) : TR_PX;
            uint32_t vis_np = (np > 8u) ? 8u : np;
            uint32_t base_pg = (np > 8u) ? (pg / 8u) * 8u : 0u;
            for (i = 0; i < vis_np && (base_pg + i) < np; i++)
                cv_rect(px, sb - (hd ? 5 : 3) * (int32_t)(vis_np - i) + 1, hd ? 5 : 3, hd ? 3 : 2,
                        (base_pg + i) == pg ? (sel ? T_INK : T_THEME) : cs);
        }
    }
    tr_meter_ex(mx, my, mw, mh, slot, cs, sel ? T_INK : T_MID, bg);
    cv_blit(UIG_GX + (hd ? 6u : 3u), (uint32_t)y);
}
static void draw_home_tracks(void)
{
    uint32_t c, gy = graph_y(), gh = graph_h(), pitch = gh >= 160u ? gh / 4u : TR_PITCH;
#if FELUCCA_UNLEASHED
    uint32_t gw = (ul_is_hd() && ul_lay.graph_w) ? ul_lay.graph_w : 240u;
#else
    uint32_t gw = 240u;
#endif
    uint32_t rw = gw >= 360u ? (gw - 12u) : TR_W;
    if (ui.force) {                                  /* the BG round the rows only, they cover the rest (#181) */
        lcd_fill(UIG_GX, gy, gw, gh, T_BG);
        for (c = 0; c < 4u; c++)
            ts.meter[c] = 0;
        for (c = 1; c < 4u; c++) {                   /* the rows between two rows; LINE: a rule */
            uint32_t y = gy + c * pitch - 2u;
            if (ux.style) {
                lcd_fill(UIG_GX + (gw >= 360u ? 6u : 3u), y, rw, 1, T_RULE);
                GFX_HOOK_RULE(UIG_GX + (gw >= 360u ? 6u : 3u), y, rw, 1);
            }
        }
    }
    for (c = 0; c < 4u; c++)
        home_track_row(c);
}
#if FELUCCA_UNLEASHED
static void graph_clock(uint16_t col)
{
    int32_t h = (int32_t)graph_h(), pw = (int32_t)(cv_w ? cv_w : 240u);
    int32_t hd = (pw >= 340 && h >= 240);
    int32_t bpm = clamp(song.g[G_BPM], 40, 240), swg = song.g[G_SWING];
    uint32_t clk = (uint32_t)song.g[G_CLOCK] % 3u;
    uint32_t bs = beat_samples();
    uint32_t q10, bn, ph_turn;
    int32_t cx = pw / 2, py, arm_len, bx, by, ang_q15, pulse_r, i;
    char s[28];
    if (!bs) bs = (uint32_t)FS * 60u / (uint32_t)bpm;
    if (song.playing || seq_counting()) {
        q10 = bs ? (beat_pos * 1024u) / bs : 0u;
        if (q10 > 1023u) q10 = 1023u;
        bn = seq_counting() ? ((cin_total - cin_left) & 3u) : (beat_n & 3u);
    } else {
        uint32_t beat_ms = 60000u / (uint32_t)bpm;
        uint32_t tot = beat_ms ? (fm1_ms / beat_ms) : 0u;
        q10 = beat_ms ? ((fm1_ms % beat_ms) * 1024u) / beat_ms : 0u;
        bn = tot & 3u;
    }
    /* Smooth 2-beat pendulum: swings -1..+1 on even beat, +1..-1 on odd beat */
    ph_turn = ((bn & 1u) ? (1024u + q10) : q10) << 21;   /* 0..2047 -> 0..2^32 */
    ang_q15 = sine_i(ph_turn + 0x40000000u);              /* cos: +32767 at beat 0, -32767 at beat 1 */

    /* Header line inside panel */
    {
        int32_t cw = hd ? 96 : 58, ry = hd ? 12 : 6, rh = hd ? 26 : 16;
        int32_t st_w = hd ? 100 : 58, st_x = pw - (hd ? 12 : 10) - st_w;
        cv_rrect(hd ? 12 : 10, ry, cw, rh, 4, clk ? T_ACCENT : T_RAISE, T_SURF);
        cv_text_in(hd ? 12 : 10, ry + (rh - AF_S.h) / 2, cw, &AF_S,
                   clk == 0u ? "INT CLK" : clk == 1u ? "USB CLK" : "TRS CLK",
                   clk ? T_INK : T_THEME, clk ? T_ACCENT : T_RAISE);
        if (swg != 50 || hd) {
            str_cpy(s, "SWG ", sizeof s);
            fmt_int(s + 4, swg);
            str_cpy(s + str_len(s), "%", 2);
            cv_text_in((hd ? 12 : 10) + cw + 8, ry + (rh - AF_S.h) / 2,
                       st_x - ((hd ? 12 : 10) + cw + 12), &AF_S, s, T_MID, T_SURF);
        }
        cv_rrect(st_x, ry, st_w, rh, 4, song.playing ? col : T_RAISE, T_SURF);
        cv_text_in(st_x, ry + (rh - AF_S.h) / 2, st_w, &AF_S,
                   song.playing ? "RUNNING" : "IDLE", song.playing ? T_INK : T_MID,
                   song.playing ? col : T_RAISE);
    }

    /* Pendulum pivot, arc ticks, expanding beat pulse, and swinging arm */
    py = hd ? (h - 118) : (h >= 200 ? 164 : (h - 46));
    arm_len = hd ? clamp(h - 196, 90, 210) : (h >= 200 ? 104 : (h - 72));
    if (arm_len < 36) arm_len = 36;
    {
        int32_t pcx = cx, pcy = py - (arm_len * 55) / 100;
        uint16_t pcol = (bn == 0u) ? T_ACCENT : col;
        /* Expanding beat pulse ring */
        pulse_r = (hd ? 22 : 14) + (int32_t)((q10 * (uint32_t)(arm_len * 42 / 100)) >> 10);
        {
            uint16_t rcol = ux_mix(pcol, T_SURF, (int32_t)(q10 * 90u / 1024u));
            int32_t prev_x = 0, prev_y = 0;
            for (i = 0; i <= 32; i++) {
                uint32_t th = (uint32_t)i << 27;
                int32_t rx = pcx + ((sine_i(th + 0x40000000u) * pulse_r) >> 15);
                int32_t ry = pcy + ((sine_i(th) * pulse_r) >> 15);
                if (i > 0)
                    cv_line(prev_x, prev_y, rx, ry, rcol);
                prev_x = rx;
                prev_y = ry;
            }
        }
        /* Pendulum swing arc & ticks */
        for (i = -4; i <= 4; i++) {
            int32_t s_a = (i * 15000) / 4;
            int32_t c_a = 32767 - ((s_a * s_a) >> 16);
            int32_t tx0 = cx + ((s_a * (arm_len - (hd ? 6 : 4))) >> 15);
            int32_t ty0 = py - ((c_a * (arm_len - (hd ? 6 : 4))) >> 15);
            int32_t tx1 = cx + ((s_a * (arm_len + (hd ? 6 : 4))) >> 15);
            int32_t ty1 = py - ((c_a * (arm_len + (hd ? 6 : 4))) >> 15);
            cv_line_t(tx0, ty0, tx1, ty1, (i == -4 || i == 0 || i == 4) ? T_MID : T_RAISE, hd ? 2 : 1);
        }
        /* Arm position (max ~35 deg = sin ~0.57 -> 18800 Q15) */
        {
            int32_t sin_a = (ang_q15 * 18800) >> 15;
            int32_t cos_a = 32767 - ((sin_a * sin_a) >> 16);
            int32_t flash = q10 < 180u ? 1 : 0;
            int32_t bob_r = flash ? (hd ? 13 : 9) : (hd ? 10 : 7);
            bx = cx + ((sin_a * arm_len) >> 15);
            by = py - ((cos_a * arm_len) >> 15);
            cv_line_t(cx, py, bx, by, flash ? pcol : T_TEXT, hd ? 3 : 2);
            cv_rrect(cx - (hd ? 6 : 4), py - (hd ? 6 : 4), hd ? 12 : 8, hd ? 12 : 8, hd ? 6 : 4, T_MID, T_SURF);
            cv_rrect(bx - bob_r, by - bob_r, bob_r * 2, bob_r * 2, bob_r, flash ? pcol : col, T_SURF);
            cv_rrect(bx - 3, by - 3, 6, 6, 3, T_INK, flash ? pcol : col);
        }
    }

    /* 4 Beat Pips */
    {
        int32_t by0 = py + (hd ? 18 : 12);
        int32_t pip_w = hd ? 52 : 28, pip_g = hd ? 12 : 8, pip_h = hd ? 28 : 16;
        int32_t tot_w = 4 * pip_w + 3 * pip_g;
        int32_t x_start = cx - tot_w / 2;
        for (i = 0; i < 4; i++) {
            int32_t px0 = x_start + i * (pip_w + pip_g);
            int on = (uint32_t)i == bn;
            uint16_t fill = on ? (i == 0 ? T_ACCENT : col) : T_RAISE;
            char bd[2] = {(char)('1' + i), 0};
            cv_rrect(px0, by0, pip_w, pip_h, 4, fill, T_SURF);
            cv_text_in(px0, by0 + (pip_h - (hd ? AF_M.h : AF_S.h)) / 2, pip_w, hd ? &AF_M : &AF_S,
                       bd, on ? T_INK : T_DIM, fill);
        }
    }

    /* BPM readout */
    if (h >= 200) {
        fmt_int(s, bpm);
        str_cpy(s + str_len(s), " BPM", sizeof s - str_len(s));
        cv_text_in(12, h - (hd ? 42 : 26), pw - 24, &AF_M, s, song.playing ? T_TEXT : T_THEME, T_SURF);
    }
}

static void graph_xyz(uint16_t col)
{
    uint32_t ti = song.sel % NTRK;
    const ul_xyz_trk_t *xc = &ul_xyz_cfg[ti];
    uint16_t tc = T_TRK(ti);
    int32_t h = (int32_t)graph_h(), pw_cv = (int32_t)(cv_w ? cv_w : 240u);
    int32_t hd = (pw_cv >= 340 && h >= 240);
    int32_t px0 = 16, py0 = hd ? 44 : 26, pw = pw_cv - 32, ph = h - py0 - (hd ? 36 : 26);
    int32_t cx, cy, r = (hd ? 7 : 5) + ((int32_t)xc->z * (hd ? 15 : 11) / 127);
    int32_t hx = pw_cv - (hd ? 84 : 66), hw = hd ? 72 : 54;
    char info[32];
    (void)col;
    if (ph < 64) ph = 64;
    cx = px0 + ((int32_t)(xc->x_off + 64) * pw) / 127;
    cy = py0 + ph - (((int32_t)(xc->y_off + 64) * ph) / 127);
    cv_text_on(14, hd ? 12 : 7, hd ? &AF_M : &AF_S, xc->hold ? "XYZ PAD [HOLD]" : "XYZ PAD [SPRING]",
               xc->hold ? T_ACCENT : tc, T_SURF);
    /* On-screen HOLD toggle button */
    cv_rrect(hx, hd ? 10 : 4, hw, hd ? 26 : 18, 4, xc->hold ? T_ACCENT : T_RAISE, T_SURF);
    cv_text_in(hx, hd ? 13 : 7, hw, &AF_S, "HOLD", xc->hold ? T_INK : T_TEXT, xc->hold ? T_ACCENT : T_RAISE);

    cv_frame(px0, py0, pw, ph, T_DIM);
    cv_line(px0 + pw / 2, py0, px0 + pw / 2, py0 + ph, T_RAISE);
    cv_line(px0, py0 + ph / 2, px0 + pw, py0 + ph / 2, T_RAISE);
    cv_rrect(px0 + pw / 2 - 2, py0 + ph / 2 - 2, 4, 4, 2, T_DIM, T_SURF);
    cv_line(cx, py0, cx, py0 + ph, tc);
    cv_line(px0, cy, px0 + pw, cy, tc);
    cv_rrect(cx - r, cy - r, r * 2, r * 2, r, xc->hold ? T_ACCENT : tc, T_SURF);
    cv_rrect(cx - 2, cy - 2, 4, 4, 2, T_INK, xc->hold ? T_ACCENT : tc);

    /* Bottom telemetry */
    str_cpy(info, "X:", sizeof info);
    duell_fmt_signed(info + str_len(info), xc->x_off);
    str_cpy(info + str_len(info), "  Y:", sizeof info - str_len(info));
    duell_fmt_signed(info + str_len(info), xc->y_off);
    str_cpy(info + str_len(info), "  Z:", sizeof info - str_len(info));
    fmt_int(info + str_len(info), xc->z);
    cv_text_on(16, h - (hd ? 28 : 19), &AF_S, info, T_MID, T_SURF);
    cv_text_r(pw_cv - 16, h - (hd ? 28 : 19), &AF_S, "[EDIT] HOLD", T_DIM, T_SURF);
}
#endif
/* oscilloscope of the output, triggered on a rising zero crossing: a RAISE centre line, the trace 2 px (in silence
 * a flat line on it; MENU > SCREEN OFF keeps it from staying on the panel for hours) */
#if FELUCCA_UNLEASHED
static void draw_home_transport_bar_hd(int32_t x, int32_t y, int32_t w)
{
    const track_t *t = TSEL;
    uint32_t len = seq_eff_len(t);
    uint32_t ph = (uint32_t)(t->seq_idx % len);
    uint32_t bar = (ph / 16u) + 1u;
    uint32_t beat = ((ph % 16u) / 4u) + 1u;
    uint32_t sub = (ph % 4u) + 1u;
    uint32_t pg = (ph / 16u) + 1u;
    uint32_t npg = (len + 15u) / 16u;
    int32_t bh = 42, fill_w;
    uint16_t st_col = (((song.rec >> song.sel) & 1u) && song.playing) ? T_REC : (song.paused ? T_WARN : T_ACCENT);
    const char *st_lbl = (((song.rec >> song.sel) & 1u) && song.playing) ? "REC" : (song.paused ? "PAUSE" : "PLAY");
    char mid[40], rt[24];
    cv_rrect(x, y, w, bh, 6, T_BG, T_SURF);
    cv_frame(x, y, w, bh, T_RAISE);
    cv_rrect(x + 8, y + 7, 56, 20, 4, st_col, T_BG);
    cv_text_in(x + 8, y + 7 + CAP_IN(S, 20), 56, &AF_S, st_lbl, T_INK, st_col);
    str_cpy(mid, "ST ", sizeof mid);
    fmt_int(mid + str_len(mid), (int32_t)ph + 1);
    str_cpy(mid + str_len(mid), "/", sizeof mid - str_len(mid));
    fmt_int(mid + str_len(mid), (int32_t)len);
    str_cpy(mid + str_len(mid), "   B", sizeof mid - str_len(mid));
    fmt_int(mid + str_len(mid), (int32_t)bar);
    str_cpy(mid + str_len(mid), ":", sizeof mid - str_len(mid));
    fmt_int(mid + str_len(mid), (int32_t)beat);
    str_cpy(mid + str_len(mid), ".", sizeof mid - str_len(mid));
    fmt_int(mid + str_len(mid), (int32_t)sub);
    cv_text_on(x + 74, y + 9, &AF_S, mid, T_TEXT, T_BG);
    if (ul_phr_prev.active) {
        str_cpy(rt, "PREVIEW", sizeof rt);
        cv_text_r(x + w - 10, y + 9, &AF_S, rt, T_ACCENT, T_BG);
    } else {
        str_cpy(rt, "PG ", sizeof rt);
        fmt_int(rt + str_len(rt), (int32_t)pg);
        str_cpy(rt + str_len(rt), "/", sizeof rt - str_len(rt));
        fmt_int(rt + str_len(rt), (int32_t)npg);
        cv_text_r(x + w - 10, y + 9, &AF_S, rt, T_MID, T_BG);
    }
    /* Beat-ticked progress bar along the bottom edge */
    {
        int32_t bx = x + 8, bw = w - 16, by = y + 32;
        cv_rrect(bx, by, bw, 5, 2, T_SURF, T_BG);
        fill_w = (int32_t)(((ph + 1u) * (uint32_t)bw) / len);
        if (fill_w > 0)
            cv_rrect(bx, by, fill_w < 4 ? 4 : fill_w, 5, 2, st_col, T_SURF);
        {
            uint32_t tk;
            for (tk = 4u; tk < len; tk += 4u) {
                if (len > 64u && (tk % 16u)) continue;
                int32_t tx = bx + (int32_t)((tk * (uint32_t)bw) / len);
                cv_rect(tx, by, 1, 5, T_BG);
            }
        }
    }
}
#endif

static void graph_scope(uint16_t c)
{
    static int16_t snap[SCOPE_N] __attribute__((section(".pool")));
    uint32_t w = scope_w, i, trig = 0;
    int32_t hd = (cv_w >= 360u && strip_kind() == SK_NONE);
    int32_t gh_s = (int32_t)(strip_kind() != SK_NONE ? cv_h : graph_h());
    int32_t px0 = hd ? 18 : PANEL_X0, pw = hd ? ((int32_t)cv_w - 36) : PANEL_W;
    int32_t top = hd ? 44 : 4, bot = hd ? (gh_s - 40) : (gh_s - 4);
    int32_t cy = hd ? ((top + bot) / 2) : (gh_s / 2), py = cy, x, peak = 1500;
    int32_t a = hd ? ((bot - top) * 42 / 100) : (gh_s == H_GRAPH ? 46 : cy - 6);   /* (LARGE: the strip) */
    uint32_t span = (SCOPE_N >= 512u ? 256u : (SCOPE_N / 2u));
    int32_t peak_raw = 0;
    for (i = 0; i < SCOPE_N; i++) {
        int32_t av;
        snap[i] = scope_buf[(w + i) & (SCOPE_N - 1u)];
        av = snap[i] < 0 ? -snap[i] : snap[i];
        if (av > peak_raw) peak_raw = av;
        if (av > peak) peak = av;
    }
    for (i = 1; i < SCOPE_N - span; i++)
        if (snap[i - 1] < 0 && snap[i] >= 0) {
            trig = i;
            break;
        }
    if (hd) {
        char tb[UL_PNAME_MAX], fb[40];
        const track_t *t = TSEL;
        int32_t act_v = 0;
        uint32_t vi;
        for (vi = 0u; vi < NVOICE; vi++) if (t->v[vi].active) act_v++;
        trk_short_name(song.sel % NTRK, tb);
        cv_text_on(18, 12, &AF_M, (ul_home_scope_mode == 1u) ? "FFT SPECTRUM" : "OUTPUT SCOPE", T_THEME, T_SURF);
        cv_text_r((int32_t)cv_w - 18, 14, &AF_S,
                  ui.home ? "TAP: SCOPE|FFT|3D" : ENGINES[t->eng_req % NENGINES]->name,
                  T_MID, T_SURF);
        cv_rrect(14, top, (int32_t)cv_w - 28, bot - top, 6, T_BG, T_SURF);
        cv_rect(px0, top + (bot - top) / 4, pw, 1, ux_mix(T_BG, T_RAISE, 38));
        cv_rect(px0, top + 3 * (bot - top) / 4, pw, 1, ux_mix(T_BG, T_RAISE, 38));
        cv_rect(px0 + pw / 2, top + 6, 1, bot - top - 12, ux_mix(T_BG, T_RAISE, 42));
        if (ui.home && ul_home_scope_mode == 1u) {
            uint32_t bars = 24u, bi;
            int32_t bw = (pw - (int32_t)bars) / (int32_t)bars;
            if (bw < 2) bw = 2;
            for (bi = 0u; bi < bars; bi++) {
                uint32_t src_b = (bi * (uint32_t)UL_FFT_BARS) / bars;
                int32_t lv = (int32_t)ul_fft_get_bar(src_b);
                int32_t bh = clamp(lv * (bot - top - 14) / 127, 2, bot - top - 14);
                int32_t bx = px0 + (int32_t)bi * (bw + 1);
                cv_rect(bx, bot - 4 - bh, bw, bh, c);
            }
        } else {
            cv_rect(px0, cy, pw, 1, T_RAISE);
            for (x = 0; x < pw; x++) {
                uint32_t idx = trig + ((uint32_t)x * span) / (uint32_t)pw;
                int32_t y;
                if (idx >= SCOPE_N) idx = SCOPE_N - 1u;
                y = clamp(cy - snap[idx] * a / peak, top + 3, bot - 3);
                if (x)
                    cv_line_t(px0 - 1 + x, py, px0 + x, y, c, 2);
                py = y;
            }
        }
        str_cpy(fb, "PEAK ", sizeof fb);
        fmt_int(fb + str_len(fb), peak_raw * 100 / 32767);
        str_cpy(fb + str_len(fb), "%   |   VOICES ", sizeof fb - str_len(fb));
        fmt_int(fb + str_len(fb), act_v);
        cv_text_on(18, gh_s - 28, &AF_S, fb, T_MID, T_SURF);
        cv_free_text((int32_t)cv_w / 2, gh_s - 28, &AF_S, tb, T_TEXT, T_SURF, (int32_t)cv_w / 2 - 18);
#if FELUCCA_UNLEASHED
        if (ui.home && (song.playing || song.paused) && gh_s >= 180)
            draw_home_transport_bar_hd(14, gh_s - 76, (int32_t)cv_w - 28);
#endif
        return;
    }
    cv_rect(PANEL_X0, cy, PANEL_W, 1, T_RAISE);
    for (x = 0; x < PANEL_W; x++) {
        int32_t y = cy - snap[trig + (uint32_t)x] * a / peak;    /* auto-scaled */
        if (x)
            cv_line_t(PANEL_X0 - 1 + x, py, PANEL_X0 + x, y, c, 2);
        py = y;
    }
}

/* SONG is a playing order of the four stored project patterns. Letters match
 * PROJECT A..D; loading a project still restores its sound, SONG borrows steps. */
/* SONG as a timeline (song_layout), four tall lanes (T1 at the top, each led by its track's cushion, the selected
 * lane's the accent's) over a thin bar ruler: in a lane, the sections that play the same slot one after the other
 * make one block (RAISE, the slot's letter top-left; a slot not saved only outlined, DIM). In a block the picture of
 * the track's pattern in that slot (project.c proj_density, read with the slot: graph_pden): a bar a cell, as tall as
 * the cell is busy (a mean over its steps: rests 0, ties 1, notes / hits 2, accents 3; an empty cell a faint
 * baseline), the pattern looped over the section as it plays and a notch between the section's passes (its REPS). A
 * silent section ("-") is an empty lane with a faint line. The sections' boundaries are faint lines across the lanes
 * (seen between the blocks). The cell selected (KNOB 1 the section, KNOB 2 the lane) is THEME, its bars and letter
 * INK (a slot not saved: outlined THEME 2 px; "-": a THEME outline in the gap); + ADD's slot dashed after the last
 * section. Playing: the playhead across the lanes down to the ruler (ACCENT; INK on THEME), the playing section's
 * blocks filled up to it (RAISE -> ACCENT). The ruler: a tick a bar, longer every 4 with the bar's number. Under it
 * one line (M: the selected cell's detail): the selected cell's project name (NOT SAVED, SILENT; on + ADD the hint, S as
 * every key hint) and, right, the song's length in bars where it fits. MENU > LARGE: the letters in M too (the ruler's
 * numbers stay S) */
#define SG_PAD (sg_is_hd() ? 4 : 3)                     /* a block's inner margin: the letter's, the picture's */
#define SG_PH (SG_LH - 2 * SG_PAD)                     /* the picture's height */
#define SG_TX (sg_is_hd() ? 10 : 5)                    /* the lanes' cushions */
#define SG_IY (sg_is_hd() ? ((int32_t)graph_h() - 10) : (NTRK > 4 ? (SG_RY + 30) : 119)) /* bottom caption line */
static void sg_dash(int32_t bx, int32_t bw, int32_t lo, int32_t hi, uint16_t c)   /* + ADD: dashed, clipped lo .. hi */
{
    int32_t k;
    for (k = 0; k < bw; k++)
        if (!((k >> 1) & 1) && bx + k >= lo && bx + k < hi) {
            cv_rect(bx + k, SG_Y, 1, 1, c);
            cv_rect(bx + k, SG_Y + SG_H - 1, 1, 1, c);
        }
    for (k = 0; k < SG_H; k++)
        if (!((k >> 1) & 1)) {
            if (bx >= lo) cv_rect(bx, SG_Y + k, 1, 1, c);
            if (bx + bw <= hi) cv_rect(bx + bw - 1, SG_Y + k, 1, 1, c);
        }
}
/* an outline of w x h at x, y, n px thick, clipped to lo .. hi (its ends only where not clipped) */
#if FELUCCA_UNLEASHED
static void graph_morph_pane(int32_t px, int32_t pw, int32_t oy, int32_t gh_cur, uint16_t bg, uint16_t col)
{
    static int16_t shown[6];
    const engine_t *e = ENGINES[TSEL->eng_req % NENGINES];
    uint32_t eng = TSEL->eng_req % NENGINES, k;
    int32_t x, on = ui.mph_trk && ui.mph_pos;
    int32_t hd = (pw >= 340 && gh_cur >= 240);
    int32_t bar_h = hd ? 200 : (gh_cur >= 200 ? 72 : 30);
    int32_t bar_y = oy + (hd ? 72 : (gh_cur >= 200 ? 48 : 34));
    int32_t pad = hd ? 16 : 8;
    int32_t sl_w = pw - pad * 2 - 8;
    int32_t cw = (pw - (hd ? 32 : 16) - 5 * (hd ? 12 : 8)) / 6;
    int32_t cg = hd ? 12 : 8;
    int32_t x_start = px + (pw - (6 * cw + 5 * cg)) / 2;
    char nm[14];
    cv_text_on(px + (hd ? 14 : 6), oy, hd ? &AF_M : &AF_S, "A", mph_a_locked ? T_ACCENT : T_MID, bg);
    mph_a_label(nm);
    cv_text_on(px + (hd ? 36 : 18), oy, hd ? &AF_M : &AF_S, nm, mph_a_locked ? T_ACCENT : T_TEXT, bg);
    cv_text_in(px + (hd ? 92 : 60), oy + (hd ? 4 : 0), pw - (hd ? 184 : 120), &AF_S, e->name, T_DIM, bg);
    mph_label(nm, mph_b_norm(eng, ui.mph_b));
    cv_text_r(px + pw - (hd ? 36 : 32), oy, hd ? &AF_M : &AF_S, nm, col, bg);
    cv_text_on(px + pw - (hd ? 28 : 28), oy, hd ? &AF_M : &AF_S, "B", T_MID, bg);
    cv_rrect(px + pad, oy + (hd ? 34 : 21), pw - pad * 2, hd ? 5 : 3, 2, T_RAISE, bg);
    x = px + pad + sl_w * (int32_t)ui.mph_pos / 100;
    cv_rrect(x, oy + (hd ? 27 : 16), hd ? 12 : 8, hd ? 19 : 13, 3, col, bg);
    for (k = 0; k < 6u; k++) {
        static const uint8_t P6ID[6] = {P_E0 + 4, P_E0 + 5, P_E0 + 7, P_E0 + 6, P_FM2_ATK, P_FM3_ATK};
        uint32_t pid = eng == ENGI_P600 ? P6ID[k] : (k < 4u ? e->knob[k] : (k == 4u ? P_ATK : P_REL));
        const param_desc_t *d = track_desc(TSEL, pid);
        int32_t span = d->max - d->min ? d->max - d->min : 1;
        int32_t x0 = x_start + (int32_t)k * (cw + cg), h;
        int32_t want = (TSEL->p[pid] - d->min) * bar_h / span;
        shown[k] = (int16_t)(shown[k] + (want - shown[k] + (want > shown[k] ? 2 : -2)) / 3);
        if ((want - shown[k]) * (want - shown[k]) < 4)
            shown[k] = (int16_t)want;
        cv_rrect(x0, bar_y, cw, bar_h, 4, T_RAISE, bg);
        h = clamp(shown[k], 0, bar_h);
        if (h > 0)
            cv_rrect(x0, bar_y + bar_h - h, cw, h, 4, col, T_RAISE);
        if (on) {
            int32_t ya = clamp((mph_a[pid] - d->min) * bar_h / span, 0, bar_h);
            int32_t yb = clamp((mph_bp[pid] - d->min) * bar_h / span, 0, bar_h);
            cv_rect(x0 - 2, bar_y + bar_h - ya, cw + 4, 2, T_TEXT);
            cv_rect(x0 - 2, bar_y + bar_h - yb, cw + 4, 2, T_ACCENT);
        }
        cv_text_in(x0 - 2, bar_y + bar_h + (hd ? 10 : 4), cw + 4, &AF_S, d->label ? d->label : "", T_MID, bg);
    }
    if (hd) {
        cv_text_on(px + 14, oy + gh_cur - 64, &AF_S, "[EDIT] LOCK SNAP A", T_MID, bg);
        cv_text_on(px + 14, oy + gh_cur - 38, &AF_S, "[OCT+] MUTATE NOW", T_ACCENT, bg);
    } else if (gh_cur >= 200) {
        cv_text_on(px + 8, gh_cur - 32, &AF_S, "[EDIT] LOCK SNAP A", T_MID, bg);
        cv_text_on(px + 8, gh_cur - 18, &AF_S, "[OCT+] MUTATE NOW", T_ACCENT, bg);
    }
}
static void graph_morph(int32_t oy, uint16_t bg, uint16_t col)
{
    int32_t pw = (int32_t)(cv_w ? cv_w : 240u);
    graph_morph_pane(0, pw, oy, (int32_t)graph_h(), bg, col);
}
#endif

static void sg_frame(int32_t bx, int32_t bw, int32_t y, int32_t h, uint32_t n, int32_t lo, int32_t hi, uint16_t c)
{
    int32_t x0 = bx > lo ? bx : lo, x1 = bx + bw < hi ? bx + bw : hi;
    uint32_t k;
    if (x1 <= x0)
        return;
    for (k = 0; k < n; k++) {
        cv_rect(x0, y + (int32_t)k, x1 - x0, 1, c);
        cv_rect(x0, y + h - 1 - (int32_t)k, x1 - x0, 1, c);
        if (x0 == bx) cv_rect(bx + (int32_t)k, y, 1, h, c);
        if (x1 == bx + bw) cv_rect(bx + bw - 1 - (int32_t)k, y, 1, h, c);
    }
}
/* one lane's drawing state: the screen spans of the cell selected and of the playing section's part played */
typedef struct { int32_t c0, c1, p0, p1; uint16_t pf; } sg_fill_t;
static uint16_t sg_fill_at(const sg_fill_t *F, int32_t x)   /* the block's fill under column x */
{
    return x >= F->c0 && x < F->c1 ? T_THEME : x >= F->p0 && x < F->p1 ? F->pf : T_RAISE;
}
/* the slot's letter at x (MENU > LARGE: M), its capitals SG_PAD under the lane's top; 0: no room before x1 */
static int32_t sg_letter(int32_t x, int32_t x1, int32_t y, uint32_t s, uint16_t ink, uint16_t bg)
{
    const aafont_t *f = (ui_prefs & PREF_LARGE) ? &AF_M : &AF_S;
    char a[2] = {(char)('A' + s), 0};
    int32_t w = text_w(f, a);
    if (x + w + SG_PAD > x1)
        return 0;
    cv_text_on(x, y + SG_PAD - (f == &AF_M ? AF_M_CAP_Y : AF_S_CAP_Y), f, a, ink, bg);
    return w;
}
/* the picture of slot s's track k over sections i .. j - 1 (columns x0 .. x1 on screen), but for the letters'
 * columns (skip0 .. skip1, skip2 .. skip3) */
static void sg_picture(const song_lay_t *L, int32_t off, uint32_t k, uint32_t i, uint32_t j, uint32_t s, int32_t x0,
                       int32_t x1, const sg_fill_t *F, const int32_t *skip)
{
    int32_t y = SG_LY(k), yb = y + SG_PAD + SG_PH, x;
    uint32_t q, plen = graph_plen[s % PROJ_SLOTS][k], n = graph_pcell[s % PROJ_SLOTS][k], den = graph_pden[s % PROJ_SLOTS][k];
    if (!plen || !n)
        return;
    for (q = i; q < j; q++) {
        int32_t sx = SG_X0 + L->x[q] - off, wt = L->x[q + 1u] - L->x[q] - SG_GAP, a, b;
        uint32_t reps = chain_config.row[q].repeat ? chain_config.row[q].repeat : 1u, unit = song_unit(&chain_config.row[q]);
        uint32_t tot = reps * unit, pc = 0xFFFFFFFFu, pl = 0xFFFFFFFFu, pp = 0xFFFFFFFFu, gaps, notch;
        if (wt < 1)
            continue;
        a = sx > x0 ? sx : x0;
        b = q + 1u == j ? sx + wt : sx + wt + SG_GAP;  /* (inside a run: on to the next section) */
        b = b < x1 ? b : x1;
        gaps = sg_muldiv((uint32_t)wt, plen, tot * n) >= 3u;   /* a cell 3 px or more: a gap between two */
        notch = reps > 1u && (uint32_t)wt / reps >= 4u;        /* the passes far enough apart: a notch between */
        for (x = sx; x < b; x++) {
            uint32_t r = (uint32_t)(x - sx), u = sg_muldiv(r < (uint32_t)wt ? r : (uint32_t)wt - 1u, tot, (uint32_t)wt);
            uint32_t pos = u % plen, cell = pos * n / plen, pass = u / unit, h;
            int edge = cell != pc || u / plen != pl, cut = notch && pass != pp && x > sx;
            uint16_t fill, bar;
            pc = cell;
            pl = u / plen;
            pp = pass;
            if (x < a || (x >= skip[0] && x < skip[1]) || (x >= skip[2] && x < skip[3]))
                continue;
            fill = sg_fill_at(F, x);
            bar = fill == T_THEME ? T_INK : T_THEME;
            if (cut) {                                 /* a pass begins: the notch */
                cv_rect(x, y + SG_PAD, 1, SG_PH, T_SURF);
                continue;
            }
            if (gaps && edge && x > sx)
                continue;
            h = (den >> (2u * cell)) & 3u;
            if (h)
                cv_rect(x, yb - (int32_t)(h * SG_PH / 3u), 1, (int32_t)(h * SG_PH / 3u), bar);
            else
                cv_rect(x, yb - 1, 1, 1, ux_mix(fill, bar, 30));
        }
    }
}
/* lane k's block of sections i .. j - 1 on slot s; c: the cursor's section when it is in this lane, else past it;
 * sp: the playhead on screen (-100: none) */
static void sg_block(const song_lay_t *L, int32_t off, uint32_t k, uint32_t i, uint32_t j, uint32_t s, uint32_t c,
                     int32_t sp)
{
    int32_t hi = SG_X0 + SG_W, y = SG_LY(k), bx = SG_X0 + L->x[i] - off, bw = L->x[j] - L->x[i] - SG_GAP, lx, w;
    int32_t x0 = bx > SG_X0 ? bx : SG_X0, x1 = bx + bw < hi ? bx + bw : hi, skip[4] = {0, 0, 0, 0};
    int saved = graph_project_used(s), cur = c >= i && c < j;
    sg_fill_t F = {0, 0, 0, 0, 0};
    uint32_t p = chain.running && chain.row >= i && chain.row < j ? chain.row : 0xFFu;
    if (x1 <= x0)
        return;
    if (!saved) {                                      /* not saved: an outline, the letter DIM */
        if (cur) {
            int32_t cx = SG_X0 + L->x[c] - off, cw = L->x[c + 1u] - L->x[c] - SG_GAP;
            sg_frame(bx, bw, y, SG_LH, 1, SG_X0, hi, T_DIM);
            sg_frame(cx, cw, y, SG_LH, 2, SG_X0, hi, T_THEME);
            sg_letter((cx > SG_X0 ? cx : SG_X0) + SG_PAD, x1, y, s, T_THEME, T_SURF);
            return;
        }
        sg_frame(bx, bw, y, SG_LH, 1, SG_X0, hi, T_DIM);
        sg_letter(x0 + SG_PAD, x1, y, s, T_DIM, T_SURF);
        return;
    }
    cv_rrect(x0, y, x1 - x0, SG_LH, x0 != bx || x1 != bx + bw ? 0 : 2, T_RAISE, T_SURF);
    if (p != 0xFFu && sp >= SG_X0) {                   /* playing here: the part played */
        int32_t a = SG_X0 + L->x[p] - off;
        F.pf = ux_mix(T_RAISE, T_ACCENT, 35);
        F.p0 = a > x0 ? a : x0;
        F.p1 = sp + 2 < x1 ? sp + 2 : x1;              /* (its right corners under the playhead) */
        if (F.p1 > F.p0) {                             /* (no cell of its own: the letter may cross its end) */
            int32_t e = F.p0 == bx && ux.style != ST_LINE && F.p1 - F.p0 > 2 ? 2 : 0;   /* the block's rounded end */
            cv_rect(F.p0 + e, y, F.p1 - F.p0 - e, SG_LH, F.pf);
            if (e) {
                cv_rect(F.p0, y + 2, 1, SG_LH - 4, F.pf);
                cv_rect(F.p0 + 1, y + 1, 1, SG_LH - 2, F.pf);
            }
        }
    }
    if (cur) {                                         /* the cell selected */
        int32_t cx = SG_X0 + L->x[c] - off, cw = L->x[c + 1u] - L->x[c] - SG_GAP;
        F.c0 = cx > SG_X0 ? cx : SG_X0;
        F.c1 = cx + cw < hi ? cx + cw : hi;
        if (F.c1 > F.c0)
            cv_rrect(F.c0, y, F.c1 - F.c0, SG_LH, j - i == 1u && F.c0 == cx && F.c1 == cx + cw ? 2 : 0, T_THEME, T_SURF);
    }
    lx = x0 + SG_PAD;                                  /* the letters: the block's, the cell's (when it starts later) */
    if (!(F.c1 > F.c0 && lx >= F.c0 && lx < F.c1) && (w = sg_letter(lx, F.c1 > F.c0 && F.c0 > lx ? F.c0 : x1, y, s, T_TEXT, sg_fill_at(&F, lx)))) {
        skip[0] = lx - 1;
        skip[1] = lx + w + 2;
    }
    if (F.c1 > F.c0 && (w = sg_letter(F.c0 + SG_PAD, F.c1, y, s, T_INK, T_THEME))) {
        skip[2] = F.c0 + SG_PAD - 1;
        skip[3] = F.c0 + SG_PAD + w + 2;
    }
    sg_picture(L, off, k, i, j, s, x0, x1, &F, skip);
}
static void graph_song(void)
{
    song_lay_t L;
    const aafont_t *fl = &AF_M;                       /* the line: the selected cell's detail and the length, M */
    int32_t off, px, sp, hi = SG_X0 + SG_W, bx, x0, ly = SG_IY - (AF_M_CAP_Y + AF_M_CAP_H);
    int32_t hd = sg_is_hd(), csz = hd ? 22 : 16;
    uint32_t i, j, k, c = song_cur(), lane = ui.song_trk % NTRK, total, bars;
    char b[24], a[12];
    if (hd) {
        cv_text_on(12, 10, &AF_M, "SONG CHAIN", T_THEME, T_SURF);
        cv_text_r(hi, 14, &AF_S, chain.running ? "PLAYING" : "PATTERN CHAIN",
                  chain.running ? T_ACCENT : T_MID, T_SURF);
    }
    song_layout(&L);
    off = song_follow(&L);
    px = song_playx(&L);
    sp = px >= 0 ? SG_X0 + px - off : -100;
    total = L.u0[L.n];
    bars = (total + SG_BARU - 1u) / SG_BARU;
    for (k = 0; k < NTRK; k++)                        /* the lanes' cushions */
        cv_trk(SG_TX, SG_LY(k) + (SG_LH - csz) / 2, csz, k, k == lane ? T_ACCENT : T_MID, T_SURF);
    for (i = 1; i < L.n; i++) {                       /* the sections' boundaries, faint, behind the blocks */
        int32_t x = SG_X0 + L.x[i] - off - 1;
        if (x >= SG_X0 && x < hi)
            cv_rect(x, SG_Y, 1, SG_H, T_LINE);
    }
    for (k = 0; k < NTRK; k++)                        /* the lanes: a block per run of one slot, "-" a faint line */
        for (i = 0; i < L.n; i = j) {
            uint32_t s = chain_config.row[i].slot[k];
            for (j = i + 1u; j < L.n && chain_config.row[j].slot[k] == s; j++)
                ;
            if (s < 4u) {
                sg_block(&L, off, k, i, j, s, k == lane ? c : CHAIN_ROWS, sp);
            } else {
                int32_t sx = SG_X0 + L.x[i] - off, ex = SG_X0 + L.x[j] - off - SG_GAP;
                sx = sx > SG_X0 ? sx : SG_X0;
                ex = ex < hi ? ex : hi;
                if (ex > sx)
                    cv_rect(sx, SG_LY(k) + SG_LH / 2, ex - sx, 1, T_LINE);
                if (k == lane && c >= i && c < j)      /* the cursor on a silent cell: its outline */
                    sg_frame(SG_X0 + L.x[c] - off, L.x[c + 1u] - L.x[c] - SG_GAP, SG_LY(k), SG_LH, 1, SG_X0, hi, T_THEME);
            }
        }
    if (L.add) {                                       /* + ADD */
        bx = SG_X0 + L.x[L.n] - off;
        x0 = bx > SG_X0 ? bx : SG_X0;
        if ((bx + SG_ADDW < hi ? bx + SG_ADDW : hi) > x0) {
            int32_t x1 = bx + SG_ADDW < hi ? bx + SG_ADDW : hi;
            sg_dash(bx, SG_ADDW, SG_X0, hi, c == L.n ? T_THEME : T_DIM);
            if (text_w(fl, "+") <= x1 - x0 - 4) {
                GFX_HOOK_ALIGN(x0, SG_Y, x1, SG_Y + SG_H, AL_HV, "song + ADD centred");
                if (fl == &AF_M) cv_text_in(x0, SG_Y + CAP_IN(M, SG_H), x1 - x0, &AF_M, "+", c == L.n ? T_THEME : T_DIM, T_SURF);
                else cv_text_in(x0, SG_Y + CAP_IN(S, SG_H), x1 - x0, &AF_S, "+", c == L.n ? T_THEME : T_DIM, T_SURF);
            }
        }
    }
    if (L.n) {                                         /* the ruler: a tick a bar, every 4th longer with its number */
        int32_t r0 = SG_X0 + L.x[0] - off, r1 = SG_X0 + L.x[L.n] - off - SG_GAP, last = -100;
        int32_t lx[24];                                /* the numbers, drawn after the ticks */
        uint32_t bar, lb[24], nl = 0;
        r0 = r0 > SG_X0 ? r0 : SG_X0;
        r1 = r1 < hi ? r1 : hi;
        if (r1 > r0) cv_rect(r0, SG_RY, r1 - r0, 1, T_LINE);
        if (sp >= SG_X0 && sp < hi - 1) {              /* the playhead, across the lanes (INK on the cell selected) */
            for (k = 0; k < NTRK; k++) {
                uint32_t s = c < L.n ? chain_config.row[c].slot[k] : CHAIN_SILENT;
                int on = k == lane && s < 4u && graph_project_used(s) && sp >= SG_X0 + L.x[c] - off &&
                         sp + 2 <= SG_X0 + L.x[c + 1u] - off - SG_GAP;
                cv_rect(sp, SG_LY(k), 2, SG_LH + (k + 1u < NTRK ? SG_LG : 0), on ? T_INK : T_ACCENT);
            }
            cv_rect(sp, SG_Y + SG_H, 2, SG_RY - SG_Y - SG_H + 6, T_ACCENT);
        }
        for (i = 0; i < L.n; i++) {
            uint32_t u1 = L.u0[i + 1u], w = (uint32_t)(L.x[i + 1u] - L.x[i]);
            bx = SG_X0 + L.x[i] - off;
            if (bx >= hi || bx + (int32_t)w < SG_X0)
                continue;
            bar = (L.u0[i] + SG_BARU - 1u) / SG_BARU;  /* (from the view's left edge) */
            if (bx < SG_X0) {
                uint32_t uv = L.u0[i] + sg_muldiv((uint32_t)(SG_X0 - bx), u1 - L.u0[i], w);
                bar = uv / SG_BARU > bar ? uv / SG_BARU : bar;
            }
            for (; bar * SG_BARU < u1 || (i + 1u == L.n && bar * SG_BARU == u1); bar++) {
                int32_t x = SG_X0 + song_ux(&L, bar * SG_BARU) - off, lg = !(bar % 4u);
                if (i + 1u == L.n && bar * SG_BARU == u1) x = r1 - 1;   /* (the song's end: its last section's edge) */
                if (x > hi - 1)
                    break;
                if (x < SG_X0)
                    continue;
                cv_rect(x, SG_RY + 1, 1, lg ? 5 : 2, lg ? T_MID : T_DIM);
                if (lg && bar * SG_BARU < total && nl < 24u) {
                    lx[nl] = x;
                    lb[nl++] = bar + 1u;
                }
            }
        }
        for (k = 0; k < nl; k++) {                     /* each number right of its tick, where it has room */
            int32_t w;
            fmt_int(a, (int32_t)lb[k]);
            w = text_w(&AF_S, a);
            if (lx[k] + 3 > last + 4 && lx[k] + 3 + w <= hi && (sp + 2 <= lx[k] + 2 || sp > lx[k] + 4 + w))
                last = cv_text_on(lx[k] + 3, SG_RY + 4 - AF_S_CAP_Y, &AF_S, a, T_DIM, T_SURF);
        }
    }
    /* one line: the song's length right (where it fits), the selected cell's project left */
    x0 = hi;
    if (L.n) {
        fmt_int(b, (int32_t)bars);
        str_cpy(b + str_len(b), bars == 1u ? " BAR" : " BARS", 6);
        x0 = hi - text_w(fl, b);
        cv_text_on(x0, ly, fl, b, T_MID, T_SURF);
    }
    if (c < L.n) {
        uint32_t s = chain_config.row[c].slot[lane];
        if (s >= 4u)
            cv_free_text(SG_X0, ly, fl, "SILENT", T_DIM, T_SURF, x0 - 10 - SG_X0);
        else if (!graph_project_used(s))
            cv_free_text(SG_X0, ly, fl, "NOT SAVED", T_DIM, T_SURF, x0 - 10 - SG_X0);
        else if (graph_project_name(s)[0])
            cv_free_text(SG_X0, ly, fl, graph_project_name(s), T_MID, T_SURF, x0 - 10 - SG_X0);
    } else {                                           /* + ADD: how */
        for (i = 0; i < 4u && !graph_project_used(i); i++)
            ;
        cv_free_hint(SG_X0, ly + AF_M_CAP_Y + AF_M_CAP_H - AF_S_CAP_Y - AF_S_CAP_H,   /* (a key hint: S) */
                     i < 4u ? "[K3] ADD SECTION" : "[SAVE] PROJECT A-D", T_MID, T_SURF, x0 - 10 - SG_X0);
    }
}
#if FELUCCA_UNLEASHED
#include "unleashed/ui_graph3d.c"

static void draw_cursor_brackets(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t col)
{
    int32_t cl = w > 18 ? 6 : 4;
    int32_t ch = h > 18 ? 6 : 4;
    cv_rect(x, y, cl, 1, col);
    cv_rect(x, y, 1, ch, col);
    cv_rect(x + w - cl, y, cl, 1, col);
    cv_rect(x + w - 1, y, 1, ch, col);
    cv_rect(x, y + h - 1, cl, 1, col);
    cv_rect(x, y + h - ch, 1, ch, col);
    cv_rect(x + w - cl, y + h - 1, cl, 1, col);
    cv_rect(x + w - 1, y + h - ch, 1, ch, col);
}

static void graph_roll_wide_content(const track_t *t, uint16_t c, int32_t gh)
{
    uint32_t len = (uint32_t)clamp((int32_t)seq_eff_len(t), 1, NSTEP);
    uint32_t show32 = (len > 16u);
    int show_ph = (song.playing || song.paused) ? 1 : 0;
    uint32_t ph_idx = (uint32_t)(t->seq_idx % len);
    uint16_t ph_col = song.paused ? T_WARN : T_ACCENT;
    uint32_t active_step = (show_ph && !follow.hold) ? ph_idx : (ui.cursor % len);
    uint32_t base = show32 ? ((active_step / 32u) * 32u) : ((active_step / 16u) * 16u);
    uint32_t ncol = base < len ? (len - base < (show32 ? 32u : 16u) ? len - base : (show32 ? 32u : 16u)) : 0u;
    uint32_t trk_i = trk_index(t), i;
    int32_t W = (int32_t)(cv_w ? cv_w : 480u);
    int32_t hd = (W >= 640 && gh >= 240);
    int32_t cw = hd ? (show32 ? 22 : 44) : (show32 ? 13 : 26);
    int32_t x0 = hd ? (detail_on() ? 66 : drum_track(t) ? 80 : 56) : (detail_on() ? 42 : drum_track(t) ? 48 : 36);
    int32_t hdr_y = hd ? 40 : 20;
    char hdr[48], nb[8];

    cv_rrect(3, 0, W - 6, gh, 5, T_SURF, T_BG);
    /* Header bar inside wide SEQ panel */
    {
        int32_t bw = hd ? 144 : 96, bh = hd ? 24 : 14, by = hd ? 8 : 4;
        cv_rrect(hd ? 12 : 8, by, bw, bh, 3, T_ACCENT, T_SURF);
        cv_text_in(hd ? 12 : 8, by + (bh - AF_S.h) / 2, bw, &AF_S, "STEP SEQUENCER", T_INK, T_ACCENT);
        str_cpy(hdr, detail_on() ? "DETAIL 1/64" : drum_track(t) ? "DRUM GRID" : "PIANO ROLL", sizeof hdr);
        str_cpy(hdr + str_len(hdr), "   STEPS ", sizeof hdr - str_len(hdr));
        fmt_int(hdr + str_len(hdr), (int32_t)base + 1);
        str_cpy(hdr + str_len(hdr), "-", sizeof hdr - str_len(hdr));
        fmt_int(hdr + str_len(hdr), (int32_t)(base + ncol));
        str_cpy(hdr + str_len(hdr), "/", sizeof hdr - str_len(hdr));
        fmt_int(hdr + str_len(hdr), (int32_t)len);
        cv_text_on((hd ? 12 : 8) + bw + (hd ? 12 : 8), by + (bh - AF_S.h) / 2, &AF_S, hdr, T_TEXT, T_SURF);
    }
    {
        char info[48];
        if (show_ph) {
            uint32_t bar = (ph_idx / 16u) + 1u;
            uint32_t beat = ((ph_idx % 16u) / 4u) + 1u;
            uint32_t sub = (ph_idx % 4u) + 1u;
            str_cpy(info, song.paused ? "PAUSE " : "PLAY ", sizeof info);
            fmt_int(info + str_len(info), (int32_t)ph_idx + 1);
            str_cpy(info + str_len(info), "/", sizeof info - str_len(info));
            fmt_int(info + str_len(info), (int32_t)len);
            if (hd) {
                str_cpy(info + str_len(info), "  B", sizeof info - str_len(info));
                fmt_int(info + str_len(info), (int32_t)bar);
                str_cpy(info + str_len(info), ":", sizeof info - str_len(info));
                fmt_int(info + str_len(info), (int32_t)beat);
                str_cpy(info + str_len(info), ".", sizeof info - str_len(info));
                fmt_int(info + str_len(info), (int32_t)sub);
                if ((ui.cursor % len) != ph_idx) {
                    str_cpy(info + str_len(info), "  ED ", sizeof info - str_len(info));
                    fmt_int(info + str_len(info), (int32_t)(ui.cursor % len) + 1);
                }
            }
            cv_text_r(W - (hd ? 14 : 10), hd ? 10 : 5, &AF_S, info, ph_col, T_SURF);
        } else {
            const step_t *cs = &seq_eff_steps(t)[ui.cursor % len];
            str_cpy(info, "ST ", sizeof info);
            fmt_int(info + 3, (int32_t)(ui.cursor % len) + 1);
            str_cpy(info + str_len(info), "/", sizeof info - str_len(info));
            fmt_int(info + str_len(info), (int32_t)len);
            if (cs->time == ST_NOTE && cs->n) {
                note_name(nb, cs->note[0]);
                str_cpy(info + str_len(info), " ", sizeof info - str_len(info));
                str_cpy(info + str_len(info), nb, sizeof info - str_len(info));
                str_cpy(info + str_len(info), " V:", sizeof info - str_len(info));
                fmt_int(info + str_len(info), (int32_t)step_vel(cs));
            } else if (cs->time == ST_TIE) {
                str_cpy(info + str_len(info), " TIE", sizeof info - str_len(info));
            } else {
                str_cpy(info + str_len(info), " --", sizeof info - str_len(info));
            }
            cv_text_r(W - (hd ? 14 : 10), hd ? 10 : 5, &AF_S, info, T_THEME, T_SURF);
        }
    }
    cv_rect(hd ? 12 : 8, hdr_y, W - (hd ? 24 : 16), 1, T_RAISE);

    if (detail_on()) {
        static const char *const NAME[4] = {"CHN", "RAT", "NDG", "VEL"};
        static const uint16_t LY_SD[4] = {26, 82, 126, 170}, LH_SD[4] = {46, 34, 34, 52};
        static const uint16_t LY_HD[4] = {52, 152, 232, 312}, LH_HD[4] = {88, 68, 68, 86};
        const uint16_t *LY = hd ? LY_HD : LY_SD;
        const uint16_t *LH = hd ? LH_HD : LH_SD;
        int32_t top_f = LY[0] - 4, bot_f = LY[3] + LH[3] + 4;
        uint32_t l;
        for (l = 0; l < 4u; l++) {
            int32_t yb = (int32_t)LY[l] + (int32_t)LH[l];
            cv_rect(x0, yb, (int32_t)ncol * cw + 1, 1, T_GRID);
            cv_text_on(hd ? 14 : 10, (int32_t)LY[l] + ((int32_t)LH[l] - AF_S.h) / 2, &AF_S,
                       NAME[l], ui.hot_t && ui.hot_col == l ? T_ACCENT : T_MID, T_SURF);
        }
        for (i = 0; i < ncol; i++) {
            uint32_t si = base + i;
            const step_t *st = &seq_eff_steps(t)[si];
            int32_t x = x0 + (int32_t)i * cw;
            uint16_t hi = si == ui.cursor ? T_ACCENT : c;
            if (si == ui.cursor) {
                if (show_ph) draw_cursor_brackets(x, top_f, cw + 1, bot_f - top_f, T_MID);
                else cv_frame(x, top_f, cw + 1, bot_f - top_f, T_TEXT);
            }
            if (show_ph && si == ph_idx) {
                int32_t px_bar = x + cw / 2 - (hd ? 1 : 0);
                cv_rect(px_bar, top_f, hd ? 3 : 2, bot_f - top_f, ph_col);
                cv_rect(px_bar - (hd ? 3 : 2), top_f - (hd ? 3 : 2), hd ? 9 : 6, hd ? 4 : 3, ph_col);
            }
            for (l = 0; l < 4u; l++) {
                uint32_t k = SD_KIND[l];
                int32_t v = ev_sval(st, k), y = (int32_t)LY[l], h = (int32_t)LH[l], set = v != ev_sdefv(k), bh;
                uint16_t col;
                if (!sd_takes(st, k) && !set) {
                    cv_rect(x + cw / 2 - 1, y + h - 3, 2, 2, T_DIM);
                    continue;
                }
                col = !sd_takes(st, k) ? T_DIM : set ? hi : T_RAISE;
                if (k == EVK_CHANCE && v > 100) {
                    int32_t cd = v - 100, j, nb_c = cd < 10 ? COND_B[cd - 1] : 0;
                    int32_t step_h = hd ? 14 : 8, bar_h = hd ? 10 : 6;
                    for (j = 0; j < nb_c; j++)
                        cv_rect(x + 2, y + h - (bar_h + 1) - step_h * j, cw - 3, bar_h, j == COND_A[cd - 1] - 1 ? col : T_GRID);
                    if (!nb_c) cv_frame(x + 2, y + 2, cw - 3, h - 2, col);
                } else if (k == EVK_CHANCE) {
                    bh = v * h / 100;
                    cv_rect(x + 2, y + h - (bh < 2 ? 2 : bh), cw - 3, bh < 2 ? 2 : bh, col);
                } else if (k == EVK_RATCH) {
                    pr_split(x + 2, y + h / 3, cw - 3, hd ? 20 : 12, col, (uint32_t)v);
                } else if (k == EVK_NUDGE) {
                    if (set && (t->p[P_SQNT] || !ev_nudge_plays(t, st))) col = T_DIM;
                    cv_rect(x + cw / 2, y + 2, 1, h - 4, T_GRID);
                    if (!set) cv_rect(x + cw / 2 - 1, y + h / 2 - 1, 3, 3, col);
                    else cv_rect(x + cw / 2 - 1 + v * (cw / 2 - 2) / 8, y + 4, 3, h - 8, col);
                } else if (st->flags & SF_ACCENT) {
                    cv_rect(x + 2, y, cw - 3, h, sd_takes(st, k) ? T_TEXT : T_DIM);
                } else {
                    bh = v * h / 127;
                    cv_rect(x + 2, y + h - (bh < 2 ? 2 : bh), cw - 3, bh < 2 ? 2 : bh, col);
                }
            }
        }
        return;
    }

    if (drum_track(t)) {
        uint32_t l, mute = drum_mute[trk_i % NPART];
        int32_t y0 = hd ? 52 : 26, rh = hd ? 32 : 17;
        int32_t strip_lbl_y = hd ? 314 : 168, base_y = hd ? (gh - 18) : 228;
        int32_t max_bh = hd ? 62 : 44;
        for (l = 0; l < NLANE; l++) {
            int32_t y = y0 + (int32_t)l * rh;
            int sel = (l == ui.lane), mu = (int)((mute >> l) & 1u);
            uint16_t row = sel ? T_RAISE : T_SURF, hc = mu ? T_DIM : c, ac = mu ? T_DIM : T_ACCENT;
            const char *lname = hd ? drum_lane_name(t, l) : drum_lane_abbr(t, l);
            if (sel) cv_rrect(hd ? 12 : 8, y, W - (hd ? 24 : 18), rh - 2, 3, T_RAISE, T_SURF);
            cv_text_on(hd ? 16 : 12, y + (rh - AF_S.h) / 2, &AF_S, lname, mu ? T_DIM : sel ? T_ACCENT : T_MID, row);
            if (mu) cv_icon_in(hd ? 64 : 31, y + (rh - 14) / 2, 0, rh - 2, 12, ICON_MUTE, T_DIM, row);
            for (i = 0; i < ncol; i++) {
                const step_t *st = &seq_eff_steps(t)[base + i];
                uint32_t b = 1u << l;
                int32_t x = x0 + (int32_t)i * cw;
                int32_t pw = cw - 3;
                if ((step_lanes(st) & b) && step_ratchet(st) > 1u)
                    pr_split(x + 1, y + 3, pw, rh - 7, (step_accents(st) & b) ? ac : hc, step_ratchet(st));
                else if (step_lanes(st) & b)
                    cv_rrect(x + 1, y + 3, pw, rh - 7, 2, (step_accents(st) & b) ? ac : hc, row);
                else
                    cv_rect(x + pw / 2, y + rh / 2 - 1, 2, 2, i % 4u == 0u || sel ? T_MID : T_DIM);
                if (sel && base + i == ui.cursor) {
                    if (show_ph) draw_cursor_brackets(x, y + 1, pw + 2, rh - 3, T_TEXT);
                    else cv_frame(x, y + 1, pw + 2, rh - 3, T_TEXT);
                }
            }
        }
        if (show_ph && ph_idx >= base && ph_idx < base + ncol) {
            int32_t px_bar = x0 + (int32_t)(ph_idx - base) * cw + cw / 2 - (hd ? 1 : 0);
            cv_rect(px_bar, y0 - 4, hd ? 3 : 2, (int32_t)NLANE * rh + 6, ph_col);
            cv_rect(x0 + (int32_t)(ph_idx - base) * cw + 1, y0 - 6, cw - 3, hd ? 3 : 2, ph_col);
        }
        /* Bottom Velocity / Lock strip */
        cv_text(hd ? 14 : 10, strip_lbl_y, &AF_S, "VEL / LOCK", T_DIM);
        cv_rect(x0, base_y, (int32_t)ncol * cw, 1, T_RAISE);
        for (i = 0; i < ncol; i++) {
            uint32_t si = base + i;
            const step_t *st = &seq_steps(t)[si];
            int32_t bx = x0 + (int32_t)i * cw + 1, bw = cw - 3;
            int32_t vel = step_on(st) ? (step_vel(st) ? step_vel(st) : 100) : 0;
            int32_t bh = vel ? clamp(vel * max_bh / 127, 3, max_bh) : 2;
            cv_rrect(bx, base_y - 1 - bh, bw, bh, 1, si == ui.cursor ? T_ACCENT : (vel ? c : T_DIM), T_SURF);
            if (motion_step_locked(trk_i, si))
                cv_rect(bx, base_y + 2, bw, 2, T_ACCENT);
        }
        return;
    }

    /* Melodic Wide Piano Roll + Full-Width Velocity & Ratchet Strip */
    {
        uint32_t mask = scale_mask(t), held = pr_held();
        int32_t r, y0 = hd ? 48 : 24, rh = hd ? 12 : 6, rows = PR_ROWS, ybot = y0 + rows * rh, gw = (int32_t)ncol * cw + 1;
        int32_t kx = hd ? 38 : 25, kw = hd ? 14 : 9, kb = hd ? 8 : 5;
        int32_t strip_lbl_y = hd ? (ybot + 6) : 158, base_y = hd ? (gh - 16) : 228;
        int32_t max_bh = hd ? (base_y - strip_lbl_y - 26) : 44;
        if (max_bh < 28) max_bh = 28;
        for (r = 0; r < rows; r++) {
            int32_t n = (int32_t)proll.lo + rows - 1 - r, y = y0 + r * rh;
            uint32_t pc = (uint32_t)n % 12u;
            int in = mask == 0xFFFu ? !KEY_BLACK[pc] : (int)((mask >> ((uint32_t)(n - t->p[P_ROOT] + 120) % 12u)) & 1u);
            if (in)
                cv_rect(x0, y, gw, rh, T_LANE);
            if ((held >> r) & 1u)
                cv_rect(kx, y, kw, rh - 1, T_ACCENT);
            else
                cv_rect(kx, y, KEY_BLACK[pc] ? kb : kw, rh - 1, KEY_BLACK[pc] ? T_DIM : T_RAISE);
            if (pc == 0u) {
                int32_t b[4];
                cv_rect(x0, y + rh - 1, gw, 1, T_RAISE);
                note_name(nb, (uint32_t)n);
                text_ink(&AF_S, nb, b);
                cv_text_on(kx - 2 - b[2], y - (hd ? 2 : 4), &AF_S, nb, T_DIM, T_SURF);
            }
        }
        for (i = 0; i <= ncol; i++)
            cv_rect(x0 + (int32_t)i * cw, y0, 1, ybot - y0, i % 4u ? T_GRID : T_RAISE);
        for (i = 0; i < ncol; i++) {
            uint32_t si = base + i, s = pr_src(t, si, len), nx = (si + 1u) % len;
            const step_t *st, *ns = &seq_eff_steps(t)[nx];
            int32_t x = x0 + (int32_t)i * cw;
            uint16_t tc = (T_TRK(trk_i) == T_ACCENT) ? c : T_TRK(trk_i);
            uint16_t col;
            if (si == ui.cursor) {
                if (show_ph) draw_cursor_brackets(x, y0 - 2, cw + 1, ybot - y0 + 4, T_MID);
                else cv_frame(x, y0 - 2, cw + 1, ybot - y0 + 4, T_TEXT);
            }
            if (show_ph && si == ph_idx) {
                int32_t px_bar = x + cw / 2 - (hd ? 1 : 0);
                cv_rect(px_bar, y0 - 1, hd ? 3 : 2, ybot - y0 + 2, ph_col);
                cv_rect(px_bar - (hd ? 3 : 2), y0 - (hd ? 5 : 3), hd ? 9 : 6, hd ? 4 : 3, ph_col);
            }
            if (s == NSTEP)
                continue;
            st = &seq_eff_steps(t)[s];
            col = (s == ui.cursor || si == ui.cursor) ? T_ACCENT : tc;
            {
                uint32_t j, hits = (s == si) ? step_ratchet(st) : 1u;
                int32_t bx = (s == si) ? x + 2 : x - 1, bw = (s == si) ? cw - 3 : cw;
                int32_t first_y = -10000;
                for (j = 0; j < 4u + NLANE; j++) {
                    int32_t n = pr_note(st, j), ny;
                    if (n < 0) continue;
                    ny = y0 + ((int32_t)proll.lo + rows - 1 - n) * rh;
                    if (first_y < -1000) first_y = ny;
                    if (ny < y0) pr_split(bx, y0, bw, 1, col, hits);
                    else if (ny >= ybot) pr_split(bx, ybot - 1, bw, 1, col, hits);
                    else if (st->flags & SF_ACCENT) pr_split(bx, ny, bw, rh, col == T_ACCENT ? col : T_TEXT, hits);
                    else pr_split(bx, ny + 1, bw, rh - 2, col, hits);
                }
                if ((st->flags & SF_SLIDE) && step_ratchet(st) == 1u &&
                    ns->time == ST_NOTE && ns->n && first_y >= y0 && first_y < ybot) {
                    int32_t ny2 = clamp(y0 + ((int32_t)proll.lo + rows - 1 - (int32_t)ns->note[0]) * rh, y0, ybot - rh);
                    cv_line(x + cw - 2, first_y + 2, x + cw + 2, ny2 + 2, T_TEXT);
                }
            }
        }
        /* Full-width Velocity / Ratchet / Lock / Chance strip */
        cv_text(hd ? 12 : 8, strip_lbl_y, &AF_S, "VEL / RATCHET / LOCK", T_DIM);
        cv_rect(x0, base_y, (int32_t)ncol * cw, 1, T_RAISE);
        for (i = 0; i < ncol; i++) {
            uint32_t si = base + i;
            const step_t *st = &seq_eff_steps(t)[si];
            int32_t bx = x0 + (int32_t)i * cw + 2, bw = cw - 4;
            int32_t vel = (st->time == ST_NOTE) ? step_vel(st) : 0;
            int32_t bh = vel ? clamp(vel * max_bh / 127, 3, max_bh) : 2;
            uint32_t rat = (st->time == ST_NOTE) ? step_ratchet(st) : 0u;
            uint16_t vcol = (show_ph && si == ph_idx) ? ph_col : (si == ui.cursor ? T_TEXT : (vel ? c : T_DIM));
            cv_rrect(bx, base_y - 1 - bh, bw, bh, 1, vcol, T_SURF);
            if (show_ph && si == ph_idx)
                cv_rect(bx, base_y + 4, bw, hd ? 3 : 2, ph_col);
            if (rat > 1u) {
                uint32_t r2;
                for (r2 = 0u; r2 < rat && r2 < 4u; r2++)
                    cv_rect(bx + (int32_t)r2 * (hd ? 3 : 2), strip_lbl_y + (hd ? 18 : 16), hd ? 2 : 1, 5, T_THEME);
            }
            if (motion_step_locked(trk_i, si))
                cv_rect(bx, base_y + 2, bw, 2, T_ACCENT);
        }
    }
}

static void graph_roll_wide_480(const track_t *t, uint16_t c)
{
    uint32_t w = ul_is_hd() ? uig_host_w() : 480u;
    uint32_t gh = graph_h(), y0, bh = ul_is_hd() ? gh : 120u;
    for (y0 = 0u; y0 < gh; y0 += bh) {
        uint32_t sh = (y0 + bh <= gh) ? bh : (gh - y0);
        cv_begin(w, sh, T_BG);
        cv_oy = -(int32_t)y0;
        graph_roll_wide_content(t, c, (int32_t)gh);
        cv_oy = 0;
        cv_blit(0u, graph_y() + y0);
    }
}

static void graph_morph_wide_content(uint16_t col, int32_t gh)
{
    static const char *const SECT_DESC[UL_MUT_SECT_N] = {
        "ALL: Osc + Flt + Env + Mod + FX",
        "OSC: E0..3, E6..7, Sub, Detune, Drift",
        "FLT: Cutoff, Reso, Twin ZDF, EnvAmt",
        "ENV: ADSR, Env2, Cycle, MSEG (Safe)",
        "MOD: LFO1/2, 4-Mod, 24-Slot Matrix",
        "FX: Sends, Ins 1..3 (Smart Explorer)"
    };
    uint32_t ti = song.sel % NTRK, i;
    uint32_t amt = ui.mph_amt ? ui.mph_amt : 40u;
    int wild = ul_ext.mph_wild != 0u;
    int undo_ok = ul_mut_undo_avail(ti);
    int32_t W = (int32_t)(cv_w ? cv_w : 480u);
    int32_t hd = (W >= 640 && gh >= 240);
    int32_t hw = hd ? (int32_t)ul_half_w() : 240;
    int32_t rw = W - hw;
    int32_t rx = hw + 3;
    char b[36];

    /* Left Panel: Classic Morph A <-> B + 6 Animated Bars */
    cv_rrect(3, 0, hw - 6, gh, 5, T_SURF, T_BG);
    graph_morph_pane(3, hw - 6, hd ? 12 : 8, hd ? (gh - 24) : gh, T_SURF, col);

    /* Right Panel: Section-Wise Mutator Studio */
    cv_rrect(rx, 0, rw - 6, gh, 5, T_SURF, T_BG);
    {
        int32_t px0 = rx + (hd ? 14 : 10);
        int32_t iw = rw - 6 - (hd ? 28 : 20);
        int32_t bw = hd ? 84 : 56, bh = hd ? 24 : 16;
        cv_text_on(px0, hd ? 12 : 8, hd ? &AF_M : &AF_S, "SECTION-WISE MUTATOR", T_THEME, T_SURF);
        cv_rrect(px0 + iw - bw, hd ? 10 : 5, bw, bh, 4, wild ? T_ACCENT : T_RAISE, T_SURF);
        cv_text_in(px0 + iw - bw, (hd ? 10 : 5) + (bh - AF_S.h) / 2, bw, &AF_S,
                   wild ? "WILD" : "SMART", wild ? T_INK : T_TEXT, wild ? T_ACCENT : T_RAISE);
        cv_rect(px0, hd ? 42 : 25, iw, 1, T_RAISE);

        /* 6 Section Pills (2 rows x 3 cols) */
        {
            int32_t pg = hd ? 10 : 4;
            int32_t pw_p = (iw - 2 * pg) / 3;
            int32_t ph_p = hd ? 42 : 22;
            int32_t py0 = hd ? 56 : 32;
            for (i = 0; i < UL_MUT_SECT_N; i++) {
                int32_t px = px0 + (int32_t)(i % 3u) * (pw_p + pg);
                int32_t py = py0 + (int32_t)(i / 3u) * (ph_p + (hd ? 10 : 6));
                int act = (i == (ul_mut_sect % UL_MUT_SECT_N));
                cv_rrect(px, py, pw_p, ph_p, 4, act ? T_ACCENT : T_RAISE, T_SURF);
                cv_text_in(px, py + (ph_p - AF_S.h) / 2, pw_p, &AF_S, UL_MUT_NAMES[i],
                           act ? T_INK : T_TEXT, act ? T_ACCENT : T_RAISE);
            }
        }

        /* Intensity Bar + Undo Status */
        {
            int32_t iy = hd ? 168 : 94;
            int32_t uw = hd ? 116 : 76, uh = hd ? 22 : 15;
            int32_t bar_y = iy + (hd ? 28 : 18);
            int32_t bar_h = hd ? 16 : 10;
            int32_t mw = clamp((int32_t)amt * (iw - 4) / 127, 4, iw - 4);
            str_cpy(b, "INTENSITY ", sizeof b);
            fmt_int(b + 10, (int32_t)amt * 100 / 127);
            str_cpy(b + str_len(b), "%", sizeof b - str_len(b));
            cv_text_on(px0, iy, hd ? &AF_M : &AF_S, b, T_MID, T_SURF);
            cv_rrect(px0 + iw - uw, iy, uw, uh, 4, undo_ok ? T_THEME : T_BG, T_SURF);
            cv_text_in(px0 + iw - uw, iy + (uh - AF_S.h) / 2, uw, &AF_S,
                       undo_ok ? "UNDO READY" : "NO SNAP", undo_ok ? T_INK : T_DIM, undo_ok ? T_THEME : T_BG);

            cv_rrect(px0, bar_y, iw, bar_h, 4, T_BG, T_SURF);
            cv_rrect(px0 + 2, bar_y + 2, mw, bar_h - 4, 3, wild ? T_ACCENT : T_THEME, T_BG);
        }

        /* Section Scope Summary Box */
        {
            int32_t sy = hd ? 228 : 130, sh = hd ? 78 : 48;
            cv_rrect(px0, sy, iw, sh, 5, T_BG, T_SURF);
            cv_free_text(px0 + 10, sy + (hd ? 12 : 6), &AF_S, SECT_DESC[ul_mut_sect % UL_MUT_SECT_N],
                         T_TEXT, T_BG, iw - 20);
            str_cpy(b, "MUTATIONS: ", sizeof b);
            fmt_int(b + 11, (int32_t)ul_mut_count);
            str_cpy(b + str_len(b), "   LAST: ", sizeof b - str_len(b));
            str_cpy(b + str_len(b), UL_MUT_NAMES[ul_mut_last_sect % UL_MUT_SECT_N], sizeof b - str_len(b));
            cv_text_on(px0 + 10, sy + (hd ? 44 : 26), &AF_S, b, T_MID, T_BG);
        }

        /* Footer Shortcuts inside Panel */
        if (hd) {
            cv_text_on(px0, gh - 84, &AF_S, "[OCT+] MUTATE SECTION NOW", T_ACCENT, T_SURF);
            cv_text_on(px0, gh - 58, &AF_S, "[ARP+K1] SECT  [ARP+K2] SMART/WILD", T_MID, T_SURF);
            cv_text_on(px0, gh - 32, &AF_S, "[ARP+K3] FX+ENV  [ARP+K4] UNDO LAST", T_DIM, T_SURF);
        } else {
            cv_text_on(px0, gh - 46, &AF_S, "[OCT+] MUTATE SECTION NOW", T_ACCENT, T_SURF);
            cv_text_on(px0, gh - 31, &AF_S, "[ARP+K1] SECT  [ARP+K2] SMART/WILD", T_MID, T_SURF);
            cv_text_on(px0, gh - 17, &AF_S, "[ARP+K3] FX+ENV  [ARP+K4] UNDO LAST", T_DIM, T_SURF);
        }
    }
}

static void graph_morph_wide_480(uint16_t col)
{
    uint32_t w = ul_is_hd() ? uig_host_w() : 480u;
    uint32_t gh = graph_h(), y0, bh = ul_is_hd() ? gh : 120u;
    for (y0 = 0u; y0 < gh; y0 += bh) {
        uint32_t sh = (y0 + bh <= gh) ? bh : (gh - y0);
        cv_begin(w, sh, T_BG);
        cv_oy = -(int32_t)y0;
        graph_morph_wide_content(col, (int32_t)gh);
        cv_oy = 0;
        cv_blit(0u, graph_y() + y0);
    }
}

static void sound_name(const track_t *t, char *b);

static void fx_flow_arrow_r(int32_t x0, int32_t x1, int32_t y, uint16_t col)
{
    if (x1 <= x0 + 2) return;
    cv_rect(x0, y, x1 - x0 - 2, 2, col);
    cv_rect(x1 - 3, y - 1, 2, 4, col);
    cv_rect(x1 - 1, y, 2, 2, col);
}

static void draw_graph_fx_chain_480(const track_t *t, uint16_t c, int32_t h)
{
    uint32_t ti = trk_index(t) % NTRK;
    uint16_t tc = T_TRK(ti);
    const ul_ins2_cfg_t *c2 = &ul_ext.ins2[ti];
    const ul_ins2_cfg_t *c3 = &ul_ins3[ti];
    int32_t ins1_ty = clamp(t->p[P_ITYPE], 0, IT_N - 1);
    int32_t ins1_mix = clamp(t->p[P_IMIX], 0, 127);
    int32_t ins2_ty = clamp((int32_t)c2->type, 0, IT_N - 1);
    int32_t ins2_mix = clamp((int32_t)c2->mix, 0, 127);
    int32_t ins3_ty = clamp((int32_t)c3->type, 0, IT_N - 1);
    int32_t ins3_mix = clamp((int32_t)c3->mix, 0, 127);
    int ins1_on = ins1_ty > 0 && ins1_mix > 0;
    int ins2_on = ins2_ty > 0 && ins2_mix > 0;
    int ins3_on = ins3_ty > 0 && ins3_mix > 0;
    int32_t sl_mode = clamp(t->p[P_SLCR], 0, 2);
    int32_t voc_mix = clamp((int32_t)ul_voc_cfg[ti].mix, 0, 100);
    int slvc_on = sl_mode > 0 || voc_mix > 0;
    int ethr = (perf_act & PF_BIT(PF_ETHR)) != 0u;
    int rthr = (perf_act & PF_BIT(PF_RTHR)) != 0u;
    int32_t dist_v = clamp(t->p[P_DIST], 0, 127);
    int32_t chor_v = clamp(t->p[P_CHOR], 0, 127);
    int32_t dly_v = ethr ? 127 : clamp(t->p[P_DLY], 0, 127);
    int32_t rev_v = rthr ? 127 : clamp(t->p[P_REV], 0, 127);
    int afb_on = afb_cfg.on && afb_cfg.amt > 0;
    int32_t comp_mode = clamp(song.g[G_DRLVL], 0, 5);
    int32_t duck_amt = clamp(song.g[G_DRREV], 0, 127);
    int32_t duck_pct = (duck_amt * 100 + 63) / 127;
    int32_t duck_gain_pct = clamp((ul_duck_gain * 100 + 16384) / 32768, 0, 100);
    int duck_dip = ul_duck_gain < 32000;
    int lim_act = ul_mlim.on && ul_mlim.s8 > 0;
    int comp_act = comp_mode > 0 && ul_mc.gr16 > 64;
    uint32_t act_stages = (uint32_t)ins1_on + (uint32_t)ins2_on + (uint32_t)ins3_on + (uint32_t)slvc_on +
                          (chor_v > 0) + (dly_v > 0) + (rev_v > 0) + (afb_on ? 1u : 0u);
    char b[36], num[12];
    int32_t pw = (int32_t)(cv_w ? cv_w : 240u);
    int32_t hd = (pw >= 340 && h >= 240);
    int32_t iw = pw - (hd ? 24 : 20), px0 = hd ? 12 : 10;
    int32_t cg = hd ? 12 : 9, cw = (iw - 3 * cg) / 4;
    int32_t r1_y = hd ? 42 : 26, r1_h = hd ? 80 : 44;
    int32_t r2_y = hd ? 138 : 82, r2_h = hd ? 84 : 48;
    int32_t r3_y = hd ? 238 : 144, r3_h = hd ? 88 : 52;
    int32_t k;

    /* Header */
    cv_text_on(px0, hd ? 10 : 6, hd ? &AF_M : &AF_S, "FX SIGNAL CHAIN", T_THEME, T_SURF);
    str_cpy(b, "T", sizeof b); b[1] = (char)('1' + ti); b[2] = ' '; b[3] = 0;
    str_cpy(b + 3, part_off(ti) ? "OFF" : "ACTIVE", sizeof b - 3);
    cv_text_r(pw - px0 - 2, hd ? 12 : 6, &AF_S, b, part_off(ti) ? T_DIM : T_ACCENT, T_SURF);
    cv_rect(px0, hd ? 36 : 21, iw, 1, T_RAISE);

    /* Row 1: OSC -> INS1 -> INS2 -> INS3 */
    for (k = 0; k < 4; k++) {
        int32_t nx = px0 + k * (cw + cg);
        int on = (k == 0) ? !part_off(ti) : (k == 1) ? ins1_on : (k == 2) ? ins2_on : ins3_on;
        uint16_t nbg = on ? T_RAISE : T_BG;
        uint16_t nlbl = on ? ((k == 0) ? tc : c) : T_DIM;
        const char *top_t = (k == 0) ? "OSC" : (k == 1) ? "INS1" : (k == 2) ? "INS2" : "INS3";
        const char *mid_t;
        cv_rrect(nx, r1_y, cw, r1_h, 4, nbg, T_SURF);
        cv_text_in(nx + 2, r1_y + (hd ? 6 : 3), cw - 4, &AF_S, top_t, nlbl, nbg);
        if (k == 0) {
            mid_t = eng_abbr(ENGINES[t->eng_req % NENGINES]->name);
            fmt_int(num, (dist_v * 100 + 63) / 127);
            str_cpy(b, "D:", sizeof b);
            str_cpy(b + 2, num, sizeof b - 2);
            str_cpy(b + str_len(b), "%", sizeof b - str_len(b));
        } else {
            int32_t ty = (k == 1) ? ins1_ty : (k == 2) ? ins2_ty : ins3_ty;
            int32_t mx = (k == 1) ? ins1_mix : (k == 2) ? ins2_mix : ins3_mix;
            mid_t = N_ITYPE[ty];
            if (on) {
                fmt_int(b, (mx * 100 + 63) / 127);
                str_cpy(b + str_len(b), "%", sizeof b - str_len(b));
            } else {
                str_cpy(b, "BYP", sizeof b);
            }
        }
        cv_free_text(nx + 4, r1_y + (hd ? 29 : 17), &AF_S, mid_t, on ? T_TEXT : T_DIM, nbg, cw - 8);
        cv_text_in(nx + 2, r1_y + r1_h - (hd ? 24 : 14), cw - 4, &AF_S, b, on ? T_MID : T_DIM, nbg);
        if (k < 3)
            fx_flow_arrow_r(nx + cw + 1, nx + cw + cg - 1, r1_y + r1_h / 2, on ? T_THEME : T_DIM);
    }

    /* Serpentine connector: INS3 -> SL/VC */
    if (!part_off(ti) && act_stages > 0u && song.playing) {
        uint32_t ph = (ui.frame / 2u) % 3u;
        int32_t px = px0 + cw + 2 + (int32_t)ph * (cw + cg);
        cv_rect(px, r1_y + r1_h / 2 - 2, 4, 4, T_ACCENT);
    }
    {
        int32_t x_r = px0 + 3 * (cw + cg) + cw / 2;
        int32_t x_l = px0 + cw / 2;
        int32_t ym = (r1_y + r1_h + r2_y) / 2;
        cv_rect(x_r, r1_y + r1_h, 2, ym - (r1_y + r1_h) + 1, ins3_on ? T_THEME : T_DIM);
        cv_rect(x_l, ym, x_r - x_l + 2, 1, (ins1_on || ins2_on || ins3_on) ? T_THEME : T_DIM);
        cv_rect(x_l, ym + 1, 2, r2_y - ym - 1, slvc_on ? T_THEME : T_MID);
    }

    /* Row 2: SL/VC -> CHOR -> DLY -> REV */
    for (k = 0; k < 4; k++) {
        int32_t nx = px0 + k * (cw + cg);
        int32_t sv = (k == 0) ? (voc_mix ? voc_mix * 127 / 100 : (sl_mode ? clamp(t->p[P_SLDEPTH], 0, 127) : 0))
                   : (k == 1) ? chor_v : (k == 2) ? dly_v : rev_v;
        int on = (k == 0) ? slvc_on : (sv > 0);
        int hot = (k == 2 && ethr) || (k == 3 && rthr);
        uint16_t nbg = on ? T_RAISE : T_BG;
        uint16_t ncol = hot ? T_ACCENT : on ? c : T_DIM;
        const char *top_t = (k == 0) ? "SL/VC" : (k == 1) ? "CHOR" : (k == 2) ? "DLY" : "REV";
        int32_t bar_w_max = cw - 10;
        int32_t bw = sv ? clamp(sv * bar_w_max / 127, 2, bar_w_max) : 0;
        cv_rrect(nx, r2_y, cw, r2_h, 4, nbg, T_SURF);
        cv_text_in(nx + 2, r2_y + (hd ? 6 : 3), cw - 4, &AF_S, top_t, on ? ncol : T_DIM, nbg);
        if (k == 0) {
            str_cpy(b, (sl_mode && voc_mix) ? "SL+VC" : sl_mode ? N_SLCR[sl_mode] : voc_mix ? "VOC" : "OFF", sizeof b);
        } else if (hot) {
            str_cpy(b, "THRW", sizeof b);
        } else {
            fmt_int(b, (sv * 100 + 63) / 127);
            str_cpy(b + str_len(b), "%", sizeof b - str_len(b));
        }
        cv_text_in(nx + 2, r2_y + (hd ? 32 : 18), cw - 4, &AF_S, b, hot ? T_ACCENT : on ? T_TEXT : T_DIM, nbg);
        cv_rect(nx + 5, r2_y + r2_h - (hd ? 16 : 13), bar_w_max, hd ? 8 : 6, T_SURF);
        if (bw > 0)
            cv_rect(nx + 5, r2_y + r2_h - (hd ? 16 : 13), bw, hd ? 8 : 6, ncol);
        if (k < 3)
            fx_flow_arrow_r(nx + cw + 1, nx + cw + cg - 1, r2_y + r2_h / 2, on ? ncol : T_DIM);
    }

    /* Serpentine connector: REV -> AFTER */
    {
        int32_t x_r = px0 + 3 * (cw + cg) + cw / 2;
        int32_t x_l = px0 + (hd ? 84 : 48);
        int32_t ym = (r2_y + r2_h + r3_y) / 2;
        cv_rect(x_r, r2_y + r2_h, 2, ym - (r2_y + r2_h) + 1, rev_v ? T_THEME : T_DIM);
        cv_rect(x_l, ym, x_r - x_l + 2, 1, (rev_v || dly_v || chor_v) ? T_THEME : T_DIM);
        cv_rect(x_l, ym + 1, 2, r3_y - ym - 1, afb_on ? T_THEME : T_MID);
    }

    /* Row 3: AFTER -> MST */
    {
        int32_t aw = hd ? 168 : 96;
        int32_t mw_box = iw - aw - (hd ? 24 : 16);
        int32_t mx0 = px0 + iw - mw_box;
        uint16_t abg = afb_on ? T_RAISE : T_BG;
        int32_t bar_w_a = aw - 14;
        int32_t abw = afb_on ? clamp((int32_t)afb_cfg.amt * bar_w_a / 127, 4, bar_w_a) : 0;
        cv_rrect(px0, r3_y, aw, r3_h, 4, abg, T_SURF);
        cv_text_on(px0 + 7, r3_y + (hd ? 6 : 4), &AF_S, "AFTER", afb_on ? c : T_MID, abg);
        cv_text_r(px0 + aw - 7, r3_y + (hd ? 6 : 4), &AF_S, afb_on ? "ON" : "OFF", afb_on ? T_ACCENT : T_DIM, abg);
        if (afb_on) {
            fmt_int(b, (int32_t)afb_cfg.time);
            str_cpy(b + str_len(b), "s  ", sizeof b - str_len(b));
            fmt_int(b + str_len(b), ((int32_t)afb_cfg.amt * 100 + 63) / 127);
            str_cpy(b + str_len(b), "%", sizeof b - str_len(b));
        } else {
            str_cpy(b, "BYPASS", sizeof b);
        }
        cv_text_on(px0 + 7, r3_y + (hd ? 34 : 19), &AF_S, b, afb_on ? T_TEXT : T_DIM, abg);
        cv_rect(px0 + 7, r3_y + r3_h - (hd ? 18 : 15), bar_w_a, hd ? 9 : 7, T_SURF);
        if (abw > 0)
            cv_rect(px0 + 7, r3_y + r3_h - (hd ? 18 : 15), abw, hd ? 9 : 7, c);

        fx_flow_arrow_r(px0 + aw + 2, mx0 - 2, r3_y + r3_h / 2, afb_on ? T_THEME : T_MID);

        {
            int mst_hot = comp_mode > 0 || duck_amt > 0 || perf_act != 0u;
            uint16_t mbg = mst_hot ? T_RAISE : T_BG;
            int32_t gr_bar = clamp((100 - duck_gain_pct) + (ul_mlim.s8 * 3) + (ul_mc.gr16 >> 7), 0, 100);
            int32_t bar_w_m = mw_box - 14;
            int32_t mbw = gr_bar ? clamp(gr_bar * bar_w_m / 100, 3, bar_w_m) : 0;
            cv_rrect(mx0, r3_y, mw_box, r3_h, 4, mbg, T_SURF);
            cv_text_on(mx0 + 7, r3_y + (hd ? 6 : 4), &AF_S, "MST", mst_hot ? T_THEME : T_MID, mbg);
            cv_text_r(mx0 + mw_box - 7, r3_y + (hd ? 6 : 4), &AF_S, N_MCOMP[comp_mode],
                      comp_act ? T_ACCENT : comp_mode ? T_TEXT : T_DIM, mbg);
            str_cpy(b, "DK ", sizeof b);
            fmt_int(b + 3, duck_pct);
            str_cpy(b + str_len(b), "%", sizeof b - str_len(b));
            cv_text_on(mx0 + 7, r3_y + (hd ? 34 : 19), &AF_S, b, duck_amt ? T_TEXT : T_DIM, mbg);
            cv_text_r(mx0 + mw_box - 7, r3_y + (hd ? 34 : 19), &AF_S,
                      lim_act ? "LIM" : duck_dip ? "DUCK" : comp_act ? "GR" : "OK",
                      (lim_act || duck_dip) ? T_ACCENT : T_MID, mbg);
            cv_rect(mx0 + 7, r3_y + r3_h - (hd ? 18 : 15), bar_w_m, hd ? 9 : 7, T_SURF);
            if (mbw > 0)
                cv_rect(mx0 + 7, r3_y + r3_h - (hd ? 18 : 15), mbw, hd ? 9 : 7, (lim_act || duck_dip) ? T_ACCENT : T_THEME);
        }
    }

    /* Bottom Status Strip */
    if (h >= 232) {
        int32_t sy = hd ? (h - 68) : 202, sh = hd ? 56 : 32;
        int32_t row2_y = sy + (hd ? 30 : 17);
        cv_rrect(px0, sy, iw, sh, 4, T_BG, T_SURF);
        str_cpy(b, "STAGES: ", sizeof b);
        fmt_int(b + 8, (int32_t)act_stages);
        str_cpy(b + str_len(b), "/8", sizeof b - str_len(b));
        cv_text_on(px0 + 8, sy + (hd ? 6 : 3), &AF_S, b, act_stages ? T_TEXT : T_MID, T_BG);
        cv_text_r(px0 + iw - 8, sy + (hd ? 6 : 3), &AF_S, perf_act ? "PFX ON" : "PFX IDLE", perf_act ? T_ACCENT : T_DIM, T_BG);

        str_cpy(b, "DUCK GAIN ", sizeof b);
        fmt_int(b + 10, duck_gain_pct);
        str_cpy(b + str_len(b), "%", sizeof b - str_len(b));
        cv_text_on(px0 + 8, row2_y, &AF_S, b, duck_dip ? T_ACCENT : T_MID, T_BG);
        cv_text_r(px0 + iw - 8, row2_y, &AF_S, ul_mlim.on ? (lim_act ? "LIM ACT" : "LIM RDY") : "LIM OFF",
                  lim_act ? T_ACCENT : ul_mlim.on ? T_TEXT : T_DIM, T_BG);
    }
}

static void graph_fx_chorus_480(uint16_t c)
{
    int32_t h = (int32_t)graph_h(), pw = (int32_t)(cv_w ? cv_w : 240u);
    int32_t hd = (pw >= 340 && h >= 240);
    int32_t px0 = hd ? 12 : 10, iw = pw - 2 * px0;
    int32_t rate = clamp(song.g[G_CRATE], 0, 127);
    int32_t depth = clamp(song.g[G_CDEPTH], 0, 127);
    int32_t bbd_on = ul_ext.bbd_on != 0u;
    int32_t plot_y = hd ? 42 : 24, plot_h = h - plot_y - (hd ? 38 : 24);
    int32_t cy = plot_y + plot_h / 2, amp = (plot_h - (hd ? 28 : 16)) / 2;
    uint32_t fr = ui.frame / 2u;
    uint32_t spd = 1u + (uint32_t)rate / 18u;
    int32_t x, pyl = cy, pyr = cy, trace_w = iw - 8;
    int32_t bw = hd ? 86 : 58, bh = hd ? 24 : 15;
    char b[24];

    cv_text_on(px0, hd ? 10 : 4, hd ? &AF_M : &AF_S, "BBD STEREO CHORUS", T_THEME, T_SURF);
    cv_rrect(pw - px0 - bw, hd ? 9 : 3, bw, bh, 3, bbd_on ? T_ACCENT : T_RAISE, T_SURF);
    cv_text_in(pw - px0 - bw, (hd ? 9 : 3) + (bh - AF_S.h) / 2, bw, &AF_S, bbd_on ? "BBD ON" : "CLEAN",
               bbd_on ? T_INK : T_TEXT, bbd_on ? T_ACCENT : T_RAISE);

    cv_rrect(px0, plot_y, iw, plot_h, 4, T_BG, T_SURF);
    cv_rect(px0 + 4, cy, trace_w, 1, T_RAISE);
    if (amp < 8) amp = 8;
    {
        int32_t cur_a = depth ? (amp * (10 + depth * 90 / 127)) / 100 : 0;
        uint32_t anim = (depth > 0 && rate > 0 && song.playing) ? (fr * spd * 9u) : 0u;
        for (x = 0; x < trace_w; x += 2) {
            uint32_t ph = ((uint32_t)x * 24u * 212u / (uint32_t)trace_w + anim) << 22;
            int32_t yl = clamp(cy - (sine_i(ph) * cur_a) / 32768, plot_y + 4, plot_y + plot_h - 4);
            int32_t yr = clamp(cy - (sine_i(ph + 0x40000000u) * cur_a) / 32768, plot_y + 4, plot_y + plot_h - 4);
            if (x > 0) {
                cv_line_t(px0 + 4 + x - 2, pyl, px0 + 4 + x, yl, c, 2);
                cv_line(px0 + 4 + x - 2, pyr, px0 + 4 + x, yr, T_ACCENT);
            }
            pyl = yl;
            pyr = yr;
        }
    }
    cv_text_on(px0 + 8, plot_y + 6, &AF_S, "L 0 DEG", c, T_BG);
    cv_text_r(px0 + iw - 8, plot_y + 6, &AF_S, "R 90 DEG", T_ACCENT, T_BG);

    str_cpy(b, "RATE ", sizeof b);
    fmt_int(b + 5, rate);
    cv_text_on(px0, h - (hd ? 28 : 18), &AF_S, b, T_MID, T_SURF);
    str_cpy(b, "DEPTH ", sizeof b);
    fmt_int(b + 6, (depth * 100 + 63) / 127);
    str_cpy(b + str_len(b), "%", sizeof b - str_len(b));
    cv_text_r(pw - px0, h - (hd ? 28 : 18), &AF_S, b, T_TEXT, T_SURF);
}

static void graph_fx_mifx_480(uint16_t c)
{
    int32_t h = (int32_t)graph_h();
    int32_t pitch, dens, pos, frz, plot_y = 24, plot_h = h - 48;
    uint32_t fr = ui.frame / 2u, i;
    char b[24];

    mifx_ensure_defaults();
    pitch = (int32_t)mifx.pitch;
    dens = (int32_t)mifx.dens;
    pos = (int32_t)mifx.pos;
    frz = mifx.freeze != 0u;

    cv_text_on(10, 4, &AF_S, "MI CLOUDS / BEADS", T_THEME, T_SURF);
    cv_rrect(176, 3, 54, 15, 3, frz ? T_ACCENT : T_RAISE, T_SURF);
    cv_text_in(176, 4, 54, &AF_S, frz ? "FREEZE" : "LIVE", frz ? T_INK : T_TEXT, frz ? T_ACCENT : T_RAISE);

    cv_rrect(10, plot_y, 220, plot_h, 4, T_BG, T_SURF);
    {
        int32_t rx = 18 + (pos * 204) / 127;
        int32_t ngrains = 6 + (dens * 22) / 127;
        int32_t cy = plot_y + plot_h / 2 - (pitch * (plot_h / 3)) / 24;
        cv_rect(14, plot_y + plot_h / 2, 212, 1, T_RAISE);
        cv_rect(clamp(rx, 16, 222), plot_y + 5, 2, plot_h - 10, frz ? T_ACCENT : c);
        for (i = 0u; i < (uint32_t)ngrains; i++) {
            uint32_t seed = (frz ? 0x1357u : (fr * 7u)) + i * 2654435761u;
            int32_t jx = (int32_t)((seed >> 16) % 76u) - 38;
            int32_t jy = (int32_t)((seed >> 8) % (uint32_t)(plot_h - 24)) - (plot_h - 24) / 2;
            int32_t gx = clamp(rx + jx, 16, 222);
            int32_t gy = clamp(cy + jy / 2, plot_y + 8, plot_y + plot_h - 10);
            int32_t gw = 4 + (int32_t)((seed >> 4) % 8u);
            cv_rrect(gx, gy, gw, 4, 1, (i & 3u) == 0u ? T_ACCENT : c, T_BG);
            if (frz && (i & 3u) == 1u) {
                cv_rect(gx - 1, gy + 1, gw + 2, 1, T_TEXT);
                cv_rect(gx + gw / 2, gy - 2, 1, 7, T_TEXT);
            }
        }
    }

    if (pitch > 0) {
        str_cpy(b, "PT +", sizeof b);
        fmt_int(b + 4, pitch);
    } else {
        str_cpy(b, "PT ", sizeof b);
        fmt_int(b + 3, pitch);
    }
    str_cpy(b + str_len(b), "st", sizeof b - str_len(b));
    cv_text_on(10, h - 18, &AF_S, b, T_MID, T_SURF);

    str_cpy(b, "DENS ", sizeof b);
    fmt_int(b + 5, (dens * 100 + 63) / 127);
    str_cpy(b + str_len(b), "%  POS ", sizeof b - str_len(b));
    fmt_int(b + str_len(b), (pos * 100 + 63) / 127);
    str_cpy(b + str_len(b), "%", sizeof b - str_len(b));
    cv_text_r(230, h - 18, &AF_S, b, T_TEXT, T_SURF);
}

static void graph_fx_dly_480(uint16_t c)
{
    int32_t h = (int32_t)graph_h(), pw = (int32_t)(cv_w ? cv_w : 240u);
    int32_t hd = (pw >= 340 && h >= 240);
    int32_t px0 = hd ? 12 : 10, iw = pw - 2 * px0;
    uint32_t ti_idx = (uint32_t)clamp(song.g[G_DTIME], 0, (int32_t)NELEM(N_DTIME) - 1);
    int32_t fb = clamp(song.g[G_DFDBK], 0, 120);
    int32_t col = clamp(song.g[G_DCOLOR], 0, 127);
    int32_t mix = clamp(song.g[G_DMIX], 0, 127);
    int32_t plot_y = hd ? 42 : 24, plot_h = h - plot_y - (hd ? 38 : 24);
    int32_t bot = plot_y + plot_h - (hd ? 12 : 8);
    uint32_t fr = ui.frame / 2u;
    int32_t i, px = px0 + 8, py = bot;
    int32_t bw_b = hd ? 84 : 54, bh_b = hd ? 24 : 15;
    char b[28];

    cv_text_on(px0, hd ? 10 : 4, hd ? &AF_M : &AF_S, "PING-PONG DELAY", T_THEME, T_SURF);
    cv_rrect(pw - px0 - bw_b, hd ? 9 : 3, bw_b, bh_b, 3, mix ? T_THEME : T_RAISE, T_SURF);
    cv_text_in(pw - px0 - bw_b, (hd ? 9 : 3) + (bh_b - AF_S.h) / 2, bw_b, &AF_S, N_DTIME[ti_idx],
               mix ? T_INK : T_TEXT, mix ? T_THEME : T_RAISE);

    cv_rrect(px0, plot_y, iw, plot_h, 4, T_BG, T_SURF);
    cv_rect(px0 + 4, bot, iw - 8, 1, T_RAISE);
    {
        int32_t max_h = plot_h - (hd ? 32 : 24);
        int32_t amp = mix ? (max_h * (20 + mix * 80 / 127)) / 100 : 4;
        uint32_t active_tap = (mix > 0 && song.playing) ? ((fr / 3u) % 8u) : 99u;
        int32_t step_x = (iw - 20) / 8, tap_w = hd ? 26 : 14;
        for (i = 0; i < 8; i++) {
            int32_t tx = px0 + 10 + i * step_x + (step_x - tap_w) / 2;
            int32_t th = amp;
            int32_t k;
            for (k = 0; k < i; k++)
                th = (th * (15 + fb * 78 / 120)) / 100;
            th = clamp(th, 4, max_h);
            {
                uint16_t bar_c = ((uint32_t)i == active_tap) ? T_ACCENT : (mix == 0) ? T_DIM : (i & 1) ? c : T_THEME;
                cv_rrect(tx, bot - th, tap_w, th, 2, bar_c, T_BG);
            }
        }
        /* Color LP cutoff overlay curve */
        for (i = 0; i <= 24; i++) {
            int32_t cx = px0 + 8 + (i * (iw - 16)) / 24;
            int32_t cut_i = 4 + (col * 18) / 127;
            int32_t att = (i > cut_i) ? (i - cut_i) * (max_h - 10) / 14 : 0;
            int32_t cy = clamp(plot_y + 14 + att, plot_y + 10, bot - 4);
            if (i > 0)
                cv_line(px, py, cx, cy, T_MID);
            px = cx;
            py = cy;
        }
    }

    str_cpy(b, "FB ", sizeof b);
    fmt_int(b + 3, (fb * 100 + 60) / 120);
    str_cpy(b + str_len(b), "%", sizeof b - str_len(b));
    cv_text_on(px0, h - (hd ? 28 : 18), &AF_S, b, T_MID, T_SURF);

    str_cpy(b, "COL ", sizeof b);
    fmt_int(b + 4, (col * 100 + 63) / 127);
    str_cpy(b + str_len(b), "%  MIX ", sizeof b - str_len(b));
    fmt_int(b + str_len(b), (mix * 100 + 63) / 127);
    str_cpy(b + str_len(b), "%", sizeof b - str_len(b));
    cv_text_r(pw - px0, h - (hd ? 28 : 18), &AF_S, b, T_TEXT, T_SURF);
}

static void graph_fx_qgdly_480(uint16_t c)
{
    int32_t h = (int32_t)graph_h();
    int32_t mode = qgd_mode();
    int32_t pitch = qgd_pitch();
    int32_t spray = qgd_spray();
    int32_t wide = qgd_wide();
    int32_t plot_y = 24, plot_h = h - 48, cy = plot_y + plot_h / 2;
    uint32_t fr = ui.frame / 2u, i;
    char b[24];

    cv_text_on(10, 4, &AF_S, "GAMMAWAVE DLY 2", T_THEME, T_SURF);
    cv_rrect(170, 3, 60, 15, 3, T_ACCENT, T_SURF);
    cv_text_in(170, 4, 60, &AF_S, N_QGDMODE[mode & 3], T_INK, T_ACCENT);

    cv_rrect(10, plot_y, 220, plot_h, 4, T_BG, T_SURF);
    cv_rect(14, cy, 212, 1, T_RAISE);
    cv_rect(120, plot_y + 5, 1, plot_h - 10, T_RAISE);
    {
        int32_t spread_x = 18 + (wide * 82) / 127;
        int32_t py_shift = -(pitch * (plot_h / 3)) / 12;
        for (i = 0u; i < 10u; i++) {
            uint32_t ph = ((fr * 2u + i * 5u) & 31u);
            int32_t side = (i & 1u) ? 1 : -1;
            int32_t px = 120 + side * ((spread_x * (int32_t)(10u - i)) / 10);
            int32_t jx = (int32_t)(((fr * 5u + i * 19u) & 15u) - 8u) * spray / 127;
            int32_t py = cy + py_shift * (int32_t)(i + 1u) / 10 + ((sine_i((ph + i) << 27) * (plot_h / 5)) >> 15);
            int32_t rad = clamp(10 - (int32_t)i, 3, 10);
            cv_rrect(clamp(px + jx - rad / 2, 16, 218), clamp(py - rad / 2, plot_y + 6, plot_y + plot_h - 12),
                     rad, rad, 2, (i & 1u) ? T_ACCENT : c, T_BG);
        }
    }
    cv_text_on(16, plot_y + 4, &AF_S, "L", T_MID, T_BG);
    cv_text_r(224, plot_y + 4, &AF_S, "R", T_MID, T_BG);

    if (pitch > 0) {
        str_cpy(b, "PITCH +", sizeof b);
        fmt_int(b + 7, pitch);
    } else {
        str_cpy(b, "PITCH ", sizeof b);
        fmt_int(b + 6, pitch);
    }
    str_cpy(b + str_len(b), "st", sizeof b - str_len(b));
    cv_text_on(10, h - 18, &AF_S, b, T_MID, T_SURF);

    str_cpy(b, "SP ", sizeof b);
    fmt_int(b + 3, (spray * 100 + 63) / 127);
    str_cpy(b + str_len(b), "%  WD ", sizeof b - str_len(b));
    fmt_int(b + str_len(b), (wide * 100 + 63) / 127);
    str_cpy(b + str_len(b), "%", sizeof b - str_len(b));
    cv_text_r(230, h - 18, &AF_S, b, T_TEXT, T_SURF);
}

static void graph_fx_reverb_480(uint16_t c)
{
    int32_t h = (int32_t)graph_h(), pw = (int32_t)(cv_w ? cv_w : 240u);
    int32_t hd = (pw >= 340 && h >= 240);
    int32_t px0 = hd ? 12 : 10, iw = pw - 2 * px0;
    uint32_t rtype = (uint32_t)clamp(song.g[G_RTYPE], 0, (int32_t)NELEM(N_RTYPE) - 1);
    int32_t rsize = clamp(song.g[G_RSIZE], 0, 127);
    int32_t rdamp = clamp(song.g[G_RDAMP], 0, 127);
    int32_t plot_y = hd ? 42 : 24, plot_h = h - plot_y - (hd ? 38 : 24);
    int32_t bot = plot_y + plot_h - (hd ? 12 : 8);
    uint32_t fr = ui.frame / 2u;
    int32_t i, bw_b = hd ? 92 : 60, bh_b = hd ? 24 : 15;
    char b[28];

    cv_text_on(px0, hd ? 10 : 4, hd ? &AF_M : &AF_S, "REVERB SPECTROGRAPH", T_THEME, T_SURF);
    cv_rrect(pw - px0 - bw_b, hd ? 9 : 3, bw_b, bh_b, 3, T_ACCENT, T_SURF);
    cv_text_in(pw - px0 - bw_b, (hd ? 9 : 3) + (bh_b - AF_S.h) / 2, bw_b, &AF_S, N_RTYPE[rtype], T_INK, T_ACCENT);

    cv_rrect(px0, plot_y, iw, plot_h, 4, T_BG, T_SURF);
    cv_rect(px0 + 4, bot, iw - 8, 1, T_RAISE);
    {
        int32_t max_h = plot_h - (hd ? 28 : 22);
        int32_t bar_span = iw - 18;
        int32_t step_x = bar_span / 16, bar_w = hd ? 15 : 9;
        int32_t decay_w = (bar_span / 4) + (rsize * (bar_span * 3 / 4)) / 127;
        int32_t scan_i = (rsize > 0 && song.playing) ? (int32_t)((fr / 2u) % 16u) : -1;
        for (i = 0; i < 16; i++) {
            int32_t bx = px0 + 9 + i * step_x;
            int32_t dist = i * step_x;
            int32_t env = dist < decay_w ? ((decay_w - dist) * max_h) / decay_w : 2;
            int32_t hf_cut = (i * rdamp * max_h) / (127 * 22);
            int32_t bh = clamp(env - hf_cut, 4, max_h);
            uint16_t col = (i == scan_i) ? T_ACCENT : (rtype >= 6u && (i & 3) == 2) ? T_ACCENT : (i < 5) ? T_THEME : c;
            cv_rrect(bx, bot - bh, bar_w, bh, 2, col, T_BG);
        }
    }

    str_cpy(b, "SIZE ", sizeof b);
    fmt_int(b + 5, (rsize * 100 + 63) / 127);
    str_cpy(b + str_len(b), "%", sizeof b - str_len(b));
    cv_text_on(px0, h - (hd ? 28 : 18), &AF_S, b, T_MID, T_SURF);

    str_cpy(b, "DAMP ", sizeof b);
    fmt_int(b + 5, (rdamp * 100 + 63) / 127);
    str_cpy(b + str_len(b), "%  LO ", sizeof b - str_len(b));
    fmt_int(b + str_len(b), ul_ext.rev_locut);
    cv_text_r(pw - px0, h - (hd ? 28 : 18), &AF_S, b, T_TEXT, T_SURF);
}

static void graph_fx_after_480(uint16_t c)
{
    int32_t h = (int32_t)graph_h();
    int32_t on, tm, amt, damp;
    int32_t plot_y = 24, plot_h = h - 48, cy = plot_y + plot_h / 2;
    uint32_t fr = ui.frame / 2u;
    int32_t i, px = 16, py = cy;
    char b[24];

    afb_ensure_defaults();
    on = afb_cfg.on != 0u;
    tm = clamp((int32_t)afb_cfg.time, 10, 60);
    amt = clamp((int32_t)afb_cfg.amt, 0, 127);
    damp = clamp((int32_t)afb_cfg.damp, 0, 127);

    cv_text_on(10, 4, &AF_S, "AFTERBURNER FDN", T_THEME, T_SURF);
    cv_rrect(176, 3, 54, 15, 3, on ? T_ACCENT : T_RAISE, T_SURF);
    cv_text_in(176, 4, 54, &AF_S, on ? "ACTIVE" : "OFF", on ? T_INK : T_TEXT, on ? T_ACCENT : T_RAISE);

    cv_rrect(10, plot_y, 220, plot_h, 4, T_BG, T_SURF);
    cv_rect(14, cy, 212, 1, T_RAISE);
    {
        int32_t max_amp = (plot_h - 18) / 2;
        int active = on && (amt > 0);
        int32_t amp = active ? clamp((max_amp * (25 + amt * 75 / 127)) / 100, 6, max_amp) : 0;
        uint32_t ph_off = (active && song.playing) ? (fr * 6u) : 0u;
        for (i = 0; i <= 32; i++) {
            int32_t xx = 16 + (i * 208) / 32;
            int32_t env = amp ? (amp * (65 - i * (120 - tm) / 80)) / 65 : 0;
            int32_t wv = env ? ((sine_i(((uint32_t)i * 22u + ph_off) << 24) * env) / 32768) : 0;
            int32_t yy = clamp(cy - wv, plot_y + 6, plot_y + plot_h - 6);
            if (i > 0)
                cv_line_t(px, py, xx, yy, active ? c : T_DIM, 2);
            if ((i & 3) == 1 && active) {
                int32_t sy = clamp(cy + (wv / 2) - damp / 10, plot_y + 8, plot_y + plot_h - 8);
                cv_rrect(xx - 2, sy - 2, 4, 4, 1, T_ACCENT, T_BG);
            }
            px = xx;
            py = yy;
        }
    }

    str_cpy(b, "TAIL ", sizeof b);
    fmt_int(b + 5, tm);
    str_cpy(b + str_len(b), "s", sizeof b - str_len(b));
    cv_text_on(10, h - 18, &AF_S, b, T_MID, T_SURF);

    str_cpy(b, "AMT ", sizeof b);
    fmt_int(b + 4, (amt * 100 + 63) / 127);
    str_cpy(b + str_len(b), "%  DMP ", sizeof b - str_len(b));
    fmt_int(b + str_len(b), (damp * 100 + 63) / 127);
    str_cpy(b + str_len(b), "%", sizeof b - str_len(b));
    cv_text_r(230, h - 18, &AF_S, b, T_TEXT, T_SURF);
}

static void graph_cext_480(const track_t *t, uint16_t c)
{
    int32_t h = (int32_t)graph_h();
    uint32_t ti = trk_index(t) % NTRK;
    const cext_cfg_t *cfg = &cext_cfg[ti];
    const cext_st_t *st = &cext_st[ti];
    const cext_st_t *sst = (cfg->src > 0u && cfg->src <= NTRK) ? &cext_st[cfg->src - 1u] : st;
    static const char *const DEG[6] = {"R", "3", "5", "7", "9", "13"};
    int32_t nshow = 4 + (int32_t)(cfg->ext % 3u);
    int32_t plot_y = 24, box_h = h - 72, k;
    char b[24];

    cv_text_on(10, 4, &AF_S, "CHORD EXTENDER", T_THEME, T_SURF);
    cv_rrect(176, 3, 54, 15, 3, cfg->src ? T_ACCENT : T_RAISE, T_SURF);
    cv_text_in(176, 4, 54, &AF_S, N_CEXT[cfg->ext % 3u], cfg->src ? T_INK : T_TEXT, cfg->src ? T_ACCENT : T_RAISE);

    cv_rrect(10, plot_y, 220, box_h, 4, T_BG, T_SURF);
    for (k = 0; k < 6; k++) {
        int32_t bx = 18 + k * 34;
        int on = (k < nshow) && (cfg->src != 0u);
        int lit = on && ((k >= 3 && (uint32_t)(k - 3) < st->nactive) || (k < 3 && sst->det_valid));
        uint16_t bg = lit ? T_ACCENT : on ? c : T_RAISE;
        uint16_t fg = lit ? T_INK : on ? T_INK : T_TEXT;
        int32_t bh = 18 + k * ((box_h - 36) / 6);
        int32_t by = plot_y + box_h - 8 - bh;
        cv_rrect(bx, by, 26, bh, 3, bg, T_BG);
        cv_text_in(bx, by + 4, 26, &AF_S, DEG[k], fg, bg);
    }

    /* Mini status bar */
    {
        int32_t ky = plot_y + box_h + 6;
        cv_rrect(10, ky, 220, 20, 3, T_BG, T_SURF);
        str_cpy(b, "SRC:", sizeof b);
        str_cpy(b + 4, N_CSRC[cfg->src % 5u], sizeof b - 4);
        if (sst->det_valid) {
            str_cpy(b + str_len(b), " ", sizeof b - str_len(b));
            str_cpy(b + str_len(b), N_NOTE[sst->det_root % 12u], sizeof b - str_len(b));
            str_cpy(b + str_len(b), sst->det_minor ? "m" : "", sizeof b - str_len(b));
        }
        cv_text_on(16, ky + 3, &AF_S, b, cfg->src ? T_TEXT : T_DIM, T_BG);
        cv_text_r(224, ky + 3, &AF_S, N_CMODE[cfg->mode & 1u], T_ACCENT, T_BG);
    }

    if (cfg->oct > 0) {
        str_cpy(b, "OCT +", sizeof b);
        fmt_int(b + 5, cfg->oct);
    } else {
        str_cpy(b, "OCT ", sizeof b);
        fmt_int(b + 4, cfg->oct);
    }
    cv_text_on(10, h - 18, &AF_S, b, T_MID, T_SURF);
    str_cpy(b, "VOICES ", sizeof b);
    fmt_int(b + 7, (int32_t)st->nactive);
    cv_text_r(230, h - 18, &AF_S, b, T_TEXT, T_SURF);
}

static void draw_graph_ins_right_480(int slot_idx, int32_t ty, int32_t pa, int32_t pb, int32_t pc, int32_t mix,
                                     const track_t *t, uint16_t c, int32_t h)
{
    uint32_t ti = trk_index(t) % NTRK;
    int32_t dj = clamp((int32_t)crv_filt[ti], -64, 63);
    int on = (ty > 0 && mix > 0);
    uint32_t fr = ui.frame / 2u;
    int32_t k, vals[3] = {pa, pb, pc};
    char b[28];

    ty = clamp(ty, 0, IT_N - 1);
    cv_text_on(10, 6, &AF_S, "INSERT RACK FLOW", T_THEME, T_SURF);
    str_cpy(b, "SLOT ", sizeof b);
    fmt_int(b + 5, clamp(slot_idx, 0, 2) + 1);
    cv_text_r(228, 6, &AF_S, b, on ? c : T_MID, T_SURF);
    cv_rect(10, 21, 220, 1, T_RAISE);

    /* Animated flow diagram: PRE -> INS -> WET/DRY -> POST */
    for (k = 0; k < 4; k++) {
        static const char *const L[4] = {"PRE", "INS", "MIX", "POST"};
        int32_t nx = 10 + k * 57;
        int active = (k == 0 || k == 3) ? !part_off(ti) : on;
        uint16_t nbg = active ? T_RAISE : T_BG;
        cv_rrect(nx, 28, 48, 38, 3, nbg, T_SURF);
        cv_text_in(nx + 2, 31, 44, &AF_S, L[k], active ? T_TEXT : T_DIM, nbg);
        if (k == 1) str_cpy(b, N_ITYPE[ty], sizeof b);
        else if (k == 2) { fmt_int(b, (mix * 100 + 63) / 127); str_cpy(b + str_len(b), "%", 2); }
        else if (k == 3) str_cpy(b, dj ? (dj < 0 ? "LPF" : "HPF") : "OUT", sizeof b);
        else { b[0] = 'T'; b[1] = (char)('1' + ti); b[2] = 0; }
        cv_text_in(nx + 2, 47, 44, &AF_S, b, active ? c : T_DIM, nbg);
        if (k < 3) {
            fx_flow_arrow_r(nx + 49, nx + 56, 46, active ? T_THEME : T_DIM);
            if (active && ((fr % 3u) == (uint32_t)k))
                cv_rect(nx + 50, 44, 3, 5, T_ACCENT);
        }
    }

    /* 3 Parameter Bars (A / B / C) */
    for (k = 0; k < 3; k++) {
        int32_t ry = 76 + k * 28;
        int32_t bw = clamp(vals[k] * 102 / 127, 2, 102);
        const char *lbl = (slot_idx == 0 && ty > 0 && ty < (int32_t)NELEM(INS_DESC) + 1 && ty <= 27)
            ? INS_DESC[ty - 1][k].label : (k == 0 ? "PARAM A" : k == 1 ? "PARAM B" : "PARAM C");
        if (ry + 22 > h - 34) break;
        cv_rrect(10, ry, 220, 22, 3, T_BG, T_SURF);
        cv_text_on(16, ry + 4, &AF_S, lbl, T_MID, T_BG);
        cv_rect(76, ry + 8, 104, 6, T_RAISE);
        cv_rect(76, ry + 8, bw, 6, on ? c : T_MID);
        fmt_int(b, vals[k]);
        cv_text_r(224, ry + 4, &AF_S, b, T_TEXT, T_BG);
    }

    cv_rrect(10, h - 32, 220, 24, 3, T_BG, T_SURF);
    cv_text_on(16, h - 27, &AF_S, "DJ FILT", dj ? T_ACCENT : T_MID, T_BG);
    if (dj == 0) str_cpy(b, "FLAT", sizeof b);
    else if (dj < 0) { str_cpy(b, "LP ", sizeof b); fmt_int(b + 3, (-dj * 100 + 32) / 64); str_cpy(b + str_len(b), "%", 2); }
    else { str_cpy(b, "HP ", sizeof b); fmt_int(b + 3, (dj * 100 + 31) / 63); str_cpy(b + str_len(b), "%", 2); }
    cv_text_r(224, h - 27, &AF_S, b, dj ? T_TEXT : T_DIM, T_BG);
}

static void draw_graph_vocod_right_480(const track_t *t, uint16_t c, int32_t h)
{
    uint32_t ti = trk_index(t) % NTRK;
    const ul_voc_trk_t *vc = &ul_voc_cfg[ti];
    int32_t pw = (int32_t)(cv_w ? cv_w : 240u);
    int32_t hd = (pw >= 340 && h >= 240);
    int32_t px0 = hd ? 12 : 10, iw = pw - 2 * px0;
    int32_t src_i = clamp((int32_t)vc->src, 0, VOC_SRC_N - 1);
    int has_file_deck = (vc->src == VOC_FILE && h >= 170);
    int32_t foot_h = hd ? 56 : 34;
    int32_t deck_h = hd ? 44 : 28;
    int32_t plot_y = hd ? 42 : 26;
    int32_t plot_bot = has_file_deck ? (h - foot_h - deck_h - (hd ? 18 : 14)) : (h - foot_h - (hd ? 14 : 12));
    int32_t plot_h = plot_bot - plot_y;
    int32_t bot = plot_y + plot_h - 6;
    int active = (vc->src != VOC_OFF);
    int muted = ((vc->flags & VOC_F_MUTE_MOD) != 0u);
    uint16_t car_col = c ? c : T_THEME;
    int32_t i;
    char b[36];
    if (plot_h < 36) plot_h = 36;

    cv_text_on(px0, hd ? 10 : 6, hd ? &AF_M : &AF_S, "20-BAND MOD vs CARRIER", T_THEME, T_SURF);
    {
        const char *src_lbl = (vc->src == VOC_EXT && !ul_voc_ext_active_frames) ? "EXT(DRY)" : ul_voc_src_names[src_i];
        cv_text_r(pw - px0 - 2, hd ? 12 : 6, &AF_S, src_lbl, vc->src ? T_ACCENT : T_DIM, T_SURF);
    }
    cv_rect(px0, hd ? 36 : 21, iw, 1, T_RAISE);

    cv_rrect(px0, plot_y, iw, plot_h, 4, T_BG, T_SURF);
    {
        int32_t ph = plot_h - (hd ? 18 : 14);
        int32_t band_step = (iw - 14) / 20;
        int32_t bar_w = hd ? 7 : 4;
        int32_t bx0 = px0 + (iw - 20 * band_step) / 2;
        float f_ctr = 9.5f + ((float)vc->formant / 50.0f) * 7.5f;
        int32_t f_px = clamp(bx0 + (int32_t)(f_ctr * (float)band_step), px0 + 6, px0 + iw - 6);
        int32_t prev_fx = bx0 + bar_w, prev_fy = bot;
        int32_t pk = clamp((int32_t)ul_voc_telem[ti], 0, 32767);
        int has_bands = 0;
        int32_t scan_b = (active && (pk > 0 || song.playing) && song.playing) ? (int32_t)((ui.frame / 2u) % 20u) : -1;
        for (i = 0; i < 20; i++) {
            if (ul_voc_mod_bands[ti][i] || ul_voc_car_bands[ti][i]) { has_bands = 1; break; }
        }
        cv_rect(px0 + 4, plot_y + ph / 2 + 4, iw - 8, 1, T_RAISE);
        cv_rect(f_px, plot_y + 4, 1, ph, T_DIM);
        for (i = 0; i < 20; i++) {
            int32_t bx = bx0 + i * band_step;
            int32_t mod_l = 0, car_l = 0;
            int is_scan = (i == scan_b);
            if (active && has_bands) {
                mod_l = clamp((int32_t)ul_voc_mod_bands[ti][i], 0, 127);
                car_l = clamp((int32_t)ul_voc_car_bands[ti][i], 0, 127);
            } else if (active && pk > 0) {
                float d0 = ((float)i - f_ctr) * 0.25f;
                int32_t bell = clamp((int32_t)(fm_expf(-d0 * d0) * 100.0f) + 20, 20, 120);
                int32_t base_e = clamp((pk * 80 / 32767), 12, 114);
                mod_l = clamp((base_e * bell) / 120 + (int32_t)vc->mix / 6, 4, 120);
                car_l = clamp((mod_l * (55 + (int32_t)vc->release / 3)) / 100, 4, 120);
            }
            int32_t mh = mod_l ? clamp(mod_l * ph / 127, 2, ph) : 2;
            int32_t ch = car_l ? clamp(car_l * ph / 127, 2, ph) : 2;
            float d = ((float)i - f_ctr) * 0.25f;
            float bell = fm_expf(-d * d);
            int32_t fx = bx + bar_w;
            int32_t fy = clamp(bot - (int32_t)(bell * (float)(ph - 4)), plot_y + 4, bot);
            cv_rect(bx, bot - mh, bar_w, mh, (active && mod_l) ? (is_scan ? T_TEXT : (muted ? T_MID : T_ACCENT)) : T_DIM);
            cv_rect(bx + bar_w, bot - ch, bar_w, ch, (active && car_l) ? (is_scan ? T_ACCENT : car_col) : T_RAISE);
            if (i > 0)
                cv_line(prev_fx, prev_fy, fx, fy, T_THEME);
            prev_fx = fx;
            prev_fy = fy;
        }
    }

    if (has_file_deck) {
        int32_t dy = h - foot_h - deck_h - (hd ? 12 : 12);
        cv_rrect(px0, dy, iw, deck_h, 3, T_BG, T_SURF);
        if (ul_voc_file.loaded) {
            str_cpy(b, ul_voc_file.fmt_tag[0] ? ul_voc_file.fmt_tag : "AUD", 5);
            str_cpy(b + str_len(b), " ", 2);
            str_cpy(b + str_len(b), ul_voc_file.name, sizeof b - str_len(b));
            cv_text_fit(px0 + 8, dy + (hd ? 6 : 3), &AF_S, b, T_TEXT, T_BG, iw - (hd ? 96 : 74));
            str_cpy(b, ul_voc_file.playing ? "PLAY" : "STOP", sizeof b);
            if (ul_voc_file.loop) str_cpy(b + str_len(b), " LP", sizeof b - str_len(b));
            cv_text_r(pw - px0 - 6, dy + (hd ? 6 : 3), &AF_S, b, ul_voc_file.playing ? T_ACCENT : T_MID, T_BG);
        } else {
            cv_text_fit(px0 + 8, dy + (hd ? 6 : 3), &AF_S, "NO FILE LOADED", T_DIM, T_BG, iw - (hd ? 96 : 74));
            cv_text_r(pw - px0 - 6, dy + (hd ? 6 : 3), &AF_S, "EMPTY", T_DIM, T_BG);
        }
        cv_rrect(px0 + 8, dy + (hd ? 30 : 18), iw - 16, hd ? 7 : 5, 2, T_RAISE, T_BG);
        if (ul_voc_file.loaded && ul_voc_file.len > 0u) {
            int32_t bw_p = iw - 16;
            int32_t cpx = clamp((int32_t)(((uint64_t)ul_voc_file.pos * (uint64_t)bw_p) / ul_voc_file.len), 2, bw_p);
            cv_rrect(px0 + 8, dy + (hd ? 30 : 18), cpx, hd ? 7 : 5, 2, ul_voc_file.playing ? T_ACCENT : T_THEME, T_RAISE);
            cv_rect(px0 + 8 + cpx - 1, dy + (hd ? 27 : 16), 2, hd ? 13 : 9, T_TEXT);
        }
    }

    {
        int32_t fy = h - foot_h - (hd ? 8 : 8);
        int32_t r1 = fy + (hd ? 6 : 4), r2 = fy + (hd ? 30 : 19);
        cv_rrect(px0, fy, iw, foot_h, 4, T_BG, T_SURF);
        cv_text_on(px0 + 8, r1, &AF_S, "MOD:ACC", T_ACCENT, T_BG);
        cv_text_in(px0 + iw / 3, r1, iw / 3, &AF_S, "CAR:THM", car_col, T_BG);
        cv_text_r(pw - px0 - 6, r1, &AF_S, muted ? "MUTE:ON" : "MUTE:OFF", muted ? T_WARN : T_DIM, T_BG);

        str_cpy(b, "GAIN ", sizeof b);
        if (vc->mod_gain > 0) { str_cpy(b + 5, "+", sizeof b - 5); fmt_int(b + 6, vc->mod_gain); }
        else fmt_int(b + 5, vc->mod_gain);
        cv_text_on(px0 + 8, r2, &AF_S, b, vc->mod_gain ? T_TEXT : T_MID, T_BG);

        str_cpy(b, "FRM ", sizeof b);
        if (vc->formant > 0) { str_cpy(b + 4, "+", sizeof b - 4); fmt_int(b + 5, vc->formant); }
        else fmt_int(b + 4, vc->formant);
        cv_text_in(px0 + iw / 3, r2, iw / 3, &AF_S, b, vc->formant ? T_ACCENT : T_MID, T_BG);

        str_cpy(b, "MIX ", sizeof b);
        fmt_int(b + 4, vc->mix);
        str_cpy(b + str_len(b), "%", sizeof b - str_len(b));
        cv_text_r(pw - px0 - 6, r2, &AF_S, b, T_TEXT, T_BG);
    }
}

static void draw_graph_chorus_right_480(uint16_t c, int32_t h)
{
    int32_t pw = (int32_t)(cv_w ? cv_w : 240u);
    int32_t hd = (pw >= 340 && h >= 240);
    int32_t px0 = hd ? 12 : 10, iw = pw - 2 * px0;
    int32_t rate = clamp(song.g[G_CRATE], 0, 127);
    int32_t depth = clamp(song.g[G_CDEPTH], 0, 127);
    int32_t bbd_on = ul_ext.bbd_on != 0u;
    int32_t hiss = clamp((int32_t)ul_ext.bbd_hiss, 0, 127);
    int32_t foot_h = hd ? 56 : 34, by = hd ? 42 : 28;
    int32_t box_h = h - by - foot_h - (hd ? 18 : 16);
    int32_t cx = pw / 2, cy = by + box_h / 2, rad = clamp((box_h - 24) / 2, 20, hd ? 120 : 56);
    uint32_t fr = ui.frame / 2u, i;
    char b[24];

    cv_text_on(px0, hd ? 10 : 6, hd ? &AF_M : &AF_S, "BBD VECTOR & HISS", T_THEME, T_SURF);
    cv_text_r(pw - px0 - 2, hd ? 12 : 6, &AF_S, bbd_on ? "ANALOG BBD" : "DIGITAL", bbd_on ? T_ACCENT : T_MID, T_SURF);
    cv_rect(px0, hd ? 36 : 21, iw, 1, T_RAISE);

    cv_rrect(px0, by, iw, box_h, 4, T_BG, T_SURF);
    cv_rect(px0 + 4, cy, iw - 8, 1, T_RAISE);
    cv_rect(cx, by + 4, 1, box_h - 8, T_RAISE);
    {
        int32_t scale_r = depth ? clamp((rad * (25 + depth * 75 / 127)) / 100, 8, rad) : 4;
        uint32_t anim = (depth > 0 && rate > 0 && song.playing) ? (fr * (1u + (uint32_t)rate / 16u) * 0x04000000u) : 0u;
        int32_t px = cx + scale_r, py = cy;
        for (i = 1u; i <= 24u; i++) {
            uint32_t th = i * (0xFFFFFFFFu / 24u) + anim;
            int32_t nx = cx + ((sine_i(th + 0x40000000u) * scale_r) >> 15);
            int32_t ny = cy + ((sine_i(th + ((uint32_t)depth << 22)) * scale_r) >> 15);
            cv_line_t(px, py, nx, ny, (i & 1u) ? c : T_ACCENT, 2);
            px = nx;
            py = ny;
        }
    }

    {
        int32_t fy = h - foot_h - (hd ? 8 : 8);
        cv_rrect(px0, fy, iw, foot_h, 4, T_BG, T_SURF);
        str_cpy(b, "BBD NOISE ", sizeof b);
        fmt_int(b + 10, (hiss * 100 + 63) / 127);
        str_cpy(b + str_len(b), "%", sizeof b - str_len(b));
        cv_text_on(px0 + 8, fy + (hd ? 6 : 5), &AF_S, b, bbd_on ? T_ACCENT : T_MID, T_BG);
        cv_rect(px0 + 8, fy + foot_h - (hd ? 18 : 12), iw - 16, hd ? 8 : 6, T_RAISE);
        if (hiss > 0)
            cv_rect(px0 + 8, fy + foot_h - (hd ? 18 : 12), clamp(hiss * (iw - 16) / 127, 4, iw - 16),
                    hd ? 8 : 6, bbd_on ? T_ACCENT : T_MID);
    }
}

static void draw_graph_mifx_right_480(uint16_t c, int32_t h)
{
    int32_t pitch, dens, pos, frz, i;
    int32_t buf_y = 32, buf_h = h - 92;
    uint32_t fr = ui.frame / 2u;
    char b[24];

    mifx_ensure_defaults();
    pitch = (int32_t)mifx.pitch;
    dens = (int32_t)mifx.dens;
    pos = (int32_t)mifx.pos;
    frz = mifx.freeze != 0u;

    cv_text_on(10, 6, &AF_S, "GRAIN BUFFER TIMELINE", T_THEME, T_SURF);
    cv_text_r(228, 6, &AF_S, frz ? "FROZEN" : "RECORDING", frz ? T_ACCENT : T_TEXT, T_SURF);
    cv_rect(10, 21, 220, 1, T_RAISE);

    cv_rrect(10, buf_y, 220, buf_h, 4, T_BG, T_SURF);
    {
        int32_t px = 16 + (pos * 204) / 127;
        for (i = 0; i < 40; i++) {
            int32_t x = 16 + i * 5;
            int32_t wv = ((sine_i(((uint32_t)i * 17u + (frz ? 0u : fr * 3u)) << 24) + 32768) * (buf_h - 24)) >> 16;
            cv_rect(x, buf_y + buf_h / 2 - wv / 2, 3, clamp(wv, 3, buf_h - 16), (abs(x - px) < 20) ? c : T_RAISE);
        }
        cv_rect(clamp(px, 16, 222), buf_y + 4, 3, buf_h - 8, T_ACCENT);
    }

    cv_rrect(10, h - 52, 220, 44, 3, T_BG, T_SURF);
    str_cpy(b, "PITCH SHIFT ", sizeof b);
    if (pitch > 0) { b[12] = '+'; fmt_int(b + 13, pitch); } else fmt_int(b + 12, pitch);
    str_cpy(b + str_len(b), " st", sizeof b - str_len(b));
    cv_text_on(16, h - 46, &AF_S, b, T_TEXT, T_BG);
    str_cpy(b, "DENSITY ", sizeof b);
    fmt_int(b + 8, (dens * 100 + 63) / 127);
    str_cpy(b + str_len(b), "%", sizeof b - str_len(b));
    cv_text_on(16, h - 28, &AF_S, b, T_MID, T_BG);
    cv_text_r(224, h - 28, &AF_S, frz ? "BUFFER LOCK" : "STREAM", frz ? T_ACCENT : c, T_BG);
}

static void draw_graph_dly_right_480(uint16_t c, int32_t h)
{
    int32_t pw = (int32_t)(cv_w ? cv_w : 240u);
    int32_t hd = (pw >= 340 && h >= 240);
    int32_t px0 = hd ? 12 : 10, iw = pw - 2 * px0;
    uint32_t ti_idx = (uint32_t)clamp(song.g[G_DTIME], 0, (int32_t)NELEM(N_DTIME) - 1);
    int32_t fb = clamp(song.g[G_DFDBK], 0, 120);
    int32_t col = clamp(song.g[G_DCOLOR], 0, 127);
    int32_t mix = clamp(song.g[G_DMIX], 0, 127);
    int32_t foot_h = hd ? 66 : 48, by = hd ? 42 : 28;
    int32_t box_h = h - by - foot_h - (hd ? 18 : 16);
    int32_t bot = by + box_h - (hd ? 10 : 6);
    int32_t i, px = px0 + 8, py = bot;
    char b[28];

    cv_text_on(px0, hd ? 10 : 6, hd ? &AF_M : &AF_S, "COLOR LP & FEEDBACK", T_THEME, T_SURF);
    cv_text_r(pw - px0 - 2, hd ? 12 : 6, &AF_S, N_DTIME[ti_idx], T_ACCENT, T_SURF);
    cv_rect(px0, hd ? 36 : 21, iw, 1, T_RAISE);

    cv_rrect(px0, by, iw, box_h, 4, T_BG, T_SURF);
    cv_text_on(px0 + 8, by + 6, &AF_S, "LP COLOR RESPONSE", T_MID, T_BG);
    for (i = 0; i <= 26; i++) {
        int32_t x = px0 + 8 + (i * (iw - 16)) / 26;
        int32_t cut = 6 + (col * 18) / 127;
        int32_t att = (i > cut) ? (i - cut) * (box_h - (hd ? 48 : 32)) / 16 : 0;
        int32_t y = clamp(by + (hd ? 36 : 20) + att, by + (hd ? 36 : 20), bot);
        if (i > 0) cv_line_t(px, py, x, y, c, 2);
        px = x;
        py = y;
    }

    {
        int32_t fy = h - foot_h - 8;
        int32_t bx_f = px0 + (hd ? 98 : 72), bw_f = iw - (hd ? 110 : 82);
        cv_rrect(px0, fy, iw, foot_h, 4, T_BG, T_SURF);
        str_cpy(b, "FDBK ", sizeof b);
        fmt_int(b + 5, (fb * 100 + 60) / 120);
        str_cpy(b + str_len(b), "%", sizeof b - str_len(b));
        cv_text_on(px0 + 8, fy + (hd ? 8 : 7), &AF_S, b, T_TEXT, T_BG);
        cv_rect(bx_f, fy + (hd ? 14 : 11), bw_f, hd ? 8 : 6, T_RAISE);
        cv_rect(bx_f, fy + (hd ? 14 : 11), clamp(fb * bw_f / 120, 3, bw_f), hd ? 8 : 6, fb > 105 ? T_ACCENT : c);

        str_cpy(b, "WET MIX ", sizeof b);
        fmt_int(b + 8, (mix * 100 + 63) / 127);
        str_cpy(b + str_len(b), "%", sizeof b - str_len(b));
        cv_text_on(px0 + 8, fy + (hd ? 36 : 27), &AF_S, b, T_MID, T_BG);
        cv_text_r(pw - px0 - 6, fy + (hd ? 36 : 27), &AF_S, song.g[G_SYNC] ? "SYNC" : "FREE", T_TEXT, T_BG);
    }
}

static void draw_graph_qgdly_right_480(uint16_t c, int32_t h)
{
    int32_t mode = qgd_mode();
    int32_t pitch = qgd_pitch();
    int32_t spray = qgd_spray();
    int32_t wide = qgd_wide();
    int32_t box_h = h - 76, cy = 28 + box_h / 2;
    uint32_t fr = ui.frame / 2u;
    int32_t i;
    char b[24];

    cv_text_on(10, 6, &AF_S, "PITCH GRAIN TAPS", T_THEME, T_SURF);
    cv_text_r(228, 6, &AF_S, N_QGDMODE[mode & 3], T_ACCENT, T_SURF);
    cv_rect(10, 21, 220, 1, T_RAISE);

    cv_rrect(10, 28, 220, box_h, 4, T_BG, T_SURF);
    cv_rect(120, 34, 1, box_h - 12, T_RAISE);
    for (i = 0; i < 8; i++) {
        int32_t ry = 36 + i * ((box_h - 16) / 8);
        int32_t span = 12 + ((wide * 88) / 127) * (8 - i) / 8;
        int32_t dir = (i & 1) ? 1 : -1;
        int32_t pulse = ((fr + (uint32_t)i) & 7u) == 0u;
        int32_t tx = 120 + dir * span;
        cv_rect(tx < 120 ? tx : 120, ry + 3, span, 2, T_RAISE);
        cv_rrect(clamp(tx - 4, 16, 216), ry, 8, 8, 2, pulse ? T_ACCENT : c, T_BG);
    }
    (void)cy;

    cv_rrect(10, h - 40, 220, 32, 3, T_BG, T_SURF);
    str_cpy(b, "PITCH ", sizeof b);
    if (pitch > 0) { b[6] = '+'; fmt_int(b + 7, pitch); } else fmt_int(b + 6, pitch);
    str_cpy(b + str_len(b), "st", sizeof b - str_len(b));
    cv_text_on(16, h - 32, &AF_S, b, T_TEXT, T_BG);
    str_cpy(b, "SPRAY ", sizeof b);
    fmt_int(b + 6, (spray * 100 + 63) / 127);
    str_cpy(b + str_len(b), "%", sizeof b - str_len(b));
    cv_text_r(224, h - 32, &AF_S, b, T_ACCENT, T_BG);
}

static void draw_graph_dly3_right_480(uint16_t c, int32_t h)
{
    static const char *const HL[3] = {"HD1 1.00", "HD2 1.94", "HD3 2.91"};
    int32_t pw = (int32_t)(cv_w ? cv_w : 240u);
    int32_t hd = (pw >= 340 && h >= 240);
    int32_t px0 = hd ? 12 : 10, iw = pw - 2 * px0;
    int32_t mix = clamp(song.g[G_DMIX], 0, 127);
    int32_t fb = clamp(song.g[G_DFDBK], 0, 120);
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
    int32_t ry0 = hd ? 44 : 28, r_step = hd ? 38 : 24, r_h = hd ? 30 : 20;
    int32_t sat_y = ry0 + 3 * r_step + (hd ? 8 : 4);
    int32_t sat_h = h - sat_y - (hd ? 12 : 10);
    int32_t i, px = px0 + 8, py = sat_y + sat_h / 2;

    cv_text_on(px0, hd ? 10 : 6, hd ? &AF_M : &AF_S, "TAPE HEADS & HYSTERESIS", T_THEME, T_SURF);
    cv_text_r(pw - px0 - 2, hd ? 12 : 6, &AF_S, active ? mn : "BYPASS", active ? T_ACCENT : T_DIM, T_SURF);
    cv_rect(px0, hd ? 36 : 21, iw, 1, T_RAISE);

    for (i = 0; i < 3; i++) {
        int32_t ry = ry0 + i * r_step;
        int on = active && (((mask >> i) & 1u) != 0u);
        int32_t bar_x = px0 + (hd ? 116 : 78), bar_max = iw - (hd ? 126 : 90);
        int32_t amp = on ? clamp((mix * (bar_max - i * (bar_max / 6))) / 127 + (fb / 6), 16, bar_max) : 8;
        cv_rrect(px0, ry, iw, r_h, 3, T_BG, T_SURF);
        cv_text_on(px0 + 8, ry + (r_h - AF_S.h) / 2, &AF_S, HL[i], on ? T_TEXT : T_DIM, T_BG);
        cv_rect(bar_x, ry + (r_h - (hd ? 8 : 6)) / 2, bar_max, hd ? 8 : 6, T_RAISE);
        cv_rect(bar_x, ry + (r_h - (hd ? 8 : 6)) / 2, clamp(amp, 4, bar_max), hd ? 8 : 6, on ? c : T_MID);
    }

    if (sat_h >= 40) {
        cv_rrect(px0, sat_y, iw, sat_h, 4, T_BG, T_SURF);
        cv_text_on(px0 + 8, sat_y + 6, &AF_S, "MAGNETIC TAPE SAT", T_MID, T_BG);
        for (i = 0; i <= 24; i++) {
            int32_t x = px0 + 8 + (i * (iw - 16)) / 24;
            int32_t v = (i - 12) * 32768 / 12;
            int32_t s = (sine_i((uint32_t)(v / 2) << 16) * (sat_h / 2 - (hd ? 22 : 14))) >> 15;
            int32_t y = clamp(sat_y + sat_h / 2 + 8 - s, sat_y + (hd ? 28 : 18), sat_y + sat_h - 6);
            if (i > 0) cv_line_t(px, py, x, y, rm ? T_ACCENT : T_MID, 2);
            px = x;
            py = y;
        }
    }
}

static void draw_graph_reverb_right_480(uint16_t c, int32_t h)
{
    int32_t pw = (int32_t)(cv_w ? cv_w : 240u);
    int32_t hd = (pw >= 340 && h >= 240);
    int32_t px0 = hd ? 12 : 10, iw = pw - 2 * px0;
    uint32_t rtype = (uint32_t)clamp(song.g[G_RTYPE], 0, (int32_t)NELEM(N_RTYPE) - 1);
    int32_t rsize = clamp(song.g[G_RSIZE], 0, 127);
    int32_t rdamp = clamp(song.g[G_RDAMP], 0, 127);
    int32_t locut = clamp((int32_t)ul_ext.rev_locut, 0, 127);
    int32_t foot_h = hd ? 48 : 32, by = hd ? 42 : 28;
    int32_t box_h = h - by - foot_h - (hd ? 18 : 16);
    int32_t bot = by + box_h - (hd ? 12 : 8);
    int32_t i, px = px0 + 8, py = bot;
    char b[24];

    cv_text_on(px0, hd ? 10 : 6, hd ? &AF_M : &AF_S, "REVERB EQ & EARLY TAPS", T_THEME, T_SURF);
    cv_text_r(pw - px0 - 2, hd ? 12 : 6, &AF_S, N_RTYPE[rtype], T_ACCENT, T_SURF);
    cv_rect(px0, hd ? 36 : 21, iw, 1, T_RAISE);

    cv_rrect(px0, by, iw, box_h, 4, T_BG, T_SURF);
    for (i = 0; i <= 26; i++) {
        int32_t x = px0 + 8 + (i * (iw - 16)) / 26;
        int32_t lo_c = (locut * 8) / 127;
        int32_t hi_c = 12 + ((127 - rdamp) * 14) / 127;
        int32_t drop = (i < lo_c) ? (lo_c - i) * (hd ? 18 : 12) : (i > hi_c) ? (i - hi_c) * (hd ? 15 : 10) : 0;
        int32_t y = clamp(by + (hd ? 34 : 14) + drop, by + (hd ? 30 : 12), bot);
        if (i > 0) cv_line_t(px, py, x, y, c, 2);
        px = x;
        py = y;
    }
    cv_text_on(px0 + 8, by + 6, &AF_S, "HP LOCUT / HF DAMP", T_MID, T_BG);

    {
        int32_t fy = h - foot_h - 8;
        cv_rrect(px0, fy, iw, foot_h, 4, T_BG, T_SURF);
        str_cpy(b, "DECAY ", sizeof b);
        fmt_int(b + 6, (rsize * 100 + 63) / 127);
        str_cpy(b + str_len(b), "%", sizeof b - str_len(b));
        cv_text_on(px0 + 8, fy + (foot_h - AF_S.h) / 2, &AF_S, b, T_TEXT, T_BG);
        str_cpy(b, "DAMP ", sizeof b);
        fmt_int(b + 5, (rdamp * 100 + 63) / 127);
        str_cpy(b + str_len(b), "%", sizeof b - str_len(b));
        cv_text_r(pw - px0 - 6, fy + (foot_h - AF_S.h) / 2, &AF_S, b, T_ACCENT, T_BG);
    }
}

static void ul_fmt_db10(char *dst, int32_t db10, int32_t floor10)
{
    if (db10 <= floor10) {
        str_cpy(dst, "--", 4);
        return;
    }
    int32_t neg = db10 < 0;
    int32_t a = neg ? -db10 : db10;
    uint32_t p = 0u;
    if (neg) dst[p++] = '-';
    fmt_int(dst + p, a / 10);
    p = (uint32_t)str_len(dst);
    dst[p++] = '.';
    dst[p++] = (char)('0' + (a % 10));
    dst[p] = 0;
}

static void ul_draw_lufs_card_480(int32_t x, int32_t y, int32_t w, int32_t ch, uint16_t c)
{
    char bm[10], bs[10], bi[10], btp[10], bgr[10], row1[32], row2[32];
    int32_t m10 = -700, s10 = -700, i10 = -700, tp10 = -1200, gr10 = 0;
    int32_t hd_f = (AF_S.h >= 18);
    int32_t y1 = y + (ch >= 46 ? 5 : 2);
    int32_t y2 = y + (ch >= 46 ? 29 : (hd_f ? 20 : 18));
#ifdef UNLEASHED_UL_EBUR128_H
    if (ul_lufs_master.sample_rate) {
        m10  = (int32_t)(ul_lufs_master.momentary_lufs * 10.0f);
        s10  = (int32_t)(ul_lufs_master.short_term_lufs * 10.0f);
        i10  = (int32_t)(ul_lufs_master.integrated_lufs * 10.0f);
        tp10 = (int32_t)(ul_lufs_master.true_peak_db * 10.0f);
        gr10 = (int32_t)(ul_lufs_master.gr_db * 10.0f);
    }
#endif
    ul_fmt_db10(bm, m10, -695);
    ul_fmt_db10(bs, s10, -695);
    ul_fmt_db10(bi, i10, -695);
    ul_fmt_db10(btp, tp10, -1195);
    ul_fmt_db10(bgr, gr10, 0);

    cv_rrect(x, y, w, ch, 3, T_BG, T_SURF);
    str_cpy(row1, "M:", sizeof row1); str_cpy(row1 + str_len(row1), bm, sizeof row1 - str_len(row1));
    str_cpy(row1 + str_len(row1), " S:", sizeof row1 - str_len(row1)); str_cpy(row1 + str_len(row1), bs, sizeof row1 - str_len(row1));
    str_cpy(row1 + str_len(row1), " I:", sizeof row1 - str_len(row1)); str_cpy(row1 + str_len(row1), bi, sizeof row1 - str_len(row1));
    cv_text_on(x + 8, y1, &AF_S, row1, T_TEXT, T_BG);

    str_cpy(row2, "TP:", sizeof row2); str_cpy(row2 + str_len(row2), btp, sizeof row2 - str_len(row2));
    str_cpy(row2 + str_len(row2), " GR:", sizeof row2 - str_len(row2)); str_cpy(row2 + str_len(row2), bgr, sizeof row2 - str_len(row2));
    cv_text_r(x + w - 8, y1, &AF_S, row2, (tp10 > -10 || gr10 > 5) ? T_ACCENT : T_MID, T_BG);

    if (ch >= 34) {
        int32_t bw_l = (w - 24) / 2;
        int32_t lu_off = hd_f ? 52 : 36;
        int32_t gr_off = hd_f ? 34 : 24;
        int32_t bar_h = hd_f ? 7 : 5;
        int32_t bar_y = y2 + (AF_S.h - bar_h) / 2;
        int32_t bar_lw = bw_l - lu_off - 4;
        int32_t bar_rw = bw_l - gr_off - 4;
        int32_t m_fill = clamp((m10 + 600) * bar_lw / 600, 0, bar_lw);
        int32_t gr_fill = clamp(gr10 * bar_rw / 180, 0, bar_rw);
        if (bar_lw < 16) bar_lw = 16;
        if (bar_rw < 16) bar_rw = 16;
        cv_text_on(x + 8, y2, &AF_S, "LUFS", T_DIM, T_BG);
        cv_rect(x + 8 + lu_off, bar_y, bar_lw, bar_h, T_RAISE);
        if (m_fill > 0) cv_rect(x + 8 + lu_off, bar_y, clamp(m_fill, 2, bar_lw), bar_h, c);
        cv_text_on(x + 16 + bw_l, y2, &AF_S, "GR", T_DIM, T_BG);
        cv_rect(x + 16 + bw_l + gr_off, bar_y, bar_rw, bar_h, T_RAISE);
        if (gr_fill > 0) cv_rect(x + 16 + bw_l + gr_off, bar_y, clamp(gr_fill, 2, bar_rw), bar_h, T_ACCENT);
    }
}

static void draw_graph_after_right_480(uint16_t c, int32_t h)
{
    int32_t on, tm, amt, damp, i, box_h = h - 116, bot = 28 + box_h - 8;
    int32_t scan_i;
    uint32_t fr = ui.frame / 2u;
    char b[24];

    afb_ensure_defaults();
    on = afb_cfg.on != 0u;
    tm = clamp((int32_t)afb_cfg.time, 10, 60);
    amt = clamp((int32_t)afb_cfg.amt, 0, 127);
    damp = clamp((int32_t)afb_cfg.damp, 0, 127);
    scan_i = (on && amt > 0 && song.playing) ? (int32_t)(fr % 12u) : -1;

    cv_text_on(10, 6, &AF_S, "FDN TANK & LUFS", T_THEME, T_SURF);
    cv_text_r(228, 6, &AF_S, on ? "SHIMMER ON" : "BYPASS", on ? T_ACCENT : T_DIM, T_SURF);
    cv_rect(10, 21, 220, 1, T_RAISE);

    cv_rrect(10, 28, 220, box_h, 4, T_BG, T_SURF);
    for (i = 0; i < 12; i++) {
        int32_t bx = 18 + i * 17;
        int32_t bh = ((box_h - 22) * (64 - i * (65 - tm) / 14)) / 64;
        bh = clamp(bh - (i * damp / 36), 4, box_h - 18);
        cv_rrect(bx, bot - bh, 12, bh, 2, (i == scan_i || ((i & 3) == 3 && on)) ? T_ACCENT : on ? c : T_RAISE, T_BG);
    }

    ul_draw_lufs_card_480(10, h - 80, 220, 34, c);

    cv_rrect(10, h - 40, 220, 32, 3, T_BG, T_SURF);
    str_cpy(b, "TIME ", sizeof b);
    fmt_int(b + 5, tm);
    str_cpy(b + str_len(b), "s", sizeof b - str_len(b));
    cv_text_on(16, h - 32, &AF_S, b, T_TEXT, T_BG);
    str_cpy(b, "SEND ", sizeof b);
    fmt_int(b + 5, (amt * 100 + 63) / 127);
    str_cpy(b + str_len(b), "%", sizeof b - str_len(b));
    cv_text_r(224, h - 32, &AF_S, b, on ? T_ACCENT : T_DIM, T_BG);
}

static void draw_graph_master_right_480(const track_t *t, uint16_t c, int32_t h)
{
    int32_t pw = (int32_t)(cv_w ? cv_w : 240u);
    int32_t hd = (pw >= 340 && h >= 240);
    int32_t px0 = hd ? 12 : 10, iw = pw - 2 * px0;
    int32_t comp_mode = clamp(song.g[G_DRLVL], 0, 5);
    int32_t warm = clamp((int32_t)ul_ext.warm_amt, 0, 127);
    int32_t bmono = clamp((int32_t)ul_ext.bass_mono, 0, 127);
    int32_t duck = clamp(song.g[G_DRREV], 0, 127);
    int32_t lufs_h = hd ? 56 : 34, foot_h = hd ? 78 : 58, by = hd ? 42 : 28;
    int32_t curve_h = h - by - lufs_h - foot_h - (hd ? 28 : 22);
    int32_t cx = pw / 2, cy = by + curve_h / 2;
    int32_t i, px = px0 + 8, py = cy;
    char b[28];
    (void)t;

    cv_text_on(px0, hd ? 10 : 6, hd ? &AF_M : &AF_S, "WARM / LUFS / LIMITER", T_THEME, T_SURF);
    cv_text_r(pw - px0 - 2, hd ? 12 : 6, &AF_S, N_MCOMP[comp_mode], comp_mode ? T_ACCENT : T_DIM, T_SURF);
    cv_rect(px0, hd ? 36 : 21, iw, 1, T_RAISE);

    if (curve_h >= 40) {
        int32_t amp = (curve_h - (hd ? 28 : 18)) / 2;
        cv_rrect(px0, by, iw, curve_h, 4, T_BG, T_SURF);
        cv_rect(px0 + 6, cy, iw - 12, 1, T_RAISE);
        cv_rect(cx, by + 4, 1, curve_h - 8, T_RAISE);
        cv_text_on(px0 + 8, by + 6, &AF_S, "WARM SAT", warm ? T_ACCENT : T_MID, T_BG);
        for (i = 0; i <= 24; i++) {
            int32_t x = px0 + 8 + (i * (iw - 16)) / 24;
            int32_t v = (i - 12) * 32768 / 12;
            int32_t sat = (sine_i((uint32_t)(v / 2) << 16) * amp) >> 15;
            int32_t lin = (v * amp) >> 15;
            int32_t out = lin + ((sat - lin) * warm) / 127;
            int32_t y = clamp(cy - out, by + 6, by + curve_h - 6);
            if (i > 0) cv_line_t(px, py, x, y, warm ? T_ACCENT : c, 2);
            px = x;
            py = y;
        }
    }

    ul_draw_lufs_card_480(px0, h - foot_h - lufs_h - (hd ? 16 : 14), iw, lufs_h, c);

    {
        int32_t fy = h - foot_h - 8;
        cv_rrect(px0, fy, iw, foot_h, 4, T_BG, T_SURF);
        str_cpy(b, "BMONO ", sizeof b);
        fmt_int(b + 6, bmono ? (bmono * 220 / 127 + 40) : 0);
        str_cpy(b + str_len(b), "Hz", sizeof b - str_len(b));
        cv_text_on(px0 + 8, fy + (hd ? 6 : 6), &AF_S, b, bmono ? T_TEXT : T_DIM, T_BG);
        cv_text_r(pw - px0 - 6, fy + (hd ? 6 : 6), &AF_S, ul_mlim.on ? "LIM ON" : "LIM OFF",
                  ul_mlim.on ? T_ACCENT : T_DIM, T_BG);

        /* Phase correlation bar (-1 .. +1) */
        {
            int32_t bar_y = fy + (hd ? 34 : 24), bar_w = iw - 16;
            int32_t corr_w = clamp((bmono ? 48 : 80) * bar_w / 208, 6, bar_w / 2 - 4);
            cv_rect(px0 + 8, bar_y, bar_w, hd ? 8 : 6, T_RAISE);
            cv_rect(cx, bar_y, corr_w, hd ? 8 : 6, c);
        }

        str_cpy(b, "COMP:", sizeof b);
        str_cpy(b + 5, N_MCOMP[comp_mode], sizeof b - 5);
        cv_text_on(px0 + 8, fy + foot_h - (hd ? 26 : 18), &AF_S, b, T_MID, T_BG);
        str_cpy(b, "DUCK ", sizeof b);
        fmt_int(b + 5, (duck * 100 + 63) / 127);
        str_cpy(b + str_len(b), "%", sizeof b - str_len(b));
        cv_text_r(pw - px0 - 6, fy + foot_h - (hd ? 26 : 18), &AF_S, b, duck ? T_ACCENT : T_DIM, T_BG);
    }
}

static void draw_graph_arp_right_480(const page_t *pg, const track_t *t, uint16_t c, int32_t h)
{
    uint32_t ti = trk_index(t) % NTRK;
    const ul_arp_cfg_t *ac = &ul_arp_cfg[ti];
    const ul_arp_rt_t *ar = &ul_arp_rt[ti];
    int32_t pw = (int32_t)(cv_w ? cv_w : 240u);
    int32_t hd = (pw >= 340 && h >= 240);
    int32_t px0 = hd ? 12 : 10, iw = pw - 2 * px0;
    int32_t foot_h = hd ? 48 : 32, by = hd ? 42 : 28;
    int32_t box_h = h - by - foot_h - (hd ? 18 : 16);
    int32_t fy = h - foot_h - 8;
    uint32_t fr = ui.frame / 2u, i;
    char b[28];

    if (pg->graph == GR_ARP) {
        int32_t bot = by + box_h - 6;
        int32_t step_x = (iw - 16) / 8;
        cv_text_on(px0, hd ? 10 : 6, hd ? &AF_M : &AF_S, "OCTAVE TRAIL & GATE", T_THEME, T_SURF);
        cv_text_r(pw - px0 - 2, hd ? 12 : 6, &AF_S, N_AMODE[t->p[P_AMODE] % NELEM(N_AMODE)], T_ACCENT, T_SURF);
        cv_rect(px0, hd ? 36 : 21, iw, 1, T_RAISE);
        cv_rrect(px0, by, iw, box_h, 4, T_BG, T_SURF);
        for (i = 0u; i < 8u; i++) {
            uint8_t hn = ar->hist_note[(ar->hist_w + 16u - 1u - i) & 15u];
            int32_t oct_r = clamp(t->p[P_AOCT], 1, 4);
            int arp_run = (song.playing || t->nheld > 0u || t->arp_note > 0u);
            int32_t nh = hn ? ((int32_t)(hn % 36u) * (box_h - 24)) / 36
                            : (int32_t)((i * 7u + (arp_run ? fr : 0u)) % (uint32_t)(box_h - 32));
            int32_t bx = px0 + 8 + (int32_t)i * step_x;
            int32_t bw = clamp(t->p[P_AGATE] * (step_x - 4) / 127, 4, step_x - 4);
            int32_t n_by = clamp(bot - 10 - nh, by + 8, bot - (hd ? 14 : 10));
            (void)oct_r;
            cv_rrect(bx, n_by, bw, hd ? 12 : 8, 2, i == 0u ? T_ACCENT : c, T_BG);
        }
        cv_rrect(px0, fy, iw, foot_h, 4, T_BG, T_SURF);
        str_cpy(b, "OCT ", sizeof b);
        fmt_int(b + 4, t->p[P_AOCT]);
        cv_text_on(px0 + 8, fy + (foot_h - AF_S.h) / 2, &AF_S, b, T_TEXT, T_BG);
        str_cpy(b, "HELD ", sizeof b);
        fmt_int(b + 5, (int32_t)t->nheld);
        cv_text_r(pw - px0 - 6, fy + (foot_h - AF_S.h) / 2, &AF_S, b, T_ACCENT, T_BG);
    } else if (pg->graph == GR_ARP2) {
        int32_t gx_step = (iw - 12) / 4, gw = gx_step - (hd ? 10 : 8);
        int32_t gy_step = (box_h - 14) / 4, gh_c = clamp(gy_step - (hd ? 10 : 6), 14, hd ? 60 : 24);
        cv_text_on(px0, hd ? 10 : 6, hd ? &AF_M : &AF_S, "PROBABILITY & SWING MATRIX", T_THEME, T_SURF);
        cv_text_r(pw - px0 - 2, hd ? 12 : 6, &AF_S, t->p[P_AMODE] ? "ACTIVE" : "OFF", t->p[P_AMODE] ? T_ACCENT : T_DIM, T_SURF);
        cv_rect(px0, hd ? 36 : 21, iw, 1, T_RAISE);
        cv_rrect(px0, by, iw, box_h, 4, T_BG, T_SURF);
        for (i = 0u; i < 16u; i++) {
            int32_t gx = px0 + 10 + (int32_t)(i & 3u) * gx_step;
            int32_t gy = by + 10 + (int32_t)(i >> 2) * gy_step;
            int32_t prob = clamp(t->p[P_APROB], 0, 100);
            int arp_run = (song.playing || t->nheld > 0u || t->arp_note > 0u);
            uint32_t step_p = arp_run ? fr : 0u;
            int hit = ((i * 37u + step_p / 2u) % 100u) < (uint32_t)prob;
            uint16_t bg = (arp_run && i == (step_p % 16u)) ? T_ACCENT : hit ? c : T_RAISE;
            cv_rrect(gx, gy, gw, gh_c, 3, bg, T_BG);
        }
        cv_rrect(px0, fy, iw, foot_h, 4, T_BG, T_SURF);
        str_cpy(b, "SWG ", sizeof b);
        fmt_int(b + 4, t->p[P_ASWING]);
        str_cpy(b + str_len(b), "%  PRB ", sizeof b - str_len(b));
        fmt_int(b + str_len(b), t->p[P_APROB]);
        str_cpy(b + str_len(b), "%", sizeof b - str_len(b));
        cv_text_on(px0 + 8, fy + (foot_h - AF_S.h) / 2, &AF_S, b, T_TEXT, T_BG);
    } else if (pg->graph == GR_FUMI_ARP) {
        const ul_fumi_trk_t *f = &ul_ext.fumi[ti];
        int32_t ta = clamp(fumi_ta_lvl(f), 0, 100);
        int32_t jit = clamp(fumi_jitter_pct(f), 0, 100);
        int32_t gap = clamp(fumi_pair_gap(f), 30, 50);
        int32_t bot = by + box_h - 8, step_x = (iw - 16) / 8, bw_k = step_x - (hd ? 10 : 8);
        uint32_t cur_st = (song.playing || t->nheld > 0u || t->arp_note > 0u) ? ((ui.frame / 4u) % 8u) : 0u;
        cv_text_on(px0, hd ? 10 : 6, hd ? &AF_M : &AF_S, "KA-TA & OROSHI PROFILE", T_THEME, T_SURF);
        cv_text_r(pw - px0 - 2, hd ? 12 : 6, &AF_S, f->oro_len ? "OROSHI" : "KA-TA", f->oro_len ? T_ACCENT : T_MID, T_SURF);
        cv_rect(px0, hd ? 36 : 21, iw, 1, T_RAISE);
        cv_rrect(px0, by, iw, box_h, 4, T_BG, T_SURF);
        for (i = 0u; i < 8u; i++) {
            int32_t bx = px0 + 10 + (int32_t)i * step_x;
            int32_t bh = ((i & 1u) ? (18 + ta * 70 / 100) : 72) * (box_h - 24) / 100;
            uint16_t col = (i == cur_st) ? T_ACCENT : (i & 1u) ? T_MID : c;
            cv_rrect(bx, bot - bh, bw_k, bh, 2, col, T_BG);
        }
        cv_rrect(px0, fy, iw, foot_h, 4, T_BG, T_SURF);
        str_cpy(b, "GAP ", sizeof b); fmt_int(b + 4, gap);
        str_cpy(b + str_len(b), "%  JIT ", sizeof b - str_len(b)); fmt_int(b + str_len(b), jit);
        str_cpy(b + str_len(b), "%", sizeof b - str_len(b));
        cv_text_on(px0 + 8, fy + (foot_h - AF_S.h) / 2, &AF_S, b, T_TEXT, T_BG);
    } else if (pg->graph == GR_ARP_PRO) {
        int32_t cx = pw / 2, cy = by + box_h / 2, rad = clamp((box_h - 28) / 2, 18, hd ? 120 : 52);
        uint32_t k_pul = ac->euclid_k ? clamp((int32_t)ac->euclid_k, 1, 16) : 5u;
        int32_t s_step = (iw - 8) / 8, sw = s_step - (hd ? 6 : 4);
        int32_t r_sz = hd ? 12 : 8;
        cv_text_on(px0, hd ? 10 : 6, hd ? &AF_M : &AF_S, "EUCLID & SNAPSHOTS", T_THEME, T_SURF);
        cv_text_r(pw - px0 - 2, hd ? 12 : 6, &AF_S, "SV 1..8", T_ACCENT, T_SURF);
        cv_rect(px0, hd ? 36 : 21, iw, 1, T_RAISE);
        cv_rrect(px0, by, iw, box_h, 4, T_BG, T_SURF);
        for (i = 0u; i < 16u; i++) {
            uint32_t th = i * (0xFFFFFFFFu / 16u);
            int32_t px = cx + ((sine_i(th + 0x40000000u) * rad) >> 15);
            int32_t py = cy + ((sine_i(th) * rad) >> 15);
            int hit = ul_arp_euclid_hit(i, k_pul, 16u);
            int arp_run = (song.playing || t->nheld > 0u || t->arp_note > 0u);
            uint16_t nc = (arp_run && i == ((t->arp_idx + fr) % 16u)) ? T_ACCENT : hit ? c : T_RAISE;
            cv_rrect(px - r_sz / 2, py - r_sz / 2, r_sz, r_sz, 3, nc, T_BG);
        }
        for (i = 0u; i < 8u; i++) {
            int32_t sx = px0 + 4 + (int32_t)i * s_step;
            int vld = ul_arp_snap[ti][i].valid != 0u;
            int32_t sh = hd ? 36 : 24, sy = h - sh - (hd ? 12 : 12);
            cv_rrect(sx, sy, sw, sh, 3, (i == (uint32_t)ar->snap_sel) ? T_ACCENT : vld ? c : T_BG, T_SURF);
            b[0] = 'S'; b[1] = (char)('1' + i); b[2] = 0;
            cv_text_in(sx, sy + (sh - AF_S.h) / 2, sw, &AF_S, b,
                       (i == (uint32_t)ar->snap_sel) ? T_INK : vld ? ((c == T_DIM) ? T_TEXT : T_INK) : T_DIM,
                       (i == (uint32_t)ar->snap_sel) ? T_ACCENT : vld ? c : T_BG);
        }
    } else if (pg->graph == GR_ARP_SEQ) {
        uint32_t plen = clamp((int32_t)ar->seq_pat_len, 4, 16);
        int32_t step_x = (iw - 16) / (int32_t)plen;
        int32_t nw = clamp(step_x - 4, 8, 22), nh = hd ? 14 : 8;
        cv_text_on(px0, hd ? 10 : 6, hd ? &AF_M : &AF_S, "SEQUENCE ARP LANES", T_THEME, T_SURF);
        cv_text_r(pw - px0 - 2, hd ? 12 : 6, &AF_S, ac->pat_src ? "USER/FAC" : "TRK SEQ", T_ACCENT, T_SURF);
        cv_rect(px0, hd ? 36 : 21, iw, 1, T_RAISE);
        cv_rrect(px0, by, iw, box_h, 4, T_BG, T_SURF);
        for (i = 0u; i < plen; i++) {
            int32_t bx = px0 + 8 + (int32_t)i * step_x;
            int32_t ny = by + 16 + (int32_t)(((i * 5u + (uint32_t)ac->entropy) & 7u) * ((uint32_t)(box_h - 36) / 8u));
            int arp_run = (song.playing || t->nheld > 0u || t->arp_note > 0u);
            int cur = (i == ((uint32_t)ar->seq_step % plen)) || (arp_run && i == (fr % plen));
            cv_rrect(bx, clamp(ny, by + 8, by + box_h - nh - 6), nw, nh, 2, cur ? T_ACCENT : c, T_BG);
        }
        cv_rrect(px0, fy, iw, foot_h, 4, T_BG, T_SURF);
        str_cpy(b, "ENTR ", sizeof b); fmt_int(b + 5, ac->entropy);
        str_cpy(b + str_len(b), "%  OFF ", sizeof b - str_len(b)); fmt_int(b + str_len(b), ac->step_off);
        cv_text_on(px0 + 8, fy + (foot_h - AF_S.h) / 2, &AF_S, b, T_TEXT, T_BG);
    } else {
        /* GR_ARP_TAP */
        int32_t piv_x = pw / 2, piv_y = by + (hd ? 24 : 12);
        uint32_t ph = (song.playing || ar->tap_cnt > 0u) ? (fr * 0x0A000000u) : 0u;
        int32_t swing_w = hd ? 112 : 64;
        int32_t bob_x = piv_x + ((sine_i(ph) * swing_w) >> 15);
        int32_t bob_y = piv_y + clamp(box_h - (hd ? 64 : 34), 24, hd ? 220 : 96);
        int32_t bob_r = hd ? 9 : 6;
        cv_text_on(px0, hd ? 10 : 6, hd ? &AF_M : &AF_S, "TAP PENDULUM & DRIFT", T_THEME, T_SURF);
        str_cpy(b, "BPM ", sizeof b); fmt_int(b + 4, ar->tap_bpm ? (int32_t)ar->tap_bpm : song.g[G_BPM]);
        cv_text_r(pw - px0 - 2, hd ? 12 : 6, &AF_S, b, T_ACCENT, T_SURF);
        cv_rect(px0, hd ? 36 : 21, iw, 1, T_RAISE);
        cv_rrect(px0, by, iw, box_h, 4, T_BG, T_SURF);
        cv_line_t(piv_x, piv_y, bob_x, bob_y, c, hd ? 3 : 2);
        cv_rrect(bob_x - bob_r, bob_y - bob_r, bob_r * 2, bob_r * 2, bob_r, T_ACCENT, T_BG);
        cv_rrect(px0, fy, iw, foot_h, 4, T_BG, T_SURF);
        str_cpy(b, "DRIFT ", sizeof b); fmt_int(b + 6, ac->step_drift);
        str_cpy(b + str_len(b), "%", sizeof b - str_len(b));
        cv_text_on(px0 + 8, fy + (foot_h - AF_S.h) / 2, &AF_S, b, T_TEXT, T_BG);
        str_cpy(b, "TAPS ", sizeof b); fmt_int(b + 5, ar->tap_cnt);
        cv_text_r(pw - px0 - 6, fy + (foot_h - AF_S.h) / 2, &AF_S, b, T_MID, T_BG);
    }
}

static void draw_graph_cext_right_480(const track_t *t, uint16_t c, int32_t h)
{
    static const uint8_t BLACK[12] = {0, 1, 0, 1, 0, 0, 1, 0, 1, 0, 1, 0};
    uint32_t ti = trk_index(t) % NTRK, i;
    const cext_cfg_t *cfg = &cext_cfg[ti];
    const cext_st_t *st = &cext_st[ti];
    int32_t kh = h - 98;
    char b[28];

    cv_text_on(10, 6, &AF_S, "VOICING KEYBOARD MATRIX", T_THEME, T_SURF);
    cv_text_r(228, 6, &AF_S, N_CSRC[cfg->src % 5u], cfg->src ? T_ACCENT : T_DIM, T_SURF);
    cv_rect(10, 21, 220, 1, T_RAISE);

    cv_rrect(10, 28, 220, kh, 4, T_BG, T_SURF);
    for (i = 0u; i < 12u; i++) {
        int32_t kx = 18 + (int32_t)i * 17;
        int is_ext = 0;
        uint32_t j;
        for (j = 0u; j < st->nactive; j++)
            if ((st->active[j] % 12u) == i) is_ext = 1;
        {
            uint16_t col = is_ext ? T_ACCENT : BLACK[i] ? T_RAISE : c;
            cv_rrect(kx, BLACK[i] ? 34 : 52, 13, clamp(kh - 32, 24, 68), 2, col, T_BG);
        }
    }

    cv_rrect(10, h - 62, 220, 54, 3, T_BG, T_SURF);
    str_cpy(b, "EXT ", sizeof b);
    str_cpy(b + 4, N_CEXT[cfg->ext % 3u], sizeof b - 4);
    cv_text_on(16, h - 55, &AF_S, b, T_TEXT, T_BG);
    cv_text_r(224, h - 55, &AF_S, N_CMODE[cfg->mode & 1u], T_ACCENT, T_BG);
    str_cpy(b, "ACTIVE NOTES ", sizeof b);
    fmt_int(b + 13, (int32_t)st->nactive);
    cv_text_on(16, h - 31, &AF_S, b, T_MID, T_BG);
}

static void draw_graph_clock_right_480(uint16_t c, int32_t h)
{
    static const char *const DIVS[6] = {"1/1", "1/2", "1/4", "1/8", "1/16", "1/32"};
    int32_t pw = (int32_t)(cv_w ? cv_w : 240u);
    int32_t hd = (pw >= 340 && h >= 240);
    int32_t px0 = hd ? 12 : 10, iw = pw - 2 * px0;
    int32_t foot_h = hd ? 48 : 28, ry0 = hd ? 44 : 28;
    int32_t row_step = (h - ry0 - foot_h - (hd ? 18 : 14)) / 6;
    int32_t row_h = clamp(row_step - (hd ? 8 : 4), 16, hd ? 46 : 24);
    uint32_t fr = ui.frame / 2u, i;
    char b[24];

    cv_text_on(px0, hd ? 10 : 6, hd ? &AF_M : &AF_S, "SYNC & DIVIDER MATRIX", T_THEME, T_SURF);
    cv_text_r(pw - px0 - 2, hd ? 12 : 6, &AF_S, N_CLOCK[song.g[G_CLOCK] % NELEM(N_CLOCK)], T_ACCENT, T_SURF);
    cv_rect(px0, hd ? 36 : 21, iw, 1, T_RAISE);

    for (i = 0u; i < 6u; i++) {
        int32_t ry = ry0 + (int32_t)i * row_step;
        int32_t bx = px0 + (hd ? 84 : 66), bw = iw - (hd ? 98 : 82);
        int32_t bh = hd ? 10 : 6;
        int pulse = song.playing && ((((fr * (1u << (i > 3u ? 3u : i))) >> 2) & 1u) != 0u);
        cv_rrect(px0, ry, iw, row_h, 3, T_BG, T_SURF);
        cv_text_on(px0 + 8, ry + (row_h - AF_S.h) / 2, &AF_S, DIVS[i], T_TEXT, T_BG);
        cv_rect(bx, ry + (row_h - bh) / 2, bw, bh, T_RAISE);
        cv_rect(bx, ry + (row_h - bh) / 2, pulse ? bw : (bw / 5), bh, pulse ? T_ACCENT : c);
    }

    {
        int32_t fy = h - foot_h - 8;
        cv_rrect(px0, fy, iw, foot_h, 4, T_BG, T_SURF);
        str_cpy(b, "BPM ", sizeof b); fmt_int(b + 4, song.g[G_BPM]);
        cv_text_on(px0 + 8, fy + (foot_h - AF_S.h) / 2, &AF_S, b, T_TEXT, T_BG);
        str_cpy(b, "SWING ", sizeof b); fmt_int(b + 6, song.g[G_SWING]);
        str_cpy(b + str_len(b), "%", sizeof b - str_len(b));
        cv_text_r(pw - px0 - 6, fy + (foot_h - AF_S.h) / 2, &AF_S, b, T_MID, T_BG);
    }
}

static void draw_graph_env_right_480(const page_t *pg, const track_t *t, uint16_t c, int32_t h)
{
    uint32_t ti = trk_index(t) % NTRK;
    const ul_skiff_trk_t *sk = &ul_ext.sk[ti];
    int32_t e1[4] = {t->p[P_ATK], t->p[P_DEC], t->p[P_SUS], t->p[P_REL]};
    int32_t e2[4] = {sk->eg2_atk, sk->eg2_dec, sk->eg2_sus, sk->eg2_rel};
    static const char *const E_LBL[4] = {"ATK", "DEC", "SUS", "REL"};
    int32_t pw = (int32_t)(cv_w ? cv_w : 240u);
    int32_t hd = (pw >= 340 && h >= 240);
    int32_t px0 = hd ? 12 : 10, iw = pw - 2 * px0;
    int32_t foot_h = hd ? 48 : 30, ry0 = hd ? 44 : 28;
    int32_t row_step = (h - ry0 - foot_h - (hd ? 18 : 16)) / 4;
    int32_t row_h = clamp(row_step - (hd ? 10 : 6), 22, hd ? 68 : 32);
    int32_t i;
    char b[24];
    (void)pg;

    cv_text_on(px0, hd ? 10 : 6, hd ? &AF_M : &AF_S, "ENV 1 vs ENV 2 MATRIX", T_THEME, T_SURF);
    cv_text_r(pw - px0 - 2, hd ? 12 : 6, &AF_S, t->p[P_ESYNC] ? "SYNC" : "MS", T_ACCENT, T_SURF);
    cv_rect(px0, hd ? 36 : 21, iw, 1, T_RAISE);

    for (i = 0; i < 4; i++) {
        int32_t ry = ry0 + i * row_step;
        int32_t bx = px0 + (hd ? 68 : 44), bw_m = iw - (hd ? 122 : 84);
        int32_t w1 = clamp(e1[i] * bw_m / 127, 4, bw_m);
        int32_t w2 = clamp(e2[i] * bw_m / 127, 4, bw_m);
        int32_t bh = hd ? 10 : 5;
        int32_t b1_y = ry + (hd ? 14 : 5), b2_y = ry + (hd ? 34 : 13);
        cv_rrect(px0, ry, iw, row_h, 3, T_BG, T_SURF);
        cv_text_on(px0 + 8, ry + (row_h - AF_S.h) / 2, &AF_S, E_LBL[i], T_TEXT, T_BG);
        cv_rect(bx, b1_y, bw_m, bh, T_RAISE);
        cv_rect(bx, b1_y, w1, bh, c);
        cv_rect(bx, b2_y, bw_m, bh, T_RAISE);
        cv_rect(bx, b2_y, w2, bh, T_ACCENT);
        fmt_int(b, e1[i]);
        cv_text_r(pw - px0 - 6, ry + (row_h - AF_S.h) / 2, &AF_S, b, T_MID, T_BG);
    }

    {
        int32_t fy = h - foot_h - 8;
        cv_rrect(px0, fy, iw, foot_h, 4, T_BG, T_SURF);
        cv_text_on(px0 + 8, fy + (foot_h - AF_S.h) / 2, &AF_S, "E1:THM  E2:ACC", T_MID, T_BG);
        str_cpy(b, "T", sizeof b); b[1] = (char)('1' + ti); b[2] = 0;
        cv_text_r(pw - px0 - 6, fy + (foot_h - AF_S.h) / 2, &AF_S, b, T_TEXT, T_BG);
    }
}

static void draw_graph_lfo_right_480(const page_t *pg, const track_t *t, uint16_t c, int32_t h)
{
    uint32_t ti = trk_index(t) % NTRK, i;
    int32_t pw = (int32_t)(cv_w ? cv_w : 240u);
    int32_t hd = (pw >= 340 && h >= 240);
    int32_t px0 = hd ? 12 : 10, iw = pw - 2 * px0;
    int32_t foot_h = hd ? 48 : 32, by = hd ? 42 : 28;
    int32_t box_h = h - by - foot_h - (hd ? 18 : 16);
    int32_t fy = h - foot_h - 8;
    int32_t cx = pw / 2, cy = by + box_h / 2, rad = clamp((box_h - 24) / 2, 18, hd ? 124 : 52);
    uint32_t fr = ui.frame / 2u;
    int32_t px = cx, py = cy;
    char b[24];
    (void)pg;

    lfo2_ensure_defaults();
#ifdef UNLEASHED_UL_V100_SERUM2_H
    if (pg->graph == GR_LFO && t->p[P_LWAVE] >= 8) {
        int32_t wave = t->p[P_LWAVE];
        ul_lfo_v100_ensure(ti, 0u);
        const ul_lfo_v100_t *st = &ul_lfo_v100[ti][0];
        if (wave == 10) {
            int32_t x0 = px0 + 8, pw_b = iw - 16, y0 = by + 6, ph_b = box_h - 12;
            cv_text_on(px0, hd ? 10 : 6, hd ? &AF_M : &AF_S, "PATH 2D XY SPLINE", T_THEME, T_SURF);
            cv_text_r(pw - px0 - 2, hd ? 12 : 6, &AF_S, "PATH2D", T_ACCENT, T_SURF);
            cv_rect(px0, hd ? 36 : 21, iw, 1, T_RAISE);
            cv_rrect(px0, by, iw, box_h, 4, T_BG, T_SURF);
            cv_rect(px0 + 6, cy, iw - 12, 1, T_RAISE);
            cv_rect(cx, by + 4, 1, box_h - 8, T_RAISE);
            for (i = 0u; i <= 64u; i++) {
                int32_t qx = 0, qy = 0;
                uint32_t ph_s = (i & 63u) << 26;
                ul_lfo_path2d_eval(st, ph_s, &qx, &qy);
                int32_t nx = clamp(x0 + ((qx + 32768) * pw_b) / 65535, px0 + 4, px0 + iw - 4);
                int32_t ny = clamp(y0 + ph_b - ((qy + 32768) * ph_b) / 65535, by + 4, by + box_h - 4);
                if (i > 0u) cv_line_t(px, py, nx, ny, c, 2);
                px = nx; py = ny;
            }
            for (i = 0u; i < UL_PATH2D_NODES; i++) {
                int32_t nx = clamp(x0 + (st->x[i] * pw_b) / 100, px0 + 4, px0 + iw - 4);
                int32_t ny = clamp(y0 + ph_b - (st->y[i] * ph_b) / 100, by + 4, by + box_h - 4);
                cv_rect(nx - 2, ny - 2, 5, 5, (i == 0u) ? T_ACCENT : T_TEXT);
            }
            {
                int32_t lx = clamp(x0 + ((st->path_x_q15 + 32768) * pw_b) / 65535, px0 + 4, px0 + iw - 4);
                int32_t ly = clamp(y0 + ph_b - ((st->path_y_q15 + 32768) * ph_b) / 65535, by + 4, by + box_h - 4);
                cv_rrect(lx - 3, ly - 3, 7, 7, 2, T_ACCENT, T_BG);
            }
            cv_rrect(px0, fy, iw, foot_h, 4, T_BG, T_SURF);
            cv_text_on(px0 + 8, fy + (foot_h - AF_S.h) / 2, &AF_S, "DRAG NODE", T_TEXT, T_BG);
            str_cpy(b, "PRE ", sizeof b);
            fmt_int(b + 4, (int32_t)st->preset + 1);
            cv_text_r(pw - px0 - 6, fy + (foot_h - AF_S.h) / 2, &AF_S, b, T_ACCENT, T_BG);
            return;
        } else {
            float lx = st->lx, ly = st->ly, lz = st->lz;
            float rx = st->rx, ry = st->ry, rz = st->rz;
            float dt_l = 0.015f, dt_r = 0.055f;
            cv_text_on(px0, hd ? 10 : 6, hd ? &AF_M : &AF_S, "CHAOS ATTRACTOR", T_THEME, T_SURF);
            cv_text_r(pw - px0 - 2, hd ? 12 : 6, &AF_S, N_LWAVE[wave % NELEM(N_LWAVE)], T_ACCENT, T_SURF);
            cv_rect(px0, hd ? 36 : 21, iw, 1, T_RAISE);
            cv_rrect(px0, by, iw, box_h, 4, T_BG, T_SURF);
            cv_rect(px0 + 6, cy, iw - 12, 1, T_RAISE);
            cv_rect(cx, by + 4, 1, box_h - 8, T_RAISE);
            for (i = 0u; i <= 72u; i++) {
                int32_t nx, ny;
                if (wave == 8) {
                    float k1x = 10.0f * (ly - lx), k1y = lx * (28.0f - lz) - ly, k1z = lx * ly - 2.6666667f * lz;
                    float mx = lx + dt_l * k1x, my = ly + dt_l * k1y, mz = lz + dt_l * k1z;
                    float k2x = 10.0f * (my - mx), k2y = mx * (28.0f - mz) - my, k2z = mx * my - 2.6666667f * mz;
                    lx = fm_clampf(lx + 0.5f * dt_l * (k1x + k2x), -50.0f, 50.0f);
                    ly = fm_clampf(ly + 0.5f * dt_l * (k1y + k2y), -50.0f, 50.0f);
                    lz = fm_clampf(lz + 0.5f * dt_l * (k1z + k2z), -5.0f, 75.0f);
                    nx = clamp(cx + (int32_t)(lx * (float)rad * (1.0f / 22.0f)), px0 + 4, px0 + iw - 4);
                    ny = clamp(cy - (int32_t)((lz - 24.0f) * (float)rad * (1.0f / 22.0f)), by + 4, by + box_h - 4);
                } else {
                    float k1x = -ry - rz, k1y = rx + 0.2f * ry, k1z = 0.2f + rz * (rx - 5.7f);
                    float mx = rx + dt_r * k1x, my = ry + dt_r * k1y, mz = rz + dt_r * k1z;
                    float k2x = -my - mz, k2y = mx + 0.2f * my, k2z = 0.2f + mz * (mx - 5.7f);
                    rx = fm_clampf(rx + 0.5f * dt_r * (k1x + k2x), -30.0f, 30.0f);
                    ry = fm_clampf(ry + 0.5f * dt_r * (k1y + k2y), -30.0f, 30.0f);
                    rz = fm_clampf(rz + 0.5f * dt_r * (k1z + k2z), -2.0f, 45.0f);
                    nx = clamp(cx + (int32_t)(rx * (float)rad * (1.0f / 12.0f)), px0 + 4, px0 + iw - 4);
                    ny = clamp(cy - (int32_t)(ry * (float)rad * (1.0f / 12.0f)), by + 4, by + box_h - 4);
                }
                if (i > 0u) cv_line_t(px, py, nx, ny, (i & 1u) ? c : T_ACCENT, 2);
                px = nx; py = ny;
            }
            {
                int32_t dx_cur = (wave == 8)
                    ? clamp(cx + (int32_t)(st->lx * (float)rad * (1.0f / 22.0f)), px0 + 4, px0 + iw - 4)
                    : clamp(cx + (int32_t)(st->rx * (float)rad * (1.0f / 12.0f)), px0 + 4, px0 + iw - 4);
                int32_t dy_cur = (wave == 8)
                    ? clamp(cy - (int32_t)((st->lz - 24.0f) * (float)rad * (1.0f / 22.0f)), by + 4, by + box_h - 4)
                    : clamp(cy - (int32_t)(st->ry * (float)rad * (1.0f / 12.0f)), by + 4, by + box_h - 4);
                cv_rrect(dx_cur - 3, dy_cur - 3, 7, 7, 2, T_ACCENT, T_BG);
            }
            cv_rrect(px0, fy, iw, foot_h, 4, T_BG, T_SURF);
            str_cpy(b, "L1:", sizeof b); fmt_int(b + 3, t->p[P_LRATE]);
            cv_text_on(px0 + 8, fy + (foot_h - AF_S.h) / 2, &AF_S, b, T_TEXT, T_BG);
            str_cpy(b, "RK2:", sizeof b); fmt_int(b + 4, (int32_t)st->rate);
            cv_text_r(pw - px0 - 6, fy + (foot_h - AF_S.h) / 2, &AF_S, b, T_ACCENT, T_BG);
            return;
        }
    }
#endif
    cv_text_on(px0, hd ? 10 : 6, hd ? &AF_M : &AF_S, "LFO 1 x LFO 2 LISSAJOUS", T_THEME, T_SURF);
    cv_text_r(pw - px0 - 2, hd ? 12 : 6, &AF_S, N_LWAVE[t->p[P_LWAVE] % NELEM(N_LWAVE)], T_ACCENT, T_SURF);
    cv_rect(px0, hd ? 36 : 21, iw, 1, T_RAISE);

    cv_rrect(px0, by, iw, box_h, 4, T_BG, T_SURF);
    cv_rect(px0 + 6, cy, iw - 12, 1, T_RAISE);
    cv_rect(cx, by + 4, 1, box_h - 8, T_RAISE);
    {
        uint32_t r1 = 1u + (uint32_t)t->p[P_LRATE] / 24u;
        uint32_t r2 = 1u + (uint32_t)lfo2_cfg[ti].p[L2_RATE] / 24u;
        uint32_t ph_live = t->lfo_ph ? t->lfo_ph : (song.playing ? (fr * 0x05000000u) : 0u);
        for (i = 0u; i <= 32u; i++) {
            uint32_t ph1 = i * r1 * 0x08000000u + ph_live;
            uint32_t ph2 = i * r2 * 0x08000000u + ((uint32_t)lfo2_cfg[ti].p[L2_PHASE] << 25) + lfo2_st[ti].ph;
            int32_t nx = cx + ((sine_i(ph1) * rad) >> 15);
            int32_t ny = cy + ((sine_i(ph2) * rad) >> 15);
            if (i > 0u) cv_line_t(px, py, nx, ny, (i & 1u) ? c : T_ACCENT, 2);
            px = nx;
            py = ny;
        }
        {
            int32_t lx = clamp(cx + ((t->lfo_val * rad) >> 15), px0 + 4, px0 + iw - 4);
            int32_t ly = clamp(cy + ((lfo2_st[ti].val * rad) >> 15), by + 4, by + box_h - 4);
            cv_rrect(lx - 3, ly - 3, 7, 7, 3, T_ACCENT, T_BG);
        }
    }

    cv_rrect(px0, fy, iw, foot_h, 4, T_BG, T_SURF);
    str_cpy(b, "L1:", sizeof b); fmt_int(b + 3, t->p[P_LRATE]);
    str_cpy(b + str_len(b), "  L2:", sizeof b - str_len(b)); fmt_int(b + str_len(b), lfo2_cfg[ti].p[L2_RATE]);
    cv_text_on(px0 + 8, fy + (foot_h - AF_S.h) / 2, &AF_S, b, T_TEXT, T_BG);
    cv_text_r(pw - px0 - 6, fy + (foot_h - AF_S.h) / 2, &AF_S, N_LWAVE[lfo2_cfg[ti].p[L2_WAVE] % NELEM(N_LWAVE)], T_MID, T_BG);
}

static void draw_graph_scl_right_480(const page_t *pg, const track_t *t, uint16_t c, int32_t h)
{
    static const uint8_t BLACK[12] = {0, 1, 0, 1, 0, 0, 1, 0, 1, 0, 1, 0};
    uint32_t ti = trk_index(t) % NTRK, mask = scale_mask(t), i;
    int32_t pw = (int32_t)(cv_w ? cv_w : 240u);
    int32_t hd = (pw >= 340 && h >= 240);
    int32_t px0 = hd ? 12 : 10, iw = pw - 2 * px0;
    int32_t foot_h = hd ? 48 : 34, by = hd ? 42 : 28;
    int32_t kh = h - by - foot_h - (hd ? 18 : 16);
    int32_t step_x = (iw - 16) / 12, kw = step_x - (hd ? 5 : 4);
    int32_t kx0 = px0 + (iw - 12 * step_x) / 2;
    char b[24];
    (void)pg;

    cv_text_on(px0, hd ? 10 : 6, hd ? &AF_M : &AF_S, "SCALE KEYBOARD MAP", T_THEME, T_SURF);
    cv_text_r(pw - px0 - 2, hd ? 12 : 6, &AF_S, N_NOTE[t->p[P_ROOT] % 12u], T_ACCENT, T_SURF);
    cv_rect(px0, hd ? 36 : 21, iw, 1, T_RAISE);

    cv_rrect(px0, by, iw, kh, 4, T_BG, T_SURF);
    for (i = 0u; i < 12u; i++) {
        uint32_t deg = (i + 12u - (uint32_t)t->p[P_ROOT]) % 12u;
        int in_scl = ((mask >> deg) & 1u) != 0u;
        uint16_t col = (deg == 0u) ? T_ACCENT : in_scl ? c : T_RAISE;
        int32_t kx = kx0 + (int32_t)i * step_x;
        int32_t key_h = clamp(kh - (hd ? 64 : 32), 24, hd ? 180 : 68);
        int32_t ky = by + (BLACK[i] ? (hd ? 14 : 6) : (hd ? 46 : 24));
        cv_rrect(kx, ky, kw, key_h, 3, col, T_BG);
    }

    {
        int32_t fy = h - foot_h - 8;
        cv_rrect(px0, fy, iw, foot_h, 4, T_BG, T_SURF);
        cv_text_on(px0 + 8, fy + (foot_h - AF_S.h) / 2, &AF_S, N_CHRD[t->p[P_CHRD] % NELEM(N_CHRD)], T_TEXT, T_BG);
        str_cpy(b, "QNT:", sizeof b);
        str_cpy(b + 4, N_QUANT[t->p[P_QUANT] % NELEM(N_QUANT)], sizeof b - 4);
        cv_text_r(pw - px0 - 6, fy + (foot_h - AF_S.h) / 2, &AF_S, b, T_MID, T_BG);
    }
    (void)ti;
}

static void draw_graph_save_right_480(const page_t *pg, const track_t *t, uint16_t c, int32_t h)
{
    uint32_t ti = trk_index(t) % NTRK, i;
    static const char *const ML[8] = {"TIMB", "ENV", "FILT", "CHAR", "MOTN", "SPAC", "DRIV", "PTCH"};
    int32_t pw = (int32_t)(cv_w ? cv_w : 240u);
    int32_t hd = (pw >= 340 && h >= 240);
    int32_t px0 = hd ? 12 : 10, iw = pw - 2 * px0;
    int32_t foot_h = hd ? 48 : 30, by0 = hd ? 44 : 28;
    int32_t row_step = (h - by0 - foot_h - (hd ? 18 : 16)) / 4;
    int32_t cell_h = clamp(row_step - (hd ? 10 : 6), 22, hd ? 68 : 30);
    int32_t col_gap = hd ? 10 : 4, cell_w = (iw - col_gap) / 2;
    char b[24];
    (void)pg;

    cv_text_on(px0, hd ? 10 : 6, hd ? &AF_M : &AF_S, "TRACK MACRO MATRIX", T_THEME, T_SURF);
    str_cpy(b, "TRK ", sizeof b);
    fmt_int(b + 4, (int32_t)ti + 1);
    cv_text_r(pw - px0 - 2, hd ? 12 : 6, &AF_S, b, T_ACCENT, T_SURF);
    cv_rect(px0, hd ? 36 : 21, iw, 1, T_RAISE);

    for (i = 0u; i < 8u; i++) {
        int32_t col_i = (int32_t)(i & 1u), row_i = (int32_t)(i >> 1);
        int32_t bx = px0 + col_i * (cell_w + col_gap), by = by0 + row_i * row_step;
        int32_t mv = clamp((int32_t)ul_mac_v[ti][i], -100, 100);
        int32_t bar_w = cell_w - 14;
        int32_t fill = clamp((mv + 100) * bar_w / 200, 3, bar_w);
        cv_rrect(bx, by, cell_w, cell_h, 3, T_BG, T_SURF);
        cv_text_on(bx + 7, by + (hd ? 8 : 3), &AF_S, ML[i], mv ? T_TEXT : T_MID, T_BG);
        fmt_int(b, mv);
        cv_text_r(bx + cell_w - 7, by + (hd ? 8 : 3), &AF_S, b, mv ? T_ACCENT : T_DIM, T_BG);
        cv_rect(bx + 7, by + cell_h - (hd ? 16 : 9), bar_w, hd ? 7 : 4, T_RAISE);
        cv_rect(bx + 7, by + cell_h - (hd ? 16 : 9), fill, hd ? 7 : 4, mv ? c : T_MID);
    }

    {
        int32_t fy = h - foot_h - 8;
        cv_rrect(px0, fy, iw, foot_h, 4, T_BG, T_SURF);
        cv_text_on(px0 + 8, fy + (foot_h - AF_S.h) / 2, &AF_S, song.playing ? "TRANSPORT RUN" : "IDLE",
                   song.playing ? T_ACCENT : T_MID, T_BG);
        cv_text_r(pw - px0 - 6, fy + (foot_h - AF_S.h) / 2, &AF_S, pg->title, T_TEXT, T_BG);
    }
}

#ifdef UNLEASHED_UL_V100_SERUM2_H
static int ul_scene_mat_has_activity(void)
{
    uint32_t r, col;
    if (!ul_scene_mat.inited)
        return 0;
    if (ul_scene_mat.active_scene < UL_SMAT4_SCENES)
        return 1;
    for (r = 0u; r < NTRK; r++) {
        if (ul_scene_mat.playing_col[r] < UL_SMAT4_SCENES ||
            ul_scene_mat.queued_col[r] < UL_SMAT4_SCENES)
            return 1;
        for (col = 0u; col < UL_SMAT4_SCENES; col++)
            if (ul_scene_mat.clip_pat[r][col] != 0u)
                return 1;
    }
    return 0;
}

static void draw_graph_scene_mat_right_480(const page_t *pg, const track_t *t, uint16_t c, int32_t h)
{
    static const char *const Q_NM[5] = {"OFF", "1/4", "1B", "2B", "4B"};
    uint32_t ti = trk_index(t) % NTRK, r, col;
    int32_t pw = (int32_t)(cv_w ? cv_w : 240u);
    int32_t hd = (pw >= 340 && h >= 240);
    int32_t px0 = hd ? 12 : 10, iw = pw - 2 * px0;
    int32_t hdr_y = hd ? 42 : 28;
    int32_t hdr_h = hd ? 24 : 16;
    int32_t foot_h = hd ? 42 : 26;
    int32_t rows_top = hdr_y + hdr_h + (hd ? 8 : 4);
    uint32_t t0 = hd ? 0u : ((ti / 4u) * 4u);
    uint32_t nshow = hd ? NTRK : 4u;
    int32_t avail_h = h - foot_h - (hd ? 16 : 12) - rows_top;
    int32_t pitch_y = clamp(avail_h / (int32_t)nshow, 18, hd ? 35 : 30);
    int32_t cell_h = pitch_y - (hd ? 6 : 4);
    int32_t trk_w = hd ? 48 : 26, col_x0 = px0 + trk_w + (hd ? 8 : 4);
    int32_t col_step = (iw - trk_w - (hd ? 8 : 4)) / (int32_t)UL_SMAT4_SCENES;
    int32_t col_w = col_step - (hd ? 6 : 4);
    char b[24];
    (void)c;

    ul_scene_mat_ensure();
    if (pg->fam != FAM_SEQ) {
        cv_text_on(px0, hd ? 10 : 6, hd ? &AF_M : &AF_S, "SCENE MATRIX 4x4", T_THEME, T_SURF);
        if (ul_scene_mat.active_scene < UL_SMAT4_SCENES) {
            str_cpy(b, "SCN ", sizeof b);
            b[4] = (char)('1' + ul_scene_mat.active_scene);
            b[5] = 0;
        } else {
            str_cpy(b, "IDLE", sizeof b);
        }
        cv_text_r(pw - px0 - 2, hd ? 12 : 6, &AF_S, b, ul_scene_mat.active_scene < UL_SMAT4_SCENES ? T_ACCENT : T_MID, T_SURF);
        cv_rect(px0, hd ? 36 : 21, iw, 1, T_RAISE);
    }

    cv_text_on(px0 + 4, hdr_y + (hdr_h - AF_S.h) / 2, &AF_S, "TRK", T_MID, T_SURF);
    for (col = 0u; col < UL_SMAT4_SCENES; col++) {
        int32_t sx = col_x0 + (int32_t)col * col_step;
        int act = (ul_scene_mat.active_scene == col);
        uint16_t sbg = act ? T_THEME : T_BG;
        uint16_t sfg = act ? T_INK : T_TEXT;
        str_cpy(b, "S", sizeof b);
        b[1] = (char)('1' + col);
        b[2] = 0;
        cv_rrect(sx, hdr_y, col_w, hdr_h, 3, sbg, T_SURF);
        cv_text_in(sx, hdr_y + (hdr_h - AF_S.h) / 2, col_w, &AF_S, b, sfg, sbg);
    }

    for (r = 0u; r < nshow; r++) {
        uint32_t trk_i = t0 + r;
        int32_t ry = rows_top + (int32_t)r * pitch_y;
        str_cpy(b, "T", sizeof b);
        b[1] = (char)('1' + trk_i);
        b[2] = 0;
        cv_rrect(px0, ry, trk_w, cell_h, 3, T_BG, T_SURF);
        cv_text_in(px0, ry + (cell_h - AF_S.h) / 2, trk_w, &AF_S, b, (trk_i == ti) ? T_TRK(trk_i) : T_MID, T_BG);

        for (col = 0u; col < UL_SMAT4_SCENES; col++) {
            int32_t cx = col_x0 + (int32_t)col * col_step;
            int is_play = (ul_scene_mat.playing_col[trk_i] == col);
            int is_queue = (ul_scene_mat.queued_col[trk_i] == col);
            uint8_t pat = ul_scene_mat.clip_pat[trk_i][col];
            uint16_t bgc = is_play ? T_TRK(trk_i) : (is_queue ? T_ACCENT : T_BG);
            uint16_t fgc = (is_play || is_queue) ? T_INK : (pat ? T_TEXT : T_MID);
            if (pat > 0u) {
                b[0] = 'P';
                fmt_int(b + 1, (int32_t)pat);
            } else if (is_play) {
                str_cpy(b, ">>", sizeof b);
            } else if (is_queue) {
                str_cpy(b, "Q", sizeof b);
            } else {
                str_cpy(b, "--", sizeof b);
            }
            cv_rrect(cx, ry, col_w, cell_h, 3, bgc, T_SURF);
            if (!is_play && !is_queue && pat > 0u)
                cv_frame(cx, ry, col_w, cell_h, T_RAISE);
            cv_text_in(cx, ry + (cell_h - AF_S.h) / 2, col_w, &AF_S, b, fgc, bgc);
        }
    }

    {
        int32_t fy = h - foot_h - 8;
        cv_rrect(px0, fy, iw, foot_h, 4, T_BG, T_SURF);
        str_cpy(b, "Q:", sizeof b);
        str_cpy(b + 2, Q_NM[ul_scene_mat.quant % 5u], sizeof b - 2);
        cv_text_on(px0 + 8, fy + (foot_h - AF_S.h) / 2, &AF_S, b, T_TEXT, T_BG);
        cv_text_r(pw - px0 - 6, fy + (foot_h - AF_S.h) / 2, &AF_S, "[STOP]", T_ACCENT, T_BG);
    }
}
#endif

static void draw_graph_edit_right_480(const page_t *pg, const track_t *t, uint32_t ti, int32_t h);
#include "unleashed/ul_ui_w3_480.h"

static void draw_graph_edit_right_480(const page_t *pg, const track_t *t, uint32_t ti, int32_t h)
{
    ul_w3_draw_edit_right_480(pg, t, ti, T_TRK(ti), h);
}

static void ul_nlock_v2_ui_graph_left(uint32_t c)
{
    uint32_t ti = song.sel % NTRK, i;
    uint16_t tc = T_TRK(ti);
    int32_t h = (int32_t)graph_h(), pw_cv = (int32_t)(cv_w ? cv_w : 240u);
    int32_t hd = (pw_cv >= 340 && h >= 240);
    int32_t px0 = hd ? 12 : 10, iw = pw_cv - 2 * px0;
    uint8_t sel_nt, base;
    int32_t ky0, kh, bh, kx0, kstep, kw, bw;
    char b[40], num[10], n_lo[8], n_hi[8];

    ul_modpro_ensure_defaults();
    ul_nlock_v2_ensure_defaults();
    if (h < 210) {
        ul_modpro_ui_graph(GR_NLOCK, c);
        return;
    }

    cv_oy = 0;
    sel_nt = ul_nlock_ui_note[ti] & 127u;
    base   = (uint8_t)clamp((int32_t)ul_nlock_ui_oct[ti], 0, 96);
    ky0    = hd ? 42 : 26;
    kh     = hd ? 156 : 104;
    bh     = (kh * 58) / 100;
    kstep  = (iw - (hd ? 4 : 0)) / 14;
    kw     = kstep - (hd ? 3 : 2);
    bw     = hd ? 16 : 10;
    kx0    = (pw_cv - 14 * kstep) / 2;

    cv_text_on(px0, hd ? 10 : 5, hd ? &AF_M : &AF_S, "NOTE LOCK", tc, T_SURF);
    {
        int32_t ax = hd ? 164 : 94, aw = hd ? 42 : 28, ah = hd ? 24 : 17, ay = hd ? 8 : 4;
        cv_rrect(ax, ay, aw, ah, 3, T_RAISE, T_SURF);
        cv_text_in(ax, ay + (ah - AF_S.h) / 2, aw, &AF_S, "<", T_TEXT, T_RAISE);
        cv_rrect(ax + aw + 6, ay, aw, ah, 3, T_RAISE, T_SURF);
        cv_text_in(ax + aw + 6, ay + (ah - AF_S.h) / 2, aw, &AF_S, ">", T_TEXT, T_RAISE);
    }
    fmt_int(b, ul_nlock_has[ti]);
    str_cpy(b + str_len(b), "/24", sizeof b - str_len(b));
    cv_text_r(pw_cv - px0, hd ? 12 : 5, &AF_S, b, ul_nlock_has[ti] ? T_ACCENT : T_MID, T_SURF);

    /* 2-Octave Keyboard Map (14 white keys + 10 black keys) */
    for (i = 0u; i < 14u; i++) {
        uint8_t nt = (uint8_t)(base + (i / 7u) * 12u + NLOCK_W_OFF[i % 7u]);
        int8_t klut = (nt < 128u) ? ul_nlock_lut[ti][nt] : 0;
        const ul_nlock_rule_t *kr = (klut > 0) ? &ul_nlock[ti][(uint32_t)(klut - 1)] : 0;
        int locked = (kr && kr->active);
        int has_v2 = (locked && kr->var_id > 0u);
        int sel    = (nt == sel_nt);
        int32_t kx = kx0 + (int32_t)i * kstep;
        uint16_t fill = sel ? T_ACCENT : (locked ? T_THEME : T_RAISE);
        cv_rrect(kx, ky0, kw, kh, 2, fill, T_SURF);
        if (locked)
            cv_rect(kx + kw / 2 - 2, ky0 + kh - 10, 5, 5, sel ? T_INK : (has_v2 ? T_TEXT : T_ACCENT));
    }
    for (i = 0u; i < 10u; i++) {
        uint32_t oct = i / 5u, idx5 = i % 5u;
        uint8_t nt = (uint8_t)(base + oct * 12u + NLOCK_B_OFF[idx5]);
        int8_t klut = (nt < 128u) ? ul_nlock_lut[ti][nt] : 0;
        const ul_nlock_rule_t *kr = (klut > 0) ? &ul_nlock[ti][(uint32_t)(klut - 1)] : 0;
        int locked = (kr && kr->active);
        int has_v2 = (locked && kr->var_id > 0u);
        int sel    = (nt == sel_nt);
        int32_t wpos = (int32_t)oct * 7 + NLOCK_B_WPOS[idx5];
        int32_t bx = kx0 + wpos * kstep + kstep - bw / 2 - 1;
        uint16_t fill = sel ? T_ACCENT : (locked ? tc : T_BG);
        cv_rrect(bx, ky0, bw, bh, 2, fill, T_SURF);
        if (!sel && !locked)
            cv_frame(bx, ky0, bw, bh, T_DIM);
        if (locked)
            cv_rect(bx + bw / 2 - 2, ky0 + bh - 8, 4, 4, sel ? T_INK : (has_v2 ? T_TEXT : T_ACCENT));
    }

    {
        int8_t lut = ul_nlock_lut[ti][sel_nt];
        const ul_nlock_rule_t *r = (lut > 0) ? &ul_nlock[ti][(uint32_t)(lut - 1)] : 0;
        int on = (r && r->active);
        uint8_t vid = (on && r->var_id <= UL_NLOCK_VAR_MAX) ? r->var_id : 0u;
        const ul_nlock_var_t *vr = (vid > 0u && ul_nlock_vars[ti][vid - 1u].active)
                                   ? &ul_nlock_vars[ti][vid - 1u] : 0;
        uint8_t ui_vi = vid ? (uint8_t)(vid - 1u) : (ul_nlock_ui_var[ti] % UL_NLOCK_VAR_MAX);
        int32_t sy = ky0 + kh + (hd ? 12 : 6);
        int32_t row_h = hd ? 34 : 22;
        uint32_t shown = 0u;
        int32_t sx = px0 + (hd ? 8 : 4);

        note_name(n_lo, base);
        note_name(n_hi, (uint32_t)clamp((int32_t)base + 23, 0, 127));
        note_name(num, sel_nt);

        cv_rrect(px0, sy, iw, row_h, 3, T_BG, T_SURF);
        str_cpy(b, num, sizeof b);
        str_cpy(b + str_len(b), " [", sizeof b - str_len(b));
        str_cpy(b + str_len(b), n_lo, sizeof b - str_len(b));
        str_cpy(b + str_len(b), "-", sizeof b - str_len(b));
        str_cpy(b + str_len(b), n_hi, sizeof b - str_len(b));
        str_cpy(b + str_len(b), "]", sizeof b - str_len(b));
        cv_text_on(px0 + 8, sy + (row_h - AF_S.h) / 2, &AF_S, b, T_TEXT, T_BG);

        if (vid > 0u) {
            str_cpy(b, "V", sizeof b);
            if (vid < 10u) str_cpy(b + str_len(b), "0", sizeof b - str_len(b));
            fmt_int(num, vid);
            str_cpy(b + str_len(b), num, sizeof b - str_len(b));
            if (vr && vr->route_trk < NTRK) {
                str_cpy(b + str_len(b), "->T", sizeof b - str_len(b));
                fmt_int(num, (int32_t)vr->route_trk + 1);
                str_cpy(b + str_len(b), num, sizeof b - str_len(b));
            }
            cv_text_r(pw_cv - px0 - 6, sy + (row_h - AF_S.h) / 2, &AF_S, b, T_ACCENT, T_BG);
        } else {
            cv_text_r(pw_cv - px0 - 6, sy + (row_h - AF_S.h) / 2, &AF_S, on ? "LOCKED" : "FREE",
                      on ? T_ACCENT : T_DIM, T_BG);
        }

        /* Exact proportions kept for NOTE LOCK touch buttons */
        sy += row_h + (hd ? 10 : 7);
        {
            int32_t cw_b = hd ? 120 : 72, bw_b = iw - cw_b - 8;
            cv_rrect(px0, sy, bw_b, row_h, 3, T_RAISE, T_SURF);
            cv_text_in(px0, sy + (row_h - AF_S.h) / 2, bw_b, &AF_S,
                       ul_nlock_ui_page[ti] ? "K2-4: RES/PAN/LCK" : "K2-4: CUT/ENV/TUN", T_TEXT, T_RAISE);
            cv_rrect(px0 + bw_b + 8, sy, cw_b, row_h, 3, T_BG, T_SURF);
            cv_text_in(px0 + bw_b + 8, sy + (row_h - AF_S.h) / 2, cw_b, &AF_S, "CLR KEY",
                       on ? T_WARN : T_DIM, T_BG);
        }

        /* Per-note lock slot list (top) + VAR 1..16 selector strip (bottom) */
        sy += row_h + (hd ? 10 : 4);
        if (sy + (hd ? 74 : 42) <= h - 2) {
            int32_t slot_h = hd ? 32 : 19;
            int32_t pill_w = hd ? 86 : 51;
            int32_t pill_h = hd ? 24 : 15;
            cv_rrect(px0, sy, iw, slot_h, 3, T_BG, T_SURF);
            for (i = 0u; i < UL_NLOCK_MAX && shown < 4u; i++) {
                const ul_nlock_rule_t *sr = &ul_nlock[ti][i];
                if (!sr->active)
                    continue;
                note_name(num, sr->note);
                str_cpy(b, num, sizeof b);
                if (sr->var_id > 0u && sr->var_id <= UL_NLOCK_VAR_MAX) {
                    const ul_nlock_var_t *svr = &ul_nlock_vars[ti][sr->var_id - 1u];
                    if (svr->active && svr->route_trk < NTRK) {
                        str_cpy(b + str_len(b), ":T", sizeof b - str_len(b));
                        fmt_int(num, (int32_t)svr->route_trk + 1);
                        str_cpy(b + str_len(b), num, sizeof b - str_len(b));
                    } else {
                        str_cpy(b + str_len(b), ":V", sizeof b - str_len(b));
                        fmt_int(num, sr->var_id);
                        str_cpy(b + str_len(b), num, sizeof b - str_len(b));
                    }
                }
                {
                    int is_cur = (sr->note == sel_nt);
                    if (sx + pill_w <= px0 + iw - 4) {
                        cv_rrect(sx, sy + (slot_h - pill_h) / 2, pill_w, pill_h, 2, is_cur ? T_ACCENT : T_RAISE, T_BG);
                        cv_text_in(sx, sy + (slot_h - AF_S.h) / 2, pill_w, &AF_S, b,
                                   is_cur ? T_INK : T_TEXT, is_cur ? T_ACCENT : T_RAISE);
                        sx += pill_w + (hd ? 6 : 3);
                        shown++;
                    }
                }
            }
            if (!shown)
                cv_text_in(px0, sy + (slot_h - AF_S.h) / 2, iw, &AF_S, "SLOTS: TAP KEY + DRAG", T_DIM, T_BG);

            sy += slot_h + (hd ? 8 : 3);
            {
                int32_t vh = h - (hd ? 8 : 4) - sy;
                int32_t vx0 = px0 + (hd ? 68 : 38), vstep = (iw - (hd ? 74 : 44)) / (int32_t)UL_NLOCK_VAR_MAX;
                int32_t vw = vstep - 2, box_vh = clamp(vh - (hd ? 12 : 8), 12, hd ? 26 : 16);
                int32_t box_vy = sy + (vh - box_vh) / 2;
                cv_rrect(px0, sy, iw, vh, 3, T_BG, T_SURF);
                cv_text_on(px0 + 6, sy + (vh - AF_S.h) / 2, &AF_S, "V1-16", vid ? T_ACCENT : T_MID, T_BG);
                for (i = 0u; i < UL_NLOCK_VAR_MAX; i++) {
                    int v_act = ul_nlock_vars[ti][i].active != 0u;
                    int v_sel = (i == ui_vi);
                    int32_t vx = vx0 + (int32_t)i * vstep;
                    uint16_t vcol = v_sel ? T_ACCENT : (v_act ? T_THEME : T_RAISE);
                    cv_rrect(vx, box_vy, vw, box_vh, 2, vcol, T_BG);
                    if (v_act)
                        cv_rect(vx + vw / 2 - 2, box_vy + box_vh / 2 - 2, 4, 4, v_sel ? T_INK : T_ACCENT);
                }
            }
        }
    }
}

static void ul_nlock_v2_ui_graph_right(uint32_t c)
{
    uint32_t ti = song.sel % NTRK, i;
    uint16_t tc = T_TRK(ti);
    int32_t h = (int32_t)graph_h(), pw_cv = (int32_t)(cv_w ? cv_w : 240u);
    int32_t hd = (pw_cv >= 340 && h >= 240);
    int32_t px0 = hd ? 12 : 10, iw = pw_cv - 2 * px0;
    char b[40], num[10];
    uint8_t nt, vid;
    int8_t lut;
    const ul_nlock_rule_t *r;
    const ul_nlock_var_t *vr;
    int on;

    ul_modpro_ensure_defaults();
    ul_nlock_v2_ensure_defaults();
    if (h < 210) {
        ul_modpro_ui_graph_right(GR_NLOCK, c);
        return;
    }

    nt  = ul_nlock_ui_note[ti] & 127u;
    lut = ul_nlock_lut[ti][nt];
    r   = (lut > 0) ? &ul_nlock[ti][(uint32_t)(lut - 1)] : 0;
    on  = (r && r->active);
    vid = (on && r->var_id <= UL_NLOCK_VAR_MAX) ? r->var_id : 0u;
    vr  = (vid > 0u && ul_nlock_vars[ti][vid - 1u].active) ? &ul_nlock_vars[ti][vid - 1u] : 0;

    {
        static const char *const LBL[5] = {"CUTOFF", "RESO", "ENV", "PAN", "TUNE"};
        int32_t eff_cut = clamp((r ? r->cut_off : 0) + (vr ? vr->cut_off : 0), -64, 63);
        int32_t eff_res = clamp((r ? r->res_off : 0) + (vr ? vr->res_off : 0), -64, 63);
        int32_t eff_env = r ? r->env_off : 0;
        int32_t eff_pan = clamp((r ? r->pan_off : 0) + (vr ? vr->pan_off : 0), -64, 63);
        int32_t eff_tun = clamp((r ? r->tune_st : 0) + (vr ? vr->tune_st : 0), -24, 24);
        int32_t vals[5] = {eff_cut, eff_res, eff_env, eff_pan, eff_tun};
        int32_t maxv[5] = {64, 64, 64, 64, 24};
        int32_t ry0 = hd ? 46 : 32, rstep = hd ? 46 : 34, rh = hd ? 38 : 28;
        int32_t st_w = hd ? 92 : 62, st_h = hd ? 24 : 18;

        note_name(num, nt);
        str_cpy(b, "NOTE: ", sizeof b);
        str_cpy(b + 6, num, sizeof b - 6);
        str_cpy(b + str_len(b), " (#", sizeof b - str_len(b));
        fmt_int(num, nt);
        str_cpy(b + str_len(b), num, sizeof b - str_len(b));
        str_cpy(b + str_len(b), ")", sizeof b - str_len(b));
        cv_text_on(px0, hd ? 10 : 6, &AF_M, b, T_THEME, T_SURF);

        if (vid > 0u) {
            str_cpy(b, "V", sizeof b);
            if (vid < 10u) str_cpy(b + str_len(b), "0", sizeof b - str_len(b));
            fmt_int(num, vid);
            str_cpy(b + str_len(b), num, sizeof b - str_len(b));
            str_cpy(b + str_len(b), " LCK", sizeof b - str_len(b));
        } else {
            str_cpy(b, on ? "LOCKED" : "DEFAULT", sizeof b);
        }
        cv_rrect(pw_cv - px0 - st_w, hd ? 9 : 5, st_w, st_h, 3, on ? T_ACCENT : T_RAISE, T_SURF);
        cv_text_in(pw_cv - px0 - st_w, (hd ? 9 : 5) + (st_h - AF_S.h) / 2, st_w, &AF_S, b,
                   on ? T_INK : T_DIM, on ? T_ACCENT : T_RAISE);
        cv_rect(px0, hd ? 38 : 27, iw, 1, T_RAISE);

        for (i = 0u; i < 5u; i++) {
            int32_t ry = ry0 + (int32_t)i * rstep;
            int32_t bx = px0 + (hd ? 88 : 62), bar_w = iw - (hd ? 138 : 112);
            int32_t mid_x = bx + bar_w / 2;
            int32_t v  = vals[i];
            int32_t bw = (v * (bar_w / 2 - 2)) / maxv[i];
            int32_t bh = hd ? 10 : 8;
            if (ry + rh > h - (hd ? 84 : 38)) break;
            cv_rrect(px0, ry, iw, rh, 3, T_BG, T_SURF);
            cv_text_on(px0 + 8, ry + (rh - AF_S.h) / 2, &AF_S, LBL[i], v ? T_TEXT : T_MID, T_BG);
            cv_rrect(bx, ry + (rh - bh) / 2, bar_w, bh, 2, T_RAISE, T_BG);
            cv_rect(mid_x, ry + (rh - bh) / 2 - 2, 1, bh + 4, T_DIM);
            if (bw > 0)      cv_rrect(mid_x, ry + (rh - bh) / 2 + 1, bw, bh - 2, 1, tc, T_RAISE);
            else if (bw < 0) cv_rrect(mid_x + bw, ry + (rh - bh) / 2 + 1, -bw, bh - 2, 1, T_ACCENT, T_RAISE);
            mp_fmt_signed(num, v);
            cv_text_r(pw_cv - px0 - 6, ry + (rh - AF_S.h) / 2, &AF_S, num, v ? T_ACCENT : T_DIM, T_BG);
        }

        /* NOTE LOCK v2 Variation / E1..E4 / Route Track Readout */
        if (h >= 236) {
            int32_t vy = hd ? 284 : 202;
            int32_t r2_off = hd ? 42 : 18;
            cv_rrect(px0, vy, iw, h - (hd ? 8 : 4) - vy, 4, T_BG, T_SURF);

            if (vr) {
                str_cpy(b, vr->label[0] ? vr->label : "VAR", sizeof b);
                str_cpy(b + str_len(b), " RT:", sizeof b - str_len(b));
                if (vr->route_trk < NTRK) {
                    str_cpy(b + str_len(b), "T", sizeof b - str_len(b));
                    fmt_int(num, (int32_t)vr->route_trk + 1);
                    str_cpy(b + str_len(b), num, sizeof b - str_len(b));
                } else {
                    str_cpy(b + str_len(b), "SELF", sizeof b - str_len(b));
                }
                if (vr->dual_sub_eng < DU_ENG_N) {
                    str_cpy(b + str_len(b), " B", sizeof b - str_len(b));
                    fmt_int(num, (int32_t)vr->dual_sub_eng);
                    str_cpy(b + str_len(b), num, sizeof b - str_len(b));
                }
            } else {
                str_cpy(b, "VAR --  RT:SELF", sizeof b);
            }
            cv_text_on(px0 + 8, vy + (hd ? 12 : 4), &AF_S, b, vr ? T_ACCENT : T_MID, T_BG);

            str_cpy(b, "C", sizeof b);
            mp_fmt_signed(num, eff_cut);
            str_cpy(b + str_len(b), num, sizeof b - str_len(b));
            str_cpy(b + str_len(b), " T", sizeof b - str_len(b));
            mp_fmt_signed(num, eff_tun);
            str_cpy(b + str_len(b), num, sizeof b - str_len(b));
            cv_text_r(pw_cv - px0 - 6, vy + (hd ? 12 : 4), &AF_S, b, (eff_cut || eff_tun) ? T_TEXT : T_DIM, T_BG);

            b[0] = 0;
            for (i = 0u; i < 4u; i++) {
                if (i) str_cpy(b + str_len(b), " ", sizeof b - str_len(b));
                str_cpy(b + str_len(b), "E", sizeof b - str_len(b));
                fmt_int(num, (int32_t)i + 1);
                str_cpy(b + str_len(b), num, sizeof b - str_len(b));
                str_cpy(b + str_len(b), ":", sizeof b - str_len(b));
                if (vr && (vr->e_mask & (1u << i))) {
                    fmt_int(num, vr->e[i]);
                    str_cpy(b + str_len(b), num, sizeof b - str_len(b));
                } else {
                    str_cpy(b + str_len(b), "--", sizeof b - str_len(b));
                }
            }
            cv_text_on(px0 + 8, vy + r2_off, &AF_S, b, (vr && (vr->e_mask & 0x0Fu)) ? T_THEME : T_DIM, T_BG);
            if (vr && (vr->e_mask & 0xF0u))
                cv_text_r(pw_cv - px0 - 6, vy + r2_off, &AF_S, "+5..8", T_ACCENT, T_BG);
            else if (vr && vr->vel_scale && vr->vel_scale != 100u) {
                fmt_int(num, vr->vel_scale);
                str_cpy(b, num, sizeof b);
                str_cpy(b + str_len(b), "%", sizeof b - str_len(b));
                cv_text_r(pw_cv - px0 - 6, vy + r2_off, &AF_S, b, T_TEXT, T_BG);
            }
        }
    }
}

#if FELUCCA_UNLEASHED
/* Dedicated right-pane Phrase Previewer & touch buttons for GR_PATS (v5.41) */
static void draw_graph_pats_right_hd(const track_t *t, int32_t h)
{
    int32_t pw = (int32_t)(cv_w ? cv_w : 240u);
    int32_t px0 = 12, iw = pw - 24;
    uint32_t n = pat_filt_count();
    int32_t by = h - 56, bh = 42;
    int32_t gx = px0, gy = 78, gw = iw, gh = by - gy - 12;
    if (gh < 60) gh = 60;
    if (n == 0u) {
        cv_text_on(px0, 12, &AF_M, "NO PHRASE", T_DIM, T_SURF);
        return;
    }
    uint32_t gk = pat_pick_global();
    uint32_t gi = pat_genre_of(gk);
    int is_prev = ul_phr_prev.active && ul_phr_prev.pat_idx == (uint16_t)gk;
    char tag[4], nm[UL_PNAME_MAX], meta[48];
    uint16_t plen = 16u;
    uint8_t pdiv = (uint8_t)t->p[P_SDIV], pswg = (uint8_t)t->p[P_SSWING], pgate = (uint8_t)t->p[P_SGATE];
    step_t tmp[128];
    uint32_t i;
    for (i = 0u; i < 128u; i++) step_clear(&tmp[i]);
    if (gk < NPATTERNS) {
        for (i = 0u; i < 16u; i++) {
            uint8_t nn = PATTERNS[gk].note[i], fl = PATTERNS[gk].flags[i];
            tmp[i].note[0] = nn; tmp[i].n = nn ? 1u : 0u;
            tmp[i].time = (fl & 4u) ? ST_TIE : (nn ? ST_NOTE : ST_REST);
            tmp[i].vel = nn ? 96u : 0u;
        }
        plen = 16u;
    } else if (gk < NPATTERNS + N_UL_SEQ_PHRASES) {
        const ul_seq_phrase_t *ph = &UL_SEQ_PHRASES[gk - NPATTERNS];
        uint32_t e, s;
        plen = (uint16_t)clamp((int32_t)ph->len, 1, 128);
        pdiv = ph->div; pswg = ph->swing; pgate = ph->gate;
        for (e = 0u; e < ph->nev; e++) {
            const ul_seq_ev_t *ev = &ph->ev[e];
            if ((uint32_t)ev->step >= plen) continue;
            uint32_t cnt = 0u, k;
            for (k = 0u; k < 4u; k++) if (ev->n[k] > 0u && ev->n[k] <= 127u) tmp[ev->step].note[cnt++] = ev->n[k];
            if (!cnt) continue;
            tmp[ev->step].n = (uint8_t)cnt;
            tmp[ev->step].time = ST_NOTE;
            tmp[ev->step].vel = ev->vel ? ev->vel : 100u;
            tmp[ev->step].flags = ev->flags;
            for (s = 1u; s < ev->dur && (ev->step + s) < plen; s++)
                if (tmp[ev->step + s].time == ST_REST) tmp[ev->step + s].time = ST_TIE;
        }
    } else if (gk < NPATTERNS + N_UL_SEQ_PHRASES + up_pat_count()) {
        up_pat_fill(t, up_pat_nth(gk - NPATTERNS - N_UL_SEQ_PHRASES), tmp, &plen, &pdiv, &pswg, &pgate);
    } else {
        (void)ul_usr_phr_fill_preview(gk - NPATTERNS - N_UL_SEQ_PHRASES - up_pat_count(), tmp, &plen, &pdiv, &pswg, &pgate);
    }

    pat_label(gk, tag, nm);
    cv_text_on(px0, 10, &AF_M, nm, is_prev ? T_ACCENT : T_THEME, T_SURF);
    /* v5.45: Dedicated ▲ / ▼ phrase step buttons + genre label (PRST± stays sound-only!) */
    cv_rrect(px0 + iw - 122, 6, 32, 24, 3, T_RAISE, T_SURF);
    cv_text_in(px0 + iw - 122, 6 + CAP_IN(S, 24), 32, &AF_S, "^", T_TEXT, T_RAISE);
    cv_rrect(px0 + iw - 86, 6, 32, 24, 3, T_RAISE, T_SURF);
    cv_text_in(px0 + iw - 86, 6 + CAP_IN(S, 24), 32, &AF_S, "v", T_TEXT, T_RAISE);
    cv_text_r(px0 + iw, 12, &AF_S, UL_PG_SHORT[gi % 10u], is_prev ? T_WARN : T_MID, T_SURF);
    cv_rect(px0, 36, iw, 1, T_RAISE);

    str_cpy(meta, "LEN ", sizeof meta);
    fmt_int(meta + str_len(meta), (int32_t)plen);
    str_cpy(meta + str_len(meta), "  DIV ", sizeof meta - str_len(meta));
    str_cpy(meta + str_len(meta), TP[P_SDIV].names[pdiv % ((uint32_t)TP[P_SDIV].max + 1u)], sizeof meta - str_len(meta));
    str_cpy(meta + str_len(meta), "  SWG ", sizeof meta - str_len(meta));
    fmt_int(meta + str_len(meta), (int32_t)pswg);
    str_cpy(meta + str_len(meta), "%  GAT ", sizeof meta - str_len(meta));
    fmt_int(meta + str_len(meta), (int32_t)pgate);
    str_cpy(meta + str_len(meta), "%", sizeof meta - str_len(meta));
    cv_text_on(px0, 46, &AF_S, meta, T_TEXT, T_SURF);
    if (is_prev)
        cv_text_r(px0 + iw, 46, &AF_S, "AUDITION", T_WARN, T_SURF);

    /* Mini step/note preview grid */
    cv_rrect(gx, gy, gw, gh, 4, T_BG, T_SURF);
    {
        uint32_t cols = (plen <= 16u) ? 16u : 32u;
        uint32_t rows = (plen + cols - 1u) / cols;
        if (rows < 1u) rows = 1u;
        if (rows > 4u) rows = 4u;
        int32_t inner_w = gw - 12, inner_h = gh - 12;
        int32_t cw = inner_w / (int32_t)cols;
        int32_t rh = inner_h / (int32_t)rows;
        uint32_t ph_s = is_prev ? (uint32_t)(trk[ul_phr_prev.trk % NTRK].seq_idx % (plen ? plen : 1u)) : 0xFFFFu;
        uint32_t r, col;
        for (r = 0u; r < rows; r++) {
            int32_t ry = gy + 6 + (int32_t)r * rh;
            for (col = 0u; col < cols; col++) {
                uint32_t si = r * cols + col;
                int32_t cx = gx + 6 + (int32_t)col * cw;
                int32_t bw_c = cw > 3 ? cw - 2 : cw;
                if (si >= plen) continue;
                const step_t *st = &tmp[si];
                if (st->time == ST_NOTE && st->n > 0u) {
                    int32_t ny = clamp((int32_t)(96 - (int32_t)st->note[0]) * (rh - 10) / 60, 0, rh - 10);
                    uint16_t nc = (si == ph_s) ? T_WARN : ((st->flags & SF_ACCENT) ? T_ACCENT : T_THEME);
                    cv_rect(cx, ry + 2 + ny, bw_c, rh > 16 ? 6 : 4, nc);
                } else if (st->time == ST_TIE) {
                    cv_rect(cx, ry + rh / 2 - 1, bw_c, 2, (si == ph_s) ? T_WARN : T_MID);
                } else {
                    cv_rect(cx, ry + rh - 5, bw_c, 2, (col & 3u) == 0u ? T_MID : T_RAISE);
                }
                if (si == ph_s)
                    cv_rect(cx, ry, 2, rh - 2, T_ACCENT);
            }
        }
    }

    /* 4 native touch buttons: PREVIEW/STOP, AUTO, LOAD -> T<n>, SAVE->USR */
    {
        char ld[16];
        int32_t bg4 = 6, bw4 = (iw - 3 * bg4) / 4;
        uint16_t b0_bg = is_prev ? T_WARN : T_ACCENT;
        uint16_t b1_bg = ul_phr_auto_prev ? T_THEME : T_RAISE;
        uint16_t b1_fg = ul_phr_auto_prev ? T_INK : T_TEXT;
        cv_rrect(px0, by, bw4, bh, 5, b0_bg, T_SURF);
        cv_text_in(px0, by + CAP_IN(S, bh), bw4, &AF_S, is_prev ? "STOP" : "PREV", T_INK, b0_bg);

        cv_rrect(px0 + bw4 + bg4, by, bw4, bh, 5, b1_bg, T_SURF);
        cv_text_in(px0 + bw4 + bg4, by + CAP_IN(S, bh), bw4, &AF_S,
                   ul_phr_auto_prev ? "AUTO:ON" : "AUTO:OF", b1_fg, b1_bg);

        str_cpy(ld, "LD->T", sizeof ld);
        fmt_int(ld + str_len(ld), (int32_t)((song.sel % NTRK) + 1u));
        cv_rrect(px0 + 2 * (bw4 + bg4), by, bw4, bh, 5, T_THEME, T_SURF);
        cv_text_in(px0 + 2 * (bw4 + bg4), by + CAP_IN(S, bh), bw4, &AF_S, ld, T_INK, T_THEME);

        cv_rrect(px0 + 3 * (bw4 + bg4), by, bw4, bh, 5, T_OK, T_SURF);
        cv_text_in(px0 + 3 * (bw4 + bg4), by + CAP_IN(S, bh), bw4, &AF_S, "SV->USR", T_INK, T_OK);
    }
}
#endif

static void draw_graph_right_480(const page_t *pg, const track_t *t, uint16_t c)
{
    uint32_t gh = graph_h(), ti = trk_index(t), i;
    int32_t h = (int32_t)gh;
    uint32_t rw = ul_is_hd() ? (uig_host_w() - ul_half_w()) : 240u;
    uint32_t rx_blit = ul_is_hd() ? ul_half_w() : 240u;
    int32_t hd = (rw >= 340u && h >= 240);
    int32_t px0 = hd ? 12 : 10, iw = (int32_t)rw - 2 * px0;
    uint16_t tc = T_TRK(ti);
    char b[40];
    uint32_t step = CV_MAX / rw;
    uint32_t y0;
    if (!step) step = 1u;

    if (mi_pro_ui_page(pg->graph)) {
        cv_begin(rw, gh, T_BG);
        cv_rrect(3, 0, (int32_t)rw - 6, h, 5, T_SURF, T_BG);
        cv_oy = 0;
        mi_pro_ui_graph_right(pg->graph, c);
        cv_blit(rx_blit, graph_y());
        return;
    }

    for (y0 = 0u; y0 < gh; y0 += step) {
        uint32_t sh = (gh - y0) > step ? step : (gh - y0);
        cv_begin(rw, sh, T_BG);
        cv_oy = -(int32_t)y0;
        cv_rrect(3, 0, (int32_t)rw - 6, h, 5, T_SURF, T_BG);
        cv_bg = T_SURF;

    if (pg->fam == FAM_SEQ && pg->graph != GR_PATS && pg->graph != GR_NONE) {
        int grp = ul_seq_group(pg->graph);
        uint16_t gc = grp == 3 ? T_OK : (grp == 2 ? T_THEME : T_ACCENT);
        int32_t tag_w = hd ? 136 : 98, tag_h = hd ? 24 : 15;
        cv_rrect(px0, hd ? 8 : 6, tag_w, tag_h, 3, gc, T_SURF);
        cv_text_in(px0, (hd ? 8 : 6) + (tag_h - AF_S.h) / 2, tag_w, &AF_S, ul_seq_group_tag(pg->graph), T_INK, gc);
        cv_text_r((int32_t)rw - px0 - 2, hd ? 10 : 8, &AF_S, pg->title, T_MID, T_SURF);
        cv_rect(px0, hd ? 36 : 24, iw, 1, T_RAISE);
    }

    switch (pg->graph) {
    case GR_FILT: {
        int32_t df_h = hd ? 148 : clamp(h / 2 - 10, 64, 112);
        int32_t mb_y = 8 + df_h + 6;
        int32_t mb_h = h - mb_y - 6;
        ul_v230_draw_dual_filter_diagram(t, px0, 8, iw, df_h, T_SURF);
        if (mb_h >= 92)
            ul_v230_draw_mixer_bus_card(px0, mb_y, iw, mb_h, T_SURF);
        break;
    }
    case GR_FX:
        draw_graph_fx_chain_480(t, c, h);
        break;
    case GR_INS:
        if (ul_is_hd())
            crv_ins_draw_right_hd(0, t->p[P_ITYPE], t->p[P_IA], t->p[P_IB], t->p[P_IC], t->p[P_IMIX], t, c, (int32_t)rw, h);
        else
            draw_graph_ins_right_480(0, t->p[P_ITYPE], t->p[P_IA], t->p[P_IB], t->p[P_IC], t->p[P_IMIX], t, c, h);
        break;
    case GR_INS2:
    case GR_INS2M: {
        const ul_ins2_cfg_t *c2 = &ul_ext.ins2[ti % NTRK];
        if (ul_is_hd())
            crv_ins_draw_right_hd(1, c2->type, c2->a, c2->b, c2->c, c2->mix, t, c, (int32_t)rw, h);
        else
            draw_graph_ins_right_480(1, c2->type, c2->a, c2->b, c2->c, c2->mix, t, c, h);
        break;
    }
    case GR_INS3:
    case GR_INS3M: {
        const ul_ins2_cfg_t *c3 = &ul_ins3[ti % NTRK];
        if (ul_is_hd())
            crv_ins_draw_right_hd(2, c3->type, c3->a, c3->b, c3->c, c3->mix, t, c, (int32_t)rw, h);
        else
            draw_graph_ins_right_480(2, c3->type, c3->a, c3->b, c3->c, c3->mix, t, c, h);
        break;
    }
    case GR_VOCOD:
        draw_graph_vocod_right_480(t, c, h);
        break;
    case GR_MIFX:
        if (ul_is_hd()) mifx_draw_right_hd(c, (int32_t)rw, h);
        else draw_graph_mifx_right_480(c, h);
        break;
    case GR_QGDLY:
        if (ul_is_hd()) qgd_draw_right_hd(c, (int32_t)rw, h);
        else draw_graph_qgdly_right_480(c, h);
        break;
    case GR_DLY3:
        draw_graph_dly3_right_480(c, h);
        break;
    case GR_AFTER:
        if (ul_is_hd()) after_draw_right_hd(c, (int32_t)rw, h);
        else draw_graph_after_right_480(c, h);
        break;
    case GR_MAS2:
        draw_graph_master_right_480(t, c, h);
        break;
    case GR_ARP:
    case GR_ARP2:
    case GR_FUMI_ARP:
    case GR_ARP_PRO:
    case GR_ARP_SEQ:
    case GR_ARP_TAP:
        draw_graph_arp_right_480(pg, t, c, h);
        break;
    case GR_CEXT:
        if (ul_is_hd()) cext_draw_right_hd(t, c, (int32_t)rw, h);
        else draw_graph_cext_right_480(t, c, h);
        break;
    case GR_CLOCK:
        draw_graph_clock_right_480(c, h);
        break;
    case GR_ADSR:
    case GR_SK_ENV2:
    case GR_CYC1:
    case GR_CYC2:
    case GR_MSEG:
    case GR_TIDES:
        draw_graph_env_right_480(pg, t, c, h);
        break;
    case GR_LFO:
    case GR_LFO2A:
    case GR_LFO2B:
    case GR_SHAPER:
    case GR_LFO_STEP:
        draw_graph_lfo_right_480(pg, t, c, h);
        break;
    case GR_SCALE:
    case GR_CHORD:
    case GR_FUMI_TUN:
    case GR_FUMI_MIC:
    case GR_SK_STRUM:
    case GR_SK_FOL:
        draw_graph_scl_right_480(pg, t, c, h);
        break;
    case GR_MAC1:
    case GR_MAC2:
    case GR_MAC3:
    case GR_TOOLS:
    case GR_XYZ:
    case GR_XYZ_MAP:
        draw_graph_save_right_480(pg, t, c, h);
        break;
    case GR_NONE:
        if (pg->fam == FAM_FX) {
            if (pg->id[0] == G_CRATE) draw_graph_chorus_right_480(c, h);
            else if (pg->id[0] == G_DTIME) draw_graph_dly_right_480(c, h);
            else if (pg->id[0] == G_RTYPE) draw_graph_reverb_right_480(c, h);
            else draw_graph_master_right_480(t, c, h);
        } else if (pg->fam == FAM_ENV) {
            draw_graph_env_right_480(pg, t, c, h);
        } else if (pg->fam == FAM_LFO) {
            draw_graph_lfo_right_480(pg, t, c, h);
        } else if (pg->scope == SC_ENGINE && ul_v220_eng_graph_right(t->eng_req % NENGINES, t, c, h)) {
            /* #65 PULSAR, #66 SCANNED, #67 NEURAL right-pane vector visualizer */
        } else {
            draw_graph_edit_right_480(pg, t, ti, h);
        }
        break;
    case GR_SK_NOTES: {
        uint32_t st_i = ui.cursor % NSTEP;
        const step_t *cs = &t->step[st_i];
        uint32_t ties = sk_step_ties(ti, st_i, cs);
        int32_t vy0 = hd ? 72 : 50, vstep = hd ? 36 : 22, vh = hd ? 30 : 18;
        int32_t map_lbl_y = hd ? 228 : 146, map_y0 = hd ? 256 : 164;
        int32_t g_step = (iw - 8) / 16, gw_c = g_step - 3, gh_c = hd ? 24 : 12;
        int32_t gy_step = hd ? 32 : 18;
        str_cpy(b, "STEP ", sizeof b); fmt_int(b + 5, (int32_t)st_i + 1);
        str_cpy(b + str_len(b), " POLY VOICES", sizeof b - str_len(b));
        cv_text_on(px0, hd ? 44 : 32, &AF_S, b, T_TEXT, T_SURF);
        for (i = 0; i < 4u; i++) {
            uint32_t s_start = 0, s_len = 0;
            uint8_t pitch = 0;
            int32_t ry = vy0 + (int32_t)i * vstep;
            sk_notes_get_span(ti, st_i, i, &s_start, &s_len, &pitch);
            cv_rrect(px0, ry, iw, vh, 3, (i == sk_ui_note_slot) ? T_RAISE : T_BG, T_SURF);
            str_cpy(b, "V", sizeof b); b[1] = (char)('1' + i); b[2] = ' '; b[3] = 0;
            if (pitch) {
                char nb[8]; note_name(nb, pitch);
                str_cpy(b + 3, nb, sizeof b - 3);
                str_cpy(b + str_len(b), "  LEN:", sizeof b - str_len(b));
                fmt_int(b + str_len(b), (int32_t)s_len);
            } else {
                str_cpy(b + 3, "--", sizeof b - 3);
            }
            cv_text_on(px0 + 8, ry + (vh - AF_S.h) / 2, &AF_S, b, pitch ? T_TEXT : T_DIM,
                       (i == sk_ui_note_slot) ? T_RAISE : T_BG);
            cv_text_r((int32_t)rw - px0 - 6, ry + (vh - AF_S.h) / 2, &AF_S,
                      ((ties >> i) & 1u) ? "TIE" : "", T_ACCENT, (i == sk_ui_note_slot) ? T_RAISE : T_BG);
        }
        {
            uint32_t gbase = ((song.playing && !follow.hold ? t->seq_idx : st_i) / 32u) * 32u;
            cv_text_on(px0, map_lbl_y, &AF_S, "32-STEP GATE MAP", T_DIM, T_SURF);
            for (i = 0; i < 32u && (gbase + i) < (uint32_t)t->p[P_SLEN]; i++) {
                uint32_t gi = gbase + i;
                int32_t gx = px0 + 4 + (int32_t)(i % 16u) * g_step, gy = map_y0 + (int32_t)(i / 16u) * gy_step;
                const step_t *st = &t->step[gi];
                cv_rrect(gx, gy, gw_c, gh_c, 2, st->time == ST_NOTE ? tc : st->time == ST_TIE ? T_MID : T_BG, T_SURF);
                if (gi == (song.playing ? t->seq_idx : st_i)) cv_frame(gx - 1, gy - 1, gw_c + 2, gh_c + 2, T_ACCENT);
            }
        }
        break;
    }
    case GR_SK_FEEL: {
        uint32_t st_i = ui.cursor % NSTEP;
        const step_t *cs = &t->step[st_i];
        int32_t n64 = sk_step_nudge64(ti, st_i, cs);
        int32_t bar_x = px0 + 6, bar_w = iw - 12, mid_x = bar_x + bar_w / 2;
        int32_t rx = mid_x + n64 * (bar_w / 2 - 8) / 32;
        int32_t by_s = hd ? 72 : 52, bh_s = hd ? 38 : 28;
        int32_t vel_lbl_y = hd ? 154 : 108, vel_bot = hd ? (h - 52) : 198;
        int32_t max_vh = hd ? 160 : 70;
        int32_t v_step = (iw - 8) / 16, v_bw = v_step - 3;
        str_cpy(b, "STEP ", sizeof b); fmt_int(b + 5, (int32_t)st_i + 1);
        str_cpy(b + str_len(b), " MICRO-TIMING", sizeof b - str_len(b));
        cv_text_on(px0, hd ? 44 : 32, &AF_S, b, T_TEXT, T_SURF);
        cv_rrect(bar_x, by_s, bar_w, bh_s, 4, T_BG, T_SURF);
        cv_rect(mid_x, by_s + 2, 1, bh_s - 4, T_MID);
        cv_rrect(clamp(rx - 5, bar_x + 2, bar_x + bar_w - 12), by_s + 4, 10, bh_s - 8, 2, T_ACCENT, T_BG);
        cv_text_on(bar_x, by_s + bh_s + 6, &AF_S, "-32", T_DIM, T_SURF);
        cv_text_r(bar_x + bar_w, by_s + bh_s + 6, &AF_S, "+32", T_DIM, T_SURF);
        {
            uint32_t vbase = ((song.playing && !follow.hold ? t->seq_idx : ui.cursor) / 16u) * 16u;
            cv_text_on(px0, vel_lbl_y, &AF_S, "16-STEP VELOCITY PROFILE", T_DIM, T_SURF);
            for (i = 0; i < 16u; i++) {
                uint32_t si = vbase + i;
                const step_t *st = &t->step[si % NSTEP];
                int32_t vel = st->time == ST_NOTE ? (step_vel(st) ? step_vel(st) : 96) : 0;
                int32_t bh = vel ? clamp(vel * max_vh / 127, 4, max_vh) : 2;
                cv_rrect(px0 + 4 + (int32_t)i * v_step, vel_bot - bh, v_bw, bh, 1,
                         si == (song.playing ? t->seq_idx : st_i) ? T_ACCENT : (vel ? tc : T_DIM), T_SURF);
            }
        }
        cv_text_on(px0, hd ? (h - 30) : 212, &AF_S, sk_step_flam(ti, st_i) ? "FLAM: ON" : "FLAM: OFF",
                   sk_step_flam(ti, st_i) ? T_ACCENT : T_MID, T_SURF);
        break;
    }
    case GR_EVENTS: {
        uint16_t *rw_e = ev_rw_buf;
        uint32_t n = ev_list(rw_e), cur_r = ev_row(n), evc = rw_e[cur_r];
        uint32_t id = EVC_K(evc) == EVK_REC ? MOTION_ID(&motion.event[EVC_A(evc)]) : EV_VEL;
        int32_t box_y = hd ? 72 : 50, box_h = hd ? 200 : 96, bot = box_y + box_h - 8;
        int32_t b_step = (iw - 12) / 16, b_w = b_step - 4;
        cv_text_on(px0, hd ? 44 : 32, &AF_S, "STEP AUTOMATION / LOCKS", T_TEXT, T_SURF);
        cv_rrect(px0, box_y, iw, box_h, 4, T_BG, T_SURF);
        for (i = 0; i < 16u; i++) {
            uint32_t si = ui.bank * 16u + i;
            int32_t val = 0, bh, max_bh = box_h - 20;
            if (EVC_K(evc) == EVK_CHANCE) val = ev_sval(&t->step[si], EVK_CHANCE);
            else if (EVC_K(evc) == EVK_RATCH) val = ev_sval(&t->step[si], EVK_RATCH) * 25;
            else if (EVC_K(evc) == EVK_NUDGE) val = (ev_sval(&t->step[si], EVK_NUDGE) + 8) * 6;
            else if (EVC_K(evc) == EVK_VEL) val = ev_sval(&t->step[si], EVK_VEL) * 100 / 127;
            else {
                uint32_t m, place = MOTION_PLACE(ti, si);
                for (m = 0; m < motion.count; m++) {
                    if (motion.event[m].place == place && MOTION_ID(&motion.event[m]) == id) {
                        val = clamp((motion.event[m].value + 64) * 100 / 128, 8, 100);
                        break;
                    }
                }
            }
            bh = val ? clamp(val * max_bh / 100, 3, max_bh) : 2;
            cv_rrect(px0 + 8 + (int32_t)i * b_step, bot - bh, b_w, bh, 1,
                     motion_step_locked(ti, si) ? T_ACCENT : (val ? tc : T_DIM), T_BG);
        }
        str_cpy(b, "EVENTS: ", sizeof b); fmt_int(b + 8, (int32_t)(motion_count(t) - motion_lock_count(t)));
        str_cpy(b + str_len(b), "   LOCKS: ", sizeof b - str_len(b)); fmt_int(b + str_len(b), (int32_t)motion_lock_count(t));
        cv_text_on(px0, hd ? 290 : 160, &AF_S, b, T_TEXT, T_SURF);
        cv_text_on(px0, hd ? 320 : 180, &AF_S, motion_enabled(t) ? "AUTO PLAY: ON" : "AUTO PLAY: OFF",
                   motion_enabled(t) ? T_THEME : T_DIM, T_SURF);
        cv_text_on(px0, hd ? 350 : 198, &AF_S, "[EDIT] DELETE ROW   [OCT+] ADD/TOGGLE", T_DIM, T_SURF);
        break;
    }
    case GR_PATS:
#if FELUCCA_UNLEASHED
        draw_graph_pats_right_hd(t, h);
        break;
#endif
    case GR_SONG:
#ifdef UNLEASHED_UL_V100_SERUM2_H
        draw_graph_scene_mat_right_480(pg, t, c, h);
        break;
#endif
    case GR_TS_MIX:
#ifdef UNLEASHED_UL_V100_SERUM2_H
        if (ul_scene_mat_has_activity()) {
            draw_graph_scene_mat_right_480(pg, t, c, h);
            break;
        }
#endif
    case GR_TS_GEN:
    case GR_TS_GEN2:
    case GR_TS_SEVO:
    case GR_TS_TWK1:
    case GR_TS_TWK2:
    case GR_TS_CORDS:
    case GR_TS_ORG:
    case GR_TS_PIECE:
    case GR_TS_LONG:
    case GR_TS_MAKE:
    case GR_TS_LAND:
    case GR_TS_SCL:
    case GR_FM6_DX7:
    case GR_GEN_EDIT:
    case GR_TS_FORM:
    case GR_TS_LEN:
    case GR_TS_TIMING:
    case GR_TS_ENERGY:
    case GR_TS_MATRIX:
    case GR_TS_KEY:
    case GR_TS_CHAIN:
    case GR_TS_PERF:
    case GR_GEN:
    case GR_GEN2:
    case GR_GEN3:
    case GR_GEN4:
    case GR_CAP:
    case GR_OPQ:
    case GR_SPICE:
    case GR_MLANES:
        ul_w3_draw_tessera_right_480(pg->graph, ti, tc, h);
        break;
    case GR_MOD: {
        int32_t bx = px0 + (hd ? 68 : 40), bw_m = iw - (hd ? 72 : 40);
        int32_t l1 = (t->lfo_val + 32768) * bw_m / 65536;
        int32_t l2 = (lfo2_st[ti].val + 32768) * bw_m / 65536;
        int32_t ry0 = hd ? 168 : 98, rstep = hd ? 48 : 26, rh = hd ? 38 : 22;
        cv_text_on(px0, hd ? 10 : 8, hd ? &AF_M : &AF_S, "LIVE MODULATION SOURCES", T_THEME, T_SURF);
        cv_rect(px0, hd ? 38 : 24, iw, 1, T_RAISE);
        cv_text_on(px0, hd ? 50 : 34, &AF_S, "LFO 1", T_MID, T_SURF);
        cv_rrect(bx, hd ? 54 : 36, bw_m, hd ? 12 : 8, 3, T_BG, T_SURF);
        cv_rrect(bx, hd ? 54 : 36, clamp(l1, 4, bw_m), hd ? 12 : 8, 3, tc, T_BG);
        cv_text_on(px0, hd ? 82 : 54, &AF_S, "LFO 2", T_MID, T_SURF);
        cv_rrect(bx, hd ? 86 : 56, bw_m, hd ? 12 : 8, 3, T_BG, T_SURF);
        cv_rrect(bx, hd ? 86 : 56, clamp(l2, 4, bw_m), hd ? 12 : 8, 3, T_ACCENT, T_BG);
        cv_text_on(px0, hd ? 132 : 80, hd ? &AF_M : &AF_S, "4-SLOT MATRIX ROUTES", T_TEXT, T_SURF);
        for (i = 0; i < 4u; i++) {
            int32_t ry = ry0 + (int32_t)i * rstep;
            int32_t amt = t->p[P_M1AMT + 3u * i];
            const char *sn = TP[P_M1SRC].names ? TP[P_M1SRC].names[(uint32_t)t->p[P_M1SRC + 3u * i] % (uint32_t)(TP[P_M1SRC].max + 1)] : "?";
            const char *dn = TP[P_M1DST].names ? TP[P_M1DST].names[(uint32_t)t->p[P_M1DST + 3u * i] % (uint32_t)(TP[P_M1DST].max + 1)] : "?";
            uint16_t rbg = (i == mod_ui_slot && pg->graph == GR_MOD) ? T_RAISE : T_BG;
            cv_rrect(px0, ry, iw, rh, 3, rbg, T_SURF);
            str_cpy(b, sn, sizeof b);
            str_cpy(b + str_len(b), " -> ", sizeof b - str_len(b));
            str_cpy(b + str_len(b), dn, sizeof b - str_len(b));
            cv_text_on(px0 + 8, ry + (rh - AF_S.h) / 2, &AF_S, b, amt ? T_TEXT : T_DIM, rbg);
            fmt_int(b, amt);
            cv_text_r((int32_t)rw - px0 - 6, ry + (rh - AF_S.h) / 2, &AF_S, b, amt ? T_ACCENT : T_DIM, rbg);
        }
        break;
    }
    case GR_SMAT:
    case GR_SMGRID:
        ul_smat_ui_graph_right(pg->graph, c);
        break;
    case GR_KOMPLEX:
        ul_modpro_ui_graph_right(pg->graph, c);
        break;
    case GR_NLOCK:
        ul_nlock_v2_ui_graph_right(c);
        break;
    case GR_TWIN1:
    case GR_TWIN2:
    case GR_AR_FM:
    case GR_DIGI_FRM:
        duell_ui_graph_right(pg->graph, c);
        break;
    case GR_WAVE_PRO:
        ul_wave_pro_ui_graph_right(pg->graph, c);
        break;
    case GR_WAYPNTS:
        ul_wp_ui_graph_right(pg->graph, c);
        break;
    case GR_H8_TMPL:
        ul_h8_tmpl_ui_graph_right(pg->graph, c);
        break;
    case GR_TAPE_MOT:
        ul_tape_ui_graph_right(pg->graph, c);
        break;
    case GR_WAVESCAN:
    case GR_DUELL_VA:
    case GR_FEM3D:
    case GR_TUBE_RACK:
    case GR_SPATIAL:
    case GR_XMORPH:
    case GR_FL_AUTO:
    case GR_ADD_PRO:
        ul_v547_ui_graph_right(pg->graph, c);
        break;
    case GR_WSEQ_USR: case GR_SLICE_PRO: case GR_SEEDS_PRO: case GR_VEC_ENV:
    case GR_B3_BARS: case GR_SUBH_DIV: case GR_SURGE_SCN: case GR_VOX_SATB:
    case GR_MODX_PB: case GR_FAUNA_EXT: case GR_VTL_WARPB: case GR_MRD_TRAJ:
    case GR_J106_PRO: case GR_GTR_ARTIC:
        ul_v548_ui_graph_right(pg->graph, c);
        break;
#ifdef UNLEASHED_UL_FAUNA2_STATE_H
    case GR_FAUNA_PRO: {
        const ul_fna2_cfg_t *fc = &ul_fna2_cfg[ti];
        const char *const L[8] = {"SUBHRM", "CHAOS", "BRTH/FR", "RATTLE", "PHRASE", "TRACT", "FORM Q", "WIDE"};
        const uint8_t V[8] = {fc->subharm, fc->chaos, fc->breath_fire, fc->click_rattle, fc->phrase_shape, fc->tract_size, fc->formant_q, fc->stereo_w};
        int32_t ry0 = hd ? 44 : 26, rstep = hd ? 34 : 18, rh = hd ? 26 : 14;
        int32_t bx = px0 + (hd ? 94 : 62), bw_v = iw - (hd ? 148 : 108);
        cv_text_on(px0, hd ? 10 : 5, hd ? &AF_M : &AF_S, "FAUNA BIO-LAB", T_THEME, T_SURF);
        cv_text_r((int32_t)rw - px0 - 2, hd ? 12 : 5, &AF_S, N_FAUNA_SPECIES[fc->species_b % FNA_SP_N], T_ACCENT, T_SURF);
        cv_rect(px0, hd ? 36 : 20, iw, 1, T_RAISE);
        for (i = 0u; i < 8u; i++) {
            int32_t ry = ry0 + (int32_t)i * rstep;
            int32_t bw = clamp((int32_t)V[i] * bw_v / 127, 2, bw_v);
            char nb[6];
            if (ry + rh > h - (hd ? 24 : 14)) break;
            cv_rrect(px0, ry, iw, rh, 3, T_BG, T_SURF);
            cv_text_on(px0 + 6, ry + (hd ? 6 : 2), &AF_S, L[i], T_MID, T_BG);
            cv_rrect(bx, ry + (hd ? 8 : 4), bw_v, hd ? 9 : 6, 2, T_RAISE, T_BG);
            cv_rrect(bx, ry + (hd ? 8 : 4), bw, hd ? 9 : 6, 2, (i < 4u) ? c : T_ACCENT, T_RAISE);
            fmt_int(nb, (int32_t)V[i]);
            cv_text_r((int32_t)rw - px0 - 6, ry + (hd ? 6 : 2), &AF_S, nb, T_TEXT, T_BG);
        }
        break;
    }
#endif
    case GR_VAPRO_PRO: {
        uint8_t mdl = vapro_sync_model((track_t *)t, ti);
        const ul_vapro_cfg_t *cfg = &ul_vapro_cfg[ti];
        uint8_t sub = cfg->sub_pg & 3u;
        int32_t ry0 = hd ? 46 : 28, rstep = hd ? 52 : 28, rh = hd ? 42 : 22;
        int32_t bx = px0 + (hd ? 96 : 64), bw_v = iw - (hd ? 150 : 112);
        static const char *const FOOT[4] = {
            "PG 1/4: WDF DRV/BIAS", "PG 2/4: BASS/SLOPE",
            "PG 3/4: VCO3 TUN/LVL", "PG 4/4: TRIO/X-MOD"
        };
        if (sub <= 1u) {
            const char *const L[5] = {"WDF DRV", "ASYM BS", "DRIFT", "BASS CP", "OB SLOP"};
            const int32_t V[5] = {cfg->wdf_drive, cfg->wdf_bias, cfg->drift, cfg->bass_comp, cfg->slope};
            cv_text_on(px0, hd ? 10 : 5, hd ? &AF_M : &AF_S, "WDF CIRCUIT SPEC", T_THEME, T_SURF);
            cv_text_r((int32_t)rw - px0 - 2, hd ? 12 : 5, &AF_S, N_VAPRO_FULL[mdl], T_ACCENT, T_SURF);
            cv_rect(px0, hd ? 38 : 20, iw, 1, T_RAISE);
            for (i = 0u; i < 5u; i++) {
                int32_t ry = ry0 + (int32_t)i * rstep;
                int32_t bw = clamp(V[i] * bw_v / 127, 2, bw_v);
                if (ry + rh > h - (hd ? 34 : 22)) break;
                cv_rrect(px0, ry, iw, rh, 3, T_BG, T_SURF);
                cv_text_on(px0 + 8, ry + (rh - AF_S.h) / 2, &AF_S, L[i], T_MID, T_BG);
                cv_rrect(bx, ry + (rh - (hd ? 10 : 7)) / 2, bw_v, hd ? 10 : 7, 2, T_RAISE, T_BG);
                cv_rrect(bx, ry + (rh - (hd ? 10 : 7)) / 2, bw, hd ? 10 : 7, 2,
                         (i == 0u || i == 3u) ? T_ACCENT : tc, T_RAISE);
                fmt_int(b, V[i]);
                cv_text_r((int32_t)rw - px0 - 6, ry + (rh - AF_S.h) / 2, &AF_S, b, T_TEXT, T_BG);
            }
        } else {
            static const char *const L3[5] = {"V2 SHP", "V3 LVL", "V3 SHP", "NOISE", "X-MOD"};
            const int32_t v2v = (cfg->vco2_shape > 127u) ? t->p[P_E0] : cfg->vco2_shape;
            const int32_t V3[5] = {v2v, cfg->vco3_level, cfg->vco3_shape, cfg->noise_level, cfg->xmod};
            cv_text_on(px0, hd ? 10 : 5, hd ? &AF_M : &AF_S, "TRI-VCO & X-MOD", T_THEME, T_SURF);
            cv_text_r((int32_t)rw - px0 - 2, hd ? 12 : 5, &AF_S, N_VAPRO_FULL[mdl], T_ACCENT, T_SURF);
            cv_rect(px0, hd ? 38 : 20, iw, 1, T_RAISE);
            for (i = 0u; i < 5u; i++) {
                int32_t ry = ry0 + (int32_t)i * rstep;
                int32_t bw = clamp(V3[i] * bw_v / 127, 2, bw_v);
                if (ry + rh > h - (hd ? 34 : 22)) break;
                cv_rrect(px0, ry, iw, rh, 3, T_BG, T_SURF);
                cv_text_on(px0 + 8, ry + (rh - AF_S.h) / 2, &AF_S, L3[i], T_MID, T_BG);
                cv_rrect(bx, ry + (rh - (hd ? 10 : 7)) / 2, bw_v, hd ? 10 : 7, 2, T_RAISE, T_BG);
                cv_rrect(bx, ry + (rh - (hd ? 10 : 7)) / 2, bw, hd ? 10 : 7, 2,
                         (i == 1u || i == 4u) ? T_ACCENT : tc, T_RAISE);
                if (i == 0u && cfg->vco2_shape > 127u) str_cpy(b, "LINK", sizeof b);
                else fmt_int(b, V3[i]);
                cv_text_r((int32_t)rw - px0 - 6, ry + (rh - AF_S.h) / 2, &AF_S, b, T_TEXT, T_BG);
            }
        }
        cv_text_on(px0, h - (hd ? 28 : 16), &AF_S, FOOT[sub], T_DIM, T_SURF);
        break;
    }
    case GR_PARTS:
    case GR_PARTS2: {
        int32_t mode = parts_mode();
        uint32_t busy = 0u, vi;
        int32_t card_y0 = hd ? 86 : 60;
        for (i = 0; i < NTRK; i++)
            for (vi = 0; vi < NVOICE; vi++)
                if (trk[i].v[vi].active) busy++;
        cv_text_on(px0, hd ? 10 : 8, hd ? &AF_M : &AF_S, "MULTITIMBRAL VOICE ROUTER", T_THEME, T_SURF);
        cv_rect(px0, hd ? 38 : 24, iw, 1, T_RAISE);
        str_cpy(b, "MODE: ", sizeof b);
        str_cpy(b + 6, N_PMODE[mode % PT_N], sizeof b - 6);
        cv_text_on(px0, hd ? 46 : 32, &AF_M, b, T_ACCENT, T_SURF);
        str_cpy(b, "VOICES: ", sizeof b);
        fmt_int(b + 8, (int32_t)busy);
        str_cpy(b + str_len(b), "/32", sizeof b - str_len(b));
        cv_text_r((int32_t)rw - px0 - 2, hd ? 50 : 34, &AF_S, b, T_TEXT, T_SURF);
        for (i = 0; i < NTRK; i++) {
            int off = part_off(i);
            uint32_t vc = 0u;
            for (vi = 0; vi < NVOICE; vi++) if (trk[i].v[vi].active) vc++;
            if (NTRK > 4u) {
                int32_t col_gap = hd ? 10 : 4, cw_p = (iw - col_gap) / 2;
                int32_t ch_p = hd ? 70 : 36, cstep = hd ? 78 : 42;
                int32_t rx = px0 + (int32_t)(i / 4u) * (cw_p + col_gap), ry = card_y0 + (int32_t)(i % 4u) * cstep;
                cv_rrect(rx, ry, cw_p, ch_p, 4, T_BG, T_SURF);
                str_cpy(b, "T", sizeof b); b[1] = (char)('1' + i); b[2] = ' '; b[3] = 0;
                str_cpy(b + 3, eng_abbr(ENGINES[trk[i].eng_req % NENGINES]->name), sizeof b - 3);
                cv_text_on(rx + 6, ry + (hd ? 10 : 4), &AF_S, b, off ? T_DIM : T_TRK(i), T_BG);
                str_cpy(b, off ? "OFF" : "V:", sizeof b);
                if (!off) fmt_int(b + 2, (int32_t)vc);
                cv_text_r(rx + cw_p - 6, ry + (hd ? 10 : 4), &AF_S, b, off ? T_DIM : T_TEXT, T_BG);
                cv_rrect(rx + 6, ry + ch_p - (hd ? 18 : 14), cw_p - 12, hd ? 8 : 6, 2, T_RAISE, T_BG);
                if (!off) {
                    int32_t lw = clamp((int32_t)trk[i].p[P_LEVEL] * (cw_p - 12) / 127, 4, cw_p - 12);
                    cv_rrect(rx + 6, ry + ch_p - (hd ? 18 : 14), lw, hd ? 8 : 6, 2, T_TRK(i), T_RAISE);
                }
            } else {
                int32_t ry = card_y0 + (int32_t)i * 38;
                cv_rrect(px0, ry, iw, 32, 4, T_BG, T_SURF);
                str_cpy(b, "T", sizeof b); b[1] = (char)('1' + i); b[2] = ' '; b[3] = 0;
                str_cpy(b + 3, ENGINES[trk[i].eng_req % NENGINES]->name, sizeof b - 3);
                cv_text_on(px0 + 6, ry + 4, &AF_S, b, off ? T_DIM : T_TRK(i), T_BG);
                str_cpy(b, off ? "OFF" : "ON  V:", sizeof b);
                if (!off) fmt_int(b + 6, (int32_t)vc);
                cv_text_r((int32_t)rw - px0 - 6, ry + 4, &AF_S, b, off ? T_DIM : T_TEXT, T_BG);
                cv_rrect(px0 + 6, ry + 20, iw - 12, 6, 2, T_RAISE, T_BG);
                if (!off) {
                    int32_t lw = clamp((int32_t)trk[i].p[P_LEVEL] * (iw - 12) / 127, 4, iw - 12);
                    cv_rrect(px0 + 6, ry + 20, lw, 6, 2, T_TRK(i), T_RAISE);
                }
            }
        }
        break;
    }
    case GR_P5OSC:
    case GR_P5FLT:
    case GR_P5ENV:
    case GR_P5MOD:
        p5u_graph_right(pg->graph, c);
        break;
    default:
        draw_graph_edit_right_480(pg, t, ti, h);
        break;
    }
    /* Carril 2A extension point: GR_TS_FORM..GR_TS_PERF right-side wide layouts */
    (void)c;
    cv_oy = 0;
    cv_blit(rx_blit, graph_y() + y0);
    }
}
static void draw_graph_fx_left(const track_t *t, uint16_t c)
{
    uint32_t gw = ul_is_hd() ? ul_half_w() : 240u;
    uint32_t gh = graph_h(), slice_h = CV_MAX / gw, y0 = 0u;
    if (!slice_h) slice_h = 1u;
    while (y0 < gh) {
        uint32_t sh = (gh - y0) > slice_h ? slice_h : (gh - y0);
        cv_begin(gw, sh, T_BG);
        cv_oy = -(int32_t)y0;
        cv_rrect(3, 0, (int32_t)gw - 6, (int32_t)gh, 5, T_SURF, T_BG);
        cv_bg = T_SURF;
        if (!ul_is_hd() && gh <= 140u)
            cv_oy += GOY;
        graph_fx(t, c);
        cv_oy = 0;
        cv_blit(UIG_GX, graph_y() + y0);
        y0 += sh;
    }
}
static int ul_graph_left_sliceable(const page_t *pg)
{
    if (ui.home)
        return 1;
    switch (pg->graph) {
    case GR_SK_NOTES:
    case GR_SK_FEEL:
    case GR_SK_TAKE:
    case GR_SK_LANE:
    case GR_SK_ENV2:
    case GR_SK_STRUM:
    case GR_SK_FOL:
    case GR_SK_SONG:
    case GR_SK_OPS:
    case GR_PLAITS_PRO:
    case GR_BRAIDS_PRO:
    case GR_TAPE_MOT:
    case GR_BROWSE:
    case GR_BFIND:
    case GR_SLOTS:
    case GR_USER:
    case GR_SONG:
    case GR_PATS:
    case GR_EVENTS:
    case GR_PARTS:
    case GR_PARTS2:
    case GR_FILES:
    case GR_SLICES:
    case GR_P5OSC:
    case GR_P5FLT:
    case GR_P5ENV:
    case GR_P5MOD:
        return 0;
    default:
        return 1;
    }
}

static int ul_graph_uses_100px_oy(const page_t *pg, const track_t *t)
{
    if (ui.home)
        return 0;
    switch (pg->graph) {
    case GR_ADSR:
    case GR_LFO:
    case GR_LFO2A:
    case GR_LFO2B:
    case GR_SCALE:
    case GR_FX:
    case GR_SLCR:
    case GR_FILT:
    case GR_FMOP:
    case GR_FMOP2:
    case GR_FMENV:
        return 1;
    case GR_INS:
    case GR_INS2:
    case GR_INS2M:
    case GR_INS3:
    case GR_INS3M:
        return graph_h() < 150u;
    case GR_NONE:
        if (pg->fam == FAM_FX)
            return 0;
        if (pg->scope == SC_ENGINE && (t->eng_req % NENGINES == 7u ||
            (ENGINES[t->eng_req % NENGINES] == &ENG_SAMPLE && sample_wave.ready) ||
            t->eng_req % NENGINES == ENGI_FM6))
            return 1;
#if FELUCCA_FM4
        if ((pg->scope == SC_ENGINE || pg->id[0] == P_FM1_LEVEL) && t->eng_req % NENGINES == ENGI_DIGITAL)
            return 1;
#endif
        return 0;
    default:
        return 0;
    }
}
#endif
#if FELUCCA_UNLEASHED
static int ul_hd_core_graph(const page_t *pg)
{
    if (!ul_is_hd() || strip_kind() != SK_NONE) return 0;
    if (ui.home) return 1;
    switch (pg->graph) {
    case GR_ADSR:
    case GR_LFO:
        return TSEL->p[P_LWAVE] < 8;
    case GR_BROWSE:
    case GR_BFIND:
    case GR_USER:
    case GR_SLOTS:
    case GR_EVENTS:
    case GR_FILES:
    case GR_MIDI_LIB:
    case GR_MIDI_MIX:
    case GR_MIDI_SEQ:
    case GR_FAUNA_PRO:
    case GR_BB_EXPR:
    case GR_ATTR_MOD:
    case GR_PARTS:
    case GR_PARTS2:
        return 1;
    default:
        return 0;
    }
}
#endif
static void draw_graph(void)
{
    const page_t *pg = cur_page();
    const track_t *t = TSEL;
    uint16_t c = ACC;
#if FELUCCA_UNLEASHED
    if (!ui.home && pg->scope != SC_GLOBAL && part_off(song.sel))
        c = T_DIM;
    else if (ui.home && !home_tracks() && part_off(song.sel))
        c = T_DIM;
#endif
    uint32_t sig;
    if (!ui.home && pg->graph == GR_TRK) {
        draw_tracks();
        return;
    }
    if ((ui.home && home_tracks())                   /* MENU > HOME TRACKS (1.3) */
#if FELUCCA_UNLEASHED
        || g3_kind() == G3_TRACKS
#endif
        ) {
        draw_home_tracks();
        return;
    }
    if (!ui.home && pg->scope == SC_ENGINE && ENGINES[t->eng_req % NENGINES] == &ENG_SAMPLE) sample_wave_tick(t);
    sig = graph_signature();
    if (!ui.force && sig == ui.graph_sig)
        return;
    ui.graph_sig = sig;
#if FELUCCA_UNLEASHED
    if (ul_view_full_panel_graph() && strip_kind() == SK_NONE && !g3_kind()) {
        if (pg->graph == GR_ROLL) {
            if (!drum_track(t) && !detail_on())
                pr_follow(t);
            graph_roll_wide_480(t, c);
            return;
        }
        if (pg->graph == GR_MORPH) {
            graph_morph_wide_480(c);
            return;
        }
        if (pg->graph == GR_FFT_SPEC) {
            uint32_t gh_fft = graph_h();
            uint32_t w_fft = ul_is_hd() ? uig_host_w() : 480u;
            uint32_t strip_h = ul_is_hd() ? 44u : 32u;
            ul_fft_draw_page_480(c);
            if (gh_fft >= 150u) {
                cv_begin(w_fft, strip_h, T_BG);
                cv_rrect(3, -((int32_t)gh_fft - (int32_t)strip_h), (int32_t)w_fft - 6, (int32_t)gh_fft, 5, T_SURF, T_BG);
                cv_bg = T_SURF;
                ul_draw_lufs_card_480(10, 0, (int32_t)w_fft - 20, ul_is_hd() ? 40 : 28, c);
                cv_blit(0u, graph_y() + gh_fft - strip_h);
            }
            return;
        }
        if (pg->graph == GR_SLCR) {
            ul_slicer_draw_wide_480(t, c);
            return;
        }
        if (pg->graph == GR_VITALIS ||
            (pg->scope == SC_ENGINE && t->eng_req % NENGINES == ENGI_VITALIS)) {
            ul_vitalis_draw_480(t, c);
            return;
        }
    }
    if (pg->graph == GR_FX && strip_kind() == SK_NONE && !g3_kind()) {
        draw_graph_fx_left(t, c);
        if (ul_view_full_panel_graph())
            draw_graph_right_480(pg, t, c);
        return;
    }
#endif
#if FELUCCA_UNLEASHED
    if (g3_kind()) {
        uint32_t g3w = ul_is_hd() ? ul_half_w() : 240u;
        cv_begin(g3w, graph_h(), T_BG);
        cv_rrect(3, 0, (int32_t)g3w - 6, (int32_t)graph_h(), 5, T_SURF, T_BG);
        cv_bg = T_SURF;
        g3_draw(g3_kind());
        if (ui.home && (song.playing || song.paused) && ul_is_hd() && graph_h() >= 180u)
            draw_home_transport_bar_hd(14, (int32_t)graph_h() - 50, (int32_t)g3w - 28);
        graph_ht = 100;
        cv_oy = 0;
        cv_blit(UIG_GX, graph_y());
        if (ul_view_full_panel_graph() && strip_kind() == SK_NONE)
            draw_graph_right_480(pg, t, c);
        return;
    }
#endif
    {
        uint32_t gh = graph_h();
#if FELUCCA_UNLEASHED
        int hd_core = ul_hd_core_graph(pg);
        uint32_t gw = hd_core ? (ui.home ? (ul_lay.graph_w ? ul_lay.graph_w : ul_half_w()) : uig_host_w())
                              : (ul_is_hd() ? ul_half_w() : 240u);
#else
        int hd_core = 0;
        uint32_t gw = 240u;
#endif
        uint32_t slice_h = CV_MAX / gw;
        int sliceable = (strip_kind() == SK_NONE) && ul_graph_left_sliceable(pg);
        uint32_t step = sliceable ? (slice_h ? slice_h : 1u) : gh;
        uint32_t y0;
        int32_t oy_base = 0;
        int32_t ht_base = 100;
        if (!step) step = 1u;
        if (strip_kind() != SK_NONE) {
            oy_base = (strip_kind() == SK_ADSR || strip_kind() == SK_LFO) ? 3 : 0;
            ht_base = LG_H_GRAPH - 6;
        } else if (hd_core || ul_is_hd()) {
            oy_base = 0;
            ht_base = (int32_t)gh;
        } else if (ul_graph_uses_100px_oy(pg, t)) {
            oy_base = (gh < H_GRAPH) ? 3 : (gh > H_GRAPH) ? 2 : GOY;
            ht_base = (gh < H_GRAPH) ? ((int32_t)gh - 6) : (gh > H_GRAPH) ? ((int32_t)gh - 2) : 100;
        }
        for (y0 = 0u; y0 < gh; y0 += step) {
            uint32_t sh = (gh - y0) > step ? step : (gh - y0);
            cv_begin(gw, sh, T_BG);
            cv_oy = -(int32_t)y0;
            cv_rrect(hd_core ? 8 : 3, 0, (int32_t)gw - (hd_core ? 16 : 6), (int32_t)gh, hd_core ? 8 : 5, T_SURF, T_BG);   /* the panel (MENU > LARGE: the strip) */
            cv_oy = oy_base - (int32_t)y0;
            graph_ht = ht_base;
            cv_bg = T_SURF;                                  /* (text drawn with cv_text lands on it) */
            if (strip_kind() != SK_NONE) {                   /* MENU > LARGE: the strip */
                uint32_t k = strip_kind();
                if (k == SK_SCOPE) graph_scope(c);
                else if (k == SK_ADSR) graph_adsr(t, c);
                else if (k == SK_LFO) graph_lfo(t, c);
                else graph_title();
                graph_ht = 100;
            } else if (ui.home) {
                graph_scope(c);
            } else if (!hd_core && gh > 140u && ul_w3_draw_seq_left_480(pg->graph, t, c, (int32_t)gh)) {
                /* 480x360 bespoke left panel drawn via ul_ui_w3_480.h */
            } else {
                switch (pg->graph) {
        case GR_ADSR:
            graph_adsr(t, c);
            break;
        case GR_LFO:
            graph_lfo(t, c);
            break;
        case GR_ROLL:
            if (detail_on())                          /* 1.5.1 (#199) */
                graph_detail(t, c);
            else if (drum_track(t))
                graph_grid(t, c);
            else
                graph_roll(t, c);
            break;
        case GR_SCALE:
            graph_scale(t, c);
            break;
        case GR_CHORD:
            graph_chord(t, c);
            break;
        case GR_FX:
            graph_fx(t, c);
            break;
        case GR_SLCR:
            graph_slicer(t, c);
            break;
        case GR_INS:
            graph_insert(t, c);
            break;
#if FELUCCA_UNLEASHED
        case GR_INS2:
        case GR_INS2M:
        case GR_INS3:
        case GR_INS3M: {
            int slot_i = (pg->graph == GR_INS3 || pg->graph == GR_INS3M) ? 2 : 1;
            const ul_ins2_cfg_t *c2 = (slot_i == 2)
                ? &ul_ins3[song.sel % NTRK] : &ul_ext.ins2[song.sel % NTRK];
            if (graph_h() >= 150u)
                graph_insert_wide_slot(slot_i, c2->type, c2->a, c2->b, c2->c, c2->mix, t, c);
            else
                graph_insert_vals(c2->type, c2->a, c2->b, c2->c, c2->mix, c);
            break;
        }
        case GR_MIFX:
            if (ul_is_hd()) mifx_draw_left_hd(c, (int32_t)gw, (int32_t)gh);
            else graph_fx_mifx_480(c);
            break;
        case GR_QGDLY:
            if (ul_is_hd()) qgd_draw_left_hd(c, (int32_t)gw, (int32_t)gh);
            else graph_fx_qgdly_480(c);
            break;
        case GR_AFTER:
            if (ul_is_hd()) after_draw_left_hd(c, (int32_t)gw, (int32_t)gh);
            else graph_fx_after_480(c);
            break;
        case GR_CEXT:
            if (ul_is_hd()) cext_draw_left_hd(t, c, (int32_t)gw, (int32_t)gh);
            else graph_cext_480(t, c);
            break;
#endif
        case GR_MOD:
            graph_mod(t, c);
            break;
        case GR_BROWSE:
            cv_oy = 0;
            graph_browse();
            break;
#if FELUCCA_UNLEASHED
        case GR_BFIND:
            cv_oy = 0;
            graph_bfind();
            break;
        case GR_FILT:
            graph_filt(t, c);
            break;
#endif
        case GR_SLOTS:
            cv_oy = 0;
            graph_slots();
            break;
        case GR_USER:
            cv_oy = 0;
            graph_user();
            break;
        case GR_SONG:
            cv_oy = 0;
            graph_song();
            break;
        case GR_PATS:
            cv_oy = 0;
            graph_pats();
            break;
        case GR_EVENTS:
            cv_oy = 0;
            graph_events();
            break;
#if FELUCCA_UNLEASHED
        case GR_LFO2A:
        case GR_LFO2B:
            graph_lfo2(c);
            break;
        case GR_GEN:
        case GR_GEN2:
        case GR_GEN3:
        case GR_GEN4:
            if (drum_track(t))
                graph_grid(t, c);
            else
                graph_roll(t, c);
            break;
        case GR_PARTS:
            cv_oy = 0;
            graph_parts(c);
            break;
        case GR_PARTS2:
            cv_oy = 0;
            graph_parts2(c);
            break;
        case GR_FILES:
            cv_oy = 0;
            graph_files();
            break;
        case GR_MIDI_LIB:
            cv_oy = 0;
            ul_mlib_ui_draw(0u);
            break;
        case GR_MIDI_MIX:
            cv_oy = 0;
            ul_mlib_ui_draw(1u);
            break;
        case GR_MIDI_SEQ:
            cv_oy = 0;
            ul_mlib_ui_draw(2u);
            break;
        case GR_MORPH:
            graph_morph(4, T_SURF, T_THEME);
            break;
        case GR_SUB:
        case GR_TWIN1:
        case GR_TWIN2:
        case GR_VOICE4:
        case GR_VOICE5:
        case GR_LFO_STEP:
        case GR_CYC1:
        case GR_CYC2:
        case GR_DLY3:
        case GR_MAS2:
        case GR_MAC1:
        case GR_MAC2:
        case GR_MAC3:
        case GR_FUMI_TUN:
        case GR_FUMI_MIC:
        case GR_FUMI_ART:
        case GR_FUMI_BND:
        case GR_FUMI_ARP:
        case GR_SK_NOTES:
        case GR_SK_FEEL:
        case GR_SK_TAKE:
        case GR_SK_LANE:
        case GR_SK_ENV2:
        case GR_SK_STRUM:
        case GR_SK_FOL:
        case GR_SK_SONG:
        case GR_SK_OPS:
        case GR_TS_GEN:
        case GR_TS_GEN2:
        case GR_TS_SEVO:
        case GR_TS_TWK1:
        case GR_TS_TWK2:
        case GR_TS_CORDS:
        case GR_TS_ORG:
        case GR_TS_PIECE:
        case GR_TS_LONG:
        case GR_TS_MAKE:
        case GR_TS_LAND:
        case GR_TS_SCL:
        case GR_FM6_DX7:
        case GR_GEN_EDIT:
        case GR_SMAT:
        case GR_SMGRID:
        case GR_OPQ:
        case GR_AR_FM:
        case GR_TIDES:
        case GR_SHAPER:
        case GR_MSEG:
        case GR_MLANES:
        case GR_SPICE:
        case GR_DUAL_A:
        case GR_DUAL_B:
        case GR_XYZ_MAP:
        case GR_VOCOD:
        case GR_TS_MIX:
        case GR_TS_FORM:
        case GR_TS_LEN:
        case GR_TS_TIMING:
        case GR_TS_ENERGY:
        case GR_TS_MATRIX:
        case GR_TS_KEY:
        case GR_TS_CHAIN:
        case GR_TS_PERF:
        case GR_ARP_PRO:
        case GR_ARP_SEQ:
        case GR_ARP_TAP:
        case GR_KOMPLEX:
        case GR_DIGI_FRM:
        case GR_FFT_SPEC:
        case GR_VAPRO_PRO:
        case GR_WAVE_PRO:
        case GR_WAYPNTS:
        case GR_H8_TMPL:
            graph_duell(pg->graph, c);
            break;
        case GR_NLOCK:
            ul_nlock_v2_ui_graph_left(c);
            break;
        case GR_TAPE_MOT:
            cv_oy = 0;
            ul_tape_ui_graph(c);
            break;
        case GR_WAVESCAN:
        case GR_DUELL_VA:
        case GR_FEM3D:
        case GR_TUBE_RACK:
        case GR_SPATIAL:
        case GR_XMORPH:
        case GR_FL_AUTO:
        case GR_ADD_PRO:
            ul_v547_ui_graph_left(pg->graph, c);
            break;
        case GR_WSEQ_USR: case GR_SLICE_PRO: case GR_SEEDS_PRO: case GR_VEC_ENV:
        case GR_B3_BARS: case GR_SUBH_DIV: case GR_SURGE_SCN: case GR_VOX_SATB:
        case GR_MODX_PB: case GR_FAUNA_EXT: case GR_VTL_WARPB: case GR_MRD_TRAJ:
        case GR_J106_PRO: case GR_GTR_ARTIC:
            ul_v548_ui_graph_left(pg->graph, c);
            break;
#ifdef UNLEASHED_UL_FAUNA2_STATE_H
        case GR_FAUNA_PRO: {
            uint32_t ti = song.sel % NTRK;
            const ul_fna2_cfg_t *fc = &ul_fna2_cfg[ti];
            uint32_t sp_a = (uint32_t)clamp(t->p[P_E0], 0, (int32_t)FNA_SP_N - 1);
            uint32_t sp_b = (uint32_t)(fc->species_b % FNA_SP_N);
            int32_t pw_f = (int32_t)uig_host_w(), ph_f = (int32_t)graph_ht;
            int32_t f_hd = (pw_f >= 300);
            int32_t bx0 = f_hd ? 16 : 10, bw_f = pw_f - bx0 * 2;
            int32_t py0 = f_hd ? 56 : 26, bh_f = ph_f - (f_hd ? 98 : 48);
            char hdr[32], pct[12];
            cv_oy = 0;
            cv_text_on(bx0, f_hd ? 10 : 4, f_hd ? &AF_M : &AF_S, "HYBRID SYRINX", T_THEME, T_SURF);
            fmt_int(pct, (int32_t)(fc->hybrid_morph * 100 / 127));
            str_cpy(hdr, pct, sizeof hdr);
            str_cpy(hdr + str_len(hdr), "% B", sizeof hdr - str_len(hdr));
            cv_text_r(pw_f - bx0, f_hd ? 12 : 4, &AF_S, hdr, T_ACCENT, T_SURF);
            cv_rrect(bx0, py0, bw_f, bh_f, 4, T_BG, T_SURF);
            /* Species A <-> B Vocal-Tract Formant Peaks F1 / F2 / F3 */
            {
                const fauna_sp_spec_t *sa = &FAUNA_SPEC[sp_a], *sb = &FAUNA_SPEC[sp_b];
                float m = fc->active ? ((float)fc->hybrid_morph / 127.0f) : 0.0f;
                float tsz = fc->active ? (0.60f + 0.90f * ((float)fc->tract_size / 127.0f)) : 1.0f;
                float fqs[3] = {
                    (sa->f1_hz * (1.0f - m) + sb->f1_hz * m) / tsz,
                    (sa->f2_hz * (1.0f - m) + sb->f2_hz * m) / tsz,
                    (sa->f3_hz * (1.0f - m) + sb->f3_hz * m) / tsz
                };
                int32_t k, pxp = bx0 + 6, pyp = py0 + bh_f - 8;
                for (k = 0; k < 24; k++) {
                    int32_t xk = bx0 + 6 + (bw_f - 12) * k / 23;
                    float fhz = 120.0f * fm_exp2f((float)k * (6.2f / 23.0f));
                    float resp = 0.0f;
                    int32_t fi;
                    for (fi = 0; fi < 3; fi++) {
                        float d = (fhz - fqs[fi]) / (fqs[fi] * 0.28f);
                        resp += (1.0f - 0.22f * fi) / (1.0f + d * d);
                    }
                    int32_t yk = py0 + bh_f - 8 - clamp((int32_t)(resp * (float)(bh_f - 18) * 0.72f), 2, bh_f - 14);
                    if (k > 0) cv_line(pxp, pyp, xk, yk, c);
                    pxp = xk; pyp = yk;
                }
            }
            str_cpy(hdr, N_FAUNA_SPECIES[sp_a], sizeof hdr);
            cv_text_on(bx0, py0 + bh_f + (f_hd ? 10 : 4), &AF_S, hdr, c, T_SURF);
            cv_text_r(pw_f - bx0, py0 + bh_f + (f_hd ? 10 : 4), &AF_S, N_FAUNA_SPECIES[sp_b], T_ACCENT, T_SURF);
            break;
        }
#endif
        case GR_VITALIS:
            graph_vitalis(t, c);
            break;
#if FELUCCA_UNLEASHED
        case GR_BB_EXPR: {
            int f_hd = ul_is_hd();
            const char *cur = ul_bytebeat_get_expr();
            uint32_t ops = ul_bytebeat_get_op_count();
            int32_t bx0 = f_hd ? 22 : 10, bw_b = (int32_t)uig_host_w() - 2 * bx0;
            int32_t y0 = f_hd ? 24 : 12;
            char line1[32], line2[32], line3[32], opb[24];
            uint32_t cl = 0u, j;
            while (cur && cur[cl] && cl < 95u) cl++;
            for (j = 0u; j < 28u && j < cl; j++) line1[j] = cur[j];
            line1[j] = 0;
            for (j = 0u; j < 28u && (28u + j) < cl; j++) line2[j] = cur[28u + j];
            line2[j] = 0;
            for (j = 0u; j < 28u && (56u + j) < cl; j++) line3[j] = cur[56u + j];
            line3[j] = 0;
            cv_rrect(bx0, y0, bw_b, f_hd ? 110 : 62, 6, T_BG, T_SURF);
            cv_text_on(bx0 + 8, y0 + 6, &AF_S, "USER EXP FORMULA (K1-K4 / OCT+ EDIT):", T_DIM, T_BG);
            cv_text_on(bx0 + 8, y0 + (f_hd ? 30 : 20), f_hd ? &AF_M : &AF_S, line1, T_THEME, T_BG);
            if (line2[0]) cv_text_on(bx0 + 8, y0 + (f_hd ? 56 : 34), f_hd ? &AF_M : &AF_S, line2, T_THEME, T_BG);
            if (line3[0]) cv_text_on(bx0 + 8, y0 + (f_hd ? 82 : 48), f_hd ? &AF_M : &AF_S, line3, T_THEME, T_BG);
            opb[0] = 'O'; opb[1] = 'P'; opb[2] = 'S'; opb[3] = ':'; opb[4] = ' ';
            opb[5] = (char)('0' + (ops / 10u) % 10u);
            opb[6] = (char)('0' + ops % 10u);
            opb[7] = 0;
            cv_text_on(bx0, y0 + (f_hd ? 124 : 70), &AF_S, opb, T_ACCENT, T_SURF);
            cv_text_r(bx0 + bw_b, y0 + (f_hd ? 124 : 70), &AF_S, "K4 / OCT+ = EDIT", c, T_SURF);
            /* Mini 64-sample preview waveform of USER EXP */
            {
                int32_t wy = y0 + (f_hd ? 156 : 86), wh = f_hd ? 78 : 42;
                cv_rrect(bx0, wy, bw_b, wh, 5, T_BG, T_SURF);
                uint32_t s;
                int32_t pxp = 0, pyp = wy + wh / 2;
                for (s = 0u; s < 64u; s++) {
                    uint32_t bv = bb_eval_user_vm(s * 64u, (uint32_t)clamp(t->p[P_E3], 0, 127), (uint32_t)clamp(t->p[P_E4], 0, 127)) & 255u;
                    int32_t xk = bx0 + 4 + (int32_t)((s * (uint32_t)(bw_b - 8)) / 63u);
                    int32_t yk = wy + wh - 4 - (int32_t)((bv * (uint32_t)(wh - 8)) / 255u);
                    if (s > 0u) cv_line(pxp, pyp, xk, yk, T_ACCENT);
                    pxp = xk; pyp = yk;
                }
            }
            break;
        }
        case GR_ATTR_MOD: {
            int f_hd = ul_is_hd();
            ul_attr_mod_ensure_init();
            const ul_attr_mod_cfg_t *amc = &ul_attr_mod_cfg[song.sel % NTRK];
            static const char *const LBLS[8] = { "DEPTH", "RATE", "PITCH", "FILTER", "FOLD", "AMP", "PAN", "SUB" };
            uint8_t vals[8] = { amc->depth, amc->rate, amc->d_pit, amc->d_flt, amc->d_fld, amc->d_amp, amc->d_pan, amc->d_sub };
            int32_t bx0 = f_hd ? 22 : 10, bw_b = (int32_t)uig_host_w() - 2 * bx0;
            int32_t col_w = (bw_b - 12) / 4;
            int32_t row_h = f_hd ? 98 : 54;
            uint32_t k;
            cv_text_on(bx0, f_hd ? 10 : 4, &AF_S, "ATTRACTOR CHAOS MOD (K1-K4  SHIFT:K5-K8)", T_DIM, T_SURF);
            for (k = 0u; k < 8u; k++) {
                int32_t cx = bx0 + (int32_t)(k & 3u) * (col_w + 4);
                int32_t cy = (f_hd ? 34 : 20) + (int32_t)(k >> 2) * (row_h + 6);
                int32_t fh = ((int32_t)vals[k] * (col_w - 12)) / 127;
                cv_rrect(cx, cy, col_w, row_h, 5, T_BG, T_SURF);
                cv_text_on(cx + 6, cy + 6, &AF_S, LBLS[k], T_THEME, T_BG);
                cv_rrect(cx + 6, cy + row_h - 18, col_w - 12, 10, 3, T_DIM, T_BG);
                if (fh > 0) cv_rrect(cx + 6, cy + row_h - 18, fh, 10, 3, (k < 2u) ? T_ACCENT : c, T_BG);
            }
            break;
        }
#endif
        case GR_PLAITS_PRO:
        case GR_BRAIDS_PRO:
            cv_oy = 0;
            mi_pro_ui_graph(pg->graph, c);
            break;
        case GR_XYZ:
            graph_xyz(c);
            break;
        case GR_CLOCK:
            graph_clock(c);
            break;
        case GR_ARP:
            graph_arp_visual(t, c);
            break;
        case GR_ARP2:
            graph_arp2_visual(t, c);
            break;
#endif
        case GR_TOOLS:
            panel_note("TURN TO PICK", "[OCT+] CONFIRM", 0);
            break;
#if FELUCCA_SLICE
        case GR_SLICES:
            cv_oy = 0;
            graph_slices();
            break;
#endif
        case GR_FMOP:
        case GR_FMOP2:
            if (fop_ok()) graph_fm6(t, c, fop_op % 6u);   /* the chart, the operator picked */
            break;
        case GR_FMENV:
            if (fop_ok()) graph_fm6env(t, c);
            break;
        case GR_P5OSC:
        case GR_P5FLT:
        case GR_P5ENV:
        case GR_P5MOD:
            p5u_graph(pg->graph, c);
            break;
        default:
            if (pg->graph == GR_NONE && pg->fam == FAM_FX) {
                if (pg->id[0] == G_CRATE) graph_fx_chorus_480(c);
                else if (pg->id[0] == G_DTIME) graph_fx_dly_480(c);
                else if (pg->id[0] == G_RTYPE) graph_fx_reverb_480(c);
                else graph_duell_master(t, c, 0);
            } else if (pg->scope == SC_ENGINE && t->eng_req % NENGINES == 7u) graph_wheel(t, c);
            else if (pg->scope == SC_ENGINE && ENGINES[t->eng_req % NENGINES] == &ENG_SAMPLE && sample_wave.ready) graph_sample(c);
            else if (pg->scope == SC_ENGINE && t->eng_req % NENGINES == ENGI_FM6) graph_fm6(t, c, 6u);   /* EDIT 1 and 2 */
#if FELUCCA_UNLEASHED
            else if (pg->scope == SC_ENGINE && t->eng_req % NENGINES == ENGI_VOXSING) { graph_voxsing(t, c); }
            else if (pg->scope == SC_ENGINE && t->eng_req % NENGINES == ENGI_HYPER8)  { graph_hyper8(t, c); }
            else if (pg->scope == SC_ENGINE && t->eng_req % NENGINES == ENGI_VITALIS) { graph_vitalis(t, c); }
            else if (pg->scope == SC_ENGINE && t->eng_req % NENGINES == ENGI_VECTOR)  { graph_vector(t, c); }
            else if (pg->scope == SC_ENGINE && ul_v220_eng_graph_left(t->eng_req % NENGINES, t, c, (int32_t)graph_h())) {}
#endif
#if FELUCCA_FM4
            else if ((pg->scope == SC_ENGINE || pg->id[0] == P_FM1_LEVEL) && t->eng_req % NENGINES == ENGI_DIGITAL)
                graph_fm(t, c);                      /* (OP LEVEL too: the levels on the chart) */
#endif
            else { graph_scope(c); }
            break;
        }
            }
            graph_ht = 100;
            cv_oy = 0;
            cv_blit(UIG_GX, graph_y() + y0);
        }
    }
#if FELUCCA_UNLEASHED
    if (!ul_hd_core_graph(pg) && ul_view_full_panel_graph() && strip_kind() == SK_NONE)
        draw_graph_right_480(pg, t, c);
#endif
}
