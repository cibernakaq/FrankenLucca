/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 * Master bus feed-forward compressor + lookahead brickwall limiter (ported from
 * Optimist master_comp.c, after Giannoulis/Massberg/Reiss JAES 2012 and
 * Signalsmith Audio) and tempo-synced kick sidechain DUCK. */
#ifndef UNLEASHED_FX_MASTER_UL_H
#define UNLEASHED_FX_MASTER_UL_H

#include "master_comp.h"

static const uint16_t MC_LOG2[65] = {
    0, 92, 182, 271, 358, 445, 530, 613, 696, 778, 858, 937, 1016, 1093, 1169, 1244, 1319, 1392, 1465, 1536, 1607,
    1677, 1746, 1814, 1882, 1949, 2015, 2080, 2145, 2208, 2272, 2334, 2396, 2457, 2518, 2578, 2637, 2696, 2754, 2812,
    2869, 2926, 2982, 3037, 3092, 3146, 3200, 3254, 3307, 3359, 3412, 3463, 3514, 3565, 3615, 3665, 3715, 3764, 3812,
    3861, 3908, 3956, 4003, 4050, 4096};
static const uint32_t MC_EXP2[65] = {
    32768, 33125, 33486, 33850, 34219, 34591, 34968, 35349, 35734, 36123, 36516, 36914, 37316, 37722, 38133, 38548,
    38968, 39392, 39821, 40255, 40693, 41136, 41584, 42037, 42495, 42958, 43425, 43898, 44376, 44859, 45348, 45842,
    46341, 46846, 47356, 47871, 48393, 48920, 49452, 49991, 50535, 51085, 51642, 52204, 52773, 53347, 53928, 54515,
    55109, 55709, 56316, 56929, 57549, 58176, 58809, 59449, 60097, 60751, 61413, 62081, 62757, 63441, 64132, 64830,
    65536};
static const uint16_t MC_SLOPE[8] = {5461, 8192, 10923, 12288, 13653, 14336, 15565, 16384};
static const int32_t MC_KATK[6] = {625243, 273590, 90923, 31228, 9468, 3166};
static const int32_t MC_KREL[6] = {1900, 951, 475, 317, 158, 79};
#define MC_KFAST 1584
#define MC_KSLOW 79
#define MC_KCHG 238
#define MC_KNEE 256
#define MC_FLOOR8 (4 << 8)
static const int16_t MLIM_C8[7] = {3833, 3825, 3816, 3795, 3752, 3710, 3582};
static const int32_t MLIM_CLIN[7] = {32152, 31463, 30706, 29009, 25820, 23045, 16295};
#define MLIM_K20 297

AINL int32_t mc_log2(uint32_t a)
{
    uint32_t e = 0, n, i, f;
    if (a < 16u)
        return MC_FLOOR8;
    if (a >> 16) e = 16u;
    if (a >> (e + 8u)) e += 8u;
    if (a >> (e + 4u)) e += 4u;
    if (a >> (e + 2u)) e += 2u;
    if (a >> (e + 1u)) e += 1u;
    n = e > 15u ? a >> (e - 15u) : a << (15u - e);
    i = (n >> 9) & 63u;
    f = n & 511u;
    return (int32_t)(e << 8) + (int32_t)((MC_LOG2[i] + (((MC_LOG2[i + 1u] - MC_LOG2[i]) * f) >> 9) + 8u) >> 4);
}

AINL int32_t mc_exp2(int32_t x)
{
    int32_t n = x >> 16, sh = 2 - n;
    uint32_t f = (uint32_t)x & 0xFFFFu, i = f >> 10;
    uint32_t m = MC_EXP2[i] + (((MC_EXP2[i + 1u] - MC_EXP2[i]) * (f & 1023u)) >> 10);
    return sh >= 31 ? 0 : sh < 0 ? (int32_t)(m << -sh) : (int32_t)(m >> sh);
}

AINL int32_t mc_mul13(int32_t x, int32_t g)
{
    return (((x >> 8) * g) >> 5) + (((x & 255) * g) >> 13);
}

static void mc_settings(mc_set_t *s, int32_t thr, int32_t rat, int32_t atk, int32_t rel, int32_t gain)
{
    s->on = thr < 0;
    s->thr8 = (15 << 8) + ((thr * 10885) >> 8);
    s->slope14 = MC_SLOPE[rat & 7];
    s->katk = MC_KATK[clamp(atk, 0, 5)];
    s->krel = rel >= 6 ? 0 : MC_KREL[clamp(rel, 0, 5)];
    s->gain16 = gain * 10885;
}

AINL int32_t mc_curve(const mc_set_t *s, int32_t x8)
{
    int32_t d = x8 - s->thr8;
    if (2 * d <= -MC_KNEE)
        return 0;
    if (2 * d < MC_KNEE) {
        int32_t u = d + MC_KNEE / 2;
        return (u * u * s->slope14) >> 15;
    }
    return (d * s->slope14) >> 6;
}

