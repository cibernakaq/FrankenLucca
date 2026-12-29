/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 FrankenLucca Unleashed Contributors
 *
 * v5.55 GEN LAB Academic Expansion — Block 4A (Engines 18..26, zero heap, pure C11):
 *   18: SGEN_FACTOR_ORACLE — Assayag & Dubnov (2004) / Pachet Continuator (2003)
 *   19: SGEN_HMM_VITERBI   — Raphael & Stoddard (2004) HMM + exact Viterbi DP harmonizer
 *   20: SGEN_PCFG_HARM     — Rohrmeier (2011) Probabilistic Context-Free Grammar harmony
 *   21: SGEN_WITEK_SYNC    — Longuet-Higgins & Lee (1984) + Witek et al. (2014) inverted-U
 *   22: SGEN_XRONOMORPH    — Milne et al. (2016) Well-Formed (MOS), Perfectly Balanced & Nested Euclid
 *   23: SGEN_SCHILLINGER   — Schillinger (1941) minor/major resultant rhythms r_{a:b}
 *   24: SGEN_HAWKES        — Hawkes (1971) self-exciting point process (alpha/beta < 1)
 *   25: SGEN_XENAKIS_CLOUD — Xenakis (1971) Poisson/Weibull IOI & Cauchy pitch dispersion
 *   26: SGEN_PINK_1F       — Voss & Clarke (1975) / Voss-McCartney 8-octave 1/f noise
 */
#ifndef UNLEASHED_SEQ_GEN_ACAD_C
#define UNLEASHED_SEQ_GEN_ACAD_C

#include <math.h>
#include <stdint.h>
#include <string.h>

#define SGEN_FO_MAX_STATES 256u
#define SGEN_FO_ALPHA       16u /* scale-degree symbols 0..15 */

typedef struct {
    uint8_t  fo_recomb, fo_min_lrs, fo_ref, fo_dens, fo_seed;
    uint8_t  hv_ref, hv_style, hv_apply_ccond, hv_dens, hv_seed;
    uint8_t  pc_depth, pc_sec_dom, pc_bars, pc_dens, pc_seed;
    uint8_t  wk_target, wk_bars, wk_mode, wk_dens, wk_seed;
    uint8_t  xm_mode, xm_a, xm_b, xm_n, xm_seed;
    uint8_t  sc_a, sc_b, sc_kind, sc_oct, sc_seed;
    uint8_t  hk_mu, hk_alpha, hk_beta, hk_oct, hk_seed;
    uint8_t  xc_dist, xc_shape, xc_rate, xc_disp, xc_seed;
    uint8_t  pk_exp, pk_oct, pk_dens, pk_vel, pk_seed;
    uint8_t  inited;
} sgen_acad_cfg_t;

static sgen_acad_cfg_t sgen_ac;

/* Static Factor Oracle automaton in .pool (zero heap) */
typedef struct {
    uint16_t len;
    int16_t  slink[SGEN_FO_MAX_STATES];
    uint16_t lrs[SGEN_FO_MAX_STATES];
    uint8_t  sym[SGEN_FO_MAX_STATES];
    int16_t  trans[SGEN_FO_MAX_STATES][SGEN_FO_ALPHA];
} sgen_fo_t;

static sgen_fo_t sgen_fo_pool __attribute__((section(".pool")));

static inline uint32_t sgen_ac_rng(uint32_t *s)
{
    uint32_t x = *s ? *s : 0x9E3779B9u;
    x ^= x << 13; x ^= x >> 17; x ^= x << 5;
    *s = x;
    return x;
}

static inline void sgen_ac_ensure_defaults(void)
{
    if (sgen_ac.inited) return;
    memset(&sgen_ac, 0, sizeof(sgen_ac));
    sgen_ac.fo_recomb = 45u; sgen_ac.fo_min_lrs = 1u; sgen_ac.fo_ref = 0u; sgen_ac.fo_dens = 80u; sgen_ac.fo_seed = 7u;
    sgen_ac.hv_ref = 0u; sgen_ac.hv_style = 0u; sgen_ac.hv_apply_ccond = 0u; sgen_ac.hv_dens = 85u; sgen_ac.hv_seed = 11u;
    sgen_ac.pc_depth = 2u; sgen_ac.pc_sec_dom = 35u; sgen_ac.pc_bars = 4u; sgen_ac.pc_dens = 85u; sgen_ac.pc_seed = 13u;
    sgen_ac.wk_target = 55u; sgen_ac.wk_bars = 1u; sgen_ac.wk_mode = 0u; sgen_ac.wk_dens = 60u; sgen_ac.wk_seed = 17u;
    sgen_ac.xm_mode = 0u; sgen_ac.xm_a = 5u; sgen_ac.xm_b = 3u; sgen_ac.xm_n = 16u; sgen_ac.xm_seed = 19u;
    sgen_ac.sc_a = 4u; sgen_ac.sc_b = 3u; sgen_ac.sc_kind = 0u; sgen_ac.sc_oct = 2u; sgen_ac.sc_seed = 23u;
    sgen_ac.hk_mu = 22u; sgen_ac.hk_alpha = 45u; sgen_ac.hk_beta = 65u; sgen_ac.hk_oct = 2u; sgen_ac.hk_seed = 29u;
    sgen_ac.xc_dist = 1u; sgen_ac.xc_shape = 60u; sgen_ac.xc_rate = 45u; sgen_ac.xc_disp = 35u; sgen_ac.xc_seed = 31u;
    sgen_ac.pk_exp = 50u; sgen_ac.pk_oct = 2u; sgen_ac.pk_dens = 82u; sgen_ac.pk_vel = 65u; sgen_ac.pk_seed = 37u;
    sgen_ac.inited = 1u;
}

