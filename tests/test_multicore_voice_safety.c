/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * Real Multi-Core (FELUCCA_CPU2=1 + 3 Worker Threads) Voice Safety & Bit-Exact Parity Test:
 *   - Uses platform/fl_mc_posix.c real worker threads matching daw/src/fl_android_native.c
 *   - Exercises overlapping Note 1 -> Note 2 -> Note 3 + 4-note chord sequences across
 *     shared-part and stereo/complex engines:
 *       PLATE-2D, PHASE-VOC, RAVE-AI, NEURAL, COLLIDE-NL, SWARM-3D,
 *       MOSAIC, NOISE PRO, TEXTURA, PHYS 2, SEEDS, FAUNA
 *   - Compares single-thread reference (g_mc_enabled = 0) vs parallel worker pool (g_mc_enabled = 1)
 *   - Asserts 0 NaN, 0 clip, and RMS diff < 1e-4 (< -80 dB) between multi-core and single-threaded!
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

static int g_mc_enabled = 0;
#define FELUCCA_CPU2 1
#undef MC_WORKERS
#define MC_WORKERS() (g_mc_enabled ? fl_mc_workers() : 0u)
#undef C1_ON
#define C1_ON() (g_mc_enabled ? fl_c1_on() : 0)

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
    memset(rev_comb, 0, sizeof rev_comb);
    memset(mx, 0, sizeof mx);
    memset(part_cost, 0, sizeof part_cost);
    memset(track_dist_adaa, 0, sizeof track_dist_adaa);
    memset(track_dist_f32_st, 0, sizeof track_dist_f32_st);
    memset(steal_on, 0, sizeof steal_on);
    memset(steal_sd_on, 0, sizeof steal_sd_on);
    memset(steal_dpan_on, 0, sizeof steal_dpan_on);
    memset(steal_pos, 0, sizeof steal_pos);
    memset(steal_len, 0, sizeof steal_len);
    memset(ul_trk_slew, 0, sizeof ul_trk_slew);
    memset(ul_voice_slew, 0, sizeof ul_voice_slew);
    memset(ul_v_env_f, 0, sizeof ul_v_env_f);
    memset(ul_v_env_q24_snap, 0, sizeof ul_v_env_q24_snap);
    memset(ul_bend_q8_f, 0, sizeof ul_bend_q8_f);
    re201_flt_ph = 0u;
    ens_blocks = 0u;
    c1_blocks = 0u;
    mc_parts_busy = 0u;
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
    memset(lfo2_st, 0, sizeof lfo2_st);
    memset(lfo2_cfg, 0, sizeof lfo2_cfg);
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
    for (i = 0u; i < UL_AIN_LEN; i++) {
        int16_t s = (int16_t)(8000.0 * sin(2.0 * 3.141592653589793 * 220.0 * (double)i / (double)FS));
        ul_ain_ring[i] = s;
        grn_live_buf[0][i] = s;
    }
    ul_ain_w = UL_AIN_LEN;
    ul_ain_r = UL_AIN_LEN - CTL;
    grn_live_w[0] = UL_AIN_LEN;
    memset(ul_dly_buf_f32, 0, sizeof ul_dly_buf_f32);
    ul_f32_dly_reset();
    ul_f32_cho_reset();
    memset(cho_buf, 0, sizeof cho_buf);
    memset(&rev_u, 0, sizeof rev_u);
    memset(ul_ain_ring_f32, 0, sizeof ul_ain_ring_f32);
    memset(ul_v_f32_m, 0, sizeof ul_v_f32_m);
    memset(ul_v_f32_sp, 0, sizeof ul_v_f32_sp);
    memset(ul_v_f32_dpan, 0, sizeof ul_v_f32_dpan);
    memset(ul_v_f32_on, 0, sizeof ul_v_f32_on);
    memset(ul_v_f32_dpan_on, 0, sizeof ul_v_f32_dpan_on);
    memset(ul_trk_f32_l, 0, sizeof ul_trk_f32_l);
    memset(ul_trk_f32_r, 0, sizeof ul_trk_f32_r);
    memset(ul_trk_f32_c, 0, sizeof ul_trk_f32_c);
    memset(ul_trk_f32_d, 0, sizeof ul_trk_f32_d);
    memset(ul_trk_f32_v, 0, sizeof ul_trk_f32_v);
    memset(ul_trk_f32_m, 0, sizeof ul_trk_f32_m);
    memset(ul_trk_f32_on, 0, sizeof ul_trk_f32_on);
    memset(ul_trk_f32_m_on, 0, sizeof ul_trk_f32_m_on);
    lim_env = LIM_T;
    ul_lim_env = UL_LIM_T;
    ul_lim_hold = 0u;
    lc_l1 = lc_l2 = lc_r1 = lc_r2 = dc_l = dc_r = dce_l = dce_r = 0;
    memset(lce, 0, sizeof lce);
    sb_lp1 = sb_lp2 = sb_lp3 = sb_lp4 = sb_env = sb_h1 = sb_h2 = sb_hl = 0;
    vage = 0u;
    memset(v_dc, 0, sizeof v_dc);
    memset(v_dce, 0, sizeof v_dce);
    memset(lfo_chao_y, 0, sizeof lfo_chao_y);
    memset(lfo_chao_cx, 0, sizeof lfo_chao_cx);
    memset(lfo_chao_half, 0, sizeof lfo_chao_half);
    memset(lfo_perlin_cyc, 0, sizeof lfo_perlin_cyc);
    memset(lfo_delay_ms, 0, sizeof lfo_delay_ms);
    memset(lfo_delay_cnt, 0, sizeof lfo_delay_cnt);
    memset(lfo_fade_q24, 0, sizeof lfo_fade_q24);
    memset(ul_voice_spread, 0, sizeof ul_voice_spread);
    memset(xf_snap, 0, sizeof xf_snap);
    memset(spread_buf, 0, sizeof spread_buf);
    memset(steal_buf, 0, sizeof steal_buf);
    memset(steal_side, 0, sizeof steal_side);
    memset(steal_dpan, 0, sizeof steal_dpan);
    memset(steal_retrim, 0, sizeof steal_retrim);
    memset(steal_old_lvl, 0, sizeof steal_old_lvl);
    memset(steal_old_trim, 0, sizeof steal_old_trim);
    memset(ul_bus_frac_l, 0, sizeof ul_bus_frac_l);
    memset(ul_bus_frac_r, 0, sizeof ul_bus_frac_r);
    memset(ul_bus_f32_l, 0, sizeof ul_bus_f32_l);
    memset(ul_bus_f32_r, 0, sizeof ul_bus_f32_r);
    memset(ul_mix_f_l, 0, sizeof ul_mix_f_l);
    memset(ul_mix_f_r, 0, sizeof ul_mix_f_r);
    memset(ul_send_f_c, 0, sizeof ul_send_f_c);
    memset(ul_send_f_d, 0, sizeof ul_send_f_d);
    memset(ul_send_f_v, 0, sizeof ul_send_f_v);
    memset(ul_re201_f32, 0, sizeof ul_re201_f32);
    memset(trk_init_flag, 0, sizeof trk_init_flag);
    memset(sk_dpan_side, 0, sizeof sk_dpan_side);
    memset(sk_dpan_on, 0, sizeof sk_dpan_on);
    memset(&ul_lufs_master, 0, sizeof ul_lufs_master);
    memset(ul_vside, 0, sizeof ul_vside);
    ul_vside_on = 0u;
    memset(ul_f32_out_l, 0, sizeof ul_f32_out_l);
    memset(ul_f32_out_r, 0, sizeof ul_f32_out_r);
    ul_f32_out_valid = 0u;
    ul_bus_f32_active = ul_bus_f32_wet_on = ul_send_f_c_on = ul_send_f_d_on = ul_send_f_v_on = 0u;
    rng_state = 0x1234567u;
    mod_seed = 0x2545F491u;
    MOD_W_CLEAR();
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
    t->p[P_ITYPE] = 0;
    t->p[P_IMIX] = 0;
    t->p[P_CHOR] = 0;
    t->p[P_DLY] = 0;
    t->p[P_REV] = 0;
    t->engine = t->eng_req;
    mix_block(warm, CTL);
}

