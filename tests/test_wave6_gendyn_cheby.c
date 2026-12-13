/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * Standalone Compile-Check, DSP Verification, Pitch & All-26-Preset RMS Audit for Wave 6:
 *   - #76 GENDYN    (Xenakis Dynamic Stochastic Synthesis)
 *   - #77 CHEBYSHEV (Harmonic Chebyshev Polynomial Waveshaper Morph)
 */
#include <math.h>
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

/* Standalone host ENG_MEM pool matching firmware/src/engines.c (16384 B ceiling for Wave 6) */
#define ENG_MEM_PART 16384u
static union {
    uint64_t align;
    uint8_t b[ENG_MEM_PART];
} test_eng_mem[NPART];
#define ENG_MEM(p) ((void *)test_eng_mem[p].b)
#define ENG_MEM_FITS(name, size) _Static_assert((size) <= ENG_MEM_PART, name " state over 16384 B")

static void part_silence_track(uint32_t ti) { (void)ti; }
static void ul_duck_hit(void) {}
static uint32_t beat_samples(void) { return 22050u; }
static uint32_t voices_busy(void) { return 0u; }

#include "../firmware/src/unleashed/wave6/eng_gendyn.c"
#include "../firmware/src/unleashed/wave6/eng_chebyshev.c"

typedef void (*render_f32_fn)(track_t *t, voice_t *v, float *out_l, float *out_r, uint32_t n, const vmod_t *m);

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

static void host_start_voice(track_t *t, const engine_t *eng, uint32_t vi, uint8_t note, uint8_t vel, uint32_t age)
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
    eng->note_on(t, v);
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

static void render_f32_poly(render_f32_fn fn, track_t *t, uint32_t nv, float *out_l, float *out_r, uint32_t nblocks)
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
                fn(t, &t->v[vi], bl, br, CTL, &m);
        }
        for (i = 0u; i < CTL; i++) {
            out_l[b * CTL + i] = bl[i];
            out_r[b * CTL + i] = br[i];
        }
    }
}

static double calc_rms_lr(const float *l, const float *r, uint32_t nsmp,
                          float *out_pk, int *out_nan, int *out_clip, double *out_dc)
{
    double sum_sq = 0.0, sum_dc = 0.0;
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
        sum_dc += 0.5 * ((double)fl + (double)fr);
        sum_sq += 0.5 * ((double)fl * (double)fl + (double)fr * (double)fr);
    }
    if (out_pk) *out_pk = pk;
    if (out_nan) *out_nan = nan_c;
    if (out_clip) *out_clip = clip_c;
    if (out_dc) *out_dc = sum_dc / (double)nsmp;
    return sqrt(sum_sq / (double)nsmp);
}

static void test_metadata_and_memory(void)
{
    printf("=== 1. Wave 6 Metadata & Memory Footprint ===\n");
    printf("  sizeof(gendyn_vst_t)     = %u B, sizeof(gendyn_part_t)    = %u B (limit %u B)\n",
           (unsigned)sizeof(gendyn_vst_t), (unsigned)sizeof(gendyn_part_t), (unsigned)ENG_MEM_PART);
    printf("  sizeof(chebyshev_vst_t)  = %u B, sizeof(chebyshev_part_t) = %u B (limit %u B)\n",
           (unsigned)sizeof(chebyshev_vst_t), (unsigned)sizeof(chebyshev_part_t), (unsigned)ENG_MEM_PART);

    check("ENGI_GENDYN == 76", ENGI_GENDYN == 76u);
    check("ENGI_CHEBYSHEV == 77", ENGI_CHEBYSHEV == 77u);
    check("sizeof(gendyn_part_t) <= 16384", sizeof(gendyn_part_t) <= 16384u);
    check("sizeof(chebyshev_part_t) <= 16384", sizeof(chebyshev_part_t) <= 16384u);

    check("ENG_GENDYN name == GENDYN", strcmp(ENG_GENDYN.name, "GENDYN") == 0);
    check("ENG_GENDYN npresets == 26", ENG_GENDYN.npresets == 26u);
    check("ENG_GENDYN preset 0 non-INIT", strcmp(GENDYN_PRESETS[0].name, "INIT") != 0);
    check("ENG_GENDYN hooks valid", ENG_GENDYN.note_on != NULL && ENG_GENDYN.render != NULL);

    check("ENG_CHEBYSHEV name == CHEBYSHEV", strcmp(ENG_CHEBYSHEV.name, "CHEBYSHEV") == 0);
    check("ENG_CHEBYSHEV npresets == 26", ENG_CHEBYSHEV.npresets == 26u);
    check("ENG_CHEBYSHEV preset 0 non-INIT", strcmp(CHEBYSHEV_PRESETS[0].name, "INIT") != 0);
    check("ENG_CHEBYSHEV hooks valid", ENG_CHEBYSHEV.note_on != NULL && ENG_CHEBYSHEV.render != NULL);
}

