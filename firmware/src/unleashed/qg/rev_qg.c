/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
 * Copyright (C) 2026 Frederic Valente (@fvalente), Guillermo Lauria (Quantum GammaWave)
 * Adapted for Felucca Unleashed (G_RTYPE 6 SHIMR, 7 RESO, 8 CLOUD). */
#ifndef UNLEASHED_QG_REV_H
#define UNLEASHED_QG_REV_H

#define QG_SH_LEN  2048u
#define QG_RS_LEN  1024u
#if !defined(__PI32V2__)
#include "../ul_wave3_bridge.h"
#include "../dsp_float.h"
#define QG_CL_LEN  32768u
#define QG_CL_BACK (QG_CL_LEN - 12000u - 2048u)
#else
#define QG_CL_LEN  16384u
#define QG_CL_BACK (QG_CL_LEN - 6000u - 1024u)
#endif
#define QG_CL_N    12u
#define QG_CL_WMAX 320
#define QG_CL_AA   20680
#define QG_CL_GQ   17812

static int16_t qg_shim_buf[QG_SH_LEN];
static int16_t qg_reso_buf[4u * QG_RS_LEN];
static int16_t qg_cloud_buf[QG_CL_LEN];
static int16_t qg_rm_comb[1116 + 1188 + 1277 + 1356];
static int16_t qg_rm_ap[556 + 441];
#if !defined(__PI32V2__)
static int16_t qgr_vn_buf[1024];
static uint16_t qgr_vn_w;
static struct {
    float line[4][4096];
    float shim[4096];
    float lp[4];
    float hp_x, hp_y, sh_hp_x, sh_hp_y;
    uint32_t w[4], sh_w;
    float sh_ph;
} qgr_f32;
#endif

typedef struct {
    uint32_t pos, inc;
    uint16_t len, age;
    int16_t pl, pr;
} qg_cl_grain_t;

static struct {
    /* Private ROOM network for SHIMR & CLOUD (no contention with stock ROOM/HALL/PLATE) */
    uint16_t ci[4], ai[2];
    int32_t clp[4];
    /* SHIMR */
    uint32_t sh_w, sh_ph;
    int32_t sh_fb[CTL], sh_tlp;
    /* RESO */
    uint32_t rs_w, rs_per[4];
    int32_t rs_lp[4], rs_dc[4];
    uint8_t rs_note;          /* latest melodic note played + 1 (0 = track root) */
    /* CLOUD */
    uint32_t cl_w, cl_fill, cl_rng;
    int32_t cl_next, cl_half, cl_gl, cl_gr, cl_lp, cl_dc, cl_aa, cl_aa2, cl_gq;
    qg_cl_grain_t cl_g[QG_CL_N];
} qgr;

static void qg_reso_track_note(uint32_t note)
{
    qgr.rs_note = (uint8_t)((note & 127u) + 1u);
}

static inline int32_t qgr_knee(int32_t u)
{
    int32_t a = u < 0 ? -u : u, d;
    if (a <= 20000)
        return u;
    d = a - 20000;
    if (d > 24000)
        d = 24000;
    a = 20000 + d - ((d * d) >> 15);
    if (a > 32767)
        a = 32767;
    return u < 0 ? -a : a;
}

static uint32_t qgr_rand(void)
{
    qgr.cl_rng = (qgr.cl_rng ? qgr.cl_rng : 0x9E3779B9u) * 1664525u + 1013904223u;
    return qgr.cl_rng >> 8;
}

static void rev_qg_clear(void)
{
    uint8_t keep_note = qgr.rs_note;
    memset(qg_shim_buf, 0, sizeof qg_shim_buf);
    memset(qg_reso_buf, 0, sizeof qg_reso_buf);
    memset(qg_cloud_buf, 0, sizeof qg_cloud_buf);
    memset(qg_rm_comb, 0, sizeof qg_rm_comb);
    memset(qg_rm_ap, 0, sizeof qg_rm_ap);
#if !defined(__PI32V2__)
    memset(qgr_vn_buf, 0, sizeof qgr_vn_buf);
    qgr_vn_w = 0u;
    memset(&qgr_f32, 0, sizeof qgr_f32);
#endif
    memset(&qgr, 0, sizeof qgr);
    qgr.rs_note = keep_note;
    qgr.cl_rng = 0x517CC1B7u;
}

