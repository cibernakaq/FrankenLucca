/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * #92 PHISEM (ENG_PHISEM, ENGI_PHISEM = 92u) — v5.37
 * Clean-room Perry Cook Physically Informed Stochastic Event Modeling (CMJ 1997):
 *
 *   v5.37 Mathematical & DSP Overhaul:
 *     - Removed 176 Hz Poisson collision floor so DENS=0 produces pure discrete
 *       one-shot strikes (bamboo, glass, water drops, wood blocks) and higher DENS
 *       scales smoothly from sparse clicks to lush granular shakers/rainsticks.
 *     - Added Cook's 2nd envelope (sndLevel += energy; sndLevel *= snd_dec;
 *       exc = sndLevel * white_noise) for authentic micro-burst particle physics.
 *     - Replaced post-resonator pan-jumping (which caused broadband stereo AM crackle)
 *       with independent L/R 4-mode SIMD bandpass biquad banks (fl_simd.h).
 *     - True bandpass biquad H(z) = b0*(1 - z^-2) / (1 - c1*z^-1 - c2*z^-2) removes
 *       DC/sub rumble and unlocks BRIGHT control cleanly.
 *     - Live parameter & pitch-bend tracking in render + FS-invariant rates.
 *     - Redesigned 24 diverse ALL-CAPS EN presets (dry one-shots + shakers/rain/bells).
 *
 *   Zero heap, zero libm/Android/Win headers, native stereo float32 via ENG_RENDER_F32. */
#ifndef UNLEASHED_ENG_PHISEM_C
#define UNLEASHED_ENG_PHISEM_C

#include "../ul_dsp_compat.h"
#include "../../fl_simd.h"

#ifndef ENGI_PHISEM
#define ENGI_PHISEM 92u
#endif

#define PHS_POLY      8u
#define PHS_N_MDL     8u
#define PHS_N_PRESETS 24u

static const char *const N_PHS_MDL[] = {
    "MARACA", "CABASA", "RAINSTK", "BAMBOO", "SLEIGH", "SHARD", "GRAVEL", "TAMBOUR", 0
};

typedef struct {
    float yl1[4], yl2[4], xl1[4], xl2[4];
    float yr1[4], yr2[4], xr1[4], xr2[4];
    float c1[4], c2[4];
    float g[4];
    float energy;
    float snd_level;
    float snd_dec;
    float sys_dec;
    float dc_lx, dc_ly, dc_rx, dc_ry;
    float f0;
    float vel_g;
    uint32_t rng;
    uint32_t param_hash;
    uint8_t first_hit;
    uint8_t active;
} phs_voice_t;

typedef struct {
    phs_voice_t v[PHS_POLY];
} phs_mem_t;

ENG_MEM_FITS("PHISEM", sizeof(phs_mem_t));
_Static_assert(sizeof(phs_mem_t) <= 34816u, "PHISEM state over ENG_MEM_PART");

static inline uint32_t phs_rng(uint32_t *s)
{
    uint32_t x = *s ? *s : 0x50484953u;
    x ^= x << 13; x ^= x >> 17; x ^= x << 5;
    *s = x;
    return x;
}

static inline float phs_noise_bipolar(uint32_t *s)
{
    uint32_t r = phs_rng(s);
    return (float)(r >> 8) * (2.0f / 16777216.0f) - 1.0f;
}

