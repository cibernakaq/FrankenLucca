/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 * Synth drum kits, KAWA extras (after Guizmoh/Kawa-Tracker-Fm1, GPL-3.0),
 * PLAITS drums (after Emilie Gillet / DEADACTIVE Hortator, MIT / GPL-3.0),
 * and X0X TR-909 / TR-808 engines (Charles Vestal / 9W9 / ER-99 / 8W8 / sc808,
 * GPL-3.0 / MIT), ported from Optimist. */
#ifndef UNLEASHED_DRUM_UL_H
#define UNLEASHED_DRUM_UL_H

#include "unleashed_dsp.h"

#define FELUCCA_DS_KAWA 1
#define FELUCCA_DS_PLAITS 1
#define FELUCCA_DRUM_X909 1
#define FELUCCA_DRUM_X808 1
#define FELUCCA_X909_CYM 1
#define FELUCCA_X909_HAT 1
#define FELUCCA_X909_CARD 0
#define FELUCCA_X0X_TANH 1
#define FELUCCA_FX_ARENA 0

#include "drum_synth.c"
volatile uint32_t fm1_aloop;
#define sd_reset d8_sd_reset
#include "x0x_drums.c"
#undef sd_reset
#undef SR
#undef CHUNK
#include "drum_afroperu.c"

/* Kit offsets relative to DK_UL0 (eng_drum.c) */
#define DUL_NSYNTH   32u                                 /* 0..31: DS_KITS[0..31] */
#define DUL_KAWA     32u                                 /* 32: DS_XKITS[0] */
#define DUL_PLAITS   33u                                 /* 33: DS_XKITS[1] */
#define DUL_X909     34u                                 /* 34: X0X TR-909 */
#define DUL_X808     35u                                 /* 35: X0X TR-808 */
#define DUL_XSTYLE0  36u                                 /* 36..43: X0X style kits */
#define DUL_NXSTYLE  8u
#define DUL_AFROPERU (DUL_XSTYLE0 + DUL_NXSTYLE)         /* 44: AFRO-PERU physical acoustic kit */
#define DUL_NKITS    (DUL_AFROPERU + 1u)                 /* 45 kits */

#define DUL_XN_NONE 0xFFu
#define DUL_XN(snd, var) ((uint8_t)((snd) | ((var) << 5)))

/* GM notes 35..81 -> X0X 909 sound (DR_*) + variant (0..7), from Optimist drum_x0x.c */
static const uint8_t DUL_X9_NOTE[47] = {
    /* 35 */ DUL_XN(0, 1), DUL_XN(0, 0), DUL_XN(5, 0), DUL_XN(1, 0), DUL_XN(6, 0),
    /* 40 */ DUL_XN(1, 3), DUL_XN(2, 4), DUL_XN(7, 0), DUL_XN(2, 0), DUL_XN(7, 2),
    /* 45 */ DUL_XN(3, 4), DUL_XN(8, 0), DUL_XN(3, 0), DUL_XN(4, 0), DUL_XN(9, 0),
    /* 50 */ DUL_XN(4, 5), DUL_XN(10, 0), DUL_XN(9, 4), DUL_XN(10, 7), DUL_XN_NONE,
    /* 55 */ DUL_XN(9, 6), DUL_XN_NONE, DUL_XN(9, 5), DUL_XN_NONE, DUL_XN(10, 4),
    /* 60 */ DUL_XN_NONE, DUL_XN_NONE, DUL_XN_NONE, DUL_XN_NONE, DUL_XN_NONE,
    /* 65 */ DUL_XN_NONE, DUL_XN_NONE, DUL_XN_NONE, DUL_XN_NONE, DUL_XN_NONE,
    /* 70 */ DUL_XN_NONE, DUL_XN_NONE, DUL_XN_NONE, DUL_XN_NONE, DUL_XN_NONE,
    /* 75 */ DUL_XN_NONE, DUL_XN_NONE, DUL_XN_NONE, DUL_XN_NONE, DUL_XN_NONE,
    /* 80 */ DUL_XN_NONE, DUL_XN_NONE,
};

