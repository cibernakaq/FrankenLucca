/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 bonszaimusic (Caravel)
 * Ported to Felucca Unleashed (FX > AFTER + ED_CRV cmd 99).
 *
 * AFTERBURNER: optional post-REV ambience processor (NOT a synth voice).
 *   Post-REV stereo wet -> anti-rumble ~95 Hz HPF -> 44.1 kHz float32 4-line orthogonal
 *   Hadamard FDN + dual-grain Hann-windowed +12 st shimmer feedback tank (10..60 s RT60)
 *   -> added back to REV stereo return.
 *   Starts OFF: zero DSP work and bit-identical output when OFF. */
#ifndef UNLEASHED_CARAVEL_AFTERBURNER_H
#define UNLEASHED_CARAVEL_AFTERBURNER_H

#include "../dsp_float.h"

#define AFB_LINE_CAP 4096u
#define AFB_N0 1679u
#define AFB_N1 2309u
#define AFB_N2 2939u
#define AFB_N3 3719u

static struct {
    uint8_t on;     /* 0=OFF, 1=ON */
    uint8_t time;   /* 10..60 s RT60 */
    uint8_t amt;    /* 0..127 */
    uint8_t damp;   /* 0..127 */
    uint8_t inited;
} afb_cfg;

static void afb_ensure_defaults(void)
{
    if (!afb_cfg.inited) {
        afb_cfg.on = 0;
        afb_cfg.time = 30;
        afb_cfg.amt = 80;
        afb_cfg.damp = 48;
        afb_cfg.inited = 1;
    }
}

static float afb_lines[4][AFB_LINE_CAP];
static float afb_shim_buf[AFB_LINE_CAP];
static int32_t afb_pre[CTL];

static struct {
    uint16_t w[4], sh_w, clear_at;
    float lp[4];
    float hpf_l_x, hpf_l_y, hpf_r_x, hpf_r_y;
    float sh_hpf_x, sh_hpf_y;
    float sh_ph;
    int32_t wet_gain;
    uint8_t active, clearing;
} afb;

static inline float afb_herm4(const float *buf, uint32_t base, float f)
{
    float xm1 = buf[(base - 1u) & (AFB_LINE_CAP - 1u)];
    float x0  = buf[base & (AFB_LINE_CAP - 1u)];
    float x1  = buf[(base + 1u) & (AFB_LINE_CAP - 1u)];
    float x2  = buf[(base + 2u) & (AFB_LINE_CAP - 1u)];
    float c = (x1 - xm1) * 0.5f;
    float v = x0 - x1;
    float w = c + v;
    float a = w + v + (x2 - x0) * 0.5f;
    float b = w + a;
    return (((a * f) - b) * f + c) * f + x0;
}

static __attribute__((noinline)) void afb_clear_step(void)
{
    uint32_t i, n = AFB_LINE_CAP - afb.clear_at;
    if (n > 128u)
        n = 128u;
    for (i = 0u; i < n; i++) {
        uint32_t idx = (uint32_t)afb.clear_at + i;
        afb_lines[0][idx] = 0.0f;
        afb_lines[1][idx] = 0.0f;
        afb_lines[2][idx] = 0.0f;
        afb_lines[3][idx] = 0.0f;
        afb_shim_buf[idx] = 0.0f;
    }
    afb.clear_at = (uint16_t)(afb.clear_at + n);
    if (afb.clear_at == AFB_LINE_CAP)
        memset(&afb, 0, sizeof afb);
}

