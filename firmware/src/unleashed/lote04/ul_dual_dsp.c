/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 * Ported / Adapted from:
 *   - Mutable Instruments Warps XMOD kernels (MIT License, Emilie Gillet)
 *   - Karplus-Strong physical waveguide + Band-limited PolyBLEP VA / 2-Op FM / Wavetable / Supersaw
 *
 * Lote 04 (v5.24 Dual Engine v2):
 *   - True stereo float32 per-voice synthesis (ul_dual_process_voice_f32) + int32 fallback
 *   - Tier-D engine compatibility matrix (14 incompatible engines bypassed & guarded in UI)
 *   - Engine A ptrim isolation (ENG B stays strictly unity-referenced, zero +6..+18 dB boost)
 *   - Smoothed ownenv envelope follower for FM6/CZ (zero release drones or chop clicks)
 *   - Live-enable lazy reset + smoothed mix/xmod slew (~5 ms)
 *   - Pure-float PolyBLAMP VA, crossfaded FM2 ratios, 2048-sample KS, stable SVF noise
 *   - Smooth soft-max Warps comparator (no double-envelope), slew-limited XFM, exact tanf FLTFM */
#ifndef UNLEASHED_UL_DUAL_DSP_C
#define UNLEASHED_UL_DUAL_DSP_C

#include "../dsp_float.h"

static float du_prism_x1[NTRK][NVOICE], du_prism_F1[NTRK][NVOICE];
static float du_warps_x1[NTRK][NVOICE][2][3], du_warps_F1[NTRK][NVOICE][2][3];
static float du_pm_r[NTRK][NVOICE][UL_DUAL_PM_LEN];
static float du_pm_l_f[NTRK][NVOICE][UL_DUAL_PM_LEN];

static inline float du_clampf(float x, float lo, float hi)
{
    return x < lo ? lo : (x > hi ? hi : x);
}

static inline int ul_dual_eng_compat(uint32_t eng)
{
    switch (eng % NENGINES) {
    case 10u:            /* DRUM */
    case ENGI_DRUMX:
    case ENGI_HEX:
    case 13u:            /* SLICE */
    case ENGI_FAUNA:
    case ENGI_TEXTURA:
    case ENGI_NOISEPRO:
    case ENGI_ATTRACTOR:
    case ENGI_BYTEBEAT:
    case ENGI_PHASE_VOC:
    case ENGI_VOXSING:
    case ENGI_NEURAL:
    case ENGI_RAVE_AI:
    case ENGI_USERDSP:
        return 0;
    default:
        return 1;
    }
}

static inline uint32_t du_rng_step(uint32_t *s)
{
    uint32_t x = *s ? *s : 0x9E3779B9u;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *s = x;
    return x;
}

static inline float du_rand_bi(uint32_t *s)
{
    return (float)(int32_t)(du_rng_step(s) >> 1) * (1.0f / 1073741824.0f) - 1.0f;
}

static inline float du_polyblep(float t, float dt)
{
    if (dt <= 1e-5f) return 0.0f;
    if (t < dt) {
        t /= dt;
        return t + t - t * t - 1.0f;
    }
    if (t > 1.0f - dt) {
        t = (t - 1.0f) / dt;
        return t * t + t + t + 1.0f;
    }
    return 0.0f;
}

/* Pure-float PolyBLAMP-corrected triangle (zero float->uint32 UB) */
static inline float du_tri_blamp(float t, float dt)
{
    float tri = (t < 0.5f) ? (4.0f * t - 1.0f) : (3.0f - 4.0f * t);
    float corr = 0.0f;
    if (dt > 1e-5f) {
        if (t < dt) {
            float u = t / dt - 1.0f;
            corr = 4.0f * dt * (u * u * 0.5f);
        } else if (t > 1.0f - dt) {
            float u = (t - 1.0f) / dt + 1.0f;
            corr = 4.0f * dt * (u * u * 0.5f);
        }
        float th = t - 0.5f;
        if (th < 0.0f) th += 1.0f;
        if (th < dt) {
            float u = th / dt - 1.0f;
            corr -= 4.0f * dt * (u * u * 0.5f);
        } else if (th > 1.0f - dt) {
            float u = (th - 1.0f) / dt + 1.0f;
            corr -= 4.0f * dt * (u * u * 0.5f);
        }
    }
    return du_clampf(tri - corr, -1.2f, 1.2f);
}

