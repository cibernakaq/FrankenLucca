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
#include "ts_ui_cards.c"
/* ----------------------------- VISUALIZERS (480x360) ------------------------- */
#include "ts_ui_draw.c"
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
