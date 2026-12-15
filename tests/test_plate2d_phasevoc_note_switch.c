/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * Regression Audit for #82 PLATE-2D & #81 PHASE-VOC Multi-Pitch Note Switching:
 *   - Exercises EVERY built-in preset of #82 PLATE-2D and #81 PHASE-VOC
 *   - Plays a 6-note multi-pitch sequence combining legato transitions,
 *     staccato transitions, and 2-octave pitch jumps:
 *       Note 1: C4 (60) baseline
 *       Note 2: E4 (64) legato overlap
 *       Note 3: C2 (36) staccato (>2 octaves down)
 *       Note 4: C4 (60) staccato (+2 octaves up)
 *       Note 5: C6 (84) legato overlap (+2 octaves up)
 *       Note 6: C4 (60) legato overlap (-2 octaves down)
 *   - Asserts per preset:
 *       * 0 NaN / Inf samples
 *       * 0 clipping (|x| < 0.96)
 *       * Healthy non-silent RMS on Note 1..6
 *       * Note 2..6 peak HF derivative (max |x[n]-x[n-1]|) & HF energy ratio
 *         stay bounded relative to Note 1 (catches screech/distortion bursts)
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
    float    rms;
    float    max_pk;
    float    max_dv;
    float    hf_ratio;
    float    sfm;
    int      nan_c;
    int      clip_c;
    double   sq_sum;
    double   diff_sq_sum;
    uint32_t nsamp;
    float    dft_ring[512];
    uint32_t dft_pos;
} note_metrics_t;

typedef struct {
    float    prev_l;
    float    prev_r;
    int      have_prev;
    uint32_t abs_blk;
} stream_state_t;

static void step_note_blocks(uint32_t nblk, stream_state_t *st, note_metrics_t *nm)
{
    int32_t lr[2 * CTL];
    uint32_t b, i;
    for (b = 0u; b < nblk; b++) {
        for (i = 0u; i < CTL; i++) {
            uint32_t idx = ul_ain_w & (UL_AIN_LEN - 1u);
            ul_ain_ring[idx] = (int16_t)(8000.0 * sin(2.0 * 3.141592653589793 * 220.0 * (double)(st->abs_blk * CTL + i) / (double)FS));
            ul_ain_w++;
        }
        st->abs_blk++;
        ul_blk_id++;
        mix_block(lr, CTL);
        for (i = 0u; i < CTL; i++) {
            float fl = ul_f32_out_valid ? ul_f32_out_l[i] : ((float)lr[2u * i] / 32768.0f);
            float fr = ul_f32_out_valid ? ul_f32_out_r[i] : ((float)lr[2u * i + 1u] / 32768.0f);
            if (!isfinite(fl) || !isfinite(fr)) {
                if (nm) nm->nan_c++;
                st->have_prev = 0;
                continue;
            }
            float al = fabsf(fl), ar = fabsf(fr);
            if (nm) {
                if (al >= 0.96f || ar >= 0.96f) nm->clip_c++;
                if (al > nm->max_pk) nm->max_pk = al;
                if (ar > nm->max_pk) nm->max_pk = ar;
                nm->sq_sum += 0.5 * ((double)fl * fl + (double)fr * fr);
                nm->dft_ring[nm->dft_pos & 511u] = 0.5f * (fl + fr);
                nm->dft_pos++;
                nm->nsamp++;
            }
            if (st->have_prev && nm) {
                float dvl = fl - st->prev_l;
                float dvr = fr - st->prev_r;
                float adv = fmaxf(fabsf(dvl), fabsf(dvr));
                if (adv > nm->max_dv) nm->max_dv = adv;
                nm->diff_sq_sum += 0.5 * ((double)dvl * dvl + (double)dvr * dvr);
            }
            st->prev_l = fl;
            st->prev_r = fr;
            st->have_prev = 1;
        }
    }
}