/* Internal 4-comb + 2-allpass ROOM network (stereo combs 0+2 -> L, 1+3 -> R) */
static void qgr_room_stereo(const int32_t *in, int32_t *mid_out, int32_t *side_out, uint32_t n,
                            int32_t sz, int32_t dp, int soft)
{
    int32_t fb = 22000 + sz * 78;
    int32_t dk = 32767 - dp * 200;
    uint32_t i, k, o;
    for (i = 0; i < n; i++) {
        int32_t x = in[i] >> 2, l = 0, r = 0, a, sd;
        o = 0;
        for (k = 0; k < 4u; k++) {
            uint32_t len = REV_COMB[k], p = qgr.ci[k];
            int32_t y = qg_rm_comb[o + p];
            int32_t v;
            qgr.clp[k] = y + mulq15(qgr.clp[k] - y, 32767 - dk);
            v = x + mulq15(qgr.clp[k], fb);
            qg_rm_comb[o + p] = (int16_t)(soft ? qgr_knee(v) : clamp(v, -32768, 32767));
            qgr.ci[k] = (uint16_t)(p + 1u < len ? p + 1u : 0u);
            if (k & 1u)
                r += y;
            else
                l += y;
            o += len;
        }
        a = l + r;
        sd = (l - r) >> 1;
        o = 0;
        for (k = 0; k < 2u; k++) {
            uint32_t len = REV_AP[k], p = qgr.ai[k];
            int32_t d = qg_rm_ap[o + p];
            int32_t v = a + (d >> 1);
            qg_rm_ap[o + p] = (int16_t)(soft ? qgr_knee(v) : clamp(v, -32768, 32767));
            a = d - (v >> 1);
            qgr.ai[k] = (uint16_t)(p + 1u < len ? p + 1u : 0u);
            o += len;
        }
        mid_out[i] += a;
        if (side_out)
            side_out[i] += sd;
    }
}

#if !defined(__PI32V2__)
static inline float qgr_f32_herm4(const float *buf, uint32_t mask, uint32_t base, float f)
{
    float xm1 = buf[(base - 1u) & mask];
    float x0 = buf[base & mask];
    float x1 = buf[(base + 1u) & mask];
    float x2 = buf[(base + 2u) & mask];
    float c = (x1 - xm1) * 0.5f;
    float v = x0 - x1;
    float w = c + v;
    float a = w + v + (x2 - x0) * 0.5f;
    float b = w + a;
    return (((a * f) - b) * f + c) * f + x0;
}

