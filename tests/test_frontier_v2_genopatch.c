/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * Full-Core Integration Verification:
 *   1. RAVE-AI v2 Live Timbre Transfer via inter-track ul_trk_sc_ring sidechain
 *   2. MOSAIC v2 AudioStellar Swarm Walk + Reformer Audio-Follow via sidechain
 *   3. PHASE-VOC v2 Dual-Source AxB Structural Morph + MRP:SC*ABYS sidechain
 *   4. Genopatch Evolver Prototype (ED_CRV op 91 sub 6) across all 5 targets + Undo
 */
#include <float.h>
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
#define FELUCCA_VERSION "TEST"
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
static int32_t fm1_enc_take(uint32_t e) { int32_t s = host_enc[e % 7u]; host_enc[e % 7u] = 0; return s; }
static void fm1_wdt_feed(void) { fm1_ms++; }
static void fm1_irq_off(void) {}
static void fm1_irq_on(void) {}
static void fm1_enter_update(const uint8_t *parm) { (void)parm; }

static uint16_t host_screen[480 * 360];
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

static void reset_audio_env(void)
{
    uint32_t i;
    memset(&song, 0, sizeof song);
    memset(trk, 0, sizeof trk);
    memset(&ul_ext, 0, sizeof ul_ext);
    ul_ext_ins2_normalize();
    memset(&fx, 0, sizeof fx);
    memset(&hl, 0, sizeof hl);
    memset(dly_buf, 0, sizeof dly_buf);
    memset(eng_mem, 0, sizeof eng_mem);
    memset(eng_mem_owner, 0, sizeof eng_mem_owner);
    memset(ul_trk_sc_ring, 0, sizeof ul_trk_sc_ring);
    memset(ul_trk_sc_valid, 0, sizeof ul_trk_sc_valid);
    memset(ul_ain_ring, 0, sizeof ul_ain_ring);
    ul_ain_w = UL_AIN_LEN;
    ul_ain_r = UL_AIN_LEN - CTL;
    memset(ul_mut_st, 0, sizeof ul_mut_st);
    memset(ul_mut_cfg, 0, sizeof ul_mut_cfg);
    ul_master_f32_reset_state();
    for (i = 0u; i < G_COUNT; i++)
        song.g[i] = GP[i].def;
    for (i = 0u; i < NTRK; i++) {
        track_defaults(&trk[i]);
        trk[i].p[P_LEVEL] = (i == 1u) ? 104 : 0;
    }
    song.g[G_BPM] = 120;
    song.master_q12 = MASTER_FULL;
    ul_mc.g13 = 8192;
    ul_duck_gain = 32768;
    ul_blk_id = 1u;
    x0x_off();
}

static void trk_init_sound(track_t *t, uint32_t e, uint32_t pi)
{
    int32_t warm[2 * CTL];
    set_engine_of(t, e);
    if (pi == PRESET_INIT_SLOT) {
        clean_engine_of(t);
    } else {
        apply_preset_to(t, pi);
    }
    t->engine = t->eng_req;
    mix_block(warm, CTL);
}

static uint8_t sysex_out[64];
static uint32_t sysex_out_n;
static void test_emit_b(uint8_t b)
{
    if (sysex_out_n < sizeof sysex_out)
        sysex_out[sysex_out_n++] = b;
}

typedef struct {
    double rms;
    float  peak;
    int    nan_cnt;
    int    clip_cnt;
    double l1_hash;
} render_stat_t;

