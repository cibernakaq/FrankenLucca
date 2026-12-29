/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * Objective 20-Dimensional Acoustic Preset Diversity Matrix (v5.37):
 *   - Renders every built-in preset across all NENG_SHOWN engines (C4, vel=110)
 *   - Pre-normalizes each waveform by ITU-R BS.1770-4 / RMS to -16 LUFS so loudness
 *     never masks timbre similarity
 *   - Extracts a 20-dim acoustic feature vector:
 *       [0..12]  13 MFCCs (20-band Mel log-energy DCT-II, c0..c12)
 *       [13]     Log Spectral Centroid (normalized Hz)
 *       [14]     Spectral Flatness (geometric/arithmetic mean)
 *       [15..18] 4 Spectral Energy Band Ratios (Low/Mid/HiMid/Air)
 *       [19]     Crest / Envelope + ZCR composite index
 *   - Computes per-engine pairwise Euclidean diversity (mean, min, near-duplicate count)
 *     and writes build/preset_diversity_latest.csv.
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
{ (void)rank; (void)step; (void)note; (void)flags; (void)name12; return 0; }

#define FELUCCA_OTA 1
#define FELUCCA_FLASH 0
#define FELUCCA_ID "FM-1_400"
#define FL_IN(o, n, lo, hi) ((o) >= (lo) && (o) <= (hi) && (n) <= (hi) - (o))
#ifndef FELUCCA_VERSION
#define FELUCCA_VERSION "v5.37"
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
static void lcd_fill(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint16_t c) { (void)x;(void)y;(void)w;(void)h;(void)c; }
static void lcd_sync(void) {}
static void lcd_power(uint32_t s) { (void)s; }
static void lcd_wake_now(void) {}
static void lcd_blit(uint32_t x, uint32_t y, uint32_t w, uint32_t h, const uint16_t *p) { (void)x;(void)y;(void)w;(void)h;(void)p; }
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
static void sk_notes_resize_span(uint32_t ti, uint32_t st, uint32_t olen, uint32_t nlen, uint32_t nt) { (void)ti;(void)st;(void)olen;(void)nlen;(void)nt; }
static int32_t ul_touch_event(uint32_t kind, int32_t x, int32_t y, uint32_t flags) { (void)kind;(void)x;(void)y;(void)flags; return 0; }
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

#define DIV_FFT_N 1024u
#define DIV_MEL_B 20u
#define DIV_DIM   20u
#define DIV_MAX_P 256u
#define DIV_NBLK  689u /* ~0.50 s capture at 44.1 kHz / 32 */

static void div_fft(float *re, float *im, uint32_t n)
{
    uint32_t i, j = 0u, len, half;
    for (i = 0u; i < n; i++) {
        if (i < j) {
            float tr = re[i]; re[i] = re[j]; re[j] = tr;
            float ti = im[i]; im[i] = im[j]; im[j] = ti;
        }
        uint32_t m = n >> 1;
        while (m >= 1u && (j & m)) { j ^= m; m >>= 1; }
        j |= m;
    }
    for (len = 2u; len <= n; len <<= 1) {
        half = len >> 1;
        float ang = -6.28318530718f / (float)len;
        float wmr = cosf(ang), wmi = sinf(ang);
        for (i = 0u; i < n; i += len) {
            float wr = 1.0f, wi = 0.0f;
            for (j = 0u; j < half; j++) {
                uint32_t a = i + j, b = a + half;
                float tr = wr * re[b] - wi * im[b];
                float ti = wr * im[b] + wi * re[b];
                re[b] = re[a] - tr; im[b] = im[a] - ti;
                re[a] += tr; im[a] += ti;
                float nw = wr * wmr - wi * wmi;
                wi = wr * wmi + wi * wmr;
                wr = nw;
            }
        }
    }
}

static inline float hz_to_mel(float f) { return 2595.0f * log10f(1.0f + f / 700.0f); }
static inline float mel_to_hz(float m) { return 700.0f * (powf(10.0f, m / 2595.0f) - 1.0f); }

static void reset_all(void)
{
    uint32_t i;
    memset(&song, 0, sizeof song);
    memset(trk, 0, sizeof trk);
    memset(&chain, 0, sizeof chain);
    chain_defaults(&chain_config);
    memset(&ui, 0, sizeof ui);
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
#ifdef MIR_STRIDE
    memset(&mir, 0, sizeof mir);
#endif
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
}

static void trk_init_sound(track_t *t, uint32_t e, uint32_t pi)
{
    int32_t warm[2 * CTL];
    set_engine_of(t, e);
    apply_preset_to(t, pi);
    t->engine = t->eng_req;
    mix_block(warm, CTL);
}

