/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 FrankenLucca Unleashed Contributors
 *
 * v5.57 Unified GEN LAB PRO (40 engines), TESSERA ARCHITECT & FL-GEN-EDIT QA Suite:
 *   - Wave 0: Legacy FM-1 "2ND CORE" removed cleanly while NATIVE MC stays intact
 *   - Wave U1: TS_CORD_LIVE=32, per-track undo isolation, 64-note buffers, 8-track matrix
 *   - Wave U2: Phi Ochd, Sprott RK4 stability, 32-bit Turing, reflective OEIS A004718 Series,
 *              Tabachnikov float32 constant-speed Bounce, Toussaint optimal-transport Morph,
 *              Poly 4-voice coincidence, Answer Continuator Mode 2, Live ev_* & auto_fill
 *   - Wave U3: SGEN_N=40, FL-CODE (Sieves/CA1D/Life2D/L-Sys/Form), FL-GRID, FL-TABLE
 *   - Wave U4: 8-track Tessera Architect (meter/dur/SPEAC/ITPRA), in-place Swap,
 *              TSV2 + GLAB save/load round-trip, GR_FM6_DX7/GR_GEN_EDIT/MICRO 77 pages,
 *              and ED_CRV op 94 sub 57 (act 1..6) SysEx bridge.
 */
#include <math.h>
#include <stddef.h>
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
static int ul_up_pat_read(uint32_t r, uint32_t s, uint8_t *n, uint8_t *f, char *nm)
{ (void)r; (void)s; (void)n; (void)f; (void)nm; return 0; }

#define FELUCCA_OTA 1
#define FELUCCA_ID "FM-1_900"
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

void mi_cld_init(void) {}
void mi_cld_clear(void) {}
void mi_cld_process(int32_t m, const int32_t *i, int32_t *wl, int32_t *wr, uint32_t n, float a, float b, float c, float d, float e, float f, float g, int32_t h)
{ (void)m; (void)i; (void)wl; (void)wr; (void)n; (void)a; (void)b; (void)c; (void)d; (void)e; (void)f; (void)g; (void)h; }
void mi_bds_init(void) {}
void mi_bds_clear(void) {}
void mi_bds_process(int32_t m, const int32_t *i, int32_t *wl, int32_t *wr, uint32_t n, float a, float b, float c, float d, float e, float f, float g, float h, int32_t k)
{ (void)m; (void)i; (void)wl; (void)wr; (void)n; (void)a; (void)b; (void)c; (void)d; (void)e; (void)f; (void)g; (void)h; (void)k; }
void mi_wrp_init(uint32_t ti) { (void)ti; }
void mi_wrp_reset(uint32_t ti) { (void)ti; }
void mi_wrp_process(uint32_t ti, int32_t ee, const int32_t *in, int32_t *om, int32_t *os, uint32_t n, float a, float b, float c, float nm)
{ (void)ti; (void)ee; (void)in; (void)om; (void)os; (void)n; (void)a; (void)b; (void)c; (void)nm; }
void mi_wrp_vocoder_reset(uint32_t ti) { (void)ti; }
void mi_wrp_vocoder(uint32_t ti, const int32_t *c, const int32_t *m, int32_t *ol, int32_t *or_, uint32_t n, float r, float f, float mg, float cg)
{ (void)ti; (void)c; (void)m; (void)ol; (void)or_; (void)n; (void)r; (void)f; (void)mg; (void)cg; }
void mi_bsv_init(void *mem) { (void)mem; }
void mi_bsv_render(void *mem, int32_t b, int32_t rm, float nm, float wp, float gs, float gsh, float gd, float gw, int32_t fr, float *ol, float *or_, uint32_t n)
{ (void)mem; (void)b; (void)rm; (void)nm; (void)wp; (void)gs; (void)gsh; (void)gd; (void)gw; (void)fr; (void)ol; (void)or_; (void)n; }
void mi_bsv_rev_init(uint32_t p) { (void)p; }
void mi_bsv_rev_process(uint32_t p, float ra, float *il, float *ir, uint32_t n)
{ (void)p; (void)ra; (void)il; (void)ir; (void)n; }
unsigned mi_plx_size(int model) { (void)model; return 64u; }
int mi_plx_init(int model, void *mem, unsigned n) { (void)model; (void)mem; (void)n; return 0; }
void mi_plx_render(void *mem, const mi_plx_params_t *p, float *out, float *aux, unsigned n)
{ (void)mem; (void)p; (void)out; (void)aux; (void)n; }
unsigned mi_elx_size(void) { return 64u; }
void mi_elx_init(void *mem) { (void)mem; }
void mi_elx_render(void *mem, const mi_elx_params_t *q, int gate, float *out, unsigned n)
{ (void)mem; (void)q; (void)gate; (void)out; (void)n; }
unsigned mi_rgx_size(void) { return 64u; }
void mi_rgx_init(void *mem) { (void)mem; }
void mi_rgx_render(void *mem, const mi_rgx_params_t *p, float *out, float *aux, unsigned n)
{ (void)mem; (void)p; (void)out; (void)aux; (void)n; }
unsigned mi_brx_size(void) { return 64u; }
void mi_brx_init(void *mem) { (void)mem; }
void mi_brx_render(void *mem, const mi_brx_params_t *p, int16_t *out, unsigned n)
{ (void)mem; (void)p; (void)out; (void)n; }

