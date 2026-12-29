/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* Effects: per-track DIST and INSERT (1.5), then sends into three
 * shared buses (chorus, tempo delay, reverb). Mono buses, stereo dry mix. */
#if FELUCCA_UNLEASHED
#include "unleashed/ul_wave3_bridge.h"
#include "unleashed/ul_f32_bus.h"
#include "generated/preset_trim_lut.h"
#include "unleashed/ul_tube_rack.h"
#include "unleashed/ul_duell_va.h"
#include "unleashed/ul_fem_cavity3d.h"
static uint16_t ul_trk_tail[NTRK];
#if !defined(__PI32V2__)
#include "unleashed/ul_ebur128.h"
#endif
#endif
#define DLY_LEN 65536u           /* 1.49 s: 1/4 fits from 41 BPM, 1/4D from 61, 1/2 from 81 */
#define CHO_LEN 2048u
static int16_t dly_buf[DLY_LEN] __attribute__((section(".pool")));
static int16_t cho_buf[CHO_LEN] __attribute__((section(".pool")));
static const uint16_t REV_COMB[4] = {1116, 1188, 1277, 1356};
static const uint16_t REV_AP[2] = {556, 441};
static int16_t rev_comb[1116 + 1188 + 1277 + 1356] __attribute__((section(".pool")));
static union {                          /* ROOM's allpasses; SPRING's allpass chain (int32: no clamps) */
    int16_t ap[556 + 441];
    int32_t sp[(556 + 441) / 2];
} rev_u __attribute__((section(".pool")));
#define rev_ap (rev_u.ap)
static struct {
    uint32_t dly_w, cho_w, cho_ph;
    int32_t dly_lp;
    uint16_t comb_i[4], ap_i[2];
    int32_t comb_lp[4];
    uint8_t rtype;                       /* the reverb model running (G_RTYPE: 0 ROOM, 1 SPRING, 2 HALL) */
    uint16_t sp_w;                       /* SPRING: the loop's write index (SP_MASK) */
    int32_t sp_lp, sp_hp, sp_he, sp_size;   /* .. its loop low-pass, low cut (and its remainder), the loop
                                             * length (Q8, glides) */
    uint32_t sp_ph;                      /* .. the output tap's wobble */
} fx;

/* SPRING (G_RTYPE 1): one spring of a spring tank, mono like the other buses, in the ROOM's own buffers (no
 * RAM of its own): the input and the loop's return -> a low cut (~110 Hz: a spring carries little bass) ->
 * SP_N stretched first-order allpasses, (a + z^-4) / (1 + a z^-4) (after Valimaki, Parker and Abel: below
 * fs / 8 = 5.5 kHz the group delay rises with frequency, the chirp; each pass round the loop adds more of
 * it: the "boing", the drips) -> the loop's delay line (rev_comb, SP_LEN) -> back through a one-pole
 * low-pass (DAMP) and the decay gain (SIZE). The output: the spring's far end, half way along the loop
 * (the first sound 15 .. 30 ms after the send: the tank's own pre-delay; a slow wobble of a sample or two
 * on it), plus a second, quieter pickup at three quarters (a shorter spring beside it: denser). SIZE sets
 * the loop's length (30 .. 60 ms) and its decay; DAMP the loop's low-pass. The allpasses' states: 4
 * samples each (int32), in rev_ap's memory. Changing the model fades the old one's block out and clears both buffers. */
#define SP_LEN 4096u                     /* the loop's line in rev_comb (4937 samples) */
#define SP_MASK (SP_LEN - 1u)
#define SP_N 10u                         /* allpass stages */
#define SP_A 2867                        /* their coefficient, Q12 (0.7: Q12 keeps (x - o) * a in 32 bits up to
                                          * |x - o| < 749000, far past any peak the chain reaches) */
_Static_assert(sizeof rev_comb / 2u >= SP_LEN && sizeof rev_u.sp / 4u >= 4u * (SP_N + 1u), "SPRING in ROOM's buffers");

/* HALL (G_RTYPE 2, 1.2): a smooth, dense, stereo reverb, again in ROOM's buffers (its few states and one block
 * of work in the pool, no .bss). ROOM's 4 combs each ring on their own (the metallic tone); here every echo
 * goes round 8 lines that all feed each other, and they run at half the rate (22.05 kHz: the same memory holds
 * twice the time, so twice the resonances, at half the work; the tail stops near 10 kHz, as a hall's air
 * does). The send (every other sample of it, low-passed 1 2 1; ROOM's level) -> a low cut (~110 Hz: no boom
 * in a long tail) -> 2 allpass diffusers (rev_ap: a drum's click smeared into a burst) -> into the 8 lines
 * (rev_comb, mutually prime lengths, 21 .. 34 ms). Lines 1, 2, 4, 7 are read through slow sines (+-HL_MOD
 * samples, between samples; 0.37 or 0.74 Hz, each in its own phase): the resonances drift instead of ringing.
 * Lines 0, 3, 5, 6, read at their ends, go through a one-pole low-pass (DAMP: the mixing takes every echo
 * through them); every
 * line through its gain (from its length: all decay alike; RT60 below the damping 0.5 s at SIZE 0, 4 s at
 * 90, 9 s at 127; ~2.4 s heard at 90 with DAMP 60); then the 8 x 8 mixing: a conference matrix (Paley,
 * order 8: every line feeds the 7 others, +-1 each, none itself: no flutter at a line's own length), with
 * the send added. Stereo: left lines 0 3 4 -7, right 1 2 5 6 (sums spread over the matrix's rows); the wet
 * bus (mono) gets left + right, rev_side left - right, which mix_block adds to the left and takes from the
 * right (rev_side_mix). Back to 44.1 kHz between samples. Rounding: a loud line's gain rounds to the nearest
 * (the tail decays as it should), a quiet one's towards zero (it ends in exact silence: no limit cycle), and
 * the low-passes keep their steps' remainders (no offset). */
#define HL_NL 8u                         /* lines */
#define HL_NAP 2u                        /* diffusers */
#define HL_NC (CTL / 2u)                 /* a block at half the rate */
#define HL_MOD 8                         /* the taps' swing, samples (read 2 .. 18 samples short of the end) */
#define HL_LPM 0x69u                     /* the lines with a low-pass */
#define HL_KD(d) (32767 - (d) * 180)     /* its coefficient (Q15) for DAMP d: none at 0 .. ~1 kHz at 127 */
#define HL_LOUD 32                       /* a line this loud (two samples' sum) rounds its gain to the nearest */
#define HL_OUT 4                         /* the outputs' gain: the level of ROOM's tail */
static const uint16_t HL_LEN[HL_NL] = {467, 509, 547, 593, 631, 673, 709, 743};   /* (+1 each: the mirror) */
static const uint16_t HL_AP[HL_NAP] = {131, 307};
static const int16_t HL_APG[HL_NAP] = {11469, 10240};               /* Q14: 0.7, 0.625 */
_Static_assert(467 + 509 + 547 + 593 + 631 + 673 + 709 + 743 + HL_NL <= sizeof rev_comb / 2u &&
               131 + 307 <= sizeof rev_u.ap / 2u, "HALL in ROOM's buffers");
_Static_assert(CTL % 2u == 0u && HL_NC + 2u * HL_MOD + 2u < 467u && HL_NC <= 131u, "HALL: one wrap a block at most");
static struct {                          /* HALL's state (in the pool: no .bss) */
    uint16_t i[HL_NL], d[HL_NAP];        /* the lines' write indices, the diffusers' */
    int32_t lp[HL_NL], le[HL_NL];        /* the low-passes and their steps' remainders */
    int32_t x, m, s, hp, he;             /* the send's last sample, its low cut and that step's remainder; the
                                          * last mid and side out (half rate) */
    int16_t g[HL_NL], sz;                /* the lines' gains / sqrt(7) (Q14), for SIZE sz - 1 (0: none yet) */
    uint32_t ph;                         /* the taps' drift */
    uint8_t side;                        /* sd holds this block's stereo difference (HALL running) */
    int32_t sd[CTL];                     /* the block's left minus right (mix_block: rev_side_mix) */
    int32_t bx[HL_NC], l[HL_NC], r[HL_NC];   /* the block at half the rate: the diffused send, left, right */
    int16_t y[HL_NL][HL_NC];             /* the lines' ends, then what goes back into them */
} hl __attribute__((section(".pool")));
#define rev_side (hl.sd)

/* DIST: low cut -> drive (1x..8x, exponential) -> asymmetric soft clip
 * (a little bias = even harmonics) -> tone low-pass that closes with drive ->
 * make-up gain (straight into tanh over the full band, it would sound like a
 * broken digital fuzz). State per part (track_t dist_*). */
#if FELUCCA_UNLEASHED
static adaa1_q15_t track_dist_adaa[NTRK];
#if !defined(__PI32V2__)
typedef struct {
    float hp, lp1, lp2, x1, F1;
    float g_prev, k_prev, mk_prev;
    uint8_t init;
} ul_dist_f32_st_t;
static ul_dist_f32_st_t track_dist_f32_st[NTRK];

static void track_dist_f32(track_t *t, float *bf, uint32_t n)
{
    uint32_t ti = (uint32_t)(t - trk) % NTRK;
    int32_t d = t->p[P_DIST];
    ul_dist_f32_st_t *st = &track_dist_f32_st[ti];
    float g_tgt = d ? ((float)ul_dist_gain(d) * (1.0f / 4096.0f)) : 1.0f;
    float k_tgt = d ? ((float)(32000 - d * 95) * (1.0f / 32768.0f)) : 1.0f;
    float mk_tgt = d ? ((float)(30000 - d * 120) * (1.0f / 32768.0f)) : 1.0f;
    if (!st->init) {
        st->g_prev = g_tgt;
        st->k_prev = k_tgt;
        st->mk_prev = mk_tgt;
        st->init = 1u;
    }
    if (!d && st->g_prev <= 1.01f && st->mk_prev >= 0.99f) {
        st->x1 = 0.0f;
        st->F1 = 0.0f;
        st->g_prev = 1.0f;
        st->k_prev = 1.0f;
        st->mk_prev = 1.0f;
        return;
    }
    {
        const float bias = 2400.0f / 32768.0f;
        float inv_n = n ? (1.0f / (float)n) : 1.0f;
        float g_cur = st->g_prev, dg = (g_tgt - g_cur) * inv_n;
        float k_cur = st->k_prev, dk = (k_tgt - k_cur) * inv_n;
        float mk_cur = st->mk_prev, dmk = (mk_tgt - mk_cur) * inv_n;
        float mix_cur = d ? 1.0f : 0.0f;
        uint32_t i;
        for (i = 0u; i < n; i++) {
            float x = bf[i];
            float y;
            g_cur += dg; k_cur += dk; mk_cur += dmk;
            if (!ul_bus_isfinite(x))
                x = 0.0f;
            st->hp += (x - st->hp) * (1.0f / 128.0f);
            float xh = x - st->hp;
            if (xh > 7.0f) xh = 7.0f;
            else if (xh < -7.0f) xh = -7.0f;
            y = fm_asym_tanh_adaa1(xh * g_cur, bias, &st->x1, &st->F1);
            st->lp1 += (y - st->lp1) * k_cur;
            st->lp2 += (st->lp1 - st->lp2) * k_cur;
            float wet = fm_flush(st->lp2 * mk_cur);
            float wf = mix_cur ? 1.0f : (1.0f - (float)(i + 1u) * inv_n);
            bf[i] = x + (wet - x) * wf;
        }
        st->g_prev = g_tgt;
        st->k_prev = k_tgt;
        st->mk_prev = mk_tgt;
        st->hp = fm_flush(st->hp);
        st->lp1 = fm_flush(st->lp1);
        st->lp2 = fm_flush(st->lp2);
    }
}
#endif
#endif

static void track_dist(track_t *t, int32_t *b, uint32_t n)
{
    int32_t d = t->p[P_DIST], i, g, k, mk, bias = 2400, b0;
#if FELUCCA_UNLEASHED
    uint32_t ti = (uint32_t)(t - trk) % NTRK;
#endif
    if (!d) {
#if FELUCCA_UNLEASHED
        track_dist_adaa[ti].x1 = 0;
        track_dist_adaa[ti].F1 = 0;
#endif
        return;                                         /* states kept: switching on does not click */
    }
#if FELUCCA_UNLEASHED
    g = ul_dist_gain(d);                                 /* PRO: progressive log-drive; STOCK: 4096 + d^2 * 2 */
    k = 32000 - d * 95;
    mk = 30000 - d * 120;
    b0 = bias - (int32_t)(((((int64_t)bias * bias >> 15) * bias >> 15) * 4) / 27);
    for (i = 0; i < (int32_t)n; i++) {
        int32_t x = b[i], y;
        t->dist_hp += (x - t->dist_hp + 64) >> 7;
        x = clamp(x - t->dist_hp, -230000, 230000);
        y = softclip_adaa1((((x >> 2) * g) >> 10) + bias, &track_dist_adaa[ti]) - b0;
        t->dist_lp1 += mulq15(y - t->dist_lp1, k);
        t->dist_lp2 += mulq15(t->dist_lp1 - t->dist_lp2, k);
        b[i] = mulq15(t->dist_lp2, mk);
    }
#else
    g = 4096 + d * d * 2;                                /* Q12: 1x .. ~9x, gentle at first */
    k = 32000 - d * 95;                                  /* tone: transparent at low drive .. ~3 kHz, Q15 */
    mk = 30000 - d * 120;                                /* make-up */
    b0 = softclip(bias);
    for (i = 0; i < (int32_t)n; i++) {
        int32_t x = b[i], y;
        t->dist_hp += (x - t->dist_hp + 64) >> 7;           /* ~55 Hz low cut: keep the bass out of the clipper */
        x = clamp(x - t->dist_hp, -230000, 230000);         /* (x >> 2) * g fits 32 bits; the clip is flat out there */
        y = softclip((((x >> 2) * g) >> 10) + bias) - b0;   /* >> 2 first: no overflow for loud poly */
        t->dist_lp1 += mulq15(y - t->dist_lp1, k);         /* two poles: tames the fizz */
        t->dist_lp2 += mulq15(t->dist_lp1 - t->dist_lp2, k);
        b[i] = mulq15(t->dist_lp2, mk);
    }
#endif
}

/* master: peak limiter in front of the soft clipper. Fast attack (~0.1 ms),
 * ~150 ms release, threshold where tanh is still nearly linear, so chords
 * get quieter instead of crushed. */
#define LIM_T 18000
static int32_t lim_env = LIM_T;
#if FELUCCA_UNLEASHED
#define UL_LIM_T 26028                  /* -2 dBFS in Q15 (32767 * 10^(-2/20)) */
#define UL_LIM_HOLD 256u                /* ~5.8 ms peak-hold window @ 44.1 kHz */
static int32_t ul_lim_env = UL_LIM_T;
static uint16_t ul_lim_hold;

/* C1-continuous soft saturation knee starting at -2 dBFS (26028):
 * 100% transparent below -2 dBFS, asymptotically bounded < 32767 above (zero hard clip). */
static inline int32_t ul_soft_sat_2db(int32_t x)
{
    int32_t ax = x < 0 ? -x : x, d, y;
    const int32_t k = UL_LIM_T;
    const int32_t h = 32767 - UL_LIM_T;
    if (ax <= k)
        return x;
    d = ax - k;
    y = k + (int32_t)(((int64_t)h * d) / (h + d));
    if (y > 32767)
        y = 32767;
    return x < 0 ? -y : y;
}

static inline void ul_peak_hold_limit(int32_t *l, int32_t *r)
{
    int32_t al = *l < 0 ? -*l : *l, ar = *r < 0 ? -*r : *r;
    int32_t a = al > ar ? al : ar;
    if (a > ul_lim_env) {
        ul_lim_env = a;
        ul_lim_hold = UL_LIM_HOLD;
    } else if (ul_lim_hold) {
        ul_lim_hold--;
    } else if (ul_lim_env > UL_LIM_T) {
        ul_lim_env -= ((ul_lim_env - UL_LIM_T) >> 12) + 1;
        if (ul_lim_env < UL_LIM_T)
            ul_lim_env = UL_LIM_T;
    }
    if (ul_lim_env > UL_LIM_T) {
        int32_t g = (int32_t)(((uint32_t)UL_LIM_T << 15) / (uint32_t)ul_lim_env);
        *l = ((*l >> 4) * g) >> 11;
        *r = ((*r >> 4) * g) >> 11;
    }
}
#endif
/* MENU > USB LEVEL FIXED (for #42: record over USB with the speaker turned down): the mix goes to master_out at the
 * full MASTER level, USB audio takes that (audio.c uac_tap), and only then does MASTER scale what the DAC gets
 * (usb_fixed_dac). MASTER (0, the default): MASTER before master_out, as always (USB follows the knob) */
static volatile uint8_t fx_usb_fixed;
#define MASTER_FULL 4096                /* main.c: the MASTER knob's top, Q12 */
/* the MASTER pot (ADC 0..1023, smoothed in main.c) to its level, square law: 0 .. 4088 (Q12) */
static inline uint32_t master_of_pot(uint32_t k10) { return (k10 * k10) >> 8; }
static __attribute__((noinline)) void usb_fixed_dac(int32_t *out, uint32_t n)   /* audio ISR, after uac_tap */
{
    uint32_t i;
    int32_t m = (int32_t)song.master_q12;
    for (i = 0; i < 2u * n; i++)
        out[i] = (out[i] * m) >> 12;                /* (|out| <= 32767 after the soft clip: fits) */
}
static volatile uint8_t fx_lowcut;     /* settings: 1 LOWCUT 12 dB/oct ~110 Hz, 2 BASS+ (the small speaker):
                                        * 12 dB/oct ~220 Hz plus the harmonics of the bass (spk_bass) */
static int32_t lc_l1, lc_l2, lc_r1, lc_r2, dc_l, dc_r, dce_l, dce_r;

/* DC blocker (~2 Hz), always on: a leaky integrator of the input (Q6 state) subtracted from it.
 * The >> 12 step keeps its remainder (error feedback, 0..4095) and adds it to the next one, so no
 * part of the step is lost: the state follows the input exactly, down to 0 after the sound stops.
 * (A rounded step of (x - dc) / 4096 would stop moving at |x - dc| < 2048 and leave an offset of up
 * to +-31 at the output after silence.) */
static inline int32_t dc_block(int32_t x, int32_t *dc, int32_t *err)
{
    int32_t e = x * 64 - *dc + *err, d = e >> 12;
    *err = e - d * 4096;
    *dc += d;
    return x - ((*dc + 32) >> 6);
}

static int32_t lce[4];
static inline int32_t lowcut1(int32_t x, int32_t *lc, int32_t *err, uint32_t sh)   /* x minus its one-pole low-pass */
{
    int32_t e = x - *lc + *err, d = e >> sh;
    *err = e - d * (int32_t)(1u << sh);
    *lc += d;
    return x - *lc;
}

/* BASS+: what the speaker cannot play, heard through its harmonics. The bass below ~150 Hz is clipped at its
 * own envelope (a level-following trapezoid: odd harmonics), then band-passed ~220 Hz..1 kHz and added.
 * The low-pass has 4 poles (#42: with 2, the trapezoid rebuilt the 300 .. 600 Hz of the mix itself, late,
 * and cancelled up to 6 dB of it; now under 0.5 dB) */
static int32_t sb_lp1, sb_lp2, sb_lp3, sb_lp4, sb_env, sb_h1, sb_h2, sb_hl;
static inline int32_t spk_bass(int32_t m)
{
    int32_t a, t, u;
    sb_lp1 += ((m - sb_lp1) * 692) >> 15;
    sb_lp2 += ((sb_lp1 - sb_lp2) * 692) >> 15;
    sb_lp3 += ((sb_lp2 - sb_lp3) * 692) >> 15;
    sb_lp4 += ((sb_lp3 - sb_lp4) * 692) >> 15;
    a = sb_lp4 < 0 ? -sb_lp4 : sb_lp4;
    if (a > sb_env)
        sb_env += (a - sb_env) >> 2;
    else if (sb_env > 0)
        sb_env -= (sb_env >> 11) + 1;
    t = clamp(sb_lp4 * 8, -sb_env, sb_env);
    sb_h1 += (t - sb_h1) >> 5;
    u = t - sb_h1;
    sb_h2 += (u - sb_h2) >> 5;
    u -= sb_h2;
    sb_hl += (u - sb_hl) >> 3;
    return sb_hl + (sb_hl >> 1);      /* x1.5 (#180: x3 peaked at 1.5 .. 3.5 x a full-scale kick, the limiter */
}                                     /* pulled the mix down up to 16 dB on each hit and the buzz took over) */

static inline void master_out(int32_t *l, int32_t *r)
{
    *l = dc_block(*l, &dc_l, &dce_l);
    *r = dc_block(*r, &dc_r, &dce_r);
    if (fx_lowcut) {                  /* two one-pole high-passes, error feedback as dc_block (the */
        uint32_t sh = fx_lowcut == 2u ? 5u : 6u;    /* rounded step stopped at |x - lc| < 32: an offset) */
        int32_t b = fx_lowcut == 2u ? spk_bass((*l + *r) >> 1) : 0;
        *l = lowcut1(*l, &lc_l1, &lce[0], sh);
        *l = lowcut1(*l, &lc_l2, &lce[1], sh) + b;
        *r = lowcut1(*r, &lc_r1, &lce[2], sh);
        *r = lowcut1(*r, &lc_r2, &lce[3], sh) + b;
    }
#if FELUCCA_UNLEASHED
    ul_peak_hold_limit(l, r);
    *l = ul_soft_sat_2db(*l);
    *r = ul_soft_sat_2db(*r);
#else
    {
        int32_t al = *l < 0 ? -*l : *l, ar = *r < 0 ? -*r : *r, a = al > ar ? al : ar;
        if (a > lim_env)
            lim_env += (a - lim_env) >> 2;
        else if (lim_env > LIM_T)
            lim_env -= ((lim_env - LIM_T) >> 12) + 1;
        if (lim_env > LIM_T) {
            int32_t g = (int32_t)(((uint32_t)LIM_T << 15) / (uint32_t)lim_env);   /* < 32768 */
            *l = ((*l >> 4) * g) >> 11;                      /* >> 4 first: |l| may be far above Q15 */
            *r = ((*r >> 4) * g) >> 11;
        }
        *l = softclip(*l);
        *r = softclip(*r);
    }
#endif
}

/* length of one division (N_DIV order) in samples at the song tempo */
static const uint8_t DIV_DEN[6] = {1, 2, 4, 8, 3, 6};    /* original IDs stay fixed; slow rates append */
static uint32_t midi_beat_samples;                    /* zero until an external clock has a measured tempo */
static uint32_t beat_samples(void)
{
    uint32_t bpm = song.g[G_BPM] >= 40 ? (uint32_t)song.g[G_BPM] : 120u;   /* (BPM 0 for a moment, #282: no divide by 0) */
    return song.g[G_CLOCK] && midi_beat_samples ? midi_beat_samples : (uint32_t)FS * 60u / bpm;
}
static uint32_t div_samples(uint32_t div)
{
    uint32_t quarter = beat_samples();
    return div < 6u ? quarter / DIV_DEN[div] : div < 10u ? quarter << (div - 5u) : quarter / DIV_DEN[div % 6u];
}

#include "perform.c"                                 /* the FX hold layer's effects (the master) */
#if FELUCCA_UNLEASHED
#include "unleashed/qg/pfx_qg.c"                     /* Quantum GammaWave live MIDI Punch-In FX */
#include "unleashed/qg/dly_qg.c"                     /* Quantum GammaWave DLY 2 (Ping-Pong/Analog/Grain/Wide) */
#endif
#include "click.c"                                   /* the metronome's click (after the master: audio.c) */

/* the delay's TIME (params.c N_DTIME): N_DIV's ten (div_samples), then 1.5.1's dotted 1/8D 1/16D 1/4D (10, 11, 12: 3/4,
 * 3/8, 3/2 of a quarter); at most DLY_LEN - 1 samples (1.486 s): 1/4D clamps at 60 BPM and below (1/2 below 81) */
static const uint8_t DIV_DOT[3] = {2, 3, 1};           /* 3 quarters >> this */
#if FELUCCA_UNLEASHED
static const uint16_t DLY_MS_TAB[12] = {35, 50, 75, 100, 150, 200, 300, 400, 500, 600, 700, 780};
#endif
static uint32_t delay_samples(void)
{
    uint32_t d = (uint32_t)song.g[G_DTIME];
    uint32_t s;
#if FELUCCA_UNLEASHED
    if (d >= 13u && d < 25u)
        s = ((uint32_t)DLY_MS_TAB[d - 13u] * (FS / 100u)) / 10u;
    else
#endif
        s = d - 10u < 3u ? (beat_samples() * 3u) >> DIV_DOT[d - 10u] : div_samples(d);
    return s < 16u ? 16u : s >= DLY_LEN ? DLY_LEN - 1u : s;
}

