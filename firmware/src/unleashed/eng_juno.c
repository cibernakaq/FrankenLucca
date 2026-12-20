/* SPDX-License-Identifier: GPL-3.0-only */
/* JUNO: Juno-106 / Behringer JN-80 / Saadet v1.1.0 style DCO + IR3109/BA662 4-pole OTA ladder + HPF
 * (fm-106 / KR-106 via Optimist, ported & enhanced for Felucca Unleashed).
 *   - Preserves P_E0..P_E7 & JUNO_PRESETS[0..9] 100% compatibility
 *   - VCA Mode (ENV vs GATE) & VCF Env Polarity (+ vs INV)
 *   - Per-voice LFO Delay Ramp
 *   - Dual-BBD Stereo Chorus (OFF / I / II / I+II) in juno_post (Mid in out[], Side in juno_side[])
 *   - Exact Hz Self-Oscillation calibration (clean self-oscillation seed & calibrated 100% keytrack)
 * EDIT 1 (DCO): WAVE, PW, SUB, NOIS   EDIT 2 (VCF): CUT, RES, KEY, HPF */
#include "juno_dsp.h"

#define JUNO_POLY    16u
#define JUNO_BBD_LEN 512u

enum { JUNO_VCA_ENV = 0, JUNO_VCA_GATE = 1 };
enum { JUNO_VCF_POS = 0, JUNO_VCF_INV  = 1 };
enum { JUNO_CHO_OFF = 0, JUNO_CHO_M_I  = 1, JUNO_CHO_M_II = 2, JUNO_CHO_M_I_II = 3 };

typedef struct {
    uint8_t vca_mode;    /* 0 = ENV (ADSR), 1 = GATE (instant gate + fast anti-click release) */
    uint8_t vcf_inv;     /* 0 = + (normal), 1 = INV (inverted VCF envelope polarity) */
    uint8_t lfo_delay;   /* 0..127 LFO delay ramp time (0 = off) */
    uint8_t cho_mode;    /* 0 = OFF, 1 = I, 2 = II, 3 = I+II */
    uint8_t cho_mix;     /* 0 = default (127 when cho_mode != 0), 1..128 => mix 0..127 */
    uint8_t hz_cal_off;  /* 0 = exact Hz self-osc & 100% keytrack calibration ON, 1 = raw legacy */
    uint8_t rsv[2];
} ul_juno_cfg_t;

static ul_juno_cfg_t ul_juno_cfg[NTRK];
static int32_t juno_side[NPART][CTL];
static uint8_t juno_sd[NPART];

typedef struct {
    juno_vs_t v[NVOICE];
    juno_hpf_t h;
    struct { juno_rset_t r; uint8_t res1; } rc;
    uint16_t gate_q15[NVOICE];
    uint16_t lfo_cnt[NVOICE];
    uint16_t lfo_ramp[NVOICE];
    int32_t  bbd_l[JUNO_BBD_LEN];
    int32_t  bbd_r[JUNO_BBD_LEN];
    uint32_t bbd_wr;
    uint32_t bbd_ph;
    int32_t  bbd_lp_l[2];
    int32_t  bbd_lp_r[2];
    uint8_t  bbd_tail;
} juno_mem_t;
ENG_MEM_FITS("JUNO", sizeof(juno_mem_t));
AINL juno_mem_t *juno_mem(uint32_t p) { return (juno_mem_t *)ENG_MEM(p); }

static void ul_juno_set_vca_mode(uint32_t ti, uint8_t mode)
{
    ul_juno_cfg[ti % NTRK].vca_mode = mode ? JUNO_VCA_GATE : JUNO_VCA_ENV;
}

static void ul_juno_set_vcf_pol(uint32_t ti, uint8_t inv)
{
    ul_juno_cfg[ti % NTRK].vcf_inv = inv ? JUNO_VCF_INV : JUNO_VCF_POS;
}

static void ul_juno_set_lfo_delay(uint32_t ti, uint8_t delay)
{
    ul_juno_cfg[ti % NTRK].lfo_delay = delay > 127u ? 127u : delay;
}

