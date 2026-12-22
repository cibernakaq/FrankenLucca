/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * v5.31 CROSS-MORPH QA:
 *   1. Tests same-engine (#51 -> #51) and cross-engine (#51 PHYS 2 -> #37 RINGS,
 *      #7 TONEWHEEL -> #10 DRUM) morphing across all 4 modes:
 *      EQ-POWER, SPEC-BAND, WASSER-OT, CROSS-VOC.
 *   2. Verifies zero NaN/Inf, zero clipping, active audio output, and zero MIDI mirror recursion.
 *   3. Verifies PING-PONG A<->B and NOTE_ABA oscillate away from A and return cleanly toward A.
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
#define FELUCCA_VERSION "v5.31"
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

static void reset_pair(uint32_t eng_a, uint32_t p_a, uint32_t eng_b, uint32_t p_b)
{
    memset(&song, 0, sizeof song);
    for (uint32_t i = 0u; i < G_COUNT; i++) song.g[i] = GP[i].def;
    song.g[G_BPM] = 120;
    song.master_q12 = MASTER_FULL;
    memset(trk, 0, sizeof trk);
    memset(eng_mem_owner, 0, sizeof eng_mem_owner);
    memset(&ul_xmorph, 0, sizeof ul_xmorph);

    track_defaults(&trk[0]);
    set_engine_of(&trk[0], eng_a);
    apply_preset_to(&trk[0], p_a);
    trk[0].engine = trk[0].eng_req;
    trk[0].p[P_LEVEL] = 100;
    trk[0].p[P_SUS] = 110;
    trk[0].p[P_REL] = 48;

    track_defaults(&trk[1]);
    set_engine_of(&trk[1], eng_b);
    apply_preset_to(&trk[1], p_b);
    trk[1].engine = trk[1].eng_req;
    trk[1].p[P_LEVEL] = 100;
    trk[1].p[P_SUS] = 110;
    trk[1].p[P_REL] = 48;
    parts_set_off(1u, 0);
}

int main(void)
{
    int fails = 0;
    int32_t lr[2 * CTL];
    static const char *MODE_NAMES[4] = { "EQ-POWER", "SPEC-BAND", "WASSER-OT", "CROSS-VOC" };

    printf("=== CROSS-MORPH QA (v5.31) ===\n");

    /* C1: All 4 modes on cross-engine pair (#51 PHYS 2 -> #37 RINGS) */
    for (uint32_t mode = 0u; mode < 4u; mode++) {
        reset_pair(51u, 0u, 37u, 0u);
        ul_xmorph_configure(1u, 0u, 1u, (uint8_t)mode, UL_XM_TRAJ_MANUAL, 1u, 64u, 64u, 127u);
        mix_block(lr, CTL);
        trk_note_on(&trk[0], 60u, 108u);
        uint32_t bad = 0u;
        float e_sq = 0.0f, pk = 0.0f;
        for (uint32_t b = 0u; b < 240u; b++) {
            ul_blk_id++;
            mix_block(lr, CTL);
            for (uint32_t i = 0u; i < CTL; i++) {
                float fl = ul_f32_out_valid ? ul_f32_out_l[i] : (float)lr[2u * i] * (1.0f / 32768.0f);
                float fr = ul_f32_out_valid ? ul_f32_out_r[i] : (float)lr[2u * i + 1u] * (1.0f / 32768.0f);
                if (!isfinite(fl) || !isfinite(fr)) bad++;
                float a = fabsf(fl) > fabsf(fr) ? fabsf(fl) : fabsf(fr);
                if (a > pk) pk = a;
                e_sq += 0.5f * (fl * fl + fr * fr);
            }
        }
        trk_note_off(&trk[0], 60u);
        float rms = sqrtf(e_sq / (240.0f * (float)CTL));
        int ok = (bad == 0u && rms > 0.004f && pk <= 1.5f && ul_xmorph.in_mirror == 0u);
        if (!ok) fails++;
        printf("  [%s] CM_MODE_%s (#51->#37) rms=%.4f pk=%.3f bad=%u\n",
               ok ? "PASS" : "FAIL", MODE_NAMES[mode], rms, pk, bad);
    }

    /* C2: Cross-engine #7 TONEWHEEL -> #10 DRUM with WASSER-OT + PING-PONG return-to-A */
    {
        reset_pair(7u, 0u, 10u, 0u);
        ul_xmorph_configure(1u, 0u, 1u, UL_XM_MODE_WASSEROT, UL_XM_TRAJ_PINGPONG, 1u, 0u, 92u, 127u);
        mix_block(lr, CTL);
        trk_note_on(&trk[0], 57u, 108u);
        float max_pos = 0.0f, end_pos = 1.0f;
        uint32_t bad = 0u;
        for (uint32_t b = 0u; b < 1400u; b++) {
            ul_blk_id++;
            mix_block(lr, CTL);
            if (ul_xmorph.cur_pos > max_pos) max_pos = ul_xmorph.cur_pos;
            if (b > 950u && ul_xmorph.cur_pos < end_pos) end_pos = ul_xmorph.cur_pos;
            for (uint32_t i = 0u; i < CTL; i++) {
                float fl = ul_f32_out_valid ? ul_f32_out_l[i] : 0.0f;
                if (!isfinite(fl)) bad++;
            }
        }
        int ok = (bad == 0u && max_pos > 0.70f && end_pos < 0.35f);
        if (!ok) fails++;
        printf("  [%s] CM_PINGPONG (#7->#10) max_pos=%.2f min_return=%.2f bad=%u\n",
               ok ? "PASS" : "FAIL", max_pos, end_pos, bad);
    }

    /* C3: NOTE_ABA one-shot returns cleanly to A (cur_pos -> ~0) */
    {
        reset_pair(51u, 0u, 37u, 0u);
        ul_xmorph_configure(1u, 0u, 1u, UL_XM_MODE_SPECBAND, UL_XM_TRAJ_NOTE_ABA, 1u, 0u, 110u, 127u);
        mix_block(lr, CTL);
        trk_note_on(&trk[0], 64u, 108u);
        float peak_p = 0.0f;
        for (uint32_t b = 0u; b < 900u; b++) {
            ul_blk_id++;
            mix_block(lr, CTL);
            if (ul_xmorph.cur_pos > peak_p) peak_p = ul_xmorph.cur_pos;
        }
        int ok = (peak_p > 0.70f && ul_xmorph.cur_pos < 0.15f);
        if (!ok) fails++;
        printf("  [%s] CM_NOTE_ABA peak=%.2f end=%.2f\n",
               ok ? "PASS" : "FAIL", peak_p, ul_xmorph.cur_pos);
    }

    /* C4: Same-engine (#51 -> #51) EQ-POWER check */
    {
        reset_pair(51u, 0u, 51u, 2u);
        ul_xmorph_configure(1u, 0u, 1u, UL_XM_MODE_EQPOWER, UL_XM_TRAJ_MANUAL, 1u, 64u, 64u, 127u);
        mix_block(lr, CTL);
        trk_note_on(&trk[0], 52u, 108u);
        uint32_t bad = 0u;
        float e_sq = 0.0f;
        for (uint32_t b = 0u; b < 180u; b++) {
            ul_blk_id++;
            mix_block(lr, CTL);
            for (uint32_t i = 0u; i < CTL; i++) {
                float fl = ul_f32_out_valid ? ul_f32_out_l[i] : 0.0f;
                if (!isfinite(fl)) bad++;
                e_sq += fl * fl;
            }
        }
        float rms = sqrtf(e_sq / (180.0f * (float)CTL));
        int ok = (bad == 0u && rms > 0.004f);
        if (!ok) fails++;
        printf("  [%s] CM_SAME_ENG (#51->#51) rms=%.4f bad=%u\n",
               ok ? "PASS" : "FAIL", rms, bad);
    }

    printf("CROSS_MORPH_QA: total_failures=%d\n", fails);
    return fails ? 1 : 0;
}
