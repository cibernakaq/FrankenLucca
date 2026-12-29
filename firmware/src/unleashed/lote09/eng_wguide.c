/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 * Engine #51 PHYS 2 (WGUIDE) — Lote C (v0.27):
 *   Polyphonic Extended Physical Modeling Waveguide + Modal + Acoustic Body Synthesizer
 *   5 Physical Topologies:
 *     0 STR BOW - Nonlinear McIntyre-Smith stick-slip bowed string (continuous sustain)
 *     1 AIR JET - Breath + delayed tanh edge-tone jet flute / bamboo pipe
 *     2 PLUCK+  - Dispersion-allpass stiff plucked string + bridge pickup comb
 *     3 BAR/BEL - Mallet-excited waveguide + 4-mode inharmonic bar/bell bank
 *     4 OCARNA  - Helmholtz vessel flute cavity + edge-tone chiff + dual chamber
 *   Plus shared Acoustic Body Resonator (.post) & Sympathetic String Coupling */
#ifndef UNLEASHED_ENG_WGUIDE_C
#define UNLEASHED_ENG_WGUIDE_C

#include "../ul_dsp_compat.h"

#define WG_POLY       16u
#define WG_DLEN       960u
#define WG_ECHAR_DLEN (WG_DLEN / 2u) /* 480 + 480 dual-course strings (~92 Hz floor) */
#define WG_SYM_N      512u

enum { WG_BOW = 0, WG_JET, WG_PLK, WG_BAR, WG_OCARINA, WG_EGTR, WG_ECHAR, WG_MOD_N };
static const char *const N_WG_MODEL[WG_MOD_N] = { "STRBOW", "AIRJET", "PLUCK+", "BARBEL", "OCARNA", "E-GTR", "E-CHAR" };

#if !defined(__PI32V2__)
#define WG_BAR_MODES  8u
#define WG_BODY_MODES 6u
#else
#define WG_BAR_MODES  4u
#define WG_BODY_MODES 3u
#endif

typedef struct {
    int32_t ap_x[3], ap_y[3];
    int32_t lp_z, dc_x, dc_y;
    int32_t jet_lp;
#if !defined(__PI32V2__)
    union {
        int32_t bar_s1[WG_BAR_MODES];
        float   bar_f1[WG_BAR_MODES];
    };
    union {
        int32_t bar_s2[WG_BAR_MODES];
        float   bar_f2[WG_BAR_MODES];
    };
#else
    int32_t bar_s1[WG_BAR_MODES], bar_s2[WG_BAR_MODES];
#endif
    int32_t nz_lp, nz_hp;
    uint32_t wp, ex_rem, rng;
    uint32_t oca_age, oca_vib_ph;
    int32_t oca_scoop;
    adaa1_q15_t adaa_loop, adaa_out;
#if !defined(__PI32V2__)
    float th_s1, th_s2;
    float body_shelf;
#endif
} wg_vst_t;

typedef struct {
    int16_t  dl[WG_POLY][WG_DLEN];
    wg_vst_t vst[WG_POLY];
    int16_t  sym[WG_SYM_N];
    uint32_t sym_wp;
    int32_t  body_b1[WG_BODY_MODES], body_b2[WG_BODY_MODES];
    int32_t  sym_lp;
    uint32_t tail_env;
} wg_mem_t;
ENG_MEM_FITS("PHYS 2", sizeof(wg_mem_t));

static inline uint32_t wg_rng(uint32_t *s)
{
    uint32_t x = *s ? *s : 0x9E3779B9u;
    x ^= x << 13; x ^= x >> 17; x ^= x << 5;
    *s = x;
    return x;
}

static inline int32_t wg_bow_pump(int32_t y_ac, int32_t target_amp, int32_t drive)
{
    /* Positive small-signal regeneration + smooth kinetic saturation -> stable Helmholtz limit cycle */
    int32_t ay = y_ac < 0 ? -y_ac : y_ac;
    int32_t norm = (ay * 128) / (target_amp > 256 ? target_amp : 256);
    int32_t denom = 256 + ((norm * norm) >> 6);
    int32_t pump = (y_ac * drive) / (denom > 32 ? denom : 32);
    /* Asymmetric bow rosin 2nd-harmonic bite (zero DC mean) */
    int32_t bite = ((y_ac * (ay - (target_amp >> 2))) >> 17);
    return clamp(pump + (bite >> 2), -12000, 12000);
}

static int16_t wg_slide_c[NPART][WG_POLY];
static uint16_t wg_rasg_tm[NPART][WG_POLY];
static uint8_t wg_rasg_left[NPART][WG_POLY];
static uint8_t wg_eff_tech[NPART][WG_POLY];

static void wg_note_on(track_t *t, voice_t *v)
{
    uint32_t p = (uint32_t)(t - trk);
    wg_mem_t *wm = (wg_mem_t *)ENG_MEM(p);
    uint32_t vi = (uint32_t)(v - t->v);
    if (vi >= WG_POLY) return;
    wg_vst_t *st = &wm->vst[vi];
    int model = clamp(t->p[P_E0], 0, WG_MOD_N - 1);
    uint32_t i;
    ul_sartic_ensure_init(p);
    uint8_t sart_t = ul_sartic_effective_tech(p, (uint32_t)clamp(t->mw, 0, 127), (uint32_t)clamp(t->at, 0, 127));
    wg_eff_tech[p][vi] = sart_t;
    wg_slide_c[p][vi] = (sart_t == SART_SLIDE_GLISS) ? -300 : 0; /* -3 semitone slide up into note */
    wg_rasg_tm[p][vi] = (sart_t == SART_RASGUEO) ? 1u : 0u;
    wg_rasg_left[p][vi] = (sart_t == SART_RASGUEO) ? 3u : 0u;
    if (sart_t == SART_PICK_ALT || sart_t == SART_STRUM_DU || sart_t == SART_TREM_DEAD)
        ul_sartic_cfg[p].stroke_tog ^= 1u;
    if (!(ul_sartic_cfg[p].flags & SART_FLAG_LATCH) && ul_sartic_cfg[p].oneshot)
        ul_sartic_cfg[p].oneshot = 0u;

    st->rng = (v->age * 2654435761u) ^ ((uint32_t)v->note * 40503u) ^ 0xA55A1234u;
    if (model == WG_ECHAR) {
        /* v5.34 Electro-Charango dual-course waveguide (480 + 480 inside dl[vi], 0 extra RAM) */
        int16_t *dl_a = &wm->dl[vi][0];
        int16_t *dl_b = &wm->dl[vi][WG_ECHAR_DLEN];
        int32_t d_q8 = (int32_t)((1ULL << 40) / (pitch_inc(v->pitch16) ? pitch_inc(v->pitch16) : 65536u));
        uint32_t ex_a = (uint32_t)clamp(d_q8 >> 8, 16, (int32_t)(WG_ECHAR_DLEN - 4u));
        int32_t timb = clamp(t->p[P_E5], 0, 127);
        int32_t exct = clamp(t->p[P_E1], 0, 127);
        int32_t eff_pos = ul_sartic_cfg[p].pick_override ? (int32_t)ul_sartic_cfg[p].pick_pos : clamp(t->p[P_E3], 0, 127);
        if (sart_t == SART_PINCH_HARM) eff_pos = 18;
        else if (sart_t == SART_NAT_HARM) eff_pos = 64;
        for (i = 0; i < WG_DLEN; i++) wm->dl[vi][i] >>= 2;
        for (i = 0; i < 3u; i++) st->ap_x[i] = st->ap_y[i] = 0;
        st->adaa_loop.x1 = 0; st->adaa_loop.F1 = 0;
        st->adaa_out.x1 = 0;  st->adaa_out.F1 = 0;
        st->lp_z = st->dc_x = st->dc_y = st->jet_lp = 0;
        for (i = 0; i < WG_BAR_MODES; i++) st->bar_s1[i] = st->bar_s2[i] = 0;
#if !defined(__PI32V2__)
        st->th_s1 = st->th_s2 = st->body_shelf = 0.0f;
        for (i = 0; i < WG_BAR_MODES; i++) st->bar_f1[i] = st->bar_f2[i] = 0.0f;
#endif
        int32_t b_gain = 215 + exct;
        if (sart_t == SART_FINGERSTYLE || sart_t == SART_LEGATO_HP) b_gain = (b_gain * 3) >> 2;
        else if (sart_t == SART_PINCH_HARM) b_gain = (b_gain * 5) >> 2;
        int32_t sign_pol = ((sart_t == SART_PICK_ALT || sart_t == SART_STRUM_DU || sart_t == SART_TREM_DEAD) && ul_sartic_cfg[p].stroke_tog) ? -1 : 1;
        int32_t lp_k = (sart_t == SART_FINGERSTYLE || sart_t == SART_PALM_MUTE) ? 460 : (920 + exct * 10);
        uint32_t pos_a = (uint32_t)clamp((eff_pos * (int32_t)ex_a) >> 8, 2, (int32_t)(ex_a - 1u));
        int32_t prev = 0, prev2 = 0;
        for (i = 0; i < ex_a && i < WG_ECHAR_DLEN; i++) {
            int32_t nz = (int32_t)(wg_rng(&st->rng) & 0xFFFFu) - 32768;
            prev  = prev  + (((nz   - prev)  * lp_k) >> 12);
            prev2 = prev2 + (((prev - prev2) * (lp_k + 220)) >> 12);
            int32_t win = (i >= pos_a && ex_a > pos_a) ? (int32_t)(ex_a - i) : (int32_t)i;
            int32_t env_w = (win < 4) ? (win * 64) : 256;
            int32_t sh = (prev2 * env_w * sign_pol) >> 8;
            int32_t idx = (int32_t)(st->wp % WG_ECHAR_DLEN) - (int32_t)i;
            while (idx < 0) idx += (int32_t)WG_ECHAR_DLEN;
            dl_a[idx] = (int16_t)clamp(dl_a[idx] + ((sh * b_gain) >> 8), -22000, 22000);
        }
        /* Seed String B with slight pick stagger (timb-scaled) and flipped phase shimmer */
        uint32_t b_delay = (uint32_t)(48u + (uint32_t)timb * 2u); /* ~1..7 ms stagger */
        prev = 0; prev2 = 0;
        for (i = 0; i < ex_a && i < WG_ECHAR_DLEN; i++) {
            int32_t nz = (int32_t)(wg_rng(&st->rng) & 0xFFFFu) - 32768;
            prev  = prev  + (((nz   - prev)  * (lp_k + 160)) >> 12);
            prev2 = prev2 + (((prev - prev2) * (lp_k + 300)) >> 12);
            int32_t win = (i >= pos_a && ex_a > pos_a) ? (int32_t)(ex_a - i) : (int32_t)i;
            int32_t env_w = (win < 4) ? (win * 64) : 256;
            int32_t sh = (prev2 * env_w * -sign_pol) >> 8;
            int32_t idx = (int32_t)((st->wp + b_delay) % WG_ECHAR_DLEN) - (int32_t)i;
            while (idx < 0) idx += (int32_t)WG_ECHAR_DLEN;
            dl_b[idx] = (int16_t)clamp(dl_b[idx] + ((sh * (b_gain - 18)) >> 8), -22000, 22000);
        }
        st->nz_lp = st->nz_hp = 0;
        st->ex_rem = (uint32_t)(FS / 13u); /* repique countdown ~76 ms */
        st->oca_age = 0u;
        st->oca_vib_ph = 0u;
        st->oca_scoop = 0;
#if !defined(__PI32V2__)
        st->bar_f1[2] = (float)(b_delay);
#endif
        v->s[0] = 1;
        return;
    }
    if (model == WG_OCARINA) {
        int32_t exct = clamp(t->p[P_E1], 0, 127);
        int32_t vel = clamp((int32_t)v->vel, 1, 127);
        int32_t mag_c = 8 + ((exct * 10 + vel * 4) / 127);
        int32_t jit = (int32_t)(wg_rng(&st->rng) & 7u) - 3;
        int32_t sign = (vel >= 84) ? 1 : -1;
        for (i = 0; i < 3u; i++) st->ap_x[i] = st->ap_y[i] = 0;
        st->adaa_loop.x1 = 0; st->adaa_loop.F1 = 0;
        st->adaa_out.x1 = 0;  st->adaa_out.F1 = 0;
        st->lp_z = st->dc_x = st->dc_y = st->jet_lp = 0;
        for (i = 0; i < WG_BAR_MODES; i++) st->bar_s1[i] = st->bar_s2[i] = 0;
#if !defined(__PI32V2__)
        st->th_s1 = st->th_s2 = st->body_shelf = 0.0f;
        for (i = 0; i < WG_BAR_MODES; i++) st->bar_f1[i] = st->bar_f2[i] = 0.0f;
#endif
        /* Seed warm initial Helmholtz cavity energy so speech starts on sample 0 */
        int32_t seed = 650000 + exct * 3000 + vel * 2000;
        st->bar_s1[0] = ((vi ^ v->age) & 1u) ? -seed : seed;
        st->bar_s2[0] = 0;
        st->lp_z = (3800 * 3800);
        if (t->p[P_E7] > 0) {
            int32_t symp = clamp(t->p[P_E7], 0, 127);
            st->bar_s1[1] = (seed * symp) >> 9;
        }
        st->nz_lp = st->nz_hp = 0;
        st->ex_rem = 0u;
        st->oca_age = 0u;
        st->oca_vib_ph = wg_rng(&st->rng);
        st->oca_scoop = sign * clamp(mag_c + jit, 8, 22) * 256;
        v->s[0] = 1;
        return;
    }
    int32_t d_q8 = (int32_t)((1ULL << 40) / (pitch_inc(v->pitch16) ? pitch_inc(v->pitch16) : 65536u));
    uint32_t ex_len = (uint32_t)clamp(d_q8 >> 8, 24, (int32_t)(WG_DLEN - 4u));

    if (model == WG_PLK || model == WG_BAR) {
        for (i = 0; i < WG_DLEN; i++) wm->dl[vi][i] >>= 2;
    } else {
        /* Continuous models seed warm initial cycle so bow bite / flute breath speaks immediately */
        int32_t seed_amp = (model == WG_BOW) ? 14000 : 10000;
        for (i = 0; i < ex_len && i < WG_DLEN; i++) {
            int32_t ramp = (int32_t)((i * 2u * (uint32_t)seed_amp) / (ex_len ? ex_len : 1u)) - seed_amp;
            int32_t nz = ((int32_t)(wg_rng(&st->rng) & 4095u) - 2048);
            int32_t idx = (int32_t)st->wp - (int32_t)i;
            while (idx < 0) idx += (int32_t)WG_DLEN;
            wm->dl[vi][idx] = (int16_t)clamp(ramp + nz, -28000, 28000);
        }
    }
    for (i = 0; i < 3u; i++) st->ap_x[i] = st->ap_y[i] = 0;
    st->adaa_loop.x1 = 0; st->adaa_loop.F1 = 0;
    st->adaa_out.x1 = 0;  st->adaa_out.F1 = 0;
    st->lp_z = st->dc_x = st->dc_y = st->jet_lp = 0;
    for (i = 0; i < WG_BAR_MODES; i++) st->bar_s1[i] = st->bar_s2[i] = 0;
#if !defined(__PI32V2__)
    st->th_s1 = st->th_s2 = st->body_shelf = 0.0f;
    for (i = 0; i < WG_BAR_MODES; i++) st->bar_f1[i] = st->bar_f2[i] = 0.0f;
#endif

    if (model == WG_PLK)
        st->ex_rem = ex_len;
    else if (model == WG_BAR)
        st->ex_rem = (uint32_t)clamp(128 - t->p[P_E1], 16, 160);
    else if (model == WG_JET)
        st->ex_rem = (uint16_t)(2800u + (uint32_t)clamp(t->p[P_E1], 0, 127) * 16u);
    else
        st->ex_rem = 64u;
    st->nz_lp = st->nz_hp = 0;
    st->oca_age = 0u;
    st->oca_vib_ph = 0u;
    st->oca_scoop = 0;

        /* Pre-seed KS/Mallet burst right into the delay line for instant snappy transient */
    if (model == WG_PLK || model == WG_BAR || model == WG_EGTR) {
        int32_t eff_pos = ((model == WG_PLK || model == WG_EGTR) && ul_sartic_cfg[p].pick_override) ? (int32_t)ul_sartic_cfg[p].pick_pos : t->p[P_E3];
        if (sart_t == SART_PICK_ALT && (ul_sartic_cfg[p].pick_override || ul_sartic_cfg[p].oneshot) && ul_sartic_cfg[p].stroke_tog)
            eff_pos = clamp(eff_pos - 18, 4, 124);
        else if (sart_t == SART_PINCH_HARM)
            eff_pos = 18;
        else if (sart_t == SART_NAT_HARM)
            eff_pos = 64;
        uint32_t pos = (uint32_t)clamp((eff_pos * (int32_t)ex_len) >> 8, 2, (int32_t)(ex_len - 1u));
        int32_t b_gain = (model == WG_EGTR) ? (190 + ((t->p[P_E1] * 3) >> 2))
                       : (model == WG_PLK)  ? (150 + ((t->p[P_E1] * 3) >> 2))
                                            : (120 + ((t->p[P_E1] * 3) >> 2));
        if (sart_t == SART_LEGATO_HP) b_gain = (b_gain * 5) >> 3;
        else if (sart_t == SART_FINGERSTYLE) b_gain = (b_gain * 7) >> 3;
        else if (sart_t == SART_TREM_DEAD) b_gain = (b_gain * 3) >> 2;
        else if (sart_t == SART_PINCH_HARM) b_gain = (b_gain * 10) >> 3;
        int32_t sign_pol = (((sart_t == SART_PICK_ALT && (ul_sartic_cfg[p].pick_override || ul_sartic_cfg[p].oneshot)) || sart_t == SART_STRUM_DU) && ul_sartic_cfg[p].stroke_tog) ? -1 : 1;
        int32_t lp_a = (sart_t == SART_FINGERSTYLE || sart_t == SART_PALM_MUTE) ? 380 : (720 + t->p[P_E1] * 10);
        int32_t lp_b = (sart_t == SART_FINGERSTYLE || sart_t == SART_PALM_MUTE) ? 520 : (960 + t->p[P_E1] * 8);
        int32_t prev = 0, prev2 = 0;
        for (i = 0; i < ex_len && i < WG_DLEN; i++) {
            int32_t nz = (int32_t)(wg_rng(&st->rng) & 0xFFFFu) - 32768;
            /* v5.25: 2-pole LP-filtered plectrum/mallet burst (zero harsh white-noise step fizz) */
            prev  = prev  + (((nz   - prev)  * lp_a) >> 12);
            prev2 = prev2 + (((prev - prev2) * lp_b) >> 12);
            int32_t win = (i >= pos && ex_len > pos) ? (int32_t)(ex_len - i) : (int32_t)i;
            int32_t env_w = (win < 4) ? (win * 64) : 256;
            int32_t shaped = (prev2 * env_w * sign_pol) >> 8;
            if (sart_t == SART_NAT_HARM) {
                /* Bell-pure harmonic sine excitation at 2nd/3rd partial */
                int32_t ph_h = (int32_t)((i * 256u) / (ex_len ? ex_len : 1u));
                shaped = (shaped >> 2) + ((ph_h & 64) ? 5500 : -5500) / 3;
            }
            int32_t idx = (int32_t)st->wp - (int32_t)i;
            while (idx < 0) idx += (int32_t)WG_DLEN;
            wm->dl[vi][idx] = (int16_t)clamp((wm->dl[vi][idx] + ((shaped * b_gain) >> 8)), -18000, 18000);
        }
#if !defined(__PI32V2__)
        if (model == WG_BAR) {
            /* v5.25: Unit-gain damped complex-phasor init (re, im) — ZERO 1/sin(w) explosion, ZERO FS/4 screech! */
            float strk = (0.30f + 0.50f * ((float)t->p[P_E1] * (1.0f / 127.0f))) *
                         ((float)clamp((int32_t)v->vel, 16, 127) * (1.0f / 127.0f));
            for (i = 0; i < WG_BAR_MODES; i++) {
                float mw = 1.0f / (1.0f + 0.45f * (float)i);
                st->bar_f1[i] = strk * mw * (i == 0u ? 0.52f : 0.30f); /* re */
                st->bar_f2[i] = 0.0f;                                  /* im */
            }
        } else if (model == WG_EGTR) {
            for (i = 0; i < WG_BAR_MODES; i++) {
                st->bar_f1[i] = 0.0f;
                st->bar_f2[i] = 0.0f;
            }
        }
#else
        if (model == WG_BAR) {
            int32_t imp = (11000 * b_gain) >> 7;
            for (i = 0; i < 4u; i++) st->bar_s1[i] += imp >> (i > 1u ? 1u : 0u);
        }
#endif
    }
    v->s[0] = 1;
}

