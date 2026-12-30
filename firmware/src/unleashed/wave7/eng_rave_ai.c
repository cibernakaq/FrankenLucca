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
#include "../ul_dsp_compat.h"
#include "../../fl_orig/kernels/rave_ai_kernel.h"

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

#define RAVE_MODELS        FL_RAVE_MODELS
#define RAVE_LATENT_DIM    FL_RAVE_LATENT_DIM
#define RAVE_MLP_IN        FL_RAVE_MLP_IN
#define RAVE_MLP_HID       FL_RAVE_MLP_HID
#define RAVE_HARMONICS     FL_RAVE_HARMONICS
#define RAVE_NOISE_BANDS   FL_RAVE_NOISE_BANDS
#define N_RAVE_AI_PRESETS  32u

enum {
    RAVE_VIOLIN    = FL_RAVE_VIOLIN,
    RAVE_TENOR     = FL_RAVE_TENOR,
    RAVE_GLASS     = FL_RAVE_GLASS,
    RAVE_TAKO      = FL_RAVE_TAKO,
    RAVE_SYNTH     = FL_RAVE_SYNTH,
    RAVE_GUITAR    = FL_RAVE_GUITAR,
    RAVE_BRASS     = FL_RAVE_BRASS,
    RAVE_CHOIR     = FL_RAVE_CHOIR,
    RAVE_ABYSS_H2O = FL_RAVE_ABYSS_H2O,
    RAVE_SCRAP_MTL = FL_RAVE_SCRAP_MTL,
    RAVE_CHITIN    = FL_RAVE_CHITIN,
    RAVE_ELDRITCH  = FL_RAVE_ELDRITCH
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

    RAVE_SEQ_STORE(&slot->seq, s + 1u);
    RAVE_FENCE_REL();
    if (!z8 || dim == 0u) {
        for (k = 0u; k < RAVE_LATENT_DIM; k++) slot->z[k] = 0.0f;
        slot->active = 0u;
    } else {
        uint32_t n = (dim < RAVE_LATENT_DIM) ? dim : RAVE_LATENT_DIM;
        for (k = 0u; k < n; k++) {
            float v = z8[k];
            fm_bits_t b;
            b.f = v;
            if ((b.u & 0x7F800000u) == 0x7F800000u) v = 0.0f;
            else if (v > 3.0f) v = 3.0f;
            else if (v < -3.0f) v = -3.0f;
            slot->z[k] = v;
        }
        for (; k < RAVE_LATENT_DIM; k++) slot->z[k] = 0.0f;
        slot->active = 1u;
    }
    RAVE_FENCE_REL();
    RAVE_SEQ_STORE(&slot->seq, s + 2u);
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
        for (k = 0u; k < RAVE_LATENT_DIM; k++) tmp[k] = slot->z[k];
        RAVE_FENCE_ACQ();
        s2 = RAVE_SEQ_LOAD(&slot->seq);
        tries++;
    } while (((s1 != s2) || (s1 & 1u)) && tries < 8u);

    if (out_z8) {
        for (k = 0u; k < RAVE_LATENT_DIM; k++) {
            float v = tmp[k];
            if (!(v >= -3.0f && v <= 3.0f)) v = 0.0f;
            out_z8[k] = v;
        }
    }
    return s2;
}

typedef struct {
    fl_rave_voice_t v[NVOICE];
    float           sc_rms;
    float           sc_zcr;
    float           sc_flux;
    float           sc_prev_x;
    float           sc_prev_rms;
    float           sc_lfo_ph;
    uint8_t         inited;
    uint8_t         rsv_p[3];
} rave_ai_part_t;

#ifdef ENG_MEM_FITS
ENG_MEM_FITS("RAVE-AI", sizeof(rave_ai_part_t));
#endif
_Static_assert(sizeof(rave_ai_part_t) <= 16384u, "RAVE-AI state exceeds 16384 B");

static void rave_ai_note_on(track_t *t, voice_t *v)
{
    uint32_t ti = (uint32_t)(t - trk);
    uint32_t vi = (uint32_t)(v - t->v);
    if (ti >= NPART) ti %= NPART;
    if (vi >= NVOICE) return;
    rave_ai_part_t *pm = (rave_ai_part_t *)ENG_MEM(ti);
    if (!pm->inited) {
        pm->sc_rms = pm->sc_zcr = pm->sc_flux = pm->sc_prev_x = pm->sc_prev_rms = pm->sc_lfo_ph = 0.0f;
        pm->inited = 1u;
    }
    int16_t params[8];
    uint32_t k;
    for (k = 0u; k < 8u; k++) params[k] = t->p[P_E0 + k];
    uint32_t seed = (v->age * 2654435761u) ^ (vi * 2246822519u) ^ 0xA511E9B3u;
    fl_rave_note_on(&pm->v[vi], params, vi, (uint8_t)v->vel, seed);
}

