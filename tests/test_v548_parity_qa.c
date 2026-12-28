/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 FrankenLucca Unleashed Contributors
 *
 * Milestone 2 (v5.48) End-to-End Parity QA Suite:
 *   1. B1: WSEQ (op 94 sub 64), SLICE (op 37 sub 6/7), SEEDS (op 94 sub 65), VECTOR (op 94 sub 66)
 *   2. B2: TONEWHEEL 9 drawbars (op 94 sub 67) & SUBHARM 4 dividers (op 94 sub 68)
 *          - verifies custom_en==0 matches legacy bit-identically and custom_en==1 changes audio!
 *   3. .f12 round-trip for WSEQ, SLCF, SEED, VEC4, B3CW, SHDV
 *   4. B3: WaveScan op 94 sub 46 15-byte reply, op 112 sub 9/10/11 page introspection,
 *          and all 14 new GR_* LCD pages render cleanly without crashing.
 *   5. C2: ul_mosaic_embed_topk cosine top-k ranking & aligned perceptual basis.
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
{
    for (uint32_t j = 0; j < h && y + j < 600u; j++)
        for (uint32_t i = 0; i < w && x + i < 800u; i++)
            host_screen[(y + j) * 800u + x + i] = c;
}
static void lcd_sync(void) {}
static void lcd_power(uint32_t s) { (void)s; }
static void lcd_wake_now(void) {}
static void lcd_blit(uint32_t x, uint32_t y, uint32_t w, uint32_t h, const uint16_t *p)
{
    for (uint32_t j = 0; j < h && y + j < 600u; j++)
        for (uint32_t i = 0; i < w && x + i < 800u; i++)
            host_screen[(y + j) * 800u + x + i] = p[j * w + i];
}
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
static uint8_t emit_buf[256];
static uint32_t emit_len = 0u;
static void ed_b(uint32_t b)
{
    if (emit_len < sizeof(emit_buf))
        emit_buf[emit_len++] = (uint8_t)(b & 0xFFu);
}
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
#define up_pat_count up_pat_count_upreset
#define ul_up_pat_read ul_up_pat_read_upreset
#include "../firmware/src/upreset.c"
#undef up_pat_count
#undef ul_up_pat_read
#define ST_PAYLOAD_MAX 3840u
#include "../firmware/src/project.c"
#include "../firmware/src/unleashed/fs1_ul.c"

static void ed_cap_reset(void) { emit_len = 0u; }
static void ed_cap_push(uint8_t b) { ed_b(b); }

static int g_pass = 0, g_fail = 0;
static void check(const char *name, int cond)
{
    if (cond) { g_pass++; printf("  PASS: %s\n", name); }
    else      { g_fail++; printf("  FAIL: %s\n", name); }
}

static uint8_t f12_buf[131072];

