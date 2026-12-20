/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 * Lote 05 (v0.22) DSP Engine:
 *   - XYZ Touch Matrix block slewing
 *   - Mutable Instruments Warps 20-Band Vocoder Inter-Track & ain1 Sidechain */
#ifndef UNLEASHED_UL_PERF5_C
#define UNLEASHED_UL_PERF5_C

#include "../mi/mi_fx.h"
#include "ul_voc_decoders.c"

static void ul_xyz_block_tick(uint32_t ti)
{
    ti %= NTRK;
    const ul_xyz_trk_t *xc = &ul_xyz_cfg[ti];
    int32_t tx = clamp(((int32_t)xc->x_off * 32767) / 63, -32767, 32767);
    int32_t ty = clamp(((int32_t)xc->y_off * 32767) / 63, -32767, 32767);
    int32_t tz = clamp(((int32_t)xc->z * 32767) / 127, 0, 32767);

    if (xc->hold && ul_xyz_latched[ti]) return;
    ul_xyz_latched[ti] = xc->hold ? 1u : 0u;

    if (!xc->slew || xc->hold) {
        ul_xyz_cur[ti][0] = tx;
        ul_xyz_cur[ti][1] = ty;
        ul_xyz_cur[ti][2] = tz;
    } else {
        int32_t k = clamp(16384 / (1 + (int32_t)xc->slew / 2), 256, 16384);
        ul_xyz_cur[ti][0] += ((tx - ul_xyz_cur[ti][0]) * k) >> 15;
        ul_xyz_cur[ti][1] += ((ty - ul_xyz_cur[ti][1]) * k) >> 15;
        ul_xyz_cur[ti][2] += ((tz - ul_xyz_cur[ti][2]) * k) >> 15;
    }
}

static void ul_ain_consume_block(uint32_t n)
{
    uint32_t i, avail = ul_ain_w - ul_ain_r;
    if (avail > UL_AIN_LEN) {
        ul_ain_r = ul_ain_w - n;
        avail = n;
    }
    for (i = 0u; i < n; i++) {
        if (ul_ain_r != ul_ain_w) {
            /* Scale s16 audio-in cleanly into Felucca pre-level track range */
            ul_voc_ext_buf[i] = (int32_t)ul_ain_ring[ul_ain_r & (UL_AIN_LEN - 1u)] << 1;
            ul_ain_r++;
        } else {
            ul_voc_ext_buf[i] = 0;
        }
    }
    if (ul_voc_ext_active_frames > n)
        ul_voc_ext_active_frames -= n;
    else
        ul_voc_ext_active_frames = 0u;
}

static inline void ul_voc_clear_meters(uint32_t ti)
{
    uint32_t i;
    ul_voc_telem[ti] = 0;
    for (i = 0u; i < 20u; i++) {
        ul_voc_mod_bands[ti][i] = 0u;
        ul_voc_car_bands[ti][i] = 0u;
    }
}

