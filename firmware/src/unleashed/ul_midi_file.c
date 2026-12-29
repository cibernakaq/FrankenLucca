/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * Native Standard MIDI File (.mid, SMF Type 0 & Type 1) parser, smart 4-track
 * importer (1, 4, and 7+ tracks), and bidirectional exporter for Felucca Unleashed.
 * Included inside fs1_ul.c (after project.c / song_chain.c / ui.c).
 */
#ifndef UNLEASHED_UL_MIDI_FILE_C
#define UNLEASHED_UL_MIDI_FILE_C

#include "ul_midi_file.h"
#include "ul_gm_bus.h"

/* ------------------------ Static .pool Workspace ------------------------- */

typedef struct {
    uint32_t start_tick;
    uint32_t dur_ticks;
    uint8_t  vtrk;
    uint8_t  ch;
    uint8_t  note;
    uint8_t  vel;
} ul_smf_ev_t;

typedef struct {
    uint8_t  used;
    uint8_t  is_drum;
    uint8_t  primary_ch;
    uint8_t  prog;       /* 0..127, 0xFF = none */
    uint8_t  min_note;
    uint8_t  max_note;
    uint8_t  peak_poly;
    uint8_t  role;       /* ul_smf_role_t */
    uint16_t note_count;
    uint16_t ch_mask;
    uint32_t note_sum;
    char     name[UL_SMF_NAME_LEN];
} ul_smf_vtrk_t;

typedef struct {
    uint32_t tick;
    uint8_t  status;     /* 0x80..0xEF */
    uint8_t  d1;
    uint8_t  d2;
    uint8_t  sort_ord;   /* 0=Program, 1=NoteOff, 2=NoteOn */
} ul_smf_out_ev_t;

static ul_smf_ev_t     ul_smf_evs[UL_SMF_MAX_EV]      __attribute__((section(".pool")));
static ul_smf_vtrk_t   ul_smf_vtrks[UL_SMF_MAX_TRK]   __attribute__((section(".pool")));
static ul_smf_out_ev_t ul_smf_out_evs[UL_SMF_MAX_OUT_EV] __attribute__((section(".pool")));

/* Staging scratch for per-step polyphonic folding (<=4 voices/step) & ratchets */
static uint8_t  ul_smf_st_n[NSTEP]           __attribute__((section(".pool")));
static uint8_t  ul_smf_st_notes[NSTEP][8]    __attribute__((section(".pool")));
static uint8_t  ul_smf_st_vels[NSTEP][8]     __attribute__((section(".pool")));
static uint16_t ul_smf_st_durs[NSTEP][8]     __attribute__((section(".pool")));
static uint8_t  ul_smf_st_ratch[NSTEP]       __attribute__((section(".pool")));
static int8_t   ul_smf_st_nudge[NSTEP]       __attribute__((section(".pool")));
static uint32_t ul_smf_st_tick0[NSTEP]       __attribute__((section(".pool")));

/* Dedicated 128 KiB SysEx RX/TX buffers for ED_CRV op 125 */
static uint8_t  ul_smf_rx_buf[UL_SMF_SYX_CAP] __attribute__((section(".pool")));
static uint8_t  ul_smf_tx_buf[UL_SMF_SYX_CAP] __attribute__((section(".pool")));
static uint32_t ul_smf_rx_len;
static uint32_t ul_smf_rx_seq;
static uint32_t ul_smf_tx_len;
static uint32_t ul_smf_tx_crc;
static uint16_t ul_smf_tx_tracks;
static uint16_t ul_smf_tx_steps;
static uint16_t ul_smf_tx_bars;
static ul_smf_info_t ul_smf_last_info;

/* ------------------------ Defaults & Big-Endian Helpers ------------------ */

static void ul_smf_import_defaults(ul_smf_import_opts_t *o)
{
    if (!o) return;
    o->strat = UL_SMF_STRAT_AUTO;
    o->assign_engines = 1u;
    o->target_trk = 0xFFu;
    o->quant_div = 2u; /* 1/16 */
    o->split_long = 1u;
    o->clear_unused = 1u;
}

static void ul_smf_export_defaults(ul_smf_export_opts_t *o)
{
    if (!o) return;
    o->format = 1u;
    o->scope = 0u;
    o->ppqn = UL_SMF_PPQN_DEFAULT;
    o->include_swing_nudge = 1u;
    o->include_ratchet = 1u;
}

static inline uint16_t smf_be16(const uint8_t *p)
{
    return (uint16_t)(((uint16_t)p[0] << 8) | (uint16_t)p[1]);
}

static inline uint32_t smf_be32(const uint8_t *p)
{
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | (uint32_t)p[3];
}

static inline void smf_wr_be16(uint8_t *p, uint16_t v)
{
    p[0] = (uint8_t)((v >> 8) & 0xFFu);
    p[1] = (uint8_t)(v & 0xFFu);
}

static inline void smf_wr_be32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)((v >> 24) & 0xFFu);
    p[1] = (uint8_t)((v >> 16) & 0xFFu);
    p[2] = (uint8_t)((v >> 8) & 0xFFu);
    p[3] = (uint8_t)(v & 0xFFu);
}

static uint32_t smf_crc32(const uint8_t *p, uint32_t n)
{
    uint32_t c = 0xFFFFFFFFu, i, b;
    for (i = 0u; i < n; i++) {
        c ^= (uint32_t)p[i];
        for (b = 0u; b < 8u; b++)
            c = (c & 1u) ? ((c >> 1) ^ 0xEDB88320u) : (c >> 1);
    }
    return c ^ 0xFFFFFFFFu;
}

static int smf_read_vlq(const uint8_t *buf, uint32_t end, uint32_t *pos, uint32_t *out)
{
    uint32_t v = 0u, i;
    for (i = 0u; i < 4u; i++) {
        uint8_t b;
        if (*pos >= end)
            return 0;
        b = buf[(*pos)++];
        v = (v << 7) | (uint32_t)(b & 0x7Fu);
        if (!(b & 0x80u)) {
            *out = v;
            return 1;
        }
    }
    return 0; /* >4-byte malformed VLQ */
}

static uint32_t smf_wr_vlq(uint8_t *dst, uint32_t pos, uint32_t cap, uint32_t v)
{
    uint8_t tmp[4];
    uint32_t n = 0u;
    tmp[n++] = (uint8_t)(v & 0x7Fu);
    while (v >= 0x80u && n < 4u) {
        v >>= 7;
        tmp[n++] = (uint8_t)((v & 0x7Fu) | 0x80u);
    }
    while (n > 0u) {
        if (pos < cap)
            dst[pos] = tmp[n - 1u];
        pos++;
        n--;
    }
    return pos;
}

static int smf_ci_contains(const char *hay, const char *needle)
{
    uint32_t i, j;
    if (!hay || !needle || !needle[0]) return 0;
    for (i = 0u; hay[i]; i++) {
        for (j = 0u; needle[j]; j++) {
            char a = hay[i + j], b = needle[j];
            if (!a) break;
            if (a >= 'a' && a <= 'z') a = (char)(a - 32);
            if (b >= 'a' && b <= 'z') b = (char)(b - 32);
            if (a != b) break;
        }
        if (!needle[j]) return 1;
    }
    return 0;
}

/* ------------------------ GM Program <-> Felucca Engine ------------------ */

static void ul_smf_gm_to_engine(uint8_t gm_prog, uint8_t is_drum, uint8_t *out_eng, uint8_t *out_preset)
{
    uint8_t eng = ENGI_VAPRO;
    uint8_t pr = 0u;

    if (is_drum) {
        eng = ENGI_DRUM;
        pr = 0u;
    } else if (gm_prog <= 3u) {
        eng = ENGI_SAMPLE; pr = 0u;        /* Acoustic Piano -> #4 SAMPLE PIANO */
    } else if (gm_prog <= 5u) {
        eng = ENGI_FRODHES; pr = 0u;       /* Electric Piano -> #58 FRODHES SUITCASE */
    } else if (gm_prog == 6u) {
        eng = ENGI_PHYS2; pr = 11u;        /* Harpsichord -> #51 PHYS 2 HARPSCHRD */
    } else if (gm_prog == 7u) {
        eng = ENGI_FRODHES; pr = 10u;      /* Clavinet -> #58 FRODHES WURLI200 */
    } else if (gm_prog <= 11u) {
        eng = ENGI_FRODHES; pr = 15u;      /* Celesta / Vibes -> #58 FRODHES JAZZ VIB */
    } else if (gm_prog <= 15u) {
        eng = ENGI_FRODHES; pr = 19u;      /* Marimba / Xylophone -> #58 FRODHES ROSE MAR */
    } else if (gm_prog <= 23u) {
        eng = 7u; pr = 0u;                 /* Organ -> #7 WHEEL (OrganVave B3) */
    } else if (gm_prog <= 31u) {
        eng = ENGI_PHYS2; pr = 7u;         /* Guitar -> #51 PHYS 2 NYLON GTR */
    } else if (gm_prog <= 37u) {
        eng = ENGI_BSMONO; pr = 21u;       /* Acoustic / Fingered Bass -> #59 BS-MONO BS2 FUNK */
    } else if (gm_prog <= 39u) {
        eng = ENGI_BSMONO; pr = 0u;        /* Synth Bass -> #59 BS-MONO REESE 98 */
    } else if (gm_prog <= 43u) {
        eng = ENGI_STRINGS; pr = 1u;       /* Violin / Viola / Cello -> #16 STRINGS VIOLINS */
    } else if (gm_prog <= 51u) {
        eng = ENGI_STRINGS; pr = 0u;       /* Strings Ensemble -> #16 STRINGS SOLINA */
    } else if (gm_prog <= 55u) {
        eng = ENGI_ENSEMBLE; pr = 0u;      /* Choir / Voice -> #43 ENSEMB */
    } else if (gm_prog <= 63u) {
        eng = ENGI_VAPRO; pr = 10u;        /* Brass -> #56 VA PRO CS BRASS */
    } else if (gm_prog <= 71u) {
        eng = ENGI_SAMPLE; pr = 3u;        /* Reed / Sax -> #4 SAMPLE SAX */
    } else if (gm_prog <= 78u) {
        eng = ENGI_PHYS2; pr = 5u;         /* Flute / Pipe -> #51 PHYS 2 CONCRT FL */
    } else if (gm_prog == 79u) {
        eng = ENGI_PHYS2; pr = 26u;        /* Ocarina -> #51 PHYS 2 ALTO C OC */
    } else if (gm_prog <= 87u) {
        eng = ENGI_VAPRO; pr = 7u;         /* Synth Lead -> #56 VA PRO MINI LD */
    } else if (gm_prog <= 95u) {
        eng = ENGI_VAPRO; pr = 11u;        /* Synth Pad -> #56 VA PRO OBX PAD */
    } else if (gm_prog <= 103u) {
        eng = ENGI_VITALIS; pr = 0u;       /* Synth FX -> #61 VITALIS */
    } else if (gm_prog <= 111u) {
        eng = ENGI_PHYS2; pr = 10u;        /* Ethnic Pluck -> #51 PHYS 2 KOTO PLK2 */
    } else {
        eng = ENGI_FM6; pr = 0u;           /* Percussive / SFX -> #12 FM6 */
    }

    if (!eng_ok(eng)) {
        eng = 0u;
        pr = 0u;
    }
    if (ENGINES[eng]->npresets)
        pr = (uint8_t)(pr % ENGINES[eng]->npresets);
    else
        pr = 0u;
    if (out_eng) *out_eng = eng;
    if (out_preset) *out_preset = pr;
}

