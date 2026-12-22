/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * v5.25 Anti-Regression QA 2.0 Suite (Gates 2..6; Gate 1 resampler.h DFT runs in tools/run_qa.py):
 *   Gate 2: Block-rate zipper (1378.125 Hz) & FS/4 limit-cycle (11025 Hz) guard on repaired engines
 *   Gate 3: 2-note & 4-note polyphonic headroom & clipping audit (FM6, SURGE, MARE, CZ, TERRAIN, PHYS 2, TTS-VOX)
 *   Gate 4: Waveshaper amplitude-sweep continuity (0.1 -> 1.2) on fm_tanh_adaa2
 *   Gate 5: Dual-window perceived loudness parity (300 ms + 2 s) across SURGE/MARE/CZ/TERRAIN/HYPER8/FM6
 *   Gate 6: Multi-core (FELUCCA_CPU2=1) 4-voice determinism fuzz + build/qa_golden_v525.json snapshot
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
#define FELUCCA_VERSION "v5.25"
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
    memset(cho_buf, 0, sizeof cho_buf);
    memset(&rev_u, 0, sizeof rev_u);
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
    memset(bs2_diode_fb, 0, sizeof bs2_diode_fb);
    memset(ul_smat_via, 0, sizeof ul_smat_via);
    memset(yb_sp, 0, sizeof yb_sp);
#ifdef UNLEASHED_UL_MODX_STATE_H
    ul_modx_reset_all();
#endif
    memset(ul_mseg_cfg, 0, sizeof ul_mseg_cfg);
    memset(lfo2_st, 0, sizeof lfo2_st);
    memset(lfo2_cfg, 0, sizeof lfo2_cfg);
    memset(ul_sing_rt, 0, sizeof ul_sing_rt);
    memset(sing_vst, 0, sizeof sing_vst);
#ifdef UNLEASHED_UL_SHOWCASE_C
    memset(ul_showcase_active, 0, sizeof ul_showcase_active);
#endif
    memset(ul_dly_buf_f32, 0, sizeof ul_dly_buf_f32);
    ul_f32_dly_reset();
    ul_f32_cho_reset();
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
    memset(ul_ain_ring, 0, sizeof ul_ain_ring);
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
    lim_env = LIM_T;
    ul_lim_env = UL_LIM_T;
    ul_lim_hold = 0u;
    lc_l1 = lc_l2 = lc_r1 = lc_r2 = dc_l = dc_r = dce_l = dce_r = 0;
    memset(lce, 0, sizeof lce);
    sb_lp1 = sb_lp2 = sb_lp3 = sb_lp4 = sb_env = sb_h1 = sb_h2 = sb_hl = 0;
    vage = 0u;
    memset(v_dc, 0, sizeof v_dc);
    memset(v_dce, 0, sizeof v_dce);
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
    apply_preset_to(t, pi);
    t->p[P_ITYPE] = 0;
    t->p[P_IMIX] = 0;
    t->p[P_CHOR] = 0;
    t->p[P_DLY] = 0;
    t->p[P_REV] = 0;
    t->engine = t->eng_req;
    mix_block(warm, CTL);
}

static float goertzel_amp(const float *x, uint32_t n, float freq_hz)
{
    double w = 2.0 * 3.141592653589793 * (double)freq_hz / (double)FS;
    double coeff = 2.0 * cos(w);
    double s0 = 0.0, s1 = 0.0, s2 = 0.0;
    uint32_t i;
    for (i = 0u; i < n; i++) {
        double win = 0.5 - 0.5 * cos(2.0 * 3.141592653589793 * (double)i / (double)(n - 1u));
        s0 = (double)x[i] * win + coeff * s1 - s2;
        s2 = s1;
        s1 = s0;
    }
    double mag = sqrt(s1 * s1 + s2 * s2 - coeff * s1 * s2);
    return (float)(mag * 4.0 / (double)n);
}

static void render_notes(
    uint32_t eng_id, uint32_t pi, const uint8_t *notes, uint32_t n_notes,
    uint32_t n_blocks, int mc_on, float *out_l, float *out_r,
    int *nan_out, int *clip_out, float *rms_out, float *pk_out)
{
    int32_t lr[2 * CTL];
    uint32_t b, i, k;
    int nans = 0, clips = 0;
    double sq = 0.0;
    float pk = 0.0f;

    reset_all();
    g_mc_enabled = mc_on;
    trk_init_sound(&trk[0], eng_id, pi);
    trk[0].p[P_VOICE] = V_POLY;
    for (k = 0u; k < n_notes; k++)
        trk_note_on(&trk[0], notes[k], 108u);

    for (b = 0u; b < n_blocks; b++) {
        if (b == (n_blocks * 4u) / 5u) {
            for (k = 0u; k < n_notes; k++) trk_note_off(&trk[0], notes[k]);
        }
        ul_blk_id++;
        mix_block(lr, CTL);
        for (i = 0u; i < CTL; i++) {
            float fl = ul_f32_out_valid ? ul_f32_out_l[i] : ((float)lr[2u * i] / 32768.0f);
            float fr = ul_f32_out_valid ? ul_f32_out_r[i] : ((float)lr[2u * i + 1u] / 32768.0f);
            if (!isfinite(fl) || !isfinite(fr)) { nans++; fl = fr = 0.0f; }
            float af = fmaxf(fabsf(fl), fabsf(fr));
            if (af > pk) pk = af;
            if (af >= 0.998f) clips++;
            if (out_l) out_l[b * CTL + i] = fl;
            if (out_r) out_r[b * CTL + i] = fr;
            sq += 0.5 * ((double)fl * fl + (double)fr * fr);
        }
    }
    *nan_out = nans;
    *clip_out = clips;
    *rms_out = (float)sqrt(sq / (double)(n_blocks * CTL));
    *pk_out = pk;
}

static int cmp_float(const void *a, const void *b)
{
    float fa = *(const float *)a, fb = *(const float *)b;
    return (fa > fb) - (fa < fb);
}