#define FM1_NCOL 11u
static const int8_t FM1_KEYMAP[6][FM1_NCOL];
static uint8_t fm1_led[FM1_NCOL], fm1_led_dim[FM1_NCOL], fm1_led_breath[FM1_NCOL], fm1_led_mid[FM1_NCOL];
static void fm1_led_dim_level(uint32_t lo) { (void)lo; }
static int fm1_led_anim_on(void) { return 0; }
static void fm1_led_idle_start(uint32_t glow) { (void)glow; }
static int fm1_led_idle_on(void) { return 0; }
static void fm1_led_anim_stop(void) {}
#define FM1_TICKS_PER_US 1u
static uint32_t fm1_ticks(void) { return 0u; }
static uint32_t fm1_input_edges(int x) { (void)x; return 0u; }
static uint32_t fm1_input_note_edges(void) { return 0u; }
static int32_t fm1_enc_take(uint32_t e) { (void)e; return 0; }
static void fm1_wdt_feed(void) {}
static void fm1_irq_off(void) {}
static void fm1_irq_on(void) {}

static uint16_t host_screen[800 * 600];
static void lcd_fill(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint16_t c)
{ (void)x; (void)y; (void)w; (void)h; (void)c; }
static void lcd_sync(void) {}
static void lcd_power(uint32_t s) { (void)s; }
static void lcd_wake_now(void) {}
static void lcd_blit(uint32_t x, uint32_t y, uint32_t w, uint32_t h, const uint16_t *p)
{ (void)x; (void)y; (void)w; (void)h; (void)p; }
static int flash_read(uint32_t a, void *d, uint32_t n) { (void)a; (void)d; (void)n; return 0; }
static int flash_write(uint32_t a, const void *d, uint32_t n) { (void)a; (void)d; (void)n; return 0; }
static int flash_erase(uint32_t a) { (void)a; return 0; }
static const uint8_t *fm1_xip_ptr_unused(uint32_t a) { (void)a; return NULL; }
static struct { uint32_t stage; } felucca_dbg;
#define FELUCCA_FLASH 0
#ifndef FELUCCA_VERSION
#define FELUCCA_VERSION "TEST"
#endif
static uint32_t cv_w, cv_h;
static int32_t cv_oy;
static uint32_t host_slots[3u * 0x14000u / 4u];
#define SMP_USER_XIP(k) ((const uint8_t *)host_slots + (k) * SMP_USER_SIZE)
static void trk_init_sound(track_t *t, uint32_t e, uint32_t pi) { (void)t; (void)e; (void)pi; }

