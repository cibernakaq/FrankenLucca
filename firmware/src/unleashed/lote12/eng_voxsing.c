/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 * Engine #54 VOX SING — Bilingual Text-to-Singing Formant & FOF Polyphonic Engine
 * Supports <= 60 char phrases from /data/text/*.txt, on-screen QWERTY editor, or .u1p presets. */
#ifndef UNLEASHED_ENG_VOXSING_C
#define UNLEASHED_ENG_VOXSING_C

#include "ul_sing_g2p.c"

static const char *const N_SING_LANG[SING_LANG_N] = {"ESPA", "ENGL"};
static const char *const N_SING_ADV[SING_ADV_N]   = {"SYLL", "WORD", "PHON", "AUTO"};

/* Vowel formant targets F1..F5 (Hz) matching SV_AA..SV_ER */
static const uint16_t SING_VF[SV_N][5] = {
    { 730, 1090, 2440, 3400, 4400 }, /* SV_AA */
    { 660, 1720, 2410, 3500, 4500 }, /* SV_AE */
    { 530, 1840, 2480, 3500, 4450 }, /* SV_EH */
    { 270, 2290, 3010, 3700, 4600 }, /* SV_IY */
    { 570,  840, 2410, 3300, 4200 }, /* SV_OH */
    { 300,  870, 2240, 3200, 4150 }, /* SV_OO */
    { 640, 1190, 2390, 3400, 4350 }, /* SV_AH */
    { 440, 1020, 1680, 3350, 4250 }, /* SV_ER (lowered F3) */
};

typedef struct {
    int32_t  s1[5], s2[5];
    int32_t  prev_a1[5], prev_a2[5], prev_a3[5], prev_kq[5];
    int32_t  nas_s1, nas_s2;
    int32_t  choir_s1, choir_s2, choir_lp;
    int32_t  fric_lp, fric_bp, fric_z;
    int32_t  fof_e1, fof_e2;
    uint32_t fof_p1, fof_p2;
    uint32_t sub_ph, vib_ph;
    int32_t  coart_q12;   /* 4096 -> 0 onset/diphthong transition */
    int32_t  cons_env;    /* onset consonant burst envelope */
    uint32_t smp_age;     /* samples elapsed since note-on */
    uint32_t auto_smp;    /* per-voice counter for WORD/AUTO advancement */
    uint8_t  unit_idx;
    uint8_t  coda_fired;
    uint8_t  svf_primed;
    uint32_t rng;
} sing_vst_t;

static sing_vst_t sing_vst[NTRK][UL_SING_POLY] __attribute__((section(".pool")));

static inline uint32_t sing_rng(uint32_t *s)
{
    uint32_t x = *s ? *s : 0x5A17C0D3u;
    x ^= x << 13; x ^= x >> 17; x ^= x << 5;
    *s = x;
    return x;
}

static uint8_t sing_pick_next_unit(uint32_t ti, uint32_t adv, int32_t *c_win_override)
{
    ul_sing_ensure_default(ti);
    const ul_sing_cfg_t *cfg = &ul_sing_cfg[ti];
    ul_sing_rt_t *rt = &ul_sing_rt[ti];
    uint32_t cnt = cfg->unit_cnt ? cfg->unit_cnt : 1u;

    /* Simultaneous chord synchronization (~25 ms): chords sing the same syllable together */
    if (rt->chord_win > 0u) {
        if (c_win_override) *c_win_override = 1;
        return (uint8_t)(rt->chord_unit % cnt);
    }

    uint8_t chosen = (uint8_t)(rt->cursor % cnt);
    if (adv == SING_ADV_WORD) {
        /* Advance cursor to start of next word for the subsequent trigger */
        uint32_t ncur = (chosen + 1u) % cnt, guard = 0u;
        while (guard++ < cnt && !(cfg->units[ncur].coda_flags & 32u))
            ncur = (ncur + 1u) % cnt;
        rt->cursor = (uint8_t)ncur;
    } else {
        rt->cursor = (uint8_t)((chosen + 1u) % cnt);
    }
    rt->chord_unit = chosen;
    rt->chord_win = 1100u; /* ~25 ms @ 44.1 kHz */
    rt->last_unit = chosen;
    return chosen;
}

