/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * Standalone Verification Suite for #87 SWARM-3D (ENG_SWARM_3D, ENGI_SWARM_3D = 87u):
 *   1. Memory budget check (sizeof(swarm_3d_part_t) <= 28672 B) & 32 presets (ZERO "INIT")
 *   2. All 6 Motion Trajectories & 6 Particle Timbres: non-silent, distinct, zero NaN/clip
 *   3. Binaural L/R ITD/ILD/Head-Shadow Spatial Separation (STEREO 3D > 80 vs STEREO 3D = 0 & Mono collapse)
 *   4. 3D Doppler Spectral Spread (DOPPLER = 120 vs DOPPLER = 0)
 *   5. Atmospheric Air Absorption Brightness/ZCR Drop (SCALE 3D=120, AIR ABS=120 vs 10, 10)
 *   6. 24-Particle + 8-Note Chord & Voice-Steal Stability + Click/Zipper Audit
 *   7. render() int32 + ul_voice_side_ptr() vs render_f32() Wrapper Parity
 *   8. All 32 Presets: Legato, Retrigger, 4-Note Chord RMS (~0.10-0.24 target pocket), 0 NaN/clip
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

#define ENG_MEM_PART 34816u
static union {
    uint64_t align;
    uint8_t b[ENG_MEM_PART];
} test_eng_mem[NPART];
#define ENG_MEM(p) ((void *)test_eng_mem[p].b)
#define ENG_MEM_FITS(name, size) _Static_assert((size) <= ENG_MEM_PART, name " state over ENG_MEM_PART")

#include "../firmware/src/unleashed/wave8/eng_swarm_3d.c"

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
    memset(test_eng_mem[ti % NPART].b, 0, ENG_MEM_PART);
    t->engine   = ENGI_SWARM_3D;
    t->eng_req  = ENGI_SWARM_3D;
    t->p[P_LEVEL] = 100;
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
    v->note      = note;
    v->vel       = vel;
    v->gate      = 1u;
    v->active    = 1u;
    v->stage     = 1u;
    v->env       = 0;
    v->env_out   = 0;
    v->pitch16   = (int32_t)note * 16;
    v->pitch_cur = v->pitch16;
    v->age       = age;
    ENG_SWARM_3D.note_on(t, v);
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
        break;
    }
    {
        int32_t next = v->env >> 9;
        m->amp0    = v->env_out;
        m->amp1    = next;
        v->env_out = next;
        m->envq15  = next;
    }
}

static void host_make_vmod(track_t *t, voice_t *v, vmod_t *m, int32_t cut_q8, int32_t fine)
{
    memset(m, 0, sizeof *m);
    host_step_env(t, v, m);
    m->pitch16 = clamp(v->pitch_cur, 0, 2047);
    m->inc     = pitch_inc((uint32_t)m->pitch16);
    m->fine    = fine;
    if (m->fine)
        m->inc += (uint32_t)((int32_t)(m->inc >> 12) * m->fine);
    m->cutoff = cut_q8 + ((m->envq15 * t->p[P_ED_FLT]) >> 7);
    m->shape  = 64 << 8;
}