static void extract_vec20(const float *buf, uint32_t total, float lufs, float pk, float out_v[DIV_DIM])
{
    float re[DIV_FFT_N], im[DIV_FFT_N], mag[DIV_FFT_N / 2u];
    float mel_e[DIV_MEL_B];
    double log_sum = 0.0, lin_sum = 0.0, num_c = 0.0, den_c = 0.0;
    double b_lo = 0.0, b_mid = 0.0, b_hi = 0.0, b_air = 0.0;
    uint32_t off = (total > DIV_FFT_N + 512u) ? 512u : 0u;
    float norm_g = powf(10.0f, (-16.0f - lufs) / 20.0f);
    if (norm_g > 16.0f) norm_g = 16.0f;
    if (norm_g < 0.05f) norm_g = 0.05f;

    uint32_t zc = 0u;
    float prev = 0.0f;
    for (uint32_t i = 0u; i < DIV_FFT_N; i++) {
        float x = (off + i < total ? buf[off + i] : 0.0f) * norm_g;
        if (i > 0u && ((x >= 0.0f && prev < 0.0f) || (x < 0.0f && prev >= 0.0f))) zc++;
        prev = x;
        float w = 0.5f - 0.5f * cosf(6.28318530718f * (float)i / (float)(DIV_FFT_N - 1u));
        re[i] = x * w;
        im[i] = 0.0f;
    }
    div_fft(re, im, DIV_FFT_N);
    uint32_t half = DIV_FFT_N / 2u;
    for (uint32_t k = 1u; k < half; k++) {
        float m = sqrtf(re[k] * re[k] + im[k] * im[k]) + 1e-7f;
        float e = m * m;
        mag[k] = m;
        float hz = (float)k * (float)FS / (float)DIV_FFT_N;
        log_sum += log((double)m);
        lin_sum += (double)m;
        num_c += (double)hz * (double)e;
        den_c += (double)e;
        if (hz < 300.0f) b_lo += e;
        else if (hz < 1500.0f) b_mid += e;
        else if (hz < 5000.0f) b_hi += e;
        else b_air += e;
    }
    mag[0] = 0.0f;
    float m_lo = hz_to_mel(60.0f), m_hi = hz_to_mel((float)FS * 0.45f);
    for (uint32_t b = 0u; b < DIV_MEL_B; b++) {
        float f0 = mel_to_hz(m_lo + (m_hi - m_lo) * (float)b / (float)(DIV_MEL_B + 1u));
        float fc = mel_to_hz(m_lo + (m_hi - m_lo) * (float)(b + 1u) / (float)(DIV_MEL_B + 1u));
        float f1 = mel_to_hz(m_lo + (m_hi - m_lo) * (float)(b + 2u) / (float)(DIV_MEL_B + 1u));
        float e_b = 1e-7f;
        for (uint32_t k = 1u; k < half; k++) {
            float hz = (float)k * (float)FS / (float)DIV_FFT_N;
            if (hz > f0 && hz < f1) {
                float w = (hz <= fc) ? ((hz - f0) / fmaxf(fc - f0, 1.0f)) : ((f1 - hz) / fmaxf(f1 - fc, 1.0f));
                e_b += w * mag[k] * mag[k];
            }
        }
        mel_e[b] = logf(e_b);
    }
    /* 13 MFCCs (DCT-II) */
    for (uint32_t c = 0u; c < 13u; c++) {
        float s = 0.0f;
        for (uint32_t b = 0u; b < DIV_MEL_B; b++)
            s += mel_e[b] * cosf(3.14159265f * (float)c * ((float)b + 0.5f) / (float)DIV_MEL_B);
        out_v[c] = s * (c == 0u ? 0.05f : 0.14f);
    }
    float cent = (den_c > 1e-9) ? (float)(num_c / den_c) : 0.0f;
    float flat = (lin_sum > 1e-9) ? (float)(exp(log_sum / (double)(half - 1u)) / (lin_sum / (double)(half - 1u))) : 0.0f;
    float bt = (float)(b_lo + b_mid + b_hi + b_air + 1e-9);
    float pk_db = 20.0f * log10f(fmaxf(pk, 1e-4f));
    float crest = fmaxf(0.0f, fminf(30.0f, pk_db - lufs)) / 15.0f;
    float zcr = (float)zc / (float)DIV_FFT_N * 4.0f;
    out_v[13] = log2f(fmaxf(cent, 40.0f) / 40.0f) * 0.25f;
    out_v[14] = flat * 2.0f;
    out_v[15] = (float)(b_lo / bt) * 2.0f;
    out_v[16] = (float)(b_mid / bt) * 2.0f;
    out_v[17] = (float)(b_hi / bt) * 2.0f;
    out_v[18] = (float)(b_air / bt) * 2.0f;
    out_v[19] = 0.5f * (crest + zcr);
}

