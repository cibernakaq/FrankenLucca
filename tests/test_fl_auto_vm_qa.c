/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 FrankenLucca Unleashed Contributors
 *
 * FL-AUTO Sandboxed Automation VM Unit QA:
 *   A1: 8 no-code rules (BARS/SECS triggers, NEXT/PREV/LIST/RAND/SET_PARAM)
 *   A2: Human-readable script compiler + syntax error rejection
 *   A3: Sandbox fuel limit (infinite loop must trip fuel_trips safely)
 *   A4: Bad opcode safety (must increment bad_ops and halt)
 *   A5: SPSC queue drain & host callbacks execution
 *   A6: Binary FLAU serialization/deserialization round-trip
 */
#include <stdio.h>
#include <string.h>
#include "../firmware/src/unleashed/ul_auto_vm.c"

static int g_step_p, g_rand_p, g_step_e, g_rand_e, g_set_ep, g_set_pm;
static uint32_t g_last_eng, g_last_prst;
static int16_t g_last_val;

static void cb_step_p(uint32_t t, int d) { (void)t; g_step_p += d; }
static void cb_rand_p(uint32_t t, uint32_t s) { (void)t; (void)s; g_rand_p++; }
static void cb_step_e(uint32_t t, int d) { (void)t; g_step_e += d; }
static void cb_rand_e(uint32_t t, uint32_t s) { (void)t; (void)s; g_rand_e++; }
static void cb_set_ep(uint32_t t, uint32_t e, uint32_t p) { (void)t; g_set_ep++; g_last_eng = e; g_last_prst = p; }
static void cb_set_pm(uint32_t t, uint32_t id, int16_t v) { (void)t; (void)id; g_set_pm++; g_last_val = v; }

static const ul_auto_host_t H = {
    cb_step_p, cb_rand_p, cb_step_e, cb_rand_e, cb_set_ep, cb_set_pm
};