static void sing_load_unit_voice(sing_vst_t *st, const ul_sing_unit_t *u, int32_t breath_p)
{
    uint8_t onset = u->onset;
    st->coart_q12 = 4096;
    if (onset == SC_NONE) st->cons_env = (breath_p * 64);
    else if (onset >= SC_F && onset <= SC_H) st->cons_env = 16000 + breath_p * 140; /* fricatives */
    else if (onset >= SC_P && onset <= SC_K) st->cons_env = 22000 + breath_p * 120; /* plosives */
    else if (onset >= SC_B && onset <= SC_G) st->cons_env = 14000 + breath_p * 90;  /* voiced stops */
    else st->cons_env = 8000 + breath_p * 70;                                        /* nasals/liquids */
}

static void sing_note_on(track_t *t, voice_t *v)
{
    uint32_t ti = (uint32_t)(t - trk) % NTRK;
    uint32_t vi = (uint32_t)(v - t->v);
    if (vi >= UL_SING_POLY) return;
    sing_vst_t *st = &sing_vst[ti][vi];
    uint32_t k;

    /* Sync knob language / mode edits before choosing syllable */
    ul_sing_cfg_t *cfg = &ul_sing_cfg[ti];
    uint8_t kl = (uint8_t)(clamp(t->p[P_E2], 0, SING_LANG_N - 1));
    if (cfg->text[0] && cfg->lang != kl) {
        cfg->lang = kl;
        ul_sing_reparse(ti);
    }
    uint8_t adv = (uint8_t)(clamp(t->p[P_E1], 0, SING_ADV_N - 1));
    cfg->adv_mode = adv;
    cfg->speed = (uint8_t)clamp(t->p[P_E3], 0, 127);

    int32_t in_chord = 0;
    uint8_t uidx = sing_pick_next_unit(ti, adv, &in_chord);

    for (k = 0; k < 5u; k++) st->s1[k] = st->s2[k] = 0;
    st->nas_s1 = st->nas_s2 = 0;
    st->choir_s1 = st->choir_s2 = st->choir_lp = 0;
    st->svf_primed = 0u;
    st->fric_lp = st->fric_bp = st->fric_z = 0;
    st->fof_e1 = st->fof_e2 = 32767;
    st->fof_p1 = st->fof_p2 = 0u;
    st->smp_age = 0u;
    st->auto_smp = 0u;
    st->unit_idx = uidx;
    st->coda_fired = 0u;
    st->rng = (v->age * 1664525u) ^ ((uint32_t)v->note * 2654435761u) ^ 0x39A17E21u;
    sing_load_unit_voice(st, &cfg->units[uidx % cfg->unit_cnt], clamp(t->p[P_E5], 0, 127));
    if (!v->env && !v->env_out) {
        v->ph[0] = v->ph[1] = v->ph[2] = 0u;
        v->s[0] = 0;
        v->s[1] = 0;
    }
    (void)in_chord;
}

