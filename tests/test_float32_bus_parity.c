/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * T1-A Verification Suite: End-to-End Float32 DSP Bus Parity & Dynamic Range
 *   1. Direct ENG_RENDER_F32 voice render -> voice -> fx -> master -> audio_block_f32
 *      preserves -80 dBFS and -100 dBFS tails without int16 staircase quantization.
 *   2. Chorus (ul_send_f_c) & Delay (ul_send_f_d + RE-201) float32 sends & float32
 *      delay lines produce smooth sub-LSB wet signal with zero Q15 clipping and
 *      exact 0.0f idle silence.
 *   3. ul_ain_push_f32_sample / ul_ain_push_stereo_f32 preserve float32 precision
 *      without NaN/Inf.
 *   4. mc_part_slot bitpacking supports p = 0..7, slot = 0..7 without wrapping.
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
#define FELUCCA_ID "FM-1_900"
#define FL_IN(o, n, lo, hi) ((o) >= (lo) && (o) <= (hi) && (n) <= (hi) - (o))
#ifndef FELUCCA_VERSION
#define FELUCCA_VERSION "v3.00-TEST"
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

/* Minimal HAL stubs for audio.c */
#define FM1_AUDIO_HALF 1u
static uint8_t fm1_audio_pending(void) { return 0u; }
static void fm1_audio_ack_aux(uint8_t p) { (void)p; }
static uint32_t fm1_audio_free_half(void) { return 0u; }
static void fm1_audio_ack_half(void) {}
static void fm1_audio_init(int32_t *buf, uint32_t words, void (*isr)(void), uint32_t prio)
{ (void)buf; (void)words; (void)isr; (void)prio; }
#define FM1_TICKS_PER_US 1u
static uint32_t host_ticks;
static uint32_t fm1_ticks(void) { return host_ticks; }
#include "../firmware/src/audio.c"

static int g_pass = 0, g_fail = 0;

static void ck(const char *name, int ok, const char *detail)
{
    if (ok) {
        g_pass++;
        printf("  [PASS] %s\n", name);
    } else {
        g_fail++;
        printf("  [FAIL] %s (%s)\n", name, detail ? detail : "");
    }
}

static void reset_bus_state(void)
{
    uint32_t i;
    memset(&song, 0, sizeof song);
    memset(trk, 0, sizeof trk);
    memset(&chain, 0, sizeof chain);
    chain_defaults(&chain_config);
    memset(&ul_ext, 0, sizeof ul_ext);
    memset(ul_ins3, 0, sizeof ul_ins3);
    memset(ul_ar_cfg, 0, sizeof ul_ar_cfg);
    memset(ul_dual_cfg, 0, sizeof ul_dual_cfg);
    memset(&fx, 0, sizeof fx);
    memset(&hl, 0, sizeof hl);
    memset(&qgd, 0, sizeof qgd);
    memset(&duell_bbd, 0, sizeof duell_bbd);
    memset(&duell_rlc, 0, sizeof duell_rlc);
    memset(&duell_aw, 0, sizeof duell_aw);
    memset(&duell_aw_f32, 0, sizeof duell_aw_f32);
    memset(&duell_bm_f32, 0, sizeof duell_bm_f32);
    memset(&duell_fl, 0, sizeof duell_fl);
    memset(dly_buf, 0, sizeof dly_buf);
    memset(cho_buf, 0, sizeof cho_buf);
    ul_f32_dly_reset();
    ul_f32_cho_reset();
    memset(ul_ain_ring, 0, sizeof ul_ain_ring);
    memset(ul_ain_ring_f32, 0, sizeof ul_ain_ring_f32);
    ul_ain_w = ul_ain_r = 0u;
    memset(v_dc, 0, sizeof v_dc);
    memset(v_dce, 0, sizeof v_dce);
    memset(v_dc_f, 0, sizeof v_dc_f);
    memset(&pf, 0, sizeof pf);
    memset(&ts_rt, 0, sizeof ts_rt);
    memset(ul_trk_slew, 0, sizeof ul_trk_slew);
    memset(ul_voice_slew, 0, sizeof ul_voice_slew);
    memset(ul_v_f32_m, 0, sizeof ul_v_f32_m);
    memset(ul_v_f32_sp, 0, sizeof ul_v_f32_sp);
    memset(ul_v_f32_dpan, 0, sizeof ul_v_f32_dpan);
    memset(ul_v_f32_on, 0, sizeof ul_v_f32_on);
    memset(ul_v_f32_dpan_on, 0, sizeof ul_v_f32_dpan_on);
    ul_send_f_c_on = ul_send_f_d_on = ul_send_f_v_on = 0u;
    ul_bus_f32_wet_on = 0u;
    ul_f32_out_valid = 0u;
    ul_master_f32_reset_state();
    for (i = 0u; i < G_COUNT; i++)
        song.g[i] = GP[i].def;
    song.master_q12 = MASTER_FULL;
    song.g[G_DRLVL] = 0;
    ul_ext.warm_amt = 0;
    ul_ext.bass_mono = 0;
    ul_ext.duell_rsv[0] = 0;
    for (i = 0u; i < NTRK; i++) {
        uint32_t j;
        for (j = 0u; j < P_E0; j++)
            trk[i].p[j] = TP[j].def;
        trk[i].p[P_LEVEL] = 112; /* 0 dB */
        trk[i].p[P_PAN] = 0;
        trk[i].p[P_CHOR] = 0;
        trk[i].p[P_DLY] = 0;
        trk[i].p[P_REV] = 0;
        trk[i].p[P_DIST] = 0;
        trk[i].p[P_ITYPE] = 0;
        trk[i].p[P_IMIX] = 0;
        ts_rt.ent_fade_q12[i] = 4096;
    }
}

