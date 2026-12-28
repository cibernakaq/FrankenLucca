/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * Portable MIDI Library Manager implementation (v5.32).
 * Included from fs1_ul.c right after ul_midi_linear.c so it shares the host callbacks,
 * fs1 file pool, set_engine_of(), apply_preset_to(), and ul_lmid linear player.
 */
#ifndef UNLEASHED_UL_MIDI_LIB_C
#define UNLEASHED_UL_MIDI_LIB_C

#include "ul_midi_lib.h"

static void ul_lmid_host_ensure_bound(void);

static void ul_mlib_copy_str(char *dst, const char *src, uint32_t cap)
{
    uint32_t i = 0u;
    if (!dst || cap == 0u) return;
    if (src) {
        while (src[i] && i + 1u < cap) {
            char c = src[i];
            if (c == '\r' || c == '\n' || c == '|' || c == '\t') c = ' ';
            dst[i++] = c;
        }
    }
    dst[i] = '\0';
}

static int ul_mlib_str_ieq(const char *a, const char *b)
{
    uint32_t i = 0u;
    if (!a || !b) return 0;
    while (a[i] && b[i]) {
        char ca = a[i], cb = b[i];
        if (ca >= 'a' && ca <= 'z') ca = (char)(ca - 32);
        if (cb >= 'a' && cb <= 'z') cb = (char)(cb - 32);
        if (ca != cb) return 0;
        i++;
    }
    return a[i] == b[i];
}

static void ul_mlib_init(void)
{
    static const char *const DEF_NAMES[UL_MLIB_MAX_LISTS] = {
        "ALL", "FAVS", "LIVE 1", "LIVE 2", "LIVE 3", "ROCK", "ELECTRO", "MICRO"
    };
    uint32_t i;
    if (ul_mlib.inited) return;
    memset(&ul_mlib, 0, sizeof ul_mlib);
    ul_mlib.loaded_song = UL_MLIB_NONE;
    ul_mlib.exp_qdiv = 2u; /* 1/16 default */
    ul_mlib.exp_start_bar = 1u;
    ul_mlib.exp_end_bar = 8u;
    for (i = 0u; i < UL_MLIB_MAX_LISTS; i++)
        ul_mlib_copy_str(ul_mlib.lists[i].name, DEF_NAMES[i], UL_MLIB_LNAME_LEN);
    ul_mlib.inited = 1u;
}

static int ul_mlib_find_song(const char *name)
{
    uint32_t i;
    ul_mlib_init();
    if (!name || !name[0]) return -1;
    for (i = 0u; i < ul_mlib.song_count; i++) {
        if (ul_mlib_str_ieq(ul_mlib.songs[i], name))
            return (int)i;
    }
    return -1;
}

static int ul_mlib_add_song(const char *name)
{
    int existing;
    ul_mlib_init();
    if (!name || !name[0]) return -1;
    existing = ul_mlib_find_song(name);
    if (existing >= 0) return existing;
    if (ul_mlib.song_count >= UL_MLIB_MAX_SONGS) return -1;
    uint16_t idx = ul_mlib.song_count++;
    ul_mlib_copy_str(ul_mlib.songs[idx], name, UL_MLIB_NAME_LEN);
    return (int)idx;
}

static uint32_t ul_mlib_list_len(uint32_t list_idx)
{
    ul_mlib_init();
    if (list_idx == 0u) return ul_mlib.song_count;
    if (list_idx >= UL_MLIB_MAX_LISTS) return 0u;
    return ul_mlib.lists[list_idx].count;
}

static int ul_mlib_list_song_idx(uint32_t list_idx, uint32_t pos)
{
    ul_mlib_init();
    if (list_idx == 0u)
        return (pos < ul_mlib.song_count) ? (int)pos : -1;
    if (list_idx >= UL_MLIB_MAX_LISTS || pos >= ul_mlib.lists[list_idx].count)
        return -1;
    uint16_t si = ul_mlib.lists[list_idx].items[pos];
    return (si < ul_mlib.song_count) ? (int)si : -1;
}

static int ul_mlib_list_add(uint32_t list_idx, uint16_t song_idx)
{
    ul_mlib_init();
    if (list_idx == 0u || list_idx >= UL_MLIB_MAX_LISTS || song_idx >= ul_mlib.song_count)
        return -1;
    ul_mlib_list_t *pl = &ul_mlib.lists[list_idx];
    if (pl->count >= UL_MLIB_LIST_CAP) return -1;
    for (uint32_t i = 0u; i < pl->count; i++)
        if (pl->items[i] == song_idx) return 0; /* already present */
    pl->items[pl->count++] = song_idx;
    return 1;
}

static int ul_mlib_list_remove(uint32_t list_idx, uint32_t pos)
{
    ul_mlib_init();
    if (list_idx == 0u || list_idx >= UL_MLIB_MAX_LISTS) return -1;
    ul_mlib_list_t *pl = &ul_mlib.lists[list_idx];
    if (pos >= pl->count) return -1;
    for (uint32_t i = pos; i + 1u < pl->count; i++)
        pl->items[i] = pl->items[i + 1u];
    pl->count--;
    return 0;
}

static int ul_mlib_list_move(uint32_t list_idx, uint32_t pos, int delta)
{
    ul_mlib_init();
    if (list_idx == 0u || list_idx >= UL_MLIB_MAX_LISTS) return -1;
    ul_mlib_list_t *pl = &ul_mlib.lists[list_idx];
    if (pos >= pl->count) return -1;
    int np = (int)pos + delta;
    if (np < 0 || np >= (int)pl->count) return 0;
    uint16_t tmp = pl->items[pos];
    pl->items[pos] = pl->items[np];
    pl->items[np] = tmp;
    return 1;
}

static int ul_mlib_list_rename(uint32_t list_idx, const char *name)
{
    ul_mlib_init();
    if (list_idx == 0u || list_idx >= UL_MLIB_MAX_LISTS || !name || !name[0]) return -1;
    ul_mlib_copy_str(ul_mlib.lists[list_idx].name, name, UL_MLIB_LNAME_LEN);
    return 0;
}

/* Text format for /data/midi/_lists.flm:
 *   FLM1
 *   L|<idx>|<name>
 *   I|<idx>|<song_name> */
static uint32_t ul_mlib_serialize_lists(char *dst, uint32_t cap)
{
    uint32_t off = 0u, li, k;
    ul_mlib_init();
    if (!dst || cap < 16u) return 0u;
    off += (uint32_t)snprintf(dst + off, cap - off, "FLM1\n");
    for (li = 1u; li < UL_MLIB_MAX_LISTS && off + 32u < cap; li++) {
        ul_mlib_list_t *pl = &ul_mlib.lists[li];
        off += (uint32_t)snprintf(dst + off, cap - off, "L|%u|%s\n", (unsigned)li, pl->name);
        for (k = 0u; k < pl->count && off + 40u < cap; k++) {
            uint16_t si = pl->items[k];
            if (si < ul_mlib.song_count)
                off += (uint32_t)snprintf(dst + off, cap - off, "I|%u|%s\n", (unsigned)li, ul_mlib.songs[si]);
        }
    }
    return off;
}

static int ul_mlib_parse_lists(const char *src, uint32_t len)
{
    uint32_t pos = 0u;
    ul_mlib_init();
    if (!src || len < 4u) return -1;
    for (uint32_t li = 1u; li < UL_MLIB_MAX_LISTS; li++) ul_mlib.lists[li].count = 0u;
    while (pos < len) {
        char line[96];
        uint32_t lp = 0u;
        while (pos < len && src[pos] != '\n' && src[pos] != '\r') {
            if (lp + 1u < sizeof line) line[lp++] = src[pos];
            pos++;
        }
        line[lp] = '\0';
        while (pos < len && (src[pos] == '\n' || src[pos] == '\r')) pos++;
        if (lp >= 4u && (line[0] == 'L' || line[0] == 'I') && line[1] == '|') {
            uint32_t li = (uint32_t)(line[2] - '0');
            if (li >= 1u && li < UL_MLIB_MAX_LISTS && line[3] == '|') {
                const char *val = line + 4;
                if (line[0] == 'L') {
                    ul_mlib_copy_str(ul_mlib.lists[li].name, val, UL_MLIB_LNAME_LEN);
                } else {
                    int si = ul_mlib_add_song(val);
                    if (si >= 0) ul_mlib_list_add(li, (uint16_t)si);
                }
            }
        }
    }
    return 0;
}

/* Text format for /data/midi/<song>.fmr:
 *   FMR1
 *   S|<src>|<dst_mode>|<dst_idx>|<engine>|<preset>|<mute>|<solo>|<transpose> */
static uint32_t ul_mlib_serialize_map(char *dst, uint32_t cap)
{
    uint32_t off = 0u, s;
    ul_mlib_init();
    if (!dst || cap < 16u) return 0u;
    off += (uint32_t)snprintf(dst + off, cap - off, "FMR1\n");
    for (s = 0u; s < UL_MLIB_MAX_SRC && off + 48u < cap; s++) {
        const ul_mlib_map_entry_t *m = &ul_mlib.map[s];
        if (!m->valid) continue;
        off += (uint32_t)snprintf(dst + off, cap - off, "S|%u|%u|%u|%u|%u|%u|%u|%d\n",
                                  (unsigned)s, (unsigned)m->dst_mode, (unsigned)m->dst_idx,
                                  (unsigned)m->engine, (unsigned)m->preset,
                                  (unsigned)m->mute, (unsigned)m->solo, (int)m->transpose);
    }
    return off;
}

