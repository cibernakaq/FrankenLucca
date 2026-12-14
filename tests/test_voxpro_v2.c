/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * Standalone Verification Suite for Lote 2 T2-A:
 *   Engine #52 VOX PRO v2 (ul_voxpro_state.h + eng_voxpro.c)
 *
 * Audits:
 *   1. Preset count (74 = 42 preserved + 32 new), polyphony (16), ED_CRV op 89 ABI roundtrip
 *   2. 5 Vocal Registers (CHEST, MIXED, HEAD, FALSETTO, FRY) distinct spectral centroids & subharmonic tilt
 *   3. Consonant VOT & Onset Articulations (NASAL, LIQUID, SIB, UNV_PLOS, VOI_PLOS, BREATHY)
 *   4. Diphthong sweeps (AI / AU / OU / IA spectral shift)
 *   5. Melisma onset/release pitch contours (SCOOP, GRACE_UP, GRACE_DN, FALL_OFF, FLIP_UP)
 *   6. 4-note & 8-note AUTO-SATB / SATB+OCT chords: stereo (L != R), 0 NaN, peak < 0.90
 *   7. All 74 presets: single-note legato/retrigger RMS in [0.10, 0.30], peak < 0.90, 0 NaN/clip, |DC| < 0.005
 *   8. Extreme parameter sweep stability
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
#include "../firmware/src/unleashed/lote09/ul_voxpro_state.h"
#include "../firmware/src/unleashed/lote09/eng_voxpro.c"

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

static uint8_t crv_rx[64];
static uint32_t crv_rx_len = 0u;
static void test_emit_b(uint8_t b)
{
    if (crv_rx_len < sizeof crv_rx)
        crv_rx[crv_rx_len++] = b;
}

