/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Theo Dainis (Tessera), Felucca Unleashed Contributors
 *
 * Tessera Suite UI Pages, Animated Visualizers (480x360 Felucca Theme),
 * Direct XY Touch Support & Integration Hooks for Felucca Unleashed.
 *
 * Covers existing pages (GR_TS_GEN..GR_TS_SCL) + 8 ported pages:
 *   GR_TS_FORM, GR_TS_LEN, GR_TS_TIMING, GR_TS_ENERGY,
 *   GR_TS_MATRIX, GR_TS_KEY, GR_TS_CHAIN, GR_TS_PERF
 */
#ifndef UNLEASHED_TS_UI_C
#define UNLEASHED_TS_UI_C

#ifndef TS_PAGES_IN_PARAMS
enum ts_extra_graph_id {
    GR_TS_FORM = GR_CLOCK + 1,
    GR_TS_LEN,
    GR_TS_TIMING,
    GR_TS_ENERGY,
    GR_TS_MATRIX,
    GR_TS_KEY,
    GR_TS_CHAIN,
    GR_TS_PERF
};
#endif

static uint8_t ts_ui_cord_sel;     /* selected cord 0..15 in CORDS */
static uint8_t ts_ui_cord_scope;   /* 0=split route+scope, 1=expanded dual-trace scope */
static uint8_t ts_ui_usr_deg;      /* selected degree 0..11 in MICRO 61 USER */
static uint8_t ts_ui_print_bars = 4u;
static uint8_t ts_ui_sublayer;     /* 0/1 sub-layer toggle for FORM/TIMING/ATLAS */
static uint8_t ts_ui_chain_pos;    /* selected CHAIN repeat position 0..3 */
static uint8_t ts_ui_mx_from;      /* MATRIX selected FROM track 0..3 */
static uint8_t ts_ui_mx_to = 1u;   /* MATRIX selected TO track 0..3 */
static uint8_t ts_ui_mx_k;         /* MATRIX cell mod ordinal */
static uint8_t ts_ui_piece_pt;     /* PIECE active USER node 0..3 while dragging */

static const char *const TS_ENG_NAMES[TS_ENG_COUNT] = {
    "OFF", "TURING", "EUCLID", "MARKOV", "MORPH", "ATLAS", "BOUNCE",
    "AWAKE", "POLY", "QUAD", "CONSTL", "SERIES", "CHORD", "ANSWER"
};
static const char *const TS_DIR_NAMES[TS_DIR_N] = {"FWD", "BACK", "PEND", "FOLD", "RAND", "DRUNK"};
static const char *const TS_FORM_NAMES[TS_FORM_N] = {"OFF", "AB", "ABAC", "ABCB", "AABA", "ABCA", "AABC"};
static const char *const TS_SHAPE_NAMES[TS_PL_N] = {"ARCH", "RISE", "FALL", "PLAT", "VLLY", "WAVE", "BLDS", "STEP", "FLAT", "USER"};
static const char *const TS_END_NAMES[TS_END_N] = {"STOP", "LOOP", "NEW", "FREE"};
static const char *const TS_SRC_NAMES[TS_CS_N] = {
    "OFF", "LFO", "ENV", "VEL", "KEY", "RAND", "S&H", "SLEW", "GATE", "NOTE", "CV",
    "DRFT", "TID1", "TID2", "TID3", "SWM1", "SWM2", "SWM3", "SWM4",
    "SWM5", "SWM6", "SWM7", "SWM8", "EOC", "ENRG", "BUSA", "BUSB",
    "MAC1", "MAC2", "MAC3", "MAC4"
};

static int ts_ui_page(uint32_t g)
{
    return (g >= GR_TS_GEN && g <= GR_TS_SCL) || (g >= GR_TS_FORM && g <= GR_TS_PERF) ||
           g == GR_FM6_DX7 || g == GR_GEN_EDIT;
}

static void ts_dst_label(uint32_t dst, char *out)
{
    if (dst == TS_CD_OFF)         { str_cpy(out, "OFF", 7); return; }
    if (dst == TS_CD_PITCH)       { str_cpy(out, "PITCH", 7); return; }
    if (dst == TS_CD_CUT)         { str_cpy(out, "CUTOF", 7); return; }
    if (dst == TS_CD_SHP)         { str_cpy(out, "SHAPE", 7); return; }
    if (dst == TS_CD_AMP)         { str_cpy(out, "GAIN", 7); return; }
    if (dst == TS_CD_PAN)         { str_cpy(out, "PAN", 7); return; }
    if (dst == TS_CD_LEVEL)       { str_cpy(out, "LEVEL", 7); return; }
    if (dst == TS_CD_LFO_RTE)     { str_cpy(out, "LRATE", 7); return; }
    if (dst == TS_CD_LFO_DEP)     { str_cpy(out, "LDEP", 7); return; }
    if (dst == TS_CD_DLY)         { str_cpy(out, "DLY", 7); return; }
    if (dst == TS_CD_REV)         { str_cpy(out, "REV", 7); return; }
    if (dst == TS_CD_ENV_FLT)     { str_cpy(out, "EFLT", 7); return; }
    if (dst == TS_CD_TUR_PROB)    { str_cpy(out, "TPROB", 7); return; }
    if (dst == TS_CD_TUR_LEN)     { str_cpy(out, "TLEN", 7); return; }
    if (dst == TS_CD_EUC_PULSES)  { str_cpy(out, "EPULS", 7); return; }
    if (dst == TS_CD_EUC_ROT)     { str_cpy(out, "EROT", 7); return; }
    if (dst == TS_CD_MKV_LEAP)    { str_cpy(out, "MLEAP", 7); return; }
    if (dst == TS_CD_MKV_DENS)    { str_cpy(out, "MDENS", 7); return; }
    if (dst == TS_CD_MRP_POS)     { str_cpy(out, "MRPOS", 7); return; }
    if (dst == TS_CD_GRD_X)       { str_cpy(out, "ATX", 7); return; }
    if (dst == TS_CD_GRD_Y)       { str_cpy(out, "ATY", 7); return; }
    if (dst == TS_CD_GRD_DENS)    { str_cpy(out, "ATDNS", 7); return; }
    if (dst == TS_CD_GRD_TOMS)    { str_cpy(out, "ATTOM", 7); return; }
    if (dst == TS_CD_BNC_SPD)     { str_cpy(out, "BSPD", 7); return; }
    if (dst == TS_CD_BNC_ANG)     { str_cpy(out, "BANG", 7); return; }
    if (dst == TS_CD_CS_Y)        { str_cpy(out, "CSY", 7); return; }
    if (dst == TS_CD_CS_SIZE)     { str_cpy(out, "CSSZ", 7); return; }
    if (dst == TS_CD_CS_DENS)     { str_cpy(out, "CSDND", 7); return; }
    if (dst == TS_CD_AN_VARY)     { str_cpy(out, "ANVRY", 7); return; }
    if (dst == TS_CD_SHIFT)       { str_cpy(out, "SHIFT", 7); return; }
    if (dst == TS_CD_PLAY)        { str_cpy(out, "PLAY", 7); return; }
    if (dst == TS_CD_CLOCK)       { str_cpy(out, "CLOCK", 7); return; }
    if (dst == TS_CD_BUSA)        { str_cpy(out, "BUSA", 7); return; }
    if (dst == TS_CD_BUSB)        { str_cpy(out, "BUSB", 7); return; }
    if (dst >= TS_CD_M1_AMT && dst <= TS_CD_M16_AMT) {
        out[0] = 'M';
        fmt_int(out + 1, (int32_t)(dst - TS_CD_M1_AMT + 1u));
        return;
    }
    if (dst == TS_CD_FILL)        { str_cpy(out, "FILL", 7); return; }
    if (dst == TS_CD_TEMPO)       { str_cpy(out, "TEMPO", 7); return; }
    if (dst == TS_CD_VELO)        { str_cpy(out, "VELO", 7); return; }
    if (dst == TS_CD_MOD_DEPTH)   { str_cpy(out, "MDEP", 7); return; }
    if (dst == TS_CD_SEQ_DIR)     { str_cpy(out, "DIR", 7); return; }
    if (dst == TS_CD_SUB_HUM)     { str_cpy(out, "HUMAN", 7); return; }
    if (dst == TS_CD_GEN_P0)      { str_cpy(out, "GENP0", 7); return; }
    if (dst == TS_CD_GEN_P1)      { str_cpy(out, "GENP1", 7); return; }
    if (dst == TS_CD_GEN_P2)      { str_cpy(out, "GENP2", 7); return; }
    if (dst == TS_CD_GEN_P3)      { str_cpy(out, "GENP3", 7); return; }
    if (dst == TS_CD_GEN_DENS)    { str_cpy(out, "GDENS", 7); return; }
    if (dst == TS_CD_GEN_SEED)    { str_cpy(out, "GSEED", 7); return; }
    str_cpy(out, "DST", 7);
}

/* ----------------------------- MATRIX HELPERS -------------------------------- */
static uint32_t ts_mx_cell(uint32_t from, uint32_t to, uint32_t k, uint32_t *out_idx)
{
    uint32_t j, n = 0u;
    if (out_idx) *out_idx = TS_CORD_LIVE;
    for (j = 0u; j < TS_CORD_LIVE; j++) {
        const ts_cord_t *cd = &ts_cfg.cords[j];
        if (!cd->on || !cd->src || !cd->dst) continue;
        if (cd->src >= TS_CS_BUSA) continue; /* project/macro/bus sources */
        if ((cd->src_trk % NTRK) != from || (cd->dst_trk % NTRK) != to) continue;
        if (cd->dst >= TS_CD_M1_AMT) continue; /* global/meta destinations */
        if (n == k && out_idx) *out_idx = j;
        n++;
    }
    return n;
}

static uint32_t ts_mx_level(uint32_t from, uint32_t to)
{
    uint32_t j, n = 0u;
    int32_t acc = 0;
    for (j = 0u; j < TS_CORD_LIVE; j++) {
        const ts_cord_t *cd = &ts_cfg.cords[j];
        int32_t v;
        if (!cd->on || !cd->src || !cd->dst) continue;
        if (cd->src >= TS_CS_BUSA || cd->dst >= TS_CD_M1_AMT) continue;
        if ((cd->src_trk % NTRK) != from || (cd->dst_trk % NTRK) != to) continue;
        v = ts_rt.cord_out[j];
        if (v < 0) v = -v;
        acc += v;
        n = 1u;
    }
    return n ? 1u + (uint32_t)clamp(acc * 7 / 32768, 0, 7) : 0u;
}

/* ----------------------------- DRAWING HELPERS ------------------------------- */
static void ts_cv_disc(int32_t cx, int32_t cy, int32_t r, uint16_t fill, uint16_t under)
{
    if (r <= 0) { cv_pset(cx, cy, fill); return; }
    if (r <= 8) {
        cv_rrect(cx - r, cy - r, 2 * r + 1, 2 * r + 1, -r, fill, under);
        return;
    }
    int32_t dy;
    for (dy = -r; dy <= r; dy++) {
        int32_t dx = (int32_t)fm_sqrtf((float)(r * r - dy * dy) + 0.25f);
        cv_rect(cx - dx, cy + dy, 2 * dx + 1, 1, fill);
    }
}

static void ts_cv_ring(int32_t cx, int32_t cy, int32_t r, uint16_t col)
{
    if (r <= 0) { cv_pset(cx, cy, col); return; }
    int32_t x = r, y = 0, err = 1 - x;
    while (x >= y) {
        cv_pset(cx + x, cy + y, col); cv_pset(cx + y, cy + x, col);
        cv_pset(cx - y, cy + x, col); cv_pset(cx - x, cy + y, col);
        cv_pset(cx - x, cy - y, col); cv_pset(cx - y, cy - x, col);
        cv_pset(cx + y, cy - x, col); cv_pset(cx + x, cy - y, col);
        y++;
        if (err < 0) err += 2 * y + 1;
        else { x--; err += 2 * (y - x + 1); }
    }
}

static int32_t ts_top(int32_t gh)
{
    return (gh >= 280) ? 28 : 21;
}

static void ts_cv_header(int32_t gw, uint32_t ti, const char *sub, uint16_t tc)
{
    int32_t hd_y = (graph_h() >= 280u);
    int32_t hdr_h = hd_y ? 22 : 15;
    int32_t ty = hd_y ? (2 + CAP_IN(S, hdr_h)) : 4;
    char tbuf[4];
    cv_rrect(4, 2, gw - 8, hdr_h, 3, T_SURF, T_BG);
    cv_rrect(6, 4, 4, hdr_h - 4, 1, tc, T_SURF);
    cv_text_on(14, ty, &AF_S, (gw >= 340) ? "TESSERA GENERATIVE" : "TESSERA", T_THEME, T_SURF);
    tbuf[0] = 'T'; tbuf[1] = (char)('1' + (ti % NTRK)); tbuf[2] = 0;
    if (sub && sub[0]) {
        cv_text_r(gw - (gw >= 340 ? 40 : 32), ty, &AF_S, sub, T_MID, T_SURF);
    }
    cv_text_r(gw - 7, ty, &AF_S, tbuf, tc, T_SURF);
}

static void ts_atlas_geom(int32_t gw, int32_t gh, int32_t *px, int32_t *py, int32_t *ps)
{
    int32_t top = ts_top(gh), bot = gh - 6;
    int32_t avail_h = bot - top;
    int32_t max_s = (gw >= 320) ? (avail_h - (gh >= 280 ? 12 : 4)) : (avail_h < (gw / 2 - 4) ? avail_h : (gw / 2 - 4));
    int32_t s = clamp(max_s, 64, (gw >= 340 && gh >= 280) ? 200 : 180);
    *px = 8;
    *py = top + (avail_h - s) / 2;
    *ps = s;
}

static void ts_eval_atlas_col(uint32_t ti, uint32_t step32, uint8_t *out_hit, uint8_t *out_acc)
{
    const ts_trk_cfg_t *c = &ts_cfg.trk[ti % NTRK];
    const ts_trk_run_t *r = &ts_run[ti % NTRK];
    uint32_t gx = (uint32_t)c->grd_x * 4u, gy = (uint32_t)c->grd_y * 4u;
    uint32_t ix = (uint32_t)clamp((int32_t)(gx >> 8), 0, 3);
    uint32_t iy = (uint32_t)clamp((int32_t)(gy >> 8), 0, 3);
    uint32_t fx = gx & 255u, fy = gy & 255u;
    uint32_t thr = 255u - (uint32_t)c->grd_dens * 255u / 100u;
    uint32_t i00 = DG_MAP[ix][iy], i10 = DG_MAP[ix + 1u][iy];
    uint32_t i01 = DG_MAP[ix][iy + 1u], i11 = DG_MAP[ix + 1u][iy + 1u];
    uint32_t p, miss_best = 255u, hit_mask = 0u, acc_mask = 0u;
    for (p = 0u; p < 3u; p++) {
        uint32_t off = p * 32u + (step32 & 31u);
        uint32_t a = DG_NODE[i00][off], b = DG_NODE[i10][off];
        uint32_t d = DG_NODE[i01][off], e = DG_NODE[i11][off];
        uint32_t t0 = a + (((b - a) * fx) >> 8), t1 = d + (((e - d) * fx) >> 8);
        uint32_t lv = (uint32_t)clamp((int32_t)(t0 + (((t1 - t0) * fy) >> 8)) + r->grd_perturb[p] - (int32_t)c->grd_thin[p] * 2, 0, 255);
        if (lv > thr && c->grd_dens > 0u) {
            hit_mask |= (1u << p);
            if (lv > 210u) acc_mask |= (1u << p);
        } else if (p < 2u && thr > lv && (thr - lv) < miss_best) {
            miss_best = thr - lv;
        }
    }
    if (c->grd_toms > 0u && miss_best <= (uint32_t)c->grd_toms && !(hit_mask & 3u))
        hit_mask |= 8u;
    *out_hit = (uint8_t)hit_mask;
    *out_acc = (uint8_t)acc_mask;
}

/* ----------------------------- SIGNATURE ------------------------------------- */
static uint32_t ts_ui_sig(uint32_t g)
{
    uint32_t ti = song.sel % NTRK;
    const ts_trk_cfg_t *c = &ts_cfg.trk[ti];
    const ts_trk_run_t *r = &ts_run[ti];
    uint32_t h = (g * 2654435761u) ^ (ti << 16) ^ ((uint32_t)ts_ui_sublayer << 20);

    switch (g) {
    case GR_TS_GEN:
        h ^= ((uint32_t)c->mode << 24) ^ ((uint32_t)c->seed * 31u) ^ ((uint32_t)r->step_cnt * 131u) ^
             ((uint32_t)r->step_idx << 8) ^ ((uint32_t)r->last_note * 17u) ^ r->gate_on ^
             ((uint32_t)c->base_oct << 4) ^ ((uint32_t)c->oct_span << 19);
        if (c->mode == TS_ENG_ATLAS)
            h ^= ((uint32_t)c->grd_x << 8) ^ c->grd_y ^ ((uint32_t)c->grd_dens << 16) ^ c->grd_toms;
        else if (c->mode == TS_ENG_BOUNCE)
            h ^= ((uint32_t)r->bx[0] << 8) ^ r->by[0] ^ ((uint32_t)r->lx[0] << 16) ^ r->bnc_hit ^
                 (song.playing ? (ui.frame / 2u) : 0u);
        else if (c->mode == TS_ENG_CONSTEL)
            h ^= ((uint32_t)r->cs_auto_y << 8) ^ r->cs_pos ^ ((uint32_t)c->cs_size << 16) ^
                 (song.playing ? (ui.frame / 2u) : 0u);
        else if (c->mode == TS_ENG_CHORD)
            h ^= ((uint32_t)r->ch_idx << 8) ^ ((uint32_t)r->ch_cur_notes[0] << 12) ^ c->ch_prog;
        else if (c->mode == TS_ENG_QUAD)
            h ^= ((uint32_t)ts_quad.pos[ti] << 8) ^ ts_quad.pos[0] ^ ((uint32_t)ts_cfg.qcol[ti] << 14) ^
                 (song.playing ? (ui.frame / 2u) : 0u);
        else if (c->mode == TS_ENG_ANSWER)
            h ^= ((uint32_t)r->an_status << 8) ^ r->an_step ^ r->an_n;
        return h;
    case GR_TS_GEN2:
        return h ^ ((uint32_t)c->lyr_mode << 8) ^ c->seq_dir ^ c->grd_y ^ r->step_cnt ^
               ((uint32_t)c->base_oct << 4) ^ ((uint32_t)c->oct_span << 12) ^
               ((uint32_t)ts_ui_print_bars << 16) ^ ((uint32_t)r->last_commit << 21) ^
               ((uint32_t)r->undo_valid << 29);
    case GR_TS_SEVO: {
        uint32_t si;
        h ^= ((uint32_t)r->step_idx << 8) ^ ts_acc_cur[ti][r->step_idx % NSTEP] ^
             c->se_amount ^ c->ev_amount ^ ((uint32_t)c->se_how << 16) ^ ((uint32_t)c->acc_lim << 20) ^
             ((uint32_t)c->acc_mode << 24) ^ ((uint32_t)c->ev_every << 27);
        for (si = 0u; si < 16u; si++) {
            const step_t *st = &trk[ti].step[si];
            h = (h ^ ((uint32_t)st->time << 8) ^ st->note[0] ^ ((uint32_t)st->flags << 16) ^ st->vel) * 16777619u;
        }
        return h;
    }
    case GR_TS_FORM:
        return h ^ ((uint32_t)c->form << 8) ^ ((uint32_t)r->fm_sec << 12) ^ c->contrast ^ c->develop ^
               ts_cfg.fm_follow[ti] ^ ((uint32_t)(uint8_t)c->flourish << 24) ^ ((uint32_t)c->ev_skip << 16);
    case GR_TS_TWK1:
        return h ^ ((uint32_t)c->tw_fol << 8) ^ (uint32_t)(uint8_t)c->tw_shift ^
               ((uint32_t)c->tw_drop << 12) ^ ((uint32_t)c->tw_human << 16) ^
               ((uint32_t)c->tw_fol_src << 24) ^ r->last_note;
    case GR_TS_TWK2:
        return h ^ ((uint32_t)c->tw_logic << 8) ^ (r->gate_on << 12) ^
               ((uint32_t)c->tw_logic_src << 16) ^ ((uint32_t)c->tw_branch << 20) ^
               ((uint32_t)c->tw_branch_dst << 24) ^ ts_cfg.tw_cond[ti] ^ r->step_cnt;
    case GR_TS_LEN:
        return h ^ ((uint32_t)ts_cfg.nl_shape[ti] << 8) ^ c->nl_len ^ r->nl_last_dur ^ (uint32_t)ts_organic_out(ti, 0u);
    case GR_TS_TIMING:
        return h ^ ((uint32_t)ts_cfg.sub_div[ti] << 8) ^ c->sub_ratch ^ c->sub_chance ^ r->step_idx ^ (uint32_t)r->sub_last_off;
    case GR_TS_ENERGY:
        return h ^ (uint32_t)ts_rt.energy_q15 ^ ((uint32_t)ts_rt.lf_blk << 8) ^ ts_cfg.lf.en_arc ^ (uint32_t)(uint8_t)ts_cfg.lf.en_level ^ ts_cfg.lf.en_depth[ti];
    case GR_TS_CORDS:
        return h ^ ((uint32_t)ts_ui_cord_sel << 8) ^ ((uint32_t)ts_ui_cord_scope << 24) ^
               ts_rt.sc_w ^ (uint32_t)ts_rt.cord_out[ts_ui_cord_sel % TS_CORD_LIVE] ^
               (song.playing ? (ui.frame / 2u) : 0u);
    case GR_TS_MATRIX: {
        uint32_t i, lv = 0u;
        for (i = 0u; i < NTRK; i++) lv = lv * 17u + ts_mx_level(i, ts_ui_mx_to);
        return h ^ ((uint32_t)ts_ui_mx_from << 8) ^ ((uint32_t)ts_ui_mx_to << 12) ^ ts_ui_mx_k ^ lv;
    }
    case GR_TS_ORG:
        return h ^ (uint32_t)ts_organic_out(ti, 0u) ^ ((uint32_t)ts_organic_out(ti, 3u) << 12) ^ (uint32_t)ts_rt.bus_val[0];
    case GR_TS_SCL:
        return h ^ ((uint32_t)c->micro_scl << 8) ^ ts_ui_usr_deg ^ ul_kbm_sel[ti];
    case GR_TS_KEY:
        return h ^ ((uint32_t)ts_cfg.key_link << 8) ^ ((uint32_t)trk[ti].p[P_ROOT] << 12) ^ trk[ti].p[P_SCALE] ^ ts_cfg.qnt_own[ti];
    case GR_TS_PIECE:
        return h ^ ((uint32_t)ts_cfg.lf.pl_shape << 8) ^ (ts_rt.pl_blk >> 2) ^ ts_cfg.lf.pl_peak;
    case GR_TS_CHAIN:
        return h ^ ((uint32_t)ts_cfg.lf.ch_form << 8) ^ ((uint32_t)ts_rt.ch_sec << 12) ^ ts_ui_chain_pos ^ ts_rt.ch_rep_cnt;
    case GR_TS_LONG:
        return h ^ ((uint32_t)ts_rt.ent_fade_q12[0] << 4) ^ ts_rt.ent_mute[0] ^ ts_rt.ent_mute[1] ^ ts_cfg.lf.ent_amt;
    case GR_TS_MAKE:
        return h ^ ((uint32_t)ts_cfg.lf.gen_style << 8) ^ ts_cfg.lf.gen_seed ^ ((uint32_t)ts_gen_bak.valid << 16);
    case GR_TS_LAND:
        return h ^ (ts_rt.lf_blk << 4) ^ ((uint32_t)ts_rt.land_w << 12) ^ ts_run[ti].step_cnt ^ (ui.frame / 2u);
    case GR_TS_PERF:
        return h ^ ((uint32_t)(uint8_t)ts_cfg.perf_macro[0]) ^ (((uint32_t)(uint8_t)ts_cfg.perf_macro[1]) << 8) ^
                   (((uint32_t)(uint8_t)ts_cfg.perf_macro[2]) << 16) ^ (((uint32_t)(uint8_t)ts_cfg.perf_macro[3]) << 24);
    default:
        return h;
    }
}

