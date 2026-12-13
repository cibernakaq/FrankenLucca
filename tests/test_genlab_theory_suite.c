/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * Comprehensive Test Suite for Lote 3 Theoretical & Mathematical Sequencers:
 *   Part A (seq_gen_theory.c):
 *     1. TONNETZ  - Neo-Riemannian P/L/R/N/S/H triad transforms & parsimonious common tones
 *     2. L-SYSTEM - Lindenmayer deterministic parallel rewriting across generations 1..4
 *     3. TINTIN   - Arvo Part Tintinnabuli exact T-voice triad pitch membership & modes
 *   Part B (seq_gen_math.c):
 *     4. SIEVES   - Xenakis Residual Sieves modular congruence mask & pitch-class sieve match
 *     5. MESSIAEN - Modes 1..7 pitch-class membership + non-retrogradable rhythmic palindrome
 *     6. VOICELDR - Parsimonious SATB 4-voice leading (L1 <= 7 semitones across all transitions)
 *   Cross-cutting:
 *     - PREVIEW non-destructive guarantee (memcmp on t->step[]) for all 6 engines
 *     - PRINT TO STEP mutation across all tracks 0..7 (NTRK == 8)
 *     - Drum track (ENGI_DRUM) fallback & MIDI bounds (0..127) across all 6 engines */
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
#define FELUCCA_VERSION "v3.20-TEST"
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

/* Minimal Mutable Instruments DSP stubs */
void mi_cld_init(void) {}
void mi_cld_clear(void) {}
void mi_cld_process(int32_t m, const int32_t *i, int32_t *wl, int32_t *wr, uint32_t n, float a, float b, float c, float d, float e, float f, float g, int32_t h)
{ (void)m; (void)i; (void)wl; (void)wr; (void)n; (void)a; (void)b; (void)c; (void)d; (void)e; (void)f; (void)g; (void)h; }
void mi_bds_init(void) {}
void mi_bds_clear(void) {}
void mi_bds_process(int32_t m, const int32_t *i, int32_t *wl, int32_t *wr, uint32_t n, float a, float b, float c, float d, float e, float f, float g, float h, int32_t k)
{ (void)m; (void)i; (void)wl; (void)wr; (void)n; (void)a; (void)b; (void)c; (void)d; (void)e; (void)f; (void)g; (void)h; (void)k; }
void mi_wrp_reset(uint32_t ti) { (void)ti; }
void mi_wrp_process(uint32_t ti, int32_t ee, const int32_t *in, int32_t *om, int32_t *os, uint32_t n, float a, float b, float c, float nm)
{ (void)ti; (void)ee; (void)in; (void)om; (void)os; (void)n; (void)a; (void)b; (void)c; (void)nm; }
void mi_wrp_vocoder_reset(uint32_t ti) { (void)ti; }
void mi_wrp_vocoder(uint32_t ti, const int32_t *c, const int32_t *m, int32_t *ol, int32_t *or_, uint32_t n, float r, float f, float mg, float cg)
{ (void)ti; (void)c; (void)m; (void)ol; (void)or_; (void)n; (void)r; (void)f; (void)mg; (void)cg; }
void mi_bsv_init(void *mem) { (void)mem; }
void mi_bsv_render(void *mem, int32_t b, int32_t rm, float nm, float wp, float gs, float gsh, float gd, float gw, int32_t fr, float *ol, float *or_, uint32_t n)
{ (void)mem; (void)b; (void)rm; (void)nm; (void)wp; (void)gs; (void)gsh; (void)gd; (void)gw; (void)fr; (void)ol; (void)or_; (void)n; }
void mi_bsv_rev_init(uint32_t p) { (void)p; }
void mi_bsv_rev_process(uint32_t p, float ra, float *il, float *ir, uint32_t n)
{ (void)p; (void)ra; (void)il; (void)ir; (void)n; }
unsigned mi_plx_size(int model) { (void)model; return 64u; }
int mi_plx_init(int model, void *mem, unsigned n) { (void)model; (void)mem; (void)n; return 0; }
void mi_plx_render(void *mem, const mi_plx_params_t *p, float *out, float *aux, unsigned n)
{ (void)mem; (void)p; (void)out; (void)aux; (void)n; }
unsigned mi_elx_size(void) { return 64u; }
void mi_elx_init(void *mem) { (void)mem; }
void mi_elx_render(void *mem, const mi_elx_params_t *q, int gate, float *out, unsigned n)
{ (void)mem; (void)q; (void)gate; (void)out; (void)n; }
unsigned mi_rgx_size(void) { return 64u; }
void mi_rgx_init(void *mem) { (void)mem; }
void mi_rgx_render(void *mem, const mi_rgx_params_t *p, float *out, float *aux, unsigned n)
{ (void)mem; (void)p; (void)out; (void)aux; (void)n; }
unsigned mi_brx_size(void) { return 64u; }
void mi_brx_init(void *mem) { (void)mem; }
void mi_brx_render(void *mem, const mi_brx_params_t *p, int16_t *out, unsigned n)
{ (void)mem; (void)p; (void)out; (void)n; }

