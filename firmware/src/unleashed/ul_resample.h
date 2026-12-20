/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 * v5.26 Internal Resampling / Audio Looper (2-8 bars master -> SLICE #13 / GRNSM #50)
 * Taps ul_f32_out_l/r strictly BEFORE metronome click_render(). Zero heap, lock-free RT capture. */
#ifndef UNLEASHED_UL_RESAMPLE_H
#define UNLEASHED_UL_RESAMPLE_H

enum {
    UL_RSMP_IDLE  = 0,
    UL_RSMP_ARMED = 1,
    UL_RSMP_REC   = 2,
    UL_RSMP_DONE  = 3
};

enum {
    UL_RSMP_DEST_SLICE = 0,
    UL_RSMP_DEST_GRNSM = 1
};

typedef struct {
    volatile uint8_t state;      /* UL_RSMP_* */
    uint8_t  bars;               /* 2..8 (default 4) */
    uint8_t  slot;               /* 0..3 -> RAM1..RAM4 / USR1..USR4 */
    uint8_t  dest;               /* 0=SLICE #13, 1=GRNSM #50 */
    uint8_t  decim;              /* 0=44.1 kHz, 1=2:1 22.05 kHz auto-decimate */
    uint8_t  decim_tog;
    uint8_t  prev_step;
    uint8_t  commit_pending;
    uint32_t wr_pos;
    uint32_t target_smp;
    float    prev_s;
    float    peak_f;
} ul_resamp_t;

static ul_resamp_t ul_resamp __attribute__((section(".pool")));

static inline uint32_t ul_resamp_compute_target(uint32_t bars, uint32_t bpm)
{
    if (bars < 1u) bars = 2u;
    if (bars > 8u) bars = 8u;
    if (bpm < 30u) bpm = 30u;
    if (bpm > 300u) bpm = 300u;
    /* 4 beats/bar * (60 / bpm) * FS */
    return (uint32_t)(((uint64_t)bars * 4ull * 60ull * (uint64_t)FS) / (uint64_t)bpm);
}

static inline void ul_resamp_cancel(void)
{
    ul_resamp.state = UL_RSMP_IDLE;
    ul_resamp.commit_pending = 0u;
    ul_resamp.wr_pos = 0u;
    ul_resamp.peak_f = 0.0f;
}

static inline void ul_resamp_arm(uint32_t bars, uint32_t slot, uint32_t dest, uint32_t bpm, int seq_playing, uint32_t cur_step)
{
    uint32_t b = bars < 2u ? 2u : (bars > 8u ? 8u : bars);
    uint32_t tgt = ul_resamp_compute_target(b, bpm);
    ul_resamp.bars = (uint8_t)b;
    ul_resamp.slot = (uint8_t)(slot % UL_USR_SMP_SLOTS);
    ul_resamp.dest = (uint8_t)(dest ? UL_RSMP_DEST_GRNSM : UL_RSMP_DEST_SLICE);
    ul_resamp.decim = (tgt > UL_USR_SMP_MAX) ? 1u : 0u;
    ul_resamp.target_smp = ul_resamp.decim ? (tgt >> 1) : tgt;
    if (ul_resamp.target_smp > UL_USR_SMP_MAX)
        ul_resamp.target_smp = UL_USR_SMP_MAX;
    if (ul_resamp.target_smp < 256u)
        ul_resamp.target_smp = 256u;
    ul_resamp.decim_tog = 0u;
    ul_resamp.wr_pos = 0u;
    ul_resamp.prev_s = 0.0f;
    ul_resamp.peak_f = 0.0f;
    ul_resamp.prev_step = (uint8_t)(cur_step & 0xFFu);
    ul_resamp.commit_pending = 0u;
    ul_resamp.state = seq_playing ? UL_RSMP_ARMED : UL_RSMP_REC;
}

static inline void ul_resamp_finish_meta(void)
{
    uint32_t s = ul_resamp.slot % UL_USR_SMP_SLOTS;
    uint32_t len = ul_resamp.wr_pos;
    if (len < 32u) {
        ul_resamp.state = UL_RSMP_IDLE;
        return;
    }
    uint32_t sr = ul_resamp.decim ? ((uint32_t)FS >> 1) : (uint32_t)FS;
    ul_usr_meta[s].len = len;
    ul_usr_meta[s].loop_s = 0u;
    ul_usr_meta[s].loop_e = len - 1u;
    ul_usr_meta[s].sr_hz = sr;
    ul_usr_meta[s].rate_q16 = (uint32_t)(((uint64_t)sr << 16) / (uint64_t)FS);
    ul_usr_meta[s].root16 = 60 * 16;
    ul_usr_meta[s].loop_on = 1u;
    ul_usr_meta[s].loaded = 1u;
    ul_usr_meta[s].name[0] = 'R'; ul_usr_meta[s].name[1] = 'E'; ul_usr_meta[s].name[2] = 'S';
    ul_usr_meta[s].name[3] = 'A'; ul_usr_meta[s].name[4] = 'M'; ul_usr_meta[s].name[5] = 'P';
    ul_usr_meta[s].name[6] = ' '; ul_usr_meta[s].name[7] = (char)('1' + s);
    ul_usr_meta[s].name[8] = 0;
    ul_resamp.state = UL_RSMP_DONE;
    ul_resamp.commit_pending = 1u;
}

static inline void ul_resamp_tap_f32(const float *fl, const float *fr, uint32_t n, uint32_t cur_step, int seq_playing)
{
    uint32_t st = ul_resamp.state;
    if (st != UL_RSMP_ARMED && st != UL_RSMP_REC)
        return;
    if (st == UL_RSMP_ARMED) {
        uint8_t cs = (uint8_t)(cur_step & 0xFFu);
        /* Trigger on bar wrap (step -> 0) or immediately if transport stopped */
        if (!seq_playing || (cs == 0u && ul_resamp.prev_step != 0u)) {
            ul_resamp.state = UL_RSMP_REC;
            ul_resamp.wr_pos = 0u;
            st = UL_RSMP_REC;
        }
        ul_resamp.prev_step = cs;
        if (st != UL_RSMP_REC)
            return;
    }
    uint32_t s = ul_resamp.slot % UL_USR_SMP_SLOTS;
    int16_t *dst = ul_usr_pcm[s];
    uint32_t tgt = ul_resamp.target_smp;
    uint32_t wr = ul_resamp.wr_pos;
    float pk = ul_resamp.peak_f;
    uint32_t i;
    for (i = 0u; i < n && wr < tgt; i++) {
        float m = 0.5f * (fl[i] + fr[i]);
        if (!(m >= -1.0f && m <= 1.0f))
            m = (m > 1.0f) ? 1.0f : (m < -1.0f ? -1.0f : 0.0f);
        float am = m < 0.0f ? -m : m;
        if (am > pk) pk = am;
        if (ul_resamp.decim) {
            if (ul_resamp.decim_tog) {
                float avg = 0.5f * (ul_resamp.prev_s + m);
                dst[wr++] = (int16_t)(avg * 32767.0f);
                ul_resamp.decim_tog = 0u;
            } else {
                ul_resamp.prev_s = m;
                ul_resamp.decim_tog = 1u;
            }
        } else {
            dst[wr++] = (int16_t)(m * 32767.0f);
        }
    }
    ul_resamp.wr_pos = wr;
    ul_resamp.peak_f = pk;
    if (wr >= tgt)
        ul_resamp_finish_meta();
}

static inline uint32_t ul_resamp_pct(void)
{
    if (ul_resamp.state == UL_RSMP_DONE) return 100u;
    if (ul_resamp.state != UL_RSMP_REC || ul_resamp.target_smp == 0u) return 0u;
    uint32_t p = (uint32_t)(((uint64_t)ul_resamp.wr_pos * 100ull) / ul_resamp.target_smp);
    return p > 100u ? 100u : p;
}

#endif /* UNLEASHED_UL_RESAMPLE_H */
