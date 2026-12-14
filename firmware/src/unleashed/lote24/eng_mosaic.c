/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * #68 MOSAIC (ENG_MOSAIC, ENGI_MOSAIC = 68u) — Corpus-Based Concatenative Synthesis
 * (FluCoMa / CataRT-inspired):
 *   - 6 Pre-Analyzed Multi-Timbral Built-In Corpus Banks (64 micro-atoms each):
 *       VOCAL CHOP, GLASS BELL, ACOUST PLK, BRASS BITE, INDUST MTL, TAPE FIELD
 *     plus dynamic LIVE AIN (ul_ain_ring) and USR1..USR4 (ul_usr_pcm) corpus analysis
 *   - Real time-domain micro-atom feature analysis: centroid, AMDF f0_est, flatness, rms
 *   - 2D Corpus Lookup (X = BRIGHT/CENTROID, Y = PITCH/DENS) + k-NN (k = 1..6) selection
 *   - Crossfaded Hann/Tukey micro-grains (15..75 ms), 4-pt Catmull-Rom Hermite interpolation,
 *     optional MIDI pitch-lock (FREE / SOFT / LOCK), stereo pan jitter, and single ADAA2 safety
 *   - Live 240x241 Corpus Scatter Map & Grain Telemetry via ul_mosaic_vis[4]
 *
 * Zero heap allocations, zero libm calls (uses dsp_float.h), NaN/denormal guarded,
 * ENG_MEM <= 34816 B.
 */
#ifndef UNLEASHED_ENG_MOSAIC_C
#define UNLEASHED_ENG_MOSAIC_C

#include "../dsp_float.h"
#include "../ul_vapro_wdf.h"
#include "../ul_dsp_compat.h"
#include "ul_mosaic_vis.h"

#define MOSAIC_POLY        12u
#define MOSAIC_VOX_GRAINS  4u
#define MOSAIC_BANKS       6u
#define MOSAIC_ATOMS       MOSAIC_ATOMS_N

#if defined(__PI32V2__)
#define MOSAIC_ATOM_LEN    256u
#else
#define MOSAIC_ATOM_LEN    512u
#endif

typedef struct {
    float    cent;      /* Spectral centroid [0..1] */
    float    f0_est;    /* Normalized log f0 [0..1] (65.4 Hz .. 2093 Hz) */
    float    flatness;  /* Spectral flatness / noisiness [0..1] */
    float    rms;       /* Measured RMS [0..1] */
    uint32_t offset;    /* Sample offset in source buffer */
    uint16_t len;       /* Slice length in samples */
    uint16_t valid;     /* 1 = analyzed & usable */
} mosaic_atom_t;

typedef struct {
    float    pos;       /* Read cursor inside atom slice [0, len) */
    float    inc;       /* Sample increment per output sample */
    float    env_ph;    /* Window phase [0, 1) */
    float    env_inc;   /* 1 / grain_len_samples */
    float    gain;      /* Grain amplitude normalization + overlap compensation */
    float    pan_l;     /* Left equal-power pan gain */
    float    pan_r;     /* Right equal-power pan gain */
    uint16_t atom_idx;  /* Selected atom index [0..63] */
    uint8_t  bank_src;  /* Resolved source bank ID */
    uint8_t  active;    /* 1 = active */
} mosaic_grain_t;

typedef struct {
    mosaic_grain_t g[MOSAIC_VOX_GRAINS];
    float          spawn_ph;
    float          cur_x;
    float          cur_y;
    float          dc_x, dc_y;
    float          dc_xs, dc_ys;
#if !defined(__PI32V2__)
    fm_adaa2_t     adaa_l;
    fm_adaa2_t     adaa_s;
#else
    float          adaa_l_x1, adaa_l_F1;
    float          adaa_s_x1, adaa_s_F1;
#endif
    uint32_t       rng;
    uint32_t       rr_k;
    uint8_t        inited;
    uint8_t        last_atom;
} mosaic_vst_t;

typedef struct {
    mosaic_vst_t v[MOSAIC_POLY];
    uint32_t     live_scan_tick;
} mosaic_mem_t;

#ifdef ENG_MEM_FITS
ENG_MEM_FITS("MOSAIC", sizeof(mosaic_mem_t));
#else
_Static_assert(sizeof(mosaic_mem_t) <= 34816u, "MOSAIC state over ENG_MEM_PART");
#endif

/* Shared corpus PCM & pre-analyzed atom descriptor tables in .pool */
static int16_t       mosaic_bank_pcm[MOSAIC_BANKS][MOSAIC_ATOMS * MOSAIC_ATOM_LEN] UL_MOSAIC_POOL;
static mosaic_atom_t mosaic_bank_atoms[MOSAIC_BANKS][MOSAIC_ATOMS] UL_MOSAIC_POOL;
static uint8_t       mosaic_corpus_ready UL_MOSAIC_POOL;

#ifdef UL_AIN_LEN
static mosaic_atom_t mosaic_live_atoms[UL_VIS_NTRK][MOSAIC_ATOMS] UL_MOSAIC_POOL;
static uint8_t       mosaic_live_ready[UL_VIS_NTRK] UL_MOSAIC_POOL;
#endif

#ifdef UL_USR_SMP_SLOTS
static mosaic_atom_t mosaic_usr_atoms[UL_USR_SMP_SLOTS][MOSAIC_ATOMS] UL_MOSAIC_POOL;
static uint32_t      mosaic_usr_sig[UL_USR_SMP_SLOTS] UL_MOSAIC_POOL;
#endif

static inline float mosaic_clampf(float x, float lo, float hi)
{
    return x < lo ? lo : (x > hi ? hi : x);
}

static inline float mosaic_flushf(float x)
{
    if (!(x >= -16.0f && x <= 16.0f))
        return 0.0f;
    return fm_flush(x);
}

static inline uint32_t mosaic_rng(uint32_t *s)
{
    uint32_t x = *s ? *s : 0x4D4F5341u;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *s = x;
    return x;
}

static inline float mosaic_rand01(uint32_t *s)
{
    return (float)(mosaic_rng(s) >> 8) * (1.0f / 16777216.0f);
}

static inline float mosaic_rand_bi(uint32_t *s)
{
    return mosaic_rand01(s) * 2.0f - 1.0f;
}

/* Smooth Hann <-> Tukey (alpha = 0.35) micro-grain window over u in [0, 1] */
static inline float mosaic_window(float u, float tukey01)
{
    float uc = mosaic_clampf(u, 0.0f, 1.0f);
    float hann = 0.5f - 0.5f * fm_cosf(FM_TWO_PI * uc);
    float tuk = 1.0f;
    if (uc < 0.175f)
        tuk = 0.5f - 0.5f * fm_cosf(FM_PI * (uc / 0.175f));
    else if (uc > 0.825f)
        tuk = 0.5f - 0.5f * fm_cosf(FM_PI * ((1.0f - uc) / 0.175f));
    return hann + (tuk - hann) * mosaic_clampf(tukey01, 0.0f, 1.0f);
}

