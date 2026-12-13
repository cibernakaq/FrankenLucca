/* SPDX-License-Identifier: GPL-3.0-only
 * Lote 0 Hotfixes Verification:
 *   T0-A: REV-5 -> P5 rename across ENGINES[ENGI_P5], N_ENGNAME[ENGI_P5], aliases, and ul_help
 *   T0-B: ul_list_cat decoupling from favorites.factory[15][11], browser filter reset on
 *         set_engine_of / op 112 sub 1 & 2, and ED_CRV op 112 sub 7 strictly-in-engine preset wrap
 *   T0-C: Persistent mw_default_mode (MENU > MIDI > MW DEFAULT: VIBRATO/TREMOLO/CUTOFF/OFF),
 *         smart defaults (TONEWHEEL P_E7, FRODHES P_E5, ~5.5Hz sine vibrato), tremolo, cutoff,
 *         zero double-modulation with MS_MODW / SM_SRC_MODW, and clean CC1=0 / CC121 restore.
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
static int ul_up_pat_read(uint32_t rank, uint32_t step, uint8_t *note, uint8_t *flags, char *name12)
{
    (void)rank; (void)step; (void)note; (void)flags; (void)name12;
    return 0;
}

#define FELUCCA_OTA 1
#define FELUCCA_FLASH 0
#define FELUCCA_ID "FM-1_900"
#define FL_IN(o, n, lo, hi) ((o) >= (lo) && (o) <= (hi) && (n) <= (hi) - (o))
#ifndef FELUCCA_VERSION
#define FELUCCA_VERSION "v3.00-TEST"
#endif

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

/* Minimal Mutable Instruments DSP stubs */
void mi_cld_init(void) {}
void mi_cld_clear(void) {}
void mi_cld_process(int32_t m, const int32_t *i, int32_t *wl, int32_t *wr, uint32_t n, float a, float b, float c, float d, float e, float f, float g, int32_t h)
{ (void)m; (void)i; (void)wl; (void)wr; (void)n; (void)a; (void)b; (void)c; (void)d; (void)e; (void)f; (void)g; (void)h; }
void mi_bds_init(void) {}
void mi_bds_clear(void) {}
void mi_bds_process(int32_t m, const int32_t *i, int32_t *wl, int32_t *wr, uint32_t n, float a, float b, float c, float d, float e, float f, float g, float h, int32_t k)
{ (void)m; (void)i; (void)wl; (void)wr; (void)n; (void)a; (void)b; (void)c; (void)d; (void)e; (void)f; (void)g; (void)h; (void)k; }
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

/* HAL & Display Stubs */
#define FM1_NCOL 11u
static const int8_t FM1_KEYMAP[6][FM1_NCOL];
static uint8_t fm1_led[FM1_NCOL], fm1_led_dim[FM1_NCOL], fm1_led_breath[FM1_NCOL], fm1_led_mid[FM1_NCOL];
static void fm1_led_dim_level(uint32_t lo) { (void)lo; }
static int fm1_led_anim_on(void) { return 0; }
static void fm1_led_idle_start(uint32_t glow) { (void)glow; }
static int fm1_led_idle_on(void) { return 0; }
static void fm1_led_anim_stop(void) {}
#define FM1_TICKS_PER_US 1u
static uint32_t host_ticks, host_pressed, host_notes;
static int32_t host_enc[7];
static int32_t host_adc_master = 512;
static int fm1_adc_read(int ch) { (void)ch; return host_adc_master; }
#define FM1_ADC_MASTER 0
static uint32_t fm1_ticks(void) { return host_ticks; }
static uint32_t fm1_input_edges(int x) { uint32_t p = host_pressed; (void)x; host_pressed = 0; return p; }
static uint32_t fm1_input_note_edges(void) { uint32_t n = host_notes; host_notes = 0; return n; }
static int32_t fm1_enc_take(uint32_t e) { (void)e; return 0; }
static void fm1_wdt_feed(void) { fm1_ms++; }
static void fm1_irq_off(void) {}
static void fm1_irq_on(void) {}
static void fm1_enter_update(const uint8_t *parm) { (void)parm; }

