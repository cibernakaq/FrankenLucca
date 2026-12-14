/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 * Wave 4 Track 4B: Super-PPG + Modern Wavetable Engine DSP, SysEx (ED_CRV 107) & Deep UI (WAVE+)
 *   - DSP Section (#ifndef UL_WAVE_PRO_DSP_DONE):
 *       Scan Modes (SMOOTH / PPG STEP / ZC-MORPH / UPPER+SUB),
 *       Phase/Spectral Warps (NONE / FORMANT / PD-KNEE / PWM-WRP / FOLD / SYNC),
 *       Sub-to-Pos Audio-Rate FM, 4-pole PPG-24dB & Diode Ladder Filters, ED_CRV 107 SysEx.
 *   - UI Section (#if defined(T_SURF) && !defined(UL_WAVE_PRO_DSP_ONLY) && !defined(UL_WAVE_PRO_UI_DONE)):
 *       480x360 / 240x240 Wave Slice + 3D Waterfall Stack + 16-bar Harmonic Analyzer + Touch. */
#ifndef UL_WAVE_PRO_DSP_DONE
#define UL_WAVE_PRO_DSP_DONE

#include "../dsp_float.h"
#include "../ul_dsp_compat.h"

static fm_adaa2_t    ul_wp_fold_adaa[NTRK][NVOICE][2] __attribute__((section(".pool")));
static fm_adaa2_t    ul_wp_drv_adaa[NTRK][NVOICE] __attribute__((section(".pool")));
static dsp_hiir_2x_t ul_wp_hiir_up[NTRK][NVOICE] __attribute__((section(".pool")));
static dsp_hiir_2x_t ul_wp_hiir_dn[NTRK][NVOICE] __attribute__((section(".pool")));

static uint32_t ul_wp_xorshift(void)
{
    uint32_t x = ul_wp_rng ? ul_wp_rng : 0x51A7BEEFu;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    ul_wp_rng = x;
    return x;
}

/* Recompute 128-sample Q15 wavetable from 32-node WaveDraw (-127..+127) via periodic Catmull-Rom */
static void ul_wp_rebuild_wdraw(uint32_t ti)
{
    ul_wp_cfg_t *c = &ul_wp_cfg[ti % NTRK];
    int32_t tmp[128];
    int32_t max_abs = 0;
    uint32_t n;

    for (n = 0u; n < 128u; n++) {
        uint32_t i1 = n >> 2;
        int32_t u = (int32_t)(n & 3u);
        int32_t p0 = c->wdraw[(i1 - 1u) & 31u];
        int32_t p1 = c->wdraw[i1];
        int32_t p2 = c->wdraw[(i1 + 1u) & 31u];
        int32_t p3 = c->wdraw[(i1 + 2u) & 31u];
        int32_t v;
        if (u == 0) {
            v = p1 * 258;
        } else {
            int32_t u2 = u * u;
            int32_t u3 = u2 * u;
            int32_t num = 128 * p1 +
                          16 * u * (-p0 + p2) +
                          4 * u2 * (2 * p0 - 5 * p1 + 4 * p2 - p3) +
                          u3 * (-p0 + 3 * p1 - 3 * p2 + p3);
            v = (num * 258) / 128;
        }
        tmp[n] = v;
        int32_t av = v < 0 ? -v : v;
        if (av > max_abs)
            max_abs = av;
    }
    for (n = 0u; n < 128u; n++) {
        int32_t y = (max_abs > 32767)
                  ? (int32_t)(((int64_t)tmp[n] * 32767) / max_abs)
                  : tmp[n];
        c->custom_wt[n] = (int16_t)clamp(y, -32767, 32767);
    }
}

/* Recompute 128-sample Q15 wavetable from 16-harmonic SpecDraw (0..100) via cosine additive IDFT */
static void ul_wp_rebuild_sdraw(uint32_t ti)
{
    ul_wp_cfg_t *c = &ul_wp_cfg[ti % NTRK];
    int32_t tmp[128];
    int32_t max_bar = 0, max_abs = 0, target_q15;
    uint32_t n, h;

    for (h = 0u; h < 16u; h++) {
        int32_t a = (int32_t)c->sdraw[h];
        if (a > 100) {
            a = 100;
            c->sdraw[h] = 100u;
        }
        if (a > max_bar)
            max_bar = a;
    }
    if (max_bar <= 0) {
        for (n = 0u; n < 128u; n++)
            c->custom_wt[n] = 0;
        return;
    }
    for (n = 0u; n < 128u; n++) {
        int32_t acc = 0;
        for (h = 0u; h < 16u; h++) {
            int32_t amp = (int32_t)c->sdraw[h];
            if (!amp)
                continue;
            uint32_t hp = (n * (h + 1u)) << 25;
            int32_t cs = osc_sine(hp + 0x40000000u);
            acc += amp * cs;
        }
        tmp[n] = acc;
        int32_t av = acc < 0 ? -acc : acc;
        if (av > max_abs)
            max_abs = av;
    }
    target_q15 = (32767 * max_bar) / 100;
    for (n = 0u; n < 128u; n++) {
        int32_t y = (max_abs > 0)
                  ? (int32_t)(((int64_t)tmp[n] * target_q15) / max_abs)
                  : 0;
        c->custom_wt[n] = (int16_t)clamp(y, -32767, 32767);
    }
}

/* WaveDraw presets/tools: 0=SIN, 1=SAW, 2=SQR, 3=TRI, 4=RND, 5=INV, 6=CLR */
static void ul_wp_wdraw_preset(uint32_t ti, uint32_t kind)
{
    uint32_t t = ti % NTRK, i;
    ul_wp_cfg_t *c = &ul_wp_cfg[t];
    switch (kind % 7u) {
    case 0u: /* SIN */
        for (i = 0u; i < 32u; i++)
            c->wdraw[i] = (int8_t)clamp((osc_sine(i << 27) * 127) >> 15, -127, 127);
        break;
    case 1u: /* SAW */
        for (i = 0u; i < 32u; i++)
            c->wdraw[i] = (int8_t)(127 - (int32_t)(i * 254u / 31u));
        break;
    case 2u: /* SQR */
        for (i = 0u; i < 32u; i++)
            c->wdraw[i] = (i < 16u) ? 120 : -120;
        break;
    case 3u: /* TRI */
        for (i = 0u; i < 32u; i++) {
            int32_t ph = (int32_t)(i < 8u ? i * 16u : (i < 24u ? 256u - i * 16u : i * 16u - 512u));
            c->wdraw[i] = (int8_t)clamp((ph * 127) / 128, -127, 127);
        }
        break;
    case 4u: /* RND */
        for (i = 0u; i < 32u; i++)
            c->wdraw[i] = (int8_t)((int32_t)(ul_wp_xorshift() % 241u) - 120);
        break;
    case 5u: /* INV */
        for (i = 0u; i < 32u; i++)
            c->wdraw[i] = (int8_t)clamp(-(int32_t)c->wdraw[i], -127, 127);
        break;
    default: /* CLR */
        for (i = 0u; i < 32u; i++)
            c->wdraw[i] = 0;
        break;
    }
    ul_wp_rebuild_wdraw(t);
}

/* Odin 2 SpecDraw presets: 0=SAW, 1=SQR, 2=TRI, 3=PLS, 4=CLR, 5=RND */
static void ul_wp_sdraw_preset(uint32_t ti, uint32_t kind)
{
    static const uint8_t PLS_16[16] = {
        100u, 95u, 86u, 75u, 62u, 48u, 35u, 23u, 13u, 6u, 3u, 5u, 9u, 12u, 13u, 12u
    };
    uint32_t t = ti % NTRK, h;
    ul_wp_cfg_t *c = &ul_wp_cfg[t];
    switch (kind % 6u) {
    case 0u: /* SAW: 100 / k */
        for (h = 0u; h < 16u; h++)
            c->sdraw[h] = (uint8_t)(100u / (h + 1u));
        break;
    case 1u: /* SQR: odd 100 / k */
        for (h = 0u; h < 16u; h++)
            c->sdraw[h] = ((h & 1u) == 0u) ? (uint8_t)(100u / (h + 1u)) : 0u;
        break;
    case 2u: /* TRI: odd 100 / k^2 */
        for (h = 0u; h < 16u; h++) {
            uint32_t k = h + 1u;
            c->sdraw[h] = ((h & 1u) == 0u) ? (uint8_t)clamp((int32_t)(100u / (k * k)), 1, 100) : 0u;
        }
        break;
    case 3u: /* PLS: narrow pulse harmonics */
        for (h = 0u; h < 16u; h++)
            c->sdraw[h] = PLS_16[h];
        break;
    case 5u: /* RND */
        for (h = 0u; h < 16u; h++)
            c->sdraw[h] = (uint8_t)(ul_wp_xorshift() % (101u - h * 4u));
        break;
    default: /* CLR */
        for (h = 0u; h < 16u; h++)
            c->sdraw[h] = 0u;
        break;
    }
    ul_wp_rebuild_sdraw(t);
}

/* Smooth Catmull-Rom Q15 sampler for per-track custom_wt[128] */
static int32_t ul_wp_custom_sample(uint32_t ti, uint32_t ph)
{
    const int16_t *wt = ul_wp_cfg[ti % NTRK].custom_wt;
    uint32_t k1 = (ph >> 25) & 127u;
    int32_t t = (int32_t)((ph >> 10) & 0x7FFFu);
    uint32_t k0 = (k1 - 1u) & 127u;
    uint32_t k2 = (k1 + 1u) & 127u;
    uint32_t k3 = (k1 + 2u) & 127u;
    int32_t x0 = wt[k0], x1 = wt[k1], x2 = wt[k2], x3 = wt[k3];
    int32_t c1 = (x2 - x0) >> 1;
    int32_t c2 = x0 - ((5 * x1) >> 1) + 2 * x2 - (x3 >> 1);
    int32_t c3 = ((x3 - x0) >> 1) + ((3 * (x1 - x2)) >> 1);
    int32_t y = (int32_t)(((((int64_t)c3 * t >> 15) + c2) * t >> 15) + c1);
    y = x1 + (int32_t)(((int64_t)y * t) >> 15);
    return clamp(y, -32767, 32767);
}

static void ul_wave_pro_ensure_defaults(void)
{
    /* Zero-initialized .pool state preserves 100% legacy ENG_WAVE parity by default. */
}

#ifdef UNLEASHED_UL_WT_CACHE_H
static inline void ul_wp_bind_wt_cache(uint32_t ti, int cache_slot)
{
    ul_wp_cfg[ti % NTRK].cache_slot_p1 =
        (cache_slot >= 0 && (uint32_t)cache_slot < UL_WT_CACHE_SLOTS)
            ? (uint8_t)(cache_slot + 1)
            : 0u;
}

static inline int ul_wp_bind_wt(uint32_t ti, uint32_t wt_hash, const char *wt_name)
{
    int slot = ul_wt_cache_find(wt_hash, wt_name);
    ul_wp_bind_wt_cache(ti, slot);
    return slot;
}
#endif

static void ul_wave_pro_sync_preset(const track_t *t)
{
#ifdef WAVE_PRO_NPRESETS
    uint32_t ti = (uint32_t)(t - trk) % NTRK;
    uint8_t cur_p1 = (uint8_t)(t->preset + 1u);
    uint8_t prev_p1 = ul_wp_last_preset_p1[ti];

    if (prev_p1 == cur_p1)
        return;

    if (t->preset >= WAVE_LEGACY_NPRESETS && t->preset < WAVE_NPRESETS) {
        uint32_t idx = (uint32_t)t->preset - WAVE_LEGACY_NPRESETS;
        if (prev_p1 != 0u || ul_wp_is_zero_cfg(&ul_wp_cfg[ti])) {
            if (t->p[P_E0] == WAVE_PRESETS[t->preset].e[0])
                ul_wp_cfg[ti] = WAVE_PRO_CFG[idx];
        }
    } else if (prev_p1 != 0u) {
        memset(&ul_wp_cfg[ti], 0, sizeof ul_wp_cfg[ti]);
    }
    ul_wp_last_preset_p1[ti] = cur_p1;
#else
    (void)t;
#endif
}

static void ul_wave_pro_note_on(uint32_t ti, uint32_t vi)
{
    uint32_t t_idx = ti % NTRK;
    uint32_t v_idx = vi % NVOICE;
    memset(&ul_wp_vrt[t_idx][v_idx], 0, sizeof ul_wp_vrt[t_idx][v_idx]);
    fm_adaa2_init(&ul_wp_fold_adaa[t_idx][v_idx][0]);
    fm_adaa2_init(&ul_wp_fold_adaa[t_idx][v_idx][1]);
    fm_adaa2_init(&ul_wp_drv_adaa[t_idx][v_idx]);
    dsp_hiir_2x_init(&ul_wp_hiir_up[t_idx][v_idx]);
    dsp_hiir_2x_init(&ul_wp_hiir_dn[t_idx][v_idx]);
}

static void ul_wp_sub_build_frame(uint32_t table, uint32_t f)
{
    uint32_t nh_max = WT_NH;
    const int16_t (*sp)[2] = wt_spec_ex(table, f, &nh_max);
    uint32_t l;
    for (l = 0; l < UL_WP_SUB_LEVELS; l++) {
        uint32_t n, h, N = 128u >> l, H = 64u >> l;
        uint32_t H_use = H < nh_max ? H : nh_max;
        uint32_t h0 = (H * 3u) / 5u;
        int16_t *d = &ul_wp_sub_mip[f][UL_WP_SUB_OFF[l]];
        if (!sp) {
            for (n = 0; n < N; n++)
                d[n] = 0;
            continue;
        }
        for (n = 0; n < N; n++)
            wt_fr[n] = wt_fi[n] = 0;
        for (h = 0; h < H_use; h++) {
            int32_t tap = h + 1u <= h0
                        ? 32767
                        : (32767 + SINE[(256u + (h + 1u - h0) * 512u / (H + 1u - h0)) & 1023u]) >> 1;
            int32_t a = (int32_t)(((int64_t)sp[h][0] * tap) >> 8);
            int32_t b = (int32_t)(((int64_t)sp[h][1] * tap) >> 8);
            wt_fr[h + 1u] = a;
            wt_fi[h + 1u] = -b;
            wt_fr[N - h - 1u] = a;
            wt_fi[N - h - 1u] = b;
        }
        wt_ifft(N);
        for (n = 0; n < N; n++)
            d[n] = (int16_t)clamp((wt_fr[n] + 128) >> 8, -32767, 32767);
    }
}

static void ul_wp_sub_service(uint32_t tbl2)
{
    uint32_t t = tbl2 % WT_NALL;
    uint32_t f;
    if (ul_wp_sub_have == (int16_t)t)
        return;
    for (f = 0; f < WT_NF; f++)
        ul_wp_sub_build_frame(t, f);
    ul_wp_sub_have = (int16_t)t;
}

static void ul_wave_pro_block(track_t *t)
{
    uint32_t ti = (uint32_t)(t - trk) % NTRK;
    ul_wave_pro_sync_preset(t);
    if (ul_wp_cfg[ti].scan_mode == WP_SCAN_UPPER_SUB)
        ul_wp_sub_service(ul_wp_cfg[ti].tbl2);
}

static inline uint32_t ul_wp_sub_level(uint32_t inc)
{
    uint32_t r = inc ? 1932735283u / inc : 1000u, l = 0u;
    while (l < UL_WP_SUB_LEVELS - 1u && (64u >> l) > r)
        l++;
    return l;
}

static inline uint32_t ul_wp_warp_phase(uint32_t ph, uint32_t warp_mode, uint32_t warp_amt, int32_t *win_q15)
{
    uint32_t amt = warp_amt > 100u ? 100u : warp_amt;
    *win_q15 = 32767;
    if (!amt || warp_mode == WP_WARP_NONE || warp_mode == WP_WARP_FOLD)
        return ph;

    if (warp_mode == WP_WARP_FORMANT) {
        uint32_t scale_q12 = 4096u + amt * 96u;
        uint64_t scaled = ((uint64_t)ph * scale_q12) >> 12;
        uint32_t ph_w = (uint32_t)scaled;
        uint32_t edge = (ph < 0x38000000u) ? ph : (ph > 0xC8000000u ? (0xFFFFFFFFu - ph) : 0x38000000u);
        int32_t w_tr = (int32_t)((edge >> 14) * 32767u / (0x38000000u >> 14));
        *win_q15 = clamp(12000 + ((w_tr * 20767) >> 15), 0, 32767);
        return ph_w;
    }

    if (warp_mode == WP_WARP_PD_KNEE) {
        uint32_t k = 32768u - amt * 240u; /* 32768 .. 8768 */
        uint32_t k_ph = k << 16;
        if (ph < k_ph)
            return (uint32_t)(((uint64_t)ph * 32768ull) / k);
        return 0x80000000u + (uint32_t)(((uint64_t)(ph - k_ph) * 32768ull) / (65536u - k));
    }

    if (warp_mode == WP_WARP_PWM) {
        uint32_t split = 32768u + amt * 260u; /* 32768 .. 58768 */
        uint32_t sp_ph = split << 16;
        if (ph < sp_ph)
            return (uint32_t)(((uint64_t)ph * 32768ull) / split);
        return 0x80000000u + (uint32_t)(((uint64_t)(ph - sp_ph) * 32768ull) / (65536u - split));
    }

    if (warp_mode == WP_WARP_SYNC) {
        uint32_t ratio_q12 = 4096u + amt * 205u; /* 1.0x .. 6.0x */
        uint32_t edge = (ph < 0x18000000u) ? ph : (0xFFFFFFFFu - ph);
        if (edge < 0x18000000u)
            *win_q15 = clamp((int32_t)(((edge >> 14) * 4u) / 3u), 0, 32767);
        return (uint32_t)((((uint64_t)ph * ratio_q12) >> 12) & 0xFFFFFFFFu);
    }

    return ph;
}

static inline int32_t ul_wp_warp_sample(int32_t y, uint32_t raw_ph, uint32_t warp_mode, uint32_t warp_amt,
                                        int32_t win_q15, fm_adaa2_t *fold_st)
{
    uint32_t amt = warp_amt > 100u ? 100u : warp_amt;
    if (win_q15 < 32767)
        y = mulq15(y, win_q15);
    if (!amt)
        return y;

    if (warp_mode == WP_WARP_PD_KNEE) {
        uint32_t mult = 1u + (amt >> 4);
        int32_t res_cos = 16384 + (osc_sine(raw_ph * mult + 0x40000000u) >> 1);
        int32_t win_dec = (int32_t)(32767u - (raw_ph >> 17));
        int32_t y_res = mulq15(mulq15(y, res_cos), win_dec) << 1;
        int32_t amt_q15 = (int32_t)(amt * 327u);
        y = clamp(y + mulq15(y_res - y, amt_q15), -32767, 32767);
    } else if (warp_mode == WP_WARP_FOLD) {
        float gain = 1.0f + (float)amt * (3.0f / 100.0f);
        float xf = ((float)y * (1.0f / 32768.0f)) * gain;
        float yf = fold_st ? fm_fold_adaa2(xf, fold_st) : fm_fold_f(xf);
        y = clamp((int32_t)(yf * 32768.0f), -32767, 32767);
    }
    return y;
}

static void ul_wp_osc_pro(uint32_t ti, uint32_t vi, int osc_idx, int32_t *acc, uint32_t n, uint32_t *php, uint32_t inc,
                          const int32_t *pos, int32_t g, const ul_wp_cfg_t *cfg,
                          uint32_t *prev_php, uint16_t *zc_posp)
{
    uint32_t amt = cfg->warp_amt > 100u ? 100u : cfg->warp_amt;
    uint32_t eff_inc = (cfg->warp_mode == WP_WARP_SYNC && amt)
                     ? (uint32_t)(((uint64_t)inc * (4096u + amt * 205u)) >> 12)
                     : inc;
    uint32_t l = wt_level(eff_inc), N = 1024u >> l, sh = 22u + l;
    uint32_t off = WT_OFF[l], mask = N - 1u, i, ph = *php;
    uint32_t prev_ph = *prev_php;
    uint16_t zc_pos = *zc_posp;
    uint32_t scan = cfg->scan_mode % UL_WP_SCAN_N;
    int32_t max_pq = (int32_t)((WT_NF - 1u) << 8);
    int use_custom = (cfg->custom_active != 0u);
    int cache_slot = (cfg->cache_slot_p1 >= 1u && cfg->cache_slot_p1 <= UL_WT_CACHE_SLOTS)
                   ? ((int)cfg->cache_slot_p1 - 1) : -1;
    int use_cache = (!use_custom && cache_slot >= 0);
#ifdef UNLEASHED_UL_WT_CACHE_H
    if (use_cache && (!ul_wt_cache[cache_slot].valid || ul_wt_cache[cache_slot].nf == 0u))
        use_cache = 0;
#else
    use_cache = 0;
#endif
    float dphase_cache = (float)eff_inc * (1.0f / 4294967296.0f);

    for (i = 0; i < n; i++, ph += inc) {
        int32_t pq = clamp(pos[i], 0, max_pq);
        int32_t fi, fr, win_q15, y;
        uint32_t ph_w, k, k0, k2, k3;
        int32_t t, x0, x1, x2, x3, c1, c2, c3;

        if (scan == WP_SCAN_PPG_STEP) {
            if (((ph ^ prev_ph) & 0x80000000u) || ph < prev_ph)
                zc_pos = (uint16_t)clamp(((pq + 128) >> 8) << 8, 0, max_pq);
            pq = (int32_t)zc_pos;
            fr = 0;
        } else if (scan == WP_SCAN_ZC_MORPH) {
            if (ph < prev_ph)
                zc_pos = (uint16_t)pq;
            pq = (int32_t)zc_pos;
            fr = pq & 255;
        } else {
            fr = pq & 255;
        }
        prev_ph = ph;

        fi = pq >> 8;
        ph_w = ul_wp_warp_phase(ph, cfg->warp_mode, amt, &win_q15);
        if (cfg->warp_mode == WP_WARP_SYNC && amt && inc)
            win_q15 = 32767;
        if (win_q15 == 0)
            continue;

        if (use_custom) {
            y = ul_wp_custom_sample(ti, ph_w);
#ifdef UNLEASHED_UL_WT_CACHE_H
        } else if (use_cache) {
            float f01 = (float)pq * (1.0f / (float)max_pq);
            float p01 = (float)ph_w * (1.0f / 4294967296.0f);
            float yf = ul_wt_sample(cache_slot, f01, p01, dphase_cache);
            y = clamp((int32_t)(yf * 32000.0f), -32767, 32767);
#endif
        } else {
            k = ph_w >> sh;
            t = (int32_t)((ph_w >> (sh - 15u)) & 0x7FFFu);
            const int16_t *a = &wt_mip[fi][off];
            const int16_t *b = &wt_mip[fi < (int32_t)WT_NF - 1 ? fi + 1 : fi][off];
            k0 = (k - 1u) & mask;
            k2 = (k + 1u) & mask;
            k3 = (k + 2u) & mask;

            if (fr == 0) {
                x0 = a[k0]; x1 = a[k]; x2 = a[k2]; x3 = a[k3];
            } else {
                x0 = a[k0] + (((b[k0] - a[k0]) * fr) >> 8);
                x1 = a[k]  + (((b[k]  - a[k])  * fr) >> 8);
                x2 = a[k2] + (((b[k2] - a[k2]) * fr) >> 8);
                x3 = a[k3] + (((b[k3] - a[k3]) * fr) >> 8);
            }

            c1 = (x2 - x0) >> 1;
            c2 = x0 - ((5 * x1) >> 1) + 2 * x2 - (x3 >> 1);
            c3 = ((x3 - x0) >> 1) + ((3 * (x1 - x2)) >> 1);
            y = (int32_t)(((((int64_t)c3 * t >> 15) + c2) * t >> 15) + c1);
            y = x1 + (int32_t)(((int64_t)y * t) >> 15);
        }
        if (cfg->warp_mode == WP_WARP_SYNC && amt && inc && (ph < inc || ph > 0xFFFFFFFFu - inc)) {
            uint32_t ratio_q12 = 4096u + amt * 205u;
            uint32_t ph_end = (uint32_t)((ratio_q12 & 4095u) << 20);
            int32_t y_0, y_end;
            if (use_custom) {
                y_0 = ul_wp_custom_sample(ti, 0u);
                y_end = ul_wp_custom_sample(ti, ph_end);
            } else {
                const int16_t *a = &wt_mip[fi][off];
                const int16_t *b = &wt_mip[fi < (int32_t)WT_NF - 1 ? fi + 1 : fi][off];
                uint32_t ke = ph_end >> sh;
                y_0 = a[0] + (((b[0] - a[0]) * fr) >> 8);
                y_end = a[ke] + (((b[ke] - a[ke]) * fr) >> 8);
            }
            int32_t step = y_0 - y_end;
            y = clamp(y + (int32_t)(((int64_t)(step >> 1) * blep(ph, inc)) >> 15), -32767, 32767);
        }
        y = ul_wp_warp_sample(y, ph, cfg->warp_mode, amt, win_q15, &ul_wp_fold_adaa[ti][vi][osc_idx & 1]);

        if (scan == WP_SCAN_PPG_STEP) {
            /* Subtle PPG 8-bit D/A step quantization character */
            int32_t y8 = (y >= 0 ? (y + 128) : (y - 128)) & ~255;
            y = (y + y8 * 3) >> 2;
        }
        acc[i] += mulq15(y, g);
    }
    *php = ph;
    *prev_php = prev_ph;
    *zc_posp = zc_pos;
}

static void ul_wp_sub_osc(int32_t *sub_buf, uint32_t n, uint32_t *php, uint32_t si,
                          const ul_wp_cfg_t *cfg)
{
    uint32_t i, ph = *php;
    if (cfg->scan_mode == WP_SCAN_UPPER_SUB) {
        uint32_t l = ul_wp_sub_level(si);
        uint32_t N = 128u >> l, sh = 25u + l, off = UL_WP_SUB_OFF[l], mask = N - 1u;
        int32_t pq2 = clamp((int32_t)cfg->pos2, 0, 127) * (int32_t)(WT_NF - 1u) * 256 / 127;
        int32_t fi = pq2 >> 8, fr = pq2 & 255;
        const int16_t *a = &ul_wp_sub_mip[fi][off];
        const int16_t *b = &ul_wp_sub_mip[fi < (int32_t)WT_NF - 1 ? fi + 1 : fi][off];
        for (i = 0; i < n; i++, ph += si) {
            uint32_t k1 = ph >> sh;
            uint32_t k0 = (k1 - 1u) & mask;
            uint32_t k2 = (k1 + 1u) & mask;
            uint32_t k3 = (k1 + 2u) & mask;
            int32_t t = (int32_t)((ph >> (sh - 15u)) & 0x7FFFu);
            int32_t s0 = a[k0] + (((b[k0] - a[k0]) * fr) >> 8);
            int32_t s1 = a[k1] + (((b[k1] - a[k1]) * fr) >> 8);
            int32_t s2 = a[k2] + (((b[k2] - a[k2]) * fr) >> 8);
            int32_t s3 = a[k3] + (((b[k3] - a[k3]) * fr) >> 8);
            sub_buf[i] = hermite4_q15(t, s0, s1, s2, s3);
        }
    } else {
        for (i = 0; i < n; i++, ph += si)
            sub_buf[i] = osc_sine(ph);
    }
    *php = ph;
}

static void ul_wave_pro_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    uint32_t ti = (uint32_t)(t - trk) % NTRK;
    uint32_t vi = (uint32_t)(v - t->v) % NVOICE;
    const ul_wp_cfg_t *cfg = &ul_wp_cfg[ti];
    ul_wp_vrt_t *vrt = &ul_wp_vrt[ti][vi];
    const int16_t *p = t->p;
    int32_t acc[CTL], pos[CTL], sub_buf[CTL];
    uint32_t i, inc1 = m->inc, inc2;
    int32_t det = p[P_E2], sub = p[P_E3] * 258;
    int32_t drive = 32768 + p[P_E6] * 768, dw = p[P_E6] * 258, drv = p[P_E6];
    int32_t cut = (p[P_E4] << 8) + m->cutoff + (p[P_E7] * (v->pitch16 - 60 * 16) >> 4);
    int32_t reso = clamp(p[P_E5], 0, 127);
    int32_t p1 = clamp((p[P_E1] << 8) + m->shape - (64 << 8), 0, 127 << 8) * (int32_t)(WT_NF - 1u) / 127;
    int32_t p0 = v->s[7] < 0 || v->s[7] > (int32_t)((WT_NF - 1u) << 8) ? p1 : v->s[7];
    int32_t sv[2] = {v->s[0], v->s[1]};
    int32_t sub_fm = cfg->sub_fm > 100u ? 100 : (int32_t)cfg->sub_fm;
    int32_t sub_fm_depth = (sub_fm * (int32_t)((WT_NF - 1u) << 7)) / 100;
    int32_t sub_gain = (cfg->scan_mode == WP_SCAN_UPPER_SUB && !sub) ? 16384 : sub;
    int need_sub = (sub_gain != 0 || sub_fm > 0);
    tsvf_t flt;
    int32_t lad_a = 0, lad_k = 0;

    if (cfg->scan_mode == WP_SCAN_UPPER_SUB)
        ul_wp_sub_service(cfg->tbl2);

    if (need_sub) {
        ul_wp_sub_osc(sub_buf, n, &v->ph[2], inc1 >> 1, cfg);
    } else {
        v->ph[2] += (inc1 >> 1) * n;
    }

    for (i = 0; i < n; i++) {
        int32_t pq = p0 + (((p1 - p0) * (int32_t)i) >> CTL_LOG2);
        if (sub_fm > 0)
            pq = clamp(pq + ((sub_buf[i] * sub_fm_depth) >> 15), 0, (int32_t)((WT_NF - 1u) << 8));
        pos[i] = pq;
        acc[i] = 0;
    }

    inc2 = inc1 + (uint32_t)(((uint64_t)inc1 * (uint32_t)(det * 38)) >> 16);
    ul_wp_osc_pro(ti, vi, 0, acc, n, &v->ph[0], inc1, pos, det ? 16384 : 32767, cfg, &vrt->prev_ph[0], &vrt->zc_pos[0]);
    if (det)
        ul_wp_osc_pro(ti, vi, 1, acc, n, &v->ph[1], inc2, pos, 16384, cfg, &vrt->prev_ph[1], &vrt->zc_pos[1]);
    else
        v->ph[1] += inc1 * n;

    if (sub_gain) {
        for (i = 0; i < n; i++)
            acc[i] += mulq15(sub_buf[i], sub_gain) >> 1;
    }

    if (cfg->flt_mode == WP_FLT_TSVF) {
        tsvf_coef(&flt, cut, p[P_E5]);
    } else {
        int32_t c_clamped = clamp(cut, 0, 127 << 8);
        int32_t ci = c_clamped >> 8;
        int32_t g = SVF_G[ci];
        if (ci < 127)
            g += ((SVF_G[ci + 1] - g) * (c_clamped & 255)) >> 8;
        int32_t g_os = clamp(g >> 1, 12, 3400);
        lad_a = (int32_t)(((uint32_t)g_os << 15) / (4096u + (uint32_t)g_os));
        lad_k = (reso * 15800) / 127;
    }

    for (i = 0; i < n; i++) {
        int32_t s = acc[i];
        int32_t y;
        if (drv) {
            float sf = (float)s * (1.0f / 32768.0f);
            float dg = (float)drive * (1.0f / 32768.0f);
            float u0, u1;
            dsp_hiir_2x_up(&ul_wp_hiir_up[ti][vi], sf * dg, &u0, &u1);
            u0 = fm_tanh_adaa2(u0, &ul_wp_drv_adaa[ti][vi]);
            u1 = fm_tanh_adaa2(u1, &ul_wp_drv_adaa[ti][vi]);
            float drvf = dsp_hiir_2x_down(&ul_wp_hiir_dn[ti][vi], u0, u1);
            int32_t drvq = clamp((int32_t)(drvf * 32768.0f), -32767, 32767);
            s += mulq15(drvq - s, dw);
        }

        if (cfg->flt_mode == WP_FLT_PPG24) {
            int32_t in_q = clamp(s >> 1, -48000, 48000);
            int32_t step;
            for (step = 0; step < 2; step++) {
                int32_t fb = (lad_k * (vrt->lp[3] - (in_q >> 3))) >> 12;
                int32_t u = softclip(((in_q - fb) * 5) >> 2);
                vrt->lp[0] += ((u          - vrt->lp[0]) * lad_a) >> 15;
                vrt->lp[1] += ((vrt->lp[0] - vrt->lp[1]) * lad_a) >> 15;
                vrt->lp[2] += ((vrt->lp[1] - vrt->lp[2]) * lad_a) >> 15;
                vrt->lp[3] += ((vrt->lp[2] - vrt->lp[3]) * lad_a) >> 15;
            }
            y = clamp(vrt->lp[3], -32767, 32767);
            y = (int32_t)((float)y * (1.28f + 0.36f * ((float)reso / 127.0f)));
        } else if (cfg->flt_mode == WP_FLT_DIODE) {
            int32_t in_q = clamp(s >> 1, -48000, 48000);
            int32_t step;
            for (step = 0; step < 2; step++) {
                int32_t fb = (lad_k * vrt->lp[3]) >> 12;
                int32_t diff = in_q - fb;
                int32_t u = diff > 0 ? softclip((diff * 3) >> 1) : softclip(diff + (diff >> 3));
                vrt->lp[0] += ((u          - vrt->lp[0]) * lad_a) >> 15;
                vrt->lp[1] += ((vrt->lp[0] - vrt->lp[1]) * lad_a) >> 15;
                vrt->lp[2] += ((vrt->lp[1] - vrt->lp[2]) * lad_a) >> 15;
                vrt->lp[3] += ((vrt->lp[2] - vrt->lp[3]) * lad_a) >> 15;
            }
            y = clamp((vrt->lp[2] >> 2) + ((vrt->lp[3] * 3) >> 2), -32767, 32767);
            y = (int32_t)((float)y * (1.22f + 0.28f * ((float)reso / 127.0f)));
        } else {
            y = tsvf_lp(&flt, s >> 1, &sv[0], &sv[1]);
        }
        float ys = fm_tanhf((float)y * (1.0f / 5300.0f));
        s = (int32_t)(ys * 15400.0f);
        out[i] += VOICE_OUT(s, amp_at(m, i), 1);
    }

    v->s[0] = sv[0];
    v->s[1] = sv[1];
    v->s[7] = p1;
}

/* ---------------------------------------------------------------------------
 * ED_CRV op 107 SysEx handler:
 *   sub 0: GET   [107, 0, ti]
 *   sub 1: SET   [107, 1, ti, scan, warp, w_amt, flt, tbl2, sub_fm, pos2, custom_active, sub_pg]
 *   sub 2: RESET [107, 2, ti]
 *   sub 3: INFO  [107, 3, ti]
 *   sub 4: WDRAW_SET [107, 4, ti, idx(0..31 | 127=preset), mag(0..127)|preset, sign(0|1)]
 *   sub 5: WDRAW_GET [107, 5, ti, idx(0..31)]
 *   sub 6: SDRAW_SET [107, 6, ti, harm(0..15 | 127=preset), amp(0..100)|preset]
 *   sub 7: SDRAW_GET [107, 7, ti]
 *   sub 8: CUSTOM_INSPECT [107, 8, ti, mode_opt(0..2)]
 * --------------------------------------------------------------------------- */
static int ul_wave_pro_sysex_exec(uint32_t op, const uint8_t *d, uint32_t len,
                                  uint8_t *out, uint32_t max_out, uint32_t *out_len)
{
    uint32_t sub, ti, pos = 0u, k;
    ul_wp_cfg_t *c;
    if (op != 107u)
        return 0;
    ul_wave_pro_ensure_defaults();
    if (len > 0u && d && d[0] == 107u) {
        d++;
        len--;
    }
    sub = (len >= 1u && d) ? d[0] : 0u;
    ti = (len >= 2u && d) ? (d[1] % NTRK) : (song.sel % NTRK);
    c = &ul_wp_cfg[ti];

    if (sub == 1u && len >= 6u) {
        c->scan_mode = (uint8_t)((d[2] & 127u) % UL_WP_SCAN_N);
        c->warp_mode = (uint8_t)((d[3] & 127u) % UL_WP_WARP_N);
        c->warp_amt  = (uint8_t)clamp((int32_t)(d[4] & 127u), 0, 100);
        c->flt_mode  = (uint8_t)((d[5] & 127u) % UL_WP_FLT_N);
        if (len >= 7u)  c->tbl2          = (uint8_t)((d[6] & 127u) % WT_NALL);
        if (len >= 8u)  c->sub_fm        = (uint8_t)clamp((int32_t)(d[7] & 127u), 0, 100);
        if (len >= 9u)  c->pos2          = (uint8_t)clamp((int32_t)(d[8] & 127u), 0, 127);
        if (len >= 10u) c->custom_active = (uint8_t)((d[9] & 127u) % 3u);
        if (len >= 11u) ul_wp_sub_pg[ti] = (uint8_t)(d[10] & 3u);
        ul_wp_last_preset_p1[ti] = (uint8_t)(trk[ti].preset + 1u);
        ul_wp_ui_dirty = 1u;
    } else if (sub == 2u) {
        memset(c, 0, sizeof *c);
        ul_wp_sub_pg[ti] = 0u;
        ul_wp_last_preset_p1[ti] = (uint8_t)(trk[ti].preset + 1u);
        ul_wp_ui_dirty = 1u;
    } else if (sub == 4u && len >= 4u) {
        uint32_t idx = d[2] & 127u;
        if (idx == 127u) {
            uint32_t pk = d[3] & 127u;
            ul_wp_wdraw_preset(ti, pk);
            c->custom_active = ((pk % 7u) == 6u) ? 0u : 1u;
        } else {
            uint32_t ni = idx & 31u;
            int32_t val;
            if (len >= 5u) {
                int32_t mag = (int32_t)(d[3] & 127u);
                val = (d[4] & 1u) ? -mag : mag;
            } else {
                val = clamp(((int32_t)(d[3] & 127u) - 64) * 2, -127, 127);
            }
            c->wdraw[ni] = (int8_t)val;
            c->custom_active = 1u;
            ul_wp_rebuild_wdraw(ti);
        }
        ul_wp_last_preset_p1[ti] = (uint8_t)(trk[ti].preset + 1u);
        ul_wp_ui_dirty = 1u;
    } else if (sub == 6u && len >= 4u) {
        uint32_t harm = d[2] & 127u;
        uint32_t val  = d[3] & 127u;
        if (harm == 127u) {
            ul_wp_sdraw_preset(ti, val);
            c->custom_active = ((val % 6u) == 4u) ? 0u : 2u;
        } else {
            c->sdraw[harm & 15u] = (uint8_t)clamp((int32_t)val, 0, 100);
            ul_wp_rebuild_sdraw(ti);
            c->custom_active = 2u;
        }
        ul_wp_last_preset_p1[ti] = (uint8_t)(trk[ti].preset + 1u);
        ul_wp_ui_dirty = 1u;
    } else if (sub == 8u && len >= 3u) {
        c->custom_active = (uint8_t)((d[2] & 127u) % 3u);
        if (c->custom_active == 1u)
            ul_wp_rebuild_wdraw(ti);
        else if (c->custom_active == 2u)
            ul_wp_rebuild_sdraw(ti);
        ul_wp_last_preset_p1[ti] = (uint8_t)(trk[ti].preset + 1u);
        ul_wp_ui_dirty = 1u;
    }

    if (sub == 3u) {
        uint8_t rep[10] = {
            107u, 3u, (uint8_t)ti, (uint8_t)WT_NALL, (uint8_t)WT_NFACTORY,
            (uint8_t)UL_WP_NTABLES,
#ifdef WAVE_NPRESETS
            (uint8_t)WAVE_NPRESETS, (uint8_t)WAVE_LEGACY_NPRESETS,
#else
            13u, 13u,
#endif
            (uint8_t)(ul_wp_sub_pg[ti] & 3u), (uint8_t)(c->custom_active % 3u)
        };
        for (k = 0u; k < 10u && pos < max_out; k++)
            out[pos++] = rep[k];
    } else if (sub == 4u || sub == 5u) {
        uint32_t ni = (len >= 3u && d[2] != 127u) ? (d[2] & 31u) : 0u;
        int32_t v = c->wdraw[ni];
        uint32_t mag = (uint32_t)(v < 0 ? -v : v);
        uint32_t sgn = (v < 0) ? 1u : 0u;
        uint32_t wt_u = (uint32_t)((int32_t)c->custom_wt[(ni * 4u) & 127u] + 32768);
        uint8_t rep[10] = {
            107u, (uint8_t)sub, (uint8_t)ti, (uint8_t)ni,
            (uint8_t)(mag & 127u), (uint8_t)sgn, (uint8_t)(c->custom_active % 3u),
            (uint8_t)(wt_u & 127u), (uint8_t)((wt_u >> 7) & 127u), (uint8_t)((wt_u >> 14) & 3u)
        };
        uint32_t nrep = (sub == 5u) ? 10u : 7u;
        for (k = 0u; k < nrep && pos < max_out; k++)
            out[pos++] = rep[k];
    } else if (sub == 6u) {
        uint32_t hi = (len >= 3u && d[2] != 127u) ? (d[2] & 15u) : 0u;
        uint8_t rep[6] = {
            107u, 6u, (uint8_t)ti, (uint8_t)hi,
            (uint8_t)clamp((int32_t)c->sdraw[hi], 0, 100),
            (uint8_t)(c->custom_active % 3u)
        };
        for (k = 0u; k < 6u && pos < max_out; k++)
            out[pos++] = rep[k];
    } else if (sub == 7u) {
        uint8_t hdr[4] = {107u, 7u, (uint8_t)ti, (uint8_t)(c->custom_active % 3u)};
        for (k = 0u; k < 4u && pos < max_out; k++)
            out[pos++] = hdr[k];
        for (k = 0u; k < 16u && pos < max_out; k++)
            out[pos++] = (uint8_t)clamp((int32_t)c->sdraw[k], 0, 100);
    } else if (sub == 8u) {
        int32_t peak = 0;
        for (k = 0u; k < 128u; k++) {
            int32_t av = c->custom_wt[k] < 0 ? -c->custom_wt[k] : c->custom_wt[k];
            if (av > peak) peak = av;
        }
        uint8_t rep[7] = {
            107u, 8u, (uint8_t)ti, (uint8_t)(c->custom_active % 3u),
            (uint8_t)((uint32_t)peak & 127u),
            (uint8_t)(((uint32_t)peak >> 7) & 127u),
            (uint8_t)(((uint32_t)peak >> 14) & 3u)
        };
        for (k = 0u; k < 7u && pos < max_out; k++)
            out[pos++] = rep[k];
    } else {
        uint8_t rep[13] = {
            107u, (uint8_t)ti,
            (uint8_t)(c->scan_mode % UL_WP_SCAN_N),
            (uint8_t)(c->warp_mode % UL_WP_WARP_N),
            (uint8_t)clamp((int32_t)c->warp_amt, 0, 100),
            (uint8_t)(c->flt_mode % UL_WP_FLT_N),
            (uint8_t)(c->tbl2 % WT_NALL),
            (uint8_t)clamp((int32_t)c->sub_fm, 0, 100),
            (uint8_t)clamp((int32_t)c->pos2, 0, 127),
            (uint8_t)((uint32_t)clamp(trk[ti].p[P_E0], 0, (int32_t)WT_NALL - 1)),
            (uint8_t)clamp(trk[ti].p[P_E1], 0, 127),
            (uint8_t)(c->custom_active % 3u),
            (uint8_t)(ul_wp_sub_pg[ti] & 3u)
        };
        for (k = 0u; k < 13u && pos < max_out; k++)
            out[pos++] = rep[k];
    }

    ul_wp_syx_len = (uint8_t)(pos < sizeof ul_wp_syx_rep ? pos : sizeof ul_wp_syx_rep);
    for (k = 0u; k < ul_wp_syx_len; k++)
        ul_wp_syx_rep[k] = out[k];
    if (out_len)
        *out_len = pos;
    return 1;
}

static int ul_wave_pro_sysex_emit(uint32_t op, const uint8_t *d, uint32_t len,
                                  void (*emit)(uint32_t))
{
    uint8_t buf[32];
    uint32_t n = 0u, i;
    if (!ul_wave_pro_sysex_exec(op, d, len, buf, sizeof buf, &n))
        return 0;
    if (emit) {
        for (i = 0u; i < n; i++)
            emit((uint32_t)buf[i]);
    }
    return 1;
}

#endif /* UL_WAVE_PRO_DSP_DONE */

/* ---------------------------------------------------------------------------
 * Deep UI (WAVE+, GR_WAVE_PRO) + 3D Waterfall Stack + 16-Bar Harmonic Analyzer
 * --------------------------------------------------------------------------- */
#if defined(T_SURF) && !defined(UL_WAVE_PRO_DSP_ONLY) && !defined(UL_WAVE_PRO_UI_DONE)
#define UL_WAVE_PRO_UI_DONE

#ifndef UL_WAVE_PRO_PAGES_IN_PARAMS
#ifndef GR_WAVE_PRO
#define GR_WAVE_PRO 120u
#endif
#endif

static const char *const N_WP_SCAN[UL_WP_SCAN_N] = {"SMOOTH", "PPGSTP", "ZCMRP", "UP+SUB"};
static const char *const N_WP_WARP[UL_WP_WARP_N] = {"NONE", "FORMNT", "PDKNEE", "PWMWRP", "FOLD", "SYNC"};
static const char *const N_WP_FLT[UL_WP_FLT_N]   = {"TSVF", "PPG24", "DIODE"};
static const char *const N_WP_SRC[3]             = {"TABLE", "WAVDRW", "SPCDRW"};
static const char *const N_WP_WTOOL[7]           = {"SIN", "SAW", "SQR", "TRI", "RND", "INV", "CLR"};
static const char *const N_WP_STOOL[6]           = {"SAW", "SQR", "TRI", "PLS", "CLR", "RND"};

static void ul_wpro_fmt_signed(char *val, int32_t v)
{
    if (v > 0) {
        char tmp[8];
        fmt_int(tmp, v);
        val[0] = '+';
        str_cpy(val + 1, tmp, 6);
    } else {
        fmt_int(val, v);
    }
}

static int ul_wave_pro_ui_page(uint32_t g)
{
    return g == GR_WAVE_PRO;
}

static int ul_wave_pro_ui_visible(uint32_t g, uint32_t eng)
{
    return g == GR_WAVE_PRO && (eng % NENGINES) == ENGI_WAVE;
}

static uint32_t ul_wave_pro_ui_sig(uint32_t ti)
{
    uint32_t t = ti % NTRK;
    const ul_wp_cfg_t *c = &ul_wp_cfg[t];
    const uint8_t *raw = (const uint8_t *)c;
    uint32_t h = 2166136261u, i;
    for (i = 0; i < (uint32_t)sizeof(*c); i++)
        h = (h ^ raw[i]) * 16777619u;
    h ^= ((uint32_t)(ul_wp_sub_pg[t] & 3u) << 24) ^
         ((uint32_t)ul_wp_draw_cur[t] << 26) ^
         ((uint32_t)ul_wp_spec_cur[t] << 18) ^
         ((uint32_t)ul_wp_draw_tool[t] << 12) ^
         ((uint32_t)ul_wp_spec_preset[t] << 2) ^
         ((uint32_t)(uint16_t)trk[t].p[P_E0] << 8) ^
         ((uint32_t)(uint16_t)trk[t].p[P_E1] << 16) ^
         ((uint32_t)(uint16_t)trk[t].p[P_E5] << 4) ^
         (uint32_t)trk[t].eng_req;
    return h;
}

static int ul_wave_pro_ui_card(uint32_t g, uint32_t c, const char **lb, char *val, const char **unit, int32_t *ratio)
{
    uint32_t ti = song.sel % NTRK;
    const ul_wp_cfg_t *cfg = &ul_wp_cfg[ti];
    uint32_t sub = ul_wp_sub_pg[ti] & 3u;
    if (g != GR_WAVE_PRO)
        return 0;
    *lb = "";
    *unit = "";
    *ratio = -1;
    val[0] = 0;
    c &= 3u;

    if (sub == 0u) {
        if (c == 0u) {
            uint32_t s = cfg->scan_mode % UL_WP_SCAN_N;
            *lb = "SCAN";
            str_cpy(val, N_WP_SCAN[s], 7);
            *ratio = (int32_t)s * 1000 / (int32_t)(UL_WP_SCAN_N - 1u);
            return s != 0u;
        }
        if (c == 1u) {
            uint32_t w = cfg->warp_mode % UL_WP_WARP_N;
            *lb = "WARP";
            str_cpy(val, N_WP_WARP[w], 7);
            *ratio = (int32_t)w * 1000 / (int32_t)(UL_WP_WARP_N - 1u);
            return w != 0u;
        }
        if (c == 2u) {
            int32_t amt = clamp((int32_t)cfg->warp_amt, 0, 100);
            *lb = "W.AMT";
            fmt_int(val, amt);
            *unit = "%";
            *ratio = amt * 10;
            return cfg->warp_mode != 0u && amt > 0;
        }
        {
            uint32_t f = cfg->flt_mode % UL_WP_FLT_N;
            *lb = "FLT";
            str_cpy(val, N_WP_FLT[f], 7);
            *ratio = (int32_t)f * 1000 / (int32_t)(UL_WP_FLT_N - 1u);
            return f != 0u;
        }
    } else if (sub == 1u) {
        if (c == 0u) {
            uint32_t t2 = cfg->tbl2 % WT_NALL;
            *lb = "TBL2";
            str_cpy(val, WT_ALL_NAMES[t2], 7);
            *ratio = (int32_t)t2 * 1000 / (int32_t)(WT_NALL - 1u);
            return cfg->scan_mode == WP_SCAN_UPPER_SUB;
        }
        if (c == 1u) {
            int32_t fm = clamp((int32_t)cfg->sub_fm, 0, 100);
            *lb = "SUBFM";
            fmt_int(val, fm);
            *unit = "%";
            *ratio = fm * 10;
            return fm > 0;
        }
        if (c == 2u) {
            int32_t p2 = clamp((int32_t)cfg->pos2, 0, 127);
            *lb = "POS2";
            fmt_int(val, (p2 * 100 + 63) / 127);
            *unit = "%";
            *ratio = p2 * 1000 / 127;
            return cfg->scan_mode == WP_SCAN_UPPER_SUB && p2 > 0;
        }
        {
            uint32_t tb = (uint32_t)clamp(TSEL->p[P_E0], 0, (int32_t)WT_NALL - 1);
            *lb = "TABL";
            str_cpy(val, WT_ALL_NAMES[tb], 7);
            *ratio = (int32_t)tb * 1000 / (int32_t)(WT_NALL - 1u);
            return 1;
        }
    } else if (sub == 2u) {
        uint32_t cur = ul_wp_draw_cur[ti] & 31u;
        if (c == 0u) {
            *lb = "NODE";
            fmt_int(val, (int32_t)cur + 1);
            *ratio = (int32_t)cur * 1000 / 31;
            return 1;
        }
        if (c == 1u) {
            int32_t v = clamp((int32_t)cfg->wdraw[cur], -127, 127);
            *lb = "VAL";
            ul_wpro_fmt_signed(val, v);
            *ratio = (v + 127) * 1000 / 254;
            return v != 0;
        }
        if (c == 2u) {
            uint32_t tl = ul_wp_draw_tool[ti] % 7u;
            *lb = "SHAPE";
            str_cpy(val, N_WP_WTOOL[tl], 7);
            *ratio = (int32_t)tl * 1000 / 6;
            return cfg->custom_active == 1u;
        }
        {
            uint32_t sr = cfg->custom_active % 3u;
            *lb = "SRC";
            str_cpy(val, N_WP_SRC[sr], 7);
            *ratio = (int32_t)sr * 500;
            return sr != 0u;
        }
    } else {
        uint32_t cur = ul_wp_spec_cur[ti] & 15u;
        if (c == 0u) {
            *lb = "HARM";
            fmt_int(val, (int32_t)cur + 1);
            *ratio = (int32_t)cur * 1000 / 15;
            return 1;
        }
        if (c == 1u) {
            int32_t a = clamp((int32_t)cfg->sdraw[cur], 0, 100);
            *lb = "AMP";
            fmt_int(val, a);
            *unit = "%";
            *ratio = a * 10;
            return a > 0;
        }
        if (c == 2u) {
            uint32_t sp = ul_wp_spec_preset[ti] % 6u;
            *lb = "SHAPE";
            str_cpy(val, N_WP_STOOL[sp], 7);
            *ratio = (int32_t)sp * 1000 / 5;
            return cfg->custom_active == 2u;
        }
        {
            uint32_t sr = cfg->custom_active % 3u;
            *lb = "SRC";
            str_cpy(val, N_WP_SRC[sr], 7);
            *ratio = (int32_t)sr * 500;
            return sr != 0u;
        }
    }
}

static void ul_wave_pro_ui_knob(uint32_t g, uint32_t c, int32_t s)
{
    uint32_t ti = song.sel % NTRK;
    ul_wp_cfg_t *cfg = &ul_wp_cfg[ti];
    uint32_t sub = ul_wp_sub_pg[ti] & 3u;
    int32_t dir = s > 0 ? 1 : -1;
    int32_t step = (s > 1 || s < -1) ? s * 4 : s * 2;
    if (g != GR_WAVE_PRO || !s)
        return;
    c &= 3u;
    ul_wp_last_preset_p1[ti] = (uint8_t)(trk[ti].preset + 1u);

    if (sub == 0u) {
        if (c == 0u)      cfg->scan_mode = (uint8_t)((cfg->scan_mode + UL_WP_SCAN_N + dir) % UL_WP_SCAN_N);
        else if (c == 1u) cfg->warp_mode = (uint8_t)((cfg->warp_mode + UL_WP_WARP_N + dir) % UL_WP_WARP_N);
        else if (c == 2u) cfg->warp_amt  = (uint8_t)clamp((int32_t)cfg->warp_amt + step, 0, 100);
        else              cfg->flt_mode  = (uint8_t)((cfg->flt_mode + UL_WP_FLT_N + dir) % UL_WP_FLT_N);
    } else if (sub == 1u) {
        if (c == 0u)      cfg->tbl2   = (uint8_t)((cfg->tbl2 + WT_NALL + dir) % WT_NALL);
        else if (c == 1u) cfg->sub_fm = (uint8_t)clamp((int32_t)cfg->sub_fm + step, 0, 100);
        else if (c == 2u) cfg->pos2   = (uint8_t)clamp((int32_t)cfg->pos2 + step, 0, 127);
        else              TSEL->p[P_E0] = (int16_t)clamp((int32_t)TSEL->p[P_E0] + dir, 0, (int32_t)WT_NALL - 1);
    } else if (sub == 2u) {
        if (c == 0u) {
            ul_wp_draw_cur[ti] = (uint8_t)((ul_wp_draw_cur[ti] + 32u + (uint32_t)dir) & 31u);
        } else if (c == 1u) {
            uint32_t cur = ul_wp_draw_cur[ti] & 31u;
            int32_t dv = (s > 1 || s < -1) ? s * 6 : s * 4;
            cfg->wdraw[cur] = (int8_t)clamp((int32_t)cfg->wdraw[cur] + dv, -127, 127);
            cfg->custom_active = 1u;
            ul_wp_rebuild_wdraw(ti);
        } else if (c == 2u) {
            uint32_t tl = (ul_wp_draw_tool[ti] + 7u + (uint32_t)dir) % 7u;
            ul_wp_draw_tool[ti] = (uint8_t)tl;
            ul_wp_wdraw_preset(ti, tl);
            cfg->custom_active = (tl == 6u) ? 0u : 1u;
        } else {
            cfg->custom_active = (uint8_t)((cfg->custom_active + 3u + (uint32_t)dir) % 3u);
            if (cfg->custom_active == 1u) ul_wp_rebuild_wdraw(ti);
            else if (cfg->custom_active == 2u) ul_wp_rebuild_sdraw(ti);
        }
    } else {
        if (c == 0u) {
            ul_wp_spec_cur[ti] = (uint8_t)((ul_wp_spec_cur[ti] + 16u + (uint32_t)dir) & 15u);
        } else if (c == 1u) {
            uint32_t cur = ul_wp_spec_cur[ti] & 15u;
            cfg->sdraw[cur] = (uint8_t)clamp((int32_t)cfg->sdraw[cur] + step, 0, 100);
            cfg->custom_active = 2u;
            ul_wp_rebuild_sdraw(ti);
        } else if (c == 2u) {
            uint32_t sp = (ul_wp_spec_preset[ti] + 6u + (uint32_t)dir) % 6u;
            ul_wp_spec_preset[ti] = (uint8_t)sp;
            ul_wp_sdraw_preset(ti, sp);
            cfg->custom_active = (sp == 4u) ? 0u : 2u;
        } else {
            cfg->custom_active = (uint8_t)((cfg->custom_active + 3u + (uint32_t)dir) % 3u);
            if (cfg->custom_active == 1u) ul_wp_rebuild_wdraw(ti);
            else if (cfg->custom_active == 2u) ul_wp_rebuild_sdraw(ti);
        }
    }
    ui.force = 1;
}

static void ul_wave_pro_glo_knob(uint32_t c, int32_t s)
{
    uint32_t ti = song.sel % NTRK;
    ul_wp_cfg_t *cfg = &ul_wp_cfg[ti];
    int32_t dir = s > 0 ? 1 : -1;
    int32_t step = (s > 1 || s < -1) ? s * 4 : s * 2;
    if (!s)
        return;
    c &= 3u;
    ul_wp_last_preset_p1[ti] = (uint8_t)(trk[ti].preset + 1u);
    if (c == 0u)      cfg->tbl2   = (uint8_t)((cfg->tbl2 + WT_NALL + dir) % WT_NALL);
    else if (c == 1u) cfg->sub_fm = (uint8_t)clamp((int32_t)cfg->sub_fm + step, 0, 100);
    else if (c == 2u) cfg->pos2   = (uint8_t)clamp((int32_t)cfg->pos2 + step, 0, 127);
    else              ul_wp_sub_pg[ti] = (uint8_t)((ul_wp_sub_pg[ti] + 4u + (uint32_t)dir) & 3u);
    ui.force = 1;
}

static int32_t ul_wp_eval_preview_sample(uint32_t ti, uint32_t table, uint32_t fi, uint32_t ph, const ul_wp_cfg_t *cfg)
{
    uint32_t amt = cfg->warp_amt > 100u ? 100u : cfg->warp_amt;
    int32_t win_q15 = 32767;
    uint32_t ph_w = ul_wp_warp_phase(ph, cfg->warp_mode, amt, &win_q15);
    int32_t y = 0;

    if (win_q15 > 0) {
        if (cfg->custom_active != 0u) {
            y = ul_wp_custom_sample(ti, ph_w);
        } else if (wt_have == (int32_t)(table % WT_NALL)) {
            uint32_t k0 = (ph_w >> 22) & 1023u;
            uint32_t k1 = (k0 + 1u) & 1023u;
            int32_t t = (int32_t)((ph_w >> 7) & 0x7FFFu);
            const int16_t *w = wt_mip[fi % WT_NF];
            y = w[k0] + (((w[k1] - w[k0]) * t) >> 15);
        } else {
            uint32_t nh_max = WT_NH, h;
            const int16_t (*sp)[2] = wt_spec_ex(table, fi % WT_NF, &nh_max);
            uint32_t h_use = nh_max < 16u ? nh_max : 16u;
            int32_t acc = 0;
            for (h = 0; h < h_use; h++) {
                uint32_t hp = ph_w * (h + 1u);
                int32_t s = osc_sine(hp);
                int32_t c = osc_sine(hp + 0x40000000u);
                acc += ((int32_t)sp[h][0] * c + (int32_t)sp[h][1] * s) >> 15;
            }
            y = clamp(acc, -32767, 32767);
        }
    }
    y = ul_wp_warp_sample(y, ph, cfg->warp_mode, amt, win_q15, 0);
    if ((cfg->scan_mode % UL_WP_SCAN_N) == WP_SCAN_PPG_STEP) {
        int32_t y8 = (y >= 0 ? (y + 128) : (y - 128)) & ~255;
        y = (y + y8 * 3) >> 2;
    }
    return y;
}

static int32_t ul_wp_pane_w(void)
{
#ifdef UL_VIEW_H
    return (cv_w > 0u) ? (int32_t)cv_w : (ul_is_hd() ? (int32_t)ul_half_w() : 240);
#else
    return 240;
#endif
}

static void ul_wp_draw_page_tabs(int32_t W, int32_t h, uint32_t sub)
{
    static const char *const TABS[4] = {"1:3D", "2:FM", "3:WDRW", "4:SDRW"};
    uint32_t p;
    int32_t hd = (W >= 340), hd_f = (AF_S.h >= 18);
    int32_t pad = hd ? 12 : 10;
    int32_t inner_w = W - 2 * pad;
    int32_t tstep = (inner_w + 4) / 4;
    int32_t tw = tstep - 4;
    int32_t th = hd_f ? 24 : 18;
    int32_t ty = h - th - 4;
    if (h < 190)
        return;
    for (p = 0u; p < 4u; p++) {
        int32_t tx = pad + (int32_t)p * tstep;
        int on = (p == sub);
        uint16_t bg = on ? T_ACCENT : T_RAISE;
        uint16_t fg = on ? T_INK : T_TEXT;
        cv_rrect(tx, ty, tw, th, 3, bg, T_SURF);
        cv_text_in(tx + 1, ty + (th - (hd_f ? 16 : 10)) / 2, tw - 2, &AF_S, TABS[p], fg, bg);
    }
}

static void ul_wave_pro_ui_graph(uint32_t g, uint32_t c)
{
    uint32_t ti = song.sel % NTRK;
    const track_t *t = &trk[ti];
    const ul_wp_cfg_t *cfg = &ul_wp_cfg[ti];
    int32_t W = ul_wp_pane_w();
    int32_t h = (int32_t)(cv_h ? cv_h : graph_h());
    int32_t hd = (W >= 340);
    int32_t hd_f = (AF_S.h >= 18);
    int32_t pad = hd ? 12 : 10;
    int32_t inner_w = W - 2 * pad;
    int32_t hdr_div = hd ? 32 : (hd_f ? 26 : 19);
    int32_t wide = (h >= 180);
    uint32_t sub = ul_wp_sub_pg[ti] & 3u;
    uint32_t table = (uint32_t)clamp(t->p[P_E0], 0, (int32_t)WT_NALL - 1);
    int32_t pos = clamp(t->p[P_E1], 0, 127);
    uint32_t act_f = (uint32_t)((pos * (int32_t)(WT_NF - 1u) + 63) / 127);
    uint16_t tc = T_TRK(ti);
    char b[36], num[8];
    uint32_t i, s;
    (void)c;
    if (g != GR_WAVE_PRO)
        return;
    cv_oy = 0;

    if (sub == 2u) {
        /* PG 3: WAVEDRW (32-node touch-drawable waveform canvas) */
        int32_t cx = pad, cy = hdr_div + 4, cw = inner_w;
        int32_t bot_res = hd_f ? 62 : 46;
        int32_t ch = wide ? (h - cy - bot_res) : (h - cy - 4);
        int32_t mid_y = cy + ch / 2;
        int32_t half_h = (ch / 2) - 4;
        uint32_t cur = ul_wp_draw_cur[ti] & 31u;
        int act = (cfg->custom_active == 1u);

#ifdef UL_VIEW_H
        cv_text_on(pad, hd ? 6 : 4, hd ? &AF_M : &AF_S, "WAVEDRAW 32", tc, T_SURF);
        cv_text_r(W - pad, hd ? 6 : 4, hd ? &AF_M : &AF_S, act ? "ACTIVE" : "BYPASS", act ? T_ACCENT : T_DIM, T_SURF);
#else
        cv_text_on(pad, 4, &AF_S, "WAVEDRAW 32", tc, T_SURF);
        cv_text_r(W - pad, 4, &AF_S, act ? "ACTIVE" : "BYPASS", act ? T_ACCENT : T_DIM, T_SURF);
#endif
        if (hd) cv_rect(pad, hdr_div, inner_w, 1, T_RAISE);

        cv_rrect(cx, cy, cw, ch, 4, T_BG, T_SURF);
        cv_line(cx + 2, mid_y, cx + cw - 2, mid_y, T_RAISE);
        for (i = 8u; i < 32u; i += 8u) {
            int32_t gx = cx + (int32_t)(i * (uint32_t)cw / 32u);
            cv_rect(gx, cy + 3, 1, ch - 6, T_RAISE);
        }

        /* Interpolated 128-sample single-cycle curve behind nodes */
        {
            int32_t px_prev = cx + 3, py_prev = mid_y;
            for (i = 0u; i <= 64u; i++) {
                uint32_t ph = (uint32_t)(((uint64_t)i << 32) / 64u);
                int32_t yv = ul_wp_custom_sample(ti, ph);
                int32_t px = cx + 3 + (int32_t)(i * (uint32_t)(cw - 6) / 64u);
                int32_t py = clamp(mid_y - (yv * half_h) / 32768, cy + 3, cy + ch - 3);
                if (i > 0u)
                    cv_line(px_prev, py_prev, px, py, ux_mix(T_DIM, tc, 55));
                px_prev = px;
                py_prev = py;
            }
        }

        /* 32 editable nodes */
        for (i = 0u; i < 32u; i++) {
            int32_t v = clamp((int32_t)cfg->wdraw[i], -127, 127);
            int32_t nx = cx + 4 + (int32_t)(i * (uint32_t)(cw - 8) / 31u);
            int32_t ny = clamp(mid_y - (v * half_h) / 127, cy + 3, cy + ch - 3);
            int is_c = (i == cur);
            uint16_t ncol = is_c ? T_ACCENT : tc;
            cv_line(nx, mid_y, nx, ny, ux_mix(T_BG, ncol, is_c ? 90 : 45));
            cv_rect(nx - (is_c ? 2 : 1), ny - (is_c ? 2 : 1), is_c ? 5 : 3, is_c ? 5 : 3, ncol);
        }

        if (wide) {
            static const char *const BTNS[4] = {"CLR", "RST", "RND", "INV"};
            int32_t bh = hd_f ? 24 : 18;
            int32_t by = cy + ch + 6;
            int32_t bstep = (inner_w + 4) / 4;
            int32_t bw = bstep - 4;
            for (i = 0u; i < 4u; i++) {
                int32_t bx = pad + (int32_t)i * bstep;
                cv_rrect(bx, by, bw, bh, 3, T_RAISE, T_SURF);
                cv_text_in(bx + 1, by + (bh - (hd_f ? 16 : 10)) / 2, bw - 2, &AF_S, BTNS[i], T_TEXT, T_RAISE);
            }
            cv_text_on(pad, h - (hd_f ? 22 : 16), &AF_S, "DRAG WAVE | KN1:NODE KN2:VAL", T_DIM, T_SURF);
        }
        return;
    }

    if (sub == 3u) {
        /* PG 4: SPECDRW (16-harmonic additive spectrum painter) */
        int32_t cx = pad, cy = hdr_div + 4, cw = inner_w;
        int32_t bot_res = hd_f ? 62 : 46;
        int32_t ch = wide ? (h - cy - bot_res) : (h - cy - 4);
        int32_t bot_y = cy + ch - 5;
        int32_t bar_h = ch - 12;
        int32_t bstep = (cw - 12) / 16;
        int32_t bw = bstep > 4 ? (bstep - 3) : 10;
        int32_t bx0 = cx + (cw - (16 * bstep - 3)) / 2;
        uint32_t cur = ul_wp_spec_cur[ti] & 15u;
        int act = (cfg->custom_active == 2u);

#ifdef UL_VIEW_H
        cv_text_on(pad, hd ? 6 : 4, hd ? &AF_M : &AF_S, "SPECDRAW 16", tc, T_SURF);
        cv_text_r(W - pad, hd ? 6 : 4, hd ? &AF_M : &AF_S, act ? "ACTIVE" : "BYPASS", act ? T_ACCENT : T_DIM, T_SURF);
#else
        cv_text_on(pad, 4, &AF_S, "SPECDRAW 16", tc, T_SURF);
        cv_text_r(W - pad, 4, &AF_S, act ? "ACTIVE" : "BYPASS", act ? T_ACCENT : T_DIM, T_SURF);
#endif
        if (hd) cv_rect(pad, hdr_div, inner_w, 1, T_RAISE);

        cv_rrect(cx, cy, cw, ch, 4, T_BG, T_SURF);
        cv_line(cx + 4, cy + ch / 2, cx + cw - 4, cy + ch / 2, T_RAISE);
        for (i = 0u; i < 16u; i++) {
            int32_t amp = clamp((int32_t)cfg->sdraw[i], 0, 100);
            int32_t bh = (amp > 0) ? clamp((amp * bar_h) / 100, 3, bar_h) : 2;
            int32_t bx = bx0 + (int32_t)i * bstep;
            int32_t by = bot_y - bh;
            int is_c = (i == cur);
            uint16_t bcol = is_c ? T_ACCENT : ((i & 1u) ? T_THEME : tc);
            cv_rect(bx, by, bw, bh, bcol);
            if (is_c)
                cv_rect(bx, bot_y + 2, bw, 2, T_ACCENT);
        }

        if (wide) {
            static const char *const BTNS[4] = {"SAW", "SQR", "TRI", "PLS"};
            int32_t bh = hd_f ? 24 : 18;
            int32_t by = cy + ch + 6;
            int32_t bstep_b = (inner_w + 4) / 4;
            int32_t bw_b = bstep_b - 4;
            for (i = 0u; i < 4u; i++) {
                int32_t bx = pad + (int32_t)i * bstep_b;
                uint16_t bg = (ul_wp_spec_preset[ti] % 6u == i && act) ? T_ACCENT : T_RAISE;
                uint16_t fg = (bg == T_ACCENT) ? T_INK : T_TEXT;
                cv_rrect(bx, by, bw_b, bh, 3, bg, T_SURF);
                cv_text_in(bx + 1, by + (bh - (hd_f ? 16 : 10)) / 2, bw_b - 2, &AF_S, BTNS[i], fg, bg);
            }
            cv_text_on(pad, h - (hd_f ? 22 : 16), &AF_S, "PAINT H1..16 | KN1:H KN2:%", T_DIM, T_SURF);
        }
        return;
    }

    /* PG 1 & PG 2: Header: Table index/name (or Custom mode) + Active Scan badge */
    if (cfg->custom_active != 0u) {
        str_cpy(b, (cfg->custom_active == 1u) ? "CUSTOM WAVEDRW" : "CUSTOM SPECDRW", sizeof b);
    } else {
        b[0] = '#';
        b[1] = (char)('0' + (table / 10u));
        b[2] = (char)('0' + (table % 10u));
        b[3] = ' ';
        str_cpy(b + 4, WT_ALL_NAMES[table], sizeof b - 4);
    }
#ifdef UL_VIEW_H
    cv_text_on(pad, hd ? 6 : 4, hd ? &AF_M : &AF_S, b, cfg->custom_active ? T_ACCENT : tc, T_SURF);
    str_cpy(b, N_WP_SCAN[cfg->scan_mode % UL_WP_SCAN_N], sizeof b);
    cv_text_r(W - pad, hd ? 6 : 4, hd ? &AF_M : &AF_S, b, cfg->scan_mode ? T_ACCENT : T_MID, T_SURF);
#else
    cv_text_on(pad, 4, &AF_S, b, cfg->custom_active ? T_ACCENT : tc, T_SURF);
    str_cpy(b, N_WP_SCAN[cfg->scan_mode % UL_WP_SCAN_N], sizeof b);
    cv_text_r(W - pad, 4, &AF_S, b, cfg->scan_mode ? T_ACCENT : T_MID, T_SURF);
#endif
    if (hd) cv_rect(pad, hdr_div, inner_w, 1, T_RAISE);

    if (wide) {
        /* Top box: 3D Waterfall Stack (7 stacked perspective wavetable slices) */
        int32_t wf_x = pad, wf_y = hdr_div + 4, wf_w = inner_w;
        int32_t wf_h = hd ? 168 : 92;
        int32_t foot_h = hd_f ? 28 : 22;
        int32_t sl_x = pad, sl_y = wf_y + wf_h + 8, sl_w = inner_w;
        int32_t sl_h = h - sl_y - foot_h;
        int32_t mid_y, px_prev, py_prev;
        if (sl_h < 48) sl_h = 48;
        cv_rrect(wf_x, wf_y, wf_w, wf_h, 4, T_BG, T_SURF);
        cv_text_on(wf_x + 6, wf_y + 4, &AF_S, cfg->custom_active ? "CUSTOM CYCLE" : "3D WATERFALL", T_DIM, T_BG);
        for (s = 0; s < 7u; s++) {
            uint32_t f_idx = (s * (WT_NF - 1u)) / 6u;
            int is_sel = (f_idx == act_f) || (s == (uint32_t)((pos * 6 + 63) / 127));
            int32_t sx0 = wf_x + 12 + (int32_t)(6u - s) * (hd ? 9 : 5);
            int32_t sw = wf_w - 24 - (int32_t)(6u - s) * (hd ? 10 : 6);
            int32_t y_span = (wf_h - (hd_f ? 34 : 28)) / 6;
            int32_t base_y = wf_y + (hd_f ? 32 : 24) + (int32_t)s * y_span;
            int32_t amp_wf = hd ? 16 : 9;
            px_prev = sx0;
            py_prev = base_y;
            uint16_t col = is_sel ? T_ACCENT : ux_mix(T_DIM, tc, (int32_t)(25u + s * 10u));
            for (i = 0; i <= 28u; i++) {
                uint32_t ph = (uint32_t)(((uint64_t)i << 32) / 28u);
                int32_t yv = ul_wp_eval_preview_sample(ti, table, f_idx, ph, cfg);
                int32_t px = sx0 + (int32_t)(i * (uint32_t)sw / 28u);
                int32_t py = clamp(base_y - (yv * amp_wf) / 32768, wf_y + (hd_f ? 22 : 14), wf_y + wf_h - 4);
                if (i > 0u)
                    cv_line(px_prev, py_prev, px, py, col);
                px_prev = px;
                py_prev = py;
            }
        }

        /* Bottom box: Active Wave Slice w/ Warp + PPG Step preview */
        mid_y = sl_y + sl_h / 2 + (hd_f ? 8 : 4);
        px_prev = sl_x + 8;
        py_prev = mid_y;
        cv_rrect(sl_x, sl_y, sl_w, sl_h, 4, T_BG, T_SURF);
        if (cfg->custom_active != 0u) {
            str_cpy(b, (cfg->custom_active == 1u) ? "WAVEDRW" : "SPECDRW", sizeof b);
        } else {
            str_cpy(b, "SLICE F", sizeof b);
            fmt_int(num, (int32_t)act_f + 1);
            str_cpy(b + 7, num, sizeof b - 7);
        }
        cv_text_on(sl_x + 6, sl_y + 4, &AF_S, b, T_TEXT, T_BG);
        if (cfg->warp_mode && cfg->warp_amt) {
            str_cpy(b, N_WP_WARP[cfg->warp_mode % UL_WP_WARP_N], sizeof b);
            str_cpy(b + str_len(b), " ", sizeof b - str_len(b));
            fmt_int(num, cfg->warp_amt);
            str_cpy(b + str_len(b), num, sizeof b - str_len(b));
            str_cpy(b + str_len(b), "%", sizeof b - str_len(b));
        } else {
            str_cpy(b, "POS ", sizeof b);
            fmt_int(num, (pos * 100 + 63) / 127);
            str_cpy(b + 4, num, sizeof b - 4);
            str_cpy(b + str_len(b), "%", sizeof b - str_len(b));
        }
        cv_text_r(sl_x + sl_w - 6, sl_y + 4, &AF_S, b, T_THEME, T_BG);
        cv_line(sl_x + 6, mid_y, sl_x + sl_w - 6, mid_y, T_RAISE);
        {
            int32_t amp_s = sl_h / 2 - (hd_f ? 22 : 14);
            if (amp_s < 10) amp_s = 10;
            for (i = 0; i <= 52u; i++) {
                uint32_t ph = (uint32_t)(((uint64_t)i << 32) / 52u);
                int32_t yv = ul_wp_eval_preview_sample(ti, table, act_f, ph, cfg);
                int32_t px = sl_x + 8 + (int32_t)(i * (uint32_t)(sl_w - 16) / 52u);
                int32_t py = clamp(mid_y - (yv * amp_s) / 32768, sl_y + (hd_f ? 24 : 18), sl_y + sl_h - 4);
                if (i > 0u)
                    cv_line_t(px_prev, py_prev, px, py, tc, 2);
                px_prev = px;
                py_prev = py;
            }
        }
        cv_text_on(pad, h - (hd_f ? 22 : 18), &AF_S, "DRAG X:POS Y:WARP | TAP:PAGE", T_DIM, T_SURF);
    } else {
        /* Compact Wave Slice view */
        int32_t sl_x = pad, sl_y = hdr_div + 3, sl_w = inner_w, sl_h = h - sl_y - 4;
        int32_t mid_y = sl_y + sl_h / 2;
        int32_t px_prev = sl_x + 6, py_prev = mid_y;
        cv_rrect(sl_x, sl_y, sl_w, sl_h, 4, T_BG, T_SURF);
        cv_line(sl_x + 6, mid_y, sl_x + sl_w - 6, mid_y, T_RAISE);
        for (i = 0; i <= 48u; i++) {
            uint32_t ph = (uint32_t)(((uint64_t)i << 32) / 48u);
            int32_t yv = ul_wp_eval_preview_sample(ti, table, act_f, ph, cfg);
            int32_t px = sl_x + 6 + (int32_t)(i * (uint32_t)(sl_w - 12) / 48u);
            int32_t py = clamp(mid_y - (yv * (sl_h / 2 - 6)) / 32768, sl_y + 4, sl_y + sl_h - 4);
            if (i > 0u)
                cv_line_t(px_prev, py_prev, px, py, tc, 2);
            px_prev = px;
            py_prev = py;
        }
    }
}

static void ul_wave_pro_ui_graph_right(uint32_t g, uint32_t c)
{
    uint32_t ti = song.sel % NTRK;
    const track_t *t = &trk[ti];
    const ul_wp_cfg_t *cfg = &ul_wp_cfg[ti];
    int32_t W = ul_wp_pane_w();
    int32_t h = (int32_t)(cv_h ? cv_h : graph_h());
    int32_t hd = (W >= 340);
    int32_t hd_f = (AF_S.h >= 18);
    int32_t pad = hd ? 12 : 10;
    int32_t inner_w = W - 2 * pad;
    int32_t hdr_div = hd ? 32 : 22;
    uint32_t table = (uint32_t)clamp(t->p[P_E0], 0, (int32_t)WT_NALL - 1);
    int32_t pos = clamp(t->p[P_E1], 0, 127);
    uint32_t act_f = (uint32_t)((pos * (int32_t)(WT_NF - 1u) + 63) / 127);
    uint32_t sub = ul_wp_sub_pg[ti] & 3u;
    uint32_t nh_max = WT_NH, k;
    const int16_t (*sp)[2] = wt_spec_ex(table, act_f, &nh_max);
    char b[36], num[8];
    (void)c;
    if (g != GR_WAVE_PRO)
        return;
    cv_oy = 0;
    cv_bg = T_SURF;

    if (sub == 2u || sub == 3u) {
        /* PG 3 & PG 4 Right Panel: Custom 128-sample Cycle Preview + Apply + Quick Presets + P1..P4 */
        int32_t px = pad, py = hdr_div + 5, pw = inner_w;
        int32_t ph_h = (h >= 200) ? (hd ? 168 : 90) : clamp(h - py - 10, 44, 90);
        int32_t mid_y = py + ph_h / 2;
        int32_t px_prev = px + 6, py_prev = mid_y;
        uint16_t tc = T_TRK(ti);
        int is_w = (sub == 2u);
        int is_act = (cfg->custom_active == (is_w ? 1u : 2u));

#ifdef UL_VIEW_H
        cv_text_on(pad, hd ? 6 : 5, hd ? &AF_M : &AF_S, is_w ? "CUSTOM WT (128)" : "IDFT WAVEFORM", T_THEME, T_SURF);
        cv_text_r(W - pad, hd ? 6 : 5, hd ? &AF_M : &AF_S, N_WP_SRC[cfg->custom_active % 3u],
                  cfg->custom_active ? T_ACCENT : T_MID, T_SURF);
#else
        cv_text_on(pad, 5, &AF_S, is_w ? "CUSTOM WT (128)" : "IDFT WAVEFORM", T_THEME, T_SURF);
        cv_text_r(W - pad, 5, &AF_S, N_WP_SRC[cfg->custom_active % 3u],
                  cfg->custom_active ? T_ACCENT : T_MID, T_SURF);
#endif
        cv_rect(pad, hdr_div, inner_w, 1, T_RAISE);

        cv_rrect(px, py, pw, ph_h, 4, T_BG, T_SURF);
        cv_line(px + 6, mid_y, px + pw - 6, mid_y, T_RAISE);
        for (k = 0u; k <= 52u; k++) {
            uint32_t ph = (uint32_t)(((uint64_t)k << 32) / 52u);
            int32_t yv = ul_wp_eval_preview_sample(ti, table, act_f, ph, cfg);
            int32_t x = px + 6 + (int32_t)(k * (uint32_t)(pw - 12) / 52u);
            int32_t y = clamp(mid_y - (yv * (ph_h / 2 - 8)) / 32768, py + 4, py + ph_h - 4);
            if (k > 0u)
                cv_line_t(px_prev, py_prev, x, y, tc, 2);
            px_prev = x;
            py_prev = y;
        }

        if (h >= 200) {
            int32_t ay = py + ph_h + 8;
            int32_t ah = hd_f ? 32 : 24;
            int32_t qy = ay + ah + 8;
            int32_t qh = hd_f ? 28 : 22;
            cv_rrect(pad, ay, inner_w, ah, 3, is_act ? T_ACCENT : T_RAISE, T_SURF);
            cv_text_in(pad + 2, ay + (ah - (hd_f ? 16 : 10)) / 2, inner_w - 4, &AF_S,
                       is_act ? (is_w ? "WAVEDRW ACTIVE (TAP:TBL)" : "SPECDRW ACTIVE (TAP:TBL)")
                              : (is_w ? "APPLY WAVEDRW" : "APPLY SPECDRW"),
                       is_act ? T_INK : T_TEXT, is_act ? T_ACCENT : T_RAISE);

            if (is_w) {
                static const char *const QB[4] = {"SIN", "SAW", "SQR", "TRI"};
                int32_t qstep = (inner_w + 6) / 4;
                int32_t qw = qstep - 6;
                for (k = 0u; k < 4u; k++) {
                    int32_t bx = pad + (int32_t)k * qstep;
                    cv_rrect(bx, qy, qw, qh, 3, T_BG, T_SURF);
                    cv_text_in(bx + 1, qy + (qh - (hd_f ? 16 : 10)) / 2, qw - 2, &AF_S, QB[k], T_TEXT, T_BG);
                }
            } else {
                int32_t hw = (inner_w - 8) / 2;
                cv_rrect(pad, qy, hw, qh, 3, T_BG, T_SURF);
                cv_text_in(pad + 2, qy + (qh - (hd_f ? 16 : 10)) / 2, hw - 4, &AF_S, "CLR HARM", T_TEXT, T_BG);
                cv_rrect(pad + hw + 8, qy, inner_w - hw - 8, qh, 3, T_BG, T_SURF);
                cv_text_in(pad + hw + 10, qy + (qh - (hd_f ? 16 : 10)) / 2, inner_w - hw - 12, &AF_S, "RND HARM", T_TEXT, T_BG);
            }
            ul_wp_draw_page_tabs(W, h, sub);
        }
        return;
    }

#ifdef UL_VIEW_H
    cv_text_on(pad, hd ? 6 : 5, hd ? &AF_M : &AF_S, "16-HARM SPECTRUM", T_THEME, T_SURF);
    cv_text_r(W - pad, hd ? 6 : 5, hd ? &AF_M : &AF_S, N_WP_FLT[cfg->flt_mode % UL_WP_FLT_N], cfg->flt_mode ? T_ACCENT : T_MID, T_SURF);
#else
    cv_text_on(pad, 5, &AF_S, "16-HARM SPECTRUM", T_THEME, T_SURF);
    cv_text_r(W - pad, 5, &AF_S, N_WP_FLT[cfg->flt_mode % UL_WP_FLT_N], cfg->flt_mode ? T_ACCENT : T_MID, T_SURF);
#endif
    cv_rect(pad, hdr_div, inner_w, 1, T_RAISE);

    /* 16-bar Harmonic Analyzer Box */
    {
        int32_t hx = pad, hy = hdr_div + 5, hw = inner_w;
        int32_t hh = (h >= 200) ? (hd ? 176 : 94) : clamp(h - hy - 10, 44, 94);
        int32_t bstep = (hw - 12) / 16;
        int32_t bw = bstep > 4 ? (bstep - 3) : 9;
        int32_t bx0 = hx + (hw - (16 * bstep - 3)) / 2;
        cv_rrect(hx, hy, hw, hh, 4, T_BG, T_SURF);
        for (k = 0; k < 16u; k++) {
            int32_t mag;
            if (cfg->custom_active == 2u) {
                mag = (int32_t)clamp((int32_t)cfg->sdraw[k], 0, 100) * 280;
            } else {
                int32_t re = (k < nh_max && sp) ? sp[k][0] : 0;
                int32_t im = (k < nh_max && sp) ? sp[k][1] : 0;
                int32_t are = re < 0 ? -re : re;
                int32_t aim = im < 0 ? -im : im;
                mag = (are > aim) ? (are + (aim >> 1)) : (aim + (are >> 1));
            }
            int32_t bh = clamp((mag * (hh - 14)) / 28000, 2, hh - 14);
            int32_t bx = bx0 + (int32_t)k * bstep;
            int32_t by = hy + hh - 6 - bh;
            uint16_t bcol = (k == 0u) ? T_ACCENT : ((k & 1u) ? T_THEME : T_TRK(ti));
            cv_rect(bx, by, bw, bh, bcol);
        }

        /* Secondary Parameter Status Cards (TBL2, SUBFM, POS2) */
        if (h >= 200) {
            int32_t rh = hd_f ? 34 : 24;
            int32_t rstep = hd_f ? 40 : 28;
            int32_t ry = hy + hh + 8;
            int32_t ty = (rh - (hd_f ? 16 : 10)) / 2;
            int32_t bar_x = pad + (hd_f ? 128 : 92);
            int32_t bar_w = inner_w - (hd_f ? 186 : 134);
            cv_rrect(pad, ry, inner_w, rh, 3, T_BG, T_SURF);
            cv_text_on(pad + 6, ry + ty, &AF_S, "TBL2:", T_MID, T_BG);
            cv_text_on(pad + (hd_f ? 64 : 46), ry + ty, &AF_S, WT_ALL_NAMES[cfg->tbl2 % WT_NALL],
                       cfg->scan_mode == WP_SCAN_UPPER_SUB ? T_ACCENT : T_TEXT, T_BG);
            str_cpy(b, "P2:", sizeof b);
            fmt_int(num, ((int32_t)cfg->pos2 * 100 + 63) / 127);
            str_cpy(b + 3, num, sizeof b - 3);
            str_cpy(b + str_len(b), "%", sizeof b - str_len(b));
            cv_text_r(pad + inner_w - 6, ry + ty, &AF_S, b, cfg->scan_mode == WP_SCAN_UPPER_SUB ? T_ACCENT : T_DIM, T_BG);

            ry += rstep;
            cv_rrect(pad, ry, inner_w, rh, 3, T_BG, T_SURF);
            cv_text_on(pad + 6, ry + ty, &AF_S, "SUB>POS FM", cfg->sub_fm ? T_TEXT : T_MID, T_BG);
            cv_rrect(bar_x, ry + (rh - 8) / 2, bar_w, 8, 2, T_RAISE, T_BG);
            if (cfg->sub_fm)
                cv_rrect(bar_x, ry + (rh - 8) / 2, clamp((int32_t)cfg->sub_fm * bar_w / 100, 3, bar_w), 8, 2, T_ACCENT, T_RAISE);
            fmt_int(b, cfg->sub_fm);
            str_cpy(b + str_len(b), "%", sizeof b - str_len(b));
            cv_text_r(pad + inner_w - 6, ry + ty, &AF_S, b, cfg->sub_fm ? T_ACCENT : T_DIM, T_BG);

            ry += rstep;
            cv_rrect(pad, ry, inner_w, rh, 3, T_BG, T_SURF);
            cv_text_on(pad + 6, ry + ty, &AF_S, "WARP:", T_MID, T_BG);
            cv_text_on(pad + (hd_f ? 68 : 48), ry + ty, &AF_S, N_WP_WARP[cfg->warp_mode % UL_WP_WARP_N],
                       cfg->warp_mode ? T_THEME : T_DIM, T_BG);
            cv_text_r(pad + inner_w - 6, ry + ty, &AF_S, N_WP_FLT[cfg->flt_mode % UL_WP_FLT_N],
                      cfg->flt_mode ? T_ACCENT : T_TEXT, T_BG);

            ul_wp_draw_page_tabs(W, h, sub);
        }
    }
}

static int ul_wave_pro_touch_kind(int32_t kind, int32_t rx, int32_t ry, int32_t gw, int32_t gh)
{
    uint32_t ti = song.sel % NTRK;
    ul_wp_cfg_t *cfg = &ul_wp_cfg[ti];
    uint32_t sub = ul_wp_sub_pg[ti] & 3u;
    int32_t area_w = (gw >= 480) ? (gw / 2) : ((gw >= 360) ? 240 : gw);
    int32_t hd = (area_w >= 340);
    int32_t hd_f = (AF_S.h >= 18);
    int32_t pad = hd ? 12 : 10;
    int32_t inner_w = area_w - 2 * pad;
    int32_t hdr_div = hd ? 32 : (hd_f ? 26 : 19);
    if (gw <= 0 || gh <= 0 || rx < 0 || rx >= gw || ry < 0 || ry >= gh)
        return 0;

    ul_wp_last_preset_p1[ti] = (uint8_t)(trk[ti].preset + 1u);

    /* Right panel in split mode: PG 1..4 tabs + page-specific controls */
    if (gw >= 360 && rx >= area_w) {
        int32_t lx = rx - area_w;
        int32_t r_hdr_div = hd ? 32 : 22;
        int32_t th = hd_f ? 24 : 18;
        if (kind == 0 && gh >= 190 && ry >= gh - th - 8) {
            int32_t tstep = (inner_w + 4) / 4;
            uint32_t p;
            for (p = 0u; p < 4u; p++) {
                int32_t tx = pad + (int32_t)p * tstep;
                if (lx >= tx && lx < tx + tstep) {
                    ul_wp_sub_pg[ti] = (uint8_t)p;
                    ul_wp_touch_last_node[ti] = -1;
                    ui.force = 1;
                    return 1;
                }
            }
            return 1;
        }
        if (sub == 2u || sub == 3u) {
            int32_t py = r_hdr_div + 5;
            int32_t ph_h = (gh >= 200) ? (hd ? 168 : 90) : clamp(gh - py - 10, 44, 90);
            int32_t ay = py + ph_h + 8;
            int32_t ah = hd_f ? 32 : 24;
            int32_t qy = ay + ah + 8;
            int32_t qh = hd_f ? 28 : 22;
            if (kind == 0 && ry >= ay && ry <= ay + ah + 2) {
                uint8_t target = (sub == 2u) ? 1u : 2u;
                cfg->custom_active = (cfg->custom_active == target) ? 0u : target;
                if (cfg->custom_active == 1u) ul_wp_rebuild_wdraw(ti);
                else if (cfg->custom_active == 2u) ul_wp_rebuild_sdraw(ti);
                ui.force = 1;
                return 1;
            }
            if (kind == 0 && ry >= qy && ry <= qy + qh + 2) {
                if (sub == 2u) {
                    int32_t qstep = (inner_w + 6) / 4;
                    uint32_t k = (uint32_t)clamp((lx - pad) / qstep, 0, 3);
                    ul_wp_wdraw_preset(ti, k);
                    cfg->custom_active = 1u;
                } else {
                    if (lx < pad + inner_w / 2) ul_wp_sdraw_preset(ti, 4u);
                    else { ul_wp_sdraw_preset(ti, 5u); cfg->custom_active = 2u; }
                }
                ui.force = 1;
                return 1;
            }
            return 1;
        }
        {
            int32_t hy = r_hdr_div + 5, hh = (gh >= 200) ? (hd ? 176 : 94) : clamp(gh - hy - 10, 44, 94);
            int32_t rh = hd_f ? 34 : 24, rstep = hd_f ? 40 : 28;
            int32_t ry1 = hy + hh + 8;
            int32_t ry2 = ry1 + rstep;
            int32_t ry3 = ry2 + rstep;
            int32_t bar_x = pad + (hd_f ? 128 : 92);
            int32_t bar_w = inner_w - (hd_f ? 186 : 134);
            if (ry >= ry2 && ry < ry2 + rh + 4 && lx >= bar_x - 4 && lx <= pad + inner_w) {
                cfg->sub_fm = (uint8_t)clamp((lx - bar_x) * 100 / (bar_w > 0 ? bar_w : 80), 0, 100);
                ui.force = 1;
                return 1;
            }
            if (kind == 0 && ry >= ry3 && ry < ry3 + rh + 4) {
                cfg->warp_mode = (uint8_t)((cfg->warp_mode + 1u) % UL_WP_WARP_N);
                ui.force = 1;
                return 1;
            }
        }
        return 1;
    }

    /* Left/main graph area */
    {
        int32_t wide = (gh >= 180);

        if (sub == 2u) {
            int32_t cy = hdr_div + 4, bot_res = hd_f ? 62 : 46;
            int32_t ch = wide ? (gh - cy - bot_res) : (gh - cy - 4);
            /* PG 3: WAVEDRW buttons + 32-node touch-drawable waveform canvas */
            if (wide && kind == 0 && ry >= cy + ch + 4 && ry <= gh - (hd_f ? 22 : 16)) {
                int32_t bstep = (inner_w + 4) / 4;
                int32_t btn = clamp((rx - pad) / bstep, 0, 3);
                if (btn == 0)      { ul_wp_wdraw_preset(ti, 6u); }
                else if (btn == 1) { ul_wp_wdraw_preset(ti, 0u); cfg->custom_active = 1u; }
                else if (btn == 2) { ul_wp_wdraw_preset(ti, 4u); cfg->custom_active = 1u; }
                else               { ul_wp_wdraw_preset(ti, 5u); cfg->custom_active = 1u; }
                ui.force = 1;
                return 1;
            }
            {
                int32_t mid_y = cy + ch / 2;
                int32_t half_h = (ch / 2) - 4;
                int32_t idx = clamp(((rx - pad) * 32) / (inner_w > 16 ? inner_w : area_w), 0, 31);
                int32_t val = clamp(((mid_y - ry) * 127) / (half_h > 4 ? half_h : 4), -127, 127);
                int32_t prev = (kind == 1 && ul_wp_touch_last_node[ti] >= 0 && ul_wp_touch_last_node[ti] < 32)
                             ? (int32_t)ul_wp_touch_last_node[ti] : idx;
                if (prev == idx) {
                    cfg->wdraw[idx] = (int8_t)val;
                } else {
                    int32_t v0 = cfg->wdraw[prev], step_i = (idx > prev) ? 1 : -1;
                    int32_t span = (idx > prev) ? (idx - prev) : (prev - idx);
                    int32_t j = prev;
                    for (;;) {
                        int32_t d = (j > prev) ? (j - prev) : (prev - j);
                        cfg->wdraw[j] = (int8_t)clamp(v0 + ((val - v0) * d) / span, -127, 127);
                        if (j == idx) break;
                        j += step_i;
                    }
                }
                ul_wp_touch_last_node[ti] = (int8_t)idx;
                ul_wp_draw_cur[ti] = (uint8_t)idx;
                cfg->custom_active = 1u;
                ul_wp_rebuild_wdraw(ti);
                ui.force = 1;
                return 1;
            }
        }

        if (sub == 3u) {
            int32_t cy = hdr_div + 4, bot_res = hd_f ? 62 : 46;
            int32_t ch = wide ? (gh - cy - bot_res) : (gh - cy - 4);
            /* PG 4: SPECDRW preset buttons + 16-bar harmonic painter */
            if (wide && kind == 0 && ry >= cy + ch + 4 && ry <= gh - (hd_f ? 22 : 16)) {
                int32_t bstep = (inner_w + 4) / 4;
                uint32_t btn = (uint32_t)clamp((rx - pad) / bstep, 0, 3);
                ul_wp_spec_preset[ti] = (uint8_t)btn;
                ul_wp_sdraw_preset(ti, btn);
                cfg->custom_active = 2u;
                ui.force = 1;
                return 1;
            }
            {
                int32_t bot_y = cy + ch - 5;
                int32_t bar_h = ch - 12;
                int32_t k = clamp(((rx - (pad + 4)) * 16) / (inner_w > 12 ? inner_w - 8 : area_w), 0, 15);
                int32_t amp = clamp(((bot_y - ry) * 100) / (bar_h > 6 ? bar_h : 6), 0, 100);
                int32_t prev = (kind == 1 && ul_wp_touch_last_node[ti] >= 0 && ul_wp_touch_last_node[ti] < 16)
                             ? (int32_t)ul_wp_touch_last_node[ti] : k;
                if (prev == k) {
                    cfg->sdraw[k] = (uint8_t)amp;
                } else {
                    int32_t a0 = cfg->sdraw[prev], step_i = (k > prev) ? 1 : -1;
                    int32_t span = (k > prev) ? (k - prev) : (prev - k);
                    int32_t j = prev;
                    for (;;) {
                        int32_t d = (j > prev) ? (j - prev) : (prev - j);
                        cfg->sdraw[j] = (uint8_t)clamp(a0 + ((amp - a0) * d) / span, 0, 100);
                        if (j == k) break;
                        j += step_i;
                    }
                }
                ul_wp_touch_last_node[ti] = (int8_t)k;
                ul_wp_spec_cur[ti] = (uint8_t)k;
                cfg->custom_active = 2u;
                ul_wp_rebuild_sdraw(ti);
                ui.force = 1;
                return 1;
            }
        }

        /* PG 1 & PG 2: tap footer to cycle page, or scrub POS/WARP */
        if (kind == 0 && wide && ry >= gh - (hd_f ? 26 : 20)) {
            ul_wp_sub_pg[ti] = (uint8_t)((ul_wp_sub_pg[ti] + 1u) & 3u);
            ui.force = 1;
            return 1;
        }
        {
            int32_t pos = clamp(((rx - pad) * 127) / (inner_w > 20 ? inner_w : area_w), 0, 127);
            int32_t wamt = clamp(((gh - 20 - ry) * 100) / (gh > 40 ? gh - 40 : gh), 0, 100);
            trk[ti].p[P_E1] = (int16_t)pos;
            cfg->warp_amt = (uint8_t)wamt;
            if (cfg->warp_mode == WP_WARP_NONE && wamt > 5)
                cfg->warp_mode = WP_WARP_FORMANT;
            ui.force = 1;
            return 1;
        }
    }
}

static int ul_wave_pro_touch(int32_t rx, int32_t ry, int32_t gw, int32_t gh)
{
    return ul_wave_pro_touch_kind(0, rx, ry, gw, gh);
}

static int ul_wave_pro_ui_touch(uint32_t g, int32_t kind, int32_t x, int32_t y)
{
    uint32_t ti = song.sel % NTRK;
    int32_t gx = (int32_t)ul_lay.graph_x;
    int32_t gy = (int32_t)ul_lay.graph_y;
    int32_t gw = (int32_t)(ul_lay.graph_w ? ul_lay.graph_w : 240u);
    int32_t gh = (int32_t)(ul_lay.graph_h ? ul_lay.graph_h : graph_h());
    if (g != GR_WAVE_PRO)
        return 0;
    if (kind == 2) {
        ul_wp_touch_last_node[ti] = -1;
        ui.force = 1;
        return 1;
    }
    if (kind == 0)
        ul_wp_touch_last_node[ti] = -1;
    return ul_wave_pro_touch_kind(kind, x - gx, y - gy, gw, gh);
}

#endif /* T_SURF && !UL_WAVE_PRO_DSP_ONLY && !UL_WAVE_PRO_UI_DONE */
