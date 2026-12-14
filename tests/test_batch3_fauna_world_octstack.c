/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * Batch 3 Track 3C Verification:
 *   1) FAUNA Pro + MYTHOS sub-bank (192-sample trachea, F3 formant, click-train,
 *      subglottal chaos/growl, all 67 presets RMS 0.10-0.28, peak < 0.85, 0 NaN/clip)
 *   2) World Musical Traditions Presets (PHYS 2 16-voice poly, ELEM, RINGS) +
 *      Microtonal World Scales (ts_scales.h 73 scales & ul_scala.c World Pack)
 *   3) SCL > CHORD > OCT STACK (CHORD_MAX=12, CHRD=OFF & CHRD=MAJ7/MEM,
 *      0..127 bounds, deduplication, panel keys & MIDI note-on/off -> 0 stuck notes)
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
#define FELUCCA_ID "FM-1_112"
#define FL_IN(o, n, lo, hi) ((o) >= (lo) && (o) <= (hi) && (n) <= (hi) - (o))
#ifndef FELUCCA_VERSION
#define FELUCCA_VERSION "v1.12"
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

static void reset_all(void)
{
    uint32_t i;
    memset(&song, 0, sizeof song);
    memset(trk, 0, sizeof trk);
    memset(&chain, 0, sizeof chain);
    chain_defaults(&chain_config);
    memset(&ui, 0, sizeof ui);
    memset(&favorites, 0, sizeof favorites);
    memset(&settings, 0, sizeof settings);
    settings_init();
    memset(&ul_ext, 0, sizeof ul_ext);
    ul_ext_ins2_normalize();
    memset(&fx, 0, sizeof fx);
    memset(&hl, 0, sizeof hl);
    memset(dly_buf, 0, sizeof dly_buf);
    memset(eng_mem, 0, sizeof eng_mem);
    memset(eng_mem_owner, 0, sizeof eng_mem_owner);
    memset(ins, 0, sizeof ins);
    memset(ins_ul, 0, sizeof ins_ul);
    memset(ul_vitalis_dual, 0, sizeof ul_vitalis_dual);
    memset(ul_lfo_v100, 0, sizeof ul_lfo_v100);
    memset(ul_draw_flt, 0, sizeof ul_draw_flt);
    memset(ul_ins_v100, 0, sizeof ul_ins_v100);
    memset(&ul_scene_mat, 0, sizeof ul_scene_mat);
    memset(ul_user_dsp_cfg, 0, sizeof ul_user_dsp_cfg);
    memset(ul_smat, 0, sizeof ul_smat);
    memset(ul_smat_has, 0, sizeof ul_smat_has);
#ifdef UNLEASHED_UL_V220_ENGINES_H
    memset(ul_v220_hex_fallback, 0, sizeof ul_v220_hex_fallback);
    memset(ul_pulsar_vis, 0, sizeof ul_pulsar_vis);
    memset(ul_scanned_vis, 0, sizeof ul_scanned_vis);
    memset(ul_neural_vis, 0, sizeof ul_neural_vis);
#endif
    memset(ul_ain_ring, 0, sizeof ul_ain_ring);
    ul_ain_w = 0u;
    ul_ain_r = 0u;
    memset(grn_live_buf, 0, sizeof grn_live_buf);
    memset(grn_live_w, 0, sizeof grn_live_w);
    ul_scala_cnt = 0u;
    fm6_init();
    mi_cld_clear();
    mi_bds_clear();
    mi_wrp_reset(0u);
    mi_wrp_vocoder_reset(0u);
    mi_bsv_rev_init(0u);
    for (i = 0u; i < G_COUNT; i++)
        song.g[i] = GP[i].def;
    for (i = 0u; i < NTRK; i++) {
        track_defaults(&trk[i]);
        trk[i].p[P_LEVEL] = (i == 0u) ? 104 : 0;
    }
    song.g[G_BPM] = 120;
    song.master_q12 = MASTER_FULL;
    ul_mc.g13 = 8192;
    ul_duck_gain = 32768;
    ul_blk_id = 1u;
    dul_x0x_blk_seen = 0u;
    dul_x0x_mask = 0u;
    dul_x0x_done = 0u;
    x0x_off();
    panic_req = 0u;
    transport_req = 0u;
}

