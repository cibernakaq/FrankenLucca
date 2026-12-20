/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* SAMPLE: IMA ADPCM sample sets + Unleashed Pro SoundFont 2.04 (.sf2/.sfz) engine. */
static const char *const N_ONOFF_E[] = {"OFF", "ON"};
/* IMA ADPCM sample sets (tools/gen_samples.py), native rates, zones across
 * the keyboard, loops with the ADPCM state stored at the loop start.
 * SET is P_E0 (EDIT 1, KNOB 1). SET 4 was PERC, the GM drum kit: retired, an alias of PIANO; its sounds
 * load as the DRUM engine (core.h drum_from_perc). */
typedef struct {
    uint32_t off, n, ls, le;     /* byte offset, samples, loop start / end (sample index) */
    uint32_t rate;               /* source rate / 44100, Q16 */
    int16_t root16;              /* root pitch in 1/16 semitone */
    int16_t pred;                /* ADPCM state at the loop start */
    uint8_t idx, lo, hi, looped;
} smp_zone_t;
typedef struct {
    const char *name;
    uint16_t z0, nz;
} smp_set_t;
#if FELUCCA_UNLEASHED
#include "unleashed/felucca_samples_unleashed.h"
#include "unleashed/lote06/ul_multisample.c"
#else
#include "felucca_samples.h"
#endif
#if defined(SMP_PERC_SLOT) && SMP_PERC_SLOT != SMP_SET_PERC
#error "tools/gen_samples.py PERC_SLOT != core.h SMP_SET_PERC"
#endif

static const int16_t IMA_STEP[89] = {
    7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45, 50, 55, 60, 66, 73, 80, 88, 97,
    107, 118, 130, 143, 157, 173, 190, 209, 230, 253, 279, 307, 337, 371, 408, 449, 494, 544, 598, 658, 724, 796,
    876, 963, 1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066, 2272, 2499, 2749, 3024, 3327, 3660, 4026, 4428,
    4871, 5358, 5894, 6484, 7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899, 15289, 16818, 18500, 20350,
    22385, 24623, 27086, 29794, 32767};
static const int8_t IMA_IDX[8] = {-1, -1, -1, -1, 2, 4, 6, 8};
/* 2^(i/192), Q16: pitch ratios in 1/16 semitones, d16 >= -3072 (16 octaves down) */
static uint32_t pow2_q16(int32_t d16)
{
    uint32_t u = (uint32_t)(d16 + 192 * 16), oct = u / 192u;     /* no loop for negative d16 */
    uint32_t r = pitch_inc(1600 + u % 192u) / (pitch_inc(1600) >> 16);   /* 2^(d/192) via the pitch table */
    return oct >= 16u ? r << (oct - 16u) : r >> (16u - oct);
}

/* ---- user sample slots (loaded from the web editor into flash, see web/EDITOR_PROTOCOL.md)
 * 3 slots of 80 KiB at flash 0xA0000.. (Felucca data region), read through the plain XIP
 * window. Slot = header (magic, count, name, data length, CRC32) + up to 16 zones in the
 * smp_zone_t layout (off relative to the slot's data at +512) + IMA ADPCM data. */
#include "../bsp/chip/fm1_xip.h"   /* relative: hostsim includes this file too */
#define SMP_USER_SLOTS 3
#define SMP_USER_BASE 0xA0000u
#define SMP_USER_SIZE 0x14000u
#define SMP_USER_DATA 512u
#define SMP_USER_MAGIC 0x504D5346u                  /* "FSMP" */
#define SMP_NALL (SMP_NSETS + SMP_USER_SLOTS)
typedef struct {
    uint32_t magic;
    uint16_t version;
    uint8_t nz, rsv;
    char name[8];
    uint32_t data_len, crc, rsv2[2];
    smp_zone_t zone[16];
} smp_user_hdr_t;                                   /* 32 + 16 x 28 = 480 B, data at +512 */
static smp_zone_t usr_zone[SMP_USER_SLOTS][16];     /* RAM copy, off rebased onto SMP_DATA */
static uint8_t usr_nz[SMP_USER_SLOTS];
#if FELUCCA_UNLEASHED
#include "unleashed/sample_pro_presets.h"
#define SMP_UL_NALL (SMP_NALL + 1)
static const char *const SMP_ALL_NAMES[SMP_UL_NALL] = {SMP_SET_NAMES_INIT, "USR1", "USR2", "USR3", "SF2/Z"};
static const char *const N_SMP_LOOP[] = {"OFF", "LOOP", "SUS", "1SHOT"};
#else
#define SMP_UL_NALL SMP_NALL
static const char *const SMP_ALL_NAMES[SMP_NALL] = {SMP_SET_NAMES_INIT, "USR1", "USR2", "USR3"};
#endif

#ifndef SMP_USER_XIP                                /* host tests: a RAM image of the slots */
#define SMP_USER_XIP(k) fm1_xip_ptr(SMP_USER_BASE + (k) * SMP_USER_SIZE)
#endif
static const uint8_t *smp_user_xip(uint32_t k) { return SMP_USER_XIP(k); }
#if FELUCCA_SLICE
static void slc_user_scan(uint32_t k, int valid);   /* eng_slice.c: SLICE's slice table of the slot */
#else
#define slc_user_scan(k, valid) ((void)0)
#endif
static uint32_t smp_user_gen;                       /* + 1 per slot scan (GRAIN: its seek index follows uploads) */

/* (re)read slot k from flash: valid header -> zones usable; call after boot and after an upload
 * (main loop: SLICE scans the slot's audio here). The zones are checked in a copy: an unusable slot leaves
 * every zone of it empty (n 0: a voice still on it ends), never a half-checked one */
