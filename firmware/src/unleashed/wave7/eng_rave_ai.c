/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * #84 RAVE-AI v2 (ENG_RAVE_AI, ENGI_RAVE_AI = 84u):
 *   Clean-Room Neural Latent-Space Timbre Synthesizer (float32, zero heap allocations)
 *
 *   DSP Architecture:
 *     1. 8-D Continuous Latent Space z = [z_0 .. z_7] & Trajectory Encoders:
 *        - 12 curated neural timbre archetypes (MODEL: VIOLIN, TENOR, GLASS, TAKO,
 *          SYNTH, GUITAR, BRASS, CHOIR, ABYSS H2O, SCRAP MTL, CHITIN, ELDRITCH)
 *        - Smooth LATENT X / LATENT Y manifold morphing + Ornstein-Uhlenbeck
 *          Brownian neural jitter (DIFFUSION / TEMP)
 *        - Live Timbre Transfer (LIVE AIN / Inter-Track Sidechain via ul_sc_read_sample):
 *          block-rate RMS, ZCR brightness centroid, and spectral flux tracking
 *        - Real-time External LiteRT Hook API: ul_rave_inject_latent() /
 *          ul_rave_read_latent() with lock-free seqlock & [-3.0, 3.0] NaN guard
 *     2. Fixed-Weight Quantized-Inspired Tanh-MLP Neural Decoder (10 -> 12 -> 21):
 *        - Decodes (z[0..7], pitch, velocity) + v2 archetype biases -> 16 spectral
 *          harmonic weights, 4 PQMF-style filtered-noise resonator gains, and dispersion
 *     3. Audio-Rate 16-Harmonic Complex-Phasor Bank + Inharmonic Metal/Chitin Modes
 *        + 4-Band SVF Noise/Impulse Exciter + Dual Formant Shaping + 2-Stage Allpass
 *        Dispersion + ADAA2 Limiter + 18 Hz DC Blocker.
 */
#ifndef UNLEASHED_ENG_RAVE_AI_C
#define UNLEASHED_ENG_RAVE_AI_C

#include "../dsp_float.h"
#include "../ul_vapro_wdf.h"
#include "../../fl_simd.h"
#include "../ul_dsp_compat.h"

#ifndef ENGI_RAVE_AI
#define ENGI_RAVE_AI 84u
#endif

#ifndef NTRK
#define NTRK 8u
#endif

#if (defined(__clang__) || defined(__GNUC__)) && !defined(__PI32V2__)
#define RAVE_FENCE_REL() __atomic_thread_fence(__ATOMIC_RELEASE)
#define RAVE_FENCE_ACQ() __atomic_thread_fence(__ATOMIC_ACQUIRE)
#define RAVE_SEQ_LOAD(p) __atomic_load_n((p), __ATOMIC_ACQUIRE)
#define RAVE_SEQ_STORE(p, v) __atomic_store_n((p), (v), __ATOMIC_RELEASE)
#else
#ifndef RING_PUBLISH
#define RING_PUBLISH() __asm__ volatile("" ::: "memory")
#endif
#define RAVE_FENCE_REL() RING_PUBLISH()
#define RAVE_FENCE_ACQ() RING_PUBLISH()
#define RAVE_SEQ_LOAD(p) (*(p))
#define RAVE_SEQ_STORE(p, v) do { *(p) = (v); } while (0)
#endif

#define RAVE_MODELS        12u
#define RAVE_LATENT_DIM    8u
#define RAVE_MLP_IN        10u
#define RAVE_MLP_HID       12u
#define RAVE_HARMONICS     16u
#define RAVE_NOISE_BANDS   4u
#define N_RAVE_AI_PRESETS  32u

enum {
    RAVE_VIOLIN = 0,
    RAVE_TENOR,
    RAVE_GLASS,
    RAVE_TAKO,
    RAVE_SYNTH,
    RAVE_GUITAR,
    RAVE_BRASS,
    RAVE_CHOIR,
    RAVE_ABYSS_H2O,
    RAVE_SCRAP_MTL,
    RAVE_CHITIN,
    RAVE_ELDRITCH
};

static const char *const N_RAVE_MODEL[RAVE_MODELS] = {
    "VIOLIN", "TENOR", "GLASS", "TAKO", "SYNTH", "GUITAR", "BRASS", "CHOIR",
    "ABYSS H2O", "SCRAP MTL", "CHITIN", "ELDRITCH"
};

/* ---------------------------------------------------------------------------
 * External LiteRT / Hexagon NPU Latent Injection Hook API (Lock-Free Seqlock)
 * --------------------------------------------------------------------------- */
typedef struct {
    float             z[RAVE_LATENT_DIM];
    float             harm64[64];
    float             noise16[16];
    float             disp64;
    volatile uint32_t seq;
    volatile uint8_t  active;
    volatile uint8_t  npu_64h_active;
} ul_rave_ext_slot_t;

static ul_rave_ext_slot_t ul_rave_ext[NTRK];

static void ul_rave_inject_spectral64(uint32_t track, const float *h64, const float *n16, float disp)
{
    uint32_t ti = track % NTRK;
    ul_rave_ext_slot_t *slot = &ul_rave_ext[ti];
    uint32_t s = RAVE_SEQ_LOAD(&slot->seq), k;
    RAVE_SEQ_STORE(&slot->seq, s + 1u);
    RAVE_FENCE_REL();
    if (!h64) {
        slot->npu_64h_active = 0u;
    } else {
        for (k = 0u; k < 64u; k++) {
            float v = h64[k];
            if (!(v >= 0.0f && v <= 4.0f)) v = 0.0f;
            slot->harm64[k] = v;
        }
        for (k = 0u; k < 16u; k++) {
            float v = n16 ? n16[k] : 0.0f;
            if (!(v >= 0.0f && v <= 2.0f)) v = 0.0f;
            slot->noise16[k] = v;
        }
        slot->disp64 = (disp >= 0.0f && disp <= 1.0f) ? disp : 0.25f;
        slot->npu_64h_active = 1u;
    }
    RAVE_FENCE_REL();
    RAVE_SEQ_STORE(&slot->seq, s + 2u);
}

static void ul_rave_inject_latent(uint32_t track, const float *z8, uint32_t dim)
{
    uint32_t ti = track % NTRK;
    ul_rave_ext_slot_t *slot = &ul_rave_ext[ti];
    uint32_t s = RAVE_SEQ_LOAD(&slot->seq);
    uint32_t k;

    RAVE_SEQ_STORE(&slot->seq, s + 1u); /* odd: writer active */
    RAVE_FENCE_REL();
    if (!z8 || dim == 0u) {
        for (k = 0u; k < RAVE_LATENT_DIM; k++)
            slot->z[k] = 0.0f;
        slot->active = 0u;
    } else {
        uint32_t n = (dim < RAVE_LATENT_DIM) ? dim : RAVE_LATENT_DIM;
        for (k = 0u; k < n; k++) {
            float v = z8[k];
            fm_bits_t b;
            b.f = v;
            if ((b.u & 0x7F800000u) == 0x7F800000u)
                v = 0.0f;
            else if (v > 3.0f)
                v = 3.0f;
            else if (v < -3.0f)
                v = -3.0f;
            slot->z[k] = v;
        }
        for (; k < RAVE_LATENT_DIM; k++)
            slot->z[k] = 0.0f;
        slot->active = 1u;
    }
    RAVE_FENCE_REL();
    RAVE_SEQ_STORE(&slot->seq, s + 2u); /* even: committed */
}

static uint32_t ul_rave_read_latent(uint32_t track, float *out_z8)
{
    uint32_t ti = track % NTRK;
    const ul_rave_ext_slot_t *slot = &ul_rave_ext[ti];
    uint32_t s1, s2, k, tries = 0u;
    float tmp[RAVE_LATENT_DIM];

    do {
        s1 = RAVE_SEQ_LOAD(&slot->seq);
        RAVE_FENCE_ACQ();
        for (k = 0u; k < RAVE_LATENT_DIM; k++)
            tmp[k] = slot->z[k];
        RAVE_FENCE_ACQ();
        s2 = RAVE_SEQ_LOAD(&slot->seq);
        tries++;
    } while (((s1 != s2) || (s1 & 1u)) && tries < 8u);

    if (out_z8) {
        for (k = 0u; k < RAVE_LATENT_DIM; k++) {
            float v = tmp[k];
            if (!(v >= -3.0f && v <= 3.0f))
                v = 0.0f;
            out_z8[k] = v;
        }
    }
    return s2;
}

