/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * Standalone Compile-Check, DSP Verification & 32-Preset RMS Sanity Test Suite
 * for Wave 5 T4-C: Engine #73 TEXTURA (ENG_TEXTURA, ENGI_TEXTURA = 73u)
 */
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <math.h>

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
#include "../firmware/src/unleashed/ul_f32_bus.h"

/* Standalone host ENG_MEM pool matching firmware/src/engines.c without modifying engines.c */
#define ENG_MEM_PART 34816u
static union {
    uint64_t align;
    uint8_t b[ENG_MEM_PART];
} test_eng_mem[NPART];
#define ENG_MEM(p) ((void *)test_eng_mem[p].b)
#define ENG_MEM_FITS(name, size) _Static_assert((size) <= ENG_MEM_PART, name " state over ENG_MEM_PART")

/* Link stubs for symbols declared in unleashed_dsp.h / parts_ul.c */
static void part_silence_track(uint32_t ti) { (void)ti; }
static void ul_duck_hit(void) {}
static uint32_t beat_samples(void) { return 22050u; }
static uint32_t voices_busy(void) { return 0u; }

#include "../firmware/src/unleashed/wave5/eng_textura.c"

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

static int is_finite_f(float x)
{
    return (x == x) && (x <= 1e30f) && (x >= -1e30f);
}

static void host_init_track(uint32_t ti, const preset_t *pr)
{
    track_t *t = &trk[ti];
    uint32_t i;
    memset(t, 0, sizeof *t);
    memset(test_eng_mem[ti % NPART].b, 0, ENG_MEM_PART);
    t->engine  = ENGI_TEXTURA;
    t->eng_req = ENGI_TEXTURA;
    t->p[P_LEVEL] = 100;
    t->p[P_PAN]   = 0;
    t->p[P_FTYPE] = 0;
    for (i = 0; i < 8u; i++)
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
    ENG_TEXTURA.note_on(t, v);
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
    {
        int32_t envq15 = v->env >> 9;
        m->envq15  = envq15;
        m->amp0    = v->env_out;
        m->amp1    = mulq15(envq15, (int32_t)v->vel * 258);
        v->env_out = m->amp1;
        m->pitch16 = clamp(v->pitch_cur, 0, 2047);
        m->inc     = pitch_inc((uint32_t)m->pitch16);
        m->fine    = v->fine;
        m->cutoff  = (64 << 8) + ((envq15 * t->p[P_ED_FLT]) >> 7);
        m->shape   = (64 << 8);
    }
}

static void render_voice_f32_blocks(track_t *t, uint32_t vi, float *dst_l, float *dst_r, uint32_t nblocks)
{
    uint32_t b, i;
    for (b = 0; b < nblocks; b++) {
        vmod_t m;
        float blk_l[CTL], blk_r[CTL];
        memset(&m, 0, sizeof m);
        host_step_env(t, &t->v[vi], &m);
        for (i = 0; i < CTL; i++)
            blk_l[i] = blk_r[i] = 0.0f;
        if (t->v[vi].active || m.amp0 > 0)
            textura_render_f32(t, &t->v[vi], blk_l, blk_r, CTL, &m);
        for (i = 0; i < CTL; i++) {
            dst_l[b * CTL + i] = blk_l[i];
            dst_r[b * CTL + i] = blk_r[i];
        }
    }
}

typedef struct {
    float rms_l;
    float rms_r;
    float rms;
    float peak;
    float dc;
    float stereo_diff;
    uint32_t nans;
    uint32_t clips;
} audio_stats_t;