static void ul_juno_set_chorus(uint32_t ti, uint8_t mode, uint8_t mix)
{
    ul_juno_cfg_t *c = &ul_juno_cfg[ti % NTRK];
    c->cho_mode = mode <= JUNO_CHO_M_I_II ? mode : JUNO_CHO_OFF;
    c->cho_mix  = mix > 127u ? 128u : (uint8_t)(mix + 1u);
}

static void ul_juno_set_hz_cal(uint32_t ti, uint8_t on)
{
    ul_juno_cfg[ti % NTRK].hz_cal_off = on ? 0u : 1u;
}

static void ul_juno_reset_cfg(uint32_t ti)
{
    memset(&ul_juno_cfg[ti % NTRK], 0, sizeof(ul_juno_cfg[0]));
}

FAST(juno) AINL juno_vs_t *juno_vs(const track_t *t, const voice_t *v)
{
    return &juno_mem((uint32_t)(t - trk) % NPART)->v[(uint32_t)(v - t->v) % NVOICE];
}

static void juno_note_on(track_t *t, voice_t *v)
{
    uint32_t p_idx = (uint32_t)(t - trk) % NPART;
    uint32_t vi = (uint32_t)(v - t->v) % NVOICE;
    juno_mem_t *jm = juno_mem(p_idx);
    juno_vs_t *s = &jm->v[vi];
    const int16_t *p = t->p;
    const ul_juno_cfg_t *cfg = &ul_juno_cfg[(uint32_t)(t - trk) % NTRK];
    if (!v->env && !v->env_out) {
        memset(s, 0, sizeof *s);
        s->nseed = 123456789u + (uint32_t)v->note * 987654321u;
        s->vseed = 123456789u + (uint32_t)v->note * 31u;
        jm->gate_q15[vi] = 0u;
    }
    jm->lfo_cnt[vi]  = 0u;
    jm->lfo_ramp[vi] = cfg->lfo_delay ? 0u : 32767u;

    /* Clean self-oscillation seed (Saadet v1.1.0 calibration) */
    if (!p[P_E0] && !p[P_E2] && !p[P_E3] && p[P_E5] >= 75) {
        if (!s->z[0] && !s->z[1]) {
            s->z[0] = 600 << 9;
            s->z[1] = -(300 << 9);
        }
        if (!cfg->hz_cal_off)
            s->slew = 0; /* Lock immediately to target Hz without startup RC sweep */
    }
}

static FAST(juno) int32_t juno_amp(track_t *t, voice_t *v, int32_t adsr)
{
    uint32_t ti = (uint32_t)(t - trk) % NTRK;
    uint32_t p_idx = ti % NPART;
    uint32_t vi = (uint32_t)(v - t->v) % NVOICE;
    juno_mem_t *jm = juno_mem(p_idx);
    const ul_juno_cfg_t *cfg = &ul_juno_cfg[ti];
    int32_t env_in = adsr;

    if (cfg->vca_mode == JUNO_VCA_GATE) {
        int32_t g = (int32_t)jm->gate_q15[vi];
        if (!v->active || v->stage == 0u) {
            g = 0;
        } else if (v->gate) {
            g += (32767 - g + 1) >> 1;
        } else {
            g -= (g + 3) >> 2;
            if (g < 8) g = 0;
        }
        jm->gate_q15[vi] = (uint16_t)clamp(g, 0, 32767);
        env_in = g;
    }

    uint32_t i = (uint32_t)env_in >> 7, f = (uint32_t)env_in & 127u;
    int32_t a;
    if (i >= 255u)
        return JUNO_DTAB(VCA_HW, 255u);
    a = JUNO_DTAB(VCA_HW, i);
    return a + (((JUNO_DNEXT(VCA_HW, a, i) - a) * (int32_t)f) >> 7);
}

