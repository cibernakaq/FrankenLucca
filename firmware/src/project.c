/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* Projects: four slots. The slots live in .noinit RAM: they
 * survive resets and UBOOT entry. With FELUCCA_FLASH (default) every save
 * also goes to flash through storage.c, and an
 * empty RAM slot is filled from flash on load.
 *
 * Format 7 ("FUN7", written) stores P_COUNT (byte 66) and maps an older count as user presets do: FUN7 of
 * 89 parameters (before the chord keys P_CHRD / P_VOIC) loads its engine values at today's P_E0..P_E7,
 * the chord keys OFF / CLOSE, and its motion events' ids from its P_E0 on move up with them (proj_motion_ids).
 * 68 + 4 x (91 + 2 + 64 x 9) + chain + motion = 3040 of the 3372 bytes before the name: 332 spare, room for
 * 83 more track parameters (4 bytes each).
 * Format 6 ("FUN6") adds a 36-byte song chain before the checksum.
 * Format 5 ("FUN5", read only) = format 4 with the drum grid: a step is 10 bytes (step_t: its lane hits and
 * their accents after the 8 bytes it was), and each track has 40 reserved bytes (lane[8][5], written 0: room
 * for per-lane sounds of the DRUM engine). 4 ("FUN4": PROJ_NP_V4 parameters, the modulation matrix), 3
 * ("FUN3": PROJ_NP_V3, the SLICER), 2 ("FUN2") and 1 ("FUN1": PROJ_NP_V2) are read and converted, mapped by
 * count as user presets are (the first np - 8 are P_LEVEL.. in order, the last 8 P_E0..P_E7; the
 * parameters added since take their defaults: the SLICER OFF, every matrix slot OFF). Their steps get no
 * hits; on a DRUM track their notes that are a lane's note become its hits (proj_grid: the same notes and
 * velocities play, the grid shows them as its own).
 * Their engine bytes are kept: formats 1 and 2 had engines 0..7 (ANALOG .. WHEEL), and the engines
 * added since (SLICE 8, ..) were appended, no index moved.
 *
 * Track 4 was the GM drum part until 1.0 (no engine: its byte 0; its level and reverb send in the
 * globals G_DRLVL / G_DRREV, which are inert now). A project says which it has in `parts`: NPART
 * when written since, 0 before (a reserved byte, always written 0: the format and its size did not
 * change). proj_drums_to_part turns such a track 4 into a DRUM part with its default kit (the GM map, so
 * its drum steps still play drums; until 1.0.2 it was the SAMPLE engine's PERC set), keeping its steps, its
 * pattern and mix parameters (LEN DIV SWING GATE, PAN MUTE), its SLICER, and the drum level and reverb send
 * as LEVEL and REV.
 *
 * The byte `phys` (reserved, always 0, before 1.0) says what a PHYS track's MODEL means: 0 MODEL 2 was
 * DUST (dropped: it loads as MODAL bowed, eng_phys.c phys_legacy); 1 MODEL 4 was DRUM (the kit is the DRUM
 * engine since: such a track loads as DRUM, core.h drum_from_phys); 2 (PROJ_PHYS) as today. proj_phys.
 *
 * Format 8 ("FUN8", written since 1.0) = FUN7 with each track's FM6 patch (eng_fm6.c, the 128-byte packed
 * record, 4 x 128 bytes just before the name): a project is self-contained. On load an FM6 track's SLOT shows F n
 * when its patch is that factory one, else OWN (eng_fm6.c fm6_adopt; a stored 9..40, the B slots of the patch bank
 * before 1.0.3 or of 1.4.1's voice bank, is OWN too: the project has the patch).
 * It is 3584 bytes (FUN7: 3388); FUN7 is read (its tracks get the init patch). The retained cache (proj_slot,
 * .noinit) grew with it: after an update its slot 1 still starts with a FUN7 record, which is read; the other
 * slots fail their hash and come back from flash (persist_boot).
 *
 * Format 9 ("FUN9", written since 1.1) = FUN8 with 64 more bytes: the DRUM lane levels (P_LN0..P_LN7, #97) made
 * P_COUNT 99 (P_E0 91), and 68 + 4 x (99 + 2 + 576) + chain + motion = 3072 no longer fit before FUN8's patches
 * (3056). 3648 bytes, the patches at PROJ_FM6_OFF (3120): 48 spare, room for 12 more track parameters. FUN8 (3584,
 * its 91 parameters mapped by count: the lane levels 100 %) and FUN7 are read; the retained cache grew again (its
 * slot 1 still starts with the older record, read as above).
 *
 * Format 10 ("FUNA", written since 1.2; FUN10 in the docs) = FUN9 laid out the same way, 3840 bytes (a whole storage
 * object, storage.c ST_PAYLOAD_MAX), for four changes made together:
 *   - P_COUNT 104 (P_E0 96): LFO 2's SYNC TRIG POL, QUANTIZE and SPREAD (P_LSYNC .. P_SPRD) before the engine
 *     values. SPREAD (#148) came before FUN10's release, into the spare bytes below: a FUN10 of a 1.2 build before
 *     it holds 103 (byte 66) and loads by count (SPREAD 0, its engine values and their motion moved up by one);
 *   - 128 motion records (core.h MOTION_MAX, 64 before), 3 bytes each (place, id, the value as an int8_t: the values
 *     were always -64..127): the block is 4 + 384 = 388 bytes (FUN9's 260 held 64 of 4 bytes);
 *   - each step's NUDGE (core.h step_nudge, -8..+7) in bit 7 of its four note bytes (bit j in note j), bits every
 *     earlier format wrote 0: the step stays 9 bytes;
 *   - the song's sections (core.h chain_row_t): a slot per track (A..D or "-") and the repeats, 5 bytes a row: the
 *     chain is 4 + 16 x 5 = 84 bytes (FUN6..FUN9: 36, rows {slot, repeat}, chain_v9_t; they load as sections with the
 *     four tracks on the row's slot, song_chain.c chain_from_v9: the same song).
 * 68 + 4 x (104 + 2 + 576) + chain + motion = 3268; the patches at PROJ_FM6_OFF (3312): 44 spare, room for 11 more
 * track parameters. 1.5 took seven of them (no format change, FUN10 as it was): the INSERT (P_ITYPE .. P_IMIX, 96..100),
 * ANALOG's filter TYPE (P_FTYPE, 101) and ENV SYNC (P_ESYNC, 102), before the engine values (P_COUNT 111, P_E0 103; 16
 * spare, room for 4). A FUN10 of 1.2 .. 1.4 (104) loads by count: the INSERT OFF, TYPE LP, ENV SYNC OFF (as they
 * played), its engine values and their motion moved up by seven.
 * Firmware 1.2 .. 1.4 refuses a FUN10 of more parameters than its own (np > P_COUNT): a 1.5 project shows EMPTY there. FUN9 / FUN8 / FUN7 load as before (their 64 records of 4 bytes read by proj_motion_v9, every
 * step's nudge 0: the timing they always had; parameters mapped by count, the four new ones at their defaults:
 * SYNC OFF, TRIG NOTE, POL BI, QUANTIZE ON, SPREAD 0, which play as before 1.2), and so do FUN6..FUN1. Firmware before 1.2
 * refuses a FUN10 everywhere (its size and magic are no format it knows): a slot holding one shows EMPTY there (the
 * flash copy stays until that slot is saved over), a backup PUT of one is refused (rc 1), the retained RAM copy of
 * one fails its checks.
 *
 * Parameter locks (1.1, core.h MOTION_LOCK) are motion records with bit 7 of their id byte set (P_COUNT 99 < 128:
 * the bit is free): no byte moved for them, and every project before 1.1 has none. FUN9 holds them. A FUN8 / FUN7
 * record of a 1.1 development build may hold some: on load their ids move to today's positions as the others do,
 * the lock bit kept (proj_motion_ids). Firmware before 1.1 refuses a project that holds a lock (an id out of its
 * range), as with RATCH below; FUN9 it refuses anyway (a newer format).
 *
 * A step's RATCH (core.h SF_RATCH, the hits - 1, 0..3) is in bit 7 of its velocity byte (bit 0) and of its chance
 * byte (bit 1) of FUN7 / FUN8: bits every firmware before wrote 0, so every older project loads with its steps x1,
 * and no format or size changed. Firmware before RATCH refuses a project that holds a ratchet (those bytes out
 * of their range), as it would a newer format. FUN6..FUN1 have none (x1).
 *
 * DIGITAL (engine 1) was retired in 1.0 (fm4_convert.c): a track of it, in any format, loads as FM6 with the
 * patch converted from its values as the track's own (proj_fm4, on every import; the stored record keeps what it
 * holds until saved again). Its motion events on the EDIT or OP ENV values are dropped.
 *
 * SAMPLE's SET 4, PERC (the GM drum kit), was retired after 1.0.2: a SAMPLE track that selects it, in any
 * format, loads as the DRUM engine with its default kit (core.h drum_from_perc: the same GM key map, its steps
 * as they are, the rest of its sound kept; proj_perc, on every import as proj_fm4). Its motion events on the
 * EDIT values are dropped (SAMPLE's meanings, not DRUM's).
 *
 * Built on the Mac too (tests/project_test.c, -DPROJ_HOST): the part above the #ifndef
 * PROJ_HOST needs core.h, params.c (TP) and engines.c. */
#define PROJ_MAGIC_V11 0x46554E42u             /* "FUNB" (FUN11): expanded NSTEP/CHAIN_ROWS/MOTION_MAX, int16 params, ext */
#define PROJ_MAGIC 0x46554E41u                 /* "FUNA" (FUN10): 104 (1.5: 111) parameters, 128 motion records, nudges */
#define PROJ_MAGIC_V9 0x46554E39u              /* "FUN9": FUN8, 64 bytes longer (the DRUM lane levels, 99 parameters) */
#define PROJ_MAGIC_V8 0x46554E38u              /* "FUN8": FUN7 + the tracks' FM6 patches */
#define PROJ_MAGIC_V7 0x46554E37u              /* "FUN7": serialized (byte params, packed steps), chain, motion */
#define PROJ_MAGIC_V6 0x46554E36u              /* FUN6: 69 parameters, drum grid, chain */
#define PROJ_MAGIC_V5 0x46554E35u              /* "FUN5": the grid, without the chain; read only */
#define PROJ_MAGIC_V4 0x46554E34u              /* "FUN4": four tracks, PROJ_NP_V4 parameters, 8-byte steps; read only */
#define PROJ_MAGIC_V3 0x46554E33u              /* "FUN3": four tracks, PROJ_NP_V3 parameters; read only */
#define PROJ_MAGIC_V2 0x46554E32u              /* "FUN2": four tracks, PROJ_NP_V2 parameters; read only */
#define PROJ_MAGIC_V1 0x46554E31u              /* "FUN1": one instrument; loads into track 1 */
#define PROJ_NSTEP_V10 64u                     /* frozen step count of FUN1..FUN10 */
#define PROJ_MOTION_V10 388u                   /* frozen FUN10 motion block size */
#define PROJ_CHAIN_V10 84u                     /* frozen FUN10 chain block size */
#define PROJ_NP_V2 53u                         /* P_COUNT of formats 1 and 2 (P_E0 was 45) */
#define PROJ_NG_V2 27u                         /* G_COUNT of formats 1 and 2 */
#define PROJ_NP_V3 57u                         /* P_COUNT of format 3 (P_E0 was 49) */
#define PROJ_NP_V4 69u                         /* P_COUNT of format 4 (P_E0 61) */
#define PROJ_PHYS 2u                           /* project_t.phys: PHYS without DUST and DRUM (see the top) */
#define PROJ_NAME_LEN 12u                      /* the name: FUN7 bytes PROJ_NAME_OFF.. (the reserved tail's end) */
typedef struct {                               /* one track */
    int16_t p[P_COUNT];
    uint8_t engine, preset;
    step_t step[NSTEP];
} proj_trk_t;
typedef struct {
    uint32_t magic, size;
    int16_t g[G_COUNT];
    uint8_t sel;                               /* the selected track */
    uint8_t parts;                             /* NPART; 0: track 4 is the old GM drum part (see the top) */
    uint8_t phys;                              /* PROJ_PHYS: PHYS MODEL values as today; 1: MODEL 4 was DRUM;
                                                * 0 (a reserved byte before 1.0): MODEL 2 was DUST */
    uint8_t rsv;
    proj_trk_t t[NTRK];
    chain_config_t chain;
    motion_store_t motion;
    uint8_t fm6[NTRK][FM6_PACKED];             /* each track's FM6 patch, packed (eng_fm6.c) */
    uint8_t mch[NTRK];                         /* 1.5.5: MIDI IN TRACK's channels, as song.mch (PROJ_MIDI_OFF) */
    char name[PROJ_NAME_LEN];                  /* the project's name: upper-case ASCII 32..126, 0-padded; "" = none */
#if FELUCCA_UNLEASHED
    ul_proj_ext_t ext;
    sk_step_ext_t sk_step[NTRK][NSTEP];
    sk_song_snd_t sk_song_snd[CHAIN_ROWS][NTRK];
    uint8_t parts_off, parts_lyr, parts_slo, parts_shi, parts_ext_valid;
#endif
    uint32_t sum;
} project_t;
#if FELUCCA_UNLEASHED && !defined(PROJ_HOST)
static ts_cfg_t proj_tess_buf __attribute__((section(".pool")));
static int8_t   proj_tess_acc[NTRK][NSTEP] __attribute__((section(".pool")));
static uint8_t  proj_tess_has;
static ul_smod_slot_t proj_smat_buf[NTRK][UL_SMAT_SLOTS] __attribute__((section(".pool")));
static ul_opq_trk_t   proj_smat_opq[NTRK] __attribute__((section(".pool")));
static ul_mpe_cfg_t   proj_smat_mpe __attribute__((section(".pool")));
static uint8_t        proj_smat_has;
static ul_ar_trk_t    proj_ar_buf[NTRK] __attribute__((section(".pool")));
static uint8_t        proj_ar_has;
static ul_shaper_t    proj_l3_shp[NTRK][2] __attribute__((section(".pool")));
static ul_mseg_t      proj_l3_mseg[NTRK] __attribute__((section(".pool")));
static ul_mlane_cfg_t proj_l3_mlcfg[NTRK] __attribute__((section(".pool")));
static int8_t         proj_l3_mlval[NTRK][UL_MLANES][NSTEP] __attribute__((section(".pool")));
static ul_spice_t     proj_l3_spice[NTRK] __attribute__((section(".pool")));
static uint8_t        proj_l3_has;
static ul_dual_trk_t  proj_l4_buf[NTRK] __attribute__((section(".pool")));
static uint8_t        proj_l4_has;
static ul_xyz_trk_t   proj_l5_xyz[NTRK] __attribute__((section(".pool")));
static ul_voc_trk_t   proj_l5_voc[NTRK] __attribute__((section(".pool")));
static uint8_t        proj_l5_has;
static ul_ins2_cfg_t  proj_l6_ins3[NTRK] __attribute__((section(".pool")));
static uint8_t        proj_l6_has;
static ul_usr_proj_t  proj_l7_usr[UL_USR_SMP_SLOTS] __attribute__((section(".pool")));
static uint8_t        proj_l7_has;
static ul_arp_cfg_t   proj_l8_arp[NTRK] __attribute__((section(".pool")));
static uint8_t        proj_l8_has;
static ul_sing_cfg_t  proj_l9_sing[NTRK] __attribute__((section(".pool")));
static uint8_t        proj_l9_has;
static ul_h8_trk_t    proj_l9_h8[NTRK] __attribute__((section(".pool")));
static uint8_t        proj_l9_h8_has;
static ul_lv_cfg_t    proj_l45_lv[NTRK] __attribute__((section(".pool")));
static uint8_t        proj_l45_has;
/* v5.36 persistence buffers: FXRT, ELPR, SMX4, ARPS */
static ul_fx_route_t     proj_fxrt_buf __attribute__((section(".pool")));
static uint8_t           proj_fxrt_has;
static ul_env_pro_cfg_t  proj_elpr_env[UL_ELP_NTRK][2] __attribute__((section(".pool")));
static ul_lfo_pro_cfg_t  proj_elpr_lfo[UL_ELP_NTRK][2] __attribute__((section(".pool")));
static ul_envf_pro_cfg_t proj_elpr_ef[UL_ELP_NTRK] __attribute__((section(".pool")));
static uint8_t           proj_elpr_msync[UL_ELP_NTRK] __attribute__((section(".pool")));
static uint8_t           proj_elpr_has;
static uint8_t           proj_smx_via[NTRK][UL_SMAT_SLOTS] __attribute__((section(".pool")));
static uint8_t           proj_smx_klo[NTRK][UL_SMAT_SLOTS] __attribute__((section(".pool")));
static uint8_t           proj_smx_khi[NTRK][UL_SMAT_SLOTS] __attribute__((section(".pool")));
static uint8_t           proj_smx_slew[NTRK][UL_SMAT_SLOTS] __attribute__((section(".pool")));
static uint8_t           proj_smx_has;
static ul_arp_v536_cfg_t proj_arps_cfg[UL_ARP536_NTRK] __attribute__((section(".pool")));
static ul_arp_snap_t     proj_arps_snap[NTRK][UL_ARP_SNAP_N] __attribute__((section(".pool")));
static uint8_t           proj_arps_has;
#endif
/* Historical FUN5/6 types are frozen, independent of today's P_COUNT/step_t/NSTEP. */
typedef struct { uint8_t note[4], n, time, flags, vel, hit, acc; } step10_t;
typedef struct { int16_t p[69]; uint8_t engine, preset; step10_t step[PROJ_NSTEP_V10]; uint8_t lane[NLANE][5]; } proj_trk_v5_t;
typedef struct {                               /* format 5, before the song chain */
    uint32_t magic, size;
    int16_t g[G_COUNT];
    uint8_t sel, parts, phys, rsv;
    proj_trk_v5_t t[4];
    uint32_t sum;
} project_v5_t;
typedef struct { uint32_t magic, size; int16_t g[G_COUNT]; uint8_t sel, parts, phys, rsv;
    proj_trk_v5_t t[4]; chain_v9_t chain; uint32_t sum; } project_v6_t;
_Static_assert(sizeof(project_v5_t) == 3352u && sizeof(project_v6_t) == 3388u, "frozen formats 5 / 6 sizes");
#define PROJ_STORE_SIZE 3840u                  /* FUN10: legacy single-sector project object */
#define PROJ_STORE_V9 3648u                    /* FUN9 */
#define PROJ_MOTION_V9 260u                    /* the motion block of FUN7..FUN9: 64 x (place, id, i16 value) */
#define PROJ_STORE_V8 3584u                    /* FUN8 */
#define PROJ_STORE_V7 3388u                    /* FUN7 */
#define PROJ_NAME_OFF (PROJ_STORE_SIZE - 4u - PROJ_NAME_LEN)
#define PROJ_FM6_OFF (PROJ_NAME_OFF - 4u * FM6_PACKED)
#define PROJ_MIDI_OFF (PROJ_FM6_OFF - 3u)
typedef union { uint32_t align; uint8_t raw[ST_PAYLOAD_MAX]; } project_store_t;
_Static_assert(G_COUNT == 27u, "FUN7 globals retain original IDs");
typedef struct {                               /* a track of format 4, read only */
    int16_t p[PROJ_NP_V4];
    uint8_t engine, preset;
    step8_t step[PROJ_NSTEP_V10];
} proj_trk_v4_t;
typedef struct {                               /* format 4 (1.0 development builds), read only */
    uint32_t magic, size;
    int16_t g[G_COUNT];
    uint8_t sel, parts, phys, rsv;
    proj_trk_v4_t t[4];
    uint32_t sum;
} project_v4_t;
typedef struct {                               /* a track of format 3, read only */
    int16_t p[PROJ_NP_V3];
    uint8_t engine, preset;
    step8_t step[PROJ_NSTEP_V10];
} proj_trk_v3_t;
typedef struct {                               /* format 3 (0.9 .. 1.0), read only */
    uint32_t magic, size;
    int16_t g[G_COUNT];
    uint8_t sel, parts, rsv[2];
    proj_trk_v3_t t[4];
    uint32_t sum;
} project_v3_t;
#define PROJ_DEF_SOUND 0xFFu                   /* preset byte: the track's power-on sound, no steps (format 1) */
#define PROJ_DEF_KEEP 0xFEu                    /* .. DRUM's kit (once SAMPLE PERC), steps and the rest kept (old drums) */
typedef struct {                               /* a track of formats 1 and 2, read only */
    int16_t p[PROJ_NP_V2];
    uint8_t engine, preset;
    step8_t step[PROJ_NSTEP_V10];
} proj_trk_v2_t;
typedef struct {                               /* format 2 (until 0.9), read only */
    uint32_t magic, size;
    int16_t g[PROJ_NG_V2];
    uint8_t sel, rsv[3];
    proj_trk_v2_t t[4];
    uint32_t sum;
} project_v2_t;
typedef struct {                               /* format 1 (until 0.5 beta), read only */
    uint32_t magic, size;
    int16_t g[PROJ_NG_V2];
    proj_trk_v2_t t;
    uint32_t sum;
} project_v1_t;
_Static_assert(sizeof(project_v2_t) == 2552u && sizeof(project_v1_t) == 688u && sizeof(project_v3_t) == 2584u &&
               sizeof(project_v4_t) == 2680u, "formats 1 / 2 / 3 / 4 as they were stored");
project_store_t proj_slot[PROJ_SLOTS] __attribute__((section(".noinit")));

static uint32_t proj_hash(const void *p, uint32_t n)   /* FNV-1a over n bytes */
{
    const uint8_t *b = (const uint8_t *)p;
    uint32_t i, s = 0x811C9DC5u;
    for (i = 0; i < n; i++)
        s = (s ^ b[i]) * 16777619u;
    return s;
}
static uint32_t proj_sum(const project_t *p) { return proj_hash(p, sizeof *p - 4u); }
static int proj_ok(const project_t *q) { return q->magic == PROJ_MAGIC && q->size == sizeof *q &&
    q->sum == proj_sum(q) && chain_valid(&q->chain) && motion_valid(&q->motion); }

/* G_RTYPE (id 24) was G_DRCH, the GM drum part's MIDI channel (0..16, 10 by default) until 1.0: a project of a
 * format before FUN7 may hold any channel there. FUN7 came after it was inert (always 0), so only those imports
 * set it: ROOM, the only reverb they knew */
static void proj_rtype_room(int16_t *g) { g[G_RTYPE] = 0; }

/* the globals of formats 1 and 2 (G_* unchanged since; any added later: their defaults) */
static void proj_g_from_v2(int16_t *g, const int16_t *g2)
{
    uint32_t i;
    for (i = 0; i < G_COUNT; i++)
        g[i] = i < PROJ_NG_V2 ? g2[i] : GP[i].def;
    proj_rtype_room(g);
}

/* np stored parameters, engine, preset and steps of an older track -> today's, mapped by count (see the top);
 * the steps without hits */
static void proj_trk_from(proj_trk_t *d, const int16_t *p, uint32_t np, uint8_t engine, uint8_t preset, const step8_t *step)
{
    int16_t def[P_E0];
    uint32_t k;
    for (k = 0; k < P_E0; k++)
        def[k] = TP[k].def;
    params_by_count(d->p, p, np, def);
    d->engine = engine;                         /* (indices 0..7 of formats 1 and 2 as they were) */
    d->preset = preset;
    for (k = 0; k < PROJ_NSTEP_V10; k++) {
        step_t *s = &d->step[k];
        memcpy(s->note, step[k].note, 4);
        s->n = step[k].n;
        s->time = step[k].time;
        s->flags = step[k].flags & 3u;          /* accent, slide: x1 (no RATCH then) */
        s->vel = step[k].vel;
        s->hit = s->acc = 0;
    }
    for (; k < NSTEP; k++) {
        memset(&d->step[k], 0, sizeof d->step[k]);
        d->step[k].time = ST_REST;
    }
}

/* the DRUM tracks of a project of before the grid: their lanes' notes as hits (see the top) */
static void proj_grid(project_t *q)
{
    uint32_t k, i;
    for (k = 0; k < NTRK; k++)
        if (q->t[k].engine == ENGI_DRUM)
            for (i = 0; i < PROJ_NSTEP_V10; i++)
                step_to_grid(&q->t[k].step[i]);
    q->sum = proj_sum(q);
}
static void proj_trk_from_v2(proj_trk_t *d, const proj_trk_v2_t *s)
{
    proj_trk_from(d, s->p, PROJ_NP_V2, s->engine, s->preset, s->step);
}

/* a project written with the GM drum part as track 4 (parts 0) -> track 4 a part (see the top);
 * project_load gives it DRUM's kit (PROJ_DEF_KEEP; the SAMPLE PERC sound until 1.0.2). Idempotent */
static void proj_drums_to_part(project_t *q)
{
    proj_trk_t *d = &q->t[3];
    if (q->parts != 0u)
        return;
    d->engine = ENGI_DRUM;                      /* DRUM's first kit: independent of today's power-on drum sound */
    d->preset = PROJ_DEF_KEEP;
    d->p[P_LEVEL] = (int16_t)clamp(q->g[G_DRLVL], 0, 127);   /* the drum part's level and reverb send */
    d->p[P_REV] = (int16_t)clamp(q->g[G_DRREV], 0, 127);
    q->parts = NPART;
    q->sum = proj_sum(q);
}

/* PHYS tracks of a project written before PROJ_PHYS (see the top) -> today's: DUST as MODAL bowed, MODEL
 * DRUM as the DRUM engine (its E values moved, the preset its first). Idempotent */
static void proj_phys(project_t *q)
{
    uint32_t k;
    if (q->phys >= PROJ_PHYS)
        return;
    for (k = 0; k < NTRK; k++) {
        proj_trk_t *d = &q->t[k];
        if (d->engine != ENGI_PHYS)
            continue;
        if (!q->phys)
            phys_legacy(&d->p[P_E0]);
        if (drum_from_phys(d->engine, &d->p[P_E0])) {
            d->engine = ENGI_DRUM;
            d->preset = 0;
        }
    }
    q->phys = PROJ_PHYS;
    q->sum = proj_sum(q);
}

/* DIGITAL tracks (engine 1; without FELUCCA_FM4) -> FM6 with the converted patch as the track's own (fm4_convert.c,
 * whatever format the project is: the conversion runs on every load, the stored record keeps what it holds until it
 * is saved again). Their motion events on the EDIT values or the OP ENV values go: DIGITAL's meanings do not carry
 * over to FM6's macros. Idempotent */
static void proj_fm4(project_t *q)
{
#if !FELUCCA_FM4
    uint32_t k, i, n, hit = 0;
    for (k = 0; k < NTRK; k++) {
        proj_trk_t *d = &q->t[k];
        uint8_t v[FP_SIZE + 1u];
        uint32_t pr;
        if (d->engine != ENGI_DIGITAL)
            continue;
        for (i = 0; i < P_COUNT; i++)
            d->p[i] = (int16_t)clamp(d->p[i], param_desc_of(ENGI_DIGITAL, i)->min, param_desc_of(ENGI_DIGITAL, i)->max);
        pr = fm4_convert(d->p, v);
        fm6_pack(v, q->fm6[k]);
        d->engine = ENGI_FM6;
        if (d->preset < PROJ_DEF_KEEP)
            d->preset = (uint8_t)pr;
        hit |= 1u << k;
    }
    if (!hit)
        return;
    for (i = n = 0; i < q->motion.count && i < MOTION_MAX; i++) {
        const motion_event_t *e = &q->motion.event[i];
        if (((hit >> MOTION_TRK(e)) & 1u) && (MOTION_ID(e) >= P_E0 || (MOTION_ID(e) >= P_FM1_ATK && MOTION_ID(e) <= P_FM4_LEVEL)))
            continue;
        q->motion.event[n++] = *e;
    }
    for (i = n; i < q->motion.count && i < MOTION_MAX; i++)
        memset(&q->motion.event[i], 0, sizeof q->motion.event[i]);
    q->motion.count = (uint16_t)n;
    q->sum = proj_sum(q);
#else
    (void)q;
#endif
}

/* SAMPLE tracks of the retired PERC set (SET 4) -> DRUM with its default kit (see the top; core.h drum_from_perc,
 * whatever format the project is: on every load, the stored record keeps what it holds until it is saved again).
 * Their motion events on the EDIT values go. Idempotent */
static void proj_perc(project_t *q)
{
    uint32_t k, i, n, hit = 0;
    for (k = 0; k < NTRK; k++) {
        proj_trk_t *d = &q->t[k];
        if (!drum_from_perc(d->engine, &d->p[P_E0]))
            continue;
        d->engine = ENGI_DRUM;
        if (d->preset < PROJ_DEF_KEEP)
            d->preset = 0;
        hit |= 1u << k;
    }
    if (!hit)
        return;
    for (i = n = 0; i < q->motion.count && i < MOTION_MAX; i++) {
        const motion_event_t *e = &q->motion.event[i];
        if (((hit >> MOTION_TRK(e)) & 1u) && MOTION_ID(e) >= P_E0)
            continue;
        q->motion.event[n++] = *e;
    }
    for (i = n; i < q->motion.count && i < MOTION_MAX; i++)
        memset(&q->motion.event[i], 0, sizeof q->motion.event[i]);
    q->motion.count = (uint16_t)n;
    q->sum = proj_sum(q);
}

/* a format 4 project (n bytes in *v4) -> slot q as format 6 */
static int proj_from_v4(project_t *q, const project_v4_t *v4, int n)
{
    uint32_t i;
    if (n != (int)sizeof *v4 || v4->magic != PROJ_MAGIC_V4 || v4->size != sizeof *v4 ||
        v4->sum != proj_hash(v4, sizeof *v4 - 4u))
        return 0;
    memset(q, 0, sizeof *q);
    q->magic = PROJ_MAGIC;
    q->size = sizeof *q;
    memcpy(q->g, v4->g, sizeof q->g);
    proj_rtype_room(q->g);
    q->sel = v4->sel;
    q->parts = v4->parts;
    q->phys = v4->phys;
    for (i = 0; i < 4u && i < NTRK; i++)
        proj_trk_from(&q->t[i], v4->t[i].p, PROJ_NP_V4, v4->t[i].engine, v4->t[i].preset, v4->t[i].step);
    for (; i < NTRK; i++) {
        uint32_t dk;
        q->t[i].engine = (uint8_t)trk_def_engine(i);
        q->t[i].preset = PROJ_DEF_SOUND;
        for (dk = 0; dk < P_COUNT; dk++)
            q->t[i].p[dk] = param_desc_of(q->t[i].engine, dk)->def;
        for (dk = 0; dk < NSTEP; dk++)
            q->t[i].step[dk].time = ST_REST;
    }
    q->sum = proj_sum(q);
    proj_drums_to_part(q);
    return 1;
}

/* a format 3 project (n bytes in *v3) -> slot q as format 6 */
static int proj_from_v3(project_t *q, const project_v3_t *v3, int n)
{
    uint32_t i;
    if (n != (int)sizeof *v3 || v3->magic != PROJ_MAGIC_V3 || v3->size != sizeof *v3 ||
        v3->sum != proj_hash(v3, sizeof *v3 - 4u))
        return 0;
    memset(q, 0, sizeof *q);
    q->magic = PROJ_MAGIC;
    q->size = sizeof *q;
    memcpy(q->g, v3->g, sizeof q->g);
    proj_rtype_room(q->g);
    q->sel = v3->sel;
    q->parts = v3->parts;
    for (i = 0; i < 4u && i < NTRK; i++)
        proj_trk_from(&q->t[i], v3->t[i].p, PROJ_NP_V3, v3->t[i].engine, v3->t[i].preset, v3->t[i].step);
    for (; i < NTRK; i++) {
        uint32_t dk;
        q->t[i].engine = (uint8_t)trk_def_engine(i);
        q->t[i].preset = PROJ_DEF_SOUND;
        for (dk = 0; dk < P_COUNT; dk++)
            q->t[i].p[dk] = param_desc_of(q->t[i].engine, dk)->def;
        for (dk = 0; dk < NSTEP; dk++)
            q->t[i].step[dk].time = ST_REST;
    }
    q->sum = proj_sum(q);
    proj_drums_to_part(q);                     /* (a format 3 of firmware before 1.0: parts 0) */
    return 1;
}

/* a format 2 project (n bytes in *v2) -> slot q as format 6 */
static int proj_from_v2(project_t *q, const project_v2_t *v2, int n)
{
    uint32_t i;
    if (n != (int)sizeof *v2 || v2->magic != PROJ_MAGIC_V2 || v2->size != sizeof *v2 ||
        v2->sum != proj_hash(v2, sizeof *v2 - 4u))
        return 0;
    memset(q, 0, sizeof *q);
    q->magic = PROJ_MAGIC;
    q->size = sizeof *q;
    proj_g_from_v2(q->g, v2->g);
    q->sel = v2->sel;
    for (i = 0; i < 4u && i < NTRK; i++)
        proj_trk_from_v2(&q->t[i], &v2->t[i]);
    for (; i < NTRK; i++) {
        uint32_t dk;
        q->t[i].engine = (uint8_t)trk_def_engine(i);
        q->t[i].preset = PROJ_DEF_SOUND;
        for (dk = 0; dk < P_COUNT; dk++)
            q->t[i].p[dk] = param_desc_of(q->t[i].engine, dk)->def;
        for (dk = 0; dk < NSTEP; dk++)
            q->t[i].step[dk].time = ST_REST;
    }
    proj_drums_to_part(q);                     /* (format 2 had the drum track: parts 0) */
    return 1;
}

/* a format 1 project (n bytes in *v1) -> slot q as format 6: the instrument becomes track 1,
 * tracks 2..4 start empty (their sounds as at power-on) */
static int proj_from_v1(project_t *q, const project_v1_t *v1, int n)
{
    uint32_t i;
    if (n != (int)sizeof *v1 || v1->magic != PROJ_MAGIC_V1 || v1->size != sizeof *v1 ||
        v1->sum != proj_hash(v1, sizeof *v1 - 4u))
        return 0;
    memset(q, 0, sizeof *q);
    q->magic = PROJ_MAGIC;
    q->size = sizeof *q;
    proj_g_from_v2(q->g, v1->g);
    q->parts = NPART;                          /* (format 1 had no track 4) */
    proj_trk_from_v2(&q->t[0], &v1->t);
    for (i = 1; i < NTRK; i++) {               /* the other tracks: their defaults, no steps */
        uint32_t k;
        for (k = 0; k < P_COUNT; k++)
            q->t[i].p[k] = param_desc_of(trk_def_engine(i), k)->def;
        q->t[i].engine = (uint8_t)trk_def_engine(i);
        q->t[i].preset = PROJ_DEF_SOUND;
        for (k = 0; k < NSTEP; k++)
            q->t[i].step[k].time = ST_REST;
    }
    q->sum = proj_sum(q);
    return 1;
}

/* n bytes of a stored project (any format) -> slot q as format 6; 0 = not a project */
static int proj_unpack(project_t *q, const uint8_t *b, uint32_t size);
/* the init patch on every track (a project of a format before FUN8) */
static void proj_fm6_init(project_t *q)
{
    uint32_t t;
    for (t = 0; t < NTRK; t++)
        memcpy(q->fm6[t], FM6_INIT, FM6_PACKED);
    q->sum = proj_sum(q);
}
static int proj_import_old(project_t *q, const void *b, int n);
static int proj_import_any(project_t *q, const void *b, int n);
/* every track's engine one this firmware has (DIGITAL, 1, is one: it converts): a project of another number
 * is not one (it never was: no engine number past the last was ever stored) */
static int proj_engines_ok(const project_t *q)
{
    uint32_t t;
    for (t = 0; t < NTRK; t++)
        if (q->t[t].engine >= NENGINES)
            return 0;
    return 1;
}
/* n bytes of a stored project (any format) -> q as today's, DIGITAL and SAMPLE PERC tracks converted; 0 = not a
 * project */
static int proj_import(project_t *q, const void *b, int n)
{
    if (!proj_import_any(q, b, n) || !proj_engines_ok(q))
        return 0;
    proj_fm4(q);
    proj_perc(q);
    return 1;
}
static uint32_t proj_store_bytes(const project_store_t *s)
{
    uint32_t magic = 0, size = 0;
    memcpy(&magic, s->raw, 4);
    memcpy(&size, s->raw + 4, 4);
    if (magic == PROJ_MAGIC_V11 && size >= 68u && size <= sizeof s->raw)
        return size;
    return PROJ_STORE_SIZE;
}

static int proj_unpack_v11(project_t *q, const uint8_t *b, uint32_t len);

static int proj_import_any(project_t *q, const void *b, int n)
{
    if (n >= 68 && n <= (int)sizeof(project_store_t)) {
        uint32_t m = 0, sz = 0;
        memcpy(&m, b, 4);
        memcpy(&sz, (const uint8_t *)b + 4, 4);
        if (m == PROJ_MAGIC_V11 && sz >= 68u && sz <= (uint32_t)n)
            return proj_unpack_v11(q, b, sz);
    }
    if (n >= (int)PROJ_STORE_SIZE && ((const uint32_t *)b)[0] == PROJ_MAGIC)
        return proj_unpack(q, b, PROJ_STORE_SIZE);
    if (n == (int)sizeof(project_store_t) && ((const uint32_t *)b)[1] >= 8u && ((const uint32_t *)b)[1] < PROJ_STORE_SIZE)
        n = (int)((const uint32_t *)b)[1];
    if (n == (int)PROJ_STORE_V9 && ((const uint32_t *)b)[0] == PROJ_MAGIC_V9)
        return proj_unpack(q, b, PROJ_STORE_V9);
    if (n == (int)PROJ_STORE_V8 && ((const uint32_t *)b)[0] == PROJ_MAGIC_V8)
        return proj_unpack(q, b, PROJ_STORE_V8);
    if (n == (int)PROJ_STORE_V7 && ((const uint32_t *)b)[0] == PROJ_MAGIC_V7)
        return proj_unpack(q, b, PROJ_STORE_V7);
    if (n == (int)sizeof *q && proj_ok((const project_t *)b)) {
        memcpy(q, b, sizeof *q);
        proj_drums_to_part(q);
        proj_phys(q);
        return 1;
    }
    if (!proj_import_old(q, b, n))
        return 0;
    proj_fm6_init(q);
    return 1;
}
static int proj_import_old(project_t *q, const void *b, int n)
{
    if (n == (int)sizeof(project_v5_t) || n == (int)sizeof(project_v6_t)) {
        const project_v5_t *v = b;
        const project_v6_t *v6 = b;
        uint32_t bytes = n, i, k;
        chain_config_t c6;
        if (((bytes == sizeof *v && v->magic == PROJ_MAGIC_V5) ||
             (bytes == sizeof *v6 && v->magic == PROJ_MAGIC_V6 && chain_from_v9(&c6, &v6->chain))) &&
            v->size == bytes && ((const uint32_t *)b)[bytes / 4u - 1u] == proj_hash(b, bytes - 4u)) {
            memset(q, 0, sizeof *q);
            q->magic = PROJ_MAGIC; q->size = sizeof *q;
            memcpy(q->g, v->g, sizeof q->g);
            proj_rtype_room(q->g);
            q->sel = v->sel; q->parts = v->parts; q->phys = v->phys;
            for (i = 0; i < 4u && i < NTRK; i++) {
                int16_t def[P_COUNT];
                if (v->t[i].engine >= NENGINES) return 0;
                q->t[i].engine = ul_engine_resolve_alias(v->t[i].engine); q->t[i].preset = v->t[i].preset;
                for (k = 0; k < P_COUNT; k++) def[k] = param_desc_of(q->t[i].engine, k)->def;
                params_by_count(q->t[i].p, v->t[i].p, 69u, def);
                for (k = 0; k < PROJ_NSTEP_V10; k++) {
                    memcpy(&q->t[i].step[k], &v->t[i].step[k], sizeof(step10_t));
                    q->t[i].step[k].flags &= 3u;       /* (x1: no RATCH then) */
                }
                for (; k < NSTEP; k++) {
                    memset(&q->t[i].step[k], 0, sizeof q->t[i].step[k]);
                    q->t[i].step[k].time = ST_REST;
                }
            }
            for (; i < NTRK; i++) {
                q->t[i].engine = (uint8_t)trk_def_engine(i);
                q->t[i].preset = PROJ_DEF_SOUND;
                for (k = 0; k < P_COUNT; k++)
                    q->t[i].p[k] = param_desc_of(q->t[i].engine, k)->def;
                for (k = 0; k < NSTEP; k++) {
                    memset(&q->t[i].step[k], 0, sizeof q->t[i].step[k]);
                    q->t[i].step[k].time = ST_REST;
                }
            }
            if (bytes == sizeof *v6) q->chain = c6; else chain_defaults(&q->chain);
            q->sum = proj_sum(q); proj_drums_to_part(q); proj_phys(q);
            return 1;
        }
    }
    if (proj_from_v4(q, (const project_v4_t *)b, n) || proj_from_v3(q, (const project_v3_t *)b, n) ||
        proj_from_v2(q, (const project_v2_t *)b, n) || proj_from_v1(q, (const project_v1_t *)b, n)) {
        proj_phys(q);                          /* (formats 1..3 had no PHYS track: only the byte) */
        proj_grid(q);                          /* (after it: a PHYS DRUM track is DRUM now) */
        return 1;
    }
    return 0;
}

/* 12 stored name bytes -> d (PROJ_NAME_LEN + 1): up to the first 0, upper case; a byte outside 32..126 makes it
 * no name (a damaged tail never refuses the project) */
static uint32_t proj_name_get(char *d, const uint8_t *s)   /* its length */
{
    uint32_t i;
    for (i = 0; i < PROJ_NAME_LEN && s[i]; i++) {
        if (s[i] < 32u || s[i] > 126u) { i = 0; break; }
        d[i] = (char)(s[i] >= 'a' && s[i] <= 'z' ? s[i] - 32u : s[i]);
    }
    d[i] = 0;
    return i;
}

/* MIDI IN TRACK (PROJ_MIDI_OFF): G_ROUTE TRACK is stored as the block its channels make (0 1 2 3 + 4n: CH1-4 .. CH13-16),
 * else CH1-4, and the TRACK bit */
static uint32_t proj_route_fallback(const uint8_t *mch)
{
    uint32_t k;
    for (k = 1; k < 4u && k < NTRK; k++)
        if (mch[k] != mch[0])
            return 0;
    return mch[0] % 4u || mch[0] >= 16u ? 0u : mch[0] ? mch[0] / 4u + 1u : 0u;
}
static void proj_midi_pack(uint8_t *b, const project_t *q)
{
    uint32_t k, v = 0;
    for (k = 0; k < 4u && k < NTRK; k++)
        v |= (uint32_t)(q->mch[k] < MCH_N ? q->mch[k] : 0u) << (5u * k);
    if (q->g[G_ROUTE] == ROUTE_TRACK) {
        int16_t r = (int16_t)proj_route_fallback(q->mch);
        memcpy(b + 8 + 2u * G_ROUTE, &r, 2);
        v |= 1u << 23;
    }
    b[PROJ_MIDI_OFF] = (uint8_t)v; b[PROJ_MIDI_OFF + 1u] = (uint8_t)(v >> 8); b[PROJ_MIDI_OFF + 2u] = (uint8_t)(v >> 16);
}
static void proj_midi_unpack(project_t *q, const uint8_t *b)
{
    uint32_t k, v = b[PROJ_MIDI_OFF] | (uint32_t)b[PROJ_MIDI_OFF + 1u] << 8 | (uint32_t)b[PROJ_MIDI_OFF + 2u] << 16, f;
    for (k = 0; k < 4u && k < NTRK; k++) {
        f = (v >> (5u * k)) & 31u;
        q->mch[k] = (uint8_t)(f < MCH_N ? f : 0u);
    }
    if (v >> 23)
        q->g[G_ROUTE] = ROUTE_TRACK;
}

/* A stable serialized schema: first header retains FUN6's fields; at byte66
 * np, format flags, then four byte-param tracks and nine-byte steps; FUN8: the patches at PROJ_FM6_OFF. */
#if FELUCCA_UNLEASHED
static uint32_t proj_step_pack(uint8_t *b, const step_t *s)
{
    uint32_t r = (step_ratchet(s) - 1u) & 7u;
    uint32_t sv = step_vel(s);
    uint32_t nd = (uint32_t)step_nudge(s) & 15u;
    for (uint32_t j = 0; j < 4u; j++)
        b[j] = (uint8_t)((s->note[j] > 127u ? 127u : s->note[j]) | ((nd >> j & 1u) << 7));
    b[4] = (uint8_t)(s->n | (s->time << 3) | ((s->flags & 3u) << 5) | (((r & 4u) >> 2) << 7));
    b[5] = (uint8_t)((sv > 127u ? 127u : sv) | ((r & 1u) << 7));
    b[6] = s->hit;
    b[7] = s->acc & s->hit;
    b[8] = (uint8_t)(s->probability | (((r >> 1) & 1u) << 7));
    return 9u;
}
static int proj_step_unpack(step_t *s, const uint8_t *b)
{
    uint32_t nd = 0, meta, r;
    for (uint32_t j = 0; j < 4u; j++) {
        nd |= (uint32_t)(b[j] >> 7) << j;
        s->note[j] = b[j] & 127u;
    }
    meta = b[4];
    s->n = meta & 7u;
    s->time = (meta >> 3) & 3u;
    s->flags = (meta >> 5) & 3u;
    s->vel = b[5] & 127u;
    s->hit = b[6];
    s->acc = b[7];
    s->probability = b[8] & 127u;
    r = ((b[5] >> 7) & 1u) | (((b[8] >> 7) & 1u) << 1) | (((meta >> 7) & 1u) << 2);
    if (s->n > 4u || s->time > ST_REST || s->probability >= COND_FIRST + NCOND || (s->acc & ~s->hit))
        return 0;
    step_set_ratchet(s, r + 1u);
    step_set_nudge(s, (int32_t)(nd ^ 8u) - 8);
    return 1;
}
static int proj_step_is_empty(const step_t *s)
{
    return s->time == ST_REST && !s->n && !s->hit && !s->acc && !s->probability && !(s->flags & ~SF_NUDGE);
}
static int proj_pack(project_store_t *out, const project_t *q)
{
    uint8_t *b = out->raw;
    uint32_t pos = 72u, t, i, sum, magic = PROJ_MAGIC_V11, cap = (uint32_t)sizeof out->raw;
    for (t = 0; t < NTRK; t++)
        for (i = 0; i < FM6_PACKED; i++)
            if (q->fm6[t][i] > 127u) return 0;
    if (!chain_valid(&q->chain) || !motion_valid(&q->motion)) return 0;
    memset(out, 0, 72u);
    memcpy(b, &magic, 4);
    memcpy(b + 8, q->g, sizeof q->g);
    b[62] = q->sel;
    b[63] = q->parts;
    b[64] = q->phys;
    b[65] = (uint8_t)P_COUNT;
    {
        uint16_t ns = (uint16_t)NSTEP, cr = (uint16_t)CHAIN_ROWS;
        memcpy(b + 66, &ns, 2);
        memcpy(b + 68, &cr, 2);
        b[70] = q->parts_off;
        b[71] = q->parts_ext_valid ? 1u : 0u;
    }
    for (t = 0; t < NTRK; t++) {
        uint16_t used_n = 0;
        for (i = NSTEP; i > 0u; i--)
            if (!proj_step_is_empty(&q->t[t].step[i - 1u])) { used_n = (uint16_t)i; break; }
        if (pos + 6u + (uint32_t)P_COUNT * 2u + (uint32_t)used_n * 9u + 4u > cap) return 0;
        b[pos++] = q->t[t].engine;
        b[pos++] = q->t[t].preset;
        memcpy(b + pos, &used_n, 2); pos += 2u;
        memcpy(b + pos, q->t[t].p, P_COUNT * 2u); pos += P_COUNT * 2u;
        for (i = 0; i < used_n; i++) {
            const step_t *s = &q->t[t].step[i];
            if (s->n > 4u || s->time > ST_REST || s->probability >= COND_FIRST + NCOND) return 0;
            pos += proj_step_pack(b + pos, s);
        }
    }
    if (pos + 4u + (uint32_t)q->chain.count * (uint32_t)sizeof(chain_row_t) + 4u + (uint32_t)q->motion.count * 8u +
        NTRK * FM6_PACKED + NTRK + PROJ_NAME_LEN + sizeof(ul_proj_ext_t) + 4u > cap)
        return 0;
    b[pos++] = q->chain.count;
    if (q->chain.count) {
        memcpy(b + pos, q->chain.row, q->chain.count * sizeof(chain_row_t));
        pos += q->chain.count * (uint32_t)sizeof(chain_row_t);
    }
    memcpy(b + pos, &q->motion.count, 2); pos += 2u;
    b[pos++] = q->motion.on;
    b[pos++] = q->motion.rsv;
    if (q->motion.count) {
        memcpy(b + pos, q->motion.event, q->motion.count * sizeof(motion_event_t));
        pos += q->motion.count * (uint32_t)sizeof(motion_event_t);
    }
    memcpy(b + pos, q->fm6, sizeof q->fm6); pos += sizeof q->fm6;
    memcpy(b + pos, q->mch, sizeof q->mch); pos += sizeof q->mch;
    {
        char n[PROJ_NAME_LEN + 1u];
        uint32_t nl = proj_name_get(n, (const uint8_t *)q->name);
        memset(b + pos, 0, PROJ_NAME_LEN);
        memcpy(b + pos, n, nl);
        pos += PROJ_NAME_LEN;
    }
    memcpy(b + pos, &q->ext, sizeof q->ext); pos += sizeof q->ext;
#if FELUCCA_UNLEASHED
    {
        uint32_t sk_cnt = 0u, ss_cnt = 0u, r;
        uint16_t max_u[NTRK];
        for (t = 0; t < NTRK; t++) {
            uint16_t u = 0;
            for (i = NSTEP; i > 0u; i--)
                if (!proj_step_is_empty(&q->t[t].step[i - 1u]) || q->sk_step[t][i - 1u]) { u = (uint16_t)i; break; }
            max_u[t] = u;
            for (i = 0; i < u; i++)
                if (q->sk_step[t][i]) sk_cnt++;
        }
        for (r = 0; r < CHAIN_ROWS; r++)
            for (t = 0; t < NTRK; t++)
                if (q->sk_song_snd[r][t].on) ss_cnt++;
        if (sk_cnt || ss_cnt) {
            uint32_t ss_bytes = ss_cnt ? (2u + ss_cnt * 4u) : 0u;
            uint32_t sparse_bytes = sk_cnt ? (2u + sk_cnt * 4u) : 0u;
            uint32_t total_u = 0u;
            uint32_t dense_bytes;
            for (t = 0; t < NTRK; t++) total_u += max_u[t];
            dense_bytes = sk_cnt ? ((uint32_t)sizeof max_u + ((total_u + 1u) / 2u) * 3u) : 0u;
            uint32_t rem_cap = (pos + 10u < cap) ? (cap - 8u - pos) : 0u;
            uint16_t sk_flags = 0u;
            uint32_t step_bytes = 0u;
            if (sk_cnt) {
                if (sparse_bytes + ss_bytes + 6u <= rem_cap) { sk_flags |= 1u; step_bytes = sparse_bytes; }
                else if (dense_bytes + ss_bytes + 6u <= rem_cap) { sk_flags |= 2u; step_bytes = dense_bytes; }
                else return 0;
            }
            if (ss_cnt && (step_bytes + ss_bytes + 6u <= rem_cap)) sk_flags |= 4u;
            if (sk_flags) {
                static const uint8_t SKIF_MAG[4] = {'S', 'K', 'I', 'F'};
                memcpy(b + pos, SKIF_MAG, 4u); pos += 4u;
                memcpy(b + pos, &sk_flags, 2u); pos += 2u;
                if (sk_flags & 1u) {
                    uint16_t sc = (uint16_t)sk_cnt;
                    memcpy(b + pos, &sc, 2u); pos += 2u;
                    for (t = 0; t < NTRK; t++)
                        for (i = 0; i < max_u[t]; i++)
                            if (q->sk_step[t][i]) {
                                uint16_t idx = (uint16_t)((t << 10) | i);
                                uint16_t val = q->sk_step[t][i];
                                memcpy(b + pos, &idx, 2u); pos += 2u;
                                memcpy(b + pos, &val, 2u); pos += 2u;
                            }
                } else if (sk_flags & 2u) {
                    uint32_t acc = 0u, first = 1u;
                    memcpy(b + pos, max_u, sizeof max_u); pos += sizeof max_u;
                    for (t = 0; t < NTRK; t++) {
                        for (i = 0; i < max_u[t]; i++) {
                            uint32_t v12 = q->sk_step[t][i] & 0x0FFFu;
                            if (first) { acc = v12; first = 0u; }
                            else {
                                uint32_t p24 = acc | (v12 << 12);
                                b[pos++] = (uint8_t)(p24 & 0xFFu);
                                b[pos++] = (uint8_t)((p24 >> 8) & 0xFFu);
                                b[pos++] = (uint8_t)((p24 >> 16) & 0xFFu);
                                first = 1u;
                            }
                        }
                    }
                    if (!first) {
                        b[pos++] = (uint8_t)(acc & 0xFFu);
                        b[pos++] = (uint8_t)((acc >> 8) & 0x0Fu);
                        b[pos++] = 0u;
                    }
                }
                if (sk_flags & 4u) {
                    uint16_t ssc = (uint16_t)ss_cnt;
                    memcpy(b + pos, &ssc, 2u); pos += 2u;
                    for (r = 0; r < CHAIN_ROWS; r++)
                        for (t = 0; t < NTRK; t++)
                            if (q->sk_song_snd[r][t].on) {
                                b[pos++] = (uint8_t)r;
                                b[pos++] = (uint8_t)t;
                                b[pos++] = q->sk_song_snd[r][t].engine;
                                b[pos++] = q->sk_song_snd[r][t].preset;
                            }
                }
            }
        }
    }
#if !defined(PROJ_HOST)
    {
        const ts_cfg_t *tcfg = proj_tess_has ? &proj_tess_buf : &ts_cfg;
        const int8_t (*tacc)[NSTEP] = proj_tess_has ? proj_tess_acc : ts_step_acc;
        uint32_t acc_cnt = 0u, nz = 0u;
        const uint8_t *raw = (const uint8_t *)tcfg;
        for (i = 0; i < (uint32_t)sizeof(*tcfg); i++)
            if (raw[i]) { nz = 1u; break; }
        for (t = 0; t < NTRK; t++)
            for (i = 0; i < NSTEP; i++)
                if (tacc[t][i]) acc_cnt++;
        if (nz || acc_cnt) {
            uint32_t need = 8u + (uint32_t)sizeof(ts_cfg_t) + acc_cnt * 3u;
            if (pos + need + 8u <= cap) {
                static const uint8_t TESS_MAG[4] = {'T', 'E', 'S', 'S'};
                uint16_t sz16 = (uint16_t)sizeof(ts_cfg_t), ac16 = (uint16_t)acc_cnt;
                memcpy(b + pos, TESS_MAG, 4u); pos += 4u;
                memcpy(b + pos, &sz16, 2u); pos += 2u;
                memcpy(b + pos, &ac16, 2u); pos += 2u;
                memcpy(b + pos, tcfg, sizeof(ts_cfg_t)); pos += (uint32_t)sizeof(ts_cfg_t);
                for (t = 0; t < NTRK; t++)
                    for (i = 0; i < NSTEP; i++)
                        if (tacc[t][i]) {
                            uint16_t idx16 = (uint16_t)((t << 10) | i);
                            memcpy(b + pos, &idx16, 2u); pos += 2u;
                            b[pos++] = (uint8_t)tacc[t][i];
                        }
            }
        }
    }
    {
        const ul_smod_slot_t (*smat)[UL_SMAT_SLOTS] = proj_smat_has ? proj_smat_buf : ul_smat;
        const ul_opq_trk_t *opq = proj_smat_has ? proj_smat_opq : ul_opq;
        const ul_mpe_cfg_t *mpe = proj_smat_has ? &proj_smat_mpe : &ul_mpe_cfg;
        uint32_t scnt = 0u, nz_sm = 0u, si;
        for (t = 0; t < NTRK; t++) {
            for (si = 0; si < UL_SMAT_SLOTS; si++)
                if (smat[t][si].src || smat[t][si].dst) scnt++;
            if (opq[t].tx_ch || opq[t].cv_prob || opq[t].cv_range) nz_sm = 1u;
        }
        if (mpe->base_ch != 1u || (mpe->bend_semi && mpe->bend_semi != 48u) || mpe->mpe_trk || mpe->cc74_filt) nz_sm = 1u;
        if (scnt || nz_sm) {
            uint32_t rec_sz = 2u + (uint32_t)sizeof(ul_smod_slot_t);
            uint32_t hdr_sz = (uint32_t)sizeof(ul_opq) + (uint32_t)sizeof(ul_mpe_cfg_t);
            uint32_t need = 8u + hdr_sz + scnt * rec_sz;
            if (pos + need + 8u <= cap) {
                static const uint8_t SMAT_MAG[4] = {'S', 'M', 'A', 'T'};
                uint16_t sz16 = (uint16_t)hdr_sz, sc16 = (uint16_t)scnt;
                memcpy(b + pos, SMAT_MAG, 4u); pos += 4u;
                memcpy(b + pos, &sz16, 2u); pos += 2u;
                memcpy(b + pos, &sc16, 2u); pos += 2u;
                memcpy(b + pos, opq, sizeof(ul_opq)); pos += (uint32_t)sizeof(ul_opq);
                memcpy(b + pos, mpe, sizeof(ul_mpe_cfg_t)); pos += (uint32_t)sizeof(ul_mpe_cfg_t);
                for (t = 0; t < NTRK; t++)
                    for (si = 0; si < UL_SMAT_SLOTS; si++)
                        if (smat[t][si].src || smat[t][si].dst) {
                            b[pos++] = (uint8_t)t;
                            b[pos++] = (uint8_t)si;
                            memcpy(b + pos, &smat[t][si], sizeof(ul_smod_slot_t));
                            pos += (uint32_t)sizeof(ul_smod_slot_t);
                        }
            }
        }
    }
    {
        const ul_ar_trk_t *ar = proj_ar_has ? proj_ar_buf : ul_ar_cfg;
        const uint8_t *raw = (const uint8_t *)ar;
        uint32_t nz_ar = 0u;
        for (i = 0; i < (uint32_t)sizeof(ul_ar_cfg); i++)
            if (raw[i]) { nz_ar = 1u; break; }
        if (nz_ar && pos + 8u + (uint32_t)sizeof(ul_ar_cfg) + 8u <= cap) {
            static const uint8_t AR_MAG[4] = {'L', '2', 'A', 'R'};
            uint16_t sz16 = (uint16_t)sizeof(ul_ar_cfg), ntrk16 = NTRK;
            memcpy(b + pos, AR_MAG, 4u); pos += 4u;
            memcpy(b + pos, &sz16, 2u); pos += 2u;
            memcpy(b + pos, &ntrk16, 2u); pos += 2u;
            memcpy(b + pos, ar, sizeof(ul_ar_cfg)); pos += (uint32_t)sizeof(ul_ar_cfg);
        }
    }
    {
        const ul_shaper_t (*l3_shp)[2] = proj_l3_has ? proj_l3_shp : ul_lfo_shp;
        const ul_mseg_t *l3_mseg = proj_l3_has ? proj_l3_mseg : ul_mseg_cfg;
        const ul_mlane_cfg_t *l3_mlc = proj_l3_has ? proj_l3_mlcfg : ul_mlane_cfg;
        const int8_t (*l3_mlv)[UL_MLANES][NSTEP] = proj_l3_has ? proj_l3_mlval : ul_mlane_val;
        const ul_spice_t *l3_sp = proj_l3_has ? proj_l3_spice : ul_spice_cfg;
        uint16_t l3f = 0u, ml_cnt = 0u;
        uint32_t ln, need;
        for (i = 0; i < (uint32_t)sizeof(ul_lfo_shp); i++) if (((const uint8_t *)l3_shp)[i]) { l3f |= 1u; break; }
        for (i = 0; i < (uint32_t)sizeof(ul_mseg_cfg); i++) if (((const uint8_t *)l3_mseg)[i]) { l3f |= 2u; break; }
        for (i = 0; i < (uint32_t)sizeof(ul_mlane_cfg); i++) if (((const uint8_t *)l3_mlc)[i]) { l3f |= 4u; break; }
        for (i = 0; i < (uint32_t)sizeof(ul_spice_cfg); i++) if (((const uint8_t *)l3_sp)[i]) { l3f |= 8u; break; }
        for (t = 0; t < NTRK; t++)
            for (ln = 0; ln < UL_MLANES; ln++)
                for (i = 0; i < NSTEP; i++)
                    if (l3_mlv[t][ln][i]) ml_cnt++;
        if (ml_cnt) l3f |= 16u | 32u; /* bit5 (32): 10-bit step index for NSTEP=1024 */
        need = 8u + ((l3f & 1u) ? (uint32_t)sizeof(ul_lfo_shp) : 0u)
                  + ((l3f & 2u) ? (uint32_t)sizeof(ul_mseg_cfg) : 0u)
                  + ((l3f & 4u) ? (uint32_t)sizeof(ul_mlane_cfg) : 0u)
                  + ((l3f & 8u) ? (uint32_t)sizeof(ul_spice_cfg) : 0u)
                  + (uint32_t)ml_cnt * 3u;
        if (l3f && pos + need + 8u > cap && (l3f & 16u)) {
            uint32_t base_need = need - (uint32_t)ml_cnt * 3u;
            ml_cnt = (cap > pos + base_need + 8u) ? (uint16_t)((cap - pos - base_need - 8u) / 3u) : 0u;
            if (!ml_cnt) l3f &= (uint16_t)~16u;
            need = base_need + (uint32_t)ml_cnt * 3u;
        }
        if (l3f && pos + need + 8u <= cap) {
            static const uint8_t L3_MAG[4] = {'L', '3', 'M', 'S'};
            uint16_t written = 0u;
            memcpy(b + pos, L3_MAG, 4u); pos += 4u;
            memcpy(b + pos, &l3f, 2u); pos += 2u;
            memcpy(b + pos, &ml_cnt, 2u); pos += 2u;
            if (l3f & 1u) { memcpy(b + pos, l3_shp, sizeof(ul_lfo_shp)); pos += (uint32_t)sizeof(ul_lfo_shp); }
            if (l3f & 2u) { memcpy(b + pos, l3_mseg, sizeof(ul_mseg_cfg)); pos += (uint32_t)sizeof(ul_mseg_cfg); }
            if (l3f & 4u) { memcpy(b + pos, l3_mlc, sizeof(ul_mlane_cfg)); pos += (uint32_t)sizeof(ul_mlane_cfg); }
            if (l3f & 8u) { memcpy(b + pos, l3_sp, sizeof(ul_spice_cfg)); pos += (uint32_t)sizeof(ul_spice_cfg); }
            if (l3f & 16u) {
                for (t = 0; t < NTRK && written < ml_cnt; t++)
                    for (ln = 0; ln < UL_MLANES && written < ml_cnt; ln++)
                        for (i = 0; i < NSTEP && written < ml_cnt; i++)
                            if (l3_mlv[t][ln][i]) {
                                uint16_t k16 = (uint16_t)((t << 12) | (ln << 10) | i);
                                memcpy(b + pos, &k16, 2u); pos += 2u;
                                b[pos++] = (uint8_t)l3_mlv[t][ln][i];
                                written++;
                            }
            }
        }
    }
    {
        const ul_dual_trk_t *l4 = proj_l4_has ? proj_l4_buf : ul_dual_cfg;
        uint32_t nz_l4 = 0u;
        for (i = 0; i < (uint32_t)sizeof(ul_dual_cfg); i++)
            if (((const uint8_t *)l4)[i]) { nz_l4 = 1u; break; }
        if (nz_l4 && pos + 8u + (uint32_t)sizeof(ul_dual_cfg) + 8u <= cap) {
            static const uint8_t L4_MAG[4] = {'L', '4', 'D', 'U'};
            uint16_t sz16 = (uint16_t)sizeof(ul_dual_cfg), n16 = NTRK;
            memcpy(b + pos, L4_MAG, 4u); pos += 4u;
            memcpy(b + pos, &sz16, 2u); pos += 2u;
            memcpy(b + pos, &n16, 2u); pos += 2u;
            memcpy(b + pos, l4, sizeof(ul_dual_cfg)); pos += (uint32_t)sizeof(ul_dual_cfg);
        }
    }
    {
        const ul_xyz_trk_t *l5x = proj_l5_has ? proj_l5_xyz : ul_xyz_cfg;
        const ul_voc_trk_t *l5v = proj_l5_has ? proj_l5_voc : ul_voc_cfg;
        uint32_t nz5 = 0u;
        for (i = 0; i < (uint32_t)sizeof(ul_xyz_cfg); i++) if (((const uint8_t *)l5x)[i]) { nz5 = 1u; break; }
        for (i = 0; i < (uint32_t)sizeof(ul_voc_cfg); i++) if (((const uint8_t *)l5v)[i]) { nz5 = 1u; break; }
        uint32_t need5 = 8u + (uint32_t)sizeof(ul_xyz_cfg) + (uint32_t)sizeof(ul_voc_cfg);
        if (nz5 && pos + need5 + 8u <= cap) {
            static const uint8_t L5_MAG[4] = {'L', '5', 'X', 'V'};
            uint16_t szx = (uint16_t)sizeof(ul_xyz_cfg), szv = (uint16_t)sizeof(ul_voc_cfg);
            memcpy(b + pos, L5_MAG, 4u); pos += 4u;
            memcpy(b + pos, &szx, 2u); pos += 2u;
            memcpy(b + pos, &szv, 2u); pos += 2u;
            memcpy(b + pos, l5x, sizeof(ul_xyz_cfg)); pos += (uint32_t)sizeof(ul_xyz_cfg);
            memcpy(b + pos, l5v, sizeof(ul_voc_cfg)); pos += (uint32_t)sizeof(ul_voc_cfg);
        }
    }
    {
        const ul_ins2_cfg_t *l6 = proj_l6_has ? proj_l6_ins3 : ul_ins3;
        uint32_t nz6 = 0u;
        for (i = 0; i < NTRK; i++) if (l6[i].type) { nz6 = 1u; break; }
        if (nz6 && pos + 8u + (uint32_t)sizeof(ul_ins3) + 8u <= cap) {
            static const uint8_t L6_MAG[4] = {'L', '6', 'G', 'X'};
            uint16_t sz6 = (uint16_t)sizeof(ul_ins3), n16 = NTRK;
            memcpy(b + pos, L6_MAG, 4u); pos += 4u;
            memcpy(b + pos, &sz6, 2u); pos += 2u;
            memcpy(b + pos, &n16, 2u); pos += 2u;
            memcpy(b + pos, l6, sizeof(ul_ins3)); pos += (uint32_t)sizeof(ul_ins3);
        }
    }
    {
        ul_usr_proj_t l7_tmp[UL_USR_SMP_SLOTS];
        const ul_usr_proj_t *l7 = l7_tmp;
        uint32_t nz7 = 0u;
        if (proj_l7_has) {
            l7 = proj_l7_usr;
            for (i = 0u; i < UL_USR_SMP_SLOTS; i++)
                if (l7[i].active && l7[i].name[0]) { nz7 = 1u; break; }
        } else {
            memset(l7_tmp, 0, sizeof l7_tmp);
            for (i = 0u; i < UL_USR_SMP_SLOTS; i++) {
                if (ul_usr_meta[i].loaded && ul_usr_meta[i].name[0]) {
                    ul_usr_copy_name(l7_tmp[i].name, UL_USR_NAME_LEN, ul_usr_meta[i].name);
                    l7_tmp[i].root16  = ul_usr_meta[i].root16;
                    l7_tmp[i].loop_on = ul_usr_meta[i].loop_on;
                    l7_tmp[i].active  = 1u;
                    l7_tmp[i].loop_s  = ul_usr_meta[i].loop_s;
                    l7_tmp[i].loop_e  = ul_usr_meta[i].loop_e;
                    nz7 = 1u;
                } else if (ul_usr_pend[i].active && ul_usr_pend[i].name[0]) {
                    l7_tmp[i] = ul_usr_pend[i];
                    nz7 = 1u;
                }
            }
        }
        if (nz7 && pos + 8u + (uint32_t)sizeof(proj_l7_usr) + 8u <= cap) {
            static const uint8_t L7_MAG[4] = {'L', '7', 'U', 'S'};
            uint16_t sz7 = (uint16_t)sizeof(proj_l7_usr), n7 = UL_USR_SMP_SLOTS;
            memcpy(b + pos, L7_MAG, 4u); pos += 4u;
            memcpy(b + pos, &sz7, 2u); pos += 2u;
            memcpy(b + pos, &n7, 2u); pos += 2u;
            memcpy(b + pos, l7, sizeof(proj_l7_usr)); pos += (uint32_t)sizeof(proj_l7_usr);
        }
    }
    {
        const ul_arp_cfg_t *l8 = proj_l8_has ? proj_l8_arp : ul_arp_cfg;
        uint32_t nz8 = 0u;
        for (i = 0; i < (uint32_t)sizeof(proj_l8_arp); i++)
            if (((const uint8_t *)l8)[i]) { nz8 = 1u; break; }
        if (nz8 && pos + 8u + (uint32_t)sizeof(proj_l8_arp) + 8u <= cap) {
            static const uint8_t L8_MAG[4] = {'L', '8', 'A', 'R'};
            uint16_t sz8 = (uint16_t)sizeof(proj_l8_arp), n8 = NTRK;
            memcpy(b + pos, L8_MAG, 4u); pos += 4u;
            memcpy(b + pos, &sz8, 2u); pos += 2u;
            memcpy(b + pos, &n8, 2u); pos += 2u;
            memcpy(b + pos, l8, sizeof(proj_l8_arp)); pos += (uint32_t)sizeof(proj_l8_arp);
        }
    }
    {
        const ul_sing_cfg_t *l9 = proj_l9_has ? proj_l9_sing : ul_sing_cfg;
        uint32_t nz9 = 0u;
        for (i = 0; i < NTRK; i++) if (l9[i].text[0]) { nz9 = 1u; break; }
        if (nz9 && pos + 8u + (uint32_t)sizeof(proj_l9_sing) + 8u <= cap) {
            static const uint8_t L9_MAG[4] = {'L', '9', 'S', 'G'};
            uint16_t sz9 = (uint16_t)sizeof(proj_l9_sing), n9 = NTRK;
            memcpy(b + pos, L9_MAG, 4u); pos += 4u;
            memcpy(b + pos, &sz9, 2u); pos += 2u;
            memcpy(b + pos, &n9, 2u); pos += 2u;
            memcpy(b + pos, l9, sizeof(proj_l9_sing)); pos += (uint32_t)sizeof(proj_l9_sing);
        }
    }
    {
        const ul_h8_trk_t *lh = proj_l9_h8_has ? proj_l9_h8 : ul_h8_cfg;
        uint32_t nzh = 0u;
        for (i = 0; i < NTRK; i++) if (lh[i].active_custom || lh[i].op[0].level) { nzh = 1u; break; }
        if (nzh && pos + 8u + (uint32_t)sizeof(proj_l9_h8) + 8u <= cap) {
            static const uint8_t L9H_MAG[4] = {'L', '9', 'H', '8'};
            uint16_t szh = (uint16_t)sizeof(proj_l9_h8), nh = NTRK;
            memcpy(b + pos, L9H_MAG, 4u); pos += 4u;
            memcpy(b + pos, &szh, 2u); pos += 2u;
            memcpy(b + pos, &nh, 2u); pos += 2u;
            memcpy(b + pos, lh, sizeof(proj_l9_h8)); pos += (uint32_t)sizeof(proj_l9_h8);
        }
    }
    {
        const ul_lv_cfg_t *lv = proj_l45_has ? proj_l45_lv : ul_lv_cfg;
        uint32_t nz45 = 0u;
        for (i = 0u; i < (uint32_t)sizeof(proj_l45_lv); i++)
            if (((const uint8_t *)lv)[i]) { nz45 = 1u; break; }
        if (nz45 && pos + 8u + (uint32_t)sizeof(proj_l45_lv) + 8u <= cap) {
            static const uint8_t L45_MAG[4] = {'L', '4', '5', 'V'};
            uint16_t sz45 = (uint16_t)sizeof(proj_l45_lv), n45 = NTRK;
            memcpy(b + pos, L45_MAG, 4u); pos += 4u;
            memcpy(b + pos, &sz45, 2u); pos += 2u;
            memcpy(b + pos, &n45, 2u); pos += 2u;
            memcpy(b + pos, lv, sizeof(proj_l45_lv)); pos += (uint32_t)sizeof(proj_l45_lv);
        }
    }
    /* v5.36: FXRT (FX routing / width / 3-band EQ) */
    {
        const ul_fx_route_t *fr = proj_fxrt_has ? &proj_fxrt_buf : &ul_fx_route;
        uint32_t nz = 0u, sz = (uint32_t)sizeof(ul_fx_route_t);
        for (i = 0u; i < sz; i++) if (((const uint8_t *)fr)[i]) { nz = 1u; break; }
        if (nz && pos + 8u + sz + 8u <= cap) {
            static const uint8_t MAG[4] = {'F', 'X', 'R', 'T'};
            uint16_t sz16 = (uint16_t)sz, v16 = 1u;
            memcpy(b + pos, MAG, 4u); pos += 4u;
            memcpy(b + pos, &sz16, 2u); pos += 2u;
            memcpy(b + pos, &v16, 2u); pos += 2u;
            memcpy(b + pos, fr, sz); pos += sz;
        }
    }
    /* v5.36: ELPR (ENV Pro / Poly LFO / EnvFol Pro / MSEG Sync) */
    {
        uint32_t sz = (uint32_t)(sizeof(proj_elpr_env) + sizeof(proj_elpr_lfo) + sizeof(proj_elpr_ef) + sizeof(proj_elpr_msync));
        if (pos + 8u + sz + 8u <= cap) {
            static const uint8_t MAG[4] = {'E', 'L', 'P', 'R'};
            uint16_t sz16 = (uint16_t)sz, v16 = NTRK;
            const void *pe = proj_elpr_has ? (const void *)proj_elpr_env : (const void *)ul_env_pro;
            const void *pl = proj_elpr_has ? (const void *)proj_elpr_lfo : (const void *)ul_lfo_pro;
            const void *pf = proj_elpr_has ? (const void *)proj_elpr_ef  : (const void *)ul_envf_pro;
            const void *pm = proj_elpr_has ? (const void *)proj_elpr_msync : (const void *)ul_mseg_sync;
            memcpy(b + pos, MAG, 4u); pos += 4u;
            memcpy(b + pos, &sz16, 2u); pos += 2u;
            memcpy(b + pos, &v16, 2u); pos += 2u;
            memcpy(b + pos, pe, sizeof(proj_elpr_env)); pos += (uint32_t)sizeof(proj_elpr_env);
            memcpy(b + pos, pl, sizeof(proj_elpr_lfo)); pos += (uint32_t)sizeof(proj_elpr_lfo);
            memcpy(b + pos, pf, sizeof(proj_elpr_ef));  pos += (uint32_t)sizeof(proj_elpr_ef);
            memcpy(b + pos, pm, sizeof(proj_elpr_msync)); pos += (uint32_t)sizeof(proj_elpr_msync);
        }
    }
    /* v5.36: SMX4 (SMAT 40 via / key range / slew) */
    {
        uint32_t sz = (uint32_t)(sizeof(proj_smx_via) + sizeof(proj_smx_klo) + sizeof(proj_smx_khi) + sizeof(proj_smx_slew));
        if (pos + 8u + sz + 8u <= cap) {
            static const uint8_t MAG[4] = {'S', 'M', 'X', '4'};
            uint16_t sz16 = (uint16_t)sz, v16 = UL_SMAT_SLOTS;
            const void *pv = proj_smx_has ? (const void *)proj_smx_via  : (const void *)ul_smat_via;
            const void *pl = proj_smx_has ? (const void *)proj_smx_klo  : (const void *)ul_smat_key_lo;
            const void *ph = proj_smx_has ? (const void *)proj_smx_khi  : (const void *)ul_smat_key_hi;
            const void *ps = proj_smx_has ? (const void *)proj_smx_slew : (const void *)ul_smat_slew;
            memcpy(b + pos, MAG, 4u); pos += 4u;
            memcpy(b + pos, &sz16, 2u); pos += 2u;
            memcpy(b + pos, &v16, 2u); pos += 2u;
            memcpy(b + pos, pv, sizeof(proj_smx_via));  pos += (uint32_t)sizeof(proj_smx_via);
            memcpy(b + pos, pl, sizeof(proj_smx_klo));  pos += (uint32_t)sizeof(proj_smx_klo);
            memcpy(b + pos, ph, sizeof(proj_smx_khi));  pos += (uint32_t)sizeof(proj_smx_khi);
            memcpy(b + pos, ps, sizeof(proj_smx_slew)); pos += (uint32_t)sizeof(proj_smx_slew);
        }
    }
    /* v5.36: ARPS (ARP Pro v5.36 config + 8 snapshots per track) */
    {
        uint32_t sz = (uint32_t)(sizeof(proj_arps_cfg) + sizeof(proj_arps_snap));
        if (pos + 8u + sz + 8u <= cap) {
            static const uint8_t MAG[4] = {'A', 'R', 'P', 'S'};
            uint16_t sz16 = (uint16_t)sz, v16 = UL_ARP_SNAP_N;
            const void *pc = proj_arps_has ? (const void *)proj_arps_cfg  : (const void *)ul_arp_v536;
            const void *ps = proj_arps_has ? (const void *)proj_arps_snap : (const void *)ul_arp_snap;
            memcpy(b + pos, MAG, 4u); pos += 4u;
            memcpy(b + pos, &sz16, 2u); pos += 2u;
            memcpy(b + pos, &v16, 2u); pos += 2u;
            memcpy(b + pos, pc, sizeof(proj_arps_cfg));  pos += (uint32_t)sizeof(proj_arps_cfg);
            memcpy(b + pos, ps, sizeof(proj_arps_snap)); pos += (uint32_t)sizeof(proj_arps_snap);
        }
    }
#endif
    if (q->parts_ext_valid && pos + 8u + 4u <= cap) {
        static const uint8_t PT8_MAG[4] = {'P', 'T', '8', 'M'};
        memcpy(b + pos, PT8_MAG, 4u); pos += 4u;
        b[pos++] = q->parts_off;
        b[pos++] = q->parts_lyr;
        b[pos++] = q->parts_slo;
        b[pos++] = q->parts_shi;
    }
#endif
    pos = (pos + 3u) & ~3u;
    {
        uint32_t sz = pos + 4u;
        memcpy(b + 4, &sz, 4);
        sum = proj_hash(b, pos);
        memcpy(b + pos, &sum, 4);
    }
    return 1;
}

#if FELUCCA_UNLEASHED
typedef struct {
    ul_ins2_cfg_t ins2[4];
    uint8_t cmem[4][3];
    ul_p6_cfg_t p6[4];
    uint8_t fx_off, g3d, mknobs_off, rsv[7];
    ul_duell_trk_t duell[4];
    uint8_t bbd_on, bbd_hiss, rev_locut, warm_amt;
    uint8_t bass_mono, duck_src, duck_ch, duck_note;
    uint8_t dly_ev, lyr_xfade, parts_duel, mph_wild;
    uint8_t mph_smart_flags, duell_rsv[3];
    ul_fumi_trk_t fumi[4];
    uint8_t fumi_temper, fumi_depth_raw;
    int8_t  fumi_a4_off;
    uint8_t fumi_rsv;
    int8_t  fumi_user_cents[12];
    ul_skiff_trk_t sk[4];
    uint8_t sk_rec_feel, sk_usr_kit[8], sk_song_snd_on, sk_g_rsv[5];
} ul_proj_ext4_t;
#endif

static int proj_unpack_v11(project_t *q, const uint8_t *b, uint32_t len)
{
    uint32_t pos = 72u, t, i, magic, size, sum, np, f_ntrk, cmin, row_bytes;
    if (len < 76u || len > (uint32_t)sizeof(project_store_t)) return 0;
    memcpy(&magic, b, 4); memcpy(&size, b + 4, 4);
    if (magic != PROJ_MAGIC_V11 || size != len) return 0;
    memcpy(&sum, b + len - 4u, 4);
    if (sum != proj_hash(b, len - 4u)) return 0;
    np = b[65];
    if (np < 8u || np > P_COUNT) return 0;
    memset(q, 0, sizeof *q);
    q->magic = PROJ_MAGIC; q->size = sizeof *q;
    memcpy(q->g, b + 8, sizeof q->g);
    q->sel = b[62]; q->parts = b[63]; q->phys = b[64];
    f_ntrk = (q->parts == 4u || q->parts == 8u) ? (uint32_t)q->parts : 4u;
    cmin = (f_ntrk < NTRK) ? f_ntrk : NTRK;
    if (q->sel >= NTRK) q->sel = 0u;
    for (t = 0; t < f_ntrk; t++) {
        uint16_t used_n = 0;
        int16_t values[P_COUNT], def[P_COUNT];
        uint8_t eng, pre;
        if (pos + 4u + np * 2u > len - 4u) return 0;
        eng = b[pos++]; pre = b[pos++];
        if (eng >= NENGINES) return 0;
        eng = ul_engine_resolve_alias(eng);
        memcpy(&used_n, b + pos, 2); pos += 2u;
        if (used_n > NSTEP || pos + np * 2u + (uint32_t)used_n * 9u > len - 4u) return 0;
        memcpy(values, b + pos, np * 2u); pos += np * 2u;
        if (t < NTRK) {
            q->t[t].engine = eng;
            q->t[t].preset = pre;
            for (i = 0; i < P_COUNT; i++) def[i] = param_desc_of(eng, i)->def;
            params_by_count(q->t[t].p, values, np, def);
            for (i = 0; i < used_n; i++) {
                if (!proj_step_unpack(&q->t[t].step[i], b + pos)) return 0;
                pos += 9u;
            }
            for (; i < NSTEP; i++)
                q->t[t].step[i].time = ST_REST;
        } else {
            step_t dummy;
            for (i = 0; i < used_n; i++) {
                if (!proj_step_unpack(&dummy, b + pos)) return 0;
                pos += 9u;
            }
        }
    }
    for (t = f_ntrk; t < NTRK; t++) {
        q->t[t].engine = (uint8_t)trk_def_engine(t);
        q->t[t].preset = PROJ_DEF_SOUND;
        for (i = 0; i < P_COUNT; i++)
            q->t[t].p[i] = param_desc_of(q->t[t].engine, i)->def;
        for (i = 0; i < NSTEP; i++)
            q->t[t].step[i].time = ST_REST;
        memcpy(q->fm6[t], FM6_INIT, FM6_PACKED);
        q->mch[t] = 0u;
    }
    chain_defaults(&q->chain);
    if (pos + 1u > len - 4u) return 0;
    q->chain.count = b[pos++];
    row_bytes = f_ntrk + 1u;
    if (q->chain.count > CHAIN_ROWS || pos + (uint32_t)q->chain.count * row_bytes > len - 4u) return 0;
    for (i = 0; i < q->chain.count; i++) {
        uint32_t s;
        for (s = 0; s < cmin; s++)
            q->chain.row[i].slot[s] = b[pos + s];
        for (; s < NTRK; s++)
            q->chain.row[i].slot[s] = CHAIN_SILENT;
        q->chain.row[i].repeat = b[pos + f_ntrk];
        pos += row_bytes;
    }
    if (pos + 4u > len - 4u) return 0;
    memcpy(&q->motion.count, b + pos, 2); pos += 2u;
    q->motion.on = b[pos++];
    q->motion.rsv = b[pos++];
    if (q->motion.count > MOTION_MAX || pos + (uint32_t)q->motion.count * (uint32_t)sizeof(motion_event_t) > len - 4u) return 0;
    if (q->motion.count) {
        memcpy(q->motion.event, b + pos, q->motion.count * sizeof(motion_event_t));
        pos += q->motion.count * (uint32_t)sizeof(motion_event_t);
    }
    if (!chain_valid(&q->chain) || !motion_valid(&q->motion)) return 0;
    if (pos + f_ntrk * FM6_PACKED + f_ntrk + PROJ_NAME_LEN > len - 4u) return 0;
    memcpy(q->fm6, b + pos, cmin * FM6_PACKED); pos += f_ntrk * FM6_PACKED;
    memcpy(q->mch, b + pos, cmin); pos += f_ntrk;
    {
        char n[PROJ_NAME_LEN + 1u];
        memcpy(q->name, n, proj_name_get(n, b + pos));
        pos += PROJ_NAME_LEN;
    }
    {
        uint32_t rem = len - 4u - pos;
#if FELUCCA_UNLEASHED && !defined(PROJ_HOST)
        proj_tess_has = 0u;
        memset(&proj_tess_buf, 0, sizeof proj_tess_buf);
        memset(proj_tess_acc, 0, sizeof proj_tess_acc);
        proj_smat_has = 0u;
        memset(proj_smat_buf, 0, sizeof proj_smat_buf);
        memset(proj_smat_opq, 0, sizeof proj_smat_opq);
        memset(&proj_smat_mpe, 0, sizeof proj_smat_mpe);
        proj_ar_has = 0u;
        memset(proj_ar_buf, 0, sizeof proj_ar_buf);
        proj_l3_has = 0u;
        memset(proj_l3_shp, 0, sizeof proj_l3_shp);
        memset(proj_l3_mseg, 0, sizeof proj_l3_mseg);
        memset(proj_l3_mlcfg, 0, sizeof proj_l3_mlcfg);
        memset(proj_l3_mlval, 0, sizeof proj_l3_mlval);
        memset(proj_l3_spice, 0, sizeof proj_l3_spice);
        proj_l4_has = 0u;
        memset(proj_l4_buf, 0, sizeof proj_l4_buf);
        proj_l5_has = 0u;
        memset(proj_l5_xyz, 0, sizeof proj_l5_xyz);
        memset(proj_l5_voc, 0, sizeof proj_l5_voc);
        proj_l6_has = 0u;
        memset(proj_l6_ins3, 0, sizeof proj_l6_ins3);
        proj_l7_has = 0u;
        memset(proj_l7_usr, 0, sizeof proj_l7_usr);
        proj_l8_has = 0u;
        memset(proj_l8_arp, 0, sizeof proj_l8_arp);
        proj_l9_has = 0u;
        memset(proj_l9_sing, 0, sizeof proj_l9_sing);
        proj_l9_h8_has = 0u;
        memset(proj_l9_h8, 0, sizeof proj_l9_h8);
        proj_l45_has = 0u;
        memset(proj_l45_lv, 0, sizeof proj_l45_lv);
        proj_fxrt_has = 0u;
        memset(&proj_fxrt_buf, 0, sizeof proj_fxrt_buf);
        proj_elpr_has = 0u;
        memset(proj_elpr_env, 0, sizeof proj_elpr_env);
        memset(proj_elpr_lfo, 0, sizeof proj_elpr_lfo);
        memset(proj_elpr_ef, 0, sizeof proj_elpr_ef);
        memset(proj_elpr_msync, 0, sizeof proj_elpr_msync);
        proj_smx_has = 0u;
        memset(proj_smx_via, 0, sizeof proj_smx_via);
        memset(proj_smx_klo, 0, sizeof proj_smx_klo);
        memset(proj_smx_khi, 0, sizeof proj_smx_khi);
        memset(proj_smx_slew, 0, sizeof proj_smx_slew);
        proj_arps_has = 0u;
        memset(proj_arps_cfg, 0, sizeof proj_arps_cfg);
        memset(proj_arps_snap, 0, sizeof proj_arps_snap);
#endif
        if (rem) {
            uint32_t ext_sz = (f_ntrk == NTRK) ? (uint32_t)sizeof q->ext
                                               : ((f_ntrk == 4u) ? (uint32_t)sizeof(ul_proj_ext4_t) : rem);
            if (f_ntrk == NTRK) {
                uint32_t cp = rem < (uint32_t)sizeof q->ext ? rem : (uint32_t)sizeof q->ext;
                memcpy(&q->ext, b + pos, cp);
            }
#if FELUCCA_UNLEASHED
            else if (f_ntrk == 4u && rem >= sizeof(ul_proj_ext4_t)) {
                ul_proj_ext4_t e4;
                memcpy(&e4, b + pos, sizeof e4);
                memcpy(q->ext.ins2, e4.ins2, sizeof e4.ins2);
                memcpy(q->ext.cmem, e4.cmem, sizeof e4.cmem);
                memcpy(q->ext.p6, e4.p6, sizeof e4.p6);
                q->ext.fx_off = e4.fx_off;
                q->ext.g3d = e4.g3d;
                q->ext.mknobs_off = e4.mknobs_off;
                memcpy(q->ext.rsv, e4.rsv, sizeof e4.rsv);
                memcpy(q->ext.duell, e4.duell, sizeof e4.duell);
                q->ext.bbd_on = e4.bbd_on; q->ext.bbd_hiss = e4.bbd_hiss;
                q->ext.rev_locut = e4.rev_locut; q->ext.warm_amt = e4.warm_amt;
                q->ext.bass_mono = e4.bass_mono; q->ext.duck_src = e4.duck_src;
                q->ext.duck_ch = e4.duck_ch; q->ext.duck_note = e4.duck_note;
                q->ext.dly_ev = e4.dly_ev; q->ext.lyr_xfade = e4.lyr_xfade;
                q->ext.parts_duel = e4.parts_duel; q->ext.mph_wild = e4.mph_wild;
                q->ext.mph_smart_flags = e4.mph_smart_flags;
                memcpy(q->ext.duell_rsv, e4.duell_rsv, sizeof e4.duell_rsv);
                memcpy(q->ext.fumi, e4.fumi, sizeof e4.fumi);
                q->ext.fumi_temper = e4.fumi_temper;
                q->ext.fumi_depth_raw = e4.fumi_depth_raw;
                q->ext.fumi_a4_off = e4.fumi_a4_off;
                q->ext.fumi_rsv = e4.fumi_rsv;
                memcpy(q->ext.fumi_user_cents, e4.fumi_user_cents, sizeof e4.fumi_user_cents);
                memcpy(q->ext.sk, e4.sk, sizeof e4.sk);
                q->ext.sk_rec_feel = e4.sk_rec_feel;
                memcpy(q->ext.sk_usr_kit, e4.sk_usr_kit, sizeof e4.sk_usr_kit);
                q->ext.sk_song_snd_on = e4.sk_song_snd_on;
                memcpy(q->ext.sk_g_rsv, e4.sk_g_rsv, sizeof e4.sk_g_rsv);
            }
#endif
#if FELUCCA_UNLEASHED
            if (rem >= ext_sz + 6u) {
                uint32_t sp = pos + ext_sz;
                uint32_t end = len - 4u;
                if (sp + 6u <= end && b[sp] == 'S' && b[sp + 1] == 'K' && b[sp + 2] == 'I' && b[sp + 3] == 'F') {
                    uint16_t sk_flags = 0u;
                    sp += 4u;
                    memcpy(&sk_flags, b + sp, 2u); sp += 2u;
                    if ((sk_flags & 1u) && sp + 2u <= end) {
                        uint16_t sc = 0u, k;
                        memcpy(&sc, b + sp, 2u); sp += 2u;
                        for (k = 0; k < sc && sp + 4u <= end; k++) {
                            uint16_t idx = 0u, val = 0u;
                            memcpy(&idx, b + sp, 2u); sp += 2u;
                            memcpy(&val, b + sp, 2u); sp += 2u;
                            uint32_t ti = idx >> 10, si = idx & 1023u;
                            if (ti < NTRK && si < NSTEP) q->sk_step[ti][si] = val;
                        }
                    } else if ((sk_flags & 2u) && sp + (uint32_t)sizeof(uint16_t) * NTRK <= end) {
                        uint16_t max_u[NTRK];
                        uint32_t have = 0u, buf24 = 0u;
                        memcpy(max_u, b + sp, sizeof max_u); sp += (uint32_t)sizeof max_u;
                        for (t = 0; t < NTRK; t++) {
                            uint16_t u = max_u[t] <= NSTEP ? max_u[t] : (uint16_t)NSTEP;
                            for (i = 0; i < u; i++) {
                                if (!have) {
                                    if (sp + 3u > end) break;
                                    buf24 = (uint32_t)b[sp] | ((uint32_t)b[sp + 1] << 8) | ((uint32_t)b[sp + 2] << 16);
                                    sp += 3u;
                                    q->sk_step[t][i] = (uint16_t)(buf24 & 0x0FFFu);
                                    have = 1u;
                                } else {
                                    q->sk_step[t][i] = (uint16_t)((buf24 >> 12) & 0x0FFFu);
                                    have = 0u;
                                }
                            }
                        }
                    }
                    if ((sk_flags & 4u) && sp + 2u <= end) {
                        uint16_t ssc = 0u, k;
                        memcpy(&ssc, b + sp, 2u); sp += 2u;
                        for (k = 0; k < ssc && sp + 4u <= end; k++) {
                            uint8_t r = b[sp++], ti = b[sp++], eng = b[sp++], pre = b[sp++];
                            if (r < CHAIN_ROWS && ti < NTRK && eng < NENGINES) {
                                q->sk_song_snd[r][ti].on = 1u;
                                q->sk_song_snd[r][ti].engine = ul_engine_resolve_alias(eng);
                                q->sk_song_snd[r][ti].preset = pre;
                            }
                        }
                    }
                }
#if !defined(PROJ_HOST)
                if (sp + 8u <= end && b[sp] == 'T' && b[sp + 1] == 'E' && b[sp + 2] == 'S' && b[sp + 3] == 'S') {
                    uint16_t sz16 = 0u, ac16 = 0u, k;
                    sp += 4u;
                    memcpy(&sz16, b + sp, 2u); sp += 2u;
                    memcpy(&ac16, b + sp, 2u); sp += 2u;
                    if (sp + sz16 <= end) {
                        uint32_t tcp = sz16 < (uint32_t)sizeof(ts_cfg_t) ? sz16 : (uint32_t)sizeof(ts_cfg_t);
                        memcpy(&proj_tess_buf, b + sp, tcp);
                        sp += sz16;
                        for (k = 0; k < ac16 && sp + 3u <= end; k++) {
                            uint16_t idx16 = 0u;
                            memcpy(&idx16, b + sp, 2u); sp += 2u;
                            int8_t av = (int8_t)b[sp++];
                            uint32_t ti = idx16 >> 10, si = idx16 & 1023u;
                            if (ti < NTRK && si < NSTEP) proj_tess_acc[ti][si] = av;
                        }
                        proj_tess_has = 1u;
                    }
                }
                if (sp + 8u <= end && b[sp] == 'S' && b[sp + 1] == 'M' && b[sp + 2] == 'A' && b[sp + 3] == 'T') {
                    uint16_t sz16 = 0u, sc16 = 0u, k;
                    sp += 4u;
                    memcpy(&sz16, b + sp, 2u); sp += 2u;
                    memcpy(&sc16, b + sp, 2u); sp += 2u;
                    if (sp + sz16 <= end) {
                        uint32_t opq_cp = sz16 < (uint32_t)sizeof(proj_smat_opq) ? sz16 : (uint32_t)sizeof(proj_smat_opq);
                        memcpy(proj_smat_opq, b + sp, opq_cp);
                        if (sz16 > (uint32_t)sizeof(proj_smat_opq)) {
                            uint32_t mpe_rem = sz16 - (uint32_t)sizeof(proj_smat_opq);
                            uint32_t mpe_cp = mpe_rem < (uint32_t)sizeof(proj_smat_mpe) ? mpe_rem : (uint32_t)sizeof(proj_smat_mpe);
                            memcpy(&proj_smat_mpe, b + sp + sizeof(proj_smat_opq), mpe_cp);
                        }
                        sp += sz16;
                        for (k = 0; k < sc16 && sp + 2u + (uint32_t)sizeof(ul_smod_slot_t) <= end; k++) {
                            uint8_t ti = b[sp++], si = b[sp++];
                            ul_smod_slot_t tmp;
                            memcpy(&tmp, b + sp, sizeof(ul_smod_slot_t));
                            sp += (uint32_t)sizeof(ul_smod_slot_t);
                            if (ti < NTRK && si < UL_SMAT_SLOTS) proj_smat_buf[ti][si] = tmp;
                        }
                        proj_smat_has = 1u;
                    }
                }
                if (sp + 8u <= end && b[sp] == 'L' && b[sp + 1] == '2' && b[sp + 2] == 'A' && b[sp + 3] == 'R') {
                    uint16_t sz16 = 0u, n16 = 0u;
                    sp += 4u;
                    memcpy(&sz16, b + sp, 2u); sp += 2u;
                    memcpy(&n16, b + sp, 2u); sp += 2u;
                    if (sp + sz16 <= end) {
                        uint32_t cp_ar = sz16 < (uint32_t)sizeof(proj_ar_buf) ? sz16 : (uint32_t)sizeof(proj_ar_buf);
                        memcpy(proj_ar_buf, b + sp, cp_ar);
                        sp += sz16;
                        proj_ar_has = 1u;
                    }
                    (void)n16;
                }
                if (sp + 8u <= end && b[sp] == 'L' && b[sp + 1] == '3' && b[sp + 2] == 'M' && b[sp + 3] == 'S') {
                    uint16_t l3f = 0u, ml_cnt = 0u;
                    sp += 4u;
                    memcpy(&l3f, b + sp, 2u); sp += 2u;
                    memcpy(&ml_cnt, b + sp, 2u); sp += 2u;
                    if ((l3f & 1u) && sp + (uint32_t)sizeof(proj_l3_shp) <= end) {
                        memcpy(proj_l3_shp, b + sp, sizeof(proj_l3_shp)); sp += (uint32_t)sizeof(proj_l3_shp);
                    }
                    if ((l3f & 2u) && sp + (uint32_t)sizeof(proj_l3_mseg) <= end) {
                        memcpy(proj_l3_mseg, b + sp, sizeof(proj_l3_mseg)); sp += (uint32_t)sizeof(proj_l3_mseg);
                    }
                    if ((l3f & 4u) && sp + (uint32_t)sizeof(proj_l3_mlcfg) <= end) {
                        memcpy(proj_l3_mlcfg, b + sp, sizeof(proj_l3_mlcfg)); sp += (uint32_t)sizeof(proj_l3_mlcfg);
                    }
                    if ((l3f & 8u) && sp + (uint32_t)sizeof(proj_l3_spice) <= end) {
                        memcpy(proj_l3_spice, b + sp, sizeof(proj_l3_spice)); sp += (uint32_t)sizeof(proj_l3_spice);
                    }
                    if (l3f & 16u) {
                        uint16_t mi;
                        for (mi = 0u; mi < ml_cnt && sp + 3u <= end; mi++) {
                            uint16_t k16 = 0u;
                            int8_t mv;
                            memcpy(&k16, b + sp, 2u); sp += 2u;
                            mv = (int8_t)b[sp++];
                            uint32_t tt, ll, ss;
                            if (l3f & 32u) {
                                tt = (k16 >> 12) & 7u; ll = (k16 >> 10) & 3u; ss = k16 & 1023u;
                            } else {
                                tt = (k16 >> 11) & 7u; ll = (k16 >> 9) & 3u; ss = k16 & 511u;
                            }
                            if (tt < NTRK && ll < UL_MLANES && ss < NSTEP) proj_l3_mlval[tt][ll][ss] = mv;
                        }
                    }
                    proj_l3_has = 1u;
                }
                if (sp + 8u <= end && b[sp] == 'L' && b[sp + 1] == '4' && b[sp + 2] == 'D' && b[sp + 3] == 'U') {
                    uint16_t sz16 = 0u, n16 = 0u;
                    sp += 4u;
                    memcpy(&sz16, b + sp, 2u); sp += 2u;
                    memcpy(&n16, b + sp, 2u); sp += 2u;
                    if (sp + sz16 <= end) {
                        uint32_t cp_l4 = sz16 < (uint32_t)sizeof(proj_l4_buf) ? sz16 : (uint32_t)sizeof(proj_l4_buf);
                        memcpy(proj_l4_buf, b + sp, cp_l4);
                        sp += sz16;
                        proj_l4_has = 1u;
                    }
                    (void)n16;
                }
                if (sp + 8u <= end && b[sp] == 'L' && b[sp + 1] == '5' && b[sp + 2] == 'X' && b[sp + 3] == 'V') {
                    uint16_t szx = 0u, szv = 0u;
                    sp += 4u;
                    memcpy(&szx, b + sp, 2u); sp += 2u;
                    memcpy(&szv, b + sp, 2u); sp += 2u;
                    if (sp + szx + szv <= end) {
                        uint32_t cpx = szx < (uint32_t)sizeof(proj_l5_xyz) ? szx : (uint32_t)sizeof(proj_l5_xyz);
                        uint32_t cpv = szv < (uint32_t)sizeof(proj_l5_voc) ? szv : (uint32_t)sizeof(proj_l5_voc);
                        memcpy(proj_l5_xyz, b + sp, cpx); sp += szx;
                        memcpy(proj_l5_voc, b + sp, cpv); sp += szv;
                        proj_l5_has = 1u;
                    }
                }
                if (sp + 8u <= end && b[sp] == 'L' && b[sp + 1] == '6' && b[sp + 2] == 'G' && b[sp + 3] == 'X') {
                    uint16_t sz6 = 0u, n16 = 0u;
                    sp += 4u;
                    memcpy(&sz6, b + sp, 2u); sp += 2u;
                    memcpy(&n16, b + sp, 2u); sp += 2u;
                    if (sp + sz6 <= end) {
                        uint32_t cp6 = sz6 < (uint32_t)sizeof(proj_l6_ins3) ? sz6 : (uint32_t)sizeof(proj_l6_ins3);
                        memcpy(proj_l6_ins3, b + sp, cp6);
                        sp += sz6;
                        proj_l6_has = 1u;
                    }
                    (void)n16;
                }
                if (sp + 8u <= end && b[sp] == 'L' && b[sp + 1] == '7' && b[sp + 2] == 'U' && b[sp + 3] == 'S') {
                    uint16_t sz7 = 0u, n7 = 0u;
                    memcpy(&sz7, b + sp + 4u, 2u);
                    memcpy(&n7, b + sp + 6u, 2u);
                    sp += 8u;
                    if (sp + sz7 <= end) {
                        uint32_t cp7 = sz7 < (uint32_t)sizeof(proj_l7_usr) ? sz7 : (uint32_t)sizeof(proj_l7_usr);
                        memcpy(proj_l7_usr, b + sp, cp7);
                        sp += sz7;
                        proj_l7_has = 1u;
                    }
                    (void)n7;
                }
                if (sp + 8u <= end && b[sp] == 'L' && b[sp + 1] == '8' && b[sp + 2] == 'A' && b[sp + 3] == 'R') {
                    uint16_t sz8 = 0u, n8 = 0u;
                    memcpy(&sz8, b + sp + 4u, 2u);
                    memcpy(&n8, b + sp + 6u, 2u);
                    sp += 8u;
                    if (sp + sz8 <= end) {
                        uint32_t cp8 = sz8 < (uint32_t)sizeof(proj_l8_arp) ? sz8 : (uint32_t)sizeof(proj_l8_arp);
                        memcpy(proj_l8_arp, b + sp, cp8);
                        sp += sz8;
                        proj_l8_has = 1u;
                    }
                    (void)n8;
                }
                if (sp + 8u <= end && b[sp] == 'L' && b[sp + 1] == '9' && b[sp + 2] == 'S' && b[sp + 3] == 'G') {
                    uint16_t sz9 = 0u, n9 = 0u;
                    memcpy(&sz9, b + sp + 4u, 2u);
                    memcpy(&n9, b + sp + 6u, 2u);
                    sp += 8u;
                    if (sp + sz9 <= end) {
                        uint32_t cp9 = sz9 < (uint32_t)sizeof(proj_l9_sing) ? sz9 : (uint32_t)sizeof(proj_l9_sing);
                        memcpy(proj_l9_sing, b + sp, cp9);
                        sp += sz9;
                        proj_l9_has = 1u;
                    }
                    (void)n9;
                }
                if (sp + 8u <= end && b[sp] == 'L' && b[sp + 1] == '9' && b[sp + 2] == 'H' && b[sp + 3] == '8') {
                    uint16_t szh = 0u, nh = 0u;
                    memcpy(&szh, b + sp + 4u, 2u);
                    memcpy(&nh, b + sp + 6u, 2u);
                    sp += 8u;
                    if (sp + szh <= end) {
                        uint32_t cph = szh < (uint32_t)sizeof(proj_l9_h8) ? szh : (uint32_t)sizeof(proj_l9_h8);
                        memcpy(proj_l9_h8, b + sp, cph);
                        sp += szh;
                        proj_l9_h8_has = 1u;
                    }
                    (void)nh;
                }
                if (sp + 8u <= end && b[sp] == 'L' && b[sp + 1] == '4' && b[sp + 2] == '5' && b[sp + 3] == 'V') {
                    uint16_t sz45 = 0u, n45 = 0u;
                    memcpy(&sz45, b + sp + 4u, 2u);
                    memcpy(&n45, b + sp + 6u, 2u);
                    sp += 8u;
                    if (sp + sz45 <= end) {
                        uint32_t cp45 = sz45 < (uint32_t)sizeof(proj_l45_lv) ? sz45 : (uint32_t)sizeof(proj_l45_lv);
                        memcpy(proj_l45_lv, b + sp, cp45);
                        sp += sz45;
                        proj_l45_has = 1u;
                    }
                    (void)n45;
                }
                if (sp + 8u <= end && b[sp] == 'F' && b[sp + 1] == 'X' && b[sp + 2] == 'R' && b[sp + 3] == 'T') {
                    uint16_t szf = 0u, vf = 0u;
                    memcpy(&szf, b + sp + 4u, 2u);
                    memcpy(&vf, b + sp + 6u, 2u);
                    sp += 8u;
                    if (sp + szf <= end) {
                        uint32_t cpf = szf < (uint32_t)sizeof(proj_fxrt_buf) ? szf : (uint32_t)sizeof(proj_fxrt_buf);
                        memcpy(&proj_fxrt_buf, b + sp, cpf);
                        sp += szf;
                        proj_fxrt_has = 1u;
                    }
                    (void)vf;
                }
                if (sp + 8u <= end && b[sp] == 'E' && b[sp + 1] == 'L' && b[sp + 2] == 'P' && b[sp + 3] == 'R') {
                    uint16_t sze = 0u, ve = 0u;
                    uint32_t want = (uint32_t)(sizeof(proj_elpr_env) + sizeof(proj_elpr_lfo) + sizeof(proj_elpr_ef) + sizeof(proj_elpr_msync));
                    memcpy(&sze, b + sp + 4u, 2u);
                    memcpy(&ve, b + sp + 6u, 2u);
                    sp += 8u;
                    if (sp + sze <= end) {
                        if (sze == want) {
                            memcpy(proj_elpr_env, b + sp, sizeof(proj_elpr_env));
                            memcpy(proj_elpr_lfo, b + sp + sizeof(proj_elpr_env), sizeof(proj_elpr_lfo));
                            memcpy(proj_elpr_ef,  b + sp + sizeof(proj_elpr_env) + sizeof(proj_elpr_lfo), sizeof(proj_elpr_ef));
                            memcpy(proj_elpr_msync, b + sp + sizeof(proj_elpr_env) + sizeof(proj_elpr_lfo) + sizeof(proj_elpr_ef), sizeof(proj_elpr_msync));
                            proj_elpr_has = 1u;
                        }
                        sp += sze;
                    }
                    (void)ve;
                }
                if (sp + 8u <= end && b[sp] == 'S' && b[sp + 1] == 'M' && b[sp + 2] == 'X' && b[sp + 3] == '4') {
                    uint16_t szx = 0u, vx = 0u;
                    uint32_t want = (uint32_t)(sizeof(proj_smx_via) + sizeof(proj_smx_klo) + sizeof(proj_smx_khi) + sizeof(proj_smx_slew));
                    memcpy(&szx, b + sp + 4u, 2u);
                    memcpy(&vx, b + sp + 6u, 2u);
                    sp += 8u;
                    if (sp + szx <= end) {
                        if (szx == want) {
                            memcpy(proj_smx_via,  b + sp, sizeof(proj_smx_via));
                            memcpy(proj_smx_klo,  b + sp + sizeof(proj_smx_via), sizeof(proj_smx_klo));
                            memcpy(proj_smx_khi,  b + sp + sizeof(proj_smx_via) + sizeof(proj_smx_klo), sizeof(proj_smx_khi));
                            memcpy(proj_smx_slew, b + sp + sizeof(proj_smx_via) + sizeof(proj_smx_klo) + sizeof(proj_smx_khi), sizeof(proj_smx_slew));
                            proj_smx_has = 1u;
                        }
                        sp += szx;
                    }
                    (void)vx;
                }
                if (sp + 8u <= end && b[sp] == 'A' && b[sp + 1] == 'R' && b[sp + 2] == 'P' && b[sp + 3] == 'S') {
                    uint16_t sza = 0u, va = 0u;
                    uint32_t want = (uint32_t)(sizeof(proj_arps_cfg) + sizeof(proj_arps_snap));
                    memcpy(&sza, b + sp + 4u, 2u);
                    memcpy(&va, b + sp + 6u, 2u);
                    sp += 8u;
                    if (sp + sza <= end) {
                        if (sza == want) {
                            memcpy(proj_arps_cfg,  b + sp, sizeof(proj_arps_cfg));
                            memcpy(proj_arps_snap, b + sp + sizeof(proj_arps_cfg), sizeof(proj_arps_snap));
                            proj_arps_has = 1u;
                        }
                        sp += sza;
                    }
                    (void)va;
                }
#endif
                if (sp + 8u <= end && b[sp] == 'P' && b[sp + 1] == 'T' && b[sp + 2] == '8' && b[sp + 3] == 'M') {
                    q->parts_off = b[sp + 4u];
                    q->parts_lyr = b[sp + 5u];
                    q->parts_slo = b[sp + 6u];
                    q->parts_shi = b[sp + 7u];
                    q->parts_ext_valid = 1u;
                    sp += 8u;
                }
            }
#endif
        }
        if (!q->parts_ext_valid && (b[71] & 1u) && f_ntrk >= 8u) {
            uint16_t raw = (uint16_t)q->g[G_ENGGO];
            q->parts_off = b[70];
            q->parts_lyr = (uint8_t)(raw ? ((raw >> 4) & 0x0Fu) : 0x03u);
            q->parts_slo = (uint8_t)(raw ? ((raw >> 8) & 0x0Fu) : 0x01u);
            q->parts_shi = (uint8_t)(raw ? ((raw >> 12) & 0x0Fu) : 0x02u);
            q->parts_ext_valid = 1u;
        }
    }
    q->sum = proj_sum(q);
    proj_drums_to_part(q);
    proj_phys(q);
    return 1;
}
#else
static int proj_pack(project_store_t *out, const project_t *q)
{
    uint8_t *b = out->raw; uint32_t pos = 68u, t, i; uint32_t magic = PROJ_MAGIC, size = PROJ_STORE_SIZE, sum;
    for (t = 0; t < NTRK; t++)
        for (i = 0; i < FM6_PACKED; i++)
            if (q->fm6[t][i] > 127u) return 0;
    if (!chain_valid(&q->chain) || !motion_valid(&q->motion) || P_COUNT > 127u) return 0;
    memset(out, 0, sizeof *out); memcpy(b, &magic, 4); memcpy(b + 4, &size, 4);
    memcpy(b + 8, q->g, sizeof q->g); b[62] = q->sel; b[63] = q->parts; b[64] = q->phys; b[66] = P_COUNT;
    for (t = 0; t < NTRK; t++) {
        for (i = 0; i < P_COUNT; i++) {
            if (q->t[t].p[i] < -64 || q->t[t].p[i] > 127) return 0;
            b[pos++] = (uint8_t)(q->t[t].p[i] + 64);
        }
        b[pos++] = q->t[t].engine; b[pos++] = q->t[t].preset;
        for (i = 0; i < NSTEP; i++) {
            const step_t *s = &q->t[t].step[i];
            uint32_t r = (step_ratchet(s) - 1u) & 3u;   /* RATCH: bit 7 of the velocity and chance bytes (see the top) */
            uint32_t sv = step_vel(s);
            uint32_t nd = (uint32_t)step_nudge(s) & 15u;   /* NUDGE (FUN10): bit j in bit 7 of note j */
            if (s->n > 4u || s->time > ST_REST || (s->flags & ~(3u | SF_RATCH | SF_NUDGE)) || s->probability >= COND_FIRST + NCOND)
                return 0;
            for (uint32_t j = 0; j < 4u; j++)           /* what proj_unpack checks, so a saved project always loads: */
                b[pos++] = (uint8_t)((s->note[j] > 127u ? 127u : s->note[j]) | (nd >> j & 1u) << 7);
            b[pos++] = (uint8_t)(s->n | s->time << 3 | (s->flags & 3u) << 5);
            b[pos++] = (uint8_t)((sv > 127u ? 127u : sv) | (r & 1u) << 7); b[pos++] = s->hit;
            b[pos++] = s->acc & s->hit;
            b[pos++] = (uint8_t)(s->probability | (r >> 1) << 7);
        }
    }
    if (pos + sizeof q->chain + sizeof q->motion > PROJ_MIDI_OFF) return 0;
    memcpy(b + pos, &q->chain, sizeof q->chain); pos += sizeof q->chain;
    memcpy(b + pos, &q->motion, sizeof q->motion);
    proj_midi_pack(b, q);
    memcpy(b + PROJ_FM6_OFF, q->fm6, sizeof q->fm6);
    {   /* the name (0-padded; stops at the first 0) */
        char n[PROJ_NAME_LEN + 1u];
        memcpy(b + PROJ_NAME_OFF, n, proj_name_get(n, (const uint8_t *)q->name));
    }
    sum = proj_hash(b, PROJ_STORE_SIZE - 4u); memcpy(b + PROJ_STORE_SIZE - 4u, &sum, 4);
    return 1;
}
#endif
/* the motion of a FUN7 / FUN8 written with np parameters (np < P_COUNT) -> today's ids */
static int proj_motion_ids(motion_store_t *m, uint32_t np)
{
    uint32_t i;
    for (i = 0; i < m->count && i < MOTION_MAX; i++) {
        uint32_t id = MOTION_ID(&m->event[i]);
        if (id >= np) return 0;
        if (np < P_COUNT && id >= np - 8u)
            m->event[i].param = (uint16_t)((m->event[i].param & MOTION_LOCK) | (id + P_COUNT - np));
    }
    return 1;
}
/* the motion block of a FUN7 / FUN8 / FUN9 (PROJ_MOTION_V9 bytes at b: count, on, 2 reserved, 64 x (place, id, i16
 * value LE)) -> m */
static int proj_motion_v9(motion_store_t *m, const uint8_t *b)
{
    uint32_t i;
    memset(m, 0, sizeof *m);
    if (b[0] > 64u)
        return 0;
    m->count = b[0];
    m->on = b[1];
    for (i = 0; i < m->count; i++) {
        const uint8_t *e = b + 4u + 4u * i;
        int32_t v = (int16_t)(e[2] | e[3] << 8);
        if (v < -64 || v > 127)
            return 0;
        m->event[i].place = MOTION_PLACE(e[0] >> 6, e[0] & 63u);
        m->event[i].param = (uint16_t)((e[1] & 0x7Fu) | ((e[1] & 0x80u) ? MOTION_LOCK : 0u));
        m->event[i].value = (int16_t)v;
    }
    return 1;
}
/* FUN10 motion block (388 bytes: count, on, rsv[2], 128 x 3-byte records) */
static int proj_motion_v10(motion_store_t *m, const uint8_t *b)
{
    uint32_t i;
    memset(m, 0, sizeof *m);
    if (b[0] > 128u)
        return 0;
    m->count = b[0];
    m->on = b[1];
    for (i = 0; i < m->count; i++) {
        const uint8_t *e = b + 4u + 3u * i;
        int8_t v = (int8_t)e[2];
        if (v < -64 || v > 127)
            return 0;
        m->event[i].place = MOTION_PLACE(e[0] >> 6, e[0] & 63u);
        m->event[i].param = (uint16_t)((e[1] & 0x7Fu) | ((e[1] & 0x80u) ? MOTION_LOCK : 0u));
        m->event[i].value = v;
    }
    return 1;
}
/* a stored FUN10 (st = PROJ_STORE_SIZE), FUN9 (PROJ_STORE_V9), FUN8 (PROJ_STORE_V8) or FUN7 (PROJ_STORE_V7) */
static int proj_unpack(project_t *q, const uint8_t *b, uint32_t st)
{
    uint32_t pos = 68u, t, i, magic, size, sum, np = b[66], v7 = st == PROJ_STORE_V7, v10 = st == PROJ_STORE_SIZE;
    uint32_t name_off = st - 4u - PROJ_NAME_LEN, end = v7 ? name_off : name_off - 4u * FM6_PACKED;
    uint32_t mot = v10 ? PROJ_MOTION_V10 : PROJ_MOTION_V9, chn = v10 ? PROJ_CHAIN_V10 : sizeof(chain_v9_t);
    memcpy(&magic, b, 4); memcpy(&size, b + 4, 4); memcpy(&sum, b + st - 4u, 4);
    if (magic != (v7 ? PROJ_MAGIC_V7 : st == PROJ_STORE_V8 ? PROJ_MAGIC_V8 : st == PROJ_STORE_V9 ? PROJ_MAGIC_V9 : PROJ_MAGIC) ||
        size != st || sum != proj_hash(b, st - 4u) ||
        np < 8u || np > P_COUNT || 68u + 4u * (np + 2u + PROJ_NSTEP_V10 * 9u) + chn + mot > end)
        return 0;
    memset(q, 0, sizeof *q); q->magic = PROJ_MAGIC; q->size = sizeof *q;
    memcpy(q->g, b + 8, sizeof q->g); q->sel = b[62]; q->parts = b[63]; q->phys = b[64];
    if (q->sel >= NTRK) q->sel = 0u;
    if (v7 && (q->g[G_RTYPE] < 0 || q->g[G_RTYPE] > 1))
        proj_rtype_room(q->g);
    for (t = 0; t < 4u; t++) {
        int16_t values[P_COUNT], def[P_COUNT];
        for (i = 0; i < np; i++) { if (b[pos] > 191u) return 0; values[i] = (int16_t)b[pos++] - 64; }
        q->t[t].engine = b[pos++]; q->t[t].preset = b[pos++];
        if (q->t[t].engine >= NENGINES) return 0;
        q->t[t].engine = ul_engine_resolve_alias(q->t[t].engine);
        for (i = 0; i < P_COUNT; i++) def[i] = param_desc_of(q->t[t].engine, i)->def;
        params_by_count(q->t[t].p, values, np, def);
        for (i = 0; i < PROJ_NSTEP_V10; i++) {
            step_t *s = &q->t[t].step[i]; uint32_t meta, nd = 0;
            for (uint32_t j = 0; j < 4u; j++) {
                if (b[pos] > 127u && !v10) return 0;
                nd |= (uint32_t)(b[pos] >> 7) << j;
                s->note[j] = b[pos++] & 127u;
            }
            meta = b[pos++];
            s->n = meta & 7u; s->time = (meta >> 3) & 3u; s->flags = (meta >> 5) & 3u;
            s->vel = b[pos] & 127u; meta |= (b[pos++] & 128u) << 1;
            s->hit = b[pos++]; s->acc = b[pos++];
            s->probability = b[pos] & 127u; meta |= (b[pos++] & 128u) << 2;
            if ((meta & 255u) > 127u || s->n > 4u || s->time > ST_REST || s->probability >= COND_FIRST + NCOND) return 0;
            if (s->acc & ~s->hit) return 0;
            step_set_ratchet(s, (meta >> 8) + 1u);
            step_set_nudge(s, (int32_t)(nd ^ 8u) - 8);
        }
        for (; i < NSTEP; i++)
            q->t[t].step[i].time = ST_REST;
    }
    for (; t < NTRK; t++) {
        q->t[t].engine = (uint8_t)trk_def_engine(t);
        q->t[t].preset = PROJ_DEF_SOUND;
        for (i = 0; i < P_COUNT; i++)
            q->t[t].p[i] = param_desc_of(q->t[t].engine, i)->def;
        for (i = 0; i < NSTEP; i++)
            q->t[t].step[i].time = ST_REST;
    }
    chain_defaults(&q->chain);
    if (v10) {
        q->chain.count = b[pos];
        if (q->chain.count > 16u) return 0;
        for (i = 0; i < 16u; i++) {
            uint32_t s;
            const uint8_t *rp = b + pos + 4u + i * 5u;
            for (s = 0; s < 4u && s < NTRK; s++)
                q->chain.row[i].slot[s] = rp[s];
            for (; s < NTRK; s++)
                q->chain.row[i].slot[s] = CHAIN_SILENT;
            q->chain.row[i].repeat = rp[4];
        }
    } else {
        chain_v9_t c9;
        memcpy(&c9, b + pos, sizeof c9);
        if (!chain_from_v9(&q->chain, &c9)) return 0;
    }
    pos += chn;
    if (v10) {
        if (!proj_motion_v10(&q->motion, b + pos)) return 0;
    } else if (!proj_motion_v9(&q->motion, b + pos)) {
        return 0;
    }
    if (!proj_motion_ids(&q->motion, np) || !chain_valid(&q->chain) || !motion_valid(&q->motion)) return 0;
    if (v10)
        proj_midi_unpack(q, b);
    for (t = 0; t < NTRK; t++) {
        if (v7 || t >= 4u)
            memcpy(q->fm6[t], FM6_INIT, FM6_PACKED);
        else
            for (i = 0; i < FM6_PACKED; i++)
                q->fm6[t][i] = b[end + t * FM6_PACKED + i] & 0x7Fu;
    }
    {
        char n[PROJ_NAME_LEN + 1u];
        memcpy(q->name, n, proj_name_get(n, b + name_off));
    }
    q->sum = proj_sum(q); proj_drums_to_part(q); proj_phys(q);
    return 1;
}

#ifndef PROJ_HOST
/* the GM drum part of a project of before 1.0 (proj_drums_to_part): DRUM's first kit, as a preset load sets it
 * (until 1.0.2 the SAMPLE engine's PERC set, retired since) */
static void proj_legacy_drums(track_t *t)
{
    static const uint8_t FX_DEF[4] = {0, 24, 28, 36};
    const preset_t *pr = &ENGINES[ENGI_DRUM]->presets[0];
    uint32_t i;
    t->eng_req = ENGI_DRUM;
    t->preset = 0;
    for (i = 0; i < P_E0; i++)
        if (!param_kept(i))
            t->p[i] = TP[i].def;
    for (i = 0; i < 8u; i++)
        t->p[P_E0 + i] = pr->e[i];
    t->p[P_ATK] = pr->env[0];
    t->p[P_DEC] = pr->env[1];
    t->p[P_SUS] = pr->env[2];
    t->p[P_REL] = pr->env[3];
    t->p[P_ED_FLT] = pr->fenv;
    t->p[P_VOICE] = pr->mono ? V_LEGATO : V_POLY;
    for (i = 0; i < 4u; i++)
        t->p[P_DIST + i] = (int16_t)(pr->fx[i] ? pr->fx[i] - 1 : FX_DEF[i]);
}

static project_t proj_scratch               /* decoded main-loop work, never audio ISR */
    __attribute__((section(".pool")));
static char proj_name[PROJ_NAME_LEN + 1u]    /* the name of the music as it is now (loaded, saved, the editor's */
    __attribute__((section(".pool")));       /* runtime restore); "" = none. A save takes it unless one is given */
#define PROJ_NO_SLOT 0xFFu
static uint8_t proj_cur = PROJ_NO_SLOT;      /* the slot the music was loaded from or last saved to (a rename of it
                                              * renames the music too); PROJ_NO_SLOT none (the editor's restore) */
static union {                               /* serialized main-loop work; no retained expansion */
    project_store_t s;
    uint8_t raw[sizeof(project_store_t)];      /* staging of a backup/project object */
} proj_wire_u __attribute__((section(".pool")));
#define proj_wire (proj_wire_u.s)
static uint8_t proj_wire_gen;                /* +1 whenever proj_wire is rewritten (a backup's runtime copy lives there) */

static void proj_steps(step_t *s)            /* a loaded sequence stays inside its fixed fields */
{
    uint32_t i, j;
    for (i = 0; i < NSTEP; i++) {
        if (s[i].n > 4u) s[i].n = 4;
        if (s[i].time > ST_REST) s[i].time = ST_REST;
        for (j = 0; j < 4u; j++) s[i].note[j] &= 127u;
        s[i].acc &= s[i].hit;
    }
}

/* an imported older format may hold values FUN7 cannot pack: keep them inside the fields and ranges */
static void proj_bound(project_t *q)
{
    uint32_t t, i;
    for (t = 0; t < NTRK; t++) {
        proj_steps(q->t[t].step);
        for (i = 0; i < NSTEP; i++) {
            step_t *s = &q->t[t].step[i];
            s->flags &= 3u | SF_RATCH | SF_NUDGE;
            s->vel &= 127u;
            if (s->probability >= COND_FIRST + NCOND) s->probability = 0;
        }
        for (i = 0; i < P_COUNT; i++) {
            const param_desc_t *d = param_desc_of(q->t[t].engine % NENGINES, i);
            q->t[t].p[i] = (int16_t)param_fit(d, q->t[t].p[i]);   /* (a retired KIT: the kit it plays) */
        }
    }
    q->sum = proj_sum(q);
}

#if FELUCCA_FLASH
/* slot from flash into RAM (FUN11, or legacy 1-sector FUN1..FUN10 migration) */
static void proj_fetch(uint32_t slot)
{
    uint32_t sl = slot % PROJ_SLOTS;
    project_store_t *q = &proj_slot[sl];
    int n;
    proj_wire_gen++;
    n = st_load(OBJ_PROJECT0 + sl, &proj_wire, sizeof proj_wire);
#if FELUCCA_UNLEASHED
    if (n <= 0 && sl < 4u)
        n = st_load_pair(0x97000u + sl * 8192u, 0x97000u + sl * 8192u + 4096u, 1u + sl, &proj_wire, PROJ_STORE_SIZE);
#endif
    if (!proj_import(&proj_scratch, &proj_wire, n))
        memset(q->raw, 0, 4);
    else {
        proj_bound(&proj_scratch);
        if (!proj_pack(q, &proj_scratch))
            memset(q->raw, 0, 4);
    }
}
#endif

static void project_capture(project_t *p)
{
    uint32_t i;
    uint32_t f = motion_guard();
#if FELUCCA_UNLEASHED && !defined(PROJ_HOST)
    proj_tess_has = 0u;
    proj_smat_has = 0u;
    proj_fxrt_has = 0u;
    proj_elpr_has = 0u;
    proj_smx_has = 0u;
    proj_arps_has = 0u;
    proj_ar_has = 0u;
    proj_l3_has = 0u;
    proj_l4_has = 0u;
    proj_l5_has = 0u;
    proj_l6_has = 0u;
    proj_l7_has = 0u;
#endif
#if FELUCCA_UNLEASHED
    ul_seq_pro_reset_all();
    memset(&cap, 0, sizeof cap);
    cap_ensure_defaults();
#endif
    memset(p, 0, sizeof *p);
    p->magic = PROJ_MAGIC;
    p->size = sizeof *p;
    for (i = 0; i < G_COUNT; i++)
        p->g[i] = song.g[i];
    p->sel = song.sel;
    p->parts = NPART;
    p->phys = PROJ_PHYS;
    p->chain = chain_config;
    for (i = 0; i < NTRK; i++) {
        for (uint32_t j = 0; j < P_COUNT; j++) p->t[i].p[j] = motion_base_value(&trk[i], j);
        p->t[i].engine = trk[i].eng_req;
        p->t[i].preset = trk[i].preset;
        memcpy(p->t[i].step, trk[i].step, sizeof trk[i].step);
        fm6_pack(fm6_patch[i], p->fm6[i]);
    }
    p->motion = motion;
    memcpy(p->mch, song.mch, sizeof p->mch);
#if FELUCCA_UNLEASHED
    p->ext = ul_ext;
    p->parts_off = (uint8_t)parts_off_mask();
    p->parts_lyr = (uint8_t)parts_lyr_mask();
    p->parts_slo = (uint8_t)parts_spl_lo();
    p->parts_shi = (uint8_t)parts_spl_hi();
    p->parts_ext_valid = 1u;
    memcpy(p->sk_step, sk_step, sizeof p->sk_step);
    memcpy(p->sk_song_snd, sk_song_snd, sizeof p->sk_song_snd);
#endif
    motion_unguard(f);
    memcpy(p->name, proj_name, str_len(proj_name));
    p->sum = proj_sum(p);
}

/* the music as it is now -> slot, named `name` (0: the current name; "" none); 0 saved, nonzero refused or failed.
 * The current name becomes the saved one */
static void proj_kept_now(void);
static int project_save_as(uint32_t slot, const char *name)
{
    project_t *p = &proj_scratch;
    uint32_t sl = slot % PROJ_SLOTS, bytes;
    if (transport_busy()) {                            /* a flash erase silences the audio and stalls the */
        ui_message("STOP TO SAVE");                     /* sequencer (storage_hw.c): only while stopped */
        return 1;
    }
    project_capture(p);
    if (name) {
        memset(p->name, 0, sizeof p->name);
        memcpy(p->name, name, str_len(name) < PROJ_NAME_LEN ? str_len(name) : PROJ_NAME_LEN);
    }
    proj_wire_gen++;
    if (!proj_pack(&proj_wire, p)) { ui_message("SAVE FORMAT ERROR"); return 2; }
    bytes = proj_store_bytes(&proj_wire);

#if FELUCCA_FLASH
    if (flash_ok) {
        if (st_save(OBJ_PROJECT0 + sl, &proj_wire, bytes)) {
            ui_message("SAVE ERROR");
            return 2;
        }
        memcpy(&proj_slot[sl], &proj_wire, bytes);
        proj_name_get(proj_name, (const uint8_t *)p->name);
        proj_cur = (uint8_t)sl;
        pat_from_set(sl + 1u);
        proj_kept_now();
        ui_message("SAVED");
        return 0;
    }
#endif
    memcpy(&proj_slot[sl], &proj_wire, bytes);
    proj_name_get(proj_name, (const uint8_t *)p->name);
    proj_cur = (uint8_t)sl;
    pat_from_set(sl + 1u);
    proj_kept_now();
    ui_message("SAVED (RAM)");
    return 0;
}
static int project_save(uint32_t slot) { return project_save_as(slot, 0); }
static void project_cur_name(char *b) { str_cpy(b, proj_name, PROJ_NAME_LEN + 1u); }   /* b: 13 bytes */

/* slot's name -> b (PROJ_NAME_LEN + 1 bytes); 0 = an empty slot (b ""). Uses proj_scratch */
static int project_name(uint32_t slot, char *b) { return project_info(slot, b, 0, 0, 0); }
/* .. and, len48 not 0, the length of each track's pattern as SONG plays it (song_chain.c chain_tick: the clock track's
 * LEN steps of its DIV, clamped as chain_prepare does) in 1/48 quarter notes (a 4/4 bar: 192; 0 = an empty slot):
 * len48[0..NTRK-1] */
static uint32_t len48_of(int32_t len, int32_t div)
{
    uint32_t n = (uint32_t)clamp(len, TP[P_SLEN].min, TP[P_SLEN].max), d = (uint32_t)clamp(div, TP[P_SDIV].min, TP[P_SDIV].max);
    return n * (d < 6u ? 48u / DIV_DEN[d] : d < 10u ? 48u << (d - 5u) : 48u / DIV_DEN[d % 6u]);   /* (fx.c div_samples) */
}
/* SONG's picture of a pattern (ui_graph.c graph_song): its LEN steps in n = min(LEN, 16) cells (a cell: steps
 * c * LEN / n .. (c + 1) * LEN / n - 1), 2 bits a cell, cell c at bits 2c: a step weighs 0 (rest, empty, CHANCE 0),
 * 1 (a tie), 2 (a note or hit), 3 (accented); a cell's level is its steps' mean, rounded up (0..3) */
static uint32_t proj_density(const proj_trk_t *t, uint8_t *n)
{
    uint32_t len = (uint32_t)clamp(t->p[P_SLEN], 1, NSTEP), nc = len < 16u ? len : 16u, c, i, d = 0;
    for (c = 0; c < nc; c++) {
        uint32_t i0 = c * len / nc, i1 = (c + 1u) * len / nc, w = 0;
        for (i = i0; i < i1; i++) {
            const step_t *s = &t->step[i];
            if (s->time == ST_TIE)
                w += 1u;
            else if (s->time == ST_NOTE && (s->n || s->hit) && step_chance(s))
                w += (s->flags & SF_ACCENT) || s->acc ? 3u : 2u;
        }
        w = (w + (i1 - i0) - 1u) / (i1 - i0);
        d |= (w < 3u ? w : 3u) << (2u * c);
    }
    *n = (uint8_t)nc;
    return d;
}
/* .. and, den not 0, each track's picture (proj_density: den[k], its cells n[k]; 0 for an empty slot) */
static int project_info(uint32_t slot, char *b, uint16_t *len48, uint32_t *den, uint8_t *n)
{
    uint32_t k;
    b[0] = 0;
    if (len48)
        memset(len48, 0, NTRK * sizeof *len48);
    if (den) {
        memset(den, 0, NTRK * sizeof *den);
        memset(n, 0, NTRK);
    }
    uint32_t sl = slot % PROJ_SLOTS;
    if (!proj_import(&proj_scratch, &proj_slot[sl], (int)proj_store_bytes(&proj_slot[sl])))
        return 0;
    proj_name_get(b, (const uint8_t *)proj_scratch.name);
    for (k = 0; len48 && k < NTRK; k++)
        len48[k] = (uint16_t)len48_of(proj_scratch.t[k].p[P_SLEN], proj_scratch.t[k].p[P_SDIV]);
    for (k = 0; den && k < NTRK; k++)
        den[k] = proj_density(&proj_scratch.t[k], &n[k]);
    return 1;
}

static int project_rename(uint32_t slot, const char *name)
{
    project_t *p = &proj_scratch;
    uint32_t sl = slot % PROJ_SLOTS, bytes;
    if (transport_busy()) {
        ui_message("STOP TO SAVE");
        return 1;
    }
    if (!proj_import(p, &proj_slot[sl], (int)proj_store_bytes(&proj_slot[sl]))) {
        ui_message("EMPTY SLOT");
        return 1;
    }
    memset(p->name, 0, sizeof p->name);
    memcpy(p->name, name, str_len(name) < PROJ_NAME_LEN ? str_len(name) : PROJ_NAME_LEN);
    proj_wire_gen++;
    if (!proj_pack(&proj_wire, p)) { ui_message("SAVE FORMAT ERROR"); return 2; }
    bytes = proj_store_bytes(&proj_wire);
#if FELUCCA_FLASH
    if (flash_ok && st_save(OBJ_PROJECT0 + sl, &proj_wire, bytes)) {
        ui_message("SAVE ERROR");
        return 2;
    }
#endif
    memcpy(&proj_slot[sl], &proj_wire, bytes);
    if (proj_cur == sl)
        proj_name_get(proj_name, (const uint8_t *)p->name);
#if FELUCCA_FLASH
    if (flash_ok) { ui_message("RENAMED"); return 0; }
#endif
    ui_message("RENAMED (RAM)");
    return 0;
}

static int project_erase(uint32_t slot)
{
    uint32_t k;
    slot %= PROJ_SLOTS;
    if (transport_busy()) {
        ui_message("STOP TO ERASE");
        return 1;
    }
    if (!project_used(slot)) {
        ui_message("EMPTY SLOT");
        return 1;
    }
#if FELUCCA_FLASH
    if (flash_ok && st_save(OBJ_PROJECT0 + slot, &proj_wire, 0)) {
        ui_message("ERASE ERROR");
        return 2;
    }
#endif
    memset(&proj_slot[slot], 0, 16u);
    if (proj_cur == slot)
        proj_cur = PROJ_NO_SLOT;
    for (k = 0; k < NTRK; k++)
        if (pat_from[k] == slot + 1u)
            pat_from[k] = 0;
#if FELUCCA_FLASH
    if (flash_ok) {
        char b[20] = "PROJECT A ERASED";
        b[8] = (char)('A' + slot);
        ui_message(b);
        return 0;
    }
#endif
    ui_message("ERASED (RAM)");
    return 0;
}

static int project_restore_runtime(const project_t *input)
{
    project_t *p = &proj_scratch;
    uint32_t i, k;
    if (!proj_ok(input) || !proj_engines_ok(input)) return 1;
    mom_back(0);                                  /* (ui_input.c MOMENTARY: the values as they were, then the load) */
    memset(drum_mute, 0, sizeof drum_mute);       /* (1.4.1: the DRUM lanes' mutes, performance state) */
    if (p != input) memcpy(p, input, sizeof *p);
    proj_drums_to_part(p);                              /* a RAM slot of firmware before 1.0 */
    proj_phys(p);                                       /* .. before PHYS lost DUST and DRUM */
    proj_fm4(p);                                        /* .. that had DIGITAL tracks */
    proj_perc(p);                                       /* .. or SAMPLE PERC tracks */
    transport_req = 2;
    panic_req = (1u << NTRK) - 1u;
    fm1_irq_off();                                      /* the audio ISR must not see half a project */
    seq_stop();
    transport_req = 0;
    chain_config = p->chain;
    motion = p->motion;
    memset(motion_active, 0, sizeof motion_active);
    motion_base_valid = 0;
    ui.song_row = 0;
    for (i = 0; i < G_COUNT; i++)
        if (i != G_SLOT && i != G_LOAD && i != G_SAVE)
            song.g[i] = (int16_t)clamp(p->g[i], GP[i].min, GP[i].max);
#if FELUCCA_UNLEASHED
    parts_reset_defaults();
    song.g[G_SYNC] = p->g[G_SYNC];
    song.g[G_ENGGO] = p->g[G_ENGGO];
    if (p->parts_ext_valid)
        parts_write(p->parts_off, p->parts_lyr, p->parts_slo, p->parts_shi);
    parts_normalize();
#endif
    for (k = 0; k < NTRK; k++)                          /* MIDI IN TRACK's channels (1.5.5; 0, channels 1..4, before) */
        song.mch[k] = (uint8_t)(p->mch[k] < MCH_N ? p->mch[k] : 0u);
#if FELUCCA_UNLEASHED
    ul_ext = p->ext;
    ul_ext_ins2_normalize();
    memcpy(sk_step, p->sk_step, sizeof sk_step);
    memcpy(sk_song_snd, p->sk_song_snd, sizeof sk_song_snd);
    for (k = 0; k < NTRK; k++) {
        ul_skiff_trk_t *sk = &ul_ext.sk[k];
        if (sk->dir >= DIR_N) sk->dir = 0u;
        if (sk->strum > 100u) sk->strum = 100u;
        if (sk->strum_dir >= STRUM_N) sk->strum_dir = 0u;
        if (sk->fol_src > NTRK) sk->fol_src = 0u;
        if (sk->fol_map >= FOL_N) sk->fol_map = 0u;
        if (sk->fol_root < -12) sk->fol_root = -12;
        if (sk->fol_root > 12) sk->fol_root = 12;
        if (sk->eg2_atk > 127u) sk->eg2_atk = 127u;
        if (sk->eg2_dec > 127u) sk->eg2_dec = 127u;
        if (sk->eg2_sus > 127u) sk->eg2_sus = 127u;
        if (sk->eg2_rel > 127u) sk->eg2_rel = 127u;
        if (sk->thr_ret >= THR_N) sk->thr_ret = 0u;
        for (i = 0; i < 8u; i++) {
            if (sk->dlane_pan[i] < -63) sk->dlane_pan[i] = -63;
            if (sk->dlane_pan[i] > 63) sk->dlane_pan[i] = 63;
            if (sk->dlane_tune[i] < -24) sk->dlane_tune[i] = -24;
            if (sk->dlane_tune[i] > 24) sk->dlane_tune[i] = 24;
            if (sk->dlane_decay[i] < -64) sk->dlane_decay[i] = -64;
            if (sk->dlane_decay[i] > 63) sk->dlane_decay[i] = 63;
        }
        sk_nd_fired[k] = 0xFFFFu;
        sk_seq_k[k] = sk_seq_tm[k] = 0u;
        sk_seq_h2[k] = 0u;
        sk_seq_rev[k] = 0u;
        sk_thr_rel[k] = 0u;
        for (i = 0; i < 4u; i++) sk_thr_off[k][i] = sk_thr_cur[k][i] = 0;
    }
    sk_thr_held = 0u;
    for (i = 0; i < SK_STRUM_Q; i++) sk_strum_q[i].active = 0u;
#if !defined(PROJ_HOST)
    if (proj_tess_has) {
        memcpy(&ts_cfg, &proj_tess_buf, sizeof ts_cfg);
        memcpy(ts_step_acc, proj_tess_acc, sizeof ts_step_acc);
        proj_tess_has = 0u;
    } else {
        memset(&ts_cfg, 0, sizeof ts_cfg);
        memset(ts_step_acc, 0, sizeof ts_step_acc);
    }
    memset(ts_acc_cur, 0, sizeof ts_acc_cur);
    ts_rt.inited = 0u;
    ts_ensure_defaults();
    for (k = 0; k < NTRK; k++) ts_dx7_sel[k] = 0u;
    if (proj_smat_has) {
        memcpy(ul_smat, proj_smat_buf, sizeof ul_smat);
        memcpy(ul_opq, proj_smat_opq, sizeof ul_opq);
        memcpy(&ul_mpe_cfg, &proj_smat_mpe, sizeof ul_mpe_cfg);
        proj_smat_has = 0u;
    } else {
        memset(ul_smat, 0, sizeof ul_smat);
        memset(ul_opq, 0, sizeof ul_opq);
        memset(&ul_mpe_cfg, 0, sizeof ul_mpe_cfg);
    }
    ul_mpe_inited = 0u;
    ul_mpe_ensure_defaults();
    for (k = 0; k < NTRK; k++) ul_smat_refresh_flags(k);
    if (proj_ar_has) {
        memcpy(ul_ar_cfg, proj_ar_buf, sizeof ul_ar_cfg);
        proj_ar_has = 0u;
    } else {
        memset(ul_ar_cfg, 0, sizeof ul_ar_cfg);
    }
    memset(ul_zdf_v, 0, sizeof ul_zdf_v);
    memset(ul_t2_blk, 0, sizeof ul_t2_blk);
    if (proj_l3_has) {
        memcpy(ul_lfo_shp, proj_l3_shp, sizeof ul_lfo_shp);
        memcpy(ul_mseg_cfg, proj_l3_mseg, sizeof ul_mseg_cfg);
        memcpy(ul_mlane_cfg, proj_l3_mlcfg, sizeof ul_mlane_cfg);
        memcpy(ul_mlane_val, proj_l3_mlval, sizeof ul_mlane_val);
        memcpy(ul_spice_cfg, proj_l3_spice, sizeof ul_spice_cfg);
        proj_l3_has = 0u;
    } else {
        memset(ul_lfo_shp, 0, sizeof ul_lfo_shp);
        memset(ul_mseg_cfg, 0, sizeof ul_mseg_cfg);
        memset(ul_mlane_cfg, 0, sizeof ul_mlane_cfg);
        memset(ul_mlane_val, 0, sizeof ul_mlane_val);
        memset(ul_spice_cfg, 0, sizeof ul_spice_cfg);
    }
    memset(ul_mseg_rt, 0, sizeof ul_mseg_rt);
    memset(ul_mlane_rt, 0, sizeof ul_mlane_rt);
    memset(ul_spice_mod_off, 0, sizeof ul_spice_mod_off);
    if (proj_l4_has) {
        memcpy(ul_dual_cfg, proj_l4_buf, sizeof ul_dual_cfg);
        proj_l4_has = 0u;
    } else {
        memset(ul_dual_cfg, 0, sizeof ul_dual_cfg);
    }
    memset(ul_dual_v, 0, sizeof ul_dual_v);
    memset(ul_dual_telem, 0, sizeof ul_dual_telem);
    if (proj_l5_has) {
        memcpy(ul_xyz_cfg, proj_l5_xyz, sizeof ul_xyz_cfg);
        memcpy(ul_voc_cfg, proj_l5_voc, sizeof ul_voc_cfg);
        proj_l5_has = 0u;
    } else {
        memset(ul_xyz_cfg, 0, sizeof ul_xyz_cfg);
        memset(ul_voc_cfg, 0, sizeof ul_voc_cfg);
    }
    memset(ul_xyz_cur, 0, sizeof ul_xyz_cur);
    memset(ul_voc_trk_buf, 0, sizeof ul_voc_trk_buf);
    memset(ul_voc_telem, 0, sizeof ul_voc_telem);
    {
        uint32_t ti;
        for (ti = 0u; ti < NTRK; ti++) {
            if (ul_voc_cfg[ti].src == VOC_EXT || (ul_voc_cfg[ti].src == VOC_FILE && !ul_voc_file.loaded))
                ul_voc_cfg[ti].src = VOC_OFF;
        }
    }
    ul_ain_w = ul_ain_r = 0u;
    ul_voc_ext_active_frames = 0u;
    memset(ul_voc_bypassed, 0, sizeof ul_voc_bypassed);
    if (proj_l6_has) {
        memcpy(ul_ins3, proj_l6_ins3, sizeof ul_ins3);
        proj_l6_has = 0u;
    } else {
        memset(ul_ins3, 0, sizeof ul_ins3);
    }
    if (proj_l7_has) {
        memcpy(ul_usr_pend, proj_l7_usr, sizeof ul_usr_pend);
        proj_l7_has = 0u;
    } else {
        memset(ul_usr_pend, 0, sizeof ul_usr_pend);
    }
    if (proj_l8_has) {
        memcpy(ul_arp_cfg, proj_l8_arp, sizeof ul_arp_cfg);
        proj_l8_has = 0u;
    } else {
        memset(ul_arp_cfg, 0, sizeof ul_arp_cfg);
    }
    memset(ul_arp_rt, 0, sizeof ul_arp_rt);
    if (proj_l9_has) {
        memcpy(ul_sing_cfg, proj_l9_sing, sizeof ul_sing_cfg);
        proj_l9_has = 0u;
    } else {
        memset(ul_sing_cfg, 0, sizeof ul_sing_cfg);
    }
    memset(ul_sing_rt, 0, sizeof ul_sing_rt);
    if (proj_l9_h8_has) {
        memcpy(ul_h8_cfg, proj_l9_h8, sizeof ul_h8_cfg);
        proj_l9_h8_has = 0u;
    } else {
        memset(ul_h8_cfg, 0, sizeof ul_h8_cfg);
    }
    if (proj_l45_has) {
        memcpy(ul_lv_cfg, proj_l45_lv, sizeof ul_lv_cfg);
        proj_l45_has = 0u;
    } else {
        memset(ul_lv_cfg, 0, sizeof ul_lv_cfg);
    }
    memset(ul_lv_rt, 0, sizeof ul_lv_rt);
    if (proj_fxrt_has) {
        ul_fx_route = proj_fxrt_buf;
        proj_fxrt_has = 0u;
    } else {
        ul_fx_route_reset();
    }
    if (proj_elpr_has) {
        memcpy(ul_env_pro, proj_elpr_env, sizeof ul_env_pro);
        memcpy(ul_lfo_pro, proj_elpr_lfo, sizeof ul_lfo_pro);
        memcpy(ul_envf_pro, proj_elpr_ef, sizeof ul_envf_pro);
        memcpy(ul_mseg_sync, proj_elpr_msync, sizeof ul_mseg_sync);
        proj_elpr_has = 0u;
    } else {
        ul_env_lfo_pro_reset();
    }
    if (proj_smx_has) {
        memcpy(ul_smat_via, proj_smx_via, sizeof ul_smat_via);
        memcpy(ul_smat_key_lo, proj_smx_klo, sizeof ul_smat_key_lo);
        memcpy(ul_smat_key_hi, proj_smx_khi, sizeof ul_smat_key_hi);
        memcpy(ul_smat_slew, proj_smx_slew, sizeof ul_smat_slew);
        proj_smx_has = 0u;
    } else {
        memset(ul_smat_via, 0, sizeof ul_smat_via);
        memset(ul_smat_key_lo, 0, sizeof ul_smat_key_lo);
        memset(ul_smat_key_hi, 0, sizeof ul_smat_key_hi);
        memset(ul_smat_slew, 0, sizeof ul_smat_slew);
    }
    if (proj_arps_has) {
        memcpy(ul_arp_v536, proj_arps_cfg, sizeof ul_arp_v536);
        memcpy(ul_arp_snap, proj_arps_snap, sizeof ul_arp_snap);
        proj_arps_has = 0u;
    } else {
        ul_arp_v536_reset();
        memset(ul_arp_snap, 0, sizeof ul_arp_snap);
    }
    ul_ext_ins2_normalize();
    for (k = 0; k < NTRK; k++) ul_smat_refresh_flags(k);
#endif
#endif
    midi_route = MIDI_ROUTE_AGAIN;                      /* (events_block: what the channels no longer hear let go) */
    for (k = 0; k < NTRK; k++) {
        track_t *t = &trk[k];
        const proj_trk_t *s = &p->t[k];
        uint32_t e = ul_engine_resolve_alias(s->engine); /* (< NENGINES: proj_engines_ok) */
        t->eng_req = (uint8_t)e;
        t->user = 0;                                    /* (no user preset slot is saved) */
        for (i = 0; i < P_COUNT; i++) {                 /* every value back inside its range (param_fit) */
            const param_desc_t *d = param_desc_of(e, i);
            t->p[i] = (int16_t)param_fit(d, s->p[i]);
        }
        t->preset = (uint8_t)(ENGINES[e]->npresets ? (s->preset >= PROJ_DEF_KEEP ? 0u : s->preset) % ENGINES[e]->npresets : 0u);
        memcpy(t->step, s->step, sizeof t->step);
        proj_steps(t->step);
        {   /* the project's own FM6 patch, never reloaded from SLOT: F n if it is that factory patch, else OWN */
            uint8_t v[FP_SIZE + 1u];
            fm6_unpack(p->fm6[k], v);
            fm6_set_patch(k, v);
            fm6_adopt(k);
        }
    }
    song.sel = (uint8_t)(p->sel < NTRK ? p->sel : 0u);
    for (k = 0; k < NTRK; k++)
        ul_duell_reset_macros(k);
    duell_mph_trk = 0;
    duell_mph_pos = 0;
    fm1_irq_on();
    proj_name_get(proj_name, (const uint8_t *)p->name);
    proj_cur = PROJ_NO_SLOT;                            /* (project_load: its slot) */
    pat_from_set(0);                                    /* (project_load: its slot; the header's letter) */
    undo.trk = 0;                                       /* (ui.c) the undo copy belongs to the old project */
    undo_depth++;                                       /* and these loads take none */
    for (k = 0; k < NTRK; k++) {                        /* the power-on sounds: format 1 (tracks 2..4), old drums */
        track_t *t = &trk[k];
        int16_t keep[P_COUNT];
        if (p->t[k].preset == PROJ_DEF_SOUND) {
            apply_preset_to(t, TRK_DEF[k][1]);
            track_defaults_steps(t);
        } else if (p->t[k].preset == PROJ_DEF_KEEP) {   /* the steps, LEVEL PAN MUTE, LEN DIV SWING GATE kept */
            memcpy(keep, t->p, sizeof keep);
            fm1_irq_off();                           /* publish the legacy sound as one bounded parameter batch */
            proj_legacy_drums(t);                     /* (keeps the SLICER: param_kept) */
            t->p[P_REV] = keep[P_REV];                  /* and the drums' reverb send */
            for (i = P_AMODE; i <= P_TRANS; i++)        /* the drum part had no arp or scale */
                t->p[i] = TP[i].def;
            fm1_irq_on();
        }
        pat_sig[k] = ~steps_sig(t);                     /* a project's steps are the user's */
#if FELUCCA_UNLEASHED
        ul_preset_base_capture(t);
#endif
    }
    undo_depth--;
    sync_reload = 1;
    ui.force = 1;
    proj_kept_now();
    ui_message("LOADED");
    memset(snd_said, 0, sizeof snd_said);               /* a missing sample is said again, after LOADED */
    return 0;
}
/* MENU > SYSTEM > CLEAR ALL (1.8, #266): the music as a new project, loaded as one is: every track its power-on
 * engine and sound with no steps or automation, the song order, BPM and the rest of the project's values their
 * defaults, the FM6 init patch, no name and no slot. The stored projects, user presets, samples, settings and MIDI
 * LEARN stay (an autosave follows as after any change). 0 done, 1 refused (as project_restore_runtime) */
static int project_new(void)
{
    project_t *q = &proj_scratch;
    uint32_t i, k;
    memset(q, 0, sizeof *q);
    q->magic = PROJ_MAGIC;
    q->size = sizeof *q;
    q->parts = NPART;
    for (i = 0; i < G_COUNT; i++)
        q->g[i] = GP[i].def;
    chain_defaults(&q->chain);
    for (i = 0; i < NTRK; i++) {
        for (k = 0; k < P_COUNT; k++)
            q->t[i].p[k] = param_desc_of(trk_def_engine(i), k)->def;
        q->t[i].engine = (uint8_t)trk_def_engine(i);
        q->t[i].preset = PROJ_DEF_SOUND;                /* (project_restore_runtime: the power-on sound, no steps) */
        for (k = 0; k < NSTEP; k++)
            q->t[i].step[k].time = ST_REST;
    }
    proj_fm6_init(q);                                   /* (and the sum) */
#if FELUCCA_UNLEASHED && !defined(PROJ_HOST)
    proj_tess_has = 0u;
    proj_smat_has = 0u;
    proj_fxrt_has = 0u;
    proj_elpr_has = 0u;
    proj_smx_has = 0u;
    proj_arps_has = 0u;
    proj_ar_has = 0u;
    proj_l3_has = 0u;
    proj_l4_has = 0u;
    proj_l5_has = 0u;
    proj_l6_has = 0u;
    proj_l7_has = 0u;
#endif
#if FELUCCA_UNLEASHED
    ul_seq_pro_reset_all();
    ul_fx_route_reset();
    ul_env_lfo_pro_reset();
    ul_arp_v536_reset();
    ul_mic_bus_init();
    memset(&cap, 0, sizeof cap);
    cap_ensure_defaults();
    memset(ul_arp_snap, 0, sizeof ul_arp_snap);
#endif
    if (project_restore_runtime(q))
        return 1;
    ui_message("ALL CLEARED");
    return 0;
}
static void project_load(uint32_t slot)
{
    uint32_t sl = slot % PROJ_SLOTS;
#if FELUCCA_FLASH
    if (flash_ok && !proj_import(&proj_scratch, &proj_slot[sl], (int)proj_store_bytes(&proj_slot[sl]))) proj_fetch(sl);
#endif
    if (!proj_import(&proj_scratch, &proj_slot[sl], (int)proj_store_bytes(&proj_slot[sl]))) { ui_message("EMPTY SLOT"); return; }
    proj_bound(&proj_scratch);
    if (!project_restore_runtime(&proj_scratch)) {
        proj_cur = (uint8_t)sl;
        pat_from_set(sl + 1u);
    }
}

/* settings + learned panel table: one flash object. The flash copy wins at
 * boot (the .noinit copies are garbage after a power-off). */
#include "settings_persist.c"
#if FELUCCA_FLASH && FELUCCA_SLICE
#include "slice_store.c"                          /* SLICE's MAN slices, kept in the user slots */
#endif
#if FELUCCA_FLASH
static persist_t persist_saved __attribute__((section(".pool")));
static uint8_t persist_pending;                 /* 1 requested, 2 waiting after a flash error */
static uint32_t persist_retry_ms;
#endif

static void persist_boot(void)                    /* before settings_init / panel_init */
{
#if FELUCCA_FLASH
    persist_t p;
    uint32_t f = irq_save();
    uint32_t flash_id = FL_FAR(fl_jedec_ram)();
    flash_ok = flash_id == 0x856014u || flash_id == 0xB36014u; /* known 1 MiB parts, else RAM-only */
    irq_restore(f);
    if (!flash_ok)
        return;
    fl_plain_window_init();                        /* flash above 0x93000 reads as plaintext through XIP
                                                    * (user sample sets are played from there) */
#if FELUCCA_SLICE
    slc_store_boot();                              /* (the scans read each slot's stored slices) */
#endif
    {
        uint32_t k;
        for (k = 0; k < SMP_USER_SLOTS; k++)
            smp_user_scan(k);
    }
    {
        int n = st_load(OBJ_SETTINGS, &p, sizeof p);
        if (settings_import(&p, n))
            persist_saved = p;
    }
#if FELUCCA_UNLEASHED
    if (favorites.factory[ENGI_DIGITAL][29] == 0u) {
        favorites.factory[ENGI_DIGITAL][29] = 1u;   /* default LCD tone: VIVID (100% FULL) */
        gfx_set_tone(0u);
    }
#endif
    {   /* projects: fill empty RAM slots from flash, so the slot list is right after power-on */
        uint32_t i;
        for (i = 0; i < PROJ_SLOTS; i++)
            if (!proj_import(&proj_scratch, &proj_slot[i], (int)proj_store_bytes(&proj_slot[i])))
                proj_fetch(i);
    }
    up_boot();                                     /* user presets */
#endif
}

static int project_used(uint32_t slot)
{
    uint32_t sl = slot % PROJ_SLOTS;
    return proj_import(&proj_scratch, &proj_slot[sl], (int)proj_store_bytes(&proj_slot[sl]));
}

/* Main loop only: no flash access or copies when the ISR changes rows. */
static uint32_t chain_prepare(void)
{
    uint32_t i, k, j, used = 0;
    if (transport_busy())
        return 2;
    if (!chain_valid(&chain_config) || !chain_config.count)
        return 1;
    for (i = 0; i < chain_config.count; i++)            /* the slots the lanes play (not the silent ones) */
        for (k = 0; k < NTRK; k++) {
            uint32_t s = chain_config.row[i].slot[k];
            if (s >= PROJ_SLOTS || ((used >> s) & 1u))
                continue;
            if (!project_used(s))
                return 3u + s;
            used |= 1u << s;
        }
    chain.config = chain_config;
    for (i = 0; i < PROJ_SLOTS; i++)
        if ((used >> i) & 1u) {
            project_t *p = &proj_scratch;
            if (!proj_import(p, &proj_slot[i], (int)proj_store_bytes(&proj_slot[i]))) return 3u + i;
            chain.source[i].motion = p->motion;
            {
                motion_store_t *m = &chain.source[i].motion; uint32_t n = 0;
                for (uint32_t e = 0; e < m->count; e++) {
                    const motion_event_t *v = &m->event[e]; uint32_t owner = MOTION_TRK(v);
                    if (MOTION_ID(v) >= P_FM1_ATK && p->t[owner].engine != trk[owner].eng_req) continue;
                    m->event[n++] = *v;
                }
                m->count = (uint16_t)n;
            }
            for (k = 0; k < NTRK; k++) {
                memcpy(chain.source[i].step[k], p->t[k].step, sizeof p->t[k].step);
                proj_steps(chain.source[i].step[k]);
                chain.source[i].qnt[k] = p->t[k].p[P_SQNT] != 0;
                for (j = 0; j < 4u; j++)
                    chain.source[i].timing[k][j] = (int16_t)clamp(p->t[k].p[P_SLEN + j],
                        TP[P_SLEN + j].min, TP[P_SLEN + j].max);
            }
        }
    RING_PUBLISH();
    chain.armed = 1;
    transport_req = 1;
    return 0;
}

static void settings_poll(void)
{
#if FELUCCA_FLASH
    persist_t p;
#if FELUCCA_SLICE
    slc_store_poll();                              /* SLICE's slices edited on the SLICES page */
#endif
    if (!persist_pending || !flash_ok || transport_busy() ||
        (persist_pending == 2u && (uint32_t)(fm1_ms - persist_retry_ms) < 1000u))
        return;
    p = persist_saved;
    settings_export(&p);
    if (!memcmp(&p, &persist_saved, sizeof p)) {
        persist_pending = 0;
        return;                                    /* unchanged: no erase cycle */
    }
    if (st_save(OBJ_SETTINGS, &p, sizeof p) == 0) {
        persist_saved = p;
        persist_pending = 0;
    } else {
        persist_pending = 2;
        persist_retry_ms = fm1_ms;
    }
#endif
}

static void settings_save(void)
{
#if FELUCCA_FLASH
    persist_pending = 1;
#endif
    settings_poll();
}

/* The autosave (1.2, Discussion #130): the music as it is (what a project holds: every track's sound, steps, LEN DIV
 * SWING GATE, mix, the song, the automation and locks, the FM6 patches, the name) kept in its own storage object
 * (OBJ_AUTOSAVE, A/B at 0xE5000 / 0xE6000, never one of the four project slots), and put back at power-on
 * (autosave_boot) with MENU > SYSTEM > RESTORE LAST ON (the default). Flash wear: a 4 KiB erase per write, the two
 * sectors taking turns, so a write only when
 *   - something a project holds changed since the last one (autosave_sig: a hash of those values, no copy; not the
 *     selected track, nor the PROJECT page's own controls),
 *   - and it has stayed the same for AS_IDLE_MS (10 s) with the transport stopped, no key or button down, no voice
 *     sounding and no editor transfer (a backup or a sample: autosave_hold); an erase stops the audio for its
 *     ~40 ms, as every save does, so it never happens while anything plays,
 *   - and at least AS_GAP_MS (60 s) after the one before (AS_RETRY_MS after a failed write).
 * So at most one write a minute while editing, none while playing or idle: about 100,000 erase cycles per sector
 * give over 200,000 writes, a write a minute for 8 hours a day for over a year, far more with real pauses.
 * RESTORE LAST OFF writes none (and restores none). Never after a crash, a hang or a failed boot (main.c): the music
 * that was playing then could be what crashed. Checked every AS_POLL_MS; the main loop only (never the audio ISR) */
#define AS_POLL_MS 250u
#define AS_IDLE_MS 10000u
#define AS_GAP_MS 60000u
#define AS_RETRY_MS 30000u
static struct {
    uint32_t saved, seen;                        /* the signature written last (or loaded at power-on), seen last */
    uint32_t t, last, poll;                      /* fm1_ms: seen changed / busy, the last write, the last check */
    uint32_t writes;                             /* (written since power-on: the host tests count them) */
    uint8_t wrote, err;                          /* a write since power-on (last is valid); the last one failed */
} as __attribute__((section(".pool")));

static uint32_t as_mix(uint32_t h, const void *p, uint32_t n)   /* FNV-1a, continued */
{
    const uint8_t *b = p;
    while (n--) {
        h ^= *b++;
        h *= 16777619u;
    }
    return h;
}

/* what an autosave would hold, hashed (no copy, no RAM): project_capture's values */
static uint32_t autosave_sig(void)
{
    uint32_t h = 2166136261u, i, j;
    for (i = 0; i < NTRK; i++) {
        const track_t *t = &trk[i];
        for (j = 0; j < P_COUNT; j++) {
            int16_t v = motion_base_value(t, j);
            h = as_mix(h, &v, sizeof v);
        }
        h = as_mix(h, &t->eng_req, 1);
        h = as_mix(h, &t->preset, 1);
        h = as_mix(h, t->step, sizeof t->step);
        h = as_mix(h, fm6_patch[i], sizeof fm6_patch[i]);
    }
    for (i = 0; i < G_COUNT; i++)
        if (i != G_SLOT && i != G_NAME && i != G_LOAD && i != G_SAVE)
            h = as_mix(h, &song.g[i], sizeof song.g[i]);
    h = as_mix(h, song.mch, sizeof song.mch);
    h = as_mix(h, &motion, sizeof motion);
    h = as_mix(h, &chain_config, sizeof chain_config);
#if FELUCCA_UNLEASHED
    h = as_mix(h, &ul_ext, sizeof ul_ext);
#endif
    return as_mix(h, proj_name, sizeof proj_name);
}

/* 1.8: the music as a stored project holds it, when it last was one (a PROJECT load or save, CLEAR ALL, power-on):
 * PROJECT LOAD asks first when it has changed since (ui_input.c CF_LOAD_PROJ) */
static uint32_t proj_kept;
static void proj_kept_now(void) { proj_kept = autosave_sig(); }
static int proj_changed(void) { return autosave_sig() != proj_kept; }

/* nothing going on that an erase (the audio stopped ~40 ms) would be heard in, or would race */
static int autosave_quiet(void)
{
    uint32_t k, i;
    if (transport_busy() || fm1_in.notes || fm1_in.buttons)
        return 0;
    for (k = 0; k < NTRK; k++)
        for (i = 0; i < NVOICE; i++)
            if (trk[k].v[i].active)
                return 0;
    return 1;
}

static void autosave_hold(void) { as.t = fm1_ms; }   /* the editor's transfers: their staging RAM is proj_wire */

/* main loop, every pass (after settings_poll) */
static void autosave_poll(void)
{
#if FELUCCA_FLASH
    uint32_t sig;
    if (!flash_ok || fm1_ms - as.poll < AS_POLL_MS)
        return;
    as.poll = fm1_ms;
    sig = autosave_sig();
    if (sig != as.seen || !autosave_quiet()) {
        as.seen = sig;
        as.t = fm1_ms;
        return;
    }
    if (sig == as.saved || (ui_prefs & PREF_RESTORE_OFF) || fm1_ms - as.t < AS_IDLE_MS ||
        (as.wrote && fm1_ms - as.last < (as.err ? AS_RETRY_MS : AS_GAP_MS)))
        return;
    as.last = fm1_ms;
    as.wrote = 1;
    project_capture(&proj_scratch);
    proj_wire_gen++;
    as.err = !proj_pack(&proj_wire, &proj_scratch) || st_save(OBJ_AUTOSAVE, &proj_wire, proj_store_bytes(&proj_wire)) != 0;
    if (!as.err) {
        as.saved = sig;
        as.writes++;
    }
#endif
}

/* power-on, after the defaults (main.c): the autosave becomes the music when `allowed` (no crash, hang or failed boot
 * before) and RESTORE LAST is ON; an autosave that does not load (none, torn, damaged, another format) is ignored.
 * The music now (restored or not) is what is saved: nothing is written until it changes. 1 = restored */
static int autosave_boot(int allowed)
{
    int rc = 0;
#if FELUCCA_FLASH
    if (flash_ok && allowed && !(ui_prefs & PREF_RESTORE_OFF)) {
        int n;
        proj_wire_gen++;
        n = st_load(OBJ_AUTOSAVE, &proj_wire, sizeof proj_wire);
#if FELUCCA_UNLEASHED
        if (n <= 0)
            n = st_load_pair(0xE5000u, 0xE6000u, 9u, &proj_wire, PROJ_STORE_SIZE);
#endif
        if (n > 0 && proj_import(&proj_scratch, &proj_wire, n)) {
            proj_bound(&proj_scratch);
            if (!project_restore_runtime(&proj_scratch)) {
                ui_message("RESTORED");
                rc = 1;
            }
        }
    }
#else
    (void)allowed;
#endif
    as.saved = as.seen = autosave_sig();
    as.t = fm1_ms;
    proj_kept_now();
#if FELUCCA_UNLEASHED
    {
        uint32_t k;
        for (k = 0u; k < NTRK; k++)
            ul_preset_base_capture(&trk[k]);
    }
#endif
    return rc;
}

#if FELUCCA_FLASH
_Static_assert(sizeof(project_store_t) <= ST_PAYLOAD_MAX, "project does not fit one flash sector");
_Static_assert(sizeof(persist_t) <= ST_SINGLE_MAX, "settings do not fit one flash sector");
#endif

#if FELUCCA_UNLEASHED
#include "unleashed/ul_f12_ulp3.h"

/* Helper: reset unloaded/missing optional .f12 extension blocks to clean defaults */
static void proj_f12_reset_ext_defaults(void)
{
    uint32_t k;
    parts_reset_defaults();
    memset(&ul_ext, 0, sizeof ul_ext);
    ul_ext_ins2_normalize();
    memset(sk_step, 0, sizeof sk_step);
    memset(sk_song_snd, 0, sizeof sk_song_snd);
    for (k = 0u; k < NTRK; k++) {
        sk_nd_fired[k] = 0xFFFFu;
        sk_seq_k[k] = sk_seq_tm[k] = 0u;
        sk_seq_h2[k] = 0u;
        sk_seq_rev[k] = 0u;
        sk_thr_rel[k] = 0u;
        for (uint32_t i = 0u; i < 4u; i++) sk_thr_off[k][i] = sk_thr_cur[k][i] = 0;
    }
    sk_thr_held = 0u;
    for (k = 0u; k < SK_STRUM_Q; k++) sk_strum_q[k].active = 0u;

    memset(&ts_cfg, 0, sizeof ts_cfg);
    memset(ts_step_acc, 0, sizeof ts_step_acc);
    memset(ts_acc_cur, 0, sizeof ts_acc_cur);
    ts_rt.inited = 0u;
    ts_ensure_defaults();
    for (k = 0u; k < NTRK; k++) ts_dx7_sel[k] = 0u;

    memset(&sgen, 0, sizeof sgen);
    sgen_ensure_defaults();

    memset(ul_smat, 0, sizeof ul_smat);
    memset(ul_opq, 0, sizeof ul_opq);
    memset(&ul_mpe_cfg, 0, sizeof ul_mpe_cfg);
    ul_mpe_inited = 0u;
    ul_mpe_ensure_defaults();
    for (k = 0u; k < NTRK; k++) ul_smat_refresh_flags(k);

    memset(ul_kmpx_cfg, 0, sizeof ul_kmpx_cfg);
    memset(ul_flav_cfg, 0, sizeof ul_flav_cfg);
    memset(ul_nlock, 0, sizeof ul_nlock);
    memset(ul_nlock_ui_note, 0, sizeof ul_nlock_ui_note);
    memset(ul_nlock_ui_oct, 0, sizeof ul_nlock_ui_oct);
    memset(ul_nlock_ui_page, 0, sizeof ul_nlock_ui_page);
    memset(ul_nlock_ui_var, 0, sizeof ul_nlock_ui_var);
    memset(ul_kmpx_ui_sel, 0, sizeof ul_kmpx_ui_sel);
    memset(ul_kmpx_ui_mode, 0, sizeof ul_kmpx_ui_mode);
    memset(ul_smat_ui_slot, 0, sizeof ul_smat_ui_slot);
    ul_modpro_inited = 0u;
    ul_modpro_ensure_defaults();
#ifdef UL_NLOCK_V2_DEFINED
    memset(ul_nlock_vars, 0, sizeof ul_nlock_vars);
    ul_nlock_v2_inited = 0u;
    ul_nlock_v2_ensure_defaults();
#endif

    memset(ul_ar_cfg, 0, sizeof ul_ar_cfg);
    memset(ul_zdf_v, 0, sizeof ul_zdf_v);
    memset(ul_t2_blk, 0, sizeof ul_t2_blk);

    memset(ul_lfo_shp, 0, sizeof ul_lfo_shp);
    memset(ul_mseg_cfg, 0, sizeof ul_mseg_cfg);
    memset(ul_mseg_rt, 0, sizeof ul_mseg_rt);
    memset(ul_mlane_cfg, 0, sizeof ul_mlane_cfg);
    memset(ul_mlane_val, 0, sizeof ul_mlane_val);
    memset(ul_mlane_rt, 0, sizeof ul_mlane_rt);
    memset(ul_spice_cfg, 0, sizeof ul_spice_cfg);
    memset(ul_spice_mod_off, 0, sizeof ul_spice_mod_off);

    memset(ul_dual_cfg, 0, sizeof ul_dual_cfg);
    memset(ul_dual_v, 0, sizeof ul_dual_v);
    memset(ul_dual_telem, 0, sizeof ul_dual_telem);

    memset(ul_xyz_cfg, 0, sizeof ul_xyz_cfg);
    memset(ul_xyz_cur, 0, sizeof ul_xyz_cur);
    memset(ul_voc_cfg, 0, sizeof ul_voc_cfg);
    memset(ul_voc_trk_buf, 0, sizeof ul_voc_trk_buf);
    memset(ul_voc_telem, 0, sizeof ul_voc_telem);
    memset(ul_voc_bypassed, 0, sizeof ul_voc_bypassed);
    ul_ain_w = ul_ain_r = 0u;
    ul_voc_ext_active_frames = 0u;

    memset(ul_ins3, 0, sizeof ul_ins3);
    memset(ul_usr_pend, 0, sizeof ul_usr_pend);
    memset(ul_arp_cfg, 0, sizeof ul_arp_cfg);
    memset(ul_arp_rt, 0, sizeof ul_arp_rt);

    memset(ul_sing_cfg, 0, sizeof ul_sing_cfg);
    memset(ul_sing_rt, 0, sizeof ul_sing_rt);
    memset(ul_h8_cfg, 0, sizeof ul_h8_cfg);
    memset(ul_lv_cfg, 0, sizeof ul_lv_cfg);
    memset(ul_lv_rt, 0, sizeof ul_lv_rt);

    memset(ul_sx2_cfg, 0, sizeof ul_sx2_cfg);
    memset(ul_sx2_active, 0, sizeof ul_sx2_active);
    memset(ul_sx2_wt_bind, 0, sizeof ul_sx2_wt_bind);

    memset(ul_wpt_cfg, 0, sizeof ul_wpt_cfg);
    memset(ul_h8_tmpl_cfg, 0, sizeof ul_h8_tmpl_cfg);
#ifdef UNLEASHED_UL_MODX_STATE_H
    ul_modx_reset_all();
#endif
#ifdef UNLEASHED_UL_FFB914_H
    ul_ffb914_reset_all();
#endif
    memset(ul_fav_slots, 0, sizeof ul_fav_slots);
    memset(ul_tape_cfg, 0, sizeof ul_tape_cfg);

    memset(lfo2_cfg, 0, sizeof lfo2_cfg);
    lfo2_ensure_defaults();
    memset(cext_cfg, 0, sizeof cext_cfg);
    memset(crv_filt, 0, sizeof crv_filt);
    for (k = 0u; k < NTRK; k++) ul_slc_user_pat[k] = 0x5555u;

    memset(&mifx, 0, sizeof mifx);
    mifx_ensure_defaults();

    memset(ul_vitalis_dual, 0, sizeof ul_vitalis_dual);
    memset(ul_lfo_v100, 0, sizeof ul_lfo_v100);
    memset(ul_draw_flt, 0, sizeof ul_draw_flt);
    memset(ul_ins_v100, 0, sizeof ul_ins_v100);
    memset(&ul_scene_mat, 0, sizeof ul_scene_mat);
    memset(ul_user_dsp_cfg, 0, sizeof ul_user_dsp_cfg);
    memset(ul_osc_view_mode, 0, sizeof ul_osc_view_mode);
    ul_v100_ensure_defaults();
#ifdef UNLEASHED_UL_ENV_LFO_PRO_H
    ul_env_lfo_pro_reset();
#endif
    memset(ul_smat_via, 0, sizeof ul_smat_via);
    memset(ul_smat_key_lo, 0, sizeof ul_smat_key_lo);
    memset(ul_smat_key_hi, 0, sizeof ul_smat_key_hi);
#ifdef UL_STEP_MOD_H
    ul_smod_reset();
#endif
#ifdef UL_CHORD_COND_H
    ul_ccond_reset();
#endif
#ifdef UL_CANON_H
    ul_canon_reset();
#endif
#ifdef UL_POLYRHYTHM_H
    memset(ul_poly_clk, 0, sizeof ul_poly_clk);
#endif
#ifdef UL_STEP_MPE_H
    ul_smpe_reset();
#endif
#ifdef UL_AI_SEQ_H
    memset(&ul_groove_tensor, 0, sizeof ul_groove_tensor);
#endif
#ifdef UL_SEQ_PRO_RT_H
    ul_seq_arb_mask = UL_SEQ_ARB_DEFAULT;
    ul_seq_link_lmid = 1u;
#endif
#ifdef UNLEASHED_UL_TUBE_RACK_H
    ul_tube_rack_init();
#endif
#ifdef UNLEASHED_UL_DUELL_VA_H
    ul_duell_va_init();
#endif
#ifdef UNLEASHED_UL_AMBI_VBAP_H
    ul_spatial_init();
#endif
#ifdef UNLEASHED_UL_FEM_CAVITY3D_H
    ul_fem_trk_init();
#endif
#ifdef UNLEASHED_UL_ADD512_NEON_H
    for (uint32_t ti_a = 0u; ti_a < 8u; ti_a++) {
        ul_add64_density[ti_a] = 0u;
        ul_add64_sethares[ti_a] = 0u;
    }
#endif
#ifdef UNLEASHED_UL_WAVESCAN_H
    ul_ws_init();
#endif
#ifdef WSEQ_USR_NSEQ
    wseq_usr_inited = 0u;
    wseq_ensure_usr_defaults();
    for (uint32_t ti_p = 0u; ti_p < NTRK; ti_p++) wseq_trk_cfg[ti_p].sync_div = 0u;
#endif
#if FELUCCA_SLICE
    slc_scfg_inited = 0u;
    slc_scfg_ensure();
    for (uint32_t ti_p = 0u; ti_p < NTRK; ti_p++) slc_timelock[ti_p] = 0u;
#endif
#ifdef UNLEASHED_ENG_SEEDS_C
    for (uint32_t ti_p = 0u; ti_p < NTRK; ti_p++) {
        memset(&seeds_trk_cfg[ti_p], 0, sizeof(seeds_trk_cfg[ti_p]));
        seeds_ensure_cfg(ti_p);
    }
#endif
#ifdef VEC_NW
    for (uint32_t ti_p = 0u; ti_p < NTRK; ti_p++) {
        memset(&vec_trk_cfg[ti_p], 0, sizeof(vec_trk_cfg[ti_p]));
        vec_ensure_cfg(ti_p);
    }
#endif
#ifdef UNLEASHED_UL_WHEEL_B3_C
    for (uint32_t ti_p = 0u; ti_p < NTRK; ti_p++) ul_wheel_b3_reset(ti_p);
#endif
#ifdef UNLEASHED_ENG_SUBHARM_C
    for (uint32_t ti_p = 0u; ti_p < NTRK; ti_p++) ul_subharm_reset(ti_p);
#endif
}

static uint32_t proj_save_f12(uint8_t *buf, uint32_t cap)
{
    ul_tlv_wr_t w;
    uint32_t h_top, h_sub, f, i, t, k;
    step_t empty_step;

    if (!buf || cap < F12_HDR_SZ)
        return 0u;

    memset(&empty_step, 0, sizeof empty_step);
    empty_step.time = ST_REST;

    ul_tlv_wr_init(&w, buf, cap, F12_HDR_SZ);

    f = motion_guard();

    /* 1. CORE: globals, sel, parts masks, mch, name, macros */
    h_top = ul_tlv_begin(&w, "CORE");
    {
        char nm[PROJ_NAME_LEN];
        uint32_t nlen = (uint32_t)str_len(proj_name);
        if (nlen > PROJ_NAME_LEN) nlen = PROJ_NAME_LEN;
        memset(nm, 0, sizeof nm);
        if (nlen) memcpy(nm, proj_name, nlen);

        ul_tlv_put_u16(&w, (uint16_t)G_COUNT);
        ul_tlv_put_u16(&w, (uint16_t)song.sel);
        ul_tlv_put_u8(&w, (uint8_t)parts_off_mask());
        ul_tlv_put_u8(&w, (uint8_t)parts_lyr_mask());
        ul_tlv_put_u8(&w, (uint8_t)parts_spl_lo());
        ul_tlv_put_u8(&w, (uint8_t)parts_spl_hi());
        ul_tlv_put_u8(&w, (uint8_t)P_COUNT);
        ul_tlv_put_u8(&w, (uint8_t)NTRK);
        ul_tlv_put_u16(&w, 0u);
        for (i = 0u; i < G_COUNT; i++)
            ul_tlv_put_u16(&w, (uint16_t)song.g[i]);
        for (i = 0u; i < NTRK; i++)
            ul_tlv_put_u8(&w, song.mch[i]);
        ul_tlv_put_bytes(&w, nm, PROJ_NAME_LEN);
        for (i = 0u; i < NTRK; i++)
            for (k = 0u; k < 8u; k++)
                ul_tlv_put_u8(&w, (uint8_t)ul_mac_v[i][k]);
    }
    ul_tlv_end(&w, h_top);

    /* 2. TRKS: per-track sound, sparse step_t, sparse sk_step, fm6 */
    h_top = ul_tlv_begin(&w, "TRKS");
    for (t = 0u; t < NTRK; t++) {
        uint8_t fm6[FM6_PACKED];
        uint16_t st_cnt = 0u, sk_cnt = 0u;
        h_sub = ul_tlv_begin(&w, "TRK0");
        ul_tlv_put_u8(&w, (uint8_t)t);
        ul_tlv_put_u8(&w, trk[t].eng_req);
        ul_tlv_put_u8(&w, trk[t].preset);
        ul_tlv_put_u8(&w, trk[t].user);
        ul_tlv_put_u8(&w, trk_init_flag[t]);
        ul_tlv_put_u8(&w, 0u);
        ul_tlv_put_u16(&w, trk_ext_lib[t]);
        ul_tlv_put_u16(&w, (uint16_t)P_COUNT);
        for (k = 0u; k < P_COUNT; k++)
            ul_tlv_put_u16(&w, (uint16_t)motion_base_value(&trk[t], k));
        fm6_pack(fm6_patch[t], fm6);
        ul_tlv_put_bytes(&w, fm6, FM6_PACKED);

        for (i = 0u; i < NSTEP; i++)
            if (memcmp(&trk[t].step[i], &empty_step, sizeof(step_t)) != 0)
                st_cnt++;
        ul_tlv_put_u16(&w, (uint16_t)NSTEP);
        ul_tlv_put_u16(&w, st_cnt);
        for (i = 0u; i < NSTEP; i++) {
            if (memcmp(&trk[t].step[i], &empty_step, sizeof(step_t)) != 0) {
                ul_tlv_put_u16(&w, (uint16_t)i);
                ul_tlv_put_bytes(&w, &trk[t].step[i], sizeof(step_t));
            }
        }

        for (i = 0u; i < NSTEP; i++)
            if (sk_step[t][i] != 0u)
                sk_cnt++;
        ul_tlv_put_u16(&w, sk_cnt);
        for (i = 0u; i < NSTEP; i++) {
            if (sk_step[t][i] != 0u) {
                ul_tlv_put_u16(&w, (uint16_t)i);
                ul_tlv_put_u16(&w, sk_step[t][i]);
            }
        }
        ul_tlv_end(&w, h_sub);
    }
    ul_tlv_end(&w, h_top);

    /* 3. SEQX: chain, motion, sgen (GEN LAB), ts_cfg/ts_step_acc, ul_arp_cfg, ul_mlane, ul_spice, sk_song_snd */
    h_top = ul_tlv_begin(&w, "SEQX");
    ul_tlv_write_chunk(&w, "CHIN", &chain_config, sizeof chain_config);
    ul_tlv_write_chunk(&w, "MOTN", &motion, sizeof motion);
    ul_tlv_write_chunk(&w, "SGEN", &sgen, sizeof sgen);
    {
        uint16_t n_acc = 0u;
        h_sub = ul_tlv_begin(&w, "TESS");
        /* v5.57 versioned TSV2 header (legacy unversioned TESS still loaded cleanly below) */
        ul_tlv_put_bytes(&w, "TSV2", 4u);
        ul_tlv_put_u16(&w, (uint16_t)sizeof ts_cfg);
        ul_tlv_put_bytes(&w, &ts_cfg, sizeof ts_cfg);
        ul_tlv_put_u8(&w, (uint8_t)NTRK);
        for (t = 0u; t < NTRK; t++)
            for (i = 0u; i < NSTEP; i++)
                if (ts_step_acc[t][i] != 0) n_acc++;
        ul_tlv_put_u16(&w, n_acc);
        for (t = 0u; t < NTRK; t++)
            for (i = 0u; i < NSTEP; i++)
                if (ts_step_acc[t][i] != 0) {
                    ul_tlv_put_u8(&w, (uint8_t)t);
                    ul_tlv_put_u16(&w, (uint16_t)i);
                    ul_tlv_put_u8(&w, (uint8_t)ts_step_acc[t][i]);
                }
        ul_tlv_end(&w, h_sub);
        /* v5.57 GLAB subchunk: unified 40-engine GEN LAB PRO + FL-GEN-EDIT + DX7 bank meta */
        h_sub = ul_tlv_begin(&w, "GLAB");
        ul_tlv_put_bytes(&w, "GLB1", 4u);
        ul_tlv_put_u8(&w, (uint8_t)NTRK);
        ul_tlv_put_bytes(&w, ul_gen_trk, sizeof ul_gen_trk);
        ul_tlv_put_bytes(&w, ul_gen_expr, sizeof ul_gen_expr);
        ul_tlv_put_bytes(&w, ul_gen_quad, sizeof ul_gen_quad);
        ul_tlv_put_bytes(&w, ul_gen_row12, sizeof ul_gen_row12);
        ul_tlv_put_bytes(&w, ul_gen_life16, sizeof ul_gen_life16);
        ul_tlv_put_bytes(&w, ts_dx7_sel, sizeof ts_dx7_sel);
        ul_tlv_put_u32(&w, ts_dx7_used);
        ul_tlv_end(&w, h_sub);
    }
    ul_tlv_write_chunk(&w, "ARPC", ul_arp_cfg, sizeof ul_arp_cfg);
    {
        uint16_t n_ml = 0u;
        uint32_t l;
        h_sub = ul_tlv_begin(&w, "MLAN");
        ul_tlv_put_bytes(&w, ul_mlane_cfg, sizeof ul_mlane_cfg);
        ul_tlv_put_u8(&w, (uint8_t)NTRK);
        ul_tlv_put_u8(&w, (uint8_t)UL_MLANES);
        for (t = 0u; t < NTRK; t++)
            for (l = 0u; l < UL_MLANES; l++)
                for (i = 0u; i < NSTEP; i++)
                    if (ul_mlane_val[t][l][i] != 0) n_ml++;
        ul_tlv_put_u16(&w, n_ml);
        for (t = 0u; t < NTRK; t++)
            for (l = 0u; l < UL_MLANES; l++)
                for (i = 0u; i < NSTEP; i++)
                    if (ul_mlane_val[t][l][i] != 0) {
                        ul_tlv_put_u8(&w, (uint8_t)t);
                        ul_tlv_put_u8(&w, (uint8_t)l);
                        ul_tlv_put_u16(&w, (uint16_t)i);
                        ul_tlv_put_u8(&w, (uint8_t)ul_mlane_val[t][l][i]);
                    }
        ul_tlv_end(&w, h_sub);
    }
    ul_tlv_write_chunk(&w, "SPIC", ul_spice_cfg, sizeof ul_spice_cfg);
    ul_tlv_write_chunk(&w, "FXRT", &ul_fx_route, sizeof ul_fx_route);
    ul_tlv_write_chunk(&w, "XMRP", &ul_xmorph, sizeof ul_xmorph);
#ifdef UNLEASHED_UL_ENV_LFO_PRO_H
    {
        uint8_t elpr_buf[sizeof ul_env_pro + sizeof ul_lfo_pro + sizeof ul_envf_pro + sizeof ul_mseg_sync];
        uint32_t eoff = 0u;
        memcpy(elpr_buf + eoff, ul_env_pro, sizeof ul_env_pro); eoff += (uint32_t)sizeof ul_env_pro;
        memcpy(elpr_buf + eoff, ul_lfo_pro, sizeof ul_lfo_pro); eoff += (uint32_t)sizeof ul_lfo_pro;
        memcpy(elpr_buf + eoff, ul_envf_pro, sizeof ul_envf_pro); eoff += (uint32_t)sizeof ul_envf_pro;
        memcpy(elpr_buf + eoff, ul_mseg_sync, sizeof ul_mseg_sync); eoff += (uint32_t)sizeof ul_mseg_sync;
        ul_tlv_write_chunk(&w, "ELPR", elpr_buf, eoff);
    }
    {
        uint8_t smx4_buf[sizeof ul_smat_via + sizeof ul_smat_key_lo + sizeof ul_smat_key_hi + sizeof ul_smat_slew];
        uint32_t soff = 0u;
        memcpy(smx4_buf + soff, ul_smat_via, sizeof ul_smat_via); soff += (uint32_t)sizeof ul_smat_via;
        memcpy(smx4_buf + soff, ul_smat_key_lo, sizeof ul_smat_key_lo); soff += (uint32_t)sizeof ul_smat_key_lo;
        memcpy(smx4_buf + soff, ul_smat_key_hi, sizeof ul_smat_key_hi); soff += (uint32_t)sizeof ul_smat_key_hi;
        memcpy(smx4_buf + soff, ul_smat_slew, sizeof ul_smat_slew); soff += (uint32_t)sizeof ul_smat_slew;
        ul_tlv_write_chunk(&w, "SMX4", smx4_buf, soff);
    }
#endif
#ifdef UNLEASHED_UL_TUBE_RACK_H
    {
        uint8_t tb[8u * 6u];
        for (t = 0u; t < 8u; t++) {
            tb[t * 6u + 0u] = ul_tube_rack[t].model;
            tb[t * 6u + 1u] = ul_tube_rack[t].adaa2;
            tb[t * 6u + 2u] = ul_tube_rack[t].drive;
            tb[t * 6u + 3u] = ul_tube_rack[t].bias;
            tb[t * 6u + 4u] = ul_tube_rack[t].sag;
            tb[t * 6u + 5u] = ul_tube_rack[t].mix;
        }
        ul_tlv_write_chunk(&w, "TUBR", tb, (uint32_t)sizeof tb);
    }
#endif
#ifdef UNLEASHED_UL_DUELL_VA_H
    {
        uint8_t db[8u * 6u];
        for (t = 0u; t < 8u; t++) {
            db[t * 6u + 0u] = ul_duell_va[t].enabled;
            db[t * 6u + 1u] = ul_duell_va[t].self_osc;
            db[t * 6u + 2u] = ul_duell_va[t].wavefold;
            db[t * 6u + 3u] = ul_duell_va[t].bass_guard;
            db[t * 6u + 4u] = ul_duell_va[t].unison_n;
            db[t * 6u + 5u] = ul_duell_va[t].unison_detune;
        }
        ul_tlv_write_chunk(&w, "DLVA", db, (uint32_t)sizeof db);
    }
#endif
#ifdef UNLEASHED_UL_AMBI_VBAP_H
    {
        uint8_t sb[8u * 4u];
        for (t = 0u; t < 8u; t++) {
            sb[t * 4u + 0u] = ul_spatial_cfg[t].mode;
            sb[t * 4u + 1u] = ul_spatial_cfg[t].az_q7;
            sb[t * 4u + 2u] = ul_spatial_cfg[t].el_q7;
            sb[t * 4u + 3u] = ul_spatial_cfg[t].rsv;
        }
        ul_tlv_write_chunk(&w, "SPAT", sb, (uint32_t)sizeof sb);
    }
#endif
#ifdef UNLEASHED_UL_FEM_CAVITY3D_H
    {
        uint8_t fb[8u * 5u];
        for (t = 0u; t < 8u; t++) {
            fb[t * 5u + 0u] = ul_fem_trk[t].enabled;
            fb[t * 5u + 1u] = ul_fem_trk[t].cav_id;
            fb[t * 5u + 2u] = ul_fem_trk[t].scale_q7;
            fb[t * 5u + 3u] = ul_fem_trk[t].damp_q7;
            fb[t * 5u + 4u] = ul_fem_trk[t].mix;
        }
        ul_tlv_write_chunk(&w, "FEM3", fb, (uint32_t)sizeof fb);
    }
#endif
#ifdef UNLEASHED_UL_ADD512_NEON_H
    {
        uint8_t ab[16];
        for (t = 0u; t < 8u; t++) {
            ab[t] = ul_add64_density[t];
            ab[8u + t] = ul_add64_sethares[t];
        }
        ul_tlv_write_chunk(&w, "ADD5", ab, (uint32_t)sizeof ab);
    }
#endif
#ifdef WSEQ_USR_NSEQ
    {
        uint8_t wb[4u * (1u + 16u * 5u) + NTRK];
        uint32_t o = 0u;
        wseq_ensure_usr_defaults();
        for (uint32_t u = 0u; u < 4u; u++) {
            wb[o++] = wseq_usr_seq[u].n;
            for (k = 0u; k < 16u; k++) {
                wb[o++] = wseq_usr_seq[u].st[k].wave;
                wb[o++] = (uint8_t)((int32_t)wseq_usr_seq[u].st[k].semi + 24);
                wb[o++] = wseq_usr_seq[u].st[k].lvl;
                wb[o++] = wseq_usr_seq[u].st[k].xfade_shape;
                wb[o++] = wseq_usr_seq[u].st[k].dur_q4;
            }
        }
        for (t = 0u; t < NTRK; t++) wb[o++] = wseq_trk_cfg[t].sync_div;
        ul_tlv_write_chunk(&w, "WSEQ", wb, o);
    }
#endif
#if FELUCCA_SLICE
    {
        uint8_t sb[NTRK * (SLC_AUTO * 4u + 1u)];
        uint32_t o = 0u;
        slc_scfg_ensure();
        for (t = 0u; t < NTRK; t++) {
            sb[o++] = slc_timelock[t] ? 1u : 0u;
            for (k = 0u; k < SLC_AUTO; k++) {
                sb[o++] = (uint8_t)((int32_t)slc_scfg[t][k].pitch_st + 24);
                sb[o++] = slc_scfg[t][k].gain;
                sb[o++] = slc_scfg[t][k].rev;
                sb[o++] = slc_scfg[t][k].choke_grp;
            }
        }
        ul_tlv_write_chunk(&w, "SLCF", sb, o);
    }
#endif
#ifdef UNLEASHED_ENG_SEEDS_C
    {
        /* Per track: 6 flags + 4*2 ms + 4*(4 ratio + 4 amp + mod + color) = 54 B */
        uint8_t sdb[NTRK * 54u];
        uint32_t o = 0u;
        for (t = 0u; t < NTRK; t++) {
            seeds_ensure_cfg(t);
            const seeds_trk_cfg_t *sc = &seeds_trk_cfg[t];
            sdb[o++] = sc->custom_wp_en ? 1u : 0u;
            sdb[o++] = sc->wp_auto_traj ? 1u : 0u;
            sdb[o++] = sc->wp_loop;
            sdb[o++] = sc->seed_env_mode;
            sdb[o++] = sc->seed_decay;
            sdb[o++] = sc->stereo_spread;
            for (k = 0u; k < 4u; k++) {
                sdb[o++] = (uint8_t)(sc->wp_ms[k] & 0xFFu);
                sdb[o++] = (uint8_t)((sc->wp_ms[k] >> 8) & 0xFFu);
            }
            for (uint32_t wi = 0u; wi < 4u; wi++) {
                const seeds_wp_t *wp = &sc->wp[wi];
                for (k = 0u; k < 4u; k++)
                    sdb[o++] = (uint8_t)clamp((int32_t)((wp->ratio[k] - 0.125f) * (255.0f / 15.875f) + 0.5f), 0, 255);
                for (k = 0u; k < 4u; k++)
                    sdb[o++] = (uint8_t)clamp((int32_t)(wp->amp[k] * 255.0f + 0.5f), 0, 255);
                sdb[o++] = (uint8_t)clamp((int32_t)(wp->mod_depth * (255.0f / 1.5f) + 0.5f), 0, 255);
                sdb[o++] = (uint8_t)clamp((int32_t)(wp->color * 255.0f + 0.5f), 0, 255);
            }
        }
        ul_tlv_write_chunk(&w, "SEED", sdb, o);
    }
#endif
#ifdef VEC_NW
    {
        /* Per track: 2 flags + 4x + 4y + 4*2 ms = 18 B */
        uint8_t vb[NTRK * 18u];
        uint32_t o = 0u;
        for (t = 0u; t < NTRK; t++) {
            vec_ensure_cfg(t);
            const vec_trk_cfg_t *vc = &vec_trk_cfg[t];
            vb[o++] = vc->env4_en ? 1u : 0u;
            vb[o++] = vc->env4_loop;
            for (k = 0u; k < 4u; k++) vb[o++] = (uint8_t)((int32_t)vc->env4_x[k] + 64);
            for (k = 0u; k < 4u; k++) vb[o++] = (uint8_t)((int32_t)vc->env4_y[k] + 64);
            for (k = 0u; k < 4u; k++) {
                vb[o++] = (uint8_t)(vc->env4_ms[k] & 0xFFu);
                vb[o++] = (uint8_t)((vc->env4_ms[k] >> 8) & 0xFFu);
            }
        }
        ul_tlv_write_chunk(&w, "VEC4", vb, o);
    }
#endif
#ifdef UNLEASHED_UL_WHEEL_B3_C
    {
        uint8_t b3[NTRK * 12u];
        uint32_t o = 0u;
        for (t = 0u; t < NTRK; t++) {
            wheel_b3_custom_t wc;
            ul_wheel_b3_get(t, &wc);
            b3[o++] = wc.custom_en ? 1u : 0u;
            for (k = 0u; k < 9u; k++) b3[o++] = wc.bars[k];
            b3[o++] = wc.cv_override;
            b3[o++] = wc.leslie_mic;
        }
        ul_tlv_write_chunk(&w, "B3CW", b3, o);
    }
#endif
#ifdef UNLEASHED_ENG_SUBHARM_C
    {
        uint8_t sh[NTRK * 9u];
        uint32_t o = 0u;
        for (t = 0u; t < NTRK; t++) {
            sh[o++] = subharm_trk_cfg[t].custom_en ? 1u : 0u;
            for (k = 0u; k < 4u; k++) sh[o++] = subharm_trk_cfg[t].div[k];
            for (k = 0u; k < 4u; k++) sh[o++] = subharm_trk_cfg[t].lvl[k];
        }
        ul_tlv_write_chunk(&w, "SHDV", sh, o);
    }
#endif
    {
        uint8_t ir[NTRK];
        for (t = 0u; t < NTRK; t++) ir[t] = ul_convl_trk_usr_sel[t];
        ul_tlv_write_chunk(&w, "IRCV", ir, NTRK);
    }
    {
        uint8_t fv[1u + NTRK * 51u];
        uint32_t o = 0u;
        fv[o++] = ul_sss_enabled ? 1u : 0u;
        for (t = 0u; t < NTRK; t++) {
            fv[o++] = ul_flavour[t].flavour;
            fv[o++] = (uint8_t)(ul_flavour[t].lock_mask & 0xFFu);
            fv[o++] = (uint8_t)((ul_flavour[t].lock_mask >> 8) & 0x0Fu);
            for (k = 0u; k < 12u; k++) {
                fv[o++] = (uint8_t)(ul_flavour[t].lock[k].cut + 64);
                fv[o++] = (uint8_t)(ul_flavour[t].lock[k].shp + 64);
                fv[o++] = (uint8_t)(ul_flavour[t].lock[k].pan + 64);
                fv[o++] = (uint8_t)(ul_flavour[t].lock[k].dec + 64);
            }
        }
        ul_tlv_write_chunk(&w, "FLVK", fv, o);
    }
    {
        uint32_t h_sq = ul_tlv_begin(&w, "SEQP");
        uint8_t seq_ver = 1u;
        ul_tlv_put_u8(&w, seq_ver);
#ifdef UL_SEQ_PRO_RT_H
        ul_tlv_put_u8(&w, ul_seq_arb_mask);
        ul_tlv_put_u8(&w, ul_seq_link_lmid);
#else
        ul_tlv_put_u8(&w, 0u);
        ul_tlv_put_u8(&w, 1u);
#endif
#ifdef UL_AI_SEQ_H
        ul_tlv_put_u8(&w, ul_groove_tensor.feel_idx);
        ul_tlv_put_u8(&w, ul_groove_tensor.intensity);
#else
        ul_tlv_put_u8(&w, 0u);
        ul_tlv_put_u8(&w, 0u);
#endif
#ifdef UL_CHORD_COND_H
        ul_tlv_put_u16(&w, (uint16_t)sizeof ul_ccond);
        ul_tlv_put_bytes(&w, &ul_ccond, (uint32_t)sizeof ul_ccond);
#else
        ul_tlv_put_u16(&w, 0u);
#endif
#ifdef UL_CANON_H
        ul_tlv_put_u16(&w, (uint16_t)sizeof ul_canon);
        ul_tlv_put_bytes(&w, ul_canon, (uint32_t)sizeof ul_canon);
#else
        ul_tlv_put_u16(&w, 0u);
#endif
#ifdef UL_POLYRHYTHM_H
        ul_tlv_put_u16(&w, (uint16_t)sizeof ul_poly_clk);
        ul_tlv_put_bytes(&w, ul_poly_clk, (uint32_t)sizeof ul_poly_clk);
#else
        ul_tlv_put_u16(&w, 0u);
#endif
#ifdef UL_STEP_MOD_H
        {
            uint16_t n_sm = 0u;
            uint32_t st, ch;
            for (t = 0u; t < 8u; t++)
                for (st = 0u; st < 1024u; st++)
                    if (ul_smod.mod[t][st]) n_sm++;
            ul_tlv_put_u16(&w, n_sm);
            for (t = 0u; t < 8u; t++)
                for (st = 0u; st < 1024u; st++)
                    if (ul_smod.mod[t][st]) {
                        ul_tlv_put_u8(&w, (uint8_t)t);
                        ul_tlv_put_u16(&w, (uint16_t)st);
                        ul_tlv_put_u16(&w, ul_smod.mod[t][st]);
                    }
            uint16_t n_ch = 0u;
            for (t = 0u; t < 8u; t++)
                for (ch = 0u; ch < UL_SCHAIN_MAX; ch++)
                    if (ul_smod.chains[t][ch].active) n_ch++;
            ul_tlv_put_u16(&w, n_ch);
            for (t = 0u; t < 8u; t++)
                for (ch = 0u; ch < UL_SCHAIN_MAX; ch++)
                    if (ul_smod.chains[t][ch].active) {
                        ul_tlv_put_u8(&w, (uint8_t)t);
                        ul_tlv_put_bytes(&w, &ul_smod.chains[t][ch], (uint32_t)sizeof(ul_stoch_chain_t));
                    }
        }
#else
        ul_tlv_put_u16(&w, 0u);
        ul_tlv_put_u16(&w, 0u);
#endif
#ifdef UL_STEP_MPE_H
        ul_tlv_put_u8(&w, ul_smpe.enabled_mask);
        ul_tlv_put_u16(&w, ul_smpe.count);
        for (i = 0u; i < ul_smpe.count && i < UL_SMPE_MAX; i++)
            ul_tlv_put_bytes(&w, &ul_smpe.rec[i], (uint32_t)sizeof(ul_smpe_rec_t));
#else
        ul_tlv_put_u8(&w, 0u);
        ul_tlv_put_u16(&w, 0u);
#endif
        ul_tlv_end(&w, h_sq);
    }
    ul_tlv_write_chunk(&w, "ARPS", ul_arp_v536, sizeof ul_arp_v536);
    ul_tlv_write_chunk(&w, "ARPP", ul_arp_snap, sizeof ul_arp_snap);
#ifdef UNLEASHED_UL_STRING_ARTIC_H
    ul_tlv_write_chunk(&w, "SART", ul_sartic_cfg, sizeof ul_sartic_cfg);
#endif
#ifdef UNLEASHED_UL_WAVESCAN_H
    ul_tlv_write_chunk(&w, "WSH8", ul_h8_ws, sizeof ul_h8_ws);
    ul_tlv_write_chunk(&w, "WSVT", ul_vtl_ws, sizeof ul_vtl_ws);
#endif
    {
        uint8_t auto_buf[768];
        uint32_t auto_len = ul_auto_serialize(auto_buf, (uint32_t)sizeof auto_buf);
        if (auto_len > 0u)
            ul_tlv_write_chunk(&w, "AUTO", auto_buf, auto_len);
    }
    {
        uint16_t n_ss = 0u;
        uint32_t r;
        h_sub = ul_tlv_begin(&w, "SKSS");
        for (r = 0u; r < CHAIN_ROWS; r++)
            for (t = 0u; t < NTRK; t++)
                if (sk_song_snd[r][t].on) n_ss++;
        ul_tlv_put_u16(&w, n_ss);
        for (r = 0u; r < CHAIN_ROWS; r++)
            for (t = 0u; t < NTRK; t++)
                if (sk_song_snd[r][t].on) {
                    ul_tlv_put_u16(&w, (uint16_t)r);
                    ul_tlv_put_u8(&w, (uint8_t)t);
                    ul_tlv_put_bytes(&w, &sk_song_snd[r][t], sizeof(sk_song_snd_t));
                }
        ul_tlv_end(&w, h_sub);
    }
    ul_tlv_end(&w, h_top);

    /* 4. MODX: 40-slot SMAT, ModPro (Komplex/Flavour/NLock+vars), LFO_SHP, MSEG, AR, Waypoints, Tape, OPQ, MPE, LFO2/CEXT */
    h_top = ul_tlv_begin(&w, "MODX");
    {
        h_sub = ul_tlv_begin(&w, "SMAT");
        ul_tlv_put_u8(&w, (uint8_t)NTRK);
        ul_tlv_put_u8(&w, (uint8_t)UL_SMAT_SLOTS);
        ul_tlv_put_bytes(&w, ul_smat, sizeof ul_smat);
        ul_tlv_end(&w, h_sub);
    }
    ul_tlv_write_chunk(&w, "KMPX", ul_kmpx_cfg, sizeof ul_kmpx_cfg);
    ul_tlv_write_chunk(&w, "FLAV", ul_flav_cfg, sizeof ul_flav_cfg);
    {
        h_sub = ul_tlv_begin(&w, "NLOK");
        ul_tlv_put_u8(&w, (uint8_t)NTRK);
        ul_tlv_put_u8(&w, (uint8_t)UL_NLOCK_MAX);
#ifdef UL_NLOCK_V2_DEFINED
        ul_tlv_put_u8(&w, (uint8_t)UL_NLOCK_VAR_MAX);
#else
        ul_tlv_put_u8(&w, 0u);
#endif
        ul_tlv_put_u8(&w, 0u);
        ul_tlv_put_bytes(&w, ul_nlock, sizeof ul_nlock);
#ifdef UL_NLOCK_V2_DEFINED
        ul_tlv_put_bytes(&w, ul_nlock_vars, sizeof ul_nlock_vars);
#endif
        ul_tlv_put_bytes(&w, ul_nlock_ui_note, NTRK);
        ul_tlv_put_bytes(&w, ul_nlock_ui_oct, NTRK);
        ul_tlv_put_bytes(&w, ul_nlock_ui_page, NTRK);
        ul_tlv_put_bytes(&w, ul_nlock_ui_var, NTRK);
        ul_tlv_put_bytes(&w, ul_kmpx_ui_sel, NTRK);
        ul_tlv_put_bytes(&w, ul_kmpx_ui_mode, NTRK);
        ul_tlv_put_bytes(&w, ul_smat_ui_slot, NTRK);
        ul_tlv_end(&w, h_sub);
    }
    ul_tlv_write_chunk(&w, "LSHP", ul_lfo_shp, sizeof ul_lfo_shp);
    ul_tlv_write_chunk(&w, "MSEG", ul_mseg_cfg, sizeof ul_mseg_cfg);
    ul_tlv_write_chunk(&w, "ARCF", ul_ar_cfg, sizeof ul_ar_cfg);
    {
        h_sub = ul_tlv_begin(&w, "WPTS");
        ul_tlv_put_u8(&w, (uint8_t)NTRK);
        ul_tlv_put_u8(&w, (uint8_t)UL_FAV_N);
        ul_tlv_put_bytes(&w, ul_wpt_cfg, sizeof ul_wpt_cfg);
        ul_tlv_put_bytes(&w, ul_h8_tmpl_cfg, sizeof ul_h8_tmpl_cfg);
        ul_tlv_put_bytes(&w, ul_fav_slots, sizeof ul_fav_slots);
        ul_tlv_end(&w, h_sub);
    }
    ul_tlv_write_chunk(&w, "TAPE", ul_tape_cfg, sizeof ul_tape_cfg);
    {
        h_sub = ul_tlv_begin(&w, "OPQM");
        ul_tlv_put_u8(&w, (uint8_t)NTRK);
        ul_tlv_put_bytes(&w, ul_opq, sizeof ul_opq);
        ul_tlv_put_bytes(&w, &ul_mpe_cfg, sizeof ul_mpe_cfg);
        ul_tlv_end(&w, h_sub);
    }
    {
        h_sub = ul_tlv_begin(&w, "LFO2");
        ul_tlv_put_u8(&w, (uint8_t)NTRK);
        ul_tlv_put_bytes(&w, lfo2_cfg, sizeof lfo2_cfg);
        ul_tlv_put_bytes(&w, cext_cfg, sizeof cext_cfg);
        ul_tlv_end(&w, h_sub);
    }
    ul_tlv_end(&w, h_top);

    /* 5. ENGX: ul_ext, ul_ins3, ul_dual_cfg, ul_sx2_cfg+WTBL, h8, sing, lv, draw_flt, xyz, voc, usr_proj, mifx, v100, userdsp */
    h_top = ul_tlv_begin(&w, "ENGX");
    ul_tlv_write_chunk(&w, "ULEX", &ul_ext, sizeof ul_ext);
    ul_tlv_write_chunk(&w, "INS3", ul_ins3, sizeof ul_ins3);
    ul_tlv_write_chunk(&w, "DUAL", ul_dual_cfg, sizeof ul_dual_cfg);
#ifdef UNLEASHED_UL_MODX_STATE_H
    ul_tlv_write_chunk(&w, "MODX", ul_modx_cfg, sizeof ul_modx_cfg);
#endif
#ifdef UNLEASHED_UL_FFB914_H
    ul_tlv_write_chunk(&w, "F914", ul_ffb914_cfg, sizeof ul_ffb914_cfg);
#endif
    {
        h_sub = ul_tlv_begin(&w, "SX2C");
        ul_tlv_put_u8(&w, (uint8_t)NTRK);
        ul_tlv_put_bytes(&w, ul_sx2_cfg, sizeof ul_sx2_cfg);
        ul_tlv_put_bytes(&w, ul_sx2_active, sizeof ul_sx2_active);
        ul_tlv_end(&w, h_sub);
    }
    {
        uint16_t nw = 0u;
        uint32_t s, o;
        h_sub = ul_tlv_begin(&w, "WTBL");
        for (t = 0u; t < NTRK; t++)
            for (s = 0u; s < 2u; s++)
                for (o = 0u; o < 3u; o++)
                    if (ul_sx2_wt_bind[t][s][o].wt_hash || ul_sx2_wt_bind[t][s][o].wt_name[0])
                        nw++;
        ul_tlv_put_u16(&w, nw);
        for (t = 0u; t < NTRK; t++)
            for (s = 0u; s < 2u; s++)
                for (o = 0u; o < 3u; o++) {
                    const ul_sx2_wt_bind_t *wb = &ul_sx2_wt_bind[t][s][o];
                    if (wb->wt_hash || wb->wt_name[0]) {
                        ul_tlv_put_u8(&w, (uint8_t)t);
                        ul_tlv_put_u8(&w, (uint8_t)s);
                        ul_tlv_put_u8(&w, (uint8_t)o);
                        ul_tlv_put_u8(&w, 0u);
                        ul_tlv_put_u32(&w, wb->wt_hash);
                        ul_tlv_put_bytes(&w, wb->wt_name, 24u);
                    }
                }
        ul_tlv_end(&w, h_sub);
    }
    ul_tlv_write_chunk(&w, "H8CF", ul_h8_cfg, sizeof ul_h8_cfg);
    ul_tlv_write_chunk(&w, "SING", ul_sing_cfg, sizeof ul_sing_cfg);
    ul_tlv_write_chunk(&w, "LVCF", ul_lv_cfg, sizeof ul_lv_cfg);
    ul_tlv_write_chunk(&w, "DFLT", ul_draw_flt, sizeof ul_draw_flt);
    ul_tlv_write_chunk(&w, "XYZC", ul_xyz_cfg, sizeof ul_xyz_cfg);
    ul_tlv_write_chunk(&w, "VOCC", ul_voc_cfg, sizeof ul_voc_cfg);
    {
        ul_usr_proj_t us[UL_USR_SMP_SLOTS];
        uint32_t s;
        memset(us, 0, sizeof us);
        for (s = 0u; s < UL_USR_SMP_SLOTS; s++) {
            if (ul_usr_meta[s].loaded) {
                us[s].active = 1u;
                memcpy(us[s].name, ul_usr_meta[s].name, UL_USR_NAME_LEN);
                us[s].root16 = ul_usr_meta[s].root16;
                us[s].loop_on = ul_usr_meta[s].loop_on;
                us[s].loop_s = ul_usr_meta[s].loop_s;
                us[s].loop_e = ul_usr_meta[s].loop_e;
            } else {
                us[s] = ul_usr_pend[s];
            }
        }
        ul_tlv_write_chunk(&w, "USRP", us, sizeof us);
    }
    ul_tlv_write_chunk(&w, "MIFX", &mifx, sizeof mifx);
    {
        h_sub = ul_tlv_begin(&w, "V100");
        ul_tlv_put_u8(&w, (uint8_t)NTRK);
        ul_tlv_put_bytes(&w, ul_vitalis_dual, sizeof ul_vitalis_dual);
        ul_tlv_put_bytes(&w, ul_lfo_v100, sizeof ul_lfo_v100);
        ul_tlv_put_bytes(&w, ul_ins_v100, sizeof ul_ins_v100);
        ul_tlv_put_bytes(&w, &ul_scene_mat, sizeof ul_scene_mat);
        ul_tlv_put_bytes(&w, ul_osc_view_mode, sizeof ul_osc_view_mode);
        ul_tlv_end(&w, h_sub);
    }
    ul_tlv_write_chunk(&w, "UDSP", ul_user_dsp_cfg, sizeof ul_user_dsp_cfg);
    {
        h_sub = ul_tlv_begin(&w, "CRVF");
        ul_tlv_put_u8(&w, (uint8_t)NTRK);
        ul_tlv_put_bytes(&w, crv_filt, sizeof crv_filt);
        ul_tlv_put_bytes(&w, ul_slc_user_pat, sizeof ul_slc_user_pat);
        ul_tlv_end(&w, h_sub);
    }
    {
        h_sub = ul_tlv_begin(&w, "GENL");
        ul_tlv_put_u8(&w, 1u);
        ul_tlv_put_bytes(&w, &sgen, sizeof sgen);
        ul_tlv_put_bytes(&w, &sgen_th, sizeof sgen_th);
        ul_tlv_put_bytes(&w, &sgen_ma, sizeof sgen_ma);
        ul_tlv_put_bytes(&w, &sgen_sp, sizeof sgen_sp);
        ul_tlv_put_bytes(&w, &sgen_ch, sizeof sgen_ch);
        ul_tlv_put_u8(&w, sgen_l2d_custom);
        ul_tlv_put_bytes(&w, sgen_l2d_grid, sizeof sgen_l2d_grid);
        ul_tlv_end(&w, h_sub);
    }
    {
        uint32_t n_upnm = 0u;
        for (k = 0u; k < UP_SLOTS; k++)
            if (up_used(k) && up_long_name[k][0])
                n_upnm++;
        if (n_upnm > 0u) {
            h_sub = ul_tlv_begin(&w, "UPNM");
            ul_tlv_put_u8(&w, (uint8_t)n_upnm);
            for (k = 0u; k < UP_SLOTS; k++) {
                if (up_used(k) && up_long_name[k][0]) {
                    ul_tlv_put_u8(&w, (uint8_t)k);
                    ul_tlv_put_bytes(&w, up_long_name[k], 28u);
                }
            }
            ul_tlv_end(&w, h_sub);
        }
    }
    ul_tlv_end(&w, h_top);

    motion_unguard(f);

    if (w.overflow)
        return 0u;

    memcpy(buf, F12_MAGIC_STR, 4u);
    ul_f12_wr16(buf + 4u, (uint16_t)F12_VERSION);
    ul_f12_wr16(buf + 6u, (uint16_t)NTRK);
    ul_f12_wr32(buf + 8u, w.pos);
    ul_f12_wr32(buf + 12u, 0u);
    ul_f12_wr32(buf + 12u, ul_f12_hdr_crc32(buf, w.pos, 12u));
    return w.pos;
}

static int proj_load_f12(const uint8_t *buf, uint32_t len)
{
    uint16_t ver, hdr_ntrk;
    uint32_t total_len, crc_got, crc_exp, pos;
    char tag[4];
    const uint8_t *cd;
    uint32_t clen;
    int has_core = 0, has_trks = 0;
    uint32_t k, i;

    if (!buf || len < F12_HDR_SZ)
        return 0;
    if (memcmp(buf, F12_MAGIC_STR, 4u) != 0)
        return 0;
    ver = ul_f12_rd16(buf + 4u);
    hdr_ntrk = ul_f12_rd16(buf + 6u);
    total_len = ul_f12_rd32(buf + 8u);
    crc_got = ul_f12_rd32(buf + 12u);

    if (ver != F12_VERSION || hdr_ntrk == 0u || hdr_ntrk > 8u)
        return 0;
    if (total_len < F12_HDR_SZ || total_len > len)
        return 0;
    crc_exp = ul_f12_hdr_crc32(buf, total_len, 12u);
    if (crc_got != crc_exp)
        return 0;

    /* Pre-scan TLV framing and critical track engine validity before mutating runtime state */
    pos = F12_HDR_SZ;
    while (1) {
        int r = ul_tlv_next(buf, total_len, &pos, tag, &cd, &clen);
        if (r < 0) return 0;
        if (r == 0) break;
        if (memcmp(tag, "CORE", 4u) == 0) {
            if (clen < 12u) return 0;
            has_core = 1;
        } else if (memcmp(tag, "TRKS", 4u) == 0) {
            uint32_t sp = 0u;
            char stag[4];
            const uint8_t *sd;
            uint32_t slen;
            has_trks = 1;
            while (1) {
                int sr = ul_tlv_next(cd, clen, &sp, stag, &sd, &slen);
                if (sr < 0) return 0;
                if (sr == 0) break;
                if (memcmp(stag, "TRK0", 4u) == 0) {
                    if (slen < 10u) return 0;
                    if (sd[1] >= NENGINES) return 0;
                }
            }
        }
    }
    if (!has_core || !has_trks)
        return 0;

    /* Safe to swap live workstation state */
    mom_back(0);
    memset(drum_mute, 0, sizeof drum_mute);
    transport_req = 2;
    panic_req = (1u << NTRK) - 1u;
    fm1_irq_off();
    seq_stop();
    transport_req = 0;

    memset(motion_active, 0, sizeof motion_active);
    motion_base_valid = 0;
    chain_defaults(&chain_config);
    memset(&motion, 0, sizeof motion);
    ui.song_row = 0;

    for (k = 0u; k < NTRK; k++) {
        uint8_t de = (uint8_t)trk_def_engine(k);
        trk[k].eng_req = de;
        trk[k].preset = 0u;
        trk[k].user = 0u;
        trk_init_flag[k] = 0u;
        trk_ext_lib[k] = 0u;
        for (i = 0u; i < P_COUNT; i++)
            trk[k].p[i] = param_desc_of(de, i)->def;
        for (i = 0u; i < NSTEP; i++) {
            memset(&trk[k].step[i], 0, sizeof trk[k].step[i]);
            trk[k].step[i].time = ST_REST;
        }
        {
            uint8_t fv[FP_SIZE + 1u];
            fm6_unpack(FM6_INIT, fv);
            fm6_set_patch(k, fv);
            fm6_adopt(k);
        }
        ul_mac_v[k][0] = ul_mac_v[k][1] = ul_mac_v[k][2] = ul_mac_v[k][3] = 0;
        ul_mac_v[k][4] = ul_mac_v[k][5] = ul_mac_v[k][6] = ul_mac_v[k][7] = 0;
    }
    proj_f12_reset_ext_defaults();

    pos = F12_HDR_SZ;
    while (1) {
        int r = ul_tlv_next(buf, total_len, &pos, tag, &cd, &clen);
        if (r <= 0) break;

        if (memcmp(tag, "CORE", 4u) == 0) {
            uint16_t gc = ul_f12_rd16(cd);
            uint16_t sel = ul_f12_rd16(cd + 2u);
            uint8_t p_off = cd[4], p_lyr = cd[5], p_slo = cd[6], p_shi = cd[7];
            uint8_t c_ntrk = cd[9];
            uint32_t off = 12u;
            uint32_t g_lim = (gc < G_COUNT) ? gc : G_COUNT;
            if (off + (uint32_t)gc * 2u <= clen) {
                for (i = 0u; i < g_lim; i++) {
                    if (i != G_SLOT && i != G_LOAD && i != G_SAVE)
                        song.g[i] = (int16_t)clamp((int16_t)ul_f12_rd16(cd + off + i * 2u), GP[i].min, GP[i].max);
                }
                off += (uint32_t)gc * 2u;
            }
            if (off + c_ntrk <= clen) {
                for (i = 0u; i < c_ntrk && i < NTRK; i++)
                    song.mch[i] = (cd[off + i] < MCH_N) ? cd[off + i] : 0u;
                off += c_ntrk;
            }
            if (off + PROJ_NAME_LEN <= clen) {
                proj_name_get(proj_name, cd + off);
                off += PROJ_NAME_LEN;
            }
            if (off + (uint32_t)c_ntrk * 8u <= clen) {
                for (i = 0u; i < c_ntrk && i < NTRK; i++)
                    for (k = 0u; k < 8u; k++)
                        ul_mac_v[i][k] = (int8_t)cd[off + i * 8u + k];
            }
            song.sel = (uint8_t)(sel < NTRK ? sel : 0u);
            if (c_ntrk <= 4u && NTRK > 4u)
                p_off |= (uint8_t)PARTS_DEFAULT_OFF_MASK;
            parts_write(p_off, p_lyr, p_slo, p_shi);
            parts_normalize();
        } else if (memcmp(tag, "TRKS", 4u) == 0) {
            uint32_t sp = 0u;
            char stag[4];
            const uint8_t *sd;
            uint32_t slen;
            while (ul_tlv_next(cd, clen, &sp, stag, &sd, &slen) > 0) {
                if (memcmp(stag, "TRK0", 4u) == 0 && slen >= 10u) {
                    uint32_t ti = sd[0];
                    uint32_t e = ul_engine_resolve_alias(sd[1]);
                    uint8_t preset = sd[2], user = sd[3], init_f = sd[4];
                    uint16_t ext_l = ul_f12_rd16(sd + 6u);
                    uint16_t np = ul_f12_rd16(sd + 8u);
                    uint32_t off = 10u;
                    if (ti >= NTRK) continue;
                    trk[ti].eng_req = (uint8_t)e;
                    trk[ti].preset = (uint8_t)(ENGINES[e]->npresets ? (preset % ENGINES[e]->npresets) : 0u);
                    trk[ti].user = user;
                    trk_init_flag[ti] = init_f;
                    trk_ext_lib[ti] = ext_l;
                    if (off + (uint32_t)np * 2u <= slen) {
                        uint32_t plim = (np < P_COUNT) ? np : P_COUNT;
                        for (i = 0u; i < plim; i++) {
                            const param_desc_t *d = param_desc_of(e, i);
                            trk[ti].p[i] = (int16_t)param_fit(d, (int16_t)ul_f12_rd16(sd + off + i * 2u));
                        }
                        off += (uint32_t)np * 2u;
                    }
                    if (off + FM6_PACKED <= slen) {
                        uint8_t fv[FP_SIZE + 1u];
                        fm6_unpack(sd + off, fv);
                        fm6_set_patch(ti, fv);
                        fm6_adopt(ti);
                        off += FM6_PACKED;
                    }
                    if (off + 4u <= slen) {
                        uint16_t st_cnt = ul_f12_rd16(sd + off + 2u);
                        off += 4u;
                        for (i = 0u; i < st_cnt && off + 2u + sizeof(step_t) <= slen; i++) {
                            uint16_t si = ul_f12_rd16(sd + off);
                            off += 2u;
                            if (si < NSTEP)
                                memcpy(&trk[ti].step[si], sd + off, sizeof(step_t));
                            off += (uint32_t)sizeof(step_t);
                        }
                        proj_steps(trk[ti].step);
                    }
                    if (off + 2u <= slen) {
                        uint16_t sk_cnt = ul_f12_rd16(sd + off);
                        off += 2u;
                        for (i = 0u; i < sk_cnt && off + 4u <= slen; i++) {
                            uint16_t si = ul_f12_rd16(sd + off);
                            uint16_t val = ul_f12_rd16(sd + off + 2u);
                            off += 4u;
                            if (si < NSTEP)
                                sk_step[ti][si] = val;
                        }
                    }
                }
            }
        } else if (memcmp(tag, "SEQX", 4u) == 0) {
            uint32_t sp = 0u;
            char stag[4];
            const uint8_t *sd;
            uint32_t slen;
            while (ul_tlv_next(cd, clen, &sp, stag, &sd, &slen) > 0) {
                if (memcmp(stag, "CHIN", 4u) == 0 && slen == sizeof chain_config) {
                    memcpy(&chain_config, sd, sizeof chain_config);
                    chain_valid(&chain_config);
                } else if (memcmp(stag, "MOTN", 4u) == 0 && slen == sizeof motion) {
                    memcpy(&motion, sd, sizeof motion);
                    motion_valid(&motion);
                } else if (memcmp(stag, "SGEN", 4u) == 0 && slen > 0u && slen <= sizeof sgen) {
                    memset(&sgen, 0, sizeof sgen);
                    memcpy(&sgen, sd, slen);
                    sgen_ensure_defaults();
                } else if (memcmp(stag, "TESS", 4u) == 0 && slen >= 7u) {
                    uint32_t off = 0u, cfg_sz = (uint32_t)sizeof ts_cfg;
                    uint16_t n_acc;
                    if (slen >= 6u && memcmp(sd, "TSV2", 4u) == 0) {
                        uint16_t saved_sz = ul_f12_rd16(sd + 4u);
                        off = 6u;
                        if (off + saved_sz + 3u <= slen) {
                            memset(&ts_cfg, 0, sizeof ts_cfg);
                            memcpy(&ts_cfg, sd + off, saved_sz < cfg_sz ? saved_sz : cfg_sz);
                            off += saved_sz;
                        }
                    } else if (slen >= cfg_sz + 3u) {
                        memcpy(&ts_cfg, sd, cfg_sz);
                        off = cfg_sz;
                    } else if (slen >= (cfg_sz - 4u) + 3u) {
                        /* Legacy pre-v5.57 unversioned TESS chunk without 4-byte Architect tail */
                        memset(&ts_cfg, 0, sizeof ts_cfg);
                        memcpy(&ts_cfg, sd, cfg_sz - 4u);
                        off = cfg_sz - 4u;
                    }
                    if (off > 0u && off + 3u <= slen) {
                        off += 1u; /* ntrk */
                        n_acc = ul_f12_rd16(sd + off);
                        off += 2u;
                        for (i = 0u; i < n_acc && off + 4u <= slen; i++) {
                            uint8_t ti = sd[off];
                            uint16_t si = ul_f12_rd16(sd + off + 1u);
                            int8_t av = (int8_t)sd[off + 3u];
                            off += 4u;
                            if (ti < NTRK && si < NSTEP)
                                ts_step_acc[ti][si] = av;
                        }
                    }
                    ts_ensure_defaults();
                } else if (memcmp(stag, "GLAB", 4u) == 0 && slen >= 5u && memcmp(sd, "GLB1", 4u) == 0) {
                    uint32_t off = 5u; /* "GLB1" + ntrk */
                    if (off + sizeof ul_gen_trk <= slen) { memcpy(ul_gen_trk, sd + off, sizeof ul_gen_trk); off += (uint32_t)sizeof ul_gen_trk; }
                    if (off + sizeof ul_gen_expr <= slen) { memcpy(ul_gen_expr, sd + off, sizeof ul_gen_expr); off += (uint32_t)sizeof ul_gen_expr; }
                    if (off + sizeof ul_gen_quad <= slen) { memcpy(ul_gen_quad, sd + off, sizeof ul_gen_quad); off += (uint32_t)sizeof ul_gen_quad; }
                    if (off + sizeof ul_gen_row12 <= slen) { memcpy(ul_gen_row12, sd + off, sizeof ul_gen_row12); off += (uint32_t)sizeof ul_gen_row12; }
                    if (off + sizeof ul_gen_life16 <= slen) { memcpy(ul_gen_life16, sd + off, sizeof ul_gen_life16); off += (uint32_t)sizeof ul_gen_life16; }
                    if (off + sizeof ts_dx7_sel <= slen) { memcpy(ts_dx7_sel, sd + off, sizeof ts_dx7_sel); off += (uint32_t)sizeof ts_dx7_sel; }
                    if (off + 4u <= slen) {
                        ts_dx7_used = (uint32_t)sd[off] | ((uint32_t)sd[off+1u] << 8) | ((uint32_t)sd[off+2u] << 16) | ((uint32_t)sd[off+3u] << 24);
                    }
                    ul_gen_unified_inited = 1u;
                } else if (memcmp(stag, "ARPC", 4u) == 0 && slen <= sizeof ul_arp_cfg) {
                    memcpy(ul_arp_cfg, sd, slen);
                } else if (memcmp(stag, "MLAN", 4u) == 0 && slen >= sizeof ul_mlane_cfg + 4u) {
                    uint32_t off = (uint32_t)sizeof ul_mlane_cfg;
                    uint16_t n_ml;
                    memcpy(ul_mlane_cfg, sd, sizeof ul_mlane_cfg);
                    off += 2u; /* ntrk, lanes */
                    n_ml = ul_f12_rd16(sd + off);
                    off += 2u;
                    for (i = 0u; i < n_ml && off + 5u <= slen; i++) {
                        uint8_t ti = sd[off], li = sd[off + 1u];
                        uint16_t si = ul_f12_rd16(sd + off + 2u);
                        int8_t mv = (int8_t)sd[off + 4u];
                        off += 5u;
                        if (ti < NTRK && li < UL_MLANES && si < NSTEP)
                            ul_mlane_val[ti][li][si] = mv;
                    }
                } else if (memcmp(stag, "SPIC", 4u) == 0 && slen <= sizeof ul_spice_cfg) {
                    memcpy(ul_spice_cfg, sd, slen);
                } else if (memcmp(stag, "FXRT", 4u) == 0 && slen == sizeof ul_fx_route) {
                    memcpy(&ul_fx_route, sd, sizeof ul_fx_route);
                } else if (memcmp(stag, "XMRP", 4u) == 0 && slen == sizeof ul_xmorph) {
                    memcpy(&ul_xmorph, sd, sizeof ul_xmorph);
#ifdef UNLEASHED_UL_ENV_LFO_PRO_H
                } else if (memcmp(stag, "ELPR", 4u) == 0) {
                    const uint32_t full_sz = (uint32_t)(sizeof ul_env_pro + sizeof ul_lfo_pro + sizeof ul_envf_pro + sizeof ul_mseg_sync);
                    if (slen == full_sz) {
                        uint32_t eoff = 0u;
                        memcpy(ul_env_pro, sd + eoff, sizeof ul_env_pro); eoff += (uint32_t)sizeof ul_env_pro;
                        memcpy(ul_lfo_pro, sd + eoff, sizeof ul_lfo_pro); eoff += (uint32_t)sizeof ul_lfo_pro;
                        memcpy(ul_envf_pro, sd + eoff, sizeof ul_envf_pro); eoff += (uint32_t)sizeof ul_envf_pro;
                        memcpy(ul_mseg_sync, sd + eoff, sizeof ul_mseg_sync);
                    } else if (slen == sizeof ul_env_pro) {
                        memcpy(ul_env_pro, sd, sizeof ul_env_pro);
                        memset(ul_lfo_pro, 0, sizeof ul_lfo_pro);
                        memset(ul_mseg_sync, 0, sizeof ul_mseg_sync);
                    }
                } else if (memcmp(stag, "SMX4", 4u) == 0 &&
                           slen == sizeof ul_smat_via + sizeof ul_smat_key_lo + sizeof ul_smat_key_hi + sizeof ul_smat_slew) {
                    uint32_t soff = 0u;
                    memcpy(ul_smat_via, sd + soff, sizeof ul_smat_via); soff += (uint32_t)sizeof ul_smat_via;
                    memcpy(ul_smat_key_lo, sd + soff, sizeof ul_smat_key_lo); soff += (uint32_t)sizeof ul_smat_key_lo;
                    memcpy(ul_smat_key_hi, sd + soff, sizeof ul_smat_key_hi); soff += (uint32_t)sizeof ul_smat_key_hi;
                    memcpy(ul_smat_slew, sd + soff, sizeof ul_smat_slew);
#endif
#ifdef UNLEASHED_UL_TUBE_RACK_H
                } else if (memcmp(stag, "TUBR", 4u) == 0 && slen == 8u * 6u) {
                    ul_tube_rack_init();
                    for (uint32_t ti_r = 0u; ti_r < 8u; ti_r++) {
                        ul_tube_rack[ti_r].model = sd[ti_r * 6u + 0u];
                        ul_tube_rack[ti_r].adaa2 = sd[ti_r * 6u + 1u];
                        ul_tube_rack[ti_r].drive = sd[ti_r * 6u + 2u];
                        ul_tube_rack[ti_r].bias  = sd[ti_r * 6u + 3u];
                        ul_tube_rack[ti_r].sag   = sd[ti_r * 6u + 4u];
                        ul_tube_rack[ti_r].mix   = sd[ti_r * 6u + 5u];
                    }
#endif
#ifdef UNLEASHED_UL_DUELL_VA_H
                } else if (memcmp(stag, "DLVA", 4u) == 0 && slen == 8u * 6u) {
                    ul_duell_va_init();
                    for (uint32_t ti_d = 0u; ti_d < 8u; ti_d++) {
                        ul_duell_va[ti_d].enabled       = sd[ti_d * 6u + 0u];
                        ul_duell_va[ti_d].self_osc      = sd[ti_d * 6u + 1u];
                        ul_duell_va[ti_d].wavefold      = sd[ti_d * 6u + 2u];
                        ul_duell_va[ti_d].bass_guard    = sd[ti_d * 6u + 3u];
                        ul_duell_va[ti_d].unison_n      = sd[ti_d * 6u + 4u];
                        ul_duell_va[ti_d].unison_detune = sd[ti_d * 6u + 5u];
                    }
#endif
#ifdef UNLEASHED_UL_AMBI_VBAP_H
                } else if (memcmp(stag, "SPAT", 4u) == 0 && slen == 8u * 4u) {
                    ul_spatial_init();
                    for (uint32_t ti_s = 0u; ti_s < 8u; ti_s++) {
                        ul_spatial_cfg[ti_s].mode  = sd[ti_s * 4u + 0u];
                        ul_spatial_cfg[ti_s].az_q7 = sd[ti_s * 4u + 1u];
                        ul_spatial_cfg[ti_s].el_q7 = sd[ti_s * 4u + 2u];
                        ul_spatial_cfg[ti_s].rsv   = sd[ti_s * 4u + 3u];
                    }
#endif
#ifdef UNLEASHED_UL_FEM_CAVITY3D_H
                } else if (memcmp(stag, "FEM3", 4u) == 0 && slen == 8u * 5u) {
                    ul_fem_trk_init();
                    for (uint32_t ti_f = 0u; ti_f < 8u; ti_f++) {
                        ul_fem_trk[ti_f].enabled  = sd[ti_f * 5u + 0u];
                        ul_fem_trk[ti_f].cav_id   = sd[ti_f * 5u + 1u];
                        ul_fem_trk[ti_f].scale_q7 = sd[ti_f * 5u + 2u];
                        ul_fem_trk[ti_f].damp_q7  = sd[ti_f * 5u + 3u];
                        ul_fem_trk[ti_f].mix      = sd[ti_f * 5u + 4u];
                        ul_fem_trk[ti_f].dirty    = 1u;
                    }
#endif
#ifdef UNLEASHED_UL_ADD512_NEON_H
                } else if (memcmp(stag, "ADD5", 4u) == 0 && slen == 16u) {
                    for (uint32_t ti_a = 0u; ti_a < 8u; ti_a++) {
                        ul_add64_density[ti_a] = sd[ti_a] > 2u ? 2u : sd[ti_a];
                        ul_add64_sethares[ti_a] = sd[8u + ti_a] ? 1u : 0u;
                    }
#endif
#ifdef WSEQ_USR_NSEQ
                } else if (memcmp(stag, "WSEQ", 4u) == 0 && slen == (4u * (1u + 16u * 5u) + NTRK)) {
                    uint32_t o = 0u;
                    wseq_ensure_usr_defaults();
                    for (uint32_t u = 0u; u < 4u; u++) {
                        ul_wseq_set_seq_len(u, sd[o++]);
                        for (uint32_t st = 0u; st < 16u; st++) {
                            uint8_t wv = sd[o++];
                            int8_t sm = (int8_t)((int32_t)sd[o++] - 24);
                            uint8_t lv = sd[o++];
                            uint8_t xf = sd[o++];
                            uint8_t dq = sd[o++];
                            ul_wseq_set_step(u, st, wv, sm, lv, xf, dq);
                        }
                    }
                    for (uint32_t ti_p = 0u; ti_p < NTRK; ti_p++)
                        ul_wseq_set_sync_div(ti_p, sd[o++]);
#endif
#if FELUCCA_SLICE
                } else if (memcmp(stag, "SLCF", 4u) == 0 && slen == NTRK * (SLC_AUTO * 4u + 1u)) {
                    uint32_t o = 0u;
                    slc_scfg_ensure();
                    for (uint32_t ti_p = 0u; ti_p < NTRK; ti_p++) {
                        slc_set_timelock(ti_p, sd[o++]);
                        for (uint32_t j = 0u; j < SLC_AUTO; j++) {
                            int8_t ps = (int8_t)((int32_t)sd[o++] - 24);
                            uint8_t gn = sd[o++];
                            uint8_t rv = sd[o++];
                            uint8_t ch = sd[o++];
                            slc_set_slice_cfg(ti_p, j, ps, gn, rv, ch);
                        }
                    }
#endif
#ifdef UNLEASHED_ENG_SEEDS_C
                } else if (memcmp(stag, "SEED", 4u) == 0 && slen == NTRK * 54u) {
                    uint32_t o = 0u;
                    for (uint32_t ti_p = 0u; ti_p < NTRK; ti_p++) {
                        seeds_ensure_cfg(ti_p);
                        uint8_t cen = sd[o++] ? 1u : 0u;
                        uint8_t atj = sd[o++];
                        uint8_t lp  = sd[o++];
                        uint8_t em  = sd[o++];
                        uint8_t dc  = sd[o++];
                        uint8_t sp  = sd[o++];
                        uint16_t ms4[4];
                        for (uint32_t j = 0u; j < 4u; j++) {
                            ms4[j] = (uint16_t)(sd[o] | ((uint16_t)sd[o + 1u] << 8));
                            o += 2u;
                        }
                        ul_seeds_set_wp_traj(ti_p, atj, lp, ms4);
                        ul_seeds_set_seed_env(ti_p, em, dc, sp);
                        for (uint32_t wi = 0u; wi < 4u; wi++) {
                            float r4[4], a4[4];
                            for (uint32_t j = 0u; j < 4u; j++) r4[j] = 0.125f + ((float)sd[o++] / 255.0f) * 15.875f;
                            for (uint32_t j = 0u; j < 4u; j++) a4[j] = (float)sd[o++] / 255.0f;
                            float md = ((float)sd[o++] / 255.0f) * 1.5f;
                            float cl = (float)sd[o++] / 255.0f;
                            ul_seeds_set_waypoint(ti_p, wi, r4, a4, md, cl);
                        }
                        seeds_trk_cfg[ti_p].custom_wp_en = cen;
                    }
#endif
#ifdef VEC_NW
                } else if (memcmp(stag, "VEC4", 4u) == 0 && slen == NTRK * 18u) {
                    uint32_t o = 0u;
                    for (uint32_t ti_p = 0u; ti_p < NTRK; ti_p++) {
                        uint8_t en = sd[o++];
                        uint8_t lp = sd[o++];
                        int8_t x4[4], y4[4];
                        uint16_t ms4[4];
                        for (uint32_t j = 0u; j < 4u; j++) x4[j] = (int8_t)((int32_t)sd[o++] - 64);
                        for (uint32_t j = 0u; j < 4u; j++) y4[j] = (int8_t)((int32_t)sd[o++] - 64);
                        for (uint32_t j = 0u; j < 4u; j++) {
                            ms4[j] = (uint16_t)(sd[o] | ((uint16_t)sd[o + 1u] << 8));
                            o += 2u;
                        }
                        ul_vec_set_env4(ti_p, en, lp, x4, y4, ms4);
                    }
#endif
#ifdef UNLEASHED_UL_WHEEL_B3_C
                } else if (memcmp(stag, "B3CW", 4u) == 0 && slen == NTRK * 12u) {
                    uint32_t o = 0u;
                    for (uint32_t ti_p = 0u; ti_p < NTRK; ti_p++) {
                        uint8_t en = sd[o++];
                        uint8_t b9[9];
                        for (uint32_t j = 0u; j < 9u; j++) b9[j] = sd[o++];
                        uint8_t cv = sd[o++];
                        uint8_t mc = sd[o++];
                        ul_wheel_b3_set_custom(ti_p, en, b9, cv, mc);
                    }
#endif
#ifdef UNLEASHED_ENG_SUBHARM_C
                } else if (memcmp(stag, "SHDV", 4u) == 0 && slen == NTRK * 9u) {
                    uint32_t o = 0u;
                    for (uint32_t ti_p = 0u; ti_p < NTRK; ti_p++) {
                        uint8_t en = sd[o++];
                        uint8_t d4[4], l4[4];
                        for (uint32_t j = 0u; j < 4u; j++) d4[j] = sd[o++];
                        for (uint32_t j = 0u; j < 4u; j++) l4[j] = sd[o++];
                        ul_subharm_set_cfg(ti_p, en, d4, l4);
                    }
#endif
                } else if (memcmp(stag, "IRCV", 4u) == 0 && slen == NTRK) {
                    for (uint32_t ti_p = 0u; ti_p < NTRK; ti_p++)
                        ul_convl_trk_usr_sel[ti_p] = sd[ti_p] < UL_UPOLS_TOTAL_IRS ? sd[ti_p] : 0u;
                } else if (memcmp(stag, "FLVK", 4u) == 0 && slen == (1u + NTRK * 51u)) {
                    uint32_t o = 0u;
                    ul_sss_enabled = sd[o++] ? 1u : 0u;
                    for (uint32_t ti_p = 0u; ti_p < NTRK; ti_p++) {
                        uint8_t flv = sd[o++];
                        uint16_t mk = (uint16_t)(sd[o] | ((uint16_t)sd[o + 1u] << 8));
                        o += 2u;
                        ul_flavour_set_amt(ti_p, flv);
                        ul_flavour[ti_p].lock_mask = mk & 0x0FFFu;
                        for (uint32_t j = 0u; j < 12u; j++) {
                            ul_flavour[ti_p].lock[j].cut = (int8_t)((int32_t)sd[o++] - 64);
                            ul_flavour[ti_p].lock[j].shp = (int8_t)((int32_t)sd[o++] - 64);
                            ul_flavour[ti_p].lock[j].pan = (int8_t)((int32_t)sd[o++] - 64);
                            ul_flavour[ti_p].lock[j].dec = (int8_t)((int32_t)sd[o++] - 64);
                        }
                    }
                } else if (memcmp(stag, "SEQP", 4u) == 0 && slen >= 11u) {
                    uint32_t off = 1u; /* skip version byte */
#ifdef UL_SEQ_PRO_RT_H
                    ul_seq_arb_mask = sd[off];
                    ul_seq_link_lmid = sd[off + 1u];
#endif
                    off += 2u;
#ifdef UL_AI_SEQ_H
                    ul_groove_feel_set(sd[off], sd[off + 1u]);
#endif
                    off += 2u;
                    if (off + 2u <= slen) {
                        uint16_t sz = ul_f12_rd16(sd + off); off += 2u;
                        if (off + sz > slen) break;
#ifdef UL_CHORD_COND_H
                        if (sz == sizeof ul_ccond) memcpy(&ul_ccond, sd + off, sz);
#endif
                        off += sz;
                    }
                    if (off + 2u <= slen) {
                        uint16_t sz = ul_f12_rd16(sd + off); off += 2u;
                        if (off + sz > slen) break;
#ifdef UL_CANON_H
                        if (sz == sizeof ul_canon) memcpy(ul_canon, sd + off, sz);
#endif
                        off += sz;
                    }
                    if (off + 2u <= slen) {
                        uint16_t sz = ul_f12_rd16(sd + off); off += 2u;
                        if (off + sz > slen) break;
#ifdef UL_POLYRHYTHM_H
                        if (sz == sizeof ul_poly_clk) memcpy(ul_poly_clk, sd + off, sz);
#endif
                        off += sz;
                    }
                    if (off + 2u <= slen) {
                        uint16_t n_sm = ul_f12_rd16(sd + off); off += 2u;
                        for (uint32_t mi = 0u; mi < n_sm && off + 5u <= slen; mi++) {
                            uint8_t ti_m = sd[off];
                            uint16_t si_m = ul_f12_rd16(sd + off + 1u);
                            uint16_t val_m = ul_f12_rd16(sd + off + 3u);
                            off += 5u;
#ifdef UL_STEP_MOD_H
                            if (ti_m < 8u && si_m < 1024u) ul_smod.mod[ti_m][si_m] = val_m;
#else
                            (void)ti_m; (void)si_m; (void)val_m;
#endif
                        }
                    }
                    if (off + 2u <= slen) {
                        uint16_t n_ch = ul_f12_rd16(sd + off); off += 2u;
#ifdef UL_STEP_MOD_H
                        uint8_t ch_cnt[8] = {0};
                        for (uint32_t ci = 0u; ci < n_ch && off + 1u + sizeof(ul_stoch_chain_t) <= slen; ci++) {
                            uint8_t ti_c = sd[off++];
                            if (ti_c < 8u && ch_cnt[ti_c] < UL_SCHAIN_MAX) {
                                memcpy(&ul_smod.chains[ti_c][ch_cnt[ti_c]++], sd + off, sizeof(ul_stoch_chain_t));
                            }
                            off += (uint32_t)sizeof(ul_stoch_chain_t);
                        }
#else
                        (void)n_ch;
#endif
                    }
                    if (off + 3u <= slen) {
                        uint8_t emask = sd[off++];
                        uint16_t n_mp = ul_f12_rd16(sd + off); off += 2u;
#ifdef UL_STEP_MPE_H
                        ul_smpe.enabled_mask = emask;
                        ul_smpe.count = 0u;
                        for (uint32_t pi = 0u; pi < n_mp && pi < UL_SMPE_MAX && off + sizeof(ul_smpe_rec_t) <= slen; pi++) {
                            memcpy(&ul_smpe.rec[ul_smpe.count++], sd + off, sizeof(ul_smpe_rec_t));
                            off += (uint32_t)sizeof(ul_smpe_rec_t);
                        }
#else
                        (void)emask; (void)n_mp;
#endif
                    }
                } else if (memcmp(stag, "ARPS", 4u) == 0 && slen == sizeof ul_arp_v536) {
                    memcpy(ul_arp_v536, sd, sizeof ul_arp_v536);
                } else if (memcmp(stag, "ARPP", 4u) == 0 && slen == sizeof ul_arp_snap) {
                    memcpy(ul_arp_snap, sd, sizeof ul_arp_snap);
#ifdef UNLEASHED_UL_STRING_ARTIC_H
                } else if (memcmp(stag, "SART", 4u) == 0 && slen == sizeof ul_sartic_cfg) {
                    memcpy(ul_sartic_cfg, sd, sizeof ul_sartic_cfg);
#endif
#ifdef UNLEASHED_UL_WAVESCAN_H
                } else if (memcmp(stag, "WSH8", 4u) == 0 && slen == sizeof ul_h8_ws) {
                    memcpy(ul_h8_ws, sd, sizeof ul_h8_ws);
                } else if (memcmp(stag, "WSVT", 4u) == 0 && slen == sizeof ul_vtl_ws) {
                    memcpy(ul_vtl_ws, sd, sizeof ul_vtl_ws);
#endif
                } else if (memcmp(stag, "AUTO", 4u) == 0) {
                    (void)ul_auto_deserialize(sd, slen);
                } else if (memcmp(stag, "SKSS", 4u) == 0 && slen >= 2u) {
                    uint16_t n_ss = ul_f12_rd16(sd);
                    uint32_t off = 2u;
                    for (i = 0u; i < n_ss && off + 3u + sizeof(sk_song_snd_t) <= slen; i++) {
                        uint16_t r = ul_f12_rd16(sd + off);
                        uint8_t ti = sd[off + 2u];
                        off += 3u;
                        if (r < CHAIN_ROWS && ti < NTRK)
                            memcpy(&sk_song_snd[r][ti], sd + off, sizeof(sk_song_snd_t));
                        off += (uint32_t)sizeof(sk_song_snd_t);
                    }
                }
            }
        } else if (memcmp(tag, "MODX", 4u) == 0) {
            uint32_t sp = 0u;
            char stag[4];
            const uint8_t *sd;
            uint32_t slen;
            while (ul_tlv_next(cd, clen, &sp, stag, &sd, &slen) > 0) {
                if (memcmp(stag, "SMAT", 4u) == 0 && slen >= 2u) {
                    uint8_t s_ntrk = sd[0], s_slots = sd[1];
                    uint32_t off = 2u, t, sl;
                    for (t = 0u; t < s_ntrk; t++) {
                        for (sl = 0u; sl < s_slots; sl++) {
                            if (off + sizeof(ul_smod_slot_t) > slen) break;
                            if (t < NTRK && sl < UL_SMAT_SLOTS)
                                memcpy(&ul_smat[t][sl], sd + off, sizeof(ul_smod_slot_t));
                            off += (uint32_t)sizeof(ul_smod_slot_t);
                        }
                    }
                    for (t = 0u; t < NTRK; t++) ul_smat_refresh_flags(t);
                } else if (memcmp(stag, "KMPX", 4u) == 0 && slen <= sizeof ul_kmpx_cfg) {
                    memcpy(ul_kmpx_cfg, sd, slen);
                } else if (memcmp(stag, "FLAV", 4u) == 0 && slen <= sizeof ul_flav_cfg) {
                    memcpy(ul_flav_cfg, sd, slen);
                } else if (memcmp(stag, "NLOK", 4u) == 0 && slen >= 4u) {
                    uint8_t n_ntrk = sd[0], n_max = sd[1], n_vmax = sd[2];
                    uint32_t off = 4u, t;
                    uint32_t r_bytes = (uint32_t)n_ntrk * (uint32_t)n_max * (uint32_t)sizeof(ul_nlock_rule_t);
                    if (off + r_bytes <= slen) {
                        for (t = 0u; t < n_ntrk && t < NTRK; t++) {
                            uint32_t cp = (n_max < UL_NLOCK_MAX) ? n_max : UL_NLOCK_MAX;
                            memcpy(ul_nlock[t], sd + off + t * n_max * sizeof(ul_nlock_rule_t), cp * sizeof(ul_nlock_rule_t));
                        }
                        off += r_bytes;
                    }
#ifdef UL_NLOCK_V2_DEFINED
                    if (n_vmax > 0u) {
                        uint32_t v_bytes = (uint32_t)n_ntrk * (uint32_t)n_vmax * (uint32_t)sizeof(ul_nlock_var_t);
                        if (off + v_bytes <= slen) {
                            for (t = 0u; t < n_ntrk && t < NTRK; t++) {
                                uint32_t cp = (n_vmax < UL_NLOCK_VAR_MAX) ? n_vmax : UL_NLOCK_VAR_MAX;
                                memcpy(ul_nlock_vars[t], sd + off + t * n_vmax * sizeof(ul_nlock_var_t), cp * sizeof(ul_nlock_var_t));
                            }
                            off += v_bytes;
                        }
                    }
                    ul_nlock_v2_inited = 1u;
#endif
                    if (off + n_ntrk * 7u <= slen) {
                        uint32_t cp = (n_ntrk < NTRK) ? n_ntrk : NTRK;
                        memcpy(ul_nlock_ui_note, sd + off, cp); off += n_ntrk;
                        memcpy(ul_nlock_ui_oct,  sd + off, cp); off += n_ntrk;
                        memcpy(ul_nlock_ui_page, sd + off, cp); off += n_ntrk;
                        memcpy(ul_nlock_ui_var,  sd + off, cp); off += n_ntrk;
                        memcpy(ul_kmpx_ui_sel,   sd + off, cp); off += n_ntrk;
                        memcpy(ul_kmpx_ui_mode,  sd + off, cp); off += n_ntrk;
                        memcpy(ul_smat_ui_slot,  sd + off, cp); off += n_ntrk;
                    }
                    ul_modpro_inited = 1u;
                    for (t = 0u; t < NTRK; t++) {
                        ul_nlock_rebuild_lut(t);
#ifdef UL_NLOCK_V2_DEFINED
                        ul_nlock_v2_refresh_flags(t);
#endif
                    }
                } else if (memcmp(stag, "LSHP", 4u) == 0 && slen <= sizeof ul_lfo_shp) {
                    memcpy(ul_lfo_shp, sd, slen);
                } else if (memcmp(stag, "MSEG", 4u) == 0 && slen <= sizeof ul_mseg_cfg) {
                    memcpy(ul_mseg_cfg, sd, slen);
                } else if (memcmp(stag, "ARCF", 4u) == 0 && slen <= sizeof ul_ar_cfg) {
                    memcpy(ul_ar_cfg, sd, slen);
                } else if (memcmp(stag, "WPTS", 4u) == 0 && slen >= 2u) {
                    uint8_t wn = sd[0], fn = sd[1];
                    uint32_t off = 2u;
                    uint32_t wb = (uint32_t)wn * (uint32_t)sizeof(ul_wp_trk_t);
                    uint32_t hb = (uint32_t)wn * (uint32_t)sizeof(ul_h8_tmpl_trk_t);
                    uint32_t fb = (uint32_t)fn * (uint32_t)sizeof(ul_fav_slot_t);
                    if (off + wb <= slen) {
                        memcpy(ul_wpt_cfg, sd + off, wb <= sizeof ul_wpt_cfg ? wb : sizeof ul_wpt_cfg);
                        off += wb;
                    }
                    if (off + hb <= slen) {
                        memcpy(ul_h8_tmpl_cfg, sd + off, hb <= sizeof ul_h8_tmpl_cfg ? hb : sizeof ul_h8_tmpl_cfg);
                        off += hb;
                    }
                    if (off + fb <= slen)
                        memcpy(ul_fav_slots, sd + off, fb <= sizeof ul_fav_slots ? fb : sizeof ul_fav_slots);
                } else if (memcmp(stag, "TAPE", 4u) == 0 && slen <= sizeof ul_tape_cfg) {
                    memcpy(ul_tape_cfg, sd, slen);
                } else if (memcmp(stag, "OPQM", 4u) == 0 && slen >= 1u) {
                    uint8_t on = sd[0];
                    uint32_t off = 1u;
                    uint32_t ob = (uint32_t)on * (uint32_t)sizeof ul_opq[0];
                    if (off + ob <= slen) {
                        memcpy(ul_opq, sd + off, ob <= sizeof ul_opq ? ob : sizeof ul_opq);
                        off += ob;
                    }
                    if (off + sizeof ul_mpe_cfg <= slen)
                        memcpy(&ul_mpe_cfg, sd + off, sizeof ul_mpe_cfg);
                    ul_mpe_inited = 0u;
                    ul_mpe_ensure_defaults();
                } else if (memcmp(stag, "LFO2", 4u) == 0 && slen >= 1u) {
                    uint8_t ln = sd[0];
                    uint32_t off = 1u;
                    uint32_t lb = (uint32_t)ln * (uint32_t)sizeof(lfo2_cfg_t);
                    uint32_t cb = (uint32_t)ln * (uint32_t)sizeof(cext_cfg_t);
                    if (off + lb <= slen) {
                        memcpy(lfo2_cfg, sd + off, lb <= sizeof lfo2_cfg ? lb : sizeof lfo2_cfg);
                        off += lb;
                    }
                    if (off + cb <= slen)
                        memcpy(cext_cfg, sd + off, cb <= sizeof cext_cfg ? cb : sizeof cext_cfg);
                }
            }
        } else if (memcmp(tag, "ENGX", 4u) == 0) {
            uint32_t sp = 0u;
            char stag[4];
            const uint8_t *sd;
            uint32_t slen;
            while (ul_tlv_next(cd, clen, &sp, stag, &sd, &slen) > 0) {
                if (memcmp(stag, "ULEX", 4u) == 0 && slen == sizeof ul_ext) {
                    memcpy(&ul_ext, sd, sizeof ul_ext);
                    ul_ext_ins2_normalize();
                } else if (memcmp(stag, "INS3", 4u) == 0 && slen <= sizeof ul_ins3) {
                    memcpy(ul_ins3, sd, slen);
                } else if (memcmp(stag, "DUAL", 4u) == 0 && slen <= sizeof ul_dual_cfg) {
                    memcpy(ul_dual_cfg, sd, slen);
#ifdef UNLEASHED_UL_MODX_STATE_H
                } else if (memcmp(stag, "MODX", 4u) == 0 && slen <= sizeof ul_modx_cfg) {
                    memcpy(ul_modx_cfg, sd, slen);
#endif
#ifdef UNLEASHED_UL_FFB914_H
                } else if (memcmp(stag, "F914", 4u) == 0 && slen <= sizeof ul_ffb914_cfg) {
                    memcpy(ul_ffb914_cfg, sd, slen);
#endif
                } else if (memcmp(stag, "SX2C", 4u) == 0 && slen >= 1u) {
                    uint8_t sn = sd[0];
                    uint32_t off = 1u;
                    uint32_t sb = (uint32_t)sn * (uint32_t)sizeof(ul_sx2_cfg_t);
                    if (off + sb <= slen) {
                        memcpy(ul_sx2_cfg, sd + off, sb <= sizeof ul_sx2_cfg ? sb : sizeof ul_sx2_cfg);
                        off += sb;
                    }
                    if (off + sn <= slen)
                        memcpy(ul_sx2_active, sd + off, sn <= NTRK ? sn : NTRK);
                } else if (memcmp(stag, "WTBL", 4u) == 0 && slen >= 2u) {
                    uint16_t nw = ul_f12_rd16(sd);
                    uint32_t off = 2u;
                    for (i = 0u; i < nw && off + 32u <= slen; i++) {
                        uint8_t ti = sd[off], s = sd[off + 1u], o = sd[off + 2u];
                        uint32_t wh = ul_f12_rd32(sd + off + 4u);
                        if (ti < NTRK && s < 2u && o < 3u) {
                            ul_sx2_wt_bind[ti][s][o].wt_hash = wh;
                            memcpy(ul_sx2_wt_bind[ti][s][o].wt_name, sd + off + 8u, 24u);
                            ul_sx2_wt_bind[ti][s][o].wt_name[23] = 0;
                        }
                        off += 32u;
                    }
                    for (k = 0u; k < NTRK; k++) sg2_resolve_wt_bindings(k);
                } else if (memcmp(stag, "H8CF", 4u) == 0 && slen <= sizeof ul_h8_cfg) {
                    memcpy(ul_h8_cfg, sd, slen);
                } else if (memcmp(stag, "SING", 4u) == 0 && slen <= sizeof ul_sing_cfg) {
                    memcpy(ul_sing_cfg, sd, slen);
                    for (k = 0u; k < NTRK; k++)
                        ul_sing_cfg[k].text[UL_SING_TXT_MAX - 1u] = 0;
                } else if (memcmp(stag, "LVCF", 4u) == 0 && slen <= sizeof ul_lv_cfg) {
                    memcpy(ul_lv_cfg, sd, slen);
                } else if (memcmp(stag, "DFLT", 4u) == 0 && slen <= sizeof ul_draw_flt) {
                    memcpy(ul_draw_flt, sd, slen);
                    for (k = 0u; k < NTRK; k++) {
                        uint8_t on_sv = ul_draw_flt[k].on;
                        uint16_t am_sv = ul_draw_flt[k].active_mask;
                        uint32_t b;
                        ul_draw_flt[k].inited = 1u;
                        for (b = 0u; b < UL_DRAW_FLT_BANDS; b++)
                            ul_draw_flt_set_band(k, b, ul_draw_flt[k].gain_p50[b], ul_draw_flt[k].q[b]);
                        ul_draw_flt[k].on = on_sv;
                        ul_draw_flt[k].active_mask = am_sv;
                        memset(ul_draw_flt[k].z1, 0, sizeof ul_draw_flt[k].z1);
                        memset(ul_draw_flt[k].z2, 0, sizeof ul_draw_flt[k].z2);
                        memset(ul_draw_flt[k].z1_sd, 0, sizeof ul_draw_flt[k].z1_sd);
                        memset(ul_draw_flt[k].z2_sd, 0, sizeof ul_draw_flt[k].z2_sd);
                    }
                } else if (memcmp(stag, "XYZC", 4u) == 0 && slen <= sizeof ul_xyz_cfg) {
                    memcpy(ul_xyz_cfg, sd, slen);
                } else if (memcmp(stag, "VOCC", 4u) == 0 && slen <= sizeof ul_voc_cfg) {
                    memcpy(ul_voc_cfg, sd, slen);
                    for (k = 0u; k < NTRK; k++) {
                        if (ul_voc_cfg[k].src == VOC_EXT || (ul_voc_cfg[k].src == VOC_FILE && !ul_voc_file.loaded))
                            ul_voc_cfg[k].src = VOC_OFF;
                    }
                } else if (memcmp(stag, "USRP", 4u) == 0 && slen <= sizeof ul_usr_pend) {
                    memcpy(ul_usr_pend, sd, slen);
                } else if (memcmp(stag, "MIFX", 4u) == 0 && slen == sizeof mifx) {
                    memcpy(&mifx, sd, sizeof mifx);
                    mifx_ensure_defaults();
                } else if (memcmp(stag, "V100", 4u) == 0 && slen >= 1u) {
                    uint8_t vn = sd[0];
                    uint32_t off = 1u;
                    uint32_t b0 = (uint32_t)vn * (uint32_t)sizeof(ul_vitalis_dual_t);
                    uint32_t b1 = (uint32_t)vn * 2u * (uint32_t)sizeof(ul_lfo_v100_t);
                    uint32_t b2 = (uint32_t)vn * (uint32_t)sizeof(ul_ins_v100_t);
                    uint32_t b3 = (uint32_t)sizeof(ul_scene_mat_t);
                    uint32_t b4 = (uint32_t)vn;
                    if (off + b0 <= slen) { memcpy(ul_vitalis_dual, sd + off, b0 <= sizeof ul_vitalis_dual ? b0 : sizeof ul_vitalis_dual); off += b0; }
                    if (off + b1 <= slen) { memcpy(ul_lfo_v100, sd + off, b1 <= sizeof ul_lfo_v100 ? b1 : sizeof ul_lfo_v100); off += b1; }
                    if (off + b2 <= slen) { memcpy(ul_ins_v100, sd + off, b2 <= sizeof ul_ins_v100 ? b2 : sizeof ul_ins_v100); off += b2; }
                    if (off + b3 <= slen) { memcpy(&ul_scene_mat, sd + off, b3); off += b3; }
                    if (off + b4 <= slen) { memcpy(ul_osc_view_mode, sd + off, b4 <= NTRK ? b4 : NTRK); }
                    ul_v100_ensure_defaults();
                } else if (memcmp(stag, "UDSP", 4u) == 0 && slen <= sizeof ul_user_dsp_cfg) {
                    memcpy(ul_user_dsp_cfg, sd, slen);
                    for (k = 0u; k < NTRK; k++) ul_user_dsp_ensure(k);
                } else if (memcmp(stag, "CRVF", 4u) == 0 && slen >= 1u) {
                    uint8_t cn = sd[0];
                    uint32_t off = 1u;
                    if (off + cn <= slen) { memcpy(crv_filt, sd + off, cn <= NTRK ? cn : NTRK); off += cn; }
                    if (off + (uint32_t)cn * 2u <= slen) {
                        uint32_t cp = (cn < NTRK) ? cn : NTRK;
                        memcpy(ul_slc_user_pat, sd + off, cp * 2u);
                    }
                } else if (memcmp(stag, "GENL", 4u) == 0 && slen >= 1u) {
                    uint32_t off = 1u;
                    if (off + sizeof sgen <= slen) { memcpy(&sgen, sd + off, sizeof sgen); off += (uint32_t)sizeof sgen; }
                    if (off + sizeof sgen_th <= slen) { memcpy(&sgen_th, sd + off, sizeof sgen_th); off += (uint32_t)sizeof sgen_th; }
                    if (off + sizeof sgen_ma <= slen) { memcpy(&sgen_ma, sd + off, sizeof sgen_ma); off += (uint32_t)sizeof sgen_ma; }
                    if (off + sizeof sgen_sp <= slen) { memcpy(&sgen_sp, sd + off, sizeof sgen_sp); off += (uint32_t)sizeof sgen_sp; }
                    if (off + sizeof sgen_ch <= slen) { memcpy(&sgen_ch, sd + off, sizeof sgen_ch); off += (uint32_t)sizeof sgen_ch; }
                    if (off + 1u + sizeof sgen_l2d_grid <= slen) {
                        sgen_l2d_custom = sd[off++];
                        memcpy(sgen_l2d_grid, sd + off, sizeof sgen_l2d_grid);
                    }
                    sgen_ensure_defaults();
                } else if (memcmp(stag, "UPNM", 4u) == 0 && slen >= 1u) {
                    uint8_t un = sd[0];
                    uint32_t off = 1u;
                    for (i = 0u; i < un && off + 29u <= slen; i++, off += 29u) {
                        uint8_t slot = sd[off];
                        if (slot < UP_SLOTS) {
                            memcpy(up_long_name[slot], sd + off + 1u, 28u);
                            up_long_name[slot][27] = 0;
                        }
                    }
                }
            }
        }
        /* Unknown top-level TLV chunks are skipped cleanly via ul_tlv_next */
    }

    midi_route = MIDI_ROUTE_AGAIN;
    duell_mph_trk = 0;
    duell_mph_pos = 0;
    fm1_irq_on();

    proj_cur = PROJ_NO_SLOT;
    pat_from_set(0);
    undo.trk = 0;
    for (k = 0u; k < NTRK; k++) {
        pat_sig[k] = ~steps_sig(&trk[k]);
        ul_preset_base_capture(&trk[k]);
    }
    sync_reload = 1;
    ui.force = 1;
    proj_kept_now();
    ui_message("LOADED");
    memset(snd_said, 0, sizeof snd_said);
    return 1;
}
#endif /* FELUCCA_UNLEASHED */
#endif /* PROJ_HOST */
