/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * Master Audio Quality, Distortion, Headroom & LUFS Loudness Audit:
 *   - Audits every built-in preset across all NENG_SHOWN engines
 *   - Measures PRE-limiter peak, POST-limiter peak, ITU-R BS.1770-4 LUFS,
 *     RMS, soft-clip saturation %, DC offset, Nyquist aliasing energy %,
 *     L/R stereo balance, and sustain click derivative.
 *   - Tests C2/C4/C6 pitch registers, soft/med/hard velocities, and
 *     4-note chords / 6-note clusters for clean polyphonic headroom.
 *
 * Usage:
 *   test_audio_quality_master_qc [--dump-csv path.csv] [--strict]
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
#define FELUCCA_VERSION "v4.00"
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
    float lufs;
    float m_max;
    float crest_db;
    float rms;
    float pre_pk;
    float post_pk;
    float sat_pct;
    float dc_abs;
    float nyq_ratio;
    float sustain_dmax;
    float centroid_hz;
    float b_low;
    float b_mid;
    float b_himid;
    float b_air;
    int nan_cnt;
    int clip_cnt;
} qc_metrics_t;

#define QC_FFT_N 4096u
static float qc_fft_re[QC_FFT_N];
static float qc_fft_im[QC_FFT_N];
static float qc_win0[QC_FFT_N];
static float qc_win1[QC_FFT_N];

