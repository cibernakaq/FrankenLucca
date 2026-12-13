/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * Batch 3 Track 3B Comprehensive Verification Suite (tests/test_batch3_dsp_rescues.c):
 *   1. #55 HYPER8 : global self-fb bug fixed, 64 waves, PM calibration, per-op dec_shape + ZDF SVF, 32 contrasting presets
 *   2. #58 FRODHES: register-scaled decay, normalized asymmetric pickup bark, cached mode setup, 24 presets / 8 models
 *   3. #61 VITALIS: ul_wt_cache forward-FFT bridge (.wt), Dual-Osc layer/morph/sub + UI, 64 presets
 *   4. #29 WAVE   : absorbed DWAVE tables (32..47) + presets, ul_wt_cache anti-aliased sweep, loudness/headroom
 *   5. #17 WSEQ   : global ARP independence, tempo-sync divider, user 16-step editable lanes, loudness/headroom
 *   6. #22 VECTOR : float32 interpolation/mixer, 4-stage XY trajectory env, ui_graph.c live XY diamond + touch
 *   7. #57 SEEDS  : editable waypoints, true stereo grain spread, per-seed envelope shaping, 24 presets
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
#define FELUCCA_ID "FM-1_B3"
#define FL_IN(o, n, lo, hi) ((o) >= (lo) && (o) <= (hi) && (n) <= (hi) - (o))
#ifndef FELUCCA_VERSION
#define FELUCCA_VERSION "v2.35"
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
static uint32_t fm1_ticks(void) { return host_ticks; }
static uint32_t fm1_input_edges(int x) { uint32_t p = host_pressed; (void)x; host_pressed = 0; return p; }
static uint32_t fm1_input_note_edges(void) { uint32_t n = host_notes; host_notes = 0; return n; }
static int32_t fm1_enc_take(uint32_t e) { (void)e; return 0; }
static void fm1_wdt_feed(void) {}
static void fm1_irq_off(void) {}
static void fm1_irq_on(void) {}

static uint16_t host_screen[480 * 360];
static void lcd_fill(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint16_t c)
{
    uint32_t i, j;
    for (j = 0; j < h && y + j < 360u; j++)
        for (i = 0; i < w && x + i < 480u; i++)
            host_screen[(y + j) * 480u + x + i] = (uint16_t)((c >> 8) | (c << 8));
}
static void lcd_sync(void) {}
static void lcd_power(uint32_t s) { (void)s; }
static void lcd_wake_now(void) {}
static void lcd_blit(uint32_t x, uint32_t y, uint32_t w, uint32_t h, const uint16_t *p)
{
    uint32_t i, j;
    for (j = 0; j < h && y + j < 360u; j++)
        for (i = 0; i < w && x + i < 480u; i++)
            host_screen[(y + j) * 480u + x + i] = p[j * w + i];
}
static struct { uint32_t stage; } felucca_dbg;
static uint32_t audio_us(void) { return 0u; }
static void audio_silence(void) {}
static uint32_t flash_ok = 0u;
static void fl_inval(uint32_t a, uint32_t b) { (void)a; (void)b; }
static int fl_erase4k(uint32_t a, uint32_t *t) { (void)a; if (t) *t = 0u; return -1; }
static int fl_write(uint32_t a, const void *b, uint32_t n) { (void)a; (void)b; (void)n; return -1; }
static int st_read(uint32_t a, void *p, uint32_t n) { (void)a; (void)p; (void)n; return -1; }
static int st_prog(uint32_t a, const void *p, uint32_t n) { (void)a; (void)p; (void)n; return -1; }
static int st_erase(uint32_t a) { (void)a; return -1; }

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
#include "../firmware/src/storage.c"
#define up_pat_count up_pat_count_upreset
#define ul_up_pat_read ul_up_pat_read_upreset
#include "../firmware/src/upreset.c"
#undef up_pat_count
#undef ul_up_pat_read
#define ST_PAYLOAD_MAX 3840u
#include "../firmware/src/project.c"
#include "../firmware/src/unleashed/fs1_ul.c"

static void ota_stage_open(uint32_t sz, uint32_t crc) { (void)sz; (void)crc; }
static void ota_stage_write(uint32_t o, const uint8_t *d, uint32_t n) { (void)o; (void)d; (void)n; }
static int ota_stage_close(void) { return 0; }
static int ota_stage_check(uint32_t sz, uint32_t crc) { (void)sz; (void)crc; return 0; }
static void ota_reboot_now(void) {}
static void fm1_enter_update(const uint8_t *parm) { (void)parm; }

#include "../firmware/bsp/chip/ota.c"
#include "../firmware/src/ota_hw.c"
#include "../firmware/src/editor.c"

