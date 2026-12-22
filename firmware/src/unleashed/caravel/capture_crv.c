/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 bonszaimusic (Caravel), Felucca Unleashed Contributors
 *
 * Retrospective MIDI CAPTURE Looper (SEQ > CAPTURE + ED_CRV ops 8..9):
 *   - Continuously records raw note-on/note-off events into a 128-event RAM ring per track
 *     while transport is running (1/4096-bar timing resolution).
 *   - REC captures the last 1/2/4/8/16/32 bars into an independent loop per track
 *     (calling REC again overdubs new events since the last take).
 *   - Non-destructive QUANT (OFF, 1/16, 1/8, 1/4, 1/2, 1/1) snaps playback timestamps
 *     without modifying the captured original loop.
 *   - Clean release of all cap_held[] notes on PAUSE, WIPE, or transport STOP. */
#ifndef UNLEASHED_CARAVEL_CAPTURE_H
#define UNLEASHED_CARAVEL_CAPTURE_H

#define CAP_N 128u
#define CAP_BAR_U 4096u

static const uint8_t CAP_BARS[6] = {1u, 2u, 4u, 8u, 16u, 32u};
static const uint16_t CAP_QGRID[6] = {0u, 256u, 512u, 1024u, 2048u, 4096u};
static const char *const N_CAP_Q[6] = {"OFF", "1/16", "1/8", "1/4", "1/2", "1/1"};
static const char *const N_CAP_ST[3] = {"EMPTY", "PLAY", "PAUSE"};

typedef struct {
    uint32_t t;     /* monotonic tick in 1/4096-bar units (ring) or phase in [0..len_u) (loop) */
    uint8_t note;   /* 0..127 */
    uint8_t vel;    /* 1..127 = note-on, 0 = note-off */
} cap_ev_t;

static struct {
    cap_ev_t ring[NTRK][CAP_N];
    cap_ev_t loop[NTRK][CAP_N];
    cap_ev_t qloop[NTRK][CAP_N];
    uint16_t rn[NTRK], rh[NTRK];       /* ring count, next write head */
    uint16_t ln[NTRK];                 /* loop event count */
    uint8_t len_idx[NTRK];             /* 0..5 -> CAP_BARS[] */
    uint8_t quant[NTRK];               /* 0..5 -> CAP_QGRID[] */
    uint8_t state[NTRK];               /* 0=EMPTY, 1=PLAY, 2=PAUSE */
    uint32_t len_u[NTRK];              /* loop length in 1/4096-bar units */
    uint32_t origin_u[NTRK];           /* clock_u when loop phase == 0 */
    uint32_t last_take_u[NTRK];        /* clock_u of last take/overdub */
    uint32_t last_ph[NTRK];            /* previous block's loop phase */
    uint32_t held[NTRK][4];            /* currently sounding loop notes */
    uint32_t clock_u;                  /* monotonic transport clock in 1/4096-bar units */
    uint64_t frac_acc;                 /* fractional sample accumulator for exact BPM sync */
    uint8_t replay;                    /* 1 while replaying loop events (never re-records itself) */
    uint8_t inited;
    /* v5.28: ELASTIC SYNC (auto bar-tempo stretch) & LOOP VARY (probabilistic velocity/oct drift) */
    uint8_t elastic_sync[NTRK];        /* 0 = raw clock, 1 = elastic BPM-locked bar ratio */
    uint8_t loop_vary[NTRK];           /* 0..100 % probability of subtle velocity/oct variation */
    uint16_t rec_bpm[NTRK];            /* BPM at capture time for elastic display/ratio */
    uint32_t vary_rng[NTRK];           /* deterministic per-track xorshift32 */
    uint8_t  out_note[NTRK][128];      /* v5.35: exact emitted note for loop_vary Note-Off matching */
} cap;

static void cap_ensure_defaults(void)
{
    if (!cap.inited) {
        uint32_t i;
        memset(&cap, 0, sizeof cap);
        for (i = 0; i < NTRK; i++)
            cap.len_idx[i] = 1u; /* default 2 bars */
        cap.inited = 1u;
    }
}

