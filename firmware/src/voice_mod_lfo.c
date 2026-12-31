/* SPDX-License-Identifier: GPL-3.0-only */
/* Per-voice LFO, chaos, Perlin & spread helpers — extracted from voice.c (Ola R8 unity-build split). */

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
