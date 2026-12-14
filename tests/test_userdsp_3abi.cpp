// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 FrankenLucca Contributors
//
// Exhaustive 3-ABI UserDSP WebAssembly Test Suite:
//   1. ABI 0 (FELUCCA): fl_dsp_init / fl_dsp_set_param / fl_dsp_process / fl_dsp_midi / fl_dsp_transport
//   2. ABI 1 (HVCC_HEAVY): hv_felucca_new / hv_process / hv_stringToHash / hv_sendFloatToReceiver /
//      __hv_notein / __hv_ctlin / __hv_bendin / __hv_touchin / __hv_polytouchin / __hv_clock / @hv_param
//   3. ABI 2 (FAUST_WASM): init / compute / setParamValue / getNumInputs / getNumOutputs / getSize /
//      env.sinf host math import / freq+gain+gate / [midi:ctrl 74] / 8-voice polyphony / MPE / sustain
//   4. DAW C Core integration: fl_daw_userdsp_* AND ENGI_USERDSP engine rendering via mix_block()
//   5. Error / trap / malformed wasm safety (zero crashes, zero NaNs)

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "fl_daw_core.h"
#include "unleashed/userdsp_wasm.h"

namespace {

int g_pass = 0;
int g_fail = 0;

void check(const char *name, bool cond)
{
    if (cond) {
        g_pass++;
    } else {
        g_fail++;
        std::printf("  [FAIL] %s\n", name);
    }
}

bool checkAudioClean(const float *L, const float *R, uint32_t n, float &outRms, float &outPeak)
{
    double sq = 0.0;
    float pk = 0.0f;
    for (uint32_t i = 0; i < n; i++) {
        if (!std::isfinite(L[i]) || !std::isfinite(R[i])) return false;
        pk = std::max(pk, std::max(std::fabs(L[i]), std::fabs(R[i])));
        sq += (double)L[i] * L[i] + (double)R[i] * R[i];
    }
    outRms = (float)std::sqrt(sq / (2.0 * n));
    outPeak = pk;
    return true;
}

// ---- Minimal WebAssembly Binary Assembler ----
constexpr uint8_t kI32 = 0x7F;
constexpr uint8_t kF32 = 0x7D;
constexpr uint8_t kF64 = 0x7C;

void pushU32Leb(std::vector<uint8_t> &out, uint32_t v)
{
    do {
        uint8_t b = (uint8_t)(v & 0x7Fu);
        v >>= 7u;
        if (v) b |= 0x80u;
        out.push_back(b);
    } while (v);
}

void pushS32Leb(std::vector<uint8_t> &out, int32_t v)
{
    bool more = true;
    while (more) {
        uint8_t b = (uint8_t)(v & 0x7Fu);
        v >>= 7;
        if ((v == 0 && (b & 0x40u) == 0) || (v == -1 && (b & 0x40u) != 0)) {
            more = false;
        } else {
            b |= 0x80u;
        }
        out.push_back(b);
    }
}

void pushF32Le(std::vector<uint8_t> &out, float f)
{
    uint32_t u = 0;
    std::memcpy(&u, &f, 4);
    for (int i = 0; i < 4; i++) out.push_back((uint8_t)((u >> (8 * i)) & 0xFFu));
}

void pushStr(std::vector<uint8_t> &out, const std::string &s)
{
    pushU32Leb(out, (uint32_t)s.size());
    out.insert(out.end(), s.begin(), s.end());
}

void pushSection(std::vector<uint8_t> &wasm, uint8_t id, const std::vector<uint8_t> &payload)
{
    wasm.push_back(id);
    pushU32Leb(wasm, (uint32_t)payload.size());
    wasm.insert(wasm.end(), payload.begin(), payload.end());
}

void pushCustomMeta(std::vector<uint8_t> &wasm, const std::string &json)
{
    std::vector<uint8_t> pl;
    pushStr(pl, ".felucca_meta");
    pl.insert(pl.end(), json.begin(), json.end());
    pushSection(wasm, 0, pl);
}

// Wasm opcode helpers
void opI32Const(std::vector<uint8_t> &b, int32_t v) { b.push_back(0x41); pushS32Leb(b, v); }
void opF32Const(std::vector<uint8_t> &b, float v) { b.push_back(0x43); pushF32Le(b, v); }
void opLocalGet(std::vector<uint8_t> &b, uint32_t i) { b.push_back(0x20); pushU32Leb(b, i); }
void opLocalSet(std::vector<uint8_t> &b, uint32_t i) { b.push_back(0x21); pushU32Leb(b, i); }
void opLocalTee(std::vector<uint8_t> &b, uint32_t i) { b.push_back(0x22); pushU32Leb(b, i); }
void opI32Load(std::vector<uint8_t> &b, uint32_t off = 0) { b.push_back(0x28); b.push_back(0x02); pushU32Leb(b, off); }
void opI32Load8U(std::vector<uint8_t> &b, uint32_t off = 0) { b.push_back(0x2D); b.push_back(0x00); pushU32Leb(b, off); }
void opF32Load(std::vector<uint8_t> &b, uint32_t off = 0) { b.push_back(0x2A); b.push_back(0x02); pushU32Leb(b, off); }
void opI32Store(std::vector<uint8_t> &b, uint32_t off = 0) { b.push_back(0x36); b.push_back(0x02); pushU32Leb(b, off); }
void opF32Store(std::vector<uint8_t> &b, uint32_t off = 0) { b.push_back(0x38); b.push_back(0x02); pushU32Leb(b, off); }

struct FuncType {
    std::vector<uint8_t> params;
    std::vector<uint8_t> results;
};

struct FuncImport {
    std::string mod;
    std::string name;
    uint32_t typeIdx;
};

struct ExportEntry {
    std::string name;
    uint8_t kind; // 0=func, 2=mem
    uint32_t idx;
};

std::vector<uint8_t> buildWasmModule(
    const std::vector<FuncType> &types,
    const std::vector<FuncImport> &imports,
    const std::vector<uint32_t> &funcTypeIndices,
    uint32_t minPages,
    const std::vector<ExportEntry> &exports,
    const std::vector<std::vector<uint8_t>> &bodies,
    const std::string &metaJson)
{
    std::vector<uint8_t> w = {0x00, 0x61, 0x73, 0x6D, 0x01, 0x00, 0x00, 0x00};

    // Type section (1)
    {
        std::vector<uint8_t> pl;
        pushU32Leb(pl, (uint32_t)types.size());
        for (const auto &t : types) {
            pl.push_back(0x60);
            pushU32Leb(pl, (uint32_t)t.params.size());
            pl.insert(pl.end(), t.params.begin(), t.params.end());
            pushU32Leb(pl, (uint32_t)t.results.size());
            pl.insert(pl.end(), t.results.begin(), t.results.end());
        }
        pushSection(w, 1, pl);
    }

    // Import section (2)
    if (!imports.empty()) {
        std::vector<uint8_t> pl;
        pushU32Leb(pl, (uint32_t)imports.size());
        for (const auto &im : imports) {
            pushStr(pl, im.mod);
            pushStr(pl, im.name);
            pl.push_back(0x00);
            pushU32Leb(pl, im.typeIdx);
        }
        pushSection(w, 2, pl);
    }

    // Function section (3)
    {
        std::vector<uint8_t> pl;
        pushU32Leb(pl, (uint32_t)funcTypeIndices.size());
        for (uint32_t ti : funcTypeIndices) pushU32Leb(pl, ti);
        pushSection(w, 3, pl);
    }

    // Memory section (5)
    {
        std::vector<uint8_t> pl;
        pushU32Leb(pl, 1);
        pl.push_back(0x00);
        pushU32Leb(pl, minPages);
        pushSection(w, 5, pl);
    }

    // Export section (7)
    {
        std::vector<uint8_t> pl;
        pushU32Leb(pl, (uint32_t)exports.size());
        for (const auto &ex : exports) {
            pushStr(pl, ex.name);
            pl.push_back(ex.kind);
            pushU32Leb(pl, ex.idx);
        }
        pushSection(w, 7, pl);
    }

    // Code section (10)
    {
        std::vector<uint8_t> pl;
        pushU32Leb(pl, (uint32_t)bodies.size());
        for (const auto &bd : bodies) {
            pushU32Leb(pl, (uint32_t)bd.size());
            pl.insert(pl.end(), bd.begin(), bd.end());
        }
        pushSection(w, 10, pl);
    }

    if (!metaJson.empty()) {
        pushCustomMeta(w, metaJson);
    }
    return w;
}

// ============================================================================
// Fixture 1: ABI 0 (FELUCCA) with fl_dsp_init, fl_dsp_set_param, fl_dsp_midi,
//            fl_dsp_transport, fl_dsp_process
// Memory layout:
//   0: f32 sr
//   4: f32 phase
//   8: f32 gate (0 or vel/127)
//  12: f32 freqScale (1.0 + note/127 + bend)
//  16: f32 param0 (level/amp)
//  20: f32 mod (CC 1)
// ============================================================================
std::vector<uint8_t> buildFeluccaMidiFixture()
{
    std::vector<FuncType> types = {
        {{kI32}, {}},                                 // 0: fl_dsp_init(sr)
        {{kI32, kF32}, {}},                           // 1: fl_dsp_set_param(idx, v01)
        {{kI32, kI32, kI32}, {}},                     // 2: fl_dsp_midi(st, d1, d2)
        {{kF32, kI32, kF32}, {}},                     // 3: fl_dsp_transport(bpm, playing, beat)
        {{kI32, kI32, kI32, kI32, kI32}, {}},         // 4: fl_dsp_process(inL, inR, outL, outR, n)
    };

    // fn0: fl_dsp_init(sr)
    std::vector<uint8_t> b0;
    b0.push_back(0x00); // 0 locals
    opI32Const(b0, 0); opLocalGet(b0, 0); b0.push_back(0xB2); opF32Store(b0, 0); // sr
    opI32Const(b0, 0); opF32Const(b0, 0.0f); opF32Store(b0, 4); // phase
    opI32Const(b0, 0); opF32Const(b0, 0.0f); opF32Store(b0, 8); // gate
    opI32Const(b0, 0); opF32Const(b0, 1.0f); opF32Store(b0, 12); // freqScale
    opI32Const(b0, 0); opF32Const(b0, 0.5f); opF32Store(b0, 16); // param0
    opI32Const(b0, 0); opF32Const(b0, 0.0f); opF32Store(b0, 20); // mod
    b0.push_back(0x0B);

    // fn1: fl_dsp_set_param(idx, v01) -> if idx == 0 store param0 at [16]
    std::vector<uint8_t> b1;
    b1.push_back(0x00);
    opLocalGet(b1, 0); b1.push_back(0x45); // i32.eqz
    b1.push_back(0x04); b1.push_back(0x40); // if void
    opI32Const(b1, 0); opLocalGet(b1, 1); opF32Store(b1, 16);
    b1.push_back(0x0B);
    b1.push_back(0x0B);

    // fn2: fl_dsp_midi(st, d1, d2)
    std::vector<uint8_t> b2;
    b2.push_back(0x01); pushU32Leb(b2, 1); b2.push_back(kI32); // local 3 = cmd
    opLocalGet(b2, 0); opI32Const(b2, 0xF0); b2.push_back(0x71); opLocalTee(b2, 3);
    opI32Const(b2, 0x90); b2.push_back(0x46); // cmd == 0x90
    b2.push_back(0x04); b2.push_back(0x40);
    opLocalGet(b2, 2); opI32Const(b2, 0); b2.push_back(0x4A); // d2 > 0
    b2.push_back(0x04); b2.push_back(0x40);
    // gate = d2 / 127.0
    opI32Const(b2, 0); opLocalGet(b2, 2); b2.push_back(0xB2); opF32Const(b2, 127.0f); b2.push_back(0x95); opF32Store(b2, 8);
    // freqScale = 1.0 + d1/64.0
    opI32Const(b2, 0); opF32Const(b2, 1.0f); opLocalGet(b2, 1); b2.push_back(0xB2); opF32Const(b2, 64.0f); b2.push_back(0x95); b2.push_back(0x92); opF32Store(b2, 12);
    b2.push_back(0x05); // else vel==0
    opI32Const(b2, 0); opF32Const(b2, 0.0f); opF32Store(b2, 8);
    b2.push_back(0x0B);
    b2.push_back(0x0B);
    // if cmd == 0x80 -> gate = 0
    opLocalGet(b2, 3); opI32Const(b2, 0x80); b2.push_back(0x46);
    b2.push_back(0x04); b2.push_back(0x40);
    opI32Const(b2, 0); opF32Const(b2, 0.0f); opF32Store(b2, 8);
    b2.push_back(0x0B);
    // if cmd == 0xE0 -> freqScale += (d2 - 64)/64
    opLocalGet(b2, 3); opI32Const(b2, 0xE0); b2.push_back(0x46);
    b2.push_back(0x04); b2.push_back(0x40);
    opI32Const(b2, 0); opF32Const(b2, 2.0f); opLocalGet(b2, 2); b2.push_back(0xB2); opF32Const(b2, 128.0f); b2.push_back(0x95); b2.push_back(0x92); opF32Store(b2, 12);
    b2.push_back(0x0B);
    // if cmd == 0xB0 && d1 == 1 -> mod = d2/127.0
    opLocalGet(b2, 3); opI32Const(b2, 0xB0); b2.push_back(0x46);
    b2.push_back(0x04); b2.push_back(0x40);
    opLocalGet(b2, 1); opI32Const(b2, 1); b2.push_back(0x46);
    b2.push_back(0x04); b2.push_back(0x40);
    opI32Const(b2, 0); opLocalGet(b2, 2); b2.push_back(0xB2); opF32Const(b2, 127.0f); b2.push_back(0x95); opF32Store(b2, 20);
    b2.push_back(0x0B);
    b2.push_back(0x0B);
    b2.push_back(0x0B);

    // fn3: fl_dsp_transport (no-op)
    std::vector<uint8_t> b3 = {0x00, 0x0B};

    // fn4: fl_dsp_process(inL=0, inR=1, outL=2, outR=3, n=4)
    // locals: 5=i (i32), 6=ph (f32), 7=inc (f32), 8=amp (f32), 9=samp (f32)
    std::vector<uint8_t> b4;
    b4.push_back(0x02);
    pushU32Leb(b4, 1); b4.push_back(kI32);
    pushU32Leb(b4, 4); b4.push_back(kF32);
    // if n <= 0 return
    opLocalGet(b4, 4); opI32Const(b4, 0); b4.push_back(0x4C);
    b4.push_back(0x04); b4.push_back(0x40); b4.push_back(0x0F); b4.push_back(0x0B);
    // ph = [4]
    opI32Const(b4, 0); opF32Load(b4, 4); opLocalSet(b4, 6);
    // inc = 0.01 * freqScale
    opF32Const(b4, 0.01f); opI32Const(b4, 0); opF32Load(b4, 12); b4.push_back(0x94); opLocalSet(b4, 7);
    // amp = gate * (0.1 + 0.5 * param0 + 0.2 * mod)
    opI32Const(b4, 0); opF32Load(b4, 8);
    opF32Const(b4, 0.1f);
    opF32Const(b4, 0.5f); opI32Const(b4, 0); opF32Load(b4, 16); b4.push_back(0x94); b4.push_back(0x92);
    opF32Const(b4, 0.2f); opI32Const(b4, 0); opF32Load(b4, 20); b4.push_back(0x94); b4.push_back(0x92);
    b4.push_back(0x94); opLocalSet(b4, 8);
    // i = 0
    opI32Const(b4, 0); opLocalSet(b4, 5);
    // loop
    b4.push_back(0x03); b4.push_back(0x40);
    // ph += inc; if ph > 1.0 ph -= 2.0
    opLocalGet(b4, 6); opLocalGet(b4, 7); b4.push_back(0x92); opLocalTee(b4, 6);
    opF32Const(b4, 1.0f); b4.push_back(0x60);
    b4.push_back(0x04); b4.push_back(0x40);
    opLocalGet(b4, 6); opF32Const(b4, 2.0f); b4.push_back(0x93); opLocalSet(b4, 6);
    b4.push_back(0x0B);
    // samp = ph * amp
    opLocalGet(b4, 6); opLocalGet(b4, 8); b4.push_back(0x94); opLocalSet(b4, 9);
    // outL[i] = samp
    opLocalGet(b4, 2); opLocalGet(b4, 5); opI32Const(b4, 2); b4.push_back(0x74); b4.push_back(0x6A);
    opLocalGet(b4, 9); opF32Store(b4, 0);
    // outR[i] = -samp (stereo test!)
    opLocalGet(b4, 3); opLocalGet(b4, 5); opI32Const(b4, 2); b4.push_back(0x74); b4.push_back(0x6A);
    opLocalGet(b4, 9); b4.push_back(0x8C); opF32Store(b4, 0); // f32.neg
    // i++ < n
    opLocalGet(b4, 5); opI32Const(b4, 1); b4.push_back(0x6A); opLocalTee(b4, 5);
    opLocalGet(b4, 4); b4.push_back(0x48);
    b4.push_back(0x0D); b4.push_back(0x00);
    b4.push_back(0x0B);
    // store ph
    opI32Const(b4, 0); opLocalGet(b4, 6); opF32Store(b4, 4);
    b4.push_back(0x0B);

    return buildWasmModule(
        types, {}, {0, 1, 2, 3, 4}, 2,
        {
            {"memory", 2, 0},
            {"fl_dsp_init", 0, 0},
            {"fl_dsp_set_param", 0, 1},
            {"fl_dsp_midi", 0, 2},
            {"fl_dsp_transport", 0, 3},
            {"fl_dsp_process", 0, 4},
        },
        {b0, b1, b2, b3, b4},
        R"({"name":"FeluccaTest","midi":true,"params":[{"idx":0,"name":"Level","min":0.0,"max":1.0,"def":0.5}]})");
}

// ============================================================================
// Fixture 2: ABI 1 (HVCC_HEAVY)
// Context at offset 128:
//   [128]: f32 sr
//   [132]: f32 phase
//   [136]: f32 vel (from __hv_notein)
//   [140]: f32 ccVal (from __hv_ctlin)
//   [144]: f32 bendVal (from __hv_bendin)
//   [148]: f32 touchVal (from __hv_touchin)
//   [152]: f32 polyTouchVal (from __hv_polytouchin)
//   [156]: f32 toneParam (from @hv_param "Tone", hash 0x1234ABCD)
//   [160]: f32 clockHits (from __hv_clock)
// Note: hv_stringToHash(ptr) sums byte0*31 + byte1... or matches fixed FNV-1a/custom;
// Wait: UserDspWasm calls hv_stringToHash("__hv_notein") etc.! So hv_stringToHash
// computes FNV-1a or polynomial hash directly in wasm, and hv_send* switches on that same hash!
// Let's use FNV-1a or sum-hash in hv_stringToHash? Wait: simplest unique hash in wasm:
// h = 0; while (mem[p]) { h = h * 31 + mem[p]; p++; }
// Let's compute the exact same polynomial hash in C++ for our expected receiver checks!
// ============================================================================
constexpr uint32_t polyHash(const char *s)
{
    uint32_t h = 0;
    while (*s) {
        h = h * 31u + (uint8_t)(*s++);
    }
    return h;
}

std::vector<uint8_t> buildHvccFixture()
{
    std::vector<FuncType> types = {
        {{kF64}, {kI32}},                              // 0: hv_felucca_new(sr) -> ctx
        {{kI32, kI32, kI32, kI32}, {kI32}},           // 1: hv_process(ctx, ins, outs, n) -> n
        {{kI32}, {kI32}},                              // 2: hv_stringToHash(str) -> hash
        {{kI32, kI32, kF32}, {}},                     // 3: hv_sendFloatToReceiver(ctx, hash, val)
        {{kI32, kI32}, {}},                           // 4: hv_sendBangToReceiver(ctx, hash)
        {{kI32, kI32, kF64, kF32, kF32}, {}},         // 5: hv_sendMessageToReceiverFF(ctx, hash, ts, f0, f1)
        {{kI32, kI32, kF64, kF32, kF32, kF32}, {}},   // 6: hv_sendMessageToReceiverFFF(ctx, hash, ts, f0, f1, f2)
        {{kI32}, {kI32}},                              // 7: hv_getNumInputChannels / OutputChannels
    };

    // fn0: hv_felucca_new(sr) -> returns 128
    std::vector<uint8_t> b0;
    b0.push_back(0x00);
    opI32Const(b0, 128); opLocalGet(b0, 0); b0.push_back(0xB6); opF32Store(b0, 0); // f32.demote_f64(sr)
    opI32Const(b0, 128); opF32Const(b0, 0.0f); opF32Store(b0, 4);
    opI32Const(b0, 128); opF32Const(b0, 0.0f); opF32Store(b0, 8);
    opI32Const(b0, 128); opF32Const(b0, 0.0f); opF32Store(b0, 12);
    opI32Const(b0, 128); opF32Const(b0, 0.0f); opF32Store(b0, 16);
    opI32Const(b0, 128); opF32Const(b0, 0.0f); opF32Store(b0, 20);
    opI32Const(b0, 128); opF32Const(b0, 0.0f); opF32Store(b0, 24);
    opI32Const(b0, 128); opF32Const(b0, 0.5f); opF32Store(b0, 28); // toneParam default
    opI32Const(b0, 128); opF32Const(b0, 0.0f); opF32Store(b0, 32); // clockHits
    opI32Const(b0, 128);
    b0.push_back(0x0B);

    // fn1: hv_process(ctx=0, ins=1, outs=2, n=3) -> n
    // outs[0] = i32_load(outs), outs[1] = i32_load(outs + 4)
    // Generates square/saw wave using vel ([ctx+8]) + cc ([ctx+12]) + bend ([ctx+16]) + touch ([ctx+20]) + polytouch ([ctx+24]) + tone ([ctx+28]) + clock ([ctx+32])
    std::vector<uint8_t> b1;
    b1.push_back(0x02);
    pushU32Leb(b1, 3); b1.push_back(kI32); // 4=outL, 5=outR, 6=i
    pushU32Leb(b1, 3); b1.push_back(kF32); // 7=ph, 8=amp, 9=samp
    opLocalGet(b1, 2); opI32Load(b1, 0); opLocalSet(b1, 4);
    opLocalGet(b1, 2); opI32Load(b1, 4); opLocalSet(b1, 5);
    opLocalGet(b1, 0); opF32Load(b1, 4); opLocalSet(b1, 7);
    // amp = (vel/127) * (0.2 + 0.2*(tone/4000) + 0.1*(cc/127) + 0.1*(touch/127) + 0.1*(polytouch/127) + 0.05*clock)
    opLocalGet(b1, 0); opF32Load(b1, 8); opF32Const(b1, 127.0f); b1.push_back(0x95); // vel/127
    opF32Const(b1, 0.2f);
    opLocalGet(b1, 0); opF32Load(b1, 28); opF32Const(b1, 20000.0f); b1.push_back(0x95); b1.push_back(0x92);
    opLocalGet(b1, 0); opF32Load(b1, 12); opF32Const(b1, 1270.0f); b1.push_back(0x95); b1.push_back(0x92);
    opLocalGet(b1, 0); opF32Load(b1, 20); opF32Const(b1, 1270.0f); b1.push_back(0x95); b1.push_back(0x92);
    opLocalGet(b1, 0); opF32Load(b1, 24); opF32Const(b1, 1270.0f); b1.push_back(0x95); b1.push_back(0x92);
    opLocalGet(b1, 0); opF32Load(b1, 32); opF32Const(b1, 0.05f); b1.push_back(0x94); b1.push_back(0x92);
    b1.push_back(0x94); opLocalSet(b1, 8);
    opI32Const(b1, 0); opLocalSet(b1, 6);
    b1.push_back(0x03); b1.push_back(0x40);
    // ph += 0.02 + bend*1e-6; if ph > 1.0 ph -= 2.0
    opLocalGet(b1, 7); opF32Const(b1, 0.02f);
    opLocalGet(b1, 0); opF32Load(b1, 16); opF32Const(b1, 1e-6f); b1.push_back(0x94); b1.push_back(0x92);
    b1.push_back(0x92); opLocalTee(b1, 7);
    opF32Const(b1, 1.0f); b1.push_back(0x60);
    b1.push_back(0x04); b1.push_back(0x40);
    opLocalGet(b1, 7); opF32Const(b1, 2.0f); b1.push_back(0x93); opLocalSet(b1, 7);
    b1.push_back(0x0B);
    opLocalGet(b1, 7); opLocalGet(b1, 8); b1.push_back(0x94); opLocalSet(b1, 9);
    opLocalGet(b1, 4); opLocalGet(b1, 6); opI32Const(b1, 2); b1.push_back(0x74); b1.push_back(0x6A);
    opLocalGet(b1, 9); opF32Store(b1, 0);
    opLocalGet(b1, 5); opLocalGet(b1, 6); opI32Const(b1, 2); b1.push_back(0x74); b1.push_back(0x6A);
    opLocalGet(b1, 9); opF32Store(b1, 0);
    opLocalGet(b1, 6); opI32Const(b1, 1); b1.push_back(0x6A); opLocalTee(b1, 6);
    opLocalGet(b1, 3); b1.push_back(0x48);
    b1.push_back(0x0D); b1.push_back(0x00);
    b1.push_back(0x0B);
    opLocalGet(b1, 0); opLocalGet(b1, 7); opF32Store(b1, 4);
    opLocalGet(b1, 3);
    b1.push_back(0x0B);

    // fn2: hv_stringToHash(ptr=0) -> h = 0; while (b = load8_u(ptr)) { h = h*31 + b; ptr++; } return h
    std::vector<uint8_t> b2;
    b2.push_back(0x01); pushU32Leb(b2, 2); b2.push_back(kI32); // 1=h, 2=ch
    opI32Const(b2, 0); opLocalSet(b2, 1);
    b2.push_back(0x03); b2.push_back(0x40);
    opLocalGet(b2, 0); opI32Load8U(b2, 0); opLocalTee(b2, 2);
    b2.push_back(0x04); b2.push_back(0x40);
    opLocalGet(b2, 1); opI32Const(b2, 31); b2.push_back(0x6C); opLocalGet(b2, 2); b2.push_back(0x6A); opLocalSet(b2, 1);
    opLocalGet(b2, 0); opI32Const(b2, 1); b2.push_back(0x6A); opLocalSet(b2, 0);
    b2.push_back(0x0C); b2.push_back(0x01); // br 1 (loop)
    b2.push_back(0x0B);
    b2.push_back(0x0B);
    opLocalGet(b2, 1);
    b2.push_back(0x0B);

    // fn3: hv_sendFloatToReceiver(ctx=0, hash=1, val=2) -> check hash("Tone")
    std::vector<uint8_t> b3;
    b3.push_back(0x00);
    opLocalGet(b3, 1); opI32Const(b3, (int32_t)polyHash("Tone")); b3.push_back(0x46);
    b3.push_back(0x04); b3.push_back(0x40);
    opLocalGet(b3, 0); opLocalGet(b3, 2); opF32Store(b3, 28);
    b3.push_back(0x0B);
    b3.push_back(0x0B);

    // fn4: hv_sendBangToReceiver(ctx=0, hash=1) -> check hash("__hv_clock")
    std::vector<uint8_t> b4;
    b4.push_back(0x00);
    opLocalGet(b4, 1); opI32Const(b4, (int32_t)polyHash("__hv_clock")); b4.push_back(0x46);
    b4.push_back(0x04); b4.push_back(0x40);
    opLocalGet(b4, 0); opLocalGet(b4, 0); opF32Load(b4, 32); opF32Const(b4, 1.0f); b4.push_back(0x92); opF32Store(b4, 32);
    b4.push_back(0x0B);
    b4.push_back(0x0B);

    // fn5: hv_sendMessageToReceiverFF(ctx=0, hash=1, ts=2, f0=3, f1=4)
    // handles __hv_bendin (f0=bend14) and __hv_touchin (f0=pressure)
    std::vector<uint8_t> b5;
    b5.push_back(0x00);
    opLocalGet(b5, 1); opI32Const(b5, (int32_t)polyHash("__hv_bendin")); b5.push_back(0x46);
    b5.push_back(0x04); b5.push_back(0x40);
    opLocalGet(b5, 0); opLocalGet(b5, 3); opF32Store(b5, 16);
    b5.push_back(0x0B);
    opLocalGet(b5, 1); opI32Const(b5, (int32_t)polyHash("__hv_touchin")); b5.push_back(0x46);
    b5.push_back(0x04); b5.push_back(0x40);
    opLocalGet(b5, 0); opLocalGet(b5, 3); opF32Store(b5, 20);
    b5.push_back(0x0B);
    b5.push_back(0x0B);

    // fn6: hv_sendMessageToReceiverFFF(ctx=0, hash=1, ts=2, f0=3, f1=4, f2=5)
    // handles __hv_notein (f0=note, f1=vel), __hv_ctlin (f0=val, f1=cc), __hv_polytouchin (f0=pressure)
    std::vector<uint8_t> b6;
    b6.push_back(0x00);
    opLocalGet(b6, 1); opI32Const(b6, (int32_t)polyHash("__hv_notein")); b6.push_back(0x46);
    b6.push_back(0x04); b6.push_back(0x40);
    opLocalGet(b6, 0); opLocalGet(b6, 4); opF32Store(b6, 8); // store vel
    b6.push_back(0x0B);
    opLocalGet(b6, 1); opI32Const(b6, (int32_t)polyHash("__hv_ctlin")); b6.push_back(0x46);
    b6.push_back(0x04); b6.push_back(0x40);
    opLocalGet(b6, 0); opLocalGet(b6, 3); opF32Store(b6, 12); // store cc val
    b6.push_back(0x0B);
    opLocalGet(b6, 1); opI32Const(b6, (int32_t)polyHash("__hv_polytouchin")); b6.push_back(0x46);
    b6.push_back(0x04); b6.push_back(0x40);
    opLocalGet(b6, 0); opLocalGet(b6, 3); opF32Store(b6, 24); // store polytouch
    b6.push_back(0x0B);
    b6.push_back(0x0B);

    // fn7: hv_getNumInputChannels / OutputChannels -> return 2
    std::vector<uint8_t> b7 = {0x00};
    opI32Const(b7, 2);
    b7.push_back(0x0B);

    std::string meta = R"({"name":"HeavyTest","midi":true,"params":[{"idx":0,"name":"Tone","min":100.0,"max":4000.0,"def":1000.0}]})";

    return buildWasmModule(
        types, {}, {0, 1, 2, 3, 4, 5, 6, 7}, 2,
        {
            {"memory", 2, 0},
            {"hv_felucca_new", 0, 0},
            {"hv_process", 0, 1},
            {"hv_stringToHash", 0, 2},
            {"hv_sendFloatToReceiver", 0, 3},
            {"hv_sendBangToReceiver", 0, 4},
            {"hv_sendMessageToReceiverFF", 0, 5},
            {"hv_sendMessageToReceiverFFF", 0, 6},
            {"hv_getNumInputChannels", 0, 7},
            {"hv_getNumOutputChannels", 0, 7},
        },
        {b0, b1, b2, b3, b4, b5, b6, b7},
        meta);
}

// ============================================================================
// Fixture 3: ABI 2 (FAUST_WASM) with env.sinf import + polyphonic DSP structs
// Voice struct size = 64 bytes:
//   [dsp+0]:  f32 sr
//   [dsp+4]:  f32 freq (idx 0)
//   [dsp+8]:  f32 gain (idx 1)
//   [dsp+12]: f32 gate (idx 2)
//   [dsp+16]: f32 cutoff (idx 3, [midi:ctrl 74])
//   [dsp+20]: f32 chanpress (idx 4)
//   [dsp+24]: f32 phase
// ============================================================================
std::vector<uint8_t> buildFaustFixture()
{
    std::vector<FuncType> types = {
        {{kF32}, {kF32}},                              // 0: env.sinf(x) -> sinf(x)
        {{kI32, kI32}, {}},                           // 1: init(dsp, sr)
        {{kI32, kI32, kI32, kI32}, {}},               // 2: compute(dsp, count, inputs, outputs)
        {{kI32, kI32, kF32}, {}},                     // 3: setParamValue(dsp, idx, val)
        {{kI32}, {kI32}},                              // 4: getNumInputs/Outputs(dsp) -> i32
        {{}, {kI32}},                                 // 5: getSize() -> i32
    };

    // Function indices: 0 = env.sinf (import), 1 = init, 2 = compute, 3 = setParamValue, 4 = getNumIn, 5 = getNumOut, 6 = getSize
    // fn1 (code 0): init(dsp=0, sr=1)
    std::vector<uint8_t> b1;
    b1.push_back(0x00);
    opLocalGet(b1, 0); opLocalGet(b1, 1); b1.push_back(0xB2); opF32Store(b1, 0); // sr
    opLocalGet(b1, 0); opF32Const(b1, 440.0f); opF32Store(b1, 4); // freq
    opLocalGet(b1, 0); opF32Const(b1, 0.5f); opF32Store(b1, 8);   // gain
    opLocalGet(b1, 0); opF32Const(b1, 0.0f); opF32Store(b1, 12);  // gate
    opLocalGet(b1, 0); opF32Const(b1, 0.5f); opF32Store(b1, 16);  // cutoff
    opLocalGet(b1, 0); opF32Const(b1, 0.0f); opF32Store(b1, 20);  // chanpress
    opLocalGet(b1, 0); opF32Const(b1, 0.0f); opF32Store(b1, 24);  // phase
    b1.push_back(0x0B);

    // fn2 (code 1): compute(dsp=0, count=1, inputs=2, outputs=3)
    // locals: 4=outL, 5=outR, 6=i, 7=ph, 8=inc, 9=amp, 10=samp
    std::vector<uint8_t> b2;
    b2.push_back(0x02);
    pushU32Leb(b2, 3); b2.push_back(kI32);
    pushU32Leb(b2, 4); b2.push_back(kF32);
    opLocalGet(b2, 1); opI32Const(b2, 0); b2.push_back(0x4C);
    b2.push_back(0x04); b2.push_back(0x40); b2.push_back(0x0F); b2.push_back(0x0B);
    opLocalGet(b2, 3); opI32Load(b2, 0); opLocalSet(b2, 4);
    opLocalGet(b2, 3); opI32Load(b2, 4); opLocalSet(b2, 5);
    opLocalGet(b2, 0); opF32Load(b2, 24); opLocalSet(b2, 7);
    // inc = freq / sr
    opLocalGet(b2, 0); opF32Load(b2, 4); opLocalGet(b2, 0); opF32Load(b2, 0); b2.push_back(0x95); opLocalSet(b2, 8);
    // amp = gate * gain * (0.1 + 0.4 * cutoff + 0.2 * chanpress)
    opLocalGet(b2, 0); opF32Load(b2, 12);
    opLocalGet(b2, 0); opF32Load(b2, 8); b2.push_back(0x94);
    opF32Const(b2, 0.1f);
    opF32Const(b2, 0.4f); opLocalGet(b2, 0); opF32Load(b2, 16); b2.push_back(0x94); b2.push_back(0x92);
    opF32Const(b2, 0.2f); opLocalGet(b2, 0); opF32Load(b2, 20); b2.push_back(0x94); b2.push_back(0x92);
    b2.push_back(0x94); opLocalSet(b2, 9);
    opI32Const(b2, 0); opLocalSet(b2, 6);
    b2.push_back(0x03); b2.push_back(0x40);
    // ph += inc; if ph >= 1.0 ph -= 1.0
    opLocalGet(b2, 7); opLocalGet(b2, 8); b2.push_back(0x92); opLocalTee(b2, 7);
    opF32Const(b2, 1.0f); b2.push_back(0x5F); // f32.ge
    b2.push_back(0x04); b2.push_back(0x40);
    opLocalGet(b2, 7); opF32Const(b2, 1.0f); b2.push_back(0x93); opLocalSet(b2, 7);
    b2.push_back(0x0B);
    // samp = sinf(ph * 6.2831853f) * amp
    opLocalGet(b2, 7); opF32Const(b2, 6.2831853f); b2.push_back(0x94);
    b2.push_back(0x10); pushU32Leb(b2, 0); // call func 0 (env.sinf)
    opLocalGet(b2, 9); b2.push_back(0x94); opLocalSet(b2, 10);
    // outL[i] = samp, outR[i] = samp
    opLocalGet(b2, 4); opLocalGet(b2, 6); opI32Const(b2, 2); b2.push_back(0x74); b2.push_back(0x6A);
    opLocalGet(b2, 10); opF32Store(b2, 0);
    opLocalGet(b2, 5); opLocalGet(b2, 6); opI32Const(b2, 2); b2.push_back(0x74); b2.push_back(0x6A);
    opLocalGet(b2, 10); opF32Store(b2, 0);
    opLocalGet(b2, 6); opI32Const(b2, 1); b2.push_back(0x6A); opLocalTee(b2, 6);
    opLocalGet(b2, 1); b2.push_back(0x48);
    b2.push_back(0x0D); b2.push_back(0x00);
    b2.push_back(0x0B);
    opLocalGet(b2, 0); opLocalGet(b2, 7); opF32Store(b2, 24);
    b2.push_back(0x0B);

    // fn3 (code 2): setParamValue(dsp=0, idx=1, val=2)
    std::vector<uint8_t> b3;
    b3.push_back(0x00);
    opLocalGet(b3, 1); opI32Const(b3, 0); b3.push_back(0x4E); // i32.ge_s (idx >= 0)
    b3.push_back(0x04); b3.push_back(0x40);
    opLocalGet(b3, 1); opI32Const(b3, 5); b3.push_back(0x4C); // i32.le_s (idx <= 5)
    b3.push_back(0x04); b3.push_back(0x40);
    // *(dsp + 4 + idx*4) = val
    opLocalGet(b3, 0); opI32Const(b3, 4); b3.push_back(0x6A);
    opLocalGet(b3, 1); opI32Const(b3, 2); b3.push_back(0x74); b3.push_back(0x6A);
    opLocalGet(b3, 2); opF32Store(b3, 0);
    b3.push_back(0x0B);
    b3.push_back(0x0B);
    b3.push_back(0x0B);

    // fn4 (code 3): getNumInputs -> 0
    std::vector<uint8_t> b4 = {0x00}; opI32Const(b4, 0); b4.push_back(0x0B);
    // fn5 (code 4): getNumOutputs -> 2
    std::vector<uint8_t> b5 = {0x00}; opI32Const(b5, 2); b5.push_back(0x0B);
    // fn6 (code 5): getSize -> 64
    std::vector<uint8_t> b6 = {0x00}; opI32Const(b6, 64); b6.push_back(0x0B);

    std::string meta = R"({
        "name":"FaustSinePoly",
        "size":64,
        "ui":[{
            "type":"vgroup","label":"synth","items":[
                {"type":"nentry","label":"freq","index":0,"init":440.0,"min":20.0,"max":20000.0},
                {"type":"hslider","label":"gain","index":1,"init":0.5,"min":0.0,"max":1.0},
                {"type":"button","label":"gate","index":2,"init":0.0,"min":0.0,"max":1.0},
                {"type":"hslider","label":"Cutoff","index":3,"init":0.5,"min":0.0,"max":1.0,"meta":[{"midi":"ctrl 74"}]},
                {"type":"hslider","label":"chanpress","index":4,"init":0.0,"min":0.0,"max":1.0,"meta":[{"midi":"chanpress"}]}
            ]
        }]
    })";

    return buildWasmModule(
        types,
        {{"env", "sinf", 0}},
        {1, 2, 3, 4, 4, 5},
        4,
        {
            {"memory", 2, 0},
            {"init", 0, 1},
            {"compute", 0, 2},
            {"setParamValue", 0, 3},
            {"getNumInputs", 0, 4},
            {"getNumOutputs", 0, 5},
            {"getSize", 0, 6},
        },
        {b1, b2, b3, b4, b5, b6},
        meta);
}