#if FELUCCA_UNLEASHED
#include "unleashed/fx_master_ul.c"
#include "unleashed/rev_ul.c"
#include "unleashed/caravel/afterburner_crv.c"
#endif

/* ROOM (G_RTYPE 0): 4 damped combs + 2 allpasses (Freeverb-like, mono), added to out */
static __attribute__((noinline)) void rev_room(const int32_t *rev_in, int32_t *out, uint32_t n)
{
    uint32_t i, k;
    int32_t size = 25000 + song.g[G_RSIZE] * 50, damp = 32767 - song.g[G_RDAMP] * 200;
    for (i = 0; i < n; i++) {
        int32_t a = 0;
        int16_t *c = rev_comb;
        int32_t in = mulq15(rev_in[i], 2580);           /* 1/8 at -4 dB: level as before the allpass fix */
        for (k = 0; k < 4u; k++) {
            int32_t o = c[fx.comb_i[k]];
            fx.comb_lp[k] = o + mulq15(fx.comb_lp[k] - o, 32767 - damp);
            c[fx.comb_i[k]] = (int16_t)clamp(in + mulq15(fx.comb_lp[k], size), -32768, 32767);
            if (++fx.comb_i[k] >= REV_COMB[k])
                fx.comb_i[k] = 0;
            a += o;
            c += REV_COMB[k];
        }
        c = rev_ap;
        for (k = 0; k < 2u; k++) {
            int32_t o = c[fx.ap_i[k]];
            int32_t v = a + (o >> 1);
            c[fx.ap_i[k]] = (int16_t)clamp(v, -32768, 32767);
            a = o - a;                                  /* Freeverb: out = buf - in (o - v is a notch comb) */
            if (++fx.ap_i[k] >= REV_AP[k])
                fx.ap_i[k] = 0;
            c += REV_AP[k];
        }
        out[i] += a;
    }
}

/* SPRING (see the top), added to out */
static __attribute__((noinline)) void rev_spring(const int32_t *rev_in, int32_t *out, uint32_t n)
{
    uint32_t i, k, s = (uint32_t)song.g[G_RSIZE];
    int32_t g = 19661 + (int32_t)s * 85;                /* the loop's gain: 0.6 .. 0.93 */
    int32_t kl = 26000 - song.g[G_RDAMP] * 160;         /* its low-pass: ~9 kHz .. ~1.3 kHz */
    int32_t len = (int32_t)(1323u + ((s * 1323u) >> 7)) << 8, L, L2, L3, f, w;
    int16_t *ln = rev_comb;
    int32_t *ap = rev_u.sp;
    if (!fx.sp_size)
        fx.sp_size = len;
    fx.sp_size += clamp(len - fx.sp_size, -256, 256);   /* SIZE glides (a sample a block at most) */
    L = fx.sp_size >> 8;
    fx.sp_ph += 2u * LFO_INC[24];                       /* the wobble: a slow sine, 1.5 samples deep */
    w = (fx.sp_size >> 1) + ((osc_sine(fx.sp_ph) * 3) >> 8);   /* the far end, Q8 */
    L2 = w >> 8;
    f = w & 255;
    L3 = (L * 3) >> 2;
    for (i = 0; i < n; i++) {
        uint32_t wp = fx.sp_w, j = (wp & 3u) * (SP_N + 1u);
        int32_t x = mulq15(rev_in[i], 2580), r = ln[(wp - (uint32_t)L) & SP_MASK], p, o;
        int32_t t0 = ln[(wp - (uint32_t)L2) & SP_MASK], t1 = ln[(wp - (uint32_t)L2 - 1u) & SP_MASK];
        fx.sp_lp += mulq15(r - fx.sp_lp, kl);
        o = fx.sp_lp * g;
        x += (o + ((o >> 31) & 32767)) >> 15;           /* towards 0: a loop of floors would hold an offset */
        o = x - fx.sp_hp + fx.sp_he;                    /* the low cut, its step's remainder kept (as */
        fx.sp_he = o & 63;                              /* dc_block): no dead band to hold an offset in the loop */
        fx.sp_hp += o >> 6;
        x -= fx.sp_hp;
        p = ap[j];                                      /* the chain: ap[j + k], stage k's output 4 samples ago */
        ap[j] = x;
        for (k = 1; k <= SP_N; k++) {                   /* (lossless: bounded by the loop's input, no clamp) */
            int32_t v = (x - ap[j + k]) * SP_A;         /* towards 0, as the loop's gain: floors would feed */
            o = ap[j + k];                              /* the loop a little offset and noise for ever */
            x = ((v + ((v >> 31) & 4095)) >> 12) + p;
            p = o;
            ap[j + k] = x;
        }
        ln[wp & SP_MASK] = (int16_t)clamp(x, -32768, 32767);
        fx.sp_w = (uint16_t)(wp + 1u);
        out[i] += (t0 + (((t1 - t0) * f) >> 8)) * 4 + ln[(wp - (uint32_t)L3) & SP_MASK] * 2;
    }
}

/* HALL's helpers: m / 2^sh rounded towards zero (a product that feeds back must not floor: a loop of floors
 * holds an offset and a little noise for ever) */
static inline int32_t sh_tz(int32_t m, uint32_t sh) { return (m + ((m >> 31) & ((1 << sh) - 1))) >> sh; }
/* 2^-x, x Q16 (0 .. 16): Q15 (32768 at x = 0). 2^-x = 2^u / 2^(i + 1), u = 1 - frac(x); 2^u by a cubic (1e-4) */
static uint32_t exp2_neg(uint32_t x)
{
    uint32_t i = x >> 16, u = 32768u - ((x & 0xFFFFu) >> 1), p = 2579u;
    p = ((p * u) >> 15) + 7409u;
    p = ((p * u) >> 15) + 22780u;
    p = ((p * u) >> 15) + 32768u;
    return i < 15u ? p >> (i + 1u) : 0u;
}
/* the lines' gains for SIZE s: RT60 = 0.5 s * 2^(s / 30); a line of D samples (22.05 kHz) loses 60 dB in
 * RT60 * 22050 / D passes: g = 2^(-D * 3 log2(10) / (22050 * RT60)) = 2^(-D * 59.2 / 65536 * 2^(-s / 30)),
 * at most 0.99, over sqrt(7) (the matrix's rows have 7 entries of +-1: / sqrt(7) makes it orthogonal) */
static __attribute__((noinline)) void hall_gains(int32_t s)
{
    uint32_t q = exp2_neg((uint32_t)s * 65536u / 30u), k, g;
    for (k = 0; k < HL_NL; k++) {
        g = exp2_neg((HL_LEN[k] * 59u * q) >> 15);
        hl.g[k] = (int16_t)(((g > 32440u ? 32440u : g) * 6193u) >> 15);
    }
    hl.sz = (int16_t)(s + 1);
}

/* an allpass diffuser over x[0 .. n) from q (its next samples, no wrap): its state rounded towards zero */
static inline void hall_ap(int16_t *q, int32_t g, int32_t *x, uint32_t n)
{
    uint32_t i;
    for (i = 0; i < n; i++) {
        int32_t y = q[i], v = x[i] + sh_tz(y * g, 14);
        q[i] = (int16_t)clamp(v, -32768, 32767);
        x[i] = y - ((v * g + 8192) >> 14);
    }
}
/* a line's end over y[0 .. n) from b (no wrap; b[n] is still the line's: its mirror at the end): between b[i]
 * and b[i + 1], f / 256 of the way (rounded to the nearest: it stays between the two), times its gain g (Q14).
 * The gain's product: rounded to the nearest while the line is loud (lo 0: the tail decays as it should; a
 * truncation would make it die early, the sooner the quieter), towards zero once it is quiet (lo 1: the last
 * steps of the tail, which then ends in exact silence) */
static inline void hall_end(const int16_t *b, int32_t f, int16_t *y, uint32_t n, int32_t g, int lo)
{
    uint32_t i;
    if (lo)
        for (i = 0; i < n; i++)
            y[i] = (int16_t)sh_tz((b[i] + (((b[i + 1u] - b[i]) * f + 128) >> 8)) * g, 14);
    else
        for (i = 0; i < n; i++)
            y[i] = (int16_t)(((b[i] + (((b[i + 1u] - b[i]) * f + 128) >> 8)) * g + 8192) >> 14);
}
/* a line's end over y[0 .. n) from b (no wrap), through the low-pass (kd, Q15; the state *lp and its step's
 * remainder *le), times its gain g (rounded as hall_end's) */
static inline void hall_end_lp(const int16_t *b, int16_t *y, uint32_t n, int32_t g, int lo, int32_t *lp, int32_t *le,
                               int32_t kd)
{
    uint32_t i;
    int32_t l = *lp, r = *le, e;
    if (lo)
        for (i = 0; i < n; i++) {
            e = (b[i] - l) * kd + r, r = e & 32767, l += e >> 15;
            y[i] = (int16_t)sh_tz(l * g, 14);
        }
    else
        for (i = 0; i < n; i++) {
            e = (b[i] - l) * kd + r, r = e & 32767, l += e >> 15;
            y[i] = (int16_t)((l * g + 8192) >> 14);
        }
    *lp = l;
    *le = r;
}
/* the block's HL_NC samples of a circular buffer of len from index d in at most two runs, no wrap inside them:
 * body with s (the run's start in the block) and k (its length); d moves on */
#define HL_RUNS(d, len, k, s, body)                                                         \
    for (s = 0; s < HL_NC; s += k) {                                                        \
        k = (len) - (d) < HL_NC - s ? (len) - (d) : HL_NC - s;                              \
        body;                                                                               \
        d = (d) + k >= (len) ? 0u : (d) + k;                                                \
    }

/* HALL (see the top): a block of the send (n = CTL samples: audio.c) -> the mid added to out, the side into
 * rev_side. At half the rate (HL_NC samples) in passes over the block, each with few states (every line is
 * longer than a block: what the lines give in this block was written before it): the send, every other
 * sample, low cut, diffusers (hl.bx); the lines' ends at their drifting taps, low-passed, scaled (hl.y); the
 * outputs and the matrix; back into the lines; the outputs back to 44.1 kHz. */
#define HL_LFO ((uint32_t)(0.37 * CTL / FS * 4294967296.0))   /* the drift: 0.37 Hz (even lines), 0.74 Hz (odd) */
static __attribute__((noinline)) void rev_hall(const int32_t *rev_in, int32_t *out, uint32_t n)
{
    int16_t *b = rev_comb, *a = rev_ap;
    uint32_t i, k, s, m, d;
    int32_t kd = HL_KD(song.g[G_RDAMP]);
    int32_t xp = hl.x, hp = hl.hp, he = hl.he, mp = hl.m, sp = hl.s;
    (void)n;
    if (hl.sz != song.g[G_RSIZE] + 1)
        hall_gains(song.g[G_RSIZE]);
    for (i = 0; i < HL_NC; i++) {
        int32_t x = (xp + 2 * rev_in[2u * i] + rev_in[2u * i + 1u]) >> 2, v;   /* every other sample, 1 2 1 */
        xp = rev_in[2u * i + 1u];
        x = mulq15(clamp(x, -262143, 262143), 2580);    /* (ROOM's level) */
        v = x - hp + he;                                /* the low cut, its step's remainder kept */
        he = v & 31;
        hp += v >> 5;
        hl.bx[i] = x - hp;
    }
    hl.x = xp, hl.hp = hp, hl.he = he;
    for (k = 0; k < HL_NAP; k++) {                      /* the diffusers */
        d = hl.d[k];
        HL_RUNS(d, HL_AP[k], m, s, hall_ap(a + d, HL_APG[k], hl.bx + s, m));
        hl.d[k] = (uint16_t)d;
        a += HL_AP[k];
    }
    hl.ph += HL_LFO;
    for (k = 0; k < HL_NL; k++) {                       /* the lines' ends */
        int32_t g = hl.g[k], f = 0, lo;
        if ((HL_LPM >> k) & 1u)
            d = hl.i[k];                                /* (low-passed: the line's end) */
        else {                                          /* (drifting: HL_MOD + 2 +- HL_MOD samples short of it) */
            uint32_t r = (uint32_t)(((HL_MOD + 2) << 8) +
                                    ((osc_sine(hl.ph * (1u + (k & 1u)) + k * 0x2C000000u) * HL_MOD) >> 7));
            f = (int32_t)(r & 255u);
            d = hl.i[k] + (r >> 8);
            d = d >= HL_LEN[k] ? d - HL_LEN[k] : d;
        }
        s = d + HL_LEN[k] / 2u;                         /* quiet? (two samples half a line apart) */
        s = s >= HL_LEN[k] ? s - HL_LEN[k] : s;
        lo = (b[d] < 0 ? -b[d] : b[d]) + (b[s] < 0 ? -b[s] : b[s]) < HL_LOUD;
        if ((HL_LPM >> k) & 1u) {
            HL_RUNS(d, HL_LEN[k], m, s, hall_end_lp(b + d, hl.y[k] + s, m, g, lo, &hl.lp[k], &hl.le[k], kd));
        } else {
            HL_RUNS(d, HL_LEN[k], m, s, hall_end(b + d, f, hl.y[k] + s, m, g, lo));
        }
        b += HL_LEN[k] + 1u;
    }
    for (i = 0; i < HL_NC; i++) {
        int32_t y0 = hl.y[0][i], y1 = hl.y[1][i], y2 = hl.y[2][i], y3 = hl.y[3][i];
        int32_t y4 = hl.y[4][i], y5 = hl.y[5][i], y6 = hl.y[6][i], y7 = hl.y[7][i], x = hl.bx[i];
        int32_t t, p0, p1, p2, p3, p4, p5, p6;
        hl.l[i] = y0 + y3 + y4 - y7;                    /* the outputs */
        hl.r[i] = y1 + y2 + y5 + y6;
        /* the matrix: C = [0 1; -1 Q], Q (7 x 7) = chi(j - i), the quadratic character mod 7 (+1 at distances
         * 1 2 4, -1 at 3 5 6): row 1 + i of Q y = 2 (the three at +1) - (the sum of the 7) + y_1+i */
        t = y1 + y2 + y3 + y4 + y5 + y6 + y7;
        p0 = y2 + y3 + y5, p1 = y3 + y4 + y6, p2 = y4 + y5 + y7, p3 = y5 + y6 + y1;
        p4 = y6 + y7 + y2, p5 = y7 + y1 + y3, p6 = y1 + y2 + y4;
        y0 += t;
        hl.y[0][i] = (int16_t)clamp(t + x, -32768, 32767);   /* (+ the send: signs spread over the rows) */
        hl.y[1][i] = (int16_t)clamp(2 * p0 + y1 - y0 + x, -32768, 32767);
        hl.y[2][i] = (int16_t)clamp(2 * p1 + y2 - y0 + x, -32768, 32767);
        hl.y[3][i] = (int16_t)clamp(2 * p2 + y3 - y0 + x, -32768, 32767);
        hl.y[4][i] = (int16_t)clamp(2 * p3 + y4 - y0 + x, -32768, 32767);
        hl.y[5][i] = (int16_t)clamp(2 * p4 + y5 - y0 + x, -32768, 32767);
        hl.y[6][i] = (int16_t)clamp(2 * p5 + y6 - y0 + x, -32768, 32767);
        hl.y[7][i] = (int16_t)clamp(2 * p6 + y7 - y0 - x, -32768, 32767);
    }
    b = rev_comb;
    for (k = 0; k < HL_NL; k++) {                       /* back into the lines (and the mirror after a wrap) */
        d = hl.i[k];
        HL_RUNS(d, HL_LEN[k], m, s, for (i = 0; i < m; i++) b[d + i] = hl.y[k][s + i]; if (!d) b[HL_LEN[k]] = b[0]);
        hl.i[k] = (uint16_t)d;
        b += HL_LEN[k] + 1u;
    }
    for (i = 0; i < HL_NC; i++) {                       /* back to 44.1 kHz, between samples */
        int32_t mm = (hl.l[i] + hl.r[i]) * HL_OUT, ss = (hl.l[i] - hl.r[i]) * HL_OUT;
        out[2u * i] += (mp + mm) >> 1;
        out[2u * i + 1u] += mm;
        rev_side[2u * i] = (sp + ss) >> 1;
        rev_side[2u * i + 1u] = ss;
        mp = mm;
        sp = ss;
    }
    hl.m = mp, hl.s = sp;
    hl.side = 1;
}

/* the reverb's buffers and states to silence (the model changed) */
static void rev_clear(void)
{
    uint32_t i;
    for (i = 0; i < sizeof rev_comb / 2u; i++)
        rev_comb[i] = 0;
    for (i = 0; i < sizeof rev_u.ap / 2u; i++)          /* (int16: 997 of them, an odd count the int32 view misses one of) */
        rev_u.ap[i] = 0;
    for (i = 0; i < 4u; i++)
        fx.comb_lp[i] = 0;
    for (i = 0; i < HL_NL; i++)
        hl.lp[i] = hl.le[i] = 0;
    fx.sp_lp = fx.sp_hp = fx.sp_he = 0;
    hl.x = hl.m = hl.s = hl.hp = hl.he = 0;
#if FELUCCA_UNLEASHED
#if RV_FULL_44K
    memset(rv_vn_buf, 0, sizeof rv_vn_buf);
    rv_vn_w = 0u;
    rv_lc_hp = rv_lc_he = 0;
#endif
    rev_ul_clear();
#endif
}

#if FELUCCA_CPU2
/* the dry mix and the sends, as each core adds its parts into them (after Jangada: mx[1] is the second core's,
 * mix_block), and a part's own block (b; mx[0].b also the fade of a reverb model change, after the parts) */
typedef struct {
    int32_t l[CTL], r[CTL], c[CTL], d[CTL], v[CTL], b[CTL];
#if FELUCCA_UNLEASHED && !defined(__PI32V2__)
    float fl[CTL], fr[CTL], fc[CTL], fd[CTL], fv[CTL];
#endif
} mixsum_t;
static mixsum_t mx[MC_PART_SLOTS];
#define mix_l (mx[0].l)
#define mix_r (mx[0].r)
#define send_c (mx[0].c)
#define send_d (mx[0].d)
#define send_r (mx[0].v)
#define part_buf (mx[0].b)
#define SM_DECL , mixsum_t *sm                          /* mix_part / mix_spread: the sums they add into */
#define SM_ARG(x) , (x)
#define SM(f) (sm->f)
#else
/* one core: the arrays of 1.6, the same code (SM(l) = mix_l, ...; send_c .. mix_r are declared below) */
static int32_t part_buf[CTL];                            /* a part's block (mix_part); the fade of a model change */
#define SM_DECL
#define SM_ARG(x)
#define SM(f) SM1_##f
#define SM1_l mix_l
#define SM1_r mix_r
#define SM1_c send_c
#define SM1_d send_d
#define SM1_v send_r
#define SM1_b part_buf
#if FELUCCA_UNLEASHED && !defined(__PI32V2__)
#define SM1_fl ul_mix_f_l
#define SM1_fr ul_mix_f_r
#define SM1_fc ul_send_f_c
#define SM1_fd ul_send_f_d
#define SM1_fv ul_send_f_v
#endif
#endif

#if FELUCCA_UNLEASHED && !defined(__PI32V2__)
static float ul_bus_frac_l[CTL], ul_bus_frac_r[CTL];
static uint8_t ul_bus_f32_active;
static float ul_trk_f32_l[NTRK][CTL], ul_trk_f32_r[NTRK][CTL];
static float ul_trk_f32_c[NTRK][CTL], ul_trk_f32_d[NTRK][CTL], ul_trk_f32_v[NTRK][CTL];
static float ul_trk_f32_m[NTRK][CTL];
static uint8_t ul_trk_f32_on[NTRK], ul_trk_f32_m_on[NTRK];
static float ul_mix_f_l[CTL], ul_mix_f_r[CTL];
static float ul_send_f_c[CTL], ul_send_f_d[CTL], ul_send_f_v[CTL];
static uint8_t ul_send_f_c_on, ul_send_f_d_on, ul_send_f_v_on;
static float ul_bus_f32_l[CTL], ul_bus_f32_r[CTL];
static uint8_t ul_bus_f32_wet_on;
static float ul_re201_f32[CTL];

#ifdef UNLEASHED_UL_AMBI_VBAP_H
static void ul_fx_proj_rev_hoa2(const float *rm_f, const float *rs_f, uint32_t n, uint32_t ch_slot)
{
    static float ap_z1[3], ap_z2[3];
    uint32_t s_i = ch_slot < 3u ? ch_slot : 0u;
    uint32_t i;
    for (i = 0u; i < n && i < UL_FOA_BUS_MAX; i++) {
        float m = rm_f[i], s = rs_f[i];
        float qm = -0.55f * m + ap_z1[s_i];
        ap_z1[s_i] = m + 0.55f * qm;
        float qs = 0.55f * s + ap_z2[s_i];
        ap_z2[s_i] = s - 0.55f * qs;
        float fw = (m + s + qm + qs) * 0.35355339f * 0.25f;
        float fy = (m - s + qm - qs) * 0.35355339f * 0.25f;
        float fz = (m + s - qm - qs) * 0.35355339f * 0.25f;
        float fx = (m - s - qm + qs) * 0.35355339f * 0.25f;
        ul_foa_bus[0][i] += fw;
        ul_foa_bus[1][i] += fy;
        ul_foa_bus[2][i] += fz;
        ul_foa_bus[3][i] += fx;
        ul_hoa2_bus[0][i] += fw;
        ul_hoa2_bus[1][i] += fy;
        ul_hoa2_bus[2][i] += fz;
        ul_hoa2_bus[3][i] += fx;
        ul_hoa2_bus[4][i] += (qm - qs) * 0.125f;
        ul_hoa2_bus[5][i] += (m - qm) * 0.125f;
        ul_hoa2_bus[6][i] += (s - qs) * 0.125f;
        ul_hoa2_bus[7][i] += (m + qm) * 0.125f;
        ul_hoa2_bus[8][i] += (s + qs) * 0.125f;
    }
}
#endif

static int ul_fx_run_hook_rev(int32_t rt, const int32_t *rev_in, float *rm_f, float *rs_f, uint32_t n)
{
    float in_f[CTL];
    uint32_t i;
    if (n > CTL)
        n = CTL;
    if ((rt == 2 || rt == 3 || rt == 4) && ul_w3_hooks.fdn_rev_f32) {
        float sz01 = (float)clamp(song.g[G_RSIZE], 0, 127) * (1.0f / 127.0f);
        float dp01 = (float)clamp(song.g[G_RDAMP], 0, 127) * (1.0f / 127.0f);
        uint32_t fdn_mode = (rt == 3) ? 1u : 0u; /* 2 HALL & 4 FDN8 -> 0u (clean Hall), 3 PLATE -> 1u (clean Plate); SHIMR (6) -> 2u & CLOUD (8) -> 3u stay in rev_qg */
        float mod = (rt == 3) ? 0.35f : (0.50f + (song.g[G_RSIZE] > 90 ? (float)(song.g[G_RSIZE] - 90) * (0.30f / 37.0f) : 0.0f));
        float pre_ms = (rt == 4 && song.g[G_RSIZE] > 90) ? ((float)(song.g[G_RSIZE] - 90) * (10.0f / 37.0f)) : 0.0f;
        for (i = 0u; i < n; i++) {
            in_f[i] = ul_send_f_v_on ? ul_send_f_v[i] : ((float)rev_in[i] * (1.0f / 32768.0f));
            rm_f[i] = 0.0f;
            rs_f[i] = 0.0f;
        }
        ul_w3_hooks.fdn_rev_f32(fdn_mode, in_f, rm_f, rs_f, n, sz01, dp01, mod, sz01, pre_ms);
#ifdef UNLEASHED_UL_AMBI_VBAP_H
        ul_fx_proj_rev_hoa2(rm_f, rs_f, n, 0u);
#endif
        return 1;
    }
    if (rt >= 9 && rt <= 12 && ul_w3_hooks.cld_f32) {
        int32_t mode = rt - 9;
        float fsz = (float)clamp(song.g[G_RSIZE], 0, 127) * (1.0f / 127.0f);
        float fdp = (float)clamp(song.g[G_RDAMP], 0, 127) * (1.0f / 127.0f);
        float fpos, fdens, fpitch, pos, size, texture, fb, rv;
        mifx_ensure_defaults();
        fpos = (float)mifx.pos * (1.0f / 127.0f);
        fdens = (float)mifx.dens * (1.0f / 127.0f);
        fpitch = (float)mifx.pitch;
        pos = (mode == 1) ? (0.16f + fpos * 0.70f) : (mode == 2) ? (0.20f + fpos * 0.75f) : fpos;
        size = 0.18f + fsz * 0.78f;
        texture = (mode == 1 || mode == 2) ? (0.50f - fdp * 0.36f) : (0.15f + (1.0f - fdp) * 0.80f);
        fb = (mode == 1 || mode == 2) ? (0.48f + fsz * 0.36f) : (0.16f + fsz * 0.56f);
        rv = 0.24f + fsz * 0.62f;
        for (i = 0u; i < n; i++) {
            in_f[i] = ul_send_f_v_on ? ul_send_f_v[i] : ((float)rev_in[i] * (1.0f / 32768.0f));
            rm_f[i] = 0.0f;
            rs_f[i] = 0.0f;
        }
        ul_w3_hooks.cld_f32(mode, in_f, rm_f, rs_f, n, pos, size, fpitch, fdens, texture, fb, rv, (int32_t)mifx.freeze);
#ifdef UNLEASHED_UL_AMBI_VBAP_H
        ul_fx_proj_rev_hoa2(rm_f, rs_f, n, 1u);
#endif
        return 1;
    }
    if (rt >= 13 && rt <= 16 && ul_w3_hooks.bds_f32) {
        int32_t media = rt - 13;
        int32_t sz = clamp(song.g[G_RSIZE], 0, 127);
        float fsz = (float)sz * (1.0f / 127.0f);
        float fdp = (float)clamp(song.g[G_RDAMP], 0, 127) * (1.0f / 127.0f);
        float fpos, fpitch, tpos, bdens, size, shape, fb, rv, spread;
        mifx_ensure_defaults();
        fpos = (float)mifx.pos * (1.0f / 127.0f);
        fpitch = (float)mifx.pitch;
        tpos = fpos * fpos;
        bdens = (mifx.dens < 64u)
                    ? (0.36f - ((float)mifx.dens / 63.0f) * 0.32f)
                    : (0.66f + ((float)(mifx.dens - 64u) / 63.0f) * 0.32f);
        size = (sz >= 127) ? 1.0f : (0.18f + fsz * 0.72f);
        shape = 0.20f + (1.0f - fdp) * 0.65f;
        fb = 0.18f + fsz * 0.56f;
        rv = 0.24f + fsz * 0.65f;
        spread = 0.30f + (1.0f - fdp) * 0.50f;
        for (i = 0u; i < n; i++) {
            in_f[i] = ul_send_f_v_on ? ul_send_f_v[i] : ((float)rev_in[i] * (1.0f / 32768.0f));
            rm_f[i] = 0.0f;
            rs_f[i] = 0.0f;
        }
        ul_w3_hooks.bds_f32(media, in_f, rm_f, rs_f, n, tpos, size, shape, fpitch, bdens, fb, rv, spread, (int32_t)mifx.freeze);
#ifdef UNLEASHED_UL_AMBI_VBAP_H
        ul_fx_proj_rev_hoa2(rm_f, rs_f, n, 2u);
#endif
        return 1;
    }
    return 0;
}
#endif