static uint8_t ul_smf_engine_to_gm(uint8_t eng, uint8_t preset)
{
    uint32_t e = eng_idx(eng);
    if (e == ENGI_DRUM || e == ENGI_DRUMX || e == ENGI_HEX) return 0u;
    if (e == ENGI_SAMPLE) {
        if (preset == 2u || (preset >= 58u && preset <= 61u)) return 73u; /* Flute */
        if (preset == 3u || preset == 63u || preset == 64u) return 65u; /* Alto Sax */
        if (preset == 5u || preset == 11u || preset == 72u || preset == 73u) return 33u; /* Bass */
        return 0u; /* Acoustic Grand Piano */
    }
    if (e == ENGI_FRODHES) {
        if (preset >= 15u && preset <= 18u) return 11u; /* Vibraphone */
        if (preset >= 19u && preset <= 22u) return 12u; /* Marimba */
        return 4u; /* Electric Piano 1 */
    }
    if (e == ENGI_BSMONO || e == ENGI_ACID || e == ENGI_HADES) return 38u; /* Synth Bass 1 */
    if (e == ENGI_PHYS2) {
        if (preset >= 26u && preset <= 31u) return 79u; /* Ocarina */
        if (preset >= 4u && preset <= 6u)   return 73u; /* Flute */
        if (preset >= 7u && preset <= 10u)  return 24u; /* Nylon Guitar */
        if (preset == 11u)                  return 6u;  /* Harpsichord */
        return 46u; /* Harp/Pluck */
    }
    if (e == ENGI_STRINGS || e == ENGI_ENSEMBLE) return 48u; /* String Ensemble 1 */
    if (e == 7u) return 16u; /* Drawbar Organ */
    if (e == ENGI_VOXPRO || e == ENGI_VOXSING || e == 5u /* VOICE/FORMANT */) return 52u; /* Choir Aahs */
    if (e == ENGI_VITALIS || e == ENGI_DRONE || e == ENGI_GRIMM) return 89u; /* Warm Pad */
    if (e == ENGI_FM6 || e == ENGI_FMX || e == ENGI_HYPER8) return 5u; /* Electric Piano 2 */
    return 81u; /* Lead 2 (Sawtooth) */
}

/* ------------------------ SMF Parser (Type 0 & Type 1) ------------------- */

typedef struct {
    uint8_t  active;
    uint8_t  sustained;
    uint8_t  vel;
    uint16_t ev_idx;
} smf_active_note_t;

static smf_active_note_t ul_smf_act[16][128] __attribute__((section(".pool")));

