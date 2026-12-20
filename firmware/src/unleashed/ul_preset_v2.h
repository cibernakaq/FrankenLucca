/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * v2.50 Universal Preset Architecture (ULP2 / ULB2):
 *   - Backward-compatible 80-byte ul_ulp1_rec_t base record (valid for all engines 0..NENGINES-1)
 *   - 16-byte ul_ulp2_hdr_t + variable TLV payload:
 *       "META": full 32-char name, 20-char author, 16-char tags, 8 macros
 *       "WTBL": 1..6 wavetable bindings (scene, osc, wt_hash, wt_name[24])
 *       "SMAT": 1..16 (up to UL_SMAT_SLOTS) Super-Matrix routes applied to ul_smat[ti][slot]
 *       "MODQ": LFO2 quick params + MSEG mode/rate + valid-masked 8 macros
 *       "SX2P": Surge 2 raw ul_sx2_cfg_t extension blob (guarded by UNLEASHED_UL_SURGE2_STATE_H)
 *       "SGTX": VOX SING bilingual text payload (TLV or trailing 68-byte legacy trailer)
 *   - Lightweight ul_lib_meta_t index entry for unified RAM preset library
 */
#ifndef UNLEASHED_UL_PRESET_V2_H
#define UNLEASHED_UL_PRESET_V2_H

#pragma pack(push, 1)
#ifndef UL_ULP1_REC_DEFINED
#define UL_ULP1_REC_DEFINED 1
typedef struct __attribute__((packed)) {
    char     magic[4];
    uint8_t  engine;
    uint8_t  flags;
    uint8_t  fenv;
    int8_t   trim_off;
    int16_t  e[8];
    uint8_t  env[4];
    uint8_t  fx_send[4];
    uint8_t  f2_type;
    uint8_t  f2_cut;
    uint8_t  f2_res;
    uint8_t  f2_drv;
    uint8_t  f2_env;
    uint8_t  fold_type;
    uint8_t  fold_amt;
    uint8_t  sub_lvl;
    uint8_t  sub_oct;
    uint8_t  drift;
    uint8_t  du_eng;
    uint8_t  du_topo;
    uint8_t  du_mix;
    uint8_t  du_shape;
    uint8_t  du_xmod;
    uint8_t  rsv0;
    uint8_t  ins1[5];
    uint8_t  ins2[5];
    uint8_t  ins3[5];
    uint8_t  rsv[5];
    char     name[12];
} ul_ulp1_rec_t;

typedef int ul_ulp1_sz_chk[(sizeof(ul_ulp1_rec_t) == 80u) ? 1 : -1];
#endif

#define ULP2_VERSION        1u
#define ULP2_FLG_MONO       (1u << 0)
#define ULP2_FLG_CAT2_SH    1u
#define ULP2_FLG_CAT2_MASK  (0x1Fu << 1)
#define ULP2_FLG_HAS_SMAT   (1u << 6)
#define ULP2_FLG_HAS_WT     (1u << 7)
#define ULP2_FLG_HAS_SX2P   (1u << 8)

typedef struct __attribute__((packed)) {
    char     magic[4];      /* "ULP2" */
    uint16_t version;       /* 1 */
    uint16_t flags;         /* bit 0 = mono, bits 1..5 = cat2 (0..31), bit 6 = has_smat, bit 7 = has_wt, bit 8 = has_sx2p */
    uint8_t  engine;
    uint8_t  cat2;
    uint16_t rsv;
    uint32_t payload_sz;
} ul_ulp2_hdr_t;

typedef int ul_ulp2_hdr_sz_chk[(sizeof(ul_ulp2_hdr_t) == 16u) ? 1 : -1];

typedef struct __attribute__((packed)) {
    char     magic[4];      /* "ULB2" */
    uint16_t count;
    uint16_t version;       /* 1 */
} ul_ulb2_hdr_t;

typedef int ul_ulb2_hdr_sz_chk[(sizeof(ul_ulb2_hdr_t) == 8u) ? 1 : -1];

typedef struct __attribute__((packed)) {
    char     tag[4];
    uint32_t len;
} ul_ulp2_tlv_t;

typedef struct __attribute__((packed)) {
    uint8_t name_len;
    char    name[32];
    uint8_t auth_len;
    char    author[20];
    uint8_t tag_len;
    char    tags[16];
    uint8_t macros[8];
} ul_ulp2_meta_t;

