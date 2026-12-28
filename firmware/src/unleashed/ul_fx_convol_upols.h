/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 FrankenLucca Unleashed Contributors
 *
 * v5.49 IT_CONVL Upgraded Engine — Pure-C11 + fl_simd.h NEON Uniformly Partitioned
 * Overlap-Save (UPOLS) Convolution Reverb & Cabinet/Body IR Processor.
 *
 * Academic References (documented in docs/ENGINE_ACADEMIC_REFERENCES.md):
 *   - W. G. Gardner (1995), "Efficient Convolution without Input-Output Delay", JAES 43(3).
 *   - F. Wefers (2015), "Partitioned Convolution Algorithms for Real-Time Auralization",
 *     Logos Verlag / RWTH Aachen.
 *
 * Parameters: B = 256 samples/partition, FFT N = 512 (zero-padded 2B), 8 factory IRs
 * (incl. WOOD/CHARANGO CAB) + 4 user .wav IR slots (USR1..USR4, up to 65536 mono samples
 * @ 44.1 kHz, zero heap allocation).
 */
#ifndef UNLEASHED_UL_FX_CONVOL_UPOLS_H
#define UNLEASHED_UL_FX_CONVOL_UPOLS_H

#include <stdint.h>
#include <math.h>
#include <string.h>
#include "../fl_simd.h"

#define UL_UPOLS_B          256u
#define UL_UPOLS_N          512u
#define UL_UPOLS_BINS       (UL_UPOLS_N / 2u + 1u) /* 257 complex bins (compact: 256 stored + Nyq) */
#define UL_UPOLS_HALF       (UL_UPOLS_N / 2u)
#define UL_UPOLS_FAC_IRS    8u
#define UL_UPOLS_USR_IRS    4u
#define UL_UPOLS_TOTAL_IRS  (UL_UPOLS_FAC_IRS + UL_UPOLS_USR_IRS) /* 12 total */
#define UL_UPOLS_USR_MAXSMP 65536u /* ~1.48 s @ 44.1 kHz */
#if defined(__PI32V2__)
#define UL_UPOLS_MAX_PARTS  16u
#define UL_UPOLS_SLOTS      1u
#else
#define UL_UPOLS_MAX_PARTS  64u    /* 64 * 256 = 16384 smp (~372 ms tight real-time UPOLS) */
#define UL_UPOLS_SLOTS      (3u * NTRK)
#endif

static const char *const UL_UPOLS_IR_NAMES[UL_UPOLS_TOTAL_IRS] = {
    "HALL", "PLATE", "SPRING", "CHARCAB",
    "STUDIO", "CATHED", "CHAMBR", "TAPERM",
    "USR1", "USR2", "USR3", "USR4"
};

typedef struct {
    uint8_t  loaded;
    uint8_t  rsv[3];
    uint32_t len;
    uint32_t sr_hz;
    char     name[24];
    float    pcm[UL_UPOLS_USR_MAXSMP];
} ul_upols_usr_ir_t;

typedef struct {
    uint8_t  ready;
    uint8_t  n_parts;
    uint16_t rsv;
    float    h_re[UL_UPOLS_MAX_PARTS][UL_UPOLS_BINS];
    float    h_im[UL_UPOLS_MAX_PARTS][UL_UPOLS_BINS];
} ul_upols_part_ir_t;

typedef struct {
    uint8_t  init;
    uint8_t  ir_id;
    uint8_t  fdl_head;
    uint8_t  rsv8;
    uint16_t in_fill;
    uint16_t out_rd;
    float    in_buf[UL_UPOLS_N];
    float    out_buf[UL_UPOLS_B];
    float    fdl_re[UL_UPOLS_MAX_PARTS][UL_UPOLS_BINS];
    float    fdl_im[UL_UPOLS_MAX_PARTS][UL_UPOLS_BINS];
    float    lp_state;
} ul_upols_state_t;