static audio_stats_t measure_stereo(const float *l, const float *r, uint32_t n)
{
    audio_stats_t st;
    double sq_l = 0.0, sq_r = 0.0, sum = 0.0, diff_sq = 0.0;
    uint32_t i;
    memset(&st, 0, sizeof st);
    for (i = 0; i < n; i++) {
        float xl = l[i], xr = r[i];
        if (!is_finite_f(xl) || !is_finite_f(xr)) {
            st.nans++;
            continue;
        }
        float axl = fabsf(xl), axr = fabsf(xr);
        if (axl > st.peak) st.peak = axl;
        if (axr > st.peak) st.peak = axr;
        if (axl >= 0.98f || axr >= 0.98f)
            st.clips++;
        sq_l += (double)xl * (double)xl;
        sq_r += (double)xr * (double)xr;
        sum  += 0.5 * ((double)xl + (double)xr);
        diff_sq += (double)(xl - xr) * (double)(xl - xr);
    }
    st.rms_l = (float)sqrt(sq_l / (double)n);
    st.rms_r = (float)sqrt(sq_r / (double)n);
    st.rms   = (float)sqrt(0.5 * (sq_l + sq_r) / (double)n);
    st.dc    = (float)(sum / (double)n);
    st.stereo_diff = (float)sqrt(diff_sq / (double)n);
    return st;
}

/* 1. Metadata, Struct Size, Exports & Categories */
static void test_metadata(void)
{
    uint32_t i;
    int has_init = 0, cats_valid = 1;
    printf("=== 1. Metadata, ENG_MEM, Exports & Categories ===\n");
    printf("  sizeof(textura_part_t) = %u B (limit %u B)\n",
           (unsigned)sizeof(textura_part_t), (unsigned)ENG_MEM_PART);
    check("sizeof(textura_part_t) <= 34816u", sizeof(textura_part_t) <= 34816u);
    check("ENG_TEXTURA.name == TEXTURA", strcmp(ENG_TEXTURA.name, "TEXTURA") == 0);
    check("ENG_TEXTURA.npresets == 44", ENG_TEXTURA.npresets == 44u);
    check("ENG_TEXTURA.poly == 16", ENG_TEXTURA.poly == 16u);
    check("ENG_TEXTURA.mem == sizeof(textura_part_t)", ENG_TEXTURA.mem == (uint16_t)sizeof(textura_part_t));
    check("ENG_TEXTURA hooks non-null", ENG_TEXTURA.note_on != NULL && ENG_TEXTURA.render != NULL);
    check("NELEM(TEXTURA_CAT) == 44", NELEM(TEXTURA_CAT) == 44u);
    check("ENG_TEXTURA.edit[0] == BIOME", strcmp(ENG_TEXTURA.edit[0].label, "BIOME") == 0);
    check("ENG_TEXTURA.edit[1] == DENS", strcmp(ENG_TEXTURA.edit[1].label, "DENS") == 0);
    check("ENG_TEXTURA.edit[2] == TONETRK", strcmp(ENG_TEXTURA.edit[2].label, "TONETRK") == 0);
    check("ENG_TEXTURA.edit[7] == SPREAD", strcmp(ENG_TEXTURA.edit[7].label, "SPREAD") == 0);

    for (i = 0; i < ENG_TEXTURA.npresets; i++) {
        if (strcmp(ENG_TEXTURA.presets[i].name, "INIT") == 0)
            has_init = 1;
        if (!TEXTURA_CAT[i] || !TEXTURA_CAT[i][0])
            cats_valid = 0;
    }
    check("Zero INIT presets", !has_init);
    check("All 32 TEXTURA_CAT entries non-empty", cats_valid);

    /* Verify ENG_RENDER_F32 side-table registration works cleanly */
    if (ENGI_TEXTURA < NENGINES) {
        UL_REG_RENDER_F32(ENGI_TEXTURA, textura_render_f32);
        check("ENG_RENDER_F32[ENGI_TEXTURA] registered", ENG_RENDER_F32[ENGI_TEXTURA] == textura_render_f32);
    }
}

