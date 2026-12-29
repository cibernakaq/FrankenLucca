/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 * v5.27 Lock-Free Double-Buffered 60 fps RT Modulation Telemetry (48 floats)
 * + 36-byte Active Notes / HOLD State Snapshot (zero heap). */
#ifndef UNLEASHED_UL_RT_TELEM_H
#define UNLEASHED_UL_RT_TELEM_H

#define UL_RT_TELEM_FLOATS 48u
#define UL_RT_NOTES_WORDS   9u

typedef struct {
    float ws_knob_delta[8]; /* [0..3]: active WS knobs 1..4 delta, [4..7]: P_E0..P_E3 extra */
    float deck_delta[20];   /* E0..E7 (0..7), ATK..REL (8..11), LVL/PAN/DIST/CHO/DLY/REV (12..17), LFO/MRPH (18..19) */
    float mod_src[8];       /* LFO1, LFO2, ENV1, MSEG, XYZ_X, XYZ_Y, XYZ_Z, SCENE_MORPH */
    float aux[4];           /* active_voices, resample_pct, resample_state, scene_morph_pos */
    float trk_peak[8];      /* v5.27: per-track live peak (0..1+) for 60 fps 8-ch Mixer VU meters */
} ul_rt_telem_t;

_Static_assert(sizeof(ul_rt_telem_t) == UL_RT_TELEM_FLOATS * sizeof(float), "ul_rt_telem_t must be 48 floats");

typedef struct {
    uint32_t note_mask[4];  /* 128-bit mask of all currently sounding MIDI notes (0..127) */
    uint32_t sel_mask[4];   /* 128-bit mask of sounding MIDI notes on selected track */
    uint32_t flags;         /* bits 0..7: trk HOLD, bit 8: DRONE latch, bit 9: ARP hold, bits 16..23: act voices */
} ul_rt_notes_t;

_Static_assert(sizeof(ul_rt_notes_t) == UL_RT_NOTES_WORDS * sizeof(uint32_t), "ul_rt_notes_t must be 36 bytes");

#if defined(__STDC_VERSION__) && __STDC_VERSION__ >= 201112L && !defined(__STDC_NO_ATOMICS__) && !defined(__PI32V2__) && !defined(__cplusplus)
#include <stdatomic.h>
#define UL_RT_IDX_TYPE _Atomic uint32_t
#define UL_RT_IDX_LOAD(p) atomic_load_explicit((p), memory_order_acquire)
#define UL_RT_IDX_STORE(p, v) atomic_store_explicit((p), (v), memory_order_release)
#elif (defined(__GNUC__) || defined(__clang__)) && !defined(__PI32V2__)
#define UL_RT_IDX_TYPE volatile uint32_t
#define UL_RT_IDX_LOAD(p) __atomic_load_n((p), __ATOMIC_ACQUIRE)
#define UL_RT_IDX_STORE(p, v) __atomic_store_n((p), (v), __ATOMIC_RELEASE)
#else
#define UL_RT_IDX_TYPE volatile uint32_t
#define UL_RT_IDX_LOAD(p) (*(p))
#define UL_RT_IDX_STORE(p, v) do { *(p) = (v); } while (0)
#endif

static ul_rt_telem_t ul_rt_telem_buf[2] __attribute__((section(".pool")));
static UL_RT_IDX_TYPE ul_rt_telem_idx;

static ul_rt_notes_t ul_rt_notes_buf[2] __attribute__((section(".pool")));
static UL_RT_IDX_TYPE ul_rt_notes_idx;

static inline void ul_rt_telem_read_f32(float *out48)
{
    if (!out48) return;
    uint32_t rd = UL_RT_IDX_LOAD(&ul_rt_telem_idx) & 1u;
    const float *src = (const float *)&ul_rt_telem_buf[rd];
    uint32_t i;
    for (i = 0u; i < UL_RT_TELEM_FLOATS; i++)
        out48[i] = src[i];
}

static inline void ul_rt_telem_write_begin(ul_rt_telem_t **out_ptr)
{
    uint32_t wr = (UL_RT_IDX_LOAD(&ul_rt_telem_idx) ^ 1u) & 1u;
    *out_ptr = &ul_rt_telem_buf[wr];
}

static inline void ul_rt_telem_write_commit(void)
{
    uint32_t next = (UL_RT_IDX_LOAD(&ul_rt_telem_idx) ^ 1u) & 1u;
    UL_RT_IDX_STORE(&ul_rt_telem_idx, next);
}

static inline void ul_rt_notes_read_u32(uint32_t *out9)
{
    if (!out9) return;
    uint32_t rd = UL_RT_IDX_LOAD(&ul_rt_notes_idx) & 1u;
    const uint32_t *src = (const uint32_t *)&ul_rt_notes_buf[rd];
    uint32_t i;
    for (i = 0u; i < UL_RT_NOTES_WORDS; i++)
        out9[i] = src[i];
}

static inline void ul_rt_notes_write_begin(ul_rt_notes_t **out_ptr)
{
    uint32_t wr = (UL_RT_IDX_LOAD(&ul_rt_notes_idx) ^ 1u) & 1u;
    *out_ptr = &ul_rt_notes_buf[wr];
}

static inline void ul_rt_notes_write_commit(void)
{
    uint32_t next = (UL_RT_IDX_LOAD(&ul_rt_notes_idx) ^ 1u) & 1u;
    UL_RT_IDX_STORE(&ul_rt_notes_idx, next);
}

#endif /* UNLEASHED_UL_RT_TELEM_H */