static int ul_smf_parse(const uint8_t *buf, uint32_t len, ul_smf_info_t *info, uint32_t *out_ev_n, uint32_t *out_vtrk_n)
{
    uint32_t hdr_len, pos, t;
    uint16_t fmt, ntrks, div, ppqn;
    uint32_t tempo_us = 500000u; /* 120 BPM default */
    uint8_t  have_tempo = 0u, ts_num = 4u, ts_den = 4u;
    uint32_t ev_n = 0u, raw_trk_done = 0u;
    uint8_t  trunc = 0u;

    /* Per-raw-track temporary storage (<=32 MTrk chunks so Track 0 meta + 16 channels = 17 MTrks fit cleanly) */
    enum { UL_SMF_MAX_RAW_TRK = 32u };
    uint8_t  raw_prog[UL_SMF_MAX_RAW_TRK][16];
    char     raw_name[UL_SMF_MAX_RAW_TRK][UL_SMF_NAME_LEN];
    uint16_t raw_ev0[UL_SMF_MAX_RAW_TRK];
    uint16_t raw_ev1[UL_SMF_MAX_RAW_TRK];

    if (!buf || len < 14u)
        return -1;
    if (memcmp(buf, "MThd", 4u) != 0)
        return -1;
    hdr_len = smf_be32(buf + 4u);
    if (hdr_len < 6u || hdr_len > len - 8u)
        return -1;

    fmt = smf_be16(buf + 8u);
    ntrks = smf_be16(buf + 10u);
    div = smf_be16(buf + 12u);
    if (fmt > 2u || ntrks == 0u)
        return -1;

    if (div & 0x8000u) {
        /* SMPTE division fallback */
        int32_t fps = -(int8_t)((div >> 8) & 0xFFu);
        uint32_t tpf = (uint32_t)(div & 0xFFu);
        uint32_t est = (uint32_t)(fps > 0 ? fps : 24) * (tpf ? tpf : 40u) / 2u;
        ppqn = (uint16_t)(est >= 48u && est <= 960u ? est : UL_SMF_PPQN_DEFAULT);
    } else {
        ppqn = div ? div : UL_SMF_PPQN_DEFAULT;
    }

    memset(raw_prog, 0xFF, sizeof raw_prog);
    memset(raw_name, 0, sizeof raw_name);
    memset(raw_ev0, 0, sizeof raw_ev0);
    memset(raw_ev1, 0, sizeof raw_ev1);
    memset(ul_smf_vtrks, 0, sizeof ul_smf_vtrks);

    pos = 8u + hdr_len;
    for (t = 0u; t < ntrks && pos + 8u <= len; t++) {
        uint32_t clen, trk_end, abs_tick = 0u;
        uint8_t  running = 0u;
        uint8_t  cc64[16];
        uint32_t ridx = raw_trk_done;
        uint32_t c, n;

        if (memcmp(buf + pos, "MTrk", 4u) != 0) {
            /* Skip unknown chunk safely */
            clen = smf_be32(buf + pos + 4u);
            pos += 8u;
            if (clen > len - pos) break;
            pos += clen;
            continue;
        }
        clen = smf_be32(buf + pos + 4u);
        pos += 8u;
        if (clen > len - pos)
            clen = len - pos; /* tolerate slightly truncated tail cleanly */
        trk_end = pos + clen;

        memset(ul_smf_act, 0, sizeof ul_smf_act);
        memset(cc64, 0, sizeof cc64);
        if (ridx < UL_SMF_MAX_RAW_TRK)
            raw_ev0[ridx] = (uint16_t)ev_n;

        while (pos < trk_end) {
            uint32_t delta = 0u;
            uint8_t b, st, ch;

            if (!smf_read_vlq(buf, trk_end, &pos, &delta))
                break;
            abs_tick += delta;
            if (pos >= trk_end)
                break;

            b = buf[pos];
            if (b >= 0x80u) {
                pos++;
                st = b;
                if (st < 0xF0u)
                    running = st;
                else
                    running = 0u;
            } else {
                if (!running)
                    break;
                st = running;
            }

            if (st == 0xFFu) {
                uint8_t mtype;
                uint32_t mlen = 0u;
                if (pos >= trk_end) break;
                mtype = buf[pos++];
                if (!smf_read_vlq(buf, trk_end, &pos, &mlen)) break;
                if (mlen > trk_end - pos) break;
                if (mtype == 0x2Fu) {
                    pos += mlen;
                    break;
                } else if (mtype == 0x51u && mlen == 3u && !have_tempo) {
                    uint32_t us = ((uint32_t)buf[pos] << 16) | ((uint32_t)buf[pos + 1u] << 8) | (uint32_t)buf[pos + 2u];
                    if (us >= 100000u && us <= 3000000u) {
                        tempo_us = us;
                        have_tempo = 1u;
                    }
                } else if (mtype == 0x58u && mlen >= 2u) {
                    ts_num = buf[pos] ? buf[pos] : 4u;
                    ts_den = (uint8_t)(buf[pos + 1u] < 6u ? (1u << buf[pos + 1u]) : 4u);
                } else if (mtype == 0x03u && ridx < UL_SMF_MAX_RAW_TRK && !raw_name[ridx][0]) {
                    uint32_t cp = mlen < (UL_SMF_NAME_LEN - 1u) ? mlen : (UL_SMF_NAME_LEN - 1u), k;
                    for (k = 0u; k < cp; k++) {
                        uint8_t ch_b = buf[pos + k];
                        raw_name[ridx][k] = (ch_b >= 32u && ch_b < 127u) ? (char)ch_b : ' ';
                    }
                    raw_name[ridx][cp] = 0;
                }
                pos += mlen;
                continue;
            }

            if (st == 0xF0u || st == 0xF7u) {
                uint32_t slen = 0u;
                if (!smf_read_vlq(buf, trk_end, &pos, &slen)) break;
                if (slen > trk_end - pos) break;
                pos += slen;
                continue;
            }

            if (st >= 0xF1u) {
                /* System common / realtime */
                if (st == 0xF2u) pos += (pos + 2u <= trk_end) ? 2u : (trk_end - pos);
                else if (st == 0xF1u || st == 0xF3u) pos += (pos + 1u <= trk_end) ? 1u : (trk_end - pos);
                continue;
            }

            ch = (uint8_t)(st & 0x0Fu);
            switch (st & 0xF0u) {
            case 0x80u:
            case 0x90u: {
                uint8_t note, vel;
                if (pos + 2u > trk_end) { pos = trk_end; break; }
                note = (uint8_t)(buf[pos++] & 0x7Fu);
                vel  = (uint8_t)(buf[pos++] & 0x7Fu);
                if ((st & 0xF0u) == 0x90u && vel > 0u) {
                    if (ul_smf_act[ch][note].active) {
                        uint16_t old_i = ul_smf_act[ch][note].ev_idx;
                        uint32_t d = abs_tick > ul_smf_evs[old_i].start_tick ? (abs_tick - ul_smf_evs[old_i].start_tick) : (ppqn / 4u);
                        ul_smf_evs[old_i].dur_ticks = d;
                        ul_smf_act[ch][note].active = 0u;
                    }
                    if (ev_n < UL_SMF_MAX_EV) {
                        ul_smf_ev_t *e = &ul_smf_evs[ev_n];
                        e->start_tick = abs_tick;
                        e->dur_ticks  = ppqn / 4u;
                        e->vtrk       = (uint8_t)(ridx < UL_SMF_MAX_RAW_TRK ? ridx : (UL_SMF_MAX_RAW_TRK - 1u));
                        e->ch         = ch;
                        e->note       = note;
                        e->vel        = vel;
                        ul_smf_act[ch][note].active = 1u;
                        ul_smf_act[ch][note].sustained = 0u;
                        ul_smf_act[ch][note].vel = vel;
                        ul_smf_act[ch][note].ev_idx = (uint16_t)ev_n;
                        ev_n++;
                    } else {
                        trunc = 1u;
                    }
                } else {
                    if (ul_smf_act[ch][note].active) {
                        if (cc64[ch]) {
                            ul_smf_act[ch][note].sustained = 1u;
                        } else {
                            uint16_t idx = ul_smf_act[ch][note].ev_idx;
                            uint32_t d = abs_tick > ul_smf_evs[idx].start_tick ? (abs_tick - ul_smf_evs[idx].start_tick) : 1u;
                            ul_smf_evs[idx].dur_ticks = d;
                            ul_smf_act[ch][note].active = 0u;
                        }
                    }
                }
                break;
            }
            case 0xB0u: {
                uint8_t cc, val;
                if (pos + 2u > trk_end) { pos = trk_end; break; }
                cc  = (uint8_t)(buf[pos++] & 0x7Fu);
                val = (uint8_t)(buf[pos++] & 0x7Fu);
                if (cc == 64u) {
                    if (val >= 64u) {
                        cc64[ch] = 1u;
                    } else {
                        cc64[ch] = 0u;
                        for (n = 0u; n < 128u; n++) {
                            if (ul_smf_act[ch][n].active && ul_smf_act[ch][n].sustained) {
                                uint16_t idx = ul_smf_act[ch][n].ev_idx;
                                uint32_t d = abs_tick > ul_smf_evs[idx].start_tick ? (abs_tick - ul_smf_evs[idx].start_tick) : 1u;
                                ul_smf_evs[idx].dur_ticks = d;
                                ul_smf_act[ch][n].active = 0u;
                                ul_smf_act[ch][n].sustained = 0u;
                            }
                        }
                    }
                }
                break;
            }
            case 0xC0u:
                if (pos + 1u > trk_end) { pos = trk_end; break; }
                if (ridx < UL_SMF_MAX_RAW_TRK)
                    raw_prog[ridx][ch] = (uint8_t)(buf[pos] & 0x7Fu);
                pos++;
                break;
            case 0xD0u:
                if (pos + 1u > trk_end) { pos = trk_end; break; }
                pos++;
                break;
            default: /* 0xA0, 0xE0 */
                if (pos + 2u > trk_end) { pos = trk_end; break; }
                pos += 2u;
                break;
            }
        }

        /* Close any unclosed sustained/held notes cleanly at track end */
        for (c = 0u; c < 16u; c++) {
            for (n = 0u; n < 128u; n++) {
                if (ul_smf_act[c][n].active) {
                    uint16_t idx = ul_smf_act[c][n].ev_idx;
                    if (abs_tick > ul_smf_evs[idx].start_tick)
                        ul_smf_evs[idx].dur_ticks = abs_tick - ul_smf_evs[idx].start_tick;
                    ul_smf_act[c][n].active = 0u;
                }
            }
        }
        if (ridx < UL_SMF_MAX_RAW_TRK)
            raw_ev1[ridx] = (uint16_t)ev_n;
        pos = trk_end;
        raw_trk_done++;
    }

    /* Group into virtual tracks:
     * - Format 0 or single MTrk with >1 MIDI channel -> split by channel
     * - Format 1 with multiple MTrks -> keep per-track (and split Ch 10 drums off if mixed with melodic notes) */
    uint32_t eff_n = 0u;
    uint32_t active_raw = 0u;
    for (t = 0u; t < raw_trk_done && t < UL_SMF_MAX_RAW_TRK; t++)
        if (raw_ev1[t] > raw_ev0[t]) active_raw++;

    if (fmt == 0u || active_raw <= 1u) {
        uint8_t ch_to_vt[16];
        memset(ch_to_vt, 0xFF, sizeof ch_to_vt);
        for (uint32_t i = 0u; i < ev_n; i++) {
            uint8_t ch = ul_smf_evs[i].ch & 15u;
            if (ch_to_vt[ch] == 0xFFu && eff_n < UL_SMF_MAX_TRK) {
                uint8_t vt = (uint8_t)eff_n++;
                ch_to_vt[ch] = vt;
                ul_smf_vtrks[vt].used = 1u;
                ul_smf_vtrks[vt].primary_ch = ch;
                ul_smf_vtrks[vt].is_drum = (ch == 9u);
                ul_smf_vtrks[vt].prog = raw_prog[ul_smf_evs[i].vtrk < UL_SMF_MAX_RAW_TRK ? ul_smf_evs[i].vtrk : 0u][ch];
                ul_smf_vtrks[vt].min_note = 127u;
                str_cpy(ul_smf_vtrks[vt].name, raw_name[0], UL_SMF_NAME_LEN);
            }
            if (ch_to_vt[ch] < UL_SMF_MAX_TRK)
                ul_smf_evs[i].vtrk = ch_to_vt[ch];
        }
    } else if (fmt == 1u && raw_trk_done == (NTRK + 1u) && raw_ev1[0] == raw_ev0[0]) {
        /* 4-track Type 1 layout (Track 0 Meta + 4 Tracks): preserve 1:1 T1..T4 slots even if some are empty */
        eff_n = NTRK;
        for (uint32_t rt = 1u; rt <= NTRK; rt++) {
            uint8_t vt = (uint8_t)(rt - 1u);
            ul_smf_vtrks[vt].used = 1u;
            ul_smf_vtrks[vt].min_note = 127u;
            ul_smf_vtrks[vt].prog = 0xFFu;
            str_cpy(ul_smf_vtrks[vt].name, raw_name[rt], UL_SMF_NAME_LEN);
        }
        for (uint32_t i = 0u; i < ev_n; i++) {
            uint8_t rt = ul_smf_evs[i].vtrk;
            uint8_t vt = (rt >= 1u && rt <= NTRK) ? (uint8_t)(rt - 1u) : 0u;
            uint8_t ch = ul_smf_evs[i].ch & 15u;
            ul_smf_evs[i].vtrk = vt;
            if (ch == 9u) ul_smf_vtrks[vt].is_drum = 1u;
            if (ul_smf_vtrks[vt].prog == 0xFFu) {
                ul_smf_vtrks[vt].primary_ch = ch;
                ul_smf_vtrks[vt].prog = raw_prog[rt][ch];
            }
        }
    } else {
        uint8_t raw_to_vt[UL_SMF_MAX_RAW_TRK];
        uint8_t raw_drum_vt[UL_SMF_MAX_RAW_TRK];
        memset(raw_to_vt, 0xFF, sizeof raw_to_vt);
        memset(raw_drum_vt, 0xFF, sizeof raw_drum_vt);
        for (uint32_t i = 0u; i < ev_n; i++) {
            uint8_t rt = ul_smf_evs[i].vtrk < UL_SMF_MAX_RAW_TRK ? ul_smf_evs[i].vtrk : 0u;
            uint8_t ch = ul_smf_evs[i].ch & 15u;
            if (ch == 9u) {
                if (raw_drum_vt[rt] == 0xFFu && eff_n < UL_SMF_MAX_TRK) {
                    uint8_t vt = (uint8_t)eff_n++;
                    raw_drum_vt[rt] = vt;
                    ul_smf_vtrks[vt].used = 1u;
                    ul_smf_vtrks[vt].primary_ch = 9u;
                    ul_smf_vtrks[vt].is_drum = 1u;
                    ul_smf_vtrks[vt].prog = 0u;
                    ul_smf_vtrks[vt].min_note = 127u;
                    str_cpy(ul_smf_vtrks[vt].name, raw_name[rt][0] ? raw_name[rt] : "DRUM", UL_SMF_NAME_LEN);
                }
                if (raw_drum_vt[rt] < UL_SMF_MAX_TRK)
                    ul_smf_evs[i].vtrk = raw_drum_vt[rt];
            } else {
                if (raw_to_vt[rt] == 0xFFu && eff_n < UL_SMF_MAX_TRK) {
                    uint8_t vt = (uint8_t)eff_n++;
                    raw_to_vt[rt] = vt;
                    ul_smf_vtrks[vt].used = 1u;
                    ul_smf_vtrks[vt].primary_ch = ch;
                    ul_smf_vtrks[vt].is_drum = 0u;
                    ul_smf_vtrks[vt].prog = raw_prog[rt][ch];
                    ul_smf_vtrks[vt].min_note = 127u;
                    str_cpy(ul_smf_vtrks[vt].name, raw_name[rt], UL_SMF_NAME_LEN);
                }
                if (raw_to_vt[rt] < UL_SMF_MAX_TRK)
                    ul_smf_evs[i].vtrk = raw_to_vt[rt];
            }
        }
    }

    /* Compute per-virtual-track stats & musical role */
    for (uint32_t i = 0u; i < ev_n; i++) {
        uint8_t vt = ul_smf_evs[i].vtrk;
        ul_smf_vtrk_t *v;
        if (vt >= eff_n) continue;
        v = &ul_smf_vtrks[vt];
        v->note_count++;
        v->ch_mask |= (uint16_t)(1u << ul_smf_evs[i].ch);
        v->note_sum += ul_smf_evs[i].note;
        if (ul_smf_evs[i].note < v->min_note) v->min_note = ul_smf_evs[i].note;
        if (ul_smf_evs[i].note > v->max_note) v->max_note = ul_smf_evs[i].note;
    }

    /* Estimate peak simultaneous notes per virtual track */
    for (uint32_t vt = 0u; vt < eff_n; vt++) {
        ul_smf_vtrk_t *v = &ul_smf_vtrks[vt];
        uint32_t last_t = 0xFFFFFFFFu, poly = 0u, avg;
        if (!v->note_count) {
            v->role = UL_SMF_ROLE_NONE;
            continue;
        }
        for (uint32_t i = 0u; i < ev_n; i++) {
            if (ul_smf_evs[i].vtrk != vt) continue;
            if (ul_smf_evs[i].start_tick / (ppqn / 8u ? ppqn / 8u : 1u) == last_t) {
                poly++;
            } else {
                last_t = ul_smf_evs[i].start_tick / (ppqn / 8u ? ppqn / 8u : 1u);
                poly = 1u;
            }
            if (poly > v->peak_poly)
                v->peak_poly = (uint8_t)(poly > 255u ? 255u : poly);
        }
        avg = v->note_count ? (v->note_sum / v->note_count) : 60u;
        if (v->is_drum || smf_ci_contains(v->name, "DRUM") || smf_ci_contains(v->name, "PERC") ||
            smf_ci_contains(v->name, "KIT")) {
            if (v->is_drum || (v->min_note >= 35u && v->max_note <= 81u)) {
                v->is_drum = 1u;
                v->role = UL_SMF_ROLE_DRUM;
                continue;
            }
        }
        if ((v->prog >= 32u && v->prog <= 39u) || smf_ci_contains(v->name, "BASS") ||
            (avg < 52u && v->peak_poly <= 2u)) {
            v->role = UL_SMF_ROLE_BASS;
        } else if (v->peak_poly >= 3u ||
                   (v->prog != 0xFFu && (v->prog <= 23u || (v->prog >= 40u && v->prog <= 55u) ||
                                         (v->prog >= 88u && v->prog <= 95u))) ||
                   smf_ci_contains(v->name, "PAD") || smf_ci_contains(v->name, "CHORD") ||
                   smf_ci_contains(v->name, "PIANO") || smf_ci_contains(v->name, "STR")) {
            v->role = UL_SMF_ROLE_CHORD;
        } else {
            v->role = UL_SMF_ROLE_LEAD;
        }
    }

    if (info) {
        uint32_t bpm_x10 = (600000000u + tempo_us / 2u) / tempo_us;
        uint32_t bpm_i = (60000000u + tempo_us / 2u) / tempo_us;
        memset(info, 0, sizeof *info);
        info->format = fmt;
        info->raw_tracks = (uint16_t)raw_trk_done;
        info->eff_tracks = (uint16_t)eff_n;
        info->ppqn = ppqn;
        info->bpm = (uint16_t)clamp((int32_t)bpm_i, 40, 240);
        info->bpm_x10 = bpm_x10 < 400u ? 400u : (bpm_x10 > 2400u ? 2400u : bpm_x10);
        info->ts_num = ts_num;
        info->ts_den = ts_den;
        info->truncated = trunc;
    }
    *out_ev_n = ev_n;
    *out_vtrk_n = eff_n;
    return 0;
}

/* ------------------------ Mapping Virtual Tracks -> T1..T4 --------------- */

