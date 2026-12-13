/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * T5-A Verification Gate: Core C NTRK = 8 (Disableable Per-Track, 0% Idle DSP Cost)
 *   1. NTRK == 8u, NPART == 8u, sizeof(track_t) % 16 == 0, boot parts_off_mask() == 0xF0u
 *      (T1..T4 ON, T5..T8 OFF), zero residual audio & zero active voices on disabled tracks.
 *   2. Enabling T5..T8 via op 87 ns=4 sub=1, playing polyphonic engines across all 8 tracks
 *      simultaneously (0 NaN, 0 clip), and enforcing MIN 1 PART ON.
 *   3. .f12 ("F12T") and ULP3 round-trip across all 8 tracks, plus legacy 4-track import
 *      preserving T5..T8 OFF (0xF0u).
 *   4. ED_CRV op 112 sub 3 (0..7), op 85 sub 2/4 (25-byte telemetry), op 123 (SCENE MATRIX 0..7),
 *      op 125 (SMF .mid 8-track import preserving bytes 0..22 + role codes 6..9, MUTE=5),
 *      SGEN_HARM (h_all across 8 tracks), and NOTE LOCK v2 (route_trk 0..7).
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
#define FELUCCA_ID "FM-1_NTRK8"
#define FL_IN(o, n, lo, hi) ((o) >= (lo) && (o) <= (hi) && (n) <= (hi) - (o))
#ifndef FELUCCA_VERSION
#define FELUCCA_VERSION "v3.00-NTRK8"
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
static void fm1_wdt_feed(void) { fm1_ms++; }
static void fm1_irq_off(void) {}
static void fm1_irq_on(void) {}

static uint16_t host_screen[480 * 360];
static void lcd_fill(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint16_t c)
{ (void)x; (void)y; (void)w; (void)h; (void)c; }
static void lcd_sync(void) {}
static void lcd_power(uint32_t s) { (void)s; }
static void lcd_wake_now(void) {}
static void lcd_blit(uint32_t x, uint32_t y, uint32_t w, uint32_t h, const uint16_t *p)
{ (void)x; (void)y; (void)w; (void)h; (void)p; }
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
#ifndef ST_PAYLOAD_MAX
#define ST_PAYLOAD_MAX 32512u
#endif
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

static uint8_t host_wire[4096];
static uint32_t host_wire_n = 0u;
static void host_drain(void)
{
    while (so_r != so_w) {
        uint32_t p = sx_out_q[so_r++ % SXQ], cin = p & 15u, i;
        uint32_t n = cin == 4u || cin == 7u ? 3u : cin == 6u ? 2u : 1u;
        for (i = 0u; i < n && host_wire_n < sizeof host_wire; i++)
            host_wire[host_wire_n++] = (uint8_t)(p >> (8u * (i + 1u)));
    }
}

static uint32_t send_crv_op(uint8_t op, const uint8_t *args, uint32_t nargs)
{
    uint32_t i;
    host_wire_n = 0u;
    ota_frame_done();
    sysex_byte(0xF0u);
    sysex_byte(ED_HDR0);
    sysex_byte(ED_HDR1);
    sysex_byte(ED_HDR2);
    sysex_byte(ED_CRV);
    sysex_byte(op);
    for (i = 0u; i < nargs; i++)
        sysex_byte(args[i]);
    sysex_byte(0xF7u);
    ed_service();
    host_drain();
    return host_wire_n;
}

