/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * v5.32 QA: 77 microtonal scales, 72-degree Scala .scl import, Sethares timbre-scale coupling
 * in #90 ADDITIVE-64, #58 IT_SPFRZ Spectral Freeze & Blur insert, and +10 Xenharmonic presets.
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
#define FELUCCA_VERSION "v5.32"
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
static uint32_t host_slots[3u * 0x14000u / 4u];
#define SMP_USER_XIP(k) ((const uint8_t *)host_slots + (k) * SMP_USER_SIZE)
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

static void init_song(void)
{
    memset(&song, 0, sizeof song);
    for (uint32_t i = 0u; i < G_COUNT; i++) song.g[i] = GP[i].def;
    song.g[G_BPM] = 120;
    song.master_q12 = MASTER_FULL;
    memset(trk, 0, sizeof trk);
    memset(eng_mem_owner, 0, sizeof eng_mem_owner);
    memset(ts_cfg.trk, 0, sizeof ts_cfg.trk);
    memset(ul_add64_sethares, 0, sizeof ul_add64_sethares);
}

int main(void)
{
    int fails = 0;
    printf("=== v5.32 MICROTONAL, SETHARES, IT_SPFRZ & XENHARMONIC QA ===\n");

    /* M1: 77 built-in microtonal scales incl. CARLOS-A/B/G & 72EDO */
    {
        int ok = (TS_MICRO_COUNT == 77u &&
                  strcmp(TS_MICRO_NAMES[73], "CARLOS-A") == 0 &&
                  strcmp(TS_MICRO_NAMES[74], "CARLOS-B") == 0 &&
                  strcmp(TS_MICRO_NAMES[75], "CARLOS-G") == 0 &&
                  strcmp(TS_MICRO_NAMES[76], "72EDO") == 0 &&
                  TS_MICRO_SCALE[76].count == 72u &&
                  TS_MICRO_SCALE[76].pitch[72] == 120000);
        if (!ok) fails++;
        printf("  [%s] M1_SCALES_77 count=%u last=%s\n", ok ? "PASS" : "FAIL", (unsigned)TS_MICRO_COUNT, TS_MICRO_NAMES[76]);
    }

    /* M2: External 72-EDO Scala (.scl) import with UL_SCALA_MAX_DEG == 72 */
    {
        char scl[2048];
        int off = snprintf(scl, sizeof scl, "! 72-EDO\n72-EDO\n72\n");
        for (int k = 1; k <= 72; k++)
            off += snprintf(scl + off, sizeof scl - (size_t)off, "%.3f\n", 1200.0 * k / 72.0);
        uint8_t slot = 0u;
        int rc = ul_scala_import_dedup((const uint8_t *)scl, (uint32_t)off, "72edo.scl", &slot);
        int ok = (UL_SCALA_MAX_DEG >= 72u && rc >= 0 && ul_scala_bank[slot].count == 72u);
        if (!ok) fails++;
        printf("  [%s] M2_SCALA_72DEG max_deg=%u rc=%d deg=%u\n", ok ? "PASS" : "FAIL", (unsigned)UL_SCALA_MAX_DEG, rc, (unsigned)ul_scala_bank[slot].count);
    }

    /* M3: Sethares timbre-scale coupling under Bohlen-Pierce (BP-ET, period 3:1 = 1901.96c) */
    {
        init_song();
        uint32_t bp_idx = 0u;
        for (uint32_t k = 0u; k < TS_MICRO_COUNT; k++)
            if (strcmp(TS_MICRO_NAMES[k], "BP-ET") == 0) { bp_idx = k + 1u; break; }
        ts_cfg.trk[0].micro_scl = (uint8_t)bp_idx;
        track_t *t = &trk[0];
        track_defaults(t);
        set_engine_of(t, ENGI_ADDITIVE64);
        t->engine = t->eng_req;
        t->p[P_E0] = 0; t->p[P_E3] = 0; t->p[P_E5] = 64; /* zero stretch/warp */
        add64_mem_t *mem = (add64_mem_t *)ENG_MEM(0);
        ul_add64_set_sethares(0u, 0u);
        add64_build_partials(&mem->v[0], t, 220.0f);
        float p2_off = mem->v[0].inc[1] / mem->v[0].inc[0];
        ul_add64_set_sethares(0u, 1u);
        add64_build_partials(&mem->v[0], t, 220.0f);
        float p2_on = mem->v[0].inc[1] / mem->v[0].inc[0];
        int ok = (bp_idx > 0u && fabsf(p2_off - 2.0f) < 0.02f && fabsf(p2_on - 3.0f) < 0.05f);
        if (!ok) fails++;
        printf("  [%s] M3_SETHARES_BP ratio_off=%.3f ratio_on=%.3f (target 3.000)\n",
               ok ? "PASS" : "FAIL", p2_off, p2_on);
    }

    /* M4: #58 IT_SPFRZ Spectral Freeze & Blur insert FX */
    {
        memset(ul_spfrz_pool, 0, sizeof ul_spfrz_pool);
        int32_t b[CTL], sw = 32768;
        float e_live = 0.0f, e_hold = 0.0f;
        uint32_t bad = 0u;
        /* Feed 440 Hz tone while FREZ=20 (capture) */
        float ph = 0.0f;
        for (uint32_t blk = 0u; blk < 120u; blk++) {
            for (uint32_t i = 0u; i < CTL; i++) {
                ph += 440.0f / (float)FS;
                if (ph >= 1.0f) ph -= 1.0f;
                b[i] = (int32_t)(sinf(6.2831853f * ph) * 18000.0f);
            }
            ul_spfrz_process(0u, b, CTL, 20, 64, 64, &sw, 32768, 256);
            for (uint32_t i = 0u; i < CTL; i++) {
                if (abs(b[i]) > 32767) bad++;
                if (blk >= 80u) e_live += (float)b[i] * (float)b[i];
            }
        }
        /* Engage freeze (FREZ=120) and feed silence -> must hold spectral energy! */
        for (uint32_t blk = 0u; blk < 120u; blk++) {
            memset(b, 0, sizeof b);
            ul_spfrz_process(0u, b, CTL, 120, 96, 76, &sw, 32768, 256);
            for (uint32_t i = 0u; i < CTL; i++) {
                if (abs(b[i]) > 32767) bad++;
                if (blk >= 40u) e_hold += (float)b[i] * (float)b[i];
            }
        }
        float rms_live = sqrtf(e_live / (40.0f * (float)CTL)) / 32768.0f;
        float rms_hold = sqrtf(e_hold / (80.0f * (float)CTL)) / 32768.0f;
        int ok = (IT_SPFRZ == 58 && IT_N == 60 && bad == 0u && rms_live > 0.01f && rms_hold > 0.008f);
        if (!ok) fails++;
        printf("  [%s] M4_IT_SPFRZ idx=%d/%d rms_live=%.4f rms_hold=%.4f bad=%u\n",
               ok ? "PASS" : "FAIL", (int)IT_SPFRZ, (int)IT_N, rms_live, rms_hold, bad);
    }

    /* M5: +10 new Xenharmonic presets render cleanly & ADD64 24..27 auto-arm Sethares */
    {
        struct { uint32_t eng, start, cnt; } grp[4] = {
            { ENGI_ADDITIVE64, 24u, 4u },
            { ENGI_WASSERSTEIN, 24u, 2u },
            { ENGI_PLATE_2D, 44u, 2u },
            { ENGI_PORT_HAM, 24u, 2u },
        };
        uint32_t bad = 0u;
        int32_t lr[2 * CTL];
        for (uint32_t g = 0u; g < 4u; g++) {
            const engine_t *e = ENGINES[grp[g].eng];
            for (uint32_t k = 0u; k < grp[g].cnt; k++) {
                uint32_t orig_pi = grp[g].start + k, ai = orig_pi;
                for (uint32_t q = 0u; q < e->npresets; q++) if (preset_orig(e, q) == orig_pi) { ai = q; break; }
                init_song();
                track_t *t = &trk[0];
                track_defaults(t);
                set_engine_of(t, grp[g].eng);
                apply_preset_to(t, ai);
                t->engine = t->eng_req;
                t->p[P_LEVEL] = 100;
                if (grp[g].eng == ENGI_ADDITIVE64 && !ul_add64_sethares[0]) bad++;
                mix_block(lr, CTL);
                trk_note_on(t, 60u, 108u);
                float e_sq = 0.0f;
                for (uint32_t b = 0u; b < 80u; b++) {
                    ul_blk_id++;
                    mix_block(lr, CTL);
                    for (uint32_t i = 0u; i < CTL; i++) {
                        float s = ul_f32_out_valid ? (0.5f * (ul_f32_out_l[i] + ul_f32_out_r[i]))
                                                   : ((float)lr[2u * i] * (1.0f / 32768.0f));
                        if (!isfinite(s) || fabsf(s) > 2.0f) bad++;
                        e_sq += s * s;
                    }
                }
                if (e_sq < 1e-4f) bad++;
            }
        }
        if (bad) fails++;
        printf("  [%s] M5_XENHARMONIC_10_PRESETS bad=%u\n", bad == 0u ? "PASS" : "FAIL", bad);
    }

    printf("MICROTONAL_SETHARES_SPFRZ_QA: total_failures=%d\n", fails);
    return fails ? 1 : 0;
}
