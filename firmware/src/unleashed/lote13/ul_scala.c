/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 * Lote L6 (v0.38): Standard Huygens-Fokker Scala (.scl) microtuning importer & exporter.
 * Stores up to UL_SCALA_SLOTS (16) external .scl tunings in .pool SRAM, loaded via
 * SYNC ALL (/data/tunings/<name>.scl) or FILES > TUNE > LOAD.
 */
#ifndef UNLEASHED_UL_SCALA_C
#define UNLEASHED_UL_SCALA_C

#if defined(__PI32V2__)
#define UL_SCALA_SLOTS   16u
#define UL_SCALA_MAX_DEG 32u
#else
#define UL_SCALA_SLOTS   32u
#define UL_SCALA_MAX_DEG 72u
#endif
#define UL_KBM_SLOTS     16u
#define UL_KBM_MAX_MAP   64u

typedef struct {
    uint8_t  valid;
    uint8_t  count;
    uint8_t  rsv[2];
    char     name[16];
    int32_t  pitch[UL_SCALA_MAX_DEG + 1u]; /* 1/10000 semitone (= 0.01 cents); pitch[0]=0, pitch[count]=period */
} ul_scala_scale_t;

typedef struct {
    uint8_t  valid;
    uint8_t  map_size;    /* 0 = 1:1 chromatic scale degree mapping */
    uint8_t  first_note;  /* lowest mapped MIDI note (default 0) */
    uint8_t  last_note;   /* highest mapped MIDI note (default 127) */
    uint8_t  mid_note;    /* MIDI note assigned to scale degree 0 (default 60) */
    uint8_t  ref_note;    /* reference MIDI note anchored to ref_hz (default 69) */
    uint8_t  formal_oct;  /* formal scale degree period per map cycle (0 => scale->count) */
    uint8_t  rsv;
    char     name[16];
    int32_t  ref_abs_c100; /* absolute MIDI pitch of ref_note * 10000 in 0.01c relative to A4=440Hz (690000) */
    int16_t  map[UL_KBM_MAX_MAP]; /* >= 0: scale degree index; -1: unmapped ('x') */
} ul_kbm_map_t;

static ul_scala_scale_t ul_scala_bank[UL_SCALA_SLOTS] __attribute__((section(".pool")));
static uint32_t         ul_scala_hashes[UL_SCALA_SLOTS] __attribute__((section(".pool")));
static uint8_t          ul_scala_cnt;

static ul_kbm_map_t     ul_kbm_bank[UL_KBM_SLOTS] __attribute__((section(".pool")));
static uint32_t         ul_kbm_hashes[UL_KBM_SLOTS] __attribute__((section(".pool")));
static uint8_t          ul_kbm_cnt;
static uint8_t          ul_kbm_sel[NTRK]; /* 0 = Linear 1:1 (default), 1..UL_KBM_SLOTS = ul_kbm_bank[sel - 1] */

/* Portable ODDSound MTS-ESP client hook (zero platform headers in firmware/src/).
 * DAW host wrapper populates ul_mts_esp_retune_c10[0..127] (0.1c offset from 12-TET). */
static volatile uint8_t ul_mts_esp_active = 0u;
static volatile int32_t ul_mts_esp_retune_c10[128];

static inline void ul_mts_esp_clear(void)
{
    ul_mts_esp_active = 0u;
    for (uint32_t i = 0u; i < 128u; i++) ul_mts_esp_retune_c10[i] = 0;
}

static inline void ul_mts_esp_set_note(uint32_t note, int32_t c10)
{
    if (note < 128u) ul_mts_esp_retune_c10[note] = c10;
}

static inline void ul_mts_esp_set_active(int active)
{
    ul_mts_esp_active = active ? 1u : 0u;
}

static uint32_t ul_scala_fnv(const ul_scala_scale_t *s)
{
    uint32_t h = 2166136261u, i;
    h = (h ^ (uint32_t)s->count) * 16777619u;
    for (i = 0; i <= (uint32_t)s->count; i++) {
        uint32_t v = (uint32_t)s->pitch[i];
        h = (h ^ (v & 0xFFu)) * 16777619u;
        h = (h ^ ((v >> 8) & 0xFFu)) * 16777619u;
        h = (h ^ ((v >> 16) & 0xFFu)) * 16777619u;
        h = (h ^ ((v >> 24) & 0xFFu)) * 16777619u;
    }
    return h ? h : 1u;
}

