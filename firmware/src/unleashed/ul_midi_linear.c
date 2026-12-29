/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * Linear MIDI Track Engine (Core C Step 3 / T3-C).
 * Unlimited-length SMF Type 0 / Type 1 parser, sample-accurate Tempo/TimeSig
 * map traversal, 16-source router (T1..T8 / GM BUS / OFF), active-note &
 * CC64 sustain tracker, EXTRACT A-B -> STEP quantizer, and ED_CRV op 92.
 */
#ifndef UNLEASHED_UL_MIDI_LINEAR_C
#define UNLEASHED_UL_MIDI_LINEAR_C

#include "ul_midi_linear.h"

#if !defined(__PI32V2__)
#include <stdlib.h>
#include <string.h>
#endif

#define UL_LMID_MAX_FILE_BYTES (16u * 1024u * 1024u)
#define UL_LMID_DEFAULT_TEMPO  500000u /* 120 BPM */
#define UL_LMID_MIN_TEMPO      50000u  /* 1200 BPM */
#define UL_LMID_MAX_TEMPO      5000000u /* 12 BPM */

/* ------------------------ Reused SMF / Host Helpers ---------------------- */

#ifdef UNLEASHED_UL_MIDI_FILE_C
#define lmid_be16(p)              smf_be16(p)
#define lmid_be32(p)              smf_be32(p)
#define lmid_read_vlq(b, e, p, o) smf_read_vlq((b), (e), (p), (o))
#define lmid_ci_contains(h, n)    smf_ci_contains((h), (n))
#else
static inline uint16_t lmid_be16(const uint8_t *p)
{
    return (uint16_t)(((uint16_t)p[0] << 8) | (uint16_t)p[1]);
}

static inline uint32_t lmid_be32(const uint8_t *p)
{
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | (uint32_t)p[3];
}

static int lmid_read_vlq(const uint8_t *buf, uint32_t end, uint32_t *pos, uint32_t *out)
{
    uint32_t v = 0u, i;
    for (i = 0u; i < 4u; i++) {
        uint8_t b;
        if (*pos >= end)
            return 0;
        b = buf[(*pos)++];
        v = (v << 7) | (uint32_t)(b & 0x7Fu);
        if (!(b & 0x80u)) {
            *out = v;
            return 1;
        }
    }
    return 0;
}

static int lmid_ci_contains(const char *hay, const char *needle)
{
    uint32_t i, j;
    if (!hay || !needle || !needle[0]) return 0;
    for (i = 0u; hay[i]; i++) {
        for (j = 0u; needle[j]; j++) {
            char a = hay[i + j], b = needle[j];
            if (!a) break;
            if (a >= 'a' && a <= 'z') a = (char)(a - 32);
            if (b >= 'a' && b <= 'z') b = (char)(b - 32);
            if (a != b) break;
        }
        if (!needle[j]) return 1;
    }
    return 0;
}
#endif /* UNLEASHED_UL_MIDI_FILE_C */

static inline uint32_t lmid_ntrk_avail(void)
{
#ifdef NTRK
    return (uint32_t)NTRK;
#else
    return UL_LMID_MAX_TRK;
#endif
}

static void lmid_str_cpy(char *dst, const char *src, uint32_t max_len)
{
    uint32_t i = 0u;
    if (!dst || max_len == 0u) return;
    if (src) {
        while (src[i] && i + 1u < max_len) {
            dst[i] = src[i];
            i++;
        }
    }
    dst[i] = '\0';
}

static uint32_t lmid_drum_lane(uint8_t note)
{
#ifdef DV_KICK
    return drum_lane(note) & (NLANE - 1u);
#else
    /* Standard GM Drum -> 8-lane mapping (0:Kick 1:Snare 2:CHH 3:OHH 4:Clap 5:Tom 6:Perc 7:Cym) */
    switch (note) {
    case 35u: case 36u: return 0u;
    case 38u: case 40u: return 1u;
    case 42u: case 44u: return 2u;
    case 46u: return 3u;
    case 39u: return 4u;
    case 37u: case 41u: case 43u: case 45u: case 47u: case 48u: case 50u: return 5u;
    case 49u: case 51u: case 52u: case 53u: case 55u: case 57u: case 59u: return 7u;
    default: return 6u;
    }
#endif
}

/* ------------------------ Heap Allocation Helpers ------------------------ */

static void *lmid_malloc(size_t sz)
{
#if !defined(__PI32V2__)
    return sz ? malloc(sz) : NULL;
#else
    (void)sz;
    return NULL;
#endif
}

static void *lmid_calloc(size_t n, size_t sz)
{
#if !defined(__PI32V2__)
    return (n && sz) ? calloc(n, sz) : NULL;
#else
    (void)n; (void)sz;
    return NULL;
#endif
}

static void *lmid_realloc(void *p, size_t sz)
{
#if !defined(__PI32V2__)
    return realloc(p, sz);
#else
    (void)p; (void)sz;
    return NULL;
#endif
}

static void lmid_free(void *p)
{
#if !defined(__PI32V2__)
    free(p);
#else
    (void)p;
#endif
}

static int lmid_grow_array(void **ptr, uint32_t *cap, uint32_t needed, size_t elem_sz, uint32_t init_cap)
{
    uint32_t new_cap;
    void *new_ptr;
    if (needed <= *cap)
        return 0;
    new_cap = (*cap == 0u) ? init_cap : *cap;
    while (new_cap < needed) {
        if (new_cap > 0x7FFFFFFFu / 2u) {
            new_cap = needed;
            break;
        }
        new_cap *= 2u;
    }
    if ((size_t)new_cap > ((size_t)-1) / elem_sz)
        return -1;
    new_ptr = lmid_realloc(*ptr, (size_t)new_cap * elem_sz);
    if (!new_ptr)
        return -1;
    *ptr = new_ptr;
    *cap = new_cap;
    return 0;
}

/* ------------------------ Engine Runtime State --------------------------- */

typedef struct {
    uint8_t note_cnt[128];
    uint8_t sustain_held;
    uint8_t active_dst_mode;
    uint8_t active_dst_idx;
    uint8_t active_ch;
    int8_t  active_transpose;
} ul_lmid_src_rt_t;

typedef struct {
    uint8_t               initialized;
    uint8_t               loaded;
    uint8_t               state;         /* ul_lmid_transport_t */
    uint8_t               format;
    uint8_t               num_sources;
    uint8_t               smpte_mode;
    uint8_t               loop_enabled;
    uint8_t               oom;
    uint16_t              ppqn;
    uint16_t              raw_tracks;
    double                smpte_tps;

    ul_lmid_ev_t         *events;
    uint32_t              ev_count;
    uint32_t              ev_cap;

    ul_lmid_tempo_pt_t   *tempo_map;
    uint32_t              tempo_count;
    uint32_t              tempo_cap;

    ul_lmid_timesig_pt_t *ts_map;
    uint32_t              ts_count;
    uint32_t              ts_cap;

    ul_lmid_source_t      sources[UL_LMID_MAX_SOURCES];
    ul_lmid_src_rt_t      src_rt[UL_LMID_MAX_SOURCES];
    uint8_t               src_act_ttl[UL_LMID_MAX_SOURCES]; /* v5.41: per-source NOTE_ON activity LED decay */

    uint32_t              total_ticks;
    uint32_t              total_bars;
    double                cur_tick_f;
    uint32_t              ev_cursor;

    uint32_t              loop_start_bar;
    uint32_t              loop_end_bar;
    uint32_t              loop_start_tick;
    uint32_t              loop_end_tick;

    /* Chunked dynamic upload staging buffer */
    uint8_t              *upload_buf;
    uint32_t              upload_len;
    uint32_t              upload_cap;
    uint32_t              upload_seq;

    /* Sink & step-apply callbacks */
    ul_lmid_sink_t        cached_sink;
    uint8_t               has_cached_sink;
    ul_lmid_step_apply_fn step_apply_cb;
} ul_lmid_state_t;

static ul_lmid_state_t ul_lmid;

/* ------------------------ Tempo & Time-Signature Helpers ----------------- */

static uint32_t lmid_ts_bar_ticks(uint16_t ppqn, uint8_t num, uint8_t den)
{
    uint32_t q = ppqn ? (uint32_t)ppqn : UL_LMID_PPQN_DEFAULT;
    uint32_t d = den ? (uint32_t)den : 4u;
    uint32_t n = num ? (uint32_t)num : 4u;
    uint32_t beat_ticks = (4u * q) / d;
    if (beat_ticks == 0u) beat_ticks = 1u;
    return n * beat_ticks;
}

static uint32_t lmid_find_tempo_idx(uint32_t tick)
{
    uint32_t lo = 0u, hi, ans = 0u;
    if (ul_lmid.tempo_count == 0u)
        return 0u;
    hi = ul_lmid.tempo_count;
    while (lo < hi) {
        uint32_t mid = lo + (hi - lo) / 2u;
        if (ul_lmid.tempo_map[mid].tick <= tick) {
            ans = mid;
            lo = mid + 1u;
        } else {
            hi = mid;
        }
    }
    return ans;
}

static uint32_t lmid_find_ts_idx(uint32_t tick)
{
    uint32_t lo = 0u, hi, ans = 0u;
    if (ul_lmid.ts_count == 0u)
        return 0u;
    hi = ul_lmid.ts_count;
    while (lo < hi) {
        uint32_t mid = lo + (hi - lo) / 2u;
        if (ul_lmid.ts_map[mid].tick <= tick) {
            ans = mid;
            lo = mid + 1u;
        } else {
            hi = mid;
        }
    }
    return ans;
}

static uint32_t lmid_bar_to_tick(uint32_t bar)
{
    uint32_t i, best = 0u;
    const ul_lmid_timesig_pt_t *pt;
    uint32_t bar_ticks;
    if (!ul_lmid.loaded || ul_lmid.ts_count == 0u) {
        return bar * lmid_ts_bar_ticks(UL_LMID_PPQN_DEFAULT, 4u, 4u);
    }
    for (i = 0u; i < ul_lmid.ts_count; i++) {
        if (ul_lmid.ts_map[i].start_bar <= bar)
            best = i;
        else
            break;
    }
    pt = &ul_lmid.ts_map[best];
    bar_ticks = lmid_ts_bar_ticks(ul_lmid.ppqn, pt->num, pt->den);
    return pt->tick + (bar - pt->start_bar) * bar_ticks;
}

static void lmid_tick_to_bar_beat(uint32_t tick, uint32_t *out_bar, uint32_t *out_beat,
                                  uint8_t *out_num, uint8_t *out_den)
{
    uint32_t idx = lmid_find_ts_idx(tick);
    uint8_t num = 4u, den = 4u;
    uint32_t start_tick = 0u, start_bar = 0u;
    uint32_t bar_ticks, beat_ticks, rem_ticks;

    if (ul_lmid.ts_count > 0u) {
        const ul_lmid_timesig_pt_t *pt = &ul_lmid.ts_map[idx];
        num = pt->num;
        den = pt->den;
        start_tick = pt->tick;
        start_bar = pt->start_bar;
    }
    bar_ticks = lmid_ts_bar_ticks(ul_lmid.ppqn, num, den);
    beat_ticks = bar_ticks / (num ? (uint32_t)num : 4u);
    if (beat_ticks == 0u) beat_ticks = 1u;
    rem_ticks = (tick >= start_tick) ? (tick - start_tick) : 0u;

    if (out_bar)  *out_bar  = start_bar + (rem_ticks / bar_ticks);
    if (out_beat) *out_beat = (rem_ticks % bar_ticks) / beat_ticks;
    if (out_num)  *out_num  = num;
    if (out_den)  *out_den  = den;
}