static int ul_mlib_parse_map(const char *src, uint32_t len)
{
    uint32_t pos = 0u;
    ul_mlib_init();
    if (!src || len < 4u) return -1;
    memset(ul_mlib.map, 0, sizeof ul_mlib.map);
    while (pos < len) {
        char line[96];
        uint32_t lp = 0u;
        while (pos < len && src[pos] != '\n' && src[pos] != '\r') {
            if (lp + 1u < sizeof line) line[lp++] = src[pos];
            pos++;
        }
        line[lp] = '\0';
        while (pos < len && (src[pos] == '\n' || src[pos] == '\r')) pos++;
        if (lp >= 10u && line[0] == 'S' && line[1] == '|') {
            unsigned s = 0, dm = 0, di = 0, eng = 0, pr = 0, mu = 0, so = 0;
            int tr = 0;
            if (sscanf(line + 2, "%u|%u|%u|%u|%u|%u|%u|%d", &s, &dm, &di, &eng, &pr, &mu, &so, &tr) == 8) {
                if (s < UL_MLIB_MAX_SRC) {
                    ul_mlib_set_map_entry(s, (uint8_t)dm, (uint8_t)di, (uint8_t)eng, (uint8_t)pr,
                                          (uint8_t)mu, (uint8_t)so, (int8_t)tr);
                }
            }
        }
    }
    return 0;
}

static void ul_mlib_set_map_entry(uint32_t src, uint8_t dst_mode, uint8_t dst_idx,
                                  uint8_t engine, uint8_t preset, uint8_t mute,
                                  uint8_t solo, int8_t transpose)
{
    ul_mlib_init();
    if (src >= UL_MLIB_MAX_SRC) return;
    ul_mlib_map_entry_t *m = &ul_mlib.map[src];
    m->dst_mode = dst_mode <= 2u ? dst_mode : 0u;
    m->dst_idx = m->dst_mode == 1u ? (dst_idx & 15u) : (dst_idx % NTRK);
    m->engine = (uint8_t)(engine % NENGINES);
    m->preset = preset;
    m->mute = mute ? 1u : 0u;
    m->solo = solo ? 1u : 0u;
    m->transpose = transpose < -24 ? -24 : (transpose > 24 ? 24 : transpose);
    m->valid = 1u;
    /* Mirror live into ul_midi_linear source routing */
    if (src < UL_LMID_MAX_SOURCES) {
        ul_lmid_set_route(src, m->dst_mode, m->dst_idx, m->mute, m->solo, m->transpose, m->dst_idx);
    }
}

/* Apply current track map engines & presets onto T1..T8 */
static void ul_mlib_apply_map_to_tracks(void)
{
    uint32_t s;
    ul_mlib_init();
    for (s = 0u; s < UL_MLIB_MAX_SRC; s++) {
        const ul_mlib_map_entry_t *m = &ul_mlib.map[s];
        if (!m->valid || m->dst_mode != UL_LMID_DST_TRK) continue;
        uint32_t ti = m->dst_idx % NTRK;
        set_engine_of(&trk[ti], m->engine);
        trk[ti].engine = trk[ti].eng_req;
        apply_preset_to(&trk[ti], m->preset);
        if (s < UL_LMID_MAX_SOURCES)
            ul_lmid_set_route(s, m->dst_mode, m->dst_idx, m->mute, m->solo, m->transpose, m->dst_idx);
    }
}

/* Export linear MIDI track(s) into the 1024-step sequencer on demand (v5.42).
 * mode: 0 = ACTIVE (soloed if any solo, else non-muted), 1 = ALL (ignore mute/solo),
 *       2 = SELECTED (only ul_mlib.ui_src -> song.sel).
 * Auto-maps GM BUS sources into free T1..T8 slots and preserves existing T1..T8
 * engines/presets unless the user explicitly customized map[s].custom_patch.
 * Note: ul_lmid_host_step_apply() calls load_begin(&trk[dst], UNDO_PAT) before writing. */
static uint32_t ul_mlib_export_to_seq_ex(uint32_t start_bar, uint32_t end_bar, uint32_t qdiv, uint32_t mode)
{
    uint32_t exported = 0u, s, nsrc, used_trk_mask = 0u, n_cand = 0u;
    uint32_t cand_src[UL_LMID_MAX_SOURCES];
    uint8_t cand_dst[UL_LMID_MAX_SOURCES];
    ul_lmid_status_t lst;
    ul_mlib_init();
    ul_lmid_host_ensure_bound();
    if (!ul_lmid.loaded) return 0u;
    ul_lmid_get_status(&lst);
    if (start_bar < 1u) start_bar = 1u;
    if (end_bar == 0u || (lst.total_bars > 0u && end_bar > lst.total_bars))
        end_bar = lst.total_bars > 0u ? lst.total_bars : start_bar;
    if (end_bar < start_bar) end_bar = start_bar;
    uint32_t sb0 = start_bar - 1u;
    uint32_t eb0 = end_bar; /* 1-based inclusive end == 0-based exclusive end */
    nsrc = ul_lmid.num_sources < UL_LMID_MAX_SOURCES ? ul_lmid.num_sources : UL_LMID_MAX_SOURCES;
    if (nsrc == 0u) return 0u;

    uint8_t any_solo = 0u;
    uint32_t solo_cnt = 0u;
    for (s = 0u; s < nsrc; s++) {
        if (ul_lmid.sources[s].solo) { any_solo = 1u; solo_cnt++; }
    }

    /* Collect candidate sources according to mode */
    for (s = 0u; s < nsrc; s++) {
        const ul_lmid_source_t *src = &ul_lmid.sources[s];
        if (!src->used) continue;
        if (mode == 2u) {
            if (s != (ul_mlib.ui_src % UL_LMID_MAX_SOURCES)) continue;
        } else if (mode == 0u) {
            if (src->dst_mode == 2u) continue;
            if (any_solo ? !src->solo : src->mute) continue;
        }
        cand_src[n_cand] = s;
        cand_dst[n_cand] = 0xFFu;
        n_cand++;
    }
    if (n_cand == 0u) return 0u;

    /* Pass 1: honor explicit UL_LMID_DST_TRK assignments (except SELECTED -> song.sel) */
    for (uint32_t ci = 0u; ci < n_cand; ci++) {
        uint32_t si = cand_src[ci];
        const ul_lmid_source_t *src = &ul_lmid.sources[si];
        if (mode == 2u) {
            uint32_t dst = song.sel % NTRK;
            cand_dst[ci] = (uint8_t)dst;
            used_trk_mask |= (1u << dst);
        } else if (n_cand == 1u && src->dst_mode == UL_LMID_DST_GM && (any_solo && solo_cnt == 1u)) {
            uint32_t dst = song.sel % NTRK;
            cand_dst[ci] = (uint8_t)dst;
            used_trk_mask |= (1u << dst);
        } else if (src->dst_mode == UL_LMID_DST_TRK) {
            uint32_t dst = src->dst_idx % NTRK;
            if (!((used_trk_mask >> dst) & 1u)) {
                cand_dst[ci] = (uint8_t)dst;
                used_trk_mask |= (1u << dst);
            }
        }
    }
    /* Pass 2: auto-map GM BUS or colliding sources into free T1..T8 slots */
    for (uint32_t ci = 0u; ci < n_cand; ci++) {
        if (cand_dst[ci] != 0xFFu) continue;
        uint32_t dst = 0xFFu;
        for (uint32_t t = 0u; t < NTRK; t++) {
            if (!((used_trk_mask >> t) & 1u)) { dst = t; break; }
        }
        if (dst == 0xFFu) continue; /* all 8 step tracks filled */
        cand_dst[ci] = (uint8_t)dst;
        used_trk_mask |= (1u << dst);
    }

    step_t *tmp = (step_t *)lmid_malloc(1024u * sizeof(step_t));
    if (!tmp) return 0u;
    for (uint32_t ci = 0u; ci < n_cand; ci++) {
        uint32_t si = cand_src[ci];
        uint32_t dst = cand_dst[ci];
        uint16_t slen = 0u, notes = 0u;
        if (dst >= NTRK) continue;
        if (ul_lmid_extract_to_steps(si, sb0, eb0, tmp, 1024u, qdiv, &slen, &notes) == 0 && notes > 0u) {
            /* Preserve existing T1..T8 engine/preset unless explicitly customized via MIDI MIX */
            if (ul_mlib.map[si].custom_patch && ul_mlib.map[si].dst_mode == UL_LMID_DST_TRK) {
                set_engine_of(&trk[dst], ul_mlib.map[si].engine);
                trk[dst].engine = trk[dst].eng_req;
                apply_preset_to(&trk[dst], ul_mlib.map[si].preset);
            }
            if (ul_lmid.step_apply_cb)
                ul_lmid.step_apply_cb(dst, tmp, slen, notes, qdiv);
            exported++;
        }
    }
    lmid_free(tmp);
    return exported;
}

static uint32_t ul_mlib_export_to_seq(uint32_t start_bar, uint32_t end_bar, uint32_t qdiv)
{
    return ul_mlib_export_to_seq_ex(start_bar, end_bar, qdiv, ul_mlib.exp_mode);
}

static uint32_t ul_mlib_max_bars_for_qdiv(uint32_t qdiv)
{
    static const uint32_t MAX_BARS[4] = { 256u, 128u, 64u, 32u }; /* 1024 / {4,8,16,32} steps per 4/4 bar */
    return MAX_BARS[qdiv & 3u];
}

