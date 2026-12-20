/* SPDX-License-Identifier: GPL-3.0-only */
/* Per-engine DSP CPU benchmark for FrankenLucca Unleashed.
 *
 * Profiles every selectable engine (0..NENG_SHOWN-1) on 1-voice solo and
 * 4-voice chord workloads (default 64 blocks x CTL frames at 44.1 kHz),
 * reporting us/block, % of real-time block budget, and Top-15 NEON targets.
 *
 * Usage:
 *   test_dsp_cpu_bench [--csv path.csv] [--engine idx] [--blocks N]
 */
#include <math.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <time.h>
static double bench_now_us(void)
{
    struct timespec ts;
#if defined(_WIN32)
    timespec_get(&ts, TIME_UTC);
#else
    clock_gettime(CLOCK_MONOTONIC, &ts);
#endif
    return (double)ts.tv_sec * 1e6 + (double)ts.tv_nsec * 1e-3;
}

#include "../firmware/src/fl_simd.h"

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
#define FELUCCA_ID "FM-1_BENCH"
#define FL_IN(o, n, lo, hi) ((o) >= (lo) && (o) <= (hi) && (n) <= (hi) - (o))
#ifndef FELUCCA_VERSION
#define FELUCCA_VERSION "v5.22"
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
static int32_t fm1_enc_take(uint32_t e) { int32_t s = host_enc[e % 7u]; host_enc[e % 7u] = 0; return s; }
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
    memset(ul_dual_cfg, 0, sizeof ul_dual_cfg);
    memset(ul_ar_cfg, 0, sizeof ul_ar_cfg);
    memset(ul_ins3, 0, sizeof ul_ins3);
    memset(ul_mseg_cfg, 0, sizeof ul_mseg_cfg);
#ifdef UNLEASHED_UL_SHOWCASE_C
    memset(ul_showcase_active, 0, sizeof ul_showcase_active);
#endif
#ifdef UNLEASHED_UL_V220_ENGINES_H
    memset(ul_v220_hex_fallback, 0, sizeof ul_v220_hex_fallback);
    memset(ul_pulsar_vis, 0, sizeof ul_pulsar_vis);
    memset(ul_scanned_vis, 0, sizeof ul_scanned_vis);
    memset(ul_neural_vis, 0, sizeof ul_neural_vis);
#endif
#ifdef MIR_STRIDE
    memset(&mir, 0, sizeof mir);
#endif
    memset(ul_ain_ring, 0, sizeof ul_ain_ring);
    memset(grn_live_buf, 0, sizeof grn_live_buf);
    memset(grn_live_w, 0, sizeof grn_live_w);
    ul_ain_w = UL_AIN_LEN;
    ul_ain_r = UL_AIN_LEN - CTL;
    grn_live_w[0] = UL_AIN_LEN;
    fm6_init();
    mi_cld_clear();
    mi_bds_clear();
    mi_wrp_reset(0u);
    mi_wrp_vocoder_reset(0u);
    mi_bsv_rev_init(0u);
    ul_master_f32_reset_state();
    for (i = 0u; i < G_COUNT; i++) song.g[i] = GP[i].def;
    for (i = 0u; i < NTRK; i++) {
        track_defaults(&trk[i]);
        trk[i].p[P_LEVEL] = (i == 0u) ? 104 : 0;
    }
    song.g[G_BPM] = 120;
    song.master_q12 = MASTER_FULL;
    ul_mc.g13 = 8192;
    ul_duck_gain = 32768;
    ul_blk_id = 1u;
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
        trk_init_flag[trk_index(t)] = 1u;
    } else {
        apply_preset_to(t, pi);
    }
    t->engine = t->eng_req;
    mix_block(warm, CTL);
}

typedef struct {
    uint32_t eng_id;
    const char *name;
    double us_solo;
    double us_chord4;
    double rt_pct_chord4;
    int nan_cnt;
} bench_row_t;

static int cmp_row_desc(const void *a, const void *b)
{
    const bench_row_t *ra = (const bench_row_t *)a;
    const bench_row_t *rb = (const bench_row_t *)b;
    if (ra->us_chord4 < rb->us_chord4) return 1;
    if (ra->us_chord4 > rb->us_chord4) return -1;
    return 0;
}

static double bench_run_mode(uint32_t e, uint32_t pi, const uint8_t *notes, uint32_t n_notes,
                             uint32_t blocks, int *nan_out)
{
    int32_t lr[2 * CTL];
    uint32_t b, k, i;
    double t0, t1;
    fl_audio_ftz_state_t ftz;

    reset_all();
    trk_init_sound(&trk[0], e, pi);
    for (k = 0u; k < n_notes; k++)
        trk_note_on(&trk[0], notes[k], 108u);

    /* Warmup 4 blocks */
    for (b = 0u; b < 4u; b++) {
        ul_blk_id++;
        mix_block(lr, CTL);
    }

    ftz = fl_audio_ftz_enter();
    t0 = bench_now_us();
    for (b = 0u; b < blocks; b++) {
        ul_blk_id++;
        mix_block(lr, CTL);
    }
    t1 = bench_now_us();
    fl_audio_ftz_leave(ftz);

    for (i = 0u; i < CTL; i++) {
        float fl = ul_f32_out_valid ? ul_f32_out_l[i] : ((float)lr[2u * i] / 32768.0f);
        float fr = ul_f32_out_valid ? ul_f32_out_r[i] : ((float)lr[2u * i + 1u] / 32768.0f);
        if (!isfinite(fl) || !isfinite(fr)) (*nan_out)++;
    }
    return (t1 - t0) / (double)blocks;
}

