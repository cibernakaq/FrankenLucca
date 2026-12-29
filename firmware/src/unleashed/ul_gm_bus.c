/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * 16-Channel General MIDI Backing Bus:
 *   - 32-voice polyphonic SoundFont PCM engine (Cubic Hermite interp + 1-pole LPF + stereo pan + soft clip)
 *   - Consumes ul_smf_evs[] in lockstep with song.g[G_BPM] / transport PLAY / loop points
 *   - Shares ul_sfz_pool upper slice safely via ul_gm_bank
 */
#ifndef UNLEASHED_UL_GM_BUS_C
#define UNLEASHED_UL_GM_BUS_C

#include "ul_gm_bus.h"

static uint16_t ul_gm_ev_order[UL_SMF_MAX_EV] __attribute__((section(".pool")));

static void ul_gm_bus_reset_router(void)
{
    uint32_t c;
    for (c = 0u; c < UL_GM_CH; c++) {
        ul_gm_bus.ch_mode[c] = UL_GM_MODE_BUS;
        ul_gm_bus.ch_prog[c] = 0u;
        ul_gm_bus.ch_vol[c]  = 100u;
        ul_gm_bus.ch_mod[c]  = 0u;
        ul_gm_bus.ch_expr[c] = 127u;
        ul_gm_bus.ch_pan[c]  = 0;
    }
    ul_gm_bus.mute_mask  = 0u;
    ul_gm_bus.solo_mask  = 0u;
    ul_gm_bus.master_vol = 100u;
}

static void ul_gm_bus_init(void)
{
    memset(&ul_gm_bus, 0, sizeof(ul_gm_bus));
    ul_gm_bus_reset_router();
    ul_gm_bus.ppqn        = UL_SMF_PPQN_DEFAULT;
    ul_gm_bus.initialized = 1u;
    fx_gm_sync_fn         = ul_gm_bus_sync_transport;
    fx_gm_render_fn       = ul_gm_bus_render;
}

static void ul_gm_bus_ensure_init(void)
{
    if (!ul_gm_bus.initialized)
        ul_gm_bus_init();
}

static uint32_t ul_gm_bus_active_voices(void)
{
    uint32_t i, cnt = 0u;
    for (i = 0u; i < UL_GM_VOICES; i++) {
        if (ul_gm_bus.voices[i].stage != UL_GM_ST_OFF)
            cnt++;
    }
    return cnt;
}

static int ul_gm_bus_ch_audible(uint8_t ch)
{
    uint16_t bit;
    if (!ul_gm_bus.bus_enabled || ch >= UL_GM_CH)
        return 0;
    if (ul_gm_bus.ch_mode[ch] != UL_GM_MODE_BUS)
        return 0;
    bit = (uint16_t)(1u << ch);
    if (ul_gm_bus.mute_mask & bit)
        return 0;
    if (ul_gm_bus.solo_mask != 0u && !(ul_gm_bus.solo_mask & bit))
        return 0;
    return 1;
}

static uint32_t ul_gm_pow2_q16(int32_t d16)
{
    int32_t c = clamp(d16, -1536, 1536);
    uint32_t u = (uint32_t)(c + 192 * 16), oct = u / 192u;
    uint32_t p0 = pitch_inc(1600u);
    uint32_t r = p0 ? (uint32_t)(((uint64_t)pitch_inc(1600u + (u % 192u)) << 16) / p0) : 65536u;
    return oct >= 16u ? (r << (oct - 16u)) : (r >> (16u - oct));
}

static int ul_gm_bus_alloc_voice(uint8_t ch, uint8_t note)
{
    uint32_t i;
    int32_t best = -1, best_env = 0x7FFFFFFF;

    for (i = 0u; i < UL_GM_VOICES; i++) {
        if (ul_gm_bus.voices[i].stage == UL_GM_ST_OFF)
            return (int)i;
    }
    for (i = 0u; i < UL_GM_VOICES; i++) {
        if (ul_gm_bus.voices[i].ch == ch && ul_gm_bus.voices[i].note == note)
            return (int)i;
    }
    for (i = 0u; i < UL_GM_VOICES; i++) {
        if (ul_gm_bus.voices[i].stage == UL_GM_ST_REL && ul_gm_bus.voices[i].env < best_env) {
            best_env = ul_gm_bus.voices[i].env;
            best = (int32_t)i;
        }
    }
    if (best >= 0)
        return (int)best;

    best = 0;
    best_env = ul_gm_bus.voices[0].env;
    for (i = 1u; i < UL_GM_VOICES; i++) {
        if (ul_gm_bus.voices[i].env < best_env) {
            best_env = ul_gm_bus.voices[i].env;
            best = (int32_t)i;
        }
    }
    return (int)best;
}

