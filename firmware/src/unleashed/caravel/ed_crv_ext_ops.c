/* SPDX-License-Identifier: GPL-3.0-only */
/* Extracted from editor_crv.c (Ola R7): v2.30-v2.60 extended ops (82..87, 127). */
#ifndef FL_ED_CRV_EXT_OPS_C
#define FL_ED_CRV_EXT_OPS_C

static int ed_crv_v230_op82(const uint8_t *a, uint32_t n)
{
    uint32_t ti = n >= 2u ? a[1] : 127u;
    uint32_t mode = n >= 3u ? a[2] : 0u;
    uint32_t rc = (n < 3u || ti >= NTRK || mode >= UL_OSC_VIEW_N) ? 1u : 0u;
    if (!rc) {
        ul_osc_view_mode[ti] = (uint8_t)mode;
        ui.force = 1;
    } else if (ti >= NTRK) {
        ti = song.sel % NTRK;
    }
    ed_b(82u);
    ed_b(ti & 0x7Fu);
    ed_b(ul_osc_view_mode[ti] & 0x7Fu);
    ed_b(rc & 0x7Fu);
    return 1;
}

static int ed_crv_v230_op127(const uint8_t *a, uint32_t n)
{
    uint32_t ti = n >= 2u ? a[1] : 127u;
    uint32_t dds_gain = n >= 3u ? (a[2] & 0x7Fu) : 84u;
    uint32_t rc = (n < 35u || ti >= NTRK) ? 1u : 0u;
    if (!rc) {
        float wt32[UL_NEURAL_WT_CTRL_N];
        uint32_t k;
        for (k = 0u; k < UL_NEURAL_WT_CTRL_N; k++) {
            float v = ((float)(a[3u + k] & 0x7Fu) - 64.0f) * (1.0f / 63.0f);
            if (v < -1.0f) v = -1.0f;
            else if (v > 1.0f) v = 1.0f;
            wt32[k] = v;
        }
        ul_v220_set_wt32(ti, wt32, 1u);
        if (trk[ti].eng_req % NENGINES == ENGI_NEURAL)
            trk[ti].p[P_E6] = (int16_t)dds_gain;
        ul_ws_telem.dirty = 1u;
        ui.force = 1;
    } else if (ti >= NTRK) {
        ti = song.sel % NTRK;
    }
    ed_b(127u);
    ed_b(ti & 0x7Fu);
    ed_b(dds_gain & 0x7Fu);
    ed_b(rc & 0x7Fu);
    return 1;
}

/*
 * Batch 1C / v2.50 ED_CRV op 83: Universal Preset Catalog, Binary ULP2 Loader & .wt Streamer
 * (7-bit SysEx safe opcode 83 == 0x53; 128+ is invalid MIDI SysEx data).
 *
 * 7-for-8 SysEx Binary Packing (identical to MIDI SDS / ed_unpack7):
 *   Raw bytes src[0..L-1] are split into groups of grp = min(7, L - off) bytes:
 *     - Byte 0 of group: mask = sum_{j=0..grp-1} (((src[off + j] >> 7) & 1) << j)
 *       (unused upper bits j >= grp MUST be 0; mask is strictly 0x00..0x7F)
 *     - Bytes 1..grp of group: src[off + j] & 0x7F  (for j = 0..grp-1)
 *   Trailing partial group (1..6 raw bytes) emits (1 + grp) SysEx bytes.
 *   Example: 3 raw bytes [0x81, 0x02, 0xFF] -> mask = 0x05 -> [0x05, 0x01, 0x02, 0x7F].
 */
#define UL_CRV83_BUF_CAP 196608u
static uint8_t  ul_crv83_buf[UL_CRV83_BUF_CAP] __attribute__((section(".pool")));
static uint8_t  ul_crv83_active __attribute__((section(".pool")));
static uint8_t  ul_crv83_kind __attribute__((section(".pool")));
static uint8_t  ul_crv83_arg0 __attribute__((section(".pool")));
static uint32_t ul_crv83_total __attribute__((section(".pool")));
static uint32_t ul_crv83_pos __attribute__((section(".pool")));
static uint32_t ul_crv83_expect_chunk __attribute__((section(".pool")));

static uint32_t ed_crv83_unpack7(const uint8_t *src, uint32_t src_len, uint8_t *dst, uint32_t dst_cap)
{
    uint32_t out = 0u, pos = 0u;
    if (!src || !dst || src_len < 2u || dst_cap == 0u)
        return 0u;
    while (pos < src_len) {
        uint32_t m = src[pos++];
        uint32_t rem = src_len - pos;
        uint32_t k = rem > 7u ? 7u : rem;
        uint32_t j;
        if (m > 0x7Fu || k == 0u || out + k > dst_cap || (m >> k) != 0u)
            return 0u;
        for (j = 0u; j < k; j++) {
            uint8_t b = src[pos++];
            if (b > 0x7Fu)
                return 0u;
            dst[out++] = (uint8_t)(b | (((m >> j) & 1u) << 7));
        }
    }
    return out;
}

static int ed_crv_apply_raw_preset(track_t *t, const uint8_t *buf, uint32_t len)
{
    uint32_t ti;
    if (!t || !buf)
        return 0;
    ti = trk_index(t) % NTRK;
    if (len >= sizeof(ul_ulp2_hdr_t) + sizeof(ul_ulp1_rec_t) && memcmp(buf, "ULP2", 4u) == 0)
        return ul_ulp2_apply(t, buf, len);
    if (len >= sizeof(ul_ulp1_rec_t) && memcmp(buf, "ULP1", 4u) == 0) {
        ul_ulp1_rec_t rec;
        memcpy(&rec, buf, sizeof rec);
        if (!ul_ulp1_apply(t, &rec))
            return 0;
        memset(ul_smat[ti], 0, sizeof ul_smat[ti]);
        ul_smat_refresh_flags(ti);
        ul_duell_reset_macros(ti);
#ifdef UNLEASHED_UL_SURGE2_STATE_H
        ul_sx2_reset(ti);
#endif
        if (len >= sizeof(ul_ulp1_rec_t) + 68u &&
            memcmp(buf + sizeof(ul_ulp1_rec_t), "SGTX", 4u) == 0)
            ul_ulp2_apply_sgtx(ti, buf + sizeof(ul_ulp1_rec_t) + 4u, 64u);
        ul_preset_base_capture(t);
        return 1;
    }
    return 0;
}

static void ed_crv_bind_wt_slot(uint32_t ti, uint32_t scene, uint32_t osc, int slot)
{
    ul_sx2_bind_wt(ti, scene, osc, slot);
#ifdef UNLEASHED_ENG_DWAVE_C
    if (ti < NTRK && (trk[ti].eng_req % NENGINES) == ENGI_DWAVE)
        dwv_bind_cache(ti, slot);
#endif
}

