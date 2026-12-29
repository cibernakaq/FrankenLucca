/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* Voice allocation, envelopes, LFO and per-track rendering.
 * Runs in the audio ISR.
 *
 * Each synth part has its own NVOICE voices (so MONO / LEGATO / UNISON keep using
 * v[0..]), but only NVOICE of all the parts' voices sound at once: a part that starts
 * a voice while the budget is full takes one from any part (voice_victim): the oldest
 * released voice, else the oldest extra UNISON voice, else the oldest held voice of a
 * POLY part that is not its lowest note. A voice taken from another part fades out
 * over one block (stage 4: the envelope goes to 0, the block's amplitude ramp
 * declicks it); one of the part's own is restarted in place, as before. Extra UNISON
 * voices only start when there is room. */
static uint32_t vage;                                   /* voice ages: one clock for every part */
#if FELUCCA_UNLEASHED
static void qg_reso_track_note(uint32_t note);
static int32_t qgp_pit_of(uint32_t ti);
static int qgp_holds(void);
static int32_t qgp_on_note(track_t *t, uint32_t note, uint32_t vel);
#endif
#if FELUCCA_UNLEASHED
/* Stallion LFO CHAO: non-repeating logistic map x' = 3.96*x*(1-x) glided along half-cosine,
 * isolated from rng() so golden renders remain bit-identical. */
#define ST_CHAO_LO 2566
static int16_t lfo_chao_y[NTRK];
static uint16_t lfo_chao_cx[NTRK];
static uint8_t lfo_chao_half[NTRK];

static inline int32_t st_chao_x(int32_t y)
{
    return clamp((int32_t)(uint16_t)(y + 21845), ST_CHAO_LO, 65535);
}
static inline int32_t st_chao_out(int32_t y)
{
    return clamp((((st_chao_x(y) - ST_CHAO_LO) * 17230) >> 14) - 32768, -32768, 32767);
}
static inline int32_t st_chao_next(int32_t y, uint32_t cx)
{
    int32_t x = st_chao_x(y);
    return (int16_t)((((x * (65536 - x)) >> 16) * 64881 >> 14) + (int32_t)((cx & 0xFFFFu) >> 13) - 4 - 21845);
}
static inline int32_t st_chao_wave(uint32_t ph, int16_t y, uint16_t cx)
{
    int32_t a = st_chao_out(y), b = st_chao_out(st_chao_next(y, cx));
    return a + (((b - a) * ((32767 - osc_sine((ph & 0x7FFFFFFFu) + 0x40000000u)) >> 1)) >> 15);
}
static inline void st_lfo_chao_step(int16_t *y, uint16_t *cx)
{
    *y = (int16_t)st_chao_next(*y, *cx);
    *cx = (uint16_t)(*cx * 25173u + 13849u);
}
#endif

static uint32_t lfo_perlin_cyc[NTRK];
static uint16_t lfo_delay_ms[NTRK], lfo_delay_cnt[NTRK];
static int32_t lfo_fade_q24[NTRK];
static volatile uint8_t ul_voice_alloc_active;
static uint8_t ul_voice_spread[NTRK];
static int32_t v_dc[NTRK][NVOICE] __attribute__((section(".pool")));
static int32_t v_dce[NTRK][NVOICE] __attribute__((section(".pool")));

static void voice_set_spread(uint32_t ti, uint8_t pct)
{
    if (ti < NTRK)
        ul_voice_spread[ti] = pct > 100u ? 100u : pct;
}

static void voice_set_lfo_delay(uint32_t ti, uint16_t ms)
{
    if (ti < NTRK)
        lfo_delay_ms[ti] = ms;
}

static int8_t voice_spread_pan(uint32_t ti, uint32_t vi)
{
    uint8_t sp = ul_voice_spread[ti % NTRK];
    int32_t mag, off;
    uint32_t pair;
    if (!sp)
        return 0;
    mag = ((int32_t)sp * 63 + 50) / 100;
    pair = (vi >> 1) & 3u;
    off = (mag * (int32_t)(4u - pair) + 2) >> 2;
    return (int8_t)((vi & 1u) ? off : -off);
}

static int32_t lfo_perlin_grad(uint32_t ti, uint32_t idx)
{
    uint32_t h = (idx ^ ((ti + 1u) * 0x9E3779B9u)) * 0x85EBCA6Bu;
    h ^= h >> 13;
    h *= 0xC2B2AE35u;
    h ^= h >> 16;
    return (int32_t)((int32_t)h >> 15);   /* -65536..65535 */
}

static int32_t lfo_perlin_wave(uint32_t ti, uint32_t ph)
{
    uint32_t seg = (lfo_perlin_cyc[ti] << 2) + (ph >> 30);
    int32_t t = (int32_t)((ph >> 15) & 32767u);
    int32_t t2 = (t * t) >> 15;
    int32_t t3 = (t2 * t) >> 15;
    int32_t p = 6 * t2 - 15 * t + 10 * 32768;
    int32_t w = ((t3 >> 4) * p) >> 11;
    int32_t g0 = lfo_perlin_grad(ti, seg), g1 = lfo_perlin_grad(ti, seg + 1u);
    int32_t d0 = (g0 * t) >> 15;
    int32_t d1 = (g1 * (t - 32768)) >> 15;
    return clamp(d0 + (((d1 - d0) * w) >> 15), -32767, 32767);
}

#if FELUCCA_UNLEASHED
#if !defined(__PI32V2__) && defined(ENGI_TZFM_LPG) && defined(ENGI_WIND_BOW) && defined(ENGI_TEXTURA)
/* v5.28: Thread-safe F32 bus bridge for pure-F32 internal engines (uses TLS ul_vside for stereo M/S) */
#define UL_DEF_F32_BRIDGE(bname, rfn) \
    static void bname(track_t *t, voice_t *v, float *out_l, float *out_r, uint32_t n, const vmod_t *m) \
    { \
        int32_t buf[CTL]; \
        uint32_t i; \
        if (n > CTL) n = CTL; \
        for (i = 0u; i < n; i++) buf[i] = 0; \
        ul_vside_on = 0u; \
        rfn(t, v, buf, n, m); \
        if (ul_vside_on) { \
            for (i = 0u; i < n; i++) { \
                float mid = (float)buf[i] * (1.0f / 32768.0f); \
                float sid = (float)ul_vside[i] * (1.0f / 32768.0f); \
                out_l[i] += mid - sid; \
                out_r[i] += mid + sid; \
            } \
            ul_vside_on = 0u; \
        } else { \
            for (i = 0u; i < n; i++) { \
                float mid = (float)buf[i] * (1.0f / 32768.0f); \
                out_l[i] += mid; \
                out_r[i] += mid; \
            } \
        } \
    }

UL_DEF_F32_BRIDGE(surge_render_f32,     sg_render)
UL_DEF_F32_BRIDGE(vitalis_render_f32,   vitalis_render)
UL_DEF_F32_BRIDGE(seeds_render_f32,     seeds_render)
UL_DEF_F32_BRIDGE(spectra_render_f32,   spectra_render)
UL_DEF_F32_BRIDGE(vector_render_f32,    vector_render)
UL_DEF_F32_BRIDGE(p5s_render_f32,       p5s_render)
UL_DEF_F32_BRIDGE(vapro_render_f32,     vapro_render)
UL_DEF_F32_BRIDGE(bs2_render_f32,       bs2_render)
UL_DEF_F32_BRIDGE(attractor_render_f32, attractor_render)
UL_DEF_F32_BRIDGE(frodhes_render_f32,   frodhes_render)
UL_DEF_F32_BRIDGE(scanned_render_f32,   scanned_render)
UL_DEF_F32_BRIDGE(grimm_render_f32,     grimm_render)
UL_DEF_F32_BRIDGE(noisepro_render_f32,  noisepro_render)
UL_DEF_F32_BRIDGE(userdsp_render_f32,   userdsp_render)
UL_DEF_F32_BRIDGE(plaits_mi_render_f32, mip_render)
UL_DEF_F32_BRIDGE(rings_mi_render_f32,  mir_render)
UL_DEF_F32_BRIDGE(cs80_render_f32,      cs80_render)
UL_DEF_F32_BRIDGE(mare_render_f32,      mare_render)
UL_DEF_F32_BRIDGE(p600_render_f32,      p600_render)
UL_DEF_F32_BRIDGE(wave_render_f32,      wave_render)
UL_DEF_F32_BRIDGE(wseq_render_f32,      wseq_render)
UL_DEF_F32_BRIDGE(vps_render_f32,       vps_render)
UL_DEF_F32_BRIDGE(terrain_render_f32,   terrain_render)
UL_DEF_F32_BRIDGE(fm6_render_f32,       fm6_render)
UL_DEF_F32_BRIDGE(wheel_ul_render_f32,  wheel_ul_render)
UL_DEF_F32_BRIDGE(wg_render_f32,        wg_render)
UL_DEF_F32_BRIDGE(mie_render_f32,       mie_render)
UL_DEF_F32_BRIDGE(grnsm_render_f32,     grnsm_render)
UL_DEF_F32_BRIDGE(drone_render_f32,     drone_render)

#define UL_ENG_RENDER_F32_INIT \
    [ENGI_PULSAR]    = pulsar_render_f32, \
    [ENGI_TZFM_LPG]  = tzfm_lpg_render_f32, \
    [ENGI_WIND_BOW]  = wind_bow_render_f32, \
    [ENGI_TEXTURA]   = textura_render_f32, \
    [ENGI_BRASS_LIP] = brass_lip_render_f32, \
    [ENGI_SUBHARM]   = subharm_render_f32, \
    [ENGI_GENDYN]    = gendyn_render_f32, \
    [ENGI_CHEBYSHEV] = chebyshev_render_f32, \
    [ENGI_GLISSON]   = glisson_render_f32, \
    [ENGI_LPC_BEND]  = lpc_bend_render_f32, \
    [ENGI_BYTEBEAT]  = bytebeat_render_f32, \
    [ENGI_PHASE_VOC] = phase_voc_render_f32, \
    [ENGI_PLATE_2D]  = plate_2d_render_f32, \
    [ENGI_WAVELET]   = wavelet_render_f32, \
    [ENGI_RAVE_AI]   = rave_ai_render_f32, \
    [ENGI_TAPETRON]  = tapetron_render_f32, \
    [ENGI_COLLIDE_NL]= collide_nl_render_f32, \
    [ENGI_SWARM_3D]  = swarm_3d_render_f32, \
    [ENGI_MOSAIC]    = mosaic_render_f32, \
    [ENGI_VOXPRO]    = voxpro_render_f32, \
    [ENGI_VOXSING]   = voxsing_render_f32, \
    [ENGI_FAUNA]     = fauna_render_f32, \
    [ENGI_MODULARX]  = modularx_render_f32, \
    [ENGI_PIANO_PM]  = piano_pm_render_f32, \
    [ENGI_ADDITIVE64]= additive64_render_f32, \
    [ENGI_WASSERSTEIN]= wasserstein_render_f32, \
    [ENGI_PHISEM]    = phisem_render_f32, \
    [ENGI_ITER_MOD]  = iter_mod_render_f32, \
    [ENGI_QUANTUM]   = quantum_render_f32, \
    [ENGI_PORT_HAM]  = port_ham_render_f32, \
    [ENGI_MORPHO_RD] = morpho_rd_render_f32, \
    [ENGI_HYPER8]    = hyper8_render_f32, \
    [ENGI_SURGE]     = surge_render_f32, \
    [ENGI_VITALIS]   = vitalis_render_f32, \
    [ENGI_SEEDS]     = seeds_render_f32, \
    [ENGI_SPECTRA]   = spectra_render_f32, \
    [ENGI_VECTOR]    = vector_render_f32, \
    [ENGI_P5]        = p5s_render_f32, \
    [ENGI_VAPRO]     = vapro_render_f32, \
    [ENGI_BSMONO]    = bs2_render_f32, \
    [ENGI_ATTRACTOR] = attractor_render_f32, \
    [ENGI_FRODHES]   = frodhes_render_f32, \
    [ENGI_SCANNED]   = scanned_render_f32, \
    [ENGI_GRIMM]     = grimm_render_f32, \
    [ENGI_NOISEPRO]  = noisepro_render_f32, \
    [ENGI_USERDSP]   = userdsp_render_f32, \
    [ENGI_BEADS]     = bsv_render_f32, \
    [ENGI_PRISM]     = plaits_mi_render_f32, \
    [ENGI_RINGS]     = rings_mi_render_f32, \
    [ENGI_STRINGS]   = strings_render_f32, \
    [ENGI_CS80]      = cs80_render_f32, \
    [ENGI_MARE]      = mare_render_f32, \
    [ENGI_P600]      = p600_render_f32, \
    [ENGI_WAVE]      = wave_render_f32, \
    [ENGI_WSEQ]      = wseq_render_f32, \
    [ENGI_VPS]       = vps_render_f32, \
    [ENGI_TERRAIN]   = terrain_render_f32, \
    [ENGI_FM6]       = fm6_render_f32, \
    [ENGI_WHEEL]     = wheel_ul_render_f32, \
    [ENGI_PHYS2]     = wg_render_f32, \
    [ENGI_ELEM]      = mie_render_f32, \
    [ENGI_GRNSM]     = grnsm_render_f32, \
    [ENGI_DRONE]     = drone_render_f32

#define UL_ENG_POST_F32_INIT \
    [ENGI_BEADS]     = bsv_post_f32, \
    [ENGI_RINGS]     = mir_post_f32
#endif
#include "unleashed/lote03/ul_modseq.c"
#include "unleashed/lote12/ul_l45_dsp.c"
#include "unleashed/lote17/ul_modpro.c"
#include "unleashed/ul_f32_bus.h"
#endif

#if !defined(__PI32V2__)
#include "unleashed/ul_vapro_wdf.h"

static float   ul_v_env_f[NTRK][NVOICE];
static int32_t ul_v_env_q24_snap[NTRK][NVOICE];
static float   ul_bend_q8_f[NTRK];

typedef struct {
    ul_tpt_smooth_t cut;
    ul_tpt_smooth_t res;
    ul_tpt_smooth_t lvl;
    uint8_t inited;
    uint8_t eng_snap;
} ul_trk_slew_t;

typedef struct {
    ul_tpt_smooth_t cut;
    ul_tpt_smooth_t pit;
    uint8_t inited;
} ul_voice_slew_t;

static ul_trk_slew_t   ul_trk_slew[NTRK];
static ul_voice_slew_t ul_voice_slew[NTRK][NVOICE];

/* Engine filter cutoff/resonance slot encoding matching MIDI_CC_ENG (0 = none, else slot + 1) */
static const uint8_t UL_FLT_SLOT_ENC[NENGINES] = {
    0x56, 0x00, 0x30, 0x80, 0x50, 0x07, 0x67, 0x00,
    0x80, 0x30, 0x30, 0x34, 0x30,
#if FELUCCA_SLICE
    0x80,
#endif
#if FELUCCA_ADPCM
    0x00,
#endif
#if FELUCCA_UNLEASHED
    0x56, 0x58, 0x78, 0x67, 0x60, 0x67, 0x78, 0x80,
    0x67, 0x56, 0x60, 0x56, 0x20, 0x12, 0x56, 0x50,
    0x57, 0x12, 0x56, 0x31,
    0x34, 0x34, 0x34, 0x23, 0x73, 0x45,
    0x56, 0x56, 0x32,
    0x67, 0x56, 0x34, 0x12,
    0x56, 0x78, 0x67, 0x56, 0x52,
    0x56, 0x52, 0x23, 0x56,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x45,
    0x32, 0x23, 0x67, 0x25, 0x25, 0x24,
    0x80, 0x67, 0x56,
    0x45, 0x35, 0x76, 0x35,                           /* 74..77: BRASS-LIP, SUBHARM, GENDYN, CHEBYSHEV */
    0x34, 0x43, 0x67, 0x45,                           /* 78..81: GLISSON, LPC-BEND, BYTEBEAT, PHASE-VOC */
    0x23, 0x25, 0x23,                                 /* 82..84: PLATE-2D, WAVELET, RAVE-AI */
    0x45, 0x00, 0x00,                                 /* 85..87: TAPE-TRON, COLLIDE-NL, SWARM-3D */
    [ENGI_MODULARX] = 0x56,
    [ENGI_PIANO_PM] = 0x76,
    [ENGI_ADDITIVE64] = 0x16,
    [ENGI_WASSERSTEIN] = 0x57,
    [ENGI_PHISEM]      = 0x54,
    [ENGI_ITER_MOD]    = 0x62,
    [ENGI_QUANTUM]     = 0x72,
    [ENGI_PORT_HAM]    = 0x60,
    [ENGI_MORPHO_RD]   = 0x70,
#endif
};

static inline uint32_t ul_cut_slot_of(uint32_t eng)
{
    uint32_t e = (eng < NENGINES) ? ((uint32_t)UL_FLT_SLOT_ENC[eng] >> 4) : 0u;
    return e ? (e - 1u) : 0xFFu;
}

static inline uint32_t ul_res_slot_of(uint32_t eng)
{
    uint32_t e = (eng < NENGINES) ? ((uint32_t)UL_FLT_SLOT_ENC[eng] & 15u) : 0u;
    return e ? (e - 1u) : 0xFFu;
}

static inline float ul_level_q12_f(float v)
{
    float vc = ul_vp_clampf(v, 0.0f, 127.0f);
    uint32_t i = (uint32_t)vc;
    float f = vc - (float)i;
#if FELUCCA_UNLEASHED
    const uint16_t *tab = ul_curve_pro ? LEVEL_Q12_PRO : LEVEL_Q12;
#else
    const uint16_t *tab = LEVEL_Q12;
#endif
    if (i >= 127u)
        return (float)tab[127];
    return (float)tab[i] + f * ((float)tab[i + 1u] - (float)tab[i]);
}
#endif

