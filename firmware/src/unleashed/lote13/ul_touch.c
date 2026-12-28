/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 * Lote UI-4 / Punto 3 (v0.39): Optional direct touchscreen controller (`touch1`).
 * Works identically across 240x240 STD, 240x240 DETAIL, and 480x272 WIDE layouts using ul_lay.
 */
#ifndef UL_TOUCH_C
#define UL_TOUCH_C

static int layer_touch(uint32_t kind, int32_t x, int32_t y);

#ifndef UL_TOUCH_EVENTS_DEFINED
#define UL_TOUCH_EVENTS_DEFINED 1
enum {
    UL_TOUCH_DOWN   = 0,
    UL_TOUCH_MOVE   = 1,
    UL_TOUCH_UP     = 2,
    UL_TOUCH_CANCEL = 3
};
#endif

enum {
    TOUCH_Z_NONE = 0,
    TOUCH_Z_CONFIRM,
    TOUCH_Z_MENU,
    TOUCH_Z_NAME,
    TOUCH_Z_CARD,
    TOUCH_Z_WIDE_MIX,
    TOUCH_Z_XYZ,
    TOUCH_Z_XYZ_HOLD,
    TOUCH_Z_EDIT_LAYER,
    TOUCH_Z_FILT,
    TOUCH_Z_SHAPER,
    TOUCH_Z_MSEG,
    TOUCH_Z_PARTS,
    TOUCH_Z_LIST,
    TOUCH_Z_ROLL,
    TOUCH_Z_FOOT,
    TOUCH_Z_TESSERA,
    TOUCH_Z_MI_PRO,
    TOUCH_Z_SMAT,
    TOUCH_Z_MODPRO,
    TOUCH_Z_WAVE_PRO,
    TOUCH_Z_WAYPNTS,
    TOUCH_Z_TAPE,
    TOUCH_Z_ARP,
    TOUCH_Z_LAYER,
    TOUCH_Z_FX,
    TOUCH_Z_VITALIS,
    TOUCH_Z_DRAW_FLT,
    TOUCH_Z_PATH2D,
    TOUCH_Z_SCENE_MAT,
    TOUCH_Z_VOCOD,
    TOUCH_Z_V220_ENG,
    TOUCH_Z_HOME_QUICK,
    TOUCH_Z_HOME_SCOPE
};

static int16_t ul_draw_last_band = -1;
static uint8_t ul_draw_last_val = 50u;
static uint8_t ul_path2d_drag_node = 0u;

static struct {
    uint8_t active;
    uint8_t zone;
    uint8_t row;
    uint8_t col;
    int32_t ptr_id;
    int32_t start_x;
    int32_t start_y;
    int32_t last_x;
    int32_t last_y;
    int32_t accum_x;
    int32_t accum_y;
    uint8_t dragged;
} ul_touch_st;

static void ul_touch_card_turn(uint32_t row, uint32_t col, int32_t s)
{
    if (!s) return;
    col &= 3u;
    if (row == 0u) {
        if (ui.home) {
            track_t *ht = TSEL;
            uint32_t pid = ul_home_slot_param(col & 3u, &ht, 0);
            int16_t *vp = &ht->p[pid];
            const param_desc_t *d = track_desc(ht, pid);
            if (part_off((uint32_t)(ht - trk))) {
                ui_message("PART OFF (PARTS 2)");
                return;
            }
            orig_note(vp, ht);
            *vp = (int16_t)param_turn(d, *vp, accel(EN_K1 + col, s, d->fmt == F_ENUM ? 0 : d->max - d->min));
            motion_capture(ht, pid, *vp);
            ml_knob(ht, pid);
        } else {
            edit_param(col, s);
        }
        ui.hot_col = (uint8_t)col;
        ui.hot_t = 40;
    } else if (row == 1u && ul_view_dense_active() && ul_lay.card2_h) {
        if (ui.home) {
            track_t *ht = TSEL;
            uint32_t pid = ul_home_slot_param(4u + (col & 3u), &ht, 0);
            int16_t *vp = &ht->p[pid];
            const param_desc_t *d = track_desc(ht, pid);
            if (part_off((uint32_t)(ht - trk))) {
                ui_message("PART OFF (PARTS 2)");
                return;
            }
            orig_note(vp, ht);
            *vp = (int16_t)param_turn(d, *vp, accel(EN_K1 + col, s, d->fmt == F_ENUM ? 0 : d->max - d->min));
            motion_capture(ht, pid, *vp);
            ml_knob(ht, pid);
        } else if (ul_lay.comp_page < NPAGES) {
            const page_t *prev_over = page_over;
            page_over = &PAGES[ul_lay.comp_page];
            edit_param(col, s);
            page_over = prev_over;
        }
        ui.hot_col = (uint8_t)(4u + col);
        ui.hot_t = 40;
    }
    ui.force = 1;
}

static void ul_touch_apply_xyz(int32_t x, int32_t y, int is_up)
{
    uint32_t ti = song.sel % NTRK;
    ul_xyz_trk_t *xc = &ul_xyz_cfg[ti];
    uint32_t g_cur = cur_page()->graph;
    int32_t gx = (int32_t)ul_lay.graph_x, gy = (int32_t)ul_lay.graph_y;
    int32_t gw = (int32_t)(ul_lay.graph_w ? ul_lay.graph_w : 240u);
    int32_t gh = (int32_t)(ul_lay.graph_h ? ul_lay.graph_h : 240u);
    int32_t px0 = (g_cur == GR_XYZ) ? gx + 16 : gx + 24;
    int32_t py0 = (g_cur == GR_XYZ) ? gy + 26 : gy + 20;
    int32_t pw = (g_cur == GR_XYZ) ? (gw > 32 ? gw - 32 : gw) : (gw > 48 ? gw - 48 : gw);
    int32_t ph = (g_cur == GR_XYZ) ? (gh > 52 ? gh - 52 : gh) : (gh > 30 ? gh - 30 : gh);
    if (is_up) {
        if (!xc->hold) {
            xc->z = 0u;
            if (xc->x_off || xc->y_off)
                ul_xyz_spring[ti] = 1u;
        } else {
            xc->z = 127u;
        }
        ul_xyz_latched[ti] = 0u;
        ui.force = 1;
        return;
    }
    int32_t rx = clamp(x - px0, 0, pw);
    int32_t ry = clamp(py0 + ph - y, 0, ph);
    ul_xyz_spring[ti] = 0u;
    xc->x_off = (int8_t)clamp((rx * 127) / (pw ? pw : 1) - 64, -64, 63);
    xc->y_off = (int8_t)clamp((ry * 127) / (ph ? ph : 1) - 64, -64, 63);
    xc->z = 127u;
    ul_xyz_latched[ti] = 0u;
    ui.force = 1;
}

static void ul_touch_apply_shaper(int32_t x, int32_t y)
{
    uint32_t ti = song.sel % NTRK;
    uint32_t tgt = ul_ui_shp_tgt[ti] & 1u;
    ul_shaper_t *sp = &ul_lfo_shp[ti][tgt];
    int32_t gx = (int32_t)ul_lay.graph_x, gy = (int32_t)ul_lay.graph_y;
    int32_t gw = (int32_t)(ul_lay.graph_w ? ul_lay.graph_w : 240u);
    int32_t gh = (int32_t)(ul_lay.graph_h ? ul_lay.graph_h : 122u);
    int32_t steps = sp->steps >= 2u && sp->steps <= UL_SHP_NODES ? (int32_t)sp->steps : (int32_t)UL_SHP_NODES;
    int32_t nd = clamp((clamp(x - gx, 0, gw - 1) * steps) / (gw ? gw : 1), 0, steps - 1);
    int32_t py0 = gy + 16, ph = gh > 24 ? (gh - 24) : gh;
    int32_t ny = clamp(y - py0, 0, ph);
    int32_t val = 100 - (ny * 200) / (ph ? ph : 1);
    ul_ui_shp_node[ti] = (uint8_t)nd;
    sp->val[nd] = (int8_t)clamp(val, -100, 100);
    ui.force = 1;
}

static void ul_touch_apply_mseg(int32_t x, int32_t y)
{
    uint32_t ti = song.sel % NTRK;
    ul_mseg_t *cfg = &ul_mseg_cfg[ti];
    int32_t gx = (int32_t)ul_lay.graph_x, gy = (int32_t)ul_lay.graph_y;
    int32_t gw = (int32_t)(ul_lay.graph_w ? ul_lay.graph_w : 240u);
    int32_t gh = (int32_t)(ul_lay.graph_h ? ul_lay.graph_h : 122u);
    int32_t pts = cfg->pts >= 2u && cfg->pts <= UL_MSEG_PTS ? (int32_t)cfg->pts : (int32_t)UL_MSEG_PTS;
    int32_t pt = clamp((clamp(x - gx, 0, gw - 1) * pts) / (gw ? gw : 1), 0, pts - 1);
    int32_t py0 = gy + 16, ph = gh > 24 ? (gh - 24) : gh;
    int32_t ny = clamp(y - py0, 0, ph);
    int32_t val = 100 - (ny * 200) / (ph ? ph : 1);
    if (!cfg->mode) {
        uint32_t k;
        cfg->mode = MSEG_ONE;
        cfg->rate = 64u; cfg->pts = 8u; cfg->loop_s = 1u; cfg->loop_e = 6u;
        for (k = 0; k < UL_MSEG_PTS; k++) cfg->dur[k] = 32u;
    }
    ul_ui_mseg_pt[ti] = (uint8_t)pt;
    cfg->lvl[pt] = (int8_t)clamp(val, -100, 100);
    ui.force = 1;
}

static void ul_touch_wide_mix_drag(uint32_t ti, int32_t x)
{
    if (ti >= NTRK) return;
    if (ul_is_hd()) {
        /* HD right aux console row: level bar occupies aux_x + 209 .. aux_x + 303 (94 px) */
        int32_t bar_x = (int32_t)ul_aux_x() + 209;
        if (x >= bar_x - 6 && x <= bar_x + 100) {
            int32_t lv = clamp((clamp(x - bar_x, 0, 94) * 127) / 94, 0, 127);
            trk[ti].p[P_LEVEL] = (int16_t)lv;
            ui.force = 1;
        }
        return;
    }
    /* Lower-right live mixer row (480w): bar occupies x = 243 + 96 .. + 76 = 339..415 */
    if (x >= 330) {
        int32_t lv = clamp((clamp(x - 339, 0, 76) * 127) / 76, 0, 127);
        trk[ti].p[P_LEVEL] = (int16_t)lv;
        ui.force = 1;
    }
}

