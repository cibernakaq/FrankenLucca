/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * #89 PIANO-PM (ENG_PIANO_PM, ENGI_PIANO_PM = 89u) — v5.28
 * Clean-room stiff-string physical modeling piano:
 *   - 3-string unison waveguide with fractional Lagrange interpolation
 *   - 1st-order dispersion allpass for pitch-scaled inharmonicity (B)
 *   - Nonlinear felt hammer contact impulse (velocity-scaled hardness)
 *   - 4-band soundboard modal resonator bank vectorized with fl_simd.h (NEON/SSE2/scalar)
 *   - Sympathetic string resonance bloom + lid/brightness filter + DC guard
 * Zero libm hot-loop calls, native stereo float32 via ENG_RENDER_F32. */
#ifndef UNLEASHED_ENG_PIANO_PM_C
#define UNLEASHED_ENG_PIANO_PM_C

#include "../ul_dsp_compat.h"
#include "../../fl_simd.h"

#ifndef ENGI_PIANO_PM
#define ENGI_PIANO_PM 89u
#endif

#define PPM_POLY      8u
#define PPM_STRINGS   3u
#define PPM_DL_LEN    2048u
#define PPM_DL_MASK   (PPM_DL_LEN - 1u)
#define PPM_N_PRESETS 26u

static const char *const N_PPM_MODEL[] = {
    "GRAND", "UPRGHT", "FELT", "PREP", "TACK", "TINE", 0
};

/* Per-part/per-voice 3-string delay pool (100% multicore thread-safe by [p][vi]) */
static float ppm_dl[NPART][PPM_POLY][PPM_STRINGS][PPM_DL_LEN] __attribute__((section(".pool")));

typedef struct {
    uint16_t wp[PPM_STRINGS];
    float ap_x[PPM_STRINGS];
    float ap_y[PPM_STRINGS];
    float lp_y[PPM_STRINGS];
    /* 4-band soundboard modal resonators (SIMD 4-lane SOA) */
    float sb_y1[4];
    float sb_y2[4];
    float sb_c1[4];
    float sb_c2[4];
    float sb_g[4];
    /* Hammer contact & sympathetic state */
    float h_phase;
    float h_inc;
    float h_amp;
    float h_pow;
    float symp_y;
    float symp_lp;
    float damper_env;
    float dc_x, dc_y;
    float f0;
    float vel_g;
    uint8_t prev_gate;
    uint8_t note;
    uint8_t active;
} ppm_voice_t;

typedef struct {
    ppm_voice_t v[PPM_POLY];
} piano_pm_mem_t;

ENG_MEM_FITS("PIANO-PM", sizeof(piano_pm_mem_t));
_Static_assert(sizeof(piano_pm_mem_t) <= 34816u, "PIANO-PM state over ENG_MEM_PART");

static void ppm_init_soundboard(ppm_voice_t *vs, uint32_t model)
{
    /* Acoustic piano soundboard main bridge/rib/cavity modal frequencies (Hz) */
    static const float SB_FREQ[6][4] = {
        { 108.0f, 232.0f, 488.0f, 1140.0f }, /* GRAND */
        { 138.0f, 286.0f, 590.0f, 1320.0f }, /* UPRIGHT */
        {  96.0f, 204.0f, 412.0f,  860.0f }, /* FELT */
        { 165.0f, 430.0f, 980.0f, 2240.0f }, /* PREP */
        { 148.0f, 360.0f, 820.0f, 1980.0f }, /* TACK */
        { 195.0f, 490.0f, 1080.0f, 2400.0f },/* TINE */
    };
    static const float SB_R[6][4] = {
        { 0.994f, 0.992f, 0.988f, 0.982f },
        { 0.992f, 0.990f, 0.985f, 0.978f },
        { 0.995f, 0.992f, 0.986f, 0.976f },
        { 0.996f, 0.994f, 0.991f, 0.988f },
        { 0.990f, 0.987f, 0.982f, 0.975f },
        { 0.996f, 0.994f, 0.990f, 0.984f },
    };
    static const float SB_G[6][4] = {
        { 0.042f, 0.036f, 0.028f, 0.022f },
        { 0.038f, 0.040f, 0.030f, 0.020f },
        { 0.046f, 0.032f, 0.020f, 0.012f },
        { 0.036f, 0.042f, 0.038f, 0.032f },
        { 0.034f, 0.038f, 0.036f, 0.034f },
        { 0.040f, 0.034f, 0.026f, 0.018f },
    };
    uint32_t m = model < 6u ? model : 0u;
    uint32_t b;
    float inv_fs = 1.0f / (float)FS;
    for (b = 0u; b < 4u; b++) {
        float w = SB_FREQ[m][b] * inv_fs;
        float r = SB_R[m][b];
        vs->sb_c1[b] = 2.0f * r * fm_cosf(w * 6.28318530718f);
        vs->sb_c2[b] = -(r * r);
        vs->sb_g[b]  = SB_G[m][b];
        vs->sb_y1[b] = 0.0f;
        vs->sb_y2[b] = 0.0f;
    }
}

