/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * v5.30 GENO-DNA Implementation (portable C11, zero heap, zero platform headers).
 */
#ifndef UNLEASHED_UL_GENO_EVOLVE_C
#define UNLEASHED_UL_GENO_EVOLVE_C

#include "ul_geno_evolve.h"
#include "dsp_float.h"

#ifndef UL_GENO_NTRK
#ifdef NTRK
#define UL_GENO_NTRK NTRK
#else
#define UL_GENO_NTRK 8u
#endif
#endif

static ul_geno_colony_t ul_geno_col[UL_GENO_NTRK];

static inline uint32_t ul_gdna_rng(uint32_t *s)
{
    uint32_t x = *s ? *s : 0x47454E4Fu;
    x ^= x << 13; x ^= x >> 17; x ^= x << 5;
    *s = x;
    return x;
}

/* Approximate Box-Muller Gaussian sample [-3..+3] */
static inline float ul_geno_gauss(uint32_t *s)
{
    float sum = 0.0f;
    uint32_t k;
    for (k = 0u; k < 4u; k++)
        sum += (float)(ul_gdna_rng(s) & 0xFFFFu) * (1.0f / 65536.0f);
    return (sum - 2.0f) * 1.73205f;
}

static inline int32_t ul_geno_param_idx(uint32_t gi)
{
    static const int32_t MAP[UL_GENO_GENES] = {
        P_E0, P_E1, P_E2, P_E3, P_E4, P_E5, P_E6, P_E7,
        P_FTYPE, P_LD_FLT, P_LD_SHP, P_LD_PIT,
        P_ATK, P_DEC, P_SUS, P_REL,
        P_CHOR, P_DLY, P_REV, P_DIST
    };
    return (gi < UL_GENO_GENES) ? MAP[gi] : P_E0;
}

static inline int ul_geno_gene_locked(uint32_t gi, uint8_t lock_mask)
{
    if (gi < 8u)  return (lock_mask & UL_GENO_LOCK_OSC) != 0u;
    if (gi < 12u) return (lock_mask & UL_GENO_LOCK_FLT) != 0u;
    if (gi < 16u) return (lock_mask & UL_GENO_LOCK_ENV) != 0u;
    return (lock_mask & UL_GENO_LOCK_FX) != 0u;
}

static void ul_geno_get_bounds(const engine_t *eng, uint32_t gi, int32_t *lo, int32_t *hi, int *is_enum)
{
    *is_enum = 0;
    if (gi < 8u && eng) {
        const param_desc_t *pd = &eng->edit[gi];
        *lo = pd->min;
        *hi = pd->max;
        if (pd->fmt == F_ENUM) *is_enum = 1;
        return;
    }
    if (gi == 8u) { *lo = 0; *hi = 3; *is_enum = 1; return; } /* FTYPE */
    if (gi == 11u) { *lo = -64; *hi = 64; return; }           /* FENV safe bipolar */
    if (gi == 19u) { *lo = 0; *hi = 96; return; }             /* DRV capped safe */
    *lo = 0;
    *hi = 127;
}

static void ul_geno_capture(const track_t *t, ul_geno_genome_t *out)
{
    uint32_t gi;
    out->engine = (uint8_t)t->engine;
    out->starred = 0u;
    out->fitness_q10 = 1000u;
    for (gi = 0u; gi < UL_GENO_GENES; gi++) {
        out->g[gi] = t->p[ul_geno_param_idx(gi)];
    }
}

static void ul_geno_apply(track_t *t, const ul_geno_genome_t *gen, uint8_t lock_mask)
{
    uint32_t eidx = eng_idx(t->engine);
    const engine_t *eng = ENGINES[eidx];
    uint32_t gi;
    for (gi = 0u; gi < UL_GENO_GENES; gi++) {
        if (ul_geno_gene_locked(gi, lock_mask)) continue;
        int32_t lo, hi, is_enum;
        ul_geno_get_bounds(eng, gi, &lo, &hi, &is_enum);
        int32_t v = gen->g[gi];
        if (v < lo) v = lo;
        if (v > hi) v = hi;
        t->p[ul_geno_param_idx(gi)] = (int16_t)v;
    }
}