static void lmid_finalize_tempo_and_ts(void)
{
    uint32_t i, w;
    /* Sort & deduplicate tempo_map by tick (keeping latest at identical tick) */
    for (i = 1u; i < ul_lmid.tempo_count; i++) {
        ul_lmid_tempo_pt_t key = ul_lmid.tempo_map[i];
        uint32_t j = i;
        while (j > 0u && ul_lmid.tempo_map[j - 1u].tick > key.tick) {
            ul_lmid.tempo_map[j] = ul_lmid.tempo_map[j - 1u];
            j--;
        }
        ul_lmid.tempo_map[j] = key;
    }
    if (ul_lmid.tempo_count > 0u) {
        w = 0u;
        for (i = 0u; i < ul_lmid.tempo_count; i++) {
            if (w > 0u && ul_lmid.tempo_map[w - 1u].tick == ul_lmid.tempo_map[i].tick) {
                ul_lmid.tempo_map[w - 1u].us_per_quarter = ul_lmid.tempo_map[i].us_per_quarter;
            } else {
                ul_lmid.tempo_map[w++] = ul_lmid.tempo_map[i];
            }
        }
        ul_lmid.tempo_count = w;
        /* Ensure tick 0 has an entry */
        if (ul_lmid.tempo_map[0].tick > 0u) {
            if (lmid_grow_array((void **)&ul_lmid.tempo_map, &ul_lmid.tempo_cap,
                                ul_lmid.tempo_count + 1u, sizeof(ul_lmid_tempo_pt_t), 16u) == 0) {
                memmove(&ul_lmid.tempo_map[1], &ul_lmid.tempo_map[0],
                        ul_lmid.tempo_count * sizeof(ul_lmid_tempo_pt_t));
                ul_lmid.tempo_map[0].tick = 0u;
                ul_lmid.tempo_map[0].us_per_quarter = UL_LMID_DEFAULT_TEMPO;
                ul_lmid.tempo_count++;
            }
        }
        ul_lmid.tempo_map[0].start_sec = 0.0;
        for (i = 1u; i < ul_lmid.tempo_count; i++) {
            uint32_t dt = ul_lmid.tempo_map[i].tick - ul_lmid.tempo_map[i - 1u].tick;
            double tps = ul_lmid.smpte_mode
                       ? ul_lmid.smpte_tps
                       : (((double)ul_lmid.ppqn * 1000000.0) / (double)ul_lmid.tempo_map[i - 1u].us_per_quarter);
            ul_lmid.tempo_map[i].start_sec = ul_lmid.tempo_map[i - 1u].start_sec + ((double)dt / tps);
        }
    }

    /* Sort & deduplicate ts_map by tick */
    for (i = 1u; i < ul_lmid.ts_count; i++) {
        ul_lmid_timesig_pt_t key = ul_lmid.ts_map[i];
        uint32_t j = i;
        while (j > 0u && ul_lmid.ts_map[j - 1u].tick > key.tick) {
            ul_lmid.ts_map[j] = ul_lmid.ts_map[j - 1u];
            j--;
        }
        ul_lmid.ts_map[j] = key;
    }
    if (ul_lmid.ts_count > 0u) {
        w = 0u;
        for (i = 0u; i < ul_lmid.ts_count; i++) {
            if (w > 0u && ul_lmid.ts_map[w - 1u].tick == ul_lmid.ts_map[i].tick) {
                ul_lmid.ts_map[w - 1u] = ul_lmid.ts_map[i];
            } else {
                ul_lmid.ts_map[w++] = ul_lmid.ts_map[i];
            }
        }
        ul_lmid.ts_count = w;
        if (ul_lmid.ts_map[0].tick > 0u) {
            if (lmid_grow_array((void **)&ul_lmid.ts_map, &ul_lmid.ts_cap,
                                ul_lmid.ts_count + 1u, sizeof(ul_lmid_timesig_pt_t), 8u) == 0) {
                memmove(&ul_lmid.ts_map[1], &ul_lmid.ts_map[0],
                        ul_lmid.ts_count * sizeof(ul_lmid_timesig_pt_t));
                ul_lmid.ts_map[0].tick = 0u;
                ul_lmid.ts_map[0].num = 4u;
                ul_lmid.ts_map[0].den = 4u;
                ul_lmid.ts_count++;
            }
        }
        ul_lmid.ts_map[0].start_bar = 0u;
        for (i = 1u; i < ul_lmid.ts_count; i++) {
            uint32_t prev_bt = lmid_ts_bar_ticks(ul_lmid.ppqn, ul_lmid.ts_map[i - 1u].num, ul_lmid.ts_map[i - 1u].den);
            uint32_t dt = ul_lmid.ts_map[i].tick - ul_lmid.ts_map[i - 1u].tick;
            uint32_t bars = (dt + prev_bt - 1u) / prev_bt;
            ul_lmid.ts_map[i].start_bar = ul_lmid.ts_map[i - 1u].start_bar + bars;
        }
    }
}

/* ------------------------ Routing, Mute/Solo & Active Notes -------------- */

static uint16_t lmid_solo_mask(void)
{
    uint32_t i;
    uint16_t mask = 0u;
    for (i = 0u; i < ul_lmid.num_sources && i < UL_LMID_MAX_SOURCES; i++) {
        if (ul_lmid.sources[i].used && ul_lmid.sources[i].solo)
            mask |= (uint16_t)(1u << i);
    }
    return mask;
}

static int lmid_source_audible(uint32_t s, uint16_t solo_m)
{
    const ul_lmid_source_t *src;
    if (s >= ul_lmid.num_sources || s >= UL_LMID_MAX_SOURCES)
        return 0;
    src = &ul_lmid.sources[s];
    if (!src->used || src->dst_mode == UL_LMID_DST_OFF)
        return 0;
    if (src->mute)
        return 0;
    if (solo_m != 0u && !src->solo)
        return 0;
    return 1;
}

static uint8_t lmid_transpose_note(uint8_t note, int8_t tr)
{
    int32_t v = (int32_t)note + (int32_t)tr;
    if (v < 0) v = 0;
    if (v > 127) v = 127;
    return (uint8_t)v;
}

static void lmid_flush_source(uint32_t s, const ul_lmid_sink_t *sink)
{
    ul_lmid_src_rt_t *rt;
    uint32_t n;
    if (s >= UL_LMID_MAX_SOURCES)
        return;
    rt = &ul_lmid.src_rt[s];
    if (sink) {
        if (rt->sustain_held && sink->cc) {
            sink->cc(rt->active_dst_mode, rt->active_dst_idx, rt->active_ch, 64u, 0u);
        }
        if (sink->note_off) {
            for (n = 0u; n < 128u; n++) {
                if (rt->note_cnt[n] > 0u) {
                    uint8_t out_n = lmid_transpose_note((uint8_t)n, rt->active_transpose);
                    sink->note_off(rt->active_dst_mode, rt->active_dst_idx, rt->active_ch, out_n);
                }
            }
        }
    }
    rt->sustain_held = 0u;
    memset(rt->note_cnt, 0, sizeof(rt->note_cnt));
}

static void lmid_flush_all(const ul_lmid_sink_t *sink)
{
    uint32_t s;
    for (s = 0u; s < UL_LMID_MAX_SOURCES; s++)
        lmid_flush_source(s, sink);
}

static const ul_lmid_sink_t *lmid_active_sink(const ul_lmid_sink_t *explicit_sink)
{
    if (explicit_sink)
        return explicit_sink;
    return ul_lmid.has_cached_sink ? &ul_lmid.cached_sink : NULL;
}

static uint32_t lmid_count_active_notes(void)
{
    uint32_t s, n, cnt = 0u;
    for (s = 0u; s < ul_lmid.num_sources && s < UL_LMID_MAX_SOURCES; s++) {
        for (n = 0u; n < 128u; n++) {
            if (ul_lmid.src_rt[s].note_cnt[n] > 0u)
                cnt += ul_lmid.src_rt[s].note_cnt[n];
        }
    }
    return cnt;
}

/* ------------------------ Event Sort & Binary Search --------------------- */

static int lmid_ev_cmp(const void *pa, const void *pb)
{
    const ul_lmid_ev_t *a = (const ul_lmid_ev_t *)pa;
    const ul_lmid_ev_t *b = (const ul_lmid_ev_t *)pb;
    if (a->tick != b->tick)
        return (a->tick < b->tick) ? -1 : 1;
    if (a->sort_ord != b->sort_ord)
        return (a->sort_ord < b->sort_ord) ? -1 : 1;
    if (a->seq_id != b->seq_id)
        return (a->seq_id < b->seq_id) ? -1 : 1;
    return 0;
}

static uint32_t lmid_lower_bound_tick(uint32_t tick)
{
    uint32_t lo = 0u, hi = ul_lmid.ev_count;
    while (lo < hi) {
        uint32_t mid = lo + (hi - lo) / 2u;
        if (ul_lmid.events[mid].tick < tick)
            lo = mid + 1u;
        else
            hi = mid;
    }
    return lo;
}

/* ------------------------ Smart Default Auto-Routing --------------------- */

static void lmid_auto_route_sources(void)
{
    uint32_t max_trk = lmid_ntrk_avail();
    uint32_t i, n_drum = 0u, n_mel = 0u;
    uint32_t next_mel_trk = 0u;
    uint32_t drum_trk_slot;
    uint32_t mel_cap;
    int32_t  first_drum = -1;

    for (i = 0u; i < ul_lmid.num_sources; i++) {
        if (!ul_lmid.sources[i].used) continue;
        if (ul_lmid.sources[i].is_drum) {
            if (first_drum < 0) first_drum = (int32_t)i;
            n_drum++;
        } else {
            n_mel++;
        }
    }

    if ((n_mel + n_drum) <= max_trk) {
        uint32_t t = 0u;
        for (i = 0u; i < ul_lmid.num_sources; i++) {
            ul_lmid_source_t *s = &ul_lmid.sources[i];
            if (!s->used) continue;
            s->dst_mode  = UL_LMID_DST_TRK;
            s->dst_idx   = (uint8_t)(t++);
            s->mute      = 0u;
            s->solo      = 0u;
            s->transpose = 0;
            s->ch_remap  = s->primary_ch;
        }
        return;
    }

    /* > NTRK sources: map up to max_trk active tracks onto T1..T8 and overflow onto GM BUS */
    drum_trk_slot = max_trk > 0u ? (max_trk - 1u) : 0u;
    mel_cap = (first_drum >= 0 && max_trk > 1u) ? (max_trk - 1u) : max_trk;

    for (i = 0u; i < ul_lmid.num_sources; i++) {
        ul_lmid_source_t *s = &ul_lmid.sources[i];
        if (!s->used) continue;
        s->mute      = 0u;
        s->solo      = 0u;
        s->transpose = 0;
        s->ch_remap  = s->primary_ch;
        if ((int32_t)i == first_drum && max_trk > 0u) {
            s->dst_mode = UL_LMID_DST_TRK;
            s->dst_idx  = (uint8_t)drum_trk_slot;
        } else if (!s->is_drum && next_mel_trk < mel_cap) {
            s->dst_mode = UL_LMID_DST_TRK;
            s->dst_idx  = (uint8_t)(next_mel_trk++);
        } else {
            s->dst_mode = UL_LMID_DST_GM;
            s->dst_idx  = s->primary_ch & 15u;
        }
    }
}

/* ------------------------ Public Lifecycle & SMF Parser ------------------ */

static void ul_lmid_init(void)
{
    if (ul_lmid.initialized)
        ul_lmid_unload();
    memset(&ul_lmid, 0, sizeof(ul_lmid));
    ul_lmid.ppqn        = UL_LMID_PPQN_DEFAULT;
    ul_lmid.initialized = 1u;
}