static void test_motions_and_timbres(void)
{
    uint32_t mot, tmb, b, i;
    float tmb_buf[SWARM3D_TMB_N][CTL * 16u];

    printf("\n[1] Testing All 6 Motion Trajectories & 6 Particle Timbres...\n");
    for (mot = 0u; mot < SWARM3D_MOT_N; mot++) {
        preset_t pr = SWARM_3D_PRESETS[0];
        track_t *t = &trk[0];
        double sq = 0.0, pk = 0.0;
        uint32_t nans = 0u, clips = 0u;
        pr.e[0] = (int8_t)mot;
        pr.e[1] = SW3D_TMB_CHOIRCLD;
        pr.env[0] = 0;
        host_init_track(0u, &pr);
        host_start_voice(t, 0u, 60u, 110u, 10u + mot);
        for (b = 0u; b < 240u; b++) {
            float bl[CTL] = {0}, br[CTL] = {0};
            vmod_t m;
            host_make_vmod(t, &t->v[0], &m, 0, 0);
            swarm_3d_render_f32(t, &t->v[0], bl, br, CTL, &m);
            for (i = 0u; i < CTL; i++) {
                if (!isfinite(bl[i]) || !isfinite(br[i])) { nans++; continue; }
                double am = fmax(fabs((double)bl[i]), fabs((double)br[i]));
                if (am > pk) pk = am;
                if (am >= 0.98) clips++;
                sq += 0.5 * ((double)bl[i] * bl[i] + (double)br[i] * br[i]);
            }
        }
        double rms = sqrt(sq / (240.0 * CTL));
        printf("  Motion %u (%-8s): rms=%.4f pk=%.4f nan=%u clp=%u\n",
               mot, N_SW3D_MOTION[mot], rms, pk, nans, clips);
        check("Motion zero NaN", nans == 0u);
        check("Motion zero clip", clips == 0u);
        check("Motion non-silent (rms >= 0.07)", rms >= 0.07);
    }

    for (tmb = 0u; tmb < SWARM3D_TMB_N; tmb++) {
        preset_t pr = SWARM_3D_PRESETS[0];
        track_t *t = &trk[0];
        double sq = 0.0, pk = 0.0;
        uint32_t nans = 0u, clips = 0u;
        pr.e[0] = SW3D_MOT_ORBIT;
        pr.e[1] = (int8_t)tmb;
        pr.env[0] = 0;
        host_init_track(0u, &pr);
        host_start_voice(t, 0u, 57u, 110u, 40u + tmb);
        for (b = 0u; b < 160u; b++) {
            float bl[CTL] = {0}, br[CTL] = {0};
            vmod_t m;
            host_make_vmod(t, &t->v[0], &m, 0, 0);
            swarm_3d_render_f32(t, &t->v[0], bl, br, CTL, &m);
            for (i = 0u; i < CTL; i++) {
                if (!isfinite(bl[i]) || !isfinite(br[i])) { nans++; continue; }
                double am = fmax(fabs((double)bl[i]), fabs((double)br[i]));
                if (am > pk) pk = am;
                if (am >= 0.98) clips++;
                sq += 0.5 * ((double)bl[i] * bl[i] + (double)br[i] * br[i]);
                if (b >= 32u && b < 48u)
                    tmb_buf[tmb][(b - 32u) * CTL + i] = bl[i];
            }
        }
        double rms = sqrt(sq / (160.0 * CTL));
        printf("  Timbre %u (%-9s): rms=%.4f pk=%.4f nan=%u clp=%u\n",
               tmb, N_SW3D_TIMBRE[tmb], rms, pk, nans, clips);
        check("Timbre zero NaN", nans == 0u);
        check("Timbre zero clip", clips == 0u);
        check("Timbre non-silent (rms >= 0.07)", rms >= 0.07);
    }

    for (tmb = 1u; tmb < SWARM3D_TMB_N; tmb++) {
        double diff = 0.0;
        for (i = 0u; i < CTL * 16u; i++)
            diff += fabs((double)tmb_buf[tmb][i] - (double)tmb_buf[tmb - 1u][i]);
        diff /= (double)(CTL * 16u);
        check("Timbres distinct", diff > 0.01);
    }
}

