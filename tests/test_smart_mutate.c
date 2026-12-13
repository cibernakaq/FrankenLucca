/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * Host verification for Lote 3 Task T3-B: Configurable Smart MUTATE Engine
 *   1. 8-group combinable bitmask isolation (UL_MG_OSC..UL_MG_SPACE)
 *   2. Intensity 5..100% & Musical Guardrails (KEEP_PLAYABLE, LOCK_PITCH, LOCK_FX)
 *   3. 4-step LIFO Undo ring + wraparound (UL_MUT_UNDO_CAP == 4)
 *   4. A/B Compare & Revert to origin
 *   5. ED_CRV op 91 (ul_mut_crv_handle) subops 0..5 strict 7-bit SysEx encoding
 *   6. Legacy ul_mut_apply / ul_mut_snapshot / ul_mut_undo compatibility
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
#define FELUCCA_VERSION "TEST"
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

static void trk_init_sound(track_t *t, uint32_t e, uint32_t pi)
{
    set_engine_of(t, e);
    apply_preset_to(t, pi);
    t->engine = t->eng_req;
}

#define ENGI_ANALOG 0u
#define ENGI_TRIO   6u

static int g_pass = 0, g_fail = 0;
static void check(const char *name, int cond)
{
    if (cond) {
        g_pass++;
    } else {
        g_fail++;
        printf("FAIL: %s\n", name);
    }
}

static void reset_track_clean(uint32_t ti, uint32_t eng, uint32_t preset)
{
    ti %= NTRK;
    memset(&ul_mut_st[ti], 0, sizeof ul_mut_st[ti]);
    memset(&ul_mut_cfg[ti], 0, sizeof ul_mut_cfg[ti]);
    memset(&ul_ext.duell[ti], 0, sizeof ul_ext.duell[ti]);
    memset(&ul_ext.ins2[ti], 0, sizeof ul_ext.ins2[ti]);
    memset(&ul_ins3[ti], 0, sizeof ul_ins3[ti]);
    memset(&ul_ext.sk[ti], 0, sizeof ul_ext.sk[ti]);
    memset(&ul_mseg_cfg[ti], 0, sizeof ul_mseg_cfg[ti]);
    memset(&lfo2_cfg[ti], 0, sizeof lfo2_cfg[ti]);
    memset(&ul_smat[ti], 0, sizeof ul_smat[ti]);
    memset(&ul_arp_cfg[ti], 0, sizeof ul_arp_cfg[ti]);
    memset(&ul_xyz_cfg[ti], 0, sizeof ul_xyz_cfg[ti]);
    memset(&ul_ar_cfg[ti], 0, sizeof ul_ar_cfg[ti]);
    memset(&ul_h8_cfg[ti], 0, sizeof ul_h8_cfg[ti]);
    trk_init_sound(&trk[ti], eng, preset);
    ul_smat_refresh_flags(ti);
}

static uint8_t sysex_out[64];
static uint32_t sysex_out_n;
static void test_emit_b(uint8_t b)
{
    if (sysex_out_n < sizeof sysex_out)
        sysex_out[sysex_out_n++] = b;
}