AINL int32_t mc_rise(int32_t y, int32_t to, int32_t k) { return y + ((((to - y) >> 8) * k) >> 12); }
AINL int32_t mc_fall(int32_t y, int32_t to, int32_t k)
{
    y += ((((to - y) >> 8) * k) >> 12) - 1;
    return y < to ? to : y;
}

static __attribute__((noinline)) void mc_run(mc_t *c, const mc_set_t *s, const int32_t *kl, const int32_t *kr,
                                             int32_t *l, int32_t *r, uint32_t n)
{
    uint32_t i, j;
    int32_t gr = c->gr16, slow = c->slow16, g0 = c->g13, pk = c->gr_pk, oq = 0x7FFFFFFF, gq = 0;
    for (i = 0; i < n; i += MC_SUB) {
        uint32_t a = 0;
        int32_t want, o, g1, dg;
        if (kr == kl) {
            for (j = i; j < i + MC_SUB; j++) {
                uint32_t x = (uint32_t)(kl[j] < 0 ? -kl[j] : kl[j]);
                a = x > a ? x : a;
            }
        } else {
            for (j = i; j < i + MC_SUB; j++) {
                uint32_t x = (uint32_t)(kl[j] < 0 ? -kl[j] : kl[j]);
                uint32_t y = (uint32_t)(kr[j] < 0 ? -kr[j] : kr[j]);
                x = x > y ? x : y;
                a = x > a ? x : a;
            }
        }
        want = s->on ? mc_curve(s, mc_log2(a < 0xFFFFFu ? a : 0xFFFFFu)) : 0;
        if (want > gr)
            gr = mc_rise(gr, want, s->katk);
        else if (gr > want)
            gr = mc_fall(gr, want, s->krel ? s->krel : MC_KFAST);
        o = gr;
        if (!s->krel) {
            if (gr > slow)
                slow = mc_rise(slow, gr, MC_KCHG);
            else if (slow > gr)
                slow = mc_fall(slow, gr, MC_KSLOW);
            o = slow > gr ? slow : gr;
        } else {
            slow = 0;
        }
        if (o > pk)
            pk = o;
        if (o != oq)
            oq = o, gq = mc_exp2(s->gain16 - o);
        g1 = gq;
        dg = (g1 - g0) / (int32_t)MC_SUB;
        if ((g0 != 8192 || g1 != 8192) && r)
            for (j = 0; j < MC_SUB; j++) {
                int32_t g = j + 1u == MC_SUB ? g1 : g0 + dg * (int32_t)(j + 1u);
                l[i + j] = mc_mul13(l[i + j], g);
                r[i + j] = mc_mul13(r[i + j], g);
            }
        else if (g0 != 8192 || g1 != 8192)
            for (j = 0; j < MC_SUB; j++) {
                int32_t g = j + 1u == MC_SUB ? g1 : g0 + dg * (int32_t)(j + 1u);
                l[i + j] = mc_mul13(l[i + j], g);
            }
        g0 = g1;
    }
    c->gr16 = gr, c->slow16 = slow, c->g13 = g0, c->gr_pk = pk;
}

static mlim_t ul_mlim;
static mc_t ul_mc = {0, 0, 8192, 0};

AINL void ul_mlim_reset(mlim_t *m)
{
    uint32_t i;
    for (i = 0; i < MLIM_N; i++) {
        m->ring[i] = 0;
        m->dl[i] = m->dr[i] = 0;
    }
    m->hold = m->m2 = m->env16 = m->sum = 0;
    m->cnt = MLIM_HOLD;
    m->pos = 0;
    m->s8 = 0;
    m->g13 = 8192;
}

AINL void ul_mlim_set(mlim_t *m, int32_t ceil)
{
    if (ceil > 0 && ceil <= 7) {
        if (!m->on || m->c8 != MLIM_C8[ceil - 1]) {
            if (!m->on)
                ul_mlim_reset(m);
            m->c8 = MLIM_C8[ceil - 1];
            m->clin = MLIM_CLIN[ceil - 1];
        }
        m->on = 1;
    } else {
        m->on = 0;
    }
}

