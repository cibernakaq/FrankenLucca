/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 3dSam (Clipper), Optimist contributors, Felucca Unleashed Contributors */
/* WAVE: Super-PPG + Modern Band-Limited Wavetable Synthesis
 *   - 8 Factory WT_SPEC tables (0..7) + 24 open-source Surge XT (GPL-3.0) & procedural PPG tables (8..31)
 *   - Legacy 100% bit-exact parity when ul_wp_cfg[ti] is at zero-initialized defaults
 *   - Super-PPG Scan (SMOOTH / PPG STEP / ZC-MORPH / UPPER+SUB), Phase/Spectral Warps (1..5),
 *     Sub-to-Pos Audio-Rate FM, and PPG-24dB / Diode Ladder Filters via lote18/ul_wave_pro.*
 *   EDIT 1 (WAVE): TABL, POS, DTN, SUB   EDIT 2 (FLT): CUT, RES, DRV, KTR */
#include "felucca_wavetables.h"
#ifndef UNLEASHED_UL_WT_CACHE_H
#include "lote11/ul_wt_cache.h"
#endif
#include "lote18/ul_wave_pro.h"

#define WT_LEVELS 7u
#define WT_PTS (1024u + 512u + 256u + 128u + 64u + 32u + 16u)
static const uint16_t WT_OFF[WT_LEVELS] = {0, 1024, 1536, 1792, 1920, 1984, 2016};
typedef struct {
    volatile int16_t have;
    int16_t building;
    uint8_t next;
} wt_st_t;
static int16_t wt_mip[WT_NF][WT_PTS] __attribute__((section(".pool")));
static wt_st_t wt_st = {-1, -1, 0};
#define wt_have wt_st.have
#define wt_building wt_st.building
#define wt_next wt_st.next
static int32_t wt_fr[1024] __attribute__((section(".pool")));
static int32_t wt_fi[1024] __attribute__((section(".pool")));

static const char *const WT_ALL_NAMES[WT_NALL] = {
    "BASIC",   "PWM",     "VOCAL",   "RESO",    "SYNC",    "FM",      "DIGITL",  "BELL",
    "PPGSAW",  "FOLD",    "PDKNEE",  "SWEEP",   "GLASS",   "ORGAN",   "CHIP",    "BRASS",
    "S:SINSW", "S:SINSQ", "S:TRISW", "S:CS80",  "S:FORM1", "S:FORM2", "S:MBPSW", "S:SWRES",
    "S:SWSYN", "S:SINPD", "S:WINFM", "S:FLANG", "S:CHOIR", "S:VOCLO", "S:ORGAN", "S:MYSTC",
    "D:ODD",   "D:VOWEL", "D:BOWED", "D:RESO",  "D:COMB",  "D:CHIME", "D:ROUGH", "D:DUAL",
    "D:PIPE",  "D:REESE", "D:HOOVR", "D:GROWL", "D:WOBBL", "D:YELL",  "D:METAL", "D:STAIR",
};

static int16_t wt_dwv_buf[UL_WP_NH][2];

