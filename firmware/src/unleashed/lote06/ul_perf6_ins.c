/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 * Lote 06 (v0.23) Studio & MiniFreak Multi-FX Algorithms (38..41):
 *   38 OTT   - 3-Band Upward/Downward Multiband Compressor
 *   39 DSTR  - Destroy (Asymmetric Fold + Downsample + Resonant Grit)
 *   40 PHAS8 - 8-Stage Analog Stereo Cascaded All-Pass Phaser
 *   41 MAXM  - Peak-Tracking Brickwall Maximizer & Ceiling */
#ifndef UNLEASHED_UL_PERF6_INS_C
#define UNLEASHED_UL_PERF6_INS_C

typedef struct {
    float lo1, lo2, hi1, hi2;
    float env[3];
    float ap_l[8], ap_r[8];
    float fb_l, fb_r;
    float d_lp1, d_lp2, d_hold;
    uint8_t d_cnt;
    float mx_env;
    uint32_t ph;
    float tape_m, tape_dc, tape_dc_x;
    float rot_lp, rot_rate;
    uint32_t rot_ph_h, rot_ph_d;
    float exc_lp1, exc_lp2, exc_hp_y, exc_hp_x;
    float sg_ring[128];
    uint8_t sg_wi;
} ul_ins6_st_t;

static ul_ins6_st_t ul_ins6_st[3u * NTRK] __attribute__((section(".pool")));

static void ul_perf6_ins_reset(uint32_t slot, uint32_t ti)
{
    uint32_t si = (slot % 3u) * NTRK + (ti % NTRK);
    memset(&ul_ins6_st[si], 0, sizeof(ul_ins6_st_t));
    ul_ins6_st[si].mx_env = 1.0f;
}