static void ul_gm_bus_note_on_internal(uint8_t ch, uint8_t note, uint8_t vel, uint8_t is_seq, uint32_t end_tick)
{
    uint16_t zidx = 0xFFFFu;
    const ul_gm_zone_t *z;
    int vi;
    uint32_t i;

    ul_gm_bus_ensure_init();
    ch &= 15u;
    note &= 127u;
    vel &= 127u;
    if (vel == 0u) {
        ul_gm_bus_note_off(ch, note);
        return;
    }
    if (!ul_gm_bus_ch_audible(ch))
        return;

    z = ul_gm_bank_find_zone(ul_gm_bus.ch_prog[ch], (uint8_t)(ch == 9u), note, vel, &zidx);
    if (!z || zidx >= UL_GM_MAX_ZONES || !z->loaded || z->len < 8u)
        return;

    /* Exclusive class choke on same channel (e.g., closed/open hi-hat) */
    if (z->exclusive_class > 0u) {
        for (i = 0u; i < UL_GM_VOICES; i++) {
            bgm_voice_t *ov = &ul_gm_bus.voices[i];
            if (ov->stage != UL_GM_ST_OFF && ov->ch == ch && ov->zone < UL_GM_MAX_ZONES) {
                if (ul_gm_bank.zones[ov->zone].exclusive_class == z->exclusive_class) {
                    ov->gate = 0u;
                    ov->stage = UL_GM_ST_REL;
                }
            }
        }
    }

    vi = ul_gm_bus_alloc_voice(ch, note);
    if (vi < 0 || (uint32_t)vi >= UL_GM_VOICES)
        return;

    bgm_voice_t *v = &ul_gm_bus.voices[vi];
    memset(v, 0, sizeof(*v));

    int32_t tune16 = ((int32_t)z->tune_cents * 16) / 100;
    int32_t d16    = ((int32_t)note - (int32_t)z->pitch_keycenter) * 16 + tune16;
    uint32_t r_q16 = ul_gm_pow2_q16(d16);
    uint32_t brate = z->rate_q16 ? z->rate_q16 : 65536u;
    uint32_t inc   = (uint32_t)(((uint64_t)r_q16 * brate) >> 16);
    if (inc == 0u) inc = 1u;

    int32_t pan     = clamp((int32_t)ul_gm_bus.ch_pan[ch] + (int32_t)z->pan, -63, 63);
    int32_t l_pan   = 2896 - (pan > 0 ? (pan * 45) : 0) + (pan < 0 ? (-pan * 18) : 0);
    int32_t r_pan   = 2896 + (pan > 0 ? (pan * 18) : 0) - (pan < 0 ? (-pan * 45) : 0);
    int32_t vel_q12  = ((int32_t)vel * 4096) / 127;
    int32_t vol_q12  = ((int32_t)ul_gm_bus.ch_vol[ch] * 4096) / 127;
    int32_t expr_q12 = ((int32_t)(ul_gm_bus.ch_expr[ch] ? ul_gm_bus.ch_expr[ch] : 127u) * 4096) / 127;
    int32_t amp_q12  = (((vel_q12 * vol_q12) >> 13) * expr_q12) >> 12; /* headroom 0.5x + CC11 expr */

    v->pos_q16  = 0u;
    v->inc_q16  = inc;
    v->env      = 0;
    v->lp_z     = 0;
    v->l_gain   = (amp_q12 * clamp(l_pan, 0, 4096)) >> 12;
    v->r_gain   = (amp_q12 * clamp(r_pan, 0, 4096)) >> 12;
    v->end_tick = end_tick;
    v->zone     = zidx;
    v->stage    = UL_GM_ST_ATK;
    v->note     = note;
    v->vel      = vel;
    v->ch       = ch;
    v->gate     = 1u;
    v->seq_note = is_seq;
}

static void ul_gm_bus_note_on(uint8_t ch, uint8_t note, uint8_t vel)
{
    ul_gm_bus_note_on_internal(ch, note, vel, 0u, 0u);
}

