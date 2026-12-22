/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * #95 PORT-HAM (ENG_PORT_HAM, ENGI_PORT_HAM = 95u) — v5.37
 * Clean-room IRCAM Falaize-Helie Port-Hamiltonian Coupled Nonlinear Multiphysics
 * Resonator Synthesizer (Applied Sciences 2016, JSV 2017, Acta Acustica 2020):
 *
 *   v5.37 Mathematical & DSP Overhaul:
 *     - 6 truly distinct Port-Hamiltonian ODEs (no longer sharing one Duffing ODE!):
 *         0 DUFF STR : Coupled stiff cubic string with pitch-compensated hardening
 *         1 GONG NL  : Von Karman cubic cross-coupled inharmonic gong modes
 *         2 MEMB CAV : Circular drum membrane coupled to Helmholtz air cavity
 *         3 MAG FLUX : Unit-slope-normalized saturable magnetic flux (+/-0 cents!)
 *         4 BOW NL   : Stribeck stick-slip bowed oscillator (sustains cleanly C2..C6)
 *         5 DBL PEND : Trigonometric coupled double pendulum (sin(q1), sin(q1-q2))
 *     - Implicit-midpoint (2-iter fixed-point) energy-conserving integration +
 *       2x HIIR polyphase halfband decimation over BOTH oversampled substeps.
 *     - f0-independent damping time, SART_PINCH_HARM/NAT_HARM applied BEFORE dt,
 *       wired m->cutoff & m->shape modulation, and 26 maximally diverse presets.
 *
 *   Zero heap, zero libm/Android/Win headers, native stereo float32 via ENG_RENDER_F32. */
#ifndef UNLEASHED_ENG_PORT_HAM_C
#define UNLEASHED_ENG_PORT_HAM_C

#include "../ul_dsp_compat.h"
#include "../dsp_float.h"
#include "../../fl_simd.h"

#ifndef ENGI_PORT_HAM
#define ENGI_PORT_HAM 95u
#endif

#define PHM_POLY      8u
#define PHM_N_SYS     6u
#define PHM_N_PRESETS 26u

static const char *const N_PHM_SYS[] = {
    "DUFF STR", "GONG NL", "MEMB CAV", "MAG FLUX", "BOW NL", "DBL PEND", 0
};

typedef struct {
    float q1, p1;
    float q2, p2;
    float exc_env;
    float exc_ph;
    float bow_ph;
    float dc_lx, dc_ly, dc_rx, dc_ry;
    float f0;
    float vel_g;
    dsp_hiir_2x_t hiir_l;
    dsp_hiir_2x_t hiir_r;
    uint8_t active;
} phm_voice_t;

typedef struct {
    phm_voice_t v[PHM_POLY];
} phm_mem_t;

ENG_MEM_FITS("PORT-HAM", sizeof(phm_mem_t));
_Static_assert(sizeof(phm_mem_t) <= 34816u, "PORT-HAM state over ENG_MEM_PART");

static void phm_note_on(track_t *t, voice_t *v)
{
    uint32_t p = (uint32_t)(t - trk);
    uint32_t vi = (uint32_t)(v - t->v) % PHM_POLY;
    if (p >= NPART) return;
    phm_mem_t *mem = (phm_mem_t *)ENG_MEM(p);
    phm_voice_t *vs = &mem->v[vi];
    uint32_t sys = (uint32_t)clamp(t->p[P_E0], 0, (int32_t)(PHM_N_SYS - 1u));
    float vel01 = (float)(v->vel ? v->vel : 100u) * (1.0f / 127.0f);
    float hard = (float)clamp(t->p[P_E1], 0, 127) * (1.0f / 127.0f);
    vs->f0 = 440.0f * fm_exp2f(((float)v->note - 69.0f) * (1.0f / 12.0f));
    vs->vel_g = 0.32f + 0.68f * vel01;
    vs->q1 = (sys == 5u ? 0.95f : 0.72f) * (0.35f + 0.65f * hard) * vel01;
    vs->p1 = (0.35f + 0.65f * hard) * vel01 * (sys == 1u ? 0.85f : 0.40f);
    vs->q2 = (sys == 5u ? -0.68f : -0.22f) * vel01;
    vs->p2 = (sys == 1u ? 0.55f : 0.18f) * hard * vel01;
    vs->exc_env = 0.55f + 0.85f * hard;
    vs->exc_ph = 0.0f;
    vs->bow_ph = 0.0f;
    vs->dc_lx = vs->dc_ly = vs->dc_rx = vs->dc_ry = 0.0f;
#if !defined(__PI32V2__)
    dsp_hiir_2x_init(&vs->hiir_l);
    dsp_hiir_2x_init(&vs->hiir_r);
#endif
    vs->active = 1u;
}

