/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * All-69-Engine Preset Distinctness & Acoustic Variety Audit:
 *   - Samples up to 8 evenly distributed shown presets per selectable engine (NENG_SHOWN)
 *   - Measures RMS, ITU-style 4-band energy profile (low / mid / himid / air),
 *     spectral centroid (Hz), zero-crossing rate (Hz), and early/late envelope ratio
 *   - Detects collapsed, silent, INIT-stuck, or duplicate preset clusters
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

#define PD_FFT_N 4096u
static float pd_re[PD_FFT_N];
static float pd_im[PD_FFT_N];
static float pd_win[PD_FFT_N];

typedef struct {
    float rms;
    float rms_early;
    float rms_late;
    float env_ratio;
    float centroid_log;
    float b_low;
    float b_mid;
    float b_himid;
    float b_air;
    float zcr_khz;
    int   nan_c;
} pd_feat_t;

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

static void compute_spectrum(const float *buf, pd_feat_t *f)
{
    uint32_t i, j, len, half, step;
    double tot_e = 0.0, w_freq = 0.0;
    double e_low = 0.0, e_mid = 0.0, e_himid = 0.0, e_air = 0.0;
    const double two_pi = 6.28318530717958647692;
    for (i = 0u; i < PD_FFT_N; i++) {
        float w = 0.5f * (1.0f - cosf((float)(two_pi * (double)i / (double)(PD_FFT_N - 1u))));
        pd_re[i] = buf[i] * w;
        pd_im[i] = 0.0f;
    }
    for (i = 1u, j = 0u; i < PD_FFT_N; i++) {
        uint32_t bit = PD_FFT_N >> 1;
        for (; j & bit; bit >>= 1) j ^= bit;
        j ^= bit;
        if (i < j) {
            float tr = pd_re[i], ti = pd_im[i];
            pd_re[i] = pd_re[j]; pd_im[i] = pd_im[j];
            pd_re[j] = tr;       pd_im[j] = ti;
        }
    }
    for (len = 2u; len <= PD_FFT_N; len <<= 1) {
        double ang = -two_pi / (double)len;
        float wlen_r = (float)cos(ang), wlen_i = (float)sin(ang);
        half = len >> 1;
        for (i = 0u; i < PD_FFT_N; i += len) {
            float wr = 1.0f, wi = 0.0f;
            for (step = 0u; step < half; step++) {
                uint32_t i0 = i + step, i1 = i + step + half;
                float ur = pd_re[i0], ui = pd_im[i0];
                float vr = pd_re[i1] * wr - pd_im[i1] * wi;
                float vi = pd_re[i1] * wi + pd_im[i1] * wr;
                pd_re[i0] = ur + vr; pd_im[i0] = ui + vi;
                pd_re[i1] = ur - vr; pd_im[i1] = ui - vi;
                float nwr = wr * wlen_r - wi * wlen_i;
                wi = wr * wlen_i + wi * wlen_r;
                wr = nwr;
            }
        }
    }
    for (i = 1u; i < PD_FFT_N / 2u; i++) {
        double hz = ((double)FS * (double)i) / (double)PD_FFT_N;
        double e = (double)pd_re[i] * pd_re[i] + (double)pd_im[i] * pd_im[i];
        tot_e += e;
        w_freq += hz * e;
        if (hz < 250.0) e_low += e;
        else if (hz < 2000.0) e_mid += e;
        else if (hz < 6000.0) e_himid += e;
        else e_air += e;
    }
    if (tot_e > 1e-12) {
        float cent = (float)(w_freq / tot_e);
        f->centroid_log = log2f((cent > 40.0f ? cent : 40.0f) / 100.0f);
        f->b_low   = (float)(e_low / tot_e);
        f->b_mid   = (float)(e_mid / tot_e);
        f->b_himid = (float)(e_himid / tot_e);
        f->b_air   = (float)(e_air / tot_e);
    } else {
        f->centroid_log = 0.0f;
        f->b_low = f->b_mid = f->b_himid = f->b_air = 0.0f;
    }
}