static inline float du_nyq_gain(float fh)
{
    if (fh >= 0.48f) return 0.0f;
    if (fh <= 0.42f) return 1.0f;
    return (0.48f - fh) * (1.0f / 0.06f);
}

#if !defined(__PI32V2__)
static inline float ul_preset_trim_f32(uint32_t eng, uint32_t pi);
#endif
static inline float du_ptrim_inv(const track_t *t, uint32_t ti)
{
#if !defined(__PI32V2__)
    if (!t || t->user || trk_ext_lib[ti % NTRK])
        return 1.0f;
    float ptrim = ul_preset_trim_f32((uint32_t)t->engine,
                                     (trk_init_flag[ti % NTRK] || t->preset == 0xFFu) ? 0xFFFEu : (uint32_t)t->preset);
    if (!(ptrim > 0.15f && ptrim < 10.0f))
        return 1.0f;
    return 1.0f / ptrim;
#else
    (void)t; (void)ti;
    return 1.0f;
#endif
}

static void ul_dual_reset_voice_state(uint32_t ti, uint32_t vi, uint32_t note, const ul_dual_trk_t *cfg)
{
    ul_dual_voice_t *dv = &ul_dual_v[ti][vi];
    uint32_t k;
    memset(dv->ph, 0, sizeof dv->ph);
    for (k = 1u; k < 5u; k++) dv->ph[k] = (float)k * 0.193f;
    dv->blep = 0.0f;
    dv->fb = 0.0f;
    dv->svf_ic1 = dv->svf_ic2 = 0.0f;
    dv->prev_dly = 16.0f;
    dv->pm_w = 0u;
    dv->eng_snap = cfg->eng;
    memset(ul_dual_pm[ti][vi], 0, sizeof ul_dual_pm[ti][vi]);
    memset(du_pm_l_f[ti][vi], 0, sizeof du_pm_l_f[ti][vi]);
    memset(du_pm_r[ti][vi], 0, sizeof du_pm_r[ti][vi]);
    du_prism_x1[ti][vi] = du_prism_F1[ti][vi] = 0.0f;
    for (k = 0u; k < 3u; k++) {
        du_warps_x1[ti][vi][0][k] = du_warps_F1[ti][vi][0][k] = 0.0f;
        du_warps_x1[ti][vi][1][k] = du_warps_F1[ti][vi][1][k] = 0.0f;
    }
    dv->rng = 0x51A79B13u ^ (ti * 0x9E3779B9u) ^ (vi * 0x85EBCA6Bu) ^ (note * 0xC2B2AE35u);
    if (cfg->eng == DU_PLUCK) {
        float lp = 0.0f;
        float k_lp = 0.25f + 0.70f * ((float)cfg->shape * 0.01f);
        dv->ks_w = 0u;
        for (k = 0u; k < UL_DUAL_KS_LEN; k++) {
            float nz = du_rand_bi(&dv->rng);
            lp += (nz - lp) * k_lp;
            ul_dual_ks[ti][vi][k] = (int16_t)clamp((int32_t)(lp * 28000.0f), -32767, 32767);
        }
    }
}

static void ul_dual_voice_start(uint32_t ti, uint32_t vi, uint32_t note, int retrig)
{
    ti %= NTRK;
    vi %= NVOICE;
    const ul_dual_trk_t *cfg = &ul_dual_cfg[ti];
    ul_dual_voice_t *dv = &ul_dual_v[ti][vi];
    if (cfg->eng == DU_OFF) {
        dv->eng_snap = DU_OFF;
        dv->mix_s = 0.0f;
        return;
    }
    if (retrig || dv->eng_snap != cfg->eng) {
        ul_dual_reset_voice_state(ti, vi, note, cfg);
        dv->env_f = 0.0f;
        dv->mix_s = du_clampf((float)cfg->mix * 0.01f, 0.0f, 1.0f);
        dv->xmod_s = du_clampf((float)cfg->xmod * 0.01f, 0.0f, 1.0f);
    } else {
        dv->rng = 0x51A79B13u ^ (ti * 0x9E3779B9u) ^ (vi * 0x85EBCA6Bu) ^ (note * 0xC2B2AE35u);
    }
}

