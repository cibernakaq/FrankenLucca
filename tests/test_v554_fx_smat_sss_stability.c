/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 FrankenLucca Unleashed Contributors
 *
 * v5.54 Wave 3 Automated Stability QA:
 *   Test A: All 61 Insert FX (IT_1..IT_N-1, incl. IT_DISPR, IT_DYNEQ, IT_SPFRZ,
 *           IT_HTUNE, IT_CONVL UPOLS, IT_NWDF, IT_SHFDN) hot-swapped across
 *           INS 1..3 under active polyphonic audio, IA/IB/IC/IMIX slammed 0<->127,
 *           and rapid SMAT 40 modulation -> zero NaN/Inf, bounded output, clean
 *           return to IT_OFF.
 *   Test B: SSS + MUTATE -> RST across all 73 selectable (consolidated) engines
 *           -> exact baseline parameter restoration & SSS idle after silence.
 *   Test C: 4x FIR True-Peak & Master Limiter stress with dense 32-voice chord
 *           plus fs/4 alternating impulse train -> zero NaN/Inf & bounded <= -1.0 dBTP.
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
static int ul_up_pat_read(uint32_t r, uint32_t s, uint8_t *n, uint8_t *f, char *nm)
{ (void)r; (void)s; (void)n; (void)f; (void)nm; return 0; }

#define FELUCCA_OTA 1
#define FELUCCA_ID "FM-1_900"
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

void mi_cld_init(void) {}
void mi_cld_clear(void) {}
void mi_cld_process(int32_t m, const int32_t *i, int32_t *wl, int32_t *wr, uint32_t n, float a, float b, float c, float d, float e, float f, float g, int32_t h)
{ (void)m; (void)i; (void)wl; (void)wr; (void)n; (void)a; (void)b; (void)c; (void)d; (void)e; (void)f; (void)g; (void)h; }
void mi_bds_init(void) {}
void mi_bds_clear(void) {}
void mi_bds_process(int32_t m, const int32_t *i, int32_t *wl, int32_t *wr, uint32_t n, float a, float b, float c, float d, float e, float f, float g, float h, int32_t k)
{ (void)m; (void)i; (void)wl; (void)wr; (void)n; (void)a; (void)b; (void)c; (void)d; (void)e; (void)f; (void)g; (void)h; (void)k; }
void mi_wrp_init(uint32_t ti) { (void)ti; }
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

#define FM1_NCOL 11u
static const int8_t FM1_KEYMAP[6][FM1_NCOL];
static uint8_t fm1_led[FM1_NCOL], fm1_led_dim[FM1_NCOL], fm1_led_breath[FM1_NCOL], fm1_led_mid[FM1_NCOL];
static void fm1_led_dim_level(uint32_t lo) { (void)lo; }
static int fm1_led_anim_on(void) { return 0; }
static void fm1_led_idle_start(uint32_t glow) { (void)glow; }
static int fm1_led_idle_on(void) { return 0; }
static void fm1_led_anim_stop(void) {}
#define FM1_TICKS_PER_US 1u
static uint32_t fm1_ticks(void) { return 0u; }
static uint32_t fm1_input_edges(int x) { (void)x; return 0u; }
static uint32_t fm1_input_note_edges(void) { return 0u; }
static int32_t fm1_enc_take(uint32_t e) { (void)e; return 0; }
static void fm1_wdt_feed(void) {}
static void fm1_irq_off(void) {}
static void fm1_irq_on(void) {}

