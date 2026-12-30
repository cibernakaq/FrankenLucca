/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 Kerem Kilic (Ellic Studio)
 * Felucca Unleashed panel integration: 4-page deep editor for all 56 native P5 REV4 parameters. */
/* P5 REV4 deep-edit pages (FAM_EDIT, visible only when TSEL->eng_req == ENGI_P5):
 *   P5 OSC (GR_P5OSC): KNOB 1 section (OSC A / OSC B / MIX / WAV A / WAV B / B OPT), KNOB 2..4 values
 *   P5 FLT (GR_P5FLT): KNOB 1 section (MAIN / CHAR / OPT), KNOB 2..4 values
 *   P5 ENV (GR_P5ENV): KNOB 1 section (FLT AD / FLT SR / AMP AD / AMP SR), KNOB 2..4 values
 *   P5 MOD (GR_P5MOD): KNOB 1 section (PM SRC / PM DST / LFO / LFO WV / WHL 1 / WHL 2 / UNISON / PERF)
 * Follows ui_fm6op.c conventions (edit_undo_take, draw_column, accel). */

static const char *const P5U_FLT_N[] = {"SSI", "CURTIS"};
static const char *const P5U_KEY_N[] = {"OFF", "HALF", "FULL"};
static const char *const P5U_PRIO_N[] = {"LOW", "LOW R", "LAST", "LST R"};

typedef struct {
    uint8_t off;                 /* P5S_* byte offset in p5s_patch_t.raw[] */
    const char *label;           /* <= 6 chars for LCD card header */
    uint8_t kind;                /* 0: 0..127 int, 1: OFF/ON, 2: SSI/CURTIS, 3: KEY, 4: PRIO, 5: 1..5, 6: 0..7, 7: bend 1..12, 8: semi */
} p5u_field_t;

enum { P5K_INT, P5K_BOOL, P5K_FLT, P5K_KEY, P5K_PRIO, P5K_UCNT, P5K_UDTN, P5K_BEND, P5K_SEMI };

typedef struct {
    const char *sec;
    p5u_field_t f[3];
} p5u_row_t;

static const p5u_row_t P5U_OSC[] = {
    {"OSC A", {{P5S_FREQ_A, "FRQ A", P5K_SEMI}, {P5S_PW_A, "PW A", P5K_INT},  {P5S_SYNC, "SYNC", P5K_BOOL}}},
    {"OSC B", {{P5S_FREQ_B, "FRQ B", P5K_SEMI}, {P5S_FINE_B, "FINE B", P5K_INT}, {P5S_PW_B, "PW B", P5K_INT}}},
    {"MIX",   {{P5S_LEVEL_A, "OSC A", P5K_INT}, {P5S_LEVEL_B, "OSC B", P5K_INT}, {P5S_NOISE, "NOISE", P5K_INT}}},
    {"WAV A", {{P5S_SAW_A, "SAW A", P5K_BOOL},  {P5S_PULSE_A, "PUL A", P5K_BOOL}, {P5S_GLIDE, "GLIDE", P5K_INT}}},
    {"WAV B", {{P5S_SAW_B, "SAW B", P5K_BOOL},  {P5S_TRI_B, "TRI B", P5K_BOOL},   {P5S_PULSE_B, "PUL B", P5K_BOOL}}},
    {"B OPT", {{P5S_LOW_B, "LOW B", P5K_BOOL},  {P5S_KEY_B, "KEY B", P5K_BOOL},   {P5S_GLIDE, "GLIDE", P5K_INT}}},
};

static const p5u_row_t P5U_FLT[] = {
    {"MAIN", {{P5S_FILTER_REV, "MODEL", P5K_FLT}, {P5S_CUTOFF, "CUTOF", P5K_INT},    {P5S_RESONANCE, "RES", P5K_INT}}},
    {"CHAR", {{P5S_ENV_FILTER, "ENV A", P5K_INT}, {P5S_KEY_FILTER, "KEY", P5K_KEY},  {P5S_VINTAGE, "VINTG", P5K_INT}}},
    {"OPT",  {{P5S_VEL_FILTER, "VEL F", P5K_BOOL}, {P5S_PRESS_FILTER, "AT F", P5K_BOOL}, {P5S_RELEASE_ON, "REL", P5K_BOOL}}},
};

static const p5u_row_t P5U_ENV[] = {
    {"FLT AD", {{P5S_ATTACK_FILTER, "F ATK", P5K_INT}, {P5S_DECAY_FILTER, "F DEC", P5K_INT},   {P5S_ENV_FILTER, "F AMT", P5K_INT}}},
    {"FLT SR", {{P5S_SUSTAIN_FILTER, "F SUS", P5K_INT}, {P5S_RELEASE_FILTER, "F REL", P5K_INT}, {P5S_VEL_FILTER, "VEL F", P5K_BOOL}}},
    {"AMP AD", {{P5S_ATTACK_AMP, "A ATK", P5K_INT},    {P5S_DECAY_AMP, "A DEC", P5K_INT},      {P5S_VEL_AMP, "VEL A", P5K_BOOL}}},
    {"AMP SR", {{P5S_SUSTAIN_AMP, "A SUS", P5K_INT},   {P5S_RELEASE_AMP, "A REL", P5K_INT},    {P5S_RELEASE_ON, "REL", P5K_BOOL}}},
};

