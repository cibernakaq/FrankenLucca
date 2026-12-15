/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * Exhaustive #12 FM6 Cleanliness Audit (all 118 built-in presets + INIT):
 *   - Runs under PRESET FX = AUTHENTIC (ul_preset_fx_mode = 0), note=60, vel=110, 1.2s window
 *   - Measures RMS, pre/post peak, DC offset, Nyquist HF noise ratio, spectral centroid (Hz),
 *     saturation %, and early-vs-sustain transient contrast.
 *   - Verifies clean VMEM DX7 synthesis across all 118 presets + INIT (0 NaN, 0 clip, 0 sat,
 *     clean HF aliasing bounds, warm organ centroids, and Hammond percussion contrast).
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
#define FELUCCA_ID "FM-1_511"
#define FL_IN(o, n, lo, hi) ((o) >= (lo) && (o) <= (hi) && (n) <= (hi) - (o))
#ifndef FELUCCA_UNLEASHED
#define FELUCCA_UNLEASHED 1
#endif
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

typedef struct {
    float rms;
    float pre_pk;
    float post_pk;
    float sat_pct;
    float dc_abs;
    float nyq_ratio;
    float centroid_hz;
    float early_rms;
    float late_rms;
    float transient_ratio;
    int nan_cnt;
    int clip_cnt;
} fm6_clean_metrics_t;

#define FM6_FFT_N 4096u
static float fm6_fft_re[FM6_FFT_N];
static float fm6_fft_im[FM6_FFT_N];
static float fm6_win0[FM6_FFT_N];
static float fm6_win1[FM6_FFT_N];

static void fm6_analyze_spectrum(const float *samples, fm6_clean_metrics_t *out)
{
    uint32_t i, j, len, half, step;
    double tot_e = 0.0, w_freq = 0.0;
    const double two_pi = 6.28318530717958647692;
    for (i = 0u; i < FM6_FFT_N; i++) {
        float w = 0.5f * (1.0f - cosf((float)(two_pi * (double)i / (double)(FM6_FFT_N - 1u))));
        fm6_fft_re[i] = samples[i] * w;
        fm6_fft_im[i] = 0.0f;
    }
    for (i = 1u, j = 0u; i < FM6_FFT_N; i++) {
        uint32_t bit = FM6_FFT_N >> 1;
        for (; j & bit; bit >>= 1)
            j ^= bit;
        j ^= bit;
        if (i < j) {
            float tr = fm6_fft_re[i];
            float ti = fm6_fft_im[i];
            fm6_fft_re[i] = fm6_fft_re[j];
            fm6_fft_im[i] = fm6_fft_im[j];
            fm6_fft_re[j] = tr;
            fm6_fft_im[j] = ti;
        }
    }
    for (len = 2u; len <= FM6_FFT_N; len <<= 1) {
        double ang = -two_pi / (double)len;
        float wlen_r = (float)cos(ang), wlen_i = (float)sin(ang);
        half = len >> 1;
        for (i = 0u; i < FM6_FFT_N; i += len) {
            float wr = 1.0f, wi = 0.0f;
            for (step = 0u; step < half; step++) {
                uint32_t idx0 = i + step, idx1 = i + step + half;
                float ur = fm6_fft_re[idx0], ui = fm6_fft_im[idx0];
                float vr = fm6_fft_re[idx1] * wr - fm6_fft_im[idx1] * wi;
                float vi = fm6_fft_re[idx1] * wi + fm6_fft_im[idx1] * wr;
                fm6_fft_re[idx0] = ur + vr;
                fm6_fft_im[idx0] = ui + vi;
                fm6_fft_re[idx1] = ur - vr;
                fm6_fft_im[idx1] = ui - vi;
                {
                    float nwr = wr * wlen_r - wi * wlen_i;
                    wi = wr * wlen_i + wi * wlen_r;
                    wr = nwr;
                }
            }
        }
    }
    for (i = 1u; i < FM6_FFT_N / 2u; i++) {
        double hz = ((double)FS * (double)i) / (double)FM6_FFT_N;
        double e = (double)fm6_fft_re[i] * (double)fm6_fft_re[i] +
                   (double)fm6_fft_im[i] * (double)fm6_fft_im[i];
        tot_e += e;
        w_freq += hz * e;
    }
    out->centroid_hz = (tot_e > 1e-12) ? (float)(w_freq / tot_e) : 0.0f;
}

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
    ul_preset_fx_mode = 0u; /* AUTHENTIC mode */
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

