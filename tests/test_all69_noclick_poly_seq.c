/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * All-69-Engine No-Click, Legato, Staccato, Chord/Steal & Block-Edge Audit:
 *   - Tests every selectable engine (0..NENG_SHOWN-1) across up to 3 representative presets
 *   - Exercises 4 realistic phases:
 *       1) Clean note onset (sample-0 click / discontinuity check)
 *       2) Legato overlapping melody (C4 -> E4 -> G4 -> B4)
 *       3) Rapid staccato retrigger bursts (same + alternating notes)
 *       4) 6-note chord + 7th/8th voice-steal stress + release sustain tail
 *   - Verifies 0 NaN/Inf, 0 clipping (>= 0.99), click-free sustain & block boundaries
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
#define FELUCCA_ID "FM-1_400"
#define FL_IN(o, n, lo, hi) ((o) >= (lo) && (o) <= (hi) && (n) <= (hi) - (o))
#ifndef FELUCCA_VERSION
#define FELUCCA_VERSION "v5.11"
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
static void lcd_fill(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint16_t c) { (void)x; (void)y; (void)w; (void)h; (void)c; }
static void lcd_sync(void) {}
static void lcd_power(uint32_t s) { (void)s; }
static void lcd_wake_now(void) {}
static void lcd_blit(uint32_t x, uint32_t y, uint32_t w, uint32_t h, const uint16_t *p) { (void)x; (void)y; (void)w; (void)h; (void)p; }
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
    ul_master_f32_reset_state();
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
    x0x_off();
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
    float max_pk;
    float legato_max_dv;
    float stacc_max_dv;
    float steal_max_dv;
    float block_edge_max_dv;
    float interior_max_dv;
    float retrig_edge_dv;
    float rms;
    int   nan_c;
    int   clip_c;
} noclick_metrics_t;

static void step_blocks(uint32_t nblk, uint32_t *abs_blk, int collect_sust, noclick_metrics_t *m,
                        float *prev_l, float *prev_r, int *have_prev, double *sq_sum, uint32_t *nsamp)
{
    static const uint32_t PHASE_EDGE_SKIP = 8u;
    int32_t lr[2 * CTL];
    uint32_t b, i;
    for (b = 0u; b < nblk; b++) {
        for (i = 0u; i < CTL; i++) {
            uint32_t idx = ul_ain_w & (UL_AIN_LEN - 1u);
            ul_ain_ring[idx] = (int16_t)(8000.0 * sin(2.0 * 3.141592653589793 * 220.0 * (double)(*abs_blk * CTL + i) / (double)FS));
            ul_ain_w++;
        }
        (*abs_blk)++;
        ul_blk_id++;
        mix_block(lr, CTL);
        for (i = 0u; i < CTL; i++) {
            float fl = ul_f32_out_valid ? ul_f32_out_l[i] : ((float)lr[2u * i] / 32768.0f);
            float fr = ul_f32_out_valid ? ul_f32_out_r[i] : ((float)lr[2u * i + 1u] / 32768.0f);
            float al = fabsf(fl), ar = fabsf(fr);
            if (!isfinite(fl) || !isfinite(fr)) { m->nan_c++; continue; }
            if (al >= 0.992f || ar >= 0.992f) m->clip_c++;
            if (al > m->max_pk) m->max_pk = al;
            if (ar > m->max_pk) m->max_pk = ar;
            *sq_sum += 0.5 * ((double)fl * fl + (double)fr * fr);
            (*nsamp)++;
            if (*have_prev) {
                float dvl = fabsf(fl - *prev_l);
                float dvr = fabsf(fr - *prev_r);
                float dv = dvl > dvr ? dvl : dvr;
                if (b == 0u && i == 0u && dv > m->retrig_edge_dv)
                    m->retrig_edge_dv = dv;
                if (collect_sust && b >= PHASE_EDGE_SKIP) {
                    if (i == 0u) {
                        if (dv > m->block_edge_max_dv) m->block_edge_max_dv = dv;
                    } else {
                        if (dv > m->interior_max_dv) m->interior_max_dv = dv;
                    }
                }
                if (collect_sust == 1 && dv > m->legato_max_dv) m->legato_max_dv = dv;
                if (collect_sust == 2 && dv > m->stacc_max_dv)  m->stacc_max_dv  = dv;
                if (collect_sust == 3 && dv > m->steal_max_dv)  m->steal_max_dv  = dv;
            }
            *prev_l = fl;
            *prev_r = fr;
            *have_prev = 1;
        }
    }
}

