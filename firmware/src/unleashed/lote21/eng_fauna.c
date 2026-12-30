/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * Thin Felucca adapter for #62 FAUNA (ENG_FAUNA, ENGI_FAUNA = 62u):
 *   Pure multi-instance bioacoustic DSP math lives in
 *   firmware/src/fl_orig/kernels/fauna_kernel.h.
 *   Presets, species UI labels, Bio-Lab track cfg lookup, and
 *   track_t/voice_t/vmod_t marshaling remain here.
 */
#ifndef UNLEASHED_ENG_FAUNA_C
#define UNLEASHED_ENG_FAUNA_C

#include "../dsp_float.h"
#include "ul_fauna2_state.h"
#include "../../fl_orig/kernels/fauna_kernel.h"

#ifndef ENGI_FAUNA
#define ENGI_FAUNA 62u
#endif

#define FAUNA_POLY        FL_FAUNA_POLY
#define FAUNA_TRACHEA_MAX FL_FAUNA_TRACHEA_MAX

#define FNA_SP_SONGBIRD   FL_FNA_SP_SONGBIRD
#define FNA_SP_CICADA     FL_FNA_SP_CICADA
#define FNA_SP_CRICKET    FL_FNA_SP_CRICKET
#define FNA_SP_TREEFROG   FL_FNA_SP_TREEFROG
#define FNA_SP_BULLFROG   FL_FNA_SP_BULLFROG
#define FNA_SP_WOLF       FL_FNA_SP_WOLF
#define FNA_SP_GROWL      FL_FNA_SP_GROWL
#define FNA_SP_CETACEAN   FL_FNA_SP_CETACEAN
#define FNA_SP_AYAYMAMA   FL_FNA_SP_AYAYMAMA
#define FNA_SP_OWL_HOOT   FL_FNA_SP_OWL_HOOT
#define FNA_SP_BARN_OWL   FL_FNA_SP_BARN_OWL
#define FNA_SP_LION_ROAR  FL_FNA_SP_LION_ROAR
#define FNA_SP_BELLOW     FL_FNA_SP_BELLOW
#define FNA_SP_BOVINE_MOO FL_FNA_SP_BOVINE_MOO
#define FNA_SP_CANID_BARK FL_FNA_SP_CANID_BARK
#define FNA_SP_BEE_BUZZ   FL_FNA_SP_BEE_BUZZ
#define FNA_SP_MACAW      FL_FNA_SP_MACAW
#define FNA_SP_HOWLER     FL_FNA_SP_HOWLER
#define FNA_SP_SIREN      FL_FNA_SP_SIREN
#define FNA_SP_DOLPHIN    FL_FNA_SP_DOLPHIN
#define FNA_SP_WHALE      FL_FNA_SP_WHALE
#define FNA_SP_PRIMATE    FL_FNA_SP_PRIMATE
#define FNA_SP_WATERFOWL  FL_FNA_SP_WATERFOWL
#define FNA_SP_DRAGON     FL_FNA_SP_DRAGON
#define FNA_SP_KRAKEN     FL_FNA_SP_KRAKEN
#define FNA_SP_PHOENIX    FL_FNA_SP_PHOENIX
#define FNA_SP_BANSHEE    FL_FNA_SP_BANSHEE
#define FNA_SP_QUETZAL    FL_FNA_SP_QUETZAL
#define FNA_SP_ROOSTER    FL_FNA_SP_ROOSTER
#define FNA_SP_DUCK       FL_FNA_SP_DUCK
#define FNA_SP_GOOSE      FL_FNA_SP_GOOSE
#define FNA_SP_HEN        FL_FNA_SP_HEN
#define FNA_SP_CHIMP      FL_FNA_SP_CHIMP
#define FNA_SP_GIBBON     FL_FNA_SP_GIBBON
#define FNA_SP_TITI       FL_FNA_SP_TITI
#define FNA_SP_GRIFFIN    FL_FNA_SP_GRIFFIN
#define FNA_SP_AMARU      FL_FNA_SP_AMARU
#define FNA_SP_TOUCAN     FL_FNA_SP_TOUCAN
#define FNA_SP_DOG_SMALL  FL_FNA_SP_DOG_SMALL
#define FNA_SP_COYOTE     FL_FNA_SP_COYOTE
#define FNA_SP_SIREN_VOX  FL_FNA_SP_SIREN_VOX
#define FNA_SP_LEVIATHAN  FL_FNA_SP_LEVIATHAN
#define FNA_SP_EAGLE      FL_FNA_SP_EAGLE
#define FNA_SP_ELEPHANT   FL_FNA_SP_ELEPHANT
#define FNA_SP_SERPENT    FL_FNA_SP_SERPENT
#define FNA_SP_ELDRITCH   FL_FNA_SP_ELDRITCH
#define FNA_SP_WASP       FL_FNA_SP_WASP
#define FNA_SP_N          FL_FNA_SP_N

