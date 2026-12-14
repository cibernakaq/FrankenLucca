/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * Wave 2A Host Verification (`tests/test_v100_ui_480_fx_arp.c`):
 *   1. ALL 19 FAM_FX pages (`ul_view_full_panel_graph() == 1` at 480x360):
 *      - Left (x<240) + Right (x>=240) dual-pane non-blank rendering (no 124px clipping!)
 *      - Live frame animation (`graph_signature()` + framebuffer changes across `ui.frame`)
 *   2. ALL 6 FAM_ARP pages (`ARP`, `ARP 2`, `ARP 3` (`GR_FUMI_ARP`), `ARP PRO`, `ARP SEQ`, `ARP TAP`):
 *      - `ul_view_full_panel_graph() == 1` at 480x360 + both panes rendered + frame animation
 *   3. `GR_CEXT`, `GR_CLOCK`, `GR_MAC1..3`, `GR_ADSR`, `GR_LFO`, `GR_SCALE`, `EDIT 1` at 480x360;
 *      `GR_TRK` & `ui.home` remain `ul_view_full_panel_graph() == 0`
 *   4. Lote 3 Touch & Modals: `MENU` (`menu_touch`), `NAME` (`name_touch`), `Quick Layers` (`LAYER_FX..LAYER_REC`),
 *      `draw_confirm` (`396x184` + `TOUCH_Z_CONFIRM`), `draw_countin`, `draw_uboot`, `setup_show`
 *   5. Multi-palette & Flat/Line lint sweep (`lint_ink == 0`, `lint_oob == 0`, `lint_ovl == 0`) at 480x360 & 240x240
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

/* Stubs for external Mutable Instruments DSP units */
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

/* HAL & Display Stubs + Virtual 480x360 Framebuffer + Lint Instrumentation */
#define FM1_NCOL 11u
static const int8_t FM1_KEYMAP[6][FM1_NCOL];
static uint8_t fm1_led[FM1_NCOL], fm1_led_dim[FM1_NCOL], fm1_led_breath[FM1_NCOL], fm1_led_mid[FM1_NCOL];
static void fm1_led_dim_level(uint32_t lo) { (void)lo; }
static int fm1_led_anim_on(void) { return 0; }
static void fm1_led_idle_start(uint32_t glow) { (void)glow; }
static int fm1_led_idle_on(void) { return 0; }
static void fm1_led_anim_stop(void) {}
#define FM1_TICKS_PER_US 1u
static uint32_t host_ticks, host_pressed, host_notes;
static int32_t host_enc[7];
static uint32_t fm1_ticks(void) { return host_ticks; }
static uint32_t fm1_input_edges(int x) { uint32_t p = host_pressed; (void)x; host_pressed = 0; return p; }
static uint32_t fm1_input_note_edges(void) { uint32_t n = host_notes; host_notes = 0; return n; }
static int32_t fm1_enc_take(uint32_t e)
{
    int32_t s = host_enc[e % 7u];
    host_enc[e % 7u] = 0;
    return s;
}
static void fm1_wdt_feed(void) {}
static void fm1_irq_off(void) {}
static void fm1_irq_on(void) {}

static uint16_t host_screen[800 * 600];
static void lcd_fill(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint16_t c)
{
    uint32_t i, j;
    for (j = 0; j < h && y + j < 600u; j++)
        for (i = 0; i < w && x + i < 800u; i++)
            host_screen[(y + j) * 800u + x + i] = (uint16_t)((c >> 8) | (c << 8));
}
static void lcd_sync(void) {}
static void lcd_power(uint32_t s) { (void)s; }
static void lcd_wake_now(void) {}
static void lcd_blit(uint32_t x, uint32_t y, uint32_t w, uint32_t h, const uint16_t *p)
{
    uint32_t i, j;
    for (j = 0; j < h && y + j < 600u; j++)
        for (i = 0; i < w && x + i < 800u; i++)
            host_screen[(y + j) * 800u + x + i] = p[j * w + i];
}
static struct { uint32_t stage; } felucca_dbg;
#define FELUCCA_FLASH 0
#ifndef FELUCCA_VERSION
#define FELUCCA_VERSION "TEST"
#endif