static void ul_smf_assign_mapping(uint32_t eff_n, const ul_smf_import_opts_t *opts,
                                  uint8_t vtrk_to_trk[UL_SMF_MAX_TRK],
                                  uint8_t trk_is_drum[NTRK],
                                  uint8_t trk_prog[NTRK],
                                  uint8_t trk_role[NTRK])
{
    uint32_t i;
    memset(vtrk_to_trk, 0xFF, UL_SMF_MAX_TRK);
    memset(trk_is_drum, 0, NTRK);
    memset(trk_prog, 0xFF, NTRK);
    memset(trk_role, UL_SMF_ROLE_NONE, NTRK);

    if (eff_n == 0u)
        return;

    if (eff_n == 1u) {
        uint8_t dst = opts->target_trk < NTRK ? opts->target_trk
                    : (ul_smf_vtrks[0].is_drum ? 3u : (uint8_t)(song.sel % NTRK));
        vtrk_to_trk[0] = dst;
        trk_is_drum[dst] = ul_smf_vtrks[0].is_drum;
        trk_prog[dst] = ul_smf_vtrks[0].prog;
        trk_role[dst] = ul_smf_vtrks[0].role;
        return;
    }

    if (opts->strat == UL_SMF_STRAT_HYBRID_16CH) {
        /* 4 Live Synth Hero Tracks (T1..T4) + leave all remaining tracks (5..16) unmapped for GM Bus */
        int32_t best_drum = -1, best_bass = -1, best_lead = -1, best_chord = -1;
        uint32_t drum_n = 0u, bass_n = 0u, lead_n = 0u, chord_n = 0u;

        for (i = 0u; i < eff_n; i++) {
            if (!ul_smf_vtrks[i].used || !ul_smf_vtrks[i].note_count) continue;
            if ((ul_smf_vtrks[i].is_drum || ul_smf_vtrks[i].role == UL_SMF_ROLE_DRUM) &&
                ul_smf_vtrks[i].note_count > drum_n) {
                drum_n = ul_smf_vtrks[i].note_count;
                best_drum = (int32_t)i;
            }
        }
        if (best_drum >= 0) {
            vtrk_to_trk[best_drum] = 3u;
            trk_is_drum[3] = 1u;
            trk_prog[3] = 0u;
            trk_role[3] = UL_SMF_ROLE_DRUM;
        }

        for (i = 0u; i < eff_n; i++) {
            if (!ul_smf_vtrks[i].used || !ul_smf_vtrks[i].note_count || vtrk_to_trk[i] != 0xFFu) continue;
            if (ul_smf_vtrks[i].role == UL_SMF_ROLE_BASS && ul_smf_vtrks[i].note_count > bass_n) {
                bass_n = ul_smf_vtrks[i].note_count;
                best_bass = (int32_t)i;
            }
        }
        if (best_bass >= 0) {
            vtrk_to_trk[best_bass] = 0u;
            trk_prog[0] = ul_smf_vtrks[best_bass].prog;
            trk_role[0] = UL_SMF_ROLE_BASS;
        }

        for (i = 0u; i < eff_n; i++) {
            if (!ul_smf_vtrks[i].used || !ul_smf_vtrks[i].note_count || vtrk_to_trk[i] != 0xFFu) continue;
            if (ul_smf_vtrks[i].role == UL_SMF_ROLE_LEAD && ul_smf_vtrks[i].note_count > lead_n) {
                lead_n = ul_smf_vtrks[i].note_count;
                best_lead = (int32_t)i;
            }
        }
        if (best_lead >= 0) {
            vtrk_to_trk[best_lead] = 1u;
            trk_prog[1] = ul_smf_vtrks[best_lead].prog;
            trk_role[1] = UL_SMF_ROLE_LEAD;
        }

        for (i = 0u; i < eff_n; i++) {
            if (!ul_smf_vtrks[i].used || !ul_smf_vtrks[i].note_count || vtrk_to_trk[i] != 0xFFu) continue;
            if (ul_smf_vtrks[i].role == UL_SMF_ROLE_CHORD && ul_smf_vtrks[i].note_count > chord_n) {
                chord_n = ul_smf_vtrks[i].note_count;
                best_chord = (int32_t)i;
            }
        }
        if (best_chord >= 0) {
            vtrk_to_trk[best_chord] = 2u;
            trk_prog[2] = ul_smf_vtrks[best_chord].prog;
            trk_role[2] = UL_SMF_ROLE_CHORD;
        }

        /* Fill any remaining empty T1..T4 slots 1:1 with top active tracks */
        for (uint32_t ti = 0u; ti < NTRK; ti++) {
            int32_t best_rem = -1;
            uint32_t rem_n = 0u;
            if (trk_role[ti] != UL_SMF_ROLE_NONE) continue;
            for (i = 0u; i < eff_n; i++) {
                if (!ul_smf_vtrks[i].used || !ul_smf_vtrks[i].note_count || vtrk_to_trk[i] != 0xFFu) continue;
                if (ul_smf_vtrks[i].note_count > rem_n) {
                    rem_n = ul_smf_vtrks[i].note_count;
                    best_rem = (int32_t)i;
                }
            }
            if (best_rem >= 0) {
                vtrk_to_trk[best_rem] = (uint8_t)ti;
                trk_is_drum[ti] = ul_smf_vtrks[best_rem].is_drum;
                trk_prog[ti] = ul_smf_vtrks[best_rem].prog;
                trk_role[ti] = ul_smf_vtrks[best_rem].role;
            }
        }
        return;
    }

    if ((eff_n <= NTRK && opts->strat != UL_SMF_STRAT_MERGE_ROLE) || opts->strat == UL_SMF_STRAT_EXACT4) {
        uint32_t lim = eff_n < NTRK ? eff_n : NTRK;
        for (i = 0u; i < lim; i++) {
            vtrk_to_trk[i] = (uint8_t)i;
            trk_is_drum[i] = ul_smf_vtrks[i].is_drum;
            trk_prog[i] = ul_smf_vtrks[i].prog;
            trk_role[i] = ul_smf_vtrks[i].role;
        }
        return;
    }

    if (opts->strat == UL_SMF_STRAT_MERGE_ROLE) {
        for (i = 0u; i < eff_n; i++) {
            uint8_t dst = 2u;
            if (ul_smf_vtrks[i].is_drum || ul_smf_vtrks[i].role == UL_SMF_ROLE_DRUM) dst = 3u;
            else if (ul_smf_vtrks[i].role == UL_SMF_ROLE_BASS) dst = 0u;
            else if (ul_smf_vtrks[i].role == UL_SMF_ROLE_CHORD) dst = 1u;
            else dst = 2u;
            vtrk_to_trk[i] = dst;
            if (ul_smf_vtrks[i].is_drum) trk_is_drum[dst] = 1u;
            if (trk_prog[dst] == 0xFFu) trk_prog[dst] = ul_smf_vtrks[i].prog;
            if (trk_role[dst] == UL_SMF_ROLE_NONE) trk_role[dst] = ul_smf_vtrks[i].role;
        }
        return;
    }

    /* UL_SMF_STRAT_AUTO for >4 tracks:
     * - All Drum tracks -> T4 (index 3)
     * - Best Bass -> T1 (index 0)
     * - Best Lead -> T2 (index 1)
     * - Remaining harmonic / poly / secondary tracks fold into T3 (index 2, or T4 if no drums) */
    uint8_t has_drum = 0u;
    int32_t best_bass = -1, best_lead = -1;
    uint32_t bass_score = 0xFFFFFFFFu, lead_score = 0u;

    for (i = 0u; i < eff_n; i++) {
        if (ul_smf_vtrks[i].is_drum || ul_smf_vtrks[i].role == UL_SMF_ROLE_DRUM) {
            vtrk_to_trk[i] = 3u;
            trk_is_drum[3] = 1u;
            trk_role[3] = UL_SMF_ROLE_DRUM;
            trk_prog[3] = 0u;
            has_drum = 1u;
        }
    }

    for (i = 0u; i < eff_n; i++) {
        uint32_t avg;
        if (vtrk_to_trk[i] != 0xFFu) continue;
        avg = ul_smf_vtrks[i].note_count ? (ul_smf_vtrks[i].note_sum / ul_smf_vtrks[i].note_count) : 60u;
        if (ul_smf_vtrks[i].role == UL_SMF_ROLE_BASS && avg < bass_score) {
            bass_score = avg;
            best_bass = (int32_t)i;
        }
    }
    if (best_bass < 0) {
        for (i = 0u; i < eff_n; i++) {
            uint32_t avg;
            if (vtrk_to_trk[i] != 0xFFu) continue;
            avg = ul_smf_vtrks[i].note_count ? (ul_smf_vtrks[i].note_sum / ul_smf_vtrks[i].note_count) : 60u;
            if (avg < bass_score) {
                bass_score = avg;
                best_bass = (int32_t)i;
            }
        }
    }
    if (best_bass >= 0) {
        vtrk_to_trk[best_bass] = 0u;
        trk_prog[0] = ul_smf_vtrks[best_bass].prog;
        trk_role[0] = UL_SMF_ROLE_BASS;
    }

    for (i = 0u; i < eff_n; i++) {
        uint32_t avg, sc;
        if (vtrk_to_trk[i] != 0xFFu) continue;
        avg = ul_smf_vtrks[i].note_count ? (ul_smf_vtrks[i].note_sum / ul_smf_vtrks[i].note_count) : 60u;
        sc = avg + (ul_smf_vtrks[i].role == UL_SMF_ROLE_LEAD ? 40u : 0u);
        if (sc > lead_score) {
            lead_score = sc;
            best_lead = (int32_t)i;
        }
    }
    if (best_lead >= 0) {
        vtrk_to_trk[best_lead] = 1u;
        trk_prog[1] = ul_smf_vtrks[best_lead].prog;
        trk_role[1] = UL_SMF_ROLE_LEAD;
    }

    uint8_t next_poly = 2u;
    for (i = 0u; i < eff_n; i++) {
        uint8_t dst;
        if (vtrk_to_trk[i] != 0xFFu) continue;
        if (!has_drum && next_poly == 2u && trk_role[2] != UL_SMF_ROLE_NONE)
            dst = 3u;
        else
            dst = next_poly;
        vtrk_to_trk[i] = dst;
        if (trk_prog[dst] == 0xFFu) trk_prog[dst] = ul_smf_vtrks[i].prog;
        if (trk_role[dst] == UL_SMF_ROLE_NONE) trk_role[dst] = UL_SMF_ROLE_CHORD;
        if (NTRK > 4u) {
            uint8_t nxt = (uint8_t)((next_poly + 1u) % NTRK);
            while (nxt == 0u || nxt == 1u || (has_drum && nxt == 3u))
                nxt = (uint8_t)((nxt + 1u) % NTRK);
            next_poly = nxt;
        } else {
            if (!has_drum && next_poly == 2u) next_poly = 3u;
            else if (!has_drum && next_poly == 3u) next_poly = 2u;
        }
    }
}

/* ------------------------ Quantization & Step Builder -------------------- */

static uint32_t ul_smf_tps(uint16_t ppqn, uint8_t qdiv)
{
    uint32_t q = ppqn ? ppqn : UL_SMF_PPQN_DEFAULT;
    if (qdiv == 0u) return q;
    if (qdiv == 1u) return q / 2u ? q / 2u : 1u;
    if (qdiv == 3u) return q / 8u ? q / 8u : 1u;
    return q / 4u ? q / 4u : 1u; /* 1/16 default */
}