static void ul_gm_bus_note_off(uint8_t ch, uint8_t note)
{
    uint32_t i;
    ch &= 15u;
    note &= 127u;
    for (i = 0u; i < UL_GM_VOICES; i++) {
        bgm_voice_t *v = &ul_gm_bus.voices[i];
        if (v->stage != UL_GM_ST_OFF && v->ch == ch && v->note == note && v->gate) {
            v->gate = 0u;
            if (v->zone < UL_GM_MAX_ZONES &&
                ul_gm_bank.zones[v->zone].loop_mode != UL_SFZ_LOOP_ONE_SHOT) {
                v->stage = UL_GM_ST_REL;
            }
        }
    }
}

static void ul_gm_bus_all_notes_off(void)
{
    uint32_t i;
    for (i = 0u; i < UL_GM_VOICES; i++) {
        if (ul_gm_bus.voices[i].stage != UL_GM_ST_OFF) {
            ul_gm_bus.voices[i].gate     = 0u;
            ul_gm_bus.voices[i].seq_note = 0u;
            ul_gm_bus.voices[i].stage    = UL_GM_ST_REL;
        }
    }
}

static void ul_gm_bus_release_seq_notes(void)
{
    uint32_t i;
    for (i = 0u; i < UL_GM_VOICES; i++) {
        bgm_voice_t *v = &ul_gm_bus.voices[i];
        if (v->stage != UL_GM_ST_OFF && v->seq_note) {
            v->gate     = 0u;
            v->seq_note = 0u;
            v->stage    = UL_GM_ST_REL;
        }
    }
}

static void ul_gm_bus_arm_smf(uint32_t ev_n, uint16_t ppqn, uint32_t loop_ticks)
{
    uint32_t i, gap;
    ul_gm_bus_ensure_init();
    if (ev_n > UL_SMF_MAX_EV)
        ev_n = UL_SMF_MAX_EV;
    for (i = 0u; i < ev_n; i++)
        ul_gm_ev_order[i] = (uint16_t)i;

    /* Shell sort event indices by start_tick */
    for (gap = ev_n >> 1; gap > 0u; gap >>= 1) {
        for (i = gap; i < ev_n; i++) {
            uint16_t key = ul_gm_ev_order[i];
            uint32_t kt  = ul_smf_evs[key].start_tick;
            uint32_t j   = i;
            while (j >= gap) {
                uint16_t prev = ul_gm_ev_order[j - gap];
                uint32_t pt   = ul_smf_evs[prev].start_tick;
                if (pt < kt || (pt == kt && prev <= key))
                    break;
                ul_gm_ev_order[j] = prev;
                j -= gap;
            }
            ul_gm_ev_order[j] = key;
        }
    }

    ul_gm_bus_all_notes_off();
    ul_gm_bus.ppqn       = ppqn ? ppqn : UL_SMF_PPQN_DEFAULT;
    ul_gm_bus.ev_count   = ev_n;
    ul_gm_bus.loop_ticks = loop_ticks;
    ul_gm_bus.cur_tick   = 0u;
    ul_gm_bus.tick_q16   = 0u;
    ul_gm_bus.ev_cursor  = 0u;
    ul_gm_bus.seq_loaded = ev_n > 0u ? 1u : 0u;
}