static void test_bitmask_isolation(void)
{
    uint32_t ti = 0u, i;
    track_t *t = &trk[ti];
    int16_t p0[P_COUNT];
    ul_skiff_trk_t sk0;
    ul_mseg_t ms0;
    lfo2_cfg_t l2_0;
    ul_arp_cfg_t arp0;
    ul_xyz_trk_t xyz0;
    ul_ar_trk_t ar0;
    ul_ins2_cfg_t i2_0, i3_0;
    int flt_changed = 0;

    reset_track_clean(ti, ENGI_ANALOG, 0u);
    t->p[P_ATK] = 18; t->p[P_DEC] = 65; t->p[P_SUS] = 84; t->p[P_REL] = 45;
    t->p[P_ED_PIT] = 5; t->p[P_ED_SHP] = -8;
    t->p[P_DIST] = 12; t->p[P_CHOR] = 20; t->p[P_DLY] = 30; t->p[P_REV] = 40;
    t->p[P_ITYPE] = 1; t->p[P_IA] = 50; t->p[P_IMIX] = 70;
    t->p[P_PAN] = -10; t->p[P_SPRD] = 25;
    t->p[P_AOCT] = 2; t->p[P_AGATE] = 64; t->p[P_ASWING] = 10; t->p[P_APROB] = 110;
    ul_ext.ins2[ti] = (ul_ins2_cfg_t){2, 40, 50, 60, 55};
    ul_ins3[ti] = (ul_ins2_cfg_t){3, 30, 40, 50, 45};
    ul_ext.sk[ti].eg2_atk = 14; ul_ext.sk[ti].eg2_dec = 60;
    ul_ext.duell[ti].f2_type = F2_OBXD24;
    duell_f2_cut_set(&ul_ext.duell[ti], 82);
    ul_ext.duell[ti].f2_res = 32;
    ul_mseg_cfg[ti].mode = MSEG_LOOP;
    ul_mseg_cfg[ti].lvl[1] = 44;
    ul_ar_cfg[ti].fold_amt = 20; ul_ar_cfg[ti].fold_type = AR_SHP_SIN;
    ul_arp_cfg[ti].euclid_k = 5; ul_arp_cfg[ti].ratch_prob = 15;
    ul_xyz_cfg[ti].x_off = 12; ul_xyz_cfg[ti].y_off = -14; ul_xyz_cfg[ti].z = 40;

    memcpy(p0, t->p, sizeof p0);
    sk0 = ul_ext.sk[ti];
    ms0 = ul_mseg_cfg[ti];
    l2_0 = lfo2_cfg[ti];
    arp0 = ul_arp_cfg[ti];
    xyz0 = ul_xyz_cfg[ti];
    ar0 = ul_ar_cfg[ti];
    i2_0 = ul_ext.ins2[ti];
    i3_0 = ul_ins3[ti];

    /* Only UL_MG_FLT enabled, intensity 90% */
    ul_mut_set_cfg(ti, UL_MG_FLT, 90u, UL_MGUARD_PLAYABLE);
    for (i = 0u; i < 4u; i++) {
        fm1_ms += 17u;
        ul_mut_apply_masked(ti);
    }

    flt_changed = (t->p[P_E4] != p0[P_E4]) || (t->p[P_E5] != p0[P_E5]) ||
                  (t->p[P_ED_FLT] != p0[P_ED_FLT]) ||
                  (duell_f2_cut_get(&ul_ext.duell[ti]) != 82) ||
                  (ul_ext.duell[ti].f2_res != 32);

    check("UL_MG_FLT mutates filter parameters", flt_changed);
    check("UL_MG_FLT isolation: ENV (ADSR, ED_PIT/SHP, eg2, mseg) untouched",
          t->p[P_ATK] == p0[P_ATK] && t->p[P_DEC] == p0[P_DEC] &&
          t->p[P_SUS] == p0[P_SUS] && t->p[P_REL] == p0[P_REL] &&
          t->p[P_ED_PIT] == p0[P_ED_PIT] && t->p[P_ED_SHP] == p0[P_ED_SHP] &&
          memcmp(&ul_ext.sk[ti], &sk0, sizeof sk0) == 0 &&
          memcmp(&ul_mseg_cfg[ti], &ms0, sizeof ms0) == 0);
    check("UL_MG_FLT isolation: FX (sends, ins1/2/3) untouched",
          t->p[P_DIST] == p0[P_DIST] && t->p[P_CHOR] == p0[P_CHOR] &&
          t->p[P_DLY] == p0[P_DLY] && t->p[P_REV] == p0[P_REV] &&
          t->p[P_ITYPE] == p0[P_ITYPE] && t->p[P_IA] == p0[P_IA] &&
          t->p[P_IMIX] == p0[P_IMIX] &&
          memcmp(&ul_ext.ins2[ti], &i2_0, sizeof i2_0) == 0 &&
          memcmp(&ul_ins3[ti], &i3_0, sizeof i3_0) == 0);
    check("UL_MG_FLT isolation: ARP, SPACE, DEEP, LFO2 untouched",
          t->p[P_PAN] == p0[P_PAN] && t->p[P_SPRD] == p0[P_SPRD] &&
          t->p[P_AOCT] == p0[P_AOCT] && t->p[P_AGATE] == p0[P_AGATE] &&
          memcmp(&lfo2_cfg[ti], &l2_0, sizeof l2_0) == 0 &&
          memcmp(&ul_arp_cfg[ti], &arp0, sizeof arp0) == 0 &&
          memcmp(&ul_xyz_cfg[ti], &xyz0, sizeof xyz0) == 0 &&
          memcmp(&ul_ar_cfg[ti], &ar0, sizeof ar0) == 0);

    /* Test UL_MG_ARP isolation */
    reset_track_clean(ti, ENGI_ANALOG, 0u);
    memcpy(p0, t->p, sizeof p0);
    ul_mut_set_cfg(ti, UL_MG_ARP, 95u, UL_MGUARD_PLAYABLE);
    for (i = 0u; i < 4u; i++) {
        fm1_ms += 23u;
        ul_mut_apply_masked(ti);
    }
    check("UL_MG_ARP mutates arp params without altering filter/env/fx",
          (t->p[P_AGATE] != p0[P_AGATE] || t->p[P_ASWING] != p0[P_ASWING] ||
           ul_arp_cfg[ti].ratch_prob != 0u || ul_arp_cfg[ti].entropy != 0u) &&
          t->p[P_E4] == p0[P_E4] && t->p[P_ATK] == p0[P_ATK] && t->p[P_REV] == p0[P_REV]);

    /* Test UL_MG_DEEP on HYPER8 + AR wavefolder */
    reset_track_clean(ti, ENGI_HYPER8, 0u);
    ul_h8_cfg[ti].op[0].level = 110;
    ul_h8_cfg[ti].op[0].coarse = 2;
    ul_h8_cfg[ti].flt_cut = 80;
    ul_ar_cfg[ti].fold_amt = 25;
    memcpy(p0, t->p, sizeof p0);
    ul_mut_set_cfg(ti, UL_MG_DEEP, 90u, UL_MGUARD_PLAYABLE);
    for (i = 0u; i < 4u; i++) {
        fm1_ms += 31u;
        ul_mut_apply_masked(ti);
    }
    check("UL_MG_DEEP mutates HYPER8 ops, AR fold, DUELL without touching P_ATK/P_REV",
          (ul_h8_cfg[ti].op[0].level != 110 || ul_h8_cfg[ti].flt_cut != 80 ||
           ul_ar_cfg[ti].fold_amt != 25) &&
          t->p[P_ATK] == p0[P_ATK] && t->p[P_REV] == p0[P_REV]);
}