static float compute_dft512_sfm(const float *ring, uint32_t pos, uint32_t avail)
{
    static int init = 0;
    static float win[512], cos_t[256][512], sin_t[256][512];
    uint32_t i, k;
    if (avail < 512u)
        return 0.0f;
    if (!init) {
        const double two_pi = 6.28318530717958647692;
        for (i = 0u; i < 512u; i++)
            win[i] = (float)(0.5 * (1.0 - cos(two_pi * (double)i / 512.0)));
        for (k = 1u; k < 256u; k++) {
            for (i = 0u; i < 512u; i++) {
                double th = two_pi * (double)(k * i) / 512.0;
                cos_t[k][i] = (float)cos(th);
                sin_t[k][i] = (float)sin(th);
            }
        }
        init = 1;
    }
    float xw[512];
    uint32_t start = pos & 511u;
    for (i = 0u; i < 512u; i++)
        xw[i] = ring[(start + i) & 511u] * win[i];

    double sum_log = 0.0, sum_lin = 0.0;
    const uint32_t nb = 255u;
    for (k = 1u; k < 256u; k++) {
        double re = 0.0, im = 0.0;
        const float *ck = cos_t[k];
        const float *sk = sin_t[k];
        for (i = 0u; i < 512u; i++) {
            float s = xw[i];
            re += (double)s * ck[i];
            im -= (double)s * sk[i];
        }
        double pwr = re * re + im * im + 1e-12;
        sum_log += log(pwr);
        sum_lin += pwr;
    }
    if (sum_lin <= 1e-10)
        return 0.0f;
    double geo = exp(sum_log / (double)nb);
    double ari = sum_lin / (double)nb;
    double sfm = geo / ari;
    return (sfm > 1.0) ? 1.0f : (float)sfm;
}

static void finalize_note_metrics(note_metrics_t *nm)
{
    if (nm->nsamp > 0u && nm->sq_sum > 1e-12) {
        nm->rms = (float)sqrt(nm->sq_sum / (double)nm->nsamp);
        nm->hf_ratio = (float)(nm->diff_sq_sum / (4.0 * nm->sq_sum));
        nm->sfm = compute_dft512_sfm(nm->dft_ring, nm->dft_pos, nm->nsamp);
    } else {
        nm->rms = 0.0f;
        nm->hf_ratio = 0.0f;
        nm->sfm = 0.0f;
    }
}

