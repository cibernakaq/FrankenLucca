/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors, monch1962 (mvave-fm1-mpe), andrixb (OPQuencer)
 * Lote 01 (v0.18 / Wave 3 Carril 3A) State & Data Model:
 *   - Unified 40-Slot Per-Track Super-Matrix (curves, polarity, ctrl scaling, bypass, VCA self-mod)
 *   - Per-Voice MPE (ROUTE_MPE=6) + Polyphonic Aftertouch (0xA0) + CC74 Slide in .pool
 *   - OPQuencer Chance Pitch (CV-P, CV-R quantized to track scale) + per-track TX MIDI OUT channel */
#ifndef UNLEASHED_UL_SMAT_STATE_H
#define UNLEASHED_UL_SMAT_STATE_H

#define UL_SMAT_SLOTS 40u
#define SM_FLG_BYPASS 0x01u

enum {
    SM_CRV_LIN = 0,
    SM_CRV_EXP,
    SM_CRV_LOG,
    SM_CRV_SCURVE,
    SM_CRV_STEP,
    SM_CRV_N
};

enum {
    SM_POL_BI = 0,
    SM_POL_UNI,
    SM_POL_ABS,
    SM_POL_GATE,
    SM_POL_N
};

/* Unified Sources (0..SM_SRC_N-1) */
enum {
    SM_SRC_OFF = 0,
    SM_SRC_LFO, SM_SRC_ENV, SM_SRC_VEL, SM_SRC_KEY, SM_SRC_RAND,
    SM_SRC_MODW, SM_SRC_AT, SM_SRC_EXPR, SM_SRC_SH, SM_SRC_SLEW,
    SM_SRC_LFO2, SM_SRC_SH2, SM_SRC_SLEW2, SM_SRC_CYC, SM_SRC_ENV2,
    SM_SRC_POLY_AT, SM_SRC_SLIDE,
    SM_SRC_DRIFT, SM_SRC_TIDE1, SM_SRC_TIDE2, SM_SRC_TIDE3,
    SM_SRC_SWARM1, SM_SRC_SWARM2, SM_SRC_SWARM3, SM_SRC_SWARM4,
    SM_SRC_SWARM5, SM_SRC_SWARM6, SM_SRC_SWARM7, SM_SRC_SWARM8,
    SM_SRC_EOC, SM_SRC_ENERGY, SM_SRC_BUSA, SM_SRC_BUSB,
    SM_SRC_MAC1, SM_SRC_MAC2, SM_SRC_MAC3, SM_SRC_MAC4, SM_SRC_MAC5,
    SM_SRC_GATE, SM_SRC_NOTE, SM_SRC_CV,
    /* Lote 03: Loopable 8-Point MSEG + 4 Mod Lanes */
    SM_SRC_MSEG, SM_SRC_ML1, SM_SRC_ML2, SM_SRC_ML3, SM_SRC_ML4,
    /* Lote 05: XYZ Touch Pad Axes */
    SM_SRC_PADX, SM_SRC_PADY, SM_SRC_PADZ,
    /* Lote 11 (Surge XT): Audio Envelope Follower & Per-Note Alternating Polarity */
    SM_SRC_ENVF, SM_SRC_ALT,
    /* Lote L4 & L5: Per-Voice Offset & 64-Step LFO */
    SM_SRC_VMOD, SM_SRC_SLFO,
    /* Lote L6: Macros 6..8 (SPACE, DRIVE, PITCH) */
    SM_SRC_MAC6, SM_SRC_MAC7, SM_SRC_MAC8,
    /* Lote 17 (ModPro): Komplex Morph LFO 3/4 & Flavour Macro */
    SM_SRC_KMPX1, SM_SRC_KMPX2, SM_SRC_FLAV,
    /* Wave 3A (v1.00): Serum 2 Path 2D & Lorenz/Rossler Chaos LFO */
    SM_SRC_PATHX, SM_SRC_PATHY, SM_SRC_CHAOS,
    SM_SRC_N
};
_Static_assert(SM_SRC_N <= 127u, "SM_SRC_N fits in 7-bit SysEx");

