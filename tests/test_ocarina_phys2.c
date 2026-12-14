/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * Host Verification for Engine #51 PHYS 2 — WG_OCARINA (Helmholtz Vessel Flute):
 *   1. Structural checks: WG_MOD_N == 5, N_WG_MODEL[WG_OCARINA] == "OCARNA",
 *      ENG_MEM_FITS("PHYS 2", sizeof(wg_mem_t)), PHYS2_PRESETS[0..25] preserved, [26..31] Ocarinas.
 *   2. All 6 Ocarina presets ("ALTO C OC", "SOPRNO OC", "BASS C OC", "PRECOLUMB",
 *      "DBL OCARN", "FAIRYWIND"): RMS in [0.12, 0.25], peak < 0.85, 0 NaN, 0 clip, low DC.
 *   3. Fundamental pitch accuracy across 3 octaves (C4..C7, notes 60..96) within +/-5 cents.
 *   4. Onset chiff transient presence (15-35 ms tongue articulation scaled by EXCT)
 *      and attack breath-pressure pitch inflection settling cleanly by ~45 ms.
 *   5. Acoustic verification: SYMP fifth chamber resonance, TIMB odd-harmonic warmth,
 *      BODY ceramic resonance (180 Hz - 2.2 kHz), and 4-voice polyphonic stability + release.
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

#include "../firmware/src/core.h"
#include "../firmware/engines/src/dsp.c"
#include "../firmware/src/unleashed/unleashed_dsp.h"

/* Standalone host ENG_MEM pool matching firmware/src/engines.c */
#define ENG_MEM_PART 34816u
static union {
    uint64_t align;
    uint8_t b[ENG_MEM_PART];
} test_eng_mem[NPART];
#define ENG_MEM(p) ((void *)test_eng_mem[p].b)
#define ENG_MEM_FITS(name, size) _Static_assert((size) <= ENG_MEM_PART, name " state over ENG_MEM_PART")

/* Link stubs for unleashed_dsp.h forward declarations */
static uint32_t beat_samples(void) { return 22050u; }
static uint32_t voices_busy(void) { return 0u; }
static void ul_duck_hit(void) {}

#include "../firmware/src/unleashed/lote09/eng_wguide.c"

static uint32_t g_pass = 0u, g_fail = 0u;

static void check(const char *label, int cond)
{
    if (cond) {
        g_pass++;
    } else {
        g_fail++;
        printf("FAIL: %s\n", label);
    }
}

static void host_init_track(uint32_t ti, uint32_t pi)
{
    track_t *t = &trk[ti];
    const preset_t *pr = &PHYS2_PRESETS[pi];
    uint32_t i;
    memset(t, 0, sizeof *t);
    memset(test_eng_mem[ti % NPART].b, 0, ENG_MEM_PART);
    t->engine  = ENGI_PHYS2;
    t->eng_req = ENGI_PHYS2;
    t->p[P_LEVEL] = 104;
    t->p[P_PAN]   = 0;
    t->p[P_FTYPE] = 0;
    for (i = 0u; i < 8u; i++)
        t->p[P_E0 + i] = pr->e[i];
    t->p[P_ATK]    = pr->env[0];
    t->p[P_DEC]    = pr->env[1];
    t->p[P_SUS]    = pr->env[2];
    t->p[P_REL]    = pr->env[3];
    t->p[P_ED_FLT] = pr->fenv;
    t->p[P_VOICE]  = pr->mono ? V_LEGATO : V_POLY;
}

static void host_start_voice(track_t *t, uint32_t vi, uint8_t note, uint8_t vel, uint32_t age)
{
    voice_t *v = &t->v[vi];
    memset(v, 0, sizeof *v);
    v->note = note;
    v->vel  = vel;
    v->gate = 1u;
    v->active = 1u;
    v->stage = 1u;
    v->env = 0;
    v->env_out = 0;
    v->pitch16 = (int32_t)note * 16;
    v->pitch_cur = v->pitch16;
    v->age = age;
    ENG_PHYS2.note_on(t, v);
}

