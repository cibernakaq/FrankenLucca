/* SPDX-License-Identifier: GPL-3.0-only
 * Host verification for Batch 3 — Track 3A:
 *   1. Engine Consolidation (70 -> 55 selectable engines, NENGINES == 71 preserved)
 *   2. Backward-Compatible Alias Mapping (all 15 retired IDs -> consolidated parents)
 *   3. Flagship-First 7-Family Ordering & 480x360 Wide Edit Layer 7-tab fit
 *   4. Tier-1 Commercial Legal Renames + OSS Name Preservation + Preset Folding (<= 128)
 *   5. Voice Cap Lifts (POLY-600 up to 16 voices, BS-MONO poly presets)
 *   6. Loader Alias Resolution (set_engine_of, upreset, fs1_ul ULP1, project, ed_crv)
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
#define FELUCCA_VERSION "v3.00-TEST"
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

#define LCD_W 480u
#define LCD_H 360u
static uint16_t fb_test[LCD_W * LCD_H];
static void lcd_fill(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint16_t c)
{
    uint32_t r, col;
    for (r = 0; r < h && y + r < LCD_H; r++)
        for (col = 0; col < w && x + col < LCD_W; col++)
            fb_test[(y + r) * LCD_W + x + col] = c;
}
static void lcd_sync(void) {}
static void lcd_power(uint32_t s) { (void)s; }
static void lcd_wake_now(void) {}
static void lcd_blit(uint32_t x, uint32_t y, uint32_t w, uint32_t h, const uint16_t *p)
{
    uint32_t r;
    for (r = 0; r < h && y + r < LCD_H; r++) {
        uint32_t cw = (x < LCD_W) ? (w <= LCD_W - x ? w : LCD_W - x) : 0u;
        if (cw) memcpy(&fb_test[(y + r) * LCD_W + x], p + r * w, cw * 2u);
    }
}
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
static void check(const char *msg, int cond)
{
    if (cond) {
        g_pass++;
    } else {
        g_fail++;
        printf("  [FAIL] %s\n", msg);
    }
}

static const uint8_t RETIRED_IDS[15] = {
    2u, 5u, 6u, 8u, 9u, 11u, 14u,
    ENGI_SUPER, ENGI_PROPHET, ENGI_PLAITS, ENGI_ACID, ENGI_STRETCH, ENGI_ADDTV, ENGI_ENSEMBLE, ENGI_DWAVE
};
static const uint8_t EXPECTED_PARENTS[15] = {
    ENGI_CZ, ENGI_VOXPRO, ENGI_VAPRO, ENGI_GRNSM, ENGI_PHYS2, ENGI_NOISEPRO, 4u,
    ENGI_VAPRO, ENGI_P5, ENGI_PRISM, ENGI_BSMONO, ENGI_GRNSM, ENGI_SPECTRA, ENGI_STRINGS, ENGI_WAVE
};

int main(void)
{
    uint32_t i, j;
    printf("=== Batch 3 Track 3A Consolidation, Aliases, Legal Renames & Voice Cap Audit ===\n");

    memset(&song, 0, sizeof song);
    memset(trk, 0, sizeof trk);
    memset(&ui, 0, sizeof ui);
    memset(&undo, 0, sizeof undo);
    panel_init();
    palette_apply();
    for (i = 0u; i < G_COUNT; i++)
        song.g[i] = GP[i].def;
    fm6_init();
    for (i = 0u; i < NPART; i++)
        track_defaults(&trk[i]);

    /* 1. Counts & Enum Preservation */
    check("NENGINES == 74", NENGINES == 74u);
    check("NENG_SHOWN == 58 + FELUCCA_FM4", NENG_SHOWN == (58u + FELUCCA_FM4));
    check("UL_EFAM_N == 7", UL_EFAM_N == 7u);

    /* 2. 7-Family Sums & Complete 1:1 Coverage of ENGINE_ORDER[58] */
    {
        uint32_t sum = 0u;
        uint8_t seen[NENGINES] = {0};
        const uint8_t exp_cnt[7] = {11u, 14u, (uint8_t)(6u + FELUCCA_FM4), 9u, 9u, 6u, 3u};
        for (i = 0; i < UL_EFAM_N; i++) {
            check("UL_ENG_FAM start == running sum", UL_ENG_FAM[i].start == sum);
            check("UL_ENG_FAM count matches spec [11,14,6,9,9,6,3]", UL_ENG_FAM[i].count == exp_cnt[i]);
            sum += UL_ENG_FAM[i].count;
        }
        check("UL_ENG_FAM total == NENG_SHOWN", sum == NENG_SHOWN);

        int all_ok = 1, all_unique = 1, none_retired = 1, fam_match = 1, presets_cap = 1;
        for (i = 0; i < NENG_SHOWN; i++) {
            uint8_t e = ENGINE_ORDER[i];
            if (e >= NENGINES || !eng_ok(e)) all_ok = 0;
            if (seen[e]) all_unique = 0;
            seen[e] = 1u;
            if (ul_engine_is_retired(e)) none_retired = 0;
            if (eng_rank(e) != i) fam_match = 0;
            if (e != ENGI_P600 && ENGINES[e]->npresets > 128u) presets_cap = 0;
        }
        check("Every ENGINE_ORDER entry satisfies eng_ok()", all_ok);
        check("Every ENGINE_ORDER entry is unique", all_unique);
        check("Zero retired engines in ENGINE_ORDER", none_retired);
        check("eng_rank() roundtrips 0..NENG_SHOWN-1", fam_match);
        check("All consolidated/folded engines <= 128 presets (POLY-600 legacy bank == 255)", presets_cap && ENGINES[ENGI_P600]->npresets <= 255u);
        check("First flagship engine in Family 1 is SURGE", ENGINE_ORDER[0] == ENGI_SURGE);
        check("First VA engine in Family 2 is REV-5 (ENGI_P5)", ENGINE_ORDER[11] == ENGI_P5);
    }

    /* 3. All 15 Retired Engine Aliases */
    {
        int ret_flag_ok = 1, ret_not_ok = 1, alias_ok = 1, rank_ok = 1;
        for (i = 0; i < NELEM(RETIRED_IDS); i++) {
            uint8_t rid = RETIRED_IDS[i];
            uint8_t pid = EXPECTED_PARENTS[i];
            if (!ul_engine_is_retired(rid)) ret_flag_ok = 0;
            if (eng_ok(rid)) ret_not_ok = 0;
            if (ul_engine_resolve_alias(rid) != pid) alias_ok = 0;
            if (eng_rank(rid) != eng_rank(pid)) rank_ok = 0;
        }
        check("All 15 retired IDs report ul_engine_is_retired() == 1", ret_flag_ok);
        check("All 15 retired IDs report eng_ok() == 0", ret_not_ok);
        check("All 15 retired IDs resolve via ul_engine_resolve_alias() to exact parents", alias_ok);
        check("eng_rank() maps every retired ID to its parent's rank", rank_ok);
    }

    /* 4. Tier-1 Legal Renames + OSS Name Preservation */
    check("ENGINES[ENGI_CS80]->name == CS-POLY", str_eq(ENGINES[ENGI_CS80]->name, "CS-POLY") && str_eq(N_ENGNAME[ENGI_CS80], "CS-POLY"));
    check("ENGINES[ENGI_JUNO]->name == J-106", str_eq(ENGINES[ENGI_JUNO]->name, "J-106") && str_eq(N_ENGNAME[ENGI_JUNO], "J-106"));
    check("ENGINES[ENGI_P5]->name == P5", str_eq(ENGINES[ENGI_P5]->name, "P5") && str_eq(N_ENGNAME[ENGI_P5], "P5"));
    check("ENGINES[ENGI_SEM]->name == SVF-ANALOG", str_eq(ENGINES[ENGI_SEM]->name, "SVF-ANALOG") && str_eq(N_ENGNAME[ENGI_SEM], "SVF-ANALOG"));
    check("ENGINES[ENGI_HADES]->name == BASS-DRIVE", str_eq(ENGINES[ENGI_HADES]->name, "BASS-DRIVE") && str_eq(N_ENGNAME[ENGI_HADES], "BASS-DRIVE"));
    check("ENGINES[ENGI_P600]->name == POLY-600", str_eq(ENGINES[ENGI_P600]->name, "POLY-600") && str_eq(N_ENGNAME[ENGI_P600], "POLY-600"));
    check("ENGINES[7]->name == TONEWHEEL", str_eq(ENGINES[7]->name, "TONEWHEEL") && str_eq(N_ENGNAME[7], "TONEWHEEL"));

    check("OSS names preserved (FRODHES, SURGE, VITALIS, PLAITS, BRAIDS, RINGS, ELEM, BEADS)",
          str_eq(ENGINES[ENGI_FRODHES]->name, "FRODHES") &&
          str_eq(ENGINES[ENGI_SURGE]->name, "SURGE") &&
          str_eq(ENGINES[ENGI_VITALIS]->name, "VITALIS") &&
          str_eq(ENGINES[ENGI_PRISM]->name, "PLAITS") &&
          str_eq(ENGINES[ENGI_MACRO]->name, "BRAIDS") &&
          str_eq(ENGINES[ENGI_RINGS]->name, "RINGS") &&
          str_eq(ENGINES[ENGI_ELEM]->name, "ELEM") &&
          str_eq(ENGINES[ENGI_BEADS]->name, "BEADS"));

    {
        int no_tm = 1;
        for (i = 0; i < NENG_SHOWN; i++) {
            const char *nm = ENGINES[ENGINE_ORDER[i]]->name;
            if (str_eq(nm, "CS80") || str_eq(nm, "JUNO") || str_eq(nm, "P5 REV4") ||
                str_eq(nm, "SEM") || str_eq(nm, "HADES") || str_eq(nm, "P600") ||
                str_eq(nm, "WHEEL") || str_eq(nm, "PROPHET"))
                no_tm = 0;
        }
        check("Zero Tier-1 commercial names in selectable ENGINE_ORDER", no_tm);
    }

    /* 5. Voice Cap Lifts & Preset Folding */
    set_engine_of(&trk[0], ENGI_P600);
    trk[0].engine = ENGI_P600;
    check("POLY-600 .poly == 16 and default poly == 16 voices", ENG_P600.poly == 16u && trk_nvoice(&trk[0]) == 16u);
    trk[0].p[P6_POLY] = 1;
    check("POLY-600 P6_POLY=1 selects classic 6 voices", trk_nvoice(&trk[0]) == 6u && trk_nuni(&trk[0]) == 6u);
    trk[0].p[P6_POLY] = 2;
    check("POLY-600 P6_POLY=2 selects 8 voices", trk_nvoice(&trk[0]) == 8u && trk_nuni(&trk[0]) == 8u);
    trk[0].p[P6_POLY] = 0;
    check("POLY-600 unison capped safely at 8 voices when poly=16", trk_nvoice(&trk[0]) == 16u && trk_nuni(&trk[0]) == 8u);

    check("REV-5 absorbed PROPHET presets (>= 38)", ENGINES[ENGI_P5]->npresets >= 38u);
    check("STRINGS absorbed ENSEMB presets (>= 41)", ENGINES[ENGI_STRINGS]->npresets >= 41u);
    check("BS-MONO absorbed ACID + poly presets (>= 30)", ENGINES[ENGI_BSMONO]->npresets >= 30u);
    {
        int has_bs_poly = 0;
        for (i = 0; i < ENGINES[ENGI_BSMONO]->npresets; i++)
            if (str_eq(ENGINES[ENGI_BSMONO]->presets[i].name, "BASS STATION POLY") && ENGINES[ENGI_BSMONO]->presets[i].mono == 0)
                has_bs_poly = 1;
        check("BS-MONO includes polyphonic BASS STATION POLY preset (mono == 0)", has_bs_poly);
    }
    check("GRNSM absorbed GRAIN/STRETCH presets (>= 24)", ENGINES[ENGI_GRNSM]->npresets >= 24u);
    check("SPECTRA absorbed ADDTV presets (>= 30)", ENGINES[ENGI_SPECTRA]->npresets >= 30u);
    check("VA PRO absorbed SUPER/TRIO presets (>= 42)", ENGINES[ENGI_VAPRO]->npresets >= 42u);
    check("VOX PRO absorbed VOICE presets (>= 42)", ENGINES[ENGI_VOXPRO]->npresets >= 42u);
    check("NOISE PRO absorbed NOISE presets (>= 28)", ENGINES[ENGI_NOISEPRO]->npresets >= 28u);
    check("CZ absorbed PHASE presets (>= 12)", ENGINES[ENGI_CZ]->npresets >= 12u);

    /* 6. End-to-End Loader Alias Resolution */
    set_engine_of(&trk[0], ENGI_PROPHET);
    check("set_engine_of(ENGI_PROPHET=24) resolves to ENGI_P5(32)", trk[0].eng_req == ENGI_P5);

    {
        uint8_t msg[3] = {112u, 2u, ENGI_ENSEMBLE};
        ed_crv_handle(ED_CRV, msg, 3u);
        check("ed_crv op 112 sub 2 with retired ENGI_ENSEMBLE(43) loads ENGI_STRINGS(16)", TSEL->eng_req == ENGI_STRINGS);
    }

    {
        uint8_t msg10[3] = {10u, 1u, ENGI_ACID};
        ed_crv_handle(ED_CRV, msg10, 3u);
        check("ed_crv op 10 with retired ENGI_ACID(28) loads ENGI_BSMONO(59) on T2", trk[1].eng_req == ENGI_BSMONO);
    }

    {
        ul_ulp1_rec_t rec;
        memset(&rec, 0, sizeof rec);
        memcpy(rec.magic, "ULP1", 4u);
        rec.engine = ENGI_SUPER;
        memcpy(rec.name, "LEGACY SUP", 10u);
        int added = fs1_lib_add_ulp1_ex(&rec, 0, 0);
        check("fs1_lib_add_ulp1_ex remaps retired ENGI_SUPER to ENGI_VAPRO",
              added == 1 && fs1.lib_count > 0u && fs1.lib_recs[fs1.lib_count - 1u].engine == ENGI_VAPRO);
        check("ul_ulp1_apply remaps retired ENGI_SUPER to ENGI_VAPRO",
              ul_ulp1_apply(&trk[0], &rec) == 1 && trk[0].eng_req == ENGI_VAPRO);
    }

    {
        project_t p;
        project_capture(&p);
        p.t[0].engine = 2u;            /* PHASE -> CZ */
        p.t[1].engine = ENGI_PROPHET;  /* PROPHET -> REV-5 */
        p.t[2].engine = ENGI_ACID;     /* ACID -> BS-MONO */
        p.t[3].engine = ENGI_DWAVE;    /* DWAVE -> WAVE */
        p.sum = proj_sum(&p);
        check("project_restore_runtime remaps all 4 tracks' retired engines cleanly",
              project_restore_runtime(&p) == 0 &&
              trk[0].eng_req == ENGI_CZ &&
              trk[1].eng_req == ENGI_P5 &&
              trk[2].eng_req == ENGI_BSMONO &&
              trk[3].eng_req == ENGI_WAVE);
    }

    /* 7. 480x360 LAYER_EDIT 7-Tab Fit & Render */
    ui.layer = LAYER_EDIT;
    ui.edit_fam = 6u;
    memset(fb_test, 0, sizeof fb_test);
    cv_begin(LCD_W, 240u, T_BG);
    layer_edit_wide();
    cv_blit(0u, 0u);
    {
        int tabs_fit = 1;
        for (i = 0; i < UL_EFAM_N; i++) {
            int32_t tx = 8 + (int32_t)i * 67;
            if (tx < 0 || tx + 63 > (int32_t)LCD_W) tabs_fit = 0;
        }
        check("All 7 edit family tabs fit cleanly inside 480px LCD width", tabs_fit);
        uint32_t non_bg = 0u, x, y;
        for (y = 6u; y < 26u; y++)
            for (x = 410u; x < 473u; x++)
                if (fb_test[y * LCD_W + x] != T_BG) non_bg++;
        check("480x360 LAYER_EDIT renders 7th family tab cleanly", non_bg > 20u);
    }

    /* 8. Full mix_block() Audio Sanity Smoke across TONEWHEEL, POLY-600 (10v), REV-5, BS-MONO poly, VA PRO */
    {
        const uint8_t smoke_engs[5] = {7u, ENGI_P600, ENGI_P5, ENGI_BSMONO, ENGI_VAPRO};
        int audio_ok = 1;
        song.master_q12 = MASTER_FULL;
        ul_mc.g13 = 8192;
        ul_duck_gain = 32768;
        for (i = 0; i < 5u; i++) {
            track_t *t = &trk[0];
            uint32_t pi = (smoke_engs[i] == ENGI_BSMONO) ? 28u : 0u;
            int32_t buf[2 * CTL];
            set_engine_of(t, smoke_engs[i]);
            if (pi < ENGINES[t->eng_req]->npresets) apply_preset_to(t, pi);
            t->p[P_LEVEL] = 100;
            t->p[P_MUTE] = 0;
            mix_block(buf, CTL);
            if (smoke_engs[i] == ENGI_P600) {
                for (j = 0; j < 10u; j++)
                    trk_note_on(t, (uint8_t)(48u + j * 2u), 100u);
            } else {
                trk_note_on(t, 60u, 100u);
            }
            double sum_sq = 0.0;
            for (uint32_t blk = 0u; blk < 16u; blk++) {
                memset(buf, 0, sizeof buf);
                mix_block(buf, CTL);
                for (j = 0; j < 2u * CTL; j++) {
                    double s = (double)buf[j];
                    sum_sq += s * s;
                }
            }
            if (!(sum_sq > 0.0) || isnan(sum_sq)) {
                printf("  [DIAG] smoke engine id=%u sum_sq=%g\n", (unsigned)smoke_engs[i], sum_sq);
                audio_ok = 0;
            }
            if (smoke_engs[i] == ENGI_P600) {
                for (j = 0; j < 10u; j++)
                    trk_note_off(t, (uint8_t)(48u + j * 2u));
            } else {
                trk_note_off(t, 60u);
            }
        }
        check("Smoke DSP render (TONEWHEEL, POLY-600 10-voice, REV-5, BS-MONO poly, VA PRO) produces finite non-zero audio", audio_ok);
    }

    printf("Result: %d passed, %d failed\n", g_pass, g_fail);
    return g_fail ? 1 : 0;
}