static void ul_geno_seed_from_track(uint32_t ti)
{
    ti %= UL_GENO_NTRK;
    ul_geno_colony_t *c = &ul_geno_col[ti];
    ul_geno_capture(&trk[ti], &c->seed);
    if (!c->has_parents) {
        c->parent_a = c->seed;
        c->parent_b = c->seed;
    }
    c->generation = 0u;
    c->undo_head = 0u;
    c->undo_count = 0u;
    c->active_branch = 0u;
    c->inited = 1u;
    if (!c->rng) c->rng = 0x53454544u ^ (ti * 2654435761u + 17u);
    for (uint32_t b = 0u; b < UL_GENO_BRANCHES; b++) {
        c->branch[b] = c->seed;
        c->branch[b].starred = 0u;
    }
}

static void ul_geno_set_parent(uint32_t ti, uint32_t slot_ab)
{
    ti %= UL_GENO_NTRK;
    ul_geno_colony_t *c = &ul_geno_col[ti];
    if (!c->inited) ul_geno_seed_from_track(ti);
    if (slot_ab == 0u) ul_geno_capture(&trk[ti], &c->parent_a);
    else ul_geno_capture(&trk[ti], &c->parent_b);
    c->has_parents = 1u;
}

static void ul_geno_push_undo(ul_geno_colony_t *c, const ul_geno_genome_t *snap)
{
    c->undo[c->undo_head] = *snap;
    c->undo_head = (uint8_t)((c->undo_head + 1u) % UL_GENO_UNDO_DEPTH);
    if (c->undo_count < UL_GENO_UNDO_DEPTH) c->undo_count++;
}

static void ul_geno_breed_genome(
    const engine_t *eng, const ul_geno_genome_t *pa, const ul_geno_genome_t *pb,
    uint8_t lock_mask, float mut01, uint32_t *rng, ul_geno_genome_t *out)
{
    uint32_t gi;
    out->engine = pa->engine;
    out->starred = 0u;
    for (gi = 0u; gi < UL_GENO_GENES; gi++) {
        int32_t lo, hi, is_enum;
        ul_geno_get_bounds(eng, gi, &lo, &hi, &is_enum);
        int32_t span = hi - lo;
        if (ul_geno_gene_locked(gi, lock_mask) || span <= 0) {
            out->g[gi] = pa->g[gi];
            continue;
        }
        float u = (float)(ul_gdna_rng(rng) & 0xFFFFu) * (1.0f / 65536.0f);
        if (is_enum) {
            int32_t v = (u < 0.5f) ? pa->g[gi] : pb->g[gi];
            float m_prob = (float)(ul_gdna_rng(rng) & 0xFFFFu) * (1.0f / 65536.0f);
            if (m_prob < mut01 * 0.35f) {
                int32_t step = (int32_t)(ul_gdna_rng(rng) % (uint32_t)(span + 1));
                v = lo + step;
            }
            out->g[gi] = (int16_t)clamp(v, lo, hi);
        } else {
            /* BLX-alpha (alpha = 0.25) continuous crossover + adaptive Gaussian mutation */
            float a = (float)pa->g[gi];
            float b = (float)pb->g[gi];
            float alpha = -0.25f + 1.50f * u;
            float val = a + alpha * (b - a);
            float sigma = (float)span * (0.04f + 0.28f * mut01);
            val += ul_geno_gauss(rng) * sigma;
            int32_t iv = (int32_t)(val + (val >= 0.0f ? 0.5f : -0.5f));
            out->g[gi] = (int16_t)clamp(iv, lo, hi);
        }
    }
    /* Compute diversity/proximity score relative to seed (placeholder overwritten in MATCH WAV) */
    float diff_sum = 0.0f;
    for (gi = 0u; gi < UL_GENO_GENES; gi++) {
        int32_t lo, hi, is_enum;
        ul_geno_get_bounds(eng, gi, &lo, &hi, &is_enum);
        int32_t span = hi > lo ? (hi - lo) : 1;
        float d = (float)(out->g[gi] - pa->g[gi]) / (float)span;
        diff_sum += (d < 0.0f ? -d : d);
    }
    float prox = 1.0f - fm_clampf(diff_sum / (float)UL_GENO_GENES, 0.0f, 1.0f);
    out->fitness_q10 = (uint16_t)(prox * 1000.0f);
}