/* 2. All 8 Biomes: Stereo Decorrelation, Stability & Non-Silence */
static void test_all_biomes(void)
{
    enum { NBLK = 1400u, NSAMP = NBLK * CTL }; /* ~1.016 s @ 44.1 kHz */
    static float buf_l[NSAMP], buf_r[NSAMP];
    uint32_t b;
    printf("\n=== 2. All 8 Biomes (Stereo Render F32) ===\n");
    for (b = 0; b < TX_BIOME_N; b++) {
        preset_t pr;
        memset(&pr, 0, sizeof pr);
        pr.name = TEXTURA_BIOME_NAMES[b];
        pr.e[0] = (int8_t)b;
        pr.e[1] = 72;
        pr.e[2] = 28;
        pr.e[3] = 78;
        pr.e[4] = 72;
        pr.e[5] = 52;
        pr.e[6] = 60;
        pr.e[7] = 88;
        pr.env[0] = 4; pr.env[1] = 90; pr.env[2] = 114; pr.env[3] = 60;
        host_init_track(0u, &pr);
        host_start_voice(&trk[0], 0u, 60u, 118u, b + 1u);
        render_voice_f32_blocks(&trk[0], 0u, buf_l, buf_r, NBLK);
        audio_stats_t st = measure_stereo(buf_l, buf_r, NSAMP);
        printf("  BIOME %u (%-6s): rms=%.4f (L=%.4f R=%.4f) pk=%.4f st_diff=%.4f nan=%u clip=%u\n",
               b, TEXTURA_BIOME_NAMES[b], st.rms, st.rms_l, st.rms_r, st.peak, st.stereo_diff, st.nans, st.clips);
        char msg[96];
        sprintf(msg, "Biome %s valid & calibrated", TEXTURA_BIOME_NAMES[b]);
        check(msg, st.nans == 0u && st.clips == 0u && st.rms >= 0.10f && st.rms <= 0.28f && st.peak < 0.90f && st.stereo_diff > 0.01f);
    }
}

/* 3. TONE_TRACK 0% (Pure Unpitched Foley) vs 100% (Playable Pitched Harmonic Soundscape) */
static double dft_mag_at(const float *buf, uint32_t start, uint32_t len, float freq_hz)
{
    double re = 0.0, im = 0.0;
    double w = 2.0 * 3.14159265358979323846 * (double)freq_hz / (double)FS;
    uint32_t i;
    for (i = 0; i < len; i++) {
        double x = (double)buf[start + i];
        re += x * cos(w * (double)i);
        im += x * sin(w * (double)i);
    }
    return sqrt(re * re + im * im) / (double)len;
}

static void test_tone_track(void)
{
    enum { NBLK = 1400u, NSAMP = NBLK * CTL };
    static float buf_l[NSAMP], buf_r[NSAMP];
    preset_t pr;
    memset(&pr, 0, sizeof pr);
    pr.name = "TONETRK_CHK";
    pr.e[0] = TX_BIOME_RAIN;
    pr.e[1] = 64; pr.e[2] = 127; pr.e[3] = 80; pr.e[4] = 80; pr.e[5] = 72; pr.e[6] = 32; pr.e[7] = 64;
    pr.env[0] = 0; pr.env[1] = 96; pr.env[2] = 120; pr.env[3] = 60;

    printf("\n=== 3. TONE_TRACK Pitch Tracking (0%% Foley vs 100%% Harmonic) ===\n");
    /* Note 57 (A3 = 220 Hz) vs Note 69 (A4 = 440 Hz) at TONE_TRACK = 100% */
    host_init_track(0u, &pr);
    host_start_voice(&trk[0], 0u, 57u, 120u, 10u);
    render_voice_f32_blocks(&trk[0], 0u, buf_l, buf_r, NBLK);
    double e220_n57 = dft_mag_at(buf_l, 8000u, 16384u, 220.0f);
    double e440_n57 = dft_mag_at(buf_l, 8000u, 16384u, 440.0f);

    host_init_track(0u, &pr);
    host_start_voice(&trk[0], 0u, 69u, 120u, 11u);
    render_voice_f32_blocks(&trk[0], 0u, buf_l, buf_r, NBLK);
    double e440_n69 = dft_mag_at(buf_l, 8000u, 16384u, 440.0f);

    /* At TONE_TRACK = 0% (pure unpitched foley), note 57 vs note 69 RMS should stay consistent & non-tonal */
    pr.e[2] = 0;
    host_init_track(0u, &pr);
    host_start_voice(&trk[0], 0u, 57u, 120u, 12u);
    render_voice_f32_blocks(&trk[0], 0u, buf_l, buf_r, NBLK);
    double e220_foley = dft_mag_at(buf_l, 8000u, 16384u, 220.0f);

    printf("  TONE=127: A3(220Hz)=%.4f A4(440Hz)=%.4f (on A3), A4(440Hz)=%.4f (on A4) | TONE=0: 220Hz=%.4f\n",
           e220_n57, e440_n57, e440_n69, e220_foley);
    check("TONE_TRACK 100% locks fundamental pitch to MIDI note", e220_n57 > e220_foley * 2.0 && e440_n69 > e220_foley * 2.0);
}

