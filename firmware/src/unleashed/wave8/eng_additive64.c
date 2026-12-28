/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * #90 ADDITIVE-64 (ENG_ADDITIVE64, ENGI_ADDITIVE64 = 90u) — v5.28
 * Clean-room 64-partial SIMD (ARM64 NEON / x86 SSE2 / scalar) additive harmonic synthesizer.
 * Zero libm hot-loop calls, native stereo float32 via ENG_RENDER_F32, odd/even stereo pan spread. */
#ifndef UNLEASHED_ENG_ADDITIVE64_C
#define UNLEASHED_ENG_ADDITIVE64_C

#include "../ul_dsp_compat.h"
#include "../../fl_simd.h"
#include "ul_add512_neon.h"

#ifndef ENGI_ADDITIVE64
#define ENGI_ADDITIVE64 90u
#endif

#define ADD64_POLY       8u
#define ADD64_PARTIALS   64u
#define ADD64_VEC        (ADD64_PARTIALS / 4u)
#define ADD64_N_PRESETS  31u

static const char *const N_ADD64_SHAPE[] = {
    "SAW", "SQR", "ORG", "BELL", "VOX", "PRSM", "METL", "CHIM", 0
};

typedef struct {
    float ph[ADD64_PARTIALS];
    float inc[ADD64_PARTIALS];
    float amp[ADD64_PARTIALS];
    float dec[ADD64_PARTIALS];
    float dec_env[ADD64_PARTIALS]; /* v5.33: separate decay state so live mod never re-triggers faded partials */
    float env_a;
    float vel_g;
    float f0;
    float dc_lx, dc_ly, dc_rx, dc_ry;
    uint32_t age;
    uint32_t param_hash;
    uint8_t note;
    uint8_t active;
} add64_voice_t;

typedef struct {
    add64_voice_t v[ADD64_POLY];
} add64_mem_t;

ENG_MEM_FITS("ADDITIVE-64", sizeof(add64_mem_t));
_Static_assert(sizeof(add64_mem_t) <= 34816u, "ADDITIVE-64 state over ENG_MEM_PART");

static inline float add64_absf(float x) { return x < 0.0f ? -x : x; }

/* v5.32 Sethares Timbre-Scale Coupling: per-track lock stretching partials to active scale period */
static uint8_t ul_add64_sethares[NTRK];

static inline void ul_add64_set_sethares(uint32_t ti, uint8_t on)
{
    ul_add64_sethares[ti % NTRK] = on ? 1u : 0u;
}

static void add64_apply_preset(uint32_t ti, uint32_t pi)
{
    ti %= NTRK;
    ul_add64_sethares[ti] = (pi >= 24u && pi < ADD64_N_PRESETS) ? 1u : 0u;
}