static void ul_geno_breed(uint32_t ti, uint32_t mutation_pct, uint32_t seed_val)
{
    ti %= UL_GENO_NTRK;
    ul_geno_colony_t *c = &ul_geno_col[ti];
    if (!c->inited) ul_geno_seed_from_track(ti);
    if (seed_val) c->rng ^= seed_val * 2654435761u;
    ul_geno_push_undo(c, &c->seed);

    const engine_t *eng = ENGINES[eng_idx(trk[ti].engine)];
    float mut01 = fm_clampf((float)mutation_pct * 0.01f, 0.0f, 1.0f);

    /* Collect starred elite pool */
    uint32_t elite[UL_GENO_BRANCHES], n_elite = 0u, b;
    for (b = 0u; b < UL_GENO_BRANCHES; b++) {
        if (c->branch[b].starred) elite[n_elite++] = b;
    }

    ul_geno_genome_t next[UL_GENO_BRANCHES];
    uint32_t start = 0u;
    if (n_elite > 0u) {
        /* Elitism: keep top starred branch intact in slot 0 */
        next[0] = c->branch[elite[0]];
        c->seed = c->branch[elite[0]];
        start = 1u;
    }
    for (b = start; b < UL_GENO_BRANCHES; b++) {
        const ul_geno_genome_t *pa = &c->seed;
        const ul_geno_genome_t *pb = &c->seed;
        if (n_elite >= 2u) {
            pa = &c->branch[elite[b % n_elite]];
            pb = &c->branch[elite[(b + 1u) % n_elite]];
        } else if (c->has_parents) {
            pa = &c->parent_a;
            pb = &c->parent_b;
        }
        ul_geno_breed_genome(eng, pa, pb, c->lock_mask, mut01, &c->rng, &next[b]);
    }
    for (b = 0u; b < UL_GENO_BRANCHES; b++) c->branch[b] = next[b];
    c->generation++;
}

static void ul_geno_audition_branch(uint32_t ti, uint32_t branch_idx, float morph_0_1)
{
    ti %= UL_GENO_NTRK;
    ul_geno_colony_t *c = &ul_geno_col[ti];
    if (!c->inited) return;
    branch_idx %= UL_GENO_BRANCHES;
    c->active_branch = (uint8_t)branch_idx;
    float t01 = fm_clampf(morph_0_1, 0.0f, 1.0f);
    ul_geno_genome_t mix;
    const engine_t *eng = ENGINES[eng_idx(trk[ti].engine)];
    mix.engine = c->seed.engine;
    mix.starred = 0u;
    mix.fitness_q10 = c->branch[branch_idx].fitness_q10;
    for (uint32_t gi = 0u; gi < UL_GENO_GENES; gi++) {
        int32_t lo, hi, is_enum;
        ul_geno_get_bounds(eng, gi, &lo, &hi, &is_enum);
        if (is_enum) {
            mix.g[gi] = (t01 >= 0.5f) ? c->branch[branch_idx].g[gi] : c->seed.g[gi];
        } else {
            float v = (float)c->seed.g[gi] + t01 * (float)(c->branch[branch_idx].g[gi] - c->seed.g[gi]);
            mix.g[gi] = (int16_t)clamp((int32_t)(v + (v >= 0.0f ? 0.5f : -0.5f)), lo, hi);
        }
    }
    ul_geno_apply(&trk[ti], &mix, c->lock_mask);
}

static int ul_geno_undo(uint32_t ti)
{
    ti %= UL_GENO_NTRK;
    ul_geno_colony_t *c = &ul_geno_col[ti];
    if (!c->inited || c->undo_count == 0u) return 0;
    c->undo_head = (uint8_t)((c->undo_head + UL_GENO_UNDO_DEPTH - 1u) % UL_GENO_UNDO_DEPTH);
    c->undo_count--;
    c->seed = c->undo[c->undo_head];
    ul_geno_apply(&trk[ti], &c->seed, 0u);
    return 1;
}

static void ul_geno_commit(uint32_t ti)
{
    ti %= UL_GENO_NTRK;
    ul_geno_colony_t *c = &ul_geno_col[ti];
    if (!c->inited) return;
    ul_geno_capture(&trk[ti], &c->seed);
}

