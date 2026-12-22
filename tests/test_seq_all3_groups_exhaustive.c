/* SPDX-License-Identifier: GPL-3.0-only
 * Batch 2 — Track 2C: Exhaustive 3-Group SEQ Test Suite
 *
 * Group 1 (STEP + MOD LNS + ARP + Spice/Dice):
 *   - 16-step and 64-step pattern playback & loop wrap
 *   - Step probability (0%, 50%, 100%)
 *   - Ratchets (x2, x3, x4) within step duration
 *   - Swing (even/odd step duration + delayed note-on timestamp)
 *   - MOD LNS 4-lane step advancement, divider, slew smoothing, and SMAT routing
 *   - ARP UP / DN / RND and SEQARP populated vs empty (STEP EMPTY -> HELD)
 *   - Spice & Dice scale-snapped pitch/velocity mutation and seed variation
 *
 * Group 2 (Tessera Generative — all 13 generators TS_ENG_TURING..TS_ENG_ANSWER):
 *   - Every TS_ENG_* (1..13) produces bounded 0..127 MIDI notes/hits and scale-valid melodic notes
 *   - TS_ENG_CHORD with ch_strum = 0, 25, 50, 100 ms staggers sample note-on timestamps
 *   - Stop / panic mid-playback & mid-strum leaves 0 stuck notes and 0 pending strum events
 *
 * Group 3 (GEN 1/2):
 *   - Turning knobs across GRIDS/MARBL/TB3PO/HARM updates preview without overwriting STEP
 *   - Leaving GEN restores real STEP; returning resumes preview audition
 *   - PRINT TO STEP copies cleanly into STEP, snapshots UNDO_PAT, and UNDO restores original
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
#define ST_PAYLOAD_MAX 3840u
#include "../firmware/src/project.c"
#include "../firmware/src/unleashed/fs1_ul.c"
#include "../firmware/bsp/chip/ota.c"
#include "../firmware/src/ota_hw.c"
#include "../firmware/src/editor.c"
#include "../firmware/src/master.c"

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

static void reset_env(void)
{
    uint32_t i;
    memset(&song, 0, sizeof song);
    memset(trk, 0, sizeof trk);
    memset(&ui, 0, sizeof ui);
    memset(&undo, 0, sizeof undo);
    memset(&ul_ext, 0, sizeof ul_ext);
    memset(ul_ins3, 0, sizeof ul_ins3);
    memset(ul_voc_cfg, 0, sizeof ul_voc_cfg);
    memset(ul_dual_cfg, 0, sizeof ul_dual_cfg);
    memset(ul_smat, 0, sizeof ul_smat);
    memset(ul_smat_out, 0, sizeof ul_smat_out);
    memset(ul_smat_has, 0, sizeof ul_smat_has);
    memset(ul_ar_cfg, 0, sizeof ul_ar_cfg);
    memset(ul_mseg_cfg, 0, sizeof ul_mseg_cfg);
    memset(ul_xyz_cfg, 0, sizeof ul_xyz_cfg);
    memset(ul_mlane_cfg, 0, sizeof ul_mlane_cfg);
    memset(ul_mlane_rt, 0, sizeof ul_mlane_rt);
    memset(ul_mlane_val, 0, sizeof ul_mlane_val);
    memset(ul_spice_cfg, 0, sizeof ul_spice_cfg);
    memset((void *)ul_spice_mod_off, 0, sizeof ul_spice_mod_off);
    memset(ul_preset_base, 0, sizeof ul_preset_base);
    memset(&favorites, 0, sizeof favorites);
    memset(&fs1, 0, sizeof fs1);
    memset(&ts_cfg, 0, sizeof ts_cfg);
    memset(&ts_rt, 0, sizeof ts_rt);
    memset(ts_run, 0, sizeof ts_run);
    memset(ts_bend, 0, sizeof ts_bend);
    memset(&ts_quad, 0, sizeof ts_quad);
    memset(&ul_arp_cfg, 0, sizeof ul_arp_cfg);
    memset(&ul_arp_rt, 0, sizeof ul_arp_rt);
    memset(sk_strum_q, 0, sizeof sk_strum_q);
    memset(sgen_prev_valid, 0, sizeof sgen_prev_valid);
    memset(sgen_prev_steps, 0, sizeof sgen_prev_steps);
    memset(&sgen, 0, sizeof sgen);
    sgen_prev_audition = 0u;
    sgen_prev_all = 0u;
    memset(trk_init_flag, 0, sizeof trk_init_flag);
    memset(trk_ext_lib, 0, sizeof trk_ext_lib);
    ul_master_pot_sync = -1;
    master_sync_adc = -1;
    master_knob = 768 * 16;
    song.master_q12 = 2048;
    fm1_ms = 1000u;
    host_adc_master = 512;
    vage = 0u;

    panel_init();
    palette_apply();
    for (i = 0u; i < G_COUNT; i++)
        song.g[i] = GP[i].def;
    fm6_init();
    undo_depth++;
    for (i = 0u; i < NTRK; i++) {
        track_defaults(&trk[i]);
        set_engine_of(&trk[i], TRK_DEF[i][0]);
        apply_preset_to(&trk[i], TRK_DEF[i][1]);
        trk[i].engine = trk[i].eng_req;
        eng_mem_claim(&trk[i]);
    }
    undo_depth--;
    song.sel = 0u;
    song.g[G_BPM] = 120;
    song.g[G_SWING] = 0;
    ui.home = 1u;
    ui.force = 1u;
    ul_lay.host_w = 480u;
    ul_lay.host_h = 360u;
    ul_lay_sync();
    events_block(CTL);
}

static int32_t find_page_by_graph(uint32_t gr)
{
    uint32_t i;
    for (i = 0u; i < NELEM(PAGES); i++)
        if (PAGES[i].graph == gr)
            return (int32_t)i;
    return -1;
}

static uint32_t collect_seq_ons(track_t *t, uint32_t blocks, uint8_t *notes, uint32_t *sample_at, uint32_t max_out)
{
    uint32_t b, i, n = 0u;
    for (b = 0u; b < blocks; b++) {
        uint32_t v0 = vage;
        seq_tick(t, CTL);
        for (; v0 < vage; v0++) {
            for (i = 0u; i < NVOICE; i++) {
                if (t->v[i].age == v0 + 1u && n < max_out) {
                    if (notes) notes[n] = t->v[i].note;
                    if (sample_at) sample_at[n] = b * CTL;
                    n++;
                }
            }
        }
    }
    return n;
}

static uint32_t count_active_voices(const track_t *t)
{
    uint32_t i, c = 0u;
    for (i = 0u; i < NVOICE; i++)
        if (t->v[i].active) c++;
    return c;
}

static uint32_t count_gated_voices(const track_t *t)
{
    uint32_t i, c = 0u;
    for (i = 0u; i < NVOICE; i++)
        if (t->v[i].active && t->v[i].gate) c++;
    return c;
}

static int note_in_scale(const track_t *t, uint8_t note)
{
    uint32_t mask = scale_mask(t);
    int32_t root = (int32_t)t->p[P_ROOT] + t->p[P_TRANS];
    int32_t pc = (((int32_t)note - root) % 12 + 12) % 12;
    return ((mask >> (uint32_t)pc) & 1u) != 0u;
}

/* ============================================================================
 * GROUP 1: STEP + MOD LNS + ARP + Spice/Dice
 * ============================================================================ */