void testAbiFeluccaDirect()
{
    std::printf("=== Test 1: ABI 0 (FELUCCA) direct fl::UserDspWasm ===\n");
    const auto wasm = buildFeluccaMidiFixture();
    fl::UserDspWasm dsp;
    char err[256] = {};
    check("load felucca wasm", dsp.loadBytes(wasm.data(), (uint32_t)wasm.size(), "felucca_test.wasm", err, sizeof(err)));
    check("abi == kAbiFelucca", dsp.abi() == fl::UserDspWasm::kAbiFelucca);
    dsp.setSampleRate(48000);
    dsp.setMode(fl::UserDspWasm::kModeSynth);
    dsp.setDryWet(1.0f);

    float L[256] = {}, R[256] = {};
    float rms = 0.0f, pk = 0.0f;
    check("process pre-note", dsp.process(L, R, 256));
    check("clean pre-note", checkAudioClean(L, R, 256, rms, pk));
    check("silent before Note On", pk == 0.0f);

    dsp.pushMidi(0x90, 60, 110);
    std::memset(L, 0, sizeof(L)); std::memset(R, 0, sizeof(R));
    check("process Note On", dsp.process(L, R, 256));
    check("clean Note On", checkAudioClean(L, R, 256, rms, pk));
    check("non-zero Note On audio", rms > 0.02f && pk < 1.0f);
    check("stereo L != R", std::fabs(L[10] + R[10]) < 1e-3f && std::fabs(L[10]) > 1e-4f);

    // Modulate param 0 + CC1 + Pitch Bend
    const float rmsBefore = rms;
    dsp.setParam(0, 1.0f);
    dsp.pushMidi(0xB0, 1, 127);
    dsp.pushMidi(0xE0, 0x00, 0x7F);
    std::memset(L, 0, sizeof(L)); std::memset(R, 0, sizeof(R));
    check("process modulated", dsp.process(L, R, 256));
    check("clean modulated", checkAudioClean(L, R, 256, rms, pk));
    check("param + CC1 increased output", rms > rmsBefore * 1.3f);

    // Note Off
    dsp.pushMidi(0x80, 60, 0);
    for (int b = 0; b < 32; b++) {
        std::memset(L, 0, sizeof(L)); std::memset(R, 0, sizeof(R));
        dsp.process(L, R, 256);
    }
    check("clean after Note Off", checkAudioClean(L, R, 256, rms, pk));
    check("silent after Note Off + DC decay", rms < 0.005f);
}