static int ed_crv_v250_op83(const uint8_t *a, uint32_t n)
{
    uint32_t sub = n >= 2u ? (a[1] & 0x7Fu) : 127u;

    if (sub == 0u) { /* Library Summary Query -> [83, 0, lib_lo7, lib_hi7, wt_used, nengines, active_cat, sx2_mask] */
        uint32_t lib_cnt = fs1_lib_count();
        uint32_t wt_used = 0u, sx2_mask = 0u, i;
        uint32_t active_cat = list_mode() & 0x7Fu;
        for (i = 0u; i < UL_WT_CACHE_SLOTS; i++)
            if (ul_wt_cache[i].valid)
                wt_used++;
        for (i = 0u; i < NTRK; i++)
            if (ul_sx2_active[i])
                sx2_mask |= (1u << i);
        ed_b(83u);
        ed_b(0u);
        ed_b(lib_cnt & 0x7Fu);
        ed_b((lib_cnt >> 7) & 0x7Fu);
        ed_b(wt_used & 0x7Fu);
        ed_b(NENGINES & 0x7Fu);
        ed_b(active_cat & 0x7Fu);
        ed_b(sx2_mask & 0x7Fu);
        return 1;
    }

    if (sub == 1u) { /* Load Unified External Library Index: [83, 1, trk(0..3), idx_lo7, idx_hi7] */
        uint32_t ti = n >= 3u ? a[2] : 127u;
        uint32_t idx = (n >= 4u ? (uint32_t)(a[3] & 0x7Fu) : 0u) |
                       (n >= 5u ? ((uint32_t)(a[4] & 0x7Fu) << 7) : 0u);
        uint32_t ok = 0u;
        if (n >= 4u && ti < NTRK && idx < fs1_lib_count()) {
            if (fs1_lib_apply(&trk[ti], idx)) {
                trk_init_flag[ti] = 0u;
                ul_preset_base_capture(&trk[ti]);
                ul_ws_telem.dirty = 1u;
                ui.force = 1;
                if (&trk[ti] == TSEL)
                    sync_reload = 1;
                ok = 1u;
            }
        }
        ed_b(83u);
        ed_b(1u);
        ed_b(ok);
        ed_b(ti & 0x7Fu);
        ed_b(idx & 0x7Fu);
        ed_b((idx >> 7) & 0x7Fu);
        ed_b((ti < NTRK ? (uint32_t)(trk[ti].eng_req % NENGINES) : 0u) & 0x7Fu);
        return 1;
    }

    if (sub == 2u) { /* Stream-Begin Binary Upload: [83, 2, kind(0..3), arg0, total_lo7, total_mid7, total_hi7] */
        uint32_t kind = n >= 3u ? (a[2] & 0x7Fu) : 127u;
        uint32_t arg0 = n >= 4u ? (a[3] & 0x7Fu) : 0u;
        uint32_t total = (n >= 7u) ? ((uint32_t)(a[4] & 0x7Fu) |
                                      ((uint32_t)(a[5] & 0x7Fu) << 7) |
                                      ((uint32_t)(a[6] & 0x7Fu) << 14)) : 0u;
        uint32_t ok = 0u;
        int valid = (n >= 7u && kind <= 3u && total >= 1u && total <= UL_CRV83_BUF_CAP);
        if (valid && (kind == 0u || kind == 1u) && arg0 >= NTRK)
            valid = 0;
        if (valid && kind == 2u && ((arg0 & 3u) >= NTRK || ((arg0 >> 3) & 3u) >= 3u))
            valid = 0;
        if (valid) {
            ul_crv83_active = 1u;
            ul_crv83_kind = (uint8_t)kind;
            ul_crv83_arg0 = (uint8_t)arg0;
            ul_crv83_total = total;
            ul_crv83_pos = 0u;
            ul_crv83_expect_chunk = 0u;
            ok = 1u;
        } else {
            ul_crv83_active = 0u;
            ul_crv83_total = 0u;
            ul_crv83_pos = 0u;
            ul_crv83_expect_chunk = 0u;
        }
        ed_b(83u);
        ed_b(2u);
        ed_b(ok);
        ed_b(kind & 0x7Fu);
        ed_b(arg0 & 0x7Fu);
        ed_b(total & 0x7Fu);
        ed_b((total >> 7) & 0x7Fu);
        ed_b((total >> 14) & 0x7Fu);
        return 1;
    }

    if (sub == 3u) { /* Stream-Chunk Binary Upload: [83, 3, chunk_lo7, chunk_hi7, <packed 7-for-8...>] */
        uint32_t chunk_idx = n >= 4u ? ((uint32_t)(a[2] & 0x7Fu) | ((uint32_t)(a[3] & 0x7Fu) << 7)) : 0u;
        uint32_t ok = 0u;
        if (n >= 6u && ul_crv83_active && ul_crv83_pos < ul_crv83_total &&
            chunk_idx == ul_crv83_expect_chunk) {
            uint32_t rem = ul_crv83_total - ul_crv83_pos;
            uint32_t dec = ed_crv83_unpack7(a + 4u, n - 4u, ul_crv83_buf + ul_crv83_pos, rem);
            if (dec > 0u) {
                ul_crv83_pos += dec;
                ul_crv83_expect_chunk++;
                ok = 1u;
            }
        }
        ed_b(83u);
        ed_b(3u);
        ed_b(ok);
        ed_b(chunk_idx & 0x7Fu);
        ed_b((chunk_idx >> 7) & 0x7Fu);
        ed_b(ul_crv83_pos & 0x7Fu);
        ed_b((ul_crv83_pos >> 7) & 0x7Fu);
        ed_b((ul_crv83_pos >> 14) & 0x7Fu);
        return 1;
    }

    if (sub == 4u) { /* Stream-Commit Binary Upload: [83, 4, crc_or_flags, label_ascii...] */
        uint32_t kind = ul_crv83_kind;
        uint32_t arg0 = ul_crv83_arg0;
        uint32_t total = ul_crv83_total;
        uint32_t ok = 0u, result = 0u, j, lj = 0u;
        char label[33];
        if (n >= 3u)
            (void)a[2]; /* crc_or_flags reserved for future integrity/flags */
        for (j = 3u; j < n && lj < 32u; j++) {
            uint8_t ch = a[j] & 0x7Fu;
            if (ch == 0u)
                break;
            if (ch >= 0x20u && ch <= 0x7Eu)
                label[lj++] = (char)ch;
        }
        label[lj] = '\0';

        if (ul_crv83_active && total > 0u && ul_crv83_pos == total) {
            ul_crv83_active = 0u;
            if (kind == 0u) { /* ULP2_APPLY */
                uint32_t ti = arg0 % NTRK;
                if (ed_crv_apply_raw_preset(&trk[ti], ul_crv83_buf, total)) {
                    trk_init_flag[ti] = 0u;
                    ul_preset_base_capture(&trk[ti]);
                    ul_ws_telem.dirty = 1u;
                    ui.force = 1;
                    if (&trk[ti] == TSEL)
                        sync_reload = 1;
                    ok = 1u;
                    result = (uint32_t)(trk[ti].eng_req % NENGINES);
                }
            } else if (kind == 1u) { /* ULP2_IMPORT_DISK_MEM */
                uint32_t ti = arg0 % NTRK;
                uint32_t lib_idx = 0xFFFFFFFFu;
                int imp = fs1_lib_import_mem(ul_crv83_buf, total, label[0] ? label : 0, &lib_idx);
                if (imp >= 0) {
                    int applied = (lib_idx < fs1_lib_count())
                                ? fs1_lib_apply(&trk[ti], lib_idx)
                                : ed_crv_apply_raw_preset(&trk[ti], ul_crv83_buf, total);
                    if (applied) {
                        trk_init_flag[ti] = 0u;
                        ul_preset_base_capture(&trk[ti]);
                        ul_ws_telem.dirty = 1u;
                        ui.force = 1;
                        if (&trk[ti] == TSEL)
                            sync_reload = 1;
                        ok = 1u;
                        result = (lib_idx < fs1_lib_count()) ? lib_idx : 0u;
                    }
                }
            } else if (kind == 2u || kind == 3u) { /* WT_LOAD_BIND / WT_CACHE_PUT */
                const uint8_t *wt_ptr = ul_crv83_buf;
                uint32_t wt_len = total;
                uint32_t wt_hash = 0u;
                char wnm[25];
                int slot;
                wnm[0] = '\0';
                if (total >= 28u + 16u &&
                    !(memcmp(ul_crv83_buf, "vawt", 4u) == 0 ||
                      (total >= 44u && memcmp(ul_crv83_buf, "RIFF", 4u) == 0 &&
                       memcmp(ul_crv83_buf + 8u, "WAVE", 4u) == 0)) &&
                    (memcmp(ul_crv83_buf + 28u, "vawt", 4u) == 0 ||
                     (total >= 28u + 44u && memcmp(ul_crv83_buf + 28u, "RIFF", 4u) == 0 &&
                      memcmp(ul_crv83_buf + 28u + 8u, "WAVE", 4u) == 0))) {
                    wt_hash = ul_wt_rd32(ul_crv83_buf);
                    ul_ulp2_copy_zstr(wnm, sizeof wnm, (const char *)(ul_crv83_buf + 4u), 24u);
                    wt_ptr = ul_crv83_buf + 28u;
                    wt_len = total - 28u;
                }
                if (!wnm[0] && label[0])
                    ul_ulp2_copy_zstr(wnm, sizeof wnm, label, 24u);
                slot = ul_wt_cache_put(wt_ptr, wt_len, wnm[0] ? wnm : 0, wt_hash);
                if (slot >= 0) {
                    if (kind == 2u) {
                        uint32_t ti = arg0 & 3u;
                        uint32_t sc = (arg0 >> 2) & 1u;
                        uint32_t os = (arg0 >> 3) & 3u;
                        if (ti < NTRK && os < 3u) {
                            ed_crv_bind_wt_slot(ti, sc, os, slot);
                            ul_ws_telem.dirty = 1u;
                            ui.force = 1;
                            ok = 1u;
                            result = (uint32_t)slot;
                        }
                    } else {
                        ok = 1u;
                        result = (uint32_t)slot;
                    }
                }
            }
        } else {
            ul_crv83_active = 0u;
        }
        ed_b(83u);
        ed_b(4u);
        ed_b(ok);
        ed_b(kind & 0x7Fu);
        ed_b(result & 0x7Fu);
        ed_b((result >> 7) & 0x7Fu);
        return 1;
    }

    if (sub == 5u) { /* Bind Cached Wavetable by Hash: [83, 5, trk, scene(0..1), osc(0..2), h0..h4] */
        uint32_t ti = n >= 3u ? a[2] : 127u;
        uint32_t sc = n >= 4u ? a[3] : 127u;
        uint32_t os = n >= 5u ? a[4] : 127u;
        uint32_t ok = 0u, slot_out = 0u;
        if (n >= 10u && ti < NTRK && sc < 2u && os < 3u) {
            uint32_t hash = (uint32_t)(a[5] & 0x7Fu) |
                            ((uint32_t)(a[6] & 0x7Fu) << 7) |
                            ((uint32_t)(a[7] & 0x7Fu) << 14) |
                            ((uint32_t)(a[8] & 0x7Fu) << 21) |
                            ((uint32_t)(a[9] & 0x0Fu) << 28);
            int slot = ul_wt_cache_find(hash, 0);
            if (slot >= 0) {
                ed_crv_bind_wt_slot(ti, sc, os, slot);
                ul_ws_telem.dirty = 1u;
                ui.force = 1;
                ok = 1u;
                slot_out = (uint32_t)slot;
            }
        }
        ed_b(83u);
        ed_b(5u);
        ed_b(ok);
        ed_b(ti & 0x7Fu);
        ed_b(sc & 0x7Fu);
        ed_b(os & 0x7Fu);
        ed_b(slot_out & 0x7Fu);
        return 1;
    }

    ed_b(83u);
    ed_b(sub & 0x7Fu);
    ed_b(0u);
    return 1;
}

/*
 * Batch 1C / v2.50 ED_CRV op 84: #53 SURGE XT v2 Scene A/B Inspector & Live Editor
 * (7-bit SysEx safe opcode 84 == 0x54).
 *
 * sub == 0: Get SURGE v2 State Summary [84, 0, trk]
 *   -> [84, 0, trk, ul_sx2_active, scene_mode, split_key, scene_mix,
 *       A.osc0.type, A.osc1.type, A.osc2.type, A.flt1_type, A.flt1_cut, A.flt1_res,
 *       B.osc0.type, B.osc1.type, B.osc2.type, wt_slot_A0+1, wt_slot_B0+1]
 *
 * sub == 1: Set Scene/Mode Parameter [84, 1, trk, field_id, val_lo7, val_hi7]
 *   Global field_id:
 *     0 = scene_mode (0..3), 1 = split_key (0..127), 2 = scene_mix (0..127), 3 = sx2_active (0..1)
 *   Scene field_id: base = 16 + scene * 20 (Scene A: 16..33, Scene B: 36..53):
 *     +0 flt_cfg (0..7), +1 flt1_type (0..10), +2 flt1_cut (0..127), +3 flt1_res (0..127),
 *     +4 flt1_env (+64 -> -64..63), +5 flt2_type (0..10), +6 flt2_cut (0..127), +7 flt2_res (0..127),
 *     +8 flt2_env (+64 -> -64..63), +9 flt_bal (+64 -> -64..63), +10 ws_type (0..5),
 *     +11 ws_drive (0..127), +12 osc_fm_mode (0..3), +13 fm_depth (0..127),
 *     +14 noise_lvl (0..127), +15 noise_col (0..127), +16 pitch_semi (+48 -> -48..48), +17 drift (0..127)
 *   Osc field_id: base = 56 + (scene * 3 + osc) * 12 (A.0..2: 56..91, B.0..2: 92..127):
 *     +0 type (0..11), +1 active (0..1), +2 level (0..127), +3 pitch (+48 -> -48..48),
 *     +4 unison_v (1..8), +5 shape (+64 -> -64..63), +6 unison_det (0..127),
 *     +7 fine (+50 -> -50..50), +8 p1 (+64 -> -64..63), +9 p2 (+64 -> -64..63), +10 p3 (+64 -> -64..63)
 */
