/* SPDX-License-Identifier: MPL-2.0 OR GPL-3.0-only */
/* FL-Provenance: ORIGINAL_SOLO_AUTHORED */
/* Pure C11 Academic Generative Sequencer Algorithms (Factor Oracle, HMM-Viterbi, PCFG,
 * Witek Syncopation, XronoMorph, Schillinger, Hawkes, Xenakis Cloud, 1/f Pink).
 * Zero globals, zero heap, zero Felucca core dependency. */
#ifndef FL_ORIG_SEQ_GEN_ACAD_KERNEL_H
#define FL_ORIG_SEQ_GEN_ACAD_KERNEL_H

#include "../fl_orig_dsp.h"

#ifdef __cplusplus
extern "C" {
#endif

#define FL_FO_MAX_STATES 256u
#define FL_FO_ALPHA      16u
#define FL_HMM_STATES    12u

typedef struct {
    uint16_t len;
    int16_t  slink[FL_FO_MAX_STATES];
    uint16_t lrs[FL_FO_MAX_STATES];
    uint8_t  sym[FL_FO_MAX_STATES];
    int16_t  trans[FL_FO_MAX_STATES][FL_FO_ALPHA];
} fl_fo_t;

static inline uint32_t fl_sgac_rng(uint32_t *s)
{
    uint32_t x = *s ? *s : 0x9E3779B9u;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *s = x;
    return x;
}

static inline uint32_t fl_sgac_scale_pcs(uint16_t sm, uint8_t pcs[12])
{
    uint32_t n = 0u;
    for (uint32_t i = 0u; i < 12u; i++) {
        if ((sm >> i) & 1u) pcs[n++] = (uint8_t)i;
    }
    if (!n) {
        pcs[0] = 0u;
        n = 1u;
    }
    return n;
}

static inline uint8_t fl_sgac_deg_to_midi(uint16_t sm, uint8_t root_pc, int32_t deg, int32_t base_oct)
{
    uint8_t pcs[12];
    uint32_t npc = fl_sgac_scale_pcs(sm, pcs);
    int32_t root = (int32_t)(root_pc % 12u);
    int32_t oct = (deg >= 0) ? (deg / (int32_t)npc) : (-((-deg + (int32_t)npc - 1) / (int32_t)npc));
    int32_t idx = deg - oct * (int32_t)npc;
    int32_t midi = 12 * (base_oct + 1 + oct) + root + (int32_t)pcs[idx];
    return (uint8_t)flm_clampi(midi, 24, 108);
}

static inline uint8_t fl_sgac_midi_to_sym(uint16_t sm, uint8_t root_pc, uint8_t midi)
{
    uint8_t pcs[12];
    uint32_t npc = fl_sgac_scale_pcs(sm, pcs);
    int32_t root = (int32_t)(root_pc % 12u);
    int32_t rel = (int32_t)midi - 48 - root;
    int32_t oct = (rel >= 0) ? (rel / 12) : (-((-rel + 11) / 12));
    int32_t pc = rel - oct * 12;
    int32_t deg = 0;
    for (uint32_t i = 0u; i < npc; i++) {
        if ((int32_t)pcs[i] <= pc) deg = (int32_t)i;
    }
    return (uint8_t)flm_clampi(oct * (int32_t)npc + deg, 0, (int32_t)(FL_FO_ALPHA - 1u));
}

static inline void fl_fo_init(fl_fo_t *fo)
{
    fo->len = 1u;
    fo->slink[0] = -1;
    fo->lrs[0] = 0u;
    fo->sym[0] = 0u;
    for (uint32_t c = 0u; c < FL_FO_ALPHA; c++) {
        fo->trans[0][c] = -1;
    }
}

static inline uint16_t fl_fo_lcs_len(const fl_fo_t *fo, int32_t p, int32_t q)
{
    uint16_t k = 0u;
    while (p > 0 && q > 0 && fo->sym[p] == fo->sym[q] && k < 64u) {
        k++;
        p--;
        q--;
    }
    return k;
}

static inline void fl_fo_append(fl_fo_t *fo, uint8_t sym)
{
    if (fo->len >= FL_FO_MAX_STATES - 1u) return;
    uint16_t i = fo->len;
    uint8_t s = (uint8_t)(sym % FL_FO_ALPHA);
    fo->sym[i] = s;
    for (uint32_t c = 0u; c < FL_FO_ALPHA; c++) {
        fo->trans[i][c] = -1;
    }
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
        fo->lrs[i] = fl_fo_lcs_len(fo, i, sf);
    }
    fo->len = (uint16_t)(i + 1u);
}