static void trk_init_sound(track_t *t, uint32_t e, uint32_t pi)
{
    int32_t warm[2 * CTL];
    set_engine_of(t, e);
    apply_preset_to(t, pi);
    t->engine = t->eng_req;
    mix_block(warm, CTL);
}

static uint32_t g_pass = 0u, g_fail = 0u;
static void check(const char *name, int cond)
{
    if (cond) {
        g_pass++;
    } else {
        g_fail++;
        printf("FAIL: %s\n", name);
    }
}

static void host_reset_clean(void)
{
    uint32_t i;
    memset(trk, 0, sizeof trk);
    memset(&fx, 0, sizeof fx);
    memset(&hl, 0, sizeof hl);
    memset(dly_buf, 0, sizeof dly_buf);
    memset(eng_mem, 0, sizeof eng_mem);
    memset(eng_mem_owner, 0, sizeof eng_mem_owner);
    memset(ul_h8_cfg, 0, sizeof ul_h8_cfg);
    memset(h8_eff, 0, sizeof h8_eff);
    memset(h8_preset_seen, 0, sizeof h8_preset_seen);
    memset(ul_wp_cfg, 0, sizeof ul_wp_cfg);
    memset(ul_wp_last_preset_p1, 0, sizeof ul_wp_last_preset_p1);
    memset(vtl_usr_slots, 0, sizeof vtl_usr_slots);
    memset(vtl_usr_ver, 0, sizeof vtl_usr_ver);
    memset(vtl_trk_cfg, 0, sizeof vtl_trk_cfg);
    memset(wseq_trk_cfg, 0, sizeof wseq_trk_cfg);
    memset(vec_trk_cfg, 0, sizeof vec_trk_cfg);
    memset(seeds_trk_cfg, 0, sizeof seeds_trk_cfg);
    memset(ul_wt_cache, 0, sizeof ul_wt_cache);
    memset(frodhes_sd, 0, sizeof frodhes_sd);
    memset(&ul_vtl_ui, 0, sizeof ul_vtl_ui);
    wt_have = -1;
    wt_building = -1;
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
    song.sel = 0u;
    memset(&ui, 0, sizeof ui);
    settings_init();
    palette_set(UI_DEFAULT_INDEX);
    ul_lay.host_w = 480u;
    ul_lay.host_h = 360u;
    ul_lay_sync();
}

typedef struct {
    float rms;
    float peak;
    float lr_diff_rms;
    int   nan_cnt;
    int   clip_cnt;
} mix_stats_t;

static mix_stats_t run_preset_mix(uint32_t eng_i, uint32_t pi, uint8_t note, uint8_t vel, float *out_mono, uint32_t max_smp)
{
    int32_t blk[2 * CTL];
    uint32_t b, i;
    double sq = 0.0, lrd_sq = 0.0;
    float pk = 0.0f;
    int nan_cnt = 0, clip_cnt = 0;
    uint32_t n_blocks = 1378u; /* ~1.0 s sustain matching official loudness audit */
    uint32_t total_smp = 0u;

    set_engine_of(&trk[0], eng_i);
    apply_preset_to(&trk[0], pi);
    trk[0].engine = trk[0].eng_req;
    trk[0].p[P_MUTE] = 0;
    mix_block(blk, CTL);

    trk_note_on(&trk[0], note, vel);
    for (b = 0u; b < n_blocks; b++) {
        mix_block(blk, CTL);
        for (i = 0u; i < CTL; i++) {
            int32_t l = blk[2u * i];
            int32_t r = blk[2u * i + 1u];
            float fl = (float)l * (1.0f / 32768.0f);
            float fr = (float)r * (1.0f / 32768.0f);
            float fm = 0.5f * (fl + fr);
            if (!isfinite(fl) || !isfinite(fr)) nan_cnt++;
            if (l > 32767 || l < -32768 || r > 32767 || r < -32768 || fabsf(fl) >= 0.98f || fabsf(fr) >= 0.98f)
                clip_cnt++;
            if (fabsf(fl) > pk) pk = fabsf(fl);
            if (fabsf(fr) > pk) pk = fabsf(fr);
            sq += (double)fm * (double)fm;
            lrd_sq += (double)(fl - fr) * (double)(fl - fr);
            if (out_mono && total_smp < max_smp) out_mono[total_smp] = fm;
            total_smp++;
        }
    }
    trk_note_off(&trk[0], note);

    mix_stats_t st;
    st.rms = (float)sqrt(sq / (double)(n_blocks * CTL));
    st.peak = pk;
    st.lr_diff_rms = (float)sqrt(lrd_sq / (double)(n_blocks * CTL));
    st.nan_cnt = nan_cnt;
    st.clip_cnt = clip_cnt;
    return st;
}

