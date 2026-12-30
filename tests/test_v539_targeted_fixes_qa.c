/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * v5.39 Targeted Forensic Fixes QA (Gates T1..T5):
 *   T1: TEXTURA 10 ms sliding-DFT bubble/chirp detector across all 44 presets
 *   T2: ELEM BOUNCE BAR high-register balance (C4..C7) + BOW CELLO note-change noclick
 *   T3: COLLIDE-NL residual noise floor on METALLIC BOW DRONE & MAGNETIC SPRING
 *   T4: SLICE soft-knee transient punch loudness check (CHOP, STUTTER, BREAK AUTO, LO-FI HITS)
 *   T5: QUANTUM (24 presets) & MORPHO-RD (8 CA RULE / CELLULAR presets) pairwise diversity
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
{ (void)rank; (void)step; (void)note; (void)flags; (void)name12; return 0; }

#define FELUCCA_OTA 1
#define FELUCCA_FLASH 0
#define FELUCCA_ID "FM-1_400"
#define FL_IN(o, n, lo, hi) ((o) >= (lo) && (o) <= (hi) && (n) <= (hi) - (o))
#ifndef FELUCCA_VERSION
#define FELUCCA_VERSION "v5.39"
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

static void reset_all(void)
{
    uint32_t i;
    memset(trk, 0, sizeof trk);
    memset(eng_mem, 0, sizeof eng_mem);
    memset(&song, 0, sizeof song);
    memset(ul_dual_cfg, 0, sizeof ul_dual_cfg);
    memset(ul_ar_cfg, 0, sizeof ul_ar_cfg);
    memset(ul_ins3, 0, sizeof ul_ins3);
    memset(ul_mseg_cfg, 0, sizeof ul_mseg_cfg);
    memset(ul_showcase_active, 0, sizeof ul_showcase_active);
    memset(ul_mrd_cfg, 0, sizeof ul_mrd_cfg);
    fm6_init();
    mi_cld_clear();
    mi_bds_clear();
    mi_wrp_reset(0u);
    mi_wrp_vocoder_reset(0u);
    mi_bsv_rev_init(0u);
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
    x0x_off();
}

static void trk_init_sound(track_t *t, uint32_t e, uint32_t pi)
{
    int32_t warm[2 * CTL];
    set_engine_of(t, e);
    if (pi == PRESET_INIT_SLOT) clean_engine_of(t);
    else apply_preset_to(t, pi);
    t->engine = t->eng_req;
    mix_block(warm, CTL);
}

static void render_mono(uint32_t e, uint32_t pi, uint8_t note, uint8_t vel, float *buf, uint32_t nsamp)
{
    int32_t lr[2 * CTL];
    uint32_t done = 0u;
    reset_all();
    trk_init_sound(&trk[0], e, pi);
    trk_note_on(&trk[0], note, vel);
    while (done < nsamp) {
        uint32_t k, take = nsamp - done < CTL ? nsamp - done : CTL;
        ul_blk_id++;
        mix_block(lr, CTL);
        for (k = 0u; k < take; k++) {
            float fl = ul_f32_out_valid ? ul_f32_out_l[k] : ((float)lr[2u * k] / 32768.0f);
            float fr = ul_f32_out_valid ? ul_f32_out_r[k] : ((float)lr[2u * k + 1u] / 32768.0f);
            buf[done + k] = 0.5f * (fl + fr);
        }
        done += take;
    }
}

static float calc_rms(const float *buf, uint32_t n)
{
    double s = 0.0;
    for (uint32_t i = 0u; i < n; i++) s += (double)buf[i] * (double)buf[i];
    return (float)sqrt(s / (double)n);
}

static int cmp_float(const void *a, const void *b)
{
    float fa = *(const float *)a, fb = *(const float *)b;
    return (fa > fb) - (fa < fb);
}

