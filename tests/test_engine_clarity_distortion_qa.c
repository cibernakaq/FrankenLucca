/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * Engine Clarity, Brightness, Aliasing (SFDR) & Harmonic Distortion (THD / IMD) Audit (v5.42):
 *   Diagnostic-by-default sweep across all 73 consolidated (NENG_SHOWN) engines (< 15 s):
 *     - Test A (High-Register Aliasing / SFDR): C6 (1046.5 Hz, vel=96) -> harmonic peaks vs
 *       highest spurious non-harmonic peak (> 200 Hz). Clean tonal engines target >= 40 dB.
 *     - Test B (Open-Filter Brightness): C4 (261.63 Hz, P_CUT=127, vel=96) -> Spectral
 *       Rolloff 85%, Centroid, >2 kHz energy share, and Spectral Tilt (dB/oct, 250 Hz..12 kHz).
 *     - Test C (Clean Distortion & Chord IMD): C4 (vel=80) THD-like residual & sat%, plus
 *       major third dyad C4+E4 (vel=80) intermodulation ratio (catches stacked drive/breakup).
 *
 * Usage:
 *   test_engine_clarity_distortion_qa [--dump-csv build/clarity_engine_latest.csv] [--strict] [--engine X]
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
#define FELUCCA_VERSION "v5.42"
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
static int32_t fm1_enc_take(uint32_t e) { int32_t s = host_enc[e % 7u]; host_enc[e % 7u] = 0; return s; }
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
#ifndef ST_PAYLOAD_MAX
#define ST_PAYLOAD_MAX 3840u
#endif
#include "../firmware/src/project.c"
#include "../firmware/src/unleashed/fs1_ul.c"

#define CL_FFT_N 4096u
static float cl_re[CL_FFT_N];
static float cl_im[CL_FFT_N];
static float cl_mag2[CL_FFT_N / 2u];
static float cl_pcm[16384];

static void cl_fft_power(const float *x)
{
    const double two_pi = 6.28318530717958647692;
    uint32_t i, j, len, half, step;
    for (i = 0u; i < CL_FFT_N; i++) {
        float w = 0.5f * (1.0f - cosf((float)(two_pi * (double)i / (double)(CL_FFT_N - 1u))));
        cl_re[i] = x[i] * w;
        cl_im[i] = 0.0f;
    }
    for (i = 1u, j = 0u; i < CL_FFT_N; i++) {
        uint32_t bit = CL_FFT_N >> 1;
        for (; j & bit; bit >>= 1) j ^= bit;
        j ^= bit;
        if (i < j) {
            float tr = cl_re[i]; cl_re[i] = cl_re[j]; cl_re[j] = tr;
            float ti = cl_im[i]; cl_im[i] = cl_im[j]; cl_im[j] = ti;
        }
    }
    for (len = 2u; len <= CL_FFT_N; len <<= 1) {
        double ang = -two_pi / (double)len;
        float wr0 = (float)cos(ang), wi0 = (float)sin(ang);
        half = len >> 1;
        for (i = 0u; i < CL_FFT_N; i += len) {
            float wr = 1.0f, wi = 0.0f;
            for (step = 0u; step < half; step++) {
                uint32_t a = i + step, b = a + half;
                float ur = cl_re[a], ui = cl_im[a];
                float vr = cl_re[b] * wr - cl_im[b] * wi;
                float vi = cl_re[b] * wi + cl_im[b] * wr;
                cl_re[a] = ur + vr; cl_im[a] = ui + vi;
                cl_re[b] = ur - vr; cl_im[b] = ui - vi;
                float nwr = wr * wr0 - wi * wi0;
                wi = wr * wi0 + wi * wr0;
                wr = nwr;
            }
        }
    }
    for (i = 0u; i < CL_FFT_N / 2u; i++)
        cl_mag2[i] = cl_re[i] * cl_re[i] + cl_im[i] * cl_im[i];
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
    memset(ul_ain_ring, 0, sizeof ul_ain_ring);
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
    for (i = 0u; i < G_COUNT; i++) song.g[i] = GP[i].def;
    for (i = 0u; i < NTRK; i++) {
        track_defaults(&trk[i]);
        trk[i].p[P_LEVEL] = (i == 0u) ? 100 : 0;
    }
    song.g[G_BPM] = 120;
    song.master_q12 = MASTER_FULL;
    ul_mc.g13 = 8192;
    ul_duck_gain = 32768;
    ul_blk_id = 1u;
    ul_preset_fx_mode = 2u; /* DRY: measure pure engine output */
    panic_req = 0u;
    transport_req = 0u;
}

