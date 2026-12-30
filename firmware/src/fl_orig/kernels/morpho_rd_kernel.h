/* SPDX-License-Identifier: MPL-2.0 OR GPL-3.0-only */
/* FL-Provenance: ORIGINAL_SOLO_AUTHORED */
/* Pure C11 multi-instance kernel: #96 MORPHO-RD
 * 2D Toroidal Gray-Scott / FitzHugh-Nagumo + Wolfram CA + Sequency-Ordered FWHT.
 * Zero dependency on core.h, dsp_float.h, or any GPL shell; zero static globals. */
#ifndef FL_ORIG_MORPHO_RD_KERNEL_H
#define FL_ORIG_MORPHO_RD_KERNEL_H

#include "../fl_orig_dsp.h"

#ifdef __cplusplus
extern "C" {
#endif

#define FL_MRD_N      64u
#define FL_MRD_DIM    8u
#define FL_MRD_MASK   (FL_MRD_N - 1u)
#define FL_MRD_DMASK  (FL_MRD_DIM - 1u)
#define FL_MRD_N_MODE 6u

static const uint8_t FL_MRD_SEQ[FL_MRD_N] = {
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
    float    u[FL_MRD_N];
    float    v[FL_MRD_N];
    float    wt_prev_l[FL_MRD_N];
    float    wt_prev_r[FL_MRD_N];
    float    wt_next_l[FL_MRD_N];
    float    wt_next_r[FL_MRD_N];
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
} fl_mrd_voice_t;

typedef struct {
    float wt_a_l[FL_MRD_N];
    float wt_a_r[FL_MRD_N];
    float wt_b_l[FL_MRD_N];
    float wt_b_r[FL_MRD_N];
    float osc_ph;
    float cur_pos;
} fl_mrd_ab_t;

static inline void fl_mrd_fwht64(float *x)
{
    uint32_t step, i, j;
    for (step = 1u; step < FL_MRD_N; step <<= 1) {
        for (i = 0u; i < FL_MRD_N; i += (step << 1)) {
            for (j = 0u; j < step; j++) {
                float a = x[i + j], b = x[i + j + step];
                x[i + j] = a + b;
                x[i + j + step] = a - b;
            }
        }
    }
    const float inv = 0.125f;
    for (i = 0u; i < FL_MRD_N; i++) x[i] *= inv;
}

static inline float fl_mrd_bilerp8(const float *g, float fx, float fy)
{
    fx -= (float)(int32_t)fx; if (fx < 0.0f) fx += 1.0f;
    fy -= (float)(int32_t)fy; if (fy < 0.0f) fy += 1.0f;
    float gx = fx * (float)FL_MRD_DIM;
    float gy = fy * (float)FL_MRD_DIM;
    uint32_t x0 = (uint32_t)gx & FL_MRD_DMASK;
    uint32_t y0 = (uint32_t)gy & FL_MRD_DMASK;
    uint32_t x1 = (x0 + 1u) & FL_MRD_DMASK;
    uint32_t y1 = (y0 + 1u) & FL_MRD_DMASK;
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

static inline void fl_mrd_evolve_next(
    fl_mrd_voice_t *vs,
    uint32_t mode,
    float feed01,
    float kill01,
    float walsh01,
    float tilt01,
    float imp01,
    float f0,
    float fs,
    int advance_pde)
{
    float tmp_u[FL_MRD_N], tmp_v[FL_MRD_N];
    uint32_t i, x, y;

    if (advance_pde) {
        vs->evo_step++;
        if (mode == 0u) {
            float F = 0.024f + 0.038f * feed01;
            float K = 0.048f + 0.017f * kill01;
            uint32_t sx = (vs->evo_step * 3u + 1u) & FL_MRD_DMASK;
            uint32_t sy = (vs->evo_step * 5u + 2u) & FL_MRD_DMASK;
            float pulse = (0.14f + 0.16f * feed01) * (0.55f + 1.15f * imp01);
            for (y = 0u; y < FL_MRD_DIM; y++) {
                uint32_t ym = (y - 1u) & FL_MRD_DMASK;
                uint32_t yp = (y + 1u) & FL_MRD_DMASK;
                for (x = 0u; x < FL_MRD_DIM; x++) {
                    uint32_t xm = (x - 1u) & FL_MRD_DMASK;
                    uint32_t xp = (x + 1u) & FL_MRD_DMASK;
                    uint32_t idx = (y << 3) | x;
                    float u = vs->u[idx], v = vs->v[idx];
                    float lap_u = 0.25f * (vs->u[(y << 3) | xm] + vs->u[(y << 3) | xp] +
                                           vs->u[(ym << 3) | x] + vs->u[(yp << 3) | x]) - u;
                    float lap_v = 0.25f * (vs->v[(y << 3) | xm] + vs->v[(y << 3) | xp] +
                                           vs->v[(ym << 3) | x] + vs->v[(yp << 3) | x]) - v;
                    float uvv = u * v * v;
                    float nu = u + 0.65f * (0.22f * lap_u - uvv + F * (1.0f - u));
                    float nv = v + 0.65f * (0.11f * lap_v + uvv - (F + K) * v);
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
                    tmp_u[idx] = flm_clampf(nu, 0.02f, 1.0f);
                    tmp_v[idx] = flm_clampf(nv, 0.00f, 1.0f);
                }
            }
            memcpy(vs->u, tmp_u, sizeof(tmp_u));
            memcpy(vs->v, tmp_v, sizeof(tmp_v));
        } else if (mode == 1u) {
            float a_fh = 0.14f + 0.22f * feed01;
            float b_fh = 0.09f + 0.16f * kill01;
            float ang = (float)vs->evo_step * 0.37f;
            float stim_x = 0.5f + 0.35f * flm_cosf(ang);
            float stim_y = 0.5f + 0.35f * flm_sinf(ang);
            uint32_t sx = ((uint32_t)(stim_x * 8.0f)) & FL_MRD_DMASK;
            uint32_t sy = ((uint32_t)(stim_y * 8.0f)) & FL_MRD_DMASK;
            for (y = 0u; y < FL_MRD_DIM; y++) {
                uint32_t ym = (y - 1u) & FL_MRD_DMASK;
                uint32_t yp = (y + 1u) & FL_MRD_DMASK;
                for (x = 0u; x < FL_MRD_DIM; x++) {
                    uint32_t xm = (x - 1u) & FL_MRD_DMASK;
                    uint32_t xp = (x + 1u) & FL_MRD_DMASK;
                    uint32_t idx = (y << 3) | x;
                    float u = vs->u[idx], v = vs->v[idx];
                    float lap = 0.25f * (vs->u[(y << 3) | xm] + vs->u[(y << 3) | xp] +
                                         vs->u[(ym << 3) | x] + vs->u[(yp << 3) | x]) - u;
                    float stim = (x == sx && y == sy) ? (0.28f + 0.22f * feed01) : 0.0f;
                    tmp_u[idx] = flm_clampf(u + 0.16f * (u - (u * u * u) * (1.0f / 3.0f) - v + 0.55f * lap + a_fh + stim), -2.0f, 2.0f);
                    tmp_v[idx] = flm_clampf(v + 0.045f * (u + b_fh - 0.78f * v), -2.0f, 2.0f);
                }
            }
            memcpy(vs->u, tmp_u, sizeof(tmp_u));
            memcpy(vs->v, tmp_v, sizeof(tmp_v));
        } else {
            static const uint8_t RULES[4] = { 30u, 90u, 110u, 150u };
            uint8_t rule = RULES[(mode - 2u) & 3u];
            uint32_t xor_steps = 1u + (uint32_t)(feed01 * 3.0f);
            uint64_t cur = vs->ca_bits, nxt = 0u;
            uint32_t st;
            for (st = 0u; st < xor_steps; st++) {
                nxt = 0u;
                for (i = 0u; i < FL_MRD_N; i++) {
                    uint32_t l = (uint32_t)((cur >> ((i + 1u) & FL_MRD_MASK)) & 1u);
                    uint32_t c = (uint32_t)((cur >> i) & 1u);
                    uint32_t r = (uint32_t)((cur >> ((i - 1u) & FL_MRD_MASK)) & 1u);
                    if ((rule >> ((l << 2) | (c << 1) | r)) & 1u) nxt |= (1ULL << i);
                }
                if (feed01 > 0.62f && (st == 0u)) {
                    nxt ^= (0x0101010101010101ULL << ((vs->evo_step + (mode & 3u)) & 7u));
                }
                if (nxt == 0ULL || nxt == ~0ULL) nxt = 0x0104021080401001ULL ^ ((uint64_t)vs->evo_step * 0x517CC1B727220A95ULL);
                cur = nxt;
            }
            vs->ca_bits = nxt;
            float ca_blend = 0.52f + 0.42f * (1.0f - kill01);
            for (i = 0u; i < FL_MRD_N; i++) {
                float bit = ((nxt >> i) & 1u) ? 1.0f : -1.0f;
                vs->u[i] = vs->u[i] + ca_blend * (bit - vs->u[i]);
                float bit_r = ((nxt >> ((i + 13u + (mode << 2)) & FL_MRD_MASK)) & 1u) ? 1.0f : -1.0f;
                vs->v[i] = vs->v[i] + ca_blend * (bit_r - vs->v[i]);
            }
        }
    }

    float ca = flm_cosf(vs->scan_ang);
    float sa = flm_sinf(vs->scan_ang);
    float rad = (0.20f + 0.14f * feed01) * (0.55f + 0.95f * imp01) + 0.09f * imp01 * flm_sinf(vs->scan_ang * 0.5f);
    float cx = 0.5f + (0.08f + 0.16f * imp01) * flm_cosf(vs->scan_ang * 0.618f);
    float cy = 0.5f + (0.08f + 0.16f * imp01) * flm_sinf(vs->scan_ang * 0.414f);
    float wl[FL_MRD_N], wr[FL_MRD_N];
    float ml = 0.0f, mr = 0.0f;
    for (i = 0u; i < FL_MRD_N; i++) {
        float t = (float)i * (1.0f / (float)FL_MRD_N);
        float px = cx + rad * flm_cosf(FLM_TAU * t + vs->scan_ang);
        float py = cy + rad * flm_sinf(FLM_TAU * t + vs->scan_ang);
        float u_s, v_s;
        if (mode <= 1u) {
            u_s = fl_mrd_bilerp8(vs->u, px, py) - (mode == 0u ? 0.5f : 0.0f);
            v_s = fl_mrd_bilerp8(vs->v, px + 0.25f * ca, py + 0.25f * sa);
            if (mode == 0u) v_s = (v_s - 0.18f) * 2.4f;
        } else {
            float fp = (float)i + (vs->scan_ang * (float)FL_MRD_N / FLM_TAU);
            uint32_t i0 = ((uint32_t)(fp + 1024.0f)) & FL_MRD_MASK;
            uint32_t i1 = (i0 + 1u) & FL_MRD_MASK;
            float fr = fp - (float)(int32_t)fp; if (fr < 0.0f) fr += 1.0f;
            u_s = vs->u[i0] + fr * (vs->u[i1] - vs->u[i0]);
            v_s = vs->v[i0] + fr * (vs->v[i1] - vs->v[i0]);
        }
        float fund = flm_sin_turns(t);
        float fund_w = (mode >= 2u) ? (0.14f * (1.0f - 0.85f * imp01)) : (0.36f * (1.0f - 0.82f * imp01) * (1.0f - 0.30f * walsh01));
        float morph_mix = (mode >= 2u) ? (0.82f + 0.40f * imp01) : (0.62f + 0.48f * imp01 + 0.22f * walsh01);
        wl[i] = u_s * morph_mix + fund * fund_w;
        wr[i] = v_s * morph_mix + flm_sin_turns(t + 0.08f) * fund_w;
        ml += wl[i]; mr += wr[i];
    }
    ml *= (1.0f / (float)FL_MRD_N);
    mr *= (1.0f / (float)FL_MRD_N);
    for (i = 0u; i < FL_MRD_N; i++) { wl[i] -= ml; wr[i] -= mr; }

    float fl[FL_MRD_N], fr[FL_MRD_N];
    memcpy(fl, wl, sizeof(wl));
    memcpy(fr, wr, sizeof(wr));
    fl_mrd_fwht64(fl);
    fl_mrd_fwht64(fr);

    float safe_f0 = (f0 > 24.0f) ? f0 : 220.0f;
    int32_t max_seq = (int32_t)(0.42f * fs / safe_f0);
    if (max_seq < 4) max_seq = 4;
    if (max_seq > (mode >= 2u ? 48 : 34)) max_seq = (mode >= 2u ? 48 : 34);
    float roll = 0.14f + (1.0f - tilt01) * 0.55f;
    uint32_t ca_pop = 0u;
    if (mode == 4u) {
        uint64_t cb = vs->ca_bits;
        while (cb) { ca_pop += (uint32_t)(cb & 1u); cb >>= 1; }
    }
    float f_seq_r110 = 2.0f + (float)((ca_pop + vs->evo_step) % 14u);
    for (i = 0u; i < FL_MRD_N; i++) {
        uint32_t seq = FL_MRD_SEQ[i];
        float att = 0.0f;
        if (seq == 0u) {
            att = 0.0f;
        } else if ((int32_t)seq <= max_seq) {
            float soft_edge = ((int32_t)seq > max_seq - 4) ? ((float)(max_seq - (int32_t)seq + 1) * 0.25f) : 1.0f;
            float base_att = soft_edge / (1.0f + roll * (float)(seq - 1u));
            if (mode == 2u) {
                float comb = (seq & 1u) ? 1.15f : 0.72f;
                att = base_att * comb;
            } else if (mode == 3u) {
                int is_pow2 = (seq & (seq - 1u)) == 0u;
                float mask = ((seq & 1u) || is_pow2) ? 1.35f : 0.22f;
                att = base_att * mask;
            } else if (mode == 4u) {
                float d = (float)seq - f_seq_r110;
                float form = flm_expf(-0.08f * d * d);
                att = soft_edge * (0.28f / (1.0f + roll * (float)(seq - 1u)) + 1.25f * form);
            } else if (mode == 5u) {
                float tri = ((seq % 3u) == 0u || (seq >= 6u && seq <= 24u && (seq & 1u))) ? 1.45f : 0.30f;
                att = soft_edge * tri / (1.0f + 0.08f * (float)(seq - 1u));
            } else {
                att = base_att;
            }
        }
        fl[i] *= att;
        fr[i] *= att;
    }
    fl_mrd_fwht64(fl);
    fl_mrd_fwht64(fr);

    float w_amt = flm_clampf((mode >= 2u ? 0.72f : 0.45f) + (mode >= 2u ? 0.28f : 0.45f) * walsh01, 0.45f, 1.0f);
    for (i = 0u; i < FL_MRD_N; i++) {
        wl[i] = wl[i] * (1.0f - w_amt) + fl[i] * w_amt;
        wr[i] = wr[i] * (1.0f - w_amt) + fr[i] * w_amt;
    }

    float e = 0.0f;
    for (i = 0u; i < FL_MRD_N; i++) e += wl[i] * wl[i] + wr[i] * wr[i];
    float norm = (e > 1e-4f) ? flm_clampf(3.0f / flm_sqrtf(e), 0.20f, 3.0f) : 1.0f;
    for (i = 0u; i < FL_MRD_N; i++) {
        vs->wt_next_l[i] = wl[i] * norm;
        vs->wt_next_r[i] = wr[i] * norm;
    }
}

static inline void fl_mrd_note_on(
    fl_mrd_voice_t *vs,
    fl_mrd_ab_t *ab,
    const int16_t p[8],
    float fs,
    uint8_t note,
    uint8_t vel,
    uint8_t cfg_impact,
    uint8_t cfg_traj,
    uint8_t cfg_manual_pos)
{
    uint32_t mode  = (uint32_t)flm_clampi(p[0], 0, (int32_t)(FL_MRD_N_MODE - 1u));
    float feed01   = (float)flm_clampi(p[1], 0, 127) * (1.0f / 127.0f);
    float kill01   = (float)flm_clampi(p[2], 0, 127) * (1.0f / 127.0f);
    float rate01   = (float)flm_clampi(p[3], 0, 127) * (1.0f / 127.0f);
    float walsh01  = (float)flm_clampi(p[4], 0, 127) * (1.0f / 127.0f);
    float tilt01   = (float)flm_clampi(p[5], 0, 127) * (1.0f / 127.0f);
    float imp01    = (float)cfg_impact * (1.0f / 127.0f);
    uint32_t x, y;

    vs->f0 = 440.0f * flm_exp2f(((float)note - 69.0f) * (1.0f / 12.0f));
    vs->vel_g = 0.30f + 0.70f * ((float)(vel ? vel : 100u) * (1.0f / 127.0f));
    vs->scan_ang = (float)(note % 12u) * (FLM_TAU / 12.0f);
    vs->evo_step = 0u;
    vs->div = 0u;
    vs->xfade = 0.0f;
    vs->period = 56u + (uint32_t)((1.0f - rate01) * 320.0f);

    for (y = 0u; y < FL_MRD_DIM; y++) {
        for (x = 0u; x < FL_MRD_DIM; x++) {
            uint32_t idx = (y << 3) | x;
            float fx = (float)x * 0.125f;
            float fy = (float)y * 0.125f;
            if (mode == 0u) {
                float dx = fx - 0.5f, dy = fy - 0.5f;
                int spot = (dx * dx + dy * dy < 0.06f) || ((x == 1u || x == 2u) && (y == 6u || y == 5u));
                vs->u[idx] = flm_clampf(0.58f + 0.28f * flm_sin_turns(fx) * flm_cosf(FLM_TAU * fy) + (spot ? -0.22f : 0.0f), 0.12f, 0.96f);
                vs->v[idx] = flm_clampf(0.22f + 0.16f * flm_cosf(FLM_TAU * (fx + fy)) + (spot ? 0.18f : 0.0f), 0.02f, 0.72f);
            } else if (mode == 1u) {
                vs->u[idx] = flm_sin_turns(fx) * 0.8f + flm_cosf(FLM_TAU * fy) * 0.5f;
                vs->v[idx] = flm_sin_turns(fy + 0.25f) * 0.6f;
            } else {
                vs->u[idx] = flm_sin_turns((float)idx * (1.0f / 64.0f)) * 0.5f;
                vs->v[idx] = flm_sin_turns((float)idx * (1.0f / 64.0f) + 0.25f) * 0.5f;
            }
        }
    }
    if (mode == 2u) {
        vs->ca_bits = (1ULL << 32) | ((uint64_t)(note & 3u) << 31);
    } else if (mode == 3u) {
        vs->ca_bits = (1ULL << 32) | 1ULL;
    } else if (mode == 4u) {
        vs->ca_bits = 0x0000007C0000001FULL;
    } else if (mode == 5u) {
        vs->ca_bits = 0x0020000800020000ULL;
    } else {
        vs->ca_bits = 0x00183C2418084281ULL ^ ((uint64_t)note * 0x9E3779B97F4A7C15ULL);
    }
    for (x = 0u; x < 3u; x++) fl_mrd_evolve_next(vs, mode, feed01, kill01, walsh01, flm_clampf(tilt01 * 0.70f, 0.0f, 1.0f), imp01, vs->f0, fs, 1);
    float u_a[FL_MRD_N], v_a[FL_MRD_N];
    uint64_t ca_a = vs->ca_bits;
    uint32_t evo_a = vs->evo_step;
    float ang_a = vs->scan_ang;
    memcpy(u_a, vs->u, sizeof(u_a));
    memcpy(v_a, vs->v, sizeof(v_a));
    memcpy(vs->wt_prev_l, vs->wt_next_l, sizeof(vs->wt_prev_l));
    memcpy(vs->wt_prev_r, vs->wt_next_r, sizeof(vs->wt_prev_r));
    memcpy(ab->wt_a_l, vs->wt_next_l, sizeof(ab->wt_a_l));
    memcpy(ab->wt_a_r, vs->wt_next_r, sizeof(ab->wt_a_r));

    vs->scan_ang += FLM_PI * (0.25f + 1.05f * imp01);
    uint32_t b_steps = (mode >= 2u) ? (2u + (uint32_t)(imp01 * 6.0f)) : (4u + (uint32_t)(imp01 * 12.0f));
    uint32_t b_mode = (mode >= 2u && imp01 > 0.35f) ? (2u + (((mode - 2u) + 2u) & 3u)) : mode;
    for (x = 0u; x < b_steps; x++) fl_mrd_evolve_next(vs, b_mode, flm_clampf(feed01 + 0.35f * imp01, 0.0f, 1.0f), flm_clampf(kill01 - 0.22f * imp01, 0.0f, 1.0f), flm_clampf(walsh01 + 0.25f * imp01, 0.0f, 1.0f), flm_clampf(tilt01 + 0.40f * imp01, 0.0f, 1.0f), imp01, vs->f0, fs, 1);
    memcpy(ab->wt_b_l, vs->wt_next_l, sizeof(ab->wt_b_l));
    memcpy(ab->wt_b_r, vs->wt_next_r, sizeof(ab->wt_b_r));

    memcpy(vs->u, u_a, sizeof(u_a));
    memcpy(vs->v, v_a, sizeof(v_a));
    memcpy(vs->wt_next_l, ab->wt_a_l, sizeof(vs->wt_next_l));
    memcpy(vs->wt_next_r, ab->wt_a_r, sizeof(vs->wt_next_r));
    vs->ca_bits = ca_a;
    vs->evo_step = evo_a;
    vs->scan_ang = ang_a;
    ab->osc_ph = 0.0f;
    ab->cur_pos = (cfg_traj == 3u) ? ((float)cfg_manual_pos * (1.0f / 127.0f)) : 0.0f;

    vs->ph = 0.0f;
    vs->dc_lx = vs->dc_ly = vs->dc_rx = vs->dc_ry = 0.0f;
    vs->lp_l = vs->lp_r = 0.0f;
    vs->active = 1u;
}

static inline void fl_mrd_render_f32(
    fl_mrd_voice_t *vs,
    fl_mrd_ab_t *ab,
    const fl_orig_voice_in_t *in,
    float a0,
    float a1,
    float tgt_hz,
    float cut_mod,
    float shp_mod,
    uint8_t cfg_impact,
    uint8_t cfg_traj,
    uint8_t cfg_manual_pos,
    float *out_l,
    float *out_r,
    uint32_t n)
{
    if (!vs || !ab || !vs->active || !in || !out_l || !out_r || n == 0u) return;
    if (a0 <= 1e-6f && a1 <= 1e-6f && !in->gate) return;

    float fs = in->sample_rate > 1000.0f ? in->sample_rate : 44100.0f;
    uint32_t mode  = (uint32_t)flm_clampi(in->p[0], 0, (int32_t)(FL_MRD_N_MODE - 1u));
    float feed01   = flm_clampf((float)flm_clampi(in->p[1], 0, 127) * (1.0f / 127.0f) + shp_mod * 0.5f, 0.0f, 1.0f);
    float kill01   = (float)flm_clampi(in->p[2], 0, 127) * (1.0f / 127.0f);
    float rate01   = (float)flm_clampi(in->p[3], 0, 127) * (1.0f / 127.0f);
    float walsh01  = (float)flm_clampi(in->p[4], 0, 127) * (1.0f / 127.0f);
    float tilt01   = flm_clampf((float)flm_clampi(in->p[5], 0, 127) * (1.0f / 127.0f) + cut_mod, 0.05f, 1.0f);
    float damp01   = (float)flm_clampi(in->p[6], 0, 127) * (1.0f / 127.0f);
    float spread   = (float)flm_clampi(in->p[7], 0, 127) * (1.0f / 127.0f);
    float imp01    = flm_clampf((float)cfg_impact * (1.0f / 127.0f) + cut_mod * 0.25f, 0.0f, 1.0f);

    float da = (a1 - a0) / (float)n;
    float gain_cur = a0 * vs->vel_g;
    float gain_step = da * vs->vel_g;

    float f0 = (tgt_hz > 20.0f && tgt_hz < 6000.0f) ? tgt_hz : vs->f0;

    vs->period = 48u + (uint32_t)((1.0f - rate01) * 280.0f);
    float xfade_step = 1.0f / (float)(vs->period * n);
    vs->scan_ang += (0.010f + 0.055f * rate01) * (0.65f + 0.85f * imp01);
    if (vs->scan_ang >= FLM_TAU) vs->scan_ang -= FLM_TAU;

    vs->div++;
    if (vs->div >= vs->period) {
        vs->div = 0u;
        vs->xfade = 0.0f;
        memcpy(vs->wt_prev_l, vs->wt_next_l, sizeof(vs->wt_prev_l));
        memcpy(vs->wt_prev_r, vs->wt_next_r, sizeof(vs->wt_prev_r));
        fl_mrd_evolve_next(vs, mode, feed01, kill01, walsh01, tilt01, imp01, f0, fs, 1);
    }

    float dt = f0 / fs;
    float lp_c = flm_clampf((mode >= 2u ? 0.34f : 0.18f) + (1.0f - damp01) * 0.56f, 0.08f, 0.88f);
    float ph = vs->ph;
    float xfade = vs->xfade;
    float lpl = vs->lp_l, lpr = vs->lp_r;
    float dclx = vs->dc_lx, dcly = vs->dc_ly, dcrx = vs->dc_rx, dcry = vs->dc_ry;
    uint32_t i;

    if (cfg_traj != 0u) {
        float hz = 0.08f + 1.45f * rate01 * rate01;
        float pos_tgt = 0.0f;
        if (cfg_traj == 1u) {
            ab->osc_ph += hz * (float)n / fs;
            while (ab->osc_ph >= 1.0f) ab->osc_ph -= 1.0f;
            pos_tgt = (ab->osc_ph < 0.5f) ? (ab->osc_ph * 2.0f) : (2.0f - ab->osc_ph * 2.0f);
        } else if (cfg_traj == 2u) {
            ab->osc_ph += hz * (float)n / fs;
            while (ab->osc_ph >= 1.0f) ab->osc_ph -= 1.0f;
            pos_tgt = 0.5f - 0.5f * flm_cosf(FLM_TAU * ab->osc_ph);
        } else {
            pos_tgt = (float)cfg_manual_pos * (1.0f / 127.0f);
        }
        float p0 = ab->cur_pos;
        ab->cur_pos += (pos_tgt - ab->cur_pos) * 0.30f;
        float dp = (ab->cur_pos - p0) / (float)n;
        float mp = p0;
        for (i = 0u; i < n; i++) {
            float fp = ph * (float)FL_MRD_N;
            uint32_t i0 = (uint32_t)fp & FL_MRD_MASK;
            uint32_t i1 = (i0 + 1u) & FL_MRD_MASK;
            float fr = fp - (float)(uint32_t)fp;
            float al0 = ab->wt_a_l[i0] + fr * (ab->wt_a_l[i1] - ab->wt_a_l[i0]);
            float bl0 = ab->wt_b_l[i0] + fr * (ab->wt_b_l[i1] - ab->wt_b_l[i0]);
            float ar0 = ab->wt_a_r[i0] + fr * (ab->wt_a_r[i1] - ab->wt_a_r[i0]);
            float br0 = ab->wt_b_r[i0] + fr * (ab->wt_b_r[i1] - ab->wt_b_r[i0]);
            float wl = al0 + mp * (bl0 - al0);
            float wr = ar0 + mp * (br0 - ar0);
            float ev_l = vs->wt_next_l[i0] + fr * (vs->wt_next_l[i1] - vs->wt_next_l[i0]);
            float ev_r = vs->wt_next_r[i0] + fr * (vs->wt_next_r[i1] - vs->wt_next_r[i0]);
            wl += ev_l * (0.18f * imp01);
            wr += ev_r * (0.18f * imp01);
            float mid = 0.5f * (wl + wr);
            float side = 0.5f * (wl - wr) * spread;
            lpl += lp_c * (flm_tanhf((mid + side) * 1.05f) - lpl);
            lpr += lp_c * (flm_tanhf((mid - side) * 1.05f) - lpr);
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
        vs->lp_l = flm_flush(lpl); vs->lp_r = flm_flush(lpr);
        vs->dc_lx = flm_flush(dclx); vs->dc_ly = flm_flush(dcly);
        vs->dc_rx = flm_flush(dcrx); vs->dc_ry = flm_flush(dcry);
        return;
    }

    for (i = 0u; i < n; i++) {
        float xf = xfade;
        if (xf > 1.0f) xf = 1.0f;
        float fp = ph * (float)FL_MRD_N;
        uint32_t i0 = (uint32_t)fp & FL_MRD_MASK;
        uint32_t i1 = (i0 + 1u) & FL_MRD_MASK;
        float fr = fp - (float)(uint32_t)fp;

        float pl0 = vs->wt_prev_l[i0] + fr * (vs->wt_prev_l[i1] - vs->wt_prev_l[i0]);
        float nl0 = vs->wt_next_l[i0] + fr * (vs->wt_next_l[i1] - vs->wt_next_l[i0]);
        float pr0 = vs->wt_prev_r[i0] + fr * (vs->wt_prev_r[i1] - vs->wt_prev_r[i0]);
        float nr0 = vs->wt_next_r[i0] + fr * (vs->wt_next_r[i1] - vs->wt_next_r[i0]);
        float wl = pl0 + xf * (nl0 - pl0);
        float wr = pr0 + xf * (nr0 - pr0);
        float al_b = ab->wt_a_l[i0] + fr * (ab->wt_a_l[i1] - ab->wt_a_l[i0]);
        float ar_b = ab->wt_a_r[i0] + fr * (ab->wt_a_r[i1] - ab->wt_a_r[i0]);
        float m_dep = flm_clampf(imp01 * imp01, 0.0f, 1.0f);
        wl = al_b + m_dep * (wl - al_b);
        wr = ar_b + m_dep * (wr - ar_b);

        float mid = 0.5f * (wl + wr);
        float side = 0.5f * (wl - wr) * spread;
        lpl += lp_c * (flm_tanhf((mid + side) * 1.05f) - lpl);
        lpr += lp_c * (flm_tanhf((mid - side) * 1.05f) - lpr);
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
    vs->lp_l = flm_flush(lpl); vs->lp_r = flm_flush(lpr);
    vs->dc_lx = flm_flush(dclx); vs->dc_ly = flm_flush(dcly);
    vs->dc_rx = flm_flush(dcrx); vs->dc_ry = flm_flush(dcry);
}

#ifdef __cplusplus
}
#endif

#endif /* FL_ORIG_MORPHO_RD_KERNEL_H */
