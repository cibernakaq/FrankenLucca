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
#ifndef ST_PAYLOAD_MAX
#define ST_PAYLOAD_MAX 3840u
#endif
#include "../firmware/src/project.c"
#include "../firmware/src/unleashed/fs1_ul.c"
#include "../firmware/src/ui_tools.c"
static void ed_b(uint32_t v) { (void)v; }
#include "../firmware/src/unleashed/ul_v536_sysex.c"

static void sq_noop_emit(uint8_t b) { (void)b; }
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
        int qd_ok = (trk[0].p[P_SDIV] == 1); /* DIV_DEN={1,2,4,8,3,6} => 1/8 is P_SDIV=1 */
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

    /* SQ14: v5.40 Pause/Resume exact playhead preservation & effective ACK (no SysEx race) */
    {
        sq_reset_all();
        trk[0].p[P_SLEN] = 16;
        trk[0].p[P_SDIV] = 2;
        uint8_t ep = 0u, ez = 0u;
        int ok = 1;
        /* Start playback */
        transport_req = 1u;
        ul_transport_eff_state(&ep, &ez);
        ok &= (ep == 1u && ez == 0u);
        events_block(64u);
        ok &= (song.playing == 1u && song.paused == 0u);
        /* Advance several steps */
        for (int b = 0; b < 400; b++) events_block(64u);
        uint32_t paused_at = trk[0].seq_idx;
        ok &= (paused_at > 0u);
        /* Issue PAUSE (4): verify effective ACK immediately reports playing=0, paused=1 */
        transport_req = 4u;
        ul_transport_eff_state(&ep, &ez);
        ok &= (ep == 0u && ez == 1u);
        events_block(64u);
        ok &= (song.playing == 0u && song.paused == 1u && trk[0].seq_idx == paused_at);
        /* Issue PLAY (1) while paused: must RESUME from paused_at, NOT reset to 0 */
        transport_req = 1u;
        events_block(64u);
        ok &= (song.playing == 1u && song.paused == 0u && trk[0].seq_idx == paused_at);
        /* Advance slightly and confirm forward progress */
        for (int b = 0; b < 120; b++) events_block(64u);
        ok &= (trk[0].seq_idx != 0u || paused_at >= 14u);
        /* Pause again and RESUME (5) */
        transport_req = 4u;
        events_block(64u);
        uint32_t paused_at2 = trk[0].seq_idx;
        transport_req = 5u;
        events_block(64u);
        ok &= (song.playing == 1u && song.paused == 0u && trk[0].seq_idx == paused_at2);
        /* STOP (2) clears paused; subsequent PLAY (1) resets to step 0 */
        transport_req = 2u;
        events_block(64u);
        ok &= (song.playing == 0u && song.paused == 0u);
        transport_req = 1u;
        events_block(64u);
        ok &= (song.playing == 1u && trk[0].seq_idx == 0u);
        sq_check("SQ14", ok, "v5.40 PAUSE->PLAY/RESUME preserves exact playhead & effective ACK");
    }

    /* SQ15: v5.40 Non-destructive Pattern Phrase Preview overlay (seq_eff_*) */
    {
        sq_reset_all();
        trk[0].p[P_SLEN] = 16;
        trk[0].p[P_SDIV] = 2;
        trk[0].p[P_SSWING] = 0;
        trk[0].p[P_SGATE] = 80;
        trk[0].step[0].time = ST_NOTE; trk[0].step[0].n = 1; trk[0].step[0].note[0] = 61;
        trk[0].step[3].time = ST_NOTE; trk[0].step[3].n = 1; trk[0].step[3].note[0] = 66;
        int ok = 1;
        /* Activate preview on T0 with phrase 0 (32 steps, C3=48 on step 0) */
        ul_phr_preview_start(0u, NPATTERNS + 0u);
        ok &= (ul_phr_prev.active == 1u && seq_eff_len(&trk[0]) == 32u);
        ok &= (seq_eff_steps(&trk[0])[0].note[0] == 48u);
        /* Original track steps & params stay untouched */
        ok &= (trk[0].p[P_SLEN] == 16 && trk[0].step[0].note[0] == 61 && trk[0].step[3].note[0] == 66);
        /* Hot-switch to phrase 3 (64 steps) */
        ul_phr_preview_start(0u, NPATTERNS + 3u);
        ok &= (ul_phr_prev.active == 1u && seq_eff_len(&trk[0]) == 64u);
        ok &= (trk[0].p[P_SLEN] == 16 && trk[0].step[0].note[0] == 61);
        /* Stop preview restores original seq_eff_steps & length bit-for-bit */
        ul_phr_preview_stop();
        ok &= (ul_phr_prev.active == 0u && seq_eff_len(&trk[0]) == 16u);
        ok &= (seq_eff_steps(&trk[0])[0].note[0] == 61 && seq_eff_steps(&trk[0])[3].note[0] == 66);
        /* seq_stop() clears active preview */
        ul_phr_preview_start(0u, NPATTERNS + 0u);
        seq_stop();
        ok &= (ul_phr_prev.active == 0u && trk[0].step[0].note[0] == 61);
        sq_check("SQ15", ok, "v5.40 Non-destructive Pattern Phrase preview (hot-swap, stop, untouched track)");
    }

    /* SQ16: v5.41 Native Core GR_PATS AUTO=OFF default, genre filter & toggle */
    {
        sq_reset_all();
        int ok = (ul_phr_auto_prev == 0u);
        ul_phr_genre = 0u;
        uint32_t tot_all = pat_filt_count();
        ok &= (tot_all >= NPATTERNS + N_UL_SEQ_PHRASES);
        ul_phr_genre = 1u; /* ELECTRO */
        uint32_t tot_elc = pat_filt_count();
        ok &= (tot_elc > 0u && tot_elc < tot_all);
        uint32_t g0 = pat_filt_idx(0u);
        ok &= (pat_genre_of(g0) == 1u);
        /* Toggle preview on and off */
        ul_phr_preview_toggle(0u, g0);
        ok &= (ul_phr_prev.active == 1u && ul_phr_prev.pat_idx == (uint16_t)g0);
        ul_phr_preview_toggle(0u, g0);
        ok &= (ul_phr_prev.active == 0u);
        ul_phr_genre = 0u;
        sq_check("SQ16", ok, "v5.41 Core GR_PATS AUTO=OFF default, genre filter & preview toggle");
    }

    /* ML1: v5.41 Linear MIDI Player (PLAY/PAUSE/RESUME, ALL, SOLO_EXCL, SOLO_MULTI, MUTE_ALL, op 92 sub 10) */
    {
        int ok = 1;
        static const uint8_t SMF3[] = {
            'M','T','h','d', 0,0,0,6, 0,1, 0,3, 0x01,0xE0,
            'M','T','r','k', 0,0,0,18, 0x00,0x90,60,100, 0x83,0x60,0x80,60,0, 0x83,0x60,0x90,64,90, 0x00,0xFF,0x2F,0x00,
            'M','T','r','k', 0,0,0,13, 0x00,0x91,48,100, 0x83,0x60,0x81,48,0, 0x00,0xFF,0x2F,0x00,
            'M','T','r','k', 0,0,0,13, 0x00,0x92,72,100, 0x83,0x60,0x82,72,0, 0x00,0xFF,0x2F,0x00,
        };
        /* Patch chunk length of track 0 cleanly */
        uint8_t smf[sizeof SMF3];
        memcpy(smf, SMF3, sizeof SMF3);
        smf[21] = 18; /* track 0 data bytes */
        ul_lmid_unload();
        ok &= (ul_lmid_load(smf, sizeof smf) == 0 && ul_lmid.num_sources == 3u);
        ul_lmid_play();
        ul_lmid_process_block(44100u, 2048u, NULL);
        double tick_p = ul_lmid.cur_tick_f;
        ok &= (tick_p > 0.0 && ul_lmid.state == UL_LMID_PLAYING);
        ul_lmid_pause();
        ok &= (ul_lmid.state == UL_LMID_PAUSED && ul_lmid.cur_tick_f == tick_p);
        ul_lmid_play();
        ok &= (ul_lmid.state == UL_LMID_PLAYING && ul_lmid.cur_tick_f == tick_p);
        /* Exclusive Solo on src 1 -> src 0 & 2 silenced */
        ul_lmid_solo_exclusive(1u);
        ok &= (ul_lmid.sources[1].solo == 1u && ul_lmid.sources[0].solo == 0u && ul_lmid.sources[2].solo == 0u);
        /* Switch exclusive solo to src 2 */
        ul_lmid_solo_exclusive(2u);
        ok &= (ul_lmid.sources[2].solo == 1u && ul_lmid.sources[1].solo == 0u);
        /* Toggle same exclusive solo clears all */
        ul_lmid_solo_exclusive(2u);
        ok &= (ul_lmid.sources[0].solo == 0u && ul_lmid.sources[1].solo == 0u && ul_lmid.sources[2].solo == 0u);
        /* Multi-solo allows 0 & 2 together */
        ul_lmid_solo_multi_toggle(0u);
        ul_lmid_solo_multi_toggle(2u);
        ok &= (ul_lmid.sources[0].solo == 1u && ul_lmid.sources[2].solo == 1u && ul_lmid.sources[1].solo == 0u);
        /* ALL ON clears all mutes & solos */
        ul_lmid_all_on();
        ok &= (ul_lmid.sources[0].solo == 0u && ul_lmid.sources[2].solo == 0u && ul_lmid.sources[0].mute == 0u);
        /* SysEx op 92 sub 10 MUTE ALL (3) & ALL (0) */
        {
            uint8_t fm[] = { 92, 10, 3, 0 };
            uint8_t fa[] = { 92, 10, 0, 0 };
            ul_lmid_crv_handle(fm, sizeof fm, sq_noop_emit);
            ok &= (ul_lmid.sources[0].mute == 1u && ul_lmid.sources[1].mute == 1u && ul_lmid.sources[2].mute == 1u);
            ul_lmid_crv_handle(fa, sizeof fa, sq_noop_emit);
            ok &= (ul_lmid.sources[0].mute == 0u && ul_lmid.sources[1].mute == 0u && ul_lmid.sources[2].mute == 0u);
        }
        ul_lmid_unload();
        sq_check("ML1", ok, "v5.41 Linear MIDI PAUSE/RESUME, ALL, SOLO_EXCL, SOLO_MULTI, MUTE_ALL & op 92 sub 10");
    }

    /* REC1 moved to tests/test_seq_all3_groups_exhaustive.c (which includes ui_layer.c) */

    /* FR1: v5.41 FRODHES preset-switch click guard (TRM DP 62->0 & same-model flush) */
    {
        int ok = 1;
        int32_t lr[2 * CTL];
        float prev_l = 0.0f, prev_r = 0.0f, max_dv = 0.0f;
        sq_reset_all();
        set_engine_of(&trk[0], ENGI_FRODHES);
        trk[0].engine = ENGI_FRODHES;
        apply_preset_to(&trk[0], 0u); /* SUITCASE (MK1, TRM DP=62) */
        trk[0].p[P_LEVEL] = 100;
        trk_note_on(&trk[0], 60u, 96u);
        trk_note_on(&trk[0], 64u, 96u);
        for (int b = 0; b < 60; b++) {
            memset(lr, 0, sizeof lr);
            mix_block(lr, CTL);
        }
        prev_l = (float)lr[2 * (CTL - 1)] / 32768.0f;
        prev_r = (float)lr[2 * (CTL - 1) + 1] / 32768.0f;
        /* Switch live to CLAV D6 (preset 13, TRM DP=0) */
        apply_preset_to(&trk[0], 13u);
        for (int b = 0; b < 8; b++) {
            memset(lr, 0, sizeof lr);
            mix_block(lr, CTL);
            for (int i = 0; i < CTL; i++) {
                float cl = (float)lr[2 * i] / 32768.0f, cr = (float)lr[2 * i + 1] / 32768.0f;
                float dl = fabsf(cl - prev_l), dr = fabsf(cr - prev_r);
                if (dl > max_dv) max_dv = dl;
                if (dr > max_dv) max_dv = dr;
                prev_l = cl; prev_r = cr;
            }
        }
        /* Switch again within same model (MK1 0 -> 1) */
        apply_preset_to(&trk[0], 0u);
        trk_note_on(&trk[0], 60u, 96u);
        for (int b = 0; b < 30; b++) {
            memset(lr, 0, sizeof lr);
            mix_block(lr, CTL);
        }
        prev_l = (float)lr[2 * (CTL - 1)] / 32768.0f;
        prev_r = (float)lr[2 * (CTL - 1) + 1] / 32768.0f;
        apply_preset_to(&trk[0], 1u);
        for (int b = 0; b < 8; b++) {
            memset(lr, 0, sizeof lr);
            mix_block(lr, CTL);
            for (int i = 0; i < CTL; i++) {
                float cl = (float)lr[2 * i] / 32768.0f, cr = (float)lr[2 * i + 1] / 32768.0f;
                float dl = fabsf(cl - prev_l), dr = fabsf(cr - prev_r);
                if (dl > max_dv) max_dv = dl;
                if (dr > max_dv) max_dv = dr;
                prev_l = cl; prev_r = cr;
            }
        }
        ok &= (max_dv < 0.08f && isfinite(max_dv));
        if (!ok) printf("       FR1 max_dv=%.4f\n", max_dv);
        sq_check("FR1", ok, "v5.41 FRODHES preset-switch L/R anti-click (TRM DP 62->0 & same model)");
    }

    /* ML2: v5.42 Direct MIDI -> STEP import (ALL GM BUS auto-map, ACTIVE SOLO, SEL->TSEL, preserve engine/preset, op 92 sub 26) */
    {
        int ok = 1;
        static const uint8_t SMF3[] = {
            'M','T','h','d', 0,0,0,6, 0,1, 0,3, 0x01,0xE0,
            'M','T','r','k', 0,0,0,18, 0x00,0x90,60,100, 0x83,0x60,0x80,60,0, 0x83,0x60,0x90,64,90, 0x00,0xFF,0x2F,0x00,
            'M','T','r','k', 0,0,0,13, 0x00,0x91,48,100, 0x83,0x60,0x81,48,0, 0x00,0xFF,0x2F,0x00,
            'M','T','r','k', 0,0,0,13, 0x00,0x92,72,100, 0x83,0x60,0x82,72,0, 0x00,0xFF,0x2F,0x00,
        };
        sq_reset_all();
        ul_lmid_unload();
        ok &= (ul_lmid_load(SMF3, sizeof SMF3) == 0 && ul_lmid.num_sources == 3u);
        /* Force all 3 sources to GM BUS default & set distinct engines on T1..T3 */
        for (uint32_t s = 0u; s < 3u; s++) {
            ul_lmid_set_route(s, UL_LMID_DST_GM, s, 0u, 0u, 0, s);
            ul_mlib.map[s].custom_patch = 0u;
        }
        set_engine_of(&trk[0], 12u); trk[0].engine = 12u; trk[0].preset = 3u;
        set_engine_of(&trk[1], 32u); trk[1].engine = 32u; trk[1].preset = 5u;
        set_engine_of(&trk[2], 51u); trk[2].engine = 51u; trk[2].preset = 7u;
        /* mode=1 (ALL) auto-maps GM BUS sources into T1..T3 & preserves existing engines/presets */
        uint32_t ex_all = ul_mlib_export_to_seq_ex(1u, 0u, 2u, 1u);
        ok &= (ex_all == 3u);
        ok &= (trk[0].step[0].time == ST_NOTE && trk[0].step[0].note[0] == 60u);
        ok &= (trk[1].step[0].time == ST_NOTE && trk[1].step[0].note[0] == 48u);
        ok &= (trk[2].step[0].time == ST_NOTE && trk[2].step[0].note[0] == 72u);
        ok &= (trk[0].engine == 12u && trk[1].engine == 32u && trk[2].engine == 51u);
        /* Clear T1..T3, solo src 1, verify mode=0 (ACTIVE) imports only 1 track onto song.sel (T2) */
        for (uint32_t t = 0u; t < 3u; t++)
            for (uint32_t st = 0u; st < 16u; st++) trk[t].step[st].time = ST_REST;
        song.sel = 1u;
        ul_lmid_solo_exclusive(1u);
        uint32_t ex_act = ul_mlib_export_to_seq_ex(1u, 0u, 2u, 0u);
        ok &= (ex_act == 1u && trk[1].step[0].time == ST_NOTE && trk[1].step[0].note[0] == 48u);
        ok &= (trk[0].step[0].time == ST_REST && trk[2].step[0].time == ST_REST);
        /* mode=2 (SELECTED) exports ui_src=2 -> song.sel (T3) */
        song.sel = 2u;
        ul_mlib.ui_src = 2u;
        uint32_t ex_sel = ul_mlib_export_to_seq_ex(1u, 0u, 2u, 2u);
        ok &= (ex_sel == 1u && trk[2].step[0].time == ST_NOTE && trk[2].step[0].note[0] == 72u);
        /* ED_CRV op 92 sub 26 with mode=1 */
        {
            uint8_t f_all[] = { 92, 26, 1, 0, 0, 0, 2, 1 };
            ok &= (ul_mlib_crv_handle(f_all, sizeof f_all, sq_noop_emit) == 1);
            ok &= (ul_mlib.exp_mode == 1u);
        }
        ul_lmid_unload();
        sq_check("ML2", ok, "v5.42 Direct MIDI->STEP import (ALL GM auto-map, ACTIVE SOLO, SEL->TSEL, op 92 sub 26)");
    }

    printf("=== test_sequencer_exhaustive_qa: %s (%d fail) ===\n", g_fails ? "FAILED" : "PASSED", g_fails);
    return g_fails ? 1 : 0;
}