/* GM notes 35..81 -> X0X 808 sound (D8S_*) + variant (0..7), from Optimist drum_x0x.c */
static const uint8_t DUL_X8_NOTE[47] = {
    /* 35 */ DUL_XN(0, 1), DUL_XN(0, 0), DUL_XN(8, 0), DUL_XN(1, 0), DUL_XN(11, 0),
    /* 40 */ DUL_XN(1, 3), DUL_XN(2, 4), DUL_XN(13, 0), DUL_XN(2, 0), DUL_XN(13, 2),
    /* 45 */ DUL_XN(3, 4), DUL_XN(14, 0), DUL_XN(3, 0), DUL_XN(4, 0), DUL_XN(15, 0),
    /* 50 */ DUL_XN(4, 5), DUL_XN(15, 7), DUL_XN(15, 6), DUL_XN(15, 7), DUL_XN(10, 0),
    /* 55 */ DUL_XN(15, 6), DUL_XN(12, 0), DUL_XN(15, 0), DUL_XN_NONE, DUL_XN(15, 7),
    /* 60 */ DUL_XN(7, 5), DUL_XN(7, 0), DUL_XN(6, 6), DUL_XN(6, 0), DUL_XN(5, 0),
    /* 65 */ DUL_XN_NONE, DUL_XN_NONE, DUL_XN(12, 0), DUL_XN_NONE, DUL_XN(10, 0),
    /* 70 */ DUL_XN(10, 0), DUL_XN_NONE, DUL_XN_NONE, DUL_XN_NONE, DUL_XN_NONE,
    /* 75 */ DUL_XN(9, 0), DUL_XN_NONE, DUL_XN_NONE, DUL_XN_NONE, DUL_XN_NONE,
    /* 80 */ DUL_XN_NONE, DUL_XN_NONE,
};

/* X0X offset indices (same order as Optimist DE_*) */
enum { DUL_O_TUNE, DUL_O_DECAY, DUL_O_SNAP, DUL_O_CLICK, DUL_O_BEND, DUL_O_CUT, DUL_O_DRIVE, DUL_O_LEVEL };

static const int8_t DUL_X9_VAR[8][8] = {
    {0}, {6, 12, 0, -10}, {0, -24}, {3, -10, 20}, {-3}, {3}, {0, -30}, {5, -15},
};
static const int8_t DUL_X8_VAR[8][8] = {
    {0}, {-2, 30, 0, -10}, {0, -24}, {3, -10, 16, 0, 0, 10}, {-12}, {12}, {0, -30}, {2, -20},
};