static void ul_geno_toggle_star(uint32_t ti, uint32_t branch_idx)
{
    ti %= UL_GENO_NTRK;
    ul_geno_colony_t *c = &ul_geno_col[ti];
    if (!c->inited) return;
    branch_idx %= UL_GENO_BRANCHES;
    c->branch[branch_idx].starred ^= 1u;
}

static void ul_geno_set_locks(uint32_t ti, uint8_t mask)
{
    ti %= UL_GENO_NTRK;
    ul_geno_col[ti].lock_mask = (uint8_t)(mask & 0x0Fu);
}

/* =========================================================================
 * Multi-Resolution STFT / Log-Mel / MFCC / ADSR / F0 Signature Extractor
 * ========================================================================= */
static void ul_geno_dft_mel(const float *pcm, uint32_t n, uint32_t win_sz, uint32_t sr, float out_mel[UL_GENO_MEL_BANDS])
{
    uint32_t b, i;
    float fs = (float)(sr > 4000u ? sr : 44100u);
    if (n < win_sz) win_sz = n;
    if (win_sz < 32u) return;
    /* 16 log-spaced center frequencies from 80 Hz .. 11 kHz evaluated via Hann-windowed Goertzel */
    for (b = 0u; b < UL_GENO_MEL_BANDS; b++) {
        float fc = 80.0f * fm_exp2f((float)b * (7.1f / 15.0f));
        if (fc >= fs * 0.44f) { out_mel[b] = 0.0f; continue; }
        float w = 2.0f * FM_PI * fc / fs;
        float coeff = 2.0f * fm_cosf(w);
        float s1 = 0.0f, s2 = 0.0f;
        for (i = 0u; i < win_sz; i++) {
            float hn = 0.5f - 0.5f * fm_cosf(FM_TWO_PI * (float)i / (float)win_sz);
            float s0 = pcm[i] * hn + coeff * s1 - s2;
            s2 = s1; s1 = s0;
        }
        float pwr = s1 * s1 + s2 * s2 - coeff * s1 * s2;
        if (pwr < 0.0f) pwr = 0.0f;
        out_mel[b] += fm_log2f(1.0f + fm_sqrtf(pwr) * (2.0f / (float)win_sz));
    }
}

