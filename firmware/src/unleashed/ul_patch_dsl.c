/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * v5.30 FL-SCRIPT — Human-Readable Declarative Patch DSL Evaluator (portable C11, zero heap).
 * Configures ANY of the 73 selectable engines, envelopes (ms/%/raw), filters, LFO1/2,
 * SMAT 40 routes, FX inserts 1..3 (incl. 914FB, SPRNG, NWDF, SHFDN, OTT3B), and sends.
 */
#ifndef UNLEASHED_UL_PATCH_DSL_C
#define UNLEASHED_UL_PATCH_DSL_C

#include "ul_patch_dsl.h"
#include "dsp_float.h"

static uint32_t ul_pdsl_rng_s = 0x464C5343u;

static inline uint32_t ul_pdsl_rand(void)
{
    uint32_t x = ul_pdsl_rng_s;
    x ^= x << 13; x ^= x >> 17; x ^= x << 5;
    ul_pdsl_rng_s = x;
    return x;
}

static int pdsl_ieq(const char *a, uint32_t len, const char *lit)
{
    uint32_t i = 0u;
    for (; i < len && lit[i]; i++) {
        char ca = a[i], cb = lit[i];
        if (ca >= 'a' && ca <= 'z') ca = (char)(ca - 32);
        if (cb >= 'a' && cb <= 'z') cb = (char)(cb - 32);
        if (ca != cb) return 0;
    }
    return i == len && lit[i] == '\0';
}

static int pdsl_ieq_str(const char *a, uint32_t len, const char *b)
{
    uint32_t i = 0u, j = 0u;
    while (i < len && b[j]) {
        char ca = a[i], cb = b[j];
        if (ca == ' ' || ca == '_' || ca == '-') { i++; continue; }
        if (cb == ' ' || cb == '_' || cb == '-') { j++; continue; }
        if (ca >= 'a' && ca <= 'z') ca = (char)(ca - 32);
        if (cb >= 'a' && cb <= 'z') cb = (char)(cb - 32);
        if (ca != cb) return 0;
        i++; j++;
    }
    while (i < len && (a[i] == ' ' || a[i] == '_' || a[i] == '-')) i++;
    while (b[j] && (b[j] == ' ' || b[j] == '_' || b[j] == '-')) j++;
    return i == len && b[j] == '\0';
}

static void pdsl_ws(const char **pp, uint32_t *line)
{
    while (**pp) {
        char c = **pp;
        if (c == '\n') { (*line)++; (*pp)++; }
        else if (c == ' ' || c == '\t' || c == '\r' || c == ';' || c == ',') (*pp)++;
        else if (c == '/' && (*pp)[1] == '/') { while (**pp && **pp != '\n') (*pp)++; }
        else if (c == '#') { while (**pp && **pp != '\n') (*pp)++; }
        else break;
    }
}

static void pdsl_tok(const char **pp, const char **out_s, uint32_t *out_n)
{
    *out_s = *pp;
    while (**pp) {
        char c = **pp;
        if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ||
            c == '_' || c == '-' || c == '.' || c == '+' || c == '%' || c == '>') (*pp)++;
        else break;
    }
    *out_n = (uint32_t)(*pp - *out_s);
}

