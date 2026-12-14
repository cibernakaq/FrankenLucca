/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * Standalone Compile-Check, DSP Verification & RMS Audit for Wave 7 Frontier Engines:
 *   - #81 PHASE-VOC (1024-pt Real-FFT Phase-Vocoder & Spectral Re-Synthesis)
 *   - #82 PLATE-2D  (2D Kirchhoff Stiff-Plate & Circular Drum Membrane FDTD Model)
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

#include "../firmware/src/unleashed/wave7/eng_phase_voc.c"
#include "../firmware/src/unleashed/wave7/eng_plate_2d.c"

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
    printf("=== 1. Metadata, Memory Footprint & FFT Roundtrip ===\n");
    printf("  #81 PHASE-VOC: part=%u B (vst=%u B, poly=%u, presets=%u)\n",
           (unsigned)sizeof(phase_voc_part_t), (unsigned)sizeof(pvoc_vst_t),
           (unsigned)ENG_PHASE_VOC.poly, (unsigned)ENG_PHASE_VOC.npresets);
    printf("  #82 PLATE-2D : part=%u B (vst=%u B, poly=%u, presets=%u)\n",
           (unsigned)sizeof(plate_2d_part_t), (unsigned)sizeof(plate_2d_vst_t),
           (unsigned)ENG_PLATE_2D.poly, (unsigned)ENG_PLATE_2D.npresets);

    check("PHASE-VOC state <= 28672 B", sizeof(phase_voc_part_t) <= 28672u);
    check("PLATE-2D state <= 28672 B", sizeof(plate_2d_part_t) <= 28672u);
    check("ENG_PHASE_VOC metadata valid (26 presets, no INIT)",
          strcmp(ENG_PHASE_VOC.name, "PHASE-VOC") == 0 && ENG_PHASE_VOC.npresets == 26u &&
          ENG_PHASE_VOC.note_on && ENG_PHASE_VOC.render);
    check("ENG_PLATE_2D metadata valid (34 presets, no INIT)",
          strcmp(ENG_PLATE_2D.name, "PLATE-2D") == 0 && ENG_PLATE_2D.npresets == 34u &&
          ENG_PLATE_2D.note_on && ENG_PLATE_2D.render);

    uint32_t i;
    for (i = 0u; i < 26u; i++) {
        check("PHASE-VOC preset non-INIT", strcmp(PHASE_VOC_PRESETS[i].name, "INIT") != 0);
    }
    for (i = 0u; i < 34u; i++) {
        check("PLATE-2D preset non-INIT", strcmp(PLATE_2D_PRESETS[i].name, "INIT") != 0);
    }

    /* 1024-pt Real-FFT -> Real-IFFT perfect reconstruction check */
    float x_in[PVOC_N], x_rec[PVOC_N];
    float sp_re[PVOC_BINS], sp_im[PVOC_BINS];
    for (i = 0u; i < PVOC_N; i++)
        x_in[i] = 0.6f * sinf(6.2831853f * 7.0f * (float)i / (float)PVOC_N)
                + 0.3f * cosf(6.2831853f * 23.0f * (float)i / (float)PVOC_N);
    pv_rfft1024_fwd(x_in, sp_re, sp_im);
    pv_rfft1024_inv(sp_re, sp_im, x_rec);
    double fft_err = 0.0;
    for (i = 0u; i < PVOC_N; i++) {
        double e = fabs((double)x_in[i] - (double)x_rec[i]);
        if (e > fft_err) fft_err = e;
    }
    printf("  1024-pt Real-FFT/IFFT roundtrip max err = %.8f\n", fft_err);
    check("1024-pt Real-FFT/IFFT roundtrip < 1e-5", fft_err < 1e-5);
}