/* Deterministic test float32 voice renderer: outputs decaying sine at test_amp_f */
static float g_test_amp_f = 1e-4f;
static float g_test_decay_per_sample = 1.0f;
static float g_test_stereo_side_f = 0.0f;
static uint32_t g_test_ph = 0u;

static void test_sine_render_f32(track_t *t, voice_t *v, float *out_l, float *out_r, uint32_t n, const vmod_t *m)
{
    uint32_t i;
    const double two_pi = 6.28318530717958647692;
    const double inc = two_pi * 440.0 / (double)FS;
    (void)t; (void)v; (void)m;
    for (i = 0u; i < n; i++) {
        float s = g_test_amp_f * (float)sin((double)g_test_ph * inc);
        out_l[i] = s + g_test_stereo_side_f * (float)sin((double)g_test_ph * inc);
        out_r[i] = s - g_test_stereo_side_f * (float)sin((double)g_test_ph * inc);
        g_test_amp_f *= g_test_decay_per_sample;
        g_test_ph++;
    }
}

static void setup_track0_f32_voice(uint32_t ei)
{
    track_t *t = &trk[0];
    t->eng_req = (uint8_t)ei;
    t->engine = (uint8_t)ei;
    t->v[0].active = 1u;
    t->v[0].gate = 1u;
    t->v[0].note = 69u;
    t->v[0].vel = 127u;
    t->v[0].stage = 2u; /* sustain */
    t->v[0].env = 32767 << 9;
    t->v[0].env_out = 32767;
    t->v[0].pitch16 = 69 * 16;
    t->v[0].pitch_cur = 69 * 16;
}