/* Optimist X0X style kits: {style 0..7, inst 0..15, offset idx, delta} */
static const int8_t DUL_XSTYLE[][4] = {
    /* 0 X9 TECH */
    {0, 0, DUL_O_DECAY, -12}, {0, 0, DUL_O_DRIVE, 24}, {0, 0, DUL_O_CLICK, 12},
    {0, 2, DUL_O_DRIVE, 14},  {0, 3, DUL_O_DRIVE, 12}, {0, 4, DUL_O_DECAY, -12},
    {0, 5, DUL_O_DECAY, -10}, {0, 6, DUL_O_DECAY, -10}, {0, 9, DUL_O_DRIVE, 16}, {0, 10, DUL_O_DRIVE, 16},
    /* 1 X9 HOUSE */
    {1, 0, DUL_O_DECAY, 8},   {1, 0, DUL_O_CLICK, -6}, {1, 0, DUL_O_DRIVE, -8},
    {1, 2, DUL_O_SNAP, 12},   {1, 3, DUL_O_DECAY, 10}, {1, 4, DUL_O_DECAY, 8},
    {1, 5, DUL_O_DECAY, 12},  {1, 11, DUL_O_DECAY, 8}, {1, 12, DUL_O_DECAY, 8},
    /* 2 X9 UKG */
    {2, 0, DUL_O_DECAY, -8},  {2, 0, DUL_O_TUNE, 3},   {2, 2, DUL_O_TUNE, 2},
    {2, 2, DUL_O_SNAP, 16},   {2, 2, DUL_O_DECAY, -12}, {2, 3, DUL_O_DECAY, -10},
    {2, 4, DUL_O_DECAY, -20}, {2, 5, DUL_O_DECAY, -16}, {2, 6, DUL_O_DECAY, -16}, {2, 7, DUL_O_TUNE, 3},
    /* 3 X9 ACID */
    {3, 0, DUL_O_DRIVE, 32},  {3, 0, DUL_O_DECAY, -4}, {3, 2, DUL_O_DRIVE, 24},
    {3, 3, DUL_O_DRIVE, 24},  {3, 4, DUL_O_DRIVE, 20}, {3, 4, DUL_O_DECAY, -6},
    {3, 5, DUL_O_DRIVE, 20},  {3, 7, DUL_O_DRIVE, 20}, {3, 9, DUL_O_DRIVE, 24}, {3, 10, DUL_O_DRIVE, 24},
    /* 4 X8 TRAP */
    {4, 0, DUL_O_DECAY, 30},  {4, 0, DUL_O_TUNE, -2},  {4, 0, DUL_O_CUT, -10},
    {4, 1, DUL_O_DECAY, 34},  {4, 2, DUL_O_SNAP, 12},  {4, 2, DUL_O_TUNE, 2},
    {4, 4, DUL_O_DECAY, -20}, {4, 5, DUL_O_DECAY, -12}, {4, 6, DUL_O_DECAY, -16},
    /* 5 X8 BOOM */
    {5, 0, DUL_O_DECAY, 40},  {5, 0, DUL_O_DRIVE, 16}, {5, 0, DUL_O_TUNE, -3},
    {5, 1, DUL_O_DECAY, 40},  {5, 1, DUL_O_DRIVE, 16}, {5, 2, DUL_O_DECAY, 10},
    {5, 4, DUL_O_DECAY, -8},  {5, 5, DUL_O_DECAY, -6},
    /* 6 X8 ELEC */
    {6, 0, DUL_O_DECAY, -12}, {6, 0, DUL_O_CLICK, 24}, {6, 0, DUL_O_DRIVE, 10},
    {6, 2, DUL_O_SNAP, 20},   {6, 2, DUL_O_TUNE, 2},   {6, 4, DUL_O_DECAY, -10},
    {6, 9, DUL_O_DECAY, -12}, {6, 10, DUL_O_DECAY, -12},
    /* 7 X8 MIAMI */
    {7, 0, DUL_O_DECAY, 26},  {7, 0, DUL_O_TUNE, -4},  {7, 0, DUL_O_CUT, -12},
    {7, 1, DUL_O_DECAY, 44},  {7, 1, DUL_O_TUNE, -4},  {7, 3, DUL_O_TUNE, 2},
    {7, 4, DUL_O_DECAY, -12}, {7, 5, DUL_O_DECAY, -12}, {7, 6, DUL_O_DECAY, -12},
};

static uint32_t dul_gm_inst(uint32_t note)
{
    switch (note) {
    case 36: return 0;   /* KICK */
    case 35: return 1;   /* KICK 2 */
    case 38: return 2;   /* SNARE */
    case 39: return 3;   /* CLAP */
    case 42: return 4;   /* CHH */
    case 46: return 5;   /* OHH */
    case 44: return 6;   /* PEDAL HAT */
    case 37: return 7;   /* RIM */
    case 40: return 8;   /* SNARE 2 */
    case 41: case 43: case 45: return 9;   /* LTOM */
    case 47: case 48: case 50: return 10;  /* HTOM */
    case 49: case 52: case 55: case 57: return 11; /* CRASH */
    case 51: case 53: case 59: return 12;  /* RIDE */
    case 54: case 69: case 70: return 13;  /* SHAKER */
    case 60: case 61: case 62: case 63: case 64: return 14; /* CONGA */
    case 56: case 67: case 68: return 15;  /* COWBELL */
    default: return 16;
    }
}