static void rave_ai_render_f32(track_t *t, voice_t *v, float *out_l, float *out_r, uint32_t n, const vmod_t *m)
{
    uint32_t ti = (uint32_t)(t - trk);
    uint32_t vi = (uint32_t)(v - t->v);
    if (!out_l || !out_r || n == 0u || n > CTL || vi >= NVOICE) return;
    if (ti >= NPART) ti %= NPART;

    rave_ai_part_t *pm = (rave_ai_part_t *)ENG_MEM(ti);
    fl_rave_voice_t *vs = &pm->v[vi];
    if (!vs->inited) rave_ai_note_on(t, v);

    float fs = (float)FS;
    float inv_fs = 1.0f / fs;
    uint32_t n_act = 0u, vi_k, first_vi = NVOICE;
    for (vi_k = 0u; vi_k < NVOICE; vi_k++) {
        if (t->v[vi_k].active) {
            if (first_vi >= NVOICE) first_vi = vi_k;
            n_act++;
        }
    }
    if (vi == first_vi || first_vi >= NVOICE) {
        pm->sc_lfo_ph = fl_rv_wrap01(pm->sc_lfo_ph + (float)n * inv_fs * 0.37f);
#if defined(NTRK) && defined(UL_AIN_LEN) && FELUCCA_UNLEASHED
        {
            float sum_sq = 0.0f, zcr_cnt = 0.0f, flux_acc = 0.0f, prev_x = pm->sc_prev_x, inv_n = 1.0f / (float)n;
            uint32_t si;
            for (si = 0u; si < n; si++) {
                float sx = ul_sc_read_sample(ti, 0u, si);
                if (!(sx >= -2.0f && sx <= 2.0f)) sx = 0.0f;
                sum_sq += sx * sx;
                if ((sx >= 0.0f && prev_x < 0.0f) || (sx < 0.0f && prev_x >= 0.0f)) zcr_cnt += 1.0f;
                flux_acc += flm_fabsf(sx - prev_x);
                prev_x = sx;
            }
            pm->sc_prev_x = fl_rv_flushf(prev_x);
            float blk_rms = flm_sqrtf(sum_sq * inv_n);
            float blk_zcr = flm_clampf(zcr_cnt * inv_n * 2.0f, 0.0f, 1.0f);
            float blk_flux = flm_clampf((flux_acc * inv_n) * 1.4f + flm_fabsf(blk_rms - pm->sc_prev_rms) * 4.5f, 0.0f, 1.0f);
            pm->sc_prev_rms = fl_rv_flushf(blk_rms);
            float a_rms = (blk_rms > pm->sc_rms) ? 0.35f : 0.12f;
            pm->sc_rms  = fl_rv_flushf(pm->sc_rms  + a_rms * (blk_rms  - pm->sc_rms));
            pm->sc_zcr  = fl_rv_flushf(pm->sc_zcr  + 0.22f * (blk_zcr  - pm->sc_zcr));
            pm->sc_flux = fl_rv_flushf(pm->sc_flux + 0.28f * (blk_flux - pm->sc_flux));
        }
#endif
    }

    float ext_z8[RAVE_LATENT_DIM];
    float ext_h64[64];
    float ext_n16[16];
    fl_rave_ext_in_t ext;
    uint32_t ext_tr = ti % NTRK;
    memset(&ext, 0, sizeof(ext));
    ext.sc_rms = pm->sc_rms;
    ext.sc_zcr = pm->sc_zcr;
    ext.sc_flux = pm->sc_flux;
    ext.sc_lfo_ph = pm->sc_lfo_ph;
    if (ul_rave_ext[ext_tr].active) {
        ul_rave_read_latent(ext_tr, ext_z8);
        ext.ext_latent8 = ext_z8;
        ext.has_ext_latent = 1u;
    }
    if (ul_rave_ext[ext_tr].npu_64h_active) {
        ul_rave_ext_slot_t *slot = &ul_rave_ext[ext_tr];
        uint32_t s1 = slot->seq;
        if (!(s1 & 1u)) {
            uint32_t ks;
            for (ks = 0u; ks < 64u; ks++) ext_h64[ks] = slot->harm64[ks];
            for (ks = 0u; ks < 16u; ks++) ext_n16[ks] = slot->noise16[ks];
            float d_tmp = slot->disp64;
            uint32_t s2 = slot->seq;
            if (s1 == s2 && slot->npu_64h_active) {
                ext.ext_harm64 = ext_h64;
                ext.ext_noise16 = ext_n16;
                ext.ext_disp64 = d_tmp;
                ext.has_ext_64h = 1u;
            }
        }
    }

    uint32_t base_inc = (m && m->inc) ? m->inc : pitch_inc((uint32_t)clamp(v->pitch_cur, 0, 2047));
    if (base_inc == 0u) base_inc = 1u;
    float dt_1x     = flm_clampf((float)base_inc * (1.0f / 4294967296.0f), 1e-5f, 0.42f);
    float cut_mod   = m ? ((float)m->cutoff * (0.50f / (127.0f * 256.0f))) : 0.0f;
    float shape_mod = m ? ((float)(m->shape - (64 << 8)) * (0.45f / 16384.0f)) : 0.0f;
    float env_01    = m ? flm_clampf((float)m->envq15 * (1.0f / 32768.0f), 0.0f, 1.0f) : 1.0f;
    float amp0      = m ? ((float)m->amp0 * (1.0f / 32768.0f)) : 1.0f;
    float amp1      = m ? ((float)m->amp1 * (1.0f / 32768.0f)) : 1.0f;
    float vfs_scale = (float)VOICE_FS * (1.0f / 32768.0f) * 0.58f;
    float poly_comp = (n_act > 1u) ? flm_rsqrtf(1.0f + 0.85f * (float)(n_act - 1u)) : 1.0f;

    fl_orig_voice_in_t in;
    uint32_t k;
    memset(&in, 0, sizeof(in));
    in.sample_rate = fs;
    in.note = (uint8_t)v->note;
    in.vel_raw = (float)v->vel;
    in.gate = v->gate ? 1u : 0u;
    for (k = 0u; k < 8u; k++) in.p[k] = t->p[P_E0 + k];

    fl_rave_render_f32(vs, &in, &ext, vi, dt_1x, cut_mod, shape_mod, env_01, amp0, amp1,
                       vfs_scale, poly_comp, (t->p[P_VOICE] == V_MONO), out_l, out_r, n);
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