/* ----------------------------- CARDS (KNOB LABELS) --------------------------- */
static int ts_ui_card(uint32_t g, uint32_t c, const char **lb, char *val, const char **unit, int32_t *ratio)
{
    uint32_t ti = song.sel % NTRK;
    const ts_trk_cfg_t *tc = &ts_cfg.trk[ti];
    ts_ensure_defaults();
    *unit = "";
    *ratio = 0;

    switch (g) {
    case GR_TS_GEN:
        if (ts_ui_sublayer) {
            if (c == 0u) {
                uint8_t bo = tc->base_oct ? (uint8_t)clamp((int32_t)tc->base_oct, 1, 6) : 4u;
                *lb = "OCT";
                fmt_int(val, bo);
                *ratio = (int32_t)(bo - 1) * 1000 / 5;
                return bo != 4u;
            }
            if (c == 1u) {
                uint8_t sp = tc->oct_span ? (uint8_t)clamp((int32_t)tc->oct_span, 1, 4) : 2u;
                *lb = "SPAN";
                fmt_int(val, sp);
                *ratio = (int32_t)(sp - 1) * 1000 / 3;
                return sp != 2u;
            }
            if (c == 2u) {
                switch (tc->mode) {
                case TS_ENG_TURING:  *lb = "TSPAN"; fmt_int(val, clamp(tc->tur_span, 1, 4)); *ratio = (clamp(tc->tur_span, 1, 4) - 1) * 333; return 1;
                case TS_ENG_EUCLID:  *lb = "ROT";   fmt_int(val, tc->euc_rot); *ratio = (int32_t)tc->euc_rot * 1000 / 31; return tc->euc_rot > 0;
                case TS_ENG_MARKOV:  *lb = "MSPAN"; fmt_int(val, clamp(tc->mkv_span, 1, 4)); *ratio = (clamp(tc->mkv_span, 1, 4) - 1) * 333; return 1;
                case TS_ENG_MORPH:   *lb = "PAT A"; fmt_int(val, tc->mrp_a & 7u); *ratio = (int32_t)(tc->mrp_a & 7u) * 1000 / 7; return 1;
                case TS_ENG_ATLAS:   *lb = "MAP Y"; fmt_int(val, tc->grd_y); *ratio = (int32_t)tc->grd_y * 1000 / 255; return 1;
                case TS_ENG_BOUNCE:  *lb = "ANGLE"; fmt_int(val, tc->bnc_angle); *ratio = (int32_t)tc->bnc_angle * 1000 / 85; return 1;
                case TS_ENG_AWAKE:   *lb = "LEN B"; fmt_int(val, tc->awk_lenb); *ratio = (int32_t)tc->awk_lenb * 1000 / 16; return 1;
                case TS_ENG_POLY:    *lb = "DIV 2"; fmt_int(val, tc->poly_div[1]); *ratio = (int32_t)tc->poly_div[1] * 1000 / 16; return 1;
                case TS_ENG_QUAD:    *lb = "QCOL";  fmt_int(val, ts_cfg.qcol[ti] & 3u); *ratio = (int32_t)(ts_cfg.qcol[ti] & 3u) * 333; return ts_cfg.qcol[ti] != 0u;
                case TS_ENG_CONSTEL: *lb = "AUTO";  str_cpy(val, tc->cs_auto ? "ON" : "OFF", 7); *ratio = tc->cs_auto ? 1000 : 0; return tc->cs_auto != 0u;
                case TS_ENG_SERIES:  *lb = "LOOP";  if (!tc->sr_loop) str_cpy(val, "FREE", 7); else fmt_int(val, tc->sr_loop); *ratio = (int32_t)tc->sr_loop * 1000 / 16; return tc->sr_loop > 0u;
                case TS_ENG_CHORD:   *lb = "CHOCT"; fmt_int(val, tc->ch_oct); *ratio = (tc->ch_oct + 2) * 250; return tc->ch_oct != 0;
                case TS_ENG_ANSWER: { static const char *const AO[3] = {"FWD", "REV", "ROT"}; *lb = "ORDER"; str_cpy(val, AO[tc->an_order % 3u], 7); *ratio = (int32_t)(tc->an_order % 3u) * 500; return tc->an_order > 0u; }
                default: { static const char *const PRT[TS_PRT_N] = {"OVR", "ADD", "APPND"}; *lb = "CMTMD"; str_cpy(val, PRT[tc->prt_mode % TS_PRT_N], 7); *ratio = (int32_t)tc->prt_mode * 500; return tc->prt_mode != 0u; }
                }
            }
            switch (tc->mode) {
            case TS_ENG_TURING:  *lb = "LEN";   fmt_int(val, tc->tur_len); *ratio = (int32_t)tc->tur_len * 1000 / 16; return 1;
            case TS_ENG_EUCLID:  *lb = "PULSE"; fmt_int(val, tc->euc_pulses); *ratio = (int32_t)tc->euc_pulses * 1000 / 32; return 1;
            case TS_ENG_MARKOV:  *lb = "LEAP";  fmt_int(val, tc->mkv_leap); *ratio = (int32_t)tc->mkv_leap * 1000 / 7; return 1;
            case TS_ENG_MORPH:   *lb = "PAT B"; fmt_int(val, tc->mrp_b & 7u); *ratio = (int32_t)(tc->mrp_b & 7u) * 1000 / 7; return 1;
            case TS_ENG_ATLAS:   *lb = "CHAOS"; fmt_int(val, tc->grd_chaos); *unit = "%"; *ratio = (int32_t)tc->grd_chaos * 10; return tc->grd_chaos > 0u;
            case TS_ENG_BOUNCE:  *lb = tc->bnc_balls == 5u ? "FALL" : "BALLS"; fmt_int(val, tc->bnc_balls); *ratio = (int32_t)tc->bnc_balls * 200; return 1;
            case TS_ENG_AWAKE:   *lb = "LEN A"; fmt_int(val, tc->awk_lena); *ratio = (int32_t)tc->awk_lena * 1000 / 16; return 1;
            case TS_ENG_POLY:    *lb = "DIV 3"; fmt_int(val, tc->poly_div[2]); *ratio = (int32_t)tc->poly_div[2] * 1000 / 16; return 1;
            case TS_ENG_QUAD:    { static const char *const QR[3] = {"WIDE", "1OCT", "LOW"}; *lb = "RANGE"; str_cpy(val, QR[tc->qd_range % 3u], 7); *ratio = (int32_t)(tc->qd_range % 3u) * 500; return tc->qd_range > 0u; }
            case TS_ENG_CONSTEL: *lb = "LOCK";  str_cpy(val, tc->cs_lock ? "ON" : "OFF", 7); *ratio = tc->cs_lock ? 1000 : 0; return tc->cs_lock != 0u;
            case TS_ENG_SERIES:  *lb = "INTV";  fmt_int(val, tc->sr_intv); *ratio = (int32_t)tc->sr_intv * 1000 / 7; return 1;
            case TS_ENG_CHORD:   { static const char *const SD[3] = {"DOWN", "UP", "ALT"}; *lb = "S DIR"; str_cpy(val, SD[tc->ch_sdir % 3u], 7); *ratio = (int32_t)(tc->ch_sdir % 3u) * 500; return tc->ch_sdir > 0u; }
            case TS_ENG_ANSWER:  *lb = "SHIFT"; fmt_int(val, tc->an_shift); *unit = "st"; *ratio = (int32_t)tc->an_shift * 1000 / 24; return tc->an_shift > 0u;
            default:             *lb = "GUIDE"; if (!tc->live_src) str_cpy(val, "OWN", 7); else if (tc->live_src <= NTRK) { val[0] = 'T'; fmt_int(val + 1, tc->live_src); } else str_cpy(val, "ANY", 7); *ratio = (int32_t)tc->live_src * 200; return tc->live_src > 0u;
            }
        }
        if (c == 0u) {
            *lb = "MODE";
            str_cpy(val, TS_ENG_NAMES[tc->mode % TS_ENG_COUNT], 7);
            *ratio = (int32_t)tc->mode * 1000 / (TS_ENG_COUNT - 1u);
            return tc->mode != 0u;
        }
        if (c == 1u) {
            *lb = "SEED";
            fmt_int(val, tc->seed);
            *ratio = (int32_t)(tc->seed % 1000u);
            return tc->mode != 0u;
        }
        if (c == 2u) {
            int32_t v = 0, mx = 100;
            switch (tc->mode) {
            case TS_ENG_TURING:  *lb = "LEN";   v = tc->tur_len; mx = 16; break;
            case TS_ENG_EUCLID:  *lb = "STEPS"; v = tc->euc_steps; mx = 32; break;
            case TS_ENG_MARKOV:  *lb = "LEAP";  v = tc->mkv_leap; mx = 7; break;
            case TS_ENG_MORPH:   *lb = "POS";   v = tc->mrp_pos; mx = 100; *unit = "%"; break;
            case TS_ENG_ATLAS:   *lb = "MAP X"; v = tc->grd_x; mx = 255; break;
            case TS_ENG_BOUNCE:  *lb = "SPEED"; v = tc->bnc_speed; mx = 32; break;
            case TS_ENG_AWAKE:   *lb = "LEN A"; v = tc->awk_lena; mx = 16; break;
            case TS_ENG_POLY:    *lb = "SPAN";  v = clamp(tc->poly_span, 1, 4); mx = 4; break;
            case TS_ENG_QUAD:    *lb = "DIR";   v = tc->qd_dir; mx = 4; break;
            case TS_ENG_CONSTEL: *lb = "SIZE";  v = tc->cs_size; mx = 7; break;
            case TS_ENG_SERIES:  *lb = "START"; v = tc->sr_start; mx = 64; break;
            case TS_ENG_CHORD:   *lb = "PROG";  v = tc->ch_prog % 8u; mx = 7; break;
            case TS_ENG_ANSWER:  *lb = "STYLE"; v = tc->an_mode; mx = 1; break;
            default:             *lb = "PARAM"; v = 0; mx = 100; break;
            }
            if (tc->mode == TS_ENG_ANSWER) {
                str_cpy(val, tc->an_mode ? "BEND" : "REPLY", 7);
            } else {
                fmt_int(val, v);
            }
            *ratio = v * 1000 / (mx ? mx : 1);
            return tc->mode != 0u;
        }
        {
            int32_t v = 0, mx = 100;
            switch (tc->mode) {
            case TS_ENG_TURING:  *lb = "PROB";  v = tc->tur_prob; mx = 100; *unit = "%"; break;
            case TS_ENG_EUCLID:  *lb = "PULSE"; v = tc->euc_pulses; mx = 32; break;
            case TS_ENG_MARKOV:  *lb = "DENS";  v = tc->mkv_dens; mx = 100; *unit = "%"; break;
            case TS_ENG_MORPH:   *lb = "SPAN";  v = clamp(tc->mrp_span, 1, 4); mx = 4; break;
            case TS_ENG_ATLAS:   *lb = "DENS";  v = tc->grd_dens; mx = 100; *unit = "%"; break;
            case TS_ENG_BOUNCE:  *lb = tc->bnc_balls == 5u ? "FALL" : "BALLS"; v = tc->bnc_balls; mx = 5; break;
            case TS_ENG_AWAKE:   *lb = "PROB";  v = tc->awk_prob; mx = 100; *unit = "%"; break;
            case TS_ENG_POLY:    *lb = "DIV 1"; v = tc->poly_div[0]; mx = 16; break;
            case TS_ENG_QUAD:    *lb = "PROB";  v = tc->qd_prob; mx = 100; *unit = "%"; break;
            case TS_ENG_CONSTEL: *lb = "DENS";  v = tc->cs_dens; mx = 100; *unit = "%"; break;
            case TS_ENG_SERIES:  *lb = "INTV";  v = tc->sr_intv; mx = 7; break;
            case TS_ENG_CHORD:   *lb = "BRETH"; v = tc->ch_breath; mx = 8; break;
            case TS_ENG_ANSWER:  *lb = "VARY";  v = tc->an_vary; mx = 100; *unit = "%"; break;
            default:             *lb = "DENS";  v = 0; mx = 100; break;
            }
            fmt_int(val, v);
            *ratio = v * 1000 / (mx ? mx : 1);
            return tc->mode != 0u;
        }

    case GR_TS_GEN2:
        if (ts_ui_sublayer) {
            if (c == 0u) {
                uint8_t bo = tc->base_oct ? (uint8_t)clamp((int32_t)tc->base_oct, 1, 6) : 4u;
                *lb = "OCT"; fmt_int(val, bo); *ratio = (int32_t)(bo - 1) * 200; return bo != 4u;
            }
            if (c == 1u) {
                uint8_t sp = tc->oct_span ? (uint8_t)clamp((int32_t)tc->oct_span, 1, 4) : 2u;
                *lb = "SPAN"; fmt_int(val, sp); *ratio = (int32_t)(sp - 1) * 333; return sp != 2u;
            }
            if (c == 2u) {
                if (tc->mode == TS_ENG_MORPH) { *lb = "PAT B"; fmt_int(val, tc->mrp_b & 7u); *ratio = (int32_t)(tc->mrp_b & 7u) * 1000 / 7; return 1; }
                if (tc->mode == TS_ENG_ATLAS) { *lb = "CHAOS"; fmt_int(val, tc->grd_chaos); *unit = "%"; *ratio = (int32_t)tc->grd_chaos * 10; return tc->grd_chaos > 0u; }
                if (tc->mode == TS_ENG_CHORD) { *lb = "CHOCT"; fmt_int(val, tc->ch_oct); *ratio = (tc->ch_oct + 2) * 250; return tc->ch_oct != 0; }
                if (tc->mode == TS_ENG_ANSWER) { static const char *const AO[3] = {"FWD", "REV", "ROT"}; *lb = "ORDER"; str_cpy(val, AO[tc->an_order % 3u], 7); *ratio = (int32_t)(tc->an_order % 3u) * 500; return tc->an_order > 0u; }
                *lb = "SD SRC";
                if (!tc->sd_src) str_cpy(val, "OFF", 7); else if (tc->sd_src <= NTRK) { val[0] = 'T'; fmt_int(val + 1, tc->sd_src); } else str_cpy(val, "KEYS", 7);
                *ratio = (int32_t)tc->sd_src * 200; return tc->sd_src > 0u;
            }
            if (tc->mode == TS_ENG_CHORD) { static const char *const SD[3] = {"DOWN", "UP", "ALT"}; *lb = "S DIR"; str_cpy(val, SD[tc->ch_sdir % 3u], 7); *ratio = (int32_t)(tc->ch_sdir % 3u) * 500; return tc->ch_sdir > 0u; }
            if (tc->mode == TS_ENG_ANSWER) { *lb = "SHIFT"; fmt_int(val, tc->an_shift); *unit = "st"; *ratio = (int32_t)tc->an_shift * 1000 / 24; return tc->an_shift > 0u; }
            if (tc->mode == TS_ENG_ATLAS) { *lb = "TOMS"; fmt_int(val, tc->grd_toms); *unit = "%"; *ratio = (int32_t)tc->grd_toms * 10; return tc->grd_toms > 0u; }
            { static const char *const PRT[TS_PRT_N] = {"OVR", "ADD", "APPND"}; *lb = "CMTMD"; str_cpy(val, PRT[tc->prt_mode % TS_PRT_N], 7); *ratio = (int32_t)tc->prt_mode * 500; return tc->prt_mode != 0u; }
        }
        if (c == 0u) {
            switch (tc->mode) {
            case TS_ENG_TURING:  *lb = "TSPAN"; fmt_int(val, clamp(tc->tur_span, 1, 4)); *ratio = (clamp(tc->tur_span, 1, 4) - 1) * 333; return 1;
            case TS_ENG_EUCLID:  *lb = "ROT";   fmt_int(val, tc->euc_rot); *ratio = (int32_t)tc->euc_rot * 1000 / 31; return tc->euc_rot > 0;
            case TS_ENG_MARKOV:  *lb = "MSPAN"; fmt_int(val, clamp(tc->mkv_span, 1, 4)); *ratio = (clamp(tc->mkv_span, 1, 4) - 1) * 333; return 1;
            case TS_ENG_MORPH:   *lb = "PAT A"; fmt_int(val, tc->mrp_a & 7u); *ratio = (int32_t)(tc->mrp_a & 7u) * 1000 / 7; return 1;
            case TS_ENG_ATLAS:   *lb = "MAP Y"; fmt_int(val, tc->grd_y); *ratio = (int32_t)tc->grd_y * 1000 / 255; return 1;
            case TS_ENG_BOUNCE:  *lb = "ANGLE"; fmt_int(val, tc->bnc_angle); *ratio = (int32_t)tc->bnc_angle * 1000 / 85; return 1;
            case TS_ENG_AWAKE:   *lb = "LEN B"; fmt_int(val, tc->awk_lenb); *ratio = (int32_t)tc->awk_lenb * 1000 / 16; return 1;
            case TS_ENG_POLY:    *lb = "DIV 2"; fmt_int(val, tc->poly_div[1]); *ratio = (int32_t)tc->poly_div[1] * 1000 / 16; return 1;
            case TS_ENG_QUAD:    { static const char *const QR[3] = {"WIDE", "1OCT", "LOW"}; *lb = "RANGE"; str_cpy(val, QR[tc->qd_range % 3u], 7); *ratio = (int32_t)(tc->qd_range % 3u) * 500; return tc->qd_range > 0u; }
            case TS_ENG_CONSTEL: *lb = "ROW Y"; fmt_int(val, tc->cs_y); *ratio = (int32_t)tc->cs_y * 1000 / 14; return 1;
            case TS_ENG_SERIES:  *lb = "LOOP";  if (!tc->sr_loop) str_cpy(val, "FREE", 7); else fmt_int(val, tc->sr_loop); *ratio = (int32_t)tc->sr_loop * 1000 / 16; return tc->sr_loop > 0u;
            case TS_ENG_CHORD:   *lb = "STRUM"; fmt_int(val, tc->ch_strum); *unit = "ms"; *ratio = (int32_t)tc->ch_strum * 10; return tc->ch_strum > 0;
            case TS_ENG_ANSWER:  *lb = "ECHO";  fmt_int(val, tc->an_echo); *unit = "%"; *ratio = (int32_t)tc->an_echo * 10; return tc->an_echo > 0;
            default: {
                uint8_t bo = tc->base_oct ? (uint8_t)clamp((int32_t)tc->base_oct, 1, 6) : 4u;
                *lb = "OCT"; fmt_int(val, bo); *ratio = (int32_t)(bo - 1) * 200; return bo != 4u;
            }
            }
        }
        if (c == 1u) {
            *lb = "DIR";
            str_cpy(val, TS_DIR_NAMES[tc->seq_dir % TS_DIR_N], 7);
            *ratio = (int32_t)tc->seq_dir * 1000 / (TS_DIR_N - 1u);
            return tc->seq_dir != 0u;
        }
        if (c == 2u) {
            *lb = "LAYER";
            static const char *const LYR[TS_LYR_N] = {"OVR", "FILL", "HARM", "ACCMP"};
            str_cpy(val, LYR[tc->lyr_mode % TS_LYR_N], 7);
            *ratio = (int32_t)tc->lyr_mode * 1000 / (TS_LYR_N - 1u);
            return tc->lyr_mode != 0u;
        }
        *lb = "CMMT";
        fmt_int(val, ts_ui_print_bars);
        *unit = "b";
        *ratio = (int32_t)ts_ui_print_bars * 1000 / (int32_t)(NSTEP / 16u);
        return tc->mode != 0u;

    case GR_TS_SEVO:
        if (ts_ui_sublayer) {
            if (c == 0u) {
                uint8_t ev = tc->mode ? tc->ev_every : tc->se_every;
                *lb = "EVERY";
                if (ev <= 1u) str_cpy(val, "ALL", 7); else fmt_int(val, ev);
                *ratio = (int32_t)ev * 1000 / 16;
                return ev > 1u;
            }
            if (c == 1u) {
                static const char *const AM[TS_ACC_N] = {"WRAP", "PING", "CLAMP"};
                *lb = "ACC MD";
                str_cpy(val, AM[tc->acc_mode % TS_ACC_N], 7);
                *ratio = (int32_t)(tc->acc_mode % TS_ACC_N) * 500;
                return tc->acc_mode > 0u;
            }
            if (c == 2u) {
                static const char *const HOW[TS_SEVO_N] = {"DRIFT", "ORNMT", "RETRO", "INVRT", "ROTAT", "AUGMT"};
                *lb = "EV HOW";
                str_cpy(val, HOW[tc->ev_how % TS_SEVO_N], 7);
                *ratio = (int32_t)tc->ev_how * 1000 / (TS_SEVO_N - 1u);
                return tc->ev_how > 0u;
            }
            *lb = "ACCLIM";
            fmt_int(val, tc->acc_lim);
            *ratio = (int32_t)tc->acc_lim * 1000 / 14;
            return tc->acc_lim != 7u;
        }
        if (c == 0u) {
            uint8_t amt = tc->mode ? tc->ev_amount : tc->se_amount;
            *lb = tc->mode ? "EV AMT" : "SE AMT";
            fmt_int(val, amt); *unit = "%"; *ratio = (int32_t)amt * 10;
            return amt > 0u;
        }
        if (c == 1u) {
            uint8_t lck = tc->mode ? tc->ev_lock : tc->se_lock;
            *lb = "LOCK";
            fmt_int(val, lck); *unit = "%"; *ratio = (int32_t)lck * 10;
            return lck > 0u;
        }
        if (c == 2u) {
            static const char *const HOW[TS_SEVO_N] = {"DRIFT", "ORNMT", "RETRO", "INVRT", "ROTAT", "AUGMT"};
            *lb = "SE HOW";
            str_cpy(val, HOW[tc->se_how % TS_SEVO_N], 7);
            *ratio = (int32_t)tc->se_how * 1000 / (TS_SEVO_N - 1u);
            return tc->se_how > 0u;
        }
        *lb = "ACCLIM";
        fmt_int(val, tc->acc_lim);
        *ratio = (int32_t)tc->acc_lim * 1000 / 14;
        return tc->acc_lim != 7u;

    case GR_TS_FORM:
        if (ts_ui_sublayer) {
            if (c == 0u) { *lb = "FORM"; str_cpy(val, TS_FORM_NAMES[tc->form % TS_FORM_N], 7); *ratio = (int32_t)tc->form * 1000 / (TS_FORM_N - 1u); return tc->form > 0u; }
            if (c == 1u) { *lb = "FLRSH"; fmt_int(val, tc->flourish); *unit = "st"; *ratio = (tc->flourish + 12) * 1000 / 24; return tc->flourish != 0; }
            if (c == 2u) { *lb = "EV SKP"; fmt_int(val, tc->ev_skip); *unit = "%"; *ratio = (int32_t)tc->ev_skip * 10; return tc->ev_skip > 0u; }
            { static const char *const FLW[4] = {"OWN", "CHAIN", "SKIP", "ROLE"}; uint8_t fm = ts_cfg.fm_follow[ti] & 3u; *lb = "FOLLOW"; str_cpy(val, FLW[fm], 7); *ratio = (int32_t)fm * 333; return fm > 0u; }
        }
        if (c == 0u) {
            *lb = "FORM";
            str_cpy(val, TS_FORM_NAMES[tc->form % TS_FORM_N], 7);
            *ratio = (int32_t)tc->form * 1000 / (TS_FORM_N - 1u);
            return tc->form > 0u;
        }
        if (c == 1u) {
            *lb = "CNTRST";
            fmt_int(val, tc->contrast); *unit = "%";
            *ratio = (int32_t)tc->contrast * 10;
            return tc->contrast > 0u;
        }
        if (c == 2u) {
            *lb = "DEVLP";
            fmt_int(val, tc->develop); *unit = "%";
            *ratio = (int32_t)tc->develop * 10;
            return tc->develop > 0u;
        }
        {
            static const char *const FLW[4] = {"OWN", "CHAIN", "SKIP", "ROLE"};
            uint8_t fm = ts_cfg.fm_follow[ti] & 3u;
            *lb = "FOLLOW";
            str_cpy(val, FLW[fm], 7);
            *ratio = (int32_t)fm * 333;
            return fm > 0u;
        }

    case GR_TS_TWK1:
        if (c == 0u) { *lb = "SHIFT"; fmt_int(val, tc->tw_shift); *unit = "st"; *ratio = (tc->tw_shift + 24) * 1000 / 48; return tc->tw_shift != 0; }
        if (c == 1u) { *lb = "DROP";  fmt_int(val, tc->tw_drop); *unit = "%"; *ratio = (int32_t)tc->tw_drop * 10; return tc->tw_drop > 0; }
        if (c == 2u) { *lb = "HUMAN"; fmt_int(val, tc->tw_human); *unit = "%"; *ratio = (int32_t)tc->tw_human * 10; return tc->tw_human > 0; }
        {
            static const char *const FOL[TS_FOL_N] = {"OFF", "SAME", "CHORD", "CNTRA", "BASS", "CANON", "HARM"};
            *lb = "FOLLOW";
            str_cpy(val, FOL[tc->tw_fol % TS_FOL_N], 7);
            *ratio = (int32_t)tc->tw_fol * 1000 / (TS_FOL_N - 1u);
            return tc->tw_fol > 0;
        }

    case GR_TS_TWK2:
        if (c == 0u) {
            static const char *const LOG[TS_LOG_N] = {"OFF", "AND", "OR", "XOR", "NOT"};
            *lb = "LOGIC";
            str_cpy(val, LOG[tc->tw_logic % TS_LOG_N], 7);
            *ratio = (int32_t)tc->tw_logic * 1000 / (TS_LOG_N - 1u);
            return tc->tw_logic > 0;
        }
        if (c == 1u) {
            *lb = "L SRC";
            if (!tc->tw_logic_src) str_cpy(val, "OFF", 7);
            else { val[0] = 'T'; fmt_int(val + 1, tc->tw_logic_src); }
            *ratio = (int32_t)tc->tw_logic_src * 1000 / NTRK;
            return tc->tw_logic_src > 0;
        }
        if (c == 2u) {
            static const char *const BR[TS_BR_N] = {"OFF", "COIN", "TOGGL", "LATCH"};
            *lb = "BRANCH";
            str_cpy(val, BR[tc->tw_branch % TS_BR_N], 7);
            *ratio = (int32_t)tc->tw_branch * 1000 / (TS_BR_N - 1u);
            return tc->tw_branch > 0;
        }
        {
            static const char *const CND[5] = {"ALWYS", "1/2", "1/4", "FILL", "!FILL"};
            uint8_t cd = ts_cfg.tw_cond[ti] % 5u;
            *lb = "COND";
            str_cpy(val, CND[cd], 7);
            *ratio = (int32_t)cd * 250;
            return cd > 0u;
        }

    case GR_TS_LEN: {
        static const char *const NLM[6] = {"STEP", "FIXED", "GROW", "RAND", "STACC", "LEGAT"};
        if (c == 0u) {
            *lb = "MODE";
            str_cpy(val, NLM[ts_cfg.nl_shape[ti] % 6u], 7);
            *ratio = (int32_t)(ts_cfg.nl_shape[ti] % 6u) * 200;
            return ts_cfg.nl_shape[ti] > 0u;
        }
        if (c == 1u) {
            *lb = "LEN";
            fmt_int(val, tc->nl_len ? tc->nl_len : 2);
            *unit = "s";
            *ratio = (int32_t)tc->nl_len * 1000 / 64;
            return tc->nl_len > 0u;
        }
        if (c == 2u) {
            *lb = "KEYS";
            str_cpy(val, ts_cfg.nl_keys[ti] ? "HOLD" : "OWN", 7);
            *ratio = ts_cfg.nl_keys[ti] ? 1000 : 0;
            return ts_cfg.nl_keys[ti] != 0u;
        }
        *lb = "GATE";
        fmt_int(val, trk[ti].p[P_SGATE]);
        *unit = "%";
        *ratio = trk[ti].p[P_SGATE] * 10;
        return trk[ti].p[P_SGATE] != 80;
    }

    case GR_TS_TIMING:
        if (ts_ui_sublayer) {
            if (c == 0u) {
                *lb = "SPLIT";
                fmt_int(val, tc->sub_split); *unit = "%";
                *ratio = (int32_t)tc->sub_split * 10;
                return tc->sub_split > 0u;
            }
            if (c == 1u) {
                static const char *const SHW[3] = {"OCT", "SCALE", "CYCLE"};
                *lb = "HOW";
                str_cpy(val, SHW[ts_cfg.sub_split_how[ti] % 3u], 7);
                *ratio = (int32_t)(ts_cfg.sub_split_how[ti] % 3u) * 500;
                return ts_cfg.sub_split_how[ti] > 0u;
            }
        }
        if (c == 0u) {
            *lb = "SUB";
            fmt_int(val, (int32_t)ts_cfg.sub_div[ti] + 1);
            *ratio = (int32_t)ts_cfg.sub_div[ti] * 1000 / 7;
            return ts_cfg.sub_div[ti] > 0u;
        }
        if (c == 1u) {
            *lb = "RATCH";
            fmt_int(val, tc->sub_ratch);
            *ratio = (int32_t)tc->sub_ratch * 250;
            return tc->sub_ratch > 0u;
        }
        if (c == 2u) {
            *lb = "CHANC";
            fmt_int(val, tc->sub_chance); *unit = "%";
            *ratio = (int32_t)tc->sub_chance * 10;
            return tc->sub_chance > 0u;
        }
        *lb = "HUMAN";
        fmt_int(val, ts_cfg.sub_human[ti]); *unit = "%";
        *ratio = (int32_t)ts_cfg.sub_human[ti] * 10;
        return ts_cfg.sub_human[ti] > 0u;

    case GR_TS_ENERGY:
        if (c == 0u) { *lb = "ARC";   fmt_int(val, ts_cfg.lf.en_arc);   *unit = "%"; *ratio = (int32_t)ts_cfg.lf.en_arc * 10; return ts_cfg.lf.en_arc > 0u; }
        if (c == 1u) { *lb = "LEVEL"; fmt_int(val, ts_cfg.lf.en_level); *unit = "%"; *ratio = ((int32_t)ts_cfg.lf.en_level + 100) * 5; return ts_cfg.lf.en_level != 0; }
        if (c == 2u) { *lb = "RESTS"; fmt_int(val, ts_cfg.lf.en_rests);  *unit = "%"; *ratio = (int32_t)ts_cfg.lf.en_rests * 10;  return ts_cfg.lf.en_rests > 0u; }
        {
            uint8_t dep = (ts_cfg.en_depth_set & (1u << ti)) ? ts_cfg.lf.en_depth[ti] : 100u;
            *lb = "DEPTH";
            fmt_int(val, dep); *unit = "%"; *ratio = (int32_t)dep * 10;
            return dep != 100u;
        }

    case GR_TS_CORDS: {
        uint32_t ci = ts_ui_cord_sel % TS_CORD_LIVE;
        const ts_cord_t *cd = &ts_cfg.cords[ci];
        ts_rt.sc_cord = (uint8_t)ci;
        if (c == 0u) {
            *lb = "CORD";
            val[0] = 'M';
            fmt_int(val + 1, (int32_t)(ci + 1u));
            *ratio = (int32_t)ci * 1000 / (TS_CORD_LIVE - 1u);
            return cd->on != 0u;
        }
        if (c == 1u) {
            *lb = "SRC";
            str_cpy(val, TS_SRC_NAMES[cd->src % TS_CS_N], 7);
            *ratio = (int32_t)cd->src * 1000 / (TS_CS_N - 1u);
            return cd->src != 0u;
        }
        if (c == 2u) {
            *lb = "DST";
            ts_dst_label(cd->dst, val);
            *ratio = (int32_t)cd->dst * 1000 / (TS_CD_N - 1u);
            return cd->dst != 0u;
        }
        *lb = "AMT";
        fmt_int(val, cd->amt); *unit = "%";
        *ratio = (cd->amt + 100) * 1000 / 200;
        return cd->on && cd->amt != 0;
    }

    case GR_TS_MATRIX: {
        uint32_t midx = TS_CORD_LIVE;
        uint32_t cnt = ts_mx_cell(ts_ui_mx_from, ts_ui_mx_to, ts_ui_mx_k, &midx);
        if (c == 0u) {
            *lb = "FROM";
            val[0] = 'T'; val[1] = (char)('1' + (ts_ui_mx_from % NTRK)); val[2] = 0;
            *ratio = (int32_t)(ts_ui_mx_from % NTRK) * 1000 / (int32_t)(NTRK > 1u ? NTRK - 1u : 1u);
            return 1;
        }
        if (c == 1u) {
            *lb = "TO";
            val[0] = 'T'; val[1] = (char)('1' + (ts_ui_mx_to % NTRK)); val[2] = 0;
            *ratio = (int32_t)(ts_ui_mx_to % NTRK) * 1000 / (int32_t)(NTRK > 1u ? NTRK - 1u : 1u);
            return 1;
        }
        if (c == 2u) {
            *lb = "MOD";
            if (!cnt) { str_cpy(val, "NONE", 7); *ratio = 0; return 0; }
            val[0] = 'M'; fmt_int(val + 1, (int32_t)(midx + 1u));
            *ratio = (int32_t)midx * 1000 / (TS_CORD_LIVE - 1u);
            return 1;
        }
        if (!cnt || midx >= TS_CORD_LIVE) {
            *lb = "ADD";
            str_cpy(val, "TURN+", 7);
            *ratio = 0;
            return 0;
        }
        *lb = "AMT";
        fmt_int(val, ts_cfg.cords[midx].amt); *unit = "%";
        *ratio = (ts_cfg.cords[midx].amt + 100) * 1000 / 200;
        return ts_cfg.cords[midx].amt != 0;
    }

    case GR_TS_ORG:
        if (c == 0u) { uint8_t s = tc->org_speed ? tc->org_speed : 50u; *lb = "TIDE SP"; fmt_int(val, s); *ratio = (int32_t)s * 10; return s != 50u; }
        if (c == 1u) { uint8_t r = tc->org_rate  ? tc->org_rate  : 50u; *lb = "SWRM RT"; fmt_int(val, r); *ratio = (int32_t)r * 10; return r != 50u; }
        if (c == 2u) {
            static const char *const BM[TS_BUS_N] = {"SUM", "MAX", "MIN", "DIFF"};
            uint32_t bi = ts_ui_sublayer & 1u;
            *lb = bi ? "BUS B" : "BUS A";
            str_cpy(val, BM[ts_cfg.bus[bi].mode % TS_BUS_N], 7);
            *ratio = (int32_t)ts_cfg.bus[bi].mode * 1000 / 3;
            return ts_cfg.bus[bi].mode != 0u;
        }
        {
            uint32_t bi = ts_ui_sublayer & 1u;
            *lb = bi ? "B LAG" : "A LAG";
            fmt_int(val, ts_cfg.bus[bi].lag);
            *ratio = (int32_t)ts_cfg.bus[bi].lag * 1000 / 12;
            return ts_cfg.bus[bi].lag > 0u;
        }

    case GR_FM6_DX7:
        if (c == 0u) {
            *lb = "DX7USR";
            if (!ts_dx7_sel[ti]) str_cpy(val, "OFF", 7);
            else { val[0] = 'U'; fmt_int(val + 1, ts_dx7_sel[ti]); }
            *ratio = (int32_t)ts_dx7_sel[ti] * 1000 / 32;
            return ts_dx7_sel[ti] != 0u;
        }
        if (c == 1u) {
            *lb = "USED";
            uint32_t u = ts_dx7_used, cnt = 0u;
            while (u) { cnt += u & 1u; u >>= 1; }
            fmt_int(val, (int32_t)cnt); *unit = "/32";
            *ratio = (int32_t)cnt * 1000 / 32;
            return cnt > 0u;
        }
        if (c == 2u) {
            *lb = "ACTION";
            str_cpy(val, ts_dx7_sel[ti] ? "LOAD" : "BANK", 7);
            *ratio = ts_dx7_sel[ti] ? 1000 : 0;
            return ts_dx7_sel[ti] != 0u;
        }
        *lb = "ENGINE";
        str_cpy(val, "FM6", 7);
        *ratio = 1000;
        return 1;

    case GR_GEN_EDIT:
        ul_gen_unified_ensure_defaults();
        if (c == 0u) {
            static const char *const ET[3] = {"CODE", "GRID", "TABLE"};
            *lb = "TAB";
            str_cpy(val, ET[ul_gen_trk[ti].edit_tab % 3u], 7);
            *ratio = (int32_t)(ul_gen_trk[ti].edit_tab % 3u) * 500;
            return 1;
        }
        if (c == 1u) {
            *lb = "ENGINE";
            str_cpy(val, N_SGEN[ul_gen_trk[ti].engine % SGEN_N], 7);
            *ratio = (int32_t)(ul_gen_trk[ti].engine % SGEN_N) * 1000 / (int32_t)(SGEN_N - 1u);
            return 1;
        }
        if (c == 2u) {
            *lb = "MODE";
            str_cpy(val, N_UGRUN[ul_gen_trk[ti].run_mode % UGRUN_N], 7);
            *ratio = (int32_t)(ul_gen_trk[ti].run_mode % UGRUN_N) * 500;
            return ul_gen_trk[ti].run_mode != 0u;
        }
        *lb = "STATUS";
        str_cpy(val, ul_gedit_last[ti].ok ? "OK" : (ul_gedit_last[ti].err_code ? "ERR" : "READY"), 7);
        *ratio = ul_gedit_last[ti].ok ? 1000 : 0;
        return ul_gedit_last[ti].ok != 0;

    case GR_TS_SCL:
        if (c == 0u) {
            uint32_t total = TS_MICRO_COUNT + 2u + ul_scala_count();
            *lb = "MICRO";
            if (tc->micro_scl == 0u) str_cpy(val, "12-TET", 7);
            else if (tc->micro_scl <= TS_MICRO_COUNT) str_cpy(val, TS_MICRO_NAMES[tc->micro_scl - 1u], 7);
            else if (tc->micro_scl == TS_MICRO_COUNT + 1u) str_cpy(val, "USER", 7);
            else str_cpy(val, ul_scala_name(tc->micro_scl - (TS_MICRO_COUNT + 2u)), 7);
            *ratio = total > 1u ? (int32_t)tc->micro_scl * 1000 / (int32_t)(total - 1u) : 0;
            return tc->micro_scl != 0u;
        }
        if (c == 1u) {
            *lb = "BANK";
            fmt_int(val, (int32_t)(TS_MICRO_COUNT + ul_scala_count()));
            *unit = "s";
            *ratio = 1000;
            return 1;
        }
        if (c == 2u) {
            *lb = "KEY";
            fmt_int(val, ts_ui_usr_deg + 1u);
            *ratio = (int32_t)ts_ui_usr_deg * 1000 / 11;
            return tc->micro_scl == TS_MICRO_COUNT + 1u;
        }
        if (tc->micro_scl == TS_MICRO_COUNT + 1u) {
            *lb = "CENTS";
            fmt_int(val, ts_cfg.user_scale_c10[ts_ui_usr_deg % 12u] / 10);
            *unit = "c";
            *ratio = (ts_cfg.user_scale_c10[ts_ui_usr_deg % 12u] / 10 + 100) * 1000 / 200;
            return ts_cfg.user_scale_c10[ts_ui_usr_deg % 12u] != 0;
        }
        {
            uint32_t kcnt = ul_kbm_count();
            uint32_t ksel = ul_kbm_sel[ti % NTRK];
            *lb = "KBM";
            str_cpy(val, ksel ? ul_kbm_name(ksel - 1u) : "LINEAR", 7);
            *ratio = kcnt ? (int32_t)ksel * 1000 / (int32_t)kcnt : 0;
            return ksel != 0u;
        }

    case GR_TS_KEY:
        if (c == 0u) {
            static const char *const KL[4] = {"OWN", "TRK 1", "5THS", "REL"};
            *lb = "LINK";
            str_cpy(val, KL[ts_cfg.key_link & 3u], 7);
            *ratio = (int32_t)(ts_cfg.key_link & 3u) * 333;
            return ts_cfg.key_link != 0u;
        }
        if (c == 1u) {
            *lb = "QNT";
            str_cpy(val, ts_cfg.qnt_own[ti] ? "OWN" : "GLOBAL", 7);
            *ratio = ts_cfg.qnt_own[ti] ? 1000 : 0;
            return ts_cfg.qnt_own[ti] != 0u;
        }
        if (c == 2u) {
            uint32_t rt = (uint32_t)clamp(trk[ti].p[P_ROOT], 0, 11);
            *lb = "ROOT";
            str_cpy(val, N_NOTE[rt], 7);
            *ratio = (int32_t)rt * 1000 / 11;
            return rt != 0u;
        }
        {
            int32_t smax = (int32_t)TP[P_SCALE].max;
            int32_t sc = clamp(trk[ti].p[P_SCALE], 0, smax);
            *lb = "SCALE";
            str_cpy(val, N_SCALE[sc], 7);
            *ratio = smax ? sc * 1000 / smax : 0;
            return sc != 0;
        }

    case GR_TS_PIECE:
        if (c == 0u) {
            *lb = "LENGTH";
            if (ts_cfg.lf.pl_len_idx == 0u) str_cpy(val, "FREE", 7);
            else { fmt_int(val, TS_PL_MINS[ts_cfg.lf.pl_len_idx % 22u]); *unit = "m"; }
            *ratio = (int32_t)ts_cfg.lf.pl_len_idx * 1000 / 21;
            return ts_cfg.lf.pl_len_idx > 0u;
        }
        if (c == 1u) {
            *lb = "SHAPE";
            str_cpy(val, TS_SHAPE_NAMES[ts_cfg.lf.pl_shape % TS_PL_N], 7);
            *ratio = (int32_t)ts_cfg.lf.pl_shape * 1000 / (TS_PL_N - 1u);
            return ts_cfg.lf.pl_shape > 0u;
        }
        if (c == 2u) {
            *lb = "PEAK";
            fmt_int(val, ts_cfg.lf.pl_peak); *unit = "%";
            *ratio = (int32_t)ts_cfg.lf.pl_peak * 10;
            return ts_cfg.lf.pl_peak != 60u;
        }
        *lb = "END";
        str_cpy(val, TS_END_NAMES[ts_cfg.lf.pl_end % TS_END_N], 7);
        *ratio = (int32_t)ts_cfg.lf.pl_end * 1000 / (TS_END_N - 1u);
        return ts_cfg.lf.pl_end > 0u;

    case GR_TS_CHAIN:
        if (c == 0u) {
            *lb = "FORM";
            str_cpy(val, TS_FORM_NAMES[ts_cfg.lf.ch_form % TS_FORM_N], 7);
            *ratio = (int32_t)ts_cfg.lf.ch_form * 1000 / (TS_FORM_N - 1u);
            return ts_cfg.lf.ch_form > 0u;
        }
        if (c == 1u) {
            static const uint8_t PB[5] = {4u, 8u, 16u, 32u, 64u};
            uint8_t idx = ts_cfg.lf.ch_phrase % 5u;
            *lb = "PHRASE";
            fmt_int(val, PB[idx]); *unit = "b";
            *ratio = (int32_t)idx * 250;
            return idx != 1u;
        }
        if (c == 2u) {
            *lb = "WANDR";
            fmt_int(val, ts_cfg.lf.ch_wander); *unit = "%";
            *ratio = (int32_t)ts_cfg.lf.ch_wander * 10;
            return ts_cfg.lf.ch_wander > 0u;
        }
        {
            uint32_t pos = ts_ui_chain_pos & 3u;
            uint8_t rep = ts_ch_rep_get(pos);
            static char rl[6] = "REP A";
            rl[4] = (char)('A' + pos);
            *lb = rl;
            fmt_int(val, rep); *unit = "x";
            *ratio = (int32_t)(rep - 1u) * 1000 / 7;
            return rep != 1u;
        }

    case GR_TS_LONG:
        if (c == 0u) {
            *lb = "CHAIN";
            str_cpy(val, TS_FORM_NAMES[ts_cfg.lf.ch_form % TS_FORM_N], 7);
            *ratio = (int32_t)ts_cfg.lf.ch_form * 1000 / (TS_FORM_N - 1u);
            return ts_cfg.lf.ch_form > 0u;
        }
        if (c == 1u) { *lb = "ENTRIE"; fmt_int(val, ts_cfg.lf.ent_amt); *unit = "%"; *ratio = (int32_t)ts_cfg.lf.ent_amt * 10; return ts_cfg.lf.ent_amt > 0u; }
        if (c == 2u) { *lb = "DWELL"; fmt_int(val, ts_cfg.lf.ent_dwell); *unit = "p"; *ratio = (int32_t)ts_cfg.lf.ent_dwell * 1000 / 8; return ts_cfg.lf.ent_dwell != 2u; }
        {
            static const char *const EST[2] = {"CUT", "FADE"};
            *lb = "STYLE";
            str_cpy(val, EST[ts_cfg.lf.ent_style & 1u], 7);
            *ratio = (int32_t)(ts_cfg.lf.ent_style & 1u) * 1000;
            return ts_cfg.lf.ent_style > 0u;
        }

    case GR_TS_MAKE:
        if (c == 0u) { *lb = "STYLE"; str_cpy(val, TS_GEN_STYLE_NAMES[ts_cfg.lf.gen_style % 15u], 7); *ratio = (int32_t)(ts_cfg.lf.gen_style % 15u) * 1000 / 14; return 1; }
        if (c == 1u) { *lb = "SEED";  fmt_int(val, ts_cfg.lf.gen_seed ? ts_cfg.lf.gen_seed : 1337); *ratio = (int32_t)(ts_cfg.lf.gen_seed % 1000u); return 1; }
        if (c == 2u) { uint8_t v = ts_cfg.lf.gen_var ? ts_cfg.lf.gen_var : 100u; *lb = "VAR"; fmt_int(val, v); *unit = "%"; *ratio = (int32_t)v * 10; return 1; }
        *lb = ts_gen_bak.valid ? "GO/SWP" : "CREATE";
        str_cpy(val, "TURN >", 7);
        *ratio = ts_gen_bak.valid ? 1000 : 500;
        return ts_gen_bak.valid != 0u;

    case GR_TS_LAND:
        ts_rt.land_open = 1u;
        *lb = c == 0u ? "SKY" : c == 1u ? "MOON" : c == 2u ? "RAIN" : "WATER";
        str_cpy(val, "LIVE", 7);
        *ratio = 500;
        return 1;

    case GR_TS_PERF: {
        int8_t v = ts_cfg.perf_macro[c & 3u];
        static const char *const MLB[4] = {"MAC 1", "MAC 2", "MAC 3", "MAC 4"};
        *lb = MLB[c & 3u];
        fmt_int(val, v);
        *unit = "%";
        *ratio = ((int32_t)v + 100) * 1000 / 200;
        return v != 0;
    }

    default:
        return 0;
    }
}