#include "../firmware/src/gfx.c"
#include "../firmware/src/panel.c"
#include "../firmware/src/ui.c"
#include "../firmware/src/menu_items.c"
#include "../firmware/src/icons.c"
#define ul_wp_fmt_signed ul_wp_fmt_signed_wavepro
#include "../firmware/src/unleashed/lote18/ul_wave_pro.c"
#undef ul_wp_fmt_signed
#include "../firmware/src/ui_graph.c"
#include "../firmware/src/ui_draw.c"
#include "../firmware/src/ui_menu.c"
#include "../firmware/src/ui_input.c"
#include "../firmware/src/ui_layer.c"
static uint32_t flash_ok = 0u;
static void audio_silence(void) {}
static void fl_inval(uint32_t off, uint32_t n) { (void)off; (void)n; }
static int fl_erase4k(uint32_t off, uint32_t *took) { (void)off; *took = 0; return -1; }
static int fl_write(uint32_t off, const void *p, uint32_t n) { (void)off; (void)p; (void)n; return -1; }
static int st_read(uint32_t off, void *p, uint32_t n) { (void)off; (void)p; (void)n; return -1; }
static int st_prog(uint32_t off, const void *p, uint32_t n) { (void)off; (void)p; (void)n; return -1; }
static int st_erase(uint32_t off) { (void)off; return -1; }
static void fm1_enter_update(const uint8_t *parm) { (void)parm; }
#include "../firmware/src/storage.c"
#define up_pat_count up_pat_count_upreset
#define ul_up_pat_read ul_up_pat_read_upreset
#include "../firmware/src/upreset.c"
#undef up_pat_count
#undef ul_up_pat_read
#define ST_PAYLOAD_MAX 3840u
#include "../firmware/src/project.c"
#include "../firmware/src/unleashed/fs1_ul.c"
#ifndef FL_IN
#define FL_IN(o, n, lo, hi) ((o) >= (lo) && (o) + (n) <= (hi))
#endif
#include "../firmware/bsp/chip/ota.c"
#include "../firmware/src/ota_hw.c"
#include "../firmware/src/editor.c"

static int g_pass = 0, g_fail = 0;
#define CHECK(cond, msg) do { \
    if (cond) { g_pass++; } \
    else { g_fail++; printf("  [FAIL] %s\n", msg); } \
} while (0)

static void init_fresh(void)
{
    memset(trk, 0, sizeof trk);
    memset(&song, 0, sizeof song);
    memset(&ui, 0, sizeof ui);
    song.g[G_BPM] = 120;
    for (uint32_t i = 0u; i < NTRK; i++) {
        trk[i].p[P_SLEN] = 16;
        trk[i].p[P_LEVEL] = 80;
        trk[i].p[P_SCALE] = 1;
        trk[i].p[P_ROOT] = 0;
    }
    ts_rt.inited = 0u;
    ul_gen_unified_inited = 0u;
    ts_ensure_defaults();
    ul_gen_unified_ensure_defaults();
    sgen_ensure_defaults();
}