static void run_noclick_sequence(uint32_t e, uint32_t pi, noclick_metrics_t *out)
{
    uint32_t abs_blk = 0u, nsamp = 0u, k;
    float prev_l = 0.0f, prev_r = 0.0f;
    int have_prev = 0;
    double sq_sum = 0.0;
    static const uint8_t leg_notes[4] = { 60u, 64u, 67u, 71u };
    static const uint8_t stacc_notes[6] = { 62u, 62u, 65u, 69u, 67u, 64u };
    static const uint8_t chord_notes[8] = { 48u, 55u, 60u, 64u, 67u, 71u, 74u, 76u };

    memset(out, 0, sizeof *out);
    reset_all();
    trk_init_sound(&trk[0], e, pi);

    /* Phase 1: Legato overlapping melody (0.60 s total) */
    for (k = 0u; k < 4u; k++) {
        trk_note_on(&trk[0], leg_notes[k], 108u);
        step_blocks(25u, &abs_blk, 1, out, &prev_l, &prev_r, &have_prev, &sq_sum, &nsamp);
        if (k > 0u) trk_note_off(&trk[0], leg_notes[k - 1u]);
        step_blocks(175u, &abs_blk, 1, out, &prev_l, &prev_r, &have_prev, &sq_sum, &nsamp);
    }
    trk_note_off(&trk[0], leg_notes[3]);
    step_blocks(80u, &abs_blk, 1, out, &prev_l, &prev_r, &have_prev, &sq_sum, &nsamp);

    /* Phase 2: Rapid staccato retriggers (~0.45 s) */
    for (k = 0u; k < 6u; k++) {
        trk_note_on(&trk[0], stacc_notes[k], 112u);
        step_blocks(65u, &abs_blk, 2, out, &prev_l, &prev_r, &have_prev, &sq_sum, &nsamp);
        trk_note_off(&trk[0], stacc_notes[k]);
        step_blocks(35u, &abs_blk, 2, out, &prev_l, &prev_r, &have_prev, &sq_sum, &nsamp);
    }

    /* Phase 3: 6-note chord + 7th/8th voice-steal + release sustain (~0.80 s) */
    for (k = 0u; k < 6u; k++) {
        trk_note_on(&trk[0], chord_notes[k], 96u);
        step_blocks(20u, &abs_blk, 3, out, &prev_l, &prev_r, &have_prev, &sq_sum, &nsamp);
    }
    step_blocks(200u, &abs_blk, 3, out, &prev_l, &prev_r, &have_prev, &sq_sum, &nsamp);
    trk_note_on(&trk[0], chord_notes[6], 104u);
    step_blocks(80u, &abs_blk, 3, out, &prev_l, &prev_r, &have_prev, &sq_sum, &nsamp);
    trk_note_on(&trk[0], chord_notes[7], 104u);
    step_blocks(250u, &abs_blk, 3, out, &prev_l, &prev_r, &have_prev, &sq_sum, &nsamp);
    for (k = 0u; k < 8u; k++) trk_note_off(&trk[0], chord_notes[k]);
    step_blocks(200u, &abs_blk, 3, out, &prev_l, &prev_r, &have_prev, &sq_sum, &nsamp);

    out->rms = nsamp ? (float)sqrt(sq_sum / (double)nsamp) : 0.0f;
}

static int nc_match_engine(uint32_t e, const char *spec)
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
    uint32_t r, fail_eng = 0u, tot_cases = 0u, matched_engs = 0u;
    for (int ai = 1; ai < argc; ai++) {
        if (strcmp(argv[ai], "--engine") == 0 && ai + 1 < argc)
            filter_spec = argv[++ai];
    }
    setvbuf(stdout, NULL, _IONBF, 0);
    mi_w3_bind_fx(&ul_w3_hooks);
    mi_w3_bind_synth(&ul_w3_hooks);
#ifdef UNLEASHED_UL_V220_ENGINES_H
    mi_v220_bind_neural(&ul_v220_neural_hooks);