/* HAL & Display Stubs (matching seq_all3 harness) */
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
#include "../firmware/bsp/chip/ota.c"
#include "../firmware/src/ota_hw.c"
#include "../firmware/src/editor.c"
#include "../firmware/src/master.c"

/* Include both new Lote 3 generative modules directly */
#include "../firmware/src/unleashed/gen/seq_gen_theory.c"
#include "../firmware/src/unleashed/gen/seq_gen_math.c"

static int g_pass = 0, g_fail = 0;
static void check(const char *name, int ok)
{
    if (ok) {
        g_pass++;
        printf("  [PASS] %s\n", name);
    } else {
        g_fail++;
        printf("  [FAIL] %s\n", name);
    }
}

static void reset_tracks(void)
{
    uint32_t ti;
    memset(&song, 0, sizeof song);
    memset(trk, 0, sizeof trk);
    memset(&sgen_th, 0, sizeof sgen_th);
    memset(&sgen_ma, 0, sizeof sgen_ma);
    sgen_th_ensure_defaults();
    sgen_ma_ensure_defaults();
    for (ti = 0u; ti < NTRK; ti++) {
        trk[ti].eng_req = 0u;
        trk[ti].p[P_SLEN] = 16;
        trk[ti].p[P_ROOT] = 0;
        trk[ti].p[P_SCALE] = 1; /* Major */
    }
}

static int verify_steps_bounded(const step_t *steps, uint32_t len, int is_drum, uint32_t *out_active_notes)
{
    uint32_t i, k, active = 0u;
    for (i = 0u; i < len; i++) {
        const step_t *s = &steps[i];
        if (s->time > ST_REST) return 0;
        if (s->time == ST_NOTE) {
            if (is_drum) {
                if (s->hit == 0u || s->n != 0u) return 0;
                if (s->vel == 0u || s->vel > 127u) return 0;
                active++;
            } else {
                if (s->n == 0u || s->n > 4u) return 0;
                if (s->vel == 0u || s->vel > 127u) return 0;
                for (k = 0u; k < s->n; k++) {
                    if (s->note[k] > 127u) return 0;
                }
                active++;
            }
        }
    }
    if (out_active_notes) *out_active_notes = active;
    return active > 0u;
}

typedef void (*gen_fn_t)(track_t *, step_t *, uint32_t);

/* ============================================================================
 * 1. TONNETZ Tests
 * ============================================================================ */