static int32_t lfo_wave(track_t *t, uint32_t ph)
{
    switch (t->p[P_LWAVE]) {
    case 1:
        return ul_osc_tri_blamp(ph, 0u);
    case 2:
        return (int32_t)(ph >> 16) - 32768;
    case 3:
        return ph < 0x80000000u ? 32767 : -32767;
    case 4:
        return (int32_t)(t->lfo_rnd >> 16) - 32768;
#if FELUCCA_UNLEASHED
    case 5: {
        uint32_t ti = (uint32_t)(t - trk) % NTRK;
        return st_chao_wave(ph, lfo_chao_y[ti], lfo_chao_cx[ti]);
    }
    case 6: {
        uint32_t ti = (uint32_t)(t - trk) % NTRK;
        return ul_shaper_eval(ti, 0u, ph);
    }
    case 7:
        return lfo_perlin_wave((uint32_t)(t - trk) % NTRK, ph);
    case 8:
        return ul_lfo_v100_wave_lorenz((uint32_t)(t - trk) % NTRK, 0u, ph);
    case 9:
        return ul_lfo_v100_wave_rossler((uint32_t)(t - trk) % NTRK, 0u, ph);
    case 10:
        return ul_lfo_v100_wave_path2d((uint32_t)(t - trk) % NTRK, 0u, ph);
#endif
    default:
        return osc_sine(ph);
    }
}

/* the S&H value of a new LFO cycle. Parts 1..3 draw it from the shared generator (rng); part 4 has its
 * own xorshift, so the shared sequence, which also seeds the engines' noise (PHYS, VOICE, ..), does not
 * depend on part 4's LFO (the golden renders rely on it) */
#define LFO_SHARED_RNG 3u
static uint32_t lfo_rand(track_t *t)
{
    uint32_t s = t->lfo_rnd ? t->lfo_rnd : 0x9E3779B9u;
    if ((uint32_t)(t - trk) < LFO_SHARED_RNG)
        return rng();
    s ^= s << 13;
    s ^= s >> 17;
    s ^= s << 5;
    return s;
}

/* LFO 2 (1.2, #154; params.c N_LSYNC): with SYNC on, one cycle lasts the note value of the tempo (fx.c div_samples:
 * BPM, or the external clock's measured tempo while it runs), whatever RATE says (the matrix's RATE too): the phase
 * advances 2^32 x CTL / cycle a block (two 32-bit divides; the 1-bit truncation of 0xFFFFFFFF drifts by less than a
 * millionth of a cycle a cycle). OFF: RATE's table, as before */
static uint32_t div_samples(uint32_t div);         /* (fx.c) */
static __attribute__((noinline)) uint32_t lfo_sync_inc(const track_t *t)   /* (not inlined: its divides stay out of
                                                                           * the audio ISR's loop over the tracks) */
{
    uint32_t cyc, q, r;
    cyc = div_samples(LSYNC_DIV[(uint32_t)t->p[P_LSYNC] % NELEM(LSYNC_DIV)]);
#if FELUCCA_UNLEASHED
    {
        uint32_t ti = (uint32_t)(t - trk) % NTRK;
        uint8_t dot = ul_lfo_pro[ti][0].dotted;
        if (dot == 1u) cyc = cyc * 3u / 2u;          /* dotted 1/4D (1.5x) */
        else if (dot == 2u) cyc = cyc * 3u / 4u;     /* dotted 1/8D (0.75x) */
        else if (dot == 3u) cyc = cyc * 3u / 8u;     /* dotted 1/16D (0.375x) */
    }
#endif
    cyc = cyc ? cyc : 1u;
    q = 0xFFFFFFFFu / cyc;
    r = 0xFFFFFFFFu % cyc;
    return q * CTL + (r * CTL + CTL) / cyc;
}
#if FELUCCA_UNLEASHED
#include "unleashed/caravel/lfo2_crv.c"
#endif

#if FELUCCA_CPU2
/* the LFO's block, in two: its phase on the part's own core, in track_render (at the RATE the matrix may have moved,
 * mod.c), and the rest after the parts (fx.c mix_block, part by part as before: lfo_rand's shared generator is drawn
 * in the same order on one core or two). Nothing reads the LFO between the two */
#if FELUCCA_UNLEASHED
static uint8_t ul_lfo1_done[NTRK];
static void track_lfo_adv(track_t *t)
{
    uint32_t ti = (uint32_t)(t - trk) % NTRK;
    uint32_t old = t->lfo_ph;
    if (ul_lfo_pro[ti][0].oneshot && ul_lfo1_done[ti]) {
        t->lfo_wrap = 0;
        return;
    }
    t->lfo_ph += t->p[P_LSYNC] ? lfo_sync_inc(t) : LFO_INC[t->p[P_LRATE] & 127];
    t->lfo_wrap = t->lfo_ph < old;
    if (t->lfo_wrap && ul_lfo_pro[ti][0].oneshot) {
        t->lfo_ph = 0xFFFFFFFFu;
        ul_lfo1_done[ti] = 1u;
    }
    if (t->lfo_wrap)
        lfo_perlin_cyc[ti]++;
    if (t->p[P_LWAVE] == 5 && ((t->lfo_ph ^ old) >> 31))
        lfo_chao_half[ti] = 1u;
}
#else
static void track_lfo_adv(track_t *t)
{
    uint32_t old = t->lfo_ph;
    t->lfo_ph += t->p[P_LSYNC] ? lfo_sync_inc(t) : LFO_INC[t->p[P_LRATE] & 127];
    t->lfo_wrap = t->lfo_ph < old;
}
#endif
static void track_lfo_end(track_t *t)
{
    uint32_t ti = (uint32_t)(t - trk) % NTRK;
    if (t->lfo_wrap) {
        t->lfo_wrap = 0;
        t->lfo_prev = (int16_t)mod_sh(t);               /* mod.c SLEW: it glides on from there */
        t->lfo_rnd = lfo_rand(t);
    }
#if FELUCCA_UNLEASHED
    if (lfo_chao_half[ti]) {
        lfo_chao_half[ti] = 0u;
        st_lfo_chao_step(&lfo_chao_y[ti], &lfo_chao_cx[ti]);
    }
    ul_lfo_v100_tick(ti, 0u, t->p[P_LRATE], t->lfo_ph, t->p[P_LWAVE]);
#endif
    t->lfo_val = lfo_wave(t, t->lfo_ph);
    if (t->p[P_LPOL])                                   /* UNI: 0..+1 (the depths reach as far, one way only) */
        t->lfo_val = (t->lfo_val + 32768) >> 1;
#if FELUCCA_UNLEASHED
    if (lfo_delay_cnt[ti]) {
        lfo_delay_cnt[ti]--;
        t->lfo_fade = 0;
        lfo_fade_q24[ti] = 0;
    } else if (t->lfo_fade < 32767) {
        if (t->p[P_LFADE]) {
            lfo_fade_q24[ti] += (int32_t)ENV_LIN[t->p[P_LFADE] & 127];
            if (lfo_fade_q24[ti] >= (1 << 24))
                lfo_fade_q24[ti] = 1 << 24;
            t->lfo_fade = clamp(lfo_fade_q24[ti] >> 9, 0, 32767);
        } else if (lfo_delay_ms[ti]) {
            lfo_fade_q24[ti] += (1 << 24) / 20;
            if (lfo_fade_q24[ti] >= (1 << 24))
                lfo_fade_q24[ti] = 1 << 24;
            t->lfo_fade = clamp(lfo_fade_q24[ti] >> 9, 0, 32767);
        } else {
            t->lfo_fade = 32767;
            lfo_fade_q24[ti] = 1 << 24;
        }
    }
    {
        uint8_t l2_orig = lfo2_cfg[ti].p[L2_RATE];
        int8_t l2_d = ul_sm_lfo2_rate_d[ti];
        if (l2_d) lfo2_cfg[ti].p[L2_RATE] = (uint8_t)clamp((int32_t)l2_orig + l2_d, 0, 127);
        lfo2_tick((uint32_t)(t - trk));
        lfo2_cfg[ti].p[L2_RATE] = l2_orig;
    }
    ul_lfo_v100_tick(ti, 1u, lfo2_cfg[ti].p[L2_RATE], lfo2_st[ti].ph, lfo2_cfg[ti].p[L2_WAVE]);
#else
    if (t->lfo_fade < 32767) {
        int32_t step = (int32_t)(ENV_LIN[t->p[P_LFADE] & 127] >> 9);
        t->lfo_fade = t->p[P_LFADE] ? clamp(t->lfo_fade + (step ? step : 1), 0, 32767) : 32767;
    }
#endif
}
static void track_lfo_tick(track_t *t)                  /* (both at once: the tests) */
{
    track_lfo_adv(t);
    track_lfo_end(t);
}
#else
static void track_lfo_tick(track_t *t)                  /* (one core: the whole block in track_render, as up to 1.6) */
{
    uint32_t old = t->lfo_ph;
    t->lfo_ph += t->p[P_LSYNC] ? lfo_sync_inc(t) : LFO_INC[t->p[P_LRATE] & 127];
    if (t->lfo_ph < old) {
        t->lfo_prev = (int16_t)mod_sh(t);               /* mod.c SLEW: it glides on from there */
        t->lfo_rnd = lfo_rand(t);
#if FELUCCA_UNLEASHED
        lfo_perlin_cyc[(uint32_t)(t - trk) % NTRK]++;
#endif
    }
#if FELUCCA_UNLEASHED
    if (t->p[P_LWAVE] == 5 && ((t->lfo_ph ^ old) >> 31)) {
        uint32_t ti = (uint32_t)(t - trk) % NTRK;
        st_lfo_chao_step(&lfo_chao_y[ti], &lfo_chao_cx[ti]);
    }
    ul_lfo_v100_tick((uint32_t)(t - trk) % NTRK, 0u, t->p[P_LRATE], t->lfo_ph, t->p[P_LWAVE]);
#endif
    t->lfo_val = lfo_wave(t, t->lfo_ph);
    if (t->p[P_LPOL])                                   /* UNI: 0..+1 (the depths reach as far, one way only) */
        t->lfo_val = (t->lfo_val + 32768) >> 1;
#if FELUCCA_UNLEASHED
    {
        uint32_t ti = (uint32_t)(t - trk) % NTRK;
        if (lfo_delay_cnt[ti]) {
            lfo_delay_cnt[ti]--;
            t->lfo_fade = 0;
            lfo_fade_q24[ti] = 0;
        } else if (t->lfo_fade < 32767) {
            if (t->p[P_LFADE]) {
                lfo_fade_q24[ti] += (int32_t)ENV_LIN[t->p[P_LFADE] & 127];
                if (lfo_fade_q24[ti] >= (1 << 24))
                    lfo_fade_q24[ti] = 1 << 24;
                t->lfo_fade = clamp(lfo_fade_q24[ti] >> 9, 0, 32767);
            } else if (lfo_delay_ms[ti]) {
                lfo_fade_q24[ti] += (1 << 24) / 20;
                if (lfo_fade_q24[ti] >= (1 << 24))
                    lfo_fade_q24[ti] = 1 << 24;
                t->lfo_fade = clamp(lfo_fade_q24[ti] >> 9, 0, 32767);
            } else {
                t->lfo_fade = 32767;
                lfo_fade_q24[ti] = 1 << 24;
            }
        }
    }
    {
        uint8_t l2_orig = lfo2_cfg[ti].p[L2_RATE];
        int8_t l2_d = ul_sm_lfo2_rate_d[ti];
        if (l2_d) lfo2_cfg[ti].p[L2_RATE] = (uint8_t)clamp((int32_t)l2_orig + l2_d, 0, 127);
        lfo2_tick((uint32_t)(t - trk));
        lfo2_cfg[ti].p[L2_RATE] = l2_orig;
    }
    ul_lfo_v100_tick((uint32_t)(t - trk) % NTRK, 1u, lfo2_cfg[(uint32_t)(t - trk) % NTRK].p[L2_RATE],
                     lfo2_st[(uint32_t)(t - trk) % NTRK].ph, lfo2_cfg[(uint32_t)(t - trk) % NTRK].p[L2_WAVE]);
#else
    if (t->lfo_fade < 32767) {
        int32_t step = (int32_t)(ENV_LIN[t->p[P_LFADE] & 127] >> 9);
        t->lfo_fade = t->p[P_LFADE] ? clamp(t->lfo_fade + (step ? step : 1), 0, 32767) : 32767;
    }
#endif
}
#endif

/* voices the engine may use (POLY and UNISON): its cap, else all of them */
static uint32_t trk_nvoice(const track_t *t)
{
    uint32_t c = ENGINES[t->engine]->poly;
#if FELUCCA_UNLEASHED
    if (t->engine == ENGI_P600) {
        if (t->p[P_FM4_LEVEL] == 1)
            c = 6u;
        else if (t->p[P_FM4_LEVEL] == 2)
            c = 8u;
    }
#endif
    return c && c < NVOICE ? c : NVOICE;
}
static uint32_t trk_nuni(const track_t *t)
{
#if FELUCCA_UNLEASHED
    if (t->engine == ENGI_P600)
        return trk_nvoice(t) < 8u ? trk_nvoice(t) : 8u;
#endif
    return trk_nvoice(t);
}

/* the part's voice mode: P_VOICE, POLY for an engine of hits (engine_t.oneshot: DRUM) */
static uint32_t trk_vmode(const track_t *t)
{
    return ENGINES[t->engine]->oneshot ? V_POLY : (uint32_t)t->p[P_VOICE];
}

/* ------------------------------------------------- the shared voice budget --- */
static uint32_t voices_busy(void)                       /* sounding voices of all parts (not the fading ones) */
{
    uint32_t p, i, n = 0;
    for (p = 0; p < NPART; p++)
        for (i = 0; i < NVOICE; i++)
            n += trk[p].v[i].active && trk[p].v[i].stage != 4u;
    return n;
}

static uint32_t lowest_held(const track_t *t)           /* index of the lowest held note (the bass), NVOICE = none */
{
    uint32_t i, low = NVOICE;
    for (i = 0; i < NVOICE; i++)
        if (t->v[i].active && t->v[i].gate && (low == NVOICE || t->v[i].note < t->v[low].note))
            low = i;
    return low;
}

/* the voice to give up for a new one (see the top); soft: only released voices and
 * extra voices of other non-POLY parts (also ones left after a mode change).
 * Returns its index, *pp its part; NVOICE = none */
static uint32_t voice_victim(const track_t *self, int soft, track_t **pp)
{
    uint32_t p, i, best = NVOICE, cat = 4;
    for (p = 0; p < NPART; p++) {
        track_t *t = &trk[p];
        uint32_t mode = trk_vmode(t);
        uint32_t low = mode == V_POLY ? lowest_held(t) : NVOICE;
        if (soft && t == self)
            continue;
        for (i = 0; i < NVOICE; i++) {
            const voice_t *v = &t->v[i];
            uint32_t c;
            if (!v->active || v->stage == 4u)
                continue;
            if (!v->gate)
                c = 1;                                  /* released */
            else if (mode != V_POLY && i > 0)
                c = 2;                                  /* extra UNISON, or a voice left by a mode / cap change */
            else if (!soft && mode == V_POLY && i != low)
                c = 3;                                  /* held, not the bass */
            else
                continue;
            if (c < cat || (c == cat && v->age < (*pp)->v[best].age)) {
                cat = c;
                best = i;
                *pp = t;
            }
        }
    }
    return best;
}

static uint32_t voice_kills;                            /* voices given up (budget, overload): console, hostsim */
static void voice_kill(voice_t *v)                      /* fade out over the next block (env_tick stage 4) */
{
    v->gate = 0;
    v->stage = 4;
    voice_kills++;
}

static int voice_alloc_is_active_mode(const track_t *t)
{
#if FELUCCA_UNLEASHED
    return ul_voice_alloc_active || t->p[P_ALLOC] == 3;
#else
    (void)t;
    return 0;
#endif
}

/* the budget is full: free a voice for part t. 0 = nothing to take (soft) */
static int voice_room(track_t *t, int soft)
{
    track_t *vp = 0;
    uint32_t k;
    if (voices_busy() < NVOICE)
        return 1;
    if (voice_alloc_is_active_mode(t))
        soft = 1;
    k = voice_victim(t, soft, &vp);
    if (k == NVOICE)
        return !soft;                                   /* hard: over the budget (cannot happen: each of the
                                                         * NPART < NVOICE parts protects one voice at most) */
    voice_kill(&vp->v[k]);
    return 1;
}

static voice_t *voice_reuse(track_t *t, voice_t *v)
{
    if (v->stage == 4u)
        voice_room(t, 0);                               /* its budget was taken before this block */
    return v;
}

/* POLY allocation (within the engine's voice cap). DRUM: reuse its lane; other engines: the same note.
 * Else a free voice: ROTATE takes
 * the next one round-robin (release tails ring out), REUSE (or any GLIDE) takes
 * the free voice whose last pitch is closest, so poly portamento moves each
 * voice the shortest way. Steal: the oldest released voice, else the oldest
 * held one, never the lowest held note (the bass). A free voice needs room in the
 * shared budget: when the voice to give up is one of this part's, it is restarted
 * in place instead. */
