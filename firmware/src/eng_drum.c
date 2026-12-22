/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* DRUM: a drum kit of 8 lanes (drum_voice.c, Felucca's own): KICK, SNARE, CLAP, HAT CL, HAT OP, TOM, RIM,
 * BELL. Before 1.0 it was PHYS's MODEL DRUM; projects and user presets saved then load as this engine
 * (drum_from_phys in core.h).
 *
 * Keys and notes: the keys play the General MIDI drum map with the kick on the first C (C KICK, C# RIM,
 * D SNARE, D# CLAP, F# HAT CL, A# HAT OP, F G A B C D TOMS, C# CYM, G# BELL; OCT -/+ move it), and a note
 * plays its GM drum (35..81: kicks, snares, toms, hats, cymbals, bells, congas, claves; other notes as
 * their octave of 36..47), so GM patterns and MIDI parts play as they did on SAMPLE PERC (retired: its sounds
 * load as this engine, core.h drum_from_perc).
 *
 * Parameters: KIT the kit: STD (Felucca's own: TOM RIM BELL on lanes 6..8, other GM notes their congas, claves,
 * cymbals) or a model kit (80 10 66 55 77, 1.5.6 DEEP TIGHT PERC: every lane that kit's own piece, drum_voice.c DV_KIT; KICK does not
 * apply). Its stored values 1..3 were HAND CYM H+CYM (STD with CONGA CLAVE / CYM on lanes 6..8) until 1.0.4: they
 * play 66 10 77 now (DK_PLAYS), and whatever stores them lands there (params.c enum_orig, param_fit: the knob
 * steps over them, the editor's SET, projects, user presets, motion). KICK the kick (PUNCH, ROUND). TUNE (64: as
 * designed, +-12 semitones), TONE, DECY and SNAP (each lane's extra: the kick's drive, the snare's snappiness,
 * the clap's spread, the hats' noise, the toms' bend, the rim's drive, the bell's strike) move every lane from its designed value. ACC
 * is the accent at full velocity (velocity scales it), DRV a soft clip on every hit (x1..x4, level kept).
 * Each lane has its LEVEL (P_LN0..P_LN7, EDIT > LANES / LANES 2, #97: square law, 100 % the kit as designed, the
 * default, so every older sound plays as it did), on the voice amplitude after the knee (a quieter lane is cleaner).
 * A hit keeps the drum and the variant it was struck with; the knobs move it while it rings.
 *
 * Polyphony: a lane per drum and part, mono: a hit reuses its lane's voice even at another pitch, the 8 lanes ring
 * together. A sounding voice plays one lane (s[0]); the lane remembers its voice (owner), and a voice
 * whose lane was struck again by another voice, or has rung out (-84 dB), ends itself (drum_amp). The
 * voices come from the shared budget (voice.c), up to 8 per part. A closed hat chokes the open one.
 *
 * What applies (engine_t.oneshot): the hit is the envelope. VOICE (always POLY), GLIDE, the ADSR, ENV DEST,
 * LFO DEST PIT / FLT / SHP, the global TUNE and the matrix's PITCH CUT SHP do nothing; LEVEL, PAN, the
 * sends, DIST, the SLICER, LFO DEST AMP, velocity, the matrix's AMP and its E1..E8 (the knobs, per
 * block) do. A released key does not end a hit.
 *
 * State: 8 lanes per part in the part's engine memory (engines.c eng_mem; drum_kit_of: the parameters, coefficients, voice and metal
 * source of each lane). */
#include "drum_voice.c"
#if FELUCCA_UNLEASHED
#include "unleashed/drum_ul.c"
#endif

/* 1.5.6 (Discussion #216): DEEP TIGHT PERC (9..11), kits put together from the five's pieces (drum_voice.c DV_KIT),
 * appended. Firmware before 1.5.6 clamps 9..11 to 8 (77) when it loads them (param_fit) */
#if FELUCCA_UNLEASHED
enum {
    DK_STD, DK_HAND, DK_CYM, DK_HCYM, DK_80, DK_10, DK_66, DK_55, DK_77, DK_DEEP, DK_TIGHT, DK_PERC,
    DK_UL0,                                              /* 12..43: 32 Optimist synth kits */
    DK_KAWA = DK_UL0 + DUL_KAWA,                         /* 44: KAWA tracker kit */
    DK_PLAITS = DK_UL0 + DUL_PLAITS,                     /* 45: PLAITS drum kit */
    DK_X909 = DK_UL0 + DUL_X909,                         /* 46: X0X TR-909 */
    DK_X808 = DK_UL0 + DUL_X808,                         /* 47: X0X TR-808 */
    DK_XSTYLE0 = DK_UL0 + DUL_XSTYLE0,                   /* 48..55: 8 X0X style kits */
    DK_AFROPERU = DK_UL0 + DUL_AFROPERU,                 /* 56: AFRO-PERU physical acoustic kit */
    DK_USR = DK_UL0 + DUL_NKITS,                         /* 57: KIT USR (configurable per-lane role) */
    DK_COUNT = DK_USR + 1,                               /* 58 kits total */
};
static const uint8_t DK_PLAYS[DK_COUNT] = {
    DK_STD, DK_66, DK_10, DK_77, DK_80, DK_10, DK_66, DK_55, DK_77, DK_DEEP, DK_TIGHT, DK_PERC,
    12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27,
    28, 29, 30, 31, 32, 33, 34, 35, 36, 37, 38, 39, 40, 41, 42, 43,
    44, 45, 46, 47, 48, 49, 50, 51, 52, 53, 54, 55, 56, 57,
};
#else
enum { DK_STD, DK_HAND, DK_CYM, DK_HCYM, DK_80, DK_10, DK_66, DK_55, DK_77, DK_DEEP, DK_TIGHT, DK_PERC, DK_COUNT };   /* (stored values) */
/* the kit a stored KIT value plays: HAND CYM H+CYM (retired after 1.0.4) -> 66 (a conga on TOM), 10 (a cymbal on
 * BELL), 77 (claves on RIM, a cymbal on BELL) */
static const uint8_t DK_PLAYS[DK_COUNT] = {DK_STD, DK_66, DK_10, DK_77, DK_80, DK_10, DK_66, DK_55, DK_77, DK_DEEP,
                                           DK_TIGHT, DK_PERC};
#endif
static uint32_t drum_kit_plays(int32_t v) { return DK_PLAYS[clamp(v, 0, DK_COUNT - 1)]; }
/* the model kits' pieces where a lane plays another than its own (the lane's name): 1 TOM -> CONGA, 2 RIM -> CLAVE,
 * 4 BELL -> CYM */
static const uint8_t DK_SWAP[DV_NKIT] = {0, 4, 1, 0, 2 | 4, 4, 0, 1 | 2};
static const uint8_t DV_TYPE_LANE[DVT_COUNT] = {
    DV_KICK, DV_KICK, DV_SNARE, DV_CLAP, DV_HATC, DV_HATO, DV_TOM, DV_TOM, DV_RIM, DV_RIM, DV_BELL, DV_BELL,
};

typedef struct {
    dv_param_t key;              /* the parameters the coefficients were set up with */
    dv_coef_t c;
    dv_voice_t v;
    dv_metal_t mb;
    uint8_t owner;               /* the voice playing the lane: index + 1, 0 = none */
    uint8_t role;                /* the drum struck (DVT_*) */
    int8_t st;                   /* its semitones from the designed pitch (the GM map) */
    uint8_t pad;
} drum_lane_t;

typedef struct {
    drum_lane_t lane[DV_NLANE];
#if FELUCCA_UNLEASHED
    drum_ul_lane_t ul[DV_NLANE];
#endif
} drum_part_t;

ENG_MEM_FITS("DRUM", sizeof(drum_part_t));
/* 1.4.1: each part's lanes muted (bit l: lane l), the EDIT layer's black keys 1..8 (ui_layer.c EQA_DRUM): a channel
 * mute. The lane plays on as always (hits, keys, MIDI: its voice, the CPU, the choke) and drum_render drops its output,
 * so unmuted it sounds as if it never was. Performance state: not saved, not recorded, no undo; a sound load into the
 * track (ui.c load_begin) and a project load (project_restore_runtime) clear it, power-off too */
static uint8_t drum_mute[NPART];

/* 1..3 named as the kit they play: aliases, never shown or offered (EDITOR_PROTOCOL.md: retired values) */
static const char *const N_DRUM_KIT[] = {
    "STD", "66", "10", "77", "80", "10", "66", "55", "77", "DEEP", "TIGHT", "PERC",
#if FELUCCA_UNLEASHED
    DS_KIT_NAME_LIST,
    "KAWA", "PLAITS", "X909", "X808",
    "X9 TECH", "X9 HOUS", "X9 UKG", "X9 ACID",
    "X8 TRAP", "X8 BOOM", "X8 ELEC", "X8 MIAM", "AFROPR", "USR",
#endif
};
_Static_assert(NELEM(N_DRUM_KIT) == DK_COUNT, "N_DRUM_KIT matches DK_COUNT");
static const char *const N_DRUM_KICK[] = {"PUNCH", "ROUND"};

/* General MIDI notes 35..81 -> the drum (DVT_*; DVT_PUNCH: the kick KICK picks) and semitones from its
 * designed pitch */
static const int8_t DRUM_GM[47][2] = {
    {DVT_PUNCH, -2}, {DVT_PUNCH, 0}, {DVT_RIM, 0}, {DVT_SNARE, 0}, {DVT_CLAP, 0}, {DVT_SNARE, 2},     /* 35 */
    {DVT_TOM, -7}, {DVT_HATC, 0}, {DVT_TOM, -4}, {DVT_HATC, -2}, {DVT_TOM, 0}, {DVT_HATO, 0},         /* 41 */
    {DVT_TOM, 3}, {DVT_TOM, 5}, {DVT_CYM, 0}, {DVT_TOM, 8}, {DVT_CYM, -3}, {DVT_CYM, 2},              /* 47 */
    {DVT_BELL, 5}, {DVT_HATC, 5}, {DVT_CYM, 4}, {DVT_BELL, 0}, {DVT_CYM, 1}, {DVT_CLAVE, -12},        /* 53 */
    {DVT_CYM, -2}, {DVT_CONGA, 5}, {DVT_CONGA, 2}, {DVT_CONGA, 0}, {DVT_CONGA, 0}, {DVT_CONGA, -5},   /* 59 */
    {DVT_TOM, 10}, {DVT_TOM, 7}, {DVT_BELL, 7}, {DVT_BELL, 3}, {DVT_HATC, 3}, {DVT_HATC, 7},          /* 65 */
    {DVT_CLAVE, 7}, {DVT_CLAVE, 5}, {DVT_HATC, -4}, {DVT_HATC, -6}, {DVT_CLAVE, 0}, {DVT_CLAVE, -4},  /* 71 */
    {DVT_CLAVE, -7}, {DVT_CONGA, 7}, {DVT_CONGA, 3}, {DVT_BELL, 12}, {DVT_BELL, 12},                  /* 77 */
};
/* the drum of a note (DVT_*, or a model kit's lane: DV_KTYPE) and its semitones; KICK picks the kick; a model kit
 * plays its own piece on the note's lane */
static uint32_t drum_gm(const int16_t *p, uint32_t note, int32_t *st)
{
    uint32_t n = note >= 35u && note <= 81u ? note : 36u + (note + 120u - 36u) % 12u, t = (uint32_t)DRUM_GM[n - 35u][0];
    uint32_t kit = drum_kit_plays(p[P_E0]);           /* STD, the model kits */
    *st = DRUM_GM[n - 35u][1];
#if FELUCCA_UNLEASHED
    if (kit == DK_USR) {
        uint8_t r = ul_ext.sk_usr_kit[DV_TYPE_LANE[t]];
        return (r > 0u && r <= DVT_COUNT) ? (uint32_t)(r - 1u) : t;
    }
    if (kit >= DK_80 && kit < DK_UL0)
        return DV_KTYPE(kit - DK_80 + 1u, DV_TYPE_LANE[t]);
#else
    if (kit >= DK_80)
        return DV_KTYPE(kit - DK_80 + 1u, DV_TYPE_LANE[t]);
#endif
    return t == DVT_PUNCH && p[P_E6] > 0 ? DVT_ROUND : t;
}

/* ----------------------------------------------------- the grid's lanes --- */
/* A step's lane hits (step_t.hit / acc, the DRUM grid: SEQ > STEP on a DRUM track) play these GM notes, on any
 * engine: DRUM strikes its lanes, a synth plays the pitches. Each is the designed pitch of
 * its lane (st 0 in DRUM_GM) */
static const uint8_t DRUM_LANE_NOTE[NLANE] = {36, 38, 39, 42, 46, 45, 37, 56};

/* the lane a note strikes (KIT-proof: a kit plays its own piece inside the lane) */
static uint32_t drum_lane(uint32_t note)
{
    uint32_t n = note >= 35u && note <= 81u ? note : 36u + (note + 120u - 36u) % 12u;
    return DV_TYPE_LANE[DRUM_GM[n - 35u][0]];
}

/* KIT's swaps of lanes 6..8 (1 TOM -> CONGA, 2 RIM -> CLAVE, 4 BELL -> CYM) */
static uint32_t drum_swaps(const track_t *t)
{
    uint32_t kit;
#if FELUCCA_UNLEASHED
    if (t->engine == ENGI_DRUMX || t->engine == ENGI_HEX)
        return 0u;
#endif
    kit = drum_kit_plays(t->p[P_E0]);
#if FELUCCA_UNLEASHED
    return kit >= DK_80 && kit < DK_UL0 ? DK_SWAP[kit - DK_80] : 0u;
#else
    return kit >= DK_80 ? DK_SWAP[kit - DK_80] : 0u;
#endif
}

/* the lane's name as the track's KIT plays it (5 characters at most) */
static const char *drum_lane_name(const track_t *t, uint32_t l)
{
    static const char *const N[NLANE] = {"KICK", "SNARE", "CLAP", "HATCL", "HATOP", "TOM", "RIM", "BELL"};
#if FELUCCA_UNLEASHED
    static const char *const AFRO[NLANE] = {"CAJON", "BORDO", "QUIJG", "QUIJR", "CAJIT", "CHECO", "CAMPA", "ZAPAT"};
    if (t->engine == ENGI_DRUM && drum_kit_plays(t->p[P_E0]) == DK_AFROPERU)
        return AFRO[l & (NLANE - 1u)];
#endif
    uint32_t kit = drum_swaps(t);
    l &= NLANE - 1u;
    if (l == DV_TOM && (kit & 1u))
        return "CONGA";
    if (l == DV_RIM && (kit & 2u))
        return "CLAVE";
    return (kit & 4u) && l == DV_BELL ? "CYM" : N[l];
}
/* .. in two letters, the drum machine way (the grid's lane column) */
static const char *drum_lane_abbr(const track_t *t, uint32_t l)
{
    static const char *const N[NLANE] = {"BD", "SD", "CP", "CH", "OH", "TM", "RS", "CB"};
#if FELUCCA_UNLEASHED
    static const char *const AFRO[NLANE] = {"CJ", "BR", "QG", "QR", "CT", "CH", "CM", "ZP"};
    if (t->engine == ENGI_DRUM && drum_kit_plays(t->p[P_E0]) == DK_AFROPERU)
        return AFRO[l & (NLANE - 1u)];
#endif
    uint32_t kit = drum_swaps(t);
    l &= NLANE - 1u;
    if (l == DV_TOM && (kit & 1u))
        return "CG";
    if (l == DV_RIM && (kit & 2u))
        return "CL";
    return (kit & 4u) && l == DV_BELL ? "CY" : N[l];
}

/* the lanes step s strikes: its hits, and its notes on their lanes (a NOTE step only) */
static uint32_t step_lanes(const step_t *s)
{
    uint32_t m = 0, i;
    if (s->time != ST_NOTE)
        return 0;
    for (i = 0; i < s->n && i < 4u; i++)
        m |= 1u << drum_lane(s->note[i]);
    return m | s->hit;
}

/* .. and which of them are accented */
static uint32_t step_accents(const step_t *s) { return s->flags & SF_ACCENT ? step_lanes(s) : s->acc & step_lanes(s); }

/* a step's notes that are a lane's note become that lane's hits (the same note, the same velocity: nothing
 * sounds different). Other notes (a low tom 41, a crash 49) stay notes, shown on their lane. A step accent
 * of a step left with hits only becomes the hits' accents. Pattern loads into a DRUM track, projects of
 * before the grid, the grid's edits */
static void step_to_grid(step_t *s)
{
    uint32_t i, k = 0;
    if (s->time != ST_NOTE)
        return;
    for (i = 0; i < s->n && i < 4u; i++) {
        uint32_t l = drum_lane(s->note[i]);
        if (s->note[i] == DRUM_LANE_NOTE[l])
            s->hit |= (uint8_t)(1u << l);
        else
            s->note[k++] = s->note[i];
    }
    for (i = k; i < 4u; i++)
        s->note[i] = 0;
    s->n = (uint8_t)k;
    if (!k && (s->flags & SF_ACCENT)) {
        s->acc |= s->hit;
        s->flags &= (uint8_t)~SF_ACCENT;
    }
}

static drum_lane_t *drum_kit_of(const track_t *t)
{
    return t >= &trk[0] && t < &trk[NPART] ? (drum_lane_t *)ENG_MEM(t - trk) : 0;
}

/* the lane voice v plays, 0 when it plays none (any more) */
static drum_lane_t *drum_lane_of(track_t *t, const voice_t *v)
{
    drum_lane_t *K = drum_kit_of(t), *L;
    uint32_t i = (uint32_t)(v - t->v);
    if (!K || i >= NVOICE)
        return 0;
    L = &K[(uint32_t)v->s[0] & (DV_NLANE - 1u)];
    return L->owner == i + 1u ? L : 0;
}

/* Different GM pitches on a lane still share its one sounding voice. */
static voice_t *drum_reuse(track_t *t, uint32_t note)
{
    drum_lane_t *K = drum_kit_of(t);
    uint32_t lane = drum_lane(note), owner = K ? K[lane].owner : 0;
    voice_t *v;
    if (!owner || owner > NVOICE)
        return 0;
    v = &t->v[owner - 1u];
    return v->active && (uint32_t)v->s[0] == lane ? v : 0;
}

#if FELUCCA_UNLEASHED
static drum_ul_lane_t *drum_ul_of(const track_t *t)
{
    return t >= &trk[0] && t < &trk[NPART] ? ((drum_part_t *)ENG_MEM(t - trk))->ul : 0;
}
#endif

static void drum_note_on(track_t *t, voice_t *v)
{
    drum_lane_t *K = drum_kit_of(t), *L;
    uint32_t i = (uint32_t)(v - t->v), role, lane;
    int32_t st;
#if FELUCCA_UNLEASHED
    drum_ul_lane_t *U = drum_ul_of(t);
    uint32_t kit = drum_kit_plays(t->p[P_E0]);
#endif
    if (!K || i >= NVOICE)
        return;
    lane = drum_lane(v->note);
#if FELUCCA_UNLEASHED
    if (lane == DV_KICK)
        ul_duck_hit();
#endif
    L = &K[(uint32_t)v->s[0] & (DV_NLANE - 1u)];
    if (L->owner == i + 1u)                              /* this voice played another lane: it stops there */
        L->owner = 0;
    L = &K[lane];
#if FELUCCA_UNLEASHED
    if (kit >= DK_UL0 && kit < DK_USR && U) {
        uint32_t gmn = v->note >= 35u && v->note <= 81u ? v->note : 36u + (v->note + 120u - 36u) % 12u;
        uint32_t acc_v = (uint32_t)clamp((int32_t)v->vel + (((int32_t)t->p[P_E5] - 100) * (int32_t)v->vel) / 128, 1, 127);
        uint32_t ti = (uint32_t)(t - trk) % NPART;
        if (U[lane].alive) sk_dv_dc[ti][lane] = sk_dv_last[ti][lane];
        sk_dv_ramp[ti][lane] = 4u;
        L->owner = (uint8_t)(i + 1u);
        L->v.live = L->v.trig = 0;
        v->s[0] = (int32_t)lane;
        v->env_out = v->vel * 258;
        v->env = 1 << 24;
        drum_ul_note_on(&U[lane], kit - DK_UL0, lane, gmn, acc_v, t->p,
                        ul_ext.sk[ti].dlane_tune[lane], ul_ext.sk[ti].dlane_decay[lane]);
        uint8_t cg = ul_ext.sk[ti].dlane_choke[lane];
        if (cg > 0u) {
            for (uint32_t ol = 0u; ol < DV_NLANE; ol++) {
                if (ol == lane) continue;
                if (ul_ext.sk[ti].dlane_choke[ol] == cg) {
                    drum_ul_choke(&U[ol]);
                    if (K[ol].v.live) dv_choke(&K[ol].v);
                }
            }
        } else if (lane == DV_HATC && kit != DK_AFROPERU) {
            drum_ul_choke(&U[DV_HATO]);
            if (K[DV_HATO].v.live)
                dv_choke(&K[DV_HATO].v);
        }
        return;
    }
    if (U)
        U[lane].mode = 0;
#endif
    role = drum_gm(t->p, v->note, &st);
    if (L->role != role || L->v.type != dv_run_type(role)) {   /* another drum on this lane: from rest */
        dv_init(&L->v, role);
        L->key.type = 0xFF;
        L->role = (uint8_t)role;
    }
    L->st = (int8_t)st;
    L->owner = (uint8_t)(i + 1u);                        /* (its last voice, if another, ends: drum_amp) */
    v->s[0] = (int32_t)lane;
    v->env_out = v->vel * 258;                           /* the hit starts at its level (no ramp from 0) */
    v->env = 1 << 24;                                    /* the ADSR held at full from here, not from drum_amp:
                                                          * a key-off before the first block (zero-length MIDI
                                                          * notes) would end a fresh voice at env 0 in env_tick */
#if FELUCCA_UNLEASHED
    if (L->v.live) {
        uint32_t ti = (uint32_t)(t - trk) % NPART;
        sk_dv_dc[ti][lane] = sk_dv_last[ti][lane];
    }
    {
        uint32_t ti = (uint32_t)(t - trk) % NPART;
        sk_dv_ramp[ti][lane] = 4u;
    }
#endif
    dv_trigger(&L->v);
    {
        uint32_t ti_c = (uint32_t)(t - trk) % NPART;
        uint8_t cg = ul_ext.sk[ti_c].dlane_choke[lane];
        if (cg > 0u) {
            for (uint32_t ol = 0u; ol < DV_NLANE; ol++) {
                if (ol == lane) continue;
                if (ul_ext.sk[ti_c].dlane_choke[ol] == cg && K[ol].v.live)
                    dv_choke(&K[ol].v);
            }
        } else if (lane == DV_HATC && K[DV_HATO].v.live) { /* a closed hat chokes the open one */
            dv_choke(&K[DV_HATO].v);
        }
    }
}

/* the voice's amplitude: the hit, not the ADSR (which still runs, held at full so a release never ends
 * it). A voice that plays no lane any more, or whose drum has rung out, ends here */
static int32_t drum_amp(track_t *t, voice_t *v, int32_t adsr)
{
    const drum_lane_t *L = drum_lane_of(t, v);
#if FELUCCA_UNLEASHED
    const drum_ul_lane_t *U = drum_ul_of(t);
    const drum_ul_lane_t *u = U ? &U[(uint32_t)v->s[0] & (DV_NLANE - 1u)] : 0;
#endif
    (void)adsr;
    if (!v->active)                                      /* (taken for another part: env_tick ended it) */
        return 0;
#if FELUCCA_UNLEASHED
    if (L && u && u->mode) {
        if (!u->alive) {
            v->active = v->gate = 0;
            v->stage = 0;
            v->env = 0;
            return 0;
        }
        v->env = 1 << 24;
        return 32767;
    }
#endif
    if (!L || (!L->v.live && !L->v.trig)) {
        v->active = v->gate = 0;
        v->stage = 0;
        v->env = 0;
        return 0;
    }
    v->env = 1 << 24;
    return 32767;
}

static void drum_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    const int16_t *p = t->p;
    drum_lane_t *L = drum_lane_of(t, v);
#if FELUCCA_UNLEASHED
    drum_ul_lane_t *U = drum_ul_of(t);
    drum_ul_lane_t *u = U ? &U[(uint32_t)v->s[0] & (DV_NLANE - 1u)] : 0;
#endif
    dv_param_t k;
    int32_t y[CTL], mb[CTL], acc = clamp(p[P_E5] * v->vel * 4, 0, 65536), drv = p[P_E7], g = 0, mk = 0;   /* acc Q16 */
    int32_t lv = clamp(p[P_LN0 + ((uint32_t)v->s[0] & (DV_NLANE - 1u))], 0, 127);
    uint32_t i, r;
    vmod_t ml;                                           /* (only its amplitude ramp is read: voice_amp) */
    if (!L)
        return;
    if (lv < 127) {                                      /* the lane's LEVEL (square law) on the block's amplitude
                                                          * ramp, not per sample; 100 %: the ramp as it was */
        int32_t gl = lv * lv * 2 + (lv * lv >> 6);       /* Q15, 127: 32508 (not used), 64: 8256 */
        ml.amp0 = (m->amp0 >> 4) * gl >> 11;
        ml.amp1 = (m->amp1 >> 4) * gl >> 11;
        m = &ml;
    }
    if (n > CTL)
        n = CTL;
#if FELUCCA_UNLEASHED
    if (u && u->mode) {
        drum_ul_render(u, y, n);
    } else
#endif
    {
        r = L->role;
        dv_default(&k, r);                                   /* the knobs move every lane from its design (64) */
#if FELUCCA_UNLEASHED
        {
            uint32_t ln = (uint32_t)v->s[0] & (DV_NLANE - 1u);
            uint32_t ti = (uint32_t)(t - trk) % NPART;
            k.decay = (uint8_t)clamp(k.decay + p[P_E3] - 64 + ul_ext.sk[ti].dlane_decay[ln], 0, 127);
            k.tone = (uint8_t)clamp(k.tone + p[P_E2] - 64, 0, 127);
            k.extra = (uint8_t)clamp(k.extra + p[P_E4] - 64, 0, 127);
            k.accent = (uint8_t)clamp(acc >> 9, 0, 127);
            k.tune = (int16_t)(L->st * 16 + (p[P_E1] - 64) * 3 + ul_ext.sk[ti].dlane_tune[ln] * 16);
        }
#else
        k.decay = (uint8_t)clamp(k.decay + p[P_E3] - 64, 0, 127);
        k.tone = (uint8_t)clamp(k.tone + p[P_E2] - 64, 0, 127);
        k.extra = (uint8_t)clamp(k.extra + p[P_E4] - 64, 0, 127);
        k.accent = (uint8_t)clamp(acc >> 9, 0, 127);         /* (Q16 -> 0..127) */
        k.tune = (int16_t)(L->st * 16 + (p[P_E1] - 64) * 3);   /* +-12 semitones */
#endif
        if (((const uint32_t *)&k)[0] != ((const uint32_t *)&L->key)[0] ||
            ((const uint32_t *)&k)[1] != ((const uint32_t *)&L->key)[1]) {
            dv_setup(&L->c, &k);                             /* (a parameter moved) */
            L->key = k;
            if (dv_uses_metal(L->c.type))
                dv_metal_tune(&L->mb, &L->c);
        }
        if (dv_uses_metal(L->c.type) && (L->v.live || L->v.trig))
            dv_metal_run(&L->mb, mb, n);
        dv_run(&L->c, &L->v, mb, y, n);
    }
    if ((drum_mute[(uint32_t)(t - trk) % NPART] >> ((uint32_t)v->s[0] & (DV_NLANE - 1u))) & 1u)
        return;                                          /* (a muted lane rings on unheard) */
    if (drv > 0) {                                       /* DRV: x1..x4 into the soft clip, the level kept (Q12) */
        g = 4096 + drv * 3 * 4096 / 127;
        mk = (int32_t)((19661u << 15) / (uint32_t)softclip((19661 * g) >> 12));
    }
#if FELUCCA_UNLEASHED
    {
        uint32_t ln = (uint32_t)v->s[0] & (DV_NLANE - 1u);
        uint32_t ti = (uint32_t)(t - trk) % NPART;
        int32_t lpan = ul_ext.sk[ti].dlane_pan[ln];
        int32_t dc = sk_dv_dc[ti][ln];
        uint8_t ramp = sk_dv_ramp[ti][ln];
        if (lpan) sk_dpan_on[ti] = 1u;
        for (i = 0; i < n; i++) {
            int32_t s = y[i];
            if (g) s = (softclip((s * g) >> 12) * mk) >> 15;
            if (ramp > 0u) {
                s = (s * (int32_t)(5u - ramp)) >> 2;
                ramp--;
            }
            if (dc) {
                s += dc;
                dc -= dc >> 5;
            }
            int32_t vo = voice_amp(soft_knee(s + (s >> 2), 24000), m, i) << 1;
            out[i] += vo;
            if (lpan) sk_dpan_side[ti][i] += (vo * lpan) / 64;
            sk_dv_last[ti][ln] = s;
        }
        sk_dv_ramp[ti][ln] = ramp;
        sk_dv_dc[ti][ln] = (dc > 8 || dc < -8) ? dc : 0;
    }
#else
    for (i = 0; i < n; i++) {                            /* x1.25 and the knee below, in 32 bits */
        int32_t s = y[i];
        if (g)
            s = (softclip((s * g) >> 12) * mk) >> 15;
        out[i] += voice_amp(soft_knee(s + (s >> 2), 24000), m, i) << 1;
    }
#endif
}