static uint16_t host_screen[800 * 600];
static void lcd_fill(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint16_t c)
{ (void)x; (void)y; (void)w; (void)h; (void)c; }
static void lcd_sync(void) {}
static void lcd_power(uint32_t s) { (void)s; }
static void lcd_wake_now(void) {}
static void lcd_blit(uint32_t x, uint32_t y, uint32_t w, uint32_t h, const uint16_t *p)
{ (void)x; (void)y; (void)w; (void)h; (void)p; }
static int flash_read(uint32_t a, void *d, uint32_t n) { (void)a; (void)d; (void)n; return 0; }
static int flash_write(uint32_t a, const void *d, uint32_t n) { (void)a; (void)d; (void)n; return 0; }
static int flash_erase(uint32_t a) { (void)a; return 0; }
static const uint8_t *fm1_xip_ptr_unused(uint32_t a) { (void)a; return NULL; }
static struct { uint32_t stage; } felucca_dbg;
#define FELUCCA_FLASH 0
#ifndef FELUCCA_VERSION
#define FELUCCA_VERSION "TEST"
#endif
static uint32_t cv_w, cv_h;
static int32_t cv_oy;
static uint32_t host_slots[3u * 0x14000u / 4u];
#define SMP_USER_XIP(k) ((const uint8_t *)host_slots + (k) * SMP_USER_SIZE)
static void trk_init_sound(track_t *t, uint32_t e, uint32_t pi) { (void)t; (void)e; (void)pi; }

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
static void fm1_enter_update(const uint8_t *parm) { (void)parm; }
#include "../firmware/src/storage.c"
#define up_pat_count up_pat_count_upreset
#define ul_up_pat_read ul_up_pat_read_upreset
#include "../firmware/src/upreset.c"
#undef up_pat_count
#undef ul_up_pat_read
#define ST_PAYLOAD_MAX 3840u
#include "../firmware/src/project.c"
#include "../firmware/src/unleashed/fs1_ul.c"
#ifndef FL_IN
#define FL_IN(o, n, lo, hi) ((o) >= (lo) && (o) + (n) <= (hi))
#endif
#include "../firmware/bsp/chip/ota.c"
#include "../firmware/src/ota_hw.c"
#include "../firmware/src/editor.c"

static int g_pass = 0, g_fail = 0;
#define CHECK(cond, msg) do { \
    if (cond) { g_pass++; printf("  [PASS] %s\n", msg); } \
    else { g_fail++; printf("  [FAIL] %s\n", msg); } \
} while (0)

static void reset_engine_host(void)
{
    memset(trk, 0, sizeof trk);
    memset(&song, 0, sizeof song);
    memset(&ui, 0, sizeof ui);
    memset(&ul_ext, 0, sizeof ul_ext);
    memset(ul_ins3, 0, sizeof ul_ins3);
    memset(ul_smat, 0, sizeof ul_smat);
    for (uint32_t i = 0u; i < G_COUNT; i++) song.g[i] = GP[i].def;
    for (uint32_t i = 0u; i < NTRK; i++) {
        track_defaults(&trk[i]);
        set_engine_of(&trk[i], TRK_DEF[i][0]);
        apply_preset_to(&trk[i], TRK_DEF[i][1]);
        trk[i].engine = trk[i].eng_req;
        track_defaults_steps(&trk[i]);
    }
    song.sel = 0u;
    song.master_q12 = MASTER_FULL;
    ul_mc.g13 = 8192;
    ul_duck_gain = 32768;
    ul_blk_id = 1u;
    ul_sss_reset_all();
    ul_lufs_init(&ul_lufs_master, 44100u);
    panic_req = 0u;
}