static int ul_touch_vocod(int32_t kind, int32_t rx, int32_t ry, int32_t gw, int32_t gh)
{
    uint32_t ti = song.sel % NTRK;
    ul_voc_trk_t *vc = &ul_voc_cfg[ti];
    int32_t pw = gw > 0 ? (ul_is_hd() ? (int32_t)ul_half_w() : 240) : 240;
    int32_t s_rx;
    if (rx < 0 || rx >= pw)
        return 0;
    s_rx = (pw == 240) ? rx : (rx * 240) / pw;

    if (kind == UL_TOUCH_DOWN) {
        if (s_rx >= 164 && s_rx < 236 && ry >= 2 && ry < (gh >= 280 ? 28 : 19)) {
            uint8_t prev = vc->src;
            vc->src = (uint8_t)((vc->src + 1u) % VOC_SRC_N);
            if (vc->src && vc->mix == 0u) vc->mix = 100u;
            if (vc->src == VOC_FILE && ul_voc_file.loaded && !ul_voc_file.playing) {
                ul_voc_file.pos = 0u;
                ul_voc_file.playing = 1u;
            }
            if ((prev == VOC_EXT) != (vc->src == VOC_EXT))
                ul_voc_notify_ext_change(ti, vc->src == VOC_EXT);
            ui.force = 1;
            return 1;
        }
        if (gh >= 165 && vc->src == VOC_FILE && ul_voc_file.loaded && ul_voc_file.len > 0u &&
            ry >= (gh >= 280 ? 28 : 20) && ry < (gh >= 280 ? 60 : 42) && s_rx >= 144 && s_rx <= 232) {
            ul_voc_file.pos = (uint32_t)(((uint64_t)clamp(s_rx - 152, 0, 74) * ul_voc_file.len) / 74u);
            ui.force = 1;
            return 1;
        }
        if (gh >= 165 && ry >= gh - (gh >= 280 ? 32 : 24) && ry < gh - 2) {
            if (s_rx >= 8 && s_rx < 47) {
                uint8_t prev = vc->src;
                vc->src = (vc->src == VOC_EXT) ? VOC_OFF : VOC_EXT;
                if (vc->src == VOC_EXT && vc->mix == 0u) vc->mix = 100u;
                if ((prev == VOC_EXT) != (vc->src == VOC_EXT))
                    ul_voc_notify_ext_change(ti, vc->src == VOC_EXT);
                ui.force = 1;
                return 1;
            }
            if (s_rx >= 49 && s_rx < 88) {
                uint8_t prev = vc->src;
                if (vc->src != VOC_FILE) {
                    vc->src = VOC_FILE;
                    if (vc->mix == 0u) vc->mix = 100u;
                    if (ul_voc_file.loaded) {
                        ul_voc_file.pos = 0u;
                        ul_voc_file.playing = 1u;
                    }
                } else if (ul_voc_file.loaded) {
                    if (ul_voc_file.playing) {
                        ul_voc_file.playing = 0u;
                    } else {
                        ul_voc_file.pos = 0u;
                        ul_voc_file.playing = 1u;
                    }
                }
                if ((prev == VOC_EXT) != (vc->src == VOC_EXT))
                    ul_voc_notify_ext_change(ti, vc->src == VOC_EXT);
                ui.force = 1;
                return 1;
            }
            if (s_rx >= 90 && s_rx < 131) {
                ul_voc_file.loop = (uint8_t)!ul_voc_file.loop;
                ui.force = 1;
                return 1;
            }
            if (s_rx >= 133 && s_rx < 174) {
                vc->flags ^= VOC_F_MUTE_MOD;
                ui.force = 1;
                return 1;
            }
            if (s_rx >= 176 && s_rx <= 232) {
                int32_t delta = (s_rx < 204) ? -5 : 5;
                vc->mod_gain = (int8_t)clamp((int32_t)vc->mod_gain + delta, -50, 50);
                ui.force = 1;
                return 1;
            }
        }
        return 0;
    }

    if (kind == UL_TOUCH_MOVE) {
        if (gh >= 165 && vc->src == VOC_FILE && ul_voc_file.loaded && ul_voc_file.len > 0u &&
            ry >= (gh >= 280 ? 24 : 18) && ry < (gh >= 280 ? 64 : 44) && s_rx >= 136 && s_rx <= 236) {
            ul_voc_file.pos = (uint32_t)(((uint64_t)clamp(s_rx - 152, 0, 74) * ul_voc_file.len) / 74u);
            ui.force = 1;
            return 1;
        }
    }
    return 0;
}

#ifdef UNLEASHED_UL_V100_SERUM2_H
static void ul_touch_apply_draw_flt(uint32_t g, int32_t rx, int32_t ry, int32_t gh, int interpolate)
{
    uint32_t ti = song.sel % NTRK;
    int32_t pw = ul_is_hd() ? (int32_t)ul_half_w() : 240;
    int32_t span = pw > 36 ? (pw - 28) : 212;
    int32_t top = (g == GR_TWIN1) ? ((gh >= 150) ? 24 : 8) : (ul_is_hd() ? 42 : ((gh >= 150) ? 8 : (8 * gh / 100)));
    int32_t bot = (g == GR_TWIN1) ? ((gh >= 150) ? (gh - 24) : (gh - 8)) : (ul_is_hd() ? (gh - 48) : ((gh >= 150) ? 96 : (88 * gh / 100)));
    int32_t hgt = bot - top;
    int32_t b1 = clamp(((rx - 14) * (int32_t)UL_DRAW_FLT_BANDS) / span, 0, (int32_t)UL_DRAW_FLT_BANDS - 1);
    int32_t v1 = clamp(100 - ((ry - top) * 100) / (hgt > 0 ? hgt : 1), 0, 100);
    int32_t b0 = b1, v0 = v1, b;

    ul_draw_flt_ensure(ti);
    if (interpolate && ul_draw_last_band >= 0 && ul_draw_last_band < (int16_t)UL_DRAW_FLT_BANDS) {
        b0 = ul_draw_last_band;
        v0 = ul_draw_last_val;
        if (b0 > b1) {
            int32_t tb = b0, tv = v0;
            b0 = b1; v0 = v1;
            b1 = tb; v1 = tv;
        }
    }
    for (b = b0; b <= b1; b++) {
        int32_t s = b1 - b0;
        int32_t gv = (s > 0) ? (v0 + ((v1 - v0) * (b - b0)) / s) : v1;
        ul_draw_flt_set_band(ti, (uint32_t)b, (uint8_t)clamp(gv, 0, 100), ul_draw_flt[ti].q[b]);
    }
    ul_draw_last_band = (int16_t)b1;
    ul_draw_last_val = (uint8_t)v1;
    ui.force = 1;
}

static void ul_touch_apply_path2d(int32_t lx, int32_t ry, int32_t gh, int is_down)
{
    uint32_t ti = song.sel % NTRK;
    int32_t right_w = ul_is_hd() ? (int32_t)(ul_lay.host_w - ul_half_w()) : 240;
    int32_t hd = (right_w >= 340 && gh >= 240);
    int32_t by = hd ? 42 : 28, foot_h = hd ? 48 : 32;
    int32_t box_h = hd ? (gh - by - foot_h - 18) : (gh - 76);
    int32_t x0 = hd ? 20 : 18, pw = right_w > 48 ? (right_w - (hd ? 40 : 36)) : 204;
    int32_t y0 = by + 6, ph_b = box_h - 12;
    int32_t x100 = clamp(((lx - x0) * 100) / (pw > 0 ? pw : 1), 0, 100);
    int32_t y100 = clamp(((y0 + ph_b - ry) * 100) / (ph_b > 0 ? ph_b : 1), 0, 100);
    ul_lfo_v100_t *st = &ul_lfo_v100[ti][0];
    ul_lfo_v100_ensure(ti, 0u);
    if (is_down) {
        uint32_t k, best = 0u;
        int32_t best_d2 = 0x7FFFFFFF;
        for (k = 0u; k < UL_PATH2D_NODES; k++) {
            int32_t dx = (int32_t)st->x[k] - x100;
            int32_t dy = (int32_t)st->y[k] - y100;
            int32_t d2 = dx * dx + dy * dy;
            if (d2 < best_d2) {
                best_d2 = d2;
                best = k;
            }
        }
        ul_path2d_drag_node = (uint8_t)best;
    }
    st->x[ul_path2d_drag_node % UL_PATH2D_NODES] = (uint8_t)x100;
    st->y[ul_path2d_drag_node % UL_PATH2D_NODES] = (uint8_t)y100;
    ui.force = 1;
}
#endif

static int ul_touch_list_pick(int32_t ry, int32_t y0, int32_t pitch, int32_t nrows,
                                uint32_t cur, uint32_t total, uint32_t *out)
{
    int32_t row, half, max_first, first;
    if (!total || ry < y0 || nrows <= 0)
        return 0;
    row = (ry - y0) / pitch;
    if (row < 0 || row >= nrows)
        return 0;
    half = nrows / 2;
    max_first = (int32_t)total > nrows ? (int32_t)total - nrows : 0;
    first = clamp((int32_t)cur - half, 0, max_first);
    if ((uint32_t)(first + row) >= total)
        return 0;
    *out = (uint32_t)(first + row);
    return 1;
}

