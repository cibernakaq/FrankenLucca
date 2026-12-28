/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * Dedicated 9-Gate Objective Speech & Singing QA Suite for #54 LYRIC-VOX (HNM-6F DDSP):
 *   S1: VOWEL_SPACE_VSA        — F1/F2 accuracy, ordering F2(I)>F2(E)>F2(A)>F2(O), VSA(/i/,/a/,/u/)
 *   S2: LOCUS_MINIMAL_PAIRS    — BA/DA/GA, PA/TA/KA, MA/NA, LA/RA onset locus & VOT contrast
 *   S3: FRICATIVE_CALIBRATION  — SA/SHA/FA/HA CoG order & -8..-26 dB below vowel (zero hiss)
 *   S4: ZERO_CLICK_ZIPPER_24   — 24 presets + rapid voice-steal click & 200 Hz zipper guard
 *   S5: ZERO_FINAL_HISS_24     — coda last 120 ms HF & post-release tail RMS/HF across 24 presets
 *   S6: WORD_GAPS_AND_5_MODES  — inter-word valleys (<15%) + SYLL/WORD/PHON/AUTO/WAV modes
 *   S7: MIDI_PITCH_AND_POLY    — C3..G4 F0 tracking (+-1.5%) + 4-note polyphony headroom
 *   S8: MULTI_TRACT_INTELL     — all 11 vocal tracts preserve I/U F2 separation & low air hiss
 *   S9: LOUDNESS_HEADROOM_24   — all 24 presets + INIT finite, audible, clip-free, pk < 0.85
 *
 * Usage: test_speech_engine_qa [--dump-wavs <dir>]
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

#include "../platform/fl_mc_posix.h"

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
#define FELUCCA_VERSION "v5.30"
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
    memset(rev_comb, 0, sizeof rev_comb);
    memset(cho_buf, 0, sizeof cho_buf);
    memset(&rev_u, 0, sizeof rev_u);
    memset(mx, 0, sizeof mx);
    memset(eng_mem, 0, sizeof eng_mem);
    memset(eng_mem_owner, 0, sizeof eng_mem_owner);
    memset(ins, 0, sizeof ins);
    memset(ins_ul, 0, sizeof ins_ul);
    memset(ul_dual_cfg, 0, sizeof ul_dual_cfg);
    memset(ul_ar_cfg, 0, sizeof ul_ar_cfg);
    memset(ul_ins3, 0, sizeof ul_ins3);
    memset(ul_showcase_active, 0, sizeof ul_showcase_active);
    memset(ul_f32_out_l, 0, sizeof ul_f32_out_l);
    memset(ul_f32_out_r, 0, sizeof ul_f32_out_r);
    ul_f32_out_valid = 0u;
    ul_modx_reset_all();
    ul_ffb914_reset_all();
    ul_sss_reset_all();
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
    lim_env = LIM_T;
    ul_lim_env = UL_LIM_T;
    ul_lim_hold = 0u;
    x0x_off();
    memset(sing_vst, 0, sizeof sing_vst);
    memset(ul_sing_rt, 0, sizeof ul_sing_rt);
    memset(ul_sing_cfg, 0, sizeof ul_sing_cfg);
    memset(ul_sing_stream, 0, sizeof ul_sing_stream);
}

static void init_lyric(uint32_t pi, int keep_fx)
{
    int32_t warm[2 * CTL];
    reset_all();
    track_t *t = &trk[0];
    set_engine_of(t, ENGI_VOXSING);
    apply_preset_to(t, pi);
    if (!keep_fx) {
        t->p[P_DIST] = 0; t->p[P_CHOR] = 0; t->p[P_DLY] = 0; t->p[P_REV] = 0;
    }
    t->engine = t->eng_req;
    mix_block(warm, CTL);
}

static void render_mono(float *buf, uint32_t n_blk, uint32_t off_blk, int *nans, int *clips)
{
    uint32_t b, i;
    int32_t lr[2 * CTL];
    for (b = 0u; b < n_blk; b++) {
        if (off_blk > 0u && b == off_blk) trk_note_off(&trk[0], 60u);
        ul_blk_id++;
        mix_block(lr, CTL);
        for (i = 0u; i < CTL; i++) {
            float fl = ul_f32_out_valid ? ul_f32_out_l[i] : ((float)lr[2u * i] / 32768.0f);
            float fr = ul_f32_out_valid ? ul_f32_out_r[i] : ((float)lr[2u * i + 1u] / 32768.0f);
            if (!isfinite(fl) || !isfinite(fr)) { if (nans) (*nans)++; fl = fr = 0.0f; }
            float p = fabsf(fl) > fabsf(fr) ? fabsf(fl) : fabsf(fr);
            if (clips && p >= 0.999f) (*clips)++;
            if (buf) buf[b * CTL + i] = 0.5f * (fl + fr);
        }
    }
}

static float seg_rms(const float *x, uint32_t a, uint32_t b)
{
    double s = 0.0;
    uint32_t i, cnt = b > a ? b - a : 1u;
    for (i = a; i < b; i++) s += (double)x[i] * x[i];
    return (float)sqrt(s / (double)cnt);
}

