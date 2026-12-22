/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Stephane Schmitz
 * Based on reSID 0.16 (MOS 6581 / 8580 SID emulator, Copyright (C) 2004 Dag Lem <resid@nimrod.no>,
 * GPL-2.0-or-later; github.com/simonowen/resid), combined-waveform and filter-curve data in sid_tab.h. */
/* SID: MOS 6581 / 8580 reSID-based voice (Mini-Tone via Optimist, ported to Felucca Unleashed).
 * EDIT 1 (OSC): WAVE, PW, MOD, RATIO   EDIT 2 (FILTER): MODE, CUT, RES, MODEL */
#include "sid_tab.h"
#define SID_POLY 12
#define SID_NSTEP 4
#define SID_DT256 ((985248 * 256) / FS / SID_NSTEP)
#define SID_EXT_K ((105 * 985248 / 16) / FS)

static const char *const N_SID_WAVE[] = {"TRI", "SAW", "PULSE", "NOISE", "TRI+SAW", "TRI+PUL", "SAW+PUL", "T+S+P"};
static const uint8_t SID_WMASK[8] = {1, 2, 4, 8, 3, 5, 6, 7};
static const char *const N_SID_MOD[] = {"OFF", "SYNC", "RING", "SYN+RNG"};
static const char *const N_SID_FMODE[] = {"OFF", "LP", "BP", "LP+BP", "HP", "NOTCH", "BP+HP", "ALL"};
static const char *const N_SID_MODEL[] = {"6581", "8580"};
#define SID_LFSR_INIT 0x7FFFF8u
#define SID_OVER 8
static const uint8_t SID_TGAIN[2][4] = {{64, 16, 40, 96}, {16, 16, 16, 16}};

AINL uint32_t sid_lfsr(uint32_t r) { return ((r << 1) | (((r >> 22) ^ (r >> 17)) & 1u)) & 0x7FFFFFu; }

AINL uint32_t sid_w12(uint32_t mask, uint32_t ph0, uint32_t ph1, uint32_t pw, uint32_t ring, uint32_t lf,
                      const uint8_t (*wt)[4096])
{
    uint32_t a = ph0 >> 20, tri = (((ring ? ph0 ^ ph1 : ph0) & 0x80000000u ? ~ph0 : ph0) >> 19) & 0xFFFu;
    uint32_t pul = a >= pw ? 0xFFFu : 0u;
    switch (mask) {
    case 1:
        return tri;
    case 2:
        return a;
    case 4:
        return pul;
    case 8:
        return (((lf >> 22) & 1u) << 11) | (((lf >> 20) & 1u) << 10) | (((lf >> 16) & 1u) << 9) | (((lf >> 13) & 1u) << 8) |
               (((lf >> 11) & 1u) << 7) | (((lf >> 7) & 1u) << 6) | (((lf >> 4) & 1u) << 5) | (((lf >> 2) & 1u) << 4);
    case 3:
        return (uint32_t)wt[0][a] << 4;
    case 5:
        return ((uint32_t)wt[1][tri >> 1] << 4) & pul;
    case 6:
        return ((uint32_t)wt[2][a] << 4) & pul;
    default:
        return ((uint32_t)wt[3][a] << 4) & pul;
    }
}

#define SID_DCQ (1 << 30)
static int32_t sid_dc(int32_t q)
{
    uint32_t mask = SID_WMASK[(uint32_t)q & 7u], pw = ((uint32_t)q >> 3) & 0xFFFu, k, sum = 0;
    const uint8_t (*wt)[4096] = SID_WAVE[((uint32_t)q >> 15) & 1u];
    for (k = 0; k < 64u; k++)
        sum += sid_w12(mask, (k << 26) + (1u << 25), 0, pw, 0, 0, wt);
    return (int32_t)(sum >> 6) - 2048;
}