static void phs_setup(phs_voice_t *vs, const track_t *t, float f0)
{
    static const float FREQ_RAT[PHS_N_MDL][4] = {
        { 4.20f, 6.80f, 9.50f, 12.10f }, /* MARACA */
        { 3.10f, 5.40f, 8.20f, 11.40f }, /* CABASA */
        { 1.80f, 3.20f, 5.70f,  8.60f }, /* RAINSTK */
        { 1.00f, 2.76f, 4.92f,  7.15f }, /* BAMBOO */
        { 2.00f, 3.41f, 5.18f,  7.88f }, /* SLEIGH */
        { 2.50f, 4.33f, 6.91f,  9.74f }, /* SHARD */
        { 0.90f, 2.15f, 4.40f,  7.30f }, /* GRAVEL */
        { 2.80f, 4.90f, 7.60f, 10.80f }, /* TAMBOUR */
    };
    /* Modal decay times in milliseconds (FS-invariant) */
    static const float TAU_MS[PHS_N_MDL][4] = {
        {  8.5f,   7.5f,   6.0f,   4.5f }, /* MARACA */
        {  9.0f,   6.5f,   5.2f,   3.8f }, /* CABASA */
        { 32.0f,  24.0f,  16.0f,  11.0f }, /* RAINSTK */
        {135.0f,  85.0f,  52.0f,  34.0f }, /* BAMBOO */
        {210.0f, 145.0f,  95.0f,  62.0f }, /* SLEIGH */
        {180.0f, 110.0f,  72.0f,  46.0f }, /* SHARD */
        {  7.0f,   5.5f,   4.2f,   3.0f }, /* GRAVEL */
        { 95.0f,  62.0f,  40.0f,  26.0f }, /* TAMBOUR */
    };
    uint32_t mdl = (uint32_t)clamp(t->p[P_E0], 0, (int32_t)(PHS_N_MDL - 1u));
    float size01 = (float)clamp(t->p[P_E2], 0, 127) * (1.0f / 127.0f);
    float damp01 = (float)clamp(t->p[P_E3], 0, 127) * (1.0f / 127.0f);
    float bright = (float)clamp(t->p[P_E4], 0, 127) * (1.0f / 127.0f);
    float dec01  = (float)clamp(t->p[P_E5], 0, 127) * (1.0f / 127.0f);
    float tone_scl = 0.50f + (1.0f - size01) * 1.35f;
    float base_hz = fm_clampf(f0 * tone_scl, 90.0f, 2600.0f);
    float fs = (float)FS;
    float inv_fs = 1.0f / fs;
    float damp_mul = 0.22f + 1.95f * (1.0f - damp01);
    uint32_t b;
    for (b = 0u; b < 4u; b++) {
        float fk = fm_clampf(base_hz * FREQ_RAT[mdl][b], 100.0f, fs * 0.28f);
        float tau_s = fm_clampf(TAU_MS[mdl][b] * 0.001f * damp_mul, 0.0018f, 0.65f);
        float r = fm_clampf(fm_expf(-inv_fs / tau_s), 0.72f, 0.9992f);
        vs->c1[b] = 2.0f * r * fm_cosf(FM_TWO_PI * fk * inv_fs);
        vs->c2[b] = -(r * r);
        /* Energy-normalized bandpass gain (FS- & tau-invariant RMS for broadband bursts):
         * H(z) = g*(1 - z^-2)/(1 - c1*z^-1 - c2*z^-2) has noise power gain 2*g^2/(1 - r^2). */
        float tilt = (b == 0u) ? (1.0f - 0.35f * bright)
                               : (0.28f + 0.92f * bright * (0.45f + 0.22f * (float)b));
        vs->g[b] = fm_clampf(fm_sqrtf(1.0f - r * r) * 0.78f * tilt, 0.006f, 0.70f);
    }
    /* System energy decay (25 ms .. 1.4 s, FS-invariant) */
    {
        float sys_tau_s = 0.025f + 1.35f * dec01 * dec01;
        vs->sys_dec = fm_expf(-inv_fs / sys_tau_s);
        /* Cook's 2nd envelope (micro-burst noise duration: 0.4 ms .. 4.5 ms) */
        float snd_tau_s = 0.0004f + 0.0041f * (1.0f - damp01) * (1.0f - 0.5f * bright);
        vs->snd_dec = fm_expf(-inv_fs / snd_tau_s);
    }
}