/* 12 Curated 8-D Neural Archetypes:
 * [0] brightness, [1] odd/even parity, [2] formant focus, [3] dispersion/glass,
 * [4] noise exciter, [5] body notch/comb, [6] transient bloom, [7] warmth/width */
static const float RAVE_MODEL_Z[RAVE_MODELS][RAVE_LATENT_DIM] = {
    /*  0: VIOLIN    */ {  0.65f,  0.85f,  0.45f, -0.30f,  0.55f,  0.40f, -0.45f,  0.35f },
    /*  1: TENOR     */ {  0.25f, -0.80f,  0.70f, -0.40f,  0.65f, -0.55f,  0.15f, -0.15f },
    /*  2: GLASS     */ {  0.90f,  0.20f, -0.25f,  1.25f, -0.55f,  0.75f,  0.60f,  0.80f },
    /*  3: TAKO      */ { -0.55f, -0.35f, -0.85f,  0.85f,  1.05f, -0.70f,  1.25f, -0.60f },
    /*  4: SYNTH     */ {  0.80f,  1.05f, -0.15f, -0.60f, -0.80f,  0.15f,  0.30f,  0.50f },
    /*  5: GUITAR    */ {  0.10f,  0.40f, -0.35f, -0.20f,  0.25f, -0.95f,  0.85f,  0.15f },
    /*  6: BRASS     */ {  0.75f,  0.95f,  0.35f, -0.45f,  0.20f,  0.55f,  0.45f, -0.25f },
    /*  7: CHOIR     */ { -0.10f,  0.15f,  1.20f,  0.10f,  0.50f,  0.25f, -0.70f,  1.10f },
    /*  8: ABYSS H2O */ { -0.90f, -0.45f, -0.95f,  0.55f,  0.65f,  0.75f, -0.70f,  1.35f },
    /*  9: SCRAP MTL */ {  1.15f, -0.55f,  0.45f,  1.45f,  1.10f, -1.05f,  1.05f, -0.75f },
    /* 10: CHITIN    */ {  0.95f, -0.90f,  0.65f,  0.95f,  1.35f,  1.15f,  1.45f, -0.95f },
    /* 11: ELDRITCH  */ { -0.45f, -0.75f,  1.35f,  0.65f,  0.75f, -0.85f, -0.35f,  1.15f },
};

/* Clean-room calibrated MLP layer-2 spectral & noise biases for v2 archetypes (8..11) */
static const float RAVE_V2_H_BIAS[4][RAVE_HARMONICS] = {
    /* ABYSS H2O: deep sub-abyssal pressure + steep upper rolloff */
    {  0.85f,  0.45f, -0.15f, -0.55f, -0.85f, -1.05f, -1.20f, -1.30f,
      -1.35f, -1.40f, -1.45f, -1.50f, -1.55f, -1.60f, -1.65f, -1.70f },
    /* SCRAP MTL: scraped inharmonic metal comb peaks */
    { -0.10f, -0.45f,  0.55f, -0.35f,  0.70f, -0.25f,  0.85f, -0.20f,
       0.90f,  0.10f,  0.85f,  0.15f,  0.75f,  0.20f,  0.65f,  0.15f },
    /* CHITIN: high brittle chitin comb resonances */
    { -0.25f, -0.55f,  0.20f,  0.45f, -0.40f,  0.65f,  0.75f, -0.35f,
       0.80f,  0.85f, -0.30f,  0.75f,  0.70f, -0.25f,  0.60f,  0.55f },
    /* ELDRITCH: hollow low throat vocal formants */
    {  0.60f,  0.25f,  0.75f, -0.20f,  0.55f, -0.45f,  0.30f, -0.60f,
      -0.40f, -0.75f, -0.65f, -0.85f, -0.90f, -1.00f, -1.05f, -1.10f },
};

static const float RAVE_V2_N_BIAS[4][RAVE_NOISE_BANDS] = {
    /* ABYSS H2O */ {  0.95f,  0.25f, -0.65f, -0.95f },
    /* SCRAP MTL */ { -0.35f,  0.35f,  0.90f,  0.80f },
    /* CHITIN    */ { -0.50f,  0.15f,  0.95f,  1.15f },
    /* ELDRITCH  */ {  0.75f,  0.85f,  0.15f,  0.25f },
};

/* Clean-room quantized-inspired MLP Decoder Layer 1: [12 x 10] weights + [12] bias */
static const float RAVE_W1[RAVE_MLP_HID][RAVE_MLP_IN] = {
    {  0.75f,  0.20f, -0.15f,  0.10f,  0.00f,  0.05f,  0.25f, -0.20f, -0.25f,  0.35f }, /* H0: upper rolloff/brightness */
    { -0.20f,  0.88f,  0.10f, -0.10f,  0.00f,  0.15f,  0.10f,  0.00f, -0.10f,  0.20f }, /* H1: even harmonic generator */
    {  0.15f, -0.82f,  0.20f,  0.15f,  0.05f, -0.10f,  0.10f,  0.10f,  0.00f,  0.15f }, /* H2: odd hollow reed axis */
    {  0.10f,  0.05f,  0.92f, -0.10f,  0.15f,  0.20f, -0.15f,  0.25f, -0.15f,  0.10f }, /* H3: mid/vocal formant peak */
    {  0.45f, -0.10f,  0.35f,  0.72f, -0.10f,  0.30f,  0.20f,  0.15f, -0.20f,  0.30f }, /* H4: glassy upper partials */
    { -0.40f,  0.10f, -0.35f,  0.15f,  0.10f, -0.25f, -0.10f,  0.78f,  0.15f, -0.10f }, /* H5: chest/sub warmth */
    {  0.05f,  0.15f,  0.10f, -0.15f,  0.10f,  0.90f,  0.20f,  0.00f,  0.05f,  0.15f }, /* H6: comb/notch spectral dip */
    { -0.25f,  0.00f, -0.20f,  0.25f,  0.88f, -0.15f,  0.45f, -0.20f, -0.05f,  0.35f }, /* H7: low/mid body noise */
    {  0.35f, -0.10f,  0.40f,  0.15f,  0.85f,  0.15f,  0.20f,  0.30f,  0.10f,  0.30f }, /* H8: air/bow/breath noise */
    {  0.20f,  0.15f,  0.05f,  0.85f, -0.10f,  0.20f,  0.30f,  0.45f,  0.05f,  0.15f }, /* H9: allpass phase dispersion */
    {  0.55f,  0.45f, -0.25f, -0.20f, -0.10f,  0.10f,  0.65f, -0.10f, -0.20f,  0.45f }, /* H10: brass/pluck transient bloom */
    { -0.15f,  0.20f,  0.65f,  0.30f,  0.15f, -0.35f, -0.40f,  0.65f, -0.10f,  0.10f }, /* H11: choir/pad lush mid-cluster */
};

static const float RAVE_B1[RAVE_MLP_HID] = {
    -0.10f,  0.05f,  0.10f,  0.00f, -0.20f,  0.25f,  0.00f, -0.15f, -0.20f, -0.15f, -0.10f,  0.05f
};

