/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Theo Dainis (Tessera), Felucca Unleashed Contributors
 * Tessera Suite: Organic Sources (Sprott TIDE 1..3 + Async SWARM 1..8),
 * Modular CORDS (16 live / 32 saved) with BUS A/B, GATE/HOLD, M* AMT, CLOCK/PLAY/TEMPO/FILL,
 * and 112-column MOD SCOPE ring buffer. */
#ifndef UNLEASHED_TS_CORDS_H
#define UNLEASHED_TS_CORDS_H

#define TS_CORD_HYST 256

/* Golden ratio phi = (1 + sqrt(5))/2 = 1.61803399 (Hurwitz optimal anti-synchronization) */
static const float TS_SLOTH_S[3] = {1020.0f, 62.0f, 185.0f};
static const float TS_OCHD_S[8]  = {64.0f, 39.5542f, 24.4458f, 15.1083f, 9.3375f, 5.7709f, 3.5666f, 2.2043f};

static inline int32_t ts_cclamp(int32_t v, int32_t lo, int32_t hi)
{
    return v < lo ? lo : v > hi ? hi : v;
}

static uint32_t ts_org_hash(uint32_t k)
{
    k = (k ^ (k >> 16)) * 0x7FEB352Du;
    k = (k ^ (k >> 15)) * 0x846CA68Bu;
    return k ^ (k >> 16);
}

static float ts_org_rate_k(uint32_t v)
{
    static const float OCT[9] = {1.0f / 16.0f, 1.0f / 8.0f, 1.0f / 4.0f, 1.0f / 2.0f, 1.0f, 2.0f, 4.0f, 8.0f, 16.0f};
    uint32_t i = v > 100u ? 100u : v;
    uint32_t o = i * 2u / 25u, f = i * 2u % 25u;
    float u = (float)f * (1.0f / 25.0f);
    return o >= 8u ? OCT[8] : OCT[o] * (1.0f + u * (0.6565f + 0.3435f * u));
}

static void ts_org_circuit(uint32_t tr, uint32_t c)
{
    uint32_t s = (uint32_t)(ts_cfg.trk[tr].seed ? ts_cfg.trk[tr].seed : 101u + tr * 37u) * 0x9E3779B9u + tr * 977u + c * 131u;
    float j0 = (float)(int32_t)(ts_org_hash(s) & 0xFFFFu) * (0.1f / 65536.0f) - 0.05f;
    float j1 = (float)(int32_t)(ts_org_hash(s + 1u) & 0xFFFFu) * (0.1f / 65536.0f) - 0.05f;
    float j2 = (float)(int32_t)(ts_org_hash(s + 2u) & 0xFFFFu) * (0.1f / 65536.0f) - 0.05f;
    ts_rt.x[tr][c] = -0.5f + j0;
    ts_rt.y[tr][c] = j1;
    ts_rt.z[tr][c] = j2;
}

static void ts_organic_play(void)
{
    uint32_t tr, c;
    ts_ensure_defaults();
    for (tr = 0; tr < NTRK; tr++) {
        for (c = 0; c < 3u; c++) {
            ts_org_circuit(tr, c);
            ts_rt.sloth_due[tr][c] = 0.0f;
        }
        for (c = 0; c < 8u; c++)
            ts_rt.ochd_ph[tr][c] = ts_org_hash((uint32_t)ts_cfg.trk[tr].seed * 31u + tr * 8u + c);
    }
}

static int32_t ts_organic_out(uint32_t tr, uint32_t k)
{
    tr %= NTRK;
    if (k < 3u) {
        /* Centered symmetric mapping for Sprott jerk attractor x(t) ~ [-1.8..+1.8] */
        float v = ts_rt.x[tr][k] * (1.0f / 1.85f);
        if (v < -1.0f) v = -1.0f;
        if (v > 1.0f)  v = 1.0f;
        return (int32_t)(v * 32767.0f);
    }
    if (k < 11u) {
        uint32_t p = ts_rt.ochd_ph[tr][k - 3u];
        float t = p < 0x8CCCCCCDu ? (float)p * (2.0f / 2362232013.0f) - 1.0f
                                  : 1.0f - (float)(p - 0x8CCCCCCDu) * (2.0f / 1932735283.0f);
        return (int32_t)(t * (1.5f - 0.5f * t * t) * 32767.0f);
    }
    return 0;
}

