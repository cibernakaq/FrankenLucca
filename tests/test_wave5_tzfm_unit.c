/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * Standalone Compile-Check, DSP Verification & RMS Audit for Wave 5 T4-A:
 *   #71 TZFM-LPG (West Coast Through-Zero FM + Buchla Wavefolder + Vactrol LPG)
 */
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <math.h>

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

static void part_silence_track(uint32_t ti) { (void)ti; }
static void ul_duck_hit(void) {}
static uint32_t beat_samples(void) { return 22050u; }
static uint32_t voices_busy(void) { return 0u; }

#include "../firmware/src/unleashed/wave5/eng_tzfm_lpg.c"

static uint32_t g_pass = 0u, g_fail = 0u;

static void check(const char *name, int ok)
{
    if (ok) {
        g_pass++;
    } else {
        g_fail++;
        printf("FAIL: %s\n", name);
    }
}

static void host_init_track(uint32_t ti, const preset_t *pr)
{
    track_t *t = &trk[ti];
    uint32_t i;
    memset(t, 0, sizeof *t);
    memset(test_eng_mem[ti].b, 0, sizeof test_eng_mem[ti].b);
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
    ENG_TZFM_LPG.note_on(t, v);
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
        v->env += mulq16(sus - v->env, ENV_EXP[t->p[P_DEC] & 127]);
        break;
    case 3:
        v->env -= mulq16(v->env, ENV_EXP[t->p[P_REL] & 127]);
        if (v->env < (1 << 12)) {
            v->env = 0;
            v->stage = 0;
            v->active = 0;
        }
        break;
    default:
        v->env = 0;
        break;
    }
    int32_t envq15 = v->env >> 9;
    m->envq15 = envq15;
    m->amp0 = v->env_out;
    m->amp1 = mulq15(envq15, (int32_t)v->vel * 258);
    v->env_out = m->amp1;
    m->pitch16 = clamp(v->pitch_cur, 0, 2047);
    m->inc = pitch_inc((uint32_t)m->pitch16);
    m->fine = v->fine;
    m->cutoff = (envq15 * t->p[P_ED_FLT]) >> 7;
    m->shape = (64 << 8);
}

static void render_f32_poly(track_t *t, uint32_t nv, float *out_l, float *out_r, uint32_t nblocks)
{
    uint32_t b, vi, i;
    for (b = 0u; b < nblocks; b++) {
        float bl[CTL], br[CTL];
        for (i = 0u; i < CTL; i++)
            bl[i] = br[i] = 0.0f;
        for (vi = 0u; vi < nv; vi++) {
            vmod_t m;
            memset(&m, 0, sizeof m);
            host_step_env(t, &t->v[vi], &m);
            if (t->v[vi].active || m.amp0 > 0)
                tzfm_lpg_render_f32(t, &t->v[vi], bl, br, CTL, &m);
        }
        for (i = 0u; i < CTL; i++) {
            out_l[b * CTL + i] = bl[i];
            out_r[b * CTL + i] = br[i];
        }
    }
}

static double calc_rms_lr(const float *l, const float *r, uint32_t nsmp, float *out_pk, int *out_nan, int *out_clip)
{
    double sum_sq = 0.0;
    float pk = 0.0f;
    int nan_c = 0, clip_c = 0;
    uint32_t i;
    for (i = 0u; i < nsmp; i++) {
        float fl = l[i], fr = r[i];
        if (!isfinite(fl) || !isfinite(fr)) {
            nan_c++;
            continue;
        }
        float al = fabsf(fl), ar = fabsf(fr);
        if (al >= 0.98f || ar >= 0.98f)
            clip_c++;
        if (al > pk) pk = al;
        if (ar > pk) pk = ar;
        sum_sq += 0.5 * ((double)fl * (double)fl + (double)fr * (double)fr);
    }
    if (out_pk) *out_pk = pk;
    if (out_nan) *out_nan = nan_c;
    if (out_clip) *out_clip = clip_c;
    return sqrt(sum_sq / (double)nsmp);
}

