/* SPDX-License-Identifier: GPL-3.0-only
 * Lote UI-1 / UI-2: Dual UI Density Mode (STD 1x4 / DETAIL 2x4) & Widescreen Runtime Geometry (`fb1`).
 */
#ifndef UL_VIEW_C
#define UL_VIEW_C

static int ul_view_on(void)
{
    return (ui_ul_prefs & UL_PREF_DETAIL) != 0u;
}

static int ul_view_wide(void)
{
    return 1;
}

static int ul_seq_group(uint32_t g)
{
    if (g == GR_GEN || g == GR_GEN2 || g == GR_GEN3 || g == GR_GEN4)
        return 3;
    if ((g >= GR_TS_GEN && g <= GR_TS_SCL) || g == GR_TS_MIX ||
        (g >= GR_TS_FORM && g <= GR_TS_PERF))
        return 2;
    if (g == GR_ROLL || g == GR_SK_NOTES || g == GR_SK_FEEL || g == GR_SK_TAKE ||
        g == GR_EVENTS || g == GR_MLANES || g == GR_SPICE || g == GR_CAP || g == GR_OPQ)
        return 1;
    return 0;
}

static const char *ul_seq_group_tag(uint32_t g)
{
    int grp = ul_seq_group(g);
    if (grp == 3) return "G3:GEN LAB";
    if (grp == 2) return "G2:TESSERA";
    return "G1:STEP";
}

static int ul_seq_is_tessera(uint32_t g)
{
    return ul_seq_group(g) == 2;
}

static int ul_is_full_480_graph(uint32_t g)
{
    return g == GR_FX || g == GR_INS || g == GR_INS2 || g == GR_INS2M || g == GR_INS3 || g == GR_INS3M ||
           g == GR_VOCOD || g == GR_SLCR || g == GR_MIFX || g == GR_QGDLY || g == GR_DLY3 ||
           g == GR_AFTER || g == GR_MAS2 || g == GR_FFT_SPEC ||
           g == GR_ARP || g == GR_ARP2 || g == GR_FUMI_ARP || g == GR_ARP_PRO || g == GR_ARP_SEQ || g == GR_ARP_TAP ||
           g == GR_CEXT || g == GR_CLOCK || g == GR_MAC1 || g == GR_MAC2 || g == GR_MAC3 ||
           g == GR_TOOLS || g == GR_XYZ || g == GR_XYZ_MAP ||
           g == GR_ADSR || g == GR_SK_ENV2 || g == GR_CYC1 || g == GR_CYC2 || g == GR_MSEG || g == GR_TIDES ||
           g == GR_LFO || g == GR_LFO2A || g == GR_LFO2B || g == GR_SHAPER || g == GR_LFO_STEP ||
           g == GR_SCALE || g == GR_CHORD || g == GR_FUMI_TUN || g == GR_FUMI_MIC ||
           g == GR_SK_STRUM || g == GR_SK_FOL ||
           g == GR_FILT || g == GR_SUB || g == GR_DUAL_A || g == GR_DUAL_B ||
           g == GR_VOICE4 || g == GR_VOICE5 || g == GR_FUMI_ART || g == GR_FUMI_BND ||
           g == GR_P5OSC || g == GR_P5FLT || g == GR_P5ENV || g == GR_P5MOD ||
           g == GR_FMOP || g == GR_FMOP2 || g == GR_FMENV || g == GR_SK_LANE || g == GR_SK_OPS || g == GR_SK_SONG ||
           g == GR_ROLL || g == GR_SK_NOTES || g == GR_SK_FEEL || g == GR_SK_TAKE ||
           g == GR_EVENTS || g == GR_MLANES || g == GR_SPICE || g == GR_TS_MIX ||
           (g >= GR_TS_GEN && g <= GR_TS_SCL) ||
           (g >= GR_TS_FORM && g <= GR_TS_PERF) ||
           g == GR_GEN || g == GR_GEN2 || g == GR_GEN3 || g == GR_GEN4 || g == GR_CAP || g == GR_OPQ ||
           g == GR_MOD || g == GR_SMAT || g == GR_SMGRID || g == GR_MORPH ||
           g == GR_KOMPLEX || g == GR_NLOCK || g == GR_DIGI_FRM ||
           g == GR_TWIN1 || g == GR_TWIN2 || g == GR_AR_FM ||
           g == GR_PLAITS_PRO || g == GR_BRAIDS_PRO ||
           g == GR_VAPRO_PRO || g == GR_WAVE_PRO || g == GR_WAYPNTS || g == GR_H8_TMPL || g == GR_TAPE_MOT ||
           g == GR_VITALIS ||
           g == GR_BROWSE || g == GR_BFIND || g == GR_USER || g == GR_SLOTS ||
           g == GR_PATS || g == GR_SONG || g == GR_FILES || g == GR_SLICES ||
           g == GR_PARTS || g == GR_PARTS2;
}