/* Real time-domain micro-atom analyzer: RMS, spectral centroid, flatness, AMDF f0 */
static void mosaic_analyze_slice(const int16_t *pcm, uint32_t mask, uint32_t offset, uint16_t len, mosaic_atom_t *out)
{
    uint32_t i;
    float sum_sq = 0.0f;
    float d1_sq = 0.0f;
    float d2_sq = 0.0f;
    float prev = 0.0f, prev_d1 = 0.0f;
    uint32_t zc = 0u;
    int32_t prev_s = 0;

    if (!pcm || len < 32u) {
        out->cent = 0.5f;
        out->f0_est = 0.5f;
        out->flatness = 0.25f;
        out->rms = 0.0f;
        out->offset = offset;
        out->len = len;
        out->valid = 0u;
        return;
    }

    for (i = 0u; i < len; i++) {
        uint32_t idx = mask ? ((offset + i) & mask) : (offset + i);
        int32_t si = (int32_t)pcm[idx];
        float x = (float)si * (1.0f / 32768.0f);
        float d1 = (i > 0u) ? (x - prev) : 0.0f;
        float d2 = (i > 1u) ? (d1 - prev_d1) : 0.0f;
        sum_sq += x * x;
        d1_sq += d1 * d1;
        d2_sq += d2 * d2;
        if (i > 0u && ((si >= 0 && prev_s < 0) || (si < 0 && prev_s >= 0)))
            zc++;
        prev = x;
        prev_d1 = d1;
        prev_s = si;
    }

    {
        float rms = fm_sqrtf(sum_sq / (float)len);
        float e_ratio = (sum_sq > 1e-8f) ? (d1_sq / sum_sq) : 0.0f;
        float cent_hf = 0.5f * fm_sqrtf(mosaic_clampf(e_ratio, 0.0f, 4.0f));
        float zc_norm = mosaic_clampf((float)zc / ((float)len * 0.35f), 0.0f, 1.0f);
        float cent = mosaic_clampf(0.68f * fm_powf(cent_hf + 1e-4f, 0.55f) + 0.32f * zc_norm, 0.0f, 1.0f);
        float rough = (d1_sq > 1e-8f) ? mosaic_clampf(d2_sq / (3.2f * d1_sq), 0.0f, 1.0f) : 0.0f;

        /* AMDF pitch detector over lags [22 .. min(len/2, 250)] */
        uint32_t max_lag = (uint32_t)len / 2u;
        uint32_t min_lag = 22u;
        if (max_lag > 250u) max_lag = 250u;
        uint32_t best_lag = 100u;

        if (max_lag > min_lag + 4u && rms > 0.002f) {
            uint32_t win_n = (uint32_t)len - max_lag;
            uint32_t lag;
            float min_val = 1e12f;
            float amdf_sum = 0.0f;
            uint32_t amdf_cnt = 0u;
            if (win_n > 128u) win_n = 128u;
            for (lag = min_lag; lag <= max_lag; lag += 2u) {
                uint32_t acc = 0u;
                uint32_t j;
                for (j = 0u; j < win_n; j += 2u) {
                    uint32_t i0 = mask ? ((offset + j) & mask) : (offset + j);
                    uint32_t i1 = mask ? ((offset + j + lag) & mask) : (offset + j + lag);
                    int32_t d = (int32_t)pcm[i0] - (int32_t)pcm[i1];
                    acc += (uint32_t)(d < 0 ? -d : d);
                }
                {
                    float val = (float)acc;
                    amdf_sum += val;
                    amdf_cnt++;
                    if (val < min_val) {
                        min_val = val;
                        best_lag = lag;
                    }
                }
            }
            /* Prefer first clear sub-harmonic dip for fundamental stability */
            if (amdf_cnt > 0u) {
                float thr = (amdf_sum / (float)amdf_cnt) * 0.42f;
                for (lag = min_lag; lag <= max_lag; lag += 2u) {
                    uint32_t acc = 0u;
                    uint32_t j;
                    for (j = 0u; j < win_n; j += 2u) {
                        uint32_t i0 = mask ? ((offset + j) & mask) : (offset + j);
                        uint32_t i1 = mask ? ((offset + j + lag) & mask) : (offset + j + lag);
                        int32_t d = (int32_t)pcm[i0] - (int32_t)pcm[i1];
                        acc += (uint32_t)(d < 0 ? -d : d);
                    }
                    if ((float)acc <= thr && (float)acc <= min_val * 1.35f) {
                        best_lag = lag;
                        break;
                    }
                }
            }
        }

        {
            float f0_hz = mosaic_clampf((float)FS / (float)best_lag, 65.406f, 2093.0f);
            float f0_norm = mosaic_clampf(fm_log2f(f0_hz * (1.0f / 65.406f)) * 0.2f, 0.0f, 1.0f);
            out->cent = cent;
            out->f0_est = f0_norm;
            out->flatness = rough;
            out->rms = rms;
            out->offset = offset;
            out->len = len;
            out->valid = (rms > 0.002f) ? 1u : 0u;
        }
    }
}

