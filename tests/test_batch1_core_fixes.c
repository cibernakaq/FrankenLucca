/* SPDX-License-Identifier: GPL-3.0-only
 * Host verification for Batch 1 — Track 1A (Core C Fixes):
 *   1. RST button preset_base capture across loads/boot, P_LEVEL/P_MUTE safety,
 *      extended FX/synth state reset, ED_CRV op 116 track a[2], MASTER zero-lock fix
 *   2. FAV persistence across all NENGINES (incl. Surge / >=14) + external .ulp2 FNV-1a hashes,
 *      browser touch star/card tap, waypoints stationary long-press save, ED_CRV op 86
 *   3. SEQ > LIVE GEN > CHORD > STRUM sample-staggered scheduling via skiff strum
 *   4. GEN 1/2 non-destructive preview + audition vs explicit PRINT TO STEP + UNDO_PAT
 *   5. SEQARP empty STEP clarity (plays held notes cleanly without phantom motif)
 *   6. Firmware LCD default VIVID (ux.tone == 0, menu_get(MI_TONE) == 0, "VIVID")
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

/* OTA / Flash stubs */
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

static uint8_t host_wire[512];
static uint32_t host_wire_n = 0u;
static void host_drain(void)
{
    while (so_r != so_w) {
        uint32_t p = sx_out_q[so_r++ % SXQ], cin = p & 15u, i;
        uint32_t n = cin == 4u || cin == 7u ? 3u : cin == 6u ? 2u : 1u;
        for (i = 0; i < n && host_wire_n < sizeof host_wire; i++)
            host_wire[host_wire_n++] = (uint8_t)(p >> (8u * (i + 1u)));
    }
}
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
    memset(ul_ar_cfg, 0, sizeof ul_ar_cfg);
    memset(ul_mseg_cfg, 0, sizeof ul_mseg_cfg);
    memset(ul_xyz_cfg, 0, sizeof ul_xyz_cfg);
    memset(ul_preset_base, 0, sizeof ul_preset_base);
    memset(&favorites, 0, sizeof favorites);
    memset(&fs1, 0, sizeof fs1);
    memset(&ts_cfg, 0, sizeof ts_cfg);
    memset(&ts_rt, 0, sizeof ts_rt);
    memset(&ul_arp_cfg, 0, sizeof ul_arp_cfg);
    memset(&ul_arp_rt, 0, sizeof ul_arp_rt);
    memset(sk_strum_q, 0, sizeof sk_strum_q);
    memset(sgen_prev_valid, 0, sizeof sgen_prev_valid);
    memset(sgen_prev_steps, 0, sizeof sgen_prev_steps);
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
    ui.home = 1u;
    ui.force = 1u;
    ul_lay.host_w = 480u;
    ul_lay.host_h = 360u;
    ul_lay_sync();
    events_block(CTL);
}

static uint32_t send_crv(uint8_t op, const uint8_t *args, uint32_t nargs)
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

static int32_t find_page_by_graph(uint32_t g)
{
    uint32_t i;
    for (i = 0u; i < NPAGES; i++)
        if (PAGES[i].graph == g)
            return (int32_t)i;
    return -1;
}