void testAbiHvccHeavy()
{
    std::printf("=== Test 2: ABI 1 (HVCC_HEAVY) direct fl::UserDspWasm ===\n");
    const auto wasm = buildHvccFixture();
    fl::UserDspWasm dsp;
    char err[256] = {};
    check("load hvcc wasm", dsp.loadBytes(wasm.data(), (uint32_t)wasm.size(), "hvcc_test.wasm", err, sizeof(err)));
    check("abi == kAbiHvccHeavy", dsp.abi() == fl::UserDspWasm::kAbiHvccHeavy);
    dsp.setSampleRate(48000);
    dsp.setMode(fl::UserDspWasm::kModeSynth);

    float L[256] = {}, R[256] = {};
    float rms0 = 0.0f, pk = 0.0f;
    check("hvcc process pre-note", dsp.process(L, R, 256));
    check("hvcc clean pre-note", checkAudioClean(L, R, 256, rms0, pk) && pk == 0.0f);

    // Note On -> __hv_notein
    dsp.pushMidi(0x90, 64, 100);
    std::memset(L, 0, sizeof(L)); std::memset(R, 0, sizeof(R));
    check("hvcc process note on", dsp.process(L, R, 256));
    float rmsNote = 0.0f;
    check("hvcc note on audio", checkAudioClean(L, R, 256, rmsNote, pk) && rmsNote > 0.02f && pk < 1.0f);

    // @hv_param + __hv_ctlin + __hv_bendin + __hv_touchin + __hv_polytouchin + __hv_clock
    dsp.setParam(0, 1.0f); // Tone -> 4000.0f
    dsp.pushMidi(0xB0, 74, 127);
    dsp.pushMidi(0xE0, 0x00, 0x7F);
    dsp.pushMidi(0xD0, 120, 0);
    dsp.pushMidi(0xA0, 64, 120);
    dsp.pushMidi(0xF8, 0, 0);
    std::memset(L, 0, sizeof(L)); std::memset(R, 0, sizeof(R));
    check("hvcc process all receivers", dsp.process(L, R, 256));
    float rmsMod = 0.0f;
    check("hvcc receivers modulated output", checkAudioClean(L, R, 256, rmsMod, pk) && rmsMod > rmsNote * 1.4f);
    check("hvcc midiRxCount == 6", dsp.midiRxCount() == 6u);
}