static voice_t *voice_alloc(track_t *t, uint32_t note)
{
    uint32_t i, np = trk_nvoice(t), best = np, low = np, nfree = 0;
    int32_t bd = 0x7FFFFFFF;
    if (t->engine == ENGI_DRUM) {
        voice_t *v = drum_reuse(t, note);
        if (v)
            return voice_reuse(t, v);
    }
#if FELUCCA_UNLEASHED
    if (t->engine == ENGI_DRUMX) {
        voice_t *v = drumx_reuse(t, note);
        if (v)
            return voice_reuse(t, v);
    }
    if (t->engine == ENGI_HEX) {
        voice_t *v = hex_reuse(t, note);
        if (v)
            return voice_reuse(t, v);
    }
#endif
#if FELUCCA_UNLEASHED
    if (t->p[P_ALLOC] == 2) {                           /* POLY2 (Stallion): a new note cuts released tails */
        for (i = 0; i < np; i++)
            if (t->v[i].active && !t->v[i].gate && t->v[i].note != note)
                voice_kill(&t->v[i]);
    }
#endif
    for (i = 0; i < np; i++) {
        if (t->v[i].active && t->v[i].note == note
#if FELUCCA_UNLEASHED
            && (ul_mpe_cur_ch == UL_MCH_NONE || ul_v_mch[(uint32_t)(t - trk) % NTRK][i] == ul_mpe_cur_ch)
#endif
           )
            return voice_reuse(t, &t->v[i]);
        nfree += !t->v[i].active;
    }
    if (nfree && voices_busy() >= NVOICE) {
        track_t *vp = 0;
        int act_only = voice_alloc_is_active_mode(t);
        uint32_t k = voice_victim(t, act_only, &vp);
        if (k < np && vp == t)
            return &t->v[k];                            /* our own: restart it in place (no click) */
        if (k < NVOICE)
            voice_kill(&vp->v[k]);
        else if (act_only)
            return 0;                                   /* ACTIVE: no released voice to free */
    }
    if (t->p[P_ALLOC] == 1 || t->p[P_GLIDE]) {
        for (i = 0; i < np; i++) {
            int32_t d = t->v[i].pitch_cur - (int32_t)note * 16;
            if (t->v[i].active)
                continue;
            d = d < 0 ? -d : d;
            if (!t->v[i].pitch_cur)
                d = 0x7FFFFFF0;                          /* never played: last choice */
            if (d < bd) {
                bd = d;
                best = i;
            }
        }
    } else {
        for (i = 0; i < np && best == np; i++) {
            uint32_t k = (t->rr + i) % np;
            if (!t->v[k].active)
                best = k;
        }
        t->rr = (uint8_t)((best == np ? t->rr : best) + 1u) % np;
    }
    if (best < np)
        return &t->v[best];
    for (i = 0; i < np; i++)                             /* the lowest held note is protected */
        if (t->v[i].gate && (low == np || t->v[i].note < t->v[low].note))
            low = i;
    for (i = 0; i < np; i++)                             /* v5.25 smart steal: weakest released voice first (ties: oldest) */
        if (!t->v[i].gate && t->v[i].stage != 4u &&
            (best == np || t->v[i].env < t->v[best].env ||
             (t->v[i].env == t->v[best].env && t->v[i].age < t->v[best].age)))
            best = i;
    if (best == np && voice_alloc_is_active_mode(t)) {
        for (i = 0; i < np; i++)                         /* ACTIVE: allow stealing an already-fading stage-4 tail, never held voices */
            if (!t->v[i].gate && t->v[i].stage == 4u && (best == np || t->v[i].env < t->v[best].env))
                best = i;
        return best < np ? voice_reuse(t, &t->v[best]) : 0;
    }
    if (best == np)
        for (i = 0; i < np; i++)                         /* oldest held, not the bass */
            if (i != low && (best == np || t->v[i].age < t->v[best].age))
                best = i;
    return voice_reuse(t, &t->v[best == np ? 0 : best]);
}

/* glide: RATE = a fixed speed, TIME = the same time for any interval */
static void glide_set(track_t *t, voice_t *v, int glide)
{
    if (!glide || !v->pitch_cur) {
        v->pitch_cur = v->pitch16;
        v->gstep = 0;
        return;
    }
    if (t->p[P_GLMODE]) {
        int32_t d = v->pitch16 - v->pitch_cur, ticks = 1 + t->p[P_GLIDE] * t->p[P_GLIDE] / 8;
        d = d < 0 ? -d : d;
        v->gstep = d / ticks > 0 ? d / ticks : 1;
    } else {
        v->gstep = 0;
    }
}

#define STEAL_LEN (2u * CTL)
static int32_t steal_buf[NTRK][STEAL_LEN], steal_side[NTRK][STEAL_LEN], steal_dpan[NTRK][STEAL_LEN];
static uint8_t steal_on[NTRK], steal_sd_on[NTRK], steal_dpan_on[NTRK], steal_retrim[NTRK];
static uint8_t steal_pos[NTRK], steal_len[NTRK];
static const uint16_t STEAL_EXP64[64] = {
    32768, 30942, 29215, 27581, 26035, 24573, 23190, 21882,
    20644, 19473, 18366, 17318, 16327, 15390, 14503, 13664,
    12870, 12120, 11410, 10738, 10103, 9501,  8933,  8395,
    7886,  7405,  6950,  6519,  6111,  5726,  5361,  5017,
    4690,  4382,  4090,  3814,  3552,  3305,  3072,  2850,
    2641,  2443,  2256,  2079,  1912,  1753,  1603,  1462,
    1327,  1201,  1081,  967,   860,   758,   662,   571,
    485,   404,   327,   254,   185,   120,   58,    0
};
static int16_t steal_old_lvl[NTRK];
static int8_t steal_old_trim[NTRK];
typedef struct {
    int16_t p[sizeof(trk[0].p) / sizeof(trk[0].p[0])];
#if FELUCCA_UNLEASHED
    int8_t trim_off;
    uint8_t du_eng;
    uint8_t engine;
    uint8_t preset;
#endif
    uint8_t valid;
} xf_snap_t;
static xf_snap_t xf_snap[NTRK];
static void voice_steal_fade(track_t *t, voice_t *v, uint32_t n);

static void voice_start(track_t *t, voice_t *v, uint32_t note, uint32_t vel, int glide)
{
    const engine_t *e = ENGINES[t->engine];
    int sounding = v->active && v->stage != 0;
    if (sounding && !e->oneshot && !glide && v->env_out > 0 &&
        (v->note != note || t->p[P_VOICE] == V_POLY)) {
        voice_steal_fade(t, v, CTL);
        sounding = 0;
    }
#if FELUCCA_UNLEASHED
    int fresh_note = (!sounding || v->stage == 3u);
    int do_snap = 0;
#endif
    uint32_t ph0 = v->ph[0], ph1 = v->ph[1], ph2 = v->ph[2];
    int32_t s0 = v->s[0], s1 = v->s[1], s4 = v->s[4], s5 = v->s[5], s6 = v->s[6], s7 = v->s[7];
    uint32_t keep = e->keep;
    v->note = (uint8_t)note;
    v->vel = (uint8_t)vel;
    v->gate = 1;
    v->active = 1;
    v->stage = 1;
    v->age = ++vage;
    v->pitch16 = (int32_t)note * 16;
    v->mvel = t->m_vel;                                 /* mod.c: the note's VEL and RAND */
    v->mrnd = t->m_rnd;
    t->m_vi = (uint8_t)(v - t->v);
    glide_set(t, v, glide);
    if (!sounding) {
#if FELUCCA_UNLEASHED
        uint32_t ti_s = (uint32_t)(t - trk) % NTRK, vi_s = (uint32_t)(v - t->v) % NVOICE;
        v_dc[ti_s][vi_s] = 0;
        v_dce[ti_s][vi_s] = 0;
        do_snap = (ul_lv_cfg[ti_s].snap_mode && t->p[P_ATK] <= 24);
        /* v5.36: Per-voice ENV Delay/Hold (ms -> CTL blocks) & Poly LFO phase reset */
        ul_env_dly_rem[ti_s][vi_s] = (uint16_t)(((uint32_t)ul_env_pro[ti_s][0].delay_ms * 10u * (FS / 100u)) / (100u * CTL));
        ul_env_hld_rem[ti_s][vi_s] = (uint16_t)(((uint32_t)ul_env_pro[ti_s][0].hold_ms * 10u * (FS / 100u)) / (100u * CTL));
        ul_env2_dly_rem[ti_s][vi_s] = (uint16_t)(((uint32_t)ul_env_pro[ti_s][1].delay_ms * 10u * (FS / 100u)) / (100u * CTL));
        ul_env2_hld_rem[ti_s][vi_s] = (uint16_t)(((uint32_t)ul_env_pro[ti_s][1].hold_ms * 10u * (FS / 100u)) / (100u * CTL));
        ul_lfo_vph[ti_s][vi_s][0] = (uint32_t)t->p[P_LPHASE] << 25;
        ul_lfo_vph[ti_s][vi_s][1] = (uint32_t)lfo2_cfg[ti_s].p[L2_PHASE] << 25;
        ul_lfo_vdone[ti_s][vi_s][0] = 0u;
        ul_lfo_vdone[ti_s][vi_s][1] = 0u;
        ul_lfo_vdly_rem[ti_s][vi_s][0] = (uint16_t)(((uint32_t)ul_lfo_pro[ti_s][0].delay_ms * 10u * (FS / 100u)) / (100u * CTL));
        ul_lfo_vdly_rem[ti_s][vi_s][1] = (uint16_t)(((uint32_t)ul_lfo_pro[ti_s][1].delay_ms * 10u * (FS / 100u)) / (100u * CTL));
        ul_lfo1_done[ti_s] = 0u;
#endif
        v->env = 0;
        v->env_out = 0;
#if !defined(__PI32V2__)
        {
            uint32_t ti_f = (uint32_t)(t - trk), vi_f = (uint32_t)(v - t->v);
            if (ti_f < NTRK && vi_f < NVOICE) {
                ul_v_env_f[ti_f][vi_f] = 0.0f;
                ul_v_env_q24_snap[ti_f][vi_f] = 0;
                ul_voice_slew[ti_f][vi_f].inited = 0u;
            }
        }
#endif
        v->side = t->sp_alt;                            /* SPREAD: left, right, left .. (UNISON: mono_play); a */
        t->sp_alt ^= 1u;                                /* sounding voice keeps its side (no jump) */
    } else {                                            /* sounding: clickless retrigger from current RC level */
#if !defined(__PI32V2__)
        uint32_t ti_f = (uint32_t)(t - trk), vi_f = (uint32_t)(v - t->v);
        if (ti_f < NTRK && vi_f < NVOICE && v->env != ul_v_env_q24_snap[ti_f][vi_f]) {
            ul_v_env_f[ti_f][vi_f] = (float)v->env * (1.0f / 16777216.0f);
            ul_v_env_q24_snap[ti_f][vi_f] = v->env;
        }
#endif
    }
    e->note_on(t, v);
#if FELUCCA_UNLEASHED
    if (do_snap && !e->oneshot && !e->ownenv) {
        uint32_t ti_s = (uint32_t)(t - trk) % NTRK, vi_s = (uint32_t)(v - t->v) % NVOICE;
        v->env = 1 << 24;
        v->stage = 2;
        v->env_out = mulq15(32767, (int32_t)vel * 258);
#if !defined(__PI32V2__)
        if (ti_s < NTRK && vi_s < NVOICE) {
            ul_v_env_f[ti_s][vi_s] = 1.0f;
            ul_v_env_q24_snap[ti_s][vi_s] = v->env;
        }
#endif
    }
#endif
#if FELUCCA_UNLEASHED
    {
        uint32_t ti = (uint32_t)(t - trk) % NTRK, vi = (uint32_t)(v - t->v);
        ul_mpe_ensure_defaults();
        ul_v_mch[ti][vi] = ul_mpe_cur_ch;
        ul_v_poly_at[ti][vi] = 0u;
        ul_v_cc74[ti][vi] = ul_mpe_cur_ch < 16u ? ul_mpe_ch_cc74[ul_mpe_cur_ch] : 64u;
        sk_v_stage2[ti][vi] = 1u;
        if (!sounding) sk_v_env2[ti][vi] = 0;
        ul_mseg_voice_start(ti, vi, fresh_note);
        ul_dual_voice_start(ti, vi, note, fresh_note);
        ul_lv_rt[ti].v_pan[vi] = ul_l4_pan_for(ti, vi, note);
        ul_lv_rt[ti].sost_mask &= ~(1u << vi);
        if (fresh_note) {
            ul_smat_note_on(ti, vi);
            ul_l5_step_on_note(ti);
        }
    }
    fumi_voice_start((uint32_t)(t - trk), (uint32_t)(v - t->v), (uint8_t)note);
    if (!sounding)
        duell_chain_voice_start(t, v);
    else
        duell_cycle_start(t, v);
#endif
    if (sounding && !e->sampled) {                     /* retrigger / steal: keep phases and filter */
        v->ph[0] = ph0;                                 /* states (resetting them clicks) */
        v->ph[1] = ph1;
        v->ph[2] = ph2;
        if (keep & 0x01u)                               /* engine_t.keep: the slots the engines use */
            v->s[0] = s0;
        if (keep & 0x02u)
            v->s[1] = s1;
        if (keep & 0x10u)
            v->s[4] = s4;
        if (keep & 0x20u)
            v->s[5] = s5;
        if (keep & 0x40u)
            v->s[6] = s6;
        if (keep & 0x80u)
            v->s[7] = s7;
    }
}

/* MONO / LEGATO / UNISON: one note on one voice (eight for UNISON, or the
 * engine's voice cap, spread by DETUNE over the same width) */
static void mono_play(track_t *t, uint32_t note, uint32_t vel, int retrig, int glide)
{
    uint32_t mode = (uint32_t)t->p[P_VOICE], nv = mode == V_UNISON ? trk_nuni(t) : 1u, i;
    if (nv > UNISON_MAX)
        nv = UNISON_MAX;
    for (i = 0; i < nv; i++) {
        voice_t *v = &t->v[i];
        int32_t k = 2 * (int32_t)i - (int32_t)(nv - 1u);   /* -7 .. 7 */
        if (nv > 1u && nv < UNISON_MAX)
            k = k * (int32_t)(UNISON_MAX - 1u) / (int32_t)(nv - 1u);   /* fewer voices: the outer ones as wide */
        v->fine = nv > 1u ? k * t->p[P_DETUNE] * 56 / 889 : 0;   /* up to ~±40 cents */
        if (retrig || !v->active || !v->gate) {
            if ((!v->active || v->stage == 4u) && !voice_room(t, i > 0))
                continue;                                   /* no room for this extra UNISON voice */
            /* level: about the same sum for 8 or 4 voices at random phases */
            voice_start(t, v, note, nv >= UNISON_MAX ? vel * 36u / 100u : nv > 1u ? vel / 2u : vel, glide);
            v->side = (uint8_t)(i & 1u);                    /* SPREAD: the detuned voices alternate */
            if (nv > 1u && i && !ENGINES[t->engine]->sampled) {   /* random start phases: */
                static uint32_t seed = 0x1234567u;          /* in phase they stack, evenly spread they cancel */
                seed = seed * 1664525u + 1013904223u;
                v->ph[0] += seed;
            }
        } else {                                            /* legato: new pitch, same envelope */
            v->note = (uint8_t)note;
            v->pitch16 = (int32_t)note * 16;
            v->mvel = t->m_vel;
            v->mrnd = t->m_rnd;
            if (vel > v->vel && nv == 1u)
                v->vel = (uint8_t)vel;
            glide_set(t, v, glide);
#if FELUCCA_UNLEASHED
            if (t->engine == ENGI_ACID)
                acid_legato(t, v);
#endif
        }
    }
    t->mono_note = (uint8_t)note;
}

/* the note the mono stack asks for (PRIO: LAST / LOW / HIGH), 0 = none */
static uint32_t mono_pick(const track_t *t)
{
    uint32_t i, n;
    if (!t->nmono)
        return 0;
    n = t->mono_stack[t->nmono - 1u];
    for (i = 0; i < t->nmono; i++) {
        if (t->p[P_PRIO] == 1 && t->mono_stack[i] < n)
            n = t->mono_stack[i];
        if (t->p[P_PRIO] == 2 && t->mono_stack[i] > n)
            n = t->mono_stack[i];
    }
    return n;
}

static void mono_remove(track_t *t, uint32_t note)
{
    uint32_t j, k = 0;
    for (j = 0; j < t->nmono; j++)
        if (t->mono_stack[j] != note)
            t->mono_stack[k++] = t->mono_stack[j];
    t->nmono = (uint8_t)k;
}

static void voice_lfo_trig_reset(track_t *t)
{
    uint32_t ti = (uint32_t)(t - trk) % NTRK;
    if (!t->p[P_LTRIG]) {
        t->lfo_ph = (uint32_t)t->p[P_LPHASE] << 25;
        lfo_perlin_cyc[ti] = 0u;
    }
    t->lfo_fade = 0;
    lfo_fade_q24[ti] = 0;
    uint32_t dly_eff = lfo_delay_ms[ti] ? (uint32_t)lfo_delay_ms[ti]
#if FELUCCA_UNLEASHED
                     : (uint32_t)ul_lfo_pro[ti][0].delay_ms * 10u;
#else
                     : 0u;
#endif
    lfo_delay_cnt[ti] = (uint16_t)((dly_eff * (FS / 100u)) / (10u * CTL));
#if FELUCCA_UNLEASHED
    lfo2_retrig((uint32_t)(t - trk));
#endif
}

static void trk_note_on_direct(track_t *t, uint32_t note, uint32_t vel)
{
    uint32_t any = 0, i, mode = trk_vmode(t);
    if (t->p[P_MUTE])
        return;
#if FELUCCA_UNLEASHED
    {
        uint32_t ti_on = (uint32_t)(t - trk);
        if (ti_on < NTRK && part_off(ti_on))
            return;
    }
#endif
    if (t->xf_on || t->eng_req != t->engine) {          /* engine switch under way: after the fade */
        for (i = 0; i < t->xp_n && t->xp_note[i] != note; i++)
            ;
        if (i == t->xp_n && t->xp_n < 4u)
            t->xp_n++;
        i = i < t->xp_n ? i : t->xp_n - 1u;             /* (full: the last one is replaced) */
        t->xp_note[i] = (uint8_t)note;
        t->xp_vel[i] = (uint8_t)vel;
        return;
    }
    vel = mod_note(t, note, vel);                       /* the matrix's VEL / KEY / RAND (1.5.6: VEL as a destination) */
#if FELUCCA_UNLEASHED
    {
        static uint32_t ul_spice_live_cnt[NTRK];
        uint32_t ti_sp = (uint32_t)(t - trk);
        if (ti_sp < NTRK && (ul_spice_cfg[ti_sp].spice + ul_spice_mod_off[ti_sp]) > 0) {
            int8_t sv = 0, sc = 0, sd = 0;
            uint32_t h = ul_hash32(ul_spice_cfg[ti_sp].dice_seed, ul_spice_live_cnt[ti_sp]++, (note << 3) | ti_sp);
            int32_t eff = clamp((int32_t)ul_spice_cfg[ti_sp].spice + (int32_t)ul_spice_mod_off[ti_sp], 0, 100);
            sv = (int8_t)(((int32_t)(h & 31u) - 16) * eff / 100);
            sc = (int8_t)(((int32_t)((h >> 5) & 31u) - 16) * eff / 100);
            sd = (int8_t)(((int32_t)((h >> 10) & 15u) - 8) * eff / 100);
            vel = (uint32_t)clamp((int32_t)vel + (int32_t)sv, 15, 127);
            (void)sc; (void)sd;
        }
    }
    if (qgp_holds())
        return;
    {
        int32_t rpit = qgp_on_note(t, note, vel);
        if (rpit)
            note = (uint32_t)clamp((int32_t)note + rpit, 0, 127);
    }
    if (!ENGINES[eng_idx(t->eng_req)]->oneshot)
        qg_reso_track_note(note);
    if (t->engine == ENGI_DRONE && drone_latch_toggle(t, note))
        return;
#endif
    for (i = 0; i < NVOICE; i++)
        any |= t->v[i].gate;
    if (!any)                                          /* fresh phrase: LFO retrigger (TRIG NOTE) and fade */
        voice_lfo_trig_reset(t);
#if FELUCCA_UNLEASHED
    ts_land_push((uint32_t)(t - trk), (uint8_t)note, (uint8_t)vel);
    ts_cord_hold_note((uint32_t)(t - trk));
#endif
    if (mode == V_POLY) {
        voice_t *v = voice_alloc(t, note);
        if (!v)
            return;                                     /* ACTIVE alloc: all voices active/held, drop cleanly */
        t->nmono = 0;                                   /* no stale mono stack after a mode change */
        t->mono_note = 0;
        v->fine = 0;
        voice_start(t, v, note, vel, t->p[P_GLIDE] != 0 && !ENGINES[t->engine]->oneshot);
        return;
    }
    {
        uint32_t sounding = t->mono_note && t->v[0].active && t->v[0].gate, want;
        mono_remove(t, note);
        if (t->nmono >= 8u)
            mono_remove(t, t->mono_stack[0]);
        t->mono_stack[t->nmono++] = (uint8_t)note;
        want = mono_pick(t);
        if (sounding && want == t->mono_note)
            return;                                     /* LOW / HIGH priority: this key does not win */
        if (mode == V_MONO)                             /* MONO: always retrigger, glide when GLIDE is set */
            mono_play(t, want, vel, 1, t->p[P_GLIDE] != 0 || t->slide_glide);
        else                                            /* LEGATO / UNISON: glide only between held notes */
            mono_play(t, want, vel, !sounding, sounding && (t->p[P_GLIDE] != 0 || t->slide_glide));
    }
}

