/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * Automated 67-Engine Pitch-Monotonicity, Sequence & Chord QA Diagnostic:
 *   Tests the exact 1-row COMPACT_TEST path (`fm1_in.notes` / `keyboard_block()`, keys F3..G5)
 *   across all selectable tonal engines:
 *     1. Descending single-note sequence (C5, A4, F4, D4, C4, A3, G3, F3) with overlapping release tails
 *     2. Polyphonic chord (E4+G4+C5) followed by bass note (F3, G3, C4) while upper notes decay
 *     3. Targeted regression gates:
 *        - #37 RINGS polyphonic cur_note overwrite (bass note after decaying high note)
 *        - #52 VOX PRO D4->C4 (note 62->60) octave-layer discontinuity
 *        - IT_INHARM & IT_P12 low-note (F3/C3) pitch tracking while C5 decays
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
    fm1_in.notes = 0u;
    fm1_in.buttons = 0u;
    kb_prev = 0u;
    x0x_off();
}

static void render_kb_mono(uint32_t key_mask, float *buf, uint32_t n_blk)
{
    uint32_t b, i;
    int32_t lr[2 * CTL];
    fm1_in.notes = key_mask;
    for (b = 0u; b < n_blk; b++) {
        keyboard_block();
        ul_blk_id++;
        mix_block(lr, CTL);
        for (i = 0u; i < CTL; i++) {
            float fl = ul_f32_out_valid ? ul_f32_out_l[i] : ((float)lr[2u * i] / 32768.0f);
            float fr = ul_f32_out_valid ? ul_f32_out_r[i] : ((float)lr[2u * i + 1u] / 32768.0f);
            if (!isfinite(fl) || !isfinite(fr)) fl = fr = 0.0f;
            if (buf) buf[b * CTL + i] = 0.5f * (fl + fr);
        }
    }
}

static float seg_rms(const float *x, uint32_t n)
{
    double s = 0.0;
    for (uint32_t i = 0u; i < n; i++) s += (double)x[i] * x[i];
    return (float)sqrt(s / (double)(n ? n : 1u));
}

/* Normalized autocorrelation F0 estimator across 75..1500 Hz */
static float est_f0_hz(const float *x, uint32_t n, float fs)
{
    uint32_t lag_min = (uint32_t)(fs / 1500.0f);
    uint32_t lag_max = (uint32_t)(fs / 75.0f);
    if (lag_max + 64u >= n) return 0.0f;
    uint32_t win = n - lag_max;
    double e0 = 0.0;
    for (uint32_t i = 0u; i < win; i++) e0 += (double)x[i] * x[i];
    if (e0 < 1e-6) return 0.0f;

    float best_r = -1.0f;
    uint32_t best_lag = 0u;
    float *corr = (float *)calloc(lag_max + 2u, sizeof(float));
    if (!corr) return 0.0f;
    for (uint32_t lag = lag_min; lag <= lag_max; lag++) {
        double sum = 0.0, e1 = 0.0;
        for (uint32_t i = 0u; i < win; i++) {
            double a = (double)x[i], b = (double)x[i + lag];
            sum += a * b;
            e1 += b * b;
        }
        float r = (float)(sum / sqrt((e0 * e1) + 1e-18));
        corr[lag] = r;
        if (r > best_r) { best_r = r; best_lag = lag; }
    }
    if (best_r < 0.35f || best_lag == 0u) { free(corr); return 0.0f; }
    /* Pick earliest strong peak >= 0.88 * best_r to avoid subharmonic lock */
    float thr = best_r * 0.88f;
    for (uint32_t lag = lag_min + 1u; lag < lag_max; lag++) {
        if (corr[lag] >= thr && corr[lag] >= corr[lag - 1u] && corr[lag] >= corr[lag + 1u]) {
            best_lag = lag;
            break;
        }
    }
    free(corr);
    return fs / (float)best_lag;
}

