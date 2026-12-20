/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * Multitimbral PARTS configuration & PART OFF track disablement (Lote 18 / v0.12).
 *
 * Persisted inside existing FUN10 globals (G_COUNT == 27 unchanged):
 *   song.g[G_SYNC]  : MODE  (0 = MONO, 1 = LAYER, 2 = SPLIT; legacy 0..5 auto-migrated)
 *   song.g[G_INFO]  : SPLIT offset (-36..+36 around C4 = 60 -> C1..C7)
 *   song.g[G_ENGGO] : packed uint16_t (inert slot, unused by editor/UI):
 *       bits  0..3  : off_mask (bit i = 1 -> Track i+1 is PART OFF; popcount <= 3)
 *       bits  4..7  : lyr_mask (tracks stacked in LAYER mode; always != 0 once normalized)
 *       bits  8..11 : spl_lo   (tracks assigned to SPLIT LOW zone: note < SPLIT)
 *       bits 12..15 : spl_hi   (tracks assigned to SPLIT HI  zone: note >= SPLIT)
 *     Per-track SPLIT zone (lo, hi): (0,0)=---, (1,0)=LOW, (0,1)=HI, (1,1)=FULL.
 *     G_ENGGO == 0 means fresh/legacy project -> auto-normalized cleanly. */

enum { PT_MONO = 0, PT_LAYER = 1, PT_SPLIT = 2, PT_RR = 3, PT_RND = 4, PT_DIVIDE = 5, PT_N = 6 };
enum { SPLZ_NONE = 0, SPLZ_LOW = 1, SPLZ_HI = 2, SPLZ_FULL = 3 };
#define PARTS_SPLIT_BASE 60
#define PARTS_DEFAULT_PACK 0x2130u   /* off=0, lyr=T1+T2 (0x3), spl_lo=T1 (0x1), spl_hi=T2 (0x2) */
#define PARTS_DEFAULT_OFF_MASK ((NTRK > 4u) ? 0xF0u : 0x00u)

/* Round-Robin & Random-Robin runtime routing state */
static uint8_t  parts_rr_cursor = (uint8_t)(NTRK - 1u);
static uint8_t  parts_rr_last_trk = 0u;
static uint32_t parts_rr_rng = 0x7A2B9C1Du;
static uint8_t  parts_note_mask[NTRK][128];

/* Dedicated 8-track PARTS state (low 4 bits synced to song.g[G_ENGGO] for legacy compat) */
typedef struct {
    uint8_t  off_mask;
    uint8_t  lyr_mask;
    uint8_t  spl_lo;
    uint8_t  spl_hi;
    uint16_t synced_raw;
    uint8_t  inited;
    uint8_t  raw_zero_authored;
    /* v5.24 DIVIDE: 3..8 custom octave/semi-octave key zones */
    uint8_t  div_lo[NTRK];
    uint8_t  div_hi[NTRK];
    int8_t   div_oct[NTRK];
    uint8_t  div_inited;
} parts_ext_t;
static parts_ext_t parts_ext;

static void parts_div_ensure_init(void)
{
    if (parts_ext.div_inited)
        return;
    parts_ext.div_inited = 1u;
    /* Default 4 contiguous musical zones (T1 C1..B2, T2 C3..B3, T3 C4..B4, T4 C5..G9; T5..T8 off) */
    static const uint8_t DEF_LO[8] = { 0u, 48u, 60u, 72u, 128u, 128u, 128u, 128u };
    static const uint8_t DEF_HI[8] = { 47u, 59u, 71u, 127u, 0u, 0u, 0u, 0u };
    for (uint32_t i = 0u; i < NTRK; i++) {
        parts_ext.div_lo[i] = (i < 8u) ? DEF_LO[i] : 128u;
        parts_ext.div_hi[i] = (i < 8u) ? DEF_HI[i] : 0u;
        parts_ext.div_oct[i] = 0;
    }
}

static inline uint32_t parts_div_active_mask(void)
{
    uint32_t m = 0u;
    parts_div_ensure_init();
    for (uint32_t i = 0u; i < NTRK; i++)
        if (parts_ext.div_lo[i] <= parts_ext.div_hi[i] && parts_ext.div_hi[i] <= 127u)
            m |= (1u << i);
    return m;
}