/* ----------------------------- KNOB HANDLING --------------------------------- */
static void ts_ui_knob(uint32_t g, uint32_t c, int32_t s)
{
    uint32_t ti = song.sel % NTRK;
    ts_trk_cfg_t *tc = &ts_cfg.trk[ti];
    int32_t step = s > 0 ? 1 : -1;
    ts_ensure_defaults();
    if (!s) return;

    switch (g) {
    case GR_TS_GEN:
        if (ts_ui_sublayer) {
            if (c == 0u) {
                uint8_t bo = tc->base_oct ? (uint8_t)clamp((int32_t)tc->base_oct, 1, 6) : 4u;
                tc->base_oct = (uint8_t)clamp((int32_t)bo + step, 1, 6);
            } else if (c == 1u) {
                uint8_t sp = tc->oct_span ? (uint8_t)clamp((int32_t)tc->oct_span, 1, 4) : 2u;
                sp = (uint8_t)clamp((int32_t)sp + step, 1, 4);
                tc->oct_span = tc->tur_span = tc->mkv_span = tc->mrp_span = tc->poly_span = sp;
            } else if (c == 2u) {
                switch (tc->mode) {
                case TS_ENG_TURING:  tc->tur_span = tc->oct_span = (uint8_t)clamp((int32_t)tc->tur_span + step, 1, 4); break;
                case TS_ENG_EUCLID:  tc->euc_rot  = (uint8_t)clamp((int32_t)tc->euc_rot + step, 0, 31); break;
                case TS_ENG_MARKOV:  tc->mkv_span = tc->oct_span = (uint8_t)clamp((int32_t)tc->mkv_span + step, 1, 4); break;
                case TS_ENG_MORPH:   tc->mrp_a    = (uint8_t)((tc->mrp_a + 8u + step) & 7u); break;
                case TS_ENG_ATLAS:   tc->grd_y    = (uint8_t)clamp((int32_t)tc->grd_y + s * 4, 0, 255); break;
                case TS_ENG_BOUNCE:  tc->bnc_angle= (uint8_t)clamp((int32_t)tc->bnc_angle + s * 2, 5, 85); break;
                case TS_ENG_AWAKE:   tc->awk_lenb = (uint8_t)clamp((int32_t)tc->awk_lenb + step, 1, 16); break;
                case TS_ENG_POLY:    tc->poly_div[1] = (uint8_t)clamp((int32_t)tc->poly_div[1] + step, 1, 16); break;
                case TS_ENG_QUAD:    ts_cfg.qcol[ti] = (uint8_t)((ts_cfg.qcol[ti] + 4u + step) & 3u); break;
                case TS_ENG_CONSTEL: tc->cs_auto  = (uint8_t)(tc->cs_auto ? 0u : 1u); break;
                case TS_ENG_SERIES:  tc->sr_loop  = (uint8_t)clamp((int32_t)tc->sr_loop + step, 0, 16); break;
                case TS_ENG_CHORD:   tc->ch_oct   = (int8_t)clamp((int32_t)tc->ch_oct + step, -2, 2); break;
                case TS_ENG_ANSWER:  tc->an_order = (uint8_t)((tc->an_order + 3u + step) % 3u); break;
                default:             tc->prt_mode = (uint8_t)((tc->prt_mode + TS_PRT_N + step) % TS_PRT_N); break;
                }
            } else {
                switch (tc->mode) {
                case TS_ENG_TURING:  tc->tur_len   = (uint8_t)clamp((int32_t)tc->tur_len + step, 2, 16); break;
                case TS_ENG_EUCLID:  tc->euc_pulses= (uint8_t)clamp((int32_t)tc->euc_pulses + step, 0, tc->euc_steps ? tc->euc_steps : 16); break;
                case TS_ENG_MARKOV:  tc->mkv_leap  = (uint8_t)clamp((int32_t)tc->mkv_leap + step, 1, 7); break;
                case TS_ENG_MORPH:   tc->mrp_b     = (uint8_t)((tc->mrp_b + 8u + step) & 7u); break;
                case TS_ENG_ATLAS:   tc->grd_chaos = (uint8_t)clamp((int32_t)tc->grd_chaos + s * 2, 0, 100); break;
                case TS_ENG_BOUNCE:  tc->bnc_balls = (uint8_t)clamp((int32_t)tc->bnc_balls + step, 1, 5); break;
                case TS_ENG_AWAKE:   tc->awk_lena  = (uint8_t)clamp((int32_t)tc->awk_lena + step, 1, 16); break;
                case TS_ENG_POLY:    tc->poly_div[2] = (uint8_t)clamp((int32_t)tc->poly_div[2] + step, 1, 16); break;
                case TS_ENG_QUAD:    tc->qd_range  = (uint8_t)((tc->qd_range + 3u + step) % 3u); break;
                case TS_ENG_CONSTEL: tc->cs_lock   = (uint8_t)(tc->cs_lock ? 0u : 1u); break;
                case TS_ENG_SERIES:  tc->sr_intv   = (uint8_t)clamp((int32_t)tc->sr_intv + step, 1, 7); break;
                case TS_ENG_CHORD:   tc->ch_sdir   = (uint8_t)((tc->ch_sdir + 3u + step) % 3u); break;
                case TS_ENG_ANSWER:  tc->an_shift  = (uint8_t)clamp((int32_t)tc->an_shift + step, 0, 24); break;
                default:             tc->live_src  = (uint8_t)((tc->live_src + 6u + step) % 6u); break;
                }
            }
            break;
        }
        if (c == 0u) {
            tc->mode = (uint8_t)((tc->mode + TS_ENG_COUNT + step) % TS_ENG_COUNT);
            ts_reset_track_seed(ti);
        } else if (c == 1u) {
            tc->seed = (uint16_t)clamp((int32_t)tc->seed + s, 1, 9999);
            ts_reset_track_seed(ti);
        } else if (c == 2u) {
            switch (tc->mode) {
            case TS_ENG_TURING:  tc->tur_len   = (uint8_t)clamp((int32_t)tc->tur_len + step, 2, 16); break;
            case TS_ENG_EUCLID:  tc->euc_steps = (uint8_t)clamp((int32_t)tc->euc_steps + step, 1, 32); break;
            case TS_ENG_MARKOV:  tc->mkv_leap  = (uint8_t)clamp((int32_t)tc->mkv_leap + step, 1, 7); break;
            case TS_ENG_MORPH:   tc->mrp_pos   = (uint8_t)clamp((int32_t)tc->mrp_pos + s * 2, 0, 100); break;
            case TS_ENG_ATLAS:   tc->grd_x     = (uint8_t)clamp((int32_t)tc->grd_x + s * 4, 0, 255); break;
            case TS_ENG_BOUNCE:  tc->bnc_speed = (uint8_t)clamp((int32_t)tc->bnc_speed + step, 1, 32); break;
            case TS_ENG_AWAKE:   tc->awk_lena  = (uint8_t)clamp((int32_t)tc->awk_lena + step, 1, 16); break;
            case TS_ENG_POLY:    tc->poly_span = tc->oct_span = (uint8_t)clamp((int32_t)tc->poly_span + step, 1, 4); break;
            case TS_ENG_QUAD:    tc->qd_dir    = (uint8_t)((tc->qd_dir + 5u + step) % 5u); break;
            case TS_ENG_CONSTEL: tc->cs_size   = (uint8_t)clamp((int32_t)tc->cs_size + step, 0, 7); break;
            case TS_ENG_SERIES:  tc->sr_start  = (uint8_t)clamp((int32_t)tc->sr_start + step, 0, 64); break;
            case TS_ENG_CHORD:   tc->ch_prog   = (uint8_t)((tc->ch_prog + 8u + step) % 8u); break;
            case TS_ENG_ANSWER:  tc->an_mode   = (uint8_t)(tc->an_mode ? 0u : 1u); break;
            default: break;
            }
        } else {
            switch (tc->mode) {
            case TS_ENG_TURING:  tc->tur_prob   = (uint8_t)clamp((int32_t)tc->tur_prob + s * 2, 0, 100); break;
            case TS_ENG_EUCLID:  tc->euc_pulses = (uint8_t)clamp((int32_t)tc->euc_pulses + step, 0, tc->euc_steps ? tc->euc_steps : 16); break;
            case TS_ENG_MARKOV:  tc->mkv_dens   = (uint8_t)clamp((int32_t)tc->mkv_dens + s * 2, 0, 100); break;
            case TS_ENG_MORPH:   tc->mrp_span   = tc->oct_span = (uint8_t)clamp((int32_t)tc->mrp_span + step, 1, 4); break;
            case TS_ENG_ATLAS:   tc->grd_dens   = (uint8_t)clamp((int32_t)tc->grd_dens + s * 2, 0, 100); break;
            case TS_ENG_BOUNCE:  tc->bnc_balls  = (uint8_t)clamp((int32_t)tc->bnc_balls + step, 1, 5); break;
            case TS_ENG_AWAKE:   tc->awk_prob   = (uint8_t)clamp((int32_t)tc->awk_prob + s * 2, 0, 100); break;
            case TS_ENG_POLY:    tc->poly_div[0]= (uint8_t)clamp((int32_t)tc->poly_div[0] + step, 1, 16); break;
            case TS_ENG_QUAD:    tc->qd_prob    = (uint8_t)clamp((int32_t)tc->qd_prob + s * 2, 0, 100); break;
            case TS_ENG_CONSTEL: tc->cs_dens    = (uint8_t)clamp((int32_t)tc->cs_dens + s * 2, 0, 100); break;
            case TS_ENG_SERIES:  tc->sr_intv    = (uint8_t)clamp((int32_t)tc->sr_intv + step, 1, 7); break;
            case TS_ENG_CHORD:   tc->ch_breath  = (uint8_t)clamp((int32_t)tc->ch_breath + step, 0, 8); break;
            case TS_ENG_ANSWER:  tc->an_vary    = (uint8_t)clamp((int32_t)tc->an_vary + s * 2, 0, 100); break;
            default: break;
            }
        }
        break;

    case GR_TS_GEN2:
        if (ts_ui_sublayer) {
            if (c == 0u) {
                uint8_t bo = tc->base_oct ? (uint8_t)clamp((int32_t)tc->base_oct, 1, 6) : 4u;
                tc->base_oct = (uint8_t)clamp((int32_t)bo + step, 1, 6);
            } else if (c == 1u) {
                uint8_t sp = tc->oct_span ? (uint8_t)clamp((int32_t)tc->oct_span, 1, 4) : 2u;
                sp = (uint8_t)clamp((int32_t)sp + step, 1, 4);
                tc->oct_span = tc->tur_span = tc->mkv_span = tc->mrp_span = tc->poly_span = sp;
            } else if (c == 2u) {
                if (tc->mode == TS_ENG_MORPH) tc->mrp_b = (uint8_t)((tc->mrp_b + 8u + step) & 7u);
                else if (tc->mode == TS_ENG_ATLAS) tc->grd_chaos = (uint8_t)clamp((int32_t)tc->grd_chaos + s * 2, 0, 100);
                else if (tc->mode == TS_ENG_CHORD) tc->ch_oct = (int8_t)clamp((int32_t)tc->ch_oct + step, -2, 2);
                else if (tc->mode == TS_ENG_ANSWER) tc->an_order = (uint8_t)((tc->an_order + 3u + step) % 3u);
                else { tc->sd_src = (uint8_t)((tc->sd_src + 6u + step) % 6u); ts_learn_source(ti); }
            } else {
                if (tc->mode == TS_ENG_CHORD) tc->ch_sdir = (uint8_t)((tc->ch_sdir + 3u + step) % 3u);
                else if (tc->mode == TS_ENG_ANSWER) tc->an_shift = (uint8_t)clamp((int32_t)tc->an_shift + step, 0, 24);
                else if (tc->mode == TS_ENG_ATLAS) tc->grd_toms = (uint8_t)clamp((int32_t)tc->grd_toms + s * 2, 0, 100);
                else tc->prt_mode = (uint8_t)((tc->prt_mode + TS_PRT_N + step) % TS_PRT_N);
            }
            break;
        }
        if (c == 0u) {
            switch (tc->mode) {
            case TS_ENG_TURING:  tc->tur_span   = tc->oct_span = (uint8_t)clamp((int32_t)tc->tur_span + step, 1, 4); break;
            case TS_ENG_EUCLID:  tc->euc_rot    = (uint8_t)clamp((int32_t)tc->euc_rot + step, 0, 31); break;
            case TS_ENG_MARKOV:  tc->mkv_span   = tc->oct_span = (uint8_t)clamp((int32_t)tc->mkv_span + step, 1, 4); break;
            case TS_ENG_MORPH:   tc->mrp_a      = (uint8_t)((tc->mrp_a + 8u + step) & 7u); break;
            case TS_ENG_ATLAS:   tc->grd_y      = (uint8_t)clamp((int32_t)tc->grd_y + s * 4, 0, 255); break;
            case TS_ENG_BOUNCE:  tc->bnc_angle  = (uint8_t)clamp((int32_t)tc->bnc_angle + s * 2, 5, 85); break;
            case TS_ENG_AWAKE:   tc->awk_lenb   = (uint8_t)clamp((int32_t)tc->awk_lenb + step, 1, 16); break;
            case TS_ENG_POLY:    tc->poly_div[1]= (uint8_t)clamp((int32_t)tc->poly_div[1] + step, 1, 16); break;
            case TS_ENG_QUAD:    tc->qd_range   = (uint8_t)((tc->qd_range + 3u + step) % 3u); break;
            case TS_ENG_CONSTEL: tc->cs_y       = (uint8_t)clamp((int32_t)tc->cs_y + step, 0, 14); break;
            case TS_ENG_SERIES:  tc->sr_loop    = (uint8_t)clamp((int32_t)tc->sr_loop + step, 0, 16); break;
            case TS_ENG_CHORD:   tc->ch_strum   = (uint8_t)clamp((int32_t)tc->ch_strum + s * 2, 0, 100); break;
            case TS_ENG_ANSWER:  tc->an_echo    = (uint8_t)clamp((int32_t)tc->an_echo + s * 2, 0, 100); break;
            default: {
                uint8_t bo = tc->base_oct ? (uint8_t)clamp((int32_t)tc->base_oct, 1, 6) : 4u;
                tc->base_oct = (uint8_t)clamp((int32_t)bo + step, 1, 6);
                break;
            }
            }
        } else if (c == 1u) {
            tc->seq_dir = (uint8_t)((tc->seq_dir + TS_DIR_N + step) % TS_DIR_N);
        } else if (c == 2u) {
            tc->lyr_mode = (uint8_t)((tc->lyr_mode + TS_LYR_N + step) % TS_LYR_N);
        } else {
            ts_ui_print_bars = (uint8_t)clamp((int32_t)ts_ui_print_bars + step, 1, (int32_t)(NSTEP / 16u));
        }
        break;

    case GR_TS_SEVO:
        if (ts_ui_sublayer) {
            if (c == 0u) {
                if (tc->mode) tc->ev_every = (uint8_t)clamp((int32_t)tc->ev_every + step, 0, 16);
                else          tc->se_every = (uint8_t)clamp((int32_t)tc->se_every + step, 0, 16);
            } else if (c == 1u) {
                tc->acc_mode = (uint8_t)((tc->acc_mode + TS_ACC_N + step) % TS_ACC_N);
            } else if (c == 2u) {
                tc->ev_how = (uint8_t)((tc->ev_how + TS_SEVO_N + step) % TS_SEVO_N);
            } else {
                tc->acc_lim = (uint8_t)clamp((int32_t)tc->acc_lim + step, 1, 14);
            }
            break;
        }
        if (c == 0u) {
            if (tc->mode) tc->ev_amount = (uint8_t)clamp((int32_t)tc->ev_amount + s * 2, 0, 100);
            else          tc->se_amount = (uint8_t)clamp((int32_t)tc->se_amount + s * 2, 0, 100);
        } else if (c == 1u) {
            if (tc->mode) tc->ev_lock = (uint8_t)clamp((int32_t)tc->ev_lock + s * 2, 0, 100);
            else          tc->se_lock = (uint8_t)clamp((int32_t)tc->se_lock + s * 2, 0, 100);
        } else if (c == 2u) {
            tc->se_how = (uint8_t)((tc->se_how + TS_SEVO_N + step) % TS_SEVO_N);
        } else {
            tc->acc_lim = (uint8_t)clamp((int32_t)tc->acc_lim + step, 1, 14);
        }
        break;

    case GR_TS_FORM:
        if (ts_ui_sublayer) {
            if (c == 0u) {
                tc->form = (uint8_t)((tc->form + TS_FORM_N + step) % TS_FORM_N);
                ts_run[ti].fm_sec = 0u;
                ts_run[ti].fm_rep = 0u;
            } else if (c == 1u) {
                tc->flourish = (int8_t)clamp((int32_t)tc->flourish + step, -12, 12);
            } else if (c == 2u) {
                tc->ev_skip = (uint8_t)clamp((int32_t)tc->ev_skip + s * 2, 0, 100);
            } else {
                ts_cfg.fm_follow[ti] = (uint8_t)((ts_cfg.fm_follow[ti] + 4u + step) % 4u);
            }
            break;
        }
        if (c == 0u) {
            tc->form = (uint8_t)((tc->form + TS_FORM_N + step) % TS_FORM_N);
            ts_run[ti].fm_sec = 0u;
            ts_run[ti].fm_rep = 0u;
        } else if (c == 1u) {
            tc->contrast = (uint8_t)clamp((int32_t)tc->contrast + s * 2, 0, 100);
        } else if (c == 2u) {
            tc->develop = (uint8_t)clamp((int32_t)tc->develop + s * 2, 0, 100);
        } else {
            ts_cfg.fm_follow[ti] = (uint8_t)((ts_cfg.fm_follow[ti] + 4u + step) % 4u);
        }
        break;

    case GR_TS_TWK1:
        if (c == 0u) tc->tw_shift = (int8_t)clamp((int32_t)tc->tw_shift + step, -24, 24);
        else if (c == 1u) tc->tw_drop = (uint8_t)clamp((int32_t)tc->tw_drop + s * 2, 0, 100);
        else if (c == 2u) tc->tw_human = (uint8_t)clamp((int32_t)tc->tw_human + s * 2, 0, 100);
        else { tc->tw_fol = (uint8_t)((tc->tw_fol + TS_FOL_N + step) % TS_FOL_N); if (!tc->tw_fol_src) tc->tw_fol_src = 1u; }
        break;

    case GR_TS_TWK2:
        if (c == 0u) { tc->tw_logic = (uint8_t)((tc->tw_logic + TS_LOG_N + step) % TS_LOG_N); if (!tc->tw_logic_src) tc->tw_logic_src = 1u; }
        else if (c == 1u) tc->tw_logic_src = (uint8_t)((tc->tw_logic_src + NTRK + 1u + step) % (NTRK + 1u));
        else if (c == 2u) { tc->tw_branch = (uint8_t)((tc->tw_branch + TS_BR_N + step) % TS_BR_N); if (!tc->tw_branch_dst) tc->tw_branch_dst = (uint8_t)(((ti + 1u) % NTRK) + 1u); }
        else ts_cfg.tw_cond[ti] = (uint8_t)((ts_cfg.tw_cond[ti] + 5u + step) % 5u);
        break;

    case GR_TS_LEN:
        if (c == 0u) {
            ts_cfg.nl_shape[ti] = (uint8_t)((ts_cfg.nl_shape[ti] + 6u + step) % 6u);
            tc->nl_mode = ts_cfg.nl_shape[ti] == 0u ? TS_NL_STEP : TS_NL_FIXED;
        }
        else if (c == 1u) tc->nl_len = (uint8_t)clamp((int32_t)(tc->nl_len ? tc->nl_len : 2u) + step, 1, 64);
        else if (c == 2u) ts_cfg.nl_keys[ti] = (uint8_t)(ts_cfg.nl_keys[ti] ? 0u : 1u);
        else trk[ti].p[P_SGATE] = (int16_t)clamp((int32_t)trk[ti].p[P_SGATE] + s * 2, 5, 100);
        break;

    case GR_TS_TIMING:
        if (ts_ui_sublayer && c == 0u) {
            tc->sub_split = (uint8_t)clamp((int32_t)tc->sub_split + s * 2, 0, 100);
        } else if (ts_ui_sublayer && c == 1u) {
            ts_cfg.sub_split_how[ti] = (uint8_t)((ts_cfg.sub_split_how[ti] + 3u + step) % 3u);
        } else if (c == 0u) {
            ts_cfg.sub_div[ti] = (uint8_t)clamp((int32_t)ts_cfg.sub_div[ti] + step, 0, 7);
        } else if (c == 1u) {
            tc->sub_ratch = (uint8_t)clamp((int32_t)tc->sub_ratch + step, 0, 4);
        } else if (c == 2u) {
            tc->sub_chance = (uint8_t)clamp((int32_t)tc->sub_chance + s * 2, 0, 100);
        } else {
            ts_cfg.sub_human[ti] = (uint8_t)clamp((int32_t)ts_cfg.sub_human[ti] + s * 2, 0, 100);
        }
        break;

    case GR_TS_ENERGY:
        if (c == 0u) ts_cfg.lf.en_arc = (uint8_t)clamp((int32_t)ts_cfg.lf.en_arc + s * 2, 0, 100);
        else if (c == 1u) ts_cfg.lf.en_level = (int8_t)clamp((int32_t)ts_cfg.lf.en_level + s * 2, -100, 100);
        else if (c == 2u) ts_cfg.lf.en_rests = (uint8_t)clamp((int32_t)ts_cfg.lf.en_rests + s * 2, 0, 100);
        else {
            uint8_t cur = (ts_cfg.en_depth_set & (1u << ti)) ? ts_cfg.lf.en_depth[ti] : 100u;
            ts_cfg.lf.en_depth[ti] = (uint8_t)clamp((int32_t)cur + s * 2, 0, 100);
            ts_cfg.en_depth_set |= (uint8_t)(1u << ti);
        }
        break;

    case GR_TS_CORDS: {
        ts_cord_t *cd = &ts_cfg.cords[ts_ui_cord_sel % TS_CORD_LIVE];
        if (c == 0u) {
            ts_ui_cord_sel = (uint8_t)((ts_ui_cord_sel + TS_CORD_LIVE + step) % TS_CORD_LIVE);
        } else if (c == 1u) {
            cd->src = (uint8_t)((cd->src + TS_CS_N + step) % TS_CS_N);
            cd->src_trk = (uint8_t)ti;
            cd->on = (cd->src != 0u);
        } else if (c == 2u) {
            cd->dst = (uint8_t)((cd->dst + TS_CD_N + step) % TS_CD_N);
            cd->dst_trk = (uint8_t)ti;
            if (cd->dst) cd->on = 1u;
        } else {
            cd->amt = (int8_t)clamp((int32_t)cd->amt + s * 2, -100, 100);
            if (cd->amt) cd->on = 1u;
        }
        break;
    }

    case GR_TS_MATRIX: {
        uint32_t midx = TS_CORD_LIVE;
        uint32_t cnt = ts_mx_cell(ts_ui_mx_from, ts_ui_mx_to, ts_ui_mx_k, &midx);
        if (c == 0u) {
            ts_ui_mx_from = (uint8_t)((ts_ui_mx_from + NTRK + step) % NTRK);
            ts_ui_mx_k = 0u;
        } else if (c == 1u) {
            ts_ui_mx_to = (uint8_t)((ts_ui_mx_to + NTRK + step) % NTRK);
            ts_ui_mx_k = 0u;
        } else if (c == 2u) {
            if (cnt) ts_ui_mx_k = (uint8_t)((ts_ui_mx_k + cnt + step) % cnt);
        } else {
            if (cnt && midx < TS_CORD_LIVE) {
                ts_cfg.cords[midx].amt = (int8_t)clamp((int32_t)ts_cfg.cords[midx].amt + s * 2, -100, 100);
                ts_ui_cord_sel = (uint8_t)midx;
            } else if (s > 0) {
                /* Find free cord and wire FROM -> TO -> CUTOFF */
                uint32_t j;
                for (j = 0u; j < TS_CORD_LIVE; j++) {
                    if (!ts_cfg.cords[j].on || !ts_cfg.cords[j].src) {
                        ts_cfg.cords[j].on = 1u;
                        ts_cfg.cords[j].src = TS_CS_LFO;
                        ts_cfg.cords[j].src_trk = ts_ui_mx_from;
                        ts_cfg.cords[j].dst = TS_CD_CUT;
                        ts_cfg.cords[j].dst_trk = ts_ui_mx_to;
                        ts_cfg.cords[j].amt = 25;
                        ts_ui_cord_sel = (uint8_t)j;
                        break;
                    }
                }
            }
        }
        break;
    }

    case GR_TS_ORG:
        if (c == 0u) { uint8_t v = tc->org_speed ? tc->org_speed : 50u; tc->org_speed = (uint8_t)clamp((int32_t)v + s * 2, 1, 100); }
        else if (c == 1u) { uint8_t v = tc->org_rate ? tc->org_rate : 50u; tc->org_rate = (uint8_t)clamp((int32_t)v + s * 2, 1, 100); }
        else if (c == 2u) { uint32_t bi = ts_ui_sublayer & 1u; ts_cfg.bus[bi].mode = (uint8_t)((ts_cfg.bus[bi].mode + TS_BUS_N + step) % TS_BUS_N); }
        else { uint32_t bi = ts_ui_sublayer & 1u; ts_cfg.bus[bi].lag = (uint8_t)clamp((int32_t)ts_cfg.bus[bi].lag + step, 0, 12); }
        break;

    case GR_FM6_DX7:
        if (c == 0u || c == 2u) {
            uint8_t nx = (uint8_t)clamp((int32_t)ts_dx7_sel[ti] + step, 0, 32);
            ts_dx7_sel[ti] = nx;
            if (nx && (ts_dx7_used & (1u << (nx - 1u)))) fm6_load_dx7_user(ti, nx - 1u);
        }
        break;

    case GR_GEN_EDIT:
        ul_gen_unified_ensure_defaults();
        if (c == 0u) ul_gen_trk[ti].edit_tab = (uint8_t)((ul_gen_trk[ti].edit_tab + 3u + step) % 3u);
        else if (c == 1u) ul_gen_trk[ti].engine = (uint8_t)((ul_gen_trk[ti].engine + SGEN_N + step) % SGEN_N);
        else if (c == 2u) ul_gen_trk[ti].run_mode = (uint8_t)((ul_gen_trk[ti].run_mode + UGRUN_N + step) % UGRUN_N);
        else { (void)ul_gedit_compile_code(ti, ul_gen_trk[ti].engine, ul_gen_expr[ti], (uint32_t)str_len(ul_gen_expr[ti])); }
        break;

    case GR_TS_SCL:
        if (c == 0u) {
            uint32_t total = TS_MICRO_COUNT + 2u + ul_scala_count();
            tc->micro_scl = (uint8_t)((tc->micro_scl + total + step) % total);
        } else if (c == 1u) {
            tc->oct_span = (uint8_t)clamp((int32_t)(tc->oct_span ? tc->oct_span : 2u) + step, 1, 4);
        } else if (c == 2u) ts_ui_usr_deg = (uint8_t)((ts_ui_usr_deg + 12u + step) % 12u);
        else if (tc->micro_scl == TS_MICRO_COUNT + 1u) {
            ts_cfg.user_scale_c10[ts_ui_usr_deg % 12u] = (int16_t)clamp((int32_t)ts_cfg.user_scale_c10[ts_ui_usr_deg % 12u] + s * 50, -1000, 1000);
        } else {
            uint32_t total_k = 1u + ul_kbm_count();
            ul_kbm_sel[ti % NTRK] = (uint8_t)((ul_kbm_sel[ti % NTRK] + total_k + step) % total_k);
        }
        break;

    case GR_TS_KEY:
        if (c == 0u) {
            ts_cfg.key_link = (uint8_t)((ts_cfg.key_link + 4u + step) % 4u);
            ts_key_link_sync(ti);
        } else if (c == 1u) {
            ts_cfg.qnt_own[ti] = (uint8_t)(ts_cfg.qnt_own[ti] ? 0u : 1u);
        } else if (c == 2u) {
            trk[ti].p[P_ROOT] = (int16_t)((trk[ti].p[P_ROOT] + 12 + step) % 12);
            ts_key_link_sync(ti);
        } else {
            int32_t smax = (int32_t)TP[P_SCALE].max + 1;
            trk[ti].p[P_SCALE] = (int16_t)((trk[ti].p[P_SCALE] + smax + step) % smax);
            ts_key_link_sync(ti);
        }
        break;

    case GR_TS_PIECE:
        if (c == 0u) ts_cfg.lf.pl_len_idx = (uint8_t)clamp((int32_t)ts_cfg.lf.pl_len_idx + step, 0, 21);
        else if (c == 1u) ts_cfg.lf.pl_shape = (uint8_t)((ts_cfg.lf.pl_shape + TS_PL_N + step) % TS_PL_N);
        else if (c == 2u) ts_cfg.lf.pl_peak = (uint8_t)clamp((int32_t)ts_cfg.lf.pl_peak + s * 2, 10, 90);
        else ts_cfg.lf.pl_end = (uint8_t)((ts_cfg.lf.pl_end + TS_END_N + step) % TS_END_N);
        break;

    case GR_TS_CHAIN:
        if (c == 0u) ts_cfg.lf.ch_form = (uint8_t)((ts_cfg.lf.ch_form + TS_FORM_N + step) % TS_FORM_N);
        else if (c == 1u) ts_cfg.lf.ch_phrase = (uint8_t)((ts_cfg.lf.ch_phrase + 5u + step) % 5u);
        else if (c == 2u) ts_cfg.lf.ch_wander = (uint8_t)clamp((int32_t)ts_cfg.lf.ch_wander + s * 2, 0, 100);
        else ts_ch_rep_set(ts_ui_chain_pos, (uint8_t)clamp((int32_t)ts_ch_rep_get(ts_ui_chain_pos) + step, 1, 8));
        break;

    case GR_TS_LONG:
        if (c == 0u) ts_cfg.lf.ch_form = (uint8_t)((ts_cfg.lf.ch_form + TS_FORM_N + step) % TS_FORM_N);
        else if (c == 1u) ts_cfg.lf.ent_amt = (uint8_t)clamp((int32_t)ts_cfg.lf.ent_amt + s * 2, 0, 100);
        else if (c == 2u) ts_cfg.lf.ent_dwell = (uint8_t)clamp((int32_t)ts_cfg.lf.ent_dwell + step, 1, 8);
        else ts_cfg.lf.ent_style = (uint8_t)((ts_cfg.lf.ent_style + 2u + step) % 2u);
        break;

    case GR_TS_MAKE:
        if (c == 0u) ts_cfg.lf.gen_style = (uint8_t)((ts_cfg.lf.gen_style + 15u + step) % 15u);
        else if (c == 1u) { int32_t v = (ts_cfg.lf.gen_seed ? (int32_t)ts_cfg.lf.gen_seed : 1337) + s; ts_cfg.lf.gen_seed = (uint16_t)clamp(v, 1, 9999); }
        else if (c == 2u) { int32_t v = (ts_cfg.lf.gen_var ? (int32_t)ts_cfg.lf.gen_var : 100) + s * 2; ts_cfg.lf.gen_var = (uint8_t)clamp(v, 5, 100); }
        else { if (s > 0) ts_generate_piece(); else ts_generate_swap(); }
        break;

    case GR_TS_PERF:
        ts_cfg.perf_macro[c & 3u] = (int8_t)clamp((int32_t)ts_cfg.perf_macro[c & 3u] + s * 2, -100, 100);
        break;

    default:
        break;
    }
    ui.force = 1;
}

