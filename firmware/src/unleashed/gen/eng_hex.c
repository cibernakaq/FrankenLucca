/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2012-2026 Erica Synths (LXR-02 open-source drum DSP, see LICENSES/LXR-NOTICE.md)
 * Copyright (C) 2026 Ariel Muchnik (KARMA adaptation, hex_drums.c / lxr_dsp.c)
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * Engine #40 HEX: 8-lane GM-mapped digital drum synthesizer using the open-source
 * LXR drum voices (DRUM, SNARE, CLAP w/ repeat bursts, CYM, HAT, 9 transient samples,
 * ZDF resonant multimode filter, distortion, and sample-rate decimation).
 * Not affiliated with or endorsed by Erica Synths. */
#include "lxr_dsp.c"

enum { HM_DRUM, HM_SNARE, HM_CLAP, HM_CYM, HM_HAT, HM_COUNT };
enum { HW_SINE, HW_TRI, HW_SAW, HW_SQR, HW_NOISE, HW_P12, HW_P25, HW_P37, HW_COUNT };
enum { HF_LP, HF_HP, HF_BP, HF_UBP, HF_NOTCH, HF_PEAK, HF_LP2, HF_OFF, HF_COUNT };
enum { HC_SNAP, HC_OFFS, HC_CLK, HC_CK2, HC_TICK, HC_KICK, HC_RIM, HC_DRIP, HC_HAT, HC_CLAP, HC_KK2, HC_SNR,
       HC_TOM, HC_SP2, HC_COUNT };
#define HX_MODW 6u

typedef struct {
    uint8_t model, wave, coarse;
    int8_t fine;
    uint8_t atk, dec, slope, level;
    uint8_t pamt, pdec;
    uint8_t fmratio, fmamt;
    uint8_t click, clvl, ctone;
    uint8_t ftype, cut, res, drive;
    uint8_t aux1, aux2;
    uint8_t crush;
} hex_snd_t;

#define HEX_LANES 16u
typedef struct {
    const char *name;
    hex_snd_t s[HEX_LANES];
} hex_kit_t;