static void phs_note_on(track_t *t, voice_t *v)
{
    uint32_t p = (uint32_t)(t - trk);
    uint32_t vi = (uint32_t)(v - t->v) % PHS_POLY;
    if (p >= NPART) return;
    phs_mem_t *mem = (phs_mem_t *)ENG_MEM(p);
    phs_voice_t *vs = &mem->v[vi];
    float f0 = 440.0f * fm_exp2f(((float)v->note - 69.0f) * (1.0f / 12.0f));
    uint32_t b;
    vs->f0 = f0;
    vs->vel_g = 0.35f + 0.65f * ((float)(v->vel ? v->vel : 100u) * (1.0f / 127.0f));
    vs->energy = 1.0f;
    vs->snd_level = 0.0f;
    vs->dc_lx = vs->active ? vs->dc_lx * 0.45f : 0.0f;
    vs->dc_ly = vs->active ? vs->dc_ly * 0.45f : 0.0f;
    vs->dc_rx = vs->active ? vs->dc_rx * 0.45f : 0.0f;
    vs->dc_ry = vs->active ? vs->dc_ry * 0.45f : 0.0f;
    if (!vs->active) {
        vs->rng = 0x91A7B35Du ^ (v->note * 2654435761u) ^ (vi * 40503u + 1u) ^ (p * 12289u);
    } else {
        vs->rng = (vs->rng * 1664525u + 1013904223u) ^ (v->note * 2654435761u) ^ (p * 12289u);
    }
    if (!vs->active) {
        for (b = 0u; b < 4u; b++) {
            vs->yl1[b] = vs->yl2[b] = vs->xl1[b] = vs->xl2[b] = 0.0f;
            vs->yr1[b] = vs->yr2[b] = vs->xr1[b] = vs->xr2[b] = 0.0f;
        }
    } else {
        for (b = 0u; b < 4u; b++) {
            vs->yl1[b] *= 0.45f; vs->yl2[b] *= 0.45f;
            vs->xl1[b] *= 0.45f; vs->xl2[b] *= 0.45f;
            vs->yr1[b] *= 0.45f; vs->yr2[b] *= 0.45f;
            vs->xr1[b] *= 0.45f; vs->xr2[b] *= 0.45f;
        }
    }
    phs_setup(vs, t, f0);
    vs->param_hash = 0u;
    vs->first_hit = 1u;
    vs->active = 1u;
}