static void test_metadata_and_memory(void)
{
    printf("=== 1. Metadata & Memory Footprint ===\n");
    printf("  sizeof(tzfm_lpg_vst_t)  = %u B\n", (unsigned)sizeof(tzfm_lpg_vst_t));
    printf("  sizeof(tzfm_lpg_part_t) = %u B (limit %u B, NVOICE=%u)\n",
           (unsigned)sizeof(tzfm_lpg_part_t), (unsigned)ENG_MEM_PART, (unsigned)NVOICE);
    check("sizeof(tzfm_lpg_part_t) <= 34816", sizeof(tzfm_lpg_part_t) <= 34816u);
    check("NVOICE == 32 on host", NVOICE == 32);
    check("ENG_TZFM_LPG name == TZFM-LPG", strcmp(ENG_TZFM_LPG.name, "TZFM-LPG") == 0);
    check("ENG_TZFM_LPG npresets == 24", ENG_TZFM_LPG.npresets == 24u);
    check("Preset 0 is non-INIT", strcmp(TZFM_LPG_PRESETS[0].name, "INIT") != 0 &&
                                  strcmp(TZFM_LPG_PRESETS[0].name, "BUCHLA PLUCK") == 0);
    check("TZFM_LPG_CAT[0] == PLUCK", strcmp(TZFM_LPG_CAT[0], "PLUCK") == 0);
    check("ENG_TZFM_LPG hooks valid", ENG_TZFM_LPG.note_on != NULL && ENG_TZFM_LPG.render != NULL);
}