static int32_t ul_touch_list_tap(uint32_t g, int32_t x, int32_t y)
{
    int32_t gx = (int32_t)ul_lay.graph_x;
    int32_t gy = (int32_t)(ul_lay.graph_y ? ul_lay.graph_y : Y_GRAPH);
    int32_t gw = (int32_t)(ul_lay.graph_w ? ul_lay.graph_w : 240u);
    int32_t gh = (int32_t)(ul_lay.graph_h ? ul_lay.graph_h : H_GRAPH);
    int32_t hd = (gw >= 640);
    int32_t list_w = hd ? gw : 240;
    int32_t rx = x - gx, ry = y - gy;
    uint32_t target = 0u;
    if (rx < 0 || rx >= list_w || ry < 0 || ry >= gh)
        return 0;

    if (g == GR_BROWSE || g == GR_BFIND) {
        int32_t pitch = hd ? 28 : 17;
        int32_t y0 = hd ? ((g == GR_BFIND) ? 48 : 44) : ((g == GR_BFIND) ? 23 : 3);
        int32_t nrows = hd ? ((g == GR_BFIND) ? clamp((gh - 56) / 28, 6, 12) : clamp((gh - 50) / 28, 6, 13))
                           : ((g == GR_BFIND) ? clamp((gh - 25) / 17, 5, 16) : clamp((gh - 6) / 17, 7, 18));
        int32_t star_x = hd ? (gw - 44) : 204;
        int32_t row;
        uint32_t total = 0u, cur;
        if (g == GR_BROWSE && hd && ry >= 8 && ry < 34) {
            if (rx >= 360 && rx < 452) {
                br_eng_only = (uint8_t)!br_eng_only;
                br_sig = 0u;
                ui.force = 1;
                return 1;
            }
#ifdef PRESET_TAXONOMY_LUT_H
            if (rx >= 458 && rx < 554) {
                br_tax_cat = (uint8_t)((br_tax_cat + 1u) % (UL_TAX_CAT_N + 1u));
                br_tax_sub = 0u;
                br_sig = 0u;
                ui.force = 1;
                return 1;
            }
            if (rx >= 558 && rx < 654) {
                br_tax_sub = (uint8_t)((br_tax_sub + 1u) % (UL_TAX_SUB_N + 1u));
                br_sig = 0u;
                ui.force = 1;
                return 1;
            }
            if (rx >= 658 && rx < 730) {
                br_tax_tag = (uint8_t)((br_tax_tag + 1u) % (UL_TAX_TAG_N + 1u));
                br_sig = 0u;
                ui.force = 1;
                return 1;
            }
#endif
        }
        if (g == GR_BFIND) {
            if (hd && ry >= 8 && ry < 36 && rx >= 218 && rx < 314) {
                br_sort_az = (uint8_t)!br_sort_az;
                br_sig = 0u;
                ui.force = 1;
                return 1;
            }
            if (hd && ry >= 8 && ry < 36 && rx >= 322 && rx < 410) {
                br_eng_only = (uint8_t)!br_eng_only;
                br_sig = 0u;
                ui.force = 1;
                return 1;
            }
            if (!hd && ry >= 2 && ry < 19 && rx >= 116 && rx < 162) {
                br_sort_az = (uint8_t)!br_sort_az;
                br_sig = 0u;
                ui.force = 1;
                return 1;
            }
            if (!hd && ry >= 2 && ry < 19 && rx >= 164 && rx < 196) {
                br_eng_only = (uint8_t)!br_eng_only;
                br_sig = 0u;
                ui.force = 1;
                return 1;
            }
        }
        if (ry < y0)
            return 0;
        row = (ry - y0) / pitch;
        if (row < 0 || row >= nrows)
            return 0;
        if (part_off(song.sel)) {
            ui_message("PART OFF (PARTS 2)");
            return 1;
        }
        cur = preset_pos(&total);
        if (!total)
            return 1;
        target = preset_visible_n(cur, total, (uint32_t)row, (uint32_t)nrows);
        if (target < total) {
            if (rx >= star_x) {
                uint32_t pk = 0u, pe = preset_at(target, &pk);
                if (pk == PRESET_INIT_SLOT) {
                    ui_message("SAVE INIT FIRST");
                } else {
                    int now_fav = !favorite_has(pe, pk);
                    if (favorite_set(pe, pk, now_fav)) {
                        br_sig = 0u;
                        settings_later();
                        ui_message(now_fav ? "FAV ADDED" : "FAV REMOVED");
                        ui.force = 1;
                    }
                }
                return 1;
            }
            if (target != cur) {
                preset_go(target);
                ui.force = 1;
            }
        }
        return 1;
    }
    if (g == GR_PATS) {
#if FELUCCA_UNLEASHED
        if (hd) {
            int32_t hw = (int32_t)ul_half_w();
            int32_t cw = (hw - 24 - 12) / 5;
            int32_t gi;
            if (rx >= hw)
                return 0;
            /* Genre chips (2 rows x 5) */
            for (gi = 0; gi < 10; gi++) {
                int32_t cx = 12 + (gi % 5) * (cw + 3);
                int32_t cy = (gi < 5) ? 33 : 54;
                if (rx >= cx && rx < cx + cw && ry >= cy && ry < cy + 18) {
                    ul_phr_genre = (uint8_t)gi;
                    ui.ppick = 0u;
                    if (ul_phr_prev.active && pat_filt_count() > 0u)
                        ul_phr_preview_start(song.sel, pat_pick_global());
                    ui.force = 1;
                    return 1;
                }
            }
            {
                int32_t y0 = 82, pitch = 26;
                int32_t nrows = clamp((gh - 88) / pitch, 5, 12);
                uint32_t cur = pat_pick(), total = pat_filt_count();
                if (total == 0u || !ul_touch_list_pick(ry, y0, pitch, nrows, cur, total, &target))
                    return 0;
                ui.ppick = (uint8_t)target;
                if (ul_phr_auto_prev || ul_phr_prev.active)
                    ul_phr_preview_start(song.sel, pat_pick_global());
                ui.force = 1;
                return 1;
            }
        }
#endif
    }
    if (g == GR_USER || g == GR_PATS || g == GR_EVENTS) {
        int32_t y0 = hd ? 44 : 3;
        int32_t pitch = hd ? 28 : 17;
        int32_t nrows = hd ? clamp((gh - (g == GR_EVENTS ? 52 : 50)) / 28, 6, 13)
                           : clamp((gh - 6) / 17, 7, 18);
        uint32_t cur, total;
        if (hd && g == GR_EVENTS && rx >= 514)
            return 0;
        if (g == GR_USER) {
            cur = ui.uslot;
            total = UP_SLOTS;
        } else if (g == GR_PATS) {
            cur = pat_pick();
            total = pat_filt_count();
        } else {
            total = ev_list(ev_rw_buf);
            cur = ev_row(total);
        }
        if (!ul_touch_list_pick(ry, y0, pitch, nrows, cur, total, &target))
            return 0;
        if (target != cur) {
            edit_param(0u, (int32_t)target - (int32_t)cur);
            ui.force = 1;
        }
        return 1;
    }
    if (g == GR_SLOTS) {
        int32_t y0 = hd ? 46 : 12;
        int32_t pitch = hd ? 38 : 26;
        int32_t nrows = hd ? clamp((gh - 52) / 38, 4, (int32_t)PROJ_SLOTS)
                           : clamp((gh - 16) / 26, 4, (int32_t)PROJ_SLOTS);
        uint32_t cur = (uint32_t)clamp(song.g[G_SLOT] - 1, 0, (int32_t)PROJ_SLOTS - 1);
        if (!ul_touch_list_pick(ry, y0, pitch, nrows, cur, PROJ_SLOTS, &target))
            return 0;
        if ((int32_t)target + 1 != song.g[G_SLOT]) {
            edit_param(0u, ((int32_t)target + 1) - song.g[G_SLOT]);
            ui.force = 1;
        }
        return 1;
    }
    if (g == GR_FILES) {
        int32_t nrows = hd ? clamp((gh - 56) / 28, 6, 12) : clamp((gh - 30) / 23, 4, 12);
        int32_t y0 = hd ? 48 : 26;
        int32_t pitch = hd ? 28 : 23;
        uint32_t cnt, cur, bopen, total;
        if (hd) {
            if (ry >= 8 && ry < 34 && rx >= 16) {
                int32_t tab = (rx - 16) / 70;
                if (tab >= 0 && tab < (int32_t)FS1_KIND_N && (rx - 16) % 70 < 66) {
                    fs1_ui_set_kind((uint32_t)tab);
                    ui.force = 1;
                    return 1;
                }
            }
        } else if (ry >= 4 && ry < 20 && rx >= 4) {
            int32_t tab = (rx - 4) / 21;
            if (tab >= 0 && tab < (int32_t)FS1_KIND_N && (rx - 4) % 21 < 20) {
                fs1_ui_set_kind((uint32_t)tab);
                ui.force = 1;
                return 1;
            }
        }
        if (!fs1_ui_avail() || ry < y0)
            return 0;
        cnt = fs1_ui_count();
        cur = fs1_ui_cur();
        bopen = (uint32_t)fs1_ui_bank_open();
        total = bopen ? cnt : cnt + 1u;
        if (!ul_touch_list_pick(ry, y0, pitch, nrows, cur, total, &target))
            return 0;
        if (target != cur) {
            fs1_ui_move((int32_t)target - (int32_t)cur);
            ui.force = 1;
        }
        return 1;
    }
    return 0;
}