static int match_engine_filter(uint32_t e, const char *spec)
{
    char *endp = NULL;
    long v;
    const char *nm;
    size_t i, slen;
    if (!spec || !spec[0]) return 1;
    v = strtol(spec, &endp, 10);
    if (endp && *endp == '\0') return ((long)e == v);
    nm = N_ENGNAME[e];
    slen = strlen(spec);
    for (; *nm; nm++) {
        for (i = 0; i < slen && nm[i]; i++) {
            char ca = nm[i], cb = spec[i];
            if (ca >= 'a' && ca <= 'z') ca = (char)(ca - 32);
            if (cb >= 'a' && cb <= 'z') cb = (char)(cb - 32);
            if (ca != cb) break;
        }
        if (i == slen) return 1;
    }
    return 0;
}

int main(int argc, char **argv)
{
    const char *csv_path = NULL;
    const char *filter_spec = NULL;
    uint32_t blocks = 64u;
    FILE *csv = NULL;
    bench_row_t rows[128];
    uint32_t nrows = 0u, r;
    int total_nans = 0;
    const double budget_us = (double)CTL * 1e6 / (double)FS; /* block duration in us */
    static const uint8_t solo_note[1] = { 60u };
    static const uint8_t chord4[4] = { 48u, 55u, 60u, 64u };

    for (int ai = 1; ai < argc; ai++) {
        if (strcmp(argv[ai], "--csv") == 0 && ai + 1 < argc) csv_path = argv[++ai];
        else if (strcmp(argv[ai], "--engine") == 0 && ai + 1 < argc) filter_spec = argv[++ai];
        else if (strcmp(argv[ai], "--blocks") == 0 && ai + 1 < argc) blocks = (uint32_t)atoi(argv[++ai]);
    }
    if (blocks < 8u) blocks = 8u;

    mi_w3_bind_fx(&ul_w3_hooks);
    mi_w3_bind_synth(&ul_w3_hooks);
#ifdef UNLEASHED_UL_V220_ENGINES_H
    mi_v220_bind_neural(&ul_v220_neural_hooks);
#endif

    if (csv_path) {
        csv = fopen(csv_path, "wb");
        if (!csv) {
            fprintf(stderr, "Cannot open CSV %s\n", csv_path);
            return 2;
        }
        fprintf(csv, "eng_id,eng_name,simd_backend,block_frames,sr,budget_us,us_solo,us_chord4,rt_pct_chord4,nan_cnt\n");
    }

    printf("=== DSP CPU Benchmark (NENG_SHOWN=%u, CTL=%u @ %uHz, budget=%.1fus, simd=%s) ===\n",
           (unsigned)NENG_SHOWN, (unsigned)CTL, (unsigned)FS, budget_us, fl_simd_backend_name());

    for (r = 0u; r < NENG_SHOWN && nrows < 128u; r++) {
        uint32_t e = eng_vis(r);
        uint32_t pi;
        int nans = 0;
        double u1, u4;
        if (!match_engine_filter(e, filter_spec)) continue;
        pi = first_showcase_preset(e);
        u1 = bench_run_mode(e, pi, solo_note, 1u, blocks, &nans);
        u4 = bench_run_mode(e, pi, chord4, 4u, blocks, &nans);
        total_nans += nans;

        rows[nrows].eng_id = e;
        rows[nrows].name = N_ENGNAME[e];
        rows[nrows].us_solo = u1;
        rows[nrows].us_chord4 = u4;
        rows[nrows].rt_pct_chord4 = (u4 / budget_us) * 100.0;
        rows[nrows].nan_cnt = nans;
        nrows++;

        if (csv) {
            fprintf(csv, "%u,\"%s\",\"%s\",%u,%u,%.2f,%.2f,%.2f,%.2f,%d\n",
                    (unsigned)e, N_ENGNAME[e], fl_simd_backend_name(),
                    (unsigned)CTL, (unsigned)FS, budget_us,
                    u1, u4, (u4 / budget_us) * 100.0, nans);
        }
    }
    if (csv) fclose(csv);

    qsort(rows, nrows, sizeof rows[0], cmp_row_desc);
    printf("\nTop %u heaviest engines (4-voice chord, %u blocks):\n",
           nrows < 15u ? (unsigned)nrows : 15u, (unsigned)blocks);
    printf("%-4s %-12s %10s %10s %9s %5s\n", "ID", "ENGINE", "SOLO(us)", "CHORD4(us)", "RT%(4v)", "NAN");
    printf("---- ------------ ---------- ---------- --------- -----\n");
    for (r = 0u; r < nrows && r < 15u; r++) {
        printf("%-4u %-12s %10.2f %10.2f %8.2f%% %5d\n",
               (unsigned)rows[r].eng_id, rows[r].name,
               rows[r].us_solo, rows[r].us_chord4, rows[r].rt_pct_chord4, rows[r].nan_cnt);
    }
    if (nrows == 0u) {
        fprintf(stderr, "[test_dsp_cpu_bench] ERROR: --engine '%s' matched 0 engines\n",
                filter_spec ? filter_spec : "");
        return 2;
    }
    printf("\n[test_dsp_cpu_bench] profiled=%u total_nans=%d %s\n",
           (unsigned)nrows, total_nans, total_nans == 0 ? "PASS" : "FAIL");
    return total_nans == 0 ? 0 : 1;
}
