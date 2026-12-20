/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 * Lotes L4 & L5 DSP Runtime:
 *   - L4: 16 Panner Maps, VoiceMod micro-offsets, Snap DCA, Sostenuto (CC66)
 *   - L5: 64-Step LFO (FREE + SEMI LOCK + NOTE ADV), Phase Stagger, Quantized/Looping Envelopes */
#ifndef UNLEASHED_UL_L45_DSP_C
#define UNLEASHED_UL_L45_DSP_C

/* 16 Panner Maps returning stereo pan -64 (Hard L) .. +64 (Hard R) */
static int8_t ul_l4_pan_for(uint32_t ti, uint32_t vi, uint32_t note)
{
    ti %= NTRK;
    uint32_t pm = ul_lv_cfg[ti].pan_map % PMAP_N;
    if (pm == PMAP_OFF) return 0;
    ul_lv_rt_t *rt = &ul_lv_rt[ti];
    uint32_t seq = rt->pan_rr++;
    static const int8_t R4[4]  = { -52, -18, 18, 52 };
    static const int8_t R8[8]  = { -60, -40, -20, 0, 20, 40, 60, 0 };
    static const int8_t SD[4]  = { -64, 64, -24, 24 };
    static const int8_t MR[4]  = { -58, 58, 58, -58 };
    static const int8_t CN[4]  = { 0, -48, 48, 0 };
    static const int8_t PG[4]  = { -60, 0, 60, 0 };
    static const int8_t TR3[3] = { -54, 54, 0 };
    static const int8_t ST2[4] = { 28, -60, -28, 60 };
    static const int8_t SW[16] = { -42, 36, -60, 14, 58, -18, 48, -52, 22, -32, 62, -10, -48, 44, -26, 54 };

    switch (pm) {
    case PMAP_ALT:    return (seq & 1u) ? 62 : -62;
    case PMAP_ALT50:  return (seq & 1u) ? 34 : -34;
    case PMAP_ROT4:   return R4[seq & 3u];
    case PMAP_ROT8:   return R8[seq & 7u];
    case PMAP_SIDES:  return SD[seq & 3u];
    case PMAP_MIRROR: return MR[seq & 3u];
    case PMAP_REV:    return (seq & 1u) ? -62 : 62;
    case PMAP_SPREAD: return (int8_t)(-56 + (int32_t)((vi & 15u) * 112u / 15u));
    case PMAP_CNTR:   return CN[seq & 3u];
    case PMAP_PING3:  return PG[seq & 3u];
    case PMAP_TRIO:   return TR3[seq % 3u];
    case PMAP_SWARM:  return SW[(vi + seq) & 15u];
    case PMAP_WIDE2:  return (seq & 2u) ? 64 : -64;
    case PMAP_STEP2:  return ST2[seq & 3u];
    case PMAP_OCTLR:  return (note & 1u) ? 56 : -56;
    default:          return 0;
    }
}

/* Per-voice VoiceMod value Q15 (-32767..+32767) scaled by vmod_amt */
static int32_t ul_l4_vmod_q15(uint32_t ti, uint32_t vi)
{
    ti %= NTRK;
    vi %= NVOICE;
    const ul_lv_cfg_t *c = &ul_lv_cfg[ti];
    if (!c->vmod_mode || !c->vmod_amt) return 0;
    static const int8_t ANLG[16] = { -14, 22, -38, 10, 44, -28, 16, -48, 32, -8, 52, -22, -40, 26, -12, 36 };
    static const int8_t HARM[16] = { 0, -24, 24, -48, 48, -12, 12, -36, 36, -60, 60, -18, 18, -30, 30, 0 };
    int32_t raw = 0;
    switch (c->vmod_mode % VMOD_N) {
    case VMOD_ANALOG: raw = ANLG[vi & 15u]; break;
    case VMOD_SPREAD: raw = -60 + (int32_t)(vi * 120u / (NVOICE - 1u)); break;
    case VMOD_HARM:   raw = HARM[vi & 15u]; break;
    case VMOD_CUST:   raw = c->vmod_val[vi]; break;
    default:          raw = 0; break;
    }
    return clamp((raw * 512 * (int32_t)c->vmod_amt) / 100, -32767, 32767);
}