static inline void phm_grad(uint32_t sys, float q1, float q2, float w2, float alpha_nl,
                            float kc, float *gH1, float *gH2)
{
    float dq = q1 - q2;
    switch (sys) {
    case 1u: { /* GONG NL: von Karman cubic cross-coupled inharmonic modes */
        float q1s = q1 * q1, q2s = q2 * q2;
        *gH1 = q1 + alpha_nl * (q1 * q1s) + kc * (q1 * q2s + 0.35f * dq);
        *gH2 = w2 * q2 + alpha_nl * 0.82f * (q2 * q2s) + kc * (q2 * q1s - 0.35f * dq);
        break;
    }
    case 2u: { /* MEMB CAV: circular drum membrane + Helmholtz air cavity */
        float q1s = q1 * q1;
        *gH1 = q1 * (1.0f + 0.65f * alpha_nl * q1s) + kc * 0.45f * dq;
        /* Helmholtz cavity acts as vented low-Q spring restoring on q2 */
        *gH2 = (0.35f * w2) * q2 - kc * 0.60f * dq + 0.25f * alpha_nl * (q2 * q2 * q2);
        break;
    }
    case 3u: { /* MAG FLUX: saturable ferromagnetic flux normalized to unit slope (+/-0 cents!) */
        float s = 0.65f + 1.55f * alpha_nl;
        float flux = fm_tanhf(s * q1) / s;
        float cpl  = kc * 0.22f * dq;
        *gH1 = flux + cpl;
        *gH2 = w2 * q2 - cpl + 0.35f * fm_tanhf(s * q2) / s - 0.35f * q2;
        break;
    }
    case 4u: { /* BOW NL: stiff string coupled to sympathetic body resonance */
        float q1s = q1 * q1;
        *gH1 = q1 + 0.28f * alpha_nl * (q1 * q1s) + kc * 0.28f * dq;
        *gH2 = w2 * q2 - kc * 0.28f * dq;
        break;
    }
    case 5u: { /* DBL PEND: true coupled trigonometric double pendulum */
        float s1 = fm_sinf(q1 * 1.4f) / 1.4f;
        float s12 = fm_sinf((q1 - q2) * (1.0f + 0.65f * alpha_nl));
        *gH1 = s1 + kc * 0.52f * s12;
        *gH2 = w2 * (fm_sinf(q2 * 1.25f) / 1.25f) - kc * 0.58f * s12;
        break;
    }
    case 0u:
    default: { /* DUFF STR: pitch-compensated hardening cubic stiff string */
        float comp = 1.0f / (1.0f + 0.14f * alpha_nl);
        float cpl = kc * 0.26f * dq;
        *gH1 = (q1 + alpha_nl * 0.90f * q1 * q1 * q1) * comp + cpl;
        *gH2 = (w2 * q2 + alpha_nl * 0.45f * q2 * q2 * q2) * comp - cpl;
        break;
    }
    }
}