static void reset_workstation(void)
{
    uint32_t i;
    memset(&song, 0, sizeof song);
    memset(trk, 0, sizeof trk);
    memset(&chain, 0, sizeof chain);
    chain_defaults(&chain_config);
    memset(&motion, 0, sizeof motion);
    memset(&ed_w, 0, sizeof ed_w);
    memset(&ui, 0, sizeof ui);
    memset(&lys, 0, sizeof lys);
    memset(&favorites, 0, sizeof favorites);
    memset(&settings, 0, sizeof settings);
    settings_init();
    parts_reset_defaults();
    proj_f12_reset_ext_defaults();
    for (i = 0u; i < NTRK; i++) {
        uint8_t fv[FP_SIZE + 1u];
        fm6_unpack(FM6_INIT, fv);
        fm6_set_patch(i, fv);
        fm6_adopt(i);
        trk_init_flag[i] = 0u;
        trk_ext_lib[i] = 0u;
        memset(ul_mac_v[i], 0, sizeof ul_mac_v[i]);
    }
    memset(proj_name, 0, sizeof proj_name);
    for (i = 0u; i < G_COUNT; i++)
        song.g[i] = GP[i].def;
    song.master_q12 = MASTER_FULL;
    ul_master_f32_reset_state();
    for (i = 0u; i < NTRK; i++) {
        track_defaults(&trk[i]);
        trk_init_sound(&trk[i], trk_def_engine(i), 0u);
    }
    song.sel = 0u;
    parts_normalize();
    ui.home = 1u;
    panel_init();
    fm1_ms = 1000u;
    sx_ready = sx_collect = sx_busy = 0u;
    so_r = so_w = mi_r = mi_w = 0u;
    usb.config = 1u;
    ul_lay.host_w = 480u;
    ul_lay.host_h = 360u;
    ul_lay_sync();
}

static uint32_t count_track_voices(uint32_t ti)
{
    uint32_t i, c = 0u;
    for (i = 0u; i < NVOICE; i++) {
        if (trk[ti].v[i].active)
            c++;
    }
    return c;
}

static void clear_all_audio_state(void)
{
    uint32_t ti, i;
    int32_t dummy[2 * CTL];
    for (ti = 0u; ti < NTRK; ti++) {
        for (i = 0u; i < NVOICE; i++) {
            trk[ti].v[i].active = 0u;
            trk[ti].v[i].gate = 0u;
        }
    }
    for (i = 0u; i < 16u; i++)
        mix_block(dummy, CTL);
}