static inline uint32_t fl_witek_score(const uint8_t hit[16])
{
    static const int8_t W[16] = { 0, -3, -2, -3, -1, -3, -2, -3, -1, -3, -2, -3, -1, -3, -2, -3 };
    uint32_t score = 0u;
    for (uint32_t i = 0u; i < 16u; i++) {
        uint32_t nxt = (i + 1u) & 15u;
        if (hit[i] && !hit[nxt] && W[nxt] > W[i]) {
            score += (uint32_t)(W[nxt] - W[i]);
        }
    }
    return score;
}

static inline void fl_witek_optimize(uint8_t hit[16], uint8_t dens_pct, uint8_t target_pct, uint32_t seed)
{
    uint32_t rng = 0x3C6EF372u ^ (seed * 2654435761u);
    memset(hit, 0, 16u);
    uint32_t target_hits = (uint32_t)flm_clampi((int32_t)dens_pct * 10 / 100, 3, 10);
    for (uint32_t i = 0u; i < 16u && target_hits; i++) {
        if ((i & 3u) == 0u || (i & 1u) == 0u) {
            hit[i] = 1u;
            target_hits--;
        }
    }
    uint32_t tgt_sc = ((uint32_t)target_pct * 14u) / 100u;
    uint32_t cur_sc = fl_witek_score(hit);
    for (uint32_t it = 0u; it < 48u && cur_sc != tgt_sc; it++) {
        uint32_t a = fl_sgac_rng(&rng) & 15u;
        uint32_t b = fl_sgac_rng(&rng) & 15u;
        if (a == b || hit[a] == hit[b]) continue;
        uint8_t ta = hit[a];
        hit[a] = hit[b];
        hit[b] = ta;
        uint32_t ns = fl_witek_score(hit);
        int32_t d_old = (int32_t)cur_sc - (int32_t)tgt_sc;
        int32_t d_new = (int32_t)ns - (int32_t)tgt_sc;
        if (d_old < 0) d_old = -d_old;
        if (d_new < 0) d_new = -d_new;
        if (d_new <= d_old) {
            cur_sc = ns;
        } else {
            hit[b] = hit[a];
            hit[a] = ta;
        }
    }
}

