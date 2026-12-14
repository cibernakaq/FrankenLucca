/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * Host unit & DSP verification for Wave 4 Track 4C (Lote 18):
 *   1. Vector Waypoints: 4-corner A/B/C/D bilinear morphing, capture, defaults, Orbit LFO, UI/touch
 *   2. HYPER8 Calibration + Soft-Knee Headroom across all 32 presets (0..23 untouched, 24..31 calibrated)
 *   3. HYPER8 8 Curated Macro Templates x 5 expressive non-destructive pots
 *   4. Smart Musical Explorer (ul_mut_smart_apply): 5 FX & 5 ENV styles, bounded & keeps param_kept
 *   5. ED_CRV SysEx roundtrips: opcodes 108, 109, 110
 */
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _MSC_VER
#pragma section(".pool", read, write)
#endif
#ifndef __GNUC__
#define __attribute__(x)
#endif

#define memset felucca_memset
#define memcpy felucca_memcpy
#define memcmp felucca_memcmp
#include "felucca_tables.h"
#include "../firmware/bsp/chip/libc.c"
#undef memset
#undef memcpy
#undef memcmp

static struct { volatile uint32_t notes, buttons; } fm1_in;
static void fm1_delay_ms(uint32_t ms) { (void)ms; }
static uint32_t up_pat_count(void) { return 0u; }
static int ul_up_pat_read(uint32_t rank, uint32_t step, uint8_t *note, uint8_t *flags, char *name12)
{
    (void)rank; (void)step; (void)note; (void)flags; (void)name12;
    return 0;
}

#include "../firmware/src/core.h"
#include "../firmware/src/engines.c"
#include "../firmware/src/params.c"
#include "../firmware/src/mod.c"
#include "../firmware/src/voice.c"
#include "../firmware/src/slicer.c"
#include "../firmware/src/fx.c"
#include "../firmware/bsp/chip/usb.c"
#include "../firmware/src/midi_uart.c"
#include "../firmware/src/song_chain.c"
#include "../firmware/src/seq.c"

/* Stubs for external Mutable Instruments DSP units linked separately in full firmware */
void mi_cld_init(void) {}
void mi_cld_clear(void) {}
void mi_cld_process(int32_t m, const int32_t *i, int32_t *wl, int32_t *wr, uint32_t n, float a, float b, float c, float d, float e, float f, float g, int32_t h)
{
    (void)m; (void)i; (void)wl; (void)wr; (void)n; (void)a; (void)b; (void)c; (void)d; (void)e; (void)f; (void)g; (void)h;
}
void mi_bds_init(void) {}
void mi_bds_clear(void) {}
void mi_bds_process(int32_t m, const int32_t *i, int32_t *wl, int32_t *wr, uint32_t n, float a, float b, float c, float d, float e, float f, float g, float h, int32_t k)
{
    (void)m; (void)i; (void)wl; (void)wr; (void)n; (void)a; (void)b; (void)c; (void)d; (void)e; (void)f; (void)g; (void)h; (void)k;
}
void mi_wrp_reset(uint32_t ti) { (void)ti; }
void mi_wrp_process(uint32_t ti, int32_t ee, const int32_t *in, int32_t *om, int32_t *os, uint32_t n, float a, float b, float c, float nm)
{
    (void)ti; (void)ee; (void)in; (void)om; (void)os; (void)n; (void)a; (void)b; (void)c; (void)nm;
}
void mi_wrp_vocoder_reset(uint32_t ti) { (void)ti; }
void mi_wrp_vocoder(uint32_t ti, const int32_t *c, const int32_t *m, int32_t *ol, int32_t *or_, uint32_t n, float r, float f, float mg, float cg)
{
    (void)ti; (void)c; (void)m; (void)ol; (void)or_; (void)n; (void)r; (void)f; (void)mg; (void)cg;
}
void mi_bsv_init(void *mem) { (void)mem; }
void mi_bsv_render(void *mem, int32_t b, int32_t rm, float nm, float wp, float gs, float gsh, float gd, float gw, int32_t fr, float *ol, float *or_, uint32_t n)
{
    (void)mem; (void)b; (void)rm; (void)nm; (void)wp; (void)gs; (void)gsh; (void)gd; (void)gw; (void)fr; (void)ol; (void)or_; (void)n;
}
void mi_bsv_rev_init(uint32_t p) { (void)p; }
void mi_bsv_rev_process(uint32_t p, float ra, float *il, float *ir, uint32_t n)
{
    (void)p; (void)ra; (void)il; (void)ir; (void)n;
}
unsigned mi_plx_size(int model) { (void)model; return 64u; }
int mi_plx_init(int model, void *mem, unsigned n) { (void)model; (void)mem; (void)n; return 0; }
void mi_plx_render(void *mem, const mi_plx_params_t *p, float *out, float *aux, unsigned n)
{
    (void)mem; (void)p; (void)out; (void)aux; (void)n;
}
unsigned mi_elx_size(void) { return 64u; }
void mi_elx_init(void *mem) { (void)mem; }
void mi_elx_render(void *mem, const mi_elx_params_t *q, int gate, float *out, unsigned n)
{
    (void)mem; (void)q; (void)gate; (void)out; (void)n;
}
unsigned mi_rgx_size(void) { return 64u; }
void mi_rgx_init(void *mem) { (void)mem; }
void mi_rgx_render(void *mem, const mi_rgx_params_t *p, float *out, float *aux, unsigned n)
{
    (void)mem; (void)p; (void)out; (void)aux; (void)n;
}
unsigned mi_brx_size(void) { return 64u; }
void mi_brx_init(void *mem) { (void)mem; }
void mi_brx_render(void *mem, const mi_brx_params_t *p, int16_t *out, unsigned n)
{
    (void)mem; (void)p; (void)out; (void)n;
}