static int ed_crv_v250_op84(const uint8_t *a, uint32_t n)
{
    uint32_t sub = n >= 2u ? (a[1] & 0x7Fu) : 0u;

    if (sub == 0u) {
        uint32_t ti = (n >= 3u ? a[2] : song.sel) % NTRK;
        const ul_sx2_cfg_t *c;
        if (ul_sx2_cfg[ti].version != 2u)
            ul_sx2_reset(ti);
        c = &ul_sx2_cfg[ti];
        ed_b(84u);
        ed_b(0u);
        ed_b(ti & 0x7Fu);
        ed_b(ul_sx2_active[ti] ? 1u : 0u);
        ed_b(c->scene_mode & 0x7Fu);
        ed_b(c->split_key & 0x7Fu);
        ed_b(c->scene_mix & 0x7Fu);
        ed_b(c->scene[0].osc[0].type & 0x7Fu);
        ed_b(c->scene[0].osc[1].type & 0x7Fu);
        ed_b(c->scene[0].osc[2].type & 0x7Fu);
        ed_b(c->scene[0].flt1_type & 0x7Fu);
        ed_b(c->scene[0].flt1_cut & 0x7Fu);
        ed_b(c->scene[0].flt1_res & 0x7Fu);
        ed_b(c->scene[1].osc[0].type & 0x7Fu);
        ed_b(c->scene[1].osc[1].type & 0x7Fu);
        ed_b(c->scene[1].osc[2].type & 0x7Fu);
        ed_b((uint32_t)(ul_sx2_wt_bind[ti][0][0].cache_slot + 1) & 0x7Fu);
        ed_b((uint32_t)(ul_sx2_wt_bind[ti][1][0].cache_slot + 1) & 0x7Fu);
        return 1;
    }

    if (sub == 1u) {
        uint32_t ti = n >= 3u ? a[2] : 127u;
        uint32_t fid = n >= 4u ? (a[3] & 0x7Fu) : 127u;
        uint32_t val = (n >= 5u ? (uint32_t)(a[4] & 0x7Fu) : 0u) |
                       (n >= 6u ? ((uint32_t)(a[5] & 0x7Fu) << 7) : 0u);
        uint32_t rc = 0u;
        if (n < 5u || ti >= NTRK) {
            rc = 1u;
        } else {
            ul_sx2_cfg_t *c = &ul_sx2_cfg[ti];
            if (c->version != 2u)
                ul_sx2_reset(ti);
            if (fid == 0u) {
                c->scene_mode = (uint8_t)clamp((int32_t)val, 0, SG2_SC_CHSPLIT);
            } else if (fid == 1u) {
                c->split_key = (uint8_t)clamp((int32_t)val, 0, 127);
            } else if (fid == 2u) {
                c->scene_mix = (uint8_t)clamp((int32_t)val, 0, 127);
            } else if (fid == 3u) {
                ul_sx2_active[ti] = val ? 1u : 0u;
            } else if (fid >= 16u && fid < 56u) {
                uint32_t s = (fid - 16u) / 20u;
                uint32_t f = (fid - 16u) % 20u;
                ul_sx2_scene_t *sc = &c->scene[s];
                switch (f) {
                case 0u:  sc->flt_cfg     = (uint8_t)clamp((int32_t)val, 0, SG2_FCFG_PARW); break;
                case 1u:  sc->flt1_type   = (uint8_t)clamp((int32_t)val, 0, SG2_FLT_N - 1); break;
                case 2u:  sc->flt1_cut    = (uint8_t)clamp((int32_t)val, 0, 127); break;
                case 3u:  sc->flt1_res    = (uint8_t)clamp((int32_t)val, 0, 127); break;
                case 4u:  sc->flt1_env    = (int8_t)clamp((int32_t)val - 64, -64, 63); break;
                case 5u:  sc->flt2_type   = (uint8_t)clamp((int32_t)val, 0, SG2_FLT_N - 1); break;
                case 6u:  sc->flt2_cut    = (uint8_t)clamp((int32_t)val, 0, 127); break;
                case 7u:  sc->flt2_res    = (uint8_t)clamp((int32_t)val, 0, 127); break;
                case 8u:  sc->flt2_env    = (int8_t)clamp((int32_t)val - 64, -64, 63); break;
                case 9u:  sc->flt_bal     = (int8_t)clamp((int32_t)val - 64, -64, 63); break;
                case 10u: sc->ws_type     = (uint8_t)clamp((int32_t)val, 0, SG2_WS_N - 1); break;
                case 11u: sc->ws_drive    = (uint8_t)clamp((int32_t)val, 0, 127); break;
                case 12u: sc->osc_fm_mode = (uint8_t)clamp((int32_t)val, 0, SG2_FM_RING); break;
                case 13u: sc->fm_depth    = (uint8_t)clamp((int32_t)val, 0, 127); break;
                case 14u: sc->noise_lvl   = (uint8_t)clamp((int32_t)val, 0, 127); break;
                case 15u: sc->noise_col   = (uint8_t)clamp((int32_t)val, 0, 127); break;
                case 16u: sc->pitch_semi  = (int8_t)clamp((int32_t)val - 48, -48, 48); break;
                case 17u: sc->drift       = (uint8_t)clamp((int32_t)val, 0, 127); break;
                default:  rc = 1u; break;
                }
            } else if (fid >= 56u && fid <= 127u) {
                uint32_t so = (fid - 56u) / 12u;
                uint32_t p  = (fid - 56u) % 12u;
                ul_sx2_osc_t *os = &c->scene[so / 3u].osc[so % 3u];
                switch (p) {
                case 0u:  os->type       = (uint8_t)clamp((int32_t)val, 0, SG2_OSC_N - 1); break;
                case 1u:  os->active     = val ? 1u : 0u; break;
                case 2u:  os->level      = (uint8_t)clamp((int32_t)val, 0, 127); break;
                case 3u:  os->pitch      = (int8_t)clamp((int32_t)val - 48, -48, 48); break;
                case 4u:  os->unison_v   = (uint8_t)clamp((int32_t)val, 1, 8); break;
                case 5u:  os->shape      = (int8_t)clamp((int32_t)val - 64, -64, 63); break;
                case 6u:  os->unison_det = (uint8_t)clamp((int32_t)val, 0, 127); break;
                case 7u:  os->fine       = (int8_t)clamp((int32_t)val - 50, -50, 50); break;
                case 8u:  os->p1         = (int8_t)clamp((int32_t)val - 64, -64, 63); break;
                case 9u:  os->p2         = (int8_t)clamp((int32_t)val - 64, -64, 63); break;
                case 10u: os->p3         = (int8_t)clamp((int32_t)val - 64, -64, 63); break;
                default:  rc = 1u; break;
                }
            } else {
                rc = 1u;
            }
            if (!rc) {
                ul_sx2_sanitize_cfg(c);
                if (fid != 3u)
                    ul_sx2_active[ti] = 1u;
                ul_ws_telem.dirty = 1u;
                ui.force = 1;
            }
        }
        ed_b(84u);
        ed_b(1u);
        ed_b(rc);
        ed_b((ti < NTRK ? ti : (uint32_t)(song.sel % NTRK)) & 0x7Fu);
        ed_b(fid & 0x7Fu);
        ed_b(val & 0x7Fu);
        ed_b((val >> 7) & 0x7Fu);
        ed_b((ti < NTRK ? ul_sx2_active[ti] : 0u) & 1u);
        return 1;
    }

    ed_b(84u);
    ed_b(sub & 0x7Fu);
    ed_b(1u);
    return 1;
}

static uint32_t ed_crv_master7_of_q12(uint32_t q12)
{
    uint32_t lo = 0u, hi = 127u;
    if (q12 == 0u)
        return 0u;
    while (lo < hi) {
        uint32_t mid = (lo + hi + 1u) >> 1;
        uint32_t pot = (mid * 1023u) / 127u;
        if (master_of_pot(pot) <= q12)
            lo = mid;
        else
            hi = mid - 1u;
    }
    return lo;
}

/*
 * Batch 1A / v2.60 ED_CRV op 85: Launchkey / Workstation Direct Control (7-bit SysEx safe 0x55)
 *   sub 0: Master Volume (Slider 1)        [85, 0, val7]
 *   sub 1: Global Sends / Mix (Sliders6..9)[85, 1, which, val7]
 *            which: 0=G_RSIZE(0..127), 1=G_DMIX(0..127), 2=SURGE2 scene_mix(0..127)/voc_mix,
 *                   3=G_BPM(40..240), 4=voc_mix(0..100 scaled from val7)
 *   sub 2: Part Mute Toggle (PARTS 2)      [85, 2, trk(0..3), mode(0=on,1=off,2=toggle)]
 *   sub 3: Page Step (PAGE -/+)            [85, 3, dir(63=-1, 65=+1)]
 *   sub 4: Skiff 16-Step / Transport Helper & Live Query
 *            [85, 4, act(0=query, 1=toggle step16, 2=toggle click, 3=toggle song/loop, 4=cap rec), (step16)]
 *   -> [85, sub, rc, master7, bpm_lo7, bpm_hi7, playing, recording, click_on, song_loop,
 *       off_mask, song.sel, step_mask_lo7, step_mask_mid7, step_mask_hi2, play_step16]
 */
