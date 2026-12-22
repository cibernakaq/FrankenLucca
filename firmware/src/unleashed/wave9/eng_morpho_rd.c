/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * #96 MORPHO-RD (ENG_MORPHO_RD, ENGI_MORPHO_RD = 96u) — v5.30 (2D Morphogenesis)
 * True 2D Toroidal Reaction-Diffusion + Excitable Media + Cellular Automata +
 * Band-Limited Fast Walsh-Hadamard (True Sequency Order) Continuous Morphing:
 *   - 8x8 toroidal PDE grid (Gray-Scott & FitzHugh-Nagumo) with 5-point Laplacian
 *     and continuous micro-excitation so patterns evolve organically and never freeze.
 *   - Continuous 2D rotating bilinear pickup head (90 deg quadrature stereo R)
 *     sweeping the morphogenetic surface across 0.5..12 s even on held chords.
 *   - Wolfram 1D/toroidal CA (Rules 30, 90, 110, 150) with 3-tap spatial smoothing
 *     so harsh step noise is eliminated while preserving cellular evolution.
 *   - True Walsh-Sequency ordering (Gray decode of 6-bit bit-reversed index) +
 *     dynamic f0-aware anti-aliasing cutoff (zero Nyquist squeal/hiss).
 *   - Double-buffered per-sample wavetable crossfade (35..650 ms musical periods).
 *   - Zero heap, zero libm/Android/Win headers, native stereo float32 via ENG_RENDER_F32. */
#ifndef UNLEASHED_ENG_MORPHO_RD_C
#define UNLEASHED_ENG_MORPHO_RD_C

#include "../ul_dsp_compat.h"
#include "../../fl_simd.h"

#ifndef ENGI_MORPHO_RD
#define ENGI_MORPHO_RD 96u
#endif

#define MRD_POLY      8u
#define MRD_N         64u
#define MRD_DIM       8u
#define MRD_MASK      (MRD_N - 1u)
#define MRD_DMASK     (MRD_DIM - 1u)
#define MRD_N_MODE    6u
#define MRD_N_PRESETS 34u

static const char *const N_MRD_MODE[] = {
    "GRAY-SC", "FITZHUG", "CA R30", "CA R90", "CA R110", "CA R150", 0
};

/* True Walsh-Sequency index for natural (Sylvester) FWHT bin k:
 * Sequency = number of sign-changes across 64 samples (0 = DC, 1 = fundamental, ..., 63 = Nyquist). */
static const uint8_t MRD_SEQ[MRD_N] = {
     0, 63, 31, 32, 15, 48, 16, 47,
     7, 56, 24, 39,  8, 55, 23, 40,
     3, 60, 28, 35, 12, 51, 19, 44,
     4, 59, 27, 36, 11, 52, 20, 43,
     1, 62, 30, 33, 14, 49, 17, 46,
     6, 57, 25, 38,  9, 54, 22, 41,
     2, 61, 29, 34, 13, 50, 18, 45,
     5, 58, 26, 37, 10, 53, 21, 42
};

typedef struct {
    float    u[MRD_N];
    float    v[MRD_N];
    float    wt_prev_l[MRD_N];
    float    wt_prev_r[MRD_N];
    float    wt_next_l[MRD_N];
    float    wt_next_r[MRD_N];
    uint64_t ca_bits;
    float    scan_ang;
    float    xfade;
    float    ph;
    float    dc_lx, dc_ly, dc_rx, dc_ry;
    float    lp_l, lp_r;
    float    f0;
    float    vel_g;
    uint32_t evo_step;
    uint32_t div;
    uint32_t period;
    uint8_t  active;
} mrd_voice_t;

typedef struct {
    mrd_voice_t v[MRD_POLY];
} mrd_mem_t;

ENG_MEM_FITS("MORPHO-RD", sizeof(mrd_mem_t));
_Static_assert(sizeof(mrd_mem_t) <= 34816u, "MORPHO-RD state over ENG_MEM_PART");

/* v5.31 MORPHO-RD Impact & Oscillating A<->B Trajectory config (in static BSS, keeps mrd_mem_t small) */
typedef struct {
    uint8_t impact;      /* 0..127, def 88: depth of PDE contrast, orbit radius & harmonic sweep */
    uint8_t traj;        /* 0=EVOLVE, 1=PING-PONG A<->B, 2=SINE A<->B, 3=MANUAL A<->B */
    uint8_t manual_pos;  /* 0..127, def 64 */
    uint8_t inited;
} ul_mrd_cfg_t;

static ul_mrd_cfg_t ul_mrd_cfg[NTRK];

static inline void ul_mrd_ensure_init(uint32_t ti)
{
    ti %= NTRK;
    if (!ul_mrd_cfg[ti].inited) {
        ul_mrd_cfg[ti].impact = 88u;
        ul_mrd_cfg[ti].traj = 0u;
        ul_mrd_cfg[ti].manual_pos = 64u;
        ul_mrd_cfg[ti].inited = 1u;
    }
}

typedef struct {
    float wt_a_l[MRD_N];
    float wt_a_r[MRD_N];
    float wt_b_l[MRD_N];
    float wt_b_r[MRD_N];
    float osc_ph;
    float cur_pos;
} mrd_ab_t;

static mrd_ab_t mrd_ab[NPART][MRD_POLY];

/* Fast Walsh-Hadamard Transform (in-place, 64 points, unitary) */
static void mrd_fwht64(float *x)
{
    uint32_t step, i, j;
    for (step = 1u; step < MRD_N; step <<= 1) {
        for (i = 0u; i < MRD_N; i += (step << 1)) {
            for (j = 0u; j < step; j++) {
                float a = x[i + j], b = x[i + j + step];
                x[i + j] = a + b;
                x[i + j + step] = a - b;
            }
        }
    }
    const float inv = 0.125f;
    for (i = 0u; i < MRD_N; i++) x[i] *= inv;
}