static void ppm_note_on(track_t *t, voice_t *v)
{
    uint32_t note = v->note;
    uint32_t vel  = v->vel ? v->vel : 100u;
    uint32_t p = (uint32_t)(t - trk);
    uint32_t vi = (uint32_t)(v - t->v) % PPM_POLY;
    if (p >= NPART) return;

    piano_pm_mem_t *mem = (piano_pm_mem_t *)ENG_MEM(p);
    ppm_voice_t *vs = &mem->v[vi];
    uint32_t model = (uint32_t)clamp(t->p[P_E0], 0, 5);
    float hammer01 = (float)clamp(t->p[P_E1], 0, 127) * (1.0f / 127.0f);
    float vel01 = (float)vel * (1.0f / 127.0f);
    float f0 = 440.0f * fm_exp2f(((float)note - 69.0f) * (1.0f / 12.0f));
    uint32_t s;

    for (s = 0u; s < PPM_STRINGS; s++) {
        memset(ppm_dl[p][vi][s], 0, sizeof(ppm_dl[p][vi][s]));
        vs->wp[s] = 0u;
        vs->ap_x[s] = 0.0f;
        vs->ap_y[s] = 0.0f;
        vs->lp_y[s] = 0.0f;
    }

    ppm_init_soundboard(vs, model);
    vs->f0 = f0;
    vs->note = (uint8_t)note;
    vs->vel_g = 0.25f + 0.75f * vel01;

    /* v5.38 Chaigne & Askenfelt (JASA 1994): pitch-scaled hammer contact time T_c ~ f0^-0.65 (no spectral nulls in B5..C7) */
    float dur_ms = 4.2f - 2.6f * hammer01 - 0.9f * vel01;
    if (model == 2u) dur_ms += 1.6f;      /* FELT softer */
    else if (model == 4u) dur_ms -= 1.2f; /* TACK harder */
    float p_scale = fm_powf(f0 / 130.81f, -0.65f);
    dur_ms = fm_clampf(dur_ms * p_scale, 0.28f, 5.5f);
    vs->h_phase = 0.0f;
    vs->h_inc = 1000.0f / (dur_ms * (float)FS);
    vs->h_amp = (0.48f + 0.34f * vel01) * (model == 4u ? 1.15f : 1.0f);
    vs->h_pow = 2.4f - 1.3f * hammer01;
    vs->symp_y = 0.0f;
    vs->symp_lp = 0.0f;
    vs->damper_env = 0.0f;
    vs->dc_x = 0.0f;
    vs->dc_y = 0.0f;
    vs->prev_gate = 1u;
    vs->active = 1u;
}