/* Lightweight UI stubs to compile & smoke-test GR_WAYPNTS & GR_H8_TMPL */
#define T_BG      0x0000u
#define T_SURF    0x1082u
#define T_RAISE   0x2104u
#define T_DIM     0x4208u
#define T_MID     0x7BEFu
#define T_TEXT    0xFFFFu
#define T_INK     0x0000u
#define T_ACCENT  0xFBE0u
#define T_THEME   0x07FFu
#define T_TRK(i)  ((uint16_t)(0x4000u + (i) * 0x1111u))

static int AF_S = 1;
static int32_t cv_oy = 0;
static struct {
    int force;
} ui;
static uint32_t test_graph_h = 200u;
static uint32_t ui_draw_rects = 0u, ui_draw_frames = 0u, ui_draw_lines = 0u, ui_draw_texts = 0u;
static char ui_all_texts[4096];
static uint32_t ui_all_len = 0u;
static char ui_last_msg[64];

static uint32_t graph_h(void) { return test_graph_h; }
static void ui_message(const char *s)
{
    str_cpy(ui_last_msg, s ? s : "", sizeof(ui_last_msg));
}
static void ui_record_text(const char *s)
{
    uint32_t n;
    ui_draw_texts++;
    if (!s) return;
    n = (uint32_t)strlen(s);
    if (ui_all_len + n + 2u < sizeof(ui_all_texts)) {
        memcpy(ui_all_texts + ui_all_len, s, n);
        ui_all_len += n;
        ui_all_texts[ui_all_len++] = '|';
        ui_all_texts[ui_all_len] = 0;
    }
}
static void cv_text_on(int32_t x, int32_t y, const int *f, const char *s, uint16_t fg, uint16_t bg)
{
    (void)x; (void)y; (void)f; (void)fg; (void)bg;
    ui_record_text(s);
}
static void cv_text_in(int32_t x, int32_t y, int32_t w, const int *f, const char *s, uint16_t fg, uint16_t bg)
{
    (void)x; (void)y; (void)w; (void)f; (void)fg; (void)bg;
    ui_record_text(s);
}
static void cv_text_r(int32_t x, int32_t y, const int *f, const char *s, uint16_t fg, uint16_t bg)
{
    (void)x; (void)y; (void)f; (void)fg; (void)bg;
    ui_record_text(s);
}
static void cv_rect(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t c)
{
    (void)x; (void)y; (void)w; (void)h; (void)c;
    ui_draw_rects++;
}
static void cv_rrect(int32_t x, int32_t y, int32_t w, int32_t h, int32_t r, uint16_t fg, uint16_t bg)
{
    (void)x; (void)y; (void)w; (void)h; (void)r; (void)fg; (void)bg;
    ui_draw_rects++;
}
static void cv_frame(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t fg)
{
    (void)x; (void)y; (void)w; (void)h; (void)fg;
    ui_draw_frames++;
}
static void cv_line(int32_t x0, int32_t y0, int32_t x1, int32_t y1, uint16_t c)
{
    (void)x0; (void)y0; (void)x1; (void)y1; (void)c;
    ui_draw_lines++;
}

static uint8_t emit_buf[64];
static uint32_t emit_len = 0u;
static void ed_b(uint32_t b)
{
    if (emit_len < sizeof(emit_buf))
        emit_buf[emit_len++] = (uint8_t)(b & 0xFFu);
}

#include "../firmware/src/unleashed/lote18/ul_waypoints.h"
#include "../firmware/src/unleashed/lote18/ul_waypoints.c"

/* ---------------------------------------------------------------------------
 * Test Harness Helpers
 * --------------------------------------------------------------------------- */
static int g_pass = 0, g_fail = 0;

static void check(const char *name, int cond)
{
    if (cond) {
        g_pass++;
    } else {
        g_fail++;
        printf("  [FAIL] %s\n", name);
    }
}

static void preset_apply_sim(track_t *t, uint32_t e, uint32_t pi)
{
    static const uint8_t FX_DEF[4] = {0, 24, 28, 36};
    const preset_t *p = &ENGINES[e]->presets[pi];
    uint32_t i;
    t->eng_req = (uint8_t)e;
    t->engine = (uint8_t)e;
    t->preset = (uint8_t)pi;
    for (i = 0u; i < 8u; i++) t->p[P_E0 + i] = p->e[i];
    t->p[P_ATK] = p->env[0];
    t->p[P_DEC] = p->env[1];
    t->p[P_SUS] = p->env[2];
    t->p[P_REL] = p->env[3];
    t->p[P_ED_FLT] = p->fenv;
    t->p[P_VOICE] = p->mono ? V_LEGATO : V_POLY;
    for (i = 0u; i < 4u; i++)
        t->p[P_DIST + i] = (int16_t)(p->fx[i] ? p->fx[i] - 1 : FX_DEF[i]);
    eng_mem_claim(t);
}