static void extract_features(uint32_t e, uint32_t pi, pd_feat_t *out)
{
    enum { NBLK = 512u };
    int32_t lr[2 * CTL];
    double sq_tot = 0.0, sq_early = 0.0, sq_late = 0.0;
    uint32_t b, i, zc = 0u, eff_e;
    float prev_m = 0.0f;
    int nan_c = 0;

    reset_all();
    trk_init_sound(&trk[0], e, pi);
    eff_e = trk[0].eng_req;

    /* Play middle register note C4 (or C2 kick for drum engines / bass) */
    uint8_t note = (eff_e == ENGI_DRUM || eff_e == ENGI_DRUMX || eff_e == ENGI_HEX) ? 36u : 60u;
    trk_note_on(&trk[0], note, 110u);

    for (b = 0u; b < NBLK; b++) {
        if ((eff_e == ENGI_DRUM || eff_e == ENGI_DRUMX || eff_e == ENGI_HEX) && b == 256u) {
            trk_note_on(&trk[0], 42u, 110u);
        }
        for (i = 0u; i < CTL; i++) {
            uint32_t idx = ul_ain_w & (UL_AIN_LEN - 1u);
            ul_ain_ring[idx] = (int16_t)(8000.0 * sin(2.0 * 3.141592653589793 * 220.0 * (double)(b * CTL + i) / (double)FS));
            ul_ain_w++;
        }
        ul_blk_id++;
        mix_block(lr, CTL);
        for (i = 0u; i < CTL; i++) {
            float fl = ul_f32_out_valid ? ul_f32_out_l[i] : ((float)lr[2u * i] / 32768.0f);
            float fr = ul_f32_out_valid ? ul_f32_out_r[i] : ((float)lr[2u * i + 1u] / 32768.0f);
            float mono = 0.5f * (fl + fr);
            uint32_t s_abs = b * CTL + i;
            if (!isfinite(fl) || !isfinite(fr)) { nan_c++; continue; }
            if (s_abs < PD_FFT_N) pd_win[s_abs] = mono;
            if ((mono >= 0.0f && prev_m < 0.0f) || (mono < 0.0f && prev_m >= 0.0f)) zc++;
            prev_m = mono;
            double e2 = 0.5 * ((double)fl * fl + (double)fr * fr);
            sq_tot += e2;
            if (b < 96u) sq_early += e2;
            else if (b >= 384u) sq_late += e2;
        }
    }

    out->rms = (float)sqrt(sq_tot / (double)(NBLK * CTL));
    out->rms_early = (float)sqrt(sq_early / (double)(96u * CTL));
    out->rms_late  = (float)sqrt(sq_late  / (double)((NBLK - 384u) * CTL));
    out->env_ratio = out->rms_late / (out->rms_early + 0.002f);
    if (out->env_ratio > 2.5f) out->env_ratio = 2.5f;
    out->zcr_khz = (float)((double)zc / ((double)(NBLK * CTL) / (double)FS)) * 0.001f;
    out->nan_c = nan_c;
    compute_spectrum(pd_win, out);
}

static float feat_dist(const pd_feat_t *a, const pd_feat_t *b)
{
    float dc = (a->centroid_log - b->centroid_log) * 0.60f;
    float db0 = (a->b_low   - b->b_low)   * 2.2f;
    float db1 = (a->b_mid   - b->b_mid)   * 2.0f;
    float db2 = (a->b_himid - b->b_himid) * 2.2f;
    float db3 = (a->b_air   - b->b_air)   * 2.5f;
    float de  = (a->env_ratio - b->env_ratio) * 0.90f;
    float dz  = (a->zcr_khz   - b->zcr_khz)   * 0.25f;
    float dr  = logf((a->rms + 0.005f) / (b->rms + 0.005f)) * 0.40f;
    return sqrtf(dc * dc + db0 * db0 + db1 * db1 + db2 * db2 + db3 * db3 + de * de + dz * dz + dr * dr);
}