/* Mutable Instruments Warps Diode nonlinear approximation (MIT, Julian Parker DAFx-11) */
static inline float du_warps_diode(float x)
{
    float sgn = x > 0.0f ? 1.0f : -1.0f;
    float dz = (x < 0.0f ? -x : x) - 0.667f;
    if (dz < 0.0f) dz = 0.0f;
    return 0.043247658f * (dz * dz * 4.0f) * sgn;
}

static inline float du_warps_fold(float a, float b, float param, float *x1, float *F1)
{
    float sum = (a + b + a * b * 0.25f) * (0.65f + param * 2.8f);
    return fm_sinf(sum * 1.5707963f) * (1.0f - 0.25f * param) + fm_tanh_adaa1(sum * 0.7f, x1, F1) * (0.25f * param);
}

static inline float du_warps_xmod(float a, float b, float alg01, float *wx1, float *wF1)
{
    float pos = du_clampf(alg01, 0.0f, 1.0f) * 3.0f;
    uint32_t seg = (uint32_t)pos;
    float frac = pos - (float)seg;
    float x0 = 0.0f, x1 = 0.0f;

    float fold = du_warps_fold(a, b, 0.70f, &wx1[2], &wF1[2]);
    float ring_d = fm_tanh_adaa1((du_warps_diode(b + 2.0f * a) + du_warps_diode(b - 2.0f * a)) * 14.0f, &wx1[0], &wF1[0]);
    float ring_x = fm_tanh_adaa1(a * b * 4.2f, &wx1[1], &wF1[1]);
    /* Smooth soft-max comparator replacing un-antialiased hard sign flip */
    float diff = (b < 0.0f ? -b : b) - (a < 0.0f ? -a : a);
    float w_sel = 0.5f + 0.5f * fm_tanhf(diff * 4.5f);
    float w_cmp = (-a) + (b - (-a)) * w_sel;

    if (seg == 0u)      { x0 = fold; x1 = ring_d; }
    else if (seg == 1u) { x0 = ring_d; x1 = ring_x; }
    else                { x0 = ring_x; x1 = w_cmp; frac = pos - 2.0f; if (frac > 1.0f) frac = 1.0f; }
    return x0 + (x1 - x0) * frac;
}

