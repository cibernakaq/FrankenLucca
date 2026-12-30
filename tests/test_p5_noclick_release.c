/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * #32 P5 Onset Click, End-of-Release Click, Pad Tail Duration & Descending Chord Test:
 *   - Exercises all 56 built-in P5 presets
 *   - Checks clean onset discontinuity on block 0..16 (incl. P5 MARIMBA, CLAV, PLUCK)
 *   - Checks rapid retrigger transitions for zero clicks
 *   - Checks short-tap release durations (incl. SLOW SWEEP & NOISE BREEZE) and
 *     tail-cutoff discontinuity across the final active/inactive voice boundary
 *   - Checks descending multi-note chord crossing F3 (53) for exact voice pitches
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
{
    (void)rank; (void)step; (void)note; (void)flags; (void)name12;
    return 0;
}

#define FELUCCA_OTA 1
#define FELUCCA_FLASH 0
#define FELUCCA_ID "FM-1_400"
#define FL_IN(o, n, lo, hi) ((o) >= (lo) && (o) <= (hi) && (n) <= (hi) - (o))
#ifndef FELUCCA_VERSION
#define FELUCCA_VERSION "v5.22"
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
    memset(eng_mem, 0, sizeof eng_mem);
    memset(eng_mem_owner, 0, sizeof eng_mem_owner);
    memset(ins, 0, sizeof ins);
    memset(ins_ul, 0, sizeof ins_ul);
    memset(ul_vitalis_dual, 0, sizeof ul_vitalis_dual);
    memset(ul_lfo_v100, 0, sizeof ul_lfo_v100);
    memset(ul_draw_flt, 0, sizeof ul_draw_flt);
    memset(ul_ins_v100, 0, sizeof ul_ins_v100);
    memset(&ul_scene_mat, 0, sizeof ul_scene_mat);
    memset(ul_user_dsp_cfg, 0, sizeof ul_user_dsp_cfg);
    memset(ul_smat, 0, sizeof ul_smat);
    memset(ul_smat_has, 0, sizeof ul_smat_has);
    memset(ul_dual_cfg, 0, sizeof ul_dual_cfg);
    memset(ul_ar_cfg, 0, sizeof ul_ar_cfg);
    memset(ul_ins3, 0, sizeof ul_ins3);
    memset(ul_mseg_cfg, 0, sizeof ul_mseg_cfg);
#ifdef UNLEASHED_UL_SHOWCASE_C
    memset(ul_showcase_active, 0, sizeof ul_showcase_active);
#endif
#ifdef UNLEASHED_UL_V220_ENGINES_H
    memset(ul_v220_hex_fallback, 0, sizeof ul_v220_hex_fallback);
    memset(ul_pulsar_vis, 0, sizeof ul_pulsar_vis);
    memset(ul_scanned_vis, 0, sizeof ul_scanned_vis);
    memset(ul_neural_vis, 0, sizeof ul_neural_vis);
#endif
    memset(ul_ain_ring, 0, sizeof ul_ain_ring);
    ul_ain_w = 0u;
    ul_ain_r = 0u;
    memset(grn_live_buf, 0, sizeof grn_live_buf);
    memset(grn_live_w, 0, sizeof grn_live_w);
    fm6_init();
    mi_cld_clear();
    mi_bds_clear();
    mi_wrp_reset(0u);
    mi_wrp_vocoder_reset(0u);
    mi_bsv_rev_init(0u);
    ul_master_f32_reset_state();
    for (i = 0u; i < G_COUNT; i++)
        song.g[i] = GP[i].def;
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
    if (pi == PRESET_INIT_SLOT) {
        clean_engine_of(t);
        trk_init_flag[trk_index(t)] = 1u;
    } else {
        apply_preset_to(t, pi);
    }
    t->engine = t->eng_req;
    mix_block(warm, CTL);
}