static void lcd_fill(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint16_t c)
{ (void)x; (void)y; (void)w; (void)h; (void)c; }
static void lcd_sync(void) {}
static void lcd_power(uint32_t s) { (void)s; }
static void lcd_wake_now(void) {}
static void lcd_blit(uint32_t x, uint32_t y, uint32_t w, uint32_t h, const uint16_t *p)
{ (void)x; (void)y; (void)w; (void)h; (void)p; }
static struct { uint32_t stage; } felucca_dbg;

static uint32_t host_slots[3u * 0x14000u / 4u];
#define SMP_USER_XIP(k) ((const uint8_t *)host_slots + (k) * SMP_USER_SIZE)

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
#include "../firmware/src/storage.c"
#define up_pat_count up_pat_count_upreset
#define ul_up_pat_read ul_up_pat_read_upreset
#include "../firmware/src/upreset.c"
#undef up_pat_count
#undef ul_up_pat_read
#define ST_PAYLOAD_MAX 3840u
#include "../firmware/src/project.c"
#include "../firmware/src/unleashed/fs1_ul.c"

static uint8_t host_wire[512];
static uint32_t host_wire_n = 0u;
static void host_drain(void)
{
    while (so_r != so_w) {
        uint32_t p = sx_out_q[so_r++ % SXQ], cin = p & 15u, i;
        uint32_t n = cin == 4u || cin == 7u ? 3u : cin == 6u ? 2u : 1u;
        for (i = 0; i < n && host_wire_n < sizeof host_wire; i++)
            host_wire[host_wire_n++] = (uint8_t)(p >> (8u * (i + 1u)));
    }
}
#include "../firmware/bsp/chip/ota.c"
#include "../firmware/src/ota_hw.c"
#include "../firmware/src/editor.c"
#include "../firmware/src/master.c"

static int g_pass = 0, g_fail = 0;
static void check(const char *name, int ok)
{
    if (ok) {
        g_pass++;
        printf("  [PASS] %s\n", name);
    } else {
        g_fail++;
        printf("  [FAIL] %s\n", name);
    }
}

static void reset_env(void)
{
    uint32_t i;
    memset(&song, 0, sizeof song);
    memset(trk, 0, sizeof trk);
    memset(&ui, 0, sizeof ui);
    memset(&undo, 0, sizeof undo);
    memset(&favorites, 0, sizeof favorites);
    memset(up_bank, 0, sizeof up_bank);
    memset(&fx, 0, sizeof fx);
    memset(dly_buf, 0, sizeof dly_buf);
    memset(cho_buf, 0, sizeof cho_buf);
    memset(rev_comb, 0, sizeof rev_comb);
    memset(rev_ap, 0, sizeof rev_ap);
    memset(eng_mem, 0, sizeof eng_mem);
    memset(eng_mem_owner, 0, sizeof eng_mem_owner);
    memset(ins, 0, sizeof ins);
    memset(ins_ul, 0, sizeof ins_ul);
    memset(&ul_ext, 0, sizeof ul_ext);
    memset(ul_smat, 0, sizeof ul_smat);
    memset(ul_smat_has, 0, sizeof ul_smat_has);
    memset(ul_smat_out, 0, sizeof ul_smat_out);
    memset(ul_smat_eff_amt, 0, sizeof ul_smat_eff_amt);
    memset(ul_pf_init, 0, sizeof ul_pf_init);
    memset(ul_trk_slew, 0, sizeof ul_trk_slew);
    memset(ul_voice_slew, 0, sizeof ul_voice_slew);
    memset(v_dc, 0, sizeof v_dc);
    memset(v_dce, 0, sizeof v_dce);
    memset(track_dist_adaa, 0, sizeof track_dist_adaa);
    lc_l1 = lc_l2 = lc_r1 = lc_r2 = dc_l = dc_r = dce_l = dce_r = 0;
    memset(lce, 0, sizeof lce);
    sb_lp1 = sb_lp2 = sb_lp3 = sb_lp4 = sb_env = sb_h1 = sb_h2 = sb_hl = 0;
    ul_lim_env = UL_LIM_T;
    ul_lim_hold = 0u;
    lim_env = LIM_T;
    ul_master_f32_reset_state();
    memset(steal_on, 0, sizeof steal_on);
    memset(steal_sd_on, 0, sizeof steal_sd_on);
    memset(steal_dpan_on, 0, sizeof steal_dpan_on);
    memset(steal_pos, 0, sizeof steal_pos);
    memset(steal_len, 0, sizeof steal_len);
    memset(wheel_b3_init, 0, sizeof wheel_b3_init);
    memset(wheel_b3_rwet, 0, sizeof wheel_b3_rwet);
    memset(wheel_b3_sd, 0, sizeof wheel_b3_sd);
    memset(frodhes_sd, 0, sizeof frodhes_sd);
    memset(mw_lfo_ph, 0, sizeof mw_lfo_ph);
    rng_state = 0x12345678u;
    mod_seed = 0x2545F491u;
    panic_req = 0u;
    MOD_W_CLEAR();
    ul_list_cat = 0u;
    mw_default_mode = 0u;
    br_sort_az = 0u;
    memset(br_find, 0, sizeof br_find);
    br_sig = 0u;
    memset(&ul_ws_telem, 0, sizeof ul_ws_telem);
    memset(&fs1, 0, sizeof fs1);
    for (i = 0; i < G_COUNT; i++)
        song.g[i] = GP[i].def;
    song.g[G_BPM] = 120;
    song.master_q12 = MASTER_FULL;
    ul_mc.g13 = 8192;
    ul_duck_gain = 32768;
    for (i = 0; i < NTRK; i++) {
        track_defaults(&trk[i]);
        set_engine_of(&trk[i], 0u);
        trk[i].engine = trk[i].eng_req;
        eng_mem_claim(&trk[i]);
    }
    panic_req = 0u;
    song.sel = 0u;
    memset(&ux, 0, sizeof ux);
    palette_apply();
}