int main(int argc, char **argv)
{
    const char *csv_path = "build/preset_diversity_latest.csv";
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--dump-csv") == 0 && i + 1 < argc)
            csv_path = argv[++i];
    }
    FILE *csv = fopen(csv_path, "wb");
    if (csv)
        fprintf(csv, "eng_id,eng_name,n_presets,mean_dist,min_dist,near_dup_pairs,status\n");

    mi_w3_bind_fx(&ul_w3_hooks);
    mi_w3_bind_synth(&ul_w3_hooks);
#ifdef UNLEASHED_UL_V220_ENGINES_H
    mi_v220_bind_neural(&ul_v220_neural_hooks);
#endif

    static float cap[DIV_NBLK * CTL];
    static float vecs[DIV_MAX_P][DIV_DIM];
    uint32_t low_div = 0u, tot_eng = 0u;
    printf("=== Objective 20-Dim BS.1770 Preset Diversity Matrix ===\n");
    printf("%-3s %-10s %4s %8s %8s %6s  %s\n", "ID", "ENGINE", "NPRE", "MEAN_D", "MIN_D", "NDUP", "STATUS");
    for (uint32_t r = 0u; r < NENG_SHOWN; r++) {
        uint32_t e = eng_vis(r);
        const engine_t *eng = ENGINES[e];
        uint32_t nshown = preset_shown(e);
        uint32_t cnt = 0u;
        for (uint32_t idx = 0u; idx < nshown && cnt < DIV_MAX_P; idx++) {
            uint32_t pi, rem = idx;
            for (pi = 0u; preset_orig(eng, pi) != pi || rem--; pi++) ;
            int32_t lr[2 * CTL];
            reset_all();
            trk_init_sound(&trk[0], e, pi);
            ul_lufs_init(&ul_lufs_master, FS);
            ul_pre_lim_reset_metrics();
            uint8_t note = (e == ENGI_DRUM || e == ENGI_DRUMX || e == ENGI_HEX) ? 36u : 60u;
            trk_note_on(&trk[0], note, 110u);
            float pk = 0.0f;
            double sum_sq = 0.0;
            for (uint32_t b = 0u; b < DIV_NBLK; b++) {
                ul_blk_id++;
                mix_block(lr, CTL);
                for (uint32_t s = 0u; s < CTL; s++) {
                    float fl = ul_f32_out_valid ? ul_f32_out_l[s] : ((float)lr[2u * s] / 32768.0f);
                    float fr = ul_f32_out_valid ? ul_f32_out_r[s] : ((float)lr[2u * s + 1u] / 32768.0f);
                    float m = 0.5f * (fl + fr);
                    cap[b * CTL + s] = m;
                    float am = fabsf(m);
                    if (am > pk) pk = am;
                    sum_sq += (double)m * (double)m;
                }
            }
            float rms = (float)sqrt(sum_sq / (double)(DIV_NBLK * CTL));
            float lufs = ul_lufs_master.integrated_lufs;
            if (lufs <= -69.5f && rms > 1e-5f) lufs = -0.691f + 20.0f * log10f(rms);
            extract_vec20(cap, DIV_NBLK * CTL, lufs, pk, vecs[cnt]);
            cnt++;
        }
        double d_sum = 0.0;
        double d_min = 999.0;
        uint32_t pairs = 0u, ndup = 0u;
        for (uint32_t a = 0u; a < cnt; a++) {
            for (uint32_t b = a + 1u; b < cnt; b++) {
                double sq = 0.0;
                for (uint32_t k = 0u; k < DIV_DIM; k++) {
                    double df = (double)vecs[a][k] - (double)vecs[b][k];
                    sq += df * df;
                }
                double d = sqrt(sq);
                d_sum += d;
                if (d < d_min) d_min = d;
                if (d < 0.18) {
                    ndup++;
                    printf("    [NDUP] #%u %s: [%u] <-> [%u] d=%.4f\n",
                           (unsigned)e, N_ENGNAME[e], (unsigned)a, (unsigned)b, d);
                }
                pairs++;
            }
        }
        double d_mean = pairs ? (d_sum / (double)pairs) : 0.0;
        if (pairs == 0u) d_min = 0.0;
        const char *st = (d_mean < 0.85) ? "LOW_DIV" : (ndup > cnt / 2u ? "DUP_WARN" : "OK");
        if (d_mean < 0.85) low_div++;
        tot_eng++;
        printf("%-3u %-10s %4u %8.3f %8.3f %6u  %s\n", (unsigned)e, N_ENGNAME[e], (unsigned)cnt, d_mean, d_min, (unsigned)ndup, st);
        if (csv)
            fprintf(csv, "%u,\"%s\",%u,%.4f,%.4f,%u,%s\n", (unsigned)e, N_ENGNAME[e], (unsigned)cnt, d_mean, d_min, (unsigned)ndup, st);
    }
    if (csv) fclose(csv);
    printf("DIVERSITY SUMMARY: engines=%u low_div=%u csv=%s\n", (unsigned)tot_eng, (unsigned)low_div, csv_path);
    return 0;
}