void testAbiFaustPolyAndMpe()
{
    std::printf("=== Test 3: ABI 2 (FAUST_WASM) env.sinf + 8V poly + MPE + sustain ===\n");
    const auto wasm = buildFaustFixture();
    fl::UserDspWasm dsp;
    char err[256] = {};
    check("load faust wasm", dsp.loadBytes(wasm.data(), (uint32_t)wasm.size(), "faust_test.wasm", err, sizeof(err)));
    check("abi == kAbiFaustWasm", dsp.abi() == fl::UserDspWasm::kAbiFaustWasm);
    dsp.setSampleRate(48000);
    dsp.setMode(fl::UserDspWasm::kModeSynth);
    dsp.setPolyVoices(8); // > 4 voices to verify NVOICE expansion!

    float L[512] = {}, R[512] = {};
    float rms1 = 0.0f, rms6 = 0.0f, pk = 0.0f;

    // 1-voice note
    dsp.pushMidi(0x90, 60, 64);
    check("faust 1-note process", dsp.process(L, R, 512));
    check("faust 1-note clean", checkAudioClean(L, R, 512, rms1, pk) && rms1 > 0.02f && pk < 1.0f);

    // Add 5 more simultaneous notes -> 6 voices active out of 8
    dsp.pushMidi(0x90, 64, 64);
    dsp.pushMidi(0x90, 67, 64);
    dsp.pushMidi(0x90, 71, 64);
    dsp.pushMidi(0x90, 74, 64);
    dsp.pushMidi(0x90, 76, 64);
    std::memset(L, 0, sizeof(L)); std::memset(R, 0, sizeof(R));
    check("faust 6-note poly process", dsp.process(L, R, 512));
    const bool polyClean = checkAudioClean(L, R, 512, rms6, pk);
    std::printf("  faust 1V rms=%.4f, 6V rms=%.4f peak=%.4f\n", rms1, rms6, pk);
    check("faust 6-note poly clean & louder", polyClean && rms6 > rms1 * 1.5f && pk <= 1.0f);

    // Sustain pedal test: CC 64 down -> Note Off all -> still ringing -> CC 64 up -> silent
    dsp.pushMidi(0xB0, 64, 127);
    for (uint8_t nt : {60, 64, 67, 71, 74, 76}) dsp.pushMidi(0x80, nt, 0);
    std::memset(L, 0, sizeof(L)); std::memset(R, 0, sizeof(R));
    dsp.process(L, R, 512);
    float rmsSus = 0.0f;
    check("faust sustain keeps notes sounding", checkAudioClean(L, R, 512, rmsSus, pk) && rmsSus > 0.05f);

    dsp.pushMidi(0xB0, 64, 0);
    for (int b = 0; b < 32; b++) {
        std::memset(L, 0, sizeof(L)); std::memset(R, 0, sizeof(R));
        dsp.process(L, R, 512);
    }
    float rmsRel = 0.0f;
    check("faust pedal up releases voices", checkAudioClean(L, R, 512, rmsRel, pk) && rmsRel < 0.005f);

    // MPE mode: per-channel CC 74 slide + per-channel bend + channel aftertouch
    dsp.setChannelFilter(fl::UserDspWasm::kChannelMpe);
    dsp.pushMidi(0x91, 60, 100); // ch2 note
    std::memset(L, 0, sizeof(L)); std::memset(R, 0, sizeof(R));
    dsp.process(L, R, 512);
    float rmsMpeBase = 0.0f;
    check("faust MPE base note", checkAudioClean(L, R, 512, rmsMpeBase, pk) && rmsMpeBase > 0.01f);

    // Send CC 74 = 127 on ch3 (should NOT affect ch2)
    dsp.pushMidi(0xB2, 74, 127);
    std::memset(L, 0, sizeof(L)); std::memset(R, 0, sizeof(R));
    dsp.process(L, R, 512);
    float rmsMpeOtherCh = 0.0f;
    check("faust MPE CC74 on ch3 isolated from ch2", checkAudioClean(L, R, 512, rmsMpeOtherCh, pk) && std::fabs(rmsMpeOtherCh - rmsMpeBase) < 0.01f);

    // Send CC 74 = 127 + ChanAT = 127 on ch2 (SHOULD boost ch2)
    dsp.pushMidi(0xB1, 74, 127);
    dsp.pushMidi(0xD1, 127, 0);
    std::memset(L, 0, sizeof(L)); std::memset(R, 0, sizeof(R));
    dsp.process(L, R, 512);
    float rmsMpeSameCh = 0.0f;
    check("faust MPE CC74 + AT on ch2 boosts ch2", checkAudioClean(L, R, 512, rmsMpeSameCh, pk) && rmsMpeSameCh > rmsMpeBase * 1.4f);

    // Status JSON check
    dsp.setMpeBendRange(24);
    dsp.setParamCc(0, 71);
    dsp.pushMidi(0xB1, 71, 127);
    std::memset(L, 0, sizeof(L)); std::memset(R, 0, sizeof(R));
    dsp.process(L, R, 512);
    const std::string sj = dsp.statusJson();
    check("faust statusJson contains poly_voices:8", sj.find("\"poly_voices\":8") != std::string::npos);
    check("faust statusJson contains active_voices:1", sj.find("\"active_voices\":1") != std::string::npos);
    check("faust statusJson contains mpe_bend_range:24", sj.find("\"mpe_bend_range\":24") != std::string::npos);
    check("faust statusJson contains param_ccs:[71", sj.find("\"param_ccs\":[71") != std::string::npos);
}

