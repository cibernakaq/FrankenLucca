/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 * Lote 03 (v0.20) DSP & Sequencer Engine:
 *   - 16-node Custom LFO Shaper (RAMP / STEP / Cosine SMOOTH)
 *   - Loopable 8-point MSEG with per-segment concavity curves
 *   - 4 x 1024-step Mod Lanes with divider & slew interpolation
 *   - Non-destructive Spice & Dice harmonic/octave/velocity/lane variation */
#ifndef UNLEASHED_UL_MODSEQ_C
#define UNLEASHED_UL_MODSEQ_C

/* 1. Custom 16-Node LFO Shaper */
static int32_t ul_shaper_eval(uint32_t ti, uint32_t lfo_idx, uint32_t ph)
{
    const ul_shaper_t *sp = &ul_lfo_shp[ti % NTRK][lfo_idx & 1u];
    uint32_t n = (sp->steps >= 2u && sp->steps <= UL_SHP_NODES) ? sp->steps : UL_SHP_NODES;
    /* Scale phase [0..0xFFFFFFFF] cleanly into [0 .. n*65536) via 64-bit math */
    uint32_t pos_q16 = (uint32_t)(((uint64_t)ph * n) >> 16);
    uint32_t idx = (pos_q16 >> 16) % n;
    uint32_t nx = (idx + 1u) % n;
    uint32_t frac = pos_q16 & 0xFFFFu;
    int32_t y0 = (int32_t)sp->val[idx] * 32767 / 100;
    int32_t y1 = (int32_t)sp->val[nx] * 32767 / 100;

    if (sp->mode == SHP_STEP)
        return y0;
    if (sp->mode == SHP_SMOOTH) {
        /* Cosine ease-in-out using osc_sine: (1 - cos(pi * t)) / 2 */
        uint32_t cph = (frac << 15) + 0x40000000u; /* pi/2 + pi*frac */
        int32_t w = (32767 - osc_sine(cph)) >> 1;  /* 0..32767 smooth S-curve */
        return y0 + (((y1 - y0) * w) >> 15);
    }
    return y0 + (int32_t)(((int64_t)(y1 - y0) * (int32_t)frac) >> 16);
}

/* 2. Loopable 8-Point MSEG */
static void ul_mseg_voice_start(uint32_t ti, uint32_t vi, int retrig)
{
    const ul_mseg_t *cfg = &ul_mseg_cfg[ti % NTRK];
    ul_mseg_rt_t *rt = &ul_mseg_rt[ti % NTRK][vi % NVOICE];
    rt->last_gate = 1u;
    if (cfg->mode == MSEG_OFF) {
        rt->seg = 0u;
        rt->seg_pos = 0u;
        rt->dir = 1;
        rt->active = 0u;
        rt->val_q15 = 0;
        return;
    }
    if (retrig || !rt->active) {
        rt->seg = 0u;
        rt->seg_pos = 0u;
        rt->dir = 1;
        rt->active = 1u;
        rt->val_q15 = (int16_t)clamp((int32_t)cfg->lvl[0] * 32767 / 100, -32767, 32767);
    }
}

static int32_t ul_mseg_curve(int32_t t_q15, int32_t crv)
{
    /* Surge-style concavity: crv in [-100..+100] */
    if (!crv) return t_q15;
    int32_t t2 = (t_q15 * t_q15) >> 15;
    int32_t c_q15 = crv * 327;
    if (c_q15 > 0)
        return t_q15 + (((t2 - t_q15) * c_q15) >> 15);
    int32_t it = 32767 - t_q15;
    int32_t log_t = 32767 - ((it * it) >> 15);
    return t_q15 + (((log_t - t_q15) * (-c_q15)) >> 15);
}

static void ul_mseg_tick_voice(uint32_t ti, uint32_t vi, int gate, uint32_t n)
{
    const ul_mseg_t *cfg = &ul_mseg_cfg[ti % NTRK];
    ul_mseg_rt_t *rt = &ul_mseg_rt[ti % NTRK][vi % NVOICE];
    if (cfg->mode == MSEG_OFF) {
        rt->active = 0u;
        rt->val_q15 = 0;
        return;
    }
    if (!rt->last_gate && gate)
        ul_mseg_voice_start(ti, vi, gate);
    rt->last_gate = (uint8_t)(gate != 0);
    if (!rt->active) return;

    uint32_t pts = (cfg->pts >= 2u && cfg->pts <= UL_MSEG_PTS) ? cfg->pts : UL_MSEG_PTS;
    uint32_t ls = cfg->loop_s < pts ? cfg->loop_s : 0u;
    uint32_t le = (cfg->loop_e > ls && cfg->loop_e < pts) ? cfg->loop_e : (pts - 1u);
    uint32_t seg = rt->seg < pts ? rt->seg : 0u;
    uint32_t d = cfg->dur[seg] ? cfg->dur[seg] : 32u;

    /* Base step: at rate=64, dur=32 takes ~320 ms (14112 samples) */
    uint32_t rate_q8 = 32u + ((uint32_t)cfg->rate * 64u); /* 32..8160 */
    uint32_t step_q16 = (uint32_t)(((uint64_t)n * rate_q8 * 24u) / (d ? d : 1u));
    if (step_q16 < 4u) step_q16 = 4u;

    rt->seg_pos += step_q16;
    while (rt->seg_pos >= 65536u && rt->active) {
        rt->seg_pos -= 65536u;
        if (cfg->mode == MSEG_ONE) {
            if (seg + 1u < pts) seg++;
            else { rt->active = 0u; rt->seg_pos = 65536u; break; }
        } else if (cfg->mode == MSEG_LOOP) {
            if (!gate && seg >= le) {
                if (seg + 1u < pts) seg++;
                else { rt->active = 0u; rt->seg_pos = 65536u; break; }
            } else if (seg >= le) {
                seg = ls;
            } else {
                seg++;
            }
        } else { /* MSEG_PING */
            if (!gate && seg >= le) {
                if (seg + 1u < pts) seg++;
                else { rt->active = 0u; rt->seg_pos = 65536u; break; }
            } else if (rt->dir > 0) {
                if (seg + 1u >= le) { rt->dir = -1; seg = le; }
                else seg++;
            } else {
                if (seg <= ls + 1u) { rt->dir = 1; seg = ls; }
                else seg--;
            }
        }
    }
    rt->seg = (uint8_t)seg;
    uint32_t nx;
    if (!rt->active) {
        nx = pts - 1u;
        rt->val_q15 = (int16_t)clamp((int32_t)cfg->lvl[nx] * 32767 / 100, -32767, 32767);
        return;
    }
    if (cfg->mode == MSEG_LOOP && gate && seg >= le) nx = ls;
    else if (cfg->mode == MSEG_PING && rt->dir < 0) nx = seg > ls ? seg - 1u : ls;
    else nx = (seg + 1u) % pts;

    int32_t y0 = (int32_t)cfg->lvl[seg] * 32767 / 100;
    int32_t y1 = (int32_t)cfg->lvl[nx] * 32767 / 100;
    int32_t t_crv = ul_mseg_curve((int32_t)(rt->seg_pos >> 1), cfg->crv[seg]);
    rt->val_q15 = (int16_t)clamp(y0 + (((y1 - y0) * t_crv) >> 15), -32767, 32767);
}