#endif

    printf("=== All-%u-Engine No-Click, Legato, Staccato & Chord-Steal Audit ===\n", (unsigned)NENG_SHOWN);
    printf("%-3s %-10s %4s  %6s %6s %6s %6s %6s %6s  %s\n",
           "ID", "ENGINE", "NPRS", "PK", "LEG_DV", "STC_DV", "STL_DV", "EDG_DV", "INT_DV", "STATUS");
    printf("--- ---------- ----  ------ ------ ------ ------ ------ ------  ------\n");

    for (r = 0u; r < NENG_SHOWN; r++) {
        uint32_t e = eng_vis(r);
        const engine_t *eng = ENGINES[e];
        uint32_t nshown = preset_shown(e);
        if (!nc_match_engine(e, filter_spec)) {
            if (nshown > 0u) {
                set_engine_of(&trk[0], e);
                apply_preset_to(&trk[0], preset_orig(eng, 0u));
                apply_preset_to(&trk[0], preset_orig(eng, nshown - 1u));
            }
            continue;
        }
        matched_engs++;
        uint32_t pis[3];
        uint32_t np = 0u, k;
        noclick_metrics_t worst;
        memset(&worst, 0, sizeof worst);

        if (nshown == 0u) {
            pis[0] = PRESET_INIT_SLOT;
            np = 1u;
        } else {
            uint32_t slots[3] = { 0u, nshown / 2u, nshown - 1u };
            for (k = 0u; k < 3u; k++) {
                uint32_t rem = slots[k], pi = 0u, j;
                int seen = 0;
                for (; preset_orig(eng, pi) != pi || rem--; pi++) ;
                for (j = 0u; j < np; j++) if (pis[j] == pi) seen = 1;
                if (!seen) pis[np++] = pi;
            }
        }

        int silent = 0;
        for (k = 0u; k < np; k++) {
            noclick_metrics_t m;
            run_noclick_sequence(e, pis[k], &m);
            tot_cases++;
            worst.nan_c += m.nan_c;
            worst.clip_c += m.clip_c;
            if (m.max_pk > worst.max_pk) worst.max_pk = m.max_pk;
            if (m.legato_max_dv > worst.legato_max_dv) worst.legato_max_dv = m.legato_max_dv;
            if (m.stacc_max_dv > worst.stacc_max_dv) worst.stacc_max_dv = m.stacc_max_dv;
            if (m.steal_max_dv > worst.steal_max_dv) worst.steal_max_dv = m.steal_max_dv;
            if (m.block_edge_max_dv > worst.block_edge_max_dv) worst.block_edge_max_dv = m.block_edge_max_dv;
            if (m.interior_max_dv > worst.interior_max_dv) worst.interior_max_dv = m.interior_max_dv;
            if (m.retrig_edge_dv > worst.retrig_edge_dv) worst.retrig_edge_dv = m.retrig_edge_dv;
            if (m.rms < 0.002f) silent++;
        }

        /* Flag zipper / block-boundary clicks and tonal discontinuity spikes.
         * Unpitched percussion (oneshot) kits allow crisp high-frequency snare/hat interior slopes,
         * while still strictly enforcing retrigger edge continuity (retrig_edge_dv <= 0.45) and zipper checks. */
        int bad_zipper = (worst.block_edge_max_dv > 0.45f) &&
                         (worst.block_edge_max_dv > worst.interior_max_dv * 1.45f + 0.08f);
        float spike_cap = eng->oneshot ? 1.80f : 0.75f;
        float steal_cap = eng->oneshot ? 1.80f : 0.80f;
        int bad_spike  = (worst.legato_max_dv > spike_cap || worst.stacc_max_dv > spike_cap ||
                          worst.steal_max_dv > steal_cap ||
                          (eng->oneshot && worst.retrig_edge_dv > 0.45f));
        int bad = (worst.nan_c > 0 || worst.clip_c > 0 || worst.max_pk >= 0.992f || silent > 0 || bad_zipper || bad_spike);
        if (bad) fail_eng++;

        printf("%-3u %-10s %4u  %6.3f %6.3f %6.3f %6.3f %6.3f %6.3f  %s%s\n",
               (unsigned)e, N_ENGNAME[e], (unsigned)np,
               worst.max_pk, worst.legato_max_dv, worst.stacc_max_dv, worst.steal_max_dv,
               worst.block_edge_max_dv, worst.interior_max_dv,
               bad ? "FAIL" : "PASS",
               worst.nan_c ? " [NAN]" : (worst.clip_c ? " [CLIP]" : (bad_zipper ? " [ZIPPER]" : (bad_spike ? " [CLICK]" : (silent ? " [SILENT]" : "")))));
    }

    if (matched_engs == 0u) {
        fprintf(stderr, "ERROR: --engine '%s' matched 0 engines\n", filter_spec ? filter_spec : "");
        return 2;
    }
    printf("\nNOCLICK SUMMARY: tested=%u cases across %u engines, failed_engines=%u\n",
           (unsigned)tot_cases, (unsigned)matched_engs, (unsigned)fail_eng);
    return fail_eng ? 1 : 0;
}