#define FNA_PLAY_TUNED    FL_FNA_PLAY_TUNED
#define FNA_PLAY_BIOCALL  FL_FNA_PLAY_BIOCALL
#define FNA_PLAY_N        FL_FNA_PLAY_N

static const char *const N_FAUNA_SPECIES[FNA_SP_N] = {
    "SONGBIRD",   "CICADA",    "CRICKET",   "TREEFROG",
    "BULLFROG",   "WOLF HWL",  "GROWL",     "CETACEAN",
    "AYAYMAMA",   "OWL HOOT",  "BARN OWL",  "LION ROAR",
    "BELLOW",     "BOVINE MOO","CANID BARK","BEE BUZZ",
    "MACAW",      "HOWLER",    "SIREN",     "DOLPHIN",
    "WHALE",      "PRIMATE",   "WATERFOWL", "MYTH:DRGN",
    "MYTH:KRKN",  "MYTH:PHNX", "MYTH:BNSH", "MYTH:QZT",
    "ROOSTER",    "DUCK",      "GOOSE",     "HEN",
    "CHIMP",      "GIBBON",    "MARMOSET MONKEY", "MYTH:GRIF",
    "MYTH:AMRU",
    "TOUCAN",     "SM DOG",    "COYOTE",    "SIREN2",
    "LEVIAT",     "EAGLE",     "ELEPH",     "SERPNT",
    "ELDRCH",     "WASP"
};

static const char *const N_FAUNA_PLAY[FNA_PLAY_N] = {
    "TUNED", "BIO-CALL"
};

typedef fl_fauna_sp_spec_t fauna_sp_spec_t;
#define FAUNA_SPEC FL_FAUNA_SPEC

typedef fl_fauna_vst_t fauna_vst_t;

typedef struct {
    fauna_vst_t v[FAUNA_POLY];
} fauna_mem_t;

#ifdef ENG_MEM_FITS
ENG_MEM_FITS("FAUNA", sizeof(fauna_mem_t));
#else
_Static_assert(sizeof(fauna_mem_t) <= 34816u, "FAUNA state over ENG_MEM_PART");
#endif

static void fauna_note_on(track_t *t, voice_t *v)
{
    uint32_t p = (uint32_t)(t - trk) % NPART;
    uint32_t vi = (uint32_t)(v - t->v);
    fauna_mem_t *fm = (fauna_mem_t *)ENG_MEM(p);
    uint32_t seed;
    uint8_t sp;

    if (vi >= FAUNA_POLY)
        return;
    seed = (v->age * 2654435761u) ^ ((p + 1u) * 0x9E3779B9u) ^ ((vi + 1u) * 0x85EBCA6Bu) ^ 0xFA621001u;
    sp = (uint8_t)clamp(t->p[P_E0], 0, FNA_SP_N - 1);
    fl_fauna_note_on(&fm->v[vi], seed, (float)v->ph[0] * (1.0f / 4294967296.0f), sp, (uint32_t)t->p[P_E1]);
}

static void fauna_render_core(track_t *t, voice_t *v, float *out_l, float *out_r, int32_t *out, uint32_t n, const vmod_t *m)
{
    uint32_t p_idx = (uint32_t)(t - trk) % NPART;
    uint32_t vi = (uint32_t)(v - t->v);
    fauna_mem_t *fm = (fauna_mem_t *)ENG_MEM(p_idx);
    fauna_vst_t *vs;
    const ul_fna2_cfg_t *f2 = &ul_fna2_cfg[p_idx % NTRK];
    fl_fauna_params_t in;
    float y_buf[CTL], pan_buf[CTL];
    uint32_t i, k;
    int32_t *vside;

    if (vi >= FAUNA_POLY || n == 0u || n > CTL)
        return;
    vs = &fm->v[vi];
    if (!vs->inited)
        fauna_note_on(t, v);

    in.fs = (float)FS;
    for (k = 0u; k < 8u; k++)
        in.p[k] = t->p[P_E0 + k];
    in.ftype      = t->p[P_FTYPE];
    in.base_inc   = m->inc;
    in.fine       = m->fine;
    in.shape_mod  = m->shape;
    in.cutoff_mod = m->cutoff;
    in.env_q15    = m->envq15;
    in.pitch16    = v->pitch16;
    in.f2_active       = f2->active;
    in.f2_species_b    = f2->species_b;
    in.f2_hybrid_morph = f2->hybrid_morph;
    in.f2_subharm      = f2->subharm;
    in.f2_chaos        = f2->chaos;
    in.f2_breath_fire  = f2->breath_fire;
    in.f2_click_rattle = f2->click_rattle;
    in.f2_phrase_shape = f2->phrase_shape;
    in.f2_tract_size   = f2->tract_size;
    in.f2_formant_q    = f2->formant_q;
    in.f2_stereo_w     = f2->stereo_w;

    fl_fauna_render_core(vs, &in, y_buf, pan_buf, n);

    float spread01 = (float)clamp(t->p[P_E6], 0, 127) * (1.0f / 127.0f);
    float stereo_w01 = f2->active ? ((float)f2->stereo_w * (1.0f / 127.0f)) : (0.28f * spread01);
    vside = (!out_l && out && stereo_w01 > 0.03f) ? ul_voice_side_ptr() : 0;

    if (out_l && out_r) {
        float fs_gain = (float)VOICE_FS * (1.0f / 32768.0f) * 0.90f;
        for (i = 0u; i < n; i++) {
            float a_cur = m ? ((float)(m->amp0 + (((int32_t)m->amp1 - (int32_t)m->amp0) * (int32_t)i) / (int32_t)(n ? n : 1u)) * (1.0f / 32768.0f)) : 1.0f;
            float mono_f = y_buf[i] * a_cur * fs_gain;
            float side_f = mono_f * pan_buf[i];
            out_l[i] += fl_fauna_clampf(mono_f + side_f, -0.92f, 0.92f);
            out_r[i] += fl_fauna_clampf(mono_f - side_f, -0.92f, 0.92f);
        }
    } else if (out) {
        for (i = 0u; i < n; i++) {
            int32_t samp = (int32_t)(y_buf[i] * 29500.0f);
            int32_t vsmp = voice_amp(samp, m, i);
            out[i] += vsmp;
            if (vside)
                vside[i] = (int32_t)((float)vsmp * pan_buf[i]);
        }
    }
    if (vside)
        ul_voice_side_commit();
}

