/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hugelton Instruments
 * Copyright (C) 2026 OSCILL/R (DUELL 1.5.1)
 * Adapted for Felucca Unleashed v0.14:
 *   1. Five Universal Per-Track Macros (TIMBRE, ENV, FILTER, CHARACTER, MOTION)
 *   2. Matrix Destination MD_MRPH live morph modulation
 *   3. Velocity Layer Crossfade (XFADE 0..100%)
 *   4. Smart MORPH helpers (SMART/WILD filter/gain safety rules, ROLL CHAINED, MK_FADE) */
#ifndef UNLEASHED_DUELL_PERF_C
#define UNLEASHED_DUELL_PERF_C

static int16_t duell_mph_a[P_COUNT];
static int16_t duell_mph_bp[P_COUNT];
static uint8_t duell_mph_trk;
static uint8_t duell_mph_pos;
static uint8_t duell_mph_amt = 40u;

/* Cached per-engine Cutoff slot (P_E0..P_E7, or 0xFF if none). Zero-cost lazy init. */
static uint8_t duell_cut_slot_cache[NENGINES];
static uint8_t duell_tim_slot_cache[NENGINES][2];

static int duell_str_has(const char *s, const char *sub)
{
    uint32_t i, j;
    if (!s || !sub)
        return 0;
    for (i = 0; s[i]; i++) {
        for (j = 0; sub[j] && s[i + j]; j++) {
            char a = s[i + j], b = sub[j];
            if (a >= 'a' && a <= 'z') a = (char)(a - 32);
            if (b >= 'a' && b <= 'z') b = (char)(b - 32);
            if (a != b) break;
        }
        if (!sub[j]) return 1;
    }
    return 0;
}

static void duell_init_eng_slots(uint32_t e)
{
    const engine_t *g;
    uint32_t i, t0 = 0xFFu, t1 = 0xFFu, c0 = 0xFFu;
    if (e >= NENGINES || duell_cut_slot_cache[e])
        return;
    g = ENGINES[e % NENGINES];
    for (i = 0; i < 8u && g && g->edit[i].label; i++) {
        const char *nm = g->edit[i].label;
        const param_desc_t *d = &g->edit[i];
        if (d->max - d->min <= 8)
            continue;
        if (c0 == 0xFFu && (duell_str_has(nm, "CUT") || duell_str_has(nm, "LPF") ||
                            duell_str_has(nm, "FILT") || duell_str_has(nm, "BRIG")))
            c0 = i;
        if (i != c0 && !(e < NELEM(ENG_RES_SLOT) && i == ENG_RES_SLOT[e])) {
            if (duell_str_has(nm, "SHP") || duell_str_has(nm, "SHAP") || duell_str_has(nm, "PW") ||
                duell_str_has(nm, "FOLD") || duell_str_has(nm, "MOD") || duell_str_has(nm, "IND") ||
                duell_str_has(nm, "DCW") || duell_str_has(nm, "POS") || duell_str_has(nm, "TONE") ||
                duell_str_has(nm, "HARM") || duell_str_has(nm, "TIMB") || duell_str_has(nm, "GRIT") ||
                duell_str_has(nm, "FMT") || duell_str_has(nm, "DET") || duell_str_has(nm, "FM") ||
                duell_str_has(nm, "TOP")) {
                if (t0 == 0xFFu) t0 = i;
                else if (t1 == 0xFFu) t1 = i;
            }
        }
    }
    duell_cut_slot_cache[e] = (uint8_t)(c0 == 0xFFu ? 0xFEu : c0 + 1u);
    duell_tim_slot_cache[e][0] = (uint8_t)t0;
    duell_tim_slot_cache[e][1] = (uint8_t)t1;
}

static uint32_t duell_eng_cut_id(uint32_t e)
{
    if (e >= NENGINES) return 0xFFu;
    if (!duell_cut_slot_cache[e]) duell_init_eng_slots(e);
    return duell_cut_slot_cache[e] == 0xFEu ? 0xFFu : P_E0 + (duell_cut_slot_cache[e] - 1u);
}

static uint32_t duell_eng_res_id(uint32_t e)
{
    return (e < NELEM(ENG_RES_SLOT) && ENG_RES_SLOT[e] < 8u) ? P_E0 + ENG_RES_SLOT[e] : 0xFFu;
}

static const param_desc_t *duell_pdesc(const track_t *t, uint32_t id)
{
    if (id >= P_E0 && id < P_E0 + 8u)
        return &ENGINES[t->engine % NENGINES]->edit[id - P_E0];
    return id < P_COUNT ? &TP[id] : &TP[0];
}