static int test_preset_onset_and_release(uint32_t pi)
{
    int32_t lr[2 * CTL];
    float prev_l = 0.0f, prev_r = 0.0f;
    float blk0_dx = 0.0f, b0_2_dx = 0.0f, onset_dx = 0.0f, end_dx = 0.0f, pk_all = 0.0f;
    float blk_dx_hist[64];
    int nan_c = 0, clip_c = 0;
    int end_blk = -1;
    const int hold_blks = (60 * FS) / (1000 * CTL);
    const int total_blks = (4500 * FS) / (1000 * CTL);
    uint32_t b, i;

    memset(blk_dx_hist, 0, sizeof blk_dx_hist);
    reset_all();
    trk_init_sound(&trk[0], ENGI_P5, pi);
    /* Disable sends for pure envelope/oscillator click & tail measurement */
    trk[0].p[P_DIST] = 0;
    trk[0].p[P_CHOR] = 0;
    trk[0].p[P_DLY] = 0;
    trk[0].p[P_REV] = 0;
    for (b = 0u; b < 8u; b++) {
        ul_blk_id++;
        mix_block(lr, CTL);
    }

    trk_note_on(&trk[0], 60u, 110u);
    for (b = 0u; b < (uint32_t)total_blks; b++) {
        if ((int)b == hold_blks)
            trk_note_off(&trk[0], 60u);
        ul_blk_id++;
        mix_block(lr, CTL);
        float blk_dx = 0.0f;
        for (i = 0u; i < CTL; i++) {
            float fl = ul_f32_out_valid ? ul_f32_out_l[i] : ((float)lr[2u * i] / 32768.0f);
            float fr = ul_f32_out_valid ? ul_f32_out_r[i] : ((float)lr[2u * i + 1u] / 32768.0f);
            if (!isfinite(fl) || !isfinite(fr)) { nan_c++; continue; }
            float al = fabsf(fl), ar = fabsf(fr);
            if (al > pk_all) pk_all = al;
            if (ar > pk_all) pk_all = ar;
            if (al >= 0.992f || ar >= 0.992f) clip_c++;
            float dvl = fabsf(fl - prev_l);
            float dvr = fabsf(fr - prev_r);
            float dv = dvl > dvr ? dvl : dvr;
            if (dv > blk_dx) blk_dx = dv;
            if (b == 0u && i == 0u && dv > blk0_dx) blk0_dx = dv;
            if (b < 2u && dv > b0_2_dx) b0_2_dx = dv;
            if (b < 16u && dv > onset_dx) onset_dx = dv;
            prev_l = fl;
            prev_r = fr;
        }
        blk_dx_hist[b & 63u] = blk_dx;
        int any_act = 0;
        for (uint32_t vi = 0u; vi < NVOICE; vi++) {
            if (trk[0].v[vi].active) { any_act = 1; break; }
        }
        if ((int)b >= hold_blks && !any_act && end_blk < 0)
            end_blk = (int)b;
        if (end_blk >= 0 && (int)b >= end_blk && (int)b <= end_blk + 4) {
            if (blk_dx > end_dx) end_dx = blk_dx;
        }
    }
    if (end_blk >= 1) {
        if (blk_dx_hist[(uint32_t)(end_blk - 1) & 63u] > end_dx)
            end_dx = blk_dx_hist[(uint32_t)(end_blk - 1) & 63u];
        if (blk_dx_hist[(uint32_t)end_blk & 63u] > end_dx)
            end_dx = blk_dx_hist[(uint32_t)end_blk & 63u];
    }
    float rel_s = (end_blk >= hold_blks) ? ((float)(end_blk - hold_blks) * CTL / (float)FS) : -1.0f;

    int fail = 0;
    if (nan_c > 0 || clip_c > 0) fail = 1;
    if (blk0_dx > 0.025f || b0_2_dx > 0.085f || onset_dx > 0.58f) fail = 2;
    if (pi == 20u && pk_all < 0.02f) fail = 3;
    if (end_blk < 0 || end_dx > 0.0020f) fail = 4;
    if (pi == 13u && (rel_s < 0.0f || rel_s > 1.15f)) fail = 5;
    if (pi == 14u && (rel_s < 0.0f || rel_s > 1.25f)) fail = 6;
    if ((pi == 8u || pi == 9u || pi == 10u || pi == 12u || pi == 15u || pi == 31u || pi == 46u || pi == 49u) &&
        (rel_s < 0.0f || rel_s > 2.20f))
        fail = 7;

    if (fail || pi == 0u || pi == 10u || pi == 12u || pi == 13u || pi == 14u || pi == 16u || pi == 18u || pi == 20u || pi == 22u || pi == 28u || pi == 31u || pi == 33u) {
        printf("P%02u %-17s pk=%.3f blk0Dx=%.5f b2Dx=%.4f onDx=%.4f endDx=%.5f rel=%.2fs %s(%d)\n",
               (unsigned)pi, P5S_PRESETS[pi].name, pk_all, blk0_dx, b0_2_dx, onset_dx, end_dx, rel_s,
               fail ? "FAIL" : "PASS", fail);
    }
    return fail;
}