/* Build NSTEP (1024) steps for track ti from events falling in [step_base, step_base + NSTEP). */
static uint16_t ul_smf_build_track_slice(uint32_t ti, uint32_t ev_n, const uint8_t vtrk_to_trk[UL_SMF_MAX_TRK],
                                         uint8_t is_drum, uint32_t tps, uint32_t step_base,
                                         step_t *dst_steps, uint8_t *out_has_nudge, uint16_t *out_notes)
{
    uint32_t i, s, max_active_step = 0u, nnotes = 0u;
    uint8_t has_nd = 0u;

    memset(ul_smf_st_n, 0, sizeof ul_smf_st_n);
    memset(ul_smf_st_ratch, 0, sizeof ul_smf_st_ratch);
    memset(ul_smf_st_nudge, 0, sizeof ul_smf_st_nudge);
    memset(ul_smf_st_tick0, 0, sizeof ul_smf_st_tick0);

    for (s = 0u; s < NSTEP; s++) {
        memset(&dst_steps[s], 0, sizeof dst_steps[s]);
        dst_steps[s].time = ST_REST;
    }

    for (i = 0u; i < ev_n; i++) {
        const ul_smf_ev_t *ev = &ul_smf_evs[i];
        uint32_t base_s, rem, step_abs, dur_steps;
        int32_t off_ticks, nd16;
        if (ev->vtrk >= UL_SMF_MAX_TRK || vtrk_to_trk[ev->vtrk] != ti)
            continue;
        base_s = ev->start_tick / tps;
        rem = ev->start_tick % tps;
        step_abs = base_s;
        if (rem >= (tps * 7u) / 8u) {
            int same_step_started = 0;
            if (base_s >= step_base && base_s < step_base + NSTEP) {
                uint32_t bs = base_s - step_base;
                if (is_drum ? (dst_steps[bs].time == ST_NOTE) : (ul_smf_st_n[bs] > 0u))
                    same_step_started = 1;
            }
            if (!same_step_started)
                step_abs = base_s + 1u;
        }
        if (step_abs < step_base || step_abs >= step_base + NSTEP)
            continue;
        s = step_abs - step_base;
        off_ticks = (int32_t)ev->start_tick - (int32_t)(step_abs * tps);
        nd16 = (off_ticks * NUDGE_DIV + (off_ticks >= 0 ? (int32_t)tps / 2 : -(int32_t)tps / 2)) / (int32_t)(tps ? tps : 1u);
        nd16 = clamp(nd16, -8, 7);
        if ((off_ticks < 0 ? -off_ticks : off_ticks) < (int32_t)(tps / 32u))
            nd16 = 0;

        dur_steps = (ev->dur_ticks + tps / 2u) / tps;
        if (dur_steps < 1u) dur_steps = 1u;
        if (dur_steps > NSTEP - s) dur_steps = NSTEP - s;

        if (is_drum) {
            uint32_t lane = drum_lane(ev->note) & (NLANE - 1u);
            uint8_t prev_hit = dst_steps[s].hit;
            if (dst_steps[s].time != ST_NOTE) {
                dst_steps[s].time = ST_NOTE;
                ul_smf_st_tick0[s] = ev->start_tick;
                ul_smf_st_ratch[s] = 1u;
                ul_smf_st_nudge[s] = (int8_t)nd16;
            } else if (ev->start_tick != ul_smf_st_tick0[s] && ((prev_hit >> lane) & 1u)) {
                if (ul_smf_st_ratch[s] < 8u) ul_smf_st_ratch[s]++;
            }
            dst_steps[s].hit |= (uint8_t)(1u << lane);
            if (ev->vel >= 112u)
                dst_steps[s].acc |= (uint8_t)(1u << lane);
            if (ev->vel > step_vel(&dst_steps[s]))
                step_set_vel(&dst_steps[s], ev->vel);
            nnotes++;
            if (s > max_active_step) max_active_step = s;
        } else {
            uint8_t cnt = ul_smf_st_n[s], k, found = 0u;
            for (k = 0u; k < cnt; k++) {
                if (ul_smf_st_notes[s][k] == ev->note) {
                    found = 1u;
                    if (ev->vel > ul_smf_st_vels[s][k]) ul_smf_st_vels[s][k] = ev->vel;
                    if (dur_steps > ul_smf_st_durs[s][k]) ul_smf_st_durs[s][k] = (uint16_t)dur_steps;
                    if (ev->start_tick != ul_smf_st_tick0[s] && ul_smf_st_ratch[s] < 8u)
                        ul_smf_st_ratch[s]++;
                    break;
                }
            }
            if (!found) {
                if (cnt == 0u) {
                    ul_smf_st_tick0[s] = ev->start_tick;
                    ul_smf_st_ratch[s] = 1u;
                    ul_smf_st_nudge[s] = (int8_t)nd16;
                }
                if (cnt < 8u) {
                    ul_smf_st_notes[s][cnt] = ev->note;
                    ul_smf_st_vels[s][cnt]  = ev->vel;
                    ul_smf_st_durs[s][cnt]  = (uint16_t)dur_steps;
                    ul_smf_st_n[s] = (uint8_t)(cnt + 1u);
                } else {
                    /* Replace lowest-priority inner note (preserve bass + top melody) */
                    uint8_t min_p = 127u, max_p = 0u, rep = 0u, min_v = 255u;
                    for (k = 0u; k < 8u; k++) {
                        if (ul_smf_st_notes[s][k] < min_p) min_p = ul_smf_st_notes[s][k];
                        if (ul_smf_st_notes[s][k] > max_p) max_p = ul_smf_st_notes[s][k];
                    }
                    for (k = 0u; k < 8u; k++) {
                        if (ul_smf_st_notes[s][k] == min_p || ul_smf_st_notes[s][k] == max_p) continue;
                        if (ul_smf_st_vels[s][k] < min_v) { min_v = ul_smf_st_vels[s][k]; rep = k; }
                    }
                    if (ev->note < min_p || ev->note > max_p || ev->vel >= min_v) {
                        ul_smf_st_notes[s][rep] = ev->note;
                        ul_smf_st_vels[s][rep]  = ev->vel;
                        ul_smf_st_durs[s][rep]  = (uint16_t)dur_steps;
                    }
                }
                nnotes++;
            }
            if (s > max_active_step) max_active_step = s;
        }
    }

    if (is_drum) {
        for (s = 0u; s < NSTEP; s++) {
            if (dst_steps[s].time == ST_NOTE) {
                if (ul_smf_st_ratch[s] > 1u) {
                    step_set_ratchet(&dst_steps[s], ul_smf_st_ratch[s]);
                } else if (ul_smf_st_nudge[s] != 0) {
                    step_set_nudge(&dst_steps[s], ul_smf_st_nudge[s]);
                    has_nd = 1u;
                }
            }
        }
    } else {
        /* Pass 1: polyphonic <= 4 priority selection (bass + top melody + highest-vel inner notes) */
        uint16_t step_max_dur[NSTEP];
        memset(step_max_dur, 0, sizeof step_max_dur);
        for (s = 0u; s < NSTEP; s++) {
            uint8_t cnt = ul_smf_st_n[s];
            uint8_t kept_idx[4], kn = 0u, k, j;
            uint8_t max_vel = 0u;
            if (!cnt) continue;

            if (cnt <= 4u) {
                for (k = 0u; k < cnt; k++) kept_idx[kn++] = k;
            } else {
                uint8_t lo = 0u, hi = 0u;
                uint8_t used_m = 0u;
                for (k = 1u; k < cnt; k++) {
                    if (ul_smf_st_notes[s][k] < ul_smf_st_notes[s][lo]) lo = k;
                    if (ul_smf_st_notes[s][k] > ul_smf_st_notes[s][hi]) hi = k;
                }
                kept_idx[kn++] = lo;
                used_m |= (uint8_t)(1u << lo);
                if (hi != lo) {
                    kept_idx[kn++] = hi;
                    used_m |= (uint8_t)(1u << hi);
                }
                while (kn < 4u) {
                    int32_t best = -1;
                    uint8_t bv = 0u;
                    for (k = 0u; k < cnt; k++) {
                        if ((used_m >> k) & 1u) continue;
                        if (best < 0 || ul_smf_st_vels[s][k] > bv) {
                            best = (int32_t)k;
                            bv = ul_smf_st_vels[s][k];
                        }
                    }
                    if (best < 0) break;
                    kept_idx[kn++] = (uint8_t)best;
                    used_m |= (uint8_t)(1u << (uint8_t)best);
                }
            }

            /* Sort kept notes ascending by pitch */
            for (k = 0u; k < kn; k++) {
                dst_steps[s].note[k] = ul_smf_st_notes[s][kept_idx[k]];
                if (ul_smf_st_vels[s][kept_idx[k]] > max_vel)
                    max_vel = ul_smf_st_vels[s][kept_idx[k]];
                if (ul_smf_st_durs[s][kept_idx[k]] > step_max_dur[s])
                    step_max_dur[s] = ul_smf_st_durs[s][kept_idx[k]];
            }
            for (k = 1u; k < kn; k++) {
                uint8_t key = dst_steps[s].note[k];
                j = k;
                while (j > 0u && dst_steps[s].note[j - 1u] > key) {
                    dst_steps[s].note[j] = dst_steps[s].note[j - 1u];
                    j--;
                }
                dst_steps[s].note[j] = key;
            }
            dst_steps[s].n = kn;
            dst_steps[s].time = ST_NOTE;
            step_set_vel(&dst_steps[s], max_vel ? max_vel : 96u);
            if (max_vel >= 112u)
                dst_steps[s].flags |= SF_ACCENT;
            if (ul_smf_st_ratch[s] > 1u) {
                step_set_ratchet(&dst_steps[s], ul_smf_st_ratch[s]);
                step_max_dur[s] = 1u;
            } else if (ul_smf_st_nudge[s] != 0) {
                step_set_nudge(&dst_steps[s], ul_smf_st_nudge[s]);
                has_nd = 1u;
            }
        }

        /* Pass 2: extend ST_TIE steps for sustained notes */
        for (s = 0u; s < NSTEP; s++) {
            uint32_t d = step_max_dur[s], k;
            if (dst_steps[s].time != ST_NOTE || d <= 1u) continue;
            for (k = 1u; k < d && (s + k) < NSTEP; k++) {
                if (dst_steps[s + k].time == ST_NOTE)
                    break;
                dst_steps[s + k].time = ST_TIE;
                if (s + k > max_active_step) max_active_step = s + k;
            }
        }
    }

    if (out_has_nudge) *out_has_nudge = has_nd;
    if (out_notes) *out_notes = (uint16_t)nnotes;
    if (!nnotes) return 0u;
    uint32_t pat_len = ((max_active_step + 16u) / 16u) * 16u;
    if (pat_len < 16u) pat_len = 16u;
    if (pat_len > NSTEP) pat_len = NSTEP;
    return (uint16_t)pat_len;
}

/* ------------------------ Public SMF Importer ---------------------------- */

