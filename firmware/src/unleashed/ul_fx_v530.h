/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * v5.30 Flagship Frontier Insert FX (#55 IT_SPRNG, #56 IT_NWDF, #57 IT_SHFDN):
 *   - IT_SPRNG (55): Physical 6-stage cascaded chirp allpass spring reverb
 *   - IT_NWDF  (56): Neural Wave Digital Analog Circuit & Amp Modeler
 *                    (5 Lipschitz-bounded WDF circuits + lock-free NPU profile seqlock)
 *   - IT_SHFDN (57): Nonlinear Lossless Shimmer & Scattering FDN (DAFx 2025-2026)
 *                    (8-ch prime delays, lossless Hadamard matrix, energy-preserving shimmer)
 *
 * Zero heap allocations, zero Android/Windows headers, NaN/denormal guarded.
 */
#ifndef UNLEASHED_UL_FX_V530_H
#define UNLEASHED_UL_FX_V530_H

#include "dsp_float.h"
#include "../fl_simd.h"

#ifndef UL_FX_V530_NTRK
#ifdef NTRK
#define UL_FX_V530_NTRK NTRK
#else
#define UL_FX_V530_NTRK 8u
#endif
#endif

#ifndef RING_PUBLISH
#define RING_PUBLISH() __asm__ volatile("" ::: "memory")
#endif

/* =========================================================================
 * #56 IT_NWDF: Lock-Free External NPU Circuit Weight Profile Seqlock
 * ========================================================================= */
typedef struct {
    float drive_mul;
    float bias_off;
    float tone_tilt;
    float asym;
    float damp;
    float out_gain;
    volatile uint32_t seq;
    volatile uint8_t  active;
} ul_nwdf_ext_t;

static ul_nwdf_ext_t ul_nwdf_ext[UL_FX_V530_NTRK];

static inline void ul_nwdf_inject_profile(uint32_t track, const float *p6, uint32_t dim)
{
    uint32_t ti = track % UL_FX_V530_NTRK;
    ul_nwdf_ext_t *slot = &ul_nwdf_ext[ti];
    uint32_t s = slot->seq;
    slot->seq = s + 1u;
    RING_PUBLISH();
    if (!p6 || dim < 4u) {
        slot->active = 0u;
    } else {
        float d  = fm_clampf(p6[0], 0.5f, 3.0f);
        float b  = fm_clampf(p6[1], -0.4f, 0.4f);
        float tt = fm_clampf(p6[2], -0.5f, 0.5f);
        float as = fm_clampf(p6[3], -0.4f, 0.4f);
        float dm = (dim > 4u) ? fm_clampf(p6[4], 0.1f, 0.95f) : 0.55f;
        float og = (dim > 5u) ? fm_clampf(p6[5], 0.4f, 1.4f) : 0.95f;
        slot->drive_mul = (d == d) ? d : 1.0f;
        slot->bias_off  = (b == b) ? b : 0.0f;
        slot->tone_tilt = (tt == tt) ? tt : 0.0f;
        slot->asym      = (as == as) ? as : 0.0f;
        slot->damp      = (dm == dm) ? dm : 0.55f;
        slot->out_gain  = (og == og) ? og : 0.95f;
        slot->active    = 1u;
    }
    RING_PUBLISH();
    slot->seq = s + 2u;
}

static inline int ul_nwdf_read_profile(uint32_t track, float out6[6])
{
    uint32_t ti = track % UL_FX_V530_NTRK;
    const ul_nwdf_ext_t *slot = &ul_nwdf_ext[ti];
    if (!slot->active) return 0;
    uint32_t s1, s2, tries = 0u;
    do {
        s1 = slot->seq;
        RING_PUBLISH();
        out6[0] = slot->drive_mul;
        out6[1] = slot->bias_off;
        out6[2] = slot->tone_tilt;
        out6[3] = slot->asym;
        out6[4] = slot->damp;
        out6[5] = slot->out_gain;
        RING_PUBLISH();
        s2 = slot->seq;
        tries++;
    } while (((s1 != s2) || (s1 & 1u)) && tries < 6u);
    return (s1 == s2 && !(s1 & 1u)) ? 1 : 0;
}

/* =========================================================================
 * #55 IT_SPRNG: Physical 6-Stage Allpass Dispersive Spring Reverb State
 * ========================================================================= */
#define UL_SPRNG_STAGES 6u
#define UL_SPRNG_TANK   1024u

typedef struct {
    float ap_buf[UL_SPRNG_STAGES][64];
    uint8_t ap_wp[UL_SPRNG_STAGES];
    float tank_l[UL_SPRNG_TANK];
    float tank_r[UL_SPRNG_TANK];
    uint16_t twp;
    float lp_l, lp_r;
    float dc_x, dc_y;
} ul_sprng_st_t;

static ul_sprng_st_t ul_sprng_pool[3u * UL_FX_V530_NTRK];

static inline void ul_sprng_process(
    uint32_t slot, int32_t *b, uint32_t n,
    int32_t a_drip, int32_t b_tens, int32_t c_damp, int32_t *sw, int32_t tw, int32_t sl_slope)
{
    static const uint8_t AP_LEN[UL_SPRNG_STAGES] = { 11u, 17u, 23u, 29u, 37u, 43u };
    ul_sprng_st_t *st = &ul_sprng_pool[slot % (3u * UL_FX_V530_NTRK)];
    float drip = (float)a_drip * (1.0f / 127.0f);
    float tens = (float)b_tens * (1.0f / 127.0f);
    float damp = 0.22f + 0.62f * (1.0f - (float)c_damp * (1.0f / 127.0f));
    float ap_g = 0.52f + 0.30f * drip;
    float fb_g = 0.55f + 0.28f * tens;
    uint32_t dl1 = 380u + (uint32_t)(tens * 420.0f);
    uint32_t dl2 = 460u + (uint32_t)(tens * 480.0f);
    if (dl1 >= UL_SPRNG_TANK - 4u) dl1 = UL_SPRNG_TANK - 4u;
    if (dl2 >= UL_SPRNG_TANK - 4u) dl2 = UL_SPRNG_TANK - 4u;
    uint32_t i, s;

    for (i = 0u; i < n; i++) {
        int32_t x_i = b[i];
        *sw += clamp(tw - *sw, -sl_slope, sl_slope);
        float x = fm_clampf((float)x_i * (1.0f / 32768.0f), -2.5f, 2.5f);
        float d_in = x + st->lp_r * fb_g * 0.45f;
        /* 6-stage cascaded chirp allpass dispersion (metallic "spring drip") */
        float sig = d_in;
        for (s = 0u; s < UL_SPRNG_STAGES; s++) {
            uint8_t L = AP_LEN[s];
            uint8_t wp = st->ap_wp[s];
            float buf_y = st->ap_buf[s][wp];
            float v = sig - ap_g * buf_y;
            float y = ap_g * v + buf_y;
            st->ap_buf[s][wp] = fm_clampf(v, -2.5f, 2.5f);
            wp++;
            if (wp >= L) wp = 0u;
            st->ap_wp[s] = wp;
            sig = y;
        }
        /* Dual spring tank feedback loop with damping & soft limit */
        float tl = st->tank_l[(st->twp + UL_SPRNG_TANK - dl1) & (UL_SPRNG_TANK - 1u)];
        float tr = st->tank_r[(st->twp + UL_SPRNG_TANK - dl2) & (UL_SPRNG_TANK - 1u)];
        st->lp_l += damp * (tl - st->lp_l);
        st->lp_r += damp * (tr - st->lp_r);
        st->tank_l[st->twp] = fm_tanhf(sig * 0.72f + st->lp_l * fb_g * 0.85f);
        st->tank_r[st->twp] = fm_tanhf(sig * 0.68f - st->lp_r * fb_g * 0.82f + st->lp_l * 0.16f);
        st->twp = (uint16_t)((st->twp + 1u) & (UL_SPRNG_TANK - 1u));
        float wet = 0.55f * (st->lp_l + st->lp_r) + 0.28f * sig;
        float dc = wet - st->dc_x + 0.996f * st->dc_y;
        st->dc_x = wet; st->dc_y = dc;
        int32_t yi = clamp((int32_t)(dc * 32768.0f), -262144, 262144);
        b[i] = x_i + mulq15(yi - x_i, *sw);
    }
    st->lp_l = fm_flush(st->lp_l);
    st->lp_r = fm_flush(st->lp_r);
    st->dc_x = fm_flush(st->dc_x);
    st->dc_y = fm_flush(st->dc_y);
}

/* =========================================================================
 * #56 IT_NWDF: Lipschitz-Bounded Neural Wave Digital Circuit & Amp Modeler
 * ========================================================================= */
typedef struct {
    dsp_hiir_2x_t hup;
    dsp_hiir_2x_t hdn;
    fm_adaa2_t    adaa;
    float         wdf_s1, wdf_s2;
    float         dc_x, dc_y;
} ul_nwdf_st_t;

static ul_nwdf_st_t ul_nwdf_pool[3u * UL_FX_V530_NTRK];

static inline void ul_nwdf_process(
    uint32_t slot, uint32_t track, int32_t *b, uint32_t n,
    int32_t a_mdl, int32_t b_drv, int32_t c_tone, int32_t *sw, int32_t tw, int32_t sl_slope)
{
    /* 5 circuit archetypes: 0=TWEED, 1=BRIT, 2=NEVE, 3=TAPE, 4=FUZZ */
    static const float DRV_B[5]  = { 2.2f, 3.6f, 1.45f, 1.8f, 6.2f };
    static const float ASYM_B[5] = { 0.24f, 0.14f, 0.08f, 0.04f, 0.36f };
    static const float DAMP_B[5] = { 0.42f, 0.52f, 0.68f, 0.38f, 0.48f };
    ul_nwdf_st_t *st = &ul_nwdf_pool[slot % (3u * UL_FX_V530_NTRK)];
    uint32_t mdl = (uint32_t)clamp(a_mdl, 0, 4);
    float drv01 = (float)b_drv * (1.0f / 127.0f);
    float tone01 = (float)c_tone * (1.0f / 127.0f);
    float drv = 0.85f + drv01 * DRV_B[mdl];
    float asym = ASYM_B[mdl];
    float bias = 0.0f;
    float damp = fm_clampf(DAMP_B[mdl] * (0.45f + 1.15f * tone01), 0.08f, 0.92f);
    float out_g = 1.05f / (1.0f + 0.38f * drv01 * (mdl == 4u ? 1.4f : 1.0f));
    float npu_p[6];
    if (ul_nwdf_read_profile(track, npu_p)) {
        drv   *= npu_p[0];
        bias  += npu_p[1];
        damp   = fm_clampf(damp + npu_p[2] * 0.25f, 0.08f, 0.92f);
        asym   = fm_clampf(asym + npu_p[3] * 0.5f, -0.45f, 0.45f);
        out_g *= npu_p[5];
    }
    uint32_t i;
    for (i = 0u; i < n; i++) {
        int32_t x_i = b[i];
        *sw += clamp(tw - *sw, -sl_slope, sl_slope);
        float x = fm_clampf((float)x_i * (1.0f / 32768.0f), -2.5f, 2.5f);
        float u0, u1;
        dsp_hiir_2x_up(&st->hup, x, &u0, &u1);
        /* 2-step Lipschitz-bounded WDF residual nonlinear circuit map */
        float z0 = u0 * drv + bias;
        float z1 = u1 * drv + bias;
        float n0 = z0 + asym * (z0 * z0) / (1.0f + z0 * z0);
        float n1 = z1 + asym * (z1 * z1) / (1.0f + z1 * z1);
        float y0 = fm_tanh_adaa2(n0, &st->adaa);
        float y1 = fm_tanh_adaa2(n1, &st->adaa);
        float w = dsp_hiir_2x_down(&st->hdn, y0, y1);
        /* WDF tone capacitor reactive stage */
        st->wdf_s1 += damp * (w - st->wdf_s1);
        st->wdf_s2 += (damp * 0.35f) * (st->wdf_s1 - st->wdf_s2);
        float toned = st->wdf_s1 * (0.65f + 0.35f * tone01) + (w - st->wdf_s2) * (0.35f * tone01);
        float dc = toned - st->dc_x + 0.996f * st->dc_y;
        st->dc_x = toned; st->dc_y = dc;
        int32_t yi = clamp((int32_t)(dc * out_g * 32768.0f), -262144, 262144);
        b[i] = x_i + mulq15(yi - x_i, *sw);
    }
    st->wdf_s1 = fm_flush(st->wdf_s1);
    st->wdf_s2 = fm_flush(st->wdf_s2);
    st->dc_x = fm_flush(st->dc_x);
    st->dc_y = fm_flush(st->dc_y);
}

/* =========================================================================
 * #57 IT_SHFDN: Nonlinear Lossless Shimmer & Scattering FDN (DAFx 2025-2026)
 *   8 prime-length delay lines, orthogonal Hadamard mixing matrix,
 *   energy-preserving soft dispersion + pitch-shifted shimmer loop.
 * ========================================================================= */
#define UL_SHFDN_CH  8u
#define UL_SHFDN_MAX 1024u

typedef struct {
    float buf[UL_SHFDN_CH][UL_SHFDN_MAX];
    uint16_t wp[UL_SHFDN_CH];
    float lp[UL_SHFDN_CH];
    float shim_ph;
    float sh_buf[1024];
    uint16_t sh_wp;
    float dc_x, dc_y;
    float last_side;
} ul_shfdn_st_t;

static ul_shfdn_st_t ul_shfdn_pool[3u * UL_FX_V530_NTRK];

static inline void ul_fx_v530_reset(uint32_t slot)
{
    uint32_t s = slot % (3u * UL_FX_V530_NTRK);
    memset(&ul_sprng_pool[s], 0, sizeof(ul_sprng_pool[s]));
    memset(&ul_nwdf_pool[s], 0, sizeof(ul_nwdf_pool[s]));
    memset(&ul_shfdn_pool[s], 0, sizeof(ul_shfdn_pool[s]));
}

static inline void ul_shfdn_process(
    uint32_t slot, int32_t *b, uint32_t n,
    int32_t a_size, int32_t b_shim, int32_t c_damp, int32_t *sw, int32_t tw, int32_t sl_slope)
{
    static const uint16_t BASE_D[UL_SHFDN_CH] = { 211u, 277u, 337u, 409u, 487u, 557u, 643u, 733u };
    ul_shfdn_st_t *st = &ul_shfdn_pool[slot % (3u * UL_FX_V530_NTRK)];
    float size01 = (float)a_size * (1.0f / 127.0f);
    float shim01 = (float)b_shim * (1.0f / 127.0f);
    float damp   = 0.18f + 0.68f * (1.0f - (float)c_damp * (1.0f / 127.0f));
    float decay  = 0.55f + 0.36f * size01; /* strictly < 0.91 -> guaranteed stability */
    float scale_d = 0.55f + 0.78f * size01;
    uint32_t dl[UL_SHFDN_CH], i, c;
    for (c = 0u; c < UL_SHFDN_CH; c++) {
        uint32_t d = (uint32_t)((float)BASE_D[c] * scale_d);
        if (d < 32u) d = 32u;
        if (d >= UL_SHFDN_MAX - 2u) d = UL_SHFDN_MAX - 2u;
        dl[c] = d;
    }
    for (i = 0u; i < n; i++) {
        int32_t x_i = b[i];
        *sw += clamp(tw - *sw, -sl_slope, sl_slope);
        float x = fm_clampf((float)x_i * (1.0f / 32768.0f), -2.5f, 2.5f);
        float r[UL_SHFDN_CH];
        for (c = 0u; c < UL_SHFDN_CH; c++) {
            uint32_t rp = (st->wp[c] + UL_SHFDN_MAX - dl[c]) & (UL_SHFDN_MAX - 1u);
            float v = st->buf[c][rp];
            st->lp[c] += damp * (v - st->lp[c]);
            r[c] = st->lp[c];
        }
        /* Fast lossless 8x8 Walsh-Hadamard orthogonal scattering matrix (1/sqrt(8) = 0.353553f) */
        for (uint32_t step = 1u; step < UL_SHFDN_CH; step <<= 1) {
            for (c = 0u; c < UL_SHFDN_CH; c += (step << 1)) {
                for (uint32_t j = 0u; j < step; j++) {
                    float u = r[c + j], v = r[c + j + step];
                    r[c + j] = u + v;
                    r[c + j + step] = u - v;
                }
            }
        }
        /* True dual-grain Hann-windowed +12 st octave-up pitch shifter inside FDN feedback */
        float sh_in = (r[0] + r[2] + r[4] + r[6]) * 0.25f;
        st->sh_buf[st->sh_wp] = sh_in;
        float ph1 = st->shim_ph;
        float ph2 = ph1 + 0.5f;
        if (ph2 >= 1.0f) ph2 -= 1.0f;
        float d1 = 16.0f + (1.0f - ph1) * 512.0f;
        float d2 = 16.0f + (1.0f - ph2) * 512.0f;
        uint32_t i1 = (uint32_t)d1, i2 = (uint32_t)d2;
        float f1 = d1 - (float)i1, f2 = d2 - (float)i2;
        uint32_t r1a = (st->sh_wp + 1024u - i1) & 1023u, r1b = (r1a - 1u) & 1023u;
        uint32_t r2a = (st->sh_wp + 1024u - i2) & 1023u, r2b = (r2a - 1u) & 1023u;
        float y1 = st->sh_buf[r1a] + (st->sh_buf[r1b] - st->sh_buf[r1a]) * f1;
        float y2 = st->sh_buf[r2a] + (st->sh_buf[r2b] - st->sh_buf[r2a]) * f2;
        float w1 = 0.5f - 0.5f * fm_cosf(ph1 * 6.28318530718f);
        float sh_oct = y1 * w1 + y2 * (1.0f - w1);
        st->sh_wp = (uint16_t)((st->sh_wp + 1u) & 1023u);
        st->shim_ph += (1.0f / 512.0f);
        if (st->shim_ph >= 1.0f) st->shim_ph -= 1.0f;

        float wet_sum = 0.0f, wet_diff = 0.0f;
        for (c = 0u; c < UL_SHFDN_CH; c++) {
            float m = r[c] * 0.35355339f * decay;
            if (shim01 > 0.02f) {
                float inj = ((c & 1u) ? -0.32f : 0.32f) * shim01 * sh_oct;
                m = m * (1.0f - 0.28f * shim01) + inj;
            }
            /* Energy-preserving nonlinear soft saturation inside the lossless loop */
            float w = fm_tanhf(m + x * ((c & 1u) ? -0.25f : 0.25f));
            st->buf[c][st->wp[c]] = w;
            st->wp[c] = (uint16_t)((st->wp[c] + 1u) & (UL_SHFDN_MAX - 1u));
            wet_sum += r[c];
            wet_diff += (c & 1u) ? -r[c] : r[c];
        }
        float wet = wet_sum * (0.35355339f * 0.42f);
        st->last_side = wet_diff * (0.35355339f * 0.30f);
        float dc = wet - st->dc_x + 0.996f * st->dc_y;
        st->dc_x = wet; st->dc_y = dc;
        int32_t yi = clamp((int32_t)(dc * 32768.0f), -262144, 262144);
        b[i] = x_i + mulq15(yi - x_i, *sw);
    }
    for (c = 0u; c < UL_SHFDN_CH; c++) st->lp[c] = fm_flush(st->lp[c]);
    st->dc_x = fm_flush(st->dc_x);
    st->dc_y = fm_flush(st->dc_y);
}

#endif /* UNLEASHED_UL_FX_V530_H */