static void ul_scala_make_name(char dst[16], const char *src, const char *fallback)
{
    const char *p = (src && src[0]) ? src : (fallback && fallback[0] ? fallback : "SCALA");
    uint32_t i = 0;
    while (*p == ' ' || *p == '\t') p++;
    if (!*p) p = (fallback && fallback[0]) ? fallback : "SCALA";
    while (p[i] && p[i] != '\r' && p[i] != '\n' && i < 15u) {
        char ch = p[i];
        if (ch == '.' && fallback == p) break; /* strip .scl extension when using filename */
        dst[i++] = (ch >= 32 && ch < 127) ? ch : '_';
    }
    while (i > 0u && dst[i - 1u] == ' ') i--;
    dst[i] = 0;
    if (!dst[0]) {
        dst[0] = 'S'; dst[1] = 'C'; dst[2] = 'L'; dst[3] = 0;
    }
}

static int ul_scala_next_line(const uint8_t *buf, uint32_t bytes, uint32_t *pos,
                              char *line, uint32_t cap, int allow_empty)
{
    while (*pos < bytes) {
        uint32_t start = *pos, len = 0, first_nb = 0;
        while (*pos < bytes && buf[*pos] != '\n' && buf[*pos] != '\r') (*pos)++;
        len = *pos - start;
        if (*pos < bytes && buf[*pos] == '\r') (*pos)++;
        if (*pos < bytes && buf[*pos] == '\n') (*pos)++;
        while (first_nb < len && (buf[start + first_nb] == ' ' || buf[start + first_nb] == '\t'))
            first_nb++;
        if (first_nb < len && buf[start + first_nb] == '!')
            continue; /* comment line */
        if (!allow_empty && first_nb >= len)
            continue;
        {
            uint32_t cp = len < cap - 1u ? len : cap - 1u;
            memcpy(line, buf + start, cp);
            line[cp] = 0;
        }
        return 1;
    }
    return 0;
}

static int ul_scala_parse_value(const char *s, int32_t *out_c100)
{
    uint32_t i = 0, has_dot = 0, has_slash = 0, slash_pos = 0;
    char tok[48];
    uint32_t tlen = 0;
    while (s[i] == ' ' || s[i] == '\t') i++;
    while (s[i] && s[i] != ' ' && s[i] != '\t' && s[i] != '!' && tlen < sizeof(tok) - 1u) {
        if (s[i] == '.') has_dot = 1u;
        if (s[i] == '/' && !has_slash) { has_slash = 1u; slash_pos = tlen; }
        tok[tlen++] = s[i++];
    }
    tok[tlen] = 0;
    if (tlen == 0u) return 0;

    if (has_dot) {
        /* Decimal cents: e.g. "701.955", "-5.0", "1200." */
        double neg = 1.0, val = 0.0, frac = 0.0, div = 1.0;
        uint32_t j = 0, in_frac = 0, digits = 0;
        if (tok[j] == '-') { neg = -1.0; j++; }
        else if (tok[j] == '+') j++;
        for (; j < tlen; j++) {
            char c = tok[j];
            if (c == '.') {
                if (in_frac) return 0;
                in_frac = 1u;
                continue;
            }
            if (c < '0' || c > '9') return 0;
            digits++;
            if (!in_frac) val = val * 10.0 + (double)(c - '0');
            else {
                div *= 10.0;
                frac += (double)(c - '0') / div;
            }
        }
        if (!digits) return 0;
        double c100 = neg * (val + frac) * 100.0;
        *out_c100 = (int32_t)(c100 >= 0.0 ? (c100 + 0.5) : (c100 - 0.5));
        return 1;
    }

    if (has_slash) {
        /* Frequency ratio p/q */
        uint32_t num = 0u, den = 0u, j;
        if (slash_pos == 0u || slash_pos + 1u >= tlen) return 0;
        for (j = 0; j < slash_pos; j++) {
            if (tok[j] < '0' || tok[j] > '9') return 0;
            num = num * 10u + (uint32_t)(tok[j] - '0');
        }
        for (j = slash_pos + 1u; j < tlen; j++) {
            if (tok[j] < '0' || tok[j] > '9') return 0;
            den = den * 10u + (uint32_t)(tok[j] - '0');
        }
        if (num == 0u || den == 0u) return 0;
        double c100 = 120000.0 * log2((double)num / (double)den);
        *out_c100 = (int32_t)(c100 >= 0.0 ? (c100 + 0.5) : (c100 - 0.5));
        return 1;
    }

    /* Integer ratio (k/1) */
    {
        uint32_t num = 0u, j;
        for (j = 0; j < tlen; j++) {
            if (tok[j] < '0' || tok[j] > '9') return 0;
            num = num * 10u + (uint32_t)(tok[j] - '0');
        }
        if (num == 0u) return 0;
        double c100 = 120000.0 * log2((double)num);
        *out_c100 = (int32_t)(c100 >= 0.0 ? (c100 + 0.5) : (c100 - 0.5));
        return 1;
    }
}