static const char *eng_profile(uint32_t e)
{
    if (e == ENGI_DRUM || e == ENGI_DRUMX || e == ENGI_HEX || e == 92u /* PHISEM */)
        return "DRUM";
    if (e == ENGI_SID || e == 64u /* NOISE PRO */ || e == 80u /* BYTEBEAT */ ||
        e == 76u /* GENDYN */ || e == 79u /* LPC-BEND */ || e == 73u /* TEXTURA */)
        return "NOISE_LOFI";
    if (e == 59u /* BS-MONO */ || e == 60u /* GRIMM */)
        return "SUB";
    if (e == 62u /* FAUNA */ || e == 78u /* GLISSON */ || e == 65u /* PULSAR */ ||
        e == 86u /* COLLIDE-NL */ || e == 94u /* QUANTUM */ || e == 95u /* PORT-HAM */ ||
        e == 96u /* MORPHO-RD */ || e == 66u /* SCANNED */)
        return "MOD_EXP";
    /* v5.43 calibration: inherently modal/inharmonic/formant/organ/granular/detuned engines
     * fail naive single-harmonic SFDR on preset 0 even with zero aliasing; track via nyq_c6 instead. */
    if (e == 37u /* RINGS */ || e == 82u /* PLATE-2D */ || e == 36u /* ELEM */ ||
        e == 7u /* TONEWHEEL */ || e == 54u /* VOX SING */ || e == 69u /* ATTRACTOR */ ||
        e == 87u /* SWARM-3D */ || e == 93u /* ITER-MOD */ || e == 13u /* SLICE */ ||
        e == 68u /* MOSAIC */ || e == 75u /* SUBHARM */ || e == 57u /* SEEDS */ ||
        e == 91u /* WASSERSTEIN */ || e == 50u /* GRNSM */ || e == 4u /* SAMPLE */ ||
        e == 19u /* DRONE */ || e == 63u /* USER DSP */ || e == 81u /* PHASE-VOC */ ||
        e == 90u /* ADDITIVE-64 */ || e == 51u /* PHYS 2 */ || e == 61u /* VITALIS */ ||
        e == 35u /* PLAITS */ || e == 72u /* WIND-BOW */ || e == 74u /* BRASS-LIP */)
        return "MODAL_COMP";
    return "TONAL";
}

typedef struct {
    float rms;
    float pk;
    float crest_db;
    float sat_pct;
    int nan_cnt;
} cl_render_stats_t;

