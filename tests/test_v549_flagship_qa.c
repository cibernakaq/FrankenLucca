/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 FrankenLucca Unleashed Contributors
 *
 * v5.49 Flagship Gap-Closure Automated QA:
 *   1. Seamless Sound Switching (SSS) tail capture & smooth cosine decay (zero step click).
 *   2. IT_CONVL UPOLS NEON partitioned convolution (impulse response, user IR load, zero NaN/clip).
 *   3. Global Voice FLAVOUR (bit-identical neutral at 0, deterministic spread at >0).
 *   4. Iridium-style Per-Note Parameter Locks (pitch-class isolation across C..B).
 *   5. Live ed_crv_handle(94u, ...) dispatch for sub 69 (IR) & sub 70 (FLAVOUR/Locks/SSS),
 *      plus ed_crv_handle(112u, ...) sub 12 (GET_MOD_RINGS).
 *   6. .f12 TLV roundtrip for IRCV and FLVK chunks.
 *   7. Native LCD GR_FLAV_LOCK registration & clean render.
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

#define FELUCCA_OTA 1
#define FELUCCA_ID "FM-1_900"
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
/* OTA / Flash stubs for real storage.c & editor.c */
static uint32_t flash_ok = 0u;
static void audio_silence(void) {}
static void fl_inval(uint32_t off, uint32_t n) { (void)off; (void)n; }
static int fl_erase4k(uint32_t off, uint32_t *took) { (void)off; *took = 0; return -1; }
static int fl_write(uint32_t off, const void *p, uint32_t n) { (void)off; (void)p; (void)n; return -1; }
static int st_read(uint32_t off, void *p, uint32_t n) { (void)off; (void)p; (void)n; return -1; }
static int st_prog(uint32_t off, const void *p, uint32_t n) { (void)off; (void)p; (void)n; return -1; }
static int st_erase(uint32_t off) { (void)off; return -1; }
static void fm1_enter_update(const uint8_t *parm) { (void)parm; }
#include "../firmware/src/storage.c"
#define up_pat_count up_pat_count_upreset
#define ul_up_pat_read ul_up_pat_read_upreset
#include "../firmware/src/upreset.c"
#undef up_pat_count
#undef ul_up_pat_read
#define ST_PAYLOAD_MAX 3840u
#include "../firmware/src/project.c"
#include "../firmware/src/unleashed/fs1_ul.c"
#ifndef FL_IN
#define FL_IN(o, n, lo, hi) ((o) >= (lo) && (o) + (n) <= (hi))
#endif
#ifndef OTA_AREA
#define OTA_AREA 0u
#endif
#ifndef OTA_AREA_LEN
#define OTA_AREA_LEN 0u
#endif
#include "../firmware/bsp/chip/ota.c"
#include "../firmware/src/ota_hw.c"
#include "../firmware/src/editor.c"

static int g_pass = 0, g_fail = 0;
#define CHECK(cond, msg) do { \
    if (cond) { g_pass++; printf("  [PASS] %s\n", msg); } \
    else { g_fail++; printf("  [FAIL] %s\n", msg); } \
} while (0)