static void ul_lmid_unload(void)
{
    /* v5.35 UAF fix: snapshot & detach pointers while audio ISR cannot observe them,
     * flush sounding voices first, and free heap buffers ONLY after detachment. */
    ul_lmid_ev_t         *old_ev  = NULL;
    ul_lmid_tempo_pt_t   *old_tm  = NULL;
    ul_lmid_timesig_pt_t *old_ts  = NULL;
    uint8_t              *old_up  = NULL;

    lmid_flush_all(lmid_active_sink(NULL));
    ul_lmid.state  = UL_LMID_STOPPED;
    ul_lmid.loaded = 0u;
    old_ev = ul_lmid.events;
    old_tm = ul_lmid.tempo_map;
    old_ts = ul_lmid.ts_map;
    old_up = ul_lmid.upload_buf;

    ul_lmid.events      = NULL;
    ul_lmid.ev_count    = 0u;
    ul_lmid.ev_cap      = 0u;
    ul_lmid.tempo_map   = NULL;
    ul_lmid.tempo_count = 0u;
    ul_lmid.tempo_cap   = 0u;
    ul_lmid.ts_map      = NULL;
    ul_lmid.ts_count    = 0u;
    ul_lmid.ts_cap      = 0u;
    ul_lmid.upload_buf  = NULL;
    ul_lmid.upload_len  = 0u;
    ul_lmid.upload_cap  = 0u;
    ul_lmid.upload_seq  = 0u;

    lmid_free(old_ev);
    lmid_free(old_tm);
    lmid_free(old_ts);
    lmid_free(old_up);

    memset(ul_lmid.sources, 0, sizeof(ul_lmid.sources));
    memset(ul_lmid.src_rt, 0, sizeof(ul_lmid.src_rt));
    memset(ul_lmid.src_act_ttl, 0, sizeof(ul_lmid.src_act_ttl));
    ul_lmid.loaded         = 0u;
    ul_lmid.state          = UL_LMID_STOPPED;
    ul_lmid.format         = 0u;
    ul_lmid.num_sources    = 0u;
    ul_lmid.smpte_mode     = 0u;
    ul_lmid.smpte_tps      = 0.0;
    ul_lmid.ppqn           = UL_LMID_PPQN_DEFAULT;
    ul_lmid.raw_tracks     = 0u;
    ul_lmid.total_ticks    = 0u;
    ul_lmid.total_bars     = 0u;
    ul_lmid.cur_tick_f     = 0.0;
    ul_lmid.ev_cursor      = 0u;
    ul_lmid.loop_enabled   = 0u;
    ul_lmid.loop_start_bar = 0u;
    ul_lmid.loop_end_bar   = 0u;
    ul_lmid.loop_start_tick = 0u;
    ul_lmid.loop_end_tick  = 0u;
    ul_lmid.oom            = 0u;
}

typedef struct {
    uint32_t ev_count;
    uint8_t  first_ch;
    uint8_t  has_ch;
    uint8_t  prog[16];
    char     name[UL_LMID_NAME_LEN];
} lmid_raw_trk_t;

static int lmid_push_event(const ul_lmid_ev_t *ev, uint16_t raw_trk, uint16_t **ev_raw_trk, uint32_t *raw_cap)
{
    uint32_t idx = ul_lmid.ev_count;
    if (lmid_grow_array((void **)&ul_lmid.events, &ul_lmid.ev_cap, idx + 1u, sizeof(ul_lmid_ev_t), 512u) != 0)
        return -1;
    if (lmid_grow_array((void **)ev_raw_trk, raw_cap, idx + 1u, sizeof(uint16_t), 512u) != 0)
        return -1;
    ul_lmid.events[idx] = *ev;
    (*ev_raw_trk)[idx] = raw_trk;
    ul_lmid.ev_count = idx + 1u;
    return 0;
}

static int lmid_push_tempo(uint32_t tick, uint32_t us_per_q)
{
    uint32_t idx = ul_lmid.tempo_count;
    if (us_per_q < UL_LMID_MIN_TEMPO) us_per_q = UL_LMID_MIN_TEMPO;
    if (us_per_q > UL_LMID_MAX_TEMPO) us_per_q = UL_LMID_MAX_TEMPO;
    if (lmid_grow_array((void **)&ul_lmid.tempo_map, &ul_lmid.tempo_cap,
                        idx + 1u, sizeof(ul_lmid_tempo_pt_t), 16u) != 0)
        return -1;
    ul_lmid.tempo_map[idx].tick = tick;
    ul_lmid.tempo_map[idx].us_per_quarter = us_per_q;
    ul_lmid.tempo_map[idx].start_sec = 0.0;
    ul_lmid.tempo_count = idx + 1u;
    return 0;
}

static int lmid_push_timesig(uint32_t tick, uint8_t num, uint8_t den)
{
    uint32_t idx = ul_lmid.ts_count;
    if (lmid_grow_array((void **)&ul_lmid.ts_map, &ul_lmid.ts_cap,
                        idx + 1u, sizeof(ul_lmid_timesig_pt_t), 8u) != 0)
        return -1;
    ul_lmid.ts_map[idx].tick = tick;
    ul_lmid.ts_map[idx].num = num ? num : 4u;
    ul_lmid.ts_map[idx].den = den ? den : 4u;
    ul_lmid.ts_map[idx].start_bar = 0u;
    ul_lmid.ts_count = idx + 1u;
    return 0;
}