typedef int ul_ulp2_meta_sz_chk[(sizeof(ul_ulp2_meta_t) == 79u) ? 1 : -1];

typedef struct __attribute__((packed)) {
    uint8_t  scene;
    uint8_t  osc;
    uint32_t wt_hash;
    char     wt_name[24];
} ul_ulp2_wtbl_ent_t;

typedef int ul_ulp2_wtbl_ent_sz_chk[(sizeof(ul_ulp2_wtbl_ent_t) == 30u) ? 1 : -1];

typedef struct __attribute__((packed)) {
    uint8_t src;
    uint8_t dst;
    uint8_t curve;
    uint8_t pol;
    int8_t  amt;
    uint8_t flags;
} ul_ulp2_smat_ent_t;

typedef int ul_ulp2_smat_ent_sz_chk[(sizeof(ul_ulp2_smat_ent_t) == 6u) ? 1 : -1];

typedef struct __attribute__((packed)) {
    uint8_t lfo2_rate;
    uint8_t lfo2_wave;
    uint8_t lfo2_fade;
    uint8_t mseg_mode;
    uint8_t mseg_rate;
    uint8_t macros_valid_mask;
    uint8_t macros[8];
} ul_ulp2_modq_t;

typedef int ul_ulp2_modq_sz_chk[(sizeof(ul_ulp2_modq_t) == 14u) ? 1 : -1];
#pragma pack(pop)

typedef struct {
    char     full_name[33];
    char     author[21];
    char     tags[17];
    char     wt_name[25];
    uint32_t wt_hash;
    uint8_t  cat2;
    uint8_t  has_smat;
    uint8_t  has_sx2p;
} ul_lib_meta_t;

static inline uint16_t ul_ulp2_rd16(const uint8_t *b)
{
    uint16_t v;
    memcpy(&v, b, 2u);
    return v;
}

static inline uint32_t ul_ulp2_rd32(const uint8_t *b)
{
    uint32_t v;
    memcpy(&v, b, 4u);
    return v;
}

static inline void ul_ulp2_wr16(uint8_t *b, uint16_t v)
{
    memcpy(b, &v, 2u);
}

static inline void ul_ulp2_wr32(uint8_t *b, uint32_t v)
{
    memcpy(b, &v, 4u);
}

/* Optional runtime hooks for Batch 2A (Surge 2 wavetables & extended state) */
static int (*ul_sx2_apply_blob_fn)(uint32_t ti, const uint8_t *ptr, uint32_t len);
static int (*ul_wt_resolve_bind_fn)(uint32_t ti, uint8_t scene, uint8_t osc, uint32_t wt_hash, const char *wt_name);

#ifndef UL_SX2_HOOKS_DEFINED
#define UL_SX2_HOOKS_DEFINED 1
static int ul_sx2_apply_blob(uint32_t ti, const uint8_t *ptr, uint32_t len)
{
    if (ul_sx2_apply_blob_fn)
        return ul_sx2_apply_blob_fn(ti, ptr, len);
#ifdef UNLEASHED_UL_SURGE2_STATE_H
    if (ti < NTRK && ptr && len == sizeof(ul_sx2_cfg_t)) {
        memcpy(&ul_sx2_cfg[ti], ptr, sizeof(ul_sx2_cfg_t));
        return 1;
    }
    return 0;
#else
    (void)ti; (void)ptr; (void)len;
    return 0;
#endif
}

static int ul_wt_resolve_and_bind(uint32_t ti, uint8_t scene, uint8_t osc, uint32_t wt_hash, const char *wt_name)
{
    if (ul_wt_resolve_bind_fn)
        return ul_wt_resolve_bind_fn(ti, scene, osc, wt_hash, wt_name);
#ifdef UNLEASHED_UL_SURGE2_STATE_H
    (void)ti; (void)scene; (void)osc; (void)wt_hash; (void)wt_name;
    return 0;
#else
#ifdef UNLEASHED_ENG_DWAVE_C
    if (ti < NTRK && trk[ti].eng_req % NENGINES == ENGI_DWAVE && (wt_hash || (wt_name && wt_name[0]))) {
        uint32_t i, h = wt_hash ? wt_hash : dwv_name_hash(wt_name);
        for (i = 0u; i < dwv_xcount; i++) {
            if ((wt_hash && dwv_xhash[i] == wt_hash) ||
                (wt_name && wt_name[0] && dwv_name_hash(dwv_xtab[i].name) == h)) {
                trk[ti].p[P_E0] = (int16_t)(DWV_NTF + DWV_NU + i);
                return 1;
            }
        }
    }
#else
    (void)ti; (void)wt_hash; (void)wt_name;
#endif
    (void)scene; (void)osc;
    return 0;
#endif
}
#endif /* UL_SX2_HOOKS_DEFINED */