/* Synthesize and pre-analyze the 6 built-in multi-timbral corpus banks (64 atoms each) */
static void mosaic_ensure_corpus(void)
{
    uint32_t b, a, i;
    if (mosaic_corpus_ready)
        return;

    for (b = 0u; b < MOSAIC_BANKS; b++) {
        for (a = 0u; a < MOSAIC_ATOMS; a++) {
            int16_t *dst = &mosaic_bank_pcm[b][a * MOSAIC_ATOM_LEN];
            uint32_t row = a >> 3; /* 0..7 pitch register */
            uint32_t col = a & 7u; /* 0..7 brightness / centroid */
            uint32_t rng = 0x91A30001u ^ (b * 0x9E3779B9u) ^ (a * 0x85EBCA6Bu);
            float f_jit = 1.0f + 0.06f * mosaic_rand_bi(&rng);
            float c_jit = mosaic_clampf((float)col * (1.0f / 7.0f) + 0.07f * mosaic_rand_bi(&rng), 0.0f, 1.0f);
            float p_norm = mosaic_clampf((float)row * (1.0f / 7.0f) + 0.04f * mosaic_rand_bi(&rng), 0.0f, 1.0f);
            float f0_hz = 88.0f * fm_exp2f(p_norm * 3.7f) * f_jit; /* ~88 Hz .. ~1140 Hz */
            float dt = mosaic_clampf(f0_hz / (float)FS, 1e-4f, 0.30f);
            float tmp[MOSAIC_ATOM_LEN];
            float pk = 1e-5f;

            for (i = 0u; i < MOSAIC_ATOM_LEN; i++) {
                float t_norm = (float)i / (float)MOSAIC_ATOM_LEN;
                float ph = (float)i * dt;
                float s = 0.0f;

                switch (b) {
                case MOSAIC_VOCAL: {
                    /* Formant-filtered glottal pulse + consonant breath air */
                    float f1_mul = 2.0f + 2.5f * c_jit;
                    float f2_mul = 4.2f + 6.5f * c_jit;
                    float f3_mul = 8.0f + 5.0f * c_jit;
                    float glot = fm_sin_turns(ph) + 0.55f * fm_sin_turns(ph * 2.0f);
                    float form1 = fm_sin_turns(ph * f1_mul) * fm_expf(-1.2f * t_norm);
                    float form2 = fm_sin_turns(ph * f2_mul) * (0.45f + 0.55f * c_jit);
                    float form3 = fm_sin_turns(ph * f3_mul) * (0.20f + 0.50f * c_jit);
                    float nz = mosaic_rand_bi(&rng) * (0.04f + 0.18f * c_jit) * fm_expf(-3.5f * t_norm);
                    s = 0.42f * glot + 0.36f * form1 + 0.28f * form2 + 0.16f * form3 + nz;
                    break;
                }
                case MOSAIC_GLASS: {
                    /* Inharmonic crystal bell / glass partials */
                    float p1 = fm_sin_turns(ph);
                    float p2 = fm_sin_turns(ph * 1.4142f) * (0.35f + 0.35f * c_jit);
                    float p3 = fm_sin_turns(ph * 2.756f) * (0.18f + 0.55f * c_jit) * fm_expf(-1.8f * t_norm);
                    float p4 = fm_sin_turns(ph * 5.404f) * (0.05f + 0.48f * c_jit) * fm_expf(-3.2f * t_norm);
                    s = (p1 + p2 + p3 + p4) * (0.70f + 0.30f * fm_expf(-1.4f * t_norm));
                    break;
                }
                case MOSAIC_PLUCK: {
                    /* Damped harmonic string + wood body knock */
                    uint32_t h;
                    float acc = 0.0f;
                    float max_h = 3.0f + 9.0f * c_jit;
                    for (h = 1u; h <= 10u; h++) {
                        float hf = (float)h;
                        if (dt * hf > 0.42f) break;
                        float damp = fm_expf(-hf * (1.2f - 0.85f * c_jit) * t_norm * 1.6f);
                        float roll = 1.0f / (1.0f + (hf * hf) / (max_h * max_h));
                        acc += fm_sin_turns(ph * hf) * damp * roll;
                    }
                    s = acc * 0.65f + 0.22f * fm_sin_turns((float)i * (210.0f / (float)FS)) * fm_expf(-8.0f * t_norm);
                    break;
                }
                case MOSAIC_BRASS: {
                    /* Lip-reed brass bite with waveshaped harmonic flare */
                    float flare = 1.1f + 2.8f * c_jit;
                    float saw_h = 0.0f;
                    uint32_t h;
                    for (h = 1u; h <= 8u; h++) {
                        float hf = (float)h;
                        if (dt * hf > 0.42f) break;
                        saw_h += fm_sin_turns(ph * hf) / hf;
                    }
                    s = fm_tanhf(saw_h * flare + 0.22f * c_jit) - fm_tanhf(0.22f * c_jit);
                    s += 0.20f * c_jit * fm_sin_turns(ph * (3.0f + 3.0f * c_jit));
                    break;
                }
                case MOSAIC_METAL: {
                    /* Clangorous industrial metal FM + ring modulation */
                    float fm_idx = 0.4f + 2.4f * c_jit;
                    float mod1 = fm_sin_turns(ph * 1.581f);
                    float mod2 = fm_sin_turns(ph * 2.713f);
                    float car = fm_sin_turns(ph + fm_idx * mod1 * 0.28f);
                    float ring = car * (0.65f + 0.35f * mod2);
                    float grit = fm_fold_f((ring + 0.15f * c_jit * mosaic_rand_bi(&rng)) * (1.0f + 0.8f * c_jit));
                    s = 0.65f * ring + 0.35f * grit;
                    break;
                }
                case MOSAIC_TAPE:
                default: {
                    /* Warm analog tape saturation + harmonic chordal texture + dusty air */
                    float wow = 1.0f + 0.008f * fm_sin_turns(t_norm * 2.0f);
                    float p_w = ph * wow;
                    float warm = fm_sin_turns(p_w) + 0.42f * fm_sin_turns(p_w * 1.498f)
                               + (0.18f + 0.38f * c_jit) * fm_sin_turns(p_w * 2.005f);
                    float hiss = mosaic_rand_bi(&rng) * (0.04f + 0.16f * c_jit);
                    s = fm_tanhf(warm * (0.85f + 0.65f * c_jit)) + hiss;
                    break;
                }
                }

                /* Subtle boundary taper over first/last 12 samples for clean micro-atom edges */
                if (i < 12u)
                    s *= (float)i * (1.0f / 12.0f);
                else if (i > MOSAIC_ATOM_LEN - 12u)
                    s *= (float)(MOSAIC_ATOM_LEN - i) * (1.0f / 12.0f);

                tmp[i] = s;
                if (fm_fabsf(s) > pk)
                    pk = fm_fabsf(s);
            }

            {
                float sc = (pk > 1e-4f) ? (25600.0f / pk) : 0.0f;
                for (i = 0u; i < MOSAIC_ATOM_LEN; i++) {
                    int32_t v = (int32_t)(tmp[i] * sc);
                    if (v > 32767) v = 32767;
                    if (v < -32767) v = -32767;
                    dst[i] = (int16_t)v;
                }
            }

            mosaic_analyze_slice(mosaic_bank_pcm[b], 0u, a * MOSAIC_ATOM_LEN,
                                 (uint16_t)MOSAIC_ATOM_LEN, &mosaic_bank_atoms[b][a]);
        }
    }
    mosaic_corpus_ready = 1u;
}

#ifdef UL_AIN_LEN
static void mosaic_refresh_live_atoms(uint32_t ti)
{
    uint32_t p = ti % UL_VIS_NTRK;
    uint32_t w_base = ul_ain_w;
    uint32_t step = UL_AIN_LEN / MOSAIC_ATOMS; /* 64 samples stride over 4096 ring */
    uint32_t slice_len = 256u;
    uint32_t a;
    if (slice_len > UL_AIN_LEN) slice_len = UL_AIN_LEN;
    for (a = 0u; a < MOSAIC_ATOMS; a++) {
        uint32_t off = (w_base - UL_AIN_LEN + a * step) & (UL_AIN_LEN - 1u);
        mosaic_analyze_slice(ul_ain_ring, UL_AIN_LEN - 1u, off, (uint16_t)slice_len, &mosaic_live_atoms[p][a]);
    }
    mosaic_live_ready[p] = 1u;
}
#endif