/* ----------------------------- VISUALIZERS (480x360) ------------------------- */
static void ts_draw_gen(int32_t gw, int32_t gh, uint32_t ti, uint16_t tc)
{
    const ts_trk_cfg_t *cfg = &ts_cfg.trk[ti];
    const ts_trk_run_t *run = &ts_run[ti];
    int32_t hd_y = (gh >= 280), hd_w = (gw >= 340);
    int32_t top = ts_top(gh), bot = gh - 6, mid = (top + bot) / 2;
    uint32_t i;

    switch (cfg->mode) {
    case TS_ENG_OFF:
        ts_cv_ring(gw / 2, mid, clamp((bot - top) / 3, 18, hd_y ? 72 : 42), T_DIM);
        ts_cv_ring(gw / 2, mid, clamp((bot - top) / 5, 10, hd_y ? 42 : 24), T_RAISE);
        cv_text_in(8, mid - (hd_y ? 20 : 12), gw - 16, &AF_S, "ENGINE OFF (USE KNOB 1)", T_TEXT, T_BG);
        cv_text_in(8, mid + (hd_y ? 6 : 2), gw - 16, &AF_S, "13 GENERATIVE ENGINES READY", T_DIM, T_BG);
        break;

    case TS_ENG_TURING: {
        uint32_t len = (uint32_t)clamp((int32_t)cfg->tur_len, 1, 16);
        int32_t cell_w = (gw - 24) / (int32_t)len;
        int32_t x0 = (gw - cell_w * (int32_t)len) / 2;
        int32_t rw = cell_w > 4 ? cell_w - 3 : cell_w;
        int32_t by = top + (hd_y ? 24 : 14), bh = hd_y ? 42 : 22;
        cv_text_on(8, top, &AF_S, "16-BIT SHIFT REGISTER", T_MID, T_BG);
        for (i = 0u; i < len; i++) {
            uint32_t bit = (run->reg >> i) & 1u;
            int32_t active = ((run->step_cnt % len) == i);
            uint16_t col = active ? tc : (bit ? T_THEME : T_SURF);
            cv_rrect(x0 + (int32_t)i * cell_w, by, rw, bh, 2, col, T_BG);
            if (active) cv_frame(x0 + (int32_t)i * cell_w - 1, by - 1, rw + 2, bh + 2, T_TEXT);
        }
        /* Lock probability bar + recent output note */
        int32_t py = by + bh + (hd_y ? 18 : 12), pbh = hd_y ? 20 : 14;
        cv_rrect(12, py, gw - 24, pbh, 3, T_SURF, T_BG);
        cv_rrect(14, py + 2, (gw - 28) * (int32_t)(100 - cfg->tur_prob) / 100, pbh - 4, 2, T_ACCENT, T_SURF);
        cv_text_on(14, py + pbh + 6, &AF_S, "STABILITY / LOCK", T_MID, T_BG);
        if (run->last_note) {
            char nb[8]; fmt_int(nb, run->last_note);
            cv_text_r(gw - 12, py + pbh + 6, &AF_S, nb, tc, T_BG);
        }
        break;
    }

    case TS_ENG_EUCLID: {
        uint32_t n = (uint32_t)clamp((int32_t)cfg->euc_steps, 1, 32);
        uint32_t k = (uint32_t)clamp((int32_t)cfg->euc_pulses, 0, (int32_t)n);
        int32_t cx = gw / 2, cy = mid + 2;
        int32_t rad = clamp((bot - top) / 2 - (hd_y ? 24 : 14), 24, (hd_w && hd_y) ? 132 : 72);
        int32_t px0 = 0, py0 = 0, pxp = 0, pyp = 0, have_first = 0;
        if (hd_y) {
            char eb[24];
            fmt_int(eb, (int32_t)k); str_cpy(eb + str_len(eb), "/", 2);
            fmt_int(eb + str_len(eb), (int32_t)n); str_cpy(eb + str_len(eb), " ROT ", 6);
            fmt_int(eb + str_len(eb), cfg->euc_rot);
            cv_text_on(10, top, &AF_S, "EUCLIDEAN ORBIT", T_MID, T_BG);
            cv_text_r(gw - 10, top, &AF_S, eb, tc, T_BG);
        }
        ts_cv_ring(cx, cy, rad, T_RAISE);
        for (i = 0u; i < n; i++) {
            uint32_t rot = (i + n - (cfg->euc_rot % n)) % n;
            int hit = (((rot * k) % n) < k) && k > 0u;
            float ang = 6.2831853f * (float)i / (float)n - 1.5707963f;
            int32_t px = cx + (int32_t)(fm_cosf(ang) * (float)rad);
            int32_t py = cy + (int32_t)(fm_sinf(ang) * (float)rad);
            if (hit) {
                if (!have_first) { px0 = px; py0 = py; have_first = 1; }
                else { cv_line(pxp, pyp, px, py, ux_mix(T_SURF, tc, 75)); }
                pxp = px; pyp = py;
            }
        }
        if (have_first) cv_line(pxp, pyp, px0, py0, ux_mix(T_SURF, tc, 75));
        for (i = 0u; i < n; i++) {
            uint32_t rot = (i + n - (cfg->euc_rot % n)) % n;
            int hit = (((rot * k) % n) < k) && k > 0u;
            int cur = ((run->step_idx % n) == i);
            float ang = 6.2831853f * (float)i / (float)n - 1.5707963f;
            int32_t px = cx + (int32_t)(fm_cosf(ang) * (float)rad);
            int32_t py = cy + (int32_t)(fm_sinf(ang) * (float)rad);
            ts_cv_disc(px, py, cur ? 5 : hit ? 3 : 2, cur ? T_TEXT : hit ? tc : T_DIM, T_BG);
        }
        break;
    }

    case TS_ENG_MARKOV: {
        int32_t cx = gw / 2, cy = mid + 2;
        int32_t rad = clamp((bot - top) / 2 - (hd_y ? 24 : 14), 24, (hd_w && hd_y) ? 124 : 68);
        int32_t nx[8], ny[8];
        for (i = 0u; i < 8u; i++) {
            float ang = 6.2831853f * (float)i / 8.0f - 1.5707963f;
            nx[i] = cx + (int32_t)(fm_cosf(ang) * (float)rad);
            ny[i] = cy + (int32_t)(fm_sinf(ang) * (float)rad);
        }
        for (i = 0u; i < 8u; i++) {
            uint32_t nxt = (i + (cfg->mkv_leap ? (cfg->mkv_leap % 7u) : 1u)) & 7u;
            cv_line(nx[i], ny[i], nx[nxt], ny[nxt], T_RAISE);
            uint32_t hist_t = run->mk_hist[i][0] & 7u;
            if (hist_t != i) cv_line(nx[i], ny[i], nx[hist_t], ny[hist_t], ux_mix(T_SURF, T_ACCENT, 65));
        }
        for (i = 0u; i < 8u; i++) {
            int cur = ((run->cur_state & 7u) == i);
            ts_cv_disc(nx[i], ny[i], cur ? 6 : 4, cur ? tc : T_SURF, T_BG);
            ts_cv_ring(nx[i], ny[i], cur ? 7 : 4, cur ? T_TEXT : T_DIM);
        }
        break;
    }

    case TS_ENG_MORPH: {
        int32_t cell_w = (gw - 24) / 16;
        int32_t x0 = (gw - cell_w * 16) / 2;
        int32_t rw = cell_w > 3 ? cell_w - 2 : cell_w;
        int32_t yA = top + (hd_y ? 26 : 12), hAB = hd_y ? 26 : 12, hM = hd_y ? 40 : 18;
        int32_t yM = mid - hM / 2, yB = bot - (hd_y ? 40 : 28);
        cv_text_on(8, top, &AF_S, "PAT A -> MORPH -> PAT B", T_MID, T_BG);
        for (i = 0u; i < 16u; i++) {
            int ha = ((ts_hash(cfg->seed, i + cfg->mrp_a * 32u) & 3u) == 0u);
            int hb = ((ts_hash(cfg->seed + 77u, i + cfg->mrp_b * 32u) & 3u) == 0u);
            int cur = ((run->step_idx & 15u) == i);
            cv_rect(x0 + (int32_t)i * cell_w, yA, rw, hAB, ha ? T_MID : T_SURF);
            cv_rect(x0 + (int32_t)i * cell_w, yB, rw, hAB, hb ? T_ACCENT : T_SURF);
            int hm = (cfg->mrp_pos < 50u) ? ha : hb;
            if (cfg->mrp_pos >= 25u && cfg->mrp_pos <= 75u && (i & 1u)) hm = ha || hb;
            cv_rrect(x0 + (int32_t)i * cell_w, yM, rw, hM, 2, cur ? T_TEXT : hm ? tc : T_RAISE, T_BG);
        }
        break;
    }

    case TS_ENG_ATLAS: {
        int32_t bx, by, bs, r, col;
        ts_atlas_geom(gw, gh, &bx, &by, &bs);
        /* Left 5x5 topographic XY pad (directly touchable!) */
        cv_rrect(bx, by, bs, bs, 4, T_SURF, T_BG);
        cv_frame(bx, by, bs, bs, T_RAISE);
        for (r = 0; r < 5; r++) {
            for (col = 0; col < 5; col++) {
                int32_t nx = bx + 6 + (col * (bs - 12)) / 4;
                int32_t ny = by + 6 + (r * (bs - 12)) / 4;
                uint8_t energy = DG_NODE[DG_MAP[col][r]][0];
                uint16_t nc = ux_mix(T_DIM, T_THEME, (int32_t)energy * 100 / 255);
                ts_cv_disc(nx, ny, 2, nc, T_SURF);
            }
        }
        /* Crosshair at (grd_x, grd_y) */
        int32_t cx = bx + ((int32_t)cfg->grd_x * (bs - 8)) / 255 + 4;
        int32_t cy = by + ((int32_t)cfg->grd_y * (bs - 8)) / 255 + 4;
        cv_line(bx + 2, cy, bx + bs - 3, cy, T_RAISE);
        cv_line(cx, by + 2, cx, by + bs - 3, T_RAISE);
        ts_cv_disc(cx, cy, 4, tc, T_SURF);
        ts_cv_ring(cx, cy, 5, T_TEXT);
        cv_text_on(bx + 3, by + 2, &AF_S, "XY TOUCH", T_DIM, T_SURF);

        /* Right 4-lane x 32-step preview matrix */
        int32_t gx = bx + bs + 8, gw_r = gw - gx - 6;
        int32_t lbl_w = hd_w ? 28 : 18;
        int32_t cw = (gw_r - lbl_w) / 16;
        if (cw < 4) cw = 4;
        int32_t lanes_n = 4;
        int32_t lh = (bs - 14) / lanes_n;
        static const char *const LNM[4] = {"BD", "SD", "HH", "TM"};
        uint32_t page_off = (run->step_idx & 16u);
        for (r = 0; r < lanes_n; r++) {
            int32_t ly = by + 12 + r * lh;
            cv_text_on(gx, ly + CAP_IN(S, lh), &AF_S, LNM[r], ((run->grd_last_mask >> r) & 1u) ? tc : T_MID, T_BG);
            for (col = 0; col < 16 && gx + lbl_w + col * cw + cw <= gw - 4; col++) {
                uint8_t hm = 0u, am = 0u;
                ts_eval_atlas_col(ti, page_off + (uint32_t)col, &hm, &am);
                int hit = (hm >> r) & 1u;
                int acc = (am >> r) & 1u;
                int cur = ((run->step_idx & 15u) == (uint32_t)col);
                uint16_t ccell = cur ? T_TEXT : acc ? T_ACCENT : hit ? tc : T_SURF;
                cv_rect(gx + lbl_w + col * cw, ly + 2, cw - 1, lh - 4, ccell);
            }
        }
        break;
    }

    case TS_ENG_BOUNCE: {
        int32_t ax = 10, ay = top + 2, aw = gw - 20, ah = bot - top - 4;
        cv_rrect(ax, ay, aw, ah, 3, T_SURF, T_BG);
        if (run->bnc_hit & 1u) cv_rect(ax, ay, aw, 2, T_ACCENT);
        if (run->bnc_hit & 2u) cv_rect(ax, ay + ah - 2, aw, 2, T_ACCENT);
        if (run->bnc_hit & 4u) cv_rect(ax, ay, 2, ah, T_ACCENT);
        if (run->bnc_hit & 8u) cv_rect(ax + aw - 2, ay, 2, ah, T_ACCENT);
        if (cfg->bnc_balls == 5u) {
            int32_t ground_y = ay + ah - 9;
            cv_text_on(ax + 4, ay + 3, &AF_S, run->gust ? "FALL (GUST)" : "FALL LEAVES", T_MID, T_SURF);
            cv_line(ax + 4, ground_y, ax + aw - 5, ground_y, T_RAISE);
            if (run->gust) {
                for (i = 0u; i < 3u; i++) {
                    int32_t wy = ay + 24 + (int32_t)i * ((ah - 38) / 3);
                    int32_t wx = ax + 14 + (int32_t)((ui.frame * 5u + i * 29u) % (uint32_t)(aw - 56));
                    cv_line(wx, wy, wx + 22, wy - 2, ux_mix(T_SURF, T_ACCENT, 50));
                }
            }
            for (i = 0u; i < 8u; i++) {
                int settled = (run->lt[i] > 0u);
                int32_t base_lx = ax + 8 + ((int32_t)run->lx[i] * (aw - 16)) / 255;
                int32_t sway = settled ? 0 : ((sine_i(((uint32_t)run->ly[i] * 5u + i * 37u) << 24) * 5) >> 15);
                int32_t lx = clamp(base_lx + sway, ax + 7, ax + aw - 8);
                int32_t ly = settled
                    ? (ground_y + 1 + (int32_t)(i % 3u))
                    : clamp(ay + ah - 10 - ((int32_t)run->ly[i] * (ah - 24)) / 255, ay + 16, ground_y);
                uint16_t lcol = settled ? T_TEXT : ((i & 1u) ? T_ACCENT : tc);
                int32_t tilt = settled ? 0 : (((sway >= 0) ? 1 : -1) * 2);
                if (settled && run->lt[i] >= 2u)
                    ts_cv_ring(lx, ground_y + 1, 5 + (int32_t)(8u - (run->lt[i] & 7u)), ux_mix(T_SURF, (i & 1u) ? T_ACCENT : tc, 55));
                /* Angled vector leaf blade + midrib stem */
                cv_line(lx - 4, ly - tilt, lx + 4, ly + tilt, lcol);
                cv_line(lx - 2, ly - 2 - (tilt / 2), lx + 2, ly + 2 + (tilt / 2), lcol);
                cv_line(lx - 2, ly + 2 - (tilt / 2), lx + 2, ly - 2 + (tilt / 2), lcol);
                cv_pset(lx, ly, T_INK);
            }
        } else {
            uint32_t nb = (uint32_t)clamp((int32_t)cfg->bnc_balls, 1, 4);
            uint32_t ph = song.playing ? (ui.frame / 2u) : 0u;
            for (i = 0u; i < nb; i++) {
                int32_t bx = ax + 6 + ((int32_t)run->bx[i] * (aw - 12)) / 255;
                int32_t by = ay + 6 + ((int32_t)run->by[i] * (ah - 12)) / 255;
                if (song.playing) {
                    int32_t pr = 6 + (int32_t)((ph + i * 3u) & 3u);
                    ts_cv_ring(bx, by, pr, ux_mix(T_SURF, i == 0u ? tc : T_ACCENT, 45));
                }
                ts_cv_disc(bx, by, i == 0u ? 5 : 4, i == 0u ? tc : T_ACCENT, T_SURF);
            }
        }
        break;
    }

    case TS_ENG_AWAKE: {
        uint32_t la = (uint32_t)clamp((int32_t)cfg->awk_lena, 1, 16);
        uint32_t lb = (uint32_t)clamp((int32_t)cfg->awk_lenb, 1, 16);
        int32_t wA = (gw - 24) / (int32_t)la, wB = (gw - 24) / (int32_t)lb;
        int32_t row_span = hd_y ? 64 : 26;
        int32_t yA = top + (hd_y ? 28 : 14), yB = mid + (hd_y ? 20 : 10);
        cv_text_on(8, top, &AF_S, "POLYRHYTHM A x B", T_MID, T_BG);
        for (i = 0u; i < la; i++) {
            uint8_t va = (ts_cfg.awake_a[ti][i >> 1] >> ((i & 1u) * 4u)) & 15u;
            int cur = ((run->pos_a % la) == i);
            int32_t bar_h = (hd_y ? 12 : 6) + (int32_t)(va & 7u) * (hd_y ? 7 : 3);
            cv_rrect(12 + (int32_t)i * wA, yA + row_span - bar_h, wA > 3 ? wA - 2 : wA, bar_h, 1, cur ? T_TEXT : tc, T_BG);
        }
        for (i = 0u; i < lb; i++) {
            uint8_t vb = (ts_cfg.awake_b[ti][i >> 1] >> ((i & 1u) * 4u)) & 15u;
            int cur = ((run->pos_b % lb) == i);
            int32_t bar_h = (hd_y ? 12 : 6) + (int32_t)(vb & 7u) * (hd_y ? 7 : 3);
            cv_rrect(12 + (int32_t)i * wB, yB + row_span - bar_h, wB > 3 ? wB - 2 : wB, bar_h, 1, cur ? T_TEXT : T_ACCENT, T_BG);
        }
        break;
    }

    case TS_ENG_POLY: {
        int32_t lh = (bot - top - 8) / 4;
        int32_t bx0 = hd_w ? 52 : 36;
        for (i = 0u; i < 4u; i++) {
            int32_t ly = top + 4 + (int32_t)i * lh;
            uint32_t dv = cfg->poly_div[i] ? cfg->poly_div[i] : (i + 3u);
            char lb[8]; lb[0] = '/'; fmt_int(lb + 1, (int32_t)dv);
            cv_text_on(8, ly + CAP_IN(S, lh), &AF_S, lb, T_MID, T_BG);
            cv_rrect(bx0, ly + 3, gw - (bx0 + 8), lh - 8, 2, T_SURF, T_BG);
            uint32_t ph = run->poly_step % dv;
            int fire = (ph == 0u);
            int32_t fill_w = (gw - (bx0 + 12)) * (int32_t)(ph + 1u) / (int32_t)dv;
            cv_rrect(bx0 + 2, ly + 5, fill_w, lh - 12, 2, fire ? T_TEXT : tc, T_SURF);
        }
        break;
    }

    case TS_ENG_QUAD: {
        int32_t cw = (gw - 40) / 4, ch = (bot - top - 14) / (int32_t)NTRK;
        int32_t x0 = (gw - cw * 4) / 2, y0 = top + 10;
        uint32_t r, col;
        for (r = 0u; r < NTRK; r++) {
            for (col = 0u; col < 4u; col++) {
                uint32_t pos = (col + ts_cfg.qcol[r]) & 3u;
                int cur = (ts_quad.pos[r] & 3u) == col;
                int32_t x = x0 + (int32_t)col * cw, y = y0 + (int32_t)r * ch;
                uint16_t bg = cur ? T_TRK(r) : T_SURF;
                char nb[4]; fmt_int(nb, ts_quad.grid[r][pos]);
                cv_rrect(x + 2, y + 2, cw - 4, ch - 4, 3, bg, T_BG);
                if (cur && song.playing && ((ui.frame / 2u) & 1u))
                    cv_frame(x + 1, y + 1, cw - 2, ch - 2, T_TEXT);
                cv_text_in(x + 2, y + CAP_IN(S, ch), cw - 4, &AF_S, nb, cur ? T_INK : T_MID, bg);
            }
        }
        break;
    }

    case TS_ENG_CONSTEL: {
        int32_t sx = 10, sy = top + 2, bw_c = gw - 20, bh_c = bot - top - 4;
        uint32_t c0, r0, active_col = run->cs_pos % 24u;
        int32_t ship_y_idx = clamp((int32_t)run->cs_auto_y, 0, 14);
        int32_t ship_x = sx + 8 + (int32_t)active_col * (bw_c - 16) / 23;
        int32_t ship_y = sy + 8 + ship_y_idx * (bh_c - 16) / 14;
        int32_t beam = (int32_t)cfg->cs_size * (bh_c - 16) / 14;
        int32_t beam_y0 = clamp(ship_y - beam, sy + 4, sy + bh_c - 5);
        int32_t beam_y1 = clamp(ship_y + beam, sy + 4, sy + bh_c - 5);
        cv_rrect(sx, sy, bw_c, bh_c, 4, T_SURF, T_BG);
        /* 2-layer parallax background starfield */
        {
            uint32_t fanim = song.playing ? (ui.frame / 2u) : 0u;
            for (i = 0u; i < 18u; i++) {
                uint32_t h_s = ts_hash(cfg->seed + 313u, i);
                int32_t p_far = (int32_t)((h_s + (uint32_t)(run->step_cnt / 2u) * 5u + fanim) % (uint32_t)(bw_c - 10));
                int32_t p_mid = (int32_t)((h_s * 3u + (uint32_t)run->step_cnt * 9u + fanim * 2u) % (uint32_t)(bw_c - 10));
                int32_t fy = sy + 4 + (int32_t)((h_s >> 8) % (uint32_t)(bh_c - 8));
                int32_t my_s = sy + 4 + (int32_t)((h_s >> 14) % (uint32_t)(bh_c - 8));
                cv_pset(sx + 5 + (bw_c - 11 - p_far), fy, T_DIM);
                cv_pset(sx + 5 + (bw_c - 11 - p_mid), my_s, ux_mix(T_SURF, T_MID, 65));
            }
        }
        /* Vertical firing beam onto quantized stars */
        cv_rect(ship_x - 2, beam_y0, 5, beam_y1 - beam_y0 + 1, ux_mix(T_SURF, tc, 35));
        cv_line(ship_x, beam_y0, ship_x, beam_y1, T_ACCENT);
        /* Quantized constellation star grid */
        for (c0 = 0u; c0 < 24u; c0++) {
            for (r0 = 0u; r0 < 15u; r0++) {
                if ((ts_hash(cfg->seed + r0 * 19u, c0) % 100u) < cfg->cs_dens) {
                    int32_t px = sx + 8 + (int32_t)c0 * (bw_c - 16) / 23;
                    int32_t py = sy + 8 + (int32_t)r0 * (bh_c - 16) / 14;
                    int32_t dy_r = (int32_t)r0 - ship_y_idx;
                    int in_beam = (c0 == active_col && (dy_r < 0 ? -dy_r : dy_r) <= (int32_t)cfg->cs_size);
                    if (in_beam) {
                        ts_cv_ring(px, py, 4, T_ACCENT);
                        cv_rect(px - 1, py - 1, 3, 3, T_TEXT);
                    } else {
                        cv_rect(px, py, 2, 2, (c0 == active_col) ? T_THEME : T_MID);
                    }
                }
            }
        }
        /* Crisp vector delta spacecraft */
        {
            int32_t x_nose = clamp(ship_x + 7, sx + 4, sx + bw_c - 4);
            int32_t x_tail = clamp(ship_x - 6, sx + 4, sx + bw_c - 4);
            int32_t x_notch = clamp(ship_x - 3, sx + 4, sx + bw_c - 4);
            int32_t y_top_w = clamp(ship_y - 5, sy + 4, sy + bh_c - 5);
            int32_t y_bot_w = clamp(ship_y + 5, sy + 4, sy + bh_c - 5);
            cv_line(x_tail - 3, ship_y, x_notch, ship_y, T_ACCENT);
            cv_line_t(x_nose, ship_y, x_tail, y_top_w, tc, 2);
            cv_line_t(x_nose, ship_y, x_tail, y_bot_w, tc, 2);
            cv_line(x_tail, y_top_w, x_notch, ship_y, T_THEME);
            cv_line(x_tail, y_bot_w, x_notch, ship_y, T_THEME);
            cv_rect(ship_x - 1, ship_y - 1, 3, 3, T_TEXT);
        }
        break;
    }

    case TS_ENG_SERIES: {
        uint32_t lp = cfg->sr_loop ? (uint32_t)clamp((int32_t)cfg->sr_loop, 1, 16) : 16u;
        int32_t cw = (gw - 24) / 16, x0 = (gw - cw * 16) / 2;
        cv_line(8, mid, gw - 8, mid, T_RAISE);
        for (i = 0u; i < 16u; i++) {
            uint32_t idx = (uint32_t)cfg->sr_start + (i % lp);
            int32_t v = clamp(ts_infinity_series(idx), -12, 12);
            int32_t py = mid - (v * (bot - top - 24)) / 24;
            int cur = ((run->sr_n % lp) == (i % lp));
            cv_line(x0 + (int32_t)i * cw + cw / 2, mid, x0 + (int32_t)i * cw + cw / 2, py, cur ? T_TEXT : tc);
            ts_cv_disc(x0 + (int32_t)i * cw + cw / 2, py, cur ? 4 : 2, cur ? T_TEXT : tc, T_BG);
        }
        break;
    }

    case TS_ENG_CHORD: {
        int32_t cw = (gw - 28) / 4, x0 = 12, cy = top + (hd_y ? 10 : 6), ch_h = hd_y ? 42 : 26;
        uint32_t pr = cfg->ch_prog % 8u, active_ci = (run->ch_idx + 3u) & 3u;
        for (i = 0u; i < 4u; i++) {
            int cur = (i == active_ci);
            uint16_t bg = cur ? tc : T_SURF;
            int32_t deg = (pr == 7u && ts_cfg.chord_user_n) ? ts_cfg.chord_user[i % ts_cfg.chord_user_n] : TS_CH_PROGS[pr < 7u ? pr : 0u][i];
            char nb[6]; fmt_int(nb + 1, deg); nb[0] = 'D';
            cv_rrect(x0 + (int32_t)i * (cw + 2), cy, cw - 2, ch_h, 3, bg, T_BG);
            cv_text_in(x0 + (int32_t)i * (cw + 2), cy + CAP_IN(S, ch_h), cw - 2, &AF_S, nb, cur ? T_INK : T_TEXT, bg);
        }
        /* Mini piano showing active chord notes */
        int32_t ky = cy + ch_h + (hd_y ? 14 : 10), kw = (gw - 24) / 14;
        for (i = 0u; i < 14u; i++) {
            uint8_t n = (uint8_t)(48u + i * 2u);
            int lit = 0;
            uint32_t j;
            for (j = 0u; j < run->ch_cur_n && j < 4u; j++)
                if ((run->ch_cur_notes[j] % 12u) == (n % 12u)) lit = 1;
            cv_rrect(12 + (int32_t)i * kw, ky, kw - 2, bot - ky - 6, 2, lit ? tc : T_SURF, T_BG);
        }
        break;
    }

    case TS_ENG_ANSWER: {
        static const char *const ST[5] = {"PLAY KEYS TO FEED", "LISTENING...", "ANSWERING", "ENO LOOPS", "CONTINUATOR"};
        const char *st = ST[run->an_status % 5u];
        int32_t bh_a = hd_y ? 26 : 20;
        cv_rrect(10, top + 2, gw - 20, bh_a, 3, T_SURF, T_BG);
        cv_text_in(12, top + 2 + CAP_IN(S, bh_a), gw - 24, &AF_S, st, run->an_status ? tc : T_MID, T_SURF);
        int32_t py = top + bh_a + 10, ph = bot - py - 6;
        cv_rrect(10, py, gw - 20, ph, 3, T_SURF, T_BG);
        if (cfg->an_mode == 1u) {
            for (i = 0u; i < 16u; i++) {
                if (!ts_bend[ti][i].active) continue;
                int32_t bx = 14 + (int32_t)i * (gw - 28) / 16;
                int32_t bh = clamp((int32_t)ts_bend[ti][i].vel * (ph - 10) / 127, 4, ph - 8);
                cv_rrect(bx, py + ph - 4 - bh, (gw - 28) / 16 - 2, bh, 1, tc, T_SURF);
            }
        } else {
            for (i = 0u; i < run->an_n && i < 64u; i++) {
                int32_t bx = 14 + (int32_t)(run->an_at[i] & 63u) * (gw - 28) / 64;
                int32_t by = py + ph - 8 - clamp((int32_t)(run->an_note[i] - 36) * (ph - 14) / 48, 0, ph - 14);
                int cur = ((run->an_step & 63u) == (run->an_at[i] & 63u));
                ts_cv_disc(bx + 2, by, cur ? 4 : 2, cur ? T_TEXT : tc, T_SURF);
            }
        }
        break;
    }

    default:
        break;
    }
}