static void test_tonnetz(void)
{
    uint32_t rule, voic, i, k;
    int all_triads_valid = 1, plr_common_ok = 1, step_pcs_ok = 1, bounds_ok = 1;

    printf("\n=== 1. TONNETZ (Neo-Riemannian Triad Graph) ===\n");
    reset_tracks();

    for (rule = 0u; rule < 6u; rule++) {
        for (voic = 0u; voic < 4u; voic++) {
            step_t buf[32];
            uint32_t act = 0u;
            trk[0].p[P_SLEN] = 16;
            sgen_th.tn_root = (uint8_t)((rule * 5u + voic) % 12u);
            sgen_th.tn_quality = (uint8_t)(rule & 1u);
            sgen_th.tn_rule = (uint8_t)rule;
            sgen_th.tn_voicing = (uint8_t)voic;
            sgen_th.tn_steps = 8u;
            sgen_th.tn_dens = 100u;
            sgen_th.tn_seed = (uint8_t)(rule + 1u);

            sgen_run_tonnetz(&trk[0], buf, 16u);
            if (!verify_steps_bounded(buf, 16u, 0, &act)) bounds_ok = 0;

            if (sgen_tn_count != 8u) all_triads_valid = 0;
            for (i = 0u; i < sgen_tn_count; i++) {
                uint8_t r = sgen_tn_triads[i][0];
                uint8_t q = sgen_tn_qual[i];
                uint8_t exp1 = (uint8_t)((r + (q ? 3u : 4u)) % 12u);
                uint8_t exp2 = (uint8_t)((r + 7u) % 12u);
                if (r >= 12u || sgen_tn_triads[i][1] != exp1 || sgen_tn_triads[i][2] != exp2)
                    all_triads_valid = 0;

                if (i > 0u) {
                    uint8_t op = sgen_tn_ops[i];
                    if (op == SGEN_TN_OP_P || op == SGEN_TN_OP_L || op == SGEN_TN_OP_R) {
                        uint32_t shared = 0u, a, b;
                        for (a = 0u; a < 3u; a++) {
                            for (b = 0u; b < 3u; b++) {
                                if (sgen_tn_triads[i - 1u][a] == sgen_tn_triads[i][b])
                                    shared++;
                            }
                        }
                        if (shared != 2u) plr_common_ok = 0;
                    }
                }
            }

            /* Every emitted note must belong to its step's Tonnetz triad pitch classes */
            for (i = 0u; i < 16u; i++) {
                if (buf[i].time == ST_NOTE) {
                    uint32_t ti = (i * sgen_tn_count) / 16u;
                    for (k = 0u; k < buf[i].n; k++) {
                        uint8_t pc = (uint8_t)(buf[i].note[k] % 12u);
                        if (pc != sgen_tn_triads[ti][0] &&
                            pc != sgen_tn_triads[ti][1] &&
                            pc != sgen_tn_triads[ti][2]) {
                            step_pcs_ok = 0;
                        }
                    }
                }
            }
        }
    }

    check("TONNETZ valid triad intervals across all 6 rules x 4 voicings", all_triads_valid);
    check("TONNETZ P/L/R transforms preserve exactly 2 common tones", plr_common_ok);
    check("TONNETZ emitted step notes match active triad pitch classes", step_pcs_ok);
    check("TONNETZ MIDI bounds 0..127 and non-empty patterns", bounds_ok);
}

/* ============================================================================
 * 2. L-SYSTEM Tests
 * ============================================================================ */
