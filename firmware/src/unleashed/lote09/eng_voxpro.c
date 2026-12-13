/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 * Engine #52 VOX PRO (FOF) — Lote C (v0.27):
 *   Extended Formant & FOF (Fonction d'Onde Formantique) Vocal Tract Synthesizer
 *   11 Distinct Vocal Tracts (SOPRAN..SPECTR),
 *   5-Formant Continuous Vowel Morphing, Diphthong Attack Glide, Nasal Antiresonance,
 *   Consonant/Plosive Onset, Subharmonic Throat Growl & Ensemble Choir. */
#ifndef UNLEASHED_ENG_VOXPRO_C
#define UNLEASHED_ENG_VOXPRO_C

#define VXP_POLY 12u
enum {
    VXT_SOPR = 0, VXT_ALTO, VXT_TENR, VXT_BASS, VXT_CHLD, VXT_ROBT, VXT_CYBG,
    VXT_BARITN, VXT_CONTRL, VXT_MONSTR, VXT_SPECTR,
    VXT_N
};
static const char *const N_VXP_TRACT[VXT_N] = {
    "SOPRAN", "ALTO", "TENOR", "BASS", "CHILD", "ROBOT", "CYBRG",
    "BARITN", "CONTRL", "MONSTR", "SPECTR"
};

/* 8 cardinal/color vowel targets: F1..F5 center freqs (Hz) & relative Q */
static const uint16_t VXP_F[8][5] = {
    { 730, 1090, 2440, 3400, 4400 }, /* 0 AA (Father) */
    { 660, 1720, 2410, 3500, 4500 }, /* 1 AE (Cat)    */
    { 530, 1840, 2480, 3500, 4450 }, /* 2 EH (Bed)    */
    { 270, 2290, 3010, 3700, 4600 }, /* 3 IY (See)    */
    { 570,  840, 2410, 3300, 4200 }, /* 4 OH (More)   */
    { 300,  870, 2240, 3200, 4150 }, /* 5 OO (Moon)   */
    { 640, 1190, 2390, 3400, 4350 }, /* 6 AH (Cup)    */
    { 440, 1020, 2240, 3350, 4250 }, /* 7 ER (Bird)   */
};

/* Per-tract formant frequency scaling Q8 (256 = 1.0x), bandwidth scaling Q8, and open quotient Q16 */
static const uint16_t VXP_TRACT_SCL[VXT_N] = {
    300u, 274u, 248u, 218u, 336u, 256u, 358u,
    232u, 260u, 172u, 316u
};
static const uint16_t VXP_TRACT_BW[VXT_N]  = {
    244u, 256u, 260u, 268u, 236u, 144u, 132u,
    264u, 262u, 304u, 118u
};
static const uint16_t VXP_TRACT_OQ[VXT_N]  = {
    38000u, 35400u, 31500u, 27600u, 40600u, 24000u, 21000u,
    29400u, 33800u, 23600u, 43600u
};
static const uint16_t VXP_BASE_BW[5]     = { 68u, 96u, 138u, 200u, 280u };

/* Simper trapezoidal SVF bandpass coefficients (Q13) for center freq hz and bandwidth bw_hz */
static inline void vxp_svf_coef(int32_t hz, int32_t bw_hz, int32_t *a1, int32_t *a2, int32_t *a3, int32_t *kq)
{
    int32_t f = clamp(hz, 90, (int32_t)(FS / 2 - 600));
    uint32_t ph_f = (uint32_t)(((uint64_t)(uint32_t)f << 31) / (uint32_t)FS);
    int32_t s = sine_i(ph_f);
    int32_t c = sine_i(ph_f + 0x40000000u);
    int32_t g = c > 256 ? ((s << 12) + (c >> 1)) / c : 16384;
    int32_t k = clamp((bw_hz << 12) / f, 120, 4096);
    int32_t den = 4096 + ((g * (g + k)) >> 12);
    *kq = k;
    *a1 = (int32_t)((4096u << 13) / (uint32_t)den);
    *a2 = (*a1 * g) >> 12;
    *a3 = (*a2 * g) >> 12;
}

/* Zero-DC Fant LF glottal derivative pulse with dynamic return phase ta (Q32) & anti-aliased closure */
static inline int32_t vxp_glottal_pulse(uint32_t ph, uint32_t inc, uint32_t te, uint32_t tp,
                                        uint32_t ta, int32_t rp, int32_t rn)
{
    int32_t e;
    int32_t abrupt_q15 = (ta <= inc) ? 32767
                       : (ta < (inc << 2) ? (int32_t)(((uint64_t)((inc << 2) - ta) * 32767u) / (3u * (inc ? inc : 1u))) : 0);
    if (ph < tp) {
        e = (sine_i(((ph >> 16) * (uint32_t)rp) << 1) * 17644) >> 15;
    } else if (ph < te) {
        e = -sine_i(((ph - tp) >> 16) * (uint32_t)rn);
    } else if (ta > 0u && ph - te < ta) {
        uint32_t rem = ta - (ph - te);
        uint32_t u = (uint32_t)(((uint64_t)rem << 15) / ta);
        e = -(int32_t)(((uint64_t)u * u) >> 15);
    } else {
        e = 0;
    }
    return e + ((blep(ph - te, inc) * abrupt_q15) >> 16);
}

typedef struct {
    int32_t  s1[5], s2[5];       /* 5 parallel Simper SVF formant resonators */
    int32_t  prev_a1[5], prev_a2[5], prev_a3[5], prev_kq[5];
    int32_t  nas_s1, nas_s2;     /* nasal pole resonance */
    int32_t  choir_s1, choir_s2; /* stereo choir formant side resonator */
    int32_t  choir_lp;           /* stereo choir glottal tilt state */
    int32_t  fof_e1, fof_e2;     /* FOF damped sine envelopes */
    uint32_t fof_p1, fof_p2;     /* FOF carrier phases */
    uint32_t sub_ph, vib_ph;
    int32_t  dip_q12;            /* diphthong attack glide countdown 4096 -> 0 */
    int32_t  cons_env;           /* consonant burst decay envelope */
    int32_t  br_lp;              /* pink-tilted aspiration 1-pole state */
    uint32_t rng;
    uint8_t  svf_primed;
} vxp_vst_t;

static vxp_vst_t vxp_vst[NTRK][VXP_POLY] __attribute__((section(".pool")));

static inline uint32_t vxp_rng(uint32_t *s)
{
    uint32_t x = *s ? *s : 0x71D34B9Au;
    x ^= x << 13; x ^= x >> 17; x ^= x << 5;
    *s = x;
    return x;
}

static void vxp_note_on(track_t *t, voice_t *v)
{
    uint32_t ti = (uint32_t)(t - trk) % NTRK;
    uint32_t vi = (uint32_t)(v - t->v);
    if (vi >= VXP_POLY) return;
    vxp_vst_t *st = &vxp_vst[ti][vi];
    uint32_t k;
    for (k = 0; k < 5u; k++) st->s1[k] = st->s2[k] = 0;
    st->nas_s1 = st->nas_s2 = 0;
    st->choir_s1 = st->choir_s2 = st->choir_lp = 0;
    st->svf_primed = 0u;
    st->fof_e1 = st->fof_e2 = 32767;
    st->fof_p1 = st->fof_p2 = 0u;
    st->dip_q12 = t->p[P_E2] ? 4096 : 0;
    st->cons_env = t->p[P_E5] * 256;
    st->br_lp = 0;
    st->rng = (v->age * 1664525u) ^ ((uint32_t)v->note * 2654435761u) ^ 0x55AA1357u;
    if (!v->env && !v->env_out) {
        v->ph[0] = v->ph[1] = v->ph[2] = 0u;
        v->s[0] = 0;
        v->s[1] = 0;
    }
}

static void vxp_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    uint32_t ti = (uint32_t)(t - trk) % NTRK;
    uint32_t vi = (uint32_t)(v - t->v);
    if (vi >= VXP_POLY) return;
    vxp_vst_t *st = &vxp_vst[ti][vi];

    int tract = clamp(t->p[P_E0], 0, VXT_N - 1);
    /* P_E1 VOWEL (0..127) with bipolar SHAPE modulation around center 64 */
    int32_t vow_base = clamp(t->p[P_E1] + ((m->shape >> 8) - 64), 0, 127);
    int32_t glide_p = clamp(t->p[P_E2], 0, 127);
    int32_t nasal = clamp(t->p[P_E3], 0, 127);
    int32_t fshft = clamp(t->p[P_E4] + ((m->cutoff >> 8) - 64) / 2, 0, 127);
    int32_t cons_p = clamp(t->p[P_E5], 0, 127);
    int32_t growl = clamp(t->p[P_E6], 0, 127);
    int32_t choir = clamp(t->p[P_E7], 0, 127);

    /* Diphthong sweep: glides from contrasting vowel at onset and settles cleanly onto vow_base */
    if (st->dip_q12 > 0) {
        int32_t d = 127 - glide_p;
        int32_t step = 8 + ((d * d) >> 5);
        st->dip_q12 = st->dip_q12 > step ? st->dip_q12 - step : 0;
    }
    int32_t dip_off = (st->dip_q12 * (12 + (glide_p * 44 >> 7))) >> 12;
    int32_t vpos = clamp(vow_base + (vow_base > 64 ? -dip_off : dip_off), 0, 127);

    /* Interpolate F1..F5 across 8 cardinal vowels */
    int32_t v_q8 = (vpos * (7 << 8)) / 127;
    uint32_t idx0 = (uint32_t)clamp(v_q8 >> 8, 0, 6);
    int32_t frac = v_q8 & 255;

    /* Tract scale x Formant Shift multiplier (Q8) */
    uint32_t tract_scl = VXP_TRACT_SCL[tract];
    uint32_t shft_q8 = 160u + ((uint32_t)fshft * 192u) / 127u; /* ~0.625x .. 1.38x */
    uint32_t total_scl = (tract_scl * shft_q8) >> 8;
    int32_t bw_scl = (int32_t)VXP_TRACT_BW[tract];
    int32_t f0_hz = (int32_t)(((uint64_t)m->inc * (uint32_t)FS) >> 32);

    int32_t fa1[5], fa2[5], fa3[5], fkq[5];
    int32_t f_hz_tab[2] = { 500, 1200 };
    uint32_t k, i;
    for (k = 0; k < 5u; k++) {
        int32_t f_hz = ((int32_t)VXP_F[idx0][k] * (256 - frac) + (int32_t)VXP_F[idx0 + 1u][k] * frac) >> 8;
        int32_t scaled_hz = clamp((f_hz * (int32_t)total_scl) >> 8, 160, (int32_t)(FS / 2 - 600));
        if (k == 0u && scaled_hz < f0_hz + (f0_hz >> 4))
            scaled_hz = clamp(f0_hz + (f0_hz >> 4), 160, (int32_t)(FS / 2 - 600));
        if (k < 2u) f_hz_tab[k] = scaled_hz;
        int32_t bw_hz = clamp(((int32_t)VXP_BASE_BW[k] * bw_scl) >> 8, 28, 600);
        vxp_svf_coef(scaled_hz, bw_hz, &fa1[k], &fa2[k], &fa3[k], &fkq[k]);
    }
    int32_t na1, na2, na3, nkq;
    int32_t eff_nasal = (tract == VXT_MONSTR) ? clamp(nasal + 44, 0, 127) : nasal;
    vxp_svf_coef((tract == VXT_MONSTR) ? 185 : 275, (tract == VXT_MONSTR) ? 95 : 75, &na1, &na2, &na3, &nkq);

    /* FOF carrier increments (exact uint64 phase inc for F1 & F2) */
    uint32_t fof_inc1 = (uint32_t)(((uint64_t)(uint32_t)f_hz_tab[0] << 32) / FS);
    uint32_t fof_inc2 = (uint32_t)(((uint64_t)(uint32_t)f_hz_tab[1] << 32) / FS);

    /* Fant LF glottal source parameters (oq & return-phase ta driven by velocity & effort) */
    int32_t effort_q8 = ((int32_t)v->vel * 160 + ((m->envq15 * 96) >> 15)) >> 7;
    int32_t oq = (int32_t)VXP_TRACT_OQ[tract] - growl * 55 - ((effort_q8 - 128) * 28);
    oq = clamp(oq, 18000, 52000);
    int32_t ta_q16 = clamp(6200 - effort_q8 * 22 + cons_p * 34 - growl * 16, 256, 11000);
    if (tract == VXT_ROBT || tract == VXT_CYBG)
        ta_q16 = 256;
    else if (tract == VXT_SPECTR)
        ta_q16 = clamp(ta_q16 + 2400, 1200, 12000);
    uint32_t te = (uint32_t)oq << 16;
    uint32_t ta = (uint32_t)ta_q16 << 16;
    if (te + ta > 0xFA000000u)
        ta = 0xFA000000u - te;
    uint32_t tp = (te >> 8) * 166u;
    int32_t rp = (int32_t)((1u << 30) / ((tp >> 16) | 1u));
    int32_t rn = (int32_t)((1u << 30) / (((te - tp) >> 16) | 1u));
    int32_t tilt = (tract == VXT_ROBT || tract == VXT_CYBG) ? 12800
                 : (tract == VXT_MONSTR) ? clamp(3600 + growl * 56 + (fshft - 64) * 20, 2200, 12000)
                 : (tract == VXT_SPECTR) ? clamp(1500 + (fshft - 64) * 18, 1000, 6800)
                 : clamp(2000 + growl * 52 + (fshft - 64) * 20 + (cons_p > 40 ? (cons_p - 40) * 16 : 0), 1400, 11200);
    int32_t gv = cons_p >= 112 ? 0
               : (cons_p > 76 ? clamp(32767 - (cons_p - 76) * (cons_p - 76) * 26, 0, 32767) : 32767);
    int32_t lp = clamp(v->s[0], -32768, 32768);
    uint32_t rob_ph = (uint32_t)v->s[1];
    uint32_t rob_inc = (tract == VXT_ROBT)   ? (uint32_t)(((uint64_t)96u << 32) / FS)
                     : (tract == VXT_MONSTR) ? (uint32_t)(((uint64_t)34u << 32) / FS)
                     : (tract == VXT_SPECTR) ? (uint32_t)(((uint64_t)4u  << 32) / FS)
                     : (uint32_t)(((uint64_t)210u << 32) / FS);

    /* Pitch + built-in vocal vibrato from CHOIR */
    uint32_t vib_inc = (uint32_t)(520000 + choir * 2400);
    int32_t det1 = 2 + ((choir * 28) >> 7);
    int32_t *vside = ul_voice_side_ptr();
    uint32_t inv_n_q15 = n ? (32768u / n) : 32768u;
    if (!st->svf_primed) {
        for (k = 0; k < 5u; k++) {
            st->prev_a1[k] = fa1[k];
            st->prev_a2[k] = fa2[k];
            st->prev_a3[k] = fa3[k];
            st->prev_kq[k] = fkq[k];
        }
        st->svf_primed = 1u;
    }

    for (i = 0; i < n; i++) {
        int32_t t_sm = (int32_t)(((i + 1u) * inv_n_q15));
        if (t_sm > 32768) t_sm = 32768;
        st->vib_ph += vib_inc;
        int32_t vsin = sine_i(st->vib_ph);
        int32_t vmod_d = (vsin * choir) >> 12;
        uint32_t inc = (uint32_t)clamp((int32_t)m->inc + ((int32_t)(m->inc >> 8) * vmod_d >> 6), 1024, 1 << 30);

        uint32_t prev_ph = v->ph[0];
        v->ph[0] += inc;
        v->ph[1] += inc + (uint32_t)((int32_t)(inc >> 11) * det1);
        v->ph[2] += inc - (uint32_t)((int32_t)(inc >> 11) * det1);
        st->sub_ph += (inc >> 1);
        rob_ph += rob_inc;

        /* Retrigger FOF wavelets synchronously with fundamental pitch cycle */
        if (v->ph[0] < prev_ph) {
            st->fof_e1 = 32767;
            st->fof_e2 = 32767;
            st->fof_p1 = 0u;
            st->fof_p2 = 0u;
        }
        st->fof_p1 += fof_inc1;
        st->fof_p2 += fof_inc2;
        st->fof_e1 = (st->fof_e1 * 16260) >> 14;
        st->fof_e2 = (st->fof_e2 * 16140) >> 14;

        /* Zero-DC Fant LF glottal source (+ detuned choir pair, stereo side diff) */
        int32_t e0 = vxp_glottal_pulse(v->ph[0], inc, te, tp, ta, rp, rn);
        int32_t e_side = 0;
        if (choir > 0) {
            int32_t e1 = vxp_glottal_pulse(v->ph[1], inc, te, tp, ta, rp, rn);
            int32_t e2 = vxp_glottal_pulse(v->ph[2], inc, te, tp, ta, rp, rn);
            int32_t ch_mix = (e1 + e2) >> 1;
            e0 = ((e0 * (256 - choir)) + (ch_mix * choir)) >> 8;
            e_side = ((e1 - e2) * choir) >> 8;
        }
        lp += ((e0 - lp) * tilt) >> 14;
        st->choir_lp += ((e_side - st->choir_lp) * tilt) >> 14;
        int32_t glot = lp;
        if (tract == VXT_ROBT) {
            int32_t buzz = osc_pulse(v->ph[0], inc, 0x48000000u);
            int32_t rmod = (buzz * sine_i(rob_ph)) >> 15;
            glot = (glot >> 2) + (buzz >> 1) + (rmod >> 2);
        } else if (tract == VXT_CYBG) {
            int32_t saw = osc_saw(v->ph[0], inc);
            int32_t rmod = (saw * sine_i(rob_ph)) >> 15;
            glot = (glot >> 1) + (saw >> 2) + (rmod >> 1);
        } else if (tract == VXT_MONSTR) {
            /* Chest growl asymmetry + ventricular subharmonic diplophonia */
            glot = glot > 0 ? glot + (glot >> 2) : (glot * 3) >> 2;
            int32_t diplo = (sine_i(st->sub_ph) * (16384 + (sine_i(rob_ph) >> 1))) >> 15;
            glot = clamp(glot + ((diplo * (56 + growl)) >> 8), -48000, 48000);
        }
        glot = (glot * gv) >> 15;

        /* Subharmonic vocal-fry growl */
        if (growl > 0) {
            int32_t sub = (osc_saw(st->sub_ph, inc >> 1) * 3) >> 2;
            glot += (sub * ((tract == VXT_MONSTR) ? (growl + 32) : growl)) >> 8;
        }
        /* Consonant/plosive + pink-tilted breath aspiration noise */
        int32_t raw_nz = (int32_t)(vxp_rng(&st->rng) & 0xFFFFu) - 32768;
        st->br_lp += (raw_nz - st->br_lp) >> 1;
        if (st->cons_env > 16) {
            st->cons_env = (st->cons_env * 16180) >> 14;
            glot += (raw_nz * st->cons_env) >> 14;
        }
        if (cons_p > 12) {
            int32_t br_lvl = cons_p <= 80 ? (cons_p - 12) : (68 + (cons_p - 80) * 8);
            if (!gv)
                br_lvl = 1450 + (cons_p - 112) * 35;
            glot += (st->br_lp * br_lvl) >> 9;
        }
        if (tract == VXT_SPECTR) {
            /* Airy high-band spectral whisper halo */
            int32_t air_nz = raw_nz - st->br_lp;
            glot += (air_nz * (24 + (cons_p >> 1))) >> 9;
        }

        /* Parallel 5-formant Simper SVF vocal tract bank with per-sample smoothing */
        int32_t form_sum = 0, form_side = 0;
        static const int32_t F_WT[5] = { 13, 10, 7, 3, 1 };
        int32_t x_in = glot >> 2;
        for (k = 0; k < 5u; k++) {
            int32_t a1 = st->prev_a1[k] + (((fa1[k] - st->prev_a1[k]) * t_sm) >> 15);
            int32_t a2 = st->prev_a2[k] + (((fa2[k] - st->prev_a2[k]) * t_sm) >> 15);
            int32_t a3 = st->prev_a3[k] + (((fa3[k] - st->prev_a3[k]) * t_sm) >> 15);
            int32_t kq = st->prev_kq[k] + (((fkq[k] - st->prev_kq[k]) * t_sm) >> 15);
            int32_t v3 = x_in - st->s2[k];
            int32_t v1 = (a1 * st->s1[k] + a2 * v3) >> 13;
            int32_t v2 = st->s2[k] + ((a2 * st->s1[k] + a3 * v3) >> 13);
            st->s1[k] = clamp(2 * v1 - st->s1[k], -160000, 160000);
            st->s2[k] = clamp(2 * v2 - st->s2[k], -160000, 160000);
            int32_t bp = (v1 * kq) >> 12;
            if (k == 0u && eff_nasal > 0)
                bp = (bp * (256 - ((eff_nasal * 96) >> 7))) >> 8; /* nasal antiresonant F1 dip */
            int32_t fw = (bp * F_WT[k]) >> 4;
            form_sum += fw;
            if (k == 1u) form_side -= fw >> 2;
            else if (k == 2u) form_side += fw >> 2;
            else if (k == 3u) form_side -= fw >> 1;
        }

        int32_t fof1 = (sine_i(st->fof_p1) * st->fof_e1) >> 17;
        int32_t fof2 = (sine_i(st->fof_p2) * st->fof_e2) >> 18;
        int32_t fof_mix = (((fof1 + fof2) >> 1) * gv) >> 15;
        if (tract == VXT_BARITN)
            fof_mix += (fof1 * gv) >> 17;
        else if (tract == VXT_CONTRL)
            fof_mix += (fof1 * gv) >> 18;
        else if (tract == VXT_SPECTR) {
            int32_t shim = (sine_i(rob_ph) + 32768) >> 1;
            int32_t fof_hi = (sine_i(st->fof_p2 * 2u) * st->fof_e2) >> 18;
            fof_mix += (((fof_hi * shim) >> 15) * gv) >> 15;
        }
        int32_t out_v = form_sum + fof_mix;

        int32_t side_v = ((vi & 1u) ? -form_side : form_side);
        if (choir > 0) {
            int32_t cx = (st->choir_lp * gv) >> 17;
            int32_t cv3 = cx - st->choir_s2;
            int32_t cv1 = (fa1[1] * st->choir_s1 + fa2[1] * cv3) >> 13;
            int32_t cv2 = st->choir_s2 + ((fa2[1] * st->choir_s1 + fa3[1] * cv3) >> 13);
            st->choir_s1 = clamp(2 * cv1 - st->choir_s1, -160000, 160000);
            st->choir_s2 = clamp(2 * cv2 - st->choir_s2, -160000, 160000);
            side_v += ((cv1 * fkq[1]) >> 12);
        }

        /* Nasal / pharyngeal pole */
        if (eff_nasal > 0) {
            int32_t nv3 = x_in - st->nas_s2;
            int32_t nv1 = (na1 * st->nas_s1 + na2 * nv3) >> 13;
            int32_t nv2 = st->nas_s2 + ((na2 * st->nas_s1 + na3 * nv3) >> 13);
            st->nas_s1 = clamp(2 * nv1 - st->nas_s1, -160000, 160000);
            st->nas_s2 = clamp(2 * nv2 - st->nas_s2, -160000, 160000);
            out_v += (((nv1 * nkq) >> 12) * eff_nasal) >> 7;
        }
        out_v = soft_knee((out_v * 11) >> 2, 19000);
        side_v = soft_knee((side_v * (6 + (choir >> 4))) >> 2, 19000);
        out[i] += voice_amp(out_v, m, i) << 1;
        vside[i] = voice_amp(side_v, m, i) << 1;
    }
    for (k = 0; k < 5u; k++) {
        st->prev_a1[k] = fa1[k];
        st->prev_a2[k] = fa2[k];
        st->prev_a3[k] = fa3[k];
        st->prev_kq[k] = fkq[k];
    }
    ul_voice_side_commit();
    v->s[0] = lp;
    v->s[1] = (int32_t)rob_ph;
}

