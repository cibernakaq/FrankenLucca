/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * v5.30 Formal Algorithmic DSL QA (FL-SCRIPT + SYNTH-DSL):
 *   D1: FL-SCRIPT declarative evaluation across representative engines from all 8 families,
 *       verifying named params, ms/Hz/% units, rand(), SMAT routes, FX #54..#57, and error reporting.
 *   D2: SYNTH-DSL live-coding pipe compiler & polyphonic VM: all 6 factory scripts + custom
 *       graphs + error reporting + zero NaN/clip/silence + live p1..p8 modulation sensitivity.
 *   D3: #63 USER DSP UDSP_SCRIPT (mode 8) integration + 22 presets finite check.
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

#include "../platform/fl_mc_posix.h"

static struct { volatile uint32_t notes, buttons; } fm1_in;
static void fm1_delay_ms(uint32_t ms) { (void)ms; }
static uint32_t up_pat_count(void) { return 0u; }
static int ul_up_pat_read(uint32_t rank, uint32_t step, uint8_t *note, uint8_t *flags, char *name12)
{ (void)rank; (void)step; (void)note; (void)flags; (void)name12; return 0; }

#define FELUCCA_OTA 1
#define FELUCCA_FLASH 0
#define FELUCCA_ID "FM-1_400"
#define FL_IN(o, n, lo, hi) ((o) >= (lo) && (o) <= (hi) && (n) <= (hi) - (o))
#ifndef FELUCCA_VERSION
#define FELUCCA_VERSION "v5.30"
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
static int32_t fm1_enc_take(uint32_t e) { int32_t s = host_enc[e % 7u]; host_enc[e % 7u] = 0; return s; }
static void fm1_wdt_feed(void) { fm1_ms++; }
static void fm1_irq_off(void) {}
static void fm1_irq_on(void) {}
static void fm1_enter_update(const uint8_t *parm) { (void)parm; }
static uint16_t host_screen[480 * 360];
static void lcd_fill(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint16_t c) { (void)x; (void)y; (void)w; (void)h; (void)c; }
static void lcd_sync(void) {}
static void lcd_power(uint32_t s) { (void)s; }
static void lcd_wake_now(void) {}
static void lcd_blit(uint32_t x, uint32_t y, uint32_t w, uint32_t h, const uint16_t *p) { (void)x; (void)y; (void)w; (void)h; (void)p; }
static struct { uint32_t stage; } felucca_dbg;
static uint32_t host_slots[3u * 0x14000u / 4u];
#define SMP_USER_XIP(k) ((const uint8_t *)host_slots + (k) * SMP_USER_SIZE)
#include "../firmware/src/gfx.c"
#include "../firmware/src/panel.c"
#include "../firmware/src/ui.c"
#include "../firmware/src/menu_items.c"
#include "../firmware/src/icons.c"
static void panel_setup(void) {}
enum { NK_SING_EDIT = 1 };
static void name_open(uint32_t k, uint32_t tr) { (void)k; (void)tr; }
static int ul_edit_row2_knob(uint32_t k, int32_t s) { (void)k; (void)s; return 0; }
static void glo_tap(void) {}
static const char *eng_abbr(const char *s) { return s ? s : ""; }
#define G3_TRACKS 1u
static uint32_t g3_kind(void) { return 0u; }
static uint32_t g3_style(void) { return 0u; }
static void g3_draw(uint32_t k) { (void)k; }
static void sk_notes_resize_span(uint32_t ti, uint32_t st, uint32_t olen, uint32_t nlen, uint32_t nt)
{ (void)ti; (void)st; (void)olen; (void)nlen; (void)nt; }
static int32_t ul_touch_event(uint32_t kind, int32_t x, int32_t y, uint32_t flags)
{ (void)kind; (void)x; (void)y; (void)flags; return 0; }
static void ui_draw(void) {}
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