/* the model changed (to rt): the old one's block fades out (HALL's stereo difference with it), its buffers are
 * cleared, the new one starts from silence */
static __attribute__((noinline)) void rev_switch(const int32_t *rev_in, int32_t *wet, uint32_t n, int32_t rt)
{
    int32_t *t = part_buf, g = 65536, d = 65536 / (int32_t)n;
    uint32_t i;
    for (i = 0; i < n; i++)
        t[i] = 0;
#if FELUCCA_UNLEASHED
    {
#if !defined(__PI32V2__)
        float rm_f[CTL], rs_f[CTL];
        if (ul_fx_run_hook_rev(fx.rtype, rev_in, rm_f, rs_f, n)) {
            for (i = 0; i < n; i++) {
                t[i] = (int32_t)lrintf(rm_f[i] * 32768.0f);
                rev_side[i] = (int32_t)lrintf(rs_f[i] * 32768.0f);
            }
            hl.side = 1;
        } else
#endif
        if (fx.rtype >= 3u) {
#if !defined(__PI32V2__)
            if (fx.rtype == 3u || fx.rtype == 4u)
                rv_alt_run_44k(fx.rtype, rev_in, t, rev_side, n);
            else
#endif
                rev_ul_run(fx.rtype, rev_in, t, rev_side, n);
            hl.side = 1;
        } else if (fx.rtype == 2u)
            rev_hall(rev_in, t, n);
        else if (fx.rtype)
            rev_spring(rev_in, t, n);
        else
            rev_room(rev_in, t, n);
    }
#else
    if (fx.rtype == 2u)
        rev_hall(rev_in, t, n);
    else if (fx.rtype)
        rev_spring(rev_in, t, n);
    else
        rev_room(rev_in, t, n);
#endif
    for (i = 0; i < n; i++, g -= d) {
        wet[i] += mulq16(t[i], (uint32_t)g);
        rev_side[i] = mulq16(rev_side[i], (uint32_t)g);   /* (HALL only: hl.side set) */
    }
    rev_clear();
    fx.rtype = (uint8_t)rt;
}

#if FELUCCA_UNLEASHED
#include "unleashed/duell_fx.c"
#include "unleashed/duell_perf.c"

static uint32_t re201_flt_ph;
#if !defined(__PI32V2__)
static __attribute__((noinline)) void ul_re201_echo_block(const int32_t *dly_in, const float *dly_in_f, int32_t *wet,
                                                          uint32_t n, uint32_t dl, int32_t fb, int32_t col,
                                                          int32_t dmix, uint32_t mode)
#else
static __attribute__((noinline)) void ul_re201_echo_block(const int32_t *dly_in, int32_t *wet, uint32_t n,
                                                          uint32_t dl, int32_t fb, int32_t col, int32_t dmix,
                                                          uint32_t mode)
#endif
{
    uint32_t taps[UL_RE201_NHEADS];
    float gains[UL_RE201_NHEADS];
    uint32_t i, h;
#if !defined(__PI32V2__)
    float col_f = (float)col * (1.0f / 32768.0f);
    float fb_f = (float)fb * (1.0f / 32768.0f);
    float dmix_f = (float)dmix * (1.0f / 32768.0f);
#endif
    ul_re201_tap_curve(mode, dl, DLY_LEN - 64u, taps, gains);
    for (i = 0; i < n; i++) {
        float flt = ul_re201_flutter_offset(&re201_flt_ph, 0.35f, (float)FS);
        int32_t flt_q8 = (int32_t)(flt * 256.0f);
        float sum = 0.0f;
#if !defined(__PI32V2__)
        float sum_f = 0.0f;
        float uf;
#endif
        int32_t x, u;
        for (h = 0; h < UL_RE201_NHEADS; h++) {
            if (gains[h] > 0.0f) {
                int32_t d_q8 = (int32_t)(taps[h] << 8) + flt_q8;
                uint32_t di = (uint32_t)(d_q8 < 512 ? 512 : d_q8) >> 8;
                int32_t fr = d_q8 & 255;
                if (di > DLY_LEN - 4u) di = DLY_LEN - 4u;
                sum += gains[h] * (float)hermite4_q15(
                    fr << 7,
                    dly_buf[(fx.dly_w - di + 1u) & (DLY_LEN - 1u)],
                    dly_buf[(fx.dly_w - di) & (DLY_LEN - 1u)],
                    dly_buf[(fx.dly_w - di - 1u) & (DLY_LEN - 1u)],
                    dly_buf[(fx.dly_w - di - 2u) & (DLY_LEN - 1u)]);
#if !defined(__PI32V2__)
                sum_f += gains[h] * ul_hermite4_f32(
                    (float)fr * (1.0f / 256.0f),
                    ul_dly_buf_f32[(fx.dly_w - di + 1u) & (DLY_LEN - 1u)],
                    ul_dly_buf_f32[(fx.dly_w - di) & (DLY_LEN - 1u)],
                    ul_dly_buf_f32[(fx.dly_w - di - 1u) & (DLY_LEN - 1u)],
                    ul_dly_buf_f32[(fx.dly_w - di - 2u) & (DLY_LEN - 1u)]);
#endif
            }
        }
        x = (int32_t)sum;
        fx.dly_lp += mulq15(x - fx.dly_lp, col);
        u = (dly_in[i] >> 1) + mulq15(fx.dly_lp, fb);
        dly_buf[fx.dly_w & (DLY_LEN - 1u)] =
            (int16_t)clamp((int32_t)(ul_re201_tape_sat((float)u * (1.0f / 32768.0f)) * 32767.0f), -32767, 32767);
#if !defined(__PI32V2__)
        ul_dly_lp_f32 += (sum_f - ul_dly_lp_f32) * col_f;
        uf = ((dly_in_f ? dly_in_f[i] : ((float)dly_in[i] * (1.0f / 32768.0f))) * 0.5f) + ul_dly_lp_f32 * fb_f;
        ul_dly_buf_f32[fx.dly_w & (DLY_LEN - 1u)] = ul_re201_tape_sat(uf);
        ul_re201_f32[i] = sum_f * 2.0f * dmix_f;
#endif
        fx.dly_w++;
        wet[i] += mulq15(x << 1, dmix);
    }
}

static inline void ul_side_mix_lr(const int32_t *side, int32_t *sm_l, int32_t *sm_r,
                                  uint32_t n, int32_t lvl, int32_t gl, int32_t gr)
{
    uint32_t i;
    for (i = 0; i < n; i++) {
        int32_t y = ((side[i] >> 2) * lvl) >> 10;
        if (ul_duck_gain < 32768)
            y = mulq15(y, ul_duck_gain);
        sm_l[i] += (y * gl) >> 12;
        sm_r[i] -= (y * gr) >> 12;
    }
}
#endif

/* process the three buses for one block; sends in, wet stereo-equal out */
static void fx_buses(const int32_t *cho_in, const int32_t *dly_in, const int32_t *rev_in, int32_t *wet,
                     uint32_t n)
{
    uint32_t i, dl = delay_samples();
    int32_t fb = song.g[G_DFDBK] * 230, col = 2000 + song.g[G_DCOLOR] * 240;
    int32_t dmix = song.g[G_DMIX] * 258;
    int32_t cdepth = song.g[G_CDEPTH] * 6, rt;
    uint32_t cinc = LFO_INC[song.g[G_CRATE] & 127] / CTL;
#if FELUCCA_UNLEASHED
    int32_t pre_rev[CTL];
    int32_t dly_eff[CTL], rev_eff[CTL];
    uint8_t c2d = ul_fx_route.cho_to_dly, d2r = ul_fx_route.dly_to_rev;
    if (c2d) {
        int32_t g_c2d = (int32_t)c2d * 258;
        for (i = 0; i < n; i++) dly_eff[i] = clamp(dly_in[i] + mulq15(cho_in[i], g_c2d), -32767, 32767);
        dly_in = dly_eff;
    }
    if (d2r) {
        int32_t g_d2r = (int32_t)d2r * 258;
        for (i = 0; i < n; i++) rev_eff[i] = clamp(rev_in[i] + mulq15(dly_in[i], g_d2r), -32767, 32767);
        rev_in = rev_eff;
    }
#if !defined(__PI32V2__)
    float wet_f32_m[CTL], rm_f_bus[CTL], rs_f_bus[CTL];
    float cho_in_f[CTL], dly_in_f[CTL];
    float fb_f, col_f, dmix_f;
    int32_t wet_pre_bus[CTL];
    if (fx.dly_w < ul_dly_w_prev)
        ul_f32_dly_reset();
    if (fx.cho_w < ul_cho_w_prev)
        ul_f32_cho_reset();
    for (i = 0; i < n; i++) {
        wet_f32_m[i] = 0.0f;
        rm_f_bus[i] = 0.0f;
        rs_f_bus[i] = 0.0f;
        cho_in_f[i] = ul_send_f_c_on ? ul_send_f_c[i] : ((float)cho_in[i] * (1.0f / 32768.0f));
        dly_in_f[i] = (ul_send_f_d_on ? ul_send_f_d[i] : ((float)dly_in[i] * (1.0f / 32768.0f)))
                    + (c2d ? (cho_in_f[i] * ((float)c2d * (1.0f / 127.0f))) : 0.0f);
        if (d2r)
            ul_send_f_v[i] = (ul_send_f_v_on ? ul_send_f_v[i] : ((float)rev_in[i] * (1.0f / 32768.0f)))
                           + (dly_in_f[i] * ((float)d2r * (1.0f / 127.0f)));
    }
    if (d2r) ul_send_f_v_on = 1u;
    ul_bus_f32_wet_on = 0u;
#endif
#endif
    if (pf.ew1 && fb < THR_FB)
        fb += mulq16(THR_FB - fb, (uint32_t)pf.ew1 << 1);   /* ECHO THROW (perform.c): more feedback while held, 0.7
                                                             * at most (the loop's gain below 1: it never runs away) */
#if FELUCCA_UNLEASHED && !defined(__PI32V2__)
    fb_f = (float)fb * (1.0f / 32768.0f);
    col_f = (float)col * (1.0f / 32768.0f);
    dmix_f = (float)dmix * (1.0f / 32768.0f);
#endif
#if FELUCCA_UNLEASHED
    qgd.has_side = 0;
    duell_bbd.has_side = 0;
    if (song.g[G_MIDI] != 0 || ul_ext.dly_ev != 0 || ul_ext.duell_rsv[0] != 0) {
        if (ul_ext.bbd_on) {
            duell_bbd_block(cho_in, wet, n, cdepth, cinc, 0);
#if !defined(__PI32V2__)
            for (i = 0; i < n; i++)
                wet_f32_m[i] = (float)wet[i] * (1.0f / 32768.0f);
#endif
        } else {
            for (i = 0; i < n; i++) {
                int32_t r;
                uint32_t ri;
                int32_t f, y0, c0, c1, y3;
                cho_buf[fx.cho_w & (CHO_LEN - 1u)] = (int16_t)clamp(soft_knee(cho_in[i] >> 1, 16384), -32767, 32767);
#if !defined(__PI32V2__)
                ul_cho_buf_f32[fx.cho_w & (CHO_LEN - 1u)] = ul_soft_knee_f32(cho_in_f[i] * 0.5f, 0.90f);
#endif
                fx.cho_ph += cinc;
                r = (400 << 8) + ((osc_sine(fx.cho_ph) + 32768) * cdepth >> 8);
                ri = (uint32_t)r >> 8;
                if (ri < 2u) ri = 2u;
                if (ri > CHO_LEN - 4u) ri = CHO_LEN - 4u;
                f = r & 255;
                y0 = cho_buf[(fx.cho_w - ri + 1u) & (CHO_LEN - 1u)];
                c0 = cho_buf[(fx.cho_w - ri) & (CHO_LEN - 1u)];
                c1 = cho_buf[(fx.cho_w - ri - 1u) & (CHO_LEN - 1u)];
                y3 = cho_buf[(fx.cho_w - ri - 2u) & (CHO_LEN - 1u)];
                wet[i] = hermite4_q15(f << 7, y0, c0, c1, y3) << 1;
#if !defined(__PI32V2__)
                wet_f32_m[i] = ul_hermite4_f32(
                    (float)f * (1.0f / 256.0f),
                    ul_cho_buf_f32[(fx.cho_w - ri + 1u) & (CHO_LEN - 1u)],
                    ul_cho_buf_f32[(fx.cho_w - ri) & (CHO_LEN - 1u)],
                    ul_cho_buf_f32[(fx.cho_w - ri - 1u) & (CHO_LEN - 1u)],
                    ul_cho_buf_f32[(fx.cho_w - ri - 2u) & (CHO_LEN - 1u)]) * 2.0f;
#endif
                fx.cho_w++;
            }
        }
        if (ul_ext.duell_rsv[0] != 0 && song.g[G_MIDI] == 0 && ul_ext.dly_ev == 0) {
#if !defined(__PI32V2__)
            ul_re201_echo_block(dly_in, dly_in_f, wet, n, dl, fb, col, dmix, (uint32_t)(ul_ext.duell_rsv[0] - 1u));
            for (i = 0; i < n; i++)
                wet_f32_m[i] += ul_re201_f32[i];
#else
            ul_re201_echo_block(dly_in, wet, n, dl, fb, col, dmix, (uint32_t)(ul_ext.duell_rsv[0] - 1u));
#endif
        } else {
#if !defined(__PI32V2__)
            for (i = 0; i < n; i++)
                wet_pre_bus[i] = wet[i];
#endif
            qgd_block(dly_in, wet, n, dl, fb, col, dmix);
#if !defined(__PI32V2__)
            for (i = 0; i < n; i++)
                wet_f32_m[i] += (float)(wet[i] - wet_pre_bus[i]) * (1.0f / 32768.0f);
#endif
        }
    } else if (ul_ext.bbd_on) {
        duell_bbd_block(cho_in, wet, n, cdepth, cinc, 0);
        for (i = 0; i < n; i++) {
            int32_t x = dly_buf[(fx.dly_w - dl) & (DLY_LEN - 1u)];
            fx.dly_lp += mulq15(x - fx.dly_lp, col);
            dly_buf[fx.dly_w & (DLY_LEN - 1u)] =
                (int16_t)clamp(soft_knee((dly_in[i] >> 1) + mulq15(fx.dly_lp, fb), 16384), -32767, 32767);
#if !defined(__PI32V2__)
            {
                float xf = ul_dly_buf_f32[(fx.dly_w - dl) & (DLY_LEN - 1u)];
                ul_dly_lp_f32 += (xf - ul_dly_lp_f32) * col_f;
                ul_dly_buf_f32[fx.dly_w & (DLY_LEN - 1u)] = ul_soft_knee_f32((dly_in_f[i] * 0.5f) + ul_dly_lp_f32 * fb_f, 0.90f);
                wet_f32_m[i] = ((float)wet[i] * (1.0f / 32768.0f)) + (xf * 2.0f) * dmix_f;
            }
#endif
            fx.dly_w++;
            wet[i] += mulq15(x << 1, dmix);
        }
    } else
#endif
    for (i = 0; i < n; i++) {
        int32_t y = 0, x, r, cho_y;
#if FELUCCA_UNLEASHED && !defined(__PI32V2__)
        float cho_yf = 0.0f, xf_d;
#endif
        /* chorus: modulated short delay, 5..15 ms */
        cho_buf[fx.cho_w & (CHO_LEN - 1u)] = (int16_t)clamp(cho_in[i] >> 1, -32768, 32767);
#if FELUCCA_UNLEASHED && !defined(__PI32V2__)
        ul_cho_buf_f32[fx.cho_w & (CHO_LEN - 1u)] = ul_soft_knee_f32(cho_in_f[i] * 0.5f, 1.0f);
#endif
        fx.cho_ph += cinc;
        r = (400 << 8) + ((osc_sine(fx.cho_ph) + 32768) * cdepth >> 8);   /* Q8 delay: read between samples */
        {
            uint32_t ri = (uint32_t)r >> 8;
            int32_t f = r & 255;
            if (ri < 2u) ri = 2u;
            if (ri > CHO_LEN - 4u) ri = CHO_LEN - 4u;
            cho_y = hermite4_q15(f << 7,
                                 cho_buf[(fx.cho_w - ri + 1u) & (CHO_LEN - 1u)],
                                 cho_buf[(fx.cho_w - ri) & (CHO_LEN - 1u)],
                                 cho_buf[(fx.cho_w - ri - 1u) & (CHO_LEN - 1u)],
                                 cho_buf[(fx.cho_w - ri - 2u) & (CHO_LEN - 1u)]) << 1;
            y += cho_y;
#if FELUCCA_UNLEASHED && !defined(__PI32V2__)
            cho_yf = ul_hermite4_f32(
                (float)f * (1.0f / 256.0f),
                ul_cho_buf_f32[(fx.cho_w - ri + 1u) & (CHO_LEN - 1u)],
                ul_cho_buf_f32[(fx.cho_w - ri) & (CHO_LEN - 1u)],
                ul_cho_buf_f32[(fx.cho_w - ri - 1u) & (CHO_LEN - 1u)],
                ul_cho_buf_f32[(fx.cho_w - ri - 2u) & (CHO_LEN - 1u)]) * 2.0f;
#endif
        }
        fx.cho_w++;
        /* delay with a low-passed feedback */
        x = dly_buf[(fx.dly_w - dl) & (DLY_LEN - 1u)];
        fx.dly_lp += mulq15(x - fx.dly_lp, col);
        dly_buf[fx.dly_w & (DLY_LEN - 1u)] =
            (int16_t)clamp(soft_knee((dly_in[i] >> 1) + mulq15(fx.dly_lp, fb), 16384), -32767, 32767);
#if FELUCCA_UNLEASHED && !defined(__PI32V2__)
        xf_d = ul_dly_buf_f32[(fx.dly_w - dl) & (DLY_LEN - 1u)];
        ul_dly_lp_f32 += (xf_d - ul_dly_lp_f32) * col_f;
        ul_dly_buf_f32[fx.dly_w & (DLY_LEN - 1u)] = ul_soft_knee_f32((dly_in_f[i] * 0.5f) + ul_dly_lp_f32 * fb_f, 0.90f);
        wet_f32_m[i] = cho_yf + (xf_d * 2.0f) * dmix_f;
#endif
        fx.dly_w++;
        y += mulq15(x << 1, dmix);
        wet[i] = y;
    }
    rt = song.g[G_RTYPE];
#if FELUCCA_UNLEASHED
    rt = rt >= 0 && rt <= 16 ? rt : 0;
#else
    rt = rt == 1 || rt == 2 ? rt : 0;
#endif
    hl.side = 0;
#if FELUCCA_UNLEASHED
    afb_ensure_defaults();
    if (ul_ext.rev_locut) {
        for (i = 0; i < n; i++)
            pre_rev[i] = wet[i];
    }
    if ((afb_cfg.on && afb_cfg.amt) || afb.active) {
        for (i = 0; i < n; i++)
            afb_pre[i] = wet[i];
    }
#if !defined(__PI32V2__)
    ul_bus_f32_active = 0u;
    for (i = 0; i < n; i++) {
        ul_bus_frac_l[i] = 0.0f;
        ul_bus_frac_r[i] = 0.0f;
        wet_pre_bus[i] = wet[i];
    }
#endif
#endif
    if (rt != fx.rtype)
        rev_switch(rev_in, wet, n, rt);
#if FELUCCA_UNLEASHED
#if !defined(__PI32V2__)
    else {
        if (ul_fx_run_hook_rev(rt, rev_in, rm_f_bus, rs_f_bus, n)) {
            hl.side = 1;
            if (ul_ext.rev_locut)
                duell_rev_locut_apply_f32(rm_f_bus, rs_f_bus, n);
            else
                duell_rlc.svf_m = duell_rlc.svf_s = 0.0f;
            for (i = 0; i < n; i++) {
                int32_t rm_q = (int32_t)lrintf(rm_f_bus[i] * 32768.0f);
                int32_t rs_q = (int32_t)lrintf(rs_f_bus[i] * 32768.0f);
                wet[i] += rm_q;
                rev_side[i] = rs_q;
                ul_bus_frac_l[i] = (rm_f_bus[i] + rs_f_bus[i]) - (float)(rm_q + rs_q) * (1.0f / 32768.0f);
                ul_bus_frac_r[i] = (rm_f_bus[i] - rs_f_bus[i]) - (float)(rm_q - rs_q) * (1.0f / 32768.0f);
            }
            ul_bus_f32_active = 1u;
        } else if (rt >= 3) {
            if (rt == 3 || rt == 4)
                rv_alt_run_44k(rt, rev_in, wet, rev_side, n);
            else
                rev_ul_run(rt, rev_in, wet, rev_side, n);
            hl.side = 1;
        } else if (rt == 2)
            rev_hall(rev_in, wet, n);
        else if (rt)
            rev_spring(rev_in, wet, n);
        else
            rev_room(rev_in, wet, n);
    }
#else
    else if (rt >= 3) {
        rev_ul_run(rt, rev_in, wet, rev_side, n);
        hl.side = 1;
    }
    else if (rt == 2)
        rev_hall(rev_in, wet, n);
    else if (rt)
        rev_spring(rev_in, wet, n);
    else
        rev_room(rev_in, wet, n);
#endif
#else
    else if (rt == 2)
        rev_hall(rev_in, wet, n);
    else if (rt)
        rev_spring(rev_in, wet, n);
    else
        rev_room(rev_in, wet, n);
#endif
#if FELUCCA_UNLEASHED
    if ((afb_cfg.on && afb_cfg.amt) || afb.active || afb.clearing) {
        uint8_t had_side = hl.side;
#if !defined(__PI32V2__)
        int32_t wet_pre_afb[CTL], rs_pre_afb[CTL];
        for (i = 0; i < n; i++) {
            wet_pre_afb[i] = wet[i];
            rs_pre_afb[i] = had_side ? rev_side[i] : 0;
        }
#endif
        if (!had_side && ((afb_cfg.on && afb_cfg.amt) || afb.active)) {
            for (i = 0; i < n; i++)
                rev_side[i] = 0;
            hl.side = 1;
        }
        afb_process(wet, rev_side, afb_pre, n, had_side);
#if !defined(__PI32V2__)
        if (ul_bus_f32_active) {
            for (i = 0; i < n; i++) {
                rm_f_bus[i] += (float)(wet[i] - wet_pre_afb[i]) * (1.0f / 32768.0f);
                rs_f_bus[i] += (float)((hl.side ? rev_side[i] : 0) - rs_pre_afb[i]) * (1.0f / 32768.0f);
            }
        }
#endif
    }
#if !defined(__PI32V2__)
    if (!ul_bus_f32_active) {
        if (ul_ext.rev_locut)
            duell_rev_locut_apply(wet, hl.side ? rev_side : 0, pre_rev, n);
        else
            duell_rlc.lp_m = duell_rlc.lp_s = 0;
        for (i = 0; i < n; i++) {
            rm_f_bus[i] = (float)(wet[i] - wet_pre_bus[i]) * (1.0f / 32768.0f);
            rs_f_bus[i] = hl.side ? (float)rev_side[i] * (1.0f / 32768.0f) : 0.0f;
        }
    }
    if (duell_fl.st || fx_flush_req) {
        uint8_t prev_fl_st = duell_fl.st;
        duell_fx_flush_apply(wet, hl.side ? rev_side : 0, duell_bbd.has_side ? duell_bbd.side : 0, n);
        if (prev_fl_st == 1u && duell_fl.st == 2u) {
            ul_f32_dly_reset();
            ul_f32_cho_reset();
        }
        {
            float fg = (float)duell_fl.g * (1.0f / 32768.0f);
            for (i = 0; i < n; i++) {
                wet_f32_m[i] *= fg;
                rm_f_bus[i] *= fg;
                rs_f_bus[i] *= fg;
                if (ul_bus_f32_active) {
                    ul_bus_frac_l[i] *= fg;
                    ul_bus_frac_r[i] *= fg;
                }
            }
        }
    }
    for (i = 0; i < n; i++) {
        float wm = wet_f32_m[i] + rm_f_bus[i];
        float sd_bus = rs_f_bus[i] +
                       (qgd.has_side ? (float)qgd.side[i] * (1.0f / 32768.0f) : 0.0f) +
                       (duell_bbd.has_side ? (float)duell_bbd.side[i] * (1.0f / 32768.0f) : 0.0f);
        ul_bus_f32_l[i] = wm + sd_bus;
        ul_bus_f32_r[i] = wm - sd_bus;
    }
    ul_bus_f32_wet_on = 1u;
    ul_dly_w_prev = fx.dly_w;
    ul_cho_w_prev = fx.cho_w;
#else
    if (ul_ext.rev_locut)
        duell_rev_locut_apply(wet, hl.side ? rev_side : 0, pre_rev, n);
    else
        duell_rlc.lp_m = duell_rlc.lp_s = 0;
    duell_fx_flush_apply(wet, hl.side ? rev_side : 0, duell_bbd.has_side ? duell_bbd.side : 0, n);
#endif
#endif
}