static __attribute__((noinline))
void afb_process(int32_t *wet, int32_t *side, const int32_t *pre,
                 uint32_t n, uint8_t rev_has_side)
{
    static const uint16_t LENS[4] = {AFB_N0, AFB_N1, AFB_N2, AFB_N3};
    uint32_t i, k;
    int32_t target;
    uint8_t enabled;
    float rt60, damp_k, g[4];

    afb_ensure_defaults();
    enabled = (uint8_t)(afb_cfg.on && afb_cfg.amt);
    if (afb.clearing) {
        afb_clear_step();
        return;
    }
    if (!enabled && !afb.active)
        return;
    afb.active = 1;
    target = enabled ? clamp((int32_t)afb_cfg.amt, 0, 127) * 32 : 0;

    rt60 = (float)clamp((int32_t)afb_cfg.time, 10, 60);
    /* Fixed polarity: higher DAMP = lower cutoff = darker tail */
    damp_k = 0.06f + (1.0f - (float)clamp((int32_t)afb_cfg.damp, 0, 127) * (1.0f / 127.0f)) * 0.62f;
    for (k = 0u; k < 4u; k++)
        g[k] = fm_clampf(fm_exp2f((-9.965784f * (float)LENS[k]) / (44100.0f * rt60)), 0.5f, 0.9992f);

    for (i = 0u; i < n; i++) {
        float fl = 0.0f, fr = 0.0f, hpl, hpr;
        float d[4], y[4], h[4], om, os, sh_sum = 0.0f, sh_hp;
        int32_t delta;
        if (enabled) {
            int32_t mid = clamp(wet[i] - pre[i], -131072, 131071);
            int32_t s = rev_has_side ? clamp(side[i], -131072, 131071) : 0;
            fl = (float)clamp(mid + s, -131072, 131071) * (0.25f / 32768.0f);
            fr = (float)clamp(mid - s, -131072, 131071) * (0.25f / 32768.0f);
        }
        /* Anti-rumble ~95 Hz HPF @ 44.1 kHz */
        hpl = fl - afb.hpf_l_x + 0.9865f * afb.hpf_l_y;
        afb.hpf_l_x = fl;
        afb.hpf_l_y = hpl;
        hpr = fr - afb.hpf_r_x + 0.9865f * afb.hpf_r_y;
        afb.hpf_r_x = fr;
        afb.hpf_r_y = hpr;

        for (k = 0u; k < 4u; k++) {
            uint32_t rd = ((uint32_t)afb.w[k] - (uint32_t)LENS[k]) & (AFB_LINE_CAP - 1u);
            d[k] = afb_lines[k][rd];
            afb.lp[k] += damp_k * (d[k] - afb.lp[k]);
            y[k] = afb.lp[k] * g[k];
        }
        om = (d[0] + d[1] + d[2] + d[3]) * 0.25f;
        os = (d[0] - d[1] + d[2] - d[3]) * 0.25f;

        /* Dual-grain Hann-windowed +12 st shimmer pitch shifter @ 44.1 kHz */
        afb_shim_buf[afb.sh_w & (AFB_LINE_CAP - 1u)] = om;
        for (k = 0u; k < 2u; k++) {
            float ph = afb.sh_ph + (float)k * 0.5f;
            float win, d_rd;
            int32_t di;
            if (ph >= 1.0f) ph -= 1.0f;
            win = 0.5f * (1.0f - fm_cosf(FM_TWO_PI * ph));
            d_rd = 32.0f + (1.0f - ph) * 2048.0f;
            di = (int32_t)d_rd;
            /* Hermite frac aligned with older-sample delay direction */
            sh_sum += afb_herm4(afb_shim_buf, (uint32_t)afb.sh_w - (uint32_t)di - 1u, 1.0f - (d_rd - (float)di)) * win;
        }
        afb.sh_ph += (1.0f / 2048.0f);
        if (afb.sh_ph >= 1.0f) afb.sh_ph -= 1.0f;
        afb.sh_w = (uint16_t)((afb.sh_w + 1u) & (AFB_LINE_CAP - 1u));

        /* Clean anti-rumble HPF on shimmer feedback */
        sh_hp = sh_sum - afb.sh_hpf_x + 0.980f * afb.sh_hpf_y;
        afb.sh_hpf_x = sh_sum;
        afb.sh_hpf_y = sh_hp;

        /* Orthogonal 4x4 Hadamard feedback mixing */
        h[0] = (y[0] + y[1] + y[2] + y[3]) * 0.5f;
        h[1] = (y[0] - y[1] + y[2] - y[3]) * 0.5f;
        h[2] = (y[0] + y[1] - y[2] - y[3]) * 0.5f;
        h[3] = (y[0] - y[1] - y[2] + y[3]) * 0.5f;
        for (k = 0u; k < 4u; k++) {
            float inj = ((k == 0u || k == 2u) ? hpl : hpr) + sh_hp * 0.24f;
            afb_lines[k][afb.w[k] & (AFB_LINE_CAP - 1u)] = fm_clampf(h[k] + inj, -4.0f, 4.0f);
            afb.w[k] = (uint16_t)((afb.w[k] + 1u) & (AFB_LINE_CAP - 1u));
        }

        delta = target - afb.wet_gain;
        if (delta)
            afb.wet_gain += delta > 0 ? (delta >> 6 ? delta >> 6 : 1)
                                      : (delta < -64 ? -((-delta) >> 6) : -1);
        {
            float wg = (float)afb.wet_gain * (32768.0f / 4096.0f);
            wet[i] += clamp((int32_t)(om * wg), -131072, 131072);
            side[i] += clamp((int32_t)(os * wg), -131072, 131072);
        }
    }
    for (k = 0u; k < 4u; k++)
        afb.lp[k] = fm_flush(afb.lp[k]);
    afb.hpf_l_y = fm_flush(afb.hpf_l_y);
    afb.hpf_r_y = fm_flush(afb.hpf_r_y);
    afb.sh_hpf_y = fm_flush(afb.sh_hpf_y);
    if (!enabled && afb.wet_gain == 0) {
        afb.clearing = 1;
        afb.clear_at = 0;
    }
}

#endif /* UNLEASHED_CARAVEL_AFTERBURNER_H */