static void ts_draw_cords(int32_t gw, int32_t gh, uint32_t ti)
{
    int32_t hd_y = (gh >= 280), hd_w = (gw >= 340);
    int32_t top = ts_top(gh), bot = gh - 6;
    int32_t strip_h = hd_y ? 26 : 20, pill_h = hd_y ? 32 : 24, scp_w = hd_w ? 68 : 50;
    int32_t sc_h = bot - top - (pill_h + 10);
    uint32_t ci = ts_ui_cord_sel % TS_CORD_LIVE;
    const ts_cord_t *cd = &ts_cfg.cords[ci];
    char lbl[32], amt_b[12];
    int32_t x, sc_w = gw - 16;
    int32_t scope_y = top + strip_h + 6, scope_h = sc_h - (strip_h + 6);
    int32_t scope_mid = scope_y + scope_h / 2;
    static const char *const KN[TS_CK_N] = {"BIPOLAR", "UNIPOLAR", "GATE", "HOLD"};
    (void)ti;
    ts_rt.sc_cord = (uint8_t)ci;
    if (scope_h < 28) scope_h = 28;

    /* Top strip: route info + bipolar meter (normal) OR expanded label + interactive [SCOPE] toggle pill */
    str_cpy(lbl, "M", sizeof lbl);
    fmt_int(lbl + 1, (int32_t)ci + 1);
    str_cpy(lbl + str_len(lbl), " ", sizeof lbl - str_len(lbl));
    str_cpy(lbl + str_len(lbl), TS_SRC_NAMES[cd->src % TS_CS_N], 7);
    str_cpy(lbl + str_len(lbl), "->", sizeof lbl - str_len(lbl));
    ts_dst_label(cd->dst, lbl + str_len(lbl));

    if (!ts_ui_cord_scope) {
        int32_t q15 = ts_rt.cord_out[ci];
        int32_t m_x = hd_w ? 172 : 96, m_w = hd_w ? 84 : 56, m_mid = m_x + m_w / 2;
        int32_t px = m_mid + (q15 * (m_w / 2 - 2)) / 32767;
        int32_t lx = px < m_mid ? px : m_mid, lw = px < m_mid ? (m_mid - px) : (px - m_mid);
        if (lw < 2) lw = 2;
        cv_rrect(8, top, sc_w - (scp_w + 4), strip_h, 3, T_SURF, T_BG);
        cv_text_fit(12, top + CAP_IN(S, strip_h), &AF_S, lbl, cd->on ? T_TEXT : T_DIM, T_SURF, hd_w ? 150 : 82);
        cv_rrect(m_x, top + (strip_h - 8) / 2, m_w, 8, 2, T_BG, T_SURF);
        cv_rect(m_mid, top + (strip_h - 8) / 2, 1, 8, T_RAISE);
        cv_rrect(lx, top + (strip_h - 8) / 2 + 1, lw, 6, 1, cd->on ? (q15 < 0 ? T_ACCENT : T_THEME) : T_DIM, T_BG);
        fmt_int(amt_b, cd->amt);
        str_cpy(amt_b + str_len(amt_b), "%", sizeof amt_b - str_len(amt_b));
        cv_text_r(gw - (scp_w + 14), top + CAP_IN(S, strip_h), &AF_S, amt_b, cd->on ? T_ACCENT : T_DIM, T_SURF);
    } else {
        cv_rrect(8, top, sc_w - (scp_w + 4), strip_h, 3, T_SURF, T_BG);
        cv_text_fit(12, top + CAP_IN(S, strip_h), &AF_S, lbl, cd->on ? T_ACCENT : T_DIM, T_SURF, hd_w ? 236 : 120);
        fmt_int(amt_b, cd->amt);
        str_cpy(amt_b + str_len(amt_b), "%", sizeof amt_b - str_len(amt_b));
        cv_text_r(gw - (scp_w + 14), top + CAP_IN(S, strip_h), &AF_S, amt_b, cd->on ? T_TEXT : T_DIM, T_SURF);
    }

    cv_rrect(gw - (scp_w + 8), top, scp_w, strip_h, 3, ts_ui_cord_scope ? T_ACCENT : T_RAISE, T_BG);
    cv_text_in(gw - (scp_w + 8), top + CAP_IN(S, strip_h), scp_w, &AF_S, "SCOPE",
               ts_ui_cord_scope ? T_INK : T_TEXT, ts_ui_cord_scope ? T_ACCENT : T_RAISE);

    /* Dual-trace SRC (T_DIM) vs OUT (T_THEME/T_ACCENT) 112-sample scrolling waveform ring */
    cv_rrect(8, scope_y, sc_w, scope_h, 3, T_SURF, T_BG);
    if (ts_ui_cord_scope) {
        int32_t q_y = (scope_h - 12) / 4;
        cv_line(10, scope_mid - q_y, 6 + sc_w, scope_mid - q_y, T_BG);
        cv_line(10, scope_mid + q_y, 6 + sc_w, scope_mid + q_y, T_BG);
    }
    cv_line(10, scope_mid, 6 + sc_w, scope_mid, T_RAISE);
    for (x = 1; x < 112; x++) {
        uint32_t i0 = (ts_rt.sc_w + (uint32_t)x - 1u) % 112u;
        uint32_t i1 = (ts_rt.sc_w + (uint32_t)x) % 112u;
        int32_t sx0 = 10 + ((x - 1) * (sc_w - 4)) / 111, sx1 = 10 + (x * (sc_w - 4)) / 111;
        int32_t amp_sc = scope_h / 2 - (ts_ui_cord_scope ? 14 : 6);
        if (amp_sc < 6) amp_sc = 6;
        int32_t sy0 = scope_mid - ((int32_t)ts_rt.sc_src[i0] * amp_sc) / 127;
        int32_t sy1 = scope_mid - ((int32_t)ts_rt.sc_src[i1] * amp_sc) / 127;
        int32_t dy0 = scope_mid - ((int32_t)ts_rt.sc_dst[i0] * amp_sc) / 127;
        int32_t dy1 = scope_mid - ((int32_t)ts_rt.sc_dst[i1] * amp_sc) / 127;
        cv_line(sx0, sy0, sx1, sy1, ts_ui_cord_scope ? T_MID : T_DIM);
        cv_line_t(sx0, dy0, sx1, dy1, cd->on ? (ts_ui_cord_scope ? T_ACCENT : T_THEME) : T_MID, 2);
    }
    if (ts_ui_cord_scope) {
        int32_t out_pct = (ts_rt.cord_out[ci] * 100) / 32767;
        cv_text_on(12, scope_y + 4, &AF_S, "SRC:MID  OUT:ACC", T_MID, T_SURF);
        cv_text_r(gw - 12, scope_y + 4, &AF_S, KN[cd->kind % TS_CK_N], T_THEME, T_SURF);
        if (scope_h >= 60) {
            str_cpy(lbl, "OUT ", sizeof lbl);
            if (out_pct > 0) { str_cpy(lbl + 4, "+", 2); fmt_int(lbl + 5, out_pct); }
            else fmt_int(lbl + 4, out_pct);
            str_cpy(lbl + str_len(lbl), "%", 2);
            cv_text_on(12, scope_y + scope_h - (hd_y ? 20 : 14), &AF_S, "112-SMP RING", T_DIM, T_SURF);
            cv_text_r(gw - 12, scope_y + scope_h - (hd_y ? 20 : 14), &AF_S, lbl, cd->on ? T_ACCENT : T_DIM, T_SURF);
        }
    } else if (scope_h >= 52) {
        cv_text_on(12, scope_y + 4, &AF_S, "SRC vs OUT", T_MID, T_SURF);
        cv_text_r(gw - 12, scope_y + 4, &AF_S, KN[cd->kind % TS_CK_N], T_THEME, T_SURF);
    }

    /* Bottom 16-cord patch route selector strip (paginated over TS_CORD_LIVE=32: bank 1..16 / 17..32) */
    int32_t py = top + sc_h + 4, pw = sc_w / 16;
    uint32_t bank = (ci >> 4) * 16u;
    uint32_t i;
    for (i = 0u; i < 16u; i++) {
        uint32_t cidx = bank + i;
        int sel = (cidx == ci);
        int on = (ts_cfg.cords[cidx].on && ts_cfg.cords[cidx].src && ts_cfg.cords[cidx].dst);
        int32_t bx = 8 + (int32_t)i * pw;
        uint16_t bg = sel ? T_THEME : on ? T_TRK(ts_cfg.cords[cidx].dst_trk % NTRK) : T_SURF;
        cv_rrect(bx + 1, py, pw - 2, pill_h, 2, bg, T_BG);
        if (sel) cv_frame(bx, py - 1, pw, pill_h + 2, T_TEXT);
        char n[4]; fmt_int(n, (int32_t)cidx + 1);
        cv_text_in(bx + 1, py + CAP_IN(S, pill_h), pw - 2, &AF_S, n, sel ? T_INK : on ? T_TEXT : T_DIM, bg);
    }
}

static void ts_draw_org(int32_t gw, int32_t gh, uint32_t ti)
{
    int32_t hd_y = (gh >= 280);
    int32_t top = ts_top(gh), bot = gh - 6, h = bot - top;
    int32_t ox = gw / 4 + 2, oy = top + h / 2 + (hd_y ? 8 : 0);
    int32_t orb_r = clamp(h / 2 - (hd_y ? 22 : 12), 20, hd_y ? 86 : 62);
    uint32_t i;

    /* Left: Orbiting Sprott attractors TIDE 1..3 */
    cv_rrect(6, top, gw / 2 - 10, h, 4, T_SURF, T_BG);
    ts_cv_ring(ox, oy, orb_r, T_RAISE);
    ts_cv_ring(ox, oy, orb_r * 2 / 3, T_RAISE);
    for (i = 0u; i < 3u; i++) {
        int32_t vx = ts_organic_out(ti, i);
        int32_t vy = ts_organic_out(ti, (i + 1u) % 3u);
        int32_t px = ox + (vx * (orb_r - 4)) / 32768;
        int32_t py = oy + (vy * (orb_r - 4)) / 32768;
        uint16_t col = i == 0u ? T_THEME : i == 1u ? T_ACCENT : T_TRK(ti);
        cv_line(ox, oy, px, py, ux_mix(T_SURF, col, 65));
        ts_cv_disc(px, py, 4, col, T_SURF);
    }
    cv_text_on(10, top + 3, &AF_S, "TIDE 1-3", T_MID, T_SURF);

    /* Right: 8-channel SWARM LFO + BUS A/B */
    int32_t rx = gw / 2 + 2, rw = gw - rx - 6;
    cv_rrect(rx, top, rw, h, 4, T_SURF, T_BG);
    cv_text_on(rx + 4, top + 3, &AF_S, "SWARM 1-8 + BUS", T_MID, T_SURF);
    int32_t col_w = (rw - 12) / 10;
    int32_t base_y = top + 16 + (h - 24) / 2;
    cv_line(rx + 4, base_y, rx + rw - 4, base_y, T_RAISE);
    for (i = 0u; i < 10u; i++) {
        int32_t v = i < 8u ? ts_organic_out(ti, 3u + i) : (i == 8u ? ts_rt.bus_val[0] : ts_rt.bus_val[1]);
        int32_t bh = (v * ((h - 32) / 2)) / 32768;
        int32_t bx = rx + 6 + (int32_t)i * col_w;
        uint16_t col = i < 8u ? ux_mix(T_ACCENT, T_THEME, (int32_t)i * 12) : T_TEXT;
        if (bh >= 0) cv_rect(bx, base_y - bh, col_w - 2, bh > 1 ? bh : 1, col);
        else         cv_rect(bx, base_y, col_w - 2, -bh > 1 ? -bh : 1, col);
    }
}

static void ts_draw_matrix(int32_t gw, int32_t gh)
{
    int32_t hd_y = (gh >= 280), hd_w = (gw >= 340);
    int32_t top = ts_top(gh), bot = gh - (hd_y ? 32 : 24);
    int32_t hdr_r = hd_y ? 22 : 16;
    int32_t ml = hd_w ? 38 : 28, mr = gw - 10;
    int32_t cw = (mr - ml) / (int32_t)NTRK, ch = (bot - top - hdr_r) / (int32_t)NTRK;
    uint32_t r, k;
    cv_text_on(6, top, &AF_S, "FR\\TO", T_MID, T_BG);
    for (k = 0u; k < NTRK; k++) {
        char n[3] = {'T', (char)('1' + k), 0};
        cv_text_in(ml + (int32_t)k * cw, top, cw, &AF_S, n, T_TRK(k), T_BG);
        cv_text_on(6, top + hdr_r + (int32_t)k * ch + CAP_IN(S, ch), &AF_S, n, T_TRK(k), T_BG);
    }
    for (r = 0u; r < NTRK; r++) {
        for (k = 0u; k < NTRK; k++) {
            int32_t x = ml + (int32_t)k * cw, y = top + hdr_r + (int32_t)r * ch;
            uint32_t lv = ts_mx_level(r, k), midx = 0u, n = ts_mx_cell(r, k, 0u, &midx);
            int sel = (r == ts_ui_mx_from && k == ts_ui_mx_to);
            uint16_t fill = n ? ux_mix(T_SURF, T_TRK(r), 18 + (int32_t)(lv ? lv - 1u : 0u) * 6) : T_SURF;
            cv_rrect(x + 2, y + 2, cw - 4, ch - 4, 3, fill, T_BG);
            if (sel) cv_frame(x + 1, y + 1, cw - 2, ch - 2, T_TEXT);
            if (n) {
                /* Dynamic pulse fill inset proportional to live active cord modulation depth */
                int32_t max_pw = cw - 8, max_ph = ch - 8;
                int32_t pw_in = clamp((max_pw * (3 + (int32_t)lv)) / 10, 8, max_pw);
                int32_t ph_in = clamp((max_ph * (3 + (int32_t)lv)) / 10, 6, max_ph);
                int32_t px_in = x + 2 + ((cw - 4) - pw_in) / 2;
                int32_t py_in = y + 2 + ((ch - 4) - ph_in) / 2;
                uint16_t pcol = ux_mix(T_RAISE, T_TRK(r), 35 + (int32_t)lv * 8);
                char m[6];
                cv_rrect(px_in, py_in, pw_in, ph_in, 2, pcol, fill);
                if (n > 1u) { fmt_int(m, (int32_t)n); uint32_t sl = str_len(m); m[sl] = '*'; m[sl + 1u] = 0; }
                else        { m[0] = 'M'; fmt_int(m + 1, (int32_t)midx + 1); }
                if (ch >= 18)
                    cv_text_in(x + 2, y + CAP_IN(S, ch), cw - 4, &AF_S, m, T_TEXT, pcol);
                if (ch >= 28) {
                    int32_t bw = clamp((int32_t)lv * (cw - 12) / 7, 2, cw - 12);
                    cv_rect(x + 6, y + ch - 7, bw, 2, T_ACCENT);
                }
            }
        }
    }
    /* Footer route readout + [EDIT CORD] jump button when cell has active cord */
    uint32_t midx = TS_CORD_LIVE;
    uint32_t cnt = ts_mx_cell(ts_ui_mx_from, ts_ui_mx_to, ts_ui_mx_k, &midx);
    int32_t eb_w = hd_w ? 94 : 66, eb_h = hd_y ? 24 : 16, eb_y = gh - (hd_y ? 28 : 20);
    if (cnt && midx < TS_CORD_LIVE) {
        char buf[36]; str_cpy(buf, TS_SRC_NAMES[ts_cfg.cords[midx].src % TS_CS_N], 8);
        str_cpy(buf + str_len(buf), "->", 3);
        ts_dst_label(ts_cfg.cords[midx].dst, buf + str_len(buf));
        str_cpy(buf + str_len(buf), " ", 2);
        fmt_int(buf + str_len(buf), ts_cfg.cords[midx].amt);
        str_cpy(buf + str_len(buf), "%", 2);
        cv_text_fit(8, eb_y + CAP_IN(S, eb_h), &AF_S, buf, T_THEME, T_BG, gw - eb_w - 22);
        cv_rrect(gw - eb_w - 8, eb_y, eb_w, eb_h, 3, T_ACCENT, T_BG);
        cv_text_in(gw - eb_w - 8, eb_y + CAP_IN(S, eb_h), eb_w, &AF_S, "EDIT CORD", T_INK, T_ACCENT);
    } else {
        cv_text_in(8, eb_y + CAP_IN(S, eb_h), gw - 16, &AF_S, "EMPTY CELL (K4 TO WIRE)", T_DIM, T_BG);
    }
}

static uint32_t ts_land_project_seed(uint32_t ti)
{
    char pnm[16];
    uint32_t slot = (song.g[G_SLOT] > 0) ? (uint32_t)(song.g[G_SLOT] - 1) : 0u;
    uint32_t h = 2166136261u, k;
    memset(pnm, 0, sizeof pnm);
    if (project_name(slot, pnm) && pnm[0]) {
        for (k = 0u; k < sizeof pnm && pnm[k]; k++)
            h = (h ^ (uint8_t)pnm[k]) * 16777619u;
    } else {
        h ^= (uint32_t)ts_cfg.trk[ti].seed * 2654435761u ^ ((uint32_t)ts_cfg.lf.gen_seed << 8) ^ slot;
    }
    return h;
}