/* after the buses: HALL's stereo difference to the left and from the right of the dry mix (the wet bus adds the
 * same to both) */
static __attribute__((noinline)) void rev_side_mix(int32_t *l, int32_t *r, uint32_t n)
{
    uint32_t i;
    for (i = 0; i < n; i++) {
        l[i] += rev_side[i];
        r[i] -= rev_side[i];
    }
}

/* INSERT (1.5, Discussions #78 and #177): one effect per track, after DIST and before the SLICER, with a dry / wet
 * MIX. TYPE (P_ITYPE, N_ITYPE; stored, append-only) and its three values A B C (P_IA .. P_IC, what they mean: params.c
 * ins_desc):
 *   SOFT HARD FOLD FUZZ  DRIVE (1x .. ~13x, squared), TONE (two one-pole low-passes at F_CUTOFF), LEVEL (F_DB, as the
 *                        track's LEVEL: 112 is 0 dB). A slow low cut in front (~27 Hz), a DC blocker after (FUZZ is
 *                        lopsided). SOFT tanh, HARD a flat clip at a voice's level, FOLD a triangle folder (the wave
 *                        reflected at +-16384: every fold more harmonics), FUZZ a hard top and a soft, halved bottom;
 *   CRUSH                BITS (1 .. 16, of a voice's full scale), RATE (a held sample, 689 Hz .. 44.1 kHz, INS_HOLD:
 *                        aliasing as the old samplers), LPF (two one-pole low-passes at F_CUTOFF after them, #177);
 *   PHASR                RATE (F_LFOHZ), DEPTH (the sweep around ~850 Hz: 0 still .. the whole 150 Hz .. 4.8 kHz),
 *                        FDBK (0 .. 0.7): the FX layer's four all-pass stages (perform.c PH_A), mono, per track;
 *   FLANG CHOR           RATE, DEPTH, FDBK: a 256-sample line per track (5.8 ms); FLANG swept 0.25 .. 5 ms (the FX
 *                        layer's squared triangle), feedback 0 .. 0.85; CHOR a sine around 3.2 ms (+-2.3 ms at DEPTH
 *                        127), feedback 0 .. 0.4. A DC blocker on the swept copy (a clipped loud input is lopsided).
 * The swept ones are the pedals': their wet is (dry + swept) / 2, the notches need both, so MIX 100 % is the whole
 * effect and less a lighter one. MIX (P_IMIX) blends dry and wet linearly; MIX 0 or TYPE OFF: the track bit for bit
 * as before (nothing runs). MIX glides (2.9 ms, SL_SLOPE); a TYPE change fades the old one out, clears the state,
 * fades the new one in; so does a start from MIX 0 (no stale line or filter). With SPREAD (mix_spread) the insert
 * takes the mono sum b, as DIST does; the side passes it by.
 * Order: DIST -> INSERT -> SLICER: the insert colours the sound as DIST does; the SLICER's gate (and its STUT
 * recordings) comes after, so its edges stay sharp (no flanger feedback or phaser ringing smears them) and a STUT
 * repeats the processed sound. State in the pool, per track (ins[], 580 B each); noinline, its own loops: the audio
 * ISR's inlined path gains one test per part (track_t ins_run) */
#if FELUCCA_UNLEASHED
enum { IT_OFF, IT_SOFT, IT_HARD, IT_FOLD, IT_FUZZ, IT_CRUSH, IT_PHASER, IT_FLANGER, IT_CHORUS,
       IT_SFLD, IT_RECT, IT_HARM, IT_RING, IT_SUB, IT_SLEW, IT_FRMT, IT_TAPE, IT_SPIT,
       IT_JUNO, IT_EQ3, IT_WIDE, IT_COMP,
       IT_HRTH, IT_FLUX, IT_COMB, IT_SCRM, IT_NTCH, IT_APAN,
       IT_WARPS, IT_FREQS,
       IT_PITCH, IT_PIT2, IT_PHAS6, IT_DELAY, IT_LOCMP, IT_VINYL, IT_TWIDTH, IT_TDRIVE,
       IT_OTT, IT_DSTR, IT_PHAS8, IT_MAXM, IT_TAPE2, IT_ROTRY, IT_EXCIT, IT_SCMP, IT_ORBIT360,
       IT_CONVL, IT_MBSPLT, IT_NNTUBE, IT_USER, IT_INHARM, IT_P12, IT_OTT3B, IT_FFB914,
       IT_SPRNG, IT_NWDF, IT_SHFDN, IT_SPFRZ, IT_HTUNE, IT_DISPR, IT_DYNEQ, IT_N };
_Static_assert(NELEM(N_ITYPE) == IT_N, "N_ITYPE matches IT_N");
#else
enum { IT_OFF, IT_SOFT, IT_HARD, IT_FOLD, IT_FUZZ, IT_CRUSH, IT_PHASER, IT_FLANGER, IT_CHORUS, IT_N };
#endif
#if defined(__PI32V2__)
#define IL_LEN 256u                     /* FLANG / CHOR / INHARM / P12: power of 2 (MCU RAM bound) */
#else
#define IL_LEN 1024u                    /* Host / Android / SBC: tracks down to ~43 Hz (F1) with zero F3 clamp */
#endif
static const uint8_t INS_HOLD[16] = {64, 48, 40, 32, 24, 20, 16, 12, 10, 8, 6, 5, 4, 3, 2, 1};   /* CRUSH RATE */
typedef struct {
    int32_t w;                          /* the wet share now, Q15 */
    uint8_t type;                       /* the type running */
    uint8_t cnt;                        /* CRUSH: samples left of the held one */
    uint16_t wp;                        /* FLANG / CHOR: the line's next write */
    uint32_t ph;                        /* the sweep's phase */
    int32_t hp, lp1, lp2, dc, hold;     /* low cut (Q8), the two low-passes, DC blocker (Q8), CRUSH's held sample */
    int32_t px[PH_ST], py[PH_ST], fb;   /* PHASR: each stage's last input and output, the fed back */
    int16_t line[IL_LEN];               /* FLANG / CHOR, at a quarter (headroom) */
} ins_t;
static ins_t ins[3][NTRK] __attribute__((section(".pool")));

static inline int32_t ins_mixq(int32_t m) { return m >= 127 ? 32768 : m <= 0 ? 0 : m * 258; }   /* MIX -> Q15 */
/* the one-pole low-pass (topology-preserving) coefficient of cutoff index c, Q16: G = g / (1 + g), g = tan(pi fc / FS) */
static int32_t ins_lpk(int32_t c)
{
    uint32_t g = SVF_G[clamp(c, 0, 127)];
    return (int32_t)((g << 16) / (4096u + g));
}
/* the drives' and CRUSH's shape of v (a voice's full scale 32768; v already through DRIVE): the curve the INSERT
 * graph draws too */
static inline int32_t ins_shape(uint32_t ty, int32_t v, uint32_t sh)
{
    switch (ty) {
    case IT_SOFT:
        return softclip(v);
    case IT_HARD:
        return clamp(v, -24000, 24000);
    case IT_FOLD: {
        int32_t u = (int32_t)((uint32_t)(v + 16384) & 0xFFFFu) - 32768;   /* a triangle of period 65536: +-16384 */
        u = 16384 - (u < 0 ? -u : u);
        return u + (u >> 1);                            /* x 1.5 (no divide) */
    }
    case IT_FUZZ:
        return v > 0 ? (v > 20000 ? 20000 : v) : softclip(v) >> 1;
    case IT_CRUSH:                                      /* sh: 16 - BITS; to the nearest step */
        return sh ? ((v + (1 << (sh - 1u))) >> sh) << sh : v;
#if FELUCCA_UNLEASHED
    case IT_SFLD:
        return sine_i((uint32_t)v << 15);
    case IT_RECT:
        return softclip(v < 0 ? -v : v);
    case IT_HARM: {
        int32_t u = softclip(v), u2 = (u * u) >> 15;
        return softclip(u + (u2 >> 1) + (((u2 * u) >> 15) >> 2));
    }
#endif
    default:
        return v;
    }
}
static inline uint32_t ins_bits_sh(int32_t a) { return 15u - (uint32_t)(clamp(a, 0, 127) >> 3); }   /* BITS 1..16 */

/* SOFT .. FUZZ: low cut -> DRIVE -> shape -> TONE -> LEVEL -> DC blocker; CRUSH: held sample -> bits -> LPF */
#if FELUCCA_UNLEASHED && !defined(__PI32V2__)
static __attribute__((noinline)) void ins_drive(ins_t *s, const int16_t *q, int32_t *b, uint32_t n, int32_t tw,
                                                float *bf)
#else
static __attribute__((noinline)) void ins_drive(ins_t *s, const int16_t *q, int32_t *b, uint32_t n, int32_t tw)
#endif
{
    uint32_t i, ty = s->type, crush = ty == IT_CRUSH, sh = ins_bits_sh(q[1]);
    uint32_t hold = INS_HOLD[clamp(q[2], 0, 127) >> 3];
    int32_t a = q[1], g = 4096 + a * a * 3;       /* DRIVE, Q12: 1x .. 12.8x, gentle at first */
    int32_t k = ins_lpk(crush ? q[3] : q[2]), lvl = crush ? 4096 : LEVEL_Q12[q[3] & 127];
    for (i = 0; i < n; i++) {
        int32_t x = b[i], y, v;
        s->w += clamp(tw - s->w, -SL_SLOPE, SL_SLOPE);
        if (crush) {
            if (!s->cnt) {
                s->hold = ins_shape(IT_CRUSH, clamp(x, -262144, 262143), sh);
                s->cnt = (uint8_t)hold;
            }
            s->cnt--;
            y = s->hold;
        } else {
            s->hp += ((x << 8) - s->hp) >> 8;            /* ~27 Hz low cut (Q8: no offset left by the rounding) */
            v = clamp(x - (s->hp >> 8), -230000, 230000);
            y = ins_shape(ty, ((v >> 3) * g) >> 9, 0);    /* (>> 3 first: 32 bits) */
        }
        y <<= 4;                                        /* (x16: the low cutoffs' rounding leaves no offset) */
        v = mulq16(y - s->lp1, (uint32_t)k);             /* TONE / LPF: two one-pole low-passes */
        y = v + s->lp1;
        s->lp1 = y + v;
        v = mulq16(y - s->lp2, (uint32_t)k);
        y = v + s->lp2;
        s->lp2 = y + v;
        y = (y + 8) >> 4;
        if (!crush) {
            y = (y * lvl) >> 12;                        /* LEVEL */
            s->dc += ((y << 8) - s->dc) >> 9;           /* DC blocker, ~14 Hz (FUZZ's lopsided halves) */
            y -= s->dc >> 8;
        }
#if FELUCCA_UNLEASHED
#if !defined(__PI32V2__)
        if (bf) {
            float wf = (float)s->w * (1.0f / 32768.0f);
            float yf = (float)y * (1.0f / 32768.0f);
            bf[i] += (yf - bf[i]) * wf;
        }
#endif
        b[i] = ul_ins_mix(x, y, s->w);
#else
        b[i] = pf_mix(x, y, s->w);
#endif
    }
}

/* PHASR, FLANG, CHOR: the sweep at RATE (one LFO per track), DEPTH, FDBK */
#if FELUCCA_UNLEASHED && !defined(__PI32V2__)
static __attribute__((noinline)) void ins_swept(ins_t *s, const int16_t *q, int32_t *b, uint32_t n, int32_t tw,
                                                float *bf)
#else
static __attribute__((noinline)) void ins_swept(ins_t *s, const int16_t *q, int32_t *b, uint32_t n, int32_t tw)
#endif
{
    uint32_t i, inc = LFO_INC[clamp(q[1], 0, 127)] / CTL, dep = (uint32_t)clamp(q[2], 0, 127);
    int32_t c = clamp(q[3], 0, 127);
    if (s->type == IT_PHASER) {                         /* the coefficients a block at a time (at its middle) */
        uint32_t tr = pf_tri(s->ph + (n >> 1) * inc), q = 32768u + (uint32_t)(((int32_t)tr - 32768) * (int32_t)dep / 127);
        int32_t a = PH_A[q >> 11] + (((PH_A[(q >> 11) + 1u] - PH_A[q >> 11]) * (int32_t)(q & 2047u)) >> 11);
        int32_t fbk = c * 180;                          /* 0 .. 0.7, Q15 */
        for (i = 0; i < n; i++) {
            int32_t x = b[i], xs = clamp((x + 4) >> 3, -16383, 16383), u = xs + ((s->fb * fbk + 16384) >> 15), y = u;
            uint32_t st;
            s->w += clamp(tw - s->w, -SL_SLOPE, SL_SLOPE);
            for (st = 0; st < PH_ST; st++) {            /* y = a (u - y1) + u1 */
                y = clamp(s->px[st] + ((a * (u - s->py[st]) + 8192) >> 14), -65535, 65535);
                s->px[st] = u;
                s->py[st] = y;
                u = y;
            }
            s->fb = clamp(y, -32767, 32767);
            y <<= 2;                                    /* (y: at an eighth) */
            s->dc += ((y << 8) - s->dc) >> 9;           /* DC blocker, ~14 Hz (a clipped loud input is lopsided) */
#if FELUCCA_UNLEASHED
#if !defined(__PI32V2__)
            if (bf) {
                float wf = (float)s->w * (1.0f / 32768.0f);
                float yf = bf[i] * 0.5f + (float)(y - (s->dc >> 8)) * (1.0f / 32768.0f);
                bf[i] += (yf - bf[i]) * wf;
            }
#endif
            b[i] = ul_ins_mix(x, (x >> 1) + y - (s->dc >> 8), s->w);   /* (dry + all-passed) / 2 */
#else
            b[i] = pf_mix(x, (x >> 1) + y - (s->dc >> 8), s->w);   /* (dry + all-passed) / 2 */
#endif
        }
        s->ph += n * inc;
        return;
    }
    {
        int32_t chorus = s->type == IT_CHORUS, fbk = c * (chorus ? 103 : 219);   /* 0 .. 0.4 / 0 .. 0.85, Q15 */
        uint32_t dq = dep * 516u;                       /* DEPTH, Q16 */
        for (i = 0; i < n; i++, s->ph += inc) {
            int32_t x = b[i], r0, r1, v, fr;
            uint32_t d;                                 /* the delay, Q16 samples */
            s->w += clamp(tw - s->w, -SL_SLOPE, SL_SLOPE);
            if (chorus) {
                d = (uint32_t)((140 << 16) + ((osc_sine(s->ph) * (int32_t)dep * 50) >> 5));   /* 3.2 +- 2.3 ms */
            } else {
                uint32_t tr = pf_tri(s->ph), sw = (tr * tr) >> 16;   /* longer near the short end (perform.c) */
                d = (11u << 16) + 209u * (((sw >> 1) * dq) >> 15);  /* 0.25 .. 5 ms */
            }
            r0 = (int32_t)(s->wp - (d >> 16)) & (int32_t)(IL_LEN - 1u);
            r1 = (r0 - 1) & (int32_t)(IL_LEN - 1u);
            fr = (int32_t)((d >> 1) & 0x7FFFu);
            v = s->line[r0] + (((s->line[r1] - s->line[r0]) * fr) >> 15);
            s->line[s->wp] = (int16_t)clamp((x >> 2) + softclip(mulq15(v, fbk)), -32767, 32767);
            s->wp = (uint16_t)((s->wp + 1u) & (IL_LEN - 1u));
            v <<= 1;                                    /* (v: at a quarter) */
            s->dc += ((v << 8) - s->dc) >> 9;           /* DC blocker (the line's clip on a loud lopsided wave) */
#if FELUCCA_UNLEASHED
#if !defined(__PI32V2__)
            if (bf) {
                float wf = (float)s->w * (1.0f / 32768.0f);
                float yf = bf[i] * 0.5f + (float)(v - (s->dc >> 8)) * (1.0f / 32768.0f);
                bf[i] += (yf - bf[i]) * wf;
            }
#endif
            b[i] = ul_ins_mix(x, (x >> 1) + v - (s->dc >> 8), s->w);   /* (dry + delayed) / 2 */
#else
            b[i] = pf_mix(x, (x >> 1) + v - (s->dc >> 8), s->w);   /* (dry + delayed) / 2 */
#endif
        }
    }
}

#if FELUCCA_UNLEASHED
#include "unleashed/fx_ins_ul.c"
#include "unleashed/caravel/track_filt_crv.c"
#endif

static volatile uint8_t fx_all_off;

#if FELUCCA_UNLEASHED && !defined(__PI32V2__)
/* v5.46 coherent post-insert / pre-level stereo-aware track color stage (respects fx_all_off & real cutoff param). */
static void ul_track_color_f32(track_t *t, float *bf, float *sf, uint32_t n)
{
    uint32_t ti = (uint32_t)(t - trk) % NTRK;
    if (fx_all_off) return;
    if (ul_duell_va[ti].enabled) {
        uint8_t cut_p = (uint8_t)P_E0;
        int32_t cv = clamp((int32_t)t->p[cut_p], 0, 127);
        float cut_hz = 25.0f * powf(2.0f, (float)cv * (9.5f / 127.0f));
        ul_duell_va_track_f32(ti, bf, n, cut_hz, (float)FS);
    }
    if (ul_tube_rack[ti].model != UL_TUBE_OFF) {
        ul_tube_rack_process_f32_ch_mod(ti, 0u, bf, n, ul_smat_tube_off[ti]);
        if (sf) ul_tube_rack_process_f32_ch_mod(ti, 1u, sf, n, ul_smat_tube_off[ti]);
    }
    if (ul_fem_trk[ti].enabled) {
        ul_fem_cavity_track_f32_ch_mod(ti, 0u, bf, n, (float)FS, ul_smat_fem_off[ti]);
        if (sf) ul_fem_cavity_track_f32_ch_mod(ti, 1u, sf, n, (float)FS, ul_smat_fem_off[ti]);
    }
}
#endif
#if FELUCCA_UNLEASHED
static inline void ul_ins_cfg_normalize(ul_ins2_cfg_t *c)
{
    if (!c->a && !c->b && !c->c && !c->mix) {
        c->a = 64u; c->b = 96u; c->c = 96u; c->mix = 127u;
    }
    if (c->type >= IT_N) c->type = 0u;
    if (c->a > 127u) c->a = 127u;
    if (c->b > 127u) c->b = 127u;
    if (c->c > 127u) c->c = 127u;
    if (c->mix > 127u) c->mix = 127u;
}
static inline void ul_ext_ins2_normalize(void)
{
    uint32_t k;
    for (k = 0; k < NTRK; k++) {
        ul_ins_cfg_normalize(&ul_ext.ins2[k]);
        ul_ins_cfg_normalize(&ul_ins3[k]);
    }
}
static inline int16_t ins2_type_of(const track_t *t)
{
    uint32_t ti = (uint32_t)(t - trk) % NTRK;
    int16_t ty = (int16_t)ul_ext.ins2[ti].type;
    if (fx_all_off && ty != IT_EQ3)
        return 0;
    return ty;
}
static inline int16_t ins3_type_of(const track_t *t)
{
    uint32_t ti = (uint32_t)(t - trk) % NTRK;
    int16_t ty = (int16_t)ul_ins3[ti].type;
    if (fx_all_off && ty != IT_EQ3)
        return 0;
    return ty;
}
#else
static inline int16_t ins2_type_of(const track_t *t) { (void)t; return 0; }
#endif

/* the INSERT at rest at once (mix_part: TYPE turned OFF while the part was silent, its fade never ran) */
static __attribute__((noinline)) void ins_rest(track_t *t)
{
    uint32_t ti = (uint32_t)(t - trk) % NTRK, k;
    for (k = 0; k < 3u; k++) {
        int16_t ty = k == 0u ? t->p[P_ITYPE] : (k == 1u ? ins2_type_of(t) : ins3_type_of(t));
        if (!ty) {
            memset(&ins[k][ti], 0, sizeof(ins_t));
#if FELUCCA_UNLEASHED
            ins_ul_reset(k, ti);
#endif
            t->ins_run &= (uint8_t)~(1u << k);
        }
    }
}

#if FELUCCA_UNLEASHED && !defined(__PI32V2__)
static __attribute__((noinline)) void track_insert_slot(uint32_t slot, track_t *t, uint32_t ti, const int16_t *q,
                                                        int32_t *b, uint32_t n, float *bf)
#else
static __attribute__((noinline)) void track_insert_slot(uint32_t slot, track_t *t, uint32_t ti, const int16_t *q,
                                                        int32_t *b, uint32_t n)
#endif
{
    ins_t *s = &ins[slot % 3u][ti];
    int32_t ty = clamp(q[0], 0, IT_N - 1), tw;
    if (s->type != ty && !s->w)                         /* faded out: the new type from rest */
        s->type = (uint8_t)ty;
    tw = s->type == ty && ty ? ins_mixq(q[4]) : 0;
    if (!s->w) {
        if (!tw) {
            t->ins_run &= (uint8_t)~(1u << slot);
            return;                                     /* dry: bit for bit */
        }
        memset(s, 0, sizeof *s);                        /* starting: no stale line or filter */
#if FELUCCA_UNLEASHED
        ins_ul_reset(slot, ti);
#endif
        s->type = (uint8_t)ty;
    }
#if FELUCCA_UNLEASHED
    if (s->type >= IT_RING) {
#if !defined(__PI32V2__)
        int32_t b_pre[CTL];
        uint32_t i;
        if (bf) {
            for (i = 0u; i < n; i++)
                b_pre[i] = b[i];
        }
#endif
        ins_ul_run(slot, s, t, ti, b, n, tw, s->type, q[1], q[2], q[3]);
#if !defined(__PI32V2__)
        if (bf) {
            for (i = 0u; i < n; i++) {
                if (b[i] != b_pre[i])
                    bf[i] += (float)(b[i] - b_pre[i]) * (1.0f / 32768.0f);
            }
        }
#endif
    } else if (s->type >= IT_SFLD) {
#if !defined(__PI32V2__)
        ins_drive(s, q, b, n, tw, bf);
#else
        ins_drive(s, q, b, n, tw);
#endif
    } else
#endif
    if (s->type >= IT_PHASER)
#if FELUCCA_UNLEASHED && !defined(__PI32V2__)
        ins_swept(s, q, b, n, tw, bf);
#else
        ins_swept(s, q, b, n, tw);
#endif
    else
#if FELUCCA_UNLEASHED && !defined(__PI32V2__)
        ins_drive(s, q, b, n, tw, bf);
#else
        ins_drive(s, q, b, n, tw);
#endif
    if (s->w)
        t->ins_run |= (uint8_t)(1u << slot);            /* (mix_part calls again while it fades) */
    else
        t->ins_run &= (uint8_t)~(1u << slot);
}