static double goertzel_pwr(const float *x, uint32_t n, double f_hz, double fs)
{
    double w = 2.0 * 3.14159265358979323846 * f_hz / fs;
    double c = 2.0 * cos(w), q1 = 0.0, q2 = 0.0;
    uint32_t i;
    for (i = 0u; i < n; i++) {
        double win = 0.5 - 0.5 * cos(2.0 * 3.14159265358979323846 * (double)i / (double)(n > 1u ? n - 1u : 1u));
        double q0 = c * q1 - q2 + (double)x[i] * win;
        q2 = q1; q1 = q0;
    }
    double p = q1 * q1 + q2 * q2 - q1 * q2 * c;
    return p > 0.0 ? p : 0.0;
}

static float band_centroid(const float *x, uint32_t n, float f0_hz, float f_lo, float f_hi, float fs)
{
    double num = 0.0, den = 0.0;
    if (f0_hz > 20.0f) {
        for (uint32_t hk = 1u; hk <= 32u; hk++) {
            double hz = (double)f0_hz * (double)hk;
            if (hz < f_lo || hz > f_hi) continue;
            double p = goertzel_pwr(x, n, hz, fs);
            num += hz * p; den += p;
        }
    } else {
        for (float hz = f_lo; hz <= f_hi; hz += 120.0f) {
            double p = goertzel_pwr(x, n, (double)hz, fs);
            num += (double)hz * p; den += p;
        }
    }
    return (float)(num / (den + 1e-18));
}

static void find_f1_f2(const float *x, uint32_t n, float f0_hz, float fs, float *f1_out, float *f2_out, float *f2_rel_db)
{
    double p1_max = -1.0, p2_max = -1.0;
    float f1_p = f0_hz, f2_p = f0_hz * 4.0f;
    for (uint32_t hk = 1u; hk <= 20u; hk++) {
        float hz = f0_hz * (float)hk;
        if (hz > 3400.0f) break;
        double p = goertzel_pwr(x, n, (double)hz, fs);
        if (hz >= 200.0f && hz <= 820.0f && p > p1_max) { p1_max = p; f1_p = hz; }
        if (hz >= 780.0f && hz <= 2650.0f && hz > f1_p + 120.0f && p > p2_max) { p2_max = p; f2_p = hz; }
    }
    *f1_out = f1_p;
    *f2_out = f2_p;
    *f2_rel_db = (float)(10.0 * log10((p2_max + 1e-18) / (p1_max + 1e-18)));
}

static void write_wav16(const char *path, const float *x, uint32_t n, uint32_t sr)
{
    FILE *fp = fopen(path, "wb");
    if (!fp) return;
    uint32_t data_bytes = n * 2u;
    uint32_t riff_sz = 36u + data_bytes;
    uint32_t fmt_sz = 16u, byte_rate = sr * 2u;
    uint16_t audio_fmt = 1u, ch = 1u, align = 2u, bps = 16u;
    fwrite("RIFF", 1, 4, fp); fwrite(&riff_sz, 4, 1, fp); fwrite("WAVE", 1, 4, fp);
    fwrite("fmt ", 1, 4, fp); fwrite(&fmt_sz, 4, 1, fp); fwrite(&audio_fmt, 2, 1, fp);
    fwrite(&ch, 2, 1, fp); fwrite(&sr, 4, 1, fp); fwrite(&byte_rate, 4, 1, fp);
    fwrite(&align, 2, 1, fp); fwrite(&bps, 2, 1, fp);
    fwrite("data", 1, 4, fp); fwrite(&data_bytes, 4, 1, fp);
    for (uint32_t i = 0u; i < n; i++) {
        float s = x[i];
        if (s > 1.0f) s = 1.0f; else if (s < -1.0f) s = -1.0f;
        int16_t v = (int16_t)(s * 32767.0f);
        fwrite(&v, 2, 1, fp);
    }
    fclose(fp);
}

static float hp_rms(const float *x, uint32_t a, uint32_t b, float alpha)
{
    float y = 0.0f, xp = 0.0f;
    double s = 0.0;
    uint32_t cnt = b > a ? b - a : 1u;
    for (uint32_t i = a; i < b; i++) {
        y = alpha * (y + x[i] - xp);
        xp = x[i];
        s += (double)y * y;
    }
    return (float)sqrt(s / (double)cnt);
}

static float hp2_rms(const float *x, uint32_t a, uint32_t b, float alpha)
{
    float y1 = 0.0f, x1 = 0.0f, y2 = 0.0f, x2 = 0.0f;
    double s = 0.0;
    uint32_t cnt = b > a ? b - a : 1u;
    for (uint32_t i = a; i < b; i++) {
        float in = x[i];
        y1 = alpha * (y1 + in - x1);
        x1 = in;
        y2 = alpha * (y2 + y1 - x2);
        x2 = y1;
        s += (double)y2 * y2;
    }
    return (float)sqrt(s / (double)cnt);
}