static void test_lsys(void)
{
    uint32_t ax, gen, i;
    int det_ok = 1, gen_growth_ok = 1, alpha_ok = 1, bounds_ok = 1;

    printf("\n=== 2. L-SYSTEM (Lindenmayer Parallel Rewriting) ===\n");
    reset_tracks();

    for (ax = 0u; ax < 6u; ax++) {
        uint16_t prev_len = 0u;
        char prev_syms[32];
        memset(prev_syms, 0, sizeof prev_syms);

        for (gen = 1u; gen <= 4u; gen++) {
            step_t buf_a[32], buf_b[32];
            char syms_a[32];
            uint16_t exp_a;
            uint32_t act = 0u;

            trk[1].p[P_SLEN] = 16;
            sgen_th.ls_axiom = (uint8_t)ax;
            sgen_th.ls_gen = (uint8_t)gen;
            sgen_th.ls_angle = (uint8_t)(1u + (ax % 3u));
            sgen_th.ls_dens = 85u;
            sgen_th.ls_seed = 7u;

            sgen_run_lsys(&trk[1], buf_a, 16u);
            exp_a = sgen_ls_exp_len;
            memcpy(syms_a, sgen_ls_syms, sizeof syms_a);

            sgen_run_lsys(&trk[1], buf_b, 16u);
            if (exp_a != sgen_ls_exp_len || memcmp(syms_a, sgen_ls_syms, sizeof syms_a) != 0 ||
                memcmp(buf_a, buf_b, 16u * sizeof(step_t)) != 0) {
                det_ok = 0;
            }

            if (exp_a == 0u || exp_a > 128u) gen_growth_ok = 0;
            if (gen > 1u && exp_a < prev_len) gen_growth_ok = 0;
            if (gen == 2u && ax != SGEN_LS_ALGAE && exp_a == prev_len) gen_growth_ok = 0;

            for (i = 0u; i < 32u && syms_a[i] != 0; i++) {
                char c = syms_a[i];
                if (c != 'F' && c != 'X' && c != '+' && c != '-' && c != '[' && c != ']')
                    alpha_ok = 0;
            }

            if (!verify_steps_bounded(buf_a, 16u, 0, &act)) bounds_ok = 0;
            prev_len = exp_a;
            memcpy(prev_syms, syms_a, sizeof prev_syms);
        }
    }

    check("L-SYSTEM deterministic expansion & output across gens 1..4", det_ok);
    check("L-SYSTEM rewriting length monotonic growth & 1..128 cap", gen_growth_ok);
    check("L-SYSTEM expanded alphabet strictly {F,X,+,-,[,]}", alpha_ok);
    check("L-SYSTEM MIDI bounds 0..127 across all 6 axioms x 4 gens", bounds_ok);
}

/* ============================================================================
 * 3. TINTIN Tests
 * ============================================================================ */
static void test_tintin(void)
{
    uint32_t mode, dir, ch, i;
    int t_triad_ok = 1, directional_ok = 1, bounds_ok = 1;

    printf("\n=== 3. TINTIN (Arvo Part Tintinnabuli) ===\n");
    reset_tracks();

    for (mode = 0u; mode < 6u; mode++) {
        for (dir = 0u; dir < 5u; dir++) {
            for (ch = 0u; ch < 4u; ch++) {
                step_t buf[16];
                uint32_t act = 0u, root = 2u, scl_mode = 1u; /* D Major */
                uint8_t pcs[3];
                uint32_t note_ord = 0u;

                trk[2].p[P_SLEN] = 16;
                trk[2].p[P_ROOT] = (int16_t)root;
                trk[2].p[P_SCALE] = 1; /* Major */
                sgen_th.tt_mode = (uint8_t)mode;
                sgen_th.tt_m_dir = (uint8_t)dir;
                sgen_th.tt_t_chord = (uint8_t)ch;
                sgen_th.tt_oct = 3u;
                sgen_th.tt_dens = 100u;
                sgen_th.tt_seed = 3u;

                sgen_tt_build_triad_pcs(root, sgen_th_mode_of_scale(trk[2].p[P_SCALE]), (uint8_t)ch, pcs);
                (void)scl_mode;

                sgen_run_tintin(&trk[2], buf, 16u);
                if (!verify_steps_bounded(buf, 16u, 0, &act)) bounds_ok = 0;

                for (i = 0u; i < 16u; i++) {
                    if (sgen_tt_m[i] != 0u) {
                        uint8_t m_n = sgen_tt_m[i];
                        uint8_t t_n = sgen_tt_t[i];
                        uint8_t t_pc = (uint8_t)(t_n % 12u);
                        if (mode == SGEN_TT_ORGANUM) {
                            if (t_pc != pcs[0] && t_pc != pcs[2]) t_triad_ok = 0;
                        } else {
                            if (t_pc != pcs[0] && t_pc != pcs[1] && t_pc != pcs[2]) t_triad_ok = 0;
                        }
                        if (mode == SGEN_TT_SUPER1 && m_n < 100u && t_n <= m_n) directional_ok = 0;
                        if (mode == SGEN_TT_INF1 && m_n > 36u && t_n >= m_n) directional_ok = 0;
                        if (mode == SGEN_TT_ALT1 && m_n > 36u && m_n < 100u) {
                            if ((note_ord & 1u) == 0u && t_n <= m_n) directional_ok = 0;
                            if ((note_ord & 1u) == 1u && t_n >= m_n) directional_ok = 0;
                        }
                        note_ord++;
                    }
                }
            }
        }
    }

    check("TINTIN T-voice pitch classes strictly match chosen triad (6x5x4 matrix)", t_triad_ok);
    check("TINTIN SUPER1 / INF1 / ALT1 positional voice rules", directional_ok);
    check("TINTIN MIDI bounds 0..127 and non-empty output", bounds_ok);
}

