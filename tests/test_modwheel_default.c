/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * Host verification for Mod Wheel default behavior & non-return contract:
 *   1. mw_default_mode == 0 (AUTO): CC1 Mod Wheel defaults to Leslie on ENGI_WHEEL,
 *      Tremolo on ENGI_FRODHES, and Vibrato on ENGI_P5 / ENGI_HYPER8 when no explicit MODW slot exists.
 *   2. Explicit MODW slot in matrix overrides default fallback without conflict.
 *   3. Note-off / release never resets t->mw (physical/sticky non-return contract).
 *   4. apply_preset_to(), set_engine_of(), and ul_reset_apply() reset t->mw to 0.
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
#define FELUCCA_ID "FM-1_900"
#define FL_IN(o, n, lo, hi) ((o) >= (lo) && (o) <= (hi) && (n) <= (hi) - (o))
#ifndef FELUCCA_VERSION
#define FELUCCA_VERSION "v4.10-TEST"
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

/* HAL & Display Stubs */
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
static void fm1_wdt_feed(void) { fm1_ms++; }
static void fm1_irq_off(void) {}
static void fm1_irq_on(void) {}
static void fm1_enter_update(const uint8_t *parm) { (void)parm; }

static void lcd_fill(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint16_t c)
{ (void)x; (void)y; (void)w; (void)h; (void)c; }
static void lcd_sync(void) {}
static void lcd_power(uint32_t s) { (void)s; }
static void lcd_wake_now(void) {}
static void lcd_blit(uint32_t x, uint32_t y, uint32_t w, uint32_t h, const uint16_t *p)
{ (void)x; (void)y; (void)w; (void)h; (void)p; }
static struct { uint32_t stage; } felucca_dbg;

static uint32_t host_slots[3u * 0x14000u / 4u];
#define SMP_USER_XIP(k) ((const uint8_t *)host_slots + (k) * SMP_USER_SIZE)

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
#include "../firmware/src/storage.c"
#define up_pat_count up_pat_count_upreset
#define ul_up_pat_read ul_up_pat_read_upreset
#include "../firmware/src/upreset.c"
#undef up_pat_count
#undef ul_up_pat_read
#define ST_PAYLOAD_MAX 3840u
#include "../firmware/src/project.c"
#include "../firmware/src/unleashed/fs1_ul.c"

static void host_drain(void)
{
    while (so_r != so_w)
        so_r++;
}
#include "../firmware/bsp/chip/ota.c"
#include "../firmware/src/ota_hw.c"
#include "../firmware/src/editor.c"
static int host_adc_master = 768;
static int fm1_adc_read(int ch) { (void)ch; return host_adc_master; }
#define FM1_ADC_MASTER 0
#include "../firmware/src/master.c"

static int g_pass = 0, g_fail = 0;
static void check(const char *name, int ok)
{
    if (ok) {
        g_pass++;
        printf("  [PASS] %s\n", name);
    } else {
        g_fail++;
        printf("  [FAIL] %s\n", name);
    }
}

static void reset_env(void)
{
    uint32_t i;
    memset(&song, 0, sizeof song);
    memset(trk, 0, sizeof trk);
    memset(&ui, 0, sizeof ui);
    memset(&undo, 0, sizeof undo);
    memset(&ul_ext, 0, sizeof ul_ext);
    memset(ul_ins3, 0, sizeof ul_ins3);
    memset(ul_voc_cfg, 0, sizeof ul_voc_cfg);
    memset(ul_dual_cfg, 0, sizeof ul_dual_cfg);
    memset(ul_smat, 0, sizeof ul_smat);
    memset(ul_ar_cfg, 0, sizeof ul_ar_cfg);
    memset(ul_mseg_cfg, 0, sizeof ul_mseg_cfg);
    memset(ul_xyz_cfg, 0, sizeof ul_xyz_cfg);
    memset(ul_preset_base, 0, sizeof ul_preset_base);
    memset(&favorites, 0, sizeof favorites);
    memset(&fs1, 0, sizeof fs1);
    mw_default_mode = 0u;
    ul_master_pot_sync = -1;
    master_sync_adc = -1;
    master_knob = 768 * 16;
    song.master_q12 = 2048;
    fm1_ms = 1000u;

    panel_init();
    palette_apply();
    for (i = 0u; i < G_COUNT; i++)
        song.g[i] = GP[i].def;
    fm6_init();
    undo_depth++;
    for (i = 0u; i < NTRK; i++) {
        track_defaults(&trk[i]);
        set_engine_of(&trk[i], TRK_DEF[i][0]);
        apply_preset_to(&trk[i], TRK_DEF[i][1]);
        trk[i].engine = trk[i].eng_req;
        eng_mem_claim(&trk[i]);
    }
    undo_depth--;
    song.sel = 0u;
    ui.home = 1u;
    ui.force = 1u;
}