#define DUELL_MAC_SAVE_MAX 24u
typedef struct {
    uint8_t n;
    uint8_t id[DUELL_MAC_SAVE_MAX];
    int16_t keep[DUELL_MAC_SAVE_MAX];
    uint8_t f2_saved;
    uint8_t f2_drv, f2_ktrk;
} duell_mac_save_t;

static duell_mac_save_t duell_msv[NTRK];

static void duell_mac_add(track_t *t, duell_mac_save_t *sv, uint32_t id, int32_t mv, int32_t share)
{
    const param_desc_t *d;
    int32_t span, delta, j;
    if (id >= P_COUNT || !mv || !share)
        return;
    d = duell_pdesc(t, id);
    span = d->max - d->min;
    if (span <= 0)
        return;
    for (j = 0; j < sv->n && sv->id[j] != id; j++)
        ;
    if (j == sv->n) {
        if (sv->n >= DUELL_MAC_SAVE_MAX)
            return;
        sv->id[j] = (uint8_t)id;
        sv->keep[j] = t->p[id];
        sv->n++;
    }
    delta = (mv * share * span) / 10000;
    if (!delta && mv * share != 0)
        delta = (mv * share) > 0 ? 1 : -1;
    t->p[id] = (int16_t)clamp((int32_t)t->p[id] + delta, d->min, d->max);
}

static void duell_macro_begin(track_t *t)
{
    uint32_t ti = (uint32_t)(t - trk) % NTRK;
    duell_mac_save_t *sv = &duell_msv[ti];
    int32_t m0 = ul_mac_v[ti][0], m1 = ul_mac_v[ti][1], m2 = ul_mac_v[ti][2];
    int32_t m3 = ul_mac_v[ti][3], m4 = ul_mac_v[ti][4];
    int32_t m5 = ul_mac_v[ti][5], m6 = ul_mac_v[ti][6], m7 = ul_mac_v[ti][7];
    int32_t mrph = ul_mac_block_mrph[ti];
    uint32_t eng = t->engine % NENGINES;
    uint32_t cut_id, res_id;
    ul_duell_trk_t *dt = &ul_ext.duell[ti];

    sv->n = 0;
    sv->f2_saved = 0;
    if (!m0 && !m1 && !m2 && !m3 && !m4 && !m5 && !m6 && !m7 && (!mrph || duell_mph_trk != ti + 1u))
        return;

    /* Snapshot live Twin Filter scalars before applying transient offsets */
    sv->f2_saved = 1u;
    sv->f2_drv = dt->f2_drv;
    sv->f2_ktrk = dt->f2_ktrk;

    /* MD_MRPH matrix live morph offset */
    if (mrph && duell_mph_trk == ti + 1u) {
        int32_t p_cur = (int32_t)duell_mph_pos;
        int32_t p_eff = clamp(p_cur + mrph, 0, 100);
        if (p_eff != p_cur) {
            uint32_t i;
            for (i = 0; i < P_COUNT; i++) {
                const param_desc_t *d;
                int32_t a = duell_mph_a[i], b = duell_mph_bp[i], vcur, veff;
                if (a == b || sv->n >= DUELL_MAC_SAVE_MAX)
                    continue;
                if (eng != ENGI_P600 && i >= P_FM1_ATK && i <= P_FM4_LEVEL)
                    continue;
                d = duell_pdesc(t, i);
                if (d->max - d->min <= 8)
                    continue;
                vcur = a + (b - a) * p_cur / 100;
                veff = a + (b - a) * p_eff / 100;
                if (veff != vcur) {
                    sv->id[sv->n] = (uint8_t)i;
                    sv->keep[sv->n] = t->p[i];
                    sv->n++;
                    t->p[i] = (int16_t)clamp((int32_t)t->p[i] + (veff - vcur), d->min, d->max);
                }
            }
        }
    }

    cut_id = duell_eng_cut_id(eng);
    res_id = duell_eng_res_id(eng);

    /* 1. TIMBRE */
    if (m0) {
        if (!duell_cut_slot_cache[eng]) duell_init_eng_slots(eng);
        duell_mac_add(t, sv, P_ED_SHP, m0, 75);
        if (duell_tim_slot_cache[eng][0] < 8u)
            duell_mac_add(t, sv, P_E0 + duell_tim_slot_cache[eng][0], m0, 100);
        if (duell_tim_slot_cache[eng][1] < 8u)
            duell_mac_add(t, sv, P_E0 + duell_tim_slot_cache[eng][1], m0, 50);
    }

    /* 2. ENV MACRO */
    if (m1) {
        duell_mac_add(t, sv, P_REL, m1, 100);
        duell_mac_add(t, sv, P_ATK, m1, 60);
        duell_mac_add(t, sv, P_DEC, m1, 40);
    }

    /* 3. FILTER MACRO */
    if (m2) {
        if (cut_id != 0xFFu) duell_mac_add(t, sv, cut_id, m2, 100);
        if (!dt->f2_link)
            ul_f2_mod_cut[ti] = (int16_t)clamp((int32_t)ul_f2_mod_cut[ti] + ((m2 * 127 * 256) / 100), -(127 << 8), (127 << 8));
        duell_mac_add(t, sv, P_ED_FLT, m2, -30);
        dt->f2_ktrk = (uint8_t)clamp((int32_t)dt->f2_ktrk + (m2 * 30 * 127) / 10000, 0, 127);
        if (res_id != 0xFFu) duell_mac_add(t, sv, res_id, m2, -15);
    }

    /* 4. CHARACTER */
    if (m3) {
        duell_mac_add(t, sv, P_DIST, m3, 100);
        dt->f2_drv = (uint8_t)clamp((int32_t)dt->f2_drv + (m3 * 60 * 127) / 10000, 0, 127);
        if (res_id != 0xFFu) duell_mac_add(t, sv, res_id, m3, 20);
        ul_f2_mod_res[ti] = (int16_t)clamp((int32_t)ul_f2_mod_res[ti] + (m3 * 20 * 127) / 10000, -127, 127);
        if (cut_id != 0xFFu) duell_mac_add(t, sv, cut_id, m3, -10);
    }

    /* 5. MOTION */
    if (m4) {
        duell_mac_add(t, sv, P_LD_FLT, m4, 80);
        duell_mac_add(t, sv, P_LD_SHP, m4, 60);
        duell_mac_add(t, sv, P_LD_PIT, m4, 30);
        duell_mac_add(t, sv, P_LD_AMP, m4, 25);
        if (!t->p[P_LSYNC]) duell_mac_add(t, sv, P_LRATE, m4, 25);
    }

    /* 6. SPACE */
    if (m5) {
        duell_mac_add(t, sv, P_CHOR, m5, 60);
        duell_mac_add(t, sv, P_DLY, m5, 75);
        duell_mac_add(t, sv, P_REV, m5, 95);
        duell_mac_add(t, sv, P_SPRD, m5, 45);
    }

    /* 7. DRIVE */
    if (m6) {
        duell_mac_add(t, sv, P_DIST, m6, 85);
        dt->f2_drv = (uint8_t)clamp((int32_t)dt->f2_drv + (m6 * 75 * 127) / 10000, 0, 127);
    }

    /* 8. PITCH */
    if (m7) {
        duell_mac_add(t, sv, P_ED_PIT, m7, 50);
        duell_mac_add(t, sv, P_DETUNE, m7, 65);
        duell_mac_add(t, sv, P_LD_PIT, m7, 35);
    }
}