static int ul_view_full_panel_graph(void)
{
    if (!ul_view_wide() || ul_lay.scr_h < 300u)
        return 0;
    if (ui.home || ui.menu || ui.confirm || ui.layer || ui.uboot)
        return 0;
    if (ui.page >= NPAGES)
        return 0;
    if (PAGES[ui.page].fam == FAM_FX || PAGES[ui.page].fam == FAM_ARP)
        return 1;
    if (ul_is_full_480_graph(PAGES[ui.page].graph))
        return 1;
    return PAGES[ui.page].graph != GR_TRK &&
           (PAGES[ui.page].scope == SC_ENGINE || PAGES[ui.page].graph == GR_NONE);
}

static int ul_graph_exempt(uint32_t g)
{
    return g == GR_BROWSE || g == GR_SLOTS || g == GR_USER || g == GR_PATS ||
           g == GR_SONG || g == GR_ROLL || g == GR_SLICES || g == GR_EVENTS ||
           g == GR_BFIND || g == GR_PARTS || g == GR_PARTS2 || g == GR_FILES ||
           g == GR_MORPH;
}

static uint32_t ul_companion_page(uint32_t pg_idx)
{
    uint32_t fam, off, cand;
    if (pg_idx >= NPAGES)
        return pg_idx;
    if (ul_graph_exempt(PAGES[pg_idx].graph))
        return pg_idx;
    fam = PAGES[pg_idx].fam;
    for (off = 1u; off < NPAGES; off++) {
        cand = (pg_idx + off) % NPAGES;
        if (PAGES[cand].fam == fam && page_visible(cand) &&
            !ul_graph_exempt(PAGES[cand].graph))
            return cand;
    }
    return pg_idx;
}

static int ul_has_companion(void)
{
    if (ui.menu || ui.confirm || ui.layer || ui.uboot)
        return 0;
    if (ui.home)
        return !home_tracks();
    if (ui.page >= NPAGES || ul_graph_exempt(PAGES[ui.page].graph))
        return 0;
    return ul_companion_page(ui.page) != ui.page;
}

static int ul_view_dense_active(void)
{
    if (ul_view_wide())
        return ul_has_companion();
    if (!ul_view_on())
        return 0;
    return ul_has_companion();
}