static void send_crv(uint8_t op, const uint8_t *args, uint32_t n)
{
    uint8_t msg[32];
    uint32_t i;
    msg[0] = op;
    for (i = 0; i < n && i + 1u < sizeof msg; i++)
        msg[i + 1u] = args[i];
    ed_begin(ED_CRV);
    ed_crv_handle(ED_CRV, msg, n + 1u);
    ed_send();
    host_wire_n = 0u;
    host_drain();
}

static void render_audio(track_t *t, uint32_t blocks, uint8_t note, int32_t *out_pcm)
{
    uint32_t b, i;
    int32_t buf[2 * CTL];
    panic_req = 0u;
    t->engine = t->eng_req;
    eng_mem_claim(t);
    memset(t->v, 0, sizeof t->v);
    t->nheld = 0;
    memset(buf, 0, sizeof buf);
    mix_block(buf, CTL); /* settle one control block before note_on */
    trk_note_on(t, note, 100u);
    for (b = 0; b < blocks; b++) {
        memset(buf, 0, sizeof buf);
        mix_block(buf, CTL);
        if (out_pcm) {
            for (i = 0; i < 2u * CTL; i++)
                out_pcm[b * 2u * CTL + i] = buf[i];
        }
    }
    trk_note_off(t, note);
    for (b = 0; b < 8u; b++) {
        memset(buf, 0, sizeof buf);
        mix_block(buf, CTL);
    }
}

static double pcm_diff_rms(const int32_t *a, const int32_t *b, uint32_t n)
{
    double ss = 0.0;
    uint32_t i;
    for (i = 0; i < n; i++) {
        double d = (double)a[i] - (double)b[i];
        ss += d * d;
    }
    return sqrt(ss / (double)n);
}

static double pcm_rms(const int32_t *a, uint32_t n)
{
    double ss = 0.0;
    uint32_t i;
    for (i = 0; i < n; i++) {
        double d = (double)a[i];
        ss += d * d;
    }
    return sqrt(ss / (double)n);
}

static void test_t0_a(void)
{
    printf("[T0-A] REV-5 -> P5 rename...\n");
    check("ENGI_P5 == 32 and ENGINES[32]->name == \"P5\"",
          ENGI_P5 == 32u && str_eq(ENGINES[ENGI_P5]->name, "P5") && str_eq(N_ENGNAME[ENGI_P5], "P5"));
    check("ul_engine_resolve_alias(ENGI_PROPHET) == ENGI_P5",
          ul_engine_resolve_alias(ENGI_PROPHET) == ENGI_P5);
    const ul_help_eng_t *h = &UL_HELP_ENG[ENGI_P5];
    int no_rev5 = (strstr(h->method, "REV-5") == NULL && strstr(h->character, "REV-5") == NULL);
    check("UL_HELP_ENG[ENGI_P5] does not contain \"REV-5\"", no_rev5);
}

