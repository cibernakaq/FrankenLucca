/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 FrankenLucca Unleashed Contributors
 *
 * P3 3D Acoustic Cavities — Precomputed Parametric FEM Eigenmode Banks (NEON/SSE2/scalar).
 * Academic references (docs/ENGINE_ACADEMIC_REFERENCES.md):
 *   - O'Brien, Shen & Gatchalian (2002), ACM SCA (rigid-body FEM modal synthesis)
 *   - Bilbao (2009), Numerical Sound Synthesis (damped modal resonators)
 * Pure portable C11, zero heap, zero locks, 6 physical cavities x 16 modes.
 */
#ifndef UNLEASHED_UL_FEM_CAVITY3D_H
#define UNLEASHED_UL_FEM_CAVITY3D_H

#include "../fl_simd.h"
#include <math.h>
#include <stdint.h>

#define UL_FEM_MODES    16u
#define UL_FEM_CAVITIES 6u

enum {
    UL_CAV_VIOLIN     = 0u,
    UL_CAV_DREADNOUGHT = 1u,
    UL_CAV_BELL       = 2u,
    UL_CAV_ORGAN_PIPE = 3u,
    UL_CAV_CONCERT    = 4u,
    UL_CAV_MARIMBA    = 5u
};

typedef struct {
    const char *name;
    float freqs_hz[UL_FEM_MODES];
    float gains[UL_FEM_MODES];
    float damp[UL_FEM_MODES]; /* decay rate per second */
} ul_fem_cavity_def_t;

static const ul_fem_cavity_def_t UL_FEM_CAVITY_BANK[UL_FEM_CAVITIES] = {
    { "VIOLIN BODY",
      { 276.0f, 460.0f, 535.0f, 710.0f, 920.0f, 1180.0f, 1460.0f, 1820.0f, 2150.0f, 2480.0f, 2890.0f, 3310.0f, 3750.0f, 4210.0f, 4780.0f, 5400.0f },
      { 0.90f, 0.72f, 1.00f, 0.54f, 0.62f, 0.48f, 0.44f, 0.36f, 0.32f, 0.28f, 0.24f, 0.20f, 0.16f, 0.13f, 0.10f, 0.08f },
      { 6.0f,  9.0f,  11.0f, 14.0f, 16.0f, 20.0f, 23.0f, 28.0f, 34.0f, 38.0f, 42.0f, 46.0f, 52.0f, 58.0f, 64.0f, 70.0f } },
    { "DREADNOUGHT",
      { 98.0f, 196.0f, 248.0f, 372.0f, 428.0f, 545.0f, 690.0f, 840.0f, 1020.0f, 1260.0f, 1510.0f, 1840.0f, 2190.0f, 2610.0f, 3050.0f, 3580.0f },
      { 1.00f, 0.85f, 0.65f, 0.58f, 0.52f, 0.44f, 0.36f, 0.32f, 0.28f, 0.24f, 0.20f, 0.17f, 0.14f, 0.12f, 0.09f, 0.07f },
      { 4.5f,  7.5f,  10.0f, 13.0f, 15.0f, 18.0f, 22.0f, 25.0f, 30.0f, 35.0f, 40.0f, 45.0f, 50.0f, 56.0f, 62.0f, 68.0f } },
    { "CATHEDRAL BELL",
      { 220.0f, 440.0f, 523.3f, 659.3f, 880.0f, 1106.0f, 1318.5f, 1647.0f, 1850.0f, 2262.0f, 2675.0f, 3110.0f, 3590.0f, 4120.0f, 4690.0f, 5320.0f },
      { 0.95f, 1.00f, 0.82f, 0.66f, 0.78f, 0.52f, 0.44f, 0.38f, 0.32f, 0.28f, 0.24f, 0.20f, 0.17f, 0.14f, 0.11f, 0.09f },
      { 0.7f,  1.0f,  1.4f,  1.9f,  2.4f,  3.1f,  3.8f,  4.6f,  5.5f,  6.5f,  7.5f,  8.8f,  10.0f, 11.5f, 13.0f, 14.5f } },
    { "ORGAN CHAMBER",
      { 130.8f, 261.6f, 392.4f, 523.3f, 654.1f, 784.9f, 915.7f, 1046.5f, 1308.1f, 1569.8f, 1831.4f, 2093.0f, 2485.0f, 2875.0f, 3340.0f, 3920.0f },
      { 0.95f, 0.88f, 0.60f, 0.72f, 0.42f, 0.54f, 0.32f, 0.46f, 0.30f, 0.26f, 0.22f, 0.20f, 0.16f, 0.13f, 0.11f, 0.08f },
      { 2.5f,  3.2f,  4.1f,  5.0f,  6.2f,  7.5f,  8.8f,  10.2f, 12.5f, 15.0f, 18.0f, 21.0f, 25.0f, 29.0f, 34.0f, 40.0f } },
    { "CONCERT SHELL",
      { 64.0f, 118.0f, 173.0f, 238.0f, 312.0f, 398.0f, 495.0f, 610.0f, 745.0f, 905.0f, 1090.0f, 1320.0f, 1580.0f, 1920.0f, 2340.0f, 2860.0f },
      { 0.85f, 0.90f, 0.82f, 0.76f, 0.70f, 0.62f, 0.55f, 0.48f, 0.42f, 0.36f, 0.31f, 0.26f, 0.22f, 0.18f, 0.15f, 0.12f },
      { 1.2f,  1.5f,  1.8f,  2.2f,  2.7f,  3.2f,  3.9f,  4.6f,  5.5f,  6.5f,  7.6f,  8.9f,  10.4f, 12.0f, 14.0f, 16.5f } },
    { "MARIMBA TUBE",
      { 261.6f, 784.9f, 1308.1f, 1831.4f, 2354.6f, 2877.9f, 3401.1f, 3924.4f, 4447.6f, 4970.9f, 5494.1f, 6017.4f, 6540.6f, 7063.9f, 7587.1f, 8110.4f },
      { 1.00f, 0.45f, 0.28f, 0.18f, 0.12f, 0.09f, 0.07f, 0.05f, 0.04f, 0.03f, 0.025f, 0.02f, 0.015f, 0.012f, 0.01f, 0.008f },
      { 3.0f,  8.5f,  14.0f, 20.0f, 26.0f, 32.0f, 38.0f, 45.0f, 52.0f, 60.0f, 68.0f, 76.0f, 85.0f, 94.0f, 102.0f, 112.0f } },
};