static void phisem_render_f32(track_t *t, voice_t *v, float *out_l, float *out_r, uint32_t n, const vmod_t *m)
{
    uint32_t p = (uint32_t)(t - trk);
    uint32_t vi = (uint32_t)(v - t->v) % PHS_POLY;
    if (p >= NPART || !out_l || !out_r || n == 0u || n > CTL) return;
    phs_mem_t *mem = (phs_mem_t *)ENG_MEM(p);
    phs_voice_t *vs = &mem->v[vi];
    if (!vs->active) return;

    float fs = (float)FS;
    float f0 = vs->f0;
    if (m && m->inc > 0u) {
        float tgt = (float)m->inc * (fs / 4294967296.0f);
        if (tgt > 24.0f && tgt < 4200.0f) f0 = tgt;
    }
    float cut_mod   = m ? ((float)m->cutoff * (1.0f / (127.0f * 256.0f))) : 0.0f;
    float shape_mod = m ? ((float)(m->shape - (64 << 8)) * (0.45f / 16384.0f)) : 0.0f;
    float f0_eff    = fm_clampf(f0 * fm_exp2f(cut_mod * 1.2f), 40.0f, 3800.0f);

    uint32_t phash = ((uint32_t)clamp(t->p[P_E0], 0, 127))
                   ^ ((uint32_t)clamp(t->p[P_E2], 0, 127) << 7)
                   ^ ((uint32_t)clamp(t->p[P_E3], 0, 127) << 14)
                   ^ ((uint32_t)clamp(t->p[P_E4], 0, 127) << 21)
                   ^ ((uint32_t)clamp(t->p[P_E5], 0, 127) * 2654435761u)
                   ^ ((uint32_t)(f0_eff * 2.0f) * 40503u);
    if (phash != vs->param_hash) {
        phs_setup(vs, t, f0_eff);
        vs->param_hash = phash;
    }

    float dens01    = fm_clampf((float)clamp(t->p[P_E1], 0, 127) * (1.0f / 127.0f) + shape_mod * 0.5f, 0.0f, 1.0f);
    float sustain01 = (float)clamp(t->p[P_E6], 0, 127) * (1.0f / 127.0f);
    float spread    = (float)clamp(t->p[P_E7], 0, 127) * (1.0f / 127.0f);

    float a0 = m ? ((float)m->amp0 * (1.0f / 32768.0f)) : 1.0f;
    float a1 = m ? ((float)m->amp1 * (1.0f / 32768.0f)) : a0;
    float da = (a1 - a0) / (float)n;
    float gain_cur = a0 * vs->vel_g;
    float gain_step = da * vs->vel_g;
    {
        uint32_t n_act = 0u, k;
        for (k = 0u; k < PHS_POLY; k++) {
            if (mem->v[k].active && (t->v[k].gate || t->v[k].env_out > 0 || t->v[k].env > 0))
                n_act++;
        }
        if (n_act > 1u) {
            float poly_scl = fm_rsqrtf(0.40f + 0.60f * (float)n_act);
            gain_cur *= poly_scl;
            gain_step *= poly_scl;
        }
    }
    if (a0 <= 1e-6f && a1 <= 1e-6f && !v->gate) return;

    /* Poisson collision rate: 0 hits/s at DENS<=0.02 (pure one-shot!), up to 220 hits/s max */
    float rate_hz = (dens01 <= 0.02f) ? 0.0f : (1.5f + 218.5f * dens01 * dens01 * dens01);
    uint32_t prob_thr = (uint32_t)fm_clampf((rate_hz / fs) * 4294967295.0f, 0.0f, 4294967295.0f);

    fl_f32x4_t vc1  = fl_vloadu4(vs->c1);
    fl_f32x4_t vc2  = fl_vloadu4(vs->c2);
    fl_f32x4_t vg   = fl_vloadu4(vs->g);
    fl_f32x4_t vyl1 = fl_vloadu4(vs->yl1);
    fl_f32x4_t vyl2 = fl_vloadu4(vs->yl2);
    fl_f32x4_t vxl1 = fl_vloadu4(vs->xl1);
    fl_f32x4_t vxl2 = fl_vloadu4(vs->xl2);
    fl_f32x4_t vyr1 = fl_vloadu4(vs->yr1);
    fl_f32x4_t vyr2 = fl_vloadu4(vs->yr2);
    fl_f32x4_t vxr1 = fl_vloadu4(vs->xr1);
    fl_f32x4_t vxr2 = fl_vloadu4(vs->xr2);

    float dclx = vs->dc_lx, dcly = vs->dc_ly, dcrx = vs->dc_rx, dcry = vs->dc_ry;
    float energy = vs->energy, snd_level = vs->snd_level;
    float exc_l_hold = 0.0f, exc_r_hold = 0.0f;
    float pan_l = 0.7071f, pan_r = 0.7071f;
    float agc_scale = (sustain01 > 0.05f || dens01 > 0.45f) ? 2.85f : 4.20f;
    uint32_t rng = vs->rng, i;

    for (i = 0u; i < n; i++) {
        /* Continuous agitation only when gate held & SHAKE > 0 */
        if (v->gate && sustain01 > 0.02f) {
            float target = sustain01 * 0.78f;
            float ag_alpha = 52.0f / fs;
            energy += ag_alpha * (target - energy);
        } else {
            energy *= vs->sys_dec;
        }

        /* Guaranteed clean first strike on note_on + Poisson collisions */
        uint32_t hit = 0u;
        if (vs->first_hit) {
            vs->first_hit = 0u;
            hit = 1u;
        } else if (prob_thr > 0u && energy > 0.002f && phs_rng(&rng) < prob_thr) {
            hit = 1u;
        }

        if (hit) {
            uint32_t r2 = phs_rng(&rng);
            float amp_e = energy * (0.42f + 0.58f * ((float)(r2 & 0xFFFFu) * (1.0f / 65536.0f)));
            float pan = (((float)((r2 >> 16) & 0x3FFu) * (1.0f / 512.0f)) - 1.0f) * spread;
            /* Equal-power L/R injection weights — rings smoothly in independent L/R banks! */
            pan_l = fm_clampf(0.7071f * (1.0f - 0.55f * pan), 0.15f, 1.0f);
            pan_r = fm_clampf(0.7071f * (1.0f + 0.55f * pan), 0.15f, 1.0f);
            snd_level += amp_e;
            if (snd_level > 2.2f) snd_level = 2.2f;
            /* Pure Cook micro-burst excitation without Dirac click spike */
            exc_l_hold = 0.0f;
            exc_r_hold = 0.0f;
        } else {
            exc_l_hold = 0.0f;
            exc_r_hold = 0.0f;
        }

        /* Perry Cook 2nd envelope: noise-modulated micro-burst excitation */
        snd_level *= vs->snd_dec;
        float wn = phs_noise_bipolar(&rng);
        float burst = snd_level * wn * (dens01 <= 0.08f ? 1.15f : 1.08f);
        float exc_l = exc_l_hold + burst * pan_l;
        float exc_r = exc_r_hold + burst * pan_r;

        /* 4-mode NEON true bandpass biquads: y = g*(x - x2) + c1*y1 + c2*y2 */
        fl_f32x4_t vx_l = fl_vsplat4(exc_l);
        fl_f32x4_t vnew_l = fl_vfma4(vc1, vyl1, fl_vfma4(vc2, vyl2, fl_vmul4(vg, fl_vsub4(vx_l, vxl2))));
        vxl2 = vxl1; vxl1 = vx_l;
        vyl2 = vyl1; vyl1 = vnew_l;

        fl_f32x4_t vx_r = fl_vsplat4(exc_r);
        fl_f32x4_t vnew_r = fl_vfma4(vc1, vyr1, fl_vfma4(vc2, vyr2, fl_vmul4(vg, fl_vsub4(vx_r, vxr2))));
        vxr2 = vxr1; vxr1 = vx_r;
        vyr2 = vyr1; vyr1 = vnew_r;

        float sl = fm_tanhf(fl_vhsum4(vnew_l) * agc_scale) * 0.72f;
        float sr = fm_tanhf(fl_vhsum4(vnew_r) * agc_scale) * 0.72f;

        float yl = sl - dclx + 0.9965f * dcly; dclx = sl; dcly = yl;
        float yr = sr - dcrx + 0.9965f * dcry; dcrx = sr; dcry = yr;
        out_l[i] += yl * gain_cur;
        out_r[i] += yr * gain_cur;
        gain_cur += gain_step;
    }

    fl_vstoreu4(vs->yl1, vyl1); fl_vstoreu4(vs->yl2, vyl2);
    fl_vstoreu4(vs->xl1, vxl1); fl_vstoreu4(vs->xl2, vxl2);
    fl_vstoreu4(vs->yr1, vyr1); fl_vstoreu4(vs->yr2, vyr2);
    fl_vstoreu4(vs->xr1, vxr1); fl_vstoreu4(vs->xr2, vxr2);
    vs->energy = fm_flush(energy);
    vs->snd_level = fm_flush(snd_level);
    vs->rng = rng;
    vs->dc_lx = fm_flush(dclx); vs->dc_ly = fm_flush(dcly);
    vs->dc_rx = fm_flush(dcrx); vs->dc_ry = fm_flush(dcry);
}