/* Bilinear sample on 8x8 toroidal grid [0..8) x [0..8) */
static inline float mrd_bilerp8(const float *g, float fx, float fy)
{
    fx -= (float)(int32_t)fx; if (fx < 0.0f) fx += 1.0f;
    fy -= (float)(int32_t)fy; if (fy < 0.0f) fy += 1.0f;
    float gx = fx * (float)MRD_DIM;
    float gy = fy * (float)MRD_DIM;
    uint32_t x0 = (uint32_t)gx & MRD_DMASK;
    uint32_t y0 = (uint32_t)gy & MRD_DMASK;
    uint32_t x1 = (x0 + 1u) & MRD_DMASK;
    uint32_t y1 = (y0 + 1u) & MRD_DMASK;
    float tx = gx - (float)(int32_t)gx;
    float ty = gy - (float)(int32_t)gy;
    float v00 = g[(y0 << 3) | x0];
    float v10 = g[(y0 << 3) | x1];
    float v01 = g[(y1 << 3) | x0];
    float v11 = g[(y1 << 3) | x1];
    float a = v00 + tx * (v10 - v00);
    float b = v01 + tx * (v11 - v01);
    return a + ty * (b - a);
}

/* Update 2D PDE / CA state + project via rotating orbital pickup & true-sequency band-limited FWHT */
static void mrd_evolve_next(mrd_voice_t *vs, uint32_t mode, float feed01, float kill01, float walsh01, float tilt01, float imp01, float f0, int advance_pde)
{
    float tmp_u[MRD_N], tmp_v[MRD_N];
    uint32_t i, x, y;

    if (advance_pde) {
        vs->evo_step++;
        if (mode == 0u) {
            /* 2D Toroidal Gray-Scott with active mitosis/traveling-wave stimulus */
            float F = 0.024f + 0.038f * feed01;
            float K = 0.048f + 0.017f * kill01;
            uint32_t sx = (vs->evo_step * 3u + 1u) & MRD_DMASK;
            uint32_t sy = (vs->evo_step * 5u + 2u) & MRD_DMASK;
            float pulse = (0.14f + 0.16f * feed01) * (0.55f + 1.15f * imp01);
            for (y = 0u; y < MRD_DIM; y++) {
                uint32_t ym = (y - 1u) & MRD_DMASK;
                uint32_t yp = (y + 1u) & MRD_DMASK;
                for (x = 0u; x < MRD_DIM; x++) {
                    uint32_t xm = (x - 1u) & MRD_DMASK;
                    uint32_t xp = (x + 1u) & MRD_DMASK;
                    uint32_t idx = (y << 3) | x;
                    float u = vs->u[idx], v = vs->v[idx];
                    float lap_u = 0.25f * (vs->u[(y << 3) | xm] + vs->u[(y << 3) | xp] +
                                           vs->u[(ym << 3) | x] + vs->u[(yp << 3) | x]) - u;
                    float lap_v = 0.25f * (vs->v[(y << 3) | xm] + vs->v[(y << 3) | xp] +
                                           vs->v[(ym << 3) | x] + vs->v[(yp << 3) | x]) - v;
                    float uvv = u * v * v;
                    float nu = u + 0.65f * (0.22f * lap_u - uvv + F * (1.0f - u));
                    float nv = v + 0.65f * (0.11f * lap_v + uvv - (F + K) * v);
                    /* 3x3 traveling stimulus prevents Turing freeze on long pads */
                    int dx = (int)x - (int)sx; if (dx > 4) dx -= 8; if (dx < -4) dx += 8;
                    int dy = (int)y - (int)sy; if (dy > 4) dy -= 8; if (dy < -4) dy += 8;
                    int manh = (dx < 0 ? -dx : dx) + (dy < 0 ? -dy : dy);
                    if (manh == 0) {
                        nu -= pulse * 0.45f;
                        nv += pulse;
                    } else if (manh == 1) {
                        nu -= pulse * 0.22f;
                        nv += pulse * 0.50f;
                    }
                    tmp_u[idx] = fm_clampf(nu, 0.02f, 1.0f);
                    tmp_v[idx] = fm_clampf(nv, 0.00f, 1.0f);
                }
            }
            memcpy(vs->u, tmp_u, sizeof(tmp_u));
            memcpy(vs->v, tmp_v, sizeof(tmp_v));
        } else if (mode == 1u) {
            /* 2D Toroidal FitzHugh-Nagumo excitable media with traveling spiral stimulus */
            float a_fh = 0.14f + 0.22f * feed01;
            float b_fh = 0.09f + 0.16f * kill01;
            float ang = (float)vs->evo_step * 0.37f;
            float stim_x = 0.5f + 0.35f * fm_cosf(ang);
            float stim_y = 0.5f + 0.35f * fm_sinf(ang);
            uint32_t sx = ((uint32_t)(stim_x * 8.0f)) & MRD_DMASK;
            uint32_t sy = ((uint32_t)(stim_y * 8.0f)) & MRD_DMASK;
            for (y = 0u; y < MRD_DIM; y++) {
                uint32_t ym = (y - 1u) & MRD_DMASK;
                uint32_t yp = (y + 1u) & MRD_DMASK;
                for (x = 0u; x < MRD_DIM; x++) {
                    uint32_t xm = (x - 1u) & MRD_DMASK;
                    uint32_t xp = (x + 1u) & MRD_DMASK;
                    uint32_t idx = (y << 3) | x;
                    float u = vs->u[idx], v = vs->v[idx];
                    float lap = 0.25f * (vs->u[(y << 3) | xm] + vs->u[(y << 3) | xp] +
                                         vs->u[(ym << 3) | x] + vs->u[(yp << 3) | x]) - u;
                    float stim = (x == sx && y == sy) ? (0.28f + 0.22f * feed01) : 0.0f;
                    tmp_u[idx] = fm_clampf(u + 0.16f * (u - (u * u * u) * (1.0f / 3.0f) - v + 0.55f * lap + a_fh + stim), -2.0f, 2.0f);
                    tmp_v[idx] = fm_clampf(v + 0.045f * (u + b_fh - 0.78f * v), -2.0f, 2.0f);
                }
            }
            memcpy(vs->u, tmp_u, sizeof(tmp_u));
            memcpy(vs->v, tmp_v, sizeof(tmp_v));
        } else {
            /* v5.38 Wolfram CA (Rules 30, 90, 110, 150): wire FEED (mutation/density/XOR) + crisp binary cellular texture */
            static const uint8_t RULES[4] = { 30u, 90u, 110u, 150u };
            uint8_t rule = RULES[(mode - 2u) & 3u];
            uint32_t xor_steps = 1u + (uint32_t)(feed01 * 3.0f);
            uint64_t cur = vs->ca_bits, nxt = 0u;
            uint32_t st;
            for (st = 0u; st < xor_steps; st++) {
                nxt = 0u;
                for (i = 0u; i < MRD_N; i++) {
                    uint32_t l = (uint32_t)((cur >> ((i + 1u) & MRD_MASK)) & 1u);
                    uint32_t c = (uint32_t)((cur >> i) & 1u);
                    uint32_t r = (uint32_t)((cur >> ((i - 1u) & MRD_MASK)) & 1u);
                    if ((rule >> ((l << 2) | (c << 1) | r)) & 1u) nxt |= (1ULL << i);
                }
                if (feed01 > 0.62f && (st == 0u)) {
                    /* Deterministic bit-flip mutation driven by FEED */
                    nxt ^= (0x0101010101010101ULL << ((vs->evo_step + (mode & 3u)) & 7u));
                }
                if (nxt == 0ULL || nxt == ~0ULL) nxt = 0x0104021080401001ULL ^ ((uint64_t)vs->evo_step * 0x517CC1B727220A95ULL);
                cur = nxt;
            }
            vs->ca_bits = nxt;
            /* Lighter blend preserves unmistakable stepped cellular character (bandlimited later by FWHT) */
            float ca_blend = 0.52f + 0.42f * (1.0f - kill01);
            for (i = 0u; i < MRD_N; i++) {
                float bit = ((nxt >> i) & 1u) ? 1.0f : -1.0f;
                vs->u[i] = vs->u[i] + ca_blend * (bit - vs->u[i]);
                float bit_r = ((nxt >> ((i + 13u + (mode << 2)) & MRD_MASK)) & 1u) ? 1.0f : -1.0f;
                vs->v[i] = vs->v[i] + ca_blend * (bit_r - vs->v[i]);
            }
        }
    }

    /* Continuous rotating 2D orbital pickup head on 8x8 torus (90 deg quadrature for stereo R) */
    float ca = fm_cosf(vs->scan_ang);
    float sa = fm_sinf(vs->scan_ang);
    float rad = (0.20f + 0.14f * feed01) * (0.55f + 0.95f * imp01) + 0.09f * imp01 * fm_sinf(vs->scan_ang * 0.5f);
    float cx = 0.5f + (0.08f + 0.16f * imp01) * fm_cosf(vs->scan_ang * 0.618f);
    float cy = 0.5f + (0.08f + 0.16f * imp01) * fm_sinf(vs->scan_ang * 0.414f);
    float wl[MRD_N], wr[MRD_N];
    float ml = 0.0f, mr = 0.0f;
    for (i = 0u; i < MRD_N; i++) {
        float t = (float)i * (1.0f / (float)MRD_N);
        float px = cx + rad * fm_cosf(FM_TWO_PI * t + vs->scan_ang);
        float py = cy + rad * fm_sinf(FM_TWO_PI * t + vs->scan_ang);
        float u_s, v_s;
        if (mode <= 1u) {
            u_s = mrd_bilerp8(vs->u, px, py) - (mode == 0u ? 0.5f : 0.0f);
            v_s = mrd_bilerp8(vs->v, px + 0.25f * ca, py + 0.25f * sa);
            if (mode == 0u) v_s = (v_s - 0.18f) * 2.4f;
        } else {
            /* Smooth circular phase-shifted read for CA modes so every morph sweeps harmonically */
            float fp = (float)i + (vs->scan_ang * (float)MRD_N / FM_TWO_PI);
            uint32_t i0 = ((uint32_t)(fp + 1024.0f)) & MRD_MASK;
            uint32_t i1 = (i0 + 1u) & MRD_MASK;
            float fr = fp - (float)(int32_t)fp; if (fr < 0.0f) fr += 1.0f;
            u_s = vs->u[i0] + fr * (vs->u[i1] - vs->u[i0]);
            v_s = vs->v[i0] + fr * (vs->v[i1] - vs->v[i0]);
        }
    /* Inverse fundamental scaling: preserve crisp binary CA texture without burying it under a sine wave */
        float fund = fm_sin_turns(t);
        float fund_w = (mode >= 2u) ? (0.14f * (1.0f - 0.85f * imp01)) : (0.36f * (1.0f - 0.82f * imp01) * (1.0f - 0.30f * walsh01));
        float morph_mix = (mode >= 2u) ? (0.82f + 0.40f * imp01) : (0.62f + 0.48f * imp01 + 0.22f * walsh01);
        wl[i] = u_s * morph_mix + fund * fund_w;
        wr[i] = v_s * morph_mix + fm_sin_turns(t + 0.08f) * fund_w;
        ml += wl[i]; mr += wr[i];
    }
    ml *= (1.0f / (float)MRD_N);
    mr *= (1.0f / (float)MRD_N);
    for (i = 0u; i < MRD_N; i++) { wl[i] -= ml; wr[i] -= mr; }

    /* True Walsh-Sequency shaping + dynamic f0-aware anti-aliasing cutoff */
    float fl[MRD_N], fr[MRD_N];
    memcpy(fl, wl, sizeof(wl));
    memcpy(fr, wr, sizeof(wr));
    mrd_fwht64(fl);
    mrd_fwht64(fr);

    float safe_f0 = (f0 > 24.0f) ? f0 : 220.0f;
    int32_t max_seq = (int32_t)(0.42f * (float)FS / safe_f0);
    if (max_seq < 4) max_seq = 4;
    if (max_seq > (mode >= 2u ? 48 : 34)) max_seq = (mode >= 2u ? 48 : 34);
    float roll = 0.14f + (1.0f - tilt01) * 0.55f;
    uint32_t ca_pop = 0u;
    if (mode == 4u) {
        uint64_t cb = vs->ca_bits;
        while (cb) { ca_pop += (uint32_t)(cb & 1u); cb >>= 1; }
    }
    float f_seq_r110 = 2.0f + (float)((ca_pop + vs->evo_step) % 14u);
    for (i = 0u; i < MRD_N; i++) {
        uint32_t seq = MRD_SEQ[i];
        float att = 0.0f;
        if (seq == 0u) {
            att = 0.0f;
        } else if ((int32_t)seq <= max_seq) {
            float soft_edge = ((int32_t)seq > max_seq - 4) ? ((float)(max_seq - (int32_t)seq + 1) * 0.25f) : 1.0f;
            float base_att = soft_edge / (1.0f + roll * (float)(seq - 1u));
            if (mode == 2u) {
                /* CA R30: gritty broadband chaotic comb (gentle rolloff, bit-density contrast) */
                float comb = (seq & 1u) ? 1.15f : 0.72f;
                att = base_att * comb;
            } else if (mode == 3u) {
                /* CA R90: Sierpinski odd/dyadic fractal emphasis (hollow clarinet/organ timbre) */
                int is_pow2 = (seq & (seq - 1u)) == 0u;
                float mask = ((seq & 1u) || is_pow2) ? 1.35f : 0.22f;
                att = base_att * mask;
            } else if (mode == 4u) {
                /* CA R110: glider-tracked resonant formant window over sequency */
                float d = (float)seq - f_seq_r110;
                float form = fm_expf(-0.08f * d * d);
                att = soft_edge * (0.28f / (1.0f + roll * (float)(seq - 1u)) + 1.25f * form);
            } else if (mode == 5u) {
                /* CA R150: tri-parity metallic harmonic emphasis (crystalline/bell clusters) */
                float tri = ((seq % 3u) == 0u || (seq >= 6u && seq <= 24u && (seq & 1u))) ? 1.45f : 0.30f;
                att = soft_edge * tri / (1.0f + 0.08f * (float)(seq - 1u));
            } else {
                att = base_att;
            }
        }
        fl[i] *= att;
        fr[i] *= att;
    }
    mrd_fwht64(fl);
    mrd_fwht64(fr);

    /* v5.39: ensure rule-specific Walsh-sequency signature dominates CA modes */
    float w_amt = fm_clampf((mode >= 2u ? 0.72f : 0.45f) + (mode >= 2u ? 0.28f : 0.45f) * walsh01, 0.45f, 1.0f);
    for (i = 0u; i < MRD_N; i++) {
        wl[i] = wl[i] * (1.0f - w_amt) + fl[i] * w_amt;
        wr[i] = wr[i] * (1.0f - w_amt) + fr[i] * w_amt;
    }

    float e = 0.0f;
    for (i = 0u; i < MRD_N; i++) e += wl[i] * wl[i] + wr[i] * wr[i];
    float norm = (e > 1e-4f) ? fm_clampf(3.0f / fm_sqrtf(e), 0.20f, 3.0f) : 1.0f;
    for (i = 0u; i < MRD_N; i++) {
        vs->wt_next_l[i] = wl[i] * norm;
        vs->wt_next_r[i] = wr[i] * norm;
    }
}