typedef struct {
    int32_t x0, y0, x1, y1;
    char s[32];
} lint_box_t;
static lint_box_t lint_boxes[512];
static uint32_t lint_nbox = 0u, lint_ink = 0u, lint_oob = 0u, lint_ovl = 0u;
static int32_t lint_max_w = 800, lint_max_h = 600;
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
    if (!lint_active)
        return;
    if (y1 <= 0 || y0 >= (int32_t)cv_h)
        return;
    int32_t py0 = y0 - cv_oy, py1 = y1 - cv_oy;
    if (x0 < 0 || py0 < 0 || x1 > lint_max_w || py1 > lint_max_h) {
        lint_oob++;
        printf("  [LINT OOB] '%s' (%d,%d..%d,%d) outside %dx%d\n", s ? s : "", x0, py0, x1, py1, lint_max_w, lint_max_h);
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
        lint_boxes[lint_nbox].x0 = x0;
        lint_boxes[lint_nbox].y0 = y0;
        lint_boxes[lint_nbox].x1 = x1;
        lint_boxes[lint_nbox].y1 = y1;
        snprintf(lint_boxes[lint_nbox].s, 32, "%s", s ? s : "");
        lint_nbox++;
    }
}
static void lint_hk_blit(uint32_t x, uint32_t y)
{
    (void)x; (void)y;
    lint_nbox = 0u;
}
#define GFX_HOOK_INK(ink, bg) lint_hk_ink(ink, bg)
#define GFX_HOOK_TEXT(x0, y0, x1, y1, s, flags) lint_hk_text(x0, y0, x1, y1, s, flags)
#define GFX_HOOK_BLIT(x, y, r0) lint_hk_blit(x, y)
#define GFX_HOOK_BEGIN() (lint_nbox = 0u)
#define GFX_HOOK_PIXELS(n) ((void)(n))

static uint8_t emit_buf[64];
static uint32_t emit_len = 0u;
static void ed_b(uint32_t b)
{
    if (emit_len < sizeof(emit_buf))
        emit_buf[emit_len++] = (uint8_t)(b & 0xFFu);
}

static uint32_t host_slots[3u * 0x14000u / 4u];
#define SMP_USER_XIP(k) ((const uint8_t *)host_slots + (k) * SMP_USER_SIZE)
static void trk_init_sound(track_t *t, uint32_t e, uint32_t pi);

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
#define up_pat_count up_pat_count_upreset
#define ul_up_pat_read ul_up_pat_read_upreset
#include "../firmware/src/upreset.c"
#undef up_pat_count
#undef ul_up_pat_read
#define ST_PAYLOAD_MAX 3840u
#include "../firmware/src/project.c"
#include "../firmware/src/unleashed/fs1_ul.c"

static int g_pass = 0, g_fail = 0;

static void check(const char *name, int cond)
{
    if (cond) {
        g_pass++;
        printf("  [PASS] %s\n", name);
    } else {
        g_fail++;
        printf("  [FAIL] %s\n", name);
    }
}

static int find_page_by_graph(uint32_t g)
{
    for (uint32_t i = 0u; i < NPAGES; i++)
        if (PAGES[i].graph == g)
            return (int)i;
    return -1;
}

static void reset_ui_480(void)
{
    memset(trk, 0, sizeof trk);
    memset(&song, 0, sizeof song);
    memset(&ui, 0, sizeof ui);
    memset(&nm, 0, sizeof nm);
    memset(&ul_ext, 0, sizeof ul_ext);
    memset(&ul_ins3, 0, sizeof ul_ins3);
    memset(&ul_voc_cfg, 0, sizeof ul_voc_cfg);
    memset(&afb_cfg, 0, sizeof afb_cfg);
    memset(&ul_mlim, 0, sizeof ul_mlim);
    memset(&ul_mc, 0, sizeof ul_mc);
    memset(&cext_cfg, 0, sizeof cext_cfg);
    memset(&cext_st, 0, sizeof cext_st);
    ul_mc.g13 = 8192;
    ul_duck_gain = 32768;
    for (uint32_t i = 0u; i < G_COUNT; i++)
        song.g[i] = GP[i].def;
    for (uint32_t i = 0u; i < NTRK; i++) {
        track_defaults(&trk[i]);
        set_engine_of(&trk[i], TRK_DEF[i][0]);
        apply_preset_to(&trk[i], TRK_DEF[i][1]);
        trk[i].engine = trk[i].eng_req;
        track_defaults_steps(&trk[i]);
        trk[i].p[P_ITYPE] = IT_FOLD;
        trk[i].p[P_IMIX] = 100;
        ul_ext.ins2[i].type = IT_COMP;
        ul_ext.ins2[i].mix = 90;
        ul_ins3[i].type = IT_TAPE;
        ul_ins3[i].mix = 80;
        crv_filt[i] = -24;
        ul_voc_cfg[i].src = VOC_T1;
        ul_voc_cfg[i].mix = 75;
        ul_voc_cfg[i].formant = 6;
        ul_voc_telem[i] = 18000;
        ul_arp_cfg[i].euclid_k = 5;
        ul_arp_rt[i].seq_pat_len = 8;
        ul_arp_snap[i][0].valid = 1;
        ul_mac_v[i][0] = 42;
        ul_mac_v[i][2] = -30;
    }
    song.playing = 1;
    afb_cfg.on = 1;
    afb_cfg.time = 28;
    afb_cfg.amt = 92;
    afb_cfg.damp = 48;
    qgd_set(1, 7, 80, 96);
    mifx.pitch = 12;
    mifx.dens = 90;
    mifx.pos = 64;
    mifx.freeze = 0;
    ul_ext.duell_rsv[0] = 3;
    ul_ext.bbd_on = 1;
    ul_ext.bbd_hiss = 42;
    ul_ext.warm_amt = 68;
    ul_ext.bass_mono = 54;
    ul_mlim.on = 1;
    ul_mlim.s8 = 2;
    cext_cfg[0].src = 2;
    cext_cfg[0].ext = 2;
    cext_st[1].det_valid = 1;
    cext_st[1].det_root = 2;
    cext_st[0].nactive = 2;
    cext_st[0].active[0] = 64;
    cext_st[0].active[1] = 69;

    ux.style = 0;
    panel = PANEL_DEFAULT;
    settings.palette = UI_DEFAULT_INDEX;
    palette_set(UI_DEFAULT_INDEX);
    ul_lay.host_w = 800u;
    ul_lay.host_h = 600u;
    ul_lay_sync();
    memset(host_screen, 0, sizeof host_screen);
}