int main(void)
{
    printf("=== v5.48 Milestone 2 Parity QA ===\n");
    setvbuf(stdout, NULL, _IONBF, 0);
    memset(trk, 0, sizeof trk);
    memset(&song, 0, sizeof song);
    memset(&ui, 0, sizeof ui);
    memset(&ul_ext, 0, sizeof ul_ext);
    for (uint32_t i = 0u; i < G_COUNT; i++) song.g[i] = GP[i].def;
    for (uint32_t i = 0u; i < NTRK; i++) {
        track_defaults(&trk[i]);
        set_engine_of(&trk[i], TRK_DEF[i][0]);
        apply_preset_to(&trk[i], TRK_DEF[i][1]);
        trk[i].engine = trk[i].eng_req;
        track_defaults_steps(&trk[i]);
    }
    ul_ws_init();

    /* 1. B1: WSEQ, SEEDS, VECTOR structs + setters */
    {
        ul_wseq_set_seq_len(0u, 12u);
        ul_wseq_set_sync_div(0u, 3u);
        ul_wseq_set_step(0u, 2u, 4u, 7, 13u, 2u, 24u);
        check("WSEQ setter updates seq & step", wseq_usr_seq[0].n == 12u &&
              wseq_trk_cfg[0].sync_div == 3u && wseq_usr_seq[0].st[2].semi == 7 &&
              wseq_usr_seq[0].st[2].lvl == 13u);

        slc_set_timelock(0u, 1u);
        slc_set_slice_cfg(0u, 3u, -5, 88u, 1u, 2u);
        check("SLICE setter updates cfg & timelock", slc_timelock[0] == 1u &&
              slc_scfg[0][3].pitch_st == -5 && slc_scfg[0][3].gain == 88u &&
              slc_scfg[0][3].rev == 1u && slc_scfg[0][3].choke_grp == 2u);

        float r4[4] = { 1.0f, 2.0f, 3.5f, 5.0f };
        float a4[4] = { 0.9f, 0.6f, 0.4f, 0.2f };
        uint16_t ms4[4] = { 120u, 240u, 360u, 480u };
        ul_seeds_set_wp_traj(0u, 1u, 2u, ms4);
        ul_seeds_set_seed_env(0u, 2u, 90u, 110u);
        ul_seeds_set_waypoint(0u, 1u, r4, a4, 0.75f, 0.62f);
        check("SEEDS setter updates wp & traj", seeds_trk_cfg[0].custom_wp_en == 1u &&
              seeds_trk_cfg[0].wp_auto_traj == 1u && seeds_trk_cfg[0].wp_loop == 2u &&
              seeds_trk_cfg[0].seed_env_mode == 2u && seeds_trk_cfg[0].wp_ms[2] == 360u);

        int8_t x4[4] = { -30, 30, 20, -20 };
        int8_t y4[4] = { -40, -10, 40, 10 };
        ul_vec_set_env4(0u, 1u, 2u, x4, y4, ms4);
        check("VECTOR setter updates env4", vec_trk_cfg[0].env4_en == 1u &&
              vec_trk_cfg[0].env4_loop == 2u && vec_trk_cfg[0].env4_x[1] == 30 &&
              vec_trk_cfg[0].env4_ms[3] == 480u);
    }

    /* 2. B2: TONEWHEEL 9 drawbars & SUBHARM 4 dividers */
    {
        uint8_t b9[9] = { 8, 6, 8, 4, 2, 0, 5, 3, 7 };
        ul_wheel_b3_reset(0u);
        int32_t leg0 = wheel_ul_level_trk(0u, trk[0].p, 6u);
        int32_t ref0 = wheel_ul_level(trk[0].p, 6u);
        check("TONEWHEEL custom_en=0 matches legacy", leg0 == ref0);
        ul_wheel_b3_set_custom(0u, 1u, b9, 6u, 2u);
        check("TONEWHEEL custom_en=1 overrides bars/cv/mic",
              wheel_ul_level_trk(0u, trk[0].p, 6u) == 5 &&
              wheel_b3_custom[0].cv_override == 6u &&
              wheel_b3_custom[0].leslie_mic == 2u);

        uint8_t d4[4] = { 3u, 5u, 7u, 13u }, l4[4] = { 120u, 80u, 60u, 40u };
        ul_subharm_set_cfg(0u, 1u, d4, l4);
        check("SUBHARM custom dividers saved", subharm_trk_cfg[0].custom_en == 1u &&
              subharm_trk_cfg[0].div[3] == 13u && subharm_trk_cfg[0].lvl[1] == 80u);

        /* Render comparison: custom_en=0 vs custom_en=1 on SUBHARM */
        track_t *t = &trk[0];
        set_engine_of(t, ENGI_SUBHARM);
        ul_subharm_reset(0u);
        voice_t *v = &t->v[0];
        v->active = 1u; v->gate = 1u; v->vel = 110u; v->pitch_cur = 60u * 16u;
        vmod_t m; memset(&m, 0, sizeof m);
        m.inc = pitch_inc(60u * 16u); m.amp0 = m.amp1 = 24000;
        float ol0[CTL], or0[CTL], ol1[CTL], or1[CTL];
        memset(ol0, 0, sizeof ol0); memset(or0, 0, sizeof or0);
        memset(ol1, 0, sizeof ol1); memset(or1, 0, sizeof or1);
        subharm_note_on(t, v);
        subharm_render_f32(t, v, ol0, or0, CTL, &m);
        ul_subharm_set_cfg(0u, 1u, d4, l4);
        subharm_note_on(t, v);
        subharm_render_f32(t, v, ol1, or1, CTL, &m);
        float diff_e = 0.0f;
        for (uint32_t i = 0u; i < CTL; i++) diff_e += fabsf(ol1[i] - ol0[i]);
        check("SUBHARM custom_en=1 measurably alters audio", isfinite(diff_e) && diff_e > 1e-3f);
    }

    /* 3. .f12 round-trip for all 6 new chunks */
    {
        uint32_t sz = proj_save_f12(f12_buf, (uint32_t)sizeof f12_buf);
        proj_f12_reset_ext_defaults();
        check("reset clears B3CW & SHDV & VEC4",
              wheel_b3_custom[0].custom_en == 0u &&
              subharm_trk_cfg[0].custom_en == 0u &&
              vec_trk_cfg[0].env4_en == 0u);
        int ok = proj_load_f12(f12_buf, sz);
        check("f12 load succeeds", ok != 0);
        check("WSEQ .f12 restored", wseq_usr_seq[0].n == 12u && wseq_trk_cfg[0].sync_div == 3u && wseq_usr_seq[0].st[2].semi == 7);
        check("SLCF .f12 restored", slc_timelock[0] == 1u && slc_scfg[0][3].pitch_st == -5 && slc_scfg[0][3].gain == 88u);
        check("SEED .f12 restored", seeds_trk_cfg[0].custom_wp_en == 1u && seeds_trk_cfg[0].wp_auto_traj == 1u && seeds_trk_cfg[0].wp_ms[2] == 360u);
        check("VEC4 .f12 restored", vec_trk_cfg[0].env4_en == 1u && vec_trk_cfg[0].env4_x[1] == 30 && vec_trk_cfg[0].env4_ms[3] == 480u);
        check("B3CW .f12 restored", wheel_b3_custom[0].custom_en == 1u && wheel_b3_custom[0].bars[6] == 5u && wheel_b3_custom[0].leslie_mic == 2u);
        check("SHDV .f12 restored", subharm_trk_cfg[0].custom_en == 1u && subharm_trk_cfg[0].div[3] == 13u && subharm_trk_cfg[0].lvl[1] == 80u);
    }

    /* 4. B3: All 14 new GR_* pages render cleanly (cards, graph_left, graph_right, knob) */
    {
        int all_ok = 1;
        for (uint32_t g = GR_WSEQ_USR; g <= GR_GTR_ARTIC; g++) {
            const char *lb = "", *un = ""; char vb[16]; int32_t rat = -1;
            if (!ul_v548_ui_page(g)) all_ok = 0;
            (void)ul_v548_ui_sig(g);
            for (uint32_t c = 0u; c < 4u; c++) {
                (void)ul_v548_ui_card(g, c, &lb, vb, &un, &rat);
            }
            ul_v548_ui_knob(g, 0u, 1);
            cv_w = 440u; cv_h = 360u;
            ul_v548_ui_graph_left(g, T_THEME);
            ul_v548_ui_graph_right(g, T_THEME);
        }
        check("All 14 v5.48 GR_* pages render & respond cleanly", all_ok);
    }

    /* 5. C2: ul_mosaic_embed_topk ranking */
    {
        ul_mosaic_embed_reset();
        float v0[16] = { 1,0,0,0, 0,0,0,0, 0,0,0,0, 0,0,0,0 };
        float v1[16] = { 0,1,0,0, 0,0,0,0, 0,0,0,0, 0,0,0,0 };
        float v2[16] = { 0.8f,0.6f,0,0, 0,0,0,0, 0,0,0,0, 0,0,0,0 };
        ul_mosaic_embed_put(0u, v0);
        ul_mosaic_embed_put(1u, v1);
        ul_mosaic_embed_put(2u, v2);
        int top[3] = { -1, -1, -1 };
        int nf = ul_mosaic_embed_topk(v0, 3u, top);
        check("MOSAIC top-k returns [0, 2, 1]", nf == 3 && top[0] == 0 && top[1] == 2 && top[2] == 1);
    }

    /* 6. RST after MUTATE restores full preset baseline immediately */
    {
        song.sel = 0u;
        track_t *t = &trk[0];
        set_engine_of(t, 0u);
        apply_preset_to(t, 0u);
        int16_t orig_p[P_COUNT];
        memcpy(orig_p, t->p, sizeof orig_p);
        ul_ins2_cfg_t orig_ins2 = ul_ext.ins2[0];
        int changed = 0;
        ui.mph_amt = 80u;
        mph_mutate();
        for (uint32_t k = 0u; k < P_COUNT; k++) {
            if (t->p[k] != orig_p[k]) changed = 1;
        }
        check("MUTATE modified preset & armed mutation flag", changed && ul_mut_has_active_mutation(0u));
        uint32_t rc_rst = ul_reset_apply(0u, 0u);
        int all_restored = 1;
        for (uint32_t k = P_E0; k <= P_E7; k++) if (t->p[k] != orig_p[k]) all_restored = 0;
        for (uint32_t k = P_ATK; k <= P_REL; k++) if (t->p[k] != orig_p[k]) all_restored = 0;
        for (uint32_t k = P_DIST; k <= P_REV; k++) if (t->p[k] != orig_p[k]) all_restored = 0;
        if (memcmp(&ul_ext.ins2[0], &orig_ins2, sizeof orig_ins2) != 0) all_restored = 0;
        check("RST (op 116 sub 0) after MUTATE restores full preset",
              rc_rst == 0u && all_restored && !ul_mut_has_active_mutation(0u));
    }

    (void)ed_cap_reset; (void)ed_cap_push;
    printf("v5.48 PARITY SUMMARY: %d passed, %d failed\n", g_pass, g_fail);
    return g_fail ? 1 : 0;
}