static void add64_build_partials(add64_voice_t *vs, const track_t *t, float f0)
{
    uint32_t ti      = (uint32_t)(t - trk) % NTRK;
    uint32_t shape   = (uint32_t)clamp(t->p[P_E0], 0, 7);
    float tilt01     = (float)clamp(t->p[P_E1], 0, 127) * (1.0f / 127.0f);
    float oddev01    = (float)clamp(t->p[P_E2], 0, 127) * (1.0f / 127.0f);
    float stretch01  = (float)clamp(t->p[P_E3], 0, 127) * (1.0f / 127.0f);
    float comb01     = (float)clamp(t->p[P_E4], 0, 127) * (1.0f / 127.0f);
    float warp01     = (float)clamp(t->p[P_E5], 0, 127) * (1.0f / 127.0f);
    float decay01    = (float)clamp(t->p[P_E6], 0, 127) * (1.0f / 127.0f);
    uint8_t seth_on  = ul_add64_sethares[ti];
#ifdef UNLEASHED_TS_SCALES_H
    float period_exp = seth_on ? (ul_micro_period_cents(ti) * (1.0f / 1200.0f)) : 1.0f;
#else
    float period_exp = 1.0f;
#endif

    float inv_fs = 1.0f / (float)FS;
    float nyq = (float)FS * 0.44f;
    float slope = 0.55f + (1.0f - tilt01) * 1.45f; /* higher tilt => brighter */
    float st_b = stretch01 * stretch01 * 0.025f;   /* v5.33: widened stiff-string/bar dispersion B */
    /* v5.33: P_E5 WARP = continuous bipolar Sethares power-law exponent p in [0.55, 2.00] (64 -> p=1.0) */
    float warp_exp = (warp01 >= 0.5f)
        ? (1.0f + (warp01 - 0.5f) * 2.0f * 1.00f)   /* 1.0 .. 2.0 stretched */
        : (0.55f + warp01 * 2.0f * 0.45f);          /* 0.55 .. 1.0 compressed */
    float sum_a = 0.0f;
    uint32_t k;

    /* Physical inharmonic ratio templates blended cleanly by STRETCH (0=harmonic -> 1=physical law) */
    static const float BELL_RATIOS[12] = { 0.500f, 1.000f, 1.189f, 1.500f, 2.000f, 2.514f, 3.000f, 3.742f, 4.205f, 5.146f, 6.082f, 7.210f };
    static const float METL_RATIOS[12] = { 1.000f, 1.593f, 2.136f, 2.295f, 2.653f, 2.756f, 3.155f, 3.647f, 5.404f, 6.512f, 8.933f, 11.41f };
    static const float PRSM_RATIOS[12] = { 1.000f, 1.618f, 2.618f, 3.236f, 4.236f, 5.236f, 6.854f, 8.090f, 9.708f, 11.09f, 13.71f, 16.18f };

    for (k = 0u; k < ADD64_PARTIALS; k++) {
        float h = (float)(k + 1u);
        /* Physical frequency law per shape (blended by stretch01 so low stretch stays harmonic/warm) */
        float h_phys = h;
        if (shape == 3u) { /* BELL: minor-third carillon */
            float pr = (k < 12u) ? BELL_RATIOS[k] : (0.5f + 0.58f * h);
            h_phys = h + stretch01 * (pr - h);
        } else if (shape == 6u) { /* METL: Euler-Bernoulli / Bessel membrane */
            float pr = (k < 12u) ? METL_RATIOS[k] : (h * (1.0f + 0.045f * stretch01 * h));
            h_phys = h + stretch01 * (pr - h);
        } else if (shape == 7u) { /* CHIM: Balinese gamelan ombak paired detuned partials */
            float h_pair = (float)((k >> 1) + 1u);
            float ombak = (k & 1u) ? (1.0f + 0.012f * stretch01) : (1.0f - 0.008f * stretch01);
            h_phys = h_pair * ombak;
        } else if (shape == 5u) { /* PRSM: golden-ratio irrational shimmer */
            float pr = (k < 12u) ? PRSM_RATIOS[k] : (h * 1.12f);
            h_phys = h + 0.65f * stretch01 * (pr - h);
        }
        /* Continuous Sethares power-law (scale-period locked when seth_on, plus bipolar WARP exponent) */
        float exp_tot = (seth_on ? period_exp : 1.0f) * warp_exp;
        float h_base = (k > 0u) ? fm_exp2f(fm_log2f(h_phys > 0.25f ? h_phys : 0.25f) * exp_tot) : h_phys;
        float h_eff = h_base * fm_exp2f(0.5f * fm_log2f(1.0f + st_b * h * h));
        float fk = f0 * (h_eff > 0.25f ? h_eff : 0.25f);
        if (fk >= nyq) {
            vs->inc[k] = 0.0f;
            vs->amp[k] = 0.0f;
            vs->dec[k] = 0.999f;
            continue;
        }
        vs->inc[k] = fk * inv_fs;

        /* Base harmonic profile */
        float a = fm_exp2f(-slope * fm_log2f(h));
        switch (shape) {
        case 0u: /* SAW */
            break;
        case 1u: /* SQR (odd emphasis) */
            a *= (k & 1u) ? 0.12f : 1.15f;
            break;
        case 2u: { /* ORG (drawbar cluster) */
            static const float dmask[12] = {1.0f, 0.85f, 0.6f, 0.9f, 0.15f, 0.55f, 0.1f, 0.7f, 0.08f, 0.2f, 0.06f, 0.4f};
            a = (k < 12u) ? dmask[k] : a * 0.18f;
            break;
        }
        case 3u: /* BELL (inharmonic clusters) */
            a *= (0.45f + 0.55f * add64_absf(fm_sin_turns(h * 0.37f)));
            break;
        case 4u: { /* VOX (3-formant spectral envelope) */
            float d1 = (fk - 620.0f) * (1.0f / 220.0f);
            float d2 = (fk - 1250.0f) * (1.0f / 320.0f);
            float d3 = (fk - 2650.0f) * (1.0f / 500.0f);
            a *= (0.12f + fm_exp2f(-d1 * d1) + 0.75f * fm_exp2f(-d2 * d2) + 0.45f * fm_exp2f(-d3 * d3));
            break;
        }
        case 5u: /* PRSM (triangular odd-even harmonic shimmer) */
            a *= 0.3f + 0.7f * add64_absf(fm_sin_turns(h * 0.21f + 0.12f));
            break;
        case 6u: /* METL (high-order metallic clang) */
            a *= (k < 2u ? 0.85f : (0.25f + 0.85f * add64_absf(fm_sin_turns(h * 0.618f))));
            break;
        case 7u: /* CHIM (sparse glass overtones) */
            a *= ((k == 0u || k == 2u || k == 4u || k == 7u || k == 11u || k == 16u || k == 23u) ? 1.0f : 0.14f);
            break;
        default:
            break;
        }

        /* Odd/Even balance */
        float odd_g = (k & 1u) ? (oddev01 * 1.6f) : ((1.0f - oddev01) * 1.6f);
        a *= 0.25f + 0.75f * fm_clampf(odd_g, 0.0f, 1.5f);

        /* Spectral comb notch/peak */
        if (comb01 > 0.02f) {
            float cfreq = 0.08f + comb01 * 0.45f;
            float cw = 0.5f + 0.5f * fm_sin_turns(h * cfreq);
            a *= (1.0f - comb01 * 0.80f) + comb01 * 0.95f * cw;
        }

        /* Anti-aliasing Nyquist roll-off near top end */
        if (fk > nyq * 0.78f)
            a *= fm_clampf((nyq - fk) / (nyq * 0.22f), 0.0f, 1.0f);

        vs->amp[k] = a;
        sum_a += a;

        /* Per-partial exponential decay (higher partials fade gently) */
        float d_rate = (0.000004f + decay01 * 0.000055f) * (1.0f + 0.06f * h);
        vs->dec[k] = fm_clampf(1.0f - d_rate, 0.995f, 0.99999f);
    }

    float norm = (sum_a > 0.05f) ? (1.22f / fm_sqrtf(sum_a)) : 0.55f;
    for (k = 0u; k < ADD64_PARTIALS; k++)
        vs->amp[k] *= norm;
}