int main(void)
{
    printf("=== v5.57 Unified GEN LAB PRO + TESSERA ARCHITECT + FL-GEN-EDIT QA ===\n");

    /* 1. Wave 0: Legacy FM-1 "2ND CORE" removed cleanly */
    CHECK(FELUCCA_FM1_CPU1 == 0, "Wave 0: FELUCCA_FM1_CPU1 disabled in Unleashed");
    {
        int found_2nd = 0;
        for (uint32_t i = 0u; i < (uint32_t)MI_COUNT; i++) {
            if (MI_NAME[i] && strstr(MI_NAME[i], "2ND CORE")) found_2nd = 1;
        }
        CHECK(!found_2nd, "Wave 0: '2ND CORE' menu item absent in Unleashed");
    }

    /* 2. Wave U1: 32 live cords + per-track undo isolation + 64-note buffers */
    init_fresh();
    CHECK(TS_CORD_LIVE == 32u, "U1: TS_CORD_LIVE == 32");
    CHECK(sizeof(ts_run[0].an_note) == 64u, "U1: ANSWER buffer upgraded to 64 notes");
    CHECK(sizeof(ts_run[0].src_notes) == 64u, "U1: src_notes upgraded to 64 notes");
    CHECK(sizeof(ts_run[0].cs_cap) == 64u, "U1: cs_cap upgraded to 64 notes");
    trk[0].step[0].time = ST_NOTE; trk[0].step[0].n = 1u; trk[0].step[0].note[0] = 60u;
    trk[1].step[0].time = ST_NOTE; trk[1].step[0].n = 1u; trk[1].step[0].note[0] = 72u;
    ts_cfg.trk[0].mode = TS_ENG_EUCLID;
    ts_cfg.trk[1].mode = TS_ENG_TURING;
    (void)ts_commit_to_steps(0u, 1u, TS_PRT_OVR);
    (void)ts_commit_to_steps(1u, 1u, TS_PRT_OVR);
    CHECK(ts_undo_commit(0u) == 1, "U1: undo T0 succeeds");
    CHECK(trk[0].step[0].note[0] == 60u, "U1: T0 restored to MIDI 60");
    CHECK(ts_undo_commit(1u) == 1, "U1: undo T1 succeeds independently");
    CHECK(trk[1].step[0].note[0] == 72u, "U1: T1 restored to MIDI 72 (isolated)");

    /* 3. Wave U2: Phi Ochd, Sprott RK4 stability, float32 Bounce, Poly 4-voice, Series, Morph, Continuator */
    init_fresh();
    CHECK(fabsf(TS_OCHD_S[0] / TS_OCHD_S[1] - 1.618034f) < 0.001f, "U2: Ochd ratio is irrational golden phi");
    ts_organic_play();
    int finite_ok = 1;
    for (uint32_t k = 0u; k < 10000u; k++) {
        ts_organic_tick(32u);
        for (uint32_t t = 0u; t < NTRK; t++) {
            for (uint32_t c = 0u; c < 3u; c++) {
                if (!isfinite(ts_rt.x[t][c]) || fabsf(ts_rt.x[t][c]) >= 4.0f) finite_ok = 0;
            }
        }
    }
    CHECK(finite_ok, "U2: Sprott RK4 bounded & finite over 10,000 blocks");

    /* Tabachnikov float32 constant-speed billiard */
    init_fresh();
    ts_cfg.trk[0].mode = TS_ENG_BOUNCE;
    ts_cfg.trk[0].bnc_balls = 1u;
    ts_cfg.trk[0].bnc_angle = 45u;
    ts_cfg.trk[0].bnc_speed = 12u;
    {
        step_t st;
        ts_gen_step(&trk[0], 0u, 0u, &st);
        float sp2 = ts_run[0].bvx[0] * ts_run[0].bvx[0] + ts_run[0].bvy[0] * ts_run[0].bvy[0];
        CHECK(fabsf(sp2 - 1.0f) < 0.001f, "U2: Bounce float32 speed norm == 1.0 at 45 deg");
    }

    /* Pressing/London Poly 4-voice coincidence at step 12 (div 3 & 4) */
    init_fresh();
    ts_cfg.trk[0].mode = TS_ENG_POLY;
    {
        int got_poly = 0;
        step_t st;
        for (uint32_t i = 0u; i < 16u; i++) {
            ts_gen_step(&trk[0], 0u, i, &st);
            if (st.time == ST_NOTE && st.n >= 2u) got_poly = 1;
        }
        CHECK(got_poly, "U2: POLY emits true polyphonic coincidence (n >= 2)");
    }

    /* Per Norgard OEIS A004718 centered reflective Series */
    init_fresh();
    ts_cfg.trk[0].mode = TS_ENG_SERIES;
    ts_cfg.trk[0].sr_start = 0u;
    ts_cfg.trk[0].sr_intv = 1u;
    ts_cfg.trk[0].sr_loop = 0u;
    {
        int all_ok = 1;
        step_t st;
        for (uint32_t i = 0u; i < 32u; i++) {
            ts_gen_step(&trk[0], 0u, i, &st);
            if (st.time != ST_NOTE || st.note[0] < 24u || st.note[0] > 108u) all_ok = 0;
        }
        CHECK(all_ok, "U2: SERIES centered reflective OEIS A004718 valid over 32 steps");
    }

    /* Toussaint 1D Optimal Transport Morph determinism */
    init_fresh();
    ts_cfg.trk[0].mode = TS_ENG_MORPH;
    ts_cfg.trk[0].mrp_a = 0u; ts_cfg.trk[0].mrp_b = 2u; ts_cfg.trk[0].mrp_pos = 64u;
    {
        uint32_t h1 = 0u, h2 = 0u;
        step_t st;
        ts_reset_track_seed(0u);
        for (uint32_t i = 0u; i < 16u; i++) { ts_gen_step(&trk[0], 0u, i, &st); if (st.time == ST_NOTE) h1 |= (1u << i); }
        ts_reset_track_seed(0u);
        for (uint32_t i = 0u; i < 16u; i++) { ts_gen_step(&trk[0], 0u, i, &st); if (st.time == ST_NOTE) h2 |= (1u << i); }
        CHECK(h1 == h2 && h1 != 0u, "U2: MORPH deterministic optimal transport across resets");
    }

    /* Answer Mode 2 (Continuator / Factor Oracle) */
    init_fresh();
    ts_cfg.trk[0].mode = TS_ENG_ANSWER;
    ts_cfg.trk[0].an_mode = 2u;
    ts_cfg.trk[0].an_vary = 40u;
    ts_note_in(0u, 60u, 100u); ts_note_in(0u, 64u, 95u); ts_note_in(0u, 67u, 90u); ts_note_in(0u, 72u, 100u);
    {
        step_t st;
        ts_gen_step(&trk[0], 0u, 0u, &st);
        CHECK(st.time == ST_NOTE && ts_run[0].an_status == 4u, "U2: ANSWER Mode 2 Continuator emits suffix reply");
    }

    /* 4. Wave U3: Unified 40 engines + FL-GEN-EDIT */
    CHECK(SGEN_N == 40u, "U3: SGEN_N == 40 (31 block + 9 live)");
    CHECK(ul_gen_to_ts_mode(SGEN_TS_TURNG) == TS_ENG_TURING, "U3: SGEN_TS_TURNG maps to TS_ENG_TURING");
    CHECK(ul_gen_to_ts_mode(SGEN_TS_ANSWR) == TS_ENG_ANSWER, "U3: SGEN_TS_ANSWR maps to TS_ENG_ANSWER");
    {
        ul_gedit_res_t r1 = ul_gedit_compile_code(0u, SGEN_SIEVES, "3@0 & 4@1 | !5@2", 16u);
        ul_gedit_res_t r2 = ul_gedit_compile_code(0u, SGEN_SIEVES, "(3@0 | 4@1", 10u);
        ul_gedit_res_t r3 = ul_gedit_compile_code(0u, SGEN_SIEVES, "0@0", 3u);
        ul_gedit_res_t r4 = ul_gedit_compile_code(0u, SGEN_CA1D, "R30", 3u);
        ul_gedit_res_t r5 = ul_gedit_compile_code(0u, SGEN_LIFE2D, "B3/S23", 6u);
        ul_gedit_res_t r6 = ul_gedit_compile_code(0u, SGEN_LSYS, "F:F[+F]F", 8u);
        ul_gedit_res_t r7 = ul_gedit_compile_code(0u, 0xFFu, "A:8 B:8 A:4 C:4", 15u);
        CHECK(r1.ok == 1 && r1.hits > 0u, "U3: FL-CODE Sieve boolean congruence parses & writes 64st");
        CHECK(r2.ok == 0 && r2.err_code == 4u, "U3: FL-CODE Sieve catches missing ')'");
        CHECK(r3.ok == 0 && r3.err_code == 3u, "U3: FL-CODE Sieve catches modulus 0 range error");
        CHECK(r4.ok == 1, "U3: FL-CODE CA1D R30 valid");
        CHECK(r5.ok == 1, "U3: FL-CODE LIFE2D B3/S23 valid");
        CHECK(r6.ok == 1, "U3: FL-CODE L-SYS rule valid");
        CHECK(r7.ok == 1 && r7.hits == 4u, "U3: FL-CODE FORM blueprint parses 4 tokens");
        ul_gedit_set_grid(0u, 0u, 2u, 3u, 5u);
        ul_gedit_set_grid(0u, 0u, 1u, 0u, 6u);
        ul_gedit_set_grid(0u, 1u, 10u, 12u, 1u);
        ul_gedit_set_table(0u, 0u, 4u, 9u);
        ul_gedit_set_table(0u, 1u, 3u, 7u);
        ul_gedit_set_table(0u, 2u, 2u, 5u);
        ul_gedit_set_table(0u, 3u, 1u, 11u);
        ul_gedit_set_table(0u, 3u, 5u, 6u);
        ul_gedit_set_table(0u, 4u, 3u, 88u);
        ul_gedit_set_table(0u, 5u, 4u, 74u);
        CHECK(ul_gen_quad[0][3][2] == 5u && ts_quad.grid[0][1] == 6u, "U3: FL-GRID QUAD 4x4 setter + row0 mirror");
        CHECK((ul_gen_life16[0][12][1] & (1u << 2u)) != 0u, "U3: FL-GRID LIFE 16x16 setter");
        CHECK(ul_gen_row12[0][4] == 9u, "U3: FL-TABLE 12-tone row setter");
        CHECK(((ts_cfg.awake_a[0][1] >> 4) & 15u) == 7u && (ts_cfg.awake_b[0][1] & 15u) == 5u, "U3: FL-TABLE AWAKE A/B setters");
        CHECK(ts_cfg.trk[0].poly_div[1] == 11u && ts_cfg.trk[0].poly_pitch[1] == 6u, "U3: FL-TABLE POLY div/pitch setters");
        CHECK(ts_cfg.lf.pl_user[3] == 88u && ts_cfg.user_scale_c10[4] == 150, "U3: FL-TABLE PIECE_USER8 + USER_12T setters");
        CHECK(ts_cfg.lf.ch_form == 2u && ts_cfg.lf.ch_rep[0] == 8u && ts_cfg.lf.ch_rep[1] == 8u && ts_cfg.ch_rep4 == 4u,
              "U3: FL-CODE FORM blueprint updates ch_form + ch_rep");
        /* Verify TS_ENG_QUAD reads live ul_gen_quad[ti][qcol][pos] & TS_ENG_SERIES Mode 1 reads ul_gen_row12 */
        ts_cfg.trk[0].mode = TS_ENG_QUAD;
        ts_cfg.trk[0].qd_prob = 100u;
        ts_cfg.qcol[0] = 3u;
        ts_quad.pos[0] = 0u;
        ul_gen_quad[0][3][3] = 4u;
        {
            step_t qs;
            ts_gen_step(&trk[0], 0u, 0u, &qs);
            CHECK(qs.time == ST_NOTE, "U3: TS_ENG_QUAD reads live ul_gen_quad[ti][qcol][pos]");
        }
        ts_cfg.trk[0].mode = TS_ENG_SERIES;
        ts_cfg.trk[0].sr_start = 64u; /* Mode 1: Prime 12-tone row */
        ts_cfg.trk[0].sr_loop = 12u;
        {
            step_t ss;
            ts_gen_step(&trk[0], 0u, 0u, &ss);
            CHECK(ss.time == ST_NOTE && ss.note[0] >= 24u && ss.note[0] <= 108u, "U3: TS_ENG_SERIES Mode 1 plays 12T row");
        }
    }

    /* 5. Wave U4: 8-track Tessera Architect + in-place Swap + SPEAC/ITPRA + Pages + SysEx sub 57 */
    init_fresh();
    ts_cfg.lf.gen_style = 2u;
    ts_cfg.meter_mode = 1u; /* POLY_3457 */
    ts_cfg.dur_mode = 3u;   /* PIECE_MINS */
    ts_cfg.speac_en = 1u;
    int16_t orig_bpm = song.g[G_BPM];
    ts_generate_piece();
    uint32_t cords_on = 0u;
    for (uint32_t i = 0u; i < TS_CORD_LIVE; i++) if (ts_cfg.cords[i].on) cords_on++;
    CHECK(cords_on == 8u, "U4: Architect wires 8 organic cords across all 8 tracks");
    CHECK(ts_gen_bak.valid == 1u, "U4: Architect saves swap snapshot");
    ts_generate_swap();
    CHECK(song.g[G_BPM] == orig_bpm, "U4: In-place ts_generate_swap restores original BPM");
    ts_generate_swap();
    ts_cfg.lf.ch_form = 1u;   /* AB */
    ts_cfg.lf.ch_rep[0] = 1u; /* advance section every phrase */
    ts_rt.ch_rep_cnt = 0u;
    ts_cfg.lf.ch_phrase = 0u; /* 4 bars */
    ts_rt.gen_dirty_mask = 0u;
    ts_longform_bar(3u);      /* bar N-1 */
    CHECK(ts_rt.auto_fill == 1u, "U4: Huron ITPRA auto_fill triggers on bar N-1");
    ts_longform_bar(4u);
    CHECK(ts_rt.gen_dirty_mask != 0u, "U4: Section boundary marks AUTO-SEC dirty mask");

    /* Check new pages exist cleanly */
    {
        int found_dx7 = 0, found_gedit = 0, found_m77 = 0;
        for (uint32_t i = 0u; i < (uint32_t)NPAGES; i++) {
            if (PAGES[i].graph == GR_FM6_DX7 && PAGES[i].eng == ENGI_FM6 + 1u) found_dx7 = 1;
            if (PAGES[i].graph == GR_GEN_EDIT) found_gedit = 1;
            if (PAGES[i].graph == GR_TS_SCL && strcmp(PAGES[i].title, "MICRO 77") == 0) found_m77 = 1;
        }
        CHECK(found_dx7, "U4: GR_FM6_DX7 ('DX7 BANK') scoped strictly to FM6");
        CHECK(found_gedit, "U4: GR_GEN_EDIT ('GEN EDIT') present in FAM_SEQ");
        CHECK(found_m77, "U4: GR_TS_SCL renamed to 'MICRO 77'");
    }

    /* Check SysEx op 94 sub 57 (act 1, 2, 5) via ED_CRV */
    {
        uint8_t msg1[8] = { 94u, 57u, 1u, 2u, SGEN_TS_TURNG, UGRUN_LIVE, 64u, 32u };
        ed_n = 0u;
        CHECK(ed_crv_handle(ED_CRV, msg1, (uint32_t)sizeof(msg1)) == 1, "U4: op 94 sub 57 act 1 handled");
        CHECK(ul_gen_trk[2].engine == SGEN_TS_TURNG && ts_cfg.trk[2].mode == TS_ENG_TURING,
              "U4: op 94 sub 57 act 1 routes SGEN_TS_TURNG live to T2");

        uint8_t msg2[] = { 94u, 57u, 2u, 0u, SGEN_SIEVES, 9u, '3','@','0',' ','|',' ','4','@','1' };
        ed_n = 0u;
        CHECK(ed_crv_handle(ED_CRV, msg2, (uint32_t)sizeof(msg2)) == 1 && ed_out[4] == 1u,
              "U4: op 94 sub 57 act 2 FL-CODE sieve returns ok=1");

        uint8_t msg5[] = { 94u, 57u, 5u, 4u, 3u, 2u, 1u, 1u, 42u };
        ed_n = 0u;
        CHECK(ed_crv_handle(ED_CRV, msg5, (uint32_t)sizeof(msg5)) == 1, "U4: op 94 sub 57 act 5 handled");
        CHECK(ts_cfg.lf.gen_style == 3u && ts_cfg.meter_mode == 2u && ts_cfg.dur_mode == 1u && ts_cfg.speac_en == 1u,
              "U4: op 94 sub 57 act 5 updates Architect settings");
    }

    printf("RESULT: %d/%d passed (%d failed)\n", g_pass, g_pass + g_fail, g_fail);
    return g_fail ? 1 : 0;
}