static inline uint32_t parts_div_mask_for_note(int32_t note)
{
    uint32_t m = 0u;
    parts_div_ensure_init();
    for (uint32_t i = 0u; i < NTRK; i++) {
        if (parts_ext.div_lo[i] <= parts_ext.div_hi[i] && parts_ext.div_hi[i] <= 127u &&
            note >= (int32_t)parts_ext.div_lo[i] && note <= (int32_t)parts_ext.div_hi[i])
            m |= (1u << i);
    }
    return m;
}

/* All 11 multi-layer combinations of 2, 3, or 4 tracks (bits 0..3 = T1..T4). */
static const uint8_t PARTS_STACKS[11] = {
    0x03u, 0x05u, 0x09u, 0x06u, 0x0Au, 0x0Cu,   /* 2-layer: 1+2, 1+3, 1+4, 2+3, 2+4, 3+4 */
    0x07u, 0x0Bu, 0x0Du, 0x0Eu,                 /* 3-layer: 123, 124, 134, 234 */
    0x0Fu                                        /* 4-layer: ALL */
};

static inline uint32_t parts_all_mask(void)
{
    return (NTRK >= 8u) ? 0xFFu : ((1u << NTRK) - 1u);
}

static inline uint32_t parts_pop4(uint32_t m)
{
    m &= 0x0Fu;
    return ((m >> 0) & 1u) + ((m >> 1) & 1u) + ((m >> 2) & 1u) + ((m >> 3) & 1u);
}

static inline uint32_t parts_popN(uint32_t m)
{
    uint32_t c = 0u, k;
    m &= parts_all_mask();
    for (k = 0u; k < NTRK; k++)
        c += (m >> k) & 1u;
    return c;
}

static inline uint16_t parts_pack_make(uint32_t off, uint32_t lyr, uint32_t slo, uint32_t shi)
{
    uint32_t on;
    off &= 0x0Fu;
    if (parts_pop4(off) > 3u)
        off &= 0x0Eu;                           /* invariant: at least 1 track ALWAYS active */
    on = (~off) & 0x0Fu;
    lyr &= 0x0Fu;
    if (!(lyr & on)) {
        /* ensure lyr_mask is non-zero and has at least 1 enabled track */
        uint32_t k;
        lyr = 0u;
        for (k = 0; k < 4u; k++)
            if ((on >> k) & 1u) {
                lyr |= 1u << k;
                if (parts_pop4(lyr) >= 2u)
                    break;
            }
    }
    slo &= 0x0Fu;
    shi &= 0x0Fu;
    return (uint16_t)(off | (lyr << 4) | (slo << 8) | (shi << 12));
}

static inline void parts_reset_defaults(void)
{
    parts_ext.off_mask = PARTS_DEFAULT_OFF_MASK;
    parts_ext.lyr_mask = (uint8_t)(NTRK >= 2u ? 0x03u : 0x01u);
    parts_ext.spl_lo = 0x01u;
    parts_ext.spl_hi = (uint8_t)(NTRK >= 2u ? 0x02u : 0x01u);
    parts_ext.synced_raw = 0u;
    parts_ext.inited = 1u;
    parts_ext.raw_zero_authored = 0u;
}

static inline void parts_sync_ext_from_g(void)
{
    uint16_t raw = (uint16_t)song.g[G_ENGGO];
    if (!parts_ext.inited || raw != parts_ext.synced_raw) {
        if (raw == 0u) {
            if (!parts_ext.inited || !parts_ext.raw_zero_authored) {
                parts_reset_defaults();
            }
        } else {
            parts_ext.off_mask = (uint8_t)((raw & 0x0Fu) | PARTS_DEFAULT_OFF_MASK);
            parts_ext.lyr_mask = (uint8_t)((raw >> 4) & 0x0Fu);
            parts_ext.spl_lo = (uint8_t)((raw >> 8) & 0x0Fu);
            parts_ext.spl_hi = (uint8_t)((raw >> 12) & 0x0Fu);
            parts_ext.synced_raw = raw;
            parts_ext.inited = 1u;
            parts_ext.raw_zero_authored = 0u;
        }
    }
}

