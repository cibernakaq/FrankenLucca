/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * #94 QUANTUM (ENG_QUANTUM, ENGI_QUANTUM = 94u) — v5.30
 * Clean-room 1D Time-Dependent Schrodinger Equation Synthesizer:
 *   - Unitary 64-point complex Split-Step Fourier Method (SSFM):
 *       psi <- exp(-i V(x) dt/2) * IFFT(exp(-i k^2 dt) * FFT(exp(-i V(x) dt/2) * psi))
 *   - Strictly energy-conserving (||psi|| = 1 -> impossible to diverge or blow up)
 *   - 6 sculptable quantum potentials: HARMONIC, DBL WELL, QUARTIC, LATTICE, BARRIER, COULOMB
 *   - Physical stereo field derived from probability current J(x) = Im(psi* dpsi/dx)
 *   - Zero heap, zero libm/Android/Win headers, native stereo float32 via ENG_RENDER_F32. */
#ifndef UNLEASHED_ENG_QUANTUM_C
#define UNLEASHED_ENG_QUANTUM_C

#include "../ul_dsp_compat.h"
#include "../../fl_simd.h"

#ifndef ENGI_QUANTUM
#define ENGI_QUANTUM 94u
#endif

#define QNT_POLY      8u
#define QNT_N         64u
#define QNT_MASK      (QNT_N - 1u)
#define QNT_N_POT     6u
#define QNT_N_PRESETS 24u

static const char *const N_QNT_POT[] = {
    "HARMONIC", "DBL WELL", "QUARTIC", "LATTICE", "BARRIER", "COULOMB", 0
};

typedef struct {
    float re[QNT_N];
    float im[QNT_N];
    float wt_l[QNT_N];
    float wt_r[QNT_N];
    float pot_c[QNT_N];
    float pot_s[QNT_N];
    float kin_c[QNT_N];
    float kin_s[QNT_N];
    float ph;
    float dc_lx, dc_ly, dc_rx, dc_ry;
    float lp_l, lp_r;
    float f0;
    float vel_g;
    uint32_t ssfm_div;
    uint32_t pot_cached;
    uint8_t active;
} qnt_voice_t;

typedef struct {
    qnt_voice_t v[QNT_POLY];
} qnt_mem_t;

ENG_MEM_FITS("QUANTUM", sizeof(qnt_mem_t));
_Static_assert(sizeof(qnt_mem_t) <= 34816u, "QUANTUM state over ENG_MEM_PART");