static void sid_note_on(track_t *t, voice_t *v)
{
    const int16_t *p = t->p;
    uint32_t e0 = (uint32_t)p[P_E0] & 7u, pw = (uint32_t)clamp(p[P_E1] * 32, 16, 4080);
    v->ph[1] = 0;
    if (!v->s[2])
        v->s[2] = (int32_t)SID_LFSR_INIT;
    v->s[0] = v->s[1] = v->s[4] = v->s[5] = 0;
    if (SID_WMASK[e0] != 8u)
        v->s[6] = SID_DCQ | (int32_t)(e0 | pw << 3 | (uint32_t)(p[P_E7] != 0) << 15);
    else
        v->s[6] = 0;
}

static void sid_render(track_t *t, voice_t *v, int32_t *__restrict out, uint32_t n, const vmod_t *m)
{
    const int16_t *p = t->p;
    if (v->s[6] >= SID_DCQ)
        v->s[6] = sid_dc(v->s[6]);
    uint32_t mask = SID_WMASK[(uint32_t)p[P_E0] & 7u], md = (uint32_t)p[P_E2] & 3u, fm = (uint32_t)p[P_E4] & 7u, i;
    uint32_t sync = md & 1u, ring = md >> 1, model = p[P_E7] != 0;
    const uint8_t (*wt)[4096] = SID_WAVE[model];
    uint32_t pw = (uint32_t)clamp(p[P_E1] * 32 + ((m->shape - (64 << 8)) >> 3), 16, 4080);
    uint32_t inc = m->inc, inc2 = 0, ph0 = v->ph[0], ph1 = v->ph[1], lf = (uint32_t)v->s[2] & 0x7FFFFFu;
    int32_t vbp = v->s[0], vlp = v->s[1], vhp = v->s[4], ext = v->s[5], dc = v->s[6], q = 0, wd = 0, gain = 16;
    uint32_t tab = mask == 3u || (mask >= 5u && mask != 8u);
    uint32_t d0 = inc >> 3, d1 = 0;
    if (!lf)
        lf = SID_LFSR_INIT;
    if (sync || ring) {
        int32_t f_p = m->pitch16 + p[P_E3] * 16;
        inc2 = pitch_inc(clamp(f_p, 0, 2047));
        if (m->fine)
            inc2 = (uint32_t)cents_inc(clamp(f_p, 0, 2047), 0, m->fine);
    }
    d1 = inc2 >> 3;
    if (tab)
        gain = SID_TGAIN[model][mask == 3u ? 0 : mask - 4u];
    if (fm) {
        int32_t cq8 = clamp((p[P_E5] << 8) + m->cutoff, 0, 127 << 8), fc = (cq8 * 4128) >> 16;
        wd = (((int32_t)SID_W0[model][fc] << 1) * SID_DT256) >> 14;
        q = SID_Q1024[(p[P_E6] >> 3) & 15];
    }
    for (i = 0; i < n; i++) {
        uint32_t w = sid_w12(mask, ph0, ph1, pw, ring, lf, wt);
        int32_t y;
        if (tab || sync) {
            uint32_t j;
            for (j = 1; j < SID_OVER; j++)
                w += sid_w12(mask, ph0 + j * d0, ph1 + j * d1, pw, ring, lf, wt);
            w >>= 3;
        }
        y = (((int32_t)w - 2048 - dc) * 2 * gain) >> 4;
        uint32_t old = ph0;
        ph0 += inc;
        if (mask == 8u) {
            uint32_t c = (((ph0 - 0x08000000u) >> 28) - ((old - 0x08000000u) >> 28)) & 15u;
            while (c--)
                lf = sid_lfsr(lf);
        }
        if (inc2) {
            uint32_t o1 = ph1;
            ph1 += inc2;
            if (sync && !(o1 & 0x80000000u) && (ph1 & 0x80000000u)) {
                uint32_t f = (ph1 - 0x80000000u) / ((inc2 >> 16) | 1u);
                ph0 = mulq16((int32_t)inc, f > 65535u ? 65535u : f);
            }
        }
        if (fm) {
            int32_t j, vi = y;
            for (j = 0; j < SID_NSTEP; j++) {
                int32_t dbp = (wd * vhp) >> 14, dlp = (wd * vbp) >> 14;
                vbp -= dbp;
                vlp -= dlp;
                /* v5.28: Authentic 6581 MOSFET V_gs nonlinear filter saturation (warm asymmetric knee) */
                if (!model) {
                    int32_t bp_nl = soft_knee(vbp + (vbp >> 4), 22000);
                    vhp = ((bp_nl * q) >> 10) - vlp - vi;
                    vhp = soft_knee(vhp, 26000);
                } else {
                    vhp = ((vbp * q) >> 10) - vlp - vi;
                }
            }
            vbp = clamp(vbp, -100000, 100000);
            vlp = clamp(vlp, -100000, 100000);
            vhp = clamp(vhp, -100000, 100000);
            y = 0;
            if (fm & 1u)
                y += vlp;
            if (fm & 2u)
                y += vbp;
            if (fm & 4u)
                y += vhp;
        }
        y = clamp(y, -20000, 20000);
        ext += (((y << 8) - ext) * SID_EXT_K) >> 16;
        out[i] += VOICE_OUT(soft_knee((y - (ext >> 8)) << 3, 32000), amp_at(m, i), 0);
    }
    v->ph[0] = ph0;
    v->ph[1] = ph1;
    v->s[0] = vbp;
    v->s[1] = vlp;
    v->s[2] = (int32_t)lf;
    v->s[4] = vhp;
    v->s[5] = ext;
}

