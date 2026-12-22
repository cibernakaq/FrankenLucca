/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * All-64-Engine (1,929-Preset) Loudness & RMS Balance Audit:
 *   - Sweeps all NENG_SHOWN (64) selectable engines in ENGINE_ORDER (0, 2..64)
 *   - Audits every built-in preset through the full mix_block() DSP path
 *   - Links real Mutable Instruments DSP (mi_dsp.lib) when available
 *   - Measures min_rms, avg_rms, max_rms, max_pk, <0.04 count, NaN, and clip (>= 0.98 / >32767)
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
    memset(ul_ain_ring, 0, sizeof ul_ain_ring);
    ul_ain_w = 0u;
    ul_ain_r = 0u;
    memset(grn_live_buf, 0, sizeof grn_live_buf);
    memset(grn_live_w, 0, sizeof grn_live_w);
    for (i = 0u; i < UL_AIN_LEN; i++) {
        int16_t s = (int16_t)(8000.0 * sin(2.0 * 3.141592653589793 * 220.0 * (double)i / (double)FS));
        ul_ain_ring[i] = s;
        grn_live_buf[0][i] = s;
    }
    ul_ain_w = UL_AIN_LEN;
    ul_ain_r = UL_AIN_LEN - CTL;
    grn_live_w[0] = UL_AIN_LEN;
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

static int is_drum_engine(uint32_t e)
{
    return (e == ENGI_DRUM || e == ENGI_DRUMX || e == ENGI_HEX);
}