static void sing_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    uint32_t ti = (uint32_t)(t - trk) % NTRK;
    uint32_t vi = (uint32_t)(v - t->v);
    if (vi >= UL_SING_POLY) return;
    sing_vst_t *st = &sing_vst[ti][vi];

    ul_sing_ensure_default(ti);
    ul_sing_cfg_t *cfg = &ul_sing_cfg[ti];
    int tract   = clamp(t->p[P_E0], 0, VXT_N - 1);
    uint8_t adv = (uint8_t)clamp(t->p[P_E1], 0, SING_ADV_N - 1);
    uint8_t kl  = (uint8_t)clamp(t->p[P_E2], 0, SING_LANG_N - 1);
    if (cfg->lang != kl) {
        cfg->lang = kl;
        ul_sing_reparse(ti);
    }
    int32_t spd    = clamp(t->p[P_E3], 0, 127);
    int32_t fshft  = clamp(t->p[P_E4] + ((m->cutoff >> 8) - 64) / 2, 0, 127);
    int32_t breath = clamp(t->p[P_E5], 0, 127);
    int32_t growl  = clamp(t->p[P_E6], 0, 127);
    int32_t choir  = clamp(t->p[P_E7], 0, 127);
    cfg->adv_mode = adv;
    cfg->speed = (uint8_t)spd;

    uint32_t ucnt = cfg->unit_cnt ? cfg->unit_cnt : 1u;
    if (st->unit_idx >= ucnt) st->unit_idx = 0u;

    /* WORD / AUTO intra-note syllable progression while gate stays down */
    st->smp_age += n;
    st->auto_smp += n;
    if (v->gate && (adv == SING_ADV_WORD || adv == SING_ADV_AUTO)) {
        uint32_t step_len = (uint32_t)clamp(26000 - spd * 165, 3600, 28000);
        if (st->auto_smp >= step_len) {
            st->auto_smp = 0u;
            uint32_t nxt = (uint32_t)st->unit_idx + 1u;
            if (adv == SING_ADV_AUTO) {
                st->unit_idx = (uint8_t)(nxt % ucnt);
                if (vi == 0u) ul_sing_rt[ti].last_unit = st->unit_idx;
                sing_load_unit_voice(st, &cfg->units[st->unit_idx], breath);
            } else if (nxt < ucnt && !(cfg->units[nxt].coda_flags & 32u)) {
                /* Still inside the same word */
                st->unit_idx = (uint8_t)nxt;
                if (vi == 0u) ul_sing_rt[ti].last_unit = st->unit_idx;
                sing_load_unit_voice(st, &cfg->units[st->unit_idx], breath);
            }
        }
    }

    const ul_sing_unit_t *ut = &cfg->units[st->unit_idx % ucnt];
    uint8_t coda = (uint8_t)(ut->coda_flags & 31u);

    /* Fire coda consonant puff briefly upon note-off release */
    if (!v->gate && !st->coda_fired && coda != SC_NONE) {
        st->coda_fired = 1u;
        st->cons_env = (coda >= SC_F && coda <= SC_H) ? (12000 + breath * 80) : 10000;
    }

    /* Advance coarticulation ramp 4096 -> 0 across diphthong / consonant-vowel glide */
    int32_t step_q = 45 + (spd * 2);
    if (st->coart_q12 > 0)
        st->coart_q12 = st->coart_q12 > step_q ? st->coart_q12 - step_q : 0;

    uint32_t v_from = ut->v1 % SV_N;
    uint32_t v_to   = (ut->v2 < SV_N) ? ut->v2 : v_from;
    /* Manual vowel bias via modulation matrix SHAPE destination */
    int32_t shp_bias = ((m->shape >> 8) - 64) >> 4;
    int32_t blend_q8 = ((4096 - st->coart_q12) >> 4); /* 0 -> 256 */

    uint32_t tract_scl = VXP_TRACT_SCL[tract];
    uint32_t shft_q8 = 160u + ((uint32_t)fshft * 192u) / 127u;
    uint32_t total_scl = (tract_scl * shft_q8) >> 8;
    int32_t bw_scl = (int32_t)VXP_TRACT_BW[tract];
    int32_t f0_hz = (int32_t)(((uint64_t)m->inc * (uint32_t)FS) >> 32);

    int32_t fa1[5], fa2[5], fa3[5], fkq[5];
    int32_t f_hz_tab[2] = { 500, 1200 };
    uint32_t k, i;
    for (k = 0; k < 5u; k++) {
        int32_t f0 = (int32_t)SING_VF[v_from][k];
        int32_t f1 = (int32_t)SING_VF[v_to][k];
        int32_t f_hz = ((f0 * (256 - blend_q8) + f1 * blend_q8) >> 8) + shp_bias * 25;
        /* Consonant locus pinch during initial attack (coart_q12 high): labials dip F2, R dips F3 */
        if (st->coart_q12 > 1024 && ut->onset != SC_NONE) {
            int32_t cg = (st->coart_q12 - 1024) >> 4; /* 0..192 */
            if (k == 0u) f_hz = (f_hz * (256 - cg) + 280 * cg) >> 8;
            if (k == 1u && (ut->onset == SC_P || ut->onset == SC_B || ut->onset == SC_M))
                f_hz = (f_hz * (256 - cg) + 750 * cg) >> 8;
            if (k == 2u && ut->onset == SC_R)
                f_hz = (f_hz * (256 - cg) + 1450 * cg) >> 8;
        }
        int32_t scaled_hz = clamp((f_hz * (int32_t)total_scl) >> 8, 160, (int32_t)(FS / 2 - 600));
        if (k == 0u && scaled_hz < f0_hz + (f0_hz >> 4))
            scaled_hz = clamp(f0_hz + (f0_hz >> 4), 160, (int32_t)(FS / 2 - 600));
        if (k < 2u) f_hz_tab[k] = scaled_hz;
        int32_t bw_hz = clamp(((int32_t)VXP_BASE_BW[k] * bw_scl) >> 8, 28, 600);
        vxp_svf_coef(scaled_hz, bw_hz, &fa1[k], &fa2[k], &fa3[k], &fkq[k]);
    }
    int32_t na1, na2, na3, nkq;
    vxp_svf_coef((tract == VXT_MONSTR) ? 185 : 275, (tract == VXT_MONSTR) ? 95 : 75, &na1, &na2, &na3, &nkq);

    uint32_t fof_inc1 = (uint32_t)(((uint64_t)(uint32_t)f_hz_tab[0] << 32) / FS);
    uint32_t fof_inc2 = (uint32_t)(((uint64_t)(uint32_t)f_hz_tab[1] << 32) / FS);
    uint32_t vib_inc = (uint32_t)(520000 + choir * 2400);
    int32_t det1 = 2 + ((choir * 26) >> 7);
    int32_t is_nasal = (ut->onset == SC_M || ut->onset == SC_N_CONS) ? (st->coart_q12 >> 5) :
                       ((coda == SC_M || coda == SC_N_CONS) && !v->gate ? 88 : 0);
    if (tract == VXT_MONSTR)
        is_nasal = clamp(is_nasal + 44, 0, 127);
    uint8_t act_cons = (!v->gate && st->coda_fired && coda) ? coda : ut->onset;
    int32_t c_decay = (act_cons >= SC_F && act_cons <= SC_H) ? (16180 + (127 - spd)) : 15800;
    int32_t unvoiced_cons = (act_cons >= SC_P && act_cons <= SC_K) || (act_cons >= SC_F && act_cons <= SC_H);

    int32_t effort_q8 = ((int32_t)v->vel * 160 + ((m->envq15 * 96) >> 15)) >> 7;
    int32_t oq = clamp((int32_t)VXP_TRACT_OQ[tract] - growl * 55 - ((effort_q8 - 128) * 28), 18000, 52000);
    int32_t ta_q16 = clamp(6200 - effort_q8 * 22 + breath * 32 - growl * 16, 256, 11000);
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
                 : (tract == VXT_MONSTR) ? clamp(6200 + growl * 38 + (fshft - 64) * 24, 3400, 12400)
                 : (tract == VXT_SPECTR) ? clamp(2400 + (fshft - 64) * 18, 1600, 7400)
                 : clamp(5200 + growl * 34 + (fshft - 64) * 24, 2800, 12000);
    int32_t gv = breath > 80 ? clamp(32767 - (breath - 80) * (breath - 80) * 14, 1800, 32767) : 32767;
    int32_t lp = clamp(v->s[0], -32768, 32768);
    uint32_t rob_ph = (uint32_t)v->s[1];
    uint32_t rob_inc = (tract == VXT_ROBT)   ? (uint32_t)(((uint64_t)96u << 32) / FS)
                     : (tract == VXT_MONSTR) ? (uint32_t)(((uint64_t)34u << 32) / FS)
                     : (tract == VXT_SPECTR) ? (uint32_t)(((uint64_t)4u  << 32) / FS)
                     : (uint32_t)(((uint64_t)210u << 32) / FS);

    int has_rob = (tract == VXT_ROBT || tract == VXT_CYBG || tract == VXT_MONSTR || tract == VXT_SPECTR);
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
        int32_t t_sm = (int32_t)((i + 1u) * inv_n_q15);
        if (t_sm > 32768) t_sm = 32768;
        uint32_t inc = m->inc;
        if (choir > 0) {
            st->vib_ph += vib_inc;
            int32_t vsin = sine_i(st->vib_ph);
            int32_t vmod_d = (vsin * choir) >> 12;
            inc = (uint32_t)clamp((int32_t)m->inc + ((int32_t)(m->inc >> 8) * vmod_d >> 6), 1024, 1 << 30);
        }

        uint32_t prev_ph = v->ph[0];
        v->ph[0] += inc;
        if (choir > 0) {
            v->ph[1] += inc + (uint32_t)((int32_t)(inc >> 11) * det1);
            v->ph[2] += inc - (uint32_t)((int32_t)(inc >> 11) * det1);
        }
        if (growl > 0 || tract == VXT_MONSTR)
            st->sub_ph += (inc >> 1);
        if (has_rob)
            rob_ph += rob_inc;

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

        /* Zero-DC Fant LF glottal source (VOT-attenuated during unvoiced consonant bursts) */
        int32_t e0 = vxp_glottal_pulse(v->ph[0], inc, te, tp, ta, rp, rn);
        lp += ((e0 - lp) * tilt) >> 14;
        int32_t glot = lp;
        int32_t e_side = 0;
        if (choir > 0) {
            int32_t e1 = vxp_glottal_pulse(v->ph[1], inc, te, tp, ta, rp, rn);
            int32_t e2 = vxp_glottal_pulse(v->ph[2], inc, te, tp, ta, rp, rn);
            glot = ((glot * (256 - choir)) + (((e1 + e2) >> 1) * choir)) >> 8;
            e_side = ((e1 - e2) * choir) >> 8;
        }
        st->choir_lp += ((e_side - st->choir_lp) * tilt) >> 14;
        if (tract == VXT_ROBT) {
            int32_t buzz = osc_pulse(v->ph[0], inc, 0x48000000u);
            int32_t rmod = (buzz * sine_i(rob_ph)) >> 15;
            glot = (glot >> 2) + (buzz >> 1) + (rmod >> 2);
        } else if (tract == VXT_CYBG) {
            int32_t saw = osc_saw(v->ph[0], inc);
            int32_t rmod = (saw * sine_i(rob_ph)) >> 15;
            glot = (glot >> 1) + (saw >> 2) + (rmod >> 1);
        } else if (tract == VXT_MONSTR) {
            glot = glot > 0 ? glot + (glot >> 2) : (glot * 3) >> 2;
            int32_t diplo = (sine_i(st->sub_ph) * (16384 + (sine_i(rob_ph) >> 1))) >> 15;
            glot = clamp(glot + ((diplo * (56 + growl)) >> 8), -48000, 48000);
        }
        if (unvoiced_cons && st->cons_env > 1500) {
            int32_t vot = clamp(32767 - st->cons_env, 4096, 32767);
            glot = (int32_t)(((int64_t)glot * gv * vot) >> 30);
        } else if (gv < 32767) {
            glot = (glot * gv) >> 15;
        }

        if (growl > 0) {
            int32_t sub = (osc_saw(st->sub_ph, inc >> 1) * 3) >> 2;
            glot += (sub * ((tract == VXT_MONSTR) ? (growl + 32) : growl)) >> 8;
        }

        /* Articulated consonant noise shaping (highpass sibilants vs mid-band ch/sh vs plosive puff) */
        int32_t cons_nz = 0;
        if (st->cons_env > 16 || breath > 12 || tract == VXT_SPECTR) {
            int32_t raw_nz = (int32_t)(sing_rng(&st->rng) & 0xFFFFu) - 32768;
            int32_t hp_nz = raw_nz - st->fric_z;
            st->fric_z = (st->fric_z * 3 + raw_nz) >> 2;
            st->fric_lp += (raw_nz - st->fric_lp) >> 1;
            if (st->cons_env > 16) {
                st->cons_env = (st->cons_env * c_decay) >> 14;
                int32_t shaped_nz = (act_cons == SC_S || act_cons == SC_T) ? hp_nz
                                  : (act_cons == SC_SH || act_cons == SC_CH) ? ((raw_nz - (st->fric_z >> 1)) >> 1)
                                  : (raw_nz >> 1);
                cons_nz = (shaped_nz * st->cons_env) >> 15;
                glot += cons_nz >> 1;
            }
            if (breath > 12) {
                int32_t br_lvl = breath <= 80 ? (breath - 12) : (68 + (breath - 80) * 7);
                glot += (raw_nz * br_lvl) >> 9;
            }
            if (tract == VXT_SPECTR) {
                int32_t air_nz = raw_nz - st->fric_lp;
                glot += (air_nz * (24 + (breath >> 1))) >> 9;
            }
        }

        /* 5-Formant Simper SVF Resonator Bank with per-sample smoothing */
        int32_t form_sum = 0, form_side = 0;
        static const int32_t F_WT[5] = { 16, 11, 5, 2, 1 };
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
            if (k == 0u && is_nasal > 0)
                bp = (bp * (256 - ((is_nasal * 96) >> 7))) >> 8;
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
        int32_t out_v = form_sum + fof_mix + (cons_nz >> 3);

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

        if (is_nasal > 0) {
            int32_t nv3 = x_in - st->nas_s2;
            int32_t nv1 = (na1 * st->nas_s1 + na2 * nv3) >> 13;
            int32_t nv2 = st->nas_s2 + ((na2 * st->nas_s1 + na3 * nv3) >> 13);
            st->nas_s1 = clamp(2 * nv1 - st->nas_s1, -160000, 160000);
            st->nas_s2 = clamp(2 * nv2 - st->nas_s2, -160000, 160000);
            out_v += (((nv1 * nkq) >> 12) * is_nasal) >> 7;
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

static const preset_t VOXSING_PRESETS[] = {
    /* TRACT, MODE, LANG, SPEED, FSHFT, BREAT, GROWL, CHOIR */
    {"SING INIT", {VXT_ALTO, SING_ADV_SYLL, SING_LANG_ES, 64, 62, 16,  0, 36}, { 6, 86, 118, 46}, 18, 0, FX(0, 22, 22, 54), PAT(5)},
    {"ESPANOL CORO", {VXT_SOPR, SING_ADV_SYLL, SING_LANG_ES, 58, 64, 16,  0, 84}, {12, 90, 120, 60}, 20, 0, FX(0, 32, 24, 66), PAT(5)},
    {"ENGLISH CHOIR", {VXT_ALTO, SING_ADV_SYLL, SING_LANG_EN, 68, 62, 18,  0, 80}, {10, 88, 118, 56}, 20, 0, FX(0, 28, 22, 62), PAT(5)},
    {"WORD FLOW", {VXT_TENR, SING_ADV_WORD, SING_LANG_ES, 72, 60, 16,  8, 50}, { 6, 92, 122, 48}, 22, 0, FX(0, 22, 26, 52), PAT(5)},
    {"AUTO PHRASE", {VXT_SOPR, SING_ADV_AUTO, SING_LANG_ES, 64, 66, 18,  0, 74}, { 8, 94, 124, 58}, 20, 0, FX(0, 28, 28, 64), PAT(5)},
    {"ROBOT TEXT", {VXT_ROBT, SING_ADV_SYLL, SING_LANG_EN, 88, 64, 14, 34,  8}, { 0, 76, 116, 26}, 24, 0, FX(4, 18, 22, 36), PAT(13)},
    {"CYBORG SING", {VXT_CYBG, SING_ADV_PHON, SING_LANG_EN, 96, 72, 22, 44, 28}, { 2, 74, 114, 30}, 28, 0, FX(8, 22, 24, 44), PAT(3)},
    {"GREGORIAN TEXT", {VXT_BASS, SING_ADV_WORD, SING_LANG_ES, 44, 46, 14, 24, 88}, {16, 94, 122, 68}, 16, 0, FX(0, 36, 28, 74), PAT(5)},
    {"ANGEL SING", {VXT_CHLD, SING_ADV_AUTO, SING_LANG_EN, 56, 68, 18,  0, 104},{14, 92, 122, 74}, 18, 0, FX(0, 38, 32, 78), PAT(5)},
    {"WHISPER SING", {VXT_SOPR, SING_ADV_SYLL, SING_LANG_ES, 76, 66, 108, 0, 64}, {16, 92, 114, 76}, 16, 0, FX(0, 30, 34, 70), PAT(5)},
    {"BARITONE ESPANOL",{VXT_BARITN, SING_ADV_WORD, SING_LANG_ES, 62, 62, 18, 12, 56},{10, 88, 120, 52}, 20, 0, FX(0, 24, 24, 58), PAT(5)},
    {"CONTRALTO", {VXT_CONTRL, SING_ADV_SYLL, SING_LANG_ES, 58, 62, 20,  6, 76},{14, 90, 120, 60}, 18, 0, FX(0, 30, 26, 64), PAT(5)},
    {"GREGORIAN MONK",{VXT_BARITN, SING_ADV_WORD, SING_LANG_ES, 40, 52, 14, 18, 94},{24, 94, 122, 74}, 14, 0, FX(0, 34, 30, 84), PAT(5)},
    {"SPECTRAL TEXT",{VXT_SPECTR, SING_ADV_AUTO, SING_LANG_EN, 54, 68, 52,  0, 92},{28, 94, 118, 80}, 16, 0, FX(0, 36, 40, 82), PAT(5)},
    {"GORILLA SING",{VXT_MONSTR, SING_ADV_SYLL, SING_LANG_EN, 68, 54, 36, 94, 20},{ 4, 82, 114, 38}, 24, 1, FX(6, 10, 16, 42), PAT(8)},
    {"ALIEN MESSAGE", {VXT_MONSTR, SING_ADV_PHON, SING_LANG_EN, 92, 92, 44, 64, 72},{ 6, 84, 114, 52}, 28, 0, FX(4, 28, 42, 68), PAT(3)},
};

static const engine_t ENG_VOXSING = {
    .name = "VOX SING",
    .page_title = {"TEXT", "VOX SING"},
    .edit = {
        {"TRACT", F_ENUM, 0, VXT_N - 1,      VXT_ALTO,      N_VXP_TRACT, 0},
        {"MODE",  F_ENUM, 0, SING_ADV_N - 1, SING_ADV_SYLL, N_SING_ADV,  0},
        {"LANG",  F_ENUM, 0, SING_LANG_N - 1,SING_LANG_ES,  N_SING_LANG, 0},
        {"SPEED", F_PCT,  0, 127, 64, 0, 0},
        {"FSHFT", F_PCT,  0, 127, 64, 0, 0},
        {"BREAT", F_PCT,  0, 127, 28, 0, 0},
        {"GROWL", F_PCT,  0, 127,  0, 0, 0},
        {"CHOIR", F_PCT,  0, 127, 42, 0, 0},
    },
    .presets = VOXSING_PRESETS,
    .npresets = NELEM(VOXSING_PRESETS),
    .knob = {P_E1, P_E2, P_E3, P_E4},
    .poly = UL_SING_POLY,
    .keep = 0,
    .note_on = sing_note_on,
    .render = sing_render,
    .mem = 0u,
};

#endif /* UNLEASHED_ENG_VOXSING_C */