/* Synthesize absorbed DWAVE mathematical spectral frame for tables 32..47 */
static const int16_t (*wt_dwv_spec(uint32_t d_idx, uint32_t f, uint32_t *nh_out))[2]
{
    static const float DWV_VOW_F[5][3] = {
        { 730.0f, 1090.0f, 2440.0f }, /* A */
        { 530.0f, 1840.0f, 2480.0f }, /* E */
        { 270.0f, 2290.0f, 3010.0f }, /* I */
        { 570.0f,  840.0f, 2410.0f }, /* O */
        { 300.0f,  870.0f, 2240.0f }, /* U */
    };
    float x = (float)f * (1.0f / (float)(WT_NF - 1u));
    float amp[UL_WP_NH];
    float max_a = 1e-5f;
    uint32_t h;
    for (h = 0u; h < UL_WP_NH; h++) {
        uint32_t k = h + 1u;
        float fk = (float)k;
        float v = 1.0f / fk;
        switch (d_idx & 15u) {
        case 0u: /* D:ODD */
            v = (k & 1u) ? (1.0f / fk) * (1.0f - 0.65f * x * (fk > 1.0f ? 1.0f : 0.0f)) : 0.0f;
            if (k <= (uint32_t)(3u + x * 24.0f) && (k & 1u)) v = 1.0f / fk;
            break;
        case 1u: { /* D:VOWEL */
            float fp = x * 4.0f;
            uint32_t i0 = (uint32_t)fp; if (i0 > 3u) i0 = 3u;
            float fr = fp - (float)i0;
            float sum = 0.0f;
            for (uint32_t j = 0u; j < 3u; j++) {
                float fc = DWV_VOW_F[i0][j] + fr * (DWV_VOW_F[i0 + 1u][j] - DWV_VOW_F[i0][j]);
                float bw = 110.0f + 40.0f * (float)j;
                float d = fk * 130.0f - fc;
                sum += (bw * bw) / (bw * bw + d * d);
            }
            v = sum * (8.0f / (8.0f + fk));
            break;
        }
        case 2u: { /* D:BOWED */
            float b = 1.0f / (4.0f + 12.0f * x);
            v = fm_fabsf(fm_sinf(fk * 3.14159265f * b)) / fk;
            break;
        }
        case 3u: { /* D:RESO */
            float c = 2.0f * fm_exp2f(x * 4.5f);
            float r = fk / c;
            float om = 1.0f - r * r;
            v = (1.0f / fm_sqrtf(om * om + (r * 0.16f) * (r * 0.16f) + 0.02f)) / fk;
            break;
        }
        case 4u: { /* D:COMB */
            float t = 1.0f / (3.0f * fm_exp2f(x * 3.0f));
            v = (1.0f + 0.90f * fm_cosf(fk * 6.2831853f * t)) / fk;
            break;
        }
        case 5u: /* D:CHIME */
            v = (k == 1u) ? 1.0f : (k == 3u) ? (0.45f + 0.35f * x) : (k == 7u) ? (0.25f + 0.45f * x)
              : (k == 11u || k == 14u) ? (0.18f + 0.30f * x) : 0.04f / fk;
            break;
        case 6u: { /* D:ROUGH */
            uint32_t rnd = (k * 2654435761u) ^ 0xA5A51234u;
            float rr = ((float)((rnd >> 16) & 255u) * (1.0f / 255.0f));
            v = (1.0f - 0.65f * x) / fk + x * rr * 0.35f / fm_sqrtf(fk);
            break;
        }
        case 7u: { /* D:DUAL */
            float ca = 2.0f * fm_exp2f(x * 3.5f);
            float cb = 16.0f * fm_exp2f(-x * 2.5f);
            float d1 = (fk - ca) / (0.25f * ca + 1.0f);
            float d2 = (fk - cb) / (0.25f * cb + 1.0f);
            v = (0.25f + 1.0f / (1.0f + d1 * d1) + 0.9f / (1.0f + d2 * d2)) / fk;
            break;
        }
        case 8u: { /* D:PIPE */
            float r = fk / fm_exp2f(1.5f + x * 2.2f);
            float r4 = r * r * r * r;
            v = ((k & 1u) ? 1.0f : 0.25f) * ((0.15f + r4) / (1.0f + r4)) / fk;
            break;
        }
        case 9u: /* D:REESE */
            v = (1.0f + 0.80f * fm_cosf(fk * x * 3.2f)) / fk;
            break;
        case 10u: /* D:HOOVR */
            v = ((k & 1u) ? 0.70f : 1.0f) * (0.45f + 0.55f * fm_fabsf(fm_sinf(fk * (0.35f + 1.4f * x)))) / fk;
            break;
        case 11u: { /* D:GROWL */
            float f1 = 2.0f + 6.0f * x;
            float f2 = 12.0f - 5.0f * x;
            float d1 = (fk - f1) * 0.45f, d2 = (fk - f2) * 0.35f;
            v = (0.35f + 1.2f / (1.0f + d1 * d1) + 0.9f / (1.0f + d2 * d2)) / fk;
            break;
        }
        case 12u: { /* D:WOBBL */
            float c = 1.5f * fm_exp2f(x * 3.2f);
            float d = (fk - c) / (0.32f * c + 0.5f);
            v = (0.2f + 1.4f / (1.0f + d * d)) / fk;
            break;
        }
        case 13u: { /* D:YELL */
            float f1 = 4.0f + 4.0f * x, f2 = 9.0f + 8.0f * x;
            float d1 = (fk - f1) * 0.4f, d2 = (fk - f2) * 0.35f;
            v = (0.30f + 1.3f / (1.0f + d1 * d1) + 1.1f / (1.0f + d2 * d2)) / fk;
            break;
        }
        case 14u: /* D:METAL */
            v = (k == 1u) ? 0.9f : ((k % 3u == 0u || k % 5u == 0u) ? (0.55f + 0.45f * x) / fm_sqrtf(fk) : 0.08f / fk);
            break;
        default: { /* D:STAIR */
            uint32_t st = 2u + (uint32_t)(x * 10.0f);
            uint32_t r = k % st;
            v = (r == 1u || r == st - 1u) ? (1.0f / fk) : 0.0f;
            if (k == 1u && v == 0.0f) v = 0.5f;
            break;
        }
        }
        amp[h] = v;
        if (fm_fabsf(v) > max_a) max_a = fm_fabsf(v);
    }
    for (h = 0u; h < UL_WP_NH; h++) {
        wt_dwv_buf[h][0] = 0;
        wt_dwv_buf[h][1] = (int16_t)clamp((int32_t)((amp[h] / max_a) * 26000.0f), -29000, 29000);
    }
    if (nh_out) *nh_out = UL_WP_NH;
    return wt_dwv_buf;
}

static const int16_t (*wt_spec_ex(uint32_t table, uint32_t f, uint32_t *nh_out))[2]
{
    uint32_t t = table % WT_NALL;
    if (t < WT_NFACTORY) {
        if (nh_out)
            *nh_out = WT_NH;
        return WT_SPEC[t][f];
    }
    if (t < WT_NFACTORY + UL_WP_NTABLES) {
        if (nh_out)
            *nh_out = UL_WP_NH;
        return UL_WP_SPEC[t - WT_NFACTORY][f];
    }
    return wt_dwv_spec(t - (WT_NFACTORY + UL_WP_NTABLES), f, nh_out);
}

static inline const int16_t (*wt_spec(uint32_t table, uint32_t f))[2]
{
    return wt_spec_ex(table, f, 0);
}