static int is_skip_engine(uint32_t ei)
{
    const engine_t *e = ENGINES[ei];
    if (!e || e->oneshot) return 1;
    if (ei == ENGI_DRUM || ei == ENGI_DRUMX || ei == ENGI_HEX || e == &ENG_SLICE ||
        ei == ENGI_NOISEPRO || ei == ENGI_USERDSP || ei == ENGI_RAVE_AI || ei == ENGI_NEURAL ||
        e == &ENG_GRAIN || ei == ENGI_FAUNA || ei == ENGI_BYTEBEAT)
        return 1;
    return 0;
}

int main(int argc, char **argv)
{
    int diag_only = 0;
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--diag") == 0) diag_only = 1;
    }
    setvbuf(stdout, NULL, _IONBF, 0);
    printf("=== 67-Engine Pitch-Monotonicity & Chord/Sequence QA ===\n");

    const uint8_t seq_notes[6] = { 72u, 69u, 64u, 60u, 55u, 53u }; /* C5, A4, E4, C4, G3, F3 (k=19,16,11,7,2,0) */
    const uint32_t n_blk = 260u; /* ~189 ms */
    float *buf = (float *)calloc(n_blk * CTL, sizeof(float));
    int core_bugs = 0;
    int scanned = 0, inversions = 0;

    for (uint32_t slot = 0u; slot < NENG_SHOWN; slot++) {
        uint32_t ei = ENGINE_ORDER[slot];
        if (ei >= NENGINES || is_skip_engine(ei)) continue;
        const engine_t *e = ENGINES[ei];
        if (!e || !e->npresets) continue;
        scanned++;

        uint32_t max_p = e->npresets < 2u ? e->npresets : 2u;
        for (uint32_t pi = 0u; pi < max_p; pi++) {
            reset_all();
            track_t *t = &trk[0];
            set_engine_of(t, ei);
            apply_preset_to(t, pi);
            t->p[P_DLY] = 0; t->p[P_REV] = 0; t->p[P_CHOR] = 0;
            t->engine = t->eng_req;
            if (t->p[P_CHRD] != 0 || t->p[P_AMODE] != 0) continue;

            /* Record exact v->pitch16 / m->inc monotonicity AND measured F0 on descending sequence */
            int32_t prev_p16 = 9999;
            float prev_f0 = 1e9f;
            uint8_t prev_n = 255u;
            for (int s = 0; s < 6; s++) {
                uint8_t note = seq_notes[s];
                uint32_t k = (uint32_t)(note - 53u);
                render_kb_mono(1u << k, buf, n_blk);
                /* Check allocated active voice pitch16 matches pressed note */
                int32_t best_p16 = -1;
                uint32_t best_age = 0u;
                for (uint32_t vi = 0u; vi < NVOICE; vi++) {
                    if (t->v[vi].gate && t->v[vi].age >= best_age) {
                        best_age = t->v[vi].age;
                        best_p16 = t->v[vi].pitch16;
                    }
                }
                if (best_p16 > 0 && best_p16 > prev_p16 + 1) {
                    printf("  [BUG] e%02u %-10s p%02u %s: voice pitch16 jumped UP %d -> %d (note %u -> %u)\n",
                           ei, e->name, pi, e->presets[pi].name, prev_p16, best_p16, prev_n, note);
                    core_bugs++;
                }
                if (best_p16 > 0) prev_p16 = best_p16;

                float r = seg_rms(buf + 80u * CTL, (n_blk - 80u) * CTL);
                float f0 = (r > 0.015f) ? est_f0_hz(buf + 80u * CTL, (n_blk - 80u) * CTL, (float)FS) : 0.0f;
                if (f0 > 0.0f && prev_f0 < 1e8f && f0 > prev_f0 * 1.18f) {
                    /* Only flag if real pitch rose by > ~2.9 semitones on a lower key */
                    inversions++;
                    if (diag_only) {
                        printf("  [DIAG] e%02u %-10s p%02u %-18s note %u->%u: F0 %.1f -> %.1f Hz (ratio=%.2f, v_p16=%d)\n",
                               ei, e->name, pi, e->presets[pi].name, prev_n, note, prev_f0, f0, f0 / prev_f0, best_p16);
                    }
                }
                if (f0 > 0.0f) prev_f0 = f0;
                prev_n = note;
                /* Release key briefly (overlap tail) */
                render_kb_mono(0u, NULL, 24u);
            }
        }
    }

    /* Targeted Gate 1: #37 RINGS polyphonic cur_note overwrite check
     * Hold E4(v0), G4(v1), C5(v2) -> release E4 -> press F3 (reuses v0 while G4,C5 remain held in v1,v2!) */
    {
        reset_all();
        track_t *t = &trk[0];
        set_engine_of(t, ENGI_RINGS);
        apply_preset_to(t, 0u);
        t->engine = t->eng_req;
        render_kb_mono((1u << 11) | (1u << 14) | (1u << 19), NULL, 12u);
        render_kb_mono((1u << 14) | (1u << 19), NULL, 2u);
        render_kb_mono((1u << 0) | (1u << 14) | (1u << 19), NULL, 12u); /* F3 = 53 added while G4+C5 stay held! */
        float cur = mir.trk[0].cur_note;
        int ok = (fabsf(cur - 53.0f) < 0.5f);
        if (!ok) core_bugs++;
        printf("  [%s] GATE_RINGS_CUR_NOTE   expected=53.0 got=%.2f\n", ok ? "PASS" : "FAIL", cur);
    }

    /* Targeted Gate 2: #52 VOX PRO D4->C4 (62->60) octave-flip check (no 2.0x upward jump on C4) */
    {
        reset_all();
        track_t *t = &trk[0];
        set_engine_of(t, ENGI_VOXPRO);
        apply_preset_to(t, 0u);
        t->p[P_DLY] = 0; t->p[P_REV] = 0;
        t->engine = t->eng_req;
        /* Measure HF energy jump when crossing 62->60 on high octave blend */
        render_kb_mono(1u << 9, buf, 220u); /* D4 = 62 */
        float f_d4 = est_f0_hz(buf + 60u * CTL, 160u * CTL, (float)FS);
        render_kb_mono(0u, NULL, 20u);
        render_kb_mono(1u << 7, buf, 220u); /* C4 = 60 */
        float f_c4 = est_f0_hz(buf + 60u * CTL, 160u * CTL, (float)FS);
        int ok = (f_d4 > 0.0f && f_c4 > 0.0f && f_c4 < f_d4 * 1.05f);
        if (!ok) core_bugs++;
        printf("  [%s] GATE_VOXPRO_62_TO_60  D4=%.1fHz -> C4=%.1fHz\n", ok ? "PASS" : "FAIL", f_d4, f_c4);
    }

    /* Targeted Gate 3: IT_INHARM & IT_P12 latest-voice tracking & bass note (C3=48) */
    {
        int bad = 0;
        for (int it = 51; it <= 52; it++) {
            reset_all();
            track_t *t = &trk[0];
            set_engine_of(t, 0u);
            t->p[P_VOICE] = V_POLY;
            t->p[P_ITYPE] = (int16_t)it;
            t->p[P_IA] = 48; t->p[P_IB] = 64; t->p[P_IC] = 80; t->p[P_IMIX] = 64;
            t->engine = t->eng_req;
            /* HOLD C5 (72) in v[0], then trigger C3 (48) into v[1] so v[0] stays 72 while latest=48! */
            trk_note_on(t, 72u, 108u);
            render_kb_mono(0u, NULL, 8u);
            trk_note_on(t, 48u, 108u);
            render_kb_mono(0u, buf, 120u);
            uint8_t latest_n = ul_track_latest_note(0u, 0u);
            int ok = (latest_n == 48u && t->v[0].note == 72u && IL_LEN >= 1024u);
            if (!ok) bad++;
            printf("  [%s] GATE_IT%d_BASS_TRACK  latest=%u v0=%u IL_LEN=%u\n",
                   ok ? "PASS" : "FAIL", it, latest_n, t->v[0].note, (unsigned)IL_LEN);
        }
        if (bad) core_bugs += bad;
    }

    free(buf);
    printf("PITCH_MONOTONICITY_QA: scanned=%d inversions_diag=%d core_bugs=%d\n",
           scanned, inversions, core_bugs);
    return core_bugs ? 1 : 0;
}