/* the track's serial INSERTs (1 -> 2) on its block b */
static __attribute__((noinline)) void track_insert(track_t *t, int32_t *b, uint32_t n)
{
    uint32_t ti = (uint32_t)(t - trk) % NTRK;
#if FELUCCA_UNLEASHED
#if !defined(__PI32V2__)
    float *bf = ul_trk_f32_m[ti];
    if (!ul_trk_f32_m_on[ti]) {
        uint32_t j;
        for (j = 0u; j < n; j++)
            bf[j] = (float)b[j] * (1.0f / 32768.0f);
        ul_trk_f32_m_on[ti] = 1u;
    }
#endif
    if (ti < NPART)
        ins_ul_sd[ti] = 0;
    if (t->p[P_ITYPE] == IT_MBSPLT && ins_mixq(t->p[P_IMIX]) > 0) {
        int32_t lo_b[CTL], hi_b[CTL];
        int32_t mode = (t->p[P_IA] * 3) >> 7;
        int32_t freq = clamp(t->p[P_IB], 0, 127);
        int32_t lo_byp = t->p[P_IC] >= 64;
        uint32_t s_i, i;
#if !defined(__PI32V2__)
        int32_t b_pre[CTL];
        for (i = 0u; i < n; i++)
            b_pre[i] = b[i];
#endif
        ins_t *s0 = &ins[0][ti];
        if (!s0->w) {
            memset(s0, 0, sizeof *s0);
            ins_ul_reset(0u, ti);
        }
        s0->type = IT_MBSPLT;
        ul_mbsplt_split(0u, ti, b, lo_b, hi_b, n, mode, freq, &s0->w, ins_mixq(t->p[P_IMIX]));
        if (lo_byp) {
            for (s_i = 0u; s_i < 2u; s_i++) {
                const ul_ins2_cfg_t *cx = s_i ? &ul_ins3[ti] : &ul_ext.ins2[ti];
                int16_t tyx = (int16_t)((fx_all_off && cx->type != IT_EQ3) ? 0u : cx->type);
                if (tyx || (t->ins_run & (uint8_t)(2u << s_i))) {
                    int16_t qx[5] = {tyx, (int16_t)cx->a, (int16_t)cx->b, (int16_t)cx->c, (int16_t)cx->mix};
#if !defined(__PI32V2__)
                    track_insert_slot(1u + s_i, t, ti, qx, hi_b, n, 0);
#else
                    track_insert_slot(1u + s_i, t, ti, qx, hi_b, n);
#endif
                }
            }
        } else {
            const ul_ins2_cfg_t *c2 = &ul_ext.ins2[ti];
            const ul_ins2_cfg_t *c3 = &ul_ins3[ti];
            int16_t ty2 = (int16_t)((fx_all_off && c2->type != IT_EQ3) ? 0u : c2->type);
            int16_t ty3 = (int16_t)((fx_all_off && c3->type != IT_EQ3) ? 0u : c3->type);
            if (ty2 || (t->ins_run & 2u)) {
                int16_t q2[5] = {ty2, (int16_t)c2->a, (int16_t)c2->b, (int16_t)c2->c, (int16_t)c2->mix};
#if !defined(__PI32V2__)
                track_insert_slot(1u, t, ti, q2, lo_b, n, 0);
#else
                track_insert_slot(1u, t, ti, q2, lo_b, n);
#endif
            }
            if (ty3 || (t->ins_run & 4u)) {
                int16_t q3[5] = {ty3, (int16_t)c3->a, (int16_t)c3->b, (int16_t)c3->c, (int16_t)c3->mix};
#if !defined(__PI32V2__)
                track_insert_slot(2u, t, ti, q3, hi_b, n, 0);
#else
                track_insert_slot(2u, t, ti, q3, hi_b, n);
#endif
            }
        }
        for (i = 0u; i < n; i++) {
            b[i] = ul_ins_mix(b[i], lo_b[i] + hi_b[i], s0->w);
#if !defined(__PI32V2__)
            if (b[i] != b_pre[i])
                bf[i] += (float)(b[i] - b_pre[i]) * (1.0f / 32768.0f);
#endif
        }
        if (s0->w) t->ins_run |= 1u;
        else t->ins_run &= (uint8_t)~1u;
        return;
    }
    /* v5.36: Honor ul_fx_route.ins_topo[ti] (0=SERIAL, 1=PARALLEL, 2=MID_SIDE, 3=SPLIT_LH) */
    uint8_t topo = ul_fx_route.ins_topo[ti];
    if (topo == UL_FXR_PARALLEL) {
        int32_t src_b[CTL], acc[CTL];
#if !defined(__PI32V2__)
        float src_bf[CTL], acc_bf[CTL];
        for (uint32_t j = 0u; j < n; j++) { src_bf[j] = bf[j]; acc_bf[j] = 0.0f; }
#endif
        uint32_t k, act = 0u;
        for (k = 0u; k < n; k++) { src_b[k] = b[k]; acc[k] = 0; }
        for (k = 0u; k < 3u; k++) {
            const ul_ins2_cfg_t *cx = k == 1u ? &ul_ext.ins2[ti] : (k == 2u ? &ul_ins3[ti] : 0);
            int16_t tyk = (k == 0u) ? t->p[P_ITYPE] : (int16_t)((fx_all_off && cx->type != IT_EQ3) ? 0u : cx->type);
            if (tyk || (t->ins_run & (uint8_t)(1u << k))) {
                int32_t tmp[CTL];
                for (uint32_t j = 0u; j < n; j++) tmp[j] = src_b[j];
#if !defined(__PI32V2__)
                float tmp_bf[CTL];
                for (uint32_t j = 0u; j < n; j++) tmp_bf[j] = src_bf[j];
#endif
                if (k == 0u) {
#if !defined(__PI32V2__)
                    track_insert_slot(0u, t, ti, &t->p[P_ITYPE], tmp, n, tmp_bf);
#else
                    track_insert_slot(0u, t, ti, &t->p[P_ITYPE], tmp, n);
#endif
                } else {
                    int16_t qk[5] = {tyk, (int16_t)cx->a, (int16_t)cx->b, (int16_t)cx->c, (int16_t)cx->mix};
#if !defined(__PI32V2__)
                    track_insert_slot(k, t, ti, qk, tmp, n, tmp_bf);
#else
                    track_insert_slot(k, t, ti, qk, tmp, n);
#endif
                }
                for (uint32_t j = 0u; j < n; j++) acc[j] += tmp[j];
#if !defined(__PI32V2__)
                for (uint32_t j = 0u; j < n; j++) acc_bf[j] += tmp_bf[j];
#endif
                act++;
            }
        }
        if (act > 0u) {
            float inv = 1.0f / (float)act;
            for (k = 0u; k < n; k++) b[k] = (int32_t)((float)acc[k] * inv);
#if !defined(__PI32V2__)
            for (k = 0u; k < n; k++) bf[k] = acc_bf[k] * inv;
#endif
        }
        return;
    }
    if (topo == UL_FXR_SPLIT_LH) {
        static float fxr_lp[NTRK];
#if !defined(__PI32V2__)
        static float fxr_lp_f[NTRK];
        float lo_bf[CTL], hi_bf[CTL];
#endif
        float fc = 0.015f + (float)ul_fx_route.split_idx[ti] * (0.38f / 127.0f);
        int32_t lo_b[CTL], hi_b[CTL];
        uint32_t k;
        for (k = 0u; k < n; k++) {
            float x = (float)b[k];
            fxr_lp[ti] += fc * (x - fxr_lp[ti]);
            lo_b[k] = (int32_t)fxr_lp[ti];
            hi_b[k] = b[k] - lo_b[k];
#if !defined(__PI32V2__)
            fxr_lp_f[ti] += fc * (bf[k] - fxr_lp_f[ti]);
            lo_bf[k] = fxr_lp_f[ti];
            hi_bf[k] = bf[k] - lo_bf[k];
#endif
        }
        if (ul_ext.ins2[ti].type) {
            int16_t q2[5] = {(int16_t)ul_ext.ins2[ti].type, (int16_t)ul_ext.ins2[ti].a, (int16_t)ul_ext.ins2[ti].b, (int16_t)ul_ext.ins2[ti].c, (int16_t)ul_ext.ins2[ti].mix};
#if !defined(__PI32V2__)
            track_insert_slot(1u, t, ti, q2, lo_b, n, lo_bf);
#else
            track_insert_slot(1u, t, ti, q2, lo_b, n);
#endif
        }
        if (ul_ins3[ti].type) {
            int16_t q3[5] = {(int16_t)ul_ins3[ti].type, (int16_t)ul_ins3[ti].a, (int16_t)ul_ins3[ti].b, (int16_t)ul_ins3[ti].c, (int16_t)ul_ins3[ti].mix};
#if !defined(__PI32V2__)
            track_insert_slot(2u, t, ti, q3, hi_b, n, hi_bf);
#else
            track_insert_slot(2u, t, ti, q3, hi_b, n);
#endif
        }
        for (k = 0u; k < n; k++) {
            b[k] = clamp(lo_b[k] + hi_b[k], -262144, 262144);
#if !defined(__PI32V2__)
            bf[k] = lo_bf[k] + hi_bf[k];
#endif
        }
        return;
    }
    if (topo == UL_FXR_MID_SIDE) {
        if (t->p[P_ITYPE] || (t->ins_run & 1u))
#if !defined(__PI32V2__)
            track_insert_slot(0u, t, ti, &t->p[P_ITYPE], b, n, bf);
#else
            track_insert_slot(0u, t, ti, &t->p[P_ITYPE], b, n);
#endif
        if (ti < NPART && ins_ul_sd[ti] && ul_ext.ins2[ti].type) {
            int16_t q2[5] = {(int16_t)ul_ext.ins2[ti].type, (int16_t)ul_ext.ins2[ti].a, (int16_t)ul_ext.ins2[ti].b, (int16_t)ul_ext.ins2[ti].c, (int16_t)ul_ext.ins2[ti].mix};
#if !defined(__PI32V2__)
            track_insert_slot(1u, t, ti, q2, ins_ul_side[ti], n, bf);
#else
            track_insert_slot(1u, t, ti, q2, ins_ul_side[ti], n);
#endif
        }
        return;
    }
#endif
    if (t->p[P_ITYPE] || (t->ins_run & 1u))
#if FELUCCA_UNLEASHED && !defined(__PI32V2__)
        track_insert_slot(0u, t, ti, &t->p[P_ITYPE], b, n, bf);
#else
        track_insert_slot(0u, t, ti, &t->p[P_ITYPE], b, n);
#endif
#if FELUCCA_UNLEASHED
    {
        uint32_t s_i;
        for (s_i = 0u; s_i < 2u; s_i++) {
            const ul_ins2_cfg_t *cx = s_i ? &ul_ins3[ti] : &ul_ext.ins2[ti];
            int16_t tyx = (int16_t)((fx_all_off && cx->type != IT_EQ3) ? 0u : cx->type);
            if (tyx || (t->ins_run & (uint8_t)(2u << s_i))) {
                int16_t qx[5] = {tyx, (int16_t)cx->a, (int16_t)cx->b, (int16_t)cx->c, (int16_t)cx->mix};
#if !defined(__PI32V2__)
                track_insert_slot(1u + s_i, t, ti, qx, b, n, bf);
#else
                track_insert_slot(1u + s_i, t, ti, qx, b, n);
#endif
            }
        }
    }
#endif
}

/* one block of the whole mix (shared with hostsim.c): events -> each part (with its modulation matrix)
 * -> dist -> INSERT -> SLICER -> level / pan / sends -> buses -> master; out: stereo Q15 */
static void events_block(uint32_t n);                    /* seq.c */
#if FELUCCA_CPU2
static int32_t wet[CTL];                                 /* (the dry mix and the sends: mx[0], above) */
#else
static int32_t send_c[CTL], send_d[CTL], send_r[CTL], wet[CTL], mix_l[CTL], mix_r[CTL];
#endif
#if FELUCCA_UNLEASHED
static void (*fx_gm_sync_fn)(uint32_t nsamp);
static void (*fx_gm_render_fn)(int32_t *out_l, int32_t *out_r, uint32_t nsamp);
#endif

/* SPREAD (#148): a POLY or UNISON part whose SPRD is above 0. Its voices start left and right of PAN in turn (voice.c
 * voice_start; UNISON's detuned voices alternate), at PAN -/+ SPRD / 2 (SPRD 127: hard left and right), with the pan
 * law PAN has (the far side down, the near one as it is). track_render gives every voice (b, as always) and the left
 * ones (spread_buf); here d = left - right, the side signal, so for a pair of pans L = b (gla + glb) / 2 + d (gla - glb)
 * / 2 (R alike): the mono sum is b's, the level of a centre pan less by SPRD / 256 at most. b goes through DIST, the
 * SLICER and the FX layer's mute key as always; d gets the SLICER's gate and the mute's ramp (slicer_track_sd,
 * perf_mute_sd) and passes DIST by (the spread of a distorted chord is its voices' clean difference). The sends
 * take b, mono, as before. SPRD 0, MONO or LEGATO: mix_part's own loop, bit for bit as before. The cost: a block's
 * clear and sum of spread_buf, the side and a wider mix loop, per part; per voice none (it picks its buffer) */
#if FELUCCA_UNLEASHED
/* Constant-power Q12 sin/cos stereo panning (-3 dB center) */
static inline void ul_pan_q12(int32_t pan, int32_t *gl, int32_t *gr)
{
    uint32_t u = (uint32_t)clamp(pan + 64, 0, 128);
    uint32_t ph = u << 23;
    *gl = (sine_i(0x40000000u - ph) + 4) >> 3;
    *gr = (sine_i(ph) + 4) >> 3;
}
#endif

static __attribute__((noinline)) void mix_spread(track_t *t, int32_t *b, uint32_t n SM_DECL)
{
    int32_t *d = SPREAD_BUF(t);
    uint32_t i;
#if FELUCCA_UNLEASHED
    int32_t lvl = ul_level_q12(t->p[P_LEVEL]), pan = t->p[P_PAN], s = (t->p[P_SPRD] + 1) >> 1;
    int32_t lvl_send = lvl;
    int32_t pa = clamp(pan - s, -64, 63), pb = clamp(pan + s, -64, 63);
    int32_t gla, gra, glb, grb;
    ul_pan_q12(pa, &gla, &gra);
    ul_pan_q12(pb, &glb, &grb);
#else
    int32_t lvl = LEVEL_Q12[t->p[P_LEVEL] & 127], pan = t->p[P_PAN], s = (t->p[P_SPRD] + 1) >> 1;
    int32_t pa = clamp(pan - s, -64, 63), pb = clamp(pan + s, -64, 63);
    int32_t gla = 4096 - (pa > 0 ? pa * 64 : 0), gra = 4096 + (pa < 0 ? pa * 64 : 0);
    int32_t glb = 4096 - (pb > 0 ? pb * 64 : 0), grb = 4096 + (pb < 0 ? pb * 64 : 0);
#endif
    int32_t glm = (gla + glb) >> 1, grm = (gra + grb) >> 1, gld = (gla - glb) >> 1, grd = (gra - grb) >> 1;
#if FELUCCA_UNLEASHED
    int32_t c = ul_send_q15(t->p[P_CHOR]), dl = ul_send_q15(t->p[P_DLY]), r = ul_send_q15(t->p[P_REV]), pk = t->peak;
#else
    int32_t c = t->p[P_CHOR] * 258, dl = t->p[P_DLY] * 258, r = t->p[P_REV] * 258, pk = t->peak;
#endif
    int32_t xmax = c > dl ? c : dl;
    xmax = 0x7FFFFFFF / ((xmax > r ? xmax : r) | 1);
#if FELUCCA_UNLEASHED
    float ptrim = 1.0f;
    float ptrim_send = 1.0f;
    {
        uint32_t ti = (uint32_t)(t - trk) % NTRK;
        int8_t tr = ul_ext.duell[ti].trim_off;
        if (!t->user && !trk_ext_lib[ti])
            ptrim = ul_preset_trim_f32((uint32_t)t->engine,
                                       (trk_init_flag[ti] || t->preset == 0xFFu) ? 0xFFFEu : (uint32_t)t->preset);
        ptrim_send = ptrim > 1.45f ? 1.45f : ptrim;
        if (tr)
            lvl = (lvl * duell_trim_q12(tr)) >> 12;
        lvl_send = (ptrim_send != 1.0f) ? (int32_t)((float)lvl * ptrim_send + 0.5f) : lvl;
        if (ptrim != 1.0f)
            lvl = (int32_t)((float)lvl * ptrim + 0.5f);
        if (ul_ext.parts_duel) {
            uint32_t on = parts_on_mask(), rk = 0, j;
            if (parts_pop4(on) >= 2u && ((on >> ti) & 1u)) {
                for (j = 0; j < ti; j++)
                    if ((on >> j) & 1u) rk++;
                if (rk & 1u) { glm = 0; grm = 4096; }
                else { glm = 4096; grm = 0; }
                gld = grd = 0;
                c = dl = r = 0;
            }
        }
    }
#endif
    for (i = 0; i < n; i++)
        d[i] = (d[i] << 1) - b[i];                      /* left - right */
#if FELUCCA_UNLEASHED
    {
        uint32_t ti_v = (uint32_t)(t - trk) % NTRK;
#if !defined(__PI32V2__)
        float *bf = ul_trk_f32_m[ti_v];
        float tf_s[CTL];
        int32_t b_pre[CTL], d_pre[CTL];
        int32_t b_voc_pre[CTL], d_voc_pre[CTL];
        for (i = 0; i < n; i++) {
            bf[i] = ul_v_f32_on[ti_v] ? ul_v_f32_m[ti_v][i] : ((float)b[i] * (1.0f / 32768.0f));
            tf_s[i] = ul_v_f32_on[ti_v] ? (ul_v_f32_sp[ti_v][i] * 2.0f - ul_v_f32_m[ti_v][i]) : ((float)d[i] * (1.0f / 32768.0f));
            b_voc_pre[i] = b[i];
            d_voc_pre[i] = d[i];
        }
        ul_trk_f32_m_on[ti_v] = 1u;
#endif
        ul_voc_track_hook(ti_v, b, d, n);
        if (ul_voc_mod_muted(ti_v))
            lvl = 0;
#if !defined(__PI32V2__)
        {
            for (i = 0; i < n; i++) {
                if (b[i] != b_voc_pre[i])
                    bf[i] += (float)(b[i] - b_voc_pre[i]) * (1.0f / 32768.0f);
                if (d[i] != d_voc_pre[i])
                    tf_s[i] += (float)(d[i] - d_voc_pre[i]) * (1.0f / 32768.0f);
            }
            track_dist(t, b, n);
            track_dist_f32(t, bf, n);
            if (t->p[P_ITYPE] | ins2_type_of(t) | ins3_type_of(t) | t->ins_run) {
                track_insert(t, b, n);
                if (ti_v < NPART && ins_ul_sd[ti_v]) {
                    for (i = 0; i < n; i++)
                        tf_s[i] += (float)ins_ul_side[ti_v][i] * (1.0f / 32768.0f);
                }
            }
            ul_track_color_f32(t, bf, tf_s, n);
            for (i = 0; i < n; i++) {
                b_pre[i] = b[i];
                d_pre[i] = d[i];
            }
            slicer_track_sd(t, b, d, n);
            if (crv_filt[ti_v] || crv_tf[ti_v].mode)
                crv_track_filter(t, b, d, n);
            if ((pf.mute >> (t - trk)) & 1u)
                perf_mute_sd((uint32_t)(t - trk), b, d, n);
            for (i = 0; i < n; i++) {
                if (b[i] != b_pre[i])
                    bf[i] += (float)(b[i] - b_pre[i]) * (1.0f / 32768.0f);
                if (d[i] != d_pre[i])
                    tf_s[i] += (float)(d[i] - d_pre[i]) * (1.0f / 32768.0f);
            }
            ul_sc_write_block(ti_v, bf, n);
            {
                float lvl_base_f = ul_level_q12_f((float)t->p[P_LEVEL]) * (1.0f / 4096.0f);
                int8_t tr_m = ul_ext.duell[ti_v].trim_off;
                float glm_f = (float)glm * (1.0f / 4096.0f), grm_f = (float)grm * (1.0f / 4096.0f);
                float gld_f = (float)gld * (1.0f / 4096.0f), grd_f = (float)grd * (1.0f / 4096.0f);
                float cf = (float)c * (1.0f / 32768.0f), df = (float)dl * (1.0f / 32768.0f), rf = (float)r * (1.0f / 32768.0f);
                float lvl_f, lvl_send_f;
                if (tr_m)
                    lvl_base_f *= (float)duell_trim_q12(tr_m) * (1.0f / 4096.0f);
                if (ul_voc_mod_muted(ti_v))
                    lvl_base_f = 0.0f;
                /* v5.36: Apply master sidechain ducking on spread tracks too */
                if (ul_duck_gain < 32768 && !(ul_duck_bypass_mask & (1u << ti_v)) && t->engine != ENGI_DRUM && t->engine != ENGI_DRUMX && t->engine != ENGI_HEX)
                    lvl_base_f *= (float)ul_duck_gain * (1.0f / 32768.0f);
                lvl_f = lvl_base_f * ptrim;
                lvl_send_f = lvl_base_f * ptrim_send;
                for (i = 0; i < n; i++) {
                    float xf = bf[i] * lvl_f;
                    float xfs = bf[i] * lvl_send_f;
                    float yf = tf_s[i] * lvl_f;
                    float fl_s = xf * glm_f + yf * gld_f;
                    float fr_s = xf * grm_f + yf * grd_f;
                    float fc_s = c ? (xfs * cf) : 0.0f;
                    float fd_s = dl ? (xfs * df) : 0.0f;
                    float fv_s = r ? (xfs * rf) : 0.0f;
                    ul_trk_f32_l[ti_v][i] = fl_s;
                    ul_trk_f32_r[ti_v][i] = fr_s;
                    ul_trk_f32_c[ti_v][i] = fc_s;
                    ul_trk_f32_d[ti_v][i] = fd_s;
                    ul_trk_f32_v[ti_v][i] = fv_s;
                }
                ul_sss_mix_tail_f32(ti_v, ul_trk_f32_l[ti_v], ul_trk_f32_r[ti_v], n);
                ul_sss_record_block(ti_v, ul_trk_f32_l[ti_v], ul_trk_f32_r[ti_v], n);
                for (i = 0; i < n; i++) {
                    SM(fl)[i] += ul_trk_f32_l[ti_v][i];
                    SM(fr)[i] += ul_trk_f32_r[ti_v][i];
                    SM(fc)[i] += ul_trk_f32_c[ti_v][i];
                    SM(fd)[i] += ul_trk_f32_d[ti_v][i];
                    SM(fv)[i] += ul_trk_f32_v[ti_v][i];
                }
                ul_trk_f32_on[ti_v] = 1u;
            }
        }
#endif
    }
#endif
#if !FELUCCA_UNLEASHED || defined(__PI32V2__)
    track_dist(t, b, n);
    if (t->p[P_ITYPE] | ins2_type_of(t) | ins3_type_of(t) | t->ins_run)
        track_insert(t, b, n);                          /* (the mono sum, as DIST) */
    slicer_track_sd(t, b, d, n);
#if FELUCCA_UNLEASHED
    if (crv_filt[(uint32_t)(t - trk) % NTRK] || crv_tf[(uint32_t)(t - trk) % NTRK].mode)
        crv_track_filter(t, b, d, n);
#endif
    if ((pf.mute >> (t - trk)) & 1u)
        perf_mute_sd((uint32_t)(t - trk), b, d, n);
#endif
    for (i = 0; i < n; i++) {
        int32_t x = ((b[i] >> 2) * lvl) >> 10, a = x < 0 ? -x : x, y = ((d[i] >> 2) * lvl) >> 10;
#if FELUCCA_UNLEASHED
        int32_t xs_raw = (lvl_send == lvl) ? x : (((b[i] >> 2) * lvl_send) >> 10);
        int32_t xs = clamp(xs_raw, -xmax, xmax);
#else
        int32_t xs = clamp(x, -xmax, xmax);
#endif
        if (a > pk)
            pk = a;
        if (c)
            SM(c)[i] += mulq15(xs, c);
        if (dl)
            SM(d)[i] += mulq15(xs, dl);
        if (r)
            SM(v)[i] += mulq15(xs, r);
        SM(l)[i] += ((x * glm) >> 12) + ((y * gld) >> 12);
        SM(r)[i] += ((x * grm) >> 12) + ((y * grd) >> 12);
    }
    t->peak = pk;
}