static const int32_t WT_QSIN[257] = {
    0, 6588356, 13176464, 19764076, 26350943, 32936819, 39521455, 46104602,
    52686014, 59265442, 65842639, 72417357, 78989349, 85558366, 92124163, 98686491,
    105245103, 111799753, 118350194, 124896179, 131437462, 137973796, 144504935, 151030634,
    157550647, 164064728, 170572633, 177074115, 183568930, 190056834, 196537583, 203010932,
    209476638, 215934457, 222384147, 228825464, 235258165, 241682010, 248096755, 254502159,
    260897982, 267283981, 273659918, 280025552, 286380643, 292724951, 299058239, 305380268,
    311690799, 317989595, 324276419, 330551034, 336813204, 343062693, 349299266, 355522689,
    361732726, 367929144, 374111709, 380280190, 386434353, 392573967, 398698801, 404808624,
    410903207, 416982319, 423045732, 429093217, 435124548, 441139496, 447137835, 453119340,
    459083786, 465030947, 470960600, 476872522, 482766489, 488642281, 494499676, 500338453,
    506158392, 511959275, 517740883, 523502998, 529245404, 534967884, 540670223, 546352205,
    552013618, 557654248, 563273883, 568872310, 574449320, 580004702, 585538248, 591049748,
    596538995, 602005783, 607449906, 612871159, 618269338, 623644239, 628995660, 634323400,
    639627258, 644907034, 650162530, 655393548, 660599890, 665781362, 670937767, 676068911,
    681174602, 686254647, 691308855, 696337036, 701339000, 706314559, 711263525, 716185713,
    721080937, 725949013, 730789757, 735602987, 740388522, 745146182, 749875788, 754577161,
    759250125, 763894504, 768510122, 773096806, 777654384, 782182683, 786681534, 791150767,
    795590213, 799999706, 804379079, 808728167, 813046808, 817334838, 821592095, 825818421,
    830013654, 834177638, 838310216, 842411232, 846480531, 850517961, 854523370, 858496606,
    862437520, 866345964, 870221790, 874064853, 877875009, 881652112, 885396022, 889106597,
    892783698, 896427186, 900036924, 903612776, 907154608, 910662286, 914135678, 917574653,
    920979082, 924348837, 927683790, 930983817, 934248793, 937478595, 940673101, 943832191,
    946955747, 950043650, 953095785, 956112036, 959092290, 962036435, 964944360, 967815955,
    970651112, 973449725, 976211688, 978936898, 981625251, 984276646, 986890984, 989468165,
    992008094, 994510675, 996975812, 999403415, 1001793390, 1004145648, 1006460100, 1008736660,
    1010975242, 1013175761, 1015338134, 1017462281, 1019548121, 1021595575, 1023604567, 1025575020,
    1027506862, 1029400018, 1031254418, 1033069992, 1034846671, 1036584389, 1038283080, 1039942680,
    1041563127, 1043144360, 1044686319, 1046188946, 1047652185, 1049075980, 1050460278, 1051805027,
    1053110176, 1054375676, 1055601479, 1056787540, 1057933813, 1059040255, 1060106826, 1061133483,
    1062120190, 1063066909, 1063973603, 1064840240, 1065666786, 1066453210, 1067199483, 1067905576,
    1068571464, 1069197120, 1069782521, 1070327646, 1070832474, 1071296985, 1071721163, 1072104991,
    1072448455, 1072751542, 1073014240, 1073236540, 1073418433, 1073559913, 1073660973, 1073721611,
    1073741824,
};

static int32_t wt_sin30(uint32_t i)
{
    i &= 1023u;
    return i < 256u ? WT_QSIN[i] : i < 512u ? WT_QSIN[512u - i] : i < 768u ? -WT_QSIN[i - 512u] : -WT_QSIN[1024u - i];
}

static void wt_ifft(uint32_t N)
{
    uint32_t i, j, k, len, bits = 0;
    while ((1u << bits) < N)
        bits++;
    for (i = 0; i < N; i++) {
        uint32_t r = 0, x = i;
        for (k = 0; k < bits; k++, x >>= 1)
            r = (r << 1) | (x & 1u);
        if (r > i) {
            int32_t t = wt_fr[i];
            wt_fr[i] = wt_fr[r], wt_fr[r] = t;
            t = wt_fi[i];
            wt_fi[i] = wt_fi[r], wt_fi[r] = t;
        }
    }
    for (len = 2; len <= N; len <<= 1) {
        uint32_t half = len >> 1, step = 1024u / len;
        for (i = 0; i < N; i += len)
            for (j = 0; j < half; j++) {
                int32_t wc = wt_sin30(j * step + 256u), ws = wt_sin30(j * step);
                int32_t *ar = &wt_fr[i + j], *ai = &wt_fi[i + j], *br = &wt_fr[i + j + half], *bi = &wt_fi[i + j + half];
                int32_t tr = (int32_t)(((int64_t)*br * wc - (int64_t)*bi * ws + (1 << 29)) >> 30);
                int32_t ti = (int32_t)(((int64_t)*br * ws + (int64_t)*bi * wc + (1 << 29)) >> 30);
                *br = *ar - tr, *bi = *ai - ti;
                *ar += tr, *ai += ti;
            }
    }
}

static void wt_build_frame(uint32_t table, uint32_t f)
{
    uint32_t nh_max = WT_NH;
    const int16_t (*sp)[2] = wt_spec_ex(table, f, &nh_max);
    uint32_t l;
    for (l = 0; l < WT_LEVELS; l++) {
        uint32_t n, h, N = 1024u >> l, H = 128u >> l;
        uint32_t H_use = H < nh_max ? H : nh_max;
        uint32_t h0 = (H * 3u) / 5u;
        int16_t *d = &wt_mip[f][WT_OFF[l]];
        if (!sp) {
            for (n = 0; n < N; n++)
                d[n] = 0;
            continue;
        }
        for (n = 0; n < N; n++)
            wt_fr[n] = wt_fi[n] = 0;
        for (h = 0; h < H_use; h++) {
            int32_t tap = h + 1u <= h0 ? 32767 : (32767 + SINE[(256u + (h + 1u - h0) * 512u / (H + 1u - h0)) & 1023u]) >> 1;
            int32_t a = (int32_t)(((int64_t)sp[h][0] * tap) >> 8), b = (int32_t)(((int64_t)sp[h][1] * tap) >> 8);
            wt_fr[h + 1u] = a, wt_fi[h + 1u] = -b;
            wt_fr[N - h - 1u] = a, wt_fi[N - h - 1u] = b;
        }
        wt_ifft(N);
        for (n = 0; n < N; n++)
            d[n] = (int16_t)clamp((wt_fr[n] + 128) >> 8, -32767, 32767);
    }
}

