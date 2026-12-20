/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* Felucca UI: NAME, naming a user preset or a project on the device (included by ui_input.c).
 *
 * Where: SAVE > USER, SAVE (KNOB 4, OCT+) and SAVE > PROJECT, SAVE: after the OVERWRITE? dialog when the slot is
 * used, the NAME screen opens before anything is written; OCT+ writes, OCT- cancels (back to the page, nothing
 * written). EDIT on those pages renames the selected slot (only its name is written). The name is prefilled:
 * USER the sound's own (the user preset it came from) or the automatic one ("DIGITAL 14"), PROJECT the current
 * project's (as loaded or last saved; none: "PROJECT A"), so SAVE, OCT+, OCT+ saves with the default name.
 * Writing needs the transport stopped (STOP TO SAVE; the screen stays).
 *
 * The keys type and never sound, record or send MIDI (seq.c keyboard_block: song.grid 2). Upper case, at most 12:
 *   white keys   ABC (letters): AB CD EF GH IJK LM NO PQ RS TU VW XYZ, then 123 456 789 0-. ; phone style: a tap
 *                types the group's first character, another tap of the same key within 0.8 s the next one
 *                (cycling); another key or 0.8 s without a tap keeps it and moves on.
 *                123 (digits and symbols): 1 2 3 4 5 6 7 8 9 0 - . _ / # + , one tap each.
 *   black keys   by name, in both octaves: F# cursor left, G# SPACE, A# cursor right, C# DELETE (the character
 *                before the cursor; held: repeats, as the arrows do), D# ABC / 123.
 *   KNOB 1       the cursor; KNOB 2 the character at the cursor (SPACE A..Z 0..9 - . _ / # +; at the end: a new one).
 *   KNOB 3       (1.2, Discussion #90) USER: the sound's category (BASS LEAD PAD PLUCK KEYS DRUM FX OTHER, category.c),
 *                shown in the field's title row and written with the name (PRESETS > LIST filters by it); it starts at
 *                the slot's own (a rename) or the sound's (a save: its user preset's, its factory preset's).
 *                PROJECT: a random name, a new one each detent (an adjective and a noun, NM_RA / NM_RB; the field
 *                takes it whole, then the keys edit it as any other).
 *   LEDs         every key that types or edits is lit; the key whose letters are being cycled blinks.
 * Spaces at either end are dropped when it is written; an empty name: USER the automatic one, PROJECT none. */
enum { NK_NONE, NK_USER_SAVE, NK_USER_RENAME, NK_PROJ_SAVE, NK_PROJ_RENAME, NK_FS1_SAVE, NK_SING_EDIT, NK_BB_EXPR };
#define NM_LEN 12u
#if FELUCCA_UNLEASHED
#define NM_USER_LEN 24u
#else
#define NM_USER_LEN NM_LEN
#endif
#define NM_MAX 95u
#define NM_TAP_MS 800u                                 /* multi-tap: the next letter within this */
#define NM_REP_MS 450u                                 /* a held arrow / DELETE repeats after this, */
#define NM_RATE_MS 90u                                 /* .. every this */
enum { NB_LEFT, NB_SPACE, NB_RIGHT, NB_DEL, NB_MODE, NB_NONE };
static const char *const NM_ABC[16] = {"AB", "CD", "EF", "GH", "IJK", "LM", "NO", "PQ", "RS", "TU", "VW", "XYZ",
                                       "123", "456", "789", "0-."};
static const char NM_NUM[17] = "1234567890-._/#+";
static const char NM_SET[] = " ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-._/#+";   /* KNOB 2 */
static const char NM_BB_SET[] = "tab0123456789()><&|^*+-/%~ ";                   /* Bytebeat formula charset */
static struct {
    uint8_t kind;                                      /* NK_*: NK_NONE = closed */
    uint8_t slot;
    uint8_t len, cur;                                  /* the name's length; the cursor 0..len */
    uint8_t num;                                       /* the white keys: 0 ABC, 1 123 */
    uint8_t key;                                       /* the white key (place + 1) of the letter being cycled, 0 none */
    uint8_t tap;                                       /* .. that letter's index in its group */
    uint8_t rep;                                       /* the key (+ 1) of a held arrow / DELETE, 0 none */
    uint32_t t, rep_t;                                 /* fm1_ms of the last tap; of the next repeat */
    uint8_t cat;                                       /* USER: the category (CAT_BASS..CAT_OTHER) KNOB 3 sets */
    uint32_t rnd;                                      /* PROJECT: KNOB 3's random names (xorshift; 0 = not seeded) */
    uint32_t sig;                                      /* drawn-state cache */
    char s[NM_MAX + 1u];
    char ph[NM_MAX + 1u];                              /* what an empty name saves as / shows ("PROJECT A") */
} nm __attribute__((section(".pool")));                /* (zero-initialised; main loop only: off the audio code's .bss) */

static uint32_t nm_cap(void)
{
    if (nm.kind == NK_SING_EDIT) return 60u;
    if (nm.kind == NK_BB_EXPR) return NM_MAX;
    if (nm.kind == NK_USER_SAVE || nm.kind == NK_USER_RENAME) return NM_USER_LEN;
    return NM_LEN;
}

static int name_on(void) { return nm.kind != NK_NONE; }
static void name_close(void)
{
    if (nm.kind)
        ui.force = 1;
    nm.kind = NK_NONE;
}
/* the keys: 2 = NAME's (silent), 1 = the DRUM grid, 3 = SONG's A..D (ui.c song_keys_on), 0 = notes (seq.c keyboard_block
 * reads song.grid) */
static uint32_t keys_mode(void) { return name_on() ? 2u : grid_on() ? 1u : song_keys_on() ? 3u : 0u; }

static const char *nm_group(uint32_t p)                /* white key place p's characters */
{
    static char one[2];
    if (!nm.num)
        return NM_ABC[p & 15u];
    one[0] = NM_NUM[p & 15u];
    return one;
}
static uint32_t nm_black(uint32_t k)                   /* black key k's function: by its name (F# .. D#) */
{
    switch ((k + 5u) % 12u) {
    case 6: return NB_LEFT;
    case 8: return NB_SPACE;
    case 10: return NB_RIGHT;
    case 1: return NB_DEL;
    case 3: return NB_MODE;
    default: return NB_NONE;
    }
}

static void name_open(uint32_t kind, uint32_t slot)
{
    char b[NM_MAX + 1u];
    nm.kind = (uint8_t)kind;
    nm.slot = (uint8_t)slot;
    nm.num = nm.key = nm.rep = 0;
    b[0] = 0;
    if (kind == NK_USER_SAVE || kind == NK_USER_RENAME) {
        uint32_t e = kind == NK_USER_RENAME ? up_engine(slot) : TSEL->eng_req;
        up_auto_name(nm.ph, e, slot);
        if (kind == NK_USER_RENAME)
            up_name(slot, b);
        else if (user_of(TSEL) < UP_SLOTS)             /* the sound's own name */
            up_name(user_of(TSEL), b);
        else
            str_cpy(b, nm.ph, sizeof b);
        nm.cat = (uint8_t)(kind == NK_USER_RENAME ? up_cat(slot) : track_cat(TSEL));
#if FELUCCA_UNLEASHED
    } else if (kind == NK_FS1_SAVE) {
        uint32_t fc = fs1_ui_cur(), cnt = fs1_ui_count();
        fs1_auto_name(slot, nm.ph, sizeof nm.ph);
        if (fc < cnt && !fs1_ui_is_virtual(fc) && fs1_ui_name(fc)[0] != '<') {
            const char *fn = fs1_ui_name(fc);
            uint32_t j = 0;
            while (fn[j] && fn[j] != '.' && j < NM_LEN) { b[j] = fn[j]; j++; }
            b[j] = 0;
        } else {
            str_cpy(b, nm.ph, sizeof b);
        }
    } else if (kind == NK_SING_EDIT) {
        uint32_t ti = slot % NTRK;
        ul_sing_ensure_default(ti);
        str_cpy(nm.ph, "LA LE LI LO LU", sizeof nm.ph);
        str_cpy(b, ul_sing_cfg[ti].text, sizeof b);
    } else if (kind == NK_BB_EXPR) {
        str_cpy(nm.ph, "t*((t>>12|t>>8)&63&t>>4)", sizeof nm.ph);
        str_cpy(b, ul_bytebeat_get_expr(), sizeof b);
#endif
    } else {
        str_cpy(nm.ph, "PROJECT A", sizeof nm.ph);
        nm.ph[8] = (char)('A' + (slot % PROJ_SLOTS));
        if (kind == NK_PROJ_RENAME)
            project_name(slot, b);
        else
            project_cur_name(b);
    }
    str_cpy(nm.s, b, sizeof nm.s);
    {
        uint32_t cap = nm_cap(), sl = str_len(nm.s);
        if (sl > cap) {
            nm.s[cap] = 0;
            sl = cap;
        }
        nm.len = nm.cur = (uint8_t)sl;
    }
    ui.force = 1;
}

/* SAVE > USER / PROJECT, EDIT: rename the selected slot */
static void name_rename(void)
{
    int user = cur_page()->graph == GR_USER;
    uint32_t k = user ? ui.uslot : (uint32_t)song.g[G_SLOT] - 1u;
    if (!(user ? up_used(k) : project_used(k)))
        ui_message("EMPTY SLOT");
    else if (transport_busy())
        ui_message("STOP TO SAVE");
    else
        name_open(user ? NK_USER_RENAME : NK_PROJ_RENAME, k);
}

static void nm_commit(void)                            /* the letter being cycled is kept: the cursor past it */
{
    if (nm.key) {
        nm.key = 0;
        nm.cur++;
    }
}
static int nm_insert(char c)                           /* at the cursor (it stays on it); 0 = full */
{
    uint32_t i, cap = nm_cap();
    if (nm.len >= cap) {
        ui_message("TEXT FULL");
        return 0;
    }
    for (i = nm.len; i > nm.cur; i--)
        nm.s[i] = nm.s[i - 1u];
    nm.s[nm.cur] = c;
    nm.s[++nm.len] = 0;
    return 1;
}
static void nm_white(uint32_t p)
{
    const char *g = nm_group(p);
    uint32_t n = str_len(g);
    if (nm.key == p + 1u && fm1_ms - nm.t < NM_TAP_MS) {   /* the same key again: its next character */
        nm.tap = (uint8_t)((nm.tap + 1u) % n);
        nm.s[nm.cur] = g[nm.tap];
        nm.t = fm1_ms;
        return;
    }
    nm_commit();
    if (!nm_insert(g[0]))
        return;
    if (n > 1u) {
        nm.key = (uint8_t)(p + 1u);
        nm.tap = 0;
        nm.t = fm1_ms;
    } else {
        nm.cur++;
    }
}
static void nm_do(uint32_t f)                          /* a black key's function */
{
    uint32_t i;
    nm_commit();
    switch (f) {
    case NB_LEFT:
        if (nm.cur)
            nm.cur--;
        break;
    case NB_RIGHT:
        if (nm.cur < nm.len)
            nm.cur++;
        break;
    case NB_SPACE:
        if (nm_insert(' '))
            nm.cur++;
        break;
    case NB_DEL:
        if (!nm.cur)
            break;
        for (i = --nm.cur; i < nm.len; i++)
            nm.s[i] = nm.s[i + 1u];
        nm.len--;
        break;
    case NB_MODE:
        nm.num ^= 1u;
        break;
    default:
        break;
    }
}
/* PROJECT, KNOB 3: random names, adjective + noun, at most 5 + 1 + 6 characters (no trademarks, no names) */
static const char *const NM_RA[16] = {"NEON", "GLASS", "AMBER", "SOLAR", "LUNAR", "SILK", "IRON", "PALE",
                                      "DEEP", "WILD", "QUIET", "SLOW", "GOLD", "BLUE", "DUSTY", "HAZY"};
static const char *const NM_RB[16] = {"DRIFT", "PULSE", "ORBIT", "RIVER", "HARBOR", "TIDE", "ECHO", "GARDEN",
                                      "SIGNAL", "MIRROR", "CANAL", "FIELD", "COAST", "CLOUD", "BLOOM", "SAIL"};
static void nm_random(void)                            /* a new name, never the one in the field */
{
    char b[NM_LEN + 1u];
    uint32_t x;
    do {
        x = nm.rnd ? nm.rnd : fm1_ms * 2654435761u | 1u;
        x ^= x << 13;
        x ^= x >> 17;
        x ^= x << 5;
        nm.rnd = x;
        str_cpy(b, NM_RA[x & 15u], sizeof b);
        str_cpy(b + str_len(b), " ", 2);
        str_cpy(b + str_len(b), NM_RB[(x >> 4) & 15u], sizeof b - str_len(b));
    } while (str_eq(b, nm.s));
    str_cpy(nm.s, b, sizeof nm.s);
    {
        uint32_t cap = nm_cap(), sl = str_len(nm.s);
        if (sl > cap) {
            nm.s[cap] = 0;
            sl = cap;
        }
        nm.len = nm.cur = (uint8_t)sl;
    }
}
static void nm_knob(uint32_t k, int32_t s)             /* KNOB 1 the cursor, KNOB 2 the character there, KNOB 3 */
{
    int32_t i, n = (int32_t)sizeof NM_SET - 1;
    nm_commit();
    if (k == 2u) {                                     /* USER: the category; SING: toggle ES/EN; PROJECT: random */
        if (nm.kind <= NK_USER_RENAME)
            nm.cat = (uint8_t)clamp((int32_t)nm.cat + s, CAT_BASS, CAT_OTHER);
#if FELUCCA_UNLEASHED
        else if (nm.kind == NK_SING_EDIT) {
            uint32_t ti = nm.slot % NTRK;
            ul_sing_cfg[ti].lang = (uint8_t)((ul_sing_cfg[ti].lang + 1u) % SING_LANG_N);
            trk[ti].p[P_E2] = (int16_t)ul_sing_cfg[ti].lang;
            ui_message(ul_sing_cfg[ti].lang == SING_LANG_ES ? "LANG: ESPA" : "LANG: ENGL");
        } else if (nm.kind == NK_BB_EXPR) {
            /* KNOB 3 cycles 6 classic starter Bytebeat formulas */
            static const char *const BB_TPL[6] = {
                "t*((t>>12|t>>8)&63&t>>4)",
                "t&(t>>8)",
                "(t*(t>>5|t>>8))>>(t>>16)",
                "((t<<1)^((t<<1)+(t>>7)&t>>12))|t>>(4-(1^7&(t>>19)))|t>>7",
                "t*(((t>>9)&10)|((t>>11)&24)^((t>>10)&15&(t>>15)))",
                "(t>>6|t|t>>(t>>16))*10+((t>>11)&7)"
            };
            nm.rnd = (nm.rnd + (s > 0 ? 1u : 5u)) % 6u;
            str_cpy(nm.s, BB_TPL[nm.rnd], sizeof nm.s);
            nm.len = (uint8_t)str_len(nm.s);
            nm.cur = nm.len;
            ui_message("BB TEMPLATE");
        }
#endif
        else
            nm_random();
        return;
    }
    if (k == 0u) {
        nm.cur = (uint8_t)clamp((int32_t)nm.cur + s, 0, nm.len);
        return;
    }
    if (nm.cur == nm.len && !nm_insert(' '))           /* at the end: a new character (from SPACE) */
        return;
    if (nm.kind == NK_BB_EXPR) {
        int32_t bn = (int32_t)sizeof NM_BB_SET - 1;
        char ch = nm.s[nm.cur];
        for (i = 0; i < bn && NM_BB_SET[i] != ch; i++)
            ;
        if (i >= bn) i = 0;
        i = (i + s % bn + bn) % bn;
        nm.s[nm.cur] = NM_BB_SET[i];
        return;
    }
    {
        char ch_up = nm.s[nm.cur];
        if (ch_up >= 'a' && ch_up <= 'z') ch_up = (char)(ch_up - 32);
        for (i = 0; i < n && NM_SET[i] != ch_up; i++)
            ;
    }
    i = i < n ? i : 0;
    nm.s[nm.cur] = NM_SET[((i + s) % n + n) % n];
}

/* OCT+: the name (spaces at its ends dropped) is written; the screen stays while that is refused (playing) */
static void name_ok(void)
{
    char b[NM_MAX + 1u];
    uint32_t a = 0, z;
    nm_commit();
    for (z = nm.len; z && nm.s[z - 1u] == ' '; z--)
        ;
    while (a < z && nm.s[a] == ' ')
        a++;
    for (z -= a, b[z] = 0; z--;)
        b[z] = nm.s[a + z];
    if (nm.kind == NK_SING_EDIT) {
        ul_sing_set_text(nm.slot, b[0] ? b : nm.ph, -1);
        ui_message("SING TEXT SET");
        name_close();
        return;
    }
    if (nm.kind == NK_BB_EXPR) {
        int rc = ul_bytebeat_set_expr(b[0] ? b : nm.ph);
        if (rc == 0) {
            trk[nm.slot % NTRK].p[P_E0] = 16; /* USER EXP */
            ui_message("BB EXPR SET");
            name_close();
        } else {
            ui_message("EXPR ERROR");
        }
        return;
    }
    if (transport_busy()) {
        ui_message("STOP TO SAVE");
        return;
    }
    switch (nm.kind) {
    case NK_USER_SAVE:
        up_ui_named(2, nm.slot, b, nm.cat);
        break;
    case NK_USER_RENAME:
        up_ui_named(3, nm.slot, b, nm.cat);
        break;
    case NK_PROJ_SAVE:
        project_save_as(nm.slot, b);
        break;
#if FELUCCA_UNLEASHED
    case NK_FS1_SAVE:
        (void)fs1_save_named(nm.slot, b[0] ? b : nm.ph);
        break;
#endif
    default:
        project_rename(nm.slot, b);
        break;
    }
    name_close();
}

/* one UI frame of NAME (ui_input.c): note edges, OCT taps (bit 0 OCT-, bit 1 OCT+) */
static void name_input(uint32_t notes, uint32_t oct)
{
    uint32_t k;
    int32_t s;
    song.grid = 2;                                     /* (already: keys_mode) */
    if (nm.key && fm1_ms - nm.t >= NM_TAP_MS)          /* 0.8 s without a tap: the letter is kept */
        nm_commit();
    for (k = 0; k < 27u; k++) {
        if (!((notes >> k) & 1u))
            continue;
        if (!key_black(k)) {
            nm_white(key_place(k));
            continue;
        }
        nm_do(nm_black(k));
        if (nm_black(k) == NB_LEFT || nm_black(k) == NB_RIGHT || nm_black(k) == NB_DEL) {
            nm.rep = (uint8_t)(k + 1u);
            nm.rep_t = fm1_ms + NM_REP_MS;
        }
    }
    if (nm.rep && !((fm1_in.notes >> (nm.rep - 1u)) & 1u))
        nm.rep = 0;
    else if (nm.rep && (int32_t)(fm1_ms - nm.rep_t) >= 0) {
        nm_do(nm_black(nm.rep - 1u));
        nm.rep_t = fm1_ms + NM_RATE_MS;
    }
    for (k = 0; k < 3u; k++)
        if ((s = panel_enc(EN_K1 + k)) != 0)
            nm_knob(k, s);
    enc_drop();                                        /* the other knobs do nothing here */
    if (oct & 2u)
        name_ok();
    else if (oct & 1u)
        name_close();                                  /* cancel: nothing written, back to the page */
}

/* the key LEDs: every key that does something lit, the key whose letters are cycling blinks */
static uint32_t name_leds(void)
{
    uint32_t k, m = 0, blink = ((fm1_ms / 250u) & 1u) == 0u;
    for (k = 0; k < 27u; k++) {
        uint32_t on = key_black(k) ? nm_black(k) != NB_NONE : nm.key != key_place(k) + 1u || blink;
        m |= on << k;
    }
    return m;
}

/* ----------------------------------------------------------- drawing --- */
/* The header stays. The card band is the name field: a SURF card, "SAVE U07" / "NAME PROJECT A" and the length,
 * then 12 cells (M): the cursor an ACCENT box, the letter being cycled a THEME cell (INK), a space a DIM dot, an
 * empty name its placeholder in DIM. The panel: the cycling key's letters (the one typed THEME, the next ACCENT)
 * or a hint, and ABC / 123; the white keys as two rows of 8 pills (the left octave, then the right one; the
 * cycling key THEME); the black keys' functions as five KEY cells under their names. The footer: OCT+ / OCT-,
 * then the knobs and the keys */
#define NM_CX(i) (12 + 18 * (int32_t)(i))              /* 240px cell i */
#define NMW_FIELD_Y 26
#define NMW_FIELD_H 60
#define NMW_PAN_Y 90
#define NMW_CELL_X(i) (12 + 29 * (int32_t)(i))
#define NMW_KB_X0 10
#define NMW_KB_KW 33
#define NMW_KB_KG 2
#define NMW_KB_KH 35
#define NMW_KB_Y0 28
#define NMW_KB_RY 39
#define NMW_RP_X 368
#define NMW_RP_W 108

static const char *const NMW_ROWS[4] = {
    "1234567890",
    "QWERTYUIOP",
    "ASDFGHJKL-",
    "ZXCVBNM._/"
};
static const char NMW_SYMS[6] = {'-', '.', '_', '/', '#', '+'};
static const char *const NMW_CAT_SHORT[8] = {"BASS", "LEAD", "PAD", "PLCK", "KEYS", "DRUM", "FX", "OTHR"};
static const char *const NMW_BANK_TAGS[6] = {"LIVE", "BEAT", "JAM", "SET", "DUB", "AMBI"};
static const char *const NMW_SING_TAGS[4] = {"LA LA", "OOOH", "AAAH", "YEAH"};

static void nm_title(char *b)
{
    if (nm.kind == NK_SING_EDIT) {
        str_cpy(b, "SING TEXT", 12);
        return;
    }
    if (nm.kind == NK_BB_EXPR) {
        str_cpy(b, "BB FORMULA", 12);
        return;
    }
    str_cpy(b, nm.kind == NK_USER_SAVE || nm.kind == NK_PROJ_SAVE ? "SAVE " : "NAME ", 8);
    if (nm.kind <= NK_USER_RENAME)
        up_slot_label(b + 5, nm.slot);
    else
        str_cpy(b + 5, nm.ph, 12);                     /* "PROJECT A" */
}

static void nm_draw_field(void)
{
    char b[24];
    uint32_t i, cap = nm_cap(), empty = nm.len == 0u;
#if FELUCCA_UNLEASHED
    uint32_t sw = UI_W;
    if (sw >= 480u) {
        int hd = ul_is_hd();
        int32_t field_y = hd ? (int32_t)ul_head_h() + 6 : NMW_FIELD_Y;
        int32_t field_h = hd ? 88 : NMW_FIELD_H;
        uint32_t vis_n = hd ? ((cap > NM_LEN) ? 24u : NM_LEN) : ((cap > NM_LEN) ? 16u : NM_LEN);
        uint32_t view = 0u, ph_len = empty ? str_len(nm.ph) : 0u;
        int32_t x0 = hd ? 24 : 12;
        int32_t cw = hd ? ((cap > NM_LEN) ? 27 : 32) : ((cap > NM_LEN) ? 26 : 27);
        int32_t pitch = hd ? ((cap > NM_LEN) ? 30 : 36) : ((cap > NM_LEN) ? 28 : 29);
        int32_t cy_c = hd ? 38 : 22, ch_c = hd ? 40 : 30;
        if (cap > vis_n && nm.cur > vis_n - 3u) {
            view = nm.cur - (vis_n - 3u);
            if (view + vis_n > cap) view = cap - vis_n;
        }
        cv_begin(sw, (uint32_t)field_h, T_BG);
        cv_rrect(hd ? 12 : 4, 0, (int32_t)sw - (hd ? 24 : 8), field_h, hd ? 6 : 5, T_SURF, T_BG);
        nm_title(b);
        cv_text_on(x0, hd ? 7 : 4, hd ? &AF_M : &AF_S, b, T_THEME, T_SURF);
        if (nm.kind <= NK_USER_RENAME)
            cv_text_on(hd ? 190 : 110, hd ? 7 : 4, hd ? &AF_M : &AF_S, CAT_NAME[nm.cat % CAT_N], T_ACCENT, T_SURF);
        else if (nm.kind == NK_SING_EDIT)
            cv_text_on(hd ? 190 : 110, hd ? 7 : 4, hd ? &AF_M : &AF_S, ul_sing_cfg[nm.slot % NTRK].lang == SING_LANG_ES ? "ESPA" : "ENGL", T_ACCENT, T_SURF);
        else if (nm.kind == NK_BB_EXPR) {
            uint32_t vops = 0u;
            int vrc = ul_bytebeat_validate_expr(nm.s[0] ? nm.s : nm.ph, &vops);
            cv_text_on(hd ? 190 : 110, hd ? 7 : 4, hd ? &AF_M : &AF_S, vrc == 0 ? "OK" : "ERR", vrc == 0 ? T_ACCENT : T_WARN, T_SURF);
        }
        {
            char cb[12] = "CUR ";
            fmt_int(cb + 4, nm.cur + 1u);
            cv_text_r((int32_t)sw - (hd ? 96 : 68), hd ? 10 : 4, &AF_S, cb, T_MID, T_SURF);
        }
        fmt_int(b, nm.len);
        str_cpy(b + str_len(b), "/", 2);
        fmt_int(b + str_len(b), (int32_t)cap);
        cv_text_r((int32_t)sw - x0, hd ? 10 : 4, &AF_S, b, nm.len >= cap ? T_WARN : T_DIM, T_SURF);

        for (i = 0; i < vis_n; i++) {
            uint32_t idx = view + i;
            int32_t x = x0 + (int32_t)i * pitch;
            char c[2] = {empty ? (idx < ph_len ? nm.ph[idx] : 0) : idx < nm.len ? nm.s[idx] : 0, 0};
            uint16_t bg = T_RAISE, fg = empty ? T_DIM : T_TEXT;
            if (idx == nm.cur && nm.key) {
                cv_rrect(x, cy_c, cw, ch_c, 4, T_THEME, T_SURF);
                bg = T_THEME;
                fg = T_INK;
            } else if (idx == nm.cur) {
                cv_rrect(x, cy_c, cw, ch_c, 4, T_ACCENT, T_SURF);
                cv_rrect(x + 2, cy_c + 2, cw - 4, ch_c - 4, 2, T_SURF, T_ACCENT);
                bg = T_SURF;
            } else {
                cv_rrect(x, cy_c, cw, ch_c, 4, T_RAISE, T_SURF);
            }
            if (!c[0] || (c[0] == ' ' && idx >= nm.len)) {
                if (idx != nm.cur)
                    cv_rrect(x + 7, cy_c + ch_c - 7, cw - 14, 2, 1, T_DIM, bg);
            } else if (c[0] == ' ') {
                cv_rect(x + cw / 2 - 1, cy_c + ch_c / 2 - 1, 3, 3, bg == T_THEME ? T_INK : T_DIM);
            } else {
                cv_text_in(x, cy_c + CAP_IN(M, ch_c), cw, &AF_M, c, fg, bg);
            }
        }
        if (cap == NM_LEN) {
            int32_t bx0 = hd ? 484 : 366, bw = hd ? 92 : 32, bp = hd ? 100 : 36;
            int32_t by = hd ? 38 : 24, bh = hd ? 40 : 26;
            cv_rrect(bx0, by, bw, bh, 4, T_RAISE, T_SURF);
            cv_text_in(bx0, by + CAP_IN(S, bh), bw, &AF_S, "CLR", T_WARN, T_RAISE);
            cv_rrect(bx0 + bp, by, bw, bh, 4, T_RAISE, T_SURF);
            cv_text_in(bx0 + bp, by + CAP_IN(S, bh), bw, &AF_S, "SPC", T_TEXT, T_RAISE);
            cv_rrect(bx0 + bp * 2, by, bw, bh, 4, T_KEY, T_SURF);
            cv_text_in(bx0 + bp * 2, by + CAP_IN(S, bh), bw, &AF_S, "DEL", T_INK, T_KEY);
        } else if (nm.cur >= view + vis_n) {
            cv_rrect(x0 + (int32_t)vis_n * pitch + 2, cy_c, 4, ch_c, 1, T_ACCENT, T_SURF);
        }
        cv_blit(0, (uint32_t)field_y);
        return;
    }
#endif

    {
        uint32_t view = 0u, ph_len = empty ? str_len(nm.ph) : 0u;
        if (cap > NM_LEN && nm.cur > 9u) {
            view = nm.cur - 9u;
            if (view + NM_LEN > cap) view = cap - NM_LEN;
        }
        cv_begin(240, CARD_H, T_BG);
        cv_rrect(3, 0, 234, CARD_H, 4, T_SURF, T_BG);
        nm_title(b);
        cv_text_on(9, 2, &AF_S, b, T_MID, T_SURF);
        fmt_int(b, nm.len);
        str_cpy(b + str_len(b), "/", 2);
        fmt_int(b + str_len(b), (int32_t)cap);
        cv_text_r(231, 2, &AF_S, b, nm.len >= cap ? T_WARN : T_DIM, T_SURF);
        if (nm.kind <= NK_USER_RENAME)
            cv_text_r(231 - text_w(&AF_S, b) - 10, 2, &AF_S, CAT_NAME[nm.cat % CAT_N], T_THEME, T_SURF);
        for (i = 0; i < NM_LEN; i++) {
            uint32_t idx = view + i;
            int32_t x = NM_CX(i);
            char c[2] = {empty ? (idx < ph_len ? nm.ph[idx] : 0) : idx < nm.len ? nm.s[idx] : 0, 0};
            uint16_t bg = T_SURF, fg = empty ? T_DIM : T_TEXT;
            if (idx == nm.cur && nm.key) {
                cv_rrect(x, 18, 18, 22, 3, T_THEME, T_SURF);
                bg = T_THEME;
                fg = T_INK;
            } else if (idx == nm.cur) {
                cv_rrect(x, 18, 18, 22, 4, T_ACCENT, T_SURF);
                cv_rrect(x + 2, 20, 14, 18, 2, T_SURF, T_ACCENT);
            }
            if (!c[0] || (c[0] == ' ' && idx >= nm.len)) {
                if (idx != nm.cur)
                    cv_rrect(x + 4, 37, 10, 2, 1, T_RAISE, T_SURF);
            } else if (c[0] == ' ') {
                cv_rect(x + 8, 28, 2, 2, bg == T_THEME ? T_INK : T_DIM);
            } else {
                GFX_HOOK_ALIGN(x, 18, x + 18, 40, AL_HV, "name field letter in its cell");
                cv_text_in(x, 18 + CAP_IN(M, 22), 18, &AF_M, c, fg, bg);
            }
        }
        if (nm.cur >= view + NM_LEN)
            cv_rrect(NM_CX(NM_LEN) + 1, 18, 3, 22, 1, T_ACCENT, T_SURF);
        cv_blit(0, Y_LABEL);
    }
}

#if FELUCCA_UNLEASHED
static void nm_draw_panel_wide_body(int32_t ph)
{
    static const int32_t ACT_X_480[5] = {10, 80, 168, 238, 308};
    static const int32_t ACT_W_480[5] = {66, 84, 66, 66, 50};
    static const int32_t ACT_X_800[5] = {24, 129, 274, 379, 480};
    static const int32_t ACT_W_800[5] = {100, 140, 100, 96, 80};
    static const char *const ACT_LBL[5] = {"< CUR", "SPACE", "CUR >", "DEL", "123"};
    int hd = ul_is_hd();
    const int32_t *act_x = hd ? ACT_X_800 : ACT_X_480;
    const int32_t *act_w = hd ? ACT_W_800 : ACT_W_480;
    int32_t lp_x = hd ? 12 : 4, lp_w = hd ? 556 : 360;
    int32_t rp_x = hd ? 576 : NMW_RP_X, rp_w = hd ? 212 : NMW_RP_W;
    int32_t kx0 = hd ? 24 : NMW_KB_X0, kw = hd ? 50 : NMW_KB_KW, kg = hd ? 4 : NMW_KB_KG;
    int32_t ky0 = hd ? 48 : NMW_KB_Y0, kh = hd ? 60 : NMW_KB_KH, ky_p = hd ? 66 : NMW_KB_RY;
    int32_t ay = hd ? 326 : 186, ah = hd ? 56 : 36;
    uint32_t i, r, c;

    cv_rrect(lp_x, 0, lp_w, ph, 6, T_SURF, T_BG);
    cv_rrect(rp_x, 0, rp_w, ph, 6, T_SURF, T_BG);
    cv_bg = T_SURF;

    /* Top cycling / status strip */
    if (nm.key) {
        const char *g = nm_group(nm.key - 1u);
        uint32_t n = str_len(g);
        int32_t tw_k = hd ? 32 : 22, tp_k = hd ? 36 : 26, th_k = hd ? 28 : 20;
        for (i = 0; i < n; i++) {
            int32_t x = (hd ? 24 : 10) + tp_k * (int32_t)i;
            char ch[2] = {g[i], 0};
            int typed = i == nm.tap, next = i == (nm.tap + 1u) % n;
            uint16_t f = typed ? T_THEME : T_RAISE;
            cv_rrect(x, hd ? 8 : 4, tw_k, th_k, 4, f, T_SURF);
            cv_text_in(x, (hd ? 8 : 4) + CAP_IN(M, th_k), tw_k, &AF_M, ch, typed ? T_INK : next ? T_ACCENT : T_TEXT, f);
        }
        cv_text_on((hd ? 32 : 14) + tp_k * (int32_t)n, hd ? 12 : 7, &AF_S, "TAP AGAIN: NEXT", T_MID, T_SURF);
    } else {
        cv_text_on(hd ? 24 : 10, hd ? 12 : 7, &AF_S, "TAP KEY TO INSERT  |  PIANO MULTI-TAP", T_MID, T_SURF);
    }
    cv_text_r(lp_x + lp_w - (hd ? 14 : 4), hd ? 12 : 7, &AF_S, nm.num ? "HW:123" : "HW:ABC", T_THEME, T_SURF);

    /* 4 rows x 10 tactile keys across left pane */
    for (r = 0; r < 4u; r++) {
        int32_t ky = ky0 + (int32_t)r * ky_p;
        for (c = 0; c < 10u; c++) {
            int32_t kx = kx0 + (int32_t)c * (kw + kg);
            char ch[2] = {NMW_ROWS[r][c], 0};
            int is_cur_char = nm.cur < nm.len && nm.s[nm.cur] == ch[0];
            uint16_t fill = is_cur_char ? T_THEME : T_RAISE;
            uint16_t ink = is_cur_char ? T_INK : T_TEXT;
            cv_rrect(kx, ky, kw, kh, 5, fill, T_SURF);
            cv_text_in(kx, ky + CAP_IN(M, kh), kw, &AF_M, ch, ink, fill);
        }
    }

    /* Bottom tactile action row */
    for (i = 0; i < 5u; i++) {
        uint16_t fill = (i == 4u && nm.num) ? T_ACCENT : T_KEY;
        const char *lbl = (i == 4u) ? (nm.num ? "ABC" : "123") : ACT_LBL[i];
        cv_rrect(act_x[i], ay, act_w[i], ah, 5, fill, T_SURF);
        cv_text_in(act_x[i], ay + CAP_IN(S, ah), act_w[i], &AF_S, lbl, T_INK, fill);
    }

    /* Right Panel: Quick Symbols + Category / Preset-Bank Helpers + OK/CANCEL */
    {
        int32_t rpx0 = rp_x + (hd ? 14 : 8);
        cv_text_on(rpx0, hd ? 10 : 6, &AF_S, "SYMBOLS", T_THEME, T_SURF);
        for (i = 0; i < 6u; i++) {
            int32_t sw_s = hd ? 56 : 28, sh_s = hd ? 36 : 22, sx_p = hd ? 62 : 32, sy_p = hd ? 42 : 26;
            int32_t sx = rpx0 + (int32_t)(i % 3u) * sx_p;
            int32_t sy = (hd ? 34 : 24) + (int32_t)(i / 3u) * sy_p;
            char ch[2] = {NMW_SYMS[i], 0};
            cv_rrect(sx, sy, sw_s, sh_s, 4, T_RAISE, T_SURF);
            cv_text_in(sx, sy + CAP_IN(M, sh_s), sw_s, &AF_M, ch, T_TEXT, T_RAISE);
        }

        if (nm.kind <= NK_USER_RENAME) {
            cv_text_on(rpx0, hd ? 128 : 82, &AF_S, "CATEGORY", T_THEME, T_SURF);
            for (i = 0; i < 8u; i++) {
                int32_t cw_b = hd ? 88 : 44, ch_b = hd ? 34 : 17, cx_p = hd ? 94 : 48, cy_p = hd ? 40 : 20;
                int32_t cx = rpx0 + (int32_t)(i % 2u) * cx_p;
                int32_t cy = (hd ? 152 : 100) + (int32_t)(i / 2u) * cy_p;
                int on = (i == nm.cat % CAT_N);
                uint16_t fill = on ? T_THEME : T_RAISE;
                cv_rrect(cx, cy, cw_b, ch_b, 4, fill, T_SURF);
                cv_text_in(cx, cy + CAP_IN(S, ch_b), cw_b, &AF_S, NMW_CAT_SHORT[i], on ? T_INK : T_TEXT, fill);
            }
        } else if (nm.kind == NK_SING_EDIT) {
            uint32_t lang = ul_sing_cfg[nm.slot % NTRK].lang % SING_LANG_N;
            int32_t bw_l = hd ? 182 : 92, bh_l = hd ? 36 : 22;
            cv_text_on(rpx0, hd ? 128 : 82, &AF_S, "VOICE LANG", T_THEME, T_SURF);
            cv_rrect(rpx0, hd ? 152 : 100, bw_l, bh_l, 4, T_THEME, T_SURF);
            cv_text_in(rpx0, (hd ? 152 : 100) + CAP_IN(S, bh_l), bw_l, &AF_S,
                       lang == SING_LANG_ES ? "LANG: ESPA" : "LANG: ENGL", T_INK, T_THEME);
            cv_text_on(rpx0, hd ? 202 : 128, &AF_S, "PHRASES", T_MID, T_SURF);
            for (i = 0; i < 4u; i++) {
                int32_t bw_p = hd ? 88 : 44, bh_p = hd ? 34 : 16, bx_p = hd ? 94 : 48, by_p = hd ? 40 : 19;
                int32_t bx = rpx0 + (int32_t)(i % 2u) * bx_p;
                int32_t by = (hd ? 226 : 144) + (int32_t)(i / 2u) * by_p;
                cv_rrect(bx, by, bw_p, bh_p, 4, T_RAISE, T_SURF);
                cv_text_in(bx, by + CAP_IN(S, bh_p), bw_p, &AF_S, NMW_SING_TAGS[i], T_TEXT, T_RAISE);
            }
        } else {
            int32_t bw_r = hd ? 182 : 92, bh_r = hd ? 34 : 20;
            cv_text_on(rpx0, hd ? 128 : 82, &AF_S, "PRESET BANK", T_THEME, T_SURF);
            cv_rrect(rpx0, hd ? 152 : 100, bw_r, bh_r, 4, T_THEME, T_SURF);
            cv_text_in(rpx0, (hd ? 152 : 100) + CAP_IN(S, bh_r), bw_r, &AF_S, "RANDOM", T_INK, T_THEME);
            for (i = 0; i < 6u; i++) {
                int32_t bw_p = hd ? 88 : 44, bh_p = hd ? 34 : 16, bx_p = hd ? 94 : 48, by_p = hd ? 40 : 19;
                int32_t bx = rpx0 + (int32_t)(i % 2u) * bx_p;
                int32_t by = (hd ? 196 : 124) + (int32_t)(i / 2u) * by_p;
                cv_rrect(bx, by, bw_p, bh_p, 4, T_RAISE, T_SURF);
                cv_text_in(bx, by + CAP_IN(S, bh_p), bw_p, &AF_S, NMW_BANK_TAGS[i], T_TEXT, T_RAISE);
            }
        }

        /* Confirm / Cancel */
        {
            int ok = (nm.kind == NK_SING_EDIT || nm.kind == NK_BB_EXPR) ? 1 : !transport_busy();
            uint16_t obg = ok ? T_ACCENT : T_DIM;
            int32_t ok_w = hd ? 90 : 48, esc_x = rpx0 + (hd ? 96 : 52), esc_w = hd ? 88 : 40;
            cv_rrect(rpx0, ay, ok_w, ah, 5, obg, T_SURF);
            cv_text_in(rpx0, ay + CAP_IN(M, ah), ok_w, hd ? &AF_M : &AF_S, "OK", T_INK, obg);
            cv_rrect(esc_x, ay, esc_w, ah, 5, T_RAISE, T_SURF);
            cv_text_in(esc_x, ay + CAP_IN(M, ah), esc_w, hd ? &AF_M : &AF_S, "ESC", T_TEXT, T_RAISE);
        }
    }
}
#endif

static void nm_draw_panel(void)
{
    static const char *const FN[5] = {"F#", "G#", "A#", "C#", "D#"};
    uint32_t i;
#if FELUCCA_UNLEASHED
    uint32_t sw = UI_W;
    if (sw >= 480u) {
        int hd = ul_is_hd();
        uint32_t pan_y = hd ? (uint32_t)ul_head_h() + 100u : NMW_PAN_Y;
        uint32_t fy = (uint32_t)ul_foot_y();
        uint32_t ph = fy > pan_y + (hd ? 6u : 2u) ? fy - pan_y - (hd ? 6u : 2u) : 230u;
        uint32_t slice_h = CV_MAX / sw, y0 = 0u;
        if (!slice_h) slice_h = 1u;
        if (slice_h > 124u) slice_h = 124u;
        while (y0 < ph) {
            uint32_t sh = (ph - y0) > slice_h ? slice_h : (ph - y0);
            cv_begin(sw, sh, T_BG);
            cv_oy = -(int32_t)y0;
            nm_draw_panel_wide_body((int32_t)ph);
            cv_oy = 0;
            cv_blit(0, pan_y + y0);
            y0 += sh;
        }
        return;
    }
#endif

    cv_begin(240, H_GRAPH, T_BG);
    cv_rrect(3, 0, 234, H_GRAPH, 5, T_SURF, T_BG);
    cv_bg = T_SURF;
    if (nm.key) {
        const char *g = nm_group(nm.key - 1u);
        uint32_t n = str_len(g);
        for (i = 0; i < n; i++) {
            int32_t x = 10 + 26 * (int32_t)i;
            char c[2] = {g[i], 0};
            int typed = i == nm.tap, next = i == (nm.tap + 1u) % n;
            uint16_t f = typed ? T_THEME : T_RAISE;
            cv_rrect(x, 4, 22, 22, 4, f, T_SURF);
            GFX_HOOK_ALIGN(x, 4, x + 22, 26, AL_HV, "name cycling letter in its cell");
            cv_text_in(x, 4 + CAP_IN(M, 22), 22, &AF_M, c, typed ? T_INK : next ? T_ACCENT : T_TEXT, f);
        }
        cv_text_on(14 + 26 * (int32_t)n, 8, &AF_S, "TAP AGAIN: NEXT", T_MID, T_SURF);
    } else {
        cv_text_on(10, 8, &AF_S, nm.num ? "ONE TAP, ONE CHARACTER" : "TAP AGAIN: NEXT LETTER", T_MID, T_SURF);
    }
    cv_text_r(230, 8, &AF_S, nm.num ? "123" : "ABC", T_THEME, T_SURF);
    GFX_HOOK_ALIGN(3, 0, 237, 0, AL_H | AL_CELLS | AL_N(8), "name keys' row in the panel");
    for (i = 0; i < 16u; i++) {
        int32_t x = 9 + 28 * (int32_t)(i % 8u), y = i < 8u ? 31 : 54;
        int act = nm.key == i + 1u;
        uint16_t f = act ? T_THEME : T_RAISE;
        const char *g = nm_group(i);
        cv_rrect(x, y, 26, 20, 4, f, T_SURF);
        GFX_HOOK_ALIGN(x, y, x + 26, y + 20, AL_HV, "name white key letters centred");
        cv_text_in(x, y + CAP_IN(S, 20), 26, &AF_S, g, act ? T_INK : T_TEXT, f);
    }
    for (i = 0; i < 5u; i++) {
        int32_t x = 9 + 45 * (int32_t)i, y = 80;
        if (!i)
            GFX_HOOK_ALIGN(3, 0, 237, 0, AL_H | AL_CELLS | AL_N(5), "name keys' row in the panel");
        cv_rrect(x, y, 42, 36, 4, T_KEY, T_SURF);
        GFX_HOOK_ALIGN(0, y, 0, y + 36, AL_V | AL_N(2), "name black key name + use centred up/down");
        GFX_HOOK_ALIGN(x, 0, x + 42, 0, AL_H | AL_PASS, "name black key name / use centred across");
        cv_text_in(x, y + 2, 42, &AF_S, FN[i], T_INK, T_KEY);
        GFX_HOOK_ALIGN(x, 0, x + 42, 0, AL_H | AL_PASS, "name black key name / use centred across");
        if (i == NB_LEFT || i == NB_RIGHT)
            cv_icon_in(x, y + 20, 42, 0, 12, i == NB_LEFT ? ICON_X_LEFT : ICON_X_RIGHT, T_INK, T_KEY);
        else
            cv_text_in(x, y + 18, 42, &AF_S, i == NB_SPACE ? "SPACE" : i == NB_DEL ? "DEL" : nm.num ? "ABC" : "123",
                      T_INK, T_KEY);
    }
    cv_blit(0, Y_GRAPH);
}
static void nm_draw_foot(void)
{
    khint_t a[3], b[3];
    int ok = (nm.kind == NK_SING_EDIT || nm.kind == NK_BB_EXPR) ? 1 : !transport_busy();
    a[0] = (khint_t){KC_OCTUP, (nm.kind == NK_SING_EDIT || nm.kind == NK_BB_EXPR) ? "APPLY" : (nm.kind == NK_USER_SAVE || nm.kind == NK_PROJ_SAVE ? "SAVE" : "RENAME")};
    a[1] = (khint_t){KC_OCTDN, "CANCEL"};
    a[2] = (khint_t){KC_K3, nm.kind == NK_SING_EDIT ? "LANG" : (nm.kind == NK_BB_EXPR ? "PRESET" : (nm.kind <= NK_USER_RENAME ? "CATEGORY" : "RANDOM"))};
    b[0] = (khint_t){KC_K1, "MOVE"};
    b[1] = (khint_t){KC_K2, "CHAR"};
    b[2] = (khint_t){KC_KEYS, "TYPE"};
#if FELUCCA_UNLEASHED
    {
        uint32_t sw = UI_W;
        if (sw >= 480u) {
            int hd = ul_is_hd();
            uint32_t fh = (uint32_t)ul_foot_h();
            uint32_t fy = (uint32_t)ul_foot_y();
            int32_t pad = hd ? 16 : 10;
            cv_begin(sw, fh, T_BG);
            cv_key_row(pad, (int32_t)sw - pad, hd ? 6 : 2, a, 3, ok ? 7u : 6u, T_BG);
            cv_key_row(pad, (int32_t)sw - pad, hd ? 32 : 21, b, 3, 7u, T_BG);
            cv_blit(0, fy);
            return;
        }
    }
#endif
    cv_begin(240, H_FOOT, T_BG);
    cv_key_row(8, 232, 2, a, 3, ok ? 7u : 6u, T_BG);
    cv_key_row(8, 232, 21, b, 3, 7u, T_BG);
    cv_blit(0, Y_FOOT);
}

static int name_touch(uint32_t kind, int32_t x, int32_t y)
{
#if FELUCCA_UNLEASHED
    static const int32_t ACT_X_480[5] = {10, 80, 168, 238, 308};
    static const int32_t ACT_W_480[5] = {66, 84, 66, 66, 50};
    static const int32_t ACT_X_800[5] = {24, 129, 274, 379, 480};
    static const int32_t ACT_W_800[5] = {100, 140, 100, 96, 80};
    static const uint32_t ACT_FN[5] = {NB_LEFT, NB_SPACE, NB_RIGHT, NB_DEL, NB_MODE};
    uint32_t sw = UI_W;
    uint32_t sh = UI_H;
    uint32_t fy = (uint32_t)ul_foot_y();
    uint32_t cap = nm_cap();
    int hd = ul_is_hd();
    int32_t field_y = hd ? (int32_t)ul_head_h() + 6 : NMW_FIELD_Y;
    int32_t field_h = hd ? 88 : NMW_FIELD_H;
    int32_t pan_y = hd ? (int32_t)ul_head_h() + 100 : NMW_PAN_Y;
    const int32_t *act_x = hd ? ACT_X_800 : ACT_X_480;
    const int32_t *act_w = hd ? ACT_W_800 : ACT_W_480;
    int32_t kx0 = hd ? 24 : NMW_KB_X0, kw = hd ? 50 : NMW_KB_KW, kg = hd ? 4 : NMW_KB_KG;
    int32_t ky0 = hd ? 48 : NMW_KB_Y0, kh = hd ? 60 : NMW_KB_KH, ky_p = hd ? 66 : NMW_KB_RY;
    int32_t ay = hd ? 326 : 186, ah = hd ? 56 : 36;
    int32_t rp_x = hd ? 576 : NMW_RP_X, rpx0 = rp_x + (hd ? 14 : 8);
    int32_t ry;
    uint32_t i, r, c;
    if (!name_on() || sw < 480u)
        return 0;
    if (kind != 0u)
        return 1;
    if (x < 0 || x >= (int32_t)sw || y < 0 || y >= (int32_t)sh)
        return 0;

    /* Field Header & Cursor Cells */
    if (y >= field_y && y < field_y + field_h) {
        int32_t fy_rel = y - field_y;
        int32_t cy_c = hd ? 38 : 22, ch_c = hd ? 40 : 30;
        if (fy_rel >= cy_c && fy_rel < cy_c + ch_c) {
            uint32_t vis_n = hd ? ((cap > NM_LEN) ? 24u : NM_LEN) : ((cap > NM_LEN) ? 16u : NM_LEN);
            uint32_t view = 0u;
            int32_t x0 = hd ? 24 : 12;
            int32_t cw = hd ? ((cap > NM_LEN) ? 27 : 32) : ((cap > NM_LEN) ? 26 : 27);
            int32_t pitch = hd ? ((cap > NM_LEN) ? 30 : 36) : ((cap > NM_LEN) ? 28 : 29);
            if (cap > vis_n && nm.cur > vis_n - 3u) {
                view = nm.cur - (vis_n - 3u);
                if (view + vis_n > cap) view = cap - vis_n;
            }
            for (i = 0; i < vis_n; i++) {
                int32_t cx = x0 + (int32_t)i * pitch;
                if (x >= cx && x < cx + cw) {
                    nm_commit();
                    nm.cur = (uint8_t)clamp((int32_t)(view + i), 0, nm.len);
                    ui.force = 1;
                    return 1;
                }
            }
            if (cap == NM_LEN) {
                int32_t bx0 = hd ? 484 : 366, bw = hd ? 92 : 32, bp = hd ? 100 : 36;
                if (x >= bx0 && x < bx0 + bw) {
                    nm_commit();
                    nm.s[0] = 0;
                    nm.len = nm.cur = 0;
                    ui.force = 1;
                    return 1;
                }
                if (x >= bx0 + bp && x < bx0 + bp + bw) {
                    nm_do(NB_SPACE);
                    ui.force = 1;
                    return 1;
                }
                if (x >= bx0 + bp * 2 && x < bx0 + bp * 2 + bw) {
                    nm_do(NB_DEL);
                    ui.force = 1;
                    return 1;
                }
            }
        }
        return 1;
    }

    /* Footer OK / Cancel */
    if (y >= (int32_t)fy) {
        int32_t third = (int32_t)sw / 3;
        if (x < third)
            name_ok();
        else if (x < third * 2)
            name_close();
        else
            nm_knob(2u, 1);
        ui.force = 1;
        return 1;
    }

    /* Main Keyboard + Right Panel */
    ry = y - pan_y;
    if (ry < 0)
        return 1;

    /* 4 rows x 10 tactile keys */
    for (r = 0; r < 4u; r++) {
        int32_t ky = ky0 + (int32_t)r * ky_p;
        if (ry >= ky && ry < ky + kh) {
            for (c = 0; c < 10u; c++) {
                int32_t kx = kx0 + (int32_t)c * (kw + kg);
                if (x >= kx && x < kx + kw) {
                    nm_commit();
                    if (nm_insert(NMW_ROWS[r][c]))
                        nm.cur++;
                    ui.force = 1;
                    return 1;
                }
            }
        }
    }

    /* Bottom action row */
    if (ry >= ay && ry < ay + ah) {
        int32_t ok_w = hd ? 90 : 48, esc_x = rpx0 + (hd ? 96 : 52), esc_w = hd ? 88 : 40;
        for (i = 0; i < 5u; i++) {
            if (x >= act_x[i] && x < act_x[i] + act_w[i]) {
                nm_do(ACT_FN[i]);
                ui.force = 1;
                return 1;
            }
        }
        if (x >= rpx0 && x < rpx0 + ok_w) {
            name_ok();
            ui.force = 1;
            return 1;
        }
        if (x >= esc_x && x < esc_x + esc_w) {
            name_close();
            ui.force = 1;
            return 1;
        }
    }

    /* Right Panel Symbols */
    for (i = 0; i < 6u; i++) {
        int32_t sw_s = hd ? 56 : 28, sh_s = hd ? 36 : 22, sx_p = hd ? 62 : 32, sy_p = hd ? 42 : 26;
        int32_t sx = rpx0 + (int32_t)(i % 3u) * sx_p;
        int32_t sy = (hd ? 34 : 24) + (int32_t)(i / 3u) * sy_p;
        if (x >= sx && x < sx + sw_s && ry >= sy && ry < sy + sh_s) {
            nm_commit();
            if (nm_insert(NMW_SYMS[i]))
                nm.cur++;
            ui.force = 1;
            return 1;
        }
    }

    /* Right Panel Category / Preset Bank / Sing */
    if (nm.kind <= NK_USER_RENAME) {
        for (i = 0; i < 8u; i++) {
            int32_t cw_b = hd ? 88 : 44, ch_b = hd ? 34 : 17, cx_p = hd ? 94 : 48, cy_p = hd ? 40 : 20;
            int32_t cx = rpx0 + (int32_t)(i % 2u) * cx_p;
            int32_t cy = (hd ? 152 : 100) + (int32_t)(i / 2u) * cy_p;
            if (x >= cx && x < cx + cw_b && ry >= cy && ry < cy + ch_b) {
                nm.cat = (uint8_t)i;
                ui.force = 1;
                return 1;
            }
        }
    } else if (nm.kind == NK_SING_EDIT) {
        int32_t bw_l = hd ? 182 : 92, bh_l = hd ? 36 : 22;
        if (x >= rpx0 && x < rpx0 + bw_l && ry >= (hd ? 152 : 100) && ry < (hd ? 152 : 100) + bh_l) {
            nm_knob(2u, 1);
            ui.force = 1;
            return 1;
        }
        for (i = 0; i < 4u; i++) {
            int32_t bw_p = hd ? 88 : 44, bh_p = hd ? 34 : 16, bx_p = hd ? 94 : 48, by_p = hd ? 40 : 19;
            int32_t bx = rpx0 + (int32_t)(i % 2u) * bx_p;
            int32_t by = (hd ? 226 : 144) + (int32_t)(i / 2u) * by_p;
            if (x >= bx && x < bx + bw_p && ry >= by && ry < by + bh_p) {
                nm_commit();
                str_cpy(nm.s, NMW_SING_TAGS[i], sizeof nm.s);
                nm.len = nm.cur = (uint8_t)str_len(nm.s);
                ui.force = 1;
                return 1;
            }
        }
    } else {
        int32_t bw_r = hd ? 182 : 92, bh_r = hd ? 34 : 20;
        if (x >= rpx0 && x < rpx0 + bw_r && ry >= (hd ? 152 : 100) && ry < (hd ? 152 : 100) + bh_r) {
            nm_random();
            ui.force = 1;
            return 1;
        }
        for (i = 0; i < 6u; i++) {
            int32_t bw_p = hd ? 88 : 44, bh_p = hd ? 34 : 16, bx_p = hd ? 94 : 48, by_p = hd ? 40 : 19;
            int32_t bx = rpx0 + (int32_t)(i % 2u) * bx_p;
            int32_t by = (hd ? 196 : 124) + (int32_t)(i / 2u) * by_p;
            if (x >= bx && x < bx + bw_p && ry >= by && ry < by + bh_p) {
                nm_commit();
                str_cpy(nm.s, NMW_BANK_TAGS[i], sizeof nm.s);
                nm.len = nm.cur = (uint8_t)str_len(nm.s);
                ui.force = 1;
                return 1;
            }
        }
    }
    return 1;
#else
    (void)kind; (void)x; (void)y;
    return 0;
#endif
}

static void name_draw(void)
{
    uint8_t st[8] = {nm.kind, nm.slot, nm.len, nm.cur, nm.num, nm.key, nm.tap, nm.cat};
    uint32_t sw = UI_W;
    uint32_t sh = UI_H;
    uint32_t sig = fnv(fnv(2166136261u, st, sizeof st), nm.s, sizeof nm.s) + ux.gen * 7919u +
                   (uint32_t)transport_busy() * 104729u + sw * 65537u + sh * 257u;
#if FELUCCA_UNLEASHED
    if (nm.kind == NK_SING_EDIT)
        sig += (uint32_t)ul_sing_cfg[nm.slot % NTRK].lang * 997u;
#endif
    if (ui.force) {
        draw_frame();
        if (FELUCCA_UNLEASHED && sw >= 480u) {
            uint32_t hh = (uint32_t)ul_head_h();
            lcd_fill(0, hh, sw, sh - hh, T_BG);
        }
        nm.sig = ~sig;
    }
    draw_head();
    if (sig != nm.sig) {
        nm.sig = sig;
        nm_draw_field();
        nm_draw_panel();
        nm_draw_foot();
    }
    if (ui.msg_t && !--ui.msg_t && ui.msg2[0]) {
        str_cpy(ui.msg, ui.msg2, sizeof ui.msg);
        ui.msg2[0] = 0;
        ui.msg_t = 60;
    }
    if (ui.bpm_t)
        ui.bpm_t--;
    ui.force = 0;
}