static void test_dsp_features(void)
{
    enum { NBLK = 900u, NSMP = NBLK * CTL };
    static float l0[NSMP], r0[NSMP];
    uint32_t i;

    printf("\n=== 2. Targeted DSP Verification & Parameter Sweep Stress ===\n");

    /* #81 PHASE-VOC: Legacy parity, all 8 sources, Freeze/Blur/Formant/Pitch/Robot/Stereo */
    check_legacy_parity("PHASE-VOC", &ENG_PHASE_VOC, phase_voc_render_f32, &PHASE_VOC_PRESETS[0]);

    int pvoc_src_ok = 1;
    uint32_t s;
    for (s = 0u; s < PVOC_SRC_N; s++) {
        preset_t pp = PHASE_VOC_PRESETS[3];
        pp.e[0] = (int8_t)s;
        pp.e[1] = 0;
        pp.e[2] = 24;
        pp.env[0] = 0; pp.env[2] = 127;
        host_init_track(0u, &pp);
        host_start_voice(&ENG_PHASE_VOC, &trk[0], 0u, 60u, 110u, 10u + s);
        render_f32_poly(phase_voc_render_f32, &trk[0], 1u, l0, r0, 500u);
        int nan_c = 0, clp_c = 0; float pk = 0.0f;
        double rms = calc_rms_lr(l0, r0, 500u * CTL, &pk, &nan_c, &clp_c, NULL);
        if (nan_c != 0 || clp_c != 0 || pk > 0.44f || rms < 0.06) {
            printf("    PHASE-VOC Source %u (%s) fail: rms=%.4f pk=%.4f nan=%d\n",
                   s, N_PVOC_SOURCE[s], rms, pk, nan_c);
            pvoc_src_ok = 0;
        }
    }
    check("PHASE-VOC all 8 sources bounded (rms >= 0.06, solo C4 peak <= 0.44, 0 NaN)", pvoc_src_ok);

    /* Freeze + Formant +24st/-24st + Robotize + Stereo sweep */
    {
        preset_t pp = PHASE_VOC_PRESETS[0];
        pp.e[1] = 127; /* FREEZE max */
        pp.e[2] = 120; /* BLUR max */
        pp.e[3] = 63;  /* FORMANT +24st */
        pp.e[4] = 32;  /* PITCH/BIN +6st */
        pp.e[5] = 127; /* ROBOTIZE max */
        pp.e[6] = 63;  /* SPECTILT max */
        pp.e[7] = 127; /* STEREO W max */
        pp.env[0] = 0; pp.env[2] = 127;
        host_init_track(0u, &pp);
        host_start_voice(&ENG_PHASE_VOC, &trk[0], 0u, 60u, 115u, 42u);
        render_f32_poly(phase_voc_render_f32, &trk[0], 1u, l0, r0, NBLK);
        double st_diff = 0.0;
        for (i = 0u; i < NSMP; i++)
            st_diff += fabs((double)l0[i] - (double)r0[i]);
        int nan_c = 0, clp_c = 0; float pk = 0.0f;
        double tail_rms = calc_rms_lr(l0 + 400u * CTL, r0 + 400u * CTL, 500u * CTL, &pk, &nan_c, &clp_c, NULL);
        printf("  PHASE-VOC extreme stress (FRZ+BLUR+FRM+ROBO+STEREO): tail_rms=%.4f pk=%.4f st_diff=%.1f nan=%d\n",
               tail_rms, pk, st_diff, nan_c);
        check("PHASE-VOC extreme sweep stable, frozen & stereo wide",
              nan_c == 0 && clp_c == 0 && pk <= 0.44f && tail_rms > 0.07 && st_diff > 10.0);
    }

    /* Parameter sweep across blocks (Formant -64 -> +63, Tilt -64 -> +63, Pitch/Bin -64 -> +63) */
    {
        preset_t pp = PHASE_VOC_PRESETS[1];
        pp.env[0] = 0; pp.env[2] = 127;
        host_init_track(0u, &pp);
        host_start_voice(&ENG_PHASE_VOC, &trk[0], 0u, 60u, 110u, 55u);
        int sw_nan = 0, sw_clp = 0; float sw_pk = 0.0f;
        uint32_t b;
        for (b = 0u; b < NBLK; b++) {
            float bl[CTL], br[CTL];
            memset(bl, 0, sizeof bl); memset(br, 0, sizeof br);
            trk[0].p[P_E3] = (int16_t)(-64 + (int)((b * 127u) / NBLK));
            trk[0].p[P_E4] = (int16_t)(-32 + (int)((b * 64u) / NBLK));
            trk[0].p[P_E6] = (int16_t)(63 - (int)((b * 127u) / NBLK));
            vmod_t m; memset(&m, 0, sizeof m);
            host_step_env(&trk[0], &trk[0].v[0], &m);
            phase_voc_render_f32(&trk[0], &trk[0].v[0], bl, br, CTL, &m);
            for (i = 0u; i < CTL; i++) {
                if (!isfinite(bl[i]) || !isfinite(br[i])) sw_nan++;
                if (fabsf(bl[i]) >= 0.98f || fabsf(br[i]) >= 0.98f) sw_clp++;
                if (fabsf(bl[i]) > sw_pk) sw_pk = fabsf(bl[i]);
                if (fabsf(br[i]) > sw_pk) sw_pk = fabsf(br[i]);
            }
        }
        printf("  PHASE-VOC live parameter sweep: pk=%.4f nan=%d clip=%d\n", sw_pk, sw_nan, sw_clp);
        check("PHASE-VOC continuous parameter sweep clean", sw_nan == 0 && sw_clp == 0 && sw_pk <= 0.44f);
    }

    /* #82 PLATE-2D: Legacy parity, all 8 materials, CFL stability extremes, sweep */
    check_legacy_parity("PLATE-2D", &ENG_PLATE_2D, plate_2d_render_f32, &PLATE_2D_PRESETS[0]);

    int p2d_mat_ok = 1;
    uint32_t mat;
    for (mat = 0u; mat < P2D_MAT_N; mat++) {
        preset_t mp = PLATE_2D_PRESETS[4];
        mp.e[0] = (int8_t)mat;
        mp.env[0] = 0; mp.env[2] = 96;
        host_init_track(0u, &mp);
        host_start_voice(&ENG_PLATE_2D, &trk[0], 0u, 60u, 110u, 30u + mat);
        render_f32_poly(plate_2d_render_f32, &trk[0], 1u, l0, r0, 500u);
        int nan_c = 0, clp_c = 0; float pk = 0.0f;
        double rms = calc_rms_lr(l0, r0, 500u * CTL, &pk, &nan_c, &clp_c, NULL);
        if (nan_c != 0 || clp_c != 0 || pk > 0.44f || rms < 0.05) {
            printf("    PLATE-2D Material %u (%s) fail: rms=%.4f pk=%.4f nan=%d\n",
                   mat, N_P2D_MATERIAL[mat], rms, pk, nan_c);
            p2d_mat_ok = 0;
        }
    }
    check("PLATE-2D all 10 materials CFL-stable & bounded (solo C4 peak <= 0.44, 0 NaN)", p2d_mat_ok);

    /* CFL extreme stress: max stiffness + zero damping + max inharmonicity at C6 (note 84) */
    {
        preset_t mp = PLATE_2D_PRESETS[5]; /* THUNDER SHT */
        mp.e[1] = 127; /* STIFFNESS max */
        mp.e[2] = 0;   /* DAMPING min */
        mp.e[3] = 127; /* STRIKE POS rim */
        mp.e[4] = 127; /* MALLET HRD max */
        mp.e[5] = 127; /* INHARMON max */
        mp.e[6] = 127; /* PICKUP max */
        mp.e[7] = 127; /* STEREO W max */
        mp.env[0] = 0; mp.env[2] = 127;
        host_init_track(0u, &mp);
        host_start_voice(&ENG_PLATE_2D, &trk[0], 0u, 84u, 127u, 77u);
        render_f32_poly(plate_2d_render_f32, &trk[0], 1u, l0, r0, NBLK);
        double st_diff = 0.0;
        for (i = 0u; i < NSMP; i++)
            st_diff += fabs((double)l0[i] - (double)r0[i]);
        int nan_c = 0, clp_c = 0; float pk = 0.0f;
        double rms = calc_rms_lr(l0, r0, NSMP, &pk, &nan_c, &clp_c, NULL);
        printf("  PLATE-2D C6 CFL extreme stress (STIFF=127,DAMP=0,INHRM=127): rms=%.4f pk=%.4f st_diff=%.1f nan=%d\n",
               rms, pk, st_diff, nan_c);
        check("PLATE-2D C6 CFL extreme stable & stereo wide",
              nan_c == 0 && clp_c == 0 && pk <= 0.44f && rms > 0.06 && st_diff > 10.0);
    }

    /* Live PICKUP & STRIKE POS continuous sweep */
    {
        preset_t mp = PLATE_2D_PRESETS[9]; /* WATERPHONE */
        mp.env[0] = 0; mp.env[2] = 127;
        host_init_track(0u, &mp);
        host_start_voice(&ENG_PLATE_2D, &trk[0], 0u, 60u, 110u, 88u);
        int sw_nan = 0, sw_clp = 0; float sw_pk = 0.0f;
        uint32_t b;
        for (b = 0u; b < NBLK; b++) {
            float bl[CTL], br[CTL];
            memset(bl, 0, sizeof bl); memset(br, 0, sizeof br);
            trk[0].p[P_E1] = (int16_t)((b * 127u) / NBLK);
            trk[0].p[P_E3] = (int16_t)(127u - (b * 127u) / NBLK);
            trk[0].p[P_E6] = (int16_t)((b * 127u) / NBLK);
            vmod_t m; memset(&m, 0, sizeof m);
            host_step_env(&trk[0], &trk[0].v[0], &m);
            plate_2d_render_f32(&trk[0], &trk[0].v[0], bl, br, CTL, &m);
            for (i = 0u; i < CTL; i++) {
                if (!isfinite(bl[i]) || !isfinite(br[i])) sw_nan++;
                if (fabsf(bl[i]) >= 0.98f || fabsf(br[i]) >= 0.98f) sw_clp++;
                if (fabsf(bl[i]) > sw_pk) sw_pk = fabsf(bl[i]);
                if (fabsf(br[i]) > sw_pk) sw_pk = fabsf(br[i]);
            }
        }
        printf("  PLATE-2D live parameter sweep: pk=%.4f nan=%d clip=%d\n", sw_pk, sw_nan, sw_clp);
        check("PLATE-2D continuous parameter sweep clean", sw_nan == 0 && sw_clp == 0 && sw_pk <= 0.44f);
    }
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
    float max_pk = 0.0f, max_c4_pk = 0.0f;
    int total_nan = 0, total_clip = 0, total_silent = 0;
    uint32_t count_samples = 0u;

    printf("\n=== %s: All-%u-Preset C2 / C4 / C6 + 4-Note Chord Audit ===\n",
           title, (unsigned)eng->npresets);
    printf("%-2s %-11s %-6s | %7s %7s | %7s %7s | %7s %7s | %7s %7s | %s\n",
           "#", "NAME", "CAT", "C2_RMS", "C2_PK", "C4_RMS", "C4_PK", "C6_RMS", "C6_PK", "4V_RMS", "4V_PK", "STATUS");
    printf("-- ----------- ------ + ------- ------- + ------- ------- + ------- ------- + ------- ------- + ------\n");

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
            if (k == 1u && pk_n[k] > max_c4_pk) max_c4_pk = pk_n[k];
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
                  pk_n[0] <= 0.55f && pk_n[1] <= 0.44f && pk_n[2] <= 0.55f && pk4 <= 0.55f &&
                  rms_n[0] >= 0.06 && rms_n[0] <= 0.25 &&
                  rms_n[1] >= 0.06 && rms_n[1] <= 0.25 &&
                  rms_n[2] >= 0.06 && rms_n[2] <= 0.25 &&
                  rms4 >= 0.08 && rms4 <= 0.28);

        printf("%2u %-11s %-6s | %7.4f %7.4f | %7.4f %7.4f | %7.4f %7.4f | %7.4f %7.4f | %s\n",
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
    printf("  Solo C4 MaxPk : %.4f (limit <= 0.4400)\n", max_c4_pk);
    printf("  Global Peak   : %.4f (limit <= 0.5500)\n", max_pk);
    printf("  Total NaN=%d, Total Clip=%d, Total Silent=%d\n", total_nan, total_clip, total_silent);

    check("0 NaN across all presets & registers", total_nan == 0);
    check("0 Clip across all presets & registers", total_clip == 0);
    check("0 Silent across all presets & registers", total_silent == 0);
    check("Solo C4 peak <= 0.44", max_c4_pk <= 0.44f);
    check("Global peak <= 0.55", max_pk <= 0.55f);
    check("1V avg RMS in [0.08, 0.22]", avg1 >= 0.08 && avg1 <= 0.22);
    check("4-Chord avg RMS in [0.08, 0.22]", avg4 >= 0.08 && avg4 <= 0.22);
}

int main(void)
{
    setvbuf(stdout, NULL, _IONBF, 0);
    test_metadata_and_memory();
    test_dsp_features();
    audit_engine_presets("#81 PHASE-VOC", &ENG_PHASE_VOC, phase_voc_render_f32, PHASE_VOC_PRESETS, PHASE_VOC_CAT);
    audit_engine_presets("#82 PLATE-2D",  &ENG_PLATE_2D,  plate_2d_render_f32,  PLATE_2D_PRESETS,  PLATE_2D_CAT);

    printf("\n============================================================\n");
    printf("Wave 7 Verification Result: %u passed, %u failed\n", g_pass, g_fail);
    return g_fail ? 1 : 0;
}