/* Unified Destinations (0..SM_DST_N-1) */
enum {
    SM_DST_OFF = 0,
    /* Per-voice */
    SM_DST_PITCH, SM_DST_CUT, SM_DST_SHP, SM_DST_AMP,
    /* Classic & Track Mix */
    SM_DST_PAN, SM_DST_LEVEL, SM_DST_DIST, SM_DST_CHO, SM_DST_DLY, SM_DST_REV,
    SM_DST_LFO1_RTE, SM_DST_LFO1_VIB, SM_DST_LFO1_DEP,
    SM_DST_LFO2_RTE, SM_DST_LFO2_DEP,
    /* ADSR Envelope */
    SM_DST_ATK, SM_DST_DEC, SM_DST_SUS, SM_DST_REL,
    /* Engine E1..E8 */
    SM_DST_E1, SM_DST_E2, SM_DST_E3, SM_DST_E4,
    SM_DST_E5, SM_DST_E6, SM_DST_E7, SM_DST_E8,
    /* DUELL Universal Per-Voice Chain */
    SM_DST_CUT2, SM_DST_RES2, SM_DST_BLEND2,
    SM_DST_SUB_LVL, SM_DST_SUB_HARM, SM_DST_DRIFT,
    SM_DST_CYC_RISE, SM_DST_CYC_FALL, SM_DST_MRPH,
    /* Insert 1 & Insert 2 */
    SM_DST_INS1_A, SM_DST_INS1_B, SM_DST_INS1_C, SM_DST_INS1_MIX,
    SM_DST_INS2_A, SM_DST_INS2_B, SM_DST_INS2_C, SM_DST_INS2_MIX,
    /* Note-time */
    SM_DST_VEL,
    /* Self-Modulation M1..M24 AMT (additive or VCA scaling) -- preserved ABI indices! */
    SM_DST_M1_AMT,
    SM_DST_M24_AMT = SM_DST_M1_AMT + 23u,
    /* Lote 02 Audio-Rate Filter FM, ADAA Fold, Ring Mod, Tides2 */
    SM_DST_FM_AMT, SM_DST_FOLD, SM_DST_RING, SM_DST_TIDE_SHP, SM_DST_TIDE_SMT,
    /* Lote 03 Spice & MSEG Rate */
    SM_DST_SPICE, SM_DST_MSEG_RTE,
    /* Lote 04 True Dual-Engine B */
    SM_DST_EB_MIX, SM_DST_EB_SHP, SM_DST_EB_XMOD, SM_DST_EB_COAR,
    /* Lote 05 20-Band Vocoder */
    SM_DST_VOC_MIX, SM_DST_VOC_FRM, SM_DST_VOC_REL,
    /* Lote 06 Multi-FX Insert 3 */
    SM_DST_INS3_A, SM_DST_INS3_B, SM_DST_INS3_C, SM_DST_INS3_MIX,
    /* Lote L6: Arpeggiator Entropy/Offset, Step LFO Rate, SCMP Sidechain Depth */
    SM_DST_ARP_ENT, SM_DST_ARP_OFF, SM_DST_SLFO_RTE, SM_DST_SCMP,
    /* Wave 3 (Lote 17): M25..M40 AMT + Komplex / Flavour (appended, non-breaking) */
    SM_DST_M25_AMT,
    SM_DST_M40_AMT = SM_DST_M25_AMT + (UL_SMAT_SLOTS - 25u),
    SM_DST_KMPX_MRP, SM_DST_KMPX_ENT, SM_DST_FLAV,
    /* v5.26: Continuous full-scene A<->B morphing bias */
    SM_DST_SCENE_MORPH,
    /* v5.47: WaveScan, Tube Rack, FEM 3D, Cross-Morph, Spatial Azimuth */
    SM_DST_WSCAN, SM_DST_TUBE, SM_DST_FEM, SM_DST_XMORPH, SM_DST_SPAT_AZ,
    SM_DST_N
};