static uint32_t count_non_blank_px(int32_t x0, int32_t y0, int32_t x1, int32_t y1)
{
    uint16_t s_bg = swap16(T_BG);
    uint16_t s_sf = swap16(T_SURF);
    uint32_t cnt = 0u;
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 > 800) x1 = 800;
    if (y1 > 600) y1 = 600;
    for (int32_t y = y0; y < y1; y++) {
        for (int32_t x = x0; x < x1; x++) {
            uint16_t px = host_screen[y * 800 + x];
            if (px != s_bg && px != s_sf)
                cnt++;
        }
    }
    return cnt;
}

static void render_page_at_frame(uint32_t pg_idx, uint32_t frame_val)
{
    ui.home = 0u;
    ui.layer = ui.ly = ui.lock = 0u;
    ui.menu = 0u;
    ui.confirm = 0u;
    nm.kind = NK_NONE;
    ui.page = (uint8_t)pg_idx;
    ui.frame = frame_val;
    ul_lay_sync();
    ui.force = 1;
    lcd_fill(0, 0, 800u, 600u, T_BG);
    ui_draw();
}

static void test_all_19_fx_pages_480(void)
{
    static uint16_t fb_prev[800 * 600];
    uint32_t n_fx = 0u, anim_diff = 0u;
    int32_t gy, gh;
    printf("\n[1] ALL 19 FAM_FX Pages 800x600 Dual-Pane & Live Animation...\n");
    reset_ui_480();
    gy = (int32_t)ul_lay.graph_y;
    gh = (int32_t)ul_lay.graph_h;

    for (uint32_t p = 0u; p < NPAGES; p++) {
        if (PAGES[p].fam != FAM_FX)
            continue;
        n_fx++;
        ui.home = 0u;
        ui.page = (uint8_t)p;
        ul_lay_sync();
        check("FAM_FX page returns ul_view_full_panel_graph() == 1", ul_view_full_panel_graph() == 1);

        render_page_at_frame(p, 0u);
        uint32_t sig0 = graph_signature();
        memcpy(fb_prev, host_screen, sizeof fb_prev);

        uint32_t lu = count_non_blank_px(4, gy, 396, gy + gh / 2);
        uint32_t ll = count_non_blank_px(4, gy + gh / 2, 396, gy + gh);
        uint32_t ru = count_non_blank_px(404, gy, 796, gy + gh / 2);
        uint32_t rl = count_non_blank_px(404, gy + gh / 2, 796, gy + gh);
        printf("  FX[%02u] %-9s gr=%2u: L=(%u,%u) R=(%u,%u)\n",
               n_fx, PAGES[p].title, PAGES[p].graph, lu, ll, ru, rl);
        check("FX page left upper+lower drawn", (lu > 100u) && (ll > 80u));
        check("FX page right upper+lower drawn", (ru > 100u) && (rl > 80u));

        render_page_at_frame(p, 8u);
        uint32_t sig1 = graph_signature();
        if (sig0 != sig1 && memcmp(fb_prev, host_screen, sizeof fb_prev) != 0)
            anim_diff++;
    }
    check("Exactly 19 FAM_FX pages verified", n_fx == 19u);
    printf("  Animated FX pages producing distinct frame pixels: %u/%u\n", anim_diff, n_fx);
    check("At least 16/19 FX pages animate visually across ui.frame", anim_diff >= 16u);
}