static inline uint32_t sgen_ac_scale_pcs(const track_t *t, uint8_t pcs[12])
{
    uint16_t sm = t ? (uint16_t)scale_mask(t) : 0x0AB5u; /* Major fallback */
    uint32_t n = 0u;
    for (uint32_t i = 0u; i < 12u; i++)
        if ((sm >> i) & 1u) pcs[n++] = (uint8_t)i;
    if (!n) { pcs[0] = 0u; n = 1u; }
    return n;
}

static inline uint8_t sgen_ac_deg_to_midi(const track_t *t, int32_t deg, int32_t base_oct)
{
    uint8_t pcs[12];
    uint32_t npc = sgen_ac_scale_pcs(t, pcs);
    int32_t root = t ? (int32_t)(t->p[P_ROOT] % 12) : 0;
    int32_t oct = deg >= 0 ? deg / (int32_t)npc : -((-deg + (int32_t)npc - 1) / (int32_t)npc);
    int32_t idx = deg - oct * (int32_t)npc;
    int32_t midi = 12 * (base_oct + 1 + oct) + root + (int32_t)pcs[idx];
    return (uint8_t)clamp(midi, 24, 108);
}

static inline uint8_t sgen_ac_midi_to_sym(const track_t *t, uint8_t midi)
{
    uint8_t pcs[12];
    uint32_t npc = sgen_ac_scale_pcs(t, pcs);
    int32_t root = t ? (int32_t)(t->p[P_ROOT] % 12) : 0;
    int32_t rel = (int32_t)midi - 48 - root;
    int32_t oct = rel >= 0 ? rel / 12 : -((-rel + 11) / 12);
    int32_t pc = rel - oct * 12;
    int32_t deg = 0;
    for (uint32_t i = 0u; i < npc; i++)
        if ((int32_t)pcs[i] <= pc) deg = (int32_t)i;
    return (uint8_t)clamp(oct * (int32_t)npc + deg, 0, (int32_t)(SGEN_FO_ALPHA - 1u));
}

/* ============================================================================
 * 18. FACTOR ORACLE — Assayag & Dubnov (2004) / OMax Incremental Automaton
 * ============================================================================ */
static void sgen_fo_init(sgen_fo_t *fo)
{
    fo->len = 1u;
    fo->slink[0] = -1;
    fo->lrs[0] = 0u;
    fo->sym[0] = 0u;
    for (uint32_t c = 0u; c < SGEN_FO_ALPHA; c++)
        fo->trans[0][c] = -1;
}

static uint16_t sgen_fo_lcs_len(const sgen_fo_t *fo, int32_t p, int32_t q)
{
    uint16_t k = 0u;
    while (p > 0 && q > 0 && fo->sym[p] == fo->sym[q] && k < 64u) {
        k++;
        p--;
        q--;
    }
    return k;
}

static void sgen_fo_append(sgen_fo_t *fo, uint8_t sym)
{
    if (fo->len >= SGEN_FO_MAX_STATES - 1u) return;
    uint16_t i = fo->len;
    uint8_t s = sym % SGEN_FO_ALPHA;
    fo->sym[i] = s;
    for (uint32_t c = 0u; c < SGEN_FO_ALPHA; c++) fo->trans[i][c] = -1;
    fo->trans[i - 1u][s] = (int16_t)i;

    int32_t k = fo->slink[i - 1u];
    while (k >= 0 && fo->trans[k][s] < 0) {
        fo->trans[k][s] = (int16_t)i;
        k = fo->slink[k];
    }
    if (k < 0) {
        fo->slink[i] = 0;
        fo->lrs[i] = 0u;
    } else {
        int16_t sf = fo->trans[k][s];
        fo->slink[i] = sf;
        fo->lrs[i] = sgen_fo_lcs_len(fo, i, sf);
    }
    fo->len = (uint16_t)(i + 1u);
}