static void test_binaural_spatial_separation(void)
{
    uint32_t b, i;
    double mean_lr_wide = 0.0, mean_lr_mono = 0.0;
    double sq_stereo = 0.0, sq_mono_sum = 0.0;

    printf("\n[2] Testing Binaural ITD/ILD/Head-Shadow Separation & Mono Collapse...\n");
    {
        preset_t pr = SWARM_3D_PRESETS[2]; /* COSMIC:VOID VORTEX */
        track_t *t = &trk[0];
        pr.e[7] = 118; /* STEREO 3D > 80 */
        pr.env[0] = 0;
        host_init_track(0u, &pr);
        host_start_voice(t, 0u, 60u, 112u, 100u);
        for (b = 0u; b < 320u; b++) {
            float bl[CTL] = {0}, br[CTL] = {0};
            vmod_t m;
            host_make_vmod(t, &t->v[0], &m, 0, 0);
            swarm_3d_render_f32(t, &t->v[0], bl, br, CTL, &m);
            if (b >= 32u) {
                for (i = 0u; i < CTL; i++) {
                    double l = bl[i], r = br[i];
                    double mono = 0.5 * (l + r);
                    mean_lr_wide += fabs(l - r);
                    sq_stereo += 0.5 * (l * l + r * r);
                    sq_mono_sum += mono * mono;
                }
            }
        }
        mean_lr_wide /= (double)((320u - 32u) * CTL);
    }
    {
        preset_t pr = SWARM_3D_PRESETS[2];
        track_t *t = &trk[0];
        pr.e[7] = 0; /* STEREO 3D = 0 */
        pr.env[0] = 0;
        host_init_track(0u, &pr);
        host_start_voice(t, 0u, 60u, 112u, 101u);
        for (b = 0u; b < 160u; b++) {
            float bl[CTL] = {0}, br[CTL] = {0};
            vmod_t m;
            host_make_vmod(t, &t->v[0], &m, 0, 0);
            swarm_3d_render_f32(t, &t->v[0], bl, br, CTL, &m);
            if (b >= 16u) {
                for (i = 0u; i < CTL; i++)
                    mean_lr_mono += fabs((double)bl[i] - (double)br[i]);
            }
        }
        mean_lr_mono /= (double)((160u - 16u) * CTL);
    }
    double rms_st = sqrt(sq_stereo / (double)((320u - 32u) * CTL));
    double rms_mc = sqrt(sq_mono_sum / (double)((320u - 32u) * CTL));
    printf("  STEREO 3D=118 mean|L-R|=%.4f, mono_collapse_ratio=%.3f, STEREO 3D=0 mean|L-R|=%.6f\n",
           mean_lr_wide, rms_mc / (rms_st + 1e-9), mean_lr_mono);
    check("Binaural ITD/ILD separation significant (mean|L-R| > 0.04)", mean_lr_wide > 0.04);
    check("Clean mono collapse (mono/stereo RMS >= 0.50)", (rms_mc / (rms_st + 1e-9)) >= 0.50);
    check("STEREO 3D=0 collapses to exact mono (< 1e-5)", mean_lr_mono < 1e-5);
}

static double measure_doppler_spectral_spread(int8_t doppler_val)
{
    preset_t pr = SWARM_3D_PRESETS[0];
    track_t *t = &trk[0];
    uint32_t b, i;
    /* Use FLY-THRU + VOX FORM/SUB MASS and measure sideband energy spread around C4 (261.63 Hz) */
    pr.e[0] = SW3D_MOT_FLYTHRU;
    pr.e[1] = SW3D_TMB_SUBMASS;
    pr.e[2] = 96;
    pr.e[3] = 72;
    pr.e[4] = doppler_val;
    pr.e[5] = 0;
    pr.e[6] = 48;
    pr.e[7] = 0;
    pr.env[0] = 0;
    host_init_track(0u, &pr);
    host_start_voice(t, 0u, 60u, 110u, 200u + (uint32_t)doppler_val);

    enum { NBIN = 25u, NSAMP = 32768u };
    static float buf[NSAMP];
    uint32_t pos = 0u;
    for (b = 0u; b < 1100u && pos < NSAMP; b++) {
        float bl[CTL] = {0}, br[CTL] = {0};
        vmod_t m;
        host_make_vmod(t, &t->v[0], &m, 0, 0);
        swarm_3d_render_f32(t, &t->v[0], bl, br, CTL, &m);
        if (b < 20u) continue;
        for (i = 0u; i < CTL && pos < NSAMP; i++)
            buf[pos++] = bl[i];
    }

    /* Compute DFT bin magnitudes from 180 Hz to 372 Hz (step 8 Hz) -> spectral std-dev in Hz */
    double tot_p = 0.0, w_f = 0.0, w_f2 = 0.0;
    for (uint32_t k = 0u; k < NBIN; k++) {
        double fk = 180.0 + 8.0 * (double)k;
        double w = 2.0 * 3.141592653589793 * fk / (double)FS;
        double re = 0.0, im = 0.0;
        for (i = 0u; i < pos; i++) {
            double win = 0.5 * (1.0 - cos(2.0 * 3.141592653589793 * (double)i / (double)pos));
            double x = (double)buf[i] * win;
            re += x * cos(w * (double)i);
            im -= x * sin(w * (double)i);
        }
        double p = re * re + im * im;
        tot_p += p;
        w_f   += p * fk;
        w_f2  += p * fk * fk;
    }
    double mean_f = w_f / (tot_p + 1e-12);
    double var_f  = (w_f2 / (tot_p + 1e-12)) - mean_f * mean_f;
    return sqrt(var_f > 0.0 ? var_f : 0.0);
}

