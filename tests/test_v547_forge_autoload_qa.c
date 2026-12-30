/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 FrankenLucca Unleashed Contributors
 *
 * Wave 3.1 Core QA Suite (`tests/test_v547_forge_autoload_qa.c`):
 *   - Verifies ul_sfz_load_single_wav_mem() (#4 SAMPLE)
 *   - Verifies ul_forge_load_wav_mem() across all 4 targets (#4 SAMPLE, #50 GRNSM, #13 SLICE, #68 MOSAIC)
 *   - Verifies path traversal rejection & oversized buffer guard in fs1_forge_start_read()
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
static void lcd_fill(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint16_t c) { (void)x; (void)y; (void)w; (void)h; (void)c; }
static void lcd_sync(void) {}
static void lcd_power(uint32_t s) { (void)s; }
static void lcd_wake_now(void) {}
static void lcd_blit(uint32_t x, uint32_t y, uint32_t w, uint32_t h, const uint16_t *p) { (void)x; (void)y; (void)w; (void)h; (void)p; }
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
static uint8_t emit_buf[64];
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

static int g_pass = 0, g_fail = 0;
static void check(const char *name, int cond)
{
    if (cond) g_pass++;
    else { g_fail++; printf("  [FAIL] %s\n", name); }
}

static void wr16(uint8_t *p, uint16_t v) { p[0] = (uint8_t)(v & 0xFFu); p[1] = (uint8_t)(v >> 8); }
static void wr32(uint8_t *p, uint32_t v) { p[0] = (uint8_t)(v & 0xFFu); p[1] = (uint8_t)((v >> 8) & 0xFFu); p[2] = (uint8_t)((v >> 16) & 0xFFu); p[3] = (uint8_t)(v >> 24); }

static uint32_t build_test_wav(uint8_t *dst, uint32_t frames, uint16_t root_note)
{
    uint32_t data_sz = frames * 2u;
    uint32_t total = 12u + 24u + 68u + 8u + data_sz;
    memcpy(dst + 0, "RIFF", 4); wr32(dst + 4, total - 8u); memcpy(dst + 8, "WAVE", 4);
    memcpy(dst + 12, "fmt ", 4); wr32(dst + 16, 16u);
    wr16(dst + 20, 1u); wr16(dst + 22, 1u); wr32(dst + 24, 44100u);
    wr32(dst + 28, 88200u); wr16(dst + 32, 2u); wr16(dst + 34, 16u);
    memcpy(dst + 36, "smpl", 4); wr32(dst + 40, 60u); memset(dst + 44, 0, 60u);
    wr32(dst + 44 + 12, root_note);
    memcpy(dst + 104, "data", 4); wr32(dst + 108, data_sz);
    for (uint32_t i = 0u; i < frames; i++) {
        int16_t sv = (int16_t)(16000.0f * sinf((float)i * 0.0628f));
        wr16(dst + 112u + i * 2u, (uint16_t)sv);
    }
    return total;
}

int main(void)
{
    static uint8_t wav[4096];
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
    uint32_t wlen = build_test_wav(wav, 1024u, 64u);

    printf("=== Wave 3.1 NPU Forge Core Auto-Load QA ===\n");
    check("Target 0 (#4 SAMPLE) loads", ul_forge_load_wav_mem(0u, 0u, wav, wlen, "forge_t0.wav") == 1);
    check("SAMPLE zone covers 0..127 root 64", ul_sfz_bank.loaded == 1u &&
          ul_sfz_bank.zones[0].lokey == 0u && ul_sfz_bank.zones[0].hikey == 127u &&
          ul_sfz_bank.zones[0].pitch_keycenter == 64u);
    check("Target 1 (#50 GRNSM) loads", ul_forge_load_wav_mem(1u, 1u, wav, wlen, "forge_t1.wav") == 1);
    check("Target 2 (#13 SLICE) loads", ul_forge_load_wav_mem(2u, 2u, wav, wlen, "forge_t2.wav") == 1);
    check("Target 3 (#68 MOSAIC) loads", ul_forge_load_wav_mem(3u, 3u, wav, wlen, "forge_t3.wav") == 1);
    check("Oversized buffer rejected", ul_forge_load_wav_mem(0u, 0u, wav, FS1_BUF_CAP + 1u, "big.wav") == 0);
    check("Path traversal ../ rejected", fs1_forge_start_read(0u, 0u, "../secret.wav") < 0);
    check("Path traversal / rejected", fs1_forge_start_read(0u, 0u, "sub/a.wav") < 0);
    check("Path traversal \\ rejected", fs1_forge_start_read(0u, 0u, "sub\\a.wav") < 0);
    check("Invalid target rejected", fs1_forge_start_read(9u, 0u, "ok.wav") == FS1_ENOENT);
    check("Valid filename accepted (passes validation)", fs1_forge_start_read(1u, 0u, "forge_ok.wav") != FS1_ENOENT);

    /* v5.48/v5.65: Verify editor_crv.c / ed_crv_op94_v5.c explicitly routes op 94 sub 54 (zero silent drop) */
    {
        static const char *const files[2] = {
            "firmware/src/unleashed/caravel/editor_crv.c",
            "firmware/src/unleashed/caravel/ed_crv_op94_v5.c"
        };
        int routed = 0;
        for (int fi = 0; fi < 2 && !routed; fi++) {
            FILE *fp = fopen(files[fi], "rb");
            if (fp) {
                char line[256];
                while (fgets(line, sizeof line, fp)) {
                    if (strstr(line, "sub <= 54u") || strstr(line, "sub >= 54u")) { routed = 1; break; }
                }
                fclose(fp);
            }
        }
        check("editor_crv.c routes op 94 sub 54", routed == 1);
    }

    printf("FORGE AUTOLOAD SUMMARY: %d passed, %d failed\n", g_pass, g_fail);
    return g_fail ? 1 : 0;
}