static int32_t ul_touch_event(int32_t kind, int32_t x, int32_t y, int32_t ptr_id)
{
    int32_t sw, sh;
    uint32_t g;
    ul_lay_sync();
    sw = (int32_t)(ul_lay.scr_w ? ul_lay.scr_w : 240u);
    sh = (int32_t)(ul_lay.scr_h ? ul_lay.scr_h : 240u);
    g = (!ui.home && ui.page < NPAGES) ? PAGES[ui.page].graph : GR_NONE;

    if (kind == UL_TOUCH_CANCEL || (kind != UL_TOUCH_DOWN && !ul_touch_st.active)) {
        if (kind == UL_TOUCH_CANCEL && ul_touch_st.active) {
            if (ul_touch_st.zone == TOUCH_Z_LAYER)
                layer_touch((uint32_t)kind, x, y);
            else if (ul_touch_st.zone == TOUCH_Z_FX)
                graph_fx_touch((uint32_t)kind, x - (int32_t)ul_lay.graph_x, y - (int32_t)ul_lay.graph_y,
                               (int32_t)ul_lay.graph_w, (int32_t)ul_lay.graph_h);
            else if (ul_touch_st.zone == TOUCH_Z_VITALIS)
                ul_vitalis_ui_touch(kind, x - (int32_t)ul_lay.graph_x, y - (int32_t)ul_lay.graph_y,
                                    (int32_t)ul_lay.graph_w, (int32_t)ul_lay.graph_h);
            else if (ul_touch_st.zone == TOUCH_Z_MENU)
                menu_touch((uint32_t)kind, x, y);
            else if (ul_touch_st.zone == TOUCH_Z_NAME)
                name_touch((uint32_t)kind, x, y);
        }
        ul_touch_st.active = 0u;
        ul_touch_st.zone = TOUCH_Z_NONE;
        return 0;
    }

    if (kind == UL_TOUCH_DOWN) {
        scrn.idle = fm1_ms;
        memset(&ul_touch_st, 0, sizeof ul_touch_st);
        ul_touch_st.active = 1u;
        ul_touch_st.ptr_id = ptr_id;
        ul_touch_st.start_x = ul_touch_st.last_x = x;
        ul_touch_st.start_y = ul_touch_st.last_y = y;

        /* Modal confirmation dialog */
        if (ui.confirm) {
            ul_touch_st.zone = TOUCH_Z_CONFIRM;
            return 1;
        }
        /* Settings / About / Info menu */
        if (ui.menu) {
            ul_touch_st.zone = TOUCH_Z_MENU;
            menu_touch((uint32_t)kind, x, y);
            return 1;
        }
        /* QWERTY Name Editor */
        if (name_on() && !ui.uboot) {
            ul_touch_st.zone = TOUCH_Z_NAME;
            name_touch((uint32_t)kind, x, y);
            return 1;
        }
        if (ui.layer == LAYER_EDIT && !ui.uboot && !name_on()) {
            int32_t gy = (int32_t)(ul_lay.graph_y ? ul_lay.graph_y : Y_GRAPH);
            int32_t gh = (int32_t)(ul_lay.graph_h ? ul_lay.graph_h : H_GRAPH);
            if (sw >= 480 && y >= gy && y < gy + gh) {
                ul_touch_st.zone = TOUCH_Z_EDIT_LAYER;
                return 1;
            }
            return 0;
        }
        if (ui.layer && !ui.uboot && !name_on() && layer_touch((uint32_t)kind, x, y)) {
            ul_touch_st.zone = TOUCH_Z_LAYER;
            return 1;
        }
        if (ui.uboot || ui.layer || name_on())
            return 0;

        /* Row 1 cards (K1..4) */
        {
            int32_t cspan = ul_is_hd() ? 400 : 240;
            int32_t cx0 = ul_is_hd() ? 8 : 0;
            int32_t cstride = ul_is_hd() ? 98 : 60;
            if (x >= (int32_t)ul_lay.card_x && x < (int32_t)ul_lay.card_x + cspan &&
                y >= (int32_t)ul_lay.card_y && y < (int32_t)(ul_lay.card_y + ul_lay.card_h)) {
                uint32_t col = (uint32_t)clamp((x - (int32_t)ul_lay.card_x - cx0) / cstride, 0, 3);
                ul_touch_st.zone = TOUCH_Z_CARD;
                ul_touch_st.row = 0u;
                ul_touch_st.col = (uint8_t)col;
                if (act_cols()) {
                    ui.act = (uint8_t)(col + 1u);
                } else {
                    ui.hot_col = (uint8_t)col;
                    ui.hot_t = 40;
                }
                ui.force = 1;
                return 1;
            }
            /* Row 2 cards ([ARP]+K1..4) when visible in DETAIL or WIDE */
            if (ul_view_dense_active() && ul_lay.card2_h &&
                x >= (int32_t)ul_lay.card2_x && x < (int32_t)ul_lay.card2_x + cspan &&
                y >= (int32_t)ul_lay.card2_y && y < (int32_t)(ul_lay.card2_y + ul_lay.card2_h)) {
                int32_t c2x0 = ul_is_hd() ? 6 : 0;
                uint32_t col = (uint32_t)clamp((x - (int32_t)ul_lay.card2_x - c2x0) / cstride, 0, 3);
                ul_touch_st.zone = TOUCH_Z_CARD;
                ul_touch_st.row = 1u;
                ul_touch_st.col = (uint8_t)col;
                ui.hot_col = (uint8_t)(4u + col);
                ui.hot_t = 40;
                ui.force = 1;
                return 1;
            }
            /* v5.48 HD HOME top-right universal Quick-Sculpt + Mode bar */
            if (ul_is_hd() && ui.home && ul_lay.card2_h && ul_lay.card2_x == 0u &&
                x >= (int32_t)ul_half_w() + 6 && x < sw &&
                y >= (int32_t)ul_lay.card_y && y < (int32_t)(ul_lay.card_y + ul_lay.card_h)) {
                uint32_t col = (uint32_t)clamp((x - ((int32_t)ul_half_w() + 6)) / 98, 0, 3);
                ul_touch_st.zone = TOUCH_Z_HOME_QUICK;
                ul_touch_st.col = (uint8_t)col;
                ui.force = 1;
                return 1;
            }
            /* HD HOME top-right T1..T4 track cards when companion card row is hidden */
            if (ul_is_hd() && ul_view_wide() && !ul_view_full_panel_graph() && !ul_lay.card2_h &&
                x >= (int32_t)ul_half_w() + 6 && x < sw &&
                y >= (int32_t)ul_lay.card_y && y < (int32_t)(ul_lay.card_y + ul_lay.card_h)) {
                uint32_t col = (uint32_t)clamp((x - ((int32_t)ul_half_w() + 6)) / 98, 0, 3);
                uint32_t ti = ui_bank_trk(col);
                if (!chain_busy()) {
                    if (part_off(ti))
                        parts_set_off(ti, 0);
                    track_select(ti);
                }
                ui.force = 1;
                return 1;
            }
        }
        /* Wide Mode Lower-Right Live Mixer Dock (480w 4-row / 800w 8-track console) */
        {
            uint32_t mix_y0 = (ul_is_hd() && ui.home && ul_lay.card2_h && ul_lay.card2_x == 0u)
                              ? (uint32_t)(ul_lay.card_y + ul_lay.card_h + 6u)
                              : (uint32_t)ul_lay.graph_y;
            if (ul_view_wide() && !ul_view_full_panel_graph() &&
                x >= (int32_t)(ul_is_hd() ? ul_aux_x() : 240u) &&
                y >= (int32_t)mix_y0 && y < (int32_t)ul_lay.foot_y) {
                uint32_t trk_idx;
                if (ul_is_hd()) {
                    int32_t h = (int32_t)ul_lay.foot_y - (int32_t)mix_y0 - 4;
                    int32_t footer_sp = h >= 390 ? 48 : 28;
                    int32_t row_pitch = clamp((h - 34 - footer_sp) / (int32_t)NTRK, 28, 42);
                    int32_t rel_y = y - ((int32_t)mix_y0 + 33);
                    trk_idx = (uint32_t)clamp(rel_y >= 0 ? (rel_y / row_pitch) : 0, 0, (int32_t)NTRK - 1);
                } else {
                    int32_t gh = (int32_t)(ul_lay.foot_y - mix_y0);
                    int32_t footer_sp = gh >= 180 ? 64 : (gh >= 140 ? 28 : 4);
                    int32_t max_rh = (NTRK > 4u) ? 26 : (gh >= 180 ? 34 : 25);
                    int32_t row_h = (gh - 24 - footer_sp) / (int32_t)NTRK;
                    int32_t rel_y;
                    if (row_h > max_rh) row_h = max_rh;
                    if (row_h < 10) row_h = 10;
                    rel_y = y - ((int32_t)mix_y0 + 24);
                    trk_idx = (uint32_t)clamp(rel_y / row_h, 0, (int32_t)NTRK - 1);
                }
                ul_touch_st.zone = TOUCH_Z_WIDE_MIX;
                ul_touch_st.row = (uint8_t)trk_idx;
                if (!chain_busy()) {
                    if (part_off(trk_idx))
                        parts_set_off(trk_idx, 0);
                    track_select(trk_idx);
                }
                ul_touch_wide_mix_drag(trk_idx, x);
                return 1;
            }
        }
        /* Main Visual / List / Pad Canvas */
        if (x >= (int32_t)ul_lay.graph_x && x < (int32_t)(ul_lay.graph_x + ul_lay.graph_w) &&
            y >= (int32_t)ul_lay.graph_y && y < (int32_t)(ul_lay.graph_y + ul_lay.graph_h)) {
            if (ui.home && !home_tracks()) {
                ul_touch_st.zone = TOUCH_Z_HOME_SCOPE;
                return 1;
            }
            if (!ui.home && ts_ui_page(g) && ts_ui_touch(g, UL_TOUCH_DOWN, x, y)) {
                ul_touch_st.zone = TOUCH_Z_TESSERA;
                return 1;
            }
            if (!ui.home && mi_pro_ui_page(g) && mi_pro_ui_touch(g, UL_TOUCH_DOWN, x, y)) {
                ul_touch_st.zone = TOUCH_Z_MI_PRO;
                return 1;
            }
            if (!ui.home && (g == GR_SMAT || g == GR_SMGRID) &&
                ul_smat_ui_touch(g, UL_TOUCH_DOWN, x - (int32_t)ul_lay.graph_x, y - (int32_t)ul_lay.graph_y,
                                 (int32_t)ul_lay.graph_w, (int32_t)ul_lay.graph_h)) {
                ul_touch_st.zone = TOUCH_Z_SMAT;
                return 1;
            }
            if (!ui.home && ul_modpro_ui_page(g) &&
                ul_modpro_touch(g, UL_TOUCH_DOWN, x - (int32_t)ul_lay.graph_x, y - (int32_t)ul_lay.graph_y,
                                (int32_t)ul_lay.graph_w, (int32_t)ul_lay.graph_h)) {
                ul_touch_st.zone = TOUCH_Z_MODPRO;
                return 1;
            }
            if (!ui.home && ul_wave_pro_ui_page(g) && ul_wave_pro_ui_touch(g, UL_TOUCH_DOWN, x, y)) {
                ul_touch_st.zone = TOUCH_Z_WAVE_PRO;
                return 1;
            }
            if (!ui.home && (ul_wp_ui_page(g) || ul_h8_tmpl_ui_page(g)) &&
                ul_wp_touch(g, UL_TOUCH_DOWN, x - (int32_t)ul_lay.graph_x, y - (int32_t)ul_lay.graph_y,
                            (int32_t)ul_lay.graph_w, (int32_t)ul_lay.graph_h)) {
                ul_touch_st.zone = TOUCH_Z_WAYPNTS;
                return 1;
            }
            if (!ui.home && ul_tape_ui_page(g) &&
                ul_tape_touch(g, UL_TOUCH_DOWN, x - (int32_t)ul_lay.graph_x, y - (int32_t)ul_lay.graph_y,
                              (int32_t)ul_lay.graph_w, (int32_t)ul_lay.graph_h)) {
                ul_touch_st.zone = TOUCH_Z_TAPE;
                return 1;
            }
            if (!ui.home && (g == GR_ARP_PRO || g == GR_ARP_TAP || g == GR_TS_MIX) &&
                ul_arp_ui_touch(g, UL_TOUCH_DOWN, x - (int32_t)ul_lay.graph_x, y - (int32_t)ul_lay.graph_y,
                                (int32_t)ul_lay.graph_w, (int32_t)ul_lay.graph_h)) {
                ul_touch_st.zone = TOUCH_Z_ARP;
                return 1;
            }
            if (!ui.home && g == GR_FX &&
                graph_fx_touch((uint32_t)kind, x - (int32_t)ul_lay.graph_x, y - (int32_t)ul_lay.graph_y,
                               (int32_t)ul_lay.graph_w, (int32_t)ul_lay.graph_h)) {
                ul_touch_st.zone = TOUCH_Z_FX;
                return 1;
            }
            if (!ui.home && ul_v547_ui_page(g) &&
                ul_v547_ui_touch(g, x - (int32_t)ul_lay.graph_x, y - (int32_t)ul_lay.graph_y,
                                 (int32_t)(ul_lay.graph_w ? ul_lay.graph_w : 396u),
                                 (int32_t)(ul_lay.graph_h ? ul_lay.graph_h : 240u))) {
                return 1;
            }
            if (!ui.home && (g == GR_VITALIS ||
                             (ui.page < NPAGES && PAGES[ui.page].scope == SC_ENGINE &&
                              TSEL->eng_req % NENGINES == ENGI_VITALIS)) &&
                ul_vitalis_ui_touch(UL_TOUCH_DOWN, x - (int32_t)ul_lay.graph_x, y - (int32_t)ul_lay.graph_y,
                                    (int32_t)ul_lay.graph_w, (int32_t)ul_lay.graph_h)) {
                ul_touch_st.zone = TOUCH_Z_VITALIS;
                return 1;
            }
            if (!ui.home && g == GR_VOCOD &&
                ul_touch_vocod(UL_TOUCH_DOWN, x - (int32_t)ul_lay.graph_x, y - (int32_t)ul_lay.graph_y,
                               (int32_t)(ul_lay.graph_w ? ul_lay.graph_w : 240u),
                               (int32_t)(ul_lay.graph_h ? ul_lay.graph_h : 240u))) {
                ul_touch_st.zone = TOUCH_Z_VOCOD;
                return 1;
            }
            if (!ui.home && ui.page < NPAGES && PAGES[ui.page].scope == SC_ENGINE && PAGES[ui.page].graph == GR_NONE &&
                ul_v220_eng_touch(TSEL->eng_req % NENGINES, UL_TOUCH_DOWN,
                                  x - (int32_t)ul_lay.graph_x, y - (int32_t)ul_lay.graph_y,
                                  (int32_t)ul_lay.graph_w, (int32_t)ul_lay.graph_h)) {
                ul_touch_st.zone = TOUCH_Z_V220_ENG;
                return 1;
            }
            if (!ui.home && g == GR_SLCR &&
                ul_slicer_touch(TSEL, x - (int32_t)ul_lay.graph_x, y - (int32_t)ul_lay.graph_y,
                                (int32_t)ul_lay.graph_w, (int32_t)ul_lay.graph_h)) {
                ui.force = 1;
                return 1;
            }
            {
                int32_t pw = ul_is_hd() ? (int32_t)ul_half_w() : 240;
                if (!ui.home && g == GR_XYZ &&
                    x >= (int32_t)ul_lay.graph_x + pw - 74 && x <= (int32_t)ul_lay.graph_x + pw - 6 &&
                    y >= (int32_t)ul_lay.graph_y + 2 && y <= (int32_t)ul_lay.graph_y + (ul_is_hd() ? 30 : 26)) {
                    ul_touch_st.zone = TOUCH_Z_XYZ_HOLD;
                    return 1;
                }
            }
            if (!ui.home && (g == GR_XYZ || g == GR_XYZ_MAP)) {
                ul_touch_st.zone = TOUCH_Z_XYZ;
                ul_touch_apply_xyz(x, y, 0);
                return 1;
            }
            if (!ui.home && g == GR_FILT) {
#ifdef UNLEASHED_UL_V100_SERUM2_H
                int32_t rx = x - (int32_t)ul_lay.graph_x;
                int32_t ry = y - (int32_t)ul_lay.graph_y;
                int32_t pw = ul_is_hd() ? (int32_t)ul_half_w() : 240;
                int32_t gh = (int32_t)(ul_lay.graph_h ? ul_lay.graph_h : 240u);
                int wide = (gh >= 150);
                uint32_t ti = song.sel % NTRK;
                if (ul_is_hd() ? (rx >= pw - 96 && rx < pw - 8 && ry >= 6 && ry < 38)
                               : ((wide && rx >= pw - 68 && rx < pw - 12 && ry >= 97 && ry < 118) ||
                                  (!wide && rx >= pw - 68 && rx < pw - 12 && ry >= 2 && ry < 20))) {
                    ul_draw_flt_ensure(ti);
                    ul_draw_flt[ti].on ^= 1u;
                    ui.force = 1;
                    ul_touch_st.zone = TOUCH_Z_SCENE_MAT;
                    return 1;
                }
                if (ul_draw_flt[ti].on && rx >= 10 && rx < pw - 10 &&
                    ry >= (ul_is_hd() ? 40 : 4) && ry <= (ul_is_hd() ? (gh - 48) : (wide ? 100 : (88 * gh / 100 + 4)))) {
                    ul_draw_last_band = -1;
                    ul_touch_st.zone = TOUCH_Z_DRAW_FLT;
                    ul_touch_apply_draw_flt(g, rx, ry, gh, 0);
                    return 1;
                }
#endif
                ul_touch_st.zone = TOUCH_Z_FILT;
                return 1;
            }
#ifdef UNLEASHED_UL_V100_SERUM2_H
            if (!ui.home && g == GR_TWIN1) {
                int32_t rx = x - (int32_t)ul_lay.graph_x;
                int32_t ry = y - (int32_t)ul_lay.graph_y;
                int32_t pw = ul_is_hd() ? (int32_t)ul_half_w() : 240;
                int32_t gh = (int32_t)(ul_lay.graph_h ? ul_lay.graph_h : 240u);
                uint32_t ti = song.sel % NTRK;
                if (gh >= 150 && rx >= (pw / 2 - 26) && rx < (pw / 2 + 26) && ry >= 0 && ry < 22) {
                    ul_draw_flt_ensure(ti);
                    ul_draw_flt[ti].on ^= 1u;
                    ui.force = 1;
                    ul_touch_st.zone = TOUCH_Z_SCENE_MAT;
                    return 1;
                }
                if (ul_draw_flt[ti].on && rx >= 10 && rx < pw - 10 && ry >= 20 && ry <= gh - 20) {
                    ul_draw_last_band = -1;
                    ul_touch_st.zone = TOUCH_Z_DRAW_FLT;
                    ul_touch_apply_draw_flt(g, rx, ry, gh, 0);
                    return 1;
                }
            }
            if (!ui.home && g == GR_LFO && ul_view_full_panel_graph() && TSEL->p[P_LWAVE] == 10) {
                int32_t rx = x - (int32_t)ul_lay.graph_x;
                int32_t ry = y - (int32_t)ul_lay.graph_y;
                int32_t gh = (int32_t)(ul_lay.graph_h ? ul_lay.graph_h : 240u);
                int32_t hw = (int32_t)ul_half_w();
                int32_t lx = rx - hw;
                if (rx >= hw && lx >= 10 && lx < hw - 10) {
                    if (ry >= 28 && ry < gh - 48) {
                        ul_touch_st.zone = TOUCH_Z_PATH2D;
                        ul_touch_apply_path2d(lx, ry, gh, 1);
                        return 1;
                    }
                    if (ry >= gh - 40 && ry < gh - 8 && lx >= hw - 100) {
                        uint32_t ti = song.sel % NTRK;
                        ul_lfo_v100_ensure(ti, 0u);
                        ul_lfo_v100_set_preset(ti, 0u, (ul_lfo_v100[ti][0].preset + 1u) % UL_PATH2D_PRESETS);
                        ui.force = 1;
                        ul_touch_st.zone = TOUCH_Z_SCENE_MAT;
                        return 1;
                    }
                }
            }
            if (!ui.home && (g == GR_GEN || g == GR_GEN2 || g == GR_GEN3 || g == GR_GEN4)) {
                int32_t rx = x - (int32_t)ul_lay.graph_x;
                int32_t ry = y - (int32_t)ul_lay.graph_y;
                int32_t pw = ul_is_hd() ? (int32_t)ul_half_w() : 240;
                int32_t gh = (int32_t)(ul_lay.graph_h ? ul_lay.graph_h : 240u);
                if (rx >= pw - 102 && rx < pw - 4 && ry >= 2 && ry <= (gh >= 280 ? 28 : 22)) {
                    sgenu_print_to_step(TSEL);
                    ul_touch_st.zone = TOUCH_Z_SCENE_MAT;
                    return 1;
                }
                if (sgenu_touch_left_480(g, rx, ry, gh)) {
                    ul_touch_st.zone = TOUCH_Z_SCENE_MAT;
                    return 1;
                }
                if ((g == GR_GEN2 || g == GR_GEN3 || g == GR_GEN4) && rx >= 0 && rx < pw &&
                    ry >= gh - (gh >= 280 ? 26 : 20)) {
                    sgenu_print_to_step(TSEL);
                    ul_touch_st.zone = TOUCH_Z_SCENE_MAT;
                    return 1;
                }
            }
            if (!ui.home && ul_view_full_panel_graph() && g == GR_PATS) {
                int32_t rx = x - (int32_t)ul_lay.graph_x;
                int32_t ry = y - (int32_t)ul_lay.graph_y;
                int32_t gh = (int32_t)(ul_lay.graph_h ? ul_lay.graph_h : 240u);
                int32_t hw = (int32_t)ul_half_w();
                int32_t lx = rx - hw;
                if (rx >= hw && lx >= 0 && lx < hw) {
                    int32_t px0 = 12, iw = hw - 24;
                    int32_t by = gh - 56, bh = 42, bg4 = 6, bw4 = (iw - 3 * bg4) / 4;
                    /* v5.45: Dedicated ▲ / ▼ phrase step buttons */
                    if (ry >= 6 && ry < 30) {
                        uint32_t fn = pat_filt_count();
                        if (lx >= px0 + iw - 122 && lx < px0 + iw - 90 && fn > 0u) {
                            if (ui.ppick > 0u) ui.ppick--;
                            if (ul_phr_auto_prev || ul_phr_prev.active)
                                ul_phr_preview_start(song.sel, pat_pick_global());
                            ui.force = 1;
                            return 1;
                        }
                        if (lx >= px0 + iw - 86 && lx < px0 + iw - 54 && fn > 0u) {
                            if (ui.ppick + 1u < fn) ui.ppick++;
                            if (ul_phr_auto_prev || ul_phr_prev.active)
                                ul_phr_preview_start(song.sel, pat_pick_global());
                            ui.force = 1;
                            return 1;
                        }
                    }
                    if (ry >= by && ry < by + bh) {
                        if (lx >= px0 && lx < px0 + bw4) {
                            if (pat_filt_count() > 0u)
                                ul_phr_preview_toggle(song.sel, pat_pick_global());
                        } else if (lx >= px0 + bw4 + bg4 && lx < px0 + 2 * bw4 + bg4) {
                            ul_phr_auto_prev = (uint8_t)!ul_phr_auto_prev;
                            ui_message(ul_phr_auto_prev ? "AUTO PREVIEW ON" : "AUTO PREVIEW OFF");
                        } else if (lx >= px0 + 2 * (bw4 + bg4) && lx < px0 + 3 * bw4 + 2 * bg4) {
                            if (chain_busy()) ui_message("STOP TO EDIT");
                            else if (pat_filt_count() > 0u) {
                                if (pat_needs_confirm(TSEL)) confirm_open(CF_LOAD_PAT, song.sel);
                                else pat_load_ui(TSEL, pat_pick_global());
                            }
                        } else if (lx >= px0 + 3 * (bw4 + bg4) && lx < px0 + iw) {
                            (void)ul_usr_phr_save_track(TSEL, 0);
                            ul_phr_genre = 9u;
                        }
                        ui.force = 1;
                        return 1;
                    }
                }
            }
            if (!ui.home && ul_view_full_panel_graph() &&
                (g == GR_SONG || (g == GR_TS_MIX && ul_scene_mat_has_activity()))) {
                int32_t rx = x - (int32_t)ul_lay.graph_x;
                int32_t ry = y - (int32_t)ul_lay.graph_y;
                int32_t gh = (int32_t)(ul_lay.graph_h ? ul_lay.graph_h : 240u);
                int32_t hw = (int32_t)ul_half_w();
                int32_t lx = rx - hw;
                if (rx >= hw && lx >= 0 && lx < hw) {
                    int32_t hd_s = ul_is_hd();
                    int32_t px0 = hd_s ? 12 : 10, iw = hw - 2 * px0;
                    int32_t hdr_y = hd_s ? 42 : 28, hdr_h = hd_s ? 24 : 16;
                    int32_t foot_h = hd_s ? 42 : 26;
                    int32_t rows_top = hdr_y + hdr_h + (hd_s ? 8 : 4);
                    uint32_t nshow = hd_s ? NTRK : 4u;
                    int32_t avail_h = gh - foot_h - (hd_s ? 16 : 12) - rows_top;
                    int32_t pitch_y = clamp(avail_h / (int32_t)nshow, 18, hd_s ? 35 : 30);
                    int32_t cell_h = pitch_y - (hd_s ? 6 : 4);
                    int32_t trk_w = hd_s ? 48 : 26, col_x0 = px0 + trk_w + (hd_s ? 8 : 4);
                    int32_t col_stride = (iw - trk_w - (hd_s ? 8 : 4)) / (int32_t)UL_SMAT4_SCENES;
                    int32_t cell_w = col_stride - (hd_s ? 6 : 4);
                    int32_t col_end = col_x0 + 4 * col_stride;
                    ul_scene_mat_ensure();
                    if (ry >= hdr_y && ry < hdr_y + hdr_h && lx >= col_x0 && lx < col_end && (lx - col_x0) % col_stride < cell_w) {
                        uint32_t col = (uint32_t)((lx - col_x0) / col_stride);
                        if (col < UL_SMAT4_SCENES) {
                            ul_scene_mat_launch_scene(col);
                            if (ul_scene_mat.quant == 0u) {
                                uint32_t r;
                                for (r = 0u; r < NTRK; r++) {
                                    uint32_t pat = ul_scene_mat.clip_pat[r][col];
                                    if (pat >= 1u && pat <= NPATTERNS)
                                        load_pat16(&trk[r], PATTERNS[pat - 1u].note, PATTERNS[pat - 1u].flags);
                                }
                            }
                            ui.force = 1;
                            ul_touch_st.zone = TOUCH_Z_SCENE_MAT;
                            return 1;
                        }
                    }
                    if (ry >= rows_top && ry < rows_top + (int32_t)nshow * pitch_y && lx >= col_x0 && lx < col_end &&
                        (ry - rows_top) % pitch_y < cell_h && (lx - col_x0) % col_stride < cell_w) {
                        uint32_t r_idx = (uint32_t)((ry - rows_top) / pitch_y);
                        uint32_t row = hd_s ? r_idx : (((song.sel % NTRK) / 4u) * 4u + r_idx);
                        uint32_t col = (uint32_t)((lx - col_x0) / col_stride);
                        if (row < NTRK && col < UL_SMAT4_SCENES) {
                            if (ul_scene_mat.playing_col[row] == col) {
                                ul_scene_mat_stop_trk(row);
                            } else {
                                ul_scene_mat_launch_clip(row, col);
                                if (ul_scene_mat.quant == 0u) {
                                    uint32_t pat = ul_scene_mat.clip_pat[row][col];
                                    if (pat >= 1u && pat <= NPATTERNS)
                                        load_pat16(&trk[row], PATTERNS[pat - 1u].note, PATTERNS[pat - 1u].flags);
                                }
                            }
                            ui.force = 1;
                            ul_touch_st.zone = TOUCH_Z_SCENE_MAT;
                            return 1;
                        }
                    }
                    if (ry >= gh - foot_h - 8 && ry < gh - 8) {
                        if (lx >= px0 && lx < (hd_s ? 180 : 120)) {
                            ul_scene_mat.quant = (uint8_t)((ul_scene_mat.quant + 1u) % 5u);
                            ui.force = 1;
                            ul_touch_st.zone = TOUCH_Z_SCENE_MAT;
                            return 1;
                        }
                        if (lx >= hw - 90 && lx < hw - px0) {
                            ul_scene_mat_stop_trk(song.sel % NTRK);
                            ui.force = 1;
                            ul_touch_st.zone = TOUCH_Z_SCENE_MAT;
                            return 1;
                        }
                    }
                    ul_touch_st.zone = TOUCH_Z_SCENE_MAT;
                    return 1;
                }
            }
#endif
            if (!ui.home && g == GR_SHAPER) {
                ul_touch_st.zone = TOUCH_Z_SHAPER;
                ul_touch_apply_shaper(x, y);
                return 1;
            }
            if (!ui.home && g == GR_MSEG) {
                ul_touch_st.zone = TOUCH_Z_MSEG;
                ul_touch_apply_mseg(x, y);
                return 1;
            }
            if (!ui.home && (g == GR_PARTS || g == GR_PARTS2)) {
                ul_touch_st.zone = TOUCH_Z_PARTS;
                return 1;
            }
            if (!ui.home && g == GR_ROLL) {
                int32_t gw = (int32_t)(ul_lay.graph_w ? ul_lay.graph_w : 240u);
                int32_t scol = clamp(((x - (int32_t)ul_lay.graph_x) * 16) / gw, 0, 15);
                ul_touch_st.zone = TOUCH_Z_ROLL;
                ul_touch_st.col = (uint8_t)scol;
                if (song.seq_mode)
                    cursor_set(ui.bank * 16u + (uint32_t)scol);
                ui.force = 1;
                return 1;
            }
            if (!ui.home && (g == GR_MIDI_LIB || g == GR_MIDI_MIX || g == GR_MIDI_SEQ)) {
                int32_t rx = x - (int32_t)ul_lay.graph_x;
                int32_t ry = y - (int32_t)ul_lay.graph_y;
                uint32_t pgi = (g == GR_MIDI_LIB) ? 0u : (g == GR_MIDI_MIX ? 1u : 2u);
                if (ul_mlib_ui_touch(pgi, rx, ry)) {
                    ul_touch_st.zone = TOUCH_Z_LIST;
                    return 1;
                }
            }
            if (!ui.home && (g == GR_BROWSE || g == GR_FILES || g == GR_USER || g == GR_SLOTS ||
                             g == GR_PATS || g == GR_SONG || g == GR_BFIND || g == GR_EVENTS)) {
                ul_touch_st.zone = TOUCH_Z_LIST;
                return 1;
            }
        }
        /* Footer step bar */
        if (y >= (int32_t)ul_lay.foot_y && y < sh) {
            ul_touch_st.zone = TOUCH_Z_FOOT;
            return 1;
        }
        return 0;
    }

    /* MOVE or UP */
    if (kind == UL_TOUCH_MOVE) {
        int32_t dx = x - ul_touch_st.last_x;
        int32_t dy = y - ul_touch_st.last_y;
        int32_t total_dx = x - ul_touch_st.start_x;
        int32_t total_dy = y - ul_touch_st.start_y;
        ul_touch_st.last_x = x;
        ul_touch_st.last_y = y;
        if (total_dx > 4 || total_dx < -4 || total_dy > 4 || total_dy < -4)
            ul_touch_st.dragged = 1u;

        switch (ul_touch_st.zone) {
        case TOUCH_Z_HOME_QUICK: {
            static const uint32_t QPID[3] = { P_LEVEL, P_REL, P_REV };
            if (ul_touch_st.col < 3u) {
                ul_touch_st.accum_y += -dy;
                int32_t steps = ul_touch_st.accum_y / 3;
                if (steps != 0) {
                    uint32_t pid = QPID[ul_touch_st.col];
                    const param_desc_t *qd = track_desc(TSEL, pid);
                    ul_touch_st.accum_y -= steps * 3;
                    if (!part_off(song.sel)) {
                        orig_note(&TSEL->p[pid], TSEL);
                        TSEL->p[pid] = (int16_t)param_turn(qd, TSEL->p[pid], steps);
                        motion_capture(TSEL, pid, TSEL->p[pid]);
                        ml_knob(TSEL, pid);
                    }
                    ui.force = 1;
                }
            }
            return 1;
        }
        case TOUCH_Z_CARD: {
            ul_touch_st.accum_y += -dy; /* upward drag increases value */
            int32_t steps = ul_touch_st.accum_y / 3;
            if (steps != 0) {
                ul_touch_st.accum_y -= steps * 3;
                ul_touch_card_turn(ul_touch_st.row, ul_touch_st.col, steps);
            }
            return 1;
        }
        case TOUCH_Z_WIDE_MIX:
            ul_touch_wide_mix_drag(ul_touch_st.row, x);
            return 1;
        case TOUCH_Z_XYZ:
            ul_touch_apply_xyz(x, y, 0);
            return 1;
        case TOUCH_Z_TESSERA:
            return ts_ui_touch(g, UL_TOUCH_MOVE, x, y);
        case TOUCH_Z_MI_PRO:
            return mi_pro_ui_touch(g, UL_TOUCH_MOVE, x, y);
        case TOUCH_Z_SMAT:
            return ul_smat_ui_touch(g, UL_TOUCH_MOVE, x - (int32_t)ul_lay.graph_x, y - (int32_t)ul_lay.graph_y,
                                    (int32_t)ul_lay.graph_w, (int32_t)ul_lay.graph_h);
        case TOUCH_Z_MODPRO:
            return ul_modpro_touch(g, UL_TOUCH_MOVE, x - (int32_t)ul_lay.graph_x, y - (int32_t)ul_lay.graph_y,
                                   (int32_t)ul_lay.graph_w, (int32_t)ul_lay.graph_h);
        case TOUCH_Z_WAVE_PRO:
            return ul_wave_pro_ui_touch(g, UL_TOUCH_MOVE, x, y);
        case TOUCH_Z_WAYPNTS:
            return ul_wp_touch(g, UL_TOUCH_MOVE, x - (int32_t)ul_lay.graph_x, y - (int32_t)ul_lay.graph_y,
                               (int32_t)ul_lay.graph_w, (int32_t)ul_lay.graph_h);
        case TOUCH_Z_TAPE:
            return ul_tape_touch(g, UL_TOUCH_MOVE, x - (int32_t)ul_lay.graph_x, y - (int32_t)ul_lay.graph_y,
                                 (int32_t)ul_lay.graph_w, (int32_t)ul_lay.graph_h);
        case TOUCH_Z_LAYER:
            return layer_touch((uint32_t)kind, x, y);
        case TOUCH_Z_FX:
            return graph_fx_touch((uint32_t)kind, x - (int32_t)ul_lay.graph_x, y - (int32_t)ul_lay.graph_y,
                                  (int32_t)ul_lay.graph_w, (int32_t)ul_lay.graph_h);
        case TOUCH_Z_VITALIS:
            return ul_vitalis_ui_touch(UL_TOUCH_MOVE, x - (int32_t)ul_lay.graph_x, y - (int32_t)ul_lay.graph_y,
                                       (int32_t)ul_lay.graph_w, (int32_t)ul_lay.graph_h);
        case TOUCH_Z_VOCOD:
            return ul_touch_vocod(UL_TOUCH_MOVE, x - (int32_t)ul_lay.graph_x, y - (int32_t)ul_lay.graph_y,
                                  (int32_t)(ul_lay.graph_w ? ul_lay.graph_w : 240u),
                                  (int32_t)(ul_lay.graph_h ? ul_lay.graph_h : 240u));
        case TOUCH_Z_V220_ENG:
            return ul_v220_eng_touch(TSEL->eng_req % NENGINES, UL_TOUCH_MOVE,
                                     x - (int32_t)ul_lay.graph_x, y - (int32_t)ul_lay.graph_y,
                                     (int32_t)ul_lay.graph_w, (int32_t)ul_lay.graph_h);
        case TOUCH_Z_FILT: {
            ul_touch_st.accum_x += dx;
            ul_touch_st.accum_y += -dy;
            int32_t sx = ul_touch_st.accum_x / 3;
            int32_t sy = ul_touch_st.accum_y / 3;
            if (sx != 0) { ul_touch_st.accum_x -= sx * 3; ul_touch_card_turn(0u, 1u, sx); }
            if (sy != 0) { ul_touch_st.accum_y -= sy * 3; ul_touch_card_turn(0u, 2u, sy); }
            return 1;
        }
#ifdef UNLEASHED_UL_V100_SERUM2_H
        case TOUCH_Z_DRAW_FLT:
            ul_touch_apply_draw_flt(g, x - (int32_t)ul_lay.graph_x, y - (int32_t)ul_lay.graph_y,
                                    (int32_t)(ul_lay.graph_h ? ul_lay.graph_h : 240u), 1);
            return 1;
        case TOUCH_Z_PATH2D:
            ul_touch_apply_path2d(x - (int32_t)ul_lay.graph_x - (int32_t)ul_half_w(), y - (int32_t)ul_lay.graph_y,
                                  (int32_t)(ul_lay.graph_h ? ul_lay.graph_h : 240u), 0);
            return 1;
        case TOUCH_Z_SCENE_MAT:
            return 1;
#endif
        case TOUCH_Z_SHAPER:
            ul_touch_apply_shaper(x, y);
            return 1;
        case TOUCH_Z_MSEG:
            ul_touch_apply_mseg(x, y);
            return 1;
        case TOUCH_Z_LIST: {
            ul_touch_st.accum_y += -dy;
            int32_t steps = ul_touch_st.accum_y / 6;
            if (steps != 0) {
                ul_touch_st.accum_y -= steps * 6;
                if (g == GR_BFIND) {
                    if (part_off(song.sel))
                        ui_message("PART OFF (PARTS 2)");
                    else
                        preset_step(steps);
                } else if (g == GR_MIDI_LIB) {
                    edit_param(1u, steps);
                } else {
                    edit_param(0u, steps);
                }
                ui.force = 1;
            }
            return 1;
        }
        case TOUCH_Z_ROLL: {
            ul_touch_st.accum_y += -dy;
            int32_t steps = ul_touch_st.accum_y / 4;
            if (steps != 0) {
                ul_touch_st.accum_y -= steps * 4;
                edit_param(3u, steps);
                ui.force = 1;
            }
            return 1;
        }
        case TOUCH_Z_NAME:
            return name_touch((uint32_t)kind, x, y);
        case TOUCH_Z_MENU: {
            if (sw >= 480)
                menu_touch((uint32_t)kind, x, y);
            ul_touch_st.accum_y += -dy;
            ul_touch_st.accum_x += dx;
            int32_t sy = ul_touch_st.accum_y / 8;
            int32_t sx = ul_touch_st.accum_x / 8;
            if (sy != 0) {
                ul_touch_st.accum_y -= sy * 8;
                if (ui.menu == 2)
                    ui.menu_scroll = (uint16_t)clamp((int32_t)ui.menu_scroll - sy * 18, 0, menu_scroll_max());
                else
                    menu_move(sy);
                ui.force = 1;
            }
            if (sx != 0 && ui.menu == 1 && menu_valued(ui.menu_sel)) {
                ul_touch_st.accum_x -= sx * 8;
                menu_put(ui.menu_sel, menu_step(ui.menu_sel, sx));
                ui.force = 1;
            }
            return 1;
        }
        default:
            return 0;
        }
    }

    /* UP */
    if (kind == UL_TOUCH_UP) {
        uint8_t zone = ul_touch_st.zone;
        uint8_t dragged = ul_touch_st.dragged;
        ul_touch_st.active = 0u;
        ul_touch_st.zone = TOUCH_Z_NONE;

        if (zone == TOUCH_Z_XYZ) {
            ul_touch_apply_xyz(x, y, 1);
            return 1;
        }
        if (zone == TOUCH_Z_TESSERA) {
            ts_ui_touch(g, UL_TOUCH_UP, x, y);
            return 1;
        }
        if (zone == TOUCH_Z_MI_PRO) {
            mi_pro_ui_touch(g, UL_TOUCH_UP, x, y);
            return 1;
        }
        if (zone == TOUCH_Z_SMAT) {
            ul_smat_ui_touch(g, UL_TOUCH_UP, x - (int32_t)ul_lay.graph_x, y - (int32_t)ul_lay.graph_y,
                             (int32_t)ul_lay.graph_w, (int32_t)ul_lay.graph_h);
            return 1;
        }
        if (zone == TOUCH_Z_MODPRO) {
            ul_modpro_touch(g, UL_TOUCH_UP, x - (int32_t)ul_lay.graph_x, y - (int32_t)ul_lay.graph_y,
                            (int32_t)ul_lay.graph_w, (int32_t)ul_lay.graph_h);
            return 1;
        }
        if (zone == TOUCH_Z_WAVE_PRO) {
            ul_wave_pro_ui_touch(g, UL_TOUCH_UP, x, y);
            return 1;
        }
        if (zone == TOUCH_Z_WAYPNTS) {
            ul_wp_touch(g, UL_TOUCH_UP, x - (int32_t)ul_lay.graph_x, y - (int32_t)ul_lay.graph_y,
                        (int32_t)ul_lay.graph_w, (int32_t)ul_lay.graph_h);
            return 1;
        }
        if (zone == TOUCH_Z_TAPE) {
            ul_tape_touch(g, UL_TOUCH_UP, x - (int32_t)ul_lay.graph_x, y - (int32_t)ul_lay.graph_y,
                          (int32_t)ul_lay.graph_w, (int32_t)ul_lay.graph_h);
            return 1;
        }
        if (zone == TOUCH_Z_LAYER)
            return layer_touch((uint32_t)kind, x, y);
        if (zone == TOUCH_Z_FX)
            return graph_fx_touch((uint32_t)kind, x - (int32_t)ul_lay.graph_x, y - (int32_t)ul_lay.graph_y,
                                  (int32_t)ul_lay.graph_w, (int32_t)ul_lay.graph_h);
        if (zone == TOUCH_Z_VITALIS)
            return ul_vitalis_ui_touch(UL_TOUCH_UP, x - (int32_t)ul_lay.graph_x, y - (int32_t)ul_lay.graph_y,
                                       (int32_t)ul_lay.graph_w, (int32_t)ul_lay.graph_h);
        if (zone == TOUCH_Z_VOCOD || zone == TOUCH_Z_V220_ENG)
            return 1;
        if (zone == TOUCH_Z_DRAW_FLT || zone == TOUCH_Z_PATH2D || zone == TOUCH_Z_SCENE_MAT) {
            ul_draw_last_band = -1;
            return 1;
        }
        if (zone == TOUCH_Z_MENU)
            return menu_touch((uint32_t)kind, x, y) || dragged;
        if (zone == TOUCH_Z_NAME)
            return name_touch((uint32_t)kind, x, y);
        if (zone == TOUCH_Z_XYZ_HOLD && !dragged) {
            uint32_t ti = song.sel % NTRK;
            ul_xyz_cfg[ti].hold = (uint8_t)!ul_xyz_cfg[ti].hold;
            if (!ul_xyz_cfg[ti].hold) {
                ul_xyz_cfg[ti].z = 0u;
                if (ul_xyz_cfg[ti].x_off || ul_xyz_cfg[ti].y_off)
                    ul_xyz_spring[ti] = 1u;
            }
            ui_message(ul_xyz_cfg[ti].hold ? "XYZ HOLD ON" : "XYZ HOLD OFF");
            ui.force = 1;
            return 1;
        }
        if (zone == TOUCH_Z_EDIT_LAYER && !dragged && ui.layer == LAYER_EDIT) {
            int32_t sw_l = (int32_t)(ul_lay.scr_w ? ul_lay.scr_w : 480);
            int32_t wide = (sw_l >= 800);
            int32_t gy = (int32_t)(ul_lay.graph_y ? ul_lay.graph_y : Y_GRAPH);
            int32_t ry = y - gy;
            uint32_t f = ui.edit_fam % UL_EFAM_N;
            uint32_t fs = UL_ENG_FAM[f].start, fc = UL_ENG_FAM[f].count;
            int32_t tab_x0 = wide ? 8 : 6, tab_step = wide ? 98 : 59, tab_w = wide ? 94 : 56, tab_h = wide ? 34 : 28;
            int32_t grid_x0 = wide ? 8 : 8, grid_x1 = wide ? 792 : 472;
            int32_t cstep = wide ? 196 : 117, cw = wide ? 190 : 113;
            int32_t r0 = wide ? 42 : 30, rstep = wide ? 56 : 33, rh = wide ? 50 : 29;
            int32_t r_end = r0 + 4 * rstep;
            int32_t ay = wide ? 278 : 164, ah = wide ? 38 : 24;
            int32_t b1_x1 = wide ? 198 : 121, b2_x0 = wide ? 204 : 125, b2_x1 = wide ? 394 : 238;
            if (ry >= 4 && ry <= tab_h) {
                uint32_t i;
                for (i = 0; i < UL_EFAM_N; i++) {
                    int32_t tx = tab_x0 + (int32_t)i * tab_step;
                    if (x >= tx && x < tx + tab_w) {
                        ui.edit_fam = (uint8_t)i;
                        ui.force = 1;
                        return 1;
                    }
                }
            } else if (ry >= r0 && ry < r_end && x >= grid_x0 && x < grid_x1) {
                int32_t col = (x - grid_x0) / cstep, row = (ry - r0) / rstep;
                if (col >= 0 && col < 4 && row >= 0 && row < 4 &&
                    (x - grid_x0) % cstep < cw && (ry - r0) % rstep < rh) {
                    uint32_t idx = (uint32_t)row * 4u + (uint32_t)col;
                    if (idx < fc && (fs + idx) < NENG_SHOWN) {
                        uint32_t ev = eng_vis(fs + idx);
                        if (ev != TSEL->eng_req % NENGINES) {
                            select_engine(ev);
                            preset_hinted();
                        }
                        ui.force = 1;
                        return 1;
                    }
                }
            } else if (ry >= ay && ry <= ay + ah) {
                if (x >= grid_x0 && x < b1_x1) {
                    if (chain_busy()) ui_message("STOP TO EDIT");
                    else confirm_open(CF_INIT_SOUND, song.sel);
                    return 1;
                }
                if (x >= b2_x0 && x < b2_x1) {
                    if (chain_busy()) ui_message("STOP TO EDIT");
                    else confirm_open(CF_CLEAN_SOUND, song.sel);
                    return 1;
                }
            }
            return 1;
        }
        if (zone == TOUCH_Z_HOME_QUICK && !dragged && ul_touch_st.col == 3u) {
            ul_home_knob_mode_cycle();
            ui.force = 1;
            return 1;
        }
        if (zone == TOUCH_Z_HOME_SCOPE && !dragged && ui.home && !home_tracks()) {
            ul_home_scope_mode = (uint8_t)((ul_home_scope_mode + 1u) % 3u);
            if (ul_home_scope_mode == 2u) ui_ul_g3d = 1;
            else ui_ul_g3d = 0;
            ui.force = 1;
            return 1;
        }
        if (zone == TOUCH_Z_CARD && !dragged && !ui.home) {
            uint32_t eff_g = (ul_touch_st.row == 1u && ul_view_dense_active() && ul_lay.comp_page < NPAGES)
                             ? PAGES[ul_lay.comp_page].graph : g;
            if ((eff_g == GR_BROWSE || eff_g == GR_BFIND) && ul_touch_st.col == 1u) {
                br_eng_only = (uint8_t)!br_eng_only;
                br_sig = 0u;
                ui.force = 1;
                return 1;
            }
            if ((eff_g == GR_BROWSE || eff_g == GR_BFIND) && ul_touch_st.col == 2u) {
                preset_mark(!preset_favorite());
                return 1;
            }
            if (eff_g == GR_PATS && ul_touch_st.col == 2u) {
                if (pat_filt_count() > 0u)
                    ul_phr_preview_toggle(song.sel, pat_pick_global());
                ui.force = 1;
                return 1;
            }
            if (eff_g == GR_PATS && ul_touch_st.col == 3u) {
                ul_phr_auto_prev = (uint8_t)!ul_phr_auto_prev;
                ui_message(ul_phr_auto_prev ? "AUTO PREVIEW ON" : "AUTO PREVIEW OFF");
                ui.force = 1;
                return 1;
            }
            if ((eff_g == GR_GEN2 || eff_g == GR_GEN3 || eff_g == GR_GEN4) && ul_touch_st.col == 3u) {
                sgenu_print_to_step(TSEL);
                return 1;
            }
            if (eff_g == GR_TS_GEN2 && ul_touch_st.col == 3u) {
                uint32_t ti = song.sel % NTRK;
                uint32_t w = ts_print_to_steps(ti, ts_ui_print_bars);
                char msg[16];
                fmt_int(msg, (int32_t)w);
                str_cpy(msg + str_len(msg), " STEPS", 7);
                ui_say("COMMIT: ", msg);
                ui.force = 1;
                return 1;
            }
            if (eff_g == GR_TS_MIX && ul_touch_st.col == 3u) {
                uint32_t ti = song.sel % NTRK;
                uint32_t w = ts_commit_to_steps(ti, 1u, ts_cfg.trk[ti].prt_mode);
                char b[16];
                fmt_int(b, (int32_t)w);
                str_cpy(b + str_len(b), " ADDED", 7);
                ui_say("SEQ MIX: ", b);
                ui.force = 1;
                return 1;
            }
        }
        if (zone == TOUCH_Z_CARD && !dragged && !ui.home && ul_touch_st.row == 0u) {
            if (g == GR_MORPH && ul_touch_st.col == 0u) {
                mph_a_snap();
                return 1;
            }
            if (g == GR_MORPH && ul_touch_st.col == 3u) {
                if (act_ready()) mph_mutate();
                return 1;
            }
            if (g == GR_XYZ && ul_touch_st.col == 3u) {
                uint32_t ti = song.sel % NTRK;
                ul_xyz_cfg[ti].hold = (uint8_t)!ul_xyz_cfg[ti].hold;
                if (!ul_xyz_cfg[ti].hold) {
                    ul_xyz_cfg[ti].z = 0u;
                    if (ul_xyz_cfg[ti].x_off || ul_xyz_cfg[ti].y_off)
                        ul_xyz_spring[ti] = 1u;
                }
                ui_message(ul_xyz_cfg[ti].hold ? "XYZ HOLD ON" : "XYZ HOLD OFF");
                ui.force = 1;
                return 1;
            }
        }
        if (zone == TOUCH_Z_CONFIRM && !dragged) {
            if (sw >= 480) {
                int32_t cw = ul_is_hd() ? 480 : 396;
                int32_t ch = ul_is_hd() ? 216 : 184;
                int32_t hh = (int32_t)(ul_lay.head_h ? ul_lay.head_h : H_HEAD);
                int32_t dx = (sw - cw) / 2;
                int32_t dy = hh + (sh - hh - ch) / 2;
                int in_card = (x >= dx && x < dx + cw && y >= dy && y < dy + ch);
                uint32_t oct_btn = (in_card && x >= dx + cw / 2) ? 2u : 1u; /* Right=YES, Left/Backdrop=NO */
                ui_confirm_handle(oct_btn);
            } else {
                int32_t ox = (sw - 240) / 2;
                uint32_t oct_btn = (x >= ox + 120) ? 2u : 1u; /* Right=YES, Left=NO */
                ui_confirm_handle(oct_btn);
            }
            return 1;
        }
        if (zone == TOUCH_Z_LIST && !dragged)
            return ul_touch_list_tap(g, x, y);
        if (zone == TOUCH_Z_PARTS && !dragged) {
            int32_t gx = (int32_t)ul_lay.graph_x;
            int32_t gy = (int32_t)ul_lay.graph_y;
            int32_t gw = (int32_t)(ul_lay.graph_w ? ul_lay.graph_w : 240u);
            int32_t gh = (int32_t)(ul_lay.graph_h ? ul_lay.graph_h : 122u);
            if (gw >= 640) {
                int32_t rx = x - gx, ry = y - gy;
                uint32_t ti = 0u;
                if (g == GR_PARTS2) {
                    ti = (uint32_t)clamp((rx - 14) / 97, 0, (int32_t)NTRK - 1);
                    parts_set_off(ti, !part_off(ti));
                    ui.force = 1;
                } else {
                    int32_t mode = parts_mode();
                    if ((mode == PT_LAYER || mode == PT_RR || mode == PT_RND) && ry >= 44 && ry < 220 && rx >= 90) {
                        uint32_t col_i = (rx >= 440) ? 1u : 0u;
                        uint32_t row_i = (uint32_t)clamp((ry - 48) / 42, 0, 3);
                        ti = (col_i * 4u + row_i) % NTRK;
                    } else {
                        ti = (uint32_t)clamp((rx - 14) / 97, 0, (int32_t)NTRK - 1);
                    }
                    if (!chain_busy()) {
                        if (part_off(ti))
                            parts_set_off(ti, 0);
                        track_select(ti);
                    }
                }
            } else {
                uint32_t row = (uint32_t)clamp(((y - gy) * 4) / (gh ? gh : 1), 0, 3);
                if (g == GR_PARTS2) {
                    uint32_t ti = ui_bank_trk(row);
                    edit_param(row, part_off(ti) ? 1 : -1);
                    ui.force = 1;
                } else if (!chain_busy()) {
                    uint32_t ti = ui_bank_trk(row);
                    if (part_off(ti))
                        parts_set_off(ti, 0);
                    track_select(ti);
                }
            }
            return 1;
        }
        if (zone == TOUCH_Z_FOOT && !dragged && !act_cols() && song.seq_mode) {
            int32_t scol;
            if (ul_is_hd()) {
                uint32_t i;
                scol = clamp(((clamp(x - 12, 0, sw - 24) * 16) / (sw > 24 ? sw - 24 : 1)), 0, 15);
                for (i = 0u; i < 16u; i++) {
                    int32_t sx = 12 + (int32_t)i * 47 + (int32_t)(i / 4u) * 10;
                    if (x >= sx && x < sx + 45) {
                        scol = (int32_t)i;
                        break;
                    }
                }
            } else {
                int32_t bw = sw - 24;
                scol = clamp(((clamp(x - 12, 0, bw) * 16) / (bw ? bw : 1)), 0, 15);
            }
            cursor_set(ui.bank * 16u + (uint32_t)scol);
            ui.force = 1;
            return 1;
        }
        return dragged ? 1 : 0;
    }
    return 0;
}

#endif /* UL_TOUCH_C */