static const preset_t VOXPRO_PRESETS[] = {
    /* TRACT, VOWEL, GLIDE, NASAL, FSHFT, CONS, GROWL, CHOIR | {A D S R}, fenv, mono, FX */
    {"INIT",      {VXT_ALTO,   0,  8, 12, 64, 12,  0, 24}, {12, 82, 114, 48}, 18, 0, FX(0,  0,  0,  0), PAT(5)},
    {"SOPR ARIA", {VXT_SOPR,  10, 32,  8, 72, 12,  0, 54}, {24, 88, 120, 62}, 22, 0, FX(0, 22, 24, 62), PAT(5)},
    {"CATHDRAL",  {VXT_ALTO,  82, 20, 20, 60, 14,  4, 108},{44, 96, 122, 78}, 16, 0, FX(0, 38, 30, 82), PAT(5)},
    {"GREGO BAS", {VXT_BASS,  76, 12, 26, 50, 16, 22, 72}, {36, 94, 118, 68}, 14, 0, FX(0, 18, 22, 72), PAT(5)},
    {"BOY CHOIR", {VXT_CHLD,  36, 24, 10, 78, 14,  0, 92}, {20, 86, 118, 58}, 20, 0, FX(0, 28, 20, 68), PAT(5)},
    {"ALTO SOUL", {VXT_ALTO,   6, 48, 18, 62, 20,  8, 44}, {16, 80, 112, 46}, 24, 0, FX(0, 16, 18, 44), PAT(4)},
    {"THRT TUVA", {VXT_BASS, 122, 24, 68, 56, 24, 108, 16},{22, 88, 122, 48}, 18, 1, FX(6, 12, 26, 56), PAT(5)},
    {"MONGOL OT", {VXT_TENR,  54, 18, 96, 82, 16, 28, 14}, {26, 90, 120, 52}, 20, 1, FX(4, 14, 28, 60), PAT(4)},
    {"ROBOT KRF", {VXT_ROBT,  36,  0, 32, 66, 24, 32,  6}, { 0, 74, 116, 24}, 26, 0, FX(4, 18, 24, 36), PAT(13)},
    {"CYBORG LD", {VXT_CYBG,  54, 64, 44, 84, 34, 52, 24}, { 4, 78, 114, 32}, 32, 1, FX(8, 20, 28, 42), PAT(4)},
    {"TALKBOX 2", {VXT_TENR,  14, 114, 20, 72, 46, 44, 10},{ 6, 72, 108, 30}, 36, 1, FX(14, 12, 16, 28), PAT(1)},
    {"VOWL BASS", {VXT_BASS,  88, 92, 34, 46, 18, 72, 14}, { 0, 68,  98, 26}, 34, 1, FX(14,  8, 10, 20), PAT(1)},
    {"WHISP GHO", {VXT_SOPR,  74, 36, 12, 74, 118, 0, 72}, {44, 96, 112, 82}, 16, 0, FX(0, 28, 38, 76), PAT(5)},
    {"DIPHTH YA", {VXT_ALTO,   2, 118, 18, 68, 38, 4, 44}, { 8, 82, 116, 44}, 28, 0, FX(0, 20, 24, 48), PAT(3)},
    {"PLOSV PK",  {VXT_TENR,  18, 86, 22, 66, 86, 10, 24}, { 0, 74,  88, 34}, 26, 0, FX(0, 14, 26, 36), PAT(6)},
    {"AMEN PAD",  {VXT_SOPR,  92, 44, 16, 64, 14,  0, 110},{50, 98, 124, 84}, 14, 0, FX(0, 38, 32, 80), PAT(5)},
    {"GOSPEL CH", {VXT_ALTO,   2, 36, 24, 68, 18,  8, 98}, {18, 88, 120, 54}, 20, 0, FX(0, 34, 22, 60), PAT(5)},
    {"BULGAR TR", {VXT_SOPR,  34, 20, 82, 82, 26, 12, 52}, {10, 84, 122, 42}, 22, 0, FX(0, 18, 20, 52), PAT(4)},
    {"DARK MONK", {VXT_BASS,  96, 16, 46, 44, 16, 84, 84}, {46, 96, 120, 76}, 12, 0, FX(6, 24, 26, 72), PAT(5)},
    {"ANGEL HLO", {VXT_CHLD,  54, 32,  8, 86, 16,  0, 116},{40, 94, 122, 80}, 16, 0, FX(0, 36, 36, 80), PAT(5)},
    {"ALIEN OPR", {VXT_CYBG,  72, 92, 56, 94, 24, 32, 76}, {24, 86, 112, 64}, 28, 0, FX(0, 30, 40, 68), PAT(5)},
    {"BRSS VOX",  {VXT_TENR,  18, 28, 42, 60, 32, 44, 48}, {10, 78, 108, 40}, 30, 0, FX(10, 22, 18, 44), PAT(6)},
    {"VOCODROID", {VXT_ROBT,  74, 42, 58, 72, 64, 48, 22}, { 2, 70, 116, 28}, 24, 0, FX(6, 20, 26, 42), PAT(13)},
    {"SOLO TENR", {VXT_TENR,   6, 40, 18, 64, 18,  6, 42}, {18, 84, 118, 46}, 20, 1, FX(0, 16, 20, 50), PAT(4)},
    {"UL VXPDUO", {VXT_SOPR,  38, 34, 18, 72, 16,  6, 88}, {28, 90, 120, 64}, 22, 0, FX(0, 32, 28, 68), PAT(5)},
    {"UL FRMNTP", {VXT_ALTO,  14, 78, 24, 66, 22, 14, 96}, {32, 92, 122, 70}, 20, 0, FX(0, 30, 34, 72), PAT(5)},
    {"BARITN WL", {VXT_BARITN, 8, 34, 20, 62, 18, 10, 48}, {18, 86, 118, 48}, 20, 1, FX(0, 18, 22, 54), PAT(4)},
    {"BARIARIA",  {VXT_BARITN,68, 44, 16, 66, 16, 14, 72}, {22, 90, 120, 58}, 22, 0, FX(0, 26, 26, 66), PAT(5)},
    {"CONTRL OH", {VXT_CONTRL,74, 30, 16, 62, 16,  6, 56}, {24, 88, 120, 56}, 20, 0, FX(0, 24, 24, 62), PAT(5)},
    {"CONTRL CH", {VXT_CONTRL,14, 38, 22, 60, 18,  8,104}, {36, 94, 122, 72}, 18, 0, FX(0, 36, 28, 74), PAT(5)},
    {"BASSO PRO", {VXT_BASS,  72, 18, 28, 48, 16, 26, 64}, {26, 92, 120, 60}, 16, 0, FX(0, 20, 24, 68), PAT(8)},
    {"SOPR COLO", {VXT_SOPR,  38, 52, 10, 76, 14,  0, 68}, {16, 86, 118, 54}, 24, 1, FX(0, 24, 28, 66), PAT(4)},
    {"GREGO CHNT",{VXT_BARITN,78, 16, 24, 52, 14, 18, 96}, {44, 96, 122, 78}, 14, 0, FX(0, 32, 30, 86), PAT(5)},
    {"SPECTRAL",  {VXT_SPECTR,86, 46, 14, 72, 56,  0, 88}, {42, 94, 118, 82}, 18, 0, FX(0, 34, 42, 84), PAT(5)},
    {"PHANTM CH", {VXT_SPECTR,48, 60, 18, 68, 92,  0,112}, {52, 98, 116, 88}, 16, 0, FX(0, 40, 48, 90), PAT(5)},
    {"GORILLA",   {VXT_MONSTR,108,28, 42, 54, 42, 96, 22}, { 6, 82, 112, 38}, 24, 1, FX(6, 10, 18, 44), PAT(8)},
    {"ALIEN XEN", {VXT_MONSTR,52,108, 68, 96, 54, 68, 76}, {18, 86, 114, 62}, 30, 0, FX(4, 30, 44, 72), PAT(3)},
    /* Folded standout VOICE presets */
    {"CHOIR AAH", {VXT_ALTO,   0, 14, 12, 64, 18,  0, 74}, {44, 90, 118, 86}, 16, 0, FX(0, 56, 16, 78), PAT(5)},
    {"CHOIR OOH", {VXT_ALTO, 118, 16, 10, 60, 16,  0, 72}, {44, 90, 118, 88}, 14, 0, FX(0, 54, 16, 78), PAT(5)},
    {"VOX HUMNA", {VXT_TENR,  22, 24, 14, 66, 14,  6, 82}, {24, 90, 118, 64}, 18, 0, FX(0, 68, 20, 68), PAT(5)},
    {"WOW BASS",  {VXT_BASS, 108, 74, 24, 48, 12, 68,  8}, { 0, 74,  82, 28}, 32, 1, FX(10, 0, 10, 14), PAT(8)},
    {"TALKBOX",   {VXT_TENR,  96, 76, 20, 70, 32, 42, 12}, { 2, 72, 112, 36}, 34, 1, FX(14,12, 28, 30), PAT(1)},
};

static const engine_t ENG_VOXPRO = {
    .name = "VOX PRO",
    .page_title = {"FORMANT", "VOCAL PRO"},
    .edit = {
        {"TRACT", F_ENUM, 0, VXT_N - 1, VXT_ALTO, N_VXP_TRACT, 0},
        {"VOWEL", F_PCT,  0, 127, 16, 0, 0},
        {"GLIDE", F_PCT,  0, 127, 12, 0, 0},
        {"NASAL", F_PCT,  0, 127, 18, 0, 0},
        {"FSHFT", F_PCT,  0, 127, 64, 0, 0},
        {"CONS",  F_PCT,  0, 127, 16, 0, 0},
        {"GROWL", F_PCT,  0, 127,  0, 0, 0},
        {"CHOIR", F_PCT,  0, 127, 32, 0, 0},
    },
    .presets = VOXPRO_PRESETS,
    .npresets = NELEM(VOXPRO_PRESETS),
    .knob = {P_E1, P_E4, P_E2, P_E7},
    .poly = VXP_POLY,
    .keep = 0,
    .note_on = vxp_note_on,
    .render = vxp_render,
    .mem = 0u,
};

#endif /* UNLEASHED_ENG_VOXPRO_C */