static void host_init_track(uint32_t ti, uint32_t pi)
{
    track_t *t = &trk[ti];
    const preset_t *pr = &ENG_VOXPRO.presets[pi];
    uint32_t i;
    memset(t, 0, sizeof *t);
    memset(&ul_vxp2_cfg[ti], 0, sizeof ul_vxp2_cfg[ti]);
    ul_vxp2_preset_sync[ti] = 0u;
    t->engine   = ENGI_VOXPRO;
    t->eng_req  = ENGI_VOXPRO;
    t->preset   = (uint8_t)pi;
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
    vxp2_apply_preset(ti, pi);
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
    ENG_VOXPRO.note_on(t, v);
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

/* Compute DFT magnitude centroid (Hz) and high-band energy fraction (> 2.5 kHz) on a 1024-sample Hann window */
static void analyze_spectrum(const float *buf, uint32_t offset, uint32_t len, double *out_centroid_hz, double *out_hf_ratio, double *out_sub_ratio)
{
    const uint32_t N = 1024u;
    uint32_t k, n;
    double num = 0.0, den = 0.0, hf = 0.0, sub = 0.0;
    if (offset + N > len)
        offset = len > N ? (len - N) : 0u;
    for (k = 1u; k < N / 2u; k++) {
        double re = 0.0, im = 0.0;
        double w0 = 2.0 * 3.14159265358979323846 * (double)k / (double)N;
        for (n = 0u; n < N; n++) {
            double win = 0.5 * (1.0 - cos(2.0 * 3.14159265358979323846 * (double)n / (double)(N - 1u)));
            double x = (double)buf[offset + n] * win;
            re += x * cos(w0 * (double)n);
            im -= x * sin(w0 * (double)n);
        }
        double pwr = re * re + im * im;
        double f_hz = (double)k * (double)FS / (double)N;
        num += f_hz * pwr;
        den += pwr;
        if (f_hz >= 2500.0)
            hf += pwr;
        if (f_hz >= 100.0 && f_hz <= 170.0)
            sub += pwr;
    }
    *out_centroid_hz = (den > 1e-12) ? (num / den) : 0.0;
    *out_hf_ratio    = (den > 1e-12) ? (hf / den) : 0.0;
    *out_sub_ratio   = (den > 1e-12) ? (sub / den) : 0.0;
}

static double estimate_f0_hz(const float *buf, uint32_t start, uint32_t win, double f_expected)
{
    uint32_t lag_exp = (uint32_t)((double)FS / f_expected + 0.5);
    uint32_t lag_lo  = (lag_exp * 60u) / 100u;
    uint32_t lag_hi  = (lag_exp * 165u) / 100u;
    uint32_t lag, best_lag = lag_exp;
    double best_r = -1e9;
    if (lag_lo < 8u) lag_lo = 8u;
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

static void render_note_buf(uint32_t ti, uint8_t note, uint8_t vel, uint32_t nblk, uint32_t release_blk, float *out_l, float *out_r)
{
    track_t *t = &trk[ti];
    uint32_t b, i;
    host_start_voice(t, 0u, note, vel, 100u);
    for (b = 0u; b < nblk; b++) {
        if (release_blk > 0u && b == release_blk) {
            t->v[0].gate = 0u;
            t->v[0].stage = 3u;
        }
        float bl[CTL] = {0}, br[CTL] = {0};
        vmod_t m;
        host_make_vmod(t, &t->v[0], &m, 0, 0);
        voxpro_render_f32(t, &t->v[0], bl, br, CTL, &m);
        for (i = 0u; i < CTL; i++) {
            out_l[b * CTL + i] = bl[i];
            out_r[b * CTL + i] = br[i];
        }
    }
}

static void audit_preset(uint32_t pi, double *out_rms_leg, double *out_rms_ret, double *out_rms_chd,
                         double *out_peak, double *out_dc, uint32_t *out_nans, uint32_t *out_clips)
{
    const preset_t *pr = &ENG_VOXPRO.presets[pi];
    track_t *t = &trk[0];
    uint8_t mel_notes[4] = { 60u, 64u, 67u, 62u };
    uint32_t b, i, k;
    double sq_leg = 0.0, sq_ret = 0.0, sq_chd = 0.0, sum_dc = 0.0, pk = 0.0;
    uint64_t n_leg = 0u, n_ret = 0u, n_chd = 0u;
    uint32_t nans = 0u, clips = 0u;

    if (pr->e[0] == VXT_BASS || pr->e[0] == VXT_MONSTR || pr->pat == 8u) {
        mel_notes[0] = 43u; mel_notes[1] = 48u; mel_notes[2] = 50u; mel_notes[3] = 45u;
    } else if (pr->e[0] == VXT_SOPR || pr->e[0] == VXT_CHLD) {
        mel_notes[0] = 67u; mel_notes[1] = 72u; mel_notes[2] = 74u; mel_notes[3] = 71u;
    }

    host_init_track(0u, pi);

    /* Phase 1: Single-note sustained / legato melody (1024 blocks ~0.74s) */
    host_start_voice(t, 0u, mel_notes[0], 110u, 1u);
    for (b = 0u; b < 1024u; b++) {
        if (b == 256u || b == 512u || b == 768u) {
            uint8_t nxt = mel_notes[b / 256u];
            if (pr->mono) {
                t->v[0].note = nxt;
                t->v[0].pitch16 = (int32_t)nxt * 16;
                t->v[0].pitch_cur = t->v[0].pitch16;
                t->v[0].gate = 1u;
            } else {
                t->v[0].gate = 0u;
                t->v[0].stage = 3u;
                host_start_voice(t, (b / 256u) % 4u, nxt, 110u, 2u + b);
            }
        }
        float bl[CTL] = {0}, br[CTL] = {0};
        for (k = 0u; k < 4u; k++) {
            if (!t->v[k].active) continue;
            vmod_t m;
            host_make_vmod(t, &t->v[k], &m, 0, 0);
            voxpro_render_f32(t, &t->v[k], bl, br, CTL, &m);
        }
        for (i = 0u; i < CTL; i++) {
            float mono = 0.5f * (bl[i] + br[i]);
            if (!isfinite(bl[i]) || !isfinite(br[i])) { nans++; continue; }
            double al = fabs((double)bl[i]), ar = fabs((double)br[i]);
            if (al > pk) pk = al;
            if (ar > pk) pk = ar;
            if (al >= 0.98 || ar >= 0.98) clips++;
            sq_leg += (double)mono * (double)mono;
            sum_dc += (double)mono;
            n_leg++;
        }
    }

    /* Phase 2: Rapid staccato retriggers */
    host_init_track(0u, pi);
    for (b = 0u; b < 480u; b++) {
        if ((b % 120u) == 0u) {
            host_start_voice(t, 0u, (uint8_t)(mel_notes[0] + (b / 120u) * 2u), 116u, 50u + b);
        } else if ((b % 120u) == 75u) {
            t->v[0].gate = 0u;
            t->v[0].stage = 3u;
        }
        float bl[CTL] = {0}, br[CTL] = {0};
        vmod_t m;
        host_make_vmod(t, &t->v[0], &m, 0, 0);
        voxpro_render_f32(t, &t->v[0], bl, br, CTL, &m);
        for (i = 0u; i < CTL; i++) {
            float mono = 0.5f * (bl[i] + br[i]);
            if (!isfinite(bl[i]) || !isfinite(br[i])) { nans++; continue; }
            double al = fabs((double)bl[i]), ar = fabs((double)br[i]);
            if (al > pk) pk = al;
            if (ar > pk) pk = ar;
            if (al >= 0.98 || ar >= 0.98) clips++;
            sq_ret += (double)mono * (double)mono;
            n_ret++;
        }
    }

    /* Phase 3: 4-Note Chord */
    host_init_track(0u, pi);
    {
        uint8_t ch[4] = { 48u, 55u, 64u, 72u };
        for (k = 0u; k < 4u; k++)
            host_start_voice(t, k, ch[k], 106u, 200u + k);
        for (b = 0u; b < 640u; b++) {
            float bl[CTL] = {0}, br[CTL] = {0};
            for (k = 0u; k < 4u; k++) {
                vmod_t m;
                host_make_vmod(t, &t->v[k], &m, 0, 0);
                voxpro_render_f32(t, &t->v[k], bl, br, CTL, &m);
            }
            for (i = 0u; i < CTL; i++) {
                float mono = 0.5f * (bl[i] + br[i]);
                if (!isfinite(bl[i]) || !isfinite(br[i])) { nans++; continue; }
                double al = fabs((double)bl[i]), ar = fabs((double)br[i]);
                if (al > pk) pk = al;
                if (ar > pk) pk = ar;
                if (al >= 0.98 || ar >= 0.98) clips++;
                sq_chd += (double)mono * (double)mono;
                n_chd++;
            }
        }
    }

    *out_rms_leg = sqrt(sq_leg / (double)(n_leg ? n_leg : 1u));
    *out_rms_ret = sqrt(sq_ret / (double)(n_ret ? n_ret : 1u));
    *out_rms_chd = sqrt(sq_chd / (double)(n_chd ? n_chd : 1u));
    *out_peak    = pk;
    *out_dc      = sum_dc / (double)(n_leg ? n_leg : 1u);
    *out_nans    = nans;
    *out_clips   = clips;
}

int main(void)
{
    uint32_t i;
    printf("=== Engine #52 VOX PRO v2 (T2-A) Verification Suite ===\n");

    /* 1. Metadata, Preset Count & ED_CRV Op 89 */
    printf("[1] Metadata, Preset Table (74) & ED_CRV Op 89 ABI...\n");
    check("ENG_VOXPRO.npresets == 74", ENG_VOXPRO.npresets == 74u);
    check("ENG_VOXPRO.poly == 16", ENG_VOXPRO.poly == 16u);
    check("Preserved P00 == INIT", strcmp(ENG_VOXPRO.presets[0].name, "INIT") == 0);
    check("Preserved P41 == TALKBOX", strcmp(ENG_VOXPRO.presets[41].name, "TALKBOX") == 0);
    check("New P42 == OPERA SOPRANO", strcmp(ENG_VOXPRO.presets[42].name, "OPERA SOPRANO") == 0);
    check("New P73 == CHORAL STRINGS", strcmp(ENG_VOXPRO.presets[73].name, "CHORAL STRINGS") == 0);

    {
        uint8_t probe[1] = {89u};
        crv_rx_len = 0u;
        check("ED_CRV probe returns 1", voxpro_crv_handle(probe, 1u, test_emit_b) == 1);
        check("ED_CRV probe reply [89,1]", crv_rx_len == 2u && crv_rx[0] == 89u && crv_rx[1] == 1u);

        uint8_t set_f[5] = {89u, 1u, 0u, VXP2_F_POLY_MODE, VXP2_POLY_SATB};
        crv_rx_len = 0u;
        check("ED_CRV set_field", voxpro_crv_handle(set_f, 5u, test_emit_b) == 1);
        check("ED_CRV set_field applied", crv_rx_len == 16u && crv_rx[2] == 0u && ul_vxp2_cfg[0].poly_mode == VXP2_POLY_SATB);

        uint8_t sync_cmd[4] = {89u, 2u, 0u, 61u}; /* SATB CATH */
        crv_rx_len = 0u;
        check("ED_CRV preset_sync", voxpro_crv_handle(sync_cmd, 4u, test_emit_b) == 1);
        check("ED_CRV preset_sync P61", crv_rx_len == 16u && ul_vxp2_cfg[0].poly_mode == VXP2_POLY_SATB && ul_vxp2_cfg[0].reg_mode == VXP2_REG_HEAD);
    }

    /* 2. 5 Vocal Registers Spectral Distinction */
    printf("\n[2] 5 Vocal Registers Spectral Centroid & Subharmonic Audit (C4, AA)...\n");
    {
        static const char *const reg_names[5] = { "CHEST", "MIXED", "HEAD", "FALSETTO", "FRY" };
        double cent[5], hf[5], sub[5];
        float *bl = (float *)calloc(1024u * CTL, sizeof(float));
        float *br = (float *)calloc(1024u * CTL, sizeof(float));
        uint32_t r;
        for (r = 0u; r < 5u; r++) {
            host_init_track(0u, 0u);
            trk[0].p[P_E0] = VXT_TENR;
            trk[0].p[P_E1] = 0; /* AA */
            trk[0].p[P_E2] = 0;
            trk[0].p[P_E5] = 0;
            trk[0].p[P_E6] = (r == 4u) ? 90 : 0;
            trk[0].p[P_E7] = 0;
            ul_vxp2_cfg[0].reg_mode = (uint8_t)(r + 1u);
            render_note_buf(0u, 60u, 110u, 600u, 0u, bl, br);
            analyze_spectrum(bl, 6000u, 600u * CTL, &cent[r], &hf[r], &sub[r]);
            printf("  %-8s centroid=%7.1f Hz  hf_ratio=%.4f  sub_f0/2=%.4f\n",
                   reg_names[r], cent[r], hf[r], sub[r]);
        }
        check("CHEST brighter than HEAD", cent[0] > cent[2] + 80.0);
        check("MIXED brighter than FALSETTO", cent[1] > cent[3] + 80.0);
        check("HEAD brighter than FALSETTO", cent[2] > cent[3]);
        check("FRY has stronger f0/2 subharmonic than HEAD", sub[4] > sub[2] * 2.0);
        free(bl);
        free(br);
    }

    /* 3. Consonant VOT & Onset Articulations */
    printf("\n[3] Consonant VOT & Onset Articulation Audit...\n");
    {
        float *bl = (float *)calloc(600u * CTL, sizeof(float));
        float *br = (float *)calloc(600u * CTL, sizeof(float));
        double cent_sib = 0.0, hf_sib = 0.0, sub_sib = 0.0;
        double cent_nas = 0.0, hf_nas = 0.0, sub_nas = 0.0;
        uint32_t a;
        for (a = 1u; a < VXP2_ARTIC_N; a++) {
            host_init_track(0u, 0u);
            trk[0].p[P_E5] = 72;
            ul_vxp2_cfg[0].artic_type = (uint8_t)a;
            render_note_buf(0u, 60u, 110u, 400u, 0u, bl, br);
            double rms_early = 0.0, pk = 0.0;
            uint32_t nans = 0u;
            for (i = 0u; i < 400u * CTL; i++) {
                if (!isfinite(bl[i]) || !isfinite(br[i])) { nans++; continue; }
                double v = fabs((double)bl[i]);
                if (v > pk) pk = v;
                if (i < 4000u) rms_early += (double)bl[i] * (double)bl[i];
            }
            rms_early = sqrt(rms_early / 4000.0);
            printf("  Artic %u: early_rms=%.4f peak=%.4f nans=%u\n", a, rms_early, pk, nans);
            check("Articulation finite and bounded", nans == 0u && pk < 0.90 && rms_early > 0.01);
            if (a == VXP2_ARTIC_SIB)
                analyze_spectrum(bl, 400u, 400u * CTL, &cent_sib, &hf_sib, &sub_sib);
            if (a == VXP2_ARTIC_NASAL)
                analyze_spectrum(bl, 400u, 400u * CTL, &cent_nas, &hf_nas, &sub_nas);
        }
        printf("  SIB onset hf=%.4f vs NASAL onset hf=%.4f\n", hf_sib, hf_nas);
        check("S/SH onset has more HF frication than M/N nasal", hf_sib > hf_nas * 2.0);
        free(bl);
        free(br);
    }

    /* 4. Diphthong Vowel Morphs */
    printf("\n[4] Diphthong Vowel Sweep Audit (AI vs AU)...\n");
    {
        float *bl = (float *)calloc(1024u * CTL, sizeof(float));
        float *br = (float *)calloc(1024u * CTL, sizeof(float));
        double c_start, c_end, hf_s, hf_e, sub_d;

        host_init_track(0u, 0u);
        trk[0].p[P_E2] = 48;
        ul_vxp2_cfg[0].diphthong_id = VXP2_DIPH_AI;
        render_note_buf(0u, 60u, 110u, 800u, 0u, bl, br);
        analyze_spectrum(bl, 1500u, 800u * CTL, &c_start, &hf_s, &sub_d);
        analyze_spectrum(bl, 16000u, 800u * CTL, &c_end, &hf_e, &sub_d);
        printf("  AI: early_cent=%.1f Hz -> late_cent=%.1f Hz\n", c_start, c_end);
        check("Diphthong AI shifts centroid", fabs(c_end - c_start) > 40.0);

        host_init_track(0u, 0u);
        trk[0].p[P_E2] = 48;
        ul_vxp2_cfg[0].diphthong_id = VXP2_DIPH_AU;
        render_note_buf(0u, 60u, 110u, 800u, 0u, bl, br);
        analyze_spectrum(bl, 1500u, 800u * CTL, &c_start, &hf_s, &sub_d);
        analyze_spectrum(bl, 16000u, 800u * CTL, &c_end, &hf_e, &sub_d);
        printf("  AU: early_cent=%.1f Hz -> late_cent=%.1f Hz\n", c_start, c_end);
        check("Diphthong AU lowers centroid (AA -> OO)", c_end < c_start - 40.0);

        free(bl);
        free(br);
    }

    /* 5. Melisma Onset & Release Pitch Envelopes */
    printf("\n[5] Melisma Onset & Release Pitch Bend Audit...\n");
    {
        float *bl = (float *)calloc(1024u * CTL, sizeof(float));
        float *br = (float *)calloc(1024u * CTL, sizeof(float));

        /* SCOOP onset */
        host_init_track(0u, 0u);
        trk[0].p[P_E7] = 0;
        ul_vxp2_cfg[0].melisma_in = VXP2_MEL_IN_SCOOP;
        ul_vxp2_cfg[0].melisma_amt = 100u;
        render_note_buf(0u, 60u, 110u, 700u, 0u, bl, br);
        double f_early = estimate_f0_hz(bl, 600u, 1024u, 230.0);
        double f_late  = estimate_f0_hz(bl, 14000u, 1024u, 261.63);
        printf("  SCOOP: early_f0=%.1f Hz -> steady_f0=%.1f Hz\n", f_early, f_late);
        check("SCOOP starts below steady pitch and settles near C4", f_early < f_late - 10.0 && fabs(f_late - 261.63) < 6.0);

        /* GRACE_DN onset */
        host_init_track(0u, 0u);
        trk[0].p[P_E7] = 0;
        ul_vxp2_cfg[0].melisma_in = VXP2_MEL_IN_GRACE_DN;
        ul_vxp2_cfg[0].melisma_amt = 100u;
        render_note_buf(0u, 60u, 110u, 700u, 0u, bl, br);
        f_early = estimate_f0_hz(bl, 600u, 1024u, 295.0);
        f_late  = estimate_f0_hz(bl, 14000u, 1024u, 261.63);
        printf("  GRACE_DN: early_f0=%.1f Hz -> steady_f0=%.1f Hz\n", f_early, f_late);
        check("GRACE_DN starts above steady pitch and settles near C4", f_early > f_late + 10.0 && fabs(f_late - 261.63) < 6.0);

        /* FALL_OFF release */
        host_init_track(0u, 0u);
        trk[0].p[P_E7] = 0;
        trk[0].p[P_REL] = 90;
        ul_vxp2_cfg[0].melisma_out = VXP2_MEL_OUT_FALL_OFF;
        ul_vxp2_cfg[0].melisma_amt = 100u;
        render_note_buf(0u, 60u, 110u, 700u, 350u, bl, br);
        double f_sust = estimate_f0_hz(bl, 8000u, 1024u, 261.63);
        double f_rel  = estimate_f0_hz(bl, 350u * CTL + 3200u, 1024u, 220.0);
        printf("  FALL_OFF: sust_f0=%.1f Hz -> rel_f0=%.1f Hz\n", f_sust, f_rel);
        check("FALL_OFF drops pitch during release", f_rel < f_sust - 12.0);

        /* FLIP_UP release */
        host_init_track(0u, 0u);
        trk[0].p[P_E7] = 0;
        trk[0].p[P_REL] = 90;
        ul_vxp2_cfg[0].melisma_out = VXP2_MEL_OUT_FLIP_UP;
        ul_vxp2_cfg[0].melisma_amt = 100u;
        render_note_buf(0u, 60u, 110u, 700u, 350u, bl, br);
        f_sust = estimate_f0_hz(bl, 8000u, 1024u, 261.63);
        f_rel  = estimate_f0_hz(bl, 350u * CTL + 2400u, 1024u, 330.0);
        printf("  FLIP_UP: sust_f0=%.1f Hz -> rel_f0=%.1f Hz\n", f_sust, f_rel);
        check("FLIP_UP lifts pitch during release", f_rel > f_sust + 15.0);

        free(bl);
        free(br);
    }

    /* 6. 4-Note & 8-Note AUTO-SATB / SATB+OCT Stereo Choral Chords */
    printf("\n[6] 4-Note & 8-Note AUTO-SATB Stereo Choral Audit...\n");
    {
        static const uint8_t satb4[4] = { 48u, 57u, 67u, 76u };
        static const uint8_t satb8[8] = { 45u, 48u, 55u, 60u, 64u, 67u, 72u, 79u };
        uint32_t pass_idx;
        for (pass_idx = 0u; pass_idx < 2u; pass_idx++) {
            uint32_t nv = (pass_idx == 0u) ? 4u : 8u;
            const uint8_t *notes = (pass_idx == 0u) ? satb4 : satb8;
            host_init_track(0u, 61u); /* SATB CATH */
            if (pass_idx == 1u)
                ul_vxp2_cfg[0].poly_mode = VXP2_POLY_SATB_OCT;
            for (i = 0u; i < nv; i++)
                host_start_voice(&trk[0], i, notes[i], 108u, 500u + i);
            double sq_l = 0.0, sq_r = 0.0, diff_lr = 0.0, pk = 0.0;
            uint32_t nans = 0u, clips = 0u, b, k;
            for (b = 0u; b < 600u; b++) {
                float bl[CTL] = {0}, br[CTL] = {0};
                for (k = 0u; k < nv; k++) {
                    vmod_t m;
                    host_make_vmod(&trk[0], &trk[0].v[k], &m, 0, 0);
                    voxpro_render_f32(&trk[0], &trk[0].v[k], bl, br, CTL, &m);
                }
                for (k = 0u; k < CTL; k++) {
                    if (!isfinite(bl[k]) || !isfinite(br[k])) { nans++; continue; }
                    double al = fabs((double)bl[k]), ar = fabs((double)br[k]);
                    if (al > pk) pk = al;
                    if (ar > pk) pk = ar;
                    if (al >= 0.98 || ar >= 0.98) clips++;
                    sq_l += (double)bl[k] * (double)bl[k];
                    sq_r += (double)br[k] * (double)br[k];
                    double d = fabs((double)bl[k] - (double)br[k]);
                    if (d > diff_lr) diff_lr = d;
                }
            }
            double rms_l = sqrt(sq_l / (double)(600u * CTL));
            double rms_r = sqrt(sq_r / (double)(600u * CTL));
            printf("  %u-voice SATB: rmsL=%.4f rmsR=%.4f pk=%.4f max|L-R|=%.4f nan=%u clp=%u\n",
                   nv, rms_l, rms_r, pk, diff_lr, nans, clips);
            check("SATB stereo L != R", diff_lr > 0.02);
            check("SATB zero NaN/clip & peak < 0.90", nans == 0u && clips == 0u && pk < 0.90);
            check("SATB healthy RMS", rms_l >= 0.12 && rms_r >= 0.12);
        }
    }

    /* 7. All 74 Presets Audit */
    printf("\n[7] All-%u-Preset Audio Quality & RMS Audit...\n", N_VOXPRO_PRESETS);
    {
        double min_leg = 99.0, max_leg = 0.0, sum_leg = 0.0, max_pk = 0.0;
        uint32_t tot_nan = 0u, tot_clp = 0u;
        for (i = 0u; i < N_VOXPRO_PRESETS; i++) {
            double r_leg, r_ret, r_chd, pk, dc;
            uint32_t nans, clips;
            audit_preset(i, &r_leg, &r_ret, &r_chd, &pk, &dc, &nans, &clips);
            if (r_leg < min_leg) min_leg = r_leg;
            if (r_leg > max_leg) max_leg = r_leg;
            if (pk > max_pk) max_pk = pk;
            sum_leg += r_leg;
            tot_nan += nans;
            tot_clp += clips;
            printf("  P%02u %-12s leg=%.4f ret=%.4f chd=%.4f pk=%.4f dc=%+.5f nan=%u clp=%u\n",
                   i, ENG_VOXPRO.presets[i].name, r_leg, r_ret, r_chd, pk, dc, nans, clips);
            check("Preset zero NaN", nans == 0u);
            check("Preset zero clip", clips == 0u);
            check("Preset peak < 0.90", pk < 0.90);
            check("Preset single-note RMS in [0.10, 0.30]", r_leg >= 0.10 && r_leg <= 0.30);
            check("Preset |DC| < 0.005", fabs(dc) < 0.005);
        }
        printf("  Summary 74 presets: min_leg=%.4f avg_leg=%.4f max_leg=%.4f max_pk=%.4f nans=%u clp=%u\n",
               min_leg, sum_leg / (double)N_VOXPRO_PRESETS, max_leg, max_pk, tot_nan, tot_clp);
    }

    /* 8. Extreme Parameter Sweep Stability */
    printf("\n[8] Extreme Parameter Sweep Stability across 5 Registers...\n");
    {
        uint32_t r;
        for (r = 1u; r <= 5u; r++) {
            uint32_t b, nans = 0u, clp = 0u;
            double max_jump = 0.0, prev = 0.0;
            host_init_track(0u, 0u);
            ul_vxp2_cfg[0].reg_mode = (uint8_t)r;
            ul_vxp2_cfg[0].vib_depth = 64u;
            ul_vxp2_cfg[0].vib_rate = 64u;
            host_start_voice(&trk[0], 0u, 60u, 118u, 900u + r);
            for (b = 0u; b < 500u; b++) {
                float u = (float)b / 499.0f;
                int16_t sw = (int16_t)(u * 127.0f);
                trk[0].p[P_E1] = sw;
                trk[0].p[P_E3] = (int16_t)(sw / 2);
                trk[0].p[P_E4] = (int16_t)(24 + (sw * 80) / 127);
                trk[0].p[P_E6] = (r == 5u) ? sw : 0;
                trk[0].p[P_E7] = sw;
                trk[0].mw = (uint8_t)sw;
                float bl[CTL] = {0}, br[CTL] = {0};
                vmod_t m;
                host_make_vmod(&trk[0], &trk[0].v[0], &m, (int32_t)((u - 0.5f) * 24.0f * 256.0f), 0);
                voxpro_render_f32(&trk[0], &trk[0].v[0], bl, br, CTL, &m);
                for (i = 0u; i < CTL; i++) {
                    if (!isfinite(bl[i]) || !isfinite(br[i])) { nans++; continue; }
                    if (fabs((double)bl[i]) >= 0.98 || fabs((double)br[i]) >= 0.98) clp++;
                    if (b > 24u) {
                        double d = fabs((double)bl[i] - prev);
                        if (d > max_jump) max_jump = d;
                    }
                    prev = (double)bl[i];
                }
            }
            printf("  Reg %u sweep: nans=%u clp=%u max_jump=%.4f\n", r, nans, clp, max_jump);
            check("Sweep zero NaN/clip & smooth", nans == 0u && clp == 0u && max_jump < 0.45);
        }
    }

    /* 9. Legacy Fixed-Point vxp_render Fallback Parity Check */
    printf("\n[9] Legacy Fixed-Point vxp_render Fallback Check...\n");
    {
        int32_t out_i[CTL] = {0};
        vmod_t m;
        host_init_track(0u, 0u);
        host_start_voice(&trk[0], 0u, 60u, 110u, 1000u);
        for (i = 0u; i < 64u; i++) {
            memset(out_i, 0, sizeof out_i);
            host_make_vmod(&trk[0], &trk[0].v[0], &m, 0, 0);
            vxp_render(&trk[0], &trk[0].v[0], out_i, CTL, &m);
        }
        double sq = 0.0;
        for (i = 0u; i < CTL; i++)
            sq += (double)out_i[i] * (double)out_i[i];
        double rms_i = sqrt(sq / (double)CTL) / 32768.0;
        printf("  vxp_render fallback rms=%.4f\n", rms_i);
        check("vxp_render fallback produces healthy audio", rms_i > 0.04 && rms_i < 0.50);
    }

    printf("\n=== SUMMARY: %u passed, %u failed ===\n", g_pass, g_fail);
    return g_fail == 0u ? 0 : 1;
}