static int ul_smf_import(const uint8_t *buf, uint32_t len, const ul_smf_import_opts_t *in_opts, ul_smf_info_t *out_info)
{
    ul_smf_import_opts_t opts;
    ul_smf_info_t info;
    uint32_t ev_n = 0u, eff_n = 0u, tps, i, max_step_abs = 0u, ti;
    uint8_t vtrk_to_trk[UL_SMF_MAX_TRK];
    uint8_t trk_is_drum[NTRK];
    uint8_t trk_prog[NTRK];
    uint8_t trk_role[NTRK];

    if (in_opts) opts = *in_opts;
    else ul_smf_import_defaults(&opts);

    if (ul_smf_parse(buf, len, &info, &ev_n, &eff_n) != 0)
        return -1;
    if (chain_busy())
        return -2;

    tps = ul_smf_tps(info.ppqn, opts.quant_div);
    ul_smf_assign_mapping(eff_n, &opts, vtrk_to_trk, trk_is_drum, trk_prog, trk_role);

    for (i = 0u; i < ev_n; i++) {
        uint32_t s_end = (ul_smf_evs[i].start_tick + ul_smf_evs[i].dur_ticks + tps / 2u) / tps;
        if (s_end > max_step_abs) max_step_abs = s_end;
    }
    info.total_steps = max_step_abs + (ev_n ? 1u : 0u);

    /* Apply global BPM */
    song.g[G_BPM] = (int16_t)clamp((int32_t)info.bpm, GP[G_BPM].min, GP[G_BPM].max);

    /* Optionally assign matching GM engines/presets */
    if (opts.assign_engines) {
        for (ti = 0u; ti < NTRK; ti++) {
            if (trk_role[ti] != UL_SMF_ROLE_NONE) {
                uint8_t eng = 0u, pr = 0u;
                ul_smf_gm_to_engine(trk_prog[ti] == 0xFFu ? 0u : trk_prog[ti], trk_is_drum[ti], &eng, &pr);
                set_engine_of(&trk[ti], eng);
                apply_preset_to(&trk[ti], pr);
            }
        }
    }

    /* Slice 0 -> active runtime tracks trk[0..3] */
    for (ti = 0u; ti < NTRK; ti++) {
        track_t *t = &trk[ti];
        uint8_t has_nd = 0u;
        uint16_t nnotes = 0u, plen = 0u;

        info.trk_role[ti] = trk_role[ti];
        if (trk_role[ti] == UL_SMF_ROLE_NONE && !opts.clear_unused)
            continue;

        load_begin(t, UNDO_PAT);
        track_defaults_steps(t);
        for (i = 0u; i < NSTEP; i++)
            sk_step_clear_ext(ti, i);

        if (trk_role[ti] != UL_SMF_ROLE_NONE) {
            plen = ul_smf_build_track_slice(ti, ev_n, vtrk_to_trk,
                                            trk_is_drum[ti] || drum_track(t),
                                            tps, 0u, t->step, &has_nd, &nnotes);
            t->p[P_SLEN] = (int16_t)(plen ? plen : 16u);
            t->p[P_SDIV] = (int16_t)(opts.quant_div <= 3u ? opts.quant_div : 2u);
            t->p[P_SQNT] = has_nd ? 0 : 1;
            t->seq_active = nnotes > 0u ? 1u : 0u;
            if (nnotes > 0u)
                parts_set_off(ti, 0);
        } else {
            t->p[P_SLEN] = 16;
            t->p[P_SDIV] = 2;
            t->p[P_SQNT] = 1;
            t->seq_active = 0u;
        }
        info.imported_steps[ti] = plen;
        info.imported_notes[ti] = nnotes;
        pat_sig[ti] = ~steps_sig(t);
        pat_from[ti] = 0u;
        load_end(t);
    }

    /* Long Song (> 1024 steps) -> split across proj_slot[0..PROJ_SLOTS-1] & chain_config */
    if (opts.split_long && info.total_steps > NSTEP) {
        uint32_t nslots = (info.total_steps + NSTEP - 1u) / NSTEP;
        uint32_t sl;
        if (nslots > PROJ_SLOTS) {
            nslots = PROJ_SLOTS;
            info.truncated = 1u;
        }
        chain_defaults(&chain_config);
        chain_config.count = (uint8_t)nslots;
        for (sl = 0u; sl < nslots; sl++) {
            uint32_t slice_max_len = 16u;
            project_capture(&proj_scratch);
            for (ti = 0u; ti < NTRK; ti++) {
                uint8_t has_nd = 0u;
                uint16_t nnotes = 0u, plen = 0u;
                if (trk_role[ti] != UL_SMF_ROLE_NONE) {
                    plen = ul_smf_build_track_slice(ti, ev_n, vtrk_to_trk,
                                                    trk_is_drum[ti] || drum_track(&trk[ti]),
                                                    tps, sl * NSTEP, proj_scratch.t[ti].step,
                                                    &has_nd, &nnotes);
                    if (plen > slice_max_len) slice_max_len = plen;
                } else {
                    uint32_t k;
                    for (k = 0u; k < NSTEP; k++) {
                        memset(&proj_scratch.t[ti].step[k], 0, sizeof(step_t));
                        proj_scratch.t[ti].step[k].time = ST_REST;
                    }
                }
                proj_scratch.t[ti].p[P_SDIV] = (int16_t)(opts.quant_div <= 3u ? opts.quant_div : 2u);
                proj_scratch.t[ti].p[P_SQNT] = has_nd ? 0 : 1;
                proj_scratch.t[ti].p[P_SLEN] = (int16_t)(plen ? plen : 16u);
            }
            /* Synchronize track lengths across the section so chain_clock aligns cleanly */
            if (sl + 1u < nslots) slice_max_len = NSTEP;
            for (ti = 0u; ti < NTRK; ti++)
                if (trk_role[ti] != UL_SMF_ROLE_NONE)
                    proj_scratch.t[ti].p[P_SLEN] = (int16_t)slice_max_len;
            (void)proj_pack(&proj_slot[sl], &proj_scratch);
            chain_config.row[sl] = chain_row_of(sl, 1u);
        }
        info.chain_sections = (uint8_t)nslots;
    } else if (info.total_steps > NSTEP) {
        info.truncated = 1u;
    }

    ul_gm_bus_ensure_init();
    if (opts.strat == UL_SMF_STRAT_HYBRID_16CH) {
        uint32_t c, vt;
        uint32_t max_ev_tick = 0u, loop_ticks = 0u, pat_max_steps = 16u;
        ul_gm_bus_reset_router();
        for (c = 0u; c < UL_GM_CH; c++)
            ul_gm_bus.ch_mode[c] = UL_GM_MODE_MUTE;

        for (vt = 0u; vt < eff_n; vt++) {
            const ul_smf_vtrk_t *v = &ul_smf_vtrks[vt];
            uint8_t mapped_ti = (vt < UL_SMF_MAX_TRK) ? vtrk_to_trk[vt] : 0xFFu;
            if (!v->used || !v->note_count) continue;
            for (c = 0u; c < UL_GM_CH; c++) {
                if (!((v->ch_mask >> c) & 1u)) continue;
                if (mapped_ti < NTRK) {
                    if (ul_gm_bus.ch_mode[c] != UL_GM_MODE_BUS)
                        ul_gm_bus.ch_mode[c] = ul_gm_mode_for_trk(mapped_ti);
                } else {
                    ul_gm_bus.ch_mode[c] = UL_GM_MODE_BUS;
                    info.gm_ch_mask |= (uint16_t)(1u << c);
                }
                ul_gm_bus.ch_prog[c] = (c == 9u) ? 0u : (v->prog != 0xFFu ? v->prog : 0u);
            }
        }
        for (c = 0u; c < UL_GM_CH; c++) {
            if (ul_gm_bus.ch_mode[c] == UL_GM_MODE_BUS)
                info.gm_channels++;
        }

        for (i = 0u; i < NTRK; i++) {
            if (info.imported_steps[i] > pat_max_steps)
                pat_max_steps = info.imported_steps[i];
        }
        for (i = 0u; i < ev_n; i++) {
            uint32_t et = ul_smf_evs[i].start_tick + ul_smf_evs[i].dur_ticks;
            if (et > max_ev_tick) max_ev_tick = et;
        }
        if (opts.split_long && info.chain_sections > 0u) {
            uint32_t steps_aligned = ((info.total_steps + 15u) / 16u) * 16u;
            loop_ticks = steps_aligned * tps;
        } else {
            uint32_t bar_ticks = 16u * tps;
            loop_ticks = pat_max_steps * tps;
            if (max_ev_tick > loop_ticks && max_ev_tick <= NSTEP * tps)
                loop_ticks = ((max_ev_tick + bar_ticks - 1u) / bar_ticks) * bar_ticks;
            if (loop_ticks == 0u) loop_ticks = bar_ticks;
        }

        ul_gm_bus.bus_enabled = 1u;
        ul_gm_bus_arm_smf(ev_n, info.ppqn, loop_ticks);

        ul_gm_bank_init();
        for (c = 0u; c < UL_GM_CH; c++) {
            if (ul_gm_bus.ch_mode[c] == UL_GM_MODE_BUS)
                (void)ul_gm_bank_ensure_fallback_prog(ul_gm_bus.ch_prog[c], (uint8_t)(c == 9u));
        }
        ul_gm_bus.fs1_load_state = 1u;
        ul_gm_bus.fs1_dp_idx     = 0u;
        memset(ul_gm_bus.fs1_dp_tried, 0, sizeof(ul_gm_bus.fs1_dp_tried));
    } else {
        ul_gm_bus.bus_enabled    = 0u;
        ul_gm_bus.seq_loaded     = 0u;
        ul_gm_bus.fs1_load_state = 0u;
        ul_gm_bus_all_notes_off();
    }

    cursor_fix();
    sync_reload = 1;
    ui.force = 1;
    ul_smf_last_info = info;
    if (out_info) *out_info = info;
    return 0;
}

/* ------------------------ Public SMF Exporter ---------------------------- */

static uint32_t ul_smf_step_ticks(uint16_t ppqn, uint32_t div)
{
    static const uint8_t DEN[6] = {1, 2, 4, 8, 3, 6};
    uint32_t q = ppqn ? ppqn : UL_SMF_PPQN_DEFAULT;
    if (div < 6u) return q / DEN[div] ? q / DEN[div] : 1u;
    if (div < 10u) return q << (div - 5u);
    return q / DEN[div % 6u] ? q / DEN[div % 6u] : 1u;
}

static uint32_t ul_smf_swung_ticks(uint32_t base_ticks, int32_t sw, uint32_t idx)
{
    int32_t delta = sw * (int32_t)base_ticks / 250;
    int32_t res = (int32_t)base_ticks + ((idx & 1u) ? -delta : delta);
    return res > 1 ? (uint32_t)res : 1u;
}

static void ul_smf_push_out_ev(uint32_t *cnt, uint32_t tick, uint8_t status, uint8_t d1, uint8_t d2, uint8_t ord)
{
    if (*cnt >= UL_SMF_MAX_OUT_EV)
        return;
    ul_smf_out_ev_t *e = &ul_smf_out_evs[(*cnt)++];
    e->tick = tick;
    e->status = status;
    e->d1 = (uint8_t)(d1 & 0x7Fu);
    e->d2 = (uint8_t)(d2 & 0x7Fu);
    e->sort_ord = ord;
}

static void ul_smf_sort_out_evs(uint32_t n)
{
    uint32_t i, j;
    for (i = 1u; i < n; i++) {
        ul_smf_out_ev_t key = ul_smf_out_evs[i];
        j = i;
        while (j > 0u) {
            const ul_smf_out_ev_t *prev = &ul_smf_out_evs[j - 1u];
            if (prev->tick < key.tick) break;
            if (prev->tick == key.tick && prev->sort_ord <= key.sort_ord) break;
            ul_smf_out_evs[j] = ul_smf_out_evs[j - 1u];
            j--;
        }
        ul_smf_out_evs[j] = key;
    }
}