static void test_lock_pitch_guardrail(void)
{
    uint32_t ti = 1u, i;
    track_t *t = &trk[ti];

    /* Use ENGI_VAPRO (56) which has SHAPE (E0), OSC2 F_SEMI (E1), DET/SY (E2) */
    reset_track_clean(ti, ENGI_VAPRO, 0u);
    t->p[P_DETUNE] = 33;
    t->p[P_ED_PIT] = 12;
    t->p[P_LD_PIT] = -9;
    t->p[P_TRANS] = 5;
    t->p[P_AOCT] = 2;
    t->p[P_M1SRC] = MS_LFO; t->p[P_M1DST] = MD_PITCH; t->p[P_M1AMT] = 25;
    t->p[P_M2SRC] = MS_ENV; t->p[P_M2DST] = MD_CUT;   t->p[P_M2AMT] = 25;
    ul_smat[ti][0] = (ul_smod_slot_t){SM_SRC_LFO, SM_DST_PITCH, 40, 0, 0, 0, 0, 0, 0};
    ul_smat[ti][1] = (ul_smod_slot_t){SM_SRC_LFO, SM_DST_CUT,   40, 0, 0, 0, 0, 0, 0};
    ul_smat_refresh_flags(ti);
    ul_arp_cfg[ti].oct_prob = 20;
    ul_arp_cfg[ti].mutate = 15;
    ul_arp_cfg[ti].roam = 10;
    ul_ext.duell[ti].drift = 18;
    ul_xyz_cfg[ti].x_dst = SM_DST_PITCH; ul_xyz_cfg[ti].x_amt = 35;

    int16_t e1 = t->p[P_E1], e2 = t->p[P_E2];

    /* Wild (KEEP_PLAYABLE=0) + intensity=100% + all 8 groups + LOCK_PITCH */
    ul_mut_set_cfg(ti, UL_MG_ALL, 100u, UL_MGUARD_PITCH);
    for (i = 0u; i < 8u; i++) {
        fm1_ms += 41u;
        ul_mut_apply_masked(ti);
    }

    check("LOCK_PITCH preserves DETUNE, ED_PIT, LD_PIT, TRANS, AOCT at wild 100%",
          t->p[P_DETUNE] == 33 && t->p[P_ED_PIT] == 12 && t->p[P_LD_PIT] == -9 &&
          t->p[P_TRANS] == 5 && t->p[P_AOCT] == 2);
    check("LOCK_PITCH preserves VAPRO engine pitch params (OSC2/DET)",
          t->p[P_E1] == e1 && t->p[P_E2] == e2);
    check("LOCK_PITCH preserves pitch mod slots, arp oct/mutate/roam, drift, xyz pitch",
          t->p[P_M1AMT] == 25 && ul_smat[ti][0].amt == 40 &&
          ul_arp_cfg[ti].oct_prob == 20 && ul_arp_cfg[ti].mutate == 15 &&
          ul_arp_cfg[ti].roam == 10 && ul_ext.duell[ti].drift == 18 &&
          ul_xyz_cfg[ti].x_amt == 35);

    /* Also test HYPER8 op ratios (coarse/fine) under LOCK_PITCH */
    reset_track_clean(ti, ENGI_HYPER8, 0u);
    for (i = 0u; i < H8_NOP; i++) {
        ul_h8_cfg[ti].op[i].coarse = (uint8_t)(i + 1u);
        ul_h8_cfg[ti].op[i].fine = (uint8_t)(i * 7u);
    }
    ul_mut_set_cfg(ti, UL_MG_ALL, 100u, UL_MGUARD_PITCH);
    for (i = 0u; i < 6u; i++) {
        fm1_ms += 19u;
        ul_mut_apply_masked(ti);
    }
    int h8_ratios_ok = 1;
    for (i = 0u; i < H8_NOP; i++) {
        if (ul_h8_cfg[ti].op[i].coarse != (uint8_t)(i + 1u) ||
            ul_h8_cfg[ti].op[i].fine != (uint8_t)(i * 7u))
            h8_ratios_ok = 0;
    }
    check("LOCK_PITCH preserves HYPER8 op coarse/fine ratios at wild 100%", h8_ratios_ok);
}