/* MLP Layer 2: [16 harmonics + 4 noise bands + 1 dispersion] x 12 hidden */
static const float RAVE_W2_H[RAVE_HARMONICS][RAVE_MLP_HID] = {
    { -0.15f,  0.05f,  0.20f, -0.10f, -0.15f,  0.75f,  0.10f, -0.10f, -0.05f,  0.00f, -0.10f,  0.30f }, /* h1 */
    {  0.25f,  0.72f, -0.45f,  0.15f, -0.10f,  0.45f,  0.25f,  0.05f,  0.00f,  0.00f,  0.25f,  0.35f }, /* h2 */
    {  0.35f,  0.15f,  0.70f,  0.35f,  0.15f,  0.15f, -0.35f,  0.00f,  0.05f,  0.05f,  0.35f,  0.40f }, /* h3 */
    {  0.45f,  0.68f, -0.50f,  0.45f,  0.25f, -0.10f, -0.20f,  0.00f,  0.05f,  0.15f,  0.40f,  0.25f }, /* h4 */
    {  0.55f,  0.20f,  0.62f,  0.55f,  0.35f, -0.20f,  0.30f,  0.00f,  0.10f,  0.15f,  0.45f,  0.20f }, /* h5 */
    {  0.62f,  0.65f, -0.45f,  0.40f,  0.42f, -0.25f,  0.25f,  0.00f,  0.10f,  0.20f,  0.42f,  0.10f }, /* h6 */
    {  0.68f,  0.15f,  0.58f,  0.25f,  0.52f, -0.30f, -0.30f,  0.05f,  0.15f,  0.25f,  0.40f,  0.05f }, /* h7 */
    {  0.72f,  0.60f, -0.40f,  0.15f,  0.60f, -0.35f, -0.20f,  0.05f,  0.15f,  0.30f,  0.38f, -0.05f }, /* h8 */
    {  0.75f,  0.15f,  0.52f,  0.10f,  0.65f, -0.35f,  0.25f,  0.05f,  0.18f,  0.32f,  0.35f, -0.10f }, /* h9 */
    {  0.78f,  0.55f, -0.35f,  0.05f,  0.70f, -0.40f,  0.20f,  0.05f,  0.18f,  0.35f,  0.32f, -0.15f }, /* h10 */
    {  0.80f,  0.10f,  0.48f,  0.00f,  0.74f, -0.40f, -0.25f,  0.05f,  0.20f,  0.38f,  0.30f, -0.15f }, /* h11 */
    {  0.82f,  0.50f, -0.32f, -0.05f,  0.76f, -0.42f, -0.15f,  0.05f,  0.20f,  0.40f,  0.28f, -0.20f }, /* h12 */
    {  0.84f,  0.10f,  0.42f, -0.08f,  0.78f, -0.45f,  0.20f,  0.05f,  0.22f,  0.42f,  0.25f, -0.20f }, /* h13 */
    {  0.85f,  0.46f, -0.28f, -0.10f,  0.80f, -0.45f,  0.15f,  0.05f,  0.22f,  0.44f,  0.22f, -0.22f }, /* h14 */
    {  0.86f,  0.08f,  0.36f, -0.12f,  0.82f, -0.48f, -0.20f,  0.05f,  0.24f,  0.45f,  0.20f, -0.25f }, /* h15 */
    {  0.88f,  0.42f, -0.24f, -0.15f,  0.84f, -0.48f, -0.15f,  0.05f,  0.25f,  0.46f,  0.18f, -0.25f }, /* h16 */
};

static const float RAVE_B2_H[RAVE_HARMONICS] = {
     0.95f,  0.35f,  0.15f, -0.10f, -0.25f, -0.40f, -0.52f, -0.64f,
    -0.74f, -0.84f, -0.92f, -1.00f, -1.08f, -1.14f, -1.20f, -1.26f
};

static const float RAVE_W2_N[RAVE_NOISE_BANDS][RAVE_MLP_HID] = {
    { -0.25f,  0.00f,  0.05f, -0.20f, -0.15f,  0.35f, -0.20f,  0.90f,  0.10f,  0.10f,  0.35f, -0.10f }, /* ~290 Hz body thump */
    {  0.10f,  0.05f,  0.15f,  0.45f,  0.05f,  0.10f, -0.25f,  0.75f,  0.35f,  0.15f,  0.20f,  0.25f }, /* ~880 Hz chest/wood */
    {  0.35f,  0.00f,  0.10f,  0.65f,  0.25f, -0.20f,  0.15f,  0.25f,  0.85f,  0.20f,  0.10f,  0.30f }, /* ~2400 Hz bow/breath */
    {  0.55f, -0.05f,  0.05f,  0.25f,  0.55f, -0.35f,  0.10f, -0.10f,  0.95f,  0.40f,  0.25f,  0.15f }, /* ~5800 Hz air shimmer */
};

static const float RAVE_B2_N[RAVE_NOISE_BANDS] = {
    -0.45f, -0.35f, -0.30f, -0.40f
};

typedef struct {
    float           ph;
    float           ph_inh;
    float           imp_env;
    float           lfo_ph;
    float           z_jit[RAVE_LATENT_DIM];
    float           hw_cur[RAVE_HARMONICS];
    float           nw_cur[RAVE_NOISE_BANDS];
    float           noise_s1[RAVE_NOISE_BANDS];
    float           noise_s2[RAVE_NOISE_BANDS];
    float           ap1;
    float           ap2;
    float           dc_xl;
    float           dc_yl;
    float           dc_xr;
    float           dc_yr;
    ul_tpt_smooth_t sm_lx;
    ul_tpt_smooth_t sm_ly;
    ul_tpt_smooth_t sm_harm;
    ul_tpt_smooth_t sm_noise;
    ul_tpt_smooth_t sm_fmt;
#if !defined(__PI32V2__)
    fm_adaa2_t      adaa2_l;
    fm_adaa2_t      adaa2_r;
#else
    float           adaa1_lx1, adaa1_lF1;
    float           adaa1_rx1, adaa1_rF1;
#endif
    uint32_t        rng;
    float           vel01;
    float           atk_burst;
    uint8_t         inited;
    uint8_t         rsv[3];
} rave_ai_vst_t;

typedef struct {
    rave_ai_vst_t v[NVOICE];
    float         sc_rms;
    float         sc_zcr;
    float         sc_flux;
    float         sc_prev_x;
    float         sc_prev_rms;
    float         sc_lfo_ph;
    uint8_t       inited;
    uint8_t       rsv_p[3];
} rave_ai_part_t;

#ifdef ENG_MEM_FITS
ENG_MEM_FITS("RAVE-AI", sizeof(rave_ai_part_t));
#endif
_Static_assert(sizeof(rave_ai_part_t) <= 16384u, "RAVE-AI state exceeds 16384 B");

static inline float rv_clampf(float x, float lo, float hi)
{
    return x < lo ? lo : (x > hi ? hi : x);
}

static inline float rv_flushf(float x)
{
    if (!(x >= -16.0f && x <= 16.0f))
        return 0.0f;
    return fm_flush(x);
}

static inline float rv_wrap01(float x)
{
    x -= fm_floorf(x);
    if (x < 0.0f) x += 1.0f;
    if (x >= 1.0f) x -= 1.0f;
    return x;
}

static inline float rv_rand_bi(uint32_t *rng)
{
    uint32_t s = *rng;
    if (s == 0u) s = 0x9E3779B9u;
    s ^= s << 13;
    s ^= s >> 17;
    s ^= s << 5;
    *rng = s;
    return ((float)(int32_t)(s >> 8) * (1.0f / 8388608.0f)) - 1.0f;
}

static void rave_ai_note_on(track_t *t, voice_t *v)
{
    uint32_t ti = (uint32_t)(t - trk);
    uint32_t vi = (uint32_t)(v - t->v);
    rave_ai_part_t *pm;
    rave_ai_vst_t *vs;
    const int16_t *p = t->p;
    float vel01;
    uint32_t k;

    if (ti >= NPART)
        ti %= NPART;
    if (vi >= NVOICE)
        return;

    pm = (rave_ai_part_t *)ENG_MEM(ti);
    if (!pm->inited) {
        pm->sc_rms = 0.0f;
        pm->sc_zcr = 0.0f;
        pm->sc_flux = 0.0f;
        pm->sc_prev_x = 0.0f;
        pm->sc_prev_rms = 0.0f;
        pm->sc_lfo_ph = 0.0f;
        pm->inited = 1u;
    }
    vs = &pm->v[vi];
    vel01 = rv_clampf((float)v->vel * (1.0f / 127.0f), 0.10f, 1.0f);

    if (!vs->inited) {
        memset(vs, 0, sizeof *vs);
        vs->inited = 1u;
#if !defined(__PI32V2__)
        fm_adaa2_init(&vs->adaa2_l);
        fm_adaa2_init(&vs->adaa2_r);
#endif
        ul_tpt_smooth_snap(&vs->sm_lx,    (float)clamp(p[P_E1], -64, 63) * (1.0f / 63.0f));
        ul_tpt_smooth_snap(&vs->sm_ly,    (float)clamp(p[P_E2], -64, 63) * (1.0f / 63.0f));
        ul_tpt_smooth_snap(&vs->sm_harm,  (float)clamp(p[P_E4], 0, 127)  * (1.0f / 127.0f));
        ul_tpt_smooth_snap(&vs->sm_noise, (float)clamp(p[P_E5], 0, 127)  * (1.0f / 127.0f));
        ul_tpt_smooth_snap(&vs->sm_fmt,   (float)clamp(p[P_E6], -64, 63) * (1.0f / 63.0f));
        vs->hw_cur[0] = 0.70f;
    }

    vs->ph = rv_wrap01((float)(vi & 7u) * 0.125f);
    vs->ph_inh = rv_wrap01((float)(vi & 7u) * 0.19f);
    vs->lfo_ph = rv_wrap01((float)(vi & 3u) * 0.25f);
    vs->rng = (v->age * 2654435761u) ^ (vi * 2246822519u) ^ 0xA511E9B3u;
    if (vs->rng == 0u) vs->rng = 0x13572468u;
    for (k = 0u; k < RAVE_LATENT_DIM; k++)
        vs->z_jit[k] *= 0.25f;
    vs->vel01 = vel01;
    vs->atk_burst = 0.65f + 0.35f * vel01;
    vs->imp_env = ((uint32_t)clamp(p[P_E0], 0, (int)RAVE_MODELS - 1) == RAVE_CHITIN) ? (0.75f + 0.25f * vel01) : 0.0f;
}