typedef struct {
    float a1[UL_FEM_MODES];
    float a2[UL_FEM_MODES];
    float b0[UL_FEM_MODES];
    float y1[UL_FEM_MODES];
    float y2[UL_FEM_MODES];
    float mode_rms[UL_FEM_MODES];
} ul_fem_cavity_state_t;

static inline void ul_fem_cavity_cfg(ul_fem_cavity_state_t *st, uint32_t cav_id,
                                     float size_scale, float mat_damping, float fs)
{
    const ul_fem_cavity_def_t *def = &UL_FEM_CAVITY_BANK[cav_id % UL_FEM_CAVITIES];
    float sc = size_scale < 0.25f ? 0.25f : (size_scale > 4.0f ? 4.0f : size_scale);
    float dm = mat_damping < 0.2f ? 0.2f : (mat_damping > 5.0f ? 5.0f : mat_damping);
    float nyq = fs * 0.46f;
    for (uint32_t k = 0u; k < UL_FEM_MODES; k++) {
        float fk = def->freqs_hz[k] / sc; /* larger cavity -> lower eigenfrequencies */
        if (fk >= nyq || fk < 15.0f) {
            st->a1[k] = 0.0f; st->a2[k] = 0.0f; st->b0[k] = 0.0f;
            continue;
        }
        float w = 6.2831853f * fk / fs;
        float r = expf(-(def->damp[k] * dm) / fs);
        if (r > 0.9999f) r = 0.9999f;
        st->a1[k] = 2.0f * r * cosf(w);
        st->a2[k] = -(r * r);
        st->b0[k] = def->gains[k] * (1.0f - r) * 0.65f;
    }
}

static inline void ul_fem_cavity_reset(ul_fem_cavity_state_t *st)
{
    for (uint32_t k = 0u; k < UL_FEM_MODES; k++) {
        st->y1[k] = 0.0f;
        st->y2[k] = 0.0f;
        st->mode_rms[k] = 0.0f;
    }
}