static void add64_note_on(track_t *t, voice_t *v)
{
    uint32_t note = v->note;
    uint32_t vel  = v->vel ? v->vel : 100u;
    uint32_t p = (uint32_t)(t - trk);
    uint32_t vi = (uint32_t)(v - t->v) % ADD64_POLY;
    if (p >= NPART) return;
    add64_mem_t *mem = (add64_mem_t *)ENG_MEM(p);
    add64_voice_t *vs = &mem->v[vi];
    float f0 = 440.0f * fm_exp2f(((float)note - 69.0f) * (1.0f / 12.0f));
    uint32_t k;

    vs->f0 = f0;
    vs->note = (uint8_t)note;
    vs->vel_g = 0.28f + 0.72f * ((float)vel * (1.0f / 127.0f));
    vs->env_a = 1.0f;
    vs->age = 0u;
    vs->dc_lx = vs->dc_ly = vs->dc_rx = vs->dc_ry = 0.0f;
    vs->param_hash = 0xFFFFFFFFu;
    vs->active = 1u;
    for (k = 0u; k < ADD64_PARTIALS; k++) {
        /* Slight deterministic phase spread prevents harsh peak stacking on note-on */
        float ph0 = (float)((k * 37u + note * 13u) & 255u) * (1.0f / 256.0f);
        vs->ph[k] = ph0;
        vs->dec_env[k] = 1.0f;
    }
    add64_build_partials(vs, t, f0);
    if (ul_add64_density[p % NTRK] > 0u) {
        uint32_t slot512 = (p % NTRK) * 4u + (vi & 3u);
        uint32_t np = (ul_add64_density[p % NTRK] >= 2u) ? 512u : 256u;
        uint32_t sh = (uint32_t)clamp(t->p[P_E0], 0, 7);
        float tilt01 = (float)clamp(t->p[P_E1], 0, 127) * (1.0f / 127.0f);
        float odd01  = (float)clamp(t->p[P_E2], 0, 127) * (1.0f / 127.0f);
        float st01   = (float)clamp(t->p[P_E3], 0, 127) * (1.0f / 127.0f);
        float comb01 = (float)clamp(t->p[P_E4], 0, 127) * (1.0f / 127.0f);
        float warp01 = (float)clamp(t->p[P_E5], 0, 127) * (1.0f / 127.0f);
        float dec01  = (float)clamp(t->p[P_E6], 0, 127) * (1.0f / 127.0f);
        uint8_t seth = ul_add64_sethares[p % NTRK];
#ifdef UNLEASHED_TS_SCALES_H
        float pexp = seth ? (ul_micro_period_cents(p % NTRK) * (1.0f / 1200.0f)) : 1.0f;
#else
        float pexp = 1.0f;
#endif
        ul_add512_build_full(slot512, f0, (float)FS, np, sh, tilt01, odd01, st01, comb01, warp01, dec01, seth, pexp, 1);
    }
    vs->param_hash = (((uint32_t)(t->p[P_E0] & 0x7F)) | ((uint32_t)(t->p[P_E1] & 0x7F) << 7) |
                      ((uint32_t)(t->p[P_E2] & 0x7F) << 14) | ((uint32_t)(t->p[P_E4] & 0x7F) << 21)) ^
                     ((uint32_t)(t->p[P_E3] & 0x7F) * 2654435761u) ^ ((uint32_t)(t->p[P_E5] & 0x7F) * 40503u) ^
                     ((uint32_t)(t->p[P_E6] & 0x7F) * 12289u);
}

