/* SPDX-License-Identifier: GPL-3.0-only */
/* Extracted from fx.c (Ola R6): global chorus/delay/reverb bus router & insert helper. */
#ifndef FL_FX_BUSES_C
#define FL_FX_BUSES_C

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


#endif /* FL_FX_BUSES_C */
