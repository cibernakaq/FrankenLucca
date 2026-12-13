/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * T1-C Verification Suite: NOTE LOCK v2 (Iridium-style up to 16 variations/track)
 *   1. All 16 variations per track across NTRK tracks
 *   2. e_mask / env / dual_sub_eng swap in pre_render & bit-identical restore in post_render
 *   3. ul_nlock_has_e_ovr(ti) reporting 1 when active and 0 when cleared
 *   4. route_trk note delegation & zero eng_mem collision across sibling tracks
 *   5. ul_nlock_v2_sysex sub 0..5 7-bit round-trip & range binding
 *   6. 480x360 GR_NLOCK UI render (slot list + VAR 1..16 selector + E1..E4 / CUT / TUNE / ROUTE TRK)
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
static int ul_up_pat_read(uint32_t rank, uint32_t step, uint8_t *note, uint8_t *flags, char *name12)
{
    (void)rank; (void)step; (void)note; (void)flags; (void)name12;
    return 0;
}

#define FELUCCA_OTA 1
#define FELUCCA_FLASH 0
#define FELUCCA_ID "FM-1_NLOCK_V2_TEST"
#define FL_IN(o, n, lo, hi) ((o) >= (lo) && (o) <= (hi) && (n) <= (hi) - (o))
#ifndef FELUCCA_VERSION
#define FELUCCA_VERSION "v3.00-NLOCKV2"
#endif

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

/* Minimal Mutable Instruments DSP stubs */
void mi_cld_init(void) {}
void mi_cld_clear(void) {}
void mi_cld_process(int32_t m, const int32_t *i, int32_t *wl, int32_t *wr, uint32_t n, float a, float b, float c, float d, float e, float f, float g, int32_t h)
{ (void)m; (void)i; (void)wl; (void)wr; (void)n; (void)a; (void)b; (void)c; (void)d; (void)e; (void)f; (void)g; (void)h; }
void mi_bds_init(void) {}
void mi_bds_clear(void) {}
void mi_bds_process(int32_t m, const int32_t *i, int32_t *wl, int32_t *wr, uint32_t n, float a, float b, float c, float d, float e, float f, float g, float h, int32_t k)
{ (void)m; (void)i; (void)wl; (void)wr; (void)n; (void)a; (void)b; (void)c; (void)d; (void)e; (void)f; (void)g; (void)h; (void)k; }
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

/* Minimal HAL & Display Stubs to include ui_graph.c and render GR_NLOCK */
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
static uint16_t host_screen[480 * 360];
static void lcd_fill(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint16_t c)
{
    uint32_t i, j;
    for (j = 0u; j < h && y + j < 360u; j++)
        for (i = 0u; i < w && x + i < 480u; i++)
            host_screen[(y + j) * 480u + x + i] = c;
}
static void lcd_sync(void) {}
static void lcd_power(uint32_t s) { (void)s; }
static void lcd_wake_now(void) {}
static void lcd_blit(uint32_t x, uint32_t y, uint32_t w, uint32_t h, const uint16_t *p)
{
    uint32_t i, j;
    for (j = 0u; j < h && y + j < 360u; j++)
        for (i = 0u; i < w && x + i < 480u; i++)
            host_screen[(y + j) * 480u + x + i] = p[j * w + i];
}
static struct { uint32_t stage; } felucca_dbg;
#define LCD_W 240u
#define LCD_H 320u
static uint32_t host_slots[3u * 0x14000u / 4u];
#define SMP_USER_XIP(k) ((const uint8_t *)host_slots + (k) * SMP_USER_SIZE)
static void trk_init_sound(track_t *t, uint32_t e, uint32_t pi);