static void ul_geno_analyze_audio(const float *pcm, uint32_t n, uint32_t sr, ul_geno_sig_t *out)
{
    uint32_t i, b, k;
    memset(out, 0, sizeof(*out));
    if (!pcm || n < 64u) return;
    /* 8-bin ADSR temporal RMS envelope */
    uint32_t bin = n / UL_GENO_ADSR_BINS;
    if (bin < 1u) bin = 1u;
    float max_r = 1e-6f;
    for (b = 0u; b < UL_GENO_ADSR_BINS; b++) {
        uint32_t s0 = b * bin, s1 = (b + 1u == UL_GENO_ADSR_BINS) ? n : (s0 + bin);
        float sq = 0.0f;
        for (i = s0; i < s1; i++) sq += pcm[i] * pcm[i];
        float r = fm_sqrtf(sq / (float)(s1 > s0 ? (s1 - s0) : 1u));
        out->adsr[b] = r;
        if (r > max_r) max_r = r;
    }
    for (b = 0u; b < UL_GENO_ADSR_BINS; b++) out->adsr[b] /= max_r;

    /* Multi-resolution spectral fingerprint: short transient (256) + long harmonic (1024) */
    uint32_t n_short = (n >= 256u) ? 256u : n;
    uint32_t n_long  = (n >= 1024u) ? 1024u : n;
    uint32_t long_off = (n > n_long * 2u) ? (n / 4u) : 0u;
    ul_geno_dft_mel(pcm, n_short, n_short, sr, out->mel);
    ul_geno_dft_mel(pcm + long_off, n - long_off, n_long, sr, out->mel);

    /* Normalize Mel + compute centroid, flatness & 8 DCT MFCCs */
    float sum_m = 1e-6f, num_c = 0.0f, log_sum = 0.0f;
    for (b = 0u; b < UL_GENO_MEL_BANDS; b++) {
        float v = out->mel[b] * 0.5f;
        out->mel[b] = v;
        sum_m += v;
        num_c += v * (float)b;
        log_sum += fm_log2f(v + 1e-4f);
    }
    out->centroid = num_c / (sum_m * (float)(UL_GENO_MEL_BANDS - 1u));
    float geom = fm_exp2f(log_sum / (float)UL_GENO_MEL_BANDS);
    out->flatness = fm_clampf(geom / (sum_m / (float)UL_GENO_MEL_BANDS), 0.0f, 1.0f);
    for (k = 0u; k < UL_GENO_MFCC_N; k++) {
        float acc = 0.0f;
        for (b = 0u; b < UL_GENO_MEL_BANDS; b++)
            acc += out->mel[b] * fm_cosf(FM_PI * (float)k * ((float)b + 0.5f) / (float)UL_GENO_MEL_BANDS);
        out->mfcc[k] = acc * (1.0f / (float)UL_GENO_MEL_BANDS);
    }
    /* Lightweight normalized autocorrelation F0 estimator (55..1200 Hz, zero heap) */
    {
        float fs = (float)(sr > 4000u ? sr : 44100u);
        uint32_t lag_min = (uint32_t)(fs / 1200.0f);
        uint32_t lag_max = (uint32_t)(fs / 55.0f);
        uint32_t win = (n > 2048u) ? 2048u : n;
        if (lag_min < 16u) lag_min = 16u;
        if (lag_max + 32u >= win) lag_max = (win > 48u) ? (win - 32u) : lag_min;
        float e0 = 1e-6f;
        uint32_t n_corr = win > lag_max ? (win - lag_max) : 0u;
        if (n_corr > 256u) n_corr = 256u;
        for (i = 0u; i < n_corr; i++) e0 += pcm[i] * pcm[i];
        float best_r = 0.0f;
        uint32_t best_lag = 0u;
        uint32_t lag;
        for (lag = lag_min; lag <= lag_max; lag++) {
            float num = 0.0f, e1 = 1e-6f;
            for (i = 0u; i < n_corr; i += 2u) {
                float a = pcm[i], b_s = pcm[i + lag];
                num += a * b_s;
                e1 += b_s * b_s;
            }
            float r = (num * 2.0f) / fm_sqrtf((e0 * e1 * 2.0f) + 1e-9f);
            if (r > best_r) { best_r = r; best_lag = lag; }
        }
        out->f0_hz = (best_lag > 0u && best_r > 0.25f) ? (fs / (float)best_lag) : 220.0f;
    }
    out->valid = 1u;
}

static float ul_geno_sig_distance(const ul_geno_sig_t *a, const ul_geno_sig_t *b)
{
    if (!a->valid || !b->valid) return 10.0f;
    float d_mel = 0.0f, d_mfcc = 0.0f, d_adsr = 0.0f;
    uint32_t i;
    for (i = 0u; i < UL_GENO_MEL_BANDS; i++) {
        float d = a->mel[i] - b->mel[i];
        d_mel += d * d;
    }
    for (i = 0u; i < UL_GENO_MFCC_N; i++) {
        float d = a->mfcc[i] - b->mfcc[i];
        d_mfcc += d * d;
    }
    for (i = 0u; i < UL_GENO_ADSR_BINS; i++) {
        float d = a->adsr[i] - b->adsr[i];
        d_adsr += d * d;
    }
    float dc = a->centroid - b->centroid;
    float df = a->flatness - b->flatness;
    return fm_sqrtf(d_mel * 0.45f + d_mfcc * 0.25f + d_adsr * 0.20f + dc * dc * 2.5f + df * df * 1.5f);
}

/* Convert perceptual distance [0..~2.5] to intuitive 0..1000 (0.0%..100.0%) fitness score */
static inline uint16_t ul_geno_dist_to_q10(float dist)
{
    float s = fm_expf(-dist * 1.15f);
    return (uint16_t)clamp((int32_t)(s * 1000.0f + 0.5f), 0, 1000);
}

/* Headless (mu+lambda)-ES single-generation step scoring candidate vectors against target_sig.
 * Callers supply an isolated scratch render callback (NEVER touches live audio thread!). */
typedef void (*ul_geno_eval_render_fn)(const ul_geno_genome_t *cand, float *out_pcm, uint32_t n, uint32_t sr, void *user);