static void smp_user_scan(uint32_t k)
{
    const smp_user_hdr_t *h = (const smp_user_hdr_t *)smp_user_xip(k);
    smp_zone_t zt[16];
    uint32_t i, base, nz = 0;
    smp_user_gen++;
    usr_nz[k] = 0;
    slc_user_scan(k, 0);
    if (h->magic == SMP_USER_MAGIC && h->version == 1 && h->nz && h->nz <= 16u &&
        h->data_len <= SMP_USER_SIZE - SMP_USER_DATA) {
        base = (uint32_t)(uintptr_t)(smp_user_xip(k) + SMP_USER_DATA) - (uint32_t)(uintptr_t)SMP_DATA;
        for (nz = h->nz, i = 0; i < nz; i++) {
            smp_zone_t *z = &zt[i];
            *z = h->zone[i];
            if (z->off > h->data_len || z->n > 2u * SMP_USER_SIZE || z->off + (z->n + 1u) / 2u > h->data_len ||
                z->idx > 88u || !z->rate || z->rate > 4u << 16 || z->ls > z->le || z->le >= z->n || z->lo > z->hi) {
                nz = 0;                             /* zone outside the data or malformed: slot unusable */
                break;
            }
            z->off += base;
        }
    }
    for (i = 0; i < 16u; i++)
        usr_zone[k][i] = i < nz ? zt[i] : (smp_zone_t){0};
    if (!nz)
        return;
    usr_nz[k] = (uint8_t)nz;
    slc_user_scan(k, 1);
}

/* A missing sample (SAMPLE, GRAIN, SLICE: an empty or invalid user slot, a set this build has no data for) plays
 * this instead, like a hardware sampler with its sample gone: a plain sine at the note's pitch (+ d16, 1/16
 * semitones), at half the peak of a full sample, through the engine's one-pole low-pass (lp Q15, state *y) and the
 * voice's amp (the ADSR: no click at the start, phase 0, or the end). *ph its phase. The UI says so once
 * (engines.c snd_missing, ui_input.c sample_notice). */
static void smp_sine(int32_t *out, uint32_t n, const vmod_t *m, int32_t d16, int32_t lp, uint32_t *ph, int32_t *y)
{
    uint32_t i, p = *ph, inc = pitch_inc((uint32_t)clamp(m->pitch16 + d16, 0, 2047));
    int32_t s = *y;
    for (i = 0; i < n; i++, p += inc) {
        s += mulq15((sine_i(p) >> 1) - s, lp);
        out[i] += voice_amp(s, m, i) << 1;
    }
    *ph = p;
    *y = s;
}
/* SET / SRC si (0..SMP_NALL - 1) has no sample data: an empty or invalid user slot, a built-in set without data */
static int smp_set_missing(uint32_t si)
{
    if (si < SMP_NSETS)
        return !SMP_ZONES[SMP_SETS[si].z0].n;
    if (si < SMP_NALL)
        return !usr_nz[(si - SMP_NSETS) % SMP_USER_SLOTS];
    return 0;
}

/* zone index in a voice: < 0x8000 built-in, else 0x8000 | slot << 5 | zone */
static inline const smp_zone_t *smp_zone(uint32_t zi)
{
    return zi < 0x8000u ? &SMP_ZONES[zi] : &usr_zone[(zi >> 5) & 3u][zi & 31u];
}

#if FELUCCA_UNLEASHED

static const uint16_t SMP_XFADE_Q15[64] = {
        5,    44,   123,   241,   398,   593,   827,  1098,  1406,  1749,  2128,  2542,  2989,  3468,  3978,  4518,
     5087,  5682,  6304,  6950,  7619,  8308,  9018,  9745, 10487, 11245, 12014, 12794, 13583, 14378, 15179, 15982,
    16786, 17589, 18390, 19185, 19974, 20754, 21523, 22281, 23023, 23750, 24460, 25149, 25818, 26464, 27086, 27681,
    28250, 28790, 29300, 29779, 30226, 30640, 31019, 31362, 31670, 31941, 32175, 32370, 32527, 32645, 32724, 32763,
};

typedef struct {
    int16_t     ring[8];     /* 8-tap windowed sinc / 4-pt Hermite ring (L or mono) */
    int16_t     ring_r[8];   /* 8-tap ring for true stereo SF2/WAV R channel */
    int16_t     pre[64];     /* 64-sample pre-loop capture for ADPCM raised-cosine crossfade */
    int16_t     wid_d[16];   /* 16-sample stereo micro-decorrelation delay */
    uint32_t    pos;         /* current sample position for SF2/SFZ PCM16 */
    uint32_t    loop_ls;     /* resolved loop start */
    uint32_t    loop_le;     /* resolved loop end */
    uint16_t    pre_cnt;     /* captured samples in pre[] */
    uint8_t     src_kind;    /* 0 = ADPCM, 1 = SF2/SFZ PCM16, 2 = sine fallback, 3 = ended */
    uint8_t     zone_idx;    /* index into ul_sfz_bank.zones[] */
    uint8_t     loop_mode;   /* UL_SFZ_LOOP_* */
    uint8_t     xf_len;      /* 0..64 raised-cosine loop crossfade length */
    uint8_t     xf_wrap_off; /* 1 when ls < xf_len (wrap lands at ls + xf_len) */
    uint8_t     flt_mode;    /* 0 = LP, 1 = BP, 2 = HP */
    uint8_t     gain_q7;     /* Q7 preset loudness trim (128 = 1.0x) */
    uint8_t     wid_w;       /* wid_d write cursor */
    int8_t      pan;         /* -63..+63 pan */
    uint8_t     primed;      /* 1 once sample ring is primed */
    int32_t     ic1, ic2;    /* TSVF state (L/mono) */
    int32_t     ic1_r, ic2_r;/* TSVF state (R) */
    adaa1_q15_t adaa_l;      /* ADAA1 drive softclipper (L/mono) */
    adaa1_q15_t adaa_r;      /* ADAA1 drive softclipper (R) */
} smp_vext_t;