static const p5u_row_t P5U_MOD[] = {
    {"PM SRC", {{P5S_POLY_ENV, "PM ENV", P5K_INT},     {P5S_POLY_B, "PM B", P5K_INT},          {P5S_VINTAGE, "VINTG", P5K_INT}}},
    {"PM DST", {{P5S_POLY_FREQ, "P FRQ", P5K_BOOL},    {P5S_POLY_PW, "P PW", P5K_BOOL},        {P5S_POLY_FILTER, "P FLT", P5K_BOOL}}},
    {"LFO",    {{P5S_LFO_RATE, "RATE", P5K_INT},       {P5S_LFO_INITIAL, "INIT", P5K_INT},     {P5S_WHEEL_MIX, "N MIX", P5K_INT}}},
    {"LFO WV", {{P5S_LFO_SAW, "L SAW", P5K_BOOL},      {P5S_LFO_TRI, "L TRI", P5K_BOOL},       {P5S_LFO_PULSE, "L SQR", P5K_BOOL}}},
    {"WHL 1",  {{P5S_WHEEL_FREQ_A, "W FA", P5K_BOOL},  {P5S_WHEEL_FREQ_B, "W FB", P5K_BOOL},   {P5S_WHEEL_FILTER, "W FLT", P5K_BOOL}}},
    {"WHL 2",  {{P5S_WHEEL_PW_A, "W PWA", P5K_BOOL},   {P5S_WHEEL_PW_B, "W PWB", P5K_BOOL},    {P5S_PRESS_LFO, "AT LF", P5K_BOOL}}},
    {"UNISON", {{P5S_UNISON, "UNISN", P5K_BOOL},       {P5S_UNISON_COUNT, "VOICS", P5K_UCNT},  {P5S_UNISON_DETUNE, "DETUN", P5K_UDTN}}},
    {"PERF",   {{P5S_BEND, "BEND", P5K_BEND},          {P5S_RETRIGGER, "PRIO", P5K_PRIO},      {P5S_GLIDE, "GLIDE", P5K_INT}}},
};

static uint8_t p5u_sec[4];       /* per P5 deep-edit page: currently selected sub-section */

static int p5u_page(uint32_t g) { return g >= GR_P5OSC && g <= GR_P5MOD; }
static int p5u_ok(void) { return TSEL->eng_req % NENGINES == ENGI_P5; }

static const p5u_row_t *p5u_rows(uint32_t g, uint32_t *nrow)
{
    switch (g) {
    case GR_P5OSC: *nrow = NELEM(P5U_OSC); return P5U_OSC;
    case GR_P5FLT: *nrow = NELEM(P5U_FLT); return P5U_FLT;
    case GR_P5ENV: *nrow = NELEM(P5U_ENV); return P5U_ENV;
    default:       *nrow = NELEM(P5U_MOD); return P5U_MOD;
    }
}

static int32_t p5u_max(uint32_t kind)
{
    switch (kind) {
    case P5K_BOOL: case P5K_FLT: return 1;
    case P5K_KEY:  return 2;
    case P5K_PRIO: return 3;
    case P5K_UCNT: return 5;
    case P5K_UDTN: return 7;
    case P5K_BEND: return 11;
    case P5K_SEMI: return 48;    /* -12..+36 semitones (raw 0..96 in steps of 2) */
    default:       return 127;
    }
}

static int32_t p5u_min(uint32_t kind) { return kind == P5K_UCNT ? 1 : 0; }

static void p5u_write_byte(uint32_t tr, uint32_t off, uint8_t val)
{
    track_t *t = &trk[tr % NTRK];
    p5s_patch_t *p = p5s_patch_of(t);
    if (off >= P5S_RAW_MAX || p->raw[off] == val)
        return;
    edit_undo_take(t, 0x2000u | off, UNDO_SOUND);
    fm1_irq_off();
    p->raw[off] = val;
    p5s_invalidate(tr);
    if (off == P5S_CUTOFF || off == P5S_RESONANCE || off == P5S_FREQ_A || off == P5S_FREQ_B ||
        off == P5S_KEY_B || off == P5S_PW_A || off == P5S_PW_B || off == P5S_LEVEL_A ||
        off == P5S_LEVEL_B || off == P5S_ATTACK_AMP || off == P5S_DECAY_AMP ||
        off == P5S_SUSTAIN_AMP || off == P5S_RELEASE_AMP)
        p5s_sync_e_from_patch(t);
    if (off == P5S_UNISON || off == P5S_UNISON_DETUNE || off == P5S_RETRIGGER)
        p5s_track_accept(t);
    fm1_irq_on();
    motion_undo_done(t);
}

static void p5u_knob(uint32_t slot, int32_t steps)
{
    uint32_t g = cur_page()->graph, pi = g - GR_P5OSC, nrow, tr = song.sel % NTRK;
    const p5u_row_t *rows = p5u_rows(g, &nrow);
    const p5u_field_t *f;
    p5s_patch_t *p;
    int32_t mn, mx, v;
    if (!p5u_ok() || !steps)
        return;
    if (slot == 0u) {
        p5u_sec[pi] = (uint8_t)clamp((int32_t)p5u_sec[pi] + (steps > 0 ? 1 : -1), 0, (int32_t)nrow - 1);
        return;
    }
    f = &rows[p5u_sec[pi] % nrow].f[(slot - 1u) % 3u];
    p = p5s_patch_of(TSEL);
    mn = p5u_min(f->kind);
    mx = p5u_max(f->kind);
    if (f->kind == P5K_SEMI && (f->off == P5S_FREQ_A || p->raw[P5S_KEY_B])) {
        v = clamp((int32_t)(p->raw[f->off] / 2u) + accel(EN_K1 + slot, steps, mx), mn, mx);
        p5u_write_byte(tr, f->off, (uint8_t)(v * 2));
        return;
    }
    if (f->kind == P5K_SEMI)
        mx = 127;
    v = clamp((int32_t)p->raw[f->off] + accel(EN_K1 + slot, steps, mx > 7 ? mx - mn : 0), mn, mx);
    p5u_write_byte(tr, f->off, (uint8_t)v);
}

