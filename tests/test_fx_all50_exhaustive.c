/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * Exhaustive FX Test Suite & DSP Audit (Batch 2 - Track 2A):
 *   1. All 50 Insert FX (IT_SOFT..IT_USER, types 1..50) across slots 0..2 + MBSPLT routing
 *   2. All 17 Reverbs (G_RTYPE 0..16: stock + QG + MI Clouds/Beads) + C99 fallbacks
 *   3. AFTERBURNER (afterburner_crv.c)
 *   4. DLY 2 (dly_qg.c: STD, PING, ANLG, A+PP + pitch/spray/wide + dly_ev)
 *   5. RE-201 Tape Echo 3H (ul_re201_echo_block, modes 1..12)
 *   6. BBD Chorus (duell_bbd_block, hiss off/on)
 *   7. DIGI FRM (ul_adaa_fold_block 6 shapes + ul_bitcrush_block + ul_ring_mod_block + crv_track_filter)
 *   8. Master Comp / Limiter (G_DRLVL 0..5 + warm_amt + bass_mono + fx_lowcut + DUCK + ul_master_out_f32)
 *
 * Stimuli: deterministic impulse + 440 Hz sine + white noise at parameter extremes (0%, 50%, 100%)
 * followed by silence tail. Checks finite output, bounded peak, wet delta vs dry, and clean decay / low DC.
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
#define FELUCCA_ID "FM-1_900"
#define FL_IN(o, n, lo, hi) ((o) >= (lo) && (o) <= (hi) && (n) <= (hi) - (o))
#ifndef FELUCCA_VERSION
#define FELUCCA_VERSION "v2.60-TEST"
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
static int32_t fm1_enc_take(uint32_t e)
{
    int32_t s = host_enc[e % 7u];
    host_enc[e % 7u] = 0;
    return s;
}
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

extern void mi_w3_bind_fx(ul_w3_hooks_t *h);

static void trk_init_sound(track_t *t, uint32_t e, uint32_t pi)
{
    int32_t warm[2 * CTL];
    set_engine_of(t, e);
    apply_preset_to(t, pi);
    t->engine = t->eng_req;
    mix_block(warm, CTL);
}

static int g_pass = 0, g_fail = 0;

static void ck(const char *cat, const char *name, int ok, const char *detail)
{
    if (ok) {
        g_pass++;
    } else {
        g_fail++;
        printf("  [FAIL] [%s] %s (%s)\n", cat, name, detail ? detail : "");
    }
}

static void flush_w3_fdn(void)
{
    if (ul_w3_hooks.fdn_rev_f32) {
        float zero[CTL], wm[CTL], ws[CTL];
        uint32_t b;
        memset(zero, 0, sizeof zero);
        for (b = 0u; b < 4500u; b++)
            ul_w3_hooks.fdn_rev_f32(0u, zero, wm, ws, CTL, 0.0f, 1.0f, 0.0f, 0.5f, 0.0f);
    }
}

static void reset_all_fx(int bind_hooks)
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
    memset(ul_ins3, 0, sizeof ul_ins3);
    memset(ul_ar_cfg, 0, sizeof ul_ar_cfg);
    memset(ul_zdf_v, 0, sizeof ul_zdf_v);
    memset(crv_filt, 0, sizeof crv_filt);
    memset(crv_tf, 0, sizeof crv_tf);
    memset(&fx, 0, sizeof fx);
    memset(&hl, 0, sizeof hl);
    memset(&qgd, 0, sizeof qgd);
    memset(&duell_bbd, 0, sizeof duell_bbd);
    memset(&duell_rlc, 0, sizeof duell_rlc);
    memset(&duell_aw, 0, sizeof duell_aw);
    memset(&duell_aw_f32, 0, sizeof duell_aw_f32);
    memset(&duell_bm_f32, 0, sizeof duell_bm_f32);
    duell_bm_lp = 0;
    memset(&duell_fl, 0, sizeof duell_fl);
    memset(&afb_cfg, 0, sizeof afb_cfg);
    afb_ensure_defaults();
    memset(&afb, 0, sizeof afb);
    memset(afb_lines, 0, sizeof afb_lines);
    memset(afb_shim_buf, 0, sizeof afb_shim_buf);
    memset(afb_pre, 0, sizeof afb_pre);
    memset(dly_buf, 0, sizeof dly_buf);
    memset(cho_buf, 0, sizeof cho_buf);
    memset(eng_mem, 0, sizeof eng_mem);
    memset(eng_mem_owner, 0, sizeof eng_mem_owner);
    memset(ins, 0, sizeof ins);
    memset(ins_ul, 0, sizeof ins_ul);
    memset(ins_ul_side, 0, sizeof ins_ul_side);
    memset(ins_ul_sd, 0, sizeof ins_ul_sd);
    memset(&ul_user_dsp_cfg, 0, sizeof ul_user_dsp_cfg);
    memset(ul_envfol_q15, 0, sizeof ul_envfol_q15);
    memset(ul_scmp_gain_q15, 0, sizeof ul_scmp_gain_q15);
    ul_scmp_beat_ph = 0u;
    re201_flt_ph = 0u;
    fx_flush_req = 0;
    fx_all_off = 0;
    fx_lowcut = 0;
    lim_env = LIM_T;
    ul_lim_env = UL_LIM_T;
    ul_lim_hold = 0;
    dc_l = dc_r = dce_l = dce_r = 0;
    lc_l1 = lc_l2 = lc_r1 = lc_r2 = 0;
    memset(lce, 0, sizeof lce);
    ul_master_f32_reset_state();
    ul_mc.gr16 = ul_mc.slow16 = ul_mc.gr_pk = 0;
    ul_mc.g13 = 8192;
    ul_mlim_reset(&ul_mlim);
    ul_mlim.on = 0;
    ul_duck_trig = 0;
    ul_duck_pump_acc = 0;
    ul_duck_env = 0;
    ul_duck_gain = 32768;
    ul_blk_id = 1u;

    memset(&ul_w3_hooks, 0, sizeof ul_w3_hooks);
    if (bind_hooks) {
        mi_w3_bind_fx(&ul_w3_hooks);
        flush_w3_fdn();
    }
    rev_clear();
    for (i = 0u; i < 3u * NTRK; i++)
        ins_ul_reset(i / NTRK, i % NTRK);

    for (i = 0u; i < G_COUNT; i++)
        song.g[i] = GP[i].def;
    song.g[G_BPM] = 120;
    song.g[G_RTYPE] = 2;
    song.g[G_RSIZE] = 64;
    song.g[G_RDAMP] = 64;
    song.g[G_DMIX] = 90;
    song.g[G_DFDBK] = 50;
    song.g[G_DCOLOR] = 64;
    song.g[G_CRATE] = 48;
    song.g[G_CDEPTH] = 64;
    song.master_q12 = MASTER_FULL;

    for (i = 0u; i < NTRK; i++) {
        track_defaults(&trk[i]);
        trk[i].p[P_LEVEL] = (i == 0u) ? 104 : 0;
    }
}

