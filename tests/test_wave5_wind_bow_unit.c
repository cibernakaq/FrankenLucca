/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * Standalone Unit, Pitch, Expressivity & 28-Preset RMS Sanity Test Suite for
 * Wave 5 T4-B: #72 WIND-BOW (ENG_WIND_BOW, ENGI_WIND_BOW = 72u)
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

/* Standalone host ENG_MEM pool matching firmware/src/engines.c without modifying engines.c */
#define ENG_MEM_PART 34816u
static union {
    uint64_t align;
    uint8_t b[ENG_MEM_PART];
} test_eng_mem[NPART];
#define ENG_MEM(p) ((void *)test_eng_mem[p].b)
#define ENG_MEM_FITS(name, size) _Static_assert((size) <= ENG_MEM_PART, name " state over ENG_MEM_PART")

#include "../firmware/src/unleashed/wave5/eng_wind_bow.c"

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
    t->engine   = ENGI_WIND_BOW;
    t->eng_req  = ENGI_WIND_BOW;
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
    ENG_WIND_BOW.note_on(t, v);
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
    int32_t next = v->env >> 9;
    m->amp0   = v->env_out;
    m->amp1   = next;
    v->env_out = next;
    m->envq15 = next;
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

/* Estimate fundamental frequency using normalized autocorrelation over [lag_min, lag_max] */
static double estimate_f0_hz(const float *buf, uint32_t len, double f_expected)
{
    uint32_t lag_exp = (uint32_t)((double)FS / f_expected + 0.5);
    uint32_t lag_lo  = (lag_exp * 70u) / 100u;
    uint32_t lag_hi  = (lag_exp * 140u) / 100u;
    uint32_t start   = len / 2u;
    uint32_t win     = 1024u;
    uint32_t lag, best_lag = lag_exp;
    double best_r = -1e9;

    if (lag_lo < 8u) lag_lo = 8u;
    if (start + win + lag_hi >= len)
        win = (len > start + lag_hi + 4u) ? (len - start - lag_hi - 4u) : 256u;

    for (lag = lag_lo; lag <= lag_hi; lag++) {
        double num = 0.0, e0 = 0.0, e1 = 0.0;
        uint32_t k;
        for (k = 0u; k < win; k++) {
            double a = buf[start + k];
            double b = buf[start + k + lag];
            num += a * b;
            e0  += a * a;
            e1  += b * b;
        }
        double r = num / (sqrt(e0 * e1) + 1e-12);
        if (r > best_r) {
            best_r = r;
            best_lag = lag;
        }
    }
    return (double)FS / (double)best_lag;
}