static void rave_ai_render_f32(track_t *t, voice_t *v, float *out_l, float *out_r, uint32_t n, const vmod_t *m)
{
    uint32_t ti = (uint32_t)(t - trk);
    uint32_t vi = (uint32_t)(v - t->v);
    rave_ai_part_t *pm;
    rave_ai_vst_t *vs;
    const int16_t *p = t->p;
    float fs = (float)FS;
    float inv_fs = 1.0f / fs;

    if (!out_l || !out_r || n == 0u || n > CTL || vi >= NVOICE)
        return;
    if (ti >= NPART)
        ti %= NPART;

    pm = (rave_ai_part_t *)ENG_MEM(ti);
    vs = &pm->v[vi];
    if (!vs->inited)
        rave_ai_note_on(t, v);

    uint32_t model = (uint32_t)clamp(p[P_E0], 0, (int)RAVE_MODELS - 1);
    float shape_mod = m ? ((float)(m->shape - (64 << 8)) * (0.45f / 16384.0f)) : 0.0f;
    float cut_mod   = m ? ((float)m->cutoff * (0.50f / (127.0f * 256.0f))) : 0.0f;

    float lx_tgt    = rv_clampf((float)clamp(p[P_E1], -64, 63) * (1.0f / 63.0f) + shape_mod * 0.5f, -1.0f, 1.0f);
    float ly_tgt    = rv_clampf((float)clamp(p[P_E2], -64, 63) * (1.0f / 63.0f), -1.0f, 1.0f);
    float diff_01   = rv_clampf((float)clamp(p[P_E3], 0, 127)  * (1.0f / 127.0f), 0.0f, 1.0f);
    float harm_tgt  = rv_clampf((float)clamp(p[P_E4], 0, 127)  * (1.0f / 127.0f), 0.0f, 1.0f);
    float noise_tgt = rv_clampf((float)clamp(p[P_E5], 0, 127)  * (1.0f / 127.0f), 0.0f, 1.0f);
    float fmt_tgt   = rv_clampf((float)clamp(p[P_E6], -64, 63) * (1.0f / 63.0f) + cut_mod, -1.0f, 1.0f);
    float stereo01  = rv_clampf((float)clamp(p[P_E7], 0, 127)  * (1.0f / 127.0f), 0.0f, 1.0f);

    uint32_t base_inc = (m && m->inc) ? m->inc : pitch_inc((uint32_t)clamp(v->pitch_cur, 0, 2047));
    if (base_inc == 0u)
        base_inc = 1u;
    float dt_1x = rv_clampf((float)base_inc * (1.0f / 4294967296.0f), 1e-5f, 0.42f);
    float f0_hz = dt_1x * fs;

    float g_sm = ul_tpt_smooth_G(85.0f, fs);
    float lx_cur    = rv_clampf(ul_tpt_smooth_step(&vs->sm_lx,    lx_tgt,    g_sm), -1.0f, 1.0f);
    float ly_cur    = rv_clampf(ul_tpt_smooth_step(&vs->sm_ly,    ly_tgt,    g_sm), -1.0f, 1.0f);
    float harm_cur  = rv_clampf(ul_tpt_smooth_step(&vs->sm_harm,  harm_tgt,  g_sm),  0.0f, 1.0f);
    float noise_cur = rv_clampf(ul_tpt_smooth_step(&vs->sm_noise, noise_tgt, g_sm),  0.0f, 1.0f);
    float fmt_cur   = rv_clampf(ul_tpt_smooth_step(&vs->sm_fmt,   fmt_tgt,   g_sm), -1.0f, 1.0f);

    /* Count active voices & find first active voice for per-block sidechain analysis */
    uint32_t n_act = 0u, vi_k;
    uint32_t first_vi = NVOICE;
    for (vi_k = 0u; vi_k < NVOICE; vi_k++) {
        if (t->v[vi_k].active) {
            if (first_vi >= NVOICE)
                first_vi = vi_k;
            n_act++;
        }
    }

    if (vi == first_vi || first_vi >= NVOICE) {
        pm->sc_lfo_ph = rv_wrap01(pm->sc_lfo_ph + (float)n * inv_fs * 0.37f);
#if defined(NTRK) && defined(UL_AIN_LEN) && FELUCCA_UNLEASHED
        {
            float sum_sq = 0.0f;
            float zcr_cnt = 0.0f;
            float flux_acc = 0.0f;
            float prev_x = pm->sc_prev_x;
            float inv_n = 1.0f / (float)n;
            uint32_t si;
            for (si = 0u; si < n; si++) {
                float sx = ul_sc_read_sample(ti, 0u, si);
                if (!(sx >= -2.0f && sx <= 2.0f))
                    sx = 0.0f;
                sum_sq += sx * sx;
                if ((sx >= 0.0f && prev_x < 0.0f) || (sx < 0.0f && prev_x >= 0.0f))
                    zcr_cnt += 1.0f;
                flux_acc += fm_fabsf(sx - prev_x);
                prev_x = sx;
            }
            pm->sc_prev_x = rv_flushf(prev_x);
            float blk_rms = fm_sqrtf(sum_sq * inv_n);
            float blk_zcr = rv_clampf(zcr_cnt * inv_n * 2.0f, 0.0f, 1.0f);
            float blk_diff = fm_fabsf(blk_rms - pm->sc_prev_rms);
            float blk_flux = rv_clampf((flux_acc * inv_n) * 1.4f + blk_diff * 4.5f, 0.0f, 1.0f);
            pm->sc_prev_rms = rv_flushf(blk_rms);
            float a_rms = (blk_rms > pm->sc_rms) ? 0.35f : 0.12f;
            pm->sc_rms  = rv_flushf(pm->sc_rms  + a_rms * (blk_rms  - pm->sc_rms));
            pm->sc_zcr  = rv_flushf(pm->sc_zcr  + 0.22f * (blk_zcr  - pm->sc_zcr));
            pm->sc_flux = rv_flushf(pm->sc_flux + 0.28f * (blk_flux - pm->sc_flux));
        }
#endif
    }

    vs->lfo_ph = rv_wrap01(vs->lfo_ph + (float)n * inv_fs * 0.42f);
    float lfo_s = fm_sin_turns(rv_wrap01(vs->lfo_ph + pm->sc_lfo_ph * 0.5f));
    float lfo_c = fm_sin_turns(rv_wrap01(vs->lfo_ph + pm->sc_lfo_ph * 0.5f + 0.25f));

    /* Update Brownian thermal diffusion in 8-D latent space */
    uint32_t j, k;
    float jit_step = diff_01 * diff_01 * 0.14f;
    for (j = 0u; j < RAVE_LATENT_DIM; j++) {
        vs->z_jit[j] = rv_clampf(vs->z_jit[j] * 0.96f + rv_rand_bi(&vs->rng) * jit_step, -0.65f, 0.65f);
    }

    /* Assemble 8-D latent vector z[0..7] from MODEL / External LiteRT hook + X/Y + DIFFUSION */
    float z_vec[RAVE_LATENT_DIM];
    float v2_w[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
    uint32_t ext_tr = ti % NTRK;
    if (ul_rave_ext[ext_tr].active) {
        ul_rave_read_latent(ext_tr, z_vec);
        for (j = 0u; j < RAVE_LATENT_DIM; j++) {
            float xy_off = (j < 4u) ? (lx_cur * 0.45f) : (ly_cur * 0.45f);
            z_vec[j] = rv_clampf(z_vec[j] + xy_off + vs->z_jit[j], -3.0f, 3.0f);
        }
    } else {
        uint32_t m_nb = (lx_cur >= 0.0f) ? ((model + 1u) % RAVE_MODELS) : ((model + RAVE_MODELS - 1u) % RAVE_MODELS);
        float lx_a = fm_fabsf(lx_cur);
        if (model >= 8u)
            v2_w[model - 8u] += (1.0f - lx_a);
        if (m_nb >= 8u)
            v2_w[m_nb - 8u] += lx_a;
        for (j = 0u; j < RAVE_LATENT_DIM; j++) {
            float z_base = RAVE_MODEL_Z[model][j] + lx_a * (RAVE_MODEL_Z[m_nb][j] - RAVE_MODEL_Z[model][j]);
            float y_axis = 0.0f;
            if (j == 0u) y_axis =  0.55f * ly_cur;
            if (j == 2u) y_axis =  0.85f * ly_cur;
            if (j == 3u) y_axis =  0.75f * ly_cur;
            if (j == 4u) y_axis =  0.40f * ly_cur;
            if (j == 7u) y_axis = -0.50f * ly_cur;
            z_vec[j] = rv_clampf(z_base + y_axis + vs->z_jit[j], -3.0f, 3.0f);
        }
    }

    /* Live Timbre Transfer (LIVE AIN / Inter-Track Sidechain) when sc_rms > 0.008f */
    float sc_env = 0.0f;
    float xfer = 0.0f;
    if (pm->sc_rms > 0.008f) {
        sc_env = rv_clampf((pm->sc_rms - 0.008f) * 3.2f, 0.0f, 1.0f);
        float xfer_boost = (p[P_E3] >= 40 || model >= 8u) ? 1.35f : 0.78f;
        xfer = rv_clampf(sc_env * (0.45f + 0.65f * diff_01) * xfer_boost, 0.0f, 1.35f);
        z_vec[0] = rv_clampf(z_vec[0] + xfer * (pm->sc_zcr * 2.2f - 0.55f), -3.0f, 3.0f);
        z_vec[1] = rv_clampf(z_vec[1] + xfer * ((pm->sc_zcr - 0.25f) * 1.1f), -3.0f, 3.0f);
        z_vec[2] = rv_clampf(z_vec[2] + xfer * ((pm->sc_zcr - 0.18f) * 1.65f + pm->sc_flux * 0.45f), -3.0f, 3.0f);
        z_vec[3] = rv_clampf(z_vec[3] + xfer * (pm->sc_flux * 1.25f), -3.0f, 3.0f);
        z_vec[4] = rv_clampf(z_vec[4] + xfer * (pm->sc_flux * 1.40f + pm->sc_zcr * 0.65f), -3.0f, 3.0f);
        z_vec[5] = rv_clampf(z_vec[5] + xfer * ((0.35f - pm->sc_zcr) * 0.85f), -3.0f, 3.0f);
        z_vec[6] = rv_clampf(z_vec[6] + xfer * (pm->sc_flux * 1.35f), -3.0f, 3.0f);
        z_vec[7] = rv_clampf(z_vec[7] + xfer * (sc_env * 0.90f - pm->sc_zcr * 0.55f), -3.0f, 3.0f);
    }

    float abyss_w  = v2_w[0];
    float metal_w  = v2_w[1];
    float chitin_w = v2_w[2];
    float eld_w    = v2_w[3];

    /* Fixed-weight quantized-inspired 2-layer Tanh-MLP Decoder (block rate) */
    float env_01 = m ? rv_clampf((float)m->envq15 * (1.0f / 32768.0f), 0.0f, 1.0f) : 1.0f;
    float pitch_norm = rv_clampf(((float)v->note - 60.0f) * (1.0f / 36.0f), -1.0f, 1.0f);
    float vel_norm   = (vs->vel01 * 2.0f - 1.0f) * (0.65f + 0.35f * env_01);

    float x_in[RAVE_MLP_IN];
    for (j = 0u; j < RAVE_LATENT_DIM; j++) x_in[j] = z_vec[j];
    x_in[8] = pitch_norm;
    x_in[9] = vel_norm;

    float h_hid[RAVE_MLP_HID];
    for (j = 0u; j < RAVE_MLP_HID; j++) {
        /* v5.28: 4-lane SIMD MLP dot product (first 8 latent dims) */
        fl_f32x4_t v_acc = fl_vfma4(fl_vloadu4(&RAVE_W1[j][0]), fl_vloadu4(&x_in[0]),
                                    fl_vmul4(fl_vloadu4(&RAVE_W1[j][4]), fl_vloadu4(&x_in[4])));
        float acc = RAVE_B1[j] + fl_vhsum4(v_acc) + RAVE_W1[j][8] * x_in[8] + RAVE_W1[j][9] * x_in[9];
        h_hid[j] = fm_tanhf(acc);
    }

    /* Decode 16 spectral harmonic weights + Formant spectral resonance + Nyquist tapering */
    float h_tgt[RAVE_HARMONICS];
    float sc_fmt_shift = xfer * (pm->sc_zcr - 0.20f) * 0.75f;
    float fmt_center_hz = f0_hz * fm_exp2f(1.6f + fmt_cur * 2.2f + z_vec[2] * 0.65f + sc_fmt_shift);
    if (abyss_w > 0.001f)
        fmt_center_hz *= (1.0f - 0.42f * abyss_w) * fm_exp2f(0.28f * abyss_w * lfo_s);
    if (eld_w > 0.001f)
        fmt_center_hz *= (1.0f - 0.35f * eld_w) * fm_exp2f(0.55f * eld_w * lfo_s);
    fmt_center_hz = rv_clampf(fmt_center_hz, f0_hz * 1.05f, 9500.0f);
    float fmt2_hz = rv_clampf(f0_hz * fm_exp2f(2.15f + fmt_cur * 1.35f + 0.65f * lfo_c), 160.0f, 2400.0f);

    float harm_bloom = 0.25f + 1.05f * harm_cur * (0.65f + 0.35f * env_01);
    if (xfer > 0.001f)
        harm_bloom += xfer * (0.25f * pm->sc_zcr + 0.20f * pm->sc_flux);
    float h_sq = 0.0f;

    for (k = 0u; k < RAVE_HARMONICS; k++) {
        float fh_dt = (float)(k + 1u) * dt_1x;
        float aa = (fh_dt >= 0.46f) ? 0.0f : (fh_dt > 0.34f ? (0.46f - fh_dt) * (1.0f / 0.12f) : 1.0f);
        float acc = RAVE_B2_H[k];
        for (j = 0u; j < RAVE_MLP_HID; j++)
            acc += RAVE_W2_H[k][j] * h_hid[j];
        for (j = 0u; j < 4u; j++) {
            if (v2_w[j] > 0.0001f)
                acc += v2_w[j] * RAVE_V2_H_BIAS[j][k];
        }
        float raw = 0.5f * (1.0f + fm_tanhf(acc));
        /* Formant spectral envelope around fmt_center_hz (+ secondary throat formant for ELDRITCH) */
        float fk_hz = (float)(k + 1u) * f0_hz;
        float oct_d = fm_log2f((fk_hz + 1.0f) / (fmt_center_hz + 1.0f));
        float fmt_bump = 0.72f + 0.78f * fm_expf(-0.95f * oct_d * oct_d);
        if (eld_w > 0.001f) {
            float oct_d2 = fm_log2f((fk_hz + 1.0f) / (fmt2_hz + 1.0f));
            fmt_bump += 0.52f * eld_w * fm_expf(-1.25f * oct_d2 * oct_d2);
        }
        float w = raw * fmt_bump * aa;
        if (k == 0u) {
            /* Solid fundamental anchor across pitch/latent space */
            w = fm_maxf(w, 0.52f);
        } else {
            float damp = fm_powf(rv_clampf(harm_bloom, 0.08f, 1.35f), (float)k * 0.28f);
            w *= damp * (0.18f + 0.95f * harm_cur);
        }
        h_tgt[k] = w;
        h_sq += w * w;
    }

    float h_norm = fm_rsqrtf(h_sq + 0.08f) * 1.18f;
    for (k = 0u; k < RAVE_HARMONICS; k++)
        h_tgt[k] *= h_norm;

    /* Decode 4 PQMF-style noise resonator band gains */
    float n_tgt[RAVE_NOISE_BANDS];
    float noise_scale = (0.04f + 0.62f * noise_cur * noise_cur) * (0.45f + 0.55f * vs->atk_burst);
    if (xfer > 0.001f)
        noise_scale = rv_clampf(noise_scale * (1.0f + xfer * (0.35f * sc_env + 0.95f * pm->sc_flux)), 0.0f, 0.95f);
    for (k = 0u; k < RAVE_NOISE_BANDS; k++) {
        float acc = RAVE_B2_N[k];
        for (j = 0u; j < RAVE_MLP_HID; j++)
            acc += RAVE_W2_N[k][j] * h_hid[j];
        for (j = 0u; j < 4u; j++) {
            if (v2_w[j] > 0.0001f)
                acc += v2_w[j] * RAVE_V2_N_BIAS[j][k];
        }
        float raw = 0.5f * (1.0f + fm_tanhf(acc));
        n_tgt[k] = raw * noise_scale;
    }

    /* Allpass dispersion coefficient from hidden neuron H9 + stereo width */
    float disp_c = rv_clampf(0.12f + 0.36f * (0.5f * (1.0f + h_hid[9])) + 0.14f * stereo01 + 0.12f * metal_w, 0.05f, 0.66f);

    /* v5.30: Lock-free seqlock snapshot for NPU DDSP-64H + 16N + disp64 extension */
    float npu_h64[64];
    float npu_n16_band[RAVE_NOISE_BANDS] = { 0.0f, 0.0f, 0.0f, 0.0f };
    float npu_disp = 0.0f;
    uint8_t npu_64h_ok = 0u;
    {
        ul_rave_ext_slot_t *slot = &ul_rave_ext[ext_tr];
        if (slot->npu_64h_active) {
            uint32_t s1 = slot->seq;
            if (!(s1 & 1u)) {
                float n16_tmp[16];
                uint32_t ks;
                for (ks = 0u; ks < 64u; ks++) npu_h64[ks] = slot->harm64[ks];
                for (ks = 0u; ks < 16u; ks++) n16_tmp[ks] = slot->noise16[ks];
                float d_tmp = slot->disp64;
                uint32_t s2 = slot->seq;
                if (s1 == s2 && slot->npu_64h_active) {
                    npu_64h_ok = 1u;
                    npu_disp = rv_clampf(d_tmp, 0.0f, 1.0f);
                    for (ks = 0u; ks < RAVE_NOISE_BANDS; ks++) {
                        uint32_t b0 = ks * 4u;
                        npu_n16_band[ks] = 0.25f * (n16_tmp[b0] + n16_tmp[b0 + 1u] + n16_tmp[b0 + 2u] + n16_tmp[b0 + 3u]);
                    }
                    disp_c = rv_clampf(disp_c * (1.0f - 0.5f * npu_disp) + 0.35f * npu_disp, 0.05f, 0.72f);
                }
            }
        }
    }
    if (npu_64h_ok) {
        for (k = 0u; k < RAVE_NOISE_BANDS; k++)
            n_tgt[k] = rv_clampf(n_tgt[k] + npu_n16_band[k] * 0.28f * (0.25f + 0.75f * noise_cur), 0.0f, 0.95f);
    }

    /* 4-band SVF noise resonator coefficients shifted by FORMANT & v2 archetypes */
    static const float NOISE_BASE_HZ[RAVE_NOISE_BANDS] = { 290.0f, 880.0f, 2400.0f, 5800.0f };
    float fmt_mul = fm_exp2f(fmt_cur * 1.1f + sc_fmt_shift * 0.6f);
    if (abyss_w > 0.001f)
        fmt_mul *= (1.0f - 0.45f * abyss_w);
    if (eld_w > 0.001f)
        fmt_mul *= (1.0f - 0.28f * eld_w * (0.5f + 0.5f * lfo_c));
    float qk_res = rv_clampf(0.32f - 0.16f * chitin_w - 0.10f * metal_w, 0.14f, 0.35f);
    float svf_a1[RAVE_NOISE_BANDS], svf_a2[RAVE_NOISE_BANDS], svf_a3[RAVE_NOISE_BANDS];
    for (k = 0u; k < RAVE_NOISE_BANDS; k++) {
        float fc = rv_clampf(NOISE_BASE_HZ[k] * fmt_mul, 80.0f, fs * 0.40f);
        float g  = fm_tanf(FM_PI * fc * inv_fs);
        float a1 = 1.0f / (1.0f + g * (g + qk_res));
        svf_a1[k] = a1;
        svf_a2[k] = g * a1;
        svf_a3[k] = g * svf_a2[k];
    }

    /* Inharmonic metallic / chitin modal ratios (strictly Nyquist-tapered) */
    float v2_m_sum = metal_w + chitin_w;
    float inh_ratio = (v2_m_sum > 0.001f) ? ((1.41421356f * metal_w + 2.319f * chitin_w) / v2_m_sum) : 1.41421356f;
    float dt_inh = dt_1x * inh_ratio;
    float inh_aa1 = (dt_inh >= 0.45f) ? 0.0f : (dt_inh > 0.34f ? (0.45f - dt_inh) * (1.0f / 0.11f) : 1.0f);
    float dt_inh2 = dt_1x * 2.0f;
    float inh_aa2 = (dt_inh2 >= 0.45f) ? 0.0f : (dt_inh2 > 0.34f ? (0.45f - dt_inh2) * (1.0f / 0.11f) : 1.0f);
    float metal_blend = (metal_w * 0.46f + chitin_w * 0.18f) * (0.28f + 0.58f * harm_cur);
    float eld_growl_depth = 0.16f * eld_w;

    float imp_dec = fm_expf(-inv_fs / 0.0038f);
    float click_thr = rv_clampf(0.9965f - 0.015f * diff_01 - 0.008f * noise_cur - 0.006f * xfer, 0.960f, 0.998f);

    /* Polyphony headroom guard */
    float poly_comp = (n_act > 1u) ? fm_rsqrtf(1.0f + 0.85f * (float)(n_act - 1u)) : 1.0f;
    float vel_gain  = 0.28f + 0.72f * vs->vel01;

    float amp0 = m ? ((float)m->amp0 * (1.0f / 32768.0f)) : 1.0f;
    float amp1 = m ? ((float)m->amp1 * (1.0f / 32768.0f)) : 1.0f;
    float d_amp = (amp1 - amp0) / (float)n;
    float vfs_scale = (float)VOICE_FS * (1.0f / 32768.0f) * 0.58f * poly_comp * vel_gain;

    if (p[P_VOICE] == V_MONO || f0_hz < 80.0f)
        stereo01 *= 0.15f;

    float side_w = stereo01 * 0.56f;
    float side_norm = (stereo01 > 0.002f) ? fm_rsqrtf(1.0f + side_w * side_w * 0.75f) : 1.0f;
    float pan_sgn = (vi & 1u) ? 1.0f : -1.0f;
    float atk_dec = fm_expf(-inv_fs / 0.045f);
    float smooth_s = 1.0f - fm_expf(-inv_fs / 0.006f);
    float exc_mod = 1.0f + xfer * (0.35f * sc_env + 0.65f * pm->sc_flux);

    float ph = vs->ph;
    float ph_inh = vs->ph_inh;
    float imp_env = vs->imp_env;
    float ap1 = vs->ap1, ap2 = vs->ap2;
    float dc_xl = vs->dc_xl, dc_yl = vs->dc_yl;
    float dc_xr = vs->dc_xr, dc_yr = vs->dc_yr;
    float atk_burst = vs->atk_burst;
    uint32_t i;

    for (i = 0u; i < n; i++) {
        atk_burst *= atk_dec;
        ph = rv_wrap01(ph + dt_1x);

        /* Fundamental phasor (cos, sin) + 16-harmonic complex rotation bank */
        float c1 = fm_sin_turns(rv_wrap01(ph + 0.25f));
        float s1 = fm_sin_turns(ph);
        float cr = c1;
        float sr = s1;
        float sum_mid = 0.0f;
        float sum_side = 0.0f;

        for (k = 0u; k < RAVE_HARMONICS; k++) {
            float hw = vs->hw_cur[k] + smooth_s * (h_tgt[k] - vs->hw_cur[k]);
            vs->hw_cur[k] = hw;
            float hk = sr * hw;
            sum_mid += hk;
            if (k > 0u)
                sum_side += ((k & 1u) ? -hk : hk) * side_w * pan_sgn;
            if (k + 1u < RAVE_HARMONICS) {
                float cr_next = cr * c1 - sr * s1;
                float sr_next = sr * c1 + cr * s1;
                cr = cr_next;
                sr = sr_next;
            }
        }
        /* v5.30 NPU DDSP-64H extension: lock-free snapshot validated via seqlock above */
        if (npu_64h_ok) {
            float cr_e = cr * c1 - sr * s1;
            float sr_e = sr * c1 + cr * s1;
            float ext_mid = 0.0f, ext_side = 0.0f;
            float disp_tilt = 1.0f - 0.32f * npu_disp;
            uint32_t ke;
            for (ke = RAVE_HARMONICS; ke < 64u; ke++) {
                float fdt = (float)(ke + 1u) * dt_1x;
                if (fdt >= 0.44f) break;
                float aa_e = (fdt > 0.36f) ? ((0.44f - fdt) * (1.0f / 0.08f)) : 1.0f;
                float hk_e = sr_e * npu_h64[ke] * 0.36f * aa_e * disp_tilt;
                ext_mid += hk_e;
                ext_side += ((ke & 1u) ? -hk_e : hk_e) * side_w * pan_sgn;
                float cr_n = cr_e * c1 - sr_e * s1;
                float sr_n = sr_e * c1 + cr_e * s1;
                cr_e = cr_n;
                sr_e = sr_n;
            }
            sum_mid += ext_mid;
            sum_side += ext_side;
        }

        /* Optional inharmonic metallic mode & eldritch throat modulation for v2 models */
        float s_inh1 = 0.0f;
        if (v2_m_sum > 0.001f) {
            ph_inh = rv_wrap01(ph_inh + dt_inh);
            s_inh1 = fm_sin_turns(ph_inh) * inh_aa1;
            float s_inh2 = fm_sin_turns(rv_wrap01(ph * 2.0f + s_inh1 * 0.22f)) * inh_aa2;
            float m_sig = (s_inh1 * 0.62f + s_inh2 * 0.38f) * metal_blend;
            sum_mid = sum_mid * (1.0f - 0.22f * metal_w) + m_sig;
            sum_side += m_sig * 0.65f * side_w * pan_sgn;
        }
        if (eld_growl_depth > 0.001f)
            sum_mid *= (1.0f + eld_growl_depth * lfo_s * s1);

        /* 4-band SVF filtered noise & chitin impulse exciter */
        float wn = rv_rand_bi(&vs->rng);
        float wn_exc = wn * exc_mod;
        if (metal_w > 0.001f)
            wn_exc *= (1.0f - 0.45f * metal_w) + 0.85f * metal_w * fm_fabsf(s_inh1);
        if (chitin_w > 0.001f) {
            imp_env *= imp_dec;
            if (wn > click_thr)
                imp_env = 0.72f + 0.28f * vs->vel01;
            wn_exc += (wn >= 0.0f ? 1.0f : -1.0f) * imp_env * chitin_w * (0.65f + 0.70f * noise_cur);
        }
        float n_sum = 0.0f;
        float n_side = 0.0f;
        for (k = 0u; k < RAVE_NOISE_BANDS; k++) {
            float nw = vs->nw_cur[k] + smooth_s * (n_tgt[k] - vs->nw_cur[k]);
            vs->nw_cur[k] = nw;
            float v3 = wn_exc - vs->noise_s2[k];
            float v1 = svf_a1[k] * vs->noise_s1[k] + svf_a2[k] * v3;
            float v2 = vs->noise_s2[k] + svf_a2[k] * vs->noise_s1[k] + svf_a3[k] * v3;
            vs->noise_s1[k] = rv_clampf(2.0f * v1 - vs->noise_s1[k], -4.0f, 4.0f);
            vs->noise_s2[k] = rv_clampf(2.0f * v2 - vs->noise_s2[k], -4.0f, 4.0f);
            float nb = v1 * nw * 0.45f;
            n_sum += nb;
            n_side += ((k & 1u) ? nb : -nb) * side_w * pan_sgn;
        }

        /* 2-stage allpass neural phase dispersion */
        float ap_in = sum_mid * 0.55f + n_sum * 0.35f;
        float y_ap1 = -disp_c * ap_in + ap1;
        ap1 = ap_in + disp_c * y_ap1;
        float y_ap2 = -disp_c * y_ap1 + ap2;
        ap2 = y_ap1 + disp_c * y_ap2;

        float sig_mid = (sum_mid * 0.84f + (y_ap2 - ap_in) * 0.22f + n_sum) * side_norm;
        float sig_side = (sum_side * 0.75f + (y_ap2 - ap_in) * 0.25f * side_w * pan_sgn + n_side) * side_norm;

        float l_in = sig_mid + sig_side;
        float r_in = (stereo01 > 0.002f) ? (sig_mid - sig_side) : l_in;

#if !defined(__PI32V2__)
        float y_l_sat = fm_tanh_adaa2(l_in * 1.12f, &vs->adaa2_l);
        float y_r_sat = (stereo01 > 0.002f) ? fm_tanh_adaa2(r_in * 1.12f, &vs->adaa2_r) : y_l_sat;
#else
        float y_l_sat = fm_tanh_adaa1(l_in * 1.12f, &vs->adaa1_lx1, &vs->adaa1_lF1);
        float y_r_sat = (stereo01 > 0.002f) ? fm_tanh_adaa1(r_in * 1.12f, &vs->adaa1_rx1, &vs->adaa1_rF1) : y_l_sat;
#endif

        /* 18 Hz DC blocker */
        float dc_l = y_l_sat - dc_xl + 0.9965f * dc_yl;
        dc_xl = y_l_sat;
        dc_yl = dc_l;

        float dc_r = y_r_sat - dc_xr + 0.9965f * dc_yr;
        dc_xr = y_r_sat;
        dc_yr = dc_r;

        float out_lf = fm_tanhf(dc_l * 1.08f) * 0.90f;
        float out_rf = (stereo01 > 0.002f) ? (fm_tanhf(dc_r * 1.08f) * 0.90f) : out_lf;

        float amp_cur = amp0 + d_amp * (float)i;
        float g_voice = amp_cur * vfs_scale;

        out_l[i] += out_lf * g_voice;
        out_r[i] += out_rf * g_voice;
    }

    vs->ph = ph;
    vs->ph_inh = ph_inh;
    vs->imp_env = rv_flushf(imp_env);
    vs->ap1 = rv_flushf(ap1);
    vs->ap2 = rv_flushf(ap2);
    vs->dc_xl = rv_flushf(dc_xl);
    vs->dc_yl = rv_flushf(dc_yl);
    vs->dc_xr = rv_flushf(dc_xr);
    vs->dc_yr = rv_flushf(dc_yr);
    vs->atk_burst = rv_flushf(atk_burst);
    for (k = 0u; k < RAVE_NOISE_BANDS; k++) {
        vs->noise_s1[k] = rv_flushf(vs->noise_s1[k]);
        vs->noise_s2[k] = rv_flushf(vs->noise_s2[k]);
    }
}

static void rave_ai_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    float fl[CTL], fr[CTL];
    int32_t *vside = ul_voice_side_ptr();
    int has_side = 0;
    uint32_t i;

    if (!out || n == 0u || n > CTL)
        return;

    for (i = 0u; i < n; i++) {
        fl[i] = 0.0f;
        fr[i] = 0.0f;
    }
    rave_ai_render_f32(t, v, fl, fr, n, m);

    for (i = 0u; i < n; i++) {
        float mf = 0.5f * (fl[i] + fr[i]);
        float sf = 0.5f * (fr[i] - fl[i]);
        out[i] += (int32_t)(mf >= 0.0f ? (mf * 32768.0f + 0.5f) : (mf * 32768.0f - 0.5f));
        if (sf != 0.0f) {
            vside[i] = (int32_t)(sf >= 0.0f ? (sf * 32768.0f + 0.5f) : (sf * 32768.0f - 0.5f));
            has_side = 1;
        } else {
            vside[i] = 0;
        }
    }
    if (has_side)
        ul_voice_side_commit();
}