static void test_group1_step_modlns_arp_spice(void)
{
    printf("\n[GROUP 1] STEP + MOD LNS + ARP + Spice/Dice...\n");

    /* 1A. 16-step and 64-step pattern playback */
    {
        track_t *t = &trk[0];
        uint8_t notes[64];
        uint32_t n, period, blocks;
        reset_env();
        track_defaults_steps(t);
        t->p[P_SLEN] = 16;
        t->p[P_SDIV] = 2; /* 1/16 */
        t->p[P_SGATE] = 64;
        t->p[P_SSWING] = 0;
        t->p[P_VOICE] = V_POLY;
        t->step[0]  = (step_t){{60}, 1, ST_NOTE, 0, 0};
        t->step[4]  = (step_t){{62}, 1, ST_NOTE, 0, 0};
        t->step[8]  = (step_t){{64}, 1, ST_NOTE, 0, 0};
        t->step[12] = (step_t){{65}, 1, ST_NOTE, 0, 0};

        period = div_samples(2);
        blocks = (32u * period) / CTL;
        seq_start();
        n = collect_seq_ons(t, blocks, notes, NULL, 64u);
        seq_stop();
        check("16-step playback fires exact 2 loops [60,62,64,65,60,62,64,65]",
              n == 8u &&
              notes[0] == 60u && notes[1] == 62u && notes[2] == 64u && notes[3] == 65u &&
              notes[4] == 60u && notes[5] == 62u && notes[6] == 64u && notes[7] == 65u);

        /* 64-step playback */
        reset_env();
        track_defaults_steps(t);
        t->p[P_SLEN] = 64;
        t->p[P_SDIV] = 2;
        t->p[P_SGATE] = 64;
        t->p[P_SSWING] = 0;
        t->p[P_VOICE] = V_POLY;
        t->step[0]  = (step_t){{48}, 1, ST_NOTE, 0, 0};
        t->step[16] = (step_t){{55}, 1, ST_NOTE, 0, 0};
        t->step[32] = (step_t){{60}, 1, ST_NOTE, 0, 0};
        t->step[48] = (step_t){{67}, 1, ST_NOTE, 0, 0};
        t->step[63] = (step_t){{72}, 1, ST_NOTE, 0, 0};

        blocks = (65u * period) / CTL;
        seq_start();
        n = collect_seq_ons(t, blocks, notes, NULL, 64u);
        seq_stop();
        check("64-step playback plays step 63 and wraps cleanly to step 0",
              n == 6u &&
              notes[0] == 48u && notes[1] == 55u && notes[2] == 60u &&
              notes[3] == 67u && notes[4] == 72u && notes[5] == 48u);
    }

    /* 1B. Step probability (0%, 50%, 100%) */
    {
        track_t *t = &trk[0];
        uint8_t notes[512];
        uint32_t n, i, c0 = 0u, c1 = 0u, c2 = 0u, period, blocks;
        reset_env();
        track_defaults_steps(t);
        t->p[P_SLEN] = 4;
        t->p[P_SDIV] = 2;
        t->p[P_SGATE] = 48;
        t->p[P_VOICE] = V_POLY;
        t->step[0] = (step_t){{60}, 1, ST_NOTE, 0, 0}; step_set_chance_v(&t->step[0], 100u);
        t->step[1] = (step_t){{62}, 1, ST_NOTE, 0, 0}; step_set_chance_v(&t->step[1], 0u);
        t->step[2] = (step_t){{64}, 1, ST_NOTE, 0, 0}; step_set_chance_v(&t->step[2], 50u);

        period = div_samples(2);
        blocks = (64u * 4u * period - period / 2u) / CTL;
        seq_start();
        n = collect_seq_ons(t, blocks, notes, NULL, 512u);
        seq_stop();
        for (i = 0u; i < n; i++) {
            if (notes[i] == 60u) c0++;
            else if (notes[i] == 62u) c1++;
            else if (notes[i] == 64u) c2++;
        }
        check("Step probability: 100% plays all 64, 0% plays 0, 50% plays ~32",
              c0 == 64u && c1 == 0u && c2 >= 12u && c2 <= 52u);
    }

    /* 1C. Ratchets (x2, x3, x4) */
    {
        track_t *t = &trk[0];
        uint8_t notes[32];
        uint32_t n, period, blocks;
        reset_env();
        track_defaults_steps(t);
        t->p[P_SLEN] = 4;
        t->p[P_SDIV] = 2;
        t->p[P_SGATE] = 64;
        t->p[P_VOICE] = V_POLY;
        t->step[0] = (step_t){{60}, 1, ST_NOTE, 0, 0};
        step_set_ratchet(&t->step[0], 4u);
        t->step[1] = (step_t){{64}, 1, ST_NOTE, 0, 0};
        step_set_ratchet(&t->step[1], 3u);

        period = div_samples(2);
        blocks = (2u * period - CTL) / CTL;
        seq_start();
        n = collect_seq_ons(t, blocks, notes, NULL, 32u);
        seq_stop();
        check("Ratchets: step 0 x4 + step 1 x3 emit 7 total triggers [4x60, 3x64]",
              n == 7u &&
              notes[0] == 60u && notes[1] == 60u && notes[2] == 60u && notes[3] == 60u &&
              notes[4] == 64u && notes[5] == 64u && notes[6] == 64u);
    }

    /* 1D. Swing */
    {
        track_t *t = &trk[0];
        uint8_t notes[16];
        uint32_t samp_unswung[16], samp_swung[16], period, blocks, n0, n1;
        reset_env();
        track_defaults_steps(t);
        t->p[P_SLEN] = 4;
        t->p[P_SDIV] = 2;
        t->p[P_SGATE] = 64;
        t->p[P_SSWING] = 0;
        t->step[0] = (step_t){{60}, 1, ST_NOTE, 0, 0};
        t->step[1] = (step_t){{62}, 1, ST_NOTE, 0, 0};
        period = div_samples(2);
        blocks = (3u * period) / CTL;
        seq_start();
        n0 = collect_seq_ons(t, blocks, notes, samp_unswung, 16u);
        seq_stop();

        t->p[P_SSWING] = 50;
        seq_start();
        n1 = collect_seq_ons(t, blocks, notes, samp_swung, 16u);
        seq_stop();

        check("Swing: step_samples(0) > period > step_samples(1) & sum == 2*period",
              step_samples(t, period, 0u) > period &&
              step_samples(t, period, 1u) < period &&
              step_samples(t, period, 0u) + step_samples(t, period, 1u) == 2u * period);
        check("Swing: odd step note-on occurs later than unswung step 1",
              n0 >= 2u && n1 >= 2u && samp_swung[0] == samp_unswung[0] && samp_swung[1] > samp_unswung[1]);
    }

    /* 1E. MOD LNS 4-lane modulation + SMAT routing */
    {
        track_t *t = &trk[0];
        int32_t vals[4], prev_slew = 0;
        uint32_t period, b, k;
        reset_env();
        track_defaults_steps(t);
        t->p[P_SLEN] = 4;
        t->p[P_SDIV] = 2;
        ul_mlane_cfg[0].len[0] = 4u;
        ul_mlane_cfg[0].div[0] = 1u;
        ul_mlane_cfg[0].smooth[0] = 0u;
        ul_mlane_val[0][0][0] = 0;
        ul_mlane_val[0][0][1] = 50;
        ul_mlane_val[0][0][2] = 100;
        ul_mlane_val[0][0][3] = -50;

        ul_mlane_cfg[0].len[1] = 4u;
        ul_mlane_cfg[0].div[1] = 2u;
        ul_mlane_cfg[0].smooth[1] = 40u;
        ul_mlane_val[0][1][0] = 0;
        ul_mlane_val[0][1][1] = 100;

        ul_smat[0][0].src = SM_SRC_ML1;
        ul_smat[0][0].dst = SM_DST_CUT;
        ul_smat[0][0].amt = 80;
        ul_smat[0][0].curve = SM_CRV_LIN;
        ul_smat[0][0].pol = SM_POL_BI;
        ul_smat_refresh_flags(0u);

        period = div_samples(2);
        seq_start();
        for (k = 0u; k < 4u; k++) {
            uint32_t target_idx = k;
            if (k == 0u) {
                seq_tick(t, CTL);
                ul_mlane_block_tick(0u);
            } else {
                for (b = 0u; b < (period / CTL) + 4u && t->seq_idx != target_idx; b++) {
                    seq_tick(t, CTL);
                    ul_mlane_block_tick(0u);
                }
            }
            vals[k] = ul_mlane_val_of(0u, 0u);
        }
        ul_smat_block_begin(t, 0u);
        int32_t sm_out_s3 = ul_smat_out[0][0];
        prev_slew = ul_mlane_val_of(0u, 1u);
        seq_stop();

        check("MOD LNS lane 0 steps cleanly across [0, 50%, 100%, -50%]",
              vals[0] == 0 && vals[1] > 15000 && vals[2] == 32767 && vals[3] < -15000);
        check("MOD LNS lane 1 divider=2 + slew=40 interpolates smoothly toward target",
              prev_slew > 0 && prev_slew < 32767);
        check("MOD LNS SM_SRC_ML1 drives SMAT slot output non-zero",
              sm_out_s3 < -10000);
    }

    /* 1F. ARP UP / DN / RND + SEQARP populated vs empty */
    {
        track_t *t = &trk[0];
        uint32_t period, b, i;
        uint8_t up_notes[8], dn_notes[8], rnd_notes[24];
        uint32_t up_n = 0u, dn_n = 0u, rnd_n = 0u;

        /* ARP UP & DN */
        reset_env();
        t->p[P_AMODE] = AM_UP;
        t->p[P_ARATE] = 2; /* 1/16 */
        t->p[P_AOCT] = 1;
        t->p[P_AGATE] = 64;
        t->p[P_APROB] = 127;
        t->nheld = 3u;
        t->held[0] = 60u; t->held[1] = 64u; t->held[2] = 67u;
        period = div_samples(2);
        for (i = 0u; i < 6u; i++) {
            t->arp_pos = 0xFFFFFFFu;
            arp_tick(t, CTL);
            up_notes[up_n++] = t->arp_note;
        }
        check("ARP UP cycles held chord notes ascending",
              up_notes[0] == 64u && up_notes[1] == 67u && up_notes[2] == 60u &&
              up_notes[3] == 64u && up_notes[4] == 67u && up_notes[5] == 60u);

        t->p[P_AMODE] = AM_DN;
        t->arp_idx = 0u;
        for (i = 0u; i < 6u; i++) {
            t->arp_pos = 0xFFFFFFFu;
            arp_tick(t, CTL);
            dn_notes[dn_n++] = t->arp_note;
        }
        check("ARP DN cycles held chord notes descending",
              dn_notes[0] == 64u && dn_notes[1] == 60u && dn_notes[2] == 67u &&
              dn_notes[3] == 64u && dn_notes[4] == 60u && dn_notes[5] == 67u);

        t->p[P_AMODE] = AM_RND;
        t->arp_idx = 0u;
        int all_valid = 1;
        uint32_t seen_mask = 0u;
        for (i = 0u; i < 24u; i++) {
            t->arp_pos = 0xFFFFFFFu;
            arp_tick(t, CTL);
            rnd_notes[rnd_n++] = t->arp_note;
            if (t->arp_note == 60u) seen_mask |= 1u;
            else if (t->arp_note == 64u) seen_mask |= 2u;
            else if (t->arp_note == 67u) seen_mask |= 4u;
            else all_valid = 0;
        }
        check("ARP RND picks only from held notes with variation",
              all_valid && (seen_mask == 7u || seen_mask == 3u || seen_mask == 5u || seen_mask == 6u));

        /* SEQARP empty STEP -> HELD */
        reset_env();
        memset(t->step, 0, sizeof t->step);
        t->p[P_AMODE] = AM_SEQARP;
        t->p[P_AOCT] = 1;
        t->p[P_APROB] = 127;
        ul_arp_cfg[0].pat_src = 0u;
        ul_arp_cfg[0].step_off = 0;
        {
            uint32_t list[3] = {60u, 64u, 67u};
            uint8_t out_empty[3];
            for (i = 0u; i < 3u; i++) {
                t->arp_idx = (uint16_t)i;
                ul_arp_seq_fire(t, list, 3u, 3u, period);
                out_empty[i] = t->arp_note;
            }
            check("SEQARP empty STEP arpeggiates held notes [60,64,67] (no phantom motif)",
                  out_empty[0] == 60u && out_empty[1] == 64u && out_empty[2] == 67u);
        }

        /* SEQARP populated STEP -> transposed by held key */
        reset_env();
        memset(t->step, 0, sizeof t->step);
        t->p[P_SLEN] = 4;
        t->p[P_AMODE] = AM_SEQARP;
        t->p[P_AOCT] = 1;
        t->p[P_APROB] = 127;
        t->step[0] = (step_t){{48}, 1, ST_NOTE, 0, 0};
        t->step[1] = (step_t){{55}, 1, ST_NOTE, 0, 0};
        t->step[2] = (step_t){{51}, 1, ST_NOTE, 0, 0};
        t->step[3] = (step_t){{58}, 1, ST_NOTE, 0, 0};
        ul_arp_cfg[0].pat_src = 0u;
        ul_arp_cfg[0].root_mode = ARPR_LOW;
        {
            uint32_t list[1] = {60u}; /* +12 above 48 */
            uint8_t out_pop[4];
            for (i = 0u; i < 4u; i++) {
                t->arp_idx = (uint16_t)i;
                ul_arp_seq_fire(t, list, 1u, 1u, period);
                out_pop[i] = t->arp_note;
            }
            check("SEQARP populated STEP transposes pattern to held root [60,67,63,70]",
                  out_pop[0] == 60u && out_pop[1] == 67u && out_pop[2] == 63u && out_pop[3] == 70u);
        }
        (void)b;
    }

    /* 1G. Spice & Dice */
    {
        track_t *t = &trk[0];
        uint32_t i, n_s1 = 60u, v_s1 = 100u;
        int seed1_diff = 0, seeds_differ = 0, all_in_scale = 1, all_bounded = 1;
        reset_env();
        t->p[P_ROOT] = 0;  /* C */
        t->p[P_SCALE] = 2; /* Minor */
        ul_spice_cfg[0].spice = 0u;
        ul_spice_cfg[0].dice_seed = 42u;
        ul_spice_apply(0u, 0u, 0u, t, &n_s1, &v_s1);
        check("Spice=0 leaves note and velocity bit-exact untouched (60, 100)",
              n_s1 == 60u && v_s1 == 100u);

        ul_spice_cfg[0].spice = 85u;
        for (i = 0u; i < 16u; i++) {
            uint32_t na = 60u, va = 100u, nb = 60u, vb = 100u;
            ul_spice_cfg[0].dice_seed = 101u;
            ul_spice_apply(0u, i, 0u, t, &na, &va);
            ul_spice_cfg[0].dice_seed = 777u;
            ul_spice_apply(0u, i, 0u, t, &nb, &vb);
            if (na != 60u || va != 100u) seed1_diff = 1;
            if (na != nb || va != vb) seeds_differ = 1;
            if (na > 127u || nb > 127u || va < 15u || va > 127u || vb < 15u || vb > 127u)
                all_bounded = 0;
            if (!note_in_scale(t, (uint8_t)na) || !note_in_scale(t, (uint8_t)nb))
                all_in_scale = 0;
        }
        check("Spice=85 mutates notes/vel, stays bounded 0..127 & scale-valid, Dice seeds differ",
              seed1_diff && seeds_differ && all_bounded && all_in_scale);
    }
}