/* the GM drum map, the first C (key 7) is the kick (C2, 36) */
static int32_t drum_keys(const track_t *t, uint32_t k)
{
    (void)t;
    return clamp(29 + 12 * song.octave + (int32_t)k, 0, 127);
}

/* {KIT, TUNE, TONE, DECY, SNAP, ACC, KICK, DRV}; every kit suggests the BEAT pattern (GM notes) */
static const preset_t DRUM_PRESETS[] = {
    {"DRUM KIT", DRUM_KIT_E, {0, 100, 127, 100}, 0, 0, FX(0, 0, 0, 20), PAT(12)},   /* (core.h: SAMPLE PERC's too) */
    /* 1.5.6 (Discussion #216): the new kits, appended */
    {"DEEP KIT", {DK_DEEP, 64, 64, 64, 64, 100, 0, 0}, {0, 100, 127, 100}, 0, 0, FX(0, 0, 0, 28), PAT(12)},
    {"TIGHT KIT", {DK_TIGHT, 64, 64, 56, 64, 100, 0, 16}, {0, 100, 127, 100}, 0, 0, FX(0, 0, 0, 8), PAT(12)},
    {"PERC KIT", {DK_PERC, 64, 64, 64, 64, 100, 0, 0}, {0, 100, 127, 100}, 0, 0, FX(0, 0, 0, 24), PAT(12)},
#if FELUCCA_UNLEASHED
    {"X0X 909", {DK_X909, 64, 64, 64, 64, 100, 0, 0}, {0, 100, 127, 100}, 0, 0, FX(0, 0, 0, 12), PAT(12)},
    {"X0X 808", {DK_X808, 64, 64, 64, 64, 100, 0, 0}, {0, 100, 127, 100}, 0, 0, FX(0, 0, 0, 14), PAT(12)},
    {"909 TECH", {DK_XSTYLE0 + 0, 64, 64, 64, 64, 108, 0, 12}, {0, 100, 127, 100}, 0, 0, FX(0, 0, 0, 10), PAT(12)},
    {"808 TRAP", {DK_XSTYLE0 + 4, 64, 64, 64, 64, 108, 0, 10}, {0, 100, 127, 100}, 0, 0, FX(0, 0, 0, 14), PAT(12)},
    {"808 BOOM", {DK_XSTYLE0 + 5, 64, 64, 64, 64, 110, 0, 16}, {0, 100, 127, 100}, 0, 0, FX(0, 0, 0, 18), PAT(12)},
    {"KAWA KIT", {DK_KAWA, 64, 64, 64, 64, 100, 0, 0}, {0, 100, 127, 100}, 0, 0, FX(0, 0, 0, 16), PAT(12)},
    {"PLAITS KIT", {DK_PLAITS, 64, 64, 64, 64, 100, 0, 0}, {0, 100, 127, 100}, 0, 0, FX(0, 0, 0, 16), PAT(12)},
    {"606 ACID", {DK_UL0 + 2, 64, 64, 64, 64, 104, 0, 10}, {0, 100, 127, 100}, 0, 0, FX(0, 0, 0, 12), PAT(12)},
    {"BOOMBAP", {DK_UL0 + 7, 64, 64, 64, 64, 104, 0, 12}, {0, 100, 127, 100}, 0, 0, FX(0, 0, 0, 18), PAT(12)},
    {"LO-FI KIT", {DK_UL0 + 8, 64, 58, 64, 64, 100, 0, 16}, {0, 100, 127, 100}, 0, 0, FX(0, 0, 0, 24), PAT(12)},
    {"HOUSE KIT", {DK_UL0 + 10, 64, 64, 64, 64, 104, 0, 8}, {0, 100, 127, 100}, 0, 0, FX(0, 0, 0, 14), PAT(12)},
    {"SYNTHWAVE", {DK_UL0 + 24, 64, 64, 64, 64, 100, 0, 6}, {0, 100, 127, 100}, 0, 0, FX(0, 0, 0, 32), PAT(12)},
    {"CHIPTUNE", {DK_UL0 + 25, 64, 64, 64, 64, 100, 0, 0}, {0, 100, 127, 100}, 0, 0, FX(0, 0, 0, 8), PAT(12)},
    {"JUNGLE KIT", {DK_UL0 + 17, 64, 64, 60, 68, 108, 0, 14}, {0, 100, 127, 100}, 0, 0, FX(0, 0, 0, 12), PAT(12)},
    {"FESTEJO PERUVIAN KIT", {DK_AFROPERU, 66, 74, 62, 78, 108, 0, 10}, {0, 100, 127, 100}, 0, 0, FX(0, 0, 0, 16), PAT(12)},
    {"LANDO CRIOLLO KIT",   {DK_AFROPERU, 58, 54, 72, 56, 100, 0, 6},  {0, 100, 127, 100}, 0, 0, FX(0, 0, 0, 22), PAT(12)},
    {"MARINERA AFRO KIT",   {DK_AFROPERU, 64, 68, 66, 72, 104, 0, 8},  {0, 100, 127, 100}, 0, 0, FX(0, 0, 0, 18), PAT(12)},
    {"ANALOG SUB KICK",     {DK_X808,     54, 78, 58, 62, 112, 1, 14}, {0, 100, 127, 100}, 0, 0, FX(4, 0, 0, 14), PAT(12)},
    {"ELECTRO CRISP KIT",   {DK_X909,     68, 56, 76, 70, 108, 1, 10}, {0, 100, 127, 100}, 0, 0, FX(6, 0, 8, 16), PAT(12)},
    {"GARAGE PUNCH KIT",    {DK_UL0 + 10, 66, 54, 70, 66, 108, 1, 12}, {0, 100, 127, 100}, 0, 0, FX(4, 0, 6, 16), PAT(12)},
    {"ARENA ROCK KIT",      {DK_STD,      60, 72, 74, 72, 114, 1, 20}, {0, 100, 127, 100}, 0, 0, FX(6, 0, 10, 34), PAT(12)},
    {"CLASSIC ROCK KIT",    {DK_STD,      64, 62, 68, 68, 110, 0, 12}, {0, 100, 127, 100}, 0, 0, FX(4, 0,  8, 26), PAT(12)},
    {"PUNK GARAGE KIT",     {DK_UL0 + 10, 70, 74, 54, 76, 116, 1, 26}, {0, 100, 127, 100}, 0, 0, FX(8, 0,  4, 14), PAT(12)},
    /* v5.33 Hip-Hop / Drill / Phonk Kits (+2) */
    {"UK DRILL KIT",        {DK_XSTYLE0 + 4, 60, 70, 62, 74, 114, 1, 20}, {0, 100, 127, 100}, 0, 0, FX(6, 0,  4, 12), PAT(12)},
    {"MEMPHIS PHONK KIT",   {DK_X808,        58, 56, 68, 72, 116, 1, 28}, {0, 100, 127, 100}, 0, 0, FX(14, 0, 8, 18), PAT(12)},
    /* v5.34 City Pop & Nu Metal Kits (+2 -> 31) */
    {"CITY POP 80S KIT",    {DK_STD,         66, 68, 60, 66, 112, 0, 16}, {0, 100, 127, 100}, 0, 0, FX(2, 0,  8, 38), PAT(12)},
    {"NU METAL PICCOLO KIT",{DK_UL0 + 10,    72, 78, 52, 76, 118, 1, 26}, {0, 100, 127, 100}, 0, 0, FX(10, 0, 6, 20), PAT(12)},
#endif
};

static const engine_t ENG_DRUM = {
    .name = "DRUM",
    .page_title = {"KIT", "HIT"},
    .edit = {
        {"KIT", F_ENUM, 0, DK_COUNT - 1, DK_STD, N_DRUM_KIT, 0},
        {"TUNE", F_PCT, 0, 127, 64, 0, 0},
        {"TONE", F_PCT, 0, 127, 64, 0, 0},
        {"DECY", F_PCT, 0, 127, 64, 0, 0},
        {"SNAP", F_PCT, 0, 127, 64, 0, 0},
        {"ACC", F_PCT, 0, 127, 100, 0, 0},
        {"KICK", F_ENUM, 0, 1, 0, N_DRUM_KICK, 0},
        {"DRV", F_PCT, 0, 127, 0, 0, 0},
    },
    .presets = DRUM_PRESETS,
    .npresets = NELEM(DRUM_PRESETS),
    .note_on = drum_note_on,
    .render = drum_render,
    .amp = drum_amp,
    .knob = {P_E1, P_E2, P_E3, P_E4},
    .poly = DV_NLANE,
    .oneshot = 1,
    .keys = drum_keys,
    .mem = sizeof(drum_part_t),
};