static void trk_init_sound(track_t *t, uint32_t e, uint32_t pi)
{
    int32_t warm[2 * CTL];
    set_engine_of(t, e);
    if (pi == PRESET_INIT_SLOT) {
        clean_engine_of(t);
    } else {
        apply_preset_to(t, pi);
    }
    t->engine = t->eng_req;
    mix_block(warm, CTL);
}

static void render_note_1s(uint32_t e, uint32_t pi, uint32_t note,
                           float *out_rms, float *out_pk, int *out_nan, int *out_clip)
{
    enum { NBLK = 1378 };
    int32_t lr[2 * CTL];
    double sum_sq = 0.0;
    float pk = 0.0f;
    int nan_c = 0, clp_c = 0;
    uint32_t b, i;

    reset_all();
    trk_init_sound(&trk[0], e, pi);
    trk_note_on(&trk[0], note, 110u);

    for (b = 0u; b < NBLK; b++) {
        if (b == 344u || b == 689u || b == 1033u) {
            trk_note_off(&trk[0], note);
            trk_note_on(&trk[0], note, 110u);
        }
        ul_blk_id++;
        mix_block(lr, CTL);
        for (i = 0u; i < 2u * CTL; i++) {
            float s = (float)lr[i] / 32768.0f;
            int32_t ab = lr[i] < 0 ? -lr[i] : lr[i];
            if (!isfinite(s)) {
                nan_c++;
                continue;
            }
            if (fabsf(s) >= 0.98f || ab > 32767)
                clp_c++;
            if (fabsf(s) > pk)
                pk = fabsf(s);
            sum_sq += (double)s * (double)s;
        }
    }
    *out_rms = (float)sqrt(sum_sq / (double)(NBLK * 2u * CTL));
    *out_pk = pk;
    *out_nan = nan_c;
    *out_clip = clp_c;
}

static uint32_t count_active_gates(const track_t *t)
{
    uint32_t i, c = 0u;
    for (i = 0u; i < NVOICE; i++)
        if (t->v[i].gate)
            c++;
    return c;
}

static int find_preset_by_name(uint32_t eng, const char *name)
{
    const engine_t *e = ENGINES[eng];
    uint32_t i;
    for (i = 0u; i < e->npresets; i++) {
        if (strcmp(e->presets[i].name, name) == 0)
            return (int)i;
    }
    return -1;
}

static int g_failures = 0;
#define CHECK(cond, msg, ...) do { \
    if (!(cond)) { \
        printf("FAIL: " msg "\n", ##__VA_ARGS__); \
        g_failures++; \
    } \
} while (0)

