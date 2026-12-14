/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 * Wave 3 (Carril 3B) Implementation:
 *   - Real-Time 128-pt Radix-2 FFT Spectrum Analyzer
 *   - 360-Degree Spatial Orbit Panner (IT_ORBIT360 / "ORB360")
 *   - Slicer Interactive 16-Step User Pattern (SL_PAT #17)
 *   - ED_CRV SysEx Handlers (ops 96..101) */
#include "ul_wave3_fx.h"

#define UL_W3_PI     3.14159265358979323846f
#define UL_W3_TWO_PI 6.28318530717958647692f

#ifndef UL_WAVE3_DSP_DONE
#define UL_WAVE3_DSP_DONE

static const uint16_t UL_SL_PAT_COPY[16] = {
    0x5555u, 0xB6DBu, 0x5249u, 0xB777u, 0x6D6Du, 0x0F0Fu, 0x1111u, 0x54A5u,
    0x5333u, 0xA929u, 0xAAFFu, 0xD501u, 0xAAAAu, 0xAB6Bu, 0xBB5Du, 0x7597u,
};

/* ---------------------------------------------------------------------------
 * 1. Real-Time 128-pt Radix-2 FFT Spectrum Analyzer
 * --------------------------------------------------------------------------- */
static void ul_fft_init_tables(void)
{
    uint32_t i, j;
    if (ul_fft.init)
        return;
    for (i = 0u; i < UL_FFT_N; i++) {
        uint32_t r = 0u, v = i;
        for (j = 0u; j < UL_FFT_LOG2; j++) {
            r = (r << 1) | (v & 1u);
            v >>= 1;
        }
        ul_fft.bitrev[i] = (uint8_t)r;
        ul_fft.hann[i] = 0.5f * (1.0f - fm_cosf(UL_W3_TWO_PI * (float)i / (float)UL_FFT_N));
    }
    for (i = 0u; i < UL_FFT_N / 2u; i++) {
        float ang = UL_W3_TWO_PI * (float)i / (float)UL_FFT_N;
        ul_fft.tw_cos[i] = fm_cosf(ang);
        ul_fft.tw_sin[i] = -fm_sinf(ang);
    }
    ul_fft.init = 1u;
}

static void ul_fft_reset(void)
{
    memset(&ul_fft, 0, sizeof ul_fft);
    ul_fft_init_tables();
}

static void ul_fft_compute(void)
{
    uint32_t i, stage, step, half, k;
    float mag[UL_FFT_N / 2u];
    float max_m = 0.0f;
    uint32_t max_k = 1u;

    ul_fft_init_tables();

    for (i = 0u; i < UL_FFT_N; i++) {
        uint32_t br = ul_fft.bitrev[i];
        ul_fft.re[i] = ul_fft.ring[br] * ul_fft.hann[br];
        ul_fft.im[i] = 0.0f;
    }

    for (stage = 1u; stage <= UL_FFT_LOG2; stage++) {
        step = 1u << stage;
        half = step >> 1;
        uint32_t tw_step = UL_FFT_N >> stage;
        for (i = 0u; i < UL_FFT_N; i += step) {
            for (k = 0u; k < half; k++) {
                uint32_t tw_idx = k * tw_step;
                float wr = ul_fft.tw_cos[tw_idx];
                float wi = ul_fft.tw_sin[tw_idx];
                uint32_t e = i + k;
                uint32_t o = e + half;
                float tr = wr * ul_fft.re[o] - wi * ul_fft.im[o];
                float ti = wr * ul_fft.im[o] + wi * ul_fft.re[o];
                ul_fft.re[o] = ul_fft.re[e] - tr;
                ul_fft.im[o] = ul_fft.im[e] - ti;
                ul_fft.re[e] += tr;
                ul_fft.im[e] += ti;
            }
        }
    }

    /* Magnitude spectrum for bins 1..63 (normalized for Hann coherent gain 0.5*N) */
    mag[0] = 0.0f;
    for (k = 1u; k < UL_FFT_N / 2u; k++) {
        float re = ul_fft.re[k], im = ul_fft.im[k];
        float m = fm_sqrtf(re * re + im * im) * (4.0f / (float)UL_FFT_N);
        mag[k] = m;
        if (m > max_m) {
            max_m = m;
            max_k = k;
        }
    }

    /* Parabolic peak interpolation for dominant frequency estimate */
    if (max_m > 0.0012f && max_k >= 1u && max_k < (UL_FFT_N / 2u - 1u)) {
        float m0 = mag[max_k - 1u], m1 = mag[max_k], m2 = mag[max_k + 1u];
        float den = m0 - 2.0f * m1 + m2;
        float delta = (den < -1e-6f || den > 1e-6f) ? (0.5f * (m0 - m2) / den) : 0.0f;
        delta = fm_clampf(delta, -0.5f, 0.5f);
        float hz = ((float)max_k + delta) * ((float)FS / (float)UL_FFT_N);
        ul_fft.dom_hz = (uint16_t)clamp((int32_t)(hz + 0.5f), 20, 22050);
    } else if (max_m <= 0.0012f) {
        ul_fft.dom_hz = 0u;
    }

    /* Map bins 1..63 onto UL_FFT_BARS log-spaced bars (0..127) */
    for (i = 0u; i < UL_FFT_BARS; i++) {
        float p0 = fm_powf(63.0f, (float)i / (float)UL_FFT_BARS);
        float p1 = fm_powf(63.0f, (float)(i + 1u) / (float)UL_FFT_BARS);
        uint32_t b0 = (uint32_t)p0;
        uint32_t b1 = (uint32_t)p1;
        float m = 0.0f;
        if (b0 < 1u) b0 = 1u;
        if (b1 >= UL_FFT_N / 2u) b1 = UL_FFT_N / 2u - 1u;
        if (b1 <= b0) {
            float fr = p0 - (float)b0;
            uint32_t bn = b0 + 1u < UL_FFT_N / 2u ? b0 + 1u : b0;
            m = mag[b0] + fr * (mag[bn] - mag[b0]);
        } else {
            for (k = b0; k <= b1; k++)
                if (mag[k] > m) m = mag[k];
        }
        /* -72 dB .. 0 dB -> 0 .. 127 */
        float db = 6.0205999f * fm_log2f(m + 1e-5f);
        float raw = fm_clampf((db + 72.0f) * (127.0f / 72.0f), 0.0f, 127.0f);
        float cur = ul_fft.bar_f[i];
        cur = (raw > cur) ? (cur * 0.35f + raw * 0.65f) : (cur * 0.86f + raw * 0.14f);
        ul_fft.bar_f[i] = cur;
        uint8_t bv = (uint8_t)clamp((int32_t)(cur + 0.5f), 0, 127);
        ul_fft.bar[i] = bv;
        if (bv >= ul_fft.peak[i]) {
            ul_fft.peak[i] = bv;
            ul_fft.hold[i] = 22u;
        } else if (ul_fft.hold[i] > 0u) {
            ul_fft.hold[i]--;
        } else if (ul_fft.peak[i] > 2u) {
            ul_fft.peak[i] -= 2u;
        } else {
            ul_fft.peak[i] = 0u;
        }
    }
    ul_fft.seq++;
}

static void ul_fft_push_stereo(const int32_t *L, const int32_t *R, uint32_t n)
{
    uint32_t i;
    float l_pk = 0.0f, r_pk = 0.0f;
    if (!L || !n)
        return;
    if (!ul_fft.init)
        ul_fft_init_tables();
    for (i = 0u; i < n; i++) {
        float fl = (float)L[i] * (1.0f / 32768.0f);
        float fr = R ? ((float)R[i] * (1.0f / 32768.0f)) : fl;
        float al = fl < 0.0f ? -fl : fl;
        float ar = fr < 0.0f ? -fr : fr;
        if (al > l_pk) l_pk = al;
        if (ar > r_pk) r_pk = ar;
        ul_fft.ring[ul_fft.pos++] = 0.5f * (fl + fr);
        if (ul_fft.pos >= UL_FFT_N) {
            ul_fft.pos = 0u;
            ul_fft_compute();
        }
    }
    ul_fft.l_env = l_pk > ul_fft.l_env ? (ul_fft.l_env * 0.4f + l_pk * 0.6f) : (ul_fft.l_env * 0.90f + l_pk * 0.10f);
    ul_fft.r_env = r_pk > ul_fft.r_env ? (ul_fft.r_env * 0.4f + r_pk * 0.6f) : (ul_fft.r_env * 0.90f + r_pk * 0.10f);
    ul_fft.l_lvl = (uint8_t)clamp((int32_t)(fm_clampf(ul_fft.l_env * 127.0f, 0.0f, 127.0f)), 0, 127);
    ul_fft.r_lvl = (uint8_t)clamp((int32_t)(fm_clampf(ul_fft.r_env * 127.0f, 0.0f, 127.0f)), 0, 127);
}

static uint8_t ul_fft_get_bar(uint32_t b)
{
    return b < UL_FFT_BARS ? ul_fft.bar[b] : 0u;
}

static uint8_t ul_fft_get_peak(uint32_t b)
{
    return b < UL_FFT_BARS ? ul_fft.peak[b] : 0u;
}

static uint32_t ul_fft_get_dom_hz(void)
{
    return (uint32_t)ul_fft.dom_hz;
}

static void ul_fft_get_lr(uint8_t *l_lvl, uint8_t *r_lvl)
{
    if (l_lvl) *l_lvl = ul_fft.l_lvl;
    if (r_lvl) *r_lvl = ul_fft.r_lvl;
}

/* ---------------------------------------------------------------------------
 * 2. 360-Degree Spatial Orbit Panner (IT_ORBIT360 / "ORB360")
 *    A = Orbit Rate (0=manual static azimuth, 1..80 CW, 81..127 CCW)
 *    B = Orbit Depth / Width (0..127)
 *    C = Azimuth Offset / Front-Back Elevation Warmth (0..127)
 * --------------------------------------------------------------------------- */
static void ul_orbit360_reset(uint32_t slot_idx)
{
    ul_orb360_t *o = &ul_orb360[slot_idx % (3u * NTRK)];
    memset(o, 0, sizeof *o);
    o->init = 1u;
}

static void ul_orbit360_process(uint32_t slot_idx, int32_t *b, int32_t *sd_out, uint32_t n,
                                int32_t tw, int32_t a, int32_t pb, int32_t pc,
                                int32_t *w_inout, int write_sd)
{
    ul_orb360_t *o = &ul_orb360[slot_idx % (3u * NTRK)];
    int32_t w = *w_inout;
    float rate_hz = 0.0f;
    float depth = fm_clampf((float)clamp(pb, 0, 127) * (1.0f / 127.0f), 0.0f, 1.0f);
    float azim_off = ((float)clamp(pc, 0, 127) * (1.0f / 127.0f)) * UL_W3_TWO_PI;
    float ph = o->phase;
    float lp_l = o->lp_l, lp_r = o->lp_r;
    uint32_t wp = o->wp, i;
    int32_t last_itd_q4 = 0;
    float last_theta = 0.0f;

    if (!o->init)
        ul_orbit360_reset(slot_idx);

    if (a > 0) {
        if (a <= 80)
            rate_hz = 0.12f + (float)(a - 1) * (3.88f / 79.0f);
        else
            rate_hz = -(0.25f + (float)(a - 81) * (4.25f / 46.0f));
    }
    float dph = rate_hz * (UL_W3_TWO_PI / (float)FS);

    for (i = 0u; i < n; i++) {
        int32_t xi = b[i];
        float xf = (float)xi * (1.0f / 32768.0f);
        float theta = ph + azim_off;
        while (theta >= UL_W3_TWO_PI) theta -= UL_W3_TWO_PI;
        while (theta < 0.0f)          theta += UL_W3_TWO_PI;

        float pan = fm_sinf(theta) * depth;   /* -1 (Left) .. +1 (Right) */
        float fb  = fm_cosf(theta);           /* +1 (Front) .. -1 (Rear) */

        /* ILD: phase-coherent equal-power pan law with head-shadow floor */
        float p_ang = (pan * 0.44f + 0.5f) * (UL_W3_PI * 0.5f);
        float g_l = fm_cosf(p_ang) * 1.4142135f;
        float g_r = fm_sinf(p_ang) * 1.4142135f;

        /* ITD: fractional delay line up to ~0.61 ms (~27 samples) between L and R */
        o->dly_l[wp & (UL_ORB360_DLEN - 1u)] = xf;
        o->dly_r[wp & (UL_ORB360_DLEN - 1u)] = xf;
        float d_l = 15.0f + 13.5f * pan;
        float d_r = 15.0f - 13.5f * pan;
        int32_t il0 = (int32_t)d_l, ir0 = (int32_t)d_r;
        float fl = d_l - (float)il0, fr = d_r - (float)ir0;
        uint32_t pl0 = (wp - (uint32_t)il0) & (UL_ORB360_DLEN - 1u);
        uint32_t pl1 = (pl0 - 1u) & (UL_ORB360_DLEN - 1u);
        uint32_t pr0 = (wp - (uint32_t)ir0) & (UL_ORB360_DLEN - 1u);
        uint32_t pr1 = (pr0 - 1u) & (UL_ORB360_DLEN - 1u);
        float dl = (o->dly_l[pl0] + fl * (o->dly_l[pl1] - o->dly_l[pl0])) * g_l;
        float dr = (o->dly_r[pr0] + fr * (o->dly_r[pr1] - o->dly_r[pr0])) * g_r;

        /* Rear-hemisphere pinna low-pass shelf + subtle elevation warmth */
        float rear = fb < 0.0f ? (-fb * depth) : 0.0f;
        float lp_k = 0.92f - rear * 0.68f;
        lp_l += lp_k * (dl - lp_l);
        lp_r += lp_k * (dr - lp_r);
        float sh_mix = rear * 0.58f;
        float yl = dl * (1.0f - sh_mix) + lp_l * sh_mix;
        float yr = dr * (1.0f - sh_mix) + lp_r * sh_mix;

        int32_t mid  = clamp((int32_t)(0.5f * (yl + yr) * 32768.0f), -32767, 32767);
        int32_t side = clamp((int32_t)(0.5f * (yl - yr) * 32768.0f), -32767, 32767);

        w += clamp(tw - w, -SL_SLOPE, SL_SLOPE);
        b[i] = ul_ins_mix(xi, mid, w);
        if (write_sd && sd_out)
            sd_out[i] = mulq16(side, (uint32_t)w << 1);

        wp++;
        ph += dph;
        if (ph >= UL_W3_TWO_PI) ph -= UL_W3_TWO_PI;
        else if (ph < 0.0f)     ph += UL_W3_TWO_PI;
        last_theta = theta;
        last_itd_q4 = (int16_t)((d_l - d_r) * 16.0f);
    }

    o->phase = ph;
    o->lp_l = (lp_l >= -8.0f && lp_l <= 8.0f) ? lp_l : 0.0f;
    o->lp_r = (lp_r >= -8.0f && lp_r <= 8.0f) ? lp_r : 0.0f;
    o->wp = (uint8_t)(wp & (UL_ORB360_DLEN - 1u));
    o->last_theta = last_theta;
    o->last_itd_q4 = last_itd_q4;
    *w_inout = w;
}

/* ---------------------------------------------------------------------------
 * 3. FX Slicer Editable User Pattern Geometry & Touch
 * --------------------------------------------------------------------------- */
static void ul_slicer_tile_rect(int32_t gw, int32_t gh, uint32_t step,
                                int32_t *ox, int32_t *oy, int32_t *ow, int32_t *oh)
{
    int32_t hd = (gw >= 640 && gh >= 240);
    int32_t gx0 = hd ? 16 : 10, gx1 = gw - (hd ? 16 : 10);
    int32_t gy0 = hd ? 196 : 30, gy1 = gh - (hd ? 36 : 24);
    int32_t gap = hd ? 10 : (gw >= 360 ? 6 : 4);
    int32_t tw = (gx1 - gx0 - 7 * gap) / 8;
    int32_t th = (gy1 - gy0 - gap) / 2;
    int32_t max_th = hd ? 86 : (gw >= 360 ? 72 : 64);
    if (th > max_th) th = max_th;
    if (th < 18) th = 18;
    int32_t total_h = th * 2 + gap;
    int32_t top = gy0 + ((gy1 - gy0 > total_h) ? ((gy1 - gy0 - total_h) / 2) : 0);
    int32_t col = (int32_t)(step & 7u);
    int32_t row = (int32_t)((step >> 3) & 1u);
    *ox = gx0 + col * (tw + gap);
    *oy = top + row * (th + gap);
    *ow = tw;
    *oh = th;
}

static int ul_slicer_touch(track_t *t, int32_t rx, int32_t ry, int32_t gw, int32_t gh)
{
    uint32_t i;
    if (!t || gw < 80 || gh < 60)
        return 0;
    uint32_t ti = (uint32_t)(t - trk) % NTRK;
    for (i = 0u; i < 16u; i++) {
        int32_t tx, ty, tw, th;
        ul_slicer_tile_rect(gw, gh, i, &tx, &ty, &tw, &th);
        if (rx >= tx && rx < tx + tw && ry >= ty && ry < ty + th) {
            if (t->p[P_SLPAT] != UL_SL_PAT_USER) {
                uint32_t cur = (uint32_t)(clamp(t->p[P_SLPAT], 1, 16) - 1) & 15u;
                ul_slc_user_pat[ti] = UL_SL_PAT_COPY[cur];
                t->p[P_SLPAT] = UL_SL_PAT_USER;
            }
            ul_slicer_toggle_step(ti, i);
            return 1;
        }
    }
    return 0;
}

/* ---------------------------------------------------------------------------
 * 4. Reserved ED_CRV SysEx ops 96..101
 * --------------------------------------------------------------------------- */
static void ul_w3_push(uint8_t *out, uint32_t max_out, uint32_t *pos, uint32_t v)
{
    if (*pos < max_out)
        out[(*pos)++] = (uint8_t)(v & 0x7Fu);
}

static int ul_wave3_fx_sysex_exec(uint32_t op, const uint8_t *d, uint32_t len,
                                  uint8_t *out, uint32_t max_out, uint32_t *out_len)
{
    uint32_t pos = 0u;
    if (op < 96u || op > 101u)
        return 0;

    if (op == 96u) {
        /* [96, sub(0=get,1=set_all,2=set_link,3=set_digi), trk, ...] */
        uint32_t sub = len >= 2u ? d[1] : 0u;
        uint32_t ti = (len >= 3u ? d[2] : song.sel) % NTRK;
        ul_duell_trk_t *dt = &ul_ext.duell[ti];
        ul_ar_trk_t *ar = &ul_ar_cfg[ti];
        if (sub == 1u) {
            if (len >= 4u) dt->f2_link   = (uint8_t)(d[3] % 5u);
            if (len >= 5u) ar->fold_type = (uint8_t)(d[4] % AR_SHP_N);
            if (len >= 6u) ar->fold_amt  = (uint8_t)clamp((int32_t)d[5], 0, 100);
            if (len >= 7u) ar->bit_crush = (uint8_t)clamp((int32_t)d[6], 0, 127);
        } else if (sub == 2u && len >= 4u) {
            dt->f2_link = (uint8_t)(d[3] % 5u);
        } else if (sub == 3u) {
            if (len >= 4u) ar->fold_type = (uint8_t)(d[3] % AR_SHP_N);
            if (len >= 5u) ar->fold_amt  = (uint8_t)clamp((int32_t)d[4], 0, 100);
            if (len >= 6u) ar->bit_crush = (uint8_t)clamp((int32_t)d[5], 0, 127);
        }
        ul_w3_push(out, max_out, &pos, 96u);
        ul_w3_push(out, max_out, &pos, ti);
        ul_w3_push(out, max_out, &pos, dt->f2_link);
        ul_w3_push(out, max_out, &pos, ar->fold_type);
        ul_w3_push(out, max_out, &pos, ar->fold_amt);
        ul_w3_push(out, max_out, &pos, ar->bit_crush);
        ul_w3_push(out, max_out, &pos, dt->f2_type);
        ul_w3_push(out, max_out, &pos, dt->f2_route);
        ul_w3_push(out, max_out, &pos, dt->f2_res);
    } else if (op == 97u) {
        /* [97, sub(0=summary,1=all28,2=push_sine,3=reset), ...] */
        uint32_t sub = len >= 2u ? d[1] : 0u;
        uint32_t k;
        if (sub == 2u) {
            uint32_t hz = len >= 4u ? ((uint32_t)d[2] | ((uint32_t)d[3] << 7)) : 1000u;
            int32_t lbuf[64], rbuf[64];
            float ph = 0.0f, inc = UL_W3_TWO_PI * (float)hz / (float)FS;
            uint32_t blk;
            if (hz < 40u) hz = 40u;
            ul_fft_reset();
            for (blk = 0u; blk < 4u; blk++) {
                for (k = 0u; k < 64u; k++) {
                    int32_t sv = (int32_t)(fm_sinf(ph) * 24000.0f);
                    lbuf[k] = sv;
                    rbuf[k] = sv;
                    ph += inc;
                    if (ph >= UL_W3_TWO_PI) ph -= UL_W3_TWO_PI;
                }
                ul_fft_push_stereo(lbuf, rbuf, 64u);
            }
        } else if (sub == 3u) {
            ul_fft_reset();
        }
        ul_w3_push(out, max_out, &pos, 97u);
        ul_w3_push(out, max_out, &pos, sub);
        ul_w3_push(out, max_out, &pos, (uint32_t)ul_fft.dom_hz & 127u);
        ul_w3_push(out, max_out, &pos, ((uint32_t)ul_fft.dom_hz >> 7) & 127u);
        ul_w3_push(out, max_out, &pos, ul_fft.l_lvl);
        ul_w3_push(out, max_out, &pos, ul_fft.r_lvl);
        if (sub == 1u) {
            for (k = 0u; k < UL_FFT_BARS; k++)
                ul_w3_push(out, max_out, &pos, ul_fft.bar[k]);
        } else {
            for (k = 0u; k < UL_FFT_BARS; k += 4u)
                ul_w3_push(out, max_out, &pos, ul_fft.bar[k]);
        }
    } else if (op == 98u) {
        /* [98, sub(0=get,1=set,2=toggle), trk, ...] */
        uint32_t sub = len >= 2u ? d[1] : 0u;
        uint32_t ti = (len >= 3u ? d[2] : song.sel) % NTRK;
        if (sub == 1u && len >= 6u) {
            uint16_t pat = (uint16_t)((uint32_t)d[3] | ((uint32_t)d[4] << 7) | (((uint32_t)d[5] & 3u) << 14));
            ul_slicer_set_user_pat(ti, pat);
            if (len >= 7u && d[6])
                trk[ti].p[P_SLPAT] = UL_SL_PAT_USER;
        } else if (sub == 2u && len >= 4u) {
            ul_slicer_toggle_step(ti, d[3] & 15u);
            if (len >= 5u && d[4])
                trk[ti].p[P_SLPAT] = UL_SL_PAT_USER;
        }
        uint16_t cur = ul_slicer_get_user_pat(ti);
        ul_w3_push(out, max_out, &pos, 98u);
        ul_w3_push(out, max_out, &pos, ti);
        ul_w3_push(out, max_out, &pos, cur & 127u);
        ul_w3_push(out, max_out, &pos, (cur >> 7) & 127u);
        ul_w3_push(out, max_out, &pos, (cur >> 14) & 3u);
        ul_w3_push(out, max_out, &pos, (uint32_t)clamp(trk[ti].p[P_SLPAT], 0, 127));
    } else if (op == 99u) {
        /* [99, sub(0=get,1=set_ins,2=dsp_test), trk, ...] */
        uint32_t sub = len >= 2u ? d[1] : 0u;
        uint32_t ti = (len >= 3u ? d[2] : song.sel) % NTRK;
        if (sub == 1u) {
            if (len >= 4u) trk[ti].p[P_IA] = (int16_t)clamp((int32_t)d[3], 0, 127);
            if (len >= 5u) trk[ti].p[P_IB] = (int16_t)clamp((int32_t)d[4], 0, 127);
            if (len >= 6u) trk[ti].p[P_IC] = (int16_t)clamp((int32_t)d[5], 0, 127);
            if (len >= 7u) trk[ti].p[P_IMIX] = (int16_t)clamp((int32_t)d[6], 0, 127);
        } else if (sub == 2u) {
            int32_t rate = len >= 3u ? (int32_t)d[2] : 0;
            int32_t depth = len >= 4u ? (int32_t)d[3] : 127;
            int32_t azim = len >= 5u ? (int32_t)d[4] : 32;
            uint32_t ns = len >= 6u ? clamp((int32_t)d[5], 1, CTL) : CTL;
            int32_t b[CTL], sd[CTL], w = 32768;
            uint32_t k, slot_dbg = 2u * NTRK + ti;
            ul_orbit360_reset(slot_dbg);
            for (k = 0u; k < ns; k++) b[k] = 16384;
            ul_orbit360_process(slot_dbg, b, sd, ns, 32768, rate, depth, azim, &w, 1);
            int32_t l_s = b[ns - 1u] + sd[ns - 1u];
            int32_t r_s = b[ns - 1u] - sd[ns - 1u];
            int32_t al = clamp((l_s < 0 ? -l_s : l_s) >> 8, 0, 127);
            int32_t ar = clamp((r_s < 0 ? -r_s : r_s) >> 8, 0, 127);
            int32_t df = clamp(((l_s - r_s) < 0 ? -(l_s - r_s) : (l_s - r_s)) >> 8, 0, 127);
            uint32_t th7 = (uint32_t)clamp((int32_t)(ul_orb360[slot_dbg].last_theta * (127.0f / UL_W3_TWO_PI)), 0, 127);
            int32_t itd_abs = ul_orb360[slot_dbg].last_itd_q4 < 0 ? -ul_orb360[slot_dbg].last_itd_q4 : ul_orb360[slot_dbg].last_itd_q4;
            ul_w3_push(out, max_out, &pos, 99u);
            ul_w3_push(out, max_out, &pos, 2u);
            ul_w3_push(out, max_out, &pos, th7);
            ul_w3_push(out, max_out, &pos, (uint32_t)al);
            ul_w3_push(out, max_out, &pos, (uint32_t)ar);
            ul_w3_push(out, max_out, &pos, (uint32_t)df);
            ul_w3_push(out, max_out, &pos, (uint32_t)clamp(itd_abs >> 4, 0, 127));
            *out_len = pos;
            return 1;
        }
        const ul_orb360_t *o = &ul_orb360[ti];
        uint32_t th7 = (uint32_t)clamp((int32_t)(o->last_theta * (127.0f / UL_W3_TWO_PI)), 0, 127);
        int32_t itd7 = clamp((o->last_itd_q4 >> 4) + 64, 0, 127);
        ul_w3_push(out, max_out, &pos, 99u);
        ul_w3_push(out, max_out, &pos, ti);
        ul_w3_push(out, max_out, &pos, (uint32_t)clamp(trk[ti].p[P_IA], 0, 127));
        ul_w3_push(out, max_out, &pos, (uint32_t)clamp(trk[ti].p[P_IB], 0, 127));
        ul_w3_push(out, max_out, &pos, (uint32_t)clamp(trk[ti].p[P_IC], 0, 127));
        ul_w3_push(out, max_out, &pos, th7);
        ul_w3_push(out, max_out, &pos, (uint32_t)itd7);
    } else {
        ul_w3_push(out, max_out, &pos, op);
        ul_w3_push(out, max_out, &pos, 1u);
    }
    *out_len = pos;
    return 1;
}

static int ul_wave3_fx_sysex_emit(uint32_t op, const uint8_t *d, uint32_t len,
                                  void (*emit)(uint32_t))
{
    uint8_t buf[64];
    uint32_t n = 0u, i;
    if (!ul_wave3_fx_sysex_exec(op, d, len, buf, sizeof buf, &n))
        return 0;
    if (emit) {
        for (i = 0u; i < n; i++)
            emit((uint32_t)buf[i]);
    }
    return 1;
}

#endif /* UL_WAVE3_DSP_DONE */

/* ---------------------------------------------------------------------------
 * 5. UI Drawing Helpers (Compiled only when gfx.c / T_SURF is included)
 * --------------------------------------------------------------------------- */
#if defined(T_SURF) && !defined(UL_WAVE3_UI_DONE)
#define UL_WAVE3_UI_DONE

static void ul_fft_draw_overlay(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t col)
{
    uint32_t i;
    int32_t px = x, py = y + h - 1;
    int any = 0;
    if (w < 28 || h < 16)
        return;
    for (i = 0u; i < UL_FFT_BARS; i++) {
        if (ul_fft.bar[i] > 0u) { any = 1; break; }
    }
    if (!any)
        return;
    uint16_t fill = ux_mix(cv_bg, col, 35);
    uint16_t trace = ux_mix(cv_bg, col, 65);
    for (i = 0u; i < UL_FFT_BARS; i++) {
        int32_t bx0 = x + (int32_t)(i * (uint32_t)w / UL_FFT_BARS);
        int32_t bx1 = x + (int32_t)((i + 1u) * (uint32_t)w / UL_FFT_BARS);
        int32_t bw = bx1 - bx0 - 1;
        int32_t bh = ((int32_t)ul_fft.bar[i] * (h - 2)) / 127;
        int32_t by = y + h - 1 - bh;
        if (bw < 1) bw = 1;
        if (bh > 0)
            cv_rect(bx0, by, bw, bh, fill);
        int32_t cx = bx0 + bw / 2;
        if (i > 0u)
            cv_line(px, py, cx, by, trace);
        px = cx;
        py = by;
    }
}

static void ul_fft_draw_page(uint32_t c)
{
    int32_t w = (int32_t)(cv_w ? cv_w : 240u);
    int32_t h = (int32_t)graph_h();
    int32_t hd = (ul_is_hd() && w >= 640 && h >= 240);
    int32_t wide = (w >= 360);
    int32_t tall = (h >= 150);
    int32_t x0 = hd ? 18 : 10, x1 = w - (hd ? 18 : 10), pw = x1 - x0;
    int32_t top = hd ? 52 : (tall ? 28 : 16);
    int32_t bot = hd ? (h - 106) : (tall ? (h - 32) : (h - 14));
    int32_t ph = bot - top;
    uint32_t i;
    int32_t px = 0, py = bot;
    char hdr[28];

    if (ph < 20) ph = 20;

    if (hd) {
        static const char *const FLBL[9] = {
            "50Hz", "125Hz", "250Hz", "500Hz", "1kHz", "2.5k", "5kHz", "10k", "20k"
        };
        uint32_t nbars = 64u, max_pk = 0u;
        int32_t bx_pad = x0 + 8, bw_tot = pw - 16;

        cv_text_on(18, 10, &AF_M, "FFT 64-BAND SPECTRUM ANALYZER", T_THEME, cv_bg);

        for (i = 0u; i < UL_FFT_BARS; i++)
            if (ul_fft.peak[i] > max_pk) max_pk = ul_fft.peak[i];

        str_cpy(hdr, "PK ", sizeof hdr);
        fmt_int(hdr + 3, (int32_t)((max_pk * 72u) / 127u) - 72);
        str_cpy(hdr + str_len(hdr), "dB", sizeof hdr - str_len(hdr));
        cv_rrect(w - 306, 9, 120, 26, 4, max_pk > 10u ? T_RAISE : T_BG, cv_bg);
        cv_text_in(w - 306, 9 + CAP_IN(S, 26), 120, &AF_S, hdr, max_pk > 10u ? T_TEXT : T_DIM,
                   max_pk > 10u ? T_RAISE : T_BG);

        if (ul_fft.dom_hz > 0u) {
            str_cpy(hdr, "DOM ", sizeof hdr);
            fmt_int(hdr + 4, (int32_t)ul_fft.dom_hz);
            str_cpy(hdr + str_len(hdr), " Hz", sizeof hdr - str_len(hdr));
        } else {
            str_cpy(hdr, "DOM -- Hz", sizeof hdr);
        }
        cv_rrect(w - 176, 9, 158, 26, 4, ul_fft.dom_hz ? T_ACCENT : T_BG, cv_bg);
        cv_text_in(w - 176, 9 + CAP_IN(S, 26), 158, &AF_S, hdr, ul_fft.dom_hz ? T_INK : T_DIM,
                   ul_fft.dom_hz ? T_ACCENT : T_BG);
        cv_rect(x0, 44, pw, 1, T_RAISE);

        cv_rrect(x0, top, pw, ph, 6, T_BG, cv_bg);
        cv_rect(x0 + 4, top + ph / 4, pw - 8, 1, T_GRID);
        cv_rect(x0 + 4, top + ph / 2, pw - 8, 1, T_GRID);
        cv_rect(x0 + 4, top + (3 * ph) / 4, pw - 8, 1, T_GRID);
        cv_rect(x0 + 4, bot - 1, pw - 8, 1, T_RAISE);

        for (i = 0u; i < nbars; i++) {
            uint32_t pos_q8 = (i * (UL_FFT_BARS - 1u) * 256u) / (nbars - 1u);
            uint32_t idx0 = pos_q8 >> 8;
            uint32_t idx1 = (idx0 + 1u < UL_FFT_BARS) ? (idx0 + 1u) : idx0;
            int32_t frac = (int32_t)(pos_q8 & 255u);
            int32_t bv = ((int32_t)ul_fft.bar[idx0] * (256 - frac) + (int32_t)ul_fft.bar[idx1] * frac) >> 8;
            int32_t pv = ((int32_t)ul_fft.peak[idx0] * (256 - frac) + (int32_t)ul_fft.peak[idx1] * frac) >> 8;
            int32_t bx0 = bx_pad + (int32_t)(i * (uint32_t)bw_tot / nbars);
            int32_t bx1 = bx_pad + (int32_t)((i + 1u) * (uint32_t)bw_tot / nbars);
            int32_t bw = bx1 - bx0 - 2;
            int32_t bh = (bv * (ph - 12)) / 127;
            int32_t pk_y = bot - 4 - ((pv * (ph - 12)) / 127);
            int32_t by = bot - 2 - bh;
            int32_t cx;
            if (bw < 4) bw = 4;
            if (bh > 0)
                cv_rrect(bx0, by, bw, bh, 1, (uint16_t)c, T_BG);
            else
                cv_rect(bx0, bot - 4, bw, 2, T_DIM);
            if (pv > 2)
                cv_rect(bx0, pk_y, bw, 3, T_ACCENT);
            cx = bx0 + bw / 2;
            if (i > 0u)
                cv_line(px, py, cx, pk_y, T_TEXT);
            px = cx;
            py = pk_y;
        }

        /* Frequency axis ticks & labels (y = bot + 6 .. bot + 26) */
        for (i = 0u; i < 9u; i++) {
            int32_t lx = bx_pad + 24 + (int32_t)i * ((bw_tot - 48) / 8);
            cv_rect(lx, bot - 3, 1, 6, T_MID);
            cv_text_in(lx - 32, bot + 6, 64, &AF_S, FLBL[i], T_MID, cv_bg);
        }

        /* Stereo L/R balance meter row (y = bot + 32 .. bot + 54, leaving bottom 48px clear for LUFS card) */
        {
            int32_t my = bot + 34;
            int32_t mw = (pw - 76) / 2;
            int32_t lw = clamp(((int32_t)ul_fft.l_lvl * mw) / 127, 0, mw);
            int32_t rw = clamp(((int32_t)ul_fft.r_lvl * mw) / 127, 0, mw);
            int32_t rx0 = x0 + 26 + mw + 24;
            cv_text_on(x0, my, &AF_S, "L", T_MID, cv_bg);
            cv_rrect(x0 + 20, my + 4, mw, 12, 3, T_BG, cv_bg);
            if (lw > 0) cv_rrect(x0 + 20, my + 4, lw, 12, 3, (uint16_t)c, T_BG);
            cv_text_on(rx0 - 20, my, &AF_S, "R", T_MID, cv_bg);
            cv_rrect(rx0, my + 4, mw, 12, 3, T_BG, cv_bg);
            if (rw > 0) cv_rrect(rx0, my + 4, rw, 12, 3, T_ACCENT, T_BG);
        }
        return;
    }

    /* Header + Dominant Frequency (240 / 480 fallback) */
    cv_text_on(10, 5, &AF_S, wide ? "FFT SPECTRUM ANALYZER" : "FFT SPEC", T_THEME, cv_bg);
    if (ul_fft.dom_hz > 0u) {
        str_cpy(hdr, "DOM ", sizeof hdr);
        fmt_int(hdr + 4, (int32_t)ul_fft.dom_hz);
        str_cpy(hdr + str_len(hdr), "HZ", sizeof hdr - str_len(hdr));
    } else {
        str_cpy(hdr, "DOM --", sizeof hdr);
    }
    cv_text_r(w - 10, 5, &AF_S, hdr, ul_fft.dom_hz ? T_ACCENT : T_DIM, cv_bg);

    if (tall) {
        cv_rect(x0, 22, pw, 1, T_RAISE);
        /* -24dB / -48dB horizontal guides */
        cv_rect(x0, top + ph / 3, pw, 1, T_GRID);
        cv_rect(x0, top + (2 * ph) / 3, pw, 1, T_GRID);
    }
    cv_rect(x0, bot, pw, 1, T_RAISE);

    /* 28 log-spaced bars + peak-hold line */
    for (i = 0u; i < UL_FFT_BARS; i++) {
        int32_t bx0 = x0 + (int32_t)(i * (uint32_t)pw / UL_FFT_BARS);
        int32_t bx1 = x0 + (int32_t)((i + 1u) * (uint32_t)pw / UL_FFT_BARS);
        int32_t bw = bx1 - bx0 - (wide ? 2 : 1);
        int32_t bh = ((int32_t)ul_fft.bar[i] * (ph - 2)) / 127;
        int32_t pk_y = bot - 1 - (((int32_t)ul_fft.peak[i] * (ph - 2)) / 127);
        int32_t by = bot - bh;
        int32_t cx;
        if (bw < 2) bw = 2;
        if (bh > 0)
            cv_rect(bx0, by, bw, bh, (uint16_t)c);
        else
            cv_rect(bx0, bot - 2, bw, 2, T_DIM);
        if (ul_fft.peak[i] > 2u)
            cv_rect(bx0, pk_y, bw, 2, T_ACCENT);
        cx = bx0 + bw / 2;
        if (i > 0u)
            cv_line(px, py, cx, pk_y, T_TEXT);
        px = cx;
        py = pk_y;
    }

    /* Stereo L/R balance meter at bottom */
    if (tall) {
        int32_t my = h - 22;
        int32_t mw = (pw - 54) / 2;
        int32_t lw = clamp(((int32_t)ul_fft.l_lvl * mw) / 127, 0, mw);
        int32_t rw = clamp(((int32_t)ul_fft.r_lvl * mw) / 127, 0, mw);
        int32_t rx0 = x0 + 22 + mw + 16;
        cv_text_on(x0, my - 1, &AF_S, "L", T_MID, cv_bg);
        cv_rect(x0 + 14, my + 2, mw, 6, T_BG);
        if (lw > 0) cv_rect(x0 + 14, my + 2, lw, 6, (uint16_t)c);
        cv_text_on(rx0 - 12, my - 1, &AF_S, "R", T_MID, cv_bg);
        cv_rect(rx0, my + 2, mw, 6, T_BG);
        if (rw > 0) cv_rect(rx0, my + 2, rw, 6, T_ACCENT);
    }
}

static void ul_fft_draw_page_480(uint32_t c)
{
    int32_t hd = ul_is_hd();
    uint32_t W = hd ? (uint32_t)(ul_lay.host_w ? ul_lay.host_w : UL_NATIVE_W) : 480u;
    uint32_t gh = graph_h(), y0, bh = 120u;
    for (y0 = 0u; y0 < gh; y0 += bh) {
        uint32_t sh = (y0 + bh <= gh) ? bh : (gh - y0);
        cv_begin(W, sh, T_BG);
        cv_rrect(hd ? 8 : 3, -(int32_t)y0, (int32_t)W - (hd ? 16 : 6), (int32_t)gh, hd ? 8 : 5, T_SURF, T_BG);
        cv_bg = T_SURF;
        cv_oy = -(int32_t)y0;
        ul_fft_draw_page(c);
        cv_oy = 0;
        cv_blit(0u, graph_y() + y0);
    }
}

static void ul_slicer_draw_wide(const track_t *t, uint32_t c)
{
    int32_t w = (int32_t)(cv_w ? cv_w : 240u);
    int32_t h = (int32_t)graph_h();
    int32_t hd = (ul_is_hd() && w >= 640 && h >= 240);
    uint32_t ti = (uint32_t)(t - trk) % NTRK;
    uint32_t mode = (uint32_t)t->p[P_SLCR];
    int32_t pat_id = t->p[P_SLPAT];
    uint32_t pat = (pat_id == UL_SL_PAT_USER)
                 ? (uint32_t)ul_slc_user_pat[ti]
                 : (uint32_t)UL_SL_PAT_COPY[(uint32_t)(clamp(pat_id, 1, 16) - 1) & 15u];
    uint32_t cur = sl[ti].idx & 15u;
    int32_t open_h = 127 - clamp(t->p[P_SLDEPTH], 0, 127);
    uint32_t i;
    char hdr[24];

    if (hd) {
        int32_t wx0 = 16, wy0 = 52, ww = w - 32, wh = 132;
        int32_t wmid = wy0 + wh / 2;
        cv_text_on(16, 10, &AF_M, "SLICER WAVEFORM & 16-STEP MATRIX", T_THEME, cv_bg);
        if (pat_id == UL_SL_PAT_USER) {
            str_cpy(hdr, "USER #17", sizeof hdr);
        } else {
            str_cpy(hdr, "PATTERN ", sizeof hdr);
            fmt_int(hdr + 8, pat_id);
        }
        cv_rrect(w - 156, 9, 140, 26, 4, pat_id == UL_SL_PAT_USER ? T_ACCENT : T_RAISE, cv_bg);
        cv_text_in(w - 156, 9 + CAP_IN(S, 26), 140, &AF_S, hdr,
                   pat_id == UL_SL_PAT_USER ? T_INK : T_TEXT,
                   pat_id == UL_SL_PAT_USER ? T_ACCENT : T_RAISE);
        cv_rect(16, 44, w - 32, 1, T_RAISE);

        /* Full-width HD Waveform + 16 Slice Markers */
        cv_rrect(wx0, wy0, ww, wh, 6, T_BG, cv_bg);
        cv_rect(wx0 + 4, wmid, ww - 8, 1, T_RAISE);
        for (i = 0u; i < 16u; i++) {
            int32_t sx0 = wx0 + 8 + (int32_t)(i * (uint32_t)(ww - 16) / 16u);
            int32_t sx1 = wx0 + 8 + (int32_t)((i + 1u) * (uint32_t)(ww - 16) / 16u);
            int32_t sw = sx1 - sx0 - 2;
            int is_open = (int)((pat >> i) & 1u);
            int is_cur = (mode != 0u && i == cur);
            int32_t amp_scale = is_open ? (wh / 2 - 14) : clamp((open_h * (wh / 2 - 16)) / 127, 4, wh / 2 - 16);
            int32_t k;
            if (is_cur)
                cv_rect(sx0, wy0 + 4, sw, wh - 8, ux_mix(T_BG, T_ACCENT, 22));
            for (k = 2; k < sw - 2; k += 4) {
                uint32_t ph = (i * 37u + (uint32_t)k * 13u) & 31u;
                int32_t env = (sine_i(ph << 27) * amp_scale) >> 15;
                int32_t ah = (env < 0 ? -env : env) + 4;
                uint16_t wc = is_cur ? T_ACCENT : (is_open ? (uint16_t)c : T_DIM);
                cv_rect(sx0 + k, wmid - ah, 2, ah * 2, wc);
            }
            if (i > 0u)
                cv_rect(sx0 - 1, wy0 + 6, 1, wh - 12, T_RAISE);
            cv_text_in(sx0, wy0 + 6, sw, &AF_S, is_open ? "ON" : "--",
                       is_cur ? T_ACCENT : (is_open ? T_TEXT : T_DIM), T_BG);
        }
    } else {
        cv_text_on(10, 6, &AF_S, w >= 360 ? "SLICER 16-STEP MATRIX" : "SLICER GRID", T_THEME, cv_bg);
        if (pat_id == UL_SL_PAT_USER) {
            str_cpy(hdr, "USER #17", sizeof hdr);
        } else {
            str_cpy(hdr, "PAT ", sizeof hdr);
            fmt_int(hdr + 4, pat_id);
        }
        cv_text_r(w - 10, 6, &AF_S, hdr, pat_id == UL_SL_PAT_USER ? T_ACCENT : T_MID, cv_bg);
        cv_rect(10, 23, w - 20, 1, T_RAISE);
    }

    for (i = 0u; i < 16u; i++) {
        int32_t tx, ty, tw, th;
        int is_open = (int)((pat >> i) & 1u);
        int is_cur = (mode != 0u && i == cur);
        uint16_t bg_col = is_open ? (mode == 0u ? T_RAISE : (uint16_t)c) : T_BG;
        uint16_t fg_col = is_open ? (mode == 0u ? T_TEXT : T_INK) : T_MID;
        char num[4];
        ul_slicer_tile_rect(w, h, i, &tx, &ty, &tw, &th);
        cv_rrect(tx, ty, tw, th, hd ? 5 : 3, bg_col, cv_bg);
        if (!is_open) {
            if (mode == 2u) {
                int32_t hy;
                for (hy = ty + 4; hy < ty + th - 4; hy += 5)
                    cv_rect(tx + 3, hy, tw - 6, 1, T_RAISE);
            } else {
                int32_t bar_h = clamp((open_h * (th - (hd ? 28 : 8))) / 127, 2, th - (hd ? 28 : 8));
                cv_rect(tx + 4, ty + th - 4 - bar_h, tw - 8, bar_h, T_RAISE);
            }
        }
        if (i + 1u < 10u) {
            num[0] = (char)('1' + i);
            num[1] = 0;
        } else {
            num[0] = '1';
            num[1] = (char)('0' + (i + 1u - 10u));
            num[2] = 0;
        }
        cv_text_in(tx, ty + (hd ? 8 : 3), tw, hd ? &AF_M : &AF_S, num, fg_col, bg_col);
        if (is_cur)
            cv_frame(tx - 1, ty - 1, tw + 2, th + 2, T_ACCENT);
    }

    if (hd) {
        cv_text_on(16, h - 28, &AF_S, "TAP ANY STEP PILL TO TOGGLE (AUTO USER #17)", T_MID, cv_bg);
        str_cpy(hdr, "DEPTH ", sizeof hdr);
        fmt_int(hdr + 6, (t->p[P_SLDEPTH] * 100 + 63) / 127);
        str_cpy(hdr + str_len(hdr), "%", sizeof hdr - str_len(hdr));
        cv_text_r(w - 16, h - 28, &AF_S, hdr, T_TEXT, cv_bg);
    } else if (h >= 140) {
        cv_text_on(10, h - 18, &AF_S,
                   w >= 360 ? "TAP ANY TILE TO TOGGLE (AUTO USER #17)" : "TAP TILE = EDIT USER",
                   T_MID, cv_bg);
    }
}

static void ul_slicer_draw_wide_480(const track_t *t, uint32_t c)
{
    int32_t hd = ul_is_hd();
    uint32_t W = hd ? (uint32_t)(ul_lay.host_w ? ul_lay.host_w : UL_NATIVE_W) : 480u;
    uint32_t gh = graph_h(), y0, bh = 120u;
    for (y0 = 0u; y0 < gh; y0 += bh) {
        uint32_t sh = (y0 + bh <= gh) ? bh : (gh - y0);
        cv_begin(W, sh, T_BG);
        cv_rrect(hd ? 8 : 3, -(int32_t)y0, (int32_t)W - (hd ? 16 : 6), (int32_t)gh, hd ? 8 : 5, T_SURF, T_BG);
        cv_bg = T_SURF;
        cv_oy = -(int32_t)y0;
        ul_slicer_draw_wide(t, c);
        cv_oy = 0;
        cv_blit(0u, graph_y() + y0);
    }
}

#endif /* T_SURF && !UL_WAVE3_UI_DONE */