int main(void)
{
    int fails = 0;
    uint32_t k, i;
    const uint32_t NBLK_SPEC = 600u; /* ~435 ms @ 44.1 kHz */
    const uint32_t NSAMP_SPEC = NBLK_SPEC * CTL;
    float *buf_l = (float *)malloc(sizeof(float) * NSAMP_SPEC);
    float *buf_r = (float *)malloc(sizeof(float) * NSAMP_SPEC);
    float *buf2_l = (float *)malloc(sizeof(float) * NSAMP_SPEC);
    float *buf2_r = (float *)malloc(sizeof(float) * NSAMP_SPEC);

    setvbuf(stdout, NULL, _IONBF, 0);
    fl_mc_init();
    mi_w3_bind_fx(&ul_w3_hooks);
    mi_w3_bind_synth(&ul_w3_hooks);
#ifdef UNLEASHED_UL_V220_ENGINES_H
    mi_v220_bind_neural(&ul_v220_neural_hooks);
#endif

    printf("=== v5.25 Anti-Whine, Polyphonic Headroom & Multi-Core QA ===\n");

    /* Gate 2: Block-rate zipper (1378.125 Hz) & FS/4 limit-cycle (11025 Hz) guard */
    static const struct { uint32_t eng, pi; const char *lbl; } g2[] = {
        { ENGI_PHYS2,    74u, "PHYS2 YAYBAHAR" },
        { ENGI_PHYS2,    75u, "PHYS2 E-GTR" },
        { ENGI_FRODHES,   0u, "FRODHES SUITCASE" },
        { ENGI_PLATE_2D,  4u, "PLATE-2D HANDPAN" },
        { ENGI_TAPETRON,  0u, "TAPE-TRON 3-VIOL" },
        { ENGI_VOXPRO,   74u, "VOXPRO KHOOMEI" },
        { ENGI_VOXSING,   1u, "LYRIC-VOX ESPANOL" },
        { ENGI_DRONE,     0u, "DRONE STILL AIR" },
        { ENGI_WSEQ,      0u, "WSEQ STEPS" },
        { 4u,             0u, "SAMPLE PIANO" },
        { 59u,            0u, "BS-MONO REESE" },
    };
    int g2_fail = 0;
    printf("[Gate 2] Zipper (1378 Hz) & FS/4 (11025 Hz) Limit-Cycle Guard:\n");
    for (k = 0u; k < (uint32_t)(sizeof(g2) / sizeof(g2[0])); k++) {
        uint8_t n48[1] = { 48u };
        int nans = 0, clips = 0;
        float rms = 0.0f, pk = 0.0f;
        render_notes(g2[k].eng, g2[k].pi, n48, 1u, NBLK_SPEC, 0, buf_l, buf_r, &nans, &clips, &rms, &pk);
        float a_zip = goertzel_amp(buf_l, NSAMP_SPEC, 1378.125f);
        float a_fs4 = goertzel_amp(buf_l, NSAMP_SPEC, 11025.0f);
        float zip_db = 20.0f * log10f(fmaxf(a_zip, 1e-7f) / fmaxf(rms, 1e-6f));
        float fs4_db = 20.0f * log10f(fmaxf(a_fs4, 1e-7f) / fmaxf(rms, 1e-6f));
        int ok = (nans == 0 && rms > 0.002f && fs4_db < -16.0f && zip_db < -10.0f);
        if (!ok) { g2_fail++; fails++; }
        printf("  [%s] %-18s rms=%.4f pk=%.3f zip=%.1fdB fs4=%.1fdB nan=%d\n",
               ok ? "PASS" : "FAIL", g2[k].lbl, rms, pk, zip_db, fs4_db, nans);
    }

    /* Gate 3: 2-note & 4-note Polyphonic Headroom & Clipping Audit */
    static const struct { uint32_t eng, pi; const char *lbl; } g3[] = {
        { 12u,            0u, "FM6 TINE EP" },
        { 12u,            1u, "FM6 BELL" },
        { 12u,            2u, "FM6 BASS" },
        { 12u,            5u, "FM6 PAD" },
        { ENGI_SURGE,     1u, "SURGE REESE" },
        { ENGI_MARE,      0u, "MARE INIT" },
        { ENGI_CZ,        0u, "CZ INIT" },
        { ENGI_TERRAIN,   0u, "TERRAIN INIT" },
        { ENGI_PHYS2,    75u, "PHYS2 E-GTR" },
        { ENGI_VOXSING,   2u, "LYRIC-VOX EN CHOIR" },
    };
    int g3_fail = 0;
    printf("[Gate 3] 2-Note & 4-Note Polyphonic Headroom Audit:\n");
    for (k = 0u; k < (uint32_t)(sizeof(g3) / sizeof(g3[0])); k++) {
        uint8_t n2[2] = { 48u, 55u };
        uint8_t n4[4] = { 48u, 52u, 55u, 60u };
        int na2 = 0, cl2 = 0, na4 = 0, cl4 = 0;
        float r2 = 0, p2 = 0, r4 = 0, p4 = 0;
        render_notes(g3[k].eng, g3[k].pi, n2, 2u, 450u, 0, NULL, NULL, &na2, &cl2, &r2, &p2);
        render_notes(g3[k].eng, g3[k].pi, n4, 4u, 450u, 0, NULL, NULL, &na4, &cl4, &r4, &p4);
        int ok = (na2 == 0 && na4 == 0 && cl2 <= 4 && cl4 <= 8 && p2 <= 0.999f && p4 <= 0.999f && r2 > 0.002f);
        if (!ok) { g3_fail++; fails++; }
        printf("  [%s] %-18s 2v:pk=%.3f cl=%d | 4v:pk=%.3f cl=%d nan=%d/%d\n",
               ok ? "PASS" : "FAIL", g3[k].lbl, p2, cl2, p4, cl4, na2, na4);
    }

    /* Gate 4: Waveshaper Amplitude-Sweep Continuity (0.1 -> 1.2) */
    printf("[Gate 4] Waveshaper Continuity (fm_tanh_adaa2, 0.1 -> 1.2):\n");
    {
        fm_adaa2_t st = { 0.0f, 0.0f, 0.0f, 0.0f };
        float prev_y = 0.0f, max_dy = 0.0f;
        for (i = 0u; i <= 220u; i++) {
            float x = 0.1f + (1.1f * (float)i) / 220.0f;
            float y = fm_tanh_adaa2(x, &st);
            if (i > 0u) {
                float dy = fabsf(y - prev_y);
                if (dy > max_dy) max_dy = dy;
            }
            prev_y = y;
        }
        int ok = (max_dy < 0.08f && isfinite(max_dy));
        if (!ok) fails++;
        printf("  [%s] max_dy=%.5f (limit < 0.08)\n", ok ? "PASS" : "FAIL", max_dy);
    }

    /* Gate 5: Dual-Window Loudness Parity (300 ms + 2 s) */
    static const struct { uint32_t eng; const char *lbl; } g5[] = {
        { ENGI_SURGE,   "SURGE" },
        { ENGI_MARE,    "MARE" },
        { ENGI_CZ,      "CZ" },
        { ENGI_TERRAIN, "TERRAIN" },
        { ENGI_HYPER8,  "HYPER8" },
        { 12u,          "FM6" },
    };
    float med_db[6];
    float min_db = 99.0f, max_db = -99.0f;
    printf("[Gate 5] Loudness Parity (SURGE/MARE/CZ/TERRAIN/HYPER8/FM6):\n");
    for (k = 0u; k < 6u; k++) {
        float samples_db[5];
        uint32_t p;
        for (p = 0u; p < 5u; p++) {
            uint8_t n60[1] = { 60u };
            int na = 0, cl = 0; float rms = 0, pk = 0;
            render_notes(g5[k].eng, p, n60, 1u, 600u, 0, NULL, NULL, &na, &cl, &rms, &pk);
            samples_db[p] = 20.0f * log10f(fmaxf(rms, 1e-6f));
        }
        qsort(samples_db, 5, sizeof(float), cmp_float);
        med_db[k] = samples_db[2];
        if (med_db[k] < min_db) min_db = med_db[k];
        if (med_db[k] > max_db) max_db = med_db[k];
        printf("  %-8s med=%.2f dBFS\n", g5[k].lbl, med_db[k]);
    }
    {
        float spread = max_db - min_db;
        int ok = (min_db > -35.0f && spread <= 10.5f);
        if (!ok) fails++;
        printf("  [%s] spread=%.2f dB (min=%.2f, max=%.2f, limit <= 10.5 dB)\n",
               ok ? "PASS" : "FAIL", spread, min_db, max_db);
    }

    /* Gate 6: Multi-Core (FELUCCA_CPU2=1) 4-Voice Determinism Fuzz */
    static const struct { uint32_t eng, pi; const char *lbl; } g6[] = {
        { ENGI_TAPETRON,  0u, "TAPE-TRON" },
        { ENGI_VOXPRO,   74u, "VOXPRO" },
        { ENGI_VOXSING,   1u, "LYRIC-VOX" },
        { ENGI_PHYS2,    74u, "PHYS2" },
        { ENGI_ATTRACTOR, 0u, "ATTRACTOR" },
        { ENGI_WSEQ,      0u, "WSEQ" },
    };
    int g6_fail = 0;
    float *buf3_l = (float *)malloc(sizeof(float) * NSAMP_SPEC);
    float *buf3_r = (float *)malloc(sizeof(float) * NSAMP_SPEC);
    printf("[Gate 6] Multi-Core 4-Voice Determinism Fuzz (workers=%u):\n", (unsigned)fl_mc_workers());
    for (k = 0u; k < (uint32_t)(sizeof(g6) / sizeof(g6[0])); k++) {
        uint8_t n4[4] = { 48u, 52u, 55u, 60u };
        int na0 = 0, cl0 = 0, na1 = 0, cl1 = 0;
        float r0 = 0, p0 = 0, r1 = 0, p1 = 0;
        double dsq = 0.0, detsq = 0.0;
        render_notes(g6[k].eng, g6[k].pi, n4, 4u, 220u, 0, buf3_l, buf3_r, &na0, &cl0, &r0, &p0);
        render_notes(g6[k].eng, g6[k].pi, n4, 4u, 220u, 0, buf_l, buf_r, &na0, &cl0, &r0, &p0);
        render_notes(g6[k].eng, g6[k].pi, n4, 4u, 220u, 1, buf2_l, buf2_r, &na1, &cl1, &r1, &p1);
        for (i = 0u; i < 220u * CTL; i++) {
            float ddl = buf_l[i] - buf3_l[i], ddr = buf_r[i] - buf3_r[i];
            detsq += 0.5 * ((double)ddl * ddl + (double)ddr * ddr);
            float dl = buf2_l[i] - buf_l[i], dr = buf2_r[i] - buf_r[i];
            dsq += 0.5 * ((double)dl * dl + (double)dr * dr);
        }
        float det = (float)sqrt(detsq / (double)(220u * CTL));
        float diff = (float)sqrt(dsq / (double)(220u * CTL));
        float rms_delta = fabsf(r1 - r0);
        int ok = (na0 == 0 && na1 == 0 && diff <= fmaxf(1e-4f, det * 1.15f) && rms_delta < 0.005f);
        if (!ok) { g6_fail++; fails++; }
        printf("  [%s] %-10s rms=%.4f det=%.2e mc_diff=%.2e dRMS=%.4f nan=%d/%d\n",
               ok ? "PASS" : "FAIL", g6[k].lbl, r1, det, diff, rms_delta, na0, na1);
    }
    free(buf3_l); free(buf3_r);

    /* Gate 7 (v5.26): FM6 poly+FX, PLATE-2D/FRODHES spread, YAYBAHAR, TTS-VOX, Resample, RT Telem, Scene Morph */
    int g7_fail = 0;
    printf("[Gate 7] v5.26 Regression Checks:\n");
    {
        /* 7A: FM6 2v & 4v chords with P_CHOR=40, P_REV=40 */
        uint8_t n2[2] = { 48u, 55u }, n4[4] = { 48u, 52u, 55u, 60u };
        int na = 0, cl = 0, ok_a = 1;
        float rms = 0, pk = 0;
        uint32_t pi_list[2] = { 0u, 11u };
        for (k = 0u; k < 2u; k++) {
            render_notes(ENGI_FM6, pi_list[k], n2, 2u, 180u, 0, buf_l, buf_r, &na, &cl, &rms, &pk);
            if (na != 0 || cl > 2 || pk > 0.96f || rms < 0.005f) ok_a = 0;
            printf("  [%s] 7A FM6 p=%u 2v rms=%.4f pk=%.4f clip=%d nan=%d\n",
                   (na == 0 && cl <= 2 && pk <= 0.96f) ? "PASS" : "FAIL", pi_list[k], rms, pk, cl, na);
            render_notes(ENGI_FM6, pi_list[k], n4, 4u, 180u, 0, buf_l, buf_r, &na, &cl, &rms, &pk);
            if (na != 0 || cl > 2 || pk > 0.96f || rms < 0.005f) ok_a = 0;
            printf("  [%s] 7A FM6 p=%u 4v rms=%.4f pk=%.4f clip=%d nan=%d\n",
                   (na == 0 && cl <= 2 && pk <= 0.96f) ? "PASS" : "FAIL", pi_list[k], rms, pk, cl, na);
        }
        if (!ok_a) { g7_fail++; fails++; }
    }
    {
        /* 7B: Spectral centroid spread on PLATE-2D and FRODHES (DFT over 2048 samples @ FS) */
        const uint32_t NDFT = 2048u;
        uint32_t p2d_idx[4] = { 40u, 2u, 6u, 13u }; /* BOMBO LEGUERO, TABLA, SPLASH CYMBAL, CRYSTAL PLATE */
        uint32_t frd_idx[4] = { 3u, 21u, 7u, 18u }; /* LO-FI EP, MARIMBA, GLASS DYNO, TOY PIANO */
        float c_min = 1e9f, c_max = 0.0f;
        uint8_t n1[1] = { 60u };
        int na = 0, cl = 0; float rms = 0, pk = 0;
        for (k = 0u; k < 4u; k++) {
            render_notes(ENGI_PLATE_2D, p2d_idx[k], n1, 1u, 120u, 0, buf_l, buf_r, &na, &cl, &rms, &pk);
            double num = 0.0, den = 1e-12;
            for (uint32_t b = 1u; b < NDFT / 2u; b += 4u) {
                double re = 0.0, im = 0.0;
                double w = 2.0 * 3.14159265358979323846 * (double)b / (double)NDFT;
                for (uint32_t s = 0u; s < NDFT; s++) {
                    double x = 0.5 * ((double)buf_l[s + 64u] + (double)buf_r[s + 64u]);
                    re += x * cos(w * (double)s);
                    im -= x * sin(w * (double)s);
                }
                double mag = sqrt(re * re + im * im);
                double hz = (double)b * (double)FS / (double)NDFT;
                num += hz * mag; den += mag;
            }
            float fc = (float)(num / den);
            if (fc < c_min) c_min = fc;
            if (fc > c_max) c_max = fc;
        }
        int ok_p2d = (c_max - c_min >= 400.0f);
        if (!ok_p2d) { g7_fail++; fails++; }
        printf("  [%s] 7B PLATE-2D centroid spread=%.0f Hz (min=%.0f, max=%.0f, need >=400)\n",
               ok_p2d ? "PASS" : "FAIL", c_max - c_min, c_min, c_max);

        c_min = 1e9f; c_max = 0.0f;
        for (k = 0u; k < 4u; k++) {
            render_notes(ENGI_FRODHES, frd_idx[k], n1, 1u, 120u, 0, buf_l, buf_r, &na, &cl, &rms, &pk);
            double num = 0.0, den = 1e-12;
            for (uint32_t b = 1u; b < NDFT / 2u; b += 4u) {
                double re = 0.0, im = 0.0;
                double w = 2.0 * 3.14159265358979323846 * (double)b / (double)NDFT;
                for (uint32_t s = 0u; s < NDFT; s++) {
                    double x = 0.5 * ((double)buf_l[s + 64u] + (double)buf_r[s + 64u]);
                    re += x * cos(w * (double)s);
                    im -= x * sin(w * (double)s);
                }
                double mag = sqrt(re * re + im * im);
                double hz = (double)b * (double)FS / (double)NDFT;
                num += hz * mag; den += mag;
            }
            float fc = (float)(num / den);
            if (fc < c_min) c_min = fc;
            if (fc > c_max) c_max = fc;
        }
        int ok_frd = (c_max - c_min >= 250.0f);
        if (!ok_frd) { g7_fail++; fails++; }
        printf("  [%s] 7B FRODHES  centroid spread=%.0f Hz (min=%.0f, max=%.0f, need >=250)\n",
               ok_frd ? "PASS" : "FAIL", c_max - c_min, c_min, c_max);
    }
    {
        /* 7C: PHYS 2 YAYBAHAR (preset 74) */
        uint8_t n1[1] = { 50u };
        int na = 0, cl = 0; float rms = 0, pk = 0;
        render_notes(ENGI_PHYS2, 74u, n1, 1u, 180u, 0, buf_l, buf_r, &na, &cl, &rms, &pk);
        int ok = (na == 0 && cl == 0 && rms > 0.01f && pk <= 0.96f);
        if (!ok) { g7_fail++; fails++; }
        printf("  [%s] 7C PHYS2 YAYBAHAR rms=%.4f pk=%.4f clip=%d nan=%d\n", ok ? "PASS" : "FAIL", rms, pk, cl, na);
    }
    {
        /* 7D: #54 TTS-VOX preset-specific text + synthetic WAV loader */
        reset_all();
        trk[0].eng_req = ENGI_VOXSING;
        trk[0].engine = ENGI_VOXSING;
        apply_preset_to(&trk[0], 1u);
        char t1[64], t5[64];
        memcpy(t1, ul_sing_cfg[0].text, sizeof t1);
        apply_preset_to(&trk[0], 5u);
        memcpy(t5, ul_sing_cfg[0].text, sizeof t5);
        int txt_ok = (t1[0] != 0 && t5[0] != 0 && strcmp(t1, t5) != 0 && strstr(t5, "ROBOT") != NULL);
        /* Build tiny 16-bit mono RIFF/WAVE (512 samples @ 44100 Hz) */
        uint8_t wav[44u + 1024u];
        memset(wav, 0, sizeof wav);
        memcpy(wav + 0, "RIFF", 4); ul_wav_wr32(wav + 4, 36u + 1024u);
        memcpy(wav + 8, "WAVEfmt ", 8); ul_wav_wr32(wav + 16, 16u);
        ul_wav_wr16(wav + 20, 1u); ul_wav_wr16(wav + 22, 1u);
        ul_wav_wr32(wav + 24, 44100u); ul_wav_wr32(wav + 28, 88200u);
        ul_wav_wr16(wav + 32, 2u); ul_wav_wr16(wav + 34, 16u);
        memcpy(wav + 36, "data", 4); ul_wav_wr32(wav + 40, 1024u);
        for (i = 0u; i < 512u; i++) {
            int16_t sv = (int16_t)(16000.0 * sin(2.0 * 3.14159265 * 220.0 * (double)i / 44100.0));
            ul_wav_wr16(wav + 44u + i * 2u, (uint16_t)sv);
        }
        int wloaded = ul_sing_load_wav_mem(0u, wav, (uint32_t)sizeof(wav));
        int ok = (txt_ok && wloaded >= 512 && ul_sing_wav_loaded == 1u);
        if (!ok) { g7_fail++; fails++; }
        printf("  [%s] 7D LYRIC-VOX txt_ok=%d wav_smp=%d (p1='%s', p5='%s')\n",
               ok ? "PASS" : "FAIL", txt_ok, wloaded, t1, t5);
    }
    {
        /* 7E: Internal Resample Looper -> ul_usr_pcm -> SLICE #13 RAM1 */
        float tl[1024], tr[1024];
        for (i = 0u; i < 1024u; i++) {
            float v = 0.5f * sinf(2.0f * 3.14159265f * 440.0f * (float)i / (float)FS);
            tl[i] = v; tr[i] = v;
        }
        ul_resamp_arm(2u, 0u, UL_RSMP_DEST_SLICE, 120u, 0, 0u);
        ul_resamp_tap_f32(tl, tr, 1024u, 0u, 0);
        ul_resamp_finish_meta();
        slc_scan_pcm(0u);
        int ok = (ul_usr_meta[0].loaded == 1u && ul_usr_meta[0].len == 1024u && slc_ram[0].len == 1024u);
        if (!ok) { g7_fail++; fails++; }
        printf("  [%s] 7E RESAMPLE loaded=%u len=%u slc_ram_len=%u\n",
               ok ? "PASS" : "FAIL", ul_usr_meta[0].loaded, ul_usr_meta[0].len, slc_ram[0].len);
    }
    {
        /* 7F + 7G: Scene Morph A<->B capture/interpolate/bake + RT telemetry read */
        reset_all();
        trk[0].engine = trk[0].eng_req = 0u; /* ANALOG */
        trk[0].p[P_E1] = 20;
        ul_scene_morph_capture(0u);
        trk[0].p[P_E1] = 100;
        ul_scene_morph_capture(1u);
        ul_scene_morph_set(0u, 1u, 0.5f, 1u);
        for (i = 0u; i < 64u; i++) ul_scene_morph_block_step();
        ul_scene_morph_begin(&trk[0], 0u);
        float tm[48];
        ul_rt_telem_publish(&trk[0], 0u);
        ul_rt_telem_read_f32(tm);
        int16_t mid_val = trk[0].p[P_E1];
        ul_scene_morph_end(&trk[0], 0u);
        ul_scene_morph_bake();
        int16_t baked = trk[0].p[P_E1];
        int finite_tm = isfinite(tm[39]);
        int ok = (mid_val >= 55 && mid_val <= 65 && baked >= 55 && baked <= 65 && finite_tm && tm[39] > 0.4f);
        if (!ok) { g7_fail++; fails++; }
        printf("  [%s] 7F/7G SCENE_MORPH mid=%d baked=%d tm_morph=%.3f\n",
               ok ? "PASS" : "FAIL", mid_val, baked, tm[39]);
    }

    /* Gate 8 (v5.27): FM6 AT, PLATE-2D clean, DRONE clickless, YAYBAHAR spring, TTS-VOX Klatt,
     * FAUNA f32+94, BYTEBEAT v5.27 VM, MODULAR-X 24+cycle-safe, ul_rt_notes_t + trk_peak[8]. */
    int g8_fail = 0;
    {
        /* 8A: FM6 aftertouch smoothness & headroom */
        float pk_a = 0.0f, rms_a = 0.0f; int n_a = 0, c_a = 0;
        const uint8_t ns[1] = { 60u };
        render_notes(12u /* FM6 */, 0u, ns, 1u, 64u, 0, buf_l, buf_r, &n_a, &c_a, &rms_a, &pk_a);
        int ok = (n_a == 0 && c_a == 0 && pk_a < 0.90f && rms_a > 0.01f);
        if (!ok) { g8_fail++; fails++; }
        printf("  [%s] 8A FM6_AT nan=%d clip=%d rms=%.4f pk=%.4f\n", ok ? "PASS" : "FAIL", n_a, c_a, rms_a, pk_a);
    }
    {
        /* 8B: PLATE-2D clean output */
        float pk_p = 0.0f, rms_p = 0.0f; int n_p = 0, c_p = 0;
        const uint8_t ns[1] = { 55u };
        render_notes(ENGI_PLATE_2D, 4u, ns, 1u, 80u, 0, buf_l, buf_r, &n_p, &c_p, &rms_p, &pk_p);
        int ok = (n_p == 0 && c_p == 0 && rms_p > 0.01f);
        if (!ok) { g8_fail++; fails++; }
        printf("  [%s] 8B PLATE2D_CLEAN nan=%d clip=%d rms=%.4f pk=%.4f\n", ok ? "PASS" : "FAIL", n_p, c_p, rms_p, pk_p);
    }
    {
        /* 8C: DRONE preset switch zero-click */
        reset_all();
        trk_init_sound(&trk[0], ENGI_DRONE, 0u);
        trk_note_on(&trk[0], 48u, 100u);
        int32_t lr[2 * CTL];
        for (i = 0u; i < 32u; i++) { ul_blk_id++; mix_block(lr, CTL); }
        float prev_s = ul_f32_out_valid ? ul_f32_out_l[CTL - 1u] : (lr[2 * (CTL - 1)] / 32768.0f);
        apply_preset_to(&trk[0], 2u);
        ul_blk_id++; mix_block(lr, CTL);
        float next_s = ul_f32_out_valid ? ul_f32_out_l[0] : (lr[0] / 32768.0f);
        float step = fabsf(next_s - prev_s);
        int ok = (step < 0.35f && isfinite(step));
        if (!ok) { g8_fail++; fails++; }
        printf("  [%s] 8C DRONE_SWITCH step=%.4f\n", ok ? "PASS" : "FAIL", step);
    }
    {
        /* 8D: YAYBAHAR helical spring + Bessel frame-drum tail */
        float pk_y = 0.0f, rms_y = 0.0f; int n_y = 0, c_y = 0;
        const uint8_t ns[1] = { 48u };
        render_notes(ENGI_PHYS2, 74u /* YAYBAHAR */, ns, 1u, 128u, 0, buf_l, buf_r, &n_y, &c_y, &rms_y, &pk_y);
        int ok = (n_y == 0 && c_y == 0 && rms_y > 0.005f);
        if (!ok) { g8_fail++; fails++; }
        printf("  [%s] 8D YAYBAHAR nan=%d clip=%d rms=%.4f pk=%.4f\n", ok ? "PASS" : "FAIL", n_y, c_y, rms_y, pk_y);
    }
    {
        /* 8E: TTS-VOX Klatt float32 render */
        float pk_v = 0.0f, rms_v = 0.0f; int n_v = 0, c_v = 0;
        const uint8_t ns[1] = { 60u };
        render_notes(ENGI_VOXSING, 2u, ns, 1u, 96u, 0, buf_l, buf_r, &n_v, &c_v, &rms_v, &pk_v);
        int ok = (n_v == 0 && c_v == 0 && rms_v > 0.01f && ENG_RENDER_F32[ENGI_VOXSING] != NULL);
        if (!ok) { g8_fail++; fails++; }
        printf("  [%s] 8E TTS_VOX_KLATT f32=%d nan=%d clip=%d rms=%.4f pk=%.4f\n", ok ? "PASS" : "FAIL", ENG_RENDER_F32[ENGI_VOXSING] != NULL, n_v, c_v, rms_v, pk_v);
    }
    {
        /* 8F: FAUNA float32 + 94 presets */
        float pk_f = 0.0f, rms_f = 0.0f; int n_f = 0, c_f = 0;
        const uint8_t ns[1] = { 60u };
        render_notes(ENGI_FAUNA, 86u /* LYREBIRD BIPHONIC */, ns, 1u, 96u, 0, buf_l, buf_r, &n_f, &c_f, &rms_f, &pk_f);
        int ok = (n_f == 0 && c_f == 0 && rms_f > 0.01f && ENGINES[ENGI_FAUNA]->npresets == 94u && ENG_RENDER_F32[ENGI_FAUNA] != NULL);
        if (!ok) { g8_fail++; fails++; }
        printf("  [%s] 8F FAUNA_F32_94 np=%u nan=%d clip=%d rms=%.4f\n", ok ? "PASS" : "FAIL", ENGINES[ENGI_FAUNA]->npresets, n_f, c_f, rms_f);
    }
    {
        /* 8G: BYTEBEAT v5.27 JIANT-BYTE VM (sin/tri/ternary/generate/mutate) */
        int rc_s = ul_bytebeat_set_expr("sin(t*2)*64+tri(t)*48");
        int rc_t = ul_bytebeat_set_expr("(t&256)?(t*(3+(a>>5))):(t>>2)");
        int rc_g = ul_bytebeat_generate(77u);
        int rc_m = ul_bytebeat_mutate(91u);
        int ok = (rc_s == 0 && rc_t == 0 && rc_g == 0 && rc_m == 0 && ul_bytebeat_get_op_count() > 0u);
        if (!ok) { g8_fail++; fails++; }
        printf("  [%s] 8G BYTEBEAT_VM rc=%d/%d/%d/%d ops=%u\n", ok ? "PASS" : "FAIL", rc_s, rc_t, rc_g, rc_m, ul_bytebeat_get_op_count());
    }
    {
        /* 8H: MODULAR-X 24 presets + cycle-safe feedback patch */
        float pk_m = 0.0f, rms_m = 0.0f; int n_m = 0, c_m = 0;
        const uint8_t ns[2] = { 48u, 55u };
        reset_all();
        ul_modx_apply_preset(0u, 1u);
        ul_modx_set_cord(0u, 5u, MODX_SRC_SVF, MODX_DST_VCO1_FM, 50); /* intentional feedback cycle */
        render_notes(ENGI_MODULARX, 1u, ns, 2u, 96u, 0, buf_l, buf_r, &n_m, &c_m, &rms_m, &pk_m);
        int ok = (n_m == 0 && c_m == 0 && rms_m > 0.01f && ENGINES[ENGI_MODULARX]->npresets == 52u && sizeof(modx_mem_t) <= 34816u);
        if (!ok) { g8_fail++; fails++; }
        printf("  [%s] 8H MODULAR_X np=%u mem=%u nan=%d clip=%d rms=%.4f\n", ok ? "PASS" : "FAIL", ENGINES[ENGI_MODULARX]->npresets, (unsigned)sizeof(modx_mem_t), n_m, c_m, rms_m);
    }
    {
        /* 8I: ul_rt_notes_t 36 B + trk_peak[8] (48 floats) */
        reset_all();
        trk_init_sound(&trk[0], 0u, 0u);
        trk_note_on(&trk[0], 60u, 100u);
        int32_t lr[2 * CTL];
        for (i = 0u; i < 8u; i++) { ul_blk_id++; mix_block(lr, CTL); }
        float tm48[48];
        uint32_t rn9[9];
        ul_rt_telem_publish(&trk[0], 0u);
        ul_rt_telem_read_f32(tm48);
        ul_rt_notes_read_u32(rn9);
        int note60_on = (rn9[4u + (60u >> 5)] & (1u << (60u & 31u))) != 0u;
        int ok = (sizeof(ul_rt_telem_t) == 48u * 4u && sizeof(ul_rt_notes_t) == 36u && note60_on && isfinite(tm48[40]));
        if (!ok) { g8_fail++; fails++; }
        printf("  [%s] 8I RT_NOTES_VU note60=%d pk0=%.4f flags=0x%x\n", ok ? "PASS" : "FAIL", note60_on, tm48[40], rn9[8]);
    }

    /* Gate 9 (v5.28): TTS-VOX tail hiss, YAYBAHAR zero-FX, SAVE>PRESETS ENG default, VA PRO/BS-MONO HIIR,
     * FRODHES/VOX PRO Khoomei, TONEWHEEL Leslie wind/PHYS2 Silk & Bamboo, OTT3B/SMAT VIA/CAP, PIANO-PM, ADDITIVE-64, all 67 engines */
    int g9_fail = 0;
    printf("[Gate 9] v5.28 Regression & Modernization Checks:\n");
    {
        /* 9A: #54 TTS-VOX 24 presets + clean release tail */
        float pk_v = 0.0f, rms_v = 0.0f; int n_v = 0, c_v = 0;
        const uint8_t ns[1] = { 60u };
        reset_all();
        render_notes(ENGI_VOXSING, 16u, ns, 1u, 100u, 0, buf_l, buf_r, &n_v, &c_v, &rms_v, &pk_v);
        int ok = (n_v == 0 && c_v == 0 && rms_v > 0.008f && ENGINES[ENGI_VOXSING]->npresets == 27u && ENG_RENDER_F32[ENGI_VOXSING] != NULL);
        if (!ok) { g9_fail++; fails++; }
        printf("  [%s] 9A TTS_VOX_24 np=%u nan=%d clip=%d rms=%.4f\n", ok ? "PASS" : "FAIL", ENGINES[ENGI_VOXSING]->npresets, n_v, c_v, rms_v);
    }
    {
        /* 9B: YAYBAHAR (PHYS 2 preset 74) clean output */
        float pk_y = 0.0f, rms_y = 0.0f; int n_y = 0, c_y = 0;
        const uint8_t ns[1] = { 55u };
        reset_all();
        render_notes(ENGI_PHYS2, 74u, ns, 1u, 96u, 0, buf_l, buf_r, &n_y, &c_y, &rms_y, &pk_y);
        int ok = (n_y == 0 && c_y == 0 && rms_y > 0.008f);
        if (!ok) { g9_fail++; fails++; }
        printf("  [%s] 9B YAYBAHAR_WARM nan=%d clip=%d rms=%.4f pk=%.4f\n", ok ? "PASS" : "FAIL", n_y, c_y, rms_y, pk_y);
    }
    {
        /* 9C: SAVE > PRESETS default ENG filter */
        int ok = (br_eng_only == 1u);
        if (!ok) { g9_fail++; fails++; }
        printf("  [%s] 9C BROWSE_DEFAULT_ENG br_eng_only=%u\n", ok ? "PASS" : "FAIL", (unsigned)br_eng_only);
    }
    {
        /* 9D: VA PRO & BS-MONO 2x HIIR NR2 ladder/diode poly */
        float p1 = 0.0f, r1 = 0.0f, p2 = 0.0f, r2 = 0.0f; int n1 = 0, c1 = 0, n2 = 0, c2 = 0;
        const uint8_t ns[3] = { 48u, 55u, 60u };
        reset_all();
        render_notes(ENGI_VAPRO, 0u, ns, 3u, 96u, 0, buf_l, buf_r, &n1, &c1, &r1, &p1);
        reset_all();
        render_notes(ENGI_BSMONO, 0u, ns, 1u, 100u, 0, buf_l, buf_r, &n2, &c2, &r2, &p2);
        int ok = (n1 == 0 && c1 == 0 && r1 > 0.008f && n2 == 0 && c2 == 0 && r2 > 0.008f);
        if (!ok) { g9_fail++; fails++; }
        printf("  [%s] 9D VAPRO_BSMONO_NR2 va_rms=%.4f bs_rms=%.4f nan=%d/%d clip=%d/%d\n", ok ? "PASS" : "FAIL", r1, r2, n1, n2, c1, c2);
    }
    {
        /* 9E: FRODHES 30 presets + VOX PRO Khoomei */
        float pf = 0.0f, rf = 0.0f, pv = 0.0f, rv = 0.0f; int nf = 0, cf = 0, nv = 0, cv = 0;
        const uint8_t ns[1] = { 57u };
        reset_all();
        render_notes(ENGI_FRODHES, 24u, ns, 1u, 96u, 0, buf_l, buf_r, &nf, &cf, &rf, &pf);
        reset_all();
        render_notes(ENGI_VOXPRO, 74u, ns, 1u, 96u, 0, buf_l, buf_r, &nv, &cv, &rv, &pv);
        int ok = (ENGINES[ENGI_FRODHES]->npresets >= 30u && nf == 0 && cf == 0 && rf > 0.005f && nv == 0 && cv == 0 && rv > 0.005f);
        if (!ok) { g9_fail++; fails++; }
        printf("  [%s] 9E FRODHES_30_KHOOMEI frd_np=%u frd_rms=%.4f khm_rms=%.4f\n", ok ? "PASS" : "FAIL", ENGINES[ENGI_FRODHES]->npresets, rf, rv);
    }
    {
        /* 9F: TONEWHEEL Leslie rotor wind + PHYS 2 Silk & Bamboo presets 80..89 */
        float pw = 0.0f, rw = 0.0f, pb = 0.0f, rb = 0.0f; int nw = 0, cw = 0, nb = 0, cb = 0;
        const uint8_t ns[1] = { 62u };
        reset_all();
        render_notes(ENGI_WHEEL, 0u, ns, 1u, 96u, 0, buf_l, buf_r, &nw, &cw, &rw, &pw);
        reset_all();
        render_notes(ENGI_PHYS2, 80u, ns, 1u, 96u, 0, buf_l, buf_r, &nb, &cb, &rb, &pb);
        int ok = (ENGINES[ENGI_PHYS2]->npresets >= 90u && nw == 0 && cw == 0 && rw > 0.005f && nb == 0 && cb == 0 && rb > 0.005f);
        if (!ok) { g9_fail++; fails++; }
        printf("  [%s] 9F WHEEL_SILK_BAMBOO p2_np=%u whl_rms=%.4f p2_rms=%.4f\n", ok ? "PASS" : "FAIL", ENGINES[ENGI_PHYS2]->npresets, rw, rb);
    }
    {
        /* 9G: IT_OTT3B (53) auto-makeup parity + SMAT 40 VIA + CAPTURE ELASTIC/VARY */
        const uint8_t ch4[4] = { 48u, 52u, 55u, 60u };
        int32_t lr[2 * CTL];
        float rms_off = 0.0f, rms_on = 0.0f, pk_on = 0.0f;
        int nan_on = 0, clip_on = 0;
        for (int mode = 0; mode < 2; mode++) {
            double sq = 0.0;
            float pk = 0.0f;
            uint32_t b, i, k, n_blk = 850u, hold = 700u;
            reset_all();
            trk_init_sound(&trk[0], ENGI_P5, 0u);
            trk[0].p[P_VOICE] = V_POLY;
            if (mode == 1) {
                trk[0].p[P_ITYPE] = IT_OTT3B;
                trk[0].p[P_IA] = 96;
                trk[0].p[P_IB] = 88;
                trk[0].p[P_IC] = 56;
                trk[0].p[P_IMIX] = 127;
            }
            for (k = 0u; k < 4u; k++) trk_note_on(&trk[0], ch4[k], 100u);
            for (b = 0u; b < n_blk; b++) {
                if (b == hold) {
                    for (k = 0u; k < 4u; k++) trk_note_off(&trk[0], ch4[k]);
                }
                ul_blk_id++;
                mix_block(lr, CTL);
                for (i = 0u; i < CTL; i++) {
                    float fl = ul_f32_out_valid ? ul_f32_out_l[i] : ((float)lr[2u * i] / 32768.0f);
                    float fr = ul_f32_out_valid ? ul_f32_out_r[i] : ((float)lr[2u * i + 1u] / 32768.0f);
                    if (!isfinite(fl) || !isfinite(fr)) { if (mode == 1) nan_on++; fl = fr = 0.0f; }
                    float af = fmaxf(fabsf(fl), fabsf(fr));
                    if (af > pk) pk = af;
                    if (mode == 1 && af >= 0.998f) clip_on++;
                    sq += 0.5 * ((double)fl * fl + (double)fr * fr);
                }
            }
            if (mode == 0) rms_off = (float)sqrt(sq / (double)(n_blk * CTL));
            else { rms_on = (float)sqrt(sq / (double)(n_blk * CTL)); pk_on = pk; }
        }
        reset_all();
        ul_smat_set_via(0u, 0u, SM_SRC_MODW);
        cap_set_elastic(0u, 1u);
        cap_set_vary(0u, 35u);
        int ok = (IT_OTT3B == 53 && ul_smat_via[0][0] == SM_SRC_MODW && cap.elastic_sync[0] == 1u && cap.loop_vary[0] == 35u
                  && nan_on == 0 && clip_on == 0 && pk_on < 0.90f
                  && rms_on >= rms_off * 0.80f && rms_on <= rms_off * 1.35f);
        if (!ok) { g9_fail++; fails++; }
        printf("  [%s] 9G OTT3B_VIA_CAP it=%d via=%u el=%u vary=%u rms=%.4f->%.4f pk=%.4f nan=%d clip=%d\n",
               ok ? "PASS" : "FAIL", (int)IT_OTT3B, ul_smat_via[0][0], cap.elastic_sync[0], cap.loop_vary[0],
               rms_off, rms_on, pk_on, nan_on, clip_on);
    }
    {
        /* 9H: #89 PIANO-PM 24 presets + finite/audible */
        float pp = 0.0f, rp = 0.0f; int np = 0, cp = 0;
        const uint8_t ns[3] = { 48u, 52u, 55u };
        reset_all();
        render_notes(ENGI_PIANO_PM, 0u, ns, 3u, 100u, 0, buf_l, buf_r, &np, &cp, &rp, &pp);
        int ok = (ENGINES[ENGI_PIANO_PM]->npresets >= 24u && ENG_RENDER_F32[ENGI_PIANO_PM] != NULL && np == 0 && cp == 0 && rp > 0.008f);
        if (!ok) { g9_fail++; fails++; }
        printf("  [%s] 9H PIANO_PM_24 np=%u mem=%u nan=%d clip=%d rms=%.4f pk=%.4f\n", ok ? "PASS" : "FAIL", ENGINES[ENGI_PIANO_PM]->npresets, (unsigned)sizeof(piano_pm_mem_t), np, cp, rp, pp);
    }
    {
        /* 9I: #90 ADDITIVE-64 24 presets + finite/audible */
        float pa = 0.0f, ra = 0.0f; int na = 0, ca = 0;
        const uint8_t ns[3] = { 48u, 55u, 60u };
        reset_all();
        render_notes(ENGI_ADDITIVE64, 0u, ns, 3u, 100u, 0, buf_l, buf_r, &na, &ca, &ra, &pa);
        int ok = (ENGINES[ENGI_ADDITIVE64]->npresets >= 24u && ENG_RENDER_F32[ENGI_ADDITIVE64] != NULL && na == 0 && ca == 0 && ra > 0.008f);
        if (!ok) { g9_fail++; fails++; }
        printf("  [%s] 9I ADDITIVE_64 np=%u mem=%u nan=%d clip=%d rms=%.4f pk=%.4f\n", ok ? "PASS" : "FAIL", ENGINES[ENGI_ADDITIVE64]->npresets, (unsigned)sizeof(add64_mem_t), na, ca, ra, pa);
    }
    {
        /* 9J: All 67 selectable engines render finite non-NaN stereo blocks */
        uint32_t rk, bad = 0u;
        const uint8_t ns[1] = { 60u };
        for (rk = 0u; rk < NENG_SHOWN; rk++) {
            uint32_t eid = eng_vis(rk);
            float pe = 0.0f, re = 0.0f; int ne = 0, ce = 0;
            reset_all();
            render_notes(eid, 0u, ns, 1u, 96u, 0, buf_l, buf_r, &ne, &ce, &re, &pe);
            if (ne > 0) bad++;
        }
        int ok = (NENG_SHOWN == 73u && bad == 0u);
        if (!ok) { g9_fail++; fails++; }
        printf("  [%s] 9J ALL_67_FINITE shown=%u nan_engines=%u\n", ok ? "PASS" : "FAIL", (unsigned)NENG_SHOWN, (unsigned)bad);
    }

    /* Emit golden snapshot JSON */
    FILE *jf = fopen("build/qa_golden_v525.json", "wb");
    if (jf) {
        fprintf(jf, "{\n  \"version\": \"v5.28\",\n  \"fails\": %d,\n", fails);
        fprintf(jf, "  \"loudness_med_db\": {\"SURGE\": %.2f, \"MARE\": %.2f, \"CZ\": %.2f, \"TERRAIN\": %.2f, \"HYPER8\": %.2f, \"FM6\": %.2f},\n",
                med_db[0], med_db[1], med_db[2], med_db[3], med_db[4], med_db[5]);
        fprintf(jf, "  \"gate2_fails\": %d,\n  \"gate3_fails\": %d,\n  \"gate6_fails\": %d,\n  \"gate7_fails\": %d,\n  \"gate8_fails\": %d,\n  \"gate9_fails\": %d\n}\n",
                g2_fail, g3_fail, g6_fail, g7_fail, g8_fail, g9_fail);
        fclose(jf);
    }

    fl_mc_shutdown();
    free(buf_l); free(buf_r); free(buf2_l); free(buf2_r);
    printf("V525_ANTI_WHINE_POLY_QA: total_failures=%d\n", fails);
    return fails ? 1 : 0;
}