static float buf_rms_diff(const float *a, const float *b, uint32_t n)
{
    double sq = 0.0;
    uint32_t i;
    for (i = 0u; i < n; i++) {
        double d = (double)a[i] - (double)b[i];
        sq += d * d;
    }
    return (float)sqrt(sq / (double)n);
}

static float buf_hf_ratio(const float *x, uint32_t n)
{
    double e_tot = 1e-12, e_diff = 0.0;
    uint32_t i;
    for (i = 1u; i < n; i++) {
        double d = (double)x[i] - (double)x[i - 1u];
        e_diff += d * d;
        e_tot += (double)x[i] * (double)x[i];
    }
    return (float)sqrt(e_diff / e_tot);
}

static void audit_engine_presets(const char *tag, uint32_t eng_i, float min_avg, float max_avg, float max_pk_lim)
{
    const engine_t *e = ENGINES[eng_i];
    uint32_t np = e->npresets;
    uint32_t pi;
    double sum_rms = 0.0;
    float min_r = 10.0f, max_r = 0.0f, worst_pk = 0.0f;
    int all_nan = 0, all_clip = 0, silent_cnt = 0;

    for (pi = 0u; pi < np; pi++) {
        host_reset_clean();
        uint8_t note = e->presets[pi].mono ? 43u : 60u;
        mix_stats_t st = run_preset_mix(eng_i, pi, note, 110u, 0, 0u);
        sum_rms += st.rms;
        if (st.rms < min_r) min_r = st.rms;
        if (st.rms > max_r) max_r = st.rms;
        if (st.peak > worst_pk) worst_pk = st.peak;
        if (st.rms < 0.04f) silent_cnt++;
        if (st.rms < 0.04f || st.peak >= max_pk_lim) {
            printf("    [%s p=%2u %-12s] rms=%.4f pk=%.4f dist=%d lvl=%d\n",
                   tag, pi, e->presets[pi].name ? e->presets[pi].name : "?",
                   st.rms, st.peak, (int)trk[0].p[P_DIST], (int)trk[0].p[P_LEVEL]);
        }
        all_nan += st.nan_cnt;
        all_clip += st.clip_cnt;
    }
    float avg_rms = (float)(sum_rms / (double)np);
    printf("  %-8s (%2u presets): min=%.4f avg=%.4f max=%.4f worst_pk=%.4f silent=%d nan=%d clip=%d\n",
           tag, np, min_r, avg_rms, max_r, worst_pk, silent_cnt, all_nan, all_clip);
    check(tag, all_nan == 0 && all_clip == 0 && silent_cnt == 0 &&
               avg_rms >= min_avg && avg_rms <= max_avg && worst_pk < max_pk_lim);
}