/* ============================================================================
 * 4. SIEVES Tests
 * ============================================================================ */
static void test_sieves(void)
{
    uint32_t expr, op, i;
    int cong_mask_ok = 1, pc_sieve_ok = 1, det_ok = 1, bounds_ok = 1;

    printf("\n=== 4. SIEVES (Xenakis Residual Sieves) ===\n");
    reset_tracks();

    for (expr = 0u; expr < SV_EXPR_N; expr++) {
        for (op = 0u; op < SV_OP_N; op++) {
            step_t buf_a[32], buf_b[32];
            uint32_t act = 0u;
            uint32_t m1 = 3u + (expr % 3u);
            uint32_t s1 = expr % 2u;
            uint32_t m2 = 4u + (op % 4u);
            uint32_t s2 = op % 3u;
            uint32_t root = 4u; /* E */

            trk[3].p[P_SLEN] = 32;
            trk[3].p[P_ROOT] = (int16_t)root;
            sgen_ma.sv_expr = (uint8_t)expr;
            sgen_ma.sv_m1 = (uint8_t)m1;
            sgen_ma.sv_s1 = (uint8_t)s1;
            sgen_ma.sv_m2 = (uint8_t)m2;
            sgen_ma.sv_s2 = (uint8_t)s2;
            sgen_ma.sv_op = (uint8_t)op;
            sgen_ma.sv_oct = 2u;
            sgen_ma.sv_seed = 5u;

            sgen_run_sieves(&trk[3], buf_a, 32u);
            sgen_run_sieves(&trk[3], buf_b, 32u);
            if (memcmp(buf_a, buf_b, 32u * sizeof(step_t)) != 0) det_ok = 0;
            if (!verify_steps_bounded(buf_a, 32u, 0, &act)) bounds_ok = 0;

            /* Count natural hits of expr */
            uint32_t nat_hits = 0u;
            for (i = 0u; i < 32u; i++) {
                if (sgen_sv_expr_eval(expr, i, s1, s2)) nat_hits++;
            }

            /* Check sgen_sv_mask matches step onsets and exact congruence formula */
            for (i = 0u; i < 32u; i++) {
                int is_note = (buf_a[i].time == ST_NOTE) ? 1 : 0;
                if ((int)sgen_sv_mask[i] != is_note) cong_mask_ok = 0;
                if (nat_hits > 0u) {
                    int exp_hit = sgen_sv_expr_eval(expr, i, s1, s2) ? 1 : 0;
                    if (is_note != exp_hit) cong_mask_ok = 0;
                }
            }

            /* Check pitch-class congruence membership when 0..11 sieve is non-empty */
            uint32_t pc0_count = 0u;
            for (i = 0u; i < 12u; i++) {
                if (sgen_sv_op_eval(sgen_sv_cong(i, m1, s1), sgen_sv_cong(i, m2, s2), op))
                    pc0_count++;
            }
            if (pc0_count > 0u) {
                for (i = 0u; i < 32u; i++) {
                    if (buf_a[i].time == ST_NOTE) {
                        uint32_t pc = (uint32_t)((buf_a[i].note[0] + 12u - root) % 12u);
                        if (!sgen_sv_op_eval(sgen_sv_cong(pc, m1, s1), sgen_sv_cong(pc, m2, s2), op))
                            pc_sieve_ok = 0;
                    }
                }
            }
        }
    }

    check("SIEVES Boolean congruence mask matches step onsets & sgen_sv_mask[32]", cong_mask_ok);
    check("SIEVES pitch classes strictly satisfy (M1_s1 <op> M2_s2) congruence", pc_sieve_ok);
    check("SIEVES deterministic output for identical seed & params", det_ok);
    check("SIEVES MIDI bounds 0..127 across all 6 expr x 4 ops", bounds_ok);
}