static inline void parts_write(uint32_t off, uint32_t lyr, uint32_t slo, uint32_t shi)
{
    uint32_t all = parts_all_mask(), on, k;
    uint16_t raw4;
    off &= all;
    if (parts_popN(off) >= NTRK)
        off &= ~1u;                             /* invariant: at least 1 track ALWAYS active */
    on = (~off) & all;
    lyr &= on;
    if (!lyr) {
        for (k = 0u; k < NTRK; k++) {
            if ((on >> k) & 1u) {
                lyr |= 1u << k;
                if (parts_popN(lyr) >= 2u)
                    break;
            }
        }
    }
    slo &= all;
    shi &= all;
    parts_ext.off_mask = (uint8_t)off;
    parts_ext.lyr_mask = (uint8_t)lyr;
    parts_ext.spl_lo = (uint8_t)slo;
    parts_ext.spl_hi = (uint8_t)shi;
    if (NTRK <= 4u) {
        raw4 = parts_pack_make(off, lyr, slo, shi);
    } else {
        raw4 = (uint16_t)((off & 0x0Fu) | ((lyr & 0x0Fu) << 4) | ((slo & 0x0Fu) << 8) | ((shi & 0x0Fu) << 12));
    }
    song.g[G_ENGGO] = (int16_t)raw4;
    parts_ext.synced_raw = raw4;
    parts_ext.inited = 1u;
    parts_ext.raw_zero_authored = (raw4 == 0u) ? 1u : 0u;
}

/* Normalize / migrate legacy v0.7..v0.11 G_SYNC (0..5) when G_ENGGO == 0. */
static void parts_normalize(void)
{
    uint16_t raw = (uint16_t)song.g[G_ENGGO];
    int32_t m = song.g[G_SYNC];
    if (raw == 0u && (!parts_ext.inited || !parts_ext.raw_zero_authored)) {
        uint32_t off = PARTS_DEFAULT_OFF_MASK, lyr = 0x03u, slo = 0x01u, shi = 0x02u;
        switch (m) {
        case 1: /* legacy PT_LYR12 */
            song.g[G_SYNC] = PT_LAYER;
            lyr = 0x03u; slo = 0x01u; shi = 0x02u;
            break;
        case 2: /* legacy PT_LYR123 */
            song.g[G_SYNC] = PT_LAYER;
            lyr = 0x07u; slo = 0x01u; shi = 0x02u;
            break;
        case 3: { /* legacy PT_LYRALL: skip drum tracks if any melodic track exists */
            uint32_t lm = 0u, k;
            for (k = 0u; k < NTRK; k++) {
                uint32_t e = trk[k].eng_req;
                if (e != ENGI_DRUM && e != ENGI_DRUMX && e != ENGI_HEX)
                    lm |= 1u << k;
            }
            song.g[G_SYNC] = PT_LAYER;
            lyr = lm ? lm : parts_all_mask();
            slo = 0x01u; shi = 0x02u;
            break;
        }
        case 4: /* legacy PT_SPL12 (T2 low, T1 hi) */
            song.g[G_SYNC] = PT_SPLIT;
            lyr = 0x03u; slo = 0x02u; shi = 0x01u;
            break;
        case 5: /* legacy PT_SPL123 (T3 low, T1+T2 hi) */
            song.g[G_SYNC] = PT_SPLIT;
            lyr = 0x07u; slo = 0x04u; shi = 0x03u;
            break;
        default:
            song.g[G_SYNC] = (m >= 0 && m < PT_N) ? m : PT_MONO;
            lyr = 0x03u; slo = 0x01u; shi = 0x02u;
            break;
        }
        parts_write(off, lyr, slo, shi);
    } else {
        if (m < 0 || m >= PT_N)
            song.g[G_SYNC] = PT_MONO;
        parts_sync_ext_from_g();
        parts_write(parts_ext.off_mask, parts_ext.lyr_mask, parts_ext.spl_lo, parts_ext.spl_hi);
    }
}

static inline uint16_t parts_raw(void)
{
    uint16_t raw = (uint16_t)song.g[G_ENGGO];
    return raw ? raw : (uint16_t)PARTS_DEFAULT_PACK;
}