#define HS(...) {__VA_ARGS__}
static const hex_kit_t HEX_KITS[5] = {
    {"HEX BOOM", {
        HS(HM_DRUM, HW_SINE, 31, -30, 0, 34, 40, 120, 40, 32, 43, 0, HC_KICK, 70, 25, HF_LP, 110, 10, 40, 0, 10, 0),
        HS(HM_SNARE, HW_TRI, 52, -20, 0, 18, 30, 113, 22, 22, 120, 85, HC_SNR, 60, 25, HF_HP, 100, 20, 52, 0, 10, 0),
        HS(HM_CLAP, HW_SINE, 60, 0, 8, 16, 30, 127, 0, 0, 115, 127, HC_CLAP, 50, 25, HF_BP, 84, 40, 50, 3, 10, 0),
        HS(HM_HAT, HW_SQR, 82, 0, 0, 4, 30, 96, 70, 120, 91, 60, HC_HAT, 40, 30, HF_HP, 112, 10, 40, 22, 10, 0),
        HS(HM_HAT, HW_SQR, 82, 0, 0, 20, 40, 52, 70, 120, 91, 60, HC_HAT, 40, 30, HF_HP, 112, 10, 40, 22, 10, 0),
        HS(HM_DRUM, HW_SINE, 43, -20, 0, 24, 40, 78, 20, 30, 50, 0, HC_TOM, 50, 25, HF_LP, 112, 0, 40, 0, 10, 0),
        HS(HM_DRUM, HW_SINE, 50, -20, 0, 22, 40, 74, 20, 28, 57, 0, HC_TOM, 50, 30, HF_LP, 114, 0, 40, 0, 10, 0),
        HS(HM_CYM, HW_SQR, 70, 0, 0, 55, 50, 28, 60, 118, 83, 80, HC_HAT, 40, 20, HF_HP, 106, 10, 40, 22, 10, 0),
        HS(HM_CYM, HW_TRI, 82, 0, 0, 46, 50, 49, 20, 120, 89, 50, HC_TICK, 30, 30, HF_BP, 112, 20, 40, 21, 10, 0),
        HS(HM_HAT, HW_NOISE, 120, 0, 10, 8, 40, 97, 0, 0, 60, 0, HC_OFFS, 0, 25, HF_HP, 115, 10, 40, 0, 10, 0),
        HS(HM_DRUM, HW_SINE, 57, -20, 0, 16, 40, 66, 10, 20, 64, 0, HC_TICK, 50, 25, HF_LP, 116, 0, 40, 0, 10, 0),
        HS(HM_DRUM, HW_TRI, 76, 0, 0, 5, 36, 127, 10, 10, 88, 40, HC_RIM, 110, 25, HF_BP, 108, 30, 72, 0, 20, 0),
        HS(HM_DRUM, HW_SQR, 73, 0, 0, 12, 34, 81, 0, 0, 80, 50, HC_OFFS, 0, 25, HF_BP, 82, 30, 66, 9, 10, 0),
        HS(HM_DRUM, HW_SINE, 98, 0, 0, 4, 40, 52, 4, 10, 98, 0, HC_CLK, 40, 25, HF_OFF, 127, 0, 40, 0, 10, 0),
        HS(HM_DRUM, HW_SINE, 29, -40, 0, 46, 50, 84, 50, 40, 41, 20, HC_KK2, 80, 25, HF_LP, 104, 20, 50, 0, 30, 0),
        HS(HM_SNARE, HW_SINE, 55, -20, 0, 14, 30, 127, 20, 18, 127, 100, HC_CLK, 70, 25, HF_BP, 108, 20, 52, 0, 20, 0)}},
    {"HEX ACID", {
        HS(HM_DRUM, HW_SINE, 33, -40, 0, 28, 30, 124, 46, 26, 45, 10, HC_CLK, 90, 30, HF_LP, 106, 20, 60, 0, 30, 0),
        HS(HM_SNARE, HW_TRI, 55, -20, 0, 14, 30, 127, 26, 18, 124, 90, HC_CK2, 70, 30, HF_HP, 104, 30, 52, 0, 30, 0),
        HS(HM_CLAP, HW_SINE, 60, 0, 6, 14, 30, 127, 0, 0, 120, 127, HC_CLAP, 60, 30, HF_BP, 90, 50, 60, 4, 30, 0),
        HS(HM_HAT, HW_SQR, 86, 0, 0, 3, 30, 104, 80, 124, 95, 70, HC_CLK, 40, 40, HF_HP, 116, 20, 50, 22, 20, 0),
        HS(HM_HAT, HW_SQR, 86, 0, 0, 16, 40, 54, 80, 124, 95, 70, HC_CLK, 40, 40, HF_HP, 116, 20, 50, 22, 20, 0),
        HS(HM_DRUM, HW_SINE, 45, -30, 0, 20, 40, 92, 26, 24, 52, 10, HC_CLK, 60, 30, HF_LP, 110, 10, 50, 0, 20, 0),
        HS(HM_DRUM, HW_SINE, 52, -30, 0, 18, 40, 87, 26, 22, 59, 10, HC_CLK, 60, 30, HF_LP, 112, 10, 50, 0, 20, 0),
        HS(HM_CYM, HW_SQR, 74, 0, 0, 50, 50, 30, 80, 124, 87, 90, HC_HAT, 50, 30, HF_HP, 110, 20, 50, 22, 20, 0),
        HS(HM_CYM, HW_SQR, 84, 0, 0, 40, 50, 24, 30, 120, 93, 60, HC_TICK, 40, 40, HF_BP, 116, 30, 50, 21, 20, 0),
        HS(HM_HAT, HW_NOISE, 124, 0, 6, 6, 40, 101, 0, 0, 60, 0, HC_OFFS, 0, 25, HF_HP, 118, 20, 50, 0, 20, 0),
        HS(HM_DRUM, HW_SINE, 60, -30, 0, 12, 40, 85, 16, 16, 67, 10, HC_TICK, 60, 30, HF_LP, 118, 0, 50, 0, 20, 0),
        HS(HM_DRUM, HW_SQR, 78, 0, 0, 5, 36, 127, 12, 8, 90, 50, HC_RIM, 110, 30, HF_BP, 108, 40, 72, 0, 30, 0),
        HS(HM_DRUM, HW_SQR, 73, 0, 0, 12, 34, 105, 0, 0, 80, 60, HC_OFFS, 0, 25, HF_BP, 82, 30, 66, 9, 20, 0),
        HS(HM_DRUM, HW_SINE, 100, 0, 0, 3, 40, 79, 6, 8, 100, 0, HC_CLK, 50, 30, HF_OFF, 127, 0, 40, 0, 20, 0),
        HS(HM_DRUM, HW_SINE, 31, -40, 0, 40, 40, 98, 60, 30, 43, 30, HC_KICK, 90, 30, HF_LP, 100, 40, 70, 0, 50, 0),
        HS(HM_SNARE, HW_SQR, 58, -20, 0, 12, 30, 127, 26, 14, 127, 104, HC_SNR, 80, 30, HF_BP, 110, 30, 52, 0, 40, 0)}},
    {"HEX METAL", {
        HS(HM_DRUM, HW_SINE, 29, -30, 0, 36, 40, 120, 56, 28, 41, 40, HC_KICK, 80, 25, HF_LP2, 100, 40, 70, 0, 60, 0),
        HS(HM_SNARE, HW_SINE, 53, -20, 0, 18, 30, 127, 30, 20, 110, 80, HC_RIM, 80, 30, HF_BP, 100, 50, 52, 0, 50, 0),
        HS(HM_CLAP, HW_SINE, 60, 0, 8, 18, 30, 98, 0, 0, 100, 127, HC_CLAP, 70, 25, HF_BP, 82, 70, 70, 4, 50, 0),
        HS(HM_HAT, HW_SQR, 78, 0, 0, 4, 30, 54, 90, 110, 97, 90, HC_HAT, 50, 25, HF_HP, 110, 40, 60, 19, 40, 0),
        HS(HM_HAT, HW_SQR, 78, 0, 0, 22, 40, 26, 90, 110, 97, 90, HC_HAT, 50, 25, HF_HP, 110, 40, 60, 19, 40, 0),
        HS(HM_DRUM, HW_SINE, 40, -20, 0, 26, 40, 92, 30, 30, 59, 40, HC_TOM, 60, 25, HF_LP, 108, 20, 60, 0, 40, 0),
        HS(HM_DRUM, HW_SINE, 47, -20, 0, 24, 40, 81, 30, 28, 66, 40, HC_TOM, 60, 30, HF_LP, 110, 20, 60, 0, 40, 0),
        HS(HM_CYM, HW_SQR, 66, 0, 0, 60, 50, 22, 100, 116, 85, 110, HC_HAT, 50, 20, HF_HP, 104, 30, 60, 19, 40, 0),
        HS(HM_CYM, HW_SINE, 78, 0, 0, 50, 50, 21, 40, 116, 91, 90, HC_TICK, 50, 30, HF_BP, 110, 50, 60, 3, 40, 0),
        HS(HM_HAT, HW_NOISE, 116, 0, 8, 8, 40, 65, 0, 0, 60, 0, HC_OFFS, 0, 25, HF_BP, 114, 40, 60, 0, 40, 0),
        HS(HM_DRUM, HW_SINE, 55, -20, 0, 14, 40, 79, 20, 18, 74, 50, HC_TICK, 60, 25, HF_LP, 116, 10, 60, 0, 40, 0),
        HS(HM_DRUM, HW_SQR, 80, 0, 0, 5, 36, 106, 14, 8, 99, 80, HC_RIM, 110, 30, HF_BP, 108, 60, 72, 0, 60, 0),
        HS(HM_DRUM, HW_SQR, 73, 0, 0, 12, 34, 107, 0, 0, 80, 80, HC_OFFS, 0, 25, HF_BP, 82, 30, 66, 3, 40, 0),
        HS(HM_DRUM, HW_SINE, 94, 0, 0, 4, 40, 82, 8, 8, 106, 60, HC_CLK, 60, 30, HF_OFF, 127, 0, 40, 0, 40, 0),
        HS(HM_DRUM, HW_SAW, 31, -40, 0, 40, 40, 107, 60, 34, 31, 20, HC_KK2, 90, 25, HF_LP2, 92, 60, 80, 0, 80, 0),
        HS(HM_SNARE, HW_SQR, 50, -20, 0, 16, 30, 72, 30, 20, 105, 100, HC_SNR, 80, 25, HF_HP, 100, 50, 52, 0, 70, 0)}},
    {"HEX GLITCH", {
        HS(HM_DRUM, HW_SINE, 33, -50, 0, 22, 30, 124, 64, 18, 45, 0, HC_SNAP, 60, 40, HF_LP, 110, 30, 50, 0, 40, 60),
        HS(HM_SNARE, HW_SQR, 57, -30, 0, 10, 30, 127, 40, 12, 90, 96, HC_CK2, 90, 40, HF_HP, 106, 30, 52, 0, 40, 70),
        HS(HM_CLAP, HW_SINE, 60, 0, 5, 10, 30, 82, 0, 0, 80, 127, HC_CLAP, 70, 40, HF_BP, 100, 60, 60, 5, 40, 60),
        HS(HM_HAT, HW_P25, 90, 0, 0, 2, 30, 127, 70, 100, 101, 80, HC_CLK, 50, 50, HF_HP, 116, 30, 66, 22, 30, 80),
        HS(HM_HAT, HW_P25, 90, 0, 0, 12, 40, 83, 70, 100, 101, 80, HC_CLK, 50, 50, HF_HP, 116, 30, 60, 22, 30, 80),
        HS(HM_DRUM, HW_SQR, 45, -40, 0, 14, 30, 73, 50, 12, 52, 20, HC_SNAP, 60, 40, HF_LP, 104, 40, 50, 0, 30, 60),
        HS(HM_DRUM, HW_SQR, 52, -40, 0, 12, 30, 70, 50, 10, 59, 20, HC_SNAP, 60, 40, HF_LP, 106, 40, 50, 0, 30, 60),
        HS(HM_CYM, HW_SQR, 76, 0, 0, 40, 50, 35, 80, 100, 89, 100, HC_HAT, 50, 50, HF_HP, 110, 30, 50, 22, 30, 90),
        HS(HM_CYM, HW_P12, 88, 0, 0, 30, 50, 31, 40, 110, 95, 70, HC_TICK, 50, 50, HF_HP, 112, 40, 50, 21, 30, 70),
        HS(HM_HAT, HW_NOISE, 110, 0, 0, 4, 40, 127, 0, 0, 60, 0, HC_OFFS, 0, 25, HF_HP, 116, 30, 66, 0, 30, 100),
        HS(HM_DRUM, HW_TRI, 62, -40, 0, 10, 30, 89, 36, 8, 69, 0, HC_SNAP, 50, 50, HF_OFF, 127, 0, 40, 0, 30, 60),
        HS(HM_DRUM, HW_SQR, 82, 0, 0, 5, 36, 120, 20, 4, 101, 70, HC_RIM, 110, 50, HF_BP, 108, 50, 72, 0, 40, 80),
        HS(HM_DRUM, HW_P25, 73, 0, 0, 12, 34, 100, 0, 0, 80, 60, HC_OFFS, 0, 25, HF_BP, 82, 30, 66, 11, 30, 70),
        HS(HM_DRUM, HW_SINE, 104, 0, 0, 2, 40, 78, 20, 4, 104, 40, HC_SNAP, 60, 60, HF_OFF, 127, 0, 40, 0, 30, 50),
        HS(HM_DRUM, HW_SAW, 31, -50, 0, 30, 30, 103, 70, 16, 43, 30, HC_SNAP, 70, 30, HF_LP, 100, 50, 60, 0, 60, 70),
        HS(HM_SNARE, HW_NOISE, 100, 0, 0, 8, 30, 127, 0, 0, 70, 127, HC_CK2, 90, 50, HF_BP, 108, 60, 52, 0, 50, 100)}},
    {"HEX ROOM", {
        HS(HM_DRUM, HW_SINE, 29, -20, 0, 40, 50, 124, 30, 40, 41, 0, HC_KICK, 50, 20, HF_LP, 96, 0, 40, 0, 0, 0),
        HS(HM_SNARE, HW_SINE, 50, -10, 0, 20, 40, 127, 14, 24, 100, 70, HC_SNR, 50, 20, HF_LP, 104, 10, 52, 0, 0, 0),
        HS(HM_CLAP, HW_SINE, 60, 0, 10, 20, 40, 119, 0, 0, 90, 127, HC_CLAP, 40, 20, HF_BP, 80, 30, 60, 3, 0, 0),
        HS(HM_HAT, HW_SQR, 80, 0, 2, 5, 40, 83, 50, 116, 89, 40, HC_OFFS, 0, 25, HF_HP, 108, 0, 40, 22, 0, 0),
        HS(HM_HAT, HW_SQR, 80, 0, 2, 24, 50, 53, 50, 116, 89, 40, HC_OFFS, 0, 25, HF_HP, 108, 0, 40, 22, 0, 0),
        HS(HM_DRUM, HW_SINE, 41, -10, 0, 30, 50, 77, 14, 36, 48, 0, HC_TOM, 40, 20, HF_LP, 104, 0, 40, 0, 0, 0),
        HS(HM_DRUM, HW_SINE, 48, -10, 0, 28, 50, 69, 14, 34, 55, 0, HC_TOM, 40, 25, HF_LP, 106, 0, 40, 0, 0, 0),
        HS(HM_CYM, HW_TRI, 68, 0, 4, 64, 60, 50, 40, 114, 81, 60, HC_OFFS, 0, 25, HF_HP, 102, 0, 40, 22, 0, 0),
        HS(HM_CYM, HW_SINE, 80, 0, 0, 54, 60, 40, 20, 114, 87, 40, HC_TICK, 20, 25, HF_BP, 108, 10, 40, 3, 0, 0),
        HS(HM_HAT, HW_NOISE, 118, 0, 16, 10, 50, 87, 0, 0, 60, 0, HC_OFFS, 0, 25, HF_BP, 112, 10, 40, 0, 0, 0),
        HS(HM_DRUM, HW_SINE, 55, -10, 0, 20, 50, 62, 8, 24, 62, 0, HC_TICK, 30, 20, HF_LP, 110, 0, 40, 0, 0, 0),
        HS(HM_DRUM, HW_TRI, 72, 0, 0, 5, 36, 127, 8, 12, 84, 30, HC_RIM, 110, 20, HF_BP, 108, 20, 72, 0, 0, 0),
        HS(HM_DRUM, HW_SINE, 73, 0, 0, 12, 34, 127, 0, 0, 80, 40, HC_OFFS, 0, 25, HF_BP, 82, 30, 66, 6, 0, 0),
        HS(HM_DRUM, HW_SINE, 92, 0, 0, 6, 40, 51, 4, 10, 92, 0, HC_TICK, 20, 20, HF_OFF, 127, 0, 40, 0, 0, 0),
        HS(HM_DRUM, HW_TRI, 26, -20, 4, 50, 60, 127, 24, 50, 38, 0, HC_KICK, 40, 15, HF_LP, 90, 10, 40, 0, 0, 0),
        HS(HM_SNARE, HW_TRI, 52, -10, 0, 24, 40, 118, 10, 24, 84, 60, HC_OFFS, 0, 25, HF_LP, 106, 10, 52, 0, 0, 0)}},
};
#undef HS