static void sgen_run_factor_oracle(track_t *t)
{
    uint32_t len = (uint32_t)clamp(t->p[P_SLEN], 1, NSTEP);
    uint32_t rng = 0x243F6A88u ^ ((uint32_t)sgen_ac.fo_seed * 2654435761u);
    sgen_fo_t *fo = &sgen_fo_pool;
    sgen_fo_init(fo);

    /* Learn from reference track (or built-in musical phrase if empty) */
    const track_t *ref = &trk[sgen_ac.fo_ref % NTRK];
    uint32_t rlen = (uint32_t)clamp(ref->p[P_SLEN], 1, 64);
    uint32_t learned = 0u;
    for (uint32_t i = 0u; i < rlen; i++) {
        if (ref->step[i].time == ST_NOTE && ref->step[i].n) {
            sgen_fo_append(fo, sgen_ac_midi_to_sym(t, ref->step[i].note[0]));
            learned++;
        }
    }
    if (learned < 4u) {
        static const uint8_t SEED_PHR[16] = {0, 2, 4, 2, 5, 4, 2, 1, 0, 2, 4, 7, 5, 4, 2, 0};
        for (uint32_t i = 0u; i < 16u; i++) sgen_fo_append(fo, SEED_PHR[i]);
    }

    int32_t cur = 0;
    for (uint32_t i = 0u; i < len; i++) {
        step_t *s = &t->step[i];
        memset(s, 0, sizeof(*s));
        if ((sgen_ac_rng(&rng) % 100u) >= sgen_ac.fo_dens) { s->time = ST_REST; continue; }

        int32_t next_st = -1;
        /* Follow suffix link with recombination probability if LRS >= min_lrs */
        if (cur > 0 && fo->slink[cur] >= 0 && fo->lrs[cur] >= sgen_ac.fo_min_lrs &&
            (sgen_ac_rng(&rng) % 100u) < sgen_ac.fo_recomb) {
            cur = fo->slink[cur];
        }
        /* Pick a valid outgoing transition from cur */
        uint8_t cands[SGEN_FO_ALPHA];
        uint32_t nc = 0u;
        for (uint32_t c = 0u; c < SGEN_FO_ALPHA; c++) {
            if (fo->trans[cur][c] > 0) cands[nc++] = (uint8_t)c;
        }
        if (nc > 0u) {
            uint8_t pick = cands[sgen_ac_rng(&rng) % nc];
            next_st = fo->trans[cur][pick];
        } else {
            next_st = (cur + 1 < (int32_t)fo->len) ? (cur + 1) : 1;
        }
        cur = clamp(next_st, 1, (int32_t)fo->len - 1);
        uint8_t deg = fo->sym[cur];
        s->time = ST_NOTE;
        s->n = 1u;
        s->note[0] = sgen_ac_deg_to_midi(t, (int32_t)deg, 3);
        step_set_vel(s, 84u + (sgen_ac_rng(&rng) % 34u));
        if ((i & 3u) == 0u) s->flags |= SF_ACCENT;
    }
    sgen_mark_active(t);
}

/* ============================================================================
 * 19. HMM + VITERBI HARMONIZER — Raphael & Stoddard (2004)
 * ============================================================================ */
#define SGEN_HMM_STATES 12u /* I, ii, iii, IV, V, vi, vii°, V/V, V/vi, bVII, iv, bVI */

