/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 cartesive (FuMi-1), Felucca Unleashed Contributors
 * FuMi-1 Suite (v0.15):
 *   1. Microtonal temperaments (EQUAL, SUIKO 純正律, KOTO Pythagorean, USER +-50ct) + DEPTH (0..150%) + A4 (430..445 Hz)
 *   2. Japanese scale masks (IN 陰, YO 陽, MINYO 民謡) + Scale-next-degree sprung bend target
 *   3. Expressive articulation: Yoin (余韻 uniform post-release decay 20ms..8s),
 *      Hikiiro (-40c pluck dip / 150ms), Atooshi (+100c delayed push @ 200ms),
 *      Oshide (+200c smoothed finger squeeze), Hermite S-curve sprung bend (hold / tap-flick)
 *   4. Pair-Trill (KA-ta asymmetric rhythm & accent) + Oroshi (颪 exponential accelerando) */
#ifndef UNLEASHED_FUMI_SUITE_C
#define UNLEASHED_FUMI_SUITE_C

enum { FUMI_TN_EQUAL, FUMI_TN_SUIKO, FUMI_TN_KOTO, FUMI_TN_USER, FUMI_TN_N };
enum { FUMI_BT_SEMI, FUMI_BT_WHOLE, FUMI_BT_SCALE, FUMI_BT_N };
enum { FUMI_ORO_DEF, FUMI_ORO_NONE, FUMI_ORO_SHORT, FUMI_ORO_MED, FUMI_ORO_LONG, FUMI_ORO_N };

static const char *const FUMI_TN_NAMES[FUMI_TN_N] = {"EQUAL", "SUIKO", "KOTO", "USER"};
static const char *const FUMI_BT_NAMES[FUMI_BT_N] = {"SEMI", "WHOLE", "SCALE"};
static const char *const FUMI_ORO_NAMES[FUMI_ORO_N] = {"AUTO", "NONE", "SHORT", "MED", "LONG"};

/* Cent offsets x10 per semitone above ROOT (exact measurements from fumi-1 tuning.c):
 *   SUIKO: measured ST-50 shigin (fa -20.8c, ti-flat -25.0c, do -16.0c)
 *   KOTO : Pythagorean pure fifths / fourths (hirajoshi) */
static const int16_t FUMI_TN_C10[FUMI_TN_N][12] = {
    {0,    0,   0,   0,   0,   0,    0,   0,    0,   0,   0,   0},
    {0, -208,   0,   0,   0,   0, -250,   0, -160,   0,   0,   0},
    {0,  -98,  39, -59,  78, -20, -117,  20,  -78,  59, -39,  98},
    {0,    0,   0,   0,   0,   0,    0,   0,    0,   0,   0,   0},
};

/* 12000 * log2(a4 / 440.0) in tenths of a cent for A4 = 430..445 Hz */
static const int16_t FUMI_A4_C10[16] = {
    -398, -358, -318, -278, -238, -198, -158, -118, -79, -39, 0, 39, 79, 118, 157, 196
};

/* 101-entry post-key-up block multiplier for Yoin 1..100: t_60 = 20ms * 2^(y * 8.64 / 100), blk = 32 / 44100 s */
static const float FUMI_YO_BLK[101] = {
    1.00000000f, 0.78973889f, 0.80065017f, 0.81106500f, 0.82099828f, 0.83046536f, 0.83948194f, 0.84806388f,
    0.85622718f, 0.86398779f, 0.87136159f, 0.87836429f, 0.88501138f, 0.89131808f, 0.89729926f, 0.90296945f,
    0.90834280f, 0.91343304f, 0.91825346f, 0.92281694f, 0.92713587f, 0.93122223f, 0.93508753f, 0.93874280f,
    0.94219866f, 0.94546526f, 0.94855233f, 0.95146917f, 0.95422466f, 0.95682726f, 0.95928507f, 0.96160578f,
    0.96379672f, 0.96586486f, 0.96781685f, 0.96965897f, 0.97139722f, 0.97303727f, 0.97458452f, 0.97604407f,
    0.97742078f, 0.97871924f, 0.97994380f, 0.98109857f, 0.98218746f, 0.98321416f, 0.98418216f, 0.98509477f,
    0.98595509f, 0.98676609f, 0.98753056f, 0.98825113f, 0.98893030f, 0.98957041f, 0.99017369f, 0.99074224f,
    0.99127804f, 0.99178296f, 0.99225876f, 0.99270711f, 0.99312959f, 0.99352767f, 0.99390276f, 0.99425617f,
    0.99458915f, 0.99490288f, 0.99519846f, 0.99547694f, 0.99573931f, 0.99598648f, 0.99621935f, 0.99643873f,
    0.99664539f, 0.99684009f, 0.99702350f, 0.99719628f, 0.99735905f, 0.99751237f, 0.99765681f, 0.99779287f,
    0.99792104f, 0.99804177f, 0.99815549f, 0.99826262f, 0.99836353f, 0.99845859f, 0.99854812f, 0.99863246f,
    0.99871191f, 0.99878674f, 0.99885722f, 0.99892362f, 0.99898616f, 0.99904506f, 0.99910055f, 0.99915281f,
    0.99920204f, 0.99924841f, 0.99929208f, 0.99933322f, 0.99937197f,
};