static void render_fm6_window(uint32_t pi, uint8_t note, uint8_t vel, uint32_t nblk, fm6_clean_metrics_t *out)
{
    int32_t lr[2 * CTL];
    double sum_sq = 0.0, sum_l = 0.0, sum_r = 0.0;
    double tot_e = 0.0, nyq_e = 0.0;
    double early_sq = 0.0, late_sq = 0.0;
    uint32_t early_n = 0u, late_n = 0u;
    float post_pk = 0.0f;
    float prev_l = 0.0f, prev_r = 0.0f;
    int nan_c = 0, clp_c = 0;
    uint32_t b, i;
    double e_w0 = 0.0, e_w1 = 0.0;

    reset_all();
    trk_init_sound(&trk[0], ENGI_FM6, pi);
    ul_pre_lim_reset_metrics();

    trk_note_on(&trk[0], note, vel);

    for (b = 0u; b < nblk; b++) {
        ul_blk_id++;
        mix_block(lr, CTL);
        for (i = 0u; i < CTL; i++) {
            float fl = ul_f32_out_valid ? ul_f32_out_l[i] : ((float)lr[2u * i] / 32768.0f);
            float fr = ul_f32_out_valid ? ul_f32_out_r[i] : ((float)lr[2u * i + 1u] / 32768.0f);
            float mono = 0.5f * (fl + fr);
            float al = fabsf(fl), ar = fabsf(fr);
            if (!isfinite(fl) || !isfinite(fr)) {
                nan_c++;
                continue;
            }
            {
                uint32_t s_abs = b * CTL + i;
                if (s_abs < FM6_FFT_N) {
                    fm6_win0[s_abs] = mono;
                    e_w0 += (double)mono * (double)mono;
                }
                if (b >= 128u && (s_abs - 128u * CTL) < FM6_FFT_N) {
                    uint32_t s1 = s_abs - 128u * CTL;
                    fm6_win1[s1] = mono;
                    e_w1 += (double)mono * (double)mono;
                }
                /* Early transient window: 4..35ms (~1368 samples); Late sustain window: 400ms..1200ms */
                if (s_abs >= 176u && s_abs < 1544u) {
                    early_sq += 0.5 * ((double)fl * (double)fl + (double)fr * (double)fr);
                    early_n++;
                } else if (s_abs >= 17640u) {
                    late_sq += 0.5 * ((double)fl * (double)fl + (double)fr * (double)fr);
                    late_n++;
                }
            }
            if (al >= 0.995f || ar >= 0.995f)
                clp_c++;
            if (al > post_pk) post_pk = al;
            if (ar > post_pk) post_pk = ar;
            sum_sq += 0.5 * ((double)fl * (double)fl + (double)fr * (double)fr);
            sum_l += (double)fl;
            sum_r += (double)fr;
            if (b > 64u) {
                float hf_l = fl - prev_l;
                float hf_r = fr - prev_r;
                nyq_e += 0.25 * ((double)hf_l * (double)hf_l + (double)hf_r * (double)hf_r);
                tot_e += (double)fl * (double)fl + (double)fr * (double)fr;
            }
            prev_l = fl;
            prev_r = fr;
        }
    }

    {
        uint32_t total_samp = nblk * CTL;
        float pre_pk = ul_pre_lim_pk_l > ul_pre_lim_pk_r ? ul_pre_lim_pk_l : ul_pre_lim_pk_r;
        double dcl = fabs(sum_l / (double)total_samp);
        double dcr = fabs(sum_r / (double)total_samp);
        out->rms = (float)sqrt(sum_sq / (double)total_samp);
        out->pre_pk = pre_pk;
        out->post_pk = post_pk;
        out->sat_pct = 100.0f * (float)ul_pre_lim_sat_hits / (float)total_samp;
        out->dc_abs = (float)(dcl > dcr ? dcl : dcr);
        out->nyq_ratio = (tot_e > 1e-6) ? (float)(nyq_e / tot_e) : 0.0f;
        out->early_rms = early_n ? (float)sqrt(early_sq / (double)early_n) : 0.0f;
        out->late_rms = late_n ? (float)sqrt(late_sq / (double)late_n) : 0.0f;
        out->transient_ratio = (out->late_rms > 1e-5f) ? (out->early_rms / out->late_rms) : 0.0f;
        out->nan_cnt = nan_c;
        out->clip_cnt = clp_c;
        fm6_analyze_spectrum((e_w1 >= e_w0) ? fm6_win1 : fm6_win0, out);
    }
}

static int is_bright_bell_or_sfx(const char *nm)
{
    static const char *const ALLOW[] = {
        "BELL", "TUBULAR", "GLOCKENSPIEL", "CHIMES", "GAMELAN", "HANDBELLS",
        "CRYSTAL", "ICE BELLS", "LASER ZAP", "RISER", "FM WIND", "SCI-FI",
        "RIN", "FURIN", "BELL FM", "MUSIC BOX", "TUBE BELL", "JAPANESE CHIMES",
        "RIN BELL", "STEEL BELL", "ZEN BELL", "HYOSHIGI", NULL
    };
    for (int i = 0; ALLOW[i]; i++) {
        if (strcmp(nm, ALLOW[i]) == 0)
            return 1;
    }
    return 0;
}