static float du_render_sample(ul_dual_voice_t *dv, int16_t *ks_buf, uint8_t eng, float freq, float sh01,
                              float *ax1, float *aF1)
{
    float p = dv->ph[0];
    float twopi = 6.28318530718f;
    float out = 0.0f;

    switch (eng) {
    case DU_VA: {
        float sinw = fm_sinf(p * twopi);
        float triw = du_tri_blamp(p, freq);
        float saw = (2.0f * p - 1.0f) - du_polyblep(p, freq);
        float pw = 0.5f - (sh01 - 0.66f) * 1.1f;
        if (pw < 0.08f) pw = 0.08f;
        float pm = p - pw;
        if (pm < 0.0f) pm += 1.0f;
        float sqr = (p < pw ? 1.0f : -1.0f) + du_polyblep(p, freq) - du_polyblep(pm, freq);
        if (sh01 < 0.333f) {
            float f = sh01 * 3.0f;
            out = sinw + (triw - sinw) * f;
        } else if (sh01 < 0.666f) {
            float f = (sh01 - 0.333f) * 3.0f;
            out = triw + (saw - triw) * f;
        } else {
            float f = (sh01 - 0.666f) * 3.0f;
            out = saw + (sqr - saw) * f;
        }
        p += freq;
        if (p >= 1.0f) p -= 1.0f;
        dv->ph[0] = p;
        return out * 0.85f;
    }

    case DU_WTBL: {
        float g2 = du_nyq_gain(freq * 2.0f), g3 = du_nyq_gain(freq * 3.0f);
        float g4 = du_nyq_gain(freq * 4.0f), g5 = du_nyq_gain(freq * 5.0f);
        float g6 = du_nyq_gain(freq * 6.0f), g7 = du_nyq_gain(freq * 7.0f), g9 = du_nyq_gain(freq * 9.0f);
        float w1 = fm_sinf(p * twopi);
        float w2 = w1 * 0.7f + fm_sinf(p * twopi * 2.0f) * (0.45f * g2) + fm_sinf(p * twopi * 3.0f) * (0.25f * g3);
        float w3 = w1 * 0.5f + fm_sinf(p * twopi * 3.0f) * (0.4f * g3) + fm_sinf(p * twopi * 5.0f) * (0.35f * g5) + fm_sinf(p * twopi * 7.0f) * (0.2f * g7);
        float w4 = fm_sinf(p * twopi * 4.0f) * (0.45f * g4) + fm_sinf(p * twopi * 6.0f) * (0.35f * g6) - fm_sinf(p * twopi * 9.0f) * (0.28f * g9) + w1 * 0.35f;
        float sc = sh01 * 3.0f;
        uint32_t s = sc >= 2.999f ? 2u : (uint32_t)sc;
        float f = sc - (float)s;
        if (s == 0u) out = w1 + (w2 - w1) * f;
        else if (s == 1u) out = w2 + (w3 - w2) * f;
        else out = w3 + (w4 - w3) * f;
        p += freq;
        if (p >= 1.0f) p -= 1.0f;
        dv->ph[0] = p;
        return out * 0.80f;
    }

    case DU_FM2: {
        /* 2-Operator feedback FM with smooth harmonic ratio crossfade (zero mid-note snap) */
        float rpos = sh01 * 3.0f;
        uint32_t ri = rpos >= 2.999f ? 2u : (uint32_t)rpos;
        float rf = rpos - (float)ri;
        float idx = (0.15f + sh01 * 2.2f) * du_nyq_gain(freq * (float)(ri + 2u));
        float m0 = fm_sinf((dv->ph[ri + 1u] + dv->fb * 0.12f) * twopi);
        float m1 = fm_sinf((dv->ph[ri + 2u] + dv->fb * 0.12f) * twopi);
        float mod = m0 + (m1 - m0) * rf;
        dv->fb = mod;
        out = fm_sinf((p + mod * idx * 0.22f) * twopi);
        p += freq;
        if (p >= 1.0f) p -= 1.0f;
        dv->ph[0] = p;
        for (uint32_t k = 1u; k <= 4u; k++) {
            float pk = dv->ph[k] + freq * (float)k;
            while (pk >= 1.0f) pk -= 1.0f;
            dv->ph[k] = pk;
        }
        return out * 0.85f;
    }

    case DU_PLUCK: {
        float period = 1.0f / (freq > 0.00050f ? freq : 0.00050f);
        if (period > (float)(UL_DUAL_KS_LEN - 3u)) period = (float)(UL_DUAL_KS_LEN - 3u);
        if (period < 2.0f) period = 2.0f;
        float rpos = (float)dv->ks_w - period;
        while (rpos < 0.0f) rpos += (float)UL_DUAL_KS_LEN;
        uint32_t i1 = (uint32_t)rpos & (UL_DUAL_KS_LEN - 1u);
        uint32_t i0 = (i1 - 1u) & (UL_DUAL_KS_LEN - 1u);
        uint32_t i2 = (i1 + 1u) & (UL_DUAL_KS_LEN - 1u);
        uint32_t i3 = (i1 + 2u) & (UL_DUAL_KS_LEN - 1u);
        float frac = rpos - (float)(uint32_t)rpos;
        int32_t f_q15 = (int32_t)(frac * 32768.0f);
        float y = (float)hermite4_q15(f_q15, ks_buf[i0], ks_buf[i1], ks_buf[i2], ks_buf[i3]) * (1.0f / 32768.0f);
        float damp = 0.968f + 0.029f * sh01;
        float lpf = dv->fb + (y - dv->fb) * (0.25f + 0.62f * sh01);
        dv->fb = lpf * damp;
        ks_buf[dv->ks_w] = (int16_t)clamp((int32_t)(dv->fb * 32767.0f), -32767, 32767);
        dv->ks_w = (uint16_t)((dv->ks_w + 1u) & (UL_DUAL_KS_LEN - 1u));
        return y * 0.85f;
    }

    case DU_PRISM: {
        float pw_s = fm_sinf(p * twopi);
        float c2 = 2.0f * pw_s * pw_s - 1.0f;
        float c3 = 4.0f * pw_s * pw_s * pw_s - 3.0f * pw_s;
        float harm = (pw_s * (1.0f - 0.5f * sh01) + c2 * (sh01 * 0.60f) + c3 * (sh01 * sh01 * 0.48f));
        out = fm_tanh_adaa1(harm * (1.0f + sh01 * 2.0f), ax1, aF1);
        p += freq;
        if (p >= 1.0f) p -= 1.0f;
        dv->ph[0] = p;
        return out * 0.80f;
    }

    case DU_SAWS: {
        static const float DET[5] = {0.0f, -0.0085f, 0.0085f, -0.021f, 0.021f};
        float spr = 0.1f + sh01 * 1.5f;
        float sum = 0.0f;
        for (uint32_t k = 0u; k < 5u; k++) {
            float fk = freq * (1.0f + DET[k] * spr);
            float pk = dv->ph[k];
            sum += (2.0f * pk - 1.0f) - du_polyblep(pk, fk);
            pk += fk;
            if (pk >= 1.0f) pk -= 1.0f;
            dv->ph[k] = pk;
        }
        return sum * 0.30f;
    }

    case DU_NOISE: {
        /* Safe bounded SVF noise (g <= 0.36, k_q >= 0.35 -> zero Nyquist screech) */
        float nz = du_rand_bi(&dv->rng);
        float g = du_clampf(freq * (2.0f + sh01 * 6.0f), 0.02f, 0.36f);
        float k_q = 1.6f - sh01 * 1.25f;
        if (k_q < 0.35f) k_q = 0.35f;
        float a1 = 1.0f / (1.0f + g * (g + k_q));
        float a2 = g * a1, a3 = g * a2;
        float v3 = nz - dv->svf_ic2;
        float v1 = a1 * dv->svf_ic1 + a2 * v3;
        float v2 = dv->svf_ic2 + a2 * dv->svf_ic1 + a3 * v3;
        dv->svf_ic1 = du_clampf(2.0f * v1 - dv->svf_ic1, -4.0f, 4.0f);
        dv->svf_ic2 = du_clampf(2.0f * v2 - dv->svf_ic2, -4.0f, 4.0f);
        return fm_tanhf(v1 * (1.1f + sh01 * 1.2f)) * 0.80f;
    }

    default:
        return 0.0f;
    }
}