static void test_doppler_and_air_absorption(void)
{
    printf("\n[3] Testing 3D Doppler Spectral Spread & Air Absorption Brightness Drop...\n");
    double sd_0   = measure_doppler_spectral_spread(0);
    double sd_120 = measure_doppler_spectral_spread(120);
    printf("  Doppler spectral spread (std-dev around C4): DOPPLER=0 -> %.2f Hz, DOPPLER=120 -> %.2f Hz\n", sd_0, sd_120);
    check("Doppler=120 increases spectral spread vs Doppler=0", sd_120 > sd_0 * 2.0 + 8.0);

    /* Air Absorption: (SCALE 3D=10, AIR ABS=10) vs (SCALE 3D=120, AIR ABS=120) */
    double zcr_near = 0.0, zcr_far = 0.0;
    double hf_near = 0.0, hf_far = 0.0;
    for (int mode = 0; mode < 2; mode++) {
        preset_t pr = SWARM_3D_PRESETS[7]; /* CHITIN SWARM 3D */
        track_t *t = &trk[0];
        pr.e[0] = SW3D_MOT_ORBIT;
        pr.e[1] = SW3D_TMB_CHITIN;
        pr.e[3] = (mode == 0) ? 10 : 120;
        pr.e[5] = (mode == 0) ? 10 : 120;
        pr.e[4] = 0; /* zero doppler to isolate air absorption */
        pr.e[7] = 0;
        pr.env[0] = 0;
        host_init_track(0u, &pr);
        host_start_voice(t, 0u, 52u, 112u, 300u + (uint32_t)mode);
        double sq = 0.0, dsq = 0.0;
        uint32_t zc = 0u, tot = 0u;
        float prev = 0.0f;
        for (uint32_t b = 0u; b < 320u; b++) {
            float bl[CTL] = {0}, br[CTL] = {0};
            vmod_t m;
            host_make_vmod(t, &t->v[0], &m, 0, 0);
            swarm_3d_render_f32(t, &t->v[0], bl, br, CTL, &m);
            if (b >= 32u) {
                for (uint32_t i = 0u; i < CTL; i++) {
                    float x = bl[i];
                    if ((prev <= 0.0f && x > 0.0f) || (prev >= 0.0f && x < 0.0f))
                        zc++;
                    double d = (double)x - (double)prev;
                    dsq += d * d;
                    sq += (double)x * x;
                    prev = x;
                    tot++;
                }
            }
        }
        double zcr = (double)zc / (double)tot;
        double hf = sqrt(dsq / (sq + 1e-12));
        if (mode == 0) { zcr_near = zcr; hf_near = hf; }
        else           { zcr_far  = zcr; hf_far  = hf; }
    }
    printf("  Air Absorption: near(10,10) zcr=%.4f hf=%.4f | far(120,120) zcr=%.4f hf=%.4f\n",
           zcr_near, hf_near, zcr_far, hf_far);
    check("Air absorption reduces ZCR when SCALE=120,AIR=120", zcr_far < zcr_near * 0.80);
    check("Air absorption reduces HF brightness ratio", hf_far < hf_near * 0.72);
}