static void test_fix1_rst_and_master(void)
{
    uint32_t lib_idx = 0xFFFFFFFFu;
    ul_ulp1_rec_t rec;
    uint32_t wn;
    int32_t pg_mix;

    printf("[1] Fix 1: RST preset_base capture, level/mute safety, extended reset, MASTER lock...\n");
    reset_env();

    /* Capture after quick_recall_load */
    trk[0].p[P_E0] = 91;
    quick_recall_save(0u);
    trk[0].p[P_E0] = 12;
    ul_preset_base[0].valid = 0u;
    check("quick_recall_load returns 1 and captures ul_preset_base",
          quick_recall_load(0u) == 1 && ul_preset_base[0].valid == 1u && ul_preset_base[0].p[P_E0] == 91);

    /* Capture after external fs1_lib_apply & verify P_LEVEL / P_MUTE / extended state on RST */
    memset(&rec, 0, sizeof rec);
    memcpy(rec.magic, "ULP1", 4u);
    rec.engine = (uint8_t)(ENGI_SURGE % NENGINES);
    rec.e[0] = 77;
    rec.ins3[0] = 2u; rec.ins3[3] = 55u; rec.ins3[4] = 80u;
    memcpy(rec.name, "SURGE TEST", 10u);
    check("fs1_lib_import_mem succeeds for external preset",
          fs1_lib_import_mem((const uint8_t *)&rec, sizeof rec, "SURGE TEST", &lib_idx) >= 0 &&
          lib_idx < fs1_lib_count());
    song.sel = 2u;
    ul_preset_base[2].valid = 0u;
    check("fs1_lib_apply sets ext_lib and captures ul_preset_base[2]",
          fs1_lib_apply(&trk[2], lib_idx) == 1 &&
          ul_preset_base[2].valid == 1u &&
          ext_lib_of(&trk[2]) == lib_idx);

    /* Mutate track 2 extended configs + intentionally poison P_LEVEL=0, P_MUTE=1, master_q12=0 */
    trk[2].p[P_E0] = 15;
    trk[2].p[P_LEVEL] = 0;
    trk[2].p[P_MUTE] = 1;
    ul_ins3[2].mix = 120u;
    ul_voc_cfg[2].mix = 90u;
    ul_dual_cfg[2].mix = 95u;
    ul_smat[2][0].amt = 88;
    ul_preset_base[2].p[P_LEVEL] = 0; /* simulate stale 0 base level */
    song.sel = 0u; /* different selected track than op 116 target track 2 */
    trk[0].p[P_E0] = 33;
    song.master_q12 = 0;
    ul_master_pot_sync = 0;

    {
        uint8_t args[2] = {2u, 2u}; /* mode=2 full reset, track=2 */
        wn = send_crv(116u, args, 2u);
    }
    check("op 116 honors a[2]=2 track index in reply", wn >= 11u && host_wire[6] == 2u && host_wire[7] == 2u && host_wire[8] == 0u);
    check("op 116 RST restores track 2 external E0 and leaves track 0 untouched",
          trk[2].p[P_E0] == ul_preset_base[2].p[P_E0] && trk[2].p[P_E0] > 0 && trk[0].p[P_E0] == 33);
    if (trk[2].p[P_E0] != ul_preset_base[2].p[P_E0] || trk[0].p[P_E0] != 33)
        printf("    DIAG fix1: trk2.e0=%d base2.e0=%d trk0.e0=%d\n", trk[2].p[P_E0], ul_preset_base[2].p[P_E0], trk[0].p[P_E0]);
    check("RST restores extended state (ins3/voc/dual/smat)",
          ul_ins3[2].mix == 80u && ul_voc_cfg[2].mix == 0u && ul_dual_cfg[2].mix == 0u && ul_smat[2][0].amt == 0);
    check("RST never leaves track P_LEVEL=0 or P_MUTE=1",
          trk[2].p[P_LEVEL] >= 80 && trk[2].p[P_MUTE] == 0);
    check("RST restores audible nominal song.master_q12 when zero/unlocked",
          song.master_q12 > 0 && ul_master_pot_sync < 0);

    /* MIXER page RST protection check */
    pg_mix = find_page_by_graph(GR_TRK);
    check("MIXER page exists", pg_mix >= 0);
    if (pg_mix >= 0) {
        ui.home = 0u;
        ui.page = (uint8_t)pg_mix;
        trk[0].p[P_LEVEL] = 10;
        trk[0].p[P_MUTE] = 1;
        ul_preset_base[0].p[P_LEVEL] = 0;
        ul_reset_apply(0u, 0u);
        check("MIXER page RST enforces P_LEVEL >= 80 and P_MUTE == 0",
              trk[0].p[P_LEVEL] >= 80 && trk[0].p[P_MUTE] == 0);
    }

    /* master_poll guard + op 85 val7=0 guard */
    song.master_q12 = 0;
    ul_master_pot_sync = 0;
    master_sync_adc = 512;
    host_adc_master = 512;
    master_poll();
    check("master_poll clears stale zero ul_master_pot_sync lock",
          ul_master_pot_sync == -1 && song.master_q12 > 0);
    {
        uint8_t args[2] = {0u, 0u}; /* op 85 sub 0 master=0 */
        send_crv(85u, args, 2u);
        check("op 85 setting master=0 leaves ul_master_pot_sync=-1", ul_master_pot_sync == -1);
    }

    /* project_restore_runtime captures ul_preset_base */
    memset(ul_preset_base, 0, sizeof ul_preset_base);
    {
        project_t pj;
        project_capture(&pj);
        for (uint32_t k = 0u; k < NTRK; k++) {
            pj.t[k].engine = 0u;
            pj.t[k].preset = PROJ_DEF_SOUND;
        }
        pj.sum = proj_sum(&pj);
        check("project_restore_runtime captures ul_preset_base for all tracks",
              project_restore_runtime(&pj) == 0 && ul_preset_base[0].valid == 1u && ul_preset_base[3].valid == 1u);
    }
}