typedef struct { int32_t x0, y0, x1, y1; char s[32]; } lint_box_t;
static lint_box_t lint_boxes[512];
static uint32_t lint_nbox = 0u, lint_ink = 0u, lint_oob = 0u, lint_ovl = 0u;
static int lint_active = 0;
static uint32_t cv_w, cv_h;
static int32_t cv_oy;
static void lint_hk_ink(uint16_t ink, uint16_t bg)
{
    if (lint_active && ink == bg) {
        lint_ink++;
        printf("  [LINT INK] ink=%04x == bg=%04x\n", ink, bg);
    }
}
static void lint_hk_text(int32_t x0, int32_t y0, int32_t x1, int32_t y1, const char *s, uint32_t flags)
{
    (void)flags;
    if (!lint_active || y1 <= 0 || y0 >= (int32_t)cv_h) return;
    if (x0 < 0 || y0 < 0 || x1 > 240 || y1 > 240) {
        lint_oob++;
        printf("  [LINT OOB] '%s' (%d,%d..%d,%d)\n", s ? s : "", x0, y0, x1, y1);
    }
    for (uint32_t i = 0u; i < lint_nbox; i++) {
        const lint_box_t *b = &lint_boxes[i];
        if (x0 < b->x1 && x1 > b->x0 && y0 < b->y1 && y1 > b->y0) {
            lint_ovl++;
            printf("  [LINT OVL] '%s' (%d,%d..%d,%d) overlaps '%s' (%d,%d..%d,%d)\n",
                   s ? s : "", x0, y0, x1, y1, b->s, b->x0, b->y0, b->x1, b->y1);
        }
    }
    if (lint_nbox < 512u) {
        lint_boxes[lint_nbox].x0 = x0; lint_boxes[lint_nbox].y0 = y0;
        lint_boxes[lint_nbox].x1 = x1; lint_boxes[lint_nbox].y1 = y1;
        snprintf(lint_boxes[lint_nbox].s, 32, "%s", s ? s : "");
        lint_nbox++;
    }
}
static void lint_hk_blit(uint32_t x, uint32_t y) { (void)x; (void)y; lint_nbox = 0u; }
#define GFX_HOOK_INK(ink, bg) lint_hk_ink(ink, bg)
#define GFX_HOOK_TEXT(x0, y0, x1, y1, s, flags) lint_hk_text(x0, y0, x1, y1, s, flags)
#define GFX_HOOK_BLIT(x, y, r0) lint_hk_blit(x, y)
#define GFX_HOOK_BEGIN() (lint_nbox = 0u)
#define GFX_HOOK_PIXELS(n) ((void)(n))

#include "../firmware/src/gfx.c"
#include "../firmware/src/panel.c"
#include "../firmware/src/ui.c"
#include "../firmware/src/menu_items.c"
#include "../firmware/src/icons.c"
#define ul_wp_fmt_signed ul_wp_fmt_signed_wavepro
#include "../firmware/src/ui_graph.c"
#undef ul_wp_fmt_signed

static int g_pass = 0, g_fail = 0;
static void check(const char *name, int ok)
{
    if (ok) {
        g_pass++;
    } else {
        g_fail++;
        printf("  [FAIL] %s\n", name);
    }
}

static void reset_env(void)
{
    uint32_t i, k;
    memset(&song, 0, sizeof song);
    memset(trk, 0, sizeof trk);
    memset(ul_nlock, 0, sizeof ul_nlock);
    memset(ul_nlock_lut, 0, sizeof ul_nlock_lut);
    memset(ul_nlock_has, 0, sizeof ul_nlock_has);
    memset(ul_nlock_vars, 0, sizeof ul_nlock_vars);
    memset(ul_nlock_e_ovr_flag, 0, sizeof ul_nlock_e_ovr_flag);
    memset(ul_dual_cfg, 0, sizeof ul_dual_cfg);
    ul_nlock_v2_inited = 0u;
    ul_modpro_inited = 0u;

    for (i = 0u; i < G_COUNT; i++)
        song.g[i] = GP[i].def;
    song.g[G_BPM] = 120;
    song.master_q12 = MASTER_FULL;
    for (k = 0u; k < NTRK; k++) {
        track_t *t = &trk[k];
        for (i = 0u; i < P_E0; i++)
            t->p[i] = TP[i].def;
        t->p[P_LEVEL] = 100;
        t->engine = t->eng_req = (uint8_t)(k == 1u ? ENGI_DIGITAL : 0u);
        {
            const engine_t *e = ENGINES[t->engine];
            for (i = 0u; i < 8u; i++)
                t->p[P_E0 + i] = e->edit[i].def;
        }
        eng_mem_claim(t);
    }
    ul_modpro_ensure_defaults();
    ul_nlock_v2_ensure_defaults();
}