static void sgen_run_hmm_viterbi(track_t *t)
{
    static const uint8_t CHORD_ROOT_PC[SGEN_HMM_STATES] = {
        0, 2, 4, 5, 7, 9, 11, 2, 4, 10, 5, 8
    };
    static const uint16_t CHORD_MASK[SGEN_HMM_STATES] = {
        0x0891u, 0x0A24u, 0x0890u, 0x0221u, 0x0884u, 0x0211u, /* I ii iii IV V vi */
        0x0824u, 0x0244u, 0x0910u, 0x0424u, 0x0121u, 0x0111u  /* vii° V/V V/vi bVII iv bVI */
    };
    /* Functional harmony transition scores (log-prob proxy x10) */
    static const int16_t TRANS_BONUS[SGEN_HMM_STATES][SGEN_HMM_STATES] = {
        { 12, 16,  8, 22, 20, 18,  6, 10, 10, 12, 10, 10 }, /* I */
        {  8,  6,  4, 14, 28,  6, 12, 10,  4,  6, 12,  4 }, /* ii -> V */
        {  4,  8,  4, 18,  6, 22,  4,  4, 12,  6,  4,  4 }, /* iii -> vi/IV */
        { 22, 16,  4,  8, 26,  6, 10, 14,  6, 10, 14,  8 }, /* IV -> V/I */
        { 32,  4,  4, 10,  8, 20,  4,  4,  6, 10,  6,  8 }, /* V -> I/vi */
        { 10, 22, 10, 20, 16,  6,  4, 12,  6,  8,  8,  8 }, /* vi -> ii/IV */
        { 30,  4,  4,  6, 14,  8,  4,  4,  4,  4,  4,  4 }, /* vii° -> I */
        {  4,  4,  4,  6, 32,  4,  4,  4,  4,  4,  4,  4 }, /* V/V -> V */
        {  4,  4,  4,  8,  6, 30,  4,  4,  4,  4,  4,  4 }, /* V/vi -> vi */
        { 22,  6,  4, 20, 12,  6,  4,  4,  4,  6,  8, 12 }, /* bVII -> IV/I */
        { 26,  6,  4,  8, 18,  6,  4,  4,  4,  8,  6, 10 }, /* iv -> I/V */
        { 14,  4,  4,  8, 20,  4,  4,  4,  4, 18,  8,  6 }  /* bVI -> bVII/V */
    };

    uint32_t len = (uint32_t)clamp(t->p[P_SLEN], 1, NSTEP);
    uint32_t nbars = (len + 3u) / 4u;
    if (nbars > 32u) nbars = 32u;
    uint32_t root = (uint32_t)(t->p[P_ROOT] % 12);
    const track_t *ref = &trk[sgen_ac.hv_ref % NTRK];

    int32_t dp[32][SGEN_HMM_STATES];
    uint8_t bt[32][SGEN_HMM_STATES];
    for (uint32_t b = 0u; b < nbars; b++) {
        uint8_t pc_hist[12];
        memset(pc_hist, 0, sizeof(pc_hist));
        uint32_t found = 0u;
        for (uint32_t s = 0u; s < 4u && (b * 4u + s) < len; s++) {
            const step_t *rs = &ref->step[b * 4u + s];
            if (rs->time == ST_NOTE && rs->n) {
                uint32_t pc = ((uint32_t)rs->note[0] + 12u - root) % 12u;
                pc_hist[pc] += (s == 0u) ? 3u : 2u; /* beat-weight emission */
                found++;
            }
        }
        if (!found) {
            /* Default classic cadence melody profile if ref track is empty */
            static const uint8_t DEF_PC[4] = {0, 5, 7, 0};
            pc_hist[DEF_PC[b & 3u]] = 4u;
            pc_hist[(DEF_PC[b & 3u] + 4u) % 12u] = 2u;
        }
        for (uint32_t st = 0u; st < SGEN_HMM_STATES; st++) {
            int32_t em = 0;
            for (uint32_t pc = 0u; pc < 12u; pc++) {
                if (!pc_hist[pc]) continue;
                if ((CHORD_MASK[st] >> pc) & 1u) em += 18 * (int32_t)pc_hist[pc];
                else em -= 8 * (int32_t)pc_hist[pc];
            }
            if (sgen_ac.hv_style == 0u && st >= 7u) em -= 16; /* Diatonic preference */
            if (b == 0u) {
                dp[b][st] = em + (st == 0u ? 20 : 0);
                bt[b][st] = 0u;
            } else {
                int32_t best = -1000000;
                uint8_t bprev = 0u;
                for (uint32_t pr = 0u; pr < SGEN_HMM_STATES; pr++) {
                    int32_t sc = dp[b - 1u][pr] + TRANS_BONUS[pr][st] + em;
                    if (sc > best) { best = sc; bprev = (uint8_t)pr; }
                }
                dp[b][st] = best;
                bt[b][st] = bprev;
            }
        }
    }

    /* Backtrack optimal Viterbi path */
    uint8_t path[32];
    int32_t best_end = -1000000;
    uint8_t cur_st = 0u;
    for (uint32_t st = 0u; st < SGEN_HMM_STATES; st++) {
        int32_t sc = dp[nbars - 1u][st] + (st == 0u ? 18 : 0); /* Cadential tonic bias */
        if (sc > best_end) { best_end = sc; cur_st = (uint8_t)st; }
    }
    path[nbars - 1u] = cur_st;
    for (int32_t b = (int32_t)nbars - 2; b >= 0; b--)
        path[b] = bt[b + 1][path[b + 1]];

    /* Optionally populate Chord Conductor */
    if (sgen_ac.hv_apply_ccond) {
        uint32_t cc = nbars < UL_CCOND_MAX_SLOTS ? nbars : UL_CCOND_MAX_SLOTS;
        ul_ccond.enabled = 1u;
        ul_ccond.count = (uint8_t)cc;
        for (uint32_t b = 0u; b < cc; b++) {
            ul_ccond.slots[b].root = (uint8_t)((root + CHORD_ROOT_PC[path[b]]) % 12u);
            ul_ccond.slots[b].quality = (uint8_t)((path[b] == 1u || path[b] == 2u || path[b] == 5u || path[b] == 10u) ? 1u : 0u);
            ul_ccond.slots[b].bars = 1u;
        }
    }

    /* Write voice-led chords onto target track */
    for (uint32_t i = 0u; i < len; i++) {
        step_t *s = &t->step[i];
        memset(s, 0, sizeof(*s));
        if ((i & 3u) != 0u) { s->time = ST_TIE; continue; }
        uint32_t b = (i >> 2) % nbars;
        uint32_t st = path[b];
        uint32_t cr = (root + CHORD_ROOT_PC[st]) % 12u;
        uint16_t cm = CHORD_MASK[st];
        uint8_t nc = 0u;
        s->time = ST_NOTE;
        for (uint32_t pc = 0u; pc < 12u && nc < 4u; pc++) {
            if ((cm >> ((pc + 12u - CHORD_ROOT_PC[st]) % 12u)) & 1u) {
                s->note[nc++] = (uint8_t)clamp(48 + (int32_t)cr + (int32_t)((pc + 12u - CHORD_ROOT_PC[st]) % 12u), 36, 84);
            }
        }
        s->n = nc ? nc : 1u;
        step_set_vel(s, 96u);
    }
    sgen_mark_active(t);
}