static uint8_t            ul_upols_lut_init;
static float              ul_upols_tw_re[UL_UPOLS_HALF];
static float              ul_upols_tw_im[UL_UPOLS_HALF];
static uint16_t           ul_upols_bitrev[UL_UPOLS_N];
static ul_upols_usr_ir_t  ul_upols_usr[UL_UPOLS_USR_IRS] __attribute__((section(".pool")));
static ul_upols_part_ir_t ul_upols_ir_bank[UL_UPOLS_TOTAL_IRS] __attribute__((section(".pool")));
static ul_upols_state_t   ul_upols_st[UL_UPOLS_SLOTS] __attribute__((section(".pool")));

static inline void ul_upols_init_tables(void)
{
    uint32_t i, j, k;
    if (ul_upols_lut_init) return;
    for (i = 0u; i < UL_UPOLS_HALF; i++) {
        float ang = -6.28318530717958647692f * (float)i / (float)UL_UPOLS_N;
        ul_upols_tw_re[i] = cosf(ang);
        ul_upols_tw_im[i] = sinf(ang);
    }
    for (i = 0u; i < UL_UPOLS_N; i++) {
        uint32_t x = i, r = 0u;
        for (k = 0u; k < 9u; k++) { /* log2(512) = 9 */
            r = (r << 1) | (x & 1u);
            x >>= 1;
        }
        ul_upols_bitrev[i] = (uint16_t)r;
    }
    ul_upols_lut_init = 1u;
    (void)j;
}

static inline void ul_upols_fft512(float *re, float *im, int inverse)
{
    uint32_t i, size, half, start, k, step;
    ul_upols_init_tables();
    for (i = 0u; i < UL_UPOLS_N; i++) {
        uint32_t j = ul_upols_bitrev[i];
        if (j > i) {
            float tr = re[i]; re[i] = re[j]; re[j] = tr;
            float ti = im[i]; im[i] = im[j]; im[j] = ti;
        }
    }
    for (size = 2u; size <= UL_UPOLS_N; size <<= 1) {
        half = size >> 1;
        step = UL_UPOLS_N / size;
        for (start = 0u; start < UL_UPOLS_N; start += size) {
            for (k = 0u; k < half; k++) {
                uint32_t tw = k * step;
                float wr = ul_upols_tw_re[tw];
                float wi = inverse ? -ul_upols_tw_im[tw] : ul_upols_tw_im[tw];
                uint32_t i0 = start + k;
                uint32_t i1 = i0 + half;
                float xr = re[i1] * wr - im[i1] * wi;
                float xi = re[i1] * wi + im[i1] * wr;
                re[i1] = re[i0] - xr;
                im[i1] = im[i0] - xi;
                re[i0] += xr;
                im[i0] += xi;
            }
        }
    }
    if (inverse) {
        const float inv_n = 1.0f / (float)UL_UPOLS_N;
        for (i = 0u; i < UL_UPOLS_N; i++) {
            re[i] *= inv_n;
            im[i] *= inv_n;
        }
    }
}

/* Partition a mono float IR into UL_UPOLS_B-sample zero-padded FFT segments with RMS norm. */
static inline void ul_upols_partition_ir(uint32_t ir_id, const float *ir_pcm, uint32_t len)
{
    if (ir_id >= UL_UPOLS_TOTAL_IRS || !ir_pcm || len == 0u) return;
    ul_upols_part_ir_t *dst = &ul_upols_ir_bank[ir_id];
    uint32_t max_len = UL_UPOLS_MAX_PARTS * UL_UPOLS_B;
    if (len > max_len) len = max_len;
    uint32_t np = (len + UL_UPOLS_B - 1u) / UL_UPOLS_B;
    if (np == 0u) np = 1u;
    if (np > UL_UPOLS_MAX_PARTS) np = UL_UPOLS_MAX_PARTS;

    /* Energy normalization so switching IRs stays level-matched */
    double e_sum = 0.0;
    uint32_t i;
    for (i = 0u; i < len; i++) e_sum += (double)ir_pcm[i] * (double)ir_pcm[i];
    float norm = (e_sum > 1e-9) ? (float)(1.0 / sqrt(e_sum)) : 1.0f;
    if (norm > 16.0f) norm = 16.0f;

    float re[UL_UPOLS_N], im[UL_UPOLS_N];
    uint32_t p;
    for (p = 0u; p < np; p++) {
        uint32_t base = p * UL_UPOLS_B;
        for (i = 0u; i < UL_UPOLS_B; i++) {
            uint32_t idx = base + i;
            re[i] = (idx < len) ? (ir_pcm[idx] * norm) : 0.0f;
            im[i] = 0.0f;
        }
        for (; i < UL_UPOLS_N; i++) { re[i] = 0.0f; im[i] = 0.0f; }
        ul_upols_fft512(re, im, 0);
        for (i = 0u; i < UL_UPOLS_BINS; i++) {
            dst->h_re[p][i] = re[i];
            dst->h_im[p][i] = im[i];
        }
    }
    dst->n_parts = (uint8_t)np;
    dst->ready = 1u;
}