static void mrd_note_on(track_t *t, voice_t *v)
{
    uint32_t p = (uint32_t)(t - trk);
    uint32_t vi = (uint32_t)(v - t->v) % MRD_POLY;
    if (p >= NPART) return;
    mrd_mem_t *mem = (mrd_mem_t *)ENG_MEM(p);
    mrd_voice_t *vs = &mem->v[vi];
    mrd_ab_t *ab = &mrd_ab[p][vi];
    ul_mrd_ensure_init(p);
    uint32_t mode  = (uint32_t)clamp(t->p[P_E0], 0, (int32_t)(MRD_N_MODE - 1u));
    float feed01   = (float)clamp(t->p[P_E1], 0, 127) * (1.0f / 127.0f);
    float kill01   = (float)clamp(t->p[P_E2], 0, 127) * (1.0f / 127.0f);
    float rate01   = (float)clamp(t->p[P_E3], 0, 127) * (1.0f / 127.0f);
    float walsh01  = (float)clamp(t->p[P_E4], 0, 127) * (1.0f / 127.0f);
    float tilt01   = (float)clamp(t->p[P_E5], 0, 127) * (1.0f / 127.0f);
    float imp01    = (float)ul_mrd_cfg[p].impact * (1.0f / 127.0f);
    uint32_t x, y;

    vs->f0 = 440.0f * fm_exp2f(((float)v->note - 69.0f) * (1.0f / 12.0f));
    vs->vel_g = 0.30f + 0.70f * ((float)(v->vel ? v->vel : 100u) * (1.0f / 127.0f));
    vs->scan_ang = (float)(v->note % 12u) * (FM_TWO_PI / 12.0f);
    vs->evo_step = 0u;
    vs->div = 0u;
    vs->xfade = 0.0f;
    /* Musical evolution period: 48..420 blocks (~35 ms .. 305 ms) with continuous sample crossfade */
    vs->period = 56u + (uint32_t)((1.0f - rate01) * 320.0f);

    /* Seed 2D asymmetric Turing / spiral initial states */
    for (y = 0u; y < MRD_DIM; y++) {
        for (x = 0u; x < MRD_DIM; x++) {
            uint32_t idx = (y << 3) | x;
            float fx = (float)x * 0.125f;
            float fy = (float)y * 0.125f;
            if (mode == 0u) {
                float dx = fx - 0.5f, dy = fy - 0.5f;
                int spot = (dx * dx + dy * dy < 0.06f) || ((x == 1u || x == 2u) && (y == 6u || y == 5u));
                vs->u[idx] = fm_clampf(0.58f + 0.28f * fm_sin_turns(fx) * fm_cosf(FM_TWO_PI * fy) + (spot ? -0.22f : 0.0f), 0.12f, 0.96f);
                vs->v[idx] = fm_clampf(0.22f + 0.16f * fm_cosf(FM_TWO_PI * (fx + fy)) + (spot ? 0.18f : 0.0f), 0.02f, 0.72f);
            } else if (mode == 1u) {
                /* Spiral-wave asymmetric initial condition */
                vs->u[idx] = fm_sin_turns(fx) * 0.8f + fm_cosf(FM_TWO_PI * fy) * 0.5f;
                vs->v[idx] = fm_sin_turns(fy + 0.25f) * 0.6f;
            } else {
                vs->u[idx] = fm_sin_turns((float)idx * (1.0f / 64.0f)) * 0.5f;
                vs->v[idx] = fm_sin_turns((float)idx * (1.0f / 64.0f) + 0.25f) * 0.5f;
            }
        }
    }
    /* v5.39: Wolfram-authentic rule-specific seeds so R30/R90/R110/R150 never collapse identically */
    if (mode == 2u) {
        vs->ca_bits = (1ULL << 32) | ((uint64_t)(v->note & 3u) << 31);          /* CA R30: chaotic single-bit seed */
    } else if (mode == 3u) {
        vs->ca_bits = (1ULL << 32) | 1ULL;                                       /* CA R90: Sierpinski fractal seed */
    } else if (mode == 4u) {
        vs->ca_bits = 0x0000007C0000001FULL;                                     /* CA R110: sparse glider seed */
    } else if (mode == 5u) {
        vs->ca_bits = 0x0020000800020000ULL;                                     /* CA R150: tri-symmetric parity seed */
    } else {
        vs->ca_bits = 0x00183C2418084281ULL ^ ((uint64_t)v->note * 0x9E3779B97F4A7C15ULL);
    }
    /* Snapshot endpoint A (rule-authentic baseline state) */
    for (x = 0u; x < 3u; x++) mrd_evolve_next(vs, mode, feed01, kill01, walsh01, fm_clampf(tilt01 * 0.70f, 0.0f, 1.0f), imp01, vs->f0, 1);
    float u_a[MRD_N], v_a[MRD_N];
    uint64_t ca_a = vs->ca_bits;
    uint32_t evo_a = vs->evo_step;
    float ang_a = vs->scan_ang;
    memcpy(u_a, vs->u, sizeof(u_a));
    memcpy(v_a, vs->v, sizeof(v_a));
    memcpy(vs->wt_prev_l, vs->wt_next_l, sizeof(vs->wt_prev_l));
    memcpy(vs->wt_prev_r, vs->wt_next_r, sizeof(vs->wt_prev_r));
    memcpy(ab->wt_a_l, vs->wt_next_l, sizeof(ab->wt_a_l));
    memcpy(ab->wt_a_r, vs->wt_next_r, sizeof(ab->wt_a_r));
    /* Compute endpoint B (scaled with IMPACT), then restore endpoint A so EVOLVE never starts polluted */
    vs->scan_ang += FM_PI * (0.25f + 1.05f * imp01);
    uint32_t b_steps = (mode >= 2u) ? (2u + (uint32_t)(imp01 * 6.0f)) : (4u + (uint32_t)(imp01 * 12.0f));
    uint32_t b_mode = (mode >= 2u && imp01 > 0.35f) ? (2u + (((mode - 2u) + 2u) & 3u)) : mode;
    for (x = 0u; x < b_steps; x++) mrd_evolve_next(vs, b_mode, fm_clampf(feed01 + 0.35f * imp01, 0.0f, 1.0f), fm_clampf(kill01 - 0.22f * imp01, 0.0f, 1.0f), fm_clampf(walsh01 + 0.25f * imp01, 0.0f, 1.0f), fm_clampf(tilt01 + 0.40f * imp01, 0.0f, 1.0f), imp01, vs->f0, 1);
    memcpy(ab->wt_b_l, vs->wt_next_l, sizeof(ab->wt_b_l));
    memcpy(ab->wt_b_r, vs->wt_next_r, sizeof(ab->wt_b_r));
    /* Restore endpoint A state cleanly so traj==0 (EVOLVE) runs purely on the preset's own rule */
    memcpy(vs->u, u_a, sizeof(u_a));
    memcpy(vs->v, v_a, sizeof(v_a));
    memcpy(vs->wt_next_l, ab->wt_a_l, sizeof(vs->wt_next_l));
    memcpy(vs->wt_next_r, ab->wt_a_r, sizeof(vs->wt_next_r));
    vs->ca_bits = ca_a;
    vs->evo_step = evo_a;
    vs->scan_ang = ang_a;
    ab->osc_ph = 0.0f;
    ab->cur_pos = (ul_mrd_cfg[p].traj == 3u) ? ((float)ul_mrd_cfg[p].manual_pos * (1.0f / 127.0f)) : 0.0f;

    vs->ph = 0.0f;
    vs->dc_lx = vs->dc_ly = vs->dc_rx = vs->dc_ry = 0.0f;
    vs->lp_l = vs->lp_r = 0.0f;
    vs->active = 1u;
}