/* ============================================================================
 * 20. PCFG HARMONY — Rohrmeier (2011) Recursive Tonal Syntax Grammar
 * ============================================================================ */
static void sgen_pcfg_expand(uint8_t sym, uint8_t depth, uint32_t *rng,
                             uint8_t *out, uint32_t *cnt, uint32_t max_out)
{
    /* Symbols: 0=TR(Tonic), 1=DR(Dominant), 2=SR(Subdominant/Prep), 3=ii, 4=vi, 5=IV, 6=V, 7=I, 8=V/V */
    if (*cnt >= max_out) return;
    if (depth == 0u || sym >= 3u) {
        if (sym == 0u) out[(*cnt)++] = 7u;      /* I */
        else if (sym == 1u) out[(*cnt)++] = 6u; /* V */
        else if (sym == 2u) out[(*cnt)++] = 5u; /* IV */
        else out[(*cnt)++] = sym;
        return;
    }
    uint32_t r = sgen_ac_rng(rng) % 100u;
    if (sym == 0u) { /* TR -> I | TR DR | SR TR | vi */
        if (r < 38u) { sgen_pcfg_expand(0u, depth - 1u, rng, out, cnt, max_out); sgen_pcfg_expand(1u, depth - 1u, rng, out, cnt, max_out); }
        else if (r < 68u) { sgen_pcfg_expand(2u, depth - 1u, rng, out, cnt, max_out); sgen_pcfg_expand(7u, 0u, rng, out, cnt, max_out); }
        else if (r < 85u) { out[(*cnt)++] = 4u; }
        else { out[(*cnt)++] = 7u; }
    } else if (sym == 1u) { /* DR -> SR V | V/V V | V */
        if (r < 42u) { sgen_pcfg_expand(2u, depth - 1u, rng, out, cnt, max_out); sgen_pcfg_expand(6u, 0u, rng, out, cnt, max_out); }
        else if (r < 42u + sgen_ac.pc_sec_dom) { out[(*cnt)++] = 8u; if (*cnt < max_out) out[(*cnt)++] = 6u; }
        else { out[(*cnt)++] = 6u; }
    } else { /* SR -> IV | ii | IV ii */
        if (r < 45u) out[(*cnt)++] = 5u;
        else if (r < 80u) out[(*cnt)++] = 3u;
        else { out[(*cnt)++] = 5u; if (*cnt < max_out) out[(*cnt)++] = 3u; }
    }
}

static void sgen_run_pcfg_harm(track_t *t)
{
    uint32_t len = (uint32_t)clamp(t->p[P_SLEN], 1, NSTEP);
    uint32_t rng = 0x71D4E921u ^ ((uint32_t)sgen_ac.pc_seed * 2654435761u);
    uint8_t prog[32];
    uint32_t np = 0u;
    sgen_pcfg_expand(0u, (uint8_t)clamp(sgen_ac.pc_depth, 1, 3), &rng, prog, &np, 32u);
    if (!np) { prog[0] = 7u; np = 1u; }
    static const uint8_t SYM_DEG[9] = { 0, 4, 3, 1, 5, 3, 4, 0, 1 };
    for (uint32_t i = 0u; i < len; i++) {
        step_t *s = &t->step[i];
        memset(s, 0, sizeof(*s));
        uint32_t b = (i >> 2) % np;
        if ((i & 3u) == 0u) {
            int32_t deg = (int32_t)SYM_DEG[prog[b] % 9u];
            s->time = ST_NOTE;
            s->n = 3u;
            s->note[0] = sgen_ac_deg_to_midi(t, deg, 3);
            s->note[1] = sgen_ac_deg_to_midi(t, deg + 2, 3);
            s->note[2] = sgen_ac_deg_to_midi(t, deg + 4, 3);
            if (prog[b] == 8u) s->note[1] = (uint8_t)(s->note[1] + 1u); /* V/V raised 3rd */
            step_set_vel(s, 98u);
        } else {
            s->time = ST_TIE;
        }
    }
    sgen_mark_active(t);
}