static inline int32_t wg_oca_tan_q20(uint32_t inc)
{
    /* g = tan(pi * inc / 2^32) in Q20, exact to <0.15 cents across the full musical range */
    uint64_t x = ((uint64_t)inc * 52707179ULL) >> 32;
    if (x > 13421772ULL) x = 13421772ULL; /* cap ~0.80 rad (~0.255 * FS) for unconditional stability */
    uint64_t x2 = (x * x) >> 24;
    uint64_t x3 = (x2 * x) >> 24;
    uint64_t x5 = (x3 * x2) >> 24;
    uint64_t tq24 = x + (x3 / 3ULL) + ((x5 * 2ULL) / 15ULL);
    int32_t g = (int32_t)(tq24 >> 4);
    return g > 16 ? g : 16;
}

static void wg_ocarina_render(track_t *t, voice_t *v, wg_vst_t *st, int32_t *out, uint32_t n, const vmod_t *m)
{
    uint32_t vi = (uint32_t)(v - t->v);
    int32_t exct = clamp(t->p[P_E1], 0, 127);
    int32_t disp = clamp(t->p[P_E2], 0, 127);
    int32_t pos_p = clamp(t->p[P_E3], 0, 127);
    int32_t bright = clamp(t->p[P_E4] + (m->cutoff >> 9), 0, 127);
    int32_t timb = clamp(t->p[P_E5] + ((m->shape >> 8) - 64), 0, 127);
    int32_t symp = clamp(t->p[P_E7], 0, 127);

    uint32_t inc_base = m->inc ? m->inc : 65536u;
    uint32_t scoop_len = (uint32_t)FE_T(1984); /* ~45 ms attack pitch inflection */
    uint32_t chiff_len = (uint32_t)FE_T(660 + exct * 7); /* ~15..35 ms tongue chiff */
    uint32_t chiff_atk = (uint32_t)FE_T(132); /* ~3 ms chiff rise */
    uint32_t vib_dly = (uint32_t)FE_T(2205);  /* ~50 ms onset before breath vibrato */
    uint32_t vib_ramp = (uint32_t)FE_T(8820); /* ~200 ms bloom to full vibrato */

    /* Breath-pressure attack scoop + slow organic breath vibrato (DISP / TIMB controlled) */
    int32_t scoop_c_q8 = 0;
    if (st->oca_age < scoop_len) {
        uint32_t rem = scoop_len - st->oca_age;
        scoop_c_q8 = (int32_t)(((int64_t)st->oca_scoop * (int64_t)rem * (int64_t)rem) /
                               ((int64_t)scoop_len * (int64_t)scoop_len));
    }
    uint32_t vib_step = (uint32_t)(((220000000ULL + (uint64_t)(vi & 3u) * 9000000ULL) * n) / (uint32_t)FS);
    st->oca_vib_ph += vib_step;
    int32_t vib_env_q15 = 0;
    if (st->oca_age > vib_dly) {
        uint32_t el = st->oca_age - vib_dly;
        vib_env_q15 = (el >= vib_ramp) ? 32767 : (int32_t)((el * 32767u) / (vib_ramp ? vib_ramp : 1u));
    }
    int32_t vib_max_q8 = disp ? ((disp * 60) + (timb * 12)) : 0;
    int32_t vib_c_q8 = (int32_t)((((int64_t)sine_i(st->oca_vib_ph) * vib_env_q15) >> 15) * vib_max_q8 >> 15);
    int32_t total_c_q8 = scoop_c_q8 + vib_c_q8;

    int32_t ratio_q24 = total_c_q8 * 38;
    uint32_t inc_mod = (uint32_t)clamp((int32_t)((int64_t)inc_base + (((int64_t)inc_base * ratio_q24) >> 24)),
                                       65536, 0x60000000);

    /* Main Helmholtz cavity coefficients (Q20) */
    int32_t g_q20 = wg_oca_tan_q20(inc_mod);
    int32_t k_q12 = clamp(660 - (bright * 3) + (timb * 2), 240, 880);
    int32_t tgt_amp = 10800 + exct * 26;
    int32_t tgt_sq = tgt_amp * tgt_amp;
    int32_t k_eff_q12;
    if (v->gate) {
        int32_t err_q12 = (int32_t)(((int64_t)(st->lp_z - tgt_sq) << 12) / (tgt_sq > 1 ? tgt_sq : 1));
        err_q12 = clamp(err_q12, -3200, 6400);
        k_eff_q12 = clamp((k_q12 * err_q12) >> 11, -560, 1800);
    } else {
        k_eff_q12 = clamp(k_q12 >> 2, 70, 260); /* natural vessel cavity ring-down */
    }
    int64_t den1 = (1LL << 20) + (((int64_t)g_q20 * (int64_t)(g_q20 + (k_eff_q12 << 8))) >> 20);
    if (den1 < (1LL << 18)) den1 = (1LL << 18);
    int32_t a1_q20 = (int32_t)((1ULL << 40) / (uint64_t)den1);

    /* Coupled second Helmholtz chamber (dual-chamber ocarina fifth 3:2 when SYMP > 0) */
    int32_t g5_q20 = 0, a5_q20 = 0;
    if (symp > 0) {
        uint32_t inc5 = inc_mod + (inc_mod >> 1);
        if (inc5 > 0x54000000u) inc5 = inc_mod - (inc_mod >> 2); /* keep well under Nyquist on extreme top notes */
        g5_q20 = wg_oca_tan_q20(inc5);
        int32_t c5s1 = st->bar_s1[1] >> 8, c5s2 = st->bar_s2[1] >> 8;
        int32_t e5_sq = c5s1 * c5s1 + c5s2 * c5s2;
        int32_t tgt5_amp = (tgt_amp * symp) >> 9; /* ~0..25% of main chamber */
        int32_t tgt5_sq = tgt5_amp * tgt5_amp + 1;
        int32_t k5_eff_q12;
        if (v->gate) {
            int32_t err5 = (int32_t)(((int64_t)(e5_sq - tgt5_sq) << 12) / tgt5_sq);
            err5 = clamp(err5, -3200, 6400);
            k5_eff_q12 = clamp((240 * err5) >> 11, -360, 1200);
        } else {
            k5_eff_q12 = 160;
        }
        int64_t den5 = (1LL << 20) + (((int64_t)g5_q20 * (int64_t)(g5_q20 + (k5_eff_q12 << 8))) >> 20);
        if (den5 < (1LL << 18)) den5 = (1LL << 18);
        a5_q20 = (int32_t)((1ULL << 40) / (uint64_t)den5);
    }

    /* Labium breath-turbulence bandpass filter coefficients (Q20), shaped by POS & note pitch */
    int32_t g_nz_q20 = clamp((g_q20 * (5 + (pos_p >> 4))) >> 1, 32000, 340000);
    int32_t k_nz_q20 = (2600 << 8);
    int64_t den_nz = (1LL << 20) + (((int64_t)g_nz_q20 * (int64_t)(g_nz_q20 + k_nz_q20)) >> 20);
    int32_t a_nz_q20 = (int32_t)((1ULL << 40) / (uint64_t)den_nz);

    /* Cavity harmonic lowpass corner (~2.6x f0, brighter with DAMP/TIMB) */
    int32_t harm_lp_q14 = clamp((g_q20 >> 5) + 1400 + (bright * 24) + (timb * 18), 1800, 13200);

    int32_t s1 = st->bar_s1[0], s2 = st->bar_s2[0];
    int32_t c5_1 = st->bar_s1[1], c5_2 = st->bar_s2[1];
    int32_t nz_1 = st->bar_s1[2], nz_2 = st->bar_s2[2];
    int32_t edge_drive = 7600 + exct * 24 + timb * 96;
    int32_t even_mix = (pos_p * 28) / 127; /* subtle 2nd-harmonic fipple asymmetry */
    int32_t harm_mix = 2200 + timb * 62;
    /* v5.38 Fletcher & Rossing / Verge (1994): ceramic ocarina sustain air/tone ~ -28..-32 dB */
    int32_t nz_sustain_g = 90 + exct + timb;
    int32_t out_gain = 10400 + exct * 6 - (symp * 6); /* calibrated cleanly to [0.12, 0.25] RMS */
    uint32_t i;

    for (i = 0; i < n; i++) {
        uint32_t age = st->oca_age++;
        int32_t chiff_env = 0;
        if (age < chiff_len) {
            if (age < chiff_atk) {
                chiff_env = (int32_t)((age * 4096u) / (chiff_atk ? chiff_atk : 1u));
            } else {
                uint32_t rem = chiff_len - age;
                uint32_t span = chiff_len - chiff_atk;
                chiff_env = (int32_t)(((uint64_t)rem * rem * 4096ULL) / ((uint64_t)span * span + 1ULL));
            }
        }

        /* Filtered turbulent air jet noise at the labium */
        int32_t nz_w = (int32_t)(wg_rng(&st->rng) & 0xFFFFu) - 32768;
        int32_t nz_v3 = (nz_w >> 1) - nz_2;
        int32_t nz_v1 = (int32_t)(((int64_t)(nz_1 + (int32_t)(((int64_t)g_nz_q20 * nz_v3) >> 20)) * a_nz_q20) >> 20);
        int32_t nz_v2 = nz_2 + (int32_t)(((int64_t)g_nz_q20 * nz_v1) >> 20);
        nz_1 = clamp(2 * nz_v1 - nz_1, -32000, 32000);
        nz_2 = clamp(2 * nz_v2 - nz_2, -32000, 32000);
        int32_t nz_bp = nz_v1;

        /* Primary Helmholtz resonator cavity (Q22 internal state) */
        int32_t flow_abs = (s1 < 0 ? -s1 : s1) >> 10;
        int32_t nz_mod = (nz_bp * (2048 + (flow_abs >> 2))) >> 11;
        /* v5.38: remove raw white noise nz_w>>2 from chiff impulse (eliminates DC thump & harsh onset blast) */
        int32_t chiff_imp = (nz_bp * chiff_env) >> 13;
        int32_t u_cav = v->gate
            ? ((nz_mod * (24 + (timb >> 2))) + (chiff_imp * (36 + (exct >> 1))))
            : (nz_mod * 6);
        int64_t v3 = (int64_t)u_cav - (int64_t)s2;
        int64_t num = (int64_t)s1 + (((int64_t)g_q20 * v3) >> 20);
        int32_t v1 = (int32_t)((num * (int64_t)a1_q20) >> 20);
        int32_t v2 = s2 + (int32_t)(((int64_t)g_q20 * (int64_t)v1) >> 20);
        s1 = clamp(2 * v1 - s1, -16000000, 16000000);
        s2 = clamp(2 * v2 - s2, -16000000, 16000000);

        /* Smooth cavity energy tracking for limit-cycle stabilization */
        int32_t v1s = v1 >> 8;
        int32_t v2s = v2 >> 8;
        int32_t esq = v1s * v1s + v2s * v2s;
        st->lp_z += (esq - st->lp_z) >> 4;

        /* Pure nonlinear edge-tone harmonics (x - tanh(x) gives odd 3rd/5th without linear fundamental!) */
        int32_t drv_in = clamp((v1s * edge_drive) >> 13, -30000, 30000);
        int32_t odd_edge = drv_in - softclip_adaa1(drv_in, &st->adaa_loop);
        int32_t even_edge = (((v1s * v1s) >> 15) * even_mix) >> 5;
        int32_t edge_raw = (odd_edge << 1) + even_edge;
        st->jet_lp += ((edge_raw - st->jet_lp) * harm_lp_q14) >> 14;

        /* Pure Helmholtz fundamental pressure + cavity-filtered edge-tone + gentle breath/chiff air */
        int32_t air = (v->gate ? ((nz_mod * nz_sustain_g) >> 12) : ((nz_mod * 24) >> 12)) +
                      ((chiff_imp * (48 + (exct >> 1))) >> 9);
        int32_t sig = v2s + ((st->jet_lp * harm_mix) >> 14) + air;

        /* Coupled second chamber (harmonic fifth resonance when SYMP > 0, driven by breath + edge-tone) */
        if (symp > 0) {
            int32_t drv5 = ((nz_bp >> 2) + (st->jet_lp >> 3)) << 4;
            int64_t v3_5 = (int64_t)drv5 - (int64_t)c5_2;
            int64_t num5 = (int64_t)c5_1 + (((int64_t)g5_q20 * v3_5) >> 20);
            int32_t v1_5 = (int32_t)((num5 * (int64_t)a5_q20) >> 20);
            int32_t v2_5 = c5_2 + (int32_t)(((int64_t)g5_q20 * (int64_t)v1_5) >> 20);
            c5_1 = clamp(2 * v1_5 - c5_1, -16000000, 16000000);
            c5_2 = clamp(2 * v2_5 - c5_2, -16000000, 16000000);
            sig += (v2_5 >> 8);
        }

        /* DC blocker + calibrated linear-headroom output via soft_knee */
        int32_t dc = sig - st->dc_x + ((st->dc_y * 16300) >> 14);
        st->dc_x = sig;
        st->dc_y = clamp(dc, -32000, 32000);

        int32_t dry = (int32_t)(((int64_t)st->dc_y * out_gain) >> 13);
        out[i] += voice_amp(soft_knee(dry, 16500), m, i);
    }

    st->bar_s1[0] = s1; st->bar_s2[0] = s2;
    st->bar_s1[1] = c5_1; st->bar_s2[1] = c5_2;
    st->bar_s1[2] = nz_1; st->bar_s2[2] = nz_2;
}