static void reset_engine_state(void)
{
    uint32_t i, k;
    memset(&song, 0, sizeof(song));
    memset(trk, 0, sizeof(trk));
    memset(&ul_ext, 0, sizeof(ul_ext));
    memset(h8_preset_seen, 0, sizeof(h8_preset_seen));
    memset(h8_eff, 0, sizeof(h8_eff));
    memset(ul_wpt_cfg, 0, sizeof(ul_wpt_cfg));
    memset(ul_wp_rt, 0, sizeof(ul_wp_rt));
    memset(ul_h8_tmpl_cfg, 0, sizeof(ul_h8_tmpl_cfg));
    memset(ul_wp_ui_sub, 0, sizeof(ul_wp_ui_sub));
    memset(ul_h8_tmpl_ui_bank, 0, sizeof(ul_h8_tmpl_ui_bank));
    memset(ul_mut_smart_fx_sel, 0, sizeof(ul_mut_smart_fx_sel));
    memset(ul_mut_smart_env_sel, 0, sizeof(ul_mut_smart_env_sel));
    ul_wp_inited = 0u;
    ul_mut_smart_rng = 0x5A17C3E9u;
    for (i = 0u; i < G_COUNT; i++) song.g[i] = GP[i].def;
    song.g[G_RTYPE] = 2;
    song.g[G_BPM] = 120;
    song.master_q12 = 4096;
    song.sel = 0u;
    for (k = 0u; k < NTRK; k++) {
        for (i = 0u; i < P_E0; i++) trk[k].p[i] = TP[i].def;
        preset_apply_sim(&trk[k], ENGI_HYPER8, 0u);
    }
}

static void measure_hyper8_preset(uint32_t pi, int poly_chord, double *rms_out, double *pk_out)
{
    int32_t buf[2 * CTL];
    double sq = 0.0;
    int32_t peak = 0;
    uint32_t b, i, nblk = 700u;

    reset_engine_state();
    preset_apply_sim(&trk[0], ENGI_HYPER8, pi);
    trk[0].p[P_DIST] = trk[0].p[P_CHOR] = trk[0].p[P_DLY] = trk[0].p[P_REV] = 0;

    if (poly_chord && !ENGINES[ENGI_HYPER8]->presets[pi].mono) {
        trk_note_on(&trk[0], 60u, 100u);
        trk_note_on(&trk[0], 64u, 100u);
        trk_note_on(&trk[0], 67u, 100u);
        trk_note_on(&trk[0], 71u, 100u);
    } else {
        trk_note_on(&trk[0], 60u, 100u);
    }

    for (b = 0u; b < nblk; b++) {
        if (b == 550u) {
            trk_note_off(&trk[0], 60u);
            if (poly_chord && !ENGINES[ENGI_HYPER8]->presets[pi].mono) {
                trk_note_off(&trk[0], 64u);
                trk_note_off(&trk[0], 67u);
                trk_note_off(&trk[0], 71u);
            }
        }
        mix_block(buf, CTL);
        for (i = 0u; i < 2u * CTL; i++) {
            double s = (double)buf[i] / 32768.0;
            int32_t av = buf[i] < 0 ? -buf[i] : buf[i];
            if (av > peak) peak = av;
            sq += s * s;
        }
    }
    *rms_out = sqrt(sq / (double)(nblk * 2u * CTL));
    *pk_out = (double)peak / 32768.0;
}

/* ---------------------------------------------------------------------------
 * Suite 1: Vector Waypoints Bilinear Exactness, Capture, Defaults, Orbit
 * --------------------------------------------------------------------------- */