static void test_t0_b(void)
{
    uint32_t r;
    printf("[T0-B] Browser filter decoupling, reset on engine change, & op 112 sub 7...\n");
    reset_env();

    /* 1. ul_list_cat never aliases favorites.factory[15][11] */
    favorites.factory[15][11] = 7u;
    list_set(1u + 3u); /* CAT2_PAD */
    check("list_set sets ul_list_cat without mutating favorites.factory[15][11]",
          ul_list_cat != 0u && list_mode() == 4u && favorites.factory[15][11] == 7u);
    {
        persist_t per;
        memset(&per, 0, sizeof per);
        settings_export(&per);
        ul_list_cat = 0u;
        favorites.factory[15][11] = 5u;
        per.favorites.factory[15][11] = 5u;
        check("settings_import restores ul_list_cat cleanly independent of factory[15][11]",
              settings_import(&per, (int)sizeof per) == 1 && list_mode() == 4u && favorites.factory[15][11] == 5u);
    }
    list_set(0u);
    favorites.factory[15][11] = 0u;

    /* 2. op 112 sub 1 & sub 2 reset stale filters and PRESETS knob starts cleanly in newly selected engine */
    {
        int sub2_all_ok = 1, sub1_all_ok = 1, knob_all_ok = 1;
        uint8_t args[2];
        for (r = 0u; r < NENG_SHOWN; r++) {
            uint32_t target = eng_vis(r);
            /* Poison all filters */
            favorites.filter = 1u;
            ul_list_cat = CAT2_BASS;
            br_sort_az = 1u;
            br_find[0] = 2u;
            br_sig = 0x12345678u;
            ul_ws_telem.dirty = 0u;

            args[0] = 2u;
            args[1] = (uint8_t)target;
            send_crv(112u, args, 2u);

            if (TSEL->eng_req != target || favorites.filter != 0u || ul_list_cat != 0u ||
                br_sort_az != 0u || br_has_find() || br_sig != 0u || ul_ws_telem.dirty != 1u) {
                sub2_all_ok = 0;
            }
            /* Turning PRESETS knob (+1) on multi-preset engine must stay in target (or advance cleanly, never jump back to SURGE unless wrapping last engine) */
            if (preset_shown(target) >= 2u && !trk_init_flag[song.sel % NTRK]) {
                uint32_t before_p = TSEL->preset;
                preset_step(1);
                if (TSEL->eng_req != target || TSEL->preset == before_p)
                    knob_all_ok = 0;
            }
        }
        check("ED_CRV op 112 sub 2 clears FAV/CAT/AZ/FIND, sets dirty, across all 55 engines", sub2_all_ok);
        check("PRESETS knob (+1) after op 112 sub 2 stays cleanly at newly selected engine", knob_all_ok);

        /* Step through every engine via op 112 sub 1 */
        args[0] = 2u; args[1] = eng_vis(0u);
        send_crv(112u, args, 2u);
        for (r = 0u; r < NENG_SHOWN; r++) {
            favorites.filter = 1u;
            ul_list_cat = CAT2_LEAD;
            br_sort_az = 1u;
            br_find[0] = 3u;
            ul_ws_telem.dirty = 0u;
            args[0] = 1u; args[1] = 65u; /* +1 */
            send_crv(112u, args, 2u);
            uint32_t exp_e = eng_vis((r + 1u) % NENG_SHOWN);
            if (TSEL->eng_req != exp_e || favorites.filter != 0u || ul_list_cat != 0u ||
                br_sort_az != 0u || br_has_find() || ul_ws_telem.dirty != 1u) {
                sub1_all_ok = 0;
            }
        }
        check("ED_CRV op 112 sub 1 steps all 55 ENGINE_ORDER entries and clears filters", sub1_all_ok);
    }

    /* 3. ED_CRV op 112 sub 7 strictly cycles presets within current engine + user slots across wraps */
    {
        int sub7_all_ok = 1;
        uint8_t args[2];
        for (r = 0u; r < NENG_SHOWN; r++) {
            uint32_t target = eng_vis(r);
            uint32_t total = 0u, steps, s;
            uint32_t seen_change = 0u;

            args[0] = 2u; args[1] = (uint8_t)target;
            send_crv(112u, args, 2u);

            /* Even if filters are set right before pressing PRST +/- */
            favorites.filter = 1u;
            ul_list_cat = CAT2_FX;
            br_sort_az = 1u;

            eng_list_pos(&total);
            steps = total + 3u;
            for (s = 0u; s < steps; s++) {
                uint32_t prev_p = TSEL->preset;
                uint8_t prev_i = trk_init_flag[song.sel % NTRK];
                ul_ws_telem.dirty = 0u;
                args[0] = 7u; args[1] = (s & 1u) ? 65u : 1u; /* +1 using both 1 and 65 encodings */
                send_crv(112u, args, 2u);
                if (TSEL->eng_req != target || ul_ws_telem.dirty != 1u) {
                    printf("    [DIAG sub7] r=%u target=%u step=%u got_eng=%u dirty=%u\n",
                           r, target, s, TSEL->eng_req, ul_ws_telem.dirty);
                    sub7_all_ok = 0;
                }
                if (total >= 2u && (TSEL->preset != prev_p || trk_init_flag[song.sel % NTRK] != prev_i))
                    seen_change = 1u;
            }
            for (s = 0u; s < steps; s++) {
                ul_ws_telem.dirty = 0u;
                args[0] = 7u; args[1] = (s & 1u) ? 63u : 0u; /* -1 using both 0 and 63 encodings */
                send_crv(112u, args, 2u);
                if (TSEL->eng_req != target || ul_ws_telem.dirty != 1u) {
                    printf("    [DIAG sub7 back] r=%u target=%u step=%u got_eng=%u dirty=%u\n",
                           r, target, s, TSEL->eng_req, ul_ws_telem.dirty);
                    sub7_all_ok = 0;
                }
            }
            if (total >= 2u && !seen_change) {
                printf("    [DIAG sub7 no_change] r=%u target=%u total=%u preset=%u\n",
                       r, target, total, TSEL->preset);
                sub7_all_ok = 0;
            }
        }
        check("ED_CRV op 112 sub 7 (+1/-1) stays strictly in active engine across all 55 engines & wraps", sub7_all_ok);

        /* Also verify user presets belonging to current engine are included and never leak to another engine */
        set_engine_of(TSEL, ENGI_P5);
        up_store(0u, "MY P5 USR");
        {
            uint32_t total = 0u, s;
            int saw_user = 0, stayed_p5 = 1;
            eng_list_pos(&total);
            for (s = 0u; s < total + 2u; s++) {
                args[0] = 7u; args[1] = 65u;
                send_crv(112u, args, 2u);
                if (TSEL->eng_req != ENGI_P5) stayed_p5 = 0;
                if (TSEL->user == 1u) saw_user = 1;
            }
            check("op 112 sub 7 visits current engine's user presets and stays on ENGI_P5", stayed_p5 && saw_user);
        }
    }
}