static void test_poly_steal_and_wrapper_parity(void)
{
    uint32_t k, b, i;
    printf("\n[4] Testing 24-Particle + 8-Note Chord & Voice-Steal Stability + Wrapper Parity...\n");
    {
        static const uint8_t notes[10] = { 48u, 52u, 55u, 59u, 60u, 64u, 67u, 71u, 74u, 76u };
        preset_t pr = SWARM_3D_PRESETS[0];
        track_t *t = &trk[0];
        pr.env[0] = 2;
        host_init_track(0u, &pr);
        double max_dv = 0.0, pk = 0.0;
        float prev_l = 0.0f, prev_r = 0.0f;
        int have_prev = 0;
        uint32_t nans = 0u, clips = 0u;

        for (k = 0u; k < 8u; k++) {
            host_start_voice(t, k, notes[k], 102u, 400u + k);
            for (b = 0u; b < 24u; b++) {
                float bl[CTL] = {0}, br[CTL] = {0};
                for (uint32_t v = 0u; v <= k; v++) {
                    vmod_t m;
                    host_make_vmod(t, &t->v[v], &m, 0, 0);
                    swarm_3d_render_f32(t, &t->v[v], bl, br, CTL, &m);
                }
                for (i = 0u; i < CTL; i++) {
                    if (!isfinite(bl[i]) || !isfinite(br[i])) { nans++; continue; }
                    double am = fmax(fabs((double)bl[i]), fabs((double)br[i]));
                    if (am > pk) pk = am;
                    if (am >= 0.98) clips++;
                    if (have_prev) {
                        double dv = fmax(fabs((double)bl[i] - prev_l), fabs((double)br[i] - prev_r));
                        if (dv > max_dv) max_dv = dv;
                    }
                    prev_l = bl[i]; prev_r = br[i]; have_prev = 1;
                }
            }
        }
        /* Steal voices 0 and 1 with notes 8 and 9 */
        for (k = 0u; k < 2u; k++) {
            host_start_voice(t, k, notes[8u + k], 106u, 500u + k);
            for (b = 0u; b < 60u; b++) {
                float bl[CTL] = {0}, br[CTL] = {0};
                for (uint32_t v = 0u; v < 8u; v++) {
                    vmod_t m;
                    host_make_vmod(t, &t->v[v], &m, 0, 0);
                    swarm_3d_render_f32(t, &t->v[v], bl, br, CTL, &m);
                }
                for (i = 0u; i < CTL; i++) {
                    if (!isfinite(bl[i]) || !isfinite(br[i])) { nans++; continue; }
                    double am = fmax(fabs((double)bl[i]), fabs((double)br[i]));
                    if (am > pk) pk = am;
                    if (am >= 0.98) clips++;
                    if (have_prev) {
                        double dv = fmax(fabs((double)bl[i] - prev_l), fabs((double)br[i] - prev_r));
                        if (dv > max_dv) max_dv = dv;
                    }
                    prev_l = bl[i]; prev_r = br[i]; have_prev = 1;
                }
            }
        }
        printf("  8-note + steal: pk=%.4f max_dv=%.4f nan=%u clp=%u\n", pk, max_dv, nans, clips);
        check("8-note + steal zero NaN", nans == 0u);
        check("8-note + steal zero clip", clips == 0u);
        check("8-note + steal click-free (max_dv < 0.35)", max_dv < 0.35);
    }

    /* render() vs render_f32() parity */
    {
        preset_t pr = SWARM_3D_PRESETS[3];
        pr.env[0] = 0;
        double max_err = 0.0;
        for (b = 0u; b < 80u; b++) {
            /* Run identical sequences in parallel tracks 0 and 1 */
            if (b == 0u) {
                host_init_track(0u, &pr);
                host_init_track(1u, &pr);
                host_start_voice(&trk[0], 0u, 60u, 110u, 600u);
                host_start_voice(&trk[1], 0u, 60u, 110u, 600u);
            }
            float fl[CTL] = {0}, fr[CTL] = {0};
            int32_t out_i[CTL] = {0};
            vmod_t m0, m1;
            host_make_vmod(&trk[0], &trk[0].v[0], &m0, 0, 0);
            host_make_vmod(&trk[1], &trk[1].v[0], &m1, 0, 0);
            swarm_3d_render_f32(&trk[0], &trk[0].v[0], fl, fr, CTL, &m0);
            memset(ul_vside, 0, sizeof ul_vside);
            ul_vside_on = 0u;
            ENG_SWARM_3D.render(&trk[1], &trk[1].v[0], out_i, CTL, &m1);
            for (i = 0u; i < CTL; i++) {
                double mid = (double)out_i[i] / 32768.0;
                double side = (double)ul_vside[i] / 32768.0;
                double rl = mid - side;
                double rr = mid + side;
                double el = fabs(rl - (double)fl[i]);
                double er = fabs(rr - (double)fr[i]);
                if (el > max_err) max_err = el;
                if (er > max_err) max_err = er;
            }
        }
        printf("  render() vs render_f32() max parity error: %.6f\n", max_err);
        check("render() vs render_f32() parity (< 0.001)", max_err < 0.001);
    }
}