static int ul_lmid_load(const uint8_t *data, uint32_t len)
{
    uint32_t hdr_len, pos, t;
    uint16_t fmt, ntrks, div;
    uint32_t seq_id = 0u, raw_done = 0u, max_tick = 0u;
    lmid_raw_trk_t *raw_trks = NULL;
    uint16_t *ev_raw_trk = NULL;
    uint32_t ev_raw_cap = 0u;
    uint8_t  on_active[16][128];
    uint32_t on_tick[16][128];
    uint32_t active_raw = 0u, eff_n = 0u, i;

    if (!ul_lmid.initialized)
        ul_lmid_init();

    /* Preserve cached sink & step_apply_cb across unload */
    {
        ul_lmid_sink_t saved_sink = ul_lmid.cached_sink;
        uint8_t saved_has_sink = ul_lmid.has_cached_sink;
        ul_lmid_step_apply_fn saved_cb = ul_lmid.step_apply_cb;
        uint8_t *saved_up = ul_lmid.upload_buf;
        uint32_t saved_up_len = ul_lmid.upload_len;
        uint32_t saved_up_cap = ul_lmid.upload_cap;
        uint32_t saved_up_seq = ul_lmid.upload_seq;
        /* Temporarily detach upload buffer so unload doesn't free data if data == upload_buf */
        ul_lmid.upload_buf = NULL;
        ul_lmid_unload();
        ul_lmid.cached_sink = saved_sink;
        ul_lmid.has_cached_sink = saved_has_sink;
        ul_lmid.step_apply_cb = saved_cb;
        ul_lmid.upload_buf = saved_up;
        ul_lmid.upload_len = saved_up_len;
        ul_lmid.upload_cap = saved_up_cap;
        ul_lmid.upload_seq = saved_up_seq;
    }

    if (!data || len < 14u)
        return -1;
    if (memcmp(data, "MThd", 4u) != 0)
        return -1;

    hdr_len = lmid_be32(data + 4u);
    if (hdr_len < 6u || hdr_len > len - 8u)
        return -1;

    fmt   = lmid_be16(data + 8u);
    ntrks = lmid_be16(data + 10u);
    div   = lmid_be16(data + 12u);
    if (fmt > 1u || ntrks == 0u)
        return -1;

    if (div & 0x8000u) {
        int8_t fps_neg = (int8_t)((div >> 8) & 0xFFu);
        double fps = (fps_neg == -29) ? 29.97 : (double)(-fps_neg);
        uint32_t tpf = (uint32_t)(div & 0xFFu);
        if (fps <= 0.0) fps = 24.0;
        if (tpf == 0u)  tpf = 40u;
        ul_lmid.smpte_mode = 1u;
        ul_lmid.smpte_tps  = fps * (double)tpf;
        {
            uint32_t est = (uint32_t)(ul_lmid.smpte_tps / 2.0 + 0.5);
            ul_lmid.ppqn = (uint16_t)(est >= 48u ? est : UL_LMID_PPQN_DEFAULT);
        }
    } else {
        ul_lmid.smpte_mode = 0u;
        ul_lmid.smpte_tps  = 0.0;
        ul_lmid.ppqn = div ? div : UL_LMID_PPQN_DEFAULT;
    }

    /* Seed default Tempo (120 BPM) & Time Signature (4/4) at tick 0 */
    if (lmid_push_tempo(0u, UL_LMID_DEFAULT_TEMPO) != 0 ||
        lmid_push_timesig(0u, 4u, 4u) != 0) {
        ul_lmid.oom = 1u;
        goto fail_oom;
    }

    raw_trks = (lmid_raw_trk_t *)lmid_calloc((size_t)ntrks, sizeof(lmid_raw_trk_t));
    if (!raw_trks) {
        ul_lmid.oom = 1u;
        goto fail_oom;
    }
    for (t = 0u; t < ntrks; t++)
        memset(raw_trks[t].prog, 0xFF, sizeof(raw_trks[t].prog));

    pos = 8u + hdr_len;
    for (t = 0u; t < ntrks && pos + 8u <= len; t++) {
        uint32_t clen, trk_end, abs_tick = 0u;
        uint8_t running = 0u;
        uint16_t ridx = (uint16_t)raw_done;

        if (memcmp(data + pos, "MTrk", 4u) != 0) {
            clen = lmid_be32(data + pos + 4u);
            pos += 8u;
            if (clen > len - pos) break;
            pos += clen;
            continue;
        }
        clen = lmid_be32(data + pos + 4u);
        pos += 8u;
        if (clen > len - pos)
            clen = len - pos;
        trk_end = pos + clen;

        memset(on_active, 0, sizeof(on_active));
        memset(on_tick, 0, sizeof(on_tick));

        while (pos < trk_end) {
            uint32_t delta = 0u;
            uint8_t b, st, ch;
            ul_lmid_ev_t ev;

            if (!lmid_read_vlq(data, trk_end, &pos, &delta))
                break;
            abs_tick += delta;
            if (pos >= trk_end)
                break;

            b = data[pos];
            if (b >= 0x80u) {
                pos++;
                st = b;
                running = (st < 0xF0u) ? st : 0u;
            } else {
                if (!running)
                    break;
                st = running;
            }

            if (st == 0xFFu) {
                uint8_t mtype;
                uint32_t mlen = 0u;
                if (pos >= trk_end) break;
                mtype = data[pos++];
                if (!lmid_read_vlq(data, trk_end, &pos, &mlen)) break;
                if (mlen > trk_end - pos) break;

                if (mtype == 0x2Fu) {
                    pos += mlen;
                    break;
                } else if (mtype == 0x51u && mlen == 3u) {
                    uint32_t us = ((uint32_t)data[pos] << 16) |
                                  ((uint32_t)data[pos + 1u] << 8) |
                                  (uint32_t)data[pos + 2u];
                    if (lmid_push_tempo(abs_tick, us) != 0) {
                        ul_lmid.oom = 1u;
                        goto fail_oom;
                    }
                } else if (mtype == 0x58u && mlen >= 2u) {
                    uint8_t ts_n = data[pos] ? data[pos] : 4u;
                    uint8_t ts_d = (data[pos + 1u] < 6u) ? (uint8_t)(1u << data[pos + 1u]) : 4u;
                    if (lmid_push_timesig(abs_tick, ts_n, ts_d) != 0) {
                        ul_lmid.oom = 1u;
                        goto fail_oom;
                    }
                } else if (mtype == 0x03u && !raw_trks[ridx].name[0]) {
                    uint32_t cp = mlen < (UL_LMID_NAME_LEN - 1u) ? mlen : (UL_LMID_NAME_LEN - 1u);
                    uint32_t k;
                    for (k = 0u; k < cp; k++) {
                        uint8_t c = data[pos + k];
                        raw_trks[ridx].name[k] = (c >= 32u && c < 127u) ? (char)c : ' ';
                    }
                    raw_trks[ridx].name[cp] = '\0';
                }
                pos += mlen;
                continue;
            }

            if (st == 0xF0u || st == 0xF7u) {
                uint32_t slen = 0u;
                if (!lmid_read_vlq(data, trk_end, &pos, &slen)) break;
                if (slen > trk_end - pos) break;
                pos += slen;
                continue;
            }

            if (st >= 0xF1u) {
                if (st == 0xF2u) pos += (pos + 2u <= trk_end) ? 2u : (trk_end - pos);
                else if (st == 0xF1u || st == 0xF3u) pos += (pos + 1u <= trk_end) ? 1u : (trk_end - pos);
                continue;
            }

            ch = (uint8_t)(st & 0x0Fu);
            memset(&ev, 0, sizeof(ev));
            ev.tick   = abs_tick;
            ev.seq_id = seq_id++;
            ev.ch     = ch;

            switch (st & 0xF0u) {
            case 0x80u:
            case 0x90u: {
                uint8_t note, vel;
                if (pos + 2u > trk_end) { pos = trk_end; continue; }
                note = (uint8_t)(data[pos++] & 0x7Fu);
                vel  = (uint8_t)(data[pos++] & 0x7Fu);
                if ((st & 0xF0u) == 0x90u && vel > 0u) {
                    ev.type     = UL_LMID_EV_NOTE_ON;
                    ev.sort_ord = 3u;
                    ev.d1       = note;
                    ev.d2       = vel;
                    on_active[ch][note] = 1u;
                    on_tick[ch][note]   = abs_tick;
                } else {
                    ev.type     = UL_LMID_EV_NOTE_OFF;
                    ev.sort_ord = (on_active[ch][note] && on_tick[ch][note] == abs_tick) ? 4u : 2u;
                    ev.d1       = note;
                    ev.d2       = 0u;
                    on_active[ch][note] = 0u;
                }
                break;
            }
            case 0xA0u:
                if (pos + 2u > trk_end) { pos = trk_end; continue; }
                ev.type     = UL_LMID_EV_POLY_AT;
                ev.sort_ord = 1u;
                ev.d1       = (uint8_t)(data[pos++] & 0x7Fu);
                ev.d2       = (uint8_t)(data[pos++] & 0x7Fu);
                break;
            case 0xB0u:
                if (pos + 2u > trk_end) { pos = trk_end; continue; }
                ev.type     = UL_LMID_EV_CC;
                ev.sort_ord = 1u;
                ev.d1       = (uint8_t)(data[pos++] & 0x7Fu);
                ev.d2       = (uint8_t)(data[pos++] & 0x7Fu);
                break;
            case 0xC0u:
                if (pos + 1u > trk_end) { pos = trk_end; continue; }
                ev.type     = UL_LMID_EV_PROGRAM;
                ev.sort_ord = 0u;
                ev.d1       = (uint8_t)(data[pos++] & 0x7Fu);
                if (raw_trks[ridx].prog[ch] == 0xFFu)
                    raw_trks[ridx].prog[ch] = ev.d1;
                break;
            case 0xD0u:
                if (pos + 1u > trk_end) { pos = trk_end; continue; }
                ev.type     = UL_LMID_EV_CH_AT;
                ev.sort_ord = 1u;
                ev.d1       = (uint8_t)(data[pos++] & 0x7Fu);
                break;
            case 0xE0u: {
                uint8_t lsb, msb;
                if (pos + 2u > trk_end) { pos = trk_end; continue; }
                lsb = (uint8_t)(data[pos++] & 0x7Fu);
                msb = (uint8_t)(data[pos++] & 0x7Fu);
                ev.type     = UL_LMID_EV_PITCH_BEND;
                ev.sort_ord = 1u;
                ev.d1       = lsb;
                ev.d2       = msb;
                ev.val14    = (uint16_t)(((uint16_t)msb << 7) | (uint16_t)lsb);
                break;
            }
            default:
                continue;
            }

            if (lmid_push_event(&ev, ridx, &ev_raw_trk, &ev_raw_cap) != 0) {
                ul_lmid.oom = 1u;
                goto fail_oom;
            }
            raw_trks[ridx].ev_count++;
            if (!raw_trks[ridx].has_ch) {
                raw_trks[ridx].has_ch   = 1u;
                raw_trks[ridx].first_ch = ch;
            }
        }

        if (abs_tick > max_tick)
            max_tick = abs_tick;
        pos = trk_end;
        raw_done++;
    }

    /* Group raw tracks/channels into up to 16 logical sources */
    for (t = 0u; t < raw_done; t++) {
        if (raw_trks[t].ev_count > 0u) active_raw++;
    }

    if (fmt == 0u || active_raw <= 1u) {
        uint8_t ch_to_src[16];
        memset(ch_to_src, 0xFF, sizeof(ch_to_src));
        for (i = 0u; i < ul_lmid.ev_count; i++) {
            ul_lmid_ev_t *ev = &ul_lmid.events[i];
            uint8_t ch = ev->ch & 15u;
            uint16_t rt = ev_raw_trk[i];
            if (ch_to_src[ch] == 0xFFu && eff_n < UL_LMID_MAX_SOURCES) {
                uint8_t si = (uint8_t)eff_n++;
                ul_lmid_source_t *s = &ul_lmid.sources[si];
                ch_to_src[ch] = si;
                s->used       = 1u;
                s->primary_ch = ch;
                s->is_drum    = (ch == 9u) ? 1u : 0u;
                s->program    = raw_trks[rt].prog[ch];
                if (raw_trks[rt].name[0])
                    lmid_str_cpy(s->name, raw_trks[rt].name, UL_LMID_NAME_LEN);
                else if (ch == 9u)
                    lmid_str_cpy(s->name, "DRUM CH10", UL_LMID_NAME_LEN);
                else {
                    lmid_str_cpy(s->name, "CH ", UL_LMID_NAME_LEN);
                    s->name[3] = (char)('0' + ((ch + 1u) / 10u));
                    s->name[4] = (char)('0' + ((ch + 1u) % 10u));
                    s->name[5] = '\0';
                }
            }
            ev->src_idx = (ch_to_src[ch] < UL_LMID_MAX_SOURCES) ? ch_to_src[ch] : 0u;
        }
    } else {
        uint8_t *raw_to_src = (uint8_t *)lmid_malloc((size_t)raw_done);
        uint8_t *raw_drum_src = (uint8_t *)lmid_malloc((size_t)raw_done);
        if (!raw_to_src || !raw_drum_src) {
            lmid_free(raw_to_src);
            lmid_free(raw_drum_src);
            ul_lmid.oom = 1u;
            goto fail_oom;
        }
        memset(raw_to_src, 0xFF, (size_t)raw_done);
        memset(raw_drum_src, 0xFF, (size_t)raw_done);

        for (i = 0u; i < ul_lmid.ev_count; i++) {
            ul_lmid_ev_t *ev = &ul_lmid.events[i];
            uint16_t rt = ev_raw_trk[i] < raw_done ? ev_raw_trk[i] : 0u;
            uint8_t ch = ev->ch & 15u;
            uint8_t si;
            if (ch == 9u) {
                if (raw_drum_src[rt] == 0xFFu) {
                    if (eff_n < UL_LMID_MAX_SOURCES) {
                        ul_lmid_source_t *s;
                        si = (uint8_t)eff_n++;
                        raw_drum_src[rt] = si;
                        s = &ul_lmid.sources[si];
                        s->used       = 1u;
                        s->primary_ch = 9u;
                        s->is_drum    = 1u;
                        s->program    = raw_trks[rt].prog[9];
                        lmid_str_cpy(s->name, raw_trks[rt].name[0] ? raw_trks[rt].name : "DRUM", UL_LMID_NAME_LEN);
                    } else {
                        raw_drum_src[rt] = (uint8_t)(UL_LMID_MAX_SOURCES - 1u);
                    }
                }
                ev->src_idx = raw_drum_src[rt];
            } else {
                if (raw_to_src[rt] == 0xFFu) {
                    if (eff_n < UL_LMID_MAX_SOURCES) {
                        ul_lmid_source_t *s;
                        si = (uint8_t)eff_n++;
                        raw_to_src[rt] = si;
                        s = &ul_lmid.sources[si];
                        s->used       = 1u;
                        s->primary_ch = ch;
                        s->is_drum    = (lmid_ci_contains(raw_trks[rt].name, "DRUM") ||
                                          lmid_ci_contains(raw_trks[rt].name, "KIT")) ? 1u : 0u;
                        s->program    = raw_trks[rt].prog[ch];
                        if (raw_trks[rt].name[0]) {
                            lmid_str_cpy(s->name, raw_trks[rt].name, UL_LMID_NAME_LEN);
                        } else {
                            lmid_str_cpy(s->name, "TRK ", UL_LMID_NAME_LEN);
                            s->name[4] = (char)('0' + (((si + 1u) / 10u) % 10u));
                            s->name[5] = (char)('0' + ((si + 1u) % 10u));
                            s->name[6] = '\0';
                        }
                    } else {
                        raw_to_src[rt] = (uint8_t)(UL_LMID_MAX_SOURCES - 1u);
                    }
                }
                ev->src_idx = raw_to_src[rt];
            }
        }
        lmid_free(raw_to_src);
        lmid_free(raw_drum_src);
    }

    /* Accumulate per-source stats */
    for (i = 0u; i < ul_lmid.ev_count; i++) {
        const ul_lmid_ev_t *ev = &ul_lmid.events[i];
        ul_lmid_source_t *s;
        if (ev->src_idx >= eff_n) continue;
        s = &ul_lmid.sources[ev->src_idx];
        s->ch_mask |= (uint16_t)(1u << (ev->ch & 15u));
        if (ev->type == UL_LMID_EV_NOTE_ON)
            s->note_count++;
        else if (ev->type == UL_LMID_EV_PROGRAM && s->program == 0xFFu)
            s->program = ev->d1;
    }

    /* Chronological sort of linear event stream: (tick, sort_ord, seq_id) */
#if !defined(__PI32V2__)
    if (ul_lmid.ev_count > 1u)
        qsort(ul_lmid.events, ul_lmid.ev_count, sizeof(ul_lmid_ev_t), lmid_ev_cmp);
#endif

    lmid_finalize_tempo_and_ts();

    ul_lmid.loaded      = 1u;
    ul_lmid.state       = UL_LMID_STOPPED;
    ul_lmid.format      = (uint8_t)fmt;
    ul_lmid.raw_tracks  = raw_done;
    ul_lmid.num_sources = (uint8_t)eff_n;
    ul_lmid.total_ticks = max_tick;
    ul_lmid.cur_tick_f  = 0.0;
    ul_lmid.ev_cursor   = 0u;

    {
        uint32_t end_bar = 0u, end_beat = 0u;
        lmid_tick_to_bar_beat(max_tick, &end_bar, &end_beat, NULL, NULL);
        ul_lmid.total_bars = end_bar + ((end_beat > 0u || max_tick > lmid_bar_to_tick(end_bar)) ? 1u : 0u);
        if (ul_lmid.total_bars == 0u && ul_lmid.ev_count > 0u)
            ul_lmid.total_bars = 1u;
    }

    lmid_auto_route_sources();

    lmid_free(raw_trks);
    lmid_free(ev_raw_trk);
    return 0;

fail_oom:
    lmid_free(raw_trks);
    lmid_free(ev_raw_trk);
    ul_lmid_unload();
    ul_lmid.oom = 1u;
    return -2;
}