static const char *const N_HEX_KIT[5] = {"BOOM", "ACID", "METL", "GLCH", "ROOM"};

/* Map Felucca's 8 GM drum lanes to HEX_KITS[kit].s[] indices */
static const uint8_t HEX_LANE_SND[DV_NLANE] = {
    0,  /* DV_KICK  -> kick */
    1,  /* DV_SNARE -> snare */
    2,  /* DV_CLAP  -> clap */
    3,  /* DV_HATC  -> closed hat */
    4,  /* DV_HATO  -> open hat */
    5,  /* DV_TOM   -> tom-lo */
    11, /* DV_RIM   -> rim */
    12, /* DV_BELL  -> cowbell */
};

typedef struct {
    lx_voice_t lx;
    uint8_t owner;
    uint8_t snd;
    uint8_t alive;
    int8_t st;
} hex_slot_t;

typedef struct {
    hex_slot_t lane[DV_NLANE];
} hex_part_t;

ENG_MEM_FITS("HEX", sizeof(hex_part_t));

static inline hex_part_t *hex_part(const track_t *t)
{
    return (hex_part_t *)ENG_MEM((uint32_t)(t - trk) % NPART);
}

static uint32_t hex_aux_max(uint32_t model)
{
    return model == HM_DRUM ? 2u * HX_MODW - 1u : model >= HM_CYM ? HX_MODW * HX_MODW - 1u : 127u;
}