static void qgr_c99_fdn4_shim(const float *in_f, float *wm, float *ws, uint32_t n,
                              int32_t sz, int32_t dp, int is_cloud)
{
    static const uint32_t L[4] = {1487u, 1873u, 2347u, 2897u};
    float sz01 = (float)clamp(sz, 0, 127) * (1.0f / 127.0f);
    float dp01 = (float)clamp(dp, 0, 127) * (1.0f / 127.0f);
    float rt60 = sz >= 127 ? 32.0f : (0.55f * fm_exp2f(sz01 * 4.5f));
    float dk = 0.08f + dp01 * 0.65f;
    float shim_mix = is_cloud ? (0.24f + 0.34f * sz01) : (0.30f + 0.42f * sz01);
    float g[4];
    uint32_t i, k;
    for (k = 0u; k < 4u; k++)
        g[k] = fm_clampf(fm_exp2f((-9.965784f * (float)L[k]) / (44100.0f * rt60)), 0.15f, 0.994f);
    for (i = 0u; i < n; i++) {
        float x = in_f[i];
        float hp = x - qgr_f32.hp_x + 0.985f * qgr_f32.hp_y;
        float y[4], h[4], ol, or_, mono, sh_sum = 0.0f, sh_hp;
        qgr_f32.hp_x = x;
        qgr_f32.hp_y = hp;
        for (k = 0u; k < 4u; k++) {
            float raw = qgr_f32.line[k][(qgr_f32.w[k] - L[k]) & 4095u];
            qgr_f32.lp[k] += dk * (raw - qgr_f32.lp[k]);
            y[k] = qgr_f32.lp[k] * g[k];
        }
        ol = (y[0] - y[2]) * 0.55f;
        or_ = (y[1] - y[3]) * 0.55f;
        mono = 0.5f * (ol + or_);
        qgr_f32.shim[qgr_f32.sh_w & 4095u] = mono;
        for (k = 0u; k < 2u; k++) {
            float ph = qgr_f32.sh_ph + (float)k * 0.5f;
            float win, d_rd;
            int32_t di;
            if (ph >= 1.0f) ph -= 1.0f;
            win = 0.5f * (1.0f - fm_cosf(FM_TWO_PI * ph));
            d_rd = 32.0f + (1.0f - ph) * 2048.0f;
            di = (int32_t)d_rd;
            sh_sum += qgr_f32_herm4(qgr_f32.shim, 4095u, qgr_f32.sh_w - (uint32_t)di, d_rd - (float)di) * win;
        }
        qgr_f32.sh_ph += (1.0f / 2048.0f);
        if (qgr_f32.sh_ph >= 1.0f) qgr_f32.sh_ph -= 1.0f;
        qgr_f32.sh_w++;
        sh_hp = sh_sum - qgr_f32.sh_hp_x + 0.980f * qgr_f32.sh_hp_y;
        qgr_f32.sh_hp_x = sh_sum;
        qgr_f32.sh_hp_y = sh_hp;
        /* Orthogonal 4x4 Hadamard mixing */
        h[0] = (y[0] + y[1] + y[2] + y[3]) * 0.5f;
        h[1] = (y[0] - y[1] + y[2] - y[3]) * 0.5f;
        h[2] = (y[0] + y[1] - y[2] - y[3]) * 0.5f;
        h[3] = (y[0] - y[1] - y[2] + y[3]) * 0.5f;
        for (k = 0u; k < 4u; k++) {
            float inj = ((k & 1u) ? -hp : hp) * 0.38f + sh_hp * shim_mix * 0.32f;
            qgr_f32.line[k][qgr_f32.w[k] & 4095u] = fm_clampf(h[k] + inj, -4.0f, 4.0f);
            qgr_f32.w[k] = (qgr_f32.w[k] + 1u) & 4095u;
        }
        wm[i] = mono;
        ws[i] = 0.5f * (ol - or_);
    }
    for (k = 0u; k < 4u; k++)
        qgr_f32.lp[k] = fm_flush(qgr_f32.lp[k]);
    qgr_f32.hp_y = fm_flush(qgr_f32.hp_y);
    qgr_f32.sh_hp_y = fm_flush(qgr_f32.sh_hp_y);
}
#endif