/* a part's cost for the second core's split (mix_split, after Jangada's): its voices x its engine's cost per
 * voice (ENG_VCOST: the host's instructions per sample, tests/regress.c CPU at 8 notes held less the idle mix, over the
 * engine's voices), and the DIST, INSERT and sends while it sounds or its tail runs. ENGINES[] order; DIGITAL as FM6
 * when built, nothing when retired. An estimate: it only steers the split, the sound does not depend on it */
#if FELUCCA_CPU2
static uint16_t part_cost[NTRK];                        /* the last block's, per part */
static const uint16_t ENG_VCOST[NENGINES] = {163, FELUCCA_FM4 ? 181 : 0, 162, 67, 70, 174, 144, 143, 189, 309, 113, 134,
                                             181,
#if FELUCCA_SLICE
                                             129,
#endif
#if FELUCCA_ADPCM
                                             168,      /* ADPCM (ORGAN, 1693 instructions / sample at 8 notes) */
#endif
#if FELUCCA_UNLEASHED
                                             170, 190, 145, 220, 160, 210,   /* VPS STRINGS WSEQ CS80 DRONE SUPER */
                                             165, 175, 230, 240,             /* TERRAIN VECTOR SID PROPHET */
                                             250, 220, 210, 260,             /* PLAITS JUNO CZ ACID */
                                             210, 240, 150, 280, 160, 120,   /* WAVE STRETCH TONE P5 REV4 ADDTV DRUM-X */
                                             250, 280, 300, 190, 260, 130,   /* PRISM ELEM RINGS MACRO BEADS HEX */
                                             175, 165, 210,                  /* SEM HADES ENSEMB */
                                             210, 290, 240, 280,             /* RODEO MARE FMX HYBRID */
                                             240, 210, 250, 290, 230,        /* P600, DWAVE, GRNSM, PHYS 2, VOX PRO */
                                            220, 230, 260, 240,             /* SURGE, VOX SING, HYPER8, VA PRO */
                                            250, 220, 210, 240, 260, 250,   /* SEEDS, FRODHES, BS-MONO, GRIMM, VITALIS, FAUNA */
                                            230, 220,                       /* USER DSP, NOISE PRO */
                                            210, 220, 240,                  /* PULSAR, SCANNED, NEURAL */
                                            230, 220, 240,                  /* MOSAIC, ATTRACTOR, SPECTRA */
                                            220, 250, 240,                  /* TZFM-LPG, WIND-BOW, TEXTURA */
                                            250, 210, 220, 230,             /* BRASS-LIP, SUBHARM, GENDYN, CHEBYSHEV */
                                            240, 220, 210, 270,             /* GLISSON, LPC-BEND, BYTEBEAT, PHASE-VOC */
                                            260, 230, 250,                  /* PLATE-2D, WAVELET, RAVE-AI */
                                            250, 260, 260, 240,             /* TAPE-TRON, COLLIDE-NL, SWARM-3D, MODULAR-X */
                                            255, 250,                       /* PIANO-PM, ADDITIVE-64 */
#endif
};
#endif

/* one synth part into the dry mix and the sends of sm (mx[0]; mx[1] on the second core); a part with no voice sounding costs
 * the LFO tick and a cleared buffer only (after the DIST tail has run out) */
#if FELUCCA_UNLEASHED
#include "unleashed/tessera/ts_cords.c"
#include "unleashed/lote01/ul_smat.c"
#include "unleashed/ul_scene_morph.c"
#include "unleashed/ul_cross_morph.c"
#include "unleashed/ul_string_artic.c"
#include "unleashed/ul_geno_evolve.c"
#include "unleashed/ul_synth_dsl.c"
#include "unleashed/ul_patch_dsl.c"
#include "unleashed/lote05/ul_perf5.c"
#include "unleashed/lote18/ul_waypoints.c"
#include "unleashed/lote18/ul_tape_motion.c"
#endif
static void mix_part_(track_t *t, uint32_t n SM_DECL);
static void mix_part(track_t *t, uint32_t n SM_DECL)
{
    static const uint8_t ID[5] = {P_DIST, P_CHOR, P_DLY, P_REV, P_ITYPE};
    int16_t kept[5];
    uint32_t k;
    if (!fx_all_off) {
        mix_part_(t, n SM_ARG(sm));
        return;
    }
    for (k = 0; k < 5u; k++) {
        kept[k] = t->p[ID[k]];
#if FELUCCA_UNLEASHED
        if (!(k == 4u && kept[k] == IT_EQ3))
#endif
            t->p[ID[k]] = 0;
    }
    mix_part_(t, n SM_ARG(sm));
    for (k = 0; k < 5u; k++)
        t->p[ID[k]] = kept[k];
}
#if FELUCCA_UNLEASHED && !defined(__PI32V2__)
static float ul_mix_prev_l[NTRK], ul_mix_prev_r[NTRK], ul_mix_prev_lv[NTRK], ul_mix_prev_ls[NTRK], ul_mix_prev_pk[NTRK];
static uint8_t ul_mix_init[NTRK];
static uint16_t ul_mix_prev_sig[NTRK];
#endif
static void mix_part_run(track_t *t, uint32_t n SM_DECL);
static void mix_part_(track_t *t, uint32_t n SM_DECL)
{
    uint32_t ti = (uint32_t)(t - trk);
    int fade = (ti < NTRK && t->xf_on && t->xf && xf_snap[ti].valid);
    xf_snap_t cur;
    if (fade) {
        uint32_t k, np = sizeof(t->p) / sizeof(t->p[0]);
        for (k = 0; k < np; k++) {
            cur.p[k] = t->p[k];
            t->p[k] = xf_snap[ti].p[k];
        }
#if FELUCCA_UNLEASHED
        cur.trim_off = ul_ext.duell[ti].trim_off;
        ul_ext.duell[ti].trim_off = xf_snap[ti].trim_off;
        cur.du_eng = ul_dual_cfg[ti].eng;
        ul_dual_cfg[ti].eng = xf_snap[ti].du_eng;
#endif
    }
    mix_part_run(t, n SM_ARG(sm));
    if (fade) {
        uint32_t k, np = sizeof(t->p) / sizeof(t->p[0]);
        for (k = 0; k < np; k++)
            t->p[k] = cur.p[k];
#if FELUCCA_UNLEASHED
        ul_ext.duell[ti].trim_off = cur.trim_off;
        ul_dual_cfg[ti].eng = cur.du_eng;
#endif
    }
}
static void mix_part_run(track_t *t, uint32_t n SM_DECL)
{
    int32_t *b = SM(b);
    uint32_t i, nr;
#if FELUCCA_UNLEASHED
    int32_t voc_d[CTL];
    int32_t voc_dry_q15 = 32767;
#endif
#if FELUCCA_UNLEASHED
#if !defined(__PI32V2__)
    {
        uint32_t ti_f32 = (uint32_t)(t - trk);
        if (ti_f32 < NTRK) {
            ul_trk_f32_on[ti_f32] = 0u;
            ul_trk_f32_m_on[ti_f32] = 0u;
            ul_v_f32_on[ti_f32] = 0u;
            ul_v_f32_dpan_on[ti_f32] = 0u;
        }
    }
#endif
    if (part_off((uint32_t)(t - trk))) {
        t->peak = 0;
#if FELUCCA_CPU2
        part_cost[(uint32_t)(t - trk) % NTRK] = 0;
#endif
        return;
    }
#endif
    mod_begin(t);                                       /* the matrix's per-block values into t->p (mod.c) */
#if FELUCCA_UNLEASHED
    duell_macro_begin(t);
    sk_throw_begin(t);
    ts_cord_block_begin(t, (uint32_t)(t - trk) % NTRK);
    ul_modpro_block_tick((uint32_t)(t - trk) % NTRK);
    ul_wp_block_tick((uint32_t)(t - trk) % NTRK);
    ul_tape_block_tick(t, (uint32_t)(t - trk) % NTRK, n);
    ul_scene_morph_begin(t, (uint32_t)(t - trk) % NTRK);
    ul_smat_block_begin(t, (uint32_t)(t - trk) % NTRK);
    if ((uint32_t)(t - trk) == (uint32_t)song.sel)
        ul_rt_telem_publish(t, (uint32_t)(t - trk) % NTRK);
    {
        uint32_t ti = (uint32_t)(t - trk) % NPART, k2;
        sk_dpan_on[ti] = 0u;
        for (k2 = 0; k2 < n; k2++) sk_dpan_side[ti][k2] = 0;
    }
#endif
    T_SPREAD(t) = t->p[P_SPRD] > 0 && (trk_vmode(t) == V_POLY || trk_vmode(t) == V_UNISON);   /* (SPREAD, mix_spread) */
#if FELUCCA_UNLEASHED
    {
        uint32_t res_slot = (ul_curve_pro && t->engine < NELEM(ENG_RES_SLOT)) ? ENG_RES_SLOT[t->engine] : 0xFFu;
        int16_t res_saved = 0;
        if (res_slot < 8u) {
            res_saved = t->p[P_E0 + res_slot];
            t->p[P_E0 + res_slot] = (int16_t)RES_PRO[clamp(res_saved, 0, 127)];
        }
        {
            uint32_t ti_s = (uint32_t)(t - trk);
            if (ti_s < NTRK && steal_retrim[ti_s]) {
                int32_t old_g = (ul_level_q12(steal_old_lvl[ti_s]) * duell_trim_q12(steal_old_trim[ti_s])) >> 12;
                int32_t new_g = (ul_level_q12(t->p[P_LEVEL]) * duell_trim_q12(ul_ext.duell[ti_s].trim_off)) >> 12;
                uint32_t si;
                uint32_t slen = steal_len[ti_s];
                if (slen > STEAL_LEN)
                    slen = STEAL_LEN;
                if (new_g <= 0) {
                    steal_on[ti_s] = steal_sd_on[ti_s] = steal_dpan_on[ti_s] = 0u;
                } else if (old_g != new_g) {
                    if (steal_on[ti_s])
                        for (si = steal_pos[ti_s]; si < slen; si++)
                            steal_buf[ti_s][si] = (int32_t)(((int64_t)steal_buf[ti_s][si] * old_g) / new_g);
                    if (steal_sd_on[ti_s])
                        for (si = steal_pos[ti_s]; si < slen; si++)
                            steal_side[ti_s][si] = (int32_t)(((int64_t)steal_side[ti_s][si] * old_g) / new_g);
                    if (steal_dpan_on[ti_s])
                        for (si = steal_pos[ti_s]; si < slen; si++)
                            steal_dpan[ti_s][si] = (int32_t)(((int64_t)steal_dpan[ti_s][si] * old_g) / new_g);
                }
                steal_retrim[ti_s] = 0u;
            }
        }
        nr = track_render(t, b, n);
        if (res_slot < 8u)
            t->p[P_E0 + res_slot] = res_saved;
        {
            uint32_t ti2 = (uint32_t)(t - trk) % NTRK, ki;
            int32_t pk = 0;
            uint8_t ef_src = ul_envf_pro[ti2].src;
            if (ef_src == 0u && nr) {
                for (ki = 0; ki < n; ki++) {
                    int32_t av = b[ki] < 0 ? -b[ki] : b[ki];
                    if (av > pk) pk = av;
                }
            } else if (ef_src == 1u) {
                uint32_t mb = ul_ain_w - n;
                for (ki = 0; ki < n; ki++) {
                    int32_t av = ul_ain_ring[(mb + ki) & (UL_AIN_LEN - 1u)];
                    if (av < 0) av = -av;
                    if (av > pk) pk = av;
                }
            } else if (ef_src >= 2u && ef_src <= 9u) {
                pk = ul_envfol_q15[(ef_src - 2u) % NTRK];
            }
            if (ul_envf_pro[ti2].gain != 64u)
                pk = (pk * (int32_t)ul_envf_pro[ti2].gain) >> 6;
            if (pk > 32767) pk = 32767;
            int32_t prev = ul_envfol_q15[ti2];
            int32_t ash = 1 + (ul_envf_pro[ti2].atk >> 5);
            int32_t rsh = 2 + (ul_envf_pro[ti2].rel >> 4);
            ul_envfol_q15[ti2] = (int16_t)(pk > prev ? (prev + ((pk - prev) >> ash)) : (prev - (prev >> rsh)));
        }
    }
#else
    nr = track_render(t, b, n);
#endif
#if FELUCCA_CPU2
    part_cost[(uint32_t)(t - trk) % NTRK] = (uint16_t)(nr * ENG_VCOST[t->engine % NENGINES] + (nr || t->tail ? 60u : 0u));
#endif
    if (nr) {
        uint32_t i1 = (uint32_t)t->p[P_ITYPE], i2 = ins2_type_of(t), i3 = ins3_type_of(t);
        int is_time_fx = (i1 == 33u || i1 == 47u || i1 == 51u || i1 == 55u || i1 == 57u || i1 == 58u ||
                          i2 == 33u || i2 == 47u || i2 == 51u || i2 == 55u || i2 == 57u || i2 == 58u ||
                          i3 == 33u || i3 == 47u || i3 == 51u || i3 == 55u || i3 == 57u || i3 == 58u);
        /* Time/reverb/spectral-freeze inserts get long tail headroom (~4s @ 44.1kHz/CTL=32) instead of 46ms hard cut */
        uint16_t full_tail = is_time_fx ? 5500u : ((i1 | i2 | i3) ? 64u : 16u);
        ul_trk_tail[(uint32_t)(t - trk) % NTRK] = full_tail;
        t->tail = (uint8_t)(full_tail > 255u ? 255u : full_tail);
    }
    else if ((!(ul_trk_tail[(uint32_t)(t - trk) % NTRK] ? (ul_trk_tail[(uint32_t)(t - trk) % NTRK]--) : (t->tail ? (t->tail--) : 0u)) || !(t->p[P_DIST] | t->p[P_ITYPE] | ins2_type_of(t) | ins3_type_of(t))) && !slicer_busy(t)) {
        slicer_track(t, 0, n);                          /* (the SLICER's step clock runs on) */
        if (t->ins_run && !(t->p[P_ITYPE] && ins2_type_of(t) && ins3_type_of(t)))
            ins_rest(t);                                /* TYPE OFF while silent: no fade-out left for the next note */
#if FELUCCA_UNLEASHED
        ul_voc_clear_buf((uint32_t)(t - trk) % NTRK, n);
        if (crv_tf[(uint32_t)(t - trk) % NTRK].mode && !crv_filt[(uint32_t)(t - trk) % NTRK])
            crv_tf_rest((uint32_t)(t - trk) % NTRK);
        ul_smat_block_end(t, (uint32_t)(t - trk) % NTRK);
        ul_scene_morph_end(t, (uint32_t)(t - trk) % NTRK);
        ts_cord_block_end(t, (uint32_t)(t - trk) % NTRK);
        sk_throw_end(t);
        duell_macro_end(t);
        ul_tape_block_end(t, (uint32_t)(t - trk) % NTRK);
        ul_trk_sc_valid[(uint32_t)(t - trk) % NTRK] = 0u;
#endif
        if (MOD(t).on)
            mod_end(t);
        return;
    }
    if (T_SPREAD(t))
        mix_spread(t, b, n SM_ARG(sm));
    else {
#if FELUCCA_UNLEASHED
        uint32_t ti_v = (uint32_t)(t - trk) % NTRK;
#if !defined(__PI32V2__)
        float *bf = ul_trk_f32_m[ti_v];
        int32_t b_pre[CTL], b_voc_pre[CTL];
        for (i = 0; i < n; i++) {
            bf[i] = ul_v_f32_on[ti_v] ? ul_v_f32_m[ti_v][i] : ((float)b[i] * (1.0f / 32768.0f));
            b_voc_pre[i] = b[i];
        }
        ul_trk_f32_m_on[ti_v] = 1u;
#endif
        for (i = 0; i < n; i++) voc_d[i] = 0;
        ul_voc_track_hook(ti_v, b, voc_d, n);
        if (ul_voc_cfg[ti_v].src != VOC_OFF && ul_voc_cfg[ti_v].mix && !ul_voc_track_is_bypassed(ti_v))
            voc_dry_q15 = 32767 - ((int32_t)ul_voc_cfg[ti_v].mix * 32767) / 100;
#if !defined(__PI32V2__)
        {
            for (i = 0; i < n; i++) {
                if (b[i] != b_voc_pre[i])
                    bf[i] += (float)(b[i] - b_voc_pre[i]) * (1.0f / 32768.0f);
            }
            track_dist(t, b, n);
            track_dist_f32(t, bf, n);
            {
                uint32_t pk_i = (uint32_t)(t - trk) % NPART;
                ins_ul_sd[pk_i] = 0;
            }
            if (t->p[P_ITYPE] | ins2_type_of(t) | ins3_type_of(t) | t->ins_run)
                track_insert(t, b, n);
            ul_track_color_f32(t, bf, 0, n);
            for (i = 0; i < n; i++)
                b_pre[i] = b[i];
            slicer_track(t, b, n);
            if (crv_filt[ti_v] || crv_tf[ti_v].mode)
                crv_track_filter(t, b, 0, n);
            ul_modpro_flavour_block(ti_v, b, n);
            if ((pf.mute >> (t - trk)) & 1u)
                perf_mute((uint32_t)(t - trk), b, n);
            for (i = 0; i < n; i++) {
                if (b[i] != b_pre[i])
                    bf[i] += (float)(b[i] - b_pre[i]) * (1.0f / 32768.0f);
            }
            if (ul_duck_gain < 32768 && !(ul_duck_bypass_mask & (1u << ti_v)) && t->engine != ENGI_DRUM && t->engine != ENGI_DRUMX && t->engine != ENGI_HEX) {
                float dg_f = (float)ul_duck_gain * (1.0f / 32768.0f);
                for (i = 0; i < n; i++) {
                    b[i] = mulq15(b[i], ul_duck_gain);
                    bf[i] *= dg_f;
                }
            }
            ul_sc_write_block(ti_v, bf, n);
        }
#else
        track_dist(t, b, n);
        {
            uint32_t pk_i = (uint32_t)(t - trk) % NPART;
            ins_ul_sd[pk_i] = 0;
        }
        if (t->p[P_ITYPE] | ins2_type_of(t) | ins3_type_of(t) | t->ins_run)
            track_insert(t, b, n);                      /* the INSERTs (1 -> 2 -> 3): off, nothing */
        slicer_track(t, b, n);                          /* slicer.c: before the level, pan and sends */
        if (crv_filt[ti_v] || crv_tf[ti_v].mode)
            crv_track_filter(t, b, 0, n);
        ul_modpro_flavour_block(ti_v, b, n);
        if ((pf.mute >> (t - trk)) & 1u)
            perf_mute((uint32_t)(t - trk), b, n);       /* perform.c: a black key in the FX layer */
        if (ul_duck_gain < 32768 && !(ul_duck_bypass_mask & (1u << ti_v)) && t->engine != ENGI_DRUM && t->engine != ENGI_DRUMX && t->engine != ENGI_HEX) {
            for (i = 0; i < n; i++)
                b[i] = mulq15(b[i], ul_duck_gain);
        }
#endif
#else
        track_dist(t, b, n);
        if (t->p[P_ITYPE] | ins2_type_of(t) | ins3_type_of(t) | t->ins_run)
            track_insert(t, b, n);                      /* the INSERTs (1 -> 2 -> 3): off, nothing */
        slicer_track(t, b, n);                          /* slicer.c: before the level, pan and sends */
        if ((pf.mute >> (t - trk)) & 1u)
            perf_mute((uint32_t)(t - trk), b, n);       /* perform.c: a black key in the FX layer */
#endif
    }
    if (!T_SPREAD(t)) {                                /* (the mix's values read after the calls: none is held over
                                                         * them, no spill in the loop: the ISR's cost as before 1.5) */
#if FELUCCA_UNLEASHED
        int32_t lvl = ul_level_q12(t->p[P_LEVEL]), pan = t->p[P_PAN];
        int32_t lvl_send = lvl;
        int32_t gl, gr;
        ul_pan_q12(pan, &gl, &gr);
        int32_t c = ul_send_q15(t->p[P_CHOR]), d = ul_send_q15(t->p[P_DLY]), r = ul_send_q15(t->p[P_REV]), pk = t->peak;
        {
            uint32_t ti = (uint32_t)(t - trk) % NTRK;
            int8_t tr = ul_ext.duell[ti].trim_off;
            float ptrim = (!t->user && !trk_ext_lib[ti])
                        ? ul_preset_trim_f32((uint32_t)t->engine,
                                             (trk_init_flag[ti] || t->preset == 0xFFu) ? 0xFFFEu : (uint32_t)t->preset)
                        : 1.0f;
            float ptrim_send = ptrim > 1.25f ? 1.25f : ptrim;
            if (tr)
                lvl = (lvl * duell_trim_q12(tr)) >> 12;
            if (ts_rt.play_shut[ti] || ul_voc_mod_muted(ti))
                lvl = 0;
            else if (ts_rt.ent_fade_q12[ti] < 4096)
                lvl = (lvl * ts_rt.ent_fade_q12[ti]) >> 12;
            lvl_send = (ptrim_send != 1.0f) ? (int32_t)((float)lvl * ptrim_send + 0.5f) : lvl;
            if (ptrim != 1.0f)
                lvl = (int32_t)((float)lvl * ptrim + 0.5f);
            if (ul_ext.parts_duel) {
                uint32_t on = parts_on_mask(), rk = 0, j;
                if (parts_pop4(on) >= 2u && ((on >> ti) & 1u)) {
                    for (j = 0; j < ti; j++)
                        if ((on >> j) & 1u) rk++;
                    if (rk & 1u) { gl = 0; gr = 4096; }
                    else { gl = 4096; gr = 0; }
                    c = d = r = 0;
                }
            }
        }
#else
        int32_t lvl = LEVEL_Q12[t->p[P_LEVEL] & 127], pan = t->p[P_PAN];
        int32_t gl = 4096 - (pan > 0 ? pan * 64 : 0), gr = 4096 + (pan < 0 ? pan * 64 : 0);
        int32_t c = t->p[P_CHOR] * 258, d = t->p[P_DLY] * 258, r = t->p[P_REV] * 258, pk = t->peak;
#endif
        int32_t xmax = c > d ? c : d;
        xmax = 0x7FFFFFFF / ((xmax > r ? xmax : r) | 1);   /* sends: loud chords at a high LEVEL */
        for (i = 0; i < n; i++) {
            int32_t x = ((b[i] >> 2) * lvl) >> 10, a = x < 0 ? -x : x;   /* pre-shift: 8 loud voices */
#if FELUCCA_UNLEASHED
            int32_t xs_raw = (lvl_send == lvl) ? x : (((b[i] >> 2) * lvl_send) >> 10);
            int32_t xs = clamp(xs_raw, -xmax, xmax);         /* sends: mulq15 would overflow */
#else
            int32_t xs = clamp(x, -xmax, xmax);         /* sends: mulq15 would overflow */
#endif
            if (a > pk)
                pk = a;
            if (c)
                SM(c)[i] += mulq15(xs, c);
            if (d)
                SM(d)[i] += mulq15(xs, d);
            if (r)
                SM(v)[i] += mulq15(xs, r);
            SM(l)[i] += (x * gl) >> 12;
            SM(r)[i] += (x * gr) >> 12;
        }
#if FELUCCA_UNLEASHED
        {
            uint32_t pk_i = (uint32_t)(t - trk) % NPART;
            if (voc_dry_q15 < 32767) {
                for (i = 0; i < n; i++) {
                    if (t->engine == ENGI_DRONE && drone_st[pk_i].sd) drone_st[pk_i].side[i] = mulq15(drone_st[pk_i].side[i], voc_dry_q15);
                    if (t->engine == ENGI_ENSEMBLE && ens_sd[pk_i]) ens_side[pk_i][i] = mulq15(ens_side[pk_i][i], voc_dry_q15);
                    if (t->engine == ENGI_JUNO && juno_sd[pk_i]) juno_side[pk_i][i] = mulq15(juno_side[pk_i][i], voc_dry_q15);
                    if (t->engine == ENGI_MARE && mare_sd[pk_i]) mare_side[pk_i][i] = mulq15(mare_side[pk_i][i], voc_dry_q15);
                    if (t->engine == ENGI_FRODHES && frodhes_sd[pk_i]) frodhes_side[pk_i][i] = mulq15(frodhes_side[pk_i][i], voc_dry_q15);
                    if (t->engine == ENGI_GRIMM && grimm_sd[pk_i]) grimm_side[pk_i][i] = mulq15(grimm_side[pk_i][i], voc_dry_q15);
                    if (t->engine == 7u && wheel_b3_sd[pk_i]) wheel_b3_side[pk_i][i] = mulq15(wheel_b3_side[pk_i][i], voc_dry_q15);
                    if (sk_dpan_on[pk_i]) sk_dpan_side[pk_i][i] = mulq15(sk_dpan_side[pk_i][i], voc_dry_q15);
                }
            }
            if (voc_dry_q15 < 32767) {
                for (i = 0; i < n; i++) {
                    int32_t y = ((voc_d[i] >> 2) * lvl) >> 10;
                    SM(l)[i] += (y * gl) >> 12;
                    SM(r)[i] -= (y * gr) >> 12;
                }
            }
            if (t->engine == ENGI_DRONE && drone_st[pk_i].sd) {
                for (i = 0; i < n; i++) {
                    int32_t y = ((drone_st[pk_i].side[i] >> 2) * lvl) >> 10;
                    SM(l)[i] += (y * gl) >> 12;
                    SM(r)[i] -= (y * gr) >> 12;
                }
            }
            if (t->engine == ENGI_ENSEMBLE && ens_sd[pk_i]) {
                for (i = 0; i < n; i++) {
                    int32_t y = ((ens_side[pk_i][i] >> 2) * lvl) >> 10;
                    if (ul_duck_gain < 32768 && !(ul_duck_bypass_mask & (1u << pk_i)))
                        y = mulq15(y, ul_duck_gain);
                    SM(l)[i] += (y * gl) >> 12;
                    SM(r)[i] -= (y * gr) >> 12;
                }
            }
            if (t->engine == ENGI_JUNO && juno_sd[pk_i]) {
                ul_side_mix_lr(juno_side[pk_i], SM(l), SM(r), n, lvl, gl, gr);
            }
            if (t->engine == ENGI_MARE && mare_sd[pk_i]) {
                ul_side_mix_lr(mare_side[pk_i], SM(l), SM(r), n, lvl, gl, gr);
            }
            if (t->engine == ENGI_FRODHES && frodhes_sd[pk_i]) {
                ul_side_mix_lr(frodhes_side[pk_i], SM(l), SM(r), n, lvl, gl, gr);
            }
            if (t->engine == ENGI_GRIMM && grimm_sd[pk_i]) {
                ul_side_mix_lr(grimm_side[pk_i], SM(l), SM(r), n, lvl, gl, gr);
            }
            if (t->engine == 7u && wheel_b3_sd[pk_i]) {
                ul_side_mix_lr(wheel_b3_side[pk_i], SM(l), SM(r), n, lvl, gl, gr);
            }
            if (ins_ul_sd[pk_i]) {
                for (i = 0; i < n; i++) {
                    int32_t y = ((ins_ul_side[pk_i][i] >> 2) * lvl) >> 10;
                    if (ul_duck_gain < 32768 && !(ul_duck_bypass_mask & (1u << pk_i)) && t->engine != ENGI_DRUM && t->engine != ENGI_DRUMX && t->engine != ENGI_HEX)
                        y = mulq15(y, ul_duck_gain);
                    SM(l)[i] += (y * gl) >> 12;
                    SM(r)[i] -= (y * gr) >> 12;
                }
            }
            if (sk_dpan_on[pk_i]) {
                for (i = 0; i < n; i++) {
                    int32_t y = ((sk_dpan_side[pk_i][i] >> 2) * lvl) >> 10;
                    SM(l)[i] -= (y * gl) >> 12;
                    SM(r)[i] += (y * gr) >> 12;
                }
            }
#if !defined(__PI32V2__)
            {
                uint32_t ti_f = (uint32_t)(t - trk) % NTRK;
                if (ul_trk_f32_m_on[ti_f]) {
                    const float *bf = ul_trk_f32_m[ti_f];
                    float ptrim = (!t->user && !trk_ext_lib[ti_f])
                                ? ul_preset_trim_f32((uint32_t)t->engine,
                                                     (trk_init_flag[ti_f] || t->preset == 0xFFu) ? 0xFFFEu : (uint32_t)t->preset)
                                : 1.0f;
                    float ptrim_send = ptrim > 1.45f ? 1.45f : ptrim;
                    float lvl_base_f = ul_level_q12_f((float)t->p[P_LEVEL]) * (1.0f / 4096.0f);
                    float gl_f = (float)gl * (1.0f / 4096.0f), gr_f = (float)gr * (1.0f / 4096.0f);
                    float cf = (float)c * (1.0f / 32768.0f), df = (float)d * (1.0f / 32768.0f), rf = (float)r * (1.0f / 32768.0f);
                    int8_t tr_f = ul_ext.duell[ti_f].trim_off;
                    float lvl_f, lvl_send_f;
                    uint16_t cur_sig = (uint16_t)((((uint32_t)t->engine & 0x7Fu) << 9) |
                                                  ((trk_init_flag[ti_f] || t->preset == 0xFFu) ? 0x1FFu : ((uint32_t)t->preset & 0x1FFu)));
                    if (tr_f)
                        lvl_base_f *= (float)duell_trim_q12(tr_f) * (1.0f / 4096.0f);
                    if (ts_rt.play_shut[ti_f] || ul_voc_mod_muted(ti_f))
                        lvl_base_f = 0.0f;
                    else if (ts_rt.ent_fade_q12[ti_f] < 4096)
                        lvl_base_f *= (float)ts_rt.ent_fade_q12[ti_f] * (1.0f / 4096.0f);
                    lvl_f = lvl_base_f * ptrim;
                    lvl_send_f = lvl_base_f * ptrim_send;
                    float cur_blk_pk = 0.0f;
                    for (i = 0; i < n; i++) {
                        float ab = bf[i] < 0.0f ? -bf[i] : bf[i];
                        if (ab > cur_blk_pk) cur_blk_pk = ab;
                    }
                    if (!ul_mix_init[ti_f] || ul_mix_prev_sig[ti_f] != cur_sig) {
                        if (!ul_mix_init[ti_f] || ul_mix_prev_pk[ti_f] < 1e-4f || cur_blk_pk < 1e-4f) {
                            ul_mix_prev_l[ti_f] = gl_f;
                            ul_mix_prev_r[ti_f] = gr_f;
                            ul_mix_prev_lv[ti_f] = lvl_f;
                            ul_mix_prev_ls[ti_f] = lvl_send_f;
                            ul_mix_init[ti_f] = 1u;
                        }
                        ul_mix_prev_sig[ti_f] = cur_sig;
                    }
                    ul_mix_prev_pk[ti_f] = cur_blk_pk;
                    {
                        float inv_n = n ? (1.0f / (float)n) : 1.0f;
                        float pgl = ul_mix_prev_l[ti_f], dgl = (gl_f - pgl) * inv_n;
                        float pgr = ul_mix_prev_r[ti_f], dgr = (gr_f - pgr) * inv_n;
                        float plv = ul_mix_prev_lv[ti_f], dlv = (lvl_f - plv) * inv_n;
                        float pls = ul_mix_prev_ls[ti_f], dls = (lvl_send_f - pls) * inv_n;
                        float s_pgl = pgl, s_pgr = pgr, s_plv = plv;
                        for (i = 0; i < n; i++) {
                            pgl += dgl; pgr += dgr; plv += dlv; pls += dls;
                            float xf = bf[i] * plv;
                            float xfs = bf[i] * pls;
                            ul_trk_f32_l[ti_f][i] = xf * pgl;
                            ul_trk_f32_r[ti_f][i] = xf * pgr;
                            ul_trk_f32_c[ti_f][i] = c ? (xfs * cf) : 0.0f;
                            ul_trk_f32_d[ti_f][i] = d ? (xfs * df) : 0.0f;
                            ul_trk_f32_v[ti_f][i] = r ? (xfs * rf) : 0.0f;
                        }
                        if (t->engine == ENGI_DRONE && drone_st[pk_i].sd) {
                            for (i = 0; i < n; i++) {
                                s_pgl += dgl; s_pgr += dgr; s_plv += dlv;
                                float yf = (float)drone_st[pk_i].side[i] * (1.0f / 32768.0f) * s_plv;
                                ul_trk_f32_l[ti_f][i] += yf * s_pgl;
                                ul_trk_f32_r[ti_f][i] -= yf * s_pgr;
                            }
                        }
                        ul_mix_prev_l[ti_f] = gl_f; ul_mix_prev_r[ti_f] = gr_f;
                        ul_mix_prev_lv[ti_f] = lvl_f; ul_mix_prev_ls[ti_f] = lvl_send_f;
                    }
                    if (t->engine == ENGI_ENSEMBLE && ens_sd[pk_i]) {
                        float dg_f = (ul_duck_gain < 32768 && !(ul_duck_bypass_mask & (1u << ti_f))) ? ((float)ul_duck_gain * (1.0f / 32768.0f)) : 1.0f;
                        for (i = 0; i < n; i++) {
                            float yf = (float)ens_side[pk_i][i] * (1.0f / 32768.0f) * lvl_f * dg_f;
                            ul_trk_f32_l[ti_f][i] += yf * gl_f;
                            ul_trk_f32_r[ti_f][i] -= yf * gr_f;
                        }
                    }
                    {
                        const int32_t *sp_p = 0;
                        if (t->engine == ENGI_JUNO && juno_sd[pk_i]) sp_p = juno_side[pk_i];
                        else if (t->engine == ENGI_MARE && mare_sd[pk_i]) sp_p = mare_side[pk_i];
                        else if (t->engine == ENGI_FRODHES && frodhes_sd[pk_i]) sp_p = frodhes_side[pk_i];
                        else if (t->engine == ENGI_GRIMM && grimm_sd[pk_i]) sp_p = grimm_side[pk_i];
                        else if (t->engine == 7u && wheel_b3_sd[pk_i]) sp_p = wheel_b3_side[pk_i];
                        if (sp_p) {
                            for (i = 0; i < n; i++) {
                                float yf = (float)sp_p[i] * (1.0f / 32768.0f) * lvl_f;
                                ul_trk_f32_l[ti_f][i] += yf * gl_f;
                                ul_trk_f32_r[ti_f][i] -= yf * gr_f;
                            }
                        }
                    }
                    if (ins_ul_sd[pk_i]) {
                        float dg_f = (ul_duck_gain < 32768 && !(ul_duck_bypass_mask & (1u << ti_f)) && t->engine != ENGI_DRUM && t->engine != ENGI_DRUMX && t->engine != ENGI_HEX)
                                     ? ((float)ul_duck_gain * (1.0f / 32768.0f)) : 1.0f;
                        for (i = 0; i < n; i++) {
                            float yf = (float)ins_ul_side[pk_i][i] * (1.0f / 32768.0f) * lvl_f * dg_f;
                            ul_trk_f32_l[ti_f][i] += yf * gl_f;
                            ul_trk_f32_r[ti_f][i] -= yf * gr_f;
                        }
                    }
                    if (sk_dpan_on[pk_i] || ul_v_f32_dpan_on[ti_f]) {
                        float dp_sc = (voc_dry_q15 < 32767) ? ((float)voc_dry_q15 * (1.0f / 32767.0f)) : 1.0f;
                        for (i = 0; i < n; i++) {
                            float dp_src = ul_v_f32_dpan_on[ti_f] ? (ul_v_f32_dpan[ti_f][i] * dp_sc)
                                                                   : ((float)sk_dpan_side[pk_i][i] * (1.0f / 32768.0f));
                            float yf = dp_src * lvl_f;
                            ul_trk_f32_l[ti_f][i] -= yf * gl_f;
                            ul_trk_f32_r[ti_f][i] += yf * gr_f;
                        }
                    }
                    if (voc_dry_q15 < 32767) {
                        for (i = 0; i < n; i++) {
                            float yf = (float)voc_d[i] * (1.0f / 32768.0f) * lvl_f;
                            ul_trk_f32_l[ti_f][i] += yf * gl_f;
                            ul_trk_f32_r[ti_f][i] -= yf * gr_f;
                        }
                    }
                    ul_sss_mix_tail_f32(ti_f, ul_trk_f32_l[ti_f], ul_trk_f32_r[ti_f], n);
                    ul_sss_record_block(ti_f, ul_trk_f32_l[ti_f], ul_trk_f32_r[ti_f], n);
                    for (i = 0; i < n; i++) {
                        SM(fl)[i] += ul_trk_f32_l[ti_f][i];
                        SM(fr)[i] += ul_trk_f32_r[ti_f][i];
                        SM(fc)[i] += ul_trk_f32_c[ti_f][i];
                        SM(fd)[i] += ul_trk_f32_d[ti_f][i];
                        SM(fv)[i] += ul_trk_f32_v[ti_f][i];
                    }
                    ul_trk_f32_on[ti_f] = 1u;
                }
            }
#endif
        }
#endif
        t->peak = pk;
    }
    if (pf.thr) {
#if FELUCCA_UNLEASHED && !defined(__PI32V2__)
        int32_t d_pre_th[CTL], v_pre_th[CTL];
        uint32_t ti_th = (uint32_t)(t - trk) % NTRK;
        for (i = 0; i < n; i++) {
            d_pre_th[i] = SM(d)[i];
            v_pre_th[i] = SM(v)[i];
        }
        perf_throw(t, b, SM(d), SM(v), n);
        if (ul_trk_f32_on[ti_th]) {
            for (i = 0; i < n; i++) {
                if (SM(d)[i] != d_pre_th[i]) {
                    float dd = (float)(SM(d)[i] - d_pre_th[i]) * (1.0f / 32768.0f);
                    ul_trk_f32_d[ti_th][i] += dd;
                    SM(fd)[i] += dd;
                }
                if (SM(v)[i] != v_pre_th[i]) {
                    float dv = (float)(SM(v)[i] - v_pre_th[i]) * (1.0f / 32768.0f);
                    ul_trk_f32_v[ti_th][i] += dv;
                    SM(fv)[i] += dv;
                }
            }
        }
#else
        perf_throw(t, b, SM(d), SM(v), n);              /* perform.c: REV / ECHO THROW (1.5.1), the sends towards full */
#endif
    }
#if FELUCCA_UNLEASHED
    ul_smat_block_end(t, (uint32_t)(t - trk) % NTRK);
    ul_scene_morph_end(t, (uint32_t)(t - trk) % NTRK);
    ts_cord_block_end(t, (uint32_t)(t - trk) % NTRK);
    sk_throw_end(t);
    duell_macro_end(t);
    ul_tape_block_end(t, (uint32_t)(t - trk) % NTRK);
#endif
    if (MOD(t).on)
        mod_end(t);                                     /* the stored values back */
}