static void phs_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    float fl[CTL], fr[CTL];
    uint32_t i;
    if (!out || n == 0u || n > CTL) return;
    memset(fl, 0, n * sizeof(float));
    memset(fr, 0, n * sizeof(float));
    phisem_render_f32(t, v, fl, fr, n, m);
    for (i = 0u; i < n; i++)
        out[i] += clamp((int32_t)(0.5f * (fl[i] + fr[i]) * 32768.0f), -32767, 32767);
}

/* 24 Diverse ALL-CAPS English Factory Presets (alphabetical: dry one-shots + shakers + rain + bells) */
static const preset_t PHS_PRESETS[PHS_N_PRESETS] = {
    { "BAMBOO CHIMES",   { 3,  26, 48, 16, 86,  78,  0, 102 }, { 0, 88,   0, 74 }, 10, 0, FX(0, 18, 28, 74), PAT(12) },
    { "BAMBOO DROP",     { 3,   0, 62,  8, 74,  72,  0,  86 }, { 0, 86,   0, 68 },  8, 0, FX(0, 16, 24, 62), PAT(12) },
    { "BROKEN GLASS",    { 5,  48, 36, 10, 112, 58,  0, 108 }, { 0, 80,   0, 58 }, 12, 0, FX(2, 16, 30, 76), PAT(12) },
    { "CABASA GROOVE",   { 1,  86, 56, 68,  88, 38, 44,  68 }, { 0, 68,  42, 24 }, 14, 0, FX(0,  8, 12, 34), PAT(12) },
    { "CAVE DRIPS",      { 3,  18, 92, 12,  52, 88, 16,  94 }, { 0, 96,   0, 82 }, 10, 0, FX(0, 26, 38, 88), PAT(7)  },
    { "CLAY POT HIT",    { 6,   0, 98, 26,  38, 62,  0,  42 }, { 0, 74,   0, 40 }, 16, 0, FX(0, 10, 14, 42), PAT(12) },
    { "CRYSTAL PING",    { 5,   0, 24,  6, 120, 84,  0,  96 }, { 0, 92,   0, 84 },  8, 0, FX(0, 28, 38, 86), PAT(7)  },
    { "DESERT GRAVEL",   { 6,  64, 72, 74,  52, 58, 56,  86 }, { 0, 78,  68, 42 }, 16, 0, FX(2, 12, 16, 42), PAT(12) },
    { "FROST BELLS",     { 4,  32, 22,  8, 114, 88, 20, 104 }, { 0, 94,   0, 80 }, 10, 0, FX(0, 24, 34, 84), PAT(7)  },
    { "GOURD MARACA",    { 0,  78, 54, 62,  74, 24,  0,  58 }, { 0, 56,   0, 18 }, 12, 0, FX(0,  6,  8, 26), PAT(12) },
    { "ICE SHOWER",      { 5,  88, 18, 12, 118, 80, 72, 112 }, { 2, 90,  80, 72 }, 10, 0, FX(0, 26, 36, 82), PAT(7)  },
    { "JUNGLE SHAKER",   { 0, 102, 42, 48,  88, 46, 68,  92 }, { 0, 74,  72, 34 }, 12, 0, FX(0, 10, 16, 40), PAT(12) },
    { "METAL RAIN",      { 7,  72, 34, 18, 102, 86, 76,  98 }, { 4, 92,  84, 70 }, 12, 0, FX(0, 20, 28, 74), PAT(7)  },
    { "MONSOON STICK",   { 2,  94, 66, 34,  76, 98, 92, 104 }, { 8, 98,  98, 80 },  8, 0, FX(0, 22, 30, 80), PAT(5)  },
    { "PORCELAIN WIND",  { 3,  38, 30, 10, 106, 90, 52, 106 }, { 4, 96,  62, 78 }, 10, 0, FX(0, 26, 36, 82), PAT(7)  },
    { "RAIN ON TIN",     { 7,  82, 42, 30,  94, 78, 82,  94 }, { 2, 90,  88, 62 }, 12, 0, FX(0, 18, 26, 68), PAT(5)  },
    { "RAINSTICK LONG",  { 2,  62, 78, 24,  68, 96, 84,  96 }, { 6, 98,  92, 82 },  8, 0, FX(0, 24, 32, 82), PAT(5)  },
    { "SAND SHAKER",     { 6, 118, 26, 70,  84, 38, 62,  76 }, { 0, 72,  66, 30 }, 14, 0, FX(0,  8, 12, 36), PAT(12) },
    { "SHARP TAMBOUR",   { 7,  52, 44, 24, 108, 34,  0,  72 }, { 0, 62,   0, 28 }, 14, 0, FX(0, 10, 14, 38), PAT(12) },
    { "SLEIGH BELLS",    { 4,  74, 38, 14, 104, 52, 32,  90 }, { 0, 74,  34, 48 }, 10, 0, FX(0, 16, 22, 60), PAT(12) },
    { "SOFT MARACA",     { 0,  62, 70, 78,  54, 20,  0,  52 }, { 0, 50,   0, 16 }, 10, 0, FX(0,  6,  8, 22), PAT(12) },
    { "TEMPLE WIND",     { 3,  24, 74, 16,  72, 94, 78, 102 }, { 8, 98,  88, 84 }, 10, 0, FX(0, 26, 36, 86), PAT(5)  },
    { "WINTER CHIME",    { 4,   0, 18,  8, 124, 92,  0, 108 }, { 0, 94,   0, 86 }, 10, 0, FX(0, 26, 38, 86), PAT(7)  },
    { "WOOD BLOCK",      { 3,   0, 84, 46,  62, 28,  0,  46 }, { 0, 52,   0, 22 }, 14, 0, FX(0,  8, 12, 32), PAT(12) },
};

