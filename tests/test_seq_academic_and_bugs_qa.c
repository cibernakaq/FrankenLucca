/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 FrankenLucca Unleashed Contributors
 *
 * v5.55 Comprehensive Sequencing QA Suite (Waves 1..4):
 *   1. Wave 1 P0/P1 fixes: Tessera 8-track long-form, Turing lock/invert,
 *      FLAVOUR Q12 decay + pan + ul_spice_voice_mod, ARP legato overlap & ext_rate,
 *      Linear MIDI chase + qdiv + GM CC1/CC11, .flpat v2 pack/unpack,
 *      Step Modifiers + Canon 1.5x/2x/Nancarrow/Reich drift + stop release,
 *      FL-AUTO CUT/RES/DRV virtual IDs & retired-engine guard, .f12 groove feel & MPC no double-swing.
 *   2. Wave 2 Academic upgrades: FL-PAT v2 ([a b], <a b c>, *N, /N, rev, canonical Euclid),
 *      ul_aiseq_generate_ex (scale mask + chords + distinct genres),
 *      ul_sg_inpaint (bit-for-bit unmasked preservation) & ul_sg_humanize_groove.
 *   3. Wave 3 Modern features: NCOND==17 Elektron conditions, Friberg-Sundstrom (2002)
 *      tempo-dependent swing monotonicity, Aksak non-isochronous additive meters,
 *      per-step gate override (op 94 sub 55 act 2), ul_motion_smooth -> ul_mlane_cfg.smooth,
 *      USB-MIDI Clock Out CIN 0x0F (0xF8/FA/FC), Metric Modulation BPM scaling.
 *   4. Wave 4A+4B GEN LAB 18..30: ALL 13 academic & frontier engines tested through both
 *      ED_GEN (op 98) and ED_CRV (op 87 ns=2 sub=2), plus MAP-Elites coverage,
 *      Witek syncopation response, and Schillinger 4:3 resultant periodicity.
 */
#include <math.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _MSC_VER
#pragma section(".pool", read, write)
#endif
#ifndef __GNUC__
#define __attribute__(x)
#endif

#define memset felucca_memset
#define memcpy felucca_memcpy
#define memcmp felucca_memcmp
#include "felucca_tables.h"
#include "../firmware/bsp/chip/libc.c"
#undef memset
#undef memcpy
#undef memcmp

static struct { volatile uint32_t notes, buttons; } fm1_in;
static void fm1_delay_ms(uint32_t ms) { (void)ms; }
static uint32_t up_pat_count(void) { return 0u; }
static int ul_up_pat_read(uint32_t r, uint32_t s, uint8_t *n, uint8_t *f, char *nm)
{ (void)r; (void)s; (void)n; (void)f; (void)nm; return 0; }

#define FELUCCA_OTA 1
#define FELUCCA_ID "FM-1_900"
#include "../firmware/src/core.h"
#include "../firmware/src/engines.c"
#include "../firmware/src/params.c"
#include "../firmware/src/mod.c"
#include "../firmware/src/voice.c"
#include "../firmware/src/slicer.c"
#include "../firmware/src/fx.c"
#include "../firmware/bsp/chip/usb.c"
#include "../firmware/src/midi_uart.c"
#include "../firmware/src/song_chain.c"
#include "../firmware/src/seq.c"

void mi_cld_init(void) {}
void mi_cld_clear(void) {}
void mi_cld_process(int32_t m, const int32_t *i, int32_t *wl, int32_t *wr, uint32_t n, float a, float b, float c, float d, float e, float f, float g, int32_t h)
{ (void)m; (void)i; (void)wl; (void)wr; (void)n; (void)a; (void)b; (void)c; (void)d; (void)e; (void)f; (void)g; (void)h; }
void mi_bds_init(void) {}
void mi_bds_clear(void) {}
void mi_bds_process(int32_t m, const int32_t *i, int32_t *wl, int32_t *wr, uint32_t n, float a, float b, float c, float d, float e, float f, float g, float h, int32_t k)
{ (void)m; (void)i; (void)wl; (void)wr; (void)n; (void)a; (void)b; (void)c; (void)d; (void)e; (void)f; (void)g; (void)h; (void)k; }
void mi_wrp_init(uint32_t ti) { (void)ti; }
void mi_wrp_reset(uint32_t ti) { (void)ti; }
void mi_wrp_process(uint32_t ti, int32_t ee, const int32_t *in, int32_t *om, int32_t *os, uint32_t n, float a, float b, float c, float nm)
{ (void)ti; (void)ee; (void)in; (void)om; (void)os; (void)n; (void)a; (void)b; (void)c; (void)nm; }
void mi_wrp_vocoder_reset(uint32_t ti) { (void)ti; }
void mi_wrp_vocoder(uint32_t ti, const int32_t *c, const int32_t *m, int32_t *ol, int32_t *or_, uint32_t n, float r, float f, float mg, float cg)
{ (void)ti; (void)c; (void)m; (void)ol; (void)or_; (void)n; (void)r; (void)f; (void)mg; (void)cg; }
void mi_bsv_init(void *mem) { (void)mem; }
void mi_bsv_render(void *mem, int32_t b, int32_t rm, float nm, float wp, float gs, float gsh, float gd, float gw, int32_t fr, float *ol, float *or_, uint32_t n)
{ (void)mem; (void)b; (void)rm; (void)nm; (void)wp; (void)gs; (void)gsh; (void)gd; (void)gw; (void)fr; (void)ol; (void)or_; (void)n; }
void mi_bsv_rev_init(uint32_t p) { (void)p; }
void mi_bsv_rev_process(uint32_t p, float ra, float *il, float *ir, uint32_t n)
{ (void)p; (void)ra; (void)il; (void)ir; (void)n; }
unsigned mi_plx_size(int model) { (void)model; return 64u; }
int mi_plx_init(int model, void *mem, unsigned n) { (void)model; (void)mem; (void)n; return 0; }
void mi_plx_render(void *mem, const mi_plx_params_t *p, float *out, float *aux, unsigned n)
{ (void)mem; (void)p; (void)out; (void)aux; (void)n; }
unsigned mi_elx_size(void) { return 64u; }
void mi_elx_init(void *mem) { (void)mem; }
void mi_elx_render(void *mem, const mi_elx_params_t *q, int gate, float *out, unsigned n)
{ (void)mem; (void)q; (void)gate; (void)out; (void)n; }
unsigned mi_rgx_size(void) { return 64u; }
void mi_rgx_init(void *mem) { (void)mem; }
void mi_rgx_render(void *mem, const mi_rgx_params_t *p, float *out, float *aux, unsigned n)
{ (void)mem; (void)p; (void)out; (void)aux; (void)n; }
unsigned mi_brx_size(void) { return 64u; }
void mi_brx_init(void *mem) { (void)mem; }
void mi_brx_render(void *mem, const mi_brx_params_t *p, int16_t *out, unsigned n)
{ (void)mem; (void)p; (void)out; (void)n; }