/* ============================================================================
 * GROUP 2: Tessera Generative (all 13 TS_ENG_* generators + Strum + Panic)
 * ============================================================================ */
static void test_group2_tessera_all13_strum_panic(void)
{
    uint32_t m;
    printf("\n[GROUP 2] Tessera Generative (all 13 generators + CHORD strum + Stop/Panic)...\n");

    /* 2A. All 13 generators TS_ENG_TURING (1) .. TS_ENG_ANSWER (13) */
    for (m = TS_ENG_TURING; m <= TS_ENG_ANSWER; m++) {
        track_t *t = &trk[0];
        ts_trk_cfg_t *c;
        uint32_t s, note_count = 0u, hit_count = 0u;
        int bounded_ok = 1, scale_ok = 1;
        char label[96];

        reset_env();
        t->p[P_ROOT] = 0;  /* C */
        t->p[P_SCALE] = 2; /* Minor */
        t->p[P_TRANS] = 0;
        c = &ts_cfg.trk[0];
        ts_ensure_defaults();
        c->mode = (uint8_t)m;
        c->lyr_mode = TS_LYR_OVR;
        c->seed = (uint16_t)(100u + m * 17u);
        c->micro_scl = 0u;
        c->tur_len = 8u; c->tur_prob = 35u; c->tur_span = 2u;
        c->euc_steps = 16u; c->euc_pulses = 7u; c->euc_rot = 0u;
        c->mkv_leap = 40u; c->mkv_dens = 85u; c->mkv_span = 2u;
        c->mrp_pos = 64u; c->mrp_a = 0u; c->mrp_b = 5u; c->mrp_span = 2u;
        c->grd_x = 64u; c->grd_y = 64u; c->grd_dens = 80u; c->grd_chaos = 20u; c->grd_toms = 24u;
        c->bnc_speed = 24u; c->bnc_angle = 35u; c->bnc_balls = 3u;
        c->awk_lena = 8u; c->awk_lenb = 5u; c->awk_prob = 90u;
        c->poly_div[0] = 3u; c->poly_div[1] = 5u; c->poly_pitch[0] = 0; c->poly_pitch[1] = 2; c->poly_span = 2u;
        c->qd_dir = 0u; c->qd_prob = 100u; c->qd_range = 0u;
        ts_quad.grid[0][0] = 0; ts_quad.grid[0][1] = 2; ts_quad.grid[0][2] = 4; ts_quad.grid[0][3] = 5;
        c->cs_y = 7u; c->cs_size = 5u; c->cs_dens = 90u; c->cs_len = 8u;
        c->sr_start = 1u; c->sr_intv = 1u; c->sr_loop = 8u;
        c->ch_prog = 0u; c->ch_bars = 1u; c->ch_hit = 2u; c->ch_oct = 0; c->ch_strum = 0u;
        c->an_mode = 0u; c->an_fade = 4u; c->an_vary = 0u; c->an_echo = 0u; c->an_shift = 0;
        ts_reset_track_seed(0u);

        if (m == TS_ENG_ANSWER) {
            ts_note_in(0u, 60u, 100u); /* C4 */
            ts_note_in(0u, 63u, 100u); /* Eb4 */
            ts_note_in(0u, 67u, 100u); /* G4 */
        }

        for (s = 0u; s < 64u; s++) {
            step_t out;
            uint32_t k;
            ts_gen_step(t, 0u, s, &out);
            if (out.time == ST_NOTE) {
                if (out.hit) hit_count++;
                for (k = 0u; k < out.n && k < 4u; k++) {
                    note_count++;
                    if (out.note[k] > 127u) bounded_ok = 0;
                    if (!note_in_scale(t, out.note[k])) scale_ok = 0;
                }
            }
        }

        if (m == TS_ENG_ATLAS) {
            /* ATLAS emits drum lane bitmask in out.hit; verify seq_play emits valid DRUM_LANE_NOTE */
            uint32_t ok_drum = (hit_count > 0u);
            for (uint32_t l = 0u; l < NLANE; l++)
                if (DRUM_LANE_NOTE[l] > 127u) bounded_ok = 0;
            snprintf(label, sizeof label, "TS_ENG_ATLAS (mode %u) emits valid drum hits (%u hits, 0..127)", m, hit_count);
            check(label, ok_drum && bounded_ok);
        } else {
            snprintf(label, sizeof label, "TS_ENG_* mode %2u emits scale-valid 0..127 notes (%u notes)", m, note_count);
            check(label, note_count > 0u && bounded_ok && scale_ok);
        }
    }

    /* 2B. TS_ENG_CHORD with ch_strum = 0, 25, 50, 100 ms */
    {
        static const uint32_t STRUMS[4] = {0u, 25u, 50u, 100u};
        uint32_t si;
        for (si = 0u; si < 4u; si++) {
            uint32_t ms = STRUMS[si];
            track_t *t = &trk[0];
            uint32_t t_act[3] = {0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu};
            uint32_t prev_c = 0u, samp, max_samp;
            char label[112];

            reset_env();
            song.sel = 0u;
            set_engine_of(t, 0u);
            t->p[P_VOICE] = V_POLY;
            t->p[P_SGATE] = 100;
            t->p[P_SLEN] = 16;
            ts_cfg.trk[0].mode = TS_ENG_CHORD;
            ts_cfg.trk[0].lyr_mode = TS_LYR_OVR;
            ts_cfg.trk[0].ch_prog = 0u;
            ts_cfg.trk[0].ch_hit = 1u;
            ts_cfg.trk[0].ch_oct = 0;
            ts_cfg.trk[0].ch_strum = (uint8_t)ms;
            ts_cfg.trk[0].ch_sdir = STRUM_DOWN;
            memset(t->v, 0, sizeof t->v);

            seq_play(t, 0u, div_samples(2));
            prev_c = count_active_voices(t);
            if (prev_c >= 1u) t_act[0] = 0u;
            if (prev_c >= 2u) t_act[1] = 0u;
            if (prev_c >= 3u) t_act[2] = 0u;

            max_samp = ms * 45u + 200u;
            for (samp = 1u; samp <= max_samp; samp++) {
                uint32_t c;
                sk_strum_tick(1u);
                c = count_active_voices(t);
                while (prev_c < c && prev_c < 3u) {
                    t_act[prev_c] = samp;
                    prev_c++;
                }
            }

            if (ms == 0u) {
                snprintf(label, sizeof label, "CHORD ch_strum=0ms triggers all 3 voices simultaneously at t=0");
                check(label, t_act[0] == 0u && t_act[1] == 0u && t_act[2] == 0u);
            } else {
                uint32_t expected_span = ms * 441u / 10u;
                snprintf(label, sizeof label, "CHORD ch_strum=%ums staggers timestamps (0 < %u < %u samp)",
                         ms, t_act[1], t_act[2]);
                check(label,
                      t_act[0] == 0u &&
                      t_act[1] > 0u && t_act[2] > t_act[1] &&
                      t_act[2] >= (expected_span * 8u) / 10u &&
                      t_act[2] <= (expected_span * 12u) / 10u + 16u);
            }
        }
    }

    /* 2C. Stop / Panic leaves 0 stuck notes and 0 pending strum events */
    {
        track_t *t = &trk[0];
        uint32_t i, pending_strum = 0u;
        reset_env();
        set_engine_of(t, 0u);
        t->p[P_VOICE] = V_POLY;
        t->p[P_SGATE] = 100;
        t->p[P_SLEN] = 16;
        ts_cfg.trk[0].mode = TS_ENG_CHORD;
        ts_cfg.trk[0].lyr_mode = TS_LYR_OVR;
        ts_cfg.trk[0].ch_hit = 2u;
        ts_cfg.trk[0].ch_strum = 100u;
        ts_cfg.trk[0].ch_sdir = STRUM_DOWN;

        seq_start();
        seq_tick(t, CTL); /* fires step 0 chord with 100ms pending strum */
        uint32_t before_gated = count_gated_voices(t);
        seq_stop();
        panic_req = (1u << NTRK) - 1u;
        events_block(CTL);
        /* Also advance enough audio frames for any releasing voices to decay if ENV release is short */
        t->p[P_REL] = 0;
        for (i = 0u; i < 32u; i++) {
            int32_t dummy[2 * CTL];
            mix_block(dummy, CTL);
        }
        for (i = 0u; i < SK_STRUM_Q; i++)
            if (sk_strum_q[i].active) pending_strum++;

        check("Stop/Panic mid-strum leaves 0 gated voices, 0 active notes, and 0 pending strum events",
              before_gated >= 1u &&
              count_gated_voices(t) == 0u &&
              t->seq_n == 0u &&
              pending_strum == 0u);
    }
}