static int ul_scala_parse(const uint8_t *buf, uint32_t bytes, const char *filename, ul_scala_scale_t *out)
{
    char line[128];
    uint32_t pos = 0u, i = 0u;
    int32_t cnt = 0;
    if (!buf || !bytes || !out) return 0;
    memset(out, 0, sizeof *out);

    if (!ul_scala_next_line(buf, bytes, &pos, line, sizeof line, 1)) return 0;
    ul_scala_make_name(out->name, line, filename);

    {
        char cnt_line[64];
        const char *p;
        if (!ul_scala_next_line(buf, bytes, &pos, cnt_line, sizeof cnt_line, 0)) return 0;
        p = cnt_line;
        while (*p == ' ' || *p == '\t') p++;
        if (*p < '0' || *p > '9') return 0;
        while (*p >= '0' && *p <= '9') {
            cnt = cnt * 10 + (*p - '0');
            if (cnt > (int32_t)UL_SCALA_MAX_DEG) break;
            p++;
        }
    }
    if (cnt < 1 || cnt > (int32_t)UL_SCALA_MAX_DEG) return 0;

    out->count = (uint8_t)cnt;
    out->pitch[0] = 0;
    for (i = 1u; i <= (uint32_t)cnt; i++) {
        int32_t v = 0;
        if (!ul_scala_next_line(buf, bytes, &pos, line, sizeof line, 0)) return 0;
        if (!ul_scala_parse_value(line, &v)) return 0;
        out->pitch[i] = v;
    }
    if (out->pitch[cnt] <= 0) return 0; /* non-positive period invalid */
    out->valid = 1u;
    return 1;
}

static int ul_scala_import_dedup(const uint8_t *buf, uint32_t bytes, const char *filename, uint8_t *out_slot)
{
    ul_scala_scale_t s;
    uint32_t sig, i;
    if (!ul_scala_parse(buf, bytes, filename, &s)) return -1;
    sig = ul_scala_fnv(&s);
    for (i = 0u; i < ul_scala_cnt && i < UL_SCALA_SLOTS; i++) {
        if (ul_scala_hashes[i] == sig && ul_scala_bank[i].valid &&
            ul_scala_bank[i].count == s.count) {
            if (out_slot) *out_slot = (uint8_t)i;
            return 0;
        }
    }
    if (ul_scala_cnt >= UL_SCALA_SLOTS) return -1;
    i = ul_scala_cnt++;
    ul_scala_bank[i] = s;
    ul_scala_hashes[i] = sig;
    if (out_slot) *out_slot = (uint8_t)i;
    return 1;
}

static uint32_t ul_scala_count(void)
{
    return (uint32_t)ul_scala_cnt;
}

static const char *ul_scala_name(uint32_t slot)
{
    if (slot < ul_scala_cnt && ul_scala_bank[slot].valid)
        return ul_scala_bank[slot].name;
    return "EMPTY";
}

static int32_t ul_scala_pitch_c10(uint32_t slot, int32_t root, int32_t trans, uint8_t note)
{
    const ul_scala_scale_t *s;
    int32_t d, cnt, cyc, idx, target_c100, eq_c100;
    if (slot >= ul_scala_cnt || !ul_scala_bank[slot].valid || !ul_scala_bank[slot].count)
        return 0;
    s = &ul_scala_bank[slot];
    d = (int32_t)note - 60 - root - trans;
    cnt = (int32_t)s->count;
    cyc = d >= 0 ? (d / cnt) : -((-d + cnt - 1) / cnt);
    idx = d - cyc * cnt;
    target_c100 = (60 + root + trans) * 10000 + cyc * s->pitch[cnt] + s->pitch[idx];
    eq_c100 = (int32_t)note * 10000;
    return (target_c100 - eq_c100) / 10; /* tenths of a cent */
}