static void test_fauna_pro_and_mythos(void)
{
    const engine_t *e = ENGINES[ENGI_FAUNA];
    uint32_t i;
    const char *must_exist[] = {
        "GUACAMAYO", "TUCAN", "AULLADOR", "JAGUAR", "CONDOR ANDINO",
        "SIREN SONG", "DELFIN", "ORCA", "BALLENA JOROBADA", "BALLENA AZUL",
        "ABEJA", "AVISPA", "CIGARRA", "GRILLO",
        "CHIMPANCE", "GORILA SILVERBACK", "GIBON", "TITI MONO",
        "PATO", "GANSO OCA", "GALLO", "GALLINA", "BUHO",
        "LOBO", "PERRO GRANDE", "PERRO PEQUENO", "COYOTE ZORRO",
        "MYTHOS:DRAGON", "MYTHOS:KRAKEN", "MYTHOS:GRIFO", "MYTHOS:FENIX",
        "MYTHOS:BANSHEE", "MYTHOS:LEVIATAN", "MYTHOS:QUETZAL", "MYTHOS:AMARU"
    };
    double rms_sum = 0.0;
    float min_rms = 10.0f, max_rms = 0.0f, max_pk = 0.0f;

    printf("=== 1. FAUNA Pro + MYTHOS Sub-Bank (%u presets, TRACHEA_MAX=%u, sizeof=%u) ===\n",
           (unsigned)e->npresets, (unsigned)FAUNA_TRACHEA_MAX, (unsigned)sizeof(fauna_mem_t));

    CHECK(FAUNA_TRACHEA_MAX == 192u, "FAUNA_TRACHEA_MAX expected 192, got %u", (unsigned)FAUNA_TRACHEA_MAX);
    CHECK(sizeof(fauna_mem_t) <= ENG_MEM_PART, "fauna_mem_t exceeds ENG_MEM_PART");
    CHECK(e->npresets >= 67u, "FAUNA preset count expected >= 67, got %u", (unsigned)e->npresets);

    for (i = 0u; i < (uint32_t)(sizeof(must_exist) / sizeof(must_exist[0])); i++) {
        int idx = find_preset_by_name(ENGI_FAUNA, must_exist[i]);
        if (idx < 0) {
            printf("  INFO: checking exact name '%s' -> idx=%d\n", must_exist[i], idx);
        }
        CHECK(idx >= 0, "Missing FAUNA preset '%s'", must_exist[i]);
    }

    for (i = 0u; i < e->npresets; i++) {
        float rms = 0.0f, pk = 0.0f;
        int nan_c = 0, clp_c = 0;
        uint32_t note = (i >= 32u && (strstr(e->presets[i].name, "BALLENA") || strstr(e->presets[i].name, "JOROBADA") ||
                         strstr(e->presets[i].name, "GORILA") || strstr(e->presets[i].name, "MYTHOS:LEV"))) ? 42u : 60u;
        render_note_1s(ENGI_FAUNA, i, note, &rms, &pk, &nan_c, &clp_c);
        rms_sum += (double)rms;
        if (rms < min_rms) min_rms = rms;
        if (rms > max_rms) max_rms = rms;
        if (pk > max_pk) max_pk = pk;

        if (rms < 0.095f || rms > 0.285f || pk >= 0.85f || nan_c > 0 || clp_c > 0) {
            printf("  OUTLIER FAUNA[%2u] %-10s rms=%.4f pk=%.4f nan=%d clip=%d\n",
                   (unsigned)i, e->presets[i].name, rms, pk, nan_c, clp_c);
        }
        CHECK(nan_c == 0, "FAUNA[%u] %s NaN=%d", (unsigned)i, e->presets[i].name, nan_c);
        CHECK(clp_c == 0, "FAUNA[%u] %s clip=%d", (unsigned)i, e->presets[i].name, clp_c);
        CHECK(pk < 0.85f, "FAUNA[%u] %s pk=%.4f >= 0.85", (unsigned)i, e->presets[i].name, pk);
        CHECK(rms >= 0.10f && rms <= 0.28f, "FAUNA[%u] %s rms=%.4f out of [0.10, 0.28]",
              (unsigned)i, e->presets[i].name, rms);
    }
    printf("  FAUNA summary: avg_rms=%.4f min_rms=%.4f max_rms=%.4f max_pk=%.4f\n",
           (float)(rms_sum / (double)e->npresets), min_rms, max_rms, max_pk);
}