static void ts_draw_land(int32_t gw, int32_t gh, uint32_t ti)
{
    int32_t hd_y = (gh >= 280);
    int32_t top = ts_top(gh), bot = gh - 6;
    int32_t map_y = top + (hd_y ? 26 : 20), map_h = (gh >= 190) ? (bot - map_y - (hd_y ? 46 : 38)) : (bot - map_y - 4);
    int32_t map_x = 10, map_w = gw - 20;
    int32_t water_y = map_y + (map_h * 58) / 100;
    int32_t en_pct = clamp(((int32_t)ts_rt.energy_q15 + 32768) * 100 / 65535, 0, 100);
    uint32_t lseed = ts_land_project_seed(ti);
    uint32_t lm_kind = lseed & 3u;
    uint32_t i, age, ring_cnt = 0u, tr_cnt[NTRK] = {0};
    uint16_t hill_col = ux_mix(T_BG, T_SURF, 75);
    uint16_t sil_col = ux_mix(T_BG, T_TEXT, 32);
    uint16_t sil_hi = ux_mix(T_BG, T_THEME, 48);
    char b[32];

    cv_rrect(6, top, gw - 12, bot - top, 5, T_SURF, T_BG);
    /* Top landscape telemetry strip */
    {
        str_cpy(b, "ENRG:", sizeof b);
        fmt_int(b + 5, en_pct);
        str_cpy(b + str_len(b), "%  BLK:", sizeof b - str_len(b));
        fmt_int(b + str_len(b), (int32_t)(ts_rt.lf_blk & 9999u));
        cv_text_on(12, top + 4, &AF_S, b, T_MID, T_SURF);
        if (ts_run[ti].last_note) {
            note_name(b, ts_run[ti].last_note);
            cv_text_r(gw - 12, top + 4, &AF_S, b, T_TRK(ti), T_SURF);
        } else {
            cv_text_r(gw - 12, top + 4, &AF_S, "LIVE", T_THEME, T_SURF);
        }
    }

    /* Project-name-seeded atmospheric landscape canvas */
    cv_rrect(map_x, map_y, map_w, map_h, 4, T_BG, T_SURF);
    {
        int32_t moon_x = map_x + 26 + (int32_t)((lseed >> 4) % (uint32_t)(map_w - 52));
        int32_t moon_y = map_y + 12 + (int32_t)((lseed >> 12) % (uint32_t)clamp((water_y - map_y) / 2, 6, 22));
        int32_t moon_r = (map_h >= 100) ? 7 : 5;
        uint32_t shim_ph = (ts_rt.lf_blk >> 2) + (ui.frame / 2u);

        /* Moon + soft halo */
        ts_cv_ring(moon_x, moon_y, moon_r + 3, ux_mix(T_BG, T_THEME, 28));
        ts_cv_disc(moon_x, moon_y, moon_r, ux_mix(T_BG, T_TEXT, 82), T_BG);

        /* Distant seeded mountain ridge */
        {
            int32_t prev_rx = map_x + 2, prev_ry = water_y;
            for (i = 0u; i <= 16u; i++) {
                int32_t rx = map_x + 2 + (int32_t)i * (map_w - 4) / 16;
                int32_t peak = (i == 0u || i == 16u) ? 0
                             : (int32_t)((ts_hash(lseed, i) % (uint32_t)clamp(water_y - map_y - 12, 8, 28)));
                int32_t ry = water_y - peak;
                if (i > 0u) cv_line(prev_rx, prev_ry, rx, ry, hill_col);
                if (ry < water_y) cv_rect(rx, ry, 2, water_y - ry, hill_col);
                prev_rx = rx; prev_ry = ry;
            }
        }

        /* Project-name-seeded silhouette landmark: Torii / Pagoda / Cherry Tree / Arch Bridge */
        {
            int32_t lx = map_x + 48 + (int32_t)((lseed >> 8) % (uint32_t)(map_w - 96));
            int32_t lh = clamp(water_y - map_y - 10, 20, 44);
            if (lm_kind == 0u) {
                /* Torii Gate */
                int32_t tw = lh * 85 / 100;
                cv_line_t(lx - tw / 2, water_y, lx - tw / 2 + 2, water_y - lh + 6, sil_col, 2);
                cv_line_t(lx + tw / 2, water_y, lx + tw / 2 - 2, water_y - lh + 6, sil_col, 2);
                cv_line_t(lx - tw / 2 - 5, water_y - lh + 3, lx + tw / 2 + 5, water_y - lh + 3, sil_hi, 2);
                cv_line(lx - tw / 2 - 7, water_y - lh + 1, lx - tw / 2 - 3, water_y - lh + 3, sil_hi);
                cv_line(lx + tw / 2 + 3, water_y - lh + 3, lx + tw / 2 + 7, water_y - lh + 1, sil_hi);
                cv_rect(lx - tw / 2 - 1, water_y - lh + 11, tw + 2, 2, sil_col);
                cv_rect(lx - 2, water_y - lh + 5, 4, 6, sil_hi);
            } else if (lm_kind == 1u) {
                /* 3-Tier Pagoda */
                int32_t tier;
                cv_line(lx, water_y - lh, lx, water_y - lh + 8, sil_hi);
                for (tier = 0; tier < 3; tier++) {
                    int32_t ty = water_y - (3 - tier) * (lh - 8) / 3;
                    int32_t th = (lh - 8) / 3;
                    int32_t tw = 12 + tier * 6;
                    cv_rect(lx - tw / 2 + 2, ty + 3, tw - 4, th - 3, sil_col);
                    cv_line_t(lx - tw / 2 - 3, ty + 3, lx + tw / 2 + 3, ty + 3, sil_hi, 2);
                    cv_pset(lx - tw / 2 - 4, ty + 2, sil_hi);
                    cv_pset(lx + tw / 2 + 4, ty + 2, sil_hi);
                }
            } else if (lm_kind == 2u) {
                /* Cherry Tree */
                uint16_t blos_col = ux_mix(T_BG, T_ACCENT, 48);
                cv_line_t(lx - 2, water_y, lx, water_y - lh * 65 / 100, sil_col, 2);
                cv_line(lx, water_y - lh * 50 / 100, lx - 10, water_y - lh * 72 / 100, sil_col);
                cv_line(lx, water_y - lh * 55 / 100, lx + 11, water_y - lh * 76 / 100, sil_col);
                ts_cv_disc(lx - 9, water_y - lh * 74 / 100, 6, blos_col, T_BG);
                ts_cv_disc(lx + 10, water_y - lh * 76 / 100, 7, blos_col, T_BG);
                ts_cv_disc(lx + 1, water_y - lh * 82 / 100, 8, ux_mix(T_BG, T_THEME, 44), T_BG);
            } else {
                /* Arch Bridge */
                int32_t bw = clamp(map_w / 2, 56, 96);
                int32_t bh = clamp(lh * 55 / 100, 12, 22);
                int32_t px = lx - bw / 2, py = water_y;
                for (i = 1u; i <= 12u; i++) {
                    int32_t nx = lx - bw / 2 + (int32_t)i * bw / 12;
                    int32_t u = (int32_t)i - 6;
                    int32_t ny = water_y - bh + (u * u * bh) / 36;
                    cv_line_t(px, py, nx, ny, sil_hi, 2);
                    cv_line(nx, ny - 3, nx, ny, sil_col);
                    px = nx; py = ny;
                }
                cv_line(lx - bw / 2, water_y - bh - 3, lx + bw / 2, water_y - bh - 3, sil_col);
            }
        }

        /* Water horizon & shimmer reflections */
        cv_line(map_x + 2, water_y, map_x + map_w - 3, water_y, T_RAISE);
        {
            int32_t water_h = map_y + map_h - water_y - 3;
            for (i = 0u; i < 6u && water_h > 8; i++) {
                int32_t ry = water_y + 3 + (int32_t)i * (water_h - 4) / 6;
                int32_t sw = clamp(16 - (int32_t)i * 2, 4, 16);
                int32_t sway = ((sine_i((shim_ph + i * 7u) << 25) * 4) >> 15);
                int32_t sx = clamp(moon_x - sw / 2 + sway, map_x + 4, map_x + map_w - sw - 4);
                cv_rect(sx, ry, sw, 1, ux_mix(T_BG, T_THEME, 45 - (int32_t)i * 5));
            }
        }

        /* Rest mist bands across water horizon when energy rests or dips low */
        if (ts_rt.energy_rest || en_pct < 38) {
            int32_t m_drift = (int32_t)((shim_ph * 2u) % 24u) - 12;
            uint16_t mist_c = ux_mix(T_BG, T_MID, ts_rt.energy_rest ? 38 : 24);
            cv_rect(clamp(map_x + 16 + m_drift, map_x + 4, map_x + map_w - 64), water_y - 3, 56, 2, mist_c);
            cv_rect(clamp(map_x + map_w / 2 - 20 - m_drift, map_x + 4, map_x + map_w - 72), water_y + 2, 64, 2, mist_c);
        }

        /* Expanding track-colored elliptical rain ripples on note triggers */
        {
            int32_t water_h = map_y + map_h - water_y - 8;
            if (water_h < 8) water_h = 8;
            for (age = 0u; age < 16u; age++) {
                uint32_t idx = (ts_rt.land_w + 15u - age) & 15u;
                uint8_t n = ts_rt.land_n[idx];
                uint8_t tr = ts_rt.land_t[idx] % NTRK;
                uint8_t vel = ts_rt.land_v[idx];
                int32_t rx, ry, rad_x, rad_y, ppx = 0, ppy = 0;
                uint16_t rcol;
                if (!n) continue;
                ring_cnt++;
                tr_cnt[tr]++;
                rx = map_x + 18 + (int32_t)((ts_hash(n, idx + (lseed & 255u)) % (uint32_t)(map_w - 36)));
                ry = water_y + 5 + (int32_t)((ts_hash(idx + 7u, n) % (uint32_t)water_h));
                rad_x = clamp(4 + (int32_t)age + (int32_t)vel / 28, 4, 22);
                rad_y = clamp(rad_x / 3, 2, 7);
                rcol = (age < 3u) ? T_TRK(tr) : ux_mix(T_BG, T_TRK(tr), clamp(82 - (int32_t)age * 5, 18, 82));
                for (i = 0u; i <= 12u; i++) {
                    uint32_t ang = (i % 12u) * (0xFFFFFFFFu / 12u);
                    int32_t ex = clamp(rx + ((sine_i(ang + 0x40000000u) * rad_x) >> 15), map_x + 2, map_x + map_w - 3);
                    int32_t ey = clamp(ry + ((sine_i(ang) * rad_y) >> 15), water_y + 1, map_y + map_h - 3);
                    if (i > 0u) cv_line(ppx, ppy, ex, ey, rcol);
                    ppx = ex; ppy = ey;
                }
                if (age <= 1u)
                    cv_rect(rx - 1, ry - 1, 3, 2, T_TEXT);
            }
            if (!ring_cnt) {
                for (i = 0u; i < NTRK; i++) {
                    int32_t rx = map_x + 32 + (int32_t)i * (map_w - 64) / ((int32_t)NTRK > 1 ? (int32_t)NTRK - 1 : 1);
                    int32_t ry = water_y + 6 + (int32_t)((i * 5u) % (uint32_t)water_h);
                    uint16_t col = ts_cfg.trk[i].mode ? T_TRK(i) : T_DIM;
                    int32_t ppx = 0, ppy = 0, k;
                    for (k = 0; k <= 12; k++) {
                        uint32_t ang = (uint32_t)(k % 12) * (0xFFFFFFFFu / 12u);
                        int32_t ex = clamp(rx + ((sine_i(ang + 0x40000000u) * 8) >> 15), map_x + 2, map_x + map_w - 3);
                        int32_t ey = clamp(ry + ((sine_i(ang) * 3) >> 15), water_y + 1, map_y + map_h - 3);
                        if (k > 0) cv_line(ppx, ppy, ex, ey, col);
                        ppx = ex; ppy = ey;
                    }
                }
            }
        }
    }

    /* Bottom track density & fade bars */
    if (gh >= 190) {
        int32_t hd_w = (gw >= 340);
        int32_t nshow = (NTRK > 4u && !hd_w) ? 4 : (int32_t)NTRK;
        int32_t by = bot - 34, bw = (gw - 20 - (nshow - 1) * 3) / nshow;
        int32_t k;
        for (k = 0; k < nshow; k++) {
            uint32_t trk_i = (NTRK > 4u && !hd_w) ? ui_bank_trk((uint32_t)k) : (uint32_t)k;
            int32_t bx = 10 + k * (bw + 3);
            int32_t fw = clamp((bw - 8) * (int32_t)clamp(ts_rt.ent_fade_q12[trk_i], 0, 4096) / 4096, 2, bw - 8);
            uint16_t bg = (trk_i == ti) ? T_RAISE : T_BG;
            cv_rrect(bx, by, bw, 28, 3, bg, T_SURF);
            b[0] = 'T'; b[1] = (char)('1' + trk_i); b[2] = ':';
            fmt_int(b + 3, (int32_t)tr_cnt[trk_i]);
            cv_text_in(bx, by + 3, bw, &AF_S, b, T_TRK(trk_i), bg);
            cv_rrect(bx + 4, by + 19, bw - 8, 5, 1, T_SURF, bg);
            cv_rrect(bx + 4, by + 19, fw, 5, 1, ts_rt.ent_mute[trk_i] ? T_DIM : T_TRK(trk_i), T_SURF);
        }
    }
}