static uint32_t ul_kbm_fnv(const ul_kbm_map_t *m)
{
    uint32_t h = 2166136261u, i;
    h = (h ^ m->map_size) * 16777619u;
    h = (h ^ m->first_note) * 16777619u;
    h = (h ^ m->last_note) * 16777619u;
    h = (h ^ m->mid_note) * 16777619u;
    h = (h ^ m->ref_note) * 16777619u;
    h = (h ^ m->formal_oct) * 16777619u;
    {
        uint32_t r = (uint32_t)m->ref_abs_c100;
        h = (h ^ (r & 0xFFu)) * 16777619u;
        h = (h ^ ((r >> 8) & 0xFFu)) * 16777619u;
        h = (h ^ ((r >> 16) & 0xFFu)) * 16777619u;
        h = (h ^ ((r >> 24) & 0xFFu)) * 16777619u;
    }
    for (i = 0u; i < (uint32_t)m->map_size && i < UL_KBM_MAX_MAP; i++) {
        uint16_t v = (uint16_t)m->map[i];
        h = (h ^ (v & 0xFFu)) * 16777619u;
        h = (h ^ ((v >> 8) & 0xFFu)) * 16777619u;
    }
    return h ? h : 1u;
}

static int ul_kbm_parse_int(const char *line, int32_t *out, int *is_x)
{
    const char *p = line;
    int neg = 0, digits = 0;
    int32_t v = 0;
    while (*p == ' ' || *p == '\t') p++;
    if (is_x && (*p == 'x' || *p == 'X')) {
        *is_x = 1;
        return 1;
    }
    if (is_x) *is_x = 0;
    if (*p == '-') { neg = 1; p++; }
    else if (*p == '+') p++;
    while (*p >= '0' && *p <= '9') {
        v = v * 10 + (*p - '0');
        digits = 1;
        p++;
    }
    if (!digits) return 0;
    *out = neg ? -v : v;
    return 1;
}

static int ul_kbm_parse_hz(const char *line, double *out_hz)
{
    const char *p = line;
    double val = 0.0, frac = 0.0, div = 1.0;
    int in_frac = 0, digits = 0;
    while (*p == ' ' || *p == '\t') p++;
    while ((*p >= '0' && *p <= '9') || (*p == '.' && !in_frac)) {
        if (*p == '.') { in_frac = 1; p++; continue; }
        digits = 1;
        if (!in_frac) val = val * 10.0 + (double)(*p - '0');
        else { div *= 10.0; frac += (double)(*p - '0') / div; }
        p++;
    }
    if (!digits) return 0;
    val += frac;
    if (val < 1.0 || val > 100000.0) return 0;
    *out_hz = val;
    return 1;
}

static int ul_kbm_parse(const uint8_t *buf, uint32_t bytes, const char *filename, ul_kbm_map_t *out)
{
    char line[128];
    uint32_t pos = 0u, i = 0u;
    int32_t vals[7];
    double ref_hz = 440.0;
    if (!buf || !bytes || !out) return 0;
    memset(out, 0, sizeof *out);
    ul_scala_make_name(out->name, filename, filename);

    for (i = 0u; i < 7u; i++) {
        if (!ul_scala_next_line(buf, bytes, &pos, line, sizeof line, 0))
            return 0;
        if (i == 5u) {
            if (!ul_kbm_parse_hz(line, &ref_hz))
                return 0;
        } else {
            int is_x = 0;
            if (!ul_kbm_parse_int(line, &vals[i], &is_x) || is_x)
                return 0;
        }
    }
    if (vals[0] < 0 || vals[0] > (int32_t)UL_KBM_MAX_MAP) return 0;
    if (vals[1] < 0 || vals[1] > 127 || vals[2] < vals[1] || vals[2] > 127) return 0;
    if (vals[3] < 0 || vals[3] > 127 || vals[4] < 0 || vals[4] > 127) return 0;
    if (vals[6] < 0 || vals[6] > (int32_t)UL_SCALA_MAX_DEG) return 0;

    out->map_size   = (uint8_t)vals[0];
    out->first_note = (uint8_t)vals[1];
    out->last_note  = (uint8_t)vals[2];
    out->mid_note   = (uint8_t)vals[3];
    out->ref_note   = (uint8_t)vals[4];
    out->formal_oct = (uint8_t)vals[6];
    {
        double abs_c100 = 690000.0 + 120000.0 * log2(ref_hz / 440.0);
        out->ref_abs_c100 = (int32_t)(abs_c100 >= 0.0 ? (abs_c100 + 0.5) : (abs_c100 - 0.5));
    }
    for (i = 0u; i < (uint32_t)out->map_size; i++) {
        int32_t deg = 0;
        int is_x = 0;
        if (!ul_scala_next_line(buf, bytes, &pos, line, sizeof line, 0)) {
            out->map[i] = -1;
            continue;
        }
        if (!ul_kbm_parse_int(line, &deg, &is_x)) return 0;
        if (is_x) {
            out->map[i] = (int16_t)-1;
        } else {
            int32_t mx = (int32_t)(UL_SCALA_MAX_DEG * 4u);
            out->map[i] = (int16_t)(deg < 0 ? 0 : (deg > mx ? mx : deg));
        }
    }
    out->valid = 1u;
    return 1;
}