AINL void ul_mlim_step(mlim_t *m, int32_t *l, int32_t *r)
{
    int32_t al = *l < 0 ? -*l : *l, ar = *r < 0 ? -*r : *r, a = al > ar ? al : ar, q = 0, h16, e, s8, ol, orr;
    uint32_t p = m->pos;
    if (a <= m->clin && !(m->hold | m->env16 | m->sum)) {
        ol = m->dl[p], orr = m->dr[p];
        m->dl[p] = *l, m->dr[p] = *r;
        m->pos = (p + 1u) & (MLIM_N - 1u);
        m->cnt = MLIM_HOLD;
        *l = clamp(ol, -32767, 32767);
        *r = clamp(orr, -32767, 32767);
        return;
    }
    if (a > m->clin) {
        q = mc_log2((uint32_t)a) - m->c8;
        q = q < 0 ? 0 : q;
    }
    if (q >= m->hold) {
        m->hold = q;
        m->cnt = MLIM_HOLD;
        m->m2 = 0;
    } else {
        if (q > m->m2)
            m->m2 = q;
        if (--m->cnt == 0) {
            m->hold = m->m2;
            m->cnt = MLIM_HOLD;
            m->m2 = 0;
        }
    }
    h16 = m->hold << 8;
    e = m->env16;
    if (h16 >= e)
        e = h16;
    else
        e -= (((e - h16) >> 4) * MLIM_K20 >> 16) + 1;
    e = e < h16 ? h16 : e;
    m->env16 = e;
    e = (e + 255) >> 8;
    m->sum += e - m->ring[p];
    m->ring[p] = (uint16_t)e;
    s8 = (m->sum + (int32_t)MLIM_N - 1) >> 6;
    ol = m->dl[p], orr = m->dr[p];
    m->dl[p] = *l, m->dr[p] = *r;
    m->pos = (p + 1u) & (MLIM_N - 1u);
    if (s8) {
        if (s8 != m->s8) {
            m->s8 = s8;
            m->g13 = mc_exp2(-(s8 << 8));
        }
        ol = mc_mul13(ol, m->g13);
        orr = mc_mul13(orr, m->g13);
    }
    *l = clamp(ol, -32767, 32767);
    *r = clamp(orr, -32767, 32767);
}

/* Curated master bus compressor + brickwall limiter modes (G_DRLVL: 0..5)
 * {thr_dB, ratio_idx, atk_idx, rel_idx (6=AUTO), gain_dB, ceil_idx (0=off, 1=-0.1, 2=-0.3, 3=-0.5, 4=-1.0 dB)} */
static const int8_t UL_MCOMP_PRESET[6][6] = {
    {  0, 0, 0, 6, 0, 0},   /* 0 OFF */
    {-12, 1, 4, 6, 2, 4},   /* 1 GLUE: 2:1, 10 ms, AUTO, +2 dB, -1.0 dB ceil */
    {-16, 3, 5, 1, 4, 4},   /* 2 PUNCH: 4:1, 30 ms, 100 ms, +4 dB, -1.0 dB ceil */
    {-22, 5, 3, 1, 6, 3},   /* 3 PUMP: 8:1, 3 ms, 100 ms, +6 dB, -0.5 dB ceil */
    {  0, 0, 0, 6, 2, 4},   /* 4 LIMIT: lookahead brickwall +2 dB, -1.0 dB ceil */
    {-14, 3, 3, 6, 6, 2},   /* 5 MAX: 4:1, 3 ms, AUTO, +6 dB, -0.3 dB ceil */
};

static int ul_master_comp_block(int32_t *l, int32_t *r, uint32_t n)
{
    int32_t mode = clamp(song.g[G_DRLVL], 0, 5);
    mc_set_t s;
    if (!mode) {
        ul_mlim.on = 0;
        ul_mc.gr16 = ul_mc.slow16 = 0;
        ul_mc.g13 = 8192;
        return 0;
    }
    ul_mlim_set(&ul_mlim, UL_MCOMP_PRESET[mode][5]);
    mc_settings(&s, UL_MCOMP_PRESET[mode][0], UL_MCOMP_PRESET[mode][1], UL_MCOMP_PRESET[mode][2],
                UL_MCOMP_PRESET[mode][3], UL_MCOMP_PRESET[mode][4]);
    if (s.on || s.gain16)
        mc_run(&ul_mc, &s, l, r, l, r, n);
    return ul_mlim.on;
}

#if !defined(__PI32V2__)
#define UL_DBTP_1_LIN   0.891250938f   /* -1.0 dBTP ceiling (10^(-1/20)) */
#define UL_SAT_KNEE_F32 0.944060876f   /* -0.5 dBTP emergency ADAA2 saturation knee */
#define UL_SAT_CEIL_F32 0.998000000f   /* < 0.0 dBFS emergency ADAA2 hard ceiling */

static const float UL_MLIM_CEIL_F32[7] = {
    0.98855309f, /* -0.1 dB */
    0.96605088f, /* -0.3 dB */
    0.94406088f, /* -0.5 dB */
    0.89125094f, /* -1.0 dB */
    0.79432823f, /* -2.0 dB */
    0.70794578f, /* -3.0 dB */
    0.50118723f  /* -6.0 dB */
};

static const float MC_SLOPE_F32[8] = {
    1.0f / 3.0f, 0.5f, 2.0f / 3.0f, 0.75f, 5.0f / 6.0f, 7.0f / 8.0f, 0.95f, 1.0f
};
static const float MC_ATK_MS[6] = {0.1f, 0.3f, 1.0f, 3.0f, 10.0f, 30.0f};
static const float MC_REL_MS[6] = {50.0f, 100.0f, 200.0f, 300.0f, 600.0f, 1200.0f};

typedef struct {
    float gr_db;
    float slow_db;
    float g_lin;
    float gr_pk_db;
} ul_mc_f32_t;

typedef struct {
    int32_t  on;
    float    ceil_lin;
    float    hold, m2;
    int32_t  cnt;
    float    env, sum;
    uint32_t pos;
    float    ring[MLIM_N];
    float    dl[MLIM_N], dr[MLIM_N];
    ul_tp4x_t tp;
    float    gr_db;
} ul_mlim_f32_t;