/* Goertzel magnitude squared for 10 ms frame */
static float goertzel_pow(const float *x, uint32_t n, float freq_hz)
{
    float w = 2.0f * 3.141592653589793f * freq_hz / (float)FS;
    float coeff = 2.0f * cosf(w);
    float s0 = 0.0f, s1 = 0.0f, s2 = 0.0f;
    for (uint32_t i = 0u; i < n; i++) {
        float win = 0.5f - 0.5f * cosf(2.0f * 3.141592653589793f * (float)i / (float)n);
        s0 = x[i] * win + coeff * s1 - s2;
        s2 = s1;
        s1 = s0;
    }
    return s1 * s1 + s2 * s2 - coeff * s1 * s2;
}

static void extract_12band_vec(const float *x, uint32_t n, float out[13])
{
    static const float FREQS[12] = {
        110, 185, 290, 440, 660, 980, 1450, 2100, 3000, 4300, 6200, 9000
    };
    float p[12], sum = 1e-12f;
    uint32_t hop = n / 4u;
    for (uint32_t b = 0u; b < 12u; b++) {
        float acc = 0.0f;
        for (uint32_t h = 0u; h < 4u; h++)
            acc += sqrtf(goertzel_pow(x + h * hop, hop > 1024u ? 1024u : hop, FREQS[b]) + 1e-12f);
        p[b] = logf(acc + 1e-6f);
        sum += p[b];
    }
    float mean = sum / 12.0f, var = 0.0f;
    for (uint32_t b = 0u; b < 12u; b++) var += (p[b] - mean) * (p[b] - mean);
    float sd = sqrtf(var / 12.0f + 1e-6f);
    for (uint32_t b = 0u; b < 12u; b++) out[b] = (p[b] - mean) / sd;
    /* Temporal flux between first and last quarter RMS */
    float r0 = calc_rms(x, hop), r1 = calc_rms(x + 3u * hop, hop);
    out[12] = (r1 - r0) / (r0 + r1 + 1e-4f);
}

static float vec_dist(const float a[13], const float b[13])
{
    float d2 = 0.0f;
    for (uint32_t k = 0u; k < 13u; k++) { float d = a[k] - b[k]; d2 += d * d; }
    return sqrtf(d2);
}