/* ============================================================================
 * 21. WITEK / SIOROS INVERTED-U SYNCOPATION GROOVE (2014)
 * ============================================================================ */
static uint32_t sgen_witek_score(const uint8_t hit[16])
{
    /* Longuet-Higgins & Lee (1984) metrical salience weights (16 steps) */
    static const int8_t W[16] = { 0, -3, -2, -3, -1, -3, -2, -3, -1, -3, -2, -3, -1, -3, -2, -3 };
    uint32_t score = 0u;
    for (uint32_t i = 0u; i < 16u; i++) {
        uint32_t nxt = (i + 1u) & 15u;
        if (hit[i] && !hit[nxt] && W[nxt] > W[i])
            score += (uint32_t)(W[nxt] - W[i]);
    }
    return score;
}

static void sgen_run_witek_sync(track_t *t)
{
    uint32_t len = (uint32_t)clamp(t->p[P_SLEN], 1, NSTEP);
    uint32_t rng = 0x3C6EF372u ^ ((uint32_t)sgen_ac.wk_seed * 2654435761u);
    int is_drum = drum_track(t);
    uint8_t hit[16];
    memset(hit, 0, sizeof(hit));
    /* Seed straight pulse proportional to density */
    uint32_t target_hits = clamp((int32_t)sgen_ac.wk_dens * 10 / 100, 3, 10);
    for (uint32_t i = 0u; i < 16u && target_hits; i++) {
        if ((i & 3u) == 0u || (i & 1u) == 0u) { hit[i] = 1u; target_hits--; }
    }
    /* Optimize syncopation toward wk_target% (45..65% = empirical Witek peak groove) */
    uint32_t tgt_sc = ((uint32_t)sgen_ac.wk_target * 14u) / 100u;
    uint32_t cur_sc = sgen_witek_score(hit);
    for (uint32_t it = 0u; it < 48u && cur_sc != tgt_sc; it++) {
        uint32_t a = sgen_ac_rng(&rng) & 15u;
        uint32_t b = sgen_ac_rng(&rng) & 15u;
        if (a == b || hit[a] == hit[b]) continue;
        uint8_t ta = hit[a]; hit[a] = hit[b]; hit[b] = ta;
        uint32_t ns = sgen_witek_score(hit);
        int32_t d_old = (int32_t)cur_sc - (int32_t)tgt_sc; if (d_old < 0) d_old = -d_old;
        int32_t d_new = (int32_t)ns - (int32_t)tgt_sc;     if (d_new < 0) d_new = -d_new;
        if (d_new <= d_old) cur_sc = ns;
        else { hit[b] = hit[a]; hit[a] = ta; }
    }
    for (uint32_t i = 0u; i < len; i++) {
        step_t *s = &t->step[i];
        memset(s, 0, sizeof(*s));
        uint32_t p = i & 15u;
        if (hit[p]) {
            s->time = ST_NOTE;
            if (is_drum) {
                s->hit = (uint8_t)((p == 0u || p == 10u) ? 1u : (p == 4u || p == 12u) ? 2u : 8u);
                if (p == 0u) s->acc = 1u;
            } else {
                s->n = 1u;
                s->note[0] = sgen_ac_deg_to_midi(t, (int32_t)(p % 7u), 3);
            }
            step_set_vel(s, (p & 3u) == 0u ? 114u : 94u);
        } else {
            s->time = ST_REST;
        }
    }
    sgen_mark_active(t);
}

/* ============================================================================
 * 22. XRONOMORPH — Milne et al. (2016) Well-Formed, Balanced DFT & Nested Euclid
 * ============================================================================ */
static void sgen_run_xronomorph(track_t *t)
{
    uint32_t len = (uint32_t)clamp(t->p[P_SLEN], 1, NSTEP);
    uint32_t n = (uint32_t)clamp(sgen_ac.xm_n, 4, 32);
    uint32_t a = (uint32_t)clamp(sgen_ac.xm_a, 1, (int32_t)n);
    uint32_t b = (uint32_t)clamp(sgen_ac.xm_b, 1, (int32_t)a);
    int is_drum = drum_track(t);

    for (uint32_t i = 0u; i < len; i++) {
        step_t *s = &t->step[i];
        uint32_t p = i % n;
        int hit = 0;
        uint8_t vel = 96u;
        memset(s, 0, sizeof(*s));
        if (sgen_ac.xm_mode == 0u) {
            /* Nested Euclidean hierarchy: E(b, a) nested inside E(a, n) */
            if (ul_euclid_hit(p, a, n, 0u)) {
                uint32_t rank = (p * a) / n;
                hit = 1;
                vel = ul_euclid_hit(rank, b, a, 0u) ? 118u : 78u;
            }
        } else if (sgen_ac.xm_mode == 1u) {
            /* Perfectly Balanced DFT union of regular polygons (e.g. 2,3,4,6 on 12/16) */
            uint32_t g1 = (n % 2u == 0u) ? 2u : 3u;
            uint32_t g2 = (n % 3u == 0u) ? 3u : 4u;
            int h1 = (p % (n / g1)) == 0u;
            int h2 = (((p + 1u) % n) % (n / (g2 ? g2 : 1u))) == 0u;
            hit = h1 || h2;
            vel = (h1 && h2) ? 120u : h1 ? 102u : 82u;
        } else {
            /* Well-Formed (MOS) rhythm generated by step generator mod n */
            for (uint32_t k = 0u; k < a; k++) {
                if (((k * b) % n) == p) { hit = 1; vel = (k == 0u) ? 120u : 94u; break; }
            }
        }
        if (hit) {
            s->time = ST_NOTE;
            if (is_drum) s->hit = (vel >= 115u) ? 1u : (vel >= 98u ? 2u : 8u);
            else { s->n = 1u; s->note[0] = sgen_ac_deg_to_midi(t, (int32_t)(p % 7u), 3); }
            step_set_vel(s, vel);
        } else {
            s->time = ST_REST;
        }
    }
    sgen_mark_active(t);
}