static inline void fl_hmm_viterbi_decode(const uint8_t pc_hist[32][12], uint32_t nbars,
                                         uint8_t style, uint8_t out_path[32])
{
    static const uint16_t CHORD_MASK[FL_HMM_STATES] = {
        0x0891u, 0x0A24u, 0x0890u, 0x0221u, 0x0884u, 0x0211u,
        0x0824u, 0x0244u, 0x0910u, 0x0424u, 0x0121u, 0x0111u
    };
    static const int16_t TRANS_BONUS[FL_HMM_STATES][FL_HMM_STATES] = {
        { 12, 16,  8, 22, 20, 18,  6, 10, 10, 12, 10, 10 },
        {  8,  6,  4, 14, 28,  6, 12, 10,  4,  6, 12,  4 },
        {  4,  8,  4, 18,  6, 22,  4,  4, 12,  6,  4,  4 },
        { 22, 16,  4,  8, 26,  6, 10, 14,  6, 10, 14,  8 },
        { 32,  4,  4, 10,  8, 20,  4,  4,  6, 10,  6,  8 },
        { 10, 22, 10, 20, 16,  6,  4, 12,  6,  8,  8,  8 },
        { 30,  4,  4,  6, 14,  8,  4,  4,  4,  4,  4,  4 },
        {  4,  4,  4,  6, 32,  4,  4,  4,  4,  4,  4,  4 },
        {  4,  4,  4,  8,  6, 30,  4,  4,  4,  4,  4,  4 },
        { 22,  6,  4, 20, 12,  6,  4,  4,  4,  6,  8, 12 },
        { 26,  6,  4,  8, 18,  6,  4,  4,  4,  8,  6, 10 },
        { 14,  4,  4,  8, 20,  4,  4,  4,  4, 18,  8,  6 }
    };
    if (nbars == 0u) return;
    if (nbars > 32u) nbars = 32u;
    int32_t dp[32][FL_HMM_STATES];
    uint8_t bt[32][FL_HMM_STATES];
    for (uint32_t b = 0u; b < nbars; b++) {
        for (uint32_t st = 0u; st < FL_HMM_STATES; st++) {
            int32_t em = 0;
            for (uint32_t pc = 0u; pc < 12u; pc++) {
                if (!pc_hist[b][pc]) continue;
                if ((CHORD_MASK[st] >> pc) & 1u) em += 18 * (int32_t)pc_hist[b][pc];
                else em -= 8 * (int32_t)pc_hist[b][pc];
            }
            if (style == 0u && st >= 7u) em -= 16;
            if (b == 0u) {
                dp[b][st] = em + (st == 0u ? 20 : 0);
                bt[b][st] = 0u;
            } else {
                int32_t best = -1000000;
                uint8_t bprev = 0u;
                for (uint32_t pr = 0u; pr < FL_HMM_STATES; pr++) {
                    int32_t sc = dp[b - 1u][pr] + TRANS_BONUS[pr][st] + em;
                    if (sc > best) {
                        best = sc;
                        bprev = (uint8_t)pr;
                    }
                }
                dp[b][st] = best;
                bt[b][st] = bprev;
            }
        }
    }
    int32_t best_end = -1000000;
    uint8_t cur_st = 0u;
    for (uint32_t st = 0u; st < FL_HMM_STATES; st++) {
        int32_t sc = dp[nbars - 1u][st] + (st == 0u ? 18 : 0);
        if (sc > best_end) {
            best_end = sc;
            cur_st = (uint8_t)st;
        }
    }
    out_path[nbars - 1u] = cur_st;
    for (int32_t b = (int32_t)nbars - 2; b >= 0; b--) {
        out_path[b] = bt[b + 1][out_path[b + 1]];
    }
}

static inline void fl_pcfg_expand(uint8_t sym, uint8_t depth, uint8_t sec_dom_pct, uint32_t *rng,
                                  uint8_t *out, uint32_t *cnt, uint32_t max_out)
{
    if (*cnt >= max_out) return;
    if (depth == 0u || sym >= 3u) {
        if (sym == 0u) out[(*cnt)++] = 7u;
        else if (sym == 1u) out[(*cnt)++] = 6u;
        else if (sym == 2u) out[(*cnt)++] = 5u;
        else out[(*cnt)++] = sym;
        return;
    }
    uint32_t r = fl_sgac_rng(rng) % 100u;
    if (sym == 0u) {
        if (r < 38u) {
            fl_pcfg_expand(0u, (uint8_t)(depth - 1u), sec_dom_pct, rng, out, cnt, max_out);
            fl_pcfg_expand(1u, (uint8_t)(depth - 1u), sec_dom_pct, rng, out, cnt, max_out);
        } else if (r < 68u) {
            fl_pcfg_expand(2u, (uint8_t)(depth - 1u), sec_dom_pct, rng, out, cnt, max_out);
            fl_pcfg_expand(7u, 0u, sec_dom_pct, rng, out, cnt, max_out);
        } else if (r < 85u) {
            out[(*cnt)++] = 4u;
        } else {
            out[(*cnt)++] = 7u;
        }
    } else if (sym == 1u) {
        if (r < 42u) {
            fl_pcfg_expand(2u, (uint8_t)(depth - 1u), sec_dom_pct, rng, out, cnt, max_out);
            fl_pcfg_expand(6u, 0u, sec_dom_pct, rng, out, cnt, max_out);
        } else if (r < 42u + sec_dom_pct) {
            out[(*cnt)++] = 8u;
            if (*cnt < max_out) out[(*cnt)++] = 6u;
        } else {
            out[(*cnt)++] = 6u;
        }
    } else {
        if (r < 45u) {
            out[(*cnt)++] = 5u;
        } else if (r < 80u) {
            out[(*cnt)++] = 3u;
        } else {
            out[(*cnt)++] = 5u;
            if (*cnt < max_out) out[(*cnt)++] = 3u;
        }
    }
}

