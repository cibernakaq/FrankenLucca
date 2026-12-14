/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 * Lote 05 UI Pages:
 *   - GR_XYZ     (HOME > XYZ PAD):  X / Y / Z / HOLD + live crosshair canvas
 *   - GR_XYZ_MAP (HOME > XYZ MAP):  Quick Direct Destination Mapping (Axis, Dest, Amt, Slew)
 *   - GR_VOCOD   (FX   > VOCODER):  SRC (OFF/T1..T4/EXT/FILE), MIX, FRMNT, REL + 20-Band Meter */
#ifndef UNLEASHED_UL_PERF5_UI_C
#define UNLEASHED_UL_PERF5_UI_C

static uint8_t ul_ui_xyz_axis[NTRK]; /* 0=X, 1=Y, 2=Z */

static const char *const XYZ_AXIS_NAMES[3] = {"AXIS X", "AXIS Y", "AXIS Z"};
#define VOC_SRC_NAMES ul_voc_src_names

static int ul_perf5_ui_page(uint32_t g)
{
    return g >= GR_XYZ && g <= GR_VOCOD;
}

static int ul_perf5_ui_card(uint32_t g, uint32_t c, const char **lb, char *val, const char **unit, int32_t *ratio)
{
    uint32_t ti = song.sel % NTRK;
    const ul_xyz_trk_t *xc = &ul_xyz_cfg[ti];
    const ul_voc_trk_t *vc = &ul_voc_cfg[ti];
    *lb = "";
    *unit = "";
    *ratio = -1;
    val[0] = 0;

    if (g == GR_XYZ) {
        if (c == 0u) {
            *lb = "PAD X";
            duell_fmt_signed(val, xc->x_off);
            *ratio = ((int32_t)xc->x_off + 64) * 1000 / 127;
            return xc->x_off != 0;
        }
        if (c == 1u) {
            *lb = "PAD Y";
            duell_fmt_signed(val, xc->y_off);
            *ratio = ((int32_t)xc->y_off + 64) * 1000 / 127;
            return xc->y_off != 0;
        }
        if (c == 2u) {
            *lb = "PAD Z";
            fmt_int(val, xc->z);
            *ratio = (int32_t)xc->z * 1000 / 127;
            return xc->z != 0u;
        }
        *lb = "HOLD";
        str_cpy(val, xc->hold ? "HOLD" : "FREE", 7);
        *ratio = xc->hold ? 1000 : 0;
        return xc->hold != 0u;
    }

    if (g == GR_XYZ_MAP) {
        uint32_t ax = ul_ui_xyz_axis[ti] % 3u;
        uint8_t dst = ax == 0u ? xc->x_dst : (ax == 1u ? xc->y_dst : xc->z_dst);
        int8_t  amt = ax == 0u ? xc->x_amt : (ax == 1u ? xc->y_amt : xc->z_amt);
        if (c == 0u) {
            *lb = "AXIS";
            str_cpy(val, XYZ_AXIS_NAMES[ax], 7);
            *ratio = (int32_t)ax * 500;
            return 1;
        }
        if (c == 1u) {
            *lb = "DEST";
            sm_dst_label(dst, val);
            *ratio = (int32_t)dst * 1000 / (SM_DST_N - 1u);
            return dst != 0u;
        }
        if (c == 2u) {
            *lb = "AMT";
            duell_fmt_signed(val, amt);
            *ratio = ((int32_t)amt + 100) * 5;
            return amt != 0;
        }
        *lb = "SLEW";
        fmt_int(val, xc->slew);
        *ratio = (int32_t)xc->slew * 10;
        return xc->slew != 0u;
    }

    if (g == GR_VOCOD) {
        if (c == 0u) {
            uint32_t si = (uint32_t)(vc->src % VOC_SRC_N);
            *lb = "MOD";
            str_cpy(val, ul_voc_src_names[si], 7);
            *ratio = (int32_t)si * 1000 / (VOC_SRC_N - 1u);
            return vc->src != VOC_OFF;
        }
        if (c == 1u) {
            *lb = "MIX";
            fmt_int(val, vc->mix);
            *ratio = (int32_t)vc->mix * 10;
            return vc->src != VOC_OFF && vc->mix != 0u;
        }
        if (c == 2u) {
            *lb = "FRMNT";
            duell_fmt_signed(val, vc->formant);
            *ratio = (int32_t)vc->formant + 50;
            *ratio *= 10;
            return vc->formant != 0;
        }
        *lb = "REL";
        fmt_int(val, vc->release);
        *ratio = (int32_t)vc->release * 10;
        return vc->release != 0u;
    }
    return 0;
}