/* Deterministic stimulus: Impulse + 440 Hz sine + white noise */
static void fill_stimulus(int32_t *buf, uint32_t n_act, uint32_t n_tot)
{
    uint32_t i;
    uint32_t rng = 0x13579BDFu;
    const double two_pi = 6.28318530717958647692;
    uint32_t imp_end = 16u;
    uint32_t sine_end = n_act / 2u;

    for (i = 0u; i < n_tot; i++) {
        if (i >= n_act) {
            buf[i] = 0;
        } else if (i < imp_end) {
            buf[i] = (i == 0u) ? 20000 : 0;
        } else if (i < sine_end) {
            double ph = two_pi * 440.0 * (double)(i - imp_end) / (double)FS;
            buf[i] = (int32_t)(16000.0 * sin(ph));
        } else {
            rng = rng * 1664525u + 1013904223u;
            int32_t wn = (int32_t)(rng >> 16) - 32768;
            buf[i] = (wn * 11000) >> 15;
        }
    }
}

typedef struct {
    int has_nan;
    int32_t peak_l, peak_r;
    double wet_delta_rms;
    double active_rms;
    double tail_rms;
    double late_rms;
    double tail_dc;
} fx_metrics_t;

static void analyze_stereo(const int32_t *dry_l, const int32_t *dry_r,
                           const int32_t *out_l, const int32_t *out_r,
                           uint32_t n_act, uint32_t n_tot, fx_metrics_t *m)
{
    uint32_t i;
    double diff_sq = 0.0, act_sq = 0.0, tail_sq = 0.0, late_sq = 0.0, dc_sum = 0.0;
    uint32_t tail_start = n_act + (FS / 20u); /* 50 ms into silence tail */
    uint32_t late_start = n_tot - (FS / 5u);  /* last 200 ms */
    uint32_t tail_cnt = 0u, late_cnt = 0u;

    memset(m, 0, sizeof *m);
    for (i = 0u; i < n_tot; i++) {
        int32_t al = out_l[i] < 0 ? -out_l[i] : out_l[i];
        int32_t ar = out_r[i] < 0 ? -out_r[i] : out_r[i];
        if (al > m->peak_l) m->peak_l = al;
        if (ar > m->peak_r) m->peak_r = ar;
        if (i < n_act) {
            double dl = (double)(out_l[i] - dry_l[i]) / 32768.0;
            double dr = (double)(out_r[i] - dry_r[i]) / 32768.0;
            double xl = (double)out_l[i] / 32768.0;
            double xr = (double)out_r[i] / 32768.0;
            diff_sq += 0.5 * (dl * dl + dr * dr);
            act_sq += 0.5 * (xl * xl + xr * xr);
        }
        if (i >= tail_start) {
            double xl = (double)out_l[i] / 32768.0;
            double xr = (double)out_r[i] / 32768.0;
            tail_sq += 0.5 * (xl * xl + xr * xr);
            tail_cnt++;
        }
        if (i >= late_start) {
            double xl = (double)out_l[i] / 32768.0;
            double xr = (double)out_r[i] / 32768.0;
            late_sq += 0.5 * (xl * xl + xr * xr);
            dc_sum += 0.5 * (xl + xr);
            late_cnt++;
        }
    }
    m->wet_delta_rms = sqrt(diff_sq / (double)(n_act ? n_act : 1u));
    m->active_rms = sqrt(act_sq / (double)(n_act ? n_act : 1u));
    m->tail_rms = tail_cnt ? sqrt(tail_sq / (double)tail_cnt) : 0.0;
    m->late_rms = late_cnt ? sqrt(late_sq / (double)late_cnt) : 0.0;
    m->tail_dc = late_cnt ? fabs(dc_sum / (double)late_cnt) : 0.0;
}

/* =========================================================================
 * 1. Exhaustive Audit: All 50 Insert Effects (IT_SOFT..IT_USER)
 * ========================================================================= */