static int ul_kbm_import_dedup(const uint8_t *buf, uint32_t bytes, const char *filename, uint8_t *out_slot)
{
    ul_kbm_map_t m;
    uint32_t sig, i;
    if (!ul_kbm_parse(buf, bytes, filename, &m)) return -1;
    sig = ul_kbm_fnv(&m);
    for (i = 0u; i < ul_kbm_cnt && i < UL_KBM_SLOTS; i++) {
        if (ul_kbm_hashes[i] == sig && ul_kbm_bank[i].valid &&
            ul_kbm_bank[i].map_size == m.map_size) {
            if (out_slot) *out_slot = (uint8_t)i;
            return 0;
        }
    }
    if (ul_kbm_cnt >= UL_KBM_SLOTS) return -1;
    i = ul_kbm_cnt++;
    ul_kbm_bank[i] = m;
    ul_kbm_hashes[i] = sig;
    if (out_slot) *out_slot = (uint8_t)i;
    return 1;
}

static uint32_t ul_kbm_count(void) { return (uint32_t)ul_kbm_cnt; }

static const char *ul_kbm_name(uint32_t slot)
{
    if (slot < ul_kbm_cnt && ul_kbm_bank[slot].valid)
        return ul_kbm_bank[slot].name;
    return "LINEAR";
}

static int32_t ul_kbm_scale_eval(const ul_scala_scale_t *s, int32_t deg)
{
    int32_t cnt = s ? (int32_t)s->count : 12;
    int32_t period = s ? s->pitch[cnt] : 120000;
    int32_t cyc = deg >= 0 ? (deg / cnt) : -((-deg + cnt - 1) / cnt);
    int32_t idx = deg - cyc * cnt;
    int32_t p = s ? s->pitch[idx] : (idx * 10000);
    return cyc * period + p;
}

static int ul_kbm_note_to_deg(const ul_kbm_map_t *kbm, int32_t scale_cnt, int32_t midi_n, int32_t *out_deg)
{
    if (midi_n < (int32_t)kbm->first_note || midi_n > (int32_t)kbm->last_note)
        return 0;
    if (kbm->map_size == 0u) {
        *out_deg = midi_n - (int32_t)kbm->mid_note;
        return 1;
    }
    {
        int32_t d = midi_n - (int32_t)kbm->mid_note;
        int32_t msz = (int32_t)kbm->map_size;
        int32_t wrap = d >= 0 ? (d / msz) : -((-d + msz - 1) / msz);
        int32_t mi = d - wrap * msz;
        int32_t entry = (int32_t)kbm->map[mi];
        int32_t fo = kbm->formal_oct ? (int32_t)kbm->formal_oct : scale_cnt;
        if (entry < 0) return 0;
        *out_deg = wrap * fo + entry;
        return 1;
    }
}