static void ts_ui_graph(uint32_t g, uint32_t c)
{
    uint32_t ti = song.sel % NTRK, i;
    uint16_t tc = T_TRK(ti);
    int32_t gw = (int32_t)(cv_w ? cv_w : 240u);
    int32_t gh = (int32_t)graph_h();
    int32_t hd_y = (gh >= 280), hd_w = (gw >= 340);
    int32_t top = ts_top(gh), bot = gh - 6;
    const ts_trk_cfg_t *cfg = &ts_cfg.trk[ti];
    const ts_trk_run_t *run = &ts_run[ti];

    static const char *const HDR_NM[20] = {
        "LIVE GEN", "GEN MOD", "EVOLVE", "TWEAK", "LOGIC", "CORDS", "TIDE SWM",
        "PIECE", "ENTRIES", "GENERATE", "LANDSCPE", "MICRO 61",
        "FORM", "LENGTH", "TIMING", "ENERGY", "MATRIX", "KEY", "CHAIN", "PERF"
    };
    uint32_t hi = (g >= GR_TS_GEN && g <= GR_TS_SCL) ? (g - GR_TS_GEN) :
                  (g >= GR_TS_FORM && g <= GR_TS_PERF) ? (12u + (g - GR_TS_FORM)) : 0u;
    ts_cv_header(gw, ti, HDR_NM[hi % 20u], tc);

    switch (g) {
    case GR_TS_GEN:
        ts_draw_gen(gw, gh, ti, tc);
        break;

    case GR_TS_GEN2: {
        static const char *const LN[4] = {"OVR", "FILL", "HARM", "ACCMP"};
        char b[28];
        int32_t ban_h = hd_y ? 32 : 26, pill_w = hd_w ? 72 : 52, pill_h = hd_y ? 22 : 18;
        int32_t bt_h = hd_y ? 28 : 18, bt_y = bot - (bt_h + 4);
        int32_t yM;
        cv_rrect(8, top + 2, gw - 16, ban_h, 3, T_SURF, T_BG);
        cv_text_on(14, top + 2 + CAP_IN(S, ban_h), &AF_S, ts_ui_sublayer ? "OCTAVE / SUBLAYER" : "HYBRID LAYER:", T_MID, T_SURF);
        cv_rrect(gw - (pill_w + 14), top + 2 + (ban_h - pill_h) / 2, pill_w, pill_h, 3, ts_ui_sublayer ? T_ACCENT : T_RAISE, T_SURF);
        cv_text_in(gw - (pill_w + 14), top + 2 + (ban_h - pill_h) / 2 + CAP_IN(S, pill_h), pill_w, &AF_S,
                   ts_ui_sublayer ? "OCT/SP" : LN[cfg->lyr_mode % 4u],
                   ts_ui_sublayer ? T_INK : tc, ts_ui_sublayer ? T_ACCENT : T_RAISE);

        if (hd_y) {
            /* HD Octave Range & Seed/Density Telemetry Band */
            uint8_t bo = cfg->base_oct ? (uint8_t)clamp((int32_t)cfg->base_oct, 1, 6) : 4u;
            uint8_t sp = cfg->oct_span ? (uint8_t)clamp((int32_t)cfg->oct_span, 1, 4) : 2u;
            uint8_t note_oct = run->last_note ? (uint8_t)clamp((int32_t)(run->last_note / 12u), 0, 8) : 9u;
            int32_t oy = top + ban_h + 8, oh = 44, ow = (gw - 24 - 7 * 3) / 8;
            cv_rrect(8, oy, gw - 16, oh, 4, T_SURF, T_BG);
            cv_text_on(14, oy + 4, &AF_S, "OCTAVE SPAN", T_MID, T_SURF);
            fmt_int(b, (int32_t)bo);
            str_cpy(b + str_len(b), "..", 3);
            fmt_int(b + str_len(b), (int32_t)clamp((int32_t)bo + (int32_t)sp - 1, 1, 8));
            str_cpy(b + str_len(b), "  SEED:", 8);
            fmt_int(b + str_len(b), cfg->seed);
            cv_text_r(gw - 14, oy + 4, &AF_S, b, T_ACCENT, T_SURF);
            for (i = 0u; i < 8u; i++) {
                uint32_t o = i + 1u;
                int in_r = (o >= bo && o < (uint32_t)bo + sp);
                int act_o = (note_oct == o);
                int32_t ox = 12 + (int32_t)i * (ow + 3);
                uint16_t obg = act_o ? T_ACCENT : (in_r ? tc : T_BG);
                char ob[4]; ob[0] = 'O'; ob[1] = (char)('1' + i); ob[2] = 0;
                cv_rrect(ox, oy + 22, ow, 18, 2, obg, T_SURF);
                cv_text_in(ox, oy + 22 + CAP_IN(S, 18), ow, &AF_S, ob, (act_o || in_r) ? T_INK : T_DIM, obg);
            }
            yM = oy + oh + 10;
        } else {
            yM = top + 34;
        }

        int32_t cw = (gw - 24) / 16;
        cv_text_on(10, yM, &AF_S, hd_w ? "STEP PRESERVE / COMMIT" : "PRESERVE", T_MID, T_BG);
        if (gh >= 190) {
            str_cpy(b, "DIR:", sizeof b);
            str_cpy(b + 4, TS_DIR_NAMES[cfg->seq_dir % TS_DIR_N], sizeof b - 4);
            cv_text_r(gw - 10, yM, &AF_S, b, T_THEME, T_BG);
        }
        {
            int32_t hdr_gap = hd_y ? 22 : 13;
            int32_t foot_gap = hd_y ? 26 : 17;
            int32_t grid_h = bt_y - yM - hdr_gap - (hd_y ? 24 : 4);
            int32_t row_h = (gh >= 190 && grid_h >= 40) ? (grid_h - (hd_y ? 12 : 4)) / 2 : grid_h;
            uint32_t pulse = song.playing ? ((ui.frame / 2u) & 1u) : 0u;
            for (i = 0u; i < 16u; i++) {
                int cur = ((run->step_idx & 15u) == i);
                int filled = trk[ti].step[i].time == ST_NOTE;
                int32_t sx = 12 + (int32_t)i * cw;
                int32_t sy1 = yM + hdr_gap;
                uint16_t col1 = cur ? (pulse ? T_ACCENT : T_TEXT) : filled ? T_ACCENT : T_SURF;
                cv_rrect(sx, sy1, cw - 2, row_h, 2, col1, T_BG);
                if (cur && hd_y) cv_frame(sx - 1, sy1 - 1, cw, row_h + 2, T_TEXT);
                if (gh >= 190 && grid_h >= 40) {
                    int filled2 = trk[ti].step[16u + i].time == ST_NOTE;
                    int cur2 = ((run->step_idx & 31u) == (16u + i));
                    int32_t sy2 = sy1 + row_h + (hd_y ? 8 : 3);
                    uint16_t col2 = cur2 ? (pulse ? T_ACCENT : T_TEXT) : filled2 ? tc : T_SURF;
                    cv_rrect(sx, sy2, cw - 2, row_h, 2, col2, T_BG);
                    if (cur2 && hd_y) cv_frame(sx - 1, sy2 - 1, cw, row_h + 2, T_TEXT);
                }
            }
            if (gh >= 190 && grid_h >= 40) {
                str_cpy(b, "LAST CMMT:", sizeof b);
                fmt_int(b + 10, (int32_t)run->last_commit);
                str_cpy(b + str_len(b), " STP", sizeof b - str_len(b));
                cv_text_on(12, bt_y - foot_gap, &AF_S, b, run->last_commit ? T_TEXT : T_DIM, T_BG);
            }
        }
        {
            /* Preserve Lote 0 [COMMIT Nb] & [UNDO CMMT] touch pill coordinates */
            int32_t bw = (gw - 28) / 2;
            char cbuf[16];
            str_cpy(cbuf, "COMMIT ", 8);
            fmt_int(cbuf + 7, ts_ui_print_bars);
            str_cpy(cbuf + str_len(cbuf), "b", 2);
            cv_rrect(10, bt_y, bw, bt_h, 4, cfg->mode ? T_ACCENT : T_SURF, T_BG);
            cv_frame(10, bt_y, bw, bt_h, cfg->mode ? T_ACCENT : T_DIM);
            cv_text_in(10, bt_y + CAP_IN(S, bt_h), bw, &AF_S, cbuf, cfg->mode ? T_BG : T_TEXT, cfg->mode ? T_ACCENT : T_SURF);
            cv_rrect(18 + bw, bt_y, bw, bt_h, 4, run->undo_valid ? T_THEME : T_SURF, T_BG);
            cv_frame(18 + bw, bt_y, bw, bt_h, run->undo_valid ? T_THEME : T_DIM);
            cv_text_in(18 + bw, bt_y + CAP_IN(S, bt_h), bw, &AF_S, run->undo_valid ? "UNDO CMMT" : "UNDO (--)",
                       run->undo_valid ? T_BG : T_MID, run->undo_valid ? T_THEME : T_SURF);
        }
        break;
    }

    case GR_TS_SEVO: {
        static const char *const HOW[TS_SEVO_N] = {"DRIFT", "ORNMT", "RETRO", "INVRT", "ROTAT", "AUGMT"};
        int32_t box_y = top + (hd_y ? 24 : 16), box_h = bot - box_y - (hd_y ? 26 : 16);
        int32_t base_y = box_y + box_h - 4;
        int32_t cw = (gw - 24) / 16, bw = cw > 4 ? cw - 3 : cw - 1;
        uint8_t amt = cfg->mode ? cfg->ev_amount : cfg->se_amount;
        uint8_t lck = cfg->mode ? cfg->ev_lock : cfg->se_lock;
        char b[28];
        if (box_h < 32) box_h = 32;

        cv_text_on(10, top + 1, &AF_S, "WRIT vs MUT/RATCH", T_MID, T_BG);
        cv_text_r(gw - 10, top + 1, &AF_S, HOW[cfg->se_how % TS_SEVO_N], T_ACCENT, T_BG);
        cv_rrect(8, box_y, gw - 16, box_h, 4, T_SURF, T_BG);

        for (i = 0u; i < 16u; i++) {
            const step_t *st = &trk[ti].step[i];
            int8_t acc = ts_step_acc[ti][i];
            uint8_t cur_c = ts_acc_cur[ti][i];
            uint32_t ratch = (st->time == ST_NOTE) ? step_ratchet(st) : 1u;
            uint32_t sub = ts_sub_at(ti, i);
            int cur = ((run->step_idx & 15u) == i);
            int32_t x = 12 + (int32_t)i * cw;
            int32_t max_bh = box_h - 10;
            int32_t w_h = 4;
            int mut_hit = (acc != 0 || cur_c != 0u || ratch > 1u || sub > 1u ||
                           ((ts_hash(cfg->seed + (uint32_t)run->step_cnt / 16u, i) % 100u) >= lck &&
                            (ts_hash(cfg->seed + 19u, i) % 100u) < amt));
            int32_t m_h;
            if (st->time == ST_NOTE && (st->n || st->hit)) {
                int32_t vel = step_vel(st) ? (int32_t)step_vel(st) : 96;
                w_h = clamp(vel * max_bh / 127, 6, max_bh);
            } else if (st->time == ST_TIE) {
                w_h = clamp(max_bh / 3, 5, max_bh);
            }
            /* Written step: hollow T_DIM outline */
            cv_frame(x, base_y - w_h, bw, w_h, T_DIM);

            /* Active mutated / ratchet / climb step: solid T_ACCENT / tc fill */
            m_h = w_h;
            if (mut_hit) {
                int32_t delta = ((acc < 0 ? -acc : acc) * 3) + (int32_t)cur_c * 2 +
                                (int32_t)((ratch > 1u ? ratch : sub) - 1u) * 4;
                if (st->time != ST_NOTE && cfg->se_how == TS_SEVO_ORN)
                    m_h = max_bh / 2;
                else
                    m_h = clamp(w_h + (delta ? delta : ((int32_t)amt * max_bh) / 300), 5, max_bh);
            }
            if (st->time == ST_NOTE || mut_hit) {
                int32_t iw = bw > 4 ? bw - 4 : bw;
                int32_t ih = m_h > 3 ? m_h - 2 : 2;
                uint16_t fcol = cur ? T_TEXT : ((ratch > 1u || sub > 1u || cur_c > 0u || mut_hit) ? T_ACCENT : tc);
                cv_rrect(x + (bw > 4 ? 2 : 0), base_y - m_h + 1, iw, ih, 1, fcol, T_SURF);
                if (ratch > 1u || sub > 1u)
                    cv_rect(x + 1, clamp(base_y - m_h - 2, box_y + 2, base_y - 2), bw - 2, 2, T_TEXT);
            }
            if (cur) {
                int32_t top_b = m_h > w_h ? m_h : w_h;
                cv_frame(x - 1, clamp(base_y - top_b - 1, box_y + 1, base_y - 3), bw + 2, top_b + 2, T_TEXT);
            }
        }
        str_cpy(b, "AMT:", sizeof b); fmt_int(b + 4, amt);
        str_cpy(b + str_len(b), "%  LCK:", sizeof b - str_len(b)); fmt_int(b + str_len(b), lck);
        str_cpy(b + str_len(b), "%", sizeof b - str_len(b));
        cv_text_on(10, bot - (hd_y ? 20 : 13), &AF_S, b, T_MID, T_BG);
        str_cpy(b, "LIM:", sizeof b); fmt_int(b + 4, cfg->acc_lim);
        cv_text_r(gw - 10, bot - (hd_y ? 20 : 13), &AF_S, b, tc, T_BG);
        break;
    }

    case GR_TS_FORM: {
        uint32_t flen = cfg->form ? TS_FORM_LEN[cfg->form % TS_FORM_N] : 1u;
        int32_t bw = (gw - 24 - (int32_t)(flen - 1u) * 4) / (int32_t)flen;
        int32_t by = top + (hd_y ? 24 : 16), p_h = hd_y ? 52 : 34;
        cv_text_on(8, top + 1, &AF_S, "TRACK FORM", T_MID, T_BG);
        for (i = 0u; i < flen; i++) {
            uint32_t let = cfg->form ? TS_FORMS[cfg->form % TS_FORM_N][i] : 0u;
            int active = (cfg->form && run->fm_sec == let);
            char lb[2] = {(char)('A' + (let % 4u)), 0};
            uint16_t bg = active ? tc : T_SURF;
            int32_t bx = 12 + (int32_t)i * (bw + 4);
            cv_rrect(bx, by, bw, p_h, 4, bg, T_BG);
            cv_text_in(bx, by + CAP_IN(S, p_h), bw, &AF_S, cfg->form ? lb : "-", active ? T_INK : T_TEXT, bg);
        }
        /* Contrast & Develop dual meters + [CLR] button */
        int32_t my = by + p_h + (hd_y ? 14 : 10), m_h = hd_y ? 22 : 14, m_gap = hd_y ? 28 : 18;
        int32_t clr_w = hd_w ? 60 : 46, clr_h = hd_y ? 50 : 32;
        cv_rrect(12, my, gw - (clr_w + 28), m_h, 2, T_SURF, T_BG);
        cv_rrect(14, my + 2, (gw - (clr_w + 32)) * (int32_t)cfg->contrast / 100, m_h - 4, 1, T_THEME, T_SURF);
        cv_rrect(12, my + m_gap, gw - (clr_w + 28), m_h, 2, T_SURF, T_BG);
        cv_rrect(14, my + m_gap + 2, (gw - (clr_w + 32)) * (int32_t)cfg->develop / 100, m_h - 4, 1, T_ACCENT, T_SURF);
        cv_rrect(gw - clr_w - 10, my, clr_w, clr_h, 3, T_RAISE, T_BG);
        cv_text_in(gw - clr_w - 10, my + CAP_IN(S, clr_h), clr_w, &AF_S, "CLR", T_TEXT, T_RAISE);
        break;
    }

    case GR_TS_TWK1: {
        static const char *const FOL[TS_FOL_N] = {"OFF", "SAME", "CHRD", "CNTR", "BASS", "CANN", "HARM"};
        int32_t qx0 = 8, qx1 = gw / 2 + 2, qw = (gw - 20) / 2;
        int32_t qy0 = top + 2, qh = (bot - qy0 - 4) / 2, qy1 = qy0 + qh + 4;
        int32_t q_top = hd_y ? 26 : 18;
        char b[16];
        /* Q1 (Top-Left): SHIFT +-24 vertical drag slider */
        cv_rrect(qx0, qy0, qw, qh, 4, T_SURF, T_BG);
        cv_text_on(qx0 + 6, qy0 + 4, &AF_S, "SHIFT", T_MID, T_SURF);
        if (cfg->tw_shift > 0) { b[0] = '+'; fmt_int(b + 1, cfg->tw_shift); }
        else fmt_int(b, cfg->tw_shift);
        cv_text_r(qx0 + qw - 6, qy0 + 4, &AF_S, b, cfg->tw_shift ? tc : T_DIM, T_SURF);
        {
            int32_t sy = qy0 + q_top, sh_s = qh - q_top - 6;
            int32_t smid = sy + sh_s / 2;
            int32_t ky = smid - ((int32_t)cfg->tw_shift * (sh_s / 2 > 4 ? sh_s / 2 - 4 : 2)) / 24;
            int32_t sx_c = qx0 + (qw - 44) / 2;
            cv_rrect(sx_c, sy, 44, sh_s, 3, T_BG, T_SURF);
            cv_rect(sx_c + 2, smid, 40, 1, T_RAISE);
            if (ky < smid) cv_rect(sx_c + 10, ky, 24, smid - ky, tc);
            else if (ky > smid) cv_rect(sx_c + 10, smid, 24, ky - smid, tc);
            cv_rrect(sx_c - 2, clamp(ky - 3, sy, sy + sh_s - 6), 48, 6, 2, T_ACCENT, T_SURF);
        }

        /* Q2 (Top-Right): DROP 8-cell tap mask */
        cv_rrect(qx1, qy0, qw, qh, 4, T_SURF, T_BG);
        cv_text_on(qx1 + 6, qy0 + 4, &AF_S, "DROP", T_MID, T_SURF);
        fmt_int(b, cfg->tw_drop);
        str_cpy(b + str_len(b), "%", 2);
        cv_text_r(qx1 + qw - 6, qy0 + 4, &AF_S, b, cfg->tw_drop ? T_ACCENT : T_DIM, T_SURF);
        {
            int32_t cw_d = (qw - 14) / 4, ch_d = (qh - q_top - 8) / 2;
            uint32_t active_n = cfg->tw_drop ? (uint32_t)clamp(((int32_t)cfg->tw_drop * 8 + 99) / 100, 1, 8) : 0u;
            if (ch_d < 6) ch_d = 6;
            for (i = 0u; i < 8u; i++) {
                int32_t bx = qx1 + 5 + (int32_t)(i & 3u) * (cw_d + 1);
                int32_t by = qy0 + q_top + (int32_t)(i >> 2) * (ch_d + 2);
                int on = (i < active_n);
                uint16_t cbg = on ? T_ACCENT : T_BG;
                cv_rrect(bx, by, cw_d - 1, ch_d, 2, cbg, T_SURF);
                if (ch_d >= 16) {
                    char nb[3]; fmt_int(nb, (int32_t)i + 1);
                    cv_text_in(bx, by + CAP_IN(S, ch_d), cw_d - 1, &AF_S, nb, on ? T_INK : T_MID, cbg);
                }
            }
        }

        /* Q3 (Bottom-Left): HUMAN bar */
        cv_rrect(qx0, qy1, qw, qh, 4, T_SURF, T_BG);
        cv_text_on(qx0 + 6, qy1 + 4, &AF_S, "HUMAN", T_MID, T_SURF);
        fmt_int(b, cfg->tw_human);
        str_cpy(b + str_len(b), "%", 2);
        cv_text_r(qx0 + qw - 6, qy1 + 4, &AF_S, b, cfg->tw_human ? T_THEME : T_DIM, T_SURF);
        {
            int32_t hx = qx0 + 8, hw = qw - 16, hy = qy1 + q_top + 4, hh = clamp(qh - q_top - 12, 10, hd_y ? 44 : 26);
            int32_t fill = clamp((hw * (int32_t)cfg->tw_human) / 100, 2, hw);
            cv_rrect(hx, hy, hw, hh, 3, T_BG, T_SURF);
            cv_rrect(hx, hy, fill, hh, 3, cfg->tw_human ? T_THEME : T_DIM, T_BG);
        }

        /* Q4 (Bottom-Right): FOLLOW track boxes toggle */
        cv_rrect(qx1, qy1, qw, qh, 4, T_SURF, T_BG);
        cv_text_on(qx1 + 6, qy1 + 4, &AF_S, "FOL", T_MID, T_SURF);
        cv_text_r(qx1 + qw - 6, qy1 + 4, &AF_S, FOL[cfg->tw_fol % TS_FOL_N], cfg->tw_fol ? tc : T_DIM, T_SURF);
        {
            uint32_t cols_f = (NTRK > 4u) ? 4u : 2u;
            int32_t bw_f = (qw - 10 - (int32_t)(cols_f - 1u) * 3 - 4) / (int32_t)cols_f;
            int32_t bh_f = (qh - q_top - 8) / 2;
            if (bh_f < 8) bh_f = 8;
            for (i = 0u; i < NTRK; i++) {
                int32_t bx = qx1 + 5 + (int32_t)(i % cols_f) * (bw_f + 3);
                int32_t by = qy1 + q_top + (int32_t)(i / cols_f) * (bh_f + 2);
                int sel_t = (cfg->tw_fol && cfg->tw_fol_src == (uint8_t)(i + 1u));
                uint16_t tbg = sel_t ? T_TRK(i) : T_BG;
                b[0] = 'T'; b[1] = (char)('1' + i); b[2] = 0;
                cv_rrect(bx, by, bw_f, bh_f, 2, tbg, T_SURF);
                if (bh_f >= 14)
                    cv_text_in(bx, by + CAP_IN(S, bh_f), bw_f, &AF_S, b, sel_t ? T_INK : T_TRK(i), tbg);
            }
        }
        break;
    }

    case GR_TS_TWK2: {
        static const char *const LOG[TS_LOG_N] = {"OFF", "AND", "OR", "XOR", "NOT"};
        static const char *const BR[TS_BR_N] = {"OFF", "COIN", "TOGG", "LTCH"};
        static const char *const CND[5] = {"ALWYS", "1/2", "1/4", "FILL", "!FILL"};
        uint32_t bsrc = (cfg->tw_logic_src ? cfg->tw_logic_src - 1u : (ti + 1u)) % NTRK;
        int a_on = run->gate_on != 0u, b_on = ts_run[bsrc].gate_on != 0u;
        int32_t qx0 = 8, qx1 = gw / 2 + 2, qw = (gw - 20) / 2;
        int32_t qy0 = top + 2, qh = (bot - qy0 - 4) / 2, qy1 = qy0 + qh + 4;
        int32_t q_top = hd_y ? 26 : 18;
        char b[16];

        /* Q1 (Top-Left): LOGIC truth gate cycle */
        cv_rrect(qx0, qy0, qw, qh, 4, T_SURF, T_BG);
        cv_text_on(qx0 + 6, qy0 + 4, &AF_S, "LOGIC", T_MID, T_SURF);
        cv_text_r(qx0 + qw - 6, qy0 + 4, &AF_S, LOG[cfg->tw_logic % TS_LOG_N], cfg->tw_logic ? T_THEME : T_DIM, T_SURF);
        {
            int32_t gy_g = qy0 + q_top, gh_g = clamp(qh - q_top - 8, 16, hd_y ? 64 : 44);
            int32_t gw_ab = hd_w ? 30 : 20;
            cv_rrect(qx0 + 5, gy_g, gw_ab, gh_g, 3, a_on ? tc : T_BG, T_SURF);
            cv_text_in(qx0 + 5, gy_g + CAP_IN(S, gh_g), gw_ab, &AF_S, "A", a_on ? T_INK : T_DIM, a_on ? tc : T_BG);
            cv_rrect(qx0 + gw_ab + 9, gy_g, qw - (2 * gw_ab + 18), gh_g, 3, cfg->tw_logic ? T_RAISE : T_BG, T_SURF);
            cv_text_in(qx0 + gw_ab + 9, gy_g + CAP_IN(S, gh_g), qw - (2 * gw_ab + 18), &AF_S, LOG[cfg->tw_logic % TS_LOG_N],
                       cfg->tw_logic ? T_ACCENT : T_MID, cfg->tw_logic ? T_RAISE : T_BG);
            cv_rrect(qx0 + qw - gw_ab - 5, gy_g, gw_ab, gh_g, 3, b_on ? T_TRK(bsrc) : T_BG, T_SURF);
            cv_text_in(qx0 + qw - gw_ab - 5, gy_g + CAP_IN(S, gh_g), gw_ab, &AF_S, "B", b_on ? T_INK : T_DIM, b_on ? T_TRK(bsrc) : T_BG);
        }

        /* Q2 (Top-Right): L SRC partner track boxes */
        cv_rrect(qx1, qy0, qw, qh, 4, T_SURF, T_BG);
        cv_text_on(qx1 + 6, qy0 + 4, &AF_S, "L SRC", T_MID, T_SURF);
        if (!cfg->tw_logic_src) str_cpy(b, "OFF", 4);
        else { b[0] = 'T'; fmt_int(b + 1, cfg->tw_logic_src); }
        cv_text_r(qx1 + qw - 6, qy0 + 4, &AF_S, b, cfg->tw_logic_src ? T_TEXT : T_DIM, T_SURF);
        {
            uint32_t cols_l = (NTRK > 4u) ? 4u : 2u;
            int32_t bw_l = (qw - 10 - (int32_t)(cols_l - 1u) * 3 - 4) / (int32_t)cols_l;
            int32_t bh_l = (qh - q_top - 8) / 2;
            if (bh_l < 8) bh_l = 8;
            for (i = 0u; i < NTRK; i++) {
                int32_t bx = qx1 + 5 + (int32_t)(i % cols_l) * (bw_l + 3);
                int32_t by = qy0 + q_top + (int32_t)(i / cols_l) * (bh_l + 2);
                int sel_t = (cfg->tw_logic_src == (uint8_t)(i + 1u));
                uint16_t tbg = sel_t ? T_TRK(i) : T_BG;
                b[0] = 'T'; b[1] = (char)('1' + i); b[2] = 0;
                cv_rrect(bx, by, bw_l, bh_l, 2, tbg, T_SURF);
                if (bh_l >= 14)
                    cv_text_in(bx, by + CAP_IN(S, bh_l), bw_l, &AF_S, b, sel_t ? T_INK : T_TRK(i), tbg);
            }
        }

        /* Q3 (Bottom-Left): BRANCH quick tap */
        cv_rrect(qx0, qy1, qw, qh, 4, T_SURF, T_BG);
        cv_text_on(qx0 + 6, qy1 + 4, &AF_S, "BRANCH", T_MID, T_SURF);
        cv_text_r(qx0 + qw - 6, qy1 + 4, &AF_S, BR[cfg->tw_branch % TS_BR_N], cfg->tw_branch ? T_ACCENT : T_DIM, T_SURF);
        {
            int32_t bh_b = clamp(qh - q_top - (qh >= 100 ? 28 : 14), 16, hd_y ? 64 : 36);
            uint16_t bbg = cfg->tw_branch ? T_ACCENT : T_BG;
            cv_rrect(qx0 + 8, qy1 + q_top, qw - 16, bh_b, 3, bbg, T_SURF);
            cv_text_in(qx0 + 8, qy1 + q_top + CAP_IN(S, bh_b), qw - 16, &AF_S, BR[cfg->tw_branch % TS_BR_N],
                       cfg->tw_branch ? T_INK : T_TEXT, bbg);
            if (qh >= 74) {
                str_cpy(b, "CNT:", 5); fmt_int(b + 4, (int32_t)(run->br_cnt[0] % 999u));
                cv_text_on(qx0 + 8, qy1 + qh - (hd_y ? 22 : 14), &AF_S, b, T_MID, T_SURF);
            }
        }

        /* Q4 (Bottom-Right): COND quick tap */
        cv_rrect(qx1, qy1, qw, qh, 4, T_SURF, T_BG);
        cv_text_on(qx1 + 6, qy1 + 4, &AF_S, "COND", T_MID, T_SURF);
        cv_text_r(qx1 + qw - 6, qy1 + 4, &AF_S, CND[ts_cfg.tw_cond[ti] % 5u], ts_cfg.tw_cond[ti] ? T_THEME : T_DIM, T_SURF);
        {
            uint32_t cd_i = ts_cfg.tw_cond[ti] % 5u;
            int32_t bh_c = clamp(qh - q_top - (qh >= 100 ? 28 : 14), 16, hd_y ? 64 : 36);
            uint16_t cbg = cd_i ? T_THEME : T_BG;
            cv_rrect(qx1 + 8, qy1 + q_top, qw - 16, bh_c, 3, cbg, T_SURF);
            cv_text_in(qx1 + 8, qy1 + q_top + CAP_IN(S, bh_c), qw - 16, &AF_S, CND[cd_i], cd_i ? T_INK : T_TEXT, cbg);
            if (qh >= 74) {
                int32_t dx_step = (qw - 32) / 4;
                for (i = 0u; i < 5u; i++) {
                    int32_t dx = qx1 + 16 + (int32_t)i * dx_step;
                    ts_cv_disc(dx, qy1 + qh - (hd_y ? 12 : 9), i == cd_i ? 4 : 2, i == cd_i ? T_ACCENT : T_DIM, T_SURF);
                }
            }
        }
        break;
    }

    case GR_TS_LEN: {
        int32_t cw = (gw - 24) / 16;
        cv_text_on(10, top + 2, &AF_S, "16-STEP NOTE GATE DURATION", T_MID, T_BG);
        for (i = 0u; i < 16u; i++) {
            uint32_t d = ts_nl_dur_32nds(ti, i, (uint8_t)(60u + i), run->live_held);
            int32_t max_h = bot - top - (hd_y ? 40 : 32);
            int32_t bh = clamp((int32_t)d * max_h / 32, 3, max_h);
            int cur = ((run->step_idx & 15u) == i);
            int32_t x = 12 + (int32_t)i * cw;
            cv_rrect(x, bot - 8 - bh, cw - 2, bh, 2, cur ? T_TEXT : tc, T_BG);
        }
        break;
    }

    case GR_TS_TIMING: {
        int32_t cw = (gw - 24) / 16, y0 = top + (hd_y ? 30 : 22), h0 = bot - y0 - (hd_y ? 16 : 12);
        int32_t sp_w = hd_w ? 66 : 52, sp_h = hd_y ? 22 : 14;
        cv_text_on(10, top + (hd_y ? 4 : 2), &AF_S, ts_ui_sublayer ? "RATCHET + SPLIT MODE" : "SUBDIVISION / RATCHET", T_MID, T_BG);
        for (i = 0u; i < 16u; i++) {
            uint32_t sub = ts_sub_at(ti, i), j;
            int32_t x = 12 + (int32_t)i * cw;
            int cur = ((run->step_idx & 15u) == i);
            for (j = 0u; j < sub && j < 8u; j++) {
                int32_t ry = y0 + (int32_t)j * (h0 / 8);
                cv_rect(x + 1, ry, cw - 3, (h0 / 8) - 2, cur ? T_TEXT : (j == 0u ? tc : T_ACCENT));
            }
        }
        cv_rrect(gw - sp_w - 10, top + 1, sp_w, sp_h, 2, ts_ui_sublayer ? T_THEME : T_SURF, T_BG);
        cv_text_in(gw - sp_w - 10, top + 1 + CAP_IN(S, sp_h), sp_w, &AF_S, "SPLIT", ts_ui_sublayer ? T_INK : T_MID, ts_ui_sublayer ? T_THEME : T_SURF);
        break;
    }

    case GR_TS_ENERGY: {
        int32_t px = 10, pw = gw - 20, py = top + (hd_y ? 24 : 16), ph = (bot - py) * 3 / 5;
        int32_t mid_e = py + ph / 2;
        char b[24];
        str_cpy(b, "TIDE ARC:", sizeof b);
        fmt_int(b + 9, ts_cfg.lf.en_arc);
        str_cpy(b + str_len(b), "%", sizeof b - str_len(b));
        cv_text_on(10, top + 1, &AF_S, b, T_MID, T_BG);
        str_cpy(b, "RST:", sizeof b);
        fmt_int(b + 4, ts_cfg.lf.en_rests);
        str_cpy(b + str_len(b), "%", sizeof b - str_len(b));
        cv_text_r(gw - 10, top + 1, &AF_S, b, ts_rt.energy_rest ? T_ACCENT : T_MID, T_BG);

        cv_rrect(px, py, pw, ph, 4, T_SURF, T_BG);
        cv_line(px + 2, mid_e, px + pw - 3, mid_e, T_RAISE);
        /* Target curve & live cursor */
        int32_t tgt_y = py + ph / 2 - ((int32_t)ts_cfg.lf.en_level * (ph / 2 - 6)) / 100;
        cv_line(px + 2, tgt_y, px + pw - 3, tgt_y, ux_mix(T_SURF, T_ACCENT, 70));
        int32_t prev_y = mid_e;
        for (i = 0u; i < 24u; i++) {
            int32_t x = px + 4 + (int32_t)i * (pw - 8) / 23;
            float phs = 6.2831853f * (float)i / 23.0f + (float)(ts_rt.energy_ph & 255u) * 0.025f;
            int32_t amp = (int32_t)(fm_sinf(phs) * (float)(ph / 2 - 8) * (float)ts_cfg.lf.en_arc / 100.0f);
            int32_t yy = clamp(tgt_y - amp, py + 4, py + ph - 4);
            if (i > 0u) cv_line_t(px + 4 + (int32_t)(i - 1u) * (pw - 8) / 23, prev_y, x, yy, T_THEME, 2);
            prev_y = yy;
        }
        {
            int32_t ey = clamp(py + ph / 2 - ((int32_t)ts_rt.energy_q15 * (ph / 2 - 6)) / 32767, py + 4, py + ph - 4);
            ts_cv_disc(px + pw - 10, ey, 3, T_ACCENT, T_SURF);
        }
        /* Track sensitivity depth bars (touchable in ts_ui_touch) */
        int32_t by = py + ph + 8, bh = bot - by - 4;
        uint32_t cols_e = (NTRK > 4u) ? 4u : (uint32_t)NTRK;
        uint32_t rows_e = (NTRK + cols_e - 1u) / cols_e;
        int32_t bw = pw / (int32_t)cols_e;
        int32_t rh = rows_e > 1u ? (bh - 4) / (int32_t)rows_e : bh;
        for (i = 0u; i < NTRK; i++) {
            uint8_t dep = (ts_cfg.en_depth_set & (1u << i)) ? ts_cfg.lf.en_depth[i] : 100u;
            int32_t x = px + (int32_t)(i % cols_e) * bw;
            int32_t y_bar = by + (int32_t)(i / cols_e) * (rh + 2);
            cv_rrect(x + 2, y_bar, bw - 4, rh, 2, T_SURF, T_BG);
            if (rh >= 22) {
                b[0] = 'T'; b[1] = (char)('1' + i); b[2] = 0;
                cv_text_in(x + 2, y_bar + 2, bw - 4, &AF_S, b, T_TRK(i), T_SURF);
                cv_rrect(x + 5, y_bar + rh - 9, bw - 10, 6, 1, T_BG, T_SURF);
                cv_rrect(x + 5, y_bar + rh - 9, clamp((bw - 10) * (int32_t)dep / 100, 2, bw - 10), 6, 1, T_TRK(i), T_BG);
            } else {
                cv_rrect(x + 4, y_bar + 2, clamp((bw - 8) * (int32_t)dep / 100, 2, bw - 8), rh - 4, 1, T_TRK(i), T_SURF);
            }
        }
        break;
    }

    case GR_TS_CORDS: ts_draw_cords(gw, gh, ti); break;
    case GR_TS_MATRIX: ts_draw_matrix(gw, gh); break;
    case GR_TS_ORG: ts_draw_org(gw, gh, ti); break;

    case GR_FM6_DX7: {
        int32_t r, k, cw = (gw - 24) / 8, ch = (bot - top - 16) / 4;
        for (r = 0; r < 4; r++) {
            for (k = 0; k < 8; k++) {
                uint32_t slot = (uint32_t)(r * 8 + k);
                int has = (ts_dx7_used & (1u << slot)) != 0u;
                int sel = (ts_dx7_sel[ti] == (uint8_t)(slot + 1u));
                int32_t bx = 12 + k * cw, by = top + 8 + r * ch;
                uint16_t bg = sel ? T_THEME : (has ? T_RAISE : T_SURF);
                char nb[6];
                cv_rrect(bx + 2, by + 2, cw - 4, ch - 4, 3, bg, T_BG);
                nb[0] = 'U'; fmt_int(nb + 1, (int32_t)slot + 1);
                cv_text_in(bx + 2, by + CAP_IN(S, ch), cw - 4, &AF_S, nb, sel ? T_INK : (has ? T_TEXT : T_DIM), bg);
            }
        }
        break;
    }

    case GR_GEN_EDIT: {
        ul_gen_unified_ensure_defaults();
        uint32_t tab = ul_gen_trk[ti].edit_tab % 3u;
        cv_rrect(8, top + 2, gw - 16, hd_y ? 26 : 18, 3, T_SURF, T_BG);
        cv_text_on(14, top + 2 + CAP_IN(S, hd_y ? 26 : 18), &AF_S,
                   tab == 0u ? "FL-CODE" : tab == 1u ? "FL-GRID" : "FL-TABLE", T_THEME, T_SURF);
        cv_text_r(gw - 14, top + 2 + CAP_IN(S, hd_y ? 26 : 18), &AF_S,
                  N_SGEN[ul_gen_trk[ti].engine % SGEN_N], tc, T_SURF);
        if (tab == 0u) {
            cv_rrect(8, top + 34, gw - 16, hd_y ? 48 : 30, 3, T_BG, T_SURF);
            cv_text_fit(14, top + (hd_y ? 48 : 42), &AF_S, ul_gen_expr[ti], T_TEXT, T_BG, gw - 28);
            cv_text_on(14, top + (hd_y ? 96 : 74), &AF_S,
                       ul_gedit_last[ti].summary[0] ? ul_gedit_last[ti].summary : "READY (K4:COMPILE)",
                       ul_gedit_last[ti].ok ? T_ACCENT : T_MID, T_BG);
        } else if (tab == 1u) {
            int32_t r, k, cw = (gw - 24) / 4, ch = (bot - top - 44) / 4;
            for (r = 0; r < 4; r++) for (k = 0; k < 4; k++) {
                int32_t bx = 12 + k * cw, by = top + 36 + r * ch;
                char nb[4];
                fmt_int(nb, (int32_t)ul_gen_quad[ti][r][k]);
                cv_rrect(bx + 2, by + 2, cw - 4, ch - 4, 3, T_SURF, T_BG);
                cv_text_in(bx + 2, by + CAP_IN(S, ch), cw - 4, &AF_S, nb, tc, T_SURF);
            }
        } else {
            int32_t k, cw = (gw - 24) / 6, ch = (bot - top - 48) / 2;
            for (k = 0; k < 12; k++) {
                int32_t bx = 12 + (k % 6) * cw, by = top + 38 + (k / 6) * ch;
                char nb[4];
                fmt_int(nb, (int32_t)ul_gen_row12[ti][k]);
                cv_rrect(bx + 2, by + 2, cw - 4, ch - 4, 3, T_SURF, T_BG);
                cv_text_in(bx + 2, by + CAP_IN(S, ch), cw - 4, &AF_S, nb, T_TEXT, T_SURF);
            }
        }
        break;
    }

    case GR_TS_SCL: {
        uint32_t ms = cfg->micro_scl;
        uint32_t cnt = 12u, off_start = 0u, n_bars;
        int32_t period_c100 = 120000;
        const int32_t *ptbl = 0;
        const char *scl_nm = "12-TET";
        char b[28];

        if (ms >= 1u && ms <= TS_MICRO_COUNT) {
            const ts_micro_scale_t *s = &TS_MICRO_SCALE[ms - 1u];
            cnt = s->count ? s->count : 12u;
            ptbl = s->pitch;
            period_c100 = s->pitch[cnt];
            scl_nm = TS_MICRO_NAMES[ms - 1u];
        } else if (ms == TS_MICRO_COUNT + 1u) {
            cnt = 12u;
            scl_nm = "USER 12T";
        } else if (ms >= TS_MICRO_COUNT + 2u) {
            uint32_t sslot = ms - (TS_MICRO_COUNT + 2u);
            if (sslot < ul_scala_count() && ul_scala_bank[sslot].valid && ul_scala_bank[sslot].count) {
                cnt = ul_scala_bank[sslot].count;
                ptbl = ul_scala_bank[sslot].pitch;
                period_c100 = ul_scala_bank[sslot].pitch[cnt];
                scl_nm = ul_scala_bank[sslot].name;
            }
        }
        n_bars = cnt > 12u ? 12u : cnt;
        if (cnt > 12u && ms == TS_MICRO_COUNT + 1u) off_start = 0u;
        else if (cnt > 12u) off_start = (ts_ui_usr_deg % cnt);

        /* Top Scale Banner */
        int32_t ban_h = hd_y ? 24 : 16;
        cv_rrect(8, top, gw - 16, ban_h, 3, T_SURF, T_BG);
        cv_text_fit(12, top + CAP_IN(S, ban_h), &AF_S, scl_nm, tc, T_SURF, hd_w ? 220 : 118);
        fmt_int(b, (int32_t)cnt);
        str_cpy(b + str_len(b), "D ", 3);
        fmt_int(b + str_len(b), period_c100 / 100);
        str_cpy(b + str_len(b), "c", 2);
        cv_text_r(gw - 12, top + CAP_IN(S, ban_h), &AF_S, b, T_MID, T_SURF);

        /* Real Cents Deviation Bars (-50c..+50c from 12-TET) */
        int32_t bar_y = top + ban_h + 6, bar_h = hd_y ? 120 : ((gh >= 190) ? 74 : (bot - bar_y - 4));
        int32_t base_y = bar_y + bar_h / 2;
        int32_t cw = (gw - 24) / (int32_t)n_bars;
        cv_rrect(8, bar_y, gw - 16, bar_h, 3, T_SURF, T_BG);
        cv_line(12, base_y, gw - 12, base_y, T_RAISE);
        for (i = 0u; i < n_bars; i++) {
            uint32_t deg = (off_start + i) % cnt;
            int32_t c100 = ptbl ? ptbl[deg] : ((int32_t)deg * 10000 + (ms == TS_MICRO_COUNT + 1u ? (int32_t)ts_cfg.user_scale_c10[deg] * 10 : 0));
            int32_t nearest12 = ((c100 + 5000) / 10000) * 10000;
            int32_t dev_c = (ms == TS_MICRO_COUNT + 1u) ? (ts_cfg.user_scale_c10[deg] / 10) : ((c100 - nearest12) / 100);
            int32_t bh = clamp(dev_c * (bar_h / 2 - 6) / 50, -(bar_h / 2 - 6), bar_h / 2 - 6);
            int sel = (ms == TS_MICRO_COUNT + 1u && deg == (ts_ui_usr_deg % 12u));
            int hit = (run->last_note && (((uint32_t)run->last_note % cnt) == deg));
            int32_t bx = 12 + (int32_t)i * cw;
            uint16_t col = sel ? T_TEXT : hit ? T_ACCENT : tc;
            cv_rrect(bx + 1, bh >= 0 ? base_y - bh : base_y, cw - 3, bh ? (bh > 0 ? bh : -bh) : 3, 1, col, T_SURF);
        }

        /* Degree Cents Table (2 columns x 4 rows when full height) */
        if (gh >= 190) {
            int32_t ty0 = bar_y + bar_h + (hd_y ? 10 : 6);
            int32_t r_pitch = hd_y ? 30 : 22, r_h = hd_y ? 25 : 18;
            uint32_t show_n = cnt < 8u ? cnt : 8u;
            for (i = 0u; i < show_n; i++) {
                uint32_t deg = (off_start + i) % cnt;
                int32_t col_i = (int32_t)(i >> 2), row_i = (int32_t)(i & 3u);
                int32_t rx = 8 + col_i * ((gw - 12) / 2);
                int32_t ry = ty0 + row_i * r_pitch;
                int32_t rw = (gw - 20) / 2;
                int32_t c100 = ptbl ? ptbl[deg] : ((int32_t)deg * 10000 + (ms == TS_MICRO_COUNT + 1u ? (int32_t)ts_cfg.user_scale_c10[deg] * 10 : 0));
                int sel = (ms == TS_MICRO_COUNT + 1u && deg == (ts_ui_usr_deg % 12u));
                uint16_t rbg = sel ? T_RAISE : T_SURF;
                if (ry + r_h > bot) break;
                cv_rrect(rx, ry, rw, r_h, 2, rbg, T_BG);
                b[0] = 'D';
                fmt_int(b + 1, (int32_t)deg + 1);
                cv_text_on(rx + 6, ry + CAP_IN(S, r_h), &AF_S, b, sel ? T_ACCENT : T_MID, rbg);
                fmt_int(b, c100 / 100);
                str_cpy(b + str_len(b), "c", 2);
                cv_text_r(rx + rw - 6, ry + CAP_IN(S, r_h), &AF_S, b, sel ? T_TEXT : tc, rbg);
            }
        }
        break;
    }

    case GR_TS_KEY: {
        static const char *const KL[4] = {"OWN", "LOCK TRK1", "CIRCLE 5TH", "REL M/m"};
        uint32_t rows = (NTRK > 4u) ? 2u : 1u;
        int32_t cw = (gw - 24) / 4;
        int32_t y0 = top + (hd_y ? 26 : 18);
        int32_t rh = (bot - y0 - (rows > 1u ? 10 : 16)) / (int32_t)rows;
        cv_text_on(10, top + 2, &AF_S, KL[ts_cfg.key_link & 3u], T_THEME, T_BG);
        for (i = 0u; i < NTRK; i++) {
            int32_t x = 12 + (int32_t)(i & 3u) * cw;
            int32_t y = y0 + (int32_t)(i >> 2) * (rh + 4);
            uint32_t rt = (uint32_t)clamp(trk[i].p[P_ROOT], 0, 11);
            int cur = (i == ti);
            int32_t card_h = (rows > 1u) ? (rh - 2) : (bot - y - 16);
            cv_rrect(x + 2, y, cw - 4, card_h, 4, cur ? T_TRK(i) : T_SURF, T_BG);
            cv_text_in(x + 2, y + (hd_y ? 16 : 8), cw - 4, &AF_S, N_NOTE[rt], cur ? T_INK : T_TEXT, cur ? T_TRK(i) : T_SURF);
            cv_text_in(x + 2, y + (hd_y ? 42 : 24), cw - 4, &AF_S, N_SCALE[clamp(trk[i].p[P_SCALE], 0, (int32_t)TP[P_SCALE].max)],
                       cur ? T_INK : T_DIM, cur ? T_TRK(i) : T_SURF);
        }
        break;
    }

    case GR_TS_PIECE: {
        int32_t px = 10, pw = gw - 20, py = top + 12, ph = bot - py - 10;
        cv_rrect(px, py, pw, ph, 4, T_SURF, T_BG);
        int32_t peak_y = py + ph - 6 - ((int32_t)ts_cfg.lf.pl_peak * (ph - 12)) / 100;
        cv_line(px + 2, peak_y, px + pw - 3, peak_y, T_RAISE);
        int32_t prev_y = py + ph - 8;
        for (i = 0u; i <= 24u; i++) {
            uint32_t xq = i * 65535u / 24u;
            int32_t e = ts_pl_shape_eval(xq);
            int32_t x = px + 6 + (int32_t)i * (pw - 12) / 24;
            int32_t y = py + ph - 8 - ((e * (ph - 16)) >> 15);
            if (i > 0u) cv_line_t(px + 6 + (int32_t)(i - 1u) * (pw - 12) / 24, prev_y, x, y, T_THEME, 2);
            prev_y = y;
        }
        uint32_t cur_xq = ts_pl_x_q16();
        int32_t cx = px + 6 + (int32_t)((cur_xq * (uint32_t)(pw - 12)) >> 16);
        cv_line(cx, py + 2, cx, py + ph - 3, T_TEXT);
        if (ts_cfg.lf.pl_shape == TS_PL_USER) {
            for (i = 0u; i < 8u; i++) {
                int32_t ptx = px + 12 + (int32_t)i * (pw - 24) / 7;
                int32_t pty = py + ph - 8 - ((int32_t)ts_cfg.lf.pl_user[i] * (ph - 16)) / 100;
                ts_cv_disc(ptx, pty, i == ts_ui_piece_pt ? 5 : 3, i == ts_ui_piece_pt ? T_TEXT : T_ACCENT, T_SURF);
            }
        }
        break;
    }

    case GR_TS_CHAIN: {
        uint32_t f = ts_cfg.lf.ch_form % TS_FORM_N;
        uint32_t flen = f ? TS_FORM_LEN[f] : 1u;
        int32_t bw = (gw - 24 - (int32_t)(flen - 1u) * 4) / (int32_t)flen;
        int32_t bh_c = hd_y ? 72 : 44, by_c = top + (hd_y ? 20 : 14);
        for (i = 0u; i < flen; i++) {
            uint32_t let = f ? TS_FORMS[f][i] : 0u;
            int cur = (f && (ts_rt.ch_sec % flen) == i);
            int sel = ((ts_ui_chain_pos % flen) == i);
            int32_t bx = 12 + (int32_t)i * (bw + 4);
            uint16_t bg = cur ? T_THEME : T_SURF;
            char lb[6] = {(char)('A' + (let % 4u)), 0};
            cv_rrect(bx, by_c, bw, bh_c, 4, bg, T_BG);
            if (sel) cv_frame(bx - 1, by_c - 1, bw + 2, bh_c + 2, T_TEXT);
            cv_text_in(bx, by_c + (hd_y ? 14 : 10), bw, &AF_S, f ? lb : "OFF", cur ? T_INK : T_TEXT, bg);
            char rp[4] = {'x', (char)('0' + ts_ch_rep_get(i)), 0};
            cv_text_in(bx, by_c + (hd_y ? 42 : 26), bw, &AF_S, rp, cur ? T_INK : T_MID, bg);
        }
        cv_text_in(8, bot - (hd_y ? 24 : 18), gw - 16, &AF_S, "TAP BLOCK TO EDIT REPx", T_DIM, T_BG);
        break;
    }

    case GR_TS_LONG: {
        int32_t lh = (bot - top - 8) / (int32_t)NTRK;
        int32_t bx0 = hd_w ? 52 : 38;
        static const char *const RNM[TS_ROLE_N] = {"AUT", "BAS", "RHY", "HRM", "MEL", "ANC"};
        for (i = 0u; i < NTRK; i++) {
            int32_t ly = top + 2 + (int32_t)i * lh;
            int32_t fw = (gw - bx0 - 14) * (int32_t)clamp(ts_rt.ent_fade_q12[i], 0, 4096) / 4096;
            cv_text_on(8, ly + CAP_IN(S, lh), &AF_S, RNM[ts_guess_role(i) % TS_ROLE_N], T_TRK(i), T_BG);
            cv_rrect(bx0, ly + 3, gw - (bx0 + 8), lh - 7, 2, T_SURF, T_BG);
            cv_rrect(bx0 + 2, ly + 5, fw, lh - 11, 2, ts_rt.ent_mute[i] ? T_DIM : T_TRK(i), T_SURF);
        }
        break;
    }

    case GR_TS_MAKE: {
        int32_t bt_h = hd_y ? 28 : 20, bt_y = bot - (bt_h + 2);
        int32_t cw = (gw - 24) / 3, ch = (bt_y - top - 10) / 5;
        uint32_t sel = ts_cfg.lf.gen_style % 15u;
        for (i = 0u; i < 15u; i++) {
            int32_t bx = 12 + (int32_t)(i % 3u) * cw, by = top + 2 + (int32_t)(i / 3u) * ch;
            int on = (i == sel);
            uint16_t bg = on ? T_THEME : T_SURF;
            cv_rrect(bx + 1, by + 1, cw - 3, ch - 3, 2, bg, T_BG);
            cv_text_in(bx + 2, by + 1 + CAP_IN(S, ch - 3), cw - 5, &AF_S, TS_GEN_STYLE_NAMES[i], on ? T_INK : T_TEXT, bg);
        }
        cv_rrect(12, bt_y, (gw - 28) / 2, bt_h, 3, T_THEME, T_BG);
        cv_text_in(12, bt_y + CAP_IN(S, bt_h), (gw - 28) / 2, &AF_S, "CREATE", T_INK, T_THEME);
        cv_rrect(16 + (gw - 28) / 2, bt_y, (gw - 28) / 2, bt_h, 3, ts_gen_bak.valid ? T_ACCENT : T_SURF, T_BG);
        cv_text_in(16 + (gw - 28) / 2, bt_y + CAP_IN(S, bt_h), (gw - 28) / 2, &AF_S, "SWAP", ts_gen_bak.valid ? T_INK : T_DIM, ts_gen_bak.valid ? T_ACCENT : T_SURF);
        break;
    }

    case GR_TS_LAND: ts_draw_land(gw, gh, ti); break;

    case GR_TS_PERF: {
        int32_t fw = (gw - 30) / 4, ftop = top + 8, fh = bot - ftop - 16, mid_y = ftop + fh / 2;
        for (i = 0u; i < 4u; i++) {
            int32_t fx = 12 + (int32_t)i * (fw + 2);
            int8_t v = ts_cfg.perf_macro[i];
            int32_t ky = mid_y - ((int32_t)v * (fh / 2 - 8)) / 100;
            uint16_t col = i == 0u ? T_THEME : i == 1u ? T_ACCENT : T_TRK(i);
            cv_rrect(fx, ftop, fw - 2, fh, 4, T_SURF, T_BG);
            cv_line(fx + 2, mid_y, fx + fw - 4, mid_y, T_RAISE);
            if (v >= 0) cv_rect(fx + 4, ky, fw - 10, mid_y - ky, col);
            else        cv_rect(fx + 4, mid_y, fw - 10, ky - mid_y, col);
            cv_rrect(fx + 2, ky - 4, fw - 6, 8, 2, T_TEXT, T_SURF);
        }
        break;
    }

    default:
        break;
    }
    (void)c;
}

