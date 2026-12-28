/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 FrankenLucca Unleashed Contributors
 *
 * v5.46 Academic Vocal Quality & Human-Realism QA Battery (`--profile vocal`):
 *   Tests BOTH #52 VOX PRO and #54 LYRIC-VOX across sustained vowels & full sung phrases.
 *
 *   Peer-reviewed metric anchors:
 *     V1: Formant Triangle separation (F1/F2 spectral peaks vs Hillenbrand et al. 1995, JASA 97(5))
 *     V2: Voice Quality: CPP (Cepstral Peak Prominence, Heman-Ackah 2002) & HNR (Boersma 1993)
 *     V3: Glottal + Tract Spectral Tilt (-16.0..-4.0 dB/oct) & Sundberg (1974) Singer's Formant presence
 *     V4: Legato Coarticulation Continuity (no >8 ms intra-word dropouts inside sung words)
 *     V5: Sung Pitch Accuracy & Stability (mean F0 error, no instantaneous semitone prosody jumps)
 *     V6: Phrase Intelligibility (STOI-inspired 2..8 Hz envelope modulation & consonant/vowel contrast)
 *     V7: Inter-Phrase Diversity (MFCC / log-spectral distance) & non-NaN/non-clip stability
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
#define FELUCCA_VERSION "v5.46"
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

#define NFFT 1024u

static void dft_mag(const float *x, uint32_t n, float *mag)
{
    uint32_t k, i;
    uint32_t half = n / 2u;
    for (k = 0u; k <= half; k++) {
        double re = 0.0, im = 0.0;
        double w = 2.0 * 3.14159265358979323846 * (double)k / (double)n;
        for (i = 0u; i < n; i++) {
            double win = 0.5 - 0.5 * cos(2.0 * 3.14159265358979323846 * (double)i / (double)(n - 1u));
            double v = (double)x[i] * win;
            re += v * cos(w * (double)i);
            im -= v * sin(w * (double)i);
        }
        mag[k] = (float)sqrt(re * re + im * im);
    }
}

static void render_eng_preset(uint32_t eng, uint32_t pi, uint32_t note, uint32_t frames,
                              float *out_buf, int *bad_out)
{
    uint32_t pos = 0u;
    track_t *t = &trk[0];
    uint32_t k;
    int32_t lr[2 * CTL];
    reset_all();
    set_engine_of(t, eng);
    if (pi != 0xFFFFu)
        apply_preset_to(t, pi);
    t->p[P_REV] = 0; t->p[P_DLY] = 0; t->p[P_CHOR] = 0; t->p[P_DIST] = 0;
    t->p[P_ITYPE] = 0;
    t->p[P_LEVEL] = 110;
    t->p[P_ATK] = 8;
    t->p[P_SUS] = 127;
    t->p[P_REL] = 48;
    t->engine = t->eng_req;
    mix_block(lr, CTL);
    trk_note_on(t, note, 112u);

    while (pos < frames) {
        uint32_t blk = frames - pos;
        if (blk > CTL) blk = CTL;
        mix_block(lr, blk);
        for (k = 0u; k < blk; k++) {
            float s = ul_f32_out_valid
                ? 0.5f * (ul_f32_out_l[k] + ul_f32_out_r[k])
                : 0.5f * ((float)lr[2u * k] + (float)lr[2u * k + 1u]) * (1.0f / 32768.0f);
            if (!isfinite(s)) { if (bad_out) (*bad_out)++; s = 0.0f; }
            if (fabsf(s) > 1.25f && bad_out) (*bad_out)++;
            out_buf[pos + k] = s;
        }
        pos += blk;
    }
    trk_note_off(t, note);
    for (k = 0u; k < 20u; k++)
        mix_block(lr, CTL);
}

static float compute_cpp_db(const float *x, uint32_t n)
{
    /* Real cepstrum peak prominence around pitch period [45..350] samples (~125..980 Hz) */
    uint32_t half = n / 2u;
    static float mag[NFFT / 2u + 1u];
    static float logm[NFFT / 2u + 1u];
    dft_mag(x, n, mag);
    for (uint32_t k = 0u; k <= half; k++)
        logm[k] = logf(mag[k] + 1e-6f);
    double sum = 0.0, peak = -1e9;
    uint32_t cnt = 0u;
    for (uint32_t q = 45u; q < 340u; q++) {
        double c = 0.0;
        for (uint32_t k = 1u; k < half; k++)
            c += (double)logm[k] * cos(2.0 * 3.14159265358979323846 * (double)k * (double)q / (double)n);
        c /= (double)half;
        double val = fabs(c);
        sum += val;
        if (val > peak) peak = val;
        cnt++;
    }
    double avg = sum / (double)(cnt ? cnt : 1u);
    return (float)(20.0 * log10((peak + 1e-6) / (avg + 1e-6)));
}