/* 6 SHIMR: ROOM + 2048-sample dual-grain octave-up shimmer feedback loop */
static void rev_qg_shimmer(const int32_t *rev_in, int32_t *wet, int32_t *side, uint32_t n)
{
#if !defined(__PI32V2__)
    uint32_t i, blk = n > CTL ? CTL : n;
    int32_t sz = clamp(song.g[G_RSIZE], 0, 127), dp = clamp(song.g[G_RDAMP], 0, 127);
    float in_f[CTL], wm[CTL], ws[CTL];
    float sz01 = (float)sz * (1.0f / 127.0f), dp01 = (float)dp * (1.0f / 127.0f);
    for (i = 0u; i < blk; i++)
        in_f[i] = (float)rev_in[i] * (1.0f / 32768.0f);
    if (ul_w3_hooks.fdn_rev_f32) {
        ul_w3_hooks.fdn_rev_f32(2u, in_f, wm, ws, blk, sz01, dp01, 0.45f, 0.45f + 0.55f * sz01, 0.0f);
    } else {
        qgr_c99_fdn4_shim(in_f, wm, ws, blk, sz, dp, 0);
    }
    for (i = 0u; i < blk; i++) {
        wet[i] += clamp((int32_t)(wm[i] * 32768.0f), -262144, 262144);
        side[i] = clamp((int32_t)(ws[i] * 32768.0f), -262144, 262144);
    }
#else
    int32_t in[CTL], t[CTL], sd[CTL];
    int32_t sz = clamp(song.g[G_RSIZE], 0, 127), dp = clamp(song.g[G_RDAMP], 0, 127);
    int32_t amt = 10000 + sz * 110;                     /* Q15 shimmer loop gain: ~0.31 .. 0.73 */
    int32_t air = (64 - dp) / 4;                        /* low DAMP = airy shimmer, high DAMP = warm */
    uint32_t i, j;
    for (i = 0; i < n; i++) {
        in[i] = rev_in[i] + mulq15(qgr.sh_fb[i], amt);
        t[i] = 0;
        sd[i] = 0;
    }
    qgr_room_stereo(in, t, sd, n, sz, dp, 1);
    for (i = 0; i < n; i++) {
        int32_t x = 0, y = t[i];
        qgr.sh_tlp += mulq15(y - qgr.sh_tlp, 9000);
        if (air > 0)
            y += (((y - qgr.sh_tlp) >> 3) * air) / 3;
        wet[i] += y;
        side[i] = sd[i];
        qg_shim_buf[qgr.sh_w & (QG_SH_LEN - 1u)] = (int16_t)clamp(y >> 1, -32768, 32767);
        for (j = 0; j < 2u; j++) {                      /* two overlapping grains reading at 2x speed (+12 st) */
            uint32_t q = qgr.sh_ph + j * ((QG_SH_LEN / 2u) << 16);
            uint32_t ph = (q >> 16) & (QG_SH_LEN - 1u), d = QG_SH_LEN - 1u - ph;
            int32_t w = (int32_t)(ph < QG_SH_LEN / 2u ? ph : QG_SH_LEN - 1u - ph);
            int32_t f_q15 = (int32_t)((q >> 1) & 0x7FFFu);
            uint32_t base = qgr.sh_w - d;
            int32_t s_interp = hermite4_q15(f_q15,
                                            qg_shim_buf[(base - 1u) & (QG_SH_LEN - 1u)],
                                            qg_shim_buf[base & (QG_SH_LEN - 1u)],
                                            qg_shim_buf[(base + 1u) & (QG_SH_LEN - 1u)],
                                            qg_shim_buf[(base + 2u) & (QG_SH_LEN - 1u)]);
            x += (s_interp * w) >> 9;
        }
        qgr.sh_ph += 65536u;                            /* step = 2.0 - 1.0 = +1.0 sample/sample (+1 octave) */
        qgr.sh_w++;
        qgr.sh_fb[i] = x;
    }
#endif
}

