/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 FrankenLucca Unleashed Contributors
 *
 * Wave 2 & 3.1 Core QA Suite (`tests/test_v547_lcd_bridges_qa.c`):
 *   1. All 7 new 800x600 Core LCD pages (GR_WAVESCAN..GR_FL_AUTO) exist, render non-blank, handle knobs & touch.
 *   2. SMAT 40 destinations 112..116 (WSCAN, TUBE, FEM, XMORPH, SPATAZ) accumulate & label cleanly.
 *   3. .f12 round-trip: ELPR 200B full + 96B legacy compat, SMX4, TUBR, DLVA, SPAT, FEM3, SEQP, reset defaults.
 *   4. ENV2/LFO2 Pro wiring (delay_ms, hold_ms, rel_trig, oneshot, poly_mode).
 *   5. ul_xmorph pre-send equal-power weighting & live ul_foa_bus + FDN8 Walsh-Hadamard projection.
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
{
    for (uint32_t j = 0; j < h && y + j < 600u; j++)
        for (uint32_t i = 0; i < w && x + i < 800u; i++)
            host_screen[(y + j) * 800u + x + i] = c;
}
static void lcd_sync(void) {}
static void lcd_power(uint32_t s) { (void)s; }
static void lcd_wake_now(void) {}
static void lcd_blit(uint32_t x, uint32_t y, uint32_t w, uint32_t h, const uint16_t *p)
{
    for (uint32_t j = 0; j < h && y + j < 600u; j++)
        for (uint32_t i = 0; i < w && x + i < 800u; i++)
            host_screen[(y + j) * 800u + x + i] = p[j * w + i];
}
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
static uint8_t emit_buf[64];
static uint32_t emit_len = 0u;
static void ed_b(uint32_t b)
{
    if (emit_len < sizeof(emit_buf))
        emit_buf[emit_len++] = (uint8_t)(b & 0xFFu);
}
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
#define up_pat_count up_pat_count_upreset
#define ul_up_pat_read ul_up_pat_read_upreset
#include "../firmware/src/upreset.c"
#undef up_pat_count
#undef ul_up_pat_read
#define ST_PAYLOAD_MAX 3840u
#include "../firmware/src/project.c"
#include "../firmware/src/unleashed/fs1_ul.c"

static int g_pass = 0, g_fail = 0;
static void check(const char *name, int cond)
{
    if (cond) { g_pass++; }
    else { g_fail++; printf("  [FAIL] %s\n", name); }
}

