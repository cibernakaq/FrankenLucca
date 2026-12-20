/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * End-to-End Float32 DSP Bus (T1-A):
 *   - ENG_RENDER_F32 side-table (zero felucca_engine.h ABI change)
 *   - Per-track float32 voice/spread/dpan accumulation buffers
 *   - Float32 Chorus & Delay delay-line buffers (no int16 quantization)
 *   - Float32 Audio-In ring buffer (parallel to legacy int16 ul_ain_ring)
 */
#ifndef UNLEASHED_UL_F32_BUS_H
#define UNLEASHED_UL_F32_BUS_H

#ifndef DLY_LEN
#define DLY_LEN 65536u
#endif
#ifndef CHO_LEN
#define CHO_LEN 2048u
#endif

#if FELUCCA_UNLEASHED
typedef void (*ul_render_f32_fn)(track_t *t, voice_t *v, float *out_l, float *out_r, uint32_t n, const vmod_t *m);
typedef uint32_t (*ul_post_f32_fn)(track_t *t, float *out_m, float *out_s, uint32_t n);
#ifdef UL_ENG_RENDER_F32_INIT
static ul_render_f32_fn ENG_RENDER_F32[NENGINES] = { UL_ENG_RENDER_F32_INIT };
#else
static ul_render_f32_fn ENG_RENDER_F32[NENGINES];
#endif
#ifdef UL_ENG_POST_F32_INIT
static ul_post_f32_fn ENG_POST_F32[NENGINES] = { UL_ENG_POST_F32_INIT };
#else
static ul_post_f32_fn ENG_POST_F32[NENGINES];
#endif

static inline void ul_reg_render_f32(uint32_t ei, ul_render_f32_fn fn)
{
    if (ei < NENGINES)
        ENG_RENDER_F32[ei] = fn;
}
#define UL_REG_RENDER_F32(ei, fn) ul_reg_render_f32((uint32_t)(ei), (fn))
#endif

#if FELUCCA_UNLEASHED && !defined(__PI32V2__)

/* IEEE-754 fast-math-safe finite check */
static inline int ul_bus_isfinite(float x)
{
    union { float f; uint32_t u; } b;
    b.f = x;
    return (b.u & 0x7F800000u) != 0x7F800000u;
}

static inline float ul_bus_sanitize_f32(float x)
{
    union { float f; uint32_t u; } b;
    if (!ul_bus_isfinite(x))
        return 0.0f;
    b.f = x;
    if ((b.u & 0x7F800000u) == 0u && (b.u & 0x007FFFFFu) != 0u)
        return 0.0f;
    return x;
}

/* 4-point Hermite interpolation matching phys_dsp.c hermite4_q15 */
static inline float ul_hermite4_f32(float f, float y0, float y1, float y2, float y3)
{
    float c1 = 0.5f * (y2 - y0);
    float c2 = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3;
    float c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
    return (((c3 * f + c2) * f + c1) * f) + y1;
}

/* Linear below knee k, Pade tanh soft saturation above k */
static inline float ul_soft_knee_f32(float y, float k)
{
    float a = y < 0.0f ? -y : y;
    if (a <= k)
        return y;
    {
        float x = (a - k) * 2.0f;
        float t = (x >= 3.0f) ? 1.0f : (x * (27.0f + x * x) / (27.0f + 9.0f * x * x));
        a = k + 0.5f * t;
        return y < 0.0f ? -a : a;
    }
}

/* Per-track float32 voice render buffers (voice.c -> fx.c) */
static float ul_v_f32_m[NTRK][CTL];
static float ul_v_f32_sp[NTRK][CTL];
static float ul_v_f32_dpan[NTRK][CTL];
static uint8_t ul_v_f32_on[NTRK];
static uint8_t ul_v_f32_dpan_on[NTRK];

/* Float32 Chorus & Delay buffers (fx.c) */
static float ul_dly_buf_f32[DLY_LEN] __attribute__((section(".pool")));
static float ul_cho_buf_f32[CHO_LEN] __attribute__((section(".pool")));
static float ul_dly_lp_f32;
static uint32_t ul_dly_w_prev, ul_cho_w_prev;

static inline void ul_f32_dly_reset(void)
{
    memset(ul_dly_buf_f32, 0, sizeof ul_dly_buf_f32);
    ul_dly_lp_f32 = 0.0f;
    ul_dly_w_prev = 0u;
}

static inline void ul_f32_cho_reset(void)
{
    memset(ul_cho_buf_f32, 0, sizeof ul_cho_buf_f32);
    ul_cho_w_prev = 0u;
}

/* Float32 Audio-In ring buffer (parallel to int16 ul_ain_ring at ul_ain_w) */
static float ul_ain_ring_f32[UL_AIN_LEN] __attribute__((section(".pool")));

static inline float ul_ain_sanitize_f32(float fv)
{
    if (!ul_bus_isfinite(fv))
        return 0.0f;
    if (fv > 1.0f)
        return 1.0f;
    if (fv < -1.0f)
        return -1.0f;
    return fv;
}

static inline int32_t ul_f32_lround(float x)
{
    return (int32_t)(x >= 0.0f ? (x + 0.5f) : (x - 0.5f));
}

static inline void ul_ain_push_f32_sample(float fv)
{
    uint32_t idx;
    int32_t s;
    fv = ul_ain_sanitize_f32(fv);
    idx = (ul_ain_w++) & (UL_AIN_LEN - 1u);
    ul_ain_ring_f32[idx] = fv;
    s = ul_f32_lround(fv * 32767.0f);
    if (s > 32767) s = 32767;
    if (s < -32767) s = -32767;
    ul_ain_ring[idx] = (int16_t)s;
}

static inline void ul_ain_push_stereo_f32(const float *stereo, uint32_t frames)
{
    uint32_t i;
    if (!stereo || frames == 0u)
        return;
    for (i = 0u; i < frames; i++) {
        float l = ul_bus_sanitize_f32(stereo[2u * i]);
        float r = ul_bus_sanitize_f32(stereo[2u * i + 1u]);
        ul_ain_push_f32_sample(0.5f * (l + r));
    }
    ul_voc_ext_active_frames = 22050u;
}

static inline void ul_ain_push_stereo_s16_f32sync(const int16_t *stereo, uint32_t frames)
{
    uint32_t i;
    if (!stereo || frames == 0u)
        return;
    for (i = 0u; i < frames; i++) {
        int32_t m = ((int32_t)stereo[2u * i] + (int32_t)stereo[2u * i + 1u]) >> 1;
        int16_t s = (int16_t)(m > 32767 ? 32767 : (m < -32767 ? -32767 : m));
        uint32_t idx = (ul_ain_w++) & (UL_AIN_LEN - 1u);
        ul_ain_ring[idx] = s;
        ul_ain_ring_f32[idx] = (float)s * (1.0f / 32768.0f);
    }
    ul_voc_ext_active_frames = 22050u;
}

#endif /* FELUCCA_UNLEASHED && !defined(__PI32V2__) */

#endif /* UNLEASHED_UL_F32_BUS_H */