static void fauna_render_f32(track_t *t, voice_t *v, float *out_l, float *out_r, uint32_t n, const vmod_t *m)
{
    fauna_render_core(t, v, out_l, out_r, NULL, n, m);
}

static void fauna_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    fauna_render_core(t, v, NULL, NULL, out, n, m);
}

/* ---------------------------------------------------------------------------
 * 94 Curated Factory Presets (0..85 preserved + 86..93 Bioacoustics 2026 Frontier)
 * {SPECIES, PLAY, EXCIT, TENSION, TRACHEA, RATE, SPREAD, DAMP}, {A,D,S,R}, fenv, mono, FX, PAT
 * --------------------------------------------------------------------------- */
static const preset_t FAUNA_PRESETS[94] = {
    { "DAWN WREN",  { FNA_SP_SONGBIRD,    FNA_PLAY_BIOCALL, 86, 74, 68, 72, 34,  98 }, {  4, 88, 114, 58 }, 16, 0, FX(0, 18, 32, 62), PAT(3)  },
    { "SYRINX FLUTE", { FNA_SP_SONGBIRD,    FNA_PLAY_TUNED,   76, 56, 62, 42, 28,  92 }, {  8, 84, 112, 48 }, 18, 0, FX(0, 24, 28, 52), PAT(4)  },
    { "SUMMER CICADA", { FNA_SP_CICADA,      FNA_PLAY_BIOCALL, 88, 64, 72, 68, 76, 108 }, { 14, 90, 116, 64 }, 12, 0, FX(0, 22, 24, 58), PAT(5)  },
    { "SWARM BUZZ", { FNA_SP_CICADA,      FNA_PLAY_TUNED,   78, 58, 66, 54, 84,  96 }, {  2, 82, 108, 42 }, 22, 0, FX(4, 30, 22, 44), PAT(13) },

    { "NIGHT CRICKET", { FNA_SP_CRICKET,     FNA_PLAY_BIOCALL, 84, 68, 74, 76, 42, 112 }, {  0, 84, 110, 44 }, 14, 0, FX(0, 14, 28, 56), PAT(7)  },
    { "CHIRP BELL", { FNA_SP_CRICKET,     FNA_PLAY_TUNED,   72, 52, 64, 48, 36,  94 }, {  0, 82,  68, 56 }, 24, 0, FX(0, 24, 34, 58), PAT(7)  },
    { "RAIN PEEPER", { FNA_SP_TREEFROG,    FNA_PLAY_BIOCALL, 82, 78, 70, 64, 26,  96 }, {  2, 84, 110, 48 }, 20, 0, FX(0, 16, 26, 54), PAT(3)  },
    { "REED QUACK", { FNA_SP_TREEFROG,    FNA_PLAY_TUNED,   74, 66, 58, 38, 32,  86 }, {  0, 76,  88, 34 }, 28, 0, FX(0, 22, 20, 38), PAT(6)  },

    { "BAYOU FROG", { FNA_SP_BULLFROG,    FNA_PLAY_BIOCALL, 90, 62, 54, 56, 38,  78 }, {  6, 88, 114, 52 }, 18, 1, FX(4, 12, 18, 48), PAT(2)  },
    { "GULAR BASS", { FNA_SP_BULLFROG,    FNA_PLAY_TUNED,   84, 54, 48, 28, 26,  72 }, {  0, 74,  96, 28 }, 32, 1, FX(6,  8,  0, 14), PAT(2)  },
    { "TIMBER WOLF",  { FNA_SP_WOLF,        FNA_PLAY_BIOCALL, 86, 72, 64, 52, 48,  88 }, { 16, 92, 116, 72 }, 14, 0, FX(0, 26, 36, 70), PAT(5)  },
    { "PACK CHOIR", { FNA_SP_WOLF,        FNA_PLAY_TUNED,   78, 60, 68, 40, 72,  86 }, { 32, 92, 118, 78 }, 16, 0, FX(0, 38, 30, 66), PAT(5)  },

    { "BEAST SNARL", { FNA_SP_GROWL,       FNA_PLAY_BIOCALL, 96, 74, 56, 68, 52,  82 }, {  4, 86, 112, 44 }, 26, 1, FX(8, 14, 16, 38), PAT(1)  },
    { "SUB DIPLODOCUS",  { FNA_SP_GROWL,       FNA_PLAY_TUNED,   88, 62, 50, 44, 42,  76 }, {  0, 76, 102, 26 }, 34, 1, FX(8, 10,  0, 16), PAT(2)  },
    { "OCEAN WHALE", { FNA_SP_CETACEAN,    FNA_PLAY_BIOCALL, 82, 68, 66, 54, 58,  92 }, { 22, 94, 118, 82 }, 14, 0, FX(0, 34, 42, 78), PAT(5)  },
    { "SONAR LEAD", { FNA_SP_CETACEAN,    FNA_PLAY_TUNED,   74, 56, 60, 46, 44,  96 }, {  6, 84, 108, 54 }, 20, 0, FX(0, 28, 36, 62), PAT(4)  },

    /* 16..31: Lote A1 Bioacoustic Expansion */
    { "AYAYMAMA",   { FNA_SP_AYAYMAMA,    FNA_PLAY_BIOCALL, 80, 66, 60, 58, 28,  94 }, {  6, 90, 116, 68 }, 12, 0, FX(0, 20, 38, 74), PAT(5)  },
    { "POTOO FLUTE",  { FNA_SP_AYAYMAMA,    FNA_PLAY_TUNED,   72, 48, 58, 36, 32,  90 }, { 10, 86, 114, 54 }, 16, 0, FX(0, 24, 34, 64), PAT(4)  },
    { "PERUVIAN CRICKET", { FNA_SP_CRICKET,     FNA_PLAY_BIOCALL, 88, 72, 66, 88, 64, 114 }, {  0, 84, 112, 48 }, 12, 0, FX(0, 18, 32, 62), PAT(7)  },
    { "OWL HOOT",   { FNA_SP_OWL_HOOT,    FNA_PLAY_BIOCALL, 82, 58, 64, 52, 30,  78 }, { 12, 92, 116, 64 }, 14, 0, FX(0, 14, 34, 68), PAT(5)  },

    { "HOOT OCARINA", { FNA_SP_OWL_HOOT,    FNA_PLAY_TUNED,   74, 52, 60, 38, 26,  84 }, {  8, 86, 110, 46 }, 18, 0, FX(0, 20, 28, 56), PAT(3)  },
    { "BARN OWL SHRIEK",    { FNA_SP_BARN_OWL,    FNA_PLAY_BIOCALL, 92, 78, 68, 62, 48, 108 }, {  2, 86, 112, 52 }, 20, 0, FX(4, 18, 30, 62), PAT(6)  },
    { "SHRIEK LEAD",  { FNA_SP_BARN_OWL,    FNA_PLAY_TUNED,   84, 68, 62, 44, 54, 102 }, {  0, 80,  96, 38 }, 26, 0, FX(6, 26, 26, 48), PAT(4)  },
    { "LION ROAR",  { FNA_SP_LION_ROAR,   FNA_PLAY_BIOCALL, 94, 72, 74, 54, 46,  80 }, {  8, 92, 116, 58 }, 24, 1, FX(8, 10, 20, 46), PAT(2)  },

    { "ROAR BASS",  { FNA_SP_LION_ROAR,   FNA_PLAY_TUNED,   88, 64, 66, 34, 32,  74 }, {  0, 78, 104, 28 }, 34, 1, FX(8,  6,  0, 14), PAT(8)  },
    { "STAG BELLOW", { FNA_SP_BELLOW,      FNA_PLAY_BIOCALL, 86, 70, 68, 50, 40,  86 }, { 14, 92, 116, 62 }, 18, 1, FX(2, 16, 24, 56), PAT(5)  },
    { "HORN PAD",   { FNA_SP_BELLOW,      FNA_PLAY_TUNED,   78, 62, 64, 38, 66,  88 }, { 34, 94, 118, 76 }, 16, 0, FX(0, 36, 30, 68), PAT(5)  },
    { "PASTOR MOO", { FNA_SP_BOVINE_MOO,  FNA_PLAY_BIOCALL, 82, 58, 62, 52, 34,  82 }, { 10, 90, 114, 54 }, 16, 1, FX(0, 12, 18, 44), PAT(2)  },

    { "NASAL KEYS", { FNA_SP_BOVINE_MOO,  FNA_PLAY_TUNED,   76, 54, 60, 34, 30,  88 }, {  4, 82, 106, 40 }, 22, 0, FX(0, 22, 24, 48), PAT(6)  },
    { "CANID BARK", { FNA_SP_CANID_BARK,  FNA_PLAY_BIOCALL, 90, 74, 64, 60, 36,  96 }, {  0, 82, 108, 42 }, 22, 1, FX(4, 10, 22, 46), PAT(6)  },
    { "PLOSIVE PLUCK", { FNA_SP_CANID_BARK,  FNA_PLAY_TUNED,   80, 66, 58, 28, 28,  92 }, {  0, 70,  48, 34 }, 28, 0, FX(2, 18, 26, 44), PAT(3)  },
    { "HORNET BUZZ", { FNA_SP_WASP,        FNA_PLAY_BIOCALL, 82, 10, 36, 54, 62,  74 }, {  4, 88, 114, 48 }, 18, 0, FX(2, 24, 22, 46), PAT(13) },

    /* 32..66: FAUNA Pro World Bioacoustics + MYTHOS Sub-Bank */
    /* South America */
    { "SCARLET MACAW",  { FNA_SP_MACAW,       FNA_PLAY_BIOCALL, 88, 76, 64, 62, 34, 100 }, {  2, 86, 112, 52 }, 18, 0, FX(0, 14, 28, 56), PAT(6)  },
    { "TOUCAN",      { FNA_SP_TOUCAN,      FNA_PLAY_BIOCALL, 82, 58, 66, 68, 28,  84 }, {  2, 84, 108, 48 }, 16, 0, FX(0, 12, 24, 52), PAT(6)  },
    { "HOWLER MONKEY",   { FNA_SP_HOWLER,      FNA_PLAY_BIOCALL, 92, 68, 86, 54, 48,  84 }, { 10, 92, 116, 66 }, 18, 1, FX(4, 16, 26, 62), PAT(2)  },
    { "JAGUAR",     { FNA_SP_GROWL,       FNA_PLAY_BIOCALL, 94, 72, 68, 60, 44,  84 }, {  4, 88, 114, 50 }, 22, 1, FX(6, 12, 20, 48), PAT(1)  },
    { "ANDEAN CONDOR", { FNA_SP_BANSHEE,     FNA_PLAY_BIOCALL, 82, 62, 74, 46, 52,  94 }, { 14, 92, 116, 68 }, 16, 0, FX(0, 22, 34, 70), PAT(5)  },

    /* Canto de Sirena */
    { "SIREN SONG", { FNA_SP_SIREN,       FNA_PLAY_BIOCALL, 80, 62, 72, 48, 64,  96 }, { 20, 94, 118, 78 }, 16, 0, FX(0, 32, 38, 78), PAT(5)  },

    /* Marine */
    { "DOLPHIN",     { FNA_SP_DOLPHIN,     FNA_PLAY_BIOCALL, 86, 70, 62, 68, 38, 104 }, {  2, 88, 114, 56 }, 16, 0, FX(0, 20, 32, 64), PAT(4)  },
    { "ORCA",       { FNA_SP_DOLPHIN,     FNA_PLAY_BIOCALL, 88, 52, 82, 54, 46,  90 }, {  4, 90, 116, 64 }, 18, 0, FX(0, 24, 34, 68), PAT(5)  },
    { "HUMPBACK WHALE",   { FNA_SP_WHALE,       FNA_PLAY_BIOCALL, 84, 64, 96, 48, 58,  86 }, { 24, 94, 118, 82 }, 14, 0, FX(0, 30, 40, 78), PAT(5)  },
    { "BLUE WHALE", { FNA_SP_WHALE,       FNA_PLAY_BIOCALL, 96, 62, 78, 42, 54, 106 }, {  6, 96, 122, 86 }, 14, 1, FX(2, 26, 36, 76), PAT(2)  },

    /* Insects */
    { "HONEY BEE",      { FNA_SP_BEE_BUZZ,    FNA_PLAY_BIOCALL, 84, 64, 58, 56, 58,  92 }, {  4, 86, 112, 46 }, 16, 0, FX(0, 20, 18, 40), PAT(13) },
    { "WASP",     { FNA_SP_WASP,        FNA_PLAY_BIOCALL, 90, 64, 68, 76, 68, 108 }, {  2, 86, 114, 44 }, 18, 0, FX(2, 24, 20, 42), PAT(13) },
    { "CICADA",    { FNA_SP_CICADA,      FNA_PLAY_BIOCALL, 86, 66, 68, 72, 74, 106 }, { 10, 90, 116, 60 }, 12, 0, FX(0, 22, 24, 56), PAT(5)  },
    { "CRICKET",     { FNA_SP_CRICKET,     FNA_PLAY_BIOCALL, 84, 68, 70, 80, 40, 110 }, {  0, 84, 110, 46 }, 14, 0, FX(0, 14, 26, 54), PAT(7)  },

    /* Primates */
    { "CHIMPANZEE",  { FNA_SP_CHIMP,       FNA_PLAY_BIOCALL, 88, 72, 64, 68, 42,  96 }, {  4, 88, 114, 52 }, 18, 0, FX(0, 16, 24, 54), PAT(6)  },
    { "SILVERBACK GORILLA",     { FNA_SP_HOWLER,      FNA_PLAY_BIOCALL, 92, 54, 94, 46, 50,  80 }, {  8, 90, 116, 60 }, 20, 1, FX(6, 12, 18, 48), PAT(2)  },
    { "GIBBON",      { FNA_SP_GIBBON,      FNA_PLAY_BIOCALL, 82, 82, 58, 52, 36,  98 }, { 10, 90, 116, 66 }, 14, 0, FX(0, 22, 34, 68), PAT(5)  },
    { "MARMOSET MONKEY",  { FNA_SP_TITI,        FNA_PLAY_BIOCALL, 84, 80, 56, 86, 30, 104 }, {  2, 84, 108, 44 }, 16, 0, FX(0, 14, 24, 50), PAT(3)  },

    /* Birds / Poultry */
    { "DUCK",       { FNA_SP_DUCK,        FNA_PLAY_BIOCALL, 84, 66, 62, 64, 34,  94 }, {  2, 84, 110, 42 }, 18, 0, FX(0, 12, 18, 42), PAT(6)  },
    { "GOOSE",  { FNA_SP_GOOSE,       FNA_PLAY_BIOCALL, 88, 54, 78, 52, 40,  88 }, {  4, 88, 114, 50 }, 18, 0, FX(0, 14, 22, 48), PAT(6)  },
    { "ROOSTER",      { FNA_SP_ROOSTER,     FNA_PLAY_BIOCALL, 90, 82, 66, 58, 36, 102 }, {  4, 90, 116, 54 }, 20, 0, FX(0, 16, 26, 56), PAT(4)  },
    { "HEN",    { FNA_SP_HEN,         FNA_PLAY_BIOCALL, 80, 70, 54, 82, 32,  96 }, {  0, 82, 106, 38 }, 16, 0, FX(0, 10, 16, 38), PAT(7)  },
    { "OWL",       { FNA_SP_OWL_HOOT,    FNA_PLAY_BIOCALL, 82, 56, 66, 50, 32,  80 }, { 12, 92, 116, 66 }, 14, 0, FX(0, 16, 34, 68), PAT(5)  },

    /* Canines */
    { "WOLF",       { FNA_SP_WOLF,        FNA_PLAY_BIOCALL, 86, 70, 68, 50, 50,  88 }, { 16, 92, 116, 72 }, 14, 0, FX(0, 26, 36, 70), PAT(5)  },
    { "LARGE DOG",  { FNA_SP_CANID_BARK,  FNA_PLAY_BIOCALL, 92, 54, 72, 54, 36,  78 }, {  0, 84, 110, 44 }, 22, 1, FX(4, 10, 20, 44), PAT(6)  },
    { "SMALL DOG",  { FNA_SP_DOG_SMALL,   FNA_PLAY_BIOCALL, 86, 82, 52, 74, 30, 104 }, {  0, 80, 106, 36 }, 20, 0, FX(2, 12, 22, 42), PAT(7)  },
    { "COYOTE FOX", { FNA_SP_COYOTE,      FNA_PLAY_BIOCALL, 88, 78, 58, 72, 44,  98 }, {  6, 88, 114, 58 }, 16, 0, FX(0, 20, 30, 62), PAT(5)  },

    /* MYTHOS Sub-Bank */
    { "MYTHOS:DRAGON",  { FNA_SP_DRAGON,  FNA_PLAY_BIOCALL, 94, 76,104, 48, 56,  86 }, { 10, 94, 118, 72 }, 22, 1, FX(2, 18, 28, 68), PAT(2)  },
    { "MYTHOS:KRAKEN",  { FNA_SP_KRAKEN,  FNA_PLAY_BIOCALL, 92, 64,116, 42, 62,  80 }, { 18, 96, 120, 78 }, 18, 1, FX(6, 24, 34, 74), PAT(2)  },
    { "MYTHOS:GRIFFIN",   { FNA_SP_GRIFFIN, FNA_PLAY_BIOCALL, 88, 72, 74, 54, 48,  94 }, {  6, 88, 114, 58 }, 20, 0, FX(4, 20, 28, 60), PAT(4)  },
    { "MYTHOS:PHOENIX",   { FNA_SP_PHOENIX, FNA_PLAY_BIOCALL, 86, 70, 66, 56, 62, 104 }, { 12, 92, 118, 72 }, 18, 0, FX(0, 30, 38, 76), PAT(5)  },
    { "MYTHOS:BANSHEE", { FNA_SP_BANSHEE, FNA_PLAY_BIOCALL, 90, 76, 72, 60, 64,  98 }, { 14, 92, 118, 76 }, 18, 0, FX(2, 28, 38, 78), PAT(5)  },
    { "MYTHOS:LEVIATHAN",  { FNA_SP_LEVIATHAN, FNA_PLAY_BIOCALL, 92, 56, 82, 42, 58,  68 }, { 22, 94, 118, 78 }, 16, 1, FX(0, 26, 36, 74), PAT(2)  },
    { "MYTHOS:QUETZAL",  { FNA_SP_QUETZAL, FNA_PLAY_BIOCALL, 86, 68, 78, 62, 52,  98 }, {  8, 90, 116, 68 }, 18, 0, FX(0, 24, 34, 70), PAT(4)  },
    { "MYTHOS:AMARU",   { FNA_SP_AMARU,   FNA_PLAY_BIOCALL, 84, 66, 84, 48, 56,  94 }, { 14, 92, 118, 72 }, 16, 0, FX(0, 28, 36, 72), PAT(5)  },

    /* 67..85: FAUNA v2 Overhaul +16 Animal/Mythos + 3 Cosmic Horror Sub-Bank */
    { "SIREN SONG 2",   { FNA_SP_SIREN_VOX,  FNA_PLAY_BIOCALL, 82, 58, 66, 52, 54,  98 }, { 18, 94, 118, 82 }, 12, 0, FX(0, 28, 36, 82), PAT(5)  },
    { "GOLDEN EAGLE",    { FNA_SP_EAGLE,      FNA_PLAY_BIOCALL, 88, 72, 62, 60, 42, 108 }, {  4, 88, 114, 64 }, 18, 0, FX(0, 18, 32, 68), PAT(4)  },
    { "ELEPHANT",       { FNA_SP_ELEPHANT,   FNA_PLAY_BIOCALL, 92, 74, 72, 54, 40,  88 }, {  6, 92, 116, 62 }, 22, 1, FX(4, 14, 24, 58), PAT(2)  },
    { "HYENA",          { FNA_SP_CANID_BARK, FNA_PLAY_BIOCALL, 90, 84, 52, 86, 46, 102 }, {  0, 84, 110, 46 }, 22, 0, FX(4, 16, 26, 52), PAT(6)  },
    { "STAG CALL",   { FNA_SP_BELLOW,     FNA_PLAY_BIOCALL, 88, 66, 76, 48, 44,  84 }, { 12, 92, 116, 66 }, 18, 1, FX(2, 18, 28, 64), PAT(5)  },
    { "BELUGA WHALE", { FNA_SP_DOLPHIN,    FNA_PLAY_BIOCALL, 82, 58, 72, 58, 52,  98 }, {  8, 90, 116, 72 }, 16, 0, FX(0, 28, 36, 76), PAT(5)  },
    { "COYOTE YIP",     { FNA_SP_COYOTE,     FNA_PLAY_BIOCALL, 86, 78, 58, 76, 44, 100 }, {  2, 86, 112, 52 }, 18, 0, FX(0, 18, 28, 60), PAT(6)  },
    { "PUMA SCREAM",     { FNA_SP_BARN_OWL,   FNA_PLAY_BIOCALL, 92, 74, 72, 54, 48,  96 }, {  4, 88, 114, 58 }, 20, 1, FX(4, 20, 32, 66), PAT(5)  },
    { "RATTLESNAKE",       { FNA_SP_SERPENT,    FNA_PLAY_BIOCALL, 74, 72, 64, 54, 46,  74 }, {  0, 84, 112, 48 }, 16, 0, FX(0, 16, 26, 56), PAT(7)  },
    { "MYTHOS:CERBERUS", { FNA_SP_CANID_BARK, FNA_PLAY_BIOCALL, 96, 76, 86, 58, 68,  84 }, {  4, 90, 116, 60 }, 24, 1, FX(6, 24, 30, 66), PAT(2)  },
    { "MYTHOS:BASILISK",{ FNA_SP_SERPENT,   FNA_PLAY_BIOCALL, 92, 74, 76, 66, 56, 108 }, {  2, 88, 114, 58 }, 20, 0, FX(4, 22, 32, 68), PAT(6)  },
    { "MYTHOS:WENDIGO", { FNA_SP_WOLF,       FNA_PLAY_BIOCALL, 90, 76, 74, 50, 58,  92 }, { 12, 92, 116, 74 }, 18, 0, FX(4, 28, 38, 76), PAT(5)  },
    { "MYTHOS:BEHEMOTH",{ FNA_SP_ELEPHANT,   FNA_PLAY_BIOCALL, 96, 72, 92, 42, 62,  78 }, { 14, 96, 120, 74 }, 22, 1, FX(6, 20, 28, 70), PAT(2)  },
    { "MYTHOS:HYDRA",   { FNA_SP_DRAGON,     FNA_PLAY_BIOCALL, 94, 78, 88, 58, 76,  88 }, {  8, 92, 118, 70 }, 20, 0, FX(4, 30, 34, 72), PAT(2)  },
    { "MYTHOS:CHIMERA", { FNA_SP_LION_ROAR,  FNA_PLAY_BIOCALL, 94, 76, 80, 56, 60,  88 }, {  6, 90, 116, 62 }, 22, 1, FX(6, 22, 30, 66), PAT(2)  },
    { "MYTHOS:THUNDERBIRD",{ FNA_SP_EAGLE,    FNA_PLAY_BIOCALL, 92, 74, 74, 52, 64, 106 }, {  6, 92, 116, 72 }, 18, 0, FX(2, 26, 36, 78), PAT(4)  },
    { "COSMIC:CTHULHU", { FNA_SP_ELDRITCH,   FNA_PLAY_BIOCALL, 94, 70, 96, 40, 74,  78 }, { 28, 98, 122, 88 }, 16, 0, FX(4, 32, 42, 88), PAT(5)  },
    { "COSMIC:DAGON",   { FNA_SP_ELDRITCH,   FNA_PLAY_BIOCALL, 90, 66, 88, 48, 66,  84 }, { 22, 96, 120, 84 }, 16, 0, FX(2, 30, 40, 84), PAT(5)  },
    { "COSMIC:TIAMAT",  { FNA_SP_ELDRITCH,   FNA_PLAY_TUNED,   92, 74, 84, 52, 78,  86 }, { 24, 96, 120, 86 }, 18, 0, FX(4, 34, 38, 86), PAT(5)  },
    /* 86..93: v5.27 Bioacoustics 2026 Frontier Models (Bilateral Syrinx, 2-Mass ODE, Multi-Rib, IPI Coda, Elastic Sac) */
    { "LYREBIRD BIPHONIC",    { FNA_SP_SONGBIRD,  FNA_PLAY_BIOCALL, 90, 78, 72, 76, 98, 108 }, {  4, 88, 114, 58 }, 18, 0, FX(0, 22, 34, 68), PAT(4) },
    { "WHALE IPI CODA",       { FNA_SP_WHALE,     FNA_PLAY_BIOCALL, 92, 66, 86, 44, 84,  88 }, { 14, 96, 120, 82 }, 16, 0, FX(0, 28, 38, 78), PAT(5) },
    { "TERMINAL BUZZ",        { FNA_SP_DOLPHIN,   FNA_PLAY_BIOCALL, 94, 76, 68, 112, 62, 112 }, {  0, 82, 110, 48 }, 20, 0, FX(0, 24, 32, 62), PAT(13) },
    { "CICADA MULTI-RIB",     { FNA_SP_CICADA,    FNA_PLAY_BIOCALL, 96, 72, 74, 84, 88, 114 }, {  6, 90, 114, 58 }, 14, 0, FX(0, 24, 28, 60), PAT(5) },
    { "TWO-MASS ROAR",        { FNA_SP_LION_ROAR, FNA_PLAY_BIOCALL, 98, 82, 80, 52, 56,  84 }, {  6, 92, 116, 62 }, 24, 1, FX(6, 14, 22, 54), PAT(2) },
    { "TUNGARA SAC CHUCK",    { FNA_SP_TREEFROG,  FNA_PLAY_BIOCALL, 88, 74, 64, 92, 38,  98 }, {  2, 84, 110, 46 }, 22, 0, FX(0, 18, 28, 56), PAT(6) },
    { "GIBBON GREAT CALL",    { FNA_SP_GIBBON,    FNA_PLAY_BIOCALL, 86, 84, 62, 56, 66, 102 }, {  8, 92, 118, 72 }, 16, 0, FX(0, 26, 36, 74), PAT(5) },
    { "ALPINE MARMOT WHISTLE",{ FNA_SP_TITI,      FNA_PLAY_BIOCALL, 92, 86, 58, 78, 42, 112 }, {  0, 82, 108, 44 }, 20, 0, FX(0, 18, 30, 62), PAT(4) },
};

