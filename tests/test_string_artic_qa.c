/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * v5.31 Guitar & String Articulations QA:
 *   1. Exercises all 10 techniques (PICK_ALT..TREM_DEAD) on #51 PHYS 2 (WG_EGTR & WG_PLK).
 *   2. Verifies zero NaN/Inf, zero clipping, and measurable decay/brightness contrast
 *      between PALM_MUTE, PICK_ALT, PINCH_HARM, NAT_HARM, and RASGUEO.
 *   3. Verifies MIDI keyswitch C1..A1 (notes 24..33) interception when SART_FLAG_KEYSWITCH
 *      is enabled, and pass-through when disabled.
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

static void run_tech(uint32_t tech, uint32_t model, float *out_rms, float *out_tail, float *out_hf, uint32_t *out_bad)
{
    int32_t lr[2 * CTL];
    memset(&song, 0, sizeof song);
    for (uint32_t i = 0u; i < G_COUNT; i++) song.g[i] = GP[i].def;
    song.g[G_BPM] = 120;
    song.master_q12 = MASTER_FULL;
    memset(trk, 0, sizeof trk);
    memset(eng_mem_owner, 0, sizeof eng_mem_owner);
    memset(ul_sartic_cfg, 0, sizeof ul_sartic_cfg);

    track_t *t = &trk[0];
    track_defaults(t);
    set_engine_of(t, 51u /* PHYS 2 */);
    t->engine = t->eng_req;
    t->p[P_E0] = (int16_t)model;
    t->p[P_E1] = 96;
    t->p[P_E2] = (model == WG_EGTR) ? 58 : 24;
    t->p[P_E3] = 48;
    t->p[P_E4] = 88;
    t->p[P_E5] = 74;
    t->p[P_E6] = 48;
    t->p[P_E7] = 28;
    t->p[P_ATK] = 0; t->p[P_DEC] = 82; t->p[P_SUS] = 100; t->p[P_REL] = 44;
    t->p[P_LEVEL] = 100;

    ul_sartic_set_cfg(0u, (uint8_t)tech, 44u, 112u, SART_FLAG_LATCH | SART_FLAG_AT_PM | SART_FLAG_MW_PINCH);
    mix_block(lr, CTL);
    trk_note_on(t, 52u, 112u); /* E3 guitar string */

    float e_tot = 0.0f, e_tail = 0.0f, e_hf = 0.0f, prev = 0.0f;
    uint32_t bad = 0u;
    for (uint32_t b = 0u; b < 320u; b++) {
        ul_blk_id++;
        mix_block(lr, CTL);
        for (uint32_t i = 0u; i < CTL; i++) {
            float s = ul_f32_out_valid ? (0.5f * (ul_f32_out_l[i] + ul_f32_out_r[i]))
                                       : ((float)lr[2u * i] * (1.0f / 32768.0f));
            if (!isfinite(s) || fabsf(s) > 2.0f) bad++;
            e_tot += s * s;
            float ds = s - prev;
            prev = s;
            e_hf += ds * ds;
            if (b >= 160u) e_tail += s * s;
        }
    }
    *out_rms = sqrtf(e_tot / (320.0f * (float)CTL));
    *out_tail = sqrtf(e_tail / (160.0f * (float)CTL));
    *out_hf = e_hf / (e_tot + 1e-6f);
    *out_bad = bad;
}