static void ul_perf5_ui_knob(uint32_t g, uint32_t c, int32_t s)
{
    uint32_t ti = song.sel % NTRK;
    ul_xyz_trk_t *xc = &ul_xyz_cfg[ti];
    ul_voc_trk_t *vc = &ul_voc_cfg[ti];
    if (!s) return;

    if (g == GR_XYZ) {
        if (c == 0u)      { xc->x_off = (int8_t)clamp((int32_t)xc->x_off + s * 2, -64, 63); ul_xyz_latched[ti] = 0u; }
        else if (c == 1u) { xc->y_off = (int8_t)clamp((int32_t)xc->y_off + s * 2, -64, 63); ul_xyz_latched[ti] = 0u; }
        else if (c == 2u) { xc->z     = (uint8_t)clamp((int32_t)xc->z + s * 2, 0, 127);     ul_xyz_latched[ti] = 0u; }
        else              { xc->hold  = (uint8_t)(s > 0 ? 1u : 0u); if (!xc->hold) ul_xyz_latched[ti] = 0u; }
    } else if (g == GR_XYZ_MAP) {
        uint32_t ax = ul_ui_xyz_axis[ti] % 3u;
        if (c == 0u) {
            ul_ui_xyz_axis[ti] = (uint8_t)clamp((int32_t)ax + (s > 0 ? 1 : -1), 0, 2);
        } else if (c == 1u) {
            uint8_t *dp = ax == 0u ? &xc->x_dst : (ax == 1u ? &xc->y_dst : &xc->z_dst);
            *dp = (uint8_t)clamp((int32_t)(*dp) + (s > 0 ? 1 : -1), 0, SM_DST_N - 1u);
            ul_smat_refresh_flags(ti);
        } else if (c == 2u) {
            int8_t *ap = ax == 0u ? &xc->x_amt : (ax == 1u ? &xc->y_amt : &xc->z_amt);
            *ap = (int8_t)clamp((int32_t)(*ap) + s * 3, -100, 100);
            ul_smat_refresh_flags(ti);
        } else {
            xc->slew = (uint8_t)clamp((int32_t)xc->slew + s * 2, 0, 100);
        }
    } else if (g == GR_VOCOD) {
        if (c == 0u) {
            uint8_t prev = vc->src;
            vc->src = (uint8_t)clamp((int32_t)vc->src + (s > 0 ? 1 : -1), 0, VOC_SRC_N - 1u);
            if (prev == VOC_OFF && vc->src != VOC_OFF && vc->mix == 0u)
                vc->mix = 100u;
            if (vc->src == VOC_FILE && ul_voc_file.loaded && !ul_voc_file.playing) {
                ul_voc_file.pos = 0u;
                ul_voc_file.playing = 1u;
            }
            if ((prev == VOC_EXT) != (vc->src == VOC_EXT))
                ul_voc_notify_ext_change(ti, vc->src == VOC_EXT);
        } else if (c == 1u) vc->mix     = (uint8_t)clamp((int32_t)vc->mix + s * 2, 0, 100);
        else if (c == 2u)   vc->formant = (int8_t)clamp((int32_t)vc->formant + s * 2, -50, 50);
        else                vc->release = (uint8_t)clamp((int32_t)vc->release + s * 2, 0, 100);
    }
    ui.force = 1;
}

static void ul_perf5_ui_graph(uint32_t g, uint32_t c)
{
    uint32_t ti = song.sel % NTRK, i;
    const ul_xyz_trk_t *xc = &ul_xyz_cfg[ti];
    const ul_voc_trk_t *vc = &ul_voc_cfg[ti];
    uint16_t tc = T_TRK(ti);
    int32_t gw = (int32_t)(cv_w ? cv_w : 240u);
    int32_t h = (int32_t)graph_h();
    int32_t hd_y = (h >= 280);
    (void)c;
    cv_oy = 0;

    if (g == GR_XYZ || g == GR_XYZ_MAP) {
        int32_t px0 = 24, py0 = hd_y ? 30 : 20, pw = gw - 48, ph = h - py0 - 14;
        int32_t cx = px0 + ((int32_t)(xc->x_off + 64) * pw) / 127;
        int32_t cy = py0 + ph - (((int32_t)(xc->y_off + 64) * ph) / 127);
        cv_text(8, 4, &AF_S, xc->hold ? "XYZ MATRIX [HOLD]" : "XYZ TOUCH MATRIX", tc);
        cv_frame(px0, py0, pw, ph, T_DIM);
        cv_line(px0 + pw / 2, py0, px0 + pw / 2, py0 + ph, T_DIM);
        cv_line(px0, py0 + ph / 2, px0 + pw, py0 + ph / 2, T_DIM);
        cv_line(cx, py0, cx, py0 + ph, tc);
        cv_line(px0, cy, px0 + pw, cy, tc);
        int32_t r = (hd_y ? 6 : 4) + ((int32_t)xc->z * (hd_y ? 14 : 10) / 127);
        cv_rrect(cx - r, cy - r, r * 2, r * 2, r, T_ACCENT, tc);
        return;
    }

    if (g == GR_VOCOD) {
        int32_t fx = 14, fy = hd_y ? 30 : 24, fw = gw - 28, fh = h - fy - 10;
        int32_t b_stride = (fw - 8) / 20, bw = b_stride > 4 ? b_stride - 3 : 7;
        int32_t x0 = fx + (fw - b_stride * 20) / 2;
        int32_t max_h = fh - 12;
        cv_text(8, 4, &AF_S, "MI 20-BAND VOCODER", tc);
        cv_frame(fx, fy, fw, fh, T_DIM);
        int32_t pk = (int32_t)ul_voc_telem[ti];
        for (i = 0u; i < 20u; i++) {
            int32_t bx = x0 + (int32_t)i * b_stride;
            int32_t mb = (int32_t)ul_voc_mod_bands[ti][i];
            int32_t wv = mb ? (mb * max_h / 127)
                            : (((pk * (int32_t)(16u - (i > 10u ? (i - 10u) : (10u - i)))) / 16) * max_h / 32767);
            if (!vc->src) wv = 2;
            if (wv < 2) wv = 2;
            if (wv > max_h) wv = max_h;
            cv_rrect(bx, fy + fh - 4 - wv, bw, wv, 1, vc->src ? T_ACCENT : T_DIM, vc->src ? tc : T_SURF);
        }
    }
}

#endif /* UNLEASHED_UL_PERF5_UI_C */