/* ============================================================================
 * 5. MESSIAEN Tests
 * ============================================================================ */
static void test_messiaen(void)
{
    uint32_t mode, palin, cont, transp, i, k;
    int mode_pc_ok = 1, palin_rhythm_ok = 1, symm_pitch_ok = 1, bounds_ok = 1;

    printf("\n=== 5. MESSIAEN (7 Modes + Non-Retrogradable Rhythms) ===\n");
    reset_tracks();

    for (mode = 0u; mode < 7u; mode++) {
        for (palin = 0u; palin < 6u; palin++) {
            for (cont = 0u; cont < MS_CONTOUR_N; cont++) {
                step_t buf[24];
                uint32_t act = 0u;
                uint32_t len = (palin & 1u) ? 16u : 15u; /* Test both even & odd palindromes */
                uint32_t root = 1u;
                transp = (mode * 3u + palin) % 12u;
                uint32_t eff_root = (root + transp) % 12u;

                trk[4].p[P_SLEN] = (int16_t)len;
                trk[4].p[P_ROOT] = (int16_t)root;
                sgen_ma.ms_mode = (uint8_t)mode;
                sgen_ma.ms_transp = (uint8_t)transp;
                sgen_ma.ms_palin = (uint8_t)palin;
                sgen_ma.ms_contour = (uint8_t)cont;
                sgen_ma.ms_oct = 2u;
                sgen_ma.ms_dens = 75u;
                sgen_ma.ms_seed = (uint8_t)(mode + palin + 1u);

                sgen_run_messiaen(&trk[4], buf, len);
                if (!verify_steps_bounded(buf, len, 0, &act)) bounds_ok = 0;

                for (i = 0u; i < len; i++) {
                    /* Palindromic rhythm symmetry: hit[i] == hit[L-1-i] */
                    int h_l = (buf[i].time == ST_NOTE) ? 1 : 0;
                    int h_r = (buf[len - 1u - i].time == ST_NOTE) ? 1 : 0;
                    if (h_l != h_r || sgen_ms_palin_mask[i] != sgen_ms_palin_mask[len - 1u - i])
                        palin_rhythm_ok = 0;

                    if (buf[i].time == ST_NOTE) {
                        for (k = 0u; k < buf[i].n; k++) {
                            uint32_t pc = (uint32_t)((buf[i].note[k] + 12u - eff_root) % 12u);
                            if (((SGEN_MESSIAEN_MASK[mode] >> pc) & 1u) == 0u)
                                mode_pc_ok = 0;
                        }
                        if (cont == MS_CONTOUR_SYMM && buf[len - 1u - i].time == ST_NOTE) {
                            if (buf[i].note[0] != buf[len - 1u - i].note[0])
                                symm_pitch_ok = 0;
                        }
                    }
                }
            }
        }
    }

    check("MESSIAEN exact Mode 1..7 pitch-class membership across transpositions", mode_pc_ok);
    check("MESSIAEN non-retrogradable palindromic rhythm hit[i]==hit[L-1-i] (even & odd L)", palin_rhythm_ok);
    check("MESSIAEN SYMM contour melodic arch palindrome", symm_pitch_ok);
    check("MESSIAEN MIDI bounds 0..127 across all 7 modes x 6 palins x 4 contours", bounds_ok);
}

/* ============================================================================
 * 6. VOICELDR Tests
 * ============================================================================ */