static void additive64_render_f32(track_t *t, voice_t *v, float *out_l, float *out_r, uint32_t n, const vmod_t *m)
{
    uint32_t p = (uint32_t)(t - trk);
    uint32_t vi = (uint32_t)(v - t->v) % ADD64_POLY;
    if (p >= NPART || !out_l || !out_r || n == 0u || n > CTL) return;

    add64_mem_t *mem = (add64_mem_t *)ENG_MEM(p);
    add64_voice_t *vs = &mem->v[vi];
    if (!vs->active) return;

    float spread = (float)clamp(t->p[P_E7], 0, 127) * (1.0f / 127.0f);
    float a0 = m ? ((float)m->amp0 * (1.0f / 32768.0f)) : 1.0f;
    float a1 = m ? ((float)m->amp1 * (1.0f / 32768.0f)) : a0;
    float da = (a1 - a0) / (float)n;
    float gain_cur = a0 * vs->vel_g;
    float gain_step = da * vs->vel_g;
    if (a0 <= 1e-6f && a1 <= 1e-6f && !v->gate) return;

    float pitch_mul = 1.0f;
    if (vs->f0 > 1.0f && m && m->inc > 0u) {
        float tgt_hz = (float)m->inc * ((float)FS / 4294967296.0f);
        pitch_mul = fm_clampf(tgt_hz / vs->f0, 0.25f, 4.0f);
    }

    uint32_t phash = (((uint32_t)(t->p[P_E0] & 0x7F)) | ((uint32_t)(t->p[P_E1] & 0x7F) << 7) |
                      ((uint32_t)(t->p[P_E2] & 0x7F) << 14) | ((uint32_t)(t->p[P_E4] & 0x7F) << 21)) ^
                     ((uint32_t)(t->p[P_E3] & 0x7F) * 2654435761u) ^ ((uint32_t)(t->p[P_E5] & 0x7F) * 40503u) ^
                     ((uint32_t)(t->p[P_E6] & 0x7F) * 12289u) ^
                     ((uint32_t)ul_add64_sethares[p % NTRK] * 0x9E3779B9u) ^
                     ((uint32_t)ts_cfg.trk[p % NTRK].micro_scl * 65537u);

    if (ul_add64_density[p % NTRK] > 0u) {
        uint32_t slot512 = (p % NTRK) * 4u + (vi & 3u);
        if (ul_add512_pool[slot512].active) {
            if (phash != vs->param_hash && vs->f0 > 1.0f) {
                uint32_t np = (ul_add64_density[p % NTRK] >= 2u) ? 512u : 256u;
                uint32_t sh = (uint32_t)clamp(t->p[P_E0], 0, 7);
                float tilt01 = (float)clamp(t->p[P_E1], 0, 127) * (1.0f / 127.0f);
                float odd01  = (float)clamp(t->p[P_E2], 0, 127) * (1.0f / 127.0f);
                float st01   = (float)clamp(t->p[P_E3], 0, 127) * (1.0f / 127.0f);
                float comb01 = (float)clamp(t->p[P_E4], 0, 127) * (1.0f / 127.0f);
                float warp01 = (float)clamp(t->p[P_E5], 0, 127) * (1.0f / 127.0f);
                float dec01  = (float)clamp(t->p[P_E6], 0, 127) * (1.0f / 127.0f);
                uint8_t seth = ul_add64_sethares[p % NTRK];
#ifdef UNLEASHED_TS_SCALES_H
                float pexp = seth ? (ul_micro_period_cents(p % NTRK) * (1.0f / 1200.0f)) : 1.0f;
#else
                float pexp = 1.0f;
#endif
                ul_add512_build_full(slot512, vs->f0, (float)FS, np, sh, tilt01, odd01, st01, comb01, warp01, dec01, seth, pexp, 0);
                vs->param_hash = phash;
            }
            float bl[CTL], br[CTL];
            float dclx = vs->dc_lx, dcly = vs->dc_ly, dcrx = vs->dc_rx, dcry = vs->dc_ry;
            memset(bl, 0, n * sizeof(float));
            memset(br, 0, n * sizeof(float));
            ul_add512_render_block_spread_mod(slot512, bl, br, n, spread, pitch_mul);
            for (uint32_t i = 0u; i < n; i++) {
                float sl = fm_tanhf(bl[i] * 1.25f) * 0.85f;
                float sr = fm_tanhf(br[i] * 1.25f) * 0.85f;
                float yl = sl - dclx + 0.996f * dcly; dclx = sl; dcly = yl;
                float yr = sr - dcrx + 0.996f * dcry; dcrx = sr; dcry = yr;
                out_l[i] += yl * gain_cur;
                out_r[i] += yr * gain_cur;
                gain_cur += gain_step;
            }
            vs->dc_lx = fm_flush(dclx);
            vs->dc_ly = fm_flush(dcly);
            vs->dc_rx = fm_flush(dcrx);
            vs->dc_ry = fm_flush(dcry);
            return;
        }
    }

    fl_f32x4_t vpm = fl_vsplat4(pitch_mul);
    fl_f32x4_t vpan_l = fl_vloadu4((const float[4]){0.5f + 0.45f * spread, 0.5f - 0.45f * spread, 0.5f + 0.35f * spread, 0.5f - 0.35f * spread});
    fl_f32x4_t vpan_r = fl_vloadu4((const float[4]){0.5f - 0.45f * spread, 0.5f + 0.45f * spread, 0.5f - 0.35f * spread, 0.5f + 0.35f * spread});

    /* Block-rate live parameter update (TILT/ODD-EVN/COMB/SHAPE/STRETCH/WARP/DECAY) with smooth slew */
    if (phash != vs->param_hash && vs->f0 > 1.0f) {
        float prev_amp[ADD64_PARTIALS];
        uint32_t kk;
        for (kk = 0u; kk < ADD64_PARTIALS; kk++) prev_amp[kk] = vs->amp[kk];
        add64_build_partials(vs, t, vs->f0);
        for (kk = 0u; kk < ADD64_PARTIALS; kk++)
            vs->amp[kk] = prev_amp[kk] + 0.35f * (vs->amp[kk] - prev_amp[kk]);
        vs->param_hash = phash;
    }

    /* Per-voice DC blocker state (no cross-voice bleed) */
    float dclx = vs->dc_lx, dcly = vs->dc_ly, dcrx = vs->dc_rx, dcry = vs->dc_ry;
    uint32_t i, k;
    for (i = 0u; i < n; i++) {
        fl_f32x4_t acc_l = fl_vsplat4(0.0f);
        fl_f32x4_t acc_r = fl_vsplat4(0.0f);
        for (k = 0u; k < ADD64_PARTIALS; k += 4u) {
            fl_f32x4_t vph  = fl_vloadu4(&vs->ph[k]);
            fl_f32x4_t vinc = fl_vmul4(fl_vloadu4(&vs->inc[k]), vpm);
            fl_f32x4_t vamp = fl_vloadu4(&vs->amp[k]);
            fl_f32x4_t venv = fl_vloadu4(&vs->dec_env[k]);
            fl_f32x4_t vdec = fl_vloadu4(&vs->dec[k]);

            vph = fl_vwrap01_4(fl_vadd4(vph, vinc));
            fl_f32x4_t s = fl_vmul4(fl_vsin_turns4(vph), fl_vmul4(vamp, venv));
            acc_l = fl_vfma4(s, vpan_l, acc_l);
            acc_r = fl_vfma4(s, vpan_r, acc_r);
            venv = fl_vmul4(venv, vdec);

            fl_vstoreu4(&vs->ph[k], vph);
            fl_vstoreu4(&vs->dec_env[k], venv);
        }
        float sl = fm_tanhf(fl_vhsum4(acc_l) * 1.25f) * 0.85f;
        float sr = fm_tanhf(fl_vhsum4(acc_r) * 1.25f) * 0.85f;
        /* Lightweight DC guard */
        float yl = sl - dclx + 0.996f * dcly; dclx = sl; dcly = yl;
        float yr = sr - dcrx + 0.996f * dcry; dcrx = sr; dcry = yr;
        out_l[i] += yl * gain_cur;
        out_r[i] += yr * gain_cur;
        gain_cur += gain_step;
    }
    vs->dc_lx = fm_flush(dclx);
    vs->dc_ly = fm_flush(dcly);
    vs->dc_rx = fm_flush(dcrx);
    vs->dc_ry = fm_flush(dcry);
}