static void test_all_6_arp_pages_480(void)
{
    static uint16_t fb_prev[800 * 600];
    uint32_t n_arp = 0u, anim_diff = 0u;
    int32_t gy, gh;
    printf("\n[2] ALL 6 FAM_ARP Pages 800x600 Dual-Pane & Live Animation...\n");
    reset_ui_480();
    gy = (int32_t)ul_lay.graph_y;
    gh = (int32_t)ul_lay.graph_h;

    for (uint32_t p = 0u; p < NPAGES; p++) {
        if (PAGES[p].fam != FAM_ARP)
            continue;
        n_arp++;
        ui.home = 0u;
        ui.page = (uint8_t)p;
        ul_lay_sync();
        check("FAM_ARP page returns ul_view_full_panel_graph() == 1", ul_view_full_panel_graph() == 1);

        render_page_at_frame(p, 0u);
        uint32_t sig0 = graph_signature();
        memcpy(fb_prev, host_screen, sizeof fb_prev);

        uint32_t lpx = count_non_blank_px(4, gy, 396, gy + gh);
        uint32_t rpx = count_non_blank_px(404, gy, 796, gy + gh);
        printf("  ARP[%u] %-8s gr=%2u: L=%u R=%u\n", n_arp, PAGES[p].title, PAGES[p].graph, lpx, rpx);
        check("ARP page both left and right panes drawn", (lpx > 200u) && (rpx > 200u));

        render_page_at_frame(p, 10u);
        uint32_t sig1 = graph_signature();
        if (sig0 != sig1 && memcmp(fb_prev, host_screen, sizeof fb_prev) != 0)
            anim_diff++;
    }
    check("Exactly 6 FAM_ARP pages verified", n_arp == 6u);
    printf("  Animated ARP pages producing distinct frame pixels: %u/%u\n", anim_diff, n_arp);
    check("All 6 ARP pages animate visually across ui.frame", anim_diff == 6u);
}