static void hex_build_par(const hex_snd_t *d, const int16_t *tp, lx_par_t *p)
{
    static const uint8_t PWM[3] = {32, 64, 95};
    uint32_t m = d->model < HM_COUNT ? d->model : HM_DRUM;
    uint32_t a1 = d->aux1 <= hex_aux_max(m) ? d->aux1 : 0u;
    int32_t f = d->fine + 64;
    int32_t dec_off = (tp[P_E2] - 64) / 2;
    int32_t cut_off = tp[P_E3] - 64;
    int32_t res_off = tp[P_E4] - 64;
    int32_t drv_add = tp[P_E5];
    int32_t crs_add = tp[P_E6];
    int32_t snp_off = (tp[P_E7] - 64) * 2;
    int32_t crush = clamp((int32_t)d->crush + crs_add, 0, 126);

    memset(p, 0, sizeof *p);
    p->kind = m == HM_DRUM ? LV_DRUM : m <= HM_CLAP ? LV_SNARE : m == HM_CYM ? LV_CYM : LV_HAT;
    p->wave = d->wave < HW_P12 ? d->wave : d->wave < HW_COUNT ? LW_PWM : LW_SINE;
    p->pwm = d->wave >= HW_P12 && d->wave < HW_COUNT ? PWM[d->wave - HW_P12] : 64u;
    p->coarse = d->coarse & 127u;
    p->atk = d->atk & 127u;
    p->dec = (uint8_t)clamp((int32_t)d->dec + dec_off, 1, 127);
    p->slope = d->slope & 127u;
    p->vol = d->level & 127u;
    p->twave = d->click < HC_COUNT ? d->click : HC_SNAP;
    p->tvol = (uint8_t)clamp((int32_t)d->clvl + snp_off, 0, 127);
    p->tfreq = d->ctone & 127u;
    /* If user sweeps CUT/RES away from neutral on an HF_OFF sound, engage LP so CC74 always responds! */
    if (d->ftype == HF_OFF && (cut_off < -4 || res_off > 4))
        p->ftype = LF_LP;
    else
        p->ftype = (uint8_t)((d->ftype < HF_COUNT ? d->ftype : HF_OFF) + 1u);
    p->fcut = (uint8_t)clamp((int32_t)d->cut + cut_off, 4, 127);
    p->fres = (uint8_t)clamp((int32_t)d->res + res_off, 0, 120);
    p->fdrive = d->drive & 127u;
    p->dist = (uint8_t)clamp((int32_t)d->aux2 + drv_add, 0, 127);
    p->decim = (uint8_t)(127 - crush);
    f = clamp(f, 0, 126);
    if (p->kind <= LV_SNARE) {
        p->fine = 64;
        p->pslope = (uint8_t)f;
        p->pamt = d->pamt & 127u;
        p->pdec = d->pdec & 127u;
        if (p->kind == LV_DRUM) {
            p->mcoarse = d->fmratio & 127u;
            p->mamt = d->fmamt & 127u;
            p->mwave = (uint8_t)(a1 % HX_MODW);
            p->mix = (uint8_t)(a1 >= HX_MODW);
        } else {
            p->noisef = d->fmratio & 127u;
            p->mix = d->fmamt & 127u;
            p->repeat = (uint8_t)a1;
        }
    } else {
        p->fine = (uint8_t)f;
        p->m2amt = d->pamt & 127u;
        p->m2coarse = d->pdec & 127u;
        p->mcoarse = d->fmratio & 127u;
        p->mamt = d->fmamt & 127u;
        p->mwave = (uint8_t)(a1 / HX_MODW);
        p->m2wave = (uint8_t)(a1 % HX_MODW);
    }
}