/* Parse value in 0..127 (supports %, ms, Hz, raw int, and rand(a,b)) */
static int pdsl_parse_val(const char **pp, uint32_t *line, int32_t *out_v, int is_env_time)
{
    pdsl_ws(pp, line);
    const char *s = *pp;
    uint32_t len = 0u;
    if (s[0] == 'r' || s[0] == 'R') {
        const char *chk = s;
        pdsl_tok(&chk, &s, &len);
        if (pdsl_ieq(s, len, "rand")) {
            *pp = chk;
            pdsl_ws(pp, line);
            if (**pp == '(') {
                (*pp)++;
                int32_t a = 0, b = 127;
                if (!pdsl_parse_val(pp, line, &a, is_env_time)) return 0;
                pdsl_ws(pp, line);
                if (!pdsl_parse_val(pp, line, &b, is_env_time)) return 0;
                pdsl_ws(pp, line);
                if (**pp == ')') (*pp)++;
                if (b < a) { int32_t t = a; a = b; b = t; }
                int32_t span = b - a + 1;
                *out_v = a + (span > 0 ? (int32_t)(ul_pdsl_rand() % (uint32_t)span) : 0);
                return 1;
            }
        }
    }
    pdsl_tok(pp, &s, &len);
    if (len == 0u) return 0;
    int neg = 0;
    uint32_t i = 0u;
    if (s[0] == '-') { neg = 1; i++; }
    else if (s[0] == '+') { i++; }
    float num = 0.0f, frac = 0.0f, div = 1.0f;
    int saw_digit = 0;
    while (i < len && s[i] >= '0' && s[i] <= '9') { num = num * 10.0f + (float)(s[i] - '0'); i++; saw_digit = 1; }
    if (i < len && s[i] == '.') {
        i++;
        while (i < len && s[i] >= '0' && s[i] <= '9') { frac = frac * 10.0f + (float)(s[i] - '0'); div *= 10.0f; i++; saw_digit = 1; }
        num += frac / div;
    }
    if (!saw_digit) return 0;
    if (neg) num = -num;
    if (i < len && s[i] == '%') {
        num = num * 1.27f;
    } else if (i + 1u < len && (s[i] == 'm' || s[i] == 'M') && (s[i + 1u] == 's' || s[i + 1u] == 'S')) {
        if (is_env_time) {
            /* Log-friendly ms -> 0..127 envelope mapping (1 ms -> 0, 2500 ms -> 127) */
            float m = fm_clampf(num, 1.0f, 4000.0f);
            num = fm_log2f(m) * (127.0f / fm_log2f(4000.0f));
        }
    } else if (i + 1u < len && (s[i] == 'h' || s[i] == 'H') && (s[i + 1u] == 'z' || s[i + 1u] == 'Z')) {
        /* 0.05..20 Hz -> 0..127 LFO rate */
        float hz = fm_clampf(num, 0.05f, 20.0f);
        num = (fm_log2f(hz / 0.05f) / fm_log2f(400.0f)) * 127.0f;
    }
    *out_v = (int32_t)(num + (num >= 0.0f ? 0.5f : -0.5f));
    return 1;
}

static int pdsl_find_engine(const char *s, uint32_t len)
{
    uint32_t e;
    for (e = 0u; e < NENGINES; e++) {
        if (!eng_ok(e)) continue;
        if (ENGINES[e] && ENGINES[e]->name && pdsl_ieq_str(s, len, ENGINES[e]->name))
            return (int)e;
    }
    /* Numeric fallback */
    int32_t v = 0;
    for (uint32_t i = 0u; i < len; i++) {
        if (s[i] < '0' || s[i] > '9') return -1;
        v = v * 10 + (s[i] - '0');
    }
    return (v >= 0 && v < (int32_t)NENGINES && eng_ok((uint32_t)v)) ? v : -1;
}

static int pdsl_find_fx(const char *s, uint32_t len)
{
    if (pdsl_ieq(s, len, "914FB") || pdsl_ieq(s, len, "FFB914")) return 54;
    if (pdsl_ieq(s, len, "SPRNG") || pdsl_ieq(s, len, "SPRING")) return 55;
    if (pdsl_ieq(s, len, "NWDF")) return 56;
    if (pdsl_ieq(s, len, "SPFRZ") || pdsl_ieq(s, len, "FREEZE")) return 58;
    if (pdsl_ieq(s, len, "HTUNE") || pdsl_ieq(s, len, "AUTOTUNE")) return 59;
    if (pdsl_ieq(s, len, "SHFDN") || pdsl_ieq(s, len, "SHIMMER")) return 57;
    if (pdsl_ieq(s, len, "OTT3B")) return 53;
    if (pdsl_ieq(s, len, "OTT")) return 39;
    if (pdsl_ieq(s, len, "OFF") || pdsl_ieq(s, len, "NONE")) return 0;
    for (uint32_t i = 0u; i < IT_N; i++) {
        if (N_ITYPE[i] && pdsl_ieq_str(s, len, N_ITYPE[i]))
            return (int)i;
    }
    int32_t v = 0;
    for (uint32_t i = 0u; i < len; i++) {
        if (s[i] < '0' || s[i] > '9') return -1;
        v = v * 10 + (s[i] - '0');
    }
    return (v >= 0 && v < (int32_t)IT_N) ? v : -1;
}