static int p5u_card(uint32_t slot, const char **label, char *val, const char **unit, int32_t *ratio, uint32_t *icon)
{
    uint32_t g = cur_page()->graph, pi = g - GR_P5OSC, nrow;
    const p5u_row_t *rows = p5u_rows(g, &nrow);
    uint32_t sec = p5u_sec[pi] % nrow;
    const p5u_field_t *f;
    const p5s_patch_t *p = p5s_patch_of(TSEL);
    int32_t v, mn, mx;
    *unit = "";
    *icon = ICON_NONE;
    if (slot == 0u) {
        *label = "SEC";
        str_cpy(val, rows[sec].sec, 7);
        *ratio = nrow > 1u ? (int32_t)sec * 1000 / (int32_t)(nrow - 1u) : 0;
        fmt_named = 1;
        return 1;
    }
    f = &rows[sec].f[(slot - 1u) % 3u];
    *label = f->label;
    v = (int32_t)p->raw[f->off];
    mn = p5u_min(f->kind);
    mx = p5u_max(f->kind);
    fmt_named = 0;
    switch (f->kind) {
    case P5K_BOOL:
        str_cpy(val, N_ONOFF[v ? 1 : 0], 7);
        *ratio = -1;
        fmt_named = 1;
        return v != 0;
    case P5K_FLT:
        str_cpy(val, P5U_FLT_N[v ? 1 : 0], 7);
        *ratio = -1;
        fmt_named = 1;
        return 1;
    case P5K_KEY:
        str_cpy(val, P5U_KEY_N[clamp(v, 0, 2)], 7);
        *ratio = -1;
        fmt_named = 1;
        return v != 0;
    case P5K_PRIO:
        str_cpy(val, P5U_PRIO_N[clamp(v, 0, 3)], 7);
        *ratio = -1;
        fmt_named = 1;
        return 1;
    case P5K_BEND:
        fmt_int(val, clamp(v, 0, 11) + 1);
        *unit = "st";
        *ratio = clamp(v, 0, 11) * 1000 / 11;
        return 1;
    case P5K_SEMI:
        if (f->off == P5S_FREQ_A || p->raw[P5S_KEY_B]) {
            int32_t st = clamp(v, 0, 96) / 2 - 12;
            fmt_int(val, st);
            if (st > 0) {
                char t[8];
                fmt_int(t, st);
                val[0] = '+';
                str_cpy(val + 1, t, 6);
            }
            *unit = "st";
            *ratio = (st + 12) * 1000 / 48;
            return 1;
        }
        fmt_int(val, clamp(v, 0, 127));
        *ratio = clamp(v, 0, 127) * 1000 / 127;
        return 1;
    default:
        v = clamp(v, mn, mx);
        fmt_int(val, v);
        *ratio = mx > mn ? (v - mn) * 1000 / (mx - mn) : 0;
        return v > 0 || f->kind == P5K_UCNT;
    }
}

/* --------------------- Bespoke Prophet Signal-Flow & Live Telemetry ------- */
static float p5u_absf(float x) { return x < 0.0f ? -x : x; }

/* Extract unified Prophet snapshot for P5 REV4, P600, or PROPHET. */
typedef struct {
    const char *model_tag;
    const char *flt_tag;
    int curtis;
    int sync_on;
    int low_b;
    int saw_a, pul_a;
    int saw_b, tri_b, pul_b;
    int32_t pw_a, pw_b;
    int32_t lvl_a, lvl_b, noise, sub_lvl;
    int32_t cut, res, env_amt;
    int32_t f_atk, f_dec, f_sus, f_rel;
    int32_t a_atk, a_dec, a_sus, a_rel;
    int32_t pm_env, pm_b;
    int pm_freq, pm_pw, pm_flt;
    int unison;
    int32_t vintage;
    char patch_nm[24];
} p5u_snap_t;