static int32_t ul_scala_kbm_pitch_c10(uint32_t ti, int32_t scala_slot, int32_t root, int32_t trans,
                                      uint8_t note, int *out_mapped)
{
    const ul_scala_scale_t *s = (scala_slot >= 0 && (uint32_t)scala_slot < ul_scala_cnt && ul_scala_bank[scala_slot].valid)
                              ? &ul_scala_bank[scala_slot] : 0;
    uint32_t ksel = ul_kbm_sel[ti % NTRK];
    if (out_mapped) *out_mapped = 1;
    if (!ksel || ksel > ul_kbm_cnt || !ul_kbm_bank[ksel - 1u].valid) {
        if (!s) return 0;
        return ul_scala_pitch_c10((uint32_t)scala_slot, root, trans, note);
    }
    {
        const ul_kbm_map_t *kbm = &ul_kbm_bank[ksel - 1u];
        int32_t scale_cnt = s ? (int32_t)s->count : 12;
        int32_t deg_n = 0, deg_ref = 0, raw_n, raw_ref, target_c100, eq_c100;
        if (!ul_kbm_note_to_deg(kbm, scale_cnt, (int32_t)note - trans, &deg_n)) {
            if (out_mapped) *out_mapped = 0;
            return 0;
        }
        if (!ul_kbm_note_to_deg(kbm, scale_cnt, (int32_t)kbm->ref_note, &deg_ref))
            deg_ref = (int32_t)kbm->ref_note - (int32_t)kbm->mid_note;
        raw_n = ul_kbm_scale_eval(s, deg_n);
        raw_ref = ul_kbm_scale_eval(s, deg_ref);
        target_c100 = kbm->ref_abs_c100 + (raw_n - raw_ref) + (root + trans) * 10000;
        eq_c100 = (int32_t)note * 10000;
        return (target_c100 - eq_c100) / 10;
    }
}

typedef struct { const char *name; const char *scl; } ul_world_scl_t;

static const ul_world_scl_t UL_WORLD_SCL[] = {
    {"SHRUTI22.SCL", "! 22-Shruti Indian\n22-Shruti\n22\n!\n22.0\n90.225\n111.731\n182.404\n203.910\n294.135\n315.641\n386.314\n407.820\n498.045\n519.551\n590.224\n611.730\n701.955\n792.180\n813.686\n884.359\n905.865\n996.090\n1017.596\n1088.269\n2/1\n"},
    {"PELOG.SCL",    "! Javanese Pelog\nJavanese Pelog\n7\n!\n120.0\n270.0\n540.0\n670.0\n790.0\n945.0\n2/1\n"},
    {"SLENDRO.SCL",  "! Javanese Slendro\nJavanese Slendro\n5\n!\n238.0\n479.0\n718.0\n959.0\n2/1\n"},
    {"HIJAZ.SCL",    "! Maqam Hijaz\nMaqam Hijaz\n7\n!\n135.0\n385.0\n500.0\n700.0\n835.0\n1050.0\n2/1\n"},
    {"BAYATI.SCL",   "! Maqam Bayati\nMaqam Bayati\n7\n!\n150.0\n300.0\n500.0\n700.0\n800.0\n1000.0\n2/1\n"},
    {"RAST.SCL",     "! Maqam Rast\nMaqam Rast\n7\n!\n200.0\n350.0\n500.0\n700.0\n900.0\n1050.0\n2/1\n"},
    {"HIRA.SCL",     "! Japanese Hirajoshi\nHirajoshi\n5\n!\n200.0\n300.0\n700.0\n800.0\n2/1\n"},
    {"IWATO.SCL",    "! Japanese Iwato\nIwato\n5\n!\n100.0\n500.0\n600.0\n1000.0\n2/1\n"},
    {"ANDEAN.SCL",   "! Andean Pentatonic\nAndean Pentatonic\n5\n!\n294.135\n498.045\n701.955\n996.090\n2/1\n"},
};

#define UL_WORLD_SCL_COUNT (uint32_t)(sizeof(UL_WORLD_SCL) / sizeof(UL_WORLD_SCL[0]))

static uint32_t ul_scala_load_world_pack(void)
{
    uint32_t i, loaded = 0u;
    for (i = 0u; i < UL_WORLD_SCL_COUNT; i++) {
        uint8_t slot = 0u;
        const char *txt = UL_WORLD_SCL[i].scl;
        uint32_t len = (uint32_t)strlen(txt);
        if (ul_scala_import_dedup((const uint8_t *)txt, len, UL_WORLD_SCL[i].name, &slot) >= 0)
            loaded++;
    }
    return loaded;
}

#endif /* UNLEASHED_UL_SCALA_C */