static void ul_l4_sost_cc(uint32_t ti, uint32_t val)
{
    ti %= NTRK;
    track_t *t = &trk[ti];
    ul_lv_rt_t *rt = &ul_lv_rt[ti];
    uint32_t i;
    if (val >= 64u) {
        if (!rt->sost_on) {
            uint16_t m = 0u;
            for (i = 0u; i < NVOICE; i++)
                if (t->v[i].gate) m |= (uint16_t)(1u << i);
            rt->sost_on = 1u;
            rt->sost_mask = m;
        }
    } else if (rt->sost_on) {
        for (i = 0u; i < NVOICE; i++) {
            if (((rt->sost_mask >> i) & 1u) && t->v[i].gate) {
                t->v[i].gate = 0u;
                t->v[i].stage = 3u;
                sk_v_stage2[ti][i] = 3u;
            }
        }
        rt->sost_on = 0u;
        rt->sost_mask = 0u;
    }
}

/* Lote L5: 64-step LFO evaluation & step advance */
static void ul_l5_ensure_pattern(uint32_t ti)
{
    ul_lv_cfg_t *c = &ul_lv_cfg[ti % NTRK];
    uint32_t i, any = 0u;
    for (i = 0u; i < UL_LFO_STEP_N; i++)
        if (c->step_lfo_val[i]) { any = 1u; break; }
    if (!any && c->step_lfo_mode) {
        /* Helpful musical default arpeggiated step pattern if user flips mode ON from zero-init */
        static const int8_t DEF_L5[16] = { 0, 12, 7, 24, 0, -12, 12, 7, 19, 12, 24, 7, 0, 5, 7, 12 };
        for (i = 0u; i < UL_LFO_STEP_N; i++)
            c->step_lfo_val[i] = DEF_L5[i & 15u];
    }
}

static void ul_l5_step_on_note(uint32_t ti)
{
    ti %= NTRK;
    const ul_lv_cfg_t *c = &ul_lv_cfg[ti];
    if (!c->step_lfo_mode || !c->step_lfo_adv) return;
    ul_l5_ensure_pattern(ti);
    uint32_t len = clamp(c->step_lfo_len ? c->step_lfo_len : 16u, 2u, UL_LFO_STEP_N);
    ul_lv_rt_t *rt = &ul_lv_rt[ti];
    rt->step_pos = (uint8_t)((rt->step_pos + 1u) % len);
}

static int32_t ul_l5_step_block_tick(uint32_t ti, uint32_t ph)
{
    ti %= NTRK;
    const ul_lv_cfg_t *c = &ul_lv_cfg[ti];
    if (!c->step_lfo_mode) { ul_lv_rt[ti].step_q15 = 0; return 0; }
    ul_l5_ensure_pattern(ti);
    ul_lv_rt_t *rt = &ul_lv_rt[ti];
    uint32_t len = clamp(c->step_lfo_len ? c->step_lfo_len : 16u, 2u, UL_LFO_STEP_N);
    uint32_t idx;
    if (c->step_lfo_adv) {
        idx = rt->step_pos % len;
    } else {
        idx = (uint32_t)(((uint64_t)ph * len) >> 32) % len;
        rt->step_pos = (uint8_t)idx;
    }
    int32_t raw = c->step_lfo_val[idx];
    int32_t tgt = clamp(raw * 512, -32767, 32767);
    if (c->step_lfo_slew > 0u) {
        int32_t rate = 32767 - (int32_t)c->step_lfo_slew * 310;
        rt->step_q15 += ((tgt - rt->step_q15) * clamp(rate, 512, 32767)) >> 15;
    } else {
        rt->step_q15 = tgt;
    }
    return rt->step_q15;
}

static int32_t ul_l5_step_lfo_q15(uint32_t ti, uint32_t ph)
{
    ti %= NTRK;
    const ul_lv_cfg_t *c = &ul_lv_cfg[ti];
    if (!c->step_lfo_mode) return 0;
    ul_l5_ensure_pattern(ti);
    if (c->step_lfo_slew > 0u)
        return ul_lv_rt[ti].step_q15;
    uint32_t len = clamp(c->step_lfo_len ? c->step_lfo_len : 16u, 2u, UL_LFO_STEP_N);
    uint32_t idx = c->step_lfo_adv ? (ul_lv_rt[ti].step_pos % len)
                                   : ((uint32_t)(((uint64_t)ph * len) >> 32) % len);
    return clamp((int32_t)c->step_lfo_val[idx] * 512, -32767, 32767);
}

#endif /* UNLEASHED_UL_L45_DSP_C */