static void wg_echar_render(track_t *t, voice_t *v, wg_mem_t *wm, wg_vst_t *st, int32_t *out, uint32_t n, const vmod_t *m)
{
    uint32_t p = (uint32_t)(t - trk);
    uint32_t vi = (uint32_t)(v - t->v);
    int16_t *dl_a = &wm->dl[vi][0];
    int16_t *dl_b = &wm->dl[vi][WG_ECHAR_DLEN];

    int32_t exct   = clamp(t->p[P_E1], 0, 127);
    int32_t stage  = clamp(t->p[P_E2], 0, 127); /* 0..25 Piezo, 26..51 Hollow P90, 52..76 Solid SC, 77..102 Mini-HB, 103..127 Active+Sustainiac */
    int32_t pos_p  = clamp(t->p[P_E3], 0, 127); /* 0 Bridge .. 64 Dual Quack .. 127 Neck */
    int32_t mat_p  = clamp(t->p[P_E4] + ((m->cutoff >> 8) - 64) / 2, 0, 127); /* Nylon -> Bronze -> Steel */
    int32_t timb   = clamp(((m->shape >> 8) + t->p[P_E5]) >> 1, 0, 127); /* Unison detune -> Re-entrant octave */
    int32_t body_p = clamp(t->p[P_E6], 0, 127); /* Charango body <-> 1x12 <-> 4x12 cab */
    int32_t symp   = clamp(t->p[P_E7], 0, 127); /* Sympathetic / Sustainiac bloom */

    ul_sartic_ensure_init(p);
    uint8_t sart_t = ul_sartic_effective_tech(p, (uint32_t)clamp(t->mw, 0, 127), (uint32_t)clamp(t->at, 0, 127));
    float sart_d01 = (float)ul_sartic_cfg[p].depth * (1.0f / 127.0f);

    uint32_t inc = m->inc ? m->inc : 65536u;
    if (sart_t == SART_PINCH_HARM) inc = (inc < 0x3FFFFFFFu) ? (inc * 3u) : inc;
    else if (sart_t == SART_NAT_HARM) inc = (inc < 0x7FFFFFFFu) ? (inc * 2u) : inc;
    else if (sart_t == SART_SLIDE_GLISS && wg_slide_c[p][vi] < 0) {
        float ratio = fm_exp2f((float)wg_slide_c[p][vi] * (1.0f / 1200.0f) * sart_d01);
        inc = (uint32_t)((float)inc * ratio);
        wg_slide_c[p][vi] = (int16_t)(wg_slide_c[p][vi] + 8);
        if (wg_slide_c[p][vi] > 0) wg_slide_c[p][vi] = 0;
    }

    float f0_hz = ((float)inc * (1.0f / 4294967296.0f)) * (float)FS;
    if (f0_hz < 92.6f) f0_hz = 92.6f;
    float d_a_f = (float)FS / f0_hz;
    if (d_a_f < 10.0f) d_a_f = 10.0f;
    if (d_a_f > (float)(WG_ECHAR_DLEN - 6u)) d_a_f = (float)(WG_ECHAR_DLEN - 6u);

    /* Course B: micro-detuned unison (timb < 85) OR re-entrant octave pair (timb >= 85) */
    float d_b_f;
    if (timb >= 85) {
        /* Standard charango 3rd course E5/E4 plays octave down; low ronroco plays octave up */
        d_b_f = (f0_hz < 320.0f) ? (d_a_f * 0.5f) : (d_a_f * 2.0f);
    } else {
        float cents = 1.5f + ((float)timb * (6.0f / 84.0f));
        d_b_f = d_a_f * fm_exp2f(-cents * (1.0f / 1200.0f));
    }
    if (d_b_f < 10.0f) d_b_f = 10.0f;
    if (d_b_f > (float)(WG_ECHAR_DLEN - 6u)) d_b_f = (float)(WG_ECHAR_DLEN - 6u);

    float mat01   = (float)mat_p * (1.0f / 127.0f);
    float stage01 = (float)stage * (1.0f / 127.0f);
    float pos01   = (float)pos_p * (1.0f / 127.0f);
    float body01  = (float)body_p * (1.0f / 127.0f);
    float symp01  = (float)symp * (1.0f / 127.0f);
    float mw01    = (float)clamp(t->mw, 0, 127) * (1.0f / 127.0f);

    /* String material damping & loop feedback (Nylon -> Bronze -> Nickel-Steel) */
    float lp_g = 0.24f + 0.58f * mat01;
    if (sart_t == SART_PALM_MUTE) lp_g *= (1.0f - 0.58f * sart_d01);
    else if (sart_t == SART_FINGERSTYLE) lp_g *= (1.0f - 0.28f * sart_d01);
    if (lp_g < 0.12f) lp_g = 0.12f;
    if (lp_g > 0.94f) lp_g = 0.94f;

    float fb = 0.9865f + 0.0105f * (0.45f * mat01 + 0.55f * stage01);
    if (sart_t == SART_PALM_MUTE) fb -= 0.060f * sart_d01;
    else if (!v->gate) fb -= 0.018f;
    if (fb > 0.9978f) fb = 0.9978f;
    if (fb < 0.88f) fb = 0.88f;

    /* Electrification stage classification */
    int is_piezo    = (stage < 26);
    int is_p90      = (stage >= 26 && stage < 52);
    int is_solid_sc = (stage >= 52 && stage < 77);
    int is_minihb   = (stage >= 77 && stage < 103);
    int is_sustain  = (stage >= 103);

    /* Magnetic pickup comb aperture & RLC resonant frequency */
    float ap_d = is_minihb ? 12.0f : (is_solid_sc ? 6.0f : (is_p90 ? 8.5f : 2.0f));
    float rlc_f = is_minihb ? 0.34f : (is_solid_sc ? 0.54f : (is_p90 ? 0.46f : 0.62f));
    float rlc_q = is_piezo ? 0.42f : (is_minihb ? 0.52f : 0.68f);
    float drv_amt = is_piezo ? (0.04f + 0.18f * stage01)
                  : is_p90   ? (0.12f + 0.45f * (stage01 - 0.20f))
                  : is_solid_sc ? (0.18f + 0.55f * (stage01 - 0.40f))
                  : is_minihb   ? (0.40f + 1.35f * (stage01 - 0.60f))
                                : (0.75f + 1.60f * (stage01 - 0.80f));
    if (drv_amt < 0.05f) drv_amt = 0.05f;
    float pu_wet = is_piezo ? (stage01 * 1.4f) : 1.0f;
    if (pu_wet > 1.0f) pu_wet = 1.0f;
    float sust_drv = (is_sustain && v->gate) ? (0.0085f + 0.018f * (0.5f * symp01 + 0.5f * mw01)) : 0.0f;
    int do_repique = ((exct >= 96 || sart_t == SART_TREM_DEAD || sart_t == SART_RASGUEO) && v->gate);
    uint32_t rep_period = (uint32_t)(FS / (11u + (uint32_t)(exct >> 4))); /* ~11..18 Hz Andean repique */
    if (rep_period < 1600u) rep_period = 1600u;

    /* Dispersion allpass coeff (negative = realistic stiff-string HF speedup, higher for electric steel) */
    int32_t ap_a_q14 = -(int32_t)(mat01 * (is_piezo ? 1200.0f : 3200.0f));
    /* Compensate 1-pole loop damping phase delay (~(1-g)/g samples) so high notes stay dead-on pitch */
    float lp_pd = (lp_g > 0.05f) ? ((1.0f - lp_g) / lp_g) : 0.0f;
    if (d_a_f > 10.0f + lp_pd) d_a_f -= lp_pd;
    if (d_b_f > 10.0f + lp_pd) d_b_f -= lp_pd;
    uint32_t wp = st->wp % WG_ECHAR_DLEN;
    uint32_t i;

    for (i = 0; i < n; i++) {
        /* Continuous Andean Repique / Tremolo re-excitation (down/up polarity flip) */
        int32_t rep_imp_a = 0, rep_imp_b = 0;
        if (do_repique) {
            if (st->ex_rem == 0u) {
                st->ex_rem = rep_period;
                st->oca_vib_ph ^= 1u;
                int32_t r_amp = 4200 + exct * 28;
                int32_t pol = (st->oca_vib_ph & 1u) ? -1 : 1;
                rep_imp_a = r_amp * pol;
                rep_imp_b = (r_amp * 8 / 10) * (-pol);
            } else {
                st->ex_rem--;
            }
        }

#if !defined(__PI32V2__)
        /* Read String A & B fractional taps (linear interpolation inside 480-sample circular buffers) */
        float ra = (float)wp - d_a_f;
        while (ra < 0.0f) ra += (float)WG_ECHAR_DLEN;
        uint32_t ia0 = (uint32_t)ra % WG_ECHAR_DLEN;
        uint32_t ia1 = (ia0 + 1u) % WG_ECHAR_DLEN;
        float fa = ra - (float)((uint32_t)ra);
        float ya = (float)dl_a[ia0] * (1.0f - fa) + (float)dl_a[ia1] * fa;

        float rb = (float)wp - d_b_f;
        while (rb < 0.0f) rb += (float)WG_ECHAR_DLEN;
        uint32_t ib0 = (uint32_t)rb % WG_ECHAR_DLEN;
        uint32_t ib1 = (ib0 + 1u) % WG_ECHAR_DLEN;
        float fb_t = rb - (float)((uint32_t)rb);
        float yb = (float)dl_b[ib0] * (1.0f - fb_t) + (float)dl_b[ib1] * fb_t;

        /* One-pole material damping */
        st->bar_f1[0] += lp_g * (ya - st->bar_f1[0]);
        st->bar_f1[1] += lp_g * (yb - st->bar_f1[1]);
        float la = st->bar_f1[0];
        float lb = st->bar_f1[1];

        /* Subtle 1-stage dispersion allpass on String A (steel stiffness) */
        if (ap_a_q14 != 0) {
            float a = (float)ap_a_q14 * (1.0f / 16384.0f);
            float xq = la;
            float yq = a * (xq - (float)st->ap_y[0]) + (float)st->ap_x[0];
            st->ap_x[0] = clamp((int32_t)xq, -28000, 28000);
            st->ap_y[0] = clamp((int32_t)yq, -28000, 28000);
            la = yq;
        }

        /* Sustainiac / E-Bow continuous electromagnetic driver (Stage 4) */
        float sust_in = 0.0f;
        if (sust_drv > 0.0f) {
            float src = (la + lb) * (0.5f / 16384.0f);
            /* Gentle harmonic bloom mixing fundamental + rectified octave content */
            st->th_s1 += 0.14f * (src - st->th_s1);
            float harm = st->th_s1 + symp01 * 0.45f * (st->th_s1 * st->th_s1 - 0.12f);
            st->th_s2 += 0.008f * ((src < 0.0f ? -src : src) - st->th_s2);
            float agc = 1.0f / (1.0f + 3.2f * st->th_s2);
            sust_in = harm * agc * sust_drv * 32768.0f;
        }

        /* Write back to dual-course waveguides */
        float wa = la * fb + (float)rep_imp_a + sust_in;
        float wb = lb * fb + (float)rep_imp_b + sust_in * 0.85f;
        /* Soft course coupling across shared bridge */
        float bridge_cpl = (la + lb) * 0.0035f;
        wa += (lb - la) * 0.0025f + bridge_cpl * 0.0f;
        wb += (la - lb) * 0.0025f;
        dl_a[wp] = (int16_t)clamp((int32_t)wa, -28000, 28000);
        dl_b[wp] = (int16_t)clamp((int32_t)wb, -28000, 28000);

        /* Pickup sensing: dual-course blend + position comb tap + RLC peak */
        float raw_sum = (ya * 0.56f + yb * 0.48f) * (1.0f / 20000.0f);
        float tap_off = (float)((uint32_t)(2.0f + pos01 * (d_a_f * 0.42f)) % (WG_ECHAR_DLEN - 16u));
        float r_pu = (float)wp - tap_off;
        while (r_pu < 0.0f) r_pu += (float)WG_ECHAR_DLEN;
        uint32_t ipu = (uint32_t)r_pu % WG_ECHAR_DLEN;
        uint32_t ipu2 = ((uint32_t)(r_pu + ap_d)) % WG_ECHAR_DLEN;
        float comb_mag = (float)(dl_a[ipu] - (int32_t)((float)dl_a[ipu2] * 0.55f)) * (1.0f / 20000.0f);
        /* Strat/Tele dual-pickup notch "quack" around POS=64 */
        if (is_solid_sc && pos01 > 0.30f && pos01 < 0.70f) {
            uint32_t iquack = ((uint32_t)(r_pu + d_a_f * 0.22f)) % WG_ECHAR_DLEN;
            comb_mag = 0.65f * comb_mag + 0.35f * (float)dl_a[iquack] * (1.0f / 20000.0f);
        }
        float pu_sig = raw_sum * (1.0f - pu_wet * 0.55f) + comb_mag * (pu_wet * 0.78f);

        /* RLC pickup coil peak (2-state SVF) */
        float sv_v = pu_sig - st->bar_f1[4];
        st->bar_f1[3] += rlc_f * (sv_v - rlc_q * st->bar_f1[3]);
        st->bar_f1[4] += rlc_f * st->bar_f1[3];
        pu_sig = pu_sig * 0.72f + st->bar_f1[3] * (0.48f * pu_wet + 0.14f);

        /* Dual-stage ADAA1 Amp + Sag + Tone-Stack + 4-pole Cabinet */
        float gx = pu_sig;
        float hpf_k = 0.012f + 0.018f * stage01 * stage01;
        st->bar_f1[5] += hpf_k * (gx - st->bar_f1[5]);
        gx -= st->bar_f1[5];

        float drv1 = 0.85f + 11.5f * drv_amt * drv_amt;
        float drv2 = 0.75f + 5.2f * drv_amt;
        float s1 = fm_tanh_adaa1(gx * drv1 + 0.08f * drv_amt, &st->bar_f2[4], &st->bar_f2[5]);
        st->bar_f1[6] += 0.36f * (s1 - st->bar_f1[6]);
        float sag_a = s1 < 0.0f ? -s1 : s1;
        st->bar_f1[7] += 0.008f * (sag_a - st->bar_f1[7]);
        float sag_g = 1.0f / (1.0f + 0.28f * drv_amt * st->bar_f1[7]);
        float s2 = fm_tanh_adaa1(st->bar_f1[6] * drv2 * sag_g - 0.04f * drv_amt, &st->bar_f2[6], &st->bar_f2[7]);

        float cab_k = 0.36f + 0.22f * (1.0f - body01 * 0.52f) + 0.08f * mat01;
        if (cab_k > 0.62f) cab_k = 0.62f;
        st->bar_f2[0] += cab_k * (s2 - st->bar_f2[0]);
        st->bar_f2[1] += cab_k * (st->bar_f2[0] - st->bar_f2[1]);
        st->bar_f2[2] += cab_k * (st->bar_f2[1] - st->bar_f2[2]);
        st->bar_f2[3] += cab_k * (st->bar_f2[2] - st->bar_f2[3]);

        /* Blend direct piezo/acoustic vs amped cabinet cleanly */
        float amp_wet = is_piezo ? (0.18f + 0.55f * body01) : (0.55f + 0.45f * body01);
        float y = raw_sum * (1.0f - amp_wet * 0.72f) + st->bar_f2[3] * amp_wet;
        /* DC block */
        float dc = y - st->body_shelf;
        st->body_shelf += 0.005f * dc;
        float norm = (0.85f / (1.0f + 0.42f * drv_amt)) * (0.95f + 0.25f * (1.0f - body01));
        int32_t yi = clamp((int32_t)(dc * norm * 64000.0f), -28000, 28000);
        out[i] += voice_amp(softclip_adaa1(yi, &st->adaa_out), m, i);
#else
        /* Lightweight integer dual-course fallback for __PI32V2__ MCU */
        uint32_t ra = (wp + WG_ECHAR_DLEN - (uint32_t)d_a_f) % WG_ECHAR_DLEN;
        uint32_t rb = (wp + WG_ECHAR_DLEN - (uint32_t)d_b_f) % WG_ECHAR_DLEN;
        int32_t ya = dl_a[ra], yb = dl_b[rb];
        st->bar_s1[0] += ((ya - st->bar_s1[0]) * 10000) >> 14;
        st->bar_s1[1] += ((yb - st->bar_s1[1]) * 10000) >> 14;
        dl_a[wp] = (int16_t)clamp(((st->bar_s1[0] * 16200) >> 14) + rep_imp_a, -28000, 28000);
        dl_b[wp] = (int16_t)clamp(((st->bar_s1[1] * 16200) >> 14) + rep_imp_b, -28000, 28000);
        int32_t y = (ya + yb) >> 1;
        out[i] += voice_amp(soft_knee(y, 18000), m, i);
#endif
        wp = (wp + 1u) % WG_ECHAR_DLEN;
    }
    st->wp = wp;
    st->oca_age += n;
}

