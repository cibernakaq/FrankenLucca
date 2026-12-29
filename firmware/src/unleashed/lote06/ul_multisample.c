/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 * Lote 3 Carril 3A: Clean-room .sfz Multi-Sample Parser & WAV RIFF PCM Loader */
#ifndef UNLEASHED_UL_MULTISAMPLE_C
#define UNLEASHED_UL_MULTISAMPLE_C

#include "ul_multisample.h"

#ifndef FS
#define FS 44100u
#endif

static inline char ul_sfz_tolower(char c)
{
    return (c >= 'A' && c <= 'Z') ? (char)(c + 32) : c;
}

static inline int ul_sfz_is_space(char c)
{
    return c == ' ' || c == '\t' || c == '\r' || c == '\n';
}

static inline int ul_sfz_is_ident(char c)
{
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
           (c >= '0' && c <= '9') || c == '_';
}

static uint32_t ul_sfz_strlen(const char *s)
{
    uint32_t n = 0u;
    if (!s) return 0u;
    while (s[n]) n++;
    return n;
}

static int ul_sfz_streq_ci(const char *a, const char *b)
{
    uint32_t i = 0u;
    if (!a || !b) return 0;
    while (a[i] && b[i]) {
        if (ul_sfz_tolower(a[i]) != ul_sfz_tolower(b[i]))
            return 0;
        i++;
    }
    return a[i] == 0 && b[i] == 0;
}

static const char *ul_sfz_basename(const char *p)
{
    const char *base = p;
    if (!p) return "";
    while (*p) {
        if (*p == '/' || *p == '\\')
            base = p + 1;
        p++;
    }
    return base;
}

static void ul_sfz_copy_path(char *dst, uint32_t cap, const char *prefix, const char *src)
{
    uint32_t i = 0u, j = 0u;
    if (!cap) return;
    if (prefix && prefix[0]) {
        while (prefix[j] && i + 1u < cap) {
            char c = prefix[j++];
            dst[i++] = (c == '\\') ? '/' : c;
        }
    }
    if (src) {
        j = 0u;
        while (src[j] && i + 1u < cap) {
            char c = src[j++];
            dst[i++] = (c == '\\') ? '/' : c;
        }
    }
    dst[i] = 0;
}

static inline int32_t ul_sfz_clamp_i32(int32_t v, int32_t lo, int32_t hi)
{
    return v < lo ? lo : v > hi ? hi : v;
}

static int ul_sfz_parse_i32(const char *s, int32_t *out)
{
    int32_t sign = 1, val = 0;
    uint32_t i = 0u, digits = 0u;
    if (!s || !s[0]) return 0;
    if (s[i] == '-') {
        sign = -1;
        i++;
    } else if (s[i] == '+') {
        i++;
    }
    while (s[i] >= '0' && s[i] <= '9') {
        if (val < 100000000)
            val = val * 10 + (int32_t)(s[i] - '0');
        digits++;
        i++;
    }
    if (!digits || s[i] != 0)
        return 0;
    *out = val * sign;
    return 1;
}

static int ul_sfz_parse_u32(const char *s, uint32_t *out)
{
    int32_t v = 0;
    if (!ul_sfz_parse_i32(s, &v) || v < 0)
        return 0;
    *out = (uint32_t)v;
    return 1;
}

/* Parse MIDI note number 0..127 or note name (C4=60, C-1=0, c3=48, f#4=66, bb2=46, G9=127) */
static int ul_sfz_parse_note(const char *s, int32_t *out_note)
{
    static const int8_t LETTER_SEMI[7] = { 9, 11, 0, 2, 4, 5, 7 }; /* A B C D E F G */
    int32_t num = 0;
    if (!s || !s[0]) return 0;
    if (ul_sfz_parse_i32(s, &num)) {
        *out_note = ul_sfz_clamp_i32(num, 0, 127);
        return 1;
    }
    char ch = ul_sfz_tolower(s[0]);
    if (ch < 'a' || ch > 'g')
        return 0;
    int32_t semi = LETTER_SEMI[ch - 'a'];
    uint32_t idx = 1u;
    if (s[idx] == '#') {
        semi += 1;
        idx++;
    } else if (ul_sfz_tolower(s[idx]) == 'b') {
        semi -= 1;
        idx++;
    }
    int32_t oct = 0;
    if (!ul_sfz_parse_i32(s + idx, &oct))
        return 0;
    int32_t midi = (oct + 1) * 12 + semi;
    *out_note = ul_sfz_clamp_i32(midi, 0, 127);
    return 1;
}

static inline uint16_t ul_sfz_rd16(const uint8_t *p)
{
    return (uint16_t)p[0] | ((uint16_t)p[1] << 8);
}