/* the HOME oscilloscope (ui_graph.c graph_scope): every other sample of the left channel. MENU > DISPLAY > SCOPE (1.2,
 * Discussion #165): OUT (0, the default) what goes out, after MASTER (audio.c audio_block, before the click); MIX the
 * mix before MASTER (and before the FX layer, SPEAKER EQ and the limiter), at the level MASTER at its top gives, so its
 * size does not follow the volume. The click is in neither */
#define SCOPE_N 512u
static int16_t scope_buf[SCOPE_N];
static int16_t scope_buf_r[SCOPE_N] __attribute__((section(".pool")));
static uint32_t scope_w;
static volatile uint8_t scope_mix;
static __attribute__((noinline)) void scope_take_mix(uint32_t n)
{
    uint32_t i;
    for (i = 1; i < n; i += 2u) {                         /* (((x >> 2) * MASTER_FULL) >> 10 is x) */
        scope_buf_r[scope_w & (SCOPE_N - 1u)] = (int16_t)clamp(mix_r[i] + wet[i], -32767, 32767);
        scope_buf[scope_w++ & (SCOPE_N - 1u)] = (int16_t)clamp(mix_l[i] + wet[i], -32767, 32767);
    }
}

#if FELUCCA_UNLEASHED && !defined(__PI32V2__)
/* Fast-math-safe IEEE-754 finite check + subnormal flush for float32 master bus */
static inline int ul_f32_isfinite(float x)
{
    union { float f; uint32_t u; } b;
    b.f = x;
    return (b.u & 0x7F800000u) != 0x7F800000u;
}

static inline float ul_f32_clean(float x, int *had_nonfinite)
{
    union { float f; uint32_t u; } b;
    if (!ul_f32_isfinite(x)) {
        *had_nonfinite = 1;
        return 0.0f;
    }
    b.f = x;
    if ((b.u & 0x7F800000u) == 0u && (b.u & 0x007FFFFFu) != 0u)
        return 0.0f;
    return x;
}

static void ul_master_f32_reset_state(void)
{
    memset(duell_bm_f32.m_lp, 0, sizeof duell_bm_f32.m_lp);
    memset(duell_bm_f32.m_hp, 0, sizeof duell_bm_f32.m_hp);
    memset(ul_trk_sc_ring, 0, sizeof ul_trk_sc_ring);
    memset(ul_trk_sc_valid, 0, sizeof ul_trk_sc_valid);
    memset(duell_bm_f32.s_lp, 0, sizeof duell_bm_f32.s_lp);
    memset(duell_bm_f32.s_hp, 0, sizeof duell_bm_f32.s_hp);
    duell_bm_f32.att = 0.0f;
    memset(&duell_aw_f32, 0, sizeof duell_aw_f32);
    ul_mc_f32.gr_db = ul_mc_f32.slow_db = ul_mc_f32.gr_pk_db = 0.0f;
    ul_mc_f32.g_lin = 1.0f;
    ul_mlim_reset_f32(&ul_mlim_f32);
    memset(&ul_mast_f32, 0, sizeof ul_mast_f32);
    ul_mast_f32.saf_env = UL_DBTP_1_LIN;
    memset(track_dist_f32_st, 0, sizeof track_dist_f32_st);
    memset(ul_mix_init, 0, sizeof ul_mix_init);
    memset(ul_mix_prev_pk, 0, sizeof ul_mix_prev_pk);
    ul_sss_reset_all();
}

static void ul_f32_sanitize_block(float *l, float *r, uint32_t n)
{
    uint32_t i;
    int bad = 0;
    for (i = 0u; i < n; i++) {
        l[i] = ul_f32_clean(l[i], &bad);
        r[i] = ul_f32_clean(r[i], &bad);
    }
    if (bad)
        ul_master_f32_reset_state();
}
#endif

/* the master with the FX layer's effects between its level and master_out (perform.c) */
static __attribute__((noinline)) void perf_master(int32_t *out, uint32_t n)
{
    uint32_t i;
    int32_t mg = fx_usb_fixed ? MASTER_FULL : (int32_t)song.master_q12;   /* (USB LEVEL FIXED: MASTER after) */
#if FELUCCA_UNLEASHED && !defined(__PI32V2__)
    float fl[CTL], fr[CTL];
    float mg_f = (float)mg * (1.0f / 4096.0f);
    int32_t pm_pre_l[CTL], pm_pre_r[CTL];
    for (i = 0; i < n; i++) {
        float w_l = ul_bus_f32_wet_on ? ul_bus_f32_l[i] : ((float)wet[i] * (1.0f / 32768.0f));
        float w_r = ul_bus_f32_wet_on ? ul_bus_f32_r[i] : ((float)wet[i] * (1.0f / 32768.0f));
        fl[i] = (ul_mix_f_l[i] + w_l) * mg_f;
        fr[i] = (ul_mix_f_r[i] + w_r) * mg_f;
    }
#endif
    for (i = 0; i < n; i++) {
        mix_l[i] = (((mix_l[i] + wet[i]) >> 2) * mg) >> 10;
        mix_r[i] = (((mix_r[i] + wet[i]) >> 2) * mg) >> 10;
#if FELUCCA_UNLEASHED && !defined(__PI32V2__)
        pm_pre_l[i] = mix_l[i];
        pm_pre_r[i] = mix_r[i];
#endif
    }
    perf_block(mix_l, mix_r, n);
#if FELUCCA_UNLEASHED && !defined(__PI32V2__)
    {
        for (i = 0; i < n; i++) {
            if (mix_l[i] != pm_pre_l[i])
                fl[i] += (float)(mix_l[i] - pm_pre_l[i]) * (1.0f / 32768.0f);
            if (mix_r[i] != pm_pre_r[i])
                fr[i] += (float)(mix_r[i] - pm_pre_r[i]) * (1.0f / 32768.0f);
        }
        ul_f32_sanitize_block(fl, fr, n);
        ul_fx_route_master_eq_f32(fl, fr, n);
        ul_fx_route_master_width_f32(fl, fr, n);
        duell_bass_mono_f32(fl, fr, n);
        duell_warm_stage_f32(fl, fr, n);
        int lim_on = 0;
        if (song.g[G_DRLVL] > 0) {
            lim_on = ul_master_comp_block_f32(fl, fr, n);
        }
        ul_master_out_f32(fl, fr, n, lim_on);
        ul_f32_sanitize_block(fl, fr, n);
        for (i = 0; i < n && i < UL_W3_MAX_BLK; i++) {
            ul_f32_out_l[i] = fl[i];
            ul_f32_out_r[i] = fr[i];
        }
        ul_f32_out_valid = 1u;
        ul_resamp_tap_f32(ul_f32_out_l, ul_f32_out_r, n, (uint32_t)trk[song.sel % NTRK].seq_idx, song.playing);
        ul_lufs_process_stereo_f32(&ul_lufs_master, ul_f32_out_l, ul_f32_out_r, n);
        for (i = 0; i < n; i++) {
            int32_t ql = clamp((int32_t)lrintf(fl[i] * 32767.0f), -32767, 32767);
            int32_t qr = clamp((int32_t)lrintf(fr[i] * 32767.0f), -32767, 32767);
            out[2u * i] = ql;
            out[2u * i + 1u] = qr;
            mix_l[i] = ql;
            mix_r[i] = qr;
        }
        ul_fft_push_stereo(mix_l, mix_r, n);
    }
#else
    for (i = 0; i < n; i++) {
        int32_t l = mix_l[i], r = mix_r[i];
        master_out(&l, &r);
        out[2u * i] = l;
        out[2u * i + 1u] = r;
    }
#endif
}

/* ---- the second core (bsp/chip/fm1_cpu1.h; after Jangada's, github.com/zednaked/jangada, GPL-3.0) renders some of
 * the parts of each block into its own sums (mx[1]) while this core renders the others; then this core adds them in
 * and goes on (the LFOs' blocks, the FX layer, the buses, the master) as with one core. The sums are integers, so the
 * order they add up in changes nothing: the output is bit for bit one core's. A part's render touches its own state
 * only (its track_t with its SPREAD, ENV SYNC and LFO phase, its voices, its matrix: mod.c MOD, its SPREAD buffer,
 * its engine's memory) and what nobody writes meanwhile (song, the tables); what parts share is done before the
 * split (events_block: the notes, voice stealing; the FX layer's perf_begin) or after it (the LFOs' S&H draw from the
 * shared generator, part by part: voice.c track_lfo_end). tests/dualcore_test.c checks it, under ThreadSanitizer too.
 * Without a second core (the host, the browser, MENU > 2ND CORE OFF, one that did not answer or stopped) C1_RUN takes
 * nothing and this core renders them all */
#if FELUCCA_CPU2
#ifndef C1_RUN
#define C1_ON() 0                                       /* a second core is answering */
#define C1_RUN(fn, arg) 0                               /* hand it fn(arg): 1 = taken */
#define C1_WAIT() 0                                     /* wait for it: 0 = done */
#endif
#ifdef C1_SPLIT
#define FX_C1_SPLIT_CUSTOM 1
#else
#define FX_C1_SPLIT_CUSTOM 0
#define C1_SPLIT() mix_split()
#endif
static uint32_t c1_blocks;                              /* blocks the second core took parts of (console) */

static void c1_parts(uint32_t arg)                      /* arg: the parts (bit k = part k) | n << 8 */
{
    uint32_t i, n = arg >> 8;
    mixsum_t *sm = &mx[1];
    for (i = 0; i < n; i++) {
        sm->l[i] = sm->r[i] = sm->c[i] = sm->d[i] = sm->v[i] = 0;
#if FELUCCA_UNLEASHED && !defined(__PI32V2__)
        sm->fl[i] = sm->fr[i] = sm->fc[i] = sm->fd[i] = sm->fv[i] = 0.0f;
#endif
    }
    for (i = 0; i < NPART; i++)
        if (arg >> i & 1u)
            mix_part(&trk[i], n, sm);
}

static void mc_part_slot(uintptr_t arg)                 /* arg: part_idx | (slot << 4) | (n << 8) */
{
    uint32_t p = (uint32_t)(arg & 0xFu);
    uint32_t slot = (uint32_t)((arg >> 4) & 0xFu);
    uint32_t i, n = (uint32_t)(arg >> 8);
    mixsum_t *sm = &mx[slot];
    for (i = 0; i < n; i++) {
        sm->l[i] = sm->r[i] = sm->c[i] = sm->d[i] = sm->v[i] = 0;
#if FELUCCA_UNLEASHED && !defined(__PI32V2__)
        sm->fl[i] = sm->fr[i] = sm->fc[i] = sm->fd[i] = sm->fv[i] = 0.0f;
#endif
    }
    mix_part(&trk[p], n, sm);
}

/* which parts go to the second core: the split of the last block's costs that leaves the busier core the least; none
 * when that saves less than handing them over costs (C1_HAND) */