static void test_all_50_inserts(void)
{
    enum { N_ACT = 16384u, N_TAIL = 24576u, N_TOT = N_ACT + N_TAIL }; /* ~0.37s stim + ~0.56s tail */
    static int32_t stim[N_TOT], dry_l[N_TOT], dry_r[N_TOT], out_l[N_TOT], out_r[N_TOT];
    static const int16_t EX[3] = {0, 64, 127};
    uint32_t ty, ex_i, i;
    char msg[256];

    printf("\n[1] Auditing all 50 Insert FX (IT_SOFT..IT_USER) across 0%% / 50%% / 100%% extremes...\n");
    fill_stimulus(stim, N_ACT, N_TOT);

    for (ty = 1u; ty < IT_N; ty++) {
        for (ex_i = 0u; ex_i < 3u; ex_i++) {
            int16_t pv = EX[ex_i];
            int16_t pa = pv, pb = pv, pc = pv;
            fx_metrics_t m;
            int nan_f = 0;

            /* Ensure SCMP at 50%/100% has active beat/envelope trigger, and 0% tests CLK/0% */
            reset_all_fx(1);
            if (ty == IT_SCMP && ex_i > 0u) {
                ul_envfol_q15[1] = 20000;
                ul_envfol_q15[2] = 20000;
                ul_envfol_q15[3] = 20000;
            }

            trk[0].p[P_ITYPE] = (int16_t)ty;
            trk[0].p[P_IA] = pa;
            trk[0].p[P_IB] = pb;
            trk[0].p[P_IC] = pc;
            trk[0].p[P_IMIX] = 127;

            for (i = 0u; i < N_TOT; i += CTL) {
                int32_t blk[CTL];
                uint32_t k;
                if (ty == IT_SCMP)
                    ul_scmp_beat_ph += (uint32_t)(((uint64_t)CTL * 120u * 106377600ull) >> 16);
                for (k = 0u; k < CTL; k++) {
                    dry_l[i + k] = dry_r[i + k] = stim[i + k];
                    blk[k] = stim[i + k];
                    ul_trk_f32_m[0][k] = (float)blk[k] * (1.0f / 32768.0f);
                }
                ul_trk_f32_m_on[0] = 1u;
                ins_ul_sd[0] = 0u;
                track_insert(&trk[0], blk, CTL);
                for (k = 0u; k < CTL; k++) {
                    int32_t sd = ins_ul_sd[0] ? ins_ul_side[0][k] : 0;
                    out_l[i + k] = blk[k] + sd;
                    out_r[i + k] = blk[k] - sd;
                    if (!ul_f32_isfinite(ul_trk_f32_m[0][k]))
                        nan_f = 1;
                }
            }

            analyze_stereo(dry_l, dry_r, out_l, out_r, N_ACT, N_TOT, &m);

            snprintf(msg, sizeof msg, "%s (ty=%u) ext=%d%%: finite & bounded (pk=%d/%d)",
                     N_ITYPE[ty], ty, (int)ex_i * 50, m.peak_l, m.peak_r);
            ck("INS50", msg, !nan_f && m.peak_l < 196608 && m.peak_r < 196608, "NaN or hard overflow");

            /* Expect measurable wet delta at MIX=100% (except SCMP/WIDE/APAN/TWIDTH at 0% where depth/level=0 intentionally yields dry) */
            if (!((ty == IT_SCMP || ty == IT_WIDE || ty == IT_APAN || ty == IT_TWIDTH) && ex_i == 0u)) {
                snprintf(msg, sizeof msg, "%s (ty=%u) ext=%d%%: wet delta > 0 (delta=%.5f)",
                         N_ITYPE[ty], ty, (int)ex_i * 50, m.wet_delta_rms);
                ck("INS50", msg, m.wet_delta_rms > 0.0005, "dead bypass");
            }

            /* Tail decay & DC check: ignore intentional vinyl hiss/clicks at 50%/100% or WARPS internal carrier TRI/NOISE when pc >= 32 */
            {
                double max_late = (ty == IT_VINYL && ex_i > 0u) ? 0.15
                                : (ty == IT_DELAY && ex_i == 2u) ? 0.25
                                : (ty == IT_WARPS && ex_i > 0u) ? 0.50 : 0.025;
                double max_dc   = 0.015;
                int decay_ok = (ty == IT_DELAY && ex_i == 2u) ? (m.late_rms < m.active_rms * 0.50) : 1;
                snprintf(msg, sizeof msg, "%s (ty=%u) ext=%d%%: clean tail & low DC (late=%.5f dc=%.5f)",
                         N_ITYPE[ty], ty, (int)ex_i * 50, m.late_rms, m.tail_dc);
                ck("INS50", msg, m.late_rms < max_late && decay_ok && m.tail_dc < max_dc, "runaway tail or DC");
            }
        }

        /* Dedicated WARPS self-carrier decay check (pc=0: SELF, pa=64, pb=127) */
        if (ty == IT_WARPS) {
            fx_metrics_t m;
            reset_all_fx(1);
            trk[0].p[P_ITYPE] = IT_WARPS;
            trk[0].p[P_IA] = 64; trk[0].p[P_IB] = 127; trk[0].p[P_IC] = 0; trk[0].p[P_IMIX] = 127;
            for (i = 0u; i < N_TOT; i += CTL) {
                int32_t blk[CTL];
                uint32_t k;
                for (k = 0u; k < CTL; k++) {
                    dry_l[i + k] = dry_r[i + k] = stim[i + k];
                    blk[k] = stim[i + k];
                    ul_trk_f32_m[0][k] = (float)blk[k] * (1.0f / 32768.0f);
                }
                ul_trk_f32_m_on[0] = 1u;
                ins_ul_sd[0] = 0u;
                track_insert(&trk[0], blk, CTL);
                for (k = 0u; k < CTL; k++) {
                    int32_t sd = ins_ul_sd[0] ? ins_ul_side[0][k] : 0;
                    out_l[i + k] = blk[k] + sd;
                    out_r[i + k] = blk[k] - sd;
                }
            }
            analyze_stereo(dry_l, dry_r, out_l, out_r, N_ACT, N_TOT, &m);
            ck("INS50", "WARPS (cs=SELF, pc=0): clean tail decay & wet delta > 0",
               m.wet_delta_rms > 0.001 && m.late_rms < 0.025 && m.tail_dc < 0.015, "WARPS SELF fail");
        }

        /* Also verify MIX=0% is bit-identical dry bypass for every type */
        {
            int32_t blk[CTL];
            uint32_t k;
            reset_all_fx(1);
            trk[0].p[P_ITYPE] = (int16_t)ty;
            trk[0].p[P_IA] = 64; trk[0].p[P_IB] = 64; trk[0].p[P_IC] = 64;
            trk[0].p[P_IMIX] = 0;
            for (k = 0u; k < CTL; k++) blk[k] = stim[k + 128u];
            track_insert(&trk[0], blk, CTL);
            ck("INS50", N_ITYPE[ty], memcmp(blk, stim + 128u, sizeof blk) == 0 && !ins_ul_sd[0], "MIX=0 not bit-identical");
        }
    }

    /* Verify Slots 2 & 3 (ul_ext.ins2 & ul_ins3) + MBSPLT C99 case 48 */
    {
        int32_t blk[CTL];
        uint32_t k;
        reset_all_fx(1);
        trk[0].p[P_ITYPE] = IT_OFF;
        ul_ext.ins2[0].type = IT_OTT; ul_ext.ins2[0].a = 90; ul_ext.ins2[0].b = 127; ul_ext.ins2[0].c = 64; ul_ext.ins2[0].mix = 127;
        ul_ins3[0].type = IT_MBSPLT; ul_ins3[0].a = 30; ul_ins3[0].b = 64; ul_ins3[0].c = 64; ul_ins3[0].mix = 127;
        for (k = 0u; k < CTL; k++) blk[k] = stim[k + 128u];
        track_insert(&trk[0], blk, CTL);
        ck("INS50", "Slot 2 (OTT) + Slot 3 (MBSPLT fallback) active", memcmp(blk, stim + 128u, sizeof blk) != 0, "slots 2/3 dead");
    }

    /* Verify C99 fallbacks for CONVL (47), NNTUBE (49), WARPS (28), FREQS (29) */
    {
        static const uint32_t C99_TYS[4] = {IT_WARPS, IT_FREQS, IT_CONVL, IT_NNTUBE};
        uint32_t j;
        for (j = 0u; j < 4u; j++) {
            uint32_t cty = C99_TYS[j];
            int diff = 0, bnd = 1;
            reset_all_fx(0); /* hooks OFF -> C99 fallback */
            trk[0].p[P_ITYPE] = (int16_t)cty;
            trk[0].p[P_IA] = 64; trk[0].p[P_IB] = 80; trk[0].p[P_IC] = 96; trk[0].p[P_IMIX] = 127;
            for (i = 0u; i < N_TOT; i += CTL) {
                int32_t blk[CTL];
                uint32_t k;
                memcpy(blk, stim + i, sizeof blk);
                ins_ul_sd[0] = 0u;
                track_insert(&trk[0], blk, CTL);
                for (k = 0u; k < CTL; k++) {
                    if (blk[k] != stim[i + k]) diff = 1;
                    if (abs(blk[k]) > 196608) bnd = 0;
                }
            }
            ck("INS50-C99", N_ITYPE[cty], diff && bnd, "C99 fallback failed");
        }
    }
}

/* =========================================================================
 * 2. Exhaustive Audit: All 17 Reverbs (G_RTYPE 0..16)
 * ========================================================================= */