static void test_16_variations_per_track(void)
{
    uint32_t ti, vi, k;
    printf("[1] Testing all 16 variations per track across NTRK tracks...\n");
    reset_env();

    for (ti = 0u; ti < NTRK; ti++) {
        for (vi = 0u; vi < UL_NLOCK_VAR_MAX; vi++) {
            ul_nlock_var_t v;
            memset(&v, 0, sizeof v);
            v.active = 1u;
            v.e_mask = (uint8_t)(1u << (vi & 7u));
            for (k = 0u; k < 8u; k++)
                v.e[k] = (int16_t)((int32_t)(ti * 20u + vi * 5u + k) - 40);
            v.env[0] = (int16_t)(vi * 7u);
            v.env[1] = -1;
            v.env[2] = (int16_t)(120u - vi * 4u);
            v.env[3] = -1;
            v.cut_off = (int8_t)((int32_t)vi * 3 - 20);
            v.res_off = (int8_t)((int32_t)vi - 8);
            v.pan_off = (int8_t)((int32_t)vi * 4 - 30);
            v.tune_st = (int8_t)((int32_t)vi - 8);
            v.vel_scale = (uint8_t)(50u + vi * 8u);
            v.fx_send_off = (int8_t)((int32_t)vi * 2 - 15);
            v.dual_sub_eng = (vi < DU_ENG_N) ? (uint8_t)vi : 0xFFu;
            v.route_trk = (vi % 5u < NTRK) ? (uint8_t)(vi % 5u) : 0xFFu;
            snprintf(v.label, sizeof v.label, "T%uV%02u", (unsigned)ti, (unsigned)(vi + 1u));
            check("var_set returns slot index", ul_nlock_var_set(ti, vi, &v) == (int32_t)vi);
        }
    }

    for (ti = 0u; ti < NTRK; ti++) {
        for (vi = 0u; vi < UL_NLOCK_VAR_MAX; vi++) {
            const ul_nlock_var_t *got = &ul_nlock_vars[ti][vi];
            char expected_lbl[8];
            snprintf(expected_lbl, sizeof expected_lbl, "T%uV%02u", (unsigned)ti, (unsigned)(vi + 1u));
            check("variation active", got->active == 1u);
            check("variation e_mask preserved", got->e_mask == (uint8_t)(1u << (vi & 7u)));
            check("variation env[1] kept -1", got->env[1] == -1);
            check("variation env[0] preserved", got->env[0] == (int16_t)(vi * 7u));
            check("variation vel_scale preserved", got->vel_scale == (uint8_t)(50u + vi * 8u));
            check("variation label preserved", strcmp(got->label, expected_lbl) == 0);
        }
    }
}