static void wg_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    uint32_t p = (uint32_t)(t - trk);
    wg_mem_t *wm = (wg_mem_t *)ENG_MEM(p);
    uint32_t vi = (uint32_t)(v - t->v);
    if (vi >= WG_POLY) return;
    wg_vst_t *st = &wm->vst[vi];
    int16_t *dl = wm->dl[vi];

    int model = clamp(t->p[P_E0], 0, WG_MOD_N - 1);
    if (model == WG_ECHAR) {
        wg_echar_render(t, v, wm, st, out, n, m);
        return;
    }
    if (model == WG_OCARINA) {
        wg_ocarina_render(t, v, st, out, n, m);
        return;
    }
    int32_t exct = clamp(t->p[P_E1], 0, 127);
    int32_t disp = clamp(t->p[P_E2], 0, 127);
    int32_t pos_p = clamp(t->p[P_E3], 0, 127);
    int32_t damp_p = clamp((t->p[P_E4] + ((m->cutoff >> 8) - 64) / 2), 0, 127);
    int32_t timb = clamp(((m->shape >> 8) + t->p[P_E5]) >> 1, 0, 127);
    int32_t symp = clamp(t->p[P_E7], 0, 127);
    ul_sartic_ensure_init(p);
    uint8_t sart_t = ((model == WG_PLK || model == WG_EGTR) ? ul_sartic_effective_tech(p, (uint32_t)clamp(t->mw, 0, 127), (uint32_t)clamp(t->at, 0, 127)) : 255u);
    float sart_d01 = (float)ul_sartic_cfg[p].depth * (1.0f / 127.0f);

    /* Exact fractional delay in Q8 from vmod pitch phase increment */
    uint32_t inc = m->inc ? m->inc : 65536u;
    if (sart_t == SART_PINCH_HARM)
        inc = (inc < 0x3FFFFFFFu) ? (inc * 3u) : inc; /* squealing 3rd harmonic node */
    else if (sart_t == SART_NAT_HARM)
        inc = (inc < 0x7FFFFFFFu) ? (inc * 2u) : inc; /* pure 12th-fret octave harmonic */
    else if (sart_t == SART_SLIDE_GLISS && wg_slide_c[p][vi] < 0) {
        /* Smooth slide glide upward into target note over ~120 ms */
        float ratio = fm_exp2f((float)wg_slide_c[p][vi] * (1.0f / 1200.0f) * sart_d01);
        inc = (uint32_t)((float)inc * ratio);
        wg_slide_c[p][vi] = (int16_t)(wg_slide_c[p][vi] + 8);
        if (wg_slide_c[p][vi] > 0) wg_slide_c[p][vi] = 0;
    }
    uint32_t d_q8 = (uint32_t)clamp((int32_t)((1ULL << 40) / inc), 10u << 8, (WG_DLEN - 4u) << 8);
    if (model == WG_JET) d_q8 = clamp(d_q8 >> 1, 8u << 8, (WG_DLEN - 4u) << 8); /* open-closed/octave bore balance */

    /* 3-stage allpass dispersion (Q14) for stiff PLUCK+/STRBOW, 1-stage for AIRJET/BARBEL */
    int use_ap3 = (model == WG_PLK || model == WG_BOW) && (disp > 0);
    int32_t ap_a = use_ap3 ? ((disp * 5734) / 127) : ((disp * 11000) / 127);
    if (use_ap3) {
        uint32_t ap3_dc_q8 = (uint32_t)((3 * ((16384 + ap_a) << 8)) / (16384 - ap_a));
        if (d_q8 > ap3_dc_q8 + (8u << 8))
            d_q8 -= ap3_dc_q8;
    }
    /* Register loudness/body compensation (v5.24): keeps >C4 plucked strings rich & balanced */
    float f0_hz = ((float)inc * (1.0f / 4294967296.0f)) * (float)FS;
    float reg_up = (f0_hz > 261.63f) ? ((f0_hz - 261.63f) * (1.0f / 780.0f)) : 0.0f;
    if (reg_up > 1.0f) reg_up = 1.0f;
    float reg_gain = 1.0f + ((model == WG_PLK) ? (0.62f * reg_up) : (0.18f * reg_up));
    /* Activate TIMB in WG_PLK: brightens loop damping & shapes comb pluck position */
    int32_t plk_timb_boost = (model == WG_PLK) ? ((timb - 48) * 32) : 0;
    int32_t reg_lp_boost = (model == WG_PLK) ? (int32_t)(reg_up * 3400.0f) : 0;
    /* One-pole loop lowpass: higher damp_p = brighter sustain */
    int32_t lp_g = 3600 + ((damp_p * 12000) / 127) + plk_timb_boost + reg_lp_boost;
    if (sart_t == SART_PALM_MUTE) lp_g = (int32_t)((float)lp_g * (1.0f - 0.58f * sart_d01));
    else if (sart_t == SART_FINGERSTYLE) lp_g = (int32_t)((float)lp_g * (1.0f - 0.30f * sart_d01));
    else if (sart_t == SART_TREM_DEAD) lp_g = (int32_t)((float)lp_g * (1.0f - 0.65f * sart_d01));
    else if (sart_t == SART_NAT_HARM) lp_g = (int32_t)((float)lp_g * 0.72f);
    if (lp_g < 1800) lp_g = 1800;
    if (lp_g > 16100) lp_g = 16100;
    /* Feedback decay: continuous models high while gate down; release attenuates cleanly */
    int32_t fb_q14 = (model == WG_BOW || model == WG_JET)
        ? (v->gate ? 16260 : 15600)
        : (model == WG_EGTR)
            ? (16290 + (timb * 82) / 127 - (v->gate ? 0 : 380))
            : (16180 + (symp * 180) / 127 + (int32_t)(reg_up * 70.0f));
    if (sart_t == SART_PALM_MUTE) fb_q14 -= (int32_t)(950.0f * sart_d01);
    else if (sart_t == SART_TREM_DEAD) fb_q14 -= (int32_t)(1900.0f * sart_d01);
    else if (sart_t == SART_PINCH_HARM || sart_t == SART_NAT_HARM) fb_q14 += 36;
    if (fb_q14 < 12000) fb_q14 = 12000;
    if (fb_q14 > 16372) fb_q14 = 16372;

    /* Bar/Bell modal ratios (unit-gain damped complex-phasor bank; mute modes >= 0.40 * FS) */
#if !defined(__PI32V2__)
    static const float MAR_RF[8] = { 1.000f, 2.756f, 5.404f, 8.933f, 13.34f, 18.60f, 24.70f, 31.60f };
    static const float BEL_RF[8] = { 1.000f, 2.000f, 2.756f, 3.850f,  4.070f,  5.404f,  6.780f,  8.150f };
    float bar_rc[WG_BAR_MODES], bar_rs[WG_BAR_MODES], bar_mg[WG_BAR_MODES];
    float timb01 = (float)timb * (1.0f / 127.0f);
    float damp01 = (float)damp_p * (1.0f / 127.0f);
    float inv_fs = 1.0f / (float)FS;
    uint32_t k, i;
    for (k = 0u; k < WG_BAR_MODES; k++) {
        float ratio = MAR_RF[k] * (1.0f - timb01) + BEL_RF[k] * timb01;
        float fc = f0_hz * ratio;
        if (fc >= (float)FS * 0.40f) {
            bar_rc[k] = 0.0f; bar_rs[k] = 0.0f; bar_mg[k] = 0.0f;
            continue;
        }
        float bw = (1.2f + 9.0f * (1.0f - damp01)) * (1.0f + 0.55f * (float)k);
        float r = fm_expf(-FM_PI * bw * inv_fs);
        float w = FM_TWO_PI * fc * inv_fs;
        bar_rc[k] = r * fm_cosf(w);
        bar_rs[k] = r * fm_sinf(w);
        float hf_t = fc / ((float)FS * 0.40f);
        float taper = (hf_t > 0.65f) ? (1.0f - (hf_t - 0.65f) / 0.35f) : 1.0f;
        bar_mg[k] = (k == 0u ? 0.58f : (k < 4u ? 0.28f : 0.14f)) * taper;
    }
#else
    static const uint16_t MAR_R[4] = { 256u, 706u, 1383u, 2286u }; /* 1.0, 2.756, 5.40, 8.93 Q8 */
    static const uint16_t BEL_R[4] = { 256u, 512u, 624u,  986u  }; /* 1.0, 2.0, 2.44, 3.85 Q8 */
    int32_t bar_g[WG_BAR_MODES], bar_q;
    uint32_t k, i;
    bar_q = 16320 - ((127 - damp_p) * 180) / 127;
    for (k = 0; k < WG_BAR_MODES; k++) {
        uint32_t ratio = ((uint32_t)MAR_R[k] * (127u - (uint32_t)timb) + (uint32_t)BEL_R[k] * (uint32_t)timb) / 127u;
        uint32_t mf = ((uint64_t)inc * ratio) >> 24;
        int32_t f = clamp((int32_t)((mf * 6u) >> 2), 16, 11800);
        bar_g[k] = f;
    }