/* 4. Real-Time Parameter Sweeps, Corner Stress & Biome Morphing */
static void test_sweeps_and_corners(void)
{
    enum { NBLK = 1500u, NSAMP = NBLK * CTL };
    static float buf_l[NSAMP], buf_r[NSAMP];
    preset_t pr;
    uint32_t b, i;
    printf("\n=== 4. Parameter Sweeps, Corner Cases & Biome Morphing ===\n");
    pr = TEXTURA_PRESETS[2]; /* HARMONIC RAIN */
    host_init_track(0u, &pr);
    host_start_voice(&trk[0], 0u, 60u, 127u, 20u);

    for (b = 0; b < NBLK; b++) {
        vmod_t m;
        float blk_l[CTL], blk_r[CTL];
        memset(&m, 0, sizeof m);
        /* Sweep all 7 continuous parameters and switch biome mid-note */
        trk[0].p[P_E0] = (int16_t)((b * TX_BIOME_N) / NBLK);
        trk[0].p[P_E1] = (int16_t)((b * 127u) / NBLK);
        trk[0].p[P_E2] = (int16_t)(127u - (b * 127u) / NBLK);
        trk[0].p[P_E3] = (int16_t)((b * 127u) / NBLK);
        trk[0].p[P_E4] = (int16_t)(16u + (b * 111u) / NBLK);
        trk[0].p[P_E5] = (int16_t)((b * 127u) / NBLK);
        trk[0].p[P_E6] = (int16_t)((b * 127u) / NBLK);
        trk[0].p[P_E7] = (int16_t)((b * 127u) / NBLK);

        host_step_env(&trk[0], &trk[0].v[0], &m);
        for (i = 0; i < CTL; i++) blk_l[i] = blk_r[i] = 0.0f;
        textura_render_f32(&trk[0], &trk[0].v[0], blk_l, blk_r, CTL, &m);
        for (i = 0; i < CTL; i++) {
            buf_l[b * CTL + i] = blk_l[i];
            buf_r[b * CTL + i] = blk_r[i];
        }
    }
    audio_stats_t st = measure_stereo(buf_l, buf_r, NSAMP);
    float max_step = 0.0f;
    for (i = 1; i < NSAMP; i++) {
        float dl = fabsf(buf_l[i] - buf_l[i - 1u]);
        float dr = fabsf(buf_r[i] - buf_r[i - 1u]);
        if (dl > max_step) max_step = dl;
        if (dr > max_step) max_step = dr;
    }
    printf("  Sweep + Biome switch: rms=%.4f pk=%.4f max_step=%.4f nan=%u clip=%u\n",
           st.rms, st.peak, max_step, st.nans, st.clips);
    check("Sweep + Biome switch click-free & bounded", st.nans == 0u && st.clips == 0u && st.peak < 0.90f && max_step < 0.45f);

    /* Extreme corners: all 0s and all 127s */
    memset(&pr, 0, sizeof pr);
    pr.env[0] = 0; pr.env[1] = 64; pr.env[2] = 127; pr.env[3] = 40;
    host_init_track(0u, &pr);
    host_start_voice(&trk[0], 0u, 24u, 127u, 21u);
    render_voice_f32_blocks(&trk[0], 0u, buf_l, buf_r, 500u);
    audio_stats_t st_min = measure_stereo(buf_l, buf_r, 500u * CTL);
    check("All-0 corner safe (0 NaN, 0 clip)", st_min.nans == 0u && st_min.clips == 0u);

    for (i = 0; i < 8u; i++) pr.e[i] = 127;
    pr.e[0] = TX_BIOME_URBAN;
    host_init_track(0u, &pr);
    host_start_voice(&trk[0], 0u, 96u, 127u, 22u);
    render_voice_f32_blocks(&trk[0], 0u, buf_l, buf_r, 500u);
    audio_stats_t st_max = measure_stereo(buf_l, buf_r, 500u * CTL);
    printf("  All-127 corner: rms=%.4f pk=%.4f nan=%u clip=%u\n", st_max.rms, st_max.peak, st_max.nans, st_max.clips);
    check("All-127 corner safe (0 NaN, 0 clip, peak<0.90)", st_max.nans == 0u && st_max.clips == 0u && st_max.peak < 0.90f);
}