static void cap_release_held(uint32_t ti)
{
    uint32_t w, b;
    if (ti >= NTRK)
        return;
    cap.replay = 1u;
    for (w = 0; w < 4u; w++) {
        uint32_t m = cap.held[ti][w];
        if (!m)
            continue;
        cap.held[ti][w] = 0;
        for (b = 0; b < 32u; b++) {
            if ((m >> b) & 1u)
                trk_note_off(&trk[ti], (w << 5) | b);
        }
    }
    cap.replay = 0u;
}

static void cap_sort_evs(cap_ev_t *a, uint32_t n)
{
    uint32_t i, j;
    for (i = 1u; i < n; i++) {
        cap_ev_t key = a[i];
        j = i;
        while (j > 0u && (a[j - 1u].t > key.t || (a[j - 1u].t == key.t && a[j - 1u].vel > key.vel))) {
            a[j] = a[j - 1u];
            j--;
        }
        a[j] = key;
    }
}

static void cap_rebuild_quant(uint32_t ti)
{
    uint32_t i, n = cap.ln[ti], q = cap.quant[ti], len = cap.len_u[ti];
    uint16_t grid;
    if (!n || !len)
        return;
    memcpy(cap.qloop[ti], cap.loop[ti], n * sizeof(cap_ev_t));
    if (!q || q >= 6u)
        return;
    grid = CAP_QGRID[q];
    for (i = 0; i < n; i++) {
        if (cap.qloop[ti][i].vel > 0u) {
            uint32_t orig = cap.qloop[ti][i].t;
            uint32_t snapped = ((orig + (uint32_t)(grid >> 1)) / grid) * grid;
            int32_t shift;
            uint32_t j;
            if (snapped >= len)
                snapped = 0u;
            shift = (int32_t)snapped - (int32_t)orig;
            cap.qloop[ti][i].t = snapped;
            /* Shift matching note-off by the same delta to preserve note duration */
            for (j = i + 1u; j < n; j++) {
                if (cap.qloop[ti][j].vel == 0u && cap.qloop[ti][j].note == cap.qloop[ti][i].note) {
                    int32_t nt = (int32_t)cap.qloop[ti][j].t + shift;
                    while (nt < 0) nt += (int32_t)len;
                    while ((uint32_t)nt >= len) nt -= (int32_t)len;
                    cap.qloop[ti][j].t = (uint32_t)nt;
                    break;
                }
            }
        }
    }
    cap_sort_evs(cap.qloop[ti], n);
}

static void cap_record_event(uint32_t ti, uint32_t note, uint32_t vel)
{
    uint32_t h;
    cap_ensure_defaults();
    if (cap.replay || !song.playing || ti >= NTRK)
        return;
    h = cap.rh[ti];
    cap.ring[ti][h].t = cap.clock_u;
    cap.ring[ti][h].note = (uint8_t)(note & 127u);
    cap.ring[ti][h].vel = (uint8_t)(vel > 127u ? 127u : vel);
    cap.rh[ti] = (uint16_t)((h + 1u) % CAP_N);
    if (cap.rn[ti] < CAP_N)
        cap.rn[ti]++;
}