static inline int32_t parts_mode(void)
{
    int32_t m = song.g[G_SYNC];
    if (song.g[G_ENGGO] == 0 && (!parts_ext.inited || !parts_ext.raw_zero_authored) && m >= PT_N && m <= 5)
        return m >= 4 ? PT_SPLIT : PT_LAYER;
    return (m >= 0 && m < PT_N) ? m : PT_MONO;
}

static inline int32_t parts_split(void)
{
    int32_t off = song.g[G_INFO];
    return PARTS_SPLIT_BASE + (off < -36 ? -36 : off > 36 ? 36 : off);
}

static inline uint32_t parts_off_mask(void)
{
    uint32_t off;
    parts_sync_ext_from_g();
    off = (uint32_t)parts_ext.off_mask & parts_all_mask();
    return parts_popN(off) >= NTRK ? (off & ~1u) : off;
}

static inline uint32_t parts_on_mask(void)
{
    return (~parts_off_mask()) & parts_all_mask();
}

static inline int part_off(uint32_t ti)
{
    return (int)((parts_off_mask() >> (ti % NTRK)) & 1u);
}

static inline uint32_t parts_lyr_mask(void)
{
    uint32_t on = parts_on_mask();
    uint32_t lyr;
    parts_sync_ext_from_g();
    lyr = (uint32_t)parts_ext.lyr_mask & on;
    if (!lyr)
        lyr = on ? (1u << __builtin_ctz(on)) : 1u;
    return lyr;
}

static inline uint32_t parts_spl_lo(void)
{
    parts_sync_ext_from_g();
    return (uint32_t)parts_ext.spl_lo & parts_on_mask();
}

static inline uint32_t parts_spl_hi(void)
{
    parts_sync_ext_from_g();
    return (uint32_t)parts_ext.spl_hi & parts_on_mask();
}

static inline uint32_t parts_zone_get(uint32_t ti)
{
    uint32_t bit = 1u << (ti % NTRK);
    if (part_off(ti))
        return SPLZ_NONE;
    return ((parts_spl_lo() & bit) ? 1u : 0u) | ((parts_spl_hi() & bit) ? 2u : 0u);
}

static inline void parts_set_lyr_bit(uint32_t ti, int on_flag)
{
    uint32_t off, lyr, slo, shi, bit = 1u << (ti % NTRK), on;
    parts_normalize();
    off = parts_ext.off_mask;
    lyr = parts_ext.lyr_mask;
    slo = parts_ext.spl_lo;
    shi = parts_ext.spl_hi;
    on = (~off) & parts_all_mask();
    if (off & bit)
        return;
    if (on_flag)
        lyr |= bit;
    else if (parts_popN((lyr & ~bit) & on) >= 1u)
        lyr &= ~bit;
    parts_write(off, lyr, slo, shi);
}

static inline void parts_set_zone(uint32_t ti, uint32_t z)
{
    uint32_t off, lyr, slo, shi, bit = 1u << (ti % NTRK);
    parts_normalize();
    off = parts_ext.off_mask;
    lyr = parts_ext.lyr_mask;
    slo = parts_ext.spl_lo;
    shi = parts_ext.spl_hi;
    if (off & bit)
        return;
    slo = (slo & ~bit) | ((z & 1u) ? bit : 0u);
    shi = (shi & ~bit) | ((z & 2u) ? bit : 0u);
    parts_write(off, lyr, slo, shi);
}

/* List valid 2/3/4-layer stacks given currently enabled tracks; returns count (0..11). */
static uint32_t parts_valid_stacks(uint8_t out[12])
{
    uint32_t on = parts_on_mask(), i, n = 0;
    for (i = 0; i < 11u; i++) {
        uint32_t m = PARTS_STACKS[i];
        if ((m & on) == m)
            out[n++] = (uint8_t)m;
    }
    if (NTRK > 4u && parts_popN(on) > 4u)
        out[n++] = (uint8_t)on;
    return n;
}