static void ul_lay_sync(void)
{
    uint16_t old_w = ul_lay.scr_w, old_h = ul_lay.scr_h;
    uint16_t old_cx = ul_lay.card_x, old_cy = ul_lay.card_y, old_ch = ul_lay.card_h;
    uint16_t old_c2x = ul_lay.card2_x, old_c2y = ul_lay.card2_y, old_c2h = ul_lay.card2_h;
    uint16_t old_gx = ul_lay.graph_x, old_gw = ul_lay.graph_w, old_gh = ul_lay.graph_h;
    uint8_t old_rows = ul_lay.rows_shown, old_comp = ul_lay.comp_page, old_vm = ul_lay.view_mode;

    if (ul_lay.host_w < UL_NATIVE_W) ul_lay.host_w = UL_NATIVE_W;
    if (ul_lay.host_h < 240u || ul_lay.host_h > UL_NATIVE_H) ul_lay.host_h = UL_NATIVE_H;
    if (ul_lay.host_h < UL_NATIVE_H && !ul_wide_h) ul_lay.host_h = UL_NATIVE_H;

    ul_lay.head_h = H_HEAD;
    ul_lay.foot_h = H_FOOT;
    ul_lay.cols_per_row = 4u;

    {
        int comp = ul_has_companion();
        ul_lay.scr_w = ul_lay.host_w;
        ul_lay.scr_h = ul_lay.host_h;
        ul_lay.foot_y = (uint16_t)(ul_lay.scr_h - H_FOOT);
        ul_lay.view_mode = UL_VIEW_WIDE;
        ul_lay.card_x = 0u;
        ul_lay.card_y = Y_LABEL;
        ul_lay.card_h = CARD_H;
        if (comp) {
            ul_lay.card2_x = 240u;
            ul_lay.card2_y = Y_LABEL;
            ul_lay.card2_h = CARD_H;
            ul_lay.rows_shown = 2u;
            ul_lay.comp_page = ui.home ? 0xFFu : (uint8_t)ul_companion_page(ui.page);
        } else {
            ul_lay.card2_x = 0u;
            ul_lay.card2_y = 0u;
            ul_lay.card2_h = 0u;
            ul_lay.rows_shown = 1u;
            ul_lay.comp_page = 0xFFu;
        }
        ul_lay.graph_x = 0u;
        ul_lay.graph_y = Y_LABEL + CARD_H + 6u;
        ul_lay.graph_h = (uint16_t)(ul_lay.foot_y > ul_lay.graph_y + 4u ? ul_lay.foot_y - ul_lay.graph_y - 4u : H_GRAPH);
        ul_lay.graph_w = ul_view_full_panel_graph() ? ul_lay.scr_w : 240u;
    }

    if (old_w != ul_lay.scr_w || old_h != ul_lay.scr_h || old_vm != ul_lay.view_mode ||
        old_rows != ul_lay.rows_shown || old_cx != ul_lay.card_x || old_cy != ul_lay.card_y ||
        old_ch != ul_lay.card_h || old_c2x != ul_lay.card2_x || old_c2y != ul_lay.card2_y ||
        old_c2h != ul_lay.card2_h || old_gx != ul_lay.graph_x || old_gw != ul_lay.graph_w ||
        old_gh != ul_lay.graph_h || old_comp != ul_lay.comp_page) {
        memset(ui.col, 0, sizeof ui.col);
        ui.force = 1;
    }
}

static void ul_view_set(uint32_t on)
{
    if (on)
        ui_ul_prefs |= UL_PREF_DETAIL;
    else
        ui_ul_prefs &= (uint8_t)~UL_PREF_DETAIL;
    memset(ui.col, 0, sizeof ui.col);
    ui.hot_t = 0;
    ui.force = 1;
    ul_lay_sync();
}

static void ul_view_toggle(void)
{
    int32_t tw = ul_wide_w >= (int32_t)UL_NATIVE_W ? (int32_t)ul_wide_w : (int32_t)UL_NATIVE_W;
    int32_t th = (ul_wide_h >= 240u && ul_wide_h <= UL_NATIVE_H) ? (int32_t)ul_wide_h : (int32_t)UL_NATIVE_H;
    ul_view_set(!ul_view_on());
    (void)ul_fb_resize(tw, th);
    ui_say("VIEW ", ul_view_on() ? "480x360 DUAL" : "480x360");
}

static int32_t ul_fb_resize(int32_t w, int32_t h)
{
    if (w < (int32_t)UL_NATIVE_W || w > (int32_t)UL_NATIVE_W || h < 240 || h > (int32_t)UL_NATIVE_H)
        return 0;
    ul_wide_w = (uint16_t)w;
    ul_wide_h = (uint16_t)h;
#ifdef RFM1_FB1_H
    web_fb_w = (uint32_t)w;
    web_fb_h = (uint32_t)h;
#endif
    ul_lay.host_w = (uint16_t)w;
    ul_lay.host_h = (uint16_t)h;
    memset(ui.col, 0, sizeof ui.col);
    ui.hot_t = 0;
    ui.head_sig = ~0u;
    ui.foot_sig = ~0u;
    ui.graph_sig = ~0u;
    ui.menu_sig = ~0u;
    ui.layer_sig = ~0u;
    ui.force = 1;
    ul_lay_sync();
    lcd_fill(0, 0, (uint32_t)w, (uint32_t)h, T_BG);
    return 1;
}

#endif