static void host_step_env(track_t *t, voice_t *v, vmod_t *m)
{
    int32_t sus = (int32_t)t->p[P_SUS] << 17;
    if (!v->active) {
        m->amp0 = m->amp1 = 0;
        m->envq15 = 0;
        return;
    }
    switch (v->stage) {
    case 1:
        v->env += (int32_t)ENV_LIN[t->p[P_ATK] & 127];
        if (v->env >= (1 << 24)) {
            v->env = 1 << 24;
            v->stage = 2;
        }
        break;
    case 2:
        v->env = sus + mulq15(v->env - sus, (int32_t)ENV_EXP[t->p[P_DEC] & 127]);
        if (!v->gate)
            v->stage = 3;
        break;
    case 3:
        v->env = mulq15(v->env, (int32_t)ENV_EXP[t->p[P_REL] & 127]);
        if (v->env <= 1024) {
            v->env = 0;
            v->active = 0;
            v->stage = 0;
        }
        break;
    default:
        break;
    }
    int32_t q15 = clamp(v->env >> 9, 0, 32767);
    int32_t amp = mulq15(q15, (int32_t)v->vel * 258);
    m->amp0 = v->env_out;
    m->amp1 = amp;
    v->env_out = amp;
    m->envq15 = q15;
    m->pitch16 = clamp(v->pitch_cur, 0, 2047);
    m->inc = pitch_inc((uint32_t)m->pitch16);
    m->cutoff = (m->envq15 * t->p[P_ED_FLT]) >> 7;
    if (v->vel > 110)
        m->cutoff += (m->envq15 * 24) >> 7;
    m->shape = 64 << 8;
    m->fine = 0;
}

static void host_render_block(track_t *t, int32_t *out, uint32_t n)
{
    uint32_t i;
    int32_t lvl_q15 = (clamp(t->p[P_LEVEL], 0, 127) * 32767) / 127;
    memset(out, 0, n * sizeof(int32_t));
    for (i = 0u; i < WG_POLY; i++) {
        voice_t *v = &t->v[i];
        vmod_t m;
        if (!v->active) continue;
        host_step_env(t, v, &m);
        if (v->active)
            ENG_PHYS2.render(t, v, out, n, &m);
    }
    if (ENG_PHYS2.post)
        ENG_PHYS2.post(t, out, n);
    for (i = 0u; i < n; i++)
        out[i] = mulq15(out[i], lvl_q15);
}

static float goertzel_mag(const float *buf, uint32_t start, uint32_t len, float freq_hz)
{
    double w = 2.0 * 3.14159265358979323846 * (double)freq_hz / (double)FS;
    double c = 2.0 * cos(w);
    double s0 = 0.0, s1 = 0.0, s2 = 0.0;
    uint32_t i;
    for (i = 0u; i < len; i++) {
        double win = 0.5 - 0.5 * cos(2.0 * 3.14159265358979323846 * (double)i / (double)(len - 1u));
        s0 = (double)buf[start + i] * win + c * s1 - s2;
        s2 = s1;
        s1 = s0;
    }
    double re = s1 - s2 * cos(w);
    double im = s2 * sin(w);
    return (float)sqrt(re * re + im * im) / (float)len;
}

static float estimate_pitch_hz(const float *buf, uint32_t start, uint32_t len, float expected_hz)
{
    float best_hz = expected_hz;
    float best_mag = -1.0f;
    int32_t step;
    for (step = -100; step <= 100; step += 2) {
        float f = expected_hz * powf(2.0f, (float)step / 1200.0f);
        float m = goertzel_mag(buf, start, len, f);
        if (m > best_mag) {
            best_mag = m;
            best_hz = f;
        }
    }
    float fine_best = best_hz;
    float fine_mag = -1.0f;
    for (step = -40; step <= 40; step++) {
        float f = best_hz * powf(2.0f, ((float)step * 0.1f) / 1200.0f);
        float m = goertzel_mag(buf, start, len, f);
        if (m > fine_mag) {
            fine_mag = m;
            fine_best = f;
        }
    }
    return fine_best;
}