static void ul_perf6_ins_run(uint32_t si, void *u_void, int32_t *b, uint32_t n,
                             int32_t tw, uint32_t ty, int32_t a, int32_t pb, int32_t pc,
                             int32_t *w_inout, uint32_t ti)
{
    ul_ins6_st_t *st = &ul_ins6_st[si % (3u * NTRK)];
    int32_t w = *w_inout;
    uint32_t i;
    (void)u_void;

    if (ty == 38u) { /* OTT: 3-Band Upward/Downward Comp (A=DEPTH, B=AMT, C=GAIN) */
        const float kl = 0.035f, kh = 0.30f; /* ~250 Hz, ~2.5 kHz @ 44.1k */
        float depth = (float)clamp(a, 0, 127) / 127.0f;
        float amt   = (float)clamp(pb, 0, 127) / 127.0f;
        float mk    = 0.65f + (float)clamp(pc, 0, 127) / 64.0f;
        for (i = 0u; i < n; i++) {
            int32_t x = b[i];
            float xf = (float)x / 32768.0f;
            st->lo1 += (xf - st->lo1) * kl;
            st->lo2 += (st->lo1 - st->lo2) * kl;
            st->hi1 += (xf - st->hi1) * kh;
            st->hi2 += (st->hi1 - st->hi2) * kh;
            float bl = st->lo2;
            float bm = st->hi2 - st->lo2;
            float bh = xf - st->hi2;
            float bd[3] = {bl, bm, bh};
            float sum = 0.0f;
            uint32_t k;
            for (k = 0u; k < 3u; k++) {
                float av = bd[k] < 0.0f ? -bd[k] : bd[k];
                float c = av > st->env[k] ? 0.06f : 0.003f;
                st->env[k] += (av - st->env[k]) * c;
                float e = st->env[k] + 0.0005f;
                /* Upward boost below 0.22 + downward squash above 0.22 */
                float tgt = 0.22f;
                float g = (e < tgt)
                    ? (1.0f + depth * 2.4f * (tgt - e) / tgt)
                    : (tgt / (tgt + (e - tgt) * (1.0f + depth * 2.5f)) * 1.45f);
                g = 1.0f + (g - 1.0f) * amt;
                if (g > 4.0f) g = 4.0f;
                sum += bd[k] * g;
            }
            float y = tanhf(sum * mk * 0.85f) * 32767.0f;
            w += clamp(tw - w, -SL_SLOPE, SL_SLOPE);
            b[i] = ul_ins_mix(x, clamp((int32_t)y, -32767, 32767), w);
        }
    } else if (ty == 39u) { /* DSTR: Destroy (A=FOLD, B=TONE, C=GRIT) */
        uint32_t hold = 1u + ((uint32_t)clamp(pc, 0, 127) >> 4);
        float drv = 1.0f + ((float)clamp(a, 0, 127) / 127.0f) * 9.0f;
        float grit = (float)clamp(pc, 0, 127) / 127.0f;
        float bias = grit * 0.28f;
        float dc0 = sinf(bias * 1.5708f);
        float lpk = 0.04f + ((float)clamp(pb, 0, 127) / 127.0f) * 0.90f;
        dc0 += grit * (tanhf(bias * 2.2f) - dc0) * 0.5f;
        for (i = 0u; i < n; i++) {
            int32_t x = b[i];
            if (!st->d_cnt) {
                float s = ((float)x / 32768.0f) * drv + bias;
                /* Smooth fold + asymmetric crush (quiescent bias subtracted) */
                float fld = sinf(s * 1.5708f);
                st->d_hold = (fld + grit * (tanhf(s * 2.2f) - fld) * 0.5f) - dc0;
                st->d_cnt = (uint8_t)hold;
            }
            st->d_cnt--;
            st->d_lp1 += (st->d_hold - st->d_lp1) * lpk;
            st->d_lp2 += (st->d_lp1 - st->d_lp2) * lpk;
            if (st->d_lp1 > -1e-20f && st->d_lp1 < 1e-20f) st->d_lp1 = 0.0f;
            if (st->d_lp2 > -1e-20f && st->d_lp2 < 1e-20f) st->d_lp2 = 0.0f;
            w += clamp(tw - w, -SL_SLOPE, SL_SLOPE);
            b[i] = ul_ins_mix(x, clamp((int32_t)(st->d_lp2 * 28000.0f), -32767, 32767), w);
        }
    } else if (ty == 40u) { /* PHAS8: 8-Stage Analog Stereo Phaser (A=RATE, B=DPTH, C=FDBK) */
        uint32_t inc = LFO_INC[clamp(a, 0, 127)] >> CTL_LOG2;
        float dpth = (float)clamp(pb, 0, 127) / 127.0f;
        float fb = ((float)clamp(pc, 0, 127) / 127.0f) * 0.82f;
        float tr_l = (float)((int32_t)(pf_tri(st->ph) >> 8)) / 128.0f;
        float tr_r = (float)((int32_t)(pf_tri(st->ph + 0x40000000u) >> 8)) / 128.0f;
        float cl = -0.35f + tr_l * 0.48f * dpth;
        float cr = -0.35f + tr_r * 0.48f * dpth;
        for (i = 0u; i < n; i++) {
            int32_t x = b[i];
            float xf = (float)x / 32768.0f;
            float yl = xf + st->fb_l * fb;
            float yr = xf + st->fb_r * fb;
            uint32_t k;
            for (k = 0u; k < 8u; k++) {
                float nl = cl * yl + st->ap_l[k];
                st->ap_l[k] = yl - cl * nl;
                yl = nl;
                float nr = cr * yr + st->ap_r[k];
                st->ap_r[k] = yr - cr * nr;
                yr = nr;
            }
            st->fb_l = tanhf(yl);
            st->fb_r = tanhf(yr);
            float out_l = 0.55f * (xf + yl);
            float out_r = 0.55f * (xf + yr);
            int32_t mid = clamp((int32_t)(0.5f * (out_l + out_r) * 32767.0f), -32767, 32767);
            int32_t sd  = clamp((int32_t)(0.5f * (out_l - out_r) * 32767.0f), -32767, 32767);
            w += clamp(tw - w, -SL_SLOPE, SL_SLOPE);
            b[i] = ul_ins_mix(x, mid, w);
            if (ti < NPART) {
                int32_t sw = mulq15(sd, w);
                if (ins_ul_sd[ti]) ins_ul_side[ti][i] += sw;
                else ins_ul_side[ti][i] = sw;
            }
        }
        st->ph += n * inc;
        if (ti < NPART) ins_ul_sd[ti] = 1u;
    } else if (ty == 41u) { /* MAXM: Brickwall Maximizer (A=PUSH, B=CEIL, C=REL) */
        float push = 1.0f + ((float)clamp(a, 0, 127) / 127.0f) * 3.5f;
        float ceil_v = 0.15f + ((float)clamp(pb, 0, 127) / 127.0f) * 0.85f;
        float rel = 0.0005f + (1.0f - (float)clamp(pc, 0, 127) / 127.0f) * 0.02f;
        for (i = 0u; i < n; i++) {
            int32_t x = b[i];
            float xf = ((float)x / 32768.0f) * push;
            float ax = xf < 0.0f ? -xf : xf;
            if (ax > st->mx_env) st->mx_env += (ax - st->mx_env) * 0.35f;
            else                 st->mx_env += (ax - st->mx_env) * rel;
            if (st->mx_env < ceil_v) st->mx_env = ceil_v;
            float g = ceil_v / st->mx_env;
            float y = tanhf((xf * g) / (ceil_v + 0.01f)) * ceil_v * 32767.0f;
            w += clamp(tw - w, -SL_SLOPE, SL_SLOPE);
            b[i] = ul_ins_mix(x, clamp((int32_t)y, -32767, 32767), w);
        }
    } else if (ty == 42u) { /* TAPE+: Chow-style magnetic hysteresis, HF bias & flutter (A=DRIVE, B=BIAS, C=FLUTT) */
        float drv = 1.0f + (float)clamp(a, 0, 127) * (3.8f / 127.0f);
        float bias_norm = (float)clamp(pb, 0, 127) * (1.0f / 127.0f);
        float bias_off = (bias_norm - 0.5f) * 0.28f;
        float kb = 0.22f + bias_norm * 0.58f;
        float fl_depth = (float)clamp(pc, 0, 127) * (22.0f / 127.0f);
        float comp = 1.0f / (1.0f + (drv - 1.0f) * 0.42f);
        uint32_t inc_fl = 535000u; /* ~5.5 Hz flutter */
        float m_st = st->tape_m;
        float dcx = st->tape_dc_x, dcy = st->tape_dc;
        uint8_t wi = st->sg_wi;
        for (i = 0; i < n; i++) {
            int32_t x = b[i];
            float xf = (float)x * (1.0f / 32768.0f);
            float in_m = xf * drv + 0.24f * m_st + bias_off;
            float sat = fm_tanhf(in_m) - fm_tanhf(bias_off);
            m_st += kb * (sat - m_st);
            /* DC block so asymmetric BIAS adds warm even harmonics without DC offset */
            float dc = m_st - dcx + 0.995f * dcy;
            dcx = m_st;
            dcy = dc;
            st->sg_ring[wi] = dc;
            float mod = (float)osc_sine(st->ph) * (1.0f / 32768.0f);
            float dly = 16.0f + fl_depth * (0.5f + 0.5f * mod);
            if (pc == 0) dly = 0.0f;
            int32_t d0 = (int32_t)dly;
            float frac = dly - (float)d0;
            uint32_t r0 = ((uint32_t)wi - (uint32_t)d0) & 127u;
            uint32_t r1 = (r0 - 1u) & 127u;
            float tap = st->sg_ring[r0] + frac * (st->sg_ring[r1] - st->sg_ring[r0]);
            wi = (uint8_t)((wi + 1u) & 127u);
            st->ph += inc_fl;
            float yo = tap * comp * 32000.0f;
            w += clamp(tw - w, -SL_SLOPE, SL_SLOPE);
            b[i] = ul_ins_mix(x, clamp((int32_t)yo, -32767, 32767), w);
        }
        st->tape_m = (m_st >= -8.0f && m_st <= 8.0f) ? m_st : 0.0f;
        st->tape_dc_x = (dcx >= -8.0f && dcx <= 8.0f) ? dcx : 0.0f;
        st->tape_dc = (dcy >= -8.0f && dcy <= 8.0f) ? dcy : 0.0f;
        st->sg_wi = wi;
    } else if (ty == 43u) { /* ROTRY: Dual-rotor stereo Leslie speaker w/ horn/drum split (A=RATE, B=DEPTH, C=HORN) */
        float tgt_hz = 0.7f + (float)clamp(a, 0, 127) * (7.8f / 127.0f);
        st->rot_rate += 0.035f * (tgt_hz - st->rot_rate);
        if (st->rot_rate < 0.2f || st->rot_rate > 12.0f) st->rot_rate = tgt_hz;
        uint32_t inc_h = (uint32_t)(st->rot_rate * (4294967296.0f / (float)FS));
        uint32_t inc_d = (uint32_t)(st->rot_rate * 0.78f * (4294967296.0f / (float)FS));
        float dep = (float)clamp(pb, 0, 127) * (1.0f / 127.0f);
        float horn_mix = 0.35f + (float)clamp(pc, 0, 127) * (1.15f / 127.0f);
        float drum_mix = 1.15f - (float)clamp(pc, 0, 127) * (0.65f / 127.0f);
        float lp = st->rot_lp;
        uint8_t wi = st->sg_wi;
        for (i = 0; i < n; i++) {
            int32_t x = b[i];
            float xf = (float)x * (1.0f / 32768.0f);
            lp += 0.105f * (xf - lp); /* ~750 Hz crossover */
            float hi = xf - lp;
            st->sg_ring[wi] = hi;
            float sh = (float)osc_sine(st->rot_ph_h) * (1.0f / 32768.0f);
            float sd = (float)osc_sine(st->rot_ph_d) * (1.0f / 32768.0f);
            float ch = (float)osc_sine(st->rot_ph_h + 0x40000000u) * (1.0f / 32768.0f);
            /* Doppler delay tap for spinning horn */
            float dh_l = 12.0f + dep * 9.5f * (0.5f + 0.5f * sh);
            float dh_r = 12.0f + dep * 9.5f * (0.5f - 0.5f * sh);
            int32_t ih0 = (int32_t)dh_l, jh0 = (int32_t)dh_r;
            float fhl = dh_l - (float)ih0, fhr = dh_r - (float)jh0;
            uint32_t al0 = ((uint32_t)wi - (uint32_t)ih0) & 127u;
            uint32_t ar0 = ((uint32_t)wi - (uint32_t)jh0) & 127u;
            float hi_l = (st->sg_ring[al0] + fhl * (st->sg_ring[(al0 - 1u) & 127u] - st->sg_ring[al0])) * (1.0f + dep * 0.42f * ch);
            float hi_r = (st->sg_ring[ar0] + fhr * (st->sg_ring[(ar0 - 1u) & 127u] - st->sg_ring[ar0])) * (1.0f - dep * 0.42f * ch);
            float lo_l = lp * (1.0f + dep * 0.34f * sd);
            float lo_r = lp * (1.0f - dep * 0.34f * sd);
            float yl = (lo_l * drum_mix + hi_l * horn_mix) * 26000.0f;
            float yr = (lo_r * drum_mix + hi_r * horn_mix) * 26000.0f;
            int32_t mid = clamp((int32_t)(0.5f * (yl + yr)), -32767, 32767);
            int32_t side = clamp((int32_t)(0.5f * (yl - yr)), -32767, 32767);
            wi = (uint8_t)((wi + 1u) & 127u);
            st->rot_ph_h += inc_h;
            st->rot_ph_d += inc_d;
            w += clamp(tw - w, -SL_SLOPE, SL_SLOPE);
            b[i] = ul_ins_mix(x, mid, w);
            if (ti < NPART) {
                int32_t sw = mulq16(side, (uint32_t)w << 1);
                if (ins_ul_sd[ti]) ins_ul_side[ti][i] += sw;
                else ins_ul_side[ti][i] = sw;
            }
        }
        st->rot_lp = (lp >= -8.0f && lp <= 8.0f) ? lp : 0.0f;
        st->sg_wi = wi;
        if (ti < NPART) ins_ul_sd[ti] = 1;
    } else if (ty == 44u) { /* EXCIT: Split-band harmonic exciter / air brilliance (A=FREQ, B=DRIVE, C=BLEND) */
        float hz = 1000.0f * fm_exp2f((float)clamp(a, 0, 127) * (3.15f / 127.0f));
        if (hz > 11000.0f) hz = 11000.0f;
        float kl = 1.0f - fm_exp2f(-1.442695f * (6.2831853f * hz / (float)FS));
        float drv = 1.0f + (float)clamp(pb, 0, 127) * (4.5f / 127.0f);
        float bln = (float)clamp(pc, 0, 127) * (1.25f / 127.0f);
        float lp1 = st->exc_lp1, lp2 = st->exc_lp2;
        float hpx = st->exc_hp_x, hpy = st->exc_hp_y;
        for (i = 0; i < n; i++) {
            int32_t x = b[i];
            float xf = (float)x * (1.0f / 32768.0f);
            lp1 += kl * (xf - lp1);
            lp2 += kl * (lp1 - lp2);
            float hp = xf - lp2;
            float harm = fm_tanhf(hp * drv + 0.22f * hp * hp * drv) - 0.18f * hp;
            float hdc = harm - hpx + 0.992f * hpy;
            hpx = harm;
            hpy = hdc;
            float out_f = xf + bln * hdc;
            w += clamp(tw - w, -SL_SLOPE, SL_SLOPE);
            b[i] = ul_ins_mix(x, clamp((int32_t)(out_f * 32000.0f), -32767, 32767), w);
        }
        st->exc_lp1 = (lp1 >= -8.0f && lp1 <= 8.0f) ? lp1 : 0.0f;
        st->exc_lp2 = (lp2 >= -8.0f && lp2 <= 8.0f) ? lp2 : 0.0f;
        st->exc_hp_x = (hpx >= -8.0f && hpx <= 8.0f) ? hpx : 0.0f;
        st->exc_hp_y = (hpy >= -8.0f && hpy <= 8.0f) ? hpy : 0.0f;
    } else if (ty == 45u) { /* SCMP: Sidechain Duck/Pump Comp (A=SRC: CLK/T1..4/SUM, B=DUCK, C=REL) */
        uint32_t src = (uint32_t)clamp(a, 0, 5);
        float duck = (float)clamp(pb, 0, 127) * (1.0f / 127.0f);
        float rel_c = 0.0004f + (1.0f - (float)clamp(pc, 0, 127) * (1.0f / 127.0f)) * 0.012f;
        float trig = 0.0f;
        if (src == 0u) {
            float ph = (float)(ul_scmp_beat_ph >> 16) * (1.0f / 65536.0f);
            float dec = 1.0f - ph * (1.0f + (1.0f - (float)clamp(pc, 0, 127) * (1.0f / 127.0f)) * 2.5f);
            if (dec < 0.0f) dec = 0.0f;
            trig = dec * dec;
        } else if (src <= NTRK) {
            trig = (float)clamp(ul_envfol_q15[src - 1u], 0, 32767) * (1.0f / 32768.0f);
        } else {
            int32_t mx = 0;
            uint32_t k;
            for (k = 0u; k < NTRK; k++) {
                if (k != (ti % NTRK) && ul_envfol_q15[k] > mx) mx = ul_envfol_q15[k];
            }
            trig = (float)clamp(mx, 0, 32767) * (1.0f / 32768.0f);
        }
        float cur_g = 1.0f;
        float e0 = st->env[0];
        for (i = 0u; i < n; i++) {
            int32_t x = b[i];
            float c = trig > e0 ? 0.08f : rel_c;
            e0 += (trig - e0) * c;
            float gr = 1.0f / (1.0f + e0 * duck * 7.5f);
            cur_g = gr;
            w += clamp(tw - w, -SL_SLOPE, SL_SLOPE);
            b[i] = ul_ins_mix(x, clamp((int32_t)((float)x * gr), -32767, 32767), w);
        }
        st->env[0] = (e0 >= 0.0f && e0 <= 4.0f) ? e0 : 0.0f;
        if (ti < NTRK)
            ul_scmp_gain_q15[ti] = (int16_t)clamp((int32_t)(cur_g * 32767.0f), 0, 32767);
    }
    *w_inout = w;
}

#endif /* UNLEASHED_UL_PERF6_INS_C */