static int32_t ul_mseg_val_of(uint32_t ti, uint32_t vi)
{
    return ul_mseg_rt[ti % NTRK][vi % NVOICE].val_q15;
}

/* 3. 4 x 1024-Step Continuous Mod Lanes + Spice Jitter */
static inline uint32_t ul_hash32(uint32_t a, uint32_t b, uint32_t c)
{
    uint32_t x = a * 0x9E3779B9u ^ b * 0x85EBCA6Bu ^ c * 0xC2B2AE35u;
    x ^= x >> 16; x *= 0x85EBCA6Bu; x ^= x >> 13;
    return x;
}

static void ul_mlane_seq_step(uint32_t ti, uint32_t slen, int reset_pos)
{
    uint32_t ln;
    ti %= NTRK;
    const ul_mlane_cfg_t *mc = &ul_mlane_cfg[ti];
    ul_mlane_rt_t *rt = &ul_mlane_rt[ti];
    const ul_spice_t *sp = &ul_spice_cfg[ti];

    for (ln = 0; ln < UL_MLANES; ln++) {
        uint32_t div = mc->div[ln] >= 1u ? mc->div[ln] : 1u;
        uint32_t len = (mc->len[ln] >= 1u && mc->len[ln] <= NSTEP) ? mc->len[ln] : (slen ? slen : 16u);
        if (reset_pos) {
            rt->pos[ln] = 0u;
            rt->sub[ln] = 0u;
        } else {
            rt->sub[ln]++;
            if (rt->sub[ln] >= div) {
                rt->sub[ln] = 0u;
                rt->pos[ln] = (uint16_t)((rt->pos[ln] + 1u) % len);
            }
        }
        int32_t v = (int32_t)ul_mlane_val[ti][ln][rt->pos[ln] % NSTEP];
        int32_t eff_sp = clamp((int32_t)sp->spice + (int32_t)ul_spice_mod_off[ti], 0, 100);
        if (eff_sp > 0) {
            uint32_t h = ul_hash32(sp->dice_seed, (ti << 12) | (ln << 10) | rt->pos[ln], 0x51A7u);
            int32_t j = (int32_t)(h % 201u) - 100;
            v = clamp(v + (j * eff_sp) / 100, -100, 100);
        }
        rt->tgt_q15[ln] = clamp(v * 32767 / 100, -32767, 32767);
        if (!mc->smooth[ln])
            rt->cur_q15[ln] = rt->tgt_q15[ln];
    }
}

static void ul_mlane_block_tick(uint32_t ti)
{
    uint32_t ln;
    ti %= NTRK;
    const ul_mlane_cfg_t *mc = &ul_mlane_cfg[ti];
    ul_mlane_rt_t *rt = &ul_mlane_rt[ti];
    for (ln = 0; ln < UL_MLANES; ln++) {
        if (!mc->smooth[ln]) {
            int32_t v = (int32_t)ul_mlane_val[ti][ln][rt->pos[ln] % NSTEP] * 32767 / 100;
            if (!ul_spice_cfg[ti].spice && !ul_spice_mod_off[ti]) rt->tgt_q15[ln] = v;
            rt->cur_q15[ln] = rt->tgt_q15[ln];
        } else {
            /* smooth=1 -> fast slew (coeff~12000 Q15), smooth=100 -> slow (coeff~160 Q15) */
            int32_t k = clamp(12800 / (int32_t)mc->smooth[ln], 128, 16384);
            rt->cur_q15[ln] += ((rt->tgt_q15[ln] - rt->cur_q15[ln]) * k) >> 15;
        }
    }
}

static int32_t ul_mlane_val_of(uint32_t ti, uint32_t lane)
{
    return ul_mlane_rt[ti % NTRK].cur_q15[lane % UL_MLANES];
}

#endif /* UNLEASHED_UL_MODSEQ_C */