static void ul_gm_bus_tick_step(uint32_t tick480)
{
    uint32_t ppqn, target, wrapped, i;
    if (!ul_gm_bus.bus_enabled || !ul_gm_bus.seq_loaded)
        return;

    ppqn   = ul_gm_bus.ppqn ? ul_gm_bus.ppqn : UL_SMF_PPQN_DEFAULT;
    target = (ppqn == 480u) ? tick480 : (uint32_t)(((uint64_t)tick480 * ppqn) / 480u);
    wrapped = (ul_gm_bus.loop_ticks > 0u) ? (target % ul_gm_bus.loop_ticks) : target;

    if (wrapped < ul_gm_bus.cur_tick) {
        ul_gm_bus_release_seq_notes();
        ul_gm_bus.ev_cursor = 0u;
    }

    /* Release expired sequencer voices */
    for (i = 0u; i < UL_GM_VOICES; i++) {
        bgm_voice_t *v = &ul_gm_bus.voices[i];
        if (v->stage != UL_GM_ST_OFF && v->seq_note && v->gate && wrapped >= v->end_tick) {
            v->gate = 0u;
            if (v->zone < UL_GM_MAX_ZONES &&
                ul_gm_bank.zones[v->zone].loop_mode != UL_SFZ_LOOP_ONE_SHOT) {
                v->stage = UL_GM_ST_REL;
            }
        }
    }

    while (ul_gm_bus.ev_cursor < ul_gm_bus.ev_count) {
        const ul_smf_ev_t *ev = &ul_smf_evs[ul_gm_ev_order[ul_gm_bus.ev_cursor]];
        if (ev->start_tick > wrapped)
            break;
        if (ev->start_tick + ev->dur_ticks > wrapped) {
            uint8_t ch = ev->ch & 15u;
            if (ul_gm_bus_ch_audible(ch)) {
                uint32_t end_t = ev->start_tick + ev->dur_ticks;
                if (ul_gm_bus.loop_ticks > 0u && end_t > ul_gm_bus.loop_ticks)
                    end_t = ul_gm_bus.loop_ticks;
                ul_gm_bus_note_on_internal(ch, ev->note, ev->vel, 1u, end_t);
            }
        }
        ul_gm_bus.ev_cursor++;
    }

    ul_gm_bus.cur_tick = wrapped;
}

static void ul_gm_bus_sync_transport(uint32_t nsamp)
{
    if (!ul_gm_bus.bus_enabled || !ul_gm_bus.seq_loaded || !song.playing) {
        if (ul_gm_bus.was_playing) {
            ul_gm_bus_all_notes_off();
            ul_gm_bus.was_playing = 0u;
            ul_gm_bus.tick_q16    = 0u;
            ul_gm_bus.cur_tick    = 0u;
            ul_gm_bus.ev_cursor   = 0u;
        }
        return;
    }

    if (!ul_gm_bus.was_playing) {
        ul_gm_bus.was_playing = 1u;
        ul_gm_bus.tick_q16    = 0u;
        ul_gm_bus.cur_tick    = 0u;
        ul_gm_bus.ev_cursor   = 0u;
        ul_gm_bus_tick_step(0u);
    }

    uint32_t bpm = (uint32_t)clamp(song.g[G_BPM], 40, 240);
    uint64_t dt_q16 = (((uint64_t)nsamp * bpm * 480ull) << 16) / (60ull * FS);
    ul_gm_bus.tick_q16 += dt_q16;
    ul_gm_bus_tick_step((uint32_t)(ul_gm_bus.tick_q16 >> 16));
}

static inline int32_t ul_gm_sample_at(const int16_t *pcm, uint32_t len, uint32_t ls, uint32_t le,
                                      uint32_t llen, int do_loop, int32_t idx)
{
    if (idx < 0)
        return pcm[0];
    uint32_t u = (uint32_t)idx;
    if (do_loop && llen > 0u) {
        if (u >= le)
            u = ls + ((u - ls) % llen);
        if (u >= len) u = len - 1u;
        return (int32_t)pcm[u];
    }
    if (u >= len)
        return 0;
    return (int32_t)pcm[u];
}

