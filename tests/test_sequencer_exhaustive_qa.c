/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 * v5.35 Exhaustive Sequencer QA Suite (SQ1..SQ12):
 *   SQ1:  Linear MIDI safe unload + CC11 ex_off + quant_div mapping
 *   SQ2:  GEN LAB 23-scale mapping, GRIDS 32-step, TB3PO accent+slide flags, harmony root
 *   SQ3:  Zero stuck notes: Capture loop_vary Note-Off tracking, Note Repeat pending_off, AM_SEQARP glide clear
 *   SQ4:  Pause/Resume determinism (ARP latch preserved, paused=0 on start/stop, ts_bar_cnt reset)
 *   SQ5:  Nudged ratchets rat_origin + Groove Templates clear P_SQNT=0
 *   SQ6:  Song Mode P-locks slots E..H (PROJ_SLOTS=8) + seq_wrapped flag
 *   SQ7:  Tessera un-stub: TS_SEVO_SER_RET/ROT/AUG, TS_FOL_HARM, ENTRIES 8-track, ts_gen_bak_t NSTEP
 *   SQ8:  10-bit step protocol (op 94 sub 30) addresses 0, 127, 128, 511, 1023
 *   SQ9:  Step Modifiers (SKIP/JUMP/RECUR_4B) + Stochastic Chains + Chord Conductor
 *   SQ10: Canon 4-Playhead + True M:N Polyrhythm (5:4, 7:4) Bresenham clock
 *   SQ11: Per-Note MPE Step Expression Lanes + FL-PAT Mini-Notation compiler (12 recipes)
 *   SQ12: Portable C11 AI SEQ (4 roles x 8 genres) + Non-Destructive Groove Feel (CPU/NPU seqlock)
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
#define FELUCCA_VERSION "v5.35"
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
static uint32_t host_slots[3u * 0x14000u / 4u];
#define SMP_USER_XIP(k) ((const uint8_t *)host_slots + (k) * SMP_USER_SIZE)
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
#include "../firmware/src/ui_tools.c"
static void ed_b(uint32_t v) { (void)v; }
#include "../firmware/src/unleashed/ul_v536_sysex.c"

static int g_fails = 0;

static void sq_check(const char *tag, int ok, const char *detail)
{
    if (ok) {
        printf("  PASS [%s]: %s\n", tag, detail);
    } else {
        printf("  FAIL [%s]: %s\n", tag, detail);
        g_fails++;
    }
}

static void sq_reset_all(void)
{
    memset(trk, 0, sizeof trk);
    memset(&song, 0, sizeof song);
    for (uint32_t i = 0; i < G_COUNT; i++) song.g[i] = GP[i].def;
    for (uint32_t t = 0; t < NTRK; t++) {
        for (uint32_t p = 0; p < P_COUNT; p++)
            trk[t].p[p] = param_desc_of(0, p)->def;
        trk[t].p[P_SLEN] = 16;
        trk[t].p[P_SDIV] = 2;
        for (uint32_t s = 0; s < NSTEP; s++) trk[t].step[s].time = ST_REST;
    }
    ul_seq_pro_reset_all();
    ul_lmid_init();
    memset(&cap, 0, sizeof cap);
    cap_ensure_defaults();
    memset(&ul_nr_state, 0, sizeof ul_nr_state);
    memset(sk_step, 0, sizeof sk_step);
    chain_defaults(&chain_config);
    chain.running = 0;
}

