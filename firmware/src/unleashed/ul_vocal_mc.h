/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 * v5.33 Live MC Vocal Bus: HPF 80 Hz -> Noise Gate -> 6.5 kHz De-Esser ->
 *   Soft Comp -> Optional #59 IT_HTUNE -> Master + Delay/Reverb Throw sends.
 * Reads ul_ain_ring continuously without requiring MIDI notes.
 * Pure portable C11 float32, zero heap, zero locks, zero <math.h>.
 */
#ifndef UL_VOCAL_MC_H
#define UL_VOCAL_MC_H

#include <stdint.h>
#include "ul_fx_htune.h"

typedef struct {
    uint8_t  enabled;      /* 0=OFF, 1=LIVE MIC MONITOR */
    uint8_t  gain;         /* 0..127 (64 = 1.0x) */
    uint8_t  gate_thr;     /* 0..127 */
    uint8_t  deess;        /* 0..127 */
    uint8_t  comp;         /* 0..127 */
    uint8_t  htune_mix;    /* 0..127 (0 = off) */
    uint8_t  htune_retune; /* 0..127 (127 = instant Hard-Tune) */
    uint8_t  throw_amt;    /* 0..127 (momentary Delay/Reverb throw) */
    float    hpf_x1, hpf_y1;
    float    gate_env, gate_g;
    float    ds_lp, ds_env;
    float    cmp_env;
    float    meter;
    ul_htune_state_t ht;
} ul_mic_bus_t;

static ul_mic_bus_t ul_mic_bus;

static inline void ul_mic_bus_init(void)
{
    ul_mic_bus.gain = 72u;
    ul_mic_bus.gate_thr = 18u;
    ul_mic_bus.deess = 42u;
    ul_mic_bus.comp = 56u;
    ul_mic_bus.htune_mix = 0u;
    ul_mic_bus.htune_retune = 110u;
    ul_mic_bus.throw_amt = 0u;
    ul_mic_bus.gate_g = 1.0f;
}

static inline float ul_mic_tanh_soft(float x)
{
    if (x > 2.5f) return 1.0f;
    if (x < -2.5f) return -1.0f;
    float x2 = x * x;
    return x * (27.0f + x2) / (27.0f + 9.0f * x2);
}

/* Process one block of mono mic input from int16 src -> out_l/out_r + return throw send level */
static inline void ul_mic_bus_process(const int16_t *src, uint32_t n, float sr,
                                      int root_pc, uint16_t scale_mask,
                                      float *out_l, float *out_r, float *out_throw)
{
    if (!ul_mic_bus.enabled || !src || n == 0u) {
        if (out_throw) *out_throw = 0.0f;
        return;
    }
    float g = (float)(ul_mic_bus.gain ? ul_mic_bus.gain : 72u) * (1.0f / 64.0f);
    float gthr = (float)ul_mic_bus.gate_thr * (0.04f / 127.0f);
    float ds_amt = (float)ul_mic_bus.deess * (1.0f / 127.0f);
    float c_amt = (float)ul_mic_bus.comp * (1.0f / 127.0f);
    float h_mix = (float)ul_mic_bus.htune_mix * (1.0f / 127.0f);
    float h_ret = (float)ul_mic_bus.htune_retune * (1.0f / 127.0f);
    float pk = 0.0f;

    /* 80 Hz 1-pole HPF coeff, ~6.5 kHz de-esser split coeff */
    float hp_r = 1.0f - (502.65f / sr);
    if (hp_r < 0.85f) hp_r = 0.85f;
    if (hp_r > 0.996f) hp_r = 0.996f;
    float ds_a = 40840.0f / sr;
    if (ds_a > 0.85f) ds_a = 0.85f;

    float cmp_mk = 1.0f + 0.45f * c_amt; /* continuous smooth makeup (no step jump at -22 dBFS) */
    uint32_t off = 0u;
    while (off < n) {
        float tmp_l[64], tmp_r[64];
        uint32_t blk = n - off;
        if (blk > 64u) blk = 64u;
        for (uint32_t i = 0u; i < blk; i++) {
            float x = (float)src[off + i] * (1.0f / 32768.0f) * g;
            /* HPF 80 Hz */
            float y = hp_r * (ul_mic_bus.hpf_y1 + x - ul_mic_bus.hpf_x1);
            ul_mic_bus.hpf_x1 = x;
            ul_mic_bus.hpf_y1 = y;
            /* Noise Gate */
            float ax = y < 0.0f ? -y : y;
            ul_mic_bus.gate_env += (ax - ul_mic_bus.gate_env) * (ax > ul_mic_bus.gate_env ? 0.12f : 0.002f);
            float gt = (ul_mic_bus.gate_env >= gthr) ? 1.0f : 0.0f;
            ul_mic_bus.gate_g += (gt - ul_mic_bus.gate_g) * (gt > ul_mic_bus.gate_g ? 0.08f : 0.003f);
            y *= ul_mic_bus.gate_g;
            /* Dynamic 6.5 kHz De-Esser */
            ul_mic_bus.ds_lp += (y - ul_mic_bus.ds_lp) * ds_a;
            float sib = y - ul_mic_bus.ds_lp;
            float as = sib < 0.0f ? -sib : sib;
            ul_mic_bus.ds_env += (as - ul_mic_bus.ds_env) * (as > ul_mic_bus.ds_env ? 0.10f : 0.01f);
            if (ds_amt > 0.01f && ul_mic_bus.ds_env > 0.06f) {
                float cut = 1.0f / (1.0f + (ul_mic_bus.ds_env - 0.06f) * 14.0f * ds_amt);
                y = ul_mic_bus.ds_lp + sib * cut;
            }
            /* Soft Vocal Compressor (continuous makeup, zero step jump) */
            float ay = y < 0.0f ? -y : y;
            ul_mic_bus.cmp_env += (ay - ul_mic_bus.cmp_env) * (ay > ul_mic_bus.cmp_env ? 0.05f : 0.0015f);
            if (c_amt > 0.01f) {
                float excess = ul_mic_bus.cmp_env - 0.08f;
                float cg = (excess > 0.0f) ? (1.0f / (1.0f + excess * 6.5f * c_amt)) : 1.0f;
                y *= cg * cmp_mk;
            }
            y = ul_mic_tanh_soft(y * 1.15f) * 0.85f;
            if (ay > pk) pk = ay;
            tmp_l[i] = y;
            tmp_r[i] = y;
        }
        if (h_mix > 0.01f)
            ul_htune_process(&ul_mic_bus.ht, tmp_l, tmp_r, blk, sr, h_ret, 0.25f, h_mix, root_pc, scale_mask);
        for (uint32_t i = 0u; i < blk; i++) {
            out_l[off + i] += tmp_l[i];
            out_r[off + i] += tmp_r[i];
        }
        off += blk;
    }
    ul_mic_bus.meter = pk;
    if (out_throw) *out_throw = (float)ul_mic_bus.throw_amt * (1.0f / 127.0f);
}

#endif /* UL_VOCAL_MC_H */