static void test_waypoints_bilinear_and_orbit(void)
{
    uint32_t i, k;
    printf("[1] Vector Waypoints bilinear morphing & orbit...\n");
    reset_engine_state();
    preset_apply_sim(&trk[0], ENGI_HYPER8, 0u);

    /* Explicit 4 corners A(0,0), B(127,0), C(0,127), D(127,127) */
    ul_wp_ensure_defaults();
    for (k = 0u; k < UL_WP_CORNERS; k++) {
        memset(&ul_wpt_cfg[0].corner[k], 0, sizeof(ul_wp_corner_t));
        ul_wpt_cfg[0].corner[k].valid = 1u;
    }
    /* A */
    ul_wpt_cfg[0].corner[0].e[1] = 10;   ul_wpt_cfg[0].corner[0].e[2] = 20;
    ul_wpt_cfg[0].corner[0].atk  = 4;    ul_wpt_cfg[0].corner[0].rel  = 20;
    ul_wpt_cfg[0].corner[0].ed_flt = -30; ul_wpt_cfg[0].corner[0].rev = 10;
    ul_wpt_cfg[0].corner[0].f2_cut = 40;  ul_wpt_cfg[0].corner[0].f2_res = 12;
    /* B */
    ul_wpt_cfg[0].corner[1].e[1] = 90;   ul_wpt_cfg[0].corner[1].e[2] = 60;
    ul_wpt_cfg[0].corner[1].atk  = 44;   ul_wpt_cfg[0].corner[1].rel  = 60;
    ul_wpt_cfg[0].corner[1].ed_flt = 10;  ul_wpt_cfg[0].corner[1].rev = 50;
    ul_wpt_cfg[0].corner[1].f2_cut = 80;  ul_wpt_cfg[0].corner[1].f2_res = 48;
    /* C */
    ul_wpt_cfg[0].corner[2].e[1] = 30;   ul_wpt_cfg[0].corner[2].e[2] = 100;
    ul_wpt_cfg[0].corner[2].atk  = 24;   ul_wpt_cfg[0].corner[2].rel  = 80;
    ul_wpt_cfg[0].corner[2].ed_flt = -10; ul_wpt_cfg[0].corner[2].rev = 70;
    ul_wpt_cfg[0].corner[2].f2_cut = 60;  ul_wpt_cfg[0].corner[2].f2_res = 72;
    /* D */
    ul_wpt_cfg[0].corner[3].e[1] = 110;  ul_wpt_cfg[0].corner[3].e[2] = 120;
    ul_wpt_cfg[0].corner[3].atk  = 84;   ul_wpt_cfg[0].corner[3].rel  = 120;
    ul_wpt_cfg[0].corner[3].ed_flt = 50;  ul_wpt_cfg[0].corner[3].rev = 110;
    ul_wpt_cfg[0].corner[3].f2_cut = 120; ul_wpt_cfg[0].corner[3].f2_res = 108;

    /* Corner A (0, 0) */
    ul_wp_apply_xy(0u, 0u, 0u);
    check("WP corner (0,0)==A e1", trk[0].p[P_E1] == 10 && trk[0].p[P_E2] == 20);
    check("WP corner (0,0)==A env/fx/f2", trk[0].p[P_ATK] == 4 && trk[0].p[P_ED_FLT] == -30 &&
                                          trk[0].p[P_REV] == 10 && ul_ext.duell[0].f2_res == 12 &&
                                          ul_wp_f2_cut_get(&ul_ext.duell[0]) == 40);

    /* Corner B (127, 0) */
    ul_wp_apply_xy(0u, 127u, 0u);
    check("WP corner (127,0)==B e1/atk/rev", trk[0].p[P_E1] == 90 && trk[0].p[P_ATK] == 44 && trk[0].p[P_REV] == 50);

    /* Corner C (0, 127) */
    ul_wp_apply_xy(0u, 0u, 127u);
    check("WP corner (0,127)==C e2/rel/f2", trk[0].p[P_E2] == 100 && trk[0].p[P_REL] == 80 && ul_ext.duell[0].f2_res == 72);

    /* Corner D (127, 127) */
    ul_wp_apply_xy(0u, 127u, 127u);
    check("WP corner (127,127)==D e1/ed_flt/f2", trk[0].p[P_E1] == 110 && trk[0].p[P_ED_FLT] == 50 &&
                                                 ul_wp_f2_cut_get(&ul_ext.duell[0]) == 120);

    /* Center (64, 64) ~ average of A, B, C, D within 1 step */
    ul_wp_apply_xy(0u, 64u, 64u);
    check("WP center (64,64) avg e1", abs(trk[0].p[P_E1] - 60) <= 1);
    check("WP center (64,64) avg atk/rev", abs(trk[0].p[P_ATK] - 39) <= 1 && abs(trk[0].p[P_REV] - 60) <= 1);
    check("WP center (64,64) avg ed_flt", abs(trk[0].p[P_ED_FLT] - 5) <= 1);

    /* 1-click capture from track state */
    trk[0].p[P_E1] = 77;
    trk[0].p[P_DLY] = 63;
    trk[0].p[P_SUS] = 95;
    ul_ext.duell[0].f2_res = 88u;
    ul_wp_capture(0u, 2u);
    check("WP capture corner C stores live values", ul_wpt_cfg[0].corner[2].e[1] == 77 &&
          ul_wpt_cfg[0].corner[2].dly == 63 && ul_wpt_cfg[0].corner[2].sus == 95 &&
          ul_wpt_cfg[0].corner[2].f2_res == 88u && ul_wpt_cfg[0].corner[2].valid == 1u);

    /* Orbit LFO advance & trail population */
    ul_wpt_cfg[0].x = 64u;
    ul_wpt_cfg[0].y = 64u;
    ul_wpt_cfg[0].active = 1u;
    ul_wpt_cfg[0].orbit_on = 1u;
    ul_wpt_cfg[0].orbit_rate = 96u;
    ul_wpt_cfg[0].orbit_amt = 80u;
    {
        uint8_t minx = 255u, maxx = 0u, miny = 255u, maxy = 0u;
        for (i = 0u; i < 80u; i++) {
            ul_wp_block_tick(0u);
            if (ul_wpt_cfg[0].eff_x < minx) minx = ul_wpt_cfg[0].eff_x;
            if (ul_wpt_cfg[0].eff_x > maxx) maxx = ul_wpt_cfg[0].eff_x;
            if (ul_wpt_cfg[0].eff_y < miny) miny = ul_wpt_cfg[0].eff_y;
            if (ul_wpt_cfg[0].eff_y > maxy) maxy = ul_wpt_cfg[0].eff_y;
        }
        check("WP orbit LFO spans X and Y range", (maxx - minx) >= 30u && (maxy - miny) >= 30u);
        check("WP orbit eff_xy tracks modulated track sound",
              trk[0].p[P_E1] >= 10 && trk[0].p[P_E1] <= 110);
    }

    /* Turning orbit off snaps eff_x/y back to base x/y on tick */
    ul_wpt_cfg[0].orbit_on = 0u;
    ul_wpt_cfg[0].x = 18u;
    ul_wpt_cfg[0].y = 99u;
    ul_wp_orbit_tick(0u);
    check("WP orbit off snaps eff_xy back", ul_wpt_cfg[0].eff_x == 18u && ul_wpt_cfg[0].eff_y == 99u);

    /* Ensure seed_corners generates 4 distinct valid corners */
    ul_wp_seed_corners(0u);
    check("WP seed_corners marks all 4 valid and differs B/C/D from A",
          ul_wpt_cfg[0].corner[0].valid && ul_wpt_cfg[0].corner[1].valid &&
          ul_wpt_cfg[0].corner[2].valid && ul_wpt_cfg[0].corner[3].valid &&
          ul_wpt_cfg[0].corner[1].ed_flt != ul_wpt_cfg[0].corner[0].ed_flt &&
          ul_wpt_cfg[0].corner[2].rev != ul_wpt_cfg[0].corner[0].rev);
}