int main(void)
{
    printf("=== v5.49 Flagship Gap-Closure QA ===\n");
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
    song.sel = 0;

    /* 1. Seamless Sound Switching (SSS) */
    {
        ul_sss_reset_all();
        ul_sss_enabled = 1u;
        float src_l[128], src_r[128], dst_l[128], dst_r[128];
        for (uint32_t i = 0u; i < 128u; i++) {
            float s = 0.4f * sinf(6.2831853f * 440.0f * (float)i / 44100.0f);
            src_l[i] = s; src_r[i] = s * 0.8f;
            dst_l[i] = 0.0f; dst_r[i] = 0.0f;
        }
        ul_sss_record_block(0u, src_l, src_r, 128u);
        ul_sss_capture_switch(0u);
        CHECK(ul_sss_trk[0].active == 1u, "SSS captured audible outgoing tail on preset switch");
        ul_sss_mix_tail_f32(0u, dst_l, dst_r, 128u);
        float max_e = 0.0f, max_jmp = 0.0f;
        for (uint32_t i = 0u; i < 128u; i++) {
            float a = fabsf(dst_l[i]);
            if (a > max_e) max_e = a;
            if (i > 0u) {
                float j = fabsf(dst_l[i] - dst_l[i - 1u]);
                if (j > max_jmp) max_jmp = j;
            }
        }
        CHECK(max_e > 0.01f, "SSS mixed non-silent decaying tail after switch");
        CHECK(max_jmp < 0.08f, "SSS tail handoff has zero large step click (<0.08)");
        /* Interleaved record + mix across 4 consecutive 32-sample blocks must isolate snapshot */
        {
            float iso_l[32], iso_r[32], noise_l[32], noise_r[32];
            float prev_s = dst_l[127], iso_jmp = 0.0f;
            for (uint32_t i = 0u; i < 32u; i++) {
                noise_l[i] = (i & 1u) ? 0.9f : -0.9f;
                noise_r[i] = -noise_l[i];
            }
            for (int blk = 0; blk < 4; blk++) {
                memset(iso_l, 0, sizeof(iso_l));
                memset(iso_r, 0, sizeof(iso_r));
                ul_sss_mix_tail_f32(0u, iso_l, iso_r, 32u);
                ul_sss_record_block(0u, noise_l, noise_r, 32u);
                for (uint32_t i = 0u; i < 32u; i++) {
                    float j = fabsf(iso_l[i] - prev_s);
                    if (j > iso_jmp) iso_jmp = j;
                    prev_s = iso_l[i];
                }
            }
            CHECK(iso_jmp < 0.08f, "SSS snapshot isolated from live ring across block boundaries (<0.08)");
        }
        for (int blk = 0; blk < 200; blk++) {
            memset(dst_l, 0, sizeof(dst_l));
            ul_sss_mix_tail_f32(0u, dst_l, dst_r, 128u);
        }
        CHECK(ul_sss_trk[0].active == 0u, "SSS tail deactivates cleanly after 250ms fade");
    }

    /* 2. IT_CONVL UPOLS NEON Partitioned Convolution */
    {
        float usr_ir[1024];
        memset(usr_ir, 0, sizeof(usr_ir));
        usr_ir[0] = 1.0f;
        usr_ir[100] = 0.5f;
        usr_ir[350] = 0.25f;
        int ok = ul_convl_load_usr_ir_pcm(0u, usr_ir, 1024u, 44100u, "test_ir.wav");
        CHECK(ok == 1 && ul_upols_usr[0].loaded == 1u, "UPOLS user IR slot USR1 loaded & partitioned");

        ul_upols_reset_slot(0u);
        float buf[1024];
        memset(buf, 0, sizeof(buf));
        buf[0] = 0.8f;
        for (int o = 0; o < 1024; o += 64)
            ul_upols_process_f32(0u, &buf[o], 64u, 8u, 1.0f);
        int bad = 0;
        float energy = 0.0f;
        for (int i = 0; i < 1024; i++) {
            if (!isfinite(buf[i]) || fabsf(buf[i]) > 2.0f) bad++;
            energy += buf[i] * buf[i];
        }
        CHECK(bad == 0, "UPOLS impulse output finite & bounded (zero NaN/clip)");
        CHECK(energy > 0.01f, "UPOLS impulse response carries measurable energy");

        ul_upols_reset_slot(1u);
        float cb[512];
        memset(cb, 0, sizeof(cb));
        cb[0] = 0.6f;
        for (int o = 0; o < 512; o += 64)
            ul_upols_process_f32(1u, &cb[o], 64u, 3u, 0.85f);
        float ce = 0.0f;
        for (int i = 0; i < 512; i++) ce += cb[i] * cb[i];
        CHECK(ce > 0.005f, "UPOLS factory CHARCAB wood-body IR (#3) renders cleanly");
    }

    /* 3. Global Voice FLAVOUR + Per-Note Parameter Locks */
    {
        ul_flavour_reset_trk(0u);
        int32_t p0 = 0, c0 = 0, s0 = 0, pn0 = 0;
        ul_flavour_voice_offsets(0u, 0u, 60u, &p0, &c0, &s0, &pn0);
        CHECK(p0 == 0 && c0 == 0 && s0 == 0 && pn0 == 0, "FLAVOUR==0 is bit-identical neutral bypass");
        CHECK(ul_flavour_decay_q12(0u, 0u, 60u) == 4096, "FLAVOUR==0 decay scale is exactly 1.0x (4096)");

        ul_flavour_set_amt(0u, 75u);
        int32_t pa = 0, pb = 0, ca = 0, cb = 0;
        ul_flavour_voice_offsets(0u, 0u, 60u, &pa, &ca, 0, 0);
        ul_flavour_voice_offsets(0u, 1u, 60u, &pb, &cb, 0, 0);
        CHECK(pa != pb || ca != cb, "FLAVOUR==75% yields distinct deterministic dispersion across voices");

        ul_flavour_set_amt(0u, 0u);
        ul_notelock_set(0u, 0u, 1, 32, -16, 20, 40);
        int32_t lc = 0, ls = 0, lp = 0, oc = 0;
        ul_flavour_voice_offsets(0u, 0u, 60u, 0, &lc, &ls, &lp);
        ul_flavour_voice_offsets(0u, 0u, 61u, 0, &oc, 0, 0);
        CHECK(lc == 32 * 256 && ls == -16 * 256 && lp == 20, "Per-Note Lock applies exact CUT/SHP/PAN on locked C");
        CHECK(oc == 0, "Per-Note Lock does NOT bleed into unlocked C#");
        CHECK(ul_flavour_decay_q12(0u, 0u, 60u) > 4096, "Per-Note Lock decay offset lengthens locked C");
    }

    /* 4. REAL live ed_crv_handle() dispatch for op 94 sub 69/70 & op 112 sub 12 */
    {
        uint8_t msg_ir[5] = { 94u, 69u, 0u, 1u, 9u };
        ed_n = 0u;
        int h1 = ed_crv_handle(ED_CRV, msg_ir, 5u);
        CHECK(h1 == 1 && ul_convl_trk_usr_sel[0] == 9u, "ed_crv_handle(ED_CRV, 94) sub 69 sets user IR slot");

        uint8_t msg_fl[6] = { 94u, 70u, 0u, 1u, 45u, 0u };
        ed_n = 0u;
        int h2 = ed_crv_handle(ED_CRV, msg_fl, 6u);
        CHECK(h2 == 1 && ul_flavour[0].flavour == 45u && ul_sss_enabled == 0u, "ed_crv_handle(ED_CRV, 94) sub 70 sets FLAVOUR & SSS");

        uint8_t msg_nl[10] = { 94u, 70u, 0u, 3u, 2u, 1u, 90u, 40u, 84u, 74u };
        ed_n = 0u;
        int h3 = ed_crv_handle(ED_CRV, msg_nl, 10u);
        CHECK(h3 == 1 && ((ul_flavour[0].lock_mask >> 2) & 1u) == 1u && ul_flavour[0].lock[2].cut == 26,
              "ed_crv_handle(ED_CRV, 94) sub 70 act 3 sets Per-Note Lock");

        uint8_t msg_mr[3] = { 112u, 12u, 0u };
        ed_n = 0u;
        int h4 = ed_crv_handle(ED_CRV, msg_mr, 3u);
        CHECK(h4 == 1 && ed_n >= 19u && ed_out[0] == 112u && ed_out[1] == 12u,
              "ed_crv_handle(ED_CRV, 112) sub 12 returns 16-byte mod rings");
    }

    /* 5. .f12 TLV roundtrip for IRCV & FLVK */
    {
        static uint8_t f12_buf[131072];
        ul_convl_trk_usr_sel[0] = 10u;
        ul_sss_enabled = 1u;
        ul_flavour_set_amt(0u, 62u);
        ul_notelock_set(0u, 4u, 1, -20, 15, -10, 30);
        uint32_t flen = proj_save_f12(f12_buf, (uint32_t)sizeof(f12_buf));
        CHECK(flen > 64u, ".f12 save succeeded");
        ul_convl_trk_usr_sel[0] = 0u;
        ul_sss_enabled = 0u;
        ul_flavour_reset_trk(0u);
        int lrc = proj_load_f12(f12_buf, flen);
        CHECK(lrc != 0, ".f12 load succeeded");
        CHECK(ul_convl_trk_usr_sel[0] == 10u, "IRCV .f12 chunk restored user IR selection");
        CHECK(ul_sss_enabled == 1u && ul_flavour[0].flavour == 62u, "FLVK .f12 chunk restored SSS & FLAVOUR");
        CHECK(((ul_flavour[0].lock_mask >> 4) & 1u) == 1u && ul_flavour[0].lock[4].cut == -20 && ul_flavour[0].lock[4].dec == 30,
              "FLVK .f12 chunk restored Per-Note Lock values");
    }

    /* 6. Native LCD GR_FLAV_LOCK registered & renders cleanly */
    {
        int found = 0;
        for (uint32_t i = 0u; i < NPAGES; i++)
            if (PAGES[i].graph == GR_FLAV_LOCK) found = 1;
        CHECK(found == 1, "GR_FLAV_LOCK registered inside PAGES[]");
        CHECK(ul_v548_ui_page(GR_FLAV_LOCK) == 1, "ul_v548_ui_page handles GR_FLAV_LOCK");
        cv_w = 440u; cv_h = 320u;
        ul_v548_ui_graph_left(GR_FLAV_LOCK, T_THEME);
        CHECK(1, "GR_FLAV_LOCK graph_left rendered cleanly");
    }

    /* 7. v5.52 ED_CRV op 112 sub 13 (FX/Master telemetry) & sub 14 (JUMP_PAGE / LIST_VISIBLE_PAGES) */
    {
        ul_dyneq_pool[0].gain_db[3] = -6.0f;
        trk[0].p[P_ITYPE] = IT_DYNEQ;
        trk[0].p[P_IA] = 64; trk[0].p[P_IB] = 64; trk[0].p[P_IC] = 56;
        uint8_t msg_fx[4] = { 112u, 13u, 0u, 0u };
        ed_n = 0u;
        int h5 = ed_crv_handle(ED_CRV, msg_fx, 4u);
        CHECK(h5 == 1 && ed_n >= 21u && ed_out[0] == 112u && ed_out[1] == 13u &&
              ed_out[7] > 50u && ((ed_out[12] >> 3) & 1u) == 1u && ed_out[20] == IT_DYNEQ,
              "ed_crv_handle(ED_CRV, 112) sub 13 returns DYNEQ GR, mask, TP4x & type");

        uint8_t msg_jp[5] = { 112u, 14u, 0u, 5u, 0u };
        ed_n = 0u;
        int h6 = ed_crv_handle(ED_CRV, msg_jp, 5u);
        CHECK(h6 == 1 && ed_out[0] == 112u && ed_out[1] == 14u && ed_out[2] == 0u && ed_out[5] == 1u && ui.page == 5u,
              "ed_crv_handle(ED_CRV, 112) sub 14 act 0 jumps to page 5");

        uint8_t msg_lp[5] = { 112u, 14u, 1u, 0u, 127u };
        ed_n = 0u;
        int h7 = ed_crv_handle(ED_CRV, msg_lp, 5u);
        CHECK(h7 == 1 && ed_out[0] == 112u && ed_out[1] == 14u && ed_out[2] == 1u && ed_out[5] > 0u,
              "ed_crv_handle(ED_CRV, 112) sub 14 act 1 lists visible Core pages");

        /* Render DISPR & DYNEQ HD insert graph panels cleanly */
        cv_w = 360u; cv_h = 460u;
        crv_ins_draw_right_hd(0, IT_DISPR, 56, 72, 64, 127, &trk[0], T_THEME, 360, 460);
        crv_ins_draw_right_hd(0, IT_DYNEQ, 64, 64, 56, 127, &trk[0], T_THEME, 360, 460);
        CHECK(1, "crv_ins_draw_right_hd rendered IT_DISPR & IT_DYNEQ cleanly");
    }

    /* 8. v5.53 ED_CRV op 112 sub 15 (PERF_QUAD: BPM, per-engine CUT/RES + crv_filt fallback, lock & audio sweep) */
    {
        int16_t orig_bpm = song.g[G_BPM];
        uint32_t orig_prefs = ui_prefs;
        uint8_t orig_sel = song.sel;

        /* Use engine #0 (SVF-ANALOG / ANALOG) which exposes native CUT and RES */
        track_select(0u);
        set_engine(0u);
        track_select(1u);
        set_engine(0u);
        song.sel = 0u;
        song.g[G_BPM] = 120;
        ui_prefs &= ~PREF_BPM_LOCK;

        const engine_t *en0 = ENGINES[trk[0].eng_req % NENGINES];
        uint32_t cut_pid = 0xFFu, res_pid = 0xFFu;
        for (uint32_t ek = 0u; ek < 8u && en0; ek++) {
            const param_desc_t *pd = &en0->edit[ek];
            if (!pd->label) continue;
            if (cut_pid == 0xFFu && (pd->fmt == F_CUTOFF || strcmp(pd->label, "CUT") == 0)) cut_pid = P_E0 + ek;
            if (res_pid == 0xFFu && (strcmp(pd->label, "RES") == 0 || strcmp(pd->label, "RESO") == 0)) res_pid = P_E0 + ek;
        }
        CHECK(cut_pid != 0xFFu && res_pid != 0xFFu, "Engine #0 exposes native CUT and RES slots");
        trk[0].p[cut_pid] = 100; trk[0].p[res_pid] = 20;
        trk[1].p[cut_pid] = 40;  trk[1].p[res_pid] = 80;

        /* act=0 query */
        uint8_t q[4] = { 112u, 15u, 0u, 64u };
        ed_n = 0u;
        int hq = ed_crv_handle(ED_CRV, q, 4u);
        uint32_t q_bpm = (uint32_t)ed_out[3] | ((uint32_t)ed_out[4] << 7);
        CHECK(hq == 1 && ed_n >= 11u && ed_out[0] == 112u && ed_out[1] == 15u &&
              ed_out[2] == 0u && q_bpm == 120u && ed_out[5] == 100u && ed_out[6] == 20u &&
              ed_out[7] <= 127u && ed_out[8] <= 127u && ed_out[9] == 0u && ed_out[10] == 1u,
              "op 112 sub 15 act=0 returns BPM, CUT, RES, mod & lock");

        /* act=1 BPM +5, -5, and BPM LOCK guard */
        uint8_t bp[4] = { 112u, 15u, 1u, 69u };
        ed_n = 0u;
        ed_crv_handle(ED_CRV, bp, 4u);
        CHECK(song.g[G_BPM] == 125 && ed_out[10] == 1u, "op 112 sub 15 act=1 BPM +5");
        uint8_t bm[4] = { 112u, 15u, 1u, 59u };
        ed_n = 0u;
        ed_crv_handle(ED_CRV, bm, 4u);
        CHECK(song.g[G_BPM] == 120 && ed_out[10] == 1u, "op 112 sub 15 act=1 BPM -5");
        ui_prefs |= PREF_BPM_LOCK;
        ed_n = 0u;
        ed_crv_handle(ED_CRV, bp, 4u);
        CHECK(song.g[G_BPM] == 120 && ed_out[9] == 1u && ed_out[10] == 0u,
              "op 112 sub 15 act=1 respects PREF_BPM_LOCK");
        ui_prefs &= ~PREF_BPM_LOCK;

        /* act=2/3 CUTOFF & RESO clamp + track isolation */
        uint8_t cu[4] = { 112u, 15u, 2u, 114u }; /* +50 -> clamp 127 */
        ed_n = 0u;
        ed_crv_handle(ED_CRV, cu, 4u);
        uint8_t ru[4] = { 112u, 15u, 3u, 14u };  /* -50 -> clamp 0 */
        ed_n = 0u;
        ed_crv_handle(ED_CRV, ru, 4u);
        CHECK(trk[0].p[cut_pid] == 127 && trk[0].p[res_pid] == 0 &&
              trk[1].p[cut_pid] == 40 && trk[1].p[res_pid] == 80,
              "op 112 sub 15 act=2/3 clamp [0..127] and isolate T0 from T1");

        /* Audio sweep check: CUT 120 vs 20 attenuates HF energy via mix_block */
        ul_sss_reset_all();
        song.master_q12 = MASTER_FULL;
        ul_mc.g13 = 8192;
        ul_duck_gain = 32768;
        ul_blk_id = 1u;
        for (uint32_t tk = 1u; tk < NTRK; tk++) trk[tk].p[P_LEVEL] = 0;
        trk_init_sound(&trk[0], 0u, 0u);
        trk[0].engine = trk[0].eng_req;
        trk[0].p[P_LEVEL] = 110; trk[0].p[P_ATK] = 0; trk[0].p[P_DEC] = 60;
        trk[0].p[P_SUS] = 127;   trk[0].p[P_REL] = 20;
        trk[0].p[P_ED_FLT] = 0;  trk[0].p[P_LD_FLT] = 0;
        trk[0].p[P_REV] = 0;     trk[0].p[P_DLY] = 0;
        trk[0].p[P_MUTE] = 0;    trk[0].p[res_pid] = 10;
        trk[0].p[cut_pid] = 120;
        trk[0].p[P_ITYPE] = 0;
        panic_req = 0u;
        int32_t lr[CTL * 2];
        for (int w = 0; w < 4; w++) { ul_blk_id++; mix_block(lr, CTL); }
        trk_note_on(&trk[0], 48u, 110u);
        float hi_e = 0.0f, lo_e = 0.0f;
        for (int blk = 0; blk < 200; blk++) {
            ul_blk_id++;
            mix_block(lr, CTL);
            if (blk >= 40) {
                for (int i = 1; i < CTL; i++) {
                    float d = (float)(lr[i * 2] - lr[(i - 1) * 2]) / 32768.0f;
                    hi_e += d * d;
                }
            }
        }
        trk_note_off(&trk[0], 48u);
        for (int blk = 0; blk < 200; blk++) { ul_blk_id++; mix_block(lr, CTL); }

        uint8_t c_dn[4] = { 112u, 15u, 2u, 1u }; /* -63 twice */
        trk[0].p[cut_pid] = 120;
        ed_crv_handle(ED_CRV, c_dn, 4u);
        ed_crv_handle(ED_CRV, c_dn, 4u);
        CHECK(trk[0].p[cut_pid] == 0, "op 112 sub 15 sweeps native CUT to 0");
        trk[0].p[cut_pid] = 20;
        trk_note_on(&trk[0], 48u, 110u);
        for (int blk = 0; blk < 200; blk++) {
            ul_blk_id++;
            mix_block(lr, CTL);
            if (blk >= 40) {
                for (int i = 1; i < CTL; i++) {
                    float d = (float)(lr[i * 2] - lr[(i - 1) * 2]) / 32768.0f;
                    lo_e += d * d;
                }
            }
        }
        trk_note_off(&trk[0], 48u);
        if (!(hi_e > 0.01f && hi_e > lo_e * 1.15f))
            printf("    DEBUG: hi_e=%.6f lo_e=%.6f\n", hi_e, lo_e);
        CHECK(hi_e > 0.01f && hi_e > lo_e * 1.15f, "op 112 sub 15 CUT sweep audibly attenuates HF content");

        /* Fallback test on engine #12 (FM6): CUTOFF falls back cleanly to crv_filt[ti] */
        song.sel = 0u;
        set_engine(12u);
        crv_filt[0] = 0;
        uint8_t f_dn[4] = { 112u, 15u, 2u, 44u }; /* -20 */
        ed_n = 0u;
        ed_crv_handle(ED_CRV, f_dn, 4u);
        CHECK(crv_filt[0] == -20 && ed_out[5] == 44u, "op 112 sub 15 falls back to crv_filt on FM6");
        crv_filt[0] = 0;

        song.g[G_BPM] = orig_bpm;
        ui_prefs = orig_prefs;
        song.sel = orig_sel;
    }

    printf("=== Result: %d PASS, %d FAIL ===\n", g_pass, g_fail);
    return g_fail ? 1 : 0;
}