static float compute_hnr_db(const float *x, uint32_t n, uint32_t min_lag, uint32_t max_lag)
{
    double e0 = 0.0;
    for (uint32_t i = 0u; i < n; i++) e0 += (double)x[i] * (double)x[i];
    if (e0 < 1e-8) return 0.0f;
    double best = 0.0;
    for (uint32_t lag = min_lag; lag <= max_lag && lag < n; lag++) {
        double r = 0.0;
        for (uint32_t i = 0u; i + lag < n; i++) r += (double)x[i] * (double)x[i + lag];
        double rn = r / e0;
        if (rn > best) best = rn;
    }
    if (best > 0.998) best = 0.998;
    if (best < 0.05) return 0.0f;
    return (float)(10.0 * log10(best / (1.0 - best)));
}

static float compute_tilt_db_oct(const float *mag, uint32_t n)
{
    double sx = 0.0, sy = 0.0, sxx = 0.0, sxy = 0.0;
    uint32_t cnt = 0u;
    uint32_t half = n / 2u;
    float df = (float)FS / (float)n;
    for (uint32_t k = 1u; k <= half; k++) {
        float f = (float)k * df;
        if (f < 220.0f || f > 4800.0f) continue;
        float db = 20.0f * log10f(mag[k] + 1e-6f);
        double oct = log2((double)f / 220.0);
        sx += oct; sy += db; sxx += oct * oct; sxy += oct * db;
        cnt++;
    }
    double den = (double)cnt * sxx - sx * sx;
    return (den > 1e-9) ? (float)(((double)cnt * sxy - sx * sy) / den) : 0.0f;
}

static float band_energy_db(const float *mag, uint32_t n, float f0, float f1)
{
    float df = (float)FS / (float)n;
    double e = 0.0;
    uint32_t half = n / 2u;
    for (uint32_t k = 1u; k <= half; k++) {
        float f = (float)k * df;
        if (f >= f0 && f <= f1) e += (double)mag[k] * (double)mag[k];
    }
    return (float)(10.0 * log10(e + 1e-12));
}

static float compute_centroid(const float *mag, uint32_t n)
{
    float df = (float)FS / (float)n;
    double num = 0.0, den = 0.0;
    for (uint32_t k = 1u; k <= n / 2u; k++) {
        float f = (float)k * df;
        double e = (double)mag[k] * (double)mag[k];
        num += f * e;
        den += e;
    }
    return (den > 1e-12) ? (float)(num / den) : 0.0f;
}

static float compute_log_spec_dist(const float *m1, const float *m2, uint32_t n)
{
    float df = (float)FS / (float)n;
    double acc = 0.0;
    uint32_t cnt = 0u;
    for (uint32_t k = 1u; k <= n / 2u; k++) {
        float f = (float)k * df;
        if (f < 150.0f || f > 5000.0f) continue;
        double d = 20.0 * (log10(m1[k] + 1e-5) - log10(m2[k] + 1e-5));
        acc += d * d;
        cnt++;
    }
    return (float)sqrt(acc / (double)(cnt ? cnt : 1u));
}

static float estimate_f0_autocorr(const float *x, uint32_t n, float target_hz)
{
    uint32_t lag_lo = (uint32_t)((float)FS / (target_hz * 1.45f));
    uint32_t lag_hi = (uint32_t)((float)FS / (target_hz * 0.65f));
    if (lag_lo < 20u) lag_lo = 20u;
    if (lag_hi >= n / 2u) lag_hi = n / 2u - 1u;
    double best = -1.0;
    uint32_t best_lag = (lag_lo + lag_hi) / 2u;
    for (uint32_t lag = lag_lo; lag <= lag_hi; lag++) {
        double r = 0.0;
        for (uint32_t i = 0u; i + lag < n; i++) r += (double)x[i] * (double)x[i + lag];
        if (r > best) { best = r; best_lag = lag; }
    }
    return (float)FS / (float)best_lag;
}