/* v5.45 Option 2: Split long Linear MIDI across proj_slot[0..PROJ_SLOTS-1] & chain_config (up to 512 bars @1/16, 1024 @1/8) */
static uint32_t ul_mlib_split_to_song_chain(uint32_t qdiv, uint32_t mode)
{
    uint32_t max_bars = ul_mlib_max_bars_for_qdiv(qdiv);
    ul_lmid_status_t lst;
    uint32_t nsrc, n_cand = 0u, used_trk_mask = 0u, s;
    uint32_t cand_src[UL_LMID_MAX_SOURCES];
    uint8_t cand_dst[UL_LMID_MAX_SOURCES];
    uint32_t total_bars, sb, eb, span, nslots, sl;
    uint8_t any_solo = 0u;
    ul_mlib_init();
    ul_lmid_host_ensure_bound();
    if (!ul_lmid.loaded) return 0u;
    ul_lmid_get_status(&lst);
    total_bars = lst.total_bars > 0u ? lst.total_bars : 1u;
    sb = ul_mlib.exp_start_bar >= 1u ? (uint32_t)ul_mlib.exp_start_bar : 1u;
    eb = (ul_mlib.exp_end_bar >= sb && ul_mlib.exp_end_bar <= total_bars) ? (uint32_t)ul_mlib.exp_end_bar : total_bars;
    if (sb > total_bars) sb = 1u;
    if (eb < sb) eb = total_bars;
    span = eb - sb + 1u;
    nslots = (span + max_bars - 1u) / max_bars;
    if (nslots == 0u) nslots = 1u;
    if (nslots > PROJ_SLOTS) nslots = PROJ_SLOTS;

    nsrc = ul_lmid.num_sources < UL_LMID_MAX_SOURCES ? ul_lmid.num_sources : UL_LMID_MAX_SOURCES;
    for (s = 0u; s < nsrc; s++) if (ul_lmid.sources[s].solo) any_solo = 1u;
    for (s = 0u; s < nsrc; s++) {
        const ul_lmid_source_t *src = &ul_lmid.sources[s];
        if (!src->used) continue;
        if (mode == 2u) {
            if (s != (ul_mlib.ui_src % UL_LMID_MAX_SOURCES)) continue;
        } else if (mode == 0u) {
            if (src->dst_mode == 2u) continue;
            if (any_solo ? !src->solo : src->mute) continue;
        }
        cand_src[n_cand] = s;
        cand_dst[n_cand] = 0xFFu;
        n_cand++;
    }
    if (n_cand == 0u) return 0u;
    for (uint32_t ci = 0u; ci < n_cand; ci++) {
        const ul_lmid_source_t *src = &ul_lmid.sources[cand_src[ci]];
        if (mode == 2u) {
            uint32_t dst = song.sel % NTRK;
            cand_dst[ci] = (uint8_t)dst;
            used_trk_mask |= (1u << dst);
        } else if (src->dst_mode == UL_LMID_DST_TRK) {
            uint32_t dst = src->dst_idx % NTRK;
            if (!((used_trk_mask >> dst) & 1u)) {
                cand_dst[ci] = (uint8_t)dst;
                used_trk_mask |= (1u << dst);
            }
        }
    }
    for (uint32_t ci = 0u; ci < n_cand; ci++) {
        if (cand_dst[ci] != 0xFFu) continue;
        for (uint32_t t = 0u; t < NTRK; t++) {
            if (!((used_trk_mask >> t) & 1u)) {
                cand_dst[ci] = (uint8_t)t;
                used_trk_mask |= (1u << t);
                break;
            }
        }
    }
    chain_defaults(&chain_config);
    chain_config.count = (uint8_t)nslots;
    for (sl = 0u; sl < nslots; sl++) {
        uint32_t c_sb0 = (sb - 1u) + sl * max_bars;
        uint32_t c_eb0 = c_sb0 + max_bars;
        uint32_t sec_max_len = 16u;
        if (c_eb0 > eb) c_eb0 = eb;
        project_capture(&proj_scratch);
        for (uint32_t ti = 0u; ti < NTRK; ti++) {
            for (uint32_t k = 0u; k < NSTEP; k++) {
                memset(&proj_scratch.t[ti].step[k], 0, sizeof(step_t));
                proj_scratch.t[ti].step[k].time = ST_REST;
            }
            proj_scratch.t[ti].p[P_SDIV] = (int16_t)(qdiv == 0u ? 1 : (qdiv == 1u ? 3 : (qdiv == 3u ? 8 : 6)));
            proj_scratch.t[ti].p[P_SLEN] = 16;
        }
        for (uint32_t ci = 0u; ci < n_cand; ci++) {
            uint32_t si = cand_src[ci], dst = cand_dst[ci];
            uint16_t slen = 0u, notes = 0u;
            if (dst >= NTRK) continue;
            if (ul_lmid_extract_to_steps(si, c_sb0, c_eb0, proj_scratch.t[dst].step, 1024u, qdiv, &slen, &notes) == 0 && notes > 0u) {
                if (slen > sec_max_len) sec_max_len = slen;
                proj_scratch.t[dst].p[P_SLEN] = (int16_t)slen;
            }
        }
        if (sl + 1u < nslots) sec_max_len = (c_eb0 - c_sb0) * (1024u / max_bars);
        if (sec_max_len > NSTEP) sec_max_len = NSTEP;
        for (uint32_t ci = 0u; ci < n_cand; ci++) {
            uint32_t dst = cand_dst[ci];
            if (dst < NTRK)
                proj_scratch.t[dst].p[P_SLEN] = (int16_t)sec_max_len;
        }
        (void)proj_pack(&proj_slot[sl], &proj_scratch);
        chain_config.row[sl] = chain_row_of(sl, 1u);
    }
    chain_prepare();
    ui.force = 1;
    return nslots;
}

static int ul_mlib_str_icmp(const char *a, const char *b)
{
    uint32_t i = 0u;
    while (a[i] && b[i]) {
        int ca = (unsigned char)a[i], cb = (unsigned char)b[i];
        if (ca >= 'A' && ca <= 'Z') ca += 32;
        if (cb >= 'A' && cb <= 'Z') cb += 32;
        if (ca != cb) return ca - cb;
        i++;
    }
    return (int)(unsigned char)a[i] - (int)(unsigned char)b[i];
}

static int ul_mlib_is_midi_name(const char *nm)
{
    uint32_t nl;
    if (!nm || !nm[0]) return 0;
    nl = fs1_str_len(nm);
    if (fs1_is_ext_ci(nm, ".mid")) return 1;
    if (nl >= 5u && nm[nl - 5u] == '.' && fs1_is_ext_ci(nm, "midi")) return 1;
    return 0;
}

/* Rebuild ul_mlib.songs[] cleanly from fs1 MIDI scan (handles adds, deletes, and A-Z sort without restart) */
static void ul_mlib_sync_from_fs1(void)
{
    uint32_t i, cnt;
    ul_mlib_init();
    if (fs1.ready && fs1.available && !fs1.scanned[FS1_KIND_MIDI] && !fs1_busy()) {
        (void)fs1_start_list(FS1_KIND_MIDI);
        return;
    }
    if (!fs1.scanned[FS1_KIND_MIDI] || !fs1.available)
        return;
    if (ul_mlib.last_fs1_ver == fs1.ui_ver && ul_mlib.song_count > 0u)
        return;

    char prev_loaded[UL_MLIB_NAME_LEN];
    char prev_pl[UL_MLIB_MAX_LISTS][UL_MLIB_LIST_CAP][UL_MLIB_NAME_LEN];
    uint8_t prev_pl_cnt[UL_MLIB_MAX_LISTS];
    prev_loaded[0] = '\0';
    if (ul_mlib.loaded_song < ul_mlib.song_count)
        ul_mlib_copy_str(prev_loaded, ul_mlib.songs[ul_mlib.loaded_song], UL_MLIB_NAME_LEN);
    for (uint32_t li = 1u; li < UL_MLIB_MAX_LISTS; li++) {
        prev_pl_cnt[li] = ul_mlib.lists[li].count;
        for (uint32_t k = 0u; k < prev_pl_cnt[li] && k < UL_MLIB_LIST_CAP; k++) {
            uint16_t si = ul_mlib.lists[li].items[k];
            if (si < ul_mlib.song_count)
                ul_mlib_copy_str(prev_pl[li][k], ul_mlib.songs[si], UL_MLIB_NAME_LEN);
            else
                prev_pl[li][k][0] = '\0';
        }
    }

    ul_mlib.song_count = 0u;
    cnt = fs1.count[FS1_KIND_MIDI];
    for (i = 0u; i < cnt && i < FS1_MAX_FILES && ul_mlib.song_count < UL_MLIB_MAX_SONGS; i++) {
        const char *nm = fs1.names[FS1_KIND_MIDI][i];
        if (!ul_mlib_is_midi_name(nm)) continue;
        if (ul_mlib_find_song(nm) >= 0) continue;
        uint16_t idx = ul_mlib.song_count++;
        ul_mlib_copy_str(ul_mlib.songs[idx], nm, UL_MLIB_NAME_LEN);
    }
    /* Portable insertion sort A-Z case-insensitive */
    for (i = 1u; i < ul_mlib.song_count; i++) {
        char key[UL_MLIB_NAME_LEN];
        uint32_t j = i;
        ul_mlib_copy_str(key, ul_mlib.songs[i], UL_MLIB_NAME_LEN);
        while (j > 0u && ul_mlib_str_icmp(ul_mlib.songs[j - 1u], key) > 0) {
            ul_mlib_copy_str(ul_mlib.songs[j], ul_mlib.songs[j - 1u], UL_MLIB_NAME_LEN);
            j--;
        }
        ul_mlib_copy_str(ul_mlib.songs[j], key, UL_MLIB_NAME_LEN);
    }

    /* Restore loaded song & playlist references by filename */
    ul_mlib.loaded_song = UL_MLIB_NONE;
    if (prev_loaded[0]) {
        int found = ul_mlib_find_song(prev_loaded);
        if (found >= 0) ul_mlib.loaded_song = (uint16_t)found;
    }
    for (uint32_t li = 1u; li < UL_MLIB_MAX_LISTS; li++) {
        ul_mlib.lists[li].count = 0u;
        for (uint32_t k = 0u; k < prev_pl_cnt[li] && k < UL_MLIB_LIST_CAP; k++) {
            if (!prev_pl[li][k][0]) continue;
            int found = ul_mlib_find_song(prev_pl[li][k]);
            if (found >= 0) (void)ul_mlib_list_add(li, (uint16_t)found);
        }
    }
    uint32_t cur_len = ul_mlib_list_len(ul_mlib.cur_list);
    if (cur_len == 0u) {
        ul_mlib.cur_pos = 0u;
        ul_mlib.list_scroll = 0u;
    } else {
        if (ul_mlib.cur_pos >= cur_len) ul_mlib.cur_pos = (uint16_t)(cur_len - 1u);
        if (ul_mlib.list_scroll >= cur_len) ul_mlib.list_scroll = (uint16_t)(cur_len - 1u);
    }
    ul_mlib.last_fs1_ver = fs1.ui_ver;
}