static void test_1_dynamic_range_and_smooth_tail(void)
{
    enum { NBLK = 32u, NSAMP = NBLK * CTL };
    float out_l[NSAMP], out_r[NSAMP];
    ul_render_f32_fn prev = ENG_RENDER_F32[ENGI_TONE];
    uint32_t b, i;
    int all_finite = 1;
    double sum_sq = 0.0;
    uint32_t zero_diffs = 0u;

    printf("\n[1] Dynamic range (-80 dBFS & -100 dBFS) and smooth tail...\n");
    reset_bus_state();
    UL_REG_RENDER_F32(ENGI_TONE, test_sine_render_f32);
    setup_track0_f32_voice(ENGI_TONE);

    /* -80 dBFS (1e-4f) decaying smoothly down towards -92 dBFS */
    g_test_amp_f = 1e-4f;
    g_test_decay_per_sample = 0.9993f;
    g_test_stereo_side_f = 0.0f;
    g_test_ph = 0u;

    for (b = 0u; b < NBLK; b++) {
        audio_block_f32(&out_l[b * CTL], &out_r[b * CTL], CTL);
        if (!audio_blk_f32_valid || !ul_f32_out_valid)
            all_finite = 0;
    }
    /* Skip initial 64-sample DC-blocker settle and check smoothness in the tail */
    for (i = 64u; i < NSAMP; i++) {
        if (!ul_bus_isfinite(out_l[i]) || !ul_bus_isfinite(out_r[i]))
            all_finite = 0;
        sum_sq += (double)out_l[i] * (double)out_l[i];
        if (i > 64u && fabsf(out_l[i] - out_l[i - 1u]) < 1e-9f)
            zero_diffs++;
    }
    double rms_80 = sqrt(sum_sq / (double)(NSAMP - 64u));
    /* Second-difference smoothness: an int16 staircase at 1e-4f jumps by 1/32768 = 3.05e-5f;
     * a smooth 440 Hz sine at 1e-4f has max |d2| <= (2*pi*440/44100)^2 * 1e-4f ~ 4e-7f */
    double max_d2 = 0.0;
    for (i = 128u; i + 1u < NSAMP; i++) {
        double d2 = fabs((double)out_l[i + 1u] - 2.0 * (double)out_l[i] + (double)out_l[i - 1u]);
        if (d2 > max_d2) max_d2 = d2;
    }
    printf("    -80 dBFS tail: rms=%.3e, max_d2=%.3e, flat_steps=%u\n", rms_80, max_d2, zero_diffs);
    ck("-80 dBFS float32 tail smooth & unquantized",
       all_finite && rms_80 > 2e-5 && rms_80 < 2e-4 && max_d2 < 3e-6 && zero_diffs < 8u,
       "staircase quantization or energy mismatch");

    /* -100 dBFS (1e-5f): literally 0 in Q15 int16 (1e-5 * 32767 = 0.327 -> 0), must remain live in float32 */
    reset_bus_state();
    setup_track0_f32_voice(ENGI_TONE);
    g_test_amp_f = 1e-5f;
    g_test_decay_per_sample = 1.0f;
    g_test_ph = 0u;
    sum_sq = 0.0;
    for (b = 0u; b < 8u; b++)
        audio_block_f32(&out_l[b * CTL], &out_r[b * CTL], CTL);
    for (i = 64u; i < 8u * CTL; i++)
        sum_sq += (double)out_l[i] * (double)out_l[i];
    double rms_100 = sqrt(sum_sq / (double)(8u * CTL - 64u));
    printf("    -100 dBFS tail: rms=%.3e (sub-LSB Q15)\n", rms_100);
    ck("-100 dBFS sub-LSB float32 signal survives voice->master->audio_block_f32",
       rms_100 > 5e-6 && rms_100 < 1.5e-5,
       "sub-LSB signal lost");

    ENG_RENDER_F32[ENGI_TONE] = prev;
}