static int ed_crv_v260_op85(const uint8_t *a, uint32_t n)
{
    uint32_t sub = n >= 2u ? (a[1] & 0x7Fu) : 127u;
    uint32_t rc = 0u;
    uint32_t ti = song.sel % NTRK;
    track_t *t = &trk[ti];

    switch (sub) {
    case 0u: {
        if (n < 3u || a[2] > 127u) {
            rc = 1u;
        } else {
            uint32_t val7 = a[2] & 127u;
            uint32_t pot10 = (val7 * 1023u) / 127u;
            song.master_q12 = master_of_pot(pot10);
            ul_master_pot_sync = (pot10 > 0u) ? (int16_t)pot10 : -1;
            ul_ws_telem.dirty = 1u;
            ui.force = 1;
        }
        break;
    }
    case 1u: {
        uint32_t which = n >= 3u ? (a[2] & 0x7Fu) : 127u;
        uint32_t val7 = n >= 4u ? (a[3] & 0x7Fu) : 127u;
        if (n < 4u || a[3] > 127u) {
            rc = 1u;
        } else if (which == 0u) {
            song.g[G_RSIZE] = (int16_t)clamp((int32_t)val7, GP[G_RSIZE].min, GP[G_RSIZE].max);
        } else if (which == 1u) {
            song.g[G_DMIX] = (int16_t)clamp((int32_t)val7, GP[G_DMIX].min, GP[G_DMIX].max);
        } else if (which == 2u) {
            if ((t->eng_req % NENGINES) == ENGI_SURGE) {
                if (ul_sx2_cfg[ti].version != 2u)
                    ul_sx2_reset(ti);
                ul_sx2_cfg[ti].scene_mix = (uint8_t)clamp((int32_t)val7, 0, 127);
            } else {
                ul_voc_cfg[ti].mix = (uint8_t)((val7 * 100u) / 127u);
            }
        } else if (which == 3u) {
            song.g[G_BPM] = (int16_t)clamp(40 + ((int32_t)val7 * 200) / 127, GP[G_BPM].min, GP[G_BPM].max);
        } else if (which == 4u) {
            ul_voc_cfg[ti].mix = (uint8_t)((val7 * 100u) / 127u);
        } else {
            rc = 1u;
        }
        if (!rc) {
            ul_ws_telem.dirty = 1u;
            ui.force = 1;
        }
        break;
    }
    case 2u: {
        uint32_t pt = n >= 3u ? a[2] : 127u;
        uint32_t mode = n >= 4u ? a[3] : 2u;
        if (n < 4u || pt >= NTRK || mode > 2u) {
            rc = 1u;
        } else {
            int want_off = (mode == 0u) ? 0 : (mode == 1u) ? 1 : !part_off(pt);
            if (!parts_set_off(pt, want_off)) {
                ui_message("MIN 1 PART ON");
                rc = 1u;
            } else {
                ul_ws_telem.dirty = 1u;
                ui.force = 1;
            }
        }
        break;
    }
    case 3u: {
        int32_t dir = 0;
        if (n >= 3u) {
            if (a[2] == 63u || a[2] == 0u) dir = -1;
            else if (a[2] == 65u || a[2] == 1u) dir = 1;
        }
        if (dir == 0) {
            rc = 1u;
        } else {
            page_turn(dir);
            ul_ws_telem.dirty = 1u;
            ui.force = 1;
        }
        break;
    }
    case 4u: {
        uint32_t act = n >= 3u ? a[2] : 0u;
        if (act == 0u) {
            /* Query only */
        } else if (act == 1u) {
            uint32_t st16 = n >= 4u ? a[3] : 127u;
            uint32_t idx = (uint32_t)ui.bank * 16u + st16;
            uint32_t len = (uint32_t)t->p[P_SLEN];
            if (chain_busy()) {
                ui_message("STOP TO EDIT");
                rc = 1u;
            } else if (n < 4u || st16 >= 16u || idx >= len || idx >= NSTEP) {
                rc = 1u;
            } else {
                uint32_t f = motion_guard();
                if (drum_track(t)) {
                    step_undo_take(t, 0x1000u | ui.lane);
                    grid_hit(t, idx, ui.lane, 2u);
                    motion_undo_done(t);
                } else {
                    step_t *st = &t->step[idx];
                    step_undo_take(t, 0);
                    if (st->time == ST_NOTE && st->n > 0u) {
                        step_clear(st);
                    } else {
                        step_clear(st);
                        st->time = ST_NOTE;
                        st->note[0] = (last_note <= 127u) ? last_note : 60u;
                        st->n = 1u;
                        st->vel = (uint8_t)((kb_vel & 0x7Fu) ? (kb_vel & 0x7Fu) : 100u);
                    }
                    motion_undo_done(t);
                }
                motion_unguard(f);
                cursor_set((int32_t)idx);
                ul_ws_telem.dirty = 1u;
                ui.force = 1;
            }
        } else if (act == 2u) {
            uint32_t next_clk = (rp_get(RP_CLICK) != CLICK_OFF) ? CLICK_OFF : CLICK_ON;
            rp_put(RP_CLICK, next_clk);
            settings_save();
            ui_message(next_clk == CLICK_ON ? "CLICK ON" : "CLICK OFF");
            ul_ws_telem.dirty = 1u;
            ui.force = 1;
        } else if (act == 3u) {
            if (play_src_active() == PLAY_SRC_SONG) {
                fm1_irq_off();
                chain_stop();
                fm1_irq_on();
                ui.play_src = PLAY_SRC_STEP;
                ui_message("PLAY: STEP SEQ");
            } else {
                ui.play_src = PLAY_SRC_SONG;
                if (!song.playing && !chain_busy() && chain_config.count > 0u)
                    chain_play_ui();
                else
                    ui_message(chain_config.count ? "PLAY: SONG" : "PLAY: SONG (EMPTY)");
            }
            ul_ws_telem.dirty = 1u;
            ui.force = 1;
        } else if (act == 4u) {
            if (!cap_rec(ti))
                rc = 2u;
            ul_ws_telem.dirty = 1u;
            ui.force = 1;
        } else {
            rc = 1u;
        }
        break;
    }
    default:
        rc = 1u;
        break;
    }

    {
        uint32_t master7 = ed_crv_master7_of_q12(song.master_q12);
        uint32_t bpm = (uint32_t)clamp(song.g[G_BPM], 40, 240);
        uint32_t playing = song.playing ? 1u : 0u;
        uint32_t recording = song.rec ? 1u : 0u;
        uint32_t click_on = (click_mode != CLICK_OFF) ? 1u : 0u;
        uint32_t song_loop = (play_src_active() == PLAY_SRC_SONG) ? 1u : 0u;
        uint32_t full_off = parts_off_mask();
        uint32_t off_mask = full_off & 0x0Fu;
        uint32_t sel = song.sel % NTRK;
        uint32_t base = (uint32_t)ui.bank * 16u;
        uint32_t len = (uint32_t)trk[sel].p[P_SLEN];
        uint32_t drum = (uint32_t)drum_track(&trk[sel]);
        uint32_t lane_bit = 1u << (ui.lane % NLANE);
        const step_t *steps = seq_steps(&trk[sel]);
        uint32_t step_mask16 = 0u, k;
        uint32_t play_step16 = 127u;

        for (k = 0u; k < 16u; k++) {
            uint32_t idx = base + k;
            if (idx < len && idx < NSTEP) {
                const step_t *st = &steps[idx];
                int on = drum ? ((step_lanes(st) & lane_bit) != 0u)
                              : (st->time == ST_NOTE && st->n > 0u);
                if (on)
                    step_mask16 |= (1u << k);
            }
        }
        if (song.playing && trk[sel].seq_idx < len && trk[sel].seq_idx / 16u == ui.bank)
            play_step16 = trk[sel].seq_idx % 16u;

        ed_b(85u);
        ed_b(sub & 0x7Fu);
        ed_b(rc & 0x7Fu);
        ed_b(master7 & 0x7Fu);
        ed_b(bpm & 0x7Fu);
        ed_b((bpm >> 7) & 0x7Fu);
        ed_b(playing & 0x7Fu);
        ed_b(recording & 0x7Fu);
        ed_b(click_on & 0x7Fu);
        ed_b(song_loop & 0x7Fu);
        ed_b(off_mask & 0x7Fu);
        ed_b(sel & 0x07u);
        ed_b(step_mask16 & 0x7Fu);
        ed_b((step_mask16 >> 7) & 0x7Fu);
        ed_b((step_mask16 >> 14) & 0x03u);
        ed_b(play_step16 & 0x7Fu);
        ed_b((uint32_t)NTRK & 127u);
        ed_b(full_off & 127u);
        ed_b((full_off >> 7) & 1u);
    }
    return 1;
}

/* ED_CRV op 86: Persistent Favorites Query/Set/Toggle (All NENGINES + External FNV-1a Hashes)
 * sub=0: internal/user [86, 0, eng, preset, mode(0=q,1=on,2=off,3=tog)] -> [86, 0, rc, eng, preset, fav]
 * sub=1: ext FNV1a32  [86, 1, mode, h0, h1, h2, h3, h4]                  -> [86, 1, rc, fav, h0, h1, h2, h3, h4]
 * sub=2: track active [86, 2, ti, mode]                                -> [86, 2, rc, ti, fav]
 * sub=3: engine 128b  [86, 3, eng]                                     -> [86, 3, rc, eng, 19x7b bitmap]
 * sub=4: ext hash pg  [86, 4, start]                                   -> [86, 4, tot_lo, tot_hi, cnt, cnt*(h0..h4)] */