static ul_patch_dsl_res_t ul_patch_dsl_eval(uint32_t ti, const char *src)
{
    ul_patch_dsl_res_t res;
    memset(&res, 0, sizeof(res));
    ti %= NTRK;
    track_t *t = &trk[ti];
    if (!src || !src[0]) {
        res.line = 1u;
        memcpy(res.error, "Empty FL-SCRIPT", 16u);
        return res;
    }
    const char *p = src;
    uint32_t line = 1u;
    res.ok = 1;

    while (*p) {
        pdsl_ws(&p, &line);
        if (!*p) break;
        if (*p == '{' || *p == '}') { p++; continue; }

        const char *kw = NULL; uint32_t kwl = 0u;
        pdsl_tok(&p, &kw, &kwl);
        if (kwl == 0u) { p++; continue; }

        /* patch "NAME" { ... } */
        if (pdsl_ieq(kw, kwl, "patch")) {
            pdsl_ws(&p, &line);
            if (*p == '"') {
                p++;
                while (*p && *p != '"') { if (*p == '\n') line++; p++; }
                if (*p == '"') p++;
            }
            continue;
        }
        /* engine <NAME|ID> */
        if (pdsl_ieq(kw, kwl, "engine") || pdsl_ieq(kw, kwl, "eng")) {
            pdsl_ws(&p, &line);
            if (*p == '=') { p++; pdsl_ws(&p, &line); }
            const char *en = NULL; uint32_t enl = 0u;
            pdsl_tok(&p, &en, &enl);
            int eid = pdsl_find_engine(en, enl);
            if (eid < 0) {
                res.ok = 0; res.line = line;
                memcpy(res.error, "Unknown engine name/id", 23u);
                return res;
            }
            t->engine = (uint8_t)eid;
            t->eng_req = (uint8_t)eid;
            res.applied++;
            continue;
        }
        /* env attack=... decay=... sustain=... release=... */
        if (pdsl_ieq(kw, kwl, "env")) {
            while (*p && *p != '\n' && *p != '}' && *p != ';') {
                pdsl_ws(&p, &line);
                if (!*p || *p == '\n' || *p == '}') break;
                const char *pk = NULL; uint32_t pkl = 0u;
                pdsl_tok(&p, &pk, &pkl);
                pdsl_ws(&p, &line); if (*p == '=') p++;
                int32_t val = 0;
                int is_t = !pdsl_ieq(pk, pkl, "sustain") && !pdsl_ieq(pk, pkl, "sus") && !pdsl_ieq(pk, pkl, "s");
                if (!pdsl_parse_val(&p, &line, &val, is_t)) break;
                val = clamp(val, 0, 127);
                if (pdsl_ieq(pk, pkl, "attack") || pdsl_ieq(pk, pkl, "atk") || pdsl_ieq(pk, pkl, "a")) t->p[P_ATK] = (int16_t)val;
                else if (pdsl_ieq(pk, pkl, "decay") || pdsl_ieq(pk, pkl, "dec") || pdsl_ieq(pk, pkl, "d")) t->p[P_DEC] = (int16_t)val;
                else if (pdsl_ieq(pk, pkl, "sustain") || pdsl_ieq(pk, pkl, "sus") || pdsl_ieq(pk, pkl, "s")) t->p[P_SUS] = (int16_t)val;
                else if (pdsl_ieq(pk, pkl, "release") || pdsl_ieq(pk, pkl, "rel") || pdsl_ieq(pk, pkl, "r")) t->p[P_REL] = (int16_t)val;
                res.applied++;
            }
            continue;
        }
        /* filter type=LP cutoff=.. res=.. env=.. */
        if (pdsl_ieq(kw, kwl, "filter") || pdsl_ieq(kw, kwl, "flt")) {
            while (*p && *p != '\n' && *p != '}' && *p != ';') {
                pdsl_ws(&p, &line);
                if (!*p || *p == '\n' || *p == '}') break;
                const char *pk = NULL; uint32_t pkl = 0u;
                pdsl_tok(&p, &pk, &pkl);
                pdsl_ws(&p, &line); if (*p == '=') p++;
                if (pdsl_ieq(pk, pkl, "type")) {
                    const char *tv = NULL; uint32_t tvl = 0u; pdsl_ws(&p, &line); pdsl_tok(&p, &tv, &tvl);
                    if (pdsl_ieq(tv, tvl, "BP")) t->p[P_FTYPE] = 1;
                    else if (pdsl_ieq(tv, tvl, "HP")) t->p[P_FTYPE] = 2;
                    else if (pdsl_ieq(tv, tvl, "NT") || pdsl_ieq(tv, tvl, "NOTCH")) t->p[P_FTYPE] = 3;
                    else t->p[P_FTYPE] = 0;
                    res.applied++;
                } else {
                    int32_t val = 0;
                    if (!pdsl_parse_val(&p, &line, &val, 0)) break;
                    if (pdsl_ieq(pk, pkl, "cutoff") || pdsl_ieq(pk, pkl, "cut")) t->p[P_LD_FLT] = (int16_t)clamp(val, 0, 127);
                    else if (pdsl_ieq(pk, pkl, "res") || pdsl_ieq(pk, pkl, "reso")) t->p[P_LD_SHP] = (int16_t)clamp(val, 0, 127);
                    else if (pdsl_ieq(pk, pkl, "env")) t->p[P_LD_PIT] = (int16_t)clamp(val, -127, 127);
                    res.applied++;
                }
            }
            continue;
        }
        /* fx1 / fx2 / fx3 <NAME|ID> a=.. b=.. c=.. mix=.. model=.. */
        if (pdsl_ieq(kw, kwl, "fx1") || pdsl_ieq(kw, kwl, "fx2") || pdsl_ieq(kw, kwl, "fx3")) {
            int slot = (kw[2] == '2') ? 2 : ((kw[2] == '3') ? 3 : 1);
            pdsl_ws(&p, &line);
            const char *fn = NULL; uint32_t fnl = 0u;
            pdsl_tok(&p, &fn, &fnl);
            int fid = pdsl_find_fx(fn, fnl);
            if (fid < 0) {
                res.ok = 0; res.line = line;
                memcpy(res.error, "Unknown FX insert name/id", 26u);
                return res;
            }
            int32_t fa = 48, fb = 60, fc = 64, fm = 48;
            while (*p && *p != '\n' && *p != '}' && *p != ';') {
                pdsl_ws(&p, &line);
                if (!*p || *p == '\n' || *p == '}') break;
                const char *pk = NULL; uint32_t pkl = 0u;
                pdsl_tok(&p, &pk, &pkl);
                pdsl_ws(&p, &line); if (*p == '=') p++;
                if (pdsl_ieq(pk, pkl, "model")) {
                    const char *mv = NULL; uint32_t mvl = 0u; pdsl_ws(&p, &line); pdsl_tok(&p, &mv, &mvl);
                    if (pdsl_ieq(mv, mvl, "BRIT")) fa = 26;
                    else if (pdsl_ieq(mv, mvl, "NEVE")) fa = 56;
                    else if (pdsl_ieq(mv, mvl, "TAPE")) fa = 84;
                    else if (pdsl_ieq(mv, mvl, "FUZZ")) fa = 114;
                    else fa = 4;
                } else {
                    int32_t val = 0;
                    if (!pdsl_parse_val(&p, &line, &val, 0)) break;
                    val = clamp(val, 0, 127);
                    if (pdsl_ieq(pk, pkl, "a") || pdsl_ieq(pk, pkl, "drive") || pdsl_ieq(pk, pkl, "time")) fa = val;
                    else if (pdsl_ieq(pk, pkl, "b") || pdsl_ieq(pk, pkl, "tone") || pdsl_ieq(pk, pkl, "damp")) fb = val;
                    else if (pdsl_ieq(pk, pkl, "c") || pdsl_ieq(pk, pkl, "decay") || pdsl_ieq(pk, pkl, "shim")) fc = val;
                    else if (pdsl_ieq(pk, pkl, "mix") || pdsl_ieq(pk, pkl, "wet")) fm = val;
                }
            }
            if (slot == 1) {
                t->p[P_ITYPE] = (int16_t)fid; t->p[P_IA] = (int16_t)fa; t->p[P_IB] = (int16_t)fb;
                t->p[P_IC] = (int16_t)fc; t->p[P_IMIX] = (int16_t)fm;
            } else if (slot == 2) {
                ul_ext.ins2[ti].type = (uint8_t)fid; ul_ext.ins2[ti].a = (uint8_t)fa;
                ul_ext.ins2[ti].b = (uint8_t)fb; ul_ext.ins2[ti].c = (uint8_t)fc; ul_ext.ins2[ti].mix = (uint8_t)fm;
            } else {
                ul_ins3[ti].type = (uint8_t)fid; ul_ins3[ti].a = (uint8_t)fa;
                ul_ins3[ti].b = (uint8_t)fb; ul_ins3[ti].c = (uint8_t)fc; ul_ins3[ti].mix = (uint8_t)fm;
            }
            res.applied++;
            continue;
        }
        /* lfo1 / lfo2 rate */
        if (pdsl_ieq(kw, kwl, "lfo1") || pdsl_ieq(kw, kwl, "lfo2")) {
            int is2 = (kw[3] == '2');
            while (*p && *p != '\n' && *p != '}' && *p != ';') {
                pdsl_ws(&p, &line);
                if (!*p || *p == '\n' || *p == '}') break;
                const char *pk = NULL; uint32_t pkl = 0u;
                pdsl_tok(&p, &pk, &pkl);
                if (pk[0] >= '0' && pk[0] <= '9') {
                    const char *tmp = pk; int32_t val = 0;
                    if (pdsl_parse_val(&tmp, &line, &val, 0)) {
                        if (is2) lfo2_cfg[ti].p[L2_RATE] = (uint8_t)clamp(val, 0, 127);
                        else t->p[P_LRATE] = (int16_t)clamp(val, 0, 127);
                        res.applied++;
                    }
                }
            }
            continue;
        }
        /* smat <SRC> -> <DST> <AMT> */
        if (pdsl_ieq(kw, kwl, "smat")) {
            const char *sk = NULL, *dk = NULL, *ar = NULL; uint32_t skl = 0u, dkl = 0u, arl = 0u;
            pdsl_ws(&p, &line); pdsl_tok(&p, &sk, &skl);
            pdsl_ws(&p, &line); pdsl_tok(&p, &ar, &arl);
            if (!pdsl_ieq(ar, arl, "->")) { dk = ar; dkl = arl; }
            else { pdsl_ws(&p, &line); pdsl_tok(&p, &dk, &dkl); }
            int32_t amt = 40;
            (void)pdsl_parse_val(&p, &line, &amt, 0);
            uint8_t src_id = SM_SRC_VEL;
            if (pdsl_ieq(sk, skl, "LFO1") || pdsl_ieq(sk, skl, "LFO")) src_id = SM_SRC_LFO;
            else if (pdsl_ieq(sk, skl, "LFO2")) src_id = SM_SRC_LFO2;
            else if (pdsl_ieq(sk, skl, "MODW") || pdsl_ieq(sk, skl, "MW")) src_id = SM_SRC_MODW;
            else if (pdsl_ieq(sk, skl, "AT")) src_id = SM_SRC_AT;
            else if (pdsl_ieq(sk, skl, "ENV") || pdsl_ieq(sk, skl, "EG1")) src_id = SM_SRC_ENV;
            else if (pdsl_ieq(sk, skl, "ENV2") || pdsl_ieq(sk, skl, "EG2")) src_id = SM_SRC_ENV2;
            else if (pdsl_ieq(sk, skl, "MSEG")) src_id = SM_SRC_MSEG;
            else if (pdsl_ieq(sk, skl, "KEY")) src_id = SM_SRC_KEY;
            else if (pdsl_ieq(sk, skl, "RAND")) src_id = SM_SRC_RAND;
            uint8_t dst_id = SM_DST_CUT;
            if (pdsl_ieq(dk, dkl, "E0") || pdsl_ieq(dk, dkl, "E1")) dst_id = SM_DST_E1;
            else if (pdsl_ieq(dk, dkl, "E2")) dst_id = SM_DST_E2;
            else if (pdsl_ieq(dk, dkl, "E3") || pdsl_ieq(dk, dkl, "MORPH")) dst_id = SM_DST_E3;
            else if (pdsl_ieq(dk, dkl, "E4")) dst_id = SM_DST_E4;
            else if (pdsl_ieq(dk, dkl, "E5")) dst_id = SM_DST_E5;
            else if (pdsl_ieq(dk, dkl, "E6")) dst_id = SM_DST_E6;
            else if (pdsl_ieq(dk, dkl, "RES")) dst_id = SM_DST_SHP;
            else if (pdsl_ieq(dk, dkl, "PIT") || pdsl_ieq(dk, dkl, "PITCH")) dst_id = SM_DST_PITCH;
            else if (pdsl_ieq(dk, dkl, "AMP")) dst_id = SM_DST_AMP;
            else if (pdsl_ieq(dk, dkl, "PAN")) dst_id = SM_DST_PAN;
            if (ul_smat_fast_assign(ti, src_id, dst_id, clamp(amt, -100, 100)) >= 0)
                res.applied++;
            continue;
        }
        /* Sends & named/indexed engine params: e0..e7, chorus, delay, reverb, drive, or eng->edit[k].name */
        pdsl_ws(&p, &line);
        if (*p == '=') { p++; pdsl_ws(&p, &line); }
        int32_t val = 0;
        if (!pdsl_parse_val(&p, &line, &val, 0)) continue;
            if (pdsl_ieq(kw, kwl, "chorus") || pdsl_ieq(kw, kwl, "chor")) { t->p[P_CHOR] = (int16_t)clamp(val, 0, 127); res.applied++; }
        else if (pdsl_ieq(kw, kwl, "delay") || pdsl_ieq(kw, kwl, "dly")) { t->p[P_DLY] = (int16_t)clamp(val, 0, 127); res.applied++; }
        else if (pdsl_ieq(kw, kwl, "reverb") || pdsl_ieq(kw, kwl, "rev")) { t->p[P_REV] = (int16_t)clamp(val, 0, 127); res.applied++; }
        else if (pdsl_ieq(kw, kwl, "drive") || pdsl_ieq(kw, kwl, "dist")) { t->p[P_DIST] = (int16_t)clamp(val, 0, 127); res.applied++; }
        else if (pdsl_ieq(kw, kwl, "impact")) { ul_mrd_ensure_init(ti); ul_mrd_cfg[ti].impact = (uint8_t)clamp(val, 0, 127); res.applied++; }
        else if (pdsl_ieq(kw, kwl, "traj")) { ul_mrd_ensure_init(ti); ul_mrd_cfg[ti].traj = (uint8_t)clamp(val, 0, 3); res.applied++; }
        else if (pdsl_ieq(kw, kwl, "artic")) { ul_sartic_ensure_init(ti); ul_sartic_cfg[ti].tech = (uint8_t)(clamp(val, 0, (int32_t)(SART_N_TECH - 1u))); ul_sartic_cfg[ti].pick_override = 1u; res.applied++; }
        else if (pdsl_ieq(kw, kwl, "pick_pos") || pdsl_ieq(kw, kwl, "pickpos")) { ul_sartic_ensure_init(ti); ul_sartic_cfg[ti].pick_pos = (uint8_t)clamp(val, 0, 127); ul_sartic_cfg[ti].pick_override = 1u; res.applied++; }
        else if (kwl == 2u && (kw[0] == 'e' || kw[0] == 'E') && kw[1] >= '0' && kw[1] <= '7') {
            uint32_t gi = (uint32_t)(kw[1] - '0');
            const engine_t *en = ENGINES[eng_idx(t->engine)];
            int32_t lo = en ? en->edit[gi].min : 0, hi = en ? en->edit[gi].max : 127;
            t->p[P_E0 + gi] = (int16_t)clamp(val, lo, hi);
            res.applied++;
        } else {
            const engine_t *en = ENGINES[eng_idx(t->engine)];
            if (en) {
                for (uint32_t gi = 0u; gi < 8u; gi++) {
                    if (en->edit[gi].label && pdsl_ieq_str(kw, kwl, en->edit[gi].label)) {
                        t->p[P_E0 + gi] = (int16_t)clamp(val, en->edit[gi].min, en->edit[gi].max);
                        res.applied++;
                        break;
                    }
                }
            }
        }
    }

    if (res.applied == 0u) {
        res.ok = 0; res.line = 1u;
        memcpy(res.error, "No valid parameters applied", 28u);
        return res;
    }
    ul_smat_refresh_flags(ti);
    return res;
}

#endif /* UNLEASHED_UL_PATCH_DSL_C */