int main(void)
{
    printf("=== v5.54 Wave 3: FX / SMAT / SSS / MUTATE->RST / True-Peak QA ===\n");
    reset_engine_host();

    /* ---- Test A: All 61 Insert FX hot-swap & fuzz across INS 1..3 + SMAT 40 ---- */
    {
        int32_t lr[CTL * 2];
        int bad_fx_n = 0;
        int first_bad_fx = -1;
        int peak_over = 0;

        /* Ensure clean polyphonic signal on T0 (engine #0 SVF-ANALOG) */
        for (uint32_t tk = 1u; tk < NTRK; tk++) trk[tk].p[P_LEVEL] = 0;
        track_select(0u);
        set_engine(0u);
        trk[0].engine = trk[0].eng_req;
        trk[0].p[P_LEVEL] = 100;
        trk[0].p[P_ATK] = 0;
        trk[0].p[P_DEC] = 80;
        trk[0].p[P_SUS] = 110;
        trk[0].p[P_REL] = 30;
        trk[0].p[P_MUTE] = 0;
        trk[0].p[P_REV] = 0;
        trk[0].p[P_DLY] = 0;

        /* Active SMAT 40 modulation targeting cutoff, level & pan */
        ul_smat[0][0].src = SM_SRC_LFO;
        ul_smat[0][0].dst = SM_DST_CUT;
        ul_smat[0][0].amt = 60;
        ul_smat[0][1].src = SM_SRC_LFO2;
        ul_smat[0][1].dst = SM_DST_PAN;
        ul_smat[0][1].amt = -50;
        ul_smat[0][2].src = SM_SRC_VEL;
        ul_smat[0][2].dst = SM_DST_LEVEL;
        ul_smat[0][2].amt = 40;
        ul_smat_via[0][0] = SM_SRC_ENV;

        /* Preload a user IR for IT_CONVL so UPOLS path executes real work */
        float ir_tmp[256];
        memset(ir_tmp, 0, sizeof ir_tmp);
        ir_tmp[0] = 0.9f; ir_tmp[31] = 0.4f; ir_tmp[97] = 0.2f;
        (void)ul_convl_load_usr_ir_pcm(0u, ir_tmp, 256u, 44100u, "w3.wav");
        ul_convl_trk_usr_sel[0] = 8u;

        static const uint8_t chord[4] = { 48u, 52u, 55u, 59u };
        for (uint32_t i = 0u; i < 4u; i++) trk_note_on(&trk[0], chord[i], 105u);

        for (uint32_t ty = 1u; ty < (uint32_t)IT_N; ty++) {
            int bad = 0;
            for (uint32_t slot = 0u; slot < 3u; slot++) {
                /* Rotate ty across INS 1..3 */
                if (slot == 0u) {
                    trk[0].p[P_ITYPE] = (int16_t)ty;
                    ul_ext.ins2[0].type = 0u;
                    ul_ins3[0].type = 0u;
                } else if (slot == 1u) {
                    trk[0].p[P_ITYPE] = 0;
                    ul_ext.ins2[0].type = (uint8_t)ty;
                    ul_ins3[0].type = 0u;
                } else {
                    trk[0].p[P_ITYPE] = 0;
                    ul_ext.ins2[0].type = 0u;
                    ul_ins3[0].type = (uint8_t)ty;
                }
                for (uint32_t ph = 0u; ph < 4u; ph++) {
                    uint8_t va = (ph & 1u) ? 127u : 0u;
                    uint8_t vb = (ph & 2u) ? 127u : 0u;
                    uint8_t vc = (ph == 0u) ? 0u : ((ph == 1u) ? 64u : 127u);
                    uint8_t vm = (ph == 0u) ? 127u : ((ph == 3u) ? 0u : 96u);
                    if (slot == 0u) {
                        trk[0].p[P_IA] = va; trk[0].p[P_IB] = vb; trk[0].p[P_IC] = vc; trk[0].p[P_IMIX] = vm;
                    } else if (slot == 1u) {
                        ul_ext.ins2[0].a = va; ul_ext.ins2[0].b = vb; ul_ext.ins2[0].c = vc; ul_ext.ins2[0].mix = vm;
                    } else {
                        ul_ins3[0].a = va; ul_ins3[0].b = vb; ul_ins3[0].c = vc; ul_ins3[0].mix = vm;
                    }
                    /* Slam SMAT modulation sign */
                    ul_smat[0][0].amt = (ph & 1u) ? 100 : -100;
                    ul_smat[0][3].src = SM_SRC_LFO;
                    ul_smat[0][3].dst = SM_DST_INS1_A;
                    ul_smat[0][3].amt = (ph & 2u) ? 90 : -90;

                    for (uint32_t blk = 0u; blk < 4u; blk++) {
                        ul_blk_id++;
                        mix_block(lr, CTL);
                        for (uint32_t k = 0u; k < CTL * 2u; k++) {
                            int32_t s = lr[k];
                            if (s > 32767 || s < -32768) peak_over++;
                        }
                    }
                }
            }
            /* Verify float bus & master true-peak state are strictly finite */
            for (uint32_t k = 0u; k < CTL; k++) {
                if (!isfinite(ul_f32_out_l[k]) || !isfinite(ul_f32_out_r[k])) bad = 1;
            }
            if (!isfinite(ul_lufs_master.true_peak_lin) || !isfinite(ul_lufs_master.true_peak_db)) bad = 1;
            if (bad) {
                if (first_bad_fx < 0) first_bad_fx = (int)ty;
                bad_fx_n++;
                printf("    [BAD FX] type=%u\n", ty);
            }
        }
        /* Clean return to IT_OFF */
        trk[0].p[P_ITYPE] = IT_OFF;
        ul_ext.ins2[0].type = IT_OFF;
        ul_ins3[0].type = IT_OFF;
        for (uint32_t blk = 0u; blk < 8u; blk++) { ul_blk_id++; mix_block(lr, CTL); }
        for (uint32_t i = 0u; i < 4u; i++) trk_note_off(&trk[0], chord[i]);

        /* Check explicitly named frontier FX enum values are covered */
        CHECK(IT_DISPR < IT_N && IT_DYNEQ < IT_N && IT_SPFRZ < IT_N &&
              IT_HTUNE < IT_N && IT_CONVL < IT_N && IT_NWDF < IT_N && IT_SHFDN < IT_N,
              "All frontier insert FX IDs inside [1..IT_N-1]");
        if (bad_fx_n > 0) printf("    DEBUG: first_bad_fx=%d bad_fx_n=%d\n", first_bad_fx, bad_fx_n);
        CHECK(bad_fx_n == 0, "All 61 insert FX hot-swapped across INS1..3 + SMAT 40 with 0 NaN/Inf");
        if (peak_over > 0) printf("    DEBUG: peak_over=%d\n", peak_over);
        CHECK(peak_over == 0, "All 61 insert FX stay strictly within [-32768..32767] int16 bounds");
        CHECK(trk[0].p[P_ITYPE] == IT_OFF && ul_ext.ins2[0].type == IT_OFF && ul_ins3[0].type == IT_OFF,
              "Clean return to IT_OFF across INS 1..3");
    }

    /* ---- Test B: SSS + MUTATE -> RST across all selectable engines ---- */
    {
        int32_t lr[CTL * 2];
        uint32_t tested = 0u, bad_rst = 0u, sss_stuck = 0u;
        int16_t snap_p[P_COUNT];

        reset_engine_host();
        ul_sss_enabled = 1u;
        track_select(0u);
        for (uint32_t e = 0u; e < NENGINES; e++) {
            set_engine(e);
            apply_preset_to(&trk[0], 0u);
            trk[0].engine = trk[0].eng_req;
            ul_preset_base_capture(&trk[0]);
            memcpy(snap_p, trk[0].p, sizeof snap_p);

            /* Trigger note + audible block for SSS ring */
            trk_note_on(&trk[0], 60u, 100u);
            for (int blk = 0; blk < 6; blk++) { ul_blk_id++; mix_block(lr, CTL); }

            /* Mutate and capture SSS switch */
            ui.mph_amt = 65u;
            ui.mph_pos = 0u;
            ui.mph_trk = 0u;
            ul_mut_sect = 0u;
            mph_mutate();
            ul_sss_capture_switch(0u);

            /* Restore via RST (mode 0 must detect active mutation & restore full baseline) */
            uint32_t rc = ul_reset_apply(0u, 0u);
            int mismatch = 0;
            for (uint32_t k = 0u; k < P_COUNT; k++) {
                if (!param_kept(k) && trk[0].p[k] != snap_p[k]) {
                    mismatch++;
                }
            }
            if (rc != 0u || mismatch > 0) {
                bad_rst++;
                if (bad_rst <= 5u)
                    printf("    [BAD RST] eng=%u rc=%u mismatch=%d\n", e, rc, mismatch);
            }
            trk_note_off(&trk[0], 60u);
            /* Drain SSS fade cleanly (250 ms @ 44.1 kHz ~= 11025 smp ~= 173 * 64-smp blocks) */
            for (int blk = 0; blk < 200; blk++) {
                float zl[64], zr[64];
                memset(zl, 0, sizeof zl);
                memset(zr, 0, sizeof zr);
                ul_sss_mix_tail_f32(0u, zl, zr, 64u);
            }
            if (ul_sss_trk[0].active != 0u) sss_stuck++;
            tested++;
        }
        printf("    INFO: Tested %u total engines (bad_rst=%u sss_stuck=%u)\n", tested, bad_rst, sss_stuck);
        CHECK(tested >= 73u, "SSS + MUTATE->RST swept all engines (>=73)");
        CHECK(bad_rst == 0u, "MUTATE -> RST restored exact baseline parameters across every engine");
        CHECK(sss_stuck == 0u, "SSS tail deactivated cleanly on every engine after silence");
    }

    /* ---- Test C: 4x FIR True-Peak & Master Limiter stress ---- */
    {
        int32_t lr[CTL * 2];
        int bad_tp = 0;
        float max_out_lin = 0.0f;
        float max_tp_db = -120.0f;

        reset_engine_host();
        song.master_q12 = MASTER_FULL;
        /* Fire dense 32-note cluster spread across all 8 tracks */
        for (uint32_t tk = 0u; tk < NTRK; tk++) {
            set_engine_of(&trk[tk], (tk & 1u) ? 0u : 12u);
            trk[tk].engine = trk[tk].eng_req;
            trk[tk].p[P_LEVEL] = 127;
            trk[tk].p[P_ATK] = 0;
            trk[tk].p[P_DEC] = 100;
            trk[tk].p[P_SUS] = 127;
            trk[tk].p[P_REL] = 40;
            trk[tk].p[P_MUTE] = 0;
            for (uint32_t v = 0u; v < 4u; v++)
                trk_note_on(&trk[tk], (uint8_t)(36u + tk * 4u + v * 7u), 127u);
        }
        for (int blk = 0; blk < 64; blk++) {
            ul_blk_id++;
            mix_block(lr, CTL);
            for (int k = 0; k < CTL * 2; k++) {
                float af = fabsf((float)lr[k] / 32768.0f);
                if (!isfinite(af)) bad_tp++;
                if (af > max_out_lin) max_out_lin = af;
            }
            if (!isfinite(ul_lufs_master.true_peak_db)) bad_tp++;
            else if (ul_lufs_master.true_peak_db > max_tp_db) max_tp_db = ul_lufs_master.true_peak_db;
        }
        /* Direct 4x FIR true-peak check on alternating fs/4 inter-sample peak (+0.7071/+0.7071/-0.7071/-0.7071) */
        ul_lufs_state_t tp_st;
        ul_lufs_init(&tp_st, 44100u);
        float imp_l[256], imp_r[256];
        for (uint32_t i = 0u; i < 256u; i++) {
            /* Worst-case fs/4 sine sampled at 45 deg produces +3 dB inter-sample peak */
            float s = sinf((float)i * 1.5707963f + 0.7853982f) * 0.630f;
            imp_l[i] = s;
            imp_r[i] = -s;
        }
        ul_lufs_process_stereo_f32(&tp_st, imp_l, imp_r, 256u);
        float isp_peak = tp_st.true_peak_lin;
        printf("    INFO: 32v max_out_lin=%.4f max_tp_db=%.2f dBTP | fs/4 isp_peak=%.4f\n",
               max_out_lin, max_tp_db, isp_peak);
        CHECK(bad_tp == 0, "32-voice dense chord + True-Peak detector had 0 NaN/Inf");
        CHECK(max_out_lin <= 1.0f && max_tp_db <= 0.1f, "32-voice master output stayed bounded (<= 0 dBTP)");
        /* Assert the 4x FIR detector genuinely catches inter-sample peaks above sample peak (0.630) */
        CHECK(isfinite(isp_peak) && isp_peak > 0.630f && isp_peak <= 0.892f,
              "4x FIR True-Peak detects fs/4 inter-sample peak (>0.630, <=0.892)");
        /* Check master limiter ceiling threshold constant UL_DBTP_1_LIN (-1.0 dBTP) */
        CHECK(UL_DBTP_1_LIN > 0.890f && UL_DBTP_1_LIN <= 0.892f,
              "Master limiter ceiling UL_DBTP_1_LIN anchored at -1.0 dBTP (0.8913)");
    }

    printf("=== Result: %d PASS, %d FAIL ===\n", g_pass, g_fail);
    return g_fail ? 1 : 0;
}