static void test_pre_post_render_and_has_e_ovr(void)
{
    track_t *t = &trk[0];
    voice_t v;
    vmod_t m;
    ul_nlock_var_t vr;
    ul_nlock_saved_t bak;
    int16_t orig_e[8], orig_env[4];
    uint8_t orig_dual;
    int8_t vpan;
    uint32_t k;
    int eq_all;

    printf("[2] Testing e_mask swap, bit-identical restore, and ul_nlock_has_e_ovr...\n");
    reset_env();

#ifdef UL_NLOCK_V2_DEFINED
    check("UL_NLOCK_V2_DEFINED == 1", UL_NLOCK_V2_DEFINED == 1);
#else
    check("UL_NLOCK_V2_DEFINED defined", 0);
#endif
    check("ul_nlock_has_e_ovr initially 0", ul_nlock_has_e_ovr(0u) == 0u);

    for (k = 0u; k < 8u; k++) {
        t->p[P_E0 + k] = (int16_t)(10 + (int32_t)k * 11);
        orig_e[k] = t->p[P_E0 + k];
    }
    t->p[P_ATK] = 15; t->p[P_DEC] = 44; t->p[P_SUS] = 95; t->p[P_REL] = 33;
    for (k = 0u; k < 4u; k++)
        orig_env[k] = t->p[P_ATK + k];
    ul_dual_cfg[0].eng = DU_VA;
    orig_dual = ul_dual_cfg[0].eng;

    /* First test a variation WITHOUT e_mask / env / dual overrides (only cut/tune) */
    memset(&vr, 0, sizeof vr);
    vr.active = 1u;
    vr.env[0] = vr.env[1] = vr.env[2] = vr.env[3] = -1;
    vr.vel_scale = 100u;
    vr.dual_sub_eng = 0xFFu;
    vr.route_trk = 0xFFu;
    vr.cut_off = 12;
    vr.tune_st = 5;
    ul_nlock_var_set(0u, 0u, &vr);
    ul_nlock_bind_note_var(0u, 60u, 1u);
    check("ul_nlock_has_e_ovr 0 when no e_mask/env/dual", ul_nlock_has_e_ovr(0u) == 0u);

    /* Now configure VAR02 with e_mask=0x55 (E0,E2,E4,E6), env[0]&env[2], dual_sub_eng=DU_FM2 */
    memset(&vr, 0, sizeof vr);
    vr.active = 1u;
    vr.e_mask = 0x55u;
    for (k = 0u; k < 8u; k++)
        vr.e[k] = (int16_t)(100 + (int32_t)k);
    vr.env[0] = 3;
    vr.env[1] = -1;
    vr.env[2] = 64;
    vr.env[3] = -1;
    vr.cut_off = 20;
    vr.res_off = -10;
    vr.pan_off = 25;
    vr.tune_st = 7;
    vr.vel_scale = 150u;
    vr.fx_send_off = 14;
    vr.dual_sub_eng = DU_FM2;
    vr.route_trk = 0xFFu;
    strcpy(vr.label, "PLUCK");
    ul_nlock_var_set(0u, 1u, &vr);
    ul_nlock_bind_note_var(0u, 62u, 2u);
    check("ul_nlock_has_e_ovr 1 when e_mask/env/dual active", ul_nlock_has_e_ovr(0u) == 1u);

    memset(&v, 0, sizeof v);
    v.note = 62u;
    v.vel = 100u;
    v.active = 1u;
    memset(&m, 0, sizeof m);
    m.pitch16 = 62 * 16;
    m.inc = pitch_inc(m.pitch16);
    m.cutoff = 0;
    m.shape = 64 << 8;
    m.amp0 = 10000;
    m.amp1 = 20000;
    vpan = 10;

    ul_nlock_v2_apply_voice(t, &v, &m, &vpan, &bak);

    check("e_mask bit0 E0 swapped", t->p[P_E0 + 0] == 100);
    check("e_mask bit1 E1 kept",    t->p[P_E0 + 1] == orig_e[1]);
    check("e_mask bit2 E2 swapped", t->p[P_E0 + 2] == 102);
    check("e_mask bit3 E3 kept",    t->p[P_E0 + 3] == orig_e[3]);
    check("e_mask bit4 E4 swapped", t->p[P_E0 + 4] == 104);
    check("e_mask bit5 E5 kept",    t->p[P_E0 + 5] == orig_e[5]);
    check("e_mask bit6 E6 swapped", t->p[P_E0 + 6] == 106);
    check("e_mask bit7 E7 kept",    t->p[P_E0 + 7] == orig_e[7]);
    check("env[0] ATK swapped",     t->p[P_ATK] == 3);
    check("env[1] DEC kept",        t->p[P_DEC] == orig_env[1]);
    check("env[2] SUS swapped",     t->p[P_SUS] == 64);
    check("env[3] REL kept",        t->p[P_REL] == orig_env[3]);
    check("dual_sub_eng swapped",   ul_dual_cfg[0].eng == DU_FM2);
    check("tune_st applied",        m.pitch16 == 62 * 16 + 7 * 16);
    check("cut_off applied",        m.cutoff == (20 << 8));
    check("res_off applied",        m.shape == ((64 - 10) << 8));
    check("vel_scale applied amp1", m.amp1 == 30000);
    check("vel_scale applied amp0", m.amp0 == 15000);
    check("pan_off applied",        vpan == 35);
    check("fx_send_off cached",     bak.fx_send_off == 14);

    ul_nlock_v2_restore_voice(t, &bak);
    eq_all = 1;
    for (k = 0u; k < 8u; k++)
        if (t->p[P_E0 + k] != orig_e[k]) eq_all = 0;
    for (k = 0u; k < 4u; k++)
        if (t->p[P_ATK + k] != orig_env[k]) eq_all = 0;
    check("post_render bit-identical restore E0..E7 & ADSR", eq_all);
    check("post_render bit-identical restore dual_sub_eng", ul_dual_cfg[0].eng == orig_dual);

    /* Unbound note must leave track & bak untouched */
    v.note = 64u;
    ul_nlock_v2_pre_render(t, &v, &m, &bak);
    check("unbound note bak.applied == 0", bak.applied == 0u);
    ul_nlock_v2_post_render(t, &bak);
    check("unbound note post_render keeps orig E0", t->p[P_E0] == orig_e[0]);

    /* Clear note 62 -> ul_nlock_has_e_ovr returns 0 */
    ul_nlock_clear_note(0u, 62u);
    check("ul_nlock_has_e_ovr 0 after clear_note", ul_nlock_has_e_ovr(0u) == 0u);

    /* Re-bind then clear via var_clear -> ul_nlock_has_e_ovr returns 0 */
    ul_nlock_bind_note_var(0u, 62u, 2u);
    check("ul_nlock_has_e_ovr 1 after rebind", ul_nlock_has_e_ovr(0u) == 1u);
    ul_nlock_var_clear(0u, 1u);
    check("ul_nlock_has_e_ovr 0 after var_clear", ul_nlock_has_e_ovr(0u) == 0u);
}