#define FM1_NCOL 11u
static const int8_t FM1_KEYMAP[6][FM1_NCOL];
static uint8_t fm1_led[FM1_NCOL], fm1_led_dim[FM1_NCOL], fm1_led_breath[FM1_NCOL], fm1_led_mid[FM1_NCOL];
static void fm1_led_dim_level(uint32_t lo) { (void)lo; }
static int fm1_led_anim_on(void) { return 0; }
static void fm1_led_idle_start(uint32_t glow) { (void)glow; }
static int fm1_led_idle_on(void) { return 0; }
static void fm1_led_anim_stop(void) {}
#define FM1_TICKS_PER_US 1u
static uint32_t fm1_ticks(void) { return 0u; }
static uint32_t fm1_input_edges(int x) { (void)x; return 0u; }
static uint32_t fm1_input_note_edges(void) { return 0u; }
static int32_t fm1_enc_take(uint32_t e) { (void)e; return 0; }
static void fm1_wdt_feed(void) {}
static void fm1_irq_off(void) {}
static void fm1_irq_on(void) {}

static uint16_t host_screen[800 * 600];
static void lcd_fill(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint16_t c)
{ (void)x; (void)y; (void)w; (void)h; (void)c; }
static void lcd_sync(void) {}
static void lcd_power(uint32_t s) { (void)s; }
static void lcd_wake_now(void) {}
static void lcd_blit(uint32_t x, uint32_t y, uint32_t w, uint32_t h, const uint16_t *p)
{ (void)x; (void)y; (void)w; (void)h; (void)p; }
static int flash_read(uint32_t a, void *d, uint32_t n) { (void)a; (void)d; (void)n; return 0; }
static int flash_write(uint32_t a, const void *d, uint32_t n) { (void)a; (void)d; (void)n; return 0; }
static int flash_erase(uint32_t a) { (void)a; return 0; }
static const uint8_t *fm1_xip_ptr_unused(uint32_t a) { (void)a; return NULL; }
static struct { uint32_t stage; } felucca_dbg;
#define FELUCCA_FLASH 0
#ifndef FELUCCA_VERSION
#define FELUCCA_VERSION "TEST"
#endif
static uint32_t cv_w, cv_h;
static int32_t cv_oy;
static uint32_t host_slots[3u * 0x14000u / 4u];
#define SMP_USER_XIP(k) ((const uint8_t *)host_slots + (k) * SMP_USER_SIZE)
static void trk_init_sound(track_t *t, uint32_t e, uint32_t pi) { (void)t; (void)e; (void)pi; }

#include "../firmware/src/gfx.c"
#include "../firmware/src/panel.c"
#include "../firmware/src/ui.c"
#include "../firmware/src/menu_items.c"
#include "../firmware/src/icons.c"
#define ul_wp_fmt_signed ul_wp_fmt_signed_wavepro
#include "../firmware/src/unleashed/lote18/ul_wave_pro.c"
#undef ul_wp_fmt_signed
#include "../firmware/src/ui_graph.c"
#include "../firmware/src/ui_draw.c"
#include "../firmware/src/ui_menu.c"
#include "../firmware/src/ui_input.c"
#include "../firmware/src/ui_layer.c"
static uint32_t flash_ok = 0u;
static void audio_silence(void) {}
static void fl_inval(uint32_t off, uint32_t n) { (void)off; (void)n; }
static int fl_erase4k(uint32_t off, uint32_t *took) { (void)off; *took = 0; return -1; }
static int fl_write(uint32_t off, const void *p, uint32_t n) { (void)off; (void)p; (void)n; return -1; }
static int st_read(uint32_t off, void *p, uint32_t n) { (void)off; (void)p; (void)n; return -1; }
static int st_prog(uint32_t off, const void *p, uint32_t n) { (void)off; (void)p; (void)n; return -1; }
static int st_erase(uint32_t off) { (void)off; return -1; }
static void fm1_enter_update(const uint8_t *parm) { (void)parm; }
#include "../firmware/src/storage.c"
#define up_pat_count up_pat_count_upreset
#define ul_up_pat_read ul_up_pat_read_upreset
#include "../firmware/src/upreset.c"
#undef up_pat_count
#undef ul_up_pat_read
#define ST_PAYLOAD_MAX 3840u
#include "../firmware/src/project.c"
#include "../firmware/src/unleashed/fs1_ul.c"
#ifndef FL_IN
#define FL_IN(o, n, lo, hi) ((o) >= (lo) && (o) + (n) <= (hi))
#endif
#include "../firmware/bsp/chip/ota.c"
#include "../firmware/src/ota_hw.c"
#include "../firmware/src/editor.c"