/* In-place 64-point radix-2 Cooley-Tukey FFT (dir = +1 forward, -1 inverse) */
static void qnt_fft64(float *re, float *im, int dir)
{
    uint32_t i, j = 0u, len, half;
    for (i = 0u; i < QNT_N; i++) {
        if (i < j) {
            float tr = re[i]; re[i] = re[j]; re[j] = tr;
            float ti = im[i]; im[i] = im[j]; im[j] = ti;
        }
        uint32_t m = QNT_N >> 1;
        while (m >= 1u && (j & m)) { j ^= m; m >>= 1; }
        j |= m;
    }
    for (len = 2u; len <= QNT_N; len <<= 1) {
        half = len >> 1;
        float ang = (dir > 0 ? -1.0f : 1.0f) * (1.0f / (float)len);
        float wmr = fm_sin_turns(ang + 0.25f);
        float wmi = fm_sin_turns(ang);
        for (i = 0u; i < QNT_N; i += len) {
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
        const float inv = 1.0f / (float)QNT_N;
        for (i = 0u; i < QNT_N; i++) { re[i] *= inv; im[i] *= inv; }
    }
}

static void qnt_build_ops(qnt_voice_t *vs, uint32_t pot_type, float depth01, float dt_scl)
{
    uint32_t i;
    float d = 0.35f + 2.4f * depth01;
    for (i = 0u; i < QNT_N; i++) {
        float x = ((float)i - 32.0f) * (1.0f / 16.0f); /* [-2..2] */
        float V = 0.0f;
        switch (pot_type % QNT_N_POT) {
        case 0u: V = 0.5f * x * x; break;                                   /* HARMONIC */
        case 1u: V = 0.32f * (x * x - 1.15f) * (x * x - 1.15f); break;      /* DBL WELL */
        case 2u: V = 0.18f * x * x * x * x; break;                          /* QUARTIC */
        case 3u: V = 0.65f * (0.5f + 0.5f * fm_cosf(x * 9.424778f)); break; /* LATTICE */
        case 4u: V = 0.25f * x * x + 6.5f * fm_expf(-x * x * 12.0f); break;  /* BARRIER: tall tunnel barrier vs k0^2/2 */
        default: V = -0.85f / fm_sqrtf(x * x + 0.18f) + 0.85f; break;       /* COULOMB */
        }
        float th_v = -0.5f * V * d * dt_scl * (1.0f / 6.2831853f);
        vs->pot_c[i] = fm_sin_turns(th_v + 0.25f);
        vs->pot_s[i] = fm_sin_turns(th_v);
        int32_t kk = (i < QNT_N / 2u) ? (int32_t)i : (int32_t)i - (int32_t)QNT_N;
        float k_f = (float)kk * 0.22f;
        float th_k = -0.5f * k_f * k_f * dt_scl * (1.0f / 6.2831853f);
        vs->kin_c[i] = fm_sin_turns(th_k + 0.25f);
        vs->kin_s[i] = fm_sin_turns(th_k);
    }
}

static void qnt_step_ssfm(qnt_voice_t *vs, float bright01)
{
    uint32_t i;
    /* Half-step potential phase rotation */
    for (i = 0u; i < QNT_N; i++) {
        float rr = vs->re[i] * vs->pot_c[i] - vs->im[i] * vs->pot_s[i];
        float ii = vs->re[i] * vs->pot_s[i] + vs->im[i] * vs->pot_c[i];
        vs->re[i] = rr; vs->im[i] = ii;
    }
    qnt_fft64(vs->re, vs->im, +1);
    /* Full-step kinetic dispersion phase rotation */
    for (i = 0u; i < QNT_N; i++) {
        float rr = vs->re[i] * vs->kin_c[i] - vs->im[i] * vs->kin_s[i];
        float ii = vs->re[i] * vs->kin_s[i] + vs->im[i] * vs->kin_c[i];
        vs->re[i] = rr; vs->im[i] = ii;
    }
    qnt_fft64(vs->re, vs->im, -1);
    /* Half-step potential + gentle unitarity renorm */
    float norm2 = 0.0f;
    for (i = 0u; i < QNT_N; i++) {
        float rr = vs->re[i] * vs->pot_c[i] - vs->im[i] * vs->pot_s[i];
        float ii = vs->re[i] * vs->pot_s[i] + vs->im[i] * vs->pot_c[i];
        vs->re[i] = rr; vs->im[i] = ii;
        norm2 += rr * rr + ii * ii;
    }
    float inv_n = (norm2 > 1e-6f) ? (1.0f / fm_sqrtf(norm2)) : 1.0f;
    float mean_l = 0.0f, mean_r = 0.0f;
    for (i = 0u; i < QNT_N; i++) {
        vs->re[i] *= inv_n;
        vs->im[i] *= inv_n;
        /* Readout wave: real psi + mild probability density |psi|^2 + stereo probability current J(x) */
        uint32_t ip = (i + 1u) & QNT_MASK, im = (i - 1u) & QNT_MASK;
        float d_re = 0.5f * (vs->re[ip] - vs->re[im]);
        float d_im = 0.5f * (vs->im[ip] - vs->im[im]);
        float J = vs->re[i] * d_im - vs->im[i] * d_re; /* probability current */
        float rho = (vs->re[i] * vs->re[i] + vs->im[i] * vs->im[i]) - (1.0f / (float)QNT_N); /* interference fringes */
        float wl = vs->re[i] * 3.4f + bright01 * (J * 5.2f + rho * 8.5f);
        float wr = vs->im[i] * 3.4f + bright01 * (-J * 5.2f + rho * 8.5f);
        vs->wt_l[i] = wl; mean_l += wl;
        vs->wt_r[i] = wr; mean_r += wr;
    }
    mean_l *= (1.0f / (float)QNT_N);
    mean_r *= (1.0f / (float)QNT_N);
    for (i = 0u; i < QNT_N; i++) {
        vs->wt_l[i] -= mean_l;
        vs->wt_r[i] -= mean_r;
    }
    /* 64-pt FFT harmonic cutoff bandlimiting for high notes (zero aliasing above 0.44*FS) */
    if (vs->f0 > 350.0f) {
        int32_t k_max = (int32_t)((0.44f * (float)FS) / vs->f0);
        if (k_max < 1) k_max = 1;
        if (k_max < (int32_t)(QNT_N / 2u)) {
            float fl[QNT_N], fi[QNT_N], fr[QNT_N], fri[QNT_N];
            for (i = 0u; i < QNT_N; i++) {
                fl[i] = vs->wt_l[i]; fi[i] = 0.0f;
                fr[i] = vs->wt_r[i]; fri[i] = 0.0f;
            }
            qnt_fft64(fl, fi, +1);
            qnt_fft64(fr, fri, +1);
            for (i = (uint32_t)(k_max + 1); i < QNT_N - (uint32_t)k_max; i++) {
                fl[i] = fi[i] = fr[i] = fri[i] = 0.0f;
            }
            qnt_fft64(fl, fi, -1);
            qnt_fft64(fr, fri, -1);
            for (i = 0u; i < QNT_N; i++) {
                vs->wt_l[i] = fl[i];
                vs->wt_r[i] = fr[i];
            }
        }
    }
}

static void qnt_note_on(track_t *t, voice_t *v)
{
    uint32_t p = (uint32_t)(t - trk);
    uint32_t vi = (uint32_t)(v - t->v) % QNT_POLY;
    if (p >= NPART) return;
    qnt_mem_t *mem = (qnt_mem_t *)ENG_MEM(p);
    qnt_voice_t *vs = &mem->v[vi];
    uint32_t pot   = (uint32_t)clamp(t->p[P_E0], 0, (int32_t)(QNT_N_POT - 1u));
    float depth01  = (float)clamp(t->p[P_E1], 0, 127) * (1.0f / 127.0f);
    float width01  = (float)clamp(t->p[P_E2], 0, 127) * (1.0f / 127.0f);
    float mom01    = (float)clamp(t->p[P_E3], 0, 127) * (1.0f / 127.0f);
    float speed01  = (float)clamp(t->p[P_E4], 0, 127) * (1.0f / 127.0f);
    float bright01 = (float)clamp(t->p[P_E5], 0, 127) * (1.0f / 127.0f);

    /* v5.39: Potential-specific initial wavefunctions for unmistakable acoustic separation */
    float sigma = 0.20f + 0.65f * width01;
    float x0 = -0.55f + 1.1f * ((float)(v->note % 12u) * (1.0f / 11.0f)) * 0.35f;
    float k0 = (mom01 - 0.5f) * 4.2f;
    float norm2 = 0.0f;
    uint32_t i;
    for (i = 0u; i < QNT_N; i++) {
        float x = ((float)i - 32.0f) * (1.0f / 16.0f);
        float dx = x - x0;
        float env = 0.0f, ph_w = k0 * dx;
        switch (pot % QNT_N_POT) {
        case 0u: { /* HARMONIC: smooth displaced Gaussian coherent state */
            float r = dx / sigma;
            env = fm_expf(-0.5f * r * r);
            break;
        }
        case 1u: { /* DBL WELL: asymmetric left-well + right-well tunnel lobe -> beating */
            float dl = (x + 0.95f) / sigma;
            float dr = (x - 0.95f) / (sigma * 0.85f);
            env = fm_expf(-0.5f * dl * dl) + 0.28f * fm_expf(-0.5f * dr * dr);
            ph_w = k0 * (x + 0.95f);
            break;
        }
        case 2u: { /* QUARTIC: steep narrow super-Gaussian exp(-(dx/s)^4) -> rich odd/even harmonics */
            float r = dx / (sigma * 0.85f);
            float r2 = r * r;
            env = fm_expf(-0.65f * r2 * r2);
            break;
        }
        case 3u: { /* LATTICE: Bloch periodic standing wave cos(3*pi*x)*g -> band-gap organ/woody */
            float r = x / (sigma * 1.35f);
            env = fm_expf(-0.5f * r * r) * fm_cosf(x * 9.424778f);
            ph_w = k0 * x * 0.75f;
            break;
        }
        case 4u: { /* BARRIER: sharp high-momentum incident packet colliding with V0=6.5 */
            float db = (x + 1.05f) / (sigma * 0.72f);
            env = fm_expf(-0.5f * db * db);
            ph_w = (k0 * 1.45f + 0.85f) * (x + 1.05f);
            break;
        }
        default: { /* COULOMB: radial Rydberg 2-node orbital (1 - 2.2*dx^2) * exp(-|dx|/s) -> glassy cusp */
            float ax = dx < 0.0f ? -dx : dx;
            env = (1.0f - 2.2f * dx * dx) * fm_expf(-ax / (sigma * 0.78f));
            break;
        }
        }
        vs->re[i] = env * fm_sin_turns(ph_w + 0.25f);
        vs->im[i] = env * fm_sin_turns(ph_w);
        norm2 += vs->re[i] * vs->re[i] + vs->im[i] * vs->im[i];
    }
    float inv_n = (norm2 > 1e-6f) ? (1.0f / fm_sqrtf(norm2)) : 1.0f;
    for (i = 0u; i < QNT_N; i++) { vs->re[i] *= inv_n; vs->im[i] *= inv_n; }

    vs->f0 = 440.0f * fm_exp2f(((float)v->note - 69.0f) * (1.0f / 12.0f));
    qnt_build_ops(vs, pot, depth01, 0.14f + 0.42f * speed01);
    vs->pot_cached = ((pot & 7u) << 16) | (((uint32_t)clamp(t->p[P_E1], 0, 127) >> 2) << 8) | ((uint32_t)clamp(t->p[P_E4], 0, 127) >> 2);
    qnt_step_ssfm(vs, bright01);
    vs->vel_g = 0.30f + 0.70f * ((float)(v->vel ? v->vel : 100u) * (1.0f / 127.0f));
    vs->ph = 0.0f;
    vs->ssfm_div = 0u;
    vs->dc_lx = vs->dc_ly = vs->dc_rx = vs->dc_ry = 0.0f;
    vs->lp_l = vs->lp_r = 0.0f;
    vs->active = 1u;
}

static void quantum_render_f32(track_t *t, voice_t *v, float *out_l, float *out_r, uint32_t n, const vmod_t *m)
{
    uint32_t p = (uint32_t)(t - trk);
    uint32_t vi = (uint32_t)(v - t->v) % QNT_POLY;
    if (p >= NPART || !out_l || !out_r || n == 0u || n > CTL) return;
    qnt_mem_t *mem = (qnt_mem_t *)ENG_MEM(p);
    qnt_voice_t *vs = &mem->v[vi];
    if (!vs->active) return;

    uint32_t pot   = (uint32_t)clamp(t->p[P_E0], 0, (int32_t)(QNT_N_POT - 1u));
    float depth01  = (float)clamp(t->p[P_E1], 0, 127) * (1.0f / 127.0f);
    float speed01  = (float)clamp(t->p[P_E4], 0, 127) * (1.0f / 127.0f);
    float bright01 = (float)clamp(t->p[P_E5], 0, 127) * (1.0f / 127.0f);
    float tilt01   = (float)clamp(t->p[P_E6], 0, 127) * (1.0f / 127.0f);
    float spread   = (float)clamp(t->p[P_E7], 0, 127) * (1.0f / 127.0f);

    float a0 = m ? ((float)m->amp0 * (1.0f / 32768.0f)) : 1.0f;
    float a1 = m ? ((float)m->amp1 * (1.0f / 32768.0f)) : a0;
    float da = (a1 - a0) / (float)n;
    float gain_cur = a0 * vs->vel_g;
    float gain_step = da * vs->vel_g;
    if (a0 <= 1e-6f && a1 <= 1e-6f && !v->gate) return;

    uint32_t op_key = ((pot & 7u) << 16) | (((uint32_t)clamp(t->p[P_E1], 0, 127) >> 2) << 8) | ((uint32_t)clamp(t->p[P_E4], 0, 127) >> 2);
    if (op_key != vs->pot_cached) {
        qnt_build_ops(vs, pot, depth01, 0.14f + 0.42f * speed01);
        vs->pot_cached = op_key;
    }

    /* v5.38: preserve prior wt before SSFM step for click-free linear wavetable crossfade (15-80 Hz) */
    float prev_l[QNT_N], prev_r[QNT_N];
    float k_xf = 0.0f;
    (void)prev_l; (void)prev_r; (void)k_xf;
    /* Evolve Schrodinger wavepacket smoothly every 10..42 blocks (~15..75 Hz) instead of 459..689 Hz buzz */
    uint32_t div_tgt = (uint32_t)(10u + (uint32_t)((1.0f - speed01) * 32.0f));
    float cut_mod = m ? ((float)m->cutoff * (0.45f / (127.0f * 256.0f))) : 0.0f;
    float shp_mod = m ? ((float)(m->shape - (64 << 8)) * (0.40f / 16384.0f)) : 0.0f;
    float brt_eff = fm_clampf(bright01 + cut_mod, 0.0f, 1.0f);
    float tilt_eff = fm_clampf(tilt01 + shp_mod, 0.0f, 1.0f);
    float old_l[QNT_N], old_r[QNT_N];
    int did_step = 0;
    vs->ssfm_div++;
    if (vs->ssfm_div >= div_tgt) {
        vs->ssfm_div = 0u;
        memcpy(old_l, vs->wt_l, sizeof(old_l));
        memcpy(old_r, vs->wt_r, sizeof(old_r));
        qnt_step_ssfm(vs, brt_eff);
        did_step = 1;
    }

    float f0 = vs->f0;
    if (m && m->inc > 0u) {
        float tgt = (float)m->inc * ((float)FS / 4294967296.0f);
        if (tgt > 20.0f && tgt < 6000.0f) f0 = tgt;
    }
    float dt = f0 / (float)FS;
    float ph = vs->ph;
    float dclx = vs->dc_lx, dcly = vs->dc_ly, dcrx = vs->dc_rx, dcry = vs->dc_ry;
    float lpl = vs->lp_l, lpr = vs->lp_r;
    /* v5.39: True bold 1-pole LP/HP spectral tilt from P_E6 (full 0..127 range active) */
    float tilt_lp_c = (tilt_eff < 0.5f) ? (0.14f + 1.72f * tilt_eff) : 1.0f;
    float tilt_hp_g = (tilt_eff > 0.5f) ? ((tilt_eff - 0.5f) * 2.70f) : 0.0f;
    float inv_n = 1.0f / (float)n;
    uint32_t i;
    for (i = 0u; i < n; i++) {
        float fp = ph * (float)QNT_N;
        uint32_t i0 = (uint32_t)fp & QNT_MASK;
        uint32_t i1 = (i0 + 1u) & QNT_MASK;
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
        /* True dedicated LP/HP spectral tilt (warm dark sub -> crisp glassy shimmer) */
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
        float sl = fm_tanhf(sl_in * 1.15f) * 0.85f;
        float sr = fm_tanhf(sr_in * 1.15f) * 0.85f;
        float yl = sl - dclx + 0.996f * dcly; dclx = sl; dcly = yl;
        float yr = sr - dcrx + 0.996f * dcry; dcrx = sr; dcry = yr;
        out_l[i] += yl * gain_cur;
        out_r[i] += yr * gain_cur;
        gain_cur += gain_step;
        ph += dt;
        if (ph >= 1.0f) ph -= 1.0f;
    }
    vs->ph = ph;
    vs->lp_l = fm_flush(lpl); vs->lp_r = fm_flush(lpr);
    vs->dc_lx = fm_flush(dclx); vs->dc_ly = fm_flush(dcly);
    vs->dc_rx = fm_flush(dcrx); vs->dc_ry = fm_flush(dcry);
}

static void qnt_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    float fl[CTL], fr[CTL];
    uint32_t i;
    if (!out || n == 0u || n > CTL) return;
    memset(fl, 0, n * sizeof(float));
    memset(fr, 0, n * sizeof(float));
    quantum_render_f32(t, v, fl, fr, n, m);
    for (i = 0u; i < n; i++)
        out[i] += clamp((int32_t)(0.5f * (fl[i] + fr[i]) * 32768.0f), -32767, 32767);
}