/* Mirror of seq.c SCALE_MASK[23] (incl. IN/YO/MINYO + HIRA/IWATO/KUMOI/RYUKYU) for Scale bend target calculation */
static const uint16_t FUMI_SCALE_MASK[23] = {
    0xFFF,
    (1 << 0) | (1 << 2) | (1 << 4) | (1 << 5) | (1 << 7) | (1 << 9) | (1 << 11),
    (1 << 0) | (1 << 2) | (1 << 3) | (1 << 5) | (1 << 7) | (1 << 8) | (1 << 10),
    (1 << 0) | (1 << 2) | (1 << 3) | (1 << 5) | (1 << 7) | (1 << 9) | (1 << 10),
    (1 << 0) | (1 << 2) | (1 << 4) | (1 << 5) | (1 << 7) | (1 << 9) | (1 << 10),
    (1 << 0) | (1 << 2) | (1 << 4) | (1 << 7) | (1 << 9),
    (1 << 0) | (1 << 3) | (1 << 5) | (1 << 7) | (1 << 10),
    (1 << 0) | (1 << 2) | (1 << 3) | (1 << 5) | (1 << 7) | (1 << 8) | (1 << 11),
    (1 << 0) | (1 << 1) | (1 << 3) | (1 << 5) | (1 << 7) | (1 << 8) | (1 << 10),
    (1 << 0) | (1 << 2) | (1 << 4) | (1 << 6) | (1 << 7) | (1 << 9) | (1 << 11),
    (1 << 0) | (1 << 1) | (1 << 3) | (1 << 5) | (1 << 6) | (1 << 8) | (1 << 10),
    (1 << 0) | (1 << 2) | (1 << 3) | (1 << 5) | (1 << 7) | (1 << 9) | (1 << 11),
    (1 << 0) | (1 << 3) | (1 << 5) | (1 << 6) | (1 << 7) | (1 << 10),
    (1 << 0) | (1 << 2) | (1 << 4) | (1 << 6) | (1 << 8) | (1 << 10),
    (1 << 0) | (1 << 1) | (1 << 3) | (1 << 4) | (1 << 6) | (1 << 7) | (1 << 9) | (1 << 10),
    (1 << 0) | (1 << 2) | (1 << 3) | (1 << 5) | (1 << 6) | (1 << 8) | (1 << 9) | (1 << 11),
    (1 << 0) | (1 << 1) | (1 << 5) | (1 << 7) | (1 << 8),   /* IN */
    (1 << 0) | (1 << 2) | (1 << 5) | (1 << 7) | (1 << 9),   /* YO */
    (1 << 0) | (1 << 3) | (1 << 5) | (1 << 7) | (1 << 10),  /* MINYO */
    (1 << 0) | (1 << 2) | (1 << 3) | (1 << 7) | (1 << 8),   /* HIRA */
    (1 << 0) | (1 << 1) | (1 << 5) | (1 << 6) | (1 << 10),  /* IWATO */
    (1 << 0) | (1 << 2) | (1 << 3) | (1 << 7) | (1 << 9),   /* KUMOI */
    (1 << 0) | (1 << 4) | (1 << 5) | (1 << 7) | (1 << 11),  /* RYUKYU */
};