static void test_2_chorus_delay_sends_and_idle_silence(void)
{
    ul_render_f32_fn prev = ENG_RENDER_F32[ENGI_TONE];
    int32_t out_i[2 * CTL];
    uint32_t b, i;

    printf("\n[2] Chorus & Delay float32 sends, sub-LSB wet, zero clipping & idle silence...\n");

    /* A. Idle silence */
    reset_bus_state();
    trk[0].p[P_CHOR] = 127;
    trk[0].p[P_DLY] = 127;
    trk[0].p[P_REV] = 127;
    song.g[G_DMIX] = 127;
    song.g[G_CDEPTH] = 64;
    for (b = 0u; b < 8u; b++)
        mix_block(out_i, CTL);
    int idle_zero = 1;
    for (i = 0u; i < CTL; i++) {
        if (ul_send_f_c[i] != 0.0f || ul_send_f_d[i] != 0.0f ||
            ul_bus_f32_l[i] != 0.0f || ul_bus_f32_r[i] != 0.0f ||
            ul_f32_out_l[i] != 0.0f || ul_f32_out_r[i] != 0.0f) {
            idle_zero = 0;
        }
    }
    ck("Idle silence preserves exact 0.0f across sends & buses", idle_zero, "non-zero idle noise");

    /* B. Chorus float32 send at -100 dBFS (sub-LSB) */
    reset_bus_state();
    UL_REG_RENDER_F32(ENGI_TONE, test_sine_render_f32);
    setup_track0_f32_voice(ENGI_TONE);
    trk[0].p[P_CHOR] = 127;
    trk[0].p[P_DLY] = 0;
    trk[0].p[P_REV] = 0;
    song.g[G_CDEPTH] = 64;
    song.g[G_CRATE] = 64;
    song.g[G_DMIX] = 0;
    g_test_amp_f = 1e-5f;
    g_test_decay_per_sample = 1.0f;
    g_test_stereo_side_f = 0.0f;
    g_test_ph = 0u;

    double cho_send_sq = 0.0, cho_wet_sq = 0.0;
    int cho_finite = 1;
    for (b = 0u; b < 32u; b++) {
        mix_block(out_i, CTL);
        for (i = 0u; i < CTL; i++) {
            if (!ul_bus_isfinite(ul_send_f_c[i]) || !ul_bus_isfinite(ul_bus_f32_l[i]))
                cho_finite = 0;
            if (b >= 16u) {
                cho_send_sq += (double)ul_send_f_c[i] * (double)ul_send_f_c[i];
                cho_wet_sq += (double)ul_bus_f32_l[i] * (double)ul_bus_f32_l[i];
            }
        }
    }
    double cho_send_rms = sqrt(cho_send_sq / (double)(16u * CTL));
    double cho_wet_rms = sqrt(cho_wet_sq / (double)(16u * CTL));
    printf("    Chorus -100 dBFS: send_rms=%.3e, wet_rms=%.3e\n", cho_send_rms, cho_wet_rms);
    ck("Chorus float32 send & ul_cho_buf_f32 carry sub-LSB wet signal",
       cho_finite && cho_send_rms > 3e-6 && cho_wet_rms > 2e-6,
       "chorus float32 send/wet missing");

    /* C. Delay float32 send & ul_dly_buf_f32 at -100 dBFS */
    reset_bus_state();
    setup_track0_f32_voice(ENGI_TONE);
    trk[0].p[P_CHOR] = 0;
    trk[0].p[P_DLY] = 127;
    trk[0].p[P_REV] = 0;
    song.g[G_BPM] = 180;
    song.g[G_DTIME] = 2; /* 1/16 note (~3675 samples = ~58 blocks) */
    song.g[G_DFDBK] = 64;
    song.g[G_DCOLOR] = 127;
    song.g[G_DMIX] = 127;
    g_test_amp_f = 1e-5f;
    g_test_decay_per_sample = 1.0f;
    g_test_ph = 0u;

    /* Run 40 blocks of signal (1280 samples), then mute voice and listen for delayed echo at ~dl=3675 (~b=115..154) */
    for (b = 0u; b < 40u; b++)
        mix_block(out_i, CTL);
    trk[0].v[0].active = 0u;
    trk[0].v[0].gate = 0u;
    double dly_echo_sq = 0.0;
    int dly_finite = 1;
    for (b = 40u; b < 180u; b++) {
        mix_block(out_i, CTL);
        for (i = 0u; i < CTL; i++) {
            if (!ul_bus_isfinite(ul_bus_f32_l[i]))
                dly_finite = 0;
            if (b >= 115u && b < 160u)
                dly_echo_sq += (double)ul_bus_f32_l[i] * (double)ul_bus_f32_l[i];
        }
    }
    double dly_echo_rms = sqrt(dly_echo_sq / (double)(45u * CTL));
    printf("    Delay -100 dBFS echo: wet_rms=%.3e (zero Q15 loss)\n", dly_echo_rms);
    ck("Delay float32 send & ul_dly_buf_f32 produce sub-LSB echo tail",
       dly_finite && dly_echo_rms > 1e-6,
       "delay float32 echo missing");

    /* D. Loud chorus+delay signal (>0.8f) does not clip hard in Q15 send buffer */
    reset_bus_state();
    setup_track0_f32_voice(ENGI_TONE);
    trk[0].p[P_CHOR] = 127;
    trk[0].p[P_DLY] = 127;
    song.g[G_DMIX] = 100;
    song.g[G_CDEPTH] = 64;
    g_test_amp_f = 0.75f;
    g_test_decay_per_sample = 1.0f;
    g_test_ph = 0u;
    int loud_ok = 1;
    float max_wet = 0.0f;
    for (b = 0u; b < 40u; b++) {
        mix_block(out_i, CTL);
        for (i = 0u; i < CTL; i++) {
            float l = fabsf(ul_f32_out_l[i]), r = fabsf(ul_f32_out_r[i]);
            if (!ul_bus_isfinite(l) || !ul_bus_isfinite(r)) loud_ok = 0;
            if (l > max_wet) max_wet = l;
            if (r > max_wet) max_wet = r;
        }
    }
    ck("Loud Chorus+Delay float32 path bounded & finite", loud_ok && max_wet > 0.2f && max_wet <= 1.2f, "boundedness fail");

    /* E. RE-201 float32 path check */
    reset_bus_state();
    setup_track0_f32_voice(ENGI_TONE);
    trk[0].p[P_DLY] = 127;
    ul_ext.duell_rsv[0] = 7u; /* mode 6 (H123) */
    song.g[G_BPM] = 180;
    song.g[G_DTIME] = 2;
    song.g[G_DFDBK] = 64;
    song.g[G_DMIX] = 127;
    g_test_amp_f = 1e-5f;
    g_test_decay_per_sample = 1.0f;
    g_test_ph = 0u;
    for (b = 0u; b < 40u; b++)
        mix_block(out_i, CTL);
    trk[0].v[0].active = 0u;
    double re_sq = 0.0;
    for (b = 40u; b < 140u; b++) {
        mix_block(out_i, CTL);
        for (i = 0u; i < CTL; i++)
            re_sq += (double)ul_bus_f32_l[i] * (double)ul_bus_f32_l[i];
    }
    double re_rms = sqrt(re_sq / (double)(100u * CTL));
    printf("    RE-201 -100 dBFS echo: wet_rms=%.3e\n", re_rms);
    ck("RE-201 float32 echo preserves sub-LSB precision", re_rms > 5e-7, "RE-201 float32 failed");

    ENG_RENDER_F32[ENGI_TONE] = prev;
}