static FAST(juno) void juno_render(track_t *t, voice_t *v, int32_t *__restrict out, uint32_t n, const vmod_t *m)
{
    uint32_t ti = (uint32_t)(t - trk) % NTRK;
    uint32_t p_idx = ti % NPART;
    uint32_t vi = (uint32_t)(v - t->v) % NVOICE;
    const int16_t *p = t->p;
    juno_mem_t *jm = juno_mem(p_idx);
    juno_vs_t *s = &jm->v[vi];
    const ul_juno_cfg_t *cfg = &ul_juno_cfg[ti];
    juno_ctl_t c;
    int32_t y[CTL], ea = ENV1_FLT_AMT(p), envp = (m->envq15 * ea) >> 8, pw;
    int32_t ea_pol = cfg->vcf_inv ? -ea : ea;
    int32_t lfo_flt = m->cutoff - envp;
    int32_t shape_off = (m->shape >> 8) - 64;
    uint32_t wave = (uint32_t)p[P_E0] & 3u, i;
    uint32_t keytrk, note88;

    if (n > CTL)
        n = CTL;

    /* Per-voice LFO Delay Ramp */
    if (cfg->lfo_delay > 0u) {
        uint32_t cnt = jm->lfo_cnt[vi];
        uint32_t hold_b = (uint32_t)cfg->lfo_delay * 8u;
        uint32_t ramp_b = (uint32_t)cfg->lfo_delay * 8u + 16u;
        uint32_t r_q15;
        if (cnt < hold_b) {
            r_q15 = 0u;
        } else {
            uint32_t el = cnt - hold_b;
            r_q15 = el >= ramp_b ? 32767u : (el * 32767u) / ramp_b;
        }
        jm->lfo_cnt[vi] = (uint16_t)(cnt < 65000u ? cnt + 1u : cnt);
        jm->lfo_ramp[vi] = (uint16_t)r_q15;
        lfo_flt   = (lfo_flt * (int32_t)r_q15) >> 15;
        shape_off = (shape_off * (int32_t)r_q15) >> 15;
    }

    c.inc = m->inc;
    c.saw = (uint8_t)(wave & 1u);
    c.pulse = (uint8_t)(wave >> 1);
    c.sub = (uint8_t)clamp(p[P_E2], 0, 127);
    c.noise = (uint8_t)clamp(p[P_E3], 0, 127);
    pw = p[P_E1] + shape_off;
    c.pw = (uint8_t)clamp(pw, 0, 105);
    c.res = (uint8_t)clamp(p[P_E5], 0, 127);
    if (jm->rc.res1 != c.res + 1u) {
        juno_res_at(&jm->rc.r, c.res);
        jm->rc.res1 = (uint8_t)(c.res + 1u);
    }
    c.r = jm->rc.r;

    /* Exact Hz self-oscillation seed guard if RES is swept up mid-note with DCOs off */
    if (!c.saw && !c.pulse && !c.sub && !c.noise && c.res >= 80u) {
        int32_t z_abs = (s->z[0] < 0 ? -s->z[0] : s->z[0]) + (s->z[1] < 0 ? -s->z[1] : s->z[1]) +
                        (s->z[2] < 0 ? -s->z[2] : s->z[2]) + (s->z[3] < 0 ? -s->z[3] : s->z[3]);
        if (z_abs < (8 << 9))
            s->z[0] += (32 << 9);
    }

    /* Keytracking & Exact Hz Self-Oscillation calibration */
    {
        int32_t k_raw = clamp(p[P_E6], 0, 127);
        int32_t cut14 = clamp(p[P_E4], 0, 127) << 7;
        if (!cfg->hz_cal_off) {
            int32_t p16_fine = (m->pitch16 << 4) + ((m->fine * 2) / 37);
            note88 = (uint32_t)clamp(p16_fine, 0, 32767);
            keytrk = (k_raw == 127) ? 260u : (uint32_t)k_raw * 2u;
            /* Calibrate 100% keytrack around concert A4=440 Hz / C4=261.63 Hz when CUT is centered (64) */
            if (k_raw == 127 && !c.saw && !c.pulse && !c.sub && !c.noise && c.res >= 85u) {
                cut14 = clamp(cut14 - 1846, 0, 0x3FFF);
            }
        } else {
            note88 = (uint32_t)v->pitch16 << 4;
            keytrk = (uint32_t)k_raw * 2u;
        }
        /* v5.28: Subtle per-voice J-106 analog card tolerance (deterministic ±0.6% cutoff offset) */
        int32_t card_tol = (int32_t)((vi * 37u + 13u) & 31u) - 16;
        c.dac = (uint16_t)juno_dac(clamp(cut14 + card_tol * 4, 0, 0x3FFF), lfo_flt >> 1, (uint32_t)m->envq15 >> 1, ea_pol * 2, keytrk, note88);
    }

    juno_run(s, &c, y, n);
    {
        int32_t acc = m->amp0 * (int32_t)CTL, step = m->amp1 - m->amp0;
        for (i = 0; i < n; i++, acc += step) {
            /* v5.28: Gentle IR3109 OTA nonlinear soft saturation */
            int32_t yo = soft_knee(y[i] >> 3, 24000);
            out[i] += (yo * (acc >> CTL_LOG2)) >> 12;
        }
    }
}