/* ============================================================================
 * GROUP 3: GEN 1/2 (Non-Destructive Preview vs PRINT TO STEP + UNDO_PAT)
 * ============================================================================ */
static void test_group3_gen12_preview_print_undo(void)
{
    int32_t pg_g1, pg_g2;
    uint32_t mode_idx;
    step_t orig_steps[NSTEP];
    printf("\n[GROUP 3] GEN 1/2 (Non-destructive Preview + PRINT TO STEP + UNDO_PAT)...\n");

    reset_env();
    memset(trk[0].step, 0, sizeof trk[0].step);
    trk[0].step[0] = (step_t){{60}, 1, ST_NOTE, 0, 0};
    step_set_vel(&trk[0].step[0], 112u);
    trk[0].step[4] = (step_t){{67}, 1, ST_NOTE, 0, 0};
    step_set_vel(&trk[0].step[4], 104u);
    trk[0].p[P_SLEN] = 16;
    memcpy(orig_steps, trk[0].step, sizeof orig_steps);

    pg_g1 = find_page_by_graph(GR_GEN);
    pg_g2 = find_page_by_graph(GR_GEN2);
    check("GR_GEN and GR_GEN2 pages exist", pg_g1 >= 0 && pg_g2 >= 0);

    if (pg_g1 >= 0 && pg_g2 >= 0) {
        ui.home = 0u;
        ui.page = (uint8_t)pg_g1;
        page_entered();

        /* Cycle through all 4 GEN modes (GRIDS, MARBL, TB3PO, HARM) and tweak knobs on GEN1 & GEN2 */
        for (mode_idx = 0u; mode_idx < SGEN_N; mode_idx++) {
            sgen.mode = (uint8_t)mode_idx;
            sgenu_knob(0, 1u, 2); /* GEN1 knob 1 */
            sgenu_knob(0, 2u, 1); /* GEN1 knob 2 */
            sgenu_knob(0, 3u, 1); /* GEN1 knob 3 */
            sgenu_knob(1, 0u, 1); /* GEN2 knob 0 */
            sgenu_knob(1, 2u, 1); /* GEN2 REGEN */
        }

        check("Turning GEN 1/2 knobs across all 4 modes never overwrites trk[0].step",
              memcmp(trk[0].step, orig_steps, sizeof orig_steps) == 0);
        check("GEN preview buffer is populated and seq_eff_steps returns preview on GEN",
              sgen_prev_valid[0] == 1u && sgen_prev_audition == 1u &&
              seq_eff_steps(&trk[0]) == sgen_prev_steps[0]);

        /* Leaving GEN restores real STEP */
        go_home();
        check("Leaving GEN to HOME restores seq_eff_steps to real trk[0].step",
              seq_eff_steps(&trk[0]) == seq_steps(&trk[0]));

        /* Returning to GEN2 resumes preview audition */
        ui.home = 0u;
        ui.page = (uint8_t)pg_g2;
        page_entered();
        check("Returning to GEN2 resumes non-destructive preview audition",
              seq_eff_steps(&trk[0]) == sgen_prev_steps[0]);

        /* PRINT TO STEP commits cleanly and snapshots UNDO_PAT */
        {
            step_t committed_expected[NSTEP];
            memcpy(committed_expected, sgen_prev_steps[0], sizeof committed_expected);
            int printed = sgenu_print_to_step(&trk[0]);
            check("PRINT TO STEP copies preview into trk[0].step and snapshots UNDO_PAT",
                  printed == 1 &&
                  memcmp(trk[0].step, committed_expected, sizeof committed_expected) == 0 &&
                  undo.keep == 1u && (undo.what & UNDO_PAT) != 0u);
        }

        /* UNDO_PAT restores exact pre-PRINT pattern */
        undo_swap();
        check("UNDO after PRINT TO STEP restores exact original STEP pattern",
              memcmp(trk[0].step, orig_steps, sizeof orig_steps) == 0);
    }
}