static void test_voiceldr(void)
{
    uint32_t prog, root, c, v;
    int l1_ok = 1, chord_pcs_ok = 1, bass_orn_ok = 1, bounds_ok = 1;

    printf("\n=== 6. VOICELDR (Parsimonious 4-Voice Leading) ===\n");
    reset_tracks();

    for (prog = 0u; prog < VL_PROG_N; prog++) {
        for (root = 0u; root < 12u; root += 3u) {
            step_t buf[24];
            uint32_t len = (prog == VL_PROG_COLTRANE) ? 24u : 16u;
            uint32_t act = 0u;

            trk[5].p[P_SLEN] = (int16_t)len;
            trk[5].p[P_ROOT] = (int16_t)root;
            sgen_ma.vl_prog = (uint8_t)prog;
            sgen_ma.vl_orn = 0u;
            sgen_ma.vl_bass = 0u;
            sgen_ma.vl_oct = 3u;
            sgen_ma.vl_dens = 85u;
            sgen_ma.vl_seed = 1u;

            sgen_run_voiceldr(&trk[5], buf, len);
            if (!verify_steps_bounded(buf, len, 0, &act)) bounds_ok = 0;

            if (sgen_vl_chord_count < 4u) l1_ok = 0;
            for (c = 0u; c < sgen_vl_chord_count; c++) {
                uint32_t ci = c % SGEN_VL_PROGS[prog].nchords;
                /* Check all 4 target pitch classes are represented in the voicing */
                for (v = 0u; v < 4u; v++) {
                    uint8_t n = sgen_vl_chords[c][v];
                    uint32_t target_pc = (root + SGEN_VL_PROGS[prog].pc[ci][v]) % 12u;
                    int found = 0;
                    uint32_t k;
                    if (n > 127u) bounds_ok = 0;
                    for (k = 0u; k < 4u; k++) {
                        if ((sgen_vl_chords[c][k] % 12u) == target_pc) found = 1;
                    }
                    if (!found) chord_pcs_ok = 0;
                }
                if (c > 0u) {
                    int32_t l1 = 0;
                    for (v = 0u; v < 4u; v++) {
                        l1 += sgen_ma_abs((int32_t)sgen_vl_chords[c][v] - (int32_t)sgen_vl_chords[c - 1u][v]);
                    }
                    if (l1 > 7) {
                        printf("    [INFO] prog=%u root=%u chord %u->%u L1=%d\n", prog, root, c - 1u, c, l1);
                        l1_ok = 0;
                    }
                }
            }
        }
    }

    /* Also exercise vl_orn + vl_bass mode */
    {
        step_t buf[16];
        uint32_t act = 0u;
        trk[5].p[P_SLEN] = 16;
        trk[5].p[P_ROOT] = 0;
        sgen_ma.vl_prog = VL_PROG_IVI;
        sgen_ma.vl_orn = 60u;
        sgen_ma.vl_bass = 1u;
        sgen_run_voiceldr(&trk[5], buf, 16u);
        if (!verify_steps_bounded(buf, 16u, 0, &act)) bass_orn_ok = 0;
        /* Bass voice 0 must be chord root C (0) */
        if ((sgen_vl_chords[0][0] % 12u) != 0u) bass_orn_ok = 0;
    }

    check("VOICELDR L1 voice-leading distance <= 7 semitones across all 6 progressions", l1_ok);
    check("VOICELDR chord pitch-class completeness in every inversion", chord_pcs_ok);
    check("VOICELDR ornament & bass-root doubling mode valid", bass_orn_ok);
    check("VOICELDR MIDI bounds 0..127", bounds_ok);
}

/* ============================================================================
 * 7. Cross-Cutting: PREVIEW non-destructive, NTRK=8 PRINT TO STEP, Drum fallback
 * ============================================================================ */