static void test_world_presets_and_scales(void)
{
    uint32_t i;
    int pi;
    float rms = 0.0f, pk = 0.0f;
    int nan_c = 0, clp_c = 0;

    printf("=== 2. World Presets (PHYS 2 16v, ELEM, RINGS) & Microtonal Scales ===\n");

    /* PHYS 2: check 16-voice polyphony + 8 World presets */
    CHECK(WG_POLY == 16u, "WG_POLY expected 16, got %u", (unsigned)WG_POLY);
    CHECK(sizeof(wg_mem_t) <= ENG_MEM_PART, "wg_mem_t exceeds ENG_MEM_PART");
    {
        const char *wg_world[] = {"ANDEAN QUENA FLUTE", "ANDEAN ZAMPONA", "TARKA REED", "NEY REED",
                                  "BANSURI FLUTE", "ERHU TWO-STRING", "SHAKUHACHI MURA", "DUDUK REED"};
        for (i = 0u; i < 8u; i++) {
            pi = find_preset_by_name(ENGI_PHYS2, wg_world[i]);
            CHECK(pi >= 0, "Missing PHYS 2 world preset %s", wg_world[i]);
            if (pi >= 0) {
                render_note_1s(ENGI_PHYS2, (uint32_t)pi, 62u, &rms, &pk, &nan_c, &clp_c);
                printf("  PHYS2 %-10s rms=%.4f pk=%.4f nan=%d clip=%d\n", wg_world[i], rms, pk, nan_c, clp_c);
                CHECK(nan_c == 0 && clp_c == 0 && pk < 0.90f && rms >= 0.08f && rms <= 0.35f,
                      "PHYS2 %s failed RMS/clip bounds", wg_world[i]);
            }
        }
        /* 16-voice simultaneous polyphony stress test on ANDEAN ZAMPONA */
        pi = find_preset_by_name(ENGI_PHYS2, "ANDEAN ZAMPONA");
        if (pi >= 0) {
            int32_t lr[2 * CTL];
            double s2 = 0.0;
            float p16 = 0.0f;
            int n16 = 0, c16 = 0;
            uint32_t b, k;
            reset_all();
            trk_init_sound(&trk[0], ENGI_PHYS2, (uint32_t)pi);
            for (k = 0u; k < 16u; k++)
                trk_note_on(&trk[0], 48u + k * 2u, 100u);
            for (b = 0u; b < 689u; b++) {
                ul_blk_id++;
                mix_block(lr, CTL);
                for (k = 0u; k < 2u * CTL; k++) {
                    float s = (float)lr[k] / 32768.0f;
                    if (!isfinite(s)) { n16++; continue; }
                    if (fabsf(s) >= 0.98f || abs(lr[k]) > 32767) c16++;
                    if (fabsf(s) > p16) p16 = fabsf(s);
                    s2 += (double)s * (double)s;
                }
            }
            printf("  PHYS2 16-voice poly stress: rms=%.4f pk=%.4f nan=%d clip=%d\n",
                   (float)sqrt(s2 / (double)(689u * 2u * CTL)), p16, n16, c16);
            CHECK(n16 == 0 && c16 == 0 && p16 < 0.92f, "PHYS2 16-voice poly clip/NaN");
        }
    }

    /* ELEM World presets */
    {
        const char *el_world[] = {"SITAR JAW", "SAROD PLUCK", "OUD LUTE", "BAGLAMA",
                                  "KORA HARP", "BALAFON", "GUZHENG", "GAMELAN"};
        for (i = 0u; i < 8u; i++) {
            pi = find_preset_by_name(ENGI_ELEM, el_world[i]);
            CHECK(pi >= 0, "Missing ELEM world preset %s", el_world[i]);
            if (pi >= 0) {
                render_note_1s(ENGI_ELEM, (uint32_t)pi, 60u, &rms, &pk, &nan_c, &clp_c);
                printf("  ELEM  %-10s rms=%.4f pk=%.4f nan=%d clip=%d\n", el_world[i], rms, pk, nan_c, clp_c);
                CHECK(nan_c == 0 && clp_c == 0 && pk < 0.90f && rms >= 0.08f && rms <= 0.35f,
                      "ELEM %s failed RMS/clip bounds", el_world[i]);
            }
        }
    }

    /* RINGS World presets */
    {
        const char *rg_world[] = {"CHARANGO", "WORLD KOTO", "TANPURA", "KALIMBA", "BONANG"};
        for (i = 0u; i < 5u; i++) {
            pi = find_preset_by_name(ENGI_RINGS, rg_world[i]);
            CHECK(pi >= 0, "Missing RINGS world preset %s", rg_world[i]);
            if (pi >= 0) {
                render_note_1s(ENGI_RINGS, (uint32_t)pi, 60u, &rms, &pk, &nan_c, &clp_c);
                printf("  RINGS %-10s rms=%.4f pk=%.4f nan=%d clip=%d\n", rg_world[i], rms, pk, nan_c, clp_c);
                CHECK(nan_c == 0 && clp_c == 0 && pk < 0.90f && rms >= 0.08f && rms <= 0.35f,
                      "RINGS %s failed RMS/clip bounds", rg_world[i]);
            }
        }
    }

    /* Microtonal World Scales (ts_scales.h + ul_scala.c) */
    CHECK(TS_MICRO_COUNT == 73u, "TS_MICRO_COUNT expected 73, got %u", (unsigned)TS_MICRO_COUNT);
    CHECK(TS_MICRO_SCALE[61].count == 5 && strcmp(TS_MICRO_NAMES[61], "ANDEAN") == 0, "ANDEAN scale slot mismatch");
    CHECK(TS_MICRO_SCALE[72].count == 7 && strcmp(TS_MICRO_NAMES[72], "KORA-W") == 0, "KORA-W scale slot mismatch");
    reset_all();
    {
        uint32_t loaded = ul_scala_load_world_pack();
        int32_t c10_shruti = ul_scala_pitch_c10(0u, 0, 0, 61u);
        int32_t c10_pelog = ul_scala_pitch_c10(1u, 0, 0, 61u);
        int32_t c10_bayati = ul_scala_pitch_c10(4u, 0, 0, 61u);
        printf("  ul_scala World Pack loaded=%u, SHRUTI deg1=%dc/10, PELOG deg1=%dc/10, BAYATI deg1=%dc/10\n",
               (unsigned)loaded, (int)c10_shruti, (int)c10_pelog, (int)c10_bayati);
        CHECK(loaded == 9u, "Expected 9 world .scl files loaded, got %u", (unsigned)loaded);
        CHECK(c10_shruti < 0, "Expected Shruti deg1 flat vs 12TET (22 cents vs 100 cents)");
        CHECK(c10_pelog > 0, "Expected Pelog deg1 sharp vs 12TET (120 cents vs 100 cents)");
        CHECK(c10_bayati > 0, "Expected Bayati deg1 quarter-tone sharp vs 12TET (150 cents vs 100 cents)");
    }
}