static void test_all_17_reverbs(void)
{
    enum { N_ACT = 44100u, N_TAIL = 264600u, N_TOT = N_ACT + N_TAIL }; /* up to 1.0s active + 6.0s tail for 8x Beads DT */
    static int32_t stim[N_TOT], zero[N_TOT], out_l[N_TOT], out_r[N_TOT];
    static const int16_t EX_SZ[3] = {0, 64, 127};
    static const int16_t EX_DP[3] = {0, 64, 127};
    uint32_t rt, ex_i, i;
    char msg[256];

    printf("\n[2] Auditing all 17 Reverbs (G_RTYPE 0..16) across 0%% / 50%% / 100%% extremes...\n");
    fill_stimulus(stim, N_ACT, N_TOT);
    memset(zero, 0, sizeof zero);

    for (rt = 0u; rt < 17u; rt++) {
        uint32_t n_act_r = (rt >= 13u) ? 44100u : 16384u;
        uint32_t n_tot_r = (rt == 13u) ? (n_act_r + 264600u)
                         : ((rt >= 14u) ? (n_act_r + 154350u)
                         : ((rt >= 9u) ? (n_act_r + 88200u) : (n_act_r + 44100u)));
        fill_stimulus(stim, n_act_r, n_tot_r);

        for (ex_i = 0u; ex_i < 3u; ex_i++) {
            fx_metrics_t m;
            int nan_f = 0;

            reset_all_fx(1);
            song.g[G_RTYPE] = (int16_t)rt;
            /* For Beads (rt 13..16), SIZE 0..126 is Granular Mode (SIZE 127 engages 1.5s Delay Mode transition tested below) */
            song.g[G_RSIZE] = (rt >= 13u && ex_i == 2u) ? 126 : EX_SZ[ex_i];
            song.g[G_RDAMP] = EX_DP[ex_i];
            song.g[G_DMIX] = 0;
            song.g[G_CDEPTH] = 0;
            if (rt >= 13u) {
                /* Beads Granular: DT has 32s buffer (8x ratio), so pos 0/8/16 stays <= 0.5s inside 1.0s active window */
                static const uint8_t BDS_POS[3] = {0u, 8u, 16u};
                static const uint8_t BDS_DENS[3] = {48u, 63u, 120u};
                mifx_ensure_defaults();
                mifx.pos = BDS_POS[ex_i];
                mifx.dens = BDS_DENS[ex_i];
                mifx.pitch = (int8_t)(ex_i == 0u ? -12 : (ex_i == 1u ? 0 : 12));
                mifx.freeze = 0;
            } else if (rt >= 9u) {
                mifx_ensure_defaults();
                mifx.pos = (uint8_t)(ex_i == 0u ? 0 : (ex_i == 1u ? 64 : 127));
                mifx.dens = (uint8_t)(ex_i == 0u ? 16 : (ex_i == 1u ? 64 : 112));
                mifx.pitch = (int8_t)(ex_i == 0u ? -12 : (ex_i == 1u ? 0 : 12));
                mifx.freeze = 0;
            }

            for (i = 0u; i < n_tot_r; i += CTL) {
                int32_t cho_in[CTL], dly_in[CTL], rev_in[CTL], wet[CTL];
                uint32_t k;
                memset(cho_in, 0, sizeof cho_in);
                memset(dly_in, 0, sizeof dly_in);
                memset(wet, 0, sizeof wet);
                for (k = 0u; k < CTL; k++) {
                    rev_in[k] = stim[i + k];
                    ul_send_f_v[k] = (float)rev_in[k] * (1.0f / 32768.0f);
                }
                ul_send_f_v_on = 1u;
                fx_buses(cho_in, dly_in, rev_in, wet, CTL);
                for (k = 0u; k < CTL; k++) {
                    float fl = ul_bus_f32_wet_on ? ul_bus_f32_l[k] : ((float)wet[k] * (1.0f / 32768.0f));
                    float fr = ul_bus_f32_wet_on ? ul_bus_f32_r[k] : ((float)wet[k] * (1.0f / 32768.0f));
                    if (!ul_f32_isfinite(fl) || !ul_f32_isfinite(fr))
                        nan_f = 1;
                    out_l[i + k] = (int32_t)lrintf(fm_clampf(fl, -8.0f, 8.0f) * 32768.0f);
                    out_r[i + k] = (int32_t)lrintf(fm_clampf(fr, -8.0f, 8.0f) * 32768.0f);
                }
            }

            analyze_stereo(zero, zero, out_l, out_r, n_act_r, n_tot_r, &m);

            snprintf(msg, sizeof msg, "%s (rt=%u) ext=%d%%: finite & bounded (pk=%d/%d)",
                     N_RTYPE[rt], rt, (int)ex_i * 50, m.peak_l, m.peak_r);
            ck("REV17", msg, !nan_f && m.peak_l < 131072 && m.peak_r < 131072, "NaN or explosion");

            snprintf(msg, sizeof msg, "%s (rt=%u) ext=%d%%: wet output > 0 (rms=%.5f)",
                     N_RTYPE[rt], rt, (int)ex_i * 50, m.active_rms);
            ck("REV17", msg, m.active_rms > 0.002, "dead reverb");

            snprintf(msg, sizeof msg, "%s (rt=%u) ext=%d%%: low DC & non-explosive tail (late=%.5f dc=%.5f)",
                     N_RTYPE[rt], rt, (int)ex_i * 50, m.late_rms, m.tail_dc);
            /* At 100% (SIZE=127), FDN8/SHIMR/CLOUD/RESO/VTINY/BDS have 15-48s decay; at 0%/50%, tail must decay strongly */
            int tail_ok = (ex_i < 2u) ? (m.late_rms < m.active_rms * 0.90 && m.late_rms < 0.15) : (m.late_rms < 0.65);
            ck("REV17", msg, tail_ok && m.tail_dc < 0.02, "runaway tail or DC");
        }
    }
    fill_stimulus(stim, 16384u, 16384u + 44100u);

    /* Dedicated Beads Delay Mode (SIZE=127, 1.5s crossfade -> active delay + 2.0s tail) for all 4 BDS media (rt 13..16) */
    for (rt = 13u; rt <= 16u; rt++) {
        enum { BD_ACT = 110250u, BD_TAIL = 88200u, BD_TOT = BD_ACT + BD_TAIL }; /* 2.5s active + 2.0s tail */
        static int32_t bd_stim[BD_TOT], bd_zero[BD_TOT], bd_l[BD_TOT], bd_r[BD_TOT];
        fx_metrics_t m;
        int nan_f = 0;
        fill_stimulus(bd_stim, BD_ACT, BD_TOT);
        memset(bd_zero, 0, sizeof bd_zero);
        reset_all_fx(1);
        song.g[G_RTYPE] = (int16_t)rt;
        song.g[G_RSIZE] = 127; /* Delay Mode */
        song.g[G_RDAMP] = 64;
        song.g[G_DMIX] = 0;
        song.g[G_CDEPTH] = 0;
        mifx_ensure_defaults();
        mifx.pos = 8u; /* (8/127)^2 * 32s = ~127ms on DT, ~16ms on DG -> responsive delay after 1.5s transition */
        mifx.dens = 64u;
        mifx.pitch = 0;
        mifx.freeze = 0;
        for (i = 0u; i < BD_TOT; i += CTL) {
            int32_t cho_in[CTL], dly_in[CTL], rev_in[CTL], wet[CTL];
            uint32_t k;
            memset(cho_in, 0, sizeof cho_in);
            memset(dly_in, 0, sizeof dly_in);
            memset(wet, 0, sizeof wet);
            for (k = 0u; k < CTL; k++) {
                rev_in[k] = bd_stim[i + k];
                ul_send_f_v[k] = (float)rev_in[k] * (1.0f / 32768.0f);
            }
            ul_send_f_v_on = 1u;
            fx_buses(cho_in, dly_in, rev_in, wet, CTL);
            for (k = 0u; k < CTL; k++) {
                float fl = ul_bus_f32_wet_on ? ul_bus_f32_l[k] : ((float)wet[k] * (1.0f / 32768.0f));
                float fr = ul_bus_f32_wet_on ? ul_bus_f32_r[k] : ((float)wet[k] * (1.0f / 32768.0f));
                if (!ul_f32_isfinite(fl) || !ul_f32_isfinite(fr))
                    nan_f = 1;
                bd_l[i + k] = (int32_t)lrintf(fm_clampf(fl, -8.0f, 8.0f) * 32768.0f);
                bd_r[i + k] = (int32_t)lrintf(fm_clampf(fr, -8.0f, 8.0f) * 32768.0f);
            }
        }
        analyze_stereo(bd_zero, bd_zero, bd_l, bd_r, BD_ACT, BD_TOT, &m);
        snprintf(msg, sizeof msg, "%s (rt=%u) SIZE=127 DelayMode: bounded, wet=%.5f, late=%.5f, dc=%.5f",
                 N_RTYPE[rt], rt, m.active_rms, m.late_rms, m.tail_dc);
        ck("REV17", msg, !nan_f && m.peak_l < 131072 && m.peak_r < 131072 && m.active_rms > 0.002 && m.late_rms < 0.65 && m.tail_dc < 0.02,
           "BDS DelayMode fail");
    }

    /* Also verify C99 fallback reverbs (hooks=0) for HALL/PLATE/FDN8/SHIMR/CLOUD */
    {
        static const uint32_t C99_RT[5] = {2u, 3u, 4u, 6u, 8u};
        uint32_t j;
        for (j = 0u; j < 5u; j++) {
            uint32_t rt_c = C99_RT[j];
            fx_metrics_t m;
            reset_all_fx(0);
            song.g[G_RTYPE] = (int16_t)rt_c;
            song.g[G_RSIZE] = 64;
            song.g[G_RDAMP] = 64;
            song.g[G_DMIX] = 0;
            for (i = 0u; i < 16384u + 44100u; i += CTL) {
                int32_t cho_in[CTL], dly_in[CTL], rev_in[CTL], wet[CTL];
                uint32_t k;
                memset(cho_in, 0, sizeof cho_in);
                memset(dly_in, 0, sizeof dly_in);
                memset(wet, 0, sizeof wet);
                for (k = 0u; k < CTL; k++) rev_in[k] = stim[i + k];
                fx_buses(cho_in, dly_in, rev_in, wet, CTL);
                for (k = 0u; k < CTL; k++) {
                    int32_t sd = hl.side ? rev_side[k] : 0;
                    out_l[i + k] = wet[k] + sd;
                    out_r[i + k] = wet[k] - sd;
                }
            }
            analyze_stereo(zero, zero, out_l, out_r, 16384u, 16384u + 44100u, &m);
            ck("REV17-C99", N_RTYPE[rt_c], m.active_rms > 0.002 && m.peak_l < 131072 && m.tail_dc < 0.02, "C99 reverb fail");
        }
    }
}