static uint32_t cap_rec(uint32_t ti)
{
    uint32_t now, win, start_u, count, i, oldest, n_out;
    uint8_t open[128];
    cap_ensure_defaults();
    if (ti >= NTRK)
        return 0u;

    now = cap.clock_u;
    if (cap.state[ti] == 0u) {
        /* Fresh retrospective capture of last CAP_BARS[len_idx] bars */
        win = (uint32_t)CAP_BARS[cap.len_idx[ti] % 6u] * CAP_BAR_U;
        start_u = now > win ? now - win : 0u;
        cap.len_u[ti] = win;
        cap.origin_u[ti] = start_u;
        n_out = 0u;
    } else {
        /* Overdub new events since last_take_u into existing loop */
        win = cap.len_u[ti] ? cap.len_u[ti] : CAP_BAR_U;
        start_u = cap.last_take_u[ti];
        n_out = cap.ln[ti];
    }

    memset(open, 0, sizeof open);
    count = cap.rn[ti];
    oldest = (cap.rh[ti] + CAP_N - count) % CAP_N;
    for (i = 0; i < count && n_out < CAP_N - 1u; i++) {
        const cap_ev_t *ev = &cap.ring[ti][(oldest + i) % CAP_N];
        if (ev->t < start_u || ev->t > now)
            continue;
        {
            uint32_t ph = (ev->t - cap.origin_u[ti]) % win;
            if (ev->vel > 0u) {
                open[ev->note] = 1u;
                cap.loop[ti][n_out].t = ph;
                cap.loop[ti][n_out].note = ev->note;
                cap.loop[ti][n_out].vel = ev->vel;
                n_out++;
            } else if (open[ev->note] || cap.state[ti] != 0u) {
                open[ev->note] = 0u;
                cap.loop[ti][n_out].t = ph;
                cap.loop[ti][n_out].note = ev->note;
                cap.loop[ti][n_out].vel = 0u;
                n_out++;
            }
        }
    }
    /* Close any note-ons that were still held when REC was pressed */
    for (i = 0; i < 128u && n_out < CAP_N; i++) {
        if (open[i]) {
            cap.loop[ti][n_out].t = (now - cap.origin_u[ti]) % win;
            cap.loop[ti][n_out].note = (uint8_t)i;
            cap.loop[ti][n_out].vel = 0u;
            n_out++;
        }
    }
    if (!n_out)
        return 0u;

    cap_sort_evs(cap.loop[ti], n_out);
    cap.ln[ti] = (uint16_t)n_out;
    cap.last_take_u[ti] = now;
    cap.last_ph[ti] = (now - cap.origin_u[ti]) % win;
    cap.rec_bpm[ti] = (uint16_t)clamp(song.g[G_BPM], 40, 240);
    if (!cap.vary_rng[ti]) cap.vary_rng[ti] = 0x9E3779B9u ^ (ti * 0x85EBCA6Bu + 17u);
    cap.state[ti] = 1u; /* PLAY */
    cap_rebuild_quant(ti);
    return n_out;
}

static void cap_toggle(uint32_t ti)
{
    cap_ensure_defaults();
    if (ti >= NTRK || cap.state[ti] == 0u)
        return;
    if (cap.state[ti] == 1u) {
        cap_release_held(ti);
        cap.state[ti] = 2u; /* PAUSE */
    } else {
        cap.last_ph[ti] = cap.len_u[ti] ? (cap.clock_u - cap.origin_u[ti]) % cap.len_u[ti] : 0u;
        cap.state[ti] = 1u; /* PLAY */
    }
}

static void cap_wipe(uint32_t ti)
{
    cap_ensure_defaults();
    if (ti >= NTRK)
        return;
    cap_release_held(ti);
    cap.ln[ti] = 0;
    cap.state[ti] = 0;
}

static void cap_set_quant(uint32_t ti, uint32_t q)
{
    cap_ensure_defaults();
    if (ti >= NTRK)
        return;
    cap.quant[ti] = (uint8_t)(q < 6u ? q : 5u);
    if (cap.ln[ti])
        cap_rebuild_quant(ti);
}

static void cap_set_elastic(uint32_t ti, uint32_t en)
{
    cap_ensure_defaults();
    if (ti >= NTRK)
        return;
    cap.elastic_sync[ti] = (uint8_t)(en ? 1u : 0u);
    if (en && cap.len_u[ti]) {
        /* Snap loop length cleanly to nearest integer bar (1..32 bars) for elastic sync */
        uint32_t bars = (cap.len_u[ti] + (CAP_BAR_U >> 1)) / CAP_BAR_U;
        if (bars < 1u) bars = 1u;
        if (bars > 32u) bars = 32u;
        cap.len_u[ti] = bars * CAP_BAR_U;
    }
}

static void cap_set_vary(uint32_t ti, uint32_t pct)
{
    cap_ensure_defaults();
    if (ti >= NTRK)
        return;
    cap.loop_vary[ti] = (uint8_t)(pct > 100u ? 100u : pct);
    if (!cap.vary_rng[ti]) cap.vary_rng[ti] = 0x9E3779B9u ^ (ti * 0x85EBCA6Bu + 17u);
}