static void test_lock_fx_guardrail(void)
{
    uint32_t ti = 2u, i;
    track_t *t = &trk[ti];

    reset_track_clean(ti, ENGI_ANALOG, 0u);
    t->p[P_DIST] = 22; t->p[P_CHOR] = 33; t->p[P_DLY] = 44; t->p[P_REV] = 55;
    t->p[P_ITYPE] = 6; t->p[P_IA] = 40; t->p[P_IB] = 50; t->p[P_IC] = 60; t->p[P_IMIX] = 70;
    t->p[P_PAN] = 0; t->p[P_SPRD] = 10;
    t->p[P_M1SRC] = MS_LFO; t->p[P_M1DST] = MD_REV; t->p[P_M1AMT] = 30;
    ul_ext.ins2[ti] = (ul_ins2_cfg_t){7, 25, 35, 45, 65};
    ul_ins3[ti] = (ul_ins2_cfg_t){8, 15, 25, 35, 55};
    ul_smat[ti][0] = (ul_smod_slot_t){SM_SRC_ENV, SM_DST_DLY, 50, 0, 0, 0, 0, 0, 0};
    ul_smat[ti][1] = (ul_smod_slot_t){SM_SRC_ENV, SM_DST_INS2_MIX, 45, 0, 0, 0, 0, 0, 0};
    ul_smat_refresh_flags(ti);
    ul_xyz_cfg[ti].y_dst = SM_DST_REV; ul_xyz_cfg[ti].y_amt = 28;

    ul_mut_set_cfg(ti, UL_MG_FX | UL_MG_SPACE | UL_MG_MOD, 100u, UL_MGUARD_FX);
    for (i = 0u; i < 8u; i++) {
        fm1_ms += 29u;
        ul_mut_apply_masked(ti);
    }

    check("LOCK_FX preserves sends, ins1..3, and FX mod slots even with FX|SPACE|MOD at 100%",
          t->p[P_DIST] == 22 && t->p[P_CHOR] == 33 && t->p[P_DLY] == 44 && t->p[P_REV] == 55 &&
          t->p[P_ITYPE] == 6 && t->p[P_IA] == 40 && t->p[P_IB] == 50 &&
          t->p[P_IC] == 60 && t->p[P_IMIX] == 70 &&
          ul_ext.ins2[ti].a == 25 && ul_ext.ins2[ti].mix == 65 &&
          ul_ins3[ti].a == 15 && ul_ins3[ti].mix == 55 &&
          t->p[P_M1AMT] == 30 && ul_smat[ti][0].amt == 50 && ul_smat[ti][1].amt == 45 &&
          ul_xyz_cfg[ti].y_amt == 28);
    check("LOCK_FX still allows non-FX SPACE params (P_PAN/P_SPRD/xyz) to mutate",
          t->p[P_PAN] != 0 || t->p[P_SPRD] != 10 || ul_xyz_cfg[ti].x_off != 0);
}