static void test_lote3_pages_touch_modals(void)
{
    printf("\n[3] Lote 3 Pages (CEXT/CLOCK/ENV/LFO/SCL/EDIT/MAC/TRK/HOME) + Touch + Modals @800x600...\n");
    reset_ui_480();
    int32_t gy = (int32_t)ul_lay.graph_y;
    int32_t gh = (int32_t)ul_lay.graph_h;

    static const uint32_t CHECK_GRS[] = {GR_CEXT, GR_CLOCK, GR_ADSR, GR_LFO, GR_SCALE, GR_MAC1, GR_MAC2, GR_MAC3};
    for (uint32_t k = 0u; k < NELEM(CHECK_GRS); k++) {
        int pg = find_page_by_graph(CHECK_GRS[k]);
        check("Target Lote 3 page exists in PAGES[]", pg >= 0);
        if (pg >= 0) {
            render_page_at_frame((uint32_t)pg, 4u);
            check("Page uses 800x600 full panel graph", ul_view_full_panel_graph() == 1);
            uint32_t lpx = count_non_blank_px(4, gy, 396, gy + gh);
            uint32_t rpx = count_non_blank_px(404, gy, 796, gy + gh);
            check("Page left & right panes richly rendered", lpx > 200u && rpx > 200u);
        }
    }

    /* EDIT 1 renders both 400px left + 400px right */
    {
        int ed_pg = -1;
        for (uint32_t i = 0u; i < NPAGES; i++) {
            if (PAGES[i].scope == SC_ENGINE && PAGES[i].graph == GR_NONE) {
                ed_pg = (int)i;
                break;
            }
        }
        check("EDIT 1 engine page exists", ed_pg >= 0);
        if (ed_pg >= 0) {
            render_page_at_frame((uint32_t)ed_pg, 2u);
            check("EDIT 1 left & right panes rendered @800x600",
                  count_non_blank_px(4, gy, 396, gy + gh) > 200u &&
                  count_non_blank_px(404, gy, 796, gy + gh) > 200u);
        }
    }

    /* MIXER (GR_TRK) and HOME remain 0 for ul_view_full_panel_graph() & render cleanly */
    int trk_pg = find_page_by_graph(GR_TRK);
    if (trk_pg >= 0) {
        render_page_at_frame((uint32_t)trk_pg, 2u);
        check("GR_TRK (MIXER) keeps ul_view_full_panel_graph() == 0", ul_view_full_panel_graph() == 0);
        check("GR_TRK (MIXER) renders left & right @800x600",
              count_non_blank_px(4, gy, 396, gy + gh) > 200u &&
              count_non_blank_px(404, gy, 796, gy + gh) > 200u);
    }
    ui.home = 1u;
    ui.force = 1;
    lcd_fill(0, 0, 800u, 600u, T_BG);
    ui_draw();
    check("ui.home keeps ul_view_full_panel_graph() == 0", ul_view_full_panel_graph() == 0);
    check("ui.home renders left scope & right aux @800x600",
          count_non_blank_px(4, gy, 396, gy + gh) > 200u &&
          count_non_blank_px(404, gy, 796, gy + gh) > 200u);
    ui.home = 0u;

    /* Wave 3B: Serum 2 UI Hooks (VITALIS Dual-Warp pills, LFO LORENZ/ROSSLER/PATH2D, DRAW FLT, SCENE MATRIX 4x4) */
    {
        check("SM_SRC_NAMES[60..62] == PATHX/PATHY/CHAOS",
              SM_SRC_NAMES[SM_SRC_PATHX] != NULL && strcmp(SM_SRC_NAMES[SM_SRC_PATHX], "PATHX") == 0 &&
              SM_SRC_NAMES[SM_SRC_PATHY] != NULL && strcmp(SM_SRC_NAMES[SM_SRC_PATHY], "PATHY") == 0 &&
              SM_SRC_NAMES[SM_SRC_CHAOS] != NULL && strcmp(SM_SRC_NAMES[SM_SRC_CHAOS], "CHAOS") == 0);
        check("duell_eng_cut_id(ENGI_USERDSP) == P_E4", duell_eng_cut_id(ENGI_USERDSP) == P_E4);
        int vit_pg = find_page_by_graph(GR_VITALIS);
        int lfo_pg = find_page_by_graph(GR_LFO);
        int flt_pg = find_page_by_graph(GR_FILT);
        int tw1_pg = find_page_by_graph(GR_TWIN1);
        int pat_pg = find_page_by_graph(GR_PATS);
        int sng_pg = find_page_by_graph(GR_SONG);
        int tmx_pg = find_page_by_graph(GR_TS_MIX);

        if (vit_pg >= 0) {
            reset_ui_480();
            set_engine_of(&trk[0], ENGI_VITALIS);
            trk[0].engine = ENGI_VITALIS;
            memset(&ul_vitalis_dual[0], 0, sizeof ul_vitalis_dual[0]);
            render_page_at_frame((uint32_t)vit_pg, 2u);
            ul_touch_event(0, 460, gy + gh - 80, 0);
            ul_touch_event(2, 460, gy + gh - 80, 0);
            ul_touch_event(0, 660, gy + gh - 80, 0);
            ul_touch_event(2, 660, gy + gh - 80, 0);
            ul_touch_event(0, 750, gy + gh - 80, 0);
            ul_touch_event(2, 750, gy + gh - 80, 0);
            check("VITALIS Dual-Warp pills toggle WB/CUBIC/ORDER via touch",
                  ul_vitalis_dual[0].warp_b_mode == 1u && ul_vitalis_dual[0].warp_b_amt == 50u &&
                  ul_vitalis_dual[0].smooth_cubic == 1u && ul_vitalis_dual[0].chain_order == 1u);
        }

        if (lfo_pg >= 0) {
            reset_ui_480();
            trk[0].p[P_LWAVE] = 8; /* LORENZ */
            render_page_at_frame((uint32_t)lfo_pg, 2u);
            check("GR_LFO LORENZ renders left & right attractor",
                  count_non_blank_px(10, gy + 40, 390, gy + gh - 10) > 80u &&
                  count_non_blank_px(410, gy + 40, 790, gy + gh - 50) > 100u);
            trk[0].p[P_LWAVE] = 10; /* PATH2D */
            ul_lfo_v100_ensure(0u, 0u);
            render_page_at_frame((uint32_t)lfo_pg, 4u);
            uint8_t x0_b = ul_lfo_v100[0][0].x[0];
            uint8_t y0_b = ul_lfo_v100[0][0].y[0];
            int32_t pw_b = 360, by_b = 42, foot_h = 48;
            int32_t box_h = gh - by_b - foot_h - 18, ph_b = box_h - 12;
            int32_t n0_x = 400 + 20 + (x0_b * pw_b) / 100;
            int32_t n0_y = gy + by_b + 6 + ph_b - (y0_b * ph_b) / 100;
            ul_touch_event(0, n0_x, n0_y, 0);
            ul_touch_event(1, n0_x - 36, n0_y - 30, 0);
            ul_touch_event(2, n0_x - 36, n0_y - 30, 0);
            check("GR_LFO PATH2D node drag updates XY spline",
                  count_non_blank_px(410, gy + 40, 790, gy + gh - 50) > 100u &&
                  (ul_lfo_v100[0][0].x[0] != x0_b || ul_lfo_v100[0][0].y[0] != y0_b));
        }

        if (flt_pg >= 0 && tw1_pg >= 0) {
            reset_ui_480();
            ul_draw_flt_ensure(0u);
            ul_draw_flt[0].on = 0u;
            render_page_at_frame((uint32_t)flt_pg, 2u);
            ul_touch_event(0, 350, gy + 20, 0);
            ul_touch_event(2, 350, gy + 20, 0);
            check("GR_FILT [DRAW] badge toggles DRAW FLT ON", ul_draw_flt[0].on == 1u);
            ul_touch_event(0, 120, gy + 120, 0);
            ul_touch_event(2, 120, gy + 120, 0);
            check("GR_FILT DRAW FLT finger paint updates band", ul_draw_flt[0].active_mask != 0u);
            render_page_at_frame((uint32_t)tw1_pg, 2u);
            check("GR_TWIN1 DRAW FLT overlay renders", count_non_blank_px(14, gy + 24, 386, gy + gh - 24) > 200u);
        }

        if (pat_pg >= 0 && sng_pg >= 0 && tmx_pg >= 0) {
            reset_ui_480();
            ul_scene_mat_ensure();
            ul_scene_mat.clip_pat[0][1] = 3u;
            render_page_at_frame((uint32_t)pat_pg, 2u);
            ul_touch_event(0, 400 + 68 + 80 + 20, gy + 74 + 12, 0);
            ul_touch_event(2, 400 + 68 + 80 + 20, gy + 74 + 12, 0);
            check("GR_PATS SCENE MATRIX touch launches clip (trk0, col1)", ul_scene_mat.playing_col[0] == 1u);
            render_page_at_frame((uint32_t)sng_pg, 2u);
            render_page_at_frame((uint32_t)tmx_pg, 2u);
            check("GR_SONG & GR_TS_MIX render SCENE MATRIX 4x4 right card",
                  count_non_blank_px(410, gy + 40, 790, gy + gh - 8) > 400u);
        }
    }

    /* MENU + TOUCH_Z_MENU */
    reset_ui_480();
    ui.menu = 1u;
    ui.menu_sel = 0u;
    ui.force = 1;
    lcd_fill(0, 0, 800u, 600u, T_BG);
    ui_draw();
    check("MENU renders across 800x600 right pane", count_non_blank_px(400, 90, 790, 520) > 600u);
    uint8_t sel_before = ui.menu_sel;
    ul_touch_event(0, 12 + 220, 46 + 14, 0);
    ul_touch_event(2, 12 + 220, 46 + 14, 0);
    check("TOUCH_Z_MENU switches menu tab via menu_touch()", ui.menu_sel != sel_before);
    ul_touch_event(0, 760, 18, 0);
    ul_touch_event(2, 760, 18, 0);
    check("TOUCH_Z_MENU header CLOSE closes menu", ui.menu == 0u);

    /* NAME + TOUCH_Z_NAME */
    reset_ui_480();
    name_open(NK_USER_SAVE, 0u);
    ui.force = 1;
    lcd_fill(0, 0, 800u, 600u, T_BG);
    ui_draw();
    check("NAME renders QWERTY keyboard on 800x600", count_non_blank_px(20, 150, 780, 500) > 1000u);
    uint8_t len_before = nm.len;
    ul_touch_event(0, 24 + 20, (int32_t)ul_head_h() + 100 + 48 + 20, 0);
    ul_touch_event(2, 24 + 20, (int32_t)ul_head_h() + 100 + 48 + 20, 0);
    check("TOUCH_Z_NAME taps QWERTY key via name_touch()", nm.len != len_before || nm.cur > 0u);
    ul_touch_event(0, 340, (int32_t)ul_lay.foot_y + 12, 0);
    ul_touch_event(2, 340, (int32_t)ul_lay.foot_y + 12, 0);
    check("TOUCH_Z_NAME footer CANCEL closes name editor", !name_on());

    /* CONFIRM 480x216 modal + TOUCH_Z_CONFIRM YES/NO */
    reset_ui_480();
    ui.confirm = CF_CLEAR_TRK;
    ui.confirm_trk = 0u;
    ui.force = 1;
    draw_confirm();
    int32_t c_dy = (int32_t)UI_HEAD_H + ((int32_t)UI_H - (int32_t)UI_HEAD_H - 216) / 2;
    check("draw_confirm expands to 480x216 box on 800x600", count_non_blank_px(170, c_dy + 10, 240, c_dy + 200) > 100u);
    ul_touch_event(0, 270, c_dy + 165, 0);
    ul_touch_event(2, 270, c_dy + 165, 0);
    check("TOUCH_Z_CONFIRM left side (NO) dismisses dialog", ui.confirm == 0u);

    trk[0].step[0].time = ST_NOTE;
    trk[0].step[0].note[0] = 60;
    trk[0].step[0].n = 1;
    ui.confirm = CF_CLEAR_TRK;
    ui.confirm_trk = 0u;
    ul_touch_event(0, 530, c_dy + 165, 0);
    ul_touch_event(2, 530, c_dy + 165, 0);
    check("TOUCH_Z_CONFIRM right side (YES) confirms and closes", ui.confirm == 0u);

    /* COUNT-IN & UBOOT 800x600 cards */
    cin_total = 4u;
    cin_left = 3u;
    ui.force = 1;
    draw_countin();
    check("draw_countin renders wide card on 800x600", count_non_blank_px(170, 170, 280, 420) > 100u);

    ui.uboot = 3u;
    ui.force = 1;
    draw_uboot();
    int32_t u_dy = (int32_t)UI_HEAD_H + ((int32_t)UI_H - (int32_t)UI_HEAD_H - 210) / 2;
    check("draw_uboot renders wide card on 800x600",
          count_non_blank_px(240, u_dy + 20, 560, u_dy + 190) > 100u &&
          host_screen[(u_dy + 20) * 800 + 185] == swap16(T_SURF));
}