static void add64_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    float fl[CTL], fr[CTL];
    uint32_t i;
    if (!out || n == 0u || n > CTL) return;
    memset(fl, 0, n * sizeof(float));
    memset(fr, 0, n * sizeof(float));
    additive64_render_f32(t, v, fl, fr, n, m);
    for (i = 0u; i < n; i++) {
        float mf = 0.5f * (fl[i] + fr[i]) * 32768.0f;
        out[i] += clamp((int32_t)mf, -32767, 32767);
    }
}

/* 28 ALL-CAPS English Factory Presets (24..27 v5.32 Xenharmonic + Sethares Lock) */
static const preset_t ADD64_PRESETS[ADD64_N_PRESETS] = {
    /* SHAPE, TILT, ODD/EVN, STRETCH, COMB, WARP, DECAY, SPREAD | {A,D,S,R}, fenv, mono, FX, PAT */
    { "HARMONIC GRAND",   { 0, 74, 52, 12,  0, 64, 52, 48 }, {  2, 86,  64, 56 }, 18, 0, FX(0, 16, 22, 54), PAT(3) },
    { "GLASS PRISM 64",   { 5, 96, 60, 28, 36, 72, 44, 92 }, {  4, 90,  48, 72 }, 16, 0, FX(0, 28, 34, 78), PAT(7) },
    { "CHURCH ORGAN 64",  { 2, 70, 50,  0,  0, 64,  6, 64 }, {  8, 84, 124, 42 }, 12, 0, FX(0, 32, 20, 82), PAT(5) },
    { "CYBER CHIME",      { 7,104, 72, 42, 22, 78, 38, 96 }, {  0, 88,  24, 76 }, 18, 0, FX(0, 26, 36, 78), PAT(7) },
    { "SPECTRAL CHOIR",   { 4, 82, 48,  6, 18, 64, 14, 86 }, { 34, 96, 118, 82 }, 16, 0, FX(0, 38, 30, 84), PAT(5) },
    { "SILK STRINGS",     { 0, 66, 46,  4,  0, 68, 12, 98 }, { 42, 96, 120, 84 }, 14, 0, FX(0, 42, 28, 80), PAT(5) },
    { "CRYSTAL BELL",     { 3, 98, 66, 54, 12, 74, 46, 88 }, {  0, 92,  20, 80 }, 16, 0, FX(0, 28, 38, 82), PAT(7) },
    { "METALLIC GONG",    { 6, 88, 58, 78, 42, 86, 62, 94 }, {  2, 98,  18, 92 }, 18, 0, FX(2, 24, 34, 88), PAT(5) },
    { "WARM SAW STACK",   { 0, 68, 50,  8,  0, 64, 24, 78 }, {  8, 88, 112, 48 }, 20, 0, FX(2, 30, 22, 56), PAT(4) },
    { "HOLLOW SQUARE",    { 1, 72, 16,  0,  0, 64, 26, 62 }, {  4, 84, 108, 42 }, 22, 0, FX(0, 24, 24, 52), PAT(4) },
    { "SOLAR PAD 64",     { 5, 84, 54, 16, 48, 70, 16,104 }, { 44, 98, 122, 88 }, 16, 0, FX(0, 40, 36, 88), PAT(5) },
    { "ICE SHIMMER",      { 7,112, 78, 36, 28, 66, 30,112 }, { 16, 94,  92, 86 }, 14, 0, FX(0, 36, 40, 90), PAT(7) },
    { "SUB HARMONIC BASS",{ 0, 48, 38,  0,  0, 64, 44, 24 }, {  0, 76, 104, 28 }, 28, 1, FX(6, 10,  0, 20), PAT(2) },
    { "PLUCKED HARP 64",  { 0, 88, 60, 10, 16, 64, 68, 74 }, {  0, 82,  26, 58 }, 20, 0, FX(0, 20, 32, 68), PAT(3) },
    { "FORMANT VOWEL",    { 4, 86, 52,  2, 24, 60, 20, 68 }, { 14, 88, 114, 54 }, 22, 0, FX(0, 26, 26, 64), PAT(4) },
    { "BRONZE CARILLON",  { 3, 94, 44, 62, 18, 76, 54, 84 }, {  0, 94,  18, 86 }, 18, 0, FX(0, 24, 34, 84), PAT(7) },
    { "QUANTUM DRONE",    { 6, 78, 64, 46, 64, 82,  8,108 }, { 48, 98, 124, 92 }, 14, 0, FX(0, 38, 42, 90), PAT(5) },
    { "ELECTRIC HARPSI",  { 1, 92, 68, 14, 32, 64, 58, 56 }, {  0, 80,  34, 42 }, 22, 0, FX(0, 18, 22, 48), PAT(6) },
    { "CELLO BOW 64",     { 0, 60, 42,  6, 10, 64, 18, 58 }, { 32, 92, 118, 66 }, 18, 0, FX(0, 24, 22, 68), PAT(5) },
    { "NEBULA SWEEP",     { 5, 90, 56, 22, 74, 74, 22,110 }, { 28, 94, 114, 80 }, 18, 0, FX(0, 36, 38, 84), PAT(5) },
    { "STRETCH MARIMBA",  { 7, 82, 28, 38,  8, 64, 54, 52 }, {  0, 78,  42, 40 }, 22, 0, FX(0, 16, 24, 48), PAT(6) },
    { "COMB RESO LEAD",   { 0, 94, 58,  8, 86, 64, 32, 62 }, {  2, 84, 110, 38 }, 24, 1, FX(4, 22, 28, 50), PAT(4) },
    { "PURE SINE ORGAN",  { 2, 56, 34,  0,  0, 64,  4, 44 }, {  6, 82, 122, 36 }, 10, 0, FX(0, 22, 16, 60), PAT(5) },
    { "COSMIC CATHEDRAL", { 3, 90, 52, 28, 52, 72, 16,118 }, { 42, 98, 124, 92 }, 16, 0, FX(0, 44, 44, 94), PAT(5) },
    /* 24..27: v5.32 Xenharmonic & Sethares Timbre-Scale Coupling (+4) */
    { "BOHLEN TRITAVE",   { 1, 78, 10,  4, 18, 64, 22, 84 }, {  6, 88, 112, 54 }, 16, 0, FX(0, 26, 30, 74), PAT(5) },
    { "SETHARES GLASS",   { 5, 98, 58, 18, 32, 70, 38,104 }, {  8, 92,  76, 78 }, 16, 0, FX(0, 32, 36, 82), PAT(7) },
    { "JI PURE ORGAN",    { 2, 66, 46,  0,  0, 64,  4, 62 }, {  6, 84, 124, 40 }, 12, 0, FX(0, 24, 18, 64), PAT(5) },
    { "CARLOS ALPHA BELL",{ 3,102, 64, 34, 24, 72, 46, 98 }, {  0, 92,  26, 82 }, 16, 0, FX(0, 30, 38, 84), PAT(7) },
    /* 28..30: v5.33 Physical Inharmonic Spectral Laws (+3) */
    { "CARILLON MINOR 3RD",{ 3, 96, 54,116, 14, 64, 58, 92 }, {  0, 96,  22, 88 }, 16, 0, FX(0, 28, 36, 86), PAT(7) },
    { "GAMELAN OMBAK 64",  { 7, 90, 62,108, 22, 66, 48,108 }, {  0, 94,  34, 82 }, 16, 0, FX(0, 32, 34, 82), PAT(7) },
    { "BESSEL MEMBRANE 64",{ 6, 84, 56,112, 18, 62, 66, 86 }, {  0, 92,  20, 74 }, 18, 0, FX(2, 20, 26, 72), PAT(12) },
};

