/* SPDX-License-Identifier: MPL-2.0 OR GPL-3.0-only */
/* FL-Provenance: ORIGINAL_SOLO_AUTHORED */
/* Pure C11 multi-instance kernel: #94 QUANTUM
 * 1D Time-Dependent Schrodinger Equation Synthesizer (64-pt complex SSFM).
 * Zero dependency on core.h, dsp_float.h, or any GPL shell; zero static globals. */
#ifndef FL_ORIG_QUANTUM_KERNEL_H
#define FL_ORIG_QUANTUM_KERNEL_H

#include "../fl_orig_dsp.h"

#ifdef __cplusplus
extern "C" {
#endif

#define FL_QNT_N     64u
#define FL_QNT_MASK  (FL_QNT_N - 1u)
#define FL_QNT_N_POT 6u

typedef struct {
    float re[FL_QNT_N];
    float im[FL_QNT_N];
    float wt_l[FL_QNT_N];
    float wt_r[FL_QNT_N];
    float pot_c[FL_QNT_N];
    float pot_s[FL_QNT_N];
    float kin_c[FL_QNT_N];
    float kin_s[FL_QNT_N];
    float ph;
    float dc_lx, dc_ly, dc_rx, dc_ry;
    float lp_l, lp_r;
    float f0;
    float vel_g;
    uint32_t ssfm_div;
    uint32_t pot_cached;
    uint8_t active;
} fl_qnt_voice_t;

static inline void fl_qnt_fft64(float *re, float *im, int dir)
{
    uint32_t i, j = 0u, len, half;
    for (i = 0u; i < FL_QNT_N; i++) {
        if (i < j) {
            float tr = re[i]; re[i] = re[j]; re[j] = tr;
            float ti = im[i]; im[i] = im[j]; im[j] = ti;
        }
        uint32_t m = FL_QNT_N >> 1;
        while (m >= 1u && (j & m)) { j ^= m; m >>= 1; }
        j |= m;
    }
    for (len = 2u; len <= FL_QNT_N; len <<= 1) {
        half = len >> 1;
        float ang = (dir > 0 ? -1.0f : 1.0f) * (1.0f / (float)len);
        float wmr = flm_sin_turns(ang + 0.25f);
        float wmi = flm_sin_turns(ang);
        for (i = 0u; i < FL_QNT_N; i += len) {
            float wr = 1.0f, wi = 0.0f;
            for (j = 0u; j < half; j++) {
                uint32_t a = i + j, b = a + half;
                float tr = wr * re[b] - wi * im[b];
                float ti = wr * im[b] + wi * re[b];
                re[b] = re[a] - tr; im[b] = im[a] - ti;
                re[a] += tr; im[a] += ti;
                float nw = wr * wmr - wi * wmi;
                wi = wr * wmi + wi * wmr;
                wr = nw;
            }
        }
    }
    if (dir < 0) {
        const float inv = 1.0f / (float)FL_QNT_N;
        for (i = 0u; i < FL_QNT_N; i++) { re[i] *= inv; im[i] *= inv; }
    }
}

static inline void fl_qnt_build_ops(fl_qnt_voice_t *vs, uint32_t pot_type, float depth01, float dt_scl)
{
    uint32_t i;
    float d = 0.35f + 2.4f * depth01;
    for (i = 0u; i < FL_QNT_N; i++) {
        float x = ((float)i - 32.0f) * (1.0f / 16.0f);
        float V = 0.0f;
        switch (pot_type % FL_QNT_N_POT) {
        case 0u: V = 0.5f * x * x; break;
        case 1u: V = 0.32f * (x * x - 1.15f) * (x * x - 1.15f); break;
        case 2u: V = 0.18f * x * x * x * x; break;
        case 3u: V = 0.65f * (0.5f + 0.5f * flm_cosf(x * 9.424778f)); break;
        case 4u: V = 0.25f * x * x + 6.5f * flm_expf(-x * x * 12.0f); break;
        default: V = -0.85f / flm_sqrtf(x * x + 0.18f) + 0.85f; break;
        }
        float th_v = -0.5f * V * d * dt_scl * (1.0f / FLM_TAU);
        vs->pot_c[i] = flm_sin_turns(th_v + 0.25f);
        vs->pot_s[i] = flm_sin_turns(th_v);
        int32_t kk = (i < FL_QNT_N / 2u) ? (int32_t)i : (int32_t)i - (int32_t)FL_QNT_N;
        float k_f = (float)kk * 0.22f;
        float th_k = -0.5f * k_f * k_f * dt_scl * (1.0f / FLM_TAU);
        vs->kin_c[i] = flm_sin_turns(th_k + 0.25f);
        vs->kin_s[i] = flm_sin_turns(th_k);
    }
}

static inline void fl_qnt_step_ssfm(fl_qnt_voice_t *vs, float fs, float bright01)
{
    uint32_t i;
    for (i = 0u; i < FL_QNT_N; i++) {
        float rr = vs->re[i] * vs->pot_c[i] - vs->im[i] * vs->pot_s[i];
        float ii = vs->re[i] * vs->pot_s[i] + vs->im[i] * vs->pot_c[i];
        vs->re[i] = rr; vs->im[i] = ii;
    }
    fl_qnt_fft64(vs->re, vs->im, +1);
    for (i = 0u; i < FL_QNT_N; i++) {
        float rr = vs->re[i] * vs->kin_c[i] - vs->im[i] * vs->kin_s[i];
        float ii = vs->re[i] * vs->kin_s[i] + vs->im[i] * vs->kin_c[i];
        vs->re[i] = rr; vs->im[i] = ii;
    }
    fl_qnt_fft64(vs->re, vs->im, -1);
    float norm2 = 0.0f;
    for (i = 0u; i < FL_QNT_N; i++) {
        float rr = vs->re[i] * vs->pot_c[i] - vs->im[i] * vs->pot_s[i];
        float ii = vs->re[i] * vs->pot_s[i] + vs->im[i] * vs->pot_c[i];
        vs->re[i] = rr; vs->im[i] = ii;
        norm2 += rr * rr + ii * ii;
    }
    float inv_n = (norm2 > 1e-6f) ? (1.0f / flm_sqrtf(norm2)) : 1.0f;
    float mean_l = 0.0f, mean_r = 0.0f;
    for (i = 0u; i < FL_QNT_N; i++) {
        vs->re[i] *= inv_n;
        vs->im[i] *= inv_n;
        uint32_t ip = (i + 1u) & FL_QNT_MASK, im = (i - 1u) & FL_QNT_MASK;
        float d_re = 0.5f * (vs->re[ip] - vs->re[im]);
        float d_im = 0.5f * (vs->im[ip] - vs->im[im]);
        float J = vs->re[i] * d_im - vs->im[i] * d_re;
        float rho = (vs->re[i] * vs->re[i] + vs->im[i] * vs->im[i]) - (1.0f / (float)FL_QNT_N);
        float wl = vs->re[i] * 3.4f + bright01 * (J * 5.2f + rho * 8.5f);
        float wr = vs->im[i] * 3.4f + bright01 * (-J * 5.2f + rho * 8.5f);
        vs->wt_l[i] = wl; mean_l += wl;
        vs->wt_r[i] = wr; mean_r += wr;
    }
    mean_l *= (1.0f / (float)FL_QNT_N);
    mean_r *= (1.0f / (float)FL_QNT_N);
    for (i = 0u; i < FL_QNT_N; i++) {
        vs->wt_l[i] -= mean_l;
        vs->wt_r[i] -= mean_r;
    }
    if (vs->f0 > 350.0f) {
        int32_t k_max = (int32_t)((0.44f * fs) / vs->f0);
        if (k_max < 1) k_max = 1;
        if (k_max < (int32_t)(FL_QNT_N / 2u)) {
            float fl[FL_QNT_N], fi[FL_QNT_N], fr[FL_QNT_N], fri[FL_QNT_N];
            for (i = 0u; i < FL_QNT_N; i++) {
                fl[i] = vs->wt_l[i]; fi[i] = 0.0f;
                fr[i] = vs->wt_r[i]; fri[i] = 0.0f;
            }
            fl_qnt_fft64(fl, fi, +1);
            fl_qnt_fft64(fr, fri, +1);
            for (i = (uint32_t)(k_max + 1); i < FL_QNT_N - (uint32_t)k_max; i++) {
                fl[i] = fi[i] = fr[i] = fri[i] = 0.0f;
            }
            fl_qnt_fft64(fl, fi, -1);
            fl_qnt_fft64(fr, fri, -1);
            for (i = 0u; i < FL_QNT_N; i++) {
                vs->wt_l[i] = fl[i];
                vs->wt_r[i] = fr[i];
            }
        }
    }
}

static inline void fl_qnt_note_on(fl_qnt_voice_t *vs, const int16_t p[8], float fs, uint8_t note, uint8_t vel)
{
    uint32_t pot   = (uint32_t)flm_clampi(p[0], 0, (int32_t)(FL_QNT_N_POT - 1u));
    float depth01  = (float)flm_clampi(p[1], 0, 127) * (1.0f / 127.0f);
    float width01  = (float)flm_clampi(p[2], 0, 127) * (1.0f / 127.0f);
    float mom01    = (float)flm_clampi(p[3], 0, 127) * (1.0f / 127.0f);
    float speed01  = (float)flm_clampi(p[4], 0, 127) * (1.0f / 127.0f);
    float bright01 = (float)flm_clampi(p[5], 0, 127) * (1.0f / 127.0f);

    float sigma = 0.20f + 0.65f * width01;
    float x0 = -0.55f + 1.1f * ((float)(note % 12u) * (1.0f / 11.0f)) * 0.35f;
    float k0 = (mom01 - 0.5f) * 4.2f;
    float norm2 = 0.0f;
    uint32_t i;
    for (i = 0u; i < FL_QNT_N; i++) {
        float x = ((float)i - 32.0f) * (1.0f / 16.0f);
        float dx = x - x0;
        float env = 0.0f, ph_w = k0 * dx;
        switch (pot % FL_QNT_N_POT) {
        case 0u: {
            float r = dx / sigma;
            env = flm_expf(-0.5f * r * r);
            break;
        }
        case 1u: {
            float dl = (x + 0.95f) / sigma;
            float dr = (x - 0.95f) / (sigma * 0.85f);
            env = flm_expf(-0.5f * dl * dl) + 0.28f * flm_expf(-0.5f * dr * dr);
            ph_w = k0 * (x + 0.95f);
            break;
        }
        case 2u: {
            float r = dx / (sigma * 0.85f);
            float r2 = r * r;
            env = flm_expf(-0.65f * r2 * r2);
            break;
        }
        case 3u: {
            float r = x / (sigma * 1.35f);
            env = flm_expf(-0.5f * r * r) * flm_cosf(x * 9.424778f);
            ph_w = k0 * x * 0.75f;
            break;
        }
        case 4u: {
            float db = (x + 1.05f) / (sigma * 0.72f);
            env = flm_expf(-0.5f * db * db);
            ph_w = (k0 * 1.45f + 0.85f) * (x + 1.05f);
            break;
        }
        default: {
            float ax = dx < 0.0f ? -dx : dx;
            env = (1.0f - 2.2f * dx * dx) * flm_expf(-ax / (sigma * 0.78f));
            break;
        }
        }
        vs->re[i] = env * flm_sin_turns(ph_w + 0.25f);
        vs->im[i] = env * flm_sin_turns(ph_w);
        norm2 += vs->re[i] * vs->re[i] + vs->im[i] * vs->im[i];
    }
    float inv_n = (norm2 > 1e-6f) ? (1.0f / flm_sqrtf(norm2)) : 1.0f;
    for (i = 0u; i < FL_QNT_N; i++) { vs->re[i] *= inv_n; vs->im[i] *= inv_n; }

    vs->f0 = 440.0f * flm_exp2f(((float)note - 69.0f) * (1.0f / 12.0f));
    fl_qnt_build_ops(vs, pot, depth01, 0.14f + 0.42f * speed01);
    vs->pot_cached = ((pot & 7u) << 16) | (((uint32_t)flm_clampi(p[1], 0, 127) >> 2) << 8) | ((uint32_t)flm_clampi(p[4], 0, 127) >> 2);
    fl_qnt_step_ssfm(vs, fs, bright01);
    vs->vel_g = 0.30f + 0.70f * ((float)(vel ? vel : 100u) * (1.0f / 127.0f));
    vs->ph = 0.0f;
    vs->ssfm_div = 0u;
    vs->dc_lx = vs->dc_ly = vs->dc_rx = vs->dc_ry = 0.0f;
    vs->lp_l = vs->lp_r = 0.0f;
    vs->active = 1u;
}

static inline void fl_qnt_render_f32(
    fl_qnt_voice_t *vs,
    const fl_orig_voice_in_t *in,
    float a0,
    float a1,
    float tgt_hz,
    float cut_mod,
    float shp_mod,
    float *out_l,
    float *out_r,
    uint32_t n)
{
    if (!vs || !vs->active || !in || !out_l || !out_r || n == 0u) return;
    if (a0 <= 1e-6f && a1 <= 1e-6f && !in->gate) return;

    float fs = in->sample_rate > 1000.0f ? in->sample_rate : 44100.0f;
    uint32_t pot   = (uint32_t)flm_clampi(in->p[0], 0, (int32_t)(FL_QNT_N_POT - 1u));
    float depth01  = (float)flm_clampi(in->p[1], 0, 127) * (1.0f / 127.0f);
    float speed01  = (float)flm_clampi(in->p[4], 0, 127) * (1.0f / 127.0f);
    float bright01 = (float)flm_clampi(in->p[5], 0, 127) * (1.0f / 127.0f);
    float tilt01   = (float)flm_clampi(in->p[6], 0, 127) * (1.0f / 127.0f);
    float spread   = (float)flm_clampi(in->p[7], 0, 127) * (1.0f / 127.0f);

    float da = (a1 - a0) / (float)n;
    float gain_cur = a0 * vs->vel_g;
    float gain_step = da * vs->vel_g;

    uint32_t op_key = ((pot & 7u) << 16) | (((uint32_t)flm_clampi(in->p[1], 0, 127) >> 2) << 8) | ((uint32_t)flm_clampi(in->p[4], 0, 127) >> 2);
    if (op_key != vs->pot_cached) {
        fl_qnt_build_ops(vs, pot, depth01, 0.14f + 0.42f * speed01);
        vs->pot_cached = op_key;
    }

    uint32_t div_tgt = (uint32_t)(10u + (uint32_t)((1.0f - speed01) * 32.0f));
    float brt_eff = flm_clampf(bright01 + cut_mod, 0.0f, 1.0f);
    float tilt_eff = flm_clampf(tilt01 + shp_mod, 0.0f, 1.0f);
    float old_l[FL_QNT_N], old_r[FL_QNT_N];
    int did_step = 0;
    vs->ssfm_div++;
    if (vs->ssfm_div >= div_tgt) {
        vs->ssfm_div = 0u;
        memcpy(old_l, vs->wt_l, sizeof(old_l));
        memcpy(old_r, vs->wt_r, sizeof(old_r));
        fl_qnt_step_ssfm(vs, fs, brt_eff);
        did_step = 1;
    }

    float f0 = (tgt_hz > 20.0f && tgt_hz < 6000.0f) ? tgt_hz : vs->f0;
    float dt = f0 / fs;
    float ph = vs->ph;
    float dclx = vs->dc_lx, dcly = vs->dc_ly, dcrx = vs->dc_rx, dcry = vs->dc_ry;
    float lpl = vs->lp_l, lpr = vs->lp_r;
    float tilt_lp_c = (tilt_eff < 0.5f) ? (0.14f + 1.72f * tilt_eff) : 1.0f;
    float tilt_hp_g = (tilt_eff > 0.5f) ? ((tilt_eff - 0.5f) * 2.70f) : 0.0f;
    float inv_n = 1.0f / (float)n;
    uint32_t i;
    for (i = 0u; i < n; i++) {
        float fp = ph * (float)FL_QNT_N;
        uint32_t i0 = (uint32_t)fp & FL_QNT_MASK;
        uint32_t i1 = (i0 + 1u) & FL_QNT_MASK;
        float fr = fp - (float)(uint32_t)fp;
        float wl = vs->wt_l[i0] + fr * (vs->wt_l[i1] - vs->wt_l[i0]);
        float wr = vs->wt_r[i0] + fr * (vs->wt_r[i1] - vs->wt_r[i0]);
        if (did_step) {
            float ol = old_l[i0] + fr * (old_l[i1] - old_l[i0]);
            float or_ = old_r[i0] + fr * (old_r[i1] - old_r[i0]);
            float xf = (float)i * inv_n;
            wl = ol + xf * (wl - ol);
            wr = or_ + xf * (wr - or_);
        }
        float mid = 0.5f * (wl + wr);
        float side = 0.5f * (wl - wr) * spread;
        float sl_in = mid + side;
        float sr_in = mid - side;
        lpl += tilt_lp_c * (sl_in - lpl);
        lpr += tilt_lp_c * (sr_in - lpr);
        if (tilt_hp_g > 0.0f) {
            float hp_l = sl_in - lpl;
            float hp_r = sr_in - lpr;
            sl_in = sl_in + hp_l * tilt_hp_g;
            sr_in = sr_in + hp_r * tilt_hp_g;
        } else {
            sl_in = lpl;
            sr_in = lpr;
        }
        float sl = flm_tanhf(sl_in * 1.15f) * 0.85f;
        float sr = flm_tanhf(sr_in * 1.15f) * 0.85f;
        float yl = sl - dclx + 0.996f * dcly; dclx = sl; dcly = yl;
        float yr = sr - dcrx + 0.996f * dcry; dcrx = sr; dcry = yr;
        out_l[i] += yl * gain_cur;
        out_r[i] += yr * gain_cur;
        gain_cur += gain_step;
        ph += dt;
        if (ph >= 1.0f) ph -= 1.0f;
    }
    vs->ph = ph;
    vs->lp_l = flm_flush(lpl); vs->lp_r = flm_flush(lpr);
    vs->dc_lx = flm_flush(dclx); vs->dc_ly = flm_flush(dcly);
    vs->dc_rx = flm_flush(dcrx); vs->dc_ry = flm_flush(dcry);
}

#ifdef __cplusplus
}
#endif

#endif /* FL_ORIG_QUANTUM_KERNEL_H */