static inline void ts_sprott_deriv(float x, float y, float z, float *dx, float *dy, float *dz)
{
    /* Sprott (2000) Phys. Lett. A 266: d3x/dt3 + 0.6*d2x/dt2 + dx/dt = |x| - 1 */
    *dx = y;
    *dy = z;
    *dz = -0.6f * z - y + (x < 0.0f ? -x : x) - 1.0f;
}

static void ts_organic_tick(uint32_t n)
{
    uint32_t tr, c;
    float blk_s = (float)(n ? n : 32u) / (float)FS;
    ts_ensure_defaults();
    for (tr = 0; tr < NTRK; tr++) {
        const ts_trk_cfg_t *cfg = &ts_cfg.trk[tr];
        uint32_t sp = cfg->org_speed ? cfg->org_speed : 50u;
        uint32_t rt = cfg->org_rate  ? cfg->org_rate  : 50u;
        float ks = ts_org_rate_k(sp);
        float kr = ts_org_rate_k(rt);
        for (c = 0; c < 3u; c++) {
            float dt = (ts_rt.sloth_due[tr][c] += ks * 6.45f * blk_s / TS_SLOTH_S[c]);
            if (dt < 0.004f) continue;
            if (dt > 0.12f) dt = 0.12f;
            ts_rt.sloth_due[tr][c] = 0.0f;
            float x = ts_rt.x[tr][c], y = ts_rt.y[tr][c], z = ts_rt.z[tr][c];
            float k1x, k1y, k1z, k2x, k2y, k2z, k3x, k3y, k3z, k4x, k4y, k4z;
            float h = 0.5f * dt;
            ts_sprott_deriv(x, y, z, &k1x, &k1y, &k1z);
            ts_sprott_deriv(x + h * k1x, y + h * k1y, z + h * k1z, &k2x, &k2y, &k2z);
            ts_sprott_deriv(x + h * k2x, y + h * k2y, z + h * k2z, &k3x, &k3y, &k3z);
            ts_sprott_deriv(x + dt * k3x, y + dt * k3y, z + dt * k3z, &k4x, &k4y, &k4z);
            x += (dt * (1.0f / 6.0f)) * (k1x + 2.0f * k2x + 2.0f * k3x + k4x);
            y += (dt * (1.0f / 6.0f)) * (k1y + 2.0f * k2y + 2.0f * k3y + k4y);
            z += (dt * (1.0f / 6.0f)) * (k1z + 2.0f * k2z + 2.0f * k3z + k4z);
            ts_rt.x[tr][c] = x; ts_rt.y[tr][c] = y; ts_rt.z[tr][c] = z;
            if (!(x > -4.0f && x < 4.0f && y > -4.0f && y < 4.0f && z > -4.0f && z < 4.0f))
                ts_org_circuit(tr, c);
        }
        for (c = 0; c < 8u; c++)
            ts_rt.ochd_ph[tr][c] += (uint32_t)(kr * 4294967296.0f * blk_s / TS_OCHD_S[c]);
        /* Per-track smoothstep Perlin DRIFT + EOC pulse tracking */
        ts_rt.drift_ph[tr] += n ? n : 32u;
        {
            uint32_t b = ts_rt.drift_ph[tr] / 128u + tr * 5101u;
            uint32_t k = (b >> 14) + tr * 0x9E3779B9u;
            uint32_t f = b & 16383u;
            int32_t pa = ts_cclamp((int32_t)(ts_org_hash(k) & 0xFFFFu) - 32768, -32767, 32767);
            int32_t pc = ts_cclamp((int32_t)(ts_org_hash(k + 1u) & 0xFFFFu) - 32768, -32767, 32767);
            int64_t w = ((int64_t)f * f * (3 * 16384 - 2 * (int64_t)f)) >> 28;
            ts_rt.drift_a[tr] = (int16_t)(pa + (int32_t)(((int64_t)(pc - pa) * w) >> 14));
        }
        if (trk[tr].lfo_wrap)
            ts_rt.eoc_cnt[tr] = 6u;
        else if (ts_rt.eoc_cnt[tr])
            ts_rt.eoc_cnt[tr]--;
    }
}