static void test_route_track_delegation(void)
{
    ul_nlock_var_t vr;
    int32_t out_a[CTL], out_b[CTL];
    uint32_t i;
    int32_t sum_abs = 0;

    printf("[3] Testing route_trk multi-engine key delegation...\n");
    reset_env();

    check("unbound note route returns 0xFF", ul_nlock_route_track_for_note(0u, 36u) == 0xFFu);

    memset(&vr, 0, sizeof vr);
    vr.active = 1u;
    vr.env[0] = vr.env[1] = vr.env[2] = vr.env[3] = -1;
    vr.vel_scale = 100u;
    vr.dual_sub_eng = 0xFFu;
    vr.route_trk = 1u;
    ul_nlock_var_set(0u, 0u, &vr);
    ul_nlock_bind_note_var(0u, 36u, 1u);

    vr.route_trk = 2u;
    ul_nlock_var_set(0u, 1u, &vr);
    ul_nlock_bind_note_var(0u, 38u, 2u);

    vr.route_trk = 3u;
    ul_nlock_var_set(0u, 2u, &vr);
    ul_nlock_bind_note_var(0u, 42u, 3u);

    vr.route_trk = 0xFFu;
    ul_nlock_var_set(0u, 3u, &vr);
    ul_nlock_bind_note_var(0u, 48u, 4u);

    check("note 36 routes to track 1", ul_nlock_route_track_for_note(0u, 36u) == 1u);
    check("note 38 routes to track 2", ul_nlock_route_track_for_note(0u, 38u) == 2u);
    check("note 42 routes to track 3", ul_nlock_route_track_for_note(0u, 42u) == 3u);
    check("note 48 stays on current track (0xFF)", ul_nlock_route_track_for_note(0u, 48u) == 0xFFu);

    /* Simulate multi-engine trigger delegation across Track 0 (ANALOG) -> Track 1 (DIGITAL) */
    {
        uint8_t dst = ul_nlock_route_track_for_note(0u, 36u);
        check("delegated track differs from src", dst == 1u);
        trk_note_on_direct(&trk[0], 48u, 110u);
        trk_note_on_direct(&trk[dst], 36u, 110u);
        for (i = 0u; i < 8u; i++) {
            track_render(&trk[0], out_a, CTL);
            track_render(&trk[dst], out_b, CTL);
        }
        for (i = 0u; i < CTL; i++)
            sum_abs += abs(out_a[i]) + abs(out_b[i]);
        check("routed multi-engine render produces audio", sum_abs > 0);
        check("track 0 engine still ANALOG (0)", trk[0].engine == 0u);
        check("track 1 engine still ENGI_DIGITAL", trk[1].engine == ENGI_DIGITAL);
    }
}