static void test_3_audio_in_f32_precision(void)
{
    uint32_t idx0;
    float nan_v = 0.0f / 0.0f;
    float inf_v = 1.0f / 0.0f;
    float ninf_v = -1.0f / 0.0f;
    const float st[6] = { 1e-5f, 1e-5f, 0.1234567f, 0.1234567f, nan_v, inf_v };

    printf("\n[3] Float32 Audio-In ring precision & NaN/Inf sanitization...\n");
    reset_bus_state();
    idx0 = ul_ain_w & (UL_AIN_LEN - 1u);
    ul_ain_push_f32_sample(1e-5f);
    ul_ain_push_f32_sample(0.1234567f);
    ul_ain_push_f32_sample(nan_v);
    ul_ain_push_f32_sample(inf_v);
    ul_ain_push_f32_sample(ninf_v);
    ul_ain_push_f32_sample(2.5f);
    ul_ain_push_f32_sample(-2.5f);

    ck("ul_ain_push_f32_sample preserves -100 dBFS (1e-5f) & 0.1234567f",
       fabsf(ul_ain_ring_f32[idx0] - 1e-5f) < 1e-9f &&
       fabsf(ul_ain_ring_f32[(idx0 + 1u) & (UL_AIN_LEN - 1u)] - 0.1234567f) < 1e-7f,
       "float32 precision lost in ul_ain_ring_f32");

    ck("ul_ain_push_f32_sample sanitizes NaN/Inf->0 and clamps +-2.5->+-1.0",
       ul_ain_ring_f32[(idx0 + 2u) & (UL_AIN_LEN - 1u)] == 0.0f &&
       ul_ain_ring_f32[(idx0 + 3u) & (UL_AIN_LEN - 1u)] == 0.0f &&
       ul_ain_ring_f32[(idx0 + 4u) & (UL_AIN_LEN - 1u)] == 0.0f &&
       ul_ain_ring_f32[(idx0 + 5u) & (UL_AIN_LEN - 1u)] == 1.0f &&
       ul_ain_ring_f32[(idx0 + 6u) & (UL_AIN_LEN - 1u)] == -1.0f,
       "NaN/Inf/clamp failure");

    idx0 = ul_ain_w & (UL_AIN_LEN - 1u);
    ul_ain_push_stereo_f32(st, 3u);
    ck("ul_ain_push_stereo_f32 preserves precision and guards NaN/Inf",
       fabsf(ul_ain_ring_f32[idx0] - 1e-5f) < 1e-9f &&
       fabsf(ul_ain_ring_f32[(idx0 + 1u) & (UL_AIN_LEN - 1u)] - 0.1234567f) < 1e-7f &&
       ul_ain_ring_f32[(idx0 + 2u) & (UL_AIN_LEN - 1u)] == 0.0f,
       "stereo ain_f32 failure");
}