static void trk_note_off_direct(track_t *t, uint32_t note)
{
    uint32_t i, k = 0, mode = trk_vmode(t);
    for (i = 0; i < t->xp_n; i++)                       /* not sounding yet (engine switch): forget it */
        if (t->xp_note[i] != note) {
            t->xp_note[k] = t->xp_note[i];
            t->xp_vel[k++] = t->xp_vel[i];
        }
    t->xp_n = (uint8_t)k;
#if FELUCCA_UNLEASHED
    if (t->engine == ENGI_DRONE && drone_latch_off(t, note))
        return;
#endif
    mono_remove(t, note);                              /* a mode change must not retain a released key */
    if (mode != V_POLY) {
        uint32_t nv = mode == V_UNISON ? trk_nvoice(t) : 1u;
        if (t->mono_note == note) {
            uint32_t next = mono_pick(t);
            if (next) {                                 /* fall back to a held note, legato */
                mono_play(t, next, t->v[0].vel, 0, t->p[P_GLIDE] != 0);
            } else {
                for (i = 0; i < nv; i++)
                    if (t->v[i].gate
#if FELUCCA_UNLEASHED
                        && !(ul_lv_rt[(uint32_t)(t - trk) % NTRK].sost_on && ((ul_lv_rt[(uint32_t)(t - trk) % NTRK].sost_mask >> i) & 1u))
#endif
                       ) {
                        t->v[i].gate = 0;
                        t->v[i].stage = 3;
#if FELUCCA_UNLEASHED
                        {
                            uint32_t ti_r = (uint32_t)(t - trk) % NTRK;
                            if (ul_env_pro[ti_r][0].rel_trig) {
                                t->v[i].stage = 1;
                                t->v[i].env = 0;
                            }
                            if (ul_env_pro[ti_r][1].rel_trig) {
                                sk_v_stage2[ti_r][i] = 1u;
                                sk_v_env2[ti_r][i] = 0;
                            } else {
                                sk_v_stage2[ti_r][i] = 3u;
                            }
                        }
#endif
                    }
                t->mono_note = 0;
            }
        }
    }
    for (i = 0; i < NVOICE; i++)                        /* a fallback above already has its new pitch */
        if (t->v[i].note == note && t->v[i].gate
#if FELUCCA_UNLEASHED
            && (ul_mpe_rel_ch == UL_MCH_NONE || ul_v_mch[(uint32_t)(t - trk) % NTRK][i] == ul_mpe_rel_ch)
            && !(ul_lv_rt[(uint32_t)(t - trk) % NTRK].sost_on && ((ul_lv_rt[(uint32_t)(t - trk) % NTRK].sost_mask >> i) & 1u))
#endif
           ) {
            t->v[i].gate = 0;
            t->v[i].stage = 3;
#if FELUCCA_UNLEASHED
            {
                uint32_t ti_r = (uint32_t)(t - trk) % NTRK;
                if (ul_env_pro[ti_r][0].rel_trig) {
                    t->v[i].stage = 1;
                    t->v[i].env = 0;
                }
                if (ul_env_pro[ti_r][1].rel_trig) {
                    sk_v_stage2[ti_r][i] = 1u;
                    sk_v_env2[ti_r][i] = 0;
                } else {
                    sk_v_stage2[ti_r][i] = 3u;
                }
            }
#endif
        }
}

static void trk_all_off(track_t *t)
{
    uint32_t i;
    for (i = 0; i < NVOICE; i++) {
        t->v[i].gate = 0;
        t->v[i].stage = t->v[i].active ? 3 : 0;
#if FELUCCA_UNLEASHED
        sk_v_stage2[(uint32_t)(t - trk) % NTRK][i] = t->v[i].active ? 3u : 0u;
#endif
    }
    t->nmono = 0;
    t->mono_note = 0;
    t->xp_n = 0;
#if FELUCCA_UNLEASHED
    parts_clear_note_map((uint32_t)(t - trk));
#endif
}

static void trk_note_on(track_t *t, uint32_t note, uint32_t vel)
{
#if FELUCCA_UNLEASHED
    uint32_t src_ti = (uint32_t)(t - trk);
    if (src_ti < NTRK && ul_sartic_try_keyswitch(src_ti, (uint32_t)(t->eng_req % NENGINES), note))
        return;
    if (src_ti < NTRK && ul_xmorph.enabled && ul_xmorph.midi_mirror && !ul_xmorph.in_mirror &&
        ul_xmorph.trk_a == src_ti && ul_xmorph.trk_b != src_ti) {
        ul_xmorph_note_on_trigger(src_ti);
        ul_xmorph.in_mirror = 1u;
        trk_note_on_direct(&trk[ul_xmorph.trk_b % NTRK], note, vel);
        ul_xmorph.in_mirror = 0u;
    } else if (src_ti < NTRK && ul_xmorph.enabled && ul_xmorph.trk_a == src_ti) {
        ul_xmorph_note_on_trigger(src_ti);
    }
    int32_t pm = parts_mode();
    if ((pm == PT_RR || pm == PT_RND) && src_ti < NTRK) {
        uint32_t pool = parts_rr_pool();
        if (pool && (src_ti == (song.sel % NTRK) || ((pool >> src_ti) & 1u))) {
            uint32_t dst_ti = parts_rr_pick(pm == PT_RND);
            parts_note_mask[src_ti][note & 127u] |= (uint8_t)(1u << dst_ti);
            trk_note_on_direct(&trk[dst_ti], note, vel);
            return;
        }
    }
#endif
    trk_note_on_direct(t, note, vel);
}

static void trk_note_off(track_t *t, uint32_t note)
{
#if FELUCCA_UNLEASHED
    uint32_t src_ti = (uint32_t)(t - trk);
    if (src_ti < NTRK && ul_xmorph.enabled && ul_xmorph.midi_mirror && !ul_xmorph.in_mirror &&
        ul_xmorph.trk_a == src_ti && ul_xmorph.trk_b != src_ti) {
        ul_xmorph.in_mirror = 1u;
        trk_note_off_direct(&trk[ul_xmorph.trk_b % NTRK], note);
        ul_xmorph.in_mirror = 0u;
    }
    if (src_ti < NTRK) {
        uint32_t pm = parts_note_mask[src_ti][note & 127u];
        if (pm) {
            uint32_t ti;
            parts_note_mask[src_ti][note & 127u] = 0u;
            for (ti = 0; ti < NTRK; ti++)
                if ((pm >> ti) & 1u)
                    trk_note_off_direct(&trk[ti], note);
            if ((pm >> src_ti) & 1u)
                return;
        }
    }
#endif
    trk_note_off_direct(t, note);
}

/* engine switch, at each block start (events_block), before any note of the block. The UI writes
 * eng_req and the new engine's P_E0..P_E7 together (IRQ off). The part's sounding voices (released by
 * the preset change) then fade out over XF_BLOCKS blocks on the old engine, rendered with its own
 * parameters (pe_old: an engine never reads another engine's values, which index its tables); only
 * then the engine switches and the notes that came during the fade start on it. A part with nothing
 * sounding switches at once. */
#define XF_BLOCKS 4u                                    /* 4 x 32 samples: 2.9 ms */
static void engine_block(track_t *t)
{
    uint32_t i, any = 0;
    if (t->xf_on || t->eng_req != t->engine) {
        if (!t->xf_on) {
            for (i = 0; i < NVOICE; i++)
                any |= t->v[i].active;
            if (any) {
                t->xf_on = 1;
                t->xf = XF_BLOCKS;
                return;
            }
        } else if (t->xf) {
            return;                                     /* still fading (track_render counts down) */
        }
        for (i = 0; i < NVOICE; i++) {                  /* faded to 0: gone */
            voice_t *v = &t->v[i];
            v->active = v->gate = 0;
            v->stage = 0;
            v->env = v->env_out = 0;
        }
        t->engine = eng_idx(t->eng_req);
        eng_mem_claim(t);                               /* its state region, before the waiting notes */
        t->xf_on = 0;
        t->nmono = 0;
        t->mono_note = 0;
        {
            uint32_t n = t->xp_n;
            t->xp_n = 0;
            for (i = 0; i < n; i++)
                trk_note_on_direct(t, t->xp_note[i], t->xp_vel[i]);
        }
    }
    eng_mem_claim(t);                                   /* (an engine set directly: power-on, a test) */
    if (t->engine != ENGI_FM6)                          /* the audio-owned effective patch expires outside FM6 */
        fm6_eff_drop(t);
    for (i = 0; i < 8u; i++)                            /* the engine's own values, for a later fade */
        t->pe_old[i] = t->p[P_E0 + i];
    {
        uint32_t ti = (uint32_t)(t - trk);
        if (ti < NTRK && !t->xf_on && t->eng_req == t->engine) {
            uint32_t k, np = sizeof(t->p) / sizeof(t->p[0]);
            for (k = 0; k < np; k++)
                xf_snap[ti].p[k] = t->p[k];
#if FELUCCA_UNLEASHED
            xf_snap[ti].trim_off = ul_ext.duell[ti].trim_off;
            xf_snap[ti].du_eng = ul_dual_cfg[ti].eng;
            xf_snap[ti].engine = t->engine;
            xf_snap[ti].preset = t->preset;
#endif
            xf_snap[ti].valid = 1u;
        }
    }
}

/* ENV SYNC (1.5, #175; P_ESYNC, params.c ESYNC_NAMES): ATK DEC REL as note values of the tempo (BPM, or the external
 * clock's measured tempo: fx.c beat_samples, as LFO 2 SYNC). The part's three steps (t->esync_k), made once a block
 * before its voices (track_render), as gen_tables.py makes ENV_LIN / ENV_EXP for a time in ms:
 * the attack's linear step 2^24 CTL / T (rounded), the decay's and release's 1 - e^-x (x = 4.6 CTL / T: ~99 % of the way
 * after T), here as x - x^2/2 + x^3/6 - x^4/24 (x <= 0.33 at the shortest, 1/64T at 240 BPM: under 0.04 % off). The
 * coefficient is Q16 as ENV_EXP's: past ~2 s it is a few units, the time within half of one (4BAR at 90 BPM: 2.5 %).
 * Value 0 (and a time below a block) takes the tables' 0, as with SYNC OFF. OFF: the tables' values, as before (looked
 * up once a block here instead of once a voice in env_tick: the same numbers) */
static uint32_t beat_samples(void);                /* (fx.c) */
_Static_assert(CTL == 32, "esync_one: 4.6 CTL in Q16 is 9646899");
#if FELUCCA_CPU2
#define T_ESYNC(t) ((t)->esync_k)                       /* the part's own (two cores render parts at once) */
#else
static uint32_t esync_k[3];      /* ATK's step, DEC's and REL's coefficient (Q16): the part's, this block (env_tick) */
#define T_ESYNC(t) esync_k                              /* (one core: one for the part rendering, as up to 1.6) */
#endif
static uint32_t esync_one(uint32_t quarter, int32_t v, uint32_t i)
{
    uint32_t u = ESYNC_UNITS[esync_idx(v)], T = quarter * u / 96u, x, x2, x3, x4;   /* T: samples */
    if (T < CTL)
        return i ? ENV_EXP[0] : ENV_LIN[0];
    if (!i)
        return ((1u << 24) * CTL + T / 2u) / T;
    x = (9646899u + T / 2u) / T;                        /* 4.6 CTL (CTL 32), Q16, rounded */
    if (x > 49152u)                                     /* (below ~200 samples: 0.75, the series 0.3 % low) */
        x = 49152u;
    x2 = x * x >> 16;
    x3 = x2 * x >> 16;
    x4 = x3 * x >> 16;
    x = x - x2 / 2u + x3 / 6u - x4 / 24u;
    return x < 1u ? 1u : x > 65535u ? 65535u : x;
}
static __attribute__((noinline)) void esync_coef(track_t *t)   /* (not inlined: its divides stay out of the
                                                                    * audio ISR's loop over the voices) */
{
    const int16_t *p = t->p;
    if (p[P_ESYNC]) {
        uint32_t q = beat_samples();
        T_ESYNC(t)[0] = esync_one(q, p[P_ATK], 0);
        T_ESYNC(t)[1] = esync_one(q, p[P_DEC], 1);
        T_ESYNC(t)[2] = esync_one(q, p[P_REL], 2);
    } else {                                            /* OFF: the tables, as always (PRO or STOCK curve) */
#if FELUCCA_UNLEASHED
        T_ESYNC(t)[0] = ul_env_lin(p[P_ATK]);
        T_ESYNC(t)[1] = ul_env_exp(p[P_DEC]);
        T_ESYNC(t)[2] = ul_env_exp(p[P_REL]);
#else
        T_ESYNC(t)[0] = ENV_LIN[p[P_ATK] & 127];
        T_ESYNC(t)[1] = ENV_EXP[p[P_DEC] & 127];
        T_ESYNC(t)[2] = ENV_EXP[p[P_REL] & 127];
#endif
    }
}

#if FELUCCA_UNLEASHED
#include "unleashed/duell_chain.c"
#include "unleashed/lote04/ul_dual_dsp.c"
static int sk_env2_active(const track_t *t)
{
    uint32_t k;
    for (k = 0; k < NMSLOT; k++)
        if (t->p[P_M1SRC + 3u * k] == MS_ENV2 && t->p[P_M1DST + 3u * k] && t->p[P_M1AMT + 3u * k])
            return 1;
    return 0;
}
static int32_t env2_tick(uint32_t ti, uint32_t vi, const ul_skiff_trk_t *sk)
{
    int32_t e = sk_v_env2[ti][vi], sus = (int32_t)sk->eg2_sus << 17;
    const ul_env_pro_cfg_t *ep = &ul_env_pro[ti % UL_ELP_NTRK][1];
    uint8_t stg = sk_v_stage2[ti][vi];
    if (stg == 1u && ep->delay_ms && vi < UL_ELP_NVOICE && ul_env2_dly_rem[ti][vi] > 0u) {
        ul_env2_dly_rem[ti][vi]--;
        return 0;
    }
    switch (stg) {
    case 1: {
        int32_t atk = (int32_t)sk->eg2_atk;
        if (ep->vel_to_atk) {
            int32_t vel = (int32_t)trk[ti % NTRK].v[vi % NVOICE].vel;
            atk = clamp(atk - ((vel - 64) * ep->vel_to_atk) / 64, 0, 127);
        }
        e += (int32_t)ul_env_lin((uint8_t)atk);
        if (e >= (1 << 24)) { e = 1 << 24; sk_v_stage2[ti][vi] = 2u; }
        break;
    }
    case 2:
        if (ep->hold_ms && vi < UL_ELP_NVOICE && ul_env2_hld_rem[ti][vi] > 0u) {
            ul_env2_hld_rem[ti][vi]--;
            break;
        }
        {
            int32_t dec = (int32_t)sk->eg2_dec;
            if (ep->key_to_dec) {
                int32_t nt = (int32_t)trk[ti % NTRK].v[vi % NVOICE].note;
                dec = clamp(dec - ((nt - 60) * ep->key_to_dec) / 36, 0, 127);
            }
            e += mulq16(sus - e, ul_env_exp((uint8_t)dec));
        }
        break;
    case 3:
        e -= mulq16(e, ul_env_exp(sk->eg2_rel));
        if (e < (1 << 12)) { e = 0; sk_v_stage2[ti][vi] = 0u; }
        break;
    default:
        e = 0;
        break;
    }
    sk_v_env2[ti][vi] = e;
    int32_t q15 = e >> 9;
    return ep->curve ? ul_env_shape_q15(q15, ep->curve) : q15;
}
#endif

