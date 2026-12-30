/* SPDX-License-Identifier: MPL-2.0 OR GPL-3.0-only */
/* FL-Provenance: ORIGINAL_SOLO_AUTHORED */
/* Pure C11 multi-instance synthesis kernel: #68 MOSAIC v2
 * Corpus-Based Concatenative Synthesizer with 16-dim cosine embedding lookup,
 * autonomous 2D swarm walk, Reformer-style audio-follow, Hann/Tukey micro-grains,
 * 4-point Catmull-Rom Hermite interpolation, and ADAA2 stereo saturation.
 * Zero dependency on core.h, dsp_float.h, ul_dsp_compat.h, ul_mosaic_vis.h, or any GPL shell;
 * zero mutable static/global variables. */
#ifndef FL_ORIG_MOSAIC_KERNEL_H
#define FL_ORIG_MOSAIC_KERNEL_H

#include "../fl_orig_dsp.h"
#include "../fx/mosaic_embed_kernel.h"

#ifdef __cplusplus
extern "C" {
#endif

#define FL_MOSAIC_POLY        12u
#define FL_MOSAIC_VOX_GRAINS  4u
#define FL_MOSAIC_BANKS       8u
#define FL_MOSAIC_ATOMS       64u
#define FL_MOSAIC_SC_RING_LEN 4096u

#if defined(__PI32V2__)
#define FL_MOSAIC_ATOM_LEN    256u
#else
#define FL_MOSAIC_ATOM_LEN    512u
#endif

enum {
    FL_MOSAIC_BANK_VOCAL  = 0u,
    FL_MOSAIC_BANK_GLASS  = 1u,
    FL_MOSAIC_BANK_PLUCK  = 2u,
    FL_MOSAIC_BANK_BRASS  = 3u,
    FL_MOSAIC_BANK_METAL  = 4u,
    FL_MOSAIC_BANK_TAPE   = 5u,
    FL_MOSAIC_BANK_ABYSS  = 6u,
    FL_MOSAIC_BANK_CHITIN = 7u
};

enum {
    FL_MOSAIC_LOCK_FREE = 0u,
    FL_MOSAIC_LOCK_SOFT = 1u,
    FL_MOSAIC_LOCK_HARD = 2u,
    FL_MOSAIC_LOCK_N    = 3u
};

typedef struct {
    float    cent;
    float    f0_est;
    float    flatness;
    float    rms;
    uint32_t offset;
    uint16_t len;
    uint16_t valid;
} fl_mosaic_atom_t;

typedef struct {
    float    pos;
    float    inc;
    float    env_ph;
    float    env_inc;
    float    gain;
    float    pan_l;
    float    pan_r;
    uint16_t atom_idx;
    uint8_t  bank_src;
    uint8_t  active;
} fl_mosaic_grain_t;

typedef struct {
    fl_mosaic_grain_t g[FL_MOSAIC_VOX_GRAINS];
    float             spawn_ph;
    float             cur_x;
    float             cur_y;
    float             walk_ph1;
    float             walk_ph2;
    float             brown_x;
    float             brown_y;
    float             walk_x;
    float             walk_y;
    float             dc_x, dc_y;
    float             dc_xs, dc_ys;
#if !defined(__PI32V2__)
    flm_adaa2_t       adaa_l;
    flm_adaa2_t       adaa_s;
#else
    float             adaa_l_x1, adaa_l_F1;
    float             adaa_s_x1, adaa_s_F1;
#endif
    uint32_t          rng;
    uint32_t          rr_k;
    uint8_t           inited;
    uint8_t           last_atom;
} fl_mosaic_voice_t;

typedef struct {
    fl_mosaic_voice_t v[FL_MOSAIC_POLY];
    uint32_t          live_scan_tick;
    uint32_t          sc_block_tick;
    uint32_t          sc_samples_seen;
    uint16_t          sc_w;
    uint8_t           sc_atoms_ready;
    uint8_t           sc_active;
    float             sc_rms;
    float             sc_zcr;
    float             sc_env;
    float             sc_zcr_sm;
    float             sc_transient;
    int16_t           sc_ring[FL_MOSAIC_SC_RING_LEN];
    fl_mosaic_atom_t  sc_atoms[FL_MOSAIC_ATOMS];
} fl_mosaic_mem_t;

#define FL_MOSAIC_GLOG_MAX 8u

typedef struct {
    float    x_cent[FL_MOSAIC_GLOG_MAX];
    float    y_f0[FL_MOSAIC_GLOG_MAX];
    uint8_t  atom_idx[FL_MOSAIC_GLOG_MAX];
    uint8_t  count;
} fl_mosaic_grain_log_t;

static inline float fl_mosaic_flushf(float x)
{
    if (!(x >= -16.0f && x <= 16.0f)) {
        return 0.0f;
    }
    return flm_flush(x);
}

static inline uint32_t fl_mosaic_rng(uint32_t *s)
{
    uint32_t x = *s ? *s : 0x4D4F5341u;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *s = x;
    return x;
}

static inline float fl_mosaic_rand01(uint32_t *s)
{
    return (float)(fl_mosaic_rng(s) >> 8) * (1.0f / 16777216.0f);
}

static inline float fl_mosaic_rand_bi(uint32_t *s)
{
    return fl_mosaic_rand01(s) * 2.0f - 1.0f;
}

static inline float fl_mosaic_window(float u, float tukey01)
{
    float uc = flm_clampf(u, 0.0f, 1.0f);
    float hann = 0.5f - 0.5f * flm_cosf(FLM_TAU * uc);
    float tuk = 1.0f;
    if (uc < 0.175f) {
        tuk = 0.5f - 0.5f * flm_cosf(FLM_PI * (uc / 0.175f));
    } else if (uc > 0.825f) {
        tuk = 0.5f - 0.5f * flm_cosf(FLM_PI * ((1.0f - uc) / 0.175f));
    }
    return hann + (tuk - hann) * flm_clampf(tukey01, 0.0f, 1.0f);
}

static inline void fl_mosaic_analyze_slice(const int16_t *pcm, uint32_t mask, uint32_t offset,
                                           uint16_t len, float fs, fl_mosaic_atom_t *out)
{
    uint32_t i;
    float sum_sq = 0.0f;
    float d1_sq = 0.0f;
    float d2_sq = 0.0f;
    float prev = 0.0f, prev_d1 = 0.0f;
    uint32_t zc = 0u;
    int32_t prev_s = 0;

    if (!out) {
        return;
    }
    if (fs < 8000.0f) {
        fs = 44100.0f;
    }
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
        if (i > 0u && ((si >= 0 && prev_s < 0) || (si < 0 && prev_s >= 0))) {
            zc++;
        }
        prev = x;
        prev_d1 = d1;
        prev_s = si;
    }

    {
        float rms = flm_sqrtf(sum_sq / (float)len);
        float e_ratio = (sum_sq > 1e-8f) ? (d1_sq / sum_sq) : 0.0f;
        float cent_hf = 0.5f * flm_sqrtf(flm_clampf(e_ratio, 0.0f, 4.0f));
        float zc_norm = flm_clampf((float)zc / ((float)len * 0.35f), 0.0f, 1.0f);
        float cent = flm_clampf(0.68f * flm_powf(cent_hf + 1e-4f, 0.55f) + 0.32f * zc_norm, 0.0f, 1.0f);
        float rough = (d1_sq > 1e-8f) ? flm_clampf(d2_sq / (3.2f * d1_sq), 0.0f, 1.0f) : 0.0f;

        uint32_t max_lag = (uint32_t)len / 2u;
        uint32_t min_lag = 22u;
        if (max_lag > 250u) {
            max_lag = 250u;
        }
        uint32_t best_lag = 100u;

        if (max_lag > min_lag + 4u && rms > 0.002f) {
            uint32_t win_n = (uint32_t)len - max_lag;
            uint32_t lag;
            float min_val = 1e12f;
            float amdf_sum = 0.0f;
            uint32_t amdf_cnt = 0u;
            if (win_n > 128u) {
                win_n = 128u;
            }
            for (lag = min_lag; lag <= max_lag; lag += 1u) {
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
            if (amdf_cnt > 0u) {
                float thr = (amdf_sum / (float)amdf_cnt) * 0.42f;
                for (lag = min_lag; lag <= max_lag; lag += 1u) {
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
            float f0_hz = flm_clampf(fs / (float)best_lag, 65.406f, 2093.0f);
            float f0_norm = flm_clampf(flm_log2f(f0_hz * (1.0f / 65.406f)) * 0.2f, 0.0f, 1.0f);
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

static inline void fl_mosaic_synth_bank(uint32_t b, int16_t *pcm_out, fl_mosaic_atom_t *atoms_out, float fs)
{
    uint32_t a, i;
    if (!pcm_out || !atoms_out) {
        return;
    }
    if (fs < 8000.0f) {
        fs = 44100.0f;
    }
    for (a = 0u; a < FL_MOSAIC_ATOMS; a++) {
        int16_t *dst = &pcm_out[a * FL_MOSAIC_ATOM_LEN];
        uint32_t row = a >> 3;
        uint32_t col = a & 7u;
        uint32_t rng = 0x91A30001u ^ (b * 0x9E3779B9u) ^ (a * 0x85EBCA6Bu);
        float f_jit = 1.0f + 0.06f * fl_mosaic_rand_bi(&rng);
        float c_jit = flm_clampf((float)col * (1.0f / 7.0f) + 0.07f * fl_mosaic_rand_bi(&rng), 0.0f, 1.0f);
        float p_norm = flm_clampf((float)row * (1.0f / 7.0f) + 0.04f * fl_mosaic_rand_bi(&rng), 0.0f, 1.0f);
        float f0_hz = 88.0f * flm_exp2f(p_norm * 3.7f) * f_jit;
        float dt = flm_clampf(f0_hz / fs, 1e-4f, 0.30f);
        float tmp[FL_MOSAIC_ATOM_LEN];
        float pk = 1e-5f;

        for (i = 0u; i < FL_MOSAIC_ATOM_LEN; i++) {
            float t_norm = (float)i / (float)FL_MOSAIC_ATOM_LEN;
            float ph = (float)i * dt;
            float s = 0.0f;

            switch (b) {
            case FL_MOSAIC_BANK_VOCAL: {
                float f1_mul = 2.0f + 2.5f * c_jit;
                float f2_mul = 4.2f + 6.5f * c_jit;
                float f3_mul = 8.0f + 5.0f * c_jit;
                float glot = flm_sin_turns(ph) + 0.55f * flm_sin_turns(ph * 2.0f);
                float form1 = flm_sin_turns(ph * f1_mul) * flm_expf(-1.2f * t_norm);
                float form2 = flm_sin_turns(ph * f2_mul) * (0.45f + 0.55f * c_jit);
                float form3 = flm_sin_turns(ph * f3_mul) * (0.20f + 0.50f * c_jit);
                float nz = fl_mosaic_rand_bi(&rng) * (0.04f + 0.18f * c_jit) * flm_expf(-3.5f * t_norm);
                s = 0.42f * glot + 0.36f * form1 + 0.28f * form2 + 0.16f * form3 + nz;
                break;
            }
            case FL_MOSAIC_BANK_GLASS: {
                float p1 = flm_sin_turns(ph);
                float p2 = flm_sin_turns(ph * 1.4142f) * (0.35f + 0.35f * c_jit);
                float p3 = flm_sin_turns(ph * 2.756f) * (0.18f + 0.55f * c_jit) * flm_expf(-1.8f * t_norm);
                float p4 = flm_sin_turns(ph * 5.404f) * (0.05f + 0.48f * c_jit) * flm_expf(-3.2f * t_norm);
                s = (p1 + p2 + p3 + p4) * (0.70f + 0.30f * flm_expf(-1.4f * t_norm));
                break;
            }
            case FL_MOSAIC_BANK_PLUCK: {
                uint32_t h;
                float acc = 0.0f;
                float max_h = 3.0f + 9.0f * c_jit;
                for (h = 1u; h <= 10u; h++) {
                    float hf = (float)h;
                    if (dt * hf > 0.42f) {
                        break;
                    }
                    float damp = flm_expf(-hf * (1.2f - 0.85f * c_jit) * t_norm * 1.6f);
                    float roll = 1.0f / (1.0f + (hf * hf) / (max_h * max_h));
                    acc += flm_sin_turns(ph * hf) * damp * roll;
                }
                s = acc * 0.65f + 0.22f * flm_sin_turns((float)i * (210.0f / fs)) * flm_expf(-8.0f * t_norm);
                break;
            }
            case FL_MOSAIC_BANK_BRASS: {
                float flare = 1.1f + 2.8f * c_jit;
                float saw_h = 0.0f;
                uint32_t h;
                for (h = 1u; h <= 8u; h++) {
                    float hf = (float)h;
                    if (dt * hf > 0.42f) {
                        break;
                    }
                    saw_h += flm_sin_turns(ph * hf) / hf;
                }
                s = flm_tanhf(saw_h * flare + 0.22f * c_jit) - flm_tanhf(0.22f * c_jit);
                s += 0.20f * c_jit * flm_sin_turns(ph * (3.0f + 3.0f * c_jit));
                break;
            }
            case FL_MOSAIC_BANK_METAL: {
                float fm_idx = 0.4f + 2.4f * c_jit;
                float mod1 = flm_sin_turns(ph * 1.581f);
                float mod2 = flm_sin_turns(ph * 2.713f);
                float car = flm_sin_turns(ph + fm_idx * mod1 * 0.28f);
                float ring = car * (0.65f + 0.35f * mod2);
                float grit = flm_fold_f((ring + 0.15f * c_jit * fl_mosaic_rand_bi(&rng)) * (1.0f + 0.8f * c_jit));
                s = 0.65f * ring + 0.35f * grit;
                break;
            }
            case FL_MOSAIC_BANK_TAPE: {
                float wow = 1.0f + 0.008f * flm_sin_turns(t_norm * 2.0f);
                float p_w = ph * wow;
                float warm = flm_sin_turns(p_w) + 0.42f * flm_sin_turns(p_w * 1.498f)
                           + (0.18f + 0.38f * c_jit) * flm_sin_turns(p_w * 2.005f);
                float hiss = fl_mosaic_rand_bi(&rng) * (0.04f + 0.16f * c_jit);
                s = flm_tanhf(warm * (0.85f + 0.65f * c_jit)) + hiss;
                break;
            }
            case FL_MOSAIC_BANK_ABYSS: {
                float thud_f = ph * (1.0f + 1.65f * flm_expf(-9.5f * t_norm));
                float sub_thud = flm_sin_turns(thud_f) * flm_expf(-1.45f * t_norm)
                               + 0.35f * flm_sin_turns(ph * 0.50f) * flm_expf(-0.9f * t_norm);
                float bub_chirp = ph * (0.85f + 0.45f * c_jit) * (1.0f + 1.35f * t_norm * t_norm);
                float bubble = flm_sin_turns(bub_chirp) * flm_sin_turns(0.5f * t_norm)
                             * (0.65f + 0.35f * flm_sin_turns(t_norm * 5.0f));
                float ice_p = flm_sin_turns(ph)
                            + (0.45f + 0.55f * c_jit) * flm_sin_turns(ph * 2.414f)
                            + (0.28f + 0.65f * c_jit) * flm_sin_turns(ph * 4.371f);
                float crack_trig = ((i % 47u) < 4u) ? (1.0f - (float)(i % 47u) * 0.25f) : 0.0f;
                float ice_crack = ice_p * (0.55f + 0.45f * flm_expf(-2.6f * t_norm))
                                + fl_mosaic_rand_bi(&rng) * (0.16f + 0.42f * c_jit) * (0.25f + 0.75f * crack_trig);
                float cold_swp = 0.62f * flm_sin_turns(ph * (1.0f - 0.18f * t_norm))
                               + 0.42f * flm_sin_turns(ph * 1.498f + 0.12f * flm_sin_turns(t_norm * 3.0f));
                if (col < 2u) {
                    s = 0.68f * sub_thud + 0.32f * cold_swp;
                } else if (col < 5u) {
                    float w_b = (col == 2u) ? 0.55f : 0.80f;
                    s = w_b * bubble + (1.0f - w_b) * cold_swp + 0.18f * sub_thud;
                } else {
                    float w_i = (col == 5u) ? 0.65f : 0.90f;
                    s = w_i * ice_crack + (1.0f - w_i) * bubble;
                }
                s = flm_tanhf(s * 1.15f);
                break;
            }
            case FL_MOSAIC_BANK_CHITIN:
            default: {
                float creak_ph = (float)((i * (18u + (row * 5u))) % FL_MOSAIC_ATOM_LEN) / (float)FL_MOSAIC_ATOM_LEN;
                float creak_imp = flm_expf(-14.0f * creak_ph);
                float creak_body = flm_sin_turns(ph) + 0.55f * flm_sin_turns(ph * 1.63f) + 0.35f * flm_sin_turns(ph * 2.38f);
                float creak = creak_body * (0.35f + 0.65f * creak_imp);
                float bow_am = 0.68f + 0.32f * flm_sin_turns(t_norm * (2.5f + 3.5f * c_jit));
                float bowed = (flm_sin_turns(ph) + (0.45f + 0.45f * c_jit) * flm_sin_turns(ph * 2.756f)
                            + (0.20f + 0.45f * c_jit) * flm_sin_turns(ph * 5.404f)) * bow_am;
                float scrape_mod = flm_sin_turns(ph * 2.631f);
                float scrape = flm_sin_turns(ph * 1.19f + (0.45f + 1.35f * c_jit) * scrape_mod)
                             * (0.72f + 0.28f * flm_sin_turns(ph * 3.17f));
                uint32_t clk_period = 24u + ((7u - col) * 9u);
                float clk_env = flm_expf(-18.0f * ((float)(i % clk_period) / (float)clk_period));
                float chitin_clk = (flm_sin_turns(ph * 1.92f) + 0.7f * flm_sin_turns(ph * 3.31f)
                                  + 0.45f * fl_mosaic_rand_bi(&rng)) * clk_env;
                if (col < 2u) {
                    s = 0.65f * creak + 0.35f * bowed;
                } else if (col < 5u) {
                    s = 0.72f * bowed + 0.28f * scrape;
                } else if (col < 7u) {
                    s = 0.74f * scrape + 0.26f * chitin_clk;
                } else {
                    s = 0.80f * chitin_clk + 0.20f * scrape;
                }
                s = flm_tanhf(s * (1.05f + 0.35f * c_jit));
                break;
            }
            }

            if (i < 12u) {
                s *= (float)i * (1.0f / 12.0f);
            } else if (i > FL_MOSAIC_ATOM_LEN - 12u) {
                s *= (float)(FL_MOSAIC_ATOM_LEN - i) * (1.0f / 12.0f);
            }

            tmp[i] = s;
            if (flm_fabsf(s) > pk) {
                pk = flm_fabsf(s);
            }
        }

        {
            float sc = (pk > 1e-4f) ? (25600.0f / pk) : 0.0f;
            for (i = 0u; i < FL_MOSAIC_ATOM_LEN; i++) {
                int32_t v = (int32_t)(tmp[i] * sc);
                if (v > 32767) {
                    v = 32767;
                }
                if (v < -32767) {
                    v = -32767;
                }
                dst[i] = (int16_t)v;
            }
        }

        fl_mosaic_analyze_slice(pcm_out, 0u, a * FL_MOSAIC_ATOM_LEN,
                                (uint16_t)FL_MOSAIC_ATOM_LEN, fs, &atoms_out[a]);
    }
}

static inline float fl_mosaic_read_atom(const int16_t *pcm, uint32_t mask,
                                        const fl_mosaic_atom_t *atom, float pos)
{
    uint32_t len = atom->len ? (uint32_t)atom->len : 1u;
    uint32_t loop_span = (len >= 96u) ? (len - 48u) : len;
    uint32_t off = atom->offset;
    float p = pos;

    while (p >= (float)len) {
        p -= (float)loop_span;
    }
    if (p < 0.0f) {
        p = 0.0f;
    }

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
        float s_main = flm_hermite4(mu, y0, y1, y2, y3);

        if (len >= 96u && p >= (float)loop_span) {
            float xf = flm_clampf((p - (float)loop_span) * (1.0f / 48.0f), 0.0f, 1.0f);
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
            float s_wrap = flm_hermite4(mu2, z0, z1, z2, z3);
            return s_main + (s_wrap - s_main) * xf;
        }
        return s_main;
    }
}

static inline uint16_t fl_mosaic_knn_pick(const fl_mosaic_atom_t *atoms,
                                          const fl_mosaic_embed_index_t *embed,
                                          float qx, float qy, float rad01,
                                          uint32_t *rng, uint32_t *rr_k, uint8_t prev_atom)
{
    uint32_t k_max = 1u + (uint32_t)(rad01 * 5.0f + 0.5f);
    uint16_t best_idx[6] = { 0u, 0u, 0u, 0u, 0u, 0u };
    float    best_d2[6]  = { 1e9f, 1e9f, 1e9f, 1e9f, 1e9f, 1e9f };
    uint32_t a, m;
    uint32_t found = 0u;

    if (k_max > 6u) {
        k_max = 6u;
    }

    if (embed && embed->npu_ready && embed->count > 0u) {
        float q16[FL_MOSAIC_EMBED_DIM];
        float tilt = (qx - 0.5f) * 1.8f;
        float pitch_rad = qy * 6.2831853f;
        int top_idx[6];
        for (uint32_t d = 0u; d < 8u; d++) {
            float b = ((float)d / 7.0f) - 0.5f;
            q16[d] = (d == 0u) ? 0.55f : (tilt * b * 1.6f + (qy - 0.5f) * flm_cosf((float)d * 0.9f) * 0.35f);
        }
        q16[8]  = flm_cosf(pitch_rad);
        q16[9]  = flm_sinf(pitch_rad);
        q16[10] = flm_cosf(pitch_rad * 2.0f);
        q16[11] = flm_sinf(pitch_rad * 2.0f);
        q16[12] = qx * 2.0f - 1.0f;
        q16[13] = rad01 * 2.0f - 1.0f;
        q16[14] = (qx - 0.5f) * (rad01 + 0.25f);
        q16[15] = 0.5f;
        int nf = fl_mosaic_embed_topk(embed, q16, k_max, top_idx);
        if (nf > 0) {
            uint16_t valid_cands[6];
            uint32_t nv = 0u;
            for (int j = 0; j < nf; j++) {
                uint32_t cand = (uint32_t)top_idx[j] % FL_MOSAIC_ATOMS;
                if (atoms[cand].valid) {
                    valid_cands[nv++] = (uint16_t)cand;
                }
            }
            if (nv > 0u) {
                uint32_t pick = (nv == 1u) ? 0u : ((*rr_k + (fl_mosaic_rng(rng) & 3u)) % nv);
                (*rr_k)++;
                if (valid_cands[pick] == (uint16_t)prev_atom && nv > 1u) {
                    pick = (pick + 1u) % nv;
                }
                return valid_cands[pick];
            }
        }
    }

    for (a = 0u; a < FL_MOSAIC_ATOMS; a++) {
        if (!atoms[a].valid) {
            continue;
        }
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
                if (found < k_max) {
                    found++;
                }
            }
        }
    }

    if (found == 0u) {
        return 0u;
    }
    if (found == 1u) {
        return best_idx[0];
    }

    m = (*rr_k + (fl_mosaic_rng(rng) & 3u)) % found;
    (*rr_k)++;
    if (best_idx[m] == (uint16_t)prev_atom && found > 1u) {
        m = (m + 1u) % found;
    }
    return best_idx[m];
}

static inline void fl_mosaic_spawn_grain(fl_mosaic_voice_t *vs, uint8_t bank_src,
                                         const fl_mosaic_atom_t *atoms,
                                         const fl_mosaic_embed_index_t *embed,
                                         float fs, float qx, float qy, float rad01,
                                         float atom_len_ms, float ov_est, float f_target,
                                         uint32_t lock_mode, float spread01,
                                         fl_mosaic_grain_log_t *glog)
{
    uint32_t slot = 0u;
    uint32_t i;
    float max_ph = -1.0f;

    for (i = 0u; i < FL_MOSAIC_VOX_GRAINS; i++) {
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
        uint16_t a_idx = fl_mosaic_knn_pick(atoms, embed, qx, qy, rad01, &vs->rng, &vs->rr_k, vs->last_atom);
        const fl_mosaic_atom_t *at = &atoms[a_idx];
        float grain_s = flm_clampf(atom_len_ms * 0.001f * fs, 128.0f, 4096.0f);
        float f_atom = 65.406f * flm_exp2f(at->f0_est * 5.0f);
        float ratio_lock = flm_clampf(f_target / (f_atom > 20.0f ? f_atom : 220.0f), 0.25f, 4.0f);
        float inc = 1.0f;
        float pan = spread01 * fl_mosaic_rand_bi(&vs->rng) * 0.85f;
        float ang = (pan + 1.0f) * 0.25f;
        float atom_norm = 0.25f / (at->rms > 0.05f ? at->rms : 0.05f);
        float ov_comp = 1.15f / flm_sqrtf(flm_clampf(ov_est * 0.375f, 0.38f, 3.8f));
        float jit_inc = 1.0f + 0.015f * rad01 * fl_mosaic_rand_bi(&vs->rng);

        if (atom_norm > 4.2f) {
            atom_norm = 4.2f;
        }
        if (lock_mode == FL_MOSAIC_LOCK_HARD) {
            inc = ratio_lock * jit_inc;
        } else if (lock_mode == FL_MOSAIC_LOCK_SOFT) {
            inc = flm_exp2f(0.5f * flm_log2f(ratio_lock)) * jit_inc;
        } else {
            inc = 1.0f + 0.04f * rad01 * fl_mosaic_rand_bi(&vs->rng);
        }

        vs->last_atom = (uint8_t)a_idx;
        vs->g[slot].pos = 0.0f;
        vs->g[slot].inc = flm_clampf(inc, 0.20f, 4.20f);
        vs->g[slot].env_ph = 0.0f;
        vs->g[slot].env_inc = 1.0f / grain_s;
        vs->g[slot].gain = atom_norm * ov_comp;
        vs->g[slot].pan_l = flm_cosf(ang * FLM_TAU);
        vs->g[slot].pan_r = flm_sin_turns(ang);
        vs->g[slot].atom_idx = a_idx;
        vs->g[slot].bank_src = bank_src;
        vs->g[slot].active = 1u;

        if (glog && glog->count < FL_MOSAIC_GLOG_MAX) {
            uint8_t gi = glog->count++;
            glog->x_cent[gi] = at->cent;
            glog->y_f0[gi] = at->f0_est;
            glog->atom_idx[gi] = (uint8_t)a_idx;
        }
    }
}

static inline void fl_mosaic_note_on(fl_mosaic_voice_t *vs, const fl_mosaic_atom_t *atoms,
                                     const fl_mosaic_embed_index_t *embed,
                                     const fl_orig_voice_in_t *in, uint32_t age,
                                     uint32_t part_idx, uint32_t vi, uint8_t bank_src,
                                     fl_mosaic_grain_log_t *glog)
{
    if (!vs || !atoms || !in) {
        return;
    }
    float fs = (in->sample_rate >= 8000.0f) ? in->sample_rate : 44100.0f;
    float vel_raw = (in->vel_raw > 0.0f) ? in->vel_raw : (in->vel > 0.0f ? (in->vel * 127.0f) : 100.0f);
    float vel01 = flm_clampf(vel_raw, 1.0f, 127.0f) * (1.0f / 127.0f);
    float qx = flm_clampf((float)flm_clampi((int32_t)in->p[1], 0, 127) * (1.0f / 127.0f) + 0.14f * (vel01 - 0.5f), 0.0f, 1.0f);
    float qy = flm_clampf((float)flm_clampi((int32_t)in->p[2], 0, 127) * (1.0f / 127.0f), 0.0f, 1.0f);
    float len_ms = 15.0f + 60.0f * ((float)flm_clampi((int32_t)in->p[3], 0, 127) * (1.0f / 127.0f));
    float dens01 = (float)flm_clampi((int32_t)in->p[4], 0, 127) * (1.0f / 127.0f);
    float rad01 = (float)flm_clampi((int32_t)in->p[5], 0, 127) * (1.0f / 127.0f);
    uint32_t lock_m = (uint32_t)flm_clampi((int32_t)in->p[6], 0, (int32_t)FL_MOSAIC_LOCK_N - 1);
    float spread01 = (float)flm_clampi((int32_t)in->p[7], 0, 127) * (1.0f / 127.0f);
    float f_tgt = 440.0f * flm_exp2f(((float)in->note - 69.0f) * (1.0f / 12.0f));
    float ov_est = (16.0f + 78.0f * dens01) * (len_ms * 0.001f);

    memset(vs, 0, sizeof(*vs));
    vs->rng = (age * 2654435761u) ^ ((part_idx + 1u) * 0x9E3779B9u) ^ ((vi + 1u) * 0x85EBCA6Bu) ^ 0x4D4F5331u;
#if !defined(__PI32V2__)
    flm_adaa2_init(&vs->adaa_l);
    flm_adaa2_init(&vs->adaa_s);
#endif
    vs->cur_x = qx;
    vs->cur_y = qy;
    vs->walk_x = qx;
    vs->walk_y = qy;
    vs->walk_ph1 = fl_mosaic_rand01(&vs->rng);
    vs->walk_ph2 = fl_mosaic_rand01(&vs->rng);
    vs->brown_x = 0.0f;
    vs->brown_y = 0.0f;
    vs->spawn_ph = 0.0f;

    fl_mosaic_spawn_grain(vs, bank_src, atoms, embed, fs, qx, qy, rad01,
                          len_ms, ov_est, f_tgt, lock_m, spread01, glog);
    vs->inited = 1u;
}

static inline void fl_mosaic_render_core(fl_mosaic_voice_t *vs,
                                         const int16_t *pcm, uint32_t mask,
                                         const fl_mosaic_atom_t *atoms,
                                         const fl_mosaic_embed_index_t *embed,
                                         uint8_t bank_src,
                                         const fl_orig_voice_in_t *in,
                                         float f_target, float mod_x, float mod_y,
                                         float amp0, float amp1,
                                         float sc_env, float sc_zcr_sm, float sc_transient,
                                         int sc_force_follow, uint32_t vi,
                                         float *out_l, float *out_r, uint32_t n,
                                         fl_mosaic_grain_log_t *glog)
{
    if (!vs || !pcm || !atoms || !in || !out_l || !out_r || n == 0u) {
        return;
    }
    if (!vs->inited) {
        fl_mosaic_note_on(vs, atoms, embed, in, 1u, 0u, vi, bank_src, glog);
    }

    float fs = (in->sample_rate >= 8000.0f) ? in->sample_rate : 44100.0f;
    float vel_raw = (in->vel_raw > 0.0f) ? in->vel_raw : (in->vel > 0.0f ? (in->vel * 127.0f) : 100.0f);
    float vel01 = flm_clampf(vel_raw, 1.0f, 127.0f) * (1.0f / 127.0f);
    float tgt_x = flm_clampf((float)flm_clampi((int32_t)in->p[1], 0, 127) * (1.0f / 127.0f) + mod_x + 0.12f * (vel01 - 0.5f), 0.0f, 1.0f);
    float tgt_y = flm_clampf((float)flm_clampi((int32_t)in->p[2], 0, 127) * (1.0f / 127.0f) + mod_y, 0.0f, 1.0f);
    float atom_len_ms = 15.0f + 60.0f * ((float)flm_clampi((int32_t)in->p[3], 0, 127) * (1.0f / 127.0f));
    float dens01 = (float)flm_clampi((int32_t)in->p[4], 0, 127) * (1.0f / 127.0f);
    float rad01  = (float)flm_clampi((int32_t)in->p[5], 0, 127) * (1.0f / 127.0f);
    uint32_t lock_m = (uint32_t)flm_clampi((int32_t)in->p[6], 0, (int32_t)FL_MOSAIC_LOCK_N - 1);
    float spread01 = (float)flm_clampi((int32_t)in->p[7], 0, 127) * (1.0f / 127.0f);

    float spawn_hz = 16.0f + 78.0f * dens01;
    float spawn_dt = spawn_hz / fs;
    float ov_est = spawn_hz * (atom_len_ms * 0.001f);
    float tukey_morph = flm_clampf(0.25f + 0.55f * ((atom_len_ms - 15.0f) / 60.0f), 0.0f, 0.85f);
    int has_stereo = (spread01 > 0.01f);

    float eff_x = tgt_x;
    float eff_y = tgt_y;
    int sc_trig_swap = 0;
    {
        int follow_eligible = (sc_force_follow || rad01 >= 0.45f);
        if (follow_eligible && sc_env > 0.010f) {
            float follow_x = flm_clampf(0.08f + 0.88f * flm_powf(sc_zcr_sm + 1e-4f, 0.70f), 0.0f, 1.0f);
            float follow_y = flm_clampf(flm_sqrtf(flm_clampf(sc_env * 2.5f, 0.0f, 1.0f)), 0.0f, 1.0f);
            float env_drive = flm_clampf((sc_env - 0.010f) * 8.0f, 0.0f, 1.0f);
            float mode_w = sc_force_follow ? 1.0f : flm_clampf((rad01 - 0.42f) * 1.75f, 0.0f, 1.0f);
            float follow_w = env_drive * mode_w;
            eff_x = tgt_x + follow_w * (follow_x - tgt_x);
            eff_y = tgt_y + follow_w * (follow_y - tgt_y);
            if (sc_transient >= 0.90f && follow_w > 0.35f) {
                sc_trig_swap = 1;
            }
        }
    }

    {
        float lock_mul = (lock_m == FL_MOSAIC_LOCK_FREE) ? 1.35f : (lock_m == FL_MOSAIC_LOCK_SOFT ? 1.15f : 0.65f);
        float swarm_drive = rad01 * (0.35f + 0.65f * spread01) * lock_mul;
        float orbit_amp = flm_clampf(swarm_drive * 0.34f, 0.0f, 0.42f);
        float dt_blk = (float)n / fs;
        float w_r1 = (0.37f + 0.07f * (float)(vi % 5u)) * (0.65f + 0.90f * dens01);
        float w_r2 = (0.6180339887f * (0.85f + 0.11f * (float)(vi % 3u))) * (0.65f + 0.90f * dens01);
        vs->walk_ph1 += w_r1 * dt_blk;
        if (vs->walk_ph1 >= 1.0f) {
            vs->walk_ph1 -= flm_floorf(vs->walk_ph1);
        }
        vs->walk_ph2 += w_r2 * dt_blk;
        if (vs->walk_ph2 >= 1.0f) {
            vs->walk_ph2 -= flm_floorf(vs->walk_ph2);
        }
        vs->brown_x = flm_clampf(vs->brown_x * 0.96f + 0.08f * fl_mosaic_rand_bi(&vs->rng), -1.0f, 1.0f);
        vs->brown_y = flm_clampf(vs->brown_y * 0.96f + 0.08f * fl_mosaic_rand_bi(&vs->rng), -1.0f, 1.0f);
        {
            float ox = orbit_amp * (0.72f * flm_cosf(FLM_TAU * vs->walk_ph1) + 0.28f * vs->brown_x);
            float oy = orbit_amp * (0.72f * flm_sin_turns(vs->walk_ph2) + 0.28f * vs->brown_y);
            float wx = flm_clampf(eff_x + ox, 0.0f, 1.0f);
            float wy = flm_clampf(eff_y + oy, 0.0f, 1.0f);
            vs->walk_x += 0.22f * (wx - vs->walk_x);
            vs->walk_y += 0.22f * (wy - vs->walk_y);
        }
    }
    vs->cur_x = vs->walk_x;
    vs->cur_y = vs->walk_y;

    if (sc_trig_swap) {
        fl_mosaic_spawn_grain(vs, bank_src, atoms, embed, fs, vs->cur_x, vs->cur_y, rad01,
                              atom_len_ms, ov_est, f_target, lock_m, spread01, glog);
        vs->spawn_ph = 0.0f;
    }

    float d_amp = (amp1 - amp0) / (float)n;
    float g_vfs = (24000.0f / 32768.0f);

    float dc_x = vs->dc_x, dc_y = vs->dc_y;
    float dc_xs = vs->dc_xs, dc_ys = vs->dc_ys;
    uint32_t i, g;

    for (i = 0u; i < n; i++) {
        vs->spawn_ph += spawn_dt;
        if (vs->spawn_ph >= 1.0f) {
            vs->spawn_ph -= flm_floorf(vs->spawn_ph);
            fl_mosaic_spawn_grain(vs, bank_src, atoms, embed, fs, vs->cur_x, vs->cur_y, rad01,
                                  atom_len_ms, ov_est, f_target, lock_m, spread01, glog);
        }

        float sum_l = 0.0f;
        float sum_r = 0.0f;

        for (g = 0u; g < FL_MOSAIC_VOX_GRAINS; g++) {
            fl_mosaic_grain_t *gr = &vs->g[g];
            if (!gr->active) {
                continue;
            }
            {
                const fl_mosaic_atom_t *at = &atoms[gr->atom_idx % FL_MOSAIC_ATOMS];
                float w = fl_mosaic_window(gr->env_ph, tukey_morph);
                float smp = fl_mosaic_read_atom(pcm, mask, at, gr->pos) * w * gr->gain;
                sum_l += smp * gr->pan_l;
                sum_r += smp * gr->pan_r;

                gr->pos += gr->inc;
                gr->env_ph += gr->env_inc;
                if (gr->env_ph >= 1.0f) {
                    gr->active = 0u;
                }
            }
        }

        float mid_in  = flm_clampf(has_stereo ? (0.5f * (sum_l + sum_r)) : (0.7071f * (sum_l + sum_r)), -2.0f, 2.0f);
        float side_in = flm_clampf(has_stereo ? (0.36f * (sum_r - sum_l)) : 0.0f, -2.0f, 2.0f);

        float mid_dc = mid_in - dc_x + 0.9965f * dc_y;
        dc_x = mid_in;
        dc_y = mid_dc;
#if !defined(__PI32V2__)
        float y_mid = flm_tanh_adaa2(mid_dc * 1.55f, &vs->adaa_l);
#else
        float y_mid = flm_tanh_adaa1(mid_dc * 1.55f, &vs->adaa_l_x1, &vs->adaa_l_F1);
#endif
        y_mid = flm_clampf(y_mid, -0.90f, 0.90f);

        float g_cur = (amp0 + d_amp * (float)i) * g_vfs;
        float m_out = y_mid * (26000.0f / 32768.0f) * g_cur;
        float s_out = 0.0f;

        if (has_stereo) {
            float side_dc = side_in - dc_xs + 0.9965f * dc_ys;
            dc_xs = side_in;
            dc_ys = side_dc;
#if !defined(__PI32V2__)
            float y_side = flm_tanh_adaa2(side_dc * 1.45f, &vs->adaa_s);
#else
            float y_side = flm_tanh_adaa1(side_dc * 1.45f, &vs->adaa_s_x1, &vs->adaa_s_F1);
#endif
            y_side = flm_clampf(y_side, -0.86f, 0.86f);
            s_out = y_side * (18500.0f / 32768.0f) * g_cur;
        }

        out_l[i] += m_out - s_out;
        out_r[i] += m_out + s_out;
    }

    vs->dc_x  = fl_mosaic_flushf(dc_x);
    vs->dc_y  = fl_mosaic_flushf(dc_y);
    vs->dc_xs = fl_mosaic_flushf(dc_xs);
    vs->dc_ys = fl_mosaic_flushf(dc_ys);
}

/* Standalone convenience wrapper for pure zero-GPL callers. */
static inline void fl_mosaic_render_f32(fl_mosaic_voice_t *vs,
                                        const int16_t *pcm, uint32_t mask,
                                        const fl_mosaic_atom_t *atoms,
                                        const fl_mosaic_embed_index_t *embed,
                                        const fl_orig_voice_in_t *in,
                                        float *out_l, float *out_r, uint32_t frames)
{
    if (!vs || !pcm || !atoms || !in || !out_l || !out_r || frames == 0u) {
        return;
    }
    float pm = (in->pitch_mul > 0.0f) ? in->pitch_mul : 1.0f;
    float f_tgt = flm_clampf((in->freq_hz > 0.0f ? in->freq_hz : 220.0f) * pm, 27.5f, 8000.0f);
    float amp = (in->env_amp_q15 > 0) ? ((float)in->env_amp_q15 * (1.0f / 32768.0f)) : (in->vel > 0.0f ? in->vel : 0.8f);
    fl_mosaic_render_core(vs, pcm, mask, atoms, embed, 0u, in, f_tgt, 0.0f, 0.0f,
                          amp, amp, 0.0f, 0.0f, 0.0f, 0, 0u, out_l, out_r, frames, NULL);
}

#ifdef __cplusplus
}
#endif

#endif /* FL_ORIG_MOSAIC_KERNEL_H */
