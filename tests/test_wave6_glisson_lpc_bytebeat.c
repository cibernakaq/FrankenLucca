/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * Standalone Compile-Check, DSP Verification & RMS Audit for Final Wave 6 Engines:
 *   - #78 GLISSON  (Curtis Roads Glissando Microsound Swarm)
 *   - #79 LPC-BEND (10-Pole Lattice LPC Speech & Circuit-Bend)
 *   - #80 BYTEBEAT (Pitch-Tracked Anti-Aliased Algorithmic Bytebeat)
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

#include "../firmware/src/unleashed/wave6/eng_glisson.c"
#include "../firmware/src/unleashed/wave6/eng_lpc_bend.c"
#include "../firmware/src/unleashed/wave6/eng_bytebeat.c"

typedef void (*render_f32_fn)(track_t *t, voice_t *v, float *out_l, float *out_r, uint32_t n, const vmod_t *m);

static uint32_t g_pass = 0u, g_fail = 0u;

static void check(const char *name, int ok)
{
    if (ok) {
        g_pass++;
    } else {
        g_fail++;
        printf("  [FAIL] %s\n", name);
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

static void host_start_voice(const engine_t *eng, track_t *t, uint32_t vi, uint8_t note, uint8_t vel, uint32_t age)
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
        sum_sq += 0.5 * ((double)fl * (double)fl + (double)fr * (double)fr);
        sum_dc += 0.5 * ((double)fl + (double)fr);
    }
    if (out_pk) *out_pk = pk;
    if (out_nan) *out_nan = nan_c;
    if (out_clip) *out_clip = clip_c;
    if (out_dc) *out_dc = sum_dc / (double)nsmp;
    return sqrt(sum_sq / (double)nsmp);
}

static void check_legacy_parity(const char *label, const engine_t *eng, render_f32_fn fn, const preset_t *pr)
{
    enum { NBLK = 64u, NSMP = NBLK * CTL };
    float l0[NSMP], r0[NSMP];
    uint32_t i, k;

    host_init_track(0u, pr);
    host_start_voice(eng, &trk[0], 0u, 64u, 110u, 10u);
    render_f32_poly(fn, &trk[0], 1u, l0, r0, NBLK);

    host_init_track(0u, pr);
    host_start_voice(eng, &trk[0], 0u, 64u, 110u, 10u);
    double max_err = 0.0;
    for (i = 0u; i < NBLK; i++) {
        vmod_t m;
        int32_t blk[CTL];
        memset(&m, 0, sizeof m);
        memset(blk, 0, sizeof blk);
        host_step_env(&trk[0], &trk[0].v[0], &m);
        eng->render(&trk[0], &trk[0].v[0], blk, CTL, &m);
        for (k = 0u; k < CTL; k++) {
            double mid_f = 0.5 * ((double)l0[i * CTL + k] + (double)r0[i * CTL + k]);
            double mid_i = (double)blk[k] / 32768.0;
            double e = fabs(mid_f - mid_i);
            if (e > max_err) max_err = e;
        }
    }
    printf("  %-10s legacy int32 parity max mid diff = %.6f\n", label, max_err);
    check("Legacy int32 render matches float32 mid (< 1e-4)", max_err < 1e-4);
}

static void test_metadata_and_memory(void)
{
    printf("=== 1. Metadata & Memory Footprint ===\n");
    printf("  #78 GLISSON : part=%u B (vst=%u B, poly=%u, presets=%u)\n",
           (unsigned)sizeof(glisson_part_t), (unsigned)sizeof(glisson_vst_t),
           (unsigned)ENG_GLISSON.poly, (unsigned)ENG_GLISSON.npresets);
    printf("  #79 LPC-BEND: part=%u B (vst=%u B, poly=%u, presets=%u)\n",
           (unsigned)sizeof(lpc_bend_part_t), (unsigned)sizeof(lpc_bend_vst_t),
           (unsigned)ENG_LPC_BEND.poly, (unsigned)ENG_LPC_BEND.npresets);
    printf("  #80 BYTEBEAT: part=%u B (vst=%u B, poly=%u, presets=%u)\n",
           (unsigned)sizeof(bytebeat_part_t), (unsigned)sizeof(bytebeat_vst_t),
           (unsigned)ENG_BYTEBEAT.poly, (unsigned)ENG_BYTEBEAT.npresets);

    check("GLISSON state <= 16384 B", sizeof(glisson_part_t) <= 16384u);
    check("LPC-BEND state <= 16384 B", sizeof(lpc_bend_part_t) <= 16384u);
    check("BYTEBEAT state <= 16384 B", sizeof(bytebeat_part_t) <= 16384u);
    check("ENG_GLISSON metadata valid (26 presets, no INIT)",
          strcmp(ENG_GLISSON.name, "GLISSON") == 0 && ENG_GLISSON.npresets == 26u &&
          strcmp(GLISSON_PRESETS[0].name, "INIT") != 0 && ENG_GLISSON.note_on && ENG_GLISSON.render);
    check("ENG_LPC_BEND metadata valid (30 presets, no INIT)",
          strcmp(ENG_LPC_BEND.name, "LPC-BEND") == 0 && ENG_LPC_BEND.npresets == 30u &&
          strcmp(LPC_BEND_PRESETS[0].name, "INIT") != 0 && ENG_LPC_BEND.note_on && ENG_LPC_BEND.render);
    check("ENG_BYTEBEAT metadata valid (26 presets, no INIT)",
          strcmp(ENG_BYTEBEAT.name, "BYTEBEAT") == 0 && ENG_BYTEBEAT.npresets == 26u &&
          strcmp(BYTEBEAT_PRESETS[0].name, "INIT") != 0 && ENG_BYTEBEAT.note_on && ENG_BYTEBEAT.render);

    uint32_t i;
    for (i = 0u; i < 26u; i++) {
        check("GLISSON preset non-INIT", strcmp(GLISSON_PRESETS[i].name, "INIT") != 0);
        check("BYTEBEAT preset non-INIT", strcmp(BYTEBEAT_PRESETS[i].name, "INIT") != 0);
    }
    for (i = 0u; i < ENG_LPC_BEND.npresets; i++) {
        check("LPC-BEND preset non-INIT", strcmp(LPC_BEND_PRESETS[i].name, "INIT") != 0);
    }
}

