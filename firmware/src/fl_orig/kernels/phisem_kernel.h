/* SPDX-License-Identifier: MPL-2.0 OR GPL-3.0-only */
/* FL-Provenance: ORIGINAL_SOLO_AUTHORED */
/* Pure C11 multi-instance kernel: #92 PHISEM
 * Perry Cook (CMJ 1997) Physically Informed Stochastic Event Modeling.
 * Zero dependency on core.h, dsp_float.h, or any GPL shell. */
#ifndef FL_ORIG_PHISEM_KERNEL_H
#define FL_ORIG_PHISEM_KERNEL_H

#include "../fl_orig_dsp.h"

#ifdef __cplusplus
extern "C" {
#endif

#define FL_PHS_N_MDL 8u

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
} fl_phs_voice_t;

static inline uint32_t fl_phs_rng(uint32_t *s)
{
    uint32_t x = *s ? *s : 0x50484953u;
    x ^= x << 13; x ^= x >> 17; x ^= x << 5;
    *s = x;
    return x;
}

static inline float fl_phs_noise_bipolar(uint32_t *s)
{
    uint32_t r = fl_phs_rng(s);
    return (float)(r >> 8) * (2.0f / 16777216.0f) - 1.0f;
}

static inline void fl_phs_setup(fl_phs_voice_t *vs, const int16_t p[8], float fs, float f0)
{
    static const float FREQ_RAT[FL_PHS_N_MDL][4] = {
        { 4.20f, 6.80f, 9.50f, 12.10f },
        { 3.10f, 5.40f, 8.20f, 11.40f },
        { 1.80f, 3.20f, 5.70f,  8.60f },
        { 1.00f, 2.76f, 4.92f,  7.15f },
        { 2.00f, 3.41f, 5.18f,  7.88f },
        { 2.50f, 4.33f, 6.91f,  9.74f },
        { 0.90f, 2.15f, 4.40f,  7.30f },
        { 2.80f, 4.90f, 7.60f, 10.80f },
    };
    static const float TAU_MS[FL_PHS_N_MDL][4] = {
        {  8.5f,   7.5f,   6.0f,   4.5f },
        {  9.0f,   6.5f,   5.2f,   3.8f },
        { 32.0f,  24.0f,  16.0f,  11.0f },
        {135.0f,  85.0f,  52.0f,  34.0f },
        {210.0f, 145.0f,  95.0f,  62.0f },
        {180.0f, 110.0f,  72.0f,  46.0f },
        {  7.0f,   5.5f,   4.2f,   3.0f },
        { 95.0f,  62.0f,  40.0f,  26.0f },
    };
    uint32_t mdl = (uint32_t)flm_clampi(p[0], 0, (int32_t)(FL_PHS_N_MDL - 1u));
    float size01 = (float)flm_clampi(p[2], 0, 127) * (1.0f / 127.0f);
    float damp01 = (float)flm_clampi(p[3], 0, 127) * (1.0f / 127.0f);
    float bright = (float)flm_clampi(p[4], 0, 127) * (1.0f / 127.0f);
    float dec01  = (float)flm_clampi(p[5], 0, 127) * (1.0f / 127.0f);
    float tone_scl = 0.50f + (1.0f - size01) * 1.35f;
    float base_hz = flm_clampf(f0 * tone_scl, 90.0f, 2600.0f);
    float inv_fs = 1.0f / fs;
    float damp_mul = 0.22f + 1.95f * (1.0f - damp01);
    uint32_t b;
    for (b = 0u; b < 4u; b++) {
        float fk = flm_clampf(base_hz * FREQ_RAT[mdl][b], 100.0f, fs * 0.28f);
        float tau_s = flm_clampf(TAU_MS[mdl][b] * 0.001f * damp_mul, 0.0018f, 0.65f);
        float r = flm_clampf(flm_expf(-inv_fs / tau_s), 0.72f, 0.9992f);
        vs->c1[b] = 2.0f * r * flm_cosf(FLM_TAU * fk * inv_fs);
        vs->c2[b] = -(r * r);
        float tilt = (b == 0u) ? (1.0f - 0.35f * bright)
                               : (0.28f + 0.92f * bright * (0.45f + 0.22f * (float)b));
        vs->g[b] = flm_clampf(flm_sqrtf(1.0f - r * r) * 0.78f * tilt, 0.006f, 0.70f);
    }
    {
        float sys_tau_s = 0.025f + 1.35f * dec01 * dec01;
        vs->sys_dec = flm_expf(-inv_fs / sys_tau_s);
        float snd_tau_s = 0.0004f + 0.0041f * (1.0f - damp01) * (1.0f - 0.5f * bright);
        vs->snd_dec = flm_expf(-inv_fs / snd_tau_s);
    }
}

