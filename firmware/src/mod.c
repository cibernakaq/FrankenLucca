/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* Modulation matrix: per track four slots, each SRC -> DST by AMT (-64..63), added to the fixed
 * routings (ENV DEST, LFO DEST). Runs in the audio ISR (fx.c mix_part, voice.c track_render).
 *
 * Sources, Q15:
 *   LFO   the track LFO with its FADE (as LFO DEST), bipolar; with LFO 2 POL UNI 0..1 (1.2)
 *   ENV   the amp envelope of the voice (after the engine's own amp curve, as ENV DEST), 0..1
 *   VEL   the note-on velocity (before UNISON's level scaling), 0..1
 *   KEY   the note relative to C4, bipolar: +-64 semitones = +-1 (an octave = 0.19)
 *   RAND  a new random value per note-on (its own generator: the shared rng is not touched), bipolar
 *   MODW  MIDI CC1, AT channel aftertouch, EXPR CC11 of the track's channel (seq.c), 0..1; until a
 *         controller arrives (and after CC121 RESET ALL CONTROLLERS) MODW and AT are 0, EXPR 1
 *   S&H   (#132) a random value held for one cycle of the track LFO: the value LFO WAVE S&H steps through
 *         (voice.c lfo_rand, drawn as each cycle starts, whatever the WAVE), without the LFO's FADE, POL or
 *         DEPTH; bipolar, 0 until the LFO's first cycle ends. It follows RATE and SYNC (a step per note value)
 *   SLEW  (#132) S&H slewed: it glides linearly from the cycle before's value to this cycle's over the cycle
 *         (a smooth random line, one cycle behind S&H, continuous where S&H steps); bipolar
 *   Both are per track (one value for every voice) and cost no state but the one value kept per cycle.
 * Destinations:
 *   per voice (vmod_t, like the fixed routings):
 *     PITCH  AMT 63 at a full source = +-11.8 semitones (as LFO DEST PIT)
 *     CUT    m->cutoff, SHP m->shape: AMT 63 = +-63 steps (as ENV DEST); the sums are clamped to what
 *            the fixed routings can reach, so the engines see no new range
 *     AMP    a gain <= 1: AMT > 0 the source opens it (AMT 64: silent at 0, full at 1), AMT < 0 closes it
 *            (bipolar sources as 0..1, as LFO DEST AMP); several AMP slots multiply
 *   per track, once per block: PAN, DIST CHO DLY REV (the sends), RATE (LFO rate), VIB (LFO DEST PIT, the
 *     vibrato depth), E1..E8 (the engine's parameters P_E0..P_E7, named by the engine): AMT 64 at a full
 *     source = the parameter's whole range; the sum is clamped to its range
 *   DEPTH (#132, per track): the depth of the track LFO, a gain <= 1 on it as AMP is on the voice (AMT > 0 the source
 *     opens it, AMT 64: none at 0, full at 1; AMT < 0 closes it; several DEPTH slots multiply): it scales the LFO
 *     wherever it goes, the four LFO DEST routings and the matrix's LFO source (not S&H / SLEW). With RATE (the LFO's
 *     rate) the matrix modulates the modulator: MODW -> DEPTH is a mod-wheel LFO, ENV -> DEPTH an LFO that
 *     follows the note's envelope. A DEPTH slot whose source is the LFO takes it unscaled
 * A per-voice source on a per-block destination takes the latest note-on's value (VEL, KEY, RAND), ENV the
 * envelope of the latest note-on's voice (one block late, 0 when it has ended).
 *   at a note (1.5.6, Discussion #213, humanizing; read once per note-on / step, never per block or sample):
 *   VEL   the note-on velocity: AMT 64 at a full source = +-127 (the sum clamped to 1..127), before the note
 *         starts, so the voice, the engine and the matrix's own VEL source all take the new one. Every note-on
 *         (keys, MIDI, the sequencer, the arp); RAND is the note's own (a chord's notes each their own)
 *   TIME  a sequencer step plays late: 0 .. 30 ms at AMT 64 of a full source (and never past 7/16 of the step, as
 *         NUDGE). Bipolar sources as 0..1, AMT < 0 the other way round (as AMP reads them); a step's VEL and KEY
 *         are its own (its first note), RAND a new value per step. Late only (early would need the step before
 *         to know). A step plays on time with a ratchet, as a NUDGE does; the step's own NUDGE adds to it
 *   Both cost nothing while no slot has them; mod_begin skips them
 *
 * Per-block destinations are modulated in place: mod_begin writes the modulated values into t->p for the
 * part's block (its render and its mix in fx.c mix_part) and mod_end puts the stored values back. Both run
 * in the audio ISR, so nothing outside it ever sees a modulated value (the UI, the editor, projects and
 * presets read and write t->p from the main loop, which the ISR preempts; TIMER5 only fills the MIDI rings),
 * and the engines read t->p as before. An engine reads its parameters in note_on (events_block) unmodulated.
 * Nothing active (every slot with SRC, DST or AMT at 0): no work, and the sound is bit-identical. */
enum { MS_OFF, MS_LFO, MS_ENV, MS_VEL, MS_KEY, MS_RAND, MS_MODW, MS_AT, MS_EXPR, MS_SH, MS_SLEW,
#if FELUCCA_UNLEASHED
       MS_LFO2, MS_SH2, MS_SLEW2, MS_CYC, MS_ENV2,
#endif
       MS_N };
enum { MD_OFF, MD_PITCH, MD_CUT, MD_SHP, MD_AMP, MD_PAN, MD_DIST, MD_CHO, MD_DLY, MD_REV, MD_RATE, MD_VIB, MD_E1,
       MD_DEPTH = MD_E1 + 8, MD_VEL, MD_TIME,
#if FELUCCA_UNLEASHED
       MD_CUT2, MD_RES2, MD_MRPH,
#endif
       MD_N };   /* (append-only: the stored values keep their meaning) */
_Static_assert(NELEM(N_MSRC) == MS_N && NELEM(N_MDST) == MD_N, "N_MSRC / N_MDST == MS_* / MD_*");
_Static_assert(P_M2SRC == P_M1SRC + 3 && P_M4AMT == P_M1SRC + 11 && P_M4AMT + 1 == P_FM1_ATK, "matrix slots: 3 ids each");
#define NMSLOT 4u
#define NMSLOT_ALL (NMSLOT + 1u)  /* + 1.8's AFTERTOUCH (VOICE 3): a slot of its own, its source AT (P_ATDST, P_ATAMT) */
#if FELUCCA_UNLEASHED
#define MS_VOICE(s) (((s) >= MS_ENV && (s) <= MS_RAND) || (s) == MS_CYC || (s) == MS_ENV2)
#define MS_BIPOLAR(s) ((s) == MS_LFO || (s) == MS_KEY || (s) == MS_RAND || ((s) >= MS_SH && (s) != MS_CYC && (s) != MS_ENV2))
#else
#define MS_VOICE(s) ((s) >= MS_ENV && (s) <= MS_RAND)             /* a value per voice */
#define MS_BIPOLAR(s) ((s) == MS_LFO || (s) == MS_KEY || (s) == MS_RAND || (s) >= MS_SH)
#endif
#define MD_ENGINE(d) ((d) >= MD_E1 && (d) < MD_E1 + 8)           /* E1..E8: P_E0..P_E7 */

/* slot k's source, destination, amount (k == NMSLOT: AFTERTOUCH's) */
static inline uint32_t ms_src(const int16_t *p, uint32_t k) { return k < NMSLOT ? (uint32_t)p[P_M1SRC + 3u * k] : MS_AT; }
static inline int32_t ms_dst(const int16_t *p, uint32_t k) { return k < NMSLOT ? p[P_M1DST + 3u * k] : p[P_ATDST]; }
static inline int32_t ms_amt(const int16_t *p, uint32_t k) { return k < NMSLOT ? p[P_M1AMT + 3u * k] : p[P_ATAMT]; }
/* the slots to look at: AFTERTOUCH's only while it routes (the matrix's own loops as before otherwise) */
static inline uint32_t ms_n(const int16_t *p) { return NMSLOT + (p[P_ATDST] && p[P_ATAMT]); }

/* the track parameter of a per-block destination */
static uint32_t mod_param(uint32_t d)
{
    static const uint8_t ID[MD_E1] = {[MD_PAN] = P_PAN, [MD_DIST] = P_DIST, [MD_CHO] = P_CHOR, [MD_DLY] = P_DLY,
                                      [MD_REV] = P_REV, [MD_RATE] = P_LRATE, [MD_VIB] = P_LD_PIT};
    return MD_ENGINE(d) ? P_E0 + d - MD_E1 : ID[d];
}

#if !defined(__PI32V2__)
/* Float32 shadow parameter bank (NPARAM = P_COUNT) synced with t->p[] so 14-bit NRPN,
 * matrix modulation, and Tessera cords preserve sub-integer resolution without touching track_t ABI. */
static float   ul_pf[NTRK][P_COUNT];
static int16_t ul_pf_snap[NTRK][P_COUNT];
static uint8_t ul_pf_init[NTRK];

static inline void ul_pf_sync_track(track_t *t)
{
    uint32_t ti = (uint32_t)(t - trk), id;
    if (ti >= NTRK) return;
    if (!ul_pf_init[ti]) {
        for (id = 0u; id < P_COUNT; id++) {
            ul_pf_snap[ti][id] = t->p[id];
            ul_pf[ti][id] = (float)t->p[id];
        }
        ul_pf_init[ti] = 1u;
        return;
    }
    for (id = 0u; id < P_COUNT; id++) {
        if (t->p[id] != ul_pf_snap[ti][id]) {
            ul_pf_snap[ti][id] = t->p[id];
            ul_pf[ti][id] = (float)t->p[id];
        }
    }
}

static inline void ul_pf_set(track_t *t, uint32_t id, float vf, int32_t pmin, int32_t pmax)
{
    uint32_t ti = (uint32_t)(t - trk);
    int32_t vi;
    if (ti >= NTRK || id >= P_COUNT) return;
    if (vf < (float)pmin) vf = (float)pmin;
    if (vf > (float)pmax) vf = (float)pmax;
    vi = (int32_t)(vf + (vf >= 0.0f ? 0.5f : -0.5f));
    if (vi < pmin) vi = pmin;
    if (vi > pmax) vi = pmax;
    t->p[id] = (int16_t)vi;
    ul_pf_snap[ti][id] = (int16_t)vi;
    ul_pf[ti][id] = vf;
    ul_pf_init[ti] = 1u;
}

static inline float ul_pf_get(const track_t *t, uint32_t id)
{
    uint32_t ti = (uint32_t)(t - trk);
    if (ti >= NTRK || id >= P_COUNT) return 0.0f;
    if (!ul_pf_init[ti] || t->p[id] != ul_pf_snap[ti][id])
        return (float)t->p[id];
    return ul_pf[ti][id];
}
#endif

#define MODW_KMAX (NMSLOT_ALL + 1u)
typedef struct {                 /* a part's, while mix_part renders it (one per part: two cores render at once, fx.c mix_block) */
    uint8_t on;                  /* a slot is active: track_render calls mod_voice */
    uint8_t amp;                 /* an AMP slot: the voice gain applies */
    uint8_t nv, nk;              /* voice terms, per-block parameters held */
    int32_t pit, cut, shp, gain; /* per voice, from the per-track sources (gain Q15) */
    int32_t ldep;                /* DEPTH: the track LFO's gain (Q15; 32767 = none, track_render leaves it alone) */
#if FELUCCA_UNLEASHED
    int32_t mw_pit, mw_fine;     /* default expressive CC1 pitch vibrato (1/16 st + fine) */
#endif
    uint8_t vsrc[NMSLOT_ALL], vdst[NMSLOT_ALL];
    int8_t vamt[NMSLOT_ALL];
    uint8_t kid[MODW_KMAX];      /* per-block: the parameter, its stored value */
    int16_t keep[MODW_KMAX];
#if !defined(__PI32V2__)
    float keep_f[MODW_KMAX];
#endif
} modw_t;
#if FELUCCA_UNLEASHED
static uint32_t mw_lfo_ph[NTRK];
#endif
#if FELUCCA_CPU2
static modw_t mod_w[NTRK];
#define MOD(t) (mod_w[C1_PI(t)])
#else
static modw_t mod;               /* (one core: the one of 1.6, the same code) */
#define MOD(t) mod
#endif
#define MOD_W_CLEAR() memset(&MOD(&trk[0]), 0, C1_NP * sizeof(modw_t))   /* (the host tests: every part's) */

static uint32_t mod_seed = 0x2545F491u;
static int16_t mod_rand(void)    /* RAND of a note-on: xorshift32, bipolar */
{
    mod_seed ^= mod_seed << 13;
    mod_seed ^= mod_seed >> 17;
    mod_seed ^= mod_seed << 5;
    return (int16_t)(mod_seed >> 16);
}

static int32_t mod_key(uint32_t note) { return clamp(((int32_t)note - 60) * 512, -32767, 32767); }

/* S&H: the value of the LFO's cycle (voice.c lfo_rand; 0 before its first one ends), bipolar */
static int32_t mod_sh(const track_t *t) { return t->lfo_rnd ? (int32_t)(t->lfo_rnd >> 16) - 32768 : 0; }

#if FELUCCA_UNLEASHED
static int32_t lfo2_val_of(uint32_t ti);
static int32_t lfo2_sh_of(uint32_t ti);
static int32_t lfo2_slew_of(uint32_t ti);
static int lfo2_is_uni(uint32_t ti);
#define MS_IS_UNI_LFO(t, s) (((s) == MS_LFO && (t)->p[P_LPOL]) || ((s) == MS_LFO2 && lfo2_is_uni((uint32_t)((t) - trk))))
#else
#define MS_IS_UNI_LFO(t, s) ((s) == MS_LFO && (t)->p[P_LPOL])
#endif

static uint8_t ul_mw_range_pct = 100u; /* v5.24: global Mod Wheel range 0..200% */
static inline int32_t ul_mw_scaled(uint8_t raw_mw)
{
    int32_t v = ((int32_t)raw_mw * (int32_t)ul_mw_range_pct) / 100;
    return v > 127 ? 127 : (v < 0 ? 0 : v);
}

/* source s of the track: the per-track ones, the per-voice ones of the latest note-on */
static int32_t mod_tsrc(const track_t *t, uint32_t s, int32_t lfo)
{
    switch (s) {
    case MS_SH:
        return mod_sh(t);
    case MS_SLEW:                                       /* the cycle before's value .. this one's, by the phase */
        return t->lfo_prev + (((mod_sh(t) - t->lfo_prev) * (int32_t)(t->lfo_ph >> 17)) >> 15);
#if FELUCCA_UNLEASHED
    case MS_LFO2:
        return lfo2_val_of((uint32_t)(t - trk));
    case MS_SH2:
        return lfo2_sh_of((uint32_t)(t - trk));
    case MS_SLEW2:
        return lfo2_slew_of((uint32_t)(t - trk));
    case MS_CYC:
        return t->v[t->m_vi].active ? duell_cycle_value((track_t *)(uintptr_t)t, (voice_t *)(uintptr_t)&t->v[t->m_vi]) : 0;
    case MS_ENV2:
        return sk_m_env2[(uint32_t)(t - trk) % NTRK];
#endif
    case MS_LFO:
        return lfo;
    case MS_ENV:
        return t->m_env;
    case MS_VEL:
        return t->m_vel * 258;
    case MS_KEY:
        return mod_key(t->m_key);
    case MS_RAND:
        return t->m_rnd;
    case MS_MODW:
        return ul_mw_scaled(t->mw) * 258;
    case MS_AT:
        return t->at * 258;
    default:
        return (127 - t->ex_off) * 258;
    }
}

/* AMP: the gain (Q15, 0..32767) of source x (bipolar: as 0..1) at amount a */
static int32_t mod_gain(uint32_t s, int32_t x, int32_t a)
{
    int32_t u = MS_BIPOLAR(s) ? (x + 32768) >> 1 : x;
    return clamp(32767 - (a > 0 ? ((32767 - u) * a) >> 6 : (u * -a) >> 6), 0, 32767);
}

/* a per-voice destination d by source value x, amount a */
static void mod_voice_add(uint32_t s, uint32_t d, int32_t x, int32_t a, int32_t *pit, int32_t *cut, int32_t *shp,
                          int32_t *gain)
{
    if (d == MD_PITCH)
        *pit += (x * a * 3) >> 15;
    else if (d == MD_CUT)
        *cut += (x * a) >> 7;
    else if (d == MD_SHP)
        *shp += (x * a) >> 7;
    else
        *gain = mulq15(*gain, mod_gain(s, x, a));
}

/* DEPTH: the track LFO's gain (Q15) from the DEPTH slots, 32767 = none (lfo: the LFO unscaled; a per-voice source
 * takes the latest note's value, as on the other per-block destinations). Its own function: mod_begin's loop stays
 * what it was */
static __attribute__((noinline)) int32_t mod_depth(const track_t *t, int32_t lfo)
{
    const int16_t *p = t->p;
    int32_t g = 32767;
    uint32_t k;
    for (k = 0; k < NMSLOT; k++) {
        uint32_t s = (uint32_t)p[P_M1SRC + 3u * k];
        if (p[P_M1DST + 3u * k] == MD_DEPTH && p[P_M1AMT + 3u * k] && s && s < MS_N)
            g = mulq15(g, mod_gain(MS_IS_UNI_LFO(t, s) ? MS_ENV : s, mod_tsrc(t, s, lfo), p[P_M1AMT + 3u * k]));
    }
    if (p[P_ATDST] == MD_DEPTH && p[P_ATAMT])           /* 1.8: AFTERTOUCH's */
        g = mulq15(g, mod_gain(MS_AT, mod_tsrc(t, MS_AT, lfo), p[P_ATAMT]));
    return g;
}

/* mod_begin's slot (s, d, a): a per-voice term into mw, or a per-block offset into off (inlined: the matrix's loop
 * as it was, AFTERTOUCH's slot after it) */
static inline __attribute__((always_inline)) void mod_slot(track_t *t, modw_t *mw, int32_t *off,
#if !defined(__PI32V2__)
                                                           float *off_f,
#endif
                                                           int32_t lfo, uint32_t s, uint32_t d, int32_t a)
{
    const int16_t *p = t->p;
    uint32_t j;
    if (!s || !d || !a || s >= MS_N || d == MD_DEPTH || d == MD_VEL || d == MD_TIME || d >= MD_N)
        return;
#if FELUCCA_UNLEASHED
    if (d >= MD_CUT2) {
        uint32_t ti = (uint32_t)(t - trk) % NTRK;
        int32_t x = mod_tsrc(t, s, lfo);
        if (d == MD_CUT2)
            ul_f2_mod_cut[ti] = (int16_t)clamp((int32_t)ul_f2_mod_cut[ti] + ((x * a) >> 7), -(127 << 8), (127 << 8));
        else if (d == MD_RES2)
            ul_f2_mod_res[ti] = (int16_t)clamp((int32_t)ul_f2_mod_res[ti] + (((x * a) >> 14) / 1), -127, 127);
        else if (d == MD_MRPH)
            ul_mac_block_mrph[ti] = (int8_t)clamp((int32_t)ul_mac_block_mrph[ti] + ((x * a * 100) >> 21), -100, 100);
        return;
    }
#endif
    if (d <= MD_AMP) {                                  /* per voice */
        mw->amp |= d == MD_AMP;
        if (MS_VOICE(s)) {
            mw->vsrc[mw->nv] = (uint8_t)s;
            mw->vdst[mw->nv] = (uint8_t)d;
            mw->vamt[mw->nv++] = (int8_t)a;
        } else {                                        /* (a UNI LFO, 0..1, takes AMP as ENV does) */
            mod_voice_add(MS_IS_UNI_LFO(t, s) ? MS_ENV : s, d, mod_tsrc(t, s, lfo), a, &mw->pit, &mw->cut,
                          &mw->shp, &mw->gain);
        }
        return;
    }
    {                                                   /* per block: AMT 64 = the whole range */
        uint32_t id = mod_param(d);
        const param_desc_t *pd = id >= P_E0 ? &ENGINES[t->engine]->edit[id - P_E0] : &TP[id];
        int32_t x = mod_tsrc(t, s, lfo);
        for (j = 0; j < mw->nk && mw->kid[j] != id; j++)
            ;
        if (j == mw->nk) {
            mw->kid[j] = (uint8_t)id;
            mw->keep[j] = p[id];
            off[j] = 0;
#if !defined(__PI32V2__)
            {
                uint32_t ti_m = (uint32_t)(t - trk);
                mw->keep_f[j] = ti_m < NTRK ? ul_pf[ti_m][id] : (float)p[id];
                off_f[j] = 0.0f;
            }
#endif
            mw->nk++;
        }
        off[j] += (((x * a) >> 6) * (pd->max - pd->min)) >> 15;
#if !defined(__PI32V2__)
        off_f[j] += ((float)x * (1.0f / 32768.0f)) * ((float)a * (1.0f / 64.0f)) * (float)(pd->max - pd->min);
#endif
    }
}

#if FELUCCA_UNLEASHED
static int mod_has_explicit_mw(const track_t *t)
{
    const int16_t *p = t->p;
    uint32_t k, ti, i;
    for (k = 0u; k < NMSLOT; k++)
        if (p[P_M1SRC + 3u * k] == MS_MODW && p[P_M1DST + 3u * k] && p[P_M1AMT + 3u * k])
            return 1;
    ti = (uint32_t)(t - trk) % NTRK;
    for (i = 0u; i < UL_SMAT_SLOTS; i++) {
        const ul_smod_slot_t *sl = &ul_smat[ti][i];
        if ((sl->flags & SM_FLG_BYPASS) || !sl->dst)
            continue;
        if (sl->src == SM_SRC_MODW && (sl->amt || sl->scale_vca))
            return 1;
        if (sl->ctrl_src == SM_SRC_MODW && sl->ctrl_amt && sl->src)
            return 1;
    }
    return 0;
}
#endif

/* before a part's block (fx.c mix_part): the per-track offsets, the per-block destinations into t->p.
 * 0 = no slot active (then nothing changed) */
static __attribute__((noinline)) int mod_begin(track_t *t)
{
    const int16_t *p = t->p;
    int32_t lfo, off[MODW_KMAX];
#if !defined(__PI32V2__)
    float off_f[MODW_KMAX];
#endif
    uint32_t k, j, at = p[P_ATDST] && p[P_ATAMT] && (p[P_ATDST] < MD_VEL || p[P_ATDST] >= MD_CUT2);
    int mw_def_active = 0;
    modw_t *mw = &MOD(t);
#if FELUCCA_UNLEASHED
    {
        uint32_t ti = (uint32_t)(t - trk) % NTRK;
        ul_f2_mod_cut[ti] = 0;
        ul_f2_mod_res[ti] = 0;
        ul_mac_block_mrph[ti] = 0;
    }
    mw->mw_pit = 0;
    mw->mw_fine = 0;
    mw_def_active = (t->mw > 0 && mw_default_mode < 3u && !mod_has_explicit_mw(t));
#endif
    mw->on = 0;
    for (k = 0; k < NMSLOT; k++)                        /* (VEL and TIME: at the notes, not here) */
        if (p[P_M1SRC + 3u * k] && p[P_M1DST + 3u * k] && p[P_M1AMT + 3u * k] &&
            (p[P_M1DST + 3u * k] < MD_VEL || p[P_M1DST + 3u * k] >= MD_CUT2))
            break;
    if (k == NMSLOT && !at && !mw_def_active)
        return 0;
#if !defined(__PI32V2__)
    ul_pf_sync_track(t);
#endif
    lfo = mulq15(t->lfo_val, t->lfo_fade);              /* (the LFO of the block before: track_render ticks it) */
    mw->on = 1;
    mw->amp = 0;
    mw->nv = mw->nk = 0;
    mw->pit = mw->cut = mw->shp = 0;
    mw->gain = 32767;
    mw->ldep = mod_depth(t, lfo);                       /* DEPTH first: the other slots see the LFO it leaves */
    if (mw->ldep < 32767)
        lfo = mulq15(lfo, mw->ldep);
    for (; k < NMSLOT; k++)
        mod_slot(t, mw, off,
#if !defined(__PI32V2__)
                 off_f,
#endif
                 lfo, (uint32_t)p[P_M1SRC + 3u * k], (uint32_t)p[P_M1DST + 3u * k], p[P_M1AMT + 3u * k]);
    if (at)                                             /* 1.8: AFTERTOUCH's */
        mod_slot(t, mw, off,
#if !defined(__PI32V2__)
                 off_f,
#endif
                 lfo, MS_AT, (uint32_t)p[P_ATDST], p[P_ATAMT]);
#if FELUCCA_UNLEASHED
    if (mw_def_active) {
        uint32_t ti_m = (uint32_t)(t - trk) % NTRK;
        uint32_t mode = mw_default_mode;
        uint32_t eng_r = t->eng_req % NENGINES;
        uint32_t ph = mw_lfo_ph[ti_m];
        mw_lfo_ph[ti_m] = ph + (uint32_t)((5.5 * (double)CTL / (double)FS) * 4294967296.0);
        uint32_t idx = ph >> 22;
        int32_t frac = (int32_t)((ph >> 10) & 0xFFFu);
        int32_t s0 = SINE[idx], s1 = SINE[(idx + 1u) & 1023u];
        int32_t sin_q15 = s0 + (((s1 - s0) * frac) >> 12);
        if (mode == 0u && eng_r == ENGI_WHEEL) {
            uint32_t id = P_E7;
            int32_t boost = (t->mw >= 64u) ? 2 : 1;
            for (j = 0u; j < mw->nk && mw->kid[j] != id; j++)
                ;
            if (j == mw->nk && mw->nk < MODW_KMAX) {
                mw->kid[j] = (uint8_t)id;
                mw->keep[j] = p[id];
                off[j] = 0;
#if !defined(__PI32V2__)
                mw->keep_f[j] = ti_m < NTRK ? ul_pf[ti_m][id] : (float)p[id];
                off_f[j] = 0.0f;
#endif
                mw->nk++;
            }
            if (j < mw->nk) {
                off[j] += boost;
#if !defined(__PI32V2__)
                off_f[j] += (float)boost;
#endif
            }
        } else if (mode == 0u && eng_r == ENGI_FRODHES) {
            uint32_t id = P_E5;
            int32_t boost = (int32_t)t->mw;
            for (j = 0u; j < mw->nk && mw->kid[j] != id; j++)
                ;
            if (j == mw->nk && mw->nk < MODW_KMAX) {
                mw->kid[j] = (uint8_t)id;
                mw->keep[j] = p[id];
                off[j] = 0;
#if !defined(__PI32V2__)
                mw->keep_f[j] = ti_m < NTRK ? ul_pf[ti_m][id] : (float)p[id];
                off_f[j] = 0.0f;
#endif
                mw->nk++;
            }
            if (j < mw->nk) {
                off[j] += boost;
#if !defined(__PI32V2__)
                off_f[j] += (float)boost;
#endif
            }
        } else if (mode == 0u) {
            int32_t mw_scale = ((int32_t)t->mw * 2048) / 127;
            int32_t vib_q8 = (sin_q15 * mw_scale) >> 15;
            int32_t vp = vib_q8 >= 0 ? (vib_q8 >> 8) : -((-vib_q8) >> 8);
            int32_t vrem = vib_q8 - (vp << 8);
            mw->mw_pit = vp;
            mw->mw_fine = (vrem * 3787) >> 16;
        } else if (mode == 1u) {
            int32_t u_down = (32767 - sin_q15) >> 1;
            int32_t depth_q15 = ((int32_t)t->mw * 27852) / 127;
            int32_t tg = 32767 - mulq15(u_down, depth_q15);
            mw->amp = 1u;
            mw->gain = mulq15(mw->gain, clamp(tg, 0, 32767));
        } else if (mode == 2u) {
            mw->cut += ((int32_t)t->mw * 258 * 63) >> 7;
        }
    }
#endif
    for (j = 0; j < mw->nk; j++) {
        uint32_t id = mw->kid[j];
#if FELUCCA_UNLEASHED
        uint32_t pd_eng = (t->engine == t->eng_req) ? t->engine
                        : (((id == P_E7 && t->eng_req == ENGI_WHEEL) || (id == P_E5 && t->eng_req == ENGI_FRODHES))
                           ? t->eng_req : t->engine);
        const param_desc_t *pd = id >= P_E0 ? &ENGINES[pd_eng % NENGINES]->edit[id - P_E0] : &TP[id];
#else
        const param_desc_t *pd = id >= P_E0 ? &ENGINES[t->engine]->edit[id - P_E0] : &TP[id];
#endif
#if !defined(__PI32V2__)
        ul_pf_set(t, id, mw->keep_f[j] + off_f[j], pd->min, pd->max);
        (void)off;
#else
        t->p[id] = (int16_t)clamp(mw->keep[j] + off[j], pd->min, pd->max);
#endif
    }
    return 1;
}

/* after the part's block (when mw->on): the stored values back */
static __attribute__((noinline)) void mod_end(track_t *t)
{
    uint32_t j;
    modw_t *mw = &MOD(t);
#if !defined(__PI32V2__)
    uint32_t ti = (uint32_t)(t - trk);
#endif
    for (j = 0; j < mw->nk; j++) {
        uint32_t id = mw->kid[j];
        t->p[id] = mw->keep[j];
#if !defined(__PI32V2__)
        if (ti < NTRK && id < P_COUNT) {
            ul_pf_snap[ti][id] = mw->keep[j];
            ul_pf[ti][id] = mw->keep_f[j];
        }
#endif
    }
    mw->on = 0;
#if FELUCCA_UNLEASHED
    mw->mw_pit = 0;
    mw->mw_fine = 0;
#endif
}

/* a voice's modulation (voice.c track_render, when mw->on), onto its vmod_t m as track_render made it:
 * pitch (the increment again, with the fine factor fine as there), cutoff and shape (clamped to what the
 * fixed routings can reach), the amplitude (and v->env_out, the next block's start). env: its envelope */
static __attribute__((noinline)) void mod_voice(track_t *t, voice_t *v, vmod_t *m, int32_t fine)
{
    const modw_t *mw = &MOD(t);
    int32_t pit = mw->on ? mw->pit : 0, cut = mw->on ? mw->cut : 0, shp = mw->on ? mw->shp : 0, gain = mw->on ? mw->gain : 32767, env = m->envq15;
#if FELUCCA_UNLEASHED
    int32_t mw_f = mw->on ? mw->mw_fine : 0;
#endif
    uint32_t k;
#if FELUCCA_UNLEASHED
    if (mw->on)
        pit += mw->mw_pit;
#endif
    if (v == &t->v[t->m_vi])
        t->m_env = env;                                 /* ENV of the latest note, for per-block destinations */
    for (k = 0; mw->on && k < mw->nv; k++) {
        uint32_t s = mw->vsrc[k];
        int32_t x = s == MS_ENV ? env : s == MS_VEL ? v->mvel * 258 : s == MS_KEY ? mod_key(v->note)
#if FELUCCA_UNLEASHED
                  : s == MS_CYC ? duell_cycle_value(t, v)
                  : s == MS_ENV2 ? (sk_v_env2[(uint32_t)(t - trk) % NTRK][(uint32_t)(v - t->v)] >> 9)
#endif
                  : v->mrnd;
        mod_voice_add(s, mw->vdst[k], x, mw->vamt[k], &pit, &cut, &shp, &gain);
    }
#if FELUCCA_UNLEASHED
    int32_t ts_g0 = gain;
    ts_cord_voice(t, v, &pit, &cut, &shp, &gain);
    ul_smat_voice(t, v, &pit, &cut, &shp, &gain, env);
#endif
#if FELUCCA_UNLEASHED
    if (pit || mw_f) {
        int32_t tot_fine = fine + mw_f;
        m->pitch16 = clamp(m->pitch16 + pit, 0, 2047);
        m->inc = pitch_inc(m->pitch16);
        m->fine = tot_fine;
        if (tot_fine)
            m->inc += (uint32_t)((int32_t)(m->inc >> 12) * tot_fine);
    }
#else
    if (pit) {
        m->pitch16 = clamp(m->pitch16 + pit, 0, 2047);
        m->inc = pitch_inc(m->pitch16);
        if (fine)
            m->inc += (uint32_t)((int32_t)(m->inc >> 12) * fine);
    }
#endif
    m->cutoff = clamp(m->cutoff + cut, -150 * 256, 150 * 256);
    m->shape = clamp(m->shape + shp, -62 * 256, 190 * 256);
#if FELUCCA_UNLEASHED
    if ((mw->on && mw->amp) || gain != ts_g0) {
#else
    if (mw->amp) {
#endif
        m->amp1 = mulq15(m->amp1, gain);
        v->env_out = m->amp1;
    }
}

/* 1.5.6 (#213): a slot on destination d (VEL, TIME) is active (not inlined: its loop stays off the ISRs' own) */
static __attribute__((noinline)) int mod_has(const track_t *t, uint32_t d)
{
    const int16_t *p = t->p;
    uint32_t k;
    for (k = 0; k < ms_n(p); k++)
        if (ms_dst(p, k) == (int32_t)d && ms_amt(p, k) && ms_src(p, k) > 0 && ms_src(p, k) < MS_N)
            return 1;
    return 0;
}

/* 1.5.6 (#213): the slots on destination d (VEL, TIME) at a note of velocity vel, RAND rnd: VEL its offset (AMT 64 at
 * a full source = 127), TIME its share of the longest delay (Q15, 0..; bipolar sources as 0..1, AMT < 0 inverted, as
 * AMP). The per-track sources as now (the LFO with its FADE and DEPTH), ENV the latest note's. Not inlined: once a
 * note-on / step, and only with such a slot */
static __attribute__((noinline)) int32_t mod_at_note(const track_t *t, uint32_t d, uint32_t note, uint32_t vel,
                                                     int32_t rnd)
{
    const int16_t *p = t->p;
    int32_t sum = 0, lfo = mulq15(t->lfo_val, t->lfo_fade), g = mod_depth(t, lfo);
    uint32_t k;
    if (g < 32767)
        lfo = mulq15(lfo, g);
    for (k = 0; k < ms_n(p); k++) {
        uint32_t s = ms_src(p, k);
        int32_t a = ms_amt(p, k), x;
        if (ms_dst(p, k) != (int32_t)d || !a || !s || s >= MS_N)
            continue;
        x = s == MS_VEL ? (int32_t)vel * 258 : s == MS_KEY ? mod_key(note) : s == MS_RAND ? rnd : mod_tsrc(t, s, lfo);
        if (d == MD_VEL) {
            sum += (((x * a) >> 6) * 127) >> 15;
        } else {
            int32_t u = MS_BIPOLAR(s) && !MS_IS_UNI_LFO(t, s) ? (x + 32768) >> 1 : x;
            u = clamp(u, 0, 32767);
            sum += a > 0 ? (u * a) >> 6 : ((32767 - u) * -a) >> 6;
        }
    }
    return sum;
}

/* a note-on of track t (voice.c trk_note_on): the per-voice sources of the latest note; the velocity it plays at
 * (1.5.6: the matrix's VEL, when a slot has it) */
static uint32_t mod_note(track_t *t, uint32_t note, uint32_t vel)
{
    int16_t r = mod_rand();
    if (mod_has(t, MD_VEL))
        vel = (uint32_t)clamp((int32_t)vel + mod_at_note(t, MD_VEL, note, vel, r), 1, 127);
#if FELUCCA_UNLEASHED
    if (ul_smat_has[(uint32_t)(t - trk) % NTRK] & 8u)
        vel = (uint32_t)clamp((int32_t)vel + ul_smat_vel_off(t, note, vel, r), 1, 127);
#endif
    t->m_vel = (uint8_t)vel;
    t->m_key = (uint8_t)note;
    t->m_rnd = r;
    return vel;
}

/* 1.5.6 (#213): TIME on a step of velocity vel, its first note: how late it plays, in samples (0: on time). At most
 * 30 ms, and 7/16 of the step (period: the step's samples), as the longest NUDGE */
#define MOD_TIME_MAX ((uint32_t)FS * 30u / 1000u)
static __attribute__((noinline)) uint32_t mod_time(track_t *t, uint32_t note, uint32_t vel, uint32_t period)
{
    uint32_t mx = period * 7u / NUDGE_DIV, d;
    int32_t q;
    if (!mod_has(t, MD_TIME))
        return 0;
    q = clamp(mod_at_note(t, MD_TIME, note, vel, mod_rand()), 0, 32767);
    d = ((uint32_t)q * MOD_TIME_MAX) >> 15;
    return d < mx ? d : mx;
}

/* a MIDI controller for track t (seq.c events_block): CC1 / CC11 / channel aftertouch; CC121 resets them */
static __attribute__((noinline)) void mod_midi(track_t *t, uint32_t st, uint32_t d1, uint32_t d2)
{
    if (st == 0xD0u) {
        t->at = (uint8_t)d1;
    } else if (st == 0xB0u) {
        if (d1 == 1u)
            t->mw = (uint8_t)d2;
        else if (d1 == 11u)
            t->ex_off = (uint8_t)(127u - d2);
#if FELUCCA_UNLEASHED
        else if (d1 == 66u)
            ul_l4_sost_cc((uint32_t)(t - trk), d2);
#endif
        else if (d1 == 121u) {
            t->mw = t->at = t->ex_off = 0;
#if FELUCCA_UNLEASHED
            ul_l4_sost_cc((uint32_t)(t - trk), 0u);
#endif
        }
    }
}

/* the name of destination value v for track t (UI, <= 5 characters): E1..E8 by the engine's labels (of the
 * engine the UI shows), "E5" for a parameter the engine does not use */
static const char *mod_dst_name(const track_t *t, int32_t v)
{
    v = clamp(v, 0, MD_N - 1);
    if (MD_ENGINE(v)) {
        const char *l = track_desc(t, P_E0 + (uint32_t)(v - MD_E1))->label;
        if (l && l[0] && l[0] != '-')
            return l;
    }
    return N_MDST[v];
}