/* ----------------------------- EXPORTED HOOKS -------------------------------- */
static void ts_ui_draw_any(uint32_t g, uint32_t c)
{
    ts_ui_graph(g, c);
}

static void ts_ui_knob_any(uint32_t g, uint32_t c, int32_t s)
{
    ts_ui_knob(g, c, s);
}

static int ts_ui_key_any(uint32_t g, uint32_t btn)
{
    uint32_t ti = song.sel % NTRK;
    if (!ts_ui_page(g)) return 0;

    if (g == GR_TS_TIMING || g == GR_TS_GEN || g == GR_TS_SEVO) {
        if (btn == B_OCTUP || btn == B_OCTDN) {
            ts_ui_sublayer ^= 1u;
            ui.force = 1;
            return 1;
        }
    }
    if (g == GR_TS_FORM) {
        if (btn == B_OCTUP) {
            ts_ui_sublayer ^= 1u;
            ui.force = 1;
            return 1;
        }
        if (btn == B_OCTDN) {
            ts_form_clear(ti);
            ui_message("FORM CLEARED");
            ui.force = 1;
            return 1;
        }
    }
    if (g == GR_TS_CHAIN) {
        if (btn == B_OCTUP || btn == B_OCTDN) {
            int32_t d = (btn == B_OCTUP) ? 1 : -1;
            ts_ui_chain_pos = (uint8_t)((ts_ui_chain_pos + 4 + d) & 3);
            ui.force = 1;
            return 1;
        }
    }
    if (g == GR_TS_MATRIX && (btn == B_OCTUP || btn == B_OCTDN)) {
        uint32_t midx = TS_CORD_LIVE;
        uint32_t cnt = ts_mx_cell(ts_ui_mx_from, ts_ui_mx_to, ts_ui_mx_k, &midx);
        if (cnt && midx < TS_CORD_LIVE) {
            if (btn == B_OCTDN) ts_ui_mx_k = (uint8_t)((ts_ui_mx_k + 1u) % cnt);
            else ts_ui_cord_sel = (uint8_t)midx;
            ui.force = 1;
            return 1;
        }
    }
    if (g == GR_TS_GEN2) {
        if (btn == B_OCTUP) {
            uint32_t w = ts_print_to_steps(ti, ts_ui_print_bars);
            char msg[16];
            fmt_int(msg, (int32_t)w);
            str_cpy(msg + str_len(msg), " STEPS", 7);
            ui_say("COMMIT: ", msg);
            ui.force = 1;
            return 1;
        }
        if (btn == B_OCTDN && ts_undo_commit(ti)) {
            ui_say("COMMIT: ", "UNDONE");
            ui.force = 1;
            return 1;
        }
    }
    if (g == GR_TS_MAKE) {
        if (btn == B_OCTUP) { ts_generate_piece(); ui_message("GENERATED PIECE"); ui.force = 1; return 1; }
        if (btn == B_OCTDN && ts_gen_bak.valid) { ts_generate_swap(); ui_message("SWAPPED PIECE"); ui.force = 1; return 1; }
    }
    return 0;
}

enum { TS_TOUCH_DOWN = 0, TS_TOUCH_MOVE = 1, TS_TOUCH_UP = 2 };

static int ts_ui_touch(uint32_t g, uint32_t kind, int32_t x, int32_t y)
{
    uint32_t ti = song.sel % NTRK;
    int32_t gx0 = (int32_t)(ul_lay.graph_x ? ul_lay.graph_x : 0);
    int32_t gy0 = (int32_t)(ul_lay.graph_y ? ul_lay.graph_y : Y_GRAPH);
    int32_t gw = (int32_t)(ul_view_wide() ? ul_half_w() : (ul_lay.graph_w ? ul_lay.graph_w : 240u));
    int32_t gh = (int32_t)(ul_lay.graph_h ? ul_lay.graph_h : graph_h());
    int32_t hd_y = (gh >= 280), hd_w = (gw >= 340);
    int32_t rx = x - gx0, ry = y - gy0;
    int32_t top = ts_top(gh), bot = gh - 6;

    if (!ts_ui_page(g) || rx < 0 || rx >= gw) return 0;
    if (kind == TS_TOUCH_UP) {
        ui.force = 1;
        return 1;
    }

    if (g == GR_TS_GEN && ts_cfg.trk[ti].mode == TS_ENG_ATLAS) {
        int32_t bx, by, bs;
        ts_atlas_geom(gw, gh, &bx, &by, &bs);
        if (rx >= bx && rx <= bx + bs && ry >= by && ry <= by + bs) {
            ts_cfg.trk[ti].grd_x = (uint8_t)clamp((rx - bx) * 255 / (bs > 1 ? bs : 1), 0, 255);
            ts_cfg.trk[ti].grd_y = (uint8_t)clamp((ry - by) * 255 / (bs > 1 ? bs : 1), 0, 255);
            ui.force = 1;
            return 1;
        }
    }

    if (g == GR_TS_GEN && ts_cfg.trk[ti].mode == TS_ENG_CONSTEL) {
        int32_t sy = top + 2, bh_c = bot - top - 4;
        if (ry >= sy && ry <= sy + bh_c) {
            ts_cfg.trk[ti].cs_auto = 0u;
            ts_cfg.trk[ti].cs_y = (uint8_t)clamp((ry - sy) * 14 / (bh_c > 1 ? bh_c : 1), 0, 14);
            ui.force = 1;
            return 1;
        }
    }

    if (g == GR_TS_FORM && kind == TS_TOUCH_DOWN) {
        int32_t by = top + (hd_y ? 24 : 16), p_h = hd_y ? 52 : 34;
        int32_t my = by + p_h + (hd_y ? 14 : 10);
        int32_t clr_w = hd_w ? 60 : 46, clr_h = hd_y ? 50 : 32;
        if (rx >= gw - clr_w - 12 && ry >= my && ry <= my + clr_h + 2) {
            ts_form_clear(ti);
            ui_message("FORM CLEARED");
            ui.force = 1;
            return 1;
        }
    }

    if (g == GR_TS_TIMING && kind == TS_TOUCH_DOWN) {
        int32_t sp_w = hd_w ? 66 : 52, sp_h = hd_y ? 22 : 14;
        if (rx >= gw - sp_w - 12 && ry <= top + sp_h + 4) {
            ts_ui_sublayer ^= 1u;
            ui.force = 1;
            return 1;
        }
    }

    if (g == GR_TS_ENERGY) {
        int32_t py = top + (hd_y ? 24 : 16), ph = (bot - py) * 3 / 5;
        if (ry >= py && ry <= py + ph) {
            ts_cfg.lf.en_arc = (uint8_t)clamp((py + ph - ry) * 100 / (ph > 1 ? ph : 1), 0, 100);
            ui.force = 1;
            return 1;
        }
        int32_t by = py + ph + 8;
        if (ry >= by && ry <= bot) {
            int32_t px = 10, pw = gw - 20, bw = pw / 4;
            uint32_t col = (uint32_t)clamp((rx - px) / (bw > 1 ? bw : 1), 0, 3);
            int32_t local_x = rx - px - (int32_t)col * bw;
            ts_cfg.lf.en_depth[col] = (uint8_t)clamp(local_x * 100 / (bw > 4 ? bw - 4 : 1), 0, 100);
            ts_cfg.en_depth_set |= (uint8_t)(1u << col);
            ui.force = 1;
            return 1;
        }
    }

    if (g == GR_TS_SEVO && kind == TS_TOUCH_DOWN) {
        int32_t box_y = top + (hd_y ? 24 : 16), box_h = bot - box_y - (hd_y ? 26 : 16);
        int32_t cw = (gw - 24) / 16;
        if (ry >= box_y && ry <= box_y + box_h && rx >= 12 && rx < 12 + cw * 16) {
            uint32_t col = (uint32_t)clamp((rx - 12) / (cw > 0 ? cw : 1), 0, 15);
            int8_t cur_a = ts_step_acc[ti][col];
            ts_step_acc[ti][col] = (cur_a == 0) ? 1 : (cur_a == 1) ? 2 : (cur_a == 2) ? -1 : 0;
            ui.force = 1;
            return 1;
        }
    }

    if (g == GR_TS_TWK1) {
        ts_trk_cfg_t *tc = &ts_cfg.trk[ti];
        int32_t qx0 = 8, qx1 = gw / 2 + 2, qw = (gw - 20) / 2;
        int32_t qy0 = top + 2, qh = (bot - qy0 - 4) / 2, qy1 = qy0 + qh + 4;
        int32_t q_top = hd_y ? 26 : 18;
        if (rx >= qx0 && rx < qx0 + qw && ry >= qy0 && ry < qy0 + qh) {
            /* Q1: SHIFT +-24 vertical drag slider */
            int32_t sy = qy0 + q_top, sh_s = qh - q_top - 6, smid = sy + sh_s / 2;
            int32_t half = sh_s / 2 > 4 ? sh_s / 2 - 4 : 2;
            tc->tw_shift = (int8_t)clamp(((smid - ry) * 24) / half, -24, 24);
            ui.force = 1;
            return 1;
        }
        if (kind == TS_TOUCH_DOWN && rx >= qx1 && rx < qx1 + qw && ry >= qy0 && ry < qy0 + qh) {
            /* Q2: DROP 8-cell tap mask */
            int32_t cw_d = (qw - 14) / 4, ch_d = (qh - q_top - 8) / 2;
            if (ch_d < 6) ch_d = 6;
            if (ry >= qy0 + q_top && rx >= qx1 + 5) {
                uint32_t col = (uint32_t)clamp((rx - (qx1 + 5)) / (cw_d + 1 > 0 ? cw_d + 1 : 1), 0, 3);
                uint32_t row = (uint32_t)clamp((ry - (qy0 + q_top)) / (ch_d + 2 > 0 ? ch_d + 2 : 1), 0, 1);
                uint32_t idx = row * 4u + col;
                uint8_t target = (uint8_t)(((idx + 1u) * 100u + 4u) / 8u);
                if (idx == 0u && tc->tw_drop > 0u && tc->tw_drop <= 15u) tc->tw_drop = 0u;
                else tc->tw_drop = target;
            } else {
                tc->tw_drop = tc->tw_drop ? 0u : 50u;
            }
            ui.force = 1;
            return 1;
        }
        if (rx >= qx0 && rx < qx0 + qw && ry >= qy1 && ry < qy1 + qh) {
            /* Q3: HUMAN horizontal bar drag */
            tc->tw_human = (uint8_t)clamp((rx - (qx0 + 8)) * 100 / (qw > 16 ? qw - 16 : 1), 0, 100);
            ui.force = 1;
            return 1;
        }
        if (kind == TS_TOUCH_DOWN && rx >= qx1 && rx < qx1 + qw && ry >= qy1 && ry < qy1 + qh) {
            /* Q4: FOLLOW track boxes toggle */
            if (ry < qy1 + q_top - 1) {
                tc->tw_fol = (uint8_t)((tc->tw_fol + 1u) % TS_FOL_N);
                if (tc->tw_fol && !tc->tw_fol_src) tc->tw_fol_src = 1u;
            } else {
                int32_t bw_f = (qw - 14) / 2, bh_f = (qh - q_top - 8) / 2;
                if (bh_f < 8) bh_f = 8;
                uint32_t col = (uint32_t)clamp((rx - (qx1 + 5)) / (bw_f + 4 > 0 ? bw_f + 4 : 1), 0, 1);
                uint32_t row = (uint32_t)clamp((ry - (qy1 + q_top)) / (bh_f + 2 > 0 ? bh_f + 2 : 1), 0, 1);
                uint8_t trk_sel = (uint8_t)(row * 2u + col + 1u);
                if (tc->tw_fol && tc->tw_fol_src == trk_sel) {
                    tc->tw_fol = (uint8_t)((tc->tw_fol + 1u) % TS_FOL_N);
                } else {
                    tc->tw_fol_src = trk_sel;
                    if (!tc->tw_fol) tc->tw_fol = TS_FOL_SAME;
                }
            }
            ui.force = 1;
            return 1;
        }
    }

    if (g == GR_TS_TWK2 && kind == TS_TOUCH_DOWN) {
        ts_trk_cfg_t *tc = &ts_cfg.trk[ti];
        int32_t qx0 = 8, qx1 = gw / 2 + 2, qw = (gw - 20) / 2;
        int32_t qy0 = top + 2, qh = (bot - qy0 - 4) / 2, qy1 = qy0 + qh + 4;
        int32_t q_top = hd_y ? 26 : 18;
        if (rx >= qx0 && rx < qx0 + qw && ry >= qy0 && ry < qy0 + qh) {
            /* Q1: LOGIC truth gate cycle */
            tc->tw_logic = (uint8_t)((tc->tw_logic + 1u) % TS_LOG_N);
            if (tc->tw_logic && !tc->tw_logic_src)
                tc->tw_logic_src = (uint8_t)(((ti + 1u) % NTRK) + 1u);
            ui.force = 1;
            return 1;
        }
        if (rx >= qx1 && rx < qx1 + qw && ry >= qy0 && ry < qy0 + qh) {
            /* Q2: L SRC track box toggle */
            if (ry >= qy0 + q_top) {
                int32_t bw_l = (qw - 14) / 2, bh_l = (qh - q_top - 8) / 2;
                if (bh_l < 8) bh_l = 8;
                uint32_t col = (uint32_t)clamp((rx - (qx1 + 5)) / (bw_l + 4 > 0 ? bw_l + 4 : 1), 0, 1);
                uint32_t row = (uint32_t)clamp((ry - (qy0 + q_top)) / (bh_l + 2 > 0 ? bh_l + 2 : 1), 0, 1);
                uint8_t trk_sel = (uint8_t)(row * 2u + col + 1u);
                tc->tw_logic_src = (tc->tw_logic_src == trk_sel) ? 0u : trk_sel;
            } else {
                tc->tw_logic_src = (uint8_t)((tc->tw_logic_src + 1u) % (NTRK + 1u));
            }
            ui.force = 1;
            return 1;
        }
        if (rx >= qx0 && rx < qx0 + qw && ry >= qy1 && ry < qy1 + qh) {
            /* Q3: BRANCH quick tap */
            tc->tw_branch = (uint8_t)((tc->tw_branch + 1u) % TS_BR_N);
            if (tc->tw_branch && !tc->tw_branch_dst)
                tc->tw_branch_dst = (uint8_t)(((ti + 1u) % NTRK) + 1u);
            ui.force = 1;
            return 1;
        }
        if (rx >= qx1 && rx < qx1 + qw && ry >= qy1 && ry < qy1 + qh) {
            /* Q4: COND quick tap */
            ts_cfg.tw_cond[ti] = (uint8_t)((ts_cfg.tw_cond[ti] + 1u) % 5u);
            ui.force = 1;
            return 1;
        }
    }

    if (g == GR_TS_MATRIX && kind == TS_TOUCH_DOWN) {
        int32_t m_bot = gh - (hd_y ? 32 : 24);
        int32_t hdr_r = hd_y ? 22 : 16;
        int32_t ml = hd_w ? 38 : 28, mr = gw - 10, cw = (mr - ml) / (int32_t)NTRK, ch = (m_bot - top - hdr_r) / (int32_t)NTRK;
        int32_t eb_w = hd_w ? 94 : 66;
        if (ry >= gh - (hd_y ? 30 : 22) && rx >= gw - eb_w - 10) {
            uint32_t midx = TS_CORD_LIVE;
            uint32_t cnt = ts_mx_cell(ts_ui_mx_from, ts_ui_mx_to, ts_ui_mx_k, &midx);
            if (cnt && midx < TS_CORD_LIVE) {
                uint32_t pi;
                ts_ui_cord_sel = (uint8_t)midx;
                ts_rt.sc_cord = (uint8_t)midx;
                for (pi = 0u; pi < NPAGES; pi++) {
                    if (PAGES[pi].graph == GR_TS_CORDS) {
                        ui.page = (uint8_t)pi;
                        ui.fam_last[PAGES[pi].fam] = ui.page;
                        ui.home = 0;
                        page_entered();
                        break;
                    }
                }
                ui.force = 1;
                return 1;
            }
        }
        if (rx >= ml && ry >= top + hdr_r && ry < m_bot) {
            uint8_t nf = (uint8_t)clamp((ry - (top + hdr_r)) / (ch > 1 ? ch : 1), 0, (int32_t)NTRK - 1);
            uint8_t nt = (uint8_t)clamp((rx - ml) / (cw > 1 ? cw : 1), 0, (int32_t)NTRK - 1);
            uint32_t midx = TS_CORD_LIVE, cnt;
            if (nf == ts_ui_mx_from && nt == ts_ui_mx_to) {
                cnt = ts_mx_cell(nf, nt, 0u, 0);
                if (cnt > 1u) ts_ui_mx_k = (uint8_t)((ts_ui_mx_k + 1u) % cnt);
            } else {
                ts_ui_mx_from = nf;
                ts_ui_mx_to = nt;
                ts_ui_mx_k = 0u;
            }
            cnt = ts_mx_cell(ts_ui_mx_from, ts_ui_mx_to, ts_ui_mx_k, &midx);
            if (cnt && midx < TS_CORD_LIVE) {
                ts_ui_cord_sel = (uint8_t)midx;
                ts_rt.sc_cord = (uint8_t)midx;
            }
            ui.force = 1;
            return 1;
        }
    }

    if (g == GR_TS_CORDS && kind == TS_TOUCH_DOWN) {
        int32_t strip_h = hd_y ? 26 : 20, pill_h = hd_y ? 32 : 24, scp_w = hd_w ? 68 : 50;
        int32_t sc_h = bot - top - (pill_h + 10), py = top + sc_h + 4, sc_w = gw - 16, pw = sc_w / 16;
        if (ry >= top && ry <= top + strip_h && rx >= gw - scp_w - 10) {
            ts_ui_cord_scope ^= 1u;
            ui.force = 1;
            return 1;
        }
        if (ry > top + strip_h + 2 && ry < py && rx >= 8 && rx < gw - 8) {
            ts_ui_cord_scope ^= 1u;
            ui.force = 1;
            return 1;
        }
        if (ry >= py && rx >= 8 && rx < gw - 8) {
            ts_ui_cord_sel = (uint8_t)clamp((rx - 8) / (pw > 1 ? pw : 1), 0, 15);
            ts_rt.sc_cord = ts_ui_cord_sel;
            ui.force = 1;
            return 1;
        }
    }

    if (g == GR_TS_CHAIN && kind == TS_TOUCH_DOWN) {
        uint32_t flen = ts_cfg.lf.ch_form ? TS_FORM_LEN[ts_cfg.lf.ch_form % TS_FORM_N] : 1u;
        int32_t bw = (gw - 24 - (int32_t)(flen - 1u) * 4) / (int32_t)flen;
        int32_t by_c = top + (hd_y ? 20 : 14), bh_c = hd_y ? 72 : 44;
        if (rx >= 12 && ry >= by_c - 2 && ry <= by_c + bh_c + 4) {
            ts_ui_chain_pos = (uint8_t)clamp((rx - 12) / (bw + 4 > 1 ? bw + 4 : 1), 0, (int32_t)flen - 1);
            ui.force = 1;
            return 1;
        }
    }

    if (g == GR_TS_PIECE) {
        int32_t px = 10, pw = gw - 20, py = top + 12, ph = bot - py - 10;
        if (ts_cfg.lf.pl_shape == TS_PL_USER && rx >= px && rx <= px + pw && ry >= py && ry <= py + ph) {
            if (kind == TS_TOUCH_DOWN)
                ts_ui_piece_pt = (uint8_t)clamp((rx - px) * 8 / (pw > 1 ? pw : 1), 0, 7);
            ts_cfg.lf.pl_user[ts_ui_piece_pt & 7u] = (uint8_t)clamp((py + ph - ry) * 100 / (ph > 1 ? ph : 1), 0, 100);
            ui.force = 1;
            return 1;
        }
    }

    if (g == GR_TS_GEN2 && kind == TS_TOUCH_DOWN) {
        int32_t ban_h = hd_y ? 32 : 26, pill_w = hd_w ? 72 : 52;
        int32_t bt_h = hd_y ? 28 : 18, bt_y = bot - (bt_h + 4), bw = (gw - 28) / 2;
        if (ry >= top && ry <= top + ban_h + 4 && rx >= gw - pill_w - 18) {
            ts_ui_sublayer ^= 1u;
            ui.force = 1;
            return 1;
        }
        if (ry >= bt_y - 2 && ry <= bot) {
            if (rx >= 10 && rx < 10 + bw) {
                uint32_t w = ts_print_to_steps(ti, ts_ui_print_bars);
                char msg[16];
                fmt_int(msg, (int32_t)w);
                str_cpy(msg + str_len(msg), " STEPS", 7);
                ui_say("COMMIT: ", msg);
                ui.force = 1;
                return 1;
            }
            if (rx >= 18 + bw && rx <= gw - 10 && ts_undo_commit(ti)) {
                ui_say("COMMIT: ", "UNDONE");
                ui.force = 1;
                return 1;
            }
        }
    }

    if (g == GR_TS_MAKE && kind == TS_TOUCH_DOWN) {
        int32_t bt_h = hd_y ? 28 : 20, bt_y = bot - (bt_h + 2);
        int32_t cw = (gw - 24) / 3, ch = (bt_y - top - 10) / 5;
        if (ry >= top && ry < bt_y - 2 && rx >= 12 && rx < gw - 12) {
            uint32_t col = (uint32_t)clamp((rx - 12) / (cw > 1 ? cw : 1), 0, 2);
            uint32_t row = (uint32_t)clamp((ry - top) / (ch > 1 ? ch : 1), 0, 4);
            ts_cfg.lf.gen_style = (uint8_t)(row * 3u + col);
            ui.force = 1;
            return 1;
        }
        if (ry >= bt_y - 2 && ry <= bot) {
            if (rx < gw / 2) { ts_generate_piece(); ui_message("GENERATED"); }
            else if (ts_gen_bak.valid) { ts_generate_swap(); ui_message("SWAPPED"); }
            ui.force = 1;
            return 1;
        }
    }

    if (g == GR_TS_KEY && kind == TS_TOUCH_DOWN) {
        if (ry >= top && ry < top + (hd_y ? 24 : 16)) {
            ts_cfg.key_link = (uint8_t)((ts_cfg.key_link + 1u) & 3u);
            ts_key_link_sync(ti);
            ui.force = 1;
            return 1;
        }
        if (ry >= top + (hd_y ? 26 : 18) && ry < bot - 16 && rx >= 12 && rx < gw - 12) {
            uint32_t rows = (NTRK > 4u) ? 2u : 1u;
            int32_t y0 = top + (hd_y ? 26 : 18);
            int32_t rh = (bot - y0 - (rows > 1u ? 10 : 16)) / (int32_t)rows;
            int32_t cw = (gw - 24) / 4;
            uint32_t col = (uint32_t)clamp((rx - 12) / (cw > 1 ? cw : 1), 0, 3);
            uint32_t row = (rows > 1u) ? (uint32_t)clamp((ry - y0) / (rh + 4 > 1 ? rh + 4 : 1), 0, 1) : 0u;
            uint32_t target = (row * 4u + col) % NTRK;
            if (!chain_busy()) track_select(target);
            ui.force = 1;
            return 1;
        }
    }

    if (g == GR_TS_PERF) {
        int32_t fw = (gw - 30) / 4, ftop = top + 8, fh = bot - ftop - 16, mid_y = ftop + fh / 2;
        if (ry >= ftop && ry <= ftop + fh && rx >= 10 && rx <= gw - 10) {
            uint32_t col = (uint32_t)clamp((rx - 12) / (fw + 2 > 1 ? fw + 2 : 1), 0, 3);
            int32_t val = clamp((mid_y - ry) * 100 / (fh / 2 > 4 ? fh / 2 - 4 : 1), -100, 100);
            ts_cfg.perf_macro[col] = (int8_t)val;
            ui.force = 1;
            return 1;
        }
    }

    return 0;
}

#endif /* UNLEASHED_TS_UI_C */