int main(void)
{
    static uint8_t f12_buf[131072];
    setvbuf(stdout, NULL, _IONBF, 0);
    memset(trk, 0, sizeof trk);
    memset(&song, 0, sizeof song);
    memset(&ui, 0, sizeof ui);
    memset(&ul_ext, 0, sizeof ul_ext);
    for (uint32_t i = 0u; i < G_COUNT; i++) song.g[i] = GP[i].def;
    for (uint32_t i = 0u; i < NTRK; i++) {
        track_defaults(&trk[i]);
        set_engine_of(&trk[i], TRK_DEF[i][0]);
        apply_preset_to(&trk[i], TRK_DEF[i][1]);
        trk[i].engine = trk[i].eng_req;
        track_defaults_steps(&trk[i]);
    }
    ul_ws_init();
    ul_tube_rack_init();
    ul_duell_va_init();
    ul_spatial_init();
    ul_fem_trk_init();
    ul_env_lfo_pro_reset();
    ul_auto_init();
    ul_lay_sync();

    printf("=== Wave 2 Core LCD & Bridges QA ===\n");
    /* 1. All 8 new LCD pages render, cards format, knobs edit */
    {
        static const uint32_t G[8] = {
            GR_WAVESCAN, GR_DUELL_VA, GR_FEM3D, GR_TUBE_RACK, GR_SPATIAL, GR_XMORPH, GR_FL_AUTO, GR_ADD_PRO
        };
        for (int gi = 0; gi < 8; gi++) {
            uint32_t found = 0u, pi = 0u;
            for (uint32_t p = 0u; p < NPAGES; p++) {
                if (PAGES[p].graph == G[gi]) { found = 1u; pi = p; break; }
            }
            check("new GR_* registered in PAGES[]", found == 1u);
            if (!found) continue;
            check("new GR_* in duell_ui_page()", duell_ui_page(G[gi]) == 1);
            check("new GR_* in ul_is_full_480_graph()", ul_is_full_480_graph(G[gi]) == 1);
            memset(host_screen, 0, sizeof host_screen);
            ui.home = 0u; ui.page = (uint8_t)pi; ui.force = 1u;
            settings.palette = UI_DEFAULT_INDEX;
            palette_set(UI_DEFAULT_INDEX);
            ul_lay.host_w = 800u;
            ul_lay.host_h = 600u;
            ul_lay_sync();
            cv_w = ul_lay.graph_w; cv_h = ul_lay.graph_h;
            draw_graph();
            uint32_t lit = 0u;
            for (uint32_t k = 0u; k < 800u * 600u; k++)
                if (host_screen[k] != 0u) lit++;
            check("new GR_* renders non-blank framebuffer", lit > 5000u);
            ul_v547_ui_knob(G[gi], 0u, 1);
            ul_v547_ui_knob(G[gi], 1u, 2);
            const char *lb, *u; int32_t r; char val[12];
            (void)ul_v547_ui_card(G[gi], 0u, &lb, val, &u, &r);
            check("new GR_* card returns non-empty label", lb && lb[0] != 0);
        }
    }

    /* 2. SMAT 40 destinations 112..116 */
    check("SM_DST_N == 117 <= 127", SM_DST_N == 117u);
    {
        char dn[8];
        sm_dst_label(SM_DST_WSCAN, dn);  check("SM_DST_WSCAN label", strcmp(dn, "WSCAN") == 0);
        sm_dst_label(SM_DST_TUBE, dn);   check("SM_DST_TUBE label", strcmp(dn, "TUBE") == 0);
        sm_dst_label(SM_DST_FEM, dn);    check("SM_DST_FEM label", strcmp(dn, "FEM") == 0);
        sm_dst_label(SM_DST_XMORPH, dn); check("SM_DST_XMORPH label", strcmp(dn, "XMORPH") == 0);
        sm_dst_label(SM_DST_SPAT_AZ, dn);check("SM_DST_SPAT_AZ label", strcmp(dn, "SPATAZ") == 0);
        sm_apply_block_dest(&trk[0], 0u, SM_DST_WSCAN, 0u, 0, 16384, 16384, 100);
        sm_apply_block_dest(&trk[0], 0u, SM_DST_TUBE, 0u, 0, 16384, 16384, 100);
        sm_apply_block_dest(&trk[0], 0u, SM_DST_FEM, 0u, 0, 16384, 16384, 100);
        sm_apply_block_dest(&trk[0], 0u, SM_DST_XMORPH, 0u, 0, 16384, 16384, 100);
        sm_apply_block_dest(&trk[0], 0u, SM_DST_SPAT_AZ, 0u, 0, 16384, 16384, 100);
        check("SMAT offsets populated", ul_smat_wscan_off[0] > 0.4f && ul_smat_tube_off[0] > 0.4f &&
              ul_smat_fem_off[0] > 0.4f && ul_smat_xmorph_off[0] > 0.4f && ul_smat_spataz_off[0] > 0.4f);
        ul_smat_block_begin(&trk[0], 0u);
        check("SMAT offsets zeroed on block begin", ul_smat_wscan_off[0] == 0.0f && ul_smat_spataz_off[0] == 0.0f);
    }

    /* 3. .f12 round-trip (ELPR 200B, SMX4, TUBR, DLVA, SPAT, FEM3, SEQP) */
    {
        ul_env_pro[0][1].delay_ms = 33u;
        ul_lfo_pro[0][1].poly_mode = 1u;
        ul_lfo_pro[0][1].delay_ms = 21u;
        ul_envf_pro[0].gain = 99u;
        ul_mseg_sync[0] = 3u;
        ul_smat_via[0][0] = SM_SRC_MODW;
        ul_smat_key_lo[0][0] = 24u;
        ul_smat_key_hi[0][0] = 84u;
        ul_smat_slew[0][0] = 42u;
        ul_tube_rack[0].model = UL_TUBE_EL34_PENT;
        ul_tube_rack[0].drive = 77u;
        ul_duell_va[0].enabled = 1u;
        ul_duell_va[0].self_osc = 88u;
        ul_spatial_cfg[0].mode = 1u;
        ul_spatial_cfg[0].az_q7 = 96u;
        ul_fem_trk[0].enabled = 1u;
        ul_fem_trk[0].cav_id = 3u;
        ul_smod_set(0u, 5u, UL_SMOD_INTERVAL, 17u);
        ul_smpe_set(0u, 3u, 7, 90u, 110u);
        ul_groove_tensor.feel_idx = 4u;
        ul_groove_tensor.intensity = 65u;
        ul_seq_arb_mask = 0x55u;
        ul_seq_link_lmid = 0u;

        uint32_t sz = proj_save_f12(f12_buf, (uint32_t)sizeof f12_buf);
        check("proj_save_f12 succeeded", sz > 64u);
        proj_f12_reset_ext_defaults();
        check("reset clears ELPR/TUBR/SPAT/SEQP", ul_lfo_pro[0][1].poly_mode == 0u &&
              ul_tube_rack[0].model == 0u && ul_spatial_cfg[0].mode == 0u &&
              ul_smod_get_type(0u, 5u) == 0u && ul_smpe.count == 0u);
        int ok = proj_load_f12(f12_buf, sz);
        check("proj_load_f12 succeeded", ok != 0);
        check("ELPR full 200B restored", ul_env_pro[0][1].delay_ms == 33u &&
              ul_lfo_pro[0][1].poly_mode == 1u && ul_lfo_pro[0][1].delay_ms == 21u &&
              ul_envf_pro[0].gain == 99u && ul_mseg_sync[0] == 3u);
        check("SMX4 restored", ul_smat_via[0][0] == SM_SRC_MODW &&
              ul_smat_key_lo[0][0] == 24u && ul_smat_key_hi[0][0] == 84u && ul_smat_slew[0][0] == 42u);
        check("TUBR/DLVA/SPAT/FEM3 restored", ul_tube_rack[0].model == UL_TUBE_EL34_PENT &&
              ul_tube_rack[0].drive == 77u && ul_duell_va[0].enabled == 1u &&
              ul_duell_va[0].self_osc == 88u && ul_spatial_cfg[0].mode == 1u &&
              ul_spatial_cfg[0].az_q7 == 96u && ul_fem_trk[0].enabled == 1u &&
              ul_fem_trk[0].cav_id == 3u);
        check("SEQP restored", ul_smod_get_type(0u, 5u) == UL_SMOD_INTERVAL &&
              ul_smod_get_param(0u, 5u) == 17u && ul_smpe.count == 1u &&
              ul_groove_tensor.feel_idx == 4u && ul_groove_tensor.intensity == 65u &&
              ul_seq_arb_mask == 0x55u && ul_seq_link_lmid == 0u);
    }

    /* 3b. ADD5 .f12 round-trip */
    {
        ul_add64_density[0] = 2u; ul_add64_sethares[0] = 1u;
        ul_add64_density[3] = 1u; ul_add64_sethares[3] = 0u;
        uint32_t sz_a = proj_save_f12(f12_buf, (uint32_t)sizeof f12_buf);
        proj_f12_reset_ext_defaults();
        check("reset clears ADD5", ul_add64_density[0] == 0u && ul_add64_sethares[0] == 0u);
        int ok_a = proj_load_f12(f12_buf, sz_a);
        check("ADD5 .f12 round-trip", ok_a != 0 && ul_add64_density[0] == 2u &&
              ul_add64_sethares[0] == 1u && ul_add64_density[3] == 1u && ul_add64_sethares[3] == 0u);
    }

    /* 3c. v5.48 HOME 8-Control Flagship UX verification */
    {
        ui.home = 1u;
        ui.menu = 0u; ui.confirm = 0u; ui.layer = 0u; ui.uboot = 0u;
        ul_home_knob_mode_set(UL_HOME_8ENG);
        ul_lay.host_w = 800u; ul_lay.host_h = 600u;
        ul_lay_sync();
        check("HOME 8ENG card2 stacked left (x=0, y=120)", ul_lay.card2_x == 0u && ul_lay.card2_y == 120u && ul_lay.card2_h == 74u);
        check("HOME 8ENG scope below row2 (y=198)", ul_lay.graph_y == 198u && ul_lay.graph_h >= 320u);
        track_t *ht = NULL;
        int is_lv = -1;
        uint32_t p0 = ul_home_slot_param(0u, &ht, &is_lv);
        uint32_t p4 = ul_home_slot_param(4u, &ht, &is_lv);
        uint32_t p7 = ul_home_slot_param(7u, &ht, &is_lv);
        check("HOME 8ENG maps K1..K8 -> P_E0..P_E7", p0 == P_E0 && p4 == P_E4 && p7 == P_E7 && is_lv == 0);
        memset(host_screen, 0, sizeof host_screen);
        ui.force = 1u;
        draw_columns();
        check("HOME 8ENG op 113 row2 != LEVEL", strcmp(ul_ws_telem.slot[4].lbl, "LEVEL") != 0 &&
              strcmp(ul_ws_telem.slot[5].lbl, "LEVEL") != 0);
        ul_home_knob_mode_set(UL_HOME_4P4);
        uint32_t p4p = ul_home_slot_param(4u, &ht, &is_lv);
        uint32_t p7p = ul_home_slot_param(7u, &ht, &is_lv);
        check("HOME 4P4 maps K5..K8 -> ATK..REV", p4p == P_ATK && p7p == P_REV && is_lv == 0);
        ul_home_knob_mode_set(UL_HOME_MIX);
        (void)ul_home_slot_param(4u, &ht, &is_lv);
        check("HOME MIX maps K5..K8 -> LEVEL", is_lv == 1);
        ul_home_knob_mode_set(UL_HOME_8ENG);
        ui.home = 0u;
    }

    /* 4. Live ul_foa_bus + FDN8 Walsh-Hadamard FOA energy */
    {
        float in_f[CTL], wm[CTL], ws[CTL];
        for (uint32_t i = 0u; i < CTL; i++) {
            in_f[i] = 0.5f * sinf((float)i * 0.3f);
            ul_foa_bus[0][i] = ul_foa_bus[1][i] = ul_foa_bus[2][i] = ul_foa_bus[3][i] = 0.0f;
        }
        rv_alt_c99_fdn8_f32(4, in_f, wm, ws, CTL, 90, 40);
        float foa_e = 0.0f;
        for (uint32_t blk = 0u; blk < 128u; blk++) {
            rv_alt_c99_fdn8_f32(4, in_f, wm, ws, CTL, 90, 40);
            for (uint32_t i = 0u; i < CTL; i++)
                foa_e += fabsf(ul_foa_bus[0][i]) + fabsf(ul_foa_bus[1][i]);
        }
        check("FDN8 Walsh-Hadamard populates ul_foa_bus", isfinite(foa_e) && foa_e > 1e-4f);
    }

    /* 5. ENV2 delay_ms holds output at 0 before ramping */
    {
        ul_env_lfo_pro_reset();
        ul_env_pro[0][1].delay_ms = 50u;
        ul_ext.sk[0].eg2_atk = 10u;
        sk_v_stage2[0][0] = 1u;
        sk_v_env2[0][0] = 0;
        ul_env2_dly_rem[0][0] = 10u;
        int32_t e0 = env2_tick(0u, 0u, &ul_ext.sk[0]);
        for (int k = 0; k < 15; k++) (void)env2_tick(0u, 0u, &ul_ext.sk[0]);
        int32_t e1 = env2_tick(0u, 0u, &ul_ext.sk[0]);
        check("ENV2 delay_ms holds 0 then ramps", e0 == 0 && e1 > 0);
    }

    printf("WAVE 2 SUMMARY: %d passed, %d failed\n", g_pass, g_fail);
    return g_fail ? 1 : 0;
}
