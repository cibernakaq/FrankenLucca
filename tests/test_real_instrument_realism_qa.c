/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 * Non-blocking Real-Instrument Realism Acoustics Probe (v5.27) */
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
#define FELUCCA_ID "FM-1_400"
#define FL_IN(o, n, lo, hi) ((o) >= (lo) && (o) <= (hi) && (n) <= (hi) - (o))
#ifndef FELUCCA_VERSION
#define FELUCCA_VERSION "v5.27"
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

static void reset_all(void)
{
    memset(trk, 0, sizeof trk);
    memset(&song, 0, sizeof song);
    memset(ul_dual_cfg, 0, sizeof ul_dual_cfg);
    memset(ul_ar_cfg, 0, sizeof ul_ar_cfg);
    memset(ul_ins3, 0, sizeof ul_ins3);
#ifdef UNLEASHED_UL_MODX_STATE_H
    ul_modx_reset_all();
#endif
    for (uint32_t i = 0u; i < G_COUNT; i++)
        song.g[i] = GP[i].def;
    song.g[G_BPM] = 120;
    song.master_q12 = MASTER_FULL;
    for (uint32_t ti = 0u; ti < NTRK; ti++) {
        track_defaults(&trk[ti]);
        trk[ti].p[P_LEVEL] = (ti == 0u) ? 104 : 0;
        trk[ti].p[P_PAN] = 64;
    }
    ul_mc.g13 = 8192;
    ul_duck_gain = 32768;
    ul_blk_id = 1u;
}

static void trk_init_sound(track_t *t, uint32_t e, uint32_t pi)
{
    int32_t warm[2 * CTL];
    set_engine_of(t, e);
    apply_preset_to(t, pi);
    t->p[P_ITYPE] = 0;
    t->p[P_IMIX] = 0;
    t->p[P_CHOR] = 0;
    t->p[P_DLY] = 0;
    t->p[P_REV] = 0;
    t->engine = t->eng_req;
    mix_block(warm, CTL);
}

static void render_note_metrics(uint32_t eng, uint32_t pi, uint8_t note, float *out_cent, float *out_roll, float *out_atk_ms, float *out_dec_ms, float *out_hnr)
{
    enum { N_SMP = 44100 };
    static float buf[N_SMP];
    int32_t lr[2 * CTL];
    uint32_t pos = 0u, blk;

    reset_all();
    track_t *t = &trk[0];
    song.sel = 0;
    trk_init_sound(t, eng, pi);
    t->p[P_VOICE] = V_POLY;
    trk_note_on(t, note, 110u);

    for (blk = 0u; blk < N_SMP / CTL; blk++) {
        if (blk == 512u) trk_note_off(t, note);
        ul_blk_id++;
        mix_block(lr, CTL);
        for (uint32_t i = 0u; i < CTL && pos < N_SMP; i++) {
            float fl = ul_f32_out_valid ? ul_f32_out_l[i] : ((float)lr[2u * i] / 32768.0f);
            float fr = ul_f32_out_valid ? ul_f32_out_r[i] : ((float)lr[2u * i + 1u] / 32768.0f);
            buf[pos++] = 0.5f * (fl + fr);
        }
    }

    float pk = 1e-6f;
    for (uint32_t i = 0u; i < N_SMP; i++) {
        float a = fabsf(buf[i]);
        if (a > pk) pk = a;
    }
    uint32_t atk_i = 0u, last_10_i = 0u;
    for (uint32_t i = 0u; i < N_SMP; i++) {
        if (atk_i == 0u && fabsf(buf[i]) >= pk * 0.60f) atk_i = i;
        if (fabsf(buf[i]) >= pk * 0.12f) last_10_i = i;
    }
    *out_atk_ms = (float)atk_i * (1000.0f / 44100.0f);
    *out_dec_ms = (float)(last_10_i > atk_i ? (last_10_i - atk_i) : 0u) * (1000.0f / 44100.0f);

    enum { NFFT = 512 };
    uint32_t start = atk_i + 1024u;
    if (start + NFFT > N_SMP) start = N_SMP - NFFT;
    float mag[NFFT / 2];
    float sum_m = 1e-9f, sum_fm = 0.0f, sum_e = 1e-9f, max_m = 0.0f;
    for (uint32_t k = 1u; k < NFFT / 2; k++) {
        float re = 0.0f, im = 0.0f;
        float w = 6.2831853f * (float)k / (float)NFFT;
        for (uint32_t n = 0u; n < NFFT; n++) {
            float win = 0.5f - 0.5f * cosf(6.2831853f * (float)n / (float)(NFFT - 1u));
            float s = buf[start + n] * win;
            re += s * cosf(w * (float)n);
            im -= s * sinf(w * (float)n);
        }
        float m = sqrtf(re * re + im * im);
        float f = (float)k * (44100.0f / (float)NFFT);
        mag[k] = m;
        sum_m += m;
        sum_fm += f * m;
        sum_e += m * m;
        if (m > max_m) max_m = m;
    }
    *out_cent = sum_fm / sum_m;
    float acc = 0.0f, roll = 44100.0f * 0.5f;
    for (uint32_t k = 1u; k < NFFT / 2; k++) {
        acc += mag[k] * mag[k];
        if (acc >= sum_e * 0.85f) {
            roll = (float)k * (44100.0f / (float)NFFT);
            break;
        }
    }
    *out_roll = roll;
    float top_e = 0.0f;
    for (uint32_t k = 1u; k < NFFT / 2; k++)
        if (mag[k] >= max_m * 0.15f) top_e += mag[k] * mag[k];
    float noise_e = sum_e - top_e;
    if (noise_e < 1e-8f) noise_e = 1e-8f;
    *out_hnr = 10.0f * log10f((top_e + 1e-8f) / noise_e);
}

int main(void)
{
    printf("engine,preset,name,centroid_hz,rolloff_hz,attack_ms,decay_ms,hnr_db\n");
    static const uint32_t PROBE_ENG[] = { ENGI_PHYS2, ENGI_PLATE_2D, ENGI_FAUNA, ENGI_VOXSING, ENGI_WIND_BOW, ENGI_BRASS_LIP, ENGI_WHEEL, ENGI_TAPETRON };
    for (uint32_t i = 0u; i < NELEM(PROBE_ENG); i++) {
        uint32_t e = PROBE_ENG[i];
        const engine_t *en = ENGINES[e];
        uint32_t step = en->npresets > 24u ? 2u : 1u;
        for (uint32_t p = 0u; p < en->npresets; p += step) {
            float c, r, a, d, h;
            render_note_metrics(e, p, 60u, &c, &r, &a, &d, &h);
            printf("%u,%u,\"%s\",%.1f,%.1f,%.1f,%.1f,%.1f\n", e, p, en->presets[p].name, c, r, a, d, h);
        }
    }
    return 0;
}