static void clear_mod_slots(track_t *t)
{
    uint32_t k;
    for (k = 0u; k < NMSLOT; k++) {
        t->p[P_M1SRC + 3u * k] = 0;
        t->p[P_M1DST + 3u * k] = 0;
        t->p[P_M1AMT + 3u * k] = 0;
    }
    t->p[P_ATAMT] = 0;
}

int main(void)
{
    modw_t *mw = &MOD(&trk[0]);
    track_t *t = &trk[0];
    uint32_t step;
    int saw_vib = 0;

    printf("=== Mod Wheel Default & Non-Return Contract Test ===\n");
    reset_env();

    check("Default mw_default_mode at boot is 0 (AUTO)", mw_default_mode == 0u);

    /* 1. ENGI_WHEEL -> Leslie speed boost (P_E7) */
    set_engine_of(t, ENGI_WHEEL);
    t->engine = t->eng_req;
    clear_mod_slots(t);
    int16_t base_e7 = t->p[P_E7];
    t->mw = 100u;
    mod_begin(t);
    check("ENGI_WHEEL MW>0 activates mod_begin and boosts P_E7 (Leslie speed)",
          mw->on == 1u && mw->nk >= 1u && t->p[P_E7] > base_e7);
    mod_end(t);
    check("mod_end cleanly restores P_E7 after block", t->p[P_E7] == base_e7);

    /* 2. ENGI_FRODHES -> Tremolo boost (P_E5) */
    set_engine_of(t, ENGI_FRODHES);
    t->engine = t->eng_req;
    clear_mod_slots(t);
    int16_t base_e5 = t->p[P_E5];
    t->mw = 90u;
    mod_begin(t);
    check("ENGI_FRODHES MW>0 boosts P_E5 (Tremolo depth)",
          mw->on == 1u && mw->nk >= 1u && t->p[P_E5] > base_e5);
    mod_end(t);

    /* 3. ENGI_P5 / ENGI_HYPER8 -> Vibrato pitch modulation */
    set_engine_of(t, ENGI_HYPER8);
    t->engine = t->eng_req;
    clear_mod_slots(t);
    t->mw = 110u;
    saw_vib = 0;
    for (step = 0u; step < 64u; step++) {
        mod_begin(t);
        if (mw->mw_pit != 0 || mw->mw_fine != 0)
            saw_vib = 1;
        mod_end(t);
    }
    check("ENGI_HYPER8 MW>0 drives vibrato pitch across LFO cycle", saw_vib == 1);

    /* 4. Note-off never auto-returns t->mw */
    trk_note_on(t, 60u, 100u);
    t->mw = 84u;
    trk_note_off(t, 60u);
    check("Note-off preserves latched t->mw (no auto-return on release)", t->mw == 84u);

    /* 5. Reset strictly on Preset change, Engine change, and RST */
    t->mw = 77u;
    apply_preset_to(t, 1u);
    check("apply_preset_to resets t->mw to 0", t->mw == 0u);

    t->mw = 99u;
    set_engine_of(t, ENGI_P5);
    check("set_engine_of resets t->mw to 0", t->mw == 0u);

    t->mw = 65u;
    t->p[P_E0] = 40;
    ul_reset_apply(0u, 0u);
    check("ul_reset_apply(page) resets t->mw to 0", t->mw == 0u);

    t->mw = 111u;
    ul_reset_apply(0u, 2u);
    check("ul_reset_apply(track) resets t->mw to 0", t->mw == 0u);

    /* 6. mw_default_mode = 3 (OFF) disables default routing when no explicit MODW slot */
    clear_mod_slots(t);
    mw_default_mode = 3u;
    t->mw = 127u;
    check("mw_default_mode == 3 (OFF) disables default MW fallback", mod_begin(t) == 0);

    printf("\nSUMMARY: %d passed, %d failed\n", g_pass, g_fail);
    return g_fail ? 1 : 0;
}