#ifdef UL_USR_SMP_SLOTS
static void mosaic_ensure_usr_atoms(uint32_t slot)
{
    uint32_t s = slot % UL_USR_SMP_SLOTS;
    const ul_usr_meta_t *um = &ul_usr_meta[s];
    uint32_t sig;
    uint32_t a;
    if (!um->loaded || um->len < 64u)
        return;
    sig = um->len ^ um->sr_hz ^ (uint32_t)(um->root16 << 8) ^ 0xA55Au;
    if (mosaic_usr_sig[s] == sig)
        return;

    {
        uint32_t slice_len = (um->len >= 512u) ? 512u : um->len;
        uint32_t span = (um->len > slice_len) ? (um->len - slice_len) : 1u;
        for (a = 0u; a < MOSAIC_ATOMS; a++) {
            uint32_t off = (uint32_t)(((uint64_t)a * span) / (MOSAIC_ATOMS - 1u));
            mosaic_analyze_slice(ul_usr_pcm[s], 0u, off, (uint16_t)slice_len, &mosaic_usr_atoms[s][a]);
        }
    }
    mosaic_usr_sig[s] = sig;
}
#endif

/* Resolve active corpus PCM buffer, ring mask, and 64-atom table */
static uint8_t mosaic_resolve_corpus(uint32_t ti, uint32_t src_req,
                                     const int16_t **out_pcm, uint32_t *out_mask,
                                     const mosaic_atom_t **out_atoms, const char **out_label)
{
    uint32_t p = ti % UL_VIS_NTRK;
    mosaic_ensure_corpus();

#ifdef UL_AIN_LEN
    if (src_req == MOSAIC_LIVE_AIN) {
        if (!mosaic_live_ready[p])
            mosaic_refresh_live_atoms(p);
        {
            uint32_t valid_cnt = 0u, a;
            for (a = 0u; a < MOSAIC_ATOMS; a++)
                if (mosaic_live_atoms[p][a].valid) valid_cnt++;
            if (valid_cnt >= 4u) {
                *out_pcm = ul_ain_ring;
                *out_mask = UL_AIN_LEN - 1u;
                *out_atoms = mosaic_live_atoms[p];
                *out_label = N_MOSAIC_SRC[MOSAIC_LIVE_AIN];
                return MOSAIC_LIVE_AIN;
            }
        }
        /* Graceful fallback when LIVE AIN is silent */
        *out_pcm = mosaic_bank_pcm[MOSAIC_TAPE];
        *out_mask = 0u;
        *out_atoms = mosaic_bank_atoms[MOSAIC_TAPE];
        *out_label = N_MOSAIC_SRC[MOSAIC_LIVE_AIN];
        return MOSAIC_TAPE;
    }
#endif

#ifdef UL_USR_SMP_SLOTS
    if (src_req >= MOSAIC_USR1 && src_req < MOSAIC_USR1 + UL_USR_SMP_SLOTS) {
        uint32_t slot = src_req - MOSAIC_USR1;
        if (ul_usr_meta[slot].loaded && ul_usr_meta[slot].len >= 64u) {
            mosaic_ensure_usr_atoms(slot);
            *out_pcm = ul_usr_pcm[slot];
            *out_mask = 0u;
            *out_atoms = mosaic_usr_atoms[slot];
            *out_label = ul_usr_meta[slot].name[0] ? ul_usr_meta[slot].name : N_MOSAIC_SRC[src_req];
            return (uint8_t)src_req;
        }
        /* Graceful fallback to built-in bank if user slot is empty */
        {
            uint32_t fb = slot % MOSAIC_BANKS;
            *out_pcm = mosaic_bank_pcm[fb];
            *out_mask = 0u;
            *out_atoms = mosaic_bank_atoms[fb];
            *out_label = N_MOSAIC_SRC[src_req];
            return (uint8_t)fb;
        }
    }
#endif

    {
        uint32_t b = (src_req < MOSAIC_BANKS) ? src_req : (src_req % MOSAIC_BANKS);
        *out_pcm = mosaic_bank_pcm[b];
        *out_mask = 0u;
        *out_atoms = mosaic_bank_atoms[b];
        *out_label = N_MOSAIC_SRC[b];
        return (uint8_t)b;
    }
}

/* 4-point Catmull-Rom Cubic Hermite read with seamless crossfade loop inside slice */
static inline float mosaic_read_atom(const int16_t *pcm, uint32_t mask, const mosaic_atom_t *atom, float pos)
{
    uint32_t len = atom->len ? (uint32_t)atom->len : 1u;
    uint32_t loop_span = (len >= 96u) ? (len - 48u) : len;
    uint32_t off = atom->offset;
    float p = pos;

    while (p >= (float)len) p -= (float)loop_span;
    if (p < 0.0f) p = 0.0f;

    {
        uint32_t idx = (uint32_t)p;
        float mu = p - (float)idx;
        uint32_t i0 = (idx > 0u) ? (idx - 1u) : 0u;
        uint32_t i1 = idx;
        uint32_t i2 = (idx + 1u < len) ? (idx + 1u) : (len - 1u);
        uint32_t i3 = (idx + 2u < len) ? (idx + 2u) : (len - 1u);
        float y0 = (float)pcm[mask ? ((off + i0) & mask) : (off + i0)] * (1.0f / 32768.0f);
        float y1 = (float)pcm[mask ? ((off + i1) & mask) : (off + i1)] * (1.0f / 32768.0f);
        float y2 = (float)pcm[mask ? ((off + i2) & mask) : (off + i2)] * (1.0f / 32768.0f);
        float y3 = (float)pcm[mask ? ((off + i3) & mask) : (off + i3)] * (1.0f / 32768.0f);
        float s_main = fm_hermite4(mu, y0, y1, y2, y3);

        if (len >= 96u && p >= (float)loop_span) {
            float xf = mosaic_clampf((p - (float)loop_span) * (1.0f / 48.0f), 0.0f, 1.0f);
            float p2 = p - (float)loop_span;
            uint32_t j1 = (uint32_t)p2;
            float mu2 = p2 - (float)j1;
            uint32_t j0 = (j1 > 0u) ? (j1 - 1u) : 0u;
            uint32_t j2 = (j1 + 1u < len) ? (j1 + 1u) : (len - 1u);
            uint32_t j3 = (j1 + 2u < len) ? (j1 + 2u) : (len - 1u);
            float z0 = (float)pcm[mask ? ((off + j0) & mask) : (off + j0)] * (1.0f / 32768.0f);
            float z1 = (float)pcm[mask ? ((off + j1) & mask) : (off + j1)] * (1.0f / 32768.0f);
            float z2 = (float)pcm[mask ? ((off + j2) & mask) : (off + j2)] * (1.0f / 32768.0f);
            float z3 = (float)pcm[mask ? ((off + j3) & mask) : (off + j3)] * (1.0f / 32768.0f);
            float s_wrap = fm_hermite4(mu2, z0, z1, z2, z3);
            return s_main + (s_wrap - s_main) * xf;
        }
        return s_main;
    }
}