static void test_dsp_features(void)
{
    enum { NBLK = 1000u, NSMP = NBLK * CTL };
    static float l0[NSMP], r0[NSMP], l1[NSMP], r1[NSMP];
    uint32_t i;

    printf("\n=== 2. West Coast DSP Blocks (TZFM, Wavefolder, Vactrol LPG, Legacy Parity) ===\n");

    /* (a) Linear vs Exponential TZFM vs Pure Carrier */
    preset_t pr = TZFM_LPG_PRESETS[0];
    pr.e[0] = 3; /* 1:1 */
    pr.e[1] = 0; /* no detune */
    pr.e[2] = 0; /* FM=0 */
    pr.e[3] = 0; /* Sine */
    pr.e[4] = 0; /* Fold=0 */
    pr.e[5] = 0;
    pr.e[6] = TZFM_LPG_LPF;
    pr.e[7] = 100;
    pr.env[0] = 0; pr.env[1] = 80; pr.env[2] = 127; pr.env[3] = 40;

    host_init_track(0u, &pr);
    host_start_voice(&trk[0], 0u, 60u, 110u, 1u);
    render_f32_poly(&trk[0], 1u, l0, r0, NBLK);

    pr.e[2] = 56; /* Heavy Linear TZFM (reverses phase through zero) */
    host_init_track(0u, &pr);
    host_start_voice(&trk[0], 0u, 60u, 110u, 2u);
    render_f32_poly(&trk[0], 1u, l1, r1, NBLK);

    double diff_lin = 0.0;
    for (i = 0u; i < NSMP; i++)
        diff_lin += fabs((double)l1[i] - (double)l0[i]);
    check("Linear TZFM alters waveform cleanly", diff_lin > 50.0);

    pr.e[2] = -56; /* Exponential + Linear TZFM */
    host_init_track(0u, &pr);
    host_start_voice(&trk[0], 0u, 60u, 110u, 3u);
    render_f32_poly(&trk[0], 1u, l0, r0, NBLK);
    double diff_exp = 0.0;
    for (i = 0u; i < NSMP; i++)
        diff_exp += fabs((double)l1[i] - (double)l0[i]);
    check("Exp TZFM differs from Linear TZFM", diff_exp > 50.0);

    /* (b) Wavefolder + Asymmetry DC neutrality */
    pr = TZFM_LPG_PRESETS[0];
    pr.e[2] = 0;
    pr.e[4] = 120; /* Max Fold */
    pr.e[5] = 50;  /* Strong Asymmetry */
    pr.e[6] = TZFM_LPG_LPF;
    pr.e[7] = 110;
    pr.env[2] = 127;
    host_init_track(0u, &pr);
    host_start_voice(&trk[0], 0u, 60u, 110u, 4u);
    render_f32_poly(&trk[0], 1u, l0, r0, 1000u);
    double dc_tail = 0.0;
    for (i = 400u * CTL; i < 1000u * CTL; i++)
        dc_tail += (double)l0[i];
    dc_tail /= (double)(600u * CTL);
    check("Wavefolder + Asym has negligible DC (< 0.015)", fabs(dc_tail) < 0.015);

    /* (c) Vactrol LPG PING mode decays naturally even while key held */
    pr = TZFM_LPG_PRESETS[2]; /* BONGOS WC (PING) */
    pr.env[2] = 127; /* hold sustain open to prove vactrol decays independently */
    host_init_track(0u, &pr);
    host_start_voice(&trk[0], 0u, 60u, 110u, 5u);
    static float lping[1400u * CTL], rping[1400u * CTL];
    render_f32_poly(&trk[0], 1u, lping, rping, 1400u);
    double early_rms = calc_rms_lr(lping, rping, 150u * CTL, NULL, NULL, NULL);
    double late_rms  = calc_rms_lr(lping + 1200u * CTL, rping + 1200u * CTL, 200u * CTL, NULL, NULL, NULL);
    printf("  PING mode decay: early_rms=%.4f -> late_rms=%.4f\n", early_rms, late_rms);
    check("PING mode strikes strong and decays naturally", early_rms > 0.12 && late_rms < early_rms * 0.25);

    /* (d) Legacy int32 render wrapper parity with float32 Mid sum */
    pr = TZFM_LPG_PRESETS[4]; /* WEST LEAD */
    host_init_track(0u, &pr);
    host_start_voice(&trk[0], 0u, 64u, 110u, 6u);
    render_f32_poly(&trk[0], 1u, l0, r0, 64u);

    host_init_track(0u, &pr);
    host_start_voice(&trk[0], 0u, 64u, 110u, 6u);
    double max_err = 0.0;
    for (i = 0u; i < 64u; i++) {
        vmod_t m;
        int32_t blk[CTL];
        uint32_t k;
        memset(&m, 0, sizeof m);
        memset(blk, 0, sizeof blk);
        host_step_env(&trk[0], &trk[0].v[0], &m);
        ENG_TZFM_LPG.render(&trk[0], &trk[0].v[0], blk, CTL, &m);
        for (k = 0u; k < CTL; k++) {
            double mid_f = 0.5 * ((double)l0[i * CTL + k] + (double)r0[i * CTL + k]);
            double mid_i = (double)blk[k] / 32768.0;
            double e = fabs(mid_f - mid_i);
            if (e > max_err) max_err = e;
        }
    }
    printf("  Float32 vs Legacy Int32 max mid diff = %.6f\n", max_err);
    check("Legacy int32 render matches float32 mid (< 1 LSB)", max_err < 1e-4);

    /* (e) 32-voice stress + high/low register corner stress */
    pr = TZFM_LPG_PRESETS[16]; /* CYBER PLK */
    pr.mono = 0;
    host_init_track(0u, &pr);
    for (i = 0u; i < NVOICE; i++)
        host_start_voice(&trk[0], i, (uint8_t)(24u + (i * 3u) % 84u), 100u, 100u + i);
    static float l32[64u * CTL], r32[64u * CTL];
    render_f32_poly(&trk[0], NVOICE, l32, r32, 64u);
    int nan32 = 0;
    float pk32 = 0.0f;
    calc_rms_lr(l32, r32, 64u * CTL, &pk32, &nan32, NULL);
    printf("  32-voice simultaneous stress: peak=%.4f, nan=%d\n", pk32, nan32);
    check("32-voice simultaneous finite", nan32 == 0 && pk32 > 0.10f);
}