/* ED_CRV op 92 extended subcommands (20..29) for MIDI Library Manager */
static int ul_mlib_crv_handle(const uint8_t *a, uint32_t n, void (*emit_b)(uint8_t))
{
    uint32_t sub = (a && n >= 2u) ? a[1] : 0u;
    if (sub < 20u || sub > 29u || !emit_b) return 0;
    ul_mlib_init();
    switch (sub) {
    case 20u: /* summary: [92,20] -> [92,20, song_cnt, cur_list, cur_pos, loaded_song, auto_next, exp_qdiv, sb_lo,sb_hi, eb_lo,eb_hi] */
        ul_mlib_sync_from_fs1();
        emit_b(92u); emit_b(20u);
        emit_b(ul_mlib.song_count & 127u);
        emit_b(ul_mlib.cur_list & 7u);
        emit_b(ul_mlib.cur_pos & 127u);
        emit_b(ul_mlib.loaded_song & 127u);
        emit_b(ul_mlib.auto_next & 1u);
        emit_b(ul_mlib.exp_qdiv & 3u);
        emit_b(ul_mlib.exp_start_bar & 127u);
        emit_b((ul_mlib.exp_start_bar >> 7) & 127u);
        emit_b(ul_mlib.exp_end_bar & 127u);
        emit_b((ul_mlib.exp_end_bar >> 7) & 127u);
        return 1;
    case 21u: { /* list item name: [92,21, list_idx, pos] */
        uint32_t li = n >= 3u ? a[2] : ul_mlib.cur_list;
        uint32_t pos = n >= 4u ? a[3] : 0u;
        int si = ul_mlib_list_song_idx(li, pos);
        emit_b(92u); emit_b(21u);
        emit_b((uint8_t)(li & 7u));
        emit_b((uint8_t)(ul_mlib_list_len(li) & 127u));
        emit_b((uint8_t)(si >= 0 ? (si & 127) : 127));
        if (si >= 0) {
            const char *nm = ul_mlib.songs[si];
            for (uint32_t i = 0u; nm[i] && i < 24u; i++) emit_b((uint8_t)(nm[i] & 127u));
        }
        return 1;
    }
    case 22u: { /* playlist op: [92,22, act(0=sel,1=add,2=rem,3=up,4=dn,5=autonext), list_idx, arg] */
        uint32_t act = n >= 3u ? a[2] : 0u;
        uint32_t li = (n >= 4u ? a[3] : ul_mlib.cur_list) % UL_MLIB_MAX_LISTS;
        uint32_t arg = n >= 5u ? a[4] : 0u;
        int rc = 0;
        if (act == 0u) { ul_mlib.cur_list = (uint8_t)li; ul_mlib.cur_pos = 0u; }
        else if (act == 1u) rc = ul_mlib_list_add(li, (uint8_t)arg);
        else if (act == 2u) rc = ul_mlib_list_remove(li, arg);
        else if (act == 3u) rc = ul_mlib_list_move(li, arg, -1);
        else if (act == 4u) rc = ul_mlib_list_move(li, arg, +1);
        else if (act == 5u) ul_mlib.auto_next = arg ? 1u : 0u;
        emit_b(92u); emit_b(22u); emit_b(rc >= 0 ? 1u : 0u); emit_b((uint8_t)(ul_mlib_list_len(li) & 127u));
        return 1;
    }
    case 23u: { /* set map entry: [92,23, src, dst_mode, dst_idx, eng, prst_lo, prst_hi, mute, solo, trans+24] */
        if (n >= 11u) {
            uint8_t pr = (uint8_t)((a[6] & 127u) | ((a[7] & 1u) << 7));
            int8_t tr = (int8_t)((int)a[10] - 24);
            ul_mlib_set_map_entry(a[2], a[3], a[4], a[5], pr, a[8], a[9], tr);
            if (a[2] < UL_MLIB_MAX_SRC) ul_mlib.map[a[2]].custom_patch = 1u;
        }
        emit_b(92u); emit_b(23u); emit_b(1u);
        return 1;
    }
    case 24u: { /* get map entry: [92,24, src] */
        uint32_t s = (n >= 3u ? a[2] : 0u) % UL_MLIB_MAX_SRC;
        const ul_mlib_map_entry_t *m = &ul_mlib.map[s];
        emit_b(92u); emit_b(24u); emit_b((uint8_t)s);
        emit_b(m->valid & 1u); emit_b(m->dst_mode & 3u); emit_b(m->dst_idx & 15u);
        emit_b(m->engine & 127u); emit_b(m->preset & 127u); emit_b((m->preset >> 7) & 1u);
        emit_b(m->mute & 1u); emit_b(m->solo & 1u); emit_b((uint8_t)(m->transpose + 24));
        return 1;
    }
    case 25u: /* apply current map engines/presets to T1..T8 */
        ul_mlib_apply_map_to_tracks();
        emit_b(92u); emit_b(25u); emit_b(1u);
        return 1;
    case 26u: { /* export song to step sequencer: [92,26, sb_lo, sb_hi, eb_lo, eb_hi, qdiv, mode?] (0=ACTIVE,1=ALL,2=SEL) */
        uint32_t sb = n >= 4u ? (uint32_t)(a[2] | (a[3] << 7)) : ul_mlib.exp_start_bar;
        uint32_t eb = n >= 6u ? (uint32_t)(a[4] | (a[5] << 7)) : 0u;
        uint32_t qd = n >= 7u ? (a[6] & 3u) : ul_mlib.exp_qdiv;
        uint32_t md = n >= 8u ? (a[7] & 3u) : 0u;
        if (md > 2u) md = 0u;
        if (sb < 1u) sb = 1u;
        if (eb != 0u && eb < sb) eb = sb;
        ul_mlib.exp_start_bar = (uint16_t)sb;
        if (eb > 0u) ul_mlib.exp_end_bar = (uint16_t)eb;
        ul_mlib.exp_qdiv = (uint8_t)qd;
        ul_mlib.exp_mode = (uint8_t)md;
        uint32_t ex = ul_mlib_export_to_seq_ex(sb, eb, qd, md);
        emit_b(92u); emit_b(26u); emit_b((uint8_t)(ex & 127u)); emit_b((uint8_t)(md & 3u));
        return 1;
    }
    case 27u: { /* v5.45 Option 2: split long Linear MIDI -> SONG CHAIN: [92,27, qdiv, mode?] -> [92,27, sections] */
        uint32_t qd = n >= 3u ? (a[2] & 3u) : ul_mlib.exp_qdiv;
        uint32_t md = n >= 4u ? (a[3] & 3u) : ul_mlib.exp_mode;
        if (md > 2u) md = 0u;
        ul_mlib.exp_qdiv = (uint8_t)qd;
        ul_mlib.exp_mode = (uint8_t)md;
        uint32_t sects = ul_mlib_split_to_song_chain(qd, md);
        emit_b(92u); emit_b(27u); emit_b((uint8_t)(sects & 127u)); emit_b((uint8_t)(md & 3u));
        return 1;
    }
    default:
        emit_b(92u); emit_b((uint8_t)sub); emit_b(0u);
        return 1;
    }
}