static smp_vext_t smp_vext[NPART][NVOICE] __attribute__((section(".pool")));
static uint32_t   smp_rr_seq[NPART] __attribute__((section(".pool")));
static char       smp_auto_tried[NPART][UL_SFZ_PATH_LEN] __attribute__((section(".pool")));

static inline int32_t smp_next_adpcm(const smp_zone_t *z, voice_t *v, smp_vext_t *vx, int do_loop)
{
    uint32_t pos = v->ph[0];
    if (pos >= z->n) {
        v->ph[0] = pos + 1u;
        return 0;
    }
    uint32_t b = SMP_DATA[z->off + (pos >> 1)];
    uint32_t code = (pos & 1u) ? (b >> 4) : (b & 15u);
    int32_t step = IMA_STEP[(uint32_t)v->s[1] <= 88u ? v->s[1] : 88], vd = step >> 3;
    if (code & 4u) vd += step;
    if (code & 2u) vd += step >> 1;
    if (code & 1u) vd += step >> 2;
    int32_t s = clamp(v->s[0] + ((code & 8u) ? -vd : vd), -32768, 32767);
    v->s[0] = s;
    v->s[1] = clamp(v->s[1] + IMA_IDX[code & 7u], 0, 88);

    if (do_loop && z->looped && vx->xf_len > 0u) {
        if (pos < z->ls && pos + vx->xf_len >= z->ls) {
            uint32_t pk = pos - (z->ls - vx->xf_len);
            if (pk < 64u) {
                vx->pre[pk] = (int16_t)s;
                if (pk + 1u > vx->pre_cnt) vx->pre_cnt = (uint16_t)(pk + 1u);
            }
        } else if (vx->pre_cnt >= vx->xf_len && pos + vx->xf_len > z->le && pos <= z->le) {
            uint32_t k = pos - (z->le + 1u - vx->xf_len);
            if (k < vx->xf_len) {
                int32_t alt = (int32_t)vx->pre[k];
                uint32_t idx64 = (vx->xf_len == 64u) ? k : ((k * 64u) / vx->xf_len);
                if (idx64 > 63u) idx64 = 63u;
                s += (((alt - s) * (int32_t)SMP_XFADE_Q15[idx64]) >> 15);
            }
        }
    }
    pos++;
    if (pos > z->le && z->looped && do_loop) {
        pos = z->ls;
        v->s[0] = z->pred;
        v->s[1] = z->idx;
    }
    v->ph[0] = pos;
#if !defined(__PI32V2__)
    /* v5.24: Suppress 4-bit IMA ADPCM ultrasonic quantization hiss on quiet decay tails */
    if (s > -96 && s < 96) {
        s = (s * ((s < 0 ? -s : s))) / 96;
    }
    s = (s * 3 + vx->ring[7]) >> 2;
#endif
    return s;
}

static inline int32_t smp_next_pcm_lr(const ul_sfz_zone_t *z, smp_vext_t *vx, int do_loop, int32_t *out_r)
{
    const int16_t *pcm = &ul_sfz_pool[z->pcm_off];
    int has_r = (out_r && z->is_stereo && z->pcm_off_r + z->len <= UL_SFZ_POOL_SAMPLES);
    const int16_t *pcm_r = has_r ? &ul_sfz_pool[z->pcm_off_r] : pcm;
    uint32_t pos = vx->pos;
    if (pos >= z->len) {
        vx->pos = pos + 1u;
        if (out_r) *out_r = 0;
        return 0;
    }
    int32_t s = (int32_t)pcm[pos];
    int32_t sr = has_r ? (int32_t)pcm_r[pos] : s;
    if (do_loop && vx->xf_len > 0u && pos >= vx->loop_le - vx->xf_len && pos < vx->loop_le) {
        uint32_t k = pos - (vx->loop_le - vx->xf_len);
        uint32_t alt_pos = vx->xf_wrap_off ? (vx->loop_ls + k) : (vx->loop_ls - vx->xf_len + k);
        if (alt_pos < z->len) {
            uint32_t idx64 = (vx->xf_len == 64u) ? k : ((k * 64u) / vx->xf_len);
            if (idx64 > 63u) idx64 = 63u;
            int32_t w = (int32_t)SMP_XFADE_Q15[idx64];
            int32_t alt = (int32_t)pcm[alt_pos];
            s += (((alt - s) * w) >> 15);
            if (has_r) {
                int32_t altr = (int32_t)pcm_r[alt_pos];
                sr += (((altr - sr) * w) >> 15);
            }
        }
    }
    pos++;
    if (do_loop && pos >= vx->loop_le) {
        pos = vx->xf_wrap_off ? (vx->loop_ls + vx->xf_len) : vx->loop_ls;
        if (pos >= vx->loop_le) pos = vx->loop_ls;
    }
    vx->pos = pos;
    if (out_r) *out_r = sr;
    return s;
}