/* Nearest-neighbor k-NN corpus lookup (k = 1..6) in 2D (Centroid X x Pitch Y) */
static uint16_t mosaic_knn_pick(const mosaic_atom_t *atoms, float qx, float qy, float rad01,
                                uint32_t *rng, uint32_t *rr_k, uint8_t prev_atom)
{
    uint32_t k_max = 1u + (uint32_t)(rad01 * 5.0f + 0.5f);
    uint16_t best_idx[6] = { 0u, 0u, 0u, 0u, 0u, 0u };
    float    best_d2[6]  = { 1e9f, 1e9f, 1e9f, 1e9f, 1e9f, 1e9f };
    uint32_t a, m;
    uint32_t found = 0u;

    if (k_max > 6u) k_max = 6u;

    for (a = 0u; a < MOSAIC_ATOMS; a++) {
        if (!atoms[a].valid)
            continue;
        {
            float dx = atoms[a].cent - qx;
            float dy = atoms[a].f0_est - qy;
            float df = atoms[a].flatness - 0.35f * rad01;
            float d2 = dx * dx + dy * dy + 0.06f * df * df;
            if (d2 < best_d2[k_max - 1u]) {
                uint32_t ins = k_max - 1u;
                while (ins > 0u && d2 < best_d2[ins - 1u]) {
                    best_d2[ins] = best_d2[ins - 1u];
                    best_idx[ins] = best_idx[ins - 1u];
                    ins--;
                }
                best_d2[ins] = d2;
                best_idx[ins] = (uint16_t)a;
                if (found < k_max) found++;
            }
        }
    }

    if (found == 0u)
        return 0u;
    if (found == 1u)
        return best_idx[0];

    /* Stochastic / round-robin selection within k-NN candidates */
    m = (*rr_k + (mosaic_rng(rng) & 3u)) % found;
    (*rr_k)++;
    if (best_idx[m] == (uint16_t)prev_atom && found > 1u)
        m = (m + 1u) % found;
    return best_idx[m];
}

static void mosaic_spawn_grain(mosaic_vst_t *vs, uint32_t ti, uint32_t vi, uint8_t bank_src,
                               const mosaic_atom_t *atoms, float qx, float qy, float rad01,
                               float atom_len_ms, float ov_est, float f_target,
                               uint32_t lock_mode, float spread01)
{
    uint32_t slot = 0u;
    uint32_t i;
    float max_ph = -1.0f;

    for (i = 0u; i < MOSAIC_VOX_GRAINS; i++) {
        if (!vs->g[i].active) {
            slot = i;
            break;
        }
        if (vs->g[i].env_ph > max_ph) {
            max_ph = vs->g[i].env_ph;
            slot = i;
        }
    }

    {
        uint16_t a_idx = mosaic_knn_pick(atoms, qx, qy, rad01, &vs->rng, &vs->rr_k, vs->last_atom);
        const mosaic_atom_t *at = &atoms[a_idx];
        float grain_s = mosaic_clampf(atom_len_ms * 0.001f * (float)FS, 128.0f, 4096.0f);
        float f_atom = 65.406f * fm_exp2f(at->f0_est * 5.0f);
        float ratio_lock = mosaic_clampf(f_target / (f_atom > 20.0f ? f_atom : 220.0f), 0.25f, 4.0f);
        float inc = 1.0f;
        float pan = spread01 * mosaic_rand_bi(&vs->rng) * 0.85f;
        float ang = (pan + 1.0f) * 0.25f; /* turns: 0.25 = hard R, 0.0 = hard L, 0.125 = center */
        float atom_norm = 0.25f / (at->rms > 0.05f ? at->rms : 0.05f);
        float ov_comp = 1.15f / fm_sqrtf(mosaic_clampf(ov_est * 0.375f, 0.38f, 3.8f));
        float jit_inc = 1.0f + 0.015f * rad01 * mosaic_rand_bi(&vs->rng);

        if (atom_norm > 4.2f) atom_norm = 4.2f;
        if (lock_mode == MOSAIC_LOCK_HARD)
            inc = ratio_lock * jit_inc;
        else if (lock_mode == MOSAIC_LOCK_SOFT)
            inc = fm_exp2f(0.5f * fm_log2f(ratio_lock)) * jit_inc;
        else
            inc = 1.0f + 0.04f * rad01 * mosaic_rand_bi(&vs->rng);

        vs->last_atom = (uint8_t)a_idx;
        vs->g[slot].pos = 0.0f;
        vs->g[slot].inc = mosaic_clampf(inc, 0.20f, 4.20f);
        vs->g[slot].env_ph = 0.0f;
        vs->g[slot].env_inc = 1.0f / grain_s;
        vs->g[slot].gain = atom_norm * ov_comp;
        vs->g[slot].pan_l = fm_cosf(ang * FM_TWO_PI);
        vs->g[slot].pan_r = fm_sin_turns(ang);
        vs->g[slot].atom_idx = a_idx;
        vs->g[slot].bank_src = bank_src;
        vs->g[slot].active = 1u;

        /* Record triggered atom into 16-grain scatter telemetry ring */
        if (vi < 4u) {
            ul_mosaic_vis_t *mv = &ul_mosaic_vis[ti % UL_VIS_NTRK];
            uint32_t wr = mv->ring_wr & (MOSAIC_VIS_GRAINS - 1u);
            mv->grains[wr].x_cent = at->cent;
            mv->grains[wr].y_f0 = at->f0_est;
            mv->grains[wr].env = 1.0f;
            mv->grains[wr].atom_idx = (uint8_t)a_idx;
            mv->grains[wr].active = 1u;
            mv->ring_wr = (uint8_t)((wr + 1u) & (MOSAIC_VIS_GRAINS - 1u));
        }
    }
}