/* Native Core UI handlers for FAM_SEQ Group 9D (MIDI LIB, MIDI MIX, MIDI>SEQ) */
static void ul_mlib_ui_knob(uint32_t pg_idx, uint32_t slot, int32_t steps)
{
    ul_mlib_init();
    ul_mlib_sync_from_fs1();
    if (pg_idx == 0u) { /* MIDI LIB */
        if (slot == 0u) {
            ul_mlib.cur_list = (uint8_t)((ul_mlib.cur_list + (steps > 0 ? 1u : (UL_MLIB_MAX_LISTS - 1u))) % UL_MLIB_MAX_LISTS);
            ul_mlib.cur_pos = 0u;
        } else if (slot == 1u) {
            uint32_t len = ul_mlib_list_len(ul_mlib.cur_list);
            if (len > 0u) {
                int np = (int)ul_mlib.cur_pos + (steps > 0 ? 1 : -1);
                if (np < 0) np = 0;
                if (np >= (int)len) np = (int)len - 1;
                ul_mlib.cur_pos = (uint16_t)np;
                if (ul_mlib.cur_pos < ul_mlib.list_scroll)
                    ul_mlib.list_scroll = ul_mlib.cur_pos;
                else if (ul_mlib.cur_pos >= ul_mlib.list_scroll + 10u)
                    ul_mlib.list_scroll = (uint16_t)(ul_mlib.cur_pos - 9u);
            }
        } else if (slot == 2u) {
            if (steps > 0) {
                if (ul_lmid.state == UL_LMID_PLAYING) ul_lmid_pause();
                else ul_lmid_play();
            } else {
                ul_lmid_stop();
            }
        } else if (slot == 3u) {
            if (steps > 0) {
                int si = ul_mlib_list_song_idx(ul_mlib.cur_list, ul_mlib.cur_pos);
                if (si >= 0 && ul_mlib.cur_list == 0u) ul_mlib_list_add(1u, (uint16_t)si);
                else ul_mlib_list_move(ul_mlib.cur_list, ul_mlib.cur_pos, 1);
            } else {
                ul_mlib_list_move(ul_mlib.cur_list, ul_mlib.cur_pos, -1);
            }
        }
    } else if (pg_idx == 1u) { /* MIDI MIX */
        uint32_t s = ul_mlib.ui_src % UL_MLIB_MAX_SRC;
        ul_mlib_map_entry_t *m = &ul_mlib.map[s];
        if (!m->valid) { m->dst_mode = 0u; m->dst_idx = (uint8_t)(s % NTRK); m->engine = trk[m->dst_idx].engine; m->preset = trk[m->dst_idx].preset; m->valid = 1u; }
        if (slot == 0u) {
            int ns = (int)s + (steps > 0 ? 1 : -1);
            ul_mlib.ui_src = (uint8_t)(ns < 0 ? 0 : (ns > 15 ? 15 : ns));
        } else if (slot == 1u) {
            int d = (int)(m->dst_mode == 0u ? m->dst_idx : (m->dst_mode == 1u ? 8 : 9)) + (steps > 0 ? 1 : -1);
            if (d < 0) d = 0;
            if (d > 9) d = 9;
            if (d < 8) { m->dst_mode = 0u; m->dst_idx = (uint8_t)d; }
            else if (d == 8) { m->dst_mode = 1u; m->dst_idx = (uint8_t)(s & 15u); }
            else { m->dst_mode = 2u; }
            ul_mlib_set_map_entry(s, m->dst_mode, m->dst_idx, m->engine, m->preset, m->mute, m->solo, m->transpose);
        } else if (slot == 2u) {
            int ei = (int)m->engine + (steps > 0 ? 1 : -1);
            if (ei < 0) ei = 0;
            if (ei >= (int)NENGINES) ei = (int)NENGINES - 1;
            m->engine = (uint8_t)ei;
            m->custom_patch = 1u;
            ul_mlib_apply_map_to_tracks();
        } else if (slot == 3u) {
            int pi = (int)m->preset + (steps > 0 ? 1 : -1);
            if (pi < 0) pi = 0;
            if (pi > 255) pi = 255;
            m->preset = (uint8_t)pi;
            m->custom_patch = 1u;
            ul_mlib_apply_map_to_tracks();
        }
    } else { /* MIDI>SEQ */
        if (slot == 0u) {
            int sb = (int)ul_mlib.exp_start_bar + (steps > 0 ? 1 : -1);
            ul_mlib.exp_start_bar = (uint16_t)(sb < 1 ? 1 : (sb > 256 ? 256 : sb));
        } else if (slot == 1u) {
            int eb = (int)ul_mlib.exp_end_bar + (steps > 0 ? 1 : -1);
            ul_mlib.exp_end_bar = (uint16_t)(eb < (int)ul_mlib.exp_start_bar ? (int)ul_mlib.exp_start_bar : (eb > 256 ? 256 : eb));
        } else if (slot == 2u) {
            ul_mlib.exp_qdiv = (uint8_t)((ul_mlib.exp_qdiv + (steps > 0 ? 1u : 3u)) & 3u);
        } else if (slot == 3u && steps > 0) {
            uint32_t ex = ul_mlib_export_to_seq(ul_mlib.exp_start_bar, ul_mlib.exp_end_bar, ul_mlib.exp_qdiv);
            char msg[24];
            snprintf(msg, sizeof msg, "EXPORTED %u TRKS", (unsigned)ex);
            ui_message(msg);
        }
    }
    ui.force = 1;
}

/* v5.41: Mirror live ul_lmid mute/solo flags back into ul_mlib.map[] */
static void ul_mlib_sync_map_flags(void)
{
    uint32_t i;
    for (i = 0u; i < UL_LMID_MAX_SOURCES; i++) {
        ul_mlib.map[i].mute = ul_lmid.sources[i].mute;
        ul_mlib.map[i].solo = ul_lmid.sources[i].solo;
        ul_mlib.map[i].dst_mode = ul_lmid.sources[i].dst_mode;
        ul_mlib.map[i].dst_idx = ul_lmid.sources[i].dst_idx;
    }
}

static int ul_mlib_is_playing(void) { return ul_lmid.loaded && ul_lmid.state == UL_LMID_PLAYING; }
static int ul_mlib_is_paused(void)  { return ul_lmid.loaded && ul_lmid.state == UL_LMID_PAUSED; }

/* v5.41: Real fs1 load for the currently selected song in MIDI LIB */
static int ul_mlib_load_selected(int auto_play)
{
#if !defined(UNLEASHED_HEADLESS)
    ul_mlib_init();
    ul_mlib_sync_from_fs1();
    int si = ul_mlib_list_song_idx(ul_mlib.cur_list, ul_mlib.cur_pos);
    if (si < 0) {
        ui_message("NO MIDI FILE");
        return -1;
    }
    if (fs1_busy()) {
        ui_message("DISK BUSY");
        return -1;
    }
    ul_lmid_host_ensure_bound();
    ul_mlib.play_on_load = auto_play ? 1u : 0u;
    int rc = fs1_start_read(FS1_KIND_MIDI, ul_mlib.songs[si], fs1_on_read_done);
    if (rc > 0) {
        ul_mlib.loaded_song = (uint16_t)si;
        ui_message(auto_play ? "LOADING MIDI..." : "MIDI LOADED");
        ui.force = 1;
        return 0;
    } else {
        ul_mlib.play_on_load = 0u;
        ui_message("MIDI LOAD ERR");
        ui.force = 1;
        return rc;
    }
#else
    (void)auto_play;
    return -1;
#endif
}

static void ul_mlib_transport_btn(uint32_t action)
{
    ul_mlib_init();
    ul_mlib_sync_from_fs1();
    if (action == 0u) {
        ul_lmid_stop();
    } else if (action == 1u) {
        if (!ul_lmid.loaded) ul_mlib_load_selected(1);
        else if (ul_lmid.state == UL_LMID_PLAYING) ul_lmid_pause();
        else ul_lmid_play();
    } else if (action == 2u) {
        ul_lmid_pause();
    } else if (action == 3u) {
        if (!ul_lmid.loaded) ul_mlib_load_selected(1);
        else ul_lmid_play();
    }
#if !defined(UNLEASHED_HEADLESS)
    ui.force = 1;
#endif
}

static uint32_t ul_mlib_ui_sig(void)
{
    ul_lmid_status_t st;
    ul_mlib_init();
    ul_lmid_get_status(&st);
    uint32_t h = (uint32_t)ul_mlib.cur_list * 131u + (uint32_t)ul_mlib.cur_pos * 257u +
                 (uint32_t)ul_mlib.list_scroll * 409u + (uint32_t)ul_mlib.song_count * 1013u +
                 (uint32_t)ul_mlib.loaded_song * 31u + (uint32_t)ul_mlib.solo_multi * 521u +
                 (uint32_t)ul_mlib.src_scroll * 73u + (uint32_t)ul_mlib.ui_src * 97u +
                 (uint32_t)ul_mlib.exp_start_bar * 17u + (uint32_t)ul_mlib.exp_end_bar * 19u +
                 (uint32_t)ul_mlib.exp_qdiv * 23u + (uint32_t)st.state * 65537u +
                 (uint32_t)st.cur_bar * 977u + (uint32_t)st.cur_beat * 41u +
                 (uint32_t)st.loop_enabled * 29u + (uint32_t)ul_lmid_activity_mask() * 31337u;
    for (uint32_t i = 0u; i < UL_LMID_MAX_SOURCES; i++)
        h ^= (uint32_t)(ul_lmid.sources[i].mute | (ul_lmid.sources[i].solo << 1) |
                        (ul_lmid.sources[i].dst_mode << 2) | (ul_lmid.sources[i].dst_idx << 4)) << (i & 15u);
    return h;
}