typedef struct {
    uint8_t src;       /* SM_SRC_* */
    uint8_t dst;       /* SM_DST_* */
    int8_t  amt;       /* -100..+100 */
    uint8_t curve;     /* SM_CRV_LIN..STEP */
    uint8_t pol;       /* SM_POL_BI..GATE */
    uint8_t scale_vca; /* 0 = ADD (for M* AMT / offset), 1 = VCA multiply */
    uint8_t flags;     /* bit0 SM_FLG_BYPASS: 1 = slot disabled, default 0 = ACTIVE */
    uint8_t ctrl_src;  /* 0 = NONE, else SM_SRC_* scaling slot intensity */
    int8_t  ctrl_amt;  /* -100..+100 scaling factor from ctrl_src */
} ul_smod_slot_t;

typedef struct {
    uint8_t tx_ch;     /* 0 = AUTO (follow track route), 1..16 = fixed MIDI TX ch */
    uint8_t cv_prob;   /* 0..100% pitch chance probability per seq step */
    uint8_t cv_range;  /* 0..12 semitone range (quantized to track scale) */
    uint8_t rsv;
} ul_opq_trk_t;

typedef struct {
    uint8_t base_ch;    /* MPE lower-zone first member channel (0..15, default 1 => Ch 2..16) */
    uint8_t bend_semi;  /* MPE member pitch bend range in semitones (default 48, 0 => 48) */
    uint8_t mpe_trk;    /* MPE target track (0..3, default 0) */
    uint8_t cc74_filt;  /* 0 => apply member CC74 direct brightness bias (+-64c), 1 => pure matrix */
} ul_mpe_cfg_t;

/* Persistence-backed structures in .pool */
static ul_smod_slot_t ul_smat[NTRK][UL_SMAT_SLOTS] __attribute__((section(".pool")));
static ul_opq_trk_t   ul_opq[NTRK] __attribute__((section(".pool")));
static ul_mpe_cfg_t   ul_mpe_cfg __attribute__((section(".pool")));

/* Live MPE & Poly-AT parallel per-voice / per-channel buffers (outside voice_t ABI) */
#define UL_MCH_NONE 0xFFu
static uint8_t ul_v_mch[NTRK][NVOICE] __attribute__((section(".pool")));
static uint8_t ul_v_poly_at[NTRK][NVOICE] __attribute__((section(".pool")));
static uint8_t ul_v_cc74[NTRK][NVOICE] __attribute__((section(".pool")));
static int16_t ul_mpe_ch_bend[16] __attribute__((section(".pool")));
static uint8_t ul_mpe_ch_at[16] __attribute__((section(".pool")));
static uint8_t ul_mpe_ch_cc74[16] __attribute__((section(".pool")));
static uint8_t ul_mpe_ch_semi[16] __attribute__((section(".pool")));
static uint8_t ul_mpe_inited __attribute__((section(".pool")));
static uint8_t ul_mpe_cur_ch = UL_MCH_NONE;
static uint8_t ul_mpe_rel_ch = UL_MCH_NONE;

/* Per-block & per-voice runtime modulation cache in .pool */
static int16_t ul_smat_out[NTRK][UL_SMAT_SLOTS] __attribute__((section(".pool")));
static int32_t ul_smat_ldep1[NTRK] __attribute__((section(".pool")));
static int32_t ul_smat_ldep2[NTRK] __attribute__((section(".pool")));
static float   ul_smat_wscan_off[NTRK] __attribute__((section(".pool")));
static float   ul_smat_tube_off[NTRK] __attribute__((section(".pool")));
static float   ul_smat_fem_off[NTRK] __attribute__((section(".pool")));
static float   ul_smat_xmorph_off[NTRK] __attribute__((section(".pool")));
static float   ul_smat_spataz_off[NTRK] __attribute__((section(".pool")));
static uint8_t ul_smat_has[NTRK] __attribute__((section(".pool")));   /* bit0=any, bit1=voice, bit2=block, bit3=vel */
static int16_t ul_envfol_q15[NTRK] __attribute__((section(".pool")));
static uint8_t ul_alt_trk[NTRK] __attribute__((section(".pool")));
static int8_t  ul_alt_voice[NTRK][NVOICE] __attribute__((section(".pool")));

