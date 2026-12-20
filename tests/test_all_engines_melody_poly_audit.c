/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * All-Engines Complex-Preset Melody, Staccato & Polyphonic Stress Audit:
 *   - Dynamically sweeps ALL NENG_SHOWN selectable engines in ENGINE_ORDER[]
 *   - Automatically picks 1-2 presets per engine (preset 0 + heaviest complexity preset
 *     scored by env/decay/release, fenv, active FX sends, non-zero P_E0..P_E7, polyphony)
 *   - Runs a 3-phase musical performance sequence through mix_block() at 44100 Hz:
 *       Phase 1 (~0.60 s): Legato solo melody (C3 -> E3 -> G3 -> B3, vel 110)
 *       Phase 2 (~0.40 s): 6 rapid 16th-note staccato hits (D4, F#4, A4, C5, B4, G4, vel 118)
 *       Phase 3 (~0.80 s + 0.35 s tail): Cmaj7 -> 6-note cluster + cutoff/res/P_E0..P_E2 sweep -> release tail
 *   - Enforces 0 NaN/Inf, 0 hard clipping, 0 silent engines, balanced RMS pocket,
 *     and Sustain & Sweep Click Detector (adjacent-sample jump guard).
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

static int is_percussive_preset(uint32_t e, const engine_t *eng, uint32_t pi)
{
    if (is_drum_engine(e) || (eng && eng->oneshot))
        return 1;
    if (eng && pi < eng->npresets) {
        const preset_t *pr = &eng->presets[pi];
        if (pr->env[2] == 0u && pr->env[1] <= 76u)
            return 1;
    }
    if (e == 13u /* SLICE */)
        return 1;
    return 0;
}

static uint32_t preset_complexity_score(const preset_t *pr)
{
    uint32_t score = 0u, k;
    if (!pr)
        return 0u;
    score += (uint32_t)pr->env[0] + (uint32_t)pr->env[1] * 2u +
             (uint32_t)pr->env[2] + (uint32_t)pr->env[3] * 3u;
    score += (uint32_t)(pr->fenv < 0 ? -pr->fenv : pr->fenv) * 2u;
    for (k = 0u; k < 4u; k++) {
        if (pr->fx[k] > 1u)
            score += 25u + (uint32_t)(pr->fx[k] - 1u) * 3u;
    }
    for (k = 0u; k < 8u; k++) {
        int32_t v = (int32_t)pr->e[k];
        if (v != 0)
            score += 20u + (uint32_t)(v < 0 ? -v : v);
    }
    if (pr->mono == 0u)
        score += 80u;
    return score;
}

static uint32_t shown_to_orig_pi(const engine_t *eng, uint32_t idx)
{
    uint32_t pi, rem = idx;
    for (pi = 0u; preset_orig(eng, pi) != pi || rem--; pi++)
        ;
    return pi;
}

static uint32_t select_audit_presets(uint32_t e, uint32_t out_pi[2])
{
    const engine_t *eng = ENGINES[e];
    uint32_t nshown = preset_shown(e);
    uint32_t idx;
    uint32_t best_score = 0u, second_score = 0u;
    uint32_t pi_first = 0u, pi_best = 0u, pi_second = 0u;

    if (nshown == 0u) {
        out_pi[0] = PRESET_INIT_SLOT;
        return 1u;
    }
    pi_first = shown_to_orig_pi(eng, 0u);
    pi_best = pi_first;
    pi_second = pi_first;

    for (idx = 0u; idx < nshown; idx++) {
        uint32_t pi = shown_to_orig_pi(eng, idx);
        uint32_t sc = preset_complexity_score(&eng->presets[pi]);
        if (idx == 0u || sc > best_score) {
            if (idx > 0u && pi_best != pi_first) {
                second_score = best_score;
                pi_second = pi_best;
            }
            best_score = sc;
            pi_best = pi;
        } else if (pi != pi_first && (pi_second == pi_first || sc > second_score)) {
            second_score = sc;
            pi_second = pi;
        }
    }

    out_pi[0] = pi_first;
    if (pi_best != pi_first) {
        out_pi[1] = pi_best;
        return 2u;
    }
    if (nshown > 1u && pi_second != pi_first) {
        out_pi[1] = pi_second;
        return 2u;
    }
    return 1u;
}

typedef struct {
    float solo_rms;
    float stacc_rms;
    float poly_rms;
    float avg_rms;
    float max_pk;
    float max_jump;
    int   nan_c;
    int   clip_c;
} perf_metrics_t;

static void feed_live_ain_block(uint32_t abs_blk)
{
    uint32_t i;
    for (i = 0u; i < CTL; i++) {
        uint32_t idx = ul_ain_w & (UL_AIN_LEN - 1u);
        ul_ain_ring[idx] = (int16_t)(8000.0 * sin(2.0 * 3.141592653589793 * 220.0 * (double)(abs_blk * CTL + i) / (double)FS));
        ul_ain_w++;
    }
}

static int16_t sweep_param_val(int16_t base, const param_desc_t *pd, float tri01)
{
    if (!pd || pd->fmt == F_ENUM || pd->fmt == F_ONOFF || pd->names != NULL)
        return base;
    int32_t span = ((int32_t)pd->max - (int32_t)pd->min) / 4;
    if (span < 8) span = 8;
    if (span > 24) span = 24;
    int32_t delta = (int32_t)lroundf((tri01 * 2.0f - 1.0f) * (float)span);
    return (int16_t)clamp((int32_t)base + delta, pd->min, pd->max);
}

static void run_musical_sequence(uint32_t e, uint32_t pi, perf_metrics_t *out)
{
    enum {
        PH1_BLK  = 828u,   /* ~0.60 s Legato Solo Melody */
        PH2_BLK  = 552u,   /* ~0.40 s Rapid Staccato */
        PH3_HOLD = 1102u,  /* ~0.80 s Poly Chord + 6-Note Cluster + Sweep */
        PH3_TAIL = 482u    /* ~0.35 s Release Tail */
    };
    static const uint8_t ph2_notes[6] = { 62u, 66u, 69u, 72u, 71u, 67u };
    int32_t lr[2 * CTL];
    uint32_t b, i, abs_blk = 0u;
    uint32_t eff_e;
    const engine_t *eng;
    int16_t base_e0, base_e1, base_e2, base_ed_flt, base_cut, base_res;
    uint32_t cslot, rslot;

    double sq_solo = 0.0, sq_stacc = 0.0, sq_poly = 0.0, sq_total = 0.0;
    float pk = 0.0f, max_jump = 0.0f;
    float prev_l = 0.0f, prev_r = 0.0f;
    int have_prev = 0;
    int nan_c = 0, clip_c = 0;

    reset_all();
    trk_init_sound(&trk[0], e, pi);
    eff_e = trk[0].eng_req;
    eng = ENGINES[eff_e];
    /* Ensure polyphonic chord phase works even if preset defaulted to MONO */
    base_e0 = trk[0].p[P_E0];
    base_e1 = trk[0].p[P_E1];
    base_e2 = trk[0].p[P_E2];
    base_ed_flt = trk[0].p[P_ED_FLT];
    cslot = ul_cut_slot_of(eff_e);
    rslot = ul_res_slot_of(eff_e);
    base_cut = (cslot < 8u) ? trk[0].p[P_E0 + cslot] : 0;
    base_res = (rslot < 8u) ? trk[0].p[P_E0 + rslot] : 0;

    /* ---- Phase 1: Legato Solo Melody (~0.60 s) ---- */
    for (b = 0u; b < PH1_BLK; b++) {
        if (b == 0u)   trk_note_on(&trk[0], 48u, 110u);
        if (b == 200u) trk_note_on(&trk[0], 52u, 110u);
        if (b == 220u) trk_note_off(&trk[0], 48u);
        if (b == 400u) trk_note_on(&trk[0], 55u, 110u);
        if (b == 420u) trk_note_off(&trk[0], 52u);
        if (b == 600u) trk_note_on(&trk[0], 59u, 110u);
        if (b == 620u) trk_note_off(&trk[0], 55u);
        if (b == 810u) trk_note_off(&trk[0], 59u);

        feed_live_ain_block(abs_blk++);
        ul_blk_id++;
        mix_block(lr, CTL);
        for (i = 0u; i < CTL; i++) {
            float l = (float)lr[2u * i] / 32768.0f;
            float r = (float)lr[2u * i + 1u] / 32768.0f;
            int32_t al = lr[2u * i] < 0 ? -lr[2u * i] : lr[2u * i];
            int32_t ar = lr[2u * i + 1u] < 0 ? -lr[2u * i + 1u] : lr[2u * i + 1u];
            if (!isfinite(l) || !isfinite(r)) { nan_c++; continue; }
            if (fabsf(l) >= 0.98f || fabsf(r) >= 0.98f || al > 32767 || ar > 32767) clip_c++;
            if (fabsf(l) > pk) pk = fabsf(l);
            if (fabsf(r) > pk) pk = fabsf(r);
            double e2 = 0.5 * ((double)l * l + (double)r * r);
            sq_solo += e2;
            sq_total += e2;
        }
    }

    /* ---- Phase 2: Rapid Staccato (~0.40 s) ---- */
    for (b = 0u; b < PH2_BLK; b++) {
        uint32_t step = b / 92u;
        uint32_t sub  = b % 92u;
        if (step < 6u) {
            if (sub == 0u)  trk_note_on(&trk[0], ph2_notes[step], 118u);
            if (sub == 44u) trk_note_off(&trk[0], ph2_notes[step]);
        }

        feed_live_ain_block(abs_blk++);
        ul_blk_id++;
        mix_block(lr, CTL);
        for (i = 0u; i < CTL; i++) {
            float l = (float)lr[2u * i] / 32768.0f;
            float r = (float)lr[2u * i + 1u] / 32768.0f;
            int32_t al = lr[2u * i] < 0 ? -lr[2u * i] : lr[2u * i];
            int32_t ar = lr[2u * i + 1u] < 0 ? -lr[2u * i + 1u] : lr[2u * i + 1u];
            if (!isfinite(l) || !isfinite(r)) { nan_c++; continue; }
            if (fabsf(l) >= 0.98f || fabsf(r) >= 0.98f || al > 32767 || ar > 32767) clip_c++;
            if (fabsf(l) > pk) pk = fabsf(l);
            if (fabsf(r) > pk) pk = fabsf(r);
            double e2 = 0.5 * ((double)l * l + (double)r * r);
            sq_stacc += e2;
            sq_total += e2;
        }
    }

    /* ---- Phase 3: 4-Note Chord -> 6-Note Cluster + Sweep + 0.35s Release Tail ---- */
    /* Use V_POLY during Phase 3 so 4-note and 6-note chords stress polyphonic voice allocation */
    if (!eng->oneshot)
        trk[0].p[P_VOICE] = V_POLY;

    for (b = 0u; b < PH3_HOLD + PH3_TAIL; b++) {
        if (b == 0u) {
            trk_note_on(&trk[0], 48u, 108u);
            trk_note_on(&trk[0], 52u, 108u);
            trk_note_on(&trk[0], 55u, 108u);
            trk_note_on(&trk[0], 59u, 108u);
        } else if (b == 344u) {
            trk_note_on(&trk[0], 62u, 104u);
            trk_note_on(&trk[0], 66u, 104u);
        } else if (b == PH3_HOLD) {
            trk_note_off(&trk[0], 48u);
            trk_note_off(&trk[0], 52u);
            trk_note_off(&trk[0], 55u);
            trk_note_off(&trk[0], 59u);
            trk_note_off(&trk[0], 62u);
            trk_note_off(&trk[0], 66u);
        }

        if (b >= 480u && b < 980u) {
            float t = (float)(b - 480u) / 500.0f;
            float tri = t < 0.5f ? (t * 2.0f) : (2.0f - t * 2.0f);
            trk[0].p[P_ED_FLT] = (int16_t)clamp((int32_t)base_ed_flt + (int32_t)lroundf(tri * 40.0f), -64, 63);
            if (cslot < 8u && eng->edit[cslot].fmt != F_ENUM && eng->edit[cslot].fmt != F_ONOFF)
                trk[0].p[P_E0 + cslot] = sweep_param_val(base_cut, &eng->edit[cslot], tri);
            if (rslot < 8u && eng->edit[rslot].fmt != F_ENUM && eng->edit[rslot].fmt != F_ONOFF)
                trk[0].p[P_E0 + rslot] = sweep_param_val(base_res, &eng->edit[rslot], tri);
            if (cslot != 0u && rslot != 0u)
                trk[0].p[P_E0] = sweep_param_val(base_e0, &eng->edit[0], tri);
            if (cslot != 1u && rslot != 1u)
                trk[0].p[P_E1] = sweep_param_val(base_e1, &eng->edit[1], tri);
            if (cslot != 2u && rslot != 2u)
                trk[0].p[P_E2] = sweep_param_val(base_e2, &eng->edit[2], tri);
        }

        feed_live_ain_block(abs_blk++);
        ul_blk_id++;
        mix_block(lr, CTL);

        int monitor_jump = ((b >= 376u && b < PH3_HOLD) || (b >= PH3_HOLD + 8u));
        if (!monitor_jump)
            have_prev = 0;

        for (i = 0u; i < CTL; i++) {
            float l = (float)lr[2u * i] / 32768.0f;
            float r = (float)lr[2u * i + 1u] / 32768.0f;
            int32_t al = lr[2u * i] < 0 ? -lr[2u * i] : lr[2u * i];
            int32_t ar = lr[2u * i + 1u] < 0 ? -lr[2u * i + 1u] : lr[2u * i + 1u];
            if (!isfinite(l) || !isfinite(r)) { nan_c++; continue; }
            if (fabsf(l) >= 0.98f || fabsf(r) >= 0.98f || al > 32767 || ar > 32767) clip_c++;
            if (fabsf(l) > pk) pk = fabsf(l);
            if (fabsf(r) > pk) pk = fabsf(r);

            if (monitor_jump) {
                if (have_prev) {
                    float jl = fabsf(l - prev_l);
                    float jr = fabsf(r - prev_r);
                    if (jl > max_jump) {
                        max_jump = jl;
                        if (jl > 0.85f) printf("  [diag jmp] e=%u pi=%u blk=%u jmp=%.4f algo=%d\n", e, pi, b, jl, trk[0].p[P_E0]);
                    }
                    if (jr > max_jump) {
                        max_jump = jr;
                        if (jr > 0.85f) printf("  [diag jmpR] e=%u pi=%u blk=%u jmp=%.4f algo=%d\n", e, pi, b, jr, trk[0].p[P_E0]);
                    }
                }
                prev_l = l;
                prev_r = r;
                have_prev = 1;
            }

            double e2 = 0.5 * ((double)l * l + (double)r * r);
            if (b < PH3_HOLD)
                sq_poly += e2;
            sq_total += e2;
        }
    }

    uint32_t total_blk = PH1_BLK + PH2_BLK + PH3_HOLD + PH3_TAIL;
    out->solo_rms  = (float)sqrt(sq_solo  / (double)(PH1_BLK * CTL));
    out->stacc_rms = (float)sqrt(sq_stacc / (double)(PH2_BLK * CTL));
    out->poly_rms  = (float)sqrt(sq_poly  / (double)(PH3_HOLD * CTL));
    out->avg_rms   = (float)sqrt(sq_total / (double)(total_blk * CTL));
    out->max_pk    = pk;
    out->max_jump  = max_jump;
    out->nan_c     = nan_c;
    out->clip_c    = clip_c;
}

static int mel_match_engine(uint32_t e, const char *spec)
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
    uint32_t presets_audited = 0u;
    uint32_t nan_total = 0u;
    uint32_t clip_total = 0u;
    uint32_t silent_eng = 0u;
    uint32_t click_eng = 0u;
    uint32_t rms_oor_eng = 0u;
    uint32_t hot_pk_eng = 0u;
    double grand_rms_sum = 0.0;

    mi_w3_bind_fx(&ul_w3_hooks);
    mi_w3_bind_synth(&ul_w3_hooks);
#ifdef UNLEASHED_UL_V220_ENGINES_H
    mi_v220_bind_neural(&ul_v220_neural_hooks);
#endif
    ul_lufs_init(&ul_lufs_master, FS);

    printf("=== All-%u-Engine Melody, Staccato & Polyphonic Stress Audit (FS=%u) ===\n",
           (unsigned)NENG_SHOWN, (unsigned)FS);
    printf("%-3s %-10s %3s %8s %8s %8s %8s %8s %8s %5s  %s\n",
           "ID", "ENGINE", "NP", "SOLO_RMS", "STAC_RMS", "POLY_RMS", "AVG_RMS", "MAX_PK", "MAX_JMP", "CLIP", "STATUS");
    printf("--- ---------- --- -------- -------- -------- -------- -------- -------- -----  ------\n");

    for (r = 0u; r < NENG_SHOWN; r++) {
        uint32_t e = eng_vis(r);
        const engine_t *eng = ENGINES[e];
        uint32_t sel_pi[2];
        uint32_t nsel = select_audit_presets(e, sel_pi);
        uint32_t k;
        if (!mel_match_engine(e, filter_spec)) {
            for (k = 0u; k < nsel; k++) {
                set_engine_of(&trk[0], e);
                apply_preset_to(&trk[0], sel_pi[k]);
            }
            continue;
        }

        float min_solo = 1e9f, min_poly = 1e9f, min_stac = 1e9f;
        float sum_avg = 0.0f, max_pk = 0.0f, max_jmp = 0.0f;
        uint32_t e_nan = 0u, e_clip = 0u;
        int all_perc = 1;

        for (k = 0u; k < nsel; k++) {
            perf_metrics_t m;
            uint32_t pi = sel_pi[k];
            if (!is_percussive_preset(e, eng, pi))
                all_perc = 0;

            run_musical_sequence(e, pi, &m);
            if (m.solo_rms < min_solo) min_solo = m.solo_rms;
            if (m.stacc_rms < min_stac) min_stac = m.stacc_rms;
            if (m.poly_rms < min_poly) min_poly = m.poly_rms;
            if (m.max_pk > max_pk) max_pk = m.max_pk;
            if (m.max_jump > max_jmp) max_jmp = m.max_jump;
            sum_avg += m.avg_rms;
            e_nan += (uint32_t)m.nan_c;
            e_clip += (uint32_t)m.clip_c;
            presets_audited++;
        }

        float avg_r = nsel ? (sum_avg / (float)nsel) : 0.0f;
        float solo_gate = 0.008f;
        float poly_gate = all_perc ? 0.004f : 0.015f;
        float avg_lo    = all_perc ? 0.025f : 0.070f;
        float avg_hi    = 0.350f;

        const char *status = "OK";
        if (e_nan > 0u) {
            status = "NAN!";
        } else if (e_clip > 0u) {
            status = "CLIP!";
        } else if (min_solo <= solo_gate || min_poly <= poly_gate) {
            status = "SILENT!";
            silent_eng++;
        } else if (max_jmp >= 0.85f) {
            status = "CLICK!";
            click_eng++;
        } else if (avg_r < avg_lo || avg_r > avg_hi) {
            status = (avg_r < avg_lo) ? "QUIET" : "HOT";
            rms_oor_eng++;
        } else if (max_pk >= 0.90f) {
            status = "PEAK>=0.90";
            hot_pk_eng++;
        }

        printf("%-3u %-10s %3u %8.4f %8.4f %8.4f %8.4f %8.4f %8.4f %5u  %s\n",
               (unsigned)e, N_ENGNAME[e], (unsigned)nsel,
               min_solo, min_stac, min_poly, avg_r, max_pk, max_jmp, (unsigned)e_clip, status);

        engines_audited++;
        nan_total += e_nan;
        clip_total += e_clip;
        grand_rms_sum += (double)avg_r;
    }

    printf("--- ---------- --- -------- -------- -------- -------- -------- -------- -----  ------\n");
    printf("SUMMARY: engines=%u presets_tested=%u grand_avg_rms=%.4f silent=%u nan=%u clip=%u click=%u rms_oor=%u peak>=0.90=%u\n",
           (unsigned)engines_audited, (unsigned)presets_audited,
           engines_audited ? (float)(grand_rms_sum / (double)engines_audited) : 0.0f,
           (unsigned)silent_eng, (unsigned)nan_total, (unsigned)clip_total,
           (unsigned)click_eng, (unsigned)rms_oor_eng, (unsigned)hot_pk_eng);

    int fail = 0;
    if (filter_spec && filter_spec[0]) {
        if (engines_audited == 0u) {
            printf("FAIL: --engine '%s' matched 0 engines\n", filter_spec);
            fail = 1;
        }
    } else if (engines_audited != (uint32_t)NENG_SHOWN) {
        printf("FAIL: engines_audited=%u != NENG_SHOWN(%u)\n",
               (unsigned)engines_audited, (unsigned)NENG_SHOWN);
        fail = 1;
    }
    if (nan_total != 0u)  { printf("FAIL: nan_total=%u != 0\n", nan_total); fail = 1; }
    if (clip_total != 0u) { printf("FAIL: clip_total=%u != 0\n", clip_total); fail = 1; }
    if (silent_eng != 0u) { printf("FAIL: silent_eng=%u != 0\n", silent_eng); fail = 1; }
    if (click_eng != 0u)  { printf("FAIL: click_eng=%u != 0\n", click_eng); fail = 1; }
    if (rms_oor_eng != 0u){ printf("FAIL: rms_oor_eng=%u != 0\n", rms_oor_eng); fail = 1; }
    if (hot_pk_eng != 0u) { printf("FAIL: hot_pk_eng=%u != 0\n", hot_pk_eng); fail = 1; }

    return fail ? 1 : 0;
}