static inline void fl_phs_note_on(fl_phs_voice_t *vs, const int16_t p[8], float fs, uint8_t note, uint8_t vel, uint32_t seed)
{
    float f0 = 440.0f * flm_exp2f(((float)note - 69.0f) * (1.0f / 12.0f));
    uint32_t b;
    vs->f0 = f0;
    vs->vel_g = 0.35f + 0.65f * ((float)(vel ? vel : 100u) * (1.0f / 127.0f));
    vs->energy = 1.0f;
    vs->snd_level = 0.0f;
    vs->dc_lx = vs->active ? vs->dc_lx * 0.45f : 0.0f;
    vs->dc_ly = vs->active ? vs->dc_ly * 0.45f : 0.0f;
    vs->dc_rx = vs->active ? vs->dc_rx * 0.45f : 0.0f;
    vs->dc_ry = vs->active ? vs->dc_ry * 0.45f : 0.0f;
    if (!vs->active) {
        vs->rng = seed ? seed : (0x91A7B35Du ^ ((uint32_t)note * 2654435761u));
        for (b = 0u; b < 4u; b++) {
            vs->yl1[b] = vs->yl2[b] = vs->xl1[b] = vs->xl2[b] = 0.0f;
            vs->yr1[b] = vs->yr2[b] = vs->xr1[b] = vs->xr2[b] = 0.0f;
        }
    } else {
        vs->rng = (vs->rng * 1664525u + 1013904223u) ^ ((uint32_t)note * 2654435761u) ^ seed;
        for (b = 0u; b < 4u; b++) {
            vs->yl1[b] *= 0.45f; vs->yl2[b] *= 0.45f;
            vs->xl1[b] *= 0.45f; vs->xl2[b] *= 0.45f;
            vs->yr1[b] *= 0.45f; vs->yr2[b] *= 0.45f;
            vs->xr1[b] *= 0.45f; vs->xr2[b] *= 0.45f;
        }
    }
    fl_phs_setup(vs, p, fs, f0);
    vs->param_hash = 0u;
    vs->first_hit = 1u;
    vs->active = 1u;
}