static void sample_block(track_t *t)
{
    uint32_t ti = (uint32_t)(t - trk) % NPART, i;
    if (!sk_dpan_on[ti]) {
        for (i = 0u; i < CTL; i++)
            sk_dpan_side[ti][i] = 0;
    }
    if ((uint32_t)t->p[P_E0] == SMP_EXT_SLOT && t->preset < SMP_PRO_NPRESETS) {
        const smp_pro_meta_t *pm = &SMP_PRO_META[t->preset];
        if (pm->sf2_file && pm->sf2_file[0] &&
            !(ul_sfz_bank.loaded && ul_sfz_bank.manual_load)) {
            int already = (ul_sfz_bank.loaded && ul_sfz_bank.is_sf2 &&
                           strcmp(ul_sfz_bank.source_file, pm->sf2_file) == 0);
            int tried = (strcmp(smp_auto_tried[ti], pm->sf2_file) == 0);
            if (!already && !tried && !ul_sf2_auto_req.active) {
                uint32_t j;
                for (j = 0u; j + 1u < UL_SFZ_PATH_LEN && pm->sf2_file[j]; j++) {
                    ul_sf2_auto_req.file[j] = pm->sf2_file[j];
                    smp_auto_tried[ti][j] = pm->sf2_file[j];
                }
                ul_sf2_auto_req.file[j] = 0;
                smp_auto_tried[ti][j] = 0;
                ul_sf2_auto_req.preset_idx = (int8_t)pm->sf2_preset;
                ul_sf2_auto_req.active = 1u;
            }
        }
    } else {
        smp_auto_tried[ti][0] = 0;
    }
}

static void sample_note_on(track_t *t, voice_t *v)
{
    uint32_t ti = (uint32_t)(t - trk) % NPART;
    uint32_t vi = (uint32_t)(v - t->v) % NVOICE;
    smp_vext_t *vx = &smp_vext[ti][vi];
    uint32_t si = (uint32_t)t->p[P_E0] % SMP_UL_NALL, i, zi = 0xFFFFu, width = 128u;
    const smp_pro_meta_t *pm = (t->preset < SMP_PRO_NPRESETS) ? &SMP_PRO_META[t->preset] : 0;
    int match_preset = (pm && (int16_t)t->p[P_E0] == (int16_t)SMP_PRO_PRESETS[t->preset].e[0]);
    uint8_t flt_mode = match_preset ? pm->flt_mode : 0u;
    uint8_t start_pct = match_preset ? pm->start_pct : 0u;
    uint8_t gain_q7 = match_preset ? pm->gain_q7 : (si == SMP_EXT_SLOT ? 104u : 128u);
    uint8_t fb_set = match_preset ? pm->fallback_set : 0u;

    if (t->p[P_FTYPE] > 0)
        flt_mode = (uint8_t)((uint32_t)t->p[P_FTYPE] % 3u);

    memset(vx, 0, sizeof(*vx));
    vx->flt_mode = flt_mode;
    vx->gain_q7  = gain_q7 ? gain_q7 : 128u;

    v->ph[0] = 0;
    v->ph[1] = 0;
    v->s[0] = 0;
    v->s[1] = 0;
    v->s[2] = v->s[3] = 0;
    v->s[4] = 0;
    v->s[6] = 0;
    v->s[7] = 0;

    if (si == SMP_EXT_SLOT) {
        const ul_sfz_zone_t *sfz = 0;
        if (ul_sfz_bank.loaded) {
            int bank_matches = (!pm || !pm->sf2_file || ul_sfz_bank.source_file[0] == 0 ||
                                ul_sfz_bank.manual_load || strcmp(ul_sfz_bank.source_file, pm->sf2_file) == 0);
            if (bank_matches) {
                uint8_t vel = v->mvel ? v->mvel : v->vel;
                sfz = ul_sfz_find_zone_rr(v->note, vel ? vel : 100u, smp_rr_seq[ti]++);
                if (!sfz)
                    sfz = ul_sfz_first_loaded_zone();
            }
        }
        if (sfz && sfz->len >= 8u) {
            uint32_t zidx = (uint32_t)(sfz - ul_sfz_bank.zones);
            int32_t p_loop = t->p[P_E3];
            uint8_t lmode = UL_SFZ_LOOP_NONE;
            if (p_loop == 1)
                lmode = sfz->loop_mode;
            else if (p_loop == 2 && sfz->loop_mode != UL_SFZ_LOOP_NONE)
                lmode = UL_SFZ_LOOP_SUSTAIN;

            uint32_t ls = sfz->loop_start < sfz->len ? sfz->loop_start : 0u;
            uint32_t le = (sfz->loop_end > ls + 4u && sfz->loop_end <= sfz->len) ? sfz->loop_end : sfz->len;
            uint32_t llen = le - ls;
            uint32_t xf = (lmode == UL_SFZ_LOOP_CONTINUOUS || lmode == UL_SFZ_LOOP_SUSTAIN)
                        ? (llen >= 256u ? 64u : (llen >= 32u ? (llen >> 2) : 0u)) : 0u;
            if (xf > 0u && ls < xf && ls + xf >= le)
                xf = 0u;

            uint32_t start_pos = sfz->offset < sfz->len ? sfz->offset : 0u;
            if (start_pct > 0u && sfz->len > 256u) {
                uint32_t extra = ((sfz->len - start_pos) * start_pct) / 100u;
                if (start_pos + extra + 8u < sfz->len)
                    start_pos += extra;
            }

            /* Exclusive class choke on same track */
            if (sfz->exclusive_class > 0u) {
                uint32_t j;
                for (j = 0u; j < NVOICE; j++) {
                    if (j == vi || !t->v[j].active) continue;
                    smp_vext_t *ov = &smp_vext[ti][j];
                    if (ov->src_kind == 1u && ul_sfz_bank.zones[ov->zone_idx].exclusive_class == sfz->exclusive_class) {
                        t->v[j].gate = 0u;
                        t->v[j].stage = 3u;
                    }
                }
            }

            vx->src_kind    = 1u;
            vx->zone_idx    = (uint8_t)(zidx < UL_SFZ_MAX_ZONES ? zidx : 0u);
            vx->loop_mode   = lmode;
            vx->loop_ls     = ls;
            vx->loop_le     = le;
            vx->xf_len      = (uint8_t)xf;
            vx->xf_wrap_off = (xf > 0u && ls < xf) ? 1u : 0u;
            vx->pos         = start_pos;
            vx->pan         = sfz->pan ? sfz->pan : (int8_t)clamp((int32_t)v->note - 60, -28, 28);
            vx->gain_q7     = match_preset ? (uint8_t)clamp((int32_t)gain_q7 * 96 / 128, 64, 180) : 104u;
            v->s[4]         = (int32_t)vx->zone_idx;
            return;
        }
        /* Graceful fallback to matched built-in CC0 set when Data Pack 2 is absent */
        si = fb_set % SMP_NSETS;
    }

    if (si < SMP_NSETS) {
        const smp_set_t *set = &SMP_SETS[si];
        for (i = 0; i < set->nz; i++)
            if (v->note >= SMP_ZONES[set->z0 + i].lo && v->note <= SMP_ZONES[set->z0 + i].hi) {
                zi = set->z0 + i;
                break;
            }
        v->s[4] = (int32_t)(zi == 0xFFFFu ? set->z0 : zi);
    } else {
        uint32_t k = si - SMP_NSETS;
        for (i = 0; i < usr_nz[k]; i++) {
            const smp_zone_t *z = &usr_zone[k][i];
            if (v->note >= z->lo && v->note <= z->hi && z->hi - z->lo <= width) {
                zi = 0x8000u | k << 5 | i;
                width = z->hi - z->lo;
            }
        }
        v->s[4] = (int32_t)(zi == 0xFFFFu ? 0 : zi);
    }

    if (smp_set_missing(si)) {
        v->s[6] = 2;
        vx->src_kind = 2u;
        return;
    }
    if (zi == 0xFFFFu) {
        v->s[6] = 1;
        vx->src_kind = 3u;
        return;
    }

    const smp_zone_t *z = smp_zone((uint32_t)v->s[4]);
    vx->src_kind = 0u;
    vx->pan = (int8_t)clamp((int32_t)v->note - 60, -24, 24);
    if (z->looped && z->le > z->ls + 4u) {
        uint32_t llen = z->le - z->ls + 1u;
        uint32_t xf = (llen >= 256u) ? 64u : (llen >= 64u ? (llen >> 2) : 0u);
        if (z->ls < xf) xf = z->ls;
        vx->loop_ls = z->ls;
        vx->loop_le = z->le;
        vx->xf_len  = (uint8_t)xf;
    }
    if (start_pct > 0u && z->n > 256u && !z->looped) {
        uint32_t skip = (z->n * start_pct) / 100u;
        if (skip + 16u < z->n) {
            uint32_t s_i;
            for (s_i = 0u; s_i < skip; s_i++)
                (void)smp_next_adpcm(z, v, vx, 0);
        }
    }
}

