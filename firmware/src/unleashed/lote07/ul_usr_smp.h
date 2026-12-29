/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 * Lote 07 (v0.24): User Sample Loading (/data/samples/<name>.wav) for #50 GRNSM (USR1..USR4)
 *   - Supports PCM 8/16/24/32-bit, IEEE Float 32-bit, WAVE_FORMAT_EXTENSIBLE (mono/stereo/N-ch)
 *   - Preserves sample rate pitch compensation and RIFF 'smpl' MIDI unity note + sustain loop
 *   - Exports 16-bit mono PCM WAV (+ optional 'smpl' chunk) back to /data/samples/<name>.wav */
#ifndef UNLEASHED_UL_USR_SMP_H
#define UNLEASHED_UL_USR_SMP_H

#define UL_USR_SMP_SLOTS  4u
#if !defined(__PI32V2__)
#define UL_USR_SMP_MAX    1048576u /* ~23.77 s @ 44.1 kHz per slot (4 x 2 MiB = 8 MiB in .pool) */
#else
#define UL_USR_SMP_MAX    524288u  /* ~11.88 s @ 44.1 kHz per slot (4 x 1 MiB = 4 MiB in .pool) */
#endif
#define UL_USR_NAME_LEN   24u

typedef struct {
    uint32_t len;
    uint32_t loop_s;
    uint32_t loop_e;
    uint32_t rate_q16;
    uint32_t sr_hz;
    int16_t  root16;
    uint8_t  loaded;
    uint8_t  loop_on;
    char     name[UL_USR_NAME_LEN];
} ul_usr_meta_t;

typedef struct {
    char     name[UL_USR_NAME_LEN];
    int16_t  root16;
    uint8_t  loop_on;
    uint8_t  active;
    uint32_t loop_s;
    uint32_t loop_e;
} ul_usr_proj_t;

static int16_t        ul_usr_pcm[UL_USR_SMP_SLOTS][UL_USR_SMP_MAX] __attribute__((section(".pool")));
static ul_usr_meta_t  ul_usr_meta[UL_USR_SMP_SLOTS] __attribute__((section(".pool")));
static ul_usr_proj_t  ul_usr_pend[UL_USR_SMP_SLOTS] __attribute__((section(".pool")));

static inline uint16_t ul_wav_rd16(const uint8_t *p)
{
    return (uint16_t)p[0] | ((uint16_t)p[1] << 8);
}

static inline uint32_t ul_wav_rd32(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static inline void ul_wav_wr16(uint8_t *p, uint16_t v)
{
    p[0] = (uint8_t)(v & 0xFFu);
    p[1] = (uint8_t)(v >> 8);
}

static inline void ul_wav_wr32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)(v & 0xFFu);
    p[1] = (uint8_t)((v >> 8) & 0xFFu);
    p[2] = (uint8_t)((v >> 16) & 0xFFu);
    p[3] = (uint8_t)(v >> 24);
}

static inline int32_t ul_usr_clamp(int32_t v, int32_t lo, int32_t hi)
{
    return v < lo ? lo : v > hi ? hi : v;
}

static void ul_usr_clear(uint32_t slot)
{
    if (slot >= UL_USR_SMP_SLOTS) return;
    memset(&ul_usr_meta[slot], 0, sizeof(ul_usr_meta_t));
    memset(&ul_usr_pend[slot], 0, sizeof(ul_usr_proj_t));
}

static void ul_usr_copy_name(char *dst, uint32_t cap, const char *src)
{
    uint32_t i = 0u;
    if (!cap) return;
    if (!src || !src[0]) {
        dst[0] = 0;
        return;
    }
    while (src[i] && i + 1u < cap) {
        dst[i] = src[i];
        i++;
    }
    dst[i] = 0;
}