/* 5. 16-Voice Polyphony + int16 Fallback Wrapper Parity */
static void test_poly_and_int16_wrapper(void)
{
    enum { NBLK = 400u, NSAMP = NBLK * CTL };
    static float mix_l[NSAMP], mix_r[NSAMP];
    static float w_l[NSAMP], w_r[NSAMP];
    uint32_t v, b, i;
    const uint8_t notes[16] = { 48, 52, 55, 60, 62, 64, 67, 69, 71, 72, 74, 76, 79, 81, 83, 84 };

    printf("\n=== 5. 16-Voice Polyphony & int16 Wrapper Parity ===\n");
    host_init_track(0u, &TEXTURA_PRESETS[2]); /* HARMONIC RAIN */
    for (v = 0; v < TEXTURA_POLY; v++)
        host_start_voice(&trk[0], v, notes[v], 96u, 100u + v);

    memset(mix_l, 0, sizeof mix_l);
    memset(mix_r, 0, sizeof mix_r);
    for (b = 0; b < NBLK; b++) {
        for (v = 0; v < TEXTURA_POLY; v++) {
            vmod_t m;
            float bl[CTL], br[CTL];
            memset(&m, 0, sizeof m);
            host_step_env(&trk[0], &trk[0].v[v], &m);
            for (i = 0; i < CTL; i++) bl[i] = br[i] = 0.0f;
            textura_render_f32(&trk[0], &trk[0].v[v], bl, br, CTL, &m);
            for (i = 0; i < CTL; i++) {
                mix_l[b * CTL + i] += bl[i];
                mix_r[b * CTL + i] += br[i];
            }
        }
    }
    audio_stats_t st16 = measure_stereo(mix_l, mix_r, NSAMP);
    printf("  16-voice poly mix: rms=%.4f pk=%.4f nan=%u\n", st16.rms, st16.peak, st16.nans);
    check("16-voice polyphony finite and active", st16.nans == 0u && st16.rms > 0.10f);

    /* Compare int16 wrapper (textura_render) against direct f32 on identical seed */
    host_init_track(0u, &TEXTURA_PRESETS[16]); /* MOUNTAIN BROK */
    host_start_voice(&trk[0], 0u, 60u, 118u, 777u);
    render_voice_f32_blocks(&trk[0], 0u, w_l, w_r, NBLK);
    audio_stats_t st_f32 = measure_stereo(w_l, w_r, NSAMP);

    host_init_track(0u, &TEXTURA_PRESETS[16]);
    host_start_voice(&trk[0], 0u, 60u, 118u, 777u);
    static float i16_l[NSAMP], i16_r[NSAMP];
    for (b = 0; b < NBLK; b++) {
        vmod_t m;
        int32_t out_mid[CTL];
        int32_t *vside = ul_voice_side_ptr();
        memset(&m, 0, sizeof m);
        host_step_env(&trk[0], &trk[0].v[0], &m);
        memset(out_mid, 0, sizeof out_mid);
        if (vside) memset(vside, 0, sizeof(int32_t) * CTL);
        ul_vside_on = 0u;
        ENG_TEXTURA.render(&trk[0], &trk[0].v[0], out_mid, CTL, &m);
        for (i = 0; i < CTL; i++) {
            float mid  = (float)out_mid[i] * (1.0f / 32768.0f);
            float side = (ul_vside_on && vside) ? ((float)vside[i] * (1.0f / 32768.0f)) : 0.0f;
            i16_l[b * CTL + i] = mid - side;
            i16_r[b * CTL + i] = mid + side;
        }
    }
    audio_stats_t st_i16 = measure_stereo(i16_l, i16_r, NSAMP);
    double max_err = 0.0;
    for (i = 0; i < NSAMP; i++) {
        double el = fabs((double)w_l[i] - (double)i16_l[i]);
        double er = fabs((double)w_r[i] - (double)i16_r[i]);
        if (el > max_err) max_err = el;
        if (er > max_err) max_err = er;
    }
    printf("  int16 wrapper parity: f32_rms=%.4f i16_rms=%.4f max_err=%.2e st_diff=%.4f\n",
           st_f32.rms, st_i16.rms, max_err, st_i16.stereo_diff);
    check("int16 wrapper matches f32 stereo within quantization", max_err < 1e-4 && st_i16.stereo_diff > 0.01f);
}

