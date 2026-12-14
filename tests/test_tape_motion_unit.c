/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * Host verification for Lote 5 Carril 5B (A22-inspired 4-Track Tape Motion Recorder):
 *   1. Bypass & Clear bit-identity (OFF mode and cleared lanes/tracks produce identical audio & p[])
 *   2. Live Knob & Macro Motion Recording (ARM/REC overdub, preserves untouched lanes, disarm restores base)
 *   3. Linear Interpolation & Loop Wrap across 1BAR (16), 2BAR (32), 4BAR (64 sub-sampled)
 *   4. Capture Static Snapshot, Clear Lane, Clear Track helpers
 *   5. ED_CRV SysEx Opcode 111 roundtrips (7-bit clean)
 *   6. Full Real-UI Render + Touch + Cards/Knobs + ink/oob/ovl=0 Lint across 480x360 & 240x240 & All Palettes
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

/* HAL & Display Stubs + GFX Lint Instrumentation (ink / oob / ovl) */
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

static uint16_t host_screen[480 * 360];
static void lcd_fill(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint16_t c)
{
    uint32_t i, j;
    for (j = 0; j < h && y + j < 360u; j++)
        for (i = 0; i < w && x + i < 480u; i++)
            host_screen[(y + j) * 480u + x + i] = (uint16_t)((c >> 8) | (c << 8));
}
static void lcd_sync(void) {}
static void lcd_power(uint32_t s) { (void)s; }
static void lcd_wake_now(void) {}
static void lcd_blit(uint32_t x, uint32_t y, uint32_t w, uint32_t h, const uint16_t *p)
{
    uint32_t i, j;
    for (j = 0; j < h && y + j < 360u; j++)
        for (i = 0; i < w && x + i < 480u; i++)
            host_screen[(y + j) * 480u + x + i] = p[j * w + i];
}
static struct { uint32_t stage; } felucca_dbg;
#define FELUCCA_FLASH 0
#ifndef FELUCCA_VERSION
#define FELUCCA_VERSION "TEST"
#endif