static void parts_stack_label(uint32_t mask, char *b)
{
    uint32_t i, p = 0, cnt = parts_popN(mask);
    if (cnt == NTRK) {
        b[0] = 'A'; b[1] = 'L'; b[2] = 'L'; b[3] = 0;
        return;
    }
    if (cnt == 2u) {
        for (i = 0; i < NTRK; i++)
            if ((mask >> i) & 1u) {
                if (p)
                    b[p++] = '+';
                b[p++] = (char)('1' + i);
            }
        b[p] = 0;
        return;
    }
    if (cnt >= 3u) {
        for (i = 0; i < NTRK && p < 6u; i++)
            if ((mask >> i) & 1u)
                b[p++] = (char)('1' + i);
        b[p] = 0;
        return;
    }
    if (cnt == 1u) {
        b[0] = 'T';
        b[1] = (char)('1' + __builtin_ctz(mask & parts_all_mask()));
        b[2] = 0;
        return;
    }
    b[0] = '-'; b[1] = '-'; b[2] = 0;
}

static void parts_step_stack(int32_t dir)
{
    uint8_t list[12];
    uint32_t n = parts_valid_stacks(list), cur, idx = 0, i;
    if (!n)
        return;
    parts_normalize();
    cur = parts_lyr_mask();
    for (i = 0; i < n; i++)
        if (list[i] == cur) {
            idx = i;
            break;
        }
    if (i < n)
        idx = (uint32_t)((int32_t)idx + (dir > 0 ? 1 : (int32_t)n - 1)) % n;
    else
        idx = dir > 0 ? 0u : n - 1u;
    parts_write(parts_ext.off_mask, list[idx], parts_ext.spl_lo, parts_ext.spl_hi);
}

static void part_silence_track(uint32_t ti);    /* defined in seq.c */

static inline uint32_t parts_rr_pool(void)
{
    uint32_t on = parts_on_mask();
    uint32_t pool = parts_lyr_mask() & on;
    return pool ? pool : on;
}

static uint32_t parts_rr_pick(int is_rnd)
{
    uint32_t pool = parts_rr_pool(), cnt = parts_popN(pool), k;
    if (!pool)
        return 0u;
    if (cnt <= 1u) {
        uint32_t idx = (uint32_t)__builtin_ctz(pool);
        parts_rr_cursor = (uint8_t)idx;
        parts_rr_last_trk = (uint8_t)idx;
        return idx;
    }
    if (is_rnd) {
        uint32_t pick, seen = 0u;
        parts_rr_rng ^= parts_rr_rng << 13;
        parts_rr_rng ^= parts_rr_rng >> 17;
        parts_rr_rng ^= parts_rr_rng << 5;
        pick = parts_rr_rng % cnt;
        for (k = 0; k < NTRK; k++) {
            if ((pool >> k) & 1u) {
                if (seen == pick) {
                    parts_rr_last_trk = (uint8_t)k;
                    return k;
                }
                seen++;
            }
        }
    }
    for (k = 0; k < NTRK; k++) {
        uint32_t idx = (parts_rr_cursor + 1u + k) % NTRK;
        if ((pool >> idx) & 1u) {
            parts_rr_cursor = (uint8_t)idx;
            parts_rr_last_trk = (uint8_t)idx;
            return idx;
        }
    }
    return 0u;
}

static void parts_clear_note_map(uint32_t ti)
{
    uint32_t s, n;
    uint8_t keep = (uint8_t)~(1u << (ti % NTRK));
    ti %= NTRK;
    for (n = 0; n < 128u; n++)
        parts_note_mask[ti][n] = 0u;
    for (s = 0; s < NTRK; s++)
        for (n = 0; n < 128u; n++)
            parts_note_mask[s][n] &= keep;
}

/* Toggle PART OFF for track ti (0..NTRK-1). Returns 1 on success, 0 if rejected (min 1 part ON). */
static int parts_set_off(uint32_t ti, int off_flag)
{
    uint32_t off, lyr, slo, shi, bit = 1u << (ti % NTRK), next_off;
    parts_normalize();
    off = parts_ext.off_mask;
    lyr = parts_ext.lyr_mask;
    slo = parts_ext.spl_lo;
    shi = parts_ext.spl_hi;
    next_off = off_flag ? (off | bit) : (off & ~bit);
    if (parts_popN(next_off) >= NTRK)
        return 0;
    if (next_off == off)
        return 1;
    parts_write(next_off, lyr, slo, shi);
    if (off_flag) {
        parts_clear_note_map(ti % NTRK);
        part_silence_track(ti % NTRK);
    }
    return 1;
}