static void test_fix2_favorites_all_ext_touch_wp_op86(void)
{
    uint32_t lib_idx = 0xFFFFFFFFu;
    ul_ulp1_rec_t rec;
    persist_t per;
    int32_t pg_br, pg_wp;
    uint32_t sg = 69u % NENGINES;
    const char *ext_nm = "GALAXY PLUCK";

    printf("[2] Fix 2: FAV across all engines, external FNV-1a, persistence, touch, waypoints, op 86...\n");
    reset_env();

    /* Engine 69 (or ENGI_SURGE) favorite via preset_mark */
    song.sel = 0u;
    set_engine_of(&trk[0], sg);
    apply_preset_to(&trk[0], 2u);
    trk_init_flag[0] = 0u;
    trk_ext_lib[0] = 0u;
    preset_mark(1);
    check("preset_favorite works on high engine (69 % NENGINES)", preset_favorite() == 1 && favorite_has(sg, 2u) == 1);

    /* Surge favorite via ED_CRV op 86 sub 0 */
    {
        uint8_t args[4] = {0u, (uint8_t)(ENGI_SURGE & 0x7Fu), 4u, 1u};
        uint32_t wn = send_crv(86u, args, 4u);
        check("ED_CRV op 86 sub 0 sets ENGI_SURGE preset 4 favorite",
              wn >= 12u && host_wire[6] == 0u && host_wire[7] == 0u && host_wire[10] == 1u &&
              favorite_has(ENGI_SURGE, 4u) == 1);
    }

    /* External preset favorite via fs1_lib_apply + preset_mark + FAV list filter */
    memset(&rec, 0, sizeof rec);
    memcpy(rec.magic, "ULP1", 4u);
    rec.engine = (uint8_t)(ENGI_SURGE % NENGINES);
    memcpy(rec.name, "GALAXY PLUCK", 12u);
    fs1_lib_import_mem((const uint8_t *)&rec, sizeof rec, ext_nm, &lib_idx);
    fs1_lib_apply(&trk[1], lib_idx);
    song.sel = 1u;
    preset_mark(1);
    check("external preset favorite saved & preset_favorite() returns 1",
          preset_favorite() == 1 && favorite_has(NENGINES + 1u, lib_idx) == 1 && favorite_ext_has(ext_nm) == 1);
    if (!(preset_favorite() == 1 && favorite_has(NENGINES + 1u, lib_idx) == 1 && favorite_ext_has(ext_nm) == 1))
        printf("    DIAG ext fav: pf=%d fh=%d eh=%d el=%u lc=%u t1_user=%u t1_init=%u t1_ext=%u\n",
               preset_favorite(), favorite_has(NENGINES + 1u, lib_idx), favorite_ext_has(ext_nm),
               ext_lib_of(&trk[1]), fs1_lib_count(), trk[1].user, trk_init_flag[1], trk_ext_lib[1]);

    list_set(1u); /* FAV filter */
    check("FAV list filter keeps favorited external preset", list_keep(NENGINES + 1u, lib_idx) == 1);
    list_set(0u);

    /* Persist export / clear / import round-trip */
    settings_export(&per);
    memset(&favorites, 0, sizeof favorites);
    check("settings_import restores high engine & external FNV-1a favorites",
          settings_import(&per, (int)sizeof per) == 1 &&
          favorite_has(sg, 2u) == 1 &&
          favorite_has(ENGI_SURGE, 4u) == 1 &&
          favorite_ext_has(ext_nm) == 1);

    /* ED_CRV op 86 sub 1 (external hash toggle) & sub 2 (active track) */
    {
        uint32_t h = fav_fnv1a_32("NEBULA PAD 2");
        uint8_t args[7] = {
            1u, 1u,
            (uint8_t)(h & 0x7Fu), (uint8_t)((h >> 7) & 0x7Fu), (uint8_t)((h >> 14) & 0x7Fu),
            (uint8_t)((h >> 21) & 0x7Fu), (uint8_t)((h >> 28) & 0x0Fu)
        };
        send_crv(86u, args, 7u);
        check("ED_CRV op 86 sub 1 sets external hash favorite",
              host_wire[6] == 1u && host_wire[7] == 0u && host_wire[8] == 1u && favorite_ext_has("NEBULA PAD 2") == 1);
        args[1] = 3u; /* toggle off */
        send_crv(86u, args, 7u);
        check("ED_CRV op 86 sub 1 toggles external hash off",
              host_wire[8] == 0u && favorite_ext_has("NEBULA PAD 2") == 0);
    }

    /* Touch tap on GR_BROWSE FAV card (col 2) & row star zone (rx=220) */
    pg_br = find_page_by_graph(GR_BROWSE);
    check("GR_BROWSE page exists", pg_br >= 0);
    if (pg_br >= 0) {
        int cur_fav;
        ui.home = 0u;
        ui.page = (uint8_t)pg_br;
        ul_lay_sync();
        song.sel = 0u;
        cur_fav = preset_favorite();
        /* Card 2 tap: card area at bottom */
        {
            int32_t cx = (int32_t)ul_lay.card_x + 2 * 60 + 30;
            int32_t cy = (int32_t)ul_lay.card_y + (int32_t)ul_lay.card_h / 2;
            ul_touch_event(0, cx, cy, 0);
            ul_touch_event(2, cx, cy, 0);
        }
        check("GR_BROWSE FAV card tap toggles favorite", preset_favorite() == !cur_fav);

        /* Row 0 star hit zone in list */
        {
            uint32_t total = 0u, cur = preset_pos(&total);
            int32_t gh = (int32_t)(ul_lay.graph_h ? ul_lay.graph_h : H_GRAPH);
            uint32_t nrows = (uint32_t)clamp((gh - 6) / 17, 7, 18);
            uint32_t row0_idx = preset_visible_n(cur, total, 0u, nrows);
            uint32_t k0 = 0u, e0 = preset_at(row0_idx, &k0);
            int before = favorite_has(e0, k0);
            int32_t lx = (int32_t)ul_lay.graph_x + 220;
            int32_t ly = (int32_t)(ul_lay.graph_y ? ul_lay.graph_y : Y_GRAPH) + 10;
            ul_touch_event(0, lx, ly, 0);
            ul_touch_event(2, lx, ly, 0);
            check("GR_BROWSE list star tap toggles row favorite", favorite_has(e0, k0) == !before);
        }
    }

    /* Waypoints stationary long-press save (>500ms without MOVE jitter) */
    pg_wp = find_page_by_graph(GR_WAYPNTS);
    check("GR_WAYPNTS page exists", pg_wp >= 0);
    if (pg_wp >= 0) {
        int32_t gh = (int32_t)graph_h(), px, py, pw, ph;
        ui.home = 0u;
        ui.page = (uint8_t)pg_wp;
        ul_wp_fav_mode = 1u;
        ul_fav_save_arm = 0u;
        memset(ul_fav_slots, 0, sizeof ul_fav_slots);
        ul_fav_slots[0].valid = 1u;
        ul_fav_slots[0].p[0] = 11; /* old saved pad 0 */
        trk[0].p[P_E0] = 99;       /* current live sound we want to save cleanly */

        ul_fav_pad_rect(0u, gh, &px, &py, &pw, &ph);
        fm1_ms = 2000u;
        ul_wp_touch(GR_WAYPNTS, 0u, px + pw / 2, py + ph / 2, 480, gh);
        check("Waypoints DOWN does not prematurely overwrite live sound with old FAV",
              trk[0].p[P_E0] == 99);
        fm1_ms = 2520u; /* 520 ms elapsed with zero pointer motion */
        ul_wp_ui_graph(GR_WAYPNTS, T_BG);
        ul_wp_touch(GR_WAYPNTS, 2u, px + pw / 2, py + ph / 2, 480, gh);
        check("Waypoints stationary long-press (>=500ms) saves current sound into pad 0",
              ul_fav_slots[0].p[0] == 99);
    }
}