static int32_t wt_wanted(void)
{
    uint32_t k;
    for (k = 0; k < NTRK; k++)
        if (trk[k].engine == ENGI_WAVE)
            return (int32_t)((uint32_t)trk[k].p[P_E0] % WT_NALL);
    return -1;
}

static void wt_service(void)
{
    int32_t want = wt_wanted();
    uint32_t k;
    if (want < 0)
        return;
    if (want != wt_have && want != wt_building) {
        wt_have = -1;
        wt_building = (int16_t)want;
        wt_next = 0;
    }
    for (k = 0; k < 4u && wt_building >= 0; k++) {
        wt_build_frame((uint32_t)wt_building, wt_next);
        if (++wt_next >= WT_NF) {
            wt_have = wt_building;
            wt_building = -1;
        }
    }
}

AINL uint32_t wt_level(uint32_t inc)
{
    uint32_t r = inc ? 1932735283u / inc : 1000u, l = 0;
    while (l < WT_LEVELS - 1u && (128u >> l) > r)
        l++;
    return l;
}

static void wave_osc(int32_t *acc, uint32_t n, uint32_t *php, uint32_t inc, const int32_t *pos, int32_t g)
{
    uint32_t l = wt_level(inc), N = 1024u >> l, sh = 22u + l, i, ph = *php;
    uint32_t off = WT_OFF[l], mask = N - 1u;
    for (i = 0; i < n; i++, ph += inc) {
        int32_t pq = pos[i], fi = pq >> 8, fr = pq & 255;
        uint32_t k = ph >> sh;
        int32_t t = (int32_t)((ph >> (sh - 15u)) & 0x7FFFu);
        const int16_t *a = &wt_mip[fi][off], *b = &wt_mip[fi < (int32_t)WT_NF - 1 ? fi + 1 : fi][off];
        uint32_t k0 = (k - 1u) & mask, k2 = (k + 1u) & mask, k3 = (k + 2u) & mask;
        int32_t x0 = a[k0] + (((b[k0] - a[k0]) * fr) >> 8), x1 = a[k] + (((b[k] - a[k]) * fr) >> 8);
        int32_t x2 = a[k2] + (((b[k2] - a[k2]) * fr) >> 8), x3 = a[k3] + (((b[k3] - a[k3]) * fr) >> 8);
        int32_t c1 = (x2 - x0) >> 1, c2 = x0 - ((5 * x1) >> 1) + 2 * x2 - (x3 >> 1), c3 = ((x3 - x0) >> 1) + ((3 * (x1 - x2)) >> 1);
        int32_t y = (int32_t)(((((int64_t)c3 * t >> 15) + c2) * t >> 15) + c1);
        y = x1 + (int32_t)(((int64_t)y * t) >> 15);
        acc[i] += mulq15(y, g);
    }
    *php = ph;
}

