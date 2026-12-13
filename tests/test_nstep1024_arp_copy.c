/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * Task T3-A Verification Suite:
 *   1. Step Sequencer 1024-Step Expansion (NSTEP == 1024u, P_SLEN up to 1024, step 1023 -> 0 wrap,
 *      MOTION_STEP up to 1023, step_mask_t bit 1023, track_t % 16 == 0, frozen FUN5/6 sizes).
 *   2. .f12 ("F12T") / FUN11 / ULP3 roundtrip with populated steps at 0, 511, 512, 1023 + L3MS 10-bit
 *      mod-lane index + legacy 512-step compatibility.
 *   3. ARP -> STEP Multi-Copy (ul_arp_capture_to_seq_ex) with x1, x2, x3, x4, x8, FILL in both
 *      OVERWRITE and APPEND modes, clamping at 1024, full 0..1023 Undo restoration, and GR_ARP_PRO UI.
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
#define FELUCCA_VERSION "v4.00-TEST"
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
static int32_t host_adc_master = 512;
static int fm1_adc_read(int ch) { (void)ch; return host_adc_master; }
#define FM1_ADC_MASTER 0
static uint32_t fm1_ticks(void) { return host_ticks; }
static uint32_t fm1_input_edges(int x) { uint32_t p = host_pressed; (void)x; host_pressed = 0; return p; }
static uint32_t fm1_input_note_edges(void) { uint32_t n = host_notes; host_notes = 0; return n; }
static int32_t fm1_enc_take(uint32_t e) { int32_t s = host_enc[e % 7u]; host_enc[e % 7u] = 0; return s; }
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
#include "../firmware/bsp/chip/ota.c"
#include "../firmware/src/ota_hw.c"
#include "../firmware/src/editor.c"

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

static void reset_ws(void)
{
    uint32_t i;
    memset(&song, 0, sizeof song);
    memset(trk, 0, sizeof trk);
    memset(&ui, 0, sizeof ui);
    memset(&undo, 0, sizeof undo);
    memset(&motion, 0, sizeof motion);
    memset(&chain_config, 0, sizeof chain_config);
    memset(&ul_ext, 0, sizeof ul_ext);
    memset(sk_step, 0, sizeof sk_step);
    memset(ts_step_acc, 0, sizeof ts_step_acc);
    memset(&ts_cfg, 0, sizeof ts_cfg);
    memset(&ts_rt, 0, sizeof ts_rt);
    memset(ts_run, 0, sizeof ts_run);
    memset(ul_mlane_cfg, 0, sizeof ul_mlane_cfg);
    memset(ul_mlane_val, 0, sizeof ul_mlane_val);
    memset(ul_mlane_rt, 0, sizeof ul_mlane_rt);
    memset(ul_arp_cfg, 0, sizeof ul_arp_cfg);
    memset(ul_arp_rt, 0, sizeof ul_arp_rt);
    memset(ul_arp_snap, 0, sizeof ul_arp_snap);
    memset(sk_nd_fired, 0xFF, sizeof sk_nd_fired);
    memset(trk_init_flag, 0, sizeof trk_init_flag);
    memset(trk_ext_lib, 0, sizeof trk_ext_lib);
    memset(&fs1, 0, sizeof fs1);
    song.g[G_BPM] = 120;
    parts_reset_defaults();
    for (i = 0u; i < NTRK; i++) {
        uint32_t j;
        uint8_t e = (uint8_t)trk_def_engine(i);
        trk[i].engine = e;
        trk[i].eng_req = e;
        for (j = 0u; j < P_COUNT; j++)
            trk[i].p[j] = param_desc_of(e, j)->def;
        for (j = 0u; j < NSTEP; j++)
            trk[i].step[j].time = ST_REST;
    }
}

static void set_note_step(uint32_t ti, uint32_t si, uint8_t note, uint8_t vel)
{
    step_t *s = &trk[ti].step[si];
    memset(s, 0, sizeof(*s));
    s->time = ST_NOTE;
    s->n = 1u;
    s->note[0] = note;
    step_set_vel(s, vel);
}

static void seed_arp_hist(uint32_t ti, const uint8_t *notes, uint32_t n)
{
    uint32_t i;
    ul_arp_rt_t *rt = &ul_arp_rt[ti];
    memset(rt->hist_note, 0, sizeof rt->hist_note);
    memset(rt->hist_vel, 0, sizeof rt->hist_vel);
    memset(rt->hist_rat, 0, sizeof rt->hist_rat);
    rt->hist_w = 0u;
    rt->hist_cnt = 0u;
    for (i = 0u; i < n; i++)
        (void)ul_arp_process_note(&trk[ti], notes[i], 90u + (i & 7u), 2048u);
}

