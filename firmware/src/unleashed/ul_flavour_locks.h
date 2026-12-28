/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 FrankenLucca Unleashed Contributors
 *
 * v5.49 Global Voice FLAVOUR (Waldorf Iridium MK2 / Moog Muse style analog dispersion)
 *       + Per-Note Parameter Locks (12 pitch classes x 4 signed offsets: CUT/SHP/PAN/DEC)
 * Universal across all 73 synthesis engines. Zero heap, zero RNG inside ISR, bit-identical
 * bypass when flavour == 0 and lock_mask == 0.
 */
#ifndef UNLEASHED_UL_FLAVOUR_LOCKS_H
#define UNLEASHED_UL_FLAVOUR_LOCKS_H

#include <stdint.h>

typedef struct {
    int8_t cut;  /* -64..+63 cutoff offset */
    int8_t shp;  /* -64..+63 shape/timbre offset */
    int8_t pan;  /* -64..+63 pan offset */
    int8_t dec;  /* -64..+63 decay/release offset */
} ul_note_lock_t;

typedef struct {
    uint8_t        flavour;      /* 0..100% deterministic per-voice analog dispersion */
    uint8_t        rsv;
    uint16_t       lock_mask;    /* bits 0..11: pitch classes C..B enabled */
    ul_note_lock_t lock[12];     /* per pitch-class parameter offsets */
} ul_flavour_trk_t;

static ul_flavour_trk_t ul_flavour[NTRK] __attribute__((section(".pool")));

/* Deterministic zero-RNG golden-ratio hash in [-1.0 .. +1.0] keyed by (ti, vi, dim). */
static inline float ul_flav_hash_bi(uint32_t ti, uint32_t vi, uint32_t dim)
{
    uint32_t h = (ti + 1u) * 0x9E3779B9u ^ (vi + 1u) * 0x85EBCA6Bu ^ (dim + 1u) * 0xC2B2AE35u;
    h ^= h >> 16;
    h *= 0x7FEB352Du;
    h ^= h >> 15;
    h *= 0x846CA68Bu;
    h ^= h >> 16;
    return ((float)(h & 0xFFFFu) * (2.0f / 65535.0f)) - 1.0f;
}

static inline void ul_flavour_reset_trk(uint32_t ti)
{
    uint32_t k;
    if (ti >= NTRK) return;
    ul_flavour[ti].flavour = 0u;
    ul_flavour[ti].lock_mask = 0u;
    for (k = 0u; k < 12u; k++) {
        ul_flavour[ti].lock[k].cut = 0;
        ul_flavour[ti].lock[k].shp = 0;
        ul_flavour[ti].lock[k].pan = 0;
        ul_flavour[ti].lock[k].dec = 0;
    }
}

static inline void ul_flavour_set_amt(uint32_t ti, uint32_t amt)
{
    if (ti >= NTRK) return;
    ul_flavour[ti].flavour = (uint8_t)(amt > 100u ? 100u : amt);
}

static inline void ul_notelock_set(uint32_t ti, uint32_t pc12, int en, int8_t cut, int8_t shp, int8_t pan, int8_t dec)
{
    if (ti >= NTRK) return;
    uint32_t k = pc12 % 12u;
    if (en) ul_flavour[ti].lock_mask |= (uint16_t)(1u << k);
    else ul_flavour[ti].lock_mask &= (uint16_t)~(1u << k);
    ul_flavour[ti].lock[k].cut = cut < -64 ? -64 : (cut > 63 ? 63 : cut);
    ul_flavour[ti].lock[k].shp = shp < -64 ? -64 : (shp > 63 ? 63 : shp);
    ul_flavour[ti].lock[k].pan = pan < -64 ? -64 : (pan > 63 ? 63 : pan);
    ul_flavour[ti].lock[k].dec = dec < -64 ? -64 : (dec > 63 ? 63 : dec);
}

/* Compute additive pitch (fine units ~ cents*2.37), cutoff, shape, pan offsets for one voice. */
static inline void ul_flavour_voice_offsets(uint32_t ti, uint32_t vi, uint32_t note,
                                            int32_t *out_pitch_c10, int32_t *out_cut_q8,
                                            int32_t *out_shp_q8, int32_t *out_pan_off)
{
    int32_t pc = 0, cu = 0, sh = 0, pn = 0;
    if (ti < NTRK) {
        const ul_flavour_trk_t *ft = &ul_flavour[ti];
        if (ft->flavour > 0u) {
            float f01 = (float)ft->flavour * 0.01f;
            /* +-18 cents pitch (180 tenths), +-8% cutoff, +-15% pan */
            pc += (int32_t)(ul_flav_hash_bi(ti, vi, 0u) * 180.0f * f01);
            cu += (int32_t)(ul_flav_hash_bi(ti, vi, 1u) * 2600.0f * f01);
            sh += (int32_t)(ul_flav_hash_bi(ti, vi, 2u) * 1200.0f * f01);
            pn += (int32_t)(ul_flav_hash_bi(ti, vi, 3u) * 10.0f * f01);
        }
        if (ft->lock_mask) {
            uint32_t k = note % 12u;
            if ((ft->lock_mask >> k) & 1u) {
                cu += (int32_t)ft->lock[k].cut * 256;
                sh += (int32_t)ft->lock[k].shp * 256;
                pn += (int32_t)ft->lock[k].pan;
            }
        }
    }
    if (out_pitch_c10) *out_pitch_c10 = pc;
    if (out_cut_q8)    *out_cut_q8 = cu;
    if (out_shp_q8)    *out_shp_q8 = sh;
    if (out_pan_off)   *out_pan_off = pn;
}

/* Multiplicative decay scale (Q12: 4096 = 1.0x) for voice envelope decay/release. */
static inline int32_t ul_flavour_decay_q12(uint32_t ti, uint32_t vi, uint32_t note)
{
    float s = 1.0f;
    if (ti < NTRK) {
        const ul_flavour_trk_t *ft = &ul_flavour[ti];
        if (ft->flavour > 0u) {
            float f01 = (float)ft->flavour * 0.01f;
            s *= (1.0f + ul_flav_hash_bi(ti, vi, 4u) * 0.10f * f01);
        }
        if (ft->lock_mask) {
            uint32_t k = note % 12u;
            if ((ft->lock_mask >> k) & 1u) {
                s *= (1.0f + (float)ft->lock[k].dec * (0.65f / 64.0f));
            }
        }
    }
    int32_t q = (int32_t)(s * 4096.0f);
    return q < 1024 ? 1024 : (q > 12288 ? 12288 : q);
}

#endif /* UNLEASHED_UL_FLAVOUR_LOCKS_H */