static int test_rapid_retrigger(uint32_t pi)
{
    int32_t lr[2 * CTL];
    float prev_l = 0.0f, prev_r = 0.0f, prev2_l = 0.0f, prev2_r = 0.0f;
    float max_dv = 0.0f, retrig_edge_dv = 0.0f, retrig_d2 = 0.0f;
    int max_k = -1, max_b = -1, max_i = -1, max_off = 0;
    int k, b, i, nan_c = 0, clip_c = 0;
    reset_all();
    trk_init_sound(&trk[0], ENGI_P5, pi);
    for (k = 0; k < 8; k++) {
        trk_note_on(&trk[0], 60u + (uint32_t)((k % 3) * 4), 112u);
        for (b = 0; b < 45; b++) {
            ul_blk_id++;
            mix_block(lr, CTL);
            for (i = 0; i < (int)CTL; i++) {
                float fl = ul_f32_out_valid ? ul_f32_out_l[i] : ((float)lr[2u * i] / 32768.0f);
                float fr = ul_f32_out_valid ? ul_f32_out_r[i] : ((float)lr[2u * i + 1u] / 32768.0f);
                if (!isfinite(fl) || !isfinite(fr)) { nan_c++; continue; }
                if (fabsf(fl) >= 0.992f || fabsf(fr) >= 0.992f) clip_c++;
                if (k > 0 || b > 0 || i > 0) {
                    float dvl = fabsf(fl - prev_l), dvr = fabsf(fr - prev_r);
                    float dv = dvl > dvr ? dvl : dvr;
                    if (b == 0 && i == 0) {
                        if (dv > retrig_edge_dv) retrig_edge_dv = dv;
                        if (k > 0) {
                            float d2l = fabsf(fl - 2.0f * prev_l + prev2_l);
                            float d2r = fabsf(fr - 2.0f * prev_r + prev2_r);
                            float d2 = d2l > d2r ? d2l : d2r;
                            if (d2 > retrig_d2) retrig_d2 = d2;
                        }
                    }
                    if (dv > max_dv) { max_dv = dv; max_k = k; max_b = b; max_i = i; max_off = 0; }
                }
                prev2_l = prev_l; prev2_r = prev_r;
                prev_l = fl; prev_r = fr;
            }
        }
        trk_note_off(&trk[0], 60u + (uint32_t)((k % 3) * 4));
        for (b = 0; b < 15; b++) {
            ul_blk_id++;
            mix_block(lr, CTL);
            for (i = 0; i < (int)CTL; i++) {
                float fl = ul_f32_out_valid ? ul_f32_out_l[i] : ((float)lr[2u * i] / 32768.0f);
                float fr = ul_f32_out_valid ? ul_f32_out_r[i] : ((float)lr[2u * i + 1u] / 32768.0f);
                if (!isfinite(fl) || !isfinite(fr)) { nan_c++; continue; }
                if (fabsf(fl) >= 0.992f || fabsf(fr) >= 0.992f) clip_c++;
                {
                    float dvl = fabsf(fl - prev_l), dvr = fabsf(fr - prev_r);
                    float dv = dvl > dvr ? dvl : dvr;
                    if (dv > max_dv) { max_dv = dv; max_k = k; max_b = b; max_i = i; max_off = 1; }
                }
                prev2_l = prev_l; prev2_r = prev_r;
                prev_l = fl; prev_r = fr;
            }
        }
    }
    int fail = (nan_c > 0 || clip_c > 0 || retrig_edge_dv > 0.036f || retrig_d2 > 0.020f || max_dv > 0.55f);
    printf("RETRIG P%02u %-16s edgeDv=%.5f d2=%.5f maxDv=%.4f @(k=%d %s b=%d i=%d) nan=%d clip=%d %s\n",
           (unsigned)pi, P5S_PRESETS[pi].name, retrig_edge_dv, retrig_d2, max_dv, max_k, max_off ? "off" : "on", max_b, max_i, nan_c, clip_c, fail ? "FAIL" : "PASS");
    return fail;
}