#if !defined(__PI32V2__)
static void ul_dual_process_voice_f32(const track_t *t, const voice_t *v, uint32_t ti, uint32_t vi,
                                      const vmod_t *m, int ownenv, float *a_l, float *a_r, int32_t *b_mod_out, uint32_t n)
{
    ti %= NTRK;
    vi %= NVOICE;
    const ul_dual_trk_t *cfg = &ul_dual_cfg[ti];
    ul_dual_voice_t *dv = &ul_dual_v[ti][vi];
    if (cfg->eng == DU_OFF || !n || !ul_dual_eng_compat(t->engine))
        return;

    float base_note = (cfg->flags & DU_F_NOKEY) ? 60.0f : ((float)m->pitch16 * (1.0f / 16.0f));
    float midi_note = du_clampf(base_note + (float)cfg->coarse + ((float)cfg->fine * 0.01f), 12.0f, 118.0f);
    float freq = 440.0f * fm_exp2f((midi_note - 69.0f) * (1.0f / 12.0f)) * (1.0f / (float)FS);
    if (freq > 0.44f) freq = 0.44f;

    /* Lazy live-enable reset so toggling ENG B on a sounding voice starts cleanly from mix 0 */
    if (dv->eng_snap != cfg->eng) {
        ul_dual_reset_voice_state(ti, vi, v->note, cfg);
        dv->mix_s = 0.0f;
        dv->xmod_s = du_clampf((float)cfg->xmod * 0.01f, 0.0f, 1.0f);
    }

    float mix_tgt = du_clampf((float)cfg->mix * 0.01f, 0.0f, 1.0f);
    float xmod_tgt = du_clampf((float)cfg->xmod * 0.01f, 0.0f, 1.0f);
    float inv_ptrim = du_ptrim_inv(t, ti);
    float norm_scale = ((float)VOICE_FS * (1.0f / 32768.0f)) * (1.0f + (float)cfg->trim * 0.01f) * inv_ptrim;
    int16_t *ks = ul_dual_ks[ti][vi];
    float *pm_l = du_pm_l_f[ti][vi];
    float *pm_r = du_pm_r[ti][vi];
    float vel_f = (float)v->vel * (1.0f / 127.0f);
    float b_norm[CTL], b_f32[CTL];
    float max_b = 0.0f;
    float slew = 0.0045f; /* ~5 ms one-pole slew at 44.1 kHz */
    float env_a_tgt = (ownenv && v->stage != 4u) ? (v->gate ? vel_f : 0.0f) : 0.0f;
    float env_a_rate = v->gate ? 0.006f : 0.0012f;
    uint32_t i;

    for (i = 0u; i < n; i++) {
        dv->mix_s += (mix_tgt - dv->mix_s) * slew;
        dv->xmod_s += (xmod_tgt - dv->xmod_s) * slew;
        float amp_f;
        if (ownenv && v->stage != 4u) {
            dv->env_f += (env_a_tgt - dv->env_f) * env_a_rate;
            amp_f = dv->env_f;
        } else {
            amp_f = (float)amp_at(m, i) * (1.0f / 32768.0f);
            dv->env_f = amp_f;
        }
        float sh01 = du_clampf((float)cfg->shape * 0.01f + ((float)cfg->env_amt * 0.01f) * dv->env_f * 0.6f, 0.0f, 1.0f);
        float b = du_render_sample(dv, ks, cfg->eng, freq, sh01, &du_prism_x1[ti][vi], &du_prism_F1[ti][vi]);
        float ab = b < 0.0f ? -b : b;
        if (ab > max_b) max_b = ab;
        b_norm[i] = b;
        b_f32[i] = b * norm_scale * amp_f;
        if (b_mod_out)
            b_mod_out[i] = clamp((int32_t)(b * 32767.0f), -32767, 32767);
    }
    if (vi == (t->m_vi % NVOICE))
        ul_dual_telem[ti] = (int16_t)clamp((int32_t)(max_b * 32767.0f), 0, 32767);

    float mix01 = dv->mix_s;
    float xmod01 = dv->xmod_s;
    switch (cfg->topo) {
    case DTOPO_LAYER: {
        float ga = 1.0f - 0.55f * mix01;
        for (i = 0u; i < n; i++) {
            a_l[i] = a_l[i] * ga + b_f32[i] * mix01;
            a_r[i] = a_r[i] * ga + b_f32[i] * mix01;
        }
        break;
    }

    case DTOPO_FLTFM: {
        if (ul_ext.duell[ti].f2_type == 0) {
            float cut_base = du_clampf(220.0f * fm_exp2f((midi_note - 36.0f) * 0.0833333f + 2.5f), 80.0f, 12000.0f);
            for (i = 0u; i < n; i++) {
                float fm_f = cut_base * fm_exp2f(b_norm[i] * (xmod01 * 2.5f));
                float g = fm_tanf(3.14159265f * du_clampf(fm_f / (float)FS, 0.002f, 0.40f));
                float a1 = 1.0f / (1.0f + g * (g + 0.65f));
                float a2 = g * a1, a3 = g * a2;
                float af = 0.5f * (a_l[i] + a_r[i]);
                float sf = 0.5f * (a_l[i] - a_r[i]);
                float v3 = af - dv->svf_ic2;
                float v1 = a1 * dv->svf_ic1 + a2 * v3;
                float v2 = dv->svf_ic2 + a2 * dv->svf_ic1 + a3 * v3;
                dv->svf_ic1 = du_clampf(2.0f * v1 - dv->svf_ic1, -4.0f, 4.0f);
                dv->svf_ic2 = du_clampf(2.0f * v2 - dv->svf_ic2, -4.0f, 4.0f);
                float bm = b_f32[i] * (mix01 * 0.35f);
                a_l[i] = v2 + sf * 0.65f + bm;
                a_r[i] = v2 - sf * 0.65f + bm;
            }
        } else if (mix01 > 0.01f) {
            for (i = 0u; i < n; i++) {
                float bm = b_f32[i] * (mix01 * 0.5f);
                a_l[i] += bm;
                a_r[i] += bm;
            }
        }
        break;
    }

    case DTOPO_XFM: {
        /* Slew-limited fractional delay PM (never time-reverses into a screech) */
        float dep = 0.4f + xmod01 * 5.6f;
        float prev_dly = dv->prev_dly;
        for (i = 0u; i < n; i++) {
            uint32_t w = dv->pm_w & (UL_DUAL_PM_LEN - 1u);
            pm_l[w] = a_l[i];
            pm_r[w] = a_r[i];
            float dly = 16.0f + b_norm[i] * dep;
            if (dly > prev_dly + 0.80f) dly = prev_dly + 0.80f;
            if (dly < prev_dly - 0.80f) dly = prev_dly - 0.80f;
            dly = du_clampf(dly, 2.0f, (float)(UL_DUAL_PM_LEN - 3u));
            prev_dly = dly;
            uint32_t d0 = (uint32_t)dly;
            float frac = dly - (float)d0;
            float yl = ul_hermite4_f32(frac,
                                       pm_l[(w - d0 + 1u) & (UL_DUAL_PM_LEN - 1u)],
                                       pm_l[(w - d0) & (UL_DUAL_PM_LEN - 1u)],
                                       pm_l[(w - d0 - 1u) & (UL_DUAL_PM_LEN - 1u)],
                                       pm_l[(w - d0 - 2u) & (UL_DUAL_PM_LEN - 1u)]);
            float yr = ul_hermite4_f32(frac,
                                       pm_r[(w - d0 + 1u) & (UL_DUAL_PM_LEN - 1u)],
                                       pm_r[(w - d0) & (UL_DUAL_PM_LEN - 1u)],
                                       pm_r[(w - d0 - 1u) & (UL_DUAL_PM_LEN - 1u)],
                                       pm_r[(w - d0 - 2u) & (UL_DUAL_PM_LEN - 1u)]);
            float bm = b_f32[i] * mix01;
            a_l[i] = yl * (1.0f - 0.35f * mix01) + bm;
            a_r[i] = yr * (1.0f - 0.35f * mix01) + bm;
            dv->pm_w = (uint8_t)((w + 1u) & (UL_DUAL_PM_LEN - 1u));
        }
        dv->prev_dly = prev_dly;
        break;
    }

    case DTOPO_WARPS: {
        float wet = 0.25f + 0.75f * mix01;
        for (i = 0u; i < n; i++) {
            float al = du_clampf(a_l[i], -1.5f, 1.5f);
            float ar = du_clampf(a_r[i], -1.5f, 1.5f);
            float bf = b_norm[i] * (ownenv ? dv->env_f : 1.0f);
            /* No double-envelope multiplication: Engine A already carries its envelope */
            float xl = du_warps_xmod(al, bf, xmod01, du_warps_x1[ti][vi][0], du_warps_F1[ti][vi][0]);
            float xr = du_warps_xmod(ar, bf, xmod01, du_warps_x1[ti][vi][1], du_warps_F1[ti][vi][1]);
            a_l[i] += (xl * 0.72f - a_l[i]) * wet;
            a_r[i] += (xr * 0.72f - a_r[i]) * wet;
        }
        break;
    }

    case DTOPO_VELKEY: {
        float wb;
        if (cfg->xmod < 50u) {
            float piv = 0.15f + ((float)cfg->xmod / 49.0f) * 0.70f;
            wb = du_clampf((vel_f - piv) * 3.0f + 0.5f, 0.0f, 1.0f);
        } else {
            float piv = 36.0f + ((float)(cfg->xmod - 50u) * (48.0f / 50.0f));
            wb = du_clampf(((float)v->note - piv) * 0.20f + 0.5f, 0.0f, 1.0f);
        }
        wb *= (0.4f + 0.6f * mix01);
        float wa = 1.0f - wb;
        for (i = 0u; i < n; i++) {
            a_l[i] = a_l[i] * wa + b_f32[i] * wb;
            a_r[i] = a_r[i] * wa + b_f32[i] * wb;
        }
        break;
    }

    default:
        break;
    }
}
#endif