/* ============================================================================
 * 23. SCHILLINGER RESULTANT RHYTHMS (1941) — r_{a:b}
 * ============================================================================ */
static void sgen_run_schillinger(track_t *t)
{
    uint32_t len = (uint32_t)clamp(t->p[P_SLEN], 1, NSTEP);
    uint32_t a = (uint32_t)clamp(sgen_ac.sc_a, 2, 9);
    uint32_t b = (uint32_t)clamp(sgen_ac.sc_b, 2, 9);
    uint32_t period = (sgen_ac.sc_kind == 0u) ? (a * b) : (a * a);
    int is_drum = drum_track(t);

    for (uint32_t i = 0u; i < len; i++) {
        step_t *s = &t->step[i];
        uint32_t p = i % period;
        int ha = (p % a) == 0u;
        int hb = (p % b) == 0u;
        memset(s, 0, sizeof(*s));
        if (ha || hb) {
            s->time = ST_NOTE;
            if (is_drum) {
                s->hit = (uint8_t)((ha && hb) ? 3u : (ha ? 1u : 8u));
                if (ha && hb) s->acc = 1u;
            } else {
                s->n = 1u;
                int32_t deg = (ha && hb) ? 0 : (ha ? (int32_t)(p / a) % 7 : (int32_t)(p / b + 2u) % 7);
                s->note[0] = sgen_ac_deg_to_midi(t, deg, 3);
            }
            step_set_vel(s, (ha && hb) ? 122u : (ha ? 102u : 84u));
            if (ha && hb) s->flags |= SF_ACCENT;
        } else {
            s->time = ST_REST;
        }
    }
    sgen_mark_active(t);
}

/* ============================================================================
 * 24. HAWKES SELF-EXCITING POINT PROCESS (1971) — branching ratio alpha/beta < 1
 * ============================================================================ */
static void sgen_run_hawkes(track_t *t)
{
    uint32_t len = (uint32_t)clamp(t->p[P_SLEN], 1, NSTEP);
    uint32_t rng = 0x9E3779B9u ^ ((uint32_t)sgen_ac.hk_seed * 2654435761u);
    float mu = (float)sgen_ac.hk_mu * 0.008f;      /* baseline rate [0..1] */
    float beta = 0.15f + (float)sgen_ac.hk_beta * 0.012f;
    float alpha = (float)sgen_ac.hk_alpha * 0.009f;
    if (alpha >= beta * 0.92f) alpha = beta * 0.92f; /* Strict stability guarantee alpha/beta < 1 */
    float exc = 0.0f;
    int is_drum = drum_track(t);

    for (uint32_t i = 0u; i < len; i++) {
        step_t *s = &t->step[i];
        memset(s, 0, sizeof(*s));
        exc *= expf(-beta);
        float lam = mu + exc;
        float p_fire = 1.0f - expf(-lam);
        float u = (float)(sgen_ac_rng(&rng) & 0xFFFFu) / 65536.0f;
        if (u < p_fire) {
            exc += alpha;
            s->time = ST_NOTE;
            if (is_drum) s->hit = (exc > 0.6f) ? 8u : 1u;
            else {
                s->n = 1u;
                s->note[0] = sgen_ac_deg_to_midi(t, (int32_t)(i % (uint32_t)(7 * clamp(sgen_ac.hk_oct, 1, 3))), 3);
            }
            step_set_vel(s, (uint8_t)clamp((int32_t)(76.0f + lam * 42.0f), 40, 127));
        } else {
            s->time = ST_REST;
        }
    }
    sgen_mark_active(t);
}

/* ============================================================================
 * 25. XENAKIS STOCHASTIC CLOUDS — Poisson / Weibull IOI & Cauchy Pitch (1971)
 * ============================================================================ */