/* ============================================================================
 * T2-A: 3-Group Contiguous Ordering, Tessera Pro Octaves/Params/Anim, GEN 3 & ED_CRV ns=2
 * ============================================================================ */
static uint8_t seq_wire[512];
static uint32_t seq_wire_n = 0u;
static uint32_t seq_send_crv_op(uint8_t op, const uint8_t *args, uint32_t nargs)
{
    uint32_t i;
    seq_wire_n = 0u;
    ota_frame_done();
    sysex_byte(0xF0u);
    sysex_byte(ED_HDR0);
    sysex_byte(ED_HDR1);
    sysex_byte(ED_HDR2);
    sysex_byte(ED_CRV);
    sysex_byte(op);
    for (i = 0u; i < nargs; i++) sysex_byte(args[i]);
    sysex_byte(0xF7u);
    ed_service();
    while (so_r != so_w) {
        uint32_t p = sx_out_q[so_r++ % SXQ], cin = p & 15u;
        uint32_t n = cin == 4u || cin == 7u ? 3u : cin == 6u ? 2u : 1u;
        for (i = 0u; i < n && seq_wire_n < sizeof seq_wire; i++)
            seq_wire[seq_wire_n++] = (uint8_t)(p >> (8u * (i + 1u)));
    }
    return seq_wire_n;
}