static void test_keep_playable_guardrail(void)
{
    uint32_t ti = 3u, i;
    track_t *t = &trk[ti];

    reset_track_clean(ti, ENGI_ANALOG, 0u);
    t->p[P_ATK] = 125;
    t->p[P_DEC] = 4;
    t->p[P_SUS] = 5;
    t->p[P_REL] = 0;
    t->p[P_LEVEL] = 20;
    t->p[P_E4] = 4;     /* cutoff */
    t->p[P_E5] = 126;   /* resonance */
    t->p[P_DIST] = 125;
    t->p[P_CHOR] = 125;
    t->p[P_DLY] = 125;
    t->p[P_REV] = 125;
    t->p[P_ITYPE] = 1;
    t->p[P_IMIX] = 125;
    ul_ext.ins2[ti] = (ul_ins2_cfg_t){1, 120, 120, 120, 125};
    ul_ins3[ti] = (ul_ins2_cfg_t){6, 120, 120, 120, 125};

    ul_mut_set_cfg(ti, UL_MG_ALL, 100u, UL_MGUARD_PLAYABLE);
    for (i = 0u; i < 6u; i++) {
        fm1_ms += 13u;
        ul_mut_apply_masked(ti);
        check("KEEP_PLAYABLE enforces attack<=88, body, rel>=12, level>=80, cut>=28, res<=104, safe FX",
              t->p[P_ATK] <= 88 &&
              (t->p[P_SUS] >= 24 || t->p[P_DEC] >= 36) &&
              t->p[P_REL] >= 12 &&
              t->p[P_LEVEL] >= 80 &&
              t->p[P_E4] >= 28 &&
              t->p[P_E5] <= 104 &&
              t->p[P_DIST] <= 76 &&
              t->p[P_CHOR] <= 104 &&
              t->p[P_DLY] <= 96 &&
              t->p[P_REV] <= 108 &&
              t->p[P_IMIX] <= 100 &&
              ul_ext.ins2[ti].mix <= 96u &&
              ul_ins3[ti].mix <= 96u);
    }
}

typedef struct {
    int16_t p[P_COUNT];
    ul_duell_trk_t duell;
    ul_ins2_cfg_t ins2, ins3;
    uint8_t eg2_atk, eg2_dec, eg2_sus, eg2_rel;
    ul_mseg_t mseg;
    lfo2_cfg_t lfo2;
    ul_smod_slot_t smat[UL_SMAT_SLOTS];
    ul_arp_cfg_t arp;
    ul_xyz_trk_t xyz;
    ul_ar_trk_t ar;
    ul_h8_trk_t h8;
} full_trk_state_t;