typedef struct {
    dsv_t dsv;
    drum_afro_lane_t afro;
    uint8_t mode;    /* 0 = stock Felucca, 1 = synth/KAWA/PLAITS, 2 = X0X, 3 = AFRO-PERU */
    uint8_t xch;     /* X0X channel 0..23 when mode == 2 */
    uint8_t alive;   /* nonzero while ringing */
    uint8_t pad;
} drum_ul_lane_t;

static uint32_t dul_x0x_blk_seen;
static uint32_t dul_x0x_mask;
static uint32_t dul_x0x_done;

static void dul_x0x_ensure_block(uint32_t n)
{
    if (dul_x0x_blk_seen != ul_blk_id) {
        dul_x0x_blk_seen = ul_blk_id;
        dul_x0x_mask = x0x_block(n);
        dul_x0x_done = 0;
    }
}

static void drum_ul_choke(drum_ul_lane_t *u)
{
    if (u->mode == 1 && u->alive) {
        u->dsv.amp_to = 0;
        u->dsv.nz_to = 0;
        u->dsv.hold = 0;
        u->dsv.nhold = 0;
        u->dsv.bursts = 4;
#if FELUCCA_DS_KAWA
        u->dsv.hits = 0;
#endif
    }
}

/* Trigger an Unleashed kit (uk = kit - DK_UL0, 0..DUL_NKITS-1) on lane state u */
static void drum_ul_note_on(drum_ul_lane_t *u, uint32_t uk, uint32_t lane, uint32_t note, uint32_t vel,
                            const int16_t *p, int32_t lane_tune_st, int32_t lane_dec)
{
    if (uk == DUL_AFROPERU) {
        drum_afro_note_on(&u->afro, lane, note, vel, p, lane_tune_st, lane_dec);
        u->mode = 3;
        u->alive = 1;
        return;
    }
    int32_t tune_semi = ((int32_t)p[P_E1] - 64) * 12 / 64 + lane_tune_st;
    int32_t tone_d = ((int32_t)p[P_E2] - 64) / 2;
    int32_t dec_d = ((int32_t)p[P_E3] - 64) / 2 + (lane_dec / 2);
    int32_t snap_d = ((int32_t)p[P_E4] - 64) / 2;
    int is_x0x = uk >= DUL_X909;
    int is_909 = (uk == DUL_X909) || (uk >= DUL_XSTYLE0 && uk < DUL_XSTYLE0 + 4u);

    if (is_x0x && note >= 35u && note <= 81u) {
        uint32_t code = is_909 ? DUL_X9_NOTE[note - 35u] : DUL_X8_NOTE[note - 35u];
        if (code != DUL_XN_NONE) {
            const int8_t *var = (is_909 ? DUL_X9_VAR : DUL_X8_VAR)[code >> 5];
            int8_t ofs[8];
            uint32_t i, ch, snd = is_909 ? (code & 31u) : (16u + (code & 15u));
            int32_t o[8];
            for (i = 0; i < 8u; i++)
                o[i] = var[i];
            if (uk >= DUL_XSTYLE0) {
                uint32_t st = uk - DUL_XSTYLE0, inst = dul_gm_inst(note);
                for (i = 0; i < sizeof(DUL_XSTYLE) / sizeof(DUL_XSTYLE[0]); i++)
                    if ((uint32_t)DUL_XSTYLE[i][0] == st && (uint32_t)DUL_XSTYLE[i][1] == inst)
                        o[(uint32_t)DUL_XSTYLE[i][2]] += DUL_XSTYLE[i][3];
            }
            o[DUL_O_TUNE] += tune_semi;
            o[DUL_O_DECAY] += dec_d;
            o[DUL_O_SNAP] += snap_d;
            o[DUL_O_CLICK] += snap_d;
            o[DUL_O_CUT] += tone_d;
            for (i = 0; i < 8u; i++)
                ofs[i] = (int8_t)clamp(o[i], -64, 64);
            ch = x0x_hit(snd, vel, ofs, 0);
            if (ch < X0X_NCH) {
                u->mode = 2;
                u->xch = (uint8_t)ch;
                u->alive = 1;
                return;
            }
        }
    }

    /* Synth kits (0..31), KAWA (32), PLAITS (33), or X0X stand-in (synth 909 / 808) */
    {
        const dkit_t *dk;
        int32_t semi = 0;
        uint32_t slane;
        dsnd_t d;
        if (uk < DUL_NSYNTH)
            dk = &DS_KITS[uk];
        else if (uk == DUL_KAWA)
            dk = &DS_XKITS[0];
        else if (uk == DUL_PLAITS)
            dk = &DS_XKITS[1];
        else
            dk = is_909 ? &DS_KITS[1] : &DS_KITS[0];

        slane = ds_lane(note, &semi);
        ds_unpack(&d, DS_SND(dk, slane));
        d.decay = (uint8_t)clamp((int32_t)d.decay + dec_d, 0, 127);
        d.ndec = (uint8_t)clamp((int32_t)d.ndec + dec_d, 0, 127);
        d.fcut = (uint8_t)clamp((int32_t)d.fcut + tone_d, 0, 127);
        if (d.click)
            d.click = (uint8_t)clamp((int32_t)d.click + snap_d, 0, 127);
        if (d.nlev)
            d.nlev = (uint8_t)clamp((int32_t)d.nlev + snap_d, 0, 127);
        ds_on_snd(&u->dsv, &d, dk->crush, semi + tune_semi, note, vel);
        u->mode = 1;
        u->alive = 1;
    }
}