static void render_f32_sequence(uint32_t pi, double *out_rms_legato, double *out_rms_retrig,
                                double *out_rms_chord, double *out_peak, double *out_dc,
                                uint32_t *out_nans, uint32_t *out_clips)
{
    const preset_t *pr = &ENG_WIND_BOW.presets[pi];
    track_t *t = &trk[0];
    uint32_t is_bass = (strcmp(WIND_BOW_CAT[pi], "BASS") == 0);
    uint8_t mel_notes[4];
    uint32_t b, i, k;
    double sq_leg = 0.0, sq_ret = 0.0, sq_chd = 0.0;
    double sum_dc = 0.0, pk = 0.0;
    uint64_t n_leg = 0u, n_ret = 0u, n_chd = 0u;
    uint32_t nans = 0u, clips = 0u;

    if (is_bass) {
        mel_notes[0] = 36u; mel_notes[1] = 43u; mel_notes[2] = 48u; mel_notes[3] = 43u;
    } else {
        mel_notes[0] = 60u; mel_notes[1] = 64u; mel_notes[2] = 67u; mel_notes[3] = 71u;
    }

    host_init_track(0u, pr);

    /* Phase 1: Legato melody (4 notes x 320 blocks = 1280 blocks ~0.93s) */
    host_start_voice(t, 0u, mel_notes[0], 108u, 1u);
    for (b = 0u; b < 1280u; b++) {
        if (b == 320u || b == 640u || b == 960u) {
            uint8_t nxt = mel_notes[b / 320u];
            if (pr->mono) {
                t->v[0].note = nxt;
                t->v[0].pitch16 = (int32_t)nxt * 16;
                t->v[0].pitch_cur = t->v[0].pitch16;
                t->v[0].gate = 1u;
            } else {
                t->v[0].gate = 0u;
                t->v[0].stage = 3u;
                host_start_voice(t, (b / 320u) % 4u, nxt, 108u, 2u + b);
            }
        }
        float bl[CTL], br[CTL];
        memset(bl, 0, sizeof bl);
        memset(br, 0, sizeof br);
        for (k = 0u; k < 4u; k++) {
            if (!t->v[k].active) continue;
            vmod_t m;
            host_make_vmod(t, &t->v[k], &m, 0, 0);
            wind_bow_render_f32(t, &t->v[k], bl, br, CTL, &m);
        }
        for (i = 0u; i < CTL; i++) {
            float mono = 0.5f * (bl[i] + br[i]);
            if (!isfinite(bl[i]) || !isfinite(br[i])) {
                nans++;
                continue;
            }
            double av = fabs((double)mono);
            if (av > pk) pk = av;
            if (fabs((double)bl[i]) >= 0.98 || fabs((double)br[i]) >= 0.98)
                clips++;
            sq_leg += (double)mono * (double)mono;
            sum_dc += (double)mono;
            n_leg++;
        }
    }

    /* Phase 2: Rapid staccato retriggers (6 hits x 120 blocks = 720 blocks ~0.52s) */
    host_init_track(0u, pr);
    for (b = 0u; b < 720u; b++) {
        if ((b % 120u) == 0u) {
            uint8_t rn = (uint8_t)(mel_notes[0] + ((b / 120u) % 4u) * 2u);
            host_start_voice(t, 0u, rn, 118u, 100u + b);
        } else if ((b % 120u) == 75u) {
            t->v[0].gate = 0u;
            t->v[0].stage = 3u;
        }
        float bl[CTL], br[CTL];
        memset(bl, 0, sizeof bl);
        memset(br, 0, sizeof br);
        if (t->v[0].active) {
            vmod_t m;
            host_make_vmod(t, &t->v[0], &m, 0, 0);
            wind_bow_render_f32(t, &t->v[0], bl, br, CTL, &m);
        }
        for (i = 0u; i < CTL; i++) {
            float mono = 0.5f * (bl[i] + br[i]);
            if (!isfinite(bl[i]) || !isfinite(br[i])) {
                nans++;
                continue;
            }
            double av = fabs((double)mono);
            if (av > pk) pk = av;
            if (fabs((double)bl[i]) >= 0.98 || fabs((double)br[i]) >= 0.98)
                clips++;
            sq_ret += (double)mono * (double)mono;
            n_ret++;
        }
    }

    /* Phase 3: Polyphonic 4-note chord + vibrato + cutoff sweep (900 blocks ~0.65s) */
    host_init_track(0u, pr);
    t->p[P_VOICE] = V_POLY;
    {
        const uint8_t chd[4] = {
            (uint8_t)(is_bass ? 40u : 57u),
            (uint8_t)(is_bass ? 47u : 61u),
            (uint8_t)(is_bass ? 52u : 64u),
            (uint8_t)(is_bass ? 55u : 69u)
        };
        for (k = 0u; k < 4u; k++)
            host_start_voice(t, k, chd[k], 102u, 200u + k);
    }
    for (b = 0u; b < 900u; b++) {
        if (b == 680u) {
            for (k = 0u; k < 4u; k++) {
                t->v[k].gate = 0u;
                t->v[k].stage = 3u;
            }
        }
        int32_t vib_fine = (int32_t)(38.0 * sin(2.0 * 3.14159265358979 * 5.2 * (double)b * CTL / (double)FS));
        int32_t cut_swp  = (int32_t)(16.0 * 256.0 * sin(2.0 * 3.14159265358979 * 1.4 * (double)b * CTL / (double)FS));
        float bl[CTL], br[CTL];
        memset(bl, 0, sizeof bl);
        memset(br, 0, sizeof br);
        for (k = 0u; k < 4u; k++) {
            if (!t->v[k].active) continue;
            vmod_t m;
            host_make_vmod(t, &t->v[k], &m, cut_swp, vib_fine);
            wind_bow_render_f32(t, &t->v[k], bl, br, CTL, &m);
        }
        for (i = 0u; i < CTL; i++) {
            float mono = 0.5f * (bl[i] + br[i]);
            if (!isfinite(bl[i]) || !isfinite(br[i])) {
                nans++;
                continue;
            }
            double av = fabs((double)mono);
            if (av > pk) pk = av;
            if (fabs((double)bl[i]) >= 0.98 || fabs((double)br[i]) >= 0.98)
                clips++;
            sq_chd += (double)mono * (double)mono;
            n_chd++;
        }
    }

    *out_rms_legato = sqrt(sq_leg / (double)(n_leg ? n_leg : 1u));
    *out_rms_retrig = sqrt(sq_ret / (double)(n_ret ? n_ret : 1u));
    *out_rms_chord  = sqrt(sq_chd / (double)(n_chd ? n_chd : 1u));
    *out_peak       = pk;
    *out_dc         = sum_dc / (double)(n_leg ? n_leg : 1u);
    *out_nans       = nans;
    *out_clips      = clips;
}