/* 7 RESO: 4 tuned comb resonators tracking active scale & latest played note (I-III-V-VII chord) */
static void rev_qg_reso(const int32_t *rev_in, int32_t *wet, int32_t *side, uint32_t n)
{
    static const int8_t CHORD_OFF[4] = {0, 3, 7, 10};   /* fallback minor 7th when chromatic */
    const track_t *t = &trk[song.sel % NPART];
    int32_t sz = clamp(song.g[G_RSIZE], 0, 127), dp = clamp(song.g[G_RDAMP], 0, 127);
    int32_t dk = 32767 - dp * 200;
    int32_t fb = sz <= 100 ? 26000 + sz * 52 : clamp(31200 + (sz - 100) * 58, 0, 32740);
    int32_t root = t->p[P_ROOT] % 12, nn = 48 + root, note[4];
    uint32_t i, k, per[4];
    if (qgr.rs_note) {
        int32_t pc = (int32_t)(qgr.rs_note - 1u) % 12;
        nn = 48 + pc;
    }
    for (k = 0; k < 4u; k++)
        note[k] = nn + CHORD_OFF[k] + (k >= 2u && sz > 96 ? 12 : 0);
    for (k = 0; k < 4u; k++) {
        uint32_t inc = pitch_inc((uint32_t)clamp(note[k] * 16, 0, 2047));
        uint32_t p = 0xFFFFFFFFu / ((inc >> 8) | 1u);   /* Q8 period in samples */
        if (p > (QG_RS_LEN - 2u) << 8)
            p = (QG_RS_LEN - 2u) << 8;
        if (!qgr.rs_per[k])
            qgr.rs_per[k] = p;
        qgr.rs_per[k] += (uint32_t)(((int32_t)p - (int32_t)qgr.rs_per[k]) / 6);
        per[k] = qgr.rs_per[k];
    }
    for (i = 0; i < n; i++) {
        int32_t in = mulq15(rev_in[i], 3600), l = 0, r = 0;
        for (k = 0; k < 4u; k++) {
            int16_t *c = qg_reso_buf + k * QG_RS_LEN;
            uint32_t d = per[k] >> 8, f = per[k] & 255u;
            int32_t x0 = c[(qgr.rs_w - d) & (QG_RS_LEN - 1u)];
            int32_t x1 = c[(qgr.rs_w - d - 1u) & (QG_RS_LEN - 1u)];
            int32_t o = hermite4_q15((int32_t)(f << 7),
                                     c[(qgr.rs_w - d + 1u) & (QG_RS_LEN - 1u)], x0, x1,
                                     c[(qgr.rs_w - d - 2u) & (QG_RS_LEN - 1u)]);
            int32_t dl = qgr.rs_lp[k] - o;
            int32_t k_lp = 32767 - dk;
            int32_t ml = dl >= 0 ? (int32_t)(((int64_t)dl * k_lp) >> 15)
                                 : -(int32_t)(((int64_t)(-dl) * k_lp) >> 15);
            int32_t lp_new = o + ml;
            int32_t fb_val = lp_new >= 0 ? (int32_t)(((int64_t)lp_new * fb) >> 15)
                                         : -(int32_t)(((int64_t)(-lp_new) * fb) >> 15);
            int32_t dc_diff = (fb_val << 8) - qgr.rs_dc[k];
            int32_t nxt;
            qgr.rs_lp[k] = lp_new;
            qgr.rs_dc[k] += (dc_diff >= 0) ? ((dc_diff + 1023) >> 10) : -((-dc_diff + 1023) >> 10);
            nxt = in + fb_val - (qgr.rs_dc[k] >> 8);
            c[qgr.rs_w & (QG_RS_LEN - 1u)] = (int16_t)clamp(nxt, -32768, 32767);
            if (k & 1u)
                r += o;
            else
                l += o;
        }
        qgr.rs_w++;
        wet[i] += l + r;
        side[i] = (l - r) >> 1;
    }
}

#if !defined(__PI32V2__)
static inline int32_t qgr_vn_diffuse(int32_t x)
{
    static const uint16_t VN_OFF[16] = {
        13u, 59u, 107u, 163u, 223u, 281u, 347u, 409u,
        479u, 547u, 613u, 683u, 751u, 823u, 893u, 967u
    };
    static const int8_t VN_SGN[16] = {
        1, -1, -1, 1, 1, -1, 1, -1, -1, 1, 1, -1, -1, 1, -1, 1
    };
    uint32_t w = qgr_vn_w, k;
    int32_t sum = 0;
    qgr_vn_buf[w] = (int16_t)clamp(x >> 2, -32767, 32767);
    for (k = 0u; k < 16u; k++) {
        int32_t s = qgr_vn_buf[(w - VN_OFF[k]) & 1023u];
        sum += VN_SGN[k] > 0 ? s : -s;
    }
    qgr_vn_w = (uint16_t)((w + 1u) & 1023u);
    return (int32_t)(((int64_t)(x + sum) * 23170) >> 15);
}