static uint32_t count_active_voices(const track_t *t)
{
    uint32_t i, c = 0u;
    for (i = 0u; i < NELEM(t->v); i++)
        if (t->v[i].active) c++;
    return c;
}

static void test_fix3_chord_strum_stagger(void)
{
    uint32_t c0, c_mid, c_end;
    printf("[3] Fix 3: SEQ > LIVE GEN > CHORD > STRUM sample-stagger timestamps...\n");
    reset_env();

    song.sel = 0u;
    set_engine_of(&trk[0], 0u);
    trk[0].p[P_VOICE] = V_POLY;
    trk[0].p[P_SGATE] = 100;
    trk[0].p[P_SLEN] = 16;
    ts_cfg.trk[0].mode = TS_ENG_CHORD;
    ts_cfg.trk[0].lyr_mode = TS_LYR_OVR;
    ts_cfg.trk[0].ch_prog = 0u;
    ts_cfg.trk[0].ch_hit = 1u;
    ts_cfg.trk[0].ch_oct = 0;
    ts_cfg.trk[0].ch_strum = 40u; /* 40 ms -> 1764 samples across 3 notes (0, 882, 1764) */
    ts_cfg.trk[0].ch_sdir = STRUM_DOWN;
    memset(trk[0].v, 0, sizeof trk[0].v);

    seq_play(&trk[0], 0u, div_samples(2));
    c0 = count_active_voices(&trk[0]);
    check("CHORD STRUM 40ms fires only 1st voice immediately at t=0", c0 == 1u);

    sk_strum_tick(900u); /* t = ~20.4 ms */
    c_mid = count_active_voices(&trk[0]);
    check("CHORD STRUM fires 2nd voice after half strum (~20ms)", c_mid == 2u);

    sk_strum_tick(900u); /* t = ~40.8 ms */
    c_end = count_active_voices(&trk[0]);
    check("CHORD STRUM fires 3rd voice by 40ms completion", c_end == 3u);
}