static void ul_ulp2_copy_zstr(char *dst, uint32_t cap, const char *src, uint32_t slen)
{
    uint32_t i, lim;
    if (!dst || !cap) return;
    lim = cap - 1u;
    if (slen < lim) lim = slen;
    for (i = 0u; i < lim && src[i]; i++)
        dst[i] = src[i];
    dst[i] = 0;
}

static void ul_ulp2_extract_meta(const ul_ulp1_rec_t *base, const ul_ulp2_hdr_t *hdr,
                                 const uint8_t *payload, uint32_t payload_sz,
                                 ul_lib_meta_t *out)
{
    uint32_t off = 0u;
    if (!out) return;
    memset(out, 0, sizeof *out);
    if (base) {
        uint32_t c1 = (base->flags >> 1) & 15u;
        ul_ulp2_copy_zstr(out->full_name, sizeof out->full_name, base->name, sizeof base->name);
#ifdef FELUCCA_CATEGORY
        if (c1 > 0u && c1 < CAT_N)
            out->cat2 = (uint8_t)cat2_from_legacy(c1);
        else
            out->cat2 = (uint8_t)cat2_from_legacy(cat_of_engine(base->engine));
#else
        out->cat2 = (uint8_t)c1;
#endif
    }
    if (hdr) {
        uint8_t c2 = hdr->cat2;
        if (!c2)
            c2 = (uint8_t)((hdr->flags & ULP2_FLG_CAT2_MASK) >> ULP2_FLG_CAT2_SH);
#ifdef FELUCCA_CATEGORY
        if (c2 > 0u && c2 < CAT2_N)
            out->cat2 = c2;
#else
        if (c2 > 0u)
            out->cat2 = c2;
#endif
        if (hdr->flags & ULP2_FLG_HAS_SMAT)
            out->has_smat = 1u;
        if (hdr->flags & ULP2_FLG_HAS_SX2P)
            out->has_sx2p = 1u;
    }
    if (!payload || payload_sz < sizeof(ul_ulp2_tlv_t))
        return;
    while (off + sizeof(ul_ulp2_tlv_t) <= payload_sz) {
        const uint8_t *tag = payload + off;
        uint32_t len = ul_ulp2_rd32(payload + off + 4u);
        const uint8_t *data = payload + off + 8u;
        if (len > payload_sz - (off + 8u))
            break;
        if (memcmp(tag, "META", 4u) == 0 && len >= sizeof(ul_ulp2_meta_t)) {
            const ul_ulp2_meta_t *m = (const ul_ulp2_meta_t *)data;
            uint32_t nl = m->name_len <= 32u ? m->name_len : 32u;
            uint32_t al = m->auth_len <= 20u ? m->auth_len : 20u;
            uint32_t tl = m->tag_len  <= 16u ? m->tag_len  : 16u;
            if (nl > 0u && m->name[0])
                ul_ulp2_copy_zstr(out->full_name, sizeof out->full_name, m->name, nl);
            if (al > 0u && m->author[0])
                ul_ulp2_copy_zstr(out->author, sizeof out->author, m->author, al);
            if (tl > 0u && m->tags[0]) {
                ul_ulp2_copy_zstr(out->tags, sizeof out->tags, m->tags, tl);
#ifdef FELUCCA_CATEGORY
                if (!out->cat2 || out->cat2 == CAT2_OTHER) {
                    uint32_t tc = cat2_of_name(out->tags);
                    if (tc != CAT2_NONE)
                        out->cat2 = (uint8_t)tc;
                }
#endif
            }
        } else if (memcmp(tag, "WTBL", 4u) == 0 && len >= 1u + sizeof(ul_ulp2_wtbl_ent_t)) {
            uint8_t cnt = data[0];
            if (cnt >= 1u) {
                ul_ulp2_wtbl_ent_t ent;
                memcpy(&ent, data + 1u, sizeof ent);
                out->wt_hash = ent.wt_hash;
                ul_ulp2_copy_zstr(out->wt_name, sizeof out->wt_name, ent.wt_name, sizeof ent.wt_name);
            }
        } else if (memcmp(tag, "SMAT", 4u) == 0 && len >= 1u) {
            if (data[0] > 0u)
                out->has_smat = 1u;
        } else if (memcmp(tag, "SX2P", 4u) == 0 && len > 0u) {
            out->has_sx2p = 1u;
        }
        off += 8u + len;
    }
}

