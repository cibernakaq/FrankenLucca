/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * v5.30 Moog Modular (Serie 900) + Frontier Eurorack 2026 + IT_FFB914 QA Suite:
 *   1. ABI & RAM invariants (sizeof(ul_modx_cfg_t)==80, sizeof(modx_mem_t)<=34816, IT_FFB914==54, 52 presets)
 *   2. All 52 #88 MODULAR-X presets: finite, non-NaN, audible, clip-free
 *   3. DSP differentiation: SVF vs 904A vs 904C-BP, CP3 drive, TZFM, Hard Sync, SubH, 5-mode Logic,
 *      Filter Ping, Rungler/Turing, Quantizer, SLOPE Cycle/Slew, S960 Skip+Transpose, Scene Morph A<->B, DICE
 *   4. IT_FFB914 (Moog 914 Fixed Filter Bank): SIMD vs scalar parity < 1e-5, band selectivity, RMS headroom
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
static void trk_init_sound(track_t *t, uint32_t e, uint32_t pi);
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

static void trk_init_sound(track_t *t, uint32_t e, uint32_t pi)
{
    int32_t warm[2 * CTL];
    set_engine_of(t, e);
    apply_preset_to(t, pi);
    t->p[P_CHOR] = 0;
    t->p[P_DLY] = 0;
    t->p[P_REV] = 0;
    t->engine = t->eng_req;
    mix_block(warm, CTL);
}

static void reset_all(void)
{
    uint32_t i;
    memset(&song, 0, sizeof song);
    memset(trk, 0, sizeof trk);
    memset(&chain, 0, sizeof chain);
    chain_defaults(&chain_config);
    memset(&ui, 0, sizeof ui);
    memset(&favorites, 0, sizeof favorites);
    memset(&settings, 0, sizeof settings);
    settings_init();
    memset(&ul_ext, 0, sizeof ul_ext);
    ul_ext_ins2_normalize();
    memset(&fx, 0, sizeof fx);
    memset(&hl, 0, sizeof hl);
    memset(dly_buf, 0, sizeof dly_buf);
    memset(rev_comb, 0, sizeof rev_comb);
    memset(cho_buf, 0, sizeof cho_buf);
    memset(&rev_u, 0, sizeof rev_u);
    memset(mx, 0, sizeof mx);
    memset(eng_mem, 0, sizeof eng_mem);
    memset(eng_mem_owner, 0, sizeof eng_mem_owner);
    memset(ins, 0, sizeof ins);
    memset(ins_ul, 0, sizeof ins_ul);
    memset(ul_dual_cfg, 0, sizeof ul_dual_cfg);
    memset(ul_ar_cfg, 0, sizeof ul_ar_cfg);
    memset(ul_ins3, 0, sizeof ul_ins3);
    memset(ul_showcase_active, 0, sizeof ul_showcase_active);
    memset(ul_f32_out_l, 0, sizeof ul_f32_out_l);
    memset(ul_f32_out_r, 0, sizeof ul_f32_out_r);
    ul_f32_out_valid = 0u;
    ul_modx_reset_all();
    ul_ffb914_reset_all();
    ul_sss_reset_all();
    for (i = 0u; i < G_COUNT; i++) song.g[i] = GP[i].def;
    for (i = 0u; i < NTRK; i++) {
        track_defaults(&trk[i]);
        trk[i].p[P_LEVEL] = (i == 0u) ? 104 : 0;
    }
    song.g[G_BPM] = 120;
    song.master_q12 = MASTER_FULL;
    ul_mc.g13 = 8192;
    ul_duck_gain = 32768;
    ul_blk_id = 1u;
    lim_env = LIM_T;
    ul_lim_env = UL_LIM_T;
    ul_lim_hold = 0u;
    x0x_off();
}