static void test_cross_cutting(void)
{
    static const gen_fn_t GENS[6] = {
        sgen_run_tonnetz, sgen_run_lsys, sgen_run_tintin,
        sgen_run_sieves,  sgen_run_messiaen, sgen_run_voiceldr
    };
    static const char *const NAMES[6] = {
        "TONNETZ", "L-SYSTEM", "TINTIN", "SIEVES", "MESSIAEN", "VOICELDR"
    };
    uint32_t g, ti, i;
    int preview_nondestr_ok = 1, print_ntrk8_ok = 1, drum_ok = 1;

    printf("\n=== 7. CROSS-CUTTING (PREVIEW / NTRK=8 PRINT / DRUM FALLBACK) ===\n");
    reset_tracks();

    for (g = 0u; g < 6u; g++) {
        /* A. PREVIEW non-destructive check */
        step_t saved[NSTEP], prev_buf[32];
        uint32_t act = 0u;
        memset(trk[0].step, 0, sizeof trk[0].step);
        for (i = 0u; i < 16u; i++) {
            trk[0].step[i].time = ST_NOTE;
            trk[0].step[i].n = 1u;
            trk[0].step[i].note[0] = (uint8_t)(48u + i);
            trk[0].step[i].vel = 99u;
        }
        trk[0].p[P_SLEN] = 16;
        trk[0].eng_req = 0u;
        memcpy(saved, trk[0].step, sizeof saved);

        GENS[g](&trk[0], prev_buf, 16u);
        if (memcmp(trk[0].step, saved, sizeof saved) != 0) {
            printf("    [INFO] %s mutated t->step during PREVIEW!\n", NAMES[g]);
            preview_nondestr_ok = 0;
        }
        if (!verify_steps_bounded(prev_buf, 16u, 0, &act)) {
            printf("    [INFO] %s PREVIEW produced invalid/empty buffer!\n", NAMES[g]);
            preview_nondestr_ok = 0;
        }

        /* B. PRINT TO STEP across all tracks 0..NTRK-1 (NTRK = 8) */
        for (ti = 0u; ti < NTRK; ti++) {
            step_t zeros[NSTEP];
            memset(zeros, 0, sizeof zeros);
            memset(trk[ti].step, 0, sizeof trk[ti].step);
            trk[ti].eng_req = 0u;
            trk[ti].seq_active = 0u;
            trk[ti].p[P_SLEN] = 16;
            trk[ti].p[P_ROOT] = (int16_t)(ti % 12u);

            GENS[g](&trk[ti], (step_t *)0, 0u);
            if (!trk[ti].seq_active || memcmp(trk[ti].step, zeros, 16u * sizeof(step_t)) == 0 ||
                !verify_steps_bounded(trk[ti].step, 16u, 0, &act)) {
                printf("    [INFO] %s PRINT failed on track %u!\n", NAMES[g], ti);
                print_ntrk8_ok = 0;
            }
        }

        /* C. Drum track fallback (ENGI_DRUM) in both PREVIEW and PRINT */
        memset(trk[7].step, 0, sizeof trk[7].step);
        trk[7].eng_req = ENGI_DRUM;
        trk[7].p[P_SLEN] = 16;
        memcpy(saved, trk[7].step, sizeof saved);
        GENS[g](&trk[7], prev_buf, 16u);
        if (memcmp(trk[7].step, saved, sizeof saved) != 0 ||
            !verify_steps_bounded(prev_buf, 16u, 1, &act)) {
            printf("    [INFO] %s drum PREVIEW failed!\n", NAMES[g]);
            drum_ok = 0;
        }
        GENS[g](&trk[7], (step_t *)0, 0u);
        if (!trk[7].seq_active || !verify_steps_bounded(trk[7].step, 16u, 1, &act)) {
            printf("    [INFO] %s drum PRINT failed!\n", NAMES[g]);
            drum_ok = 0;
        }
    }

    check("NTRK == 8 macro sanity", NTRK == 8u);
    check("PREVIEW (dst_steps != NULL) non-destructive on all 6 sequencers", preview_nondestr_ok);
    check("PRINT TO STEP (dst_steps == NULL) mutates & activates tracks 0..7", print_ntrk8_ok);
    check("Drum track fallback (ENGI_DRUM) valid hits & bounds on all 6 sequencers", drum_ok);
}

int main(void)
{
    printf("=== Lote 3 GenLab Theory & Math Suite (6 Sequencers) ===\n");
    test_tonnetz();
    test_lsys();
    test_tintin();
    test_sieves();
    test_messiaen();
    test_voiceldr();
    test_cross_cutting();

    printf("\nSUMMARY: %d passed, %d failed\n", g_pass, g_fail);
    return g_fail ? 1 : 0;
}