static voice_t *hex_reuse(track_t *t, uint32_t note)
{
    uint32_t lane = drum_lane(note), o;
    hex_part_t *K = hex_part(t);
    o = K->lane[lane].owner;
    if (o && o <= NVOICE && t->v[o - 1u].active && (uint32_t)t->v[o - 1u].s[0] == lane)
        return &t->v[o - 1u];
    return 0;
}

static hex_slot_t *hex_lane_of(const track_t *t, const voice_t *v)
{
    uint32_t i = (uint32_t)(v - t->v), ln = (uint32_t)v->s[0] & (DV_NLANE - 1u);
    hex_slot_t *L = &hex_part(t)->lane[ln];
    return L->owner == i + 1u ? L : 0;
}

static void hex_note_on(track_t *t, voice_t *v)
{
    hex_part_t *K = hex_part(t);
    uint32_t i = (uint32_t)(v - t->v), lane, kit, snd;
    hex_slot_t *L;
    lx_par_t p;
    int32_t tune_semi, note_eff;

    if (i >= NVOICE)
        return;
    lane = drum_lane(v->note);
    L = &K->lane[(uint32_t)v->s[0] & (DV_NLANE - 1u)];
    if (L->owner == i + 1u)
        L->owner = 0;
    L = &K->lane[lane];
    {
        uint32_t gn = v->note >= 35u && v->note <= 81u ? v->note : 36u + (v->note + 120u - 36u) % 12u;
        L->st = (int8_t)clamp(DRUM_GM[gn - 35u][1], -24, 24);
    }
    kit = (uint32_t)clamp(t->p[P_E0], 0, 4);
    snd = HEX_LANE_SND[lane];
    if (lane == DV_BELL && (v->note == 49u || v->note == 57u))
        snd = 7u; /* Crash cymbal on GM crash notes */
    else if (lane == DV_BELL && (v->note == 51u || v->note == 59u))
        snd = 8u; /* Ride cymbal on GM ride notes */
    L->snd = (uint8_t)snd;
    L->owner = (uint8_t)(i + 1u);
    L->alive = 1;
    v->s[0] = (int32_t)lane;
    v->env_out = v->vel * 258;
    v->env = 1 << 24;

    if (lane == DV_KICK)
        ul_duck_hit();

    /* v5.33: wire per-lane tuning (dlane_tune) + decay (dlane_decay) + pan (dlane_pan) + user choke groups */
    {
        uint32_t ti = (uint32_t)(t - trk) % NTRK;
        int32_t ltune = ul_ext.sk[ti].dlane_tune[lane];
        int32_t ldec  = ul_ext.sk[ti].dlane_decay[lane];
        tune_semi = ((t->p[P_E1] - 64) * 24) / 64;
        note_eff = clamp(60 + (int32_t)L->st + tune_semi + ltune, 12, 108);
        memset(&L->lx, 0, sizeof(L->lx));
        hex_build_par(&HEX_KITS[kit].s[snd], t->p, &p);
        if (ldec != 0)
            p.dec = (uint8_t)clamp((int32_t)p.dec + ldec, 1, 127);
        lx_trigger(&L->lx, &p, (uint32_t)note_eff, v->vel ? v->vel : 100u);
    }
    v->s[1] = 88; /* 2 ms retrigger de-click ramp counter */

    /* v5.33: user-assignable choke groups (Group 1 defaults to CHH -> OHH) */
    {
        uint32_t ti = (uint32_t)(t - trk) % NTRK;
        uint8_t cg = (ul_ext.sk[ti].dlane_choke[lane] & 7u);
        if (cg == 0u && lane == DV_HATC) cg = 1u;
        if (cg > 0u) {
            for (uint32_t ol = 0u; ol < DV_NLANE; ol++) {
                if (ol == lane || !K->lane[ol].alive) continue;
                uint8_t ocg = (ul_ext.sk[ti].dlane_choke[ol] & 7u);
                if (ocg == 0u && (ol == DV_HATO)) ocg = 1u;
                if (ocg == cg && (lane == DV_HATC || ul_ext.sk[ti].dlane_choke[lane] != 0u)) {
                    K->lane[ol].lx.aval *= 0.25f;
                    if (K->lane[ol].lx.aval < 0.005f) {
                        K->lane[ol].alive = 0;
                        K->lane[ol].lx.astate = LE_STOPPED;
                        K->lane[ol].lx.aval = 0.0f;
                    }
                }
            }
        }
    }
}