static void sgen_run_xenakis_cloud(track_t *t)
{
    uint32_t len = (uint32_t)clamp(t->p[P_SLEN], 1, NSTEP);
    uint32_t rng = 0xD1B54A32u ^ ((uint32_t)sgen_ac.xc_seed * 2654435761u);
    float lam = 0.15f + (float)sgen_ac.xc_rate * 0.01f;
    float k_shape = (sgen_ac.xc_dist == 0u) ? 1.0f : (0.5f + (float)sgen_ac.xc_shape * 0.025f); /* k=1 Poisson, !=1 Weibull */
    float gamma = 0.5f + (float)sgen_ac.xc_disp * 0.06f; /* Cauchy scale */
    int is_drum = drum_track(t);

    for (uint32_t i = 0u; i < len; i++) {
        memset(&t->step[i], 0, sizeof(step_t));
        t->step[i].time = ST_REST;
    }
    uint32_t pos = 0u;
    while (pos < len) {
        float u1 = ((float)(sgen_ac_rng(&rng) & 0xFFFFu) + 1.0f) / 65537.0f;
        float u2 = ((float)(sgen_ac_rng(&rng) & 0xFFFFu) + 1.0f) / 65537.0f;
        /* Weibull inverse CDF: (-ln(u))^(1/k) / lambda */
        float ioi = powf(-logf(u1), 1.0f / k_shape) / lam;
        /* Cauchy pitch dispersion: gamma * tan(pi * (u2 - 0.5)) */
        float cauchy = gamma * tanf(3.14159265f * (u2 - 0.5f) * 0.90f);
        int32_t deg = clamp((int32_t)lroundf(7.0f + cauchy), 0, 14);
        step_t *s = &t->step[pos];
        s->time = ST_NOTE;
        if (is_drum) s->hit = (uint8_t)(1u << (deg & 7));
        else { s->n = 1u; s->note[0] = sgen_ac_deg_to_midi(t, deg, 3); }
        step_set_vel(s, (uint8_t)clamp(78 + (int32_t)(u2 * 46.0f), 40, 127));
        uint32_t adv = (uint32_t)clamp((int32_t)lroundf(ioi), 1, 8);
        pos += adv;
    }
    sgen_mark_active(t);
}

/* ============================================================================
 * 26. 1/f VOSS-McCARTNEY GENERATOR — Voss & Clarke (1975)
 * ============================================================================ */
static void sgen_run_pink_1f(track_t *t)
{
    uint32_t len = (uint32_t)clamp(t->p[P_SLEN], 1, NSTEP);
    uint32_t rng = 0x85EBCA6Bu ^ ((uint32_t)sgen_ac.pk_seed * 2654435761u);
    int32_t dice[8];
    for (uint32_t d = 0u; d < 8u; d++) dice[d] = (int32_t)(sgen_ac_rng(&rng) & 0xFFu);
    int32_t brown = 1024;
    int32_t max_deg = 7 * clamp(sgen_ac.pk_oct, 1, 3);
    int is_drum = drum_track(t);

    for (uint32_t i = 0u; i < len; i++) {
        step_t *s = &t->step[i];
        memset(s, 0, sizeof(*s));
        /* Voss-McCartney octave die update using trailing zeros of step index */
        uint32_t idx = i + 1u;
        uint32_t tz = 0u;
        while ((idx & 1u) == 0u && tz < 8u) { idx >>= 1; tz++; }
        if (tz < 8u) dice[tz] = (int32_t)(sgen_ac_rng(&rng) & 0xFFu);
        int32_t pink = 0;
        for (uint32_t d = 0u; d < 8u; d++) pink += dice[d];
        int32_t white = (int32_t)(sgen_ac_rng(&rng) & 0x7FFu);
        brown = clamp(brown + ((int32_t)(sgen_ac_rng(&rng) & 0xFFu) - 128), 0, 2040);

        /* Blend exponent: 0 = White (1/f^0), 50 = Pink (1/f^1), 100 = Brown (1/f^2) */
        int32_t e = (int32_t)sgen_ac.pk_exp;
        int32_t val = (e <= 50)
            ? (white * (50 - e) + pink * e) / 50
            : (pink * (100 - e) + brown * (e - 50)) / 50;

        if ((sgen_ac_rng(&rng) % 100u) >= sgen_ac.pk_dens) { s->time = ST_REST; continue; }
        int32_t deg = clamp((val * max_deg) / 2040, 0, max_deg - 1);
        s->time = ST_NOTE;
        if (is_drum) s->hit = (uint8_t)(1u << (deg & 7));
        else { s->n = 1u; s->note[0] = sgen_ac_deg_to_midi(t, deg, 3); }
        int32_t v = 96 + (((val - 1020) * (int32_t)sgen_ac.pk_vel) / 2400);
        step_set_vel(s, (uint8_t)clamp(v, 36, 127));
    }
    sgen_mark_active(t);
}

#endif /* UNLEASHED_SEQ_GEN_ACAD_C */