static int pd_match_engine(uint32_t e, const char *spec)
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
    uint32_t r, fail_eng = 0u, total_sampled = 0u, matched_engs = 0u;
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

    printf("=== All-%u-Engine Preset Distinctness & Acoustic Variety Audit ===\n", (unsigned)NENG_SHOWN);
    printf("%-3s %-10s %4s %4s  %7s %7s %7s  %s\n",
           "ID", "ENGINE", "NSHW", "SAMP", "MIN_D", "AVG_D", "MAX_D", "STATUS");
    printf("--- ---------- ---- ----  ------- ------- -------  ------\n");

    for (r = 0u; r < NENG_SHOWN; r++) {
        uint32_t e = eng_vis(r);
        const engine_t *eng = ENGINES[e];
        uint32_t nshown = preset_shown(e);
        if (!pd_match_engine(e, filter_spec)) {
            if (nshown > 0u) {
                set_engine_of(&trk[0], e);
                apply_preset_to(&trk[0], preset_orig(eng, 0u));
                apply_preset_to(&trk[0], preset_orig(eng, nshown - 1u));
            }
            continue;
        }
        matched_engs++;
        pd_feat_t feats[8];
        uint32_t pis[8];
        uint32_t nsamp = 0u, k;
        uint32_t silent_cnt = 0u, nan_cnt = 0u, dup_pairs = 0u, tot_pairs = 0u;
        float min_d = 99.0f, max_d = 0.0f, sum_d = 0.0f;

        if (nshown == 0u) {
            pis[0] = PRESET_INIT_SLOT;
            nsamp = 1u;
        } else if (nshown <= 8u) {
            nsamp = nshown;
            for (k = 0u; k < nsamp; k++) {
                uint32_t rem = k, pi = 0u;
                for (; preset_orig(eng, pi) != pi || rem--; pi++) ;
                pis[k] = pi;
            }
        } else {
            nsamp = 8u;
            for (k = 0u; k < nsamp; k++) {
                uint32_t idx = (k * (nshown - 1u)) / (nsamp - 1u);
                uint32_t rem = idx, pi = 0u;
                for (; preset_orig(eng, pi) != pi || rem--; pi++) ;
                pis[k] = pi;
            }
        }

        for (k = 0u; k < nsamp; k++) {
            extract_features(e, pis[k], &feats[k]);
            total_sampled++;
            if (feats[k].rms < 0.002f) silent_cnt++;
            if (feats[k].nan_c > 0) nan_cnt++;
        }

        if (nsamp >= 2u) {
            uint32_t i, j;
            for (i = 0u; i < nsamp; i++) {
                for (j = i + 1u; j < nsamp; j++) {
                    float d = feat_dist(&feats[i], &feats[j]);
                    if (d < min_d) min_d = d;
                    if (d > max_d) max_d = d;
                    if (d < 0.030f) dup_pairs++;
                    sum_d += d;
                    tot_pairs++;
                }
            }
        } else {
            min_d = 1.0f;
            max_d = 1.0f;
            sum_d = 1.0f;
            tot_pairs = 1u;
        }

        float avg_d = sum_d / (float)tot_pairs;
        int collapsed = (nsamp >= 3u) && (max_d < 0.10f || (dup_pairs * 2u > tot_pairs));
        int bad = (nan_cnt > 0u) || (silent_cnt > 0u) || collapsed;
        if (bad) fail_eng++;

        printf("%-3u %-10s %4u %4u  %7.3f %7.3f %7.3f  %s%s\n",
               (unsigned)e, N_ENGNAME[e], (unsigned)nshown, (unsigned)nsamp,
               min_d, avg_d, max_d,
               bad ? "FAIL" : "PASS",
               silent_cnt ? " [SILENT]" : (collapsed ? " [COLLAPSED]" : (nan_cnt ? " [NAN]" : "")));
    }

    if (matched_engs == 0u) {
        fprintf(stderr, "ERROR: --engine '%s' matched 0 engines\n", filter_spec ? filter_spec : "");
        return 2;
    }
    printf("\nDISTINCTNESS SUMMARY: sampled=%u presets across %u engines, failed_engines=%u\n",
           (unsigned)total_sampled, (unsigned)matched_engs, (unsigned)fail_eng);
    return fail_eng ? 1 : 0;
}
