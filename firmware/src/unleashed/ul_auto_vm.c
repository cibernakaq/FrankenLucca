/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 FrankenLucca Unleashed Contributors
 *
 * FL-AUTO: Pure portable C11 implementation (no OS, no FS, no heap, no locks).
 */
#ifndef UNLEASHED_UL_AUTO_VM_C
#define UNLEASHED_UL_AUTO_VM_C

#include "ul_auto_vm.h"
#include <string.h>

ul_auto_vm_t ul_auto_vm;

static uint32_t ul_auto_rng(void)
{
    uint32_t x = ul_auto_vm.rng_state ? ul_auto_vm.rng_state : 0xA3C59AC3u;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    ul_auto_vm.rng_state = x;
    return x;
}

static uint32_t ul_auto_rd32(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static void ul_auto_wr32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)(v & 0xFFu);
    p[1] = (uint8_t)((v >> 8) & 0xFFu);
    p[2] = (uint8_t)((v >> 16) & 0xFFu);
    p[3] = (uint8_t)((v >> 24) & 0xFFu);
}

static uint16_t ul_auto_rd16(const uint8_t *p)
{
    return (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
}

static void ul_auto_wr16(uint8_t *p, uint16_t v)
{
    p[0] = (uint8_t)(v & 0xFFu);
    p[1] = (uint8_t)((v >> 8) & 0xFFu);
}

void ul_auto_init(void)
{
    uint32_t i, k;
    memset(&ul_auto_vm, 0, sizeof ul_auto_vm);
    ul_auto_vm.rng_state = 0x5EED1234u;
    for (i = 0u; i < UL_AUTO_MAX_RULES; i++) {
        ul_auto_vm.rules[i].interval = 4u;
        for (k = 0u; k < UL_AUTO_LIST_MAX; k++)
            ul_auto_vm.rules[i].list_eng[k] = 0xFFu;
    }
}

void ul_auto_reset_clock(void)
{
    ul_auto_vm.has_last_bar = 0u;
    ul_auto_vm.has_last_sec = 0u;
    ul_auto_vm.last_bar = 0u;
    ul_auto_vm.last_sec = 0u;
}

int ul_auto_enqueue(const ul_auto_action_t *act)
{
    uint32_t h, nh, t;
    if (!act) return -1;
    h = ul_auto_vm.q_head;
    t = ul_auto_vm.q_tail;
    nh = (h + 1u) % UL_AUTO_QUEUE_CAP;
    if (nh == t) return 0; /* queue full: drop cleanly without blocking */
    ul_auto_vm.q_buf[h] = *act;
    ul_auto_vm.q_head = nh;
    ul_auto_vm.fired_count++;
    return 1;
}

int ul_auto_dequeue(ul_auto_action_t *out)
{
    uint32_t h, t;
    if (!out) return 0;
    h = ul_auto_vm.q_head;
    t = ul_auto_vm.q_tail;
    if (t == h) return 0;
    *out = ul_auto_vm.q_buf[t];
    ul_auto_vm.q_tail = (t + 1u) % UL_AUTO_QUEUE_CAP;
    return 1;
}

static void ul_auto_fire_rule(ul_auto_rule_t *r)
{
    ul_auto_action_t a;
    memset(&a, 0, sizeof a);
    a.trk = (uint8_t)(r->trk & 7u);
    a.eng = 0xFFu;
    a.action = r->action;
    if (r->action == UL_AUTO_ACT_LIST_PRST) {
        uint8_t n = r->list_len ? (uint8_t)(r->list_len <= UL_AUTO_LIST_MAX ? r->list_len : UL_AUTO_LIST_MAX) : 1u;
        uint8_t ci = (uint8_t)(r->cursor % n);
        a.action = UL_AUTO_ACT_SET_ENG_PRST;
        a.eng = r->list_eng[ci];
        a.prst = r->list_prst[ci];
        r->cursor = (uint8_t)((ci + 1u) % n);
    } else if (r->action == UL_AUTO_ACT_SET_PARAM) {
        a.param_id = r->param_id;
        a.param_val = r->param_val;
    } else if (r->action == UL_AUTO_ACT_SET_ENG_PRST) {
        a.eng = r->list_eng[0];
        a.prst = r->list_prst[0];
    }
    (void)ul_auto_enqueue(&a);
}

static void ul_auto_run_vm(int bar_edge, uint32_t bar_idx, int sec_edge, uint32_t sec_idx)
{
    uint32_t pc = 0u, fuel = 0u;
    int cond = 0;
    while (pc < ul_auto_vm.insn_count && pc < UL_AUTO_MAX_INSNS) {
        const ul_auto_insn_t *in;
        if (++fuel > UL_AUTO_FUEL_MAX) {
            ul_auto_vm.fuel_trips++;
            return;
        }
        in = &ul_auto_vm.code[pc++];
        switch (in->op) {
        case AUTO_OP_NOP:
            break;
        case AUTO_OP_EVERY_BAR: {
            uint32_t iv = in->b ? in->b : 1u;
            cond = (bar_edge && (bar_idx % iv) == 0u) ? 1 : 0;
            break;
        }
        case AUTO_OP_EVERY_SEC: {
            uint32_t iv = in->b ? in->b : 1u;
            cond = (sec_edge && sec_idx > 0u && (sec_idx % iv) == 0u) ? 1 : 0;
            break;
        }
        case AUTO_OP_JMP_IF_FALSE:
            if (!cond) {
                if (in->b < UL_AUTO_MAX_INSNS) pc = in->b;
                else return;
            }
            break;
        case AUTO_OP_NEXT_PRST: {
            ul_auto_action_t a;
            memset(&a, 0, sizeof a);
            a.action = UL_AUTO_ACT_NEXT_PRST; a.trk = (uint8_t)(in->a & 7u); a.eng = 0xFFu;
            (void)ul_auto_enqueue(&a);
            break;
        }
        case AUTO_OP_PREV_PRST: {
            ul_auto_action_t a;
            memset(&a, 0, sizeof a);
            a.action = UL_AUTO_ACT_PREV_PRST; a.trk = (uint8_t)(in->a & 7u); a.eng = 0xFFu;
            (void)ul_auto_enqueue(&a);
            break;
        }
        case AUTO_OP_RAND_PRST: {
            ul_auto_action_t a;
            memset(&a, 0, sizeof a);
            a.action = UL_AUTO_ACT_RAND_PRST; a.trk = (uint8_t)(in->a & 7u); a.eng = 0xFFu;
            (void)ul_auto_enqueue(&a);
            break;
        }
        case AUTO_OP_NEXT_ENG: {
            ul_auto_action_t a;
            memset(&a, 0, sizeof a);
            a.action = UL_AUTO_ACT_NEXT_ENG; a.trk = (uint8_t)(in->a & 7u); a.eng = 0xFFu;
            (void)ul_auto_enqueue(&a);
            break;
        }
        case AUTO_OP_RAND_ENG: {
            ul_auto_action_t a;
            memset(&a, 0, sizeof a);
            a.action = UL_AUTO_ACT_RAND_ENG; a.trk = (uint8_t)(in->a & 7u); a.eng = 0xFFu;
            (void)ul_auto_enqueue(&a);
            break;
        }
        case AUTO_OP_SET_ENG_PRST: {
            ul_auto_action_t a;
            memset(&a, 0, sizeof a);
            a.action = UL_AUTO_ACT_SET_ENG_PRST;
            a.trk = (uint8_t)(in->a & 7u);
            a.eng = (uint8_t)(in->b & 0xFFu);
            a.prst = (uint8_t)(in->c & 0xFFu);
            (void)ul_auto_enqueue(&a);
            break;
        }
        case AUTO_OP_SET_PARAM: {
            ul_auto_action_t a;
            memset(&a, 0, sizeof a);
            a.action = UL_AUTO_ACT_SET_PARAM;
            a.trk = (uint8_t)(in->a & 7u);
            a.param_id = (uint8_t)(in->b & 0xFFu);
            a.param_val = in->c;
            (void)ul_auto_enqueue(&a);
            break;
        }
        case AUTO_OP_LIST_STEP: {
            uint8_t ri = (uint8_t)(in->a & 7u);
            ul_auto_fire_rule(&ul_auto_vm.rules[ri]);
            break;
        }
        case AUTO_OP_HALT:
            return;
        default:
            ul_auto_vm.bad_ops++;
            return;
        }
    }
}

void ul_auto_tick_audio(uint32_t bar_idx, uint32_t elapsed_ms)
{
    uint32_t sec_idx = elapsed_ms / 1000u;
    int bar_edge = 0, sec_edge = 0;
    if (!ul_auto_vm.enabled) return;

    if (!ul_auto_vm.has_last_bar || bar_idx != ul_auto_vm.last_bar) {
        ul_auto_vm.has_last_bar = 1u;
        ul_auto_vm.last_bar = bar_idx;
        bar_edge = 1;
    }
    if (!ul_auto_vm.has_last_sec || sec_idx != ul_auto_vm.last_sec) {
        ul_auto_vm.has_last_sec = 1u;
        ul_auto_vm.last_sec = sec_idx;
        sec_edge = 1;
    }
    if (!bar_edge && !sec_edge) return;

    if (ul_auto_vm.use_script && ul_auto_vm.insn_count > 0u) {
        ul_auto_run_vm(bar_edge, bar_idx, sec_edge, sec_idx);
        return;
    }

    for (uint32_t i = 0u; i < UL_AUTO_MAX_RULES; i++) {
        ul_auto_rule_t *r = &ul_auto_vm.rules[i];
        uint32_t iv;
        if (!r->enabled) continue;
        iv = r->interval ? (uint32_t)r->interval : 1u;
        if (r->trig_mode == UL_AUTO_TRIG_BARS) {
            if (bar_edge && (bar_idx % iv) == 0u) ul_auto_fire_rule(r);
        } else {
            if (sec_edge && sec_idx > 0u && (sec_idx % iv) == 0u) ul_auto_fire_rule(r);
        }
    }
}

uint32_t ul_auto_drain_actions(const ul_auto_host_t *host)
{
    ul_auto_action_t a;
    uint32_t n = 0u;
    while (ul_auto_dequeue(&a)) {
        n++;
        if (!host) continue;
        switch (a.action) {
        case UL_AUTO_ACT_NEXT_PRST: if (host->step_preset) host->step_preset(a.trk, 1); break;
        case UL_AUTO_ACT_PREV_PRST: if (host->step_preset) host->step_preset(a.trk, -1); break;
        case UL_AUTO_ACT_RAND_PRST: if (host->set_rand_preset) host->set_rand_preset(a.trk, ul_auto_rng()); break;
        case UL_AUTO_ACT_NEXT_ENG:  if (host->step_engine) host->step_engine(a.trk, 1); break;
        case UL_AUTO_ACT_RAND_ENG:  if (host->set_rand_engine) host->set_rand_engine(a.trk, ul_auto_rng()); break;
        case UL_AUTO_ACT_SET_ENG_PRST:
            if (host->set_eng_preset) host->set_eng_preset(a.trk, a.eng, a.prst);
            break;
        case UL_AUTO_ACT_SET_PARAM:
            if (host->set_param) host->set_param(a.trk, a.param_id, a.param_val);
            break;
        default: break;
        }
    }
    return n;
}

static char ul_auto_up(char c) { return (c >= 'a' && c <= 'z') ? (char)(c - 32) : c; }

static int ul_auto_tok_eq(const char *s, const char *lit)
{
    uint32_t i = 0u;
    while (s[i] && lit[i]) {
        if (ul_auto_up(s[i]) != ul_auto_up(lit[i])) return 0;
        i++;
    }
    return s[i] == 0 && lit[i] == 0;
}

static int ul_auto_parse_u32(const char *s, uint32_t *out)
{
    uint32_t v = 0u, i = 0u;
    if (!s || !s[0]) return 0;
    while (s[i]) {
        if (s[i] < '0' || s[i] > '9') return 0;
        v = v * 10u + (uint32_t)(s[i] - '0');
        i++;
    }
    *out = v;
    return 1;
}

static int ul_auto_param_by_name(const char *tok)
{
    /* Virtual semantic IDs resolved dynamically per active engine in host callback */
    if (ul_auto_tok_eq(tok, "CUT") || ul_auto_tok_eq(tok, "CUTOFF")) return 250;
    if (ul_auto_tok_eq(tok, "RES") || ul_auto_tok_eq(tok, "RESO"))   return 251;
    if (ul_auto_tok_eq(tok, "DRV") || ul_auto_tok_eq(tok, "DRIVE"))  return 252;
    uint32_t n = 0u;
    if (ul_auto_parse_u32(tok, &n) && n < 128u) return (int)n;
    return -1;
}

/* Safe human-readable script compiler -> sandboxed bytecode VM.
 * Example lines:
 *   EVERY 4 BARS TRK 1 NEXT_PRST
 *   EVERY 8 BARS TRK 1 LIST 0,5,12,24
 *   EVERY 10 SECS TRK 2 PARAM 13 96
 *   EVERY 16 BARS TRK 1 PRESET 48:12
 */
int ul_auto_compile_script(const char *text, uint32_t len)
{
    uint32_t pos = 0u, line_no = 0u, out_n = 0u, rule_slot = 0u;
    ul_auto_insn_t tmp[UL_AUTO_MAX_INSNS];
    ul_auto_vm.last_err_line = 0u;
    if (!text) return -1;
    if (len > UL_AUTO_SCRIPT_MAX - 1u) len = UL_AUTO_SCRIPT_MAX - 1u;

    while (pos < len) {
        char line[96];
        uint32_t lp = 0u, nt = 0u;
        char toks[8][24];
        line_no++;
        while (pos < len && text[pos] != '\n' && text[pos] != '\r') {
            if (lp + 1u < sizeof line) line[lp++] = text[pos];
            pos++;
        }
        line[lp] = 0;
        while (pos < len && (text[pos] == '\n' || text[pos] == '\r')) pos++;

        /* Tokenize line */
        {
            uint32_t j = 0u;
            while (line[j] && nt < 8u) {
                uint32_t tp = 0u;
                while (line[j] == ' ' || line[j] == '\t') j++;
                if (!line[j] || line[j] == '#') break;
                while (line[j] && line[j] != ' ' && line[j] != '\t' && tp + 1u < 24u)
                    toks[nt][tp++] = line[j++];
                toks[nt][tp] = 0;
                nt++;
            }
        }
        if (nt == 0u) continue;
        if (nt < 6u || !ul_auto_tok_eq(toks[0], "EVERY") || !ul_auto_tok_eq(toks[3], "TRK")) {
            ul_auto_vm.last_err_line = (uint8_t)line_no;
            return -1;
        }
        uint32_t iv = 0u, trk1 = 0u;
        if (!ul_auto_parse_u32(toks[1], &iv) || iv == 0u || iv > 256u ||
            !ul_auto_parse_u32(toks[4], &trk1) || trk1 < 1u || trk1 > 8u) {
            ul_auto_vm.last_err_line = (uint8_t)line_no;
            return -1;
        }
        int is_sec = ul_auto_tok_eq(toks[2], "SEC") || ul_auto_tok_eq(toks[2], "SECS");
        int is_bar = ul_auto_tok_eq(toks[2], "BAR") || ul_auto_tok_eq(toks[2], "BARS");
        if (!is_bar && !is_sec) {
            ul_auto_vm.last_err_line = (uint8_t)line_no;
            return -1;
        }
        if (out_n + 3u >= UL_AUTO_MAX_INSNS) {
            ul_auto_vm.last_err_line = (uint8_t)line_no;
            return -2;
        }
        tmp[out_n].op = (uint8_t)(is_sec ? AUTO_OP_EVERY_SEC : AUTO_OP_EVERY_BAR);
        tmp[out_n].a = 0u; tmp[out_n].b = (uint16_t)iv; tmp[out_n].c = 0;
        out_n++;
        uint32_t jmp_at = out_n++;
        tmp[jmp_at].op = AUTO_OP_JMP_IF_FALSE;
        tmp[jmp_at].a = 0u; tmp[jmp_at].c = 0;

        uint8_t trk0 = (uint8_t)(trk1 - 1u);
        if (ul_auto_tok_eq(toks[5], "NEXT_PRST")) {
            tmp[out_n].op = AUTO_OP_NEXT_PRST; tmp[out_n].a = trk0; tmp[out_n].b = 0u; tmp[out_n].c = 0; out_n++;
        } else if (ul_auto_tok_eq(toks[5], "PREV_PRST")) {
            tmp[out_n].op = AUTO_OP_PREV_PRST; tmp[out_n].a = trk0; tmp[out_n].b = 0u; tmp[out_n].c = 0; out_n++;
        } else if (ul_auto_tok_eq(toks[5], "RAND_PRST")) {
            tmp[out_n].op = AUTO_OP_RAND_PRST; tmp[out_n].a = trk0; tmp[out_n].b = 0u; tmp[out_n].c = 0; out_n++;
        } else if (ul_auto_tok_eq(toks[5], "NEXT_ENG")) {
            tmp[out_n].op = AUTO_OP_NEXT_ENG; tmp[out_n].a = trk0; tmp[out_n].b = 0u; tmp[out_n].c = 0; out_n++;
        } else if (ul_auto_tok_eq(toks[5], "RAND_ENG")) {
            tmp[out_n].op = AUTO_OP_RAND_ENG; tmp[out_n].a = trk0; tmp[out_n].b = 0u; tmp[out_n].c = 0; out_n++;
        } else if (ul_auto_tok_eq(toks[5], "PARAM") && nt >= 8u) {
            int pid = ul_auto_param_by_name(toks[6]);
            uint32_t pv = 0u;
            if (pid < 0 || !ul_auto_parse_u32(toks[7], &pv) || pv > 127u) {
                ul_auto_vm.last_err_line = (uint8_t)line_no;
                return -1;
            }
            tmp[out_n].op = AUTO_OP_SET_PARAM; tmp[out_n].a = trk0; tmp[out_n].b = (uint16_t)pid; tmp[out_n].c = (int16_t)pv; out_n++;
        } else if (ul_auto_tok_eq(toks[5], "PRESET") && nt >= 7u) {
            uint32_t eng = 0xFFu, prst = 0u;
            const char *colon = strchr(toks[6], ':');
            if (colon) {
                char eb[12];
                uint32_t el = (uint32_t)(colon - toks[6]);
                if (el >= sizeof eb) el = sizeof eb - 1u;
                memcpy(eb, toks[6], el); eb[el] = 0;
                if (!ul_auto_parse_u32(eb, &eng) || !ul_auto_parse_u32(colon + 1, &prst)) {
                    ul_auto_vm.last_err_line = (uint8_t)line_no;
                    return -1;
                }
            } else if (!ul_auto_parse_u32(toks[6], &prst)) {
                ul_auto_vm.last_err_line = (uint8_t)line_no;
                return -1;
            }
            tmp[out_n].op = AUTO_OP_SET_ENG_PRST; tmp[out_n].a = trk0; tmp[out_n].b = (uint16_t)(eng & 0xFFu); tmp[out_n].c = (int16_t)(prst & 0xFFu); out_n++;
        } else if (ul_auto_tok_eq(toks[5], "LIST") && nt >= 7u && rule_slot < UL_AUTO_MAX_RULES) {
            ul_auto_rule_t *r = &ul_auto_vm.rules[rule_slot];
            uint8_t lc = 0u;
            const char *p = toks[6];
            while (*p && lc < UL_AUTO_LIST_MAX) {
                char nb[12]; uint32_t np = 0u, val = 0u;
                while (*p && *p != ',' && np + 1u < sizeof nb) nb[np++] = *p++;
                nb[np] = 0;
                if (*p == ',') p++;
                if (!ul_auto_parse_u32(nb, &val)) {
                    ul_auto_vm.last_err_line = (uint8_t)line_no;
                    return -1;
                }
                r->list_eng[lc] = 0xFFu;
                r->list_prst[lc] = (uint8_t)(val & 0xFFu);
                lc++;
            }
            r->trk = trk0; r->action = UL_AUTO_ACT_LIST_PRST; r->list_len = lc; r->cursor = 0u;
            tmp[out_n].op = AUTO_OP_LIST_STEP; tmp[out_n].a = (uint8_t)rule_slot; tmp[out_n].b = 0u; tmp[out_n].c = 0; out_n++;
            rule_slot++;
        } else {
            ul_auto_vm.last_err_line = (uint8_t)line_no;
            return -1;
        }
        tmp[jmp_at].b = (uint16_t)out_n;
    }

    if (out_n < UL_AUTO_MAX_INSNS) {
        tmp[out_n].op = AUTO_OP_HALT; tmp[out_n].a = 0u; tmp[out_n].b = 0u; tmp[out_n].c = 0;
        out_n++;
    }
    memcpy(ul_auto_vm.code, tmp, out_n * sizeof(ul_auto_insn_t));
    ul_auto_vm.insn_count = (uint16_t)out_n;
    ul_auto_vm.use_script = 1u;
    memcpy(ul_auto_vm.script_text, text, len);
    ul_auto_vm.script_text[len] = 0;
    ul_auto_vm.script_len = (uint16_t)len;
    return (int)out_n;
}

uint32_t ul_auto_serialize(uint8_t *dst, uint32_t cap)
{
    uint32_t need = 12u + (uint32_t)sizeof(ul_auto_vm.rules) + ul_auto_vm.script_len;
    if (!dst || cap < need) return 0u;
    ul_auto_wr32(dst + 0, UL_AUTO_MAGIC);
    dst[4] = 1u; /* version */
    dst[5] = ul_auto_vm.enabled;
    dst[6] = ul_auto_vm.use_script;
    dst[7] = (uint8_t)UL_AUTO_MAX_RULES;
    ul_auto_wr16(dst + 8, ul_auto_vm.script_len);
    ul_auto_wr16(dst + 10, (uint16_t)sizeof(ul_auto_rule_t));
    memcpy(dst + 12, ul_auto_vm.rules, sizeof(ul_auto_vm.rules));
    if (ul_auto_vm.script_len > 0u)
        memcpy(dst + 12 + sizeof(ul_auto_vm.rules), ul_auto_vm.script_text, ul_auto_vm.script_len);
    return need;
}

int ul_auto_deserialize(const uint8_t *src, uint32_t len)
{
    uint16_t slen, rsz;
    uint8_t nr;
    if (!src || len < 12u || ul_auto_rd32(src) != UL_AUTO_MAGIC || src[4] != 1u)
        return -1;
    nr = src[7];
    slen = ul_auto_rd16(src + 8);
    rsz = ul_auto_rd16(src + 10);
    if (nr > UL_AUTO_MAX_RULES || rsz != sizeof(ul_auto_rule_t))
        return -1;
    if (12u + (uint32_t)nr * rsz + slen > len)
        return -1;
    ul_auto_vm.enabled = src[5] ? 1u : 0u;
    ul_auto_vm.use_script = src[6] ? 1u : 0u;
    memcpy(ul_auto_vm.rules, src + 12u, (uint32_t)nr * rsz);
    if (slen > 0u && slen < UL_AUTO_SCRIPT_MAX) {
        memcpy(ul_auto_vm.script_text, src + 12u + (uint32_t)nr * rsz, slen);
        ul_auto_vm.script_text[slen] = 0;
        ul_auto_vm.script_len = slen;
        (void)ul_auto_compile_script(ul_auto_vm.script_text, slen);
        ul_auto_vm.use_script = src[6] ? 1u : 0u;
    }
    return 0;
}
#endif /* UNLEASHED_UL_AUTO_VM_C */