static ul_mc_f32_t ul_mc_f32 = {0.0f, 0.0f, 1.0f, 0.0f};
static ul_mlim_f32_t ul_mlim_f32;

static struct {
    float dc_x[2], dc_y[2];
    float lc_s[2][2];
    float sb_lp[4], sb_env, sb_h[2], sb_hl;
    float saf_env;
    uint16_t saf_hold;
    ul_tp4x_t saf_tp;
    fm_adaa2_t sat[2];
} ul_mast_f32;

static inline void ul_mlim_reset_f32(ul_mlim_f32_t *m)
{
    memset(m, 0, sizeof(*m));
    m->cnt = (int32_t)MLIM_HOLD;
}

static inline void ul_mlim_set_f32(ul_mlim_f32_t *m, int32_t ceil)
{
    if (ceil > 0 && ceil <= 7) {
        float c = UL_MLIM_CEIL_F32[ceil - 1];
        if (c > UL_DBTP_1_LIN)
            c = UL_DBTP_1_LIN; /* True-Peak ceiling capped at -1.0 dBTP (0.89125f) */
        if (!m->on || fabsf(m->ceil_lin - c) > 1e-6f) {
            if (!m->on)
                ul_mlim_reset_f32(m);
            m->ceil_lin = c;
        }
        m->on = 1;
    } else {
        m->on = 0;
        m->gr_db = 0.0f;
    }
}

/* 64-sample lookahead brickwall limiter with 4x polyphase True-Peak detection */
static inline void ul_mlim_step_f32(ul_mlim_f32_t *m, float *l, float *r)
{
    float in_l = *l, in_r = *r;
    float tpl = ul_tp4x_sample(&m->tp, 0, in_l);
    float tpr = ul_tp4x_sample(&m->tp, 1, in_r);
    float al = fm_fabsf(in_l), ar = fm_fabsf(in_r);
    float tp_pk = al > ar ? al : ar;
    uint32_t p = m->pos;
    float need = 0.0f, ol, orr, avg;

    if (tpl > tp_pk) tp_pk = tpl;
    if (tpr > tp_pk) tp_pk = tpr;

    if (tp_pk <= m->ceil_lin && m->hold <= 0.0f && m->env <= 0.0f && m->sum <= 0.0f) {
        ol = m->dl[p];
        orr = m->dr[p];
        m->dl[p] = in_l;
        m->dr[p] = in_r;
        m->pos = (p + 1u) & (MLIM_N - 1u);
        m->cnt = (int32_t)MLIM_HOLD;
        m->gr_db = 0.0f;
        *l = ol;
        *r = orr;
        return;
    }

    if (tp_pk > m->ceil_lin)
        need = fm_log2f(tp_pk / m->ceil_lin);
    if (need < 0.0f)
        need = 0.0f;

    if (need >= m->hold) {
        m->hold = need;
        m->cnt = (int32_t)MLIM_HOLD;
        m->m2 = 0.0f;
    } else {
        if (need > m->m2)
            m->m2 = need;
        if (--m->cnt <= 0) {
            m->hold = m->m2;
            m->cnt = (int32_t)MLIM_HOLD;
            m->m2 = 0.0f;
        }
    }

    if (m->hold >= m->env) {
        m->env = m->hold;
    } else {
        /* ~80 ms release @ 44.1 kHz */
        m->env -= m->env * (1.0f / 3528.0f) + 1e-7f;
        if (m->env < m->hold)
            m->env = m->hold;
    }

    m->sum += m->env - m->ring[p];
    if (m->sum < 0.0f)
        m->sum = 0.0f;
    m->ring[p] = m->env;
    avg = m->sum * (1.0f / (float)MLIM_N);

    ol = m->dl[p];
    orr = m->dr[p];
    m->dl[p] = in_l;
    m->dr[p] = in_r;
    m->pos = (p + 1u) & (MLIM_N - 1u);

    if (avg > 1e-6f) {
        float g = fm_exp2f(-avg);
        ol *= g;
        orr *= g;
        m->gr_db = 6.02059991f * avg;
    } else {
        m->gr_db = 0.0f;
    }
    *l = ol;
    *r = orr;
}