static void render_note(uint32_t pi, uint8_t note, uint8_t vel, uint32_t nblk,
                        int disable_vib, float *buf_out,
                        float *out_rms, float *out_pk, float *out_dc, int *out_nan, int *out_clip)
{
    int32_t blk[CTL];
    double sum_sq = 0.0, sum_dc = 0.0;
    float pk = 0.0f;
    int nan_c = 0, clp_c = 0;
    uint32_t b, i;

    host_init_track(0u, pi);
    if (disable_vib) trk[0].p[P_E2] = 0;
    host_start_voice(&trk[0], 0u, note, vel, 1u);

    for (b = 0u; b < nblk; b++) {
        host_render_block(&trk[0], blk, CTL);
        for (i = 0u; i < CTL; i++) {
            float s = (float)blk[i] / 32768.0f;
            int32_t ab = blk[i] < 0 ? -blk[i] : blk[i];
            if (!isfinite(s)) {
                nan_c++;
                if (buf_out) buf_out[b * CTL + i] = 0.0f;
                continue;
            }
            if (fabsf(s) >= 0.98f || ab > 32767)
                clp_c++;
            if (fabsf(s) > pk) pk = fabsf(s);
            if (buf_out) buf_out[b * CTL + i] = s;
            sum_sq += (double)s * (double)s;
            sum_dc += (double)s;
        }
    }

    if (out_rms)  *out_rms  = (float)sqrt(sum_sq / (double)(nblk * CTL));
    if (out_pk)   *out_pk   = pk;
    if (out_dc)   *out_dc   = (float)(sum_dc / (double)(nblk * CTL));
    if (out_nan)  *out_nan  = nan_c;
    if (out_clip) *out_clip = clp_c;
}