static void test_dsp_features(void)
{
    enum { NBLK = 900u, NSMP = NBLK * CTL };
    static float l0[NSMP], r0[NSMP], l1[NSMP], r1[NSMP];
    uint32_t i;

    printf("\n=== 2. Targeted DSP Verification & Corner Stress ===\n");

    /* #78 GLISSON: Legacy parity, Stereo width, Freeze sustain, 16-voice poly */
    check_legacy_parity("GLISSON", &ENG_GLISSON, glisson_render_f32, &GLISSON_PRESETS[0]);

    preset_t gp = GLISSON_PRESETS[0];
    gp.e[6] = 110; /* FREEZE ON */
    gp.e[7] = 127; /* Full STEREO */
    gp.env[0] = 0; gp.env[2] = 127;
    host_init_track(0u, &gp);
    host_start_voice(&ENG_GLISSON, &trk[0], 0u, 60u, 110u, 1u);
    render_f32_poly(glisson_render_f32, &trk[0], 1u, l0, r0, NBLK);
    double st_diff = 0.0;
    for (i = 0u; i < NSMP; i++)
        st_diff += fabs((double)l0[i] - (double)r0[i]);
    double frz_rms = calc_rms_lr(l0 + 400u * CTL, r0 + 400u * CTL, 500u * CTL, NULL, NULL, NULL, NULL);
    printf("  GLISSON FREEZE+STEREO: tail_rms=%.4f, st_diff=%.2f\n", frz_rms, st_diff);
    check("GLISSON FREEZE sustains & STEREO widens", frz_rms > 0.06 && st_diff > 10.0);

    /* 16-voice stress */
    gp = GLISSON_PRESETS[2];
    gp.mono = 0;
    host_init_track(0u, &gp);
    for (i = 0u; i < GLISSON_POLY; i++)
        host_start_voice(&ENG_GLISSON, &trk[0], i, (uint8_t)(36u + i * 3u), 100u, 10u + i);
    render_f32_poly(glisson_render_f32, &trk[0], GLISSON_POLY, l0, r0, 128u);
    int nan_g = 0; float pk_g = 0.0f;
    calc_rms_lr(l0, r0, 128u * CTL, &pk_g, &nan_g, NULL, NULL);
    printf("  GLISSON 16-voice stress: pk=%.4f, nan=%d\n", pk_g, nan_g);
    check("GLISSON 16-voice stress finite", nan_g == 0 && pk_g > 0.08f);

    /* #79 LPC-BEND: Legacy parity, extreme BEND=127 + BITGLITCH=127 pole stability, 32-voice stress */
    check_legacy_parity("LPC-BEND", &ENG_LPC_BEND, lpc_bend_render_f32, &LPC_BEND_PRESETS[0]);

    preset_t lp = LPC_BEND_PRESETS[2]; /* CIRCT BEND */
    lp.e[2] = 127; /* Max BEND */
    lp.e[3] = 63;  /* Max +FORMANT */
    lp.e[6] = 127; /* Max BITGLITCH */
    lp.env[0] = 0; lp.env[2] = 127;
    host_init_track(0u, &lp);
    host_start_voice(&ENG_LPC_BEND, &trk[0], 0u, 60u, 127u, 2u);
    render_f32_poly(lpc_bend_render_f32, &trk[0], 1u, l0, r0, NBLK);
    int nan_l = 0, clp_l = 0; float pk_l = 0.0f;
    double rms_l = calc_rms_lr(l0, r0, NSMP, &pk_l, &nan_l, &clp_l, NULL);
    printf("  LPC-BEND max bend stress (+FRM, BEND=127, GLITCH=127): rms=%.4f pk=%.4f nan=%d clip=%d\n",
           rms_l, pk_l, nan_l, clp_l);
    check("LPC-BEND extreme circuit-bend stable (0 NaN, peak<=0.55)",
          nan_l == 0 && clp_l == 0 && pk_l <= 0.55f && rms_l > 0.05);

    lp.e[3] = -64; /* Min -FORMANT */
    host_init_track(0u, &lp);
    host_start_voice(&ENG_LPC_BEND, &trk[0], 0u, 36u, 127u, 3u);
    render_f32_poly(lpc_bend_render_f32, &trk[0], 1u, l1, r1, NBLK);
    int nan_l2 = 0; float pk_l2 = 0.0f;
    double rms_l2 = calc_rms_lr(l1, r1, NSMP, &pk_l2, &nan_l2, NULL, NULL);
    check("LPC-BEND C2 min-formant bend stable", nan_l2 == 0 && pk_l2 <= 0.55f && rms_l2 > 0.05);

    /* #80 BYTEBEAT: Legacy parity, all 16 formulas + BITMASK=127 non-silent & bounded */
    check_legacy_parity("BYTEBEAT", &ENG_BYTEBEAT, bytebeat_render_f32, &BYTEBEAT_PRESETS[0]);

    uint32_t fi;
    int bb_all_ok = 1;
    for (fi = 0u; fi < BYTEBEAT_FORMULA_N; fi++) {
        preset_t bp = BYTEBEAT_PRESETS[0];
        bp.e[0] = (int8_t)fi;
        bp.e[2] = 96; /* Heavy BITMASK glitch */
        bp.env[0] = 0; bp.env[2] = 127;
        host_init_track(0u, &bp);
        host_start_voice(&ENG_BYTEBEAT, &trk[0], 0u, 60u, 110u, 20u + fi);
        render_f32_poly(bytebeat_render_f32, &trk[0], 1u, l0, r0, 500u);
        int nan_b = 0, clp_b = 0; float pk_b = 0.0f;
        double rms_b = calc_rms_lr(l0, r0, 500u * CTL, &pk_b, &nan_b, &clp_b, NULL);
        if (nan_b != 0 || clp_b != 0 || pk_b > 0.55f || rms_b < 0.04) {
            printf("    Formula %2u (%s) fail: rms=%.4f pk=%.4f nan=%d\n",
                   fi, N_BYTEBEAT_FORMULA[fi], rms_b, pk_b, nan_b);
            bb_all_ok = 0;
        }
    }
    check("BYTEBEAT all 16 formulas non-silent & bounded with BITMASK=96", bb_all_ok);
}