/* ---------------------------------------------------------------------------
 * Suite 2: HYPER8 Calibration, Headroom, and 32 Presets (0..23 + 24..31)
 * --------------------------------------------------------------------------- */
static void test_hyper8_calibration_and_presets(void)
{
    uint32_t pi;
    double min_rms = 99.0, max_rms = 0.0, max_pk = 0.0;
    printf("[2] HYPER8 gain calibration & 32 presets...\n");

    check("HYPER8 preset count is 32", ENG_HYPER8.npresets == 32u);
    check("HYPER8 presets 0..23 untouched anchors",
          strcmp(HYPER8_PRESETS[0].name, "HYPER8 INIT") == 0 &&
          strcmp(HYPER8_PRESETS[5].name, "NEBULA PAD") == 0 &&
          strcmp(HYPER8_PRESETS[23].name, "DX BELLS 8-OP") == 0);
    check("HYPER8 new calibrated presets 24..31 names",
          strcmp(HYPER8_PRESETS[24].name, "FLUTE 8-OP") == 0 &&
          strcmp(HYPER8_PRESETS[25].name, "GLASS PAD 8-OP") == 0 &&
          strcmp(HYPER8_PRESETS[26].name, "WOOD PERC 8-OP") == 0 &&
          strcmp(HYPER8_PRESETS[27].name, "AIR CHOIR 8-OP") == 0 &&
          strcmp(HYPER8_PRESETS[28].name, "METAL INDUST 8-OP") == 0 &&
          strcmp(HYPER8_PRESETS[29].name, "WARM KEYS 8-OP") == 0 &&
          strcmp(HYPER8_PRESETS[30].name, "DONK SUB 8-OP") == 0 &&
          strcmp(HYPER8_PRESETS[31].name, "STEEL DRUM 8-OP") == 0);

    for (pi = 0u; pi < ENG_HYPER8.npresets; pi++) {
        double rms = 0.0, pk = 0.0;
        measure_hyper8_preset(pi, 1, &rms, &pk);
        if (rms < min_rms) min_rms = rms;
        if (rms > max_rms) max_rms = rms;
        if (pk > max_pk) max_pk = pk;
        if (rms < 0.04 || rms > 0.35 || pk >= 0.85) {
            printf("  [NOTE] preset %2u %-9s rms=%.4f pk=%.4f\n",
                   (unsigned)pi, HYPER8_PRESETS[pi].name, rms, pk);
        }
    }
    printf("  HYPER8 32-preset poly RMS range [%.4f .. %.4f], max peak %.4f\n",
           min_rms, max_rms, max_pk);
    check("HYPER8 all 32 presets poly RMS in [0.04, 0.35]", min_rms >= 0.04 && max_rms <= 0.35);
    check("HYPER8 all 32 presets zero clipping (pk < 0.85)", max_pk < 0.85);
}

/* ---------------------------------------------------------------------------
 * Suite 3: HYPER8 8 Curated Macro Templates & 5 Expressive Pots
 * --------------------------------------------------------------------------- */