static void morpho_rd_render_f32(track_t *t, voice_t *v, float *out_l, float *out_r, uint32_t n, const vmod_t *m)
{
    uint32_t p = (uint32_t)(t - trk);
    uint32_t vi = (uint32_t)(v - t->v) % MRD_POLY;
    if (p >= NPART || !out_l || !out_r || n == 0u || n > CTL) return;
    mrd_mem_t *mem = (mrd_mem_t *)ENG_MEM(p);
    mrd_voice_t *vs = &mem->v[vi];
    if (!vs->active) return;
    mrd_ab_t *ab = &mrd_ab[p][vi];
    ul_mrd_ensure_init(p);

    uint32_t mode  = (uint32_t)clamp(t->p[P_E0], 0, (int32_t)(MRD_N_MODE - 1u));
    float cut_mod  = m ? ((float)m->cutoff * (0.45f / (127.0f * 256.0f))) : 0.0f;
    float shp_mod  = m ? ((float)(m->shape - (64 << 8)) * (0.55f / 16384.0f)) : 0.0f;
    float feed01   = fm_clampf((float)clamp(t->p[P_E1], 0, 127) * (1.0f / 127.0f) + shp_mod * 0.5f, 0.0f, 1.0f);
    float kill01   = (float)clamp(t->p[P_E2], 0, 127) * (1.0f / 127.0f);
    float rate01   = (float)clamp(t->p[P_E3], 0, 127) * (1.0f / 127.0f);
    float walsh01  = (float)clamp(t->p[P_E4], 0, 127) * (1.0f / 127.0f);
    float tilt01   = fm_clampf((float)clamp(t->p[P_E5], 0, 127) * (1.0f / 127.0f) + cut_mod, 0.05f, 1.0f);
    float damp01   = (float)clamp(t->p[P_E6], 0, 127) * (1.0f / 127.0f);
    float spread   = (float)clamp(t->p[P_E7], 0, 127) * (1.0f / 127.0f);
    float imp01    = fm_clampf((float)ul_mrd_cfg[p].impact * (1.0f / 127.0f) + cut_mod * 0.25f, 0.0f, 1.0f);
    uint32_t traj  = ul_mrd_cfg[p].traj;

    float a0 = m ? ((float)m->amp0 * (1.0f / 32768.0f)) : 1.0f;
    float a1 = m ? ((float)m->amp1 * (1.0f / 32768.0f)) : a0;
    float da = (a1 - a0) / (float)n;
    float gain_cur = a0 * vs->vel_g;
    float gain_step = da * vs->vel_g;
    if (a0 <= 1e-6f && a1 <= 1e-6f && !v->gate) return;

    float f0 = vs->f0;
    if (m && m->inc > 0u) {
        float tgt = (float)m->inc * ((float)FS / 4294967296.0f);
        if (tgt > 20.0f && tgt < 6000.0f) f0 = tgt;
    }

    vs->period = 48u + (uint32_t)((1.0f - rate01) * 280.0f);
    float xfade_step = 1.0f / (float)(vs->period * n);
    /* Continuous orbital scan rotation keeps timbre evolving even between PDE ticks */
    vs->scan_ang += (0.010f + 0.055f * rate01) * (0.65f + 0.85f * imp01);
    if (vs->scan_ang >= FM_TWO_PI) vs->scan_ang -= FM_TWO_PI;

    vs->div++;
    if (vs->div >= vs->period) {
        vs->div = 0u;
        vs->xfade = 0.0f;
        memcpy(vs->wt_prev_l, vs->wt_next_l, sizeof(vs->wt_prev_l));
        memcpy(vs->wt_prev_r, vs->wt_next_r, sizeof(vs->wt_prev_r));
        mrd_evolve_next(vs, mode, feed01, kill01, walsh01, tilt01, imp01, f0, 1);
    }

    float dt = f0 / (float)FS;
    float lp_c = fm_clampf((mode >= 2u ? 0.34f : 0.18f) + (1.0f - damp01) * 0.56f, 0.08f, 0.88f);
    float ph = vs->ph;
    float xfade = vs->xfade;
    float lpl = vs->lp_l, lpr = vs->lp_r;
    float dclx = vs->dc_lx, dcly = vs->dc_ly, dcrx = vs->dc_rx, dcry = vs->dc_ry;
    uint32_t i;

    if (traj != 0u) {
        /* Oscillating or manual A <-> B morph trajectory */
        float hz = 0.08f + 1.45f * rate01 * rate01;
        float pos_tgt = 0.0f;
        if (traj == 1u) { /* PING-PONG A<->B */
            ab->osc_ph += hz * (float)n * (1.0f / (float)FS);
            while (ab->osc_ph >= 1.0f) ab->osc_ph -= 1.0f;
            pos_tgt = (ab->osc_ph < 0.5f) ? (ab->osc_ph * 2.0f) : (2.0f - ab->osc_ph * 2.0f);
        } else if (traj == 2u) { /* SINE A<->B */
            ab->osc_ph += hz * (float)n * (1.0f / (float)FS);
            while (ab->osc_ph >= 1.0f) ab->osc_ph -= 1.0f;
            pos_tgt = 0.5f - 0.5f * fm_cosf(FM_TWO_PI * ab->osc_ph);
        } else { /* MANUAL A<->B */
            pos_tgt = (float)ul_mrd_cfg[p].manual_pos * (1.0f / 127.0f);
        }
        float p0 = ab->cur_pos;
        ab->cur_pos += (pos_tgt - ab->cur_pos) * 0.30f;
        float dp = (ab->cur_pos - p0) / (float)n;
        float mp = p0;
        for (i = 0u; i < n; i++) {
            float fp = ph * (float)MRD_N;
            uint32_t i0 = (uint32_t)fp & MRD_MASK;
            uint32_t i1 = (i0 + 1u) & MRD_MASK;
            float fr = fp - (float)(uint32_t)fp;
            float al0 = ab->wt_a_l[i0] + fr * (ab->wt_a_l[i1] - ab->wt_a_l[i0]);
            float bl0 = ab->wt_b_l[i0] + fr * (ab->wt_b_l[i1] - ab->wt_b_l[i0]);
            float ar0 = ab->wt_a_r[i0] + fr * (ab->wt_a_r[i1] - ab->wt_a_r[i0]);
            float br0 = ab->wt_b_r[i0] + fr * (ab->wt_b_r[i1] - ab->wt_b_r[i0]);
            float wl = al0 + mp * (bl0 - al0);
            float wr = ar0 + mp * (br0 - ar0);
            /* Subtle living PDE texture folded in proportional to impact (linearly interpolated) */
            float ev_l = vs->wt_next_l[i0] + fr * (vs->wt_next_l[i1] - vs->wt_next_l[i0]);
            float ev_r = vs->wt_next_r[i0] + fr * (vs->wt_next_r[i1] - vs->wt_next_r[i0]);
            wl += ev_l * (0.18f * imp01);
            wr += ev_r * (0.18f * imp01);
            float mid = 0.5f * (wl + wr);
            float side = 0.5f * (wl - wr) * spread;
            lpl += lp_c * (fm_tanhf((mid + side) * 1.05f) - lpl);
            lpr += lp_c * (fm_tanhf((mid - side) * 1.05f) - lpr);
            float yl = lpl - dclx + 0.996f * dcly; dclx = lpl; dcly = yl;
            float yr = lpr - dcrx + 0.996f * dcry; dcrx = lpr; dcry = yr;
            out_l[i] += yl * 1.18f * gain_cur;
            out_r[i] += yr * 1.18f * gain_cur;
            gain_cur += gain_step;
            mp += dp;
            ph += dt;
            if (ph >= 1.0f) ph -= 1.0f;
        }
        vs->ph = ph;
        vs->xfade = xfade;
        vs->lp_l = fm_flush(lpl); vs->lp_r = fm_flush(lpr);
        vs->dc_lx = fm_flush(dclx); vs->dc_ly = fm_flush(dcly);
        vs->dc_rx = fm_flush(dcrx); vs->dc_ry = fm_flush(dcry);
        return;
    }

    for (i = 0u; i < n; i++) {
        float xf = xfade;
        if (xf > 1.0f) xf = 1.0f;
        float fp = ph * (float)MRD_N;
        uint32_t i0 = (uint32_t)fp & MRD_MASK;
        uint32_t i1 = (i0 + 1u) & MRD_MASK;
        float fr = fp - (float)(uint32_t)fp;

        float pl0 = vs->wt_prev_l[i0] + fr * (vs->wt_prev_l[i1] - vs->wt_prev_l[i0]);
        float nl0 = vs->wt_next_l[i0] + fr * (vs->wt_next_l[i1] - vs->wt_next_l[i0]);
        float pr0 = vs->wt_prev_r[i0] + fr * (vs->wt_prev_r[i1] - vs->wt_prev_r[i0]);
        float nr0 = vs->wt_next_r[i0] + fr * (vs->wt_next_r[i1] - vs->wt_next_r[i0]);
        float wl = pl0 + xf * (nl0 - pl0);
        float wr = pr0 + xf * (nr0 - pr0);
        /* v5.38: full PDE morph depth at high IMPACT (zero static wt_a anchor holding morph back!) */
        float al_b = ab->wt_a_l[i0] + fr * (ab->wt_a_l[i1] - ab->wt_a_l[i0]);
        float ar_b = ab->wt_a_r[i0] + fr * (ab->wt_a_r[i1] - ab->wt_a_r[i0]);
        float m_dep = fm_clampf(imp01 * imp01, 0.0f, 1.0f);
        wl = al_b + m_dep * (wl - al_b);
        wr = ar_b + m_dep * (wr - ar_b);

        float mid = 0.5f * (wl + wr);
        float side = 0.5f * (wl - wr) * spread;
        lpl += lp_c * (fm_tanhf((mid + side) * 1.05f) - lpl);
        lpr += lp_c * (fm_tanhf((mid - side) * 1.05f) - lpr);
        float yl = lpl - dclx + 0.996f * dcly; dclx = lpl; dcly = yl;
        float yr = lpr - dcrx + 0.996f * dcry; dcrx = lpr; dcry = yr;
        out_l[i] += yl * 1.18f * gain_cur;
        out_r[i] += yr * 1.18f * gain_cur;
        gain_cur += gain_step;
        xfade += xfade_step;
        ph += dt;
        if (ph >= 1.0f) ph -= 1.0f;
    }
    vs->ph = ph;
    vs->xfade = xfade;
    vs->lp_l = fm_flush(lpl); vs->lp_r = fm_flush(lpr);
    vs->dc_lx = fm_flush(dclx); vs->dc_ly = fm_flush(dcly);
    vs->dc_rx = fm_flush(dcrx); vs->dc_ry = fm_flush(dcry);
}