static void p5u_snapshot(const track_t *t, p5u_snap_t *out)
{
    uint32_t eng = t->eng_req % NENGINES;
    memset(out, 0, sizeof *out);
    if (eng == ENGI_P5) {
        const p5s_patch_t *p = p5s_patch_of(t);
        const uint8_t *r = p->raw;
        p5s_patch_name(out->patch_nm, p);
        out->model_tag = "P5 REV4";
        out->curtis = r[P5S_FILTER_REV] != 0u;
        out->flt_tag = out->curtis ? "CEM3320" : "SSM2040";
        out->sync_on = r[P5S_SYNC] != 0u;
        out->low_b = r[P5S_LOW_B] != 0u;
        out->saw_a = r[P5S_SAW_A] != 0u;
        out->pul_a = r[P5S_PULSE_A] != 0u;
        out->saw_b = r[P5S_SAW_B] != 0u;
        out->tri_b = r[P5S_TRI_B] != 0u;
        out->pul_b = r[P5S_PULSE_B] != 0u;
        out->pw_a = clamp((int32_t)r[P5S_PW_A] + t->p[P_E4], 0, 127);
        out->pw_b = clamp((int32_t)r[P5S_PW_B] + t->p[P_E5], 0, 127);
        out->lvl_a = clamp((int32_t)r[P5S_LEVEL_A] + t->p[P_E6], 0, 127);
        out->lvl_b = clamp((int32_t)r[P5S_LEVEL_B] + t->p[P_E7], 0, 127);
        out->noise = r[P5S_NOISE];
        out->cut = clamp((int32_t)r[P5S_CUTOFF] + t->p[P_E0], 0, 127);
        out->res = clamp((int32_t)r[P5S_RESONANCE] + t->p[P_E1], 0, 127);
        out->env_amt = r[P5S_ENV_FILTER];
        out->f_atk = r[P5S_ATTACK_FILTER];
        out->f_dec = r[P5S_DECAY_FILTER];
        out->f_sus = r[P5S_SUSTAIN_FILTER];
        out->f_rel = r[P5S_RELEASE_ON] ? r[P5S_RELEASE_FILTER] : 16;
        out->a_atk = r[P5S_ATTACK_AMP];
        out->a_dec = r[P5S_DECAY_AMP];
        out->a_sus = r[P5S_SUSTAIN_AMP];
        out->a_rel = r[P5S_RELEASE_ON] ? r[P5S_RELEASE_AMP] : 16;
        out->pm_env = r[P5S_POLY_ENV];
        out->pm_b = r[P5S_POLY_B];
        out->pm_freq = r[P5S_POLY_FREQ] != 0u;
        out->pm_pw = r[P5S_POLY_PW] != 0u;
        out->pm_flt = r[P5S_POLY_FILTER] != 0u;
        out->unison = r[P5S_UNISON] != 0u;
        out->vintage = r[P5S_VINTAGE];
    } else if (eng == ENGI_P600) {
        int32_t mix = clamp(t->p[P_E6], -64, 63);
        int32_t dst = clamp(t->p[P_FM3_SUS], 0, 3);
        str_cpy(out->patch_nm, "PROPHET-600", sizeof out->patch_nm);
        out->model_tag = "P600";
        out->curtis = 1;
        out->flt_tag = "CEM3372";
        out->sync_on = t->p[P_FM2_REL] != 0;
        out->saw_a = 1; out->pul_a = 1;
        out->saw_b = 1; out->tri_b = 1; out->pul_b = 1;
        out->pw_a = clamp(t->p[P_FM2_ATK], 0, 127);
        out->pw_b = clamp(t->p[P_FM2_DEC], 0, 127);
        out->lvl_a = clamp(64 - mix, 0, 127);
        out->lvl_b = clamp(64 + mix, 0, 127);
        out->sub_lvl = clamp(127 - t->p[P_FM4_SUS], 0, 127);
        out->cut = clamp(t->p[P_E4], 0, 127);
        out->res = clamp(t->p[P_E5], 0, 127);
        out->env_amt = clamp(t->p[P_E7], 0, 127);
        out->f_atk = clamp(t->p[P_FM1_ATK], 0, 127);
        out->f_dec = clamp(t->p[P_FM1_DEC], 0, 127);
        out->f_sus = clamp(t->p[P_FM1_SUS], 0, 127);
        out->f_rel = clamp(t->p[P_FM1_REL], 0, 127);
        out->a_atk = clamp(t->p[P_ATK], 0, 127);
        out->a_dec = clamp(t->p[P_DEC], 0, 127);
        out->a_sus = clamp(t->p[P_SUS], 0, 127);
        out->a_rel = clamp(t->p[P_REL], 0, 127);
        out->pm_env = clamp(t->p[P_FM3_ATK], 0, 127);
        out->pm_b = clamp(t->p[P_FM3_DEC], 0, 127);
        out->pm_freq = (dst == 1 || dst == 3);
        out->pm_flt = (dst == 2 || dst == 3);
        out->unison = t->p[P_VOICE] == V_UNISON;
        out->vintage = clamp(t->p[P_FM4_ATK], 0, 127);
    } else {
        int32_t mix = clamp(t->p[P_E3], -64, 63);
        int32_t pm = clamp(t->p[P_E6], -64, 63);
        str_cpy(out->patch_nm, "PROPHET VA", sizeof out->patch_nm);
        out->model_tag = "PROPHET";
        out->curtis = 0;
        out->flt_tag = "4P LAD";
        out->saw_a = t->p[P_E0] <= 2; out->pul_a = t->p[P_E0] >= 1;
        out->saw_b = t->p[P_E1] <= 3; out->tri_b = t->p[P_E1] == 2 || t->p[P_E1] == 5;
        out->pul_b = t->p[P_E1] >= 3;
        out->pw_a = out->pw_b = clamp(t->p[P_E7], 0, 127);
        out->lvl_a = clamp(64 - mix, 0, 127);
        out->lvl_b = clamp(64 + mix, 0, 127);
        out->cut = clamp(t->p[P_E4], 0, 127);
        out->res = clamp(t->p[P_E5], 0, 127);
        out->env_amt = clamp(t->p[P_ED_FLT] + 64, 0, 127);
        out->f_atk = out->a_atk = clamp(t->p[P_ATK], 0, 127);
        out->f_dec = out->a_dec = clamp(t->p[P_DEC], 0, 127);
        out->f_sus = out->a_sus = clamp(t->p[P_SUS], 0, 127);
        out->f_rel = out->a_rel = clamp(t->p[P_REL], 0, 127);
        out->pm_b = pm < 0 ? -pm * 2 : pm * 2;
        out->pm_freq = pm != 0;
        out->pm_flt = pm < 0;
        out->unison = t->p[P_VOICE] == V_UNISON;
    }
}

static int32_t p5u_pane_w(void)
{
#ifdef UL_VIEW_H
    return (cv_w > 0u) ? (int32_t)cv_w : (ul_is_hd() ? (int32_t)ul_half_w() : 240);
#else
    return 240;
#endif
}