static void test_sysex_round_trip(void)
{
    uint8_t tx[64], rx[64];
    uint32_t k, len;
    int32_t e_vals[8] = {-120, 0, 64, 127, -500, 1200, 33, -1};

    printf("[4] Testing ul_nlock_v2_sysex sub 0..5 round-trip...\n");
    reset_env();

    /* sub 1: Set variation 5 on track 2 */
    len = 0u;
    tx[len++] = 87u; /* op */
    tx[len++] = 1u;  /* sub 1: set var */
    tx[len++] = 2u;  /* ti = 2 */
    tx[len++] = 5u;  /* vi = 5 (VAR06) */
    tx[len++] = 1u;  /* active */
    tx[len++] = 0xAAu & 0x7Fu; /* e_mask bits 0..6 (0b0101010 = 0x2A) */
    tx[len++] = (0xAAu >> 7) & 1u; /* bit 7 */
    for (k = 0u; k < 8u; k++) {
        uint16_t u = (uint16_t)(e_vals[k] + 8192);
        tx[len++] = (uint8_t)(u & 0x7Fu);
        tx[len++] = (uint8_t)((u >> 7) & 0x7Fu);
    }
    tx[len++] = 0x05u; /* env_mask: ATK (bit0) + SUS (bit2) */
    tx[len++] = 18u;   /* ATK = 18 */
    tx[len++] = 0u;
    tx[len++] = 88u;   /* SUS = 88 */
    tx[len++] = 0u;
    tx[len++] = (uint8_t)(-25 + 64); /* cut_off */
    tx[len++] = (uint8_t)(17 + 64);  /* res_off */
    tx[len++] = (uint8_t)(-30 + 64); /* pan_off */
    tx[len++] = (uint8_t)(12 + 24);  /* tune_st */
    tx[len++] = 175u & 0x7Fu;        /* vel_scale = 175 */
    tx[len++] = (175u >> 7) & 1u;
    tx[len++] = (uint8_t)(22 + 64);  /* fx_send_off */
    tx[len++] = DU_PLUCK;            /* dual_sub_eng */
    tx[len++] = 3u;                  /* route_trk = 3 */
    tx[len++] = 'S'; tx[len++] = 'Y'; tx[len++] = 'X'; tx[len++] = '0';
    tx[len++] = '6'; tx[len++] = 0u;  tx[len++] = 0u;  tx[len++] = 0u;

    check("sysex sub 1 returns 1", ul_nlock_v2_sysex(tx, len) == 1);
    check("sysex sub 1 reply ok", ul_modpro_syx_len >= 7u && ul_modpro_syx_rep[4] == 0u && ul_modpro_syx_rep[5] == 1u);
    for (k = 0u; k < ul_modpro_syx_len; k++)
        check("sysex sub 1 reply 7-bit", ul_modpro_syx_rep[k] < 128u);

    /* sub 0: Get variation 5 on track 2 & compare every payload byte */
    {
        uint8_t get_pkt[4] = {87u, 0u, 2u, 5u};
        int match = 1;
        check("sysex sub 0 returns 1", ul_nlock_v2_sysex(get_pkt, 4u) == 1);
        check("sysex sub 0 len == 45", ul_modpro_syx_len == 45u);
        memcpy(rx, ul_modpro_syx_rep, ul_modpro_syx_len);
        for (k = 0u; k < ul_modpro_syx_len; k++) {
            if (rx[k] >= 128u) match = 0;
        }
        check("sysex sub 0 reply 7-bit", match);
        for (k = 0u; k < 41u; k++) {
            if (rx[4u + k] != tx[4u + k]) {
                printf("    mismatch at offset %u: got %u exp %u\n", (unsigned)k, rx[4u + k], tx[4u + k]);
                match = 0;
            }
        }
        check("sysex sub 0 round-trip exact match", match);
    }

    /* sub 2: Bind note range 60..63 on track 2 to var_id 6 (variation index 5) */
    {
        uint8_t bind_pkt[6] = {87u, 2u, 2u, 60u, 63u, 6u};
        check("sysex sub 2 range bind returns 1", ul_nlock_v2_sysex(bind_pkt, 6u) == 1);
        check("sysex sub 2 bound 4 notes", ul_nlock_has[2] == 4u);
        check("sysex sub 2 sets ul_nlock_has_e_ovr(2)", ul_nlock_has_e_ovr(2u) == 1u);
        check("range note 62 routed to track 3", ul_nlock_route_track_for_note(2u, 62u) == 3u);
    }

    /* sub 3: Update route_trk / dual_sub_eng on variation 5 */
    {
        uint8_t rt_pkt[6] = {87u, 3u, 2u, 5u, 1u, DU_SAWS};
        check("sysex sub 3 returns 1", ul_nlock_v2_sysex(rt_pkt, 6u) == 1);
        check("sysex sub 3 updated route_trk", ul_nlock_route_track_for_note(2u, 60u) == 1u);
        check("sysex sub 3 updated dual_sub_eng", ul_nlock_vars[2][5].dual_sub_eng == DU_SAWS);
    }

    /* sub 4: Query active mask */
    {
        uint8_t qry_pkt[3] = {87u, 4u, 2u};
        uint32_t act_mask;
        check("sysex sub 4 returns 1", ul_nlock_v2_sysex(qry_pkt, 3u) == 1);
        act_mask = (uint32_t)ul_modpro_syx_rep[3] | ((uint32_t)ul_modpro_syx_rep[4] << 7) | ((uint32_t)ul_modpro_syx_rep[5] << 14);
        check("sysex sub 4 active mask bit 5 set", (act_mask & (1u << 5u)) != 0u);
        check("sysex sub 4 has_e_ovr == 1", ul_modpro_syx_rep[10] == 1u);
        check("sysex sub 4 route_cnt == 4", ul_modpro_syx_rep[11] == 4u);
    }

    /* sub 5: Reset / clear track 2 */
    {
        uint8_t clr_pkt[4] = {87u, 5u, 2u, 0u};
        check("sysex sub 5 returns 1", ul_nlock_v2_sysex(clr_pkt, 4u) == 1);
        check("sysex sub 5 clears rules", ul_nlock_has[2] == 0u);
        check("sysex sub 5 clears has_e_ovr", ul_nlock_has_e_ovr(2u) == 0u);
        check("sysex sub 5 clears route", ul_nlock_route_track_for_note(2u, 60u) == 0xFFu);
    }
}