static void mrd_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    float fl[CTL], fr[CTL];
    uint32_t i;
    if (!out || n == 0u || n > CTL) return;
    memset(fl, 0, n * sizeof(float));
    memset(fr, 0, n * sizeof(float));
    morpho_rd_render_f32(t, v, fl, fr, n, m);
    for (i = 0u; i < n; i++)
        out[i] += clamp((int32_t)(0.5f * (fl[i] + fr[i]) * 32768.0f), -32767, 32767);
}

/* 34 ALL-CAPS English Factory Presets (0..23 baseline + 24..33 v5.32 A<->B & High-Impact Showcase) */
static const preset_t MRD_PRESETS[MRD_N_PRESETS] = {
    { "BRAINWAVE FHN",   { 1, 58, 46, 62, 74, 62, 34, 92 }, { 24, 94, 114, 74 }, 16, 0, FX(0, 26, 26, 76), PAT(5) },
    { "CA RULE 110",     { 4, 52, 46, 62, 108, 78, 42, 88 }, {  8, 88,  98, 56 }, 18, 0, FX(0, 20, 26, 66), PAT(4) },
    { "CA RULE 150",     { 5, 76, 32, 50, 118,108, 16, 98 }, {  4, 92,  84, 78 }, 18, 0, FX(0, 24, 30, 74), PAT(7) },
    { "CA RULE 30",      { 2, 92, 24, 84,  54, 64, 26, 84 }, {  2, 74,  62, 42 }, 22, 0, FX(4, 14, 20, 52), PAT(12) },
    { "CA RULE 90",      { 3, 26, 78, 36, 116, 44, 64, 92 }, { 24, 94, 114, 76 }, 14, 0, FX(0, 28, 30, 76), PAT(7) },
    { "CELLULAR BASS",   { 4, 28, 88, 28,  62, 16, 96, 24 }, {  0, 72,  86, 26 }, 24, 1, FX(8,  6,  4, 18), PAT(2) },
    { "CELLULAR BELL",   { 5, 44, 22, 42, 124,118, 10, 104}, {  0, 88,  16, 82 }, 18, 0, FX(0, 28, 38, 84), PAT(7) },
    { "CELLULAR ORGAN",  { 3, 20, 74, 22, 122, 52, 58, 74 }, {  1, 127,127, 24 }, 14, 0, FX(0, 26, 14, 48), PAT(3) },
    { "CORAL TURING",    { 0, 74, 58, 58, 66, 60, 32, 96 }, { 32, 96, 116, 80 }, 14, 0, FX(0, 30, 28, 78), PAT(5) },
    { "DIFFUSION DRIFT", { 0, 66, 54, 72, 60, 62, 32, 94 }, { 26, 94, 114, 78 }, 16, 0, FX(0, 28, 28, 76), PAT(5) },
    { "FHN PULSE",       { 1, 78, 44, 74, 62, 66, 38, 84 }, {  4, 86,  86, 52 }, 20, 0, FX(2, 18, 22, 58), PAT(4) },
    { "FHN SPIKE LEAD",  { 1, 90, 50, 78, 58, 74, 34, 76 }, {  2, 82,  96, 44 }, 22, 1, FX(4, 16, 24, 46), PAT(4) },
    { "GRAY-SCOTT PAD",  { 0, 62, 54, 58, 70, 58, 34, 96 }, { 38, 96, 120, 84 }, 14, 0, FX(0, 32, 30, 82), PAT(5) },
    { "HADAMARD CHOIR",  { 5, 60, 58, 54, 108,62, 42, 94 }, { 34, 94, 116, 78 }, 14, 0, FX(0, 30, 28, 78), PAT(5) },
    { "MITOSIS SWEEP",   { 0, 84, 48, 80, 64, 66, 28, 98 }, { 18, 92, 108, 72 }, 18, 0, FX(0, 26, 30, 76), PAT(5) },
    { "MORPHO PLUCK",    { 2, 68, 52, 66, 92, 66, 36, 78 }, {  0, 66,  16, 34 }, 22, 0, FX(0, 14, 20, 50), PAT(6) },
    { "NEURAL TISSUE",   { 1, 68, 58, 66, 76, 60, 34, 92 }, { 22, 94, 112, 74 }, 16, 0, FX(0, 28, 26, 76), PAT(5) },
    { "SEQUENCY GLASS",  { 3, 72, 42, 58, 110,84, 24, 98 }, {  4, 92,  68, 74 }, 16, 0, FX(0, 28, 34, 82), PAT(7) },
    { "SPORE CLOUD",     { 0, 86, 64, 84, 72, 70, 30, 98 }, { 28, 94, 110, 80 }, 16, 0, FX(0, 30, 32, 82), PAT(7) },
    { "TURING SUB",      { 0, 50, 62, 40, 74, 42, 52, 36 }, {  0, 78,  94, 34 }, 20, 1, FX(6,  6,  4, 22), PAT(2) },
    { "WALSH CLAV",      { 5, 58, 56, 52, 110,76, 28, 72 }, {  0, 64,  18, 30 }, 20, 0, FX(2, 12, 16, 38), PAT(6) },
    { "WALSH MONOLITH",  { 4, 66, 58, 54, 116,70, 32, 92 }, { 24, 94, 112, 74 }, 18, 0, FX(0, 26, 26, 74), PAT(5) },
    { "WOLFRAM KEYS",    { 3, 54, 52, 48, 96, 66, 38, 84 }, {  2, 84,  88, 52 }, 18, 0, FX(0, 18, 22, 58), PAT(3) },
    { "WOLFRAM PERC",    { 2, 86, 64, 86, 92, 68, 38, 88 }, {  0, 58,  10, 28 }, 24, 0, FX(4, 14, 20, 48), PAT(12) },
    /* 24..33: v5.32 MORPHO-RD Impact & Oscillating A<->B Showcase (+10 ALL-CAPS EN) */
    { "AB PINGPONG PAD",   { 0, 78, 52, 68, 76, 70, 28,104 }, { 28, 96, 120, 82 }, 16, 0, FX(0, 32, 30, 82), PAT(5) },
    { "AB SINE CATHEDRAL", { 1, 74, 48, 54, 82, 74, 26,108 }, { 34, 98, 122, 88 }, 16, 0, FX(0, 36, 36, 86), PAT(5) },
    { "AB MANUAL WALSH",   { 5, 80, 50, 62,118, 82, 26, 96 }, {  6, 90, 108, 62 }, 18, 0, FX(0, 24, 28, 72), PAT(4) },
    { "AB CELLULAR PULSE", { 4, 86, 38, 94, 106, 92, 28, 96 }, {  0, 78,  88, 44 }, 22, 0, FX(4, 20, 26, 64), PAT(6) },
    { "AB TURING MONSTER", { 0, 92, 46, 72, 88, 68, 36, 86 }, {  2, 86, 104, 46 }, 24, 1, FX(6, 14, 18, 42), PAT(2) },
    { "AB SPIRAL VOICES",  { 1, 82, 44, 60, 94, 72, 30,112 }, { 30, 96, 118, 80 }, 16, 0, FX(0, 34, 32, 84), PAT(5) },
    { "AB RULE 30 GLITCH", { 2, 96, 60, 98,104, 78, 34, 98 }, {  0, 68,  36, 32 }, 24, 0, FX(4, 18, 28, 58), PAT(12) },
    { "AB RULE 90 PRISM",  { 3, 76, 42, 66,112, 88, 22,106 }, {  4, 92,  86, 76 }, 18, 0, FX(0, 28, 34, 80), PAT(7) },
    { "AB BIO SWARM LEAD", { 1, 96, 48, 86, 84, 80, 28, 82 }, {  2, 88, 108, 48 }, 24, 1, FX(4, 22, 28, 56), PAT(4) },
    { "AB DEEP MORPH DRONE",{ 0, 68, 56, 26, 78, 64, 30,116 }, { 42, 98, 124, 92 }, 14, 0, FX(0, 38, 38, 88), PAT(5) },
};