/* Synthesize 8 distinct, level-matched acoustic/cabinet factory IRs deterministically. */
static inline void ul_upols_build_factory_ir(uint32_t ir_id)
{
    if (ir_id >= UL_UPOLS_FAC_IRS) return;
    float tmp[UL_UPOLS_MAX_PARTS * UL_UPOLS_B];
    uint32_t max_len = UL_UPOLS_MAX_PARTS * UL_UPOLS_B;
    uint32_t len = max_len;
    uint32_t rng = 0x5A17C301u ^ (ir_id * 0x9E3779B9u);
    float decay_s = 0.25f;
    float damp = 0.35f;
    uint32_t i;

    switch (ir_id) {
    case 0: decay_s = 0.34f; damp = 0.38f; break; /* HALL */
    case 1: decay_s = 0.26f; damp = 0.14f; break; /* PLATE */
    case 2: decay_s = 0.22f; damp = 0.25f; break; /* SPRING */
    case 3: decay_s = 0.06f; damp = 0.42f; len = 2646u; break; /* CHARCAB (Electro-Charango wood body!) */
    case 4: decay_s = 0.12f; damp = 0.28f; len = 5292u; break; /* STUDIO */
    case 5: decay_s = 0.37f; damp = 0.48f; break; /* CATHED */
    case 6: decay_s = 0.20f; damp = 0.30f; break; /* CHAMBR */
    case 7: decay_s = 0.15f; damp = 0.55f; len = 6615u; break; /* TAPERM */
    default: break;
    }
    if (len > max_len) len = max_len;
    float lp = 0.0f;
    for (i = 0u; i < len; i++) {
        float t = (float)i / 44100.0f;
        rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5;
        float wn = ((float)(int32_t)(rng & 0xFFFFu) - 32768.0f) * (1.0f / 32768.0f);
        float env = expf(-t / decay_s);
        float s = wn * env;
        if (ir_id == 2u) { /* Spring chirp modulation */
            s *= (0.65f + 0.35f * sinf(6.2831853f * (85.0f * t + 140.0f * t * t)));
        } else if (ir_id == 3u) { /* Wood / Charango cavity modes (~185, 390, 740, 1480 Hz) */
            float m = 0.55f * sinf(6.2831853f * 185.0f * t) * expf(-t * 28.0f)
                    + 0.35f * sinf(6.2831853f * 390.0f * t) * expf(-t * 44.0f)
                    + 0.24f * sinf(6.2831853f * 740.0f * t) * expf(-t * 68.0f)
                    + 0.16f * sinf(6.2831853f * 1480.0f * t) * expf(-t * 110.0f);
            s = m + 0.12f * wn * expf(-t * 180.0f);
        }
        if (i == 0u) s = (ir_id == 3u) ? 0.65f : 0.35f;
        lp += (s - lp) * (1.0f - damp);
        tmp[i] = lp;
    }
    ul_upols_partition_ir(ir_id, tmp, len);
}

