/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * T1-B Verification Gate:
 *   1. project_v5_t / project_v6_t / header frozen ABI sizes.
 *   2. .f12 ("F12T") TLV full-state project round-trip (CORE, TRKS, SEQX, MODX incl. SMAT 40 & ModPro/NLock v2,
 *      ENGX incl. Surge v2 + WTBL + Draw Flt + MI FX + GEN LAB + UserDSP hash/params, Macros, unknown chunk skip,
 *      bad CRC rejection, and .f11 legacy import/pack parity).
 *   3. ULP3 multi-engine meta-preset round-trip (META + multi-PART + MODP + FXGL + ARPP).
 *   4. ED_CRV op 87 multiplexer (ns=0 .f12/ULP3 chunked xfer, ns=1 NOTE LOCK v2 forward, ns=2/3 probes,
 *      ns=4 track mask & MIN 1 PART ON invariant, ops 88/89 reserved) + fs1 .f12/.u3p paths. */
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
#define FELUCCA_ID "FM-1_260"
#define FL_IN(o, n, lo, hi) ((o) >= (lo) && (o) <= (hi) && (n) <= (hi) - (o))
#ifndef FELUCCA_VERSION
#define FELUCCA_VERSION "v2.60"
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
    memset(&parts_ext, 0, sizeof parts_ext);
    proj_f12_reset_ext_defaults();
    for (i = 0u; i < NTRK; i++) {
        uint8_t fv[FP_SIZE + 1u];
        fm6_unpack(FM6_INIT, fv);
        fm6_set_patch(i, fv);
        fm6_adopt(i);
        trk_init_flag[i] = 0u;
        trk_ext_lib[i] = 0u;
        ul_mac_v[i][0] = ul_mac_v[i][1] = ul_mac_v[i][2] = ul_mac_v[i][3] = 0;
        ul_mac_v[i][4] = ul_mac_v[i][5] = ul_mac_v[i][6] = ul_mac_v[i][7] = 0;
    }
    memset(proj_name, 0, sizeof proj_name);
    for (i = 0u; i < G_COUNT; i++)
        song.g[i] = GP[i].def;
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

static uint32_t read_u21_reply(uint32_t idx)
{
    return (uint32_t)(host_wire[idx] & 0x7Fu) |
           ((uint32_t)(host_wire[idx + 1u] & 0x7Fu) << 7) |
           ((uint32_t)(host_wire[idx + 2u] & 0x7Fu) << 14);
}

static uint32_t pack7_bytes(const uint8_t *src, uint32_t len, uint8_t *dst)
{
    uint32_t pos = 0u, out = 0u;
    while (pos < len) {
        uint32_t grp = (len - pos) > 7u ? 7u : (len - pos);
        uint32_t mask = 0u, j;
        for (j = 0u; j < grp; j++)
            mask |= (uint32_t)(src[pos + j] >> 7) << j;
        dst[out++] = (uint8_t)mask;
        for (j = 0u; j < grp; j++)
            dst[out++] = (uint8_t)(src[pos + j] & 0x7Fu);
        pos += grp;
    }
    return out;
}

static uint32_t unpack7_reply(const uint8_t *src, uint32_t src_len, uint8_t *dst, uint32_t max_len)
{
    uint32_t si = 0u, di = 0u;
    while (si < src_len && di < max_len) {
        uint8_t mask = src[si++] & 0x7Fu;
        uint32_t j;
        for (j = 0u; j < 7u && si < src_len && di < max_len; j++) {
            dst[di++] = (uint8_t)((src[si++] & 0x7Fu) | (((mask >> j) & 1u) << 7));
        }
    }
    return di;
}