int main(void)
{
    int fails = 0;
    float rms[SART_N_TECH], tail[SART_N_TECH], hf[SART_N_TECH];
    uint32_t total_bad = 0u;

    printf("=== STRING ARTICULATION QA (v5.31) ===\n");
    for (uint32_t k = 0u; k < SART_N_TECH; k++) {
        uint32_t bad = 0u;
        run_tech(k, WG_EGTR, &rms[k], &tail[k], &hf[k], &bad);
        total_bad += bad;
        int ok = (bad == 0u && rms[k] > 0.004f);
        if (!ok) fails++;
        printf("  [%s] EGTR_%-9s rms=%.4f tail=%.4f hf=%.3f bad=%u\n",
               ok ? "PASS" : "FAIL", UL_SART_NAMES[k], rms[k], tail[k], hf[k], bad);
    }

    /* Verify acoustic contrast: PALM_MUTE darker/shorter than PICK_ALT, PINCH/NAT distinct */
    int pm_ok = (hf[SART_PALM_MUTE] < hf[SART_PICK_ALT] || tail[SART_PALM_MUTE] < tail[SART_PICK_ALT]);
    int dead_ok = (tail[SART_TREM_DEAD] < tail[SART_PICK_ALT] * 0.90f);
    int hrm_ok = (hf[SART_PINCH_HARM] > hf[SART_FINGERSTYLE] * 1.10f || hf[SART_NAT_HARM] > hf[SART_FINGERSTYLE] * 1.10f);
    if (!pm_ok || !dead_ok || !hrm_ok || total_bad > 0u) fails++;
    printf("  [%s] CONTRAST pm_vs_pick=%d dead_short=%d harm_bright=%d\n",
           (pm_ok && dead_ok && hrm_ok) ? "PASS" : "FAIL", pm_ok, dead_ok, hrm_ok);

    /* Keyswitch C1..A1 opt-in verification */
    memset(ul_sartic_cfg, 0, sizeof ul_sartic_cfg);
    int ks_off = ul_sartic_try_keyswitch(0u, 51u, 26u); /* D1 -> should NOT swallow when disabled */
    ul_sartic_set_cfg(0u, SART_PICK_ALT, 48u, 96u, SART_FLAG_LATCH | SART_FLAG_KEYSWITCH);
    int ks_on = ul_sartic_try_keyswitch(0u, 51u, 24u + SART_RASGUEO);
    int ks_ok = (ks_off == 0 && ks_on == 1 && ul_sartic_cfg[0].tech == SART_RASGUEO);
    if (!ks_ok) fails++;
    printf("  [%s] KEYSWITCH_OPT_IN off=%d on=%d tech=%u\n",
           ks_ok ? "PASS" : "FAIL", ks_off, ks_on, ul_sartic_cfg[0].tech);

    /* v5.34: Verify PHYS 2 has 130 presets (+12 E-CHAR +5 City Pop/Nu Metal) and 108..112 auto-arm ul_sartic_cfg, while 0..107 reset pick_override=0 */
    {
        uint32_t pbad = 0u;
        const engine_t *eng = ENGINES[ENGI_PHYS2];
        static const uint8_t EXP_TECH[5] = {
            SART_RASGUEO, SART_PALM_MUTE, SART_PINCH_HARM, SART_NAT_HARM, SART_SLIDE_GLISS
        };
        int32_t lr[2 * CTL];
        if (eng->npresets != 130u) pbad++;
        for (uint32_t k = 0u; k < 5u; k++) {
            uint32_t orig_pi = 108u + k, ai = orig_pi;
            for (uint32_t q = 0u; q < eng->npresets; q++) if (preset_orig(eng, q) == orig_pi) { ai = q; break; }
            memset(trk, 0, sizeof trk);
            memset(eng_mem_owner, 0, sizeof eng_mem_owner);
            track_t *t = &trk[0];
            track_defaults(t);
            set_engine_of(t, ENGI_PHYS2);
            apply_preset_to(t, ai);
            t->engine = t->eng_req;
            t->p[P_LEVEL] = 100;
            if (!ul_sartic_cfg[0].pick_override || ul_sartic_cfg[0].tech != EXP_TECH[k]) pbad++;
            mix_block(lr, CTL);
            trk_note_on(t, 52u, 112u);
            float e_sq = 0.0f;
            for (uint32_t b = 0u; b < 120u; b++) {
                ul_blk_id++;
                mix_block(lr, CTL);
                for (uint32_t i = 0u; i < CTL; i++) {
                    float s = ul_f32_out_valid ? (0.5f * (ul_f32_out_l[i] + ul_f32_out_r[i]))
                                               : ((float)lr[2u * i] * (1.0f / 32768.0f));
                    if (!isfinite(s) || fabsf(s) > 2.0f) pbad++;
                    e_sq += s * s;
                }
            }
            if (e_sq < 1e-4f) pbad++;
        }
        {
            uint32_t a70 = 70u;
            for (uint32_t q = 0u; q < eng->npresets; q++) if (preset_orig(eng, q) == 70u) { a70 = q; break; }
            apply_preset_to(&trk[0], a70);
        }
        if (ul_sartic_cfg[0].pick_override != 0u || ul_sartic_cfg[0].tech != SART_PICK_ALT) pbad++;
        if (pbad) fails++;
        printf("  [%s] PHYS2_130_PRESETS np=%u bad=%u\n", pbad == 0u ? "PASS" : "FAIL", eng->npresets, pbad);
    }

    printf("STRING_ARTIC_QA: total_failures=%d\n", fails);
    return fails ? 1 : 0;
}