static int ul_usr_import_wav(uint32_t slot, const uint8_t *buf, uint32_t len, const char *name)
{
    uint32_t pos = 12u, fmt_tag = 0u, nch = 0u, sr = 0u, bps = 0u;
    uint32_t data_off = 0u, data_sz = 0u;
    uint32_t smpl_off = 0u, smpl_sz = 0u;
    int32_t  root16 = 60 * 16;
    uint32_t loop_s = 0u, loop_e = 0u;
    uint8_t  loop_on = 0u;

    if (slot >= UL_USR_SMP_SLOTS || !buf || len < 44u)
        return 0;
    if (memcmp(buf, "RIFF", 4) != 0 || memcmp(buf + 8, "WAVE", 4) != 0)
        return 0;

    while (pos + 8u <= len) {
        uint32_t csz = ul_wav_rd32(buf + pos + 4u);
        uint32_t avail = len - (pos + 8u);
        uint32_t cuse = csz <= avail ? csz : avail;
        if (memcmp(buf + pos, "fmt ", 4) == 0 && cuse >= 16u) {
            const uint8_t *f = buf + pos + 8u;
            fmt_tag = ul_wav_rd16(f + 0u);
            nch     = ul_wav_rd16(f + 2u);
            sr      = ul_wav_rd32(f + 4u);
            bps     = ul_wav_rd16(f + 14u);
            if (fmt_tag == 0xFFFEu && cuse >= 26u) {
                /* WAVE_FORMAT_EXTENSIBLE SubFormat low 16-bit tag at offset 24 (1=PCM, 3=IEEE_FLOAT) */
                uint32_t sub = ul_wav_rd16(f + 24u);
                if (sub == 1u || sub == 3u)
                    fmt_tag = sub;
            }
        } else if (memcmp(buf + pos, "smpl", 4) == 0 && cuse >= 36u) {
            smpl_off = pos + 8u;
            smpl_sz  = cuse;
        } else if (memcmp(buf + pos, "data", 4) == 0) {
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
    uint32_t frame_bytes = bytes_per_smp * nch;
    if (!frame_bytes)
        return 0;

    uint32_t frames = data_sz / frame_bytes;
    if (frames > UL_USR_SMP_MAX)
        frames = UL_USR_SMP_MAX;
    if (frames < 32u)
        return 0;

    const uint8_t *src = buf + data_off;
    int16_t *dst = ul_usr_pcm[slot];
    uint32_t i, c;
    for (i = 0u; i < frames; i++) {
        int32_t acc = 0;
        uint32_t mix_ch = nch > 2u ? 2u : nch;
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
                sv = (int16_t)ul_wav_rd16(sp);
            } else if (bps == 24u) {
                int32_t v24 = (int32_t)((uint32_t)sp[0] | ((uint32_t)sp[1] << 8) | ((uint32_t)sp[2] << 16));
                if (v24 & 0x800000) v24 |= (int32_t)0xFF000000u;
                sv = v24 >> 8;
            } else { /* 32-bit signed PCM */
                sv = (int32_t)ul_wav_rd32(sp) >> 16;
            }
            acc += sv;
        }
        dst[i] = (int16_t)(mix_ch == 2u ? (acc >> 1) : acc);
        src += frame_bytes;
    }

    if (smpl_off && smpl_sz >= 36u) {
        const uint8_t *sm = buf + smpl_off;
        uint32_t unity = ul_wav_rd32(sm + 12u);
        uint32_t pfrac = ul_wav_rd32(sm + 16u);
        uint32_t nloop = ul_wav_rd32(sm + 28u);
        if (unity <= 127u)
            root16 = (int32_t)unity * 16 + (int32_t)(pfrac >> 28);
        if (nloop >= 1u && smpl_sz >= 60u) {
            uint32_t ls = ul_wav_rd32(sm + 44u);
            uint32_t le = ul_wav_rd32(sm + 48u);
            if (le < frames) le++; /* WAV smpl dwEnd is inclusive; convert to exclusive bound */
            if (le > frames) le = frames;
            if (ls < frames && le > ls + 16u) {
                loop_s = ls;
                loop_e = le;
                loop_on = 1u;
            }
        }
    }

    ul_usr_meta_t *m = &ul_usr_meta[slot];
    m->len      = frames;
    m->loop_s   = loop_s;
    m->loop_e   = loop_e ? loop_e : frames;
    m->sr_hz    = sr;
    m->rate_q16 = (uint32_t)(((uint64_t)sr << 16) / FS);
    m->root16   = (int16_t)ul_usr_clamp(root16, 0, 127 * 16 + 15);
    m->loaded   = 1u;
    m->loop_on  = loop_on;
    ul_usr_copy_name(m->name, UL_USR_NAME_LEN, name && name[0] ? name : "USR_WAV");
    memset(&ul_usr_pend[slot], 0, sizeof(ul_usr_proj_t));
    return 1;
}