static const engine_t ENG_ADDITIVE64 = {
    .name       = "ADDITIVE-64",
    .page_title = { "ADDITIVE-64", "SPECTRUM" },
    .edit = {
        { "SHAPE",   F_ENUM, 0,   7,  0, N_ADD64_SHAPE, 0 },
        { "TILT",    F_PCT,  0, 127, 74, 0,             0 },
        { "ODD/EVN", F_PCT,  0, 127, 52, 0,             0 },
        { "STRETCH", F_PCT,  0, 127, 12, 0,             0 },
        { "COMB",    F_PCT,  0, 127,  0, 0,             0 },
        { "WARP",    F_PCT,  0, 127, 64, 0,             0 },
        { "DECAY",   F_PCT,  0, 127, 52, 0,             0 },
        { "SPREAD",  F_PCT,  0, 127, 48, 0,             0 },
    },
    .presets  = ADD64_PRESETS,
    .npresets = NELEM(ADD64_PRESETS),
    .knob     = { P_E1, P_E3, P_E4, P_E7 },
    .poly     = ADD64_POLY,
    .mem      = (uint16_t)sizeof(add64_mem_t),
    .keep     = 0u,
    .note_on  = add64_note_on,
    .render   = add64_render,
};

#endif /* UNLEASHED_ENG_ADDITIVE64_C */