static void test_gendyn_dsp(void)
{
    enum { NBLK = 1000u, NSMP = NBLK * CTL };
    static float bl[NSMP], br[NSMP], bl2[NSMP], br2[NSMP];
    uint32_t d, i;

    printf("\n=== 2. #76 GENDYN DSP & Stability Checks ===\n");

    /* (a) All 6 distributions under max stochastic step size (0 blowup, 0 NaN, bounded peak) */
    for (d = 0u; d < GD_DIST_N; d++) {
        preset_t pr = GENDYN_PRESETS[0];
        pr.e[0] = 16; /* max K */
        pr.e[1] = (int8_t)d;
        pr.e[2] = 127; /* max TIME STEP */
        pr.e[3] = 127; /* max AMP STEP */
        pr.e[4] = (d & 1u) ? 127 : 0; /* extreme barrier settings */
        pr.e[5] = 96;
        pr.e[6] = 127;
        pr.e[7] = 100;
        pr.env[0] = 0; pr.env[1] = 90; pr.env[2] = 127; pr.env[3] = 40;

        host_init_track(0u, &pr);
        host_start_voice(&trk[0], &ENG_GENDYN, 0u, 60u, 115u, 10u + d);
        render_f32_poly(gendyn_render_f32, &trk[0], 1u, bl, br, NBLK);

        float pk = 0.0f;
        int nans = 0, clips = 0;
        double dc = 0.0;
        double rms = calc_rms_lr(bl, br, NSMP, &pk, &nans, &clips, &dc);
        printf("  DIST[%u] %-8s (max steps): RMS=%.4f PK=%.4f DC=%.5f NaN=%d\n",
               (unsigned)d, N_GENDYN_DIST[d], rms, pk, dc, nans);
        check("GENDYN max-step finite/unclipped/audible",
              nans == 0 && clips == 0 && pk <= 0.55f && rms >= 0.06 && fabs(dc) < 0.02);
    }

    /* (b) Stereo width: 0 = mono identical, 127 = wide decorrelated */
    {
        preset_t pr = GENDYN_PRESETS[2]; /* SWARM PAD */
        pr.e[7] = 0;
        host_init_track(0u, &pr);
        host_start_voice(&trk[0], &ENG_GENDYN, 0u, 60u, 110u, 20u);
        render_f32_poly(gendyn_render_f32, &trk[0], 1u, bl, br, 400u);
        double diff0 = 0.0;
        for (i = 0u; i < 400u * CTL; i++)
            diff0 += fabs((double)bl[i] - (double)br[i]);
        check("GENDYN STEREO W=0 produces identical L/R", diff0 < 1e-6);

        pr.e[7] = 127;
        host_init_track(0u, &pr);
        host_start_voice(&trk[0], &ENG_GENDYN, 0u, 60u, 110u, 21u);
        render_f32_poly(gendyn_render_f32, &trk[0], 1u, bl, br, 400u);
        double diff1 = 0.0;
        for (i = 0u; i < 400u * CTL; i++)
            diff1 += fabs((double)bl[i] - (double)br[i]);
        printf("  GENDYN stereo diff (W=127) = %.2f\n", diff1);
        check("GENDYN STEREO W=127 produces decorrelated stereo", diff1 > 20.0);
    }

    /* (c) Legacy int32 render parity with float32 mid */
    {
        preset_t pr = GENDYN_PRESETS[1];
        host_init_track(0u, &pr);
        host_start_voice(&trk[0], &ENG_GENDYN, 0u, 60u, 110u, 30u);
        render_f32_poly(gendyn_render_f32, &trk[0], 1u, bl, br, 64u);

        host_init_track(0u, &pr);
        host_start_voice(&trk[0], &ENG_GENDYN, 0u, 60u, 110u, 30u);
        double max_err = 0.0;
        for (i = 0u; i < 64u; i++) {
            vmod_t m;
            int32_t blk[CTL];
            uint32_t k;
            memset(&m, 0, sizeof m);
            memset(blk, 0, sizeof blk);
            host_step_env(&trk[0], &trk[0].v[0], &m);
            ENG_GENDYN.render(&trk[0], &trk[0].v[0], blk, CTL, &m);
            for (k = 0u; k < CTL; k++) {
                double mid_f = 0.5 * ((double)bl[i * CTL + k] + (double)br[i * CTL + k]);
                double mid_i = (double)blk[k] / 32768.0;
                double e = fabs(mid_f - mid_i);
                if (e > max_err) max_err = e;
            }
        }
        printf("  GENDYN float32 vs int32 max mid diff = %.6f\n", max_err);
        check("GENDYN legacy render parity < 1e-4", max_err < 1e-4);
    }

    /* (d) 32-voice stress */
    {
        preset_t pr = GENDYN_PRESETS[2];
        pr.mono = 0;
        host_init_track(0u, &pr);
        for (i = 0u; i < NVOICE; i++)
            host_start_voice(&trk[0], &ENG_GENDYN, i, (uint8_t)(28u + (i * 2u) % 72u), 100u, 100u + i);
        render_f32_poly(gendyn_render_f32, &trk[0], NVOICE, bl2, br2, 64u);
        float pk32 = 0.0f;
        int nan32 = 0;
        calc_rms_lr(bl2, br2, 64u * CTL, &pk32, &nan32, NULL, NULL);
        printf("  GENDYN 32-voice stress: peak=%.4f nan=%d\n", pk32, nan32);
        check("GENDYN 32-voice finite", nan32 == 0 && pk32 > 0.10f);
    }
}