static int ed_crv_v260_op86(const uint8_t *a, uint32_t n)
{
    uint32_t sub = n >= 2u ? a[1] : 0u;
    uint32_t rc = 0u;
    fav_ext_hash_fn = ul_ext_fav_hash_of;
    if (sub == 0u) {
        uint32_t eng = n >= 3u ? a[2] : 0u;
        uint32_t pre = n >= 4u ? a[3] : 0u;
        uint32_t mode = n >= 5u ? a[4] : 0u;
        int cur;
        if (eng > NENGINES || mode > 3u || (eng == NENGINES && pre >= UP_SLOTS)) {
            ed_b(86u); ed_b(0u); ed_b(1u); ed_b(eng & 0x7Fu); ed_b(pre & 0x7Fu); ed_b(0u);
            return 1;
        }
        cur = favorite_has(eng, pre);
        if (mode != 0u) {
            int target = (mode == 1u) ? 1 : (mode == 2u) ? 0 : !cur;
            if (favorite_set(eng, pre, target)) {
                br_sig = 0u;
                settings_later();
                ui.force = 1;
            }
            cur = favorite_has(eng, pre);
        }
        ed_b(86u);
        ed_b(0u);
        ed_b(0u);
        ed_b(eng & 0x7Fu);
        ed_b(pre & 0x7Fu);
        ed_b(cur ? 1u : 0u);
        return 1;
    }
    if (sub == 1u) {
        uint32_t mode = n >= 3u ? a[2] : 0u;
        uint32_t h = 0u;
        int cur = 0;
        if (n < 8u || mode > 3u) {
            rc = 1u;
        } else {
            h = ((uint32_t)(a[3] & 0x7Fu)) |
                ((uint32_t)(a[4] & 0x7Fu) << 7) |
                ((uint32_t)(a[5] & 0x7Fu) << 14) |
                ((uint32_t)(a[6] & 0x7Fu) << 21) |
                ((uint32_t)(a[7] & 0x0Fu) << 28);
            if (!h) {
                rc = 1u;
            } else {
                cur = favorite_ext_hash_has(h);
                if (mode != 0u) {
                    int target = (mode == 1u) ? 1 : (mode == 2u) ? 0 : !cur;
                    if (favorite_ext_hash_set(h, target)) {
                        br_sig = 0u;
                        settings_later();
                        ui.force = 1;
                    }
                    cur = favorite_ext_hash_has(h);
                }
            }
        }
        ed_b(86u);
        ed_b(1u);
        ed_b(rc);
        ed_b(cur ? 1u : 0u);
        ed_b(h & 0x7Fu);
        ed_b((h >> 7) & 0x7Fu);
        ed_b((h >> 14) & 0x7Fu);
        ed_b((h >> 21) & 0x7Fu);
        ed_b((h >> 28) & 0x0Fu);
        return 1;
    }
    if (sub == 2u) {
        uint32_t ti = n >= 3u ? a[2] : (song.sel % NTRK);
        uint32_t mode = n >= 4u ? a[3] : 0u;
        int cur = 0;
        if (ti >= NTRK || mode > 3u) {
            rc = 1u;
        } else {
            const track_t *t = &trk[ti];
            uint32_t uk = user_of(t);
            uint32_t el = ext_lib_of(t);
            uint32_t fe = uk < UP_SLOTS ? NENGINES : (el < fs1_lib_count() ? NENGINES + 1u : t->eng_req);
            uint32_t fp = uk < UP_SLOTS ? uk : (el < fs1_lib_count() ? el : t->preset);
            if (uk >= UP_SLOTS && trk_init_flag[ti]) {
                rc = 1u;
            } else {
                cur = favorite_has(fe, fp);
                if (mode != 0u) {
                    int target = (mode == 1u) ? 1 : (mode == 2u) ? 0 : !cur;
                    if (favorite_set(fe, fp, target)) {
                        br_sig = 0u;
                        settings_later();
                        ui.force = 1;
                    }
                    cur = favorite_has(fe, fp);
                }
            }
        }
        ed_b(86u);
        ed_b(2u);
        ed_b(rc);
        ed_b(ti & 0x7Fu);
        ed_b(cur ? 1u : 0u);
        return 1;
    }
    if (sub == 3u) {
        uint32_t eng = n >= 3u ? a[2] : 0u;
        uint32_t byte_i;
        ed_b(86u);
        ed_b(3u);
        if (eng > NENGINES) {
            ed_b(1u);
            ed_b(eng & 0x7Fu);
            return 1;
        }
        ed_b(0u);
        ed_b(eng & 0x7Fu);
        for (byte_i = 0u; byte_i < 19u; byte_i++) {
            uint32_t v = 0u, bit;
            for (bit = 0u; bit < 7u; bit++) {
                uint32_t p = byte_i * 7u + bit;
                if (p < 128u && favorite_has(eng, p))
                    v |= (1u << bit);
            }
            ed_b(v);
        }
        return 1;
    }
    if (sub == 4u) {
        uint32_t start = n >= 3u ? (uint32_t)a[2] : 0u;
        uint32_t hashes[16];
        uint32_t tot = 0u, ret = 0u, i;
        for (i = 0u; i < FAV_EXT_HASH_N; i++) {
            uint32_t h = favorites.ext_hashes[i];
            if (!h) continue;
            if (tot >= start && ret < 16u)
                hashes[ret++] = h;
            tot++;
        }
        ed_b(86u);
        ed_b(4u);
        ed_b(tot & 0x7Fu);
        ed_b((tot >> 7) & 0x7Fu);
        ed_b(ret & 0x7Fu);
        for (i = 0u; i < ret; i++) {
            uint32_t h = hashes[i];
            ed_b(h & 0x7Fu);
            ed_b((h >> 7) & 0x7Fu);
            ed_b((h >> 14) & 0x7Fu);
            ed_b((h >> 21) & 0x7Fu);
            ed_b((h >> 28) & 0x0Fu);
        }
        return 1;
    }
    ed_b(86u);
    ed_b(sub & 0x7Fu);
    ed_b(1u);
    return 1;
}

#include "../ul_f12_ulp3.h"

#if !defined(__PI32V2__)
#define UL_X87_CAP 262144u
#else
#define UL_X87_CAP 8192u
#endif
static uint8_t  ul_x87_rx_buf[UL_X87_CAP] __attribute__((section(".pool")));
static uint8_t  ul_x87_tx_buf[UL_X87_CAP] __attribute__((section(".pool")));
static uint32_t ul_x87_rx_len;
static uint32_t ul_x87_rx_seq;
static uint32_t ul_x87_tx_len;
static uint8_t  ul_x87_tx_kind; /* 0 = none, 1 = .f12, 2 = ULP3 */

static void ed_crv_emit_u21(uint32_t v)
{
    ed_b(v & 0x7Fu);
    ed_b((v >> 7) & 0x7Fu);
    ed_b((v >> 14) & 0x7Fu);
}

static void ed_crv_emit_packed7(const uint8_t *src, uint32_t actual)
{
    uint32_t pos = 0u;
    while (pos < actual) {
        uint32_t grp = (actual - pos) > 7u ? 7u : (actual - pos);
        uint32_t mask = 0u, j;
        for (j = 0u; j < grp; j++)
            mask |= (uint32_t)(src[pos + j] >> 7) << j;
        ed_b(mask);
        for (j = 0u; j < grp; j++)
            ed_b(src[pos + j] & 0x7Fu);
        pos += grp;
    }
}

/* ED_CRV op 87 Multiplexer: [87, ns, sub, ...]
 *   ns = 0: .f12 & ULP3 chunked upload/export/apply (sub 0..5)
 *   ns = 1: NOTE LOCK v2 forwarder (ul_nlock_v2_sysex)
 *   ns = 2: reserved 3-Group SEQ / GEN LAB v2 probe
 *   ns = 3: reserved Wave 5 probe
 *   ns = 4: track count + PART ON/OFF probe (respecting MIN 1 PART ON) */
static void ed_b_u8(uint8_t b)
{
    ed_b((uint32_t)b);
}