static void mosaic_note_on(track_t *t, voice_t *v)
{
    uint32_t p = (uint32_t)(t - trk) % NPART;
    uint32_t vi = (uint32_t)(v - t->v);
    mosaic_mem_t *mm = (mosaic_mem_t *)ENG_MEM(p);
    mosaic_vst_t *vs;
    const int16_t *pcm = 0;
    const mosaic_atom_t *atoms = 0;
    const char *src_lbl = 0;
    uint32_t mask = 0u;
    uint32_t src_req, lock_m;
    float qx, qy, len_ms, dens01, rad01, spread01, ov_est, f_tgt, vel01;
    uint8_t bank_src;

    if (vi >= MOSAIC_POLY)
        return;

    mosaic_ensure_corpus();
    vs = &mm->v[vi];
    memset(vs, 0, sizeof *vs);

    vs->rng = (v->age * 2654435761u) ^ ((p + 1u) * 0x9E3779B9u) ^ ((vi + 1u) * 0x85EBCA6Bu) ^ 0x4D4F5331u;
#if !defined(__PI32V2__)
    fm_adaa2_init(&vs->adaa_l);
    fm_adaa2_init(&vs->adaa_s);
#endif

    src_req = (uint32_t)clamp(t->p[P_E0], 0, MOSAIC_SRC_N - 1);
    vel01 = (float)clamp(v->vel ? v->vel : 100, 1, 127) * (1.0f / 127.0f);
    qx = mosaic_clampf((float)clamp(t->p[P_E1], 0, 127) * (1.0f / 127.0f) + 0.14f * (vel01 - 0.5f), 0.0f, 1.0f);
    qy = mosaic_clampf((float)clamp(t->p[P_E2], 0, 127) * (1.0f / 127.0f), 0.0f, 1.0f);
    len_ms = 15.0f + 60.0f * ((float)clamp(t->p[P_E3], 0, 127) * (1.0f / 127.0f));
    dens01 = (float)clamp(t->p[P_E4], 0, 127) * (1.0f / 127.0f);
    rad01 = (float)clamp(t->p[P_E5], 0, 127) * (1.0f / 127.0f);
    lock_m = (uint32_t)clamp(t->p[P_E6], 0, MOSAIC_LOCK_N - 1);
    spread01 = (float)clamp(t->p[P_E7], 0, 127) * (1.0f / 127.0f);

    vs->cur_x = qx;
    vs->cur_y = qy;
    vs->spawn_ph = 0.0f;

    bank_src = mosaic_resolve_corpus(p, src_req, &pcm, &mask, &atoms, &src_lbl);
    (void)pcm;
    f_tgt = 440.0f * fm_exp2f(((float)v->note - 69.0f) * (1.0f / 12.0f));
    ov_est = (16.0f + 78.0f * dens01) * (len_ms * 0.001f);

    /* Guarantee immediate attack grain at note-on */
    mosaic_spawn_grain(vs, p, vi, bank_src, atoms, qx, qy, rad01, len_ms, ov_est, f_tgt, lock_m, spread01);
    vs->inited = 1u;

    if (vi == 0u) {
        ul_mosaic_vis_t *mv = &ul_mosaic_vis[p % UL_VIS_NTRK];
        uint32_t a;
        mv->src_id = (uint8_t)src_req;
        mv->lock_mode = (uint8_t)lock_m;
        mv->active = 1u;
        for (a = 0u; a < MOSAIC_ATOMS; a++) {
            mv->atom_x[a] = (uint8_t)(mosaic_clampf(atoms[a].cent, 0.0f, 1.0f) * 255.0f + 0.5f);
            mv->atom_y[a] = (uint8_t)(mosaic_clampf(atoms[a].f0_est, 0.0f, 1.0f) * 255.0f + 0.5f);
        }
        mv->atoms_ready = 1u;
    }
}

static void mosaic_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    uint32_t ti = (uint32_t)(t - trk) % NPART;
    uint32_t vi = (uint32_t)(v - t->v);
    mosaic_mem_t *mm = (mosaic_mem_t *)ENG_MEM(ti);
    mosaic_vst_t *vs;
    const int16_t *p = t->p;
    int32_t *vside = ul_voice_side_ptr();

    if (vi >= MOSAIC_POLY || n == 0u || n > CTL)
        return;
    vs = &mm->v[vi];
    if (!vs->inited)
        mosaic_note_on(t, v);

    uint32_t src_req = (uint32_t)clamp(p[P_E0], 0, MOSAIC_SRC_N - 1);
    float vel01 = (float)clamp(v->vel ? v->vel : 100, 1, 127) * (1.0f / 127.0f);
    float mod_x = m ? (float)(m->cutoff - (64 << 8)) * (0.45f / 16384.0f) : 0.0f;
    float mod_y = m ? (float)(m->shape  - (64 << 8)) * (0.45f / 16384.0f) : 0.0f;
    float tgt_x = mosaic_clampf((float)clamp(p[P_E1], 0, 127) * (1.0f / 127.0f) + mod_x + 0.12f * (vel01 - 0.5f), 0.0f, 1.0f);
    float tgt_y = mosaic_clampf((float)clamp(p[P_E2], 0, 127) * (1.0f / 127.0f) + mod_y, 0.0f, 1.0f);
    float atom_len_ms = 15.0f + 60.0f * ((float)clamp(p[P_E3], 0, 127) * (1.0f / 127.0f));
    float dens01 = (float)clamp(p[P_E4], 0, 127) * (1.0f / 127.0f);
    float rad01  = (float)clamp(p[P_E5], 0, 127) * (1.0f / 127.0f);
    uint32_t lock_m = (uint32_t)clamp(p[P_E6], 0, MOSAIC_LOCK_N - 1);
    float spread01 = (float)clamp(p[P_E7], 0, 127) * (1.0f / 127.0f);

#ifdef UL_AIN_LEN
    if (src_req == MOSAIC_LIVE_AIN && vi == 0u) {
        mm->live_scan_tick++;
        if ((mm->live_scan_tick & 63u) == 1u)
            mosaic_refresh_live_atoms(ti);
    }
