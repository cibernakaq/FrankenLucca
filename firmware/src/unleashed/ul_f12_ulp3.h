/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * Shared schemas, TLV helpers, CRC32 & prototypes for:
 *   1. ".f12" ("F12T") TLV Full-State Project Format (project.c + fs1_ul.c)
 *   2. "ULP3" Multi-Engine Meta-Preset Format (upreset.c + fs1_ul.c)
 *   3. ED_CRV op 87 ns=0 chunked SysEx transport (editor_crv.c) */
#ifndef UNLEASHED_UL_F12_ULP3_H
#define UNLEASHED_UL_F12_ULP3_H

#include <stdint.h>

#define F12_MAGIC_STR   "F12T"
#define F12_VERSION     1u
#define F12_HDR_SZ      16u

#define ULP3_MAGIC_STR  "ULP3"
#define ULP3_VERSION    1u
#define ULP3_HDR_SZ     16u

#define UL_TLV_HDR_SZ   8u

#pragma pack(push, 1)
typedef struct __attribute__((packed)) {
    char     magic[4];    /* "F12T" */
    uint16_t ver;         /* 1 */
    uint16_t ntrk;        /* NTRK (1..8) */
    uint32_t total_len;   /* header + all TLV chunks */
    uint32_t crc32;       /* IEEE-802.3 CRC32 over [0..total_len-1] with crc32=0 */
} f12_hdr_t;

typedef struct __attribute__((packed)) {
    char     magic[4];    /* "ULP3" */
    uint16_t ver;         /* 1 */
    uint8_t  nparts;      /* 1..NTRK */
    uint8_t  routing_mode;/* PT_MONO .. PT_RND */
    uint32_t payload_sz;  /* byte length of TLV chunks following 16B header */
    uint32_t crc32;       /* IEEE-802.3 CRC32 over header (with crc32=0) + payload */
} ul_ulp3_hdr_t;

typedef struct __attribute__((packed)) {
    char     tag[4];
    uint32_t len;
} ul_tlv8_t;
#pragma pack(pop)

typedef int ul_f12_hdr_sz_chk[(sizeof(f12_hdr_t) == F12_HDR_SZ) ? 1 : -1];
typedef int ul_ulp3_hdr_sz_chk[(sizeof(ul_ulp3_hdr_t) == ULP3_HDR_SZ) ? 1 : -1];
typedef int ul_tlv8_sz_chk[(sizeof(ul_tlv8_t) == UL_TLV_HDR_SZ) ? 1 : -1];

typedef struct {
    uint8_t key_lo[8];
    uint8_t key_hi[8];
    uint8_t vel_lo[8];
    uint8_t vel_hi[8];
    int8_t  transpose[8];
    uint8_t include_steps; /* 1 = include non-empty pattern steps in ARPP */
    uint8_t routing_mode;  /* 0xFF = use current parts_mode() */
} ul_ulp3_opts_t;

typedef struct {
    uint8_t key_lo;
    uint8_t key_hi;
    uint8_t vel_lo;
    uint8_t vel_hi;
    int8_t  transpose;
    uint8_t active;
} ul_ulp3_part_meta_t;

typedef struct {
    uint8_t              valid;
    uint8_t              nparts;
    uint8_t              routing_mode;
    uint8_t              cat2;
    char                 name[33];
    char                 author[21];
    char                 tags[17];
    ul_ulp3_part_meta_t  part[NTRK];
} ul_ulp3_state_t;

static ul_ulp3_state_t ul_ulp3_state __attribute__((section(".pool")));

static inline uint16_t ul_f12_rd16(const uint8_t *b)
{
    return (uint16_t)b[0] | ((uint16_t)b[1] << 8);
}

static inline uint32_t ul_f12_rd32(const uint8_t *b)
{
    return (uint32_t)b[0] | ((uint32_t)b[1] << 8) |
           ((uint32_t)b[2] << 16) | ((uint32_t)b[3] << 24);
}

static inline void ul_f12_wr16(uint8_t *b, uint16_t v)
{
    b[0] = (uint8_t)(v & 0xFFu);
    b[1] = (uint8_t)(v >> 8);
}

static inline void ul_f12_wr32(uint8_t *b, uint32_t v)
{
    b[0] = (uint8_t)(v & 0xFFu);
    b[1] = (uint8_t)((v >> 8) & 0xFFu);
    b[2] = (uint8_t)((v >> 16) & 0xFFu);
    b[3] = (uint8_t)((v >> 24) & 0xFFu);
}

static uint32_t ul_f12_crc32_upd(uint32_t crc, const uint8_t *p, uint32_t len)
{
    uint32_t i, b;
    crc ^= 0xFFFFFFFFu;
    for (i = 0u; i < len; i++) {
        crc ^= (uint32_t)p[i];
        for (b = 0u; b < 8u; b++)
            crc = (crc & 1u) ? ((crc >> 1) ^ 0xEDB88320u) : (crc >> 1);
    }
    return crc ^ 0xFFFFFFFFu;
}