static void test_all_32_presets(void)
{
    uint32_t i, b;
    double min_rms = 99.0, max_rms = 0.0, sum_rms = 0.0, global_pk = 0.0;
    uint32_t total_nans = 0u, total_clips = 0u;
    static const uint8_t notes[4] = { 48u, 55u, 60u, 64u };

    printf("\n[5] Testing All 32 Curated SWARM-3D Presets...\n");
    for (i = 0u; i < N_SWARM_3D_PRESETS; i++) {
        const preset_t *pr = &SWARM_3D_PRESETS[i];
        track_t *t = &trk[0];
        double sq_leg = 0.0, sq_ret = 0.0, sq_chd = 0.0, pk = 0.0;
        uint64_t n_leg = 0u, n_ret = 0u, n_chd = 0u;
        uint32_t nans = 0u, clips = 0u;

        check("Preset name non-INIT", strstr(pr->name, "INIT") == NULL && pr->name[0] != '\0');
        check("Category non-empty", SWARM_3D_CAT[i] != NULL && SWARM_3D_CAT[i][0] != '\0');

        /* Legato solo */
        host_init_track(0u, pr);
        host_start_voice(t, 0u, 60u, 108u, 700u + i);
        for (b = 0u; b < 320u; b++) {
            float bl[CTL] = {0}, br[CTL] = {0};
            vmod_t m;
            if (b == 260u) { t->v[0].gate = 0u; t->v[0].stage = 3u; }
            host_make_vmod(t, &t->v[0], &m, 0, 0);
            swarm_3d_render_f32(t, &t->v[0], bl, br, CTL, &m);
            for (uint32_t s = 0u; s < CTL; s++) {
                if (!isfinite(bl[s]) || !isfinite(br[s])) { nans++; continue; }
                double am = fmax(fabs((double)bl[s]), fabs((double)br[s]));
                if (am > pk) pk = am;
                if (am >= 0.98) clips++;
                sq_leg += 0.5 * ((double)bl[s] * bl[s] + (double)br[s] * br[s]);
                n_leg++;
            }
        }

        /* Retrigger */
        host_init_track(0u, pr);
        for (uint32_t k = 0u; k < 6u; k++) {
            host_start_voice(t, 0u, notes[k & 3u], 102u, 800u + k);
            for (b = 0u; b < 90u; b++) {
                float bl[CTL] = {0}, br[CTL] = {0};
                vmod_t m;
                if (b == 64u) { t->v[0].gate = 0u; t->v[0].stage = 3u; }
                host_make_vmod(t, &t->v[0], &m, 0, 0);
                swarm_3d_render_f32(t, &t->v[0], bl, br, CTL, &m);
                for (uint32_t s = 0u; s < CTL; s++) {
                    if (!isfinite(bl[s]) || !isfinite(br[s])) { nans++; continue; }
                    double am = fmax(fabs((double)bl[s]), fabs((double)br[s]));
                    if (am > pk) pk = am;
                    if (am >= 0.98) clips++;
                    sq_ret += 0.5 * ((double)bl[s] * bl[s] + (double)br[s] * br[s]);
                    n_ret++;
                }
            }
        }

        /* 4-note chord */
        host_init_track(0u, pr);
        t->p[P_VOICE] = V_POLY;
        for (uint32_t k = 0u; k < 4u; k++)
            host_start_voice(t, k, notes[k], 98u, 900u + k);
        for (b = 0u; b < 320u; b++) {
            float bl[CTL] = {0}, br[CTL] = {0};
            if (b == 260u) {
                for (uint32_t k = 0u; k < 4u; k++) { t->v[k].gate = 0u; t->v[k].stage = 3u; }
            }
            for (uint32_t k = 0u; k < 4u; k++) {
                vmod_t m;
                host_make_vmod(t, &t->v[k], &m, 0, 0);
                swarm_3d_render_f32(t, &t->v[k], bl, br, CTL, &m);
            }
            for (uint32_t s = 0u; s < CTL; s++) {
                if (!isfinite(bl[s]) || !isfinite(br[s])) { nans++; continue; }
                double am = fmax(fabs((double)bl[s]), fabs((double)br[s]));
                if (am > pk) pk = am;
                if (am >= 0.98) clips++;
                sq_chd += 0.5 * ((double)bl[s] * bl[s] + (double)br[s] * br[s]);
                n_chd++;
            }
        }

        double r_leg = sqrt(sq_leg / (double)n_leg);
        double r_ret = sqrt(sq_ret / (double)n_ret);
        double r_chd = sqrt(sq_chd / (double)n_chd);
        double avg_p = (r_leg + r_ret + r_chd) / 3.0;
        if (avg_p < min_rms) min_rms = avg_p;
        if (avg_p > max_rms) max_rms = avg_p;
        if (pk > global_pk) global_pk = pk;
        sum_rms += avg_p;
        total_nans += nans;
        total_clips += clips;

        printf("  P%02u %-20s [%-5s] leg=%.4f ret=%.4f chd=%.4f avg=%.4f pk=%.4f\n",
               i, pr->name, SWARM_3D_CAT[i], r_leg, r_ret, r_chd, avg_p, pk);
        check("Preset zero NaN", nans == 0u);
        check("Preset zero clip", clips == 0u);
        check("Preset non-silent & balanced (0.08..0.28)", avg_p >= 0.08 && avg_p <= 0.28);
    }

    printf("Summary [SWARM-3D]: presets=%u min_avg=%.4f mean_avg=%.4f max_avg=%.4f pk=%.4f nans=%u clips=%u\n",
           (unsigned)ENG_SWARM_3D.npresets, min_rms, sum_rms / (double)ENG_SWARM_3D.npresets,
           max_rms, global_pk, total_nans, total_clips);
    check("Global mean avg_rms in 0.10..0.24",
          (sum_rms / (double)ENG_SWARM_3D.npresets) >= 0.10 &&
          (sum_rms / (double)ENG_SWARM_3D.npresets) <= 0.24);
}

int main(void)
{
    printf("=== #87 SWARM-3D Standalone Verification Suite ===\n");
    printf("sizeof(swarm_3d_part_t) = %u B (limit 28672 B)\n", (unsigned)sizeof(swarm_3d_part_t));
    check("SWARM-3D memory <= 28672 B", sizeof(swarm_3d_part_t) <= 28672u);
    check("SWARM-3D npresets == 32", ENG_SWARM_3D.npresets == 32u);

    test_motions_and_timbres();
    test_binaural_spatial_separation();
    test_doppler_and_air_absorption();
    test_poly_steal_and_wrapper_parity();
    test_all_32_presets();

    printf("\n=== TOTAL CHECKS: %u passed, %u failed ===\n", g_pass, g_fail);
    return (g_fail == 0u) ? 0 : 1;
}