static inline int fl_euclid_hit_ac(uint32_t step, uint32_t k, uint32_t n, uint32_t rot)
{
    if (n == 0u || k == 0u) return 0;
    if (k >= n) return 1;
    uint32_t p = (step + rot) % n;
    return (((p * k) % n) < k) ? 1 : 0;
}

static inline int fl_xronomorph_eval(uint32_t mode, uint32_t p, uint32_t a, uint32_t b, uint32_t n, uint8_t *out_vel)
{
    int hit = 0;
    uint8_t vel = 96u;
    if (mode == 0u) {
        if (fl_euclid_hit_ac(p, a, n, 0u)) {
            uint32_t rank = (p * a) / n;
            hit = 1;
            vel = fl_euclid_hit_ac(rank, b, a, 0u) ? 118u : 78u;
        }
    } else if (mode == 1u) {
        uint32_t g1 = (n % 2u == 0u) ? 2u : 3u;
        uint32_t g2 = (n % 3u == 0u) ? 3u : 4u;
        int h1 = (p % (n / g1)) == 0u;
        int h2 = (((p + 1u) % n) % (n / (g2 ? g2 : 1u))) == 0u;
        hit = h1 || h2;
        vel = (h1 && h2) ? 120u : (h1 ? 102u : 82u);
    } else {
        for (uint32_t k = 0u; k < a; k++) {
            if (((k * b) % n) == p) {
                hit = 1;
                vel = (k == 0u) ? 120u : 94u;
                break;
            }
        }
    }
    if (out_vel) *out_vel = vel;
    return hit;
}

static inline float fl_hawkes_step(float *exc, float mu, float alpha, float beta, uint32_t *rng, int *out_fired)
{
    if (alpha >= beta * 0.92f) alpha = beta * 0.92f;
    *exc *= flm_expf(-beta);
    float lam = mu + *exc;
    float p_fire = 1.0f - flm_expf(-lam);
    float u = (float)(fl_sgac_rng(rng) & 0xFFFFu) / 65536.0f;
    if (u < p_fire) {
        *exc += alpha;
        *out_fired = 1;
    } else {
        *out_fired = 0;
    }
    return lam;
}

static inline void fl_xenakis_sample_event(uint32_t *rng, float lam, float k_shape, float gamma,
                                           int32_t *out_deg, uint32_t *out_adv, uint8_t *out_vel)
{
    float u1 = ((float)(fl_sgac_rng(rng) & 0xFFFFu) + 1.0f) / 65537.0f;
    float u2 = ((float)(fl_sgac_rng(rng) & 0xFFFFu) + 1.0f) / 65537.0f;
    float ioi = powf(-logf(u1), 1.0f / k_shape) / lam;
    float cauchy = gamma * tanf(FLM_PI * (u2 - 0.5f) * 0.90f);
    *out_deg = flm_clampi((int32_t)lroundf(7.0f + cauchy), 0, 14);
    *out_vel = (uint8_t)flm_clampi(78 + (int32_t)(u2 * 46.0f), 40, 127);
    *out_adv = (uint32_t)flm_clampi((int32_t)lroundf(ioi), 1, 8);
}

static inline int32_t fl_voss_pink_step(uint32_t i, int32_t dice[8], int32_t *brown,
                                        uint8_t exp_pct, uint32_t *rng)
{
    uint32_t idx = i + 1u;
    uint32_t tz = 0u;
    while ((idx & 1u) == 0u && tz < 8u) {
        idx >>= 1;
        tz++;
    }
    if (tz < 8u) dice[tz] = (int32_t)(fl_sgac_rng(rng) & 0xFFu);
    int32_t pink = 0;
    for (uint32_t d = 0u; d < 8u; d++) pink += dice[d];
    int32_t white = (int32_t)(fl_sgac_rng(rng) & 0x7FFu);
    *brown = flm_clampi(*brown + ((int32_t)(fl_sgac_rng(rng) & 0xFFu) - 128), 0, 2040);
    int32_t e = (int32_t)exp_pct;
    return (e <= 50)
        ? (white * (50 - e) + pink * e) / 50
        : (pink * (100 - e) + *brown * (e - 50)) / 50;
}

#ifdef __cplusplus
}
#endif

#endif /* FL_ORIG_SEQ_GEN_ACAD_KERNEL_H */