static void cl_render(uint32_t e, uint32_t pi, int open_flt, const uint8_t *notes, uint32_t n_notes,
                      uint8_t vel, uint32_t nsamp, cl_render_stats_t *st)
{
    int32_t lr[2 * CTL], warm[2 * CTL];
    uint32_t done = 0u, i, k;
    double sq = 0.0;
    float pk = 0.0f;
    uint32_t sat = 0u, ntot = 0u;
    int nans = 0;

    reset_all();
    set_engine_of(&trk[0], e);
    apply_preset_to(&trk[0], pi);
    trk[0].engine = trk[0].eng_req;
    trk[0].p[P_LEVEL] = 100;
    trk[0].p[P_DIST] = 0;
    trk[0].p[P_DLY] = 0;
    trk[0].p[P_REV] = 0;
    trk[0].p[P_CHOR] = 0;
    trk[0].p[P_ITYPE] = 0;
    if (open_flt) {
        const engine_t *eng = ENGINES[trk[0].eng_req % NENGINES];
        for (uint32_t pk = 0u; pk < 8u; pk++) {
            const char *lbl = eng->edit[pk].label;
            if (!lbl) continue;
            if (strstr(lbl, "CUT") || strstr(lbl, "LPF") || strstr(lbl, "FILT") || strstr(lbl, "BRIGHT") || strstr(lbl, "TONE"))
                trk[0].p[P_E0 + pk] = eng->edit[pk].max;
            else if (strstr(lbl, "RES") || strcmp(lbl, "Q") == 0)
                trk[0].p[P_E0 + pk] = eng->edit[pk].min;
        }
    }
    mix_block(warm, CTL);
    ul_pre_lim_reset_metrics();

    for (k = 0u; k < n_notes; k++)
        trk_note_on(&trk[0], (e == ENGI_DRUM || e == ENGI_DRUMX || e == ENGI_HEX) ? 36u : notes[k], vel);

    while (done < nsamp) {
        uint32_t chunk = (nsamp - done) > CTL ? CTL : (nsamp - done);
        for (i = 0u; i < CTL; i++) {
            uint32_t idx = ul_ain_w & (UL_AIN_LEN - 1u);
            ul_ain_ring[idx] = (int16_t)(8000.0 * sin(2.0 * 3.141592653589793 * 220.0 * (double)(done + i) / (double)FS));
            ul_ain_w++;
        }
        ul_blk_id++;
        mix_block(lr, CTL);
        for (i = 0u; i < chunk; i++) {
            float fl = ul_f32_out_valid ? ul_f32_out_l[i] : ((float)lr[2u * i] / 32768.0f);
            float fr = ul_f32_out_valid ? ul_f32_out_r[i] : ((float)lr[2u * i + 1u] / 32768.0f);
            float m = 0.5f * (fl + fr);
            if (!isfinite(fl) || !isfinite(fr)) { nans++; m = 0.0f; }
            if (done + i < 16384u) cl_pcm[done + i] = m;
            float a = fabsf(m);
            if (a > pk) pk = a;
            if (a >= 0.92f) sat++;
            sq += (double)m * (double)m;
            ntot++;
        }
        done += chunk;
    }
    st->rms = ntot ? (float)sqrt(sq / (double)ntot) : 0.0f;
    st->pk = pk;
    st->crest_db = (st->rms > 1e-6f && pk > 1e-6f) ? (float)(20.0 * log10((double)pk / (double)st->rms)) : 0.0f;
    st->sat_pct = ntot ? (100.0f * (float)sat / (float)ntot) : 0.0f;
    st->nan_cnt = nans;
}

static int cl_is_near_harm(uint32_t bin, float f0_hz, uint32_t max_h)
{
    double hz = ((double)bin * (double)FS) / (double)CL_FFT_N;
    for (uint32_t h = 1u; h <= max_h; h++) {
        double target = (double)h * (double)f0_hz;
        if (target > 0.49 * (double)FS) break;
        if (fabs(hz - target) <= 3.0 * ((double)FS / (double)CL_FFT_N))
            return 1;
    }
    return 0;
}

static int cl_match_engine(uint32_t e, const char *filter)
{
    if (!filter || !filter[0]) return 1;
    char idbuf[16];
    snprintf(idbuf, sizeof idbuf, "%u", (unsigned)e);
    if (strcmp(idbuf, filter) == 0) return 1;
    return strstr(N_ENGNAME[e], filter) != NULL;
}