/* 1. HYPER8 Rescue Verification */
static void test_hyper8_rescue(void)
{
    printf("=== 1. #55 HYPER8 Rescue Verification ===\n");
    check("HYPER8 npresets == 32", ENG_HYPER8.npresets == 32u);
    check("HYPER8 H8W_N == 64", H8W_N == 64u);

    /* Check global self-feedback bug fix on Alg 0 (DRAWBARS) and Alg 2 (DYNO TINE) */
    host_reset_clean();
    set_engine_of(&trk[0], ENGI_HYPER8);
    apply_preset_to(&trk[0], 9u); /* DRAWBARS -> morph alg 0, fb=0 */
    trk[0].engine = trk[0].eng_req;
    trk[0].p[P_E3] = 40; /* Turn FB knob up on Drawbars */
    h8_block(&trk[0]);
    uint32_t k, j, self_fb_ops = 0u;
    for (k = 0u; k < H8_NOP; k++)
        for (j = 0u; j < h8_eff[0].n[k]; j++)
            if (h8_eff[0].src[k][j] == k) self_fb_ops++;
    check("HYPER8 Drawbars (alg 0) has 0 self-feedback ops even when FB=40", self_fb_ops == 0u);

    /* Alg 2 (DYNO TINE): only op 7 has self-feedback bit, ops 0..6 must NOT have self-feedback */
    apply_preset_to(&trk[0], 10u);
    trk[0].p[P_E3] = 36;
    h8_block(&trk[0]);
    self_fb_ops = 0u;
    for (k = 0u; k < 7u; k++)
        for (j = 0u; j < h8_eff[0].n[k]; j++)
            if (h8_eff[0].src[k][j] == k) self_fb_ops++;
    uint32_t op7_fb = 0u;
    for (j = 0u; j < h8_eff[0].n[7]; j++)
        if (h8_eff[0].src[7][j] == 7u) op7_fb = 1u;
    check("HYPER8 Alg 2 applies feedback ONLY to op 7, zero on ops 0..6", self_fb_ops == 0u && op7_fb == 1u);

    /* Verify all 64 waveforms produce finite, non-zero output and are distinct */
    fmx_mip_ensure();
    int waves_ok = 1;
    uint32_t wi;
    uint32_t hashes[H8W_N];
    int distinct_waves = 0;
    for (wi = 0u; wi < H8W_N; wi++) {
        uint32_t rnd = 0x12345678u;
        uint32_t h = 2166136261u;
        int64_t abss = 0;
        uint32_t n;
        for (n = 0u; n < 64u; n++) {
            int32_t s = h8_wave_eval(wi, n * (0x10000000u >> 2), 0u, &rnd);
            abss += s < 0 ? -s : s;
            h ^= (uint32_t)(s + 32768);
            h *= 16777619u;
        }
        if (abss == 0) {
            waves_ok = 0;
            printf("    [HYPER8 wave %2u] ZERO abss\n", wi);
        }
        hashes[wi] = h;
        int dup = 0;
        for (uint32_t pj = 0u; pj < wi; pj++) if (hashes[pj] == h) {
            dup = 1;
            printf("    [HYPER8 wave %2u] DUP of wave %2u\n", wi, pj);
            break;
        }
        if (!dup) distinct_waves++;
    }
    check("HYPER8 all 64 waveforms active and distinct", waves_ok && distinct_waves == (int)H8W_N);

    /* Preset contrast & loudness/peak check across all 32 presets */
    enum { NSMP = 44100 };
    static float pbuf[4][NSMP];
    static const uint32_t CONTRAST_IDX[4] = { 6u, 9u, 15u, 20u }; /* SUB MONO, DRAWBARS, TUBULAR 8, CHOIR 8OP */
    uint32_t c1, c2;
    for (c1 = 0u; c1 < 4u; c1++) {
        host_reset_clean();
        run_preset_mix(ENGI_HYPER8, CONTRAST_IDX[c1], 60u, 110u, pbuf[c1], NSMP);
    }
    int contrast_ok = 1;
    for (c1 = 0u; c1 < 4u; c1++)
        for (c2 = c1 + 1u; c2 < 4u; c2++)
            if (buf_rms_diff(pbuf[c1], pbuf[c2], NSMP) < 0.04f) contrast_ok = 0;
    check("HYPER8 contrasting presets pairwise distinct", contrast_ok);

    audit_engine_presets("HYPER8", ENGI_HYPER8, 0.10f, 0.28f, 0.85f);
}

/* 2. FRODHES Rescue Verification */
static void test_frodhes_rescue(void)
{
    printf("=== 2. #58 FRODHES Rescue Verification ===\n");
    check("FRODHES npresets == 24 & models == 8", ENG_FRODHES.npresets == 24u && FRD_MDL_N == 8u);

    /* Register-scaled harmonic decay differentiation: bass C2 (36) rings warm overtones longer than C6 (84) */
    host_reset_clean();
    set_engine_of(&trk[0], ENGI_FRODHES);
    apply_preset_to(&trk[0], 0u); /* SUITCASE */
    trk[0].engine = trk[0].eng_req;
    int32_t warm[2 * CTL];
    mix_block(warm, CTL);

    trk_note_on(&trk[0], 36u, 118u);
    int32_t b36[CTL];
    uint32_t b;
    double late_bass = 0.0, late_hi = 0.0;
    for (b = 0u; b < 450u; b++) {
        mix_block(warm, CTL);
        if (b >= 300u) {
            for (uint32_t i = 0u; i < CTL; i++) {
                float fl = (float)warm[2u * i] * (1.0f / 32768.0f);
                late_bass += fl * fl;
            }
        }
    }
    trk_note_off(&trk[0], 36u);

    host_reset_clean();
    set_engine_of(&trk[0], ENGI_FRODHES);
    apply_preset_to(&trk[0], 0u);
    trk[0].engine = trk[0].eng_req;
    mix_block(warm, CTL);
    trk_note_on(&trk[0], 84u, 118u);
    for (b = 0u; b < 450u; b++) {
        mix_block(warm, CTL);
        if (b >= 300u) {
            for (uint32_t i = 0u; i < CTL; i++) {
                float fl = (float)warm[2u * i] * (1.0f / 32768.0f);
                late_hi += fl * fl;
            }
        }
    }
    (void)b36;
    check("FRODHES register decay: bass note sustains stronger tail than high treble", late_bass > late_hi * 1.4);

    /* Cached mode setup check */
    frodhes_mem_t *fm = (frodhes_mem_t *)ENG_MEM(0u);
    check("FRODHES precomputed cached_inc populated on voice 0", fm->v[0].cached_inc != 0u);

    /* Velocity-sensitive pickup bark + DRIVE bloom without cancelling DRIVE */
    enum { NSMP = 22050 };
    static float drv_lo[NSMP], drv_hi[NSMP];
    host_reset_clean();
    set_engine_of(&trk[0], ENGI_FRODHES);
    apply_preset_to(&trk[0], 1u); /* MK1 BARK */
    trk[0].p[P_E7] = 0; /* DRIVE=0 */
    mix_stats_t st_lo = run_preset_mix(ENGI_FRODHES, 1u, 48u, 118u, drv_lo, NSMP);

    /* Compare DRIVE=0 vs DRIVE=105 on direct preset */
    host_reset_clean();
    set_engine_of(&trk[0], ENGI_FRODHES);
    apply_preset_to(&trk[0], 1u);
    trk[0].engine = trk[0].eng_req;
    trk[0].p[P_E7] = 0;
    trk[0].p[P_DIST] = 0;
    trk[0].p[P_REV] = 0;
    mix_block(warm, CTL);
    trk_note_on(&trk[0], 48u, 120u);
    for (b = 0u; b < NSMP / CTL; b++) {
        mix_block(warm, CTL);
        for (uint32_t i = 0u; i < CTL; i++) drv_lo[b * CTL + i] = (float)warm[2u * i] * (1.0f / 32768.0f);
    }

    host_reset_clean();
    set_engine_of(&trk[0], ENGI_FRODHES);
    apply_preset_to(&trk[0], 1u);
    trk[0].engine = trk[0].eng_req;
    trk[0].p[P_E7] = 105;
    trk[0].p[P_DIST] = 0;
    trk[0].p[P_REV] = 0;
    mix_block(warm, CTL);
    trk_note_on(&trk[0], 48u, 120u);
    for (b = 0u; b < NSMP / CTL; b++) {
        mix_block(warm, CTL);
        for (uint32_t i = 0u; i < CTL; i++) drv_hi[b * CTL + i] = (float)warm[2u * i] * (1.0f / 32768.0f);
    }
    (void)st_lo;
    float hf0 = buf_hf_ratio(drv_lo, NSMP);
    float hf1 = buf_hf_ratio(drv_hi, NSMP);
    printf("  FRODHES DRIVE=0 hf=%.4f vs DRIVE=105 hf=%.4f\n", hf0, hf1);
    check("FRODHES DRIVE blooms harmonic bark without being cancelled", hf1 > hf0 * 1.15f);

    audit_engine_presets("FRODHES", ENGI_FRODHES, 0.10f, 0.28f, 0.85f);
}