/* Process one block through 16 parallel 2-pole modal resonators via fl_simd.h 4-wide SIMD. */
static inline void ul_fem_cavity_process_f32(ul_fem_cavity_state_t *st, const float *in, float *out, uint32_t n)
{
    for (uint32_t i = 0u; i < n; i++) {
        fl_f32x4_t vx = fl_vsplat4(in[i]);
        fl_f32x4_t acc = fl_vsplat4(0.0f);
        for (uint32_t k = 0u; k < UL_FEM_MODES; k += 4u) {
            fl_f32x4_t a1 = fl_vloadu4(&st->a1[k]);
            fl_f32x4_t a2 = fl_vloadu4(&st->a2[k]);
            fl_f32x4_t b0 = fl_vloadu4(&st->b0[k]);
            fl_f32x4_t y1 = fl_vloadu4(&st->y1[k]);
            fl_f32x4_t y2 = fl_vloadu4(&st->y2[k]);
            fl_f32x4_t y0 = fl_vadd4(fl_vadd4(fl_vmul4(a1, y1), fl_vmul4(a2, y2)), fl_vmul4(b0, vx));
            acc = fl_vadd4(acc, y0);
            fl_vstoreu4(&st->y2[k], y1);
            fl_vstoreu4(&st->y1[k], y0);
        }
        out[i] = fl_vhsum4(acc);
    }
    for (uint32_t k = 0u; k < UL_FEM_MODES; k++) {
        float av = st->y1[k] < 0.0f ? -st->y1[k] : st->y1[k];
        st->mode_rms[k] += 0.12f * (av - st->mode_rms[k]);
    }
}

/* Per-track sidecar 3D FEM cavity resonator (opt-in enabled=0 for bit-identical legacy).
 * Independent stereo states st[0] (L/Mid) and st[1] (R/Side) eliminate Mid/Side crosstalk. */
typedef struct {
    uint8_t enabled;
    uint8_t cav_id;     /* 0..UL_FEM_CAVITIES-1 */
    uint8_t scale_q7;   /* 0..127 -> 0.5x..2.0x (64 = 1.0x) */
    uint8_t damp_q7;    /* 0..127 -> 0.4x..3.0x (64 = 1.0x) */
    uint8_t mix;        /* 0..127 dry/wet */
    uint8_t dirty;
    ul_fem_cavity_state_t st[2];
} ul_fem_trk_cfg_t;

static ul_fem_trk_cfg_t ul_fem_trk[8];

static inline void ul_fem_trk_init(void)
{
    for (uint32_t i = 0u; i < 8u; i++) {
        ul_fem_trk[i].enabled = 0u;
        ul_fem_trk[i].cav_id = (uint8_t)(i % UL_FEM_CAVITIES);
        ul_fem_trk[i].scale_q7 = 64u;
        ul_fem_trk[i].damp_q7 = 64u;
        ul_fem_trk[i].mix = 64u;
        ul_fem_trk[i].dirty = 1u;
        ul_fem_cavity_reset(&ul_fem_trk[i].st[0]);
        ul_fem_cavity_reset(&ul_fem_trk[i].st[1]);
    }
}

static inline void ul_fem_cavity_track_f32_ch_mod(uint32_t ti, uint32_t ch_idx, float *buf, uint32_t n, float fs, float size_mod)
{
    ul_fem_trk_cfg_t *c = &ul_fem_trk[ti & 7u];
    uint32_t ci = ch_idx & 1u;
    if (!c->enabled || !buf || n == 0u) return;
    if (c->dirty || fabsf(size_mod) > 0.002f) {
        float sc01 = ((float)c->scale_q7 / 127.0f) + size_mod;
        if (sc01 < 0.0f) sc01 = 0.0f;
        if (sc01 > 1.0f) sc01 = 1.0f;
        float sc = 0.5f + sc01 * 1.5f;
        float dm = 0.4f + ((float)c->damp_q7 / 127.0f) * 2.6f;
        ul_fem_cavity_cfg(&c->st[0], c->cav_id, sc, dm, fs);
        ul_fem_cavity_cfg(&c->st[1], c->cav_id, sc, dm, fs);
        c->dirty = (fabsf(size_mod) > 0.002f) ? 1u : 0u;
    }
    float wm = (float)c->mix * (1.0f / 127.0f);
    float dm = 1.0f - wm;
    uint32_t off = 0u;
    while (off < n) {
        uint32_t ch = (n - off > 64u) ? 64u : (n - off);
        float wet[64];
        ul_fem_cavity_process_f32(&c->st[ci], buf + off, wet, ch);
        for (uint32_t i = 0u; i < ch; i++) {
            float y = dm * buf[off + i] + wm * wet[i];
            buf[off + i] = y > 1.5f ? 1.5f : (y < -1.5f ? -1.5f : y);
        }
        off += ch;
    }
}

static inline void ul_fem_cavity_track_f32_mod(uint32_t ti, float *buf, uint32_t n, float fs, float size_mod)
{
    ul_fem_cavity_track_f32_ch_mod(ti, 0u, buf, n, fs, size_mod);
}

static inline void ul_fem_cavity_track_f32(uint32_t ti, float *buf, uint32_t n, float fs)
{
    ul_fem_cavity_track_f32_mod(ti, buf, n, fs, 0.0f);
}

#endif /* UNLEASHED_UL_FEM_CAVITY3D_H */
