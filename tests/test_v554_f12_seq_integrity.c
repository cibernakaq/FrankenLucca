/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 FrankenLucca Unleashed Contributors
 *
 * v5.54 Wave 4 Automated .f12 Persistence & Sequencer Integrity QA:
 *   Test A: Exhaustive .f12 TLV round-trip across #60 DISPR / #61 DYNEQ in INS1..3,
 *           FLVK (FLAVOUR/Locks/SSS), IRCV (UPOLS USR1..4), WSH8/WSVT (WaveScan),
 *           ADD5 (ADDITIVE-512), SMX4 (SMAT 40), TUBR, DLVA, SPAT, FEM3,
 *           1024-step SEQ (steps 0, 255, 256, 512, 1023 w/ chords & ratchets),
 *           ARPS/ARPP, and AUTO (FL-AUTO VM).
 *   Test B: Sequencer edge cases: steps 256..1023, CLEAN ALL (seq_clear_all_tracks),
 *           ARP -> STEP (OVERWRITE & APPEND + Undo), PHRASES preview stop,
 *           FL-AUTO bytecode VM compile/tick/dequeue, and PANIC / CC 123 zero hung voices.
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

static void init_fresh(void)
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
    ul_auto_init();
}

int main(void)
{
    static uint8_t f12_buf[262144];
    printf("=== v5.54 Wave 4: .f12 Exhaustive Round-Trip & Sequencer Integrity QA ===\n");
    init_fresh();

    /* ---- Test A: Exhaustive .f12 TLV Round-Trip ---- */
    {
        /* #60 DISPR in INS1 & INS2, #61 DYNEQ in INS3 */
        trk[0].p[P_ITYPE] = IT_DISPR;
        trk[0].p[P_IA] = 77; trk[0].p[P_IB] = 53; trk[0].p[P_IC] = 88; trk[0].p[P_IMIX] = 109;
        ul_ext.ins2[1].type = IT_DISPR;
        ul_ext.ins2[1].a = 42; ul_ext.ins2[1].b = 91; ul_ext.ins2[1].c = 33; ul_ext.ins2[1].mix = 84;
        ul_ins3[2].type = IT_DYNEQ;
        ul_ins3[2].a = 65; ul_ins3[2].b = 72; ul_ins3[2].c = 44; ul_ins3[2].mix = 120;

        /* FLVK (FLAVOUR + Locks + SSS) & IRCV (UPOLS USR1..4) */
        ul_sss_enabled = 1u;
        ul_flavour_set_amt(0u, 73u);
        ul_notelock_set(0u, 7u, 1, 25, -31, 18, -14);
        ul_convl_trk_usr_sel[0] = 8u;
        ul_convl_trk_usr_sel[1] = 11u;

        /* WaveScan (WSH8/WSVT) */
#ifdef UNLEASHED_UL_WAVESCAN_H
        ul_h8_ws[0].enabled = 1u;
        ul_h8_ws[0].pos = 81u;
        ul_h8_ws[0].mod_amt = -37;
        ul_h8_ws[0].slots[0] = 12u;
        ul_h8_ws[0].slots[7] = 29u;
        ul_vtl_ws[1].enabled = 1u;
        ul_vtl_ws[1].pos = 104u;
        ul_vtl_ws[1].mod_amt = 48;
        ul_vtl_ws[1].slots[0] = 5u;
        ul_vtl_ws[1].slots[7] = 55u;
#endif

        /* ADDITIVE-512 (ADD5) */
#ifdef UNLEASHED_UL_ADD512_NEON_H
        ul_add64_density[0] = 2u;
        ul_add64_sethares[0] = 1u;
#endif

        /* SMAT 40 (SMX4) */
#ifdef UNLEASHED_UL_ENV_LFO_PRO_H
        ul_smat[0][5].src = SM_SRC_LFO;
        ul_smat[0][5].dst = SM_DST_CUT;
        ul_smat[0][5].amt = -44;
        ul_smat_via[0][5] = SM_SRC_VEL;
        ul_smat_key_lo[0][5] = 36u;
        ul_smat_key_hi[0][5] = 84u;
        ul_smat_slew[0][5] = 19u;
#endif

        /* TUBR / DLVA / SPAT / FEM3 */
#ifdef UNLEASHED_UL_TUBE_RACK_H
        ul_tube_rack[0].model = 2u;
        ul_tube_rack[0].adaa2 = 1u;
        ul_tube_rack[0].drive = 77u;
        ul_tube_rack[0].bias = 58u;
        ul_tube_rack[0].sag = 41u;
        ul_tube_rack[0].mix = 96u;
#endif
#ifdef UNLEASHED_UL_DUELL_VA_H
        ul_duell_va[1].enabled = 1u;
        ul_duell_va[1].self_osc = 1u;
        ul_duell_va[1].wavefold = 39u;
        ul_duell_va[1].bass_guard = 1u;
        ul_duell_va[1].unison_n = 4u;
        ul_duell_va[1].unison_detune = 27u;
#endif
#ifdef UNLEASHED_UL_AMBI_VBAP_H
        ul_spatial_cfg[2].mode = 2u;
        ul_spatial_cfg[2].az_q7 = 95u;
        ul_spatial_cfg[2].el_q7 = 48u;
#endif
#ifdef UNLEASHED_UL_FEM_CAVITY3D_H
        ul_fem_trk[3].enabled = 1u;
        ul_fem_trk[3].cav_id = 4u;
        ul_fem_trk[3].scale_q7 = 82u;
        ul_fem_trk[3].damp_q7 = 36u;
        ul_fem_trk[3].mix = 79u;
#endif

        /* 1024-step SEQ across boundaries 0, 255, 256, 512, 1023 with chords & ratchets */
        static const uint32_t probe_steps[5] = { 0u, 255u, 256u, 512u, 1023u };
        trk[0].p[P_SLEN] = 1024;
        for (uint32_t pi = 0u; pi < 5u; pi++) {
            uint32_t si = probe_steps[pi];
            step_t *st = &trk[0].step[si];
            memset(st, 0, sizeof *st);
            st->time = ST_NOTE;
            st->n = 3u;
            st->note[0] = (uint8_t)(48u + pi * 2u);
            st->note[1] = (uint8_t)(52u + pi * 2u);
            st->note[2] = (uint8_t)(55u + pi * 2u);
            step_set_vel(st, (uint8_t)(80u + pi * 10u));
            step_set_ratchet(st, (int32_t)(1u + (pi % 4u)));
        }

        /* ARPS / ARPP */
        ul_arp_v536[0].vel_contour = 3u;
        ul_arp_v536[0].euclid_n = 12u;
        ul_arp_v536[0].euclid_rot = 5u;
        ul_arp_v536[0].lane_en = 1u;
        ul_arp_v536[0].lane[0].accent = 1u;
        ul_arp_v536[0].lane[0].ratch = 3u;

        /* AUTO (FL-AUTO VM) */
        ul_auto_vm.enabled = 1u;
        ul_auto_vm.rules[0].enabled = 1u;
        ul_auto_vm.rules[0].trk = 0u;
        ul_auto_vm.rules[0].trig_mode = UL_AUTO_TRIG_BARS;
        ul_auto_vm.rules[0].interval = 4u;
        ul_auto_vm.rules[0].action = UL_AUTO_ACT_NEXT_PRST;

        uint32_t flen = proj_save_f12(f12_buf, (uint32_t)sizeof f12_buf);
        CHECK(flen > 256u && flen < sizeof f12_buf, "Exhaustive .f12 save succeeded within buffer");

        /* Wipe all target state */
        init_fresh();
        ul_sss_enabled = 0u;
        memset(ul_convl_trk_usr_sel, 0, sizeof ul_convl_trk_usr_sel);
#ifdef UNLEASHED_UL_WAVESCAN_H
        memset(ul_h8_ws, 0, sizeof ul_h8_ws);
        memset(ul_vtl_ws, 0, sizeof ul_vtl_ws);
#endif
#ifdef UNLEASHED_UL_ADD512_NEON_H
        memset(ul_add64_density, 0, sizeof ul_add64_density);
        memset(ul_add64_sethares, 0, sizeof ul_add64_sethares);
#endif
#ifdef UNLEASHED_UL_ENV_LFO_PRO_H
        memset(ul_smat_via, 0, sizeof ul_smat_via);
        memset(ul_smat_key_lo, 0, sizeof ul_smat_key_lo);
        memset(ul_smat_key_hi, 0, sizeof ul_smat_key_hi);
        memset(ul_smat_slew, 0, sizeof ul_smat_slew);
#endif
#ifdef UNLEASHED_UL_TUBE_RACK_H
        memset(ul_tube_rack, 0, sizeof ul_tube_rack);
#endif
#ifdef UNLEASHED_UL_DUELL_VA_H
        memset(ul_duell_va, 0, sizeof ul_duell_va);
#endif
#ifdef UNLEASHED_UL_AMBI_VBAP_H
        memset(ul_spatial_cfg, 0, sizeof ul_spatial_cfg);
#endif
#ifdef UNLEASHED_UL_FEM_CAVITY3D_H
        memset(ul_fem_trk, 0, sizeof ul_fem_trk);
#endif
        memset(ul_arp_v536, 0, sizeof ul_arp_v536);

        int lrc = proj_load_f12(f12_buf, flen);
        CHECK(lrc != 0, "Exhaustive .f12 load succeeded");

        CHECK(trk[0].p[P_ITYPE] == IT_DISPR && trk[0].p[P_IA] == 77 && trk[0].p[P_IMIX] == 109 &&
              ul_ext.ins2[1].type == IT_DISPR && ul_ext.ins2[1].b == 91 &&
              ul_ins3[2].type == IT_DYNEQ && ul_ins3[2].mix == 120,
              ".f12 restored #60 DISPR & #61 DYNEQ across INS 1..3");

        CHECK(ul_sss_enabled == 1u && ul_flavour[0].flavour == 73u &&
              ((ul_flavour[0].lock_mask >> 7) & 1u) == 1u &&
              ul_flavour[0].lock[7].cut == 25 && ul_flavour[0].lock[7].dec == -14 &&
              ul_convl_trk_usr_sel[0] == 8u && ul_convl_trk_usr_sel[1] == 11u,
              ".f12 restored FLVK (SSS/FLAVOUR/Locks) & IRCV (USR IR slots)");

#ifdef UNLEASHED_UL_WAVESCAN_H
        CHECK(ul_h8_ws[0].enabled == 1u && ul_h8_ws[0].pos == 81u && ul_h8_ws[0].mod_amt == -37 &&
              ul_h8_ws[0].slots[7] == 29u &&
              ul_vtl_ws[1].enabled == 1u && ul_vtl_ws[1].pos == 104u && ul_vtl_ws[1].slots[7] == 55u,
              ".f12 restored WSH8/WSVT WaveScan state");
#endif
#ifdef UNLEASHED_UL_ADD512_NEON_H
        CHECK(ul_add64_density[0] == 2u && ul_add64_sethares[0] == 1u,
              ".f12 restored ADD5 ADDITIVE-512 state");
#endif
#ifdef UNLEASHED_UL_ENV_LFO_PRO_H
        CHECK(ul_smat[0][5].src == SM_SRC_LFO && ul_smat[0][5].amt == -44 &&
              ul_smat_via[0][5] == SM_SRC_VEL && ul_smat_key_lo[0][5] == 36u &&
              ul_smat_key_hi[0][5] == 84u && ul_smat_slew[0][5] == 19u,
              ".f12 restored SMAT 40 + SMX4 via/key-range/slew");
#endif
#ifdef UNLEASHED_UL_TUBE_RACK_H
        CHECK(ul_tube_rack[0].model == 2u && ul_tube_rack[0].adaa2 == 1u &&
              ul_tube_rack[0].drive == 77u && ul_tube_rack[0].mix == 96u,
              ".f12 restored TUBR tube rack state");
#endif
#ifdef UNLEASHED_UL_DUELL_VA_H
        CHECK(ul_duell_va[1].enabled == 1u && ul_duell_va[1].self_osc == 1u &&
              ul_duell_va[1].unison_n == 4u && ul_duell_va[1].unison_detune == 27u,
              ".f12 restored DLVA analog voicing state");
#endif
#ifdef UNLEASHED_UL_AMBI_VBAP_H
        CHECK(ul_spatial_cfg[2].mode == 2u && ul_spatial_cfg[2].az_q7 == 95u &&
              ul_spatial_cfg[2].el_q7 == 48u,
              ".f12 restored SPAT spatial config");
#endif
#ifdef UNLEASHED_UL_FEM_CAVITY3D_H
        CHECK(ul_fem_trk[3].enabled == 1u && ul_fem_trk[3].cav_id == 4u &&
              ul_fem_trk[3].scale_q7 == 82u && ul_fem_trk[3].mix == 79u,
              ".f12 restored FEM3 3D cavity state");
#endif

        int seq_ok = (trk[0].p[P_SLEN] == 1024);
        for (uint32_t pi = 0u; pi < 5u; pi++) {
            const step_t *st = &trk[0].step[probe_steps[pi]];
            if (st->time != ST_NOTE || st->n != 3u ||
                st->note[0] != (uint8_t)(48u + pi * 2u) ||
                step_vel(st) != (uint8_t)(80u + pi * 10u) ||
                step_ratchet(st) != (uint32_t)(1u + (pi % 4u)))
                seq_ok = 0;
        }
        CHECK(seq_ok, ".f12 restored 1024-step chords & ratchets at 0/255/256/512/1023");

        CHECK(ul_arp_v536[0].vel_contour == 3u && ul_arp_v536[0].euclid_n == 12u &&
              ul_arp_v536[0].euclid_rot == 5u && ul_arp_v536[0].lane[0].ratch == 3u,
              ".f12 restored ARPS/ARPP state");
        CHECK(ul_auto_vm.enabled == 1u && ul_auto_vm.rules[0].enabled == 1u &&
              ul_auto_vm.rules[0].interval == 4u && ul_auto_vm.rules[0].action == UL_AUTO_ACT_NEXT_PRST,
              ".f12 restored AUTO (FL-AUTO VM) rules");
    }

    /* ---- Test B: Sequencer Edge Cases ---- */
    {
        /* 1. CLEAN ALL clears all 8 tracks incl. high steps >= 256 */
        for (uint32_t ti = 0u; ti < NTRK; ti++) {
            trk[ti].p[P_SLEN] = 1024;
            trk[ti].step[0].time = ST_NOTE; trk[ti].step[0].n = 1u; trk[ti].step[0].note[0] = 60u;
            trk[ti].step[512].time = ST_NOTE; trk[ti].step[512].n = 1u; trk[ti].step[512].note[0] = 64u;
            trk[ti].step[1023].time = ST_NOTE; trk[ti].step[1023].n = 1u; trk[ti].step[1023].note[0] = 67u;
        }
        seq_clear_all_tracks();
        int all_clean = 1;
        for (uint32_t ti = 0u; ti < NTRK; ti++) {
            if (trk[ti].step[0].time != ST_REST ||
                trk[ti].step[512].time != ST_REST ||
                trk[ti].step[1023].time != ST_REST)
                all_clean = 0;
        }
        CHECK(all_clean, "CLEAN ALL (seq_clear_all_tracks) clears steps 0/512/1023 across all 8 tracks");

        /* 2. ARP -> STEP (OVERWRITE, APPEND, and Undo) */
        ul_arp_rt_t *rt = &ul_arp_rt[0];
        memset(rt, 0, sizeof *rt);
        ul_arp_poly_cnt[0] = 0u;
        rt->hist_cnt = 4u;
        rt->hist_w = 0u;
        rt->hist_note[0] = 60u; rt->hist_vel[0] = 100u; rt->hist_rat[0] = 1u;
        rt->hist_note[1] = 64u; rt->hist_vel[1] = 90u;  rt->hist_rat[1] = 2u;
        rt->hist_note[2] = 67u; rt->hist_vel[2] = 110u; rt->hist_rat[2] = 1u;
        rt->hist_note[3] = 72u; rt->hist_vel[3] = 120u; rt->hist_rat[3] = 3u;
        trk[0].p[P_SLEN] = 16;
        uint32_t ow = ul_arp_capture_to_seq_ex(0u, 2u, 0u); /* OVERWRITE 4*2 = 8 steps */
        CHECK(ow == 8u && trk[0].p[P_SLEN] == 8 && trk[0].step[0].note[0] == 60u &&
              step_ratchet(&trk[0].step[3]) == 3u,
              "ARP->STEP OVERWRITE writes 8 steps w/ ratchets");
        uint32_t ap = ul_arp_capture_to_seq_ex(0u, 1u, 1u); /* APPEND 4 steps -> 12 */
        CHECK(ap == 4u && trk[0].p[P_SLEN] == 12 && trk[0].step[8].note[0] == 60u &&
              trk[0].step[11].note[0] == 72u,
              "ARP->STEP APPEND extends P_SLEN 8 -> 12");
        int u_ok = ul_arp_undo_capture(0u);
        CHECK(u_ok == 1 && trk[0].p[P_SLEN] == 8,
              "ARP->STEP Undo restores exact pre-APPEND P_SLEN=8");

        /* 3. PHRASES preview start/stop safety */
        ul_phr_prev.active = 1u;
        ul_phr_prev.trk = 0u;
        ul_phr_prev.pat_idx = 0u;
        ul_phr_preview_stop();
        CHECK(ul_phr_prev.active == 0u, "PHRASES preview stop cleanly deactivates");

        /* 4. FL-AUTO sandboxed bytecode VM compile/tick/dequeue */
        ul_auto_init();
        const char *scr = "EVERY 2 BARS TRK 1 NEXT_PRST\n";
        int cc = ul_auto_compile_script(scr, (uint32_t)strlen(scr));
        CHECK(cc > 0 && ul_auto_vm.insn_count >= 2u, "FL-AUTO VM compiled script cleanly");
        ul_auto_vm.enabled = 1u;
        ul_auto_vm.use_script = 1u;
        ul_auto_reset_clock();
        ul_auto_tick_audio(0u, 0u);
        ul_auto_tick_audio(2u, 4000u);
        ul_auto_action_t act;
        int got = ul_auto_dequeue(&act);
        CHECK(got == 1 && act.action == UL_AUTO_ACT_NEXT_PRST && act.trk == 0u,
              "FL-AUTO VM fired & dequeued T1 NEXT_PRST at bar 2");

        /* 5. PANIC / CC 123 leaves zero hung voices */
        for (uint32_t ti = 0u; ti < NTRK; ti++) {
            trk_note_on(&trk[ti], 60u, 110u);
            trk_note_on(&trk[ti], 64u, 110u);
        }
        panic_req = 0xFFu;
        int32_t lr[CTL * 2];
        for (int blk = 0; blk < 12; blk++) { ul_blk_id++; mix_block(lr, CTL); }
        uint32_t held = 0u;
        for (uint32_t ti = 0u; ti < NTRK; ti++)
            for (uint32_t vi = 0u; vi < NVOICE; vi++)
                if (trk[ti].v[vi].gate) held++;
        CHECK(held == 0u, "PANIC / CC 123 leaves zero gated/hung voices");
    }

    printf("=== Result: %d PASS, %d FAIL ===\n", g_pass, g_fail);
    return g_fail ? 1 : 0;
}