/* ------------------------ Chunked Upload Staging ------------------------- */

static int ul_lmid_upload_begin(uint32_t expected_bytes)
{
    if (!ul_lmid.initialized)
        ul_lmid_init();
    lmid_free(ul_lmid.upload_buf);
    ul_lmid.upload_buf = NULL;
    ul_lmid.upload_len = 0u;
    ul_lmid.upload_cap = 0u;
    ul_lmid.upload_seq = 0u;
    ul_lmid.oom        = 0u;

    if (expected_bytes > UL_LMID_MAX_FILE_BYTES)
        return -1;
    if (expected_bytes > 0u) {
        ul_lmid.upload_buf = (uint8_t *)lmid_malloc((size_t)expected_bytes);
        if (!ul_lmid.upload_buf) {
            ul_lmid.oom = 1u;
            return -1;
        }
        ul_lmid.upload_cap = expected_bytes;
    }
    return 0;
}

static int ul_lmid_upload_chunk(uint32_t seq, const uint8_t *data, uint32_t len)
{
    uint32_t new_len;
    if (!ul_lmid.initialized)
        ul_lmid_init();
    if (!data || len == 0u)
        return -1;
    if (seq == 0u && ul_lmid.upload_len > 0u && ul_lmid.upload_seq != 0u) {
        /* Restart upload cleanly if caller starts a fresh seq 0 */
        ul_lmid.upload_len = 0u;
        ul_lmid.upload_seq = 0u;
    }
    if (seq != ul_lmid.upload_seq)
        return -1;
    if (len > UL_LMID_MAX_FILE_BYTES || ul_lmid.upload_len > UL_LMID_MAX_FILE_BYTES - len)
        return -1;

    new_len = ul_lmid.upload_len + len;
    if (lmid_grow_array((void **)&ul_lmid.upload_buf, &ul_lmid.upload_cap, new_len, 1u, 4096u) != 0) {
        ul_lmid.oom = 1u;
        return -1;
    }
    memcpy(ul_lmid.upload_buf + ul_lmid.upload_len, data, len);
    ul_lmid.upload_len = new_len;
    ul_lmid.upload_seq++;
    return 0;
}

static int ul_lmid_upload_commit(void)
{
    uint8_t *buf = ul_lmid.upload_buf;
    uint32_t len = ul_lmid.upload_len;
    int rc;
    if (!buf || len == 0u)
        return -1;
    /* Detach before ul_lmid_load so we free staging memory right after parsing */
    ul_lmid.upload_buf = NULL;
    ul_lmid.upload_len = 0u;
    ul_lmid.upload_cap = 0u;
    ul_lmid.upload_seq = 0u;
    rc = ul_lmid_load(buf, len);
    lmid_free(buf);
    return rc;
}

/* ------------------------ Transport, Loop & Routing API ------------------ */

static void ul_lmid_set_sink(const ul_lmid_sink_t *sink)
{
    if (sink) {
        ul_lmid.cached_sink = *sink;
        ul_lmid.has_cached_sink = 1u;
    } else {
        memset(&ul_lmid.cached_sink, 0, sizeof(ul_lmid.cached_sink));
        ul_lmid.has_cached_sink = 0u;
    }
}

static void ul_lmid_set_step_apply_cb(ul_lmid_step_apply_fn fn)
{
    ul_lmid.step_apply_cb = fn;
}

static void ul_lmid_play(void)
{
    if (!ul_lmid.loaded)
        return;
    if (ul_lmid.state == UL_LMID_STOPPED) {
        if (ul_lmid.loop_enabled && ul_lmid.loop_end_tick > ul_lmid.loop_start_tick) {
            if ((uint32_t)ul_lmid.cur_tick_f < ul_lmid.loop_start_tick ||
                (uint32_t)ul_lmid.cur_tick_f >= ul_lmid.loop_end_tick) {
                ul_lmid.cur_tick_f = (double)ul_lmid.loop_start_tick;
                ul_lmid.ev_cursor = lmid_lower_bound_tick(ul_lmid.loop_start_tick);
            }
        } else if ((uint32_t)ul_lmid.cur_tick_f >= ul_lmid.total_ticks && ul_lmid.ev_cursor >= ul_lmid.ev_count) {
            ul_lmid.cur_tick_f = 0.0;
            ul_lmid.ev_cursor  = 0u;
        }
    }
    ul_lmid.state = UL_LMID_PLAYING;
}

static void ul_lmid_pause(void)
{
    if (ul_lmid.state == UL_LMID_PLAYING) {
        lmid_flush_all(lmid_active_sink(NULL));
        ul_lmid.state = UL_LMID_PAUSED;
    }
}

static void ul_lmid_stop(void)
{
    lmid_flush_all(lmid_active_sink(NULL));
    ul_lmid.state = UL_LMID_STOPPED;
    ul_lmid.cur_tick_f = (ul_lmid.loop_enabled && ul_lmid.loop_end_tick > ul_lmid.loop_start_tick)
                       ? (double)ul_lmid.loop_start_tick : 0.0;
    ul_lmid.ev_cursor = lmid_lower_bound_tick((uint32_t)ul_lmid.cur_tick_f);
}

/* Chase prior Program, CC (incl. CC64 sustain), Pitch Bend and Aftertouch up to target_tick. */
static void lmid_dispatch_event(const ul_lmid_ev_t *ev, const ul_lmid_sink_t *sink, uint16_t solo_m);

static void lmid_chase_state(uint32_t target_tick, const ul_lmid_sink_t *sink, uint16_t solo_m)
{
    uint32_t i;
    if (!ul_lmid.loaded || !sink) return;
    for (i = 0u; i < ul_lmid.ev_count; i++) {
        const ul_lmid_ev_t *ev = &ul_lmid.events[i];
        if (ev->tick >= target_tick) break;
        if (ev->type == UL_LMID_EV_NOTE_ON || ev->type == UL_LMID_EV_NOTE_OFF || ev->type == UL_LMID_EV_POLY_AT)
            continue;
        lmid_dispatch_event(ev, sink, solo_m);
    }
}

static void ul_lmid_seek_tick(uint32_t tick)
{
    if (!ul_lmid.loaded)
        return;
    const ul_lmid_sink_t *sink = lmid_active_sink(NULL);
    lmid_flush_all(sink);
    if (tick > ul_lmid.total_ticks)
        tick = ul_lmid.total_ticks;
    ul_lmid.cur_tick_f = (double)tick;
    ul_lmid.ev_cursor  = lmid_lower_bound_tick(tick);
    lmid_chase_state(tick, sink, lmid_solo_mask());
}

static void ul_lmid_seek_bar(uint32_t bar)
{
    uint32_t tick;
    if (!ul_lmid.loaded)
        return;
    tick = lmid_bar_to_tick(bar);
    ul_lmid_seek_tick(tick);
}

static void ul_lmid_set_loop(uint8_t enabled, uint32_t start_bar, uint32_t end_bar)
{
    uint32_t st, en;
    if (!enabled || end_bar <= start_bar) {
        ul_lmid.loop_enabled    = 0u;
        ul_lmid.loop_start_bar  = start_bar;
        ul_lmid.loop_end_bar    = end_bar;
        ul_lmid.loop_start_tick = 0u;
        ul_lmid.loop_end_tick   = 0u;
        return;
    }
    st = lmid_bar_to_tick(start_bar);
    en = lmid_bar_to_tick(end_bar);
    if (en <= st) {
        ul_lmid.loop_enabled = 0u;
        return;
    }
    ul_lmid.loop_enabled    = 1u;
    ul_lmid.loop_start_bar  = start_bar;
    ul_lmid.loop_end_bar    = end_bar;
    ul_lmid.loop_start_tick = st;
    ul_lmid.loop_end_tick   = en;

    if (ul_lmid.loaded && ul_lmid.state == UL_LMID_PLAYING) {
        if ((uint32_t)ul_lmid.cur_tick_f >= en) {
            ul_lmid_seek_tick(st);
        }
    }
}

static int ul_lmid_set_route(uint32_t src_idx, uint8_t dst_mode, uint8_t dst_idx,
                             uint8_t mute, uint8_t solo, int8_t transpose, uint8_t ch_remap)
{
    ul_lmid_source_t *s;
    const ul_lmid_sink_t *sink = lmid_active_sink(NULL);
    uint16_t prev_solo, new_solo;
    uint32_t i;

    if (src_idx >= UL_LMID_MAX_SOURCES)
        return -1;
    if (dst_mode > UL_LMID_DST_OFF)
        return -1;
    if (dst_mode == UL_LMID_DST_TRK && dst_idx >= lmid_ntrk_avail())
        dst_idx = (uint8_t)(dst_idx % lmid_ntrk_avail());
    if (dst_mode == UL_LMID_DST_GM && dst_idx >= 16u)
        dst_idx = (uint8_t)(dst_idx & 15u);

    s = &ul_lmid.sources[src_idx];
    prev_solo = lmid_solo_mask();

    /* Flush this source immediately if destination, transpose, remap, or mute changed */
    if (s->dst_mode != dst_mode || s->dst_idx != dst_idx ||
        s->transpose != transpose || s->ch_remap != (ch_remap & 15u) ||
        (mute && !s->mute)) {
        lmid_flush_source(src_idx, sink);
    }

    s->dst_mode  = dst_mode;
    s->dst_idx   = dst_idx;
    s->mute      = mute ? 1u : 0u;
    s->solo      = solo ? 1u : 0u;
    s->transpose = (int8_t)(transpose < -24 ? -24 : (transpose > 24 ? 24 : transpose));
    s->ch_remap  = (uint8_t)(ch_remap & 15u);

    /* If solo mask changed, flush any source that just became inaudible */
    new_solo = lmid_solo_mask();
    if (new_solo != prev_solo) {
        for (i = 0u; i < ul_lmid.num_sources; i++) {
            if (!lmid_source_audible(i, new_solo))
                lmid_flush_source(i, sink);
        }
    }
    return 0;
}

static int ul_lmid_get_source(uint32_t src_idx, ul_lmid_source_t *out)
{
    if (src_idx >= UL_LMID_MAX_SOURCES || !out)
        return -1;
    *out = ul_lmid.sources[src_idx];
    return 0;
}

/* v5.41: Atomic batch track-mix helpers (flush newly silenced sources so zero notes hang) */
static void ul_lmid_all_on(void)
{
    uint32_t i;
    for (i = 0u; i < UL_LMID_MAX_SOURCES; i++) {
        ul_lmid.sources[i].mute = 0u;
        ul_lmid.sources[i].solo = 0u;
    }
}

static void ul_lmid_solo_exclusive(uint32_t src_idx)
{
    const ul_lmid_sink_t *sink = lmid_active_sink(NULL);
    uint16_t cur_solo = lmid_solo_mask(), new_solo;
    uint32_t i;
    if (src_idx >= UL_LMID_MAX_SOURCES)
        return;
    if (cur_solo == (uint16_t)(1u << src_idx)) {
        for (i = 0u; i < UL_LMID_MAX_SOURCES; i++)
            ul_lmid.sources[i].solo = 0u;
    } else {
        for (i = 0u; i < UL_LMID_MAX_SOURCES; i++)
            ul_lmid.sources[i].solo = (i == src_idx) ? 1u : 0u;
        ul_lmid.sources[src_idx].mute = 0u;
    }
    new_solo = lmid_solo_mask();
    for (i = 0u; i < ul_lmid.num_sources && i < UL_LMID_MAX_SOURCES; i++) {
        if (!lmid_source_audible(i, new_solo))
            lmid_flush_source(i, sink);
    }
}