static void ul_gm_bus_render(int32_t *out_l, int32_t *out_r, uint32_t nsamp)
{
    uint32_t i, vi;
    if (!out_l || !out_r || nsamp == 0u)
        return;
    if (ul_gm_bus_active_voices() == 0u)
        return;

    int32_t mv = clamp((int32_t)ul_gm_bus.master_vol, 0, 127);
    if (mv == 0)
        return;

    for (i = 0u; i < nsamp; i++) {
        int32_t sum_l = 0, sum_r = 0;

        for (vi = 0u; vi < UL_GM_VOICES; vi++) {
            bgm_voice_t *v = &ul_gm_bus.voices[vi];
            if (v->stage == UL_GM_ST_OFF || v->zone >= UL_GM_MAX_ZONES)
                continue;

            const ul_gm_zone_t *z = &ul_gm_bank.zones[v->zone];
            if (!z->loaded || z->len < 2u || z->pcm_off + z->len > UL_SFZ_POOL_SAMPLES) {
                v->stage = UL_GM_ST_OFF;
                continue;
            }

            /* Advance ADSR envelope */
            if (v->stage == UL_GM_ST_ATK) {
                uint8_t prog = ul_gm_bus.ch_prog[v->ch] & 0x7Fu;
                int32_t atk_step = (v->ch != 9u && prog >= 40u && prog <= 55u) ? 512 : 4096;
                v->env += atk_step;
                if (v->env >= 32767) {
                    v->env   = 32767;
                    v->stage = UL_GM_ST_DEC;
                }
            } else if (v->stage == UL_GM_ST_DEC) {
                if (!v->gate && z->loop_mode != UL_SFZ_LOOP_ONE_SHOT) {
                    v->stage = UL_GM_ST_REL;
                } else if (v->ch != 9u && z->prog_slot < UL_GM_MAX_PROGS &&
                           ul_gm_bank.slots[z->prog_slot].source_kind == UL_GM_SRC_FALLBACK) {
                    uint8_t prog = ul_gm_bus.ch_prog[v->ch] & 0x7Fu;
                    if (prog < 16u || (prog >= 24u && prog <= 31u) || (prog >= 104u && prog <= 119u)) {
                        v->env -= (v->env >> 13) + 1;
                        if (v->env < 1024) v->env = 1024;
                    }
                }
            } else { /* UL_GM_ST_REL */
                v->env -= (v->env >> 10) + 12;
                if (v->env <= 0) {
                    v->env   = 0;
                    v->stage = UL_GM_ST_OFF;
                    continue;
                }
            }

            const int16_t *pcm = &ul_sfz_pool[z->pcm_off];
            int do_loop = (z->loop_mode == UL_SFZ_LOOP_CONTINUOUS) ||
                          (z->loop_mode == UL_SFZ_LOOP_SUSTAIN && v->gate);
            uint32_t ls   = z->loop_start < z->len ? z->loop_start : 0u;
            uint32_t le   = (z->loop_end > ls + 1u && z->loop_end <= z->len) ? z->loop_end : z->len;
            uint32_t llen = le - ls;

            uint32_t idx      = (uint32_t)(v->pos_q16 >> 16);
            uint32_t frac_q16 = (uint32_t)(v->pos_q16 & 0xFFFFu);

            if (!do_loop && idx >= z->len) {
                v->stage = UL_GM_ST_OFF;
                v->env   = 0;
                continue;
            }

            /* 4-point Cubic Hermite Catmull-Rom interpolation */
            int32_t y0 = ul_gm_sample_at(pcm, z->len, ls, le, llen, do_loop, (int32_t)idx - 1);
            int32_t y1 = ul_gm_sample_at(pcm, z->len, ls, le, llen, do_loop, (int32_t)idx);
            int32_t y2 = ul_gm_sample_at(pcm, z->len, ls, le, llen, do_loop, (int32_t)idx + 1);
            int32_t y3 = ul_gm_sample_at(pcm, z->len, ls, le, llen, do_loop, (int32_t)idx + 2);
            int32_t t  = (int32_t)(frac_q16 >> 1); /* Q15 */
            int32_t t3 = -y0 + 3 * y1 - 3 * y2 + y3;
            int32_t t2 = 2 * y0 - 5 * y1 + 4 * y2 - y3;
            int32_t acc = (int32_t)(((int64_t)t3 * t) >> 15) + t2;
            acc = (int32_t)(((int64_t)acc * t) >> 15) + (y2 - y0);
            int32_t s = clamp(y1 + (int32_t)(((int64_t)acc * t) >> 16), -32768, 32767);

            /* Advance phase with loop wrap */
            v->pos_q16 += (uint64_t)v->inc_q16;
            if (do_loop && llen > 0u) {
                uint32_t nidx = (uint32_t)(v->pos_q16 >> 16);
                if (nidx >= le) {
                    nidx = ls + ((nidx - ls) % llen);
                    v->pos_q16 = ((uint64_t)nidx << 16) | (v->pos_q16 & 0xFFFFu);
                }
            }

            /* 1-pole velocity LPF */
            int32_t lp_k = 6144 + ((int32_t)v->vel * 26623) / 127;
            v->lp_z += (int32_t)(((int64_t)(s - v->lp_z) * lp_k) >> 15);

            int32_t amp = (int32_t)(((int64_t)v->lp_z * v->env) >> 15);
            sum_l += (amp * v->l_gain) >> 12;
            sum_r += (amp * v->r_gain) >> 12;
        }

        sum_l = softclip((sum_l * mv) >> 7);
        sum_r = softclip((sum_r * mv) >> 7);
        out_l[i] += sum_l;
        out_r[i] += sum_r;
    }
}

#endif /* UNLEASHED_UL_GM_BUS_C */