/* 6. All 32 Factory Presets RMS & Peak Audit */
static void test_all_32_presets(void)
{
    enum { NBLK = 1400u, NSAMP = NBLK * CTL }; /* ~1.016 s */
    static float buf_l[NSAMP], buf_r[NSAMP];
    uint32_t p;
    float min_rms = 1e9f, max_rms = 0.0f, sum_rms = 0.0f, max_pk = 0.0f;
    uint32_t silent = 0u, out_of_band = 0u, nans = 0u, clips = 0u;

    printf("\n=== 6. All 32 Factory Presets RMS & Peak Calibration Audit ===\n");
    for (p = 0; p < ENG_TEXTURA.npresets; p++) {
        const preset_t *pr = &ENG_TEXTURA.presets[p];
        host_init_track(0u, pr);
        host_start_voice(&trk[0], 0u, 60u, 118u, 1000u + p);
        render_voice_f32_blocks(&trk[0], 0u, buf_l, buf_r, NBLK);
        audio_stats_t st = measure_stereo(buf_l, buf_r, NSAMP);
        if (st.rms < min_rms) min_rms = st.rms;
        if (st.rms > max_rms) max_rms = st.rms;
        if (st.peak > max_pk) max_pk = st.peak;
        sum_rms += st.rms;
        if (st.rms < 0.04f) silent++;
        if (st.rms < 0.10f || st.rms > 0.28f) out_of_band++;
        nans  += st.nans;
        clips += st.clips;

        printf("  P%02u [%-5s] %-14s (%-6s): rms=%.4f pk=%.4f st=%.4f dc=%+.5f nan=%u clip=%u\n",
               p, TEXTURA_CAT[p], pr->name, TEXTURA_BIOME_NAMES[(uint32_t)pr->e[0] % TX_BIOME_N],
               st.rms, st.peak, st.stereo_diff, st.dc, st.nans, st.clips);

        char msg[96];
        sprintf(msg, "Preset P%02u (%s) RMS in [0.10, 0.28] & peak < 0.90", p, pr->name);
        check(msg, st.nans == 0u && st.clips == 0u && st.rms >= 0.10f && st.rms <= 0.28f && st.peak < 0.90f);
    }
    float avg_rms = sum_rms / (float)ENG_TEXTURA.npresets;
    printf("  STATS: presets=%u struct=%u B min_rms=%.4f avg_rms=%.4f max_rms=%.4f max_pk=%.4f silent=%u out_of_band=%u nan=%u clip=%u\n",
           (unsigned)ENG_TEXTURA.npresets, (unsigned)sizeof(textura_part_t),
           min_rms, avg_rms, max_rms, max_pk, silent, out_of_band, nans, clips);
    check("Overall avg RMS in [0.12, 0.24]", avg_rms >= 0.12f && avg_rms <= 0.24f);
    check("Zero silent presets", silent == 0u);
    check("Zero out-of-band presets", out_of_band == 0u);
}

int main(void)
{
    test_metadata();
    test_all_biomes();
    test_tone_track();
    test_sweeps_and_corners();
    test_poly_and_int16_wrapper();
    test_all_32_presets();

    printf("\nSUMMARY: %u passed, %u failed\n", g_pass, g_fail);
    return g_fail == 0u ? 0 : 1;
}