void testDawCoreIntegration()
{
    std::printf("=== Test 4: fl_daw_core + ENGI_USERDSP integration ===\n");
    fl_daw_t *ctx = fl_daw_create(48000.0);
    check("fl_daw_create(48000.0)", ctx != nullptr);
    if (!ctx) return;

    fl_daw_activate(ctx, 48000.0);

    // Switch Track 0 to ENGI_USERDSP (63)
    fl_daw_set_param(ctx, FL_DAW_PARAM_ENGINE, 63.0);
    check("active engine == 63", fl_daw_active_engine(ctx) == 63u);

    const auto faustWasm = buildFaustFixture();
    char err[256] = {};
    check("fl_daw_userdsp_load_bytes",
          fl_daw_userdsp_load_bytes(ctx, faustWasm.data(), (uint32_t)faustWasm.size(), "faust_daw.wasm", nullptr, err, sizeof(err)) == 1);
    check("fl_daw_userdsp_is_loaded == 1", fl_daw_userdsp_is_loaded(ctx) == 1);
    check("fl_daw_userdsp_abi == FAUST", fl_daw_userdsp_abi(ctx) == FL_DAW_USERDSP_ABI_FAUST);

    // Send MIDI through fl_daw_midi_msg (goes through firmware seq.c -> midi_control.c -> userdsp_wasm)
    fl_daw_midi_msg(ctx, 0x90, 62, 112);

    float outL[512] = {}, outR[512] = {};
    float rms = 0.0f, pk = 0.0f;
    double maxRms = 0.0;
    bool allClean = true;
    for (int b = 0; b < 8; b++) {
        fl_daw_process(ctx, outL, outR, 512);
        if (!checkAudioClean(outL, outR, 512, rms, pk)) allClean = false;
        if (rms > maxRms) maxRms = rms;
    }
    check("DAW ENGI_USERDSP clean audio", allClean && maxRms > 0.005 && pk < 1.0f);

    // Also test Heavy via fl_daw_userdsp_load_bytes + fl_daw_userdsp_midi
    const auto hvccWasm = buildHvccFixture();
    check("fl_daw_userdsp_load_bytes hvcc",
          fl_daw_userdsp_load_bytes(ctx, hvccWasm.data(), (uint32_t)hvccWasm.size(), "hvcc_daw.wasm", nullptr, err, sizeof(err)) == 1);
    check("fl_daw_userdsp_abi == HVCC", fl_daw_userdsp_abi(ctx) == FL_DAW_USERDSP_ABI_HVCC);
    fl_daw_userdsp_set_param(ctx, 0, 0.9f);
    fl_daw_userdsp_midi(ctx, 0x90, 60, 120);
    maxRms = 0.0;
    allClean = true;
    for (int b = 0; b < 8; b++) {
        fl_daw_process(ctx, outL, outR, 512);
        if (!checkAudioClean(outL, outR, 512, rms, pk)) allClean = false;
        if (rms > maxRms) maxRms = rms;
    }
    check("DAW HVCC clean audio", allClean && maxRms > 0.005 && pk < 1.0f);

    // Unload & verify clean fallback
    fl_daw_userdsp_unload(ctx);
    check("fl_daw_userdsp_is_loaded == 0 after unload", fl_daw_userdsp_is_loaded(ctx) == 0);
    check("fl_daw_userdsp_abi == NONE after unload", fl_daw_userdsp_abi(ctx) == FL_DAW_USERDSP_ABI_NONE);

    fl_daw_deactivate(ctx);
    fl_daw_destroy(ctx);
}

void testInvalidAndMalformedSafety()
{
    std::printf("=== Test 5: Invalid / malformed .wasm safety ===\n");
    fl::UserDspWasm dsp;
    char err[256] = {};
    const uint8_t garbage[] = {0x00, 0x61, 0x73, 0x6D, 0x01, 0x00, 0x00, 0x00, 0xFF, 0xFF};
    check("reject malformed wasm", !dsp.loadBytes(garbage, sizeof(garbage), "bad.wasm", err, sizeof(err)));
    check("not loaded after reject", !dsp.isLoaded());
    check("err populated", err[0] != '\0');

    float L[64] = {}, R[64] = {};
    check("process returns false when unloaded", !dsp.process(L, R, 64));
}

} // namespace

int main()
{
    testAbiFeluccaDirect();
    testAbiHvccHeavy();
    testAbiFaustPolyAndMpe();
    testDawCoreIntegration();
    testInvalidAndMalformedSafety();

    std::printf("\n=== test_userdsp_3abi summary: %d passed, %d failed ===\n", g_pass, g_fail);
    return g_fail == 0 ? 0 : 1;
}