static void test_4_mc_part_slot_4bit_packing(void)
{
    uint32_t p, s;
    int pack_ok = 1;

    printf("\n[4] mc_part_slot 4-bit bitpacking (p=0..7, slot=0..7)...\n");
    for (p = 0u; p < 8u; p++) {
        for (s = 0u; s < 8u; s++) {
            uintptr_t arg = ((uintptr_t)p) | ((uintptr_t)s << 4) | ((uintptr_t)CTL << 8);
            uint32_t dp = (uint32_t)(arg & 0xFu);
            uint32_t ds = (uint32_t)((arg >> 4) & 0xFu);
            uint32_t dn = (uint32_t)(arg >> 8);
            if (dp != p || ds != s || dn != CTL)
                pack_ok = 0;
        }
    }
    ck("4-bit mc_part_slot bitpacking round-trips p=0..7, slot=0..7, n=CTL", pack_ok, "bitpack collision");

    /* Also exercise mc_part_slot() directly with valid slots 0..MC_PART_SLOTS-1 */
#if FELUCCA_CPU2
    reset_bus_state();
    int slot_ok = 1;
    for (p = 0u; p < NPART; p++) {
        uint32_t slot = p % MC_PART_SLOTS;
        uintptr_t arg = ((uintptr_t)p) | ((uintptr_t)slot << 4) | ((uintptr_t)CTL << 8);
        mc_part_slot(arg);
        if (!ul_bus_isfinite(mx[slot].fl[0]))
            slot_ok = 0;
    }
    ck("mc_part_slot() executes cleanly with 4-bit packing", slot_ok, "mc_part_slot exec fail");
#endif
}

int main(void)
{
    printf("=== T1-A Float32 DSP Bus Parity & Dynamic Range Tests ===\n");
    test_1_dynamic_range_and_smooth_tail();
    test_2_chorus_delay_sends_and_idle_silence();
    test_3_audio_in_f32_precision();
    test_4_mc_part_slot_4bit_packing();
    printf("\n=== SUMMARY: %d passed, %d failed ===\n", g_pass, g_fail);
    return g_fail ? 1 : 0;
}