static void test_fix4_gen_preview_and_print(void)
{
    int32_t pg_g1, pg_g2;
    printf("[4] Fix 4: GEN 1/2 non-destructive preview + audition + PRINT TO STEP + UNDO_PAT...\n");
    reset_env();

    memset(trk[0].step, 0, sizeof trk[0].step);
    trk[0].step[0].time = ST_NOTE;
    trk[0].step[0].note[0] = 60u;
    trk[0].step[0].n = 1u;
    trk[0].step[0].vel = 110u;
    trk[0].step[1].time = ST_REST;
    trk[0].p[P_SLEN] = 16;

    pg_g1 = find_page_by_graph(GR_GEN);
    pg_g2 = find_page_by_graph(GR_GEN2);
    check("GR_GEN & GR_GEN2 pages exist", pg_g1 >= 0 && pg_g2 >= 0);
    if (pg_g1 >= 0 && pg_g2 >= 0) {
        ui.home = 0u;
        ui.page = (uint8_t)pg_g1;
        page_entered();
        sgenu_knob(0, 0u, 2); /* switch mode to TB3PO */
        sgenu_knob(0, 1u, 3); /* tweak density */

        check("Turning knobs on GEN leaves real trk[0].step intact",
              trk[0].step[0].time == ST_NOTE && trk[0].step[0].note[0] == 60u &&
              trk[0].step[1].time == ST_REST);
        check("Preview is valid & seq_eff_steps returns preview while on GEN",
              sgen_prev_valid[0] == 1u && sgen_prev_audition == 1u &&
              seq_eff_steps(&trk[0]) == sgen_prev_steps[0]);

        go_home();
        check("Leaving GEN to HOME restores seq_eff_steps to real STEP",
              seq_eff_steps(&trk[0]) == seq_steps(&trk[0]));

        ui.home = 0u;
        ui.page = (uint8_t)pg_g2;
        page_entered();
        check("Returning to GEN2 resumes preview audition cleanly",
              seq_eff_steps(&trk[0]) == sgen_prev_steps[0]);

        /* Explicit PRINT TO STEP */
        check("sgenu_print_to_step commits preview into STEP with UNDO_PAT",
              sgenu_print_to_step(&trk[0]) == 1 &&
              memcmp(trk[0].step, sgen_prev_steps[0], sizeof trk[0].step) == 0 &&
              undo.keep == 1u && (undo.what & UNDO_PAT) != 0u);

        undo_swap();
        check("UNDO after PRINT TO STEP restores original STEP pattern",
              trk[0].step[0].note[0] == 60u && trk[0].step[1].time == ST_REST);
    }
}