static uint16_t ul_geno_match_step(
    uint32_t ti, const ul_geno_sig_t *target, ul_geno_eval_render_fn render_fn,
    void *user, float *scratch_pcm, uint32_t n_smp, uint32_t sr, float mut01)
{
    ti %= UL_GENO_NTRK;
    ul_geno_colony_t *c = &ul_geno_col[ti];
    if (!c->inited) ul_geno_seed_from_track(ti);
    if (!target || !target->valid || !render_fn || !scratch_pcm || n_smp < 128u) return 0u;

    const engine_t *eng = ENGINES[eng_idx(c->seed.engine)];
    uint32_t b, i;
    ul_geno_sig_t csig;
    /* Evaluate current seed as elite baseline */
    render_fn(&c->seed, scratch_pcm, n_smp, sr, user);
    ul_geno_analyze_audio(scratch_pcm, n_smp, sr, &csig);
    uint16_t best_q10 = ul_geno_dist_to_q10(ul_geno_sig_distance(target, &csig));
    c->seed.fitness_q10 = best_q10;
    ul_geno_genome_t best_gen = c->seed;

    ul_geno_genome_t prev_top = (c->generation > 0u) ? c->branch[0] : c->seed;
    /* Sparse coordinate mutation (b=0..3) + full-vector Gaussian (b=4..5) + BLX-alpha (b=6..7) */
    for (b = 0u; b < UL_GENO_BRANCHES; b++) {
        if (b < 4u) {
            c->branch[b] = c->seed;
            c->branch[b].starred = 0u;
            float scale = (b < 2u) ? (0.05f + 0.35f * mut01) : (0.02f + 0.16f * mut01);
            uint32_t k_mut = 1u + (ul_gdna_rng(&c->rng) % 3u);
            for (uint32_t m = 0u; m < k_mut; m++) {
                uint32_t gi = ul_gdna_rng(&c->rng) % UL_GENO_GENES;
                int32_t lo, hi, is_enum;
                ul_geno_get_bounds(eng, gi, &lo, &hi, &is_enum);
                int32_t span = hi - lo;
                if (ul_geno_gene_locked(gi, c->lock_mask) || span <= 0) continue;
                if (is_enum) {
                    int32_t step = (int32_t)(ul_gdna_rng(&c->rng) % (uint32_t)(span + 1));
                    c->branch[b].g[gi] = (int16_t)clamp(lo + step, lo, hi);
                } else {
                    float val = (float)c->branch[b].g[gi] + ul_geno_gauss(&c->rng) * (float)span * scale;
                    int32_t iv = (int32_t)(val + (val >= 0.0f ? 0.5f : -0.5f));
                    c->branch[b].g[gi] = (int16_t)clamp(iv, lo, hi);
                }
            }
        } else if (b < 6u) {
            ul_geno_breed_genome(eng, &c->seed, &c->seed, c->lock_mask, mut01 * 0.55f, &c->rng, &c->branch[b]);
        } else {
            ul_geno_breed_genome(eng, &c->seed, &prev_top, c->lock_mask, mut01, &c->rng, &c->branch[b]);
        }
        render_fn(&c->branch[b], scratch_pcm, n_smp, sr, user);
        ul_geno_analyze_audio(scratch_pcm, n_smp, sr, &csig);
        uint16_t q = ul_geno_dist_to_q10(ul_geno_sig_distance(target, &csig));
        c->branch[b].fitness_q10 = q;
        if (q > best_q10) { best_q10 = q; best_gen = c->branch[b]; }
    }
    /* Sort branches descending by % Match */
    for (i = 0u; i < UL_GENO_BRANCHES - 1u; i++) {
        for (b = i + 1u; b < UL_GENO_BRANCHES; b++) {
            if (c->branch[b].fitness_q10 > c->branch[i].fitness_q10) {
                ul_geno_genome_t tmp = c->branch[i];
                c->branch[i] = c->branch[b];
                c->branch[b] = tmp;
            }
        }
    }
    c->seed = best_gen;
    c->generation++;
    return best_q10;
}

/* Headless target signature storage + isolated proxy evaluator for live MATCH WAV JNI bridge
 * (NEVER touches live RT audio voices or track DSP state during ES evaluation!). */