static const preset_t WAVE_PRESETS[] = {
    /* 0..12: Legacy factory presets (indices untouched for 100% backward compatibility) */
    /* {TABL, POS, DTN, SUB, CUT, RES, DRV, KTR}, {A D S R}, fenv, mono */
    {"WAVETABLE BASIC",    {0, 40,  0,  0, 110, 10,  0, 64}, { 0,  80, 110, 40},  0, 0, FX( 0, 10, 10, 20), PAT(4)},
    {"WAVETABLE SWEEP",    {6, 10,  8, 40, 122, 20,  0, 64}, {10,  90, 110, 70}, 10, 0, FX( 0, 30, 20, 40), PAT(5)},
    {"PPG PAD",     {6, 30, 10, 14, 108, 10,  0, 40}, {46, 100,  76, 95},  0, 0, FX( 0,  8,  4, 12), PAT(5)},
    {"VOCAL WAVETABLE",    {2,  0,  6,  0, 110, 10,  0, 64}, {20,  90, 115, 60},  0, 0, FX( 0, 30, 20, 45), PAT(5)},
    {"SYNC BASS",   {4, 20,  0, 60,  80, 30, 30, 64}, { 0,  70,  80, 30}, 20, 1, FX(10,  0,  0,  6), PAT(2)},
    {"FM GROWL",    {5, 30,  0, 40,  85, 40, 40, 64}, { 0,  70,  90, 30},  0, 1, FX(20,  0,  0,  4), PAT(1)},
    {"DIGITAL BELL",   {7, 60,  0,  0, 120,  0,  0, 64}, { 0,  96,  36, 90},  0, 0, FX( 0, 20, 30, 50), PAT(7)},
    {"RESONANT SWEEP",    {3,  0,  7,  0, 110, 10,  0, 64}, { 0,  90, 100, 60},  0, 0, FX( 0, 20, 30, 40), PAT(4)},
    {"PWM STRINGS",     {1, 30,  9,  0,  90, 10,  0, 40}, {40, 100, 120, 90},  0, 0, FX( 0, 60,  0, 55), PAT(5)},
    {"WAVETABLE BASS",     {0, 60,  0, 80,  60, 30, 20, 64}, { 0,  70,  80, 20}, 20, 1, FX( 0,  0,  0,  5), PAT(2)},
    {"VOCAL PAD",   {2, 40, 10, 10,  92, 10,  0, 40}, {46, 100,  76, 95},  0, 0, FX( 0,  8,  4, 12), PAT(5)},
    {"DIGITAL PAD",    {6, 20, 12,  0, 100, 10,  0, 40}, {44, 100, 115, 95},  0, 0, FX( 0, 40, 20, 60), PAT(5)},
    {"SYNC SCREAM", {4, 10,  0,  0, 110, 40, 40, 64}, { 2,  70, 110, 40},  0, 1, FX(10, 10, 26, 24), PAT(4)},
#ifdef STALLION_BANK_WAVE
    STALLION_BANK_WAVE
#endif
    /* 26 Curated Super-PPG + Surge XT GPL-3.0 Presets */
    {"PPG WAVE 2",  { 8, 28, 10, 20, 108, 22,  0, 48}, {55, 100, 116, 90},  0, 0, FX( 0, 35, 22, 55), PAT(5)},
    {"PPG CHOIR",   {28, 36,  8, 15, 114, 14,  0, 44}, {75, 100, 108, 92},  0, 0, FX( 0, 30, 18, 42), PAT(5)},
    {"PPG BELL KEYS", {12, 48,  6,  0, 120,  8,  0, 64}, { 0,  96,  24, 72},  0, 0, FX( 0, 25, 30, 50), PAT(7)},
    {"PPG GLASS",   {12, 32,  8, 42, 118, 12,  0, 56}, {35, 100, 105, 85},  0, 0, FX( 0, 40, 28, 60), PAT(5)},
    {"PPG BRASS",   {15, 24,  8, 24,  78, 20, 10, 64}, {18,  84, 104, 42}, 36, 0, FX( 0, 22, 12, 30), PAT(4)},
    {"PPG STRINGS",  {11, 34, 12,  0,  96, 16,  0, 40}, {72, 102, 120, 94},  0, 0, FX( 0, 55, 18, 58), PAT(5)},
    {"PPG ORGAN",   {13, 54,  4, 30, 120,  0, 10, 64}, { 0,  40, 127, 22},  0, 0, FX( 0, 28, 14, 34), PAT(4)},
    {"PPG PLUCK",   {10, 18,  4,  0, 106, 26,  0, 64}, { 0,  86,  54, 48}, 24, 0, FX( 0, 18, 26, 36), PAT(4)},
    {"SURGE SINE SAW", {16, 44,  9, 24, 108, 20,  0, 60}, { 8,  88, 108, 52}, 12, 0, FX( 0, 30, 16, 38), PAT(4)},
    {"SURGE PWM",   {17, 38, 10,  0,  98, 18,  0, 48}, {45,  96, 116, 82},  0, 0, FX( 0, 48, 16, 48), PAT(5)},
    {"SURGE CS80",  {19, 30,  8, 20,  84, 24, 12, 56}, {22,  86, 106, 56}, 30, 0, FX( 0, 32, 20, 46), PAT(5)},
    {"FORMANT VOX", {20, 24,  7,  0, 112, 16,  0, 64}, {18,  90, 114, 62},  0, 0, FX( 0, 36, 24, 52), PAT(5)},
    {"MULTI FORMANT",  {21, 16,  8,  0, 116, 18,  0, 64}, {26,  94, 112, 68},  0, 0, FX( 0, 34, 28, 54), PAT(5)},
    {"BAND SWEEP",  {22, 22, 10, 20, 110, 28,  0, 52}, {40,  98, 110, 76},  0, 0, FX( 0, 38, 26, 56), PAT(5)},
    {"DIODE RESONANT",  {23, 36,  0, 40,  72, 72, 38, 64}, { 0,  74,  78, 28}, 32, 1, FX(14,  0, 12, 14), PAT(2)},
    {"SYNC LEAD PLUS",  {24, 28,  6,  0, 112, 34, 24, 64}, { 0,  76, 108, 38}, 14, 1, FX(10, 16, 28, 28), PAT(4)},
    {"PD RESONANT KEYS", {25, 32,  5,  0, 114, 16,  0, 64}, { 0,  92,  64, 56}, 16, 0, FX( 0, 24, 24, 42), PAT(4)},
    {"FM WINDOW",   {26, 42,  6, 26, 118, 12,  0, 64}, { 4,  92,  74, 64},  0, 0, FX( 0, 26, 26, 48), PAT(7)},
    {"FLANGE PAD",  {27, 46, 12,  0, 104, 18,  0, 42}, {74, 102, 118, 92},  0, 0, FX( 0, 46, 24, 64), PAT(5)},
    {"VOCAL OOH",   {29, 30,  8, 18,  72, 16,  0, 48}, {40,  98, 116, 86},  0, 0, FX( 0, 38, 22, 56), PAT(5)},
    {"DIGITAL DRAWBAR",  {30, 56,  4, 48, 120,  0,  8, 64}, { 0,  46, 124, 24},  0, 0, FX( 0, 26, 14, 34), PAT(4)},
    {"MYSTIC PAD",  {31, 40, 10, 40, 112, 14,  0, 44}, {76, 104, 118, 94},  0, 0, FX( 0, 44, 32, 66), PAT(5)},
    {"FOLD BASS PLUS",  { 9, 26,  0, 54,  68, 36, 12, 64}, { 0,  68,  84, 24}, 26, 1, FX( 4,  0,  0,  6), PAT(2)},
    {"LADDER BASS", { 8, 48,  0, 72,  58, 44, 22, 64}, { 0,  72,  82, 22}, 28, 1, FX( 8,  0,  0,  6), PAT(2)},
    {"DIODE ACID PLUS", {14, 34,  0, 36,  62, 76, 44, 64}, { 0,  64,  68, 18}, 36, 1, FX(18,  0,  8, 10), PAT(1)},
    {"SUB FM GROWL", {18, 38,  0, 56,  78, 52, 34, 64}, { 0,  74,  92, 28}, 22, 1, FX(16,  8, 10, 12), PAT(1)},
    /* 12 Absorbed DWAVE Wavetables & Showcase Presets (tables 32..47) */
    {"DIGI GROWL BASS",  {43, 40,  8, 24,  92, 48, 30, 64}, { 0,  70,  96, 24}, 36, 1, FX(14,  0, 10, 12), PAT(1)},
    {"DIGI REESE SWEEP",  {41, 52, 14,  0,  84, 34, 16, 64}, { 5,  88, 100, 44}, 28, 1, FX(10, 24, 15, 22), PAT(1)},
    {"DIGI HOOVER RAVE",  {42, 48, 18,  0, 106, 30, 10, 64}, { 4,  90,  96, 52}, 22, 0, FX( 4, 14, 10, 18), PAT(0)},
    {"DIGI VOWEL PAD",  {33, 54,  9, 18,  98, 22,  0, 52}, {48,  96, 104, 76}, 16, 0, FX( 0, 42, 26, 62), PAT(5)},
    {"DIGI GLASS BELL",  {37, 68,  4,  0, 118, 18,  0, 64}, { 0,  84,  48, 68}, 24, 0, FX( 0, 22, 34, 54), PAT(7)},
    {"DIGI WOBBLE SUB",  {44, 36,  0, 52,  78, 56, 32, 64}, { 0,  66,  92, 26}, 42, 1, FX(16,  0, 12, 14), PAT(1)},
    {"DIGI METAL PLUCK",  {46, 44,  6, 20, 112, 26, 10, 64}, { 0,  78,  46, 58}, 30, 0, FX( 6, 16, 28, 48), PAT(7)},
    {"DIGI AIR PIPE",  {40, 64,  5,  0, 114, 12,  0, 60}, {28,  92, 102, 64}, 14, 0, FX( 0, 32, 22, 58), PAT(5)},
    {"DIGI TUBULAR CHIME",  {37, 58,  3,  0, 120, 16,  0, 64}, { 0,  86,  42, 74}, 18, 0, FX( 0, 20, 32, 60), PAT(7)},
    {"DIGI DUAL PLUCK",   {39, 50,  9, 26, 108, 44,  8, 64}, {10,  86,  90, 46}, 32, 0, FX( 8, 26, 26, 44), PAT(0)},
    {"DIGI YELL FORMANT",  {45, 62,  8,  0, 108, 36, 14, 64}, { 4,  84,  98, 40}, 34, 0, FX(10, 20, 22, 34), PAT(4)},
    {"DIGI STEP PULSE",  {47, 72,  4,  0, 116, 24,  8, 64}, { 0,  76,  72, 42}, 28, 0, FX( 4, 18, 30, 36), PAT(6)},
};