/* =========================================================================
 * 3. AFTERBURNER (afterburner_crv.c)
 * ========================================================================= */
static void test_afterburner(void)
{
    enum { N_ACT = 16384u, N_TAIL = 44100u, N_TOT = N_ACT + N_TAIL };
    static int32_t stim[N_TOT], dry_l[N_TOT], dry_r[N_TOT], out_l[N_TOT], out_r[N_TOT];
    static const uint8_t TIME[3] = {10, 35, 60};
    static const uint8_t AMT[3]  = {16, 64, 127};
    static const uint8_t DAMP[3] = {0, 64, 127};
    uint32_t ex_i, i;
    char msg[192];

    printf("\n[3] Auditing AFTERBURNER (afterburner_crv.c)...\n");
    fill_stimulus(stim, N_ACT, N_TOT);

    /* OFF bypass test */
    reset_all_fx(1);
    afb_cfg.on = 0;
    {
        int32_t wet[CTL], side[CTL], pre[CTL], ref[CTL];
        uint32_t k;
        for (k = 0u; k < CTL; k++) {
            wet[k] = stim[k];
            ref[k] = stim[k];
            side[k] = 0;
            pre[k] = 0;
        }
        afb_process(wet, side, pre, CTL, 1);
        ck("AFB", "OFF is bit-identical bypass", memcmp(wet, ref, sizeof wet) == 0, "OFF modified buffer");
    }

    for (ex_i = 0u; ex_i < 3u; ex_i++) {
        fx_metrics_t m;
        reset_all_fx(1);
        afb_cfg.on = 1;
        afb_cfg.time = TIME[ex_i];
        afb_cfg.amt = AMT[ex_i];
        afb_cfg.damp = DAMP[ex_i];

        for (i = 0u; i < N_TOT; i += CTL) {
            int32_t wet[CTL], side[CTL], pre[CTL];
            uint32_t k;
            for (k = 0u; k < CTL; k++) {
                wet[k] = stim[i + k] >> 1;
                dry_l[i + k] = dry_r[i + k] = wet[k];
                side[k] = 0;
                pre[k] = 0;
            }
            afb_process(wet, side, pre, CTL, 0);
            for (k = 0u; k < CTL; k++) {
                out_l[i + k] = wet[k] + side[k];
                out_r[i + k] = wet[k] - side[k];
            }
        }
        analyze_stereo(dry_l, dry_r, out_l, out_r, N_ACT, N_TOT, &m);
        snprintf(msg, sizeof msg, "AFTERBURNER ext=%d%% (time=%u amt=%u): bounded, wet delta=%.5f, dc=%.5f",
                 (int)ex_i * 50, TIME[ex_i], AMT[ex_i], m.wet_delta_rms, m.tail_dc);
        ck("AFB", msg, m.peak_l < 196608 && m.peak_r < 196608 && m.wet_delta_rms > 0.001 && m.tail_dc < 0.015, "AFB failure");
    }
}

/* =========================================================================
 * 4. DLY 2 (dly_qg.c) & 5. RE-201 Tape Echo 3H & 6. BBD Chorus
 * ========================================================================= */