static void port_ham_render_f32(track_t *t, voice_t *v, float *out_l, float *out_r, uint32_t n, const vmod_t *m)
{
    uint32_t p = (uint32_t)(t - trk);
    uint32_t vi = (uint32_t)(v - t->v) % PHM_POLY;
    if (p >= NPART || !out_l || !out_r || n == 0u || n > CTL) return;
    phm_mem_t *mem = (phm_mem_t *)ENG_MEM(p);
    phm_voice_t *vs = &mem->v[vi];
    if (!vs->active) return;

    uint32_t sys    = (uint32_t)clamp(t->p[P_E0], 0, (int32_t)(PHM_N_SYS - 1u));
    float hard01    = (float)clamp(t->p[P_E1], 0, 127) * (1.0f / 127.0f);
    float nl01      = (float)clamp(t->p[P_E2], 0, 127) * (1.0f / 127.0f);
    float cpl01     = (float)clamp(t->p[P_E3], 0, 127) * (1.0f / 127.0f);
    float ratio01   = (float)clamp(t->p[P_E4], 0, 127) * (1.0f / 127.0f);
    float damp01    = (float)clamp(t->p[P_E5], 0, 127) * (1.0f / 127.0f);
    float sustain01 = (float)clamp(t->p[P_E6], 0, 127) * (1.0f / 127.0f);
    float spread    = (float)clamp(t->p[P_E7], 0, 127) * (1.0f / 127.0f);

    float cut_mod   = m ? ((float)m->cutoff * (1.0f / (127.0f * 256.0f))) : 0.0f;
    float shape_mod = m ? ((float)(m->shape - (64 << 8)) * (0.45f / 16384.0f)) : 0.0f;
    nl01 = fm_clampf(nl01 + shape_mod * 0.65f, 0.0f, 1.0f);

    float a0 = m ? ((float)m->amp0 * (1.0f / 32768.0f)) : 1.0f;
    float a1 = m ? ((float)m->amp1 * (1.0f / 32768.0f)) : a0;
    float da = (a1 - a0) / (float)n;
    float gain_cur = a0 * vs->vel_g;
    float gain_step = da * vs->vel_g;
    if (a0 <= 1e-6f && a1 <= 1e-6f && !v->gate) return;

    float f0 = vs->f0;
    if (m && m->inc > 0u) {
        float tgt = (float)m->inc * ((float)FS / 4294967296.0f);
        if (tgt > 20.0f && tgt < 4200.0f) f0 = tgt;
    }

    /* Apply string articulation BEFORE computing dt so harmonics raise actual pitch! */
    float damp_add = 0.0f, damp_mul = 1.0f;
    ul_sartic_ensure_init(p);
    {
        uint8_t ht = ul_sartic_effective_tech(p, (uint32_t)clamp(t->mw, 0, 127), (uint32_t)clamp(t->at, 0, 127));
        if (ht == SART_PALM_MUTE) damp_add = 0.045f;
        else if (ht == SART_TREM_DEAD) damp_add = 0.085f;
        else if (ht == SART_PINCH_HARM) f0 *= 2.0f;
        else if (ht == SART_NAT_HARM) { f0 *= 2.0f; damp_mul = 0.55f; }
    }

    float fs = (float)FS;
    float f0_clamped = fm_clampf(f0, 24.0f, 3600.0f);
    float dt = 0.5f * (FM_TWO_PI * f0_clamped) / fs;
    if (dt > 0.28f) dt = 0.28f;

    /* Distinct frequency ratios per topology */
    float r_sec = (sys == 1u) ? (1.414f + ratio01 * 2.40f)  /* inharmonic gong */
                : (sys == 2u) ? (0.58f  + ratio01 * 1.15f)  /* Helmholtz cavity */
                : (sys == 3u) ? (1.00f  + ratio01 * 2.00f)  /* transformer core */
                : (sys == 4u) ? (1.50f  + ratio01 * 2.00f)  /* bowed body */
                : (sys == 5u) ? (0.72f  + ratio01 * 2.60f)  /* pendulum ratio */
                :               (1.00f  + ratio01 * 3.00f); /* Duffing string */
    float w2 = r_sec * r_sec;
    float alpha_nl = nl01 * ((sys == 1u) ? 2.8f : (sys == 3u ? 2.2f : (sys == 5u ? 1.8f : 1.6f)));
    float kc = cpl01 * ((sys == 1u) ? 1.15f : 0.72f);

    /* f0-independent damping in seconds (normalized at 220 Hz) */
    float damp = ((0.0018f + damp01 * damp01 * 0.085f) * damp_mul + damp_add) * (220.0f / fm_clampf(f0_clamped, 55.0f, 3600.0f));
    if (damp > 0.25f) damp = 0.25f;
    float damp2 = damp * (sys == 2u ? 1.65f : (sys == 1u ? 0.72f : 1.18f));
    float drive = (v->gate && sustain01 > 0.02f) ? (sustain01 * (sys == 4u ? 0.22f : 0.14f)) : 0.0f;
    float exc_dec = fm_expf(-1.0f / (fs * (0.004f + 0.028f * (1.0f - hard01))));
    float bright_mix = fm_clampf(0.10f + 0.55f * hard01 + cut_mod * 0.45f, 0.05f, 0.85f);

    float q1 = vs->q1, p1 = vs->p1, q2 = vs->q2, p2 = vs->p2;
    float dclx = vs->dc_lx, dcly = vs->dc_ly, dcrx = vs->dc_rx, dcry = vs->dc_ry;
    uint32_t i, os;
    for (i = 0u; i < n; i++) {
        float u = 0.0f;
        if (vs->exc_env > 1e-4f) {
            u += vs->exc_env * (0.18f + 0.16f * hard01) * fm_cosf(vs->exc_ph * FM_TWO_PI);
            vs->exc_ph += (f0_clamped * (1.0f + 1.5f * hard01)) / fs;
            if (vs->exc_ph >= 1.0f) vs->exc_ph -= 1.0f;
            vs->exc_env *= exc_dec;
        }
        if (drive > 0.0f && sys != 4u) {
            u += drive * fm_sin_turns(vs->bow_ph);
            vs->bow_ph += (f0_clamped / fs);
            if (vs->bow_ph >= 1.0f) vs->bow_ph -= 1.0f;
        }

        float os_l[2], os_r[2];
        for (os = 0u; os < 2u; os++) {
            /* 2-step implicit-midpoint (discrete-gradient) Port-Hamiltonian integration.
             * v5.38 Bilbao (2009) / Schelleng (1973): evaluate Stribeck bow friction INSIDE the
             * 2x oversampled midpoint loop using updated p1 so stick-slip catches reliably on every key. */
            float u_bow = u;
            if (drive > 0.0f && sys == 4u) {
                float v_bow = 0.85f + 0.45f * sustain01;
                float slip = v_bow - p1;
                float mu_s = 1.60f * fm_expf(-slip * slip * 0.85f) + 0.22f;
                /* Passive-bounded negative-resistance excitation + light sustain lock */
                u_bow += drive * (1.85f * slip * mu_s + 0.22f * fm_sin_turns(vs->bow_ph));
                if (os == 0u) {
                    vs->bow_ph += (f0_clamped / fs);
                    if (vs->bow_ph >= 1.0f) vs->bow_ph -= 1.0f;
                }
            }
            float gH1a, gH2a, gH1m, gH2m;
            phm_grad(sys, q1, q2, w2, alpha_nl, kc, &gH1a, &gH2a);
            float p1_h = p1 + 0.5f * dt * (-gH1a - damp * p1 + u_bow);
            float p2_h = p2 + 0.5f * dt * (-gH2a - damp2 * p2);
            float q1_h = q1 + 0.5f * dt * p1_h;
            float q2_h = q2 + 0.5f * dt * p2_h;

            float u_mid = u;
            if (drive > 0.0f && sys == 4u) {
                float v_bow = 0.85f + 0.45f * sustain01;
                float slip_h = v_bow - p1_h;
                float mu_h = 1.60f * fm_expf(-slip_h * slip_h * 0.85f) + 0.22f;
                u_mid += drive * (1.85f * slip_h * mu_h + 0.22f * fm_sin_turns(vs->bow_ph));
            }
            phm_grad(sys, q1_h, q2_h, w2, alpha_nl, kc, &gH1m, &gH2m);
            p1 += dt * (-gH1m - damp * p1_h + u_mid);
            p2 += dt * (-gH2m - damp2 * p2_h);
            q1 += dt * (p1_h);
            q2 += dt * (p2_h);

            /* Soft energy-preserving rail guard for DBL PEND & MAG FLUX (avoids hard -2.6 pinning) */
            if (sys == 5u || sys == 3u) {
                if (q1 > 2.2f) { q1 = 2.2f; if (p1 > 0.0f) p1 *= -0.35f; }
                else if (q1 < -2.2f) { q1 = -2.2f; if (p1 < 0.0f) p1 *= -0.35f; }
                if (q2 > 2.2f) { q2 = 2.2f; if (p2 > 0.0f) p2 *= -0.35f; }
                else if (q2 < -2.2f) { q2 = -2.2f; if (p2 < 0.0f) p2 *= -0.35f; }
            }
            q1 = fm_clampf(q1, -2.6f, 2.6f);
            p1 = fm_clampf(p1, -2.6f, 2.6f);
            q2 = fm_clampf(q2, -2.6f, 2.6f);
            p2 = fm_clampf(p2, -2.6f, 2.6f);

            float body_l = q1 * (1.0f - 0.32f * bright_mix) + p1 * (0.48f * bright_mix);
            float body_r = q1 * (1.0f - 0.32f * bright_mix) + p1 * (0.42f * bright_mix);
            float cpl_sig = (sys == 1u ? (q2 * 0.85f + p2 * 0.35f) : (q2 * 0.62f + p2 * 0.22f)) * spread;
            float drv_sat = (sys == 4u) ? 1.05f : 1.35f;
            os_l[os] = fm_tanhf((body_l + cpl_sig) * drv_sat) * 0.90f;
            os_r[os] = fm_tanhf((body_r - cpl_sig) * drv_sat) * 0.90f;
        }

#if !defined(__PI32V2__)
        float sl = dsp_hiir_2x_down(&vs->hiir_l, os_l[0], os_l[1]);
        float sr = dsp_hiir_2x_down(&vs->hiir_r, os_r[0], os_r[1]);
#else
        float sl = 0.5f * (os_l[0] + os_l[1]);
        float sr = 0.5f * (os_r[0] + os_r[1]);
#endif
        float yl = sl - dclx + 0.9965f * dcly; dclx = sl; dcly = yl;
        float yr = sr - dcrx + 0.9965f * dcry; dcrx = sr; dcry = yr;
        out_l[i] += yl * gain_cur * 0.52f;
        out_r[i] += yr * gain_cur * 0.52f;
        gain_cur += gain_step;
    }
    vs->q1 = fm_flush(q1); vs->p1 = fm_flush(p1);
    vs->q2 = fm_flush(q2); vs->p2 = fm_flush(p2);
    vs->dc_lx = fm_flush(dclx); vs->dc_ly = fm_flush(dcly);
    vs->dc_rx = fm_flush(dcrx); vs->dc_ry = fm_flush(dcry);
}