static int audit_engine_presets(uint32_t eng_id, const char *eng_label)
{
    const engine_t *eng = ENGINES[eng_id];
    uint32_t nprs = eng->npresets;
    uint32_t pi, k;
    int fails = 0;

    /* 6-note multi-pitch sequence:
     *   0: C4 (60) baseline
     *   1: E4 (64) legato overlap
     *   2: C2 (36) staccato (>2 octaves down)
     *   3: C4 (60) staccato (+2 octaves up)
     *   4: C6 (84) legato overlap (+2 octaves up)
     *   5: C4 (60) legato overlap (-2 octaves down) */
    static const uint8_t seq_notes[6] = { 60u, 64u, 36u, 60u, 84u, 60u };
    static const uint8_t is_legato[6] = { 0u,  1u,  0u,  0u,  1u,  1u  };

    printf("=== #%u %s (%u presets) Note-Switch & Pitch-Jump Audit ===\n",
           (unsigned)eng_id, eng_label, (unsigned)nprs);

    for (pi = 0u; pi < nprs; pi++) {
        note_metrics_t nm[6];
        note_metrics_t tail;
        stream_state_t st;
        memset(nm, 0, sizeof nm);
        memset(&tail, 0, sizeof tail);
        memset(&st, 0, sizeof st);

        reset_all();
        trk_init_sound(&trk[0], eng_id, pi);

        /* Run 6-note sequence */
        for (k = 0u; k < 6u; k++) {
            trk_note_on(&trk[0], seq_notes[k], 108u);
            if (is_legato[k]) {
                /* 24 blocks (~17.4 ms) legato overlap before releasing previous note */
                step_note_blocks(24u, &st, &nm[k]);
                trk_note_off(&trk[0], seq_notes[k - 1u]);
                step_note_blocks(326u, &st, &nm[k]);
            } else {
                step_note_blocks(350u, &st, &nm[k]);
            }
            finalize_note_metrics(&nm[k]);

            if (k < 5u && !is_legato[k + 1u]) {
                /* Staccato gap (~0.20s release tail overlap on Note 1->2, brief gap on others) */
                uint32_t gap_blks = (k == 0u || k == 2u) ? 275u : 48u;
                trk_note_off(&trk[0], seq_notes[k]);
                step_note_blocks(gap_blks, &st, &tail);
            }
        }
        trk_note_off(&trk[0], seq_notes[5]);
        step_note_blocks(80u, &st, &tail);

        /* Additional explicit 0.20s Release-Tail Staccato Note 1 -> Note 2 Noise-Floor Check */
        note_metrics_t rel_n1, rel_n2, rel_gap;
        memset(&rel_n1, 0, sizeof rel_n1);
        memset(&rel_n2, 0, sizeof rel_n2);
        memset(&rel_gap, 0, sizeof rel_gap);
        memset(&st, 0, sizeof st);
        reset_all();
        trk_init_sound(&trk[0], eng_id, pi);
        trk_note_on(&trk[0], 60u, 108u);
        step_note_blocks(400u, &st, &rel_n1);
        finalize_note_metrics(&rel_n1);
        trk_note_off(&trk[0], 60u);
        step_note_blocks(275u, &st, &rel_gap); /* 0.20s release tail before Note 2 */
        trk_note_on(&trk[0], 64u, 108u);
        step_note_blocks(400u, &st, &rel_n2);
        finalize_note_metrics(&rel_n2);
        trk_note_off(&trk[0], 64u);
        step_note_blocks(64u, &st, &rel_gap);

        int preset_bad = 0;
        const char *reason = "";
        int tot_nan = tail.nan_c;
        int tot_clip = tail.clip_c;
        float worst_pk = tail.max_pk;
        float min_rms = 999.0f;
        float max_dv_ratio = 0.0f;
        float max_hf_ratio = 0.0f;
        float worst_dv = 0.0f;

        for (k = 0u; k < 6u; k++) {
            tot_nan += nm[k].nan_c;
            tot_clip += nm[k].clip_c;
            if (nm[k].max_pk > worst_pk) worst_pk = nm[k].max_pk;
            if (nm[k].rms < min_rms) min_rms = nm[k].rms;
            if (nm[k].max_dv > worst_dv) worst_dv = nm[k].max_dv;
            if (nm[k].hf_ratio > max_hf_ratio) max_hf_ratio = nm[k].hf_ratio;
        }

        if (tot_nan > 0) {
            preset_bad = 1;
            reason = "NAN";
        } else if (tot_clip > 0 || worst_pk >= 0.96f) {
            preset_bad = 1;
            reason = "CLIP";
        } else if (min_rms < 0.008f) {
            preset_bad = 1;
            reason = "SILENT_NOTE";
        } else {
            float base_dv = fmaxf(nm[0].max_dv, 0.06f);
            float base_hf = fmaxf(nm[0].hf_ratio, 0.02f);
            float base_sfm = fmaxf(nm[0].sfm, 0.04f);
            for (k = 1u; k < 6u; k++) {
                float dv_r = nm[k].max_dv / base_dv;
                float hf_r = nm[k].hf_ratio / base_hf;
                if (dv_r > max_dv_ratio) max_dv_ratio = dv_r;

                /* Same-pitch return checks (Note 4 & Note 6 are C4 == Note 1): strict HF & dv bounds */
                int same_pitch_as_n1 = (seq_notes[k] == seq_notes[0]);
                float dv_lim = same_pitch_as_n1 ? (base_dv * 2.50f + 0.08f) : (base_dv * 4.50f + 0.14f);
                float hf_lim = same_pitch_as_n1 ? fmaxf(base_hf * 3.00f, 0.12f) : fmaxf(base_hf * 6.50f, 0.25f);
                if (nm[k].max_dv > 0.85f || nm[k].max_dv > dv_lim) {
                    preset_bad = 1;
                    reason = "DV_BURST";
                    break;
                }
                if (nm[k].hf_ratio > 0.65f || (nm[k].hf_ratio > 0.06f && nm[k].hf_ratio > hf_lim && hf_r > 6.50f)) {
                    preset_bad = 1;
                    reason = "HF_SCREECH";
                    break;
                }
                if (nm[k].sfm > fmaxf(base_sfm * 4.0f, 0.35f) && nm[k].sfm > 0.28f) {
                    preset_bad = 1;
                    reason = "SFM_NOISE_FLOOR";
                    break;
                }
            }
            if (!preset_bad) {
                float rel_base_sfm = fmaxf(rel_n1.sfm, 0.04f);
                if (rel_n2.nan_c > 0 || rel_gap.nan_c > 0) {
                    preset_bad = 1;
                    reason = "REL_NAN";
                } else if (rel_n2.rms < 0.008f) {
                    preset_bad = 1;
                    reason = "REL_SILENT";
                } else if (rel_n2.sfm > fmaxf(rel_base_sfm * 3.5f, 0.32f) && rel_n2.sfm > 0.26f) {
                    preset_bad = 1;
                    reason = "REL_NOISE_SPIKE";
                }
            }
        }

        if (preset_bad) {
            fails++;
            printf("  [FAIL] #%02u %-22s (%s) pk=%.3f min_rms=%.4f n1_sfm=%.3f rel_sfm=%.3f->%.3f n1_dv=%.3f worst_dv=%.3f (x%.2f) n1_hf=%.3f max_hf=%.3f\n",
                   (unsigned)pi, eng->presets[pi].name, reason,
                   worst_pk, min_rms, nm[0].sfm, rel_n1.sfm, rel_n2.sfm,
                   nm[0].max_dv, worst_dv, max_dv_ratio, nm[0].hf_ratio, max_hf_ratio);
            for (k = 0u; k < 6u; k++) {
                printf("         N%u(m%u): rms=%.4f pk=%.3f dv=%.3f hf=%.4f sfm=%.4f\n",
                       (unsigned)(k + 1u), (unsigned)seq_notes[k],
                       nm[k].rms, nm[k].max_pk, nm[k].max_dv, nm[k].hf_ratio, nm[k].sfm);
            }
        } else {
            printf("  [PASS] #%02u %-22s pk=%.3f min_rms=%.4f sfm=%.3f/%.3f n1_dv=%.3f worst_dv=%.3f n1_hf=%.3f max_hf=%.3f\n",
                   (unsigned)pi, eng->presets[pi].name,
                   worst_pk, min_rms, rel_n1.sfm, rel_n2.sfm,
                   nm[0].max_dv, worst_dv, nm[0].hf_ratio, max_hf_ratio);
        }
    }

    printf("  Summary #%u %s: %u/%u passed, %d failed\n\n",
           (unsigned)eng_id, eng_label, (unsigned)(nprs - (uint32_t)fails), (unsigned)nprs, fails);
    return fails;
}

int main(void)
{
    int fails = 0;
    setvbuf(stdout, NULL, _IONBF, 0);
    mi_w3_bind_fx(&ul_w3_hooks);
    mi_w3_bind_synth(&ul_w3_hooks);
#ifdef UNLEASHED_UL_V220_ENGINES_H
    mi_v220_bind_neural(&ul_v220_neural_hooks);
#endif

    fails += audit_engine_presets(ENGI_PLATE_2D, "PLATE-2D");
    fails += audit_engine_presets(ENGI_PHASE_VOC, "PHASE-VOC");

    printf("NOTE_SWITCH_AUDIT: total_failures=%d\n", fails);
    return fails ? 1 : 0;
}