static __attribute__((noinline)) int ul_master_comp_block_f32(float *l, float *r, uint32_t n)
{
    int32_t mode = clamp(song.g[G_DRLVL], 0, 5);
    float thr_db, slope, k_atk, k_rel, gain_db;
    int comp_on, auto_rel;
    uint32_t i, j;

    if (!mode) {
        ul_mlim_f32.on = 0;
        ul_mlim_f32.gr_db = 0.0f;
        ul_mc_f32.gr_db = ul_mc_f32.slow_db = ul_mc_f32.gr_pk_db = 0.0f;
        ul_mc_f32.g_lin = 1.0f;
        return 0;
    }

    ul_mlim_set_f32(&ul_mlim_f32, UL_MCOMP_PRESET[mode][5]);
    thr_db = (float)UL_MCOMP_PRESET[mode][0];
    comp_on = (UL_MCOMP_PRESET[mode][0] < 0);
    slope = MC_SLOPE_F32[UL_MCOMP_PRESET[mode][1] & 7];
    {
        float dt_sub = (float)MC_SUB / (float)FS;
        float tau_a = MC_ATK_MS[clamp(UL_MCOMP_PRESET[mode][2], 0, 5)] * 0.001f;
        int32_t ridx = UL_MCOMP_PRESET[mode][3];
        k_atk = 1.0f - fm_expf(-dt_sub / tau_a);
        auto_rel = (ridx >= 6);
        if (auto_rel) {
            k_rel = 1.0f - fm_expf(-dt_sub / 0.060f);
        } else {
            float tau_r = MC_REL_MS[clamp(ridx, 0, 5)] * 0.001f;
            k_rel = 1.0f - fm_expf(-dt_sub / tau_r);
        }
    }
    gain_db = (float)UL_MCOMP_PRESET[mode][4];

    if (comp_on || gain_db != 0.0f) {
        float gr = ul_mc_f32.gr_db;
        float slow = ul_mc_f32.slow_db;
        float g0 = ul_mc_f32.g_lin;
        float pk = 0.0f;
        const float k_slow_atk = 1.0f - fm_expf(-((float)MC_SUB / (float)FS) / 0.240f);
        const float k_slow_rel = 1.0f - fm_expf(-((float)MC_SUB / (float)FS) / 1.200f);

        for (i = 0u; i < n; i += MC_SUB) {
            uint32_t end = (i + MC_SUB <= n) ? (i + MC_SUB) : n;
            float a = 0.0f, want = 0.0f, o, g1, dg;
            for (j = i; j < end; j++) {
                float al = fm_fabsf(l[j]), ar = fm_fabsf(r[j]);
                float x = al > ar ? al : ar;
                if (x > a) a = x;
            }
            if (comp_on && a > 1e-6f) {
                float lvl_db = 6.02059991f * fm_log2f(a);
                float d = lvl_db - thr_db;
                if (d > -3.0f && d < 3.0f) {
                    float u = d + 3.0f;
                    want = (u * u * slope) * (1.0f / 12.0f);
                } else if (d >= 3.0f) {
                    want = d * slope;
                }
            }
            if (want > gr)
                gr += (want - gr) * k_atk;
            else
                gr += (want - gr) * k_rel;
            o = gr;
            if (auto_rel) {
                if (gr > slow)
                    slow += (gr - slow) * k_slow_atk;
                else
                    slow += (gr - slow) * k_slow_rel;
                if (slow > o) o = slow;
            } else {
                slow = 0.0f;
            }
            if (o > pk) pk = o;
            g1 = fm_db2lin(gain_db - o);
            dg = (g1 - g0) / (float)(end - i);
            if (g0 != 1.0f || g1 != 1.0f) {
                for (j = i; j < end; j++) {
                    float g = (j + 1u == end) ? g1 : (g0 + dg * (float)(j - i + 1u));
                    l[j] *= g;
                    r[j] *= g;
                }
            }
            g0 = g1;
        }
        ul_mc_f32.gr_db = fm_flush(gr);
        ul_mc_f32.slow_db = fm_flush(slow);
        ul_mc_f32.g_lin = g0;
        ul_mc_f32.gr_pk_db = pk;
    }
    return ul_mlim_f32.on;
}

/* C1-continuous ADAA2 emergency soft-saturation knee from -0.5 dBTP (0.944061f) to < 1.0f:
 * 100% strictly linear (zero THD / zero ADAA state smear) for |x| <= 0.944061f. */
static inline float ul_soft_sat_f32(float x, fm_adaa2_t *st)
{
    const float k = UL_SAT_KNEE_F32;
    const float h = UL_SAT_CEIL_F32 - UL_SAT_KNEE_F32;
    float x_lin, x_over, y;
    if (fm_fabsf(x) <= k && st->x1 == 0.0f && st->x2 == 0.0f)
        return x;
    x_lin = fm_clampf(x, -k, k);
    x_over = x - x_lin;
    y = x_lin + h * fm_tanh_adaa2(x_over / h, st);
    return fm_clampf(y, -UL_SAT_CEIL_F32, UL_SAT_CEIL_F32);
}