static void sample_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    uint32_t ti = (uint32_t)(t - trk) % NPART;
    uint32_t vi = (uint32_t)(v - t->v) % NVOICE;
    smp_vext_t *vx = &smp_vext[ti][vi];
    const int16_t *p = t->p;
    int32_t bits = p[P_E2], drv = p[P_E6], sh = bits / 10;
    int32_t wid = clamp(p[P_E7], 0, 127);
    int32_t p_loop = p[P_E3];
    int32_t lp_fb = 4000 + ((clamp((p[P_E4] << 8) + m->cutoff, 0, 127 << 8) * 28767) >> 15);
    uint32_t i, frac = v->ph[1];

    if (vx->src_kind == 2u || v->s[6] == 2) {
        smp_sine(out, n, m, p[P_E1] * 16, lp_fb, &v->ph[0], &v->s[7]);
        return;
    }
    if (vx->src_kind == 3u || v->s[6]) {
        v->active = 0;
        return;
    }

    int is_pcm = (vx->src_kind == 1u);
    const ul_sfz_zone_t *sfz = is_pcm ? &ul_sfz_bank.zones[vx->zone_idx] : 0;
    const smp_zone_t *az = !is_pcm ? smp_zone((uint32_t)v->s[4]) : 0;
    if ((is_pcm && (!sfz || !sfz->loaded || sfz->len < 8u)) || (!is_pcm && (!az || !az->n))) {
        v->active = 0;
        return;
    }

    int32_t root16 = is_pcm ? ((int32_t)sfz->pitch_keycenter * 16) : az->root16;
    int32_t tune_c = is_pcm ? (int32_t)sfz->tune_cents : 0;
    int32_t tune16 = (tune_c * 16) / 100;
    int32_t d16 = clamp(m->pitch16 + p[P_E1] * 16 + tune16 - root16, -1536, 576);
    uint32_t r = pow2_q16(d16);
    uint32_t brate = is_pcm ? (sfz->rate_q16 ? sfz->rate_q16 : 65536u) : az->rate;
    uint32_t stepq = (r >> 8) * (brate >> 8);
    if (is_pcm) {
        int32_t tune_rem = tune_c * 16 - tune16 * 100;
        if (tune_rem != 0) {
            int32_t adj = (int32_t)(((int64_t)stepq * ((tune_rem * 2367) / 16000)) >> 12);
            if ((int32_t)stepq + adj > 0)
                stepq = (uint32_t)((int32_t)stepq + adj);
        }
    }
    if (!stepq) stepq = 1u;

    int sustain_ok = (v->gate && v->stage < 3u);
    int do_loop = (p_loop == 1) || (p_loop == 2 && sustain_ok);
    if (is_pcm) {
        do_loop = (vx->loop_mode == UL_SFZ_LOOP_CONTINUOUS) ||
                  (vx->loop_mode == UL_SFZ_LOOP_SUSTAIN && sustain_ok);
    }

    int is_stereo = (is_pcm && sfz->is_stereo && sfz->pcm_off_r + sfz->len <= UL_SFZ_POOL_SAMPLES);
    if (!vx->primed) {
        if (is_pcm) {
            const int16_t *pcm = &ul_sfz_pool[sfz->pcm_off];
            const int16_t *pcm_r = is_stereo ? &ul_sfz_pool[sfz->pcm_off_r] : pcm;
            uint32_t p0 = vx->pos, k;
            for (k = 0u; k < 3u; k++) {
                int32_t pi = (int32_t)p0 + (int32_t)k - 3;
                if (pi < 0) pi = 0;
                else if ((uint32_t)pi >= sfz->len) pi = (int32_t)(sfz->len - 1u);
                vx->ring[k] = pcm[pi];
                if (is_stereo) vx->ring_r[k] = pcm_r[pi];
            }
            for (k = 3u; k < 8u; k++) {
                int32_t sr_init = 0;
                vx->ring[k] = (int16_t)smp_next_pcm_lr(sfz, vx, do_loop, is_stereo ? &sr_init : 0);
                if (is_stereo) vx->ring_r[k] = (int16_t)sr_init;
            }
        } else {
            int32_t s0 = smp_next_adpcm(az, v, vx, do_loop);
            uint32_t k;
            vx->ring[0] = vx->ring[1] = vx->ring[2] = vx->ring[3] = (int16_t)s0;
            for (k = 4u; k < 8u; k++)
                vx->ring[k] = (int16_t)smp_next_adpcm(az, v, vx, do_loop);
        }
        vx->primed = 1u;
    }

    int32_t res = clamp(p[P_E5], 0, 127);
    int32_t ktrack = (p[P_E4] < 124) ? (((m->pitch16 - 60 * 16) * 24) >> 4) : 0;
    int32_t cut_q8 = clamp((p[P_E4] << 8) + m->cutoff + ktrack, 0, 127 << 8);
    int use_svf = (cut_q8 < (127 << 8) || res > 0 || vx->flt_mode != 0u);
    tsvf_t fc;
    int32_t k_q12 = 8192 - res * 7600 / 127;
    if (use_svf)
        tsvf_coef_k(&fc, cut_q8, k_q12);