static int ul_mlib_ui_touch(uint32_t pg_idx, int32_t rx, int32_t ry)
{
#if !defined(UNLEASHED_HEADLESS)
    int32_t w = ul_lay.scr_w > 0 ? (int32_t)ul_lay.scr_w : 800;
    int32_t gh = ul_lay.graph_h > 0 ? (int32_t)ul_lay.graph_h : 380;
    ul_lmid_status_t st;
    ul_mlib_init();
    ul_mlib_sync_from_fs1();
    ul_lmid_get_status(&st);

    if (w < 640)
        return 0;

    /* Shared HD top transport bar (y = 8..46) */
    if (ry >= 8 && ry < 46) {
        if (rx >= 12 && rx < 118) { /* PLAY / PAUSE */
            ul_mlib_transport_btn(1u);
            return 1;
        }
        if (rx >= 124 && rx < 204) { /* STOP */
            ul_mlib_transport_btn(0u);
            return 1;
        }
        if (rx >= 210 && rx < 286) { /* LOOP */
            uint8_t en = st.loop_enabled ? 0u : 1u;
            uint32_t eb = st.loop_end_bar > st.loop_start_bar ? st.loop_end_bar : (st.total_bars ? st.total_bars : 4u);
            ul_lmid_set_loop(en, st.loop_start_bar, eb);
            ui.force = 1;
            return 1;
        }
        /* Touchable seek bar on right side (x = 460 .. w-16) */
        if (rx >= 460 && rx < w - 16 && st.loaded && st.total_bars > 0u) {
            int32_t sbw = (w - 16) - 460;
            uint32_t b = (uint32_t)clamp((rx - 460) * (int32_t)st.total_bars / (sbw > 1 ? sbw : 1), 0, (int32_t)st.total_bars - 1);
            ul_lmid_seek_bar(b);
            ui.force = 1;
            return 1;
        }
        return 1;
    }

    if (pg_idx == 0u) { /* MIDI LIB */
        /* Playlist chips row (y = 56..82) */
        if (ry >= 56 && ry < 82) {
            int32_t cw = (w - 24 - 7 * 4) / 8;
            for (int32_t li = 0; li < 8; li++) {
                int32_t cx = 12 + li * (cw + 4);
                if (rx >= cx && rx < cx + cw) {
                    ul_mlib.cur_list = (uint8_t)li;
                    ul_mlib.cur_pos = 0u;
                    ui.force = 1;
                    return 1;
                }
            }
        }
        /* Song list (left 62%) */
        if (ry >= 92 && ry < gh - 12 && rx >= 12 && rx < 504) {
            uint32_t len = ul_mlib_list_len(ul_mlib.cur_list);
            int32_t row = (ry - 92) / 28;
            int32_t nrows = clamp((gh - 104) / 28, 4, 12);
            int32_t max_first = (int32_t)len > nrows ? (int32_t)len - nrows : 0;
            int32_t first = clamp((int32_t)ul_mlib.list_scroll, 0, max_first);
            uint32_t idx = (uint32_t)(first + row);
            if (row >= 0 && row < nrows && idx < len) {
                ul_mlib.cur_pos = (uint16_t)idx;
                ui.force = 1;
                return 1;
            }
        }
        /* Right action buttons: ▲ / ▼ / RESCAN + LOAD & PLAY / LOAD SONG / IMPORT -> STEP */
        if (rx >= 516 && rx < w - 12) {
            uint32_t len = ul_mlib_list_len(ul_mlib.cur_list);
            int32_t nrows = clamp((gh - 104) / 28, 4, 12);
            int32_t max_first = (int32_t)len > nrows ? (int32_t)len - nrows : 0;
            int32_t btn_w = (w - 546 - 8) / 3;
            if (ry >= gh - 188 && ry < gh - 152) {
                if (rx < 524 + btn_w) { /* ▲ PG- */
                    int32_t nf = clamp((int32_t)ul_mlib.list_scroll - (nrows > 2 ? nrows - 2 : 1), 0, max_first);
                    ul_mlib.list_scroll = (uint16_t)nf;
                    if (len > 0u) ul_mlib.cur_pos = (uint16_t)clamp((int32_t)ul_mlib.cur_pos - (nrows > 2 ? nrows - 2 : 1), 0, (int32_t)len - 1);
                    ui.force = 1;
                    return 1;
                } else if (rx < 524 + 2 * btn_w + 4) { /* ▼ PG+ */
                    int32_t nf = clamp((int32_t)ul_mlib.list_scroll + (nrows > 2 ? nrows - 2 : 1), 0, max_first);
                    ul_mlib.list_scroll = (uint16_t)nf;
                    if (len > 0u) ul_mlib.cur_pos = (uint16_t)clamp((int32_t)ul_mlib.cur_pos + (nrows > 2 ? nrows - 2 : 1), 0, (int32_t)len - 1);
                    ui.force = 1;
                    return 1;
                } else { /* RESCAN */
                    fs1.scanned[FS1_KIND_MIDI] = 0u;
                    fs1.ui_ver++;
                    ul_mlib.last_fs1_ver = 0xFFFFFFFFu;
                    if (fs1.available && !fs1_busy())
                        (void)fs1_start_list(FS1_KIND_MIDI);
                    ui_message("RESCANNING MIDI...");
                    ui.force = 1;
                    return 1;
                }
            }
            if (ry >= gh - 142 && ry < gh - 104) { /* LOAD & PLAY */
                ul_mlib.export_on_load = 0u;
                ul_mlib_load_selected(1);
                return 1;
            }
            if (ry >= gh - 96 && ry < gh - 58) { /* LOAD SONG */
                ul_mlib.export_on_load = 0u;
                ul_mlib_load_selected(0);
                return 1;
            }
            if (ry >= gh - 50 && ry < gh - 12) { /* IMPORT -> STEP (ALL) */
                int si = ul_mlib_list_song_idx(ul_mlib.cur_list, ul_mlib.cur_pos);
                if (si >= 0 && si == (int)ul_mlib.loaded_song && st.loaded) {
                    uint32_t ex = ul_mlib_export_to_seq_ex(1u, 0u, ul_mlib.exp_qdiv, 1u);
                    char msg[24];
                    snprintf(msg, sizeof msg, "IMPORTED %u TRKS", (unsigned)ex);
                    ui_message(msg);
                    ui.force = 1;
                } else {
                    ul_mlib.export_on_load = 1u;
                    if (ul_mlib_load_selected(0) != 0)
                        ul_mlib.export_on_load = 0u;
                }
                return 1;
            }
        }
    } else if (pg_idx == 1u) { /* MIDI MIX */
        /* Quick mix toolbar (y = 56..86): ALL ON | SOLO:EXCL/MLT | MUTE ALL | ->STEP ALL | ->STEP ACT | 1-8 | 9-16 */
        if (ry >= 56 && ry < 86) {
            if (rx >= 12 && rx < 86) { /* ALL ON */
                ul_lmid_all_on();
                ul_mlib_sync_map_flags();
                ui_message("MIDI: ALL TRACKS");
                ui.force = 1;
                return 1;
            }
            if (rx >= 92 && rx < 208) { /* SOLO: EXCL / MLT */
                ul_mlib.solo_multi = ul_mlib.solo_multi ? 0u : 1u;
                ui_message(ul_mlib.solo_multi ? "SOLO: MULTI" : "SOLO: EXCLUSIVE");
                ui.force = 1;
                return 1;
            }
            if (rx >= 214 && rx < 302) { /* MUTE ALL */
                ul_lmid_mute_all();
                ul_mlib_sync_map_flags();
                ui_message("MIDI: MUTE ALL");
                ui.force = 1;
                return 1;
            }
            if (rx >= 308 && rx < 422) { /* ->STEP ALL */
                if (!st.loaded) {
                    ui_message("LOAD MIDI FIRST");
                } else {
                    uint32_t ex = ul_mlib_export_to_seq_ex(1u, 0u, ul_mlib.exp_qdiv, 1u);
                    char msg[24];
                    snprintf(msg, sizeof msg, "IMPORTED %u TRKS", (unsigned)ex);
                    ui_message(msg);
                }
                ui.force = 1;
                return 1;
            }
            if (rx >= 428 && rx < 542) { /* ->STEP ACT */
                if (!st.loaded) {
                    ui_message("LOAD MIDI FIRST");
                } else {
                    uint32_t ex = ul_mlib_export_to_seq_ex(1u, 0u, ul_mlib.exp_qdiv, 0u);
                    char msg[24];
                    snprintf(msg, sizeof msg, "IMPORTED %u TRKS", (unsigned)ex);
                    ui_message(msg);
                }
                ui.force = 1;
                return 1;
            }
            if (rx >= w - 124 && rx < w - 72) { /* 1-8 */
                ul_mlib.src_scroll = ul_mlib.src_scroll >= 8u ? (uint8_t)(ul_mlib.src_scroll - 8u) : 0u;
                ui.force = 1;
                return 1;
            }
            if (rx >= w - 66 && rx < w - 12) { /* 9-16 */
                uint32_t max_sc = ul_lmid.num_sources > 8u ? (uint32_t)(ul_lmid.num_sources - 8u) : 8u;
                ul_mlib.src_scroll = (uint8_t)(ul_mlib.src_scroll + 8u <= max_sc ? ul_mlib.src_scroll + 8u : max_sc);
                ui.force = 1;
                return 1;
            }
        }
        /* Source rows (8 visible rows starting at y = 94, pitch = 34) */
        if (ry >= 94 && ry < 94 + 8 * 34) {
            int32_t r = (ry - 94) / 34;
            uint32_t s = (uint32_t)ul_mlib.src_scroll + (uint32_t)r;
            if (r >= 0 && r < 8 && s < UL_LMID_MAX_SOURCES) {
                ul_mlib.ui_src = (uint8_t)s;
                /* [M] button at x = w - 116 .. w - 68 */
                if (rx >= w - 116 && rx < w - 68) {
                    ul_lmid_source_t *src = &ul_lmid.sources[s];
                    ul_lmid_set_route(s, src->dst_mode, src->dst_idx, src->mute ? 0u : 1u, src->solo, src->transpose, src->ch_remap);
                    ul_mlib_sync_map_flags();
                } else if (rx >= w - 62 && rx < w - 14) { /* [S] button */
                    if (ul_mlib.solo_multi)
                        ul_lmid_solo_multi_toggle(s);
                    else
                        ul_lmid_solo_exclusive(s);
                    ul_mlib_sync_map_flags();
                } else if (rx >= 420 && rx < 510) { /* DEST cycle */
                    ul_lmid_source_t *src = &ul_lmid.sources[s];
                    uint8_t dm = src->dst_mode, di = src->dst_idx;
                    if (dm == 0u && di + 1u < NTRK) di++;
                    else if (dm == 0u) { dm = 1u; di = (uint8_t)(s & 15u); }
                    else if (dm == 1u) { dm = 2u; di = 0u; }
                    else { dm = 0u; di = 0u; }
                    ul_lmid_set_route(s, dm, di, src->mute, src->solo, src->transpose, src->ch_remap);
                    ul_mlib_sync_map_flags();
                }
                ui.force = 1;
                return 1;
            }
        }
    } else { /* MIDI>SEQ */
        if (ry >= 142 && ry < 172) {
            if (rx >= 18 && rx < 118) { ul_mlib.exp_mode = 1u; ui.force = 1; return 1; }
            if (rx >= 124 && rx < 224) { ul_mlib.exp_mode = 0u; ui.force = 1; return 1; }
            if (rx >= 230 && rx < 340) { ul_mlib.exp_mode = 2u; ui.force = 1; return 1; }
        }
        if (ry >= 184 && ry < 232 && rx >= 18 && rx < 340) {
            uint32_t ex = ul_mlib_export_to_seq_ex(ul_mlib.exp_start_bar, ul_mlib.exp_end_bar, ul_mlib.exp_qdiv, ul_mlib.exp_mode);
            char msg[24];
            snprintf(msg, sizeof msg, "EXPORTED %u TRKS", (unsigned)ex);
            ui_message(msg);
            ui.force = 1;
            return 1;
        }
        if (ry >= 184 && ry < 232 && rx >= 352 && rx < 650) {
            uint32_t sects = ul_mlib_split_to_song_chain(ul_mlib.exp_qdiv, ul_mlib.exp_mode);
            char msg[28];
            snprintf(msg, sizeof msg, "SPLIT %u SECTS->SONG", (unsigned)sects);
            ui_message(msg);
            ui.force = 1;
            return 1;
        }
    }
    return 1;
#else
    (void)pg_idx; (void)rx; (void)ry;
    return 0;
#endif
}