static int32_t hex_amp(track_t *t, voice_t *v, int32_t adsr)
{
    const hex_slot_t *L = hex_lane_of(t, v);
    if (!v->active)
        return 0;
    if (v->stage == 4u)
        return adsr;
    if (!L || !L->alive) {
        v->active = v->gate = 0;
        v->stage = 0;
        v->env = 0;
        return 0;
    }
    v->env = 1 << 24;
    return 32767;
}

static void hex_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    const int16_t *tp = t->p;
    hex_slot_t *L = hex_lane_of(t, v);
    uint32_t ln = (uint32_t)v->s[0] & (DV_NLANE - 1u), kit, i;
    int32_t lv = clamp(tp[P_LN0 + ln], 0, 127), tune_semi, note_eff;
    int16_t b[CTL];
    lx_par_t p;
    vmod_t ml;

    if (!L || !L->alive || ((drum_mute[(uint32_t)(t - trk) % NPART] >> ln) & 1u))
        return;
    if (n > CTL)
        n = CTL;
    if (lv < 127) {
        int32_t gl = lv * lv * 2 + ((lv * lv) >> 6);
        ml = *m;
        ml.amp0 = ((m->amp0 >> 4) * gl) >> 11;
        ml.amp1 = ((m->amp1 >> 4) * gl) >> 11;
        m = &ml;
    }
    uint32_t ti = (uint32_t)(t - trk) % NTRK;
    kit = (uint32_t)clamp(tp[P_E0], 0, 4);
    hex_build_par(&HEX_KITS[kit].s[L->snd % HEX_LANES], tp, &p);
    if (ul_ext.sk[ti].dlane_decay[ln] != 0)
        p.dec = (uint8_t)clamp((int32_t)p.dec + (int32_t)ul_ext.sk[ti].dlane_decay[ln], 1, 127);
    tune_semi = ((tp[P_E1] - 64) * 24) / 64 + ul_ext.sk[ti].dlane_tune[ln];
    note_eff = clamp(60 + (int32_t)L->st + tune_semi, 12, 108);

    if (!lx_render(&L->lx, &p, b, n, (uint32_t)note_eff))
        L->alive = 0;

    int32_t lpan = ul_ext.sk[ti].dlane_pan[ln];
    int32_t *vside = (lpan != 0) ? ul_voice_side_ptr() : 0;
    for (i = 0; i < n; i++) {
        int32_t s = (int32_t)b[i];
        if (v->s[1] > 0) {
            int32_t rg = 89 - v->s[1];
            s = (s * rg) / 88;
            v->s[1]--;
        }
        int32_t vy = voice_amp(soft_knee(s + (s >> 1), 28000), m, i);
        out[i] += vy;
        if (vside) vside[i] += (vy * lpan) / 64;
    }
    if (vside) ul_voice_side_commit();
}