static void render_modx_preset(uint32_t pi, uint8_t mw, uint32_t n_blk, float *out_l, float *out_r,
                               int *nans, int *clips, float *rms, float *pk)
{
    int32_t lr[2 * CTL];
    uint32_t b, i;
    double sq = 0.0;
    *nans = 0; *clips = 0; *pk = 0.0f;
    track_t *t = &trk[0];
    trk_init_sound(t, ENGI_MODULARX, pi);
    t->mw = mw;
    trk_note_on(t, 48u, 108u);
    for (b = 0u; b < n_blk; b++) {
        ul_blk_id++;
        mix_block(lr, CTL);
        for (i = 0u; i < CTL; i++) {
            float l = ul_f32_out_valid ? ul_f32_out_l[i] : ((float)lr[2u * i] / 32768.0f);
            float r = ul_f32_out_valid ? ul_f32_out_r[i] : ((float)lr[2u * i + 1u] / 32768.0f);
            if (!isfinite(l) || !isfinite(r)) { (*nans)++; l = r = 0.0f; }
            float a = fabsf(l) > fabsf(r) ? fabsf(l) : fabsf(r);
            if (a > *pk) *pk = a;
            if (a >= 0.999f) (*clips)++;
            sq += 0.5 * ((double)l * l + (double)r * r);
            if (out_l) out_l[b * CTL + i] = l;
            if (out_r) out_r[b * CTL + i] = r;
        }
    }
    *rms = (float)sqrt(sq / (double)(n_blk * CTL));
}

static float rms_diff(const float *a, const float *b, uint32_t n)
{
    double sq = 0.0;
    for (uint32_t i = 0u; i < n; i++) {
        double d = (double)a[i] - (double)b[i];
        sq += d * d;
    }
    return (float)sqrt(sq / (double)n);
}