static int test_descending_chord_across_f3(void)
{
    static const uint8_t notes[6] = { 67u, 64u, 60u, 55u, 52u, 48u };
    int32_t lr[2 * CTL];
    int k, b, found = 0;
    reset_all();
    trk_init_sound(&trk[0], ENGI_P5, 20u);
    for (k = 0; k < 6; k++) {
        trk_note_on(&trk[0], notes[k], 100u);
        for (b = 0; b < 10; b++) {
            ul_blk_id++;
            mix_block(lr, CTL);
        }
    }
    for (k = 0; k < 6; k++) {
        int hit = 0;
        for (b = 0; b < (int)NVOICE; b++) {
            if (trk[0].v[b].active && trk[0].v[b].note == notes[k] &&
                trk[0].v[b].pitch16 == (int32_t)notes[k] * 16) {
                hit = 1;
                break;
            }
        }
        if (hit) found++;
    }
    int fail = (found != 6);
    printf("CHORD DESC F3 CROSSING: matched=%d/6 %s\n", found, fail ? "FAIL" : "PASS");
    return fail;
}

static int test_p5_home_param_sync(void)
{
    int32_t lr[2 * CTL];
    reset_all();
    trk_init_sound(&trk[0], ENGI_P5, 1u); /* REV4 BRASS */
    const p5s_patch_t *pp = p5s_patch_of(&trk[0]);
    int ok_load = (trk[0].p[P_E0] == (int16_t)p5s_val(pp->raw, P5S_CUTOFF)) &&
                  (trk[0].p[P_E6] == (int16_t)p5s_val(pp->raw, P5S_LEVEL_A)) &&
                  (trk[0].p[P_E0] != 0 || trk[0].p[P_E6] != 0);
    int16_t new_cut = (int16_t)(trk[0].p[P_E0] > 60 ? trk[0].p[P_E0] - 20 : trk[0].p[P_E0] + 20);
    trk[0].p[P_E0] = new_cut;
    mix_block(lr, CTL);
    int ok_mir = (p5s_patch_of(&trk[0])->raw[P5S_CUTOFF] == (uint8_t)new_cut);
    int fail = !(ok_load && ok_mir);
    printf("P5 HOME SYNC: load=%d mirror=%d cut=%d levelA=%d %s\n",
           ok_load, ok_mir, (int)trk[0].p[P_E0], (int)trk[0].p[P_E6], fail ? "FAIL" : "PASS");
    return fail;
}

int main(void)
{
    uint32_t pi, fails = 0u, n = (uint32_t)NELEM(P5S_PRESETS);
    setvbuf(stdout, NULL, _IONBF, 0);
    mi_w3_bind_fx(&ul_w3_hooks);
    mi_w3_bind_synth(&ul_w3_hooks);
#ifdef UNLEASHED_UL_V220_ENGINES_H
    mi_v220_bind_neural(&ul_v220_neural_hooks);
#endif
    printf("=== #32 P5 All-%u-Preset No-Click & Release Audit ===\n", (unsigned)n);
    for (pi = 0u; pi < n; pi++) {
        if (test_preset_onset_and_release(pi))
            fails++;
    }
    fails += (uint32_t)test_rapid_retrigger(16u);
    fails += (uint32_t)test_rapid_retrigger(19u);
    fails += (uint32_t)test_rapid_retrigger(20u);
    fails += (uint32_t)test_descending_chord_across_f3();
    fails += (uint32_t)test_p5_home_param_sync();
    printf("P5 AUDIT SUMMARY: presets=%u, fails=%u\n", (unsigned)n, (unsigned)fails);
    return fails ? 1 : 0;
}
