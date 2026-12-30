/* SPDX-License-Identifier: GPL-3.0-only
 * Multi-band octave-bandlimited mipmap tables for #46 FMX and #55 HYPER8.
 * Generates 5 octave bands (H_max = 60, 30, 15, 7, 3) once in .pool from FMX_WAVE
 * and pre-bandlimits HALF/ABS/QUART/BENT/KFOLD/KHYPR with raised-cosine spectral taper. */
#ifndef UNLEASHED_FMX_MIPMAP_H
#define UNLEASHED_FMX_MIPMAP_H

#include "fmx_tables.h"

enum {
    FMIP_TRI = 0,
    FMIP_SAW,
    FMIP_SQR,
    FMIP_HALF,
    FMIP_ABS,
    FMIP_QUART,
    FMIP_PULSE,
    FMIP_SIN8,
    FMIP_BENT,
    FMIP_KFOLD,
    FMIP_KHYPR,
    FMIP_N
};

#define FMIP_NBAND 5u
/* Per-wave table offsets across bands 0..4: [256, 256, 128, 64, 64] = 768 int16_t */
#define FMIP_STRIDE 768u
static const uint16_t FMIP_OFF[FMIP_NBAND] = { 0u, 256u, 512u, 640u, 704u };
static const uint16_t FMIP_LEN[FMIP_NBAND] = { 256u, 256u, 128u, 64u, 64u };
static const uint8_t  FMIP_SH[FMIP_NBAND]  = { 24u, 24u, 25u, 26u, 26u };
static const uint8_t  FMIP_HMAX[FMIP_NBAND] = { 60u, 30u, 15u, 7u, 3u };

static int16_t fmx_mip_buf[FMIP_N][FMIP_STRIDE] __attribute__((section(".pool")));
static uint8_t fmx_mip_ready;

static inline uint8_t fmx_mip_band(uint32_t inc)
{
    if (inc <= 33300000u)  return 0u;
    if (inc <= 66500000u)  return 1u;
    if (inc <= 133000000u) return 2u;
    if (inc <= 285000000u) return 3u;
    if (inc <= 665000000u) return 4u;
    return 5u;
}

static void fmx_mip_build_wave(uint32_t id, const int16_t src[256])
{
    int32_t dc = 0;
    int32_t re[61], im[61];
    uint32_t n, h, b;

    for (n = 0; n < 256u; n++)
        dc += src[n];
    dc >>= 8;

    for (h = 1u; h <= 60u; h++) {
        int64_t sr = 0, si = 0;
        for (n = 0; n < 256u; n++) {
            uint32_t ph = (n * h) << 24;
            int32_t cs = sine_i(ph + 0x40000000u);
            int32_t sn = sine_i(ph);
            sr += (int64_t)src[n] * cs;
            si += (int64_t)src[n] * sn;
        }
        /* DFT coefficient * 2 / 256 (Q0 in src scale) */
        re[h] = (int32_t)(sr >> 22);
        im[h] = (int32_t)(si >> 22);
    }

    for (b = 0; b < FMIP_NBAND; b++) {
        uint32_t N = FMIP_LEN[b];
        uint32_t H = FMIP_HMAX[b];
        uint32_t h0 = (H * 4u) / 5u;
        uint32_t sh = (uint32_t)FMIP_SH[b];
        int16_t *dst = &fmx_mip_buf[id][FMIP_OFF[b]];
        for (n = 0; n < N; n++) {
            int64_t acc = (int64_t)dc * 32768LL;
            uint32_t ph_step = n << sh;
            for (h = 1u; h <= H; h++) {
                int32_t win = 32767;
                if (h > h0 && H > h0) {
                    uint32_t wph = 0x40000000u + (((h - h0) * 0x80000000u) / (H - h0 + 1u));
                    win = (32767 + sine_i(wph)) >> 1;
                }
                uint32_t ph = ph_step * h;
                int32_t cs = sine_i(ph + 0x40000000u);
                int32_t sn = sine_i(ph);
                int32_t v = (int32_t)(((int64_t)re[h] * cs + (int64_t)im[h] * sn) >> 15);
                acc += (int64_t)v * win;
            }
            dst[n] = (int16_t)clamp((int32_t)(acc >> 15), -32767, 32767);
        }
    }
}

static void fmx_mip_ensure(void)
{
    static const uint8_t FX_MAP[8] = {
        1u, /* TRI */
        2u, /* SAW */
        3u, /* SQR */
        4u, /* HALF */
        5u, /* ABS */
        6u, /* QUART */
        7u, /* PULSE */
        8u  /* SIN8 */
    };
    int16_t src[256];
    uint32_t k, n;
    if (fmx_mip_ready)
        return;

    for (k = 0; k < 8u; k++) {
        const int16_t *T = FMX_WAVE[FX_MAP[k]];
        for (n = 0; n < 256u; n++)
            src[n] = T[n * 4u];
        fmx_mip_build_wave(k, src);
    }
    /* BENT */
    for (n = 0; n < 256u; n++) {
        uint32_t ph = n << 24;
        src[n] = (int16_t)sine_i(ph + (uint32_t)(sine_i(ph) * 28000));
    }
    fmx_mip_build_wave(FMIP_BENT, src);
    /* KFOLD */
    for (n = 0; n < 256u; n++) {
        uint32_t ph = n << 24;
        int32_t s1 = sine_i(ph);
        int32_t f1 = sine_i(ph + (uint32_t)(s1 * 38000));
        int32_t f2 = sine_i(ph * 2u + (uint32_t)(s1 * 14000)) >> 2;
        src[n] = (int16_t)softclip((f1 * 3 + s1 + f2) >> 1);
    }
    fmx_mip_build_wave(FMIP_KFOLD, src);
    /* KHYPR */
    for (n = 0; n < 256u; n++) {
        uint32_t ph = n << 24;
        int32_t s1 = sine_i(ph);
        int32_t s2 = sine_i(ph * 2u + 0x20000000u);
        int32_t s3 = sine_i(ph * 3u);
        int32_t s5 = sine_i(ph * 5u + 0x40000000u) >> 1;
        int32_t asym = (s1 * 5 + s2 * 3 + s3 * 2 + s5 + (((s1 * s2) >> 15) * 2)) >> 3;
        src[n] = (int16_t)softclip((asym * 5) >> 2);
    }
    fmx_mip_build_wave(FMIP_KHYPR, src);
    fmx_mip_ready = 1u;
}

static inline int32_t fmx_mip_lookup(uint32_t mip_id, uint8_t band, uint32_t ph)
{
    if (band >= FMIP_NBAND)
        return sine_i(ph);
    uint32_t sh = (uint32_t)FMIP_SH[band];
    uint32_t mask = (uint32_t)FMIP_LEN[band] - 1u;
    const int16_t *T = &fmx_mip_buf[mip_id][FMIP_OFF[band]];
    uint32_t i = ph >> sh;
    int32_t a = T[i], b = T[(i + 1u) & mask];
    int32_t fr = (int32_t)((ph >> (sh - 15u)) & 0x7FFFu);
    return a + (((b - a) * fr) >> 15);
}

#endif /* UNLEASHED_FMX_MIPMAP_H */
