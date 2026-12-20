/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 * Engine #54 TTS-VOX (v5.27) — Bilingual Text-to-Singing Klatt Hybrid Formant Engine
 *   - Float32 4-formant CASCADE (F1->F2->F3->F4, unity-DC peak normalized, zero antiformants)
 *   - Parallel place-of-articulation fricative/plosive BP resonator (S/Z/SH/CH/F/V/T/K/P/H)
 *   - Complete CV state machine (CLOSURE -> BURST/FRIC -> VOWEL -> CODA -> GAP) with frozen
 *     coarticulation until VOWEL onset & 4 ms per-sample VOT/consonant envelope slew
 *   - 12 vowel targets + expanded EN/ES G2P (onset clusters, magic-E, W/V/Z/X/LL/GH)
 *   - Pitch-tracked 2-grain PSOLA with latched grain centers, 2*T0 Hann & linear interp
 *   - Zero reparse inside audio render loop; gentle 20 Hz DC blocker & soft headroom */
#ifndef UNLEASHED_ENG_VOXSING_C
#define UNLEASHED_ENG_VOXSING_C

#include "ul_sing_g2p.c"
#if !defined(__PI32V2__)
#include "../dsp_float.h"
#endif

static const char *const N_SING_LANG[SING_LANG_N] = {"ESPA", "ENGL"};
static const char *const N_SING_ADV[SING_ADV_N]   = {"SYLL", "WORD", "PHON", "AUTO", "WAV"};

/* 12 vowel formant targets F1..F5 (Hz) matching SV_AA..SV_UW */
static const uint16_t SING_VF[SV_N][5] = {
    { 730, 1090, 2440, 3400, 4400 }, /* SV_AA (father / ES a) */
    { 660, 1720, 2410, 3500, 4500 }, /* SV_AE (cat) */
    { 530, 1840, 2480, 3500, 4450 }, /* SV_EH (bed / ES e) */
    { 270, 2290, 3010, 3700, 4600 }, /* SV_IY (see / ES i) */
    { 540,  860, 2410, 3300, 4200 }, /* SV_OH (more / ES o) */
    { 300,  870, 2240, 3200, 4150 }, /* SV_OO (moon / ES u) */
    { 640, 1190, 2390, 3400, 4350 }, /* SV_AH (cup / schwa) */
    { 440, 1020, 1680, 3350, 4250 }, /* SV_ER (bird / r-color) */
    { 390, 1990, 2550, 3600, 4500 }, /* SV_IH (bit / relaxed i) */
    { 440, 1020, 2240, 3300, 4200 }, /* SV_UH (book / relaxed u) */
    { 570,  840, 2410, 3320, 4220 }, /* SV_AO (thought / open o) */
    { 290,  820, 2200, 3180, 4100 }, /* SV_UW (lute / rounded u) */
};