static void render_preset_1s(uint32_t e, uint32_t pi,
                             float *out_rms, float *out_pk, int *out_nan, int *out_clip)
{
    enum { NBLK = 1378 }; /* ~1.0s at 44100 Hz (1378 * 32 = 44096 samples) */
    int32_t lr[2 * CTL];
    double sum_sq = 0.0;
    float pk = 0.0f;
    int nan_c = 0, clp_c = 0;
    uint32_t b, i;
    uint32_t eff_e;

    reset_all();
    trk_init_sound(&trk[0], e, pi);
    eff_e = trk[0].eng_req;

    if (is_drum_engine(eff_e)) {
        /* Standard 4-on-the-floor kick hits (note 36) every 250ms over 1.0s, or single hit check */
        trk_note_on(&trk[0], 36u, 110u);
    } else if (eff_e == 13u) { /* SLICE */
        trk_note_on(&trk[0], 60u, 110u);
    } else {
        trk_note_on(&trk[0], 60u, 110u);
    }

    for (b = 0u; b < NBLK; b++) {
        if (is_drum_engine(eff_e) && (b == 344u || b == 689u || b == 1033u))
            trk_note_on(&trk[0], 36u, 110u);
        if (eff_e == 13u && (b == 344u || b == 689u || b == 1033u))
            trk_note_on(&trk[0], (uint32_t)(60u + (b / 344u)), 110u);
        if ((eff_e == ENGI_PLATE_2D || eff_e == ENGI_PHISEM) && (b == 344u || b == 689u || b == 1033u))
            trk_note_on(&trk[0], 60u, 110u);

        /* Keep live audio-in topped up for GRNSM LIVEIN preset */
        for (i = 0u; i < CTL; i++) {
            uint32_t idx = ul_ain_w & (UL_AIN_LEN - 1u);
            ul_ain_ring[idx] = (int16_t)(8000.0 * sin(2.0 * 3.141592653589793 * 220.0 * (double)(b * CTL + i) / (double)FS));
            ul_ain_w++;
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

static int rms_match_engine(uint32_t e, const char *spec)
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
    const char *filter_spec = NULL;
    uint32_t r;
    for (int ai = 1; ai < argc; ai++) {
        if (strcmp(argv[ai], "--engine") == 0 && ai + 1 < argc)
            filter_spec = argv[++ai];
    }
    uint32_t engines_audited = 0u;
    uint32_t total_presets = 0u;
    uint32_t expected_presets = 0u;
    uint32_t silent_engines = 0u;
    uint32_t nan_total = 0u;
    uint32_t clip_total = 0u;
    uint32_t quiet_eng = 0u;
    uint32_t hot_eng = 0u;
    uint32_t hot_pk_eng = 0u;
    double grand_rms_sum = 0.0;

    setvbuf(stdout, NULL, _IONBF, 0);
    mi_w3_bind_fx(&ul_w3_hooks);
    mi_w3_bind_synth(&ul_w3_hooks);
#ifdef UNLEASHED_UL_V220_ENGINES_H
    mi_v220_bind_neural(&ul_v220_neural_hooks);
#endif
    ul_lufs_init(&ul_lufs_master, FS);

    printf("=== All-%u-Engine RMS Loudness Audit (NENG_SHOWN=%u, FS=%u, P_LEVEL=104) ===\n",
           (unsigned)NENG_SHOWN, (unsigned)NENG_SHOWN, (unsigned)FS);
    printf("%-3s %-10s %4s %8s %8s %8s %8s %5s %5s  %s\n",
           "ID", "ENGINE", "NPRE", "MIN_RMS", "AVG_RMS", "MAX_RMS", "MAX_PK", "<0.04", "CLIP", "STATUS");
    printf("--- ---------- ---- -------- -------- -------- -------- ----- -----  ------\n");

    for (r = 0u; r < NENG_SHOWN; r++) {
        uint32_t e = eng_vis(r);
        const engine_t *eng = ENGINES[e];
        uint32_t nshown = preset_shown(e);
        uint32_t ex = eng_init_extra(e);
        uint32_t np = nshown + ex;
        if (!rms_match_engine(e, filter_spec)) {
            uint32_t sidx;
            for (sidx = 0u; sidx < nshown; sidx++) {
                uint32_t pi, rem = sidx;
                for (pi = 0u; preset_orig(eng, pi) != pi || rem--; pi++) ;
                set_engine_of(&trk[0], e);
                apply_preset_to(&trk[0], pi);
            }
            continue;
        }
        float min_r = 1e9f, max_r = 0.0f, max_pk = 0.0f;
        double sum_r = 0.0;
        uint32_t lt04 = 0u, e_clip = 0u, e_nan = 0u, idx;

        for (idx = 0u; idx < np; idx++) {
            uint32_t pi;
            float rms = 0.0f, pk = 0.0f;
            int nans = 0, clps = 0;
            if (ex && idx >= nshown) {
                pi = PRESET_INIT_SLOT;
            } else {
                uint32_t rem = idx;
                for (pi = 0u; preset_orig(eng, pi) != pi || rem--; pi++)
                    ;
            }
            render_preset_1s(e, pi, &rms, &pk, &nans, &clps);
            if (rms < 0.01f) {
                printf("  [SILENT?] eng=%u (%s) slot=%u (%s) rms=%.4f pk=%.4f\n",
                       (unsigned)e, N_ENGNAME[e], (unsigned)pi,
                       (pi == PRESET_INIT_SLOT) ? "INIT" : eng->presets[pi].name,
                       rms, pk);
            }
            if (rms < min_r) min_r = rms;
            if (rms > max_r) max_r = rms;
            if (pk > max_pk) max_pk = pk;
            if (rms < 0.04f) lt04++;
            e_nan += (uint32_t)nans;
            e_clip += (uint32_t)clps;
            sum_r += (double)rms;
            grand_rms_sum += (double)rms;
        }

        float avg_r = np ? (float)(sum_r / (double)np) : 0.0f;
        const char *status = "OK";
        if (e_nan > 0u) status = "NAN!";
        else if (e_clip > 0u) status = "CLIP!";
        else if (avg_r < 0.01f) { status = "SILENT!"; silent_engines++; }
        else if (avg_r < 0.08f) { status = "QUIET (<0.08)"; quiet_eng++; }
        else if (avg_r > 0.35f) { status = "HOT (>0.35)"; hot_eng++; }
        else if (max_pk >= 0.90f) { status = "PEAK>=0.90"; hot_pk_eng++; }

        printf("%-3u %-10s %4u %8.4f %8.4f %8.4f %8.4f %5u %5u  %s\n",
               (unsigned)e, N_ENGNAME[e], (unsigned)np,
               min_r, avg_r, max_r, max_pk, (unsigned)lt04, (unsigned)e_clip, status);

        engines_audited++;
        total_presets += np;
        expected_presets += np;
        nan_total += e_nan;
        clip_total += e_clip;
    }

    printf("--- ---------- ---- -------- -------- -------- -------- ----- -----  ------\n");
    printf("SUMMARY: engines=%u presets=%u grand_avg_rms=%.4f silent=%u nan=%u clip=%u quiet(<0.08)=%u hot(>0.35)=%u peak>=0.90=%u\n",
           (unsigned)engines_audited, (unsigned)total_presets,
           total_presets ? (float)(grand_rms_sum / (double)total_presets) : 0.0f,
           (unsigned)silent_engines, (unsigned)nan_total, (unsigned)clip_total,
           (unsigned)quiet_eng, (unsigned)hot_eng, (unsigned)hot_pk_eng);

    int fail = 0;
    if (filter_spec && filter_spec[0]) {
        if (engines_audited == 0u) {
            printf("FAIL: --engine '%s' matched 0 engines\n", filter_spec);
            fail = 1;
        }
    } else {
        if (engines_audited != (uint32_t)NENG_SHOWN) {
            printf("FAIL: engines_audited=%u != NENG_SHOWN(%u)\n",
                   (unsigned)engines_audited, (unsigned)NENG_SHOWN);
            fail = 1;
        }
        if (total_presets != expected_presets || total_presets < 1800u) {
            printf("FAIL: total_presets=%u != expected(%u)\n",
                   (unsigned)total_presets, (unsigned)expected_presets);
            fail = 1;
        }
    }
    if (silent_engines != 0u)   { printf("FAIL: silent_engines=%u != 0\n", silent_engines); fail = 1; }
    if (nan_total != 0u)        { printf("FAIL: nan_total=%u != 0\n", nan_total); fail = 1; }
    if (clip_total != 0u)       { printf("FAIL: clip_total=%u != 0\n", clip_total); fail = 1; }
    if (quiet_eng != 0u)        { printf("WARN/FAIL: quiet engines (<0.08 avg RMS)=%u\n", quiet_eng); fail = 1; }
    if (hot_eng != 0u)          { printf("WARN/FAIL: hot engines (>0.35 avg RMS)=%u\n", hot_eng); fail = 1; }
    if (hot_pk_eng != 0u)       { printf("WARN/FAIL: hot peak engines (max_pk >= 0.90)=%u\n", hot_pk_eng); fail = 1; }

    return fail ? 1 : 0;
}