/* Raw Q15 cord source read (-32767..+32767 bipolar, 0..+32767 unipolar) */
static int32_t ts_cord_raw_src(uint32_t s, uint32_t tr)
{
    tr %= NTRK;
    const track_t *t = &trk[tr];
    int32_t lfo_bi = t->p[P_LPOL] ? (t->lfo_val * 2 - 32768) : t->lfo_val;
    if (lfo_bi > 32767) lfo_bi = 32767;
    switch (s) {
    case TS_CS_LFO:    return mulq15(lfo_bi, t->lfo_fade);
    case TS_CS_ENV:    return ts_cclamp(t->m_env, 0, 32767);
    case TS_CS_VEL:    return (int32_t)t->m_vel * 258;
    case TS_CS_KEY:    return ts_cclamp(((int32_t)t->m_key - 60) * 512, -32767, 32767);
    case TS_CS_RAND:   return (int32_t)t->m_rnd;
    case TS_CS_SH:     return (int32_t)(t->lfo_rnd & 0xFFFFu) - 32768;
    case TS_CS_SLEW:   return (int32_t)t->lfo_prev;
    case TS_CS_GATE:   return (ts_run[tr].gate_on || t->seq_n || t->arp_note) ? 32767 : 0;
    case TS_CS_NOTE:   return ts_run[tr].last_note ? ts_cclamp(((int32_t)ts_run[tr].last_note - 60) * 512, -32767, 32767) : 0;
    case TS_CS_CV:     return (int32_t)ts_run[tr].cv_q7 * 258;
    case TS_CS_DRIFT:  return (int32_t)ts_rt.drift_a[tr];
    case TS_CS_TIDE1:  return ts_organic_out(tr, 0u);
    case TS_CS_TIDE2:  return ts_organic_out(tr, 1u);
    case TS_CS_TIDE3:  return ts_organic_out(tr, 2u);
    case TS_CS_EOC:    return ts_rt.eoc_cnt[tr] ? 32767 : 0;
    case TS_CS_ENERGY: return (int32_t)ts_rt.energy_q15;
    case TS_CS_BUSA:   return (int32_t)ts_rt.bus_val[0];
    case TS_CS_BUSB:   return (int32_t)ts_rt.bus_val[1];
    default:
        if (s >= TS_CS_SWARM1 && s <= TS_CS_SWARM8)
            return ts_organic_out(tr, 3u + (s - TS_CS_SWARM1));
        if (s >= TS_CS_MAC1 && s <= TS_CS_MAC4) {
            uint32_t m = s - TS_CS_MAC1;
            int32_t v = (int32_t)ul_mac_v[tr][m] + (int32_t)ts_cfg.perf_macro[m];
            return ts_cclamp(v * 327, -32767, 32767);
        }
        return 0;
    }
}

static int ts_cord_src_bipolar(uint32_t s)
{
    return s == TS_CS_LFO || s == TS_CS_KEY || s == TS_CS_RAND || s == TS_CS_SH || s == TS_CS_SLEW ||
           s == TS_CS_NOTE || s == TS_CS_DRIFT || (s >= TS_CS_TIDE1 && s <= TS_CS_SWARM8) ||
           s == TS_CS_ENERGY || s == TS_CS_BUSA || s == TS_CS_BUSB || (s >= TS_CS_MAC1 && s <= TS_CS_MAC4);
}