#endif

    const int16_t *pcm = 0;
    uint32_t mask = 0u;
    const mosaic_atom_t *atoms = 0;
    const char *src_lbl = 0;
    uint8_t bank_src = mosaic_resolve_corpus(ti, src_req, &pcm, &mask, &atoms, &src_lbl);

    uint32_t base_inc = (m && m->inc) ? m->inc : 1u;
    float fine_mul = m ? (1.0f + (float)m->fine * (1.0f / 4096.0f)) : 1.0f;
    float f_target = mosaic_clampf((float)base_inc * (1.0f / 4294967296.0f) * fine_mul * (float)FS, 27.5f, 8000.0f);

    float spawn_hz = 16.0f + 78.0f * dens01;
    float spawn_dt = spawn_hz / (float)FS;
    float ov_est = spawn_hz * (atom_len_ms * 0.001f);
    float tukey_morph = mosaic_clampf(0.25f + 0.55f * ((atom_len_ms - 15.0f) / 60.0f), 0.0f, 0.85f);
    int has_stereo = (spread01 > 0.01f);

    vs->cur_x += 0.25f * (tgt_x - vs->cur_x);
    vs->cur_y += 0.25f * (tgt_y - vs->cur_y);

    float dc_x = vs->dc_x, dc_y = vs->dc_y;
    float dc_xs = vs->dc_xs, dc_ys = vs->dc_ys;
    uint32_t i, g;

    for (i = 0u; i < n; i++) {
        vs->spawn_ph += spawn_dt;
        if (vs->spawn_ph >= 1.0f) {
            vs->spawn_ph -= fm_floorf(vs->spawn_ph);
            mosaic_spawn_grain(vs, ti, vi, bank_src, atoms, vs->cur_x, vs->cur_y, rad01,
                               atom_len_ms, ov_est, f_target, lock_m, spread01);
        }

        float sum_l = 0.0f;
        float sum_r = 0.0f;

        for (g = 0u; g < MOSAIC_VOX_GRAINS; g++) {
            mosaic_grain_t *gr = &vs->g[g];
            if (!gr->active)
                continue;
            {
                const mosaic_atom_t *at = &atoms[gr->atom_idx % MOSAIC_ATOMS];
                float w = mosaic_window(gr->env_ph, tukey_morph);
                float smp = mosaic_read_atom(pcm, mask, at, gr->pos) * w * gr->gain;
                sum_l += smp * gr->pan_l;
                sum_r += smp * gr->pan_r;

                gr->pos += gr->inc;
                gr->env_ph += gr->env_inc;
                if (gr->env_ph >= 1.0f)
                    gr->active = 0u;
            }
        }

        float mid_in  = mosaic_clampf(has_stereo ? (0.5f * (sum_l + sum_r)) : (0.7071f * (sum_l + sum_r)), -2.0f, 2.0f);
        float side_in = mosaic_clampf(has_stereo ? (0.42f * (sum_r - sum_l)) : 0.0f, -2.0f, 2.0f);

        float mid_dc = mid_in - dc_x + 0.9965f * dc_y;
        dc_x = mid_in; dc_y = mid_dc;
#if !defined(__PI32V2__)
        float y_mid = fm_tanh_adaa2(mid_dc * 1.75f, &vs->adaa_l);
#else
        float y_mid = fm_tanh_adaa1(mid_dc * 1.75f, &vs->adaa_l_x1, &vs->adaa_l_F1);
#endif
        y_mid = mosaic_clampf(y_mid, -0.92f, 0.92f);
        out[i] += voice_amp((int32_t)(y_mid * 35500.0f), m, i);

        if (has_stereo) {
            float side_dc = side_in - dc_xs + 0.9965f * dc_ys;
            dc_xs = side_in; dc_ys = side_dc;
#if !defined(__PI32V2__)
            float y_side = fm_tanh_adaa2(side_dc * 1.60f, &vs->adaa_s);
#else
            float y_side = fm_tanh_adaa1(side_dc * 1.60f, &vs->adaa_s_x1, &vs->adaa_s_F1);
#endif
            y_side = mosaic_clampf(y_side, -0.88f, 0.88f);
            vside[i] = voice_amp((int32_t)(y_side * 33000.0f), m, i);
        }
    }

    if (has_stereo)
        ul_voice_side_commit();

    vs->dc_x  = mosaic_flushf(dc_x);
    vs->dc_y  = mosaic_flushf(dc_y);
    vs->dc_xs = mosaic_flushf(dc_xs);
    vs->dc_ys = mosaic_flushf(dc_ys);

    /* Update live 240x241 scatter map & grain telemetry on primary voice */
    if (vi == 0u) {
        ul_mosaic_vis_t *mv = &ul_mosaic_vis[ti % UL_VIS_NTRK];
        uint32_t act_cnt = 0u;
        uint32_t k, vk;
        for (vk = 0u; vk < MOSAIC_POLY; vk++) {
            if (!t->v[vk].active) continue;
            for (k = 0u; k < MOSAIC_VOX_GRAINS; k++) {
                if (mm->v[vk].g[k].active)
                    act_cnt++;
            }
        }
        /* Decay recent ring envelopes smoothly each block */
        for (k = 0u; k < MOSAIC_VIS_GRAINS; k++) {
            if (mv->grains[k].active) {
                mv->grains[k].env *= 0.88f;
                if (mv->grains[k].env < 0.04f) {
                    mv->grains[k].env = 0.0f;
                    mv->grains[k].active = 0u;
                }
            }
        }
        for (k = 0u; k < MOSAIC_ATOMS; k++) {
            mv->atom_x[k] = (uint8_t)(mosaic_clampf(atoms[k].cent, 0.0f, 1.0f) * 255.0f + 0.5f);
            mv->atom_y[k] = (uint8_t)(mosaic_clampf(atoms[k].f0_est, 0.0f, 1.0f) * 255.0f + 0.5f);
        }
        mv->atoms_ready = 1u;
        mv->active_grains = (uint8_t)(act_cnt > 255u ? 255u : act_cnt);
        mv->src_id = (uint8_t)src_req;
        mv->lock_mode = (uint8_t)lock_m;
        mv->target_x = vs->cur_x;
        mv->target_y = vs->cur_y;
        mv->atom_len_ms = atom_len_ms;
        mv->dens01 = dens01;
        mv->knn_rad01 = rad01;
        mv->knn_k = (uint8_t)(1u + (uint32_t)(rad01 * 5.0f + 0.5f));
        if (src_lbl) {
            uint32_t si = 0u;
            while (src_lbl[si] && si < sizeof(mv->src_label) - 1u) {
                mv->src_label[si] = src_lbl[si];
                si++;
            }
            mv->src_label[si] = 0;
        }
        mv->active = 1u;
    }
}

/* 24 Curated, Level-Matched Factory Presets (ZERO "INIT"):
 * {CORPUS, CENT X, PITCH Y, ATOM LEN, DENSITY, K-NN RAD, P-LOCK, SPREAD}, {A,D,S,R}, fenv, mono, FX, PAT */