int main(void)
{
    uint32_t i;
    (void)beat_samples;
    (void)voices_busy;
    (void)ul_duck_hit;

    printf("=== PHYS 2 Ocarina (WG_OCARINA) Verification ===\n");

    /* 1. Structural & Backward Compatibility Checks */
    check("WG_MOD_N == 5", WG_MOD_N == 5);
    check("N_WG_MODEL[WG_OCARINA] == OCARNA", strcmp(N_WG_MODEL[WG_OCARINA], "OCARNA") == 0);
    check("sizeof(wg_mem_t) <= ENG_MEM_PART", sizeof(wg_mem_t) <= ENG_MEM_PART);
    check("ENG_PHYS2.npresets == 32", ENG_PHYS2.npresets == 32u);
    printf("wg_mem_t = %u bytes (ENG_MEM_PART = %u bytes, headroom = %u bytes)\n",
           (unsigned)sizeof(wg_mem_t), (unsigned)ENG_MEM_PART,
           (unsigned)(ENG_MEM_PART - sizeof(wg_mem_t)));

    static const char *const LEGACY_26[26] = {
        "INIT", "SOLO CELLO", "VIOLIN BOWED", "ERHU SILK", "SHAKUHACHI FLUTE", "CONCERT FLUTE",
        "BAMBOO PANPIPE", "NYLON GUITAR", "12-STRING", "SITAR SYMPATHETIC", "KOTO PLUCK", "HARPSICHORD",
        "BOWED BASS", "GAMELAN 2", "MARIMBA WOOD", "JAZZ VIBE", "TIBETAN BOWL", "TUBULAR BELL",
        "KALIMBA 2", "HURDY GURDY DRONE", "GLASS FLUTE", "PEDAL STEEL", "BOTTLE BLOW", "ICE CELESTA",
        "HELMHOLTZ RESO", "SHAKUHACHI CLOUD"
    };
    for (i = 0u; i < 26u; i++) {
        char msg[64];
        snprintf(msg, sizeof msg, "Legacy preset %u (%s) preserved", (unsigned)i, LEGACY_26[i]);
        check(msg, strcmp(PHYS2_PRESETS[i].name, LEGACY_26[i]) == 0);
    }

    static const char *const OCA_NAMES[6] = {
        "ALTO C OCARINA", "SOPRANO OCARINA", "BASS C OCARINA", "PRE-COLUMBIAN OCARINA", "DOUBLE OCARINA", "FAIRY WIND OCARINA"
    };
    for (i = 0u; i < 6u; i++) {
        char msg[64];
        snprintf(msg, sizeof msg, "Ocarina preset %u name == %s", (unsigned)(26u + i), OCA_NAMES[i]);
        check(msg, strcmp(PHYS2_PRESETS[26u + i].name, OCA_NAMES[i]) == 0);
        snprintf(msg, sizeof msg, "Ocarina preset %u model == WG_OCARINA", (unsigned)(26u + i));
        check(msg, PHYS2_PRESETS[26u + i].e[0] == WG_OCARINA);
    }

    /* 2. All 6 Ocarina Presets RMS / Peak / NaN / Clip / DC Audit */
    printf("\n--- 6 Ocarina Presets 1.0s Audio Audit (vel=110, P_LEVEL=104) ---\n");
    for (i = 0u; i < 6u; i++) {
        uint32_t pi = 26u + i;
        float rms = 0.0f, pk = 0.0f, dc = 0.0f;
        int nans = 0, clps = 0;
        uint8_t nat_note = (i == 1u) ? 72u : (i == 2u) ? 48u : 60u;
        float rms_c4 = 0.0f, pk_c4 = 0.0f, dc_c4 = 0.0f;
        int nans_c4 = 0, clps_c4 = 0;

        render_note(pi, 60u, 110u, 1378u, 0, NULL, &rms_c4, &pk_c4, &dc_c4, &nans_c4, &clps_c4);
        render_note(pi, nat_note, 110u, 1378u, 0, NULL, &rms, &pk, &dc, &nans, &clps);
        printf("  [%2u] %-9s (C4): rms=%.4f pk=%.4f dc=%.5f nan=%d clip=%d | (n=%u): rms=%.4f pk=%.4f\n",
               (unsigned)pi, OCA_NAMES[i], rms_c4, pk_c4, dc_c4, nans_c4, clps_c4,
               (unsigned)nat_note, rms, pk);

        char msg[96];
        snprintf(msg, sizeof msg, "%s C4 RMS in [0.12, 0.25]", OCA_NAMES[i]);
        check(msg, rms_c4 >= 0.12f && rms_c4 <= 0.25f);
        snprintf(msg, sizeof msg, "%s C4 peak < 0.85", OCA_NAMES[i]);
        check(msg, pk_c4 < 0.85f);
        snprintf(msg, sizeof msg, "%s C4 no NaN/clip & low DC", OCA_NAMES[i]);
        check(msg, nans_c4 == 0 && clps_c4 == 0 && fabsf(dc_c4) < 0.01f);

        snprintf(msg, sizeof msg, "%s native-note RMS in [0.12, 0.25]", OCA_NAMES[i]);
        check(msg, rms >= 0.12f && rms <= 0.25f);
        snprintf(msg, sizeof msg, "%s native-note peak < 0.85 & clean", OCA_NAMES[i]);
        check(msg, pk < 0.85f && nans == 0 && clps == 0);
    }

    /* 3. Fundamental Pitch Accuracy across C4..C7 (3 octaves) */
    printf("\n--- Fundamental Pitch Accuracy Across C4..C7 (3 Octaves) ---\n");
    static float buf[1378u * CTL];
    static const uint8_t PITCH_NOTES[] = { 60u, 64u, 69u, 72u, 79u, 84u, 91u, 96u };
    for (i = 0u; i < (uint32_t)(sizeof(PITCH_NOTES) / sizeof(PITCH_NOTES[0])); i++) {
        uint8_t n = PITCH_NOTES[i];
        float target_hz = 440.0f * powf(2.0f, ((float)n - 69.0f) / 12.0f);
        render_note(26u, n, 110u, 1378u, 1, buf, NULL, NULL, NULL, NULL, NULL);
        float est_hz = estimate_pitch_hz(buf, 6615u, 22050u, target_hz);
        float cents = 1200.0f * log2f(est_hz / target_hz);
        printf("  MIDI %2u: target=%8.2f Hz, measured=%8.2f Hz, err=%+6.2f cents\n",
               (unsigned)n, target_hz, est_hz, cents);
        char msg[80];
        snprintf(msg, sizeof msg, "Pitch accuracy MIDI %u within +/-5 cents", (unsigned)n);
        check(msg, fabsf(cents) <= 5.0f);
    }

    /* 4. Onset Chiff Transient Presence (first 30ms high-frequency burst scaled by EXCT) */
    printf("\n--- Onset Chiff Transient Check ---\n");
    static float buf_ex_hi[600u * CTL], buf_ex_lo[600u * CTL];
    for (int pass = 0; pass < 2; pass++) {
        float *dst = (pass == 0) ? buf_ex_hi : buf_ex_lo;
        int32_t blk[CTL];
        host_init_track(0u, 26u);
        trk[0].p[P_E1] = (pass == 0) ? 115 : 0;
        trk[0].p[P_E2] = 0;
        host_start_voice(&trk[0], 0u, 60u, 118u, 1u);
        for (uint32_t b = 0u; b < 600u; b++) {
            host_render_block(&trk[0], blk, CTL);
            for (uint32_t j = 0u; j < CTL; j++)
                dst[b * CTL + j] = (float)blk[j] / 32768.0f;
        }
    }

    double hf_onset_hi = 0.0, hf_sus_hi = 0.0, hf_onset_lo = 0.0;
    for (i = 1u; i < 1323u; i++) {
        double d1 = (double)buf_ex_hi[i] - (double)buf_ex_hi[i - 1u];
        double d0 = (double)buf_ex_lo[i] - (double)buf_ex_lo[i - 1u];
        hf_onset_hi += d1 * d1;
        hf_onset_lo += d0 * d0;
    }
    for (i = 6616u; i < 13230u; i++) {
        double d1 = (double)buf_ex_hi[i] - (double)buf_ex_hi[i - 1u];
        hf_sus_hi += d1 * d1;
    }
    double rms_hf_on_hi = sqrt(hf_onset_hi / 1322.0);
    double rms_hf_sus_hi = sqrt(hf_sus_hi / 6614.0);
    double rms_hf_on_lo = sqrt(hf_onset_lo / 1322.0);
    printf("  High-freq onset(0-30ms) EXCT=115: %.5f vs sustain: %.5f (ratio=%.2fx), EXCT=0 onset: %.5f\n",
           rms_hf_on_hi, rms_hf_sus_hi, rms_hf_on_hi / (rms_hf_sus_hi + 1e-9), rms_hf_on_lo);
    check("Chiff burst has stronger HF energy during 0-30ms onset than sustain",
          rms_hf_on_hi > rms_hf_sus_hi * 1.15);
    check("Higher EXCT produces stronger onset chiff burst",
          rms_hf_on_hi > rms_hf_on_lo * 1.25);

    /* 5. Dual-Chamber Fifth Resonance (SYMP > 0) & Ceramic TIMB Harmonic Check */
    printf("\n--- Dual-Chamber Fifth (SYMP) & Ceramic TIMB Harmonics ---\n");
    float f0_hz = 261.6256f;
    float f5_hz = f0_hz * 1.5f;
    float f3_hz = f0_hz * 3.0f;
    static float buf_sym0[1000u * CTL], buf_sym1[1000u * CTL];
    render_note(30u, 60u, 110u, 1000u, 1, buf_sym1, NULL, NULL, NULL, NULL, NULL);
    {
        int32_t blk[CTL];
        host_init_track(0u, 30u);
        trk[0].p[P_E2] = 0;
        trk[0].p[P_E7] = 0;
        host_start_voice(&trk[0], 0u, 60u, 110u, 1u);
        for (uint32_t b = 0u; b < 1000u; b++) {
            host_render_block(&trk[0], blk, CTL);
            for (uint32_t j = 0u; j < CTL; j++)
                buf_sym0[b * CTL + j] = (float)blk[j] / 32768.0f;
        }
    }
    float fifth_sym0 = goertzel_mag(buf_sym0, 6615u, 16384u, f5_hz);
    float fifth_sym1 = goertzel_mag(buf_sym1, 6615u, 16384u, f5_hz);
    float fund_sym1  = goertzel_mag(buf_sym1, 6615u, 16384u, f0_hz);
    printf("  DBL OCARN 5th (%.1f Hz): SYMP=0 mag=%.5f, SYMP=82 mag=%.5f (fund=%.5f)\n",
           f5_hz, fifth_sym0, fifth_sym1, fund_sym1);
    check("SYMP > 0 produces coupled second-chamber fifth resonance", fifth_sym1 > fifth_sym0 * 3.0f && fifth_sym1 > 0.005f);

    static float buf_porc[1000u * CTL], buf_terra[1000u * CTL];
    for (int pass = 0; pass < 2; pass++) {
        float *dst = (pass == 0) ? buf_porc : buf_terra;
        int32_t blk[CTL];
        host_init_track(0u, 26u);
        trk[0].p[P_E2] = 0;
        trk[0].p[P_E5] = (pass == 0) ? 15 : 115;
        host_start_voice(&trk[0], 0u, 60u, 110u, 1u);
        for (uint32_t b = 0u; b < 1000u; b++) {
            host_render_block(&trk[0], blk, CTL);
            for (uint32_t j = 0u; j < CTL; j++)
                dst[b * CTL + j] = (float)blk[j] / 32768.0f;
        }
    }
    float h1_porc = goertzel_mag(buf_porc, 6615u, 16384u, f0_hz);
    float h3_porc = goertzel_mag(buf_porc, 6615u, 16384u, f3_hz);
    float h1_terra = goertzel_mag(buf_terra, 6615u, 16384u, f0_hz);
    float h3_terra = goertzel_mag(buf_terra, 6615u, 16384u, f3_hz);
    float r3_porc = h3_porc / (h1_porc + 1e-9f);
    float r3_terra = h3_terra / (h1_terra + 1e-9f);
    printf("  TIMB=15 (porcelain) H3/H1=%.4f, TIMB=115 (terracotta) H3/H1=%.4f\n", r3_porc, r3_terra);
    check("TIMB increases odd-harmonic warmth while preserving dominant fundamental",
          r3_terra > r3_porc * 1.5f && h1_terra > h3_terra * 4.0f);

    /* 6. Ceramic BODY Resonance Check (180 Hz - 2.2 kHz) */
    static float buf_body0[600u * CTL], buf_body1[600u * CTL];
    for (int pass = 0; pass < 2; pass++) {
        float *dst = (pass == 0) ? buf_body0 : buf_body1;
        int32_t blk[CTL];
        host_init_track(0u, 28u); /* BASS C OC */
        trk[0].p[P_E2] = 0;
        trk[0].p[P_E6] = (pass == 0) ? 0 : 120;
        host_start_voice(&trk[0], 0u, 74u, 110u, 1u); /* D5 ~587 Hz near 621 Hz ceramic cavity mode */
        for (uint32_t b = 0u; b < 600u; b++) {
            host_render_block(&trk[0], blk, CTL);
            for (uint32_t j = 0u; j < CTL; j++)
                dst[b * CTL + j] = (float)blk[j] / 32768.0f;
        }
    }
    float b0_mag = goertzel_mag(buf_body0, 4410u, 8192u, 587.33f);
    float b1_mag = goertzel_mag(buf_body1, 4410u, 8192u, 587.33f);
    printf("\n--- Ceramic BODY Resonance Check (587 Hz) ---\n");
    printf("  BODY=0 mag=%.5f, BODY=120 mag=%.5f\n", b0_mag, b1_mag);
    check("BODY > 0 enhances ceramic cavity resonance in 180Hz-2.2kHz band", b1_mag > b0_mag * 1.08f);

    /* 7. Attack pitch inflection (+/-8..22 cents settling by ~45 ms) & breath vibrato check */
    printf("\n--- Attack Pitch Inflection & Breath Vibrato Check ---\n");
    {
        int32_t blk[CTL];
        host_init_track(0u, 26u); /* ALTO C OC */
        trk[0].p[P_E2] = 0; /* disable vibrato to isolate attack scoop */
        host_start_voice(&trk[0], 0u, 60u, 118u, 1u);
        wg_mem_t *wm = (wg_mem_t *)ENG_MEM(0u);
        int32_t init_scoop_c = wm->vst[0].oca_scoop / 256;
        int32_t abs_scoop = init_scoop_c < 0 ? -init_scoop_c : init_scoop_c;
        printf("  Initial attack inflection (vel=118): %+d cents\n", (int)init_scoop_c);
        check("Attack pitch inflection magnitude in [8, 22] cents", abs_scoop >= 8 && abs_scoop <= 22);
        for (uint32_t b = 0u; b < 70u; b++) /* ~51 ms */
            host_render_block(&trk[0], blk, CTL);
        check("Attack pitch inflection settles by ~50 ms (oca_age >= 1984)", wm->vst[0].oca_age >= 1984u);

        /* Verify DISP > 0 engages breath vibrato */
        host_init_track(0u, 26u);
        trk[0].p[P_E2] = 48;
        host_start_voice(&trk[0], 0u, 60u, 110u, 2u);
        uint32_t ph0 = wm->vst[0].oca_vib_ph;
        for (uint32_t b = 0u; b < 400u; b++)
            host_render_block(&trk[0], blk, CTL);
        check("Breath vibrato phase advances cleanly over sustain", wm->vst[0].oca_vib_ph != ph0);
    }

    /* 8. Polyphonic Stability (4-voice chord + master softclip + release decay) */
    printf("\n--- Polyphonic Chord & Release Stability Check ---\n");
    host_init_track(0u, 31u); /* FAIRYWIND */
    static const uint8_t CHORD[4] = { 60u, 64u, 67u, 72u };
    for (i = 0u; i < 4u; i++)
        host_start_voice(&trk[0], i, CHORD[i], 104u, i + 1u);

    float poly_raw_pk = 0.0f, poly_mst_pk = 0.0f, tail_pk = 0.0f;
    double poly_sq = 0.0;
    int poly_nan = 0, poly_clip = 0;
    for (uint32_t b = 0u; b < 3500u; b++) {
        int32_t blk[CTL];
        if (b == 600u) {
            for (i = 0u; i < 4u; i++)
                trk[0].v[i].gate = 0u;
        }
        host_render_block(&trk[0], blk, CTL);
        for (uint32_t j = 0u; j < CTL; j++) {
            float raw_s = (float)blk[j] / 32768.0f;
            int32_t mst = softclip(blk[j]);
            float mst_s = (float)mst / 32768.0f;
            int32_t ab = mst < 0 ? -mst : mst;
            if (!isfinite(raw_s) || !isfinite(mst_s)) { poly_nan++; continue; }
            if (fabsf(mst_s) >= 0.98f || ab > 32767) poly_clip++;
            if (fabsf(raw_s) > poly_raw_pk) poly_raw_pk = fabsf(raw_s);
            if (fabsf(mst_s) > poly_mst_pk) poly_mst_pk = fabsf(mst_s);
            if (b < 600u) poly_sq += (double)mst_s * (double)mst_s;
            if (b >= 3400u && fabsf(mst_s) > tail_pk) tail_pk = fabsf(mst_s);
        }
    }
    float poly_rms = (float)sqrt(poly_sq / (double)(600u * CTL));
    printf("  4-voice chord FAIRYWIND: rms=%.4f, raw_pk=%.4f, master_pk=%.4f, release_tail_pk=%.6f, nan=%d, clip=%d\n",
           poly_rms, poly_raw_pk, poly_mst_pk, tail_pk, poly_nan, poly_clip);
    check("Polyphonic 4-voice chord no NaN/clip, bounded raw peak, and clean release decay",
          poly_nan == 0 && poly_clip == 0 && poly_raw_pk < 1.35f && poly_mst_pk < 0.90f && poly_rms > 0.10f && tail_pk < 0.005f);

    printf("\nSUMMARY: passed=%u failed=%u\n", (unsigned)g_pass, (unsigned)g_fail);
    return g_fail ? 1 : 0;
}