typedef struct {
#if !defined(__PI32V2__)
    /* Klatt cascade 4-formant state + parallel F5/nasal/fric/choir */
    float    ky1[4], ky2[4];
    float    prev_b[4], prev_c[4];
    float    f5_s1, f5_s2;
    float    nas_s1, nas_s2;
    float    fric_s1, fric_s2;
    float    choir_s1, choir_s2, choir_lp;
    float    br_lp1, br_lp2;
    float    gl_lp, gl_prev;
    float    rel_env;
    float    rob_lp;
    float    dc_x, dc_y;
    float    vot_sm;
    float    cons_sm;
    float    cons_target;
    float    ph0, ph1, ph2, sub_ph, rob_ph, vib_ph;
    float    psola_p1, psola_p2;
    uint32_t grain_c1, grain_c2;
    uint8_t  kf_primed;
    uint8_t  coda_pend;
    uint8_t  onset_stage; /* 0 = onset, 1 = onset2 cluster */
    uint8_t  gap_reload;  /* reload new word's onset consonant on GAP exit */
#else
    int32_t  s1[5], s2[5];
    int32_t  fric_lp, fric_z;
    int32_t  cons_env;
#endif
    uint32_t smp_age;
    uint32_t auto_smp;
    int32_t  coart_q12;   /* 4096 -> 0 fast CV locus transition (~18 ms) */
    int32_t  diphth_q12;  /* 4096 -> 0 smooth diphthong glide (~95 ms) */
    uint8_t  unit_idx;
    uint8_t  coda_fired;
    uint8_t  cv_phase;    /* 0=CLOSURE, 1=BURST/FRIC, 2=VOWEL, 3=CODA, 4=GAP */
    uint32_t cv_smp;
    uint32_t wav_pos_q8;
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

static inline float sing_rand_f(uint32_t *s)
{
    return (float)((int32_t)(sing_rng(s) & 0xFFFFu) - 32768) * (1.0f / 32768.0f);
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

static inline int sing_is_plosive(uint8_t c)
{
    return c >= SC_P && c <= SC_G;
}

static inline int sing_is_voiced_cons(uint8_t c)
{
    return c == SC_B || c == SC_D || c == SC_G || c == SC_V || c == SC_Z ||
           c == SC_M || c == SC_N_CONS || c == SC_L || c == SC_R || c == SC_W || c == SC_Y;
}

static inline int sing_is_fricative(uint8_t c)
{
    return (c >= SC_F && c <= SC_H) || c == SC_V || c == SC_Z;
}

static inline int sing_is_sonorant(uint8_t c)
{
    return c == SC_M || c == SC_N_CONS || c == SC_L || c == SC_R || c == SC_W || c == SC_Y;
}

static inline int sing_is_voiceless_plosive(uint8_t c)
{
    return c == SC_P || c == SC_T || c == SC_K;
}

static void sing_load_unit_voice(sing_vst_t *st, const ul_sing_unit_t *u, int32_t breath_p)
{
    uint8_t onset = u->onset;
    st->coart_q12 = 4096;
    st->diphth_q12 = 4096;
    st->cv_smp = 0u;
    st->coda_fired = 0u;
#if !defined(__PI32V2__)
    st->coda_pend = 0u;
    st->onset_stage = 0u;
    float br01 = (float)clamp(breath_p, 0, 127) * (1.0f / 127.0f);
    if (onset == SC_NONE) {
        st->cv_phase = 2u; /* direct vowel — ZERO spurious breath/cons_target hiss */
        st->cons_target = 0.0f;
    } else if (sing_is_plosive(onset)) {
        st->cv_phase = 0u; /* plosive closure -> burst */
        st->cons_target = 0.0f;
    } else if (sing_is_fricative(onset)) {
        st->cv_phase = 1u; /* fricative noise */
        st->cons_target = (onset == SC_S || onset == SC_SH || onset == SC_CH || onset == SC_Z) ? (0.44f + 0.10f * br01) : (0.28f + 0.08f * br01);
    } else {
        /* Sonorants M/N/L/R/W/Y: voiced formant murmur, ZERO white-noise blast! */
        st->cv_phase = 1u;
        st->cons_target = 0.0f;
    }
#else
    if (onset == SC_NONE) {
        st->cv_phase = 2u;
        st->cons_env = breath_p * 48;
    } else if (sing_is_plosive(onset)) {
        st->cv_phase = 0u;
        st->cons_env = 18000 + breath_p * 60;
    } else {
        st->cv_phase = 1u;
        st->cons_env = 16000 + breath_p * 60;
    }
#endif
}

static void sing_note_on(track_t *t, voice_t *v)
{
    uint32_t ti = (uint32_t)(t - trk) % NTRK;
    uint32_t vi = (uint32_t)(v - t->v);
    if (vi >= UL_SING_POLY) return;
    sing_vst_t *st = &sing_vst[ti][vi];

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

    /* Never zero resonator state on voice steal — keeps live re-triggers clickless */
    if (!v->env && !v->env_out) {
#if !defined(__PI32V2__)
        uint32_t k;
        for (k = 0u; k < 4u; k++) st->ky1[k] = st->ky2[k] = 0.0f;
        st->f5_s1 = st->f5_s2 = 0.0f;
        st->nas_s1 = st->nas_s2 = 0.0f;
        st->fric_s1 = st->fric_s2 = 0.0f;
        st->choir_s1 = st->choir_s2 = st->choir_lp = 0.0f;
        st->br_lp1 = st->br_lp2 = st->gl_lp = st->gl_prev = st->rob_lp = 0.0f;
        st->rel_env = 1.0f;
        st->dc_x = st->dc_y = 0.0f;
        st->vot_sm = 1.0f;
        st->cons_sm = 0.0f;
        st->ph0 = st->ph1 = st->ph2 = st->sub_ph = st->rob_ph = 0.0f;
        st->kf_primed = 0u;
        st->onset_stage = 0u;
        st->gap_reload = 0u;
#else
        uint32_t k;
        for (k = 0u; k < 5u; k++) st->s1[k] = st->s2[k] = 0;
        st->fric_lp = st->fric_z = 0;
#endif
        v->ph[0] = v->ph[1] = v->ph[2] = 0u;
        v->s[0] = v->s[1] = 0;
    }
    st->smp_age = 0u;
    st->auto_smp = 0u;
    st->unit_idx = uidx;
    st->wav_pos_q8 = 0u;
#if !defined(__PI32V2__)
    st->psola_p1 = 0.0f;
    st->psola_p2 = 0.5f;
    st->grain_c1 = 0u;
    st->grain_c2 = 0u;
#endif
    st->rng = (v->age * 1664525u) ^ ((uint32_t)v->note * 2654435761u) ^ 0x39A17E21u;
    sing_load_unit_voice(st, &cfg->units[uidx % (cfg->unit_cnt ? cfg->unit_cnt : 1u)], clamp(t->p[P_E5], 0, 127));
    (void)in_chord;
}

#if !defined(__PI32V2__)
/* Klatt 2nd-order digital resonator: unity-DC peak normalized (zero antiformants in cascade) */
static inline void sing_klatt_coef(float hz, float bw_hz, float fs, float *b, float *c)
{
    float nyq = fs * 0.48f;
    if (hz < 80.0f) hz = 80.0f;
    if (hz > nyq) hz = nyq;
    if (bw_hz < 55.0f) bw_hz = 55.0f;
    float r = fm_expf(-3.14159265f * bw_hz / fs);
    if (r > 0.996f) r = 0.996f;
    *c = -(r * r);
    *b = 2.0f * r * fm_cosf(6.2831853f * hz / fs);
}

/* Simper SVF bandpass coef for parallel fricative/plosive place-of-articulation resonator */
static inline void sing_svf_bp_coef(float hz, float bw_hz, float fs, float *a1, float *a2, float *a3, float *k_out)
{
    if (hz < 180.0f) hz = 180.0f;
    if (hz > fs * 0.46f) hz = fs * 0.46f;
    if (bw_hz < 120.0f) bw_hz = 120.0f;
    float g = fm_tanf(3.14159265f * hz / fs);
    float k = bw_hz / hz;
    if (k < 0.15f) k = 0.15f;
    if (k > 2.2f) k = 2.2f;
    *a1 = 1.0f / (1.0f + g * (g + k));
    *a2 = g * (*a1);
    *a3 = g * (*a2);
    *k_out = k;
}

static inline float sing_blep(float t, float dt)
{
    if (t < dt) {
        float x = t / dt;
        return x + x - x * x - 1.0f;
    }
    if (t > 1.0f - dt) {
        float x = (t - 1.0f) / dt;
        return x * x + x + x + 1.0f;
    }
    return 0.0f;
}

static void sing_cons_bp_target(uint8_t cons, float f2_hz, float *fc, float *bw)
{
    switch (cons) {
    case SC_S: case SC_Z:           *fc = 5200.0f; *bw = 1800.0f; break;
    case SC_SH: case SC_CH:         *fc = 2600.0f; *bw =  950.0f; break;
    case SC_F: case SC_V: case SC_TH: *fc = 3800.0f; *bw = 2300.0f; break;
    case SC_T: case SC_D:           *fc = 3200.0f; *bw = 1200.0f; break;
    case SC_K: case SC_G:           *fc = 1750.0f; *bw =  750.0f; break;
    case SC_P: case SC_B:           *fc =  950.0f; *bw =  650.0f; break;
    case SC_H:                      *fc = f2_hz;   *bw =  700.0f; break;
    case SC_M: case SC_N_CONS:      *fc =  280.0f; *bw =  140.0f; break;
    case SC_L:                      *fc =  420.0f; *bw =  180.0f; break;
    case SC_R:                      *fc = 1380.0f; *bw =  220.0f; break;
    case SC_W:                      *fc =  360.0f; *bw =  160.0f; break;
    case SC_Y:                      *fc =  300.0f; *bw =  150.0f; break;
    default:                        *fc = 1200.0f; *bw =  600.0f; break;
    }
}

/* Smooth Rosenberg-style glottal pulse derivative (zero DC jump buzz) */
static inline float sing_glottal(float ph, float oq)
{
    const float tp = oq * 0.68f;
    if (ph < tp) {
        float u = ph / tp;
        return fm_sinf(3.14159265f * u);
    }
    if (ph < oq) {
        float u = (ph - tp) / (oq - tp);
        return -0.82f * fm_sinf(1.5707963f * u);
    }
    /* Smooth exponential tail return to 0 */
    float u = (ph - oq) / (1.0f - oq + 1e-4f);
    return -0.82f * fm_expf(-5.5f * u);
}

static void voxsing_render_f32(track_t *t, voice_t *v, float *out_l, float *out_r, uint32_t n, const vmod_t *m)
{
    if (!t || !v || !out_l || !out_r || n == 0u || n > CTL) return;
    uint32_t ti = (uint32_t)(t - trk) % NTRK;
    uint32_t vi = (uint32_t)(v - t->v);
    if (vi >= UL_SING_POLY) return;
    sing_vst_t *st = &sing_vst[ti][vi];

    /* Zero reparse inside audio render — read already-parsed cfg safely */
    const ul_sing_cfg_t *cfg = &ul_sing_cfg[ti];
    uint32_t ucnt = cfg->unit_cnt;
    if (ucnt == 0u) return;
    if (st->unit_idx >= ucnt) st->unit_idx = 0u;

    int tract      = clamp(t->p[P_E0], 0, VXT_N - 1);
    uint8_t adv    = (uint8_t)clamp(t->p[P_E1], 0, SING_ADV_N - 1);
    int32_t spd    = clamp(t->p[P_E3], 0, 127);
    int32_t fshft  = clamp(t->p[P_E4] + (m ? ((m->cutoff >> 8) - 64) / 2 : 0), 0, 127);
    int32_t breath = clamp(t->p[P_E5], 0, 127);
    int32_t growl  = clamp(t->p[P_E6], 0, 127);
    int32_t choir  = clamp(t->p[P_E7], 0, 127);
    float fs = (float)FS;
    float inv_fs = 1.0f / fs;

    float a0 = m ? ((float)m->amp0 * (1.0f / 32768.0f)) : 1.0f;
    float a1 = m ? ((float)m->amp1 * (1.0f / 32768.0f)) : a0;
    float da = n ? (a1 - a0) / (float)n : 0.0f;
    uint32_t act_v = 0u, k, i;
    for (k = 0u; k < UL_SING_POLY; k++) if (t->v[k].active) act_v++;
    if (act_v < 1u) act_v = 1u;
    float voice_sc = (float)VOICE_FS * (1.0f / 32768.0f) / fm_sqrtf(1.0f + 0.40f * (float)(act_v - 1u));

    uint32_t inc_u = m && m->inc ? m->inc : (uint32_t)(((uint64_t)220u << 32) / FS);
    float f0_hz = (float)((double)inc_u * (double)FS / 4294967296.0);
    if (f0_hz < 32.0f) f0_hz = 32.0f;
    if (f0_hz > 2400.0f) f0_hz = 2400.0f;
    float dt0 = f0_hz * inv_fs;

    /* Pitch-tracked 2-grain PSOLA playback of loaded neural tts_slot.wav */
    if (adv == SING_ADV_WAV && ul_sing_wav_loaded && ul_sing_wav_len > 64u) {
        float rate_smp = (float)clamp(100 + spd * 2, 128, 384) * (1.0f / 256.0f);
        float t0_smp = fs / f0_hz;
        float win_smp = t0_smp * 2.0f; /* 2*T0 Hann window for smooth pitch-synchronous overlap */
        if (win_smp < 64.0f) win_smp = 64.0f;
        if (win_smp > 1600.0f) win_smp = 1600.0f;
        float w_ch = (float)choir * (1.0f / 127.0f) * 0.40f;
        for (i = 0u; i < n; i++) {
            float prev_p1 = st->psola_p1;
            float prev_p2 = st->psola_p2;
            st->psola_p1 += dt0;
            if (st->psola_p1 >= 1.0f) {
                st->psola_p1 -= floorf(st->psola_p1);
                st->grain_c1 = (st->wav_pos_q8 >> 8) % ul_sing_wav_len;
            }
            st->psola_p2 += dt0;
            if (st->psola_p2 >= 1.0f) {
                st->psola_p2 -= floorf(st->psola_p2);
                st->grain_c2 = (st->wav_pos_q8 >> 8) % ul_sing_wav_len;
            }
            (void)prev_p1; (void)prev_p2;
            st->wav_pos_q8 += (uint32_t)(rate_smp * 256.0f);
            if ((st->wav_pos_q8 >> 8) >= ul_sing_wav_len) st->wav_pos_q8 = 0u;

            float w1 = 0.5f - 0.5f * fm_cosf(6.2831853f * st->psola_p1);
            float w2 = 0.5f - 0.5f * fm_cosf(6.2831853f * st->psola_p2);
            float pos1 = (float)st->grain_c1 + (st->psola_p1 - 0.5f) * win_smp;
            float pos2 = (float)st->grain_c2 + (st->psola_p2 - 0.5f) * win_smp;
            while (pos1 < 0.0f) pos1 += (float)ul_sing_wav_len;
            while (pos2 < 0.0f) pos2 += (float)ul_sing_wav_len;
            uint32_t p1a = ((uint32_t)pos1) % ul_sing_wav_len;
            uint32_t p1b = (p1a + 1u) % ul_sing_wav_len;
            float f1 = pos1 - floorf(pos1);
            uint32_t p2a = ((uint32_t)pos2) % ul_sing_wav_len;
            uint32_t p2b = (p2a + 1u) % ul_sing_wav_len;
            float f2 = pos2 - floorf(pos2);
            float g1 = ((float)ul_sing_wav_buf[p1a] * (1.0f - f1) + (float)ul_sing_wav_buf[p1b] * f1) * (w1 / 32768.0f);
            float g2 = ((float)ul_sing_wav_buf[p2a] * (1.0f - f2) + (float)ul_sing_wav_buf[p2b] * f2) * (w2 / 32768.0f);
            float mono = g1 + g2;
            float side = (g1 - g2) * w_ch;
            float amp = (a0 + da * (float)i) * voice_sc * 0.90f;
            out_l[i] += fm_tanhf((mono + side) * 1.1f) * amp;
            out_r[i] += fm_tanhf((mono - side) * 1.1f) * amp;
        }
        return;
    }

    /* CV state machine: 0=CLOSURE -> 1=BURST/FRIC -> 2=VOWEL -> 3=CODA -> 4=GAP */
    st->smp_age += n;
    st->auto_smp += n;
    st->cv_smp += n;
    const ul_sing_unit_t *u0 = &cfg->units[st->unit_idx % ucnt];
    uint8_t cur_onset = (st->onset_stage && u0->onset2 != SC_NONE) ? u0->onset2 : u0->onset;
    uint8_t cur_coda  = (uint8_t)(u0->coda_flags & 31u);
    if (st->cv_phase == 0u) {
        /* Realistic plosive closure: 45-55 ms for voiceless P/T/K, 22-30 ms for voiced B/D/G */
        uint32_t clo_ms = sing_is_voiceless_plosive(cur_onset) ? 48u : 26u;
        if (st->cv_smp >= (uint32_t)(FS * clo_ms / 1000u)) {
            st->cv_phase = 1u;
            st->cv_smp = 0u;
            float br01 = (float)breath * (1.0f / 127.0f);
            st->cons_target = sing_is_sonorant(cur_onset) ? 0.0f
                            : (sing_is_voiced_cons(cur_onset) ? (0.28f + 0.08f * br01) : (0.46f + 0.12f * br01));
        }
    } else if (st->cv_phase == 1u) {
        /* Realistic VOT: 35-48 ms for P/T/K, 70 ms for fricatives, 38 ms for sonorants */
        uint32_t b_ms = sing_is_fricative(cur_onset) ? 70u
                      : (sing_is_voiceless_plosive(cur_onset) ? 42u
                      : (sing_is_plosive(cur_onset) ? 20u : 38u));
        if (st->cv_smp >= (uint32_t)(FS * b_ms / 1000u)) {
            if (!st->onset_stage && u0->onset2 != SC_NONE) {
                st->onset_stage = 1u;
                cur_onset = u0->onset2;
                st->cv_smp = 0u;
                st->cv_phase = sing_is_plosive(cur_onset) ? 0u : 1u;
                st->cons_target = sing_is_fricative(cur_onset) ? 0.34f
                                : (sing_is_plosive(cur_onset) ? 0.0f : 0.0f);
            } else {
                st->cv_phase = 2u;
                st->cv_smp = 0u;
                st->cons_target = 0.0f;
            }
        }
    } else if (st->cv_phase == 2u) {
        st->cons_target = 0.0f; /* strictly zero consonant noise during vowel steady-state */
    } else if (st->cv_phase == 3u && st->cv_smp >= (uint32_t)(FS * 42u / 1000u)) {
        st->cv_phase = 4u;
        st->cv_smp = 0u;
        st->cons_target = 0.0f;
    } else if (st->cv_phase == 4u && st->cv_smp >= (uint32_t)(FS * 55u / 1000u)) {
        /* Clean inter-word gap exit: reload next word's initial consonant when AUTO crossed a word boundary */
        if (st->gap_reload) {
            st->gap_reload = 0u;
            sing_load_unit_voice(st, &cfg->units[st->unit_idx], breath);
        } else {
            st->cv_phase = 2u;
            st->cv_smp = 0u;
            st->cons_target = 0.0f;
        }
    }

    if (v->gate && (adv == SING_ADV_WORD || adv == SING_ADV_AUTO || adv == SING_ADV_PHON)) {
        /* Enforce >= 180 ms syllable floor in PHON so words never smear into noise! */
        uint32_t step_len = (adv == SING_ADV_PHON)
            ? (uint32_t)clamp(15000 - spd * 55, 8000, 18000)
            : (uint32_t)clamp(22000 - spd * 110, 9500, 26000);
        if (st->auto_smp >= step_len) {
            uint32_t nxt = (uint32_t)st->unit_idx + 1u;
            uint32_t nxt_mod = nxt % ucnt;
            int at_word_end = (cfg->units[nxt_mod].coda_flags & 32u) != 0u;
            if (adv == SING_ADV_AUTO || adv == SING_ADV_PHON) {
                if (at_word_end && cur_coda != SC_NONE && !st->coda_fired) {
                    st->coda_fired = 1u;
                    st->cv_phase = 3u;
                    st->cv_smp = 0u;
                    st->cons_target = sing_is_fricative(cur_coda) ? 0.36f : 0.0f;
                    st->auto_smp = step_len - (uint32_t)(FS * 48u / 1000u);
                } else {
                    st->auto_smp = 0u;
                    st->unit_idx = (uint8_t)nxt_mod;
                    if (vi == 0u) ul_sing_rt[ti].last_unit = st->unit_idx;
                    sing_load_unit_voice(st, &cfg->units[st->unit_idx], breath);
                    if (at_word_end && adv == SING_ADV_AUTO) {
                        st->cv_phase = 4u; /* crisp brief word boundary pause */
                        st->gap_reload = 1u;
                    }
                }
            } else if (nxt < ucnt && !at_word_end) {
                st->auto_smp = 0u;
                st->unit_idx = (uint8_t)nxt;
                if (vi == 0u) ul_sing_rt[ti].last_unit = st->unit_idx;
                sing_load_unit_voice(st, &cfg->units[st->unit_idx], breath);
            } else if (cur_coda != SC_NONE && !st->coda_fired) {
                st->coda_fired = 1u;
                st->cv_phase = 3u;
                st->cv_smp = 0u;
                st->cons_target = sing_is_fricative(cur_coda) ? 0.36f : 0.0f;
                st->auto_smp = step_len - (uint32_t)(FS * 48u / 1000u);
            } else if (st->cv_phase != 4u) {
                st->cv_phase = 4u;
                st->cv_smp = 0u;
                st->cons_target = 0.0f;
            }
        }
    }
    /* Do NOT fire noisy fricative CODA on note release (!v->gate) — keeps note tails clean! */
    if (!v->gate) {
        st->cons_target = 0.0f;
    }

    const ul_sing_unit_t *ut = &cfg->units[st->unit_idx % ucnt];
    uint8_t act_cons = (st->cv_phase == 3u && cur_coda != SC_NONE) ? cur_coda : cur_onset;

    /* Split CV locus transition (~18 ms) from diphthong glide (~95 ms) */
    if (st->cv_phase == 2u) {
        if (st->coart_q12 > 0) {
            int32_t step_c = 120 + (spd * 2);
            st->coart_q12 = st->coart_q12 > step_c ? st->coart_q12 - step_c : 0;
        }
        if (st->diphth_q12 > 0) {
            int32_t step_d = 26 + (spd / 3);
            st->diphth_q12 = st->diphth_q12 > step_d ? st->diphth_q12 - step_d : 0;
        }
    }

    uint32_t v_from = ut->v1 % SV_N;
    uint32_t v_to   = (ut->v2 < SV_N) ? ut->v2 : v_from;
    float shp_bias  = m ? (float)(((m->shape >> 8) - 64) * 2) : 0.0f;
    float blend01   = (float)(4096 - st->diphth_q12) * (1.0f / 4096.0f);

    float tract_scl = (float)VXP_TRACT_SCL[tract] * (1.0f / 256.0f);
    float shft_scl  = 0.625f + 0.75f * ((float)fshft * (1.0f / 127.0f));
    float total_scl = tract_scl * shft_scl;
    float bw_scl    = (float)VXP_TRACT_BW[tract] * (1.0f / 256.0f);
    if (bw_scl < 0.75f) bw_scl = 0.75f; /* prevent ultra-narrow Q=34 ringing */

    float kb[4], kc[4], f_hz_tab[5];
    for (k = 0u; k < 5u; k++) {
        float f_a = (float)SING_VF[v_from][k];
        float f_b = (float)SING_VF[v_to][k];
        float fh  = f_a + (f_b - f_a) * blend01 + shp_bias * 1.6f;
        /* Consonant locus pinch during attack/onset vowel transition */
        if (st->coart_q12 > 256 && ut->onset != SC_NONE) {
            float cg = (float)st->coart_q12 * (1.0f / 4096.0f) * 0.85f;
            if (k == 0u) fh = fh + (280.0f - fh) * cg;
            if (k == 1u) {
                float f2l = 0.0f;
                if (ut->onset == SC_P || ut->onset == SC_B || ut->onset == SC_M || ut->onset == SC_F || ut->onset == SC_V || ut->onset == SC_W)
                    f2l = 760.0f;
                else if (ut->onset == SC_T || ut->onset == SC_D || ut->onset == SC_N_CONS || ut->onset == SC_S || ut->onset == SC_Z || ut->onset == SC_L || ut->onset == SC_TH)
                    f2l = 1820.0f;
                else if (ut->onset == SC_K || ut->onset == SC_G || ut->onset == SC_CH || ut->onset == SC_SH || ut->onset == SC_Y)
                    f2l = 2240.0f;
                if (f2l > 0.0f) fh = fh + (f2l - fh) * cg;
            }
            if (k == 2u && ut->onset == SC_R) fh = fh + (1450.0f - fh) * cg;
        }
        float shz = fh * total_scl;
        if (k == 0u && shz < f0_hz * 1.08f) shz = f0_hz * 1.08f;
        if (shz < 160.0f) shz = 160.0f;
        if (shz > fs * 0.45f) shz = fs * 0.45f;
        f_hz_tab[k] = shz;
        if (k < 4u) {
            float bwh = (float)VXP_BASE_BW[k] * bw_scl;
            if (bwh < (k == 0u ? 60.0f : (k == 1u ? 78.0f : 105.0f)))
                bwh = (k == 0u ? 60.0f : (k == 1u ? 78.0f : 105.0f));
            sing_klatt_coef(shz, bwh, fs, &kb[k], &kc[k]);
        }
    }
    if (!st->kf_primed) {
        for (k = 0u; k < 4u; k++) { st->prev_b[k] = kb[k]; st->prev_c[k] = kc[k]; }
        st->kf_primed = 1u;
    }

    /* Parallel resonators: F5 air, nasal murmur (~275 Hz), place-of-articulation consonant BP */
    float f5_a1, f5_a2, f5_a3, f5_k;
    sing_svf_bp_coef(f_hz_tab[4], 320.0f, fs, &f5_a1, &f5_a2, &f5_a3, &f5_k);
    float na_a1, na_a2, na_a3, na_k;
    sing_svf_bp_coef((tract == VXT_MONSTR) ? 185.0f : 275.0f, 105.0f, fs, &na_a1, &na_a2, &na_a3, &na_k);
    float fr_fc, fr_bw, fr_a1, fr_a2, fr_a3, fr_k;
    sing_cons_bp_target(act_cons, f_hz_tab[1], &fr_fc, &fr_bw);
    sing_svf_bp_coef(fr_fc, fr_bw, fs, &fr_a1, &fr_a2, &fr_a3, &fr_k);

    float br01    = (float)breath * (1.0f / 127.0f);
    float gr01    = (float)growl  * (1.0f / 127.0f);
    float ch01    = (float)choir  * (1.0f / 127.0f);
    float oq      = ((float)VXP_TRACT_OQ[tract] * (1.0f / 65536.0f)) - gr01 * 0.08f;
    if (oq < 0.34f) oq = 0.34f;
    if (oq > 0.72f) oq = 0.72f;
    float tilt_k  = (tract == VXT_ROBT || tract == VXT_CYBG) ? 0.58f : (0.48f + gr01 * 0.14f + br01 * 0.06f);
    if (tilt_k > 0.72f) tilt_k = 0.72f;
    float is_nas  = (ut->onset == SC_M || ut->onset == SC_N_CONS) ? ((float)st->coart_q12 * (1.0f / 4096.0f))
                  : ((cur_coda == SC_M || cur_coda == SC_N_CONS) && st->cv_phase == 3u ? 0.70f : 0.0f);
    if (tract == VXT_MONSTR) is_nas = is_nas > 0.35f ? is_nas : 0.35f;

    /* Smooth VOT target: unvoiced closure/fricative lowers voicing gently over 4 ms */
    float vot_target = 1.0f;
    if (st->cv_phase == 0u) vot_target = sing_is_voiced_cons(cur_onset) ? 0.22f : 0.04f;
    else if (st->cv_phase == 1u && !sing_is_voiced_cons(cur_onset) && sing_is_fricative(cur_onset)) vot_target = 0.06f;
    else if (st->cv_phase == 1u && sing_is_voiceless_plosive(cur_onset)) vot_target = 0.16f;
    else if (st->cv_phase == 1u && sing_is_voiced_cons(cur_onset) && sing_is_fricative(cur_onset)) vot_target = 0.55f;
    else if (st->cv_phase == 4u) vot_target = 0.12f;
    /* Whisper reduces voicing gracefully */
    float gv = breath > 85 ? (1.0f - 0.72f * ((float)(breath - 85) / 42.0f)) : 1.0f;
    vot_target *= gv;
    float rel_target = v->gate ? 1.0f : 0.0f;
    const float rel_slew = 1.0f / (0.012f * fs);

    float rob_dt = ((tract == VXT_ROBT) ? 96.0f : (tract == VXT_MONSTR) ? 34.0f : (tract == VXT_SPECTR) ? 3.5f : 185.0f) * inv_fs;
    float vib_dt = (4.8f + ch01 * 1.6f) * inv_fs;
    float det_r  = 0.0012f + ch01 * 0.0065f;
    float inv_n  = n ? 1.0f / (float)n : 1.0f;
    const float slew4ms = 1.0f / (0.004f * fs); /* 4 ms per-sample slew */
    int has_rob = (tract == VXT_ROBT || tract == VXT_CYBG || tract == VXT_MONSTR || tract == VXT_SPECTR);
    float side_sign = (vi & 1u) ? -1.0f : 1.0f;

    for (i = 0u; i < n; i++) {
        float t_sm = (float)(i + 1u) * inv_n;
        st->vot_sm  += slew4ms * (vot_target - st->vot_sm);
        st->cons_sm += slew4ms * (st->cons_target - st->cons_sm);
        st->rel_env += rel_slew * (rel_target - st->rel_env);

        float dt = dt0;
        if (ch01 > 0.01f) {
            st->vib_ph += vib_dt;
            if (st->vib_ph >= 1.0f) st->vib_ph -= 1.0f;
            dt *= (1.0f + fm_sinf(6.2831853f * st->vib_ph) * (0.008f * ch01));
        }

        st->ph0 += dt; if (st->ph0 >= 1.0f) st->ph0 -= 1.0f;
        float gl = sing_glottal(st->ph0, oq);
        float e_side = 0.0f;
        if (ch01 > 0.01f) {
            st->ph1 += dt * (1.0f + det_r); if (st->ph1 >= 1.0f) st->ph1 -= 1.0f;
            st->ph2 += dt * (1.0f - det_r); if (st->ph2 >= 1.0f) st->ph2 -= 1.0f;
            float g1 = sing_glottal(st->ph1, oq);
            float g2 = sing_glottal(st->ph2, oq);
            gl = gl * (1.0f - 0.55f * ch01) + 0.5f * (g1 + g2) * (0.55f * ch01);
            e_side = (g1 - g2) * (0.45f * ch01);
        }
        if (has_rob) {
            st->rob_ph += rob_dt;
            if (st->rob_ph >= 1.0f) st->rob_ph -= 1.0f;
        }
        if (gr01 > 0.01f || tract == VXT_MONSTR) {
            st->sub_ph += dt * 0.5f;
            if (st->sub_ph >= 1.0f) st->sub_ph -= 1.0f;
        }

        /* Band-limited special vocal tracts (zero aliasing buzz) */
        if (tract == VXT_ROBT) {
            float p_raw = (st->ph0 < 0.35f ? 1.0f : -1.0f) + sing_blep(st->ph0, dt) - sing_blep(fmodf(st->ph0 + 0.65f, 1.0f), dt);
            float rm = p_raw * fm_sinf(6.2831853f * st->rob_ph);
            st->rob_lp += 0.42f * ((0.50f * p_raw + 0.28f * rm) - st->rob_lp);
            gl = 0.25f * gl + 0.75f * st->rob_lp;
        } else if (tract == VXT_CYBG) {
            float s_raw = 2.0f * st->ph0 - 1.0f - sing_blep(st->ph0, dt);
            float rm = s_raw * fm_sinf(6.2831853f * st->rob_ph);
            st->rob_lp += 0.45f * ((0.45f * s_raw + 0.38f * rm) - st->rob_lp);
            gl = 0.35f * gl + 0.65f * st->rob_lp;
        } else if (tract == VXT_MONSTR) {
            float diplo = fm_sinf(6.2831853f * st->sub_ph) * (0.6f + 0.4f * fm_sinf(6.2831853f * st->rob_ph));
            gl = gl * 0.80f + diplo * (0.28f + 0.32f * gr01);
        }
        if (gr01 > 0.01f && tract != VXT_MONSTR) {
            float sub = (2.0f * st->sub_ph - 1.0f - sing_blep(st->sub_ph, dt * 0.5f));
            gl += sub * (0.26f * gr01);
        }

        /* Klatt/LF +6 dB/oct lip radiation pre-emphasis + mild spectral tilt (bright clear F2/F3!) */
        float gl_rad = gl - 0.58f * st->gl_prev;
        st->gl_prev = gl;
        st->gl_lp += tilt_k * (gl_rad - st->gl_lp);
        float voiced = st->gl_lp * st->vot_sm;

        /* Pink / LP-filtered breath aspiration — STRICTLY GATED by vot_sm & release env (ZERO tail hiss!) */
        float nz = sing_rand_f(&st->rng);
        st->br_lp1 += 0.16f * (nz - st->br_lp1);
        st->br_lp2 += 0.20f * (st->br_lp1 - st->br_lp2);
        if (br01 > 0.10f) {
            float br_g = (br01 <= 0.65f) ? (br01 * 0.12f) : (0.08f + (br01 - 0.65f) * 0.55f);
            float br_gate = st->vot_sm * st->rel_env;
            if (st->cv_phase == 4u) br_gate *= 0.0f;
            voiced += st->br_lp2 * br_g * br_gate;
        }
        if (tract == VXT_SPECTR) {
            voiced += (st->br_lp1 - st->br_lp2) * (0.06f + 0.10f * br01) * st->vot_sm * st->rel_env;
        }

        /* Klatt 4-Formant CASCADE (F1 -> F2 -> F3 -> F4): unity-DC, ZERO antiformant nulls */
        float y = voiced;
        for (k = 0u; k < 4u; k++) {
            float b = st->prev_b[k] + (kb[k] - st->prev_b[k]) * t_sm;
            float c = st->prev_c[k] + (kc[k] - st->prev_c[k]) * t_sm;
            float a = 1.0f - b - c;
            float yn = a * y + b * st->ky1[k] + c * st->ky2[k];
            if (yn > 4.0f) yn = 4.0f;
            else if (yn < -4.0f) yn = -4.0f;
            st->ky2[k] = st->ky1[k];
            st->ky1[k] = yn;
            y = yn;
        }

        /* Parallel F5 presence shimmer */
        {
            float v3 = voiced - st->f5_s2;
            float v1 = f5_a1 * st->f5_s1 + f5_a2 * v3;
            float v2 = st->f5_s2 + f5_a2 * st->f5_s1 + f5_a3 * v3;
            st->f5_s1 = 2.0f * v1 - st->f5_s1;
            st->f5_s2 = 2.0f * v2 - st->f5_s2;
            y += (v1 * f5_k) * 0.18f;
        }

        /* Parallel nasal murmur (~275 Hz) */
        if (is_nas > 0.02f) {
            float v3 = voiced - st->nas_s2;
            float v1 = na_a1 * st->nas_s1 + na_a2 * v3;
            float v2 = st->nas_s2 + na_a2 * st->nas_s1 + na_a3 * v3;
            st->nas_s1 = 2.0f * v1 - st->nas_s1;
            st->nas_s2 = 2.0f * v2 - st->nas_s2;
            y = y * (1.0f - 0.35f * is_nas) + (v1 * na_k) * (0.48f * is_nas);
        }

        /* Parallel place-of-articulation consonant BP (fric_s1/fric_s2) — strictly gated on release */
        float cons_out = 0.0f;
        if (st->cons_sm > 0.004f && !sing_is_sonorant(act_cons)) {
            float v3 = nz - st->fric_s2;
            float v1 = fr_a1 * st->fric_s1 + fr_a2 * v3;
            float v2 = st->fric_s2 + fr_a2 * st->fric_s1 + fr_a3 * v3;
            st->fric_s1 = 2.0f * v1 - st->fric_s1;
            st->fric_s2 = 2.0f * v2 - st->fric_s2;
            cons_out = (v1 * fr_k) * st->cons_sm * st->rel_env * 0.72f;
        }

        float mono = y * 0.44f + cons_out;

        /* 20 Hz DC blocker (R = 0.9971 @ 44.1 kHz) */
        float dc_y = mono - st->dc_x + 0.9971f * st->dc_y;
        st->dc_x = mono;
        st->dc_y = dc_y;

        /* Gentle choir stereo spread */
        float side = 0.0f;
        if (ch01 > 0.01f) {
            st->choir_lp += tilt_k * (e_side - st->choir_lp);
            float cv3 = st->choir_lp - st->choir_s2;
            float cv1 = f5_a1 * st->choir_s1 + f5_a2 * cv3;
            float cv2 = st->choir_s2 + f5_a2 * st->choir_s1 + f5_a3 * cv3;
            st->choir_s1 = 2.0f * cv1 - st->choir_s1;
            st->choir_s2 = 2.0f * cv2 - st->choir_s2;
            side = (st->choir_lp * 0.16f + (cv1 * f5_k) * 0.12f) * side_sign;
        }

        float amp = (a0 + da * (float)i) * voice_sc * 0.95f;
        float yl = fm_tanhf((dc_y + side) * 1.15f) * 0.72f * amp;
        float yr = fm_tanhf((dc_y - side) * 1.15f) * 0.72f * amp;
        if (yl > 0.92f) yl = 0.92f; else if (yl < -0.92f) yl = -0.92f;
        if (yr > 0.92f) yr = 0.92f; else if (yr < -0.92f) yr = -0.92f;
        out_l[i] += yl;
        out_r[i] += yr;
    }

    for (k = 0u; k < 4u; k++) {
        st->prev_b[k] = kb[k];
        st->prev_c[k] = kc[k];
    }
}
#endif

static void sing_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
#if !defined(__PI32V2__)
    /* Host builds route through ENG_RENDER_F32 -> voxsing_render_f32; keep safe mono fallback */
    float fl[CTL], fr[CTL];
    uint32_t i;
    if (n > CTL) n = CTL;
    memset(fl, 0, n * sizeof(float));
    memset(fr, 0, n * sizeof(float));
    voxsing_render_f32(t, v, fl, fr, n, m);
    for (i = 0u; i < n; i++) {
        float y = 0.5f * (fl[i] + fr[i]) * 32768.0f;
        out[i] += clamp((int32_t)y, -32767, 32767);
    }
#else
    /* Compact fixed-point fallback for PI32V2 MCU target */
    uint32_t ti = (uint32_t)(t - trk) % NTRK;
    uint32_t vi = (uint32_t)(v - t->v);
    if (vi >= UL_SING_POLY) return;
    sing_vst_t *st = &sing_vst[ti][vi];
    const ul_sing_cfg_t *cfg = &ul_sing_cfg[ti];
    if (!cfg->unit_cnt) return;
    const ul_sing_unit_t *ut = &cfg->units[st->unit_idx % cfg->unit_cnt];
    uint32_t v_idx = ut->v1 % SV_N;
    int32_t fa1[3], fa2[3], fa3[3], fkq[3];
    uint32_t k, i;
    for (k = 0u; k < 3u; k++)
        vxp_svf_coef((int32_t)SING_VF[v_idx][k], (int32_t)VXP_BASE_BW[k], &fa1[k], &fa2[k], &fa3[k], &fkq[k]);
    for (i = 0u; i < n; i++) {
        v->ph[0] += m->inc;
        int32_t x = osc_saw(v->ph[0], m->inc) >> 3;
        int32_t sum = 0;
        for (k = 0u; k < 3u; k++) {
            int32_t v3 = x - st->s2[k];
            int32_t v1 = (fa1[k] * st->s1[k] + fa2[k] * v3) >> 13;
            int32_t v2 = st->s2[k] + ((fa2[k] * st->s1[k] + fa3[k] * v3) >> 13);
            st->s1[k] = clamp(2 * v1 - st->s1[k], -120000, 120000);
            st->s2[k] = clamp(2 * v2 - st->s2[k], -120000, 120000);
            sum += (v1 * fkq[k]) >> 12;
        }
        out[i] += voice_amp(soft_knee(sum, 20000), m, i);
    }
#endif
}

static const preset_t VOXSING_PRESETS[] = {
    /* TRACT, MODE, LANG, SPEED, FSHFT, BREAT, GROWL, CHOIR */
    {"SING INIT",       {VXT_ALTO,   SING_ADV_AUTO, SING_LANG_ES, 68, 62, 16,  0, 32}, { 4, 86, 118, 46}, 18, 0, FX(0, 22, 22, 54), PAT(5)},
    {"SPANISH CHOIR",    {VXT_SOPR,   SING_ADV_AUTO, SING_LANG_ES, 64, 64, 16,  0, 74}, { 8, 90, 120, 60}, 20, 0, FX(0, 32, 24, 66), PAT(5)},
    {"ENGLISH CHOIR",   {VXT_ALTO,   SING_ADV_AUTO, SING_LANG_EN, 72, 62, 18,  0, 72}, { 8, 88, 118, 56}, 20, 0, FX(0, 28, 22, 62), PAT(5)},
    {"WORD FLOW",       {VXT_TENR,   SING_ADV_WORD, SING_LANG_ES, 72, 60, 16,  8, 44}, { 4, 92, 122, 48}, 22, 0, FX(0, 22, 26, 52), PAT(5)},
    {"AUTO PHRASE",     {VXT_SOPR,   SING_ADV_AUTO, SING_LANG_ES, 66, 66, 18,  0, 66}, { 6, 94, 124, 58}, 20, 0, FX(0, 28, 28, 64), PAT(5)},
    {"ROBOT TEXT",      {VXT_ROBT,   SING_ADV_AUTO, SING_LANG_EN, 88, 64, 14, 24,  8}, { 0, 76, 116, 26}, 24, 0, FX(4, 18, 22, 36), PAT(13)},
    {"CYBORG SING",     {VXT_CYBG,   SING_ADV_PHON, SING_LANG_EN, 96, 72, 20, 30, 24}, { 2, 74, 114, 30}, 28, 0, FX(6, 22, 24, 44), PAT(3)},
    {"GREGORIAN TEXT",  {VXT_BASS,   SING_ADV_WORD, SING_LANG_ES, 48, 48, 14, 18, 76}, {12, 94, 122, 68}, 16, 0, FX(0, 36, 28, 74), PAT(5)},
    {"ANGEL SING",      {VXT_CHLD,   SING_ADV_AUTO, SING_LANG_EN, 60, 68, 18,  0, 92}, {10, 92, 122, 74}, 18, 0, FX(0, 38, 32, 78), PAT(5)},
    {"WHISPER SING",    {VXT_SOPR,   SING_ADV_AUTO, SING_LANG_ES, 76, 66, 94,  0, 56}, {10, 92, 114, 76}, 16, 0, FX(0, 30, 34, 70), PAT(5)},
    {"SPANISH BARITONE",{VXT_BARITN, SING_ADV_WORD, SING_LANG_ES, 64, 62, 18, 10, 48}, { 6, 88, 120, 52}, 20, 0, FX(0, 24, 24, 58), PAT(5)},
    {"CONTRALTO",       {VXT_CONTRL, SING_ADV_AUTO, SING_LANG_ES, 62, 62, 20,  6, 68}, {10, 90, 120, 60}, 18, 0, FX(0, 30, 26, 64), PAT(5)},
    {"GREGORIAN MONK",  {VXT_BARITN, SING_ADV_WORD, SING_LANG_ES, 46, 52, 14, 14, 82}, {16, 94, 122, 74}, 14, 0, FX(0, 34, 30, 84), PAT(5)},
    {"SPECTRAL TEXT",   {VXT_SPECTR, SING_ADV_AUTO, SING_LANG_EN, 58, 68, 42,  0, 82}, {18, 94, 118, 80}, 16, 0, FX(0, 36, 40, 82), PAT(5)},
    {"GORILLA SING",    {VXT_MONSTR, SING_ADV_WORD, SING_LANG_EN, 70, 54, 28, 76, 16}, { 4, 82, 114, 38}, 24, 1, FX(4, 10, 16, 42), PAT(8)},
    {"ALIEN MESSAGE",   {VXT_MONSTR, SING_ADV_PHON, SING_LANG_EN, 92, 92, 34, 48, 64}, { 4, 84, 114, 52}, 28, 0, FX(4, 28, 42, 68), PAT(3)},
    /* 16..23: v5.28 Clear Diction EN/ES Test Phrases */
    {"PHRASE HELLO WORLD",{VXT_ALTO,  SING_ADV_AUTO, SING_LANG_EN, 58, 62,  8,  0, 28}, { 4, 88, 122, 42}, 18, 0, FX(0, 18, 18, 44), PAT(5)},
    {"PHRASE CLEAR MUSIC",{VXT_TENR,  SING_ADV_AUTO, SING_LANG_EN, 56, 60,  8,  0, 32}, { 4, 90, 124, 44}, 18, 0, FX(0, 16, 18, 42), PAT(5)},
    {"PHRASE FUTURE",    {VXT_SOPR,   SING_ADV_AUTO, SING_LANG_EN, 54, 64,  6,  0, 38}, { 6, 90, 122, 48}, 18, 0, FX(0, 22, 22, 48), PAT(5)},
    {"PHRASE COUNT 1-5", {VXT_BARITN, SING_ADV_AUTO, SING_LANG_EN, 52, 58,  6,  0, 18}, { 4, 86, 120, 38}, 18, 0, FX(0, 14, 14, 36), PAT(5)},
    {"PHRASE OPEN SKY",  {VXT_CONTRL, SING_ADV_AUTO, SING_LANG_EN, 54, 62,  8,  0, 44}, { 6, 90, 122, 50}, 18, 0, FX(0, 22, 24, 52), PAT(5)},
    {"PHRASE HOLA MUNDO",{VXT_TENR,   SING_ADV_AUTO, SING_LANG_ES, 58, 60,  8,  0, 30}, { 4, 88, 122, 42}, 18, 0, FX(0, 18, 18, 44), PAT(5)},
    {"PHRASE CANTA LUZ", {VXT_SOPR,   SING_ADV_AUTO, SING_LANG_ES, 56, 64,  8,  0, 48}, { 6, 90, 124, 48}, 18, 0, FX(0, 24, 22, 52), PAT(5)},
    {"PHRASE TIERRA",    {VXT_BARITN, SING_ADV_AUTO, SING_LANG_ES, 50, 56,  6,  4, 36}, { 6, 92, 122, 46}, 18, 0, FX(0, 20, 20, 48), PAT(5)},
};

static const engine_t ENG_VOXSING = {
    .name = "TTS-VOX",
    .page_title = {"TEXT", "TTS-VOX"},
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