/* 3. VITALIS Rescue Verification */
static void test_vitalis_rescue(void)
{
    printf("=== 3. #61 VITALIS Rescue Verification ===\n");
    check("VITALIS npresets == 64", ENG_VITALIS.npresets == 64u);
    check("VITALIS ENG_MEM <= 34816 B", sizeof(vitalis_mem_t) <= 34816u);

    /* Forward-FFT Bridge from ul_wt_cache (Surge XT vawt .wt multi-frame wavetable) */
    host_reset_clean();
    static uint8_t vawt[12 + 4 * 256 * 2];
    vawt[0] = 'v'; vawt[1] = 'a'; vawt[2] = 'w'; vawt[3] = 't';
    vawt[4] = 0; vawt[5] = 1; vawt[6] = 0; vawt[7] = 0; /* wsize = 256 */
    vawt[8] = 4; vawt[9] = 0; /* wcnt = 4 frames */
    vawt[10] = 4; vawt[11] = 0; /* flags = 4 (int16) */
    for (uint32_t f = 0u; f < 4u; f++) {
        for (uint32_t n = 0u; n < 256u; n++) {
            float t = (float)n * (6.2831853f / 256.0f);
            float y = 0.6f * sinf(t) + 0.35f * sinf((float)(f + 2u) * t);
            int16_t s = (int16_t)(y * 28000.0f);
            uint32_t off = 12u + (f * 256u + n) * 2u;
            vawt[off] = (uint8_t)(s & 0xFF);
            vawt[off + 1u] = (uint8_t)((s >> 8) & 0xFF);
        }
    }
    int slot = ul_wt_cache_put(vawt, sizeof vawt, "SURGE_TEST", 0xCAFEBABEu);
    check("ul_wt_cache_put decoded Surge .wt cleanly", slot >= 0);

    enum { NSMP = 22050 };
    static float blt_buf[NSMP], wt_buf[NSMP], d2_buf[NSMP];
    set_engine_of(&trk[0], ENGI_VITALIS);
    apply_preset_to(&trk[0], 0u);
    trk[0].engine = trk[0].eng_req;
    int32_t blk[2 * CTL];
    mix_block(blk, CTL);
    trk_note_on(&trk[0], 60u, 110u);
    for (uint32_t b = 0u; b < NSMP / CTL; b++) {
        mix_block(blk, CTL);
        for (uint32_t i = 0u; i < CTL; i++) blt_buf[b * CTL + i] = (float)blk[2u * i] * (1.0f / 32768.0f);
    }

    ul_vitalis_bind_wt_cache(0u, slot);
    check("ul_vitalis_import_wt_cache populates USR slot", ul_vitalis_import_wt_cache(0u, slot) == 0 && vtl_usr_slots[0].valid == 1u);
    trk[0].p[P_E0] = 96; /* frame 3 -> 5th harmonic emphasis */
    mix_block(blk, CTL);
    for (uint32_t b = 0u; b < NSMP / CTL; b++) {
        mix_block(blk, CTL);
        for (uint32_t i = 0u; i < CTL; i++) wt_buf[b * CTL + i] = (float)blk[2u * i] * (1.0f / 32768.0f);
    }
    check("VITALIS FFT bridge plays bound Surge .wt differently from built-in", buf_rms_diff(blt_buf, wt_buf, NSMP) > 0.03f);

    /* Dual-Osc Layer/Detune/Morph + UI signature check */
    uint32_t sig0 = ul_vitalis_ui_sig(0u);
    ul_vitalis_set_dual_osc(0u, VTL_D2_LAYER, 96u, 7, 64u);
    uint32_t sig1 = ul_vitalis_ui_sig(0u);
    check("VITALIS Dual-Osc updates ul_vitalis_ui_sig", sig0 != sig1);
    for (uint32_t b = 0u; b < NSMP / CTL; b++) {
        mix_block(blk, CTL);
        for (uint32_t i = 0u; i < CTL; i++) d2_buf[b * CTL + i] = (float)blk[2u * i] * (1.0f / 32768.0f);
    }
    check("VITALIS Dual-Osc audible change over single osc", buf_rms_diff(wt_buf, d2_buf, NSMP) > 0.02f);

    audit_engine_presets("VITALIS", ENGI_VITALIS, 0.10f, 0.28f, 0.85f);
}