static void test_dly2_re201_bbd(void)
{
    enum { N_ACT = 16384u, N_TAIL = 44100u, N_TOT = N_ACT + N_TAIL };
    static int32_t stim[N_TOT], zero[N_TOT], out_l[N_TOT], out_r[N_TOT];
    uint32_t mode, ex_i, i;
    char msg[256];

    fill_stimulus(stim, N_ACT, N_TOT);
    memset(zero, 0, sizeof zero);

    printf("\n[4] Auditing DLY 2 (STD/PING/ANLG/A+PP + pitch/spray/wide + dly_ev)...\n");
    for (mode = 0u; mode < 4u; mode++) {
        for (ex_i = 0u; ex_i < 3u; ex_i++) {
            static const int32_t PITCH_V[3] = {0, 7, 12};
            static const int32_t SP_V[3] = {0, 64, 127};
            static const int32_t FB_V[3] = {0, 64, 127};
            fx_metrics_t m;

            reset_all_fx(1);
            song.g[G_RTYPE] = 0;
            song.g[G_DTIME] = 2; /* short 1/16 so echoes arrive inside window */
            song.g[G_DFDBK] = (int16_t)FB_V[ex_i];
            song.g[G_DCOLOR] = (int16_t)(ex_i == 0u ? 0 : (ex_i == 1u ? 64 : 127));
            song.g[G_DMIX] = (int16_t)(ex_i == 0u ? 64 : (ex_i == 1u ? 96 : 127));
            qgd_set((int32_t)mode, PITCH_V[ex_i], SP_V[ex_i], SP_V[ex_i]);

            for (i = 0u; i < N_TOT; i += CTL) {
                int32_t cho_in[CTL], dly_in[CTL], rev_in[CTL], wet[CTL];
                uint32_t k;
                memset(cho_in, 0, sizeof cho_in);
                memset(rev_in, 0, sizeof rev_in);
                memset(wet, 0, sizeof wet);
                for (k = 0u; k < CTL; k++) dly_in[k] = stim[i + k];
                fx_buses(cho_in, dly_in, rev_in, wet, CTL);
                for (k = 0u; k < CTL; k++) {
                    int32_t sd = qgd.has_side ? qgd.side[k] : 0;
                    out_l[i + k] = wet[k] + sd;
                    out_r[i + k] = wet[k] - sd;
                }
            }
            analyze_stereo(zero, zero, out_l, out_r, N_ACT, N_TOT, &m);
            int tail_ok = (ex_i < 2u) ? (m.late_rms < 0.05) : (m.late_rms < 0.70);
            snprintf(msg, sizeof msg, "DLY2 %s ext=%d%%: bounded, wet=%.5f, late=%.5f, dc=%.5f",
                     N_QGDMODE[mode], (int)ex_i * 50, m.active_rms, m.late_rms, m.tail_dc);
            ck("DLY2", msg, m.peak_l < 131072 && m.peak_r < 131072 && m.active_rms > 0.005 && tail_ok && m.tail_dc < 0.02, "DLY2 failure");
        }
    }
    /* Negative pitch -12 st + dly_ev=1 (RAND) & 2 (OCT) */
    {
        uint32_t ev;
        for (ev = 1u; ev <= 2u; ev++) {
            fx_metrics_t m;
            reset_all_fx(1);
            song.g[G_DTIME] = 2;
            song.g[G_DFDBK] = 75;
            song.g[G_DMIX] = 110;
            qgd_set(3, -12, 80, 96);
            ul_ext.dly_ev = (uint8_t)ev;
            for (i = 0u; i < N_TOT; i += CTL) {
                int32_t cho_in[CTL], dly_in[CTL], rev_in[CTL], wet[CTL];
                uint32_t k;
                memset(cho_in, 0, sizeof cho_in);
                memset(rev_in, 0, sizeof rev_in);
                memset(wet, 0, sizeof wet);
                for (k = 0u; k < CTL; k++) dly_in[k] = stim[i + k];
                fx_buses(cho_in, dly_in, rev_in, wet, CTL);
                for (k = 0u; k < CTL; k++) {
                    int32_t sd = qgd.has_side ? qgd.side[k] : 0;
                    out_l[i + k] = wet[k] + sd;
                    out_r[i + k] = wet[k] - sd;
                }
            }
            analyze_stereo(zero, zero, out_l, out_r, N_ACT, N_TOT, &m);
            snprintf(msg, sizeof msg, "DLY2 dly_ev=%u (-12st): bounded, wet=%.5f, late=%.5f", ev, m.active_rms, m.late_rms);
            ck("DLY2", msg, m.peak_l < 131072 && m.active_rms > 0.005 && m.late_rms < 0.15, "DLY2 ev failure");
        }
    }

    printf("\n[5] Auditing RE-201 Tape Echo 3H (all 12 modes)...\n");
    for (mode = 1u; mode <= UL_RE201_NMODES; mode++) {
        for (ex_i = 0u; ex_i < 3u; ex_i++) {
            static const int16_t FB[3] = {0, 64, 120};
            fx_metrics_t m;
            reset_all_fx(1);
            ul_ext.duell_rsv[0] = (uint8_t)mode;
            song.g[G_MIDI] = 0;
            ul_ext.dly_ev = 0;
            song.g[G_DTIME] = 2;
            song.g[G_DFDBK] = FB[ex_i];
            song.g[G_DCOLOR] = (int16_t)(ex_i * 63);
            song.g[G_DMIX] = (int16_t)(ex_i == 0u ? 64 : (ex_i == 1u ? 96 : 127));
            for (i = 0u; i < N_TOT; i += CTL) {
                int32_t cho_in[CTL], dly_in[CTL], rev_in[CTL], wet[CTL];
                uint32_t k;
                memset(cho_in, 0, sizeof cho_in);
                memset(rev_in, 0, sizeof rev_in);
                memset(wet, 0, sizeof wet);
                for (k = 0u; k < CTL; k++) dly_in[k] = stim[i + k];
                fx_buses(cho_in, dly_in, rev_in, wet, CTL);
                for (k = 0u; k < CTL; k++) out_l[i + k] = out_r[i + k] = wet[k];
            }
            analyze_stereo(zero, zero, out_l, out_r, N_ACT, N_TOT, &m);
            int tail_ok = (ex_i < 2u) ? (m.late_rms < 0.05) : (m.late_rms < 0.35);
            snprintf(msg, sizeof msg, "RE-201 %s ext=%d%%: bounded, wet=%.5f, late=%.5f, dc=%.5f",
                     N_UL_RE201_MODE[mode - 1u], (int)ex_i * 50, m.active_rms, m.late_rms, m.tail_dc);
            ck("RE201", msg, m.peak_l < 131072 && m.active_rms > 0.005 && tail_ok && m.tail_dc < 0.015, "RE-201 failure");
        }
    }

    printf("\n[6] Auditing BBD Chorus (hiss off/on across 0%% / 50%% / 100%%)...\n");
    {
        uint32_t hiss;
        for (hiss = 0u; hiss <= 1u; hiss++) {
            for (ex_i = 0u; ex_i < 3u; ex_i++) {
                fx_metrics_t m;
                reset_all_fx(1);
                ul_ext.bbd_on = 1;
                ul_ext.bbd_hiss = (uint8_t)hiss;
                song.g[G_CRATE] = (int16_t)(ex_i * 63);
                song.g[G_CDEPTH] = (int16_t)(ex_i * 63);
                song.g[G_DMIX] = 0;
                for (i = 0u; i < N_TOT; i += CTL) {
                    int32_t cho_in[CTL], dly_in[CTL], rev_in[CTL], wet[CTL];
                    uint32_t k;
                    memset(dly_in, 0, sizeof dly_in);
                    memset(rev_in, 0, sizeof rev_in);
                    memset(wet, 0, sizeof wet);
                    for (k = 0u; k < CTL; k++) cho_in[k] = stim[i + k];
                    fx_buses(cho_in, dly_in, rev_in, wet, CTL);
                    for (k = 0u; k < CTL; k++) {
                        int32_t sd = duell_bbd.has_side ? duell_bbd.side[k] : 0;
                        out_l[i + k] = wet[k] + sd;
                        out_r[i + k] = wet[k] - sd;
                    }
                }
                analyze_stereo(zero, zero, out_l, out_r, N_ACT, N_TOT, &m);
                snprintf(msg, sizeof msg, "BBD hiss=%u ext=%d%%: bounded, wet=%.5f, late=%.5f, dc=%.5f",
                         hiss, (int)ex_i * 50, m.active_rms, m.late_rms, m.tail_dc);
                ck("BBD", msg, m.peak_l < 131072 && m.active_rms > 0.01 && m.late_rms < 0.01 && m.tail_dc < 0.01, "BBD failure");
            }
        }
    }
}