static int ts_has_active_cords(void)
{
    uint32_t i;
    for (i = 0; i < TS_CORD_LIVE; i++)
        if (ts_cfg.cords[i].on && ts_cfg.cords[i].src && ts_cfg.cords[i].dst) return 1;
    if (ts_cfg.mod_depth_set && ts_cfg.mod_depth_set <= 100u) return 1;
    return 0;
}

/* Evaluated normalized source (respects BI/UNI/GATE/HOLD) */
static int32_t ts_cord_eval_src(uint32_t idx)
{
    const ts_cord_t *c = &ts_cfg.cords[idx];
    if (!c->on || !c->src) return 0;
    if (c->kind == TS_CK_GATE || c->dst == TS_CD_CLOCK)
        return ts_rt.cord_gate[idx] ? 32767 : 0;
    if (c->kind == TS_CK_HOLD)
        return (int32_t)ts_rt.cord_hold[idx];
    int32_t x = ts_cord_raw_src(c->src, c->src_trk);
    if (c->kind == TS_CK_UNI && ts_cord_src_bipolar(c->src))
        x = (x + 32768) >> 1;
    return x;
}

static void ts_cord_hold_bar(uint32_t ti)
{
    uint32_t i;
    for (i = 0; i < TS_CORD_LIVE; i++) {
        const ts_cord_t *c = &ts_cfg.cords[i];
        if (c->on && c->kind == TS_CK_HOLD && c->hold_clk == 0u && c->dst_trk == ti)
            ts_rt.cord_hold[i] = (int16_t)ts_cord_raw_src(c->src, c->src_trk);
    }
}

static void ts_cord_hold_note(uint32_t ti)
{
    uint32_t i;
    for (i = 0; i < TS_CORD_LIVE; i++) {
        const ts_cord_t *c = &ts_cfg.cords[i];
        if (c->on && c->kind == TS_CK_HOLD && c->hold_clk == (uint8_t)(ti + 1u))
            ts_rt.cord_hold[i] = (int16_t)ts_cord_raw_src(c->src, c->src_trk);
    }
}

static int ts_cord_any_block(uint32_t ti)
{
    uint32_t i;
    for (i = 0; i < TS_CORD_LIVE; i++) {
        const ts_cord_t *c = &ts_cfg.cords[i];
        if (!c->on || !c->src || !c->dst || c->dst_trk != ti) continue;
        if (c->dst >= TS_CD_PAN && c->dst <= TS_CD_ENV_FLT) return 1;
    }
    return 0;
}

static int ts_cord_any_voice(uint32_t ti)
{
    uint32_t i;
    for (i = 0; i < TS_CORD_LIVE; i++) {
        const ts_cord_t *c = &ts_cfg.cords[i];
        if (!c->on || !c->src || !c->dst || c->dst_trk != ti) continue;
        if (c->dst >= TS_CD_PITCH && c->dst <= TS_CD_AMP) return 1;
    }
    return 0;
}

#if !defined(__PI32V2__)
static float ts_cord_out_f[TS_CORD_LIVE] __attribute__((section(".pool")));
static float ts_blk_bak_pf[NTRK][8] __attribute__((section(".pool")));
#endif