static void test_hyper8_macro_templates(void)
{
    uint32_t ti_idx;
    int16_t base_e1, base_e2, base_atk, base_rel;
    printf("[3] HYPER8 8 Curated Macro Templates & 5 pots...\n");
    reset_engine_state();
    preset_apply_sim(&trk[0], ENGI_HYPER8, 24u); /* POLY BRS+ */

    base_e1  = trk[0].p[P_E1];
    base_e2  = trk[0].p[P_E2];
    base_atk = trk[0].p[P_ATK];
    base_rel = trk[0].p[P_REL];

    for (ti_idx = 0u; ti_idx < UL_H8_TMPL_N; ti_idx++) {
        const int8_t hi_pots[5] = {50, 48, 44, -40, 52};
        int16_t first_e1, first_e4, first_atk;

        ul_h8_tmpl_set(0u, (uint8_t)ti_idx, hi_pots);
        first_e1  = trk[0].p[P_E1];
        first_e4  = trk[0].p[P_E4];
        first_atk = trk[0].p[P_ATK];

        /* Repeated apply must remain idempotent */
        ul_h8_tmpl_apply(0u);
        check("H8 template idempotent across repeated apply",
              trk[0].p[P_E1] == first_e1 && trk[0].p[P_E4] == first_e4 && trk[0].p[P_ATK] == first_atk);
        check("H8 template keeps params in descriptor bounds",
              trk[0].p[P_E1] >= 0 && trk[0].p[P_E1] <= 127 &&
              trk[0].p[P_E3] >= -64 && trk[0].p[P_E3] <= 63 &&
              trk[0].p[P_E5] >= -64 && trk[0].p[P_E5] <= 63 &&
              trk[0].p[P_ATK] >= 0 && trk[0].p[P_ATK] <= 127);

        if (ti_idx > 0u) {
            check("H8 non-custom template creates modulation vs baseline",
                  trk[0].p[P_E1] != base_e1 || trk[0].p[P_E2] != base_e2 || trk[0].p[P_ATK] != base_atk);
        }
    }

    ul_h8_tmpl_reset(0u);
    check("H8 reset restores exact baseline non-destructively",
          trk[0].p[P_E1] == base_e1 && trk[0].p[P_E2] == base_e2 &&
          trk[0].p[P_ATK] == base_atk && trk[0].p[P_REL] == base_rel &&
          ul_h8_tmpl_cfg[0].tmpl == H8T_CUSTOM);
}

/* ---------------------------------------------------------------------------
 * Suite 4: Smart Musical Explorer (ul_mut_smart_apply)
 * --------------------------------------------------------------------------- */
static void test_smart_musical_explorer(void)
{
    uint32_t s;
    static const int32_t kept_ids[] = {
        P_LEVEL, P_PAN, P_MUTE, P_AMODE, P_SGATE, P_SLCR, P_SLDEPTH, P_CHRD, P_VOICE, P_SQNT
    };
    int16_t kept_snap[10];
    int16_t e_snap[8];
    printf("[4] Smart Musical Explorer (ul_mut_smart_apply)...\n");
    reset_engine_state();
    preset_apply_sim(&trk[1], ENGI_HYPER8, 3u);

    trk[1].p[P_LEVEL]   = 91;
    trk[1].p[P_PAN]     = -19;
    trk[1].p[P_MUTE]    = 0;
    trk[1].p[P_AMODE]   = 2;
    trk[1].p[P_SGATE]   = 77;
    trk[1].p[P_SLCR]    = 1;
    trk[1].p[P_SLDEPTH] = 45;
    trk[1].p[P_CHRD]    = 3;
    trk[1].p[P_VOICE]   = 2;
    trk[1].p[P_SQNT]    = 4;
    for (s = 0u; s < 10u; s++) kept_snap[s] = trk[1].p[kept_ids[s]];
    for (s = 0u; s < 8u; s++)  e_snap[s] = trk[1].p[P_E0 + s];

    for (s = 0u; s < UL_SFX_N; s++) {
        ul_mut_smart_apply(&trk[1], UL_SMART_FX, s, 96u);
        check("Smart FX bounds match style range",
              trk[1].p[P_DIST] >= UL_SMART_FX_STYLES[s].lo[0] && trk[1].p[P_DIST] <= UL_SMART_FX_STYLES[s].hi[0] &&
              trk[1].p[P_CHOR] >= UL_SMART_FX_STYLES[s].lo[1] && trk[1].p[P_CHOR] <= UL_SMART_FX_STYLES[s].hi[1] &&
              trk[1].p[P_DLY]  >= UL_SMART_FX_STYLES[s].lo[2] && trk[1].p[P_DLY]  <= UL_SMART_FX_STYLES[s].hi[2] &&
              trk[1].p[P_REV]  >= UL_SMART_FX_STYLES[s].lo[3] && trk[1].p[P_REV]  <= UL_SMART_FX_STYLES[s].hi[3]);
    }

    for (s = 0u; s < UL_SENV_N; s++) {
        ul_mut_smart_apply(&trk[1], UL_SMART_ENV, s, 96u);
        check("Smart ENV bounds match style range",
              trk[1].p[P_ATK]    >= UL_SMART_ENV_STYLES[s].lo[0] && trk[1].p[P_ATK]    <= UL_SMART_ENV_STYLES[s].hi[0] &&
              trk[1].p[P_DEC]    >= UL_SMART_ENV_STYLES[s].lo[1] && trk[1].p[P_DEC]    <= UL_SMART_ENV_STYLES[s].hi[1] &&
              trk[1].p[P_SUS]    >= UL_SMART_ENV_STYLES[s].lo[2] && trk[1].p[P_SUS]    <= UL_SMART_ENV_STYLES[s].hi[2] &&
              trk[1].p[P_REL]    >= UL_SMART_ENV_STYLES[s].lo[3] && trk[1].p[P_REL]    <= UL_SMART_ENV_STYLES[s].hi[3] &&
              trk[1].p[P_ED_FLT] >= UL_SMART_ENV_STYLES[s].lo[4] && trk[1].p[P_ED_FLT] <= UL_SMART_ENV_STYLES[s].hi[4]);
    }

    for (s = 0u; s < 10u; s++) {
        check("Smart explorer preserves param_kept", trk[1].p[kept_ids[s]] == kept_snap[s]);
    }
    for (s = 0u; s < 8u; s++) {
        check("Smart explorer preserves P_E0..P_E7", trk[1].p[P_E0 + s] == e_snap[s]);
    }
}