static void test_ui_graph_480_render(void)
{
    ul_nlock_var_t vr;
    uint32_t non_bg_left = 0u, non_bg_right = 0u, i;
    uint16_t s_bg, s_sf;

    printf("[5] Testing 480x360 GR_NLOCK UI render...\n");
    reset_env();
    settings.palette = UI_DEFAULT_INDEX;
    palette_set(UI_DEFAULT_INDEX);
    s_bg = swap16(T_BG);
    s_sf = swap16(T_SURF);

    memset(&vr, 0, sizeof vr);
    vr.active = 1u;
    vr.e_mask = 0x05u;
    vr.e[0] = 64;
    vr.e[2] = 99;
    vr.env[0] = vr.env[1] = vr.env[2] = vr.env[3] = -1;
    vr.cut_off = 18;
    vr.tune_st = 7;
    vr.vel_scale = 120u;
    vr.dual_sub_eng = DU_FM2;
    vr.route_trk = 1u;
    strcpy(vr.label, "LEAD1");
    ul_nlock_var_set(0u, 0u, &vr);
    ul_nlock_bind_note_var(0u, 60u, 1u);
    ul_nlock_ui_note[0] = 60u;
    ul_nlock_ui_oct[0]  = 48u;

    ul_lay.host_w = 480u;
    ul_lay.host_h = 360u;
    ul_lay_sync();

    lint_ink = lint_oob = lint_ovl = 0u;
    lint_active = 1;
    memset(host_screen, 0, sizeof host_screen);
    cv_begin(240u, ul_lay.graph_h, T_BG);
    cv_rrect(3, 0, 234, (int32_t)ul_lay.graph_h, 5, T_SURF, T_BG);
    cv_bg = T_SURF;
    ul_nlock_v2_ui_graph_left(T_TRK(0));
    cv_blit(0u, ul_lay.graph_y);

    cv_begin(240u, ul_lay.graph_h, T_BG);
    cv_rrect(3, 0, 234, (int32_t)ul_lay.graph_h, 5, T_SURF, T_BG);
    cv_bg = T_SURF;
    ul_nlock_v2_ui_graph_right(T_TRK(0));
    cv_blit(240u, ul_lay.graph_y);
    lint_active = 0;

    check("480x360 GR_NLOCK UI lint ink==0", lint_ink == 0u);
    check("480x360 GR_NLOCK UI lint oob==0", lint_oob == 0u);
    check("480x360 GR_NLOCK UI lint ovl==0", lint_ovl == 0u);

    for (i = 0u; i < 240u; i++) {
        uint32_t y;
        for (y = ul_lay.graph_y; y < ul_lay.graph_y + ul_lay.graph_h; y++) {
            uint16_t lp = host_screen[y * 480u + i];
            uint16_t rp = host_screen[y * 480u + 240u + i];
            if (lp != s_bg && lp != s_sf)
                non_bg_left++;
            if (rp != s_bg && rp != s_sf)
                non_bg_right++;
        }
    }
    check("480x360 GR_NLOCK left panel rendered widgets", non_bg_left > 500u);
    check("480x360 GR_NLOCK right panel rendered widgets", non_bg_right > 500u);
}

int main(void)
{
    printf("=== T1-C NOTE LOCK v2 Verification Suite ===\n");
    test_16_variations_per_track();
    test_pre_post_render_and_has_e_ovr();
    test_route_track_delegation();
    test_sysex_round_trip();
    test_ui_graph_480_render();
    printf("SUMMARY: %d passed, %d failed\n", g_pass, g_fail);
    return g_fail ? 1 : 0;
}