int main(void)
{
    /* 1. Core constants, track_t alignment, boot off_mask == 0xF0u, 0% idle DSP cost */
    reset_workstation();
    check("NTRK == 8u", NTRK == 8u);
    check("NPART == 8u", NPART == 8u);
    check("sizeof(track_t) % 16 == 0", (sizeof(track_t) % 16u) == 0u);
    check("boot parts_off_mask == 0xF0u (T1..T4 ON, T5..T8 OFF)", parts_off_mask() == 0xF0u);
    check("boot parts_on_mask == 0x0Fu", parts_on_mask() == 0x0Fu);
    check("boot T5..T8 engines valid",
          trk[4].engine == ENGI_SURGE && trk[5].engine == ENGI_FRODHES &&
          trk[6].engine == ENGI_BSMONO && trk[7].engine == ENGI_TEXTURA);

    /* Trigger notes on T5..T8 while they remain OFF -> 0 voice allocations & 0.0f output */
    clear_all_audio_state();
    {
        int32_t out_i[2 * CTL];
        float max_abs = 0.0f;
        uint32_t ti, s, active_58 = 0u;
        for (ti = 4u; ti < NTRK; ti++) {
            trk[ti].p[P_LEVEL] = 100;
            trk_note_on(&trk[ti], 60u + ti, 120u);
            active_58 += count_track_voices(ti);
        }
        check("disabled T5..T8 yield 0 active voices when part_off", active_58 == 0u);

        for (s = 0u; s < 4u; s++) {
            mix_block(out_i, CTL);
            for (uint32_t k = 0u; k < CTL; k++) {
                float al = fabsf(ul_f32_out_l[k]), ar = fabsf(ul_f32_out_r[k]);
                if (!isfinite(ul_f32_out_l[k]) || !isfinite(ul_f32_out_r[k])) al = 999.0f;
                if (al > max_abs) max_abs = al;
                if (ar > max_abs) max_abs = ar;
            }
        }
        check("disabled T5..T8 yield 0.0f residual audio", max_abs == 0.0f);
    }

    /* 2. Enable T5..T8 via ED_CRV op 87 ns=4 sub=1, verify polyphony across all 8 tracks & MIN 1 PART ON */
    {
        uint8_t a[8];
        uint32_t ti, wn;
        for (ti = 4u; ti < NTRK; ti++) {
            a[0] = 4u; a[1] = 1u; a[2] = (uint8_t)ti; a[3] = 0u; /* ON */
            wn = send_crv_op(87u, a, 4u);
            check("op 87 ns=4 sub=1 enable T5..T8",
                  wn == 15u && host_wire[5] == 87u && host_wire[6] == 4u && host_wire[8] == 0u);
        }
        check("all 8 tracks ON (off_mask == 0)", parts_off_mask() == 0u && parts_on_mask() == 0xFFu);

        /* Now play polyphonic notes across all 8 tracks simultaneously */
        clear_all_audio_state();
        for (ti = 0u; ti < NTRK; ti++) {
            trk[ti].p[P_LEVEL] = 80;
            trk_note_on(&trk[ti], 48u + ti * 3u, 110u);
            trk_note_on(&trk[ti], 55u + ti * 3u, 100u);
        }
        int32_t out_i[2 * CTL];
        float max_abs = 0.0f;
        double sum_sq = 0.0;
        int any_nan = 0, any_clip = 0;
        for (uint32_t blk = 0u; blk < 32u; blk++) {
            mix_block(out_i, CTL);
            for (uint32_t k = 0u; k < CTL; k++) {
                float vl = ul_f32_out_l[k], vr = ul_f32_out_r[k];
                if (!isfinite(vl) || !isfinite(vr)) { any_nan = 1; continue; }
                float al = fabsf(vl), ar = fabsf(vr);
                if (al >= 0.999f || ar >= 0.999f) any_clip = 1;
                if (al > max_abs) max_abs = al;
                if (ar > max_abs) max_abs = ar;
                sum_sq += (double)vl * (double)vl + (double)vr * (double)vr;
            }
        }
        double rms = sqrt(sum_sq / (32.0 * (double)CTL * 2.0));
        printf("  8-track polyphony: nan=%d clip=%d rms=%.4f max_abs=%.4f\n", any_nan, any_clip, rms, max_abs);
        check("8-track simultaneous polyphony finite & no clip & audible",
              !any_nan && !any_clip && rms > 0.01 && max_abs > 0.02f);

        /* Enforce MIN 1 PART ON across all 8 tracks */
        for (ti = 1u; ti < NTRK; ti++) {
            a[0] = 4u; a[1] = 1u; a[2] = (uint8_t)ti; a[3] = 1u; /* OFF */
            send_crv_op(87u, a, 4u);
        }
        a[0] = 4u; a[1] = 1u; a[2] = 0u; a[3] = 1u; /* Attempt last track OFF */
        wn = send_crv_op(87u, a, 4u);
        check("op 87 ns=4 MIN 1 PART ON blocks last track",
              wn == 15u && host_wire[8] == 1u && parts_on_mask() == 0x01u);

        /* Turn all 8 back ON for save tests */
        for (ti = 1u; ti < NTRK; ti++) {
            a[0] = 4u; a[1] = 1u; a[2] = (uint8_t)ti; a[3] = 0u;
            send_crv_op(87u, a, 4u);
        }
    }

    /* 3. .f12 and ULP3 8-track round-trip + legacy 4-track project default 0xF0u */
    {
        static uint8_t f12_buf[131072], u3p_buf[65536];
        static project_store_t f11_wire;
        static project_t p_rt;
        uint32_t f12_len = 0u, u3p_len = 0u;
        uint32_t ti;

        /* Mutate all 8 tracks and enable selective mask (T0,T2,T5,T7 ON -> off_mask = 0x5Au) */
        for (ti = 0u; ti < NTRK; ti++) {
            parts_set_off(ti, (ti == 0u || ti == 2u || ti == 5u || ti == 7u) ? 0 : 1);
            trk[ti].p[P_LEVEL] = (int16_t)(55 + (int16_t)ti * 5);
            trk[ti].step[ti].time = ST_NOTE;
            trk[ti].step[ti].n = 1u;
            trk[ti].step[ti].note[0] = (uint8_t)(48u + ti * 2u);
            trk[ti].step[ti].vel = 111u;
            song.mch[ti] = (int8_t)(ti + 1);
        }
        parts_set_off(0u, 0); parts_set_off(2u, 0); parts_set_off(5u, 0); parts_set_off(7u, 0);
        trk_init_sound(&trk[7], ENGI_VITALIS, 1u);
        trk[7].p[P_LEVEL] = 90;

        f12_len = proj_save_f12(f12_buf, sizeof f12_buf);
        check(".f12 8-track export non-zero", f12_len > F12_HDR_SZ);

        {
            ul_ulp3_opts_t opts;
            memset(&opts, 0, sizeof opts);
            opts.routing_mode = PT_LAYER;
            opts.include_steps = 1u;
            for (ti = 0u; ti < NTRK; ti++) {
                opts.key_lo[ti] = 24u;
                opts.key_hi[ti] = 108u;
                opts.vel_lo[ti] = 1u;
                opts.vel_hi[ti] = 127u;
            }
            u3p_len = ulp3_build_from_track_mask(0xFFu, &opts, "EIGHT_PART_UP3", "LEON", "ALL8", CAT2_POLY,
                                                 u3p_buf, sizeof u3p_buf);
            check("ULP3 8-track export non-zero (nparts==8)", u3p_len > ULP3_HDR_SZ && u3p_buf[6] == 8u);
        }

        /* Also test legacy .f11 binary pack/import preserves 8 tracks + off_mask */
        project_capture(&p_rt);
        check(".f11 8-track pack non-zero", proj_pack(&f11_wire, &p_rt) != 0);
        uint32_t f11_sz = proj_store_bytes(&f11_wire);
        check(".f11 size non-zero", f11_sz > 256u);

        reset_workstation();
        check(".f12 load succeeds on 8-track blob", proj_load_f12(f12_buf, f12_len) == 1);
        check(".f12 restores off_mask == 0x5Au", parts_off_mask() == 0x5Au);
        check(".f12 restores T7 engine VITALIS & step[7] & P_LEVEL & mch[7]",
              trk[7].eng_req == ENGI_VITALIS && trk[7].p[P_LEVEL] == 90 &&
              trk[7].step[7].note[0] == 62u && song.mch[7] == 8);

        reset_workstation();
        check(".f11 import + restore succeeds on 8-track blob",
              proj_import(&p_rt, &f11_wire, (int)f11_sz) && !project_restore_runtime(&p_rt));
        check(".f11 restores off_mask == 0x5Au & T7 VITALIS",
              parts_off_mask() == 0x5Au && trk[7].eng_req == ENGI_VITALIS && trk[7].step[7].note[0] == 62u);

        reset_workstation();
        check("ULP3 load succeeds on 8-track blob", ulp3_apply(u3p_buf, u3p_len) == 1);
        check("ULP3 restores T7 VITALIS & T5..T7 step[ti]",
              trk[7].eng_req == ENGI_VITALIS && trk[5].step[5].note[0] == 58u && trk[6].step[6].note[0] == 60u);

        /* Legacy 4-track restore keeps T5..T8 OFF (0xF0u | low4) */
        memset(&p_rt, 0, sizeof p_rt);
        project_capture(&p_rt);
        p_rt.parts_ext_valid = 0u;
        p_rt.parts_off = 0x02u;
        reset_workstation();
        project_restore_runtime(&p_rt);
        check("legacy 4-track restore keeps T5..T8 OFF (0xF0u | low4)",
              (parts_off_mask() & 0xF0u) == 0xF0u);
    }

    /* 4. ED_CRV op 112 sub 3, op 85 sub 2/4, op 123, op 125, SGEN_HARM, NOTE LOCK v2 */
    reset_workstation();
    {
        uint8_t a[12];
        uint32_t wn;

        /* op 112 sub 3: track_select 0..7 */
        a[0] = 3u; a[1] = 7u;
        wn = send_crv_op(112u, a, 2u);
        check("op 112 sub 3 selects T7", wn >= 9u && host_wire[5] == 112u && song.sel == 7u);
        a[0] = 3u; a[1] = 8u;
        wn = send_crv_op(112u, a, 2u);
        check("op 112 sub 3 rejects T8", song.sel == 7u);

        /* op 85 sub 2 (turn T7 ON) + sub 4 (25-byte telemetry) */
        a[0] = 2u; a[1] = 7u; a[2] = 0u; /* T7 ON */
        wn = send_crv_op(85u, a, 3u);
        check("op 85 sub 2 enables T7", wn == 25u && (parts_off_mask() & 0x80u) == 0u);
        /* Verify 25-byte telemetry wire contract:
         * [5]=85, [6]=4(act=0), [15]=off&0x0F, [16]=sel&7, [21]=NTRK, [22]=off&127, [23]=(off>>7)&1, [24]=0xF7 */
        check("op 85 sub 4 25-byte telemetry contract",
              wn == 25u && host_wire[5] == 85u && host_wire[15] == 0x00u &&
              host_wire[16] == 7u && host_wire[21] == 8u &&
              host_wire[22] == 0x70u && host_wire[23] == 0u && host_wire[24] == 0xF7u);

        /* op 85 sub 2 turns T7 back OFF -> off_mask = 0xF0u -> [22]=0x70, [23]=1 */
        a[0] = 2u; a[1] = 7u; a[2] = 1u;
        wn = send_crv_op(85u, a, 3u);
        check("op 85 sub 4 off_hi1=1 when T7 OFF",
              wn == 25u && host_wire[22] == 0x70u && host_wire[23] == 1u);

        /* op 123: SCENE MATRIX assign/launch/stop on T6..T7 */
        a[0] = 5u; a[1] = 7u; a[2] = 2u; a[3] = 9u; /* assign_pat(T7, col2, pat9) */
        wn = send_crv_op(123u, a, 4u);
        check("op 123 assign_pat T7 accepted", wn >= 11u && host_wire[5] == 123u && host_wire[9] == 9u && host_wire[10] == 0u);
        a[0] = 2u; a[1] = 7u; a[2] = 2u; /* launch_clip(T7, col2) */
        wn = send_crv_op(123u, a, 3u);
        check("op 123 launch_clip T7 accepted", wn >= 10u && host_wire[9] == 0u && ul_scene_mat.playing_col[7] == 2u);
        a[0] = 0u; /* get */
        wn = send_crv_op(123u, a, 1u);
        check("op 123 get expands for NTRK=8", wn == (5u + 4u + 2u * NTRK + NTRK * UL_SMAT4_SCENES + 1u));
        a[0] = 4u; a[1] = 7u; /* stop_trk(7) */
        wn = send_crv_op(123u, a, 2u);
        check("op 123 stop_trk T7 accepted", wn >= 9u && host_wire[8] == 0u);

        /* op 125: SMF (.mid) export + import across T0..T7 and GM channel roles 0..9 (MUTE=5) */
        for (uint32_t ti = 0u; ti < NTRK; ti++) {
            parts_set_off(ti, 0);
            trk[ti].step[0].time = ST_NOTE;
            trk[ti].step[0].n = 1u;
            trk[ti].step[0].note[0] = (uint8_t)(48u + ti);
            trk[ti].step[0].vel = 100u;
            trk[ti].step[1].time = ST_REST;
            song.mch[ti] = (int8_t)(ti + 1);
        }
        a[0] = 1u; a[1] = 0u; a[2] = 1u; a[3] = 0u; /* export pat, type 1 */
        wn = send_crv_op(125u, a, 4u);
        check("op 125 sub 1 SMF export succeeds", wn >= 12u && host_wire[7] == 1u);
        /* Copy exported SMF into rx_buf and import via op 125 sub 0 */
        if (ul_smf_tx_len > 0u && ul_smf_tx_len <= UL_SMF_SYX_CAP) {
            memcpy(ul_smf_rx_buf, ul_smf_tx_buf, ul_smf_tx_len);
            ul_smf_rx_len = ul_smf_tx_len;
            a[0] = 0u; a[1] = 0u; a[2] = 0u; a[3] = 0u; a[4] = 0u; a[5] = 0u; a[6] = 127u; a[7] = 0u;
            wn = send_crv_op(125u, a, 8u);
            /* Bytes 0..22 preserved + 8 appended bytes for T5..T8 (4 notes + 4 roles) + 0xF7 = 32 bytes */
            check("op 125 sub 0 8-track SMF import wire format",
                  wn == 32u && host_wire[5] == 125u && host_wire[6] == 0u && host_wire[7] == 0u &&
                  host_wire[8] == NTRK);
            check("op 125 sub 0 preserves T1..T4 bytes 15..22 and appends T5..T8 counts+roles 23..30",
                  host_wire[15] >= 1u && host_wire[18] >= 1u &&
                  host_wire[23] >= 1u && host_wire[26] >= 1u &&
                  host_wire[27] <= 4u && host_wire[30] <= 4u &&
                  host_wire[31] == 0xF7u);
        } else {
            check("ul_smf_tx_len valid", 0);
        }
        /* op 125 sub 3 act 2: set_ch role codes 6..9 (T5..T8) and MUTE=5, plus query */
        a[0] = 3u; a[1] = 2u; a[2] = 10u; a[3] = UL_GM_MODE_T5; a[4] = 0u; a[5] = 100u; a[6] = 64u;
        send_crv_op(125u, a, 7u);
        a[0] = 3u; a[1] = 2u; a[2] = 11u; a[3] = UL_GM_MODE_T6; a[4] = 0u; a[5] = 100u; a[6] = 64u;
        send_crv_op(125u, a, 7u);
        a[0] = 3u; a[1] = 2u; a[2] = 12u; a[3] = UL_GM_MODE_T7; a[4] = 0u; a[5] = 100u; a[6] = 64u;
        send_crv_op(125u, a, 7u);
        a[0] = 3u; a[1] = 2u; a[2] = 13u; a[3] = UL_GM_MODE_T8; a[4] = 0u; a[5] = 100u; a[6] = 64u;
        wn = send_crv_op(125u, a, 7u);
        check("op 125 sub 3 act 2 accepts UL_GM_MODE_T5..T8 (6..9)",
              wn >= 10u && host_wire[7] == 0u &&
              ul_gm_bus.ch_mode[10] == 6u && ul_gm_bus.ch_mode[11] == 7u &&
              ul_gm_bus.ch_mode[12] == 8u && ul_gm_bus.ch_mode[13] == 9u &&
              ul_gm_trk_for_mode(UL_GM_MODE_T5) == 4 && ul_gm_trk_for_mode(UL_GM_MODE_T8) == 7);
        check("ul_gm_trk_for_mode(MUTE=5) == -1", ul_gm_trk_for_mode(UL_GM_MODE_MUTE) == -1);

        /* SGEN_HARM: h_all across 8 tracks */
        reset_workstation();
        for (uint32_t ti = 0u; ti < NTRK; ti++) {
            parts_set_off(ti, 0);
            trk_init_sound(&trk[ti], 0u, 0u);
            memset(trk[ti].step, 0, sizeof trk[ti].step);
        }
        sgen.mode = SGEN_HARM;
        sgen.h_all = 1u;
        sgen.h_prog = 2u;
        sgen.h_dens = 100u;
        sgen_apply(&trk[0]);
        {
            uint32_t ok_all = 1u;
            for (uint32_t ti = 0u; ti < NTRK; ti++) {
                uint32_t cnt = 0u;
                for (uint32_t si = 0u; si < 16u; si++)
                    if (trk[ti].step[si].time == ST_NOTE && trk[ti].step[si].n > 0u) cnt++;
                if (cnt == 0u) ok_all = 0u;
            }
            check("SGEN_HARM h_all populates all 8 tracks", ok_all == 1u);
        }

        /* NOTE LOCK v2: route_trk 0..7 + sysex sub=3 on T7 */
        {
            uint8_t nl_args[6] = { 1u, 3u, 7u, 0u, 7u, 127u };
            wn = send_crv_op(87u, nl_args, 6u);
            check("NOTE LOCK v2 sub=3 set on T7 with route_trk=7",
                  wn >= 12u && host_wire[5] == 87u && host_wire[6] == 3u && host_wire[9] == 7u);
            const ul_nlock_var_t *vr = &ul_nlock_vars[7][0];
            check("NOTE LOCK v2 stored route_trk==7 on T7", vr->active == 1u && vr->route_trk == 7u);
        }
    }

    printf("test_ntrk8_scaling: pass=%u fail=%u\n", g_pass, g_fail);
    return g_fail ? 1 : 0;
}