static void test_oct_stack(void)
{
    uint8_t out[CHORD_MAX];
    int32_t rp = 0;
    uint16_t mask = 0;
    uint32_t n, i;

    printf("=== 3. SCL > CHORD > OCT STACK (CHORD_MAX=%u) ===\n", (unsigned)CHORD_MAX);
    CHECK(CHORD_MAX == 12u, "CHORD_MAX expected 12, got %u", (unsigned)CHORD_MAX);

    reset_all();
    trk_init_sound(&trk[0], 0u, PRESET_INIT_SLOT);
    trk[0].p[P_VOICE] = V_POLY;
    trk[0].p[P_CHRD] = CH_OFF;

    /* 3a: CHRD=OFF + +1 OCT */
    chord_oct_stack_set(0u, CH_OCT_UP1);
    n = chord_make(&trk[0], 60u, out, &rp, &mask);
    CHECK(n == 2u && out[0] == 60u && out[1] == 72u, "CHRD=OFF +1 OCT failed (n=%u)", (unsigned)n);

    /* 3b: CHRD=OFF + -1 OCT */
    chord_oct_stack_set(0u, CH_OCT_DN1);
    n = chord_make(&trk[0], 60u, out, &rp, &mask);
    CHECK(n == 2u && out[0] == 48u && out[1] == 60u, "CHRD=OFF -1 OCT failed (n=%u)", (unsigned)n);

    /* 3c: CHRD=OFF + +/-1 OCT */
    chord_oct_stack_set(0u, CH_OCT_PM1);
    n = chord_make(&trk[0], 60u, out, &rp, &mask);
    CHECK(n == 3u && out[0] == 48u && out[1] == 60u && out[2] == 72u, "CHRD=OFF +/-1 OCT failed (n=%u)", (unsigned)n);

    /* 3d: CHRD=OFF + +2 OCT */
    chord_oct_stack_set(0u, CH_OCT_UP2);
    n = chord_make(&trk[0], 60u, out, &rp, &mask);
    CHECK(n == 3u && out[0] == 60u && out[1] == 72u && out[2] == 84u, "CHRD=OFF +2 OCT failed (n=%u)", (unsigned)n);

    /* 3e: CHRD=MAJ7 + +/-1 OCT -> 4 * 3 = 12 notes! */
    trk[0].p[P_CHRD] = CH_MAJ7;
    chord_oct_stack_set(0u, CH_OCT_PM1);
    n = chord_make(&trk[0], 60u, out, &rp, &mask);
    CHECK(n == 12u, "CHRD=MAJ7 +/-1 OCT expected 12 notes, got %u", (unsigned)n);
    for (i = 1u; i < n; i++)
        CHECK(out[i - 1u] < out[i] && out[i] <= 127u, "MAJ7 +/-1 OCT sort/bounds fail at %u", (unsigned)i);

    /* 3f: CH_MEM + +1 OCT with duplicate note suppression (root + 12 in mem!) */
    trk[0].p[P_CHRD] = CH_MEM;
    ul_ext.cmem[0][0] = 4u;
    ul_ext.cmem[0][1] = 12u;
    ul_ext.cmem[0][2] = 0u;
    chord_oct_stack_set(0u, CH_OCT_UP1);
    n = chord_make(&trk[0], 60u, out, &rp, &mask);
    /* {0, 4, 12} + +12 -> {0, 4, 12, 16, 24} = 5 unique notes: 60, 64, 72, 76, 84 */
    CHECK(n == 5u && out[0] == 60u && out[1] == 64u && out[2] == 72u && out[3] == 76u && out[4] == 84u,
          "CH_MEM dedup failed (n=%u)", (unsigned)n);

    /* 3g: 0..127 bounds on high/low root notes */
    trk[0].p[P_CHRD] = CH_OFF;
    chord_oct_stack_set(0u, CH_OCT_PM1);
    n = chord_make(&trk[0], 122u, out, &rp, &mask);
    CHECK(n == 2u && out[0] == 110u && out[1] == 122u, "High root 122 bounds failed (n=%u)", (unsigned)n);
    n = chord_make(&trk[0], 5u, out, &rp, &mask);
    CHECK(n == 2u && out[0] == 5u && out[1] == 17u, "Low root 5 bounds failed (n=%u)", (unsigned)n);

    /* 3h: Panel key press & release with mid-hold OCT STACK change -> 0 stuck notes! */
    reset_all();
    trk_init_sound(&trk[0], 0u, PRESET_INIT_SLOT);
    trk[0].p[P_VOICE] = V_POLY;
    trk[0].p[P_CHRD] = CH_OFF;
    song.sel = 0u;
    cext_oct_stack_set(0u, CH_OCT_PM1);
    key_on_trk(5u, 0u, 60u); /* triggers panel key 5 -> kb_chord_m[5][0] */
    CHECK(count_active_gates(&trk[0]) == 3u, "Panel key_on_trk +/-1 OCT expected 3 active voices, got %u",
          (unsigned)count_active_gates(&trk[0]));
    /* Change OCT STACK while key is held -> release must still clear original 3 voices */
    cext_oct_stack_set(0u, CH_OCT_OFF);
    key_off_trk(5u, 0u);
    CHECK(count_active_gates(&trk[0]) == 0u, "Panel key_off_trk left %u stuck voices!",
          (unsigned)count_active_gates(&trk[0]));

    /* 3i: External MIDI note-on & note-off with CHRD=MAJ7 + +/-1 OCT (12 voices) -> 0 stuck notes! */
    trk[0].p[P_CHRD] = CH_MAJ7;
    cext_oct_stack_set(0u, CH_OCT_PM1);
    midi_note_event(0u, 60u, 100u);
    CHECK(count_active_gates(&trk[0]) == 12u, "MIDI note_on MAJ7 +/-1 OCT expected 12 voices, got %u",
          (unsigned)count_active_gates(&trk[0]));
    cext_oct_stack_set(0u, CH_OCT_UP1);
    midi_note_event(0u, 60u, 0u);
    CHECK(count_active_gates(&trk[0]) == 0u, "MIDI note_off left %u stuck voices!",
          (unsigned)count_active_gates(&trk[0]));

    printf("  OCT STACK checks passed (short label for +2 OCT = '%s')\n",
           (cext_oct_stack_set(0u, CH_OCT_UP2), cext_oct_stack_short(0u)));
}

int main(void)
{
    setvbuf(stdout, NULL, _IONBF, 0);
    mi_w3_bind_fx(&ul_w3_hooks);
    mi_w3_bind_synth(&ul_w3_hooks);
#ifdef UNLEASHED_UL_V220_ENGINES_H
    mi_v220_bind_neural(&ul_v220_neural_hooks);
#endif

    test_fauna_pro_and_mythos();
    test_world_presets_and_scales();
    test_oct_stack();

    printf("\nSUMMARY: failures=%d\n", g_failures);
    return g_failures ? 1 : 0;
}