static inline void ul_upols_ensure_ir(uint32_t ir_id)
{
    if (ir_id >= UL_UPOLS_TOTAL_IRS) return;
    if (ul_upols_ir_bank[ir_id].ready) return;
    if (ir_id < UL_UPOLS_FAC_IRS) {
        ul_upols_build_factory_ir(ir_id);
    } else {
        /* Unloaded user slot gracefully defaults to CHARCAB so output stays musical */
        uint32_t us = ir_id - UL_UPOLS_FAC_IRS;
        if (ul_upols_usr[us].loaded && ul_upols_usr[us].len > 0u) {
            ul_upols_partition_ir(ir_id, ul_upols_usr[us].pcm, ul_upols_usr[us].len);
        } else {
            if (!ul_upols_ir_bank[3].ready) ul_upols_build_factory_ir(3u);
            ul_upols_ir_bank[ir_id] = ul_upols_ir_bank[3];
        }
    }
}

static inline int ul_convl_load_usr_ir_pcm(uint32_t usr_slot, const float *pcm, uint32_t len, uint32_t sr_hz, const char *name)
{
    if (usr_slot >= UL_UPOLS_USR_IRS || !pcm || len < 16u) return 0;
    ul_upols_usr_ir_t *u = &ul_upols_usr[usr_slot];
    uint32_t n = len > UL_UPOLS_USR_MAXSMP ? UL_UPOLS_USR_MAXSMP : len;
    uint32_t i;
    for (i = 0u; i < n; i++) {
        float v = pcm[i];
        u->pcm[i] = (v >= -4.0f && v <= 4.0f) ? v : 0.0f;
    }
    u->len = n;
    u->sr_hz = sr_hz ? sr_hz : 44100u;
    u->loaded = 1u;
    memset(u->name, 0, sizeof(u->name));
    if (name) {
        for (i = 0u; i + 1u < sizeof(u->name) && name[i]; i++) u->name[i] = name[i];
    }
    ul_upols_partition_ir(UL_UPOLS_FAC_IRS + usr_slot, u->pcm, u->len);
    return 1;
}

static inline void ul_upols_reset_slot(uint32_t slot)
{
    if (slot >= UL_UPOLS_SLOTS) return;
    memset(&ul_upols_st[slot], 0, sizeof(ul_upols_st[slot]));
    ul_upols_st[slot].init = 1u;
}

