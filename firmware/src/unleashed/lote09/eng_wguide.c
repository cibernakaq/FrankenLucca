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

#define WG_POLY  16u
#define WG_DLEN  960u
#define WG_SYM_N 512u

enum { WG_BOW = 0, WG_JET, WG_PLK, WG_BAR, WG_OCARINA, WG_MOD_N };
static const char *const N_WG_MODEL[WG_MOD_N] = { "STRBOW", "AIRJET", "PLUCK+", "BARBEL", "OCARNA" };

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
    int32_t bar_s1[WG_BAR_MODES], bar_s2[WG_BAR_MODES];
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

static void wg_note_on(track_t *t, voice_t *v)
{
    uint32_t p = (uint32_t)(t - trk);
    wg_mem_t *wm = (wg_mem_t *)ENG_MEM(p);
    uint32_t vi = (uint32_t)(v - t->v);
    if (vi >= WG_POLY) return;
    wg_vst_t *st = &wm->vst[vi];
    int model = clamp(t->p[P_E0], 0, WG_MOD_N - 1);
    uint32_t i;

    st->rng = (v->age * 2654435761u) ^ ((uint32_t)v->note * 40503u) ^ 0xA55A1234u;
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
    if (model == WG_PLK || model == WG_BAR) {
        uint32_t pos = (uint32_t)clamp((t->p[P_E3] * (int32_t)ex_len) >> 8, 2, (int32_t)(ex_len - 1u));
        int32_t b_gain = (model == WG_PLK) ? (140 + ((t->p[P_E1] * 3) >> 2)) : (120 + ((t->p[P_E1] * 3) >> 2));
        int32_t prev = 0;
        for (i = 0; i < ex_len && i < WG_DLEN; i++) {
            int32_t nz = (int32_t)(wg_rng(&st->rng) & 0xFFFFu) - 32768;
            prev = prev + (((nz - prev) * (1000 + t->p[P_E1] * 14)) >> 12);
            int32_t shaped = prev - (i >= pos ? (prev >> 1) : 0);
            int32_t idx = (int32_t)st->wp - (int32_t)i;
            while (idx < 0) idx += (int32_t)WG_DLEN;
            wm->dl[vi][idx] = (int16_t)clamp((wm->dl[vi][idx] + ((shaped * b_gain) >> 8)), -18000, 18000);
        }
        int32_t imp = (11000 * b_gain) >> 7;
        for (i = 0; i < 4u; i++) st->bar_s1[i] += imp >> (i > 1u ? 1u : 0u);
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
    int32_t nz_sustain_g = 260 + exct * 3 + timb * 4;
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
        int32_t chiff_imp = ((nz_bp + (nz_w >> 2)) * chiff_env) >> 11;
        int32_t u_cav = v->gate
            ? ((nz_mod * (28 + (timb >> 2))) + (chiff_imp * (90 + exct)))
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

        /* Pure Helmholtz fundamental pressure + cavity-filtered edge-tone + breath/chiff air */
        int32_t air = (v->gate ? ((nz_mod * nz_sustain_g) >> 12) : ((nz_mod * 64) >> 12)) +
                      ((chiff_imp * (110 + exct)) >> 8);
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

static void wg_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    uint32_t p = (uint32_t)(t - trk);
    wg_mem_t *wm = (wg_mem_t *)ENG_MEM(p);
    uint32_t vi = (uint32_t)(v - t->v);
    if (vi >= WG_POLY) return;
    wg_vst_t *st = &wm->vst[vi];
    int16_t *dl = wm->dl[vi];

    int model = clamp(t->p[P_E0], 0, WG_MOD_N - 1);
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

    /* Exact fractional delay in Q8 from vmod pitch phase increment */
    uint32_t inc = m->inc ? m->inc : 65536u;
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
    /* One-pole loop lowpass: higher damp_p = brighter sustain */
    int32_t lp_g = 3600 + ((damp_p * 12000) / 127);
    if (lp_g > 15800) lp_g = 15800;
    /* Feedback decay: continuous models high while gate down; release attenuates cleanly */
    int32_t fb_q14 = (model == WG_BOW || model == WG_JET)
        ? (v->gate ? 16260 : 15600)
        : (16180 + (symp * 180) / 127);
    if (fb_q14 > 16360) fb_q14 = 16360;

    /* Bar/Bell modal ratios (4..8 modes interpolated marimba -> gamelan bell via timb) */
#if !defined(__PI32V2__)
    static const uint16_t MAR_R[8] = { 256u, 706u, 1383u, 2286u, 3412u, 4760u, 6330u, 8120u };
    static const uint16_t BEL_R[8] = { 256u, 512u,  624u,  986u, 1210u, 1580u, 1940u, 2410u };
#else
    static const uint16_t MAR_R[4] = { 256u, 706u, 1383u, 2286u }; /* 1.0, 2.756, 5.40, 8.93 Q8 */
    static const uint16_t BEL_R[4] = { 256u, 512u, 624u,  986u  }; /* 1.0, 2.0, 2.44, 3.85 Q8 */
#endif
    int32_t bar_g[WG_BAR_MODES], bar_q;
    uint32_t k, i;
    bar_q = 16320 - ((127 - damp_p) * 180) / 127;
    for (k = 0; k < WG_BAR_MODES; k++) {
        uint32_t ratio = ((uint32_t)MAR_R[k] * (127u - (uint32_t)timb) + (uint32_t)BEL_R[k] * (uint32_t)timb) / 127u;
        uint32_t mf = ((uint64_t)inc * ratio) >> 24; /* Q16 normalized */
        int32_t f = clamp((int32_t)(mf >> 2), 16, 11800);
        bar_g[k] = f;
    }

    uint32_t bridge_tap_q8 = (uint32_t)clamp((int32_t)((d_q8 * (uint32_t)(16 + pos_p)) >> 8), 2 << 8, ((int32_t)WG_DLEN - 4) << 8);
    /* WG_JET: pitch-tracked bandpass (~1.8x-2.8x f0) & 2-stage TIMB-scaled breath; WG_BOW: soft rosin LP */
    int32_t jet_hp_g = clamp((int32_t)((inc >> 15) + (inc >> 17)), 96, 7800);
    int32_t jet_lp_g = clamp((int32_t)(((inc >> 14) * (8 + (timb >> 5))) >> 3), 180, 11800);
    int32_t jet_t_curve = 6 + ((timb * timb) >> 7) + (timb >> 3);
    int32_t jet_nz_g = ((40 + exct) * jet_t_curve) >> 5;
    int32_t bow_lp_g = clamp(6000 + timb * 36 + exct * 12, 5600, 11800);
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
                int32_t rosin_nz = (st->nz_hp * (30 + timb + (exct >> 2))) >> 11;
                if (st->ex_rem > 0u) {
                    st->ex_rem--;
                    rosin_nz += (st->nz_lp * (16 + (exct >> 2))) >> 11;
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
            /* PLUCK+ and BAR/BEL smoothed tapered noise excitation during initial strike burst */
            if (st->ex_rem > 0u) {
                int32_t taper = (int32_t)(st->ex_rem > 32u ? 32u : st->ex_rem);
                st->ex_rem--;
                ex = (((nz * (24 + (exct >> 1))) >> 11) * taper) >> 5;
            }
            loop_s = softclip_adaa1(clamp(loop_s + ex, -48000, 48000), &st->adaa_loop);
        }

        dl[wp] = (int16_t)clamp(loop_s, -32000, 32000);
        wp = (wp + 1u) % WG_DLEN;

        int32_t dry = y_pick;
        if (model == WG_BAR) {
            /* Mix resonant bar/bell modal bank driven by waveguide impulse */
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
        }
        /* Healthy musical level normalization into host ADSR + ModMatrix ramp */
        dry = (dry * 3) >> 1;
        out[i] += voice_amp(softclip_adaa1(dry, &st->adaa_out), m, i);
    }
    st->wp = wp;
}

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
    /* Wooden/metallic body resonator modes + sympathetic tail */