static inline float ppm_lagrange_read(const float *buf, uint16_t wp, float delay)
{
    int32_t d_int = (int32_t)delay;
    float frac = delay - (float)d_int;
    if (d_int < 2) { d_int = 2; frac = 0.0f; }
    if (d_int > (int32_t)(PPM_DL_LEN - 4u)) { d_int = (int32_t)(PPM_DL_LEN - 4u); frac = 0.0f; }
    /* Ordered in increasing delay: d_int-1, d_int, d_int+1, d_int+2 so frac interpolates d_int -> d_int+1 */
    float y0 = buf[(wp + PPM_DL_LEN - (uint32_t)(d_int - 1)) & PPM_DL_MASK];
    float y1 = buf[(wp + PPM_DL_LEN - (uint32_t)d_int) & PPM_DL_MASK];
    float y2 = buf[(wp + PPM_DL_LEN - (uint32_t)(d_int + 1)) & PPM_DL_MASK];
    float y3 = buf[(wp + PPM_DL_LEN - (uint32_t)(d_int + 2)) & PPM_DL_MASK];
    /* 4-point cubic Lagrange */
    float fm1 = frac + 1.0f, fm2 = frac - 1.0f, fm3 = frac - 2.0f;
    return (-frac * fm2 * fm3 * (1.0f / 6.0f)) * y0 +
           (fm1 * fm2 * fm3 * 0.5f) * y1 +
           (-fm1 * frac * fm3 * 0.5f) * y2 +
           (fm1 * frac * fm2 * (1.0f / 6.0f)) * y3;
}