static void p5u_draw_filter_curve(int32_t x, int32_t y, int32_t w, int32_t h,
                                  const p5u_snap_t *s, uint16_t col, uint16_t bg)
{
    int32_t hd_f = (AF_S.h >= 18);
    int32_t top_off = hd_f ? 24 : 15;
    int32_t gx0 = x + 4, gw = w - 8, gy0 = y + top_off, gh = h - top_off - 4;
    int32_t bot = gy0 + gh, i, px = gx0, py = bot;
    float fc_pos = 0.08f + (float)s->cut * (0.84f / 127.0f);
    float env_pos = clamp((int32_t)((fc_pos + (float)s->env_amt * (0.48f / 127.0f)) * 1000.0f), 80, 960) * 0.001f;
    float r = (float)s->res * (1.0f / 127.0f);
    float k = r * (s->curtis ? 3.88f : 3.76f);
    int32_t cx = gx0 + (int32_t)(fc_pos * (float)(gw - 1));
    int32_t ex = gx0 + (int32_t)(env_pos * (float)(gw - 1));
    uint16_t fill = ux_mix(bg, col, 22);
    char hdr[20];

    if (gh < 16) gh = 16;
    bot = gy0 + gh;
    cv_rrect(x, y, w, h, 4, bg, T_SURF);
    cv_frame(x, y, w, h, T_LINE);
    cv_text_on(x + 6, y + (hd_f ? 4 : 2), &AF_S, s->flt_tag, T_MID, bg);
    str_cpy(hdr, "C:", sizeof hdr);
    fmt_int(hdr + 2, s->cut);
    str_cpy(hdr + str_len(hdr), " R:", sizeof hdr - str_len(hdr));
    fmt_int(hdr + str_len(hdr), s->res);
    cv_text_r(x + w - 6, y + (hd_f ? 4 : 2), &AF_S, hdr, col, bg);

    /* Log-decade grid lines (100Hz, 1kHz, 10kHz) and 0dB reference */
    cv_rect(gx0 + gw / 4, gy0, 1, gh, T_GRID);
    cv_rect(gx0 + gw / 2, gy0, 1, gh, T_GRID);
    cv_rect(gx0 + (gw * 3) / 4, gy0, 1, gh, T_GRID);
    cv_rect(gx0, gy0 + gh / 3, gw, 1, T_LINE);

    /* Env-to-Cutoff modulation arrow span */
    if (s->env_amt > 2 && ex > cx + 2) {
        cv_rect(cx, gy0 + 3, ex - cx, 2, T_ACCENT);
        cv_rect(ex - 2, gy0 + 1, 2, 6, T_ACCENT);
    }
    cv_rect(cx, gy0, 1, gh, T_DIM);

    /* Analytical 4-pole ladder transfer: |H(ju)| = (1 + 0.28*k) / sqrt((1 - 6u^2 + u^4 + k)^2 + (4u - 4u^3)^2) */
    for (i = 0; i < gw; i += 2) {
        float pos = (float)i / (float)(gw > 1 ? gw - 1 : 1);
        float oct = (pos - fc_pos) * 7.8f;
        float u = fm_exp2f(oct);
        float u2 = u * u;
        float re = 1.0f - 6.0f * u2 + u2 * u2 + k;
        float im = 4.0f * u * (1.0f - u2);
        float mag = (1.0f + (s->curtis ? 0.24f : 0.34f) * k) / fm_sqrtf(re * re + im * im + 1e-4f);
        if (!s->curtis && mag > 1.8f) {
            /* SSM2040 gentle diode/OTA saturation compression at high resonance */
            mag = 1.8f + (mag - 1.8f) * 0.45f;
        }
        float db_norm = (fm_log2f(mag > 0.03f ? mag : 0.03f) + 5.0f) * (1.0f / 6.8f);
        int32_t yy = clamp(bot - (int32_t)(db_norm * (float)(gh - 4)), gy0 + 2, bot - 1);
        int32_t xx = gx0 + i;
        if (yy < bot - 1) cv_rect(xx, yy, 2, bot - yy, fill);
        if (i > 0) cv_line_t(px, py, xx, yy, col, 2);
        px = xx; py = yy;
    }
}

static void p5u_draw_env_dual(int32_t x, int32_t y, int32_t w, int32_t h,
                              const p5u_snap_t *s, uint16_t col, uint16_t bg)
{
    int32_t hd_f = (AF_S.h >= 18);
    int32_t top_off = hd_f ? 24 : 16;
    int32_t gx0 = x + 4, gw = w - 8, gy0 = y + top_off, bot = y + h - 5;
    int32_t eh = bot - gy0;
    int32_t s_list[2][4];
    uint16_t cols[2];
    int pass;
    if (eh < 12) eh = 12;
    cv_rrect(x, y, w, h, 4, bg, T_SURF);
    cv_frame(x, y, w, h, T_LINE);
    cv_text_on(x + 6, y + (hd_f ? 4 : 2), &AF_S, "FLT ENV", col, bg);
    cv_text_r(x + w - 6, y + (hd_f ? 4 : 2), &AF_S, "AMP ENV", T_ACCENT, bg);
    cv_rect(gx0, bot, gw, 1, T_LINE);

    s_list[0][0] = s->a_atk; s_list[0][1] = s->a_dec; s_list[0][2] = s->a_sus; s_list[0][3] = s->a_rel;
    s_list[1][0] = s->f_atk; s_list[1][1] = s->f_dec; s_list[1][2] = s->f_sus; s_list[1][3] = s->f_rel;
    cols[0] = T_ACCENT;
    cols[1] = col;

    for (pass = 0; pass < 2; pass++) {
        int32_t aw = 4 + s_list[pass][0] * (gw / 4) / 127;
        int32_t dw = 4 + s_list[pass][1] * (gw / 4) / 127;
        int32_t rw = 4 + s_list[pass][3] * (gw / 4) / 127;
        int32_t sy = bot - s_list[pass][2] * (eh - 2) / 127;
        int32_t x0 = gx0, x1 = x0 + aw, x2 = x1 + dw, x3 = gx0 + gw - rw;
        int32_t i, px = x0, py = bot;
        if (x2 > x3) x2 = x3;
        if (pass == 1) {
            cv_line_t(x0, bot, x1, gy0 + 1, cols[pass], 2);
        } else {
            cv_line(x0, bot, x1, gy0 + 1, cols[pass]);
        }
        px = x1; py = gy0 + 1;
        /* Exponential RC decay (or linear SSM slope when Rev 1/2 Filter env) */
        for (i = 1; i <= (x2 - x1); i++) {
            float u = (float)i / (float)(x2 > x1 ? x2 - x1 : 1);
            float frac = (pass == 1 && !s->curtis) ? (1.0f - u) : fm_exp2f(-4.5f * u);
            int32_t yy = sy - (int32_t)((float)(sy - (gy0 + 1)) * frac);
            if (pass == 1) cv_line_t(px, py, x1 + i, yy, cols[pass], 2);
            else cv_line(px, py, x1 + i, yy, cols[pass]);
            px = x1 + i; py = yy;
        }
        if (pass == 1) cv_line_t(px, py, x3, sy, cols[pass], 2);
        else cv_line(px, py, x3, sy, cols[pass]);
        px = x3; py = sy;
        for (i = 1; i <= (gx0 + gw - x3); i++) {
            float u = (float)i / (float)((gx0 + gw - x3) > 0 ? (gx0 + gw - x3) : 1);
            float frac = fm_exp2f(-4.5f * u);
            int32_t yy = bot - (int32_t)((float)(bot - sy) * frac);
            if (pass == 1) cv_line_t(px, py, x3 + i, yy, cols[pass], 2);
            else cv_line(px, py, x3 + i, yy, cols[pass]);
            px = x3 + i; py = yy;
        }
    }
}