static void test_all_presets_rms(void)
{
    enum { NBLK = 1378u, NSMP = NBLK * CTL }; /* ~1.0s at 44.1 kHz */
    static float bufl[NSMP], bufr[NSMP];
    uint32_t pi;
    double min_rms = 99.0, max_rms = 0.0, sum_rms = 0.0;
    double c_min = 99.0, c_max = 0.0, c_sum = 0.0;
    float max_pk = 0.0f, c_max_pk = 0.0f;
    int total_nan = 0, total_clip = 0;
    const uint8_t chord[4] = { 48u, 52u, 55u, 59u };

    printf("\n=== 3. All-%u-Preset Single-Note & 4-Note Chord RMS Audit ===\n",
           (unsigned)ENG_TZFM_LPG.npresets);
    printf("%-2s %-11s %-5s | %7s %7s | %7s %7s | %s\n",
           "#", "NAME", "CAT", "1V_RMS", "1V_PK", "4V_RMS", "4V_PK", "STATUS");
    printf("-- ----------- ----- + ------- ------- + ------- ------- + ------\n");

    for (pi = 0u; pi < ENG_TZFM_LPG.npresets; pi++) {
        const preset_t *pr = &TZFM_LPG_PRESETS[pi];
        float pk1 = 0.0f, pk4 = 0.0f;
        int nan1 = 0, clp1 = 0, nan4 = 0, clp4 = 0;
        double rms1, rms4;
        uint32_t k;

        /* Single note (MIDI 60, vel 110) */
        host_init_track(0u, pr);
        host_start_voice(&trk[0], 0u, 60u, 110u, 10u + pi);
        render_f32_poly(&trk[0], 1u, bufl, bufr, NBLK);
        rms1 = calc_rms_lr(bufl, bufr, NSMP, &pk1, &nan1, &clp1);

        /* 4-note chord (Cmaj7, vel 100) */
        host_init_track(0u, pr);
        for (k = 0u; k < 4u; k++)
            host_start_voice(&trk[0], k, chord[k], 100u, 100u + pi * 4u + k);
        render_f32_poly(&trk[0], 4u, bufl, bufr, NBLK);
        rms4 = calc_rms_lr(bufl, bufr, NSMP, &pk4, &nan4, &clp4);

        if (rms1 < min_rms) min_rms = rms1;
        if (rms1 > max_rms) max_rms = rms1;
        sum_rms += rms1;
        if (pk1 > max_pk) max_pk = pk1;

        if (rms4 < c_min) c_min = rms4;
        if (rms4 > c_max) c_max = rms4;
        c_sum += rms4;
        if (pk4 > c_max_pk) c_max_pk = pk4;

        total_nan += nan1 + nan4;
        total_clip += clp1 + clp4;

        int ok = (nan1 == 0 && nan4 == 0 && clp1 == 0 && clp4 == 0 &&
                  pk1 < 0.90f && pk4 < 0.90f && rms1 >= 0.08 && rms4 >= 0.10);
        printf("%2u %-11s %-5s | %7.4f %7.4f | %7.4f %7.4f | %s\n",
               (unsigned)pi, pr->name, TZFM_LPG_CAT[pi],
               rms1, pk1, rms4, pk4, ok ? "PASS" : "CHECK");
        if (!ok)
            g_fail++;
        else
            g_pass++;
    }

    double avg1 = sum_rms / (double)ENG_TZFM_LPG.npresets;
    double avg4 = c_sum / (double)ENG_TZFM_LPG.npresets;
    printf("\nSummary (%u presets):\n", (unsigned)ENG_TZFM_LPG.npresets);
    printf("  1-Voice : min=%.4f avg=%.4f max=%.4f max_peak=%.4f\n", min_rms, avg1, max_rms, max_pk);
    printf("  4-Chord : min=%.4f avg=%.4f max=%.4f max_peak=%.4f\n", c_min, avg4, c_max, c_max_pk);
    printf("  Total NaN=%d, Total Clip=%d\n", total_nan, total_clip);

    check("0 NaN across all presets", total_nan == 0);
    check("0 Clip across all presets", total_clip == 0);
    check("1-Voice avg RMS in [0.10, 0.28]", avg1 >= 0.10 && avg1 <= 0.28);
    check("4-Chord avg RMS in [0.10, 0.28]", avg4 >= 0.10 && avg4 <= 0.28);
    check("1-Voice max peak < 0.90", max_pk < 0.90f);
    check("4-Chord max peak < 0.90", c_max_pk < 0.90f);
}

int main(void)
{
    setvbuf(stdout, NULL, _IONBF, 0);
    test_metadata_and_memory();
    test_dsp_features();
    test_all_presets_rms();
    printf("\nResult: %u passed, %u failed\n", g_pass, g_fail);
    return g_fail ? 1 : 0;
}