static uint32_t ul_f12_hdr_crc32(const uint8_t *buf, uint32_t total_len, uint32_t crc_off)
{
    uint32_t crc = 0u;
    static const uint8_t ZERO4[4] = {0u, 0u, 0u, 0u};
    if (!buf || total_len < crc_off + 4u)
        return 0u;
    if (crc_off > 0u)
        crc = ul_f12_crc32_upd(crc, buf, crc_off);
    crc = ul_f12_crc32_upd(crc, ZERO4, 4u);
    if (total_len > crc_off + 4u)
        crc = ul_f12_crc32_upd(crc, buf + crc_off + 4u, total_len - (crc_off + 4u));
    return crc;
}

/* Streaming TLV writer cursor */
typedef struct {
    uint8_t *buf;
    uint32_t cap;
    uint32_t pos;
    uint8_t  overflow;
} ul_tlv_wr_t;

static inline void ul_tlv_wr_init(ul_tlv_wr_t *w, uint8_t *buf, uint32_t cap, uint32_t start_pos)
{
    w->buf = buf;
    w->cap = cap;
    w->pos = start_pos;
    w->overflow = (!buf || start_pos > cap) ? 1u : 0u;
}

static inline uint32_t ul_tlv_begin(ul_tlv_wr_t *w, const char tag[4])
{
    uint32_t hdr_pos;
    if (w->overflow || w->pos + UL_TLV_HDR_SZ > w->cap) {
        w->overflow = 1u;
        return 0xFFFFFFFFu;
    }
    hdr_pos = w->pos;
    memcpy(w->buf + hdr_pos, tag, 4u);
    ul_f12_wr32(w->buf + hdr_pos + 4u, 0u);
    w->pos += UL_TLV_HDR_SZ;
    return hdr_pos;
}

static inline void ul_tlv_end(ul_tlv_wr_t *w, uint32_t hdr_pos)
{
    if (hdr_pos == 0xFFFFFFFFu || w->overflow || w->pos < hdr_pos + UL_TLV_HDR_SZ) {
        w->overflow = 1u;
        return;
    }
    ul_f12_wr32(w->buf + hdr_pos + 4u, w->pos - (hdr_pos + UL_TLV_HDR_SZ));
}

static inline void ul_tlv_put_bytes(ul_tlv_wr_t *w, const void *src, uint32_t len)
{
    if (w->overflow) return;
    if (len > w->cap - w->pos) {
        w->overflow = 1u;
        return;
    }
    if (len && src)
        memcpy(w->buf + w->pos, src, len);
    else if (len)
        memset(w->buf + w->pos, 0, len);
    w->pos += len;
}

static inline void ul_tlv_put_u8(ul_tlv_wr_t *w, uint8_t v)
{
    ul_tlv_put_bytes(w, &v, 1u);
}

static inline void ul_tlv_put_u16(ul_tlv_wr_t *w, uint16_t v)
{
    uint8_t b[2];
    ul_f12_wr16(b, v);
    ul_tlv_put_bytes(w, b, 2u);
}

static inline void ul_tlv_put_u32(ul_tlv_wr_t *w, uint32_t v)
{
    uint8_t b[4];
    ul_f12_wr32(b, v);
    ul_tlv_put_bytes(w, b, 4u);
}

static inline void ul_tlv_write_chunk(ul_tlv_wr_t *w, const char tag[4], const void *data, uint32_t len)
{
    uint32_t h = ul_tlv_begin(w, tag);
    ul_tlv_put_bytes(w, data, len);
    ul_tlv_end(w, h);
}

static inline int ul_tlv_next(const uint8_t *buf, uint32_t end, uint32_t *pos_io,
                              char out_tag[4], const uint8_t **out_data, uint32_t *out_len)
{
    uint32_t pos = *pos_io, len;
    if (pos >= end || end - pos < UL_TLV_HDR_SZ)
        return 0;
    memcpy(out_tag, buf + pos, 4u);
    len = ul_f12_rd32(buf + pos + 4u);
    if (len > end - (pos + UL_TLV_HDR_SZ))
        return -1;
    *out_data = buf + pos + UL_TLV_HDR_SZ;
    *out_len = len;
    *pos_io = pos + UL_TLV_HDR_SZ + len;
    return 1;
}

/* Public APIs implemented in upreset.c and project.c */
static uint32_t ulp3_build_from_track_mask(uint32_t track_mask, const ul_ulp3_opts_t *opts,
                                           const char *name, const char *author,
                                           const char *tags, uint8_t cat2,
                                           uint8_t *dst, uint32_t cap);
static int ulp3_apply(const uint8_t *buf, uint32_t len);

static uint32_t proj_save_f12(uint8_t *buf, uint32_t cap);
static int proj_load_f12(const uint8_t *buf, uint32_t len);

#endif /* UNLEASHED_UL_F12_ULP3_H */