static inline float ul_spk_bass_f32(float m)
{
    const float k_lp = 692.0f / 32768.0f;
    float a, t, u;
    ul_mast_f32.sb_lp[0] += (m - ul_mast_f32.sb_lp[0]) * k_lp;
    ul_mast_f32.sb_lp[1] += (ul_mast_f32.sb_lp[0] - ul_mast_f32.sb_lp[1]) * k_lp;
    ul_mast_f32.sb_lp[2] += (ul_mast_f32.sb_lp[1] - ul_mast_f32.sb_lp[2]) * k_lp;
    ul_mast_f32.sb_lp[3] += (ul_mast_f32.sb_lp[2] - ul_mast_f32.sb_lp[3]) * k_lp;
    a = fm_fabsf(ul_mast_f32.sb_lp[3]);
    if (a > ul_mast_f32.sb_env)
        ul_mast_f32.sb_env += (a - ul_mast_f32.sb_env) * 0.25f;
    else if (ul_mast_f32.sb_env > 0.0f)
        ul_mast_f32.sb_env = fm_flush(ul_mast_f32.sb_env * (1.0f - 1.0f / 2048.0f));
    t = fm_clampf(ul_mast_f32.sb_lp[3] * 8.0f, -ul_mast_f32.sb_env, ul_mast_f32.sb_env);
    ul_mast_f32.sb_h[0] += (t - ul_mast_f32.sb_h[0]) * (1.0f / 32.0f);
    u = t - ul_mast_f32.sb_h[0];
    ul_mast_f32.sb_h[1] += (u - ul_mast_f32.sb_h[1]) * (1.0f / 32.0f);
    u -= ul_mast_f32.sb_h[1];
    ul_mast_f32.sb_hl += (u - ul_mast_f32.sb_hl) * (1.0f / 8.0f);
    return ul_mast_f32.sb_hl * 1.5f;
}

static float ul_pre_lim_pk_l, ul_pre_lim_pk_r;
static uint32_t ul_pre_lim_sat_hits;
static void ul_pre_lim_reset_metrics(void)
{
    ul_pre_lim_pk_l = 0.0f;
    ul_pre_lim_pk_r = 0.0f;
    ul_pre_lim_sat_hits = 0u;
}

/* v5.33 Master-bus Vinyl Sim (SP-404 / LO-FI flavor: wow/flutter + warm saturation + subtle crackle) */
static uint8_t ul_vinyl_on;
static uint8_t ul_vinyl_amt = 64u;
static struct {
    float buf_l[256], buf_r[256];
    uint32_t wp;
    float wow_ph, flt_ph;
    float lp_l, lp_r;
    uint32_t rng_s;
} ul_vinyl_st = { .rng_s = 0x5A3C91D5u };

static void ul_vinyl_block_f32(float *l, float *r, uint32_t n)
{
    if (!ul_vinyl_on || ul_vinyl_amt == 0u) return;
    float amt = (float)ul_vinyl_amt * (1.0f / 127.0f);
    for (uint32_t i = 0u; i < n; i++) {
        ul_vinyl_st.buf_l[ul_vinyl_st.wp & 255u] = l[i];
        ul_vinyl_st.buf_r[ul_vinyl_st.wp & 255u] = r[i];
        ul_vinyl_st.wow_ph += 0.55f / 44100.0f;
        if (ul_vinyl_st.wow_ph >= 1.0f) ul_vinyl_st.wow_ph -= 1.0f;
        ul_vinyl_st.flt_ph += 6.1f / 44100.0f;
        if (ul_vinyl_st.flt_ph >= 1.0f) ul_vinyl_st.flt_ph -= 1.0f;
        float wsin = sinf(6.2831853f * ul_vinyl_st.wow_ph);
        float fsin = sinf(6.2831853f * ul_vinyl_st.flt_ph);
        float del = 48.0f + amt * (18.0f * wsin + 3.0f * fsin);
        uint32_t d0 = (uint32_t)del;
        float fr = del - (float)d0;
        float vl = ul_vinyl_st.buf_l[(ul_vinyl_st.wp - d0) & 255u] * (1.0f - fr)
                 + ul_vinyl_st.buf_l[(ul_vinyl_st.wp - d0 - 1u) & 255u] * fr;
        float vr = ul_vinyl_st.buf_r[(ul_vinyl_st.wp - d0) & 255u] * (1.0f - fr)
                 + ul_vinyl_st.buf_r[(ul_vinyl_st.wp - d0 - 1u) & 255u] * fr;
        /* Warm SP-style soft saturation + subtle rolloff */
        float drv = 1.0f + amt * 0.65f;
        vl = vl * drv / (1.0f + fm_fabsf(vl * drv) * 0.45f * amt);
        vr = vr * drv / (1.0f + fm_fabsf(vr * drv) * 0.45f * amt);
        float cut = 0.65f - 0.30f * amt;
        ul_vinyl_st.lp_l += (vl - ul_vinyl_st.lp_l) * cut;
        ul_vinyl_st.lp_r += (vr - ul_vinyl_st.lp_r) * cut;
        /* Subtle dust hiss & rare vinyl crackle */
        uint32_t rs = ul_vinyl_st.rng_s * 1664525u + 1013904223u;
        ul_vinyl_st.rng_s = rs;
        float nz = ((float)(int32_t)(rs >> 16) * (1.0f / 32768.0f)) * 0.0018f * amt;
        float pop = ((rs & 0xFFFFFu) == 0x777u) ? (0.045f * amt) : 0.0f;
        l[i] = ul_vinyl_st.lp_l + nz + pop;
        r[i] = ul_vinyl_st.lp_r + nz - pop * 0.7f;
        ul_vinyl_st.wp++;
    }
}