#define MC_TOTAL_BLKS 960u
#define MC_TOTAL_SAMPS (MC_TOTAL_BLKS * CTL)

static void run_sequence(uint32_t eng_id, uint32_t preset_idx, int mc_on,
                         float *buf_l, float *buf_r, int *nan_out, int *clip_out, float *rms_out)
{
    int32_t lr[2 * CTL];
    uint32_t b, i;
    double sq_sum = 0.0;
    int nans = 0, clips = 0;

    g_mc_enabled = mc_on;
    reset_all();
    trk_init_sound(&trk[0], eng_id, preset_idx);
    trk[0].p[P_VOICE] = V_POLY; /* ensure polyphonic multi-voice workers trigger */
    trk[0].p[P_ITYPE] = 0;
    trk[0].p[P_IMIX] = 0;
    trk[0].p[P_CHOR] = 0;
    trk[0].p[P_DLY] = 0;
    trk[0].p[P_REV] = 0;

    for (b = 0u; b < MC_TOTAL_BLKS; b++) {
        /* 0..220: C4; 200..440: E4 (overlap); 420..660: G4 (overlap); 680..920: 4-note Cmaj7 chord */
        if (b == 0u)   trk_note_on(&trk[0], 60u, 110u);
        if (b == 200u) trk_note_on(&trk[0], 64u, 110u);
        if (b == 220u) trk_note_off(&trk[0], 60u);
        if (b == 420u) trk_note_on(&trk[0], 67u, 110u);
        if (b == 440u) trk_note_off(&trk[0], 64u);
        if (b == 640u) trk_note_off(&trk[0], 67u);
        if (b == 680u) {
            trk_note_on(&trk[0], 60u, 104u);
            trk_note_on(&trk[0], 64u, 104u);
            trk_note_on(&trk[0], 67u, 104u);
            trk_note_on(&trk[0], 71u, 104u);
        }
        if (b == 920u) {
            trk_note_off(&trk[0], 60u);
            trk_note_off(&trk[0], 64u);
            trk_note_off(&trk[0], 67u);
            trk_note_off(&trk[0], 71u);
        }

        for (i = 0u; i < CTL; i++) {
            uint32_t idx = ul_ain_w & (UL_AIN_LEN - 1u);
            ul_ain_ring[idx] = (int16_t)(8000.0 * sin(2.0 * 3.141592653589793 * 220.0 * (double)(b * CTL + i) / (double)FS));
            ul_ain_w++;
        }
        ul_blk_id++;
        mix_block(lr, CTL);

        for (i = 0u; i < CTL; i++) {
            float fl = ul_f32_out_valid ? ul_f32_out_l[i] : ((float)lr[2u * i] / 32768.0f);
            float fr = ul_f32_out_valid ? ul_f32_out_r[i] : ((float)lr[2u * i + 1u] / 32768.0f);
            if (!isfinite(fl) || !isfinite(fr)) {
                nans++;
                fl = fr = 0.0f;
            }
            if (fabsf(fl) >= 0.99f || fabsf(fr) >= 0.99f)
                clips++;
            buf_l[b * CTL + i] = fl;
            buf_r[b * CTL + i] = fr;
            sq_sum += 0.5 * ((double)fl * fl + (double)fr * fr);
        }
    }
    *nan_out = nans;
    *clip_out = clips;
    *rms_out = (float)sqrt(sq_sum / (double)MC_TOTAL_SAMPS);
}