static void test_t2a_3group_tessera_pro_gen3(void)
{
    printf("\n[T2-A] 3-Group Ordering, Tessera Pro Octaves/Params/Anim, GEN 3 & ED_CRV ns=2...\n");

    /* 1. Exact 4-group contiguous ordering in FAM_SEQ */
    {
        static const char *const EXPECTED_SEQ_TITLES[28] = {
            /* G1:STEP (12) */
            "STEP", "PATTERN", "DETAIL", "PHRASES", "NOTES", "FEEL", "TAKE", "AUTOMATION", "MOD LNS", "SPICE", "CAPTURE", "CHNCE+TX",
            /* G2:TESSERA (9) */
            "SEQ MIX", "LIVE GEN", "GEN MOD", "EVOLVE", "TWEAK", "LOGIC", "FORM", "LENGTH", "TIMING",
            /* G3:GEN LAB (4) */
            "GEN", "GEN 2", "GEN 3", "GEN 4",
            /* G9:MIDI (3) */
            "MIDI LIB", "MIDI MIX", "MIDI>SEQ"
        };
        static const int EXPECTED_GROUPS[28] = {
            1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
            2, 2, 2, 2, 2, 2, 2, 2, 2,
            3, 3, 3, 3,
            4, 4, 4
        };
        uint32_t seq_idx[32], cnt = 0u, i;
        int order_ok = 1, grp_ok = 1, contiguous_ok = 1;
        int seen_grp = 0;

        for (i = 0u; i < NPAGES; i++) {
            if (PAGES[i].fam == FAM_SEQ) {
                int g = ul_seq_group(PAGES[i].graph);
                if (g < seen_grp) contiguous_ok = 0;
                seen_grp = g;
                if (cnt < 32u) seq_idx[cnt] = i;
                cnt++;
            }
        }
        if (cnt != 28u) order_ok = 0;
        for (i = 0u; i < cnt && i < 28u; i++) {
            const page_t *pg = &PAGES[seq_idx[i]];
            if (!str_eq(pg->title, EXPECTED_SEQ_TITLES[i])) order_ok = 0;
            if (ul_seq_group(pg->graph) != EXPECTED_GROUPS[i]) grp_ok = 0;
        }
        check("FAM_SEQ has exact 28 contiguous pages in 4 groups (12 STEP, 9 TESSERA, 4 GEN LAB, 3 MIDI)",
              order_ok && grp_ok && contiguous_ok);
        check("Group tag labels match G1:STEP, G2:TESSERA, G3:GEN LAB, G9:MIDI",
              str_eq(ul_seq_group_tag(GR_ROLL), "G1:STEP") &&
              str_eq(ul_seq_group_tag(GR_PATS), "G1:STEP") &&
              str_eq(ul_seq_group_tag(GR_OPQ), "G1:STEP") &&
              str_eq(ul_seq_group_tag(GR_TS_MIX), "G2:TESSERA") &&
              str_eq(ul_seq_group_tag(GR_TS_GEN), "G2:TESSERA") &&
              str_eq(ul_seq_group_tag(GR_GEN3), "G3:GEN LAB") &&
              str_eq(ul_seq_group_tag(GR_GEN4), "G3:GEN LAB") &&
              str_eq(ul_seq_group_tag(GR_MIDI_LIB), "G9:MIDI") &&
              str_eq(ul_seq_group_tag(GR_MIDI_SEQ), "G9:MIDI"));
    }

    /* 2. Tessera Pro: base_oct (1..6) & oct_span (1..4) shift/bound all melodic Tessera engines + 0 stuck notes */
    {
        uint32_t m;
        int all_oct_ok = 1, all_span_ok = 1, zero_stuck = 1;
        for (m = TS_ENG_TURING; m <= TS_ENG_ANSWER; m++) {
            track_t *t = &trk[0];
            ts_trk_cfg_t *c = &ts_cfg.trk[0];
            uint32_t s;
            uint8_t min_lo = 255u, max_lo = 0u, min_hi = 255u, max_hi = 0u;
            uint8_t min_sp = 255u, max_sp = 0u;

            if (m == TS_ENG_ATLAS) continue; /* ATLAS is drum-lane hit generator */

            /* Pass A: base_oct = 2, oct_span = 1 (C2..B2 = 36..47) */
            reset_env();
            t->p[P_ROOT] = 0; t->p[P_SCALE] = 2; t->p[P_TRANS] = 0;
            ts_ensure_defaults();
            c->mode = (uint8_t)m; c->lyr_mode = TS_LYR_OVR;
            c->base_oct = 2u; c->oct_span = 1u;
            c->tur_span = 2u; c->mkv_span = 2u; c->mrp_span = 2u; c->poly_span = 2u;
            c->tur_len = 8u; c->tur_prob = 40u;
            c->euc_steps = 16u; c->euc_pulses = 9u;
            c->mkv_leap = 5u; c->mkv_dens = 95u;
            c->mrp_pos = 50u; c->mrp_a = 0u; c->mrp_b = 5u;
            c->bnc_speed = 24u; c->bnc_angle = 35u; c->bnc_balls = 3u;
            c->awk_lena = 8u; c->awk_lenb = 5u; c->awk_prob = 95u;
            c->poly_div[0] = 2u; c->poly_pitch[0] = 0; c->poly_pitch[1] = 2; c->poly_pitch[2] = 4; c->poly_pitch[3] = 7;
            c->qd_prob = 100u; c->qd_range = 0u;
            ts_quad.grid[0][0] = 0; ts_quad.grid[0][1] = 2; ts_quad.grid[0][2] = 4; ts_quad.grid[0][3] = 7;
            c->cs_y = 7u; c->cs_size = 6u; c->cs_dens = 95u; c->cs_len = 8u;
            c->sr_start = 0u; c->sr_intv = 2u; c->sr_loop = 8u;
            c->ch_prog = 0u; c->ch_bars = 1u; c->ch_hit = 2u; c->ch_oct = 0;
            c->an_mode = 0u; c->an_fade = 4u; c->an_vary = 0u;
            ts_reset_track_seed(0u);
            if (m == TS_ENG_ANSWER) { ts_note_in(0u, 60u, 100u); ts_note_in(0u, 63u, 100u); ts_note_in(0u, 67u, 100u); }
            for (s = 0u; s < 64u; s++) {
                step_t out;
                ts_gen_step(t, 0u, s, &out);
                if (out.time == ST_NOTE) {
                    for (uint32_t k = 0u; k < out.n; k++) {
                        if (out.note[k] < min_lo) min_lo = out.note[k];
                        if (out.note[k] > max_lo) max_lo = out.note[k];
                    }
                }
            }

            /* Pass B: base_oct = 5, oct_span = 1 (C5..B5 = 72..83) */
            c->base_oct = 5u; c->oct_span = 1u;
            ts_reset_track_seed(0u);
            if (m == TS_ENG_ANSWER) {
                ts_run[0].an_n = 0u; ts_run[0].an_playing = 0u; ts_run[0].an_wait_silence = 0u;
                ts_note_in(0u, 60u, 100u); ts_note_in(0u, 63u, 100u); ts_note_in(0u, 67u, 100u);
            }
            for (s = 0u; s < 64u; s++) {
                step_t out;
                ts_gen_step(t, 0u, s, &out);
                if (out.time == ST_NOTE) {
                    for (uint32_t k = 0u; k < out.n; k++) {
                        if (out.note[k] < min_hi) min_hi = out.note[k];
                        if (out.note[k] > max_hi) max_hi = out.note[k];
                    }
                }
            }
            if (!(min_lo >= 36u && max_lo <= 47u && min_hi >= 72u && max_hi <= 83u && min_hi > max_lo)) {
                printf("    [DEBUG oct] mode %u: lo=[%u..%u] hi=[%u..%u]\n", m, min_lo, max_lo, min_hi, max_hi);
                all_oct_ok = 0;
            }

            /* Pass C: base_oct = 3, oct_span = 3 (C3..B5 = 48..83) */
            c->base_oct = 3u; c->oct_span = 3u;
            ts_reset_track_seed(0u);
            for (s = 0u; s < 64u; s++) {
                step_t out;
                ts_gen_step(t, 0u, s, &out);
                if (out.time == ST_NOTE) {
                    for (uint32_t k = 0u; k < out.n; k++) {
                        if (out.note[k] < min_sp) min_sp = out.note[k];
                        if (out.note[k] > max_sp) max_sp = out.note[k];
                    }
                }
            }
            if (min_sp < 48u || max_sp > 83u) {
                printf("    [DEBUG span] mode %u: sp=[%u..%u]\n", m, min_sp, max_sp);
                all_span_ok = 0;
            }

            /* Verify stop/panic leaves 0 stuck notes */
            seq_start();
            seq_tick(t, CTL);
            seq_stop();
            panic_req = (1u << NTRK) - 1u;
            events_block(CTL);
            if (count_gated_voices(t) != 0u || t->seq_n != 0u) zero_stuck = 0;
        }
        check("Tessera Pro base_oct=2 vs 5 shifts & bounds all 12 melodic engines cleanly", all_oct_ok);
        check("Tessera Pro oct_span=3 bounds all engines within [48..83] & 0 stuck notes", all_span_ok && zero_stuck);
    }

    /* 3. Tessera Pro UI: no ROT/Y fallback on GR_TS_GEN2, sublayer OCT/SPAN exposed, and smooth ui.frame anim */
    {
        uint32_t m;
        int no_roty = 1;
        reset_env();
        ts_ensure_defaults();
        ts_ui_sublayer = 0u;
        for (m = TS_ENG_TURING; m < TS_ENG_COUNT; m++) {
            const char *lb = 0, *unit = 0;
            char val[16];
            int32_t ratio = 0;
            ts_cfg.trk[0].mode = (uint8_t)m;
            ts_ui_card(GR_TS_GEN2, 0u, &lb, val, &unit, &ratio);
            if (!lb || str_eq(lb, "ROT/Y")) no_roty = 0;
        }
        check("GR_TS_GEN2 Knob 0 exposes mode-specific parameter across all 13 Tessera engines (no ROT/Y fallback)",
              no_roty);

        ts_ui_sublayer = 1u;
        {
            const char *lb0 = 0, *lb1 = 0, *u = 0;
            char v0[16], v1[16];
            int32_t r0 = 0, r1 = 0;
            ts_ui_card(GR_TS_GEN, 0u, &lb0, v0, &u, &r0);
            ts_ui_card(GR_TS_GEN, 1u, &lb1, v1, &u, &r1);
            check("GR_TS_GEN sublayer exposes OCT & SPAN knobs",
                  lb0 && str_eq(lb0, "OCT") && lb1 && str_eq(lb1, "SPAN"));
        }
        ts_ui_sublayer = 0u;

        /* Smooth continuous animation signatures while playing */
        song.playing = 1u;
        ui.frame = 0u; ts_cfg.trk[0].mode = TS_ENG_BOUNCE;
        uint32_t s_b0 = ts_ui_sig(GR_TS_GEN);
        ui.frame = 4u;
        uint32_t s_b1 = ts_ui_sig(GR_TS_GEN);
        ui.frame = 0u; ts_cfg.trk[0].mode = TS_ENG_CONSTEL;
        uint32_t s_c0 = ts_ui_sig(GR_TS_GEN);
        ui.frame = 4u;
        uint32_t s_c1 = ts_ui_sig(GR_TS_GEN);
        ui.frame = 0u; ts_cfg.trk[0].mode = TS_ENG_QUAD;
        uint32_t s_q0 = ts_ui_sig(GR_TS_GEN);
        ui.frame = 4u;
        uint32_t s_q1 = ts_ui_sig(GR_TS_GEN);
        ui.frame = 0u;
        uint32_t s_cd0 = ts_ui_sig(GR_TS_CORDS);
        uint32_t s_ld0 = ts_ui_sig(GR_TS_LAND);
        ui.frame = 4u;
        uint32_t s_cd1 = ts_ui_sig(GR_TS_CORDS);
        uint32_t s_ld1 = ts_ui_sig(GR_TS_LAND);
        song.playing = 0u;
        check("ts_ui_sig animates smoothly via ui.frame/2 on BOUNCE/CONSTEL/QUAD/CORDS/LANDSCPE",
              s_b0 != s_b1 && s_c0 != s_c1 && s_q0 != s_q1 && s_cd0 != s_cd1 && s_ld0 != s_ld1);
    }

    /* 4. SGEN_HARM participates across all NTRK (including track 3 >= 3) */
    {
        step_t orig3[NSTEP];
        reset_env();
        for (uint32_t ti = 0u; ti < NTRK; ti++) {
            set_engine_of(&trk[ti], 0u); /* ensure melodic, non-drum */
            trk[ti].p[P_SLEN] = 16;
            memset(trk[ti].step, 0, sizeof trk[ti].step);
        }
        memcpy(orig3, trk[3].step, sizeof orig3);
        sgen_ensure_defaults();
        sgen.mode = SGEN_HARM;
        sgen.h_all = 1u;
        sgenu_build_preview(&trk[0]);
        uint32_t prev3_notes = 0u;
        for (uint32_t i = 0u; i < 16u; i++)
            if (sgen_prev_steps[3][i].time == ST_NOTE && sgen_prev_steps[3][i].n) prev3_notes++;
        check("SGEN_HARM generates non-destructive preview on Track 4 (ti=3) with NTRK=4",
              sgen_prev_valid[3] == 1u && prev3_notes > 0u &&
              memcmp(trk[3].step, orig3, sizeof orig3) == 0 &&
              seq_eff_steps(&trk[3]) == sgen_prev_steps[3]);
        sgenu_print_to_step(&trk[0]);
        uint32_t real3_notes = 0u;
        for (uint32_t i = 0u; i < 16u; i++)
            if (trk[3].step[i].time == ST_NOTE && trk[3].step[i].n) real3_notes++;
        check("SGEN_HARM PRINT TO STEP commits Track 4 (ti=3) steps cleanly", real3_notes == prev3_notes);
    }

    /* 5. GEN 3 Frontier Algorithms (SGEN_CA1D, SGEN_EUCMKV, SGEN_CNTRPT) non-destructive + PRINT + ED_CRV ns=2 */
    {
        static const uint8_t FMODES[3] = {SGEN_CA1D, SGEN_EUCMKV, SGEN_CNTRPT};
        int32_t pg_g3 = find_page_by_graph(GR_GEN3);
        step_t orig[NSTEP];
        check("GR_GEN3 page exists in FAM_SEQ", pg_g3 >= 0);

        reset_env();
        trk[0].p[P_ROOT] = 0; trk[0].p[P_SCALE] = 2; trk[0].p[P_SLEN] = 16;
        memset(trk[0].step, 0, sizeof trk[0].step);
        trk[0].step[0] = (step_t){{60}, 1, ST_NOTE, 0, 0};
        step_set_vel(&trk[0].step[0], 100u);
        memcpy(orig, trk[0].step, sizeof orig);

        ui.home = 0u;
        ui.page = (uint8_t)pg_g3;
        page_entered();

        for (uint32_t fi = 0u; fi < 3u; fi++) {
            sgen.mode = FMODES[fi];
            sgenu_knob(2, 1u, 1);
            sgenu_knob(2, 2u, 2);
            sgenu_knob(2, 3u, 1);
            uint32_t cnt = 0u;
            int valid_scale = 1;
            for (uint32_t i = 0u; i < 16u; i++) {
                const step_t *st = &sgen_prev_steps[0][i];
                if (st->time == ST_NOTE && st->n) {
                    cnt++;
                    for (uint32_t k = 0u; k < st->n; k++) {
                        if (st->note[k] > 127u || !note_in_scale(&trk[0], st->note[k])) valid_scale = 0;
                    }
                }
            }
            check(fi == 0u ? "SGEN_CA1D preview non-destructive, populated & scale-valid" :
                  fi == 1u ? "SGEN_EUCMKV preview non-destructive, populated & scale-valid" :
                             "SGEN_CNTRPT preview non-destructive, populated & scale-valid",
                  cnt > 0u && valid_scale && memcmp(trk[0].step, orig, sizeof orig) == 0 &&
                  seq_eff_steps(&trk[0]) == sgen_prev_steps[0]);
        }

        /* ED_CRV op 87 ns=2 query + octave set + GEN 3 preview + PRINT TO STEP */
        uint8_t a[16];
        uint32_t wn;
        a[0] = 2u; a[1] = 0u;
        wn = seq_send_crv_op(87u, a, 2u);
        check("ED_CRV op 87 ns=2 sub=0 reports active SEQ group 3 (GEN LAB)",
              wn >= 14u && seq_wire[5] == 87u && seq_wire[6] == 2u && seq_wire[8] == 0u && seq_wire[9] == 3u);

        a[0] = 2u; a[1] = 1u; a[2] = 0u; a[3] = 3u; a[4] = 4u;
        wn = seq_send_crv_op(87u, a, 5u);
        check("ED_CRV op 87 ns=2 sub=1 sets Tessera base_oct=3 oct_span=4",
              wn >= 12u && seq_wire[8] == 0u && ts_cfg.trk[0].base_oct == 3u && ts_cfg.trk[0].oct_span == 4u);

        a[0] = 2u; a[1] = 2u; a[2] = 0u; a[3] = SGEN_CA1D; a[4] = 2u; a[5] = 85u; a[6] = 2u; a[7] = 7u;
        wn = seq_send_crv_op(87u, a, 8u);
        check("ED_CRV op 87 ns=2 sub=2 triggers GEN 3 CA1D preview without overwriting STEP",
              wn >= 12u && seq_wire[8] == 0u && sgen.mode == SGEN_CA1D && sgen.ca_rule == 2u &&
              sgen_prev_valid[0] == 1u && memcmp(trk[0].step, orig, sizeof orig) == 0);

        step_t expected[NSTEP];
        memcpy(expected, sgen_prev_steps[0], sizeof expected);
        a[0] = 2u; a[1] = 3u; a[2] = 0u;
        wn = seq_send_crv_op(87u, a, 3u);
        check("ED_CRV op 87 ns=2 sub=3 triggers PRINT TO STEP and snapshots UNDO_PAT",
              wn >= 11u && seq_wire[8] == 0u && seq_wire[10] > 0u &&
              memcmp(trk[0].step, expected, sizeof expected) == 0 &&
              undo.keep == 1u && (undo.what & UNDO_PAT) != 0u);

        undo_swap();
        check("UNDO after ED_CRV GEN 3 PRINT restores original STEP pattern",
              memcmp(trk[0].step, orig, sizeof orig) == 0);
    }

    /* 6. Lote 4 18-Engine G3:GEN LAB Matrix (All 18 SGEN_* + GR_GEN4 + ED_CRV ns=2 sub=4/5/6) */
    {
        int32_t pg_g4 = find_page_by_graph(GR_GEN4);
        step_t orig[NSTEP];
        int all_18_ok = 1;
        uint32_t m;
        check("GR_GEN4 page exists in FAM_SEQ Group 3",
              pg_g4 >= 0 && ul_seq_group(GR_GEN4) == 3 && SGEN_N == 18u);

        reset_env();
        for (uint32_t ti = 0u; ti < NTRK; ti++) {
            set_engine_of(&trk[ti], 0u);
            trk[ti].p[P_ROOT] = 0; trk[ti].p[P_SCALE] = 1; trk[ti].p[P_SLEN] = 16;
            memset(trk[ti].step, 0, sizeof trk[ti].step);
        }
        trk[0].step[0] = (step_t){{60}, 1, ST_NOTE, 0, 0};
        step_set_vel(&trk[0].step[0], 100u);
        memcpy(orig, trk[0].step, sizeof orig);

        ui.home = 0u;
        ui.page = (uint8_t)pg_g4;
        page_entered();
        check("sgen_prev_audition activates cleanly on GR_GEN4", sgen_prev_audition == 1u);

        for (m = 0u; m < SGEN_N; m++) {
            uint32_t cnt = 0u;
            int valid = 1;
            sgen.mode = (uint8_t)m;
            sgenu_build_preview(&trk[0]);
            for (uint32_t i = 0u; i < 16u; i++) {
                const step_t *st = &sgen_prev_steps[0][i];
                if (st->time == ST_NOTE) {
                    if (st->n == 0u || st->vel == 0u || st->vel > 127u) valid = 0;
                    for (uint32_t k = 0u; k < st->n; k++) {
                        if (st->note[k] > 127u) valid = 0;
                    }
                    cnt++;
                }
            }
            if (cnt == 0u || !valid || memcmp(trk[0].step, orig, sizeof orig) != 0)
                all_18_ok = 0;
        }
        check("All 18 G3:GEN LAB modes render non-destructive preview on Track 0", all_18_ok);

        /* Drum track fallback across all 11 new Lote 3/4 modes */
        int drum_11_ok = 1;
        set_engine_of(&trk[7], ENGI_DRUM);
        trk[7].p[P_SLEN] = 16;
        for (m = SGEN_TONNETZ; m < SGEN_N; m++) {
            uint32_t hits = 0u;
            sgen.mode = (uint8_t)m;
            sgenu_build_preview(&trk[7]);
            for (uint32_t i = 0u; i < 16u; i++) {
                const step_t *st = &sgen_prev_steps[7][i];
                if (st->time == ST_NOTE && st->hit) hits++;
            }
            if (hits == 0u) drum_11_ok = 0;
        }
        check("All 11 Lote 3/4 GEN LAB modes support drum hits on Track 8 (ti=7)", drum_11_ok);

        /* ED_CRV op 87 ns=2 sub=4/5/6 interactive controls */
        uint8_t a[12];
        uint32_t wn;
        memset(sgen_l2d_grid, 0, sizeof sgen_l2d_grid);
        a[0] = 2u; a[1] = 4u; a[2] = 0u; a[3] = 0u; a[4] = 5u; a[5] = 6u; /* toggle (5,6) */
        wn = seq_send_crv_op(87u, a, 6u);
        check("ED_CRV ns=2 sub=4 toggles LIFE2D cell & sets custom flag",
              wn >= 11u && seq_wire[8] == 0u && sgen_l2d_custom == 1u && ((sgen_l2d_grid[6] >> 5) & 1u) == 1u);

        a[0] = 2u; a[1] = 5u; a[2] = 0u; a[3] = 0u; /* genetic evolve step */
        wn = seq_send_crv_op(87u, a, 4u);
        check("ED_CRV ns=2 sub=5 advances GENETIC generation",
              wn >= 12u && seq_wire[8] == 0u && sgen_ch.gn_gen >= 2u);

        a[0] = 2u; a[1] = 5u; a[2] = 0u; a[3] = 1u; a[4] = 3u; /* toggle lock bit 3 */
        wn = seq_send_crv_op(87u, a, 5u);
        check("ED_CRV ns=2 sub=5 act=1 toggles GENETIC step lock bit 3",
              wn >= 12u && seq_wire[8] == 0u && ((sgen_ch.gn_lock_mask >> 3) & 1u) == 1u);

        a[0] = 2u; a[1] = 6u; a[2] = 0u; a[3] = 0u; a[4] = 99u; a[5] = 12u; a[6] = 88u; /* BOIDS XYZ */
        wn = seq_send_crv_op(87u, a, 7u);
        check("ED_CRV ns=2 sub=6 steers BOIDS XYZ attractor cleanly",
              wn >= 11u && seq_wire[8] == 0u && sgen_sp.bd_attr_x == 99u && sgen_sp.bd_attr_y == 12u && sgen_sp.bd_attr_z == 88u);

        /* PRINT->STEP on Track 8 (ti=7) commits cleanly */
        sgen.mode = SGEN_VOICELDR;
        sgenu_build_preview(&trk[6]);
        sgenu_print_to_step(&trk[6]);
        uint32_t t6_notes = 0u;
        for (uint32_t i = 0u; i < 16u; i++) if (trk[6].step[i].time == ST_NOTE) t6_notes++;
        check("GEN LAB PRINT->STEP commits cleanly on Track 7 (ti=6 < NTRK=8)", t6_notes > 0u);
    }
}