static void ts_cord_tick(uint32_t n)
{
    uint32_t i;
    int32_t mod_dep_pct = ts_cfg.mod_depth_set ? (int32_t)(ts_cfg.mod_depth_set - 1u) : 100;
    int32_t bus_raw[2] = {0, 0}, bus_cnt[2] = {0, 0};
    int32_t tempo_acc = 0;
    uint8_t fill_hit = 0u, play_has[NTRK] = {0}, play_open[NTRK] = {0};
    static int8_t  eff_amt[TS_CORD_LIVE];
    static int32_t m_scale_q12[TS_CORD_LIVE];

    ts_organic_tick(n);

    if (!ts_has_active_cords()) {
        ts_rt.bus_val[0] = ts_rt.bus_val[1] = 0;
        ts_rt.cord_tempo_q12 = 4096;
        ts_rt.cord_fill = 0u;
        for (i = 0; i < NTRK; i++) {
            ts_rt.play_shut[i] = 0u;
            ts_rt.cord_shift[i] = 0;
            ts_rt.cord_velo[i] = 0;
        }
        return;
    }

    /* Pass 1: GATE hysteresis comparators + CLOCK edge triggers + M* AMT base setup */
    for (i = 0; i < TS_CORD_LIVE; i++) {
        const ts_cord_t *c = &ts_cfg.cords[i];
        eff_amt[i] = c->amt;
        m_scale_q12[i] = 4096;
        if (!c->on || !c->src) {
            ts_rt.cord_gate[i] = 0u;
            ts_rt.cord_out[i] = 0;
#if !defined(__PI32V2__)
            ts_cord_out_f[i] = 0.0f;
#endif
            continue;
        }
        if (c->kind == TS_CK_GATE || c->dst == TS_CD_CLOCK) {
            int32_t x = ts_cord_raw_src(c->src, c->src_trk);
            int32_t th = (32768 * (int32_t)c->off) / 100;
            uint8_t was = ts_rt.cord_gate[i];
            uint8_t now = was ? (x > th) : (x > th + TS_CORD_HYST);
            ts_rt.cord_gate[i] = now;
            if (c->dst == TS_CD_CLOCK) {
                int neg = (c->amt < 0);
                int edge = neg ? (was && !now) : (!was && now);
                if (edge && c->amt != 0) {
                    int32_t a = c->amt < 0 ? -c->amt : c->amt;
                    uint32_t div = a >= 80 ? 1u : a >= 42 ? 2u : a >= 25 ? 3u : 4u;
                    uint32_t dtr = c->dst_trk % NTRK;
                    ts_rt.clk_cnt[dtr]++;
                    if ((ts_rt.clk_cnt[dtr] % div) == 0u && ts_rt.clk_pending[dtr] < 16u)
                        ts_rt.clk_pending[dtr]++;
                }
            }
        }
    }

    /* Pass 2: Evaluate M1..M16 AMT modifiers + MOD_DEPTH modifiers */
    for (i = 0; i < TS_CORD_LIVE; i++) {
        const ts_cord_t *c = &ts_cfg.cords[i];
        if (!c->on || !c->src || !c->dst) continue;
        if (c->dst >= TS_CD_M1_AMT && c->dst <= TS_CD_M16_AMT) {
            uint32_t tgt = c->dst - TS_CD_M1_AMT;
            int32_t xv = ts_cord_eval_src(i);
            int32_t mv = (int32_t)((xv * (int32_t)c->amt) / 32767) + (int32_t)c->off;
            if (c->scale_mode) {
                int32_t sc = 4096 + (mv * 4096) / 100;
                if (sc < 0) sc = 0;
                m_scale_q12[tgt] = (m_scale_q12[tgt] * sc) >> 12;
            } else {
                eff_amt[tgt] = (int8_t)ts_cclamp((int32_t)eff_amt[tgt] + mv, -100, 100);
            }
        } else if (c->dst == TS_CD_MOD_DEPTH) {
            int32_t xv = ts_cord_eval_src(i);
            mod_dep_pct = ts_cclamp(mod_dep_pct + (int32_t)((xv * (int32_t)c->amt) / 32767) + c->off, 0, 100);
        }
    }

    /* Pass 3: Compute all live cord outputs + special targets + BUS A/B + reset per-track transients */
    for (i = 0; i < NTRK; i++) {
        ts_rt.cord_shift[i] = 0;
        ts_rt.cord_velo[i]  = 0;
    }

    for (i = 0; i < TS_CORD_LIVE; i++) {
        const ts_cord_t *c = &ts_cfg.cords[i];
        if (!c->on || !c->src || !c->dst) {
            ts_rt.cord_out[i] = 0;
#if !defined(__PI32V2__)
            ts_cord_out_f[i] = 0.0f;
#endif
            continue;
        }
        int32_t x = ts_cord_eval_src(i);
        int32_t a = ((int32_t)eff_amt[i] * m_scale_q12[i]) >> 12;
        if (c->dst != TS_CD_BUSA && c->dst != TS_CD_BUSB &&
            !(c->dst >= TS_CD_M1_AMT && c->dst <= TS_CD_M16_AMT) && c->dst != TS_CD_MOD_DEPTH)
            a = (a * mod_dep_pct) / 100;
        int32_t off_q15 = ((int32_t)c->off * 32767) / 100;
        if (c->kind == TS_CK_GATE || c->dst == TS_CD_CLOCK) off_q15 = 0;
        int32_t out = ts_cclamp((x * a) / 100 + off_q15, -32767, 32767);
        ts_rt.cord_out[i] = (int16_t)out;
#if !defined(__PI32V2__)
        {
            float af = ((float)eff_amt[i] * (float)m_scale_q12[i]) / 4096.0f;
            if (c->dst != TS_CD_BUSA && c->dst != TS_CD_BUSB &&
                !(c->dst >= TS_CD_M1_AMT && c->dst <= TS_CD_M16_AMT) && c->dst != TS_CD_MOD_DEPTH)
                af *= (float)mod_dep_pct * 0.01f;
            float offf = (c->kind == TS_CK_GATE || c->dst == TS_CD_CLOCK) ? 0.0f : ((float)c->off * 0.01f);
            float outf = ((float)x * (1.0f / 32767.0f)) * (af * 0.01f) + offf;
            if (outf < -1.0f) outf = -1.0f;
            if (outf > 1.0f)  outf = 1.0f;
            ts_cord_out_f[i] = outf;
        }
#endif

        uint32_t dtr = c->dst_trk % NTRK;
        if (c->dst == TS_CD_BUSA || c->dst == TS_CD_BUSB) {
            uint32_t b = c->dst - TS_CD_BUSA;
            uint8_t bm = ts_cfg.bus[b].mode;
            if (!bus_cnt[b]) { bus_raw[b] = out; }
            else if (bm == TS_BUS_SUM)  bus_raw[b] += out;
            else if (bm == TS_BUS_MAX)  { if (out > bus_raw[b]) bus_raw[b] = out; }
            else if (bm == TS_BUS_MIN)  { if (out < bus_raw[b]) bus_raw[b] = out; }
            else if (bm == TS_BUS_DIFF) bus_raw[b] -= out;
            bus_cnt[b]++;
        } else if (c->dst == TS_CD_SHIFT) {
            ts_rt.cord_shift[dtr] = (int8_t)ts_cclamp(ts_rt.cord_shift[dtr] + (out * 24) / 32767, -24, 24);
        } else if (c->dst == TS_CD_VELO) {
            ts_rt.cord_velo[dtr]  = (int16_t)ts_cclamp(ts_rt.cord_velo[dtr] + (out * 127) / 32767, -127, 127);
        } else if (c->dst == TS_CD_PLAY) {
            play_has[dtr] = 1u;
            if (out >= 16384) play_open[dtr] = 1u;
        } else if (c->dst == TS_CD_TEMPO) {
            tempo_acc += out;
        } else if (c->dst == TS_CD_FILL) {
            if (out >= 16384) fill_hit = 1u;
        }
    }

    for (i = 0; i < NTRK; i++)
        ts_rt.play_shut[i] = (play_has[i] && !play_open[i]) ? 1u : 0u;
    ts_rt.cord_fill = fill_hit;
    /* TEMPO: +32767 => 2.0x (8192), 0 => 1.0x (4096), -32767 => 0.5x (2048) */
    if (tempo_acc) {
        int32_t tq = ts_cclamp(tempo_acc, -32767, 32767);
        ts_rt.cord_tempo_q12 = tq >= 0 ? (4096 + (tq * 4096) / 32767)
                                       : (4096 + (tq * 2048) / 32767);
    } else {
        ts_rt.cord_tempo_q12 = 4096;
    }

    /* Update BUS A / B with 1-pole LAG filter */
    for (i = 0; i < 2u; i++) {
        static const uint16_t LAG_DIV[13] = {1, 2, 4, 8, 16, 32, 64, 128, 256, 512, 1024, 2048, 4096};
        int32_t target = bus_cnt[i] ? ts_cclamp(bus_raw[i], -32767, 32767) : 0;
        uint32_t lag = ts_cfg.bus[i].lag < 13u ? ts_cfg.bus[i].lag : 12u;
        if (!lag) {
            ts_rt.bus_acc[i] = target << 8;
        } else {
            int32_t cur = ts_rt.bus_acc[i] >> 8;
            int32_t step = (target - cur) / (int32_t)LAG_DIV[lag];
            if (step == 0 && target != cur) step = (target > cur) ? 1 : -1;
            ts_rt.bus_acc[i] = (cur + step) << 8;
        }
        ts_rt.bus_val[i] = (int16_t)(ts_rt.bus_acc[i] >> 8);
    }

    /* MOD SCOPE sampling into 112-col buffer (decimated to readable sweep rate) */
    if (++ts_rt.sc_acc >= (ts_rt.sc_div ? ts_rt.sc_div : 24u)) {
        ts_rt.sc_acc = 0u;
        uint32_t sc_i = ts_rt.sc_cord % TS_CORD_LIVE;
        const ts_cord_t *sc = &ts_cfg.cords[sc_i];
        int32_t raw_s = sc->on && sc->src ? ts_cord_raw_src(sc->src, sc->src_trk) : 0;
        int32_t dst_v = ts_rt.cord_out[sc_i];
        uint32_t w = ts_rt.sc_w % 112u;
        ts_rt.sc_src[w] = (int8_t)ts_cclamp(raw_s / 258, -127, 127);
        ts_rt.sc_dst[w] = (int8_t)ts_cclamp(dst_v / 258, -127, 127);
        ts_rt.sc_w = (uint8_t)((w + 1u) % 112u);
    }
}