static void ul_lmid_solo_multi_toggle(uint32_t src_idx)
{
    const ul_lmid_sink_t *sink = lmid_active_sink(NULL);
    uint16_t new_solo;
    uint32_t i;
    if (src_idx >= UL_LMID_MAX_SOURCES)
        return;
    ul_lmid.sources[src_idx].solo = ul_lmid.sources[src_idx].solo ? 0u : 1u;
    if (ul_lmid.sources[src_idx].solo)
        ul_lmid.sources[src_idx].mute = 0u;
    new_solo = lmid_solo_mask();
    for (i = 0u; i < ul_lmid.num_sources && i < UL_LMID_MAX_SOURCES; i++) {
        if (!lmid_source_audible(i, new_solo))
            lmid_flush_source(i, sink);
    }
}

static void ul_lmid_mute_all(void)
{
    const ul_lmid_sink_t *sink = lmid_active_sink(NULL);
    uint32_t i;
    for (i = 0u; i < UL_LMID_MAX_SOURCES; i++) {
        ul_lmid.sources[i].mute = 1u;
        ul_lmid.sources[i].solo = 0u;
        if (i < ul_lmid.num_sources)
            lmid_flush_source(i, sink);
    }
}

static void ul_lmid_unmute_all(void)
{
    uint32_t i;
    for (i = 0u; i < UL_LMID_MAX_SOURCES; i++)
        ul_lmid.sources[i].mute = 0u;
}

static uint16_t ul_lmid_activity_mask(void)
{
    uint16_t m = 0u;
    uint32_t i;
    for (i = 0u; i < UL_LMID_MAX_SOURCES; i++)
        if (ul_lmid.src_act_ttl[i] > 0u)
            m |= (uint16_t)(1u << i);
    return m;
}

/* ------------------------ Real-Time Sample/Block Tick -------------------- */

static void lmid_dispatch_event(const ul_lmid_ev_t *ev, const ul_lmid_sink_t *sink, uint16_t solo_m)
{
    uint32_t si = ev->src_idx;
    const ul_lmid_source_t *s;
    ul_lmid_src_rt_t *rt;
    uint8_t out_ch;

    if (si >= ul_lmid.num_sources || si >= UL_LMID_MAX_SOURCES)
        return;
    s  = &ul_lmid.sources[si];
    rt = &ul_lmid.src_rt[si];
    if (!s->used || s->dst_mode == UL_LMID_DST_OFF)
        return;

    out_ch = (s->ch_remap < 16u) ? s->ch_remap : (ev->ch & 15u);

    switch (ev->type) {
    case UL_LMID_EV_PROGRAM:
        ul_lmid.sources[si].program = ev->d1;
        if (sink && sink->program && lmid_source_audible(si, solo_m))
            sink->program(s->dst_mode, s->dst_idx, out_ch, ev->d1);
        break;

    case UL_LMID_EV_NOTE_ON:
        if (!lmid_source_audible(si, solo_m))
            break;
        rt->active_dst_mode  = s->dst_mode;
        rt->active_dst_idx   = s->dst_idx;
        rt->active_ch        = out_ch;
        rt->active_transpose = s->transpose;
        if (rt->note_cnt[ev->d1] < 255u)
            rt->note_cnt[ev->d1]++;
        ul_lmid.src_act_ttl[si] = 18u;
        if (sink && sink->note_on) {
            uint8_t out_n = lmid_transpose_note(ev->d1, s->transpose);
            sink->note_on(s->dst_mode, s->dst_idx, out_ch, out_n, ev->d2);
        }
        break;

    case UL_LMID_EV_NOTE_OFF:
        if (rt->note_cnt[ev->d1] > 0u) {
            rt->note_cnt[ev->d1]--;
            if (rt->note_cnt[ev->d1] == 0u && sink && sink->note_off) {
                uint8_t out_n = lmid_transpose_note(ev->d1, rt->active_transpose);
                sink->note_off(rt->active_dst_mode, rt->active_dst_idx, rt->active_ch, out_n);
            }
        }
        break;

    case UL_LMID_EV_CC:
        if (!lmid_source_audible(si, solo_m))
            break;
        rt->active_dst_mode = s->dst_mode;
        rt->active_dst_idx  = s->dst_idx;
        rt->active_ch       = out_ch;
        if (ev->d1 == 64u)
            rt->sustain_held = (ev->d2 >= 64u) ? 1u : 0u;
        if (sink && sink->cc)
            sink->cc(s->dst_mode, s->dst_idx, out_ch, ev->d1, ev->d2);
        break;

    case UL_LMID_EV_PITCH_BEND:
        if (sink && sink->pitch_bend && lmid_source_audible(si, solo_m))
            sink->pitch_bend(s->dst_mode, s->dst_idx, out_ch, ev->val14);
        break;

    case UL_LMID_EV_CH_AT:
        if (sink && sink->aftertouch && lmid_source_audible(si, solo_m))
            sink->aftertouch(s->dst_mode, s->dst_idx, out_ch, ev->d1);
        break;

    case UL_LMID_EV_POLY_AT:
        if (sink && sink->poly_at && lmid_source_audible(si, solo_m)) {
            uint8_t out_n = lmid_transpose_note(ev->d1, s->transpose);
            sink->poly_at(s->dst_mode, s->dst_idx, out_ch, out_n, ev->d2);
        }
        break;

    default:
        break;
    }
}

static void lmid_emit_until(uint32_t max_tick, int inclusive, const ul_lmid_sink_t *sink, uint16_t solo_m)
{
    while (ul_lmid.ev_cursor < ul_lmid.ev_count) {
        const ul_lmid_ev_t *ev = &ul_lmid.events[ul_lmid.ev_cursor];
        if (inclusive ? (ev->tick > max_tick) : (ev->tick >= max_tick))
            break;
        lmid_dispatch_event(ev, sink, solo_m);
        ul_lmid.ev_cursor++;
    }
}

static void ul_lmid_process_block(uint32_t sample_rate, uint32_t nsamples, const ul_lmid_sink_t *sink)
{
    double rem_sec;
    uint16_t solo_m;
    uint32_t guard = 0u;

    if (sink) {
        ul_lmid.cached_sink = *sink;
        ul_lmid.has_cached_sink = 1u;
    }
    sink = lmid_active_sink(sink);

    if (!ul_lmid.loaded || ul_lmid.state != UL_LMID_PLAYING || sample_rate == 0u || nsamples == 0u)
        return;

    {
        uint32_t ai;
        for (ai = 0u; ai < UL_LMID_MAX_SOURCES; ai++)
            if (ul_lmid.src_act_ttl[ai] > 0u)
                ul_lmid.src_act_ttl[ai]--;
    }

    solo_m = lmid_solo_mask();
    rem_sec = (double)nsamples / (double)sample_rate;

    /* Emit events at or behind initial cursor tick (e.g., tick 0 at start) */
    lmid_emit_until((uint32_t)ul_lmid.cur_tick_f, 1, sink, solo_m);

    while (rem_sec > 1e-12 && ul_lmid.state == UL_LMID_PLAYING && guard++ < 128u) {
        uint32_t cur_t = (uint32_t)ul_lmid.cur_tick_f;
        uint32_t tidx = lmid_find_tempo_idx(cur_t);
        uint32_t us_q = (ul_lmid.tempo_count > 0u) ? ul_lmid.tempo_map[tidx].us_per_quarter : UL_LMID_DEFAULT_TEMPO;
        double tps = ul_lmid.smpte_mode
                   ? ul_lmid.smpte_tps
                   : (((double)ul_lmid.ppqn * 1000000.0) / (double)us_q);
        double next_boundary = 0.0;
        int boundary_kind = 0; /* 0=none, 1=tempo_change, 2=loop_wrap, 3=song_end */

        if (tps <= 0.0) break;

        /* Check next tempo change boundary */
        if (!ul_lmid.smpte_mode && (tidx + 1u) < ul_lmid.tempo_count) {
            next_boundary = (double)ul_lmid.tempo_map[tidx + 1u].tick;
            boundary_kind = 1;
        }

        /* Check loop end boundary */
        if (ul_lmid.loop_enabled && ul_lmid.loop_end_tick > ul_lmid.loop_start_tick) {
            double loop_end_d = (double)ul_lmid.loop_end_tick;
            if (boundary_kind == 0 || loop_end_d <= next_boundary) {
                next_boundary = loop_end_d;
                boundary_kind = 2;
            }
        } else if (ul_lmid.total_ticks > 0u) {
            double song_end_d = (double)ul_lmid.total_ticks;
            if (boundary_kind == 0 || song_end_d <= next_boundary) {
                next_boundary = song_end_d;
                boundary_kind = 3;
            }
        }

        if (boundary_kind != 0) {
            double dist_ticks = next_boundary - ul_lmid.cur_tick_f;
            double dt = (dist_ticks > 0.0) ? (dist_ticks / tps) : 0.0;
            if (dt <= rem_sec + 1e-12) {
                rem_sec -= dt;
                if (rem_sec < 0.0) rem_sec = 0.0;

                if (boundary_kind == 2) {
                    /* Loop wrap: emit strictly < loop_end_tick, flush held notes, jump to loop_start_tick */
                    lmid_emit_until(ul_lmid.loop_end_tick, 0, sink, solo_m);
                    lmid_flush_all(sink);
                    ul_lmid.cur_tick_f = (double)ul_lmid.loop_start_tick;
                    ul_lmid.ev_cursor  = lmid_lower_bound_tick(ul_lmid.loop_start_tick);
                    lmid_chase_state(ul_lmid.loop_start_tick, sink, solo_m);
                    lmid_emit_until(ul_lmid.loop_start_tick, 1, sink, solo_m);
                    continue;
                } else if (boundary_kind == 3) {
                    /* Song end: emit <= total_ticks, flush trailing active notes, stop */
                    ul_lmid.cur_tick_f = next_boundary;
                    lmid_emit_until(ul_lmid.total_ticks, 1, sink, solo_m);
                    lmid_flush_all(sink);
                    ul_lmid.state = UL_LMID_STOPPED;
                    break;
                } else {
                    /* Tempo change boundary */
                    ul_lmid.cur_tick_f = next_boundary;
                    lmid_emit_until((uint32_t)next_boundary, 1, sink, solo_m);
                    continue;
                }
            }
        }

        /* Advance within current tempo segment */
        ul_lmid.cur_tick_f += rem_sec * tps;
        rem_sec = 0.0;
        lmid_emit_until((uint32_t)ul_lmid.cur_tick_f, 1, sink, solo_m);

        /* If no total_ticks (e.g. empty file) and cursor exhausted */
        if (!ul_lmid.loop_enabled && ul_lmid.total_ticks == 0u && ul_lmid.ev_cursor >= ul_lmid.ev_count) {
            lmid_flush_all(sink);
            ul_lmid.state = UL_LMID_STOPPED;
        }
    }
}