/* 4-point Hermite BBD interpolation, Q15 fraction */
static FAST(juno) inline int32_t juno_bbd_herm(int32_t fr, int32_t y0, int32_t y1, int32_t y2, int32_t y3)
{
    int32_t c1 = (y2 - y0) >> 1, c2 = y0 - y1 + (y2 - y1) - ((y1 - (y2 << 1) + y3) >> 1);
    int32_t c3 = ((y3 - y0) >> 1) + y1 - y2 + ((y1 - y2) >> 1);
    int64_t a = (((int64_t)c3 * fr) >> 15) + c2;
    a = ((a * fr) >> 15) + c1;
    return (int32_t)(((a * fr) >> 15) + y1);
}

static FAST(juno) inline int32_t juno_bbd_tap(const int32_t *ln, uint32_t w, int32_t d)
{
    uint32_t r1 = (w - 1u - (uint32_t)(d >> 16)) & (JUNO_BBD_LEN - 1u);
    return juno_bbd_herm((d >> 1) & 0x7FFF,
                         ln[(r1 + 1u) & (JUNO_BBD_LEN - 1u)],
                         ln[r1],
                         ln[(r1 - 1u) & (JUNO_BBD_LEN - 1u)],
                         ln[(r1 - 2u) & (JUNO_BBD_LEN - 1u)]);
}

/* 9.66 kHz MN3009 BBD reconstruction low-pass */
static FAST(juno) inline int32_t juno_bbd_lp(int32_t *s, int32_t in)
{
    int32_t v3 = in - s[1];
    int32_t v1 = (int32_t)(((int64_t)11534 * s[0] + (int64_t)9527 * v3) >> 15);
    int32_t v2 = s[1] + (int32_t)(((int64_t)27066 * v1) >> 15);
    s[0] = (v1 << 1) - s[0];
    s[1] = (v2 << 1) - s[1];
    return v2;
}