/* Parameter normalization helpers (0-initialized ul_ext = stock/default values) */
static inline int32_t fumi_depth_pct(void)
{
    return ul_ext.fumi_depth_raw == 0u ? 100 : (int32_t)ul_ext.fumi_depth_raw - 1;
}
static inline void fumi_depth_set(int32_t pct)
{
    pct = pct < 0 ? 0 : pct > 150 ? 150 : pct;
    ul_ext.fumi_depth_raw = (pct == 100) ? 0u : (uint8_t)(pct + 1);
}
static inline int32_t fumi_a4_hz(void)
{
    int32_t off = ul_ext.fumi_a4_off;
    return 440 + (off < -10 ? -10 : off > 5 ? 5 : off);
}
static inline void fumi_a4_set(int32_t hz)
{
    hz = hz < 430 ? 430 : hz > 445 ? 445 : hz;
    ul_ext.fumi_a4_off = (int8_t)(hz - 440);
}
static inline int32_t fumi_bend_time_ms(const ul_fumi_trk_t *f)
{
    return f->bend_time == 0u ? 90 : (int32_t)(20u + (uint32_t)f->bend_time * 2u);
}
static inline int32_t fumi_pair_gap(const ul_fumi_trk_t *f)
{
    return f->pair_gap < 30u || f->pair_gap > 50u ? 42 : (int32_t)f->pair_gap;
}
static inline int32_t fumi_ta_lvl(const ul_fumi_trk_t *f)
{
    return f->ta_lvl < 30u || f->ta_lvl > 100u ? 64 : (int32_t)f->ta_lvl;
}
static inline int32_t fumi_jitter_pct(const ul_fumi_trk_t *f)
{
    return f->jitter == 0u ? 5 : (int32_t)(f->jitter > 21u ? 20u : f->jitter - 1u);
}

/* Effective temperament offset in tenths of a cent for pitch class 0..11 above ROOT */
static inline int32_t fumi_temper_c10(uint32_t pc)
{
    uint32_t t = ul_ext.fumi_temper % FUMI_TN_N;
    pc %= 12u;
    if (t == FUMI_TN_EQUAL)
        return 0;
    if (t == FUMI_TN_USER)
        return (int32_t)ul_ext.fumi_user_cents[pc] * 10;
    return (int32_t)FUMI_TN_C10[t][pc] * fumi_depth_pct() / 100;
}

static inline int32_t fumi_a4_offset_c10(void)
{
    int32_t idx = ul_ext.fumi_a4_off + 10;
    idx = idx < 0 ? 0 : idx > 15 ? 15 : idx;
    return FUMI_A4_C10[idx];
}

/* Real-time per-voice / per-track articulation & bend state */
typedef struct {
    float cur, from, to, dur_ms, t_ms;
    uint8_t active, flick, hold_dir;
} fumi_bend_st_t;

static float fumi_yo_g[NTRK][NVOICE];
static uint32_t fumi_voice_blk[NTRK][NVOICE];
static float fumi_oshide_cur[NTRK];
static uint8_t fumi_last_note[NTRK];
static fumi_bend_st_t fumi_bend[NTRK];

/* Oroshi / Pair-Trill runtime state */
static float fumi_oro_mult[NTRK];
static float fumi_oro_start[NTRK];
static uint32_t fumi_arp_cached_dur[NTRK];
static uint32_t fumi_rng_st = 0x5A17C391u;

static inline float fumi_frand(void)
{
    fumi_rng_st = fumi_rng_st * 1664525u + 1013904223u;
    return (float)(fumi_rng_st >> 8) * (1.0f / 16777216.0f);
}

static inline float fumi_scale_up_cents(const track_t *t, uint8_t note)
{
    int32_t scl = t->p[P_SCALE];
    uint16_t mask = FUMI_SCALE_MASK[scl < 0 ? 0 : scl >= 23 ? 0 : scl];
    int32_t r = (int32_t)t->p[P_ROOT];
    int32_t s;
    if (mask == 0xFFF)
        return 100.0f;
    for (s = 1; s <= 12; s++) {
        uint32_t deg = (uint32_t)(((int32_t)note + s - r + 120) % 12);
        if ((mask >> deg) & 1u)
            return (float)(s * 100);
    }
    return 100.0f;
}

static inline void fumi_bend_trigger(uint32_t ti, int dir_up, int down, int flick)
{
    ti %= NTRK;
    const ul_fumi_trk_t *ft = &ul_ext.fumi[ti];
    fumi_bend_st_t *b = &fumi_bend[ti];
    const track_t *t = &trk[ti];
    float t_ms = (float)fumi_bend_time_ms(ft);
    if (down) {
        float tgt = dir_up ? (ft->bend_tgt == FUMI_BT_SCALE
                                  ? fumi_scale_up_cents(t, fumi_last_note[ti] ? fumi_last_note[ti] : 60u)
                                  : (ft->bend_tgt == FUMI_BT_WHOLE ? 200.0f : 100.0f))
                           : -40.0f;
        b->from = b->cur;
        b->to = tgt;
        b->dur_ms = t_ms;
        b->t_ms = 0.0f;
        b->flick = (uint8_t)(flick != 0);
        b->active = 1u;
        b->hold_dir = (uint8_t)(dir_up ? 1u : 2u);
    } else {
        b->hold_dir = 0u;
        if (b->active && b->dur_ms > 0.0f) {
            b->flick = 1u;   /* tap-flick: finish the rise, then spring back cleanly */
        } else if (b->cur != 0.0f) {
            b->from = b->cur;
            b->to = 0.0f;
            b->dur_ms = t_ms * 1.25f;
            b->t_ms = 0.0f;
            b->flick = 0u;
            b->active = 0u;
        }
    }
}