static void test_fix5_seqarp_empty_step(void)
{
    uint32_t list[3] = {60u, 64u, 67u};
    uint8_t out_notes[4];
    uint32_t i;

    printf("[5] Fix 5: SEQARP empty STEP arpeggiates held keys cleanly (no phantom DEF_PAT)...\n");
    reset_env();
    memset(trk[0].step, 0, sizeof trk[0].step);
    trk[0].p[P_AMODE] = AM_SEQARP;
    trk[0].p[P_AOCT] = 1;
    ul_arp_cfg[0].pat_src = 0u; /* TRK SEQ */
    ul_arp_cfg[0].step_off = 0;

    for (i = 0u; i < 3u; i++) {
        trk[0].arp_idx = (uint16_t)i;
        ul_arp_seq_fire(&trk[0], list, 3u, 3u, div_samples(2));
        out_notes[i] = trk[0].arp_note;
    }
    check("SEQARP on empty STEP outputs held notes [60, 64, 67] in order",
          out_notes[0] == 60u && out_notes[1] == 64u && out_notes[2] == 67u);
}

static void test_fix6_lcd_default_vivid(void)
{
    persist_t p;
    printf("[6] Fix 6: Firmware LCD default tone VIVID (0 / 100%%)...\n");
    reset_env();

    check("Boot defaults: ux.tone == 0 (VIVID 100%) and MI_TONE == 0",
          ux.tone == 0u && menu_get(MI_TONE) == 0u &&
          strcmp(menu_vname_disp(MI_TONE, 0u), "VIVID") == 0);

    /* Unset byte [29] == 0 in imported settings also migrates to VIVID (1 -> tone 0) */
    memset(&p, 0, sizeof p);
    p.magic = PERSIST_MAGIC;
    p.palette = palette_to_stored(0u);
    p.panel = PANEL_DEFAULT;
    p.favorites.factory[ENGI_DIGITAL][29] = 0u;
    ux.tone = 2u;
    check("settings_import defaults unset tone byte to VIVID (ux.tone=0, MI_TONE=0)",
          settings_import(&p, (int)sizeof p) == 1 && ux.tone == 0u && menu_get(MI_TONE) == 0u);
}

int main(void)
{
    printf("=== Batch 1 Track 1A Core C Fixes Verification ===\n");
    test_fix1_rst_and_master();
    test_fix2_favorites_all_ext_touch_wp_op86();
    test_fix3_chord_strum_stagger();
    test_fix4_gen_preview_and_print();
    test_fix5_seqarp_empty_step();
    test_fix6_lcd_default_vivid();
    printf("\nSUMMARY: %d passed, %d failed\n", g_pass, g_fail);
    return g_fail ? 1 : 0;
}