#if !defined(__PI32V2__)
    static const int32_t B_G[6] = { 1600, 3700, 8100, 2350, 5600, 10800 };
    static const int32_t B_Q[6] = { 15400, 15100, 14600, 15250, 14800, 14100 };
#else
    static const int32_t B_G[3] = { 1600, 3700, 8100 };
    static const int32_t B_Q[3] = { 15400, 15100, 14600 };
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
            acc += (sy * symp) >> 7;
        }
        if (body) {
            int32_t b_sum = 0, k;
            for (k = 0; k < (int32_t)WG_BODY_MODES; k++) {
                int32_t b1 = wm->body_b1[k] + ((((acc >> 2) - wm->body_b2[k]) * B_G[k]) >> 14);
                int32_t b2 = wm->body_b2[k] + ((b1 * B_G[k]) >> 14);
                wm->body_b1[k] = clamp((b1 * B_Q[k]) >> 14, -32000, 32000);
                wm->body_b2[k] = clamp((b2 * B_Q[k]) >> 14, -32000, 32000);
                b_sum += (k < 3) ? wm->body_b1[k] : (wm->body_b1[k] >> 1);
            }
            acc = acc + ((b_sum * body) >> 8);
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
    {"CHARANGO TREMOLO",    {WG_PLK,     96, 32, 24, 104, 72,  84, 82}, { 0, 54,  14, 26}, 26, 0, FX(0, 22, 18, 36), PAT(3)},
    {"RONROCO BARITONE",    {WG_PLK,     78, 20, 56,  72, 46, 114, 88}, { 0, 78,  28, 46}, 18, 0, FX(0, 18, 22, 46), PAT(3)},
    {"BANDURRIA CUSQUENA",  {WG_PLK,    114, 58, 14, 116, 84,  66, 74}, { 0, 66,  18, 34}, 32, 0, FX(2, 28, 20, 40), PAT(13)},
    {"ARPA ANDINA PERU",    {WG_PLK,     70, 10, 48,  86, 36, 118, 66}, { 2, 86,  36, 64}, 16, 0, FX(0, 16, 28, 54), PAT(4)},
    {"CHILLADOR CHARANGO",  {WG_PLK,    120, 66, 10, 122, 96,  52, 72}, { 0, 58,  16, 30}, 34, 0, FX(4, 24, 16, 34), PAT(13)},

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
    {"SHONA MBIRA",         {WG_BAR,     90, 50, 34,  88, 82, 104, 68}, { 0, 74,  16, 54}, 20, 0, FX(2, 14, 24, 48), PAT(6)},
    {"GAMELAN GENDER",      {WG_BAR,     72, 64, 36, 108, 106, 68, 92}, { 2, 96,  24, 82}, 18, 0, FX(0, 28, 30, 64), PAT(7)},
    {"MONGOLIAN MORIN KHUUR", {WG_BOW,   94, 24, 30,  70, 62, 112, 64}, {34, 88, 120, 52}, 18, 1, FX(0, 12, 24, 58), PAT(4)},
    {"CHINESE XIAO FLUTE",  {WG_JET,     76, 20, 54,  68, 40,  72, 26}, {22, 80, 116, 46}, 14, 1, FX(0, 10, 28, 66), PAT(4)},
    {"IRISH TIN WHISTLE",   {WG_JET,     94, 16, 28, 114, 18,  38, 16}, { 4, 70, 118, 24}, 20, 0, FX(0, 12, 20, 44), PAT(5)},
};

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