static void duell_macro_end(track_t *t)
{
    uint32_t ti = (uint32_t)(t - trk) % NTRK;
    const duell_mac_save_t *sv = &duell_msv[ti];
    uint32_t j;
    for (j = sv->n; j > 0u; j--) {
        uint32_t idx = j - 1u;
        t->p[sv->id[idx]] = sv->keep[idx];
    }
    if (sv->f2_saved) {
        ul_ext.duell[ti].f2_drv = sv->f2_drv;
        ul_ext.duell[ti].f2_ktrk = sv->f2_ktrk;
    }
}

/* Velocity Layer Crossfade helper: smoothly scales velocity across layered parts when lyr_xfade > 0 */
static uint32_t duell_xfade_vel(uint32_t mask, uint32_t ti, uint32_t vel)
{
    uint32_t xf = ul_ext.lyr_xfade, cnt = parts_pop4(mask), r = 0, k;
    int32_t center, dist, atten, gain;
    if (!xf || parts_mode() != PT_LAYER || cnt < 2u || ti >= NTRK)
        return vel;
    if (xf > 100u) xf = 100u;
    for (k = 0; k < ti; k++)
        if ((mask >> k) & 1u)
            r++;
    center = (int32_t)((r * 126u) / (cnt - 1u));
    dist = (int32_t)vel - center;
    if (dist < 0) dist = -dist;
    atten = clamp((dist * 256) / 126, 0, 256);
    gain = 256 - (atten * (int32_t)xf) / 100;
    return (uint32_t)clamp(((int32_t)vel * gain + 128) >> 8, 1, 127);
}

#endif /* UNLEASHED_DUELL_PERF_C */