/* 32 Curated Neural Latent-Space Presets (ZERO "INIT"):
 * {MODEL, LATENT X, LATENT Y, DIFFUSION, HARMONIC, NOISE EXC, FORMANT, STEREO W}, {A,D,S,R}, fenv, mono, FX, PAT */
static const preset_t RAVE_AI_PRESETS[N_RAVE_AI_PRESETS] = {
    { "NEURAL VIOLIN",   { RAVE_VIOLIN,   0,   6, 28,  92,  44,   4,  58 }, { 20, 88, 116, 52 }, 22, 0, FX(0, 28, 28, 68), PAT(5)  },
    { "LATENT SAX",   { RAVE_TENOR,    6,  10, 26,  86,  48,  10,  42 }, { 10, 86, 112, 42 }, 24, 1, FX(2, 20, 26, 54), PAT(4)  },
    { "GLASS MORPH",  { RAVE_GLASS,   14,  18, 22,  94,  18,  14,  78 }, {  0, 96,  80, 80 }, 24, 0, FX(0, 32, 36, 78), PAT(7)  },
    { "TAIKO AI",     { RAVE_TAKO,    -8, -14, 18,  78,  84, -22,  36 }, {  0, 92,  64, 40 }, 30, 0, FX(4, 10, 20, 48), PAT(12) },
    { "LATENT ARP",   { RAVE_SYNTH,   18, -12, 20,  96,  16,   8,  64 }, {  0, 88,  76, 44 }, 32, 0, FX(4, 22, 32, 52), PAT(3)  },
    { "NYLON AI",     { RAVE_GUITAR,   0,  -8, 16,  82,  26,  -6,  48 }, {  0, 94,  74, 54 }, 26, 0, FX(0, 18, 28, 56), PAT(3)  },
    { "HYBRID BRASS",   { RAVE_BRASS,   10,   4, 22,  98,  28,   6,  52 }, {  8, 86, 114, 44 }, 28, 0, FX(2, 22, 22, 48), PAT(4)  },
    { "ANGEL CHOIR",  { RAVE_CHOIR,    4,  20, 36,  84,  42,  16,  94 }, { 36, 96, 120, 82 }, 16, 0, FX(0, 44, 34, 82), PAT(5)  },

    { "DARK LATENT",    { RAVE_SYNTH,  -28, -32, 18,  74,  12, -26,  12 }, {  0, 76,  96, 28 }, 32, 1, FX(6,  8,  6, 16), PAT(2)  },
    { "CELLO GLASS",  { RAVE_VIOLIN,  42,  24, 30,  90,  32,  -4,  74 }, { 24, 92, 116, 68 }, 20, 0, FX(0, 34, 32, 74), PAT(5)  },
    { "GLITCH AI",    { RAVE_TAKO,    36,  28, 96, 104,  78,  24,  82 }, {  0, 90,  76, 42 }, 34, 0, FX(6, 24, 38, 58), PAT(13) },
    { "RHODES AI",    { RAVE_GLASS,   32, -16, 18,  78,  14, -10,  56 }, {  0, 92,  82, 62 }, 20, 0, FX(0, 30, 26, 58), PAT(6)  },
    { "FLUTE BELL",   { RAVE_TENOR,   46,  22, 24,  82,  36,  18,  62 }, { 12, 90, 108, 56 }, 20, 0, FX(0, 24, 30, 62), PAT(4)  },
    { "CYBER STRINGS",   { RAVE_VIOLIN, -22,  18, 34, 102,  38,  14,  88 }, { 32, 94, 120, 76 }, 18, 0, FX(0, 40, 30, 76), PAT(5)  },
    { "VOCAL LEAD",   { RAVE_CHOIR,  -16,  14, 28,  92,  40,  18,  48 }, {  6, 86, 114, 46 }, 24, 1, FX(2, 22, 28, 54), PAT(4)  },
    { "DREAM PAD",    { RAVE_CHOIR,  -24, -14, 42,  76,  34,  -8,  96 }, { 42, 96, 120, 86 }, 14, 0, FX(0, 46, 36, 84), PAT(5)  },

    { "SUB DIFFUSE",  { RAVE_TAKO,   -18, -36, 24,  68,  22, -34,   8 }, {  0, 78,  98, 28 }, 28, 1, FX(6,  6,  4, 16), PAT(8)  },
    { "TENOR REED",   { RAVE_TENOR,  -14,  -8, 20,  90,  42,   2,  34 }, {  8, 86, 112, 42 }, 22, 1, FX(0, 18, 24, 50), PAT(4)  },
    { "TAIKO SUB",    { RAVE_TAKO,    12, -28, 14,  82,  66, -30,  14 }, {  0, 82,  86, 30 }, 34, 1, FX(8,  6,  8, 18), PAT(8)  },
    { "PLUCK MORPH",  { RAVE_GUITAR, -26,  18, 22,  94,  30,  10,  64 }, {  0, 94,  72, 52 }, 30, 0, FX(2, 20, 30, 56), PAT(3)  },
    { "BRASS CHOIR",  { RAVE_BRASS,   44,  16, 30,  96,  32,  12,  84 }, { 16, 90, 116, 62 }, 22, 0, FX(0, 34, 28, 68), PAT(5)  },
    { "SILK NEURAL",  { RAVE_GUITAR,  36, -18, 34,  78,  28, -12,  88 }, { 38, 96, 120, 84 }, 16, 0, FX(0, 42, 34, 80), PAT(5)  },
    { "KOTO LATENT",  { RAVE_GUITAR, -34,  24, 18,  92,  36,  16,  54 }, {  0, 96,  68, 56 }, 28, 0, FX(0, 18, 30, 56), PAT(3)  },
    { "ACID NEURAL",  { RAVE_SYNTH,   22, -22, 26, 108,  20,  22,  22 }, {  0, 74,  82, 24 }, 42, 1, FX(10,12, 20, 26), PAT(1)  },

    { "CYBER ORGAN",       { RAVE_BRASS,     -28,  12, 16,  94,  18,   8,  68 }, {  0, 84, 122, 36 }, 12, 0, FX(0, 30, 18, 52), PAT(6)  },
    { "BELL TIMBRE",       { RAVE_GLASS,     -12,  30, 20, 100,  24,  24,  76 }, {  0, 96,  78, 82 }, 24, 0, FX(0, 28, 36, 78), PAT(7)  },

    { "COSMIC:RAVE ABYSS", { RAVE_ABYSS_H2O,   0, -28, 36,  74,  46, -34,  88 }, { 46, 98, 120, 88 }, 18, 0, FX(0, 44, 34, 86), PAT(5)  },
    { "LIVE TIMBRE WATER", { RAVE_ABYSS_H2O,   8,  12, 72,  84,  58, -12,  78 }, {  8, 92, 114, 68 }, 24, 0, FX(0, 38, 40, 80), PAT(7)  },
    { "SCRAPED HULL AI",   { RAVE_SCRAP_MTL,   0,  18, 48,  96,  68,  14,  76 }, { 14, 94, 112, 74 }, 28, 0, FX(2, 32, 36, 82), PAT(13) },
    { "CHITIN TRANSFER",   { RAVE_CHITIN,      0,  22, 64,  88,  76,  18,  62 }, {  0, 86,  66, 38 }, 34, 0, FX(2, 18, 32, 54), PAT(12) },
    { "ELDRITCH THROAT",   { RAVE_ELDRITCH,    0,  16, 44,  90,  52, -16,  84 }, { 26, 94, 118, 72 }, 20, 0, FX(0, 42, 30, 80), PAT(5)  },
    { "NEURAL LEVIATHAN",  { RAVE_ELDRITCH,  -18, -24, 38,  86,  44, -28,  22 }, {  4, 86, 112, 38 }, 32, 1, FX(6, 14, 14, 34), PAT(8)  },
};