static void capture_full(uint32_t ti, full_trk_state_t *out)
{
    memset(out, 0, sizeof *out);
    memcpy(out->p, trk[ti].p, sizeof out->p);
    out->duell = ul_ext.duell[ti];
    out->ins2 = ul_ext.ins2[ti];
    out->ins3 = ul_ins3[ti];
    out->eg2_atk = ul_ext.sk[ti].eg2_atk;
    out->eg2_dec = ul_ext.sk[ti].eg2_dec;
    out->eg2_sus = ul_ext.sk[ti].eg2_sus;
    out->eg2_rel = ul_ext.sk[ti].eg2_rel;
    out->mseg = ul_mseg_cfg[ti];
    out->lfo2 = lfo2_cfg[ti];
    memcpy(out->smat, ul_smat[ti], sizeof out->smat);
    out->arp = ul_arp_cfg[ti];
    out->xyz = ul_xyz_cfg[ti];
    out->ar = ul_ar_cfg[ti];
    out->h8 = ul_h8_cfg[ti];
}

static int eq_full(const full_trk_state_t *a, const full_trk_state_t *b)
{
    return memcmp(a, b, sizeof *a) == 0;
}

static void test_4step_undo_and_ab_revert(void)
{
    uint32_t ti = 0u, k;
    full_trk_state_t s[7];

    reset_track_clean(ti, ENGI_HYPER8, 1u);
    ul_ext.ins2[ti] = (ul_ins2_cfg_t){1, 30, 40, 50, 60};
    ul_ins3[ti] = (ul_ins2_cfg_t){6, 20, 30, 40, 50};
    ul_smat[ti][0] = (ul_smod_slot_t){SM_SRC_LFO, SM_DST_CUT, 45, 0, 0, 0, 0, 0, 0};
    ul_smat_refresh_flags(ti);
    ul_mseg_cfg[ti].mode = MSEG_LOOP;
    ul_mut_set_cfg(ti, UL_MG_ALL, 75u, UL_MGUARD_PLAYABLE);

    capture_full(ti, &s[0]);
    for (k = 1u; k <= 4u; k++) {
        fm1_ms += 37u;
        ul_mut_apply_masked(ti);
        capture_full(ti, &s[k]);
    }

    check("4 sequential mutations yield undo_count == 4 and undo_avail == 1",
          ul_mut_undo_count(ti) == 4u && ul_mut_undo_avail(ti) == 1);

    for (k = 3u; k <= 3u; k--) {
        full_trk_state_t cur;
        int ok = ul_mut_undo_trk(ti);
        capture_full(ti, &cur);
        check("Undo LIFO step restores exact snapshot (including ARP/SPACE/DEEP/SMAT)",
              ok == 1 && eq_full(&cur, &s[k]) && ul_mut_undo_count(ti) == k);
    }
    check("5th Undo returns 0 when 4-step ring is empty",
          ul_mut_undo_trk(ti) == 0 && ul_mut_undo_avail(ti) == 0 && ul_mut_undo_count(ti) == 0u);

    /* Ring wraparound: 6 mutations keep last 4 undo slots */
    for (k = 1u; k <= 6u; k++) {
        fm1_ms += 19u;
        ul_mut_apply_masked(ti);
        capture_full(ti, &s[k]);
    }
    check("6 mutations cap undo_count at UL_MUT_UNDO_CAP (4)", ul_mut_undo_count(ti) == 4u);
    {
        full_trk_state_t cur;
        check("Undo after wraparound pops S5", ul_mut_undo_trk(ti) == 1 && (capture_full(ti, &cur), eq_full(&cur, &s[5])));
        check("Undo after wraparound pops S4", ul_mut_undo_trk(ti) == 1 && (capture_full(ti, &cur), eq_full(&cur, &s[4])));
        check("Undo after wraparound pops S3", ul_mut_undo_trk(ti) == 1 && (capture_full(ti, &cur), eq_full(&cur, &s[3])));
        check("Undo after wraparound pops S2", ul_mut_undo_trk(ti) == 1 && (capture_full(ti, &cur), eq_full(&cur, &s[2])));
        check("Undo ring empty after 4 pops", ul_mut_undo_trk(ti) == 0);
    }

    /* A/B Compare + Revert to origin s[0] */
    {
        full_trk_state_t cur;
        check("orig_avail is 1 after mutations", ul_mut_orig_avail(ti) == 1);
        check("A/B toggle 1 switches to A (orig s[0])",
              ul_mut_ab_toggle(ti) == 1 && ul_mut_ab_active(ti) == 1 &&
              (capture_full(ti, &cur), eq_full(&cur, &s[0])));
        check("A/B toggle 2 restores B (mutated s[2]) losslessly",
              ul_mut_ab_toggle(ti) == 1 && ul_mut_ab_active(ti) == 0 &&
              (capture_full(ti, &cur), eq_full(&cur, &s[2])));
        check("A/B toggle 3 switches back to A (orig s[0])",
              ul_mut_ab_toggle(ti) == 1 && ul_mut_ab_active(ti) == 1 &&
              (capture_full(ti, &cur), eq_full(&cur, &s[0])));
        check("A/B toggle 4 switches back to B (mutated s[2])",
              ul_mut_ab_toggle(ti) == 1 && ul_mut_ab_active(ti) == 0 &&
              (capture_full(ti, &cur), eq_full(&cur, &s[2])));
        check("REVERT restores origin s[0] and exits A/B mode",
              ul_mut_revert_orig(ti) == 1 && ul_mut_ab_active(ti) == 0 &&
              ul_mut_orig_avail(ti) == 0 &&
              (capture_full(ti, &cur), eq_full(&cur, &s[0])));
    }
}