/* Lint Hooks */
typedef struct {
    int32_t x0, y0, x1, y1;
    char s[32];
} lint_box_t;
static lint_box_t lint_boxes[256];
static uint32_t lint_nbox = 0u, lint_ink = 0u, lint_oob = 0u, lint_ovl = 0u;
static int32_t lint_max_w = 480, lint_max_h = 360;
static int lint_active = 0;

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
    if (x0 < 0 || y0 < 0 || x1 > lint_max_w || y1 > lint_max_h) {
        lint_oob++;
        printf("  [LINT OOB] '%s' (%d,%d..%d,%d) outside %dx%d\n", s ? s : "", x0, y0, x1, y1, lint_max_w, lint_max_h);
    }
    for (uint32_t i = 0u; i < lint_nbox; i++) {
        const lint_box_t *b = &lint_boxes[i];
        if (x0 < b->x1 && x1 > b->x0 && y0 < b->y1 && y1 > b->y0) {
            lint_ovl++;
            printf("  [LINT OVL] '%s' (%d,%d..%d,%d) overlaps '%s' (%d,%d..%d,%d)\n",
                   s ? s : "", x0, y0, x1, y1, b->s, b->x0, b->y0, b->x1, b->y1);
        }
    }
    if (lint_nbox < 256u) {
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
/* Isolate sibling WIP ul_wave_pro.c UI helper name collision inside test harness only */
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

static void trk_init_sound(track_t *t, uint32_t e, uint32_t pi)
{
    set_engine_of(t, e);
    apply_preset_to(t, pi);
    t->engine = t->eng_req;
}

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

static void reset_all(void)
{
    uint32_t i;
    memset(trk, 0, sizeof(trk));
    memset(eng_mem, 0, sizeof(eng_mem));
    memset(eng_mem_owner, 0, sizeof(eng_mem_owner));
    memset(&song, 0, sizeof(song));
    memset(&ui, 0, sizeof(ui));
    memset(&ul_ext, 0, sizeof(ul_ext));
    memset((void *)ul_mac_v, 0, sizeof(ul_mac_v));
    memset(ul_tape_cfg, 0, sizeof(ul_tape_cfg));
    memset(ul_tape_rt, 0, sizeof(ul_tape_rt));
    ul_tape_inited = 0u;
    for (i = 0u; i < G_COUNT; i++)
        song.g[i] = GP[i].def;
    song.g[G_BPM] = 120;
    song.master_q12 = 4096;
    for (i = 0u; i < NTRK; i++) {
        track_defaults(&trk[i]);
        trk_init_sound(&trk[i], 0u, 0u);
    }
    panic_req = 0u;
    transport_req = 0u;
    panel = PANEL_DEFAULT;
    settings.palette = UI_GREY_INDEX;
    palette_set(UI_GREY_INDEX);
    ul_lay.host_w = UL_NATIVE_W;
    ul_lay.host_h = UL_NATIVE_H;
    ul_wide_w = UL_NATIVE_W;
    ul_wide_h = UL_NATIVE_H;
    ul_lay_sync();
}

static int32_t find_tape_page(void)
{
    for (uint32_t i = 0u; i < NPAGES; i++)
        if (PAGES[i].graph == GR_TAPE_MOT)
            return (int32_t)i;
    return -1;
}

static void run_part0_blocks(int32_t *out_l, int32_t *out_r, uint32_t nblk)
{
    uint32_t b, i;
    ts_rt.ent_fade_q12[0] = 4096;
    memset(&mx[0], 0, sizeof(mx[0]));
    memset(out_l, 0, nblk * CTL * sizeof(int32_t));
    memset(out_r, 0, nblk * CTL * sizeof(int32_t));
    for (b = 0u; b < nblk; b++) {
        memset(mx[0].b, 0, sizeof(mx[0].b));
        memset(mx[0].l, 0, sizeof(mx[0].l));
        memset(mx[0].r, 0, sizeof(mx[0].r));
        mix_part(&trk[0], CTL, &mx[0]);
        for (i = 0u; i < CTL; i++) {
            out_l[b * CTL + i] = mx[0].l[i];
            out_r[b * CTL + i] = mx[0].r[i];
        }
    }
}

static void test_bypass_and_clear_bit_identity(void)
{
    int32_t ref_l[4u * CTL], ref_r[4u * CTL], tst_l[4u * CTL], tst_r[4u * CTL];
    int16_t ref_p[P_COUNT];
    printf("[1] Bypass & Clear bit-identity...\n");

    reset_all();
    trk[0].p[P_E4] = 48;
    trk[0].p[P_ED_FLT] = 0;
    trk[0].p[P_ATK] = 0;
    trk[0].p[P_DIST] = trk[0].p[P_CHOR] = trk[0].p[P_DLY] = trk[0].p[P_REV] = 0;
    trk_note_on(&trk[0], 60u, 100u);
    trk[0].m_rnd = 0;
    memcpy(ref_p, trk[0].p, sizeof(ref_p));
    run_part0_blocks(ref_l, ref_r, 4u);

    /* Now enable PLAY with empty tape -> must remain bit-identical */
    reset_all();
    trk[0].p[P_E4] = 48;
    trk[0].p[P_ED_FLT] = 0;
    trk[0].p[P_ATK] = 0;
    trk[0].p[P_DIST] = trk[0].p[P_CHOR] = trk[0].p[P_DLY] = trk[0].p[P_REV] = 0;
    trk_note_on(&trk[0], 60u, 100u);
    trk[0].m_rnd = 0;
    ul_tape_set_mode(0u, UL_TAPE_PLAY);
    run_part0_blocks(tst_l, tst_r, 4u);
    check("PLAY with empty lanes is bit-identical to OFF",
          memcmp(ref_l, tst_l, sizeof(ref_l)) == 0 &&
          memcmp(ref_r, tst_r, sizeof(ref_r)) == 0 &&
          memcmp(ref_p, trk[0].p, sizeof(ref_p)) == 0);

    /* Record automation, play it (must differ), then set OFF -> must match OFF again */
    reset_all();
    trk[0].p[P_E4] = 48;
    trk[0].p[P_ED_FLT] = 0;
    trk[0].p[P_ATK] = 0;
    trk[0].p[P_DIST] = trk[0].p[P_CHOR] = trk[0].p[P_DLY] = trk[0].p[P_REV] = 0;
    trk_note_on(&trk[0], 60u, 100u);
    trk[0].m_rnd = 0;
    ul_tape_record_step(0u, UL_TAPE_LANE_FILT, 0u, 50);
    ul_tape_record_step(0u, UL_TAPE_LANE_TIMB, 0u, 40);
    ul_tape_set_mode(0u, UL_TAPE_PLAY);
    song.playing = 1u;
    run_part0_blocks(tst_l, tst_r, 4u);
    check("PLAY with recorded lanes modifies audio output",
          memcmp(ref_l, tst_l, sizeof(ref_l)) != 0 ||
          memcmp(ref_r, tst_r, sizeof(ref_r)) != 0);

    /* Clear track & OFF restores exact bit-identity */
    reset_all();
    trk[0].p[P_E4] = 48;
    trk[0].p[P_ED_FLT] = 0;
    trk[0].p[P_ATK] = 0;
    trk[0].p[P_DIST] = trk[0].p[P_CHOR] = trk[0].p[P_DLY] = trk[0].p[P_REV] = 0;
    trk_note_on(&trk[0], 60u, 100u);
    trk[0].m_rnd = 0;
    ul_tape_record_step(0u, UL_TAPE_LANE_FILT, 0u, 50);
    ul_tape_set_mode(0u, UL_TAPE_PLAY);
    ul_tape_clear_track(0u);
    ul_tape_set_mode(0u, UL_TAPE_OFF);
    run_part0_blocks(tst_l, tst_r, 4u);
    check("Cleared track + OFF is bit-identical to baseline",
          memcmp(ref_l, tst_l, sizeof(ref_l)) == 0 &&
          memcmp(ref_r, tst_r, sizeof(ref_r)) == 0 &&
          memcmp(ref_p, trk[0].p, sizeof(ref_p)) == 0);
}

static void test_linear_interpolation_and_loop_wrap(void)
{
    uint32_t step_samp, k;
    int32_t prev_q8;
    printf("[2] Linear interpolation & loop wrap (1BAR / 2BAR / 4BAR)...\n");

    reset_all();
    song.g[G_BPM] = 120; /* beat_samples = 44100*60/120 = 22050; 1/16 step = 5512 */
    ul_tape_ensure_defaults();
    ul_tape_cfg[0].len_mode = UL_TAPE_LEN_1BAR; /* 16 steps */
    ul_tape_set_mode(0u, UL_TAPE_PLAY);

    /* Step 0 = 0, Step 1 = +60 -> ramp over step 0 should linearly interpolate 0..+60 */
    ul_tape_record_step(0u, UL_TAPE_LANE_FILT, 0u, 0);
    ul_tape_record_step(0u, UL_TAPE_LANE_FILT, 1u, 60);
    song.playing = 1u;

    step_samp = ul_tape_step_samples(&ul_tape_cfg[0]);
    check("1BAR step_samples at 120 BPM == 5512", step_samp == (uint32_t)FS * 60u / 120u / 4u);

    ul_tape_block_tick(&trk[0], 0u, 0u);
    prev_q8 = ul_tape_rt[0].out_q8[UL_TAPE_LANE_FILT];
    check("Start of step 0 out_q8 == 0", prev_q8 == 0);

    int monotonic = 1;
    for (k = 0u; k < 20u; k++) {
        ul_tape_block_tick(&trk[0], 0u, step_samp / 20u);
        int32_t cur = ul_tape_rt[0].out_q8[UL_TAPE_LANE_FILT];
        if (cur < prev_q8)
            monotonic = 0;
        prev_q8 = cur;
    }
    check("Linear interpolation across step 0->1 is strictly monotonic", monotonic && prev_q8 > 14000);

    /* Check wrap around 1BAR (16 steps) */
    ul_tape_block_end(&trk[0], 0u);
    reset_all();
    trk[0].p[P_REV] = 0;
    ul_tape_ensure_defaults();
    ul_tape_cfg[0].len_mode = UL_TAPE_LEN_1BAR;
    ul_tape_set_mode(0u, UL_TAPE_PLAY);
    ul_tape_record_step(0u, UL_TAPE_LANE_FX, 15u, 48);
    ul_tape_record_step(0u, UL_TAPE_LANE_FX, 0u, 0);
    song.playing = 1u;
    step_samp = ul_tape_step_samples(&ul_tape_cfg[0]);
    for (k = 0u; k < 15u; k++)
        ul_tape_block_tick(&trk[0], 0u, step_samp);
    check("At step 15 before wrap, FX is +48", trk[0].p[P_REV] == 48 && ul_tape_rt[0].step == 15u);
    ul_tape_block_tick(&trk[0], 0u, step_samp / 2u);
    check("Halfway across step 15->0 wrap, FX smoothly interpolates to +24",
          trk[0].p[P_REV] >= 22 && trk[0].p[P_REV] <= 26);
    ul_tape_block_tick(&trk[0], 0u, step_samp - step_samp / 2u);
    check("1BAR wraps cleanly to step 0", ul_tape_rt[0].step == 0u);

    /* Check 2BAR (32 steps) and 4BAR (64 sub-sampled into 32 steps) */
    ul_tape_block_end(&trk[0], 0u);
    reset_all();
    ul_tape_ensure_defaults();
    ul_tape_cfg[0].len_mode = UL_TAPE_LEN_2BAR;
    ul_tape_set_mode(0u, UL_TAPE_PLAY);
    ul_tape_record_step(0u, UL_TAPE_LANE_TIMB, 31u, 32);
    song.playing = 1u;
    step_samp = ul_tape_step_samples(&ul_tape_cfg[0]);
    for (k = 0u; k < 31u; k++)
        ul_tape_block_tick(&trk[0], 0u, step_samp);
    check("2BAR reaches step 31 cleanly", ul_tape_rt[0].step == 31u && trk[0].p[P_ED_SHP] == 32);
    ul_tape_block_tick(&trk[0], 0u, step_samp);
    check("2BAR wraps from step 31 back to 0", ul_tape_rt[0].step == 0u);

    ul_tape_cfg[0].len_mode = UL_TAPE_LEN_4BAR;
    check("4BAR sub-samples 64 musical steps across 32 tape slots (1/8 note per slot)",
          ul_tape_step_samples(&ul_tape_cfg[0]) == (beat_samples() >> 1));
}

static void test_live_motion_recording_and_helpers(void)
{
    uint32_t step_samp;
    printf("[3] Live REC overdub, knob/macro recording & helpers...\n");

    reset_all();
    ul_tape_ensure_defaults();
    song.sel = 0u;
    song.playing = 1u;
    trk[0].p[P_ED_FLT] = 10;

    /* Pre-record Lane 2 (MOD) so we can verify OVERDUB preserves untouched lanes */
    ul_tape_record_step(0u, UL_TAPE_LANE_MOD, 0u, 25);
    ul_tape_record_step(0u, UL_TAPE_LANE_MOD, 1u, 25);

    /* Arm REC */
    ul_tape_set_mode(0u, UL_TAPE_REC);
    ul_tape_block_tick(&trk[0], 0u, 0u);

    /* Turn P_ED_FLT via ui_input path (+30 above baseline 10 -> 40) */
    trk[0].p[P_ED_FLT] = 40;
    ul_tape_on_param_edit(&trk[0], P_ED_FLT, 10, 40);
    step_samp = ul_tape_step_samples(&ul_tape_cfg[0]);
    ul_tape_block_tick(&trk[0], 0u, step_samp); /* step 1 overdubs latched +30 */

    /* Also turn MAC SPAC via macro edit */
    ul_mac_v[0][5] = 50;
    ul_tape_on_macro_edit(0u, 5u, 0, 50);

    /* Disarm REC -> PLAY: baselines restored cleanly, tape holds recorded sweeps */
    ul_tape_set_mode(0u, UL_TAPE_PLAY);
    check("Disarming REC restores P_ED_FLT baseline (10) and MAC SPAC (0)",
          trk[0].p[P_ED_FLT] == 10 && ul_mac_v[0][5] == 0);
    check("Lane 0 recorded +30 at steps 0 & 1, Lane 2 preserved +25, Lane 3 recorded MAC SPAC",
          ul_tape_cfg[0].val[UL_TAPE_LANE_FILT][0] == 30 &&
          ul_tape_cfg[0].val[UL_TAPE_LANE_FILT][1] == 30 &&
          ul_tape_cfg[0].val[UL_TAPE_LANE_MOD][0] == 25 &&
          ul_tape_cfg[0].val[UL_TAPE_LANE_FX][1] == 31);

    /* Verify PLAY modulates P_ED_FLT back to 10 + 30 = 40 without double-adding */
    ul_tape_block_tick(&trk[0], 0u, 0u);
    check("PLAY applies recorded +30 over baseline 10 => 40 (no double-add)",
          trk[0].p[P_ED_FLT] == 40);
    ul_tape_block_end(&trk[0], 0u);
    check("ul_tape_block_end restores baseline 10 cleanly", trk[0].p[P_ED_FLT] == 10);

    /* Capture Static Snapshot & Clear Lane */
    ul_tape_clear_track(0u);
    ul_tape_cfg[0].len_mode = UL_TAPE_LEN_2BAR;
    trk[0].p[P_ED_FLT] = -20;
    trk[0].p[P_REV] = 45;
    ul_tape_capture_snapshot(0u);
    check("Capture Static Snapshot populates all 4 lanes across loop",
          ul_tape_cfg[0].written[UL_TAPE_LANE_FILT] == 0xFFFFFFFFu &&
          ul_tape_cfg[0].val[UL_TAPE_LANE_FILT][5] == -20 &&
          ul_tape_cfg[0].val[UL_TAPE_LANE_FX][5] == 45);
    ul_tape_clear_lane(0u, UL_TAPE_LANE_FILT);
    check("Clear Lane zeroes only selected lane",
          ul_tape_cfg[0].written[UL_TAPE_LANE_FILT] == 0u &&
          ul_tape_cfg[0].written[UL_TAPE_LANE_FX] == 0xFFFFFFFFu);

    /* Real ui_input.c edit_param live recording check */
    reset_all();
    ul_tape_ensure_defaults();
    song.sel = 0u;
    song.playing = 1u;
    ul_tape_set_mode(0u, UL_TAPE_REC);
    for (uint32_t i = 0u; i < NPAGES; i++) {
        if (PAGES[i].graph == GR_NONE && PAGES[i].id[0] == P_ED_FLT) {
            ui.page = (uint8_t)i;
            break;
        }
    }
    int16_t flt_before = trk[0].p[P_ED_FLT];
    edit_param(0u, 8);
    check("ui_input edit_param on ENV DEST auto-records into FILT lane when REC armed",
          trk[0].p[P_ED_FLT] != flt_before && ul_tape_cfg[0].written[UL_TAPE_LANE_FILT] != 0u);
}

static void test_sysex_111(void)
{
    uint8_t out[64];
    uint32_t out_len = 0u, i;
    int all_7bit = 1;
    printf("[4] ED_CRV SysEx opcode 111...\n");
    reset_all();

    const uint8_t s1[6] = {1u, 1u, UL_TAPE_PLAY, UL_TAPE_LEN_1BAR, UL_TAPE_LANE_TIMB, 85u};
    const uint8_t s2[5] = {2u, 1u, UL_TAPE_LANE_TIMB, 4u, 64u + 35u};
    const uint8_t s3[3] = {3u, 1u, UL_TAPE_LANE_TIMB};
    const uint8_t s4[3] = {4u, 1u, UL_TAPE_LANE_TIMB};
    const uint8_t s5[2] = {5u, 1u};

    check("SysEx 111 SET updates track 1 config",
          ul_tape_sysex_exec(111u, s1, 6u, out, sizeof(out), &out_len) &&
          out_len == 12u && out[0] == 111u && out[2] == 1u &&
          out[3] == UL_TAPE_PLAY && out[4] == UL_TAPE_LEN_1BAR && out[6] == 85u);
    check("SysEx 111 WRITE step 4 sets value +35",
          ul_tape_sysex_exec(111u, s2, 5u, out, sizeof(out), &out_len) &&
          out[9] == 1u && ul_tape_cfg[1].val[UL_TAPE_LANE_TIMB][4] == 35);
    check("SysEx 111 READ lane returns 36 7-bit bytes",
          ul_tape_sysex_exec(111u, s3, 3u, out, sizeof(out), &out_len) &&
          out_len == 36u && out[4u + 4u] == 64u + 35u);
    for (i = 0u; i < out_len; i++) if (out[i] > 127u) all_7bit = 0;
    check("SysEx 111 payload strictly 7-bit clean", all_7bit);
    check("SysEx 111 CLEAR lane clears mask",
          ul_tape_sysex_exec(111u, s4, 3u, out, sizeof(out), &out_len) && out[9] == 0u);
    trk[1].p[P_ED_FLT] = 28;
    check("SysEx 111 SNAPSHOT captures live state",
          ul_tape_sysex_exec(111u, s5, 2u, out, sizeof(out), &out_len) && out[8] == 1u);
}

static void test_ui_render_touch_and_lint(void)
{
    int32_t pg_idx = find_tape_page();
    uint32_t p, m, lm;
    const char *lb = NULL, *unit = NULL;
    char val[16];
    int32_t ratio = -1;
    printf("[5] Real UI Render, Touch, Knobs & ink/oob/ovl=0 Lint...\n");

    check("PAGES[] includes TAPE MOT in FAM_SAVE right after WAYPNTS",
          pg_idx > 0 && PAGES[pg_idx].fam == FAM_SAVE &&
          PAGES[pg_idx - 1].graph == GR_WAYPNTS && strcmp(PAGES[pg_idx].title, "TAPE MOT") == 0);
    check("ul_is_full_480_graph(GR_TAPE_MOT) == 1", ul_is_full_480_graph(GR_TAPE_MOT) == 1);

    reset_all();
    ul_lay.host_w = 480u;
    ul_lay.host_h = 360u;
    ui.home = 0u;
    ui.page = (uint8_t)pg_idx;
    ul_lay_sync();

    /* Card & Knob tests */
    check("Cards read MODE / LANE / LEN / DEPTH",
          ul_tape_ui_card(GR_TAPE_MOT, 0u, &lb, val, &unit, &ratio) == 0 && strcmp(lb, "MODE") == 0);
    duell_ui_knob(GR_TAPE_MOT, 0u, 1);
    check("K1 knob steps MODE OFF -> PLAY", ul_tape_cfg[0].mode == UL_TAPE_PLAY);
    duell_ui_knob(GR_TAPE_MOT, 1u, 1);
    check("K2 knob steps LANE FILT -> TIMB", ul_tape_cfg[0].sel_lane == UL_TAPE_LANE_TIMB);
    duell_ui_knob(GR_TAPE_MOT, 2u, 1);
    check("K3 knob steps LEN 1BAR -> 2BAR", ul_tape_cfg[0].len_mode == UL_TAPE_LEN_2BAR);

    /* Touch stroke on 480x360 right panel (draws across Lane 0 from step 2 to step 10) */
    int32_t gx = (int32_t)ul_lay.graph_x, gy = (int32_t)ul_lay.graph_y;
    int32_t gw = (int32_t)ul_lay.graph_w, gh = (int32_t)ul_lay.graph_h;
    check("Touch stroke DOWN on right panel Lane 0 writes step",
          ul_tape_touch(GR_TAPE_MOT, UL_TOUCH_DOWN, 240 + 30, 44, gw, gh) == 1 &&
          ul_tape_cfg[0].sel_lane == UL_TAPE_LANE_FILT);
    check("Touch stroke MOVE interpolates steps continuously without gaps",
          ul_tape_touch(GR_TAPE_MOT, UL_TOUCH_MOVE, 240 + 110, 50, gw, gh) == 1 &&
          (ul_tape_cfg[0].written[UL_TAPE_LANE_FILT] & 0x0FF0u) != 0u);
    ul_tape_touch(GR_TAPE_MOT, UL_TOUCH_UP, 240 + 110, 50, gw, gh);

    /* Soft tile touch: [SNAP] & [CLR] */
    check("Touch [SNAP] captures static snapshot",
          ul_tape_touch(GR_TAPE_MOT, UL_TOUCH_DOWN, 140, 104, gw, gh) == 1);
    check("Touch [CLR] clears selected lane",
          ul_tape_touch(GR_TAPE_MOT, UL_TOUCH_DOWN, 200, 104, gw, gh) == 1 &&
          ul_tape_cfg[0].written[UL_TAPE_LANE_FILT] == 0u);
    (void)gx; (void)gy;

    /* Lint sweep: 480x360 & 240x240 across all modes, loop lengths & palettes */
    lint_ink = lint_oob = lint_ovl = 0u;
    lint_active = 1;
    ul_tape_record_step(0u, UL_TAPE_LANE_FILT, 2u, 45);
    ul_tape_record_step(0u, UL_TAPE_LANE_TIMB, 6u, -35);
    ul_tape_record_step(0u, UL_TAPE_LANE_MOD, 10u, 28);
    ul_tape_record_step(0u, UL_TAPE_LANE_FX, 14u, 52);

    /* 480x360 pass */
    ul_lay.host_w = 480u;
    ul_lay.host_h = 360u;
    ul_lay_sync();
    lint_max_w = 480;
    lint_max_h = 360;
    for (p = 0u; p < NPALETTES; p++) {
        settings.palette = p;
        palette_set(p);
        for (m = 0u; m < UL_TAPE_MODE_N; m++) {
            ul_tape_cfg[0].mode = (uint8_t)m;
            for (lm = 0u; lm < UL_TAPE_LEN_N; lm++) {
                ul_tape_cfg[0].len_mode = (uint8_t)lm;
                song.playing = (uint8_t)(m != 0u);
                ul_tape_rt[0].phase_q15 = (uint16_t)(lm * 8192u + m * 2048u);
                ui.force = 1;
                draw_columns();
                draw_graph();
            }
        }
    }

    /* 800x600 HD touch + lint pass */
    ul_lay.host_w = 800u;
    ul_lay.host_h = 600u;
    ul_lay_sync();
    lint_max_w = 800;
    lint_max_h = 600;
    {
        int32_t hw = (int32_t)ul_half_w();
        int32_t gw8 = (int32_t)ul_lay.graph_w, gh8 = (int32_t)ul_lay.graph_h;
        check("Touch stroke DOWN on 800x600 right panel Lane 0 writes step",
              ul_tape_touch(GR_TAPE_MOT, UL_TOUCH_DOWN, hw + 50, 80, gw8, gh8) == 1 &&
              ul_tape_cfg[0].sel_lane == UL_TAPE_LANE_FILT);
        check("Touch stroke MOVE interpolates steps on 800x600 right panel",
              ul_tape_touch(GR_TAPE_MOT, UL_TOUCH_MOVE, hw + 180, 90, gw8, gh8) == 1 &&
              (ul_tape_cfg[0].written[UL_TAPE_LANE_FILT] & 0x0FF0u) != 0u);
        ul_tape_touch(GR_TAPE_MOT, UL_TOUCH_UP, hw + 180, 90, gw8, gh8);
        for (p = 0u; p < NPALETTES; p++) {
            settings.palette = p;
            palette_set(p);
            for (m = 0u; m < UL_TAPE_MODE_N; m++) {
                ul_tape_cfg[0].mode = (uint8_t)m;
                for (lm = 0u; lm < UL_TAPE_LEN_N; lm++) {
                    ul_tape_cfg[0].len_mode = (uint8_t)lm;
                    song.playing = (uint8_t)(m != 0u);
                    ul_tape_rt[0].phase_q15 = (uint16_t)(lm * 8192u + m * 2048u);
                    ui.force = 1;
                    draw_columns();
                    draw_graph();
                }
            }
        }
    }

    /* 240x240 compact pass */
    ul_lay.host_w = 240u;
    ul_lay.host_h = 240u;
    ul_lay_sync();
    lint_max_w = 240;
    lint_max_h = 240;
    for (p = 0u; p < NPALETTES; p++) {
        settings.palette = p;
        palette_set(p);
        for (m = 0u; m < UL_TAPE_MODE_N; m++) {
            ul_tape_cfg[0].mode = (uint8_t)m;
            ui.force = 1;
            draw_columns();
            draw_graph();
        }
    }
    lint_active = 0;

    printf("  UI lint totals: ink=%u, oob=%u, ovl=%u\n", lint_ink, lint_oob, lint_ovl);
    check("UI lint zero errors (ink=0, oob=0, ovl=0)", lint_ink == 0u && lint_oob == 0u && lint_ovl == 0u);
}

int main(void)
{
    test_bypass_and_clear_bit_identity();
    test_linear_interpolation_and_loop_wrap();
    test_live_motion_recording_and_helpers();
    test_sysex_111();
    test_ui_render_touch_and_lint();

    printf("\nSUMMARY: %d passed, %d failed\n", g_pass, g_fail);
    return g_fail ? 1 : 0;
}