static __attribute__((noinline)) void ul_master_out_f32(float *l, float *r, uint32_t n, int lim_on)
{
    uint32_t i;
    float gr_pk = lim_on ? ul_mc_f32.gr_pk_db : 0.0f;
    float saf_gr_pk = 0.0f;
    int had_signal = 0;

    if (ul_vinyl_on && ul_vinyl_amt > 0u)
        ul_vinyl_block_f32(l, r, n);

    if (lim_env == LIM_T && dc_l == 0 && dc_r == 0 && dce_l == 0 && dce_r == 0) {
        memset(&ul_mast_f32, 0, sizeof ul_mast_f32);
        ul_mast_f32.saf_env = UL_DBTP_1_LIN;
        if (!lim_on)
            ul_mlim_reset_f32(&ul_mlim_f32);
    }
    if (ul_mast_f32.saf_env < UL_DBTP_1_LIN)
        ul_mast_f32.saf_env = UL_DBTP_1_LIN;

    for (i = 0u; i < n; i++) {
        float xl = l[i], xr = r[i];
        float yl, yr;
        if (!isfinite(xl)) xl = 0.0f;
        if (!isfinite(xr)) xr = 0.0f;
        if (xl != 0.0f || xr != 0.0f)
            had_signal = 1;

        /* ~10.5 Hz float32 DC blocker (fast settling, zero bass loss) */
        yl = xl - ul_mast_f32.dc_x[0] + 0.9985f * ul_mast_f32.dc_y[0];
        ul_mast_f32.dc_x[0] = xl;
        ul_mast_f32.dc_y[0] = fm_flush(yl);
        yr = xr - ul_mast_f32.dc_x[1] + 0.9985f * ul_mast_f32.dc_y[1];
        ul_mast_f32.dc_x[1] = xr;
        ul_mast_f32.dc_y[1] = fm_flush(yr);
        {
            float axl = fm_fabsf(yl), axr = fm_fabsf(yr);
            if (axl > ul_pre_lim_pk_l) ul_pre_lim_pk_l = axl;
            if (axr > ul_pre_lim_pk_r) ul_pre_lim_pk_r = axr;
            if (axl > UL_SAT_KNEE_F32 || axr > UL_SAT_KNEE_F32)
                ul_pre_lim_sat_hits++;
        }

        if (fx_lowcut) {
            float k = (fx_lowcut == 2u) ? (1.0f / 32.0f) : (1.0f / 64.0f);
            float b = (fx_lowcut == 2u) ? ul_spk_bass_f32(0.5f * (yl + yr)) : 0.0f;
            ul_mast_f32.lc_s[0][0] += (yl - ul_mast_f32.lc_s[0][0]) * k;
            yl -= ul_mast_f32.lc_s[0][0];
            ul_mast_f32.lc_s[0][1] += (yl - ul_mast_f32.lc_s[0][1]) * k;
            yl = (yl - ul_mast_f32.lc_s[0][1]) + b;

            ul_mast_f32.lc_s[1][0] += (yr - ul_mast_f32.lc_s[1][0]) * k;
            yr -= ul_mast_f32.lc_s[1][0];
            ul_mast_f32.lc_s[1][1] += (yr - ul_mast_f32.lc_s[1][1]) * k;
            yr = (yr - ul_mast_f32.lc_s[1][1]) + b;
        }

        if (lim_on) {
            ul_mlim_step_f32(&ul_mlim_f32, &yl, &yr);
            if (ul_mlim_f32.gr_db > saf_gr_pk)
                saf_gr_pk = ul_mlim_f32.gr_db;
        } else {
            /* v5.25: Smooth soft-knee safety limiter (linear <= 0.78, smooth-attack envelope
             * targeting -1.0 dBTP = 0.89125f with zero hard flat-topping on 2+ note chords). */
            float tpl = ul_tp4x_sample(&ul_mast_f32.saf_tp, 0, yl);
            float tpr = ul_tp4x_sample(&ul_mast_f32.saf_tp, 1, yr);
            float a = fm_fabsf(yl) > fm_fabsf(yr) ? fm_fabsf(yl) : fm_fabsf(yr);
            if (tpl > a) a = tpl;
            if (tpr > a) a = tpr;
            const float soft_knee = 0.78f;
            float tgt = (a > soft_knee) ? (soft_knee + (a - soft_knee) * 1.15f) : UL_DBTP_1_LIN;
            if (tgt < a) tgt = a;
            if (tgt > ul_mast_f32.saf_env) {
                /* Fast 0.35 ms smooth attack (avoids 0-sample flat-top distortion) */
                ul_mast_f32.saf_env += (tgt - ul_mast_f32.saf_env) * 0.28f;
                ul_mast_f32.saf_hold = UL_LIM_HOLD;
            } else if (ul_mast_f32.saf_hold) {
                ul_mast_f32.saf_hold--;
            } else if (ul_mast_f32.saf_env > UL_DBTP_1_LIN) {
                ul_mast_f32.saf_env -= (ul_mast_f32.saf_env - UL_DBTP_1_LIN) * (1.0f / 4096.0f);
                if (ul_mast_f32.saf_env < UL_DBTP_1_LIN)
                    ul_mast_f32.saf_env = UL_DBTP_1_LIN;
            }
            if (ul_mast_f32.saf_env > UL_DBTP_1_LIN) {
                float g = UL_DBTP_1_LIN / ul_mast_f32.saf_env;
                float g_db = -6.02059991f * fm_log2f(g);
                yl *= g;
                yr *= g;
                if (g_db > saf_gr_pk)
                    saf_gr_pk = g_db;
            }
            /* v5.26: Measure POST-gain peak (never pre-gain 'a'!) so settled sustained chords
             * are 100% linear with zero per-cycle hard-knee crest chopping, obeying -1.0 dBTP ceiling. */
            float a_post = fm_fabsf(yl) > fm_fabsf(yr) ? fm_fabsf(yl) : fm_fabsf(yr);
            if (a_post > UL_DBTP_1_LIN) {
                float g_em = UL_DBTP_1_LIN / a_post;
                yl *= g_em;
                yr *= g_em;
            }
        }

        /* Strictly linear below -1.0 dBTP (safety/lookahead limited); only emergency > -0.5 dBTP soft-clips */
        l[i] = (fm_fabsf(yl) > UL_SAT_KNEE_F32 || ul_mast_f32.sat[0].x1 != 0.0f || ul_mast_f32.sat[0].x2 != 0.0f)
             ? ul_soft_sat_f32(yl, &ul_mast_f32.sat[0]) : yl;
        r[i] = (fm_fabsf(yr) > UL_SAT_KNEE_F32 || ul_mast_f32.sat[1].x1 != 0.0f || ul_mast_f32.sat[1].x2 != 0.0f)
             ? ul_soft_sat_f32(yr, &ul_mast_f32.sat[1]) : yr;
    }
    if (had_signal)
        dce_l = 1;
    ul_lufs_master.gr_db = gr_pk + saf_gr_pk;
}
#endif