/* one control tick (CTL samples) of the amplitude envelope; returns Q15 */
static int32_t env_tick(track_t *t, voice_t *v, int32_t ef)
{
    const int16_t *p = t->p;
#if !defined(__PI32V2__)
    uint32_t ti_f = (uint32_t)(t - trk), vi_f = (uint32_t)(v - t->v);
    if (ti_f < NTRK && vi_f < NVOICE) {
        float e_f = (v->env == ul_v_env_q24_snap[ti_f][vi_f])
                  ? ul_v_env_f[ti_f][vi_f]
                  : ((float)v->env * (1.0f / 16777216.0f));
        float sus_f = ul_vp_clampf(ul_pf_get(t, P_SUS) * (1.0f / 128.0f), 0.0f, 1.0f);
        switch (v->stage) {
        case 1: {
#if FELUCCA_UNLEASHED
            if (ul_env_dly_rem[ti_f][vi_f]) {
                ul_env_dly_rem[ti_f][vi_f]--;
                e_f = 0.0f;
                break;
            }
#endif
            /* Authentic Analog RC charge curve targeting 1.25 asymptote (reaches 1.0 in exact attack time) */
            uint32_t atk_step = (ef == 4096) ? T_ESYNC(t)[0] : drift_scale_step(T_ESYNC(t)[0], (uint32_t)(8192 - ef));
            float step_f = (float)atk_step * (1.0f / 16777216.0f);
#if FELUCCA_UNLEASHED
            {
                int8_t v2a = ul_env_pro[ti_f][0].vel_to_atk;
                if (v2a) {
                    float vn = ((float)v->vel - 64.0f) * (1.0f / 64.0f);
                    float sc = 1.0f + vn * ((float)v2a * (1.0f / 64.0f));
                    step_f *= ul_vp_clampf(sc, 0.25f, 4.0f);
                }
            }
#endif
            if (step_f >= 0.999f) {
                e_f = 1.0f;
                v->stage = 2;
            } else {
                float alpha = 1.0f - fm_expf(-1.6094379f * step_f); /* ln(1.25 / 0.25) = ln(5) */
                if (alpha < 1e-6f) alpha = 1e-6f;
                if (alpha > 0.85f) alpha = 0.85f;
                e_f += alpha * (1.25f - e_f);
                if (e_f >= 1.0f) {
                    e_f = 1.0f;
                    v->stage = 2;
                }
            }
            break;
        }
        case 2: {
#if FELUCCA_UNLEASHED
            if (ul_env_hld_rem[ti_f][vi_f]) {
                ul_env_hld_rem[ti_f][vi_f]--;
                e_f = 1.0f;
                break;
            }
#endif
            /* Classic RC exponential decay toward sustain (or 0 when env_loop is active) */
            uint32_t dec_k = (ef == 4096) ? T_ESYNC(t)[1] : drift_scale_step(T_ESYNC(t)[1], (uint32_t)(8192 - ef));
            float k_f = ul_vp_clampf((float)dec_k * (1.0f / 65536.0f), 0.0f, 1.0f);
#if FELUCCA_UNLEASHED
            {
                int8_t k2d = ul_env_pro[ti_f][0].key_to_dec;
                if (k2d) {
                    float kn = ((float)v->note - 60.0f) * (1.0f / 36.0f);
                    float sc = 1.0f + kn * ((float)k2d * (1.0f / 64.0f));
                    k_f = ul_vp_clampf(k_f * ul_vp_clampf(sc, 0.25f, 4.0f), 0.0f, 1.0f);
                }
            }
#endif
#if FELUCCA_UNLEASHED
            float tgt_f = ul_lv_cfg[ti_f].env_loop ? 0.0f : sus_f;
            e_f += k_f * (tgt_f - e_f);
            if (ul_lv_cfg[ti_f].env_loop && v->gate && e_f <= (1.0f / 256.0f)) {
                v->stage = 1;
                e_f = 0.0f;
            }
#else
            e_f += k_f * (sus_f - e_f);
#endif
            break;
        }
        case 3: {
            /* Classic RC exponential release */
            uint32_t rel_k = (ef == 4096) ? T_ESYNC(t)[2] : drift_scale_step(T_ESYNC(t)[2], (uint32_t)(8192 - ef));
            float k_f = ul_vp_clampf((float)rel_k * (1.0f / 65536.0f), 0.0f, 1.0f);
            e_f -= k_f * e_f;
            if (e_f < (1.0f / 4096.0f)) {
                e_f = 0.0f;
                v->stage = 0;
                v->active = 0;
            }
            break;
        }
        case 4:
            e_f = e_f * 0.875f - (1.0f / 512.0f);
            if (e_f <= 0.0f) {
                e_f = 0.0f;
                v->stage = 0;
                v->active = 0;
            }
            break;
        default:
            e_f = 0.0f;
            break;
        }
        e_f = ul_vp_clampf(e_f, 0.0f, 1.0f);
        ul_v_env_f[ti_f][vi_f] = e_f;
        v->env = clamp((int32_t)(e_f * 16777216.0f + 0.5f), 0, 1 << 24);
        ul_v_env_q24_snap[ti_f][vi_f] = v->env;
#if FELUCCA_UNLEASHED
        {
            int32_t q = v->env >> 9;
            uint8_t crv = ul_env_pro[ti_f][0].curve;
            if (crv != UL_ENV_CRV_LIN && v->stage != 4u)
                q = ul_env_shape_q15(q, crv);
            uint8_t eq = ul_lv_cfg[ti_f].env_quant;
            if (eq > 0u) {
                int32_t levels = 66 - clamp((int32_t)eq, 1, 64);
                int32_t step = 32767 / (levels > 0 ? levels : 1);
                if (step < 1) step = 1;
                q = (q / step) * step;
            }
            return q;
        }
#else
        return v->env >> 9;
#endif
    }
#endif
    int32_t sus = (int32_t)p[P_SUS] << 17;              /* Q24 */
    (void)ef;
    switch (v->stage) {
    case 1:
        v->env += (int32_t)(ef == 4096 ? T_ESYNC(t)[0] : drift_scale_step(T_ESYNC(t)[0], (uint32_t)(8192 - ef)));
        if (v->env >= (1 << 24)) {
            v->env = 1 << 24;
            v->stage = 2;
        }
        break;
    case 2:
#if FELUCCA_UNLEASHED
        {
            uint32_t ti_e = (uint32_t)(t - trk) % NTRK;
            int32_t tgt = ul_lv_cfg[ti_e].env_loop ? 0 : sus;
            v->env += mulq16(tgt - v->env, ef == 4096 ? T_ESYNC(t)[1] : drift_scale_step(T_ESYNC(t)[1], (uint32_t)(8192 - ef)));
            if (ul_lv_cfg[ti_e].env_loop && v->gate && v->env <= (1 << 16)) {
                v->stage = 1;
                v->env = 0;
            }
        }
#else
        v->env += mulq16(sus - v->env, ef == 4096 ? T_ESYNC(t)[1] : drift_scale_step(T_ESYNC(t)[1], (uint32_t)(8192 - ef)));
#endif
        break;
    case 3:
        v->env -= mulq16(v->env, ef == 4096 ? T_ESYNC(t)[2] : drift_scale_step(T_ESYNC(t)[2], (uint32_t)(8192 - ef)));
        if (v->env < (1 << 12)) {
            v->env = 0;
            v->stage = 0;
            v->active = 0;
        }
        break;
    case 4:                                             /* given up for another part: smooth 23 ms (~1024 samples) fade-out */
#if FELUCCA_UNLEASHED
        v->env -= (v->env >> 3) + (1 << 15);
        if (v->env <= 0) {
            v->env = 0;
            v->stage = 0;
            v->active = 0;
        }
#else
        v->env = 0;
        v->stage = 0;
        v->active = 0;
#endif
        break;
    default:
        v->env = 0;
        break;
    }
#if FELUCCA_UNLEASHED
    {
        int32_t q = v->env >> 9;
        uint8_t eq = ul_lv_cfg[(uint32_t)(t - trk) % NTRK].env_quant;
        if (eq > 0u) {
            int32_t levels = 66 - clamp((int32_t)eq, 1, 64);
            int32_t step = 32767 / (levels > 0 ? levels : 1);
            if (step < 1) step = 1;
            q = (q / step) * step;
        }
        return q;
    }
#else
    return v->env >> 9;
#endif
}

/* SPREAD (#148, fx.c mix_spread): while T_SPREAD(t) (mix_part sets it for the part it renders), track_render renders
 * the voices of side 0 into the part's spread_buf and the others into out, then adds spread_buf to out: out is every
 * voice, as always (the engines add into either the same way), spread_buf the left ones. A cost per block, none per
 * voice. A buffer per part (the two cores render parts at once, fx.c mix_block) */
#if FELUCCA_CPU2
#define T_SPREAD(t) ((t)->spread_on)
static int32_t spread_buf[NTRK][CTL];
#define SPREAD_BUF(t) spread_buf[C1_PI(t)]
#define SPREAD_CLEAR(t) spread_clear(SPREAD_BUF(t))
#define SPREAD_SUM(out, t) spread_sum(out, SPREAD_BUF(t))
static __attribute__((noinline)) void spread_clear(int32_t *sb)
{
    uint32_t i;
    for (i = 0; i < CTL; i++)
        sb[i] = 0;
}
static __attribute__((noinline)) void spread_sum(int32_t *out, const int32_t *sb)
{
    uint32_t i;
    for (i = 0; i < CTL; i++)
        out[i] += sb[i];
}
#else                                                   /* one core: one flag and one buffer, as up to 1.6 */
static uint8_t spread_on;
#define T_SPREAD(t) spread_on
static int32_t spread_buf[CTL];
#define SPREAD_BUF(t) spread_buf
#define SPREAD_CLEAR(t) spread_clear()
#define SPREAD_SUM(out, t) spread_sum(out)
static __attribute__((noinline)) void spread_clear(void)
{
    uint32_t i;
    for (i = 0; i < CTL; i++)
        spread_buf[i] = 0;
}
static __attribute__((noinline)) void spread_sum(int32_t *out)
{
    uint32_t i;
    for (i = 0; i < CTL; i++)
        out[i] += spread_buf[i];
}
#endif

static inline void voice_dc_clamp_block(uint32_t ti, uint32_t vi, int32_t *buf, uint32_t n)
{
    int32_t dc = v_dc[ti][vi], err = v_dce[ti][vi];
    uint32_t i;
    for (i = 0; i < n; i++) {
        int32_t x = buf[i];
        int32_t e = x * 64 - dc + err, d = e >> 11;
        err = e - d * 2048;
        dc += d;
        x -= (dc + 32) >> 6;
        if (x > 65535) x = 65535;
        else if (x < -65535) x = -65535;
        buf[i] = x;
    }
    v_dc[ti][vi] = dc;
    v_dce[ti][vi] = err;
}

#if FELUCCA_UNLEASHED && !defined(__PI32V2__)
static float v_dc_f[NTRK][NVOICE] __attribute__((section(".pool")));

static inline void voice_dc_clamp_block_f32(uint32_t ti, uint32_t vi, float *buf, uint32_t n)
{
    float dc = v_dc_f[ti][vi];
    uint32_t i;
    for (i = 0u; i < n; i++) {
        float x = ul_bus_sanitize_f32(buf[i]);
        dc += (x - dc) * (1.0f / 2048.0f);
        x -= dc;
        if (x > 2.0f) x = 2.0f;
        else if (x < -2.0f) x = -2.0f;
        buf[i] = x;
    }
    v_dc_f[ti][vi] = ul_bus_sanitize_f32(dc);
}

static inline void voice_apply_int32_chain(track_t *t, voice_t *v, const engine_t *e,
                                           uint32_t ti_m, uint32_t i, vmod_t *m,
                                           int32_t dcut, int dual_on, int ar_fm, int ar_ring,
                                           const ul_duell_trk_t *d, const ul_ar_trk_t *ar,
                                           const ul_dual_trk_t *du, int32_t *vtmp, int32_t *mod_sig,
                                           uint32_t n)
{
    if (dual_on)
        ul_dual_process_voice(t, v, ti_m, i, m, e->ownenv, vtmp, (du->topo == DTOPO_FLTFM) ? mod_sig : 0, n);
    if (ar_fm || ar_ring) {
        if (!(dual_on && du->topo == DTOPO_FLTFM))
            ul_render_mod_src(t, v, ti_m, i, m, e->ownenv, vtmp, mod_sig, n);
    }
    if (d->sub_lvl > 0 && !e->oneshot)
        duell_sub_mix(t, v, vtmp, n, m, e->ownenv);
    if (ar->fold_amt > 0)
        ul_adaa_fold_block(&ul_zdf_v[ti_m][i], vtmp, n, ar->fold_amt, ar->fold_type);
    if (ar->bit_crush > 0u)
        ul_bitcrush_block(&ul_zdf_v[ti_m][i], vtmp, n, ar->bit_crush);
    if (ar_ring)
        ul_ring_mod_block(vtmp, mod_sig, n, ar->ring_amt);
    if (d->f2_type != F2_OFF)
        duell_f2_block_ar(t, v, vtmp, ar_fm ? mod_sig : 0, ar_fm, n, m, dcut);
}
#endif