static void ul_vocoder_track_process(uint32_t ti, int32_t *b, int32_t *d, uint32_t n)
{
    ti %= NTRK;
    const ul_voc_trk_t *vc = &ul_voc_cfg[ti];
    int32_t wet_buf[CTL], side_buf[CTL], file_buf[CTL];
    const int32_t *mod_ptr;
    int32_t mod_scaled[CTL], car_scaled[CTL];
    uint32_t i;
    int32_t pk = 0;
    static int32_t s_sib_lp[NTRK]; /* v5.24: >4 kHz unvoiced sibilant bypass state */
    static uint32_t s_int_ph[NTRK]; /* v5.24: quick internal saw carrier phase */

    ul_voc_bypassed[ti] = 0u;

    if (vc->src == VOC_OFF || !vc->mix || !n) {
        ul_voc_file_prev_gate[ti] = 0u;
        ul_voc_clear_meters(ti);
        return;
    }

    if (vc->src == VOC_FILE) {
        uint8_t gate_cnt = 0u;
        uint32_t max_age = 0u, k;
        int file_live;
        for (k = 0u; k < NVOICE; k++) {
            const voice_t *v = &trk[ti].v[k];
            if (v->active && v->gate) {
                gate_cnt++;
                if (v->age > max_age) max_age = v->age;
            }
        }
        if (gate_cnt > 0u && (!ul_voc_file_prev_gate[ti] || max_age != ul_voc_file_prev_age[ti])) {
            if (ul_voc_file.loaded && ul_voc_file.auto_trig) {
                ul_voc_file.pos = 0u;
                ul_voc_file.playing = 1u;
            }
        }
        ul_voc_file_prev_gate[ti] = gate_cnt;
        ul_voc_file_prev_age[ti] = max_age;

        file_live = (ul_voc_file.loaded && ul_voc_file.playing && ul_voc_file.len > 0u);
        if (!file_live) {
            ul_voc_bypassed[ti] = 1u;
            ul_voc_clear_meters(ti);
            return;
        }
        {
            int32_t dg = (int32_t)ul_voc_file.gain;
            for (i = 0u; i < n; i++) {
                if (ul_voc_file.pos >= ul_voc_file.len) {
                    if (ul_voc_file.loop) {
                        ul_voc_file.pos = 0u;
                    } else {
                        ul_voc_file.playing = 0u;
                        file_buf[i] = 0;
                        continue;
                    }
                }
                int32_t s = ((int32_t)ul_voc_file_buf[ul_voc_file.pos++] * dg) / 100;
                file_buf[i] = clamp(s, -32767, 32767) << 1;
            }
        }
        mod_ptr = file_buf;
    } else if (vc->src == VOC_EXT) {
        int ext_live = (ul_ain_w != ul_ain_r) || (ul_voc_ext_active_frames > 0u);
        if (!ext_live) {
            ul_voc_bypassed[ti] = 1u;
            ul_voc_clear_meters(ti);
            return;
        }
        mod_ptr = ul_voc_ext_buf;
    } else {
        uint32_t mti = (uint32_t)(vc->src - 1u) % NTRK;
        mod_ptr = ul_voc_trk_buf[mti];
    }

    /* v5.24: 1-tap quick internal saw carrier fallback if track carrier buffer is silent while modulating */
    int32_t car_energy = 0;
    for (i = 0u; i < n; i++) {
        int32_t a = b[i] < 0 ? -b[i] : b[i];
        if (a > car_energy) car_energy = a;
    }
    if (car_energy < 64 && (vc->flags & 2u)) {
        uint32_t note = trk[ti].v[0].note ? trk[ti].v[0].note : 48u;
        uint32_t inc = pitch_inc(note << 4);
        if (!inc) inc = 12700000u;
        for (i = 0u; i < n; i++) {
            s_int_ph[ti] += inc;
            b[i] = (int32_t)((s_int_ph[ti] >> 17) - 16384);
        }
    }

    int32_t mg = 64 + (int32_t)vc->mod_gain; /* 14..114 */
    float rel01 = (float)vc->release * 0.01f;
    float frm01 = clamp((int32_t)vc->formant + 50, 0, 100) * 0.01f;

    if (ul_w3_hooks.vocoder_f32) {
        float car_f[CTL], mod_f[CTL], wet_f[CTL], side_f[CTL];
        const float inv_q15 = 1.0f / 32768.0f;
        for (i = 0u; i < n; i++) {
            car_f[i] = (float)(b[i] >> 1) * inv_q15;
            mod_f[i] = (float)(((mod_ptr[i] >> 1) * mg) / 64) * inv_q15;
        }
        ul_w3_hooks.vocoder_f32(ti, car_f, mod_f, wet_f, side_f, n, rel01, frm01, 0.90f, 0.85f,
                                ul_voc_mod_bands[ti], ul_voc_car_bands[ti]);
        for (i = 0u; i < n; i++) {
            float wf = wet_f[i] * 32767.0f;
            float sf = side_f[i] * 32767.0f;
            wet_buf[i] = clamp((int32_t)wf, -32767, 32767);
            side_buf[i] = clamp((int32_t)sf, -32767, 32767);
        }
    } else {
        int32_t mpk = 0, cpk = 0;
        for (i = 0u; i < n; i++) {
            int32_t cs = b[i] >> 1;
            int32_t ms = (mod_ptr[i] >> 1) * mg / 64;
            int32_t ac = cs < 0 ? -cs : cs;
            int32_t am = ms < 0 ? -ms : ms;
            if (ac > cpk) cpk = ac;
            if (am > mpk) mpk = am;
            car_scaled[i] = clamp(cs, -32767, 32767);
            mod_scaled[i] = clamp(ms, -32767, 32767);
        }
        mi_wrp_vocoder(ti, car_scaled, mod_scaled, wet_buf, side_buf, n, rel01, frm01, 0.90f, 0.85f);
        {
            uint8_t mv = (uint8_t)clamp((mpk * 127) / 32767, 0, 127);
            uint8_t cv = (uint8_t)clamp((cpk * 127) / 32767, 0, 127);
            for (i = 0u; i < 20u; i++) {
                ul_voc_mod_bands[ti][i] = mv;
                ul_voc_car_bands[ti][i] = cv;
            }
        }
    }

    int32_t mix_q15 = ((int32_t)vc->mix * 32767) / 100;
    int32_t sib_lp = s_sib_lp[ti];
    for (i = 0u; i < n; i++) {
        /* v5.24: HPF unvoiced sibilant bypass (>4 kHz fricatives mixed gently for crisp consonants) */
        int32_t ms = (mod_ptr[i] >> 1) * mg / 64;
        sib_lp += ((ms - sib_lp) * 10200) >> 15;
        int32_t sib_hp = (ms - sib_lp) >> 2;
        int32_t w = (wet_buf[i] << 1) + sib_hp;
        int32_t aw = wet_buf[i] < 0 ? -wet_buf[i] : wet_buf[i];
        if (aw > pk) pk = aw;
        if (vc->mix >= 100u) {
            b[i] = w;
            if (d) d[i] = side_buf[i] << 1;
        } else {
            b[i] += mulq15(w - b[i], mix_q15);
            if (d) d[i] += mulq15((side_buf[i] << 1) - d[i], mix_q15);
        }
    }
    s_sib_lp[ti] = sib_lp;
    ul_voc_telem[ti] = (int16_t)clamp(pk, 0, 32767);
}

static void ul_voc_track_hook(uint32_t ti, int32_t *b, int32_t *d, uint32_t n)
{
    uint32_t i;
    ti %= NTRK;
    for (i = 0u; i < n; i++)
        ul_voc_trk_buf[ti][i] = b[i];
    ul_vocoder_track_process(ti, b, d, n);
}

static int ul_voc_mod_muted(uint32_t ti)
{
    uint32_t k_v;
    ti %= NTRK;
    for (k_v = 0u; k_v < NTRK; k_v++)
        if (ul_voc_cfg[k_v].src == (uint8_t)(ti + 1u) && (ul_voc_cfg[k_v].flags & VOC_F_MUTE_MOD) && ul_voc_cfg[k_v].mix)
            return 1;
    return 0;
}

static void ul_voc_clear_buf(uint32_t ti, uint32_t n)
{
    uint32_t i;
    ti %= NTRK;
    for (i = 0u; i < n; i++)
        ul_voc_trk_buf[ti][i] = 0;
    ul_voc_file_prev_gate[ti] = 0u;
    ul_voc_clear_meters(ti);
}

#endif /* UNLEASHED_UL_PERF5_C */