#define C1_HAND 40u
static uint32_t mix_split(void)
{
    uint32_t m, i, best = 0, all = 0, lo;
    for (i = 0; i < NPART; i++)
        all += part_cost[i];
    lo = all;
    for (m = 1; m < (1u << NPART) - 1u; m++) {
        uint32_t a = 0, w;
        for (i = 0; i < NPART; i++)
            if (m >> i & 1u)
                a += part_cost[i];
        w = (a > all - a ? a : all - a) + C1_HAND;
        if (w < lo) {
            lo = w;
            best = m;
        }
    }
    return best;
}
#endif

static void (*ul_midi_pc_tick_fn)(void);
static void (*fx_lmid_tick_fn)(uint32_t nsamp);

static void mix_block_inner(int32_t *out, uint32_t n)
{
    uint32_t i;
    int perf;
    int32_t mg = fx_usb_fixed ? MASTER_FULL : (int32_t)song.master_q12;   /* (USB LEVEL FIXED: MASTER after) */
    for (i = 0; i < n; i++) {
        send_c[i] = send_d[i] = send_r[i] = mix_l[i] = mix_r[i] = 0;
#if FELUCCA_UNLEASHED && !defined(__PI32V2__)
#if FELUCCA_CPU2
        mx[0].fl[i] = mx[0].fr[i] = mx[0].fc[i] = mx[0].fd[i] = mx[0].fv[i] = 0.0f;
#else
        ul_mix_f_l[i] = ul_mix_f_r[i] = ul_send_f_c[i] = ul_send_f_d[i] = ul_send_f_v[i] = 0.0f;
#endif
#endif
#if FELUCCA_UNLEASHED && !defined(__PI32V2__)
#ifdef UNLEASHED_UL_AMBI_VBAP_H
        if (i < UL_FOA_BUS_MAX) {
            ul_foa_bus[0][i] = ul_foa_bus[1][i] = ul_foa_bus[2][i] = ul_foa_bus[3][i] = 0.0f;
            {
                uint32_t hc;
                for (hc = 0u; hc < UL_HOA2_CH; hc++) ul_hoa2_bus[hc][i] = 0.0f;
            }
        }
#endif
#endif
    }
    events_block(n);
    if (fx_lmid_tick_fn)
        fx_lmid_tick_fn(n);
    if (ul_midi_pc_tick_fn)
        ul_midi_pc_tick_fn();
#if FELUCCA_UNLEASHED
    ens_blocks++;
    qgp_block(n);
    ul_duck_block(n);
    {
        uint32_t bpm = (uint32_t)clamp(song.g[G_BPM], 30, 300);
        ul_scmp_beat_ph += (uint32_t)(((uint64_t)n * bpm * 106377600ull) >> 16);
        uint8_t nr_ev = ul_nr_tick_block(n, bpm, FS);
        if (nr_ev) {
            if (nr_ev & 4u) {
                track_t *ot = &trk[ul_nr_state.off_track % NTRK];
                trk_note_off(ot, ul_nr_state.off_note);
            }
            {
                uint32_t nt_idx = ul_nr_state.track % NTRK;
                track_t *nt = &trk[nt_idx];
                if (nr_ev & 2u) trk_note_off(nt, ul_nr_state.note);
                if ((nr_ev & 1u) && !part_off(nt_idx)) trk_note_on(nt, ul_nr_state.note, ul_nr_state.vel);
            }
        }
    }
    sk_throw_tick(n);
    ts_cord_tick(n);
    ts_longform_tick(n);
    ul_ain_consume_block(n);
    ul_sing_block_tick(n);
    ul_scene_morph_block_step();
#endif
    perf = perf_begin(n);                               /* the FX hold layer at work (perform.c) */
#if FELUCCA_CPU2
    uint32_t mc_nw = (!FX_C1_SPLIT_CUSTOM && C1_ON()) ? MC_WORKERS() : 0u;
    if (mc_nw >= 2u) {
        uint8_t act[NPART];
        uint32_t n_act = 0u, k, s, used_slots = 0u, coord_mask = (1u << NPART) - 1u;
        for (i = 0; i < NPART; i++) {
            int busy = (part_cost[i] > 0u);
            if (!busy) {
                for (k = 0; k < NVOICE; k++) {
                    if (trk[i].v[k].active) {
                        busy = 1;
                        break;
                    }
                }
            }
            if (busy)
                act[n_act++] = (uint8_t)i;
        }
        /* v5.33 MC threshold: avoid OS worker wake-up jitter on tiny 2-part 32-smp blocks */
        if (n_act >= 3u || (n_act >= 2u && n >= 64u)) {
            uint32_t max_offload = n_act - 1u;
            if (max_offload > MC_PART_SLOTS - 1u)
                max_offload = MC_PART_SLOTS - 1u;
            if (max_offload > mc_nw)
                max_offload = mc_nw;
            /* Keep act[0] (or heaviest part) on coordinator mx[0]; offload act[1..max_offload] to mx[1..3]. */
            mc_parts_busy = 1u;
            for (s = 1u; s <= max_offload; s++) {
                uint32_t p = act[s];
                if (MC_SUBMIT(mc_part_slot, ((uintptr_t)p) | ((uintptr_t)s << 4) | ((uintptr_t)n << 8))) {
                    coord_mask &= ~(1u << p);
                    used_slots |= (1u << s);
                }
            }
            for (i = 0; i < NPART; i++)
                if (coord_mask >> i & 1u)
                    mix_part(&trk[i], n, &mx[0]);
            MC_WAIT_ALL();
            mc_parts_busy = 0u;
            c1_blocks += (used_slots != 0u);
            for (s = 1u; s < MC_PART_SLOTS; s++) {
                if (used_slots >> s & 1u) {
                    const mixsum_t *sm = &mx[s];
                    for (i = 0; i < n; i++) {
                        mix_l[i] += sm->l[i];
                        mix_r[i] += sm->r[i];
                        send_c[i] += sm->c[i];
                        send_d[i] += sm->d[i];
                        send_r[i] += sm->v[i];
#if FELUCCA_UNLEASHED && !defined(__PI32V2__)
                        mx[0].fl[i] += sm->fl[i];
                        mx[0].fr[i] += sm->fr[i];
                        mx[0].fc[i] += sm->fc[i];
                        mx[0].fd[i] += sm->fd[i];
                        mx[0].fv[i] += sm->fv[i];
#endif
                    }
                }
            }
        } else {
            mc_parts_busy = 0u;
            for (i = 0; i < NPART; i++)
                mix_part(&trk[i], n, &mx[0]);
        }
    } else {
        uint32_t m = C1_ON() ? C1_SPLIT() & ((1u << NPART) - 1u) : 0u;
        mc_parts_busy = (m != 0u);
        if (m && !C1_RUN(c1_parts, m | n << 8)) {
            m = 0;
            mc_parts_busy = 0u;
        }
        c1_blocks += m != 0;
        for (i = 0; i < NPART; i++)
            if (!(m >> i & 1u))
                mix_part(&trk[i], n, &mx[0]);
        if (m) {
            const mixsum_t *sm = &mx[1];
            if (C1_WAIT())                                  /* it stopped answering (held from now on): its parts here */
                c1_parts(m | n << 8);
            mc_parts_busy = 0u;
            for (i = 0; i < n; i++) {
                mix_l[i] += sm->l[i];
                mix_r[i] += sm->r[i];
                send_c[i] += sm->c[i];
                send_d[i] += sm->d[i];
                send_r[i] += sm->v[i];
#if FELUCCA_UNLEASHED && !defined(__PI32V2__)
                mx[0].fl[i] += sm->fl[i];
                mx[0].fr[i] += sm->fr[i];
                mx[0].fc[i] += sm->fc[i];
                mx[0].fd[i] += sm->fd[i];
                mx[0].fv[i] += sm->fv[i];
#endif
            }
        }
    }
    for (i = 0; i < NPART; i++)                         /* the LFOs' blocks, part by part (voice.c) */
        track_lfo_end(&trk[i]);
#else
    for (i = 0; i < NPART; i++)                         /* (one core: as 1.6) */
        mix_part(&trk[i], n);
#endif
#if FELUCCA_UNLEASHED
    qgp_end();
#if !defined(__PI32V2__)
#if FELUCCA_CPU2
    for (i = 0; i < n; i++) {
        ul_mix_f_l[i] = mx[0].fl[i];
        ul_mix_f_r[i] = mx[0].fr[i];
        ul_send_f_c[i] = mx[0].fc[i];
        ul_send_f_d[i] = mx[0].fd[i];
        ul_send_f_v[i] = mx[0].fv[i];
    }
#endif
    /* v5.31 CROSS-MORPH: replace Track A + Track B raw buses with morphed stereo output M */
    if (ul_xmorph.enabled && ul_xmorph.trk_a != ul_xmorph.trk_b) {
        uint32_t ta = ul_xmorph.trk_a % NTRK;
        uint32_t tb = ul_xmorph.trk_b % NTRK;
        float al[CTL], ar[CTL], bl[CTL], br[CTL], ml[CTL], mr[CTL];
        for (i = 0u; i < n; i++) {
            al[i] = ul_trk_f32_on[ta] ? ul_trk_f32_l[ta][i] : 0.0f;
            ar[i] = ul_trk_f32_on[ta] ? ul_trk_f32_r[ta][i] : 0.0f;
            bl[i] = ul_trk_f32_on[tb] ? ul_trk_f32_l[tb][i] : 0.0f;
            br[i] = ul_trk_f32_on[tb] ? ul_trk_f32_r[tb][i] : 0.0f;
        }
        ul_xmorph_process_block(al, ar, bl, br, ml, mr, n);
        {
            float xp = ul_xmorph.cur_pos;
            float ga = fm_cosf(xp * (FM_PI * 0.5f));
            float gb = fm_sinf(xp * (FM_PI * 0.5f));
            float sc_a = (float)clamp(trk[ta].p[P_CHOR], 0, 127) * (1.0f / 127.0f);
            float sc_b = (float)clamp(trk[tb].p[P_CHOR], 0, 127) * (1.0f / 127.0f);
            float sd_a = (float)clamp(trk[ta].p[P_DLY],  0, 127) * (1.0f / 127.0f);
            float sd_b = (float)clamp(trk[tb].p[P_DLY],  0, 127) * (1.0f / 127.0f);
            float sv_a = (float)clamp(trk[ta].p[P_REV],  0, 127) * (1.0f / 127.0f);
            float sv_b = (float)clamp(trk[tb].p[P_REV],  0, 127) * (1.0f / 127.0f);
            for (i = 0u; i < n; i++) {
                float dl = ml[i] - (al[i] + bl[i]);
                float dr = mr[i] - (ar[i] + br[i]);
                float ma = 0.5f * (al[i] + ar[i]);
                float mb = 0.5f * (bl[i] + br[i]);
                float dc = (ga - 1.0f) * ma * sc_a + (gb - 1.0f) * mb * sc_b;
                float dd = (ga - 1.0f) * ma * sd_a + (gb - 1.0f) * mb * sd_b;
                float dv = (ga - 1.0f) * ma * sv_a + (gb - 1.0f) * mb * sv_b;
                ul_mix_f_l[i] += dl;
                ul_mix_f_r[i] += dr;
                mix_l[i] += (int32_t)(dl * 32768.0f);
                mix_r[i] += (int32_t)(dr * 32768.0f);
                ul_send_f_c[i] += dc;
                ul_send_f_d[i] += dd;
                ul_send_f_v[i] += dv;
                send_c[i] += (int32_t)(dc * 32768.0f);
                send_d[i] += (int32_t)(dd * 32768.0f);
                send_r[i] += (int32_t)(dv * 32768.0f);
                ul_trk_f32_l[ta][i] = ml[i];
                ul_trk_f32_r[ta][i] = mr[i];
                ul_trk_f32_l[tb][i] = 0.0f;
                ul_trk_f32_r[tb][i] = 0.0f;
            }
        }
    }
#ifdef UNLEASHED_UL_AMBI_VBAP_H
    /* v5.48 Live FOA/HOA2 (ACN/SN3D) & VBAP 2D Spatial Bus (mode==0 preserves bit-identical stereo) */
    {
        uint32_t ti_s, ch_s;
        for (ti_s = 0u; ti_s < NTRK && ti_s < 8u; ti_s++) {
            ul_spatial_cfg_t *sc = &ul_spatial_cfg[ti_s];
            if (!ul_trk_f32_on[ti_s]) continue;
            float az = (((float)sc->az_q7 - 64.0f) * (3.14159265f / 64.0f)) + ul_smat_spataz_off[ti_s] * 3.14159265f;
            float el = ((float)sc->el_q7 - 64.0f) * (1.5707963f / 64.0f);
            for (i = 0u; i < n && i < UL_FOA_BUS_MAX; i++) {
                float sl = ul_trk_f32_l[ti_s][i];
                float sr = ul_trk_f32_r[ti_s][i];
                float mono = 0.5f * (sl + sr);
                if (sc->mode == 0u)
                    continue;
                ul_hoa2_t h = ul_hoa2_encode(mono, az, el);
                ul_foa_t f = { h.ch[0], h.ch[1], h.ch[2], h.ch[3] };
                ul_foa_bus[0][i] += f.w;
                ul_foa_bus[1][i] += f.y;
                ul_foa_bus[2][i] += f.z;
                ul_foa_bus[3][i] += f.x;
                for (ch_s = 0u; ch_s < UL_HOA2_CH; ch_s++)
                    ul_hoa2_bus[ch_s][i] += h.ch[ch_s];
                float nl = sl, nr = sr;
                if (sc->mode == 1u || sc->mode == 3u) {
                    ul_foa_decode_magls_stereo_sr(&f, &sc->magls, (float)FS, &nl, &nr);
                } else if (sc->mode == 2u) {
                    float g1 = 0.7071068f, g2 = 0.7071068f;
                    ul_vbap_2d(sinf(az), cosf(az), -0.7071068f, 0.7071068f, 0.7071068f, 0.7071068f, &g1, &g2);
                    nl = mono * g1 * 1.4142135f;
                    nr = mono * g2 * 1.4142135f;
                }
                float dl = nl - sl, dr = nr - sr;
                ul_mix_f_l[i] += dl;
                ul_mix_f_r[i] += dr;
                mix_l[i] += (int32_t)(dl * 32768.0f);
                mix_r[i] += (int32_t)(dr * 32768.0f);
            }
        }
    }
#endif
    /* v5.33 Live MC Vocal Bus (zero cost when disabled) */
    if (ul_mic_bus.enabled) {
        int16_t mic_in[CTL];
        float mic_l[CTL], mic_r[CTL], mic_thr = 0.0f;
        uint32_t mbase = ul_ain_w - n;
        for (i = 0u; i < n; i++) {
            mic_in[i] = ul_ain_ring[(mbase + i) & (UL_AIN_LEN - 1u)];
            mic_l[i] = 0.0f;
            mic_r[i] = 0.0f;
        }
        uint32_t ti_mc = song.sel % NTRK;
        int root_mc = (int)(trk[ti_mc].p[P_ROOT] % 12);
        if (root_mc < 0) root_mc += 12;
        uint16_t mask_mc = ul_scale_mask_12((int)trk[ti_mc].p[P_SCALE]);
        ul_mic_bus_process(mic_in, n, (float)FS, root_mc, mask_mc, mic_l, mic_r, &mic_thr);
        for (i = 0u; i < n; i++) {
            ul_mix_f_l[i] += mic_l[i];
            ul_mix_f_r[i] += mic_r[i];
            mix_l[i] += (int32_t)(mic_l[i] * 32768.0f);
            mix_r[i] += (int32_t)(mic_r[i] * 32768.0f);
            if (mic_thr > 0.001f) {
                float mm = 0.5f * (mic_l[i] + mic_r[i]) * mic_thr;
                int32_t mq = (int32_t)(mm * 32768.0f);
                ul_send_f_d[i] += mm;
                ul_send_f_v[i] += mm;
                send_d[i] += mq;
                send_r[i] += mq;
            }
        }
    }
    ul_send_f_c_on = 1u;
    ul_send_f_d_on = 1u;
    ul_send_f_v_on = 1u;
#endif
    if (fx_gm_sync_fn)
        fx_gm_sync_fn(n);
    if (fx_gm_render_fn) {
#if !defined(__PI32V2__)
        int32_t gm_pre_l[CTL], gm_pre_r[CTL];
        for (i = 0; i < n; i++) {
            gm_pre_l[i] = mix_l[i];
            gm_pre_r[i] = mix_r[i];
        }
        fx_gm_render_fn(mix_l, mix_r, n);
        for (i = 0; i < n; i++) {
            ul_mix_f_l[i] += (float)(mix_l[i] - gm_pre_l[i]) * (1.0f / 32768.0f);
            ul_mix_f_r[i] += (float)(mix_r[i] - gm_pre_r[i]) * (1.0f / 32768.0f);
        }
#else
        fx_gm_render_fn(mix_l, mix_r, n);
#endif
    }
#endif
    if (perf) {
#if FELUCCA_UNLEASHED && !defined(__PI32V2__)
        int32_t pp_pre_l[CTL], pp_pre_r[CTL], pp_pre_d[CTL], pp_pre_v[CTL];
        for (i = 0; i < n; i++) {
            pp_pre_l[i] = mix_l[i];
            pp_pre_r[i] = mix_r[i];
            pp_pre_d[i] = send_d[i];
            pp_pre_v[i] = send_r[i];
        }
        perf_pre(mix_l, mix_r, send_d, send_r, n);
        for (i = 0; i < n; i++) {
            if (mix_l[i] != pp_pre_l[i])
                ul_mix_f_l[i] += (float)(mix_l[i] - pp_pre_l[i]) * (1.0f / 32768.0f);
            if (mix_r[i] != pp_pre_r[i])
                ul_mix_f_r[i] += (float)(mix_r[i] - pp_pre_r[i]) * (1.0f / 32768.0f);
            if (send_d[i] != pp_pre_d[i])
                ul_send_f_d[i] += (float)(send_d[i] - pp_pre_d[i]) * (1.0f / 32768.0f);
            if (send_r[i] != pp_pre_v[i])
                ul_send_f_v[i] += (float)(send_r[i] - pp_pre_v[i]) * (1.0f / 32768.0f);
        }
#else
        perf_pre(mix_l, mix_r, send_d, send_r, n);
#endif
    }
    fx_buses(send_c, send_d, send_r, wet, n);
    if (hl.side)
        rev_side_mix(mix_l, mix_r, n);                  /* HALL: stereo */
#if FELUCCA_UNLEASHED
    if (qgd.has_side) {
        for (i = 0; i < n; i++) {
            mix_l[i] += qgd.side[i];
            mix_r[i] -= qgd.side[i];
        }
    }
    if (duell_bbd.has_side) {
        for (i = 0; i < n; i++) {
            mix_l[i] += duell_bbd.side[i];
            mix_r[i] -= duell_bbd.side[i];
        }
    }
#endif
    if (scope_mix)
        scope_take_mix(n);
    if (perf) {
        perf_master(out, n);
        return;
    }
#if FELUCCA_UNLEASHED && !defined(__PI32V2__)
    {
        float fl[CTL], fr[CTL];
        float mg_f = (float)mg * (1.0f / 4096.0f);
        int lim_on = 0;
        for (i = 0; i < n; i++) {
            float l0 = ul_mix_f_l[i] + (ul_bus_f32_wet_on ? ul_bus_f32_l[i] : ((float)wet[i] * (1.0f / 32768.0f)));
            float r0 = ul_mix_f_r[i] + (ul_bus_f32_wet_on ? ul_bus_f32_r[i] : ((float)wet[i] * (1.0f / 32768.0f)));
            fl[i] = l0 * mg_f;
            fr[i] = r0 * mg_f;
        }
        ul_f32_sanitize_block(fl, fr, n);
        ul_fx_route_master_eq_f32(fl, fr, n);
        ul_fx_route_master_width_f32(fl, fr, n);
        duell_bass_mono_f32(fl, fr, n);
        duell_warm_stage_f32(fl, fr, n);
        if (song.g[G_DRLVL] > 0) {
            lim_on = ul_master_comp_block_f32(fl, fr, n);
        } else {
            ul_mlim_f32.on = 0;
            ul_mlim_f32.gr_db = 0.0f;
            ul_mc_f32.gr_db = ul_mc_f32.slow_db = ul_mc_f32.gr_pk_db = 0.0f;
            ul_mc_f32.g_lin = 1.0f;
        }
        ul_master_out_f32(fl, fr, n, lim_on);
        ul_f32_sanitize_block(fl, fr, n);
        for (i = 0; i < n && i < UL_W3_MAX_BLK; i++) {
            ul_f32_out_l[i] = fl[i];
            ul_f32_out_r[i] = fr[i];
        }
        ul_f32_out_valid = 1u;
        ul_resamp_tap_f32(ul_f32_out_l, ul_f32_out_r, n, (uint32_t)trk[song.sel % NTRK].seq_idx, song.playing);
        ul_lufs_process_stereo_f32(&ul_lufs_master, ul_f32_out_l, ul_f32_out_r, n);
        for (i = 0; i < n; i++) {
            int32_t ql = (int32_t)lrintf(fl[i] * 32767.0f);
            int32_t qr = (int32_t)lrintf(fr[i] * 32767.0f);
            ql = clamp(ql, -32767, 32767);
            qr = clamp(qr, -32767, 32767);
            out[2u * i] = ql;
            out[2u * i + 1u] = qr;
            mix_l[i] = ql;
            mix_r[i] = qr;
        }
        ul_fft_push_stereo(mix_l, mix_r, n);
        return;
    }
#endif
#if FELUCCA_UNLEASHED
    if (song.g[G_DRLVL] > 0) {
        int lim_on;
        for (i = 0; i < n; i++) {
            mix_l[i] = (((mix_l[i] + wet[i]) >> 2) * mg) >> 10;
            mix_r[i] = (((mix_r[i] + wet[i]) >> 2) * mg) >> 10;
        }
        duell_bass_mono(mix_l, mix_r, n);
        duell_warm_stage(mix_l, mix_r, n);
        lim_on = ul_master_comp_block(mix_l, mix_r, n);
        for (i = 0; i < n; i++) {
            int32_t l = mix_l[i], r = mix_r[i];
            if (lim_on) {
                l = dc_block(l, &dc_l, &dce_l);
                r = dc_block(r, &dc_r, &dce_r);
                if (fx_lowcut) {
                    uint32_t sh = fx_lowcut == 2u ? 5u : 6u;
                    int32_t b = fx_lowcut == 2u ? spk_bass((l + r) >> 1) : 0;
                    l = lowcut1(l, &lc_l1, &lce[0], sh);
                    l = lowcut1(l, &lc_l2, &lce[1], sh) + b;
                    r = lowcut1(r, &lc_r1, &lce[2], sh);
                    r = lowcut1(r, &lc_r2, &lce[3], sh) + b;
                }
                ul_mlim_step(&ul_mlim, &l, &r);
                ul_peak_hold_limit(&l, &r);
                l = ul_soft_sat_2db(l);
                r = ul_soft_sat_2db(r);
            } else {
                master_out(&l, &r);
            }
            out[2u * i] = l;
            out[2u * i + 1u] = r;
            mix_l[i] = l;
            mix_r[i] = r;
        }
        ul_fft_push_stereo(mix_l, mix_r, n);
        return;
    }
    if (ul_ext.bass_mono || ul_ext.warm_amt || duell_aw.a) {
        for (i = 0; i < n; i++) {
            mix_l[i] = (((mix_l[i] + wet[i]) >> 2) * mg) >> 10;
            mix_r[i] = (((mix_r[i] + wet[i]) >> 2) * mg) >> 10;
        }
        duell_bass_mono(mix_l, mix_r, n);
        duell_warm_stage(mix_l, mix_r, n);
        for (i = 0; i < n; i++) {
            int32_t l = mix_l[i], r = mix_r[i];
            master_out(&l, &r);
            out[2u * i] = l;
            out[2u * i + 1u] = r;
            mix_l[i] = l;
            mix_r[i] = r;
        }
        ul_fft_push_stereo(mix_l, mix_r, n);
        return;
    }
#endif
    for (i = 0; i < n; i++) {
        int32_t l = (((mix_l[i] + wet[i]) >> 2) * mg) >> 10;
        int32_t r = (((mix_r[i] + wet[i]) >> 2) * mg) >> 10;
        master_out(&l, &r);
        out[2u * i] = l;
        out[2u * i + 1u] = r;
#if FELUCCA_UNLEASHED
        mix_l[i] = l;
        mix_r[i] = r;
#endif
    }
#if FELUCCA_UNLEASHED
    ul_fft_push_stereo(mix_l, mix_r, n);
#endif
}

static void mix_block(int32_t *out, uint32_t n)
{
#ifdef FL_SIMD_H
    fl_audio_ftz_state_t fl_ftz_st = fl_audio_ftz_enter();
    mix_block_inner(out, n);
    fl_audio_ftz_leave(fl_ftz_st);
#else
    mix_block_inner(out, n);
#endif
}