static const preset_t MOSAIC_PRESETS[N_MOSAIC_PRESETS] = {
    { "VOCAL SHARDS", { MOSAIC_VOCAL,  72,  64,  42,  76,  38, MOSAIC_LOCK_HARD,  64 }, { 12, 88, 110, 62 }, 16, 0, FX(0, 32, 34, 68), PAT(5)  },
    { "AMBIENT SWELL", { MOSAIC_TAPE,   48,  44, 114,  88,  52, MOSAIC_LOCK_HARD,  96 }, { 44, 96, 120, 88 }, 12, 0, FX(0, 44, 38, 82), PAT(5)  },
    { "GLASS RAIN",   { MOSAIC_GLASS,  92,  82,  28,  84,  86, MOSAIC_LOCK_HARD,  88 }, {  0, 86,  92, 74 }, 18, 0, FX(0, 30, 44, 78), PAT(7)  },
    { "NEURAL PLUCK", { MOSAIC_PLUCK,  78,  54,  24,  72,  26, MOSAIC_LOCK_HARD,  42 }, {  0, 76,  42, 46 }, 24, 0, FX(0, 22, 28, 52), PAT(3)  },
    { "BOWED METAL",  { MOSAIC_METAL,  64,  58,  96,  94,  48, MOSAIC_LOCK_HARD,  76 }, { 30, 94, 116, 76 }, 14, 0, FX(2, 36, 36, 74), PAT(5)  },
    { "BRASS CHOPS",  { MOSAIC_BRASS,  84,  52,  36,  74,  22, MOSAIC_LOCK_HARD,  48 }, {  4, 82, 108, 42 }, 24, 0, FX(4, 20, 22, 48), PAT(4)  },
    { "JAZZ BRUSH",   { MOSAIC_TAPE,   74,  68,  34,  92,  64, MOSAIC_LOCK_SOFT,  72 }, {  4, 82,  96, 54 }, 16, 0, FX(0, 28, 32, 64), PAT(12) },
    { "CONCAT CHOIR", { MOSAIC_VOCAL,  56,  62,  86,  90,  46, MOSAIC_LOCK_HARD,  84 }, { 28, 94, 118, 74 }, 14, 0, FX(0, 40, 32, 74), PAT(5)  },

    { "ICE CHIMES",   { MOSAIC_GLASS, 108,  96,  44,  66,  72, MOSAIC_LOCK_SOFT,  92 }, {  0, 90,  78, 76 }, 16, 0, FX(0, 34, 46, 80), PAT(7)  },
    { "HARP MOSAIC",  { MOSAIC_PLUCK,  68,  72,  54,  80,  42, MOSAIC_LOCK_HARD,  68 }, {  0, 86,  68, 62 }, 20, 0, FX(0, 28, 36, 68), PAT(3)  },
    { "HORN SECTION", { MOSAIC_BRASS,  58,  42,  82,  86,  30, MOSAIC_LOCK_HARD,  62 }, { 18, 90, 116, 60 }, 20, 0, FX(2, 26, 24, 58), PAT(4)  },
    { "IRON DRONE",   { MOSAIC_METAL,  34,  24, 118,  96,  62, MOSAIC_LOCK_SOFT,  82 }, { 42, 98, 122, 86 }, 14, 0, FX(6, 36, 38, 78), PAT(5)  },
    { "TAPE MEMORY",  { MOSAIC_TAPE,   42,  52,  92,  82,  34, MOSAIC_LOCK_HARD,  64 }, { 22, 92, 114, 68 }, 14, 0, FX(2, 34, 30, 66), PAT(5)  },
    { "WHISPER MIST", { MOSAIC_VOCAL, 102,  76,  68,  98,  88, MOSAIC_LOCK_SOFT, 104 }, { 32, 94, 114, 82 }, 12, 0, FX(0, 44, 42, 84), PAT(5)  },
    { "MARIMBA PIXEL", { MOSAIC_PLUCK,  52,  76,  22,  64,  18, MOSAIC_LOCK_HARD,  38 }, {  0, 74,  34, 44 }, 22, 0, FX(0, 20, 28, 50), PAT(12) },
    { "CRYSTAL BELL", { MOSAIC_GLASS,  66,  64,  62,  68,   8, MOSAIC_LOCK_HARD,  54 }, {  0, 92,  66, 72 }, 18, 0, FX(0, 28, 38, 72), PAT(7)  },

    { "SYNTH BRASS",  { MOSAIC_BRASS,  96,  68,  48,  84,  28, MOSAIC_LOCK_HARD,  52 }, {  2, 84, 110, 44 }, 26, 0, FX(6, 24, 24, 46), PAT(6)  },
    { "SCRAPED PIPE", { MOSAIC_METAL,  98,  72,  32,  78,  94, MOSAIC_LOCK_FREE,  86 }, {  0, 78,  84, 52 }, 22, 0, FX(6, 24, 38, 62), PAT(13) },
    { "LO-FI VINYL",   { MOSAIC_TAPE,   62,  38,  76,  74,  56, MOSAIC_LOCK_HARD,  58 }, { 16, 88, 112, 62 }, 16, 0, FX(4, 30, 28, 60), PAT(5)  },
    { "FORMANT LEAD", { MOSAIC_VOCAL,  82,  58,  34,  88,  16, MOSAIC_LOCK_HARD,  28 }, {  0, 80, 110, 34 }, 28, 1, FX(4, 18, 26, 42), PAT(1)  },
    { "PIZZICATO STRINGS", { MOSAIC_PLUCK,  64,  48,  18,  68,  20, MOSAIC_LOCK_HARD,  48 }, {  0, 72,  28, 38 }, 22, 0, FX(0, 24, 26, 54), PAT(3)  },
    { "SHARD BASS",   { MOSAIC_BRASS,  38,  18,  40,  78,  14, MOSAIC_LOCK_HARD,  20 }, {  0, 74, 112, 28 }, 30, 1, FX(8, 10, 12, 22), PAT(2)  },
    { "FLUCOMA DRIP",  { MOSAIC_GLASS,  86,  70,  26,  92,  96, MOSAIC_LOCK_SOFT,  98 }, {  4, 86,  86, 68 }, 18, 0, FX(0, 34, 44, 78), PAT(7)  },
    { "WARP CORPUS",  { MOSAIC_METAL,  76,  62,  64, 108,  72, MOSAIC_LOCK_HARD,  88 }, { 14, 90, 114, 66 }, 20, 0, FX(4, 34, 36, 70), PAT(6)  },
};

static const engine_t ENG_MOSAIC = {
    .name       = "MOSAIC",
    .page_title = { "MOSAIC", "CORPUS" },
    .edit = {
        { "CORPUS",   F_ENUM, 0, MOSAIC_SRC_N - 1,  0, N_MOSAIC_SRC,  0 },
        { "CENT X",   F_PCT,  0, 127,              64, 0,             0 },
        { "PITCH Y",  F_PCT,  0, 127,              64, 0,             0 },
        { "ATOM LEN", F_PCT,  0, 127,              56, 0,             0 },
        { "DENSITY",  F_PCT,  0, 127,              72, 0,             0 },
        { "K-NN RAD", F_PCT,  0, 127,              36, 0,             0 },
        { "P-LOCK",   F_ENUM, 0, MOSAIC_LOCK_N - 1, 2, N_MOSAIC_LOCK, 0 },
        { "SPREAD",   F_PCT,  0, 127,              52, 0,             0 },
    },
    .presets  = MOSAIC_PRESETS,
    .npresets = NELEM(MOSAIC_PRESETS),
    .knob     = { P_E1, P_E2, P_E3, P_E4 },
    .poly     = MOSAIC_POLY,
    .mem      = (uint16_t)sizeof(mosaic_mem_t),
    .keep     = 0u,
    .note_on  = mosaic_note_on,
    .render   = mosaic_render,
};

#endif /* UNLEASHED_ENG_MOSAIC_C */