typedef struct {
    uint8_t impact;
    uint8_t traj;
    uint8_t manual_pos;
} mrd_preset_ext_t;

static const mrd_preset_ext_t MRD_PRESET_EXT[10] = {
    { 122u, 1u, 64u }, /* 24: AB PINGPONG PAD   (PING-PONG A<->B) */
    { 118u, 2u, 64u }, /* 25: AB SINE CATHEDRAL (SINE A<->B) */
    { 124u, 3u, 64u }, /* 26: AB MANUAL WALSH   (MANUAL A<->B) */
    { 120u, 1u, 64u }, /* 27: AB CELLULAR PULSE (PING-PONG A<->B) */
    { 127u, 2u, 64u }, /* 28: AB TURING MONSTER (SINE A<->B) */
    { 116u, 1u, 64u }, /* 29: AB SPIRAL VOICES  (PING-PONG A<->B) */
    { 126u, 1u, 64u }, /* 30: AB RULE 30 GLITCH (PING-PONG A<->B) */
    { 114u, 2u, 64u }, /* 31: AB RULE 90 PRISM  (SINE A<->B) */
    { 127u, 0u, 64u }, /* 32: AB BIO SWARM LEAD (EVOLVE MAX) */
    { 124u, 2u, 64u }, /* 33: AB DEEP MORPH DRONE (SINE A<->B) */
};