static const ul_wp_cfg_t WAVE_PRO_CFG[38] = {
    /* scan,              warp,             amt, flt,          tbl2, sub_fm, pos2, rsv */
    {WP_SCAN_PPG_STEP,  WP_WARP_NONE,     0u,  WP_FLT_PPG24,  0u,   0u,    0u,  0u, 0u, {0}, {0}, {0}}, /* PPG WAVE 2 */
    {WP_SCAN_PPG_STEP,  WP_WARP_FORMANT, 25u,  WP_FLT_PPG24,  0u,   0u,    0u,  0u, 0u, {0}, {0}, {0}}, /* PPG CHOIR */
    {WP_SCAN_PPG_STEP,  WP_WARP_NONE,     0u,  WP_FLT_PPG24, 10u,   0u,    0u,  0u, 0u, {0}, {0}, {0}}, /* PPG BELLKEY */
    {WP_SCAN_UPPER_SUB, WP_WARP_NONE,     0u,  WP_FLT_PPG24, 26u,   0u,   40u,  0u, 0u, {0}, {0}, {0}}, /* PPG GLASS */
    {WP_SCAN_ZC_MORPH,  WP_WARP_NONE,     0u,  WP_FLT_PPG24,  0u,   0u,    0u,  0u, 0u, {0}, {0}, {0}}, /* PPG BRASS */
    {WP_SCAN_PPG_STEP,  WP_WARP_PWM,     30u,  WP_FLT_PPG24,  0u,   0u,    0u,  0u, 0u, {0}, {0}, {0}}, /* PPG STRING */
    {WP_SCAN_PPG_STEP,  WP_WARP_NONE,     0u,  WP_FLT_TSVF,   0u,   0u,    0u,  0u, 0u, {0}, {0}, {0}}, /* PPG ORGAN */
    {WP_SCAN_PPG_STEP,  WP_WARP_PD_KNEE, 45u,  WP_FLT_PPG24,  0u,   0u,    0u,  0u, 0u, {0}, {0}, {0}}, /* PPG PLUCK */
    {WP_SCAN_SMOOTH,    WP_WARP_NONE,     0u,  WP_FLT_PPG24,  0u,   0u,    0u,  0u, 0u, {0}, {0}, {0}}, /* SURGE SINSW */
    {WP_SCAN_SMOOTH,    WP_WARP_PWM,     55u,  WP_FLT_PPG24,  0u,   0u,    0u,  0u, 0u, {0}, {0}, {0}}, /* SURGE PWM */
    {WP_SCAN_ZC_MORPH,  WP_WARP_NONE,     0u,  WP_FLT_PPG24,  0u,   0u,    0u,  0u, 0u, {0}, {0}, {0}}, /* SURGE CS80 */
    {WP_SCAN_SMOOTH,    WP_WARP_FORMANT, 50u,  WP_FLT_PPG24,  0u,   0u,    0u,  0u, 0u, {0}, {0}, {0}}, /* FORMANT VOX */
    {WP_SCAN_ZC_MORPH,  WP_WARP_FORMANT, 65u,  WP_FLT_TSVF,   0u,   0u,    0u,  0u, 0u, {0}, {0}, {0}}, /* MULTI FORM */
    {WP_SCAN_SMOOTH,    WP_WARP_PD_KNEE, 35u,  WP_FLT_PPG24,  0u,   0u,    0u,  0u, 0u, {0}, {0}, {0}}, /* BAND SWEEP */
    {WP_SCAN_SMOOTH,    WP_WARP_NONE,     0u,  WP_FLT_DIODE,  0u,   0u,    0u,  0u, 0u, {0}, {0}, {0}}, /* DIODE RESO */
    {WP_SCAN_ZC_MORPH,  WP_WARP_SYNC,    60u,  WP_FLT_DIODE,  0u,   0u,    0u,  0u, 0u, {0}, {0}, {0}}, /* SYNC LEAD+ */
    {WP_SCAN_SMOOTH,    WP_WARP_PD_KNEE, 52u,  WP_FLT_PPG24,  0u,   0u,    0u,  0u, 0u, {0}, {0}, {0}}, /* PD RESO KEY */
    {WP_SCAN_SMOOTH,    WP_WARP_NONE,     0u,  WP_FLT_TSVF,   0u,  45u,    0u,  0u, 0u, {0}, {0}, {0}}, /* FM WINDOW */
    {WP_SCAN_SMOOTH,    WP_WARP_PWM,     40u,  WP_FLT_PPG24,  0u,   0u,    0u,  0u, 0u, {0}, {0}, {0}}, /* FLANGE PAD */
    {WP_SCAN_PPG_STEP,  WP_WARP_FORMANT, 35u,  WP_FLT_PPG24,  0u,   0u,    0u,  0u, 0u, {0}, {0}, {0}}, /* VOCAL OOH */
    {WP_SCAN_UPPER_SUB, WP_WARP_NONE,     0u,  WP_FLT_TSVF,  13u,   0u,   80u,  0u, 0u, {0}, {0}, {0}}, /* DIGI DRWBR */
    {WP_SCAN_UPPER_SUB, WP_WARP_NONE,     0u,  WP_FLT_PPG24, 28u,   0u,   64u,  0u, 0u, {0}, {0}, {0}}, /* MYSTIC PAD */
    {WP_SCAN_SMOOTH,    WP_WARP_FOLD,    65u,  WP_FLT_PPG24,  0u,   0u,    0u,  0u, 0u, {0}, {0}, {0}}, /* FOLD BASS+ */
    {WP_SCAN_ZC_MORPH,  WP_WARP_PWM,     30u,  WP_FLT_PPG24,  0u,   0u,    0u,  0u, 0u, {0}, {0}, {0}}, /* LADDER BASS */
    {WP_SCAN_PPG_STEP,  WP_WARP_FOLD,    50u,  WP_FLT_DIODE,  0u,   0u,    0u,  0u, 0u, {0}, {0}, {0}}, /* DIODE ACID+ */
    {WP_SCAN_UPPER_SUB, WP_WARP_NONE,     0u,  WP_FLT_DIODE, 24u,  80u,   48u,  0u, 0u, {0}, {0}, {0}}, /* SUBFM GROWL */
    /* 12 Absorbed DWAVE Pro Configurations */
    {WP_SCAN_SMOOTH,    WP_WARP_FOLD,    45u,  WP_FLT_DIODE,  0u,   0u,    0u,  0u, 0u, {0}, {0}, {0}}, /* D:GROWL BS */
    {WP_SCAN_ZC_MORPH,  WP_WARP_PWM,     35u,  WP_FLT_PPG24,  0u,   0u,    0u,  0u, 0u, {0}, {0}, {0}}, /* D:REESE SW */
    {WP_SCAN_UPPER_SUB, WP_WARP_NONE,     0u,  WP_FLT_PPG24, 32u,   0u,   48u,  0u, 0u, {0}, {0}, {0}}, /* D:HOOVR RV */
    {WP_SCAN_SMOOTH,    WP_WARP_FORMANT, 55u,  WP_FLT_PPG24,  0u,   0u,    0u,  0u, 0u, {0}, {0}, {0}}, /* D:VOWEL PD */
    {WP_SCAN_ZC_MORPH,  WP_WARP_NONE,     0u,  WP_FLT_TSVF,   0u,   0u,    0u,  0u, 0u, {0}, {0}, {0}}, /* D:GLASS BL */
    {WP_SCAN_SMOOTH,    WP_WARP_PD_KNEE, 50u,  WP_FLT_DIODE,  0u,   0u,    0u,  0u, 0u, {0}, {0}, {0}}, /* D:WOBBL SB */
    {WP_SCAN_ZC_MORPH,  WP_WARP_SYNC,    30u,  WP_FLT_TSVF,   0u,   0u,    0u,  0u, 0u, {0}, {0}, {0}}, /* D:METAL PL */
    {WP_SCAN_SMOOTH,    WP_WARP_NONE,     0u,  WP_FLT_PPG24,  0u,   0u,    0u,  0u, 0u, {0}, {0}, {0}}, /* D:AIR PIPE */
    {WP_SCAN_UPPER_SUB, WP_WARP_NONE,     0u,  WP_FLT_TSVF,  12u,   0u,   40u,  0u, 0u, {0}, {0}, {0}}, /* D:CHIME TB */
    {WP_SCAN_ZC_MORPH,  WP_WARP_FORMANT, 40u,  WP_FLT_PPG24,  0u,   0u,    0u,  0u, 0u, {0}, {0}, {0}}, /* D:DUAL PK */
    {WP_SCAN_SMOOTH,    WP_WARP_FORMANT, 60u,  WP_FLT_DIODE,  0u,   0u,    0u,  0u, 0u, {0}, {0}, {0}}, /* D:YELL FRM */
    {WP_SCAN_PPG_STEP,  WP_WARP_NONE,     0u,  WP_FLT_PPG24,  0u,   0u,    0u,  0u, 0u, {0}, {0}, {0}}, /* D:STEP DIG */
};