static void test_t0_c(void)
{
    enum { NBLK = 24u, NSMP = NBLK * 2u * CTL };
    static int32_t pcm0[NSMP], pcm1[NSMP], pcm2[NSMP];
    printf("[T0-C] Default Mod Wheel CC 1 modes, persistence, & anti-double-modulation...\n");
    reset_env();

    /* 1. Persistence & Menu check */
    {
        persist_t per;
        memset(&per, 0, sizeof per);
        per.magic = PERSIST_MAGIC;
        per.favorites.factory[ENGI_DIGITAL][28] = 0x05u; /* QR slots 0 & 2 valid, old bits 4..7 = 0 */
        check("Old settings struct boots mw_default_mode == 0 (VIBRATO)",
              settings_import(&per, (int)sizeof per) == 1 && mw_default_mode == 0u &&
              menu_get(MI_MWDEF) == 0u && str_eq(menu_vname(MI_MWDEF, 0u), "VIBRATO"));

        check("MI_MWDEF is in MTAB_MIDI with 4 choices (VIBRATO/TREMOLO/CUTOFF/OFF)",
              MI_TAB[MI_MWDEF] == MTAB_MIDI && menu_n(MI_MWDEF) == 4u &&
              str_eq(menu_vname(MI_MWDEF, 1u), "TREMOLO") &&
              str_eq(menu_vname(MI_MWDEF, 2u), "CUTOFF") &&
              str_eq(menu_vname(MI_MWDEF, 3u), "OFF"));

        menu_put(MI_MWDEF, 2u);
        settings_export(&per);
        mw_default_mode = 0u;
        check("settings_export/import round-trips mw_default_mode while preserving QR bits 0..3",
              settings_import(&per, (int)sizeof per) == 1 && mw_default_mode == 2u &&
              (favorites.factory[ENGI_DIGITAL][28] & 0x0Fu) == 0x05u);
        menu_put(MI_MWDEF, 0u);
    }

    /* 2. Mode 0 (VIBRATO) on ANALOG: CC1=127 produces pitch vibrato delta vs CC1=0; CC121 restores cleanly */
    reset_env();
    set_engine_of(&trk[0], 0u); /* ANALOG */
    apply_preset_to(&trk[0], 0u);
    trk[0].p[P_LEVEL] = 100;
    trk[0].p[P_DIST] = 0; trk[0].p[P_CHOR] = 0; trk[0].p[P_DLY] = 0; trk[0].p[P_REV] = 0;
    trk[0].mw = 0u;
    render_audio(&trk[0], NBLK, 60u, pcm0);

    reset_env();
    set_engine_of(&trk[0], 0u);
    apply_preset_to(&trk[0], 0u);
    trk[0].p[P_LEVEL] = 100;
    trk[0].p[P_DIST] = 0; trk[0].p[P_CHOR] = 0; trk[0].p[P_DLY] = 0; trk[0].p[P_REV] = 0;
    mod_midi(&trk[0], 0xB0u, 1u, 127u);
    render_audio(&trk[0], NBLK, 60u, pcm1);
    double diff_vib = pcm_diff_rms(pcm0, pcm1, NSMP);

    reset_env();
    set_engine_of(&trk[0], 0u);
    apply_preset_to(&trk[0], 0u);
    trk[0].p[P_LEVEL] = 100;
    trk[0].p[P_DIST] = 0; trk[0].p[P_CHOR] = 0; trk[0].p[P_DLY] = 0; trk[0].p[P_REV] = 0;
    mod_midi(&trk[0], 0xB0u, 1u, 127u);
    mod_midi(&trk[0], 0xB0u, 121u, 0u);
    render_audio(&trk[0], NBLK, 60u, pcm2);
    double diff_rst = pcm_diff_rms(pcm0, pcm2, NSMP);
    check("Mode 0 (VIBRATO) CC1=127 produces expressive pitch vibrato delta on ANALOG",
          diff_vib > 100.0 && pcm_rms(pcm1, NSMP) > 500.0);
    if (!(diff_vib > 100.0 && pcm_rms(pcm1, NSMP) > 500.0))
        printf("    [DIAG vib] diff_vib=%g rms0=%g rms1=%g\n", diff_vib, pcm_rms(pcm0, NSMP), pcm_rms(pcm1, NSMP));
    check("CC121 restores t->mw==0 and clean audio",
          trk[0].mw == 0u && diff_rst < 1e-3 && MOD(&trk[0]).on == 0u);
    if (!(trk[0].mw == 0u && diff_rst < 1e-3 && MOD(&trk[0]).on == 0u))
        printf("    [DIAG rst] mw=%u diff_rst=%g on=%u\n", trk[0].mw, diff_rst, MOD(&trk[0]).on);

    /* 3. Mode 0 (VIBRATO) on ENGI_WHEEL: pushes P_E7 (ROTR) without mutating preset */
    reset_env();
    set_engine_of(&trk[0], ENGI_WHEEL);
    trk[0].p[P_LEVEL] = 100;
    trk[0].p[P_E7] = 0; /* STOP */
    trk[0].mw = 0u;
    render_audio(&trk[0], NBLK, 60u, pcm0);
    mod_midi(&trk[0], 0xB0u, 1u, 127u);
    int mod_ran = mod_begin(&trk[0]);
    int16_t e7_during = trk[0].p[P_E7];
    mod_end(&trk[0]);
    int16_t e7_after = trk[0].p[P_E7];
    render_audio(&trk[0], NBLK, 60u, pcm1);
    double diff_wheel = pcm_diff_rms(pcm0, pcm1, NSMP);
    check("Mode 0 on TONEWHEEL boosts P_E7 to FAST during mod_begin, restores to 0 on mod_end, & modulates audio",
          mod_ran == 1 && e7_during == 2 && e7_after == 0 && diff_wheel > 50.0);

    /* 4. Mode 0 (VIBRATO) on ENGI_FRODHES: boosts P_E5 (TRM DP) without mutating preset */
    reset_env();
    set_engine_of(&trk[0], ENGI_FRODHES);
    trk[0].p[P_LEVEL] = 100;
    trk[0].p[P_E4] = 64;
    trk[0].p[P_E5] = 0;
    trk[0].mw = 0u;
    render_audio(&trk[0], NBLK, 60u, pcm0);
    mod_midi(&trk[0], 0xB0u, 1u, 127u);
    mod_ran = mod_begin(&trk[0]);
    int16_t e5_during = trk[0].p[P_E5];
    mod_end(&trk[0]);
    int16_t e5_after = trk[0].p[P_E5];
    render_audio(&trk[0], NBLK, 60u, pcm1);
    double diff_frodhes = pcm_diff_rms(pcm0, pcm1, NSMP);
    check("Mode 0 on FRODHES boosts P_E5 tremolo depth during mod_begin, restores to 0 on mod_end, & modulates audio",
          mod_ran == 1 && e5_during == 127 && e5_after == 0 && diff_frodhes > 50.0);

    /* 5. Mode 1 (TREMOLO) & Mode 2 (CUTOFF) & Mode 3 (OFF) */
    reset_env();
    set_engine_of(&trk[0], 0u);
    apply_preset_to(&trk[0], 0u);
    trk[0].p[P_LEVEL] = 100;
    trk[0].p[P_E4] = 28; /* dark filter cutoff so CUTOFF open is clearly audible */
    trk[0].p[P_DIST] = 0; trk[0].p[P_CHOR] = 0; trk[0].p[P_DLY] = 0; trk[0].p[P_REV] = 0;
    trk[0].mw = 0u;
    render_audio(&trk[0], NBLK, 48u, pcm0);

    reset_env();
    set_engine_of(&trk[0], 0u);
    apply_preset_to(&trk[0], 0u);
    trk[0].p[P_LEVEL] = 100;
    trk[0].p[P_E4] = 28;
    trk[0].p[P_DIST] = 0; trk[0].p[P_CHOR] = 0; trk[0].p[P_DLY] = 0; trk[0].p[P_REV] = 0;
    mw_default_mode = 1u; /* TREMOLO */
    trk[0].mw = 127u;
    render_audio(&trk[0], NBLK, 48u, pcm1);
    check("Mode 1 (TREMOLO) CC1=127 modulates voice gain vs CC1=0",
          pcm_diff_rms(pcm0, pcm1, NSMP) > 100.0);

    reset_env();
    set_engine_of(&trk[0], 0u);
    apply_preset_to(&trk[0], 0u);
    trk[0].p[P_LEVEL] = 100;
    trk[0].p[P_E4] = 28;
    trk[0].p[P_DIST] = 0; trk[0].p[P_CHOR] = 0; trk[0].p[P_DLY] = 0; trk[0].p[P_REV] = 0;
    mw_default_mode = 2u; /* CUTOFF */
    trk[0].mw = 127u;
    render_audio(&trk[0], NBLK, 48u, pcm1);
    {
        double dc = pcm_diff_rms(pcm0, pcm1, NSMP), r0 = pcm_rms(pcm0, NSMP), r1 = pcm_rms(pcm1, NSMP);
        check("Mode 2 (CUTOFF) CC1=127 opens filter cutoff & increases brightness/RMS vs CC1=0",
              dc > 100.0 && r1 > r0);
        if (!(dc > 100.0 && r1 > r0))
            printf("    [DIAG cut] diff=%g r0=%g r1=%g\n", dc, r0, r1);
    }

    reset_env();
    set_engine_of(&trk[0], 0u);
    apply_preset_to(&trk[0], 0u);
    trk[0].p[P_LEVEL] = 100;
    trk[0].p[P_E4] = 28;
    trk[0].p[P_DIST] = 0; trk[0].p[P_CHOR] = 0; trk[0].p[P_DLY] = 0; trk[0].p[P_REV] = 0;
    mw_default_mode = 3u; /* OFF */
    trk[0].mw = 127u;
    render_audio(&trk[0], NBLK, 48u, pcm1);
    {
        double doff = pcm_diff_rms(pcm0, pcm1, NSMP);
        check("Mode 3 (OFF) CC1=127 is bit-identical to CC1=0", doff == 0.0);
        if (doff != 0.0) printf("    [DIAG off] diff=%g\n", doff);
    }

    /* 6. Zero double-modulation when MS_MODW (P_M1..P_M4) or SM_SRC_MODW (SMAT 40) is active */
    reset_env();
    set_engine_of(&trk[0], 0u);
    apply_preset_to(&trk[0], 0u);
    trk[0].p[P_LEVEL] = 100;
    trk[0].p[P_DIST] = 0; trk[0].p[P_CHOR] = 0; trk[0].p[P_DLY] = 0; trk[0].p[P_REV] = 0;
    trk[0].p[P_M1SRC] = MS_MODW;
    trk[0].p[P_M1DST] = MD_CUT;
    trk[0].p[P_M1AMT] = 32;
    trk[0].mw = 127u;
    mw_default_mode = 3u;
    render_audio(&trk[0], NBLK, 60u, pcm0);

    reset_env();
    set_engine_of(&trk[0], 0u);
    apply_preset_to(&trk[0], 0u);
    trk[0].p[P_LEVEL] = 100;
    trk[0].p[P_DIST] = 0; trk[0].p[P_CHOR] = 0; trk[0].p[P_DLY] = 0; trk[0].p[P_REV] = 0;
    trk[0].p[P_M1SRC] = MS_MODW;
    trk[0].p[P_M1DST] = MD_CUT;
    trk[0].p[P_M1AMT] = 32;
    trk[0].mw = 127u;
    mw_default_mode = 0u;
    render_audio(&trk[0], NBLK, 60u, pcm1);
    {
        double dm = pcm_diff_rms(pcm0, pcm1, NSMP);
        check("Explicit MS_MODW in P_M1..P_M4 suppresses default MW (bit-identical to mode=OFF)", dm == 0.0);
        if (dm != 0.0) printf("    [DIAG ms_modw] diff=%g\n", dm);
    }

    reset_env();
    set_engine_of(&trk[0], 0u);
    apply_preset_to(&trk[0], 0u);
    trk[0].p[P_LEVEL] = 100;
    trk[0].p[P_DIST] = 0; trk[0].p[P_CHOR] = 0; trk[0].p[P_DLY] = 0; trk[0].p[P_REV] = 0;
    ul_smat_fast_assign(0u, SM_SRC_MODW, SM_DST_CUT, 50);
    trk[0].mw = 127u;
    mw_default_mode = 3u;
    render_audio(&trk[0], NBLK, 60u, pcm0);

    reset_env();
    set_engine_of(&trk[0], 0u);
    apply_preset_to(&trk[0], 0u);
    trk[0].p[P_LEVEL] = 100;
    trk[0].p[P_DIST] = 0; trk[0].p[P_CHOR] = 0; trk[0].p[P_DLY] = 0; trk[0].p[P_REV] = 0;
    ul_smat_fast_assign(0u, SM_SRC_MODW, SM_DST_CUT, 50);
    trk[0].mw = 127u;
    mw_default_mode = 0u;
    render_audio(&trk[0], NBLK, 60u, pcm1);
    {
        double ds = pcm_diff_rms(pcm0, pcm1, NSMP);
        check("Active SM_SRC_MODW in SMAT 40 suppresses default MW (bit-identical to mode=OFF)", ds == 0.0);
        if (ds != 0.0) printf("    [DIAG sm_modw] diff=%g\n", ds);
    }
}

int main(void)
{
    printf("=== Lote 0 Core C Hotfixes Verification ===\n");
    test_t0_a();
    test_t0_b();
    test_t0_c();
    printf("SUMMARY: %d passed, %d failed\n", g_pass, g_fail);
    return g_fail ? 1 : 0;
}