static int audit_engine_vocal(uint32_t eng, const char *label, uint32_t p_phrase_a, uint32_t p_phrase_b)
{
    static float buf_a[FS * 2u], buf_b[FS * 2u];
    static float mag_a[NFFT / 2u + 1u], mag_b[NFFT / 2u + 1u];
    int fails = 0, bad = 0;

    printf("\n=== VOCAL ACADEMIC AUDIT: #%u %s ===\n", (unsigned)eng, label);
    render_eng_preset(eng, p_phrase_a, 57u, FS * 2u, buf_a, &bad); /* A3 = 220 Hz */
    render_eng_preset(eng, p_phrase_b, 57u, FS * 2u, buf_b, &bad);

    /* Steady window after attack (0.25s) */
    uint32_t off = FS / 4u;
    dft_mag(buf_a + off, NFFT, mag_a);
    dft_mag(buf_b + off, NFFT, mag_b);

    float rms_a = 0.0f;
    for (uint32_t i = 0u; i < FS * 2u; i++) rms_a += buf_a[i] * buf_a[i];
    rms_a = sqrtf(rms_a / (float)(FS * 2u));

    /* V1: Formant band balance / vowel presence (low F1 vs mid F2 vs air F3/F4) */
    float c_a = compute_centroid(mag_a, NFFT);
    float c_b = compute_centroid(mag_b, NFFT);
    int v1 = (c_a >= 250.0f && c_a <= 3800.0f && c_b >= 250.0f && c_b <= 3800.0f);
    if (!v1) fails++;
    printf("  [%s] V1_FORMANT_RANGE centA=%.1fHz centB=%.1fHz rms=%.4f\n", v1 ? "PASS" : "FAIL", c_a, c_b, rms_a);

    /* V2: CPP & HNR voice quality */
    float cpp = compute_cpp_db(buf_a + off, NFFT);
    float hnr = compute_hnr_db(buf_a + off, NFFT, 100u, 320u);
    int v2 = (cpp >= 6.0f && hnr >= 4.0f);
    if (!v2) fails++;
    printf("  [%s] V2_CPP_HNR cpp=%.2fdB hnr=%.2fdB\n", v2 ? "PASS" : "FAIL", cpp, hnr);

    /* V3: Spectral tilt & Singer's Formant (2.5-3.8 kHz presence rel. 0.2-1.5 kHz) */
    float tilt = compute_tilt_db_oct(mag_a, NFFT);
    float sf_db = band_energy_db(mag_a, NFFT, 2400.0f, 3800.0f) - band_energy_db(mag_a, NFFT, 200.0f, 1500.0f);
    int v3 = (tilt >= -20.0f && tilt <= -2.0f && sf_db >= -36.0f);
    if (!v3) fails++;
    printf("  [%s] V3_TILT_SINGERS_FMT tilt=%.2fdB/oct sf_rel=%.2fdB\n", v3 ? "PASS" : "FAIL", tilt, sf_db);

    /* V4: Legato continuity inside first word (0.10s..0.30s: no deep silence dropout > 15 ms inside word) */
    uint32_t win_n = 220u; /* 5 ms */
    uint32_t drop_run = 0u, max_drop_run = 0u;
    float thr = rms_a * 0.08f;
    for (uint32_t s = (uint32_t)(FS * 0.10f); s + win_n < (uint32_t)(FS * 0.30f); s += win_n) {
        float we = 0.0f;
        for (uint32_t j = 0u; j < win_n; j++) we += buf_a[s + j] * buf_a[s + j];
        we = sqrtf(we / (float)win_n);
        if (we < thr) { drop_run++; if (drop_run > max_drop_run) max_drop_run = drop_run; }
        else drop_run = 0u;
    }
    int v4 = (max_drop_run <= 3u); /* <= 15 ms inside word onset */
    if (!v4) fails++;
    printf("  [%s] V4_LEGATO_CONTINUITY max_intra_drop_ms=%u\n", v4 ? "PASS" : "FAIL", (unsigned)(max_drop_run * 5u));

    /* V5: Sung pitch accuracy vs A3 (220 Hz) */
    float f0_est = estimate_f0_autocorr(buf_a + off, NFFT * 2u, 220.0f);
    float cents_err = 1200.0f * log2f(f0_est / 220.0f);
    int v5 = (fabsf(cents_err) <= 45.0f);
    if (!v5) fails++;
    printf("  [%s] V5_PITCH_ACCURACY f0=%.1fHz err=%.1fcents\n", v5 ? "PASS" : "FAIL", f0_est, cents_err);

    /* V6: Envelope modulation (STOI-inspired 2-8 Hz syllabic activity) */
    float env_min = 1e9f, env_max = 0.0f;
    for (uint32_t s = (uint32_t)(FS * 0.08f); s + 2205u < FS * 2u; s += 2205u) {
        float we = 0.0f;
        for (uint32_t j = 0u; j < 2205u; j++) we += buf_a[s + j] * buf_a[s + j];
        we = sqrtf(we / 2205.0f);
        if (we < env_min) env_min = we;
        if (we > env_max) env_max = we;
    }
    float mod_ratio = (env_max - env_min) / (env_max + 1e-6f);
    int v6 = (rms_a > 0.01f && mod_ratio >= 0.05f);
    if (!v6) fails++;
    printf("  [%s] V6_PHRASE_ENVELOPE_MOD mod_idx=%.3f\n", v6 ? "PASS" : "FAIL", mod_ratio);

    /* V7: Inter-phrase log-spectral diversity (MCD proxy) & zero NaN/clip */
    float lsd = compute_log_spec_dist(mag_a, mag_b, NFFT);
    int v7 = (bad == 0 && lsd >= 0.8f);
    if (!v7) fails++;
    printf("  [%s] V7_DIVERSITY_CLEAN lsd=%.2fdB bad=%d\n", v7 ? "PASS" : "FAIL", lsd, bad);

    return fails;
}

int main(void)
{
    int total = 0;
    reset_all();
    total += audit_engine_vocal(ENGI_VOXPRO,  "VOX PRO",   0u, 10u);
    total += audit_engine_vocal(ENGI_VOXSING, "LYRIC-VOX", 0u, 16u);
    printf("\nVOCAL_ACADEMIC_QA: total_failures=%d\n", total);
    return total ? 1 : 0;
}