static void ul_smf_emit_step_span(uint32_t ti, const step_t *steps, uint32_t len, uint32_t div,
                                  int32_t swing_val, int32_t gate_val, uint8_t qnt_on, uint8_t is_drum,
                                  uint32_t origin_tick, uint32_t end_limit_tick, uint16_t ppqn,
                                  const ul_smf_export_opts_t *opts, uint32_t *ev_cnt,
                                  uint16_t *out_max_steps)
{
    uint32_t base_t = ul_smf_step_ticks(ppqn, div);
    uint32_t tick = origin_tick, idx = 0u, steps_emitted = 0u;
    uint8_t ch = is_drum ? 9u : (uint8_t)(ti % NTRK);

    if (len == 0u || len > NSTEP) len = 16u;
    while (tick < end_limit_tick) {
        uint32_t si = idx % len;
        uint32_t slen = opts->include_swing_nudge ? ul_smf_swung_ticks(base_t, swing_val, si) : base_t;
        const step_t *s = &steps[si];

        if (tick + slen > end_limit_tick && end_limit_tick != 0xFFFFFFFFu)
            slen = end_limit_tick - tick;

        if (s->time == ST_NOTE && (s->n > 0u || s->hit > 0u)) {
            uint32_t hits = opts->include_ratchet ? step_ratchet(s) : 1u;
            uint32_t bvel = (s->flags & SF_ACCENT)
                          ? (step_vel(s) >= 112u ? step_vel(s) : 118u)
                          : (step_vel(s) ? step_vel(s) : 96u);
            int32_t nd_off = 0;
            if (!qnt_on && opts->include_swing_nudge && hits == 1u) {
                int32_t nd16 = step_nudge(s);
                nd_off = nd16 * (int32_t)base_t / NUDGE_DIV;
            }
            if (hits > 1u) {
                uint32_t h;
                uint32_t sub_len = slen / hits;
                uint32_t sub_gate = sub_len * (uint32_t)clamp(gate_val, 1, 127) / 128u;
                if (sub_gate < 1u) sub_gate = 1u;
                for (h = 0u; h < hits; h++) {
                    uint32_t on_t = tick + h * sub_len;
                    uint32_t off_t = on_t + sub_gate;
                    uint32_t k;
                    if (off_t <= on_t) off_t = on_t + 1u;
                    for (k = 0u; k < s->n && k < 4u; k++) {
                        uint8_t mch = (is_drum && !s->hit) ? 9u : ch;
                        ul_smf_push_out_ev(ev_cnt, on_t, (uint8_t)(0x90u | mch), s->note[k], (uint8_t)bvel, 2u);
                        ul_smf_push_out_ev(ev_cnt, off_t, (uint8_t)(0x80u | mch), s->note[k], 0u, 1u);
                    }
                    for (k = 0u; k < NLANE; k++) {
                        if ((s->hit >> k) & 1u) {
                            uint8_t dvel = (uint8_t)(((s->acc >> k) & 1u) ? 127u : bvel);
                            ul_smf_push_out_ev(ev_cnt, on_t, 0x99u, DRUM_LANE_NOTE[k], dvel, 2u);
                            ul_smf_push_out_ev(ev_cnt, off_t, 0x89u, DRUM_LANE_NOTE[k], 0u, 1u);
                        }
                    }
                }
            } else {
                /* Look ahead for consecutive ST_TIE steps inside the pattern/span */
                uint32_t ties = 0u, t_acc = 0u;
                uint32_t gate_t = slen * (uint32_t)clamp(gate_val, 1, 127) / 128u;
                int32_t on_signed = (int32_t)tick + nd_off;
                uint32_t on_t = on_signed > 0 ? (uint32_t)on_signed : 0u;
                uint32_t off_t;
                if (gate_t < 1u) gate_t = 1u;
                while (ties + 1u < len && (tick + slen + t_acc) < end_limit_tick) {
                    uint32_t ni = (si + ties + 1u) % len;
                    if (steps[ni].time != ST_TIE) break;
                    uint32_t next_slen = opts->include_swing_nudge
                                       ? ul_smf_swung_ticks(base_t, swing_val, ni) : base_t;
                    t_acc += next_slen;
                    ties++;
                }
                if (ties > 0u) {
                    uint32_t min_last = (base_t * 3u) / 4u;
                    uint32_t tail_t = gate_t > min_last ? gate_t : min_last;
                    if (tail_t >= slen) tail_t = slen - 1u;
                    off_t = tick + t_acc + tail_t;
                } else {
                    off_t = on_t + gate_t;
                }
                if (end_limit_tick != 0xFFFFFFFFu && off_t > end_limit_tick)
                    off_t = end_limit_tick;
                if (off_t <= on_t) off_t = on_t + 1u;

                for (uint32_t k = 0u; k < s->n && k < 4u; k++) {
                    uint8_t mch = is_drum ? 9u : ch;
                    ul_smf_push_out_ev(ev_cnt, on_t, (uint8_t)(0x90u | mch), s->note[k], (uint8_t)bvel, 2u);
                    ul_smf_push_out_ev(ev_cnt, off_t, (uint8_t)(0x80u | mch), s->note[k], 0u, 1u);
                }
                for (uint32_t k = 0u; k < NLANE; k++) {
                    if ((s->hit >> k) & 1u) {
                        uint8_t dvel = (uint8_t)(((s->acc >> k) & 1u) ? 127u : bvel);
                        uint32_t d_off = on_t + (gate_t < (ppqn / 4u) ? gate_t : (ppqn / 4u));
                        if (d_off <= on_t) d_off = on_t + 1u;
                        ul_smf_push_out_ev(ev_cnt, on_t, 0x99u, DRUM_LANE_NOTE[k], dvel, 2u);
                        ul_smf_push_out_ev(ev_cnt, d_off, 0x89u, DRUM_LANE_NOTE[k], 0u, 1u);
                    }
                }
            }
        }

        tick += slen;
        idx++;
        steps_emitted++;
        if (end_limit_tick == 0xFFFFFFFFu && idx >= len)
            break;
    }

    if (out_max_steps && steps_emitted > *out_max_steps)
        *out_max_steps = (uint16_t)steps_emitted;
}

static uint32_t ul_smf_write_mtrk(uint8_t *dst, uint32_t pos, uint32_t cap,
                                  const char *trk_name, int write_meta, uint32_t us_per_qn,
                                  uint8_t ts_num, uint8_t ts_den_pow,
                                  uint32_t ev_cnt)
{
    uint32_t len_off, data_start, last_tick = 0u, i;
    if (pos + 8u > cap) return 0u;
    dst[pos++] = 'M'; dst[pos++] = 'T'; dst[pos++] = 'r'; dst[pos++] = 'k';
    len_off = pos;
    pos += 4u;
    data_start = pos;

    if (trk_name && trk_name[0]) {
        uint32_t nl = (uint32_t)str_len(trk_name);
        if (nl > 32u) nl = 32u;
        pos = smf_wr_vlq(dst, pos, cap, 0u);
        if (pos + 3u + nl <= cap) {
            dst[pos++] = 0xFFu;
            dst[pos++] = 0x03u;
            dst[pos++] = (uint8_t)nl;
            memcpy(dst + pos, trk_name, nl);
        }
        pos += nl;
    }

    if (write_meta) {
        /* Time Signature FF 58 04 nn dd 18 08 */
        pos = smf_wr_vlq(dst, pos, cap, 0u);
        if (pos + 7u <= cap) {
            dst[pos++] = 0xFFu; dst[pos++] = 0x58u; dst[pos++] = 0x04u;
            dst[pos++] = ts_num; dst[pos++] = ts_den_pow; dst[pos++] = 24u; dst[pos++] = 8u;
        }
        /* Set Tempo FF 51 03 tt tt tt */
        pos = smf_wr_vlq(dst, pos, cap, 0u);
        if (pos + 6u <= cap) {
            dst[pos++] = 0xFFu; dst[pos++] = 0x51u; dst[pos++] = 0x03u;
            dst[pos++] = (uint8_t)((us_per_qn >> 16) & 0xFFu);
            dst[pos++] = (uint8_t)((us_per_qn >> 8) & 0xFFu);
            dst[pos++] = (uint8_t)(us_per_qn & 0xFFu);
        }
    }

    for (i = 0u; i < ev_cnt; i++) {
        const ul_smf_out_ev_t *e = &ul_smf_out_evs[i];
        uint32_t delta = e->tick >= last_tick ? (e->tick - last_tick) : 0u;
        last_tick = e->tick;
        pos = smf_wr_vlq(dst, pos, cap, delta);
        if ((e->status & 0xF0u) == 0xC0u) {
            if (pos + 2u <= cap) {
                dst[pos++] = e->status;
                dst[pos++] = e->d1;
            } else {
                pos += 2u;
            }
        } else {
            if (pos + 3u <= cap) {
                dst[pos++] = e->status;
                dst[pos++] = e->d1;
                dst[pos++] = e->d2;
            } else {
                pos += 3u;
            }
        }
    }

    /* End of Track FF 2F 00 */
    pos = smf_wr_vlq(dst, pos, cap, 0u);
    if (pos + 3u <= cap) {
        dst[pos++] = 0xFFu; dst[pos++] = 0x2Fu; dst[pos++] = 0x00u;
    } else {
        return 0u;
    }
    if (pos > cap) return 0u;
    smf_wr_be32(dst + len_off, pos - data_start);
    return pos;
}