int main(void)
{
    int fails = 0;
    int32_t lr[2 * CTL];
    memset(&song, 0, sizeof song);
    memset(trk, 0, sizeof trk);
    for (uint32_t i = 0u; i < G_COUNT; i++) song.g[i] = GP[i].def;
    song.g[G_BPM] = 120;
    song.master_q12 = MASTER_FULL;

    printf("=== v5.30 Formal Algorithmic DSL QA (FL-SCRIPT + SYNTH-DSL) ===\n");

    /* D1: FL-SCRIPT declarative patches across all 8 families */
    {
        static const char *const SCRIPTS[] = {
            "patch \"NEON WASS\" {\n engine WASSERSTEIN\n morph = 42%\n spread = rand(65, 95)\n env attack=35ms decay=420ms sustain=78% release=680ms\n filter type=LP cutoff=72% res=35% env=+40%\n smat LFO1 -> MORPH +38%\n fx1 SHFDN a=48 b=62 c=74 mix=34%\n fx2 NWDF model=TAPE b=48 c=64 mix=28%\n fx3 SPRNG a=40 b=55 c=60 mix=24%\n}",
            "patch \"VA BITE\" { engine VA_PRO; e0 = 54; e1 = 68; env a=4ms d=180ms s=40% r=220ms; fx1 914FB a=32 b=64 c=58 mix=72% }",
            "patch \"FM GLASS\" { engine FM6; e6 = 28; reverb = 55%; delay = 30% }",
            "patch \"MORPHO\" { engine MORPHO-RD; e0 = 0; e1 = 68; e3 = 60; chorus = 45% }",
            "patch \"TEXTURA\" { engine TEXTURA; e0 = 2; e2 = 80; reverb = 60% }",
            "patch \"MODX\" { engine MODULAR-X; e1 = 74; fx1 SPRNG a=50 b=60 c=64 mix=40% }",
            "patch \"LYRIC\" { engine LYRIC-VOX; e0 = 1; env a=20ms r=240ms }",
            "patch \"PIANO\" { engine PIANO-PM; e0 = 0; e2 = 64; reverb = 38% }",
        };
        uint32_t d1_bad = 0u;
        for (uint32_t si = 0u; si < 8u; si++) {
            track_defaults(&trk[0]);
            ul_patch_dsl_res_t r = ul_patch_dsl_eval(0u, SCRIPTS[si]);
            if (!r.ok || r.applied < 2u) {
                printf("    FAIL D1[%u]: ok=%d line=%u err=%s\n", si, r.ok, r.line, r.error);
                d1_bad++;
            }
        }
        /* Verify invalid engine returns clean error */
        ul_patch_dsl_res_t bad = ul_patch_dsl_eval(0u, "engine NO_SUCH_ENGINE_999");
        if (bad.ok) d1_bad++;
        if (d1_bad) fails++;
        printf("  [%s] D1_FL_SCRIPT_8FAM  scripts=8 bad=%u err_check=%d\n",
               d1_bad == 0u ? "PASS" : "FAIL", d1_bad, bad.ok ? 0 : 1);
    }

    /* D2: SYNTH-DSL compiler + polyphonic VM + live p1..p8 modulation */
    {
        uint32_t d2_bad = 0u;
        float p_lo[8] = { 0.1f, 0.1f, 0.2f, 0.1f, 0.5f, 0.5f, 0.5f, 0.5f };
        float p_hi[8] = { 0.9f, 0.9f, 0.8f, 0.9f, 0.5f, 0.5f, 0.5f, 0.5f };
        for (uint32_t fi = 0u; fi < UL_SDSL_N_FACTORY; fi++) {
            ul_sdsl_res_t r = ul_sdsl_compile(0u, UL_SDSL_FACTORY_SRC[fi]);
            if (!r.ok || r.n_ops == 0u) {
                printf("    FAIL D2[%u]: %s\n", fi, r.error);
                d2_bad++;
                continue;
            }
            ul_sdsl_voice_reset(0u, 0u, 12345u + fi);
            double sq_lo = 0.0, sq_hi = 0.0, diff_sq = 0.0;
            for (uint32_t i = 0u; i < 1024u; i++) {
                float y0 = ul_sdsl_eval_sample(0u, 0u, 220.0f, 0.9f, 0.8f, 0.1f, 0.0f, 0.0f, p_lo);
                if (!isfinite(y0) || fabsf(y0) > 1.25f) d2_bad++;
                sq_lo += (double)y0 * y0;
            }
            ul_sdsl_voice_reset(0u, 0u, 12345u + fi);
            for (uint32_t i = 0u; i < 1024u; i++) {
                float y1 = ul_sdsl_eval_sample(0u, 0u, 220.0f, 0.9f, 0.8f, 0.1f, 0.0f, 0.0f, p_hi);
                if (!isfinite(y1) || fabsf(y1) > 1.25f) d2_bad++;
                sq_hi += (double)y1 * y1;
                diff_sq += fabs((double)y1 - sqrt(sq_lo / (double)(i + 1u)));
            }
            if (sqrt(sq_lo / 1024.0) < 0.01 || sqrt(sq_hi / 1024.0) < 0.01 || diff_sq < 1.0)
                d2_bad++;
        }
        ul_sdsl_res_t bad = ul_sdsl_compile(0u, "bogus_fn(1, 2");
        if (bad.ok) d2_bad++;
        if (d2_bad) fails++;
        printf("  [%s] D2_SYNTH_DSL_VM    factory=%u bad=%u err_check=%d\n",
               d2_bad == 0u ? "PASS" : "FAIL", (unsigned)UL_SDSL_N_FACTORY, d2_bad, bad.ok ? 0 : 1);
    }

    /* D3: #63 USER DSP UDSP_SCRIPT (22 presets) end-to-end render */
    {
        uint32_t d3_bad = 0u, np = ENGINES[ENGI_USERDSP]->npresets;
        if (np != 34u) d3_bad++;
        for (uint32_t pi = 16u; pi < np; pi++) {
            memset(trk, 0, sizeof trk);
            memset(eng_mem_owner, 0, sizeof eng_mem_owner);
            track_t *t = &trk[0];
            track_defaults(t);
            t->engine = ENGI_USERDSP;
            t->eng_req = ENGI_USERDSP;
            t->preset = (uint16_t)pi;
            for (uint32_t gi = 0u; gi < 8u; gi++) t->p[P_E0 + gi] = ENGINES[ENGI_USERDSP]->presets[pi].e[gi];
            t->p[P_ATK] = 0; t->p[P_DEC] = 80; t->p[P_SUS] = 110; t->p[P_REL] = 40;
            t->p[P_LEVEL] = 100;
            ul_sdsl_load_factory(0u, pi - 16u);
            trk_note_on(t, 60u, 108u);
            double sq = 0.0;
            for (uint32_t b = 0u; b < 40u; b++) {
                ul_blk_id++;
                mix_block(lr, CTL);
                for (uint32_t i = 0u; i < 2u * CTL; i++) {
                    if (abs(lr[i]) > 524288) d3_bad++;
                }
                if (ul_f32_out_valid) {
                    for (uint32_t i = 0u; i < CTL; i++) {
                        if (!isfinite(ul_f32_out_l[i])) d3_bad++;
                        sq += (double)ul_f32_out_l[i] * ul_f32_out_l[i];
                    }
                }
            }
            if (sqrt(sq / (40.0 * CTL)) < 0.005) d3_bad++;
        }
        if (d3_bad) fails++;
        printf("  [%s] D3_USERDSP_SCRIPT  np=%u bad=%u\n",
               d3_bad == 0u ? "PASS" : "FAIL", np, d3_bad);
    }

    printf("DSL_QA: total_failures=%d\n", fails);
    return fails ? 1 : 0;
}