#endif

    uint32_t bridge_tap_q8 = (uint32_t)clamp((int32_t)((d_q8 * (uint32_t)(16 + pos_p)) >> 8), 2 << 8, ((int32_t)WG_DLEN - 4) << 8);
    /* WG_JET: pitch-tracked bandpass (~1.8x-2.8x f0) & 2-stage TIMB-scaled breath; WG_BOW: soft rosin LP */
    int32_t jet_hp_g = clamp((int32_t)((inc >> 15) + (inc >> 17)), 96, 7800);
    int32_t jet_lp_g = clamp((int32_t)(((inc >> 14) * (8 + (timb >> 5))) >> 3), 180, 11800);
    int32_t jet_t_curve = 6 + ((timb * timb) >> 7) + (timb >> 3);
    int32_t jet_nz_g = ((40 + exct) * jet_t_curve) >> 5;
    int32_t body_p = clamp(t->p[P_E6], 0, 127);
    int is_yb_bow = (model == WG_BOW && body_p >= 108 && symp >= 96);
    /* v5.38 Schelleng (JASA 1973): realistic bow rosin LP ceiling (1.1-2.1 kHz, HNR >= +22 dB) */
    int32_t bow_lp_g = is_yb_bow ? 1850 : clamp(1200 + timb * 12 + exct * 4, 1100, 2200);
    uint32_t wp = st->wp;

    for (i = 0; i < n; i++) {
        /* Read main fractional delay tap with 2nd-order Thiran allpass (or 4-pt Hermite on PI32V2) */
        uint32_t rd_i = (d_q8 >> 8);
        uint32_t frac = d_q8 & 255u;
#if !defined(__PI32V2__)
        int32_t y_dl;
        if (rd_i >= 4u) {
            float df = 2.0f + (float)frac * (1.0f / 256.0f);
            float a1 = -2.0f * (df - 2.0f) / (df + 1.0f);
            float a2 = (df - 1.0f) * (df - 2.0f) / ((df + 1.0f) * (df + 2.0f));
            uint32_t p_th = (wp + WG_DLEN - (rd_i - 2u)) % WG_DLEN;
            float x_f = (float)dl[p_th];
            float y_f = a2 * x_f + st->th_s1;
            st->th_s1 = a1 * x_f - a1 * y_f + st->th_s2;
            st->th_s2 = x_f - a2 * y_f;
            if (!(st->th_s1 >= -1e7f && st->th_s1 <= 1e7f))
                st->th_s1 = st->th_s2 = 0.0f;
            y_dl = clamp((int32_t)y_f, -32767, 32767);
        } else {
            uint32_t p1 = (wp + WG_DLEN - rd_i) % WG_DLEN;
            uint32_t p0 = (p1 + 1u) % WG_DLEN;
            uint32_t p2 = (p1 + WG_DLEN - 1u) % WG_DLEN;
            uint32_t p3 = (p2 + WG_DLEN - 1u) % WG_DLEN;
            y_dl = hermite4_q15((int32_t)(frac << 7), dl[p0], dl[p1], dl[p2], dl[p3]);
        }
#else
        uint32_t p1 = (wp + WG_DLEN - rd_i) % WG_DLEN;
        uint32_t p0 = (p1 + 1u) % WG_DLEN;
        uint32_t p2 = (p1 + WG_DLEN - 1u) % WG_DLEN;
        uint32_t p3 = (p2 + WG_DLEN - 1u) % WG_DLEN;
        int32_t y_dl = hermite4_q15((int32_t)(frac << 7), dl[p0], dl[p1], dl[p2], dl[p3]);
#endif

        /* Pickup comb tap at bridge position with 4-point Hermite interpolation */
        uint32_t bt_i = bridge_tap_q8 >> 8;
        uint32_t bt_f = bridge_tap_q8 & 255u;
        uint32_t bp1 = (wp + WG_DLEN - bt_i) % WG_DLEN;
        uint32_t bp0 = (bp1 + 1u) % WG_DLEN;
        uint32_t bp2 = (bp1 + WG_DLEN - 1u) % WG_DLEN;
        uint32_t bp3 = (bp2 + WG_DLEN - 1u) % WG_DLEN;
        int32_t y_bridge = hermite4_q15((int32_t)(bt_f << 7), dl[bp0], dl[bp1], dl[bp2], dl[bp3]);
        int32_t y_pick = (y_dl * 3 - y_bridge) >> 2;

        /* Loop lowpass + frequency-dependent body damping + 1st-order / 3-stage cascaded allpass dispersion */
        st->lp_z += ((y_dl - st->lp_z) * lp_g) >> 14;
        int32_t ap_sig = st->lp_z;
#if !defined(__PI32V2__)
        {
            float xf = (float)ap_sig;
            st->body_shelf += 0.055f * (xf - st->body_shelf);
            if (!(st->body_shelf >= -1e7f && st->body_shelf <= 1e7f)) st->body_shelf = 0.0f;
            ap_sig = clamp((int32_t)(xf - 0.025f * (xf - st->body_shelf)), -32767, 32767);
        }
#endif
        int ap_stages = use_ap3 ? 3 : 1;
        int st_idx;
        for (st_idx = 0; st_idx < ap_stages; st_idx++) {
            int32_t ap_out = ((-ap_a * ap_sig) >> 14) + st->ap_x[st_idx] + ((ap_a * st->ap_y[st_idx]) >> 14);
            st->ap_x[st_idx] = ap_sig;
            st->ap_y[st_idx] = clamp(ap_out, -32000, 32000);
            ap_sig = st->ap_y[st_idx];
        }

        /* DC blocker */
        int32_t dc = ap_sig - st->dc_x + ((st->dc_y * 16300) >> 14);
        st->dc_x = ap_sig;
        st->dc_y = clamp(dc, -32000, 32000);
        int32_t loop_s = (st->dc_y * fb_q14) >> 14;

        /* Excitation injection per topology (limit-cycle sustained bow & air-jet) */
        int32_t ex = 0;
        int32_t nz = (int32_t)(wg_rng(&st->rng) & 0xFFFFu) - 32768;
        if (model == WG_BOW) {
            if (v->gate) {
                int32_t amp_tgt = 6500 + exct * 110;
                int32_t drv = 10 + (exct >> 3) + (timb >> 4);
                st->nz_lp += ((nz - st->nz_lp) * bow_lp_g) >> 14;
                st->nz_hp += ((st->nz_lp - st->nz_hp) * bow_lp_g) >> 14;
                int32_t rosin_nz = is_yb_bow
                    ? ((st->nz_lp * (18 + (timb >> 2))) >> 12) /* v5.28 Yaybahar: 0.18x warm LP rosin (~1.5 kHz, zero hiss) */
                    : ((st->nz_lp * (20 + (timb >> 2) + (exct >> 3))) >> 13); /* v5.38: 4.5x quieter LP rosin, zero wideband hiss */
                if (st->ex_rem > 0u) {
                    st->ex_rem--;
                    rosin_nz += is_yb_bow ? ((st->nz_lp * 6) >> 12) : ((st->nz_lp * (8 + (exct >> 4))) >> 13);
                }
                ex = wg_bow_pump(y_pick, amp_tgt, drv) + rosin_nz;
            }
            loop_s = softclip_adaa1(clamp(loop_s + ex, -48000, 48000), &st->adaa_loop);
        } else if (model == WG_JET) {
            if (v->gate) {
                int32_t amp_tgt = 5500 + exct * 95;
                int32_t inv_loop = -((loop_s * 15950) >> 14);
                st->jet_lp += ((inv_loop - st->jet_lp) * 7200) >> 14;
                int32_t drv = 14 + (exct >> 3) + (disp >> 4);
                st->nz_lp += ((nz - st->nz_lp) * jet_lp_g) >> 14;
                st->nz_hp += ((st->nz_lp - st->nz_hp) * jet_hp_g) >> 14;
                int32_t nz_bp = st->nz_lp - st->nz_hp;
                int32_t breath = (nz_bp * jet_nz_g) >> 10;
                if (exct >= 98 && timb >= 80) {
                    /* v5.28 Clean-room SiZhu Dizi dimo bamboo membrane buzz coupling */
                    int32_t buzz = (y_pick * y_pick) >> 15;
                    breath += (buzz * (timb - 72)) >> 8;
                }
                if (st->ex_rem > 0u) {
                    st->ex_rem--;
                    int32_t chiff_env = (int32_t)(st->ex_rem > 2048u ? 2048u : st->ex_rem);
                    breath += (breath * chiff_env) >> 11;
                }
                ex = wg_bow_pump(st->jet_lp, amp_tgt, drv) + breath;
                loop_s = softclip_adaa1(clamp(inv_loop + ex, -48000, 48000), &st->adaa_loop);
            } else {
                loop_s = softclip_adaa1(clamp(-((loop_s * 15400) >> 14), -48000, 48000), &st->adaa_loop);
            }
        } else {
            /* PLUCK+, BAR/BEL & E-GTR smoothed LP-filtered excitation during initial strike burst */
            if (st->ex_rem > 0u) {
                int32_t taper = (int32_t)(st->ex_rem > 32u ? 32u : st->ex_rem);
                st->ex_rem--;
                st->nz_lp += ((nz - st->nz_lp) * (model == WG_EGTR ? 780 : 540)) >> 12;
                ex = (((st->nz_lp * (18 + (exct >> 1))) >> 11) * taper) >> 5;
            }
            loop_s = softclip_adaa1(clamp(loop_s + ex, -48000, 48000), &st->adaa_loop);
        }

        dl[wp] = (int16_t)clamp(loop_s, -32000, 32000);
        wp = (wp + 1u) % WG_DLEN;

        int32_t dry = y_pick;
        if (model == WG_BAR) {
#if !defined(__PI32V2__)
            /* v5.25: Unconditionally stable unit-gain damped complex-phasor bell/bar bank! */
            float b_acc = 0.0f;
            float drv_f = ((float)y_dl * (1.0f / 32768.0f)) * 0.032f;
            for (k = 0u; k < WG_BAR_MODES; k++) {
                float mg = bar_mg[k];
                if (mg <= 0.0f) {
                    st->bar_f1[k] = 0.0f;
                    st->bar_f2[k] = 0.0f;
                    continue;
                }
                float re = st->bar_f1[k], im = st->bar_f2[k];
                float rc = bar_rc[k], rs = bar_rs[k];
                float re_n = rc * re - rs * im + drv_f * (k == 0u ? 1.0f : 0.45f);
                float im_n = rs * re + rc * im;
                st->bar_f1[k] = re_n;
                st->bar_f2[k] = im_n;
                b_acc += re_n * mg;
            }
            int32_t bell_i = clamp((int32_t)(b_acc * 18000.0f), -28000, 28000);
            int32_t bmix = clamp(56 + ((timb * 68) / 127), 0, 124);
            dry = (dry * (127 - bmix) + bell_i * bmix) >> 7;
#else
            int32_t b_acc = 0;
            int32_t drv = y_dl >> 1;
            for (k = 0; k < WG_BAR_MODES; k++) {
                int32_t mq = (k < 4u) ? bar_q : (bar_q - 45 * (int32_t)(k - 3u));
                int32_t s1 = st->bar_s1[k] + (((drv - ((st->bar_s2[k] * bar_g[k]) >> 14)) * bar_g[k]) >> 14);
                int32_t s2 = st->bar_s2[k] + ((s1 * bar_g[k]) >> 14);
                st->bar_s1[k] = clamp((s1 * mq) >> 14, -32000, 32000);
                st->bar_s2[k] = clamp((s2 * mq) >> 14, -32000, 32000);
                b_acc += st->bar_s2[k] >> (k == 0u ? 0 : (k < 4u ? 1 : 2));
            }
            dry = (dry * (127 - (timb >> 1)) + b_acc * (80 + (timb >> 1))) >> 7;
#endif
        }
#if !defined(__PI32V2__)
        if (model == WG_EGTR) {
            /* v5.25 Electric Guitar Amp & 4x12 Cabinet Chain (zero-alloc float32 using bar_f1/bar_f2 union):
             * DISP = Amp Gain/Overdrive, POS = Pickup Position/Coil, DAMP = Amp Tone/Presence, BODY = Cab Profile. */
            float gain01 = (float)clamp(t->p[P_E2], 0, 127) * (1.0f / 127.0f);
            float body01 = (float)clamp(t->p[P_E6], 0, 127) * (1.0f / 127.0f);
            float tone01 = (float)clamp(t->p[P_E4], 0, 127) * (1.0f / 127.0f);
            float gx = (float)dry * (1.0f / 20000.0f);
            float hpf_k = 0.011f + 0.022f * gain01 * gain01;
            st->bar_f1[0] += hpf_k * (gx - st->bar_f1[0]);
            gx -= st->bar_f1[0];
            float pk_k = 0.30f + 0.16f * (1.0f - (float)t->p[P_E3] * (1.0f / 127.0f));
            st->bar_f2[0] += pk_k * (gx - st->bar_f2[0]);
            st->bar_f2[1] += pk_k * (st->bar_f2[0] - st->bar_f2[1]);
            gx = gx * 0.55f + (st->bar_f2[0] - st->bar_f2[1]) * 1.45f;
            float drv1 = 0.85f + 16.0f * gain01 * gain01;
            float drv2 = 0.70f + 7.5f  * gain01;
            float s1 = fm_tanh_adaa1((gx * drv1) + (0.14f * gain01), &st->bar_f2[4], &st->bar_f2[5]);
            st->bar_f1[1] += 0.026f * (s1 - st->bar_f1[1]);
            s1 -= st->bar_f1[1];
            st->bar_f1[2] += 0.44f * (s1 - st->bar_f1[2]);
            float sag_a = s1 < 0.0f ? -s1 : s1;
            st->bar_f1[7] += 0.008f * (sag_a - st->bar_f1[7]);
            float sag_g = 1.0f / (1.0f + 0.35f * gain01 * st->bar_f1[7]);
            float s2 = fm_tanh_adaa1(st->bar_f1[2] * drv2 * sag_g - 0.06f * gain01, &st->bar_f2[6], &st->bar_f2[7]);
            st->bar_f2[2] += 0.085f * (s2 - st->bar_f2[2]);
            float mid_scoop = (body01 > 0.45f) ? (0.36f * (body01 - 0.45f) / 0.55f) : 0.0f;
            s2 = s2 - mid_scoop * (st->bar_f2[2] * 0.55f) + (tone01 - 0.5f) * 0.28f * (s2 - st->bar_f2[2]);
            float cab_k = 0.34f + 0.16f * (1.0f - body01 * 0.55f) + 0.08f * tone01;
            if (cab_k > 0.58f) cab_k = 0.58f;
            st->bar_f1[3] += cab_k * (s2 - st->bar_f1[3]);
            st->bar_f1[4] += cab_k * (st->bar_f1[3] - st->bar_f1[4]);
            st->bar_f1[5] += cab_k * (st->bar_f1[4] - st->bar_f1[5]);
            st->bar_f1[6] += cab_k * (st->bar_f1[5] - st->bar_f1[6]);
            st->bar_f2[3] += 0.016f * (st->bar_f1[6] - st->bar_f2[3]);
            float cab_out = st->bar_f1[6] + 0.18f * st->bar_f2[3];
            float gain_norm = 0.92f / (1.0f + 0.28f * gain01);
            dry = clamp((int32_t)(cab_out * gain_norm * 24000.0f), -29000, 29000);
        }
#endif
        /* Healthy musical level normalization + upper-register body compensation */
        float wg_gain = (model == WG_EGTR) ? 1.15f : ((model == WG_BOW) ? 1.55f : 1.85f);
        dry = (int32_t)((float)dry * (wg_gain * reg_gain));
        out[i] += voice_amp(softclip_adaa1(clamp(dry, -48000, 48000), &st->adaa_out), m, i);
    }
    st->wp = wp;
    /* Charango & double-course retrigger strum + Rasgueo 4-stroke flamenco roll */
    if (sart_t == SART_RASGUEO && wg_rasg_left[p][vi] > 0u) {
        wg_rasg_tm[p][vi]++;
        if (wg_rasg_tm[p][vi] >= 28u) {
            wg_rasg_tm[p][vi] = 0u;
            wg_rasg_left[p][vi]--;
            st->ex_rem = 26u;
        }
    }
    if (model == WG_PLK && exct >= 92 && symp >= 70 && (st->oca_age == (uint32_t)(FS / 12u) || st->oca_age == (uint32_t)(FS / 6u))) {
        st->ex_rem = 18u;
    }
    st->oca_age += n;
}

#if !defined(__PI32V2__)
#define YB_SP1_N     1852u /* ~42.0 ms helical spring @ 44.1 kHz */
#define YB_SP2_N     2249u /* ~51.0 ms asymmetric coil spring */
#define YB_AP_STAGES 12u   /* 12 stretched AP stages/spring (24 total) */
#define YB_AP_D      4u    /* 4-sample inner stretch -> ~30-45 ms chirp < 3 kHz */
#define YB_MEM_MODES 6u    /* v5.28: 6-mode circular Bessel + wood frame-drum radiator (78..950 Hz) */

typedef struct {
    float    dl1[YB_SP1_N];
    float    dl2[YB_SP2_N];
    float    ap1[YB_AP_STAGES][YB_AP_D];
    float    ap2[YB_AP_STAGES][YB_AP_D];
    float    lp1, lp2;
    float    dc_x1, dc_y1, dc_x2, dc_y2;
    float    mem_re[YB_MEM_MODES];
    float    mem_im[YB_MEM_MODES];
    float    env_prev;
    uint16_t wp1, wp2;
    uint8_t  ap_idx;
    uint8_t  last_preset;
    uint8_t  last_eng;
    uint8_t  inited;
} yb_spring_t;

static yb_spring_t yb_sp[NTRK] __attribute__((section(".pool")));

static void yb_spring_reset(uint32_t p, uint8_t eng, uint8_t preset)
{
    yb_spring_t *ys = &yb_sp[p % NTRK];
    memset(ys, 0, sizeof(*ys));
    ys->last_eng = eng;
    ys->last_preset = preset;
    ys->inited = 1u;
}
#endif