static void p5u_draw_flow_row(int32_t x0, int32_t row_w, int32_t y, int32_t h,
                              const p5u_snap_t *s, uint16_t col)
{
    /* VCO A/B -> Mixer -> 4P VCF -> Poly-Mod destination switches */
    char wa[10], wb[10];
    int32_t hd = (row_w >= 320);
    int32_t hd_f = (AF_S.h >= 18);
    int32_t gap = hd ? 10 : 8;
    int32_t rem = row_w - 3 * gap;
    int32_t w_vco = (rem * 23) / 100;
    int32_t w_mix = (rem * 18) / 100;
    int32_t w_vcf = (rem * 24) / 100;
    int32_t w_pmd = rem - w_vco - w_mix - w_vcf;
    int32_t x_vco = x0;
    int32_t x_mix = x_vco + w_vco + gap;
    int32_t x_vcf = x_mix + w_mix + gap;
    int32_t x_pmd = x_vcf + w_vcf + gap;
    int32_t bh = (h - 4) / 2;

    wa[0] = s->saw_a ? 'S' : '-'; wa[1] = s->pul_a ? 'P' : '-';
    wa[2] = s->sync_on ? '*' : ' '; wa[3] = 0;
    wb[0] = s->saw_b ? 'S' : '-'; wb[1] = s->tri_b ? 'T' : '-';
    wb[2] = s->pul_b ? 'P' : '-'; wb[3] = s->low_b ? 'L' : ' '; wb[4] = 0;

    /* VCO A & B boxes */
    cv_rrect(x_vco, y, w_vco, bh, 3, T_BG, T_SURF);
    cv_frame(x_vco, y, w_vco, bh, (s->saw_a || s->pul_a) ? col : T_DIM);
    cv_text_on(x_vco + 5, y + (hd_f ? 4 : 1), &AF_S, "VCO A", T_MID, T_BG);
    cv_text_on(x_vco + 5, y + (hd_f ? 22 : 13), &AF_S, s->sync_on ? "SYNC" : wa, s->sync_on ? T_ACCENT : T_TEXT, T_BG);

    cv_rrect(x_vco, y + bh + 4, w_vco, bh, 3, T_BG, T_SURF);
    cv_frame(x_vco, y + bh + 4, w_vco, bh, (s->saw_b || s->tri_b || s->pul_b) ? col : T_DIM);
    cv_text_on(x_vco + 5, y + bh + 4 + (hd_f ? 4 : 1), &AF_S, "VCO B", T_MID, T_BG);
    cv_text_on(x_vco + 5, y + bh + 4 + (hd_f ? 22 : 13), &AF_S, wb, s->low_b ? T_ACCENT : T_TEXT, T_BG);

    /* Connectors -> Mixer */
    cv_line(x_vco + w_vco, y + bh / 2, x_mix, y + h / 2 - 4, col);
    cv_line(x_vco + w_vco, y + bh + 4 + bh / 2, x_mix, y + h / 2 + 4, col);
    cv_rrect(x_mix, y, w_mix, h, 3, T_BG, T_SURF);
    cv_frame(x_mix, y, w_mix, h, T_LINE);
    cv_text_in(x_mix, y + (hd_f ? 4 : 2), w_mix, &AF_S, "MIX", T_MID, T_BG);
    {
        int32_t bar_top = y + (hd_f ? 24 : 16);
        int32_t bar_h = y + h - 5 - bar_top;
        int32_t bw = hd ? 10 : 6;
        int32_t bstep = (w_mix - 10) / 3;
        int32_t bx0 = x_mix + (w_mix - (3 * bstep - (bstep - bw))) / 2;
        if (bar_h < 6) bar_h = 6;
        {
            int32_t ha = clamp(s->lvl_a * bar_h / 127, 2, bar_h);
            int32_t hb = clamp(s->lvl_b * bar_h / 127, 2, bar_h);
            int32_t hn = clamp((s->noise ? s->noise : s->sub_lvl) * bar_h / 127, 2, bar_h);
            cv_rect(bx0, y + h - 5 - ha, bw, ha, col);
            cv_rect(bx0 + bstep, y + h - 5 - hb, bw, hb, T_ACCENT);
            cv_rect(bx0 + 2 * bstep, y + h - 5 - hn, bw, hn, T_MID);
        }
    }

    /* Mixer -> 4P VCF */
    cv_line(x_mix + w_mix, y + h / 2, x_vcf, y + h / 2, col);
    cv_rrect(x_vcf, y, w_vcf, h, 3, T_BG, T_SURF);
    cv_frame(x_vcf, y, w_vcf, h, col);
    cv_text_in(x_vcf, y + (hd_f ? 6 : 3), w_vcf, &AF_S, "4P VCF", T_TEXT, T_BG);
    cv_text_in(x_vcf, y + h / 2 - (hd_f ? 8 : 5), w_vcf, &AF_S, s->curtis ? "CURTIS" : "SSI", col, T_BG);
    cv_text_in(x_vcf, y + h - (hd_f ? 22 : 16), w_vcf, &AF_S, s->unison ? "UNISON" : "POLY", s->unison ? T_ACCENT : T_MID, T_BG);

    /* Poly-Mod Destination Switches */
    cv_line(x_vcf + w_vcf, y + h / 2, x_pmd, y + h / 2, (s->pm_env || s->pm_b) ? T_ACCENT : T_DIM);
    cv_rrect(x_pmd, y, w_pmd, h, 3, T_BG, T_SURF);
    cv_frame(x_pmd, y, w_pmd, h, (s->pm_freq || s->pm_pw || s->pm_flt) ? T_ACCENT : T_LINE);
    cv_text_in(x_pmd, y + (hd_f ? 4 : 1), w_pmd, &AF_S, "P.MOD", T_MID, T_BG);
    {
        static const char *const PN[3] = {"FRQ A", "PW A", "FILT"};
        int on[3];
        int k;
        int32_t py0 = y + (hd_f ? 24 : 15);
        int32_t avail_h = (y + h - 4) - py0;
        int32_t pstep = avail_h / 3;
        int32_t ph = pstep > 4 ? (pstep - 2) : 12;
        on[0] = s->pm_freq; on[1] = s->pm_pw; on[2] = s->pm_flt;
        for (k = 0; k < 3; k++) {
            int32_t sy = py0 + k * pstep;
            uint16_t sbg = on[k] ? T_ACCENT : T_RAISE;
            uint16_t sfg = on[k] ? T_INK : T_MID;
            cv_rrect(x_pmd + 5, sy, w_pmd - 10, ph, 2, sbg, T_BG);
            cv_text_in(x_pmd + 5, sy + (ph - (hd_f ? 16 : 10)) / 2, w_pmd - 10, &AF_S, PN[k], sfg, sbg);
        }
    }
}