static int pkt_all_7bit(const uint8_t *p, uint32_t n)
{
    uint32_t i;
    for (i = 0u; i < n; i++)
        if (p[i] >= 0x80u)
            return 0;
    return 1;
}

static void test_sysex_op91(void)
{
    uint32_t ti = 2u;
    full_trk_state_t base, cur;
    reset_track_clean(ti, ENGI_ANALOG, 0u);
    capture_full(ti, &base);

    /* Subop 1: SET with 8-bit mask = 0xAB (lo7=0x2B, hi1=1), intensity=75, guard=PLAYABLE|PITCH (0x03) */
    {
        uint8_t cmd[7] = {91u, 1u, (uint8_t)ti, 0x2Bu, 1u, 75u, 0x03u};
        sysex_out_n = 0u;
        ul_mut_crv_handle(cmd, 7u, test_emit_b);
        check("op 91 SET emits 10-byte 7-bit response",
              sysex_out_n == 10u && pkt_all_7bit(sysex_out, sysex_out_n) &&
              sysex_out[0] == 91u && sysex_out[1] == ti &&
              sysex_out[2] == 0x2Bu && sysex_out[3] == 1u &&
              sysex_out[4] == 75u && sysex_out[5] == 0x03u);
    }

    /* Subop 0: GET roundtrip */
    {
        uint8_t cmd[3] = {91u, 0u, (uint8_t)ti};
        sysex_out_n = 0u;
        ul_mut_crv_handle(cmd, 3u, test_emit_b);
        check("op 91 GET roundtrips 8-bit mask (0xAB), intensity (75), guard (0x03)",
              sysex_out_n == 10u && pkt_all_7bit(sysex_out, sysex_out_n) &&
              sysex_out[2] == 0x2Bu && sysex_out[3] == 1u &&
              sysex_out[4] == 75u && sysex_out[5] == 0x03u &&
              sysex_out[6] == 0u && sysex_out[7] == 0u && sysex_out[8] == 0u);
    }

    /* Subop 2: MUTATE_NOW with inline override mask=0xFF (lo7=0x7F, hi1=1), intensity=80, guard=PLAYABLE */
    {
        uint8_t cmd[7] = {91u, 2u, (uint8_t)ti, 0x7Fu, 1u, 80u, UL_MGUARD_PLAYABLE};
        fm1_ms += 53u;
        sysex_out_n = 0u;
        ul_mut_crv_handle(cmd, 7u, test_emit_b);
        capture_full(ti, &cur);
        check("op 91 MUTATE_NOW updates cfg, mutates track, undo_cnt=1, orig_valid=1",
              sysex_out_n == 10u && pkt_all_7bit(sysex_out, sysex_out_n) &&
              sysex_out[2] == 0x7Fu && sysex_out[3] == 1u &&
              sysex_out[4] == 80u && sysex_out[5] == UL_MGUARD_PLAYABLE &&
              sysex_out[6] == 1u && sysex_out[7] == 0u && sysex_out[8] == 1u &&
              !eq_full(&cur, &base));
    }

    /* Subop 4: AB_TOGGLE -> A (orig) then back to B */
    {
        uint8_t cmd[3] = {91u, 4u, (uint8_t)ti};
        sysex_out_n = 0u;
        ul_mut_crv_handle(cmd, 3u, test_emit_b);
        capture_full(ti, &cur);
        check("op 91 AB_TOGGLE -> ab_active=1 and live==base",
              sysex_out_n == 10u && pkt_all_7bit(sysex_out, sysex_out_n) &&
              sysex_out[7] == 1u && eq_full(&cur, &base));

        sysex_out_n = 0u;
        ul_mut_crv_handle(cmd, 3u, test_emit_b);
        capture_full(ti, &cur);
        check("op 91 AB_TOGGLE -> ab_active=0 and live!=base",
              sysex_out_n == 10u && pkt_all_7bit(sysex_out, sysex_out_n) &&
              sysex_out[7] == 0u && !eq_full(&cur, &base));
    }

    /* Subop 2 second mutation + Subop 3 UNDO + Subop 5 REVERT_ORIG */
    {
        uint8_t mut[3] = {91u, 2u, (uint8_t)ti};
        uint8_t und[3] = {91u, 3u, (uint8_t)ti};
        uint8_t rev[3] = {91u, 5u, (uint8_t)ti};
        full_trk_state_t after1;
        capture_full(ti, &after1);

        fm1_ms += 61u;
        sysex_out_n = 0u;
        ul_mut_crv_handle(mut, 3u, test_emit_b);
        check("op 91 second MUTATE_NOW pushes undo_cnt=2",
              sysex_out_n == 10u && sysex_out[6] == 2u);

        sysex_out_n = 0u;
        ul_mut_crv_handle(und, 3u, test_emit_b);
        capture_full(ti, &cur);
        check("op 91 UNDO pops to after1 and reports undo_cnt=1",
              sysex_out_n == 10u && pkt_all_7bit(sysex_out, sysex_out_n) &&
              sysex_out[6] == 1u && eq_full(&cur, &after1));

        sysex_out_n = 0u;
        ul_mut_crv_handle(rev, 3u, test_emit_b);
        capture_full(ti, &cur);
        check("op 91 REVERT_ORIG restores base and clears ab_active/orig_valid",
              sysex_out_n == 10u && pkt_all_7bit(sysex_out, sysex_out_n) &&
              sysex_out[7] == 0u && sysex_out[8] == 0u && eq_full(&cur, &base));
    }
}