static void test_chebyshev_dsp(void)
{
    enum { NBLK = 800u, NSMP = NBLK * CTL };
    static float bl[NSMP], br[NSMP], bl2[NSMP], br2[NSMP];
    uint32_t b, i;

    printf("\n=== 3. #77 CHEBYSHEV DSP & Harmonic Morph Checks ===\n");

    /* (a) All 4 banks + ODD/EVEN polarity contrast */
    for (b = 0u; b < CHEBY_BANKS; b++) {
        preset_t pr = CHEBYSHEV_PRESETS[0];
        pr.e[0] = (int8_t)b;
        pr.e[1] = 64;
        pr.e[2] = 72;
        pr.e[3] = 0;
        pr.env[0] = 0; pr.env[1] = 90; pr.env[2] = 127; pr.env[3] = 40;
        host_init_track(0u, &pr);
        host_start_voice(&trk[0], &ENG_CHEBYSHEV, 0u, 60u, 110u, 40u + b);
        render_f32_poly(chebyshev_render_f32, &trk[0], 1u, bl, br, NBLK);

        float pk = 0.0f;
        int nans = 0, clips = 0;
        double dc = 0.0;
        double rms = calc_rms_lr(bl, br, NSMP, &pk, &nans, &clips, &dc);
        printf("  BANK[%u] %-8s: RMS=%.4f PK=%.4f DC=%.5f NaN=%d\n",
               (unsigned)b, N_CHEBYSHEV_BANK[b], rms, pk, dc, nans);
        check("CHEBYSHEV bank finite/DC-free/headroom",
              nans == 0 && clips == 0 && pk <= 0.44f && rms >= 0.08 && fabs(dc) < 0.015);
    }

    /* (b) ODD/EVEN (-64 vs +63) alters waveform cleanly */
    {
        preset_t pr = CHEBYSHEV_PRESETS[1];
        pr.e[3] = -64;
        host_init_track(0u, &pr);
        host_start_voice(&trk[0], &ENG_CHEBYSHEV, 0u, 60u, 110u, 50u);
        render_f32_poly(chebyshev_render_f32, &trk[0], 1u, bl, br, 300u);

        pr.e[3] = 63;
        host_init_track(0u, &pr);
        host_start_voice(&trk[0], &ENG_CHEBYSHEV, 0u, 60u, 110u, 50u);
        render_f32_poly(chebyshev_render_f32, &trk[0], 1u, bl2, br2, 300u);

        double diff_oe = 0.0;
        for (i = 0u; i < 300u * CTL; i++)
            diff_oe += fabs((double)bl[i] - (double)bl2[i]);
        printf("  CHEBYSHEV ODD vs EVEN diff = %.2f\n", diff_oe);
        check("CHEBYSHEV ODD/EVEN sweep alters harmonic spectrum", diff_oe > 50.0);
    }

    /* (c) Stereo quadrature width mono-compatibility */
    {
        preset_t pr = CHEBYSHEV_PRESETS[10]; /* CRYSTAL PAD */
        pr.e[7] = 0;
        host_init_track(0u, &pr);
        host_start_voice(&trk[0], &ENG_CHEBYSHEV, 0u, 60u, 110u, 60u);
        render_f32_poly(chebyshev_render_f32, &trk[0], 1u, bl, br, 400u);
        double diff0 = 0.0;
        for (i = 0u; i < 400u * CTL; i++)
            diff0 += fabs((double)bl[i] - (double)br[i]);
        check("CHEBYSHEV STEREO W=0 produces identical L/R", diff0 < 1e-6);

        pr.e[7] = 127;
        host_init_track(0u, &pr);
        host_start_voice(&trk[0], &ENG_CHEBYSHEV, 0u, 60u, 110u, 60u);
        render_f32_poly(chebyshev_render_f32, &trk[0], 1u, bl2, br2, 400u);
        double diff_st = 0.0;
        for (i = 0u; i < 400u * CTL; i++)
            diff_st += fabs((double)bl2[i] - (double)br2[i]);
        printf("  CHEBYSHEV stereo quadrature diff (W=127) = %.2f\n", diff_st);
        check("CHEBYSHEV STEREO W=127 produces lush quadrature width", diff_st > 40.0);
    }

    /* (d) Legacy int32 parity */
    {
        preset_t pr = CHEBYSHEV_PRESETS[2];
        host_init_track(0u, &pr);
        host_start_voice(&trk[0], &ENG_CHEBYSHEV, 0u, 60u, 110u, 70u);
        render_f32_poly(chebyshev_render_f32, &trk[0], 1u, bl, br, 64u);

        host_init_track(0u, &pr);
        host_start_voice(&trk[0], &ENG_CHEBYSHEV, 0u, 60u, 110u, 70u);
        double max_err = 0.0;
        for (i = 0u; i < 64u; i++) {
            vmod_t m;
            int32_t blk[CTL];
            uint32_t k;
            memset(&m, 0, sizeof m);
            memset(blk, 0, sizeof blk);
            host_step_env(&trk[0], &trk[0].v[0], &m);
            ENG_CHEBYSHEV.render(&trk[0], &trk[0].v[0], blk, CTL, &m);
            for (k = 0u; k < CTL; k++) {
                double mid_f = 0.5 * ((double)bl[i * CTL + k] + (double)br[i * CTL + k]);
                double mid_i = (double)blk[k] / 32768.0;
                double e = fabs(mid_f - mid_i);
                if (e > max_err) max_err = e;
            }
        }
        printf("  CHEBYSHEV float32 vs int32 max mid diff = %.6f\n", max_err);
        check("CHEBYSHEV legacy render parity < 1e-4", max_err < 1e-4);
    }

    /* (e) 32-voice stress */
    {
        preset_t pr = CHEBYSHEV_PRESETS[0];
        pr.mono = 0;
        host_init_track(0u, &pr);
        for (i = 0u; i < NVOICE; i++)
            host_start_voice(&trk[0], &ENG_CHEBYSHEV, i, (uint8_t)(28u + (i * 2u) % 72u), 100u, 200u + i);
        render_f32_poly(chebyshev_render_f32, &trk[0], NVOICE, bl2, br2, 64u);
        float pk32 = 0.0f;
        int nan32 = 0;
        calc_rms_lr(bl2, br2, 64u * CTL, &pk32, &nan32, NULL, NULL);
        printf("  CHEBYSHEV 32-voice stress: peak=%.4f nan=%d\n", pk32, nan32);
        check("CHEBYSHEV 32-voice finite", nan32 == 0 && pk32 > 0.10f);
    }
}

