/* SPDX-License-Identifier: GPL-3.0-only */
/* Felucca Unleashed: compatibility DSP helpers for engines ported from Optimist
 * (and its upstream sources: Clipper, CS-1, Caravel, Jangada, Plaits, Mini-Tone,
 * Melodee, fm-106, X0X). Keeps firmware/engines/src/dsp.c completely untouched. */
#ifndef UNLEASHED_DSP_H
#define UNLEASHED_DSP_H

#ifndef AINL
#define AINL static inline
#endif
#ifndef FAST
#define FAST(x)
#endif
#ifndef FASTI
#define FASTI(x)
#endif
#ifndef FAST_OOL
#define FAST_OOL(x)
#endif
#ifndef FAR
#define FAR(x) x
#endif
#ifndef FAST_CALL
#define FAST_CALL(n, f) f
#endif
#ifndef FAST_ZERO
#define FAST_ZERO(n, p, sz) memset((p), 0, (sz))
#endif
#ifndef FAST_SET
#define FAST_SET(n, dst, src) ((dst) = (src))
#endif
#ifndef HOT
#define HOT
#endif
#ifndef HOT2
#define HOT2
#endif
#ifndef FX_STEP
#define FX_STEP static inline
#endif
#ifndef FM_SETUP
#define FM_SETUP
#endif
#ifndef CG_DTAIL
#define CG_DTAIL 8
#endif
#ifndef FIF
#define UL_CAT2(a, b) a##b
#define UL_CAT(a, b) UL_CAT2(a, b)
#define FNOT_0 1
#define FNOT_1 0
#define FNOT(x) UL_CAT(FNOT_, x)
#define FIF_0(...)
#define FIF_1(...) __VA_ARGS__
#define FIF(x) UL_CAT(FIF_, x)
#endif
#ifndef ENV1_FLT_AMT
#define ENV1_FLT_AMT(p) (2 * (p)[P_ED_FLT])
#endif
#ifndef CTL_LOG2
#define CTL_LOG2 5u
#endif
_Static_assert((1u << CTL_LOG2) == CTL, "CTL_LOG2 matches CTL");

/* Parameter descriptor helpers matching Optimist's PU / PN macros */
#define PU(l, f, mn, mx, df, u) {l, f, mn, mx, df, 0, u}
#define PN(l, f, mn, mx, df, n) {l, f, mn, mx, df, n, 0}

/* Rounded single-product voice scaling (Optimist dsp.c VOICE_OUT) */
_Static_assert(VOICE_FS % 64 == 0, "VOICE_OUT: VOICE_FS / 64 exact");
#define VOICE_OUT(s, a, sh) (((((s) * (a)) >> 10) * (VOICE_FS / 64) + (1 << (13 - (sh)))) >> (14 - (sh)))

/* Increment * (1 + fine / 4096) */
AINL uint32_t fine_inc(uint32_t inc, int32_t fine)
{
    return inc + (uint32_t)((int32_t)(inc >> 12) * fine);
}

/* Detuned increment (cents + fine in 1/4096) */
AINL uint32_t det_inc(int32_t pitch16, int32_t det, int32_t fine)
{
    int32_t d16 = det * 16 / 100, rem = det * 16 - d16 * 100;
    uint32_t inc = fine_inc(pitch_inc((uint32_t)clamp(pitch16 + d16, 0, 2047)), fine);
    return fine_inc(inc, rem * 2367 / 16000);
}

/* Marsaglia xorshift32 (Optimist dsp_common.h) */
AINL uint32_t xorshift32(uint32_t *s)
{
    uint32_t x = *s;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    return *s = x;
}

/* -cos(2*pi * ph16 / 65536), Q15 (Optimist dsp.c) */
AINL int32_t neg_cos16(uint32_t ph16)
{
    return -sine_i(((ph16 & 0xFFFFu) << 16) + 0x40000000u);
}

/* Simper SVF step returning low-pass and writing band-pass into *bp */
AINL int32_t tsvf_tick(const tsvf_t *c, int32_t in, int32_t *ic1, int32_t *ic2, int32_t *bp)
{
    int32_t v3 = in - *ic2;
    int32_t v1 = (c->a1 * *ic1 + c->a2 * v3) >> 13;
    int32_t v2 = *ic2 + ((c->a2 * *ic1 + c->a3 * v3) >> 13);
    *ic1 = clamp(2 * v1 - *ic1, -150000, 150000);
    *ic2 = clamp(2 * v2 - *ic2, -150000, 150000);
    *bp = v1;
    return v2;
}

/* Random pitch walk per block (SUPER / ANALOG drift), returns 1/4096 units */
AINL int32_t super_drift(int32_t *dp, int32_t *nst, int32_t drift)
{
    int32_t d = *dp, lim = drift * 30 * 256 / 127;
    d += ((int32_t)(noise32(nst) >> 24) - 128) * drift / 8;
    d -= d >> 7;
    d = clamp(d, -lim, lim);
    *dp = d;
    return (d >> 8) * 2367 / 1000;
}

/* 15-bit NES LFSR (Optimist dsp_common.h) */
AINL uint32_t lfsr15(uint32_t l) { return (l >> 1) | (((l ^ (l >> 1)) & 1u) << 14); }

/* Exponential decay step Q16 (Optimist dsp.c) */
AINL int32_t decay_q16(int32_t x, uint32_t k) { return (int32_t)(((int64_t)x * (int64_t)k) >> 16); }

/* a * b / 2^15 rounded toward zero (Optimist dsp_common.h) */
AINL int32_t mul_tz(int32_t a, int32_t b)
{
    int32_t p = a * b;
    return (p < 0 ? p + 0x7FFF : p) >> 15;
}

/* One-pole step with minimum +-1 movement so tails decay to exact 0 */
AINL int32_t fx_step(int32_t d, int32_t k)
{
    int32_t s = mulq15(d, k);
    return s ? s : d > 0 ? 1 : d < 0 ? -1 : 0;
}

/* Forward declarations resolved by fx.c, voice.c, and audio.c (single translation unit) */
static uint32_t beat_samples(void);
static uint32_t voices_busy(void);
static void ul_duck_hit(void);
static uint32_t ul_blk_id;
static uint8_t ul_in_steal_fade;

#endif /* UNLEASHED_DSP_H */