/* Voice-rate cord hook called from mod.c mod_voice() */
static void ts_cord_voice(const track_t *t, const voice_t *v, int32_t *pit, int32_t *cut, int32_t *shp, int32_t *gain)
{
    uint32_t ti = (uint32_t)(t - trk) % NTRK, i;
    (void)v;
    if (!ts_cord_any_voice(ti)) return;
    for (i = 0; i < TS_CORD_LIVE; i++) {
        const ts_cord_t *c = &ts_cfg.cords[i];
        if (!c->on || !c->src || c->dst_trk != ti) continue;
        int32_t o = ts_rt.cord_out[i];
        if (c->dst == TS_CD_PITCH)     *pit += (o * 192) >> 15; /* +-12 st in 1/16 st units (mod.c scale) */
        else if (c->dst == TS_CD_CUT)  *cut += o >> 1;          /* +-16383 Q8 cutoff (mod.c AMT 64 scale) */
        else if (c->dst == TS_CD_SHP)  *shp += o >> 1;          /* +-16383 Q8 shape */
        else if (c->dst == TS_CD_AMP) {
            int32_t g = 32767 + o;
            *gain = mulq15(*gain, ts_cclamp(g, 0, 32767));
        }
    }
}

/* Generator/step-rate cord parameter modulator */
static int32_t ts_cord_gen_val(uint32_t ti, uint32_t dst, int32_t base, int32_t lo, int32_t hi)
{
    uint32_t i;
    int32_t acc = 0, rng = hi - lo;
    if (rng <= 0) return base;
    for (i = 0; i < TS_CORD_LIVE; i++) {
        const ts_cord_t *c = &ts_cfg.cords[i];
        if (c->on && c->src && c->dst == dst && c->dst_trk == ti)
            acc += (ts_rt.cord_out[i] * rng) / 32767;
    }
    return ts_cclamp(base + acc, lo, hi);
}