#define WAVE_NPRESETS        ((uint32_t)NELEM(WAVE_PRESETS))
#define WAVE_PRO_NPRESETS    ((uint32_t)NELEM(WAVE_PRO_CFG))
#define WAVE_LEGACY_NPRESETS (WAVE_NPRESETS - WAVE_PRO_NPRESETS)

#define UL_WAVE_PRO_DSP_ONLY 1
#include "lote18/ul_wave_pro.c"
#undef UL_WAVE_PRO_DSP_ONLY

static void wave_block(track_t *t)
{
    ul_wave_pro_block(t);
    wt_service();
}

static void wave_note_on(track_t *t, voice_t *v)
{
    uint32_t ti = (uint32_t)(t - trk) % NTRK;
    uint32_t vi = (uint32_t)(v - t->v) % NVOICE;
    if (!v->env && !v->env_out) {
        v->ph[0] = 0;
        v->ph[1] = 0x55555555u;
        v->ph[2] = 0;
        v->s[0] = v->s[1] = 0;
        v->s[5] = 1800;
        v->s[6] = 20480;
        v->s[7] = -1;
        ul_wave_pro_note_on(ti, vi);
    }
}

static void wave_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    uint32_t ti = (uint32_t)(t - trk) % NTRK;
    const int16_t *p = t->p;
    int32_t acc[CTL], pos[CTL];
    uint32_t want = (uint32_t)p[P_E0] % WT_NALL, i, inc1 = m->inc, inc2;
    int32_t det = p[P_E2], sub = p[P_E3] * 258, drive = 32768 + p[P_E6] * 768, dw = p[P_E6] * 258, drv = p[P_E6];
    int32_t cut = (p[P_E4] << 8) + m->cutoff + (p[P_E7] * (v->pitch16 - 60 * 16) >> 4);
    int32_t p1 = clamp((p[P_E1] << 8) + m->shape - (64 << 8), 0, 127 << 8) * (int32_t)(WT_NF - 1u) / 127;
    int32_t p0 = v->s[7] < 0 || v->s[7] > (int32_t)((WT_NF - 1u) << 8) ? p1 : v->s[7];
    int32_t sv[2] = {v->s[0], v->s[1]};
    tsvf_t flt;
    if (n > CTL)
        return;
    ul_wave_pro_sync_preset(t);
    if (ul_wp_cfg[ti].custom_active != 0u || ul_wp_cfg[ti].cache_slot_p1 != 0u) {
        ul_wave_pro_render(t, v, out, n, m);
        return;
    }
    if (wt_have != (int32_t)want) {
        v->ph[0] += inc1 * n;
        v->ph[1] += inc1 * n;
        v->ph[2] += (inc1 >> 1) * n;
        return;
    }
    if (!ul_wp_is_legacy(ti)) {
        ul_wave_pro_render(t, v, out, n, m);
        return;
    }
    inc2 = inc1 + (uint32_t)(((uint64_t)inc1 * (uint32_t)(det * 38)) >> 16);
    for (i = 0; i < n; i++) {
        acc[i] = 0;
        pos[i] = p0 + (((p1 - p0) * (int32_t)i) >> CTL_LOG2);
    }
    wave_osc(acc, n, &v->ph[0], inc1, pos, det ? 16384 : 32767);
    if (det)
        wave_osc(acc, n, &v->ph[1], inc2, pos, 16384);
    else
        v->ph[1] += inc1 * n;
    if (sub) {
        uint32_t ph = v->ph[2], si = inc1 >> 1;
        for (i = 0; i < n; i++, ph += si)
            acc[i] += mulq15(osc_sine(ph), sub) >> 1;
        v->ph[2] = ph;
    } else {
        v->ph[2] += (inc1 >> 1) * n;
    }
    tsvf_coef(&flt, cut, p[P_E5]);
    for (i = 0; i < n; i++) {
        int32_t s = acc[i];
        if (drv)
            s += mulq15(softclip(((s >> 2) * (drive >> 2)) >> 11) - s, dw);
        {
            int32_t y = tsvf_lp(&flt, s >> 1, &sv[0], &sv[1]);
            float ys = fm_tanhf((float)y * (1.0f / 5300.0f));
            s = (int32_t)(ys * 15400.0f);
        }
        out[i] += VOICE_OUT(s, amp_at(m, i), 1);
    }
    v->s[0] = sv[0];
    v->s[1] = sv[1];
    v->s[7] = p1;
}

static const engine_t ENG_WAVE = {
    .name = "WAVE",
    .page_title = {"WAVE", "FLT"},
    .edit = {
        PN("TABL", F_ENUM,   0, WT_NALL - 1,  0, WT_ALL_NAMES),
        PU("POS",  F_PCT,    0, 127,          0, 0),
        PU("DTN",  F_INT,    0,  50,          0, "ct"),
        PU("SUB",  F_PCT,    0, 127,          0, 0),
        PU("CUT",  F_CUTOFF, 0, 127,        110, 0),
        PU("RES",  F_PCT,    0, 127,         10, 0),
        PU("DRV",  F_PCT,    0, 127,          0, 0),
        PU("KTR",  F_PCT,    0, 127,         64, 0),
    },
    .presets = WAVE_PRESETS,
    .npresets = NELEM(WAVE_PRESETS),
    .knob = {P_E1, P_E4, P_E5, P_E0},
    .keep = 0x03,
    .note_on = wave_note_on,
    .render = wave_render,
    .block = wave_block,
};