static uint32_t wg_post(track_t *t, int32_t *out, uint32_t n)
{
    uint32_t p = (uint32_t)(t - trk);
    wg_mem_t *wm = (wg_mem_t *)ENG_MEM(p);
    int model = clamp(t->p[P_E0], 0, WG_MOD_N - 1);
    int32_t body = clamp(t->p[P_E6], 0, 127);
    int32_t symp = clamp(t->p[P_E7], 0, 127);
    uint32_t i;
    int active = 0;

    if (!body && !symp) return 0u;
    if (model == WG_OCARINA) {
        /* Earthen ceramic/clay chamber resonance (6 modes on FPU hosts, 3 on PI32V2) */
#if !defined(__PI32V2__)
        static const int32_t OC_BG[6] = { 520, 1450, 4200, 910, 2650, 6100 };
        static const int32_t OC_BQ[6] = { 16180, 16080, 15800, 15950, 15750, 15450 };
#else
        static const int32_t OC_BG[3] = { 520, 1450, 4200 };
        static const int32_t OC_BQ[3] = { 16180, 16080, 15800 };
#endif
        int32_t sym_g = (symp * 8200) / 127;
        uint32_t sym_tap_q8 = (180u << 8) + ((uint32_t)clamp(t->p[P_E3], 0, 127) * 444u);

        for (i = 0; i < n; i++) {
            int32_t x = clamp(out[i], -65535, 65535);
            int32_t acc = x;

            if (symp) {
                uint32_t st_i = sym_tap_q8 >> 8;
                uint32_t st_f = sym_tap_q8 & 255u;
                uint32_t p1 = (wm->sym_wp + WG_SYM_N - st_i) % WG_SYM_N;
                uint32_t p0 = (p1 + 1u) % WG_SYM_N;
                uint32_t p2 = (p1 + WG_SYM_N - 1u) % WG_SYM_N;
                uint32_t p3 = (p2 + WG_SYM_N - 1u) % WG_SYM_N;
                int32_t sy = hermite4_q15((int32_t)(st_f << 7), wm->sym[p0], wm->sym[p1], wm->sym[p2], wm->sym[p3]);
                wm->sym_lp += ((sy - wm->sym_lp) * 4800) >> 14;
                int32_t nw = clamp((x >> 3) + ((wm->sym_lp * sym_g) >> 14), -30000, 30000);
                wm->sym[wm->sym_wp] = (int16_t)nw;
                wm->sym_wp = (wm->sym_wp + 1u) % WG_SYM_N;
                acc += (wm->sym_lp * symp) >> 9;
            }
            if (body) {
                int32_t b_sum = 0, k;
                for (k = 0; k < (int32_t)WG_BODY_MODES; k++) {
                    int32_t b1 = wm->body_b1[k] + ((((acc >> 2) - wm->body_b2[k]) * OC_BG[k]) >> 14);
                    int32_t b2 = wm->body_b2[k] + ((b1 * OC_BG[k]) >> 14);
                    wm->body_b1[k] = clamp((b1 * OC_BQ[k]) >> 14, -32000, 32000);
                    wm->body_b2[k] = clamp((b2 * OC_BQ[k]) >> 14, -32000, 32000);
                    b_sum += (k < 3) ? wm->body_b1[k] : (wm->body_b1[k] >> 1);
                }
                acc = acc + ((b_sum * body) >> 9);
            }
            out[i] = clamp(acc, -65535, 65535);
            int32_t ax = out[i] < 0 ? -out[i] : out[i];
            if (ax > 24) active = 1;
        }
        wm->tail_env = active ? 1u : 0u;
        return active ? 1u : 0u;
    }
    if (model == WG_EGTR) return 0u; /* bypass acoustic wooden body resonators for electric guitars */
    if (model == WG_ECHAR && body >= 112) return 0u; /* solid-body high-gain stages bypass charango wood bowl */
    /* Wooden/metallic body resonator modes (6 selectable acoustic body profiles via BODY range) + sympathetic tail */
#if !defined(__PI32V2__)
    static const int32_t B_G_TAB[6][6] = {
        { 1400, 3200, 7400, 2100, 5100, 9800 },  /* 0: Classical Guitar */
        { 1150, 2600, 6200, 1850, 4400, 8900 },  /* 1: Dreadnought */
        { 2250, 4900, 9600, 3200, 6800, 11400 }, /* 2: Charango (bright small armadillo bowl) */
        { 1250, 2850, 6700, 2150, 4800, 9200 },  /* 3: Andean Harp */
        { 1700, 3900, 8200, 2650, 5800, 10200 }, /* 4: Hollow Electric */
        {  900, 2400, 5800, 3800, 7900, 12200 }, /* 5: Metallic Bell */
    };
    int is_yaybahar = (model == WG_BOW && body >= 108 && symp >= 96);
    uint32_t bprof = (model == WG_BAR || is_yaybahar) ? 5u
                   : (model == WG_ECHAR) ? 2u
                   : (model == WG_BOW) ? 1u /* v5.38: warm wooden cello/violin body (avoids 3.9 kHz Andean Harp map) */
                   : (uint32_t)((body * 5) / 128);
    if (bprof > 4u && model != WG_BAR && !is_yaybahar) bprof = 4u;
    const int32_t *B_G = B_G_TAB[bprof];
    static const int32_t B_Q[6] = { 15400, 15100, 14600, 15250, 14800, 14100 };
#else
    int is_yaybahar = (model == WG_BOW && body >= 108 && symp >= 96);
    static const int32_t B_G[3] = { 1600, 3700, 8100 };
    static const int32_t B_Q[3] = { 15400, 15100, 14600 };
#endif
#if !defined(__PI32V2__)
    if (is_yaybahar) {
        /* Real acoustic Yaybahar (v5.27):
         * Series path: Bowed String -> Dual Asymmetric Helical Coil Springs (42/51 ms)
         * -> 24-stage Stretched Allpass Dispersion (~30-45 ms chirp < 3.0 kHz)
         * -> 4-Mode Circular Bessel Frame-Drum Radiator (78 Hz x {1, 1.593, 2.136, 2.295})
         * -> Air (15% direct dry + 85% spring->membrane coupling). */
        yb_spring_t *ys = &yb_sp[p % NTRK];
        if (!ys->inited || ys->last_preset != t->preset || ys->last_eng != t->engine) {
            yb_spring_reset(p, t->engine, t->preset);
        }
        /* v5.28: 6-mode circular Bessel + wood frame-drum modes @ 44.1 kHz (78..950 Hz) */
        static const float BM_C[YB_MEM_MODES] = { 0.9996857f, 0.9995029f, 0.9992835f, 0.9991698f, 0.9980500f, 0.9901000f };
        static const float BM_S[YB_MEM_MODES] = { 0.0111101f, 0.0176963f, 0.0237254f, 0.0254890f, 0.0568000f, 0.1350000f };
        static const float BM_G[YB_MEM_MODES] = { 0.0300f,    0.0210f,    0.0145f,    0.0115f,    0.0085f,    0.0055f    };
        static const float BM_O[YB_MEM_MODES] = { 0.98f,      0.66f,      0.42f,      0.32f,      0.24f,      0.16f      };
        const float fb_s = 0.72f * ((float)symp * (1.0f / 127.0f));
        const float body_g = (float)body * (1.0f / 127.0f);
        const float lp_k = 0.240f; /* fc ~ 2.0 kHz warm acoustic spring chirp */
        const float ap_a1 = 0.78f;
        const float ap_a2 = 0.74f;
        const float x_cross = 0.14f;
        float max_e = 0.0f;

        for (i = 0; i < n; i++) {
            int32_t xi = clamp(out[i], -65535, 65535);
            float xf = (float)xi * (1.0f / 32768.0f);
            float axf = xf < 0.0f ? -xf : xf;
            /* Smooth continuous velocity-sensitive strike coupling (zero hard-gate click!) */
            float diff_e = axf - ys->env_prev;
            ys->env_prev += (diff_e > 0.0f ? 0.12f : 0.002f) * diff_e;
            float s_ramp = (diff_e > 0.0f) ? (diff_e * 8.0f) : 0.0f;
            if (s_ramp > 1.0f) s_ramp = 1.0f;
            float strike = xf * 0.30f * s_ramp;

            float d1 = ys->dl1[ys->wp1];
            float d2 = ys->dl2[ys->wp2];
            uint32_t ai = ys->ap_idx;
            uint32_t k;
            float s1 = d1, s2 = d2;
            for (k = 0u; k < YB_AP_STAGES; k++) {
                float z1 = ys->ap1[k][ai];
                float y1 = -ap_a1 * s1 + z1;
                ys->ap1[k][ai] = s1 + ap_a1 * y1;
                s1 = y1;

                float z2 = ys->ap2[k][ai];
                float y2 = -ap_a2 * s2 + z2;
                ys->ap2[k][ai] = s2 + ap_a2 * y2;
                s2 = y2;
            }
            ys->ap_idx = (uint8_t)((ai + 1u) & (YB_AP_D - 1u));

            /* Lowpass < 3.0 kHz keeps coil chirp warm & acoustic (zero harsh hiss) */
            ys->lp1 += lp_k * (s1 - ys->lp1);
            ys->lp2 += lp_k * (s2 - ys->lp2);
            /* DC blockers inside spring loops */
            float c1 = ys->lp1 - ys->dc_x1 + 0.997f * ys->dc_y1;
            ys->dc_x1 = ys->lp1; ys->dc_y1 = c1;
            float c2 = ys->lp2 - ys->dc_x2 + 0.997f * ys->dc_y2;
            ys->dc_x2 = ys->lp2; ys->dc_y2 = c2;

            float in_sp = xf + strike;
            float fb1 = (c1 * (1.0f - x_cross) + c2 * x_cross) * fb_s;
            float fb2 = (c2 * (1.0f - x_cross) + c1 * x_cross) * fb_s;
            /* Smooth algebraic limiter prevents runaway buildup during sustained bowing */
            float w1 = in_sp * 0.52f + fb1 / (1.0f + 0.22f * (fb1 < 0.0f ? -fb1 : fb1));
            float w2 = in_sp * 0.48f - fb2 / (1.0f + 0.22f * (fb2 < 0.0f ? -fb2 : fb2));
            ys->dl1[ys->wp1] = w1;
            ys->dl2[ys->wp2] = w2;
            ys->wp1++; if (ys->wp1 >= YB_SP1_N) ys->wp1 = 0u;
            ys->wp2++; if (ys->wp2 >= YB_SP2_N) ys->wp2 = 0u;

            float spr_out = 0.54f * (c1 + c2);
            /* 4-mode circular Bessel frame-drum radiator excited in series by the helical springs */
            float mem_exc = spr_out + 0.22f * strike;
            float mem_out = 0.0f;
            for (k = 0u; k < YB_MEM_MODES; k++) {
                float re = ys->mem_re[k];
                float im = ys->mem_im[k];
                float nre = re * BM_C[k] - im * BM_S[k] + mem_exc * BM_G[k];
                float nim = re * BM_S[k] + im * BM_C[k];
                ys->mem_re[k] = nre;
                ys->mem_im[k] = nim;
                mem_out += nre * BM_O[k];
            }
            mem_out *= body_g;

            /* v5.28 TRUE SERIES radiation: 4% dry bowed string + 96% helical spring -> 6-mode frame-drum membrane */
            float y = 0.04f * xf + 0.96f * (0.28f * spr_out + 0.88f * mem_out);
            /* Gentle acoustic headroom ceiling */
            float ay = y < 0.0f ? -y : y;
            if (ay > 0.90f) y = y / (1.0f + 0.5f * (ay - 0.90f));
            int32_t yi = clamp((int32_t)(y * 32768.0f), -65535, 65535);
            out[i] = yi;
            float e_chk = ay + (c1 < 0.0f ? -c1 : c1) + (mem_out < 0.0f ? -mem_out : mem_out);
            if (e_chk > max_e) max_e = e_chk;
        }
        active = (max_e > 1.5e-4f) ? 1 : 0;
        wm->tail_env = active ? 1u : 0u;
        return active ? 1u : 0u;
    }
#endif
    int32_t sym_g = (symp * 9500) / 127;
    uint32_t sym_tap_q8 = (140u << 8) + ((uint32_t)clamp(t->p[P_E3], 0, 127) * 444u);

    for (i = 0; i < n; i++) {
        int32_t x = clamp(out[i], -65535, 65535);
        int32_t acc = x;

        if (symp) {
            uint32_t st_i = sym_tap_q8 >> 8;
            uint32_t st_f = sym_tap_q8 & 255u;
            uint32_t p1 = (wm->sym_wp + WG_SYM_N - st_i) % WG_SYM_N;
            uint32_t p0 = (p1 + 1u) % WG_SYM_N;
            uint32_t p2 = (p1 + WG_SYM_N - 1u) % WG_SYM_N;
            uint32_t p3 = (p2 + WG_SYM_N - 1u) % WG_SYM_N;
            int32_t sy = hermite4_q15((int32_t)(st_f << 7), wm->sym[p0], wm->sym[p1], wm->sym[p2], wm->sym[p3]);
            wm->sym_lp += ((sy - wm->sym_lp) * 9000) >> 14;
            int32_t nw = clamp((x >> 2) + ((wm->sym_lp * sym_g) >> 14), -30000, 30000);
            wm->sym[wm->sym_wp] = (int16_t)nw;
            wm->sym_wp = (wm->sym_wp + 1u) % WG_SYM_N;
            acc += (wm->sym_lp * symp) >> 7;
        }
        if (body) {
            int32_t b_sum = 0, k;
            int32_t b_amt = (model == WG_ECHAR) ? (112 - body) : body;
            if (b_amt < 0) b_amt = 0;
            for (k = 0; k < (int32_t)WG_BODY_MODES; k++) {
                int32_t b1 = wm->body_b1[k] + ((((acc >> 2) - wm->body_b2[k]) * B_G[k]) >> 14);
                int32_t b2 = wm->body_b2[k] + ((b1 * B_G[k]) >> 14);
                wm->body_b1[k] = clamp((b1 * B_Q[k]) >> 14, -32000, 32000);
                wm->body_b2[k] = clamp((b2 * B_Q[k]) >> 14, -32000, 32000);
                b_sum += (k < 3) ? wm->body_b1[k] : (wm->body_b1[k] >> 1);
            }
            acc = acc + ((b_sum * b_amt) >> 8);
        }
        out[i] = clamp(acc, -65535, 65535);
        int32_t ax = out[i] < 0 ? -out[i] : out[i];
        if (ax > 24) active = 1;
    }
    wm->tail_env = active ? 1u : 0u;
    return active ? 1u : 0u;
}