static const engine_t ENG_PHISEM = {
    .name       = "PHISEM",
    .page_title = { "PARTICLES", "RESONATOR" },
    .edit = {
        { "MODEL",  F_ENUM, 0, (int16_t)(PHS_N_MDL - 1u), 0, N_PHS_MDL, 0 },
        { "DENS",   F_PCT,  0, 127, 48, 0, 0 },
        { "SIZE",   F_PCT,  0, 127, 50, 0, 0 },
        { "DAMP",   F_PCT,  0, 127, 28, 0, 0 },
        { "BRIGHT", F_PCT,  0, 127, 86, 0, 0 },
        { "DECAY",  F_PCT,  0, 127, 64, 0, 0 },
        { "SHAKE",  F_PCT,  0, 127, 24, 0, 0 },
        { "SPREAD", F_PCT,  0, 127, 86, 0, 0 },
    },
    .presets  = PHS_PRESETS,
    .npresets = NELEM(PHS_PRESETS),
    .knob     = { P_E1, P_E2, P_E3, P_E6 },
    .poly     = PHS_POLY,
    .mem      = (uint16_t)sizeof(phs_mem_t),
    .note_on  = phs_note_on,
    .render   = phs_render,
};

#endif /* UNLEASHED_ENG_PHISEM_C */