/* 24 ALL-CAPS English Factory Presets (alphabetical, v5.39 full TILT 8..118 + distinct roles) */
static const preset_t QNT_PRESETS[QNT_N_PRESETS] = {
    { "ATOMIC COULOMB",  { 5,  84,  28,  86,  62,  92, 102, 104 }, {  0, 88,  46, 70 }, 18, 0, FX(0, 26, 30, 76), PAT(5) },
    { "BARRIER ECHO",    { 4, 106,  22, 114,  88, 104,  92, 108 }, {  2, 82,  64, 62 }, 22, 0, FX(2, 22, 42, 78), PAT(7) },
    { "BLOCH LATTICE",   { 3,  96,  68,  34,  48,  66,  62,  92 }, {  2, 86, 116, 46 }, 14, 0, FX(0, 22, 22, 54), PAT(5) },
    { "COHERENT STATE",  { 0,  36,  92,  48,  18,  22,  18,  64 }, { 28, 96, 120, 78 }, 10, 0, FX(0, 20, 18, 66), PAT(5) },
    { "DOUBLE WELL PAD", { 1,  88,  76,  72,  42,  54,  34, 112 }, { 42, 98, 122, 88 }, 14, 0, FX(0, 36, 32, 84), PAT(5) },
    { "EIGEN BASS",      { 0,  58,  84,  24,  16,  14,  12,  18 }, {  0, 72,  84, 24 }, 24, 1, FX(8,  4,  6, 18), PAT(2) },
    { "ENERGY DRIFT",    { 2,  76,  54,  92,  74,  78,  58,  98 }, { 24, 94, 110, 76 }, 16, 0, FX(0, 28, 28, 76), PAT(5) },
    { "FERMI CRYSTAL",   { 3, 118,  18, 102,  84, 114, 116, 110 }, {  0, 84,  28, 74 }, 18, 0, FX(0, 28, 38, 84), PAT(7) },
    { "HARMONIC WELL",   { 0,  46,  66,  58,  32,  36,  30,  78 }, { 14, 92, 108, 64 }, 14, 0, FX(0, 18, 16, 56), PAT(5) },
    { "KRONIG ORGAN",    { 3,  82,  94,  14,  22,  52,  54,  72 }, {  1, 127, 127, 22 }, 12, 0, FX(0, 28, 12, 46), PAT(3) },
    { "ORBITAL BELL",    { 5, 112,  16, 108,  76, 108, 118, 102 }, {  0, 90,  14, 80 }, 18, 0, FX(0, 28, 36, 86), PAT(7) },
    { "PACKET SCATTER",  { 4, 122,  24, 118, 108,  96,  86, 106 }, {  0, 76,  52, 48 }, 24, 0, FX(4, 20, 34, 68), PAT(12) },
    { "PHASE CURRENT",   { 1,  98,  32, 106,  94, 116,  98, 118 }, { 10, 92, 106, 72 }, 18, 0, FX(0, 34, 34, 80), PAT(5) },
    { "PLANCK PLUCK",    { 2,  92,  20,  84,  58,  86,  84,  68 }, {  0, 56,   8, 26 }, 22, 0, FX(2, 12, 18, 42), PAT(6) },
    { "QUARTIC CHOIR",   { 2,  66,  86,  42,  34,  48,  44, 106 }, { 40, 98, 120, 84 }, 14, 0, FX(0, 34, 30, 82), PAT(5) },
    { "QUARTIC LEAD",    { 2, 116,  26,  96,  86, 102, 106,  54 }, {  0, 78,  96, 34 }, 24, 1, FX(8, 14, 22, 42), PAT(4) },
    { "RYDBERG PAD",     { 5,  54, 112,  52,  28,  42,  24, 114 }, { 48, 98, 122, 90 }, 12, 0, FX(0, 38, 34, 88), PAT(5) },
    { "SCHRODINGER SUB", { 0,  32, 116,  10,  12,   8,   8,  12 }, {  0, 78,  98, 28 }, 18, 1, FX(6,  2,  4, 16), PAT(2) },
    { "SOLITON DRIFT",   { 1,  72,  48,  94,  68,  72,  48,  96 }, { 22, 94, 110, 72 }, 16, 0, FX(0, 26, 28, 72), PAT(5) },
    { "SUPERPOSITION",   { 1, 108,  38, 112,  92,  88,  76, 114 }, {  8, 90,  98, 66 }, 20, 0, FX(2, 30, 36, 78), PAT(5) },
    { "TUNNEL BEATS",    { 1,  94,  34,  66, 116,  64,  68,  98 }, {  6, 86,  96, 54 }, 18, 0, FX(0, 24, 30, 68), PAT(5) },
    { "TUNNEL BARRIER",  { 4, 114,  30, 104,  72,  76,  74,  92 }, { 14, 90, 102, 66 }, 20, 0, FX(4, 24, 30, 70), PAT(5) },
    { "UNITARY GLASS",   { 3,  90,  26,  78,  54, 112, 112, 108 }, {  4, 88,  68, 74 }, 16, 0, FX(0, 30, 36, 82), PAT(7) },
    { "WAVEFUNCTION",    { 5,  78,  62,  70,  46,  60,  38,  98 }, { 28, 94, 112, 78 }, 14, 0, FX(0, 28, 28, 76), PAT(5) },
};