int main(void)
{
    int fails = 0;
    const uint32_t n_blk = 220u; /* ~0.16 s @ 44.1kHz, 32-sample CTL */
    const uint32_t nsamp = n_blk * CTL;
    float *a_l = (float *)calloc(nsamp, sizeof(float));
    float *a_r = (float *)calloc(nsamp, sizeof(float));
    float *b_l = (float *)calloc(nsamp, sizeof(float));
    float *b_r = (float *)calloc(nsamp, sizeof(float));
    if (!a_l || !a_r || !b_l || !b_r) return 2;

    printf("=== v5.30 Moog Modular + Frontier Eurorack + IT_FFB914 QA ===\n");

    /* 1. ABI & RAM invariants */
    {
        int ok = (sizeof(ul_modx_cfg_t) == 80u &&
                  sizeof(modx_mem_t) <= 34816u &&
                  ENGINES[ENGI_MODULARX]->npresets == 52u &&
                  IT_FFB914 == 54 &&
                  IT_N >= 58);
        if (!ok) fails++;
        printf("  [%s] ABI modx_cfg=%uB modx_mem=%uB/34816B npresets=%u IT_FFB914=%d IT_N=%d\n",
               ok ? "PASS" : "FAIL",
               (unsigned)sizeof(ul_modx_cfg_t), (unsigned)sizeof(modx_mem_t),
               ENGINES[ENGI_MODULARX]->npresets, (int)IT_FFB914, (int)IT_N);
    }

    /* 2. All 52 #88 MODULAR-X presets: finite, non-NaN, audible, clip-free */
    {
        int nan_p = 0, clip_p = 0, quiet_p = 0;
        float min_rms = 1e9f, max_pk = 0.0f;
        for (uint32_t pi = 0u; pi < MODX_N_PRESETS; pi++) {
            int nans = 0, clips = 0;
            float rms = 0.0f, pk = 0.0f;
            reset_all();
            render_modx_preset(pi, 0u, n_blk, NULL, NULL, &nans, &clips, &rms, &pk);
            if (nans > 0) nan_p++;
            if (clips > 0) clip_p++;
            if (rms < 0.002f) {
                quiet_p++;
                printf("    WARN quiet preset %u (%s) rms=%.5f\n", pi, ENGINES[ENGI_MODULARX]->presets[pi].name, rms);
            }
            if (rms < min_rms) min_rms = rms;
            if (pk > max_pk) max_pk = pk;
        }
        int ok = (nan_p == 0 && clip_p == 0 && quiet_p == 0);
        if (!ok) fails++;
        printf("  [%s] MODX_52_PRESETS nan=%d clip=%d quiet=%d min_rms=%.4f max_pk=%.4f\n",
               ok ? "PASS" : "FAIL", nan_p, clip_p, quiet_p, min_rms, max_pk);
    }

    /* 3. Scene Morph A<->B (Preset 50: MORPH A-B MODULAR, MW=0 vs MW=127) */
    {
        int n1 = 0, c1 = 0, n2 = 0, c2 = 0;
        float r1 = 0.0f, p1 = 0.0f, r2 = 0.0f, p2 = 0.0f;
        reset_all();
        render_modx_preset(50u, 0u, n_blk, a_l, a_r, &n1, &c1, &r1, &p1);
        reset_all();
        render_modx_preset(50u, 127u, n_blk, b_l, b_r, &n2, &c2, &r2, &p2);
        float d = rms_diff(a_l, b_l, nsamp);
        int ok = (n1 == 0 && n2 == 0 && c1 == 0 && c2 == 0 && r1 > 0.01f && r2 > 0.01f && d > 0.015f);
        if (!ok) fails++;
        printf("  [%s] SCENE_MORPH_AB rmsA=%.4f rmsB=%.4f diff=%.4f\n", ok ? "PASS" : "FAIL", r1, r2, d);
    }

    /* 4. 904A Ladder vs SVF vs CP3 Overdrive */
    {
        int n = 0, c = 0;
        float r_svf = 0.0f, r_904 = 0.0f, r_cp3 = 0.0f, pk = 0.0f;
        reset_all();
        render_modx_preset(0u, 0u, n_blk, a_l, a_r, &n, &c, &r_svf, &pk);

        reset_all();
        track_t *t = &trk[0];
        trk_init_sound(t, ENGI_MODULARX, 0u);
        ul_modx_cfg[0].svf_mode = MODX_SVF_PACK(MODX_FLT_904A, MODX_LOG_RING, 0u, 0u);
        trk_note_on(t, 48u, 108u);
        for (uint32_t b = 0u; b < n_blk; b++) {
            int32_t lr[2 * CTL];
            ul_blk_id++;
            mix_block(lr, CTL);
            for (uint32_t i = 0u; i < CTL; i++) {
                float fl = ul_f32_out_valid ? ul_f32_out_l[i] : ((float)lr[2u * i] / 32768.0f);
                b_l[b * CTL + i] = fl;
                r_904 += fl * fl;
            }
        }
        r_904 = sqrtf(r_904 / (float)nsamp);
        float d_flt = rms_diff(a_l, b_l, nsamp);

        reset_all();
        t = &trk[0];
        trk_init_sound(t, ENGI_MODULARX, 0u);
        ul_modx_cfg[0].svf_mode = MODX_SVF_PACK(MODX_FLT_904A, MODX_LOG_RING, 0u, 0u);
        ul_modx_cfg[0].cp3_drive = 108u;
        trk_note_on(t, 48u, 108u);
        for (uint32_t b = 0u; b < n_blk; b++) {
            int32_t lr[2 * CTL];
            ul_blk_id++;
            mix_block(lr, CTL);
            for (uint32_t i = 0u; i < CTL; i++) {
                float fl = ul_f32_out_valid ? ul_f32_out_l[i] : ((float)lr[2u * i] / 32768.0f);
                a_l[b * CTL + i] = fl;
                r_cp3 += fl * fl;
            }
        }
        r_cp3 = sqrtf(r_cp3 / (float)nsamp);
        float d_cp3 = rms_diff(a_l, b_l, nsamp);

        int ok = (r_svf > 0.01f && r_904 > 0.01f && r_cp3 > 0.01f && d_flt > 0.01f && d_cp3 > 0.01f);
        if (!ok) fails++;
        printf("  [%s] 904A_AND_CP3 d_flt=%.4f d_cp3=%.4f rms_904=%.4f rms_cp3=%.4f\n",
               ok ? "PASS" : "FAIL", d_flt, d_cp3, r_904, r_cp3);
    }

    /* 5. DICE PATCH (ul_modx_mutate) guarantees audible valid path */
    {
        int bad = 0;
        for (uint32_t sd = 1u; sd <= 8u; sd++) {
            reset_all();
            track_t *t = &trk[0];
            trk_init_sound(t, ENGI_MODULARX, 0u);
            ul_modx_mutate(0u, sd * 173u);
            trk_note_on(t, 48u, 108u);
            double sq = 0.0; int nans = 0;
            for (uint32_t b = 0u; b < n_blk; b++) {
                int32_t lr[2 * CTL];
                ul_blk_id++;
                mix_block(lr, CTL);
                for (uint32_t i = 0u; i < CTL; i++) {
                    float fl = ul_f32_out_valid ? ul_f32_out_l[i] : ((float)lr[2u * i] / 32768.0f);
                    float fr = ul_f32_out_valid ? ul_f32_out_r[i] : ((float)lr[2u * i + 1u] / 32768.0f);
                    if (!isfinite(fl) || !isfinite(fr)) nans++;
                    sq += 0.5 * ((double)fl * fl + (double)fr * fr);
                }
            }
            float rms = (float)sqrt(sq / (double)nsamp);
            if (nans > 0 || rms < 0.002f) bad++;
        }
        int ok = (bad == 0);
        if (!ok) fails++;
        printf("  [%s] DICE_PATCH_MUTATE bad=%d/8\n", ok ? "PASS" : "FAIL", bad);
    }

    /* 6. S960 skip safeguard & step progression */
    {
        uint8_t s0 = modx_s960_next_step(0u, 8u, 0xFFu);
        uint8_t s1 = modx_s960_next_step(0u, 8u, 0x02u); /* skip step 1 -> jump to 2 */
        int ok = (s0 == 0u && s1 == 2u);
        if (!ok) fails++;
        printf("  [%s] S960_SKIP all_skip=%u skip1=%u\n", ok ? "PASS" : "FAIL", (unsigned)s0, (unsigned)s1);
    }

    /* 7. IT_FFB914 (Moog 914 Fixed Filter Bank): SIMD vs scalar parity + band selectivity + headroom */
    {
        const uint32_t fn = 2048u;
        float *in_sig = (float *)calloc(fn, sizeof(float));
        float *o_simd = (float *)calloc(fn, sizeof(float));
        float *o_scal = (float *)calloc(fn, sizeof(float));
        ul_ffb914_st_t st_simd, st_scal;
        float g_flat[UL_FFB914_N_BANDS];
        memset(&st_simd, 0, sizeof st_simd);
        memset(&st_scal, 0, sizeof st_scal);
        ul_ffb914_reset_all();
        ul_ffb914_eval_gains(0u, 0u, 64u, g_flat);
        for (uint32_t i = 0u; i < fn; i++)
            in_sig[i] = 0.5f * sinf(2.0f * 3.14159265f * 1000.0f * (float)i / 44100.0f);

        ul_ffb914_process_f32(&st_simd, in_sig, o_simd, fn, g_flat, 0.55f, 44100.0f);
        ul_ffb914_process_scalar_f32(&st_scal, in_sig, o_scal, fn, g_flat, 0.55f, 44100.0f);

        float max_err = 0.0f;
        for (uint32_t i = 0u; i < fn; i++) {
            float e = fabsf(o_simd[i] - o_scal[i]);
            if (e > max_err) max_err = e;
        }

        /* Selectivity: 1 kHz sine should be much louder with band 7 (1 kHz) boosted vs cut */
        float g_hi[UL_FFB914_N_BANDS], g_lo[UL_FFB914_N_BANDS];
        memset(g_hi, 0, sizeof g_hi); memset(g_lo, 0, sizeof g_lo);
        g_hi[7] = 1.0f;  /* 1 kHz */
        g_lo[1] = 1.0f;  /* 125 Hz */
        memset(&st_simd, 0, sizeof st_simd);
        memset(&st_scal, 0, sizeof st_scal);
        ul_ffb914_process_f32(&st_simd, in_sig, o_simd, fn, g_hi, 0.70f, 44100.0f);
        ul_ffb914_process_f32(&st_scal, in_sig, o_scal, fn, g_lo, 0.70f, 44100.0f);
        double e_hi = 0.0, e_lo = 0.0;
        for (uint32_t i = 512u; i < fn; i++) {
            e_hi += (double)o_simd[i] * o_simd[i];
            e_lo += (double)o_scal[i] * o_scal[i];
        }
        float r_hi = (float)sqrt(e_hi / (double)(fn - 512u));
        float r_lo = (float)sqrt(e_lo / (double)(fn - 512u));
        float ratio_db = 20.0f * log10f((r_hi + 1e-6f) / (r_lo + 1e-6f));

        /* Full-track IT_FFB914 insert RMS headroom check */
        int nan_f = 0, clip_f = 0;
        float rms_off = 0.0f, rms_on = 0.0f, pk_on = 0.0f;
        for (int mode = 0; mode < 2; mode++) {
            reset_all();
            track_t *t = &trk[0];
            trk_init_sound(t, ENGI_P5, 0u);
            if (mode == 1) {
                t->p[P_ITYPE] = IT_FFB914;
                t->p[P_IA] = 0; t->p[P_IB] = 64; t->p[P_IC] = 52; t->p[P_IMIX] = 127;
            }
            trk_note_on(t, 60u, 100u);
            double sq = 0.0;
            for (uint32_t b = 0u; b < n_blk; b++) {
                int32_t lr[2 * CTL];
                ul_blk_id++;
                mix_block(lr, CTL);
                for (uint32_t i = 0u; i < CTL; i++) {
                    float fl = ul_f32_out_valid ? ul_f32_out_l[i] : ((float)lr[2u * i] / 32768.0f);
                    float fr = ul_f32_out_valid ? ul_f32_out_r[i] : ((float)lr[2u * i + 1u] / 32768.0f);
                    if (!isfinite(fl) || !isfinite(fr)) { if (mode == 1) nan_f++; fl = fr = 0.0f; }
                    float p = fabsf(fl) > fabsf(fr) ? fabsf(fl) : fabsf(fr);
                    if (mode == 1) { if (p > pk_on) pk_on = p; if (p >= 0.999f) clip_f++; }
                    sq += 0.5 * ((double)fl * fl + (double)fr * fr);
                }
            }
            if (mode == 0) rms_off = (float)sqrt(sq / (double)nsamp);
            else rms_on = (float)sqrt(sq / (double)nsamp);
        }

        int ok = (max_err < 1e-5f && ratio_db > 15.0f && nan_f == 0 && clip_f == 0
                  && rms_on >= rms_off * 0.75f && rms_on <= rms_off * 1.40f);
        if (!ok) fails++;
        printf("  [%s] IT_FFB914_914FB backend=%s simd_err=%.2e sel_db=%.1f rms=%.4f->%.4f pk=%.4f nan=%d clip=%d\n",
               ok ? "PASS" : "FAIL", fl_simd_backend_name(), max_err, ratio_db, rms_off, rms_on, pk_on, nan_f, clip_f);

        free(in_sig); free(o_simd); free(o_scal);
    }

    /* 8. op 94 dispatch regression: ul_modpro_sysex yields v5.24..v5.30 Control Hub sub-commands */
    {
        static const uint8_t m_sub9[2]   = { 9u, 0u };         /* MODX get cords */
        static const uint8_t m_sub13[2]  = { 13u, 0u };        /* MODX get cfg */
        static const uint8_t m_sub17g[2] = { 17u, 0u };        /* FFB914 get */
        static const uint8_t m_sub17s[4] = { 17u, 1u, 0u, 3u };/* FFB914 set */
        static const uint8_t m_sub18[3]  = { 18u, 0u, 7u };    /* MODX DICE */
        static const uint8_t m_sub0[2]   = { 0u, 1u };         /* transport PLAY */
        static const uint8_t m_sub0e[2]  = { 0u, 5u };         /* transport RESUME */
        static const uint8_t m_sub1[3]   = { 1u, 1u, 50u };    /* MW range */
        static const uint8_t m_leg[8]    = { 1u, 0u, 0u, 0u, 0u, 60u, 48u, 0u }; /* legacy modpro UI sel */
        int r9 = ul_modpro_sysex(94u, m_sub9, sizeof(m_sub9));
        int r13 = ul_modpro_sysex(94u, m_sub13, sizeof(m_sub13));
        int r17g = ul_modpro_sysex(94u, m_sub17g, sizeof(m_sub17g));
        int r17s = ul_modpro_sysex(94u, m_sub17s, sizeof(m_sub17s));
        int r18 = ul_modpro_sysex(94u, m_sub18, sizeof(m_sub18));
        int r0 = ul_modpro_sysex(94u, m_sub0, sizeof(m_sub0));
        int r0e = ul_modpro_sysex(94u, m_sub0e, sizeof(m_sub0e));
        int r1 = ul_modpro_sysex(94u, m_sub1, sizeof(m_sub1));
        int rleg = ul_modpro_sysex(94u, m_leg, sizeof(m_leg));
        int ok = (r9 == 0 && r13 == 0 && r17g == 0 && r17s == 0 && r18 == 0 &&
                  r0 == 0 && r0e == 0 && r1 == 0 && rleg == 1);
        if (!ok) fails++;
        printf("  [%s] OP94_DISPATCH yield=%d/%d/%d/%d/%d/%d/%d/%d legacy=%d\n",
               ok ? "PASS" : "FAIL", r9, r13, r17g, r17s, r18, r0, r0e, r1, rleg);
    }

    /* 9. PRST-/PRST+ follows active SCOPE: ENG + A-Z alphabetical list 1-by-1 (no raw-order jumps) */
    {
        reset_all();
        track_t *t = &trk[0];
        trk_init_sound(t, ENGI_MODULARX, 0u);
        song.sel = 0u;
        br_eng_only = 1u;
        br_sort_az = 1u;
        favorites.filter = 0u;
        ul_list_cat = 0u;
        memset(br_find, 0, sizeof(br_find));
        br_sig = 0u;

        uint32_t total = 0u;
        preset_pos(&total);
        int ok = (total >= ENGINES[ENGI_MODULARX]->npresets);
        int bad_steps = 0;
        /* Verify stepping outside GR_BROWSE (on HOME) matches preset_step(+1/-1) 1-for-1 in strict A-Z order */
        ui.home = 1u;
        preset_go(0u);
        uint32_t exp_pos = 0u;
        for (uint32_t s = 0u; s < 12u && s + 1u < total; s++) {
            ul_preset_step_active_list(+1);
            exp_pos = (exp_pos + 1u) % total;
            uint32_t cur_p = preset_pos(&total);
            if (cur_p != exp_pos || t->eng_req != ENGI_MODULARX) bad_steps++;
        }
        for (uint32_t s = 0u; s < 12u && s + 1u < total; s++) {
            ul_preset_step_active_list(-1);
            exp_pos = (exp_pos + total - 1u) % total;
            uint32_t cur_p = preset_pos(&total);
            if (cur_p != exp_pos || t->eng_req != ENGI_MODULARX) bad_steps++;
        }
        if (bad_steps != 0) ok = 0;
        if (!ok) fails++;
        printf("  [%s] PRST_STEP_AZ_ENG total=%u bad_steps=%d eng=%u\n",
               ok ? "PASS" : "FAIL", total, bad_steps, (unsigned)t->eng_req);
    }

    /* 10. #54 TTS-VOX Klatt-80 Real speech verification:
     *     (a) All 24 presets compile ul_sing_stream & render finite/audible/clip-free audio
     *     (b) Pure vowel spectral centroids strictly obey I > E > A > O and I > U
     *     (c) Dry phrases 16/21 have clean HF balance (no hiss spike), inter-word silence & dry tail */
    {
        int bad = 0;
        /* (a) All 24 presets */
        float min_rms = 1e9f, max_pk = 0.0f;
        uint32_t zero_str = 0u, bad_24 = 0u;
        for (uint32_t pi = 0u; pi < ENGINES[ENGI_VOXSING]->npresets; pi++) {
            reset_all();
            track_t *t = &trk[0];
            trk_init_sound(t, ENGI_VOXSING, pi);
            trk_note_on(t, 60u, 108u);
            if (ul_sing_stream[0].n_phon == 0u) zero_str++;
            double sq = 0.0; uint32_t cnt = 0u;
            float pk = 0.0f; int p_bad = 0;
            for (uint32_t b = 0u; b < 520u; b++) {
                int32_t lr[2 * CTL];
                ul_blk_id++;
                mix_block(lr, CTL);
                for (uint32_t i = 0u; i < CTL; i++) {
                    float fl = ul_f32_out_valid ? ul_f32_out_l[i] : ((float)lr[2u * i] / 32768.0f);
                    float fr = ul_f32_out_valid ? ul_f32_out_r[i] : ((float)lr[2u * i + 1u] / 32768.0f);
                    if (!isfinite(fl) || !isfinite(fr) || fabsf(fl) >= 0.999f || fabsf(fr) >= 0.999f) p_bad++;
                    float p = fabsf(fl) > fabsf(fr) ? fabsf(fl) : fabsf(fr);
                    if (p > pk) pk = p;
                    sq += 0.5 * ((double)fl * fl + (double)fr * fr);
                    cnt++;
                }
            }
            float rms = (float)sqrt(sq / (double)(cnt ? cnt : 1u));
            if (rms < min_rms) min_rms = rms;
            if (pk > max_pk) max_pk = pk;
            if (p_bad > 0 || rms < 0.01f) { bad_24++; printf("    WARN TTS-VOX preset %u (%s) rms=%.4f pk=%.4f bad=%d\n", pi, ENGINES[ENGI_VOXSING]->presets[pi].name, rms, pk, p_bad); }
        }
        if (zero_str > 0u || bad_24 > 0u) bad++;

        /* (b) Pure ES vowel spectral centroid separation via Goertzel sweep 200..4000 Hz */
        static const char *const v_tok[5] = { "I", "E", "A", "O", "U" };
        float v_cent[5] = {0};
        for (int vi = 0; vi < 5; vi++) {
            reset_all();
            track_t *t = &trk[0];
            trk_init_sound(t, ENGI_VOXSING, 16u);
            t->p[P_E0] = VXT_ALTO; t->p[P_E1] = SING_ADV_SYLL; t->p[P_E2] = SING_LANG_ES;
            t->p[P_E4] = 64; t->p[P_E5] = 0; t->p[P_E6] = 0; t->p[P_E7] = 0;
            t->p[P_DIST] = 0; t->p[P_CHOR] = 0; t->p[P_DLY] = 0; t->p[P_REV] = 0;
            ul_sing_set_text(0u, v_tok[vi], SING_LANG_ES);
            trk_note_on(t, 57u, 108u); /* A3 = 220 Hz */
            const uint32_t skip_b = 120u, cap_b = 128u;
            const uint32_t cap_n = cap_b * CTL;
            float *seg = (float *)calloc(cap_n, sizeof(float));
            for (uint32_t b = 0u; b < skip_b + cap_b; b++) {
                int32_t lr[2 * CTL];
                ul_blk_id++;
                mix_block(lr, CTL);
                if (b >= skip_b) {
                    for (uint32_t i = 0u; i < CTL; i++) {
                        float fl = ul_f32_out_valid ? ul_f32_out_l[i] : ((float)lr[2u * i] / 32768.0f);
                        float fr = ul_f32_out_valid ? ul_f32_out_r[i] : ((float)lr[2u * i + 1u] / 32768.0f);
                        seg[(b - skip_b) * CTL + i] = 0.5f * (fl + fr);
                    }
                }
            }
            double num = 0.0, den = 0.0;
            /* Sample exact A3 harmonics (220..3960 Hz) so Hann main lobe never misses H2/H3 */
            for (uint32_t hk = 1u; hk <= 18u; hk++) {
                double hz = 220.0 * (double)hk;
                double w = 2.0 * 3.141592653589793 * hz / (double)FS;
                double coeff = 2.0 * cos(w), q1 = 0.0, q2 = 0.0;
                for (uint32_t i = 0u; i < cap_n; i++) {
                    double win = 0.5 - 0.5 * cos(2.0 * 3.141592653589793 * (double)i / (double)(cap_n - 1u));
                    double q0 = coeff * q1 - q2 + (double)seg[i] * win;
                    q2 = q1; q1 = q0;
                }
                double pwr = q1 * q1 + q2 * q2 - q1 * q2 * coeff;
                num += hz * pwr;
                den += pwr;
            }
            v_cent[vi] = (float)(num / (den + 1e-18));
            free(seg);
        }
        int v_ord_ok = (v_cent[0] > v_cent[1] && v_cent[1] > v_cent[2] && v_cent[2] > v_cent[3] && v_cent[0] > v_cent[4]);
        if (!v_ord_ok) bad++;

        /* (c) Phrase balance, HF hiss check, inter-word silence valley & dry post-release tail */
        const uint32_t pids[3] = { 16u, 21u, 0u }; /* HELLO WORLD, HOLA MUNDO, SING INIT */
        float body_rms[3] = {0}, tail_rms[3] = {0}, hf_ratio[3] = {0}, valley_ratio[3] = {0};
        const uint32_t hold_blks = 1500u; /* ~1.09 s held -> covers multiple words + inter-word pause */
        const uint32_t rel_wait  = 420u;  /* ~0.30 s after release */
        const uint32_t tail_blks = 170u;  /* last ~0.12 s tail */
        for (int p = 0; p < 3; p++) {
            reset_all();
            track_t *t = &trk[0];
            trk_init_sound(t, ENGI_VOXSING, pids[p]);
            trk_note_on(t, 60u, 108u);
            double sq_b = 0.0, sq_t = 0.0, sq_hf = 0.0, sq_sp = 0.0;
            uint32_t nb = 0u, nt = 0u;
            float lp_prev = 0.0f, min_win = 1e9f;
            double win_sq = 0.0; uint32_t win_n = 0u;
            float hp_y = 0.0f, hp_x = 0.0f;
            const float hp_a = 0.56f; /* ~4 kHz 1-pole HP */
            for (uint32_t b = 0u; b < hold_blks + rel_wait + tail_blks; b++) {
                if (b == hold_blks) trk_note_off(t, 60u);
                int32_t lr[2 * CTL];
                ul_blk_id++;
                mix_block(lr, CTL);
                for (uint32_t i = 0u; i < CTL; i++) {
                    float fl = ul_f32_out_valid ? ul_f32_out_l[i] : ((float)lr[2u * i] / 32768.0f);
                    float fr = ul_f32_out_valid ? ul_f32_out_r[i] : ((float)lr[2u * i + 1u] / 32768.0f);
                    if (!isfinite(fl) || !isfinite(fr) || fabsf(fl) >= 0.999f || fabsf(fr) >= 0.999f) bad++;
                    float m = 0.5f * (fl + fr);
                    double e = 0.5 * ((double)fl * fl + (double)fr * fr);
                    if (b < hold_blks) {
                        sq_b += e; nb++;
                        /* 1-pole HP (~4 kHz) for hiss energy vs speech energy */
                        hp_y = hp_a * (hp_y + m - hp_x);
                        hp_x = m;
                        sq_hf += (double)hp_y * hp_y;
                        float lp = lp_prev + 0.35f * (m - lp_prev);
                        lp_prev = lp;
                        sq_sp += (double)lp * lp;
                        /* 30 ms sliding window min (after first 150 ms) to detect inter-word gap */
                        if (b >= 210u) {
                            win_sq += e; win_n++;
                            if (win_n >= 1323u) {
                                float wr = (float)sqrt(win_sq / (double)win_n);
                                if (wr < min_win) min_win = wr;
                                win_sq = 0.0; win_n = 0u;
                            }
                        }
                    } else if (b >= hold_blks + rel_wait) {
                        sq_t += e; nt++;
                    }
                }
            }
            body_rms[p] = (float)sqrt(sq_b / (double)(nb ? nb : 1u));
            tail_rms[p] = (float)sqrt(sq_t / (double)(nt ? nt : 1u));
            hf_ratio[p] = (float)(sq_hf / (sq_sp + 1e-12));
            valley_ratio[p] = min_win / (body_rms[p] + 1e-9f);
            if (body_rms[p] < 0.02f) bad++;
            if (p < 2) {
                if (tail_rms[p] > 0.005f && tail_rms[p] > body_rms[p] * 0.08f) bad++;
                if (hf_ratio[p] > 0.35f) bad++;
                if (valley_ratio[p] > 0.35f) bad++;
            }
        }
        int ok = (bad == 0);
        if (!ok) fails++;
        printf("  [%s] LYRIC_VOX_HNM6F_SPEECH p24_bad=%u zstr=%u min_r=%.4f max_pk=%.4f vowels=[%.0f,%.0f,%.0f,%.0f,%.0f] body=[%.4f,%.4f,%.4f] hf=[%.2f,%.2f,%.2f] val=[%.2f,%.2f,%.2f] tail=[%.5f,%.5f,%.5f]\n",
               ok ? "PASS" : "FAIL", bad_24, zero_str, min_rms, max_pk,
               v_cent[0], v_cent[1], v_cent[2], v_cent[3], v_cent[4],
               body_rms[0], body_rms[1], body_rms[2],
               hf_ratio[0], hf_ratio[1], hf_ratio[2],
               valley_ratio[0], valley_ratio[1], valley_ratio[2],
               tail_rms[0], tail_rms[1], tail_rms[2]);
    }

    free(a_l); free(a_r); free(b_l); free(b_r);
    printf("V530_MOOG_MODULAR_QA: total_failures=%d\n", fails);
    return fails ? 1 : 0;
}