static void piano_pm_render_f32(track_t *t, voice_t *v, float *out_l, float *out_r, uint32_t n, const vmod_t *m)
{
    uint32_t p = (uint32_t)(t - trk);
    uint32_t vi = (uint32_t)(v - t->v) % PPM_POLY;
    if (p >= NPART || !out_l || !out_r || n == 0u || n > CTL) return;

    piano_pm_mem_t *mem = (piano_pm_mem_t *)ENG_MEM(p);
    ppm_voice_t *vs = &mem->v[vi];
    if (!vs->active) return;

    uint32_t model = (uint32_t)clamp(t->p[P_E0], 0, 5);
    float stiff01  = (float)clamp(t->p[P_E2], 0, 127) * (1.0f / 127.0f);
    float uni01    = (float)clamp(t->p[P_E3], 0, 127) * (1.0f / 127.0f);
    float body01   = (float)clamp(t->p[P_E4], 0, 127) * (1.0f / 127.0f);
    float symp01   = (float)clamp(t->p[P_E5], 0, 127) * (1.0f / 127.0f);
    float damp01   = (float)clamp(t->p[P_E6], 0, 127) * (1.0f / 127.0f);
    float tone01   = (float)clamp(t->p[P_E7], 0, 127) * (1.0f / 127.0f);

    float f0 = vs->f0;
    if (m->inc > 0u) {
        float tgt = (float)m->inc * ((float)FS / 4294967296.0f);
        if (tgt > 20.0f && tgt < 6000.0f) f0 = tgt;
    }

    float base_dl = fm_clampf((float)FS / f0 - 1.5f, 4.0f, (float)(PPM_DL_LEN - 8u));
    /* Pitch-scaled string detune for 3-string unison chorus */
    float det = uni01 * (0.00045f + 0.0018f * (model == 3u ? 2.8f : 1.0f));
    float dls[PPM_STRINGS] = {
        base_dl * (1.0f - det),
        base_dl,
        base_dl * (1.0f + det * 1.13f),
    };
    /* Stiff-string 1st-order allpass dispersion coefficient + exact phase-delay pitch compensation */
    float ap_a = fm_clampf(-0.08f - stiff01 * 0.58f * (0.35f + 0.65f * fm_clampf(f0 / 1200.0f, 0.0f, 1.0f)), -0.78f, -0.02f);
    float ap_pd = (1.0f - ap_a) / (1.0f + ap_a); /* low-freq phase delay of H(z)=(a+z^-1)/(1+a*z^-1) */
    base_dl = fm_clampf((float)FS / f0 - ap_pd - 0.5f, 4.0f, (float)(PPM_DL_LEN - 8u));
    dls[0] = base_dl * (1.0f - det);
    dls[1] = base_dl;
    dls[2] = base_dl * (1.0f + det * 1.13f);
    /* Subtle key-off felt damper thump trigger */
    if (vs->prev_gate && !v->gate && model <= 2u) {
        vs->damper_env = 0.055f * (0.4f + 0.6f * vs->vel_g);
    }
    vs->prev_gate = (uint8_t)(v->gate ? 1u : 0u);
    /* v5.38: frequency-compensated 1-pole loop loss (prevents O(f0^3) T60 collapse above B5) */
    float base_lp = fm_clampf(0.58f + (1.0f - damp01) * 0.30f - (model == 2u ? 0.08f : 0.0f), 0.32f, 0.92f);
    float hi_comp = fm_clampf((f0 - 440.0f) / 3200.0f, 0.0f, 1.0f);
    float lp_g = fm_clampf(base_lp + hi_comp * (0.94f - base_lp) * 0.85f, 0.32f, 0.95f);
    /* Exact 1-pole LP phase delay compensation: (1 - lp_g) / lp_g */
    float lp_pd = (1.0f - lp_g) / lp_g;
    base_dl = fm_clampf((float)FS / f0 - ap_pd - lp_pd, 4.0f, (float)(PPM_DL_LEN - 8u));
    dls[0] = base_dl * (1.0f - det);
    dls[1] = base_dl;
    dls[2] = base_dl * (1.0f + det * 1.13f);
    float fb_hi = fm_clampf((f0 - 520.0f) / 3000.0f, 0.0f, 1.0f) * 0.00045f;
    float fb_g = fm_clampf(0.9995f - damp01 * 0.0017f + (f0 < 180.0f ? 0.0002f : 0.0f) + fb_hi, 0.9945f, 0.99985f);
    if (!v->gate)
        fb_g *= 0.9965f; /* natural damper felt fall */

    float a0 = m ? ((float)m->amp0 * (1.0f / 32768.0f)) : 1.0f;
    float a1 = m ? ((float)m->amp1 * (1.0f / 32768.0f)) : a0;
    float da = (a1 - a0) / (float)n;
    float gain_cur = a0 * vs->vel_g;
    float gain_step = da * vs->vel_g;
    if (a0 <= 1e-6f && a1 <= 1e-6f && !v->gate) return;

    fl_f32x4_t vc1 = fl_vloadu4(vs->sb_c1);
    fl_f32x4_t vc2 = fl_vloadu4(vs->sb_c2);
    fl_f32x4_t vg  = fl_vloadu4(vs->sb_g);
    fl_f32x4_t vy1 = fl_vloadu4(vs->sb_y1);
    fl_f32x4_t vy2 = fl_vloadu4(vs->sb_y2);

    float dcx = vs->dc_x, dcy = vs->dc_y;
    float lid_lp = vs->symp_lp;
    float lid_c = 0.14f + 0.72f * tone01;
    uint32_t i, s;

    for (i = 0u; i < n; i++) {
        /* 1. Asymmetric null-free felt hammer excitation pulse using vs->h_pow (Chaigne & Askenfelt 1994) */
        float exc = 0.0f;
        if (vs->h_phase < 1.0f) {
            float s_h = fm_sin_turns(vs->h_phase * 0.5f);
            float h_env = fm_powf(fm_clampf(s_h, 0.0f, 1.0f), vs->h_pow);
            /* Skewed biphasic derivative avoids both DC thump and O(1/f^4) spectral nulls */
            float h_bi = h_env * (1.0f - 2.0f * vs->h_phase);
            exc = vs->h_amp * 1.35f * h_bi;
            if (model == 4u && vs->h_phase < 0.28f)
                exc += 0.35f * vs->h_amp * fm_sin_turns(vs->h_phase * 3.5f); /* tack metallic transient */
            vs->h_phase += vs->h_inc;
        }
        /* Key-off felt damper thump (low wood-felt impulse) */
        if (vs->damper_env > 1e-4f) {
            exc += vs->damper_env * fm_sin_turns(vs->damper_env * 6.0f);
            vs->damper_env *= 0.968f;
        }

        /* 2. 3-string unison stiff waveguide step */
        float str_l = 0.0f, str_r = 0.0f;
        float str_sum = 0.0f;
        for (s = 0u; s < PPM_STRINGS; s++) {
            float y = ppm_lagrange_read(ppm_dl[p][vi][s], vs->wp[s], dls[s]);
            /* Stiffness dispersion allpass */
            float ap = ap_a * y + vs->ap_x[s] - ap_a * vs->ap_y[s];
            vs->ap_x[s] = y;
            vs->ap_y[s] = ap;
            /* String loss lowpass */
            vs->lp_y[s] += lp_g * (ap - vs->lp_y[s]);
            float w = fm_clampf(exc * (s == 1u ? 0.42f : 0.34f) + vs->lp_y[s] * fb_g, -2.5f, 2.5f);
            ppm_dl[p][vi][s][vs->wp[s]] = w;
            vs->wp[s] = (uint16_t)((vs->wp[s] + 1u) & PPM_DL_MASK);
            str_sum += y;
            if (s == 0u) str_l += y * 0.85f;
            else if (s == 1u) { str_l += y * 0.5f; str_r += y * 0.5f; }
            else str_r += y * 0.85f;
        }
        str_sum *= (1.0f / 3.0f);

        /* 3. NEON 4-band soundboard modal resonator bank + 1/7 strike-point comb nuance
         * v5.38: attenuate raw hammer transient feeding low soundboard modes (eliminates 204 Hz woody thump) */
        float sb_att = (vs->h_phase < 1.0f) ? 0.30f : 1.0f;
        float strike_tap = ppm_lagrange_read(ppm_dl[p][vi][1], vs->wp[1], dls[1] * (1.0f / 7.0f));
        float str_comb = (str_sum - 0.22f * strike_tap) * sb_att;
        fl_f32x4_t vexc = fl_vsplat4(str_comb);
        fl_f32x4_t vnew = fl_vfma4(vc1, vy1, fl_vfma4(vc2, vy2, vexc));
        fl_f32x4_t vout = fl_vmul4(vnew, vg);
        vy2 = vy1;
        vy1 = vnew;
        float sb = fl_vhsum4(vout) * (0.45f + 1.15f * body01);

        /* 4. Sympathetic string bloom */
        float symp = 0.0f;
        if (symp01 > 0.01f) {
            vs->symp_y = vs->symp_y * 0.9965f + (str_sum + sb * 0.4f) * 0.018f * symp01;
            symp = vs->symp_y;
        }

        /* v5.38: balanced clean loudness after reverting v5.37 +7.6 dB clipping boost */
        float ml = (str_l * 0.90f + sb * 0.80f + symp) * 2.05f;
        float mr = (str_r * 0.90f + sb * 0.80f + symp * 0.85f) * 2.05f;
        /* Lid tone control + DC guard + warm safety clip */
        lid_lp += lid_c * (0.5f * (ml + mr) - lid_lp);
        float diff = 0.5f * (ml - mr);
        float yl = fm_tanhf((lid_lp + diff) * 0.88f) * 1.05f;
        float yr = fm_tanhf((lid_lp - diff) * 0.88f) * 1.05f;
        float dc_in = 0.5f * (yl + yr);
        float dc_o = dc_in - dcx + 0.996f * dcy; dcx = dc_in; dcy = dc_o;
        float corr = dc_o - dc_in;
        out_l[i] += (yl + corr) * gain_cur;
        out_r[i] += (yr + corr) * gain_cur;
        gain_cur += gain_step;
    }

    fl_vstoreu4(vs->sb_y1, vy1);
    fl_vstoreu4(vs->sb_y2, vy2);
    vs->symp_lp = fm_flush(lid_lp);
    vs->dc_x = fm_flush(dcx);
    vs->dc_y = fm_flush(dcy);
}