/* ---------------------------------------------------------------------------
 * Suite 5: ED_CRV SysEx 108 / 109 / 110 Roundtrips
 * --------------------------------------------------------------------------- */
static void test_sysex_roundtrips(void)
{
    uint8_t out[48];
    uint32_t out_len = 0u, i;
    int all_7bit = 1;
    printf("[5] ED_CRV SysEx 108/109/110 roundtrips...\n");
    reset_engine_state();
    preset_apply_sim(&trk[2], ENGI_HYPER8, 25u);

    /* 108: set_xy, set_orbit, capture, get_corner */
    {
        const uint8_t d1[5] = {1u, 2u, 40u, 85u, 1u};
        const uint8_t d2[7] = {3u, 2u, 1u, 60u, 55u, 2u, 1u};
        const uint8_t d3[3] = {2u, 2u, 1u};
        const uint8_t d4[3] = {5u, 2u, 1u};
        check("SysEx 108 set_xy returns 14 bytes",
              ul_wp_sysex_exec(108u, d1, 5u, out, sizeof(out), &out_len) &&
              out_len == 14u && out[0] == 108u && out[3] == 1u && out[4] == 40u && out[5] == 85u);
        check("SysEx 108 set_orbit roundtrips orbit state",
              ul_wp_sysex_exec(108u, d2, 7u, out, sizeof(out), &out_len) &&
              out_len == 14u && out[8] == 1u && out[9] == 60u && out[10] == 55u && out[11] == 2u);
        check("SysEx 108 capture returns valid corner mask",
              ul_wp_sysex_exec(108u, d3, 3u, out, sizeof(out), &out_len) &&
              (out[13] & 0x0Fu) == 0x0Fu);
        check("SysEx 108 get_corner returns 23-byte 7-bit snapshot",
              ul_wp_sysex_exec(108u, d4, 3u, out, sizeof(out), &out_len) &&
              out_len == 23u && out[0] == 108u && out[1] == 5u && out[2] == 2u && out[3] == 1u && out[4] == 1u);
        for (i = 0u; i < out_len; i++) if (out[i] > 127u) all_7bit = 0;
        check("SysEx 108 payload strictly 7-bit clean", all_7bit);
    }

    /* 109: H8 Curated Macro Template set, single pot, reset, and ul_wp_sysex emit */
    {
        const uint8_t d1[8] = {1u, 2u, H8T_DX_BELLS, 64u + 30u, 64u - 12u, 64u + 20u, 64u + 15u, 64u + 10u};
        const uint8_t d2[4] = {2u, 2u, 1u, 64u + 45u};
        const uint8_t d3[2] = {3u, 2u};
        check("SysEx 109 set_tmpl_pots returns template + 5 pots + 7 H8 params",
              ul_wp_sysex_exec(109u, d1, 8u, out, sizeof(out), &out_len) &&
              out_len == 16u && out[0] == 109u && out[3] == H8T_DX_BELLS &&
              out[4] == 94u && out[5] == 52u && out[6] == 84u);
        check("SysEx 109 set_pot updates pot 1",
              ul_wp_sysex_exec(109u, d2, 4u, out, sizeof(out), &out_len) &&
              out_len == 16u && out[5] == 109u);
        emit_len = 0u;
        ui.force = 0;
        check("SysEx 109 ul_wp_sysex emit macro sets ui.force and writes 16 bytes",
              ul_wp_sysex(109u, d3, 2u) && ui.force == 1 && emit_len == 16u && emit_buf[3] == H8T_CUSTOM);
    }

    /* 110: Smart Musical Explorer FX + ENV roundtrip */
    {
        const uint8_t d1[5] = {3u, 2u, UL_SFX_SHIMMER, UL_SENV_SWELL, 110u};
        check("SysEx 110 apply both FX & ENV returns style IDs and clamped params",
              ul_wp_sysex_exec(110u, d1, 5u, out, sizeof(out), &out_len) &&
              out_len == 14u && out[0] == 110u && out[2] == 2u &&
              out[3] == UL_SFX_SHIMMER && out[4] == UL_SENV_SWELL &&
              out[9] >= UL_SMART_ENV_STYLES[UL_SENV_SWELL].lo[0] &&
              out[9] <= UL_SMART_ENV_STYLES[UL_SENV_SWELL].hi[0]);
    }
}

