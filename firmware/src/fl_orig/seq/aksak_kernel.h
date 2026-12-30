/* SPDX-License-Identifier: MPL-2.0 OR GPL-3.0-only */
/* FL-Provenance: ORIGINAL_SOLO_AUTHORED */
/* Pure C11 Non-Isochronous Aksak Additive Meters & Friberg-Sundstrom (2002)
 * Adaptive Tempo-Dependent Swing.
 * Zero globals, zero heap, zero locks, zero Felucca dependencies. */
#ifndef FL_ORIG_SEQ_AKSAK_H
#define FL_ORIG_SEQ_AKSAK_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

enum {
    FL_AKSAK_OFF   = 0,
    FL_AKSAK_223   = 1, /* 7/8  Rachenitsa / Balkan 2+2+3 */
    FL_AKSAK_322   = 2, /* 7/8  Kalamatianos 3+2+2 */
    FL_AKSAK_232   = 3, /* 7/8  2+3+2 */
    FL_AKSAK_2223  = 4, /* 9/8  Karsilamas 2+2+2+3 */
    FL_AKSAK_3222  = 5, /* 9/8  3+2+2+2 */
    FL_AKSAK_332   = 6, /* 8/8  Tresillo / Bulgarian 3+3+2 */
    FL_AKSAK_22322 = 7, /* 11/8 Kopanitsa 2+2+3+2+2 */
    FL_AKSAK_COUNT = 8
};

static const char *const FL_AKSAK_NAMES[FL_AKSAK_COUNT] = {
    "ISOCHRN", "2+2+3", "3+2+2", "2+3+2", "2+2+2+3", "3+2+2+2", "3+3+2", "2+2+3+2+2"
};

/* Duration in samples preserving total cycle duration = cl * base_len. */
static inline uint32_t fl_aksak_step_len_for_mode(uint8_t mode, uint32_t idx, uint32_t base_len)
{
    if (mode == FL_AKSAK_OFF || base_len == 0u)
        return base_len;
    static const uint8_t CYCLES[FL_AKSAK_COUNT][6] = {
        { 2, 0, 0, 0, 0, 0 },
        { 2, 2, 3, 0, 0, 0 },
        { 3, 2, 2, 0, 0, 0 },
        { 2, 3, 2, 0, 0, 0 },
        { 2, 2, 2, 3, 0, 0 },
        { 3, 2, 2, 2, 0, 0 },
        { 3, 3, 2, 0, 0, 0 },
        { 2, 2, 3, 2, 2, 0 }
    };
    static const uint8_t CYC_LEN[FL_AKSAK_COUNT] = { 1, 3, 3, 3, 4, 4, 3, 5 };
    static const uint8_t CYC_SUM[FL_AKSAK_COUNT] = { 2, 7, 7, 7, 9, 9, 8, 11 };
    uint32_t m = mode % FL_AKSAK_COUNT;
    uint32_t cl = CYC_LEN[m];
    uint32_t unit = CYCLES[m][idx % cl];
    return (uint32_t)(((uint64_t)base_len * unit * cl) / CYC_SUM[m]);
}

/* Friberg & Sundstrom (2002) empirically derived tempo-dependent swing ratio (BUR).
 * Returns pair delta in samples for (even = base + d, odd = base - d), scaled by sw (0..100). */
static inline int32_t fl_fs2002_swing_delta(int32_t bpm, int32_t sw, uint32_t base_period)
{
    if (sw <= 0 || base_period == 0u) return 0;
    if (bpm < 40) bpm = 40;
    if (bpm > 240) bpm = 240;
    int32_t r_milli = 1000 + ((220 - bpm) > 0 ? (220 - bpm) * 12 : 0);
    if (r_milli > 3000) r_milli = 3000;
    int32_t num = (r_milli - 1000) * sw;
    int32_t den = 2 * (r_milli + 1000) * 100;
    return (int32_t)(((int64_t)base_period * num) / den);
}

#ifdef __cplusplus
}
#endif

#endif /* FL_ORIG_SEQ_AKSAK_H */