static int ed_crv_op87(const uint8_t *a, uint32_t n)
{
    uint32_t ns  = n >= 2u ? a[1] : 0u;
    uint32_t sub = n >= 3u ? a[2] : 0u;

    if (ns == 0u) {
        autosave_hold();

        if (sub == 0u) {
            uint32_t ulp3_sz = ulp3_build_from_track_mask(parts_on_mask(), 0,
                                                          proj_name[0] ? proj_name : "META",
                                                          0, 0, 0, ul_x87_tx_buf, UL_X87_CAP);
            uint32_t f12_sz = proj_save_f12(ul_x87_tx_buf, UL_X87_CAP);
            if (f12_sz > 0u) {
                ul_x87_tx_len = f12_sz;
                ul_x87_tx_kind = 1u;
            } else {
                ul_x87_tx_len = 0u;
                ul_x87_tx_kind = 0u;
            }
            ed_b(87u);
            ed_b(0u);
            ed_b(0u);
            ed_b(0u); /* rc = 0 */
            ed_b(1u); /* proto version */
            ed_b((uint32_t)NTRK & 0x7Fu);
            ed_crv_emit_u21(UL_X87_CAP);
            ed_crv_emit_u21(f12_sz);
            ed_crv_emit_u21(ulp3_sz);
            ed_crv_emit_u21(ul_x87_rx_len);
            ed_b(ul_x87_rx_seq & 0x7Fu);
            ed_b((ul_x87_rx_seq >> 7) & 0x7Fu);
            return 1;
        }
        if (sub == 1u) {
            uint32_t seq  = n >= 5u ? ((uint32_t)(a[3] & 0x7Fu) | ((uint32_t)(a[4] & 0x7Fu) << 7)) : 0u;
            uint32_t rlen = n >= 7u ? ((uint32_t)(a[5] & 0x7Fu) | ((uint32_t)(a[6] & 0x7Fu) << 7)) : 0u;
            uint8_t tmp[512];
            uint32_t rc = 0u;
            if (n < 7u || rlen == 0u || rlen > sizeof tmp) {
                rc = 1u;
            } else {
                if (seq == 0u) {
                    ul_x87_rx_len = 0u;
                    ul_x87_rx_seq = 0u;
                }
                if (seq != ul_x87_rx_seq || ul_x87_rx_len + rlen > UL_X87_CAP) {
                    rc = 1u;
                } else if (ed_unpack7(a + 7u, n - 7u, tmp, rlen) != rlen) {
                    rc = 1u;
                } else {
                    memcpy(ul_x87_rx_buf + ul_x87_rx_len, tmp, rlen);
                    ul_x87_rx_len += rlen;
                    ul_x87_rx_seq++;
                }
            }
            ed_b(87u);
            ed_b(0u);
            ed_b(1u);
            ed_b(rc);
            ed_b(seq & 0x7Fu);
            ed_b((seq >> 7) & 0x7Fu);
            ed_crv_emit_u21(ul_x87_rx_len);
            return 1;
        }
        if (sub == 2u) {
            uint32_t rc = (ul_x87_rx_len >= F12_HDR_SZ && proj_load_f12(ul_x87_rx_buf, ul_x87_rx_len)) ? 0u : 1u;
            ed_b(87u);
            ed_b(0u);
            ed_b(2u);
            ed_b(rc);
            ed_crv_emit_u21(ul_x87_rx_len);
            return 1;
        }
        if (sub == 3u) {
            uint32_t off = n >= 6u ? ((uint32_t)(a[3] & 0x7Fu) |
                                      ((uint32_t)(a[4] & 0x7Fu) << 7) |
                                      ((uint32_t)(a[5] & 0x7Fu) << 14)) : 0u;
            uint32_t req = n >= 8u ? ((uint32_t)(a[6] & 0x7Fu) | ((uint32_t)(a[7] & 0x7Fu) << 7)) : 128u;
            uint32_t actual = 0u, rc = 0u;
            if (req == 0u || req > 128u) req = 128u;
            if (off == 0u || ul_x87_tx_kind != 1u) {
                ul_x87_tx_len = proj_save_f12(ul_x87_tx_buf, UL_X87_CAP);
                ul_x87_tx_kind = 1u;
            }
            if (ul_x87_tx_len == 0u || off > ul_x87_tx_len) {
                rc = 1u;
            } else {
                actual = ul_x87_tx_len - off;
                if (actual > req) actual = req;
            }
            ed_b(87u);
            ed_b(0u);
            ed_b(3u);
            ed_b(rc);
            ed_crv_emit_u21(ul_x87_tx_len);
            ed_crv_emit_u21(off);
            ed_b(actual & 0x7Fu);
            ed_b((actual >> 7) & 0x7Fu);
            if (!rc && actual > 0u)
                ed_crv_emit_packed7(ul_x87_tx_buf + off, actual);
            return 1;
        }
        if (sub == 4u) {
            uint32_t seq  = n >= 5u ? ((uint32_t)(a[3] & 0x7Fu) | ((uint32_t)(a[4] & 0x7Fu) << 7)) : 0u;
            uint32_t rlen = n >= 7u ? ((uint32_t)(a[5] & 0x7Fu) | ((uint32_t)(a[6] & 0x7Fu) << 7)) : 0u;
            uint32_t fin  = n >= 8u ? (a[7] & 1u) : 1u;
            uint8_t tmp[512];
            uint32_t rc = 0u, applied = 0u;
            if (n < 8u || rlen > sizeof tmp) {
                rc = 1u;
            } else {
                if (rlen > 0u) {
                    if (seq == 0u) {
                        ul_x87_rx_len = 0u;
                        ul_x87_rx_seq = 0u;
                    }
                    if (seq != ul_x87_rx_seq || ul_x87_rx_len + rlen > UL_X87_CAP) {
                        rc = 1u;
                    } else if (ed_unpack7(a + 8u, n - 8u, tmp, rlen) != rlen) {
                        rc = 1u;
                    } else {
                        memcpy(ul_x87_rx_buf + ul_x87_rx_len, tmp, rlen);
                        ul_x87_rx_len += rlen;
                        ul_x87_rx_seq++;
                    }
                }
                if (!rc && fin) {
                    if (ul_x87_rx_len >= ULP3_HDR_SZ && ulp3_apply(ul_x87_rx_buf, ul_x87_rx_len))
                        applied = 1u;
                    else
                        rc = 2u;
                }
            }
            ed_b(87u);
            ed_b(0u);
            ed_b(4u);
            ed_b(rc);
            ed_b(seq & 0x7Fu);
            ed_b((seq >> 7) & 0x7Fu);
            ed_crv_emit_u21(ul_x87_rx_len);
            ed_b(applied);
            return 1;
        }
        if (sub == 5u) {
            uint32_t off   = n >= 6u ? ((uint32_t)(a[3] & 0x7Fu) |
                                        ((uint32_t)(a[4] & 0x7Fu) << 7) |
                                        ((uint32_t)(a[5] & 0x7Fu) << 14)) : 0u;
            uint32_t req   = n >= 8u ? ((uint32_t)(a[6] & 0x7Fu) | ((uint32_t)(a[7] & 0x7Fu) << 7)) : 128u;
            uint32_t tmask = (n >= 9u && a[8] != 0u) ? ((uint32_t)a[8] & parts_all_mask()) : parts_on_mask();
            uint32_t actual = 0u, rc = 0u;
            if (req == 0u || req > 128u) req = 128u;
            if (off == 0u || ul_x87_tx_kind != 2u) {
                ul_x87_tx_len = ulp3_build_from_track_mask(tmask, 0,
                                                           proj_name[0] ? proj_name : "META",
                                                           0, 0, 0, ul_x87_tx_buf, UL_X87_CAP);
                ul_x87_tx_kind = 2u;
            }
            if (ul_x87_tx_len == 0u || off > ul_x87_tx_len) {
                rc = 1u;
            } else {
                actual = ul_x87_tx_len - off;
                if (actual > req) actual = req;
            }
            ed_b(87u);
            ed_b(0u);
            ed_b(5u);
            ed_b(rc);
            ed_crv_emit_u21(ul_x87_tx_len);
            ed_crv_emit_u21(off);
            ed_b(actual & 0x7Fu);
            ed_b((actual >> 7) & 0x7Fu);
            if (!rc && actual > 0u)
                ed_crv_emit_packed7(ul_x87_tx_buf + off, actual);
            return 1;
        }
        ed_b(87u);
        ed_b(0u);
        ed_b(sub & 0x7Fu);
        ed_b(1u); /* unknown sub */
        return 1;
    }

    if (ns == 1u) {
#ifdef UL_NLOCK_V2_DEFINED
        if (n <= 2u) {
            static const uint8_t def_q[1] = {0u};
            if (ul_nlock_v2_sysex_emit(def_q, 1u, ed_b))
                return 1;
        } else if (ul_nlock_v2_sysex_emit(a + 2u, n - 2u, ed_b)) {
            return 1;
        }
        ed_b(87u);
        ed_b(1u);
        ed_b(1u);
        return 1;
#else
        ed_b(87u);
        ed_b(1u);
        ed_b(2u);
        return 1;
#endif
    }

    if (ns == 2u) {
        /* 3-Group SEQ / Tessera Octave Range / GEN 3 Lab SysEx Bridge */
        uint32_t ti = (n >= 4u && a[3] < NTRK) ? a[3] : (song.sel % NTRK);
        if (sub == 0u) {
            uint32_t seq_grp = 0u, pm = 0u, k;
#ifdef UL_VIEW_C
            if (!ui.home && ui.page < NPAGES && PAGES[ui.page].fam == FAM_SEQ)
                seq_grp = (uint32_t)ul_seq_group(PAGES[ui.page].graph);
#endif
            ts_ensure_defaults();
            sgen_ensure_defaults();
            for (k = 0u; k < NTRK; k++)
                if (sgen_prev_valid[k]) pm |= (1u << k);
            ed_b(87u);
            ed_b(2u);
            ed_b(0u);
            ed_b(0u); /* rc = 0 */
            ed_b(seq_grp & 0x7Fu);
            ed_b((uint32_t)ts_cfg.trk[ti].base_oct & 0x7Fu);
            ed_b((uint32_t)ts_cfg.trk[ti].oct_span & 0x7Fu);
            ed_b((uint32_t)sgen.mode & 0x7Fu);
            ed_b(pm & 0x7Fu);
            ed_b((uint32_t)NTRK & 0x7Fu);
            return 1;
        }
        if (sub == 1u) {
            uint32_t rc = (n < 6u || a[3] >= NTRK || a[4] < 1u || a[4] > 6u || a[5] < 1u || a[5] > 4u) ? 1u : 0u;
            ts_ensure_defaults();
            if (!rc) {
                ts_trk_cfg_t *tc = &ts_cfg.trk[a[3]];
                tc->base_oct = a[4];
                tc->oct_span = tc->tur_span = tc->mkv_span = tc->mrp_span = tc->poly_span = a[5];
                ui.force = 1;
            }
            ed_b(87u);
            ed_b(2u);
            ed_b(1u);
            ed_b(rc);
            ed_b(ti & 0x7Fu);
            ed_b((uint32_t)ts_cfg.trk[ti].base_oct & 0x7Fu);
            ed_b((uint32_t)ts_cfg.trk[ti].oct_span & 0x7Fu);
            return 1;
        }
        if (sub == 2u) {
            uint32_t rc = (n < 5u || a[3] >= NTRK || a[4] >= SGEN_N) ? 1u : 0u;
            uint32_t pm = 0u, k;
            sgen_ensure_defaults();
            if (!rc) {
                sgen.mode = a[4];
                if (n >= 9u) {
                    switch (sgen.mode) {
                    case SGEN_GRIDS:
                        sgen.g_x = (uint8_t)clamp((int32_t)a[5], 0, 127);
                        sgen.g_y = (uint8_t)clamp((int32_t)a[6], 0, 127);
                        sgen.g_fill = (uint8_t)clamp((int32_t)a[7], 0, 127);
                        sgen.g_chaos = (uint8_t)clamp((int32_t)a[8], 0, 127);
                        break;
                    case SGEN_MARBL:
                        sgen.m_deja = (uint8_t)clamp((int32_t)a[5], 0, 127);
                        sgen.m_bias = (uint8_t)clamp((int32_t)a[6], 0, 127);
                        sgen.m_steps = (uint8_t)clamp((int32_t)a[7], 0, 127);
                        sgen.m_seed = a[8] ? a[8] : 1u;
                        break;
                    case SGEN_TB3PO:
                        sgen.t_dens = (uint8_t)clamp((int32_t)a[5], 0, 127);
                        sgen.t_acc = (uint8_t)clamp((int32_t)a[6], 0, 127);
                        sgen.t_slide = (uint8_t)clamp((int32_t)a[7], 0, 127);
                        sgen.t_seed = a[8] ? a[8] : 1u;
                        break;
                    case SGEN_HARM:
                        sgen.h_prog = (uint8_t)(a[5] % 6u);
                        sgen.h_dens = (uint8_t)clamp((int32_t)a[6], 0, 127);
                        sgen.h_all = a[7] ? 1u : 0u;
                        sgen.h_seed = a[8] ? a[8] : 1u;
                        break;
                    case SGEN_CA1D:
                        sgen.ca_rule = (uint8_t)(a[5] & 3u);
                        sgen.ca_dens = (uint8_t)clamp((int32_t)a[6], 10, 100);
                        sgen.ca_oct = (uint8_t)clamp((int32_t)a[7], 1, 3);
                        sgen.ca_seed = a[8] ? a[8] : 1u;
                        break;
                    case SGEN_EUCMKV:
                        sgen.em_steps = (uint8_t)clamp((int32_t)a[5], 4, 32);
                        sgen.em_pulses = (uint8_t)clamp((int32_t)a[6], 1, sgen.em_steps);
                        sgen.em_leap = (uint8_t)clamp((int32_t)a[7], 0, 100);
                        sgen.em_seed = a[8] ? a[8] : 1u;
                        break;
                    case SGEN_CNTRPT:
                        sgen.cp_motion = (uint8_t)(a[5] & 3u);
                        sgen.cp_ref = (uint8_t)clamp((int32_t)a[6], 0, (int32_t)NTRK);
                        sgen.cp_dens = (uint8_t)clamp((int32_t)a[7], 16, 100);
                        sgen.cp_seed = a[8] ? a[8] : 1u;
                        break;
                    case SGEN_TONNETZ:
                        sgen_th.tn_root = (uint8_t)(a[5] % 12u);
                        sgen_th.tn_rule = (uint8_t)(a[6] % 6u);
                        sgen_th.tn_voicing = (uint8_t)(a[7] & 3u);
                        sgen_th.tn_seed = a[8] ? a[8] : 1u;
                        break;
                    case SGEN_LSYS:
                        sgen_th.ls_axiom = (uint8_t)(a[5] % 6u);
                        sgen_th.ls_gen = (uint8_t)clamp((int32_t)a[6], 1, 4);
                        sgen_th.ls_angle = (uint8_t)clamp((int32_t)a[7], 1, 7);
                        sgen_th.ls_seed = a[8] ? a[8] : 1u;
                        break;
                    case SGEN_TINTIN:
                        sgen_th.tt_mode = (uint8_t)(a[5] % 6u);
                        sgen_th.tt_m_dir = (uint8_t)(a[6] % 5u);
                        sgen_th.tt_t_chord = (uint8_t)(a[7] & 3u);
                        sgen_th.tt_seed = a[8] ? a[8] : 1u;
                        break;
                    case SGEN_SIEVES:
                        sgen_ma.sv_expr = (uint8_t)(a[5] % SV_EXPR_N);
                        sgen_ma.sv_m1 = (uint8_t)clamp((int32_t)a[6], 2, 13);
                        sgen_ma.sv_m2 = (uint8_t)clamp((int32_t)a[7], 2, 13);
                        sgen_ma.sv_seed = a[8] ? a[8] : 1u;
                        break;
                    case SGEN_MESSIAEN:
                        sgen_ma.ms_mode = (uint8_t)(a[5] % 7u);
                        sgen_ma.ms_transp = (uint8_t)(a[6] % 12u);
                        sgen_ma.ms_palin = (uint8_t)(a[7] % 6u);
                        sgen_ma.ms_seed = a[8] ? a[8] : 1u;
                        break;
                    case SGEN_VOICELDR:
                        sgen_ma.vl_prog = (uint8_t)(a[5] % VL_PROG_N);
                        sgen_ma.vl_orn = (uint8_t)clamp((int32_t)a[6], 0, 100);
                        sgen_ma.vl_bass = a[7] ? 1u : 0u;
                        sgen_ma.vl_seed = a[8] ? a[8] : 1u;
                        break;
                    case SGEN_LIFE2D:
                        sgen_sp.l2_preset = (uint8_t)(a[5] % SGEN_L2_PRESET_N);
                        sgen_sp.l2_rule = (uint8_t)(a[6] % SGEN_L2_RULE_N);
                        sgen_sp.l2_gens = (uint8_t)clamp((int32_t)a[7], 0, 32);
                        sgen_sp.l2_seed = a[8] ? a[8] : 1u;
                        sgen_l2d_custom = 0u;
                        break;
                    case SGEN_PENDULUM:
                        sgen_sp.pd_count = (uint8_t)clamp((int32_t)a[5], 3, 8);
                        sgen_sp.pd_spread = (uint8_t)clamp((int32_t)a[6], 1, 127);
                        sgen_sp.pd_grav = (uint8_t)clamp((int32_t)a[7], 1, 127);
                        sgen_sp.pd_seed = a[8] ? a[8] : 1u;
                        break;
                    case SGEN_BOIDS:
                        sgen_sp.bd_sep = a[5];
                        sgen_sp.bd_align = a[6];
                        sgen_sp.bd_cohes = a[7];
                        sgen_sp.bd_seed = a[8] ? a[8] : 1u;
                        break;
                    case SGEN_RUNGLER:
                        sgen_ch.rg_chaos = a[5];
                        sgen_ch.rg_ratio = (uint8_t)clamp((int32_t)a[6], 1, 16);
                        sgen_ch.rg_bits = (uint8_t)clamp((int32_t)a[7], 4, 16);
                        sgen_ch.rg_seed = a[8] ? a[8] : 1u;
                        break;
                    case SGEN_GENETIC:
                        sgen_ch.gn_target = (uint8_t)(a[5] % SGEN_GN_TARGET_N);
                        sgen_ch.gn_mut = (uint8_t)clamp((int32_t)a[6], 0, 100);
                        sgen_ch.gn_xover = (uint8_t)clamp((int32_t)a[7], 0, 100);
                        sgen_ch.gn_seed = a[8] ? a[8] : 1u;
                        break;
                    case SGEN_FACTOR_ORACLE:
                        sgen_ac_ensure_defaults();
                        sgen_ac.fo_recomb = (uint8_t)clamp((int32_t)a[5], 0, 100);
                        sgen_ac.fo_min_lrs = (uint8_t)clamp((int32_t)a[6], 0, 8);
                        sgen_ac.fo_ref = (uint8_t)(a[7] % NTRK);
                        sgen_ac.fo_seed = a[8] ? a[8] : 1u;
                        break;
                    case SGEN_HMM_VITERBI:
                        sgen_ac_ensure_defaults();
                        sgen_ac.hv_ref = (uint8_t)(a[5] % NTRK);
                        sgen_ac.hv_style = (uint8_t)(a[6] & 1u);
                        sgen_ac.hv_apply_ccond = a[7] ? 1u : 0u;
                        sgen_ac.hv_seed = a[8] ? a[8] : 1u;
                        break;
                    case SGEN_PCFG_HARM:
                        sgen_ac_ensure_defaults();
                        sgen_ac.pc_depth = (uint8_t)clamp((int32_t)a[5], 1, 3);
                        sgen_ac.pc_sec_dom = (uint8_t)clamp((int32_t)a[6], 0, 100);
                        sgen_ac.pc_bars = (uint8_t)clamp((int32_t)a[7], 2, 16);
                        sgen_ac.pc_seed = a[8] ? a[8] : 1u;
                        break;
                    case SGEN_WITEK_SYNC:
                        sgen_ac_ensure_defaults();
                        sgen_ac.wk_target = (uint8_t)clamp((int32_t)a[5], 0, 100);
                        sgen_ac.wk_bars = (uint8_t)clamp((int32_t)a[6], 1, 4);
                        sgen_ac.wk_mode = (uint8_t)(a[7] & 1u);
                        sgen_ac.wk_seed = a[8] ? a[8] : 1u;
                        break;
                    case SGEN_XRONOMORPH:
                        sgen_ac_ensure_defaults();
                        sgen_ac.xm_mode = (uint8_t)(a[5] % 3u);
                        sgen_ac.xm_a = (uint8_t)clamp((int32_t)a[6], 1, 32);
                        sgen_ac.xm_b = (uint8_t)clamp((int32_t)a[7], 1, 16);
                        sgen_ac.xm_seed = a[8] ? a[8] : 1u;
                        break;
                    case SGEN_SCHILLINGER:
                        sgen_ac_ensure_defaults();
                        sgen_ac.sc_a = (uint8_t)clamp((int32_t)a[5], 2, 9);
                        sgen_ac.sc_b = (uint8_t)clamp((int32_t)a[6], 2, 9);
                        sgen_ac.sc_kind = (uint8_t)(a[7] & 1u);
                        sgen_ac.sc_seed = a[8] ? a[8] : 1u;
                        break;
                    case SGEN_HAWKES:
                        sgen_ac_ensure_defaults();
                        sgen_ac.hk_mu = (uint8_t)clamp((int32_t)a[5], 1, 100);
                        sgen_ac.hk_alpha = (uint8_t)clamp((int32_t)a[6], 0, 100);
                        sgen_ac.hk_beta = (uint8_t)clamp((int32_t)a[7], 5, 100);
                        sgen_ac.hk_seed = a[8] ? a[8] : 1u;
                        break;
                    case SGEN_XENAKIS_CLOUD:
                        sgen_ac_ensure_defaults();
                        sgen_ac.xc_dist = (uint8_t)(a[5] & 1u);
                        sgen_ac.xc_shape = (uint8_t)clamp((int32_t)a[6], 1, 100);
                        sgen_ac.xc_rate = (uint8_t)clamp((int32_t)a[7], 1, 100);
                        sgen_ac.xc_seed = a[8] ? a[8] : 1u;
                        break;
                    case SGEN_PINK_1F:
                        sgen_ac_ensure_defaults();
                        sgen_ac.pk_exp = (uint8_t)clamp((int32_t)a[5], 0, 100);
                        sgen_ac.pk_oct = (uint8_t)clamp((int32_t)a[6], 1, 3);
                        sgen_ac.pk_dens = (uint8_t)clamp((int32_t)a[7], 10, 100);
                        sgen_ac.pk_seed = a[8] ? a[8] : 1u;
                        break;
                    case SGEN_MAP_ELITES:
                        sgen_fr_ensure_defaults();
                        sgen_fr.me_dens_bin = (uint8_t)(a[5] % SGEN_ME_BINS);
                        sgen_fr.me_sync_bin = (uint8_t)(a[6] % SGEN_ME_BINS);
                        sgen_fr.me_iters = (uint8_t)clamp((int32_t)a[7], 16, 127);
                        sgen_fr.me_seed = a[8] ? a[8] : 1u;
                        break;
                    case SGEN_CHIMERA_SPIKE:
                        sgen_fr_ensure_defaults();
                        sgen_fr.cs_mode = (uint8_t)(a[5] & 1u);
                        sgen_fr.cs_preset = (uint8_t)(a[6] % 4u);
                        sgen_fr.cs_drive = (uint8_t)clamp((int32_t)a[7], 1, 127);
                        sgen_fr.cs_seed = a[8] ? a[8] : 1u;
                        break;
                    case SGEN_HILBERT_TONNETZ:
                        sgen_fr_ensure_defaults();
                        sgen_fr.hb_order = (uint8_t)clamp((int32_t)a[5], 2, 4);
                        sgen_fr.hb_vel_map = (uint8_t)clamp((int32_t)a[6], 0, 100);
                        sgen_fr.hb_cut_map = (uint8_t)clamp((int32_t)a[7], 0, 100);
                        sgen_fr.hb_seed = a[8] ? a[8] : 1u;
                        break;
                    case SGEN_PETRI_NET:
                        sgen_fr_ensure_defaults();
                        sgen_fr.pn_topo = (uint8_t)(a[5] % 3u);
                        sgen_fr.pn_tokens = (uint8_t)clamp((int32_t)a[6], 1, 8);
                        sgen_fr.pn_prob = (uint8_t)clamp((int32_t)a[7], 10, 100);
                        sgen_fr.pn_seed = a[8] ? a[8] : 1u;
                        break;
                    default: break;
                    }
                }
#ifdef UNLEASHED_UI_GEN_H
                sgenu_build_preview(&trk[ti]);
#else
                {
                    static step_t ed_snap[NTRK][NSTEP] __attribute__((section(".pool")));
                    int16_t sl[NTRK];
                    for (k = 0u; k < NTRK; k++) {
                        memcpy(ed_snap[k], trk[k].step, sizeof ed_snap[k]);
                        sl[k] = trk[k].p[P_SLEN];
                    }
                    sgen_apply(&trk[ti]);
                    for (k = 0u; k < NTRK; k++)
                        memcpy(sgen_prev_steps[k], trk[k].step, sizeof sgen_prev_steps[k]);
                    for (k = 0u; k < NTRK; k++) {
                        memcpy(trk[k].step, ed_snap[k], sizeof trk[k].step);
                        trk[k].p[P_SLEN] = sl[k];
                    }
                    if (sgen.mode == SGEN_HARM && sgen.h_all) {
                        for (k = 0u; k < NTRK; k++) sgen_prev_valid[k] = 1u;
                        sgen_prev_all = 1u;
                    } else {
                        sgen_prev_valid[ti] = 1u;
                        sgen_prev_all = 0u;
                    }
                    sgen_prev_audition = 1u;
                }
#endif
                ui.force = 1;
            }
            for (k = 0u; k < NTRK; k++)
                if (sgen_prev_valid[k]) pm |= (1u << k);
            ed_b(87u);
            ed_b(2u);
            ed_b(2u);
            ed_b(rc);
            ed_b(ti & 0x7Fu);
            ed_b((uint32_t)sgen.mode & 0x7Fu);
            ed_b(pm & 0x7Fu);
            return 1;
        }
        if (sub == 3u) {
            uint32_t rc = (n >= 4u && a[3] >= NTRK) ? 1u : 0u;
            uint32_t active = 0u, i, len;
            if (!rc) {
                track_t *t = &trk[ti];
#ifdef UNLEASHED_UI_GEN_H
                if (!sgenu_print_to_step(t)) rc = 1u;
#else
                if (sgen_prev_valid[ti]) {
                    memcpy(t->step, sgen_prev_steps[ti], sizeof t->step);
                    sgen_prev_valid[ti] = 0u;
                    sgen_prev_all = 0u;
                }
#endif
                len = (uint32_t)clamp(t->p[P_SLEN], 1, NSTEP);
                for (i = 0u; i < len; i++)
                    if (t->step[i].time == ST_NOTE && (t->step[i].n || t->step[i].hit)) active++;
            }
            ed_b(87u);
            ed_b(2u);
            ed_b(3u);
            ed_b(rc);
            ed_b(ti & 0x7Fu);
            ed_b(active > 127u ? 127u : active);
            return 1;
        }
        if (sub == 4u) {
            /* sub=4: LIFE2D interactive cell/generation control [87, 2, 4, trk, act, x, y] */
            uint32_t rc = (n < 5u || a[3] >= NTRK) ? 1u : 0u;
            uint32_t alive = 0u, y, x;
            sgen_ensure_defaults();
            if (!rc) {
                uint32_t act = a[4];
                sgen.mode = SGEN_LIFE2D;
                if (act == 0u && n >= 7u) {
                    sgen_life2d_toggle_cell((uint32_t)a[5] & 15u, (uint32_t)a[6] & 15u);
                } else if (act == 1u) {
                    sgen_life2d_step_gen();
                } else if (act == 2u) {
                    sgen_l2d_custom = 0u;
                } else {
                    rc = 1u;
                }
                if (!rc) {
#ifdef UNLEASHED_UI_GEN_H
                    sgenu_build_preview(&trk[ti]);
#else
                    sgen_run_life2d(&trk[ti], sgen_prev_steps[ti], NSTEP);
                    sgen_prev_valid[ti] = 1u;
                    sgen_prev_audition = 1u;
#endif
                    ui.force = 1;
                }
            }
            for (y = 0u; y < 16u; y++)
                for (x = 0u; x < 16u; x++)
                    if ((sgen_l2d_grid[y] >> x) & 1u) alive++;
            ed_b(87u);
            ed_b(2u);
            ed_b(4u);
            ed_b(rc);
            ed_b(ti & 0x7Fu);
            ed_b(alive > 127u ? 127u : alive);
            return 1;
        }
        if (sub == 5u) {
            /* sub=5: GENETIC breeder control [87, 2, 5, trk, act, arg1, arg2] */
            uint32_t rc = (n < 5u || a[3] >= NTRK) ? 1u : 0u;
            sgen_ensure_defaults();
            if (!rc) {
                uint32_t act = a[4];
                sgen.mode = SGEN_GENETIC;
                if (act == 0u) {
                    sgen_genetic_evolve_step();
                } else if (act == 1u && n >= 6u) {
                    sgen_genetic_toggle_lock((uint32_t)a[5] & 15u);
                } else if (act == 2u && n >= 7u) {
                    sgen_genetic_set_rating((uint32_t)a[5] % SGEN_GN_POP, (uint8_t)clamp((int32_t)a[6], 0, 100));
                } else {
                    rc = 1u;
                }
                if (!rc) {
#ifdef UNLEASHED_UI_GEN_H
                    sgenu_build_preview(&trk[ti]);
#else
                    sgen_run_genetic(&trk[ti], sgen_prev_steps[ti], NSTEP);
                    sgen_prev_valid[ti] = 1u;
                    sgen_prev_audition = 1u;
#endif
                    ui.force = 1;
                }
            }
            ed_b(87u);
            ed_b(2u);
            ed_b(5u);
            ed_b(rc);
            ed_b(ti & 0x7Fu);
            ed_b((uint32_t)sgen_ch.gn_gen & 0x7Fu);
            ed_b((uint32_t)(sgen_gn_fitness[0] > 127u ? 127u : sgen_gn_fitness[0]));
            return 1;
        }
        if (sub == 6u) {
            /* sub=6: TONNETZ / BOIDS XYZ steering [87, 2, 6, trk, mode_sel, x7, y7, z7] */
            uint32_t rc = (n < 8u || a[3] >= NTRK) ? 1u : 0u;
            uint32_t msel = n >= 5u ? a[4] : 0u;
            sgen_ensure_defaults();
            if (!rc) {
                if (msel == 0u) {
                    sgen.mode = SGEN_BOIDS;
                    sgen_sp.bd_attr_x = a[5] & 0x7Fu;
                    sgen_sp.bd_attr_y = a[6] & 0x7Fu;
                    sgen_sp.bd_attr_z = a[7] & 0x7Fu;
                } else {
                    sgen.mode = SGEN_TONNETZ;
                    sgen_th.tn_root = (uint8_t)(a[5] % 12u);
                    sgen_th.tn_rule = (uint8_t)(a[6] % 6u);
                    sgen_th.tn_voicing = (uint8_t)(a[7] & 3u);
                }
#ifdef UNLEASHED_UI_GEN_H
                sgenu_build_preview(&trk[ti]);
#else
                if (sgen.mode == SGEN_BOIDS) sgen_run_boids(&trk[ti], sgen_prev_steps[ti], NSTEP);
                else sgen_run_tonnetz(&trk[ti], sgen_prev_steps[ti], NSTEP);
                sgen_prev_valid[ti] = 1u;
                sgen_prev_audition = 1u;
#endif
                ui.force = 1;
            }
            ed_b(87u);
            ed_b(2u);
            ed_b(6u);
            ed_b(rc);
            ed_b(ti & 0x7Fu);
            ed_b(msel & 0x7Fu);
            return 1;
        }
        ed_b(87u);
        ed_b(2u);
        ed_b(sub & 0x7Fu);
        ed_b(1u);
        return 1;
    }

    if (ns == 3u) {
        /* Reserved placeholder for Wave 5 */
        ed_b(87u);
        ed_b(3u);
        ed_b(sub & 0x7Fu);
        ed_b(0u); /* rc = 0 info probe */
        ed_b(0u);
        return 1;
    }

    if (ns == 4u) {
        if (sub == 0u) {
            uint32_t off, on;
            parts_normalize();
            off = parts_off_mask();
            on  = parts_on_mask();
            ed_b(87u);
            ed_b(4u);
            ed_b(0u);
            ed_b(0u); /* rc = 0 */
            ed_b((uint32_t)NTRK & 0x7Fu);
            ed_b(off & 0x7Fu);
            ed_b((off >> 7) & 0x01u);
            ed_b(on & 0x7Fu);
            ed_b((on >> 7) & 0x01u);
            return 1;
        }
        if (sub == 1u) {
            uint32_t ti   = n >= 4u ? a[3] : 127u;
            uint32_t mode = n >= 5u ? a[4] : 2u; /* 0=ON, 1=OFF, 2=TOGGLE */
            uint32_t rc = 0u, off, on;
            if (ti >= NTRK || mode > 2u) {
                rc = 1u;
            } else {
                int want_off = (mode == 2u) ? (part_off(ti) ? 0 : 1) : (mode == 1u ? 1 : 0);
                if (!parts_set_off(ti, want_off))
                    rc = 1u; /* MIN 1 PART ON invariant */
                else
                    ui.force = 1;
            }
            off = parts_off_mask();
            on  = parts_on_mask();
            ed_b(87u);
            ed_b(4u);
            ed_b(1u);
            ed_b(rc);
            ed_b((uint32_t)NTRK & 0x7Fu);
            ed_b(off & 0x7Fu);
            ed_b((off >> 7) & 0x01u);
            ed_b(on & 0x7Fu);
            ed_b((on >> 7) & 0x01u);
            return 1;
        }
        ed_b(87u);
        ed_b(4u);
        ed_b(sub & 0x7Fu);
        ed_b(1u);
        return 1;
    }

    ed_b(87u);
    ed_b(ns & 0x7Fu);
    ed_b(1u);
    return 1;
}

#endif /* FL_ED_CRV_EXT_OPS_C */