static const preset_t SID_PRESETS[] = {
    /* {WAVE, PW, MOD, RATIO, MODE, CUT, RES, MODEL}, {A D S R}, fenv, mono */
    {"PULSE LEAD",   {2, 40, 0,  0, 1,  48,  50, 0}, { 0, 70, 100, 45},  20, 1, FX( 0, 10, 0,  6), PAT(4)},
    {"SAW BASS",     {1,  0, 0,  0, 1,  14,  70, 0}, { 0, 60,  60, 30},  60, 1, FX(10,  0, 0,  4), PAT(2)},
    {"TRIANGLE FLUTE",    {0,  0, 0,  0, 0,   0,   0, 0}, {25, 85, 110, 60},   0, 0, FX( 0, 20, 0,  8), PAT(4)},
    {"SYNC LEAD",    {1,  0, 1,  7, 1,  52,  30, 0}, { 0, 75, 100, 40},  25, 1, FX(10, 10, 0,  6), PAT(4)},
    {"RING BELL",    {0,  0, 2, 19, 0,   0,   0, 0}, { 0, 85,   0, 75},   0, 0, FX( 0, 15, 0,  8), PAT(7)},
    {"NOISE HAT",    {3,  0, 0,  0, 4,  80,  20, 0}, { 0, 45,   0, 25},   0, 0, FX( 0,  0, 0,  4), PAT(12)},
    {"PWM STRINGS",  {2, 64, 0,  0, 1,  36,  20, 0}, {70, 90, 110, 85},  10, 0, FX( 0, 55, 0,  8), PAT(5)},
    {"COMBO BITE",   {6, 50, 0,  0, 1,  33,  90, 0}, { 0, 62,  50, 30},  35, 1, FX(20,  0, 0,  4), PAT(1)},
    {"6581 GROWL",   {1,  0, 0,  0, 1,  10, 110, 0}, { 0, 55,  40, 25},  63, 1, FX(25,  0, 0,  4), PAT(1)},
    {"8580 ACID",    {1,  0, 0,  0, 1,  12, 110, 1}, { 0, 55,  40, 25},  50, 1, FX(25,  0, 0,  4), PAT(1)},
    {"6581 PULSE-SAW REED", {6, 70, 0,  0, 1,  60,  40, 0}, {10, 70,  90, 50},  20, 0, FX( 0, 15, 0,  6), PAT(4)},
    {"8580 PULSE-SAW REED", {6, 70, 0,  0, 1,  35,  40, 1}, {10, 70,  90, 50},  20, 0, FX( 0, 15, 0,  6), PAT(4)},
    {"8580 STEREO PAD",  {4,  0, 0,  0, 1,  40,  30, 1}, {80, 95, 100, 90},  15, 0, FX( 0, 50, 0,  8), PAT(5)},
    {"HOLLOW KEYS",  {5, 60, 0,  0, 0,   0,   0, 0}, { 0, 75,  20, 45},   0, 0, FX( 0, 15, 0,  6), PAT(6)},
    {"PULSE-SAW VOWEL",    {7, 45, 0,  0, 2,  15, 100, 1}, {20, 80,  90, 50},  20, 1, FX( 0, 20, 0,  6), PAT(4)},
    {"SYNC RIP",     {1,  0, 1,  3, 1,  56,  60, 0}, { 0, 75, 100, 40},  30, 1, FX(15, 10, 0,  5), PAT(4)},
    {"RING CLANG",   {5, 64, 2, 13, 0,   0,   0, 0}, { 0, 70,   0, 70},   0, 0, FX( 0, 20, 0,  8), PAT(7)},
    {"RING SYNC",    {0,  0, 3,  5, 1,  70,  40, 0}, { 0, 70,  60, 50},  20, 1, FX( 0, 15, 0,  6), PAT(4)},
    {"NOTCH PAD",    {1,  0, 0,  0, 5,  20,  70, 1}, {85, 95, 100, 90},  20, 0, FX( 0, 45, 0,  8), PAT(5)},
    {"WAH LEAD",     {2, 30, 0,  0, 2,  40, 120, 0}, { 0, 70, 100, 40},  45, 1, FX(10, 10, 0,  6), PAT(4)},
    {"HIGHPASS PLUCK",     {2, 32, 0,  0, 4,  28,  60, 0}, { 0, 50,   0, 40},  15, 0, FX( 0, 15, 0,  6), PAT(3)},
    {"NOISE BASS",   {3,  0, 0,  0, 1,  25,  80, 0}, { 0, 70,  70, 40},  30, 1, FX(10,  0, 0,  4), PAT(2)},
    {"NOISE SNARE",  {3,  0, 0,  0, 2,  70,  30, 0}, { 0, 50,   0, 35},   0, 0, FX( 0,  0, 0,  6), PAT(12)},
    {"NOISE ZAP",    {3,  0, 0,  0, 2, 100,  90, 0}, { 0, 60,   0, 45}, -50, 0, FX( 0,  0, 0,  6), PAT(3)},
    {"C64 ARPEGGIO",      {2, 32, 0,  0, 1,  60,  20, 0}, { 0, 45,   0, 30},   0, 0, FX( 0,  0, 0,  4), PAT(13)},
    {"8580 PULSE",   {2, 50, 0,  0, 1,  30,  40, 1}, { 0, 70, 100, 45},  20, 1, FX( 0, 10, 0,  6), PAT(4)},
};

static const engine_t ENG_SID = {
    .name = "SID",
    .page_title = {"OSC", "FILTER"},
    .edit = {
        PN("WAVE",  F_ENUM,  0,  7,  2, N_SID_WAVE),
        PU("PW",    F_PCT,   0, 127, 64, 0),
        PN("MOD",   F_ENUM,  0,  3,  0, N_SID_MOD),
        PU("RATIO", F_SEMI,-24, 24,  7, 0),
        PN("MODE",  F_ENUM,  0,  7,  1, N_SID_FMODE),
        PU("CUT",   F_PCT,   0, 127, 90, 0),
        PU("RES",   F_PCT,   0, 127, 40, 0),
        PN("MODEL", F_ENUM,  0,  1,  0, N_SID_MODEL),
    },
    .presets = SID_PRESETS,
    .npresets = NELEM(SID_PRESETS),
    .knob = {P_E0, P_E1, P_E5, P_E6},
    .poly = SID_POLY,
    .keep = 0x33,
    .note_on = sid_note_on,
    .render = sid_render,
};