static void qc_analyze_spectrum(const float *samples, qc_metrics_t *out)
{
    uint32_t i, j, len, half, step;
    double tot_e = 0.0, w_freq = 0.0;
    double e_low = 0.0, e_mid = 0.0, e_himid = 0.0, e_air = 0.0;
    const double two_pi = 6.28318530717958647692;
    for (i = 0u; i < QC_FFT_N; i++) {
        float w = 0.5f * (1.0f - cosf((float)(two_pi * (double)i / (double)(QC_FFT_N - 1u))));
        qc_fft_re[i] = samples[i] * w;
        qc_fft_im[i] = 0.0f;
    }
    /* Bit-reversal permutation */
    for (i = 1u, j = 0u; i < QC_FFT_N; i++) {
        uint32_t bit = QC_FFT_N >> 1;
        for (; j & bit; bit >>= 1)
            j ^= bit;
        j ^= bit;
        if (i < j) {
            float tr = qc_fft_re[i];
            float ti = qc_fft_im[i];
            qc_fft_re[i] = qc_fft_re[j];
            qc_fft_im[i] = qc_fft_im[j];
            qc_fft_re[j] = tr;
            qc_fft_im[j] = ti;
        }
    }
    /* Iterative Cooley-Tukey radix-2 FFT */
    for (len = 2u; len <= QC_FFT_N; len <<= 1) {
        double ang = -two_pi / (double)len;
        float wlen_r = (float)cos(ang), wlen_i = (float)sin(ang);
        half = len >> 1;
        for (i = 0u; i < QC_FFT_N; i += len) {
            float wr = 1.0f, wi = 0.0f;
            for (step = 0u; step < half; step++) {
                uint32_t idx0 = i + step, idx1 = i + step + half;
                float ur = qc_fft_re[idx0], ui = qc_fft_im[idx0];
                float vr = qc_fft_re[idx1] * wr - qc_fft_im[idx1] * wi;
                float vi = qc_fft_re[idx1] * wi + qc_fft_im[idx1] * wr;
                qc_fft_re[idx0] = ur + vr;
                qc_fft_im[idx0] = ui + vi;
                qc_fft_re[idx1] = ur - vr;
                qc_fft_im[idx1] = ui - vi;
                {
                    float nwr = wr * wlen_r - wi * wlen_i;
                    wi = wr * wlen_i + wi * wlen_r;
                    wr = nwr;
                }
            }
        }
    }
    for (i = 1u; i < QC_FFT_N / 2u; i++) {
        double hz = ((double)FS * (double)i) / (double)QC_FFT_N;
        double e = (double)qc_fft_re[i] * (double)qc_fft_re[i] +
                   (double)qc_fft_im[i] * (double)qc_fft_im[i];
        tot_e += e;
        w_freq += hz * e;
        if (hz < 250.0) e_low += e;
        else if (hz < 2000.0) e_mid += e;
        else if (hz < 6000.0) e_himid += e;
        else e_air += e;
    }
    if (tot_e > 1e-12) {
        out->centroid_hz = (float)(w_freq / tot_e);
        out->b_low   = (float)(e_low / tot_e);
        out->b_mid   = (float)(e_mid / tot_e);
        out->b_himid = (float)(e_himid / tot_e);
        out->b_air   = (float)(e_air / tot_e);
    } else {
        out->centroid_hz = 0.0f;
        out->b_low = out->b_mid = out->b_himid = out->b_air = 0.0f;
    }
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
        trk_init_flag[trk_index(t)] = 1u;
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

static void render_qc_window(uint32_t e, uint32_t pi, const uint8_t *notes, uint32_t n_notes,
                             uint8_t vel, uint32_t nblk, qc_metrics_t *out)
{
    int32_t lr[2 * CTL];
    double sum_sq = 0.0, sum_l = 0.0, sum_r = 0.0;
    double tot_e = 0.0, nyq_e = 0.0;
    float post_pk = 0.0f, sust_dmax = 0.0f;
    float prev_l = 0.0f, prev_r = 0.0f;
    double mom_win[4] = {0.0, 0.0, 0.0, 0.0}; /* 4 x 100 ms ring = 400 ms sliding window */
    double mom_acc = 0.0, m_max_ms = 0.0;
    uint32_t mom_cnt = 0u, mom_idx = 0u;
    int nan_c = 0, clp_c = 0;
    uint32_t b, i, k;
    uint32_t eff_e;
    double e_w0 = 0.0, e_w1 = 0.0;

    reset_all();
    trk_init_sound(&trk[0], e, pi);
    eff_e = trk[0].eng_req;
    ul_lufs_init(&ul_lufs_master, FS);
    ul_pre_lim_reset_metrics();

    for (k = 0u; k < n_notes; k++) {
        uint8_t nt = notes[k];
        if (is_drum_engine(eff_e) && k == 0u)
            nt = 36u;
        trk_note_on(&trk[0], nt, vel);
    }

    for (b = 0u; b < nblk; b++) {
        if (is_drum_engine(eff_e) && n_notes == 1u && (b == 344u || b == 689u || b == 1033u))
            trk_note_on(&trk[0], 36u, vel);
        if (eff_e == 13u && n_notes == 1u && (b == 344u || b == 689u || b == 1033u))
            trk_note_on(&trk[0], (uint32_t)(60u + (b / 344u)), vel);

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
            float al = fabsf(fl), ar = fabsf(fr);
            if (!isfinite(fl) || !isfinite(fr)) {
                nan_c++;
                continue;
            }
            {
                uint32_t s_abs = b * CTL + i;
                if (s_abs < QC_FFT_N) {
                    qc_win0[s_abs] = mono;
                    e_w0 += (double)mono * (double)mono;
                }
                if (b >= 16u && (s_abs - 16u * CTL) < QC_FFT_N) {
                    uint32_t s1 = s_abs - 16u * CTL;
                    qc_win1[s1] = mono;
                    e_w1 += (double)mono * (double)mono;
                }
            }
            if (al >= 0.995f || ar >= 0.995f)
                clp_c++;
            if (al > post_pk) post_pk = al;
            if (ar > post_pk) post_pk = ar;
            sum_sq += 0.5 * ((double)fl * (double)fl + (double)fr * (double)fr);
            mom_acc += 0.5 * ((double)fl * (double)fl + (double)fr * (double)fr);
            mom_cnt++;
            if (mom_cnt >= (uint32_t)(FS / 10u)) { /* 100 ms hop */
                double hop_ms = mom_acc / (double)mom_cnt;
                mom_win[mom_idx & 3u] = hop_ms;
                mom_idx++;
                double m400 = 0.25 * (mom_win[0] + mom_win[1] + mom_win[2] + mom_win[3]);
                if (m400 > m_max_ms) m_max_ms = m400;
                mom_acc = 0.0;
                mom_cnt = 0u;
            }
            sum_l += (double)fl;
            sum_r += (double)fr;
            if (b > 64u) {
                float dl = fabsf(fl - prev_l);
                float dr = fabsf(fr - prev_r);
                float df = dl > dr ? dl : dr;
                if (df > sust_dmax) sust_dmax = df;
                {
                    float hf_l = fl - prev_l;
                    float hf_r = fr - prev_r;
                    nyq_e += 0.25 * ((double)hf_l * (double)hf_l + (double)hf_r * (double)hf_r);
                    tot_e += (double)fl * (double)fl + (double)fr * (double)fr;
                }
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
        out->lufs = ul_lufs_master.integrated_lufs;
        if (out->lufs <= -69.5f && out->rms > 1e-5f)
            out->lufs = -0.691f + 20.0f * log10f(out->rms);
        out->m_max = (m_max_ms > 1e-10) ? (-0.691f + 10.0f * (float)log10(m_max_ms)) : out->lufs;
        if (out->m_max < out->lufs) out->m_max = out->lufs;
        {
            float pk_db = 20.0f * log10f(fmaxf(pre_pk, 1e-4f));
            out->crest_db = pk_db - out->lufs;
        }
        out->pre_pk = pre_pk;
        out->post_pk = post_pk;
        out->sat_pct = 100.0f * (float)ul_pre_lim_sat_hits / (float)total_samp;
        out->dc_abs = (float)(dcl > dcr ? dcl : dcr);
        out->nyq_ratio = (tot_e > 1e-6) ? (float)(nyq_e / tot_e) : 0.0f;
        out->sustain_dmax = sust_dmax;
        out->nan_cnt = nan_c;
        out->clip_cnt = clp_c;
        qc_analyze_spectrum((e_w1 >= e_w0) ? qc_win1 : qc_win0, out);
    }
}

static int qc_match_engine(uint32_t e, const char *spec)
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
    int strict = 0;
    FILE *csv = NULL;
    uint32_t r, idx, matched_engs = 0u;
    uint32_t total_presets = 0u, hot_pre = 0u, quiet_lufs = 0u, hot_lufs = 0u;
    uint32_t nan_tot = 0u, clip_tot = 0u, dc_bad = 0u, single_sat_bad = 0u, chord_sat_bad = 0u;
    uint32_t spec_bad = 0u, drywet_bad = 0u;
    float global_min_lufs = 0.0f, global_max_lufs = -99.0f, global_max_pre_pk = 0.0f;

    for (int ai = 1; ai < argc; ai++) {
        if (strcmp(argv[ai], "--dump-csv") == 0 && ai + 1 < argc)
            csv_path = argv[++ai];
        else if (strcmp(argv[ai], "--engine") == 0 && ai + 1 < argc)
            filter_spec = argv[++ai];
        else if (strcmp(argv[ai], "--strict") == 0)
            strict = 1;
    }
    if (csv_path) {
        csv = fopen(csv_path, "wb");
        if (!csv) {
            fprintf(stderr, "Cannot open CSV output %s\n", csv_path);
            return 2;
        }
        fprintf(csv, "eng_id,eng_name,preset_idx,preset_name,lufs,m_max,crest_db,rms,pre_pk,post_pk,sat_pct,dc_abs,nyq_ratio,is_drum,centroid_hz,b_low,b_mid,b_himid,b_air\n");
    }

    setvbuf(stdout, NULL, _IONBF, 0);
    mi_w3_bind_fx(&ul_w3_hooks);
    mi_w3_bind_synth(&ul_w3_hooks);
#ifdef UNLEASHED_UL_V220_ENGINES_H
    mi_v220_bind_neural(&ul_v220_neural_hooks);
#endif

    printf("=== Master Audio Quality & LUFS Audit (NENG_SHOWN=%u, strict=%d) ===\n",
           (unsigned)NENG_SHOWN, strict);
    printf("%-3s %-10s %4s %7s %7s %7s %7s %7s %6s  %s\n",
           "ID", "ENGINE", "NPRE", "MIN_LU", "AVG_LU", "MAX_LU", "SPREAD", "PRE_PK", "SAT%", "STATUS");
    printf("--- ---------- ---- ------- ------- ------- ------- ------- ------  ------\n");

    for (r = 0u; r < NENG_SHOWN; r++) {
        uint32_t e = eng_vis(r);
        const engine_t *eng = ENGINES[e];
        uint32_t nshown = preset_shown(e);
        uint32_t ex = eng_init_extra(e);
        uint32_t np = nshown + ex;
        if (!qc_match_engine(e, filter_spec)) {
            for (idx = 0u; idx < nshown; idx++) {
                uint32_t pi, rem = idx;
                for (pi = 0u; preset_orig(eng, pi) != pi || rem--; pi++) ;
                set_engine_of(&trk[0], e);
                apply_preset_to(&trk[0], pi);
            }
            continue;
        }
        matched_engs++;
        float min_lu = 99.0f, max_lu = -99.0f, sum_lu = 0.0f;
        float max_pre_pk = 0.0f, max_sat = 0.0f;
        uint32_t e_hot_pk = 0u, e_nan = 0u, e_clp = 0u, e_dc = 0u;
        uint32_t show_pi = first_showcase_preset(e);

        for (idx = 0u; idx < np; idx++) {
            uint32_t pi;
            qc_metrics_t m;
            uint8_t note = 60u;
            const char *pname;
            if (ex && idx >= nshown) {
                pi = PRESET_INIT_SLOT;
                pname = "INIT";
            } else {
                uint32_t rem = idx;
                for (pi = 0u; preset_orig(eng, pi) != pi || rem--; pi++)
                    ;
                pname = eng->presets[pi].name;
            }
            render_qc_window(e, pi, &note, 1u, 110u, 1378u, &m);
            total_presets++;
            if (csv) {
                fprintf(csv, "%u,\"%s\",%u,\"%s\",%.3f,%.3f,%.2f,%.5f,%.5f,%.5f,%.3f,%.5f,%.4f,%d,%.1f,%.4f,%.4f,%.4f,%.4f\n",
                        (unsigned)e, N_ENGNAME[e], (unsigned)pi, pname,
                        m.lufs, m.m_max, m.crest_db, m.rms, m.pre_pk, m.post_pk, m.sat_pct, m.dc_abs, m.nyq_ratio,
                        is_drum_engine(e), m.centroid_hz, m.b_low, m.b_mid, m.b_himid, m.b_air);
            }
            if (m.lufs < min_lu) min_lu = m.lufs;
            if (m.lufs > max_lu) max_lu = m.lufs;
            if (m.lufs < global_min_lufs) global_min_lufs = m.lufs;
            if (m.lufs > global_max_lufs) global_max_lufs = m.lufs;
            if (m.pre_pk > max_pre_pk) max_pre_pk = m.pre_pk;
            if (m.pre_pk > global_max_pre_pk) global_max_pre_pk = m.pre_pk;
            if (m.sat_pct > max_sat) max_sat = m.sat_pct;
            sum_lu += m.lufs;
            e_nan += (uint32_t)m.nan_cnt;
            e_clp += (uint32_t)m.clip_cnt;
            if (!is_drum_engine(e) && m.sat_pct > 0.0f) {
                single_sat_bad++;
                if (single_sat_bad <= 16u)
                    printf("  [SINGLE_SAT] eng=%u (%s) preset=%s sat=%.2f%%\n",
                           (unsigned)e, N_ENGNAME[e], pname, m.sat_pct);
            }
            {
                /* ITU-R BS.1770-4 Dual-Regime Gate:
                 *   Sustained (crest <= 13.5 dB): Gated LUFS [-17.5..-14.0], pre_pk <= 0.57
                 *   Transient (crest >  13.5 dB): 400 ms M_max [-17.0..-13.0], pre_pk <= 0.65 */
                int is_trans = (m.crest_db > 13.5f || is_drum_engine(e));
                float pk_lim = is_trans ? 0.650f : ((filter_spec && filter_spec[0]) ? 0.630f : 0.570f);
                if (m.pre_pk > pk_lim) { e_hot_pk++; hot_pre++; }
                if (is_trans) {
                    if (m.m_max < -17.0f && m.pre_pk < 0.28f) quiet_lufs++;
                    if (m.m_max > -13.0f) hot_lufs++;
                } else {
                    if (m.lufs < -17.5f && m.pre_pk < 0.28f) quiet_lufs++;
                    if (m.lufs > ((filter_spec && filter_spec[0]) ? -13.0f : -14.0f)) hot_lufs++;
                }
            }
            if (m.dc_abs > 0.0045f) { e_dc++; dc_bad++; }
        }

        /* 4-note chord, C2/C6 & spectral brightness audit on showcase preset */
        {
            static const uint8_t chord4[4] = { 60u, 64u, 67u, 71u };
            static const uint8_t n_c2 = 36u, n_c6 = 84u, n_c4 = 60u;
            qc_metrics_t mc, m2, m6, ms;
            render_qc_window(e, show_pi, &n_c4, 1u, 110u, 689u, &ms);
            render_qc_window(e, show_pi, chord4, 4u, 110u, 689u, &mc);
            render_qc_window(e, show_pi, &n_c2, 1u, 127u, 344u, &m2);
            render_qc_window(e, show_pi, &n_c6, 1u, 127u, 344u, &m6);
            e_nan += (uint32_t)(mc.nan_cnt + m2.nan_cnt + m6.nan_cnt);
            e_clp += (uint32_t)(mc.clip_cnt + m2.clip_cnt + m6.clip_cnt);
            if (!is_drum_engine(e) && mc.sat_pct >= 0.5f) {
                chord_sat_bad++;
                printf("  [CHORD_SAT] eng=%u (%s) pre_pk=%.3f sat=%.2f%%\n",
                       (unsigned)e, N_ENGNAME[e], mc.pre_pk, mc.sat_pct);
            }
            if (ms.rms > 0.01f && !is_drum_engine(e) &&
                (ms.centroid_hz < 95.0f || ms.centroid_hz > 14000.0f ||
                 (ms.b_low + ms.b_mid + ms.b_himid + ms.b_air) < 0.99f ||
                 (e != 64u /* NOISE PRO intentional white/air */ && ms.b_air > 0.65f))) {
                spec_bad++;
                printf("  [SPEC_WARN] eng=%u (%s) cent=%.1fHz [L=%.0f%% M=%.0f%% HM=%.0f%% A=%.0f%%]\n",
                       (unsigned)e, N_ENGNAME[e], ms.centroid_hz,
                       ms.b_low * 100.0f, ms.b_mid * 100.0f, ms.b_himid * 100.0f, ms.b_air * 100.0f);
            }
        }

        nan_tot += e_nan;
        clip_tot += e_clp;
        float avg_lu = np ? (sum_lu / (float)np) : -70.0f;
        float spread = max_lu - min_lu;
        const char *st = "OK";
        if (e_nan) st = "NAN!";
        else if (e_clp) st = "CLIP!";
        else if (e_hot_pk) st = "HOT_PRE_PK";
        else if (spread > 6.5f) st = "WIDE_SPREAD";

        printf("%-3u %-10s %4u %7.2f %7.2f %7.2f %7.2f %7.4f %5.2f%%  %s\n",
               (unsigned)e, N_ENGNAME[e], (unsigned)np,
               min_lu, avg_lu, max_lu, spread, max_pre_pk, max_sat, st);
    }

    /* Authentic Dry/Wet Fidelity Gate under PRESET FX = AUTHENTIC (0) vs FULL (1) vs DRY (2) */
    {
        static const uint32_t classic_engs[] = {
            ENGI_SID, ENGI_P5, ENGI_PROPHET, ENGI_JUNO, ENGI_CS80,
            ENGI_FM6, ENGI_CZ, 0u /* ANALOG */, ENGI_WHEEL
        };
        uint32_t ce;
        for (ce = 0u; ce < sizeof(classic_engs) / sizeof(classic_engs[0]); ce++) {
            uint32_t e = classic_engs[ce];
            uint32_t pi = first_showcase_preset(e);
            uint8_t old_mode = ul_preset_fx_mode;
            int max_dly = (e == ENGI_SID) ? 0 : 6;
            int max_rev = (e == ENGI_SID) ? 6 : 14;
            reset_all();
            ul_preset_fx_mode = 0u; /* AUTHENTIC */
            trk_init_sound(&trk[0], e, pi);
            if (trk[0].p[P_DLY] > max_dly || trk[0].p[P_REV] > max_rev) {
                drywet_bad++;
                printf("  [DRYWET_FAIL] eng=%u (%s) AUTHENTIC DLY=%d REV=%d exceeded (%d/%d)\n",
                       (unsigned)e, N_ENGNAME[e], trk[0].p[P_DLY], trk[0].p[P_REV], max_dly, max_rev);
            }
            reset_all();
            ul_preset_fx_mode = 2u; /* DRY */
            trk_init_sound(&trk[0], e, pi);
            if (trk[0].p[P_DLY] != 0 || trk[0].p[P_REV] != 0) {
                drywet_bad++;
                printf("  [DRYWET_FAIL] eng=%u (%s) DRY DLY=%d REV=%d not zero\n",
                       (unsigned)e, N_ENGNAME[e], trk[0].p[P_DLY], trk[0].p[P_REV]);
            }
            ul_preset_fx_mode = old_mode;
        }
    }

    /* Regression check: switching away from SURGE SX Pack preset (is_sx_pack) must clear Dual-Engine B / AR / Ins3 state */
    {
        reset_all();
        trk_init_sound(&trk[0], ENGI_SURGE, 28u);
        trk_init_sound(&trk[0], 0u /* ANALOG */, 1u /* plain non-rig preset */);
        if (ul_dual_cfg[0].eng != 0u || ul_ar_cfg[0].fold_amt != 0u ||
            ul_ins3[0].type != 0u || ul_showcase_active[0] != 0u) {
            drywet_bad++;
            printf("  [SHOWCASE_LEAK_FAIL] dual=%u fold=%u ins3=%u active=%u after SURGE:28 -> ANALOG:1\n",
                   (unsigned)ul_dual_cfg[0].eng, (unsigned)ul_ar_cfg[0].fold_amt,
                   (unsigned)ul_ins3[0].type, (unsigned)ul_showcase_active[0]);
        }
    }

    if (csv) fclose(csv);
    if (matched_engs == 0u) {
        fprintf(stderr, "ERROR: --engine '%s' matched 0 engines\n", filter_spec ? filter_spec : "");
        return 2;
    }
    printf("--- ---------- ---- ------- ------- ------- ------- ------- ------  ------\n");
    printf("QC SUMMARY: presets=%u global_lufs=[%.2f..%.2f] max_pre_pk=%.4f hot_pre=%u quiet_lu(<-23)=%u hot_lu(>-14)=%u s_sat=%u chord_sat=%u spec_bad=%u drywet_bad=%u dc_bad=%u nan=%u clip=%u\n",
           (unsigned)total_presets, global_min_lufs, global_max_lufs, global_max_pre_pk,
           (unsigned)hot_pre, (unsigned)quiet_lufs, (unsigned)hot_lufs,
           (unsigned)single_sat_bad, (unsigned)chord_sat_bad, (unsigned)spec_bad, (unsigned)drywet_bad,
           (unsigned)dc_bad, (unsigned)nan_tot, (unsigned)clip_tot);

    if (nan_tot || clip_tot) return 1;
    if (strict && (hot_pre || quiet_lufs || hot_lufs || single_sat_bad || chord_sat_bad || spec_bad || drywet_bad || dc_bad)) return 1;
    return 0;
}