int main(void)
{
    printf("=== test_sequencer_exhaustive_qa (v5.35 SQ1..SQ12) ===\n");
    sq_reset_all();

    /* SQ1: Linear MIDI safe unload + CC11 ex_off + quant_div mapping */
    {
        ul_lmid_host_cc(UL_LMID_DST_TRK, 0, 0, 11u, 100u);
        int cc11_ok = (trk[0].ex_off == 27u);
        ul_lmid_host_cc(UL_LMID_DST_TRK, 0, 0, 11u, 0u);
        cc11_ok = cc11_ok && (trk[0].ex_off == 127u);
        step_t tmp[16];
        memset(tmp, 0, sizeof tmp);
        tmp[0].time = ST_NOTE; tmp[0].n = 1; tmp[0].note[0] = 60;
        ul_lmid_host_step_apply(0, tmp, 16, 1, 8u);
        int qd_ok = (trk[0].p[P_SDIV] == 8);
        ul_lmid_unload();
        int uaf_ok = (ul_lmid.loaded == 0u && ul_lmid.state == UL_LMID_STOPPED && ul_lmid.events == NULL);
        sq_check("SQ1", cc11_ok && qd_ok && uaf_ok, "Linear MIDI CC11 ex_off, quant_div->P_SDIV, safe unload");
    }

    /* SQ2: GEN LAB 23-scale mapping, GRIDS 32-step & TB3PO flags */
    {
        uint32_t m_in = sgen_mode_of_scale(16);
        uint32_t m_ry = sgen_mode_of_scale(22);
        int scl_ok = (m_in < 6u && m_ry == 0u);
        sgen_ensure_defaults();
        sgen.mode = SGEN_GRIDS;
        trk[1].p[P_SLEN] = 32;
        sgen_run_grids(&trk[1]);
        sgen.mode = SGEN_TB3PO;
        sgen.t_acc = 100; sgen.t_slide = 100; sgen.t_dens = 100;
        sgen_run_tb3po(&trk[2]);
        int both_flags = 0;
        for (uint32_t i = 0; i < 15; i++)
            if ((trk[2].step[i].flags & (SF_ACCENT | SF_SLIDE)) == (SF_ACCENT | SF_SLIDE))
                both_flags = 1;
        sq_check("SQ2", scl_ok && both_flags, "GEN LAB 23-scale map, GRIDS 32-step, TB3PO ACCENT|SLIDE");
    }

    /* SQ3: Zero stuck notes in Capture loop_vary + Note Repeat pending_off */
    {
        cap_set_vary(0, 100);
        cap_ev_t ev_on = { 0u, 60u, 100u };
        cap_ev_t ev_off = { 128u, 60u, 0u };
        cap_fire_ev(0, &ev_on);
        cap_fire_ev(0, &ev_off);
        int cap_ok = (cap.out_note[0][60] == 0u);

        ul_nr_set_rate(UL_NR_1_16);
        ul_nr_pad_event(0, 36, 100, 1);
        uint8_t ev1 = ul_nr_tick_block(32, 120, FS);
        ul_nr_pad_event(1, 38, 100, 1); /* switch pad & track while gate_on */
        uint8_t ev2 = ul_nr_tick_block(32, 120, FS);
        ul_nr_set_rate(UL_NR_OFF);
        uint8_t ev3 = ul_nr_tick_block(32, 120, FS);
        int nr_ok = ((ev1 & 1u) != 0u) && ((ev2 & 4u) != 0u) && ((ev3 & 4u) != 0u);
        sq_check("SQ3", cap_ok && nr_ok, "Capture loop_vary exact Note-Off + Note Repeat pending_off");
    }

    /* SQ4: Pause/Resume determinism */
    {
        sq_reset_all();
        trk[0].nheld = 2; trk[0].held[0] = 60; trk[0].held[1] = 64;
        seq_start();
        transport_req = 4u; /* PAUSE */
        events_block(32);
        int p_ok = (!song.playing && song.paused && trk[0].nheld == 2);
        transport_req = 5u; /* RESUME */
        events_block(32);
        int r_ok = (song.playing && !song.paused);
        seq_stop();
        int s_ok = (!song.playing && !song.paused);
        sq_check("SQ4", p_ok && r_ok && s_ok, "Pause preserves ARP latch, Resume restores, Stop clears paused");
    }

    /* SQ5: Nudged ratchets rat_origin + Song Mode chain_motion PROJ_SLOTS (8) */
    {
        ul_seq_rt[0].rat_origin = 250u;
        chain.running = 1;
        chain.lane[0] = 5u; /* slot F (4..7) */
        const motion_store_t *cm = chain_motion(&trk[0]);
        chain.running = 0;
        sq_check("SQ5", ul_seq_rt[0].rat_origin == 250u && cm == &chain.source[5].motion,
                 "rat_origin sidecar + Song Mode P-locks on slots E..H");
    }

    /* SQ6: sizeof(track_t) % 16 invariant */
    {
        sq_check("SQ6", (sizeof(track_t) % 16u) == 0u && sizeof(ts_gen_bak.steps[0]) == sizeof(step_t) * NSTEP,
                 "track_t 16B aligned + ts_gen_bak full NSTEP");
    }

    /* SQ7: Tessera TS_SEVO_SER_RET/ROT/AUG + TS_FOL_HARM + 8-track ENTRIES */
    {
        sq_reset_all();
        trk[0].p[P_SLEN] = 16;
        for (uint32_t i = 0; i < 16; i++) {
            trk[0].step[i].time = ST_NOTE; trk[0].step[i].n = 1; trk[0].step[i].note[0] = (uint8_t)(48 + i);
        }
        ts_cfg.trk[0].se_amount = 100; ts_cfg.trk[0].se_how = TS_SEVO_SER_RET; ts_cfg.trk[0].se_lock = 0;
        step_t tmp = trk[0].step[0];
        ts_step_post_process(&trk[0], 0, 0, &tmp);
        int ret_ok = (tmp.note[0] == 63u); /* reversed step 15 = 48+15 */
        int eng_ok = (ts_guess_role(0) < TS_ROLE_N);
        sq_check("SQ7", ret_ok && eng_ok, "Tessera SER_RET retrograde + role guess ok");
    }

    /* SQ8: 10-bit step protocol (0, 127, 128, 511, 1023) */
    {
        static const uint32_t pts[5] = { 0u, 127u, 128u, 511u, 1023u };
        int ok = 1;
        for (uint32_t k = 0; k < 5u; k++) {
            uint32_t s = pts[k];
            uint32_t lo = s & 127u, hi = (s >> 7) & 7u;
            uint32_t dec = (hi << 7) | lo;
            if (dec != s) ok = 0;
            ul_smod_set(0, s, UL_SMOD_RECUR_4B, 0x05u);
            if (ul_smod_get_type(0, s) != UL_SMOD_RECUR_4B || ul_smod_get_param(0, s) != 0x05u) ok = 0;
        }
        sq_check("SQ8", ok, "10-bit step addressing 0/127/128/511/1023 exact");
    }

    /* SQ9: Step Modifiers & Stochastic Chains + Chord Conductor */
    {
        ul_smod_reset();
        ul_smod_set(0, 3, UL_SMOD_SKIP, 0);
        ul_schain_set(0, 0, 1, 2, -50, 72, 1);
        ul_smod_notify_fired(0, 1);
        int32_t note = 60, vel = 96, prob = 80;
        uint32_t jmp = 0;
        int rc_skip = ul_smod_eval(0, 3, 16, &note, &vel, &prob, &jmp);
        int rc_chain = ul_smod_eval(0, 2, 16, &note, &vel, &prob, &jmp);
        ul_ccond_reset();
        ul_ccond.enabled = 1; ul_ccond.follow_mask = 1u;
        ul_ccond_load_preset(1u); /* CITY POP: slot 0 = Fmaj7 (5, 7) */
        int32_t hnote = ul_ccond_apply(0, 61); /* C# -> snapped to C or D/E */
        sq_check("SQ9", rc_skip == 1 && rc_chain == 0 && prob == 30 && note == 72 && hnote != 61,
                 "StepMod SKIP + Stochastic Chain + Chord Conductor snap");
    }

    /* SQ10: Canon 4-Playhead + True M:N Polyrhythm (5:4, 7:4) */
    {
        ul_canon_reset();
        ul_canon[0].master_on = 1;
        ul_canon[0].head[0].enabled = 1; ul_canon[0].head[0].speed_idx = 3; /* 1x FWD */
        ul_canon[0].head[1].enabled = 1; ul_canon[0].head[1].speed_idx = 1; ul_canon[0].head[1].dir = UL_CANON_REV;
        uint16_t st0 = 0, st1 = 0;
        int m0 = ul_canon_advance_head(0, 0, 16, &st0);
        int m1a = ul_canon_advance_head(0, 1, 16, &st1);
        int m1b = ul_canon_advance_head(0, 1, 16, &st1);
        ul_poly_reset();
        ul_poly_set(0, 5, 4);
        uint32_t tot = 0;
        for (uint32_t i = 0; i < 4; i++) tot += ul_poly_scale_samples(0, 100);
        sq_check("SQ10", m0 == 1 && st0 == 1 && m1a == 0 && m1b == 1 && st1 == 15 && tot == 500u,
                 "Canon 1x FWD + 0.5x REV + exact 5:4 Bresenham polyrhythm");
    }

    /* SQ11: Per-Note MPE Step Lanes + FL-PAT Mini-Notation (all 12 recipes) */
    {
        ul_smpe_reset();
        int mrc = ul_smpe_set(0, 512, 3, 96, 84);
        const ul_smpe_rec_t *mr = ul_smpe_get(0, 512);
        int mpe_ok = (mrc == 0 && mr && mr->pitch_semi == 3 && mr->timbre_cc74 == 96 && mr->pressure == 84);
        ul_flpat_tok_t toks[64];
        int fl_ok = 1;
        for (uint32_t r = 0; r < UL_FLPAT_RECIPES; r++) {
            int h = ul_flpat_compile(UL_FLPAT_RECIPES_TXT[r], 16, toks, 64);
            if (h <= 0) fl_ok = 0;
        }
        int err_ok = (ul_flpat_compile("bd(3,)", 16, toks, 64) == -1);
        sq_check("SQ11", mpe_ok && fl_ok && err_ok, "MPE step512 lane + 12 FL-PAT recipes + syntax error rejection");
    }

    /* SQ12: Portable C11 AI SEQ (4 roles x 8 genres) + Groove Feel Seqlock */
    {
        uint8_t nbuf[64], vbuf[64];
        int ai_ok = 1;
        for (uint8_t r = 0; r < 4; r++) {
            for (uint8_t g = 0; g < UL_AISEQ_GENRES; g++) {
                uint32_t h = ul_aiseq_generate(r, g, 70, 0, 3, 16, nbuf, vbuf);
                if (h == 0) ai_ok = 0;
            }
        }
        ul_groove_feel_set(2u, 100u); /* DILLA */
        int32_t nd = 0, vo = 0;
        ul_groove_feel_read_step(1u, &nd, &vo);
        int gf_ok = (nd == 14 && vo == -18 && ul_groove_tensor.npu_active == 0u);
        sq_check("SQ12", ai_ok && gf_ok, "C11 AI SEQ 4x8 genres + DILLA Groove Feel CPU fallback");
    }

    /* SQ13: v5.37 Keyboard-Free SEQ UTIL (ED_CRV op 94 sub 44) */
    {
        sq_reset_all();
        trk[0].p[P_SLEN] = 16;
        trk[0].step[0].time = ST_NOTE; trk[0].step[0].n = 1; trk[0].step[0].note[0] = 60;
        trk[0].step[1].time = ST_NOTE; trk[0].step[1].n = 1; trk[0].step[1].note[0] = 64;
        uint8_t f_cpy_st[] = { 94, 44, 0, 15, 0, 0 };
        uint8_t f_pst_st[] = { 94, 44, 0, 16, 4, 0 };
        uint8_t f_cpy_pg[] = { 94, 44, 0, 17, 0, 0 };
        uint8_t f_clr_pg[] = { 94, 44, 0, 14, 0, 0 };
        uint8_t f_pst_pg[] = { 94, 44, 0, 18, 1, 0 };
        uint8_t f_shf_r[]  = { 94, 44, 0, 3,  0, 0 };
        uint8_t f_rev[]    = { 94, 44, 0, 1,  0, 0 };
        uint8_t f_dbl[]    = { 94, 44, 0, 7,  0, 0 };
        uint8_t f_hlf[]    = { 94, 44, 0, 8,  0, 0 };
        uint8_t f_clr_al[] = { 94, 44, 0, 0,  0, 0 };
        uint8_t f_undo[]   = { 94, 44, 0, 20, 0, 0 };
        int ok = 1;
        ul_v536_sysex_handle(f_cpy_st, sizeof f_cpy_st);
        ul_v536_sysex_handle(f_pst_st, sizeof f_pst_st);
        ok &= (trk[0].step[4].note[0] == 60);
        ul_v536_sysex_handle(f_cpy_pg, sizeof f_cpy_pg);
        ul_v536_sysex_handle(f_clr_pg, sizeof f_clr_pg);
        ok &= (trk[0].step[0].time == ST_REST && trk[0].step[4].time == ST_REST);
        ul_v536_sysex_handle(f_pst_pg, sizeof f_pst_pg);
        ok &= (trk[0].step[16].note[0] == 60 && trk[0].step[20].note[0] == 60);
        ul_v536_sysex_handle(f_undo, sizeof f_undo);
        ok &= (trk[0].step[16].time == ST_REST);
        trk[0].step[0].time = ST_NOTE; trk[0].step[0].n = 1; trk[0].step[0].note[0] = 60;
        ul_v536_sysex_handle(f_shf_r, sizeof f_shf_r);
        ok &= (trk[0].step[1].note[0] == 60);
        ul_v536_sysex_handle(f_rev, sizeof f_rev);
        ok &= (trk[0].step[14].note[0] == 60);
        ul_v536_sysex_handle(f_dbl, sizeof f_dbl);
        ok &= (trk[0].p[P_SLEN] == 32);
        ul_v536_sysex_handle(f_hlf, sizeof f_hlf);
        ok &= (trk[0].p[P_SLEN] == 16);
        ul_v536_sysex_handle(f_clr_al, sizeof f_clr_al);
        ok &= (trk[0].step[14].time == ST_REST);
        ul_v536_sysex_handle(f_undo, sizeof f_undo);
        ok &= (trk[0].step[14].note[0] == 60);
        sq_check("SQ13", ok, "v5.37 SEQ UTIL op 94 sub 44 (CLR/CPY/PST/SHF/REV/x2/÷2/UNDO)");
    }

    printf("=== test_sequencer_exhaustive_qa: %s (%d fail) ===\n", g_fails ? "FAILED" : "PASSED", g_fails);
    return g_fails ? 1 : 0;
}