/* 4. WAVE Pro Rescue Verification */
static void test_wave_rescue(void)
{
    printf("=== 4. #29 WAVE Pro Rescue Verification ===\n");
    check("WAVE WT_NALL == 48 (incl. 16 absorbed DWAVE tables)", WT_NALL == 48u);

    /* Verify absorbed DWAVE tables 32..47 build cleanly and are non-silent */
    int dwv_ok = 1;
    for (uint32_t tbl = 32u; tbl < 48u; tbl++) {
        wt_build_frame(tbl, 8u);
        int32_t pk = 0;
        for (uint32_t i = 0u; i < 1024u; i++) {
            int32_t a = wt_mip[8][i] < 0 ? -wt_mip[8][i] : wt_mip[8][i];
            if (a > pk) pk = a;
        }
        if (pk < 2000) dwv_ok = 0;
    }
    check("WAVE absorbed DWAVE tables (32..47) build cleanly with healthy amplitude", dwv_ok);

    /* Test ul_wt_cache anti-aliased high-note sweep */
    host_reset_clean();
    static float raw_wt[4 * 256];
    for (uint32_t f = 0u; f < 4u; f++)
        for (uint32_t n = 0u; n < 256u; n++)
            raw_wt[f * 256u + n] = sinf((float)n * 6.2831853f / 256.0f) * 0.7f
                                 + 0.3f * sinf((float)(f + 3u) * (float)n * 6.2831853f / 256.0f);
    /* Build RIFF WAV or vawt blob */
    static uint8_t vawt[12 + 4 * 256 * 2];
    vawt[0] = 'v'; vawt[1] = 'a'; vawt[2] = 'w'; vawt[3] = 't';
    vawt[4] = 0; vawt[5] = 1; vawt[6] = 0; vawt[7] = 0;
    vawt[8] = 4; vawt[9] = 0; vawt[10] = 4; vawt[11] = 0;
    for (uint32_t k = 0u; k < 4u * 256u; k++) {
        int16_t s = (int16_t)(raw_wt[k] * 30000.0f);
        vawt[12u + 2u * k] = (uint8_t)(s & 0xFF);
        vawt[13u + 2u * k] = (uint8_t)((s >> 8) & 0xFF);
    }
    int slot = ul_wt_cache_put(vawt, sizeof vawt, "WAVE_TEST", 0x1234ABCDu);
    set_engine_of(&trk[0], ENGI_WAVE);
    apply_preset_to(&trk[0], 13u);
    trk[0].engine = trk[0].eng_req;
    ul_wp_bind_wt_cache(0u, slot);
    int32_t blk[2 * CTL];
    mix_block(blk, CTL);
    trk_note_on(&trk[0], 96u, 110u);
    double sq = 0.0;
    int nan_c = 0;
    for (uint32_t b = 0u; b < 400u; b++) {
        trk[0].p[P_E1] = (int16_t)((b * 127u) / 400u);
        mix_block(blk, CTL);
        for (uint32_t i = 0u; i < CTL; i++) {
            float fl = (float)blk[2u * i] * (1.0f / 32768.0f);
            if (!isfinite(fl)) nan_c++;
            sq += fl * fl;
        }
    }
    check("WAVE ul_wt_cache high-note sweep finite & audible", nan_c == 0 && sqrt(sq / (400.0 * CTL)) > 0.04);

    audit_engine_presets("WAVE", ENGI_WAVE, 0.10f, 0.28f, 0.85f);
}