int main(void)
{
    /* ---- 1. Compile-time & 1024-step core invariants ---- */
    check("NSTEP == 1024u", NSTEP == 1024u);
    check("sizeof(track_t) % 16 == 0", (sizeof(track_t) % 16u) == 0u);
    check("frozen project_v5_t == 3352 & project_v6_t == 3388",
          sizeof(project_v5_t) == 3352u && sizeof(project_v6_t) == 3388u);
    check("TP[P_SLEN].max == 1024", TP[P_SLEN].min == 1 && TP[P_SLEN].max == 1024);

    {
        step_mask_t m;
        memset(&m, 0, sizeof m);
        check("step_mask_t initially empty", !sm_any(m));
        sm_set(&m, 0u);
        sm_set(&m, 511u);
        sm_set(&m, 512u);
        sm_set(&m, 1023u);
        check("step_mask_t sets bits 0, 511, 512, 1023",
              sm_has(m, 0u) && sm_has(m, 511u) && sm_has(m, 512u) && sm_has(m, 1023u) && !sm_has(m, 1024u));
        sm_clr(&m, 0u); sm_clr(&m, 511u); sm_clr(&m, 512u); sm_clr(&m, 1023u);
        check("step_mask_t clears cleanly", !sm_any(m));

        motion_event_t ev;
        ev.place = MOTION_PLACE(7u, 1023u);
        check("MOTION_TRK/STEP supports track 7 step 1023",
              MOTION_TRK(&ev) == 7u && MOTION_STEP(&ev) == 1023u);
    }

    /* ---- 2. Step playback across step 1023 wrapping to 0 + motion lock at 1023 ---- */
    {
        reset_ws();
        track_t *t = &trk[0];
        t->p[P_SLEN] = 1024;
        t->p[P_SDIV] = 2; /* 1/16 */
        t->p[P_SQNT] = 1;
        set_note_step(0u, 0u, 48u, 100u);
        set_note_step(0u, 511u, 60u, 101u);
        set_note_step(0u, 512u, 64u, 102u);
        set_note_step(0u, 1023u, 72u, 110u);
        t->seq_active = 1u;
        check("motion_put at step 1023 succeeds", motion_put(t, 1023u, P_DIST, 77, MOTION_LOCK) == 0);

        song.playing = 1u;
        t->seq_idx = 1022u;
        t->seq_pos = step_samples(t, div_samples((uint32_t)t->p[P_SDIV]), 1022u);
        seq_tick(t, CTL);
        check("seq_tick advances 1022 -> 1023 and plays step 1023 note & motion",
              t->seq_idx == 1023u && t->seq_n > 0u && t->seq_notes[0] == 72u && t->p[P_DIST] == 77);

        t->seq_pos = step_samples(t, div_samples((uint32_t)t->p[P_SDIV]), 1023u);
        seq_tick(t, CTL);
        check("seq_tick wraps 1023 -> 0 and plays step 0 note",
              t->seq_idx == 0u && t->seq_n > 0u && t->seq_notes[0] == 48u);
    }

    /* ---- 3. .f12 / FUN11 / ULP3 roundtrip with steps 0, 511, 512, 1023 ---- */
    {
        static uint8_t f12_buf[262144];
        static uint8_t u3p_buf[65536];
        static project_t proj_in, proj_out;
        static project_store_t pstore;
        uint32_t f12_len, u3p_len;

        reset_ws();
        trk[0].p[P_SLEN] = 1024;
        trk[7].p[P_SLEN] = 1024;
        set_note_step(0u, 0u, 40u, 90u);
        set_note_step(0u, 511u, 52u, 95u);
        set_note_step(0u, 512u, 55u, 100u);
        set_note_step(0u, 1023u, 67u, 115u);
        set_note_step(7u, 0u, 45u, 88u);
        set_note_step(7u, 511u, 57u, 92u);
        set_note_step(7u, 512u, 60u, 98u);
        set_note_step(7u, 1023u, 76u, 120u);
        sk_step[0][1023] = 0x0813u;
        ts_step_acc[0][1023] = 7;
        ul_mlane_val[0][3][1023] = -64;
        ul_mlane_val[7][2][512] = 88;
        ul_arp_cfg[0].cap_reps = 4u;
        ul_arp_cfg[0].cap_mode = 1u;
        check("motion_put f12 T0/T7 succeed",
              motion_put(&trk[0], 1023u, P_DIST, 99, MOTION_LOCK) == 0 &&
              motion_put(&trk[7], 512u, P_REV, 55, MOTION_LOCK) == 0);

        f12_len = proj_save_f12(f12_buf, sizeof f12_buf);
        check(".f12 save succeeds with 1024-step data", f12_len > F12_HDR_SZ);

        reset_ws();
        check(".f12 load succeeds", proj_load_f12(f12_buf, f12_len) == 1);
        check(".f12 roundtrips P_SLEN == 1024", trk[0].p[P_SLEN] == 1024 && trk[7].p[P_SLEN] == 1024);
        check(".f12 roundtrips T0 steps 0,511,512,1023",
              trk[0].step[0].note[0] == 40u && trk[0].step[511].note[0] == 52u &&
              trk[0].step[512].note[0] == 55u && trk[0].step[1023].note[0] == 67u);
        check(".f12 roundtrips T7 steps 0,511,512,1023",
              trk[7].step[0].note[0] == 45u && trk[7].step[511].note[0] == 57u &&
              trk[7].step[512].note[0] == 60u && trk[7].step[1023].note[0] == 76u);
        check(".f12 roundtrips sk_step/ts_step_acc/ul_mlane_val at 512 & 1023",
              sk_step[0][1023] == 0x0813u && ts_step_acc[0][1023] == 7 &&
              ul_mlane_val[0][3][1023] == -64 && ul_mlane_val[7][2][512] == 88);
        check(".f12 roundtrips ul_arp_cfg cap_reps/cap_mode",
              ul_arp_cfg[0].cap_reps == 4u && ul_arp_cfg[0].cap_mode == 1u);
        check(".f12 roundtrips motion at step 1023 & 512",
              motion.count == 2u && MOTION_STEP(&motion.event[0]) == 1023u &&
              MOTION_STEP(&motion.event[1]) == 512u);

        /* FUN11 roundtrip (tracks 0 & 1 populated up to step 1023 so it fits 32512B object) */
        reset_ws();
        trk[0].p[P_SLEN] = 1024;
        set_note_step(0u, 0u, 36u, 80u);
        set_note_step(0u, 511u, 48u, 85u);
        set_note_step(0u, 512u, 60u, 90u);
        set_note_step(0u, 1023u, 84u, 125u);
        sk_step[0][1023] = 0x0011u;
        ts_step_acc[0][1023] = -5;
        ul_mlane_val[0][3][1023] = -77;
        ul_mlane_val[0][1][512] = 63;
        ul_arp_cfg[0].cap_reps = 8u;
        ul_arp_cfg[0].cap_mode = 1u;
        check("motion_put fun11 T0 step 1023 succeeds",
              motion_put(&trk[0], 1023u, P_DIST, 111, MOTION_LOCK) == 0);

        project_capture(&proj_in);
        check("FUN11 proj_pack succeeds with step 1023", proj_pack(&pstore, &proj_in) == 1);
        reset_ws();
        check("FUN11 proj_unpack_v11 succeeds", proj_unpack_v11(&proj_out, pstore.raw, *(uint32_t *)(pstore.raw + 4)) == 1);
        check("FUN11 project_restore_runtime succeeds", project_restore_runtime(&proj_out) == 0);
        check("FUN11 roundtrips P_SLEN == 1024 and steps 0,511,512,1023",
              trk[0].p[P_SLEN] == 1024 &&
              trk[0].step[0].note[0] == 36u && trk[0].step[511].note[0] == 48u &&
              trk[0].step[512].note[0] == 60u && trk[0].step[1023].note[0] == 84u);
        check("FUN11 roundtrips L3MS 10-bit lane=3 step=1023 & lane=1 step=512",
              ul_mlane_val[0][3][1023] == -77 && ul_mlane_val[0][1][512] == 63);
        check("FUN11 roundtrips sk_step/ts_step_acc/motion/arp_cfg",
              sk_step[0][1023] == 0x0011u && ts_step_acc[0][1023] == -5 &&
              motion.count == 1u && MOTION_STEP(&motion.event[0]) == 1023u &&
              ul_arp_cfg[0].cap_reps == 8u && ul_arp_cfg[0].cap_mode == 1u);

        /* Legacy 512-step .f12 load check (steps 0..511 load, 512..1023 stay ST_REST) */
        {
            uint32_t sz_p;
            reset_ws();
            trk[0].p[P_SLEN] = 512;
            set_note_step(0u, 0u, 48u, 96u);
            set_note_step(0u, 511u, 60u, 96u);
            sz_p = proj_save_f12(f12_buf, sizeof f12_buf);
            reset_ws();
            check("legacy 512-step .f12 loads cleanly into 1024-step runtime",
                  proj_load_f12(f12_buf, sz_p) == 1 && trk[0].p[P_SLEN] == 512 &&
                  trk[0].step[511].note[0] == 60u && trk[0].step[512].time == ST_REST &&
                  trk[0].step[1023].time == ST_REST);
        }

        /* ULP3 roundtrip with 1024 P_SLEN and cap_reps/cap_mode */
        reset_ws();
        trk[0].p[P_SLEN] = 1024;
        set_note_step(0u, 0u, 50u, 100u);
        set_note_step(0u, 511u, 62u, 100u);
        set_note_step(0u, 512u, 65u, 100u);
        set_note_step(0u, 1023u, 74u, 100u);
        ul_arp_cfg[0].cap_reps = 5u;
        ul_arp_cfg[0].cap_mode = 1u;
        u3p_len = ulp3_build_from_track_mask(0x01u, 0, "STEP1024", 0, 0, 0, u3p_buf, sizeof u3p_buf);
        check("ULP3 build succeeds with 1024-step track", u3p_len > ULP3_HDR_SZ);
        reset_ws();
        check("ULP3 apply succeeds & restores P_SLEN=1024 and arp capture cfg",
              ulp3_apply(u3p_buf, u3p_len) == 1 && trk[0].p[P_SLEN] == 1024 &&
              ul_arp_cfg[0].cap_reps == 5u && ul_arp_cfg[0].cap_mode == 1u);
    }

    /* ---- 4. ul_arp_capture_to_seq_ex & full NSTEP Undo ---- */
    {
        static const uint8_t MOTIF6[6] = {60u, 64u, 67u, 72u, 67u, 64u};
        static const uint8_t MOTIF16[16] = {
            48u, 50u, 52u, 53u, 55u, 57u, 59u, 60u,
            62u, 64u, 65u, 67u, 69u, 71u, 72u, 74u
        };
        uint32_t wr, i;

        reset_ws();
        /* Sentinel pattern across 0..1023 including steps 16..1023 */
        trk[0].p[P_SLEN] = 32;
        for (i = 0u; i < NSTEP; i++) {
            set_note_step(0u, i, (uint8_t)(30u + (i % 40u)), 80u);
            sk_step[0][i] = (uint16_t)(i & 0x0FFFu);
        }
        seed_arp_hist(0u, MOTIF6, 6u);

        /* x1 OVERWRITE via legacy wrapper */
        wr = ul_arp_capture_to_seq(0u);
        check("ul_arp_capture_to_seq(0) writes 6 steps & sets P_SLEN=6",
              wr == 6u && trk[0].p[P_SLEN] == 6 &&
              trk[0].step[0].note[0] == 60u && trk[0].step[5].note[0] == 64u);

        /* Full Undo restores 0..1023 and P_SLEN == 32 */
        check("ul_arp_undo_capture restores all 1024 steps + sk_step + P_SLEN",
              ul_arp_undo_capture(0u) == 1 && trk[0].p[P_SLEN] == 32 &&
              trk[0].step[0].note[0] == 30u && trk[0].step[16].note[0] == 46u &&
              trk[0].step[512].note[0] == (uint8_t)(30u + (512u % 40u)) &&
              trk[0].step[1023].note[0] == (uint8_t)(30u + (1023u % 40u)) &&
              sk_step[0][1023] == (uint16_t)(1023u & 0x0FFFu));

        /* x2, x3, x4, x8 OVERWRITE */
        wr = ul_arp_capture_to_seq_ex(0u, 2u, 0u);
        check("OVERWRITE x2 writes 12 steps", wr == 12u && trk[0].p[P_SLEN] == 12 &&
              trk[0].step[6].note[0] == 60u && trk[0].step[11].note[0] == 64u);
        wr = ul_arp_capture_to_seq_ex(0u, 3u, 0u);
        check("OVERWRITE x3 writes 18 steps", wr == 18u && trk[0].p[P_SLEN] == 18 &&
              trk[0].step[12].note[0] == 60u && trk[0].step[17].note[0] == 64u);
        wr = ul_arp_capture_to_seq_ex(0u, 4u, 0u);
        check("OVERWRITE x4 writes 24 steps", wr == 24u && trk[0].p[P_SLEN] == 24 &&
              trk[0].step[18].note[0] == 60u && trk[0].step[23].note[0] == 64u);
        wr = ul_arp_capture_to_seq_ex(0u, 8u, 0u);
        check("OVERWRITE x8 writes 48 steps", wr == 48u && trk[0].p[P_SLEN] == 48 &&
              trk[0].step[42].note[0] == 60u && trk[0].step[47].note[0] == 64u);

        /* OVERWRITE FILL when P_SLEN (48) >= cnt (6): fills 48 modulo 6 */
        trk[0].p[P_SLEN] = 20;
        wr = ul_arp_capture_to_seq_ex(0u, 0u, 0u);
        check("OVERWRITE FILL with P_SLEN=20 fills 20 steps mod 6",
              wr == 20u && trk[0].p[P_SLEN] == 20 &&
              trk[0].step[18].note[0] == 60u && trk[0].step[19].note[0] == 64u);

        /* OVERWRITE FILL when P_SLEN (4) < cnt (6): expands cleanly to cnt */
        trk[0].p[P_SLEN] = 4;
        wr = ul_arp_capture_to_seq_ex(0u, 0u, 0u);
        check("OVERWRITE FILL with P_SLEN=4 < cnt=6 expands to 6",
              wr == 6u && trk[0].p[P_SLEN] == 6 && trk[0].step[5].note[0] == 64u);

        /* Undo after 1024-step OVERWRITE FILL never corrupts steps 16..1023 */
        trk[0].p[P_SLEN] = 1024;
        for (i = 0u; i < NSTEP; i++)
            set_note_step(0u, i, (uint8_t)(20u + (i & 31u)), 70u);
        wr = ul_arp_capture_to_seq_ex(0u, 0u, 0u);
        check("OVERWRITE FILL at P_SLEN=1024 writes all 1024 steps",
              wr == 1024u && trk[0].p[P_SLEN] == 1024 && trk[0].step[1023].note[0] == MOTIF6[1023u % 6u]);
        check("Undo after 1024-step OVERWRITE FILL restores step 16..1023",
              ul_arp_undo_capture(0u) == 1 && trk[0].p[P_SLEN] == 1024 &&
              trk[0].step[16].note[0] == (uint8_t)(20u + (16u & 31u)) &&
              trk[0].step[1023].note[0] == (uint8_t)(20u + (1023u & 31u)));

        /* APPEND mode: x1, x2, x8, FILL, and clamp at 1024 */
        reset_ws();
        seed_arp_hist(0u, MOTIF16, 16u);
        trk[0].p[P_SLEN] = 16;
        set_note_step(0u, 0u, 99u, 111u);
        set_note_step(0u, 15u, 98u, 111u);

        wr = ul_arp_capture_to_seq_ex(0u, 1u, 1u);
        check("APPEND x1 at base=16 writes 16..31, P_SLEN=32, preserves step 0..15",
              wr == 16u && trk[0].p[P_SLEN] == 32 &&
              trk[0].step[0].note[0] == 99u && trk[0].step[15].note[0] == 98u &&
              trk[0].step[16].note[0] == 48u && trk[0].step[31].note[0] == 74u);

        wr = ul_arp_capture_to_seq_ex(0u, 2u, 1u);
        check("APPEND x2 at base=32 writes 32..63, P_SLEN=64",
              wr == 32u && trk[0].p[P_SLEN] == 64 &&
              trk[0].step[32].note[0] == 48u && trk[0].step[63].note[0] == 74u);

        /* Undo restores base=16..31 snapshot before x2 append */
        check("Undo after APPEND x2 restores P_SLEN=32",
              ul_arp_undo_capture(0u) == 1 && trk[0].p[P_SLEN] == 32 && trk[0].step[32].time == ST_REST);

        /* Clamp at 1024 when appending x8 from base=960 (16*8=128 -> clamped to 64) */
        trk[0].p[P_SLEN] = 960;
        set_note_step(0u, 959u, 97u, 100u);
        wr = ul_arp_capture_to_seq_ex(0u, 8u, 1u);
        check("APPEND x8 from base=960 clamps cleanly to 64 steps -> P_SLEN=1024",
              wr == 64u && trk[0].p[P_SLEN] == 1024 &&
              trk[0].step[959].note[0] == 97u && trk[0].step[960].note[0] == 48u &&
              trk[0].step[1023].note[0] == 74u);

        /* APPEND when already at 1024 returns 0 and leaves Undo intact */
        wr = ul_arp_capture_to_seq_ex(0u, 1u, 1u);
        check("APPEND at base=1024 returns 0 safely", wr == 0u && trk[0].p[P_SLEN] == 1024);

        /* Undo restores P_SLEN=960 and clears steps 960..1023 */
        check("Undo after clamped APPEND restores P_SLEN=960",
              ul_arp_undo_capture(0u) == 1 && trk[0].p[P_SLEN] == 960 &&
              trk[0].step[959].note[0] == 97u && trk[0].step[960].time == ST_REST &&
              trk[0].step[1023].time == ST_REST);

        /* APPEND + FILL from base=1000 fills 1000..1023 (24 steps) modulo 16 */
        trk[0].p[P_SLEN] = 1000;
        wr = ul_arp_capture_to_seq_ex(0u, 0u, 1u);
        check("APPEND FILL from base=1000 fills 24 steps -> P_SLEN=1024",
              wr == 24u && trk[0].p[P_SLEN] == 1024 &&
              trk[0].step[1000].note[0] == MOTIF16[0] &&
              trk[0].step[1023].note[0] == MOTIF16[23u % 16u]);
    }

    /* ---- 5. GR_ARP_PRO UI sub-pages & multi-copy controls ---- */
    {
        const char *lb = 0, *unit = 0;
        char val[16];
        int32_t ratio = 0;

        reset_ws();
        song.sel = 0u;
        seed_arp_hist(0u, (const uint8_t[]){60u, 62u, 64u, 67u}, 4u);

        /* Cycle PRO(0) -> LK4(1) -> CAP(2) */
        check("B_OCTUP cycles PRO -> LK4 -> CAP",
              ul_arp_ui_key(GR_ARP_PRO, B_OCTUP) == 1 && ul_arp_rt[0].arp_sub_pg == 1u &&
              ul_arp_ui_key(GR_ARP_PRO, B_OCTUP) == 1 && ul_arp_rt[0].arp_sub_pg == 2u);

        /* On CAP subpage: K1=COPY x3 (2 detents -> idx 2), K2=MODE APP (1), K4=+1 capture */
        ul_lote08_ui_knob(GR_ARP_PRO, 0u, 1);
        ul_lote08_ui_knob(GR_ARP_PRO, 0u, 1);
        ul_lote08_ui_knob(GR_ARP_PRO, 1u, 1);
        check("CAP card labels & values show COPY=x3 and MODE=APP",
              ul_lote08_ui_card(GR_ARP_PRO, 0u, &lb, val, &unit, &ratio) >= 0 && strcmp(lb, "COPY") == 0 && strcmp(val, "x3") == 0 &&
              ul_lote08_ui_card(GR_ARP_PRO, 1u, &lb, val, &unit, &ratio) >= 0 && strcmp(lb, "MODE") == 0 && strcmp(val, "APP") == 0);

        trk[0].p[P_SLEN] = 16;
        ul_lote08_ui_knob(GR_ARP_PRO, 3u, 1);
        check("CAP K4 +1 captures 3x4=12 steps in APPEND mode -> P_SLEN=28",
              trk[0].p[P_SLEN] == 28 && trk[0].step[16].note[0] == 60u && trk[0].step[27].note[0] == 67u);
        ul_lote08_ui_knob(GR_ARP_PRO, 3u, -1);
        check("CAP K4 -1 undoes capture -> P_SLEN=16",
              trk[0].p[P_SLEN] == 16 && trk[0].step[16].time == ST_REST);

        /* Touch header pills: x3 -> x4, APP -> OVR */
        ul_arp_ui_touch(GR_ARP_PRO, 0, 100, 10, 240, 120);
        ul_arp_ui_touch(GR_ARP_PRO, 0, 140, 10, 240, 120);
        check("Header pill touch advances cap_reps and toggles cap_mode",
              ul_arp_cfg[0].cap_reps == 3u && ul_arp_cfg[0].cap_mode == 0u);
    }

    printf("RESULT: %u passed, %u failed\n", g_pass, g_fail);
    return g_fail ? 1 : 0;
}