/* ---------------------------------------------------------------------------
 * Suite 6: UI Card / Knob / Graph / Touch Smoke Tests
 * --------------------------------------------------------------------------- */
static void test_ui_helpers_smoke(void)
{
    const char *lb = NULL, *unit = NULL;
    char val[16];
    int32_t ratio = -1;
    printf("[6] Waypoints & HYPER8 Macro UI/touch helpers...\n");
    reset_engine_state();
    song.sel = 0u;
    preset_apply_sim(&trk[0], ENGI_HYPER8, 24u);

    check("UI H8 template visible only on ENGI_HYPER8",
          ul_h8_tmpl_ui_visible(ENGI_HYPER8) == 1 && ul_h8_tmpl_ui_visible(0u) == 0);
    check("UI page ID checks GR_WAYPNTS & GR_H8_TMPL",
          ul_wp_ui_page(GR_WAYPNTS) == 1 && ul_h8_tmpl_ui_page(GR_H8_TMPL) == 1 &&
          ul_wp_ui_page(GR_H8_TMPL) == 0);

    ui_draw_rects = ui_draw_frames = ui_draw_lines = ui_draw_texts = 0u;
    ui_all_len = 0u;
    test_graph_h = 200u;
    ul_wpt_cfg[0].orbit_on = 1u;
    ul_wpt_cfg[0].orbit_rate = 64u;
    ul_wpt_cfg[0].orbit_amt = 50u;
    ul_wp_orbit_tick(0u);
    ul_wp_ui_graph(GR_WAYPNTS, 0u);
    ul_wp_ui_graph_right(GR_WAYPNTS, 0u);
    check("UI Waypoints 480x360 tall renders vector pad + readout",
          ui_draw_rects >= 6u && ui_draw_lines >= 6u && strstr(ui_all_texts, "VECTOR WAYPOINTS") != NULL);

    test_graph_h = 120u;
    ul_wp_ui_graph(GR_WAYPNTS, 0u);
    check("UI Waypoints 240x240 compact renders pad cleanly", ui_draw_texts >= 4u);

    check("UI Waypoints card reads X/Y/ORBIT/CORNR",
          ul_wp_ui_card(GR_WAYPNTS, 0u, &lb, val, &unit, &ratio) >= 0 && strcmp(lb, "VEC X") == 0);
    ul_wp_ui_knob(GR_WAYPNTS, 0u, 4);
    check("UI Waypoints knob updates x", ul_wpt_cfg[0].x != 64u && ul_wpt_cfg[0].active == 1u);

    check("UI Waypoints touch on pad updates x/y",
          ul_wp_touch(GR_WAYPNTS, 0u, 180, 120, 240, 200) == 1 && ul_wpt_cfg[0].x > 90u);
    check("UI Waypoints touch on CAP button triggers capture",
          ul_wp_touch(GR_WAYPNTS, 0u, 200, 165, 240, 200) == 1 &&
          strcmp(ui_last_msg, "CORNER CAPTURED") == 0);

    ui_all_len = 0u;
    ui_draw_rects = 0u;
    test_graph_h = 200u;
    ul_h8_tmpl_set(0u, H8T_POLY_BRASS, NULL);
    ul_h8_tmpl_ui_graph(GR_H8_TMPL, 0u);
    ul_h8_tmpl_ui_graph_right(GR_H8_TMPL, 0u);
    check("UI H8 macro renders header + chips + sliders",
          ui_draw_rects >= 10u && strstr(ui_all_texts, "H8 MACRO") != NULL);
    check("UI H8 macro card reads TMPL",
          ul_h8_tmpl_ui_card(GR_H8_TMPL, 0u, &lb, val, &unit, &ratio) == 1 && strcmp(lb, "TMPL") == 0);
    ul_h8_tmpl_ui_knob(GR_H8_TMPL, 1u, 5);
    check("UI H8 macro knob updates pot 0", ul_h8_tmpl_cfg[0].pot[0] != 0);
    check("UI H8 macro touch selects template chip",
          ul_h8_tmpl_touch(GR_H8_TMPL, 0u, 130, 30, 240, 200) == 1 &&
          ul_h8_tmpl_cfg[0].tmpl == H8T_DX_BELLS);
    (void)cv_oy;
}

int main(void)
{
    test_waypoints_bilinear_and_orbit();
    test_hyper8_calibration_and_presets();
    test_hyper8_macro_templates();
    test_smart_musical_explorer();
    test_sysex_roundtrips();
    test_ui_helpers_smoke();

    printf("\nSUMMARY: %d passed, %d failed\n", g_pass, g_fail);
    return g_fail ? 1 : 0;
}