static inline void fumi_track_block(uint32_t ti, const track_t *t)
{
    const float blk_ms = 32.0f * (1000.0f / 44100.0f);
    const ul_fumi_trk_t *ft = &ul_ext.fumi[ti];
    fumi_bend_st_t *b = &fumi_bend[ti];
    float osh_tgt = (float)ft->oshide * (200.0f / 127.0f);
    if (fumi_oshide_cur[ti] != osh_tgt) {
        fumi_oshide_cur[ti] += (osh_tgt - fumi_oshide_cur[ti]) * 0.0239f;   /* ~80 ms S-feel arrival */
        if (fumi_oshide_cur[ti] < 0.01f && osh_tgt == 0.0f)
            fumi_oshide_cur[ti] = 0.0f;
    }
    (void)t;
    if (b->dur_ms > 0.0f) {
        b->t_ms += blk_ms;
        float u = b->t_ms / b->dur_ms;
        if (u >= 1.0f) {
            b->cur = b->to;
            b->dur_ms = 0.0f;
            if (b->flick) {
                b->flick = 0u;
                b->active = 0u;
                if (b->cur != 0.0f) {
                    b->from = b->cur;
                    b->to = 0.0f;
                    b->dur_ms = (float)fumi_bend_time_ms(ft) * 1.25f;
                    b->t_ms = 0.0f;
                }
            }
        } else {
            float s = u * u * (3.0f - 2.0f * u);   /* cubic Hermite S-curve */
            b->cur = b->from + (b->to - b->from) * s;
        }
    }
}

static inline void fumi_voice_start(uint32_t ti, uint32_t vi, uint8_t note)
{
    ti %= NTRK;
    if (vi < NVOICE) {
        fumi_yo_g[ti][vi] = 1.0f;
        fumi_voice_blk[ti][vi] = 0u;
    }
    fumi_last_note[ti] = note;
}

static inline float fumi_voice_yoin_mult(uint32_t ti, uint32_t vi, int gate)
{
    uint32_t y = ul_ext.fumi[ti].yoin;
    if (gate || y == 0u || vi >= NVOICE) {
        if (vi < NVOICE)
            fumi_yo_g[ti][vi] = 1.0f;
        return 1.0f;
    }
    if (y > 100u)
        y = 100u;
    fumi_yo_g[ti][vi] *= FUMI_YO_BLK[y];
    return fumi_yo_g[ti][vi];
}

static inline int32_t fumi_voice_pitch_c10(uint32_t ti, uint32_t vi, const track_t *t, uint8_t note, int oneshot)
{
    const ul_fumi_trk_t *ft = &ul_ext.fumi[ti];
    uint32_t blk = vi < NVOICE ? fumi_voice_blk[ti][vi]++ : 0u;
    int32_t c10;
    float extra;
    if (oneshot)
        return 0;
    c10 = fumi_a4_offset_c10() + fumi_temper_c10((uint32_t)((int32_t)note - (int32_t)t->p[P_ROOT] + 120) % 12u);
    extra = fumi_oshide_cur[ti] + fumi_bend[ti].cur;
    if (ft->hikiiro > 0u || ft->atooshi > 0u) {
        float ms = (float)blk * (32.0f * (1000.0f / 44100.0f));
        if (ft->hikiiro > 0u && ms < 150.0f)
            extra -= (0.4f * (float)ft->hikiiro) * (1.0f - ms / 150.0f);
        if (ft->atooshi > 0u && ms > 200.0f) {
            float push = (float)ft->atooshi;
            extra += ms >= 260.0f ? push : push * (ms - 200.0f) / 60.0f;
        }
    }
    if (extra != 0.0f)
        c10 += (int32_t)(extra >= 0.0f ? extra * 10.0f + 0.5f : extra * 10.0f - 0.5f);
    return c10;
}