#if !defined(__PI32V2__)
    /* v5.25: Activate 8-tap sinc anti-aliasing whenever pitching UP (> 1.0x) to prevent foldover whine */
    int use_sinc8 = (stepq > 67000u || d16 > 16);
#else
    int use_sinc8 = 0;
#endif
    uint32_t end_lim = is_pcm ? (sfz->len + 4u) : (az->n + 4u);
    int32_t ic1 = vx->ic1, ic2 = vx->ic2;
    int32_t ic1_r = vx->ic1_r, ic2_r = vx->ic2_r;
    int32_t pan_s = (int32_t)vx->pan + ((vi & 1u) ? 24 : -24);
    int32_t *vside = (is_stereo || wid > 0) ? ul_voice_side_ptr() : 0;

    for (i = 0u; i < n; i++) {
        int32_t s, sr = 0;
        frac += stepq;
        while (frac >= 65536u) {
            uint32_t rk;
            frac -= 65536u;
            for (rk = 0u; rk < 7u; rk++) {
                vx->ring[rk] = vx->ring[rk + 1u];
                if (is_stereo) vx->ring_r[rk] = vx->ring_r[rk + 1u];
            }
            uint32_t cur_pos = is_pcm ? vx->pos : v->ph[0];
            if (!do_loop && cur_pos >= end_lim) {
                v->s[6] = 1;
                vx->src_kind = 3u;
                vx->ring[7] = 0;
                if (is_stereo) vx->ring_r[7] = 0;
                if (frac >= 65536u) {
                    for (rk = 0u; rk < 7u; rk++) {
                        vx->ring[rk] = 0;
                        if (is_stereo) vx->ring_r[rk] = 0;
                    }
                    frac &= 65535u;
                }
                break;
            }
            if (is_pcm) {
                int32_t sr_next = 0;
                vx->ring[7] = (int16_t)smp_next_pcm_lr(sfz, vx, do_loop, is_stereo ? &sr_next : 0);
                if (is_stereo) vx->ring_r[7] = (int16_t)sr_next;
            } else {
                int32_t ap = smp_next_adpcm(az, v, vx, do_loop);
                /* v5.25: Gentle post-ADPCM anti-hiss smoothing filter (uses ring[7] prior sample cleanly) */
                int32_t prev_ap = vx->ring[6];
                vx->ring[7] = (int16_t)((ap * 3 + prev_ap) >> 2);
            }
        }

        if (use_sinc8) {
            s = ul_sinc8_dot(vx->ring, frac >> 1);
            if (is_stereo) sr = ul_sinc8_dot(vx->ring_r, frac >> 1);
        } else {
            s = clamp(hermite4_q15((int32_t)(frac >> 1), vx->ring[2], vx->ring[3], vx->ring[4], vx->ring[5]),
                      -32768, 32767);
            if (is_stereo)
                sr = clamp(hermite4_q15((int32_t)(frac >> 1), vx->ring_r[2], vx->ring_r[3], vx->ring_r[4], vx->ring_r[5]),
                           -32768, 32767);
        }
        if (sh) {
            s = (s >> sh) << sh;
            if (is_stereo) sr = (sr >> sh) << sh;
        }
        if (drv) {
            int32_t d_in = s + (((s >> 2) * (drv * 150)) >> 11);
            s = softclip_adaa1(d_in, &vx->adaa_l);
            if (is_stereo) {
                int32_t dr_in = sr + (((sr >> 2) * (drv * 150)) >> 11);
                sr = softclip_adaa1(dr_in, &vx->adaa_r);
            }
        }

        if (use_svf) {
            int32_t v3 = s - ic2;
            int32_t v1 = (fc.a1 * ic1 + fc.a2 * v3) >> 13;
            int32_t v2 = ic2 + ((fc.a2 * ic1 + fc.a3 * v3) >> 13);
            ic1 = clamp(2 * v1 - ic1, -150000, 150000);
            ic2 = clamp(2 * v2 - ic2, -150000, 150000);
            if (vx->flt_mode == 1u)
                s = v1;
            else if (vx->flt_mode == 2u)
                s = s - ((k_q12 * v1) >> 12) - v2;
            else
                s = v2;
            s = clamp(s, -45000, 45000);
            if (is_stereo) {
                int32_t v3r = sr - ic2_r;
                int32_t v1r = (fc.a1 * ic1_r + fc.a2 * v3r) >> 13;
                int32_t v2r = ic2_r + ((fc.a2 * ic1_r + fc.a3 * v3r) >> 13);
                ic1_r = clamp(2 * v1r - ic1_r, -150000, 150000);
                ic2_r = clamp(2 * v2r - ic2_r, -150000, 150000);
                if (vx->flt_mode == 1u)
                    sr = v1r;
                else if (vx->flt_mode == 2u)
                    sr = sr - ((k_q12 * v1r) >> 12) - v2r;
                else
                    sr = v2r;
                sr = clamp(sr, -45000, 45000);
            }
        }

        if (vx->gain_q7 != 128u) {
            s = clamp((s * (int32_t)vx->gain_q7) >> 7, -45000, 45000);
            if (is_stereo)
                sr = clamp((sr * (int32_t)vx->gain_q7) >> 7, -45000, 45000);
        }

        v->s[7] = is_stereo ? ((s + sr) >> 1) : s;
#if FELUCCA_UNLEASHED
        int32_t vs = (voice_amp(s, m, i) * 21) >> 3;
        int32_t vs_r = is_stereo ? ((voice_amp(sr, m, i) * 21) >> 3) : vs;
#else
        int32_t vs = voice_amp(s, m, i) << 1;
        int32_t vs_r = is_stereo ? (voice_amp(sr, m, i) << 1) : vs;
#endif
        int32_t vs_mid = is_stereo ? ((vs + vs_r) >> 1) : vs;
        out[i] += vs_mid;

        if (vside) {
            int32_t sw = 0;
            if (is_stereo) {
                int32_t side_true = (vs_r - vs) >> 1;
                if (wid > 0)
                    sw = side_true + ((side_true * wid) >> 8) + (((vs_mid * pan_s) >> 8) * wid >> 7);
                else
                    sw = side_true;
            } else if (wid > 0) {
                int32_t haas = (int32_t)vx->wid_d[(vx->wid_w - 11u) & 15u] << 2;
                vx->wid_d[vx->wid_w++ & 15u] = (int16_t)clamp(vs_mid >> 2, -32767, 32767);
                int32_t side_v = (((vs_mid * pan_s) >> 7) + ((vs_mid - haas) >> 1));
                sw = (side_v * wid) >> 8;
            }
            vside[i] = clamp(sw, -28000, 28000);
        }
        if (v->s[6]) {
            if (vside) {
                uint32_t j;
                for (j = i + 1u; j < n; j++)
                    vside[j] = 0;
            }
            break;
        }
    }

    if (vside)
        ul_voice_side_commit();
    vx->ic1 = ic1;
    vx->ic2 = ic2;
    vx->ic1_r = ic1_r;
    vx->ic2_r = ic2_r;
    v->ph[1] = frac;
}