static void test_v541_layer_rec_seq_zero_keys(void)
{
    uint32_t br = 0xFFFFFFFFu;
    ui.menu = 0; ui.confirm = 0; ui.uboot = 0;
    ui.layer = LAYER_REC; ui.ly = LAYER_REC; ui.ly_t0 = 1u | LY_OPEN;
    layer_masks();
    check("REC1a: LAYER_REC zero kb_mask hijack", kb_mask == 0u);
    check("REC1b: LAYER_REC zero keyboard LEDs", layer_leds(&br) == 0u && br == 0u);
    ui.layer = LAYER_SEQ; ui.ly = LAYER_SEQ; ui.ly_t0 = 1u | LY_OPEN;
    layer_masks();
    check("REC1c: LAYER_SEQ zero kb_mask hijack", kb_mask == 0u);
    br = 0xFFFFFFFFu;
    check("REC1d: LAYER_SEQ zero keyboard LEDs", layer_leds(&br) == 0u && br == 0u);
    ui.layer = 0; ui.ly = 0; ui.ly_t0 = 0;
}

int main(void)
{
    printf("=== Batch 2 Track 2C + T2-A: Exhaustive 3-Group SEQ Test Suite ===\n");
    test_group1_step_modlns_arp_spice();
    test_group2_tessera_all13_strum_panic();
    test_group3_gen12_preview_print_undo();
    test_t2a_3group_tessera_pro_gen3();
    test_v541_layer_rec_seq_zero_keys();
    printf("\nSUMMARY: %d passed, %d failed\n", g_pass, g_fail);
    return g_fail ? 1 : 0;
}