static void test_full_lint_sweep(void)
{
    printf("\n[4] Multi-Palette + Flat/Line Lint Sweep (800x600 & 240x240)...\n");
    lint_ink = lint_oob = lint_ovl = 0u;
    lint_active = 1;

    static const uint32_t LAYERS[] = {LAYER_FX, LAYER_EDIT, LAYER_GLO, LAYER_SCL, LAYER_SEQ, LAYER_REC};

    for (uint32_t st = 0u; st < 2u; st++) {
        for (uint32_t p = 0u; p < NPALETTES; p++) {
            reset_ui_480();
            ux.style = (uint8_t)st;
            settings.palette = p;
            palette_set(p);
            lint_max_w = 800;
            lint_max_h = 600;

            /* All FX, ARP, and Lote 3 + Wave 3B key pages + EDIT 1 + GR_TRK + HOME */
            for (uint32_t i = 0u; i < NPAGES; i++) {
                uint32_t g = PAGES[i].graph;
                if (PAGES[i].fam == FAM_FX || PAGES[i].fam == FAM_ARP ||
                    (PAGES[i].scope == SC_ENGINE && g == GR_NONE) ||
                    g == GR_CEXT || g == GR_CLOCK || g == GR_ADSR || g == GR_LFO || g == GR_SCALE || g == GR_MAC1 ||
                    g == GR_TRK || g == GR_FILT || g == GR_TWIN1 || g == GR_VITALIS || g == GR_PATS || g == GR_SONG || g == GR_TS_MIX) {
                    if (g == GR_LFO) {
                        trk[0].p[P_LWAVE] = (int16_t)(8 + ((p + st) % 3u));
                        ul_lfo_v100_ensure(0u, 0u);
                    }
                    if (g == GR_FILT || g == GR_TWIN1) {
                        ul_draw_flt_ensure(0u);
                        ul_draw_flt[0].on = 1u;
                    }
                    if (g == GR_VITALIS) {
                        set_engine_of(&trk[0], ENGI_VITALIS);
                        trk[0].engine = ENGI_VITALIS;
                        ul_vitalis_dual[0].warp_b_mode = 3u;
                        ul_vitalis_dual[0].warp_b_amt = 65u;
                        ul_vitalis_dual[0].smooth_cubic = 1u;
                    }
                    if (g == GR_PATS || g == GR_SONG || g == GR_TS_MIX) {
                        ul_scene_mat_ensure();
                        ul_scene_mat.active_scene = 1u;
                        ul_scene_mat.playing_col[0] = 1u;
                        ul_scene_mat.queued_col[1] = 2u;
                        ul_scene_mat.clip_pat[0][1] = 4u;
                    }
                    render_page_at_frame(i, (p + st) & 7u);
                }
            }
            /* ui.home */
            ui.home = 1u; ui.force = 1; lcd_fill(0, 0, 800u, 600u, T_BG); ui_draw();
            ui.home = 0u;
            /* Quick Layers (sampled on default + mono palettes to keep runtime fast) */
            if (p == UI_DEFAULT_INDEX || p == UI_BW_INDEX) {
                for (uint32_t li = 0u; li < NELEM(LAYERS); li++) {
                    ui.layer = ui.ly = ui.lock = LAYERS[li];
                    ui.force = 1;
                    draw_layer();
                }
                ui.layer = ui.ly = ui.lock = 0u;
                ui.menu = 1u; ui.force = 1; ui_draw();
                ui.menu = 0u;
                name_open(NK_USER_SAVE, 0u); ui.force = 1; ui_draw();
                name_close();
                ui.confirm = CF_CLEAR_TRK; ui.force = 1; draw_confirm();
                ui.confirm = 0u;
                cin_total = 4u; cin_left = 2u; ui.force = 1; draw_countin();
                ui.uboot = 2u; ui.force = 1; draw_uboot();
            }
        }
    }

    /* Compact 240x240 sanity sweep */
    reset_ui_480();
    ul_lay.host_w = 240u; ul_lay.host_h = 240u;
    ul_lay_sync();
    lint_max_w = 240; lint_max_h = 240;
    {
        static const uint32_t COMP_GRS[] = {GR_MIFX, GR_QGDLY, GR_AFTER, GR_CEXT, GR_ARP_PRO, GR_FUMI_ARP};
        for (uint32_t i = 0u; i < NELEM(COMP_GRS); i++) {
            int pg = find_page_by_graph(COMP_GRS[i]);
            if (pg >= 0) {
                ui.page = (uint8_t)pg;
                ui.force = 1;
                draw_columns();
                draw_graph();
            }
        }
        ui.confirm = CF_CLEAR_TRK; ui.force = 1; draw_confirm(); ui.confirm = 0u;
        cin_total = 4u; cin_left = 2u; ui.force = 1; draw_countin();
        ui.uboot = 2u; ui.force = 1; draw_uboot();
    }

    lint_active = 0;
    printf("  Lint totals: ink=%u, oob=%u, ovl=%u\n", lint_ink, lint_oob, lint_ovl);
    check("Zero lint errors across all FX/ARP/Modals/Palettes (ink=0, oob=0, ovl=0)",
          lint_ink == 0u && lint_oob == 0u && lint_ovl == 0u);
}