static void ul_mlib_ui_draw(uint32_t pg_idx)
{
#if !defined(UNLEASHED_HEADLESS)
    char buf[64];
    int32_t w = ul_lay.scr_w > 0 ? (int32_t)ul_lay.scr_w : 480;
    int32_t gh = ul_lay.graph_h > 0 ? (int32_t)ul_lay.graph_h : 240;
    ul_lmid_status_t st;
    ul_mlib_init();
    ul_mlib_sync_from_fs1();
    ul_lmid_get_status(&st);

    if (w >= 640) {
        /* Full 800x600 HD native MIDI Player UI (v5.41) */
        const char *st_s = st.state == UL_LMID_PLAYING ? "PAUSE" : "PLAY";
        uint16_t play_bg = st.state == UL_LMID_PLAYING ? T_WARN : T_ACCENT;
        uint16_t loop_bg = st.loop_enabled ? T_THEME : T_RAISE;
        cv_rrect(4, 2, w - 8, gh - 4, 6, T_SURF, T_BG);

        /* Shared top transport bar */
        cv_rrect(12, 8, 106, 36, 4, play_bg, T_SURF);
        cv_text_in(12, 8 + CAP_IN(S, 36), 106, &AF_S, st_s, T_INK, play_bg);

        cv_rrect(124, 8, 80, 36, 4, T_RAISE, T_SURF);
        cv_text_in(124, 8 + CAP_IN(S, 36), 80, &AF_S, "STOP", T_TEXT, T_RAISE);

        cv_rrect(210, 8, 76, 36, 4, loop_bg, T_SURF);
        cv_text_in(210, 8 + CAP_IN(S, 36), 76, &AF_S, st.loop_enabled ? "LOOP ON" : "LOOP",
                   st.loop_enabled ? T_INK : T_TEXT, loop_bg);

        snprintf(buf, sizeof buf, "B%u/%u  %u BPM",
                 (unsigned)(st.loaded ? st.cur_bar + 1u : 0u),
                 (unsigned)st.total_bars, (unsigned)(st.cur_bpm_x10 / 10u));
        cv_text_on(298, 8 + CAP_IN(S, 36), &AF_S, buf, T_TEXT, T_SURF);

        /* Seek bar */
        {
            int32_t sbx = 460, sbw = (w - 16) - sbx, sby = 20, sbh = 12;
            cv_rrect(sbx, sby, sbw, sbh, 4, T_BG, T_SURF);
            if (st.loaded && st.total_bars > 0u) {
                int32_t fw = clamp((int32_t)st.cur_bar * sbw / (int32_t)st.total_bars, 4, sbw);
                cv_rrect(sbx, sby, fw, sbh, 4, st.state == UL_LMID_PAUSED ? T_WARN : T_ACCENT, T_BG);
            }
        }
        cv_rect(12, 49, w - 24, 1, T_RAISE);

        if (pg_idx == 0u) { /* MIDI LIB */
            int32_t cw = (w - 24 - 7 * 4) / 8;
            for (uint32_t li = 0u; li < UL_MLIB_MAX_LISTS; li++) {
                int32_t cx = 12 + (int32_t)li * (cw + 4);
                int sel = (li == ul_mlib.cur_list);
                uint16_t bg = sel ? T_THEME : T_RAISE;
                cv_rrect(cx, 56, cw, 24, 3, bg, T_SURF);
                cv_text_in(cx, 56 + CAP_IN(S, 24), cw, &AF_S, ul_mlib.lists[li].name, sel ? T_INK : T_TEXT, bg);
            }
            uint32_t len = ul_mlib_list_len(ul_mlib.cur_list);
            int32_t nrows = clamp((gh - 104) / 28, 4, 12);
            int32_t max_first = (int32_t)len > nrows ? (int32_t)len - nrows : 0;
            int32_t first = clamp((int32_t)ul_mlib.list_scroll, 0, max_first);
            ul_mlib.list_scroll = (uint16_t)first;
            cv_rrect(12, 88, 492, gh - 100, 4, T_BG, T_SURF);
            if (len == 0u) {
                cv_text_on(24, 108, &AF_S,
                           (fs1.job == FS1_JOB_LIST && fs1.job_kind == FS1_KIND_MIDI)
                               ? "SCANNING /data/midi/..." : "NO .MID FILES IN /data/midi/",
                           T_DIM, T_BG);
            }
            for (int32_t r = 0; r < nrows && (uint32_t)(first + r) < len; r++) {
                uint32_t pos = (uint32_t)(first + r);
                int si = ul_mlib_list_song_idx(ul_mlib.cur_list, pos);
                int sel = (pos == ul_mlib.cur_pos);
                int loaded = (si >= 0 && si == (int)ul_mlib.loaded_song && st.loaded);
                int32_t ry = 92 + r * 28;
                uint16_t bg = sel ? T_THEME : T_BG;
                uint16_t fg = sel ? T_INK : (loaded ? T_ACCENT : T_TEXT);
                if (sel) cv_rrect(16, ry, 474, 24, 3, bg, T_BG);
                snprintf(buf, sizeof buf, "%02u %s%s", (unsigned)(pos + 1u), loaded ? "> " : "",
                         si >= 0 ? ul_mlib.songs[si] : "");
                cv_text_on(22, ry + CAP_IN(S, 24), &AF_S, buf, fg, bg);
            }
            /* Visible scrollbar when list exceeds viewport */
            if ((int32_t)len > nrows) {
                int32_t sby = 92, sbh = gh - 108;
                int32_t th = clamp(sbh * nrows / (int32_t)len, 18, sbh);
                int32_t ty = sby + (sbh - th) * first / (max_first > 0 ? max_first : 1);
                cv_rect(495, sby, 5, sbh, T_RAISE);
                cv_rrect(494, ty, 7, th, 3, T_THEME, T_RAISE);
            }
            /* Right info & buttons */
            cv_rrect(514, 88, w - 526, gh - 100, 4, T_BG, T_SURF);
            snprintf(buf, sizeof buf, "FILES: %u/%u", (unsigned)(len ? ul_mlib.cur_pos + 1u : 0u), (unsigned)len);
            cv_text_on(526, 98, &AF_S, buf, T_THEME, T_BG);
            snprintf(buf, sizeof buf, "SOURCES: %u  SMF %u", (unsigned)st.num_sources, (unsigned)st.format);
            cv_text_on(526, 122, &AF_S, buf, T_TEXT, T_BG);
            snprintf(buf, sizeof buf, "SOLO: %s", ul_mlib.solo_multi ? "MULTI" : "EXCL");
            cv_text_on(526, 146, &AF_S, buf, T_ACCENT, T_BG);
            cv_text_on(526, 168, &AF_S, "K1:LIST  K2:SONG  K3:PLAY", T_DIM, T_BG);
            {
                int32_t btn_w = (w - 546 - 8) / 3;
                cv_rrect(524, gh - 188, btn_w, 34, 4, T_RAISE, T_BG);
                cv_text_in(524, gh - 188 + CAP_IN(S, 34), btn_w, &AF_S, "PG UP", T_TEXT, T_RAISE);
                cv_rrect(524 + btn_w + 4, gh - 188, btn_w, 34, 4, T_RAISE, T_BG);
                cv_text_in(524 + btn_w + 4, gh - 188 + CAP_IN(S, 34), btn_w, &AF_S, "PG DN", T_TEXT, T_RAISE);
                cv_rrect(524 + 2 * (btn_w + 4), gh - 188, btn_w, 34, 4, T_THEME, T_BG);
                cv_text_in(524 + 2 * (btn_w + 4), gh - 188 + CAP_IN(S, 34), btn_w, &AF_S, "RESCAN", T_INK, T_THEME);
            }
            cv_rrect(524, gh - 142, w - 546, 38, 4, T_ACCENT, T_BG);
            cv_text_in(524, gh - 142 + CAP_IN(S, 38), w - 546, &AF_S, "LOAD & PLAY", T_INK, T_ACCENT);
            cv_rrect(524, gh - 96, w - 546, 38, 4, T_THEME, T_BG);
            cv_text_in(524, gh - 96 + CAP_IN(S, 38), w - 546, &AF_S, "LOAD SONG", T_INK, T_THEME);
            cv_rrect(524, gh - 50, w - 546, 38, 4, T_WARN, T_BG);
            cv_text_in(524, gh - 50 + CAP_IN(S, 38), w - 546, &AF_S, "IMPORT -> STEP", T_INK, T_WARN);
        } else if (pg_idx == 1u) { /* MIDI MIX */
            uint16_t act_m = ul_lmid_activity_mask();
            /* Quick toolbar (v5.42: + ->STEP ALL & ->STEP ACT) */
            cv_rrect(12, 56, 74, 28, 3, T_THEME, T_SURF);
            cv_text_in(12, 56 + CAP_IN(S, 28), 74, &AF_S, "ALL ON", T_INK, T_THEME);

            uint16_t sm_bg = ul_mlib.solo_multi ? T_ACCENT : T_RAISE;
            cv_rrect(92, 56, 116, 28, 3, sm_bg, T_SURF);
            cv_text_in(92, 56 + CAP_IN(S, 28), 116, &AF_S,
                       ul_mlib.solo_multi ? "SOLO: MLT" : "SOLO:EXCL",
                       ul_mlib.solo_multi ? T_INK : T_TEXT, sm_bg);

            cv_rrect(214, 56, 88, 28, 3, T_RAISE, T_SURF);
            cv_text_in(214, 56 + CAP_IN(S, 28), 88, &AF_S, "MUTE ALL", T_TEXT, T_RAISE);

            cv_rrect(308, 56, 114, 28, 3, T_ACCENT, T_SURF);
            cv_text_in(308, 56 + CAP_IN(S, 28), 114, &AF_S, "->STEP ALL", T_INK, T_ACCENT);

            cv_rrect(428, 56, 114, 28, 3, T_THEME, T_SURF);
            cv_text_in(428, 56 + CAP_IN(S, 28), 114, &AF_S, "->STEP ACT", T_INK, T_THEME);

            cv_rrect(w - 124, 56, 52, 28, 3, T_RAISE, T_SURF);
            cv_text_in(w - 124, 56 + CAP_IN(S, 28), 52, &AF_S, "1-8", T_TEXT, T_RAISE);
            cv_rrect(w - 66, 56, 54, 28, 3, T_RAISE, T_SURF);
            cv_text_in(w - 66, 56 + CAP_IN(S, 28), 54, &AF_S, "9-16", T_TEXT, T_RAISE);

            /* 8 visible source rows */
            for (uint32_t r = 0u; r < 8u; r++) {
                uint32_t s = (uint32_t)ul_mlib.src_scroll + r;
                if (s >= UL_LMID_MAX_SOURCES) break;
                const ul_lmid_source_t *src = &ul_lmid.sources[s];
                int32_t ry = 94 + (int32_t)r * 34;
                int sel = (s == ul_mlib.ui_src);
                uint16_t rbg = sel ? T_RAISE : T_BG;
                cv_rrect(12, ry, w - 24, 30, 3, rbg, T_SURF);
                /* Activity LED dot */
                cv_rect(20, ry + 11, 8, 8, ((act_m >> s) & 1u) ? T_ACCENT : (src->used ? T_MID : T_DIM));
                snprintf(buf, sizeof buf, "S%02u %s", (unsigned)(s + 1u),
                         src->used && src->name[0] ? src->name : (src->used ? "TRACK" : "---"));
                cv_text_on(36, ry + CAP_IN(S, 30), &AF_S, buf, src->used ? T_TEXT : T_DIM, rbg);
                /* Destination badge */
                if (src->dst_mode == 0u) snprintf(buf, sizeof buf, "T%u", (unsigned)(src->dst_idx + 1u));
                else if (src->dst_mode == 1u) snprintf(buf, sizeof buf, "GM %u", (unsigned)(src->dst_idx + 1u));
                else str_cpy(buf, "OFF", sizeof buf);
                cv_rrect(420, ry + 3, 90, 24, 3, src->dst_mode == 2u ? T_SURF : T_THEME, rbg);
                cv_text_in(420, ry + 3 + CAP_IN(S, 24), 90, &AF_S, buf,
                           src->dst_mode == 2u ? T_DIM : T_INK, src->dst_mode == 2u ? T_SURF : T_THEME);
                /* Engine name */
                const char *ename = ENGINES[ul_mlib.map[s].engine % NENGINES]->name;
                cv_text_on(522, ry + CAP_IN(S, 30), &AF_S, ename, T_MID, rbg);
                /* M button */
                uint16_t mbg = src->mute ? T_REC : T_SURF;
                cv_rrect(w - 116, ry + 3, 48, 24, 3, mbg, rbg);
                cv_text_in(w - 116, ry + 3 + CAP_IN(S, 24), 48, &AF_S, "M", src->mute ? T_INK : T_TEXT, mbg);
                /* S button */
                uint16_t sbg = src->solo ? T_WARN : T_SURF;
                cv_rrect(w - 62, ry + 3, 48, 24, 3, sbg, rbg);
                cv_text_in(w - 62, ry + 3 + CAP_IN(S, 24), 48, &AF_S, "S", src->solo ? T_INK : T_TEXT, sbg);
            }
        } else { /* MIDI>SEQ */
            static const char *const QN[4] = { "1/4", "1/8", "1/16", "1/32" };
            char sel_lbl[16];
            cv_text_on(18, 68, &AF_M, "EXPORT MIDI -> 1024-STEP SEQUENCER", T_THEME, T_SURF);
            snprintf(buf, sizeof buf, "BARS %u .. %u    QUANT %s",
                     (unsigned)ul_mlib.exp_start_bar, (unsigned)ul_mlib.exp_end_bar, QN[ul_mlib.exp_qdiv & 3u]);
            cv_text_on(18, 108, &AF_M, buf, T_TEXT, T_SURF);
            snprintf(sel_lbl, sizeof sel_lbl, "SEL -> T%u", (unsigned)((song.sel % NTRK) + 1u));
            cv_rrect(18, 142, 100, 30, 4, ul_mlib.exp_mode == 1u ? T_THEME : T_RAISE, T_SURF);
            cv_text_in(18, 142 + CAP_IN(S, 30), 100, &AF_S, "ALL TRKS", ul_mlib.exp_mode == 1u ? T_INK : T_TEXT, ul_mlib.exp_mode == 1u ? T_THEME : T_RAISE);
            cv_rrect(124, 142, 100, 30, 4, ul_mlib.exp_mode == 0u ? T_THEME : T_RAISE, T_SURF);
            cv_text_in(124, 142 + CAP_IN(S, 30), 100, &AF_S, "ACTIVE", ul_mlib.exp_mode == 0u ? T_INK : T_TEXT, ul_mlib.exp_mode == 0u ? T_THEME : T_RAISE);
            cv_rrect(230, 142, 110, 30, 4, ul_mlib.exp_mode == 2u ? T_THEME : T_RAISE, T_SURF);
            cv_text_in(230, 142 + CAP_IN(S, 30), 110, &AF_S, sel_lbl, ul_mlib.exp_mode == 2u ? T_INK : T_TEXT, ul_mlib.exp_mode == 2u ? T_THEME : T_RAISE);
            cv_rrect(18, 184, 322, 48, 5, T_ACCENT, T_SURF);
            cv_text_in(18, 184 + CAP_IN(S, 48), 322, &AF_S, "EXPORT -> STEP (UNDO SAFE)", T_INK, T_ACCENT);
            cv_rrect(352, 184, 298, 48, 5, T_THEME, T_SURF);
            cv_text_in(352, 184 + CAP_IN(S, 48), 298, &AF_S, "SPLIT -> SONG CHAIN", T_INK, T_THEME);
            {
                uint32_t max_b = ul_mlib_max_bars_for_qdiv(ul_mlib.exp_qdiv);
                uint32_t sb = ul_mlib.exp_start_bar >= 1u ? ul_mlib.exp_start_bar : 1u;
                uint32_t eb = (st.loaded && st.total_bars > 0u) ? st.total_bars : ul_mlib.exp_end_bar;
                uint32_t span = eb >= sb ? (eb - sb + 1u) : 0u;
                if (st.loaded && span > max_b) {
                    snprintf(buf, sizeof buf, "%u BARS > MAX %u @%s (USE 1/8 OR SPLIT->SONG)",
                             (unsigned)span, (unsigned)max_b, QN[ul_mlib.exp_qdiv & 3u]);
                    cv_text_on(18, 242, &AF_S, buf, T_WARN, T_SURF);
                }
            }
            cv_text_on(18, 266, &AF_S, "K1:START BAR   K2:END BAR   K3:QUANT   K4+:EXPORT", T_DIM, T_SURF);
        }
        return;
    }

    cv_rrect(8, 28, w - 16, 150, 6, T_SURF, T_BG);
    if (pg_idx == 0u) {
        snprintf(buf, sizeof buf, "LIST: %s (%u)", ul_mlib.lists[ul_mlib.cur_list].name, (unsigned)ul_mlib_list_len(ul_mlib.cur_list));
        cv_text_on(16, 36, &AF_M, buf, T_THEME, T_SURF);
        int si = ul_mlib_list_song_idx(ul_mlib.cur_list, ul_mlib.cur_pos);
        snprintf(buf, sizeof buf, "SONG: %s", si >= 0 ? ul_mlib.songs[si] : "(EMPTY / /data/midi)");
        cv_text_on(16, 62, &AF_M, buf, T_TEXT, T_SURF);
        const char *st_s = st.state == UL_LMID_PLAYING ? "PLAY" : (st.state == UL_LMID_PAUSED ? "PAUSE" : "STOP");
        snprintf(buf, sizeof buf, "STATE: %s  BAR %u/%u  %u BPM",
                 st_s, (unsigned)st.cur_bar, (unsigned)st.total_bars, (unsigned)(st.cur_bpm_x10 / 10u));
        cv_text_on(16, 88, &AF_S, buf, T_ACCENT, T_SURF);
        cv_text_on(16, 146, &AF_S, "K1:LIST  K2:SONG  K3:PLAY/STOP  K4:ORDER", T_DIM, T_SURF);
    } else if (pg_idx == 1u) {
        uint32_t s = ul_mlib.ui_src % UL_MLIB_MAX_SRC;
        const ul_mlib_map_entry_t *m = &ul_mlib.map[s];
        const char *ename = ENGINES[m->engine % NENGINES]->name;
        snprintf(buf, sizeof buf, "SRC S%u -> %s%u", (unsigned)(s + 1u),
                 m->dst_mode == 0u ? "T" : (m->dst_mode == 1u ? "GM" : "OFF"),
                 (unsigned)(m->dst_mode == 2u ? 0u : (m->dst_idx + 1u)));
        cv_text_on(16, 36, &AF_M, buf, T_THEME, T_SURF);
        snprintf(buf, sizeof buf, "ENG: #%u %s  PRST: %u", (unsigned)m->engine, ename, (unsigned)m->preset);
        cv_text_on(16, 66, &AF_M, buf, T_TEXT, T_SURF);
        cv_text_on(16, 146, &AF_S, "K1:SRC  K2:DEST  K3:ENG  K4:PRST", T_DIM, T_SURF);
    } else {
        static const char *const QN[4] = { "1/4", "1/8", "1/16", "1/32" };
        snprintf(buf, sizeof buf, "EXPORT MIDI -> 1024-STEP SEQ");
        cv_text_on(16, 36, &AF_M, buf, T_THEME, T_SURF);
        snprintf(buf, sizeof buf, "BARS %u..%u   QUANT %s", (unsigned)ul_mlib.exp_start_bar, (unsigned)ul_mlib.exp_end_bar, QN[ul_mlib.exp_qdiv & 3u]);
        cv_text_on(16, 68, &AF_M, buf, T_TEXT, T_SURF);
        cv_text_on(16, 146, &AF_S, "K1:START  K2:END  K3:QUANT  K4+:EXPORT", T_DIM, T_SURF);
    }
#else
    (void)pg_idx;
#endif
}

#endif /* UNLEASHED_UL_MIDI_LIB_C */
