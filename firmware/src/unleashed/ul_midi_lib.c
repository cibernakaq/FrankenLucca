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
    ul_mlib.loaded_song = 0xFFu;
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
    uint8_t idx = ul_mlib.song_count++;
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
    uint8_t si = ul_mlib.lists[list_idx].items[pos];
    return (si < ul_mlib.song_count) ? (int)si : -1;
}

static int ul_mlib_list_add(uint32_t list_idx, uint8_t song_idx)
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
    uint8_t tmp = pl->items[pos];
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
            uint8_t si = pl->items[k];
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
                    if (si >= 0) ul_mlib_list_add(li, (uint8_t)si);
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

/* Export active linear MIDI track(s) into the 1024-step sequencer on demand */
static uint32_t ul_mlib_export_to_seq(uint32_t start_bar, uint32_t end_bar, uint32_t qdiv)
{
    uint32_t exported = 0u, s;
    ul_mlib_init();
    ul_lmid_host_ensure_bound();
    if (!ul_lmid.loaded) return 0u;
    if (start_bar < 1u) start_bar = 1u;
    if (end_bar < start_bar) end_bar = start_bar;
    uint32_t sb0 = start_bar - 1u;
    uint32_t eb0 = end_bar; /* 1-based inclusive end == 0-based exclusive end */
    step_t *tmp = (step_t *)lmid_malloc(1024u * sizeof(step_t));
    if (!tmp) return 0u;
    uint8_t any_solo = 0u;
    for (s = 0u; s < UL_LMID_MAX_SOURCES && s < ul_lmid.num_sources; s++) {
        if (ul_lmid.sources[s].solo) { any_solo = 1u; break; }
    }
    for (s = 0u; s < UL_LMID_MAX_SOURCES && s < ul_lmid.num_sources; s++) {
        if (ul_lmid.sources[s].dst_mode != UL_LMID_DST_TRK) continue;
        if (any_solo ? !ul_lmid.sources[s].solo : ul_lmid.sources[s].mute) continue;
        uint32_t dst = ul_lmid.sources[s].dst_idx % NTRK;
        uint16_t slen = 0u, notes = 0u;
        if (ul_lmid_extract_to_steps(s, sb0, eb0, tmp, 1024u, qdiv, &slen, &notes) == 0 && notes > 0u) {
            if (ul_lmid.step_apply_cb)
                ul_lmid.step_apply_cb(dst, tmp, slen, notes, qdiv);
            exported++;
        }
    }
    lmid_free(tmp);
    return exported;
}

/* Scan currently loaded fs1 MIDI files into ul_mlib.songs[] */
static void ul_mlib_sync_from_fs1(void)
{
    ul_mlib_init();
    uint32_t i, cnt = fs1.count[FS1_KIND_MIDI];
    for (i = 0u; i < cnt && i < UL_MLIB_MAX_SONGS; i++) {
        const char *nm = fs1.names[FS1_KIND_MIDI][i];
        if (nm && nm[0]) ul_mlib_add_song(nm);
    }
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
    case 26u: { /* export active song to step sequencer: [92,26, sb_lo, sb_hi, eb_lo, eb_hi, qdiv] (1-based inclusive) */
        uint32_t sb = n >= 4u ? (uint32_t)(a[2] | (a[3] << 7)) : ul_mlib.exp_start_bar;
        uint32_t eb = n >= 6u ? (uint32_t)(a[4] | (a[5] << 7)) : ul_mlib.exp_end_bar;
        uint32_t qd = n >= 7u ? (a[6] & 3u) : ul_mlib.exp_qdiv;
        if (sb < 1u) sb = 1u;
        if (eb < sb) eb = sb;
        ul_mlib.exp_start_bar = (uint16_t)sb;
        ul_mlib.exp_end_bar = (uint16_t)eb;
        ul_mlib.exp_qdiv = (uint8_t)qd;
        uint32_t ex = ul_mlib_export_to_seq(sb, eb, qd);
        emit_b(92u); emit_b(26u); emit_b((uint8_t)(ex & 127u));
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
                ul_mlib.cur_pos = (uint8_t)np;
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
                if (si >= 0 && ul_mlib.cur_list == 0u) ul_mlib_list_add(1u, (uint8_t)si);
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
            ul_mlib_apply_map_to_tracks();
        } else if (slot == 3u) {
            int pi = (int)m->preset + (steps > 0 ? 1 : -1);
            if (pi < 0) pi = 0;
            if (pi > 255) pi = 255;
            m->preset = (uint8_t)pi;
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

static void ul_mlib_ui_draw(uint32_t pg_idx)
{
#if !defined(UNLEASHED_HEADLESS)
    char buf[48];
    int32_t w = ul_lay.scr_w > 0 ? ul_lay.scr_w : 480;
    ul_mlib_init();
    ul_mlib_sync_from_fs1();
    cv_rrect(8, 28, w - 16, 150, 6, T_SURF, T_BG);
    if (pg_idx == 0u) {
        snprintf(buf, sizeof buf, "LIST: %s (%u)", ul_mlib.lists[ul_mlib.cur_list].name, (unsigned)ul_mlib_list_len(ul_mlib.cur_list));
        cv_text_on(16, 36, &AF_M, buf, T_THEME, T_SURF);
        int si = ul_mlib_list_song_idx(ul_mlib.cur_list, ul_mlib.cur_pos);
        snprintf(buf, sizeof buf, "SONG: %s", si >= 0 ? ul_mlib.songs[si] : "(EMPTY / /data/midi)");
        cv_text_on(16, 62, &AF_M, buf, T_TEXT, T_SURF);
        ul_lmid_status_t st;
        ul_lmid_get_status(&st);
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