static void ul_mpe_ensure_defaults(void)
{
    uint32_t i, j;
    if (ul_mpe_inited) return;
    ul_mpe_inited = 1u;
    if (!ul_mpe_cfg.base_ch && ul_mpe_cfg.bend_semi == 0u)
        ul_mpe_cfg.base_ch = 1u;
    if (!ul_mpe_cfg.bend_semi)
        ul_mpe_cfg.bend_semi = 48u;
    for (i = 0; i < 16u; i++) {
        ul_mpe_ch_cc74[i] = 64u;
        ul_mpe_ch_semi[i] = ul_mpe_cfg.bend_semi;
    }
    for (i = 0; i < NTRK; i++) {
        ul_smat_ldep1[i] = 32767;
        ul_smat_ldep2[i] = 32767;
        for (j = 0; j < NVOICE; j++) {
            ul_v_mch[i][j] = UL_MCH_NONE;
            ul_v_cc74[i][j] = 64u;
        }
    }
}

static uint8_t ul_smat_ui_slot[NTRK] __attribute__((section(".pool")));
/* v5.24: Per-slot note-range gating (lo==0 && hi==0 => full range 0..127, 6-st semi-octave steps) */
static uint8_t ul_smat_key_lo[NTRK][UL_SMAT_SLOTS] __attribute__((section(".pool")));
static uint8_t ul_smat_key_hi[NTRK][UL_SMAT_SLOTS] __attribute__((section(".pool")));
/* v5.28: Per-slot VIA secondary depth modulator (0 = OFF / 1.0x, else SM_SRC_* scales slot depth) */
static uint8_t ul_smat_via[NTRK][UL_SMAT_SLOTS] __attribute__((section(".pool")));
static inline void ul_smat_set_key_range(uint32_t ti, uint32_t slot, uint8_t lo, uint8_t hi)
{
    if (ti < NTRK && slot < UL_SMAT_SLOTS) {
        ul_smat_key_lo[ti][slot] = lo > 127u ? 127u : lo;
        ul_smat_key_hi[ti][slot] = hi > 127u ? 127u : hi;
    }
}
static inline void ul_smat_set_via(uint32_t ti, uint32_t slot, uint8_t via_src)
{
    if (ti < NTRK && slot < UL_SMAT_SLOTS)
        ul_smat_via[ti][slot] = via_src < SM_SRC_N ? via_src : 0u;
}

#include "../lote17/ul_modpro_state.h"

/* Forward declarations */
static void    ul_smat_refresh_flags(uint32_t ti);
static int32_t ul_smat_fast_assign(uint32_t ti, uint32_t src, uint32_t dst, int32_t amt);
static int     ul_smat_toggle_active(uint32_t ti, uint32_t slot);
static void    ul_smat_block_begin(track_t *t, uint32_t ti);
static void    ul_smat_block_end(track_t *t, uint32_t ti);
static void    ul_smat_voice(const track_t *t, const voice_t *v, int32_t *pit, int32_t *cut, int32_t *shp, int32_t *gain, int32_t envq15);
static void    ul_smat_note_on(uint32_t ti, uint32_t vi);
static int32_t ul_smat_vel_off(const track_t *t, uint32_t note, uint32_t vel, int32_t rnd);
static int32_t ul_mpe_voice_bend_q8(uint32_t ti, uint32_t vi);

#endif /* UNLEASHED_UL_SMAT_STATE_H */