static void voice_steal_fade(track_t *t, voice_t *v, uint32_t n)
{
    uint32_t ti = (uint32_t)(t - trk);
    const engine_t *e = ENGINES[t->engine];
    vmod_t m;
    int32_t pitch;
    uint32_t fn, k, blk;
    int32_t tmp[STEAL_LEN], tmp_dp[STEAL_LEN];
    int has_dp = 0;
    if (ti >= NTRK || n == 0u || n > CTL || v->env_out <= 0 || e->oneshot)
        return;
    fn = n * 2u;
    if (fn > STEAL_LEN)
        fn = STEAL_LEN;
    if (steal_pos[ti] > 0u && steal_pos[ti] < steal_len[ti]) {
        uint32_t sp = steal_pos[ti], rem = steal_len[ti] - sp;
        for (k = 0u; k < rem; k++) {
            steal_buf[ti][k] = steal_buf[ti][sp + k];
            steal_side[ti][k] = steal_side[ti][sp + k];
            steal_dpan[ti][k] = steal_dpan[ti][sp + k];
        }
        steal_pos[ti] = 0u;
        steal_len[ti] = (uint8_t)rem;
    } else if (steal_pos[ti] >= steal_len[ti]) {
        steal_on[ti] = steal_sd_on[ti] = steal_dpan_on[ti] = 0u;
        steal_pos[ti] = steal_len[ti] = 0u;
    }
    memset(&m, 0, sizeof(m));
    m.amp0 = v->env_out;
    m.amp1 = v->env_out;
    m.envq15 = e->ownenv ? 0 : v->env_out;
    pitch = clamp(v->pitch_cur, 0, 2047);
    m.pitch16 = pitch;
    m.inc = pitch_inc(pitch);
    m.fine = v->fine;
    if (m.fine)
        m.inc += (uint32_t)((int32_t)(m.inc >> 12) * m.fine);
    m.shape = 64 << 8;
    memset(tmp, 0, sizeof(int32_t) * fn);
    memset(tmp_dp, 0, sizeof(int32_t) * fn);
#if FELUCCA_UNLEASHED
    {
        ul_render_f32_fn rf32_st =
#if !defined(__PI32V2__)
            ENG_RENDER_F32[t->engine % NENGINES];
#else
            0;
#endif
        if (e->render || rf32_st) {
        uint32_t vi = (uint32_t)(v - t->v) % NVOICE;
        int8_t vpan = ul_lv_cfg[ti].pan_map ? ul_lv_rt[ti].v_pan[vi] : voice_spread_pan(ti, vi);
        int is_drone = (t->engine == ENGI_DRONE);
        int32_t saved_dr_side[CTL];
        uint8_t saved_dr_sd = 0u;
        if (is_drone) {
            drone_mem_t *dm = &drone_st[ti % NPART];
            saved_dr_sd = dm->sd;
            if (saved_dr_sd)
                memcpy(saved_dr_side, dm->side, sizeof(int32_t) * n);
        }
        ul_in_steal_fade = 1u;
        for (blk = 0u; blk < 2u; blk++) {
            uint32_t off = blk * n;
            if (is_drone)
                drone_st[ti % NPART].sd = 0u;
            ul_vside_on = 0u;
#if !defined(__PI32V2__)
            if (rf32_st) {
                float fl_s[CTL], fr_s[CTL];
                for (k = 0u; k < n; k++)
                    fl_s[k] = fr_s[k] = 0.0f;
                rf32_st(t, v, fl_s, fr_s, n, &m);
                if (ul_dual_cfg[ti].eng != DU_OFF && ul_dual_eng_compat(t->engine))
                    ul_dual_process_voice_f32(t, v, ti, vi, &m, e->ownenv, fl_s, fr_s, 0, n);
                for (k = 0u; k < n; k++) {
                    float mf = 0.5f * (fl_s[k] + fr_s[k]);
                    float sf = 0.5f * (fl_s[k] - fr_s[k]);
                    tmp[off + k] += ul_f32_lround(mf * 32768.0f);
                    if (sf != 0.0f && !T_SPREAD(t)) {
                        tmp_dp[off + k] -= ul_f32_lround(sf * 32768.0f);
                        has_dp = 1;
                    }
                }
            } else
#endif
            {
                e->render(t, v, tmp + off, n, &m);
                if (ul_dual_cfg[ti].eng != DU_OFF && ul_dual_eng_compat(t->engine))
                    ul_dual_process_voice(t, v, ti, vi, &m, e->ownenv, tmp + off, 0, n);
            }
            if (is_drone && drone_st[ti % NPART].sd) {
                for (k = 0u; k < n; k++)
                    tmp_dp[off + k] -= drone_st[ti % NPART].side[k];
                has_dp = 1;
            }
            if (ul_vside_on) {
                for (k = 0u; k < n; k++)
                    tmp_dp[off + k] += ul_vside[k];
                has_dp = 1;
            }
            if (vpan && !T_SPREAD(t)) {
                for (k = 0u; k < n; k++)
                    tmp_dp[off + k] += (tmp[off + k] * vpan) >> 6;
                has_dp = 1;
            }
        }
        ul_in_steal_fade = 0u;
        if (is_drone) {
            drone_mem_t *dm = &drone_st[ti % NPART];
            dm->sd = saved_dr_sd;
            if (saved_dr_sd)
                memcpy(dm->side, saved_dr_side, sizeof(int32_t) * n);
        }
#else
    if (e->render) {
        for (blk = 0u; blk < 2u; blk++) {
            uint32_t off = blk * n;
            e->render(t, v, tmp + off, n, &m);
        }
#endif
        if (T_SPREAD(t) > v->side) {
            if (!steal_sd_on[ti]) {
                memset(steal_side[ti], 0, sizeof(int32_t) * fn);
                steal_sd_on[ti] = 1u;
            } else if (steal_len[ti] < fn) {
                memset(steal_side[ti] + steal_len[ti], 0, sizeof(int32_t) * (fn - steal_len[ti]));
            }
            for (k = 0u; k < fn; k++) {
                uint32_t wi = fn > 1u ? (k * 63u) / (fn - 1u) : 63u;
                int32_t w = (int32_t)STEAL_EXP64[wi];
                steal_side[ti][k] += (int32_t)(((int64_t)tmp[k] * w) >> 15);
            }
        } else {
            if (!steal_on[ti]) {
                memset(steal_buf[ti], 0, sizeof(int32_t) * fn);
                steal_on[ti] = 1u;
            } else if (steal_len[ti] < fn) {
                memset(steal_buf[ti] + steal_len[ti], 0, sizeof(int32_t) * (fn - steal_len[ti]));
            }
            for (k = 0u; k < fn; k++) {
                uint32_t wi = fn > 1u ? (k * 63u) / (fn - 1u) : 63u;
                int32_t w = (int32_t)STEAL_EXP64[wi];
                steal_buf[ti][k] += (int32_t)(((int64_t)tmp[k] * w) >> 15);
            }
        }
        if (has_dp) {
            if (!steal_dpan_on[ti]) {
                memset(steal_dpan[ti], 0, sizeof(int32_t) * fn);
                steal_dpan_on[ti] = 1u;
            } else if (steal_len[ti] < fn) {
                memset(steal_dpan[ti] + steal_len[ti], 0, sizeof(int32_t) * (fn - steal_len[ti]));
            }
            for (k = 0u; k < fn; k++) {
                uint32_t wi = fn > 1u ? (k * 63u) / (fn - 1u) : 63u;
                int32_t w = (int32_t)STEAL_EXP64[wi];
                steal_dpan[ti][k] += (int32_t)(((int64_t)tmp_dp[k] * w) >> 15);
            }
        }
        if (fn > steal_len[ti])
            steal_len[ti] = (uint8_t)fn;
    }
#if FELUCCA_UNLEASHED
    }
#endif
    v->env = 0;
    v->env_out = 0;
}

/* Flush active voices cleanly when panic_req accompanies a same-engine preset switch */
static void track_preset_flush(track_t *t, uint32_t n)
{
    uint32_t ti = (uint32_t)(t - trk), i, k, np = sizeof(t->p) / sizeof(t->p[0]);
    int changed = 0, any = 0;
    xf_snap_t cur;
    if (ti >= NTRK || n == 0u || n > CTL || t->eng_req != t->engine || t->xf_on || !xf_snap[ti].valid)
        return;
    if (ENGINES[t->engine]->oneshot)
        return;
    if (t->engine == ENGI_FM6 && fm6_eff[ti].ok && fm6_eff[ti].gen != fm6_pgen[ti])
        changed = 1;
#if FELUCCA_UNLEASHED
    if (ul_ext.duell[ti].trim_off != xf_snap[ti].trim_off)
        changed = 1;
    if (t->engine != xf_snap[ti].engine || t->preset != xf_snap[ti].preset)
        changed = 1;
#endif
    if (t->p[P_LEVEL] != xf_snap[ti].p[P_LEVEL])
        changed = 1;
    if (!changed)
        return;
    for (i = 0; i < NVOICE; i++) {
        if (t->v[i].active && t->v[i].env_out > 0) {
            any = 1;
            break;
        }
    }
    if (!any)
        return;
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
    steal_old_lvl[ti] = t->p[P_LEVEL];
#if FELUCCA_UNLEASHED
    steal_old_trim[ti] = ul_ext.duell[ti].trim_off;
#else
    steal_old_trim[ti] = 0;
#endif
    steal_retrim[ti] = 1u;
    for (i = 0; i < NVOICE; i++) {
        voice_t *v = &t->v[i];
        if (v->active && v->env_out > 0)
            voice_steal_fade(t, v, n);
        v->active = v->gate = 0;
        v->stage = 0;
        v->env = v->env_out = 0;
    }
    for (k = 0; k < np; k++)
        t->p[k] = cur.p[k];
#if FELUCCA_UNLEASHED
    ul_ext.duell[ti].trim_off = cur.trim_off;
    ul_dual_cfg[ti].eng = cur.du_eng;
#endif
}

/* render one block of a part into out (cleared here); returns the voices rendered */
/* Channel bend is live performance state, outside projects/presets. Q8 semitones. */
static int32_t midi_bend_q8[NTRK], midi_bend_target[NTRK];

#if FELUCCA_CPU2
/* Engine capability probe: engines whose render() mutates shared per-part or global state stay single-part safe. */
static uint32_t eng_caps(const engine_t *e)
{
    uint32_t c = 0u;
    if (!e || e->post != 0
        || e == &ENG_FORMANT
        || e == &ENG_GRAIN
        || e == &ENG_PHYS
        || e == &ENG_DRUM
#if FELUCCA_ADPCM
        || e == &ENG_ADPCM
#endif
#if FELUCCA_UNLEASHED
        || e == &ENG_DRONE
        || e == &ENG_JUNO
        || e == &ENG_WAVE
        || e == &ENG_STRETCH
        || e == &ENG_P5_SAADET
        || e == &ENG_DRUMX
        || e == &ENG_PRISM_MI
        || e == &ENG_RINGS_MI
        || e == &ENG_HEX
        || e == &ENG_MARE
        || e == &ENG_P600
        || e == &ENG_GRNSM
        || e == &ENG_SURGE
        || e == &ENG_VITALIS
        || e == &ENG_MOSAIC
        || e == &ENG_COLLIDE_NL
        || e == &ENG_SWARM_3D
        || e == &ENG_PHASE_VOC
        || e == &ENG_PLATE_2D
        || e == &ENG_RAVE_AI
        || e == &ENG_NEURAL
        || e == &ENG_TAPETRON
        || e == &ENG_VOXPRO
        || e == &ENG_VOXSING
        || e == &ENG_PHYS2
        || e == &ENG_ATTRACTOR
        || e == &ENG_WSEQ
#endif
    )
        c |= ENG_CAP_NO_PAR_VOICES;
    return c;
}
#endif

static inline uint32_t track_render_voice(track_t *t, const engine_t *e, uint32_t ti, uint32_t i,
                                          uint32_t n, int32_t lfo, int32_t tune, int32_t tune_fine,
                                          int32_t bend16, int32_t bend_fine, int fade,
#if FELUCCA_UNLEASHED
                                          int env2_on, int32_t slfo_q15,
                                          int32_t *dpan_dst, uint8_t *dpan_on,
#if !defined(__PI32V2__)
                                          float *dpan_f_dst, float *out_f, float *spread_f_dst,
#endif
#endif
                                          int32_t *out, int32_t *spread_dst)
{
    const int16_t *p = t->p;
    voice_t *v = &t->v[i];
    vmod_t m;
    int32_t env, pitch;
    int32_t dfine = 0, dcut = 0, def = 4096;
    int32_t lfo_v = lfo;
    if (!v->active)
        return 0u;
#if FELUCCA_UNLEASHED
    if (ul_lfo_pro[ti % NTRK][0].poly_mode && i < UL_ELP_NVOICE) {
        uint32_t t_i = ti % NTRK;
        if (ul_lfo_vdly_rem[t_i][i][0] > 0u) {
            ul_lfo_vdly_rem[t_i][i][0]--;
            lfo_v = p[P_LPOL] ? 16384 : 0;
        } else {
            uint32_t pinc = p[P_LSYNC] ? lfo_sync_inc(t) : LFO_INC[p[P_LRATE] & 127];
            if (!ul_lfo_vdone[t_i][i][0]) {
                uint32_t oldp = ul_lfo_vph[t_i][i][0];
                uint32_t newp = oldp + pinc;
                if (ul_lfo_pro[t_i][0].oneshot && newp < oldp) {
                    ul_lfo_vph[t_i][i][0] = 0xFFFFFFFFu;
                    ul_lfo_vdone[t_i][i][0] = 1u;
                } else {
                    ul_lfo_vph[t_i][i][0] = newp;
                }
            }
            int32_t lw = lfo_wave(t, ul_lfo_vph[t_i][i][0]);
            if (p[P_LPOL]) lw = (lw + 32768) >> 1;
            lfo_v = mulq15(lw, t->lfo_fade);
            if (MOD(t).on && MOD(t).ldep < 32767) lfo_v = mulq15(lfo_v, MOD(t).ldep);
            if ((ul_smat_has[t_i] & 4u) && ul_smat_ldep1[t_i] < 32767) lfo_v = mulq15(lfo_v, ul_smat_ldep1[t_i]);
        }
    } else if (ul_lv_cfg[ti % NTRK].lfo_stagger > 0u) {
        uint32_t stag = (uint32_t)(((uint64_t)ul_lv_cfg[ti % NTRK].lfo_stagger * 0x10000000ull * i) / 100u);
        int32_t lw = lfo_wave(t, t->lfo_ph + stag);
        if (p[P_LPOL]) lw = (lw + 32768) >> 1;
        lfo_v = mulq15(lw, t->lfo_fade);
        if (MOD(t).on && MOD(t).ldep < 32767) lfo_v = mulq15(lfo_v, MOD(t).ldep);
        if ((ul_smat_has[ti % NTRK] & 4u) && ul_smat_ldep1[ti % NTRK] < 32767) lfo_v = mulq15(lfo_v, ul_smat_ldep1[ti % NTRK]);
    }
    if (ul_lfo_pro[ti % NTRK][1].poly_mode && i < UL_ELP_NVOICE) {
        uint32_t t_i = ti % NTRK;
        if (ul_lfo_vdly_rem[t_i][i][1] > 0u) {
            ul_lfo_vdly_rem[t_i][i][1]--;
        } else if (!ul_lfo_vdone[t_i][i][1]) {
            const lfo2_cfg_t *c2 = &lfo2_cfg[t_i];
            uint32_t pinc2 = c2->p[L2_SYNC] ? lfo2_sync_inc(t_i, c2->p[L2_SYNC]) : LFO_INC[c2->p[L2_RATE] & 127u];
            uint32_t oldp2 = ul_lfo_vph[t_i][i][1];
            uint32_t newp2 = oldp2 + pinc2;
            if (ul_lfo_pro[t_i][1].oneshot && newp2 < oldp2) {
                ul_lfo_vph[t_i][i][1] = 0xFFFFFFFFu;
                ul_lfo_vdone[t_i][i][1] = 1u;
            } else {
                ul_lfo_vph[t_i][i][1] = newp2;
            }
        }
    }
    {
        const ul_duell_trk_t *d = &ul_ext.duell[ti % NTRK];
        const ul_ar_trk_t *ar = &ul_ar_cfg[ti % NTRK];
        if (d->drift > 0)
            duell_drift_voice(ti % NTRK, v, i, clamp(d->drift, 0, 127), &dfine, &dcut, &def);
        if (ar->t2_mode != T2M_CLASSIC)
            ul_tides2_block(t, v, ti % NTRK, i, n);
        else if (cy_st[ti % NTRK][i])
            duell_cycle_tick(t, v);
        if (env2_on) {
            int32_t e2q = env2_tick(ti % NTRK, i, &ul_ext.sk[ti % NTRK]);
            if (i == t->m_vi) sk_m_env2[ti % NTRK] = e2q;
        }
        if (ul_mseg_cfg[ti % NTRK].mode != MSEG_OFF)
            ul_mseg_tick_voice(ti % NTRK, i, v->gate, n);
    }
#endif
    {
#if FELUCCA_UNLEASHED
        float yo_m = fumi_voice_yoin_mult(ti % NTRK, i, v->gate);
        int32_t fl_dec_q12 = ul_flavour_decay_q12(ti % NTRK, i, v->note);
        if (fl_dec_q12 != 4096 && (v->stage == 1u || v->stage == 3u) && def > 0) {
            /* Scale decay/release rate inversely with duration multiplier (Q12: 4096 = 1.0x) */
            int32_t rate_q12 = (4096 * 4096) / clamp(fl_dec_q12, 1024, 16384);
            def = clamp((int32_t)(((int64_t)def * rate_q12) >> 12), 256, 32768);
        }
#endif
        env = env_tick(t, v, def);
        if (e->ownenv && v->active && v->stage != 4u) {   /* the engine's envelopes (FM6): they end the voice */
            if (e->done(t, v)
#if FELUCCA_UNLEASHED
                || (yo_m < 0.0005f)
#endif
            ) {
                v->active = v->gate = 0;
                v->stage = 0;
                v->env = v->env_out = 0;
                return 0u;
            }
            v->env = 1 << 24;                       /* (the ADSR's release never ends it) */
            env = 32767;
        }
        if (e->amp && v->stage != 4u)               /* the engine's own amplitude curve */
            env = e->amp(t, v, env);
        m.envq15 = e->ownenv ? 0 : env;
        m.amp1 = (e->ownenv || v->stage == 4u) ? env : mulq15(env, v->vel * 258);
#if FELUCCA_UNLEASHED
        if (yo_m < 0.9999f)
            m.amp1 = (int32_t)((float)m.amp1 * yo_m);
#endif
        if (p[P_LD_AMP]) {
            int32_t la = p[P_LPOL] ? clamp(lfo_v, 0, 32767) : clamp((lfo_v + 32768) >> 1, 0, 32767);
            m.amp1 = mulq15(m.amp1, 32767 - mulq15(la, p[P_LD_AMP] * 258));
        }
        if (fade)                                   /* linear to 0 over the fade */
            m.amp1 = m.amp1 * (int32_t)(t->xf - 1u) / (int32_t)XF_BLOCKS;
        m.amp0 = v->env_out;
        v->env_out = m.amp1;
    }
    if (v->pitch_cur != v->pitch16) {               /* glide */
        int32_t d = v->pitch16 - v->pitch_cur;
        int32_t st = v->gstep ? v->gstep : (int32_t)(ENV_LIN[(p[P_GLIDE] ? p[P_GLIDE] : 40) & 127] >> 14);   /* slide: ~45 ms */
        if (st < 1)
            st = 1;
        v->pitch_cur += d > 0 ? (d < st ? d : st) : (-d < st ? d : -st);
    }
    if (!env && !m.amp0 && v->stage == 2 && !e->sampled)
        return 0u;                                  /* held at a silent sustain (SUS 0): nothing to render */
    pitch = v->pitch_cur + tune + bend16 + ((lfo_v * p[P_LD_PIT] * 3) >> 15) + ((m.envq15 * p[P_ED_PIT] * 3) >> 15)
#if FELUCCA_UNLEASHED
            + qgp_pit_of(ti)
            + (ul_lv_cfg[ti % NTRK].step_lfo_mode == 2u ? ((clamp(slfo_q15, -24 * 512, 24 * 512) * 16) / 512) : 0)
#endif
            ;
#if FELUCCA_UNLEASHED
    int32_t fl_pan_off = 0;
    {
        int32_t fl_p = 0, fl_c = 0, fl_s_loc = 0;
        int8_t sp_v = 0, sp_c = 0, sp_d = 0;
        ul_flavour_voice_offsets(ti % NTRK, i, v->note, &fl_p, &fl_c, &fl_s_loc, &fl_pan_off);
        ul_spice_voice_mod(ti % NTRK, v->note, i, &sp_v, &sp_c, &sp_d);
        int32_t fc10 = fumi_voice_pitch_c10(ti % NTRK, i, t, v->note, e->oneshot)
                     + ts_micro_pitch_c10(ti % NTRK, t, v->note, e->oneshot)
                     + fl_p + (int32_t)sp_d * 5;
        dcut += fl_c + (int32_t)sp_c * 32;
        if (fc10 != 0) {
            int32_t fp16 = fc10 >= 0 ? fc10 * 16 / 1000 : -((-fc10 * 16 + 999) / 1000);
            int32_t ffine = (fc10 * 16 - fp16 * 1000) * 2367 / 160000;
            pitch += fp16;
            dfine += ffine;
        }
    }
    if (song.g[G_ROUTE] == ROUTE_MPE) {
        int32_t mq8 = ul_mpe_voice_bend_q8(ti % NTRK, i);
        if (mq8 != 0) {
            int32_t m16 = mq8 >= 0 ? mq8 / 16 : -((-mq8 + 15) / 16);
            int32_t mfine = (mq8 - m16 * 16) * 2367 / 2560;
            pitch += m16;
            dfine += mfine;
        }
    }
    {
        int32_t vm = ul_l4_vmod_q15(ti % NTRK, i);
        if (vm != 0) {
            pitch += vm >> 12;
            dfine += (vm * 12) >> 12;
            dcut += vm >> 4;
        }
    }
#endif
    m.pitch16 = clamp(pitch, 0, 2047);
    m.inc = pitch_inc(m.pitch16);
    m.fine = v->fine + tune_fine + bend_fine + dfine;
    if (m.fine)                                      /* residual below 1/16 semitone */
        m.inc += (uint32_t)((int32_t)(m.inc >> 12) * m.fine);
    m.cutoff = ((lfo_v * p[P_LD_FLT]) >> 7) + ((m.envq15 * p[P_ED_FLT]) >> 7) + dcut;
#if FELUCCA_UNLEASHED
    if (!ul_mpe_cfg.cc74_filt) {
        if (song.g[G_ROUTE] == ROUTE_MPE && ul_v_mch[ti % NTRK][i] < 16u)
            m.cutoff += ((int32_t)ul_v_cc74[ti % NTRK][i] - 64) << 7;
        else if (ul_v_cc74[ti % NTRK][i] > 0u && ul_v_cc74[ti % NTRK][i] != 64u)
            m.cutoff += ((int32_t)ul_v_cc74[ti % NTRK][i] - 64) << 7;
    }
#endif
    if (v->vel > 110)                               /* accent opens the filter with the env */
        m.cutoff += (m.envq15 * 24) >> 7;
    {
        int32_t fl_s_m = 0;
#if FELUCCA_UNLEASHED
        ul_flavour_voice_offsets(ti % NTRK, i, v->note, 0, 0, &fl_s_m, 0);
#endif
        m.shape = (64 << 8) + ((lfo_v * p[P_LD_SHP]) >> 7) + ((m.envq15 * p[P_ED_SHP]) >> 7) + fl_s_m;
    }
#if FELUCCA_UNLEASHED
    if (MOD(t).on || (ul_smat_has[ti % NTRK] & 2u)) /* modulation matrix + 24-slot Super-Matrix */
#else
    if (MOD(t).on)                                  /* the modulation matrix (mod.c) */
#endif
        mod_voice(t, v, &m, m.fine);
#if !defined(__PI32V2__)
    if (ti < NTRK && i < NVOICE) {
        uint32_t cslot = ul_cut_slot_of(t->engine);
        float cut_frac_q8 = (cslot < 8u) ? ((ul_pf_get(t, P_E0 + cslot) - (float)p[P_E0 + cslot]) * 256.0f) : 0.0f;
        float cut_tgt_q8 = (float)m.cutoff + cut_frac_q8;
        float pit_tgt_16 = (float)m.pitch16 + (float)m.fine * (1.0f / 14.79375f);
        ul_voice_slew_t *vs = &ul_voice_slew[ti][i];
        if (!vs->inited) {
            ul_tpt_smooth_snap(&vs->cut, cut_tgt_q8);
            ul_tpt_smooth_snap(&vs->pit, pit_tgt_16);
            vs->inited = 1u;
            if (fm_fabsf(cut_frac_q8) > 0.5f)
                m.cutoff = clamp((int32_t)(cut_tgt_q8 + (cut_tgt_q8 >= 0.0f ? 0.5f : -0.5f)), -150 * 256, 150 * 256);
        } else {
            float g_slew = ul_tpt_smooth_G(180.0f, (float)FS);
            uint32_t sk;
            int slew_cut = fm_fabsf(vs->cut.y - cut_tgt_q8) > 0.5f;
            int slew_pit = fm_fabsf(vs->pit.y - pit_tgt_16) > 0.01f;
            if (slew_cut) {
                float cy = vs->cut.y;
                for (sk = 0u; sk < n; sk++)
                    cy = ul_tpt_smooth_step(&vs->cut, cut_tgt_q8, g_slew);
                m.cutoff = clamp((int32_t)(cy + (cy >= 0.0f ? 0.5f : -0.5f)), -150 * 256, 150 * 256);
            } else {
                ul_tpt_smooth_snap(&vs->cut, cut_tgt_q8);
                if (fm_fabsf(cut_frac_q8) > 0.5f)
                    m.cutoff = clamp((int32_t)(cut_tgt_q8 + (cut_tgt_q8 >= 0.0f ? 0.5f : -0.5f)), -150 * 256, 150 * 256);
            }
            if (slew_pit) {
                float py = vs->pit.y;
                int32_t p16;
                float rem16;
                for (sk = 0u; sk < n; sk++)
                    py = ul_tpt_smooth_step(&vs->pit, pit_tgt_16, g_slew);
                p16 = clamp((int32_t)fm_floorf(py), 0, 2047);
                rem16 = py - (float)p16;
                m.pitch16 = p16;
                m.inc = pitch_inc((uint32_t)p16);
                m.fine = (int32_t)(rem16 * 14.79375f + (rem16 >= 0.0f ? 0.5f : -0.5f));
                if (m.fine)
                    m.inc += (uint32_t)((int32_t)(m.inc >> 12) * m.fine);
            } else {
                ul_tpt_smooth_snap(&vs->pit, pit_tgt_16);
            }
        }
    }
#endif
#if FELUCCA_UNLEASHED
    {
        const ul_duell_trk_t *d = &ul_ext.duell[ti % NTRK];
        const ul_ar_trk_t *ar = &ul_ar_cfg[ti % NTRK];
        const ul_dual_trk_t *du = &ul_dual_cfg[ti % NTRK];
        int32_t *vdst = T_SPREAD(t) > v->side ? spread_dst : out;
        int8_t vpan = ul_lv_cfg[ti % NTRK].pan_map ? ul_lv_rt[ti % NTRK].v_pan[i]
                                                   : voice_spread_pan(ti % NTRK, i);
        if (fl_pan_off != 0)
            vpan = (int8_t)clamp((int32_t)vpan + fl_pan_off, -63, 63);
        int32_t vtmp[CTL], mod_sig[CTL];
        uint32_t ci;
#ifdef UL_NLOCK_V2_DEFINED
        ul_nlock_saved_t nl_bak;
        memset(&nl_bak, 0, sizeof nl_bak);
#endif
        ul_modpro_voice_hook(t, v, &m, &vpan);
#ifdef UL_NLOCK_V2_DEFINED
        ul_nlock_v2_apply_voice(t, v, &m, &vpan, &nl_bak);
#endif
        int dual_on = (du->eng != DU_OFF) && ul_dual_eng_compat(t->engine);
        int ar_fm = (ar->fm_src != AR_FMS_OFF && ar->fm_amt != 0) || (dual_on && du->topo == DTOPO_FLTFM);
        int ar_ring = (ar->fm_src != AR_FMS_OFF && ar->ring_amt > 0);
        int post_chain_on = (d->sub_lvl > 0 && !e->oneshot) || d->f2_type != F2_OFF || ar->fold_amt > 0 || ar->bit_crush > 0 || ar_ring || (d->f2_type != F2_OFF && ar_fm);
        int chain_on = dual_on || post_chain_on;
#if !defined(__PI32V2__)
        ul_render_f32_fn rf32 = ENG_RENDER_F32[t->engine % NENGINES];
        float *vf_dst = T_SPREAD(t) > v->side ? spread_f_dst : out_f;
        if (rf32) {
            float vl_f[CTL], vr_f[CTL], vm_f[CTL], vs_f[CTL];
            int has_vs_f = 0;
            for (ci = 0u; ci < n; ci++) {
                vl_f[ci] = 0.0f;
                vr_f[ci] = 0.0f;
            }
            ul_vside_on = 0u;
            rf32(t, v, vl_f, vr_f, n, &m);
            if (dual_on) {
                ul_dual_process_voice_f32(t, v, ti % NTRK, i, &m, e->ownenv, vl_f, vr_f,
                                          (du->topo == DTOPO_FLTFM) ? mod_sig : 0, n);
            }
            for (ci = 0u; ci < n; ci++) {
                float l = ul_bus_sanitize_f32(vl_f[ci]);
                float r = ul_bus_sanitize_f32(vr_f[ci]);
                vm_f[ci] = 0.5f * (l + r);
                vs_f[ci] = 0.5f * (l - r);
                if (vs_f[ci] != 0.0f)
                    has_vs_f = 1;
            }
            if (post_chain_on) {
                for (ci = 0u; ci < n; ci++)
                    vtmp[ci] = ul_f32_lround(vm_f[ci] * 32768.0f);
                voice_apply_int32_chain(t, v, e, ti % NTRK, i, &m, dcut, 0, ar_fm, ar_ring,
                                        d, ar, du, vtmp, mod_sig, n);
                voice_dc_clamp_block(ti % NTRK, i, vtmp, n);
                for (ci = 0u; ci < n; ci++)
                    vm_f[ci] = (float)vtmp[ci] * (1.0f / 32768.0f);
            } else {
                if (t->engine != ENGI_P5 || chain_on)
                    voice_dc_clamp_block_f32(ti % NTRK, i, vm_f, n);
                for (ci = 0u; ci < n; ci++)
                    vtmp[ci] = ul_f32_lround(vm_f[ci] * 32768.0f);
            }
            for (ci = 0u; ci < n; ci++) {
                float mf = vm_f[ci];
                vf_dst[ci] += mf;
                vdst[ci] += vtmp[ci];
                if (!T_SPREAD(t)) {
                    float dp = 0.0f;
                    int32_t dpi = 0;
                    if (vpan) {
                        dp += mf * ((float)vpan * (1.0f / 64.0f));
                        dpi += (vtmp[ci] * vpan) >> 6;
                    }
                    if (has_vs_f) {
                        dp -= vs_f[ci];
                        dpi -= ul_f32_lround(vs_f[ci] * 32768.0f);
                    }
                    if (ul_vside_on) {
                        dp += (float)ul_vside[ci] * (1.0f / 32768.0f);
                        dpi += ul_vside[ci];
                    }
                    dpan_f_dst[ci] += dp;
                    dpan_dst[ci] += dpi;
                }
            }
            if ((vpan || has_vs_f || ul_vside_on) && !T_SPREAD(t))
                *dpan_on = 1u;
        } else {
            int32_t dpan_pre[CTL];
            if (!T_SPREAD(t)) {
                for (ci = 0u; ci < n; ci++)
                    dpan_pre[ci] = dpan_dst[ci];
            }
            memset(vtmp, 0, sizeof(int32_t) * n);
            ul_vside_on = 0u;
            e->render(t, v, vtmp, n, &m);
            if (dual_on) {
                float fl_d[CTL], fr_d[CTL];
                int had_side = ul_vside_on != 0u;
                for (ci = 0u; ci < n; ci++) {
                    float mid_f = (float)vtmp[ci] * (1.0f / 32768.0f);
                    float sd_f = had_side ? ((float)ul_vside[ci] * (1.0f / 32768.0f)) : 0.0f;
                    fl_d[ci] = mid_f - sd_f;
                    fr_d[ci] = mid_f + sd_f;
                }
                ul_dual_process_voice_f32(t, v, ti % NTRK, i, &m, e->ownenv, fl_d, fr_d,
                                          (du->topo == DTOPO_FLTFM) ? mod_sig : 0, n);
                for (ci = 0u; ci < n; ci++) {
                    float mf_d = 0.5f * (fl_d[ci] + fr_d[ci]);
                    float sf_d = 0.5f * (fr_d[ci] - fl_d[ci]);
                    vtmp[ci] = ul_f32_lround(mf_d * 32768.0f);
                    if (had_side)
                        ul_vside[ci] = ul_f32_lround(sf_d * 32768.0f);
                }
            }
            if (post_chain_on) {
                voice_apply_int32_chain(t, v, e, ti % NTRK, i, &m, dcut, 0, ar_fm, ar_ring,
                                        d, ar, du, vtmp, mod_sig, n);
            }
            if (t->engine != ENGI_P5 || chain_on)
                voice_dc_clamp_block(ti % NTRK, i, vtmp, n);
            for (ci = 0u; ci < n; ci++) {
                float mf = (float)vtmp[ci] * (1.0f / 32768.0f);
                vf_dst[ci] += mf;
                vdst[ci] += vtmp[ci];
                if (!T_SPREAD(t)) {
                    float dp = 0.0f;
                    int32_t dpi = 0;
                    if (dpan_dst[ci] != dpan_pre[ci])
                        dp += (float)(dpan_dst[ci] - dpan_pre[ci]) * (1.0f / 32768.0f);
                    if (vpan) {
                        dp += mf * ((float)vpan * (1.0f / 64.0f));
                        dpi += (vtmp[ci] * vpan) >> 6;
                    }
                    if (ul_vside_on) {
                        dp += (float)ul_vside[ci] * (1.0f / 32768.0f);
                        dpi += ul_vside[ci];
                    }
                    dpan_f_dst[ci] += dp;
                    dpan_dst[ci] += dpi;
                }
            }
            if ((vpan || ul_vside_on) && !T_SPREAD(t))
                *dpan_on = 1u;
        }
#else
        memset(vtmp, 0, sizeof(int32_t) * n);
        ul_vside_on = 0u;
        e->render(t, v, vtmp, n, &m);
        if (chain_on) {
            if (dual_on)
                ul_dual_process_voice(t, v, ti % NTRK, i, &m, e->ownenv, vtmp, (du->topo == DTOPO_FLTFM) ? mod_sig : 0, n);
            if (ar_fm || ar_ring) {
                if (!(dual_on && du->topo == DTOPO_FLTFM))
                    ul_render_mod_src(t, v, ti % NTRK, i, &m, e->ownenv, vtmp, mod_sig, n);
            }
            if (d->sub_lvl > 0 && !e->oneshot)
                duell_sub_mix(t, v, vtmp, n, &m, e->ownenv);
            if (ar->fold_amt > 0)
                ul_adaa_fold_block(&ul_zdf_v[ti % NTRK][i], vtmp, n, ar->fold_amt, ar->fold_type);
            if (ar->bit_crush > 0u)
                ul_bitcrush_block(&ul_zdf_v[ti % NTRK][i], vtmp, n, ar->bit_crush);
            if (ar_ring)
                ul_ring_mod_block(vtmp, mod_sig, n, ar->ring_amt);
            if (d->f2_type != F2_OFF)
                duell_f2_block_ar(t, v, vtmp, ar_fm ? mod_sig : 0, ar_fm, n, &m, dcut);
        }
        if (t->engine != ENGI_P5 || chain_on)
            voice_dc_clamp_block(ti % NTRK, i, vtmp, n);
        for (ci = 0; ci < n; ci++) {
            vdst[ci] += vtmp[ci];
            if (vpan && !T_SPREAD(t))
                dpan_dst[ci] += (vtmp[ci] * vpan) >> 6;
            if (ul_vside_on && !T_SPREAD(t))
                dpan_dst[ci] += ul_vside[ci];
        }
        if ((vpan || ul_vside_on) && !T_SPREAD(t))
            *dpan_on = 1u;
#endif
#ifdef UL_NLOCK_V2_DEFINED
        ul_nlock_v2_restore_voice(t, &nl_bak);
#endif
    }
#else
    e->render(t, v, T_SPREAD(t) > v->side ? spread_dst : out, n, &m);   /* (SPREAD: the left ones) */
#endif
    return 1u;
}

#if FELUCCA_CPU2
#define VPAR_MAX_SLICES (MC_MAX_WORKERS + 1u)
typedef struct {
    track_t *t;
    const engine_t *e;
    uint32_t ti, n;
    int32_t lfo, tune, tune_fine, bend16, bend_fine;
    int fade;
#if FELUCCA_UNLEASHED
    int env2_on;
    int32_t slfo_q15;
#endif
} vpar_ctx_t;

typedef struct {
    uint8_t idx[NVOICE];
    uint8_t count;
    uint8_t dpan_on;
    uint32_t nr;
    int32_t out[CTL];
    int32_t spread[CTL];
#if FELUCCA_UNLEASHED
    int32_t dpan[CTL];
#if !defined(__PI32V2__)
    float out_f[CTL];
    float spread_f[CTL];
    float dpan_f[CTL];
#endif
#endif
} vpar_slice_t;

static vpar_ctx_t vpar_ctx;
static vpar_slice_t vpar_slices[VPAR_MAX_SLICES];

static void vpar_worker_fn(uintptr_t slice_idx)
{
    vpar_slice_t *sl = &vpar_slices[slice_idx];
    const vpar_ctx_t *c = &vpar_ctx;
    uint32_t k, ci;
    for (ci = 0; ci < c->n; ci++) {
        sl->out[ci] = 0;
        sl->spread[ci] = 0;
#if FELUCCA_UNLEASHED
        sl->dpan[ci] = 0;
#if !defined(__PI32V2__)
        sl->out_f[ci] = 0.0f;
        sl->spread_f[ci] = 0.0f;
        sl->dpan_f[ci] = 0.0f;
#endif
#endif
    }
    sl->dpan_on = 0u;
    sl->nr = 0u;
    for (k = 0; k < sl->count; k++) {
        sl->nr += track_render_voice(
            c->t, c->e, c->ti, sl->idx[k], c->n,
            c->lfo, c->tune, c->tune_fine, c->bend16, c->bend_fine, c->fade,
#if FELUCCA_UNLEASHED
            c->env2_on, c->slfo_q15,
            sl->dpan, &sl->dpan_on,
#if !defined(__PI32V2__)
            sl->dpan_f, sl->out_f, sl->spread_f,
#endif
#endif
            sl->out, sl->spread);
    }
}
#endif

static uint32_t track_render(track_t *t, int32_t *out, uint32_t n)
{
    const engine_t *e = ENGINES[t->engine];
    uint32_t i;
    int32_t lfo = mulq15(t->lfo_val, t->lfo_fade);
    /* TUNE in cents: whole 1/16 semitones in the pitch, the rest as a fine factor (no dead zone) */
    int32_t tune = song.g[G_TUNE] >= 0 ? song.g[G_TUNE] * 16 / 100 : -((-song.g[G_TUNE] * 16 + 99) / 100);
    int32_t tune_fine = (song.g[G_TUNE] * 16 - tune * 100) * 2367 / 16000;   /* rest, in 1/4096 (1 ct = 2.367) */
    int32_t bend, bend16, bend_fine;
    uint32_t ti = (uint32_t)(t - trk);
#if FELUCCA_UNLEASHED
    if (ti < NTRK && part_off(ti)) {
        for (i = 0; i < n; i++)
            out[i] = 0;
#if !defined(__PI32V2__)
        for (i = 0u; i < n; i++) {
            ul_v_f32_m[ti][i] = 0.0f;
            ul_v_f32_sp[ti][i] = 0.0f;
            ul_v_f32_dpan[ti][i] = 0.0f;
        }
        ul_v_f32_dpan_on[ti] = 0u;
        ul_v_f32_on[ti] = 0u;
#endif
        if (T_SPREAD(t))
            SPREAD_CLEAR(t);
        return 0u;
    }
#endif
#if !defined(__PI32V2__)
    uint32_t any_act = 0u, res_slot = ul_res_slot_of(t->engine), res_slew_on = 0u;
    int16_t res_keep = 0;
    ul_pf_sync_track(t);
    for (i = 0u; i < NVOICE; i++)
        any_act |= t->v[i].active;
    {
        uint32_t cslot = ul_cut_slot_of(t->engine);
        float c_val = (cslot < 8u) ? ul_pf_get(t, P_E0 + cslot) : 0.0f;
        float r_val = (res_slot < 8u) ? ul_pf_get(t, P_E0 + res_slot) : 0.0f;
        float l_val = ul_pf_get(t, P_LEVEL);
        if (ti < NTRK && (!ul_trk_slew[ti].inited || ul_trk_slew[ti].eng_snap != t->engine || (!any_act && !t->tail))) {
            ul_tpt_smooth_snap(&ul_trk_slew[ti].cut, c_val);
            ul_tpt_smooth_snap(&ul_trk_slew[ti].res, r_val);
            ul_tpt_smooth_snap(&ul_trk_slew[ti].lvl, l_val);
            ul_trk_slew[ti].inited = 1u;
            ul_trk_slew[ti].eng_snap = t->engine;
        }
        if (ti < NTRK && res_slot < 8u && any_act) {
            float g_slew = ul_tpt_smooth_G(180.0f, (float)FS);
            if (fm_fabsf(ul_trk_slew[ti].res.y - r_val) > 0.2f) {
                float ry = ul_trk_slew[ti].res.y;
                for (i = 0u; i < n; i++)
                    ry = ul_tpt_smooth_step(&ul_trk_slew[ti].res, r_val, g_slew);
                res_keep = t->p[P_E0 + res_slot];
                t->p[P_E0 + res_slot] = (int16_t)clamp((int32_t)(ry + 0.5f), 0, 127);
                res_slew_on = 1u;
            } else {
                ul_tpt_smooth_snap(&ul_trk_slew[ti].res, r_val);
            }
        }
    }
    if (ENGINES[eng_idx(t->eng_req)]->oneshot) {
        midi_bend_q8[ti] = midi_bend_target[ti] = 0;
        if (ti < NTRK) ul_bend_q8_f[ti] = 0.0f;
    } else if (ti < NTRK) {
        float bt = (float)midi_bend_target[ti];
        if (!any_act && !t->tail) {
            ul_bend_q8_f[ti] = bt;
        } else {
            float c_bend = 1.0f - fm_expf(-2.0f * UL_VAPRO_PI * 180.0f * (float)n / (float)FS);
            ul_bend_q8_f[ti] += c_bend * (bt - ul_bend_q8_f[ti]);
            if (fm_fabsf(bt - ul_bend_q8_f[ti]) < 0.25f)
                ul_bend_q8_f[ti] = bt;
        }
        midi_bend_q8[ti] = (int32_t)(ul_bend_q8_f[ti] + (ul_bend_q8_f[ti] >= 0.0f ? 0.5f : -0.5f));
    }
    if (ti < NTRK && !ENGINES[eng_idx(t->eng_req)]->oneshot) {
        float bq = ul_bend_q8_f[ti];
        bend = (int32_t)bq;
        bend16 = (int32_t)fm_floorf(bq * (1.0f / 16.0f));
        bend_fine = (int32_t)((bq - (float)bend16 * 16.0f) * (2367.0f / 2560.0f) + 0.5f);
    } else {
        bend = midi_bend_q8[ti];
        bend16 = bend >= 0 ? bend / 16 : -((-bend + 15) / 16);
        bend_fine = (bend - bend16 * 16) * 2367 / 2560;
    }
#else
    if (ENGINES[eng_idx(t->eng_req)]->oneshot) {
        midi_bend_q8[ti] = midi_bend_target[ti] = 0;
    } else {
        int32_t d = midi_bend_target[ti] - midi_bend_q8[ti];
        /* ~6 ms smoothing, with an exact landing (no permanent small offset). */
        midi_bend_q8[ti] += d > 0 ? (d < 4 ? d : (d + 3) / 4) : (d > -4 ? d : (d - 3) / 4);
    }
    bend = midi_bend_q8[ti];
    bend16 = bend >= 0 ? bend / 16 : -((-bend + 15) / 16);
    bend_fine = (bend - bend16 * 16) * 2367 / 2560;
#endif
    uint32_t nr = 0, fade = t->xf_on && t->xf;
    int16_t pe_new[8];
    for (i = 0; i < n; i++)
        out[i] = 0;
#if FELUCCA_UNLEASHED && !defined(__PI32V2__)
    if (ti < NTRK) {
        for (i = 0u; i < n; i++) {
            ul_v_f32_m[ti][i] = 0.0f;
            ul_v_f32_sp[ti][i] = 0.0f;
            ul_v_f32_dpan[ti][i] = 0.0f;
        }
        ul_v_f32_dpan_on[ti] = 0u;
        ul_v_f32_on[ti] = 1u;
    }
#endif
    if (MOD(t).on && MOD(t).ldep < 32767)                     /* the matrix's DEPTH (mod.c) */
        lfo = mulq15(lfo, MOD(t).ldep);
#if FELUCCA_UNLEASHED
    if ((ul_smat_has[ti % NTRK] & 4u) && ul_smat_ldep1[ti % NTRK] < 32767)
        lfo = mulq15(lfo, ul_smat_ldep1[ti % NTRK]);
#endif
    if (T_SPREAD(t))
        SPREAD_CLEAR(t);
    if (fade)                                           /* engine switch: the old engine, its own values */
        for (i = 0; i < 8u; i++) {
            pe_new[i] = t->p[P_E0 + i];
            t->p[P_E0 + i] = t->pe_old[i];
        }
#if FELUCCA_CPU2
    track_lfo_adv(t);                                   /* (the rest of its block after the parts: fx.c mix_block) */
#else
    track_lfo_tick(t);
#endif
    esync_coef(t);                                      /* this block's envelope steps for env_tick (ENV SYNC) */
#if FELUCCA_UNLEASHED
    if (ul_ext.duell[ti % NTRK].drift > 0)
        drift_clk[ti % NTRK]++;
    fumi_track_block(ti % NTRK, t);
#endif
    if (e->block)                                       /* the engine's per-part work (WHEEL: bars, rotor) */
        e->block(t);
#if FELUCCA_UNLEASHED
    int env2_on = sk_env2_active(t);
    int32_t slfo_q15 = ul_l5_step_block_tick(ti % NTRK, t->lfo_ph);
    if (env2_on) sk_m_env2[ti % NTRK] = 0;
#endif
#if FELUCCA_CPU2
#if FELUCCA_UNLEASHED
#ifdef UL_NLOCK_V2_DEFINED
    int nlock_e_ovr = ul_nlock_has_e_ovr(ti % NTRK);
#else
    int nlock_e_ovr = (ul_nlock_has[ti % NTRK] != 0u);
#endif
#else
    int nlock_e_ovr = 0;
#endif
    uint32_t nw = (!mc_parts_busy && !nlock_e_ovr && !(eng_caps(e) & ENG_CAP_NO_PAR_VOICES)) ? MC_WORKERS() : 0u;
    if (nw >= 1u) {
        uint8_t act_idx[NVOICE];
        uint32_t n_act = 0u;
        for (i = 0; i < NVOICE; i++)
            if (t->v[i].active)
                act_idx[n_act++] = (uint8_t)i;
        /* v5.33 MC threshold: avoid OS worker wake-up jitter on light 2-3v 32-smp blocks */
        if (n_act >= 4u || (n_act >= 2u && n >= 64u)) {
            uint32_t n_slices = nw + 1u;
            uint32_t base, rem, pos = 0u, s, ci;
            uint8_t fallback[VPAR_MAX_SLICES];
            if (n_slices > VPAR_MAX_SLICES)
                n_slices = VPAR_MAX_SLICES;
            if (n_slices > n_act)
                n_slices = n_act;
            vpar_ctx.t = t;
            vpar_ctx.e = e;
            vpar_ctx.ti = ti;
            vpar_ctx.n = n;
            vpar_ctx.lfo = lfo;
            vpar_ctx.tune = tune;
            vpar_ctx.tune_fine = tune_fine;
            vpar_ctx.bend16 = bend16;
            vpar_ctx.bend_fine = bend_fine;
            vpar_ctx.fade = (int)fade;
#if FELUCCA_UNLEASHED
            vpar_ctx.env2_on = env2_on;
            vpar_ctx.slfo_q15 = slfo_q15;
#endif
            base = n_act / n_slices;
            rem = n_act % n_slices;
            for (s = 0; s < n_slices; s++) {
                uint32_t cnt = base + (s < rem ? 1u : 0u), k;
                vpar_slices[s].count = (uint8_t)cnt;
                for (k = 0; k < cnt; k++)
                    vpar_slices[s].idx[k] = act_idx[pos++];
                fallback[s] = 0u;
            }
            for (s = 1u; s < n_slices; s++) {
                if (!MC_SUBMIT(vpar_worker_fn, (uintptr_t)s))
                    fallback[s] = 1u;
            }
            vpar_worker_fn(0u);
            for (s = 1u; s < n_slices; s++) {
                if (fallback[s])
                    vpar_worker_fn((uintptr_t)s);
            }
            MC_WAIT_ALL();
            {
                int32_t *sp_buf = SPREAD_BUF(t);
                uint32_t has_spread = T_SPREAD(t);
                for (s = 0; s < n_slices; s++) {
                    const vpar_slice_t *sl = &vpar_slices[s];
                    for (ci = 0; ci < n; ci++) {
                        out[ci] += sl->out[ci];
                        if (has_spread)
                            sp_buf[ci] += sl->spread[ci];
#if FELUCCA_UNLEASHED
                        if (sl->dpan_on)
                            sk_dpan_side[ti % NPART][ci] += sl->dpan[ci];
#if !defined(__PI32V2__)
                        if (ti < NTRK) {
                            ul_v_f32_m[ti][ci] += sl->out_f[ci];
                            if (has_spread)
                                ul_v_f32_sp[ti][ci] += sl->spread_f[ci];
                            if (sl->dpan_on)
                                ul_v_f32_dpan[ti][ci] += sl->dpan_f[ci];
                        }
#endif
#endif
                    }
#if FELUCCA_UNLEASHED
                    if (sl->dpan_on) {
                        sk_dpan_on[ti % NPART] = 1u;
#if !defined(__PI32V2__)
                        if (ti < NTRK)
                            ul_v_f32_dpan_on[ti] = 1u;
#endif
                    }
#endif
                    nr += sl->nr;
                }
            }
        } else {
            for (i = 0; i < NVOICE; i++) {
                nr += track_render_voice(
                    t, e, ti, i, n, lfo, tune, tune_fine, bend16, bend_fine, (int)fade,
#if FELUCCA_UNLEASHED
                    env2_on, slfo_q15,
                    sk_dpan_side[ti % NPART], &sk_dpan_on[ti % NPART],
#if !defined(__PI32V2__)
                    ul_v_f32_dpan[ti % NTRK], ul_v_f32_m[ti % NTRK], ul_v_f32_sp[ti % NTRK],
#endif
#endif
                    out, SPREAD_BUF(t));
            }
#if FELUCCA_UNLEASHED && !defined(__PI32V2__)
            if (ti < NTRK && sk_dpan_on[ti % NPART])
                ul_v_f32_dpan_on[ti] = 1u;
#endif
        }
    } else
#endif
    {
        for (i = 0; i < NVOICE; i++) {
            nr += track_render_voice(
                t, e, ti, i, n, lfo, tune, tune_fine, bend16, bend_fine, (int)fade,
#if FELUCCA_UNLEASHED
                env2_on, slfo_q15,
                sk_dpan_side[ti % NPART], &sk_dpan_on[ti % NPART],
#if !defined(__PI32V2__)
                ul_v_f32_dpan[ti % NTRK], ul_v_f32_m[ti % NTRK], ul_v_f32_sp[ti % NTRK],
#endif
#endif
                out, SPREAD_BUF(t));
        }
#if FELUCCA_UNLEASHED && !defined(__PI32V2__)
        if (ti < NTRK && sk_dpan_on[ti % NPART])
            ul_v_f32_dpan_on[ti] = 1u;
#endif
    }
    if (steal_pos[ti] < steal_len[ti]) {
        uint32_t sp = steal_pos[ti], rem = steal_len[ti] - sp;
        uint32_t take = rem < n ? rem : n;
        if (steal_on[ti]) {
            for (i = 0; i < take; i++) {
                out[i] += steal_buf[ti][sp + i];
#if FELUCCA_UNLEASHED && !defined(__PI32V2__)
                ul_v_f32_m[ti][i] += (float)steal_buf[ti][sp + i] * (1.0f / 32768.0f);
#endif
            }
            nr++;
        }
        if (steal_sd_on[ti]) {
            int32_t *sb = T_SPREAD(t) ? SPREAD_BUF(t) : out;
            for (i = 0; i < take; i++) {
                sb[i] += steal_side[ti][sp + i];
#if FELUCCA_UNLEASHED && !defined(__PI32V2__)
                if (T_SPREAD(t))
                    ul_v_f32_sp[ti][i] += (float)steal_side[ti][sp + i] * (1.0f / 32768.0f);
                else
                    ul_v_f32_m[ti][i] += (float)steal_side[ti][sp + i] * (1.0f / 32768.0f);
#endif
            }
            nr++;
        }
        if (steal_dpan_on[ti]) {
#if FELUCCA_UNLEASHED
            if (!T_SPREAD(t)) {
                for (i = 0; i < take; i++) {
                    sk_dpan_side[ti % NPART][i] += steal_dpan[ti][sp + i];
#if !defined(__PI32V2__)
                    ul_v_f32_dpan[ti][i] += (float)steal_dpan[ti][sp + i] * (1.0f / 32768.0f);
#endif
                }
                sk_dpan_on[ti % NPART] = 1u;
#if !defined(__PI32V2__)
                ul_v_f32_dpan_on[ti] = 1u;
#endif
            } else {
                int32_t *sb = SPREAD_BUF(t);
                for (i = 0; i < take; i++) {
                    sb[i] -= steal_dpan[ti][sp + i];
#if !defined(__PI32V2__)
                    ul_v_f32_sp[ti][i] -= (float)steal_dpan[ti][sp + i] * (1.0f / 32768.0f);
#endif
                }
            }
#endif
            nr++;
        }
        sp += take;
        steal_pos[ti] = (uint8_t)sp;
        if (sp >= steal_len[ti]) {
            steal_on[ti] = steal_sd_on[ti] = steal_dpan_on[ti] = 0u;
            steal_pos[ti] = steal_len[ti] = 0u;
        }
    }
    if (T_SPREAD(t)) {
        SPREAD_SUM(out, t);                /* out: every voice; spread_buf: the left ones */
#if FELUCCA_UNLEASHED && !defined(__PI32V2__)
        if (ti < NTRK) {
            for (i = 0u; i < n; i++)
                ul_v_f32_m[ti][i] += ul_v_f32_sp[ti][i];
        }
#endif
    }
    if (e->post) {                                      /* the engine's own effect over the part (ADPCM: its echo) */
#if FELUCCA_UNLEASHED && !defined(__PI32V2__)
        ul_post_f32_fn pf32 = ENG_POST_F32[t->engine % NENGINES];
        if (pf32 && ti < NTRK) {
            float m_pre[CTL], s_pre[CTL];
            uint32_t p_nr;
            for (i = 0u; i < n; i++) { m_pre[i] = ul_v_f32_m[ti][i]; s_pre[i] = ul_v_f32_dpan[ti][i]; }
            p_nr = pf32(t, ul_v_f32_m[ti], ul_v_f32_dpan[ti], n);
            nr += p_nr;
            ul_v_f32_on[ti] = 1u;
            for (i = 0u; i < n; i++) {
                float dm = ul_v_f32_m[ti][i] - m_pre[i];
                float ds = ul_v_f32_dpan[ti][i] - s_pre[i];
                if (dm != 0.0f) out[i] += ul_f32_lround(dm * 32768.0f);
                if (ds != 0.0f) {
                    sk_dpan_side[ti % NPART][i] += ul_f32_lround(ds * 32768.0f);
                    sk_dpan_on[ti % NPART] = 1u;
                    ul_v_f32_dpan_on[ti] = 1u;
                }
            }
        } else {
            int32_t post_pre[CTL];
            if (ti < NTRK)
                for (i = 0u; i < n; i++) post_pre[i] = out[i];
            ul_vside_on = 0u;
            nr += e->post(t, out, n);
            if (ti < NTRK) {
                for (i = 0u; i < n; i++) {
                    if (out[i] != post_pre[i])
                        ul_v_f32_m[ti][i] += (float)(out[i] - post_pre[i]) * (1.0f / 32768.0f);
                }
                if (ul_vside_on && !T_SPREAD(t)) {
                    for (i = 0u; i < n; i++) {
                        sk_dpan_side[ti % NPART][i] += ul_vside[i];
                        ul_v_f32_dpan[ti][i] += (float)ul_vside[i] * (1.0f / 32768.0f);
                    }
                    sk_dpan_on[ti % NPART] = 1u;
                    ul_v_f32_dpan_on[ti] = 1u;
                }
            }
        }
#else
        nr += e->post(t, out, n);
#endif
    }
#if FELUCCA_UNLEASHED
    if (nr && ul_draw_flt[ti % NTRK].on) {
#if !defined(__PI32V2__)
        int32_t df_pre[CTL], df_sp_pre[CTL];
        int32_t *spb = T_SPREAD(t) ? SPREAD_BUF(t) : 0;
        if (ti < NTRK) {
            for (i = 0u; i < n; i++) {
                df_pre[i] = out[i];
                if (spb) df_sp_pre[i] = spb[i];
            }
        }
        ul_draw_flt_process(ti % NTRK, out, spb, n);
        if (ti < NTRK) {
            for (i = 0u; i < n; i++) {
                if (out[i] != df_pre[i])
                    ul_v_f32_m[ti][i] += (float)(out[i] - df_pre[i]) * (1.0f / 32768.0f);
                if (spb && spb[i] != df_sp_pre[i])
                    ul_v_f32_sp[ti][i] += (float)(spb[i] - df_sp_pre[i]) * (1.0f / 32768.0f);
            }
        }
#else
        ul_draw_flt_process(ti % NTRK, out, T_SPREAD(t) ? SPREAD_BUF(t) : 0, n);
#endif
    }
#endif
#if !defined(__PI32V2__)
    if (res_slew_on && res_slot < 8u)
        t->p[P_E0 + res_slot] = res_keep;
    if (ti < NTRK) {
        float target_lvl = ul_pf_get(t, P_LEVEL);
        float block_q12 = ul_level_q12_f((float)t->p[P_LEVEL]);
        if (nr > 0u && block_q12 > 0.0f &&
            (fm_fabsf(ul_trk_slew[ti].lvl.y - target_lvl) > 1e-4f ||
             fm_fabsf(target_lvl - (float)t->p[P_LEVEL]) > 1e-4f)) {
            float inv_blk = 1.0f / block_q12;
            float g_slew = ul_tpt_smooth_G(180.0f, (float)FS);
            int32_t *spb = T_SPREAD(t) ? SPREAD_BUF(t) : 0;
            for (i = 0u; i < n; i++) {
                float lv = ul_tpt_smooth_step(&ul_trk_slew[ti].lvl, target_lvl, g_slew);
                float sc = ul_vp_clampf(ul_level_q12_f(lv) * inv_blk, 0.0f, 64.0f);
                out[i] = (int32_t)((float)out[i] * sc);
                if (spb)
                    spb[i] = (int32_t)((float)spb[i] * sc);
#if FELUCCA_UNLEASHED
                ul_v_f32_m[ti][i] *= sc;
                if (spb)
                    ul_v_f32_sp[ti][i] *= sc;
#endif
            }
        } else {
            ul_tpt_smooth_snap(&ul_trk_slew[ti].lvl, target_lvl);
        }
    }
#endif
    if (fade) {
        for (i = 0; i < 8u; i++)
            t->p[P_E0 + i] = pe_new[i];
        t->xf--;
    }
    return nr;
}