static inline void ul_upols_run_block_fft(ul_upols_state_t *st, const ul_upols_part_ir_t *ir)
{
    float re[UL_UPOLS_N], im[UL_UPOLS_N];
    float acc_re[UL_UPOLS_BINS], acc_im[UL_UPOLS_BINS];
    uint32_t i, p, np = ir->n_parts;
    if (np == 0u) np = 1u;
    if (np > UL_UPOLS_MAX_PARTS) np = UL_UPOLS_MAX_PARTS;

    /* Forward FFT of overlap-save window [prev B | new B] */
    for (i = 0u; i < UL_UPOLS_N; i++) {
        re[i] = st->in_buf[i];
        im[i] = 0.0f;
    }
    ul_upols_fft512(re, im, 0);

    /* Store spectrum into circular FDL head */
    uint32_t head = st->fdl_head;
    for (i = 0u; i < UL_UPOLS_BINS; i++) {
        st->fdl_re[head][i] = re[i];
        st->fdl_im[head][i] = im[i];
        acc_re[i] = 0.0f;
        acc_im[i] = 0.0f;
    }

    /* Complex MAC across partitions using portable fl_simd.h 4-wide vector math */
    for (p = 0u; p < np; p++) {
        uint32_t idx = (head + UL_UPOLS_MAX_PARTS - p) % UL_UPOLS_MAX_PARTS;
        const float *xr = st->fdl_re[idx];
        const float *xi = st->fdl_im[idx];
        const float *hr = ir->h_re[p];
        const float *hi = ir->h_im[p];
        for (i = 0u; i + 4u <= UL_UPOLS_HALF; i += 4u) {
            fl_f32x4_t vxr = fl_vloadu4(&xr[i]);
            fl_f32x4_t vxi = fl_vloadu4(&xi[i]);
            fl_f32x4_t vhr = fl_vloadu4(&hr[i]);
            fl_f32x4_t vhi = fl_vloadu4(&hi[i]);
            fl_f32x4_t oar = fl_vloadu4(&acc_re[i]);
            fl_f32x4_t oai = fl_vloadu4(&acc_im[i]);
            fl_f32x4_t prod_r = fl_vsub4(fl_vmul4(vxr, vhr), fl_vmul4(vxi, vhi));
            fl_f32x4_t prod_i = fl_vadd4(fl_vmul4(vxr, vhi), fl_vmul4(vxi, vhr));
            fl_vstoreu4(&acc_re[i], fl_vadd4(oar, prod_r));
            fl_vstoreu4(&acc_im[i], fl_vadd4(oai, prod_i));
        }
        /* Nyquist bin (index 256) */
        acc_re[UL_UPOLS_HALF] += xr[UL_UPOLS_HALF] * hr[UL_UPOLS_HALF] - xi[UL_UPOLS_HALF] * hi[UL_UPOLS_HALF];
        acc_im[UL_UPOLS_HALF] += xr[UL_UPOLS_HALF] * hi[UL_UPOLS_HALF] + xi[UL_UPOLS_HALF] * hr[UL_UPOLS_HALF];
    }

    /* Hermitian symmetry rebuild for inverse FFT */
    re[0] = acc_re[0]; im[0] = 0.0f;
    re[UL_UPOLS_HALF] = acc_re[UL_UPOLS_HALF]; im[UL_UPOLS_HALF] = 0.0f;
    for (i = 1u; i < UL_UPOLS_HALF; i++) {
        re[i] = acc_re[i];
        im[i] = acc_im[i];
        re[UL_UPOLS_N - i] = acc_re[i];
        im[UL_UPOLS_N - i] = -acc_im[i];
    }
    ul_upols_fft512(re, im, 1);

    /* Keep valid last B samples (Overlap-Save discard first B) */
    for (i = 0u; i < UL_UPOLS_B; i++) {
        float y = re[UL_UPOLS_B + i];
        st->out_buf[i] = (y >= -4.0f && y <= 4.0f) ? y : 0.0f;
    }
    /* Slide input overlap buffer */
    for (i = 0u; i < UL_UPOLS_B; i++) st->in_buf[i] = st->in_buf[UL_UPOLS_B + i];
    st->fdl_head = (uint8_t)((head + 1u) % UL_UPOLS_MAX_PARTS);
}

static inline void ul_upols_process_f32(uint32_t slot, float *buf, uint32_t n, uint32_t ir_id, float tone01)
{
    uint32_t si = slot % UL_UPOLS_SLOTS;
    uint32_t id = ir_id % UL_UPOLS_TOTAL_IRS;
    ul_upols_state_t *st = &ul_upols_st[si];
    if (!st->init || st->ir_id != (uint8_t)id) {
        ul_upols_reset_slot(si);
        st->ir_id = (uint8_t)id;
    }
    ul_upols_ensure_ir(id);
    const ul_upols_part_ir_t *ir = &ul_upols_ir_bank[id];
    float k_lp = tone01 < 0.08f ? 0.08f : (tone01 > 1.0f ? 1.0f : tone01);
    uint32_t i;
    for (i = 0u; i < n; i++) {
        float x = buf[i];
        if (!(x >= -4.0f && x <= 4.0f)) x = 0.0f;
        st->in_buf[UL_UPOLS_B + st->in_fill] = x;
        float y = st->out_buf[st->out_rd];
        st->out_rd++;
        st->in_fill++;
        if (st->in_fill >= UL_UPOLS_B) {
            ul_upols_run_block_fft(st, ir);
            st->in_fill = 0u;
            st->out_rd = 0u;
        }
        st->lp_state += (y - st->lp_state) * k_lp;
        buf[i] = st->lp_state;
    }
}

/* Optional selected-IR state per track for SysEx op 94 sub 69 / .f12 IRCV persistence */
static uint8_t ul_convl_trk_usr_sel[NTRK] __attribute__((section(".pool")));

#endif /* UNLEASHED_UL_FX_CONVOL_UPOLS_H */