static ul_geno_sig_t ul_geno_target_sig[UL_GENO_NTRK];
static float ul_geno_eval_scratch[2048];

static void ul_geno_proxy_render(const ul_geno_genome_t *cand, float *out_pcm, uint32_t n, uint32_t sr, void *user)
{
    const ul_geno_sig_t *tgt = (const ul_geno_sig_t *)user;
    float base_hz = (tgt && tgt->valid && tgt->f0_hz >= 55.0f && tgt->f0_hz <= 1200.0f) ? tgt->f0_hz : 220.0f;
    float det = ((float)cand->g[2] - 64.0f) * (1.0f / 64.0f);
    float bright = fm_clampf((float)cand->g[4] * (1.0f / 127.0f), 0.05f, 1.0f);
    float cut = fm_clampf((float)cand->g[9] * (1.0f / 127.0f), 0.05f, 1.0f);
    float res = fm_clampf((float)cand->g[10] * (1.0f / 127.0f), 0.0f, 0.9f);
    float atk = 0.002f + fm_clampf((float)cand->g[12] * (1.0f / 127.0f), 0.0f, 1.0f) * 0.08f;
    float dec = 0.02f + fm_clampf((float)cand->g[13] * (1.0f / 127.0f), 0.0f, 1.0f) * 0.25f;
    float sus = fm_clampf((float)cand->g[14] * (1.0f / 127.0f), 0.05f, 1.0f);
    float drv = 1.0f + fm_clampf((float)cand->g[19] * (1.0f / 96.0f), 0.0f, 1.0f) * 2.2f;
    float lp = 0.0f, bp = 0.0f;
    float fc_a = fm_clampf(0.06f + cut * 0.62f, 0.04f, 0.72f);
    float hz = base_hz * fm_exp2f(det * 0.15f);
    float dt = hz / (float)(sr > 4000u ? sr : 44100u);
    float ph = 0.0f;
    for (uint32_t i = 0u; i < n; i++) {
        float t = (float)i / (float)(sr > 4000u ? sr : 44100u);
        float env = (t < atk) ? (t / atk) : (sus + (1.0f - sus) * fm_expf(-(t - atk) / dec));
        float s1 = fm_sin_turns(ph);
        float s2 = fm_sin_turns(ph * 2.0f) * bright * 0.55f;
        float s3 = fm_sin_turns(ph * 3.0f) * bright * bright * 0.30f;
        float s4 = (ph < 0.5f ? 1.0f : -1.0f) * bright * 0.18f;
        float x = fm_tanhf((s1 + s2 + s3 + s4) * drv);
        float hp = x - lp - (1.0f - res * 0.7f) * bp;
        bp += fc_a * hp;
        lp += fc_a * bp;
        out_pcm[i] = lp * env;
        ph += dt;
        if (ph >= 1.0f) ph -= 1.0f;
    }
}

static int ul_geno_set_target_pcm(uint32_t ti, const float *pcm, uint32_t n, uint32_t sr)
{
    ti %= UL_GENO_NTRK;
    if (!pcm || n < 128u) return 0;
    uint32_t lim = (n > 8192u) ? 8192u : n;
    ul_geno_analyze_audio(pcm, lim, sr > 4000u ? sr : 44100u, &ul_geno_target_sig[ti]);
    if (!ul_geno_col[ti].inited) ul_geno_seed_from_track(ti);
    return ul_geno_target_sig[ti].valid ? 1 : 0;
}

static uint16_t ul_geno_match_step_live(uint32_t ti, float mut01)
{
    ti %= UL_GENO_NTRK;
    if (!ul_geno_target_sig[ti].valid) return 0u;
    uint16_t q = ul_geno_match_step(
        ti, &ul_geno_target_sig[ti], ul_geno_proxy_render, &ul_geno_target_sig[ti],
        ul_geno_eval_scratch, 2048u, 44100u, fm_clampf(mut01, 0.05f, 0.95f));
    ul_geno_apply(&trk[ti], &ul_geno_col[ti].seed, ul_geno_col[ti].lock_mask);
    return q;
}

#endif /* UNLEASHED_UL_GENO_EVOLVE_C */