static void audit_engine_presets(const char *title, const engine_t *eng, render_f32_fn fn,
                                 const preset_t *presets, const char *const *cats)
{
    enum { NBLK = 1378u, NSMP = NBLK * CTL }; /* ~1.0s at 44.1 kHz */
    static float bufl[NSMP], bufr[NSMP];
    const uint8_t chord[4] = { 48u, 52u, 55u, 59u };
    uint32_t pi, k;

    double min_rms = 99.0, max_rms = 0.0, sum_rms = 0.0;
    double c_min = 99.0, c_max = 0.0, c_sum = 0.0;
    float max_pk = 0.0f;
    int total_nan = 0, total_clip = 0, total_silent = 0;
    uint32_t count_samples = 0u;

    printf("\n=== %s: All-%u-Preset C2 / C4 / C6 + 4-Note Chord Audit ===\n",
           title, (unsigned)eng->npresets);
    printf("%-2s %-11s %-5s | %7s %7s | %7s %7s | %7s %7s | %7s %7s | %s\n",
           "#", "NAME", "CAT", "C2_RMS", "C2_PK", "C4_RMS", "C4_PK", "C6_RMS", "C6_PK", "4V_RMS", "4V_PK", "STATUS");
    printf("-- ----------- ----- + ------- ------- + ------- ------- + ------- ------- + ------- ------- + ------\n");

    for (pi = 0u; pi < eng->npresets; pi++) {
        const preset_t *pr = &presets[pi];
        const uint8_t notes[3] = { 36u, 60u, 84u }; /* C2, C4, C6 */
        double rms_n[3], rms4;
        float pk_n[3], pk4 = 0.0f;
        int nan_sum = 0, clp_sum = 0;

        for (k = 0u; k < 3u; k++) {
            int n_nan = 0, n_clp = 0;
            host_init_track(0u, pr);
            host_start_voice(eng, &trk[0], 0u, notes[k], 110u, 100u + pi * 8u + k);
            render_f32_poly(fn, &trk[0], 1u, bufl, bufr, NBLK);
            rms_n[k] = calc_rms_lr(bufl, bufr, NSMP, &pk_n[k], &n_nan, &n_clp, NULL);
            nan_sum += n_nan;
            clp_sum += n_clp;

            if (rms_n[k] < min_rms) min_rms = rms_n[k];
            if (rms_n[k] > max_rms) max_rms = rms_n[k];
            sum_rms += rms_n[k];
            count_samples++;
            if (pk_n[k] > max_pk) max_pk = pk_n[k];
            if (rms_n[k] < 0.04) total_silent++;
        }

        /* 4-note chord (Cmaj7, vel 100) */
        {
            int n_nan = 0, n_clp = 0;
            host_init_track(0u, pr);
            for (k = 0u; k < 4u; k++)
                host_start_voice(eng, &trk[0], k, chord[k], 100u, 400u + pi * 4u + k);
            render_f32_poly(fn, &trk[0], 4u, bufl, bufr, NBLK);
            rms4 = calc_rms_lr(bufl, bufr, NSMP, &pk4, &n_nan, &n_clp, NULL);
            nan_sum += n_nan;
            clp_sum += n_clp;

            if (rms4 < c_min) c_min = rms4;
            if (rms4 > c_max) c_max = rms4;
            c_sum += rms4;
            if (pk4 > max_pk) max_pk = pk4;
            if (rms4 < 0.06) total_silent++;
        }

        total_nan += nan_sum;
        total_clip += clp_sum;

        int ok = (nan_sum == 0 && clp_sum == 0 &&
                  pk_n[0] <= 0.55f && pk_n[1] <= 0.55f && pk_n[2] <= 0.55f && pk4 <= 0.55f &&
                  rms_n[0] >= 0.06 && rms_n[0] <= 0.25 &&
                  rms_n[1] >= 0.06 && rms_n[1] <= 0.25 &&
                  rms_n[2] >= 0.06 && rms_n[2] <= 0.25 &&
                  rms4 >= 0.08 && rms4 <= 0.28);

        printf("%2u %-11s %-5s | %7.4f %7.4f | %7.4f %7.4f | %7.4f %7.4f | %7.4f %7.4f | %s\n",
               (unsigned)pi, pr->name, cats[pi],
               rms_n[0], pk_n[0], rms_n[1], pk_n[1], rms_n[2], pk_n[2],
               rms4, pk4, ok ? "PASS" : "CHECK");
        if (ok) g_pass++; else g_fail++;
    }

    double avg1 = sum_rms / (double)count_samples;
    double avg4 = c_sum / (double)eng->npresets;
    printf("\nSummary (%s, %u presets):\n", title, (unsigned)eng->npresets);
    printf("  1V (C2/C4/C6) : min=%.4f avg=%.4f max=%.4f\n", min_rms, avg1, max_rms);
    printf("  4-Note Chord  : min=%.4f avg=%.4f max=%.4f\n", c_min, avg4, c_max);
    printf("  Global Peak   : %.4f (limit <= 0.5500)\n", max_pk);
    printf("  Total NaN=%d, Total Clip=%d, Total Silent=%d\n", total_nan, total_clip, total_silent);

    check("0 NaN across all presets & registers", total_nan == 0);
    check("0 Clip across all presets & registers", total_clip == 0);
    check("0 Silent across all presets & registers", total_silent == 0);
    check("Global peak <= 0.55", max_pk <= 0.55f);
    check("1V avg RMS in [0.08, 0.22]", avg1 >= 0.08 && avg1 <= 0.22);
    check("4-Chord avg RMS in [0.08, 0.22]", avg4 >= 0.08 && avg4 <= 0.22);
}

int main(void)
{
    setvbuf(stdout, NULL, _IONBF, 0);
    test_metadata_and_memory();
    test_dsp_features();
    audit_engine_presets("#78 GLISSON",  &ENG_GLISSON,  glisson_render_f32,  GLISSON_PRESETS,  GLISSON_CAT);
    audit_engine_presets("#79 LPC-BEND", &ENG_LPC_BEND, lpc_bend_render_f32, LPC_BEND_PRESETS, LPC_BEND_CAT);
    audit_engine_presets("#80 BYTEBEAT", &ENG_BYTEBEAT, bytebeat_render_f32, BYTEBEAT_PRESETS, BYTEBEAT_CAT);

    printf("\n============================================================\n");
    printf("Wave 6 Final Verification Result: %u passed, %u failed\n", g_pass, g_fail);
    return g_fail ? 1 : 0;
}