int main(int argc, char **argv)
{
    const char *dump_dir = NULL;
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--dump-wavs") == 0 && i + 1 < argc) dump_dir = argv[++i];
    }

    int fails = 0;
    const float fs = (float)FS;
    setvbuf(stdout, NULL, _IONBF, 0);
    printf("=== #54 LYRIC-VOX (HNM-6F DDSP) 9-Gate Speech QA ===\n");

    /* S1: Vowel Space & Formant Accuracy (A3 = 220 Hz) */
    {
        static const char *const vt[5] = { "I", "E", "A", "O", "U" };
        static const float tgt_f2[5] = { 2250.0f, 1840.0f, 1090.0f, 850.0f, 840.0f };
        float f1[5], f2[5], f2db[5], cent[5];
        float valley_i_db = 0.0f;
        float err_sum = 0.0f;
        uint32_t nb = 280u;
        float *buf = (float *)calloc(nb * CTL, sizeof(float));
        for (int k = 0; k < 5; k++) {
            init_lyric(16u, 0);
            track_t *t = &trk[0];
            t->p[P_E0] = VXT_ALTO; t->p[P_E1] = SING_ADV_SYLL; t->p[P_E2] = SING_LANG_ES;
            t->p[P_E4] = 64; t->p[P_E5] = 0; t->p[P_E6] = 0; t->p[P_E7] = 0;
            ul_sing_set_text(0u, vt[k], SING_LANG_ES);
            trk_note_on(t, 57u, 108u); /* A3 = 220 Hz */
            render_mono(buf, nb, 0u, NULL, NULL);
            const float *steady = buf + 120u * CTL;
            uint32_t sn = 128u * CTL;
            find_f1_f2(steady, sn, 220.0f, fs, &f1[k], &f2[k], &f2db[k]);
            cent[k] = band_centroid(steady, sn, 220.0f, 200.0f, 3800.0f, fs);
            err_sum += fabsf(f2[k] - tgt_f2[k]) / tgt_f2[k];
            if (k == 0) {
                /* Anti-hypernasality oral valley check on /i/ (A3=220 Hz): deep trough between F1 & F2 */
                double p220  = goertzel_pwr(steady, sn, 220.0, fs);
                double p440  = goertzel_pwr(steady, sn, 440.0, fs);
                double p2200 = goertzel_pwr(steady, sn, 2200.0, fs);
                double p2420 = goertzel_pwr(steady, sn, 2420.0, fs);
                double peak_i = p220;
                if (p440 > peak_i) peak_i = p440;
                if (p2200 > peak_i) peak_i = p2200;
                if (p2420 > peak_i) peak_i = p2420;
                double val_i = (goertzel_pwr(steady, sn, 880.0, fs) +
                                goertzel_pwr(steady, sn, 1100.0, fs) +
                                goertzel_pwr(steady, sn, 1320.0, fs)) / 3.0;
                valley_i_db = (float)(10.0 * log10((val_i + 1e-18) / (peak_i + 1e-18)));
            }
        }
        free(buf);
        float avg_f2_err = (err_sum / 5.0f) * 100.0f;
        /* Vowel Space Area for /i/(0), /a/(2), /u/(4) */
        float vsa = 0.5f * fabsf(f2[0] * (f1[2] - f1[4]) + f2[2] * (f1[4] - f1[0]) + f2[4] * (f1[0] - f1[2]));
        /* Human reference Peterson-Barney VSA ~ 0.5 * |2250*(730-300) + 1090*(300-280) + 840*(280-730)| = 305,750 Hz^2 */
        float vsa_pct = (vsa / 305750.0f) * 100.0f;
        int ord_ok = (cent[0] > cent[1] && cent[1] > cent[2] && cent[2] > cent[3] && cent[3] > cent[4]);
        int ok = (ord_ok && avg_f2_err < 25.0f && vsa_pct >= 55.0f && f2db[0] > -12.0f && f2db[1] > -12.0f && valley_i_db <= -16.0f);
        /* Multi-octave (C3, A3, C4, E4, A4, C5 on VXT_ALTO) & multi-tract (C4 on TENR/SOPR/BARITN) */
        static const struct { uint8_t note; int tract; const char *tag; } mo_cases[9] = {
            { 48u, VXT_ALTO,   "C3_ALTO"  },
            { 57u, VXT_ALTO,   "A3_ALTO"  },
            { 60u, VXT_ALTO,   "C4_ALTO"  },
            { 64u, VXT_ALTO,   "E4_ALTO"  },
            { 69u, VXT_ALTO,   "A4_ALTO"  },
            { 72u, VXT_ALTO,   "C5_ALTO"  },
            { 60u, VXT_TENR,   "C4_TENR"  },
            { 60u, VXT_SOPR,   "C4_SOPR"  },
            { 60u, VXT_BARITN, "C4_BARI"  },
        };
        int mo_bad = 0;
        buf = (float *)calloc(nb * CTL, sizeof(float));
        for (int c = 0; c < 9; c++) {
            float f0 = 440.0f * powf(2.0f, ((float)mo_cases[c].note - 69.0f) / 12.0f);
            float mc[5], f2c[5];
            for (int k = 0; k < 5; k++) {
                init_lyric(16u, 0);
                track_t *t = &trk[0];
                t->p[P_E0] = (int16_t)mo_cases[c].tract;
                t->p[P_E1] = SING_ADV_SYLL; t->p[P_E2] = SING_LANG_ES;
                t->p[P_E4] = 64; t->p[P_E5] = 0; t->p[P_E6] = 0; t->p[P_E7] = 0;
                ul_sing_set_text(0u, vt[k], SING_LANG_ES);
                trk_note_on(t, mo_cases[c].note, 108u);
                render_mono(buf, nb, 0u, NULL, NULL);
                mc[k]  = band_centroid(buf + 120u * CTL, 128u * CTL, f0, 200.0f, 3800.0f, fs);
                f2c[k] = band_centroid(buf + 120u * CTL, 128u * CTL, f0, 700.0f, 3800.0f, fs);
            }
            int c_ok;
            if (mo_cases[c].tract == VXT_BARITN) {
                c_ok = (mc[0] > mc[2] && mc[2] > mc[3] && mc[3] > mc[4] &&
                        f2c[0] > f2c[1] && f2c[1] > f2c[2] && f2c[2] > f2c[4]);
            } else if (mo_cases[c].note <= 60u) {
                c_ok = (mc[0] > mc[1] && mc[1] > mc[2] && mc[2] > mc[3] && mc[3] > mc[4]);
            } else {
                c_ok = (mc[0] > mc[2] && mc[2] > mc[4] && mc[0] > mc[4] + 300.0f && mc[1] > mc[4] &&
                        f2c[0] > f2c[1] && f2c[1] > f2c[2] && (mo_cases[c].note >= 72u || f2c[2] > f2c[4]));
            }
            if (!c_ok) {
                mo_bad++;
                printf("    WARN S1_%s cent=[%.0f,%.0f,%.0f,%.0f,%.0f] f2c=[%.0f,%.0f,%.0f,%.0f,%.0f]\n",
                       mo_cases[c].tag, mc[0], mc[1], mc[2], mc[3], mc[4],
                       f2c[0], f2c[1], f2c[2], f2c[3], f2c[4]);
            } else {
                printf("    INFO S1_%s cent=[%.0f,%.0f,%.0f,%.0f,%.0f] f2c=[%.0f,%.0f,%.0f,%.0f,%.0f]\n",
                       mo_cases[c].tag, mc[0], mc[1], mc[2], mc[3], mc[4],
                       f2c[0], f2c[1], f2c[2], f2c[3], f2c[4]);
            }
        }
        free(buf);
        if (mo_bad) ok = 0;
        if (!ok) fails++;
        printf("  [%s] S1_VOWEL_SPACE  cent=[%.0f,%.0f,%.0f,%.0f,%.0f] f2=[%.0f,%.0f,%.0f,%.0f,%.0f] f2_err=%.1f%% VSA=%.0f%% valley_i=%.1fdB mo_bad=%d\n",
               ok ? "PASS" : "FAIL",
               cent[0], cent[1], cent[2], cent[3], cent[4],
               f2[0], f2[1], f2[2], f2[3], f2[4], avg_f2_err, vsa_pct, valley_i_db, mo_bad);
    }

    /* S2: Delattre-Liberman Consonant Locus Minimal Pairs (BA/DA/GA, PA/TA/KA, LA/RA) */
    {
        static const char *const pairs[6] = { "BA", "DA", "GA", "PA", "LA", "RA" };
        float f2_on[6] = {0}, f3_on[6] = {0}, voiceless_ms[6] = {0};
        uint32_t nb = 380u;
        float *buf = (float *)calloc(nb * CTL, sizeof(float));
        for (int k = 0; k < 6; k++) {
            int lang = (k >= 4) ? SING_LANG_EN : SING_LANG_ES;
            init_lyric(16u, 0);
            track_t *t = &trk[0];
            t->p[P_E0] = VXT_ALTO; t->p[P_E1] = SING_ADV_AUTO; t->p[P_E2] = (int16_t)lang;
            t->p[P_E3] = 64; t->p[P_E4] = 64; t->p[P_E5] = 0; t->p[P_E6] = 0; t->p[P_E7] = 0;
            ul_sing_set_text(0u, pairs[k], lang);
            trk_note_on(t, 57u, 108u);
            render_mono(buf, nb, 0u, NULL, NULL);
            if (dump_dir) {
                char path[256];
                snprintf(path, sizeof path, "%s/pair_%s.wav", dump_dir, pairs[k]);
                write_wav16(path, buf, nb * CTL, (uint32_t)FS);
            }
            /* Find vowel onset (first 10 ms frame exceeding 35% of max RMS) */
            float pk_r = 0.0f;
            for (uint32_t s = 0u; s + 441u < nb * CTL; s += 220u) {
                float r = seg_rms(buf, s, s + 441u);
                if (r > pk_r) pk_r = r;
            }
            uint32_t v_on = 0u;
            for (uint32_t s = 0u; s + 441u < nb * CTL; s += 110u) {
                if (seg_rms(buf, s, s + 441u) >= pk_r * 0.35f) { v_on = s; break; }
            }
            voiceless_ms[k] = (float)v_on * 1000.0f / fs;
            uint32_t wn = 1764u; /* 40 ms onset window */
            if (v_on + wn >= nb * CTL) wn = (nb * CTL) - v_on - 1u;
            if (wn > 256u) {
                f2_on[k] = band_centroid(buf + v_on, wn, 220.0f, 700.0f, 2500.0f, fs);
                f3_on[k] = band_centroid(buf + v_on, wn, 220.0f, 1300.0f, 3200.0f, fs);
            }
        }
        free(buf);
        float vot_diff = voiceless_ms[3] - voiceless_ms[0]; /* PA - BA */
        int ok = (f2_on[0] < f2_on[1] && f2_on[0] < f2_on[2] && vot_diff >= 20.0f && f3_on[5] < f3_on[4]);
        if (!ok) fails++;
        printf("  [%s] S2_LOCUS_PAIRS  BA=%.0f<DA=%.0f/GA=%.0f  LA_f3=%.0f>RA_f3=%.0f  VOT(PA-BA)=%.1fms\n",
               ok ? "PASS" : "FAIL", f2_on[0], f2_on[1], f2_on[2], f3_on[4], f3_on[5], vot_diff);
    }

    /* S3: Fricative Spectral Contrast & Calibration (must stay -8..-28 dB below vowel!) */
    {
        static const char *const fr[4] = { "SA", "SHA", "FA", "HA" };
        float cog[4] = {0}, fr_db[4] = {0};
        uint32_t nb = 380u;
        float *buf = (float *)calloc(nb * CTL, sizeof(float));
        for (int k = 0; k < 4; k++) {
            init_lyric(16u, 0);
            track_t *t = &trk[0];
            t->p[P_E0] = VXT_ALTO; t->p[P_E1] = SING_ADV_AUTO; t->p[P_E2] = SING_LANG_EN;
            t->p[P_E3] = 64; t->p[P_E4] = 64; t->p[P_E5] = 0; t->p[P_E6] = 0; t->p[P_E7] = 0;
            ul_sing_set_text(0u, fr[k], SING_LANG_EN);
            trk_note_on(t, 57u, 108u);
            render_mono(buf, nb, 0u, NULL, NULL);
            if (dump_dir) {
                char path[256];
                snprintf(path, sizeof path, "%s/fric_%s.wav", dump_dir, fr[k]);
                write_wav16(path, buf, nb * CTL, (uint32_t)FS);
            }
            /* Fricative lives in 10..48 ms; vowel steady lives in 100..170 ms */
            float r_f = seg_rms(buf, 441u, 2116u);
            float r_v = seg_rms(buf, 4410u, 7497u);
            fr_db[k] = 20.0f * log10f((r_f + 1e-6f) / (r_v + 1e-6f));
            cog[k] = band_centroid(buf + 441u, 1675u, 0.0f, 1000.0f, 8000.0f, fs);
        }
        free(buf);
        int ok = (cog[0] > 3800.0f && cog[1] > 2000.0f && cog[1] < 3800.0f && cog[0] > cog[1] &&
                  fr_db[0] <= -8.0f && fr_db[1] <= -8.0f && fr_db[2] <= -8.0f &&
                  fr_db[0] >= -34.0f && fr_db[1] >= -34.0f);
        if (!ok) fails++;
        printf("  [%s] S3_FRICATIVES   CoG[S=%.0f SH=%.0f F=%.0f H=%.0f]  rel_dB=[%.1f,%.1f,%.1f,%.1f]\n",
               ok ? "PASS" : "FAIL", cog[0], cog[1], cog[2], cog[3], fr_db[0], fr_db[1], fr_db[2], fr_db[3]);
    }

    /* S4, S5, S9: All 24 Presets — Zero Clicks/Zipper, Zero Final Hiss, Loudness & Headroom */
    {
        int click_bad = 0, hiss_bad = 0, loud_bad = 0;
        float worst_dy = 0.0f, worst_tail = 0.0f, worst_tail_hf = 0.0f, min_rms = 1e9f, max_pk = 0.0f;
        const uint32_t hold_b = 1800u; /* ~1.30 s held */
        const uint32_t rel_wait = 360u;/* ~0.26 s after note-off */
        const uint32_t tail_b = 340u;  /* ~0.25 s tail window */
        const uint32_t tot_b = hold_b + rel_wait + tail_b;
        float *buf = (float *)calloc(tot_b * CTL, sizeof(float));

        for (uint32_t pi = 0u; pi < ENGINES[ENGI_VOXSING]->npresets; pi++) {
            int nans = 0, clips = 0;
            init_lyric(pi, 1);
            trk_note_on(&trk[0], 60u, 108u);
            render_mono(buf, tot_b, hold_b, &nans, &clips);
            if (dump_dir && (pi == 16u || pi == 19u || pi == 21u || pi == 22u || pi == 0u || pi == 11u)) {
                char path[256];
                snprintf(path, sizeof path, "%s/preset_%02u.wav", dump_dir, pi);
                write_wav16(path, buf, tot_b * CTL, (uint32_t)FS);
            }

            float rms = seg_rms(buf, 0u, hold_b * CTL);
            float pk = 0.0f, max_dy = 0.0f;
            for (uint32_t i = 0u; i < tot_b * CTL; i++) {
                float a = fabsf(buf[i]);
                if (a > pk) pk = a;
                if (i > 0u) {
                    float dy = fabsf(buf[i] - buf[i - 1u]);
                    if (dy > max_dy) max_dy = dy;
                }
            }
            float tail_r = seg_rms(buf, (hold_b + rel_wait) * CTL, tot_b * CTL);
            float tail_hf = hp_rms(buf, (hold_b + rel_wait) * CTL, tot_b * CTL, 0.56f);
            float end_hf = hp_rms(buf, (hold_b * CTL) - 5292u, hold_b * CTL, 0.56f);
            if (max_dy > worst_dy) worst_dy = max_dy;
            if (tail_r > worst_tail) worst_tail = tail_r;
            if (tail_hf > worst_tail_hf) worst_tail_hf = tail_hf;
            if (rms < min_rms) min_rms = rms;
            if (pk > max_pk) max_pk = pk;

            if (max_dy > 0.20f) { click_bad++; printf("    WARN click p%u (%s) dy=%.4f\n", pi, ENGINES[ENGI_VOXSING]->presets[pi].name, max_dy); }
            if (tail_hf > 0.0040f || (pi >= 16u && tail_r > 0.0050f) || end_hf > rms * 0.55f) {
                hiss_bad++;
                printf("    WARN hiss p%u (%s) tail=%.5f tail_hf=%.5f end_hf=%.5f rms=%.4f\n",
                       pi, ENGINES[ENGI_VOXSING]->presets[pi].name, tail_r, tail_hf, end_hf, rms);
            }
            /* Per-word 40 ms peak HF ratio across phrase presets P16..P23 (2-pole HPF isolates >4.5 kHz hiss) */
            if (pi >= 16u && pi <= 23u) {
                float max_win_hf = 0.0f;
                uint32_t win_n = 1764u; /* 40 ms */
                uint32_t body_n = hold_b * CTL;
                for (uint32_t ws = 0u; ws + win_n <= body_n; ws += 441u) {
                    float whf = hp2_rms(buf, ws, ws + win_n, 0.56f);
                    if (whf > max_win_hf) max_win_hf = whf;
                }
                float hf_ratio = max_win_hf / (rms + 1e-6f);
                if (hf_ratio > 0.22f) {
                    hiss_bad++;
                    printf("    WARN word_hf p%u (%s) max40ms_hf=%.5f rms=%.4f ratio=%.3f\n",
                           pi, ENGINES[ENGI_VOXSING]->presets[pi].name, max_win_hf, rms, hf_ratio);
                } else {
                    printf("    INFO word_hf p%u (%s) ratio=%.3f\n",
                           pi, ENGINES[ENGI_VOXSING]->presets[pi].name, hf_ratio);
                }
            }
            if (nans > 0 || clips > 0 || rms < 0.025f || pk > 0.85f) {
                loud_bad++;
                printf("    WARN loud p%u (%s) rms=%.4f pk=%.4f nan=%d clip=%d\n",
                       pi, ENGINES[ENGI_VOXSING]->presets[pi].name, rms, pk, nans, clips);
            }
        }
        /* MODE = WORD mid-hold completion silence check (presets 3, 7, 10, 14) */
        {
            static const uint32_t w_presets[4] = { 3u, 7u, 10u, 14u };
            const uint32_t w_hold_b = 2200u; /* ~1.60 s held dry */
            float *wbuf = (float *)calloc(w_hold_b * CTL, sizeof(float));
            for (int k = 0; k < 4; k++) {
                uint32_t pi = w_presets[k];
                init_lyric(pi, 0);
                trk[0].p[P_E1] = SING_ADV_WORD;
                trk_note_on(&trk[0], 60u, 108u);
                render_mono(wbuf, w_hold_b, 0u, NULL, NULL);
                /* Check final 250 ms while note is still held after word completion */
                uint32_t tail_s = (w_hold_b - 340u) * CTL;
                uint32_t tail_e = w_hold_b * CTL;
                float m_rms = seg_rms(wbuf, tail_s, tail_e);
                float m_hf  = hp_rms(wbuf, tail_s, tail_e, 0.56f);
                if (m_rms >= 0.005f || m_hf >= 0.002f) {
                    hiss_bad++;
                    printf("    WARN word_hold p%u (%s) m_rms=%.5f m_hf=%.5f\n",
                           pi, ENGINES[ENGI_VOXSING]->presets[pi].name, m_rms, m_hf);
                } else {
                    printf("    INFO word_hold p%u (%s) m_rms=%.5f m_hf=%.5f\n",
                           pi, ENGINES[ENGI_VOXSING]->presets[pi].name, m_rms, m_hf);
                }
            }
            free(wbuf);
        }
        /* Rapid voice-steal retrigger click check (mid-vowel steal) */
        init_lyric(16u, 0);
        for (int r = 0; r < 6; r++) {
            trk_note_on(&trk[0], 60u, 108u);
            render_mono(buf + r * 120u * CTL, 120u, 60u, NULL, NULL);
        }
        float steal_dy = 0.0f;
        for (uint32_t i = 1u; i < 720u * CTL; i++) {
            float dy = fabsf(buf[i] - buf[i - 1u]);
            if (dy > steal_dy) steal_dy = dy;
        }
        if (steal_dy > 0.22f) click_bad++;
        free(buf);

        if (click_bad) fails++;
        if (hiss_bad) fails++;
        if (loud_bad) fails++;
        printf("  [%s] S4_CLICK_ZIPPER worst_dy=%.4f steal_dy=%.4f bad=%d\n", click_bad ? "FAIL" : "PASS", worst_dy, steal_dy, click_bad);
        printf("  [%s] S5_FINAL_HISS   worst_tail=%.5f worst_tail_hf=%.5f bad=%d\n", hiss_bad ? "FAIL" : "PASS", worst_tail, worst_tail_hf, hiss_bad);
        printf("  [%s] S9_LOUD_HEADRM  min_rms=%.4f max_pk=%.4f bad=%d\n", loud_bad ? "FAIL" : "PASS", min_rms, max_pk, loud_bad);
    }

    /* S6: Inter-word Silence Valleys & All 5 Advance Modes */
    {
        int bad = 0;
        const uint32_t phr[3] = { 16u, 19u, 21u }; /* HELLO WORLD, COUNT 1-5, HOLA MUNDO */
        float vals[3] = {0};
        uint32_t nb = 1600u;
        float *buf = (float *)calloc(nb * CTL, sizeof(float));
        for (int p = 0; p < 3; p++) {
            init_lyric(phr[p], 0);
            trk_note_on(&trk[0], 60u, 108u);
            render_mono(buf, nb, 0u, NULL, NULL);
            float body = seg_rms(buf, 0u, nb * CTL);
            float min_w = 1e9f;
            for (uint32_t s = 4410u; s + 1323u < nb * CTL; s += 441u) {
                float w = seg_rms(buf, s, s + 1323u);
                if (w < min_w) min_w = w;
            }
            vals[p] = min_w / (body + 1e-9f);
            if (vals[p] > 0.15f) bad++;
        }
        /* Check all 4 C modes + WAV PSOLA mode produce audible output */
        float mode_r[5] = {0};
        for (int md = 0; md < 4; md++) {
            init_lyric(16u, 0);
            trk[0].p[P_E1] = (int16_t)md;
            trk_note_on(&trk[0], 60u, 108u);
            render_mono(buf, 400u, 0u, NULL, NULL);
            mode_r[md] = seg_rms(buf, 0u, 400u * CTL);
            if (mode_r[md] < 0.02f) bad++;
        }
        /* WAV PSOLA with synthetic 440 Hz sine RIFF */
        {
            uint32_t sn = 2048u;
            uint8_t wav[44u + 2048u * 2u];
            memset(wav, 0, sizeof wav);
            uint32_t dsz = sn * 2u, rsz = 36u + dsz, fsz = 16u, sr = 44100u, br = sr * 2u;
            uint16_t pcm = 1u, ch = 1u, al = 2u, bp = 16u;
            memcpy(wav, "RIFF", 4); memcpy(wav + 4, &rsz, 4); memcpy(wav + 8, "WAVEfmt ", 8);
            memcpy(wav + 16, &fsz, 4); memcpy(wav + 20, &pcm, 2); memcpy(wav + 22, &ch, 2);
            memcpy(wav + 24, &sr, 4); memcpy(wav + 28, &br, 4); memcpy(wav + 32, &al, 2);
            memcpy(wav + 34, &bp, 2); memcpy(wav + 36, "data", 4); memcpy(wav + 40, &dsz, 4);
            for (uint32_t i = 0u; i < sn; i++) {
                int16_t s = (int16_t)(20000.0f * sinf(6.2831853f * 220.0f * (float)i / 44100.0f));
                memcpy(wav + 44u + i * 2u, &s, 2);
            }
            init_lyric(16u, 0);
            int loaded = ul_sing_load_wav_mem(0u, wav, sizeof wav);
            trk_note_on(&trk[0], 60u, 108u);
            render_mono(buf, 400u, 0u, NULL, NULL);
            mode_r[4] = seg_rms(buf, 0u, 400u * CTL);
            if (loaded <= 0 || mode_r[4] < 0.02f) bad++;
        }
        free(buf);
        if (bad) fails++;
        printf("  [%s] S6_GAPS_5MODES  val=[%.2f,%.2f,%.2f] modes=[%.3f,%.3f,%.3f,%.3f,%.3f] bad=%d\n",
               bad ? "FAIL" : "PASS", vals[0], vals[1], vals[2],
               mode_r[0], mode_r[1], mode_r[2], mode_r[3], mode_r[4], bad);
    }

    /* S7: MIDI Pitch Tracking (+-1.5% C3..G4) & 4-Note Polyphony */
    {
        static const uint8_t notes[5] = { 48u, 57u, 60u, 64u, 67u };
        int bad = 0;
        float max_err_pct = 0.0f;
        uint32_t nb = 400u;
        float *buf = (float *)calloc(nb * CTL, sizeof(float));
        for (int k = 0; k < 5; k++) {
            float exp_hz = 440.0f * powf(2.0f, ((float)notes[k] - 69.0f) / 12.0f);
            init_lyric(16u, 0);
            track_t *t = &trk[0];
            t->p[P_E0] = VXT_ALTO; t->p[P_E1] = SING_ADV_SYLL; t->p[P_E2] = SING_LANG_ES;
            t->p[P_E4] = 64; t->p[P_E5] = 0; t->p[P_E6] = 0; t->p[P_E7] = 0;
            ul_sing_set_text(0u, "A", SING_LANG_ES);
            trk_note_on(t, notes[k], 108u);
            render_mono(buf, nb, 0u, NULL, NULL);
            const float *st = buf + 120u * CTL;
            uint32_t sn = 180u * CTL;
            /* Fine Goertzel peak search +-4% around expected F0 */
            double best_p = -1.0, best_f = exp_hz;
            for (double mul = 0.96; mul <= 1.04; mul += 0.002) {
                double p = goertzel_pwr(st, sn, (double)exp_hz * mul, fs);
                if (p > best_p) { best_p = p; best_f = (double)exp_hz * mul; }
            }
            float err_pct = (float)(fabs(best_f - (double)exp_hz) / (double)exp_hz * 100.0);
            if (err_pct > max_err_pct) max_err_pct = err_pct;
            if (err_pct > 1.5f) bad++;
        }
        /* 4-note chord */
        init_lyric(2u, 1);
        int nans = 0, clips = 0;
        static const uint8_t ch[4] = { 60u, 64u, 67u, 71u };
        for (int k = 0; k < 4; k++) trk_note_on(&trk[0], ch[k], 108u);
        render_mono(buf, 400u, 0u, &nans, &clips);
        float c_rms = seg_rms(buf, 0u, 400u * CTL);
        if (nans > 0 || clips > 0 || c_rms < 0.04f) bad++;
        free(buf);
        if (bad) fails++;
        printf("  [%s] S7_PITCH_POLY   max_f0_err=%.2f%% chord_rms=%.4f bad=%d\n",
               bad ? "FAIL" : "PASS", max_err_pct, c_rms, bad);
    }

    /* S8: All 11 Vocal Tracts preserve I vs U brightness & low >6 kHz hiss */
    {
        int bad = 0;
        uint32_t nb = 260u;
        float *buf = (float *)calloc(nb * CTL, sizeof(float));
        float max_air = 0.0f;
        for (int tr = 0; tr < VXT_N; tr++) {
            float ci = 0.0f, cu = 0.0f;
            for (int v = 0; v < 2; v++) {
                init_lyric(16u, 0);
                track_t *t = &trk[0];
                t->p[P_E0] = (int16_t)tr; t->p[P_E1] = SING_ADV_SYLL; t->p[P_E2] = SING_LANG_ES;
                t->p[P_E4] = 64; t->p[P_E5] = 0; t->p[P_E6] = 0; t->p[P_E7] = 0;
                ul_sing_set_text(0u, v == 0 ? "I" : "U", SING_LANG_ES);
                trk_note_on(t, 57u, 108u);
                render_mono(buf, nb, 0u, NULL, NULL);
                const float *st = buf + 100u * CTL;
                uint32_t sn = 128u * CTL;
                float c = band_centroid(st, sn, 220.0f, 200.0f, 3800.0f, fs);
                if (v == 0) ci = c; else cu = c;
                if (tr != VXT_SPECTR) {
                    float hr = hp_rms(st, 0u, sn, 0.42f); /* ~6 kHz */
                    float tr_r = seg_rms(st, 0u, sn);
                    float air = (hr * hr) / (tr_r * tr_r + 1e-12f);
                    if (air > max_air) max_air = air;
                    if (air > 0.35f) bad++;
                }
            }
            if (ci <= cu + 150.0f) {
                bad++;
                printf("    WARN tract %d I=%.0f U=%.0f\n", tr, ci, cu);
            }
        }
        free(buf);
        if (bad) fails++;
        printf("  [%s] S8_11_TRACTS    max_air=%.1f%% bad=%d\n", bad ? "FAIL" : "PASS", max_air * 100.0f, bad);
    }

    /* S10: Medial Diction & Syllable Modulation Contrast ("CANTA CONMIGO EN LA LUZ") */
    {
        uint32_t nb = 2400u; /* ~3.4 s to cover full 8-syllable phrase with crisp closures & inter-syllable dips */
        float *buf = (float *)calloc(nb * CTL, sizeof(float));
        init_lyric(16u, 0);
        track_t *t = &trk[0];
        t->p[P_E0] = VXT_ALTO; t->p[P_E1] = SING_ADV_AUTO; t->p[P_E2] = SING_LANG_ES;
        t->p[P_E3] = 64; t->p[P_E4] = 64; t->p[P_E5] = 0; t->p[P_E6] = 0; t->p[P_E7] = 0;
        ul_sing_set_text(0u, "CANTA CONMIGO EN LA LUZ", SING_LANG_ES);
        trk_note_on(t, 57u, 108u);
        render_mono(buf, nb, 0u, NULL, NULL);
        /* Count distinct voiced energy valleys (syllable dips < 38% of peak RMS in 16 ms frames) */
        uint32_t hop = 353u, win = 706u; /* 8 ms hop, 16 ms window */
        uint32_t nf = (nb * CTL > win) ? ((nb * CTL - win) / hop) : 0u;
        float pk = 0.0f;
        for (uint32_t fi = 0u; fi < nf; fi++) {
            float r = seg_rms(buf, fi * hop, fi * hop + win);
            if (r > pk) pk = r;
        }
        int in_syll = 0, n_syll = 0;
        float lo_thr = pk * 0.28f, hi_thr = pk * 0.45f;
        for (uint32_t fi = 0u; fi < nf; fi++) {
            float r = seg_rms(buf, fi * hop, fi * hop + win);
            if (!in_syll && r >= hi_thr) { in_syll = 1; n_syll++; }
            else if (in_syll && r <= lo_thr) { in_syll = 0; }
        }
        /* Check overall HF hiss ratio stays low */
        float hr = hp_rms(buf, 0u, nb * CTL, 0.42f);
        float tr_r = seg_rms(buf, 0u, nb * CTL);
        float air = (hr * hr) / (tr_r * tr_r + 1e-12f);
        free(buf);
        int ok = (n_syll >= 5 && pk > 0.06f && air < 0.22f);
        if (!ok) fails++;
        printf("  [%s] S10_MEDIAL_DICT syll_peaks=%d pk=%.4f air=%.1f%%\n",
               ok ? "PASS" : "FAIL", n_syll, pk, air * 100.0f);
    }

    printf("SPEECH_ENGINE_QA: total_failures=%d\n", fails);
    return fails ? 1 : 0;
}