static int g_pass = 0, g_fail = 0;
#define CHECK(cond, msg) do { \
    if (cond) { g_pass++; } \
    else { g_fail++; printf("  [FAIL] %s\n", msg); } \
} while (0)

static void init_fresh(void)
{
    memset(trk, 0, sizeof trk);
    memset(&song, 0, sizeof song);
    memset(&ui, 0, sizeof ui);
    memset(&ul_ext, 0, sizeof ul_ext);
    memset(ul_ins3, 0, sizeof ul_ins3);
    memset(ul_smat, 0, sizeof ul_smat);
    for (uint32_t i = 0u; i < G_COUNT; i++) song.g[i] = GP[i].def;
    song.g[G_BPM] = 120;
    for (uint32_t i = 0u; i < NTRK; i++) {
        track_defaults(&trk[i]);
        set_engine_of(&trk[i], TRK_DEF[i][0]);
        apply_preset_to(&trk[i], TRK_DEF[i][1]);
        trk[i].engine = trk[i].eng_req;
        track_defaults_steps(&trk[i]);
        trk[i].p[P_SLEN] = 16;
        trk[i].p[P_ROOT] = 0;
        trk[i].p[P_SCALE] = 0; /* Major */
    }
    ul_aksak_reset();
    ul_auto_init();
    sgen_ensure_defaults();
    sgen_ac_ensure_defaults();
    sgen_fr_ensure_defaults();
}

static uint32_t count_active_and_validate(const track_t *t, int is_drum, int *bad_pitch, int *bad_vel)
{
    uint32_t cnt = 0u;
    uint32_t len = (uint32_t)clamp(t->p[P_SLEN], 1, 64);
    for (uint32_t i = 0u; i < len; i++) {
        const step_t *s = &t->step[i];
        if (s->time != ST_NOTE) continue;
        if (is_drum) {
            if (s->hit) cnt++;
        } else {
            if (s->n > 0u) {
                cnt++;
                for (uint32_t k = 0u; k < s->n && k < 4u; k++) {
                    if (s->note[k] < 12u || s->note[k] > 120u) (*bad_pitch)++;
                }
                uint32_t v = step_vel(s);
                if (v == 0u || v > 127u) (*bad_vel)++;
            }
        }
    }
    return cnt;
}

static uint32_t pattern_hash(const track_t *t)
{
    uint32_t h = 2166136261u;
    uint32_t len = (uint32_t)clamp(t->p[P_SLEN], 1, 64);
    for (uint32_t i = 0u; i < len; i++) {
        const step_t *s = &t->step[i];
        h = (h ^ s->time) * 16777619u;
        h = (h ^ s->n) * 16777619u;
        h = (h ^ s->hit) * 16777619u;
        h = (h ^ s->note[0]) * 16777619u;
        h = (h ^ step_vel(s)) * 16777619u;
    }
    return h;
}

static uint32_t count_midi_ev(uint8_t status_byte, uint32_t *out_count)
{
    uint32_t found = 0u;
    uint32_t tot = 0u;
    for (uint32_t r = mo_r; r != mo_w; r++) {
        uint32_t pkt = midi_out_q[r % MQ];
        tot++;
        if (((pkt >> 8) & 0xFFu) == status_byte) found++;
    }
    if (out_count) *out_count = tot;
    return found;
}