static void render_track_stat(uint32_t eng, uint32_t preset, uint8_t note, int use_sc,
                              render_stat_t *out, float *capture_buf, uint32_t cap_n)
{
    int32_t lr[2 * CTL];
    double sum_sq = 0.0, l1 = 0.0;
    float peak = 0.0f;
    int nan_c = 0, clip_c = 0;
    uint32_t b, i, nblk = 48u;
    float sc_exc[CTL];

    reset_audio_env();
    trk[0].p[P_LEVEL] = 0;
    trk[1].p[P_LEVEL] = 104;
    trk_init_sound(&trk[1], eng, preset);
    trk_note_on(&trk[1], note, 110u);

    for (b = 0u; b < nblk; b++) {
        if (use_sc) {
            for (i = 0u; i < CTL; i++) {
                double ph = 2.0 * 3.141592653589793 * 130.0 * (double)(b * CTL + i) / (double)FS;
                double mod = 0.35 + 0.55 * sin(2.0 * 3.141592653589793 * 4.0 * (double)(b * CTL + i) / (double)FS);
                sc_exc[i] = (float)(mod * (0.65 * sin(ph) + 0.35 * sin(3.0 * ph)));
            }
            ul_sc_write_block(0u, sc_exc, CTL);
        }
        mix_block(lr, CTL);
        for (i = 0u; i < CTL; i++) {
            float l = (float)lr[2u * i] / 32768.0f;
            float r = (float)lr[2u * i + 1u] / 32768.0f;
            if (!isfinite(l) || !isfinite(r)) {
                nan_c++;
                l = r = 0.0f;
            }
            float al = fabsf(l), ar = fabsf(r);
            float m = al > ar ? al : ar;
            if (m > peak) peak = m;
            if (m >= 0.999f) clip_c++;
            sum_sq += 0.5 * ((double)l * l + (double)r * r);
            l1 += (double)(i & 1u ? l : -r) * (double)((b & 7u) + 1u);
            if (capture_buf && (b * CTL + i) < cap_n)
                capture_buf[b * CTL + i] = l;
        }
    }
    out->rms = sqrt(sum_sq / (double)(nblk * CTL));
    out->peak = peak;
    out->nan_cnt = nan_c;
    out->clip_cnt = clip_c;
    out->l1_hash = l1;
}

static void test_sidechain_v2_engines(void)
{
    static float buf_dry[48u * CTL], buf_sc[48u * CTL];
    render_stat_t st_dry, st_sc;
    double diff_e;
    uint32_t i, n = 48u * CTL;

    printf("--- Testing v2 Sidechain Engines in Full Core ---\n");

    /* 1. RAVE-AI v2 (LIVE TIMBRE WATER = preset 27) */
    render_track_stat(ENGI_RAVE_AI, 27u, 52u, 0, &st_dry, buf_dry, n);
    render_track_stat(ENGI_RAVE_AI, 27u, 52u, 1, &st_sc,  buf_sc,  n);
    diff_e = 0.0;
    for (i = 0u; i < n; i++) diff_e += fabs((double)buf_dry[i] - (double)buf_sc[i]);
    check("RAVE-AI v2 dry + sidechain clean (0 NaN, 0 clip, non-silent)",
          st_dry.nan_cnt == 0 && st_sc.nan_cnt == 0 &&
          st_dry.clip_cnt == 0 && st_sc.clip_cnt == 0 &&
          st_dry.rms > 0.005 && st_sc.rms > 0.005 && diff_e > 1.0);

    /* 2. MOSAIC v2 (REFORMER CREATURE = preset 26, MOSAIC_SC_TRK) */
    render_track_stat(ENGI_MOSAIC, 26u, 55u, 0, &st_dry, buf_dry, n);
    render_track_stat(ENGI_MOSAIC, 26u, 55u, 1, &st_sc,  buf_sc,  n);
    diff_e = 0.0;
    for (i = 0u; i < n; i++) diff_e += fabs((double)buf_dry[i] - (double)buf_sc[i]);
    check("MOSAIC v2 Reformer SC driven by ul_trk_sc_ring alters render cleanly",
          st_dry.nan_cnt == 0 && st_sc.nan_cnt == 0 &&
          st_dry.clip_cnt == 0 && st_sc.clip_cnt == 0 &&
          st_sc.rms > 0.005 && diff_e > 1.0);

    /* 3. PHASE-VOC v2 (MORPH:SIDECHAIN = preset 30, PV_SRC_MORPH_SC_ABYS) */
    render_track_stat(ENGI_PHASE_VOC, 30u, 45u, 0, &st_dry, buf_dry, n);
    render_track_stat(ENGI_PHASE_VOC, 30u, 45u, 1, &st_sc,  buf_sc,  n);
    diff_e = 0.0;
    for (i = 0u; i < n; i++) diff_e += fabs((double)buf_dry[i] - (double)buf_sc[i]);
    check("PHASE-VOC v2 MRP:SC*ABYS AxB morph responds to sidechain cleanly",
          st_dry.nan_cnt == 0 && st_sc.nan_cnt == 0 &&
          st_dry.clip_cnt == 0 && st_sc.clip_cnt == 0 &&
          st_dry.rms > 0.005 && st_sc.rms > 0.005 && diff_e > 0.5);
}