static uint32_t ul_smf_export(uint8_t *dst, uint32_t cap, const ul_smf_export_opts_t *in_opts, ul_smf_export_info_t *out_info)
{
    ul_smf_export_opts_t opts;
    uint16_t ppqn, max_steps = 0u;
    uint32_t bpm, us_per_qn, pos = 0u, ti;
    int use_song;
    uint32_t mtrk_n = 0u;

    if (!dst || cap < 32u) return 0u;
    if (in_opts) opts = *in_opts;
    else ul_smf_export_defaults(&opts);

    ppqn = opts.ppqn ? opts.ppqn : UL_SMF_PPQN_DEFAULT;
    bpm = (uint32_t)clamp(song.g[G_BPM], 40, 240);
    us_per_qn = 60000000u / bpm;
    use_song = (opts.scope == 1u && chain_config.count > 0u);

    /* Reserve 14-byte MThd header */
    pos = 14u;

    if (opts.format == 0u) {
        /* SMF Type 0: single MTrk combining meta + Program Changes + all 4 tracks */
        uint32_t ev_cnt = 0u;
        for (ti = 0u; ti < NTRK; ti++) {
            const track_t *t = &trk[ti];
            uint8_t is_d = (uint8_t)drum_track(t);
            uint8_t ch = is_d ? 9u : (uint8_t)ti;
            uint8_t gm = ul_smf_engine_to_gm(t->eng_req, t->preset);
            ul_smf_push_out_ev(&ev_cnt, 0u, (uint8_t)(0xC0u | ch), gm, 0u, 0u);
        }
        if (use_song) {
            uint32_t row, cur_tick = 0u;
            for (row = 0u; row < chain_config.count && row < CHAIN_ROWS; row++) {
                const chain_row_t *r = &chain_config.row[row];
                uint32_t clk = chain_clock(r);
                uint32_t clk_slot = r->slot[clk];
                uint32_t clk_len = CHAIN_SIL_LEN, clk_div = CHAIN_SIL_DIV;
                int32_t  clk_sw = 0;
                uint32_t sec_ticks = 0u, k;
                if (clk_slot < PROJ_SLOTS && proj_import(&proj_scratch, &proj_slot[clk_slot], (int)proj_store_bytes(&proj_slot[clk_slot]))) {
                    clk_len = (uint32_t)clamp(proj_scratch.t[clk].p[P_SLEN], 1, NSTEP);
                    clk_div = (uint32_t)proj_scratch.t[clk].p[P_SDIV];
                    clk_sw  = clamp(proj_scratch.t[clk].p[P_SSWING] + song.g[G_SWING], 0, SWING_MAX);
                } else if (clk_slot < PROJ_SLOTS && chain.source[clk_slot].timing[clk][0] > 0) {
                    clk_len = (uint32_t)clamp(chain.source[clk_slot].timing[clk][0], 1, NSTEP);
                    clk_div = (uint32_t)chain.source[clk_slot].timing[clk][1];
                    clk_sw  = clamp(chain.source[clk_slot].timing[clk][2] + song.g[G_SWING], 0, SWING_MAX);
                }
                {
                    uint32_t bt = ul_smf_step_ticks(ppqn, clk_div);
                    for (k = 0u; k < clk_len; k++)
                        sec_ticks += opts.include_swing_nudge ? ul_smf_swung_ticks(bt, clk_sw, k) : bt;
                    sec_ticks *= (r->repeat ? r->repeat : 1u);
                }
                for (ti = 0u; ti < NTRK; ti++) {
                    uint32_t sl = r->slot[ti];
                    const step_t *st_ptr = 0;
                    uint32_t slen = CHAIN_SIL_LEN, sdiv = CHAIN_SIL_DIV;
                    int32_t ssw = 0, sgt = 64;
                    uint8_t sqnt = 1u;
                    if (sl >= PROJ_SLOTS) continue;
                    if (proj_import(&proj_scratch, &proj_slot[sl], (int)proj_store_bytes(&proj_slot[sl]))) {
                        st_ptr = proj_scratch.t[ti].step;
                        slen = (uint32_t)clamp(proj_scratch.t[ti].p[P_SLEN], 1, NSTEP);
                        sdiv = (uint32_t)proj_scratch.t[ti].p[P_SDIV];
                        ssw  = clamp(proj_scratch.t[ti].p[P_SSWING] + song.g[G_SWING], 0, SWING_MAX);
                        sgt  = clamp(proj_scratch.t[ti].p[P_SGATE], 1, 127);
                        sqnt = proj_scratch.t[ti].p[P_SQNT] != 0;
                    } else {
                        st_ptr = chain.source[sl].step[ti];
                        slen = (uint32_t)clamp(chain.source[sl].timing[ti][0], 1, NSTEP);
                        sdiv = (uint32_t)chain.source[sl].timing[ti][1];
                        ssw  = clamp(chain.source[sl].timing[ti][2] + song.g[G_SWING], 0, SWING_MAX);
                        sgt  = clamp(chain.source[sl].timing[ti][3], 1, 127);
                        sqnt = chain.source[sl].qnt[ti] != 0;
                    }
                    ul_smf_emit_step_span(ti, st_ptr, slen, sdiv, ssw, sgt, sqnt, (uint8_t)drum_track(&trk[ti]),
                                          cur_tick, cur_tick + sec_ticks, ppqn, &opts, &ev_cnt, &max_steps);
                }
                cur_tick += sec_ticks;
                max_steps = (uint16_t)(cur_tick / (ppqn / 4u ? ppqn / 4u : 1u));
            }
        } else {
            for (ti = 0u; ti < NTRK; ti++) {
                const track_t *t = &trk[ti];
                ul_smf_emit_step_span(ti, t->step, (uint32_t)clamp(t->p[P_SLEN], 1, NSTEP),
                                      (uint32_t)t->p[P_SDIV], track_swing(t), t->p[P_SGATE],
                                      t->p[P_SQNT] != 0, (uint8_t)drum_track(t),
                                      0u, 0xFFFFFFFFu, ppqn, &opts, &ev_cnt, &max_steps);
            }
        }
        ul_smf_sort_out_evs(ev_cnt);
        pos = ul_smf_write_mtrk(dst, pos, cap, proj_name[0] ? proj_name : "Felucca Unleashed",
                                1, us_per_qn, 4u, 2u, ev_cnt);
        if (!pos) return 0u;
        mtrk_n = 1u;
    } else {
        /* SMF Type 1: Track 0 Meta/Tempo + Tracks 1..4 (T1..T4) */
        pos = ul_smf_write_mtrk(dst, pos, cap, proj_name[0] ? proj_name : "Felucca Unleashed",
                                1, us_per_qn, 4u, 2u, 0u);
        if (!pos) return 0u;
        mtrk_n = 1u;

        for (ti = 0u; ti < NTRK; ti++) {
            const track_t *t = &trk[ti];
            uint32_t ev_cnt = 0u;
            uint8_t is_d = (uint8_t)drum_track(t);
            uint8_t ch = is_d ? 9u : (uint8_t)ti;
            uint8_t gm = ul_smf_engine_to_gm(t->eng_req, t->preset);
            char tname[24];
            uint16_t trk_steps = 0u;

            if (use_song) {
                uint32_t row, cur_tick = 0u;
                for (row = 0u; row < chain_config.count && row < CHAIN_ROWS; row++) {
                    const chain_row_t *r = &chain_config.row[row];
                    uint32_t clk = chain_clock(r);
                    uint32_t clk_slot = r->slot[clk];
                    uint32_t clk_len = CHAIN_SIL_LEN, clk_div = CHAIN_SIL_DIV;
                    int32_t  clk_sw = 0;
                    uint32_t sec_ticks = 0u, k;
                    if (clk_slot < PROJ_SLOTS && proj_import(&proj_scratch, &proj_slot[clk_slot], (int)proj_store_bytes(&proj_slot[clk_slot]))) {
                        clk_len = (uint32_t)clamp(proj_scratch.t[clk].p[P_SLEN], 1, NSTEP);
                        clk_div = (uint32_t)proj_scratch.t[clk].p[P_SDIV];
                        clk_sw  = clamp(proj_scratch.t[clk].p[P_SSWING] + song.g[G_SWING], 0, SWING_MAX);
                    } else if (clk_slot < PROJ_SLOTS && chain.source[clk_slot].timing[clk][0] > 0) {
                        clk_len = (uint32_t)clamp(chain.source[clk_slot].timing[clk][0], 1, NSTEP);
                        clk_div = (uint32_t)chain.source[clk_slot].timing[clk][1];
                        clk_sw  = clamp(chain.source[clk_slot].timing[clk][2] + song.g[G_SWING], 0, SWING_MAX);
                    }
                    {
                        uint32_t bt = ul_smf_step_ticks(ppqn, clk_div);
                        for (k = 0u; k < clk_len; k++)
                            sec_ticks += opts.include_swing_nudge ? ul_smf_swung_ticks(bt, clk_sw, k) : bt;
                        sec_ticks *= (r->repeat ? r->repeat : 1u);
                    }
                    uint32_t sl = r->slot[ti];
                    if (sl < PROJ_SLOTS) {
                        const step_t *st_ptr = 0;
                        uint32_t slen = CHAIN_SIL_LEN, sdiv = CHAIN_SIL_DIV;
                        int32_t ssw = 0, sgt = 64;
                        uint8_t sqnt = 1u;
                        if (proj_import(&proj_scratch, &proj_slot[sl], (int)proj_store_bytes(&proj_slot[sl]))) {
                            st_ptr = proj_scratch.t[ti].step;
                            slen = (uint32_t)clamp(proj_scratch.t[ti].p[P_SLEN], 1, NSTEP);
                            sdiv = (uint32_t)proj_scratch.t[ti].p[P_SDIV];
                            ssw  = clamp(proj_scratch.t[ti].p[P_SSWING] + song.g[G_SWING], 0, SWING_MAX);
                            sgt  = clamp(proj_scratch.t[ti].p[P_SGATE], 1, 127);
                            sqnt = proj_scratch.t[ti].p[P_SQNT] != 0;
                        } else {
                            st_ptr = chain.source[sl].step[ti];
                            slen = (uint32_t)clamp(chain.source[sl].timing[ti][0], 1, NSTEP);
                            sdiv = (uint32_t)chain.source[sl].timing[ti][1];
                            ssw  = clamp(chain.source[sl].timing[ti][2] + song.g[G_SWING], 0, SWING_MAX);
                            sgt  = clamp(chain.source[sl].timing[ti][3], 1, 127);
                            sqnt = chain.source[sl].qnt[ti] != 0;
                        }
                        ul_smf_emit_step_span(ti, st_ptr, slen, sdiv, ssw, sgt, sqnt, is_d,
                                              cur_tick, cur_tick + sec_ticks, ppqn, &opts, &ev_cnt, &trk_steps);
                    }
                    cur_tick += sec_ticks;
                    uint16_t tot_s = (uint16_t)(cur_tick / (ppqn / 4u ? ppqn / 4u : 1u));
                    if (tot_s > trk_steps) trk_steps = tot_s;
                }
            } else {
                ul_smf_emit_step_span(ti, t->step, (uint32_t)clamp(t->p[P_SLEN], 1, NSTEP),
                                      (uint32_t)t->p[P_SDIV], track_swing(t), t->p[P_SGATE],
                                      t->p[P_SQNT] != 0, is_d,
                                      0u, 0xFFFFFFFFu, ppqn, &opts, &ev_cnt, &trk_steps);
            }

            if (trk_steps > max_steps) max_steps = trk_steps;
            ul_smf_sort_out_evs(ev_cnt);
            /* Prepend Program Change at tick 0 */
            if (ev_cnt < UL_SMF_MAX_OUT_EV) {
                uint32_t k;
                for (k = ev_cnt; k > 0u; k--)
                    ul_smf_out_evs[k] = ul_smf_out_evs[k - 1u];
                ul_smf_out_evs[0].tick = 0u;
                ul_smf_out_evs[0].status = (uint8_t)(0xC0u | ch);
                ul_smf_out_evs[0].d1 = (uint8_t)(gm & 0x7Fu);
                ul_smf_out_evs[0].d2 = 0u;
                ul_smf_out_evs[0].sort_ord = 0u;
                ev_cnt++;
            }
            tname[0] = 'T';
            tname[1] = (char)('1' + ti);
            tname[2] = ' ';
            str_cpy(tname + 3u, ENGINES[eng_idx(t->eng_req)]->name, sizeof tname - 3u);
            pos = ul_smf_write_mtrk(dst, pos, cap, tname, 0, us_per_qn, 4u, 2u, ev_cnt);
            if (!pos) return 0u;
            mtrk_n++;
        }
    }

    /* Finalize 14-byte MThd header */
    dst[0] = 'M'; dst[1] = 'T'; dst[2] = 'h'; dst[3] = 'd';
    smf_wr_be32(dst + 4u, 6u);
    smf_wr_be16(dst + 8u, opts.format == 0u ? 0u : 1u);
    smf_wr_be16(dst + 10u, (uint16_t)mtrk_n);
    smf_wr_be16(dst + 12u, ppqn);

    if (out_info) {
        out_info->bytes = pos;
        out_info->crc32 = smf_crc32(dst, pos);
        out_info->mtrk_count = (uint16_t)mtrk_n;
        out_info->total_steps = max_steps;
        out_info->bars = (uint16_t)((max_steps + 15u) / 16u);
        out_info->bpm = (uint16_t)bpm;
    }
    return pos;
}

#endif /* UNLEASHED_UL_MIDI_FILE_C */