/* =========================================================================
 * 7. DIGI FRM (ADAA folder 6 shapes + bitcrush + ring mod + DJ filter)
 * ========================================================================= */
static void test_digi_frm(void)
{
    enum { N_ACT = 8192u, N_TAIL = 24576u, N_TOT = N_ACT + N_TAIL };
    static const char *const SHP_NAMES[AR_SHP_N] = {"FOLD", "ASYM", "SIN", "WEST", "CHEB", "SOFT"};
    static int32_t stim[N_TOT], out_l[N_TOT], out_r[N_TOT];
    uint32_t shp, ex_i, i;
    char msg[256];

    printf("\n[7] Auditing DIGI FRM (6 ADAA shapes + bitcrush + ring mod + crv_track_filter)...\n");
    fill_stimulus(stim, N_ACT, N_TOT);

    /* 7a. 6 Wavefolder shapes + bitcrush + ring mod */
    for (shp = 0u; shp < AR_SHP_N; shp++) {
        for (ex_i = 0u; ex_i < 3u; ex_i++) {
            uint8_t famt = (uint8_t)(ex_i == 0u ? 10 : (ex_i == 1u ? 50 : 100));
            uint8_t bcr  = (uint8_t)(ex_i == 0u ? 0 : (ex_i == 1u ? 64 : 127));
            uint8_t ramt = (uint8_t)(ex_i == 0u ? 0 : (ex_i == 1u ? 50 : 100));
            fx_metrics_t m;

            reset_all_fx(1);
            for (i = 0u; i < N_TOT; i += CTL) {
                int32_t buf[CTL], mod[CTL];
                uint32_t k;
                memcpy(buf, stim + i, sizeof buf);
                for (k = 0u; k < CTL; k++) mod[k] = (int32_t)(16000.0 * sin(2.0 * 3.141592653589793 * 130.0 * (double)(i + k) / (double)FS));
                ul_adaa_fold_block(&ul_zdf_v[0][0], buf, CTL, famt, (uint8_t)shp);
                if (bcr) ul_bitcrush_block(&ul_zdf_v[0][0], buf, CTL, bcr);
                if (ramt) ul_ring_mod_block(buf, mod, CTL, ramt);
                for (k = 0u; k < CTL; k++) out_l[i + k] = out_r[i + k] = buf[k];
            }
            analyze_stereo(stim, stim, out_l, out_r, N_ACT, N_TOT, &m);
            snprintf(msg, sizeof msg, "DIGI FRM shape=%u (%s) ext=%d%%: bounded, wet=%.5f, late=%.5f, dc=%.5f",
                     shp, SHP_NAMES[shp], (int)ex_i * 50, m.wet_delta_rms, m.late_rms, m.tail_dc);
            ck("DIGIFRM", msg, m.peak_l <= 65535 && m.wet_delta_rms > 0.005 && m.late_rms < 0.005 && m.tail_dc < 0.005, "DIGI FRM failure");
        }
    }

    /* 7b. crv_track_filter DJ Filter (-64..+63) */
    {
        static const int8_t FLT_VALS[5] = {-64, -32, 0, 32, 63};
        uint32_t fi;
        for (fi = 0u; fi < 5u; fi++) {
            int8_t fv = FLT_VALS[fi];
            fx_metrics_t m;
            reset_all_fx(1);
            crv_filt[0] = fv;
            for (i = 0u; i < N_TOT; i += CTL) {
                int32_t b[CTL], d[CTL];
                uint32_t k;
                memcpy(b, stim + i, sizeof b);
                for (k = 0u; k < CTL; k++) d[k] = stim[i + k] >> 1;
                crv_track_filter(&trk[0], b, d, CTL);
                for (k = 0u; k < CTL; k++) {
                    out_l[i + k] = b[k];
                    out_r[i + k] = d[k];
                }
            }
            analyze_stereo(stim, stim, out_l, out_r, N_ACT, N_TOT, &m);
            if (fv == 0) {
                ck("DIGIFRM", "crv_track_filter=0 is bit-identical bypass",
                   memcmp(out_l, stim, N_TOT * sizeof(int32_t)) == 0, "DJ filter non-zero bypass");
            } else {
                snprintf(msg, sizeof msg, "crv_track_filter=%d: bounded, wet=%.5f, late=%.5f, dc=%.5f",
                         fv, m.wet_delta_rms, m.late_rms, m.tail_dc);
                ck("DIGIFRM", msg, m.peak_l < 131072 && m.wet_delta_rms > 0.01 && m.late_rms < 0.005 && m.tail_dc < 0.005, "DJ filter failure");
            }
        }
    }
}

/* =========================================================================
 * 8. Master Comp / Limiter (G_DRLVL 0..5 + Warmth + BassMono + Lowcut + Duck)
 * ========================================================================= */