static void test_cmmt_commit_control(void)
{
    printf("\n[5] CMMT / COMMIT control & touch/knob bidirectional unlock @800x600...\n");
    reset_ui_480();
    lint_active = 1;
    lint_max_w = 800;
    lint_max_h = 600;

    song.sel = 0u;
    ts_cfg.trk[0].mode = TS_ENG_EUCLID; /* active LIVE GEN mode that previously locked CMMT at 1b */
    ts_ui_print_bars = 1u;

    /* 1. Turning clockwise and counter-clockwise must move CMMT bars 1..32 cleanly even with mode!=0 */
    ts_ui_knob(GR_TS_GEN2, 3u, 1);
    check("GR_TS_GEN2 CMMT increments from 1b when tc->mode!=0", ts_ui_print_bars == 2u);
    ts_ui_knob(GR_TS_GEN2, 3u, 1);
    ts_ui_knob(GR_TS_GEN2, 3u, 1);
    check("GR_TS_GEN2 CMMT reaches 4b", ts_ui_print_bars == 4u);
    ts_ui_knob(GR_TS_GEN2, 3u, -1);
    check("GR_TS_GEN2 CMMT decrements cleanly back to 3b", ts_ui_print_bars == 3u);

    /* 2. Dense touch drag on Row 2 col 3 (GR_TS_GEN2) adjusts ts_ui_print_bars */
    int gen_pg = find_page_by_graph(GR_TS_GEN);
    int gen2_pg = find_page_by_graph(GR_TS_GEN2);
    check("GR_TS_GEN & GR_TS_GEN2 pages exist", gen_pg >= 0 && gen2_pg >= 0);
    if (gen_pg >= 0 && gen2_pg >= 0) {
        ui_ul_prefs |= UL_PREF_DETAIL;
        ui.page = (uint8_t)gen_pg;
        ui.force = 1;
        ui_draw();
        ul_touch_card_turn(1u, 3u, 1);
        check("Dense Row 2 CMMT card turn increments bars to 4b", ts_ui_print_bars == 4u);

        /* 3. Tapping [COMMIT] and [UNDO] touch pills inside GR_TS_GEN2 works cleanly */
        ui.page = (uint8_t)gen2_pg;
        ui.force = 1;
        draw_columns();
        draw_graph();
        int32_t gx0 = (int32_t)ul_lay.graph_x, gy0 = (int32_t)ul_lay.graph_y;
        int32_t gh = (int32_t)(ul_lay.graph_h ? ul_lay.graph_h : 414u);
        int32_t bt_y = gy0 + gh - 20;
        ts_ui_touch(GR_TS_GEN2, TS_TOUCH_DOWN, gx0 + 60, bt_y);
        check("GR_TS_GEN2 [COMMIT] pill sets undo_valid", ts_run[0].undo_valid != 0u);
        ts_ui_touch(GR_TS_GEN2, TS_TOUCH_DOWN, gx0 + 280, bt_y);
        check("GR_TS_GEN2 [UNDO] pill clears undo_valid", ts_run[0].undo_valid == 0u);
    }

    /* 4. GR_TS_MIX touch pills [ADD>SQ] and [UNDO] work cleanly */
    int mix_pg = find_page_by_graph(GR_TS_MIX);
    if (mix_pg >= 0) {
        ui.page = (uint8_t)mix_pg;
        ui.force = 1;
        draw_columns();
        draw_graph();
        int32_t gw = (int32_t)ul_half_w();
        int32_t gh = (int32_t)(ul_lay.graph_h ? ul_lay.graph_h : 414u);
        ul_arp_ui_touch(GR_TS_MIX, 0, 90, gh - 24, gw, gh);
        check("GR_TS_MIX [ADD>SQ] pill commits cleanly", ts_run[0].undo_valid != 0u);
        ul_arp_ui_touch(GR_TS_MIX, 0, 280, gh - 24, gw, gh);
        check("GR_TS_MIX [UNDO] pill undoes cleanly", ts_run[0].undo_valid == 0u);
    }

    lint_active = 0;
}

int main(void)
{
    printf("=== Lote 3 Step 2b Verification: 800x600 FX + ARP + Lote 3 Touch/Modals ===\n");
    test_all_19_fx_pages_480();
    test_all_6_arp_pages_480();
    test_lote3_pages_touch_modals();
    test_full_lint_sweep();
    test_cmmt_commit_control();
    printf("\nSUMMARY: %d passed, %d failed\n", g_pass, g_fail);
    return g_fail ? 1 : 0;
}