static void ppm_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    float fl[CTL], fr[CTL];
    uint32_t i;
    if (!out || n == 0u || n > CTL) return;
    memset(fl, 0, n * sizeof(float));
    memset(fr, 0, n * sizeof(float));
    piano_pm_render_f32(t, v, fl, fr, n, m);
    for (i = 0u; i < n; i++) {
        float mf = 0.5f * (fl[i] + fr[i]) * 32768.0f;
        out[i] += clamp((int32_t)mf, -32767, 32767);
    }
}

/* 24 ALL-CAPS English Factory Presets */
static const preset_t PPM_PRESETS[PPM_N_PRESETS] = {
    /* MODEL, HAMMER, STIFF, UNISON, BODY, SYMP, DAMP, TONE | {A,D,S,R}, fenv, mono, FX, PAT */
    { "CONCERT GRAND",    { 0, 58, 42, 34, 66, 48, 28, 78 }, {  0, 94,  58, 62 }, 18, 0, FX(0, 14, 18, 56), PAT(3) },
    { "INTIMATE FELT",    { 2, 22, 30, 26, 72, 56, 42, 42 }, {  4, 92,  46, 68 }, 14, 0, FX(0, 12, 16, 64), PAT(5) },
    { "BRIGHT POP GRAND", { 0, 96, 48, 38, 58, 36, 22,108 }, {  0, 90,  64, 52 }, 22, 0, FX(0, 18, 22, 48), PAT(4) },
    { "WARM UPRIGHT",     { 1, 46, 52, 44, 78, 42, 38, 62 }, {  0, 88,  52, 54 }, 16, 0, FX(0, 14, 14, 48), PAT(6) },
    { "JAZZ CLUB GRAND",  { 0, 52, 38, 28, 62, 54, 34, 70 }, {  0, 92,  56, 58 }, 18, 0, FX(0, 16, 20, 62), PAT(3) },
    { "SALOON HONKY TONK",{ 1, 88, 62,118, 72, 32, 34, 96 }, {  0, 84,  48, 44 }, 20, 0, FX(2, 16, 18, 40), PAT(6) },
    { "TACK PIANO",       { 4,114, 58, 52, 54, 24, 42,116 }, {  0, 80,  36, 38 }, 24, 0, FX(2, 12, 16, 38), PAT(6) },
    { "PREPARED BOLT",    { 3, 98,108, 92, 84, 62, 26, 94 }, {  0, 96,  28, 72 }, 22, 0, FX(0, 18, 28, 68), PAT(12) },
    { "CINEMATIC SOFT",   { 2, 28, 34, 30, 82, 74, 36, 48 }, {  6, 98,  52, 84 }, 14, 0, FX(0, 22, 28, 82), PAT(5) },
    { "HARP GRAND",       { 0, 72, 22, 18, 74, 88, 18, 86 }, {  0, 96,  42, 78 }, 16, 0, FX(0, 18, 30, 76), PAT(7) },
    { "MODERN BALLAD",    { 0, 64, 40, 32, 68, 58, 26, 84 }, {  0, 94,  62, 66 }, 18, 0, FX(0, 20, 26, 68), PAT(3) },
    { "STUDIO GRAND",     { 0, 68, 44, 28, 60, 42, 30, 88 }, {  0, 92,  60, 56 }, 18, 0, FX(0, 12, 14, 42), PAT(4) },
    { "VINTAGE ELECTRO",  { 5, 76, 32, 42, 48, 30, 32, 92 }, {  0, 88,  66, 48 }, 20, 0, FX(2, 28, 24, 52), PAT(4) },
    { "DUSTY LOFI FELT",  { 2, 18, 58, 74, 76, 46, 52, 36 }, {  6, 88,  40, 60 }, 16, 0, FX(4, 20, 28, 66), PAT(5) },
    { "GLASS HAMMER",     { 5,112, 76, 22, 56, 64, 20,118 }, {  0, 94,  38, 74 }, 20, 0, FX(0, 24, 34, 78), PAT(7) },
    { "CRYSTAL GRAND",    { 0, 88, 66, 30, 62, 72, 18,112 }, {  0, 96,  44, 76 }, 18, 0, FX(0, 22, 30, 76), PAT(7) },
    { "DARK CHAMBER",     { 2, 36, 46, 36, 84, 60, 40, 44 }, {  4, 94,  48, 72 }, 16, 0, FX(0, 16, 24, 72), PAT(5) },
    { "ORCHESTRAL GRAND", { 0, 62, 44, 40, 78, 66, 24, 82 }, {  0, 96,  62, 70 }, 18, 0, FX(0, 20, 26, 78), PAT(3) },
    { "STAGE ROCK GRAND", { 0,104, 52, 44, 52, 28, 26,114 }, {  0, 88,  68, 48 }, 24, 0, FX(4, 14, 18, 42), PAT(4) },
    { "NEOCLASSICAL FELT",{ 2, 26, 28, 24, 80, 68, 38, 52 }, {  4, 96,  50, 76 }, 14, 0, FX(0, 18, 26, 78), PAT(5) },
    { "MUTED PALM PIANO", { 1, 34, 42, 28, 64, 14, 88, 46 }, {  0, 62,  16, 28 }, 20, 0, FX(0, 10, 16, 36), PAT(6) },
    { "RESONANT SOUNDING",{ 0, 48, 82, 48, 96,112, 14, 74 }, {  6, 98,  46, 88 }, 16, 0, FX(0, 26, 36, 86), PAT(5) },
    { "TOY CONCERT",      { 4,106, 94, 62, 46, 18, 58,118 }, {  0, 70,  18, 34 }, 22, 0, FX(0, 14, 20, 44), PAT(6) },
    { "METALLIC WIRE",    { 3,118,116, 78, 72, 70, 20,114 }, {  0, 96,  24, 80 }, 22, 0, FX(4, 22, 32, 74), PAT(12) },
    /* 24..25: v5.31 Rock Piano Pack (+2) */
    { "HONKY TONK ROCK",  { 1, 98, 68, 64, 58, 36, 30,108 }, {  0, 82,  54, 42 }, 26, 0, FX(6, 16, 14, 34), PAT(6) },
    { "ROCK BALLAD GRAND",{ 0, 74, 46, 32, 66, 60, 22, 92 }, {  0, 94,  64, 68 }, 20, 0, FX(2, 20, 26, 66), PAT(4) },
};