static void ul_ulp2_apply_sgtx(uint32_t ti, const uint8_t *sg_body, uint32_t len)
{
#ifdef UNLEASHED_UL_SING_G2P_C
    uint8_t nlen;
    char sb[UL_SING_TXT_MAX + 1u];
    if (ti >= NTRK || !sg_body || len < 4u)
        return;
    nlen = sg_body[3] > UL_SING_TXT_MAX ? UL_SING_TXT_MAX : sg_body[3];
    if ((uint32_t)nlen > len - 4u)
        nlen = (uint8_t)(len - 4u);
    memcpy(sb, sg_body + 4u, nlen);
    sb[nlen] = 0;
    ul_sing_cfg[ti].adv_mode = sg_body[1] % SING_ADV_N;
    ul_sing_cfg[ti].speed    = sg_body[2] > 127u ? 127u : sg_body[2];
    ul_sing_set_text(ti, sb, sg_body[0] % SING_LANG_N);
#else
    (void)ti; (void)sg_body; (void)len;
#endif
}

static void ul_ulp2_apply_payload(track_t *t, const ul_ulp2_hdr_t *hdr,
                                  const uint8_t *payload, uint32_t payload_sz)
{
    uint32_t ti, off = 0u, k;
    int modq_set_macros = 0;
    uint8_t meta_macros[8];
    int has_meta = 0;
    (void)hdr;
    if (!t) return;
    ti = trk_index(t) % NTRK;
    memset(meta_macros, 0, sizeof meta_macros);

    /* Always clear SMAT, VIA, and macros on ULP2 load so unused slots never linger */
    memset(ul_smat[ti], 0, sizeof ul_smat[ti]);
    memset(ul_smat_via[ti], 0, sizeof ul_smat_via[ti]);
#ifdef UNLEASHED_UL_SMAT_C
    ul_smat_refresh_flags(ti);
#endif
    ul_duell_reset_macros(ti);
#ifdef UNLEASHED_UL_SURGE2_STATE_H
    ul_sx2_reset(ti);
#endif

    if (!payload || payload_sz < sizeof(ul_ulp2_tlv_t))
        return;

    /* Pass 1: apply META, SMAT, MODQ, SX2P, SGTX (before WTBL so ul_sx2_reset inside SX2P never wipes WTBL) */
    while (off + sizeof(ul_ulp2_tlv_t) <= payload_sz) {
        const uint8_t *tag = payload + off;
        uint32_t len = ul_ulp2_rd32(payload + off + 4u);
        const uint8_t *data = payload + off + 8u;
        if (len > payload_sz - (off + 8u))
            break;

        if (memcmp(tag, "META", 4u) == 0 && len >= sizeof(ul_ulp2_meta_t)) {
            const ul_ulp2_meta_t *m = (const ul_ulp2_meta_t *)data;
            memcpy(meta_macros, m->macros, 8u);
            has_meta = 1;
        } else if (memcmp(tag, "SMAT", 4u) == 0 && len >= 1u) {
            uint32_t cnt = data[0];
            uint32_t slot;
            if (cnt > UL_SMAT_SLOTS) cnt = UL_SMAT_SLOTS;
            for (slot = 0u; slot < cnt && 1u + (slot + 1u) * sizeof(ul_ulp2_smat_ent_t) <= len; slot++) {
                ul_ulp2_smat_ent_t ent;
                int32_t a;
                memcpy(&ent, data + 1u + slot * sizeof(ul_ulp2_smat_ent_t), sizeof ent);
                a = (int32_t)ent.amt;
                if (a < -100) a = -100;
                if (a > 100)  a = 100;
                ul_smat[ti][slot].src   = ent.src < SM_SRC_N ? ent.src : 0u;
                ul_smat[ti][slot].dst   = ent.dst < SM_DST_N ? ent.dst : 0u;
                ul_smat[ti][slot].curve = ent.curve < SM_CRV_N ? ent.curve : 0u;
                ul_smat[ti][slot].pol   = ent.pol < SM_POL_N ? ent.pol : 0u;
                ul_smat[ti][slot].amt   = (int8_t)a;
                ul_smat[ti][slot].flags = ent.flags;
            }
#ifdef UNLEASHED_UL_SMAT_C
            ul_smat_refresh_flags(ti);
#endif
        } else if (memcmp(tag, "SMVA", 4u) == 0 && len >= 1u) {
            uint32_t cnt = data[0];
            uint32_t w;
            for (w = 0u; w < cnt && 1u + (w + 1u) * 2u <= len; w++) {
                uint8_t slot = data[1u + w * 2u];
                uint8_t vsrc = data[2u + w * 2u];
                if (slot < UL_SMAT_SLOTS)
                    ul_smat_via[ti][slot] = vsrc < SM_SRC_N ? vsrc : 0u;
            }
        } else if (memcmp(tag, "MODQ", 4u) == 0 && len >= sizeof(ul_ulp2_modq_t)) {
            ul_ulp2_modq_t mq;
            memcpy(&mq, data, sizeof mq);
#ifdef UNLEASHED_CARAVEL_LFO2_H
            lfo2_ensure_defaults();
            lfo2_cfg[ti].p[L2_RATE] = mq.lfo2_rate <= 127u ? mq.lfo2_rate : 127u;
            lfo2_cfg[ti].p[L2_WAVE] = mq.lfo2_wave <= 6u ? mq.lfo2_wave : 0u;
            lfo2_cfg[ti].p[L2_FADE] = mq.lfo2_fade <= 127u ? mq.lfo2_fade : 127u;
#endif
            ul_mseg_cfg[ti].mode = mq.mseg_mode < MSEG_MODE_N ? mq.mseg_mode : 0u;
            ul_mseg_cfg[ti].rate = mq.mseg_rate <= 127u ? mq.mseg_rate : 64u;
            for (k = 0u; k < 8u; k++) {
                if ((mq.macros_valid_mask >> k) & 1u) {
                    int32_t mv = (int32_t)(int8_t)mq.macros[k];
                    if (mv < -100) mv = -100;
                    if (mv > 100)  mv = 100;
                    ul_mac_v[ti][k] = (int8_t)mv;
                }
            }
            if (mq.macros_valid_mask)
                modq_set_macros = 1;
        } else if (memcmp(tag, "SX2P", 4u) == 0 && len > 0u) {
            (void)ul_sx2_apply_blob(ti, data, len);
        } else if (memcmp(tag, "SGTX", 4u) == 0 && len >= 4u) {
            ul_ulp2_apply_sgtx(ti, data, len);
        }

        off += 8u + len;
    }

    /* Pass 2: apply WTBL after SX2P so Surge 2 wavetable bindings remain intact */
    off = 0u;
    while (off + sizeof(ul_ulp2_tlv_t) <= payload_sz) {
        const uint8_t *tag = payload + off;
        uint32_t len = ul_ulp2_rd32(payload + off + 4u);
        const uint8_t *data = payload + off + 8u;
        if (len > payload_sz - (off + 8u))
            break;
        if (memcmp(tag, "WTBL", 4u) == 0 && len >= 1u) {
            uint32_t cnt = data[0];
            uint32_t i;
            if (cnt > 6u) cnt = 6u;
            for (i = 0u; i < cnt && 1u + (i + 1u) * sizeof(ul_ulp2_wtbl_ent_t) <= len; i++) {
                ul_ulp2_wtbl_ent_t ent;
                char wnm[25];
                memcpy(&ent, data + 1u + i * sizeof(ul_ulp2_wtbl_ent_t), sizeof ent);
                ul_ulp2_copy_zstr(wnm, sizeof wnm, ent.wt_name, sizeof ent.wt_name);
                (void)ul_wt_resolve_and_bind(ti, ent.scene, ent.osc, ent.wt_hash, wnm);
            }
        }
        off += 8u + len;
    }

    if (has_meta && !modq_set_macros) {
        for (k = 0u; k < 8u; k++) {
            int32_t mv = (int32_t)(int8_t)meta_macros[k];
            if (mv < -100) mv = -100;
            if (mv > 100)  mv = 100;
            ul_mac_v[ti][k] = (int8_t)mv;
        }
    }
}

#endif /* UNLEASHED_UL_PRESET_V2_H */