/* 8 CLOUD: 12-grain full 44.1 kHz (0.74 s) granular stereo wash + Velvet Noise + Hermite4 + ROOM bloom (SIZE=127 freezes) */
static void rev_qg_cloud(const int32_t *rev_in, int32_t *wet, int32_t *side, uint32_t n)
{
    static const uint32_t PITCH[4] = {65536u, 131072u, 32768u, 98184u};  /* 1x, +12, -12, +7 st (Q16) */
    int32_t sz = clamp(song.g[G_RSIZE], 0, 127), dp = clamp(song.g[G_RDAMP], 0, 127);
    uint32_t freeze = sz >= 127 && qgr.cl_fill >= 49152u;
    int32_t gap = 900;                                  /* lush grain density */
    int32_t dk = 32767 - dp * 210;
    int32_t fg = sz * 108;                              /* grain feedback into line (~0.42 max) */
    int32_t g[CTL], t[CTL], sd[CTL];
    uint32_t i, k;
    if (ul_w3_hooks.fdn_rev_f32) {
        uint32_t blk = n > CTL ? CTL : n;
        float in_f[CTL], wm[CTL], ws[CTL];
        float sz01 = (float)sz * (1.0f / 127.0f), dp01 = (float)dp * (1.0f / 127.0f);
        for (i = 0u; i < blk; i++)
            in_f[i] = (float)rev_in[i] * (1.0f / 32768.0f);
        ul_w3_hooks.fdn_rev_f32(3u, in_f, wm, ws, blk, sz01, dp01, 0.65f, 0.55f + 0.45f * sz01, 0.0f);
        for (i = 0u; i < blk; i++) {
            wet[i] += clamp((int32_t)(wm[i] * 32768.0f), -262144, 262144);
            side[i] = clamp((int32_t)(ws[i] * 32768.0f), -262144, 262144);
        }
        return;
    }
    for (i = 0; i < n; i++) {
        int32_t gl = 0, gr = 0, ws = 0, m;
        if (!freeze) {
            int32_t x = (rev_in[i] >> 1) + mulq15(qgr.cl_lp, fg);
            qgr.cl_dc += ((x * 256) - qgr.cl_dc) >> 9;  /* ~14 Hz DC blocker */
            x -= (qgr.cl_dc + 128) >> 8;
            qg_cloud_buf[qgr.cl_w & (QG_CL_LEN - 1u)] = (int16_t)qgr_knee(x);
            qgr.cl_w++;
            if (qgr.cl_fill < 49152u && (qgr.cl_fill || x))
                qgr.cl_fill++;
        }
        if (--qgr.cl_next <= 0) {
            qgr.cl_next = gap / 2 + (int32_t)(qgr_rand() % (uint32_t)gap);
            for (k = 0; k < QG_CL_N && qgr.cl_g[k].len; k++) {}
            if (k < QG_CL_N) {
                uint32_t pk = (qgr_rand() % 100u < 42u) ? (1u + qgr_rand() % 3u) : 0u;
                int32_t pan = (int32_t)(qgr_rand() % 257u) - 128;
                uint32_t inc = PITCH[pk], back;
                qgr.cl_g[k].len = (uint16_t)(4000u + qgr_rand() % 8400u);
                if (inc > 65536u && (((uint64_t)qgr.cl_g[k].len * (inc - 65536u)) >> 16) > QG_CL_BACK)
                    qgr.cl_g[k].len = (uint16_t)(((uint64_t)QG_CL_BACK << 16) / (inc - 65536u));
                back = inc > 65536u ? (uint32_t)(((uint64_t)qgr.cl_g[k].len * (inc - 65536u)) >> 16) : 0u;
                {
                    uint32_t max_lb = QG_CL_LEN - 12000u - back;
                    uint32_t avail = (qgr.cl_w > 400u + back) ? (qgr.cl_w - 400u - back) : 0u;
                    if (avail > max_lb) avail = max_lb;
                    qgr.cl_g[k].pos = (qgr.cl_w - 400u - back - (avail ? qgr_rand() % avail : 0u)) << 16;
                }
                qgr.cl_g[k].inc = inc + (qgr_rand() % 2561u) - 1280u;
                qgr.cl_g[k].age = 0;
                qgr.cl_g[k].pl = (int16_t)(128 - pan);
                qgr.cl_g[k].pr = (int16_t)(128 + pan);
            }
        }
        for (k = 0; k < QG_CL_N; k++) {
            if (!qgr.cl_g[k].len)
                continue;
            uint32_t p = qgr.cl_g[k].pos >> 16;
            int32_t f_q15 = (int32_t)((qgr.cl_g[k].pos >> 1) & 0x7FFFu);
            uint32_t a = qgr.cl_g[k].age, L = qgr.cl_g[k].len;
            int32_t s_interp = hermite4_q15(f_q15,
                                            qg_cloud_buf[(p - 1u) & (QG_CL_LEN - 1u)],
                                            qg_cloud_buf[p & (QG_CL_LEN - 1u)],
                                            qg_cloud_buf[(p + 1u) & (QG_CL_LEN - 1u)],
                                            qg_cloud_buf[(p + 2u) & (QG_CL_LEN - 1u)]);
            int32_t tri = (int32_t)((a < L - a ? a : L - a) * 512u / L);
            int32_t w = (tri * tri) >> 7;               /* Hann-like squared triangle window */
            int32_t x = (s_interp * w) >> 9;
            ws += w >> 1;
            gl += (x * qgr.cl_g[k].pl) >> 7;
            gr += (x * qgr.cl_g[k].pr) >> 7;
            qgr.cl_g[k].pos += qgr.cl_g[k].inc;
            qgr.cl_g[k].age = (uint16_t)(a + 1u);
            if (qgr.cl_g[k].age >= qgr.cl_g[k].len)
                qgr.cl_g[k].len = 0;
        }
        if (ws > QG_CL_WMAX) {
            int32_t q = (QG_CL_WMAX << 11) / ws;
            gl = (gl * q) >> 11;
            gr = (gr * q) >> 11;
        }
        m = (gl + gr) >> 1;
        qgr.cl_gq += mulq15(m - qgr.cl_gq, QG_CL_GQ);
        qgr.cl_lp = qgr.cl_gq + mulq15(qgr.cl_lp - qgr.cl_gq, 32767 - dk);
        g[i] = qgr_vn_diffuse(qgr.cl_lp);
        t[i] = 0;
        sd[i] = (gl - gr) >> 1;
    }
    qgr_room_stereo(g, t, sd, n, sz, dp, 1);
    for (i = 0; i < n; i++) {
        wet[i] += t[i] * 2 + (g[i] >> 1);
        side[i] = sd[i];
    }
}
#else
/* 8 CLOUD: 12-grain half-rate (0.74 s) granular stereo wash + ROOM bloom (SIZE=127 freezes) */
static void rev_qg_cloud(const int32_t *rev_in, int32_t *wet, int32_t *side, uint32_t n)
{
    static const uint32_t PITCH[4] = {65536u, 131072u, 32768u, 98184u};  /* 1x, +12, -12, +7 st (Q16) */
    int32_t sz = clamp(song.g[G_RSIZE], 0, 127), dp = clamp(song.g[G_RDAMP], 0, 127);
    uint32_t freeze = sz >= 127 && qgr.cl_fill >= 24576u;
    int32_t gap = 900;                                  /* lush grain density */
    int32_t dk = 32767 - dp * 210;
    int32_t fg = sz * 108;                              /* grain feedback into line (~0.42 max) */
    int32_t g[CTL], t[CTL], sd[CTL];
    uint32_t i, k;
    for (i = 0; i < n; i++) {
        int32_t l = 0, r = 0, m;
        if (!freeze) {
            int32_t x = (rev_in[i] >> 1) + mulq15(qgr.cl_lp, fg);
            qgr.cl_dc += ((x * 256) - qgr.cl_dc) >> 9;  /* ~14 Hz DC blocker */
            x -= (qgr.cl_dc + 128) >> 8;
            qgr.cl_aa += mulq15(x - qgr.cl_aa, QG_CL_AA);
            qgr.cl_aa2 += mulq15(qgr.cl_aa - qgr.cl_aa2, QG_CL_AA);
            x = qgr.cl_aa2;
            if (qgr.cl_w & 1u)
                qg_cloud_buf[(qgr.cl_w >> 1) & (QG_CL_LEN - 1u)] = (int16_t)qgr_knee((qgr.cl_half + x) >> 1);
            else
                qgr.cl_half = x;
            qgr.cl_w++;
            if (qgr.cl_fill < 24576u && (qgr.cl_fill || x))
                qgr.cl_fill++;
        }
        if (--qgr.cl_next <= 0) {
            qgr.cl_next = gap / 2 + (int32_t)(qgr_rand() % (uint32_t)gap);
            for (k = 0; k < QG_CL_N && qgr.cl_g[k].len; k++) {}
            if (k < QG_CL_N) {
                uint32_t pk = (qgr_rand() % 100u < 42u) ? (1u + qgr_rand() % 3u) : 0u;
                int32_t pan = (int32_t)(qgr_rand() % 257u) - 128;
                uint32_t inc = PITCH[pk] >> 1, back;
                qgr.cl_g[k].len = (uint16_t)(2000u + qgr_rand() % 4200u);
                if (inc > 32768u && (((uint64_t)qgr.cl_g[k].len * (inc - 32768u)) >> 16) > QG_CL_BACK)
                    qgr.cl_g[k].len = (uint16_t)(((uint64_t)QG_CL_BACK << 16) / (inc - 32768u));
                back = inc > 32768u ? (uint32_t)(((uint64_t)qgr.cl_g[k].len * (inc - 32768u)) >> 16) : 0u;
                qgr.cl_g[k].pos = ((qgr.cl_w >> 1) - 200u - back - qgr_rand() % (QG_CL_LEN - 6000u - back)) << 16;
                qgr.cl_g[k].inc = inc + (qgr_rand() % 1281u) - 640u;
                qgr.cl_g[k].age = 0;
                qgr.cl_g[k].pl = (int16_t)(128 - pan);
                qgr.cl_g[k].pr = (int16_t)(128 + pan);
            }
        }
        if (!(i & 1u)) {
            int32_t gl = 0, gr = 0, ws = 0;
            for (k = 0; k < QG_CL_N; k++) {
                if (!qgr.cl_g[k].len)
                    continue;
                uint32_t p = qgr.cl_g[k].pos >> 16, f = (qgr.cl_g[k].pos >> 8) & 255u;
                uint32_t a = qgr.cl_g[k].age, L = qgr.cl_g[k].len;
                int32_t x0 = qg_cloud_buf[p & (QG_CL_LEN - 1u)];
                int32_t x1 = qg_cloud_buf[(p + 1u) & (QG_CL_LEN - 1u)];
                int32_t tri = (int32_t)((a < L - a ? a : L - a) * 512u / L);
                int32_t w = (tri * tri) >> 7;           /* Hann-like squared triangle window */
                int32_t x = ((x0 + (((x1 - x0) * (int32_t)f) >> 8)) * w) >> 9;
                ws += w >> 1;
                gl += (x * qgr.cl_g[k].pl) >> 7;
                gr += (x * qgr.cl_g[k].pr) >> 7;
                qgr.cl_g[k].pos += qgr.cl_g[k].inc << 1;
                qgr.cl_g[k].age = (uint16_t)(a + 2u);
                if (qgr.cl_g[k].age >= qgr.cl_g[k].len)
                    qgr.cl_g[k].len = 0;
            }
            if (ws > QG_CL_WMAX) {
                int32_t q = (QG_CL_WMAX << 11) / ws;
                gl = (gl * q) >> 11;
                gr = (gr * q) >> 11;
            }
            l = (gl + qgr.cl_gl) >> 1;
            r = (gr + qgr.cl_gr) >> 1;
            qgr.cl_gl = gl;
            qgr.cl_gr = gr;
        } else {
            l = qgr.cl_gl;
            r = qgr.cl_gr;
        }
        m = (l + r) >> 1;
        qgr.cl_gq += mulq15(m - qgr.cl_gq, QG_CL_GQ);
        qgr.cl_lp = qgr.cl_gq + mulq15(qgr.cl_lp - qgr.cl_gq, 32767 - dk);
        g[i] = qgr.cl_lp;
        t[i] = 0;
        sd[i] = (l - r) >> 1;
    }
    qgr_room_stereo(g, t, sd, n, sz, dp, 1);
    for (i = 0; i < n; i++) {
        wet[i] += t[i] * 2 + (g[i] >> 1);
        side[i] = sd[i];
    }
}
#endif

static __attribute__((noinline)) void rev_qg_run(int32_t rt, const int32_t *rev_in, int32_t *wet, int32_t *side,
                                                 uint32_t n)
{
    if (rt == 6)
        rev_qg_shimmer(rev_in, wet, side, n);
    else if (rt == 7)
        rev_qg_reso(rev_in, wet, side, n);
    else
        rev_qg_cloud(rev_in, wet, side, n);
}

#endif /* UNLEASHED_QG_REV_H */