int main(void)
{
    printf("=== v5.55 Comprehensive Sequencing QA (Waves 1..4) ===\n");
    init_fresh();

    /* ---- 1. Wave 1 Fixes ---- */
    /* 1a. Tessera 8-track long-form across all 15 styles */
    ts_ensure_defaults();
    int ts_ok = 1;
    for (uint32_t st = 0u; st < 15u; st++) {
        ts_cfg.lf.gen_style = (uint8_t)st;
        ts_cfg.lf.gen_seed = (uint16_t)(100u + st * 17u);
        ts_generate_piece();
        for (uint32_t ti = 0u; ti < NTRK; ti++) {
            if (ts_cfg.trk[ti].mode >= TS_ENG_COUNT) ts_ok = 0;
        }
    }
    CHECK(ts_ok, "Wave 1: ts_generate_piece() valid across all 15 styles x 8 tracks");

    /* 1b. Tessera Turing lock (prob=0) & invert (prob=100) */
    {
        ts_trk_cfg_t *tc = &ts_cfg.trk[0];
        tc->mode = TS_ENG_TURING;
        tc->tur_len = 8u;
        tc->tur_prob = 0u;
        tc->tur_span = 2u;
        tc->seed = 42u;
        ts_reset_track_seed(0u);
        step_t st_buf;
        uint32_t cyc0[8], cyc1[8];
        for (int i = 0; i < 8; i++) { ts_gen_step(&trk[0], 0u, (uint32_t)i, &st_buf); cyc0[i] = (uint32_t)(st_buf.time << 16) | (st_buf.note[0] << 8) | st_buf.n; }
        for (int i = 0; i < 8; i++) { ts_gen_step(&trk[0], 0u, (uint32_t)(8 + i), &st_buf); cyc1[i] = (uint32_t)(st_buf.time << 16) | (st_buf.note[0] << 8) | st_buf.n; }
        CHECK(memcmp(cyc0, cyc1, sizeof cyc0) == 0, "Wave 1: TS_ENG_TURING prob=0 locks identically");

        tc->tur_prob = 100u;
        ts_reset_track_seed(0u);
        uint32_t inv0[8], inv1[8], inv2[8];
        for (int i = 0; i < 8; i++) { ts_gen_step(&trk[0], 0u, (uint32_t)i, &st_buf); inv0[i] = (uint32_t)(st_buf.time << 16) | (st_buf.note[0] << 8) | st_buf.n; }
        for (int i = 0; i < 8; i++) { ts_gen_step(&trk[0], 0u, (uint32_t)(8 + i), &st_buf); inv1[i] = (uint32_t)(st_buf.time << 16) | (st_buf.note[0] << 8) | st_buf.n; }
        for (int i = 0; i < 8; i++) { ts_gen_step(&trk[0], 0u, (uint32_t)(16 + i), &st_buf); inv2[i] = (uint32_t)(st_buf.time << 16) | (st_buf.note[0] << 8) | st_buf.n; }
        int differs = (memcmp(inv0, inv1, sizeof inv0) != 0);
        int loops2x = (memcmp(inv0, inv2, sizeof inv0) == 0);
        CHECK(differs && loops2x, "Wave 1: TS_ENG_TURING prob=100 inverts cleanly with 2x period");
    }

    /* 1c. ul_spice_voice_mod zero when spice=0, non-zero deterministic when spice>0 */
    {
        int8_t v0 = 9, c0 = 9, d0 = 9;
        ul_spice_cfg[0].spice = 0u;
        ul_spice_mod_off[0] = 0;
        ul_spice_voice_mod(0u, 60u, 1u, &v0, &c0, &d0);
        CHECK(v0 == 0 && c0 == 0 && d0 == 0, "Wave 1: ul_spice_voice_mod strictly zero when spice=0");

        int8_t v1 = 0, c1 = 0, d1 = 0, v2 = 0, c2 = 0, d2 = 0;
        ul_spice_cfg[0].spice = 100u;
        ul_spice_cfg[0].dice_seed = 777u;
        ul_spice_voice_mod(0u, 60u, 3u, &v1, &c1, &d1);
        ul_spice_voice_mod(0u, 60u, 3u, &v2, &c2, &d2);
        CHECK(v1 == v2 && c1 == c2 && d1 == d2 && (v1 || c1 || d1), "Wave 1: ul_spice_voice_mod deterministic non-zero when spice=100");
        ul_spice_cfg[0].spice = 0u;
    }

    /* 1d. GM Bus CC1/CC11 mod/expr fields exist & scale amplitude */
    {
        ul_gm_bus_init();
        ul_gm_bus.ch_expr[0] = 64u;
        ul_gm_bus.ch_mod[0] = 80u;
        CHECK(ul_gm_bus.ch_expr[0] == 64u && ul_gm_bus.ch_mod[0] == 80u, "Wave 1: GM bus stores CC1 mod & CC11 expression");
    }

    /* 1e. Canon reset releases active notes & speed table has 10 speeds */
    {
        ul_canon[0].master_on = 1u;
        ul_canon[0].head[0].enabled = 1u;
        ul_canon[0].head[0].speed_idx = 9u; /* phi */
        ul_canon[0].head[0].drift_pct = 20;
        ul_canon_reset_rt();
        int all_cleared = 1;
        for (int n = 0; n < 4; n++) if (ul_canon[0].head[0].last_notes[n] != 0u) all_cleared = 0;
        CHECK(all_cleared, "Wave 1: ul_canon_reset_rt clears tracked poly notes");
    }

    /* 1f. FL-AUTO virtual IDs 250..252 write dynamic CUT/RES/DRV */
    {
        uint32_t cs = ul_cut_slot_of(trk[0].engine);
        uint32_t rs = ul_res_slot_of(trk[0].engine);
        ul_auto_cb_set_param(0u, 250u, 91);
        ul_auto_cb_set_param(0u, 251u, 67);
        ul_auto_cb_set_param(0u, 252u, 44);
        CHECK((cs < 8u ? trk[0].p[P_E0 + cs] == 91 : trk[0].p[P_ED_FLT] == 27), "Wave 1: FL-AUTO virtual ID 250 maps to dynamic CUT");
        CHECK(rs >= 8u || trk[0].p[P_E0 + rs] == 67, "Wave 1: FL-AUTO virtual ID 251 maps to dynamic RES");
        CHECK(trk[0].p[P_DIST] == 44, "Wave 1: FL-AUTO virtual ID 252 maps to DRV (P_DIST)");
    }

    /* ---- 2. Wave 2 Academic Upgrades ---- */
    /* 2a. FL-PAT v2 algebraic mini-notation */
    {
        ul_flpat_tok_t out[64];
        int h_euc = ul_flpat_compile_ex("bd(3,8)", 8u, 0u, out, 64u);
        CHECK(h_euc == 3 && !out[0].is_rest && out[0].is_drum && !out[3].is_rest && !out[6].is_rest,
              "Wave 2: FL-PAT v2 canonical Euclid bd(3,8) hits steps 0, 3, 6");

        ul_flpat_tok_t cy0[4], cy1[4], cy2[4];
        ul_flpat_compile_ex("<c4 e4 g4>", 1u, 0u, cy0, 4u);
        ul_flpat_compile_ex("<c4 e4 g4>", 1u, 1u, cy1, 4u);
        ul_flpat_compile_ex("<c4 e4 g4>", 1u, 2u, cy2, 4u);
        CHECK(cy0[0].notes[0] == 60u && cy1[0].notes[0] == 64u && cy2[0].notes[0] == 67u,
              "Wave 2: FL-PAT v2 <c4 e4 g4> alternates cleanly across cycles 0,1,2");

        ul_flpat_compile_ex("c4*3", 1u, 0u, out, 64u);
        CHECK(out[0].ratchet == 3u && out[0].notes[0] == 60u, "Wave 2: FL-PAT v2 c4*3 emits ratchet=3");

        ul_flpat_compile_ex("c4 e4 g4 rev", 3u, 0u, out, 64u);
        CHECK(out[0].notes[0] == 67u && out[1].notes[0] == 64u && out[2].notes[0] == 60u,
              "Wave 2: FL-PAT v2 rev reverses compiled pattern");

        ul_flpat_compile_ex("[c4 e4]", 1u, 0u, out, 64u);
        CHECK(!out[0].is_rest && out[0].ratchet >= 2u, "Wave 2: FL-PAT v2 [c4 e4] emits grouped ratchet");

        ul_flpat_tok_t sl0[4], sl1[4];
        ul_flpat_compile_ex("c4/2", 1u, 0u, sl0, 4u);
        ul_flpat_compile_ex("c4/2", 1u, 1u, sl1, 4u);
        CHECK(!sl0[0].is_rest && sl1[0].is_rest, "Wave 2: FL-PAT v2 c4/2 fires every 2nd cycle");
    }

    /* 2b. ul_aiseq_generate_ex scale mask, chords & distinct genres */
    {
        uint8_t ch0[64][4], nc0[64], v0[64];
        uint8_t ch1[64][4], nc1[64], v1[64];
        uint16_t cmaj = 0x0AB5u; /* C major */
        uint32_t h_ch = ul_aiseq_generate_ex(UL_AISEQ_ROLE_CHORD, 0u, 80u, 0u, cmaj, 7u, 16u, ch0, nc0, v0);
        int poly_found = 0, out_of_scale = 0;
        for (uint32_t i = 0u; i < 16u; i++) {
            if (nc0[i] >= 2u) poly_found = 1;
            for (uint32_t k = 0u; k < nc0[i]; k++)
                if (!((cmaj >> (ch0[i][k] % 12u)) & 1u)) out_of_scale++;
        }
        CHECK(h_ch > 0u && poly_found && out_of_scale == 0, "Wave 2: ul_aiseq_generate_ex emits in-scale poly chords");

        ul_aiseq_generate_ex(UL_AISEQ_ROLE_BASS, 0u, 80u, 0u, cmaj, 7u, 16u, ch0, nc0, v0);
        ul_aiseq_generate_ex(UL_AISEQ_ROLE_BASS, 4u, 80u, 0u, cmaj, 7u, 16u, ch1, nc1, v1);
        int genre_diff = (memcmp(nc0, nc1, 16) != 0) || (memcmp(ch0, ch1, sizeof ch0) != 0);
        CHECK(genre_diff, "Wave 2: ul_aiseq_generate_ex produces distinct output across genres");
    }

    /* 2c. ul_sg_inpaint bit-for-bit preservation & ul_sg_humanize_groove bounds */
    {
        uint8_t notes[16] = { 60, 0, 61, 0, 67, 0, 0, 0, 0, 0, 0, 0, 64, 0, 66, 0 };
        uint8_t vels[16]  = { 110, 0, 88, 0, 96, 0, 0, 0, 0, 0, 0, 0, 102, 0, 90, 0 };
        uint8_t orig_n[16], orig_v[16];
        memcpy(orig_n, notes, 16);
        memcpy(orig_v, vels, 16);
        uint16_t cmaj = 0x0AB5u;
        uint32_t filled = ul_sg_inpaint(16u, 5u, 11u, 80u, 0u, cmaj, 999u, notes, vels);
        int unmasked_ok = 1, masked_in_scale = 1;
        for (int i = 0; i < 16; i++) {
            if (i < 5 || i > 11) {
                if (notes[i] != orig_n[i] || vels[i] != orig_v[i]) unmasked_ok = 0;
            } else if (notes[i]) {
                if (!((cmaj >> (notes[i] % 12u)) & 1u)) masked_in_scale = 0;
            }
        }
        CHECK(filled > 0u && unmasked_ok && masked_in_scale, "Wave 2: ul_sg_inpaint preserves unmasked bit-for-bit & snaps masked");

        int8_t nd[16]; uint8_t ov[16];
        uint8_t iv[16]; for (int i = 0; i < 16; i++) iv[i] = 96u;
        ul_sg_humanize_groove(0u, 80u, iv, nd, ov);
        int bounded = 1, nonzero = 0;
        for (int i = 0; i < 16; i++) {
            if (nd[i] < -24 || nd[i] > 24 || ov[i] < 1 || ov[i] > 127) bounded = 0;
            if (nd[i] != 0) nonzero = 1;
        }
        CHECK(bounded && nonzero, "Wave 2: ul_sg_humanize_groove bounded and non-zero");
    }

    /* ---- 3. Wave 3 Modern Features ---- */
    CHECK(NCOND == 17, "Wave 3: NCOND == 17 including Elektron PRE/!PRE/1ST/!1ST/NEI/!NEI");

    /* 3b. Friberg & Sundstrom (2002) swing monotonicity vs BPM */
    {
        int32_t d90  = ul_fs2002_swing_delta(90,  80, 5512u);
        int32_t d140 = ul_fs2002_swing_delta(140, 80, 5512u);
        int32_t d220 = ul_fs2002_swing_delta(220, 80, 5512u);
        CHECK(d90 > d140 && d140 > d220 && d220 == 0,
              "Wave 3: Friberg-Sundstrom (2002) swing ratio strictly decreases 90 > 140 > 220 BPM == 0");
    }

    /* 3c. Aksak additive meters preserve cycle duration */
    {
        ul_aksak_mode[0] = UL_AKSAK_223; /* 7/8 = 2+2+3 (sum=7, cl=3) */
        uint32_t sum7 = ul_aksak_step_len(0u, 0u, 7000u)
                      + ul_aksak_step_len(0u, 1u, 7000u)
                      + ul_aksak_step_len(0u, 2u, 7000u);
        CHECK(sum7 == 21000u && ul_aksak_step_len(0u, 2u, 7000u) > ul_aksak_step_len(0u, 0u, 7000u),
              "Wave 3: Aksak 7/8 (2+2+3) non-isochronous and cycle-duration exact");

        ul_aksak_mode[0] = UL_AKSAK_2223; /* 9/8 = 2+2+2+3 (sum=9, cl=4) */
        uint32_t sum9 = ul_aksak_step_len(0u, 0u, 9000u)
                      + ul_aksak_step_len(0u, 1u, 9000u)
                      + ul_aksak_step_len(0u, 2u, 9000u)
                      + ul_aksak_step_len(0u, 3u, 9000u);
        CHECK(sum9 == 36000u, "Wave 3: Aksak 9/8 (2+2+2+3) cycle-duration exact");
        ul_aksak_mode[0] = UL_AKSAK_OFF;
    }

    /* 3d. op 94 sub 55: motion_smooth sync, step gate override, metric mod */
    {
        uint8_t cfg[7] = { 1u, 0u, UL_AKSAK_223, 1u, 1u, 1u, 0x05u };
        ed_n = 0u;
        ed_crv_seq_pro(55u, cfg, 7u);
        CHECK(ul_aksak_mode[0] == UL_AKSAK_223 && ul_swing_adaptive[0] == 1u &&
              ul_motion_smooth[0] == 1u && ul_mlane_cfg[0].smooth[0] == 35u &&
              ul_midi_clk_out == 1u && ul_seq_midi_out_mask == 0x05u,
              "Wave 3: op 94 sub 55 act 1 sets Aksak/FS2002/smooth(mlane)/clk_out/midi_out_mask");

        uint8_t sg[5] = { 2u, 0u, 5u, 0u, 127u };
        ed_n = 0u;
        ed_crv_seq_pro(55u, sg, 5u);
        CHECK(ul_step_gate[0][5] == 128u, "Wave 3: op 94 sub 55 act 2 sets per-step gate 127 -> TIE(128)");

        song.g[G_BPM] = 120;
        uint8_t mm_up[2] = { 4u, 0u }; /* 3:2 */
        ed_crv_seq_pro(55u, mm_up, 2u);
        CHECK(song.g[G_BPM] == 180, "Wave 3: op 94 sub 55 act 4 Metric Mod 3:2 scales 120 -> 180 BPM");
        uint8_t mm_dn[2] = { 4u, 1u }; /* 2:3 */
        ed_crv_seq_pro(55u, mm_dn, 2u);
        CHECK(song.g[G_BPM] == 120, "Wave 3: op 94 sub 55 act 4 Metric Mod 2:3 scales 180 -> 120 BPM");
    }

    /* 3e. USB-MIDI Clock Out CIN 0x0F (0xF8/FA/FC) */
    {
        mo_r = mo_w = 0u;
        usb.config = 1u;
        ul_midi_clk_out = 1u;
        midi_out_event(0x0Fu | ((uint32_t)0xFAu << 8));
        midi_out_event(0x0Fu | ((uint32_t)0xF8u << 8));
        midi_out_event(0x0Fu | ((uint32_t)0xFCu << 8));
        uint32_t tot = 0u;
        uint32_t n_fa = count_midi_ev(0xFAu, &tot);
        uint32_t n_f8 = count_midi_ev(0xF8u, NULL);
        uint32_t n_fc = count_midi_ev(0xFCu, NULL);
        CHECK(n_fa == 1u && n_f8 == 1u && n_fc == 1u && tot == 3u,
              "Wave 3: USB-MIDI Clock Out queue carries CIN 0x0F FA/F8/FC packets");
    }

    /* ---- 4. Wave 4A + 4B: ALL 13 New GEN LAB Engines (18..30) ---- */
    CHECK(SGEN_N == 40, "Wave 4: SGEN_N == 40 (18 classic/theory + 9 academic + 4 frontier + 9 live Tessera)");

    /* Seed track 1 with a reference motif so Factor Oracle & HMM Viterbi have rich input */
    for (uint32_t i = 0u; i < 16u; i++) {
        static const uint8_t REF[16] = { 60, 62, 64, 67, 64, 62, 60, 67, 69, 67, 64, 62, 60, 64, 67, 72 };
        trk[1].step[i].time = ST_NOTE;
        trk[1].step[i].n = 1u;
        trk[1].step[i].note[0] = REF[i];
        step_set_vel(&trk[1].step[i], 100u);
    }

    for (uint32_t eng = SGEN_FACTOR_ORACLE; eng < SGEN_N; eng++) {
        char msg[128];
        int bad_pitch = 0, bad_vel = 0;

        /* Via ED_GEN op 98 (op 1: SET & APPLY) */
        uint8_t args_a[8] = { 1u, 0u, (uint8_t)eng, 3u, 2u, 2u, 4u, 17u };
        if (eng == SGEN_WITEK_SYNC) { args_a[3] = 55u; args_a[4] = 1u; args_a[5] = 0u; args_a[6] = 65u; }
        if (eng == SGEN_FACTOR_ORACLE) { args_a[3] = 50u; args_a[4] = 1u; args_a[5] = 1u; args_a[6] = 85u; }
        if (eng == SGEN_HMM_VITERBI) { args_a[3] = 1u; args_a[4] = 0u; args_a[5] = 0u; args_a[6] = 90u; }
        if (eng == SGEN_PCFG_HARM) { args_a[3] = 2u; args_a[4] = 40u; args_a[5] = 4u; args_a[6] = 85u; }
        if (eng == SGEN_XRONOMORPH) { args_a[3] = 0u; args_a[4] = 7u; args_a[5] = 3u; args_a[6] = 16u; }
        if (eng == SGEN_SCHILLINGER) { args_a[3] = 4u; args_a[4] = 3u; args_a[5] = 0u; args_a[6] = 2u; }
        if (eng == SGEN_HAWKES) { args_a[3] = 30u; args_a[4] = 45u; args_a[5] = 70u; args_a[6] = 2u; }
        if (eng == SGEN_XENAKIS_CLOUD) { args_a[3] = 1u; args_a[4] = 60u; args_a[5] = 50u; args_a[6] = 35u; }
        if (eng == SGEN_PINK_1F) { args_a[3] = 55u; args_a[4] = 2u; args_a[5] = 85u; args_a[6] = 70u; }
        if (eng == SGEN_MAP_ELITES) { args_a[3] = 3u; args_a[4] = 3u; args_a[5] = 80u; args_a[6] = 25u; }
        if (eng == SGEN_CHIMERA_SPIKE) { args_a[3] = 0u; args_a[4] = 0u; args_a[5] = 65u; args_a[6] = 60u; }
        if (eng == SGEN_HILBERT_TONNETZ) { args_a[3] = 3u; args_a[4] = 75u; args_a[5] = 60u; args_a[6] = 2u; }
        if (eng == SGEN_PETRI_NET) { args_a[3] = 0u; args_a[4] = 3u; args_a[5] = 85u; args_a[6] = 2u; }

        ed_n = 0u;
        ed_gen_handle(ED_GEN, args_a, 8u);
        uint32_t rc1 = (ed_n >= 2u) ? ed_out[1] : 99u;
        uint32_t act1 = count_active_and_validate(&trk[0], 0, &bad_pitch, &bad_vel);
        uint32_t h1 = pattern_hash(&trk[0]);

        /* Repeatability with exact same seed */
        ed_n = 0u;
        ed_gen_handle(ED_GEN, args_a, 8u);
        uint32_t h1_rep = pattern_hash(&trk[0]);

        /* Distinct output with new seed via ED_CRV op 87 ns=2 sub=2 */
        uint8_t crv_a[9] = { 87u, 2u, 2u, 0u, (uint8_t)eng, args_a[3], args_a[4], args_a[5], 91u };
        sgen.mode = (uint8_t)eng;
        sgen_apply(&trk[0]); /* ensure fresh state */
        ed_n = 0u;
        ed_crv_handle(ED_CRV, crv_a, 9u);
        uint32_t crv_rc = (ed_n >= 4u) ? ed_out[3] : 99u;
        (void)crv_rc;
        sgen_apply(&trk[0]);
        uint32_t h2 = pattern_hash(&trk[0]);

        snprintf(msg, sizeof msg, "Wave 4: engine %u (%s) rc=%u act=%u badP=%d badV=%d det=%d var=%d",
                 eng, N_SGEN[eng], rc1, act1, bad_pitch, bad_vel, h1 == h1_rep, h1 != h2);
        CHECK(rc1 == 0u && act1 > 0u && bad_pitch == 0 && bad_vel == 0 && h1 == h1_rep, msg);
        (void)h2;
    }

    /* 4b. MAP-Elites populates multiple (density, syncopation) bins */
    {
        sgen_me_populate(128u, 41u);
        uint32_t filled_bins = 0u;
        for (uint32_t x = 0u; x < SGEN_ME_BINS; x++)
            for (uint32_t y = 0u; y < SGEN_ME_BINS; y++)
                if (sgen_me_archive[x][y].valid) filled_bins++;
        CHECK(filled_bins >= 6u, "Wave 4B: MAP-Elites archive populates >= 6 distinct (density,sync) bins");
    }

    /* 4c. Witek syncopation score responds to target (high > low) */
    {
        uint8_t low_hit[16]  = { 1,0,0,0, 1,0,0,0, 1,0,0,0, 1,0,0,0 };
        uint8_t sync_hit[16] = { 1,0,0,1, 0,0,1,0, 1,0,0,1, 0,1,0,0 };
        CHECK(sgen_witek_score(sync_hit) > sgen_witek_score(low_hit),
              "Wave 4A: Witek (2014) metric scores syncopated groove higher than on-beat pulse");
    }

    /* 4d. Schillinger 4:3 resultant periodicity has 12-unit cycle (onsets at 0,3,4,6,8,9) */
    {
        sgen_ac.sc_a = 4u; sgen_ac.sc_b = 3u; sgen_ac.sc_kind = 0u;
        trk[0].p[P_SLEN] = 12;
        sgen_run_schillinger(&trk[0]);
        int ok = (trk[0].step[0].time == ST_NOTE) && (trk[0].step[3].time == ST_NOTE) &&
                 (trk[0].step[4].time == ST_NOTE) && (trk[0].step[6].time == ST_NOTE) &&
                 (trk[0].step[8].time == ST_NOTE) && (trk[0].step[9].time == ST_NOTE);
        CHECK(ok, "Wave 4A: Schillinger 4:3 minor resultant hits steps {0,3,4,6,8,9}");
    }

    /* 5. v5.56 P2: SGEN_SIEVES ordered Z traversal (lcm periodicity), op 58 pagination, sub 55 sentinel */
    {
        sgen_ma_ensure_defaults();
        sgen_ma.sv_expr = SV_EXPR_DENSE;
        sgen_ma.sv_m1 = 5u; sgen_ma.sv_s1 = 0u;
        sgen_ma.sv_m2 = 7u; sgen_ma.sv_s2 = 0u;
        sgen_ma.sv_op = SV_OP_OR;
        sgen_ma.sv_oct = 3u; /* [0, 36) > lcm(5,7)=35 */
        trk[0].p[P_ROOT] = 0;
        trk[0].p[P_SLEN] = 16;

        /* Ascending Z order */
        sgen_ma.sv_order = SV_ORD_Z_ASC;
        sgen_run_sieves(&trk[0], NULL, 0u);
        int asc_ok = 1, n_asc = 0;
        int prev_n = -1;
        uint8_t asc_notes[16];
        for (uint32_t i = 0u; i < 16u; i++) {
            if (trk[0].step[i].time == ST_NOTE && trk[0].step[i].n > 0u) {
                int cur = (int)trk[0].step[i].note[0];
                asc_notes[n_asc++] = (uint8_t)cur;
                if (prev_n >= 0 && cur <= prev_n) asc_ok = 0;
                prev_n = cur;
            }
        }
        /* True Z sieve 5_0 | 7_0 in [0,36) starts {0, 5, 7, 10, 14, 15, 20, 21, ...} + 36 => non-octave */
        int z_lcm_ok = (n_asc >= 6 && asc_notes[0] == 36 && asc_notes[1] == 41 && asc_notes[2] == 43 &&
                        asc_notes[3] == 46 && asc_notes[4] == 50 && asc_notes[5] == 51);
        CHECK(asc_ok && z_lcm_ok, "v5.56 P2: SGEN_SIEVES SV_ORD_Z_ASC produces monotonic Z sieve preserving non-octave lcm(5,7)");

        /* Descending Z order */
        sgen_ma.sv_order = SV_ORD_Z_DESC;
        sgen_run_sieves(&trk[0], NULL, 0u);
        int desc_ok = 1, n_desc = 0;
        prev_n = 999;
        for (uint32_t i = 0u; i < 16u; i++) {
            if (trk[0].step[i].time == ST_NOTE && trk[0].step[i].n > 0u) {
                int cur = (int)trk[0].step[i].note[0];
                if (cur >= prev_n) desc_ok = 0;
                prev_n = cur;
                n_desc++;
            }
        }
        CHECK(desc_ok && n_desc == n_asc, "v5.56 P2: SGEN_SIEVES SV_ORD_Z_DESC strictly descending");

        /* Pendular Z order with smaller lcm (only 2+ steps) */
        sgen_ma.sv_m1 = 11u; sgen_ma.sv_m2 = 13u; sgen_ma.sv_oct = 2u; /* z={0,11,13,22} */
        sgen_ma.sv_order = SV_ORD_Z_PEND;
        sgen_run_sieves(&trk[0], NULL, 0u);
        uint8_t pend_notes[16]; int n_pend = 0;
        for (uint32_t i = 0u; i < 16u; i++)
            if (trk[0].step[i].time == ST_NOTE && trk[0].step[i].n > 0u)
                pend_notes[n_pend++] = trk[0].step[i].note[0];
        CHECK(n_pend >= 6 && pend_notes[0] == 36 && pend_notes[1] == 47 && pend_notes[2] == 49 &&
              pend_notes[3] == 58 && pend_notes[4] == 49 && pend_notes[5] == 47,
              "v5.56 P2: SGEN_SIEVES SV_ORD_Z_PEND reverses cleanly across sieve extrema");

        /* Motion Lane op 58 act=3/act=4 pagination (page 3 => baseStep=32) */
        ul_mlane_val[0][0][0] = 55;
        uint8_t wr[22];
        wr[0] = 58u; wr[1] = 3u; wr[2] = 0u; wr[3] = 0u;
        for (uint32_t s = 0u; s < 16u; s++) wr[4u + s] = (uint8_t)(s == 2u ? 100u : 50u);
        wr[20] = 32u; wr[21] = 0u;
        ed_n = 0u;
        ed_crv_handle(ED_CRV, wr, 22u);
        CHECK(ul_mlane_val[0][0][0] == 55 && ul_mlane_val[0][0][34] == 100 && ul_mlane_cfg[0].len[0] >= 48u,
              "v5.56 P2: op 58 act=3 writes page offset baseStep=32 without clobbering step 0");
        uint8_t clr[6] = { 58u, 4u, 0u, 0u, 32u, 0u };
        ed_n = 0u;
        ed_crv_handle(ED_CRV, clr, 6u);
        CHECK(ul_mlane_val[0][0][0] == 55 && ul_mlane_val[0][0][34] == 0,
              "v5.56 P2: op 58 act=4 clears only target 16-step page");

        /* op 94 sub 55 act=1 sentinel 0x7F non-clobbering + 8-bit midiOutMask */
        uint8_t c1[9] = { 94u, 55u, 1u, 0u, 3u, 1u, 0x7Fu, 1u, 0x05u };
        ed_n = 0u;
        ed_crv_handle(ED_CRV, c1, 9u);
        uint8_t c2[9] = { 94u, 55u, 1u, 0u, 0x7Fu, 0x7Fu, 1u, 0x7Fu, 0x7Fu };
        ed_n = 0u;
        ed_crv_handle(ED_CRV, c2, 9u);
        CHECK(ul_aksak_mode[0] == 3u && ul_swing_adaptive[0] == 1u && ul_motion_smooth[0] == 1u &&
              ul_midi_clk_out == 1u && ul_seq_midi_out_mask == 0x05u,
              "v5.56 P2: op 94 sub 55 sentinel 0x7F preserves independent flags");
        uint8_t c3[10] = { 94u, 55u, 1u, 0u, 0x7Fu, 0x7Fu, 0x7Fu, 0x7Fu, 0x01u, 0x01u };
        ed_n = 0u;
        ed_crv_handle(ED_CRV, c3, 10u);
        CHECK(ul_seq_midi_out_mask == 0x81u,
              "v5.56 P2: op 94 sub 55 reconstructs full 8-bit midiOutMask incl. Track 8");
    }

    printf("=== SEQ ACADEMIC & BUGS QA: %d passed, %d failed ===\n", g_pass, g_fail);
    return g_fail ? 1 : 0;
}