/* Per-block parameter backup/restore for TS_CD_PAN .. TS_CD_AN_VARY */
static int16_t ts_blk_bak_p[NTRK][8] __attribute__((section(".pool")));
static uint8_t ts_blk_bak_id[NTRK][8] __attribute__((section(".pool")));
static uint8_t ts_blk_bak_n[NTRK];

static uint32_t ts_cord_param_id(uint32_t dst)
{
    switch (dst) {
    case TS_CD_PAN:     return P_PAN;
    case TS_CD_LEVEL:   return P_LEVEL;
    case TS_CD_LFO_RTE: return P_LRATE;
    case TS_CD_LFO_DEP: return P_LD_PIT;
    case TS_CD_DLY:     return P_DLY;
    case TS_CD_REV:     return P_REV;
    case TS_CD_ENV_FLT: return P_ED_FLT;
    default:            return 0xFFu;
    }
}

static void ts_cord_block_begin(track_t *t, uint32_t ti)
{
    uint32_t i, j;
    ts_blk_bak_n[ti] = 0u;
    if (!ts_cord_any_block(ti)) return;
#if !defined(__PI32V2__)
    ul_pf_sync_track(t);
#endif
    for (i = 0; i < TS_CORD_LIVE; i++) {
        const ts_cord_t *c = &ts_cfg.cords[i];
        if (!c->on || !c->src || c->dst_trk != ti) continue;
        uint32_t pid = ts_cord_param_id(c->dst);
        if (pid < P_COUNT) {
            const param_desc_t *pd = pid >= P_E0 ? &ENGINES[t->engine]->edit[pid - P_E0] : &TP[pid];
            for (j = 0; j < ts_blk_bak_n[ti] && ts_blk_bak_id[ti][j] != pid; j++) ;
            if (j == ts_blk_bak_n[ti] && j < 8u) {
                ts_blk_bak_id[ti][j] = (uint8_t)pid;
                ts_blk_bak_p[ti][j]  = t->p[pid];
#if !defined(__PI32V2__)
                ts_blk_bak_pf[ti][j] = ul_pf[ti][pid];
#endif
                ts_blk_bak_n[ti]++;
            }
#if !defined(__PI32V2__)
            {
                float vf = ul_pf_get(t, pid) + ts_cord_out_f[i] * (float)(pd->max - pd->min);
                ul_pf_set(t, pid, vf, pd->min, pd->max);
            }
#else
            int32_t rng = pd->max - pd->min;
            t->p[pid] = (int16_t)ts_cclamp((int32_t)t->p[pid] + ((ts_rt.cord_out[i] * rng) >> 15), pd->min, pd->max);
#endif
        }
    }
}

static void ts_cord_block_end(track_t *t, uint32_t ti)
{
    uint32_t j;
    for (j = 0; j < ts_blk_bak_n[ti]; j++) {
        uint32_t pid = ts_blk_bak_id[ti][j];
        t->p[pid] = ts_blk_bak_p[ti][j];
#if !defined(__PI32V2__)
        if (ti < NTRK && pid < P_COUNT) {
            ul_pf_snap[ti][pid] = ts_blk_bak_p[ti][j];
            ul_pf[ti][pid] = ts_blk_bak_pf[ti][j];
        }
#endif
    }
    ts_blk_bak_n[ti] = 0u;
}

#endif /* UNLEASHED_TS_CORDS_H */