int main(void)
{
    uint32_t i;
    double min_rms = 1e9, max_rms = 0.0, sum_rms = 0.0, global_peak = 0.0;
    uint32_t total_nans = 0u, total_clips = 0u;

    printf("=== Wave 5 T4-B: #72 WIND-BOW Standalone Unit & RMS Audit ===\n");
    printf("sizeof(wind_bow_part_t) = %u B (ENG_MEM_PART = %u B)\n",
           (unsigned)sizeof(wind_bow_part_t), (unsigned)ENG_MEM_PART);

    check("sizeof(wind_bow_part_t) <= 34816", sizeof(wind_bow_part_t) <= 34816u);
    check("ENG_WIND_BOW.npresets in 24..32",
          ENG_WIND_BOW.npresets >= 24u && ENG_WIND_BOW.npresets <= 32u);
    check("Slot 0 is not INIT", strcmp(ENG_WIND_BOW.presets[0].name, "INIT") != 0);
    check("ENG_WIND_BOW.poly == 16", ENG_WIND_BOW.poly == 16u);
    check("ENG_WIND_BOW.mem == sizeof(wind_bow_part_t)",
          ENG_WIND_BOW.mem == (uint16_t)sizeof(wind_bow_part_t));
    check("WIND_BOW_CAT count matches npresets",
          NELEM(WIND_BOW_CAT) == ENG_WIND_BOW.npresets);

    /* 1. Pitch accuracy check across all 4 physical models & bass/mid/high registers */
    printf("\n[1] Pitch Accuracy Audit (Thiran 2nd-order + sub-rate waveguides)...\n");
    {
        static const uint32_t test_pi[4]   = { 0u, 7u, 14u, 20u }; /* Flute, Clarinet, Horn, Violin */
        static const uint8_t  test_note[4] = { 72u, 60u, 48u, 69u }; /* C5, C4, C3, A4 */
        uint32_t t_idx;
        for (t_idx = 0u; t_idx < 4u; t_idx++) {
            uint32_t pi = test_pi[t_idx];
            uint8_t note = test_note[t_idx];
            double f_exp = 440.0 * pow(2.0, ((double)note - 69.0) / 12.0);
            float pcm[16384];
            track_t *t = &trk[0];
            uint32_t b;
            host_init_track(0u, &ENG_WIND_BOW.presets[pi]);
            host_start_voice(t, 0u, note, 110u, 10u + t_idx);
            for (b = 0u; b < 512u; b++) {
                float bl[CTL], br[CTL];
                vmod_t m;
                memset(bl, 0, sizeof bl);
                memset(br, 0, sizeof br);
                host_make_vmod(t, &t->v[0], &m, 0, 0);
                wind_bow_render_f32(t, &t->v[0], bl, br, CTL, &m);
                for (i = 0u; i < CTL; i++)
                    pcm[b * CTL + i] = 0.5f * (bl[i] + br[i]);
            }
            double f_meas = estimate_f0_hz(pcm, 16384u, f_exp);
            double cents_err = 1200.0 * log2(f_meas / f_exp);
            printf("  %-14s note=%u exp=%.2f Hz meas=%.2f Hz err=%+.1f cents\n",
                   ENG_WIND_BOW.presets[pi].name, note, f_exp, f_meas, cents_err);
            check("Model pitch within +-35 cents", fabs(cents_err) <= 35.0);
        }
    }

    /* 2. Bass note (Double Bass E1 / Cello C2) sub-rate pitch & stability */
    {
        float pcm[16384];
        track_t *t = &trk[0];
        uint32_t b;
        double f_exp = 440.0 * pow(2.0, (36.0 - 69.0) / 12.0); /* C2 = 65.41 Hz */
        host_init_track(0u, &ENG_WIND_BOW.presets[25]); /* DOUBLE BASS */
        host_start_voice(t, 0u, 36u, 112u, 99u);
        for (b = 0u; b < 512u; b++) {
            float bl[CTL], br[CTL];
            vmod_t m;
            memset(bl, 0, sizeof bl);
            memset(br, 0, sizeof br);
            host_make_vmod(t, &t->v[0], &m, 0, 0);
            wind_bow_render_f32(t, &t->v[0], bl, br, CTL, &m);
            for (i = 0u; i < CTL; i++)
                pcm[b * CTL + i] = 0.5f * (bl[i] + br[i]);
        }
        double f_meas = estimate_f0_hz(pcm, 16384u, f_exp);
        double cents_err = 1200.0 * log2(f_meas / f_exp);
        printf("  %-14s note=36 exp=%.2f Hz meas=%.2f Hz err=%+.1f cents\n",
               "DOUBLE BASS C2", f_exp, f_meas, cents_err);
        check("Bass C2 pitch within +-35 cents", fabs(cents_err) <= 35.0);
    }

    /* 3. Expressivity checks: velocity, m->cutoff, Aftertouch, int32 wrapper parity */
    printf("\n[2] Expressivity & int32 Wrapper Parity Checks...\n");
    {
        track_t *t = &trk[0];
        double rms_lo = 0.0, rms_hi = 0.0, rms_at = 0.0;
        uint32_t b;

        /* Velocity low vs high */
        host_init_track(0u, &ENG_WIND_BOW.presets[20]); /* SOLO VIOLIN */
        host_start_voice(t, 0u, 69u, 36u, 1u);
        for (b = 0u; b < 256u; b++) {
            float bl[CTL] = {0}, br[CTL] = {0};
            vmod_t m;
            host_make_vmod(t, &t->v[0], &m, 0, 0);
            wind_bow_render_f32(t, &t->v[0], bl, br, CTL, &m);
            for (i = 0u; i < CTL; i++) rms_lo += (double)bl[i] * bl[i];
        }
        rms_lo = sqrt(rms_lo / (256.0 * CTL));

        host_init_track(0u, &ENG_WIND_BOW.presets[20]);
        host_start_voice(t, 0u, 69u, 127u, 2u);
        for (b = 0u; b < 256u; b++) {
            float bl[CTL] = {0}, br[CTL] = {0};
            vmod_t m;
            host_make_vmod(t, &t->v[0], &m, 0, 0);
            wind_bow_render_f32(t, &t->v[0], bl, br, CTL, &m);
            for (i = 0u; i < CTL; i++) rms_hi += (double)bl[i] * bl[i];
        }
        rms_hi = sqrt(rms_hi / (256.0 * CTL));

        /* Aftertouch + m->cutoff boost */
        host_init_track(0u, &ENG_WIND_BOW.presets[20]);
        t->at = 120u;
        host_start_voice(t, 0u, 69u, 96u, 3u);
        for (b = 0u; b < 256u; b++) {
            float bl[CTL] = {0}, br[CTL] = {0};
            vmod_t m;
            host_make_vmod(t, &t->v[0], &m, 24 << 8, 0);
            wind_bow_render_f32(t, &t->v[0], bl, br, CTL, &m);
            for (i = 0u; i < CTL; i++) rms_at += (double)bl[i] * bl[i];
        }
        rms_at = sqrt(rms_at / (256.0 * CTL));
        printf("  Velocity sensitivity: vel=36 rms=%.4f, vel=127 rms=%.4f, AT+Cut rms=%.4f\n",
               rms_lo, rms_hi, rms_at);
        check("Velocity scales output level cleanly", rms_hi > rms_lo * 1.35);
        check("Aftertouch + m->cutoff expressive active", rms_at > rms_lo * 1.20);

        /* int32 wrapper (wind_bow_render) vs wind_bow_render_f32 parity */
        int32_t out_i[CTL] = {0};
        float fl[CTL] = {0}, fr[CTL] = {0};
        vmod_t m1, m2;
        host_init_track(0u, &ENG_WIND_BOW.presets[0]);
        host_start_voice(t, 0u, 60u, 100u, 55u);
        for (b = 0u; b < 64u; b++) {
            host_make_vmod(t, &t->v[0], &m1, 0, 0);
            memset(out_i, 0, sizeof out_i);
            ENG_WIND_BOW.render(t, &t->v[0], out_i, CTL, &m1);
        }
        host_init_track(0u, &ENG_WIND_BOW.presets[0]);
        host_start_voice(t, 0u, 60u, 100u, 55u);
        for (b = 0u; b < 64u; b++) {
            host_make_vmod(t, &t->v[0], &m2, 0, 0);
            memset(fl, 0, sizeof fl);
            memset(fr, 0, sizeof fr);
            wind_bow_render_f32(t, &t->v[0], fl, fr, CTL, &m2);
        }
        double max_diff = 0.0;
        for (i = 0u; i < CTL; i++) {
            double mf = 0.5 * ((double)fl[i] + (double)fr[i]);
            double mi = (double)out_i[i] / 32768.0;
            double d = fabs(mf - mi);
            if (d > max_diff) max_diff = d;
        }
        printf("  int32 wrapper vs float32 mid parity max_diff=%.6f\n", max_diff);
        check("int32 wrapper matches float32 mid within 1 LSB", max_diff < 1e-4);
    }

    /* 4. All-28-Preset Legato, Retrigger & Polyphonic Chord RMS Audit */
    printf("\n[3] All-%u-Preset Legato / Retrigger / Poly Chord RMS Audit...\n",
           (unsigned)ENG_WIND_BOW.npresets);
    for (i = 0u; i < ENG_WIND_BOW.npresets; i++) {
        double r_leg, r_ret, r_chd, pk, dc;
        uint32_t nans, clips;
        render_f32_sequence(i, &r_leg, &r_ret, &r_chd, &pk, &dc, &nans, &clips);
        double avg_p = (r_leg + r_ret + r_chd) / 3.0;
        if (r_leg < min_rms) min_rms = r_leg;
        if (r_chd > max_rms) max_rms = r_chd;
        if (r_leg > max_rms) max_rms = r_leg;
        if (pk > global_peak) global_peak = pk;
        sum_rms += avg_p;
        total_nans += nans;
        total_clips += clips;

        printf("  P%02u %-14s [%-6s] leg=%.4f ret=%.4f chd=%.4f pk=%.4f dc=%+.5f nan=%u clp=%u\n",
               i, ENG_WIND_BOW.presets[i].name, WIND_BOW_CAT[i],
               r_leg, r_ret, r_chd, pk, dc, nans, clips);

        check("Preset zero NaN", nans == 0u);
        check("Preset zero clip", clips == 0u);
        check("Preset peak < 0.90", pk < 0.90);
        check("Preset legato RMS >= 0.09", r_leg >= 0.09);
        check("Preset avg RMS in 0.10..0.28", avg_p >= 0.10 && avg_p <= 0.28);
        check("Preset chord RMS <= 0.34", r_chd <= 0.34);
    }

    /* 4. Extreme Parameter Sweep & Continuous Vibrato Stability Audit */
    printf("\n[4] Extreme Parameter Sweep & Vibrato Stability Audit across all 4 Models...\n");
    {
        static const uint32_t model_pi[4] = { 0u, 7u, 14u, 20u };
        uint32_t m_idx;
        for (m_idx = 0u; m_idx < 4u; m_idx++) {
            track_t *t = &trk[0];
            uint32_t b, nan_s = 0u, clp_s = 0u;
            double max_jump = 0.0, prev_s = 0.0;
            host_init_track(0u, &ENG_WIND_BOW.presets[model_pi[m_idx]]);
            host_start_voice(t, 0u, 60u, 118u, 700u + m_idx);
            for (b = 0u; b < 600u; b++) {
                float u = (float)b / 599.0f;
                int16_t sweep = (int16_t)(u * 127.0f);
                t->p[P_E1] = (int16_t)(32 + (sweep * 95) / 127);
                t->p[P_E2] = sweep;
                t->p[P_E3] = (int16_t)(127 - sweep);
                t->p[P_E4] = sweep;
                t->p[P_E5] = (int16_t)(24 + (sweep * 103) / 127);
                t->p[P_E6] = sweep;
                t->p[P_E7] = sweep;
                t->at = (uint8_t)sweep;
                t->mw = (uint8_t)sweep;
                int32_t vib = (int32_t)(95.0 * sin(2.0 * 3.14159265358979 * 5.8 * (double)b * CTL / (double)FS));
                float bl[CTL] = {0}, br[CTL] = {0};
                vmod_t m;
                host_make_vmod(t, &t->v[0], &m, (int32_t)((u - 0.5f) * 32.0f * 256.0f), vib);
                wind_bow_render_f32(t, &t->v[0], bl, br, CTL, &m);
                for (i = 0u; i < CTL; i++) {
                    if (!isfinite(bl[i]) || !isfinite(br[i])) {
                        nan_s++;
                        continue;
                    }
                    if (fabs((double)bl[i]) >= 0.98 || fabs((double)br[i]) >= 0.98)
                        clp_s++;
                    if (b > 32u) {
                        double d = fabs((double)bl[i] - prev_s);
                        if (d > max_jump) max_jump = d;
                    }
                    prev_s = (double)bl[i];
                }
            }
            printf("  Model %u (%-8s): nans=%u clips=%u max_step_jump=%.4f\n",
                   m_idx, N_WIND_BOW_MODEL[m_idx], nan_s, clp_s, max_jump);
            check("Sweep zero NaN", nan_s == 0u);
            check("Sweep zero clip", clp_s == 0u);
            check("Sweep max adjacent step jump < 0.45", max_jump < 0.45);
        }
    }

    double overall_avg = sum_rms / (double)ENG_WIND_BOW.npresets;
    printf("\n=== SUMMARY ===\n");
    printf("Presets: %u | struct wind_bow_part_t: %u B | min_rms=%.4f avg_rms=%.4f max_rms=%.4f peak=%.4f\n",
           (unsigned)ENG_WIND_BOW.npresets, (unsigned)sizeof(wind_bow_part_t),
           min_rms, overall_avg, max_rms, global_peak);
    printf("Checks: %u passed, %u failed (total NaNs=%u, total clips=%u)\n",
           g_pass, g_fail, total_nans, total_clips);

    return (g_fail == 0u && total_nans == 0u && total_clips == 0u) ? 0 : 1;
}