static void mrd_apply_preset(uint32_t ti, uint32_t pi)
{
    ti %= NTRK;
    if (pi >= 24u && pi < MRD_N_PRESETS) {
        const mrd_preset_ext_t *ex = &MRD_PRESET_EXT[pi - 24u];
        ul_mrd_cfg[ti].impact = ex->impact;
        ul_mrd_cfg[ti].traj = ex->traj;
        ul_mrd_cfg[ti].manual_pos = ex->manual_pos;
    } else {
        ul_mrd_cfg[ti].impact = 88u;
        ul_mrd_cfg[ti].traj = 0u;
        ul_mrd_cfg[ti].manual_pos = 64u;
    }
    ul_mrd_cfg[ti].inited = 1u;
}

static const engine_t ENG_MORPHO_RD = {
    .name       = "MORPHO-RD",
    .page_title = { "MORPHOGEN", "WALSH" },
    .edit = {
        { "MODE",   F_ENUM, 0, (int16_t)(MRD_N_MODE - 1u), 0, N_MRD_MODE, 0 },
        { "FEED",   F_PCT,  0, 127, 64, 0, 0 },
        { "KILL",   F_PCT,  0, 127, 54, 0, 0 },
        { "RATE",   F_PCT,  0, 127, 58, 0, 0 },
        { "WALSH",  F_PCT,  0, 127, 76, 0, 0 },
        { "SEQFLT", F_PCT,  0, 127, 62, 0, 0 },
        { "DAMP",   F_PCT,  0, 127, 34, 0, 0 },
        { "SPREAD", F_PCT,  0, 127, 92, 0, 0 },
    },
    .presets  = MRD_PRESETS,
    .npresets = NELEM(MRD_PRESETS),
    .knob     = { P_E1, P_E3, P_E4, P_E5 },
    .poly     = MRD_POLY,
    .mem      = (uint16_t)sizeof(mrd_mem_t),
    .note_on  = mrd_note_on,
    .render   = mrd_render,
};

#endif /* UNLEASHED_ENG_MORPHO_RD_C */