int main(void)
{
    int fails = 0;
    printf("=== FL-AUTO SANDBOXED VM QA ===\n");

    /* A1: No-code rules (BARS + SECS + LIST) */
    ul_auto_init();
    ul_auto_vm.enabled = 1u;
    ul_auto_vm.rules[0].enabled = 1u; ul_auto_vm.rules[0].trk = 0u;
    ul_auto_vm.rules[0].trig_mode = UL_AUTO_TRIG_BARS; ul_auto_vm.rules[0].interval = 4u;
    ul_auto_vm.rules[0].action = UL_AUTO_ACT_NEXT_PRST;
    ul_auto_vm.rules[1].enabled = 1u; ul_auto_vm.rules[1].trk = 1u;
    ul_auto_vm.rules[1].trig_mode = UL_AUTO_TRIG_SECS; ul_auto_vm.rules[1].interval = 2u;
    ul_auto_vm.rules[1].action = UL_AUTO_ACT_LIST_PRST;
    ul_auto_vm.rules[1].list_len = 3u;
    ul_auto_vm.rules[1].list_eng[0] = 0xFFu; ul_auto_vm.rules[1].list_prst[0] = 5u;
    ul_auto_vm.rules[1].list_eng[1] = 48u;   ul_auto_vm.rules[1].list_prst[1] = 12u;
    ul_auto_vm.rules[1].list_eng[2] = 0xFFu; ul_auto_vm.rules[1].list_prst[2] = 24u;
    ul_auto_tick_audio(0u, 0u);   /* bar 0 -> fires rule 0 */
    ul_auto_tick_audio(2u, 2000u);/* sec 2 -> fires rule 1 [0]=5 */
    ul_auto_tick_audio(4u, 4000u);/* bar 4 + sec 4 -> fires rule 0 + rule 1 [1]=48:12 */
    ul_auto_drain_actions(&H);
    int a1 = (g_step_p == 2 && g_set_ep == 2 && g_last_eng == 48u && g_last_prst == 12u);
    if (!a1) fails++;
    printf("  [%s] A1_RULES_BARS_SECS_LIST step_p=%d set_ep=%d last=%u:%u\n",
           a1 ? "PASS" : "FAIL", g_step_p, g_set_ep, (unsigned)g_last_eng, (unsigned)g_last_prst);

    /* A2: Script compiler + bad syntax rejection */
    ul_auto_init();
    const char *good = "EVERY 4 BARS TRK 1 NEXT_PRST\nEVERY 2 SECS TRK 2 PARAM CUT 96\nEVERY 8 BARS TRK 1 LIST 1,7,14\n";
    int n_ins = ul_auto_compile_script(good, (uint32_t)strlen(good));
    int bad_rc = ul_auto_compile_script("RM -RF /\n", 9u);
    ul_auto_vm.enabled = 1u;
    g_step_p = g_set_pm = g_set_ep = 0;
    ul_auto_tick_audio(0u, 0u);
    ul_auto_tick_audio(1u, 2000u);
    ul_auto_drain_actions(&H);
    int a2 = (n_ins > 0 && bad_rc < 0 && g_step_p >= 1 && g_set_pm == 1 && g_last_val == 96);
    if (!a2) fails++;
    printf("  [%s] A2_SCRIPT_COMPILER ins=%d bad_rc=%d step_p=%d pm=%d val=%d\n",
           a2 ? "PASS" : "FAIL", n_ins, bad_rc, g_step_p, g_set_pm, (int)g_last_val);

    /* A3: Fuel limit stops infinite loop safely */
    ul_auto_init();
    ul_auto_vm.enabled = 1u;
    ul_auto_vm.use_script = 1u;
    ul_auto_vm.insn_count = 2u;
    ul_auto_vm.code[0].op = AUTO_OP_EVERY_BAR; ul_auto_vm.code[0].b = 99u; /* false at bar 1 */
    ul_auto_vm.code[1].op = AUTO_OP_JMP_IF_FALSE; ul_auto_vm.code[1].b = 0u; /* infinite loop */
    ul_auto_tick_audio(1u, 0u);
    int a3 = (ul_auto_vm.fuel_trips == 1u);
    if (!a3) fails++;
    printf("  [%s] A3_SANDBOX_FUEL_LIMIT trips=%u\n", a3 ? "PASS" : "FAIL", (unsigned)ul_auto_vm.fuel_trips);

    /* A4: Bad opcode safety */
    ul_auto_init();
    ul_auto_vm.enabled = 1u;
    ul_auto_vm.use_script = 1u;
    ul_auto_vm.insn_count = 1u;
    ul_auto_vm.code[0].op = 0xFEu;
    ul_auto_tick_audio(1u, 0u);
    int a4 = (ul_auto_vm.bad_ops == 1u);
    if (!a4) fails++;
    printf("  [%s] A4_BAD_OPCODE_HALT bad_ops=%u\n", a4 ? "PASS" : "FAIL", (unsigned)ul_auto_vm.bad_ops);

    /* A5: Queue overflow drops cleanly without blocking */
    ul_auto_init();
    ul_auto_action_t act = { UL_AUTO_ACT_NEXT_PRST, 0u, 0xFFu, 0u, 0u, 0 };
    int pushed = 0;
    for (int i = 0; i < 32; i++) if (ul_auto_enqueue(&act) == 1) pushed++;
    int a5 = (pushed == (int)(UL_AUTO_QUEUE_CAP - 1u));
    if (!a5) fails++;
    printf("  [%s] A5_SPSC_QUEUE_BOUNDED pushed=%d/%u\n", a5 ? "PASS" : "FAIL", pushed, (unsigned)(UL_AUTO_QUEUE_CAP - 1u));

    /* A6: Binary FLAU serialize/deserialize round-trip */
    ul_auto_init();
    ul_auto_vm.enabled = 1u;
    ul_auto_vm.rules[3].enabled = 1u;
    ul_auto_vm.rules[3].interval = 12u;
    ul_auto_vm.rules[3].action = UL_AUTO_ACT_RAND_ENG;
    (void)ul_auto_compile_script("EVERY 4 BARS TRK 1 NEXT_PRST\n", 29u);
    uint8_t blob[768];
    uint32_t blen = ul_auto_serialize(blob, sizeof blob);
    ul_auto_init();
    int drc = ul_auto_deserialize(blob, blen);
    int a6 = (blen > 12u && drc == 0 && ul_auto_vm.enabled == 1u &&
              ul_auto_vm.use_script == 1u && ul_auto_vm.rules[3].interval == 12u &&
              ul_auto_vm.rules[3].action == UL_AUTO_ACT_RAND_ENG && ul_auto_vm.insn_count > 0u);
    if (!a6) fails++;
    printf("  [%s] A6_FLAU_ROUNDTRIP len=%u rc=%d ins=%u\n",
           a6 ? "PASS" : "FAIL", (unsigned)blen, drc, (unsigned)ul_auto_vm.insn_count);

    printf("FL_AUTO_VM_QA: total_failures=%d\n", fails);
    return fails ? 1 : 0;
}