static void test_master_comp_limiter(void)
{
    enum { N_ACT = 16384u, N_TAIL = 24576u, N_TOT = N_ACT + N_TAIL };
    static int32_t stim[N_TOT], dry_l[N_TOT], dry_r[N_TOT], out_l[N_TOT], out_r[N_TOT];
    uint32_t mode, ex_i, i;
    char msg[256];

    printf("\n[8] Auditing Master Comp / Limiter (G_DRLVL 0..5 + Warmth/BassMono/Lowcut/Duck)...\n");
    fill_stimulus(stim, N_ACT, N_TOT);

    for (mode = 0u; mode < 6u; mode++) {
        for (ex_i = 0u; ex_i < 3u; ex_i++) {
            float drv_scale = (ex_i == 0u) ? 0.4f : ((ex_i == 1u) ? 1.5f : 5.0f);
            float max_abs = 0.0f;
            int nan_f = 0;
            double diff_sq = 0.0, late_sq = 0.0, dc_sum = 0.0;
            uint32_t late_cnt = 0u;

            reset_all_fx(1);
            song.g[G_DRLVL] = (int16_t)mode;
            ul_ext.warm_amt = (uint8_t)(ex_i * 50u);
            ul_ext.bass_mono = (uint8_t)(ex_i * 50u);
            fx_lowcut = (uint8_t)(ex_i % 3u);

            for (i = 0u; i < N_TOT; i += CTL) {
                float fl[CTL], fr[CTL], dl[CTL], dr[CTL];
                uint32_t k;
                int lim_on = 0;
                for (k = 0u; k < CTL; k++) {
                    float s = (float)stim[i + k] * (1.0f / 32768.0f) * drv_scale;
                    fl[k] = dl[k] = s;
                    fr[k] = dr[k] = s * 0.8f;
                }
                duell_bass_mono_f32(fl, fr, CTL);
                duell_warm_stage_f32(fl, fr, CTL);
                if (mode > 0u)
                    lim_on = ul_master_comp_block_f32(fl, fr, CTL);
                ul_master_out_f32(fl, fr, CTL, lim_on);

                for (k = 0u; k < CTL; k++) {
                    float al, ar;
                    if (!ul_f32_isfinite(fl[k]) || !ul_f32_isfinite(fr[k]))
                        nan_f = 1;
                    al = fabsf(fl[k]);
                    ar = fabsf(fr[k]);
                    if (al > max_abs) max_abs = al;
                    if (ar > max_abs) max_abs = ar;
                    if (i + k < N_ACT) {
                        double d0 = (double)(fl[k] - dl[k]);
                        double d1 = (double)(fr[k] - dr[k]);
                        diff_sq += 0.5 * (d0 * d0 + d1 * d1);
                    }
                    if (i + k >= N_TOT - (FS / 5u)) {
                        late_sq += 0.5 * ((double)fl[k] * fl[k] + (double)fr[k] * fr[k]);
                        dc_sum += 0.5 * ((double)fl[k] + (double)fr[k]);
                        late_cnt++;
                    }
                }
            }
            {
                double delta_rms = sqrt(diff_sq / (double)N_ACT);
                double late_rms = late_cnt ? sqrt(late_sq / (double)late_cnt) : 0.0;
                double tail_dc = late_cnt ? fabs(dc_sum / (double)late_cnt) : 0.0;
                snprintf(msg, sizeof msg, "MASTER %s drive=%.1fx: max=%.5f <= 0.90, delta=%.5f, late=%.5f, dc=%.5f",
                         N_MCOMP[mode], drv_scale, max_abs, delta_rms, late_rms, tail_dc);
                ck("MASTER", msg, !nan_f && max_abs <= 0.90f && late_rms < 0.005 && tail_dc < 0.005, "master limiter/comp fail");
                if (mode > 0u || ex_i > 0u) {
                    snprintf(msg, sizeof msg, "MASTER %s drive=%.1fx: wet delta > 0", N_MCOMP[mode], drv_scale);
                    ck("MASTER", msg, delta_rms > 0.001, "master dead bypass");
                }
            }
        }
    }

    /* Full mix_block() end-to-end Master + DUCK test */
    {
        enum { MB_ACT = 16384u, MB_TAIL = 66150u, MB_TOT = MB_ACT + MB_TAIL };
        static int32_t mb_dry_l[MB_TOT], mb_dry_r[MB_TOT], mb_out_l[MB_TOT], mb_out_r[MB_TOT];
        int32_t blk[2 * CTL];
        fx_metrics_t m;
        int nan_f = 0;
        reset_all_fx(1);
        memset(&pf, 0, sizeof pf);
        memset(&ts_rt, 0, sizeof ts_rt);
        song.g[G_DRLVL] = 5; /* MAX */
        song.g[G_DRREV] = 127; /* DUCK 100% */
        ul_ext.duck_src = 0; /* track/manual trigger (no empty-pattern sequencer gating) */
        trk_init_sound(&trk[0], 0u, 0u);
        trk[0].p[P_LEVEL] = 127;
        trk_note_on(&trk[0], 48u, 127u);
        trk_note_on(&trk[0], 55u, 127u);
        trk_note_on(&trk[0], 60u, 127u);
        for (i = 0u; i < MB_TOT; i += CTL) {
            uint32_t k;
            if ((i % (FS / 2u)) < CTL)
                ul_duck_trig = 1;
            if (i == MB_ACT) {
                trk_note_off(&trk[0], 48u);
                trk_note_off(&trk[0], 55u);
                trk_note_off(&trk[0], 60u);
            }
            mix_block(blk, CTL);
            for (k = 0u; k < CTL; k++) {
                mb_dry_l[i + k] = mb_dry_r[i + k] = 0;
                mb_out_l[i + k] = blk[2u * k];
                mb_out_r[i + k] = blk[2u * k + 1u];
                if (ul_f32_out_valid && (!ul_f32_isfinite(ul_f32_out_l[k]) || !ul_f32_isfinite(ul_f32_out_r[k])))
                    nan_f = 1;
            }
        }
        analyze_stereo(mb_dry_l, mb_dry_r, mb_out_l, mb_out_r, MB_ACT, MB_TOT, &m);
        snprintf(msg, sizeof msg, "mix_block MAX+DUCK: bounded (pk=%d/%d <= 32767), active=%.4f, late=%.5f",
                 m.peak_l, m.peak_r, m.active_rms, m.late_rms);
        ck("MASTER", msg, !nan_f && m.peak_l <= 32767 && m.peak_r <= 32767 && m.active_rms > 0.05 && m.late_rms < 0.05, "mix_block master fail");
    }
}

int main(void)
{
    printf("=== Batch 2 Track 2A: Exhaustive FX Test Suite & DSP Audit ===\n");
    printf("  N_ITYPE=%u (50 insert effects), N_RTYPE=%u (17 reverbs), N_MCOMP=%u\n",
           (unsigned)NELEM(N_ITYPE), (unsigned)NELEM(N_RTYPE), (unsigned)NELEM(N_MCOMP));

    test_all_50_inserts();
    test_all_17_reverbs();
    test_afterburner();
    test_dly2_re201_bbd();
    test_digi_frm();
    test_master_comp_limiter();

    printf("\n=== SUMMARY: %d passed, %d failed ===\n", g_pass, g_fail);
    return g_fail ? 1 : 0;
}