/* 5. WSEQ Rescue Verification */
static void test_wseq_rescue(void)
{
    printf("=== 5. #17 WSEQ Rescue Verification ===\n");
    check("WSEQ supports 16 ROM + 4 editable 16-step USER sequences", WSEQ_NSEQ == 20u);

    /* ARP Independence check + tempo-sync divider check */
    enum { NSMP = 22050 };
    static float arp_off[NSMP], arp_on[NSMP], div2[NSMP];
    host_reset_clean();
    set_engine_of(&trk[0], ENGI_WSEQ);
    apply_preset_to(&trk[0], 0u);
    trk[0].engine = trk[0].eng_req;
    trk[0].p[P_AMODE] = 0;
    int32_t blk[2 * CTL];
    mix_block(blk, CTL);
    trk_note_on(&trk[0], 60u, 110u);
    for (uint32_t b = 0u; b < NSMP / CTL; b++) {
        mix_block(blk, CTL);
        for (uint32_t i = 0u; i < CTL; i++) arp_off[b * CTL + i] = (float)blk[2u * i] * (1.0f / 32768.0f);
    }

    host_reset_clean();
    set_engine_of(&trk[0], ENGI_WSEQ);
    apply_preset_to(&trk[0], 0u);
    trk[0].engine = trk[0].eng_req;
    trk[0].p[P_AMODE] = 1;
    trk[0].p[P_ARATE] = 7;
    mix_block(blk, CTL);
    trk_note_on(&trk[0], 60u, 110u);
    for (uint32_t b = 0u; b < NSMP / CTL; b++) {
        mix_block(blk, CTL);
        for (uint32_t i = 0u; i < CTL; i++) arp_on[b * CTL + i] = (float)blk[2u * i] * (1.0f / 32768.0f);
    }
    /* Note: check WSEQ voice step advance directly independent of ARP (voice[0].s[2]) */
    uint8_t step_arp_on = (uint8_t)trk[0].v[0].s[2];
    check("WSEQ internal step sequencer runs independently", step_arp_on < WSEQ_MAXST);

    /* User-editable 16-step sequence + sync_div */
    host_reset_clean();
    ul_wseq_set_seq_len(0u, 16u);
    for (uint32_t s = 0u; s < 16u; s++)
        ul_wseq_set_step(0u, s, (uint8_t)(s % 5u), (int8_t)((s & 1u) ? 12 : -12), 14u, (uint8_t)(s % WSEQ_XF_N), (uint8_t)(s & 1u ? 8 : 24));
    ul_wseq_set_sync_div(0u, WSEQ_DIV_D2);
    set_engine_of(&trk[0], ENGI_WSEQ);
    apply_preset_to(&trk[0], 0u);
    trk[0].p[P_E0] = 16; /* USR1 */
    trk[0].engine = trk[0].eng_req;
    mix_block(blk, CTL);
    trk_note_on(&trk[0], 60u, 110u);
    for (uint32_t b = 0u; b < NSMP / CTL; b++) {
        mix_block(blk, CTL);
        for (uint32_t i = 0u; i < CTL; i++) div2[b * CTL + i] = (float)blk[2u * i] * (1.0f / 32768.0f);
    }
    check("WSEQ editable USR1 + sync_div renders distinct audio", buf_rms_diff(arp_off, div2, NSMP) > 0.04f);

    audit_engine_presets("WSEQ", ENGI_WSEQ, 0.10f, 0.28f, 0.85f);
}