static const preset_t HEX_PRESETS[] = {
    /* 8 curated HEX digital drum kits
     * name, {KIT, TUNE, DECY, CUT, RES, DRV, CRSH, SNAP}, {A D S R}, fenv, mono */
    {"HEX BOOM",   {0, 64, 64, 64, 64,  0,  0, 64}, {0, 100, 127, 100}, 0, 0, FX( 4,  0,  0, 16), PAT(12)},
    {"HEX ACID",   {1, 64, 64, 64, 64,  0,  0, 64}, {0, 100, 127, 100}, 0, 0, FX( 6,  0,  8, 14), PAT(12)},
    {"HEX METAL",  {2, 64, 64, 64, 64,  0,  0, 64}, {0, 100, 127, 100}, 0, 0, FX(10,  0, 12, 20), PAT(12)},
    {"HEX GLITCH", {3, 64, 64, 64, 64,  0,  0, 64}, {0, 100, 127, 100}, 0, 0, FX( 8,  0, 16, 18), PAT(12)},
    {"HEX ROOM",   {4, 64, 64, 64, 64,  0,  0, 64}, {0, 100, 127, 100}, 0, 0, FX( 0,  0,  4, 24), PAT(12)},
    {"HEX TECHNO", {1, 60, 58, 72, 74, 24,  0, 78}, {0, 100, 127, 100}, 0, 0, FX(12,  0, 10, 14), PAT(12)},
    {"HEX DUB",    {4, 54, 78, 52, 70,  8,  0, 52}, {0, 100, 127, 100}, 0, 0, FX( 4,  6, 26, 32), PAT(12)},
    {"HEX CRUSH",  {2, 62, 56, 58, 80, 36, 48, 74}, {0, 100, 127, 100}, 0, 0, FX(16,  0, 18, 22), PAT(12)},
    {"HEX 808 SUB",    {0, 48, 86, 48, 42, 16,  0, 46}, {0, 100, 127, 100}, 0, 0, FX( 6,  0,  4, 16), PAT(12)},
    {"HEX BREAKS",     {1, 68, 52, 78, 62, 18, 12, 82}, {0, 100, 127, 100}, 0, 0, FX( 8,  0, 12, 18), PAT(12)},
    {"HEX ELECTRO",    {3, 72, 58, 84, 74, 22, 18, 86}, {0, 100, 127, 100}, 0, 0, FX(10,  4, 16, 22), PAT(12)},
    {"HEX FM PERC",    {2, 74, 62, 88, 68, 14, 24, 78}, {0, 100, 127, 100}, 0, 0, FX( 8,  6, 20, 28), PAT(12)},
    {"HEX HOUSE",      {0, 66, 60, 74, 58, 12,  0, 72}, {0, 100, 127, 100}, 0, 0, FX( 4,  4, 10, 20), PAT(12)},
    {"HEX INDUSTRIAL", {2, 52, 72, 64, 86, 44, 38, 84}, {0, 100, 127, 100}, 0, 0, FX(22,  8, 24, 32), PAT(12)},
    {"HEX LO-FI",      {4, 56, 66, 46, 54, 28, 36, 48}, {0, 100, 127, 100}, 0, 0, FX(14,  6, 18, 26), PAT(12)},
    {"HEX MINIMAL",    {3, 62, 46, 66, 56,  6,  8, 68}, {0, 100, 127, 100}, 0, 0, FX( 2,  0, 22, 24), PAT(12)},
};

static const engine_t ENG_HEX = {
    .name = "HEX",
    .mem = sizeof(hex_part_t),
    .page_title = {"KIT", "TONE"},
    .edit = {
        {"KIT",  F_ENUM, 0, 4,    0, N_HEX_KIT, 0},
        {"TUNE", F_PCT,  0, 127, 64, 0, 0},
        {"DECY", F_PCT,  0, 127, 64, 0, 0},
        {"CUT",  F_PCT,  0, 127, 64, 0, 0},
        {"RES",  F_PCT,  0, 127, 64, 0, 0},
        {"DRV",  F_PCT,  0, 127,  0, 0, 0},
        {"CRSH", F_PCT,  0, 127,  0, 0, 0},
        {"SNAP", F_PCT,  0, 127, 64, 0, 0},
    },
    .presets = HEX_PRESETS,
    .npresets = NELEM(HEX_PRESETS),
    .note_on = hex_note_on,
    .render = hex_render,
    .amp = hex_amp,
    .knob = {P_E0, P_E1, P_E3, P_E5},
    .poly = DV_NLANE,
    .oneshot = 1,
    .keys = drum_keys,
};