/* Kick-triggered / MIDI Note / beat-PUMP tempo-synced sidechain ducking (G_DRREV: 0..127) */
static uint8_t ul_duck_trig;
static uint32_t ul_duck_pump_acc;
static int32_t ul_duck_env;       /* 0..32768: 32768 at trigger, decays to 0 over 1/8 note */
static int32_t ul_duck_gain = 32768;
static uint8_t ul_duck_rel = 64u;          /* v5.33: 0..127 (64 = default half-beat release) */
static uint8_t ul_duck_bypass_mask = 0u;   /* v5.33: per-track ducking bypass bitmask (bits 0..7) */

static void ul_duck_hit(void)
{
    if (ul_ext.duck_src == 0u || ul_ext.duck_src == 2u)
        ul_duck_trig = 1;
}

static void duell_duck_midi(uint32_t ch, uint32_t note)
{
    if (ul_ext.duck_src != 1u && ul_ext.duck_src != 2u)
        return;
    if (ul_ext.duck_ch && ul_ext.duck_ch != (uint8_t)((ch & 15u) + 1u))
        return;
    if (ul_ext.duck_note && ul_ext.duck_note != (uint8_t)((note & 127u) + 1u))
        return;
    ul_duck_trig = 1;
}

static void ul_duck_block(uint32_t n)
{
    int32_t amt = clamp(song.g[G_DRREV], 0, 127);
    if (!amt) {
        ul_duck_trig = 0;
        ul_duck_pump_acc = 0;
        ul_duck_env = 0;
        ul_duck_gain = 32768;
        return;
    }
    if (ul_ext.duck_src == 3u && song.playing) {
        uint32_t q = beat_samples();
        ul_duck_pump_acc += n;
        if (ul_duck_pump_acc >= q) {
            ul_duck_pump_acc -= q;
            ul_duck_trig = 1;
        }
    } else if (!song.playing) {
        ul_duck_pump_acc = 0;
    }
    if (ul_duck_trig) {
        ul_duck_trig = 0;
        ul_duck_env = 32768;
    } else if (ul_duck_env > 0) {
        uint32_t rel_scale = 32u + (uint32_t)ul_duck_rel; /* 32..159 (~0.5x..2.5x half-beat) */
        uint32_t rel_blks = ((beat_samples() >> 1) * rel_scale / 96u) / (n ? n : CTL);
        int32_t step = rel_blks > 0u ? (int32_t)(32768u / rel_blks) : 4096;
        ul_duck_env -= step > 0 ? step : 1;
        if (ul_duck_env < 0)
            ul_duck_env = 0;
    }
    /* Smooth quadratic curve: deeper dip at hit, musical lift + slew to prevent step clicks */
    {
        int32_t c = (ul_duck_env * ul_duck_env) >> 15;
        int32_t dip = (c * amt * 230) >> 15;             /* up to ~-20 dB at DUCK 127 */
        int32_t tgt = 32768 - clamp(dip, 0, 29491);
        int32_t diff = tgt - ul_duck_gain;
        if (diff < 0)
            ul_duck_gain += diff >> 1;                   /* fast smooth attack (~1.5 ms) */
        else
            ul_duck_gain += diff >> 2;                   /* smooth click-free release */
        if (abs(tgt - ul_duck_gain) < 4) ul_duck_gain = tgt;
    }
}

#endif /* UNLEASHED_FX_MASTER_UL_H */