static const preset_t PHYS2_PRESETS[] = {
    /* MODEL, EXCT, DISP, POS, DAMP, TIMB, BODY, SYMP | {A D S R}, fenv, mono, FX */
    {"INIT",      {WG_PLK, 80,  24, 32, 92,  48,  64, 24}, { 0, 72,  64, 34}, 16, 0, FX(0,  0,  0,  0), PAT(3)},
    {"SOLO CELLO", {WG_BOW, 88,  18, 26, 78,  42,  96, 36}, {32, 86, 118, 48}, 18, 1, FX(0, 14, 16, 44), PAT(4)},
    {"VIOLIN BOWED", {WG_BOW, 96,  22, 20, 94,  58,  84, 28}, {28, 84, 116, 42}, 22, 0, FX(0, 18, 18, 48), PAT(4)},
    {"ERHU SILK", {WG_BOW, 92,  30, 18, 88,  72,  76, 40}, {24, 80, 120, 44}, 24, 1, FX(0, 16, 28, 52), PAT(4)},
    {"SHAKUHACHI FLUTE", {WG_JET, 94,  34, 48, 82,  76,  62, 20}, {18, 78, 112, 38}, 20, 1, FX(0, 10, 32, 58), PAT(4)},
    {"CONCERT FLUTE", {WG_JET, 84,  24, 40, 92,  26,  54, 18}, {14, 76, 116, 36}, 16, 0, FX(0, 12, 22, 46), PAT(3)},
    {"BAMBOO PANPIPE", {WG_JET, 78,  42, 60, 72,  80,  88, 32}, {10, 74, 108, 34}, 14, 0, FX(0, 18, 28, 44), PAT(6)},
    {"NYLON GUITAR", {WG_PLK, 68,  14, 44, 74,  36,  92, 22}, { 0, 68,  32, 42}, 18, 0, FX(0,  8, 18, 36), PAT(3)},
    {"12-STRING", {WG_PLK, 86,  38, 28, 98,  64,  78, 72}, { 0, 74,  28, 48}, 24, 0, FX(0, 26, 20, 38), PAT(3)},
    {"SITAR SYMPATHETIC", {WG_PLK, 92,  62, 16, 94,  88,  68, 98}, { 0, 78,  36, 54}, 26, 1, FX(4, 12, 26, 44), PAT(4)},
    {"KOTO PLUCK", {WG_PLK, 96,  48, 22, 90,  76,  72, 64}, { 0, 64,  18, 38}, 28, 0, FX(0, 14, 24, 42), PAT(3)},
    {"HARPSICHORD", {WG_PLK, 108, 44, 12, 112, 74,  60, 34}, { 0, 70,  16, 28}, 30, 0, FX(0, 10, 14, 30), PAT(13)},
    {"BOWED BASS", {WG_BOW, 98,  12, 34, 62,  32, 108, 44}, {26, 82, 116, 40}, 20, 1, FX(6,  8, 10, 26), PAT(8)},
    {"GAMELAN 2", {WG_BAR, 102, 54, 40, 96,  96,  48, 52}, { 0, 82,  14, 68}, 22, 0, FX(0, 20, 30, 56), PAT(7)},
    {"MARIMBA WOOD", {WG_BAR, 72,  18, 56, 70,  18,  98, 20}, { 0, 58,   8, 36}, 16, 0, FX(0,  8, 20, 34), PAT(6)},
    {"JAZZ VIBE", {WG_BAR, 82,  28, 46, 86,  44,  62, 36}, { 0, 76,  18, 56}, 18, 0, FX(0, 24, 26, 44), PAT(6)},
    {"TIBETAN BOWL", {WG_BOW, 76,  68, 50, 98,  84,  44, 88}, {38, 92, 110, 78}, 12, 0, FX(0, 28, 34, 68), PAT(5)},
    {"TUBULAR BELL", {WG_BAR, 112, 62, 32, 104, 108, 38, 60}, { 0, 88,  12, 74}, 24, 0, FX(0, 18, 32, 64), PAT(7)},
    {"KALIMBA 2", {WG_BAR, 78,  22, 38, 80,  30,  94, 28}, { 0, 52,  10, 32}, 14, 0, FX(0, 12, 24, 40), PAT(3)},
    {"HURDY GURDY DRONE", {WG_BOW, 102, 46, 20, 84,  78,  86, 86}, {16, 88, 122, 46}, 20, 0, FX(8, 22, 18, 42), PAT(5)},
    {"GLASS FLUTE",  {WG_JET, 88,  48, 36, 106, 32,  40, 56}, {24, 86, 112, 62}, 16, 0, FX(0, 26, 36, 62), PAT(5)},
    {"PEDAL STEEL", {WG_PLK, 76,  32, 42, 88,  40,  72, 68}, {12, 84,  68, 52}, 18, 0, FX(0, 30, 32, 54), PAT(4)},
    {"BOTTLE BLOW", {WG_JET, 70,  16, 64, 68,  34,  90, 24}, {10, 74, 110, 38}, 14, 0, FX(0, 10, 26, 48), PAT(6)},
    {"ICE CELESTA", {WG_BAR, 88,  42, 26, 108, 92,  32, 48}, { 0, 74,  14, 64}, 22, 0, FX(0, 22, 34, 60), PAT(7)},
    {"HELMHOLTZ RESO", {WG_BOW, 96,  28, 22, 94,  68,  96, 68}, {24, 88, 118, 56}, 20, 0, FX(0, 26, 30, 62), PAT(5)},
    {"SHAKUHACHI CLOUD", {WG_JET, 94,  38, 42, 88,  78,  76, 48}, {20, 86, 116, 54}, 18, 0, FX(0, 24, 32, 64), PAT(4)},
    {"ALTO C OCARINA", {WG_OCARINA, 82, 24, 52,  92, 42,  68,  0}, {10, 74, 114, 34}, 14, 0, FX(0,  8, 18, 42), PAT(3)},
    {"SOPRANO OCARINA", {WG_OCARINA, 88, 20, 74, 108, 30,  44,  0}, { 6, 70, 116, 28}, 16, 0, FX(0,  6, 16, 38), PAT(3)},
    {"BASS C OCARINA", {WG_OCARINA, 76, 28, 30,  68, 78,  96, 12}, {18, 82, 112, 44}, 12, 1, FX(0, 10, 20, 46), PAT(4)},
    {"PRE-COLUMBIAN OCARINA", {WG_OCARINA, 96, 52, 22,  64, 98, 104, 18}, {14, 80, 110, 46}, 18, 1, FX(2, 14, 28, 54), PAT(4)},
    {"DOUBLE OCARINA", {WG_OCARINA, 84, 26, 56,  94, 48,  72, 82}, {12, 78, 116, 48}, 16, 0, FX(0, 14, 26, 52), PAT(5)},
    {"FAIRY WIND OCARINA", {WG_OCARINA, 78, 34, 62, 102, 24,  58, 28}, {16, 84, 118, 58}, 14, 0, FX(0, 24, 38, 74), PAT(5)},

    /* 32..39: World Musical Traditions Wind & Bowed Pack */
    {"ANDEAN QUENA FLUTE", {WG_JET, 86, 26, 44, 88, 54, 78, 22}, {12, 76, 114, 38}, 18, 0, FX(0, 12, 26, 54), PAT(4)},
    {"ANDEAN ZAMPONA",   {WG_JET, 92, 32, 52, 84, 62, 82, 38}, {10, 74, 112, 42}, 16, 0, FX(0, 16, 30, 58), PAT(5)},
    {"TARKA REED",{WG_JET, 96, 46, 34, 80, 82, 86, 30}, { 8, 76, 114, 36}, 20, 0, FX(2, 14, 24, 48), PAT(6)},
    {"NEY REED",  {WG_JET, 94, 38, 56, 82, 76, 72, 28}, {16, 80, 116, 46}, 18, 0, FX(0, 14, 32, 62), PAT(4)},
    {"BANSURI FLUTE",{WG_JET, 82, 22, 46, 86, 34, 80, 24}, {18, 78, 116, 44}, 16, 0, FX(0, 12, 28, 58), PAT(5)},
    {"ERHU TWO-STRING", {WG_BOW, 90, 28, 20, 90, 68, 84, 44}, {22, 82, 118, 46}, 22, 0, FX(0, 18, 28, 56), PAT(4)},
    {"SHAKUHACHI MURA",{WG_JET, 96, 40, 50, 84, 84, 68, 24}, {14, 78, 114, 42}, 20, 0, FX(0, 14, 34, 64), PAT(5)},
    {"DUDUK REED",{WG_BOW, 84, 18, 32, 74, 48, 96, 32}, {26, 84, 118, 50}, 16, 0, FX(0, 16, 26, 58), PAT(5)},

    /* 40..45: Pre-Columbian Andean Archaeoacoustic (6) */
    {"CARAL BONE FLUTE",    {WG_JET,     98, 52, 22, 104, 64,  46, 14}, { 6, 70, 108, 30}, 24, 1, FX(0,  8, 22, 56), PAT(4)},
    {"NASCA CLAY ANTARA",   {WG_JET,     80, 18, 66,  70, 42, 108, 42}, {16, 78, 114, 44}, 14, 0, FX(0, 12, 26, 62), PAT(5)},
    {"MOCHE WATER WHISTLE", {WG_OCARINA, 92, 64, 82,  78, 86, 116, 56}, {28, 84, 112, 54}, 16, 1, FX(0, 18, 34, 72), PAT(5)},
    {"ANDEAN PINKUYLLU",    {WG_JET,    106, 68, 18,  96, 78,  74, 24}, { 4, 72, 116, 28}, 22, 1, FX(4, 10, 20, 50), PAT(6)},
    {"SIKU IRA-ARKA",       {WG_JET,     88, 28, 42,  78, 66,  92, 76}, { 8, 76, 110, 36}, 18, 0, FX(0, 20, 36, 58), PAT(5)},
    {"SICAN BRONZE BELL",   {WG_BAR,    116, 78, 20, 112, 118, 42, 72}, { 0, 94,  22, 84}, 26, 0, FX(0, 16, 28, 66), PAT(7)},

    /* 46..55: Living Contemporary Traditional Andean (10) */
    {"QUENACHO DEEP FLUTE", {WG_JET,     90, 22, 58,  64, 66, 114, 30}, {24, 82, 114, 48}, 14, 1, FX(0, 14, 30, 64), PAT(4)},
    {"MOHOCENO ALTIPLANO",  {WG_JET,     74, 14, 76,  52, 30, 120, 48}, {30, 86, 116, 52}, 10, 1, FX(0, 12, 24, 60), PAT(4)},
    {"TOYO BASS ZAMPONA",   {WG_JET,    104, 46, 86,  44, 84, 124, 54}, {26, 84, 108, 50}, 12, 1, FX(2, 10, 22, 56), PAT(8)},
    {"ZANKA SIKU",          {WG_JET,     86, 30, 30,  82, 60,  86, 62}, {10, 74, 112, 34}, 18, 0, FX(0, 22, 28, 52), PAT(5)},
    {"RONDADOR ECUADOR",    {WG_JET,     82, 36, 48,  94, 52,  76, 116}, { 4, 72, 110, 40}, 20, 0, FX(0, 26, 34, 58), PAT(5)},
    {"CHARANGO TREMOLO",    {WG_PLK,    102, 28, 18, 114, 82,  54, 86}, { 0, 52,  14, 24}, 26, 0, FX(0, 20, 16, 36), PAT(3)},
    {"RONROCO BARITONE",    {WG_PLK,     78, 20, 56,  76, 46, 110, 88}, { 0, 78,  28, 46}, 18, 0, FX(0, 18, 22, 46), PAT(3)},
    {"BANDURRIA CUSQUENA",  {WG_PLK,    114, 58, 14, 116, 84,  62, 74}, { 0, 66,  18, 34}, 32, 0, FX(2, 28, 20, 40), PAT(13)},
    {"ARPA ANDINA PERU",    {WG_PLK,     56, 12, 66,  92, 24,  96, 62}, { 4, 92,  46, 74}, 14, 0, FX(0, 18, 30, 62), PAT(4)},
    {"CHILLADOR CHARANGO",  {WG_PLK,    118, 62, 10, 122, 98,  52, 78}, { 0, 56,  16, 28}, 34, 0, FX(4, 24, 16, 34), PAT(13)},

    /* 56..69: Global Traditional Instruments (14) */
    {"ARABIC OUD",          {WG_PLK,     74,  8, 62,  66, 34, 122, 38}, { 2, 74,  28, 44}, 14, 1, FX(0,  8, 20, 44), PAT(4)},
    {"WEST AFRICAN KORA",   {WG_PLK,     84, 16, 38,  92, 48, 110, 78}, { 0, 84,  30, 54}, 20, 0, FX(0, 14, 26, 48), PAT(3)},
    {"TSUGARU SHAMISEN",    {WG_PLK,    124, 74, 18, 102, 92,  98, 46}, { 0, 54,  14, 28}, 34, 1, FX(8,  6, 14, 32), PAT(13)},
    {"CHINESE GUZHENG",     {WG_PLK,     94, 44, 26, 106, 68,  88, 94}, { 0, 88,  34, 62}, 26, 0, FX(0, 18, 28, 52), PAT(3)},
    {"TURKISH SAZ BAGLAMA", {WG_PLK,    104, 52, 16, 110, 78,  74, 80}, { 0, 68,  20, 38}, 28, 1, FX(2, 16, 26, 46), PAT(4)},
    {"GREEK BOUZOUKI",      {WG_PLK,    110, 40, 22, 114, 74,  80, 66}, { 0, 66,  22, 38}, 28, 0, FX(0, 24, 18, 38), PAT(3)},
    {"CELTIC HARP",         {WG_PLK,     76, 12, 42,  96, 30,  94, 68}, { 4, 90,  40, 70}, 16, 0, FX(0, 20, 30, 62), PAT(4)},
    {"PERSIAN SANTOOR",     {WG_BAR,     98, 48, 28, 112, 68,  76, 104}, { 0, 86,  18, 66}, 24, 0, FX(0, 20, 32, 56), PAT(7)},
    {"MANDE BALAFON",       {WG_BAR,     80, 14, 60,  70, 14, 118, 44}, { 0, 62,  14, 38}, 14, 0, FX(2,  8, 18, 36), PAT(6)},
    {"SHONA MBIRA",         {WG_BAR,     90, 50, 34, 102, 92, 104, 86}, { 0, 74,  16, 54}, 20, 0, FX(2, 14, 24, 48), PAT(6)},
    {"GAMELAN GENDER",      {WG_BAR,     72, 64, 36, 114, 114, 68, 104}, { 2, 96,  24, 82}, 18, 0, FX(0, 28, 30, 64), PAT(7)},
    {"MONGOLIAN MORIN KHUUR", {WG_BOW,   94, 24, 30,  70, 62, 112, 64}, {34, 88, 120, 52}, 18, 1, FX(0, 12, 24, 58), PAT(4)},
    {"CHINESE XIAO FLUTE",  {WG_JET,     76, 20, 54,  68, 40,  72, 26}, {22, 80, 116, 46}, 14, 1, FX(0, 10, 28, 66), PAT(4)},
    {"IRISH TIN WHISTLE",   {WG_JET,     94, 16, 28, 114, 18,  38, 16}, { 4, 70, 118, 24}, 20, 0, FX(0, 12, 20, 44), PAT(5)},
    /* 70..79: Electric Guitars (WG_EGTR preamp + 4x12 cab) & Yaybahar (v5.25) */
    {"CLEAN TWIN E-GTR",    {WG_EGTR,    88, 18, 42,  92, 72,  16, 20}, { 0, 82,  46, 52}, 22, 0, FX(0, 24, 24, 52), PAT(3)},
    {"JAZZ HOLLOW GTR",     {WG_EGTR,    74, 12, 86,  52, 68,  34, 14}, { 2, 78,  44, 46}, 14, 0, FX(0, 18, 20, 44), PAT(6)},
    {"CRUNCH HUMBUCKER",    {WG_EGTR,   108, 72, 22,  82, 84,  72, 22}, { 0, 84,  58, 44}, 28, 0, FX(8, 12, 18, 34), PAT(1)},
    {"SURF REVERB GTR",     {WG_EGTR,   102, 26, 16, 106, 76,  20, 18}, { 0, 74,  34, 44}, 26, 0, FX(2, 28, 40, 78), PAT(3)},
    {"YAYBAHAR",            {WG_BOW,     88, 56, 34,  58, 56, 118,116}, {32, 98, 122, 88}, 16, 0, FX(0, 14, 24, 34), PAT(5)},
    {"BLUES TWEED CRUNCH",  {WG_EGTR,    96, 48, 36,  78, 80,  44, 18}, { 0, 82,  52, 46}, 24, 0, FX(6, 12, 20, 38), PAT(2)},
    {"METAL DJENT 4X12",    {WG_EGTR,   118,104, 18,  86, 88, 112, 12}, { 0, 72,  42, 24}, 30, 0, FX(10, 8, 14, 24), PAT(1)},
    {"FUZZ SHOEGAZE",       {WG_EGTR,   106,122, 54,  70, 96,  84, 34}, { 4, 92,  68, 72}, 22, 0, FX(12,32, 42, 76), PAT(4)},
    {"STRAT QUACK FUNK",    {WG_EGTR,   112, 22, 58,  98, 54,  28, 16}, { 0, 62,  26, 30}, 26, 0, FX(0, 18, 16, 28), PAT(13)},
    {"LEAD SUSTAIN SOLO",   {WG_EGTR,   104, 86, 78,  80,108,  78, 28}, { 0, 96,  72, 64}, 24, 1, FX(8, 20, 36, 56), PAT(5)},
    /* 80..89: v5.28 Clean-room Silk & Bamboo (SiZhu-inspired, ZERO AGPL/GPL code) */
    {"DIZI BAMBOO DIMO",    {WG_JET,    102, 42, 46,  92, 92,  76, 36}, { 8, 78, 118, 38}, 22, 1, FX(0, 12, 26, 52), PAT(4)},
    {"PIPA SILK TREMOLO",   {WG_PLK,    108, 46, 16, 108, 78,  68, 84}, { 0, 62,  18, 32}, 28, 0, FX(0, 14, 22, 40), PAT(3)},
    {"ZHENG PENTATONIC",    {WG_PLK,     92, 34, 28, 104, 62,  86, 98}, { 0, 86,  30, 60}, 24, 0, FX(0, 18, 28, 52), PAT(3)},
    {"GAOHU SILK BOW",      {WG_BOW,     94, 28, 22,  96, 74,  72, 48}, {20, 82, 120, 44}, 24, 1, FX(0, 18, 28, 54), PAT(4)},
    {"YANGQIN HAMMER",      {WG_BAR,     96, 44, 24, 112, 72,  78, 96}, { 0, 80,  16, 58}, 22, 0, FX(0, 16, 26, 48), PAT(7)},
    {"SHENG FREE REED",     {WG_JET,     88, 36, 34,  86, 68,  84, 64}, {14, 84, 122, 46}, 18, 0, FX(0, 22, 28, 56), PAT(5)},
    {"SANXIAN PLUCK",       {WG_PLK,    112, 54, 14,  98, 88,  92, 52}, { 0, 56,  14, 28}, 30, 1, FX(4,  8, 16, 32), PAT(13)},
    {"RUAN MOON LUTE",      {WG_PLK,     84, 22, 42,  88, 46, 108, 66}, { 0, 74,  24, 44}, 18, 0, FX(0, 12, 22, 44), PAT(3)},
    {"BAWU FREE REED",      {WG_JET,     78, 20, 52,  68, 38,  94, 34}, {16, 80, 118, 44}, 14, 1, FX(0, 10, 24, 52), PAT(4)},
    {"XUN CLAY VESSEL",     {WG_OCARINA, 80, 26, 44,  72, 48, 110, 22}, {18, 82, 114, 48}, 12, 1, FX(0, 12, 26, 58), PAT(4)},
    /* 90..107: v5.31 Complete Rock Guitar Workstation Pack (+18 ALL-CAPS EN) */
    {"ACOUSTIC ROCK STRUM", {WG_PLK,     94, 24, 26, 106, 62,  82, 56}, { 0, 74,  28, 42}, 26, 0, FX(2, 12, 18, 38), PAT(3)},
    {"ALT ROCK JANGLE",     {WG_EGTR,    96, 30, 38,  98, 68,  26, 22}, { 0, 78,  42, 48}, 24, 0, FX(2, 26, 24, 48), PAT(3)},
    {"ARENA POWER CHORD",   {WG_EGTR,   114, 88, 20,  86, 94,  92, 18}, { 0, 86,  64, 38}, 30, 0, FX(10,16, 20, 44), PAT(1)},
    {"BLUES ROCK OVERDRV",  {WG_EGTR,   100, 58, 34,  82, 84,  52, 20}, { 0, 84,  56, 44}, 26, 0, FX(6, 14, 22, 42), PAT(2)},
    {"CLASSIC MARSHAL CR",  {WG_EGTR,   110, 76, 24,  84, 88,  78, 18}, { 0, 84,  58, 40}, 28, 0, FX(8, 12, 18, 36), PAT(1)},
    {"DOOM SLUDGE FUZZ",    {WG_EGTR,   116,120, 48,  66, 98,  96, 24}, { 2, 92,  76, 64}, 24, 1, FX(14,16, 24, 48), PAT(2)},
    {"GRUNGE SEATTLE DIST", {WG_EGTR,   112, 96, 40,  78, 92,  82, 20}, { 0, 84,  60, 42}, 26, 0, FX(12,18, 20, 42), PAT(1)},
    {"HARD ROCK RIFF",      {WG_EGTR,   116, 92, 18,  88, 92,  96, 14}, { 0, 76,  48, 30}, 30, 0, FX(10, 8, 14, 28), PAT(1)},
    {"HEAVY METAL STACK",   {WG_EGTR,   120,108, 16,  86, 96, 108, 12}, { 0, 78,  52, 28}, 30, 0, FX(12, 8, 16, 30), PAT(1)},
    {"INDIE CHORUS TELE",   {WG_EGTR,    92, 22, 22, 104, 60,  22, 24}, { 0, 72,  36, 44}, 24, 0, FX(0, 34, 26, 52), PAT(3)},
    {"POST ROCK SWELL GTR", {WG_EGTR,    86, 52, 62,  80, 96,  64, 38}, {28, 96,  82, 84}, 20, 0, FX(6, 32, 46, 82), PAT(5)},
    {"PROG ROCK LEAD",      {WG_EGTR,   106, 84, 66,  84,104,  80, 26}, { 0, 92,  68, 56}, 26, 1, FX(8, 22, 34, 54), PAT(4)},
    {"PSYCHEDELIC WAH GTR", {WG_EGTR,   104, 70, 52,  92, 82,  66, 28}, { 0, 78,  48, 46}, 26, 0, FX(8, 24, 32, 56), PAT(6)},
    {"PUNK POWER STRUM",    {WG_EGTR,   122, 94, 14,  94, 88,  90, 14}, { 0, 68,  38, 24}, 32, 0, FX(12, 6, 10, 22), PAT(1)},
    {"SHOEGAZE WALL GTR",   {WG_EGTR,   108,118, 58,  72,102,  88, 38}, {12, 96,  78, 80}, 22, 0, FX(12,38, 48, 82), PAT(5)},
    {"SOUTHERN SLIDE GTR",  {WG_EGTR,    98, 62, 44,  84, 96,  58, 26}, { 4, 88,  66, 54}, 24, 1, FX(6, 16, 26, 48), PAT(4)},
    {"SURF TWANG SPRING",   {WG_EGTR,   104, 24, 14, 108, 72,  18, 20}, { 0, 70,  32, 44}, 26, 0, FX(2, 22, 32, 72), PAT(3)},
    {"THRASH PALM CHUG",    {WG_EGTR,   124,112, 12,  82, 84, 114, 10}, { 0, 64,  28, 18}, 32, 0, FX(14, 4,  8, 18), PAT(1)},
    /* 108..112: v5.32 Articulated String Showcase (+5 ALL-CAPS EN, auto-arms ul_sartic_cfg) */
    {"FLAMENCO RASGUEO",    {WG_PLK,    108, 36, 24, 108, 76,  78, 66}, { 0, 72,  26, 40}, 28, 0, FX(0, 14, 24, 48), PAT(3)},
    {"DJENT PALM MUTE",     {WG_EGTR,   122,108, 14,  82, 90, 116, 10}, { 0, 60,  24, 18}, 32, 0, FX(12, 4, 10, 20), PAT(1)},
    {"SHRED PINCH LEAD",    {WG_EGTR,   116, 96, 18,  88,108,  92, 22}, { 0, 92,  70, 54}, 28, 1, FX(10,20, 32, 52), PAT(4)},
    {"BELL HARMONICS GTR",  {WG_PLK,     92, 48, 82, 116, 86,  64, 88}, { 0, 90,  34, 72}, 22, 0, FX(0, 26, 36, 72), PAT(7)},
    {"DELTA SLIDE BLUES",   {WG_EGTR,   102, 66, 54,  84, 96,  62, 26}, { 4, 88,  66, 52}, 24, 1, FX(6, 18, 28, 52), PAT(4)},
    /* 113..124: v5.34 Electro-Charango Evolution (WG_ECHAR: Acoustic+Piezo -> Semi-Hollow P90 -> Solid SC -> Mini-HB -> Active+Sustainiac) */
    {"E-CHAR PIEZO ACOUSTIC", {WG_ECHAR,  88,  10, 26,  62,  94,  24, 34}, { 0, 74,  24, 34}, 20, 0, FX(0, 12, 16, 36), PAT(3)},
    {"E-CHAR HOLLOW P90",     {WG_ECHAR,  84,  38, 44,  76,  68,  48, 28}, { 0, 80,  34, 42}, 22, 0, FX(4, 18, 22, 44), PAT(3)},
    {"E-CHAR TELE TWANG",     {WG_ECHAR,  90,  58, 16, 108,  42,  86, 20}, { 0, 76,  32, 36}, 26, 0, FX(2, 14, 24, 40), PAT(3)},
    {"E-CHAR STRAT QUACK",    {WG_ECHAR,  86,  62, 64,  98,  52,  84, 22}, { 0, 74,  30, 34}, 24, 0, FX(0, 28, 22, 38), PAT(3)},
    {"E-CHAR JC120 CHORUS",   {WG_ECHAR,  82,  66, 58, 102,  62,  96, 26}, { 0, 78,  38, 46}, 22, 0, FX(0, 48, 26, 50), PAT(5)},
    {"E-CHAR MINI HUMBUCKER", {WG_ECHAR,  88,  82, 82,  84,  48,  98, 24}, { 0, 84,  48, 44}, 24, 0, FX(6, 14, 20, 38), PAT(3)},
    {"E-CHAR CRUNCH ROCK",    {WG_ECHAR,  92,  90, 28,  90,  56, 114, 22}, { 0, 86,  54, 38}, 28, 0, FX(10,12, 18, 30), PAT(1)},
    {"E-CHAR HIGH GAIN LEAD", {WG_ECHAR,  94,  98, 22,  96,  64, 118, 30}, { 0, 92,  66, 48}, 28, 1, FX(12,18, 32, 46), PAT(4)},
    {"E-CHAR FUZZ ANDEAN",    {WG_ECHAR,  92, 100, 48,  78,  92, 112, 32}, { 2, 90,  62, 54}, 24, 0, FX(14,26, 34, 52), PAT(3)},
    {"E-CHAR REPIQUE LIVE",   {WG_ECHAR, 112,  54, 28, 104,  98,  52, 42}, { 0, 88,  96, 42}, 26, 0, FX(2, 20, 22, 42), PAT(3)},
    {"E-CHAR RONROCO OCTAVE", {WG_ECHAR,  86,  72, 74,  76, 112,  62, 46}, { 0, 86,  44, 54}, 20, 0, FX(4, 22, 28, 56), PAT(5)},
    {"E-CHAR SUSTAINIAC BOW", {WG_ECHAR,  84, 118, 60,  94,  96, 116, 104},{18, 96, 118, 76}, 22, 1, FX(8, 32, 40, 68), PAT(5)},
    /* 125..129: v5.34 City Pop & Nu Metal Guitars / Basses (+5 -> 130 total) */
    {"CITY POP JC120 GTR",    {WG_EGTR,   98,  16, 62, 104,  58,  18, 22}, { 0, 72,  34, 42}, 24, 0, FX(0, 46, 22, 40), PAT(3)},
    {"CITY POP SLAP BASS",    {WG_EGTR,  118,  26, 24,  96,  64,  28, 14}, { 0, 58,  22, 20}, 32, 1, FX(4, 12,  4, 12), PAT(2)},
    {"NU METAL 7STR DROP-A",  {WG_EGTR,  124, 114, 14,  84,  88, 118, 10}, { 0, 66,  28, 18}, 34, 0, FX(14, 4,  8, 18), PAT(1)},
    {"DEFTONES CHORUS CLEAN", {WG_EGTR,   88,  22, 46,  92,  76,  24, 28}, { 4, 88,  52, 68}, 22, 0, FX(0, 44, 38, 72), PAT(5)},
    {"NU METAL CLANK BASS",   {WG_EGTR,  122,  52, 12, 116,  54,  96, 10}, { 0, 56,  20, 18}, 34, 1, FX(10, 0,  4, 12), PAT(2)},
};