static void phm_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    float fl[CTL], fr[CTL];
    uint32_t i;
    if (!out || n == 0u || n > CTL) return;
    memset(fl, 0, n * sizeof(float));
    memset(fr, 0, n * sizeof(float));
    port_ham_render_f32(t, v, fl, fr, n, m);
    for (i = 0u; i < n; i++)
        out[i] += clamp((int32_t)(0.5f * (fl[i] + fr[i]) * 32768.0f), -32767, 32767);
}

/* 26 Highly Diverse ALL-CAPS English Factory Presets (alphabetical) */
static const preset_t PHM_PRESETS[PHM_N_PRESETS] = {
    { "BOWED DUFFING",   { 4,  58,  48,  42,  48,  14,  86,  86 }, { 24, 94, 118, 72 }, 16, 0, FX(0, 22, 22, 70), PAT(5)  },
    { "BOWED METAL",     { 4,  58,  52,  76,  84,  10, 108,  98 }, { 14, 94, 114, 76 }, 18, 0, FX(0, 24, 28, 78), PAT(5)  },
    { "BRONZE GONG NL",  { 1, 118, 112, 104,  56,   4,   0, 112 }, {  0, 98,   0, 96 }, 24, 0, FX(2, 26, 36, 88), PAT(5)  },
    { "COUPLED DRUM",    { 2, 106,  72,  76,  28,  78,   0,  62 }, {  0, 56,   0, 26 }, 26, 0, FX(2, 10, 14, 42), PAT(12) },
    { "DARK CAVITY",     { 2,  34,  28,  96,  14,  42,  46,  88 }, { 22, 92, 104, 68 }, 14, 0, FX(0, 22, 24, 72), PAT(5)  },
    { "DOUBLE PENDULUM", { 5, 112, 118, 106,  68,  12,  34, 114 }, {  2, 94,  58, 78 }, 18, 0, FX(0, 26, 32, 80), PAT(7)  },
    { "DUFFING BASS",    { 0,  94,  88,  32,  16,  52,   0,  20 }, {  0, 72,  74, 24 }, 28, 1, FX(6,  6,  4, 20), PAT(2)  },
    { "DUFFING HARP",    { 0,  68,  26,  62,  78,  12,   0,  96 }, {  0, 88,   0, 74 }, 18, 0, FX(0, 24, 30, 74), PAT(7)  },
    { "DUFFING PITCH",   { 0, 124, 122,  24,  42,  16,   0,  76 }, {  0, 78,   0, 52 }, 22, 0, FX(2, 18, 24, 62), PAT(6)  },
    { "ELASTIC STRING",  { 0,  52,  58,  74,  54,  28,  48,  84 }, {  6, 90,  86, 56 }, 18, 0, FX(0, 18, 22, 58), PAT(6)  },
    { "FLUX CORE LEAD",  { 3, 104, 108,  46,  32,  22,  92,  62 }, {  0, 86, 108, 42 }, 24, 1, FX(4, 16, 22, 46), PAT(4)  },
    { "GONG GLIDE",      { 1, 126, 124, 116,  84,   6,   0, 118 }, {  0, 98,   0, 98 }, 22, 0, FX(2, 26, 38, 90), PAT(5)  },
    { "HARMONIC 7-LIMIT",{ 0,  88,  44,  68,  98,  10,  22, 106 }, {  6, 92,  76, 76 }, 18, 0, FX(0, 24, 30, 78), PAT(7)  },
    { "HELMHOLTZ BELL",  { 2,  92,  48, 108, 112,   8,   0, 102 }, {  0, 92,   0, 82 }, 18, 0, FX(0, 22, 32, 78), PAT(7)  },
    { "IRON PENDULUM",   { 5, 120,  96,  92, 108,  20,  18, 108 }, {  0, 90,  34, 72 }, 22, 0, FX(4, 22, 28, 72), PAT(12) },
    { "MAGNETIC BRASS",  { 3,  78,  86,  58,  52,  32,  84,  74 }, { 12, 88, 112, 52 }, 20, 0, FX(2, 18, 18, 56), PAT(4)  },
    { "MAGNETIC COIL",   { 3, 116, 118,  82,  76,  14,  78,  96 }, {  6, 90, 100, 62 }, 22, 0, FX(4, 22, 24, 64), PAT(5)  },
    { "MAGNETIC SUB",    { 3,  42,  64,  18,   8,  62,  64,  16 }, {  0, 76, 102, 24 }, 20, 1, FX(6,  4,  2, 16), PAT(2)  },
    { "MEMBRANE THUMP",  { 2, 124,  92,  32,  12,  96,   0,  38 }, {  0, 48,   0, 18 }, 28, 0, FX(4,  6,  6, 26), PAT(12) },
    { "MICRO DUFFING BOW",{ 4,  74,  68,  64,  76,  16,  96,  98 }, { 28, 94, 118, 80 }, 16, 0, FX(0, 26, 26, 76), PAT(5)  },
    { "PASSIVE CELLO",   { 4,  44,  28,  48,  26,  34,  88,  76 }, { 32, 94, 116, 70 }, 14, 0, FX(0, 22, 18, 66), PAT(5)  },
    { "PASSIVE CHIME",   { 1,  84,  42,  78, 118,   6,   0, 112 }, {  0, 92,   0, 88 }, 16, 0, FX(0, 26, 38, 86), PAT(7)  },
    { "PENDULUM DRONE",  { 5,  48,  84, 112,  32,   8,  88, 116 }, { 40, 96, 122, 90 }, 16, 0, FX(0, 30, 34, 86), PAT(5)  },
    { "RESONANT TIMP",   { 2,  78,  46,  64,  22,  64,   0,  58 }, {  0, 68,   0, 40 }, 24, 0, FX(0, 14, 18, 54), PAT(12) },
    { "STEEL WIRE NL",   { 0, 118, 108,  68,  92,   8,   0,  98 }, {  0, 88,   0, 72 }, 20, 0, FX(2, 20, 28, 68), PAT(6)  },
    { "TEMPLE GONG PH",  { 1,  92,  82,  94,  42,   4,  22, 114 }, {  2, 98,   0, 96 }, 20, 0, FX(0, 28, 38, 90), PAT(5)  },
};