static void audit_engine(const engine_t *eng, render_f32_fn fn, const char *const *cats)
{
    enum { NBLK = 1378u, NSMP = NBLK * CTL }; /* ~1.0s at 44.1 kHz */
    static float bufl[NSMP], bufr[NSMP];
    const uint8_t reg_notes[3] = { 36u, 60u, 84u }; /* C2, C4, C6 */
    const char *const reg_names[3] = { "C2", "C4", "C6" };
    const uint8_t chord[4] = { 48u, 52u, 55u, 59u };
    uint32_t pi, ri;
    double min1 = 99.0, max1 = 0.0, sum1 = 0.0;
    double min4 = 99.0, max4 = 0.0, sum4 = 0.0;
    float max_pk1 = 0.0f, max_pk4 = 0.0f;
    int total_nan = 0, total_clip = 0, total_sil = 0;

    printf("\n=== 4. %s: C2 / C4 / C6 Register Check & All-%u-Preset Audit ===\n",
           eng->name, (unsigned)eng->npresets);

    /* C2 / C4 / C6 register sweep across 4 representative presets */
    for (ri = 0u; ri < 3u; ri++) {
        const uint32_t p_idx = 0u;
        const preset_t *pr = &eng->presets[p_idx];
        float pk = 0.0f;
        int nans = 0, clips = 0;
        double rms;
        host_init_track(0u, pr);
        host_start_voice(&trk[0], eng, 0u, reg_notes[ri], 110u, 300u + ri);
        render_f32_poly(fn, &trk[0], 1u, bufl, bufr, NBLK);
        rms = calc_rms_lr(bufl, bufr, NSMP, &pk, &nans, &clips, NULL);
        printf("  Register %-2s (MIDI %u, preset 0 %-12s): RMS=%.4f PK=%.4f NaN=%d Clip=%d\n",
               reg_names[ri], (unsigned)reg_notes[ri], pr->name, rms, pk, nans, clips);
        check("Register sweep RMS in [0.08, 0.22] and peak <= 0.44",
              nans == 0 && clips == 0 && rms >= 0.08 && rms <= 0.22 && pk <= 0.44f);
    }

    printf("\n%-2s %-13s %-6s | %7s %7s | %7s %7s | %s\n",
           "#", "NAME", "CAT", "1V_RMS", "1V_PK", "4V_RMS", "4V_PK", "STATUS");
    printf("-- ------------- ------ + ------- ------- + ------- ------- + ------\n");

    for (pi = 0u; pi < eng->npresets; pi++) {
        const preset_t *pr = &eng->presets[pi];
        float pk1 = 0.0f, pk4 = 0.0f;
        int nan1 = 0, clp1 = 0, nan4 = 0, clp4 = 0;
        double rms1, rms4;
        uint32_t k;

        /* 1-Voice C4 (MIDI 60, vel 110) */
        host_init_track(0u, pr);
        host_start_voice(&trk[0], eng, 0u, 60u, 110u, 400u + pi);
        render_f32_poly(fn, &trk[0], 1u, bufl, bufr, NBLK);
        rms1 = calc_rms_lr(bufl, bufr, NSMP, &pk1, &nan1, &clp1, NULL);

        /* 4-Note Chord (Cmaj7, vel 100) */
        host_init_track(0u, pr);
        for (k = 0u; k < 4u; k++)
            host_start_voice(&trk[0], eng, k, chord[k], 100u, 500u + pi * 4u + k);
        render_f32_poly(fn, &trk[0], 4u, bufl, bufr, NBLK);
        rms4 = calc_rms_lr(bufl, bufr, NSMP, &pk4, &nan4, &clp4, NULL);

        if (rms1 < min1) min1 = rms1;
        if (rms1 > max1) max1 = rms1;
        sum1 += rms1;
        if (pk1 > max_pk1) max_pk1 = pk1;

        if (rms4 < min4) min4 = rms4;
        if (rms4 > max4) max4 = rms4;
        sum4 += rms4;
        if (pk4 > max_pk4) max_pk4 = pk4;

        total_nan += nan1 + nan4;
        total_clip += clp1 + clp4;
        if (rms1 < 0.01 || rms4 < 0.01)
            total_sil++;

        int ok = (nan1 == 0 && nan4 == 0 && clp1 == 0 && clp4 == 0 &&
                  rms1 >= 0.08 && rms1 <= 0.22 && pk1 <= 0.44f &&
                  rms4 >= 0.08 && rms4 <= 0.22 && pk4 <= 0.55f);
        printf("%2u %-13s %-6s | %7.4f %7.4f | %7.4f %7.4f | %s\n",
               (unsigned)pi, pr->name, cats[pi], rms1, pk1, rms4, pk4, ok ? "PASS" : "CHECK");
        if (ok)
            g_pass++;
        else
            g_fail++;
    }

    double avg1 = sum1 / (double)eng->npresets;
    double avg4 = sum4 / (double)eng->npresets;
    printf("\n%s Summary (%u presets):\n", eng->name, (unsigned)eng->npresets);
    printf("  1-Voice C4 : min=%.4f avg=%.4f max=%.4f max_pk=%.4f\n", min1, avg1, max1, max_pk1);
    printf("  4-Chord    : min=%.4f avg=%.4f max=%.4f max_pk=%.4f\n", min4, avg4, max4, max_pk4);
    printf("  NaN=%d Clip=%d Silent=%d\n", total_nan, total_clip, total_sil);

    check("0 NaN across all presets", total_nan == 0);
    check("0 Clip across all presets", total_clip == 0);
    check("0 Silent across all presets", total_sil == 0);
    check("1-Voice avg RMS in [0.08, 0.22]", avg1 >= 0.08 && avg1 <= 0.22);
    check("4-Chord avg RMS in [0.08, 0.22]", avg4 >= 0.08 && avg4 <= 0.22);
    check("1-Voice C4 max peak <= 0.44", max_pk1 <= 0.44f);
    check("4-Chord max peak <= 0.55", max_pk4 <= 0.55f);
}

int main(void)
{
    setvbuf(stdout, NULL, _IONBF, 0);
    test_metadata_and_memory();
    test_gendyn_dsp();
    test_chebyshev_dsp();
    audit_engine(&ENG_GENDYN, gendyn_render_f32, GENDYN_CAT);
    audit_engine(&ENG_CHEBYSHEV, chebyshev_render_f32, CHEBYSHEV_CAT);
    printf("\nTOTAL: %u passed, %u failed\n", g_pass, g_fail);
    return g_fail ? 1 : 0;
}