static const engine_t ENG_QUANTUM = {
    .name       = "QUANTUM",
    .page_title = { "POTENTIAL", "PACKET" },
    .edit = {
        { "POTENT", F_ENUM, 0, (int16_t)(QNT_N_POT - 1u), 1, N_QNT_POT, 0 },
        { "DEPTH",  F_PCT,  0, 127, 82, 0, 0 },
        { "WIDTH",  F_PCT,  0, 127, 50, 0, 0 },
        { "MOMENT", F_PCT,  0, 127, 74, 0, 0 },
        { "EVOLVE", F_PCT,  0, 127, 52, 0, 0 },
        { "CURRNT", F_PCT,  0, 127, 64, 0, 0 },
        { "TILT",   F_PCT,  0, 127, 24, 0, 0 },
        { "SPREAD", F_PCT,  0, 127, 94, 0, 0 },
    },
    .presets  = QNT_PRESETS,
    .npresets = NELEM(QNT_PRESETS),
    .knob     = { P_E1, P_E3, P_E4, P_E5 },
    .poly     = QNT_POLY,
    .mem      = (uint16_t)sizeof(qnt_mem_t),
    .note_on  = qnt_note_on,
    .render   = qnt_render,
};

#endif /* UNLEASHED_ENG_QUANTUM_C */