static uint32_t ppm_post(track_t *t, int32_t *out, uint32_t n)
{
    /* Global polyphonic sympathetic resonance bus (harp-like cross-string shimmer) */
    static float ppm_symp_bus[NPART][128];
    static uint8_t ppm_symp_wp[NPART];
    uint32_t p = (uint32_t)(t - trk) % NPART, i;
    float symp01 = (float)clamp(t->p[P_E5], 0, 127) * (1.0f / 127.0f);
    if (symp01 <= 0.02f || n == 0u || n > CTL) return 0u;
    float g = 0.09f * symp01;
    uint8_t wp = ppm_symp_wp[p];
    for (i = 0u; i < n; i++) {
        float x = (float)out[i] * (1.0f / 32768.0f);
        float d1 = ppm_symp_bus[p][(wp - 47u) & 127u];
        float d2 = ppm_symp_bus[p][(wp - 97u) & 127u];
        float res = 0.5f * (d1 + d2);
        ppm_symp_bus[p][wp] = fm_clampf(x * 0.45f + res * 0.72f, -2.0f, 2.0f);
        wp = (uint8_t)((wp + 1u) & 127u);
        out[i] = clamp(out[i] + (int32_t)(res * g * 32768.0f), -262144, 262144);
    }
    ppm_symp_wp[p] = wp;
    return 0u;
}