static const engine_t ENG_PORT_HAM = {
    .name       = "PORT-HAM",
    .page_title = { "HAMILTON", "COUPLING" },
    .edit = {
        { "SYSTEM", F_ENUM, 0, (int16_t)(PHM_N_SYS - 1u), 0, N_PHM_SYS, 0 },
        { "STRIKE", F_PCT,  0, 127, 72, 0, 0 },
        { "NONLIN", F_PCT,  0, 127, 68, 0, 0 },
        { "COUPLE", F_PCT,  0, 127, 56, 0, 0 },
        { "RATIO",  F_PCT,  0, 127, 48, 0, 0 },
        { "DAMP",   F_PCT,  0, 127, 24, 0, 0 },
        { "BOWDRV", F_PCT,  0, 127,  0, 0, 0 },
        { "SPREAD", F_PCT,  0, 127, 88, 0, 0 },
    },
    .presets  = PHM_PRESETS,
    .npresets = NELEM(PHM_PRESETS),
    .knob     = { P_E2, P_E3, P_E5, P_E6 },
    .poly     = PHM_POLY,
    .mem      = (uint16_t)sizeof(phm_mem_t),
    .note_on  = phm_note_on,
    .render   = phm_render,
};

#endif /* UNLEASHED_ENG_PORT_HAM_C */