typedef struct {
    uint8_t tech;
    uint8_t pick_pos;
    uint8_t depth;
} wg_preset_artic_t;

static const wg_preset_artic_t WG_PRESET_ARTIC[5] = {
    { SART_RASGUEO,     24u, 118u }, /* 108: FLAMENCO RASGUEO */
    { SART_PALM_MUTE,   14u, 122u }, /* 109: DJENT PALM MUTE */
    { SART_PINCH_HARM,  18u, 120u }, /* 110: SHRED PINCH LEAD */
    { SART_NAT_HARM,    82u, 116u }, /* 111: BELL HARMONICS GTR */
    { SART_SLIDE_GLISS, 54u, 114u }, /* 112: DELTA SLIDE BLUES */
};

static void wg_apply_preset(uint32_t ti, uint32_t pi)
{
    ti %= NTRK;
    ul_sartic_ensure_init(ti);
    if (pi >= 108u && pi < 113u) {
        const wg_preset_artic_t *ex = &WG_PRESET_ARTIC[pi - 108u];
        ul_sartic_set_cfg(ti, ex->tech, ex->pick_pos, ex->depth,
                          SART_FLAG_LATCH | SART_FLAG_AT_PM | SART_FLAG_MW_PINCH);
    } else if (pi == 122u) { /* E-CHAR REPIQUE LIVE */
        ul_sartic_set_cfg(ti, SART_TREM_DEAD, 28u, 112u,
                          SART_FLAG_LATCH | SART_FLAG_AT_PM | SART_FLAG_MW_PINCH);
    } else if (pi == 127u) { /* NU METAL 7STR DROP-A */
        ul_sartic_set_cfg(ti, SART_PALM_MUTE, 14u, 108u,
                          SART_FLAG_LATCH | SART_FLAG_AT_PM | SART_FLAG_MW_PINCH);
    } else {
        ul_sartic_cfg[ti].tech = SART_PICK_ALT;
        ul_sartic_cfg[ti].pick_pos = 48u;
        ul_sartic_cfg[ti].depth = 96u;
        ul_sartic_cfg[ti].pick_override = 0u;
        ul_sartic_cfg[ti].oneshot = 0u;
        ul_sartic_cfg[ti].flags = SART_FLAG_LATCH | SART_FLAG_AT_PM | SART_FLAG_MW_PINCH;
    }
}

static const engine_t ENG_PHYS2 = {
    .name = "PHYS 2",
    .page_title = {"WAVEGUIDE", "BODY / SYM"},
    .edit = {
        {"MODEL", F_ENUM, 0, WG_MOD_N - 1, WG_PLK, N_WG_MODEL, 0},
        {"EXCT",  F_PCT,  0, 127, 80, 0, 0},
        {"DISP",  F_PCT,  0, 127, 24, 0, 0},
        {"POS",   F_PCT,  0, 127, 32, 0, 0},
        {"DAMP",  F_PCT,  0, 127, 92, 0, 0},
        {"TIMB",  F_PCT,  0, 127, 48, 0, 0},
        {"BODY",  F_PCT,  0, 127, 64, 0, 0},
        {"SYMP",  F_PCT,  0, 127, 24, 0, 0},
    },
    .presets = PHYS2_PRESETS,
    .npresets = NELEM(PHYS2_PRESETS),
    .knob = {P_E1, P_E4, P_E6, P_E7},
    .poly = WG_POLY,
    .keep = 0,
    .note_on = wg_note_on,
    .render = wg_render,
    .mem = (uint16_t)sizeof(wg_mem_t),
    .post = wg_post,
};

#endif /* UNLEASHED_ENG_WGUIDE_C */