static const char *const RAVE_AI_CAT[N_RAVE_AI_PRESETS] = {
    "STRING", "WIND",   "KEYS",   "PERC",   "PLUCK",  "PLUCK",  "BRASS",  "VOCAL",
    "BASS",   "STRING", "FX",     "KEYS",   "WIND",   "STRING", "VOCAL",  "PAD",
    "BASS",   "WIND",   "BASS",   "PLUCK",  "BRASS",  "PAD",    "PLUCK",  "BASS",
    "ORGAN",  "KEYS",
    "PAD",    "FX",     "FX",     "PERC",   "VOCAL",  "BASS"
};
_Static_assert(NELEM(RAVE_AI_CAT) == NELEM(RAVE_AI_PRESETS), "RAVE_AI_CAT matches presets");

static const engine_t ENG_RAVE_AI = {
    .name       = "RAVE-AI",
    .page_title = { "LATENT", "DECODER" },
    .edit = {
        { "MODEL",     F_ENUM,  0,  RAVE_MODELS - 1,  0, N_RAVE_MODEL, 0 },
        { "LATENT X",  F_BIPCT,-64,              63,  0, 0,            0 },
        { "LATENT Y",  F_BIPCT,-64,              63,  0, 0,            0 },
        { "DIFFUSION", F_PCT,   0,              127, 24, 0,            0 },
        { "HARMONIC",  F_PCT,   0,              127, 84, 0,            0 },
        { "NOISE EXC", F_PCT,   0,              127, 32, 0,            0 },
        { "FORMANT",   F_BIPCT,-64,              63,  0, 0,            0 },
        { "STEREO W",  F_PCT,   0,              127, 52, 0,            0 },
    },
    .presets  = RAVE_AI_PRESETS,
    .npresets = NELEM(RAVE_AI_PRESETS),
    .knob     = { P_E1, P_E2, P_E3, P_E6 },
    .poly     = NVOICE,
    .mem      = (uint16_t)sizeof(rave_ai_part_t),
    .keep     = 0u,
    .note_on  = rave_ai_note_on,
    .render   = rave_ai_render,
};

#endif /* UNLEASHED_ENG_RAVE_AI_C */