static FAST(juno) uint32_t juno_post(track_t *t, int32_t *out, uint32_t n)
{
    uint32_t ti = (uint32_t)(t - trk) % NTRK;
    uint32_t p_idx = ti % NPART;
    juno_mem_t *jm = juno_mem(p_idx);
    const ul_juno_cfg_t *cfg = &ul_juno_cfg[ti];
    uint32_t i;

    juno_couple(&jm->h.cpl, out, n);
    juno_hpf(&jm->h, (uint32_t)t->p[P_E7] & 3u, out, n);

    if (cfg->cho_mode == JUNO_CHO_OFF || n == 0u || n > CTL) {
        juno_sd[p_idx] = 0u;
        jm->bbd_tail = 0u;
        return 0u;
    }

    int any_in = 0;
    for (i = 0u; i < n; i++) {
        if (out[i] != 0) {
            any_in = 1;
            break;
        }
    }
    if (any_in) {
        jm->bbd_tail = 16u;
    } else if (jm->bbd_tail > 0u) {
        jm->bbd_tail--;
    } else {
        juno_sd[p_idx] = 0u;
        return 0u;
    }

    /* Dual-BBD Stereo Chorus (I = 0.514 Hz, II = 0.842 Hz, I+II = 7.85 Hz) */
    static const uint32_t RATE_Q16[3] = { 33686u, 55181u, 514458u }; /* Hz * 65536 */
    static const int32_t  DEPTH_Q16[3] = { 94, 75, 16 };
    uint32_t cm = (uint32_t)(cfg->cho_mode - 1u) % 3u;
    uint32_t inc = (uint32_t)(((uint64_t)RATE_Q16[cm] * 65536ull) / (uint32_t)FS);
    int32_t  dep = DEPTH_Q16[cm];
    int32_t  ctr = (int32_t)((154u * (uint32_t)FS) / 44100u);
    uint32_t mix = cfg->cho_mix ? (uint32_t)(cfg->cho_mix - 1u) : 127u;
    if (mix > 127u) mix = 127u;
    int32_t gd = 32768 - (int32_t)(((32768 - 21209) * mix) / 127u);
    int32_t gw = (int32_t)((30892u * mix) / 127u);
    uint32_t w = jm->bbd_wr, ph = jm->bbd_ph;

    for (i = 0u; i < n; i++) {
        int32_t x = clamp(out[i], -3000000, 3000000);
        jm->bbd_l[w] = x;
        jm->bbd_r[w] = x;
        ph += inc;
        int32_t tri = (int32_t)(ph >> 16) - 32768;
        tri = ((tri < 0 ? -tri : tri) - 16384) << 1;
        int32_t d = tri * dep;
        int32_t wl = juno_bbd_lp(jm->bbd_lp_l, juno_bbd_tap(jm->bbd_l, w, (ctr << 16) + d));
        int32_t wr = juno_bbd_lp(jm->bbd_lp_r, juno_bbd_tap(jm->bbd_r, w, ((ctr + 2) << 16) - d));
        w = (w + 1u) & (JUNO_BBD_LEN - 1u);
        int32_t L = (int32_t)(((int64_t)x * gd + (int64_t)wl * gw) >> 15);
        int32_t R = (int32_t)(((int64_t)x * gd + (int64_t)wr * gw) >> 15);
        out[i] = (L + R) >> 1;
        juno_side[p_idx][i] = (L - R) >> 1;
    }
    jm->bbd_wr = w;
    jm->bbd_ph = ph;
    juno_sd[p_idx] = 1u;
    return jm->bbd_tail > 0u ? 1u : 0u;
}

static const char *const N_JUNO_WAVE[] = {"OFF", "SAW", "PULSE", "BOTH"};
static const char *const N_JUNO_HPF[] = {"BOOST", "FLAT", "236", "754"};