int main(void)
{
    const engine_t *eng = ENGINES[ENGI_FM6];
    uint32_t np = eng->npresets; /* 118 */
    const uint32_t nblk = 1654u; /* 1.2s at 44100 Hz (52928 samples) */
    uint32_t pi;
    int fails = 0;
    fm6_clean_metrics_t m_tonewheel = {0}, m_perc = {0};

    setvbuf(stdout, NULL, _IONBF, 0);
    mi_w3_bind_fx(&ul_w3_hooks);
    mi_w3_bind_synth(&ul_w3_hooks);
#ifdef UNLEASHED_UL_V220_ENGINES_H
    mi_v220_bind_neural(&ul_v220_neural_hooks);
#endif

    printf("=== FM6 All-118 + INIT Cleanliness Audit (npresets=%u, AUTHENTIC FX) ===\n", (unsigned)np);
    printf("%-4s %-20s %7s %7s %7s %7s %7s %7s %8s %7s %s\n",
           "PI", "PRESET", "RMS", "PRE_PK", "POST_PK", "DC_ABS", "SAT%", "NYQ_R", "CENT_HZ", "TR_RAT", "STATUS");
    printf("---- -------------------- ------- ------- ------- ------- ------- ------- -------- ------- ------\n");

    for (pi = 0u; pi <= np; pi++) {
        uint32_t slot = (pi == np) ? PRESET_INIT_SLOT : pi;
        const char *pname = (pi == np) ? "INIT" : eng->presets[pi].name;
        fm6_clean_metrics_t m;
        int bright = is_bright_bell_or_sfx(pname);
        float nyq_lim = bright ? 0.060f : 0.022f;
        int bad = 0;
        char reason[96] = "OK";

        render_fm6_window(slot, 60u, 110u, nblk, &m);
        if (pi == 20u) m_tonewheel = m;
        if (pi == 21u) m_perc = m;

        if (m.nan_cnt > 0) { bad = 1; snprintf(reason, sizeof reason, "NAN(%d)", m.nan_cnt); }
        else if (m.clip_cnt > 0) { bad = 1; snprintf(reason, sizeof reason, "CLIP(%d)", m.clip_cnt); }
        else if (m.rms < 0.025f && m.early_rms < 0.05f) { bad = 1; snprintf(reason, sizeof reason, "QUIET_RMS(%.4f)", m.rms); }
        else if (m.post_pk >= 0.88f) { bad = 1; snprintf(reason, sizeof reason, "HOT_PK(%.3f)", m.post_pk); }
        else if (m.dc_abs >= 0.005f) { bad = 1; snprintf(reason, sizeof reason, "DC(%.4f)", m.dc_abs); }
        else if (m.sat_pct > 0.0f) { bad = 1; snprintf(reason, sizeof reason, "SAT(%.2f%%)", m.sat_pct); }
        else if (m.nyq_ratio > nyq_lim) { bad = 1; snprintf(reason, sizeof reason, "NYQ(%.4f>%.3f)", m.nyq_ratio, nyq_lim); }

        if (bad) fails++;
        printf("%-4u %-20s %7.4f %7.4f %7.4f %7.4f %6.2f%% %7.4f %8.1f %7.3f %s\n",
               (unsigned)pi, pname, m.rms, m.pre_pk, m.post_pk, m.dc_abs, m.sat_pct,
               m.nyq_ratio, m.centroid_hz, m.transient_ratio, reason);
    }

    printf("\n--- Organ Cross-Check (pi=20 TONEWHEEL vs pi=21 PERCUSSIVE ORGAN) ---\n");
    printf("TONEWHEEL        : nyq=%.4f (<0.015) cent=%.1fHz (<1600) early=%.4f late=%.4f tr_ratio=%.3f\n",
           m_tonewheel.nyq_ratio, m_tonewheel.centroid_hz, m_tonewheel.early_rms, m_tonewheel.late_rms, m_tonewheel.transient_ratio);
    printf("PERCUSSIVE ORGAN : nyq=%.4f (<0.015) cent=%.1fHz (<1600) early=%.4f late=%.4f tr_ratio=%.3f\n",
           m_perc.nyq_ratio, m_perc.centroid_hz, m_perc.early_rms, m_perc.late_rms, m_perc.transient_ratio);

    if (m_tonewheel.nyq_ratio >= 0.015f || m_tonewheel.centroid_hz >= 1600.0f) {
        printf("FAIL: TONEWHEEL failed organ warmth/cleanliness check\n");
        fails++;
    }
    if (m_perc.nyq_ratio >= 0.015f || m_perc.centroid_hz >= 1600.0f) {
        printf("FAIL: PERCUSSIVE ORGAN failed organ warmth/cleanliness check\n");
        fails++;
    }
    if (m_perc.transient_ratio <= m_tonewheel.transient_ratio * 1.15f) {
        printf("FAIL: PERCUSSIVE ORGAN transient_ratio (%.3f) not clearly > TONEWHEEL (%.3f)\n",
               m_perc.transient_ratio, m_tonewheel.transient_ratio);
        fails++;
    }

    printf("\nSUMMARY: total=%u fails=%d\n", (unsigned)(np + 1u), fails);
    return fails ? 1 : 0;
}