static void test_legacy_api_compat(void)
{
    uint32_t ti = 1u;
    full_trk_state_t base, cur;
    reset_track_clean(ti, ENGI_ANALOG, 0u);
    song.sel = (uint8_t)ti;
    capture_full(ti, &base);

    ul_mut_sect = UL_MUT_ALL;
    ul_mut_step_sect(1);
    check("legacy ul_mut_step_sect advances section", ul_mut_sect == UL_MUT_OSC);

    ul_mut_snapshot(ti);
    ul_mut_apply(TSEL, TSEL->p, TSEL->p, UL_MUT_FX, 64u, 0);
    ul_mut_apply(TSEL, TSEL->p, TSEL->p, UL_MUT_ENV, 64u, 0);
    check("legacy ul_mut_undo_avail reports 1", ul_mut_undo_avail(ti) == 1);
    check("legacy ul_mut_undo restores baseline", ul_mut_undo() == 1 && (capture_full(ti, &cur), eq_full(&cur, &base)));
}

int main(void)
{
    setvbuf(stdout, NULL, _IONBF, 0);
    usb.config = 1u;
    test_bitmask_isolation();
    test_lock_pitch_guardrail();
    test_lock_fx_guardrail();
    test_keep_playable_guardrail();
    test_4step_undo_and_ab_revert();
    test_sysex_op91();
    test_legacy_api_compat();

    printf("\nSUMMARY: %d passed, %d failed\n", g_pass, g_fail);
    return g_fail ? 1 : 0;
}