static void p5u_graph(uint32_t g, uint16_t c)
{
    uint32_t ti = song.sel % NTRK, i, active_v = 0u;
    const track_t *t = &trk[ti];
    int32_t W = p5u_pane_w();
    int32_t h = (int32_t)(cv_h ? cv_h : graph_h());
    int32_t hd = (W >= 340);
    int32_t hd_f = (AF_S.h >= 18);
    int32_t pad = hd ? 12 : 8;
    int32_t inner_w = W - 2 * pad;
    int32_t hdr_div = hd ? 32 : (hd_f ? 26 : 19);
    int32_t tall = (h >= 150);
    uint16_t col = T_TRK(ti) ? T_TRK(ti) : c;
    p5u_snap_t s;
    char vbuf[16];

    p5u_snapshot(t, &s);
    for (i = 0u; i < NVOICE; i++)
        if (t->v[i].active) active_v++;

    /* Header */
#ifdef UL_VIEW_H
    cv_text_on(pad, hd ? 6 : 3, hd ? &AF_M : &AF_S, s.model_tag, col, T_SURF);
    cv_free_text(pad + (hd ? 94 : 60), hd ? 6 : 3, hd ? &AF_M : &AF_S,
                 s.patch_nm[0] ? s.patch_nm : "INIT", T_TEXT, T_SURF, inner_w - (hd ? 150 : 108));
#else
    cv_text_on(pad, 3, &AF_S, s.model_tag, col, T_SURF);
    cv_free_text(pad + 60, 3, &AF_S, s.patch_nm[0] ? s.patch_nm : "INIT", T_TEXT, T_SURF, inner_w - 108);
#endif
    str_cpy(vbuf, "V:", sizeof vbuf);
    fmt_int(vbuf + 2, (int32_t)active_v);
#ifdef UL_VIEW_H
    cv_text_r(W - pad, hd ? 6 : 3, hd ? &AF_M : &AF_S, vbuf, active_v ? T_ACCENT : T_MID, T_SURF);
#else
    cv_text_r(W - pad, 3, &AF_S, vbuf, active_v ? T_ACCENT : T_MID, T_SURF);
#endif
    if (hd) cv_rect(pad, hdr_div, inner_w, 1, T_RAISE);

    if (tall) {
        int32_t y_flow = hdr_div + 4;
        int32_t h_flow = hd ? 96 : 58;
        int32_t y_flt = y_flow + h_flow + (hd ? 8 : 4);
        int32_t foot_h = hd_f ? 26 : 21;
        int32_t avail_bot = h - y_flt - foot_h;
        int32_t h_flt = hd ? ((avail_bot * 53) / 100) : 70;
        int32_t y_env = y_flt + h_flt + (hd ? 8 : 4);
        int32_t h_env = h - y_env - foot_h;
        int32_t gates_w = hd ? 90 : 54;
        int32_t env_w = inner_w - gates_w - (hd ? 8 : 4);
        int32_t gx_card = pad + env_w + (hd ? 8 : 4);
        int32_t gstep_x = (gates_w - 10) / 4;
        int32_t gw_pill = gstep_x > 4 ? (gstep_x - 3) : 9;
        int32_t g_top = y_env + (hd_f ? 26 : 19);
        int32_t gstep_y = (h_env - (hd_f ? 32 : 22)) / 2;
        int32_t gh_pill = gstep_y > 6 ? (gstep_y - 4) : 13;

        if (h_env < 48) h_env = 48;
        p5u_draw_flow_row(pad, inner_w, y_flow, h_flow, &s, col);
        p5u_draw_filter_curve(pad, y_flt, inner_w, h_flt, &s, col, T_BG);
        p5u_draw_env_dual(pad, y_env, env_w, h_env, &s, col, T_BG);

        /* Live Voice Gate Strip */
        cv_rrect(gx_card, y_env, gates_w, h_env, 4, T_BG, T_SURF);
        cv_frame(gx_card, y_env, gates_w, h_env, T_LINE);
        cv_text_in(gx_card, y_env + (hd_f ? 4 : 2), gates_w, &AF_S, "GATES", T_MID, T_BG);
        for (i = 0u; i < 8u; i++) {
            int32_t gx = gx_card + 6 + (int32_t)(i & 3u) * gstep_x;
            int32_t gy = g_top + (int32_t)(i >> 2) * gstep_y;
            int act = t->v[i].active != 0u;
            int gt = t->v[i].gate != 0u;
            uint16_t vc = gt ? T_ACCENT : (act ? col : T_RAISE);
            cv_rrect(gx, gy, gw_pill, gh_pill, 2, vc, T_BG);
        }

        /* Footer */
        {
            const char *sec = "PROPHET";
            int32_t fy = h - (hd_f ? 22 : 17);
            if (p5u_page(g) && p5u_ok()) {
                uint32_t nrow = 1u;
                const p5u_row_t *rows = p5u_rows(g, &nrow);
                sec = rows[p5u_sec[(g - GR_P5OSC) & 3u] % nrow].sec;
            }
            cv_text_on(pad, fy, &AF_S, sec, T_MID, T_SURF);
            str_cpy(vbuf, "VNT:", sizeof vbuf);
            fmt_int(vbuf + 4, s.vintage);
            cv_text_r(W - pad, fy, &AF_S, vbuf, s.vintage ? T_ACCENT : T_DIM, T_SURF);
        }
        return;
    }

    /* Compact 122px layout: focus on the active page */
    if (g == GR_P5FLT) {
        p5u_draw_filter_curve(pad, hdr_div + 2, inner_w, h - hdr_div - 22, &s, col, T_BG);
    } else if (g == GR_P5ENV) {
        p5u_draw_env_dual(pad, hdr_div + 2, inner_w, h - hdr_div - 22, &s, col, T_BG);
    } else {
        p5u_draw_flow_row(pad, inner_w, hdr_div + 3, h - hdr_div - 24, &s, col);
    }
    cv_text_on(pad, h - (hd_f ? 21 : 16), &AF_S, s.flt_tag, T_MID, T_SURF);
    cv_text_r(W - pad, h - (hd_f ? 21 : 16), &AF_S, s.unison ? "UNISON" : "POLY", s.unison ? T_ACCENT : T_DIM, T_SURF);
}