static const engine_t ENG_FAUNA = {
    .name       = "FAUNA",
    .page_title = { "SYRINX", "TRACT" },
    .edit = {
        { "SPECIES", F_ENUM,   0, FNA_SP_N - 1,   0, N_FAUNA_SPECIES, 0 },
        { "PLAY",    F_ENUM,   0, FNA_PLAY_N - 1, 0, N_FAUNA_PLAY,    0 },
        { "EXCIT",   F_PCT,    0, 127,           76, 0,               0 },
        { "TENSION", F_PCT,    0, 127,           64, 0,               0 },
        { "TRACHEA", F_PCT,    0, 127,           62, 0,               0 },
        { "RATE",    F_PCT,    0, 127,           52, 0,               0 },
        { "SPREAD",  F_PCT,    0, 127,           36, 0,               0 },
        { "DAMP",    F_CUTOFF, 0, 127,           90, 0,               0 },
    },
    .presets  = FAUNA_PRESETS,
    .npresets = NELEM(FAUNA_PRESETS),
    .knob     = { P_E2, P_E3, P_E4, P_E5 },
    .poly     = FAUNA_POLY,
    .mem      = (uint16_t)sizeof(fauna_mem_t),
    .keep     = 0u,
    .note_on  = fauna_note_on,
    .render   = fauna_render,
};

#endif /* UNLEASHED_ENG_FAUNA_C */