int main(void)
{
    int fail = 0;
    mi_w3_bind_fx(&ul_w3_hooks);
    mi_w3_bind_synth(&ul_w3_hooks);
    mi_v220_bind_neural(&ul_v220_neural_hooks);

    /* T1: TEXTURA 10 ms sliding-DFT bubble/chirp detector across all 44 presets */
    {
        enum { N_SAMP = 66150, WIN = 441, NBINS = 36 };
        static float buf[N_SAMP];
        float freqs[NBINS];
        for (uint32_t b = 0u; b < NBINS; b++)
            freqs[b] = 450.0f * powf(3500.0f / 450.0f, (float)b / (float)(NBINS - 1));
        uint32_t non_water_bad = 0u;
        float max_non_water = 0.0f, max_rain_stream = 0.0f;
        uint32_t np = preset_shown(ENGI_TEXTURA);
        for (uint32_t pi = 0u; pi < np; pi++) {
            render_mono(ENGI_TEXTURA, pi, 60u, 110u, buf, N_SAMP);
            int biome = trk[0].p[P_E0];
            int tone_trk = trk[0].p[P_E2];
            int prev_pk_bin = -1;
            int run_len = 0, run_up = 0, blips = 0;
            for (uint32_t pos = 0u; pos + WIN <= N_SAMP; pos += WIN) {
                float pw[NBINS], sorted[NBINS];
                float pmax = 0.0f;
                int pbin = 0;
                for (uint32_t b = 0u; b < NBINS; b++) {
                    pw[b] = goertzel_pow(buf + pos, WIN, freqs[b]);
                    sorted[b] = pw[b];
                    if (pw[b] > pmax) { pmax = pw[b]; pbin = (int)b; }
                }
                qsort(sorted, NBINS, sizeof(float), cmp_float);
                float med = sorted[NBINS / 2] + 1e-10f;
                float ratio = pmax / med;
                /* True narrowband sinusoidal bubble bloop: isolated line (>3x above bins +-2) + sharp upward chirp (>=2 bins) */
                float left_nb = (pbin >= 2) ? pw[pbin - 2] : 0.0f;
                float right_nb = (pbin + 2 < (int)NBINS) ? pw[pbin + 2] : 0.0f;
                int narrow = (pmax > 3.5f * left_nb + 1e-9f) && (pmax > 3.5f * right_nb + 1e-9f);
                if (ratio > 25.0f && narrow && tone_trk <= 40 && biome != TX_BIOME_FIRE) {
                    if (prev_pk_bin >= 0 && pbin >= prev_pk_bin && pbin <= prev_pk_bin + 6) {
                        run_len++;
                        if (pbin >= prev_pk_bin + 2) run_up++;
                    } else {
                        if (run_len >= 2 && run_len <= 6 && run_up >= 1) blips++;
                        run_len = 1; run_up = 0;
                    }
                    prev_pk_bin = pbin;
                } else {
                    if (run_len >= 2 && run_len <= 6 && run_up >= 1) blips++;
                    prev_pk_bin = -1; run_len = 0; run_up = 0;
                }
            }
            float bps = (float)blips / 1.5f;
            if (biome == TX_BIOME_RAIN || biome == TX_BIOME_STREAM) {
                if (bps > max_rain_stream) max_rain_stream = bps;
            } else {
                if (bps > max_non_water) max_non_water = bps;
                if (bps > 0.7f) {
                    non_water_bad++;
                    printf("  [T1_BUBBLE] pi=%u (%s) biome=%d blips/s=%.2f\n", pi, ENGINES[ENGI_TEXTURA]->presets[pi].name, biome, bps);
                }
            }
        }
        int ok1 = (non_water_bad == 0u && max_rain_stream <= 2.7f);
        printf("[%s] T1_TEXTURA_BUBBLE np=%u non_water_bad=%u max_non_water=%.2f/s max_rain_stream=%.2f/s\n",
               ok1 ? "PASS" : "FAIL", np, non_water_bad, max_non_water, max_rain_stream);
        if (!ok1) fail = 1;
    }

    /* T2: ELEM BOUNCE BAR register balance (C4..C7) + BOW CELLO note-change noclick */
    {
        static float buf[22050];
        uint8_t notes[4] = { 60u, 72u, 84u, 96u };
        float rms[4];
        for (int i = 0; i < 4; i++) {
            render_mono(36u, 0u, notes[i], 110u, buf, 22050u);
            rms[i] = calc_rms(buf, 22050u);
        }
        float min_hi = rms[1] < rms[2] ? rms[1] : rms[2];
        if (rms[3] < min_hi) min_hi = rms[3];
        float ratio = rms[0] > 1e-6f ? (min_hi / rms[0]) : 0.0f;

        /* BOW CELLO rapid note changes + voice steal */
        reset_all();
        trk_init_sound(&trk[0], 36u, 8u);
        int32_t lr[2 * CTL];
        float prev_l = 0.0f, prev_r = 0.0f, max_dv = 0.0f;
        uint8_t mel[6] = { 48u, 55u, 60u, 50u, 62u, 48u };
        int have = 0;
        for (int m = 0; m < 6; m++) {
            trk_note_on(&trk[0], mel[m], 108u);
            for (int b = 0; b < 180; b++) {
                ul_blk_id++;
                mix_block(lr, CTL);
                for (uint32_t k = 0u; k < CTL; k++) {
                    float fl = (float)lr[2u * k] / 32768.0f;
                    float fr = (float)lr[2u * k + 1u] / 32768.0f;
                    if (have) {
                        float dl = fabsf(fl - prev_l), dr = fabsf(fr - prev_r);
                        if (dl > max_dv) max_dv = dl;
                        if (dr > max_dv) max_dv = dr;
                    }
                    prev_l = fl; prev_r = fr; have = 1;
                }
            }
            if (m > 0) trk_note_off(&trk[0], mel[m - 1]);
        }
        int ok2 = (ratio >= 0.48f && max_dv < 0.45f);
        printf("[%s] T2_ELEM BOUNCE_BAR C4=%.4f C5=%.4f C6=%.4f C7=%.4f (min/C4=%.2fx) | BOW_CELLO max_dv=%.4f\n",
               ok2 ? "PASS" : "FAIL", rms[0], rms[1], rms[2], rms[3], ratio, max_dv);
        if (!ok2) fail = 1;
    }

    /* T3: COLLIDE-NL clean high-band noise floor on METALLIC BOW DRONE (7) & MAGNETIC SPRING (28) */
    {
        static float buf[44100];
        uint32_t pis[2] = { 7u, 28u };
        int ok3 = 1;
        for (int idx = 0; idx < 2; idx++) {
            render_mono(86u, pis[idx], 60u, 110u, buf, 44100u);
            float e_tot = 1e-12f, e_hi = 0.0f;
            float freqs_hi[6] = { 3000, 4200, 5600, 7000, 8400, 9800 };
            for (uint32_t b = 0u; b < 6u; b++) e_hi += goertzel_pow(buf + 11025u, 16384u, freqs_hi[b]);
            float freqs_lo[6] = { 130, 261, 392, 523, 659, 1046 };
            for (uint32_t b = 0u; b < 6u; b++) e_tot += goertzel_pow(buf + 11025u, 16384u, freqs_lo[b]);
            float hratio = e_hi / (e_tot + e_hi);
            if (hratio >= 0.08f) ok3 = 0;
            printf("  COLLIDE-NL pi=%u (%s) hi_ratio=%.4f\n", pis[idx], ENGINES[86u]->presets[pis[idx]].name, hratio);
        }
        /* v5.66: Gate double-fade voice-steal clicks on MAGNETIC SPRING (pi=28) & TZFM-LPG poly steal */
        {
            static const uint8_t ns_mag[12] = { 60, 64, 67, 72, 60, 72, 48, 84, 60, 62, 64, 65 };
            int32_t lr[2 * CTL];
            float p1L = 0.0f, p2L = 0.0f, p1R = 0.0f, p2R = 0.0f, max_d2 = 0.0f;
            uint32_t samp = 0u;
            reset_all();
            trk_init_sound(&trk[0], 86u, 28u);
            for (int r = 0; r < 12; r++) {
                trk_note_on(&trk[0], ns_mag[r], 127u);
                for (int b = 0; b < 50; b++) {
                    ul_blk_id++; mix_block(lr, CTL);
                    for (uint32_t k = 0u; k < CTL; k++) {
                        float fl = ul_f32_out_valid ? ul_f32_out_l[k] : ((float)lr[2u * k] / 32768.0f);
                        float fr = ul_f32_out_valid ? ul_f32_out_r[k] : ((float)lr[2u * k + 1u] / 32768.0f);
                        if (samp >= 2u) {
                            float d2l = fabsf(fl - 2.0f * p1L + p2L);
                            float d2r = fabsf(fr - 2.0f * p1R + p2R);
                            if (d2l > max_d2) max_d2 = d2l;
                            if (d2r > max_d2) max_d2 = d2r;
                        }
                        p2L = p1L; p1L = fl; p2R = p1R; p1R = fr; samp++;
                    }
                }
                trk_note_off(&trk[0], ns_mag[r]);
                for (int b = 0; b < 10; b++) {
                    ul_blk_id++; mix_block(lr, CTL);
                    for (uint32_t k = 0u; k < CTL; k++) {
                        float fl = ul_f32_out_valid ? ul_f32_out_l[k] : ((float)lr[2u * k] / 32768.0f);
                        float fr = ul_f32_out_valid ? ul_f32_out_r[k] : ((float)lr[2u * k + 1u] / 32768.0f);
                        if (samp >= 2u) {
                            float d2l = fabsf(fl - 2.0f * p1L + p2L);
                            float d2r = fabsf(fr - 2.0f * p1R + p2R);
                            if (d2l > max_d2) max_d2 = d2l;
                            if (d2r > max_d2) max_d2 = d2r;
                        }
                        p2L = p1L; p1L = fl; p2R = p1R; p1R = fr; samp++;
                    }
                }
            }
            if (max_d2 >= 0.055f) ok3 = 0;
            printf("  COLLIDE-NL pi=28 diff-note retrigger maxD2=%.4f (limit <0.0550)\n", max_d2);
        }
        {
            static const uint8_t ns_tzfm[10] = { 48, 52, 55, 60, 64, 67, 72, 76, 79, 84 };
            int32_t lr[2 * CTL];
            float p1L = 0.0f, p2L = 0.0f, p1R = 0.0f, p2R = 0.0f, max_d2 = 0.0f;
            uint32_t samp = 0u;
            reset_all();
            trk_init_sound(&trk[0], 71u, 0u);
            for (int r = 0; r < 10; r++) {
                trk_note_on(&trk[0], ns_tzfm[r], 127u);
                for (int b = 0; b < 80; b++) {
                    ul_blk_id++; mix_block(lr, CTL);
                    for (uint32_t k = 0u; k < CTL; k++) {
                        float fl = ul_f32_out_valid ? ul_f32_out_l[k] : ((float)lr[2u * k] / 32768.0f);
                        float fr = ul_f32_out_valid ? ul_f32_out_r[k] : ((float)lr[2u * k + 1u] / 32768.0f);
                        if (samp >= 2u && b < 2) {
                            float d2l = fabsf(fl - 2.0f * p1L + p2L);
                            float d2r = fabsf(fr - 2.0f * p1R + p2R);
                            if (d2l > max_d2) max_d2 = d2l;
                            if (d2r > max_d2) max_d2 = d2r;
                        }
                        p2L = p1L; p1L = fl; p2R = p1R; p1R = fr; samp++;
                    }
                }
            }
            if (max_d2 >= 0.065f) ok3 = 0;
            printf("  TZFM-LPG pi=0 poly-steal boundary maxD2=%.4f (limit <0.0650)\n", max_d2);
        }
        {
            static const uint8_t ns_p2d[10] = { 48, 50, 52, 53, 55, 57, 59, 60, 48, 52 };
            int32_t lr[2 * CTL];
            float p1L = 0.0f, p2L = 0.0f, p1R = 0.0f, p2R = 0.0f, max_d2 = 0.0f;
            uint32_t samp = 0u;
            reset_all();
            trk_init_sound(&trk[0], 82u, 15u); /* AMBIENT PLATE PAD (smooth attack -> exposes double-fade clicks) */
            for (int r = 0; r < 10; r++) {
                trk_note_on(&trk[0], ns_p2d[r], 127u);
                for (int b = 0; b < 60; b++) {
                    ul_blk_id++; mix_block(lr, CTL);
                    for (uint32_t k = 0u; k < CTL; k++) {
                        float fl = ul_f32_out_valid ? ul_f32_out_l[k] : ((float)lr[2u * k] / 32768.0f);
                        float fr = ul_f32_out_valid ? ul_f32_out_r[k] : ((float)lr[2u * k + 1u] / 32768.0f);
                        if (samp >= 2u && r >= 1 && b == 0 && k < 2u) {
                            float d2l = fabsf(fl - 2.0f * p1L + p2L);
                            float d2r = fabsf(fr - 2.0f * p1R + p2R);
                            if (d2l > max_d2) max_d2 = d2l;
                            if (d2r > max_d2) max_d2 = d2r;
                        }
                        p2L = p1L; p1L = fl; p2R = p1R; p1R = fr; samp++;
                    }
                }
            }
            if (max_d2 >= 0.065f) ok3 = 0;
            printf("  PLATE-2D pi=15 poly-steal boundary maxD2=%.4f (limit <0.0650)\n", max_d2);
        }
        printf("[%s] T3_COLLIDE_NOISE\n", ok3 ? "PASS" : "FAIL");
        if (!ok3) fail = 1;
    }

    /* T4: SLICE soft-knee punch loudness (measure active 250 ms hit window, matching drum break crest) */
    {
        static float buf[44100];
        uint32_t pis[4] = { 0u, 1u, 2u, 7u };
        float sum = 0.0f;
        for (int i = 0; i < 4; i++) {
            render_mono(13u, pis[i], 60u, 110u, buf, 44100u);
            float r = calc_rms(buf, 11025u);
            sum += r;
            printf("  SLICE pi=%u (%s) hit250_rms=%.4f\n", pis[i], ENGINES[13u]->presets[pis[i]].name, r);
        }
        float avg = sum * 0.25f;
        int ok4 = (avg >= 0.110f);
        printf("[%s] T4_SLICE_LOUDNESS avg_hit250_rms=%.4f\n", ok4 ? "PASS" : "FAIL", avg);
        if (!ok4) fail = 1;
    }

    /* T5: QUANTUM (24) & MORPHO-RD (8 CA RULE / CELLULAR) pairwise spectral diversity */
    {
        static float buf[22050];
        float qvec[24][13];
        for (uint32_t i = 0u; i < 24u; i++) {
            render_mono(94u, i, 60u, 110u, buf, 22050u);
            extract_12band_vec(buf, 22050u, qvec[i]);
        }
        float q_sum = 0.0f, q_min = 99.0f;
        uint32_t q_pairs = 0u, q_mi = 0u, q_mj = 0u;
        for (uint32_t i = 0u; i < 24u; i++)
            for (uint32_t j = i + 1u; j < 24u; j++) {
                float d = vec_dist(qvec[i], qvec[j]);
                q_sum += d; if (d < q_min) { q_min = d; q_mi = i; q_mj = j; } q_pairs++;
            }
        float q_mean = q_sum / (float)q_pairs;
        printf("  QUANTUM closest pair: (%u %s, %u %s) d=%.3f\n",
               q_mi, ENGINES[94u]->presets[q_mi].name,
               q_mj, ENGINES[94u]->presets[q_mj].name, q_min);

        uint32_t mpis[8] = { 1u, 2u, 3u, 4u, 5u, 6u, 7u, 27u };
        float mvec[8][13];
        for (uint32_t i = 0u; i < 8u; i++) {
            render_mono(96u, mpis[i], 60u, 110u, buf, 22050u);
            extract_12band_vec(buf, 22050u, mvec[i]);
        }
        float m_sum = 0.0f, m_min = 99.0f;
        uint32_t m_pairs = 0u;
        for (uint32_t i = 0u; i < 8u; i++)
            for (uint32_t j = i + 1u; j < 8u; j++) {
                float d = vec_dist(mvec[i], mvec[j]);
                m_sum += d; if (d < m_min) m_min = d; m_pairs++;
            }
        float m_mean = m_sum / (float)m_pairs;

        int ok5 = (q_mean >= 1.30f && q_min >= 0.55f && m_mean >= 1.80f && m_min >= 0.60f);
        printf("[%s] T5_DIVERSITY QUANTUM(24) mean=%.3f min=%.3f | MORPHO_CA_CELL(8) mean=%.3f min=%.3f\n",
               ok5 ? "PASS" : "FAIL", q_mean, q_min, m_mean, m_min);
        if (!ok5) fail = 1;
    }

    printf("V539_TARGETED_FIXES_QA: %s\n", fail ? "FAIL" : "PASS");
    return fail;
}