int main(void)
{
    static uint8_t f12_buf[262144];
    static uint8_t f12_xtra[262144];
    static uint8_t ulp3_buf[262144];
    static uint8_t wire_xfer[262144];

    printf("=== T1-B .f12 / ULP3 / ED_CRV op 87 Verification ===\n");

    /* 1. ABI / Structural NTRK Checks */
    check("sizeof(project_v5_t) == 3352", sizeof(project_v5_t) == 3352u);
    check("sizeof(project_v6_t) == 3388", sizeof(project_v6_t) == 3388u);
    check("sizeof(f12_hdr_t) == 16", sizeof(f12_hdr_t) == 16u);
    check("sizeof(ul_ulp3_hdr_t) == 16", sizeof(ul_ulp3_hdr_t) == 16u);
    check("sizeof(ul_tlv8_t) == 8", sizeof(ul_tlv8_t) == 8u);
    check("FS1_BUF_CAP >= 262144", FS1_BUF_CAP >= 262144u);

    /* 2. .f12 Full-State TLV Round-Trip */
    reset_workstation();
    song.g[G_BPM] = 138;
    song.g[G_RTYPE] = 9; /* MI Clouds Granular */
    song.g[G_RSIZE] = 88;
    song.g[G_DMIX] = 52;
    song.g[G_SYNC] = PT_SPLIT;
    song.g[G_INFO] = 12; /* split = 72 */
    parts_write(0x08u, 0x05u, 0x01u, 0x06u); /* T3 off, layer=T0+T2, split_lo=T0, split_hi=T1+T2 */
    song.sel = 2u;
    song.mch[0] = 3u; song.mch[1] = 5u; song.mch[2] = 9u; song.mch[3] = 12u;
    memcpy(proj_name, "TLV_STUDIO12", 12u);

    trk_init_sound(&trk[0], ENGI_SURGE, 1u);
    trk[0].p[P_ED_FLT] = 18;
    trk[0].p[P_ED_SHP] = -12;
    trk[0].step[0].time = ST_NOTE; trk[0].step[0].n = 2u; trk[0].step[0].note[0] = 48u; trk[0].step[0].note[1] = 55u; trk[0].step[0].vel = 111u;
    trk[0].step[7].time = ST_NOTE; trk[0].step[7].n = 1u; trk[0].step[7].note[0] = 60u; trk[0].step[7].vel = 99u;
    sk_step[0][3] = 0x05A5u;

    trk_init_sound(&trk[1], ENGI_VITALIS, 0u);
    trk[1].p[P_E0] = 53;
    trk[1].user = 4u;
    trk_ext_lib[1] = 77u;

    trk_init_sound(&trk[2], ENGI_VOXSING, 0u);
    memcpy(ul_sing_cfg[2].text, "HELLO FELUCCA", 14u);
    ul_sing_cfg[2].lang = 1u;

    ul_mac_v[0][0] = 77; ul_mac_v[0][7] = -42;
    ul_mac_v[2][3] = 95;

    /* SEQX */
    chain_config.count = 2u;
    chain_config.row[0].slot[0] = 1u; chain_config.row[0].repeat = 3u;
    chain_config.row[1].slot[1] = 2u; chain_config.row[1].repeat = 4u;
    sgen.mode = SGEN_MARBL; sgen.m_deja = 73u; sgen.m_seed = 42u;
    ts_cfg.trk[0].mode = 2u;
    ts_step_acc[0][5] = 64;
    ul_arp_cfg[0].euclid_k = 5u; ul_arp_cfg[0].ratch_prob = 35u;
    ul_mlane_cfg[0].smooth[0] = 33u; ul_mlane_val[0][0][4] = -55;
    ul_spice_cfg[1].dice_seed = 0x1234u;
    sk_song_snd[0][0].on = 1u; sk_song_snd[0][0].engine = ENGI_SURGE;

    /* MODX: 40-slot SMAT + ModPro + NLock v2 + LSHP + MSEG + AR + Waypoints + Tape + OPQ + MPE */
    ul_smat[0][0].src = 1u; ul_smat[0][0].dst = 2u; ul_smat[0][0].amt = 65; ul_smat[0][0].flags = 0u;
    ul_smat[0][39].src = 4u; ul_smat[0][39].dst = 5u; ul_smat[0][39].amt = -88; ul_smat[0][39].flags = 0u;
    ul_kmpx_cfg[0][0].shape_a = KMPX_FOLD; ul_kmpx_cfg[0][0].morph = 67u; ul_kmpx_cfg[0][1].entropy = 89u;
    ul_flav_cfg[0] = 58u;
    ul_nlock[0][0].note = 60u; ul_nlock[0][0].cut_off = 25; ul_nlock[0][0].active = 1u; ul_nlock[0][0].var_id = 2u;
    ul_nlock_vars[0][1].active = 1u; ul_nlock_vars[0][1].e_mask = 0x05u; ul_nlock_vars[0][1].e[0] = 444;
    ul_nlock_vars[0][1].route_trk = 1u;
    memcpy(ul_nlock_vars[0][1].label, "PLUCK1", 7u);
    ul_nlock_ui_note[0] = 60u; ul_nlock_ui_oct[0] = 4u; ul_smat_ui_slot[0] = 39u;
    ul_lfo_shp[0][0].mode = SHP_STEP; ul_lfo_shp[0][0].steps = 12u; ul_lfo_shp[0][0].val[0] = 75;
    ul_mseg_cfg[0].mode = MSEG_LOOP; ul_mseg_cfg[0].pts = 6u;
    ul_ar_cfg[0].t2_shape = 71u;
    ul_wpt_cfg[0].x = 64u;
    ul_tape_cfg[0].depth = 49u;
    ul_opq[0].cv_prob = 55u;
    ul_mpe_cfg.bend_semi = 48u;

    /* ENGX */
    ul_ext.duell[0].f2_res = 55u;
    ul_ins3[0].type = 2u;
    ul_dual_cfg[0].eng = DU_VA; ul_dual_cfg[0].mix = 62u;
    ul_sx2_cfg[0].scene[0].flt1_cut = 77u; ul_sx2_active[0] = 1u;
    ul_sx2_wt_bind[0][0][0].wt_hash = 0xCAFEBABEu;
    memcpy(ul_sx2_wt_bind[0][0][0].wt_name, "GLASS_WT", 9u);
    ul_h8_cfg[0].op[0].level = 91u;
    ul_lv_cfg[0].pan_map = 2u;
    ul_draw_flt[0].on = 1u; ul_draw_flt[0].active_mask = 0x0005u;
    ul_draw_flt[0].gain_p50[2] = 84u; ul_draw_flt[0].q[2] = 72u;
    ul_draw_flt_set_band(0u, 2u, 84u, 72u);
    ul_xyz_cfg[0].z = 81u;
    ul_voc_cfg[0].mix = 65u;
    ul_usr_pend[0].active = 1u; memcpy(ul_usr_pend[0].name, "PIANO.WAV", 10u); ul_usr_pend[0].root16 = 60;
    mifx.pitch = -7; mifx.dens = 104u; mifx.pos = 91u; mifx.freeze = 1u;
    ul_vitalis_dual[1].warp_b_mode = 7u; ul_vitalis_dual[1].warp_b_amt = 66u;
    ul_user_dsp_cfg[0].prog_hash = 0x2A55u;
    ul_user_dsp_cfg[0].synth_p[3] = 109u;
    ul_user_dsp_cfg[0].ins_p[2] = 44u;
    ul_user_dsp_cfg[0].bypass = 0u;
    sgen_ensure_defaults();
    sgen_th.tn_root = 7u; sgen_th.tn_rule = 2u;
    sgen_ma.sv_expr = 3u; sgen_ma.vl_prog = 4u;
    sgen_sp.bd_attr_x = 91u; sgen_sp.bd_attr_y = 22u;
    sgen_l2d_custom = 1u; sgen_l2d_grid[3] = 0x05A5u;
    sgen_ch.rg_chaos = 83u; sgen_ch.gn_lock_mask = 0x0015u;

    uint32_t f12_len = proj_save_f12(f12_buf, sizeof f12_buf);
    check("proj_save_f12 succeeds", f12_len > F12_HDR_SZ);
    check(".f12 header magic F12T", memcmp(f12_buf, "F12T", 4u) == 0);
    check(".f12 fits under 256 KiB", f12_len <= 262144u);

    /* Reset everything, then restore from .f12 */
    reset_workstation();
    check("reset cleared BPM & SMAT slot 39", song.g[G_BPM] != 138 && ul_smat[0][39].amt == 0);
    check("proj_load_f12 succeeds", proj_load_f12(f12_buf, f12_len) == 1);

    check(".f12 CORE BPM", song.g[G_BPM] == 138);
    check(".f12 CORE RTYPE Clouds", song.g[G_RTYPE] == 9);
    check(".f12 CORE parts_off_mask", parts_off_mask() == 0x08u);
    check(".f12 CORE parts_lyr_mask", parts_lyr_mask() == 0x05u);
    check(".f12 CORE mch", song.mch[0] == 3u && song.mch[3] == 12u);
    check(".f12 CORE proj_name", memcmp(proj_name, "TLV_STUDIO12", 12u) == 0);
    check(".f12 CORE macros", ul_mac_v[0][0] == 77 && ul_mac_v[0][7] == -42 && ul_mac_v[2][3] == 95);
    check(".f12 TRKS eng/p/step/sk", trk[0].eng_req == ENGI_SURGE && trk[0].p[P_ED_FLT] == 18 &&
          trk[0].step[0].n == 2u && trk[0].step[0].note[1] == 55u && sk_step[0][3] == 0x05A5u);
    check(".f12 TRKS user & ext_lib", trk[1].user == 4u && trk_ext_lib[1] == 77u);
    check(".f12 SEQX chain/sgen/tess/arp/mlane/spice/skss",
          chain_config.count == 2u && chain_config.row[0].repeat == 3u &&
          sgen.mode == SGEN_MARBL && sgen.m_deja == 73u &&
          ts_cfg.trk[0].mode == 2u && ts_step_acc[0][5] == 64 &&
          ul_arp_cfg[0].euclid_k == 5u && ul_mlane_val[0][0][4] == -55 &&
          ul_spice_cfg[1].dice_seed == 0x1234u && sk_song_snd[0][0].on == 1u);
    check(".f12 MODX SMAT slot 0 & slot 39", ul_smat[0][0].amt == 65 && ul_smat[0][39].amt == -88 &&
          !(ul_smat[0][39].flags & SM_FLG_BYPASS));
    check(".f12 MODX ModPro Komplex/Flavour/NLock v2",
          ul_kmpx_cfg[0][0].morph == 67u && ul_kmpx_cfg[0][1].entropy == 89u &&
          ul_flav_cfg[0] == 58u && ul_nlock[0][0].cut_off == 25 &&
          ul_nlock_vars[0][1].active == 1u && ul_nlock_vars[0][1].e[0] == 444 &&
          memcmp(ul_nlock_vars[0][1].label, "PLUCK1", 6u) == 0 && ul_smat_ui_slot[0] == 39u);
    check(".f12 MODX LSHP/MSEG/AR/WPT/TAPE/OPQ/MPE",
          ul_lfo_shp[0][0].val[0] == 75 && ul_mseg_cfg[0].pts == 6u && ul_ar_cfg[0].t2_shape == 71u &&
          ul_wpt_cfg[0].x == 64u && ul_tape_cfg[0].depth == 49u &&
          ul_opq[0].cv_prob == 55u && ul_mpe_cfg.bend_semi == 48u);
    check(".f12 ENGX Surge2 + WTBL + DrawFlt + SING + MIFX + V100 + UserDSP",
          ul_ext.duell[0].f2_res == 55u && ul_ins3[0].type == 2u && ul_dual_cfg[0].mix == 62u &&
          ul_sx2_cfg[0].scene[0].flt1_cut == 77u && ul_sx2_wt_bind[0][0][0].wt_hash == 0xCAFEBABEu &&
          ul_draw_flt[0].on == 1u && ul_draw_flt[0].gain_p50[2] == 84u && ul_draw_flt[0].b0[2] != 1.0f &&
          memcmp(ul_sing_cfg[2].text, "HELLO FELUCCA", 13u) == 0 &&
          mifx.pitch == -7 && mifx.freeze == 1u && ul_vitalis_dual[1].warp_b_amt == 66u &&
          ul_user_dsp_cfg[0].prog_hash == 0x2A55u && ul_user_dsp_cfg[0].synth_p[3] == 109u &&
          ul_user_dsp_cfg[0].ins_p[2] == 44u);
    check(".f12 ENGX GENL (GEN LAB v2 18-mode state + custom Life2D + Genetic locks)",
          sgen_th.tn_root == 7u && sgen_th.tn_rule == 2u &&
          sgen_ma.sv_expr == 3u && sgen_ma.vl_prog == 4u &&
          sgen_sp.bd_attr_x == 91u && sgen_sp.bd_attr_y == 22u &&
          sgen_l2d_custom == 1u && sgen_l2d_grid[3] == 0x05A5u &&
          sgen_ch.rg_chaos == 83u && sgen_ch.gn_lock_mask == 0x0015u);

    /* Unknown TLV chunk forward-skip & corrupt CRC rejection */
    memcpy(f12_xtra, f12_buf, f12_len);
    memcpy(f12_xtra + f12_len, "XXXX", 4u);
    ul_f12_wr32(f12_xtra + f12_len + 4u, 12u);
    memset(f12_xtra + f12_len + 8u, 0x5Au, 12u);
    {
        uint32_t xlen = f12_len + 20u;
        ul_f12_wr32(f12_xtra + 8u, xlen);
        ul_f12_wr32(f12_xtra + 12u, 0u);
        ul_f12_wr32(f12_xtra + 12u, ul_f12_hdr_crc32(f12_xtra, xlen, 12u));
        reset_workstation();
        check(".f12 unknown chunk XXXX skipped cleanly", proj_load_f12(f12_xtra, xlen) == 1 && song.g[G_BPM] == 138);

        /* Bad CRC rejected cleanly without clobbering live BPM */
        f12_xtra[xlen - 1u] ^= 0xFFu;
        check(".f12 bad CRC rejected", proj_load_f12(f12_xtra, xlen) == 0 && song.g[G_BPM] == 138);
    }

    /* .f11 legacy pack/import parity check */
    {
        static project_store_t f11_wire;
        project_capture(&proj_scratch);
        check(".f11 proj_pack succeeds", proj_pack(&f11_wire, &proj_scratch) != 0);
        uint32_t f11_sz = proj_store_bytes(&f11_wire);
        reset_workstation();
        check(".f11 proj_import + restore parity",
              proj_import(&proj_scratch, &f11_wire, (int)f11_sz) &&
              !project_restore_runtime(&proj_scratch) &&
              song.g[G_BPM] == 138 && trk[0].eng_req == ENGI_SURGE && ul_smat[0][39].amt == -88);
    }

    /* 3. ULP3 Multi-Engine Meta-Preset Round-Trip (3 active engines + MODP + FXGL + ARPP) */
    reset_workstation();
    trk_init_sound(&trk[0], ENGI_SURGE, 1u);
    trk[0].p[P_ED_FLT] = 14; trk[0].p[P_AMODE] = 2; trk[0].p[P_ARATE] = 7;
    trk[0].step[0].time = ST_NOTE; trk[0].step[0].n = 1u; trk[0].step[0].note[0] = 60u; trk[0].step[0].vel = 110u;
    trk_init_sound(&trk[1], ENGI_VITALIS, 0u);
    trk[1].p[P_LEVEL] = 96; trk[1].p[P_PAN] = -20;
    trk_init_sound(&trk[2], ENGI_FMX, 2u);
    trk[2].p[P_E2] = 61;
    parts_set_off(3u, 1u); /* Tracks 0,1,2 ON -> mask 0x07 */
    song.g[G_SYNC] = PT_LAYER;
    song.g[G_RSIZE] = 81;
    song.g[G_RTYPE] = 13; /* BDS:DT */
    mifx.pitch = 5; mifx.dens = 64u;
    ul_smat[0][39].src = 2u; ul_smat[0][39].dst = 1u; ul_smat[0][39].amt = 55; ul_smat[0][39].flags = 0u;
    ul_kmpx_cfg[1][0].morph = 44u;
    ul_nlock[0][0].note = 64u; ul_nlock[0][0].cut_off = -19; ul_nlock[0][0].active = 1u;
    ul_arp_cfg[0].euclid_k = 11u;
    ul_mac_v[0][0] = 85;
    {
        ul_ulp3_opts_t opts;
        memset(&opts, 0, sizeof opts);
        opts.routing_mode = PT_LAYER;
        opts.include_steps = 1u;
        opts.key_lo[0] = 24u; opts.key_hi[0] = 72u; opts.vel_lo[0] = 10u; opts.vel_hi[0] = 120u; opts.transpose[0] = -12;
        opts.key_lo[1] = 48u; opts.key_hi[1] = 108u; opts.vel_lo[1] = 1u; opts.vel_hi[1] = 127u; opts.transpose[1] = 0;
        opts.key_lo[2] = 36u; opts.key_hi[2] = 96u; opts.vel_lo[2] = 1u; opts.vel_hi[2] = 127u; opts.transpose[2] = 7;

        uint32_t ulp3_len = ulp3_build_from_track_mask(parts_on_mask(), &opts, "HYBRID LAYER", "LEON", "PAD,ARP", CAT2_POLY,
                                                       ulp3_buf, sizeof ulp3_buf);
        check("ULP3 build succeeds", ulp3_len > ULP3_HDR_SZ && memcmp(ulp3_buf, "ULP3", 4u) == 0);
        check("ULP3 header nparts=3, mode=PT_LAYER", ulp3_buf[6] == 3u && ulp3_buf[7] == PT_LAYER);

        reset_workstation();
        check("ULP3 apply succeeds", ulp3_apply(ulp3_buf, ulp3_len) == 1);
        check("ULP3 restored 3 engines",
              trk[0].eng_req == ENGI_SURGE && trk[1].eng_req == ENGI_VITALIS &&
              trk[2].eng_req == ENGI_HYPER8); /* ENGI_FMX (46) resolves to canonical ENGI_HYPER8 (55) */
        check("ULP3 restored params & pan", trk[0].p[P_ED_FLT] == 14 && trk[1].p[P_PAN] == -20 && trk[2].p[P_E2] == 61);
        check("ULP3 restored SMAT slot 39 + KMPX + NLock",
              ul_smat[0][39].amt == 55 && ul_kmpx_cfg[1][0].morph == 44u && ul_nlock[0][0].cut_off == -19);
        check("ULP3 restored FXGL + ARPP + steps",
              song.g[G_RSIZE] == 81 && song.g[G_RTYPE] == 13 && mifx.pitch == 5 &&
              trk[0].p[P_AMODE] == 2 && ul_arp_cfg[0].euclid_k == 11u && trk[0].step[0].note[0] == 60u);
        check("ULP3 meta state", ul_ulp3_state.valid == 1u && ul_ulp3_state.nparts == 3u &&
              ul_ulp3_state.part[0].key_lo == 24u && ul_ulp3_state.part[0].transpose == -12 &&
              memcmp(ul_ulp3_state.name, "HYBRID LAYER", 12u) == 0);
    }

    /* 4. ED_CRV op 87 Multiplexer + Reserved 88/89 + MIN 1 PART ON */
    {
        uint8_t a[600];
        uint32_t wn;

        /* Reserved ops 88 / 89 */
        wn = send_crv_op(88u, 0, 0u);
        check("op 88 reserved rc=1", wn >= 8u && host_wire[5] == 88u && host_wire[6] == 1u);
        wn = send_crv_op(89u, 0, 0u);
        check("op 89 reserved rc=1", wn >= 8u && host_wire[5] == 89u && host_wire[6] == 1u);

        /* ns=2 & ns=3 reserved info probes */
        a[0] = 2u; a[1] = 0u;
        wn = send_crv_op(87u, a, 2u);
        check("op 87 ns=2 rc=0 probe", wn >= 10u && host_wire[5] == 87u && host_wire[6] == 2u && host_wire[8] == 0u);
        a[0] = 3u; a[1] = 0u;
        wn = send_crv_op(87u, a, 2u);
        check("op 87 ns=3 rc=0 probe", wn >= 9u && host_wire[5] == 87u && host_wire[6] == 3u && host_wire[8] == 0u);

        /* ns=4 track enable/disable + MIN 1 PART ON */
        reset_workstation();
        a[0] = 4u; a[1] = 0u;
        wn = send_crv_op(87u, a, 2u);
        {
            const uint8_t exp_off = (NTRK > 4u) ? 0xF0u : 0x00u;
            const uint8_t exp_on  = 0x0Fu;
            check("op 87 ns=4 sub=0 NTRK & default off_mask",
                  wn >= 15u && host_wire[5] == 87u && host_wire[6] == 4u && host_wire[8] == 0u &&
                  host_wire[9] == NTRK &&
                  host_wire[10] == (exp_off & 0x7Fu) && host_wire[11] == ((exp_off >> 7) & 1u) &&
                  host_wire[12] == (exp_on & 0x7Fu) && host_wire[13] == ((exp_on >> 7) & 1u));
        }

        for (uint8_t ti = 1u; ti < NTRK; ti++) {
            a[0] = 4u; a[1] = 1u; a[2] = ti; a[3] = 1u; /* OFF */
            wn = send_crv_op(87u, a, 4u);
            check("op 87 ns=4 sub=1 turn track OFF", host_wire[8] == 0u);
        }
        /* Attempt to turn T0 OFF when it's the last ON track */
        a[0] = 4u; a[1] = 1u; a[2] = 0u; a[3] = 1u;
        wn = send_crv_op(87u, a, 4u);
        check("op 87 ns=4 sub=1 MIN 1 PART ON blocks last track", host_wire[8] == 1u && parts_on_mask() == 0x01u);

        /* Re-enable T1..NTRK-1 */
        for (uint8_t ti = 1u; ti < NTRK; ti++) {
            a[0] = 4u; a[1] = 1u; a[2] = ti; a[3] = 0u; /* ON */
            send_crv_op(87u, a, 4u);
        }
        check("op 87 ns=4 tracks re-enabled", parts_off_mask() == 0u);

        /* ns=1 NOTE LOCK v2 forwarding */
        a[0] = 1u; a[1] = 0u; a[2] = 0u; a[3] = 1u; /* sub=0 get var 1 on T0 */
        wn = send_crv_op(87u, a, 4u);
        check("op 87 ns=1 forwards to NOTE LOCK v2",
              wn > 12u && host_wire[5] == 87u && host_wire[6] == 0u && host_wire[7] == 0u && host_wire[8] == 1u);

        /* ns=0: .f12 chunked export (sub=3) -> reset -> chunked upload (sub=1) -> apply (sub=2) */
        song.g[G_BPM] = 151;
        ul_smat[0][39].amt = 91; ul_smat[0][39].flags = 0u;
        a[0] = 0u; a[1] = 0u;
        wn = send_crv_op(87u, a, 2u);
        check("op 87 ns=0 sub=0 capabilities", wn >= 22u && host_wire[8] == 0u && host_wire[10] == NTRK);
        uint32_t cap21 = read_u21_reply(11u);
        uint32_t f12_qsz = read_u21_reply(14u);
        check("op 87 ns=0 sub=0 cap == 262144 & f12_sz > 16", cap21 == 262144u && f12_qsz > F12_HDR_SZ);

        uint32_t off = 0u, got_len = 0u;
        while (1) {
            a[0] = 0u; a[1] = 3u;
            a[2] = (uint8_t)(off & 0x7Fu);
            a[3] = (uint8_t)((off >> 7) & 0x7Fu);
            a[4] = (uint8_t)((off >> 14) & 0x7Fu);
            a[5] = 0u; a[6] = 1u; /* req = 128 */
            wn = send_crv_op(87u, a, 7u);
            if (wn < 17u || host_wire[8] != 0u) { got_len = 0u; break; }
            uint32_t tot = read_u21_reply(9u);
            uint32_t actual = (uint32_t)host_wire[15] | ((uint32_t)host_wire[16] << 7);
            if (actual == 0u) { got_len = tot; break; }
            uint32_t dec = unpack7_reply(host_wire + 17u, wn - 18u, wire_xfer + off, actual);
            if (dec != actual) { got_len = 0u; break; }
            off += actual;
            if (off >= tot) { got_len = tot; break; }
        }
        check("op 87 ns=0 sub=3 exported .f12 matches proj_save_f12", got_len == f12_qsz && off == f12_qsz);

        reset_workstation();
        check("reset cleared BPM before op87 sub=1/2", song.g[G_BPM] != 151);

        uint32_t seq = 0u, rx_pos = 0u, up_ok = 1u;
        while (rx_pos < got_len) {
            uint32_t clen = (got_len - rx_pos) > 224u ? 224u : (got_len - rx_pos);
            uint32_t plen;
            a[0] = 0u; a[1] = 1u;
            a[2] = (uint8_t)(seq & 0x7Fu);
            a[3] = (uint8_t)((seq >> 7) & 0x7Fu);
            a[4] = (uint8_t)(clen & 0x7Fu);
            a[5] = (uint8_t)((clen >> 7) & 0x7Fu);
            plen = pack7_bytes(wire_xfer + rx_pos, clen, a + 6u);
            wn = send_crv_op(87u, a, 6u + plen);
            if (wn < 14u || host_wire[8] != 0u) { up_ok = 0u; break; }
            rx_pos += clen;
            seq++;
        }
        check("op 87 ns=0 sub=1 uploaded .f12 chunks", up_ok && rx_pos == got_len);

        a[0] = 0u; a[1] = 2u;
        wn = send_crv_op(87u, a, 2u);
        check("op 87 ns=0 sub=2 applied .f12",
              wn >= 12u && host_wire[8] == 0u && song.g[G_BPM] == 151 && ul_smat[0][39].amt == 91);

        /* ns=0: ULP3 export (sub=5) -> reset -> ULP3 upload/apply (sub=4) */
        trk_init_sound(&trk[0], ENGI_VITALIS, 0u);
        trk[0].p[P_ED_FLT] = 13;
        off = 0u; got_len = 0u;
        while (1) {
            a[0] = 0u; a[1] = 5u;
            a[2] = (uint8_t)(off & 0x7Fu);
            a[3] = (uint8_t)((off >> 7) & 0x7Fu);
            a[4] = (uint8_t)((off >> 14) & 0x7Fu);
            a[5] = 0u; a[6] = 1u; /* req = 128 */
            a[7] = 0x03u; /* T0+T1 */
            wn = send_crv_op(87u, a, 8u);
            if (wn < 17u || host_wire[8] != 0u) { got_len = 0u; break; }
            uint32_t tot = read_u21_reply(9u);
            uint32_t actual = (uint32_t)host_wire[15] | ((uint32_t)host_wire[16] << 7);
            if (actual == 0u) { got_len = tot; break; }
            uint32_t dec = unpack7_reply(host_wire + 17u, wn - 18u, wire_xfer + off, actual);
            if (dec != actual) { got_len = 0u; break; }
            off += actual;
            if (off >= tot) { got_len = tot; break; }
        }
        check("op 87 ns=0 sub=5 exported ULP3", got_len > ULP3_HDR_SZ && memcmp(wire_xfer, "ULP3", 4u) == 0);

        reset_workstation();
        seq = 0u; rx_pos = 0u; up_ok = 1u;
        uint32_t applied_flag = 0u;
        while (rx_pos < got_len) {
            uint32_t clen = (got_len - rx_pos) > 224u ? 224u : (got_len - rx_pos);
            uint32_t fin = (rx_pos + clen >= got_len) ? 1u : 0u;
            uint32_t plen;
            a[0] = 0u; a[1] = 4u;
            a[2] = (uint8_t)(seq & 0x7Fu);
            a[3] = (uint8_t)((seq >> 7) & 0x7Fu);
            a[4] = (uint8_t)(clen & 0x7Fu);
            a[5] = (uint8_t)((clen >> 7) & 0x7Fu);
            a[6] = (uint8_t)fin;
            plen = pack7_bytes(wire_xfer + rx_pos, clen, a + 7u);
            wn = send_crv_op(87u, a, 7u + plen);
            if (wn < 15u || host_wire[8] != 0u) { up_ok = 0u; break; }
            applied_flag = host_wire[14];
            rx_pos += clen;
            seq++;
        }
        check("op 87 ns=0 sub=4 loaded & applied ULP3",
              up_ok && applied_flag == 1u && trk[0].eng_req == ENGI_VITALIS && trk[0].p[P_ED_FLT] == 13);
    }

    /* 5. fs1 /data/projects/*.f12 & /data/presets/*.u3p path & handler checks */
    {
        char pbuf[128];
        fs1_build_path(pbuf, sizeof pbuf, FS1_KIND_PROJ, "demo.f12");
        check("fs1_build_path .f12", strcmp(pbuf, "/data/projects/demo.f12") == 0);
        fs1_build_path(pbuf, sizeof pbuf, FS1_KIND_PRST, "stack.u3p");
        check("fs1_build_path .u3p", strcmp(pbuf, "/data/presets/stack.u3p") == 0);

        reset_workstation();
        song.g[G_BPM] = 123;
        uint32_t pb = proj_save_f12(fs1.buf, FS1_BUF_CAP);
        reset_workstation();
        fs1.job_kind = FS1_KIND_PROJ;
        fs1_on_read_done(FS1_OK, pb);
        check("fs1_on_read_done .f12 loads project", song.g[G_BPM] == 123);

        reset_workstation();
        trk_init_sound(&trk[0], ENGI_SURGE, 1u);
        uint32_t ub = ulp3_build_from_track_mask(0x03u, 0, "FS1U3", 0, 0, 0, fs1.buf, FS1_BUF_CAP);
        reset_workstation();
        fs1.job_kind = FS1_KIND_PRST;
        fs1_on_read_done(FS1_OK, ub);
        check("fs1_on_read_done .u3p applies ULP3", trk[0].eng_req == ENGI_SURGE);
    }

    printf("RESULT: %u passed, %u failed\n", g_pass, g_fail);
    return g_fail ? 1 : 0;
}