static void drum_ul_render(drum_ul_lane_t *u, int32_t *y, uint32_t n)
{
    if (u->mode == 1) {
        if (!u->alive) {
            if (u->mode == 3) {
        if (!u->alive) {
            memset(y, 0, n * sizeof(int32_t));
            return;
        }
        u->alive = (uint8_t)(drum_afro_render(&u->afro, y, n) != 0);
        return;
    }
    memset(y, 0, n * sizeof(int32_t));
            return;
        }
        u->alive = (uint8_t)(ds_render(&u->dsv, y, n) != 0);
        return;
    }
    if (u->mode == 2) {
        dul_x0x_ensure_block(n);
        if ((dul_x0x_mask >> u->xch) & 1u) {
            if (!((dul_x0x_done >> u->xch) & 1u)) {
                x0x_render(u->xch, y, n, 32767, 0);
                dul_x0x_done |= 1u << u->xch;
            } else {
                if (u->mode == 3) {
        if (!u->alive) {
            memset(y, 0, n * sizeof(int32_t));
            return;
        }
        u->alive = (uint8_t)(drum_afro_render(&u->afro, y, n) != 0);
        return;
    }
    memset(y, 0, n * sizeof(int32_t));
            }
            u->alive = 1;
        } else {
            u->alive = 0;
            if (u->mode == 3) {
        if (!u->alive) {
            memset(y, 0, n * sizeof(int32_t));
            return;
        }
        u->alive = (uint8_t)(drum_afro_render(&u->afro, y, n) != 0);
        return;
    }
    memset(y, 0, n * sizeof(int32_t));
        }
        return;
    }
    if (u->mode == 3) {
        if (!u->alive) {
            memset(y, 0, n * sizeof(int32_t));
            return;
        }
        u->alive = (uint8_t)(drum_afro_render(&u->afro, y, n) != 0);
        return;
    }
    memset(y, 0, n * sizeof(int32_t));
}

#endif /* UNLEASHED_DRUM_UL_H */