static uint32_t ul_usr_export_wav(uint32_t slot, uint8_t *dst, uint32_t cap)
{
    const ul_usr_meta_t *m;
    uint32_t n, sr, has_smpl, smpl_chunk_sz, data_bytes, total_bytes, pos, i;
    if (slot >= UL_USR_SMP_SLOTS || !dst || cap < 64u)
        return 0u;
    m = &ul_usr_meta[slot];
    if (!m->loaded || m->len < 32u)
        return 0u;

    sr = m->sr_hz ? m->sr_hz : FS;
    has_smpl = (m->loop_on || m->root16 != 60 * 16) ? 1u : 0u;
    smpl_chunk_sz = has_smpl ? (8u + (m->loop_on ? 60u : 36u)) : 0u;
    if (cap <= 44u + smpl_chunk_sz)
        return 0u;
    uint32_t max_frames = (cap - 44u - smpl_chunk_sz) >> 1;
    n = m->len <= max_frames ? m->len : max_frames;
    if (n < 32u)
        return 0u;

    data_bytes = n * 2u;
    total_bytes = 44u + smpl_chunk_sz + data_bytes;

    memcpy(dst + 0, "RIFF", 4u);
    ul_wav_wr32(dst + 4, total_bytes - 8u);
    memcpy(dst + 8, "WAVEfmt ", 8u);
    ul_wav_wr32(dst + 16, 16u);
    ul_wav_wr16(dst + 20, 1u);         /* PCM */
    ul_wav_wr16(dst + 22, 1u);         /* Mono */
    ul_wav_wr32(dst + 24, sr);
    ul_wav_wr32(dst + 28, sr * 2u);
    ul_wav_wr16(dst + 32, 2u);
    ul_wav_wr16(dst + 34, 16u);
    pos = 36u;

    if (has_smpl) {
        uint32_t body = m->loop_on ? 60u : 36u;
        uint32_t unity = (uint32_t)ul_usr_clamp(m->root16 >> 4, 0, 127);
        uint32_t pfrac = ((uint32_t)(m->root16 & 15)) << 28;
        memset(dst + pos, 0, 8u + body);
        memcpy(dst + pos, "smpl", 4u);
        ul_wav_wr32(dst + pos + 4u, body);
        ul_wav_wr32(dst + pos + 8u + 12u, unity);
        ul_wav_wr32(dst + pos + 8u + 16u, pfrac);
        if (m->loop_on) {
            uint32_t ls = m->loop_s < n ? m->loop_s : 0u;
            uint32_t le = (m->loop_e > ls && m->loop_e <= n) ? (m->loop_e - 1u) : (n - 1u);
            ul_wav_wr32(dst + pos + 8u + 28u, 1u);
            ul_wav_wr32(dst + pos + 8u + 44u, ls);
            ul_wav_wr32(dst + pos + 8u + 48u, le);
        }
        pos += 8u + body;
    }

    memcpy(dst + pos, "data", 4u);
    ul_wav_wr32(dst + pos + 4u, data_bytes);
    pos += 8u;
    for (i = 0u; i < n; i++)
        ul_wav_wr16(dst + pos + i * 2u, (uint16_t)ul_usr_pcm[slot][i]);
    return total_bytes;
}

#endif /* UNLEASHED_UL_USR_SMP_H */