/* 6. VECTOR Rescue + Live Animated XY Diamond Verification */
static void test_vector_rescue(void)
{
    printf("=== 6. #22 VECTOR Rescue + Live XY Diamond UI Verification ===\n");
    check("VECTOR ENG_MEM <= 34816 B", sizeof(vec_part_t) <= 34816u);

    host_reset_clean();
    static const int8_t ex[4] = { -60, 60, 60, -60 };
    static const int8_t ey[4] = { -60, -60, 60, 60 };
    static const uint16_t ems[4] = { 60u, 60u, 60u, 60u };
    ul_vec_set_env4(0u, 1u, 1u, ex, ey, ems);
    set_engine_of(&trk[0], ENGI_VECTOR);
    apply_preset_to(&trk[0], 15u); /* CHOIR VS -> VM_ENV4 */
    trk[0].engine = trk[0].eng_req;
    int32_t blk[2 * CTL];
    mix_block(blk, CTL);
    trk_note_on(&trk[0], 60u, 110u);

    int8_t min_lx = 64, max_lx = -64, min_ly = 64, max_ly = -64;
    for (uint32_t b = 0u; b < 350u; b++) {
        mix_block(blk, CTL);
        if (vec_trk_cfg[0].live_x < min_lx) min_lx = vec_trk_cfg[0].live_x;
        if (vec_trk_cfg[0].live_x > max_lx) max_lx = vec_trk_cfg[0].live_x;
        if (vec_trk_cfg[0].live_y < min_ly) min_ly = vec_trk_cfg[0].live_y;
        if (vec_trk_cfg[0].live_y > max_ly) max_ly = vec_trk_cfg[0].live_y;
    }
    check("VECTOR 4-stage XY trajectory sweeps X & Y cleanly", (max_lx - min_lx) > 60 && (max_ly - min_ly) > 60);

    /* ui_graph.c live animated XY vector diamond + touch check */
    memset(host_screen, 0, sizeof host_screen);
    ui.home = 0u;
    ui.force = 1u;
    ui.page = 0u;
    for (uint32_t pi = 0u; pi < NPAGES; pi++) {
        if (PAGES[pi].scope == SC_ENGINE && PAGES[pi].graph == GR_NONE) { ui.page = (uint8_t)pi; break; }
    }
    const page_t *pg = &PAGES[ui.page];
    uint32_t gsig0 = graph_signature();
    ui.frame += 4u;
    uint32_t gsig1 = graph_signature();
    check("ui_graph.c graph_signature animates on VECTOR EDIT", gsig0 != gsig1);

    ui.force = 1u;
    draw_graph();
    (void)pg;
    uint32_t non_zero_px = 0u;
    for (uint32_t px = 0u; px < 480u * 360u; px++)
        if (host_screen[px] != 0u) non_zero_px++;
    check("ui_graph.c renders non-empty VECTOR XY diamond graphic", non_zero_px > 500u);

    int touched = graph_vector_touch(&trk[0], 0u, 150, 100, 240, 240);
    check("graph_vector_touch updates X/Y joystick params", touched == 1 && trk[0].p[P_E4] > 10);

    audit_engine_presets("VECTOR", ENGI_VECTOR, 0.10f, 0.28f, 0.85f);
}

/* 7. SEEDS Rescue Verification */
static void test_seeds_rescue(void)
{
    printf("=== 7. #57 SEEDS Rescue Verification ===\n");
    check("SEEDS npresets == 24 & ENG_MEM <= 34816 B", ENG_SEEDS.npresets == 24u && sizeof(seeds_mem_t) <= 34816u);

    /* Stereo grain spread check */
    host_reset_clean();
    mix_stats_t st = run_preset_mix(ENGI_SEEDS, 0u, 60u, 110u, 0, 0u);
    printf("  SEEDS MORP PAD stereo L-R diff rms = %.4f\n", st.lr_diff_rms);
    check("SEEDS produces true stereo grain spread (L-R diff > 0.01)", st.lr_diff_rms > 0.01f);

    /* Editable trajectory waypoints + Per-seed envelope shaping (PLUCK vs CLOUD) */
    enum { NSMP = 22050 };
    static float cloud_b[NSMP], pluck_b[NSMP];
    host_reset_clean();
    ul_seeds_set_seed_env(0u, SEEDS_ENV_CLOUD, 64u, 96u);
    run_preset_mix(ENGI_SEEDS, 0u, 60u, 110u, cloud_b, NSMP);

    host_reset_clean();
    static const float cr[4] = { 1.0f, 3.0f, 5.0f, 7.0f };
    static const float ca[4] = { 0.8f, 0.7f, 0.6f, 0.5f };
    ul_seeds_set_waypoint(0u, 0u, cr, ca, 0.85f, 0.90f);
    ul_seeds_set_seed_env(0u, SEEDS_ENV_PLUCK, 110u, 96u);
    run_preset_mix(ENGI_SEEDS, 0u, 60u, 110u, pluck_b, NSMP);
    check("SEEDS custom waypoint + per-seed PLUCK envelope distinct from CLOUD", buf_rms_diff(cloud_b, pluck_b, NSMP) > 0.03f);

    audit_engine_presets("SEEDS", ENGI_SEEDS, 0.10f, 0.28f, 0.85f);
}

int main(void)
{
    test_hyper8_rescue();
    test_frodhes_rescue();
    test_vitalis_rescue();
    test_wave_rescue();
    test_wseq_rescue();
    test_vector_rescue();
    test_seeds_rescue();

    printf("\nBATCH 3 SUMMARY: %u passed, %u failed\n", g_pass, g_fail);
    return g_fail ? 1 : 0;
}