static inline uint32_t ul_sfz_rd32(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static void ul_sfz_clear(void)
{
    memset(&ul_sfz_bank, 0, sizeof(ul_sfz_bank));
}

static void ul_sfz_zone_init_defaults(ul_sfz_zone_t *z)
{
    memset(z, 0, sizeof(*z));
    z->lokey           = 0u;
    z->hikey           = 127u;
    z->pitch_keycenter = 60u;
    z->lovel           = 0u;
    z->hivel           = 127u;
    z->loop_mode       = UL_SFZ_LOOP_NONE;
    z->rate_q16        = 65536u;
    z->sr_hz           = FS;
    z->seq_length      = 1u;
    z->seq_position    = 1u;
}

static int ul_sfz_load_wav_memory(uint32_t zone_idx, const uint8_t *wav_buf, uint32_t wav_len)
{
    uint32_t pos = 12u, fmt_tag = 0u, nch = 0u, sr = 0u, bps = 0u;
    uint32_t data_off = 0u, data_sz = 0u;
    uint32_t k;

    if (zone_idx >= ul_sfz_bank.zone_count || !wav_buf || wav_len < 44u)
        return 0;
    if (memcmp(wav_buf, "RIFF", 4) != 0 || memcmp(wav_buf + 8, "WAVE", 4) != 0)
        return 0;

    ul_sfz_zone_t *z = &ul_sfz_bank.zones[zone_idx];

    /* Reuse already-decoded PCM in .pool if another zone references the identical sample path */
    if (z->sample[0]) {
        for (k = 0u; k < ul_sfz_bank.zone_count; k++) {
            if (k == zone_idx) continue;
            const ul_sfz_zone_t *other = &ul_sfz_bank.zones[k];
            if (other->loaded && other->len > 0u && ul_sfz_streq_ci(other->sample, z->sample)) {
                z->pcm_off   = other->pcm_off;
                z->pcm_off_r = other->pcm_off_r;
                z->is_stereo = other->is_stereo;
                z->len       = other->len;
                z->sr_hz     = other->sr_hz;
                z->rate_q16  = other->rate_q16;
                z->loaded    = 1u;
                if (z->offset >= z->len) z->offset = z->len - 1u;
                if (!z->has_loop_end || z->loop_end == 0u || z->loop_end > z->len)
                    z->loop_end = z->len;
                if (z->loop_start >= z->loop_end)
                    z->loop_start = 0u;
                ul_sfz_bank.loaded = 1u;
                return 1;
            }
        }
    }

    while (pos + 8u <= wav_len) {
        uint32_t csz = ul_sfz_rd32(wav_buf + pos + 4u);
        uint32_t avail = wav_len - (pos + 8u);
        uint32_t cuse = csz <= avail ? csz : avail;
        if (memcmp(wav_buf + pos, "fmt ", 4) == 0 && cuse >= 16u) {
            const uint8_t *f = wav_buf + pos + 8u;
            fmt_tag = ul_sfz_rd16(f + 0u);
            nch     = ul_sfz_rd16(f + 2u);
            sr      = ul_sfz_rd32(f + 4u);
            bps     = ul_sfz_rd16(f + 14u);
            if (fmt_tag == 0xFFFEu && cuse >= 26u) {
                uint32_t sub = ul_sfz_rd16(f + 24u);
                if (sub == 1u || sub == 3u)
                    fmt_tag = sub;
            }
        } else if (memcmp(wav_buf + pos, "data", 4) == 0) {
            data_off = pos + 8u;
            data_sz  = cuse;
        }
        if (csz > avail)
            break;
        pos += 8u + ((csz + 1u) & ~1u);
    }

    if (!data_off || !data_sz || !nch || sr < 4000u || sr > 192000u)
        return 0;
    if (!((fmt_tag == 1u && (bps == 8u || bps == 16u || bps == 24u || bps == 32u)) ||
          (fmt_tag == 3u && bps == 32u)))
        return 0;

    uint32_t bytes_per_smp = bps >> 3;
    uint32_t frame_bytes   = bytes_per_smp * nch;
    if (!frame_bytes)
        return 0;

    uint32_t frames = data_sz / frame_bytes;
    uint32_t pool_lim = ul_sfz_pool_limit();
    uint32_t pool_rem = (pool_lim > ul_sfz_bank.pool_used)
                      ? (pool_lim - ul_sfz_bank.pool_used) : 0u;
    int store_stereo = (nch >= 2u && (frames * 2u <= pool_rem || (frames > pool_rem && pool_rem >= 16u)));
    if (store_stereo) {
        if (frames * 2u > pool_rem)
            frames = pool_rem / 2u;
    } else if (frames > pool_rem) {
        frames = pool_rem;
    }
    if (frames < 8u)
        return 0;

    const uint8_t *src = wav_buf + data_off;
    uint32_t       off_l = ul_sfz_bank.pool_used;
    uint32_t       off_r = store_stereo ? (off_l + frames) : 0u;
    int16_t       *dst_l = &ul_sfz_pool[off_l];
    int16_t       *dst_r = store_stereo ? &ul_sfz_pool[off_r] : 0;
    uint32_t       mix_ch = nch > 2u ? 2u : nch;
    uint32_t       i, c;

    for (i = 0u; i < frames; i++) {
        int32_t ch_v[2] = {0, 0};
        for (c = 0u; c < mix_ch; c++) {
            const uint8_t *sp = src + c * bytes_per_smp;
            int32_t sv = 0;
            if (fmt_tag == 3u) {
                float fv = 0.0f;
                memcpy(&fv, sp, 4u);
                if (!(fv == fv)) fv = 0.0f;
                if (fv > 1.0f) fv = 1.0f;
                else if (fv < -1.0f) fv = -1.0f;
                sv = (int32_t)(fv * 32767.0f);
            } else if (bps == 8u) {
                sv = ((int32_t)sp[0] - 128) << 8;
            } else if (bps == 16u) {
                sv = (int16_t)ul_sfz_rd16(sp);
            } else if (bps == 24u) {
                int32_t v24 = (int32_t)((uint32_t)sp[0] | ((uint32_t)sp[1] << 8) | ((uint32_t)sp[2] << 16));
                if (v24 & 0x800000) v24 |= (int32_t)0xFF000000u;
                sv = v24 >> 8;
            } else { /* 32-bit signed PCM */
                sv = (int32_t)ul_sfz_rd32(sp) >> 16;
            }
            ch_v[c] = sv;
        }
        if (store_stereo) {
            dst_l[i] = (int16_t)ch_v[0];
            dst_r[i] = (int16_t)ch_v[1];
        } else {
            dst_l[i] = (int16_t)(mix_ch == 2u ? ((ch_v[0] + ch_v[1]) >> 1) : ch_v[0]);
        }
        src += frame_bytes;
    }

    z->pcm_off   = off_l;
    z->pcm_off_r = off_r;
    z->is_stereo = store_stereo ? 1u : 0u;
    z->len       = frames;
    z->sr_hz     = sr;
    z->rate_q16  = (uint32_t)(((uint64_t)sr << 16) / FS);
    z->loaded    = 1u;
    ul_sfz_bank.pool_used += store_stereo ? (frames * 2u) : frames;
    ul_sfz_bank.loaded = 1u;

    if (z->offset >= frames)
        z->offset = frames - 1u;
    if (!z->has_loop_end || z->loop_end == 0u || z->loop_end > frames)
        z->loop_end = frames;
    if (z->loop_start >= z->loop_end)
        z->loop_start = 0u;
    return 1;
}

static void ul_sfz_apply_opcode(ul_sfz_zone_t *z, const char *key, const char *val, const char *def_path)
{
    int32_t iv = 0;
    uint32_t uv = 0u;
    if (ul_sfz_streq_ci(key, "sample")) {
        ul_sfz_copy_path(z->sample, UL_SFZ_PATH_LEN, def_path, val);
    } else if (ul_sfz_streq_ci(key, "lokey")) {
        if (ul_sfz_parse_note(val, &iv)) z->lokey = (uint8_t)iv;
    } else if (ul_sfz_streq_ci(key, "hikey")) {
        if (ul_sfz_parse_note(val, &iv)) z->hikey = (uint8_t)iv;
    } else if (ul_sfz_streq_ci(key, "pitch_keycenter")) {
        if (ul_sfz_parse_note(val, &iv)) z->pitch_keycenter = (uint8_t)iv;
    } else if (ul_sfz_streq_ci(key, "key")) {
        if (ul_sfz_parse_note(val, &iv)) {
            z->lokey = (uint8_t)iv;
            z->hikey = (uint8_t)iv;
            z->pitch_keycenter = (uint8_t)iv;
        }
    } else if (ul_sfz_streq_ci(key, "lovel")) {
        if (ul_sfz_parse_i32(val, &iv)) z->lovel = (uint8_t)ul_sfz_clamp_i32(iv, 0, 127);
    } else if (ul_sfz_streq_ci(key, "hivel")) {
        if (ul_sfz_parse_i32(val, &iv)) z->hivel = (uint8_t)ul_sfz_clamp_i32(iv, 0, 127);
    } else if (ul_sfz_streq_ci(key, "loop_mode")) {
        if (ul_sfz_streq_ci(val, "no_loop"))             z->loop_mode = UL_SFZ_LOOP_NONE;
        else if (ul_sfz_streq_ci(val, "loop_continuous")) z->loop_mode = UL_SFZ_LOOP_CONTINUOUS;
        else if (ul_sfz_streq_ci(val, "loop_sustain"))    z->loop_mode = UL_SFZ_LOOP_SUSTAIN;
        else if (ul_sfz_streq_ci(val, "one_shot"))        z->loop_mode = UL_SFZ_LOOP_ONE_SHOT;
    } else if (ul_sfz_streq_ci(key, "loop_start")) {
        if (ul_sfz_parse_u32(val, &uv)) z->loop_start = uv;
    } else if (ul_sfz_streq_ci(key, "loop_end")) {
        if (ul_sfz_parse_u32(val, &uv)) {
            z->loop_end = uv;
            z->has_loop_end = 1u;
        }
    } else if (ul_sfz_streq_ci(key, "offset")) {
        if (ul_sfz_parse_u32(val, &uv)) z->offset = uv;
    } else if (ul_sfz_streq_ci(key, "tune")) {
        if (ul_sfz_parse_i32(val, &iv)) z->tune_cents = (int16_t)ul_sfz_clamp_i32(iv, -2400, 2400);
    } else if (ul_sfz_streq_ci(key, "seq_length")) {
        if (ul_sfz_parse_i32(val, &iv)) z->seq_length = (uint8_t)ul_sfz_clamp_i32(iv, 1, 16);
    } else if (ul_sfz_streq_ci(key, "seq_position")) {
        if (ul_sfz_parse_i32(val, &iv)) z->seq_position = (uint8_t)ul_sfz_clamp_i32(iv, 1, 16);
    }
}

static void ul_sfz_commit_region(const ul_sfz_zone_t *reg, ul_sfz_read_fn read_cb, void *user)
{
    if (!reg->sample[0] || ul_sfz_bank.zone_count >= UL_SFZ_MAX_ZONES)
        return;
    uint32_t zi = ul_sfz_bank.zone_count++;
    ul_sfz_bank.zones[zi] = *reg;
    if (read_cb) {
        const uint8_t *wbuf = 0;
        uint32_t wlen = 0u;
        if (read_cb(ul_sfz_bank.zones[zi].sample, &wbuf, &wlen, user) && wbuf && wlen)
            (void)ul_sfz_load_wav_memory(zi, wbuf, wlen);
    }
}

/* Returns 1 if p starts a new SFZ opcode "ident=" (after optional spaces) */
static int ul_sfz_starts_opcode(const char *p, uint32_t rem)
{
    uint32_t k = 0u;
    if (!rem || !ul_sfz_is_ident(p[0])) return 0;
    while (k < rem && k < 32u && ul_sfz_is_ident(p[k])) k++;
    return (k > 0u && k < rem && p[k] == '=');
}

static int ul_sfz_load_from_memory(const char *sfz_text, uint32_t sfz_len,
                                   ul_sfz_read_fn read_cb, void *user)
{
    enum { SEC_NONE = 0, SEC_CONTROL, SEC_GLOBAL, SEC_GROUP, SEC_REGION, SEC_OTHER };
    ul_sfz_zone_t glob_tpl, grp_tpl, cur_reg;
    char def_path[UL_SFZ_PATH_LEN];
    uint32_t sec = SEC_NONE;
    uint32_t p = 0u;

    ul_sfz_clear();
    if (!sfz_text || !sfz_len)
        return 0;

    ul_sfz_zone_init_defaults(&glob_tpl);
    grp_tpl = glob_tpl;
    cur_reg = grp_tpl;
    def_path[0] = 0;

    while (p < sfz_len) {
        /* Skip whitespace and // comments */
        while (p < sfz_len && ul_sfz_is_space(sfz_text[p])) p++;
        if (p + 1u < sfz_len && sfz_text[p] == '/' && sfz_text[p + 1u] == '/') {
            p += 2u;
            while (p < sfz_len && sfz_text[p] != '\n' && sfz_text[p] != '\r') p++;
            continue;
        }
        if (p >= sfz_len) break;

        /* Header tag <...> */
        if (sfz_text[p] == '<') {
            char hdr[24];
            uint32_t hl = 0u;
            p++;
            while (p < sfz_len && sfz_text[p] != '>' && sfz_text[p] != '\n' && sfz_text[p] != '\r') {
                if (hl + 1u < sizeof(hdr)) hdr[hl++] = sfz_text[p];
                p++;
            }
            if (p < sfz_len && sfz_text[p] == '>') p++;
            hdr[hl] = 0;

            if (sec == SEC_REGION)
                ul_sfz_commit_region(&cur_reg, read_cb, user);

            if (ul_sfz_streq_ci(hdr, "control")) {
                sec = SEC_CONTROL;
                def_path[0] = 0;
            } else if (ul_sfz_streq_ci(hdr, "global")) {
                sec = SEC_GLOBAL;
                ul_sfz_zone_init_defaults(&glob_tpl);
                grp_tpl = glob_tpl;
            } else if (ul_sfz_streq_ci(hdr, "group")) {
                sec = SEC_GROUP;
                grp_tpl = glob_tpl;
            } else if (ul_sfz_streq_ci(hdr, "region")) {
                sec = SEC_REGION;
                cur_reg = grp_tpl;
            } else {
                sec = SEC_OTHER;
            }
            continue;
        }

        /* Opcode key=value */
        char key[32];
        uint32_t kl = 0u;
        uint32_t kstart = p;
        while (p < sfz_len && ul_sfz_is_ident(sfz_text[p])) {
            if (kl + 1u < sizeof(key)) key[kl++] = sfz_text[p];
            p++;
        }
        key[kl] = 0;
        if (kl == 0u || p >= sfz_len || sfz_text[p] != '=') {
            /* Advance past unexpected token */
            p = kstart;
            while (p < sfz_len && !ul_sfz_is_space(sfz_text[p]) && sfz_text[p] != '<') p++;
            continue;
        }
        p++; /* skip '=' */

        char val[UL_SFZ_PATH_LEN];
        uint32_t vl = 0u;
        int is_path_key = ul_sfz_streq_ci(key, "sample") || ul_sfz_streq_ci(key, "default_path");
        if (is_path_key) {
            /* Allow spaces in sample paths up to EOL, //, <, or next opcode= */
            while (p < sfz_len && sfz_text[p] != '\n' && sfz_text[p] != '\r' && sfz_text[p] != '<') {
                if (p + 1u < sfz_len && sfz_text[p] == '/' && sfz_text[p + 1u] == '/')
                    break;
                if (ul_sfz_is_space(sfz_text[p])) {
                    uint32_t q = p;
                    while (q < sfz_len && (sfz_text[q] == ' ' || sfz_text[q] == '\t')) q++;
                    if (q >= sfz_len || sfz_text[q] == '\n' || sfz_text[q] == '\r' || sfz_text[q] == '<' ||
                        (q + 1u < sfz_len && sfz_text[q] == '/' && sfz_text[q + 1u] == '/') ||
                        ul_sfz_starts_opcode(sfz_text + q, sfz_len - q)) {
                        p = q;
                        break;
                    }
                }
                if (vl + 1u < sizeof(val)) val[vl++] = sfz_text[p];
                p++;
            }
            while (vl > 0u && ul_sfz_is_space(val[vl - 1u])) vl--;
        } else {
            while (p < sfz_len && !ul_sfz_is_space(sfz_text[p]) && sfz_text[p] != '<') {
                if (p + 1u < sfz_len && sfz_text[p] == '/' && sfz_text[p + 1u] == '/')
                    break;
                if (vl + 1u < sizeof(val)) val[vl++] = sfz_text[p];
                p++;
            }
        }
        val[vl] = 0;

        if (sec == SEC_CONTROL) {
            if (ul_sfz_streq_ci(key, "default_path"))
                ul_sfz_copy_path(def_path, sizeof(def_path), 0, val);
        } else if (sec == SEC_GLOBAL) {
            ul_sfz_apply_opcode(&glob_tpl, key, val, def_path);
            grp_tpl = glob_tpl;
        } else if (sec == SEC_GROUP) {
            ul_sfz_apply_opcode(&grp_tpl, key, val, def_path);
        } else if (sec == SEC_REGION) {
            ul_sfz_apply_opcode(&cur_reg, key, val, def_path);
        }
    }

    if (sec == SEC_REGION)
        ul_sfz_commit_region(&cur_reg, read_cb, user);

    return (int)ul_sfz_bank.zone_count;
}

typedef struct {
    const ul_sfz_mem_file_t *files;
    uint32_t                 nfiles;
} ul_sfz_mem_table_ctx_t;

static int ul_sfz_mem_table_read(const char *sample_path, const uint8_t **out_buf, uint32_t *out_len, void *user)
{
    const ul_sfz_mem_table_ctx_t *ctx = (const ul_sfz_mem_table_ctx_t *)user;
    const char *req_base = ul_sfz_basename(sample_path);
    uint32_t i;
    if (!ctx || !ctx->files) return 0;
    for (i = 0u; i < ctx->nfiles; i++) {
        if (ul_sfz_streq_ci(ctx->files[i].name, sample_path)) {
            *out_buf = ctx->files[i].data;
            *out_len = ctx->files[i].size;
            return 1;
        }
    }
    for (i = 0u; i < ctx->nfiles; i++) {
        if (ul_sfz_streq_ci(ul_sfz_basename(ctx->files[i].name), req_base)) {
            *out_buf = ctx->files[i].data;
            *out_len = ctx->files[i].size;
            return 1;
        }
    }
    return 0;
}

static int ul_sfz_load_from_mem_table(const char *sfz_text, uint32_t sfz_len,
                                      const ul_sfz_mem_file_t *files, uint32_t nfiles)
{
    ul_sfz_mem_table_ctx_t ctx;
    ctx.files  = files;
    ctx.nfiles = nfiles;
    return ul_sfz_load_from_memory(sfz_text, sfz_len, files ? ul_sfz_mem_table_read : 0, &ctx);
}

static const ul_sfz_zone_t *ul_sfz_find_zone(uint8_t note, uint8_t vel)
{
    uint32_t i;
    if (note > 127u) note = 127u;
    if (vel > 127u) vel = 127u;
    for (i = 0u; i < ul_sfz_bank.zone_count; i++) {
        const ul_sfz_zone_t *z = &ul_sfz_bank.zones[i];
        if (!z->loaded || z->len == 0u) continue;
        if (note >= z->lokey && note <= z->hikey &&
            vel >= z->lovel && vel <= z->hivel)
            return z;
    }
    return 0;
}

static const ul_sfz_zone_t *ul_sfz_find_zone_rr(uint8_t note, uint8_t vel, uint32_t rr_seq)
{
    uint16_t matches[UL_SFZ_MAX_ZONES];
    uint32_t n_match = 0u, i;
    uint8_t  max_seq = 1u;
    if (note > 127u) note = 127u;
    if (vel > 127u) vel = 127u;
    for (i = 0u; i < ul_sfz_bank.zone_count; i++) {
        const ul_sfz_zone_t *z = &ul_sfz_bank.zones[i];
        if (!z->loaded || z->len == 0u) continue;
        if (note >= z->lokey && note <= z->hikey &&
            vel >= z->lovel && vel <= z->hivel) {
            matches[n_match++] = (uint16_t)i;
            if (z->seq_length > max_seq)
                max_seq = z->seq_length;
        }
    }
    if (n_match == 0u)
        return 0;
    if (max_seq > 1u) {
        uint8_t want_pos = (uint8_t)((rr_seq % (uint32_t)max_seq) + 1u);
        for (i = 0u; i < n_match; i++) {
            const ul_sfz_zone_t *z = &ul_sfz_bank.zones[matches[i]];
            if (z->seq_length > 1u && z->seq_position == want_pos)
                return z;
        }
    }
    return &ul_sfz_bank.zones[matches[rr_seq % n_match]];
}

/* ---------------- SoundFont 2.04 (.sf2) RIFF 'sfbk' Loader ---------------- */

enum {
    SF2_GEN_START_OFF        = 0,
    SF2_GEN_END_OFF          = 1,
    SF2_GEN_STARTLOOP_OFF    = 2,
    SF2_GEN_ENDLOOP_OFF      = 3,
    SF2_GEN_START_COARSE     = 4,
    SF2_GEN_END_COARSE       = 12,
    SF2_GEN_PAN              = 17,
    SF2_GEN_INSTRUMENT       = 41,
    SF2_GEN_KEY_RANGE        = 43,
    SF2_GEN_VEL_RANGE        = 44,
    SF2_GEN_STARTLOOP_COARSE = 45,
    SF2_GEN_ENDLOOP_COARSE   = 50,
    SF2_GEN_COARSE_TUNE      = 51,
    SF2_GEN_FINE_TUNE        = 52,
    SF2_GEN_SAMPLE_ID        = 53,
    SF2_GEN_SAMPLE_MODES     = 54,
    SF2_GEN_EXCLUSIVE_CLASS  = 57,
    SF2_GEN_OVERRIDING_ROOT  = 58
};

typedef struct {
    int32_t  start_off;
    int32_t  end_off;
    int32_t  startloop_off;
    int32_t  endloop_off;
    int32_t  coarse_tune;
    int32_t  fine_tune;
    int32_t  pan;
    uint16_t instrument;
    uint16_t sample_id;
    uint16_t excl_class;
    uint8_t  lokey, hikey;
    uint8_t  lovel, hivel;
    uint8_t  sample_mode;
    uint8_t  overriding_root;
    uint8_t  root_set;
    uint8_t  has_inst;
    uint8_t  has_sample;
} ul_sf2_gen_t;

static void ul_sf2_gen_init(ul_sf2_gen_t *g, int is_preset)
{
    memset(g, 0, sizeof(*g));
    g->lokey = 0u;
    g->hikey = 127u;
    g->lovel = 0u;
    g->hivel = 127u;
    (void)is_preset;
}

static void ul_sf2_copy_zstr(char *dst, uint32_t cap, const uint8_t *src, uint32_t src_len)
{
    uint32_t i = 0u, last_nb = 0u;
    if (!cap) return;
    while (i < src_len && i + 1u < cap && src[i] != 0u) {
        char c = (char)src[i];
        dst[i] = c;
        if (c != ' ')
            last_nb = i + 1u;
        i++;
    }
    dst[last_nb] = 0;
}

static void ul_sf2_apply_gen_list(ul_sf2_gen_t *g, const uint8_t *gen_base, uint32_t g0, uint32_t g1)
{
    uint32_t idx;
    for (idx = g0; idx < g1; idx++) {
        const uint8_t *gp = gen_base + idx * 4u;
        uint16_t oper = ul_sfz_rd16(gp);
        uint16_t raw  = ul_sfz_rd16(gp + 2u);
        int16_t  sval = (int16_t)raw;
        switch (oper) {
        case SF2_GEN_START_OFF:        g->start_off += (int32_t)sval; break;
        case SF2_GEN_END_OFF:          g->end_off += (int32_t)sval; break;
        case SF2_GEN_STARTLOOP_OFF:    g->startloop_off += (int32_t)sval; break;
        case SF2_GEN_ENDLOOP_OFF:      g->endloop_off += (int32_t)sval; break;
        case SF2_GEN_START_COARSE:     g->start_off += (int32_t)sval * 32768; break;
        case SF2_GEN_END_COARSE:       g->end_off += (int32_t)sval * 32768; break;
        case SF2_GEN_STARTLOOP_COARSE: g->startloop_off += (int32_t)sval * 32768; break;
        case SF2_GEN_ENDLOOP_COARSE:   g->endloop_off += (int32_t)sval * 32768; break;
        case SF2_GEN_PAN:              g->pan = (int32_t)sval; break;
        case SF2_GEN_KEY_RANGE: {
            uint8_t lo = (uint8_t)(raw & 0xFFu);
            uint8_t hi = (uint8_t)((raw >> 8) & 0xFFu);
            g->lokey = lo <= 127u ? lo : 127u;
            g->hikey = hi <= 127u ? hi : 127u;
            break;
        }
        case SF2_GEN_VEL_RANGE: {
            uint8_t lo = (uint8_t)(raw & 0xFFu);
            uint8_t hi = (uint8_t)((raw >> 8) & 0xFFu);
            g->lovel = lo <= 127u ? lo : 127u;
            g->hivel = hi <= 127u ? hi : 127u;
            break;
        }
        case SF2_GEN_COARSE_TUNE:     g->coarse_tune = (int32_t)sval; break;
        case SF2_GEN_FINE_TUNE:       g->fine_tune = (int32_t)sval; break;
        case SF2_GEN_SAMPLE_MODES:    g->sample_mode = (uint8_t)(raw & 3u); break;
        case SF2_GEN_EXCLUSIVE_CLASS: g->excl_class = raw; break;
        case SF2_GEN_OVERRIDING_ROOT:
            if (raw <= 127u) {
                g->overriding_root = (uint8_t)raw;
                g->root_set = 1u;
            }
            break;
        case SF2_GEN_INSTRUMENT:
            g->instrument = raw;
            g->has_inst = 1u;
            break;
        case SF2_GEN_SAMPLE_ID:
            g->sample_id = raw;
            g->has_sample = 1u;
            break;
        default:
            break;
        }
    }
}

static uint32_t ul_sfz_pool_limit(void)
{
    return (ul_gm_bank.active && ul_gm_bank.pool_base <= UL_SFZ_POOL_SAMPLES)
         ? ul_gm_bank.pool_base : UL_SFZ_POOL_SAMPLES;
}

typedef struct {
    uint32_t smpl_off, smpl_sz;
    uint32_t phdr_off, phdr_sz;
    uint32_t pbag_off, pbag_sz;
    uint32_t pgen_off, pgen_sz;
    uint32_t inst_off, inst_sz;
    uint32_t ibag_off, ibag_sz;
    uint32_t igen_off, igen_sz;
    uint32_t shdr_off, shdr_sz;
    uint32_t inam_off, inam_sz;
    uint32_t n_presets, n_pbag, n_pgen, n_inst, n_ibag, n_igen, n_shdr, smpl_frames_tot;
} ul_sf2_toc_t;

static int ul_sf2_scan_toc(const uint8_t *sf2, uint32_t len, ul_sf2_toc_t *toc)
{
    uint32_t riff_sz, end, pos = 12u;
    memset(toc, 0, sizeof(*toc));
    if (!sf2 || len < 24u)
        return 0;
    if (memcmp(sf2, "RIFF", 4) != 0 || memcmp(sf2 + 8, "sfbk", 4) != 0)
        return 0;

    riff_sz = ul_sfz_rd32(sf2 + 4u);
    end = (riff_sz <= len - 8u) ? (riff_sz + 8u) : len;

    while (pos + 8u <= end) {
        uint32_t csz = ul_sfz_rd32(sf2 + pos + 4u);
        uint32_t avail = end - (pos + 8u);
        uint32_t cuse = csz <= avail ? csz : avail;
        if (memcmp(sf2 + pos, "LIST", 4) == 0 && cuse >= 4u) {
            const uint8_t *ltype = sf2 + pos + 8u;
            uint32_t sub = pos + 12u;
            uint32_t lend = pos + 8u + cuse;
            int is_info = (memcmp(ltype, "INFO", 4) == 0);
            int is_sdta = (memcmp(ltype, "sdta", 4) == 0);
            int is_pdta = (memcmp(ltype, "pdta", 4) == 0);
            while (sub + 8u <= lend) {
                uint32_t scsz = ul_sfz_rd32(sf2 + sub + 4u);
                uint32_t savail = lend - (sub + 8u);
                uint32_t scuse = scsz <= savail ? scsz : savail;
                uint32_t soff = sub + 8u;
                if (is_info && memcmp(sf2 + sub, "INAM", 4) == 0) {
                    toc->inam_off = soff; toc->inam_sz = scuse;
                } else if (is_sdta && memcmp(sf2 + sub, "smpl", 4) == 0) {
                    toc->smpl_off = soff; toc->smpl_sz = scuse;
                } else if (is_pdta) {
                    if (memcmp(sf2 + sub, "phdr", 4) == 0)      { toc->phdr_off = soff; toc->phdr_sz = scuse; }
                    else if (memcmp(sf2 + sub, "pbag", 4) == 0) { toc->pbag_off = soff; toc->pbag_sz = scuse; }
                    else if (memcmp(sf2 + sub, "pgen", 4) == 0) { toc->pgen_off = soff; toc->pgen_sz = scuse; }
                    else if (memcmp(sf2 + sub, "inst", 4) == 0) { toc->inst_off = soff; toc->inst_sz = scuse; }
                    else if (memcmp(sf2 + sub, "ibag", 4) == 0) { toc->ibag_off = soff; toc->ibag_sz = scuse; }
                    else if (memcmp(sf2 + sub, "igen", 4) == 0) { toc->igen_off = soff; toc->igen_sz = scuse; }
                    else if (memcmp(sf2 + sub, "shdr", 4) == 0) { toc->shdr_off = soff; toc->shdr_sz = scuse; }
                }
                if (scsz > savail) break;
                uint32_t step = 8u + ((scsz + 1u) & ~1u);
                if (step < 8u || sub + step > lend) break;
                sub += step;
            }
        }
        if (csz > avail) break;
        uint32_t step = 8u + ((csz + 1u) & ~1u);
        if (step < 8u || pos + step > end) break;
        pos += step;
    }

    if (!toc->smpl_off || toc->smpl_sz < 16u ||
        toc->phdr_sz < 76u || toc->pbag_sz < 8u || toc->pgen_sz < 4u ||
        toc->inst_sz < 44u || toc->ibag_sz < 8u || toc->igen_sz < 4u || toc->shdr_sz < 92u)
        return 0;

    toc->n_presets       = (toc->phdr_sz / 38u) - 1u;
    toc->n_pbag          = toc->pbag_sz / 4u;
    toc->n_pgen          = toc->pgen_sz / 4u;
    toc->n_inst          = (toc->inst_sz / 22u) - 1u;
    toc->n_ibag          = toc->ibag_sz / 4u;
    toc->n_igen          = toc->igen_sz / 4u;
    toc->n_shdr          = (toc->shdr_sz / 46u) - 1u;
    toc->smpl_frames_tot = toc->smpl_sz / 2u;
    return 1;
}

static int ul_sf2_load_from_memory(const uint8_t *sf2, uint32_t len, int preset_idx, uint32_t *out_n_presets)
{
    ul_sf2_toc_t toc;
    uint16_t zone_shdr[UL_SFZ_MAX_ZONES];
    uint16_t zone_shdr_r[UL_SFZ_MAX_ZONES];
    uint32_t zone_sstart[UL_SFZ_MAX_ZONES];
    uint32_t zone_send[UL_SFZ_MAX_ZONES];
    uint32_t zone_rstart[UL_SFZ_MAX_ZONES];
    uint32_t zone_rend[UL_SFZ_MAX_ZONES];
    int32_t  zone_pan_first[UL_SFZ_MAX_ZONES];

    if (out_n_presets) *out_n_presets = 0u;
    ul_sfz_clear();
    memset(zone_shdr, 0xFF, sizeof(zone_shdr));
    memset(zone_shdr_r, 0xFF, sizeof(zone_shdr_r));
    memset(zone_sstart, 0, sizeof(zone_sstart));
    memset(zone_send, 0, sizeof(zone_send));
    memset(zone_rstart, 0, sizeof(zone_rstart));
    memset(zone_rend, 0, sizeof(zone_rend));
    memset(zone_pan_first, 0, sizeof(zone_pan_first));
    if (!ul_sf2_scan_toc(sf2, len, &toc))
        return 0;

    uint32_t n_presets       = toc.n_presets;
    uint32_t n_pbag          = toc.n_pbag;
    uint32_t n_pgen          = toc.n_pgen;
    uint32_t n_inst          = toc.n_inst;
    uint32_t n_ibag          = toc.n_ibag;
    uint32_t n_igen          = toc.n_igen;
    uint32_t n_shdr          = toc.n_shdr;
    uint32_t smpl_frames_tot = toc.smpl_frames_tot;
    uint32_t smpl_off        = toc.smpl_off;

    if (out_n_presets)
        *out_n_presets = n_presets;

    uint32_t target_p = (preset_idx < 0) ? 0u : (uint32_t)preset_idx;
    if (target_p >= n_presets)
        return 0;

    const uint8_t *phdr = sf2 + toc.phdr_off;
    const uint8_t *pbag = sf2 + toc.pbag_off;
    const uint8_t *pgen = sf2 + toc.pgen_off;
    const uint8_t *inst = sf2 + toc.inst_off;
    const uint8_t *ibag = sf2 + toc.ibag_off;
    const uint8_t *igen = sf2 + toc.igen_off;
    const uint8_t *shdr = sf2 + toc.shdr_off;

    ul_sfz_bank.is_sf2 = 1u;
    ul_sfz_bank.sf2_n_presets = n_presets;
    ul_sfz_bank.sf2_cur_preset = (int32_t)target_p;
    if (toc.inam_off && toc.inam_sz)
        ul_sf2_copy_zstr(ul_sfz_bank.bank_name, sizeof(ul_sfz_bank.bank_name), sf2 + toc.inam_off, toc.inam_sz);
    ul_sf2_copy_zstr(ul_sfz_bank.preset_name, sizeof(ul_sfz_bank.preset_name), phdr + target_p * 38u, 20u);

    uint32_t pb0 = ul_sfz_rd16(phdr + target_p * 38u + 24u);
    uint32_t pb1 = ul_sfz_rd16(phdr + (target_p + 1u) * 38u + 24u);
    if (pb1 >= n_pbag) pb1 = n_pbag - 1u;
    if (pb0 >= pb1) return 0;

    ul_sf2_gen_t p_glob;
    ul_sf2_gen_init(&p_glob, 1);
    uint32_t pb_start = pb0;
    {
        uint32_t pg0 = ul_sfz_rd16(pbag + pb0 * 4u);
        uint32_t pg1 = ul_sfz_rd16(pbag + (pb0 + 1u) * 4u);
        if (pg1 > n_pgen) pg1 = n_pgen;
        if (pg0 < pg1) {
            ul_sf2_gen_t probe;
            ul_sf2_gen_init(&probe, 1);
            ul_sf2_apply_gen_list(&probe, pgen, pg0, pg1);
            if (!probe.has_inst) {
                p_glob = probe;
                pb_start = pb0 + 1u;
            }
        }
    }

    uint32_t pb;
    for (pb = pb_start; pb < pb1 && ul_sfz_bank.zone_count < UL_SFZ_MAX_ZONES; pb++) {
        uint32_t pg0 = ul_sfz_rd16(pbag + pb * 4u);
        uint32_t pg1 = ul_sfz_rd16(pbag + (pb + 1u) * 4u);
        if (pg1 > n_pgen) pg1 = n_pgen;
        if (pg0 >= pg1) continue;

        ul_sf2_gen_t pz = p_glob;
        pz.has_inst = 0u;
        ul_sf2_apply_gen_list(&pz, pgen, pg0, pg1);
        if (!pz.has_inst || pz.instrument >= n_inst) continue;

        uint32_t ii = pz.instrument;
        uint32_t ib0 = ul_sfz_rd16(inst + ii * 22u + 20u);
        uint32_t ib1 = ul_sfz_rd16(inst + (ii + 1u) * 22u + 20u);
        if (ib1 >= n_ibag) ib1 = n_ibag - 1u;
        if (ib0 >= ib1) continue;

        ul_sf2_gen_t i_glob;
        ul_sf2_gen_init(&i_glob, 0);
        uint32_t ib_start = ib0;
        {
            uint32_t ig0 = ul_sfz_rd16(ibag + ib0 * 4u);
            uint32_t ig1 = ul_sfz_rd16(ibag + (ib0 + 1u) * 4u);
            if (ig1 > n_igen) ig1 = n_igen;
            if (ig0 < ig1) {
                ul_sf2_gen_t probe;
                ul_sf2_gen_init(&probe, 0);
                ul_sf2_apply_gen_list(&probe, igen, ig0, ig1);
                if (!probe.has_sample) {
                    i_glob = probe;
                    ib_start = ib0 + 1u;
                }
            }
        }

        uint32_t ib;
        for (ib = ib_start; ib < ib1 && ul_sfz_bank.zone_count < UL_SFZ_MAX_ZONES; ib++) {
            uint32_t ig0 = ul_sfz_rd16(ibag + ib * 4u);
            uint32_t ig1 = ul_sfz_rd16(ibag + (ib + 1u) * 4u);
            if (ig1 > n_igen) ig1 = n_igen;
            if (ig0 >= ig1) continue;

            ul_sf2_gen_t iz = i_glob;
            iz.has_sample = 0u;
            ul_sf2_apply_gen_list(&iz, igen, ig0, ig1);
            if (!iz.has_sample || iz.sample_id >= n_shdr) continue;

            uint8_t lokey = iz.lokey > pz.lokey ? iz.lokey : pz.lokey;
            uint8_t hikey = iz.hikey < pz.hikey ? iz.hikey : pz.hikey;
            uint8_t lovel = iz.lovel > pz.lovel ? iz.lovel : pz.lovel;
            uint8_t hivel = iz.hivel < pz.hivel ? iz.hivel : pz.hivel;
            if (lokey > hikey || lovel > hivel) continue;

            const uint8_t *sp = shdr + (uint32_t)iz.sample_id * 46u;
            uint32_t dw_start     = ul_sfz_rd32(sp + 20u);
            uint32_t dw_end       = ul_sfz_rd32(sp + 24u);
            uint32_t dw_loop_s    = ul_sfz_rd32(sp + 28u);
            uint32_t dw_loop_e    = ul_sfz_rd32(sp + 32u);
            uint32_t sr           = ul_sfz_rd32(sp + 36u);
            uint8_t  orig_pitch   = sp[40];
            int8_t   pitch_corr   = (int8_t)sp[41];
            uint16_t sample_link  = ul_sfz_rd16(sp + 42u);
            uint16_t sample_type  = ul_sfz_rd16(sp + 44u);

            if (sample_type & 0x8000u) continue; /* ROM sample not in smpl */
            if (sr < 4000u || sr > 192000u) continue;

            int64_t s_start = (int64_t)dw_start + (int64_t)iz.start_off;
            int64_t s_end   = (int64_t)dw_end + (int64_t)iz.end_off;
            if (s_start < 0 || s_end <= s_start + 7 || (uint64_t)s_end > (uint64_t)smpl_frames_tot)
                continue;

            uint32_t us_start = (uint32_t)s_start;
            uint32_t us_end   = (uint32_t)s_end;
            uint32_t frames   = us_end - us_start;
            uint32_t pcm_off  = 0u;
            int      reused   = 0;

            {
                uint32_t k;
                for (k = 0u; k < ul_sfz_bank.zone_count; k++) {
                    if (ul_sfz_bank.zones[k].loaded) {
                        if (zone_shdr[k] == iz.sample_id &&
                            zone_sstart[k] == us_start &&
                            zone_send[k] == us_end) {
                            pcm_off = ul_sfz_bank.zones[k].pcm_off;
                            frames  = ul_sfz_bank.zones[k].len;
                            reused  = 1;
                            break;
                        }
                        if (ul_sfz_bank.zones[k].is_stereo &&
                            zone_shdr_r[k] == iz.sample_id &&
                            zone_rstart[k] == us_start &&
                            zone_rend[k] == us_end) {
                            pcm_off = ul_sfz_bank.zones[k].pcm_off_r;
                            frames  = ul_sfz_bank.zones[k].len;
                            reused  = 1;
                            break;
                        }
                    }
                }
            }

            if (!reused) {
                uint32_t pool_lim = ul_sfz_pool_limit();
                uint32_t pool_rem = (pool_lim > ul_sfz_bank.pool_used)
                                  ? (pool_lim - ul_sfz_bank.pool_used) : 0u;
                if (frames > pool_rem)
                    frames = pool_rem;
                if (frames < 8u)
                    continue;
                pcm_off = ul_sfz_bank.pool_used;
                const uint8_t *src = sf2 + smpl_off + us_start * 2u;
                int16_t       *dst = &ul_sfz_pool[pcm_off];
                uint32_t       i;
                for (i = 0u; i < frames; i++)
                    dst[i] = (int16_t)ul_sfz_rd16(src + i * 2u);
                ul_sfz_bank.pool_used += frames;
            }

            /* Pair stereo rightSample (2) / leftSample (4) with matching split instead of dropping R */
            if (sample_type == 2u || sample_type == 4u) {
                uint32_t k;
                int paired = 0;
                for (k = 0u; k < ul_sfz_bank.zone_count; k++) {
                    ul_sfz_zone_t *ez = &ul_sfz_bank.zones[k];
                    if (!ez->is_stereo && zone_shdr[k] == sample_link &&
                        ez->lokey == lokey && ez->hikey == hikey &&
                        ez->lovel == lovel && ez->hivel == hivel) {
                        int32_t pan_cur = ul_sfz_clamp_i32(((iz.pan + pz.pan) * 63) / 500, -63, 63);
                        if (sample_type == 2u) {
                            ez->pcm_off_r  = pcm_off;
                            zone_shdr_r[k] = iz.sample_id;
                            zone_rstart[k] = us_start;
                            zone_rend[k]   = us_end;
                        } else {
                            ez->pcm_off_r  = ez->pcm_off;
                            zone_shdr_r[k] = zone_shdr[k];
                            zone_rstart[k] = zone_sstart[k];
                            zone_rend[k]   = zone_send[k];
                            ez->pcm_off    = pcm_off;
                            zone_shdr[k]   = iz.sample_id;
                            zone_sstart[k] = us_start;
                            zone_send[k]   = us_end;
                        }
                        if (frames < ez->len) {
                            ez->len = frames;
                            if (ez->loop_end > ez->len) ez->loop_end = ez->len;
                            if (ez->loop_start >= ez->loop_end) ez->loop_start = 0u;
                        }
                        ez->is_stereo = 1u;
                        ez->pan = (int8_t)((zone_pan_first[k] + pan_cur) / 2);
                        paired = 1;
                        break;
                    }
                }
                if (paired) continue;
            }

            uint32_t zi = ul_sfz_bank.zone_count++;
            ul_sfz_zone_t *z = &ul_sfz_bank.zones[zi];
            ul_sfz_zone_init_defaults(z);
            ul_sf2_copy_zstr(z->sample, UL_SFZ_PATH_LEN, sp, 20u);
            z->pcm_off         = pcm_off;
            z->len             = frames;
            z->sr_hz           = sr;
            z->rate_q16        = (uint32_t)(((uint64_t)sr << 16) / FS);
            z->lokey           = lokey;
            z->hikey           = hikey;
            z->lovel           = lovel;
            z->hivel           = hivel;
            z->pitch_keycenter = iz.root_set ? iz.overriding_root : (orig_pitch <= 127u ? orig_pitch : 60u);
            z->root_set        = iz.root_set;

            int32_t tot_cents = (iz.coarse_tune + pz.coarse_tune) * 100 +
                                iz.fine_tune + pz.fine_tune + (int32_t)pitch_corr;
            z->tune_cents      = (int16_t)ul_sfz_clamp_i32(tot_cents, -2400, 2400);
            z->exclusive_class = (uint8_t)(iz.excl_class & 0xFFu);
            zone_pan_first[zi] = ul_sfz_clamp_i32(((iz.pan + pz.pan) * 63) / 500, -63, 63);
            z->pan             = (int8_t)zone_pan_first[zi];

            int64_t ls = (int64_t)dw_loop_s + (int64_t)iz.startloop_off - (int64_t)us_start;
            int64_t le = (int64_t)dw_loop_e + (int64_t)iz.endloop_off   - (int64_t)us_start;
            if (ls < 0) ls = 0;
            if (le > (int64_t)frames) le = (int64_t)frames;

            if ((iz.sample_mode == 1u || iz.sample_mode == 3u) && le > ls + 4) {
                z->loop_mode    = (iz.sample_mode == 3u) ? UL_SFZ_LOOP_SUSTAIN : UL_SFZ_LOOP_CONTINUOUS;
                z->loop_start   = (uint32_t)ls;
                z->loop_end     = (uint32_t)le;
                z->has_loop_end = 1u;
            } else {
                z->loop_mode    = UL_SFZ_LOOP_NONE;
                z->loop_start   = 0u;
                z->loop_end     = frames;
                z->has_loop_end = 0u;
            }
            z->loaded = 1u;

            zone_shdr[zi]   = iz.sample_id;
            zone_sstart[zi] = us_start;
            zone_send[zi]   = us_end;
            ul_sfz_bank.loaded = 1u;
        }
    }

    return (int)ul_sfz_loaded_count();
}

static const ul_sfz_zone_t *ul_sfz_first_loaded_zone(void)
{
    uint32_t i;
    for (i = 0u; i < ul_sfz_bank.zone_count; i++) {
        const ul_sfz_zone_t *z = &ul_sfz_bank.zones[i];
        if (z->loaded && z->len > 0u)
            return z;
    }
    return 0;
}

static uint32_t ul_sfz_zone_count(void)
{
    return ul_sfz_bank.zone_count;
}

static uint32_t ul_sfz_loaded_count(void)
{
    uint32_t i, c = 0u;
    for (i = 0u; i < ul_sfz_bank.zone_count; i++) {
        if (ul_sfz_bank.zones[i].loaded && ul_sfz_bank.zones[i].len > 0u)
            c++;
    }
    return c;
}

/* -------- Multi-Program 16-Channel GM Backing SoundFont Bank -------- */

static void ul_gm_bank_clear(void)
{
    memset(&ul_gm_bank, 0, sizeof(ul_gm_bank));
    memset(ul_gm_bank.prog_to_slot, 0xFF, sizeof(ul_gm_bank.prog_to_slot));
}

static void ul_gm_bank_init(void)
{
    uint32_t base = UL_GM_POOL_SPLIT;
    if (ul_sfz_bank.loaded && ul_sfz_bank.pool_used > base)
        base = ul_sfz_bank.pool_used;
    if (base > UL_SFZ_POOL_SAMPLES)
        base = UL_SFZ_POOL_SAMPLES;
    ul_gm_bank_clear();
    ul_gm_bank.active    = 1u;
    ul_gm_bank.pool_base = base;
    ul_gm_bank.pool_used = base;
}

static const char *ul_gm_datapack_sf2_for_prog(uint8_t gm_prog)
{
    uint8_t p = (uint8_t)(gm_prog & 0x7Fu);
    if (p <= 1u)   return "GrandPiano.sf2";
    if (p <= 3u)   return "UprightPiano.sf2";
    if (p <= 7u)   return "FMPiano.sf2";
    if (p <= 9u)   return "Glockenspiel.sf2";
    if (p <= 11u)  return "Vibraphone.sf2";
    if (p <= 13u)  return "Marimba.sf2";
    if (p <= 15u)  return "TubularBells.sf2";
    if (p <= 23u)  return "PipeOrgan.sf2";
    if (p <= 31u)  return "ConcertHarp.sf2";
    if (p <= 39u)  return "DoubleBass.sf2";
    if (p <= 41u)  return "ChamberStrings.sf2";
    if (p <= 44u)  return "CelloSection.sf2";
    if (p == 45u)  return "Pizzicato.sf2";
    if (p <= 47u)  return "ConcertHarp.sf2";
    if (p <= 55u)  return "ChamberStrings.sf2";
    if (p <= 59u)  return "Trumpet.sf2";
    if (p <= 63u)  return "FrenchHorn.sf2";
    if (p <= 67u)  return "TenorSax.sf2";
    if (p <= 71u)  return "Clarinet.sf2";
    if (p <= 78u)  return "ConcertFlute.sf2";
    if (p == 79u)  return "Ocarina.sf2";
    if (p <= 87u)  return "FMPiano.sf2";
    if (p <= 95u)  return "ChamberStrings.sf2";
    if (p <= 103u) return "Vibraphone.sf2";
    if (p <= 111u) return "ConcertHarp.sf2";
    if (p <= 119u) return "Marimba.sf2";
    return "TubularBells.sf2";
}

static void ul_gm_clear_slot_zones(uint32_t slot_idx)
{
    uint32_t i, w = 0u;
    for (i = 0u; i < ul_gm_bank.zone_count; i++) {
        if (ul_gm_bank.zones[i].prog_slot != (uint8_t)slot_idx &&
            ul_gm_bank.zones[i].prog_slot != 0xFFu) {
            if (w != i)
                ul_gm_bank.zones[w] = ul_gm_bank.zones[i];
            w++;
        }
    }
    ul_gm_bank.zone_count = w;
    for (i = 0u; i < UL_GM_SLOTS; i++) {
        ul_gm_bank.slots[i].zone_start = 0u;
        ul_gm_bank.slots[i].zone_count = 0u;
    }
    for (i = 0u; i < w; i++) {
        uint8_t s = ul_gm_bank.zones[i].prog_slot;
        if (s < UL_GM_SLOTS) {
            if (ul_gm_bank.slots[s].zone_count == 0u)
                ul_gm_bank.slots[s].zone_start = (uint16_t)i;
            ul_gm_bank.slots[s].zone_count++;
        }
    }
}

static uint32_t ul_gm_bank_alloc_slot(uint8_t gm_prog, uint8_t is_drum)
{
    uint32_t i;
    if (!ul_gm_bank.active)
        ul_gm_bank_init();
    if (is_drum) {
        ul_gm_slot_t *ds = &ul_gm_bank.slots[UL_GM_DRUM_SLOT];
        ds->active  = 1u;
        ds->gm_prog = 0u;
        ds->is_drum = 1u;
        return UL_GM_DRUM_SLOT;
    }
    gm_prog &= 0x7Fu;
    if (ul_gm_bank.prog_to_slot[gm_prog] < UL_GM_MAX_PROGS)
        return (uint32_t)ul_gm_bank.prog_to_slot[gm_prog];

    for (i = 0u; i < UL_GM_MAX_PROGS; i++) {
        if (!ul_gm_bank.slots[i].active) {
            ul_gm_bank.slots[i].active  = 1u;
            ul_gm_bank.slots[i].gm_prog = gm_prog;
            ul_gm_bank.slots[i].is_drum = 0u;
            ul_gm_bank.prog_to_slot[gm_prog] = (uint8_t)i;
            return i;
        }
    }
    /* All 16 melodic slots occupied: evict deterministically & purge old zones */
    uint32_t evict = (uint32_t)gm_prog & (UL_GM_MAX_PROGS - 1u);
    uint8_t old_prog = ul_gm_bank.slots[evict].gm_prog & 0x7Fu;
    if (ul_gm_bank.prog_to_slot[old_prog] == evict)
        ul_gm_bank.prog_to_slot[old_prog] = 0xFFu;
    ul_gm_clear_slot_zones(evict);
    ul_gm_bank.slots[evict].active      = 1u;
    ul_gm_bank.slots[evict].gm_prog     = gm_prog;
    ul_gm_bank.slots[evict].is_drum     = 0u;
    ul_gm_bank.slots[evict].source_kind = UL_GM_SRC_NONE;
    ul_gm_bank.slots[evict].zone_count  = 0u;
    ul_gm_bank.prog_to_slot[gm_prog]    = (uint8_t)evict;
    return evict;
}

typedef struct {
    uint16_t shdr;
    uint32_t sstart;
    uint32_t send;
    uint32_t pcm_off;
    uint32_t frames;
} ul_gm_shdr_cache_t;

static int ul_gm_extract_sf2_preset(const uint8_t *sf2, const ul_sf2_toc_t *toc,
                                    uint32_t target_p, uint32_t slot_idx, uint8_t source_kind,
                                    ul_gm_shdr_cache_t *cache, uint32_t *cache_n)
{
    if (!sf2 || !toc || target_p >= toc->n_presets || slot_idx >= UL_GM_SLOTS)
        return 0;

    ul_gm_slot_t *slot = &ul_gm_bank.slots[slot_idx];
    if (slot->active && slot->source_kind != UL_GM_SRC_NONE && slot->source_kind < source_kind)
        return (int)slot->zone_count;

    ul_gm_clear_slot_zones(slot_idx);
    slot->source_kind = source_kind;

    const uint8_t *phdr = sf2 + toc->phdr_off;
    const uint8_t *pbag = sf2 + toc->pbag_off;
    const uint8_t *pgen = sf2 + toc->pgen_off;
    const uint8_t *inst = sf2 + toc->inst_off;
    const uint8_t *ibag = sf2 + toc->ibag_off;
    const uint8_t *igen = sf2 + toc->igen_off;
    const uint8_t *shdr = sf2 + toc->shdr_off;

    ul_sf2_copy_zstr(slot->name, sizeof(slot->name), phdr + target_p * 38u, 20u);

    uint32_t pb0 = ul_sfz_rd16(phdr + target_p * 38u + 24u);
    uint32_t pb1 = ul_sfz_rd16(phdr + (target_p + 1u) * 38u + 24u);
    if (pb1 >= toc->n_pbag) pb1 = toc->n_pbag - 1u;
    if (pb0 >= pb1) return 0;

    ul_sf2_gen_t p_glob;
    ul_sf2_gen_init(&p_glob, 1);
    uint32_t pb_start = pb0;
    {
        uint32_t pg0 = ul_sfz_rd16(pbag + pb0 * 4u);
        uint32_t pg1 = ul_sfz_rd16(pbag + (pb0 + 1u) * 4u);
        if (pg1 > toc->n_pgen) pg1 = toc->n_pgen;
        if (pg0 < pg1) {
            ul_sf2_gen_t probe;
            ul_sf2_gen_init(&probe, 1);
            ul_sf2_apply_gen_list(&probe, pgen, pg0, pg1);
            if (!probe.has_inst) {
                p_glob = probe;
                pb_start = pb0 + 1u;
            }
        }
    }

    uint32_t added = 0u, pb;
    uint16_t start_z = (uint16_t)ul_gm_bank.zone_count;
    for (pb = pb_start; pb < pb1 && ul_gm_bank.zone_count < UL_GM_MAX_ZONES; pb++) {
        uint32_t pg0 = ul_sfz_rd16(pbag + pb * 4u);
        uint32_t pg1 = ul_sfz_rd16(pbag + (pb + 1u) * 4u);
        if (pg1 > toc->n_pgen) pg1 = toc->n_pgen;
        if (pg0 >= pg1) continue;

        ul_sf2_gen_t pz = p_glob;
        pz.has_inst = 0u;
        ul_sf2_apply_gen_list(&pz, pgen, pg0, pg1);
        if (!pz.has_inst || pz.instrument >= toc->n_inst) continue;

        uint32_t ii  = pz.instrument;
        uint32_t ib0 = ul_sfz_rd16(inst + ii * 22u + 20u);
        uint32_t ib1 = ul_sfz_rd16(inst + (ii + 1u) * 22u + 20u);
        if (ib1 >= toc->n_ibag) ib1 = toc->n_ibag - 1u;
        if (ib0 >= ib1) continue;

        ul_sf2_gen_t i_glob;
        ul_sf2_gen_init(&i_glob, 0);
        uint32_t ib_start = ib0;
        {
            uint32_t ig0 = ul_sfz_rd16(ibag + ib0 * 4u);
            uint32_t ig1 = ul_sfz_rd16(ibag + (ib0 + 1u) * 4u);
            if (ig1 > toc->n_igen) ig1 = toc->n_igen;
            if (ig0 < ig1) {
                ul_sf2_gen_t probe;
                ul_sf2_gen_init(&probe, 0);
                ul_sf2_apply_gen_list(&probe, igen, ig0, ig1);
                if (!probe.has_sample) {
                    i_glob = probe;
                    ib_start = ib0 + 1u;
                }
            }
        }

        uint32_t ib;
        for (ib = ib_start; ib < ib1 && ul_gm_bank.zone_count < UL_GM_MAX_ZONES; ib++) {
            uint32_t ig0 = ul_sfz_rd16(ibag + ib * 4u);
            uint32_t ig1 = ul_sfz_rd16(ibag + (ib + 1u) * 4u);
            if (ig1 > toc->n_igen) ig1 = toc->n_igen;
            if (ig0 >= ig1) continue;

            ul_sf2_gen_t iz = i_glob;
            iz.has_sample = 0u;
            ul_sf2_apply_gen_list(&iz, igen, ig0, ig1);
            if (!iz.has_sample || iz.sample_id >= toc->n_shdr) continue;

            uint8_t lokey = iz.lokey > pz.lokey ? iz.lokey : pz.lokey;
            uint8_t hikey = iz.hikey < pz.hikey ? iz.hikey : pz.hikey;
            uint8_t lovel = iz.lovel > pz.lovel ? iz.lovel : pz.lovel;
            uint8_t hivel = iz.hivel < pz.hivel ? iz.hivel : pz.hivel;
            if (lokey > hikey || lovel > hivel) continue;

            const uint8_t *sp = shdr + (uint32_t)iz.sample_id * 46u;
            uint32_t dw_start    = ul_sfz_rd32(sp + 20u);
            uint32_t dw_end      = ul_sfz_rd32(sp + 24u);
            uint32_t dw_loop_s   = ul_sfz_rd32(sp + 28u);
            uint32_t dw_loop_e   = ul_sfz_rd32(sp + 32u);
            uint32_t sr          = ul_sfz_rd32(sp + 36u);
            uint8_t  orig_pitch  = sp[40];
            int8_t   pitch_corr  = (int8_t)sp[41];
            uint16_t sample_link = ul_sfz_rd16(sp + 42u);
            uint16_t sample_type = ul_sfz_rd16(sp + 44u);

            if (sample_type & 0x8000u) continue;
            if (sr < 4000u || sr > 192000u) continue;

            /* Skip redundant stereo rightSample when linked leftSample covers same split in this slot */
            if (sample_type == 2u && cache && cache_n) {
                uint32_t k;
                int dup_lr = 0;
                for (k = 0u; k < *cache_n; k++) {
                    if (cache[k].shdr == sample_link) {
                        dup_lr = 1;
                        break;
                    }
                }
                if (dup_lr) continue;
            }

            int64_t s_start = (int64_t)dw_start + (int64_t)iz.start_off;
            int64_t s_end   = (int64_t)dw_end + (int64_t)iz.end_off;
            if (s_start < 0 || s_end <= s_start + 7 || (uint64_t)s_end > (uint64_t)toc->smpl_frames_tot)
                continue;

            uint32_t us_start = (uint32_t)s_start;
            uint32_t us_end   = (uint32_t)s_end;
            uint32_t frames   = us_end - us_start;
            uint32_t pcm_off  = 0u;
            int      reused   = 0;

            if (cache && cache_n) {
                uint32_t k;
                for (k = 0u; k < *cache_n; k++) {
                    if (cache[k].shdr == iz.sample_id &&
                        cache[k].sstart == us_start &&
                        cache[k].send == us_end) {
                        pcm_off = cache[k].pcm_off;
                        frames  = cache[k].frames;
                        reused  = 1;
                        break;
                    }
                }
            }

            if (!reused) {
                uint32_t pool_rem = (UL_SFZ_POOL_SAMPLES > ul_gm_bank.pool_used)
                                  ? (UL_SFZ_POOL_SAMPLES - ul_gm_bank.pool_used) : 0u;
                if (frames > pool_rem)
                    frames = pool_rem;
                if (frames < 8u)
                    continue;
                pcm_off = ul_gm_bank.pool_used;
                const uint8_t *src = sf2 + toc->smpl_off + us_start * 2u;
                int16_t       *dst = &ul_sfz_pool[pcm_off];
                uint32_t       i;
                for (i = 0u; i < frames; i++)
                    dst[i] = (int16_t)ul_sfz_rd16(src + i * 2u);
                ul_gm_bank.pool_used += frames;
                if (cache && cache_n && *cache_n < 128u) {
                    ul_gm_shdr_cache_t *c = &cache[(*cache_n)++];
                    c->shdr    = iz.sample_id;
                    c->sstart  = us_start;
                    c->send    = us_end;
                    c->pcm_off = pcm_off;
                    c->frames  = frames;
                }
            }

            uint32_t zi = ul_gm_bank.zone_count++;
            ul_gm_zone_t *z = &ul_gm_bank.zones[zi];
            memset(z, 0, sizeof(*z));
            z->pcm_off         = pcm_off;
            z->len             = frames;
            z->rate_q16        = (uint32_t)(((uint64_t)sr << 16) / FS);
            z->lokey           = lokey;
            z->hikey           = hikey;
            z->lovel           = lovel;
            z->hivel           = hivel;
            z->pitch_keycenter = iz.root_set ? iz.overriding_root : (orig_pitch <= 127u ? orig_pitch : 60u);

            int32_t tot_cents = (iz.coarse_tune + pz.coarse_tune) * 100 +
                                iz.fine_tune + pz.fine_tune + (int32_t)pitch_corr;
            z->tune_cents      = (int16_t)ul_sfz_clamp_i32(tot_cents, -2400, 2400);
            z->exclusive_class = (uint8_t)(iz.excl_class & 0xFFu);
            z->pan             = (int8_t)ul_sfz_clamp_i32(((iz.pan + pz.pan) * 63) / 500, -63, 63);
            z->prog_slot       = (uint8_t)slot_idx;

            int64_t ls = (int64_t)dw_loop_s + (int64_t)iz.startloop_off - (int64_t)us_start;
            int64_t le = (int64_t)dw_loop_e + (int64_t)iz.endloop_off   - (int64_t)us_start;
            if (ls < 0) ls = 0;
            if (le > (int64_t)frames) le = (int64_t)frames;
            if ((iz.sample_mode == 1u || iz.sample_mode == 3u) && le > ls + 4) {
                z->loop_mode  = (iz.sample_mode == 3u) ? UL_SFZ_LOOP_SUSTAIN : UL_SFZ_LOOP_CONTINUOUS;
                z->loop_start = (uint32_t)ls;
                z->loop_end   = (uint32_t)le;
            } else {
                z->loop_mode  = UL_SFZ_LOOP_NONE;
                z->loop_start = 0u;
                z->loop_end   = frames;
            }
            z->loaded = 1u;
            added++;
        }
    }

    if (added > 0u) {
        slot->zone_start = start_z;
        slot->zone_count = (uint16_t)added;
        if (source_kind == UL_GM_SRC_SF2_GM)
            ul_gm_bank.has_gm_default = 1u;
    } else {
        slot->source_kind = UL_GM_SRC_NONE;
    }
    return (int)added;
}

static int ul_gm_bank_load_sf2_from_memory(const uint8_t *sf2, uint32_t len,
                                           const uint8_t *progs, uint32_t n_progs,
                                           int load_drums, uint8_t source_kind)
{
    ul_sf2_toc_t toc;
    ul_gm_shdr_cache_t cache[128];
    uint32_t cache_n = 0u, i, p;
    int total_zones = 0;

    if (!ul_gm_bank.active)
        ul_gm_bank_init();
    if (!ul_sf2_scan_toc(sf2, len, &toc))
        return 0;

    const uint8_t *phdr = sf2 + toc.phdr_off;

    if (progs && n_progs > 0u) {
        for (i = 0u; i < n_progs; i++) {
            uint8_t gm = progs[i] & 0x7Fu;
            uint32_t found_p = 0xFFFFFFFFu;
            for (p = 0u; p < toc.n_presets; p++) {
                uint16_t wp = ul_sfz_rd16(phdr + p * 38u + 20u);
                uint16_t wb = ul_sfz_rd16(phdr + p * 38u + 22u);
                if (wb == 0u && wp == gm) { found_p = p; break; }
            }
            if (found_p == 0xFFFFFFFFu) {
                for (p = 0u; p < toc.n_presets; p++) {
                    uint16_t wp = ul_sfz_rd16(phdr + p * 38u + 20u);
                    uint16_t wb = ul_sfz_rd16(phdr + p * 38u + 22u);
                    if (wb < 128u && wp == gm) { found_p = p; break; }
                }
            }
            if (found_p != 0xFFFFFFFFu) {
                uint32_t sl = ul_gm_bank_alloc_slot(gm, 0u);
                total_zones += ul_gm_extract_sf2_preset(sf2, &toc, found_p, sl, source_kind, cache, &cache_n);
            }
        }
    }

    if (load_drums) {
        uint32_t drum_p = 0xFFFFFFFFu;
        for (p = 0u; p < toc.n_presets; p++) {
            uint16_t wp = ul_sfz_rd16(phdr + p * 38u + 20u);
            uint16_t wb = ul_sfz_rd16(phdr + p * 38u + 22u);
            if (wb == 128u && wp == 0u) { drum_p = p; break; }
        }
        if (drum_p == 0xFFFFFFFFu) {
            for (p = 0u; p < toc.n_presets; p++) {
                uint16_t wb = ul_sfz_rd16(phdr + p * 38u + 22u);
                if (wb == 128u) { drum_p = p; break; }
            }
        }
        if (drum_p != 0xFFFFFFFFu) {
            uint32_t sl = ul_gm_bank_alloc_slot(0u, 1u);
            total_zones += ul_gm_extract_sf2_preset(sf2, &toc, drum_p, sl, source_kind, cache, &cache_n);
        }
    }

    return total_zones;
}

static int ul_gm_bank_load_sf2_single(const uint8_t *sf2, uint32_t len,
                                      uint8_t gm_prog, uint8_t is_drum,
                                      int preset_idx, uint8_t source_kind)
{
    ul_sf2_toc_t toc;
    ul_gm_shdr_cache_t cache[128];
    uint32_t cache_n = 0u;

    if (!ul_gm_bank.active)
        ul_gm_bank_init();
    if (!ul_sf2_scan_toc(sf2, len, &toc))
        return 0;

    uint32_t target_p = (preset_idx < 0) ? 0u : (uint32_t)preset_idx;
    if (target_p >= toc.n_presets)
        target_p = 0u;

    uint32_t sl = ul_gm_bank_alloc_slot(gm_prog, is_drum);
    return ul_gm_extract_sf2_preset(sf2, &toc, target_p, sl, source_kind, cache, &cache_n);
}

/* Pure-C fixed-point Q15 sine (phase in 0..65535 = 0..2*pi) */
static int32_t ul_gm_sin_q15(uint32_t ph16)
{
    uint32_t p = ph16 & 0xFFFFu;
    int neg = 0;
    if (p >= 32768u) {
        p -= 32768u;
        neg = 1;
    }
    int64_t u = (int64_t)p * (int64_t)(32768u - p);
    int32_t v = (int32_t)((4LL * u * 32767LL) / (1342177280LL - u));
    return neg ? -v : v;
}

static uint32_t ul_gm_hash_u32(uint32_t x)
{
    x ^= x >> 16;
    x *= 0x7FEB352Du;
    x ^= x >> 15;
    x *= 0x846CA68Bu;
    x ^= x >> 16;
    return x;
}

static int ul_gm_bank_ensure_fallback_prog(uint8_t gm_prog, uint8_t is_drum)
{
    uint32_t sl = ul_gm_bank_alloc_slot(gm_prog, is_drum);
    ul_gm_slot_t *slot = &ul_gm_bank.slots[sl];
    if (slot->source_kind != UL_GM_SRC_NONE && slot->zone_count > 0u)
        return (int)slot->zone_count;

    if (is_drum) {
        /* 10 synthesized drum kits covering GM percussion notes 35..81 */
        typedef struct { uint8_t lo, hi, root, excl; uint16_t len; uint8_t kind; } fb_drum_t;
        static const fb_drum_t DRUMS[] = {
            {35u, 36u, 36u, 0u, 2400u, 0u}, /* Kick */
            {37u, 37u, 37u, 0u, 900u,  2u}, /* Side Stick */
            {38u, 38u, 38u, 0u, 2200u, 1u}, /* Snare 1 */
            {39u, 39u, 39u, 0u, 2200u, 3u}, /* Hand Clap */
            {40u, 40u, 40u, 0u, 2200u, 1u}, /* Snare 2 */
            {41u, 41u, 45u, 0u, 2400u, 6u}, /* Low Floor Tom */
            {42u, 44u, 42u, 1u, 1100u, 4u}, /* Closed / Pedal Hat */
            {45u, 45u, 45u, 0u, 2400u, 6u}, /* Low Tom */
            {46u, 46u, 46u, 1u, 4400u, 5u}, /* Open Hat */
            {47u, 50u, 45u, 0u, 2400u, 6u}, /* Mid / High Tom */
            {51u, 55u, 51u, 0u, 4400u, 7u}, /* Ride / Crash / Tamb */
            {56u, 56u, 56u, 0u, 1800u, 8u}, /* Cowbell */
            {57u, 59u, 57u, 0u, 4400u, 7u}, /* Crash 2 / Ride 2 */
            {60u, 66u, 62u, 0u, 2000u, 9u}, /* Bongo / Conga / Timbale */
            {67u, 68u, 67u, 0u, 1800u, 8u}, /* Agogo */
            {69u, 74u, 70u, 0u, 1100u, 4u}, /* Cabasa / Maracas / Guiro */
            {75u, 77u, 75u, 0u, 900u,  2u}, /* Claves / Woodblock */
            {78u, 81u, 80u, 0u, 1800u, 8u}  /* Cuica / Triangle */
        };
        uint32_t kind_off[10], kind_len[10];
        uint32_t k, i;
        uint32_t rng = 0x13572468u;
        memset(kind_off, 0, sizeof(kind_off));
        memset(kind_len, 0, sizeof(kind_len));

        for (k = 0u; k < 10u; k++) {
            uint32_t want = (k == 5u || k == 7u) ? 4400u : (k == 0u || k == 6u) ? 2400u : (k == 1u || k == 3u) ? 2200u : (k == 9u) ? 2000u : (k == 8u) ? 1800u : (k == 4u) ? 1100u : 900u;
            if (UL_SFZ_POOL_SAMPLES <= 32768u) want /= 4u;
            uint32_t pool_rem = (UL_SFZ_POOL_SAMPLES > ul_gm_bank.pool_used) ? (UL_SFZ_POOL_SAMPLES - ul_gm_bank.pool_used) : 0u;
            if (want > pool_rem) want = pool_rem;
            if (want < 16u) break;

            uint32_t off = ul_gm_bank.pool_used;
            int16_t *dst = &ul_sfz_pool[off];
            uint32_t ph = 0u, ph2 = 0u;
            for (i = 0u; i < want; i++) {
                int32_t s = 0;
                uint32_t env = (want > i) ? (((want - i) * 32767u) / want) : 0u;
                env = (env * env) >> 15;
                rng = ul_gm_hash_u32(rng + i);
                int32_t nz = (int32_t)(rng & 0xFFFFu) - 32768;
                if (k == 0u) { /* Kick: 160 Hz -> 48 Hz pitch sweep */
                    uint32_t inc = 280u + (2400u * env >> 15);
                    ph += inc;
                    s = (ul_gm_sin_q15(ph) * (int32_t)(env + 8192u)) >> 15;
                } else if (k == 1u) { /* Snare */
                    ph += 540u;
                    s = ((ul_gm_sin_q15(ph) >> 1) + (nz >> 1)) * (int32_t)env >> 15;
                } else if (k == 2u) { /* Rim / Woodblock */
                    ph += 2200u;
                    s = (ul_gm_sin_q15(ph) * (int32_t)env) >> 15;
                } else if (k == 3u) { /* Clap */
                    uint32_t burst = ((i < 350u && ((i / 90u) & 1u) == 0u) || i >= 350u) ? env : (env >> 2);
                    s = (nz * (int32_t)burst) >> 15;
                } else if (k == 4u || k == 5u) { /* Closed/Open Hat */
                    ph += 7100u; ph2 += 10300u;
                    int32_t metal = (ul_gm_sin_q15(ph) + ul_gm_sin_q15(ph2)) >> 2;
                    s = ((nz + metal) * (int32_t)env) >> 16;
                } else if (k == 6u) { /* Tom */
                    uint32_t inc = 330u + (450u * env >> 15);
                    ph += inc;
                    s = (ul_gm_sin_q15(ph) * (int32_t)env) >> 15;
                } else if (k == 7u) { /* Cymbal */
                    ph += 5900u; ph2 += 8700u;
                    s = (((nz >> 1) + ul_gm_sin_q15(ph) + ul_gm_sin_q15(ph2)) * (int32_t)env) >> 16;
                } else if (k == 8u) { /* Cowbell / FM Chime */
                    ph += 1600u; ph2 += 2410u;
                    s = (((ul_gm_sin_q15(ph) + ul_gm_sin_q15(ph2)) >> 1) * (int32_t)env) >> 15;
                } else { /* Conga / Hand Drum */
                    ph += 590u + (240u * env >> 15);
                    s = (ul_gm_sin_q15(ph) * (int32_t)env) >> 15;
                }
                dst[i] = (int16_t)ul_sfz_clamp_i32((s * 26000) >> 15, -32767, 32767);
            }
            kind_off[k] = off;
            kind_len[k] = want;
            ul_gm_bank.pool_used += want;
        }

        uint16_t sz0 = (uint16_t)ul_gm_bank.zone_count;
        uint32_t added = 0u;
        for (i = 0u; i < (uint32_t)(sizeof(DRUMS) / sizeof(DRUMS[0])) && ul_gm_bank.zone_count < UL_GM_MAX_ZONES; i++) {
            uint8_t kd = DRUMS[i].kind;
            if (kind_len[kd] < 16u) continue;
            ul_gm_zone_t *z = &ul_gm_bank.zones[ul_gm_bank.zone_count++];
            memset(z, 0, sizeof(*z));
            z->pcm_off         = kind_off[kd];
            z->len             = kind_len[kd];
            z->rate_q16        = (22050u << 16) / FS;
            z->lokey           = DRUMS[i].lo;
            z->hikey           = DRUMS[i].hi;
            z->pitch_keycenter = DRUMS[i].root;
            z->lovel           = 0u;
            z->hivel           = 127u;
            z->loop_mode       = UL_SFZ_LOOP_ONE_SHOT;
            z->loop_start      = 0u;
            z->loop_end        = kind_len[kd];
            z->exclusive_class = DRUMS[i].excl;
            z->loaded          = 1u;
            z->prog_slot       = (uint8_t)sl;
            added++;
        }
        slot->source_kind = UL_GM_SRC_FALLBACK;
        slot->zone_start  = sz0;
        slot->zone_count  = (uint16_t)added;
        memcpy(slot->name, "GM Fallback Kit", 16u);
        return (int)added;
    }

    /* Melodic fallback: 512 samples = 10 cycles @ 22528 Hz -> exact A4 (440.0 Hz) loop */
    uint32_t wlen = (UL_SFZ_POOL_SAMPLES <= 32768u) ? 256u : 512u;
    uint32_t cycles = (wlen == 512u) ? 10u : 5u;
    uint32_t pool_rem = (UL_SFZ_POOL_SAMPLES > ul_gm_bank.pool_used) ? (UL_SFZ_POOL_SAMPLES - ul_gm_bank.pool_used) : 0u;
    if (wlen > pool_rem || ul_gm_bank.zone_count >= UL_GM_MAX_ZONES)
        return 0;

    uint32_t off = ul_gm_bank.pool_used;
    int16_t *dst = &ul_sfz_pool[off];
    uint8_t fam = (uint8_t)((gm_prog & 0x7Fu) >> 3);
    uint32_t i;

    for (i = 0u; i < wlen; i++) {
        uint32_t ph1 = (i * cycles * 65536u) / wlen;
        int32_t acc = 0;
        if (fam == 0u) { /* Piano / EP: warm fundamental + 2..5 harmonics */
            acc = (ul_gm_sin_q15(ph1) * 18 + ul_gm_sin_q15(ph1 * 2u) * 8 +
                   ul_gm_sin_q15(ph1 * 3u) * 4 + ul_gm_sin_q15(ph1 * 5u) * 2) >> 5;
        } else if (fam == 1u) { /* Mallet / Bell: bell-like odd partials */
            acc = (ul_gm_sin_q15(ph1) * 18 + ul_gm_sin_q15(ph1 * 3u) * 7 +
                   ul_gm_sin_q15(ph1 * 4u) * 5) >> 5;
        } else if (fam == 2u) { /* Organ: classic drawbar stack */
            acc = (ul_gm_sin_q15(ph1) * 12 + ul_gm_sin_q15(ph1 * 2u) * 10 +
                   ul_gm_sin_q15(ph1 * 3u) * 7 + ul_gm_sin_q15(ph1 * 4u) * 5 +
                   ul_gm_sin_q15(ph1 * 6u) * 3) >> 5;
        } else if (fam == 3u || fam == 13u) { /* Guitar / Ethnic Pluck */
            uint32_t h;
            for (h = 1u; h <= 6u; h++)
                acc += ul_gm_sin_q15(ph1 * h) / (int32_t)h;
            acc = (acc * 18) >> 5;
        } else if (fam == 4u) { /* Bass: deep fundamental + 2nd + 3rd */
            acc = (ul_gm_sin_q15(ph1) * 20 + ul_gm_sin_q15(ph1 * 2u) * 10 +
                   ul_gm_sin_q15(ph1 * 3u) * 4) >> 5;
        } else if (fam == 5u || fam == 6u || fam == 11u) { /* Strings / Choir / Pad */
            uint32_t h;
            for (h = 1u; h <= 7u; h++)
                acc += ul_gm_sin_q15(ph1 * h + h * 4096u) / (int32_t)h;
            acc = (acc * 16) >> 5;
        } else if (fam == 7u || fam == 8u) { /* Brass / Reed */
            uint32_t h;
            for (h = 1u; h <= 6u; h++)
                acc += (ul_gm_sin_q15(ph1 * h) * (int32_t)((h & 1u) ? 3 : 2)) / (int32_t)(h + 1u);
            acc = (acc * 14) >> 5;
        } else if (fam == 9u) { /* Pipe / Flute / Ocarina */
            int32_t h2 = (gm_prog == 79u) ? 2 : 5;
            acc = (ul_gm_sin_q15(ph1) * 26 + ul_gm_sin_q15(ph1 * 2u) * h2) >> 5;
        } else { /* Synth Lead / FX / Perc */
            acc = (ul_gm_sin_q15(ph1) * 14 + ul_gm_sin_q15(ph1 * 2u) * 8 +
                   ul_gm_sin_q15(ph1 * 3u) * 6 + ul_gm_sin_q15(ph1 * 5u) * 4) >> 5;
        }
        dst[i] = (int16_t)ul_sfz_clamp_i32((acc * 22000) >> 15, -32767, 32767);
    }
    ul_gm_bank.pool_used += wlen;

    uint16_t zidx = (uint16_t)ul_gm_bank.zone_count++;
    ul_gm_zone_t *z = &ul_gm_bank.zones[zidx];
    memset(z, 0, sizeof(*z));
    z->pcm_off         = off;
    z->len             = wlen;
    z->loop_start      = 0u;
    z->loop_end        = wlen;
    z->rate_q16        = (22528u << 16) / FS;
    z->lokey           = 0u;
    z->hikey           = 127u;
    z->pitch_keycenter = 69u;
    z->lovel           = 0u;
    z->hivel           = 127u;
    z->loop_mode       = UL_SFZ_LOOP_CONTINUOUS;
    z->loaded          = 1u;
    z->prog_slot       = (uint8_t)sl;

    slot->source_kind = UL_GM_SRC_FALLBACK;
    slot->zone_start  = zidx;
    slot->zone_count  = 1u;
    memcpy(slot->name, "GM Algo Fallback", 17u);
    return 1;
}

static const ul_gm_zone_t *ul_gm_bank_find_zone(uint8_t gm_prog, uint8_t is_drum,
                                                 uint8_t note, uint8_t vel, uint16_t *out_idx)
{
    uint32_t sl, i;
    if (out_idx) *out_idx = 0xFFFFu;
    if (!ul_gm_bank.active)
        ul_gm_bank_init();
    if (is_drum) {
        sl = UL_GM_DRUM_SLOT;
    } else {
        gm_prog &= 0x7Fu;
        sl = ul_gm_bank.prog_to_slot[gm_prog];
        if (sl >= UL_GM_MAX_PROGS || !ul_gm_bank.slots[sl].active || ul_gm_bank.slots[sl].zone_count == 0u)
            (void)ul_gm_bank_ensure_fallback_prog(gm_prog, 0u);
        sl = ul_gm_bank.prog_to_slot[gm_prog];
    }
    if (sl >= UL_GM_SLOTS || !ul_gm_bank.slots[sl].active || ul_gm_bank.slots[sl].zone_count == 0u)
        (void)ul_gm_bank_ensure_fallback_prog(gm_prog, is_drum);

    if (sl >= UL_GM_SLOTS) return 0;

    const ul_gm_zone_t *best = 0;
    uint16_t best_idx = 0xFFFFu;
    int32_t best_dist = 9999;

    for (i = 0u; i < ul_gm_bank.zone_count; i++) {
        const ul_gm_zone_t *z = &ul_gm_bank.zones[i];
        if (!z->loaded || z->len == 0u || z->prog_slot != (uint8_t)sl) continue;
        if (note >= z->lokey && note <= z->hikey && vel >= z->lovel && vel <= z->hivel) {
            if (out_idx) *out_idx = (uint16_t)i;
            return z;
        }
        int32_t d = (int32_t)note - (int32_t)z->pitch_keycenter;
        if (d < 0) d = -d;
        if (d < best_dist) {
            best_dist = d;
            best = z;
            best_idx = (uint16_t)i;
        }
    }
    if (out_idx) *out_idx = best_idx;
    return best;
}

/* v5.47 NPU Studio Forge: load a single PCM16/24/32/F32 WAV across key range 0..127 into #4 SAMPLE. */
static int ul_sfz_load_single_wav_mem(uint8_t slot, const uint8_t *wav_buf, uint32_t wav_len)
{
    uint32_t pos = 12u, root_key = 60u;
    (void)slot;
    if (!wav_buf || wav_len < 44u)
        return 0;
    if (memcmp(wav_buf, "RIFF", 4) != 0 || memcmp(wav_buf + 8, "WAVE", 4) != 0)
        return 0;
    while (pos + 8u <= wav_len) {
        uint32_t csz = ul_sfz_rd32(wav_buf + pos + 4u);
        uint32_t avail = wav_len - (pos + 8u);
        uint32_t cuse = csz <= avail ? csz : avail;
        if (memcmp(wav_buf + pos, "smpl", 4) == 0 && cuse >= 16u) {
            uint32_t unity = ul_sfz_rd32(wav_buf + pos + 8u + 12u);
            if (unity <= 127u) root_key = unity;
        }
        if (csz > avail) break;
        pos += 8u + ((csz + 1u) & ~1u);
    }
    ul_sfz_bank.zone_count = 1u;
    ul_sfz_bank.pool_used = 0u;
    ul_sfz_bank.loaded = 0u;
    ul_sfz_zone_init_defaults(&ul_sfz_bank.zones[0]);
    ul_sfz_bank.zones[0].lokey = 0u;
    ul_sfz_bank.zones[0].hikey = 127u;
    ul_sfz_bank.zones[0].pitch_keycenter = (uint8_t)root_key;
    ul_sfz_bank.zones[0].sample[0] = 0;
    return ul_sfz_load_wav_memory(0u, wav_buf, wav_len);
}

#endif /* UNLEASHED_UL_MULTISAMPLE_C */