static void ul_lmid_get_status(ul_lmid_status_t *out)
{
    uint32_t cur_t, tidx, us_q;
    if (!out) return;
    memset(out, 0, sizeof(*out));
    out->loaded       = ul_lmid.loaded;
    out->state        = ul_lmid.state;
    out->format       = ul_lmid.format;
    out->num_sources  = ul_lmid.num_sources;
    out->loop_enabled = ul_lmid.loop_enabled;
    out->oom          = ul_lmid.oom;
    out->ppqn         = ul_lmid.ppqn;
    out->raw_tracks   = ul_lmid.raw_tracks;
    out->total_ticks  = ul_lmid.total_ticks;
    out->total_bars   = ul_lmid.total_bars;
    out->loop_start_bar  = ul_lmid.loop_start_bar;
    out->loop_end_bar    = ul_lmid.loop_end_bar;
    out->loop_start_tick = ul_lmid.loop_start_tick;
    out->loop_end_tick   = ul_lmid.loop_end_tick;
    out->total_events = ul_lmid.ev_count;
    out->ev_cursor    = ul_lmid.ev_cursor;

    cur_t = (uint32_t)ul_lmid.cur_tick_f;
    out->cur_tick = cur_t;
    lmid_tick_to_bar_beat(cur_t, &out->cur_bar, &out->cur_beat, &out->ts_num, &out->ts_den);

    tidx = lmid_find_tempo_idx(cur_t);
    us_q = (ul_lmid.tempo_count > 0u) ? ul_lmid.tempo_map[tidx].us_per_quarter : UL_LMID_DEFAULT_TEMPO;
    out->cur_tempo_us = us_q;
    out->cur_bpm_x10  = (600000000u + us_q / 2u) / us_q;
    out->active_notes_count = lmid_count_active_notes();
}

/* ------------------------ EXTRACT A-B -> STEP ---------------------------- */

typedef struct {
    uint8_t  n;
    uint8_t  notes[8];
    uint8_t  vels[8];
    uint16_t durs[8];
} lmid_step_bucket_t;

static uint32_t lmid_quant_tps(uint16_t ppqn, uint32_t qdiv)
{
    uint32_t q = ppqn ? (uint32_t)ppqn : UL_LMID_PPQN_DEFAULT;
    if (qdiv == 0u) return q;
    if (qdiv == 1u) return (q / 2u) ? (q / 2u) : 1u;
    if (qdiv == 3u) return (q / 8u) ? (q / 8u) : 1u;
    return (q / 4u) ? (q / 4u) : 1u; /* 1/16 default */
}

static int ul_lmid_extract_to_steps(uint32_t src_idx, uint32_t start_bar, uint32_t end_bar,
                                    step_t *dst_steps, uint32_t max_steps, uint32_t quant_div,
                                    uint16_t *out_slen, uint16_t *out_notes)
{
    uint32_t tick_a, tick_b, tps, span_steps, s, i;
    uint16_t nnotes = 0u;
    uint8_t  is_drum;
    int8_t   tr;
    lmid_step_bucket_t *buckets = NULL;
    uint16_t *step_max_dur = NULL;

    if (out_slen)  *out_slen  = 0u;
    if (out_notes) *out_notes = 0u;

    if (!ul_lmid.loaded || src_idx >= ul_lmid.num_sources || !dst_steps || max_steps == 0u || end_bar <= start_bar)
        return -1;
    if (max_steps > 1024u)
        max_steps = 1024u;

    for (s = 0u; s < max_steps; s++) {
        memset(&dst_steps[s], 0, sizeof(step_t));
        dst_steps[s].time = ST_REST;
    }

    tick_a = lmid_bar_to_tick(start_bar);
    tick_b = lmid_bar_to_tick(end_bar);
    if (tick_b <= tick_a)
        return -1;

    tps = lmid_quant_tps(ul_lmid.ppqn, quant_div);
    span_steps = (tick_b - tick_a + tps - 1u) / tps;
    if (span_steps > max_steps) span_steps = max_steps;
    if (span_steps == 0u) return -1;

    buckets = (lmid_step_bucket_t *)lmid_calloc((size_t)span_steps, sizeof(lmid_step_bucket_t));
    step_max_dur = (uint16_t *)lmid_calloc((size_t)span_steps, sizeof(uint16_t));
    if (!buckets || !step_max_dur) {
        lmid_free(buckets);
        lmid_free(step_max_dur);
        return -2;
    }

    is_drum = ul_lmid.sources[src_idx].is_drum;
    tr      = ul_lmid.sources[src_idx].transpose;

    /* Pair NoteOn events in [tick_a, tick_b) with their corresponding NoteOff */
    for (i = 0u; i < ul_lmid.ev_count; i++) {
        const ul_lmid_ev_t *ev = &ul_lmid.events[i];
        uint32_t dur_ticks = tps, j;
        uint32_t rel_tick, step_idx, dur_steps;
        uint8_t note_t;

        if (ev->src_idx != src_idx || ev->type != UL_LMID_EV_NOTE_ON)
            continue;
        if (ev->tick < tick_a || ev->tick >= tick_b)
            continue;

        /* Find matching NoteOff */
        for (j = i + 1u; j < ul_lmid.ev_count; j++) {
            const ul_lmid_ev_t *ev2 = &ul_lmid.events[j];
            if (ev2->src_idx != src_idx || ev2->ch != ev->ch || ev2->d1 != ev->d1)
                continue;
            if (ev2->type == UL_LMID_EV_NOTE_OFF || ev2->type == UL_LMID_EV_NOTE_ON) {
                dur_ticks = (ev2->tick > ev->tick) ? (ev2->tick - ev->tick) : 1u;
                break;
            }
        }
        if (ev->tick + dur_ticks > tick_b)
            dur_ticks = tick_b - ev->tick;

        rel_tick = ev->tick - tick_a;
        step_idx = (rel_tick + tps / 2u) / tps;
        if (step_idx >= span_steps)
            continue;

        dur_steps = (dur_ticks + tps / 2u) / tps;
        if (dur_steps < 1u) dur_steps = 1u;
        if (dur_steps > span_steps - step_idx) dur_steps = span_steps - step_idx;

        note_t = lmid_transpose_note(ev->d1, tr);

        if (is_drum) {
            uint32_t lane = lmid_drum_lane(note_t);
            dst_steps[step_idx].time = ST_NOTE;
            dst_steps[step_idx].hit |= (uint8_t)(1u << lane);
            if (ev->d2 >= 112u)
                dst_steps[step_idx].acc |= (uint8_t)(1u << lane);
            if (ev->d2 > step_vel(&dst_steps[step_idx]))
                step_set_vel(&dst_steps[step_idx], ev->d2);
            nnotes++;
        } else {
            lmid_step_bucket_t *b = &buckets[step_idx];
            uint8_t k, found = 0u;
            for (k = 0u; k < b->n; k++) {
                if (b->notes[k] == note_t) {
                    found = 1u;
                    if (ev->d2 > b->vels[k]) b->vels[k] = ev->d2;
                    if (dur_steps > b->durs[k]) b->durs[k] = (uint16_t)dur_steps;
                    break;
                }
            }
            if (!found) {
                if (b->n < 8u) {
                    k = b->n++;
                    b->notes[k] = note_t;
                    b->vels[k]  = ev->d2;
                    b->durs[k]  = (uint16_t)dur_steps;
                } else {
                    /* Preserve lowest bass & highest melody; replace softest inner note */
                    uint8_t min_p = 127u, max_p = 0u, rep = 0u, min_v = 255u;
                    for (k = 0u; k < 8u; k++) {
                        if (b->notes[k] < min_p) min_p = b->notes[k];
                        if (b->notes[k] > max_p) max_p = b->notes[k];
                    }
                    for (k = 0u; k < 8u; k++) {
                        if (b->notes[k] == min_p || b->notes[k] == max_p) continue;
                        if (b->vels[k] < min_v) { min_v = b->vels[k]; rep = k; }
                    }
                    if (note_t < min_p || note_t > max_p || ev->d2 >= min_v) {
                        b->notes[rep] = note_t;
                        b->vels[rep]  = ev->d2;
                        b->durs[rep]  = (uint16_t)dur_steps;
                    }
                }
                nnotes++;
            }
        }
    }

    if (!is_drum) {
        /* Pass 1: select up to 4 voices per step (low + high + loudest inner), sorted ascending */
        for (s = 0u; s < span_steps; s++) {
            const lmid_step_bucket_t *b = &buckets[s];
            uint8_t kept[4], kn = 0u, k, j, max_v = 0u;
            if (b->n == 0u) continue;

            if (b->n <= 4u) {
                for (k = 0u; k < b->n; k++) kept[kn++] = k;
            } else {
                uint8_t lo = 0u, hi = 0u, used_m = 0u;
                for (k = 1u; k < b->n; k++) {
                    if (b->notes[k] < b->notes[lo]) lo = k;
                    if (b->notes[k] > b->notes[hi]) hi = k;
                }
                kept[kn++] = lo;
                used_m |= (uint8_t)(1u << lo);
                if (hi != lo) {
                    kept[kn++] = hi;
                    used_m |= (uint8_t)(1u << hi);
                }
                while (kn < 4u) {
                    int32_t best = -1;
                    uint8_t bv = 0u;
                    for (k = 0u; k < b->n; k++) {
                        if ((used_m >> k) & 1u) continue;
                        if (best < 0 || b->vels[k] > bv) {
                            best = (int32_t)k;
                            bv = b->vels[k];
                        }
                    }
                    if (best < 0) break;
                    kept[kn++] = (uint8_t)best;
                    used_m |= (uint8_t)(1u << (uint8_t)best);
                }
            }

            for (k = 0u; k < kn; k++) {
                dst_steps[s].note[k] = b->notes[kept[k]];
                if (b->vels[kept[k]] > max_v) max_v = b->vels[kept[k]];
                if (b->durs[kept[k]] > step_max_dur[s]) step_max_dur[s] = b->durs[kept[k]];
            }
            for (k = 1u; k < kn; k++) {
                uint8_t key = dst_steps[s].note[k];
                j = k;
                while (j > 0u && dst_steps[s].note[j - 1u] > key) {
                    dst_steps[s].note[j] = dst_steps[s].note[j - 1u];
                    j--;
                }
                dst_steps[s].note[j] = key;
            }
            dst_steps[s].n = kn;
            dst_steps[s].time = ST_NOTE;
            step_set_vel(&dst_steps[s], max_v ? max_v : 96u);
            if (max_v >= 112u)
                dst_steps[s].flags |= SF_ACCENT;
        }

        /* Pass 2: extend ST_TIE for sustained durations */
        for (s = 0u; s < span_steps; s++) {
            uint32_t d = step_max_dur[s], k;
            if (dst_steps[s].time != ST_NOTE || d <= 1u) continue;
            for (k = 1u; k < d && (s + k) < span_steps; k++) {
                if (dst_steps[s + k].time == ST_NOTE)
                    break;
                dst_steps[s + k].time = ST_TIE;
            }
        }
    }

    lmid_free(buckets);
    lmid_free(step_max_dur);

    if (out_slen)  *out_slen  = (uint16_t)(nnotes ? span_steps : 0u);
    if (out_notes) *out_notes = nnotes;
    return 0;
}

/* ------------------------ ED_CRV op 92 Handler --------------------------- */

static uint32_t lmid_unpack7(const uint8_t *a, uint32_t na, uint8_t *out, uint32_t max)
{
    uint32_t n = 0u;
    while (na && n < max) {
        uint32_t m = *a++, j;
        uint32_t k;
        na--;
        k = na > 7u ? 7u : na;
        if (!k || n + k > max || (m >> k))
            return 0u;
        for (j = 0u; j < k; j++, na--)
            out[n++] = (uint8_t)(*a++ | (((m >> j) & 1u) << 7));
    }
    return na ? 0u : n;
}

static void lmid_emit_u14(void (*emit_b)(uint8_t), uint32_t v)
{
    emit_b((uint8_t)(v & 0x7Fu));
    emit_b((uint8_t)((v >> 7) & 0x7Fu));
}

static void lmid_emit_u28(void (*emit_b)(uint8_t), uint32_t v)
{
    emit_b((uint8_t)(v & 0x7Fu));
    emit_b((uint8_t)((v >> 7) & 0x7Fu));
    emit_b((uint8_t)((v >> 14) & 0x7Fu));
    emit_b((uint8_t)((v >> 21) & 0x7Fu));
}