static void test_genopatch_full_core(void)
{
    static const uint32_t ENGS[4] = { ENGI_SURGE, ENGI_HYPER8, ENGI_SEEDS, ENGI_COLLIDE_NL };
    uint32_t ei, mode, br;
    printf("--- Testing Genopatch op 91 sub 6 + Undo + Audio Render ---\n");

    for (ei = 0u; ei < 4u; ei++) {
        uint32_t eng = ENGS[ei];
        int16_t p_base[P_COUNT];
        reset_audio_env();
        trk[0].p[P_LEVEL] = 104;
        trk[1].p[P_LEVEL] = 0;
        trk_init_sound(&trk[0], eng, 0u);
        memcpy(p_base, trk[0].p, sizeof p_base);

        for (mode = 0u; mode < UL_GENO_MODE_N; mode++) {
            uint8_t cmd[6] = { 91u, 6u, 0u, (uint8_t)mode, (uint8_t)(25u + mode * 15u), (uint8_t)(mode & 7u) };
            fm1_ms += 31u;
            sysex_out_n = 0u;
            ul_mut_crv_handle(cmd, 6u, test_emit_b);
            check("op 91 sub 6 Genopatch emits 10-byte 7-bit SysEx ack & mutates track",
                  sysex_out_n == 10u && sysex_out[0] == 91u && sysex_out[6] >= 1u &&
                  memcmp(trk[0].p, p_base, sizeof p_base) != 0);

            /* Render mutated sound across several blocks to guarantee stability */
            {
                int32_t lr[2 * CTL];
                double sum_sq = 0.0;
                int nan_c = 0, clip_c = 0;
                uint32_t b, i;
                trk_note_on(&trk[0], 60u, 108u);
                for (b = 0u; b < 32u; b++) {
                    mix_block(lr, CTL);
                    for (i = 0u; i < CTL; i++) {
                        float l = (float)lr[2u * i] / 32768.0f;
                        float r = (float)lr[2u * i + 1u] / 32768.0f;
                        if (!isfinite(l) || !isfinite(r)) nan_c++;
                        if (fabsf(l) >= 0.999f || fabsf(r) >= 0.999f) clip_c++;
                        sum_sq += 0.5 * ((double)l * l + (double)r * r);
                    }
                }
                check("Genopatch mutated patch renders valid non-silent audio (0 NaN, 0 clip)",
                      nan_c == 0 && clip_c == 0 && sqrt(sum_sq / (double)(32u * CTL)) > 0.002);
            }

            /* Verify sub 3 Undo restores pre-Genopatch state after first mutation */
            if (mode == 0u) {
                uint8_t undo_cmd[3] = { 91u, 3u, 0u };
                sysex_out_n = 0u;
                ul_mut_crv_handle(undo_cmd, 3u, test_emit_b);
                check("op 91 sub 3 Undo restores exact pre-Genopatch parameters",
                      sysex_out_n == 10u && memcmp(trk[0].p, p_base, sizeof p_base) == 0);
            }
        }

        /* Distinct branches (0..2) at atonality=70 explore different solutions */
        for (br = 0u; br < 3u; br++) {
            uint8_t bcmd[6] = { 91u, 6u, 0u, UL_GENO_ABYSSAL, 70u, (uint8_t)br };
            fm1_ms += 47u;
            sysex_out_n = 0u;
            ul_mut_crv_handle(bcmd, 6u, test_emit_b);
            check("Genopatch branch sweep ack OK", sysex_out_n == 10u);
        }
    }
}

int main(void)
{
    setvbuf(stdout, NULL, _IONBF, 0);
    usb.config = 1u;
    test_sidechain_v2_engines();
    test_genopatch_full_core();
    printf("\nSUMMARY: %d passed, %d failed\n", g_pass, g_fail);
    return g_fail ? 1 : 0;
}