static inline uint32_t fumi_oro_effective_mode(const track_t *t, const ul_fumi_trk_t *ft)
{
    uint32_t o = ft->oro_len % FUMI_ORO_N;
    if (o != FUMI_ORO_DEF)
        return o;
    return (t->p[P_AMODE] == 18 /* AM_OROSHI */) ? FUMI_ORO_LONG : FUMI_ORO_NONE;
}

static inline void fumi_oro_reset(uint32_t ti)
{
    ti %= NTRK;
    const ul_fumi_trk_t *ft = &ul_ext.fumi[ti];
    uint32_t o = fumi_oro_effective_mode(&trk[ti], ft);
    if (o >= FUMI_ORO_SHORT && o <= FUMI_ORO_LONG) {
        fumi_oro_start[ti] = fumi_oro_mult[ti] = 3.0f;
    } else {
        fumi_oro_start[ti] = fumi_oro_mult[ti] = 1.0f;
    }
    fumi_arp_cached_dur[ti] = 0u;
}

static inline uint32_t fumi_arp_vel(const track_t *t)
{
    uint32_t ti = (uint32_t)(t - trk) % NTRK;
    const ul_fumi_trk_t *ft = &ul_ext.fumi[ti];
    int ta = (t->arp_idx & 1u) != 0u;
    if (ta)
        return (uint32_t)fumi_ta_lvl(ft);
    return 127u;
}

static uint32_t fumi_arp_dur(track_t *t, uint32_t period, int32_t sw, int advance)
{
    uint32_t ti = (uint32_t)(t - trk) % NTRK;
    const ul_fumi_trk_t *ft = &ul_ext.fumi[ti];
    static uint32_t last_period[NTRK];
    if (!advance && fumi_arp_cached_dur[ti] > 0u && last_period[ti] == period)
        return fumi_arp_cached_dur[ti];
    last_period[ti] = period;

    if (fumi_oro_start[ti] < 1.0f)
        fumi_oro_start[ti] = fumi_oro_mult[ti] = 1.0f;

    if (advance && fumi_oro_mult[ti] > 1.0f) {
        static const float ORO_T[5] = {0.0f, 0.0f, 1.5f, 3.0f, 5.0f};
        uint32_t o = fumi_oro_effective_mode(t, ft);
        float sec = o <= FUMI_ORO_LONG ? ORO_T[o] : 0.0f;
        if (sec <= 0.0f) {
            fumi_oro_mult[ti] = 1.0f;
        } else {
            float r = 1.0f - (float)period * (fumi_oro_start[ti] - 1.0f) / (sec * (float)FS);
            r = r < 0.30f ? 0.30f : r > 0.98f ? 0.98f : r;
            fumi_oro_mult[ti] *= r;
            if (fumi_oro_mult[ti] < 1.0f)
                fumi_oro_mult[ti] = 1.0f;
        }
    }

    float mult = fumi_oro_mult[ti] >= 1.0f ? fumi_oro_mult[ti] : 1.0f;
    float base = (float)period * mult;
    float q = 1.0f;
    if (fumi_oro_start[ti] > 1.01f) {
        q = (fumi_oro_start[ti] - mult) / (fumi_oro_start[ti] - 1.0f);
        q = q < 0.0f ? 0.0f : q > 1.0f ? 1.0f : q;
    }
    float pair = (float)fumi_pair_gap(ft) * 0.01f;
    float frac = 0.5f + (pair - 0.5f) * q;
    float s = 2.0f * frac * base;
    float l = 2.0f * base - s;
    /* Apply swing offset cleanly */
    if (sw != 0) {
        s += (t->arp_idx & 1u) ? -(float)sw : (float)sw;
        if (s < 64.0f) s = 64.0f;
        l += (t->arp_idx & 1u) ? (float)sw : -(float)sw;
        if (l < 64.0f) l = 64.0f;
    }
    const float flam_floor = 0.045f * 44100.0f;   /* 1984.5 samples = 45 ms anti-flam floor */
    if (s < flam_floor) {
        s = flam_floor;
        l = (2.0f * base - s) > s ? (2.0f * base - s) : s;
    }
    int ta_next = (t->arp_idx & 1u) == 0u;   /* after KA (even), next gap is KA->ta (short); after ta (odd), ta->KA (long) */
    float jit = (float)fumi_jitter_pct(ft) * 0.01f * q;
    float d = ta_next ? s * (1.0f + 0.4f * jit * fumi_frand())
                      : l * (1.0f + jit * fumi_frand());
    uint32_t out = d < 64.0f ? 64u : (uint32_t)d;
    fumi_arp_cached_dur[ti] = out;
    return out;
}

#endif /* UNLEASHED_FUMI_SUITE_C */