static const engine_t ENG_SAMPLE = {
    .name = "SAMPLE",
    .page_title = {"SET", "TONE"},
    .edit = {
        {"SET",  F_ENUM,  0, SMP_UL_NALL - 1, 0, SMP_ALL_NAMES, 0},
        {"TUNE", F_SEMI, -24, 24, 0, 0, 0},
        {"BITS", F_INT,   0, 127, 0, 0, 0},
        {"LOOP", F_ENUM,  0, 3, 1, N_SMP_LOOP, 0},
        {"CUT",  F_INT,   0, 127, 127, 0, 0},
        {"RES",  F_INT,   0, 127, 0, 0, 0},
        {"DRV",  F_PCT,   0, 127, 0, 0, 0},
        {"WID",  F_PCT,   0, 127, 0, 0, 0},
    },
    .presets = SMP_PRO_PRESETS,
    .npresets = SMP_PRO_NPRESETS,
    .note_on = sample_note_on,
    .render = sample_render,
    .block = sample_block,
    .knob = {P_E0, P_E4, P_ATK, P_REL},
    .sampled = 1,
};

#else /* !FELUCCA_UNLEASHED: stock Felucca bit-exact path */

/* voice: ph[0] position (samples), ph[1] fraction Q16, s[0] predictor, s[1] step
 * index, s[2] previous sample, s[3] current sample, s[4] zone, s[5] step Q16 */
static inline int32_t sample_next(const smp_zone_t *z, voice_t *v, int loop)
{
    uint32_t pos = v->ph[0], b = SMP_DATA[z->off + (pos >> 1)];
    uint32_t code = (pos & 1u) ? (b >> 4) : (b & 15u);
    int32_t step = IMA_STEP[(uint32_t)v->s[1] <= 88u ? v->s[1] : 88], vd = step >> 3;
    if (code & 4u)
        vd += step;
    if (code & 2u)
        vd += step >> 1;
    if (code & 1u)
        vd += step >> 2;
    v->s[0] = clamp(v->s[0] + ((code & 8u) ? -vd : vd), -32768, 32767);
    v->s[1] = clamp(v->s[1] + IMA_IDX[code & 7u], 0, 88);
    pos++;
    if (pos > z->le && z->looped && loop) {
        pos = z->ls;
        v->s[0] = z->pred;
        v->s[1] = z->idx;
    }
    v->ph[0] = pos;
    return v->s[0];
}