static void ul_dual_process_voice(const track_t *t, const voice_t *v, uint32_t ti, uint32_t vi,
                                  const vmod_t *m, int ownenv, int32_t *a_buf, int32_t *b_mod_out, uint32_t n)
{
#if !defined(__PI32V2__)
    float fl[CTL], fr[CTL];
    uint32_t i;
    if (!a_buf || !n) return;
    for (i = 0u; i < n; i++)
        fl[i] = fr[i] = (float)a_buf[i] * (1.0f / 32768.0f);
    ul_dual_process_voice_f32(t, v, ti, vi, m, ownenv, fl, fr, b_mod_out, n);
    for (i = 0u; i < n; i++)
        a_buf[i] = ul_f32_lround(0.5f * (fl[i] + fr[i]) * 32768.0f);
#else
    ti %= NTRK;
    vi %= NVOICE;
    const ul_dual_trk_t *cfg = &ul_dual_cfg[ti];
    ul_dual_voice_t *dv = &ul_dual_v[ti][vi];
    if (cfg->eng == DU_OFF || !n || !ul_dual_eng_compat(t->engine)) return;
    float base_note = (cfg->flags & DU_F_NOKEY) ? 60.0f : ((float)m->pitch16 * (1.0f / 16.0f));
    float midi_note = du_clampf(base_note + (float)cfg->coarse + ((float)cfg->fine * 0.01f), 12.0f, 118.0f);
    float freq = 440.0f * fm_exp2f((midi_note - 69.0f) * (1.0f / 12.0f)) * (1.0f / (float)FS);
    if (freq > 0.44f) freq = 0.44f;
    float mix01 = du_clampf((float)cfg->mix * 0.01f, 0.0f, 1.0f);
    float norm_scale = (float)VOICE_FS * (1.0f + (float)cfg->trim * 0.01f);
    int16_t *ks = ul_dual_ks[ti][vi];
    uint32_t i;
    for (i = 0u; i < n; i++) {
        float amp_f = ownenv ? (v->gate ? ((float)v->vel / 127.0f) : 0.0f) : ((float)amp_at(m, i) * (1.0f / 32768.0f));
        float sh01 = du_clampf((float)cfg->shape * 0.01f + ((float)cfg->env_amt * 0.01f) * amp_f * 0.6f, 0.0f, 1.0f);
        float b = du_render_sample(dv, ks, cfg->eng, freq, sh01, &du_prism_x1[ti][vi], &du_prism_F1[ti][vi]);
        int32_t bp = (int32_t)(b * norm_scale * amp_f);
        if (b_mod_out) b_mod_out[i] = clamp((int32_t)(b * 32767.0f), -32767, 32767);
        a_buf[i] = (int32_t)((float)a_buf[i] * (1.0f - 0.55f * mix01) + (float)bp * mix01);
    }
#endif
}

#endif /* UNLEASHED_UL_DUAL_DSP_C */