static int ul_lmid_crv_handle(const uint8_t *a, uint32_t n, void (*emit_b)(uint8_t))
{
    uint32_t sub;
    if (!emit_b) return 0;
    sub = (a && n >= 2u) ? a[1] : 127u;

    switch (sub) {
    case 0u: { /* get_status */
        ul_lmid_status_t st;
        ul_lmid_get_status(&st);
        emit_b(92u);
        emit_b(0u);
        emit_b(st.loaded & 1u);
        emit_b(st.state & 0x7Fu);
        emit_b(st.format & 0x7Fu);
        emit_b(st.num_sources & 0x7Fu);
        emit_b(st.loop_enabled & 1u);
        emit_b(st.ts_num & 0x7Fu);
        emit_b(st.ts_den & 0x7Fu);
        lmid_emit_u14(emit_b, st.ppqn);
        lmid_emit_u14(emit_b, st.cur_bar);
        lmid_emit_u14(emit_b, st.total_bars);
        emit_b(st.cur_beat & 0x7Fu);
        lmid_emit_u14(emit_b, st.cur_bpm_x10);
        lmid_emit_u14(emit_b, st.loop_start_bar);
        lmid_emit_u14(emit_b, st.loop_end_bar);
        lmid_emit_u28(emit_b, st.cur_tick);
        lmid_emit_u28(emit_b, st.total_ticks);
        return 1;
    }

    case 1u: { /* transport: [92, 1, cmd(0=stop,1=play,2=pause)] */
        uint32_t cmd = n >= 3u ? a[2] : 127u;
        uint8_t rc = 0u;
        if (cmd == 0u) ul_lmid_stop();
        else if (cmd == 1u) ul_lmid_play();
        else if (cmd == 2u) ul_lmid_pause();
        else rc = 1u;
        emit_b(92u);
        emit_b(1u);
        emit_b(rc);
        emit_b(ul_lmid.state & 0x7Fu);
        return 1;
    }

    case 2u: { /* seek_bar: [92, 2, bar_lo7, bar_hi7] */
        uint32_t bar = 0u;
        uint8_t rc = 0u;
        ul_lmid_status_t st;
        if (n >= 4u) bar = (uint32_t)(a[2] & 0x7Fu) | ((uint32_t)(a[3] & 0x7Fu) << 7);
        else if (n == 3u) bar = (uint32_t)(a[2] & 0x7Fu);
        else rc = 1u;
        if (rc == 0u) {
            if (!ul_lmid.loaded) rc = 1u;
            else ul_lmid_seek_bar(bar);
        }
        ul_lmid_get_status(&st);
        emit_b(92u);
        emit_b(2u);
        emit_b(rc);
        lmid_emit_u14(emit_b, st.cur_bar);
        return 1;
    }

    case 3u: { /* set_loop: [92, 3, enabled, start_lo7, start_hi7, end_lo7, end_hi7] */
        uint8_t rc = 0u;
        if (n < 7u) {
            rc = 1u;
        } else {
            uint8_t en = a[2] ? 1u : 0u;
            uint32_t sb = (uint32_t)(a[3] & 0x7Fu) | ((uint32_t)(a[4] & 0x7Fu) << 7);
            uint32_t eb = (uint32_t)(a[5] & 0x7Fu) | ((uint32_t)(a[6] & 0x7Fu) << 7);
            ul_lmid_set_loop(en, sb, eb);
        }
        emit_b(92u);
        emit_b(3u);
        emit_b(rc);
        emit_b(ul_lmid.loop_enabled & 1u);
        lmid_emit_u14(emit_b, ul_lmid.loop_start_bar);
        lmid_emit_u14(emit_b, ul_lmid.loop_end_bar);
        return 1;
    }

    case 4u: { /* set_route: [92, 4, src_idx, dst_mode, dst_idx, mute, solo, transpose_p24, ch_remap] */
        uint8_t rc = 0u;
        uint32_t si = n >= 3u ? a[2] : 255u;
        if (n < 7u || si >= UL_LMID_MAX_SOURCES) {
            rc = 1u;
        } else {
            int8_t tr = (n >= 8u) ? (int8_t)((int32_t)(a[7] & 0x7Fu) - 24) : ul_lmid.sources[si].transpose;
            uint8_t ch_r = (n >= 9u) ? (uint8_t)(a[8] & 0x0Fu) : ul_lmid.sources[si].ch_remap;
            if (ul_lmid_set_route(si, a[3], a[4], a[5], a[6], tr, ch_r) != 0)
                rc = 1u;
        }
        emit_b(92u);
        emit_b(4u);
        emit_b(rc);
        emit_b((uint8_t)(si < UL_LMID_MAX_SOURCES ? si : 0u));
        return 1;
    }

    case 5u: { /* get_track_info: [92, 5, src_idx] */
        uint32_t si = n >= 3u ? a[2] : 255u;
        ul_lmid_source_t s;
        uint8_t rc = (ul_lmid_get_source(si, &s) == 0) ? 0u : 1u;
        uint32_t k;
        if (rc != 0u) memset(&s, 0, sizeof(s));
        emit_b(92u);
        emit_b(5u);
        emit_b(rc);
        emit_b((uint8_t)(si & 0x7Fu));
        emit_b(s.used & 1u);
        emit_b(s.dst_mode & 0x7Fu);
        emit_b(s.dst_idx & 0x7Fu);
        emit_b(s.mute & 1u);
        emit_b(s.solo & 1u);
        emit_b((uint8_t)((s.transpose + 24) & 0x7Fu));
        emit_b(s.ch_remap & 0x7Fu);
        emit_b(s.program & 0x7Fu);
        emit_b(s.is_drum & 1u);
        emit_b(s.primary_ch & 0x7Fu);
        lmid_emit_u28(emit_b, s.note_count);
        for (k = 0u; k < UL_LMID_NAME_LEN && s.name[k]; k++)
            emit_b((uint8_t)s.name[k] & 0x7Fu);
        emit_b(0u);
        return 1;
    }

    case 6u: { /* upload: [92, 6, act(0=begin,1=chunk,2=commit), ...] */
        uint32_t act = n >= 3u ? a[2] : 127u;
        if (act == 0u) {
            uint32_t sz = (n >= 7u)
                        ? ((uint32_t)(a[3] & 0x7Fu) | ((uint32_t)(a[4] & 0x7Fu) << 7) |
                           ((uint32_t)(a[5] & 0x7Fu) << 14) | ((uint32_t)(a[6] & 0x7Fu) << 21))
                        : 0u;
            uint8_t rc = (ul_lmid_upload_begin(sz) == 0) ? 0u : 1u;
            emit_b(92u);
            emit_b(6u);
            emit_b(0u);
            emit_b(rc);
            return 1;
        }
        if (act == 1u) {
            uint32_t seq = (n >= 5u) ? ((uint32_t)(a[3] & 0x7Fu) | ((uint32_t)(a[4] & 0x7Fu) << 7)) : 0u;
            uint32_t rlen = (n >= 7u) ? ((uint32_t)(a[5] & 0x7Fu) | ((uint32_t)(a[6] & 0x7Fu) << 7)) : 0u;
            uint8_t tmp[256];
            uint8_t rc = 0u;
            if (n < 7u || rlen == 0u || rlen > sizeof(tmp) ||
                lmid_unpack7(a + 7u, n - 7u, tmp, rlen) != rlen ||
                ul_lmid_upload_chunk(seq, tmp, rlen) != 0) {
                rc = 1u;
            }
            emit_b(92u);
            emit_b(6u);
            emit_b(1u);
            emit_b(rc);
            lmid_emit_u14(emit_b, seq);
            lmid_emit_u28(emit_b, ul_lmid.upload_len);
            return 1;
        }
        if (act == 2u) {
            uint8_t rc = (ul_lmid_upload_commit() == 0) ? 0u : 1u;
            emit_b(92u);
            emit_b(6u);
            emit_b(2u);
            emit_b(rc);
            emit_b(ul_lmid.num_sources & 0x7Fu);
            lmid_emit_u14(emit_b, ul_lmid.total_bars);
            return 1;
        }
        emit_b(92u);
        emit_b(6u);
        emit_b((uint8_t)(act & 0x7Fu));
        emit_b(1u);
        return 1;
    }

    case 7u: { /* extract_ab_to_step: [92, 7, src_idx, start_lo, start_hi, end_lo, end_hi, dst_trk, qdiv] */
        uint8_t rc = 0u;
        uint16_t out_slen = 0u, out_notes = 0u;
        uint32_t si = n >= 3u ? a[2] : 0u;
        uint32_t dst_trk = n >= 8u ? a[7] : 0u;
        uint32_t qdiv = n >= 9u ? a[8] : 2u;
        if (n < 7u) {
            rc = 1u;
        } else {
            uint32_t sb = (uint32_t)(a[3] & 0x7Fu) | ((uint32_t)(a[4] & 0x7Fu) << 7);
            uint32_t eb = (uint32_t)(a[5] & 0x7Fu) | ((uint32_t)(a[6] & 0x7Fu) << 7);
            step_t *tmp_steps = (step_t *)lmid_malloc(1024u * sizeof(step_t));
            if (!tmp_steps) {
                rc = 1u;
            } else {
                if (ul_lmid_extract_to_steps(si, sb, eb, tmp_steps, 1024u, qdiv, &out_slen, &out_notes) != 0) {
                    rc = 1u;
                } else if (ul_lmid.step_apply_cb) {
                    ul_lmid.step_apply_cb(dst_trk, tmp_steps, out_slen, out_notes, qdiv);
                }
                lmid_free(tmp_steps);
            }
        }
        emit_b(92u);
        emit_b(7u);
        emit_b(rc);
        emit_b((uint8_t)(si & 0x7Fu));
        emit_b((uint8_t)(dst_trk & 0x7Fu));
        lmid_emit_u14(emit_b, out_slen);
        lmid_emit_u14(emit_b, out_notes);
        return 1;
    }

    case 8u: /* unload */
        ul_lmid_unload();
        emit_b(92u);
        emit_b(8u);
        emit_b(0u);
        return 1;

    case 10u: { /* v5.41 batch track-mix: [92, 10, action(0=ALL,1=SOLO_EXCL,2=SOLO_MULTI,3=MUTE_ALL,4=UNMUTE_ALL), arg] */
        uint32_t act = n >= 3u ? a[2] : 0u;
        uint32_t arg = n >= 4u ? a[3] : 0u;
        uint8_t rc = 0u;
        uint16_t mm = 0u, sm = 0u;
        uint32_t i;
        if (act == 0u) ul_lmid_all_on();
        else if (act == 1u) ul_lmid_solo_exclusive(arg);
        else if (act == 2u) ul_lmid_solo_multi_toggle(arg);
        else if (act == 3u) ul_lmid_mute_all();
        else if (act == 4u) ul_lmid_unmute_all();
        else rc = 1u;
        for (i = 0u; i < UL_LMID_MAX_SOURCES; i++) {
            if (ul_lmid.sources[i].mute) mm |= (uint16_t)(1u << i);
            if (ul_lmid.sources[i].solo) sm |= (uint16_t)(1u << i);
        }
        emit_b(92u);
        emit_b(10u);
        emit_b(rc);
        emit_b((uint8_t)(mm & 0x7Fu));
        emit_b((uint8_t)((mm >> 7) & 0x7Fu));
        emit_b((uint8_t)((mm >> 14) & 0x03u));
        emit_b((uint8_t)(sm & 0x7Fu));
        emit_b((uint8_t)((sm >> 7) & 0x7Fu));
        emit_b((uint8_t)((sm >> 14) & 0x03u));
        return 1;
    }

    default:
        emit_b(92u);
        emit_b((uint8_t)(sub & 0x7Fu));
        emit_b(1u);
        return 1;
    }
}

#endif /* UNLEASHED_UL_MIDI_LINEAR_C */