static void p5u_graph_right(uint32_t g, uint16_t c)
{
    uint32_t ti = song.sel % NTRK, i;
    const track_t *t = &trk[ti];
    int32_t W = p5u_pane_w();
    int32_t h = (int32_t)(cv_h ? cv_h : graph_h());
    int32_t hd = (W >= 340);
    int32_t hd_f = (AF_S.h >= 18);
    int32_t pad = hd ? 12 : 10;
    int32_t inner_w = W - 2 * pad;
    int32_t hdr_div = hd ? 32 : (hd_f ? 26 : 20);
    int32_t pm_y = hdr_div + 6;
    int32_t pm_h = hd_f ? 84 : 62;
    uint16_t col = T_TRK(ti) ? T_TRK(ti) : c;
    p5u_snap_t s;
    char buf[24];
    (void)g;

    p5u_snapshot(t, &s);
#ifdef UL_VIEW_H
    cv_text_on(pad, hd ? 6 : 5, hd ? &AF_M : &AF_S, "POLY-MOD TELEM", T_THEME, T_SURF);
    cv_text_r(W - pad, hd ? 6 : 5, hd ? &AF_M : &AF_S, s.model_tag, T_ACCENT, T_SURF);
#else
    cv_text_on(pad, 5, &AF_S, "POLY-MOD TELEM", T_THEME, T_SURF);
    cv_text_r(W - pad, 5, &AF_S, s.model_tag, T_ACCENT, T_SURF);
#endif
    cv_rect(pad, hdr_div, inner_w, 1, T_RAISE);

    /* Poly-Mod Source & Matrix */
    cv_rrect(pad, pm_y, inner_w, pm_h, 4, T_BG, T_SURF);
    cv_text_on(pad + 6, pm_y + 4, &AF_S, "POLY-MOD SOURCES", T_MID, T_BG);
    {
        int32_t bar_x = pad + (hd_f ? 70 : 52);
        int32_t bar_w = inner_w - (hd_f ? 120 : 94);
        int32_t w_env = clamp(s.pm_env * bar_w / 127, 2, bar_w);
        int32_t w_b = clamp(s.pm_b * bar_w / 127, 2, bar_w);
        int32_t y1 = pm_y + (hd_f ? 28 : 20);
        int32_t y2 = pm_y + (hd_f ? 54 : 37);
        cv_text_on(pad + 6, y1, &AF_S, "F.ENV", T_TEXT, T_BG);
        cv_rrect(bar_x, y1 + (hd_f ? 5 : 3), bar_w, 8, 2, T_RAISE, T_BG);
        cv_rrect(bar_x, y1 + (hd_f ? 5 : 3), w_env, 8, 2, col, T_RAISE);
        fmt_int(buf, s.pm_env);
        cv_text_r(pad + inner_w - 6, y1, &AF_S, buf, col, T_BG);

        cv_text_on(pad + 6, y2, &AF_S, "OSC B", T_TEXT, T_BG);
        cv_rrect(bar_x, y2 + (hd_f ? 5 : 3), bar_w, 8, 2, T_RAISE, T_BG);
        cv_rrect(bar_x, y2 + (hd_f ? 5 : 3), w_b, 8, 2, T_ACCENT, T_RAISE);
        fmt_int(buf, s.pm_b);
        cv_text_r(pad + inner_w - 6, y2, &AF_S, buf, T_ACCENT, T_BG);
    }

    /* Live Voice Envelope & Drift Meters (8 voices) */
    if (h >= 150) {
        int32_t my = pm_y + pm_h + 8;
        int32_t foot_h = hd_f ? 26 : 22;
        int32_t mh = h - my - foot_h;
        int32_t bstep = (inner_w - 16) / 8;
        int32_t bw = bstep > 8 ? (bstep - (hd ? 10 : 8)) : 14;
        int32_t bx0 = pad + (inner_w - (8 * bstep - (hd ? 10 : 8))) / 2;
        int32_t bar_top = my + (hd_f ? 28 : 20);
        int32_t max_bh = mh - (hd_f ? 52 : 36);
        if (max_bh < 16) max_bh = 16;
        cv_rrect(pad, my, inner_w, mh, 4, T_BG, T_SURF);
        cv_text_on(pad + 6, my + 4, &AF_S, "LIVE VOICE ENVELOPES", T_MID, T_BG);
        for (i = 0u; i < 8u; i++) {
            int32_t bx = bx0 + (int32_t)i * bstep;
            int32_t ev = (t->eng_req % NENGINES == ENGI_P5)
                       ? (int32_t)(p5s_voice(t, &t->v[i])->amp.value * (float)max_bh)
                       : (t->v[i].active ? clamp((t->v[i].env_out >> 8) * max_bh / 127, 2, max_bh) : 0);
            int32_t bh = clamp(ev, 2, max_bh);
            int act = t->v[i].active != 0u;
            cv_rrect(bx, bar_top, bw, max_bh, 2, T_RAISE, T_BG);
            if (act) cv_rrect(bx, bar_top + max_bh - bh, bw, bh, 2, t->v[i].gate ? T_ACCENT : col, T_RAISE);
            buf[0] = 'V'; buf[1] = (char)('1' + i); buf[2] = 0;
            cv_text_in(bx, my + mh - (hd_f ? 21 : 14), bw, &AF_S, buf, act ? T_TEXT : T_DIM, T_BG);
        }
        cv_text_on(pad, h - (hd_f ? 22 : 17), &AF_S, "PW A/B + SYNC + DRIFT", T_DIM, T_SURF);
    }
}