static const preset_t JUNO_PRESETS[] = {
    /* {WAVE, PW, SUB, NOIS, CUT, RES, KEY, HPF}, {A D S R}, fenv, mono */
    {"JUNO INIT",   {1,  0,  0,  0, 127,  0,  0, 1}, { 0, 64, 127, 30},   0, 0, FX(0,  0,  0,  0), PAT(4)},
    {"JUNO STRINGS",  {1,  0,  0,  0,  62, 10, 40, 2}, {70, 80, 110, 80},  10, 0, FX(0, 60,  4, 14), PAT(5)},
    {"JUNO PWM PAD", {2, 40, 30,  0,  58, 18, 30, 1}, {90, 90, 115, 95},   8, 0, FX(0, 70,  6, 16), PAT(5)},
    {"JUNO BRASS",  {1,  0, 40,  0,  38, 20, 50, 1}, {18, 70,  80, 40},  40, 0, FX(0, 35,  4, 10), PAT(6)},
    {"JUNO BASS",   {3, 60, 90,  0,  30, 40, 60, 0}, { 0, 58,  40, 20},  44, 1, FX(0,  0,  0,  5), PAT(2)},
    {"JUNO SYNCLAVIER",  {2, 90,  0,  0,  48, 70, 80, 2}, { 0, 50,  30, 30},  50, 0, FX(0, 30,  8, 12), PAT(4)},
    {"JUNO HOLLOW", {2, 20,  0, 10,  70, 90, 64, 3}, {30, 70,  90, 70}, -20, 0, FX(0, 55,  6, 14), PAT(5)},
    {"JUNO ORGAN",  {2,  0, 80,  0,  90,  0,  0, 1}, { 0, 64, 127, 12},   0, 0, FX(0, 50,  0, 10), PAT(6)},
    {"TWIN JUNO CHORUS",  {3, 36,  0, 18,  84, 34, 24, 1}, { 8, 86, 110, 54},  28, 0, FX(0, 32,  8, 16), PAT(5)},
    {"DUAL JUNO LAYER",  {2, 28,  4, 22,  92, 26, 16, 1}, {20, 90, 118, 66},  20, 0, FX(0, 40,  8, 18), PAT(5)},
    /* 10..39: Clean-room classics inspired by OSS kr106 / junox / tal-noisemaker */
    {"JUNO 60 PAD",       {3, 32, 36,  4,  68, 20, 40, 1}, {52, 88, 114, 78},  16, 0, FX(0, 68,  8, 22), PAT(5)},
    {"CHORUS STRINGS",    {1,  0, 24,  6,  74, 14, 54, 2}, {68, 92, 116, 86},  12, 0, FX(0, 82,  6, 20), PAT(5)},
    {"SUB PUNCH BASS",    {2, 24,112,  0,  36, 36, 48, 0}, { 0, 56,  52, 22},  46, 1, FX(4,  0,  0,  6), PAT(2)},
    {"JUNO ACID 106",     {1,  0, 48,  0,  26, 94, 64, 0}, { 0, 62,  32, 18},  56, 1, FX(8,  0,  6,  8), PAT(1)},
    {"80S BRASS 106",     {1,  0, 32,  4,  44, 24, 56, 1}, {16, 74,  90, 42},  42, 0, FX(0, 44,  6, 14), PAT(6)},
    {"PWM VELVET PAD",    {2, 64, 20,  0,  62, 22, 42, 1}, {78, 94, 118, 92},  14, 0, FX(0, 74, 10, 24), PAT(5)},
    {"RESO LEAD 106",     {3, 44, 28,  0,  58, 72, 76, 1}, { 2, 72, 104, 34},  36, 1, FX(4, 34, 14, 16), PAT(4)},
    {"JUNO PLUCK BASS",   {3, 48, 96,  0,  28, 32, 44, 0}, { 0, 52,  16, 20},  50, 1, FX(0, 18,  0,  8), PAT(2)},
    {"E PIANO 106",       {2, 16, 40,  0,  52, 28, 68, 2}, { 0, 76,  38, 48},  28, 0, FX(0, 48, 10, 18), PAT(6)},
    {"HARPSICHORD 106",   {2, 86,  0,  4,  88, 38, 84, 3}, { 0, 62,  24, 36},  24, 0, FX(0, 24,  8, 16), PAT(6)},
    {"SYNCRO LEAD",       {1,  0, 56,  6,  64, 64, 88, 1}, { 0, 68, 108, 30},  32, 1, FX(6, 40, 12, 14), PAT(4)},
    {"WARM DETUNE",       {3, 52, 42,  4,  70, 16, 36, 1}, {40, 86, 114, 72},  18, 0, FX(0, 78,  8, 22), PAT(5)},
    {"FUNK BRASS",        {3, 30, 24,  0,  34, 32, 58, 1}, { 6, 60,  74, 30},  48, 0, FX(4, 38,  4, 12), PAT(6)},
    {"OCTAVE SUB BASS",   {2, 12,124,  0,  32, 24, 40, 0}, { 0, 64,  68, 24},  38, 1, FX(6,  0,  0,  6), PAT(2)},
    {"MARIMBA 106",       {2, 36,  0,  0,  46, 44, 60, 2}, { 0, 48,   0, 38},  36, 0, FX(0, 22, 14, 20), PAT(3)},
    {"CLAVINET 106",      {2, 80, 16,  0,  42, 48, 72, 2}, { 0, 54,  18, 24},  46, 0, FX(4, 20,  6, 10), PAT(6)},
    {"TAPE CHORD PAD",    {3, 58, 32, 12,  54, 26, 34, 2}, {62, 90, 112, 84},  14, 0, FX(4, 66, 12, 24), PAT(5)},
    {"WHISTLE SELF",      {0,  0,  0,  0,  64,122,127, 1}, {10, 80, 116, 44},   0, 1, FX(0, 28, 18, 24), PAT(4)},
    {"NOISE SWEEP 106",   {0,  0,  0,116,  42, 82, 48, 2}, {38, 92,  84, 78},  44, 0, FX(0, 52, 20, 28), PAT(13)},
    {"ARP BASS 106",      {1,  0, 80,  0,  34, 46, 52, 0}, { 0, 48,  26, 18},  44, 1, FX(0, 16, 10,  8), PAT(2)},
    {"PWM SOLO 106",      {2, 72, 18,  0,  76, 42, 78, 1}, { 4, 74, 108, 36},  26, 1, FX(4, 48, 14, 18), PAT(4)},
    {"ANALOG HORN",       {1,  0, 16,  0,  50, 18, 52, 1}, {24, 80, 102, 46},  30, 0, FX(0, 36,  6, 16), PAT(6)},
    {"CHIME PLUCK",       {2, 68,  0,  0,  60, 56, 86, 3}, { 0, 56,  14, 46},  38, 0, FX(0, 34, 16, 22), PAT(7)},
    {"DARK CELLO PAD",    {1,  0, 64,  6,  46, 22, 38, 1}, {66, 92, 114, 82},  16, 0, FX(0, 64,  8, 20), PAT(5)},
    {"LOFI JUNO KEYS",    {3, 40, 28, 16,  66, 28, 62, 2}, { 0, 68,  62, 42},  22, 0, FX(4, 58, 10, 18), PAT(6)},
    {"LASER TOM 106",     {0,  0,  0, 18,  30,112, 64, 1}, { 0, 44,   0, 28},  60, 1, FX(4,  0, 10, 14), PAT(1)},
    {"POLY FANFARE",      {3, 22, 38,  0,  56, 26, 60, 1}, {10, 74, 102, 44},  38, 0, FX(0, 46,  8, 16), PAT(6)},
    {"PORTA BASS 106",    {1,  0, 92,  0,  40, 54, 48, 0}, { 0, 64,  86, 24},  36, 1, FX(8, 12,  4,  8), PAT(2)},
    {"AIR CHOIR 106",     {2, 50, 24, 34,  68, 34, 44, 2}, {74, 94, 114, 88},  12, 0, FX(0, 76, 12, 26), PAT(5)},
    {"BELL 106",          {2, 82,  0,  0,  72, 68, 96, 3}, { 0, 68,  20, 64},  30, 0, FX(0, 42, 16, 24), PAT(7)},
    /* 40..43 (+4): Roland 80s Poly Classics */
    {"JP-80S FANFARE",    {1,  0, 36,  2,  48, 22, 58, 1}, {14, 76,  96, 46},  38, 0, FX(0, 48,  8, 16), PAT(6)},
    {"JX-8P POLY PAD",    {2, 46, 16,  6,  56, 20, 44, 1}, {72, 92, 116, 86},  12, 0, FX(0, 72, 10, 22), PAT(5)},
    {"JUNO CHORUS KEYS",  {2, 34, 20,  0,  58, 24, 66, 2}, { 0, 74,  44, 46},  26, 0, FX(0, 62, 10, 18), PAT(6)},
    {"MKS-80 SUPER BASS", {1, 28, 82,  0,  32, 34, 52, 1}, { 0, 60,  64, 22},  36, 1, FX(6,  8,  0,  6), PAT(2)},
};

static const engine_t ENG_JUNO = {
    .name = "J-106",
    .page_title = {"DCO", "VCF"},
    .edit = {
        PN("WAVE", F_ENUM,   0, 3,   1, N_JUNO_WAVE),
        PU("PW",   F_PCT,    0, 127, 0, 0),
        PU("SUB",  F_PCT,    0, 127, 0, 0),
        PU("NOIS", F_PCT,    0, 127, 0, 0),
        PU("CUT",  F_CUTOFF, 0, 127, 127, 0),
        PU("RES",  F_PCT,    0, 127, 0, 0),
        PU("KEY",  F_PCT,    0, 127, 0, 0),
        PN("HPF",  F_ENUM,   0, 3,   1, N_JUNO_HPF),
    },
    .presets = JUNO_PRESETS,
    .npresets = NELEM(JUNO_PRESETS),
    .knob = {P_E4, P_E5, P_E1, P_REL},
    .poly = JUNO_POLY,
    .mem = sizeof(juno_mem_t),
    .note_on = juno_note_on,
    .render = juno_render,
    .amp = juno_amp,
    .post = juno_post,
};