static uint32_t cap_vary_next(uint32_t ti)
{
    uint32_t x = cap.vary_rng[ti] ? cap.vary_rng[ti] : (0x9E3779B9u ^ (ti + 1u));
    x ^= x << 13; x ^= x >> 17; x ^= x << 5;
    cap.vary_rng[ti] = x;
    return x;
}

static void cap_on_start(void)
{
    uint32_t ti;
    cap_ensure_defaults();
    for (ti = 0; ti < NTRK; ti++) {
        if (cap.state[ti] == 1u && cap.len_u[ti]) {
            cap.origin_u[ti] = cap.clock_u;
            cap.last_ph[ti] = cap.len_u[ti] - 1u;
        }
    }
}

static void cap_stop_all(void)
{
    uint32_t ti;
    cap_ensure_defaults();
    for (ti = 0; ti < NTRK; ti++)
        cap_release_held(ti);
}

static void cap_fire_ev(uint32_t ti, const cap_ev_t *ev)
{
    uint32_t note = ev->note & 127u;
    uint32_t vel = ev->vel;
    if (vel > 0u && cap.loop_vary[ti] > 0u) {
        uint32_t r = cap_vary_next(ti);
        if ((r % 100u) < cap.loop_vary[ti]) {
            int32_t dv = ((int32_t)((r >> 8) & 31u) - 16) * (int32_t)cap.loop_vary[ti] / 100;
            vel = (uint32_t)clamp((int32_t)vel + dv, 18, 127);
            if (((r >> 16) & 15u) == 0u && note + 12u <= 108u) {
                /* Subtle octave shimmer variation on ~6% of varied hits */
                note += 12u;
            }
        }
    }
    uint32_t w = note >> 5, bit = 1u << (note & 31u);
    cap.replay = 1u;
    if (vel > 0u) {
        cap.out_note[ti][ev->note & 127u] = (uint8_t)(note + 1u);
        cap.held[ti][w] |= bit;
        trk_note_on(&trk[ti], note, vel);
    } else {
        uint8_t mapped = cap.out_note[ti][ev->note & 127u];
        uint32_t off_n = mapped ? (uint32_t)(mapped - 1u) : (ev->note & 127u);
        cap.out_note[ti][ev->note & 127u] = 0u;
        cap.held[ti][off_n >> 5] &= ~(1u << (off_n & 31u));
        cap.held[ti][w] &= ~bit;
        trk_note_off(&trk[ti], off_n);
        if (off_n != (ev->note & 127u))
            trk_note_off(&trk[ti], ev->note & 127u);
    }
    cap.replay = 0u;
}

static void cap_tick(uint32_t n)
{
    uint32_t bar_s, du, ti;
    cap_ensure_defaults();
    if (!song.playing || !n)
        return;

    bar_s = beat_samples() * 4u;
    if (!bar_s)
        bar_s = 88200u;
    cap.frac_acc += (uint64_t)n * (uint64_t)CAP_BAR_U;
    du = (uint32_t)(cap.frac_acc / bar_s);
    cap.frac_acc %= bar_s;
    if (!du)
        return;
    cap.clock_u += du;

    for (ti = 0; ti < NTRK; ti++) {
        uint32_t len, prev, cur, i, ne;
        const cap_ev_t *evs;
        if (cap.state[ti] != 1u || !cap.ln[ti] || !cap.len_u[ti])
            continue;
        len = cap.len_u[ti];
        prev = cap.last_ph[ti];
        cur = (cap.clock_u - cap.origin_u[ti]) % len;
        ne = cap.ln[ti];
        evs = cap.quant[ti] ? cap.qloop[ti] : cap.loop[ti];
        for (i = 0; i < ne; i++) {
            uint32_t et = evs[i].t;
            int due = (cur >= prev) ? (et > prev && et <= cur) : (et > prev || et <= cur);
            if (due)
                cap_fire_ev(ti, &evs[i]);
        }
        cap.last_ph[ti] = cur;
    }
}

#endif /* UNLEASHED_CARAVEL_CAPTURE_H */