static inline void fl_phs_render_f32(
    fl_phs_voice_t *vs,
    const fl_orig_voice_in_t *in,
    float a0,
    float a1,
    float tgt_hz,
    float cut_mod,
    float shape_mod,
    float poly_scl,
    float *out_l,
    float *out_r,
    uint32_t n)
{
    if (!vs || !vs->active || !in || !out_l || !out_r || n == 0u) return;
    if (a0 <= 1e-6f && a1 <= 1e-6f && !in->gate) return;

    float fs = in->sample_rate > 1000.0f ? in->sample_rate : 44100.0f;
    float f0 = (tgt_hz > 24.0f && tgt_hz < 4200.0f) ? tgt_hz : vs->f0;
    float f0_eff = flm_clampf(f0 * flm_exp2f(cut_mod * 1.2f), 40.0f, 3800.0f);

    uint32_t phash = ((uint32_t)flm_clampi(in->p[0], 0, 127))
                   ^ ((uint32_t)flm_clampi(in->p[2], 0, 127) << 7)
                   ^ ((uint32_t)flm_clampi(in->p[3], 0, 127) << 14)
                   ^ ((uint32_t)flm_clampi(in->p[4], 0, 127) << 21)
                   ^ ((uint32_t)flm_clampi(in->p[5], 0, 127) * 2654435761u)
                   ^ ((uint32_t)(f0_eff * 2.0f) * 40503u);
    if (phash != vs->param_hash) {
        fl_phs_setup(vs, in->p, fs, f0_eff);
        vs->param_hash = phash;
    }

    float dens01    = flm_clampf((float)flm_clampi(in->p[1], 0, 127) * (1.0f / 127.0f) + shape_mod * 0.5f, 0.0f, 1.0f);
    float sustain01 = (float)flm_clampi(in->p[6], 0, 127) * (1.0f / 127.0f);
    float spread    = (float)flm_clampi(in->p[7], 0, 127) * (1.0f / 127.0f);

    float da = (a1 - a0) / (float)n;
    float gain_cur = a0 * vs->vel_g * poly_scl;
    float gain_step = da * vs->vel_g * poly_scl;

    float rate_hz = (dens01 <= 0.02f) ? 0.0f : (1.5f + 218.5f * dens01 * dens01 * dens01);
    uint32_t prob_thr = (uint32_t)flm_clampf((rate_hz / fs) * 4294967295.0f, 0.0f, 4294967295.0f);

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
    float pan_l = 0.7071f, pan_r = 0.7071f;
    float agc_scale = (sustain01 > 0.05f || dens01 > 0.45f) ? 2.85f : 4.20f;
    uint32_t rng = vs->rng, i;

    for (i = 0u; i < n; i++) {
        if (in->gate && sustain01 > 0.02f) {
            float target = sustain01 * 0.78f;
            float ag_alpha = 52.0f / fs;
            energy += ag_alpha * (target - energy);
        } else {
            energy *= vs->sys_dec;
        }

        uint32_t hit = 0u;
        if (vs->first_hit) {
            vs->first_hit = 0u;
            hit = 1u;
        } else if (prob_thr > 0u && energy > 0.002f && fl_phs_rng(&rng) < prob_thr) {
            hit = 1u;
        }

        if (hit) {
            uint32_t r2 = fl_phs_rng(&rng);
            float amp_e = energy * (0.42f + 0.58f * ((float)(r2 & 0xFFFFu) * (1.0f / 65536.0f)));
            float pan = (((float)((r2 >> 16) & 0x3FFu) * (1.0f / 512.0f)) - 1.0f) * spread;
            pan_l = flm_clampf(0.7071f * (1.0f - 0.55f * pan), 0.15f, 1.0f);
            pan_r = flm_clampf(0.7071f * (1.0f + 0.55f * pan), 0.15f, 1.0f);
            snd_level += amp_e;
            if (snd_level > 2.2f) snd_level = 2.2f;
        }

        snd_level *= vs->snd_dec;
        float wn = fl_phs_noise_bipolar(&rng);
        float burst = snd_level * wn * (dens01 <= 0.08f ? 1.15f : 1.08f);
        fl_f32x4_t vx_l = fl_vsplat4(burst * pan_l);
        fl_f32x4_t vnew_l = fl_vfma4(vc1, vyl1, fl_vfma4(vc2, vyl2, fl_vmul4(vg, fl_vsub4(vx_l, vxl2))));
        vxl2 = vxl1; vxl1 = vx_l;
        vyl2 = vyl1; vyl1 = vnew_l;

        fl_f32x4_t vx_r = fl_vsplat4(burst * pan_r);
        fl_f32x4_t vnew_r = fl_vfma4(vc1, vyr1, fl_vfma4(vc2, vyr2, fl_vmul4(vg, fl_vsub4(vx_r, vxr2))));
        vxr2 = vxr1; vxr1 = vx_r;
        vyr2 = vyr1; vyr1 = vnew_r;

        float sl = flm_tanhf(fl_vhsum4(vnew_l) * agc_scale) * 0.72f;
        float sr = flm_tanhf(fl_vhsum4(vnew_r) * agc_scale) * 0.72f;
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
    vs->energy = flm_flush(energy);
    vs->snd_level = flm_flush(snd_level);
    vs->rng = rng;
    vs->dc_lx = flm_flush(dclx); vs->dc_ly = flm_flush(dcly);
    vs->dc_rx = flm_flush(dcrx); vs->dc_ry = flm_flush(dcry);
}

#ifdef __cplusplus
}
#endif

#endif /* FL_ORIG_PHISEM_KERNEL_H */