static void sample_note_on(track_t *t, voice_t *v)
{
    uint32_t si = (uint32_t)t->p[P_E0] % SMP_NALL, i, zi = 0xFFFFu, width = 128u;
    if (si < SMP_NSETS) {                           /* a built-in set: its zones split the keyboard */
        const smp_set_t *set = &SMP_SETS[si];
        for (i = 0; i < set->nz; i++)
            if (v->note >= SMP_ZONES[set->z0 + i].lo && v->note <= SMP_ZONES[set->z0 + i].hi) {
                zi = set->z0 + i;
                break;
            }
        v->s[4] = (int32_t)(zi == 0xFFFFu ? set->z0 : zi);
    } else {                                        /* user slot: silent if empty; the narrowest zone plays */
        uint32_t k = si - SMP_NSETS;
        for (i = 0; i < usr_nz[k]; i++) {
            const smp_zone_t *z = &usr_zone[k][i];
            if (v->note >= z->lo && v->note <= z->hi && z->hi - z->lo <= width) {
                zi = 0x8000u | k << 5 | i;
                width = z->hi - z->lo;
            }
        }
        v->s[4] = (int32_t)(zi == 0xFFFFu ? 0 : zi);
    }
    v->ph[0] = 0;
    v->ph[1] = 0;
    v->s[0] = 0;
    v->s[1] = 0;
    v->s[2] = v->s[3] = 0;
    v->s[6] = zi == 0xFFFFu;     /* 1 = sample ended (one-shot); a kit key with no sound stays silent */
    v->s[7] = 0;                 /* lo-pass state */
    if (smp_set_missing(si))
        v->s[6] = 2;             /* 2 = no sample data: the sine (smp_sine; ph[0] its phase) */
}

static void sample_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    const int16_t *p = t->p;
    const smp_zone_t *z = smp_zone((uint32_t)v->s[4]);
    uint32_t i, frac = v->ph[1];
    int32_t d16 = clamp(m->pitch16 + p[P_E1] * 16 - z->root16, -1536, 576);   /* <= 3 octaves up: bounded decode load */
    uint32_t r = pow2_q16(d16), stepq = (r >> 8) * (z->rate >> 8);   /* Q16 samples per output */
    int32_t bits = p[P_E2], lp = 4000 + ((clamp((p[P_E4] << 8) + m->cutoff, 0, 127 << 8) * 28767) >> 15);
    int32_t drv = p[P_E6], sh = bits / 10;
    if (v->s[6] == 2) {                               /* no sample data: the sine at the note's pitch + TUNE */
        smp_sine(out, n, m, p[P_E1] * 16, lp, &v->ph[0], &v->s[7]);
        return;
    }
    if (v->s[6] || !z->n) {
        v->active = 0;
        return;
    }
    if (v->ph[0] == 0 && v->ph[1] == 0 && v->s[3] == 0)
        v->s[3] = sample_next(z, v, p[P_E3]);         /* prime the interpolator */
    for (i = 0; i < n; i++) {
        int32_t s;
        frac += stepq;
        while (frac >= 65536u) {
            frac -= 65536u;
            v->s[2] = v->s[3];
            if (v->ph[0] >= z->n) {                   /* one-shot reached its end */
                v->s[6] = 1;
                v->s[3] = 0;
                if (frac >= 65536u) {                /* past the last sample-to-zero interval */
                    v->s[2] = 0;
                    frac &= 65535u;
                }
                break;
            }
            v->s[3] = sample_next(z, v, p[P_E3]);
        }
        s = v->s[2] + (((v->s[3] - v->s[2]) * (int32_t)(frac >> 1)) >> 15);
        if (sh)                                       /* BITS: 0 = clean, up to 12 bits removed */
            s = (s >> sh) << sh;
        if (drv)
            s = softclip(s + (((s >> 2) * (drv * 150)) >> 11));   /* = s * drv * 600 / 32768, no overflow */
        v->s[7] += mulq15(s - v->s[7], lp);           /* gentle tone control (CUT) */
        out[i] += voice_amp(v->s[7], m, i) << 1;
        if (v->s[6])
            break;
    }
    v->ph[1] = frac;
}

static const engine_t ENG_SAMPLE = {
    .name = "SAMPLE",
    .page_title = {"SET", "TONE"},
    .edit = {
        {"SET", F_ENUM, 0, SMP_NALL - 1, 0, SMP_ALL_NAMES, 0},
        {"TUNE", F_SEMI, -24, 24, 0, 0, 0},
        {"BITS", F_INT, 0, 127, 0, 0, 0},
        {"LOOP", F_ENUM, 0, 1, 1, N_ONOFF_E, 0},
        {"CUT", F_INT, 0, 127, 127, 0, 0},
        {"-", F_INT, 0, 0, 0, 0, 0},
        {"DRV", F_PCT, 0, 127, 0, 0, 0},
        {"-", F_INT, 0, 0, 0, 0, 0},
    },
    .presets = SMP_PRESET_TABLE,
    .npresets = SMP_NPRESETS,
    .note_on = sample_note_on,
    .render = sample_render,
    .knob = {P_E0, P_E4, P_ATK, P_REL},
    .sampled = 1,
};

#endif /* FELUCCA_UNLEASHED */