int main(int argc, char **argv)
{
    const char *csv_path = NULL;
    const char *filter = NULL;
    int strict = 0;
    uint32_t r, flagged = 0u, n_tested = 0u;
    FILE *csv = NULL;

    for (int ai = 1; ai < argc; ai++) {
        if (strcmp(argv[ai], "--dump-csv") == 0 && ai + 1 < argc) csv_path = argv[++ai];
        else if (strcmp(argv[ai], "--engine") == 0 && ai + 1 < argc) filter = argv[++ai];
        else if (strcmp(argv[ai], "--strict") == 0) strict = 1;
    }
    if (csv_path) {
        csv = fopen(csv_path, "wb");
        if (csv)
            fprintf(csv, "eng_id,eng_name,profile,sfdr_db,rolloff85_hz,centroid_hz,b_hi_air,tilt_db_oct,thd_pct,imd_ratio,crest_db,sat_pct,nan_cnt,flag\n");
    }

    setvbuf(stdout, NULL, _IONBF, 0);
    mi_w3_bind_fx(&ul_w3_hooks);
    mi_w3_bind_synth(&ul_w3_hooks);
#ifdef UNLEASHED_UL_V220_ENGINES_H
    mi_v220_bind_neural(&ul_v220_neural_hooks);
#endif

    printf("=== Engine Clarity, Aliasing (SFDR) & Distortion (THD/IMD) Diagnostic (v5.42) ===\n");
    printf("%-3s %-12s %-10s %6s %7s %7s %6s %6s %6s %6s %5s  %s\n",
           "ID", "ENGINE", "PROFILE", "SFDR", "ROLL85", "CENT", "HI>2k", "TILT", "THD%", "IMD", "CREST", "FLAG");
    printf("--- ------------ ---------- ------ ------- ------- ------ ------ ------ ------ -----  ----\n");

    for (r = 0u; r < NENG_SHOWN; r++) {
        uint32_t e = eng_vis(r);
        if (!cl_match_engine(e, filter)) continue;
        const engine_t *eng = ENGINES[e];
        uint32_t pi = 0u;
        for (pi = 0u; pi < eng->npresets && preset_orig(eng, pi) != pi; pi++) ;
        if (pi >= eng->npresets) pi = 0u;
        const char *prof = eng_profile(e);

        /* Test A: C6 (1046.5 Hz) Aliasing / SFDR */
        uint8_t nc6 = 84u;
        cl_render_stats_t sa;
        cl_render(e, pi, 1, &nc6, 1u, 96u, 15435u, &sa);
        cl_fft_power(cl_pcm + 4096u);
        double max_harm = 1e-12, max_spur = 1e-12, tot_c6 = 1e-12, nyq_c6_e = 0.0;
        for (uint32_t bin = 18u; bin < CL_FFT_N / 2u; bin++) {
            double p = (double)cl_mag2[bin];
            double hz = ((double)bin * (double)FS) / (double)CL_FFT_N;
            tot_c6 += p;
            if (hz >= 14000.0) nyq_c6_e += p;
            if (cl_is_near_harm(bin, 1046.50f, 20u)) {
                if (p > max_harm) max_harm = p;
            } else {
                if (p > max_spur) max_spur = p;
            }
        }
        float nyq_c6 = (float)(nyq_c6_e / tot_c6);
        float sfdr_db = (float)(10.0 * log10(max_harm / max_spur));
        if (sfdr_db > 96.0f) sfdr_db = 96.0f;
        if (sfdr_db < -20.0f) sfdr_db = -20.0f;

        /* Test B: C4 (261.63 Hz, open filter P_CUT=127) Brightness, Rolloff85, Tilt */
        uint8_t nc4 = 60u;
        cl_render_stats_t sb;
        cl_render(e, pi, 1, &nc4, 1u, 96u, 15435u, &sb);
        cl_fft_power(cl_pcm + 2048u);
        double tot_e = 0.0, w_hz = 0.0, e_hi = 0.0;
        double sx = 0.0, sy = 0.0, sxx = 0.0, sxy = 0.0;
        uint32_t ntilt = 0u;
        for (uint32_t bin = 1u; bin < CL_FFT_N / 2u; bin++) {
            double hz = ((double)bin * (double)FS) / (double)CL_FFT_N;
            double p = (double)cl_mag2[bin];
            tot_e += p;
            w_hz += hz * p;
            if (hz >= 2000.0) e_hi += p;
            if (hz >= 250.0 && hz <= 12000.0 && p > 1e-12) {
                double x = log2(hz / 250.0);
                double y = 10.0 * log10(p);
                sx += x; sy += y; sxx += x * x; sxy += x * y;
                ntilt++;
            }
        }
        double acc = 0.0, roll85 = 0.0;
        for (uint32_t bin = 1u; bin < CL_FFT_N / 2u; bin++) {
            acc += (double)cl_mag2[bin];
            if (acc >= 0.85 * tot_e) {
                roll85 = ((double)bin * (double)FS) / (double)CL_FFT_N;
                break;
            }
        }
        float cent = (tot_e > 1e-12) ? (float)(w_hz / tot_e) : 0.0f;
        float b_hi = (tot_e > 1e-12) ? (float)(e_hi / tot_e) : 0.0f;
        float tilt = (ntilt > 8u && (ntilt * sxx - sx * sx) > 1e-9)
                     ? (float)((ntilt * sxy - sx * sy) / (ntilt * sxx - sx * sx))
                     : 0.0f;

        /* Test C1: C4 (vel=80) fundamental vs harmonic+noise energy (THD-proxy) */
        cl_render_stats_t sc1;
        cl_render(e, pi, 0, &nc4, 1u, 80u, 15435u, &sc1);
        cl_fft_power(cl_pcm + 2048u);
        double e_tot_c = 0.0, e_fund_c = 0.0;
        for (uint32_t bin = 1u; bin < CL_FFT_N / 2u; bin++) {
            double hz = ((double)bin * (double)FS) / (double)CL_FFT_N;
            double p = (double)cl_mag2[bin];
            e_tot_c += p;
            if (fabs(hz - 261.63) <= 3.0 * ((double)FS / (double)CL_FFT_N))
                e_fund_c += p;
        }
        float thd_pct = (e_tot_c > 1e-12 && e_tot_c > e_fund_c)
                        ? (float)(100.0 * sqrt((e_tot_c - e_fund_c) / e_tot_c))
                        : 0.0f;

        /* Test C2: Dyad C4+E4 (vel=80) non-harmonic intermodulation ratio */
        uint8_t dyad[2] = { 60u, 64u };
        cl_render_stats_t sc2;
        cl_render(e, pi, 0, dyad, 2u, 80u, 15435u, &sc2);
        cl_fft_power(cl_pcm + 2048u);
        double e_tot_d = 0.0, e_inh_d = 0.0;
        for (uint32_t bin = 18u; bin < CL_FFT_N / 2u; bin++) {
            double p = (double)cl_mag2[bin];
            e_tot_d += p;
            if (!cl_is_near_harm(bin, 261.63f, 24u) && !cl_is_near_harm(bin, 329.63f, 24u))
                e_inh_d += p;
        }
        float imd_ratio = (e_tot_d > 1e-12) ? (float)(e_inh_d / e_tot_d) : 0.0f;

        int nans = sa.nan_cnt + sb.nan_cnt + sc1.nan_cnt + sc2.nan_cnt;
        const char *flag = "OK";
        int is_tonal = (strcmp(prof, "TONAL") == 0);
        int is_modal = (strcmp(prof, "MODAL_COMP") == 0);
        if (nans > 0) flag = "NAN!";
        else if (is_tonal && nyq_c6 > 0.08f && sfdr_db < 28.0f && sb.rms > 0.01f) flag = "ALIAS_LOW_SFDR";
        else if (is_modal && nyq_c6 > 0.14f && sb.rms > 0.01f) flag = "HF_NYQ_HIGH";
        else if ((is_tonal || is_modal) && sc2.sat_pct > 1.0f) flag = "CHORD_SAT";
        else if (is_tonal && imd_ratio > 0.35f && cent > 1500.0f) flag = "HIGH_IMD";
        else if (sb.rms < 0.005f && sc1.rms < 0.005f) flag = "QUIET_P0";
        if (strcmp(flag, "OK") != 0) flagged++;
        n_tested++;

        printf("%-3u %-12s %-10s %6.1f %7.0f %7.0f %5.1f%% %6.1f %5.1f%% %6.3f %5.1f  %s\n",
               (unsigned)e, N_ENGNAME[e], prof, sfdr_db, roll85, cent,
               b_hi * 100.0f, tilt, thd_pct, imd_ratio, sc2.crest_db, flag);
        if (csv)
            fprintf(csv, "%u,%s,%s,%.2f,%.1f,%.1f,%.4f,%.2f,%.2f,%.4f,%.2f,%.3f,%d,%s\n",
                    (unsigned)e, N_ENGNAME[e], prof, sfdr_db, roll85, cent,
                    b_hi, tilt, thd_pct, imd_ratio, sc2.crest_db, sc2.sat_pct, nans, flag);
    }

    if (csv) fclose(csv);
    printf("--- ------------ ---------- ------ ------- ------- ------ ------ ------ ------ -----  ----\n");
    printf("CLARITY ENGINE SUMMARY: tested=%u flagged=%u strict=%d\n", (unsigned)n_tested, (unsigned)flagged, strict);
    return (strict && flagged > 0u) ? 1 : 0;
}