static const engine_t ENG_PIANO_PM = {
    .name       = "PIANO-PM",
    .page_title = { "PIANO-PM", "SOUNDBOARD" },
    .edit = {
        { "MODEL",  F_ENUM,   0,   5,  0, N_PPM_MODEL, 0 },
        { "HAMMER", F_PCT,    0, 127, 58, 0,           0 },
        { "STIFF",  F_PCT,    0, 127, 42, 0,           0 },
        { "UNISON", F_PCT,    0, 127, 34, 0,           0 },
        { "BODY",   F_PCT,    0, 127, 66, 0,           0 },
        { "SYMP",   F_PCT,    0, 127, 48, 0,           0 },
        { "DAMP",   F_PCT,    0, 127, 28, 0,           0 },
        { "TONE",   F_CUTOFF, 0, 127, 78, 0,           0 },
    },
    .presets  = PPM_PRESETS,
    .npresets = NELEM(PPM_PRESETS),
    .knob     = { P_E1, P_E2, P_E4, P_E7 },
    .poly     = PPM_POLY,
    .mem      = (uint16_t)sizeof(piano_pm_mem_t),
    .keep     = 0u,
    .note_on  = ppm_note_on,
    .render   = ppm_render,
    .post     = ppm_post,
};

#endif /* UNLEASHED_ENG_PIANO_PM_C */