int main(void)
{
    static const struct {
        uint32_t eng_id;
        uint32_t preset;
        const char *name;
    } cases[] = {
        { ENGI_PLATE_2D,   0u, "PLATE-2D (BURMESE GONG)" },
        { ENGI_PLATE_2D,   4u, "PLATE-2D (HANG HANDPAN)" },
        { ENGI_PHASE_VOC,  0u, "PHASE-VOC (SPECTRAL FREEZE)" },
        { ENGI_PHASE_VOC, 27u, "PHASE-VOC (MORPH:VOX X ICE)" },
        { ENGI_RAVE_AI,    0u, "RAVE-AI" },
        { ENGI_NEURAL,     0u, "NEURAL" },
        { ENGI_COLLIDE_NL, 0u, "COLLIDE-NL" },
        { ENGI_SWARM_3D,   0u, "SWARM-3D" },
        { ENGI_MOSAIC,     0u, "MOSAIC" },
        { ENGI_NOISEPRO,   7u, "NOISE PRO (DUST3D)" },
        { ENGI_TEXTURA,    0u, "TEXTURA" },
        { ENGI_PHYS2,      5u, "PHYS 2 (CONCERT FLUTE)" },
        { ENGI_SEEDS,      0u, "SEEDS" },
        { ENGI_FAUNA,      0u, "FAUNA" },
    };
    float *st_l = (float *)malloc(sizeof(float) * MC_TOTAL_SAMPS);
    float *st_r = (float *)malloc(sizeof(float) * MC_TOTAL_SAMPS);
    float *st2_l = (float *)malloc(sizeof(float) * MC_TOTAL_SAMPS);
    float *st2_r = (float *)malloc(sizeof(float) * MC_TOTAL_SAMPS);
    float *mc_l = (float *)malloc(sizeof(float) * MC_TOTAL_SAMPS);
    float *mc_r = (float *)malloc(sizeof(float) * MC_TOTAL_SAMPS);
    uint32_t k, i;
    int fails = 0;

    setvbuf(stdout, NULL, _IONBF, 0);
    fl_mc_init();
    if (fl_mc_workers() < 1u) {
        printf("ERROR: Expected fl_mc_workers() >= 1 on host, got %u\n", (unsigned)fl_mc_workers());
        return 1;
    }
    printf("=== Multi-Core (FELUCCA_CPU2=1, workers=%u) Voice Safety & Bit-Exact Parity Test ===\n",
           (unsigned)fl_mc_workers());

    mi_w3_bind_fx(&ul_w3_hooks);
    mi_w3_bind_synth(&ul_w3_hooks);
#ifdef UNLEASHED_UL_V220_ENGINES_H
    mi_v220_bind_neural(&ul_v220_neural_hooks);
#endif

    for (k = 0u; k < (uint32_t)(sizeof(cases) / sizeof(cases[0])); k++) {
        int nan0 = 0, clp0 = 0, nan0b = 0, clp0b = 0, nan1 = 0, clp1 = 0;
        float rms0 = 0.0f, rms0b = 0.0f, rms1 = 0.0f;
        double diff_sq = 0.0, det_sq = 0.0;
        float max_diff = 0.0f;

        run_sequence(cases[k].eng_id, cases[k].preset, 0, st_l, st_r, &nan0, &clp0, &rms0);   /* warmup run (settles C++ lib filters) */
        run_sequence(cases[k].eng_id, cases[k].preset, 0, st_l, st_r, &nan0, &clp0, &rms0);
        run_sequence(cases[k].eng_id, cases[k].preset, 0, st2_l, st2_r, &nan0b, &clp0b, &rms0b);
        run_sequence(cases[k].eng_id, cases[k].preset, 1, mc_l, mc_r, &nan1, &clp1, &rms1);

        for (i = 0u; i < MC_TOTAL_SAMPS; i++) {
            float d0l = st2_l[i] - st_l[i], d0r = st2_r[i] - st_r[i];
            det_sq += 0.5 * ((double)d0l * d0l + (double)d0r * d0r);
            float dl = mc_l[i] - st2_l[i];
            float dr = mc_r[i] - st2_r[i];
            float ad = fmaxf(fabsf(dl), fabsf(dr));
            if (ad > max_diff) max_diff = ad;
            diff_sq += 0.5 * ((double)dl * dl + (double)dr * dr);
        }
        float det_rms = (float)sqrt(det_sq / (double)MC_TOTAL_SAMPS);
        float diff_rms = (float)sqrt(diff_sq / (double)MC_TOTAL_SAMPS);
        int ok = (nan0 == 0 && nan1 == 0 && clp0 == 0 && clp1 == 0 && rms1 > 0.005f && det_rms < 1e-4f && diff_rms < 1e-4f);
        if (!ok) fails++;
        printf("  [%s] %-30s rms=%.4f det=%.2e mc_diff=%.2e max=%.2e nan=%d/%d clip=%d/%d\n",
               ok ? "PASS" : "FAIL", cases[k].name, rms1, det_rms, diff_rms, max_diff, nan0, nan1, clp0, clp1);
    }

    fl_mc_shutdown();
    free(st_l); free(st_r); free(st2_l); free(st2_r); free(mc_l); free(mc_r);
    printf("MULTICORE_VOICE_SAFETY: total_failures=%d\n", fails);
    return fails ? 1 : 0;
}
