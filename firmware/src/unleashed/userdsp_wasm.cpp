// SPDX-License-Identifier: MIT
// Copyright (C) 2026 FrankenLucca / RemoteFM1 Contributors
#ifndef FL_USERDSP_WASM
#define FL_USERDSP_WASM 1
#endif

#include "userdsp_wasm.h"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "m3_env.h"
#include "wasm3.h"

namespace fl {
namespace {

constexpr uint32_t kRuntimeStackBytes = 64u * 1024u;
constexpr uint32_t kMaxFileBytes = 8u * 1024u * 1024u;
constexpr uint64_t kMaxBlockBudgetUs = 8000ull; // 8 ms timeout trap guard per chunk

void writeErr(char *err, uint32_t cap, const char *msg)
{
    if (err && cap) {
        std::snprintf(err, cap, "%s", msg ? msg : "");
    }
}

uint32_t fnv1a32(const uint8_t *data, size_t n)
{
    uint32_t h = 2166136261u;
    for (size_t i = 0; i < n; i++) {
        h ^= data[i];
        h *= 16777619u;
    }
    return h;
}

bool checkSignature(M3Function *fn, uint32_t wantArgs, const M3ValueType *argTypes, uint32_t wantRets)
{
    if (!fn) return false;
    if (m3_GetArgCount(fn) != wantArgs || m3_GetRetCount(fn) != wantRets) return false;
    for (uint32_t i = 0; i < wantArgs; i++) {
        if (m3_GetArgType(fn, i) != argTypes[i]) return false;
    }
    return true;
}

std::string jsonEscape(const std::string &s)
{
    std::string out;
    out.reserve(s.size() + 8);
    for (unsigned char c : s) {
        if (c == '"' || c == '\\') {
            out.push_back('\\');
            out.push_back((char)c);
        } else if (c >= 0x20) {
            out.push_back((char)c);
        }
    }
    return out;
}

std::string toLowerAscii(std::string s)
{
    for (char &c : s) {
        c = (char)std::tolower((unsigned char)c);
    }
    return s;
}

bool endsWith(const char *s, const char *suffix)
{
    if (!s || !suffix) return false;
    const size_t ls = std::strlen(s);
    const size_t lf = std::strlen(suffix);
    return ls >= lf && std::memcmp(s + (ls - lf), suffix, lf) == 0;
}

// ---- Bounds-checked LEB128 & WASM ".felucca_meta" Custom Section Scanner ----

bool readU32Leb(const uint8_t *data, size_t len, size_t &pos, uint32_t &out)
{
    uint32_t val = 0;
    uint32_t shift = 0;
    for (int i = 0; i < 5; i++) {
        if (pos >= len) return false;
        const uint8_t b = data[pos++];
        val |= (uint32_t)(b & 0x7Fu) << shift;
        if ((b & 0x80u) == 0) {
            out = val;
            return true;
        }
        shift += 7u;
    }
    return false;
}

std::string extractFeluccaMetaSection(const uint8_t *bytes, size_t len)
{
    if (!bytes || len < 8) return {};
    if (bytes[0] != 0x00 || bytes[1] != 0x61 || bytes[2] != 0x73 || bytes[3] != 0x6D) return {};
    size_t pos = 8;
    while (pos < len) {
        const uint8_t secId = bytes[pos++];
        uint32_t secLen = 0;
        if (!readU32Leb(bytes, len, pos, secLen)) break;
        if (secLen > len - pos) break;
        const size_t secEnd = pos + secLen;
        if (secId == 0) {
            uint32_t nameLen = 0;
            size_t cur = pos;
            if (readU32Leb(bytes, secEnd, cur, nameLen) && nameLen <= secEnd - cur) {
                static constexpr const char kMetaName[] = ".felucca_meta";
                if (nameLen == sizeof(kMetaName) - 1 &&
                    std::memcmp(bytes + cur, kMetaName, sizeof(kMetaName) - 1) == 0) {
                    cur += nameLen;
                    return std::string(reinterpret_cast<const char *>(bytes + cur), secEnd - cur);
                }
            }
        }
        pos = secEnd;
    }
    return {};
}

// ---- Minimal Self-Contained JSON Parser for .felucca_meta & Faust/Heavy JSON ----

struct JsonVal {
    enum Type { Null, Bool, Num, Str, Arr, Obj };
    Type type = Null;
    bool b = false;
    double num = 0.0;
    std::string str;
    std::vector<JsonVal> arr;
    std::vector<std::pair<std::string, JsonVal>> obj;

    const JsonVal *get(const char *key) const
    {
        if (type != Obj || !key) return nullptr;
        for (const auto &kv : obj) {
            if (kv.first == key) return &kv.second;
        }
        return nullptr;
    }
};

struct JsonParser {
    const char *p = nullptr;
    const char *end = nullptr;

    void skipWs()
    {
        while (p < end && (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n')) p++;
    }

    bool parseString(std::string &out)
    {
        skipWs();
        if (p >= end || *p != '"') return false;
        p++;
        out.clear();
        while (p < end) {
            const char c = *p++;
            if (c == '"') return true;
            if (c == '\\') {
                if (p >= end) return false;
                const char e = *p++;
                switch (e) {
                case '"': out.push_back('"'); break;
                case '\\': out.push_back('\\'); break;
                case '/': out.push_back('/'); break;
                case 'b': out.push_back('\b'); break;
                case 'f': out.push_back('\f'); break;
                case 'n': out.push_back('\n'); break;
                case 'r': out.push_back('\r'); break;
                case 't': out.push_back('\t'); break;
                case 'u': {
                    if (p + 4 <= end) p += 4;
                    out.push_back('?');
                    break;
                }
                default: out.push_back(e); break;
                }
            } else {
                out.push_back(c);
            }
        }
        return false;
    }

    bool parseNumber(double &out)
    {
        skipWs();
        if (p >= end) return false;
        const char *start = p;
        char *stop = nullptr;
        out = std::strtod(start, &stop);
        if (stop == start || stop > end) return false;
        p = stop;
        return true;
    }

    bool parseVal(JsonVal &out, int depth = 0)
    {
        if (depth > 24) return false;
        skipWs();
        if (p >= end) return false;
        const char c = *p;
        if (c == '"') {
            out.type = JsonVal::Str;
            return parseString(out.str);
        }
        if (c == '{') {
            p++;
            out.type = JsonVal::Obj;
            skipWs();
            if (p < end && *p == '}') { p++; return true; }
            while (p < end) {
                std::string k;
                if (!parseString(k)) return false;
                skipWs();
                if (p >= end || *p != ':') return false;
                p++;
                JsonVal v;
                if (!parseVal(v, depth + 1)) return false;
                out.obj.emplace_back(std::move(k), std::move(v));
                skipWs();
                if (p < end && *p == ',') { p++; continue; }
                if (p < end && *p == '}') { p++; return true; }
                return false;
            }
            return false;
        }
        if (c == '[') {
            p++;
            out.type = JsonVal::Arr;
            skipWs();
            if (p < end && *p == ']') { p++; return true; }
            while (p < end) {
                JsonVal v;
                if (!parseVal(v, depth + 1)) return false;
                out.arr.push_back(std::move(v));
                skipWs();
                if (p < end && *p == ',') { p++; continue; }
                if (p < end && *p == ']') { p++; return true; }
                return false;
            }
            return false;
        }
        if (c == 't' && end - p >= 4 && std::memcmp(p, "true", 4) == 0) {
            p += 4;
            out.type = JsonVal::Bool;
            out.b = true;
            return true;
        }
        if (c == 'f' && end - p >= 5 && std::memcmp(p, "false", 5) == 0) {
            p += 5;
            out.type = JsonVal::Bool;
            out.b = false;
            return true;
        }
        if (c == 'n' && end - p >= 4 && std::memcmp(p, "null", 4) == 0) {
            p += 4;
            out.type = JsonVal::Null;
            return true;
        }
        if (c == '-' || (c >= '0' && c <= '9')) {
            out.type = JsonVal::Num;
            return parseNumber(out.num);
        }
        return false;
    }
};

bool parseJsonString(const std::string &json, JsonVal &out)
{
    if (json.empty()) return false;
    JsonParser parser{json.data(), json.data() + json.size()};
    return parser.parseVal(out);
}

uint32_t parseHashVal(const JsonVal *v)
{
    if (!v) return 0;
    if (v->type == JsonVal::Num) return (uint32_t)v->num;
    if (v->type == JsonVal::Str && !v->str.empty()) {
        return (uint32_t)std::strtoul(v->str.c_str(), nullptr, 0);
    }
    return 0;
}

int parseMidiCtrlNumber(const std::string &s)
{
    const std::string low = toLowerAscii(s);
    const size_t pos = low.find("ctrl");
    if (pos == std::string::npos) return -1;
    const char *q = low.c_str() + pos + 4;
    while (*q && (*q == ' ' || *q == ':' || *q == '\t')) q++;
    if (!std::isdigit((unsigned char)*q)) return -1;
    const long v = std::strtol(q, nullptr, 10);
    return (v >= 0 && v <= 127) ? (int)v : -1;
}

void setParamName(UserDspWasm::ParamMeta &m, const std::string &nm)
{
    std::snprintf(m.name, sizeof(m.name), "%s", nm.c_str());
}

struct FaustUiBind {
    int freqIdx = -1;
    float freqMin = 20.0f;
    float freqMax = 20000.0f;
    int gainIdx = -1;
    float gainMin = 0.0f;
    float gainMax = 1.0f;
    int gateIdx = -1;
    int chanPressIdx = -1;
    float chanPressMin = 0.0f;
    float chanPressMax = 1.0f;
    int polyPressIdx = -1;
    float polyPressMin = 0.0f;
    float polyPressMax = 1.0f;
    int clockIdx = -1;
    float clockMin = 0.0f;
    float clockMax = 1.0f;
    int bpmIdx = -1;
    float bpmMin = 20.0f;
    float bpmMax = 300.0f;
    int transportIdx = -1;
    float transportMin = 0.0f;
    float transportMax = 1.0f;
    bool faustFixedZeroBase = false;
};

void walkFaustUi(
    const JsonVal &node,
    UserDspWasm::ParamMeta *params,
    int &slot,
    FaustUiBind &bind,
    int depth)
{
    if (depth > 16) return;
    if (node.type == JsonVal::Arr) {
        for (const auto &el : node.arr) {
            walkFaustUi(el, params, slot, bind, depth + 1);
        }
        return;
    }
    if (node.type != JsonVal::Obj) return;

    if (const JsonVal *items = node.get("items")) {
        walkFaustUi(*items, params, slot, bind, depth + 1);
    }

    const JsonVal *typeV = node.get("type");
    const JsonVal *idxV = node.get("index");
    if (!typeV || typeV->type != JsonVal::Str || !idxV || idxV->type != JsonVal::Num) return;

    const std::string &wt = typeV->str;
    const bool isControl =
        (wt == "hslider" || wt == "vslider" || wt == "nentry" || wt == "button" || wt == "checkbox");
    if (!isControl) return;

    const JsonVal *lblV = node.get("label");
    const std::string label = (lblV && lblV->type == JsonVal::Str) ? lblV->str : "";
    const int idx = (int)idxV->num;

    float minV = 0.0f;
    float maxV = 1.0f;
    float defV = 0.0f;
    if (const JsonVal *v = node.get("min"); v && v->type == JsonVal::Num) minV = (float)v->num;
    if (const JsonVal *v = node.get("max"); v && v->type == JsonVal::Num) maxV = (float)v->num;
    if (const JsonVal *v = node.get("init"); v && v->type == JsonVal::Num) defV = (float)v->num;
    else defV = minV;

    int cc = -1;
    bool metaChanPress = false;
    bool metaPolyPress = false;
    bool metaClock = false;
    bool metaTransport = false;
    if (const JsonVal *metaArr = node.get("meta"); metaArr && metaArr->type == JsonVal::Arr) {
        for (const auto &me : metaArr->arr) {
            if (const JsonVal *mv = me.get("midi"); mv && mv->type == JsonVal::Str) {
                const int parsed = parseMidiCtrlNumber(mv->str);
                if (parsed >= 0) cc = parsed;
                const std::string mLow = toLowerAscii(mv->str);
                if (mLow.find("chanpress") != std::string::npos) metaChanPress = true;
                if (mLow.find("keypress") != std::string::npos || mLow.find("polypress") != std::string::npos) {
                    metaPolyPress = true;
                }
                if (mLow.find("clock") != std::string::npos) metaClock = true;
                if (mLow.find("start") != std::string::npos || mLow.find("stop") != std::string::npos ||
                    mLow.find("transport") != std::string::npos) {
                    metaTransport = true;
                }
            }
        }
    }

    const std::string low = toLowerAscii(label);
    if (low == "freq") {
        bind.freqIdx = idx;
        bind.freqMin = minV;
        bind.freqMax = maxV > minV ? maxV : 20000.0f;
        return;
    }
    if (low == "gain") {
        bind.gainIdx = idx;
        bind.gainMin = minV;
        bind.gainMax = maxV > minV ? maxV : 1.0f;
        return;
    }
    if (low == "gate") {
        bind.gateIdx = idx;
        return;
    }

    if (metaChanPress || (bind.chanPressIdx < 0 && (low == "chanpress" || low == "aftertouch" || low == "pressure"))) {
        bind.chanPressIdx = idx;
        bind.chanPressMin = minV;
        bind.chanPressMax = maxV > minV ? maxV : 1.0f;
    }
    if (metaPolyPress || (bind.polyPressIdx < 0 && (low == "keypress" || low == "polypress"))) {
        bind.polyPressIdx = idx;
        bind.polyPressMin = minV;
        bind.polyPressMax = maxV > minV ? maxV : 1.0f;
    }
    if (metaClock || (bind.clockIdx < 0 && low == "clock")) {
        bind.clockIdx = idx;
        bind.clockMin = minV;
        bind.clockMax = maxV > minV ? maxV : 1.0f;
    }
    if (metaTransport || (bind.transportIdx < 0 && (low == "transport" || low == "transport_play" || low == "playing"))) {
        bind.transportIdx = idx;
        bind.transportMin = minV;
        bind.transportMax = maxV > minV ? maxV : 1.0f;
    }
    if (bind.bpmIdx < 0 && (low == "bpm" || low == "tempo" || low == "clock_bpm")) {
        bind.bpmIdx = idx;
        bind.bpmMin = minV;
        bind.bpmMax = maxV > minV ? maxV : 300.0f;
    }

    if (slot < UserDspWasm::kNumParams) {
        auto &pm = params[slot++];
        setParamName(pm, label);
        pm.min = minV;
        pm.max = maxV;
        pm.def = defV;
        pm.cc = cc;
        pm.idx = idx;
        pm.hasMeta = true;
    }
}

void applyMetaJson(
    const std::string &jsonText,
    std::string &outName,
    uint32_t &outDspSize,
    UserDspWasm::ParamMeta *params,
    FaustUiBind &bind)
{
    JsonVal root;
    if (!parseJsonString(jsonText, root) || root.type != JsonVal::Obj) return;

    if (const JsonVal *v = root.get("name"); v && v->type == JsonVal::Str && !v->str.empty()) {
        outName = v->str;
    }
    if (const JsonVal *v = root.get("size"); v && v->type == JsonVal::Num && v->num > 0) {
        outDspSize = (uint32_t)v->num;
    }
    if (const JsonVal *v = root.get("compile_options");
        v && v->type == JsonVal::Str && v->str.find("wasm-i") != std::string::npos) {
        bind.faustFixedZeroBase = true;
    }
    if (!bind.faustFixedZeroBase) {
        if (const JsonVal *metaArr = root.get("meta"); metaArr && metaArr->type == JsonVal::Arr) {
            for (const auto &me : metaArr->arr) {
                if (const JsonVal *co = me.get("compile_options");
                    co && co->type == JsonVal::Str && co->str.find("wasm-i") != std::string::npos) {
                    bind.faustFixedZeroBase = true;
                    break;
                }
            }
        }
    }
    if (const JsonVal *v = root.get("faust_freq_idx"); v && v->type == JsonVal::Num) {
        bind.freqIdx = (int)v->num;
    }
    if (const JsonVal *v = root.get("faust_gain_idx"); v && v->type == JsonVal::Num) {
        bind.gainIdx = (int)v->num;
    }
    if (const JsonVal *v = root.get("faust_gate_idx"); v && v->type == JsonVal::Num) {
        bind.gateIdx = (int)v->num;
    }

    if (const JsonVal *pArr = root.get("params"); pArr && pArr->type == JsonVal::Arr) {
        const size_t n = std::min(pArr->arr.size(), (size_t)UserDspWasm::kNumParams);
        for (size_t i = 0; i < n; i++) {
            const JsonVal &po = pArr->arr[i];
            if (po.type != JsonVal::Obj) continue;
            auto &pm = params[i];
            std::string nm;
            if (const JsonVal *v = po.get("name"); v && v->type == JsonVal::Str) nm = v->str;
            else if (const JsonVal *v2 = po.get("label"); v2 && v2->type == JsonVal::Str) nm = v2->str;
            setParamName(pm, nm);
            pm.min = 0.0f;
            pm.max = 1.0f;
            if (const JsonVal *v = po.get("min"); v && v->type == JsonVal::Num) pm.min = (float)v->num;
            if (const JsonVal *v = po.get("max"); v && v->type == JsonVal::Num) pm.max = (float)v->num;
            if (const JsonVal *v = po.get("def"); v && v->type == JsonVal::Num) pm.def = (float)v->num;
            else if (const JsonVal *v2 = po.get("init"); v2 && v2->type == JsonVal::Num) pm.def = (float)v2->num;
            else if (const JsonVal *v3 = po.get("default"); v3 && v3->type == JsonVal::Num) pm.def = (float)v3->num;
            else pm.def = 0.5f * (pm.min + pm.max);
            pm.cc = -1;
            if (const JsonVal *v = po.get("cc"); v && v->type == JsonVal::Num) pm.cc = (int)v->num;
            pm.idx = (int)i;
            if (const JsonVal *v = po.get("idx"); v && v->type == JsonVal::Num) pm.idx = (int)v->num;
            else if (const JsonVal *v2 = po.get("index"); v2 && v2->type == JsonVal::Num) pm.idx = (int)v2->num;
            if (const uint32_t hv = parseHashVal(po.get("hash")); hv != 0) pm.hvHash = hv;
            pm.hasMeta = true;

            const std::string low = toLowerAscii(nm);
            if (low == "freq" && bind.freqIdx < 0) {
                bind.freqIdx = pm.idx;
                bind.freqMin = pm.min;
                bind.freqMax = pm.max > pm.min ? pm.max : 20000.0f;
            } else if (low == "gain" && bind.gainIdx < 0) {
                bind.gainIdx = pm.idx;
                bind.gainMin = pm.min;
                bind.gainMax = pm.max > pm.min ? pm.max : 1.0f;
            } else if (low == "gate" && bind.gateIdx < 0) {
                bind.gateIdx = pm.idx;
            } else if ((low == "chanpress" || low == "aftertouch" || low == "pressure") && bind.chanPressIdx < 0) {
                bind.chanPressIdx = pm.idx;
                bind.chanPressMin = pm.min;
                bind.chanPressMax = pm.max > pm.min ? pm.max : 1.0f;
            } else if ((low == "keypress" || low == "polypress") && bind.polyPressIdx < 0) {
                bind.polyPressIdx = pm.idx;
                bind.polyPressMin = pm.min;
                bind.polyPressMax = pm.max > pm.min ? pm.max : 1.0f;
            } else if (low == "clock" && bind.clockIdx < 0) {
                bind.clockIdx = pm.idx;
                bind.clockMin = pm.min;
                bind.clockMax = pm.max > pm.min ? pm.max : 1.0f;
            } else if ((low == "bpm" || low == "tempo" || low == "clock_bpm") && bind.bpmIdx < 0) {
                bind.bpmIdx = pm.idx;
                bind.bpmMin = pm.min;
                bind.bpmMax = pm.max > pm.min ? pm.max : 300.0f;
            } else if ((low == "transport" || low == "transport_play" || low == "playing") && bind.transportIdx < 0) {
                bind.transportIdx = pm.idx;
                bind.transportMin = pm.min;
                bind.transportMax = pm.max > pm.min ? pm.max : 1.0f;
            }
        }
    } else if (const JsonVal *uiArr = root.get("ui"); uiArr && uiArr->type == JsonVal::Arr) {
        int slot = 0;
        walkFaustUi(*uiArr, params, slot, bind, 0);
    } else if (const JsonVal *paramsObj = root.get("parameters"); paramsObj && paramsObj->type == JsonVal::Obj) {
        const JsonVal *inObj = paramsObj->get("in");
        const JsonVal *src = (inObj && inObj->type == JsonVal::Obj) ? inObj : paramsObj;
        int slot = 0;
        for (const auto &kv : src->obj) {
            if (slot >= UserDspWasm::kNumParams) break;
            if (kv.second.type != JsonVal::Obj) continue;
            auto &pm = params[slot];
            std::string nm = kv.first;
            if (const JsonVal *d = kv.second.get("display"); d && d->type == JsonVal::Str && !d->str.empty()) {
                nm = d->str;
            }
            setParamName(pm, nm);
            pm.min = 0.0f;
            pm.max = 1.0f;
            if (const JsonVal *v = kv.second.get("min"); v && v->type == JsonVal::Num) pm.min = (float)v->num;
            if (const JsonVal *v = kv.second.get("max"); v && v->type == JsonVal::Num) pm.max = (float)v->num;
            if (const JsonVal *v = kv.second.get("default"); v && v->type == JsonVal::Num) pm.def = (float)v->num;
            else pm.def = 0.5f * (pm.min + pm.max);
            if (const uint32_t hv = parseHashVal(kv.second.get("hash")); hv != 0) pm.hvHash = hv;
            pm.idx = slot;
            pm.hasMeta = true;
            slot++;
        }
    }
}

// ---- Zero-Alloc Host Fast-Math & Runtime Imports for wasm3 ----

#define DEF_F32_UNARY(NAME, FN) \
    m3ApiRawFunction(host_##NAME) { \
        m3ApiReturnType(float); \
        m3ApiGetArg(float, x); \
        m3ApiReturn(FN(x)); \
    }

#define DEF_F32_BINARY(NAME, FN) \
    m3ApiRawFunction(host_##NAME) { \
        m3ApiReturnType(float); \
        m3ApiGetArg(float, a); \
        m3ApiGetArg(float, b); \
        m3ApiReturn(FN(a, b)); \
    }

#define DEF_F64_UNARY(NAME, FN) \
    m3ApiRawFunction(host_f64_##NAME) { \
        m3ApiReturnType(double); \
        m3ApiGetArg(double, x); \
        m3ApiReturn(FN(x)); \
    }

#define DEF_F64_BINARY(NAME, FN) \
    m3ApiRawFunction(host_f64_##NAME) { \
        m3ApiReturnType(double); \
        m3ApiGetArg(double, a); \
        m3ApiGetArg(double, b); \
        m3ApiReturn(FN(a, b)); \
    }

DEF_F32_UNARY(sinf, std::sinf)
DEF_F32_UNARY(cosf, std::cosf)
DEF_F32_UNARY(tanf, std::tanf)
DEF_F32_UNARY(asinf, std::asinf)
DEF_F32_UNARY(acosf, std::acosf)
DEF_F32_UNARY(atanf, std::atanf)
DEF_F32_UNARY(sinhf, std::sinhf)
DEF_F32_UNARY(coshf, std::coshf)
DEF_F32_UNARY(tanhf, std::tanhf)
DEF_F32_UNARY(expf, std::expf)
DEF_F32_UNARY(exp2f, std::exp2f)
DEF_F32_UNARY(logf, std::logf)
DEF_F32_UNARY(log2f, std::log2f)
DEF_F32_UNARY(log10f, std::log10f)
DEF_F32_UNARY(floorf, std::floorf)
DEF_F32_UNARY(ceilf, std::ceilf)
DEF_F32_UNARY(roundf, std::roundf)
DEF_F32_UNARY(truncf, std::truncf)
DEF_F32_UNARY(fabsf, std::fabsf)
DEF_F32_UNARY(sqrtf, std::sqrtf)

DEF_F32_BINARY(atan2f, std::atan2f)
DEF_F32_BINARY(powf, std::powf)
DEF_F32_BINARY(fmodf, std::fmodf)
DEF_F32_BINARY(fminf, std::fminf)
DEF_F32_BINARY(fmaxf, std::fmaxf)

DEF_F64_UNARY(sin, std::sin)
DEF_F64_UNARY(cos, std::cos)
DEF_F64_UNARY(tan, std::tan)
DEF_F64_UNARY(asin, std::asin)
DEF_F64_UNARY(acos, std::acos)
DEF_F64_UNARY(atan, std::atan)
DEF_F64_UNARY(sinh, std::sinh)
DEF_F64_UNARY(cosh, std::cosh)
DEF_F64_UNARY(tanh, std::tanh)
DEF_F64_UNARY(exp, std::exp)
DEF_F64_UNARY(exp2, std::exp2)
DEF_F64_UNARY(log, std::log)
DEF_F64_UNARY(log2, std::log2)
DEF_F64_UNARY(log10, std::log10)
DEF_F64_UNARY(floor, std::floor)
DEF_F64_UNARY(ceil, std::ceil)
DEF_F64_UNARY(round, std::round)
DEF_F64_UNARY(trunc, std::trunc)
DEF_F64_UNARY(fabs, std::fabs)
DEF_F64_UNARY(sqrt, std::sqrt)

DEF_F64_BINARY(atan2, std::atan2)
DEF_F64_BINARY(pow, std::pow)
DEF_F64_BINARY(fmod, std::fmod)
DEF_F64_BINARY(fmin, std::fmin)
DEF_F64_BINARY(fmax, std::fmax)

m3ApiRawFunction(host_emscripten_notify_memory_growth)
{
    m3ApiGetArg(int32_t, memIdx);
    (void)memIdx;
    m3ApiSuccess();
}

m3ApiRawFunction(host_abort)
{
    m3ApiTrap(m3Err_trapAbort);
}

void linkOptional(M3Module *mod, const char *moduleName, const char *fnName, const char *sig, M3RawCall fn)
{
    const M3Result r = m3_LinkRawFunction(mod, moduleName, fnName, sig, fn);
    (void)r; // Ignore m3Err_functionLookupFailed for unused imports
}

void linkHostImports(M3Module *mod)
{
    if (!mod || mod->numFuncImports == 0) return;

    struct Entry {
        const char *name;
        const char *sig;
        M3RawCall fn;
    };

    static const Entry kEnvEntries[] = {
        // f32 unary
        {"sinf", "f(f)", host_sinf},
        {"cosf", "f(f)", host_cosf},
        {"tanf", "f(f)", host_tanf},
        {"asinf", "f(f)", host_asinf},
        {"acosf", "f(f)", host_acosf},
        {"atanf", "f(f)", host_atanf},
        {"sinhf", "f(f)", host_sinhf},
        {"coshf", "f(f)", host_coshf},
        {"tanhf", "f(f)", host_tanhf},
        {"expf", "f(f)", host_expf},
        {"exp2f", "f(f)", host_exp2f},
        {"logf", "f(f)", host_logf},
        {"log2f", "f(f)", host_log2f},
        {"log10f", "f(f)", host_log10f},
        {"floorf", "f(f)", host_floorf},
        {"ceilf", "f(f)", host_ceilf},
        {"roundf", "f(f)", host_roundf},
        {"truncf", "f(f)", host_truncf},
        {"fabsf", "f(f)", host_fabsf},
        {"sqrtf", "f(f)", host_sqrtf},
        // f32 binary
        {"atan2f", "f(ff)", host_atan2f},
        {"powf", "f(ff)", host_powf},
        {"fmodf", "f(ff)", host_fmodf},
        {"fminf", "f(ff)", host_fminf},
        {"fmaxf", "f(ff)", host_fmaxf},
        // f64 unary
        {"sin", "F(F)", host_f64_sin},
        {"cos", "F(F)", host_f64_cos},
        {"tan", "F(F)", host_f64_tan},
        {"asin", "F(F)", host_f64_asin},
        {"acos", "F(F)", host_f64_acos},
        {"atan", "F(F)", host_f64_atan},
        {"sinh", "F(F)", host_f64_sinh},
        {"cosh", "F(F)", host_f64_cosh},
        {"tanh", "F(F)", host_f64_tanh},
        {"exp", "F(F)", host_f64_exp},
        {"exp2", "F(F)", host_f64_exp2},
        {"log", "F(F)", host_f64_log},
        {"log2", "F(F)", host_f64_log2},
        {"log10", "F(F)", host_f64_log10},
        {"floor", "F(F)", host_f64_floor},
        {"ceil", "F(F)", host_f64_ceil},
        {"round", "F(F)", host_f64_round},
        {"trunc", "F(F)", host_f64_trunc},
        {"fabs", "F(F)", host_f64_fabs},
        {"sqrt", "F(F)", host_f64_sqrt},
        // f64 binary
        {"atan2", "F(FF)", host_f64_atan2},
        {"pow", "F(FF)", host_f64_pow},
        {"fmod", "F(FF)", host_f64_fmod},
        {"fmin", "F(FF)", host_f64_fmin},
        {"fmax", "F(FF)", host_f64_fmax},
        // Emscripten / runtime stubs
        {"emscripten_notify_memory_growth", "v(i)", host_emscripten_notify_memory_growth},
        {"abort", nullptr, host_abort},
        {"_abort", nullptr, host_abort},
        {"__assert_fail", nullptr, host_abort},
    };

    for (const auto &e : kEnvEntries) {
        linkOptional(mod, "env", e.name, e.sig, e.fn);
        if (e.name[0] != '_') {
            char uName[64];
            std::snprintf(uName, sizeof(uName), "_%s", e.name);
            linkOptional(mod, "env", uName, e.sig, e.fn);
        }
    }
    // Also link Math.* in case a Faust wasm build imports from "Math"
    for (const auto &e : kEnvEntries) {
        if (e.sig && e.sig[0] != 'v') {
            linkOptional(mod, "Math", e.name, e.sig, e.fn);
        }
    }
    linkOptional(mod, "Math", "abs", "F(F)", host_f64_fabs);
    linkOptional(mod, "Math", "min", "F(FF)", host_f64_fmin);
    linkOptional(mod, "Math", "max", "F(FF)", host_f64_fmax);
}

M3Function *findHvConstructor(M3Module *mod)
{
    if (!mod) return nullptr;
    for (u32 i = 0; i < mod->numFunctions; ++i) {
        M3Function *f = &mod->functions[i];
        if (f->import.moduleUtf8 || f->import.fieldUtf8) continue;
        for (int j = 0; j < f->numNames; ++j) {
            const char *nm = f->names[j];
            if (!nm) continue;
            if (std::strcmp(nm, "hv_new") == 0) return f;
            if (std::strncmp(nm, "hv_", 3) == 0 && endsWith(nm, "_new") && !endsWith(nm, "_new_with_options")) {
                return f;
            }
        }
    }
    return nullptr;
}

uint32_t computeHvHash(M3Runtime *rt, M3Function *fnHash, uint32_t scratchOff, const char *str)
{
    if (!rt || !fnHash || !str || !str[0]) return 0;
    uint32_t memBytes = 0;
    uint8_t *mem = m3_GetMemory(rt, &memBytes, 0);
    const size_t len = std::strlen(str);
    if (!mem || scratchOff + len + 1 > memBytes) return 0;
    std::memcpy(mem + scratchOff, str, len + 1);
    uint32_t ptrArg = scratchOff;
    const void *args[1] = {&ptrArg};
    if (m3_Call(fnHash, 1, args) != nullptr) return 0;
    uint32_t res = 0;
    const void *rets[1] = {&res};
    if (m3_GetResults(fnHash, 1, rets) != nullptr) return 0;
    return res;
}

float midiNoteToHz(uint8_t note, float bendSemis)
{
    return 440.0f * std::pow(2.0f, (((float)note + bendSemis) - 69.0f) / 12.0f);
}

bool callFaustSetParam(M3Function *fn, bool isF64, uint32_t dspOff, int idx, float val)
{
    if (!fn || idx < 0) return true;
    uint32_t iArg = (uint32_t)idx;
    if (isF64) {
        double dVal = (double)val;
        const void *args[3] = {&dspOff, &iArg, &dVal};
        return m3_Call(fn, 3, args) == nullptr;
    } else {
        float fVal = val;
        const void *args[3] = {&dspOff, &iArg, &fVal};
        return m3_Call(fn, 3, args) == nullptr;
    }
}

float softClipTanh(float x)
{
    const float ax = std::fabs(x);
    if (ax <= 0.85f) return x;
    const float s = 0.85f + 0.15f * std::tanh((ax - 0.85f) / 0.15f);
    return x < 0.0f ? -s : s;
}

} // namespace

UserDspWasm::Instance::~Instance()
{
    if (rt) {
        m3_FreeRuntime(rt);
        rt = nullptr;
    }
    if (env) {
        m3_FreeEnvironment(env);
        env = nullptr;
    }
}

UserDspWasm::UserDspWasm()
{
    for (int i = 0; i < kNumParams; i++) {
        params_[i].store(i == 2 ? 1.0f : 0.5f, std::memory_order_relaxed);
        paramDirty_[i].store(false, std::memory_order_relaxed);
        paramCcOverride_[i].store(-2, std::memory_order_relaxed);
    }
}

UserDspWasm::~UserDspWasm()
{
    unload();
}

bool UserDspWasm::loadFile(const char *path, char *err, uint32_t errCap)
{
    if (!path || !path[0]) {
        writeErr(err, errCap, "empty wasm path");
        return false;
    }
    FILE *fp = std::fopen(path, "rb");
    if (!fp) {
        writeErr(err, errCap, "cannot open wasm file");
        return false;
    }
    std::fseek(fp, 0, SEEK_END);
    const long sz = std::ftell(fp);
    std::fseek(fp, 0, SEEK_SET);
    if (sz <= 0 || (uint64_t)sz > kMaxFileBytes) {
        std::fclose(fp);
        writeErr(err, errCap, "wasm file empty or exceeds 8 MiB");
        return false;
    }
    std::vector<uint8_t> buf((size_t)sz);
    const size_t rd = std::fread(buf.data(), 1, buf.size(), fp);
    std::fclose(fp);
    if (rd != buf.size()) {
        writeErr(err, errCap, "short read on wasm file");
        return false;
    }

    // Optional companion .json sidecar (e.g. foo.wasm + foo.json for Faust/Heavy exports)
    std::string sidecarJson;
    std::string pStr(path);
    const size_t dot = pStr.rfind('.');
    if (dot != std::string::npos) {
        const std::string jsonPath = pStr.substr(0, dot) + ".json";
        if (FILE *jfp = std::fopen(jsonPath.c_str(), "rb")) {
            std::fseek(jfp, 0, SEEK_END);
            const long jsz = std::ftell(jfp);
            std::fseek(jfp, 0, SEEK_SET);
            if (jsz > 0 && jsz <= 512 * 1024) {
                sidecarJson.resize((size_t)jsz);
                if (std::fread(sidecarJson.data(), 1, (size_t)jsz, jfp) != (size_t)jsz) {
                    sidecarJson.clear();
                }
            }
            std::fclose(jfp);
        }
    }

    const char *slashFwd = std::strrchr(path, '/');
    const char *slashBack = std::strrchr(path, '\\');
    const char *slash = slashFwd > slashBack ? slashFwd : slashBack;
    const char *lbl = slash ? slash + 1 : path;
    return instantiate(std::move(buf), lbl, sidecarJson.empty() ? nullptr : sidecarJson.c_str(), err, errCap);
}

bool UserDspWasm::loadBytes(const uint8_t *bytes, uint32_t len, const char *label, char *err, uint32_t errCap)
{
    return loadBytes(bytes, len, label, nullptr, err, errCap);
}

bool UserDspWasm::loadBytes(const uint8_t *bytes, uint32_t len, const char *label, const char *metaJson, char *err, uint32_t errCap)
{
    if (!bytes || len < 8 || len > kMaxFileBytes) {
        writeErr(err, errCap, "invalid wasm buffer size");
        return false;
    }
    std::vector<uint8_t> buf(bytes, bytes + len);
    return instantiate(std::move(buf), label ? label : "memory.wasm", metaJson, err, errCap);
}

bool UserDspWasm::instantiate(std::vector<uint8_t> &&bytes, const char *label, const char *metaJson, char *err, uint32_t errCap)
{
    auto *next = new Instance();
    next->wasmBytes = std::move(bytes);
    next->hash = fnv1a32(next->wasmBytes.data(), next->wasmBytes.size());
    next->label = label ? label : "user.wasm";

    // Parse embedded ".felucca_meta" custom section and/or caller-supplied metaJson
    FaustUiBind faustBind;
    const std::string embeddedMeta = extractFeluccaMetaSection(next->wasmBytes.data(), next->wasmBytes.size());
    if (!embeddedMeta.empty()) {
        applyMetaJson(embeddedMeta, next->metaName, next->metaDspSize, next->paramMeta, faustBind);
    }
    if (metaJson && metaJson[0]) {
        applyMetaJson(std::string(metaJson), next->metaName, next->metaDspSize, next->paramMeta, faustBind);
    }
    next->faustFreqIdx = faustBind.freqIdx;
    next->faustFreqMin = faustBind.freqMin;
    next->faustFreqMax = faustBind.freqMax;
    next->faustGainIdx = faustBind.gainIdx;
    next->faustGainMin = faustBind.gainMin;
    next->faustGainMax = faustBind.gainMax;
    next->faustGateIdx = faustBind.gateIdx;
    next->faustChanPressIdx = faustBind.chanPressIdx;
    next->faustChanPressMin = faustBind.chanPressMin;
    next->faustChanPressMax = faustBind.chanPressMax;
    next->faustPolyPressIdx = faustBind.polyPressIdx;
    next->faustPolyPressMin = faustBind.polyPressMin;
    next->faustPolyPressMax = faustBind.polyPressMax;
    next->faustClockIdx = faustBind.clockIdx;
    next->faustClockMin = faustBind.clockMin;
    next->faustClockMax = faustBind.clockMax;
    next->faustBpmIdx = faustBind.bpmIdx;
    next->faustBpmMin = faustBind.bpmMin;
    next->faustBpmMax = faustBind.bpmMax;
    next->faustTransportIdx = faustBind.transportIdx;
    next->faustTransportMin = faustBind.transportMin;
    next->faustTransportMax = faustBind.transportMax;

    next->env = m3_NewEnvironment();
    if (!next->env) {
        delete next;
        writeErr(err, errCap, "m3_NewEnvironment failed");
        return false;
    }
    next->rt = m3_NewRuntime(next->env, kRuntimeStackBytes, nullptr);
    if (!next->rt) {
        delete next;
        writeErr(err, errCap, "m3_NewRuntime failed");
        return false;
    }

    M3Module *mod = nullptr;
    M3Result res = m3_ParseModule(next->env, &mod, next->wasmBytes.data(), (uint32_t)next->wasmBytes.size());
    if (res) {
        writeErr(err, errCap, res);
        delete next;
        return false;
    }
    res = m3_LoadModule(next->rt, mod);
    if (res) {
        m3_FreeModule(mod);
        writeErr(err, errCap, res);
        delete next;
        return false;
    }
    next->mod = mod;

    // Link host fast-math & Emscripten stubs after m3_LoadModule (requires mod->runtime) and before CompileModule
    linkHostImports(mod);

    res = m3_CompileModule(mod);
    if (res) {
        writeErr(err, errCap, res);
        delete next;
        return false;
    }

    // ---- Triple ABI Auto-Detection ----
    // 1) ABI_FELUCCA
    M3Function *flInit = nullptr, *flSetParam = nullptr, *flProc = nullptr;
    if (m3_FindFunction(&flInit, next->rt, "fl_dsp_init") == nullptr &&
        m3_FindFunction(&flSetParam, next->rt, "fl_dsp_set_param") == nullptr &&
        m3_FindFunction(&flProc, next->rt, "fl_dsp_process") == nullptr) {
        const M3ValueType initArgs[1] = {c_m3Type_i32};
        const M3ValueType paramArgs[2] = {c_m3Type_i32, c_m3Type_f32};
        const M3ValueType procArgs[5] = {c_m3Type_i32, c_m3Type_i32, c_m3Type_i32, c_m3Type_i32, c_m3Type_i32};
        if (!checkSignature(flInit, 1, initArgs, 0) ||
            !checkSignature(flSetParam, 2, paramArgs, 0) ||
            !checkSignature(flProc, 5, procArgs, 0)) {
            writeErr(err, errCap, "ABI signature mismatch on fl_dsp_* exports");
            delete next;
            return false;
        }
        next->abi = kAbiFelucca;
        next->fnInit = flInit;
        next->fnSetParam = flSetParam;
        next->fnProcess = flProc;

        M3Function *flMidi = nullptr;
        const M3ValueType midiArgs[3] = {c_m3Type_i32, c_m3Type_i32, c_m3Type_i32};
        if (m3_FindFunction(&flMidi, next->rt, "fl_dsp_midi") == nullptr &&
            checkSignature(flMidi, 3, midiArgs, 0)) {
            next->fnMidi = flMidi;
        }
        M3Function *flTransport = nullptr;
        const M3ValueType trArgs[3] = {c_m3Type_f32, c_m3Type_i32, c_m3Type_f32};
        if (m3_FindFunction(&flTransport, next->rt, "fl_dsp_transport") == nullptr &&
            checkSignature(flTransport, 3, trArgs, 0)) {
            next->fnTransport = flTransport;
        }
    } else if (M3Function *hvNew = [&]() -> M3Function * {
                   M3Function *f = nullptr;
                   if (m3_FindFunction(&f, next->rt, "hv_new") == nullptr && f) return f;
                   return findHvConstructor(mod);
               }()) {
        // 2) ABI_HVCC_HEAVY
        M3Function *hvProc = nullptr;
        bool isInline = false;
        if (m3_FindFunction(&hvProc, next->rt, "hv_process") != nullptr) {
            if (m3_FindFunction(&hvProc, next->rt, "hv_processInline") == nullptr) {
                isInline = true;
            }
        }
        if (!hvProc) {
            writeErr(err, errCap, "Heavy module missing hv_process / hv_processInline");
            delete next;
            return false;
        }
        const bool newSigOk =
            m3_GetArgCount(hvNew) == 1 && m3_GetRetCount(hvNew) == 1 &&
            m3_GetRetType(hvNew, 0) == c_m3Type_i32 &&
            (m3_GetArgType(hvNew, 0) == c_m3Type_f64 ||
             m3_GetArgType(hvNew, 0) == c_m3Type_f32 ||
             m3_GetArgType(hvNew, 0) == c_m3Type_i32);
        const M3ValueType hvProcArgs[4] = {c_m3Type_i32, c_m3Type_i32, c_m3Type_i32, c_m3Type_i32};
        const uint32_t procRets = m3_GetRetCount(hvProc);
        const bool procSigOk =
            (procRets == 0 || (procRets == 1 && m3_GetRetType(hvProc, 0) == c_m3Type_i32)) &&
            checkSignature(hvProc, 4, hvProcArgs, procRets);
        if (!newSigOk || !procSigOk) {
            writeErr(err, errCap, "ABI signature mismatch on Heavy hv_* exports");
            delete next;
            return false;
        }
        next->abi = kAbiHvccHeavy;
        next->fnHvNew = hvNew;
        next->fnHvProcess = hvProc;
        next->hvProcessInline = isInline;
        next->hvProcessHasRet = (procRets == 1);

        M3Function *fn = nullptr;
        const M3ValueType s2hArgs[1] = {c_m3Type_i32};
        if (m3_FindFunction(&fn, next->rt, "hv_stringToHash") == nullptr &&
            checkSignature(fn, 1, s2hArgs, 1) && m3_GetRetType(fn, 0) == c_m3Type_i32) {
            next->fnHvStringToHash = fn;
        }
        fn = nullptr;
        const M3ValueType sfArgs[3] = {c_m3Type_i32, c_m3Type_i32, c_m3Type_f32};
        if (m3_FindFunction(&fn, next->rt, "hv_sendFloatToReceiver") == nullptr &&
            checkSignature(fn, 3, sfArgs, 0)) {
            next->fnHvSendFloat = fn;
        }
        fn = nullptr;
        const M3ValueType sbArgs[2] = {c_m3Type_i32, c_m3Type_i32};
        if (m3_FindFunction(&fn, next->rt, "hv_sendBangToReceiver") == nullptr &&
            checkSignature(fn, 2, sbArgs, 0)) {
            next->fnHvSendBang = fn;
        }
        fn = nullptr;
        if (m3_FindFunction(&fn, next->rt, "hv_sendMessageToReceiverV") == nullptr &&
            m3_GetArgCount(fn) == 5 && m3_GetRetCount(fn) <= 1 &&
            m3_GetArgType(fn, 0) == c_m3Type_i32 && m3_GetArgType(fn, 1) == c_m3Type_i32 &&
            (m3_GetArgType(fn, 2) == c_m3Type_f64 || m3_GetArgType(fn, 2) == c_m3Type_f32) &&
            m3_GetArgType(fn, 3) == c_m3Type_i32 && m3_GetArgType(fn, 4) == c_m3Type_i32) {
            next->fnHvSendMsgV = fn;
            next->hvMsgVTsF64 = (m3_GetArgType(fn, 2) == c_m3Type_f64);
        }
        fn = nullptr;
        if (m3_FindFunction(&fn, next->rt, "hv_sendMessageToReceiverFF") == nullptr &&
            m3_GetArgCount(fn) == 5 && m3_GetRetCount(fn) <= 1 &&
            m3_GetArgType(fn, 0) == c_m3Type_i32 && m3_GetArgType(fn, 1) == c_m3Type_i32 &&
            (m3_GetArgType(fn, 2) == c_m3Type_f64 || m3_GetArgType(fn, 2) == c_m3Type_f32) &&
            m3_GetArgType(fn, 3) == c_m3Type_f32 && m3_GetArgType(fn, 4) == c_m3Type_f32) {
            next->fnHvSendMsgFF = fn;
            next->hvMsgFFTsF64 = (m3_GetArgType(fn, 2) == c_m3Type_f64);
        }
        fn = nullptr;
        if (m3_FindFunction(&fn, next->rt, "hv_sendMessageToReceiverFFF") == nullptr &&
            m3_GetArgCount(fn) == 6 && m3_GetRetCount(fn) <= 1 &&
            m3_GetArgType(fn, 0) == c_m3Type_i32 && m3_GetArgType(fn, 1) == c_m3Type_i32 &&
            (m3_GetArgType(fn, 2) == c_m3Type_f64 || m3_GetArgType(fn, 2) == c_m3Type_f32) &&
            m3_GetArgType(fn, 3) == c_m3Type_f32 && m3_GetArgType(fn, 4) == c_m3Type_f32 &&
            m3_GetArgType(fn, 5) == c_m3Type_f32) {
            next->fnHvSendMsgFFF = fn;
            next->hvMsgFFFTsF64 = (m3_GetArgType(fn, 2) == c_m3Type_f64);
        }
        fn = nullptr;
        const M3ValueType chArgs[1] = {c_m3Type_i32};
        if (m3_FindFunction(&fn, next->rt, "hv_getNumInputChannels") == nullptr &&
            checkSignature(fn, 1, chArgs, 1) && m3_GetRetType(fn, 0) == c_m3Type_i32) {
            next->fnHvNumIn = fn;
        }
        fn = nullptr;
        if (m3_FindFunction(&fn, next->rt, "hv_getNumOutputChannels") == nullptr &&
            checkSignature(fn, 1, chArgs, 1) && m3_GetRetType(fn, 0) == c_m3Type_i32) {
            next->fnHvNumOut = fn;
        }
    } else {
        // 3) ABI_FAUST_WASM
        M3Function *fInit = nullptr, *fCompute = nullptr, *fSetParam = nullptr;
        if (m3_FindFunction(&fInit, next->rt, "init") != nullptr) {
            (void)m3_FindFunction(&fInit, next->rt, "instanceInit");
        }
        (void)m3_FindFunction(&fCompute, next->rt, "compute");
        (void)m3_FindFunction(&fSetParam, next->rt, "setParamValue");

        const M3ValueType fInitArgs[2] = {c_m3Type_i32, c_m3Type_i32};
        const M3ValueType fCompArgs[4] = {c_m3Type_i32, c_m3Type_i32, c_m3Type_i32, c_m3Type_i32};
        const bool fSetOk =
            fSetParam && m3_GetArgCount(fSetParam) == 3 && m3_GetRetCount(fSetParam) == 0 &&
            m3_GetArgType(fSetParam, 0) == c_m3Type_i32 &&
            m3_GetArgType(fSetParam, 1) == c_m3Type_i32 &&
            (m3_GetArgType(fSetParam, 2) == c_m3Type_f32 || m3_GetArgType(fSetParam, 2) == c_m3Type_f64);

        if (!fInit || !fCompute || !fSetParam ||
            !checkSignature(fInit, 2, fInitArgs, 0) ||
            !checkSignature(fCompute, 4, fCompArgs, 0) ||
            !fSetOk) {
            writeErr(err, errCap, "missing required ABI exports (fl_dsp_*, hv_*, or faust wasm)");
            delete next;
            return false;
        }
        next->abi = kAbiFaustWasm;
        next->fnFaustInit = fInit;
        next->fnFaustCompute = fCompute;
        next->fnFaustSetParam = fSetParam;
        next->faustParamF64 = (m3_GetArgType(fSetParam, 2) == c_m3Type_f64);

        M3Function *fn = nullptr;
        const M3ValueType cInitArgs[1] = {c_m3Type_i32};
        if (m3_FindFunction(&fn, next->rt, "classInit") == nullptr && checkSignature(fn, 1, cInitArgs, 0)) {
            next->fnFaustClassInit = fn;
        }
        fn = nullptr;
        if (m3_FindFunction(&fn, next->rt, "getNumInputs") == nullptr &&
            checkSignature(fn, 1, cInitArgs, 1) && m3_GetRetType(fn, 0) == c_m3Type_i32) {
            next->fnFaustGetNumIn = fn;
        }
        fn = nullptr;
        if (m3_FindFunction(&fn, next->rt, "getNumOutputs") == nullptr &&
            checkSignature(fn, 1, cInitArgs, 1) && m3_GetRetType(fn, 0) == c_m3Type_i32) {
            next->fnFaustGetNumOut = fn;
        }
        fn = nullptr;
        if (m3_FindFunction(&fn, next->rt, "getSize") == nullptr &&
            m3_GetArgCount(fn) == 0 && m3_GetRetCount(fn) == 1 && m3_GetRetType(fn, 0) == c_m3Type_i32) {
            next->fnFaustGetSize = fn;
        }
    }

    uint32_t memBytes = 0;
    uint8_t *mem = m3_GetMemory(next->rt, &memBytes, 0);
    const uint32_t stride = kMaxBlockFrames * (uint32_t)sizeof(float); // 2048 B
    const uint32_t scratchTotal = 5u * stride + 64u + 64u + 512u;     // 10880 B
    if (!mem || memBytes < scratchTotal + 2048u) {
        writeErr(err, errCap, "exported linear memory missing or too small");
        delete next;
        return false;
    }

    uint32_t scratchBase = memBytes - scratchTotal;
    if (next->abi == kAbiFelucca) {
        M3Function *fnAlloc = nullptr;
        if (m3_FindFunction(&fnAlloc, next->rt, "fl_dsp_alloc") == nullptr && fnAlloc != nullptr) {
            const M3ValueType allocArg[1] = {c_m3Type_i32};
            if (checkSignature(fnAlloc, 1, allocArg, 1) && m3_GetRetType(fnAlloc, 0) == c_m3Type_i32) {
                uint32_t req = scratchTotal;
                const void *args[1] = {&req};
                if (m3_Call(fnAlloc, 1, args) == nullptr) {
                    uint32_t ptr = 0;
                    const void *rets[1] = {&ptr};
                    if (m3_GetResults(fnAlloc, 1, rets) == nullptr &&
                        ptr >= 64u && (ptr & 7u) == 0u &&
                        (uint64_t)ptr + (uint64_t)scratchTotal <= (uint64_t)memBytes) {
                        scratchBase = ptr;
                    }
                }
            }
        } else if (M3Global *hb = m3_FindGlobal(mod, "__heap_base")) {
            M3TaggedValue tv{};
            if (m3_GetGlobal(hb, &tv) == nullptr && tv.type == c_m3Type_i32) {
                const uint32_t aligned = ((uint32_t)tv.value.i32 + 15u) & ~15u;
                if (aligned >= 64u &&
                    (uint64_t)aligned + (uint64_t)scratchTotal <= (uint64_t)memBytes) {
                    scratchBase = aligned;
                }
            }
        }
    } else if (next->abi == kAbiFaustWasm) {
        uint32_t dspSize = next->metaDspSize > 0 ? next->metaDspSize : 4096u;
        if (next->fnFaustGetSize) {
            if (m3_Call(next->fnFaustGetSize, 0, nullptr) == nullptr) {
                uint32_t szRet = 0;
                const void *rets[1] = {&szRet};
                if (m3_GetResults(next->fnFaustGetSize, 1, rets) == nullptr && szRet > 0) {
                    dspSize = szRet;
                }
            }
        }
        if (dspSize == 0u || dspSize > (16u * 1024u * 1024u)) {
            writeErr(err, errCap, "invalid Faust DSP size");
            delete next;
            return false;
        }
        dspSize = (dspSize + 15u) & ~15u;
        next->faustDspSize = dspSize;

        uint32_t voiceBase = 4096u;
        if (M3Global *hb = m3_FindGlobal(mod, "__heap_base")) {
            M3TaggedValue tv{};
            if (m3_GetGlobal(hb, &tv) == nullptr && tv.type == c_m3Type_i32 && tv.value.i32 >= 64) {
                voiceBase = (tv.value.i32 + 15u) & ~15u;
            }
        }

        const bool polyCapable = !faustBind.faustFixedZeroBase &&
                                 (next->faustFreqIdx >= 0 || next->faustGateIdx >= 0);
        next->faustPolyCapable = polyCapable;
        if (faustBind.faustFixedZeroBase) {
            voiceBase = 0u;
        }
        constexpr uint64_t kMaxSandboxBytes = 64ull * 1024ull * 1024ull;
        int allocVoices = polyCapable ? kMaxPolyVoices : 1;
        uint64_t needBytes64 = (uint64_t)voiceBase + (uint64_t)allocVoices * (uint64_t)dspSize + (uint64_t)scratchTotal;
        if (needBytes64 > kMaxSandboxBytes) {
            while (allocVoices > 1 &&
                   (uint64_t)voiceBase + (uint64_t)allocVoices * (uint64_t)dspSize + (uint64_t)scratchTotal > kMaxSandboxBytes) {
                allocVoices--;
            }
            needBytes64 = (uint64_t)voiceBase + (uint64_t)allocVoices * (uint64_t)dspSize + (uint64_t)scratchTotal;
        }
        if (needBytes64 > kMaxSandboxBytes) {
            writeErr(err, errCap, "Faust DSP exceeds 64 MiB sandbox limit");
            delete next;
            return false;
        }
        if (needBytes64 > (uint64_t)memBytes) {
            const uint32_t needPages = (uint32_t)((needBytes64 + d_m3MemPageSize - 1ull) / d_m3MemPageSize);
            if (needPages <= 1024u && ResizeMemory(next->rt, needPages) == nullptr) {
                mem = m3_GetMemory(next->rt, &memBytes, 0);
            }
        }
        while (allocVoices > 1 &&
               (uint64_t)voiceBase + (uint64_t)allocVoices * (uint64_t)dspSize + (uint64_t)scratchTotal > (uint64_t)memBytes) {
            allocVoices--;
        }
        if ((uint64_t)voiceBase + (uint64_t)allocVoices * (uint64_t)dspSize + (uint64_t)scratchTotal > (uint64_t)memBytes) {
            if (mod->numDataSegments == 0 &&
                (uint64_t)allocVoices * (uint64_t)dspSize + (uint64_t)scratchTotal <= (uint64_t)memBytes) {
                voiceBase = 0;
            } else {
                writeErr(err, errCap, "insufficient wasm linear memory for Faust DSP");
                delete next;
                return false;
            }
        }
        next->allocatedVoices = allocVoices;
        next->effectiveVoices = polyCapable
            ? std::clamp(polyVoices_.load(std::memory_order_relaxed), 1, allocVoices)
            : 1;
        for (int v = 0; v < allocVoices; v++) {
            uint64_t voff = (uint64_t)voiceBase + (uint64_t)v * (uint64_t)dspSize;
            if (voff + (uint64_t)dspSize > (uint64_t)memBytes) {
                writeErr(err, errCap, "Faust voice offset out of bounds");
                delete next;
                return false;
            }
            next->faustVoiceOff[v] = (uint32_t)voff;
            std::memset(mem + next->faustVoiceOff[v], 0, dspSize);
        }
        scratchBase = (uint32_t)((uint64_t)voiceBase + (uint64_t)allocVoices * (uint64_t)dspSize);
    }

    for (int ch = 0; ch < 16; ch++) {
        next->rpnMsb[ch] = 0x7Fu;
        next->rpnLsb[ch] = 0x7Fu;
        next->channelBendRangeSemis[ch] = (ch == 0) ? 2.0f : 48.0f;
        next->rpnBendRangeSet[ch] = false;
        next->channelSustainDown[ch] = false;
        next->channelAftertouch01[ch] = 0.0f;
        for (int c = 0; c < 128; c++) {
            next->channelCc01[ch][c] = -1.0f;
        }
    }

    next->inLOff = scratchBase;
    next->inROff = scratchBase + stride;
    next->outLOff = scratchBase + stride * 2u;
    next->outROff = scratchBase + stride * 3u;
    next->extraBufOff = scratchBase + stride * 4u;
    next->inPtrsOff = scratchBase + stride * 5u;
    next->outPtrsOff = next->inPtrsOff + 64u;
    next->scratchOff = next->outPtrsOff + 64u;

    for (int i = 0; i < kNumParams; i++) {
        paramCcOverride_[i].store(-2, std::memory_order_relaxed);
        if (next->paramMeta[i].hasMeta) {
            const auto &pm = next->paramMeta[i];
            float v01 = (pm.max > pm.min) ? (pm.def - pm.min) / (pm.max - pm.min) : pm.def;
            params_[i].store(std::clamp(v01, 0.0f, 1.0f), std::memory_order_relaxed);
            paramDirty_[i].store(false, std::memory_order_relaxed);
        }
    }

    const int sr = sr_.load(std::memory_order_relaxed);
    Instance *old = nullptr;
    {
        std::lock_guard<std::mutex> lk(mu_);
        if (!applyInitAndParamsLocked(*next, sr)) {
            writeErr(err, errCap, lastError_.empty() ? "dsp init failed" : lastError_.c_str());
            delete next;
            return false;
        }
        old = inst_;
        inst_ = next;
        abi_.store(next->abi, std::memory_order_relaxed);
        moduleHash_.store(next->hash, std::memory_order_relaxed);
        trapped_.store(false, std::memory_order_relaxed);
        midiRxCount_.store(0, std::memory_order_relaxed);
        lastBlockUs_.store(0, std::memory_order_relaxed);
        maxBlockUs_.store(0, std::memory_order_relaxed);
        dcXL_ = dcYL_ = dcXR_ = dcYR_ = 0.0f;
        clearMidiQueue();
        lastError_.clear();
        loaded_.store(true, std::memory_order_release);
    }
    delete old;
    writeErr(err, errCap, "");
    return true;
}

bool UserDspWasm::setParamLocked(Instance &inst, int idx, float v01)
{
    if (idx < 0 || idx >= kNumParams) return true;
    v01 = std::clamp(v01, 0.0f, 1.0f);

    if (inst.abi == kAbiFelucca) {
        uint32_t idxArg = (uint32_t)idx;
        float valArg = v01;
        const void *pArgs[2] = {&idxArg, &valArg};
        M3Result r = m3_Call(inst.fnSetParam, 2, pArgs);
        if (r) {
            lastError_ = r;
            return false;
        }
        return true;
    }

    if (inst.abi == kAbiHvccHeavy) {
        if (!inst.fnHvSendFloat || inst.hvCtxOff == 0) return true;
        const auto &pm = inst.paramMeta[idx];
        if (!pm.hasMeta || pm.hvHash == 0) return true;
        const float mapped = (pm.max > pm.min) ? (pm.min + v01 * (pm.max - pm.min)) : v01;
        uint32_t ctxArg = inst.hvCtxOff;
        uint32_t hashArg = pm.hvHash;
        float valArg = mapped;
        const void *args[3] = {&ctxArg, &hashArg, &valArg};
        M3Result r = m3_Call(inst.fnHvSendFloat, 3, args);
        if (r) {
            lastError_ = r;
            return false;
        }
        return true;
    }

    if (inst.abi == kAbiFaustWasm) {
        const auto &pm = inst.paramMeta[idx];
        if (!pm.hasMeta || pm.idx < 0) return true;
        const float mapped = (pm.max > pm.min) ? (pm.min + v01 * (pm.max - pm.min)) : v01;
        for (int v = 0; v < inst.allocatedVoices; v++) {
            if (!callFaustSetParam(inst.fnFaustSetParam, inst.faustParamF64, inst.faustVoiceOff[v], pm.idx, mapped)) {
                lastError_ = "faust setParamValue trapped";
                return false;
            }
        }
        return true;
    }

    return true;
}

bool UserDspWasm::setParamVoiceRawLocked(Instance &inst, int voiceIdx, int faustIdx, float rawVal)
{
    if (inst.abi != kAbiFaustWasm || faustIdx < 0) return true;
    if (voiceIdx < 0 || voiceIdx >= inst.allocatedVoices) return true;
    if (!callFaustSetParam(inst.fnFaustSetParam, inst.faustParamF64, inst.faustVoiceOff[voiceIdx], faustIdx, rawVal)) {
        lastError_ = "faust setParamValue trapped";
        return false;
    }
    return true;
}

bool UserDspWasm::setParamVoiceLocked(Instance &inst, int voiceIdx, int idx, float v01)
{
    if (idx < 0 || idx >= kNumParams) return true;
    v01 = std::clamp(v01, 0.0f, 1.0f);
    if (inst.abi != kAbiFaustWasm) {
        return setParamLocked(inst, idx, v01);
    }
    const auto &pm = inst.paramMeta[idx];
    if (!pm.hasMeta || pm.idx < 0) return true;
    const float mapped = (pm.max > pm.min) ? (pm.min + v01 * (pm.max - pm.min)) : v01;
    return setParamVoiceRawLocked(inst, voiceIdx, pm.idx, mapped);
}

void UserDspWasm::syncPolyVoicesLocked(Instance &inst)
{
    const int target = inst.faustPolyCapable
        ? std::clamp(polyVoices_.load(std::memory_order_relaxed), 1, inst.allocatedVoices)
        : 1;
    if (target == inst.effectiveVoices) return;
    if (inst.abi == kAbiFaustWasm) {
        if (target < inst.effectiveVoices) {
            for (int v = target; v < inst.effectiveVoices; v++) {
                if (inst.voices[v].active || inst.voices[v].sustained) {
                    inst.voices[v].active = false;
                    inst.voices[v].sustained = false;
                    if (inst.faustGateIdx >= 0) {
                        (void)callFaustSetParam(
                            inst.fnFaustSetParam, inst.faustParamF64, inst.faustVoiceOff[v], inst.faustGateIdx, 0.0f);
                    }
                }
            }
        } else {
            for (int v = inst.effectiveVoices; v < target; v++) {
                inst.voices[v] = FaustVoice{};
                if (inst.faustGateIdx >= 0) {
                    (void)callFaustSetParam(
                        inst.fnFaustSetParam, inst.faustParamF64, inst.faustVoiceOff[v], inst.faustGateIdx, 0.0f);
                }
            }
        }
    }
    inst.effectiveVoices = target;
}

void UserDspWasm::applyTransportLocked(Instance &inst, bool force)
{
    const float bpm = std::clamp(transportBpm_.load(std::memory_order_relaxed), 20.0f, 300.0f);
    const bool playing = transportPlaying_.load(std::memory_order_relaxed);
    const float beatPos = std::max(0.0f, transportBeatPos_.load(std::memory_order_relaxed));

    if (inst.abi == kAbiFelucca) {
        if (inst.fnTransport) {
            float bArg = bpm;
            int32_t pArg = playing ? 1 : 0;
            float posArg = beatPos;
            const void *args[3] = {&bArg, &pArg, &posArg};
            (void)m3_Call(inst.fnTransport, 3, args);
        }
        inst.lastSentBpm = bpm;
        inst.lastSentPlaying = playing ? 1 : 0;
        return;
    }

    if (inst.abi == kAbiHvccHeavy) {
        if (!inst.fnHvSendFloat || inst.hvCtxOff == 0) return;
        if (inst.hvClockBpmHash != 0 && (force || std::fabs(bpm - inst.lastSentBpm) > 0.01f)) {
            uint32_t ctx = inst.hvCtxOff;
            uint32_t h = inst.hvClockBpmHash;
            float val = bpm;
            const void *args[3] = {&ctx, &h, &val};
            (void)m3_Call(inst.fnHvSendFloat, 3, args);
            inst.lastSentBpm = bpm;
        }
        if (inst.hvTransportPlayHash != 0 && (force || (playing ? 1 : 0) != inst.lastSentPlaying)) {
            uint32_t ctx = inst.hvCtxOff;
            uint32_t h = inst.hvTransportPlayHash;
            float val = playing ? 1.0f : 0.0f;
            const void *args[3] = {&ctx, &h, &val};
            (void)m3_Call(inst.fnHvSendFloat, 3, args);
            inst.lastSentPlaying = playing ? 1 : 0;
        }
        return;
    }

    if (inst.abi == kAbiFaustWasm) {
        if (inst.faustBpmIdx >= 0 && (force || std::fabs(bpm - inst.lastSentBpm) > 0.01f)) {
            const float rawBpm = std::clamp(bpm, inst.faustBpmMin, inst.faustBpmMax);
            for (int v = 0; v < inst.allocatedVoices; v++) {
                (void)setParamVoiceRawLocked(inst, v, inst.faustBpmIdx, rawBpm);
            }
            inst.lastSentBpm = bpm;
        }
        if (inst.faustTransportIdx >= 0 && (force || (playing ? 1 : 0) != inst.lastSentPlaying)) {
            const float rawPlay = playing ? inst.faustTransportMax : inst.faustTransportMin;
            for (int v = 0; v < inst.allocatedVoices; v++) {
                (void)setParamVoiceRawLocked(inst, v, inst.faustTransportIdx, rawPlay);
            }
            inst.lastSentPlaying = playing ? 1 : 0;
        }
    }
}

bool UserDspWasm::applyInitAndParamsLocked(Instance &inst, int sr)
{
    const int safeSr = sr > 0 ? sr : 44100;
    dcXL_ = dcYL_ = dcXR_ = dcYR_ = 0.0f;

    if (inst.abi == kAbiFelucca) {
        uint32_t srArg = (uint32_t)safeSr;
        const void *initArgs[1] = {&srArg};
        M3Result res = m3_Call(inst.fnInit, 1, initArgs);
        if (res) {
            lastError_ = res;
            return false;
        }
    } else if (inst.abi == kAbiHvccHeavy) {
        if (inst.hvCtxOff == 0) {
            double srD = (double)safeSr;
            float srF = (float)safeSr;
            uint32_t srI = (uint32_t)safeSr;
            const M3ValueType argT = m3_GetArgType(inst.fnHvNew, 0);
            const void *args[1] = {argT == c_m3Type_f64 ? (const void *)&srD :
                                   argT == c_m3Type_f32 ? (const void *)&srF : (const void *)&srI};
            M3Result res = m3_Call(inst.fnHvNew, 1, args);
            if (res) {
                lastError_ = res;
                return false;
            }
            uint32_t ctx = 0;
            const void *rets[1] = {&ctx};
            res = m3_GetResults(inst.fnHvNew, 1, rets);
            if (res || ctx == 0) {
                lastError_ = res ? res : "hv_new returned null context";
                return false;
            }
            inst.hvCtxOff = ctx;

            if (inst.fnHvStringToHash) {
                inst.hvNoteInHash = computeHvHash(inst.rt, inst.fnHvStringToHash, inst.scratchOff, "__hv_notein");
                inst.hvCtlInHash = computeHvHash(inst.rt, inst.fnHvStringToHash, inst.scratchOff, "__hv_ctlin");
                inst.hvBendInHash = computeHvHash(inst.rt, inst.fnHvStringToHash, inst.scratchOff, "__hv_bendin");
                inst.hvTouchInHash = computeHvHash(inst.rt, inst.fnHvStringToHash, inst.scratchOff, "__hv_touchin");
                inst.hvPolyTouchInHash = computeHvHash(inst.rt, inst.fnHvStringToHash, inst.scratchOff, "__hv_polytouchin");
                inst.hvPgmInHash = computeHvHash(inst.rt, inst.fnHvStringToHash, inst.scratchOff, "__hv_pgmin");
                inst.hvMidiInHash = computeHvHash(inst.rt, inst.fnHvStringToHash, inst.scratchOff, "__hv_midiin");
                inst.hvClockHash = computeHvHash(inst.rt, inst.fnHvStringToHash, inst.scratchOff, "__hv_clock");
                inst.hvStartHash = computeHvHash(inst.rt, inst.fnHvStringToHash, inst.scratchOff, "__hv_start");
                inst.hvStopHash = computeHvHash(inst.rt, inst.fnHvStringToHash, inst.scratchOff, "__hv_stop");
                inst.hvContinueHash = computeHvHash(inst.rt, inst.fnHvStringToHash, inst.scratchOff, "__hv_continue");
                inst.hvClockBpmHash = computeHvHash(inst.rt, inst.fnHvStringToHash, inst.scratchOff, "clock_bpm");
                inst.hvTransportPlayHash = computeHvHash(inst.rt, inst.fnHvStringToHash, inst.scratchOff, "transport_play");
                for (int i = 0; i < kNumParams; i++) {
                    if (inst.paramMeta[i].hasMeta && inst.paramMeta[i].hvHash == 0 && inst.paramMeta[i].name[0]) {
                        inst.paramMeta[i].hvHash = computeHvHash(
                            inst.rt, inst.fnHvStringToHash, inst.scratchOff, inst.paramMeta[i].name);
                    }
                }
            }
            if (inst.fnHvNumIn) {
                const void *cArgs[1] = {&inst.hvCtxOff};
                if (m3_Call(inst.fnHvNumIn, 1, cArgs) == nullptr) {
                    int32_t nin = 2;
                    const void *rets[1] = {&nin};
                    if (m3_GetResults(inst.fnHvNumIn, 1, rets) == nullptr && nin >= 0) {
                        inst.hvNumIn = std::clamp(nin, 0, 8);
                    }
                }
            }
            if (inst.fnHvNumOut) {
                const void *cArgs[1] = {&inst.hvCtxOff};
                if (m3_Call(inst.fnHvNumOut, 1, cArgs) == nullptr) {
                    int32_t nout = 2;
                    const void *rets[1] = {&nout};
                    if (m3_GetResults(inst.fnHvNumOut, 1, rets) == nullptr && nout >= 0) {
                        inst.hvNumOut = std::clamp(nout, 0, 8);
                    }
                }
            }
        }
    } else if (inst.abi == kAbiFaustWasm) {
        if (inst.fnFaustClassInit) {
            uint32_t srArg = (uint32_t)safeSr;
            const void *args[1] = {&srArg};
            if (M3Result r = m3_Call(inst.fnFaustClassInit, 1, args)) {
                lastError_ = r;
                return false;
            }
        }
        for (int v = 0; v < inst.allocatedVoices; v++) {
            uint32_t dspArg = inst.faustVoiceOff[v];
            uint32_t srArg = (uint32_t)safeSr;
            const void *args[2] = {&dspArg, &srArg};
            if (M3Result r = m3_Call(inst.fnFaustInit, 2, args)) {
                lastError_ = r;
                return false;
            }
            inst.voices[v] = FaustVoice{};
        }
        if (inst.fnFaustGetNumIn) {
            const void *args[1] = {&inst.faustVoiceOff[0]};
            if (m3_Call(inst.fnFaustGetNumIn, 1, args) == nullptr) {
                int32_t nin = 0;
                const void *rets[1] = {&nin};
                if (m3_GetResults(inst.fnFaustGetNumIn, 1, rets) == nullptr) {
                    inst.faustNumInputs = std::clamp(nin, 0, 16);
                }
            }
        }
        if (inst.fnFaustGetNumOut) {
            const void *args[1] = {&inst.faustVoiceOff[0]};
            if (m3_Call(inst.fnFaustGetNumOut, 1, args) == nullptr) {
                int32_t nout = 2;
                const void *rets[1] = {&nout};
                if (m3_GetResults(inst.fnFaustGetNumOut, 1, rets) == nullptr) {
                    inst.faustNumOutputs = std::clamp(nout, 0, 16);
                }
            }
        }
    }

    for (int i = 0; i < kNumParams; i++) {
        if (!setParamLocked(inst, i, params_[i].load(std::memory_order_relaxed))) {
            return false;
        }
        paramDirty_[i].store(false, std::memory_order_relaxed);
    }
    applyTransportLocked(inst, true);
    return true;
}

void UserDspWasm::unload()
{
    Instance *old = nullptr;
    {
        std::lock_guard<std::mutex> lk(mu_);
        loaded_.store(false, std::memory_order_release);
        old = inst_;
        inst_ = nullptr;
        abi_.store(kAbiFelucca, std::memory_order_relaxed);
        moduleHash_.store(0, std::memory_order_relaxed);
        trapped_.store(false, std::memory_order_relaxed);
        midiRxCount_.store(0, std::memory_order_relaxed);
        lastBlockUs_.store(0, std::memory_order_relaxed);
        maxBlockUs_.store(0, std::memory_order_relaxed);
        dcXL_ = dcYL_ = dcXR_ = dcYR_ = 0.0f;
        clearMidiQueue();
        lastError_.clear();
    }
    delete old;
}

void UserDspWasm::setSampleRate(int sr)
{
    if (sr >= 8000 && sr <= 384000) {
        if (sr_.exchange(sr, std::memory_order_relaxed) != sr) {
            srDirty_.store(true, std::memory_order_relaxed);
        }
    }
}

void UserDspWasm::setParam(int idx, float v01)
{
    if (idx < 0 || idx >= kNumParams) return;
    const float clamped = std::clamp(v01, 0.0f, 1.0f);
    params_[idx].store(clamped, std::memory_order_relaxed);
    paramDirty_[idx].store(true, std::memory_order_release);
}

float UserDspWasm::param(int idx) const
{
    if (idx < 0 || idx >= kNumParams) return 0.0f;
    return params_[idx].load(std::memory_order_relaxed);
}

void UserDspWasm::setChannelFilter(int ch)
{
    const int clamped = (ch < 0 || ch > kChannelActive) ? kChannelAll : ch;
    channelFilter_.store(clamped, std::memory_order_relaxed);
}

void UserDspWasm::setActiveChannel(int ch1)
{
    activeChannel_.store(std::clamp(ch1, 1, 16), std::memory_order_relaxed);
}

void UserDspWasm::setPolyVoices(int voices)
{
    const int clamped = std::clamp(voices, 1, kMaxPolyVoices);
    if (polyVoices_.exchange(clamped, std::memory_order_relaxed) != clamped) {
        polyDirty_.store(true, std::memory_order_release);
    }
    std::unique_lock<std::mutex> lk(mu_, std::try_to_lock);
    if (lk.owns_lock() && inst_) {
        syncPolyVoicesLocked(*inst_);
        polyDirty_.store(false, std::memory_order_release);
    }
}

void UserDspWasm::setDryWet(float mix01)
{
    dryWet_.store(std::clamp(mix01, 0.0f, 1.0f), std::memory_order_relaxed);
}

void UserDspWasm::setMpeBendRange(int semis)
{
    mpeBendRange_.store(std::clamp(semis, 2, 48), std::memory_order_relaxed);
}

void UserDspWasm::setParamCc(int idx, int cc)
{
    if (idx < 0 || idx >= kNumParams) return;
    const int normCc = (cc >= 0 && cc <= 127) ? cc : -1;
    paramCcOverride_[idx].store(normCc, std::memory_order_relaxed);
    std::lock_guard<std::mutex> lk(mu_);
    if (inst_) {
        inst_->paramMeta[idx].cc = normCc;
    }
}

void UserDspWasm::setTransportState(float bpm, bool playing, float beatPos)
{
    const float safeBpm = std::clamp(std::isfinite(bpm) ? bpm : 120.0f, 20.0f, 300.0f);
    const float safeBeat = (std::isfinite(beatPos) && beatPos >= 0.0f) ? beatPos : 0.0f;
    const float prevBpm = transportBpm_.load(std::memory_order_relaxed);
    const bool prevPlay = transportPlaying_.load(std::memory_order_relaxed);
    const float prevBeat = transportBeatPos_.load(std::memory_order_relaxed);
    transportBpm_.store(safeBpm, std::memory_order_relaxed);
    transportPlaying_.store(playing, std::memory_order_relaxed);
    transportBeatPos_.store(safeBeat, std::memory_order_relaxed);
    if (std::fabs(safeBpm - prevBpm) > 0.01f || playing != prevPlay || std::fabs(safeBeat - prevBeat) > 0.0001f) {
        transportDirty_.store(true, std::memory_order_release);
    }
}

bool UserDspWasm::pushMidi(uint8_t status, uint8_t d1, uint8_t d2)
{
    if (!(status & 0x80u)) return false;
    while (midiPushLock_.test_and_set(std::memory_order_acquire)) {
    }
    const uint32_t w = midiW_.load(std::memory_order_relaxed);
    const uint32_t r = midiR_.load(std::memory_order_acquire);
    bool pushed = false;
    if (w - r < kMidiQueueSize) {
        midiQ_[w % kMidiQueueSize] = MidiEvent{status, (uint8_t)(d1 & 0x7Fu), (uint8_t)(d2 & 0x7Fu)};
        midiW_.store(w + 1, std::memory_order_release);
        pushed = true;
    }
    midiPushLock_.clear(std::memory_order_release);
    return pushed;
}

bool UserDspWasm::popMidi(MidiEvent &ev)
{
    const uint32_t r = midiR_.load(std::memory_order_relaxed);
    if (r == midiW_.load(std::memory_order_acquire)) return false;
    ev = midiQ_[r % kMidiQueueSize];
    midiR_.store(r + 1, std::memory_order_release);
    return true;
}

void UserDspWasm::clearMidiQueue()
{
    const uint32_t w = midiW_.load(std::memory_order_acquire);
    midiR_.store(w, std::memory_order_release);
}

void UserDspWasm::dispatchMidiLocked(Instance &inst, const MidiEvent &ev)
{
    const uint8_t st = ev.status;
    const uint8_t d1 = ev.d1;
    const uint8_t d2 = ev.d2;

    // Channel filter (system realtime >= 0xF0 always passes; 0 = ALL, 1..16 = ch+1, 17 = MPE, 18 = ACTIVE)
    if (st < 0xF0u) {
        const int cf = channelFilter_.load(std::memory_order_relaxed);
        const int ch1 = (int)(st & 0x0Fu) + 1;
        if (cf >= 1 && cf <= 16 && ch1 != cf) {
            return;
        }
        if (cf == kChannelActive && ch1 != activeChannel_.load(std::memory_order_relaxed)) {
            return;
        }
    }
    midiRxCount_.fetch_add(1, std::memory_order_relaxed);

    const uint8_t cmd = st & 0xF0u;
    const uint8_t ch0 = st & 0x0Fu;
    const bool isFaustMpe = (inst.abi == kAbiFaustWasm && channelFilter_.load(std::memory_order_relaxed) == kChannelMpe);

    // RPN 00 00 (Pitch Bend Sensitivity) & CC -> metadata mapped param update
    if (cmd == 0xB0u) {
        if (d1 == 101u) {
            inst.rpnMsb[ch0] = d2;
        } else if (d1 == 100u) {
            inst.rpnLsb[ch0] = d2;
        } else if (d1 == 6u && inst.rpnMsb[ch0] == 0u && inst.rpnLsb[ch0] == 0u) {
            inst.channelBendRangeSemis[ch0] = (float)d2;
            inst.rpnBendRangeSet[ch0] = true;
        } else if (d1 == 38u && inst.rpnMsb[ch0] == 0u && inst.rpnLsb[ch0] == 0u) {
            inst.channelBendRangeSemis[ch0] = std::floor(inst.channelBendRangeSemis[ch0]) + (float)d2 / 100.0f;
            inst.rpnBendRangeSet[ch0] = true;
        }

        const float v01 = (float)d2 / 127.0f;
        if (isFaustMpe && ch0 != 0) {
            inst.channelCc01[ch0][d1] = v01;
            for (int i = 0; i < kNumParams; i++) {
                if (inst.paramMeta[i].cc >= 0 && inst.paramMeta[i].cc == (int)d1) {
                    for (int v = 0; v < inst.effectiveVoices; v++) {
                        auto &vc = inst.voices[v];
                        if (vc.channel == ch0 && (vc.active || vc.sustained)) {
                            if (d1 == 74u) vc.slide01 = v01;
                            (void)setParamVoiceLocked(inst, v, i, v01);
                        }
                    }
                }
            }
        } else {
            if (isFaustMpe && ch0 == 0) {
                inst.channelCc01[0][d1] = v01;
            }
            for (int i = 0; i < kNumParams; i++) {
                if (inst.paramMeta[i].cc >= 0 && inst.paramMeta[i].cc == (int)d1) {
                    params_[i].store(v01, std::memory_order_relaxed);
                    (void)setParamLocked(inst, i, v01);
                }
            }
        }
    }

    if (inst.abi == kAbiFelucca) {
        if (inst.fnMidi) {
            uint32_t a0 = st, a1 = d1, a2 = d2;
            const void *args[3] = {&a0, &a1, &a2};
            (void)m3_Call(inst.fnMidi, 3, args);
        }
        return;
    }

    if (inst.abi == kAbiHvccHeavy) {
        if (inst.hvCtxOff == 0) return;

        auto sendMsgFloats = [&](uint32_t hash, int count, float f0, float f1, float f2) {
            if (hash == 0) return;
            if (inst.fnHvSendMsgV) {
                uint32_t memBytes = 0;
                uint8_t *mem = m3_GetMemory(inst.rt, &memBytes, 0);
                if (mem && inst.scratchOff + 64u <= memBytes) {
                    char fmt[4] = {};
                    for (int i = 0; i < count && i < 3; i++) fmt[i] = 'f';
                    std::memcpy(mem + inst.scratchOff, fmt, 4);
                    const uint32_t vaOff = (inst.scratchOff + 15u) & ~7u;
                    auto *va = reinterpret_cast<double *>(mem + vaOff);
                    va[0] = (double)f0;
                    va[1] = (double)f1;
                    va[2] = (double)f2;
                    uint32_t ctx = inst.hvCtxOff;
                    uint32_t h = hash;
                    double tsD = 0.0;
                    float tsF = 0.0f;
                    uint32_t fmtPtr = inst.scratchOff;
                    uint32_t vaPtr = vaOff;
                    const void *args[5] = {
                        &ctx, &h,
                        inst.hvMsgVTsF64 ? (const void *)&tsD : (const void *)&tsF,
                        &fmtPtr, &vaPtr
                    };
                    (void)m3_Call(inst.fnHvSendMsgV, 5, args);
                    return;
                }
            }
            if (count == 3 && inst.fnHvSendMsgFFF) {
                uint32_t ctx = inst.hvCtxOff;
                uint32_t h = hash;
                double tsD = 0.0;
                float tsF = 0.0f;
                const void *args[6] = {
                    &ctx, &h,
                    inst.hvMsgFFFTsF64 ? (const void *)&tsD : (const void *)&tsF,
                    &f0, &f1, &f2
                };
                (void)m3_Call(inst.fnHvSendMsgFFF, 6, args);
                return;
            }
            if (count == 2 && inst.fnHvSendMsgFF) {
                uint32_t ctx = inst.hvCtxOff;
                uint32_t h = hash;
                double tsD = 0.0;
                float tsF = 0.0f;
                const void *args[5] = {
                    &ctx, &h,
                    inst.hvMsgFFTsF64 ? (const void *)&tsD : (const void *)&tsF,
                    &f0, &f1
                };
                (void)m3_Call(inst.fnHvSendMsgFF, 5, args);
                return;
            }
            if (inst.fnHvSendFloat) {
                uint32_t ctx = inst.hvCtxOff;
                uint32_t h = hash;
                const void *args[3] = {&ctx, &h, &f0};
                (void)m3_Call(inst.fnHvSendFloat, 3, args);
            }
        };

        auto sendBang = [&](uint32_t hash) {
            if (hash == 0) return;
            if (inst.fnHvSendBang) {
                uint32_t ctx = inst.hvCtxOff;
                uint32_t h = hash;
                const void *args[2] = {&ctx, &h};
                (void)m3_Call(inst.fnHvSendBang, 2, args);
                return;
            }
            sendMsgFloats(hash, 1, 1.0f, 0.0f, 0.0f);
        };

        if (cmd == 0x90u || cmd == 0x80u) {
            const float vel = (cmd == 0x80u) ? 0.0f : (float)d2;
            sendMsgFloats(inst.hvNoteInHash, 3, (float)d1, vel, (float)(ch0 + 1));
        } else if (cmd == 0xB0u) {
            sendMsgFloats(inst.hvCtlInHash, 3, (float)d2, (float)d1, (float)(ch0 + 1));
        } else if (cmd == 0xE0u) {
            const float bend14 = (float)((int)d1 | ((int)d2 << 7));
            sendMsgFloats(inst.hvBendInHash, 2, bend14, (float)(ch0 + 1), 0.0f);
        } else if (cmd == 0xD0u) {
            sendMsgFloats(inst.hvTouchInHash, 2, (float)d1, (float)(ch0 + 1), 0.0f);
        } else if (cmd == 0xA0u) {
            sendMsgFloats(inst.hvPolyTouchInHash, 3, (float)d2, (float)d1, (float)(ch0 + 1));
        } else if (cmd == 0xC0u) {
            sendMsgFloats(inst.hvPgmInHash, 2, (float)d1, (float)(ch0 + 1), 0.0f);
        } else if (st == 0xF8u) {
            sendBang(inst.hvClockHash);
        } else if (st == 0xFAu) {
            sendBang(inst.hvStartHash);
            if (inst.hvTransportPlayHash && inst.fnHvSendFloat) {
                uint32_t ctx = inst.hvCtxOff;
                uint32_t h = inst.hvTransportPlayHash;
                float val = 1.0f;
                const void *args[3] = {&ctx, &h, &val};
                (void)m3_Call(inst.fnHvSendFloat, 3, args);
                inst.lastSentPlaying = 1;
            }
        } else if (st == 0xFBu) {
            sendBang(inst.hvContinueHash);
            if (inst.hvTransportPlayHash && inst.fnHvSendFloat) {
                uint32_t ctx = inst.hvCtxOff;
                uint32_t h = inst.hvTransportPlayHash;
                float val = 1.0f;
                const void *args[3] = {&ctx, &h, &val};
                (void)m3_Call(inst.fnHvSendFloat, 3, args);
                inst.lastSentPlaying = 1;
            }
        } else if (st == 0xFCu) {
            sendBang(inst.hvStopHash);
            if (inst.hvTransportPlayHash && inst.fnHvSendFloat) {
                uint32_t ctx = inst.hvCtxOff;
                uint32_t h = inst.hvTransportPlayHash;
                float val = 0.0f;
                const void *args[3] = {&ctx, &h, &val};
                (void)m3_Call(inst.fnHvSendFloat, 3, args);
                inst.lastSentPlaying = 0;
            }
        }
        if (inst.hvMidiInHash) {
            sendMsgFloats(inst.hvMidiInHash, 2, (float)st, 1.0f, 0.0f);
            if (st < 0xF0u) {
                sendMsgFloats(inst.hvMidiInHash, 2, (float)d1, 1.0f, 0.0f);
                if (cmd != 0xC0u && cmd != 0xD0u) {
                    sendMsgFloats(inst.hvMidiInHash, 2, (float)d2, 1.0f, 0.0f);
                }
            } else if (st == 0xF2u) {
                sendMsgFloats(inst.hvMidiInHash, 2, (float)d1, 1.0f, 0.0f);
                sendMsgFloats(inst.hvMidiInHash, 2, (float)d2, 1.0f, 0.0f);
            } else if (st == 0xF1u || st == 0xF3u) {
                sendMsgFloats(inst.hvMidiInHash, 2, (float)d1, 1.0f, 0.0f);
            }
        }
        return;
    }

    if (inst.abi == kAbiFaustWasm) {
        const bool isMpe = (channelFilter_.load(std::memory_order_relaxed) == kChannelMpe);
        const int nV = inst.effectiveVoices;

        auto updateVoiceFreq = [&](int v) {
            if (inst.faustFreqIdx < 0) return;
            float hz = midiNoteToHz(inst.voices[v].note, inst.voices[v].bendSemis);
            hz = std::clamp(hz, inst.faustFreqMin, inst.faustFreqMax);
            (void)callFaustSetParam(inst.fnFaustSetParam, inst.faustParamF64, inst.faustVoiceOff[v], inst.faustFreqIdx, hz);
        };

        auto isSustainedForVoice = [&](const FaustVoice &vc) {
            return inst.sustainDown || (isMpe && inst.channelSustainDown[vc.channel]);
        };

        if (cmd == 0x90u && d2 > 0) {
            int chosen = -1;
            for (int v = 0; v < nV; v++) {
                if (inst.voices[v].active && inst.voices[v].note == d1 && (!isMpe || inst.voices[v].channel == ch0)) {
                    chosen = v;
                    break;
                }
            }
            if (chosen < 0) {
                for (int v = 0; v < nV; v++) {
                    if (!inst.voices[v].active && !inst.voices[v].sustained) {
                        chosen = v;
                        break;
                    }
                }
            }
            if (chosen < 0) {
                uint64_t oldestAge = UINT64_MAX;
                chosen = 0;
                for (int v = 0; v < nV; v++) {
                    if (inst.voices[v].age < oldestAge) {
                        oldestAge = inst.voices[v].age;
                        chosen = v;
                    }
                }
            }
            auto &vc = inst.voices[chosen];
            vc.active = true;
            vc.sustained = false;
            vc.note = d1;
            vc.channel = ch0;
            vc.age = ++inst.voiceAge;
            vc.bendSemis = isMpe
                ? (inst.channelBendSemis[0] + (ch0 == 0 ? 0.0f : inst.channelBendSemis[ch0]))
                : inst.channelBendSemis[ch0];
            vc.baseFreqHz = midiNoteToHz(d1, 0.0f);
            updateVoiceFreq(chosen);
            if (isMpe) {
                for (int i = 0; i < kNumParams; i++) {
                    const auto &pm = inst.paramMeta[i];
                    if (pm.cc < 0 || pm.cc > 127) continue;
                    float v01 = inst.channelCc01[ch0][pm.cc];
                    if (v01 < 0.0f) v01 = params_[i].load(std::memory_order_relaxed);
                    if (pm.cc == 74) vc.slide01 = v01;
                    (void)setParamVoiceLocked(inst, chosen, i, v01);
                }
            }
            if (inst.faustChanPressIdx >= 0) {
                const float at01 = inst.channelAftertouch01[ch0];
                vc.aftertouch01 = at01;
                const float rawAt = inst.faustChanPressMin + at01 * (inst.faustChanPressMax - inst.faustChanPressMin);
                (void)setParamVoiceRawLocked(inst, chosen, inst.faustChanPressIdx, rawAt);
            }
            if (inst.faustGainIdx >= 0) {
                const float gNorm = (float)d2 / 127.0f;
                const float g = inst.faustGainMin + gNorm * (inst.faustGainMax - inst.faustGainMin);
                (void)callFaustSetParam(inst.fnFaustSetParam, inst.faustParamF64, inst.faustVoiceOff[chosen], inst.faustGainIdx, g);
            }
            if (inst.faustGateIdx >= 0) {
                (void)callFaustSetParam(inst.fnFaustSetParam, inst.faustParamF64, inst.faustVoiceOff[chosen], inst.faustGateIdx, 1.0f);
            }
        } else if (cmd == 0x80u || (cmd == 0x90u && d2 == 0)) {
            for (int v = 0; v < nV; v++) {
                auto &vc = inst.voices[v];
                if (vc.active && vc.note == d1 && (!isMpe || vc.channel == ch0)) {
                    if (isSustainedForVoice(vc)) {
                        vc.active = false;
                        vc.sustained = true;
                    } else {
                        vc.active = false;
                        vc.sustained = false;
                        if (inst.faustGateIdx >= 0) {
                            (void)callFaustSetParam(inst.fnFaustSetParam, inst.faustParamF64, inst.faustVoiceOff[v], inst.faustGateIdx, 0.0f);
                        }
                    }
                }
            }
        } else if (cmd == 0xE0u) {
            const float norm = ((float)((int)d1 | ((int)d2 << 7)) - 8192.0f) / 8192.0f;
            const float rangeSemis = inst.rpnBendRangeSet[ch0]
                ? inst.channelBendRangeSemis[ch0]
                : ((isMpe && ch0 != 0) ? (float)mpeBendRange_.load(std::memory_order_relaxed) : 2.0f);
            const float semis = norm * rangeSemis;
            inst.channelBendSemis[ch0] = semis;
            for (int v = 0; v < nV; v++) {
                auto &vc = inst.voices[v];
                const bool match = !isMpe || ch0 == 0 || vc.channel == ch0;
                if (match) {
                    vc.bendSemis = isMpe
                        ? (inst.channelBendSemis[0] + (vc.channel == 0 ? 0.0f : inst.channelBendSemis[vc.channel]))
                        : semis;
                    if (vc.active || vc.sustained) {
                        updateVoiceFreq(v);
                    }
                }
            }
        } else if (cmd == 0xD0u) {
            const float at01 = (float)d1 / 127.0f;
            inst.channelAftertouch01[ch0] = at01;
            if (inst.faustChanPressIdx >= 0) {
                const float rawAt = inst.faustChanPressMin + at01 * (inst.faustChanPressMax - inst.faustChanPressMin);
                for (int v = 0; v < nV; v++) {
                    auto &vc = inst.voices[v];
                    const bool match = !isMpe || ch0 == 0 || vc.channel == ch0;
                    if (match && (vc.active || vc.sustained)) {
                        vc.aftertouch01 = at01;
                        (void)setParamVoiceRawLocked(inst, v, inst.faustChanPressIdx, rawAt);
                    }
                }
            }
        } else if (cmd == 0xA0u) {
            const float pat01 = (float)d2 / 127.0f;
            const int targetIdx = (inst.faustPolyPressIdx >= 0) ? inst.faustPolyPressIdx : inst.faustChanPressIdx;
            if (targetIdx >= 0) {
                const float minV = (inst.faustPolyPressIdx >= 0) ? inst.faustPolyPressMin : inst.faustChanPressMin;
                const float maxV = (inst.faustPolyPressIdx >= 0) ? inst.faustPolyPressMax : inst.faustChanPressMax;
                const float rawPat = minV + pat01 * (maxV - minV);
                for (int v = 0; v < nV; v++) {
                    auto &vc = inst.voices[v];
                    if (vc.note == d1 && (!isMpe || vc.channel == ch0) && (vc.active || vc.sustained)) {
                        vc.aftertouch01 = pat01;
                        (void)setParamVoiceRawLocked(inst, v, targetIdx, rawPat);
                    }
                }
            }
        } else if (cmd == 0xB0u && d1 == 64u) {
            const bool down = (d2 >= 64u);
            if (isMpe && ch0 != 0) {
                inst.channelSustainDown[ch0] = down;
            } else {
                inst.sustainDown = down;
            }
            if (!down) {
                for (int v = 0; v < nV; v++) {
                    auto &vc = inst.voices[v];
                    if (vc.sustained && !isSustainedForVoice(vc)) {
                        vc.sustained = false;
                        if (inst.faustGateIdx >= 0) {
                            (void)callFaustSetParam(inst.fnFaustSetParam, inst.faustParamF64, inst.faustVoiceOff[v], inst.faustGateIdx, 0.0f);
                        }
                    }
                }
            }
        } else if (cmd == 0xB0u && (d1 == 120u || d1 == 123u)) {
            inst.sustainDown = false;
            for (int ch = 0; ch < 16; ch++) inst.channelSustainDown[ch] = false;
            for (int v = 0; v < nV; v++) {
                inst.voices[v].active = false;
                inst.voices[v].sustained = false;
                if (inst.faustGateIdx >= 0) {
                    (void)callFaustSetParam(inst.fnFaustSetParam, inst.faustParamF64, inst.faustVoiceOff[v], inst.faustGateIdx, 0.0f);
                }
            }
        } else if (st == 0xF8u) {
            if (inst.faustClockIdx >= 0) {
                for (int v = 0; v < inst.allocatedVoices; v++) {
                    (void)setParamVoiceRawLocked(inst, v, inst.faustClockIdx, inst.faustClockMax);
                }
                inst.faustClockPulsed = true;
            }
        } else if (st == 0xFAu || st == 0xFBu || st == 0xFCu) {
            const bool running = (st != 0xFCu);
            if (inst.faustTransportIdx >= 0) {
                const float rawPlay = running ? inst.faustTransportMax : inst.faustTransportMin;
                for (int v = 0; v < inst.allocatedVoices; v++) {
                    (void)setParamVoiceRawLocked(inst, v, inst.faustTransportIdx, rawPlay);
                }
                inst.lastSentPlaying = running ? 1 : 0;
            }
        }
    }
}

bool UserDspWasm::process(float *L, float *R, uint32_t nframes)
{
    if (!loaded_.load(std::memory_order_acquire) ||
        bypassed_.load(std::memory_order_relaxed) ||
        trapped_.load(std::memory_order_relaxed) ||
        nframes == 0) {
        return false;
    }

    std::unique_lock<std::mutex> lk(mu_, std::try_to_lock);
    if (!lk.owns_lock() || !inst_) {
        return false;
    }
    Instance &inst = *inst_;

    if (srDirty_.exchange(false, std::memory_order_relaxed)) {
        if (!applyInitAndParamsLocked(inst, sr_.load(std::memory_order_relaxed))) {
            trapped_.store(true, std::memory_order_relaxed);
            trapCount_.fetch_add(1, std::memory_order_relaxed);
            return false;
        }
    }

    if (polyDirty_.exchange(false, std::memory_order_acquire)) {
        syncPolyVoicesLocked(inst);
    }

    if (transportDirty_.exchange(false, std::memory_order_acquire)) {
        applyTransportLocked(inst, false);
    }

    for (int i = 0; i < kNumParams; i++) {
        if (paramDirty_[i].exchange(false, std::memory_order_acquire)) {
            if (!setParamLocked(inst, i, params_[i].load(std::memory_order_relaxed))) {
                trapped_.store(true, std::memory_order_relaxed);
                trapCount_.fetch_add(1, std::memory_order_relaxed);
                return false;
            }
        }
    }

    // Drain SPSC MIDI queue BEFORE audio block execution
    for (MidiEvent ev; popMidi(ev);) {
        dispatchMidiLocked(inst, ev);
    }

    const int curMode = mode_.load(std::memory_order_relaxed);
    const float wet = std::clamp(dryWet_.load(std::memory_order_relaxed), 0.0f, 1.0f);
    const float curSr = (float)std::max(8000, sr_.load(std::memory_order_relaxed));
    const float dcR = std::clamp(1.0f - (2.0f * 3.14159265f * 5.0f / curSr), 0.990f, 0.9998f);

    uint32_t done = 0;
    while (done < nframes) {
        const uint32_t k = std::min(nframes - done, kMaxBlockFrames);
        uint32_t memBytes = 0;
        uint8_t *mem = m3_GetMemory(inst.rt, &memBytes, 0);
        const uint32_t byteLen = k * (uint32_t)sizeof(float);
        if (!mem ||
            (uint64_t)inst.inLOff + (uint64_t)byteLen > (uint64_t)memBytes ||
            (uint64_t)inst.inROff + (uint64_t)byteLen > (uint64_t)memBytes ||
            (uint64_t)inst.outLOff + (uint64_t)byteLen > (uint64_t)memBytes ||
            (uint64_t)inst.outROff + (uint64_t)byteLen > (uint64_t)memBytes ||
            (uint64_t)inst.extraBufOff + (uint64_t)byteLen > (uint64_t)memBytes ||
            (uint64_t)inst.scratchOff + 512u > (uint64_t)memBytes) {
            trapped_.store(true, std::memory_order_relaxed);
            trapCount_.fetch_add(1, std::memory_order_relaxed);
            lastError_ = "wasm memory bounds exceeded";
            return false;
        }

        auto *inL = reinterpret_cast<float *>(mem + inst.inLOff);
        auto *inR = reinterpret_cast<float *>(mem + inst.inROff);
        auto *outL = reinterpret_cast<float *>(mem + inst.outLOff);
        auto *outR = reinterpret_cast<float *>(mem + inst.outROff);

        if (curMode == kModeInsert) {
            if (L) std::memcpy(inL, L + done, byteLen); else std::memset(inL, 0, byteLen);
            if (R) std::memcpy(inR, R + done, byteLen); else std::memset(inR, 0, byteLen);
        } else {
            std::memset(inL, 0, byteLen);
            std::memset(inR, 0, byteLen);
        }
        std::memset(mem + inst.extraBufOff, 0, byteLen);

        float accL[kMaxBlockFrames];
        float accR[kMaxBlockFrames];
        uint64_t blockUs = 0;

        if (inst.abi == kAbiFelucca) {
            std::memset(outL, 0, byteLen);
            std::memset(outR, 0, byteLen);
            uint32_t nf = k;
            const void *procArgs[5] = {&inst.inLOff, &inst.inROff, &inst.outLOff, &inst.outROff, &nf};
            const auto t0 = std::chrono::steady_clock::now();
            M3Result res = m3_Call(inst.fnProcess, 5, procArgs);
            blockUs = (uint64_t)std::chrono::duration_cast<std::chrono::microseconds>(
                                std::chrono::steady_clock::now() - t0).count();
            if (res || blockUs > kMaxBlockBudgetUs) {
                trapped_.store(true, std::memory_order_relaxed);
                trapCount_.fetch_add(1, std::memory_order_relaxed);
                lastError_ = res ? res : "user dsp block timeout (>8ms)";
                return false;
            }
            mem = m3_GetMemory(inst.rt, &memBytes, 0);
            if (!mem || inst.outROff + byteLen > memBytes) {
                trapped_.store(true, std::memory_order_relaxed);
                trapCount_.fetch_add(1, std::memory_order_relaxed);
                lastError_ = "wasm memory invalid post-call";
                return false;
            }
            std::memcpy(accL, mem + inst.outLOff, byteLen);
            std::memcpy(accR, mem + inst.outROff, byteLen);
        } else if (inst.abi == kAbiHvccHeavy) {
            uint32_t inArg = inst.inLOff;
            uint32_t outArg = inst.outLOff;
            if (inst.hvProcessInline) {
                auto *inInter = reinterpret_cast<float *>(mem + inst.inLOff);
                std::memcpy(accL, mem + inst.inLOff, byteLen);
                std::memcpy(accR, mem + inst.inROff, byteLen);
                for (uint32_t i = 0; i < k; i++) {
                    inInter[i * 2u] = accL[i];
                    inInter[i * 2u + 1u] = accR[i];
                }
                std::memset(outL, 0, byteLen * 2u);
            } else {
                auto *inPtrs = reinterpret_cast<uint32_t *>(mem + inst.inPtrsOff);
                auto *outPtrs = reinterpret_cast<uint32_t *>(mem + inst.outPtrsOff);
                inPtrs[0] = inst.inLOff;
                inPtrs[1] = inst.inROff;
                outPtrs[0] = inst.outLOff;
                outPtrs[1] = inst.outROff;
                for (int c = 2; c < 8; c++) {
                    inPtrs[c] = inst.extraBufOff;
                    outPtrs[c] = inst.extraBufOff;
                }
                inArg = inst.inPtrsOff;
                outArg = inst.outPtrsOff;
                std::memset(outL, 0, byteLen);
                std::memset(outR, 0, byteLen);
            }
            uint32_t ctx = inst.hvCtxOff;
            uint32_t nf = k;
            const void *procArgs[4] = {&ctx, &inArg, &outArg, &nf};
            const auto t0 = std::chrono::steady_clock::now();
            M3Result res = m3_Call(inst.fnHvProcess, 4, procArgs);
            blockUs = (uint64_t)std::chrono::duration_cast<std::chrono::microseconds>(
                                std::chrono::steady_clock::now() - t0).count();
            if (res || blockUs > kMaxBlockBudgetUs) {
                trapped_.store(true, std::memory_order_relaxed);
                trapCount_.fetch_add(1, std::memory_order_relaxed);
                lastError_ = res ? res : "user dsp block timeout (>8ms)";
                return false;
            }
            mem = m3_GetMemory(inst.rt, &memBytes, 0);
            const uint32_t hvOutCh = inst.hvProcessInline ? (uint32_t)std::clamp(inst.hvNumOut, 1, 8) : 2u;
            const bool hvBoundsOk = inst.hvProcessInline
                ? ((uint64_t)inst.outLOff + (uint64_t)byteLen * (uint64_t)hvOutCh <= (uint64_t)memBytes)
                : ((uint64_t)inst.outROff + (uint64_t)byteLen <= (uint64_t)memBytes);
            if (!mem || !hvBoundsOk) {
                trapped_.store(true, std::memory_order_relaxed);
                trapCount_.fetch_add(1, std::memory_order_relaxed);
                lastError_ = "wasm memory invalid post-call";
                return false;
            }
            if (inst.hvProcessInline) {
                const auto *outInter = reinterpret_cast<const float *>(mem + inst.outLOff);
                const int ch = (int)hvOutCh;
                if (ch == 1) {
                    for (uint32_t i = 0; i < k; i++) {
                        accL[i] = outInter[i];
                        accR[i] = outInter[i];
                    }
                } else {
                    for (uint32_t i = 0; i < k; i++) {
                        accL[i] = outInter[i * (uint32_t)ch];
                        accR[i] = outInter[i * (uint32_t)ch + 1u];
                    }
                }
            } else {
                std::memcpy(accL, mem + inst.outLOff, byteLen);
                if (inst.hvNumOut == 1) {
                    std::memcpy(accR, mem + inst.outLOff, byteLen);
                } else {
                    std::memcpy(accR, mem + inst.outROff, byteLen);
                }
            }
        } else if (inst.abi == kAbiFaustWasm) {
            std::memset(accL, 0, byteLen);
            std::memset(accR, 0, byteLen);

            auto *inPtrs = reinterpret_cast<uint32_t *>(mem + inst.inPtrsOff);
            auto *outPtrs = reinterpret_cast<uint32_t *>(mem + inst.outPtrsOff);
            for (int c = 0; c < 16; c++) {
                inPtrs[c] = (c == 0) ? inst.inLOff : (c == 1 ? inst.inROff : inst.extraBufOff);
                outPtrs[c] = (c == 0) ? inst.outLOff : (c == 1 ? inst.outROff : inst.extraBufOff);
            }
            const uint32_t inP = inst.faustNumInputs > 0 ? inst.inPtrsOff : 0u;
            const uint32_t outP = inst.faustNumOutputs > 0 ? inst.outPtrsOff : 0u;

            const auto t0 = std::chrono::steady_clock::now();
            for (int v = 0; v < inst.effectiveVoices; v++) {
                mem = m3_GetMemory(inst.rt, &memBytes, 0);
                if (!mem || inst.outROff + byteLen > memBytes) {
                    trapped_.store(true, std::memory_order_relaxed);
                    trapCount_.fetch_add(1, std::memory_order_relaxed);
                    lastError_ = "wasm memory invalid in voice loop";
                    return false;
                }
                std::memset(mem + inst.outLOff, 0, byteLen);
                std::memset(mem + inst.outROff, 0, byteLen);

                uint32_t dspArg = inst.faustVoiceOff[v];
                uint32_t nf = k;
                const void *cArgs[4] = {&dspArg, &nf, &inP, &outP};
                M3Result res = m3_Call(inst.fnFaustCompute, 4, cArgs);
                if (res) {
                    trapped_.store(true, std::memory_order_relaxed);
                    trapCount_.fetch_add(1, std::memory_order_relaxed);
                    lastError_ = res;
                    return false;
                }

                mem = m3_GetMemory(inst.rt, &memBytes, 0);
                if (!mem || inst.outROff + byteLen > memBytes) {
                    trapped_.store(true, std::memory_order_relaxed);
                    trapCount_.fetch_add(1, std::memory_order_relaxed);
                    lastError_ = "wasm memory invalid post-call";
                    return false;
                }
                const auto *vOutL = reinterpret_cast<const float *>(mem + inst.outLOff);
                const auto *vOutR = reinterpret_cast<const float *>(mem + (inst.faustNumOutputs >= 2 ? inst.outROff : inst.outLOff));
                for (uint32_t i = 0; i < k; i++) {
                    accL[i] += vOutL[i];
                    accR[i] += vOutR[i];
                }
            }
            blockUs = (uint64_t)std::chrono::duration_cast<std::chrono::microseconds>(
                                std::chrono::steady_clock::now() - t0).count();
            if (inst.faustClockPulsed && inst.faustClockIdx >= 0) {
                for (int v = 0; v < inst.allocatedVoices; v++) {
                    (void)setParamVoiceRawLocked(inst, v, inst.faustClockIdx, inst.faustClockMin);
                }
                inst.faustClockPulsed = false;
            }
            if (blockUs > kMaxBlockBudgetUs) {
                trapped_.store(true, std::memory_order_relaxed);
                trapCount_.fetch_add(1, std::memory_order_relaxed);
                lastError_ = "user dsp block timeout (>8ms)";
                return false;
            }
        }

        lastBlockUs_.store((uint32_t)blockUs, std::memory_order_relaxed);
        uint32_t prevMax = maxBlockUs_.load(std::memory_order_relaxed);
        while ((uint32_t)blockUs > prevMax &&
               !maxBlockUs_.compare_exchange_weak(prevMax, (uint32_t)blockUs, std::memory_order_relaxed)) {
        }

        // 3-Stage Output Safety (NaN/Inf purge -> soft-clip tanhf -> DC blocker HPF) + Dry/Wet
        for (uint32_t i = 0; i < k; i++) {
            float ol = accL[i];
            float orr = accR[i];
            if (!std::isfinite(ol)) ol = 0.0f;
            if (!std::isfinite(orr)) orr = 0.0f;

            ol = softClipTanh(ol);
            orr = softClipTanh(orr);

            const float yL = ol - dcXL_ + dcR * dcYL_;
            dcXL_ = ol;
            dcYL_ = yL;
            ol = yL;

            const float yR = orr - dcXR_ + dcR * dcYR_;
            dcXR_ = orr;
            dcYR_ = yR;
            orr = yR;

            if (curMode == kModeInsert) {
                const float dryL = L ? L[done + i] : 0.0f;
                const float dryR = R ? R[done + i] : 0.0f;
                if (L) L[done + i] = dryL * (1.0f - wet) + ol * wet;
                if (R) R[done + i] = dryR * (1.0f - wet) + orr * wet;
            } else {
                if (L) L[done + i] = std::clamp(L[done + i] + ol * wet, -2.0f, 2.0f);
                if (R) R[done + i] = std::clamp(R[done + i] + orr * wet, -2.0f, 2.0f);
            }
        }
        done += k;
    }
    return true;
}

std::string UserDspWasm::statusJson() const
{
    std::lock_guard<std::mutex> lk(mu_);
    const char *lbl = inst_ ? inst_->label.c_str() : "";
    const char *nm = inst_ ? (!inst_->metaName.empty() ? inst_->metaName.c_str() : inst_->label.c_str()) : "";
    std::string pNames = "[";
    std::string pCcs = "[";
    for (int i = 0; i < kNumParams; i++) {
        if (i > 0) {
            pNames.push_back(',');
            pCcs.push_back(',');
        }
        pNames.push_back('"');
        if (inst_ && inst_->paramMeta[i].hasMeta) {
            pNames += jsonEscape(inst_->paramMeta[i].name);
        }
        pNames.push_back('"');
        const int cc = inst_ ? inst_->paramMeta[i].cc : -1;
        pCcs += std::to_string(cc);
    }
    pNames.push_back(']');
    pCcs.push_back(']');

    int activeVoices = 0;
    if (inst_) {
        for (int v = 0; v < inst_->effectiveVoices; v++) {
            if (inst_->voices[v].active || inst_->voices[v].sustained) {
                activeVoices++;
            }
        }
    }

    char buf[1536];
    std::snprintf(
        buf, sizeof(buf),
        "{\"loaded\":%s,\"bypassed\":%s,\"mode\":%d,\"abi\":%d,\"trapped\":%s,\"trap_count\":%u,"
        "\"hash\":%u,\"label\":\"%s\",\"name\":\"%s\",\"error\":\"%s\","
        "\"last_us\":%u,\"max_us\":%u,\"midi_rx\":%u,\"poly_voices\":%d,\"active_voices\":%d,"
        "\"channel_mode\":%d,\"mpe_bend_range\":%d,\"dry_wet\":%.3f,\"param_names\":%s,\"param_ccs\":%s}",
        inst_ ? "true" : "false",
        bypassed_.load(std::memory_order_relaxed) ? "true" : "false",
        mode_.load(std::memory_order_relaxed),
        abi_.load(std::memory_order_relaxed),
        trapped_.load(std::memory_order_relaxed) ? "true" : "false",
        trapCount_.load(std::memory_order_relaxed),
        moduleHash_.load(std::memory_order_relaxed),
        jsonEscape(lbl).c_str(),
        jsonEscape(nm).c_str(),
        jsonEscape(lastError_).c_str(),
        lastBlockUs_.load(std::memory_order_relaxed),
        maxBlockUs_.load(std::memory_order_relaxed),
        midiRxCount_.load(std::memory_order_relaxed),
        inst_ ? inst_->effectiveVoices : polyVoices_.load(std::memory_order_relaxed),
        activeVoices,
        channelFilter_.load(std::memory_order_relaxed),
        mpeBendRange_.load(std::memory_order_relaxed),
        dryWet_.load(std::memory_order_relaxed),
        pNames.c_str(),
        pCcs.c_str()
    );
    return std::string(buf);
}

} // namespace fl

// ---- C-Callable Slot Bridge ----

namespace {

fl::UserDspWasm g_slots[FL_USERDSP_MAX_SLOTS];

fl::UserDspWasm *slotPtr(uint32_t slot)
{
    return (slot < FL_USERDSP_MAX_SLOTS) ? &g_slots[slot] : nullptr;
}

} // namespace

extern "C" {

int fl_userdsp_wasm_load_file(uint32_t slot, const char *path, char *err, uint32_t err_cap)
{
    auto *s = slotPtr(slot);
    if (!s) {
        fl::writeErr(err, err_cap, "invalid userdsp slot");
        return 0;
    }
    return s->loadFile(path, err, err_cap) ? 1 : 0;
}

int fl_userdsp_wasm_load_bytes(uint32_t slot, const uint8_t *bytes, uint32_t len,
                               const char *label, const char *meta_json,
                               char *err, uint32_t err_cap)
{
    auto *s = slotPtr(slot);
    if (!s) {
        fl::writeErr(err, err_cap, "invalid userdsp slot");
        return 0;
    }
    return s->loadBytes(bytes, len, label, meta_json, err, err_cap) ? 1 : 0;
}

void fl_userdsp_wasm_unload(uint32_t slot)
{
    if (auto *s = slotPtr(slot)) s->unload();
}

int fl_userdsp_wasm_is_loaded(uint32_t slot)
{
    const auto *s = slotPtr(slot);
    return (s && s->isLoaded()) ? 1 : 0;
}

int fl_userdsp_wasm_is_bypassed(uint32_t slot)
{
    const auto *s = slotPtr(slot);
    return (s && s->isBypassed()) ? 1 : 0;
}

int fl_userdsp_wasm_abi(uint32_t slot)
{
    const auto *s = slotPtr(slot);
    return (s && s->isLoaded()) ? s->abi() : FL_USERDSP_ABI_NONE;
}

int fl_userdsp_wasm_mode(uint32_t slot)
{
    const auto *s = slotPtr(slot);
    return s ? s->mode() : FL_USERDSP_MODE_SYNTH;
}

void fl_userdsp_wasm_set_sample_rate(uint32_t slot, int sr)
{
    if (auto *s = slotPtr(slot)) s->setSampleRate(sr);
}

void fl_userdsp_wasm_set_mode(uint32_t slot, int mode)
{
    if (auto *s = slotPtr(slot)) s->setMode(mode);
}

void fl_userdsp_wasm_set_bypass(uint32_t slot, int bypass)
{
    if (auto *s = slotPtr(slot)) s->setBypass(bypass != 0);
}

void fl_userdsp_wasm_set_param(uint32_t slot, int idx, float v01)
{
    if (auto *s = slotPtr(slot)) s->setParam(idx, v01);
}

float fl_userdsp_wasm_get_param(uint32_t slot, int idx)
{
    const auto *s = slotPtr(slot);
    return s ? s->param(idx) : 0.0f;
}

void fl_userdsp_wasm_set_channel_filter(uint32_t slot, int ch)
{
    if (auto *s = slotPtr(slot)) s->setChannelFilter(ch);
}

void fl_userdsp_wasm_set_active_channel(uint32_t slot, int ch1)
{
    if (auto *s = slotPtr(slot)) s->setActiveChannel(ch1);
}

void fl_userdsp_wasm_set_poly_voices(uint32_t slot, int voices)
{
    if (auto *s = slotPtr(slot)) s->setPolyVoices(voices);
}

int fl_userdsp_wasm_poly_voices(uint32_t slot)
{
    const auto *s = slotPtr(slot);
    return s ? s->polyVoices() : 0;
}

void fl_userdsp_wasm_set_dry_wet(uint32_t slot, float mix01)
{
    if (auto *s = slotPtr(slot)) s->setDryWet(mix01);
}

void fl_userdsp_wasm_set_mpe_bend_range(uint32_t slot, int semis)
{
    if (auto *s = slotPtr(slot)) s->setMpeBendRange(semis);
}

void fl_userdsp_wasm_set_param_cc(uint32_t slot, int idx, int cc)
{
    if (auto *s = slotPtr(slot)) s->setParamCc(idx, cc);
}

void fl_userdsp_wasm_set_transport(uint32_t slot, float bpm, int playing, float beat_pos)
{
    if (auto *s = slotPtr(slot)) s->setTransportState(bpm, playing != 0, beat_pos);
}

int fl_userdsp_wasm_push_midi(uint32_t slot, uint8_t status, uint8_t d1, uint8_t d2)
{
    auto *s = slotPtr(slot);
    return (s && s->pushMidi(status, d1, d2)) ? 1 : 0;
}

int fl_userdsp_wasm_process(uint32_t slot, float *l, float *r, uint32_t nframes)
{
    auto *s = slotPtr(slot);
    return (s && s->process(l, r, nframes)) ? 1 : 0;
}

int fl_userdsp_wasm_status_json(uint32_t slot, char *out, uint32_t cap)
{
    const auto *s = slotPtr(slot);
    if (!out || !cap) return 0;
    if (!s) {
        std::snprintf(out, cap, "{\"loaded\":false}");
        return 0;
    }
    const std::string j = s->statusJson();
    std::snprintf(out, cap, "%s", j.c_str());
    return 1;
}

uint32_t fl_userdsp_wasm_module_hash(uint32_t slot)
{
    const auto *s = slotPtr(slot);
    return s ? s->moduleHash() : 0u;
}

int fl_userdsp_wasm_is_trapped(uint32_t slot)
{
    const auto *s = slotPtr(slot);
    return (s && s->isTrapped()) ? 1 : 0;
}

uint32_t fl_userdsp_wasm_trap_count(uint32_t slot)
{
    const auto *s = slotPtr(slot);
    return s ? s->trapCount() : 0u;
}

uint32_t fl_userdsp_wasm_midi_rx_count(uint32_t slot)
{
    const auto *s = slotPtr(slot);
    return s ? s->midiRxCount() : 0u;
}

} // extern "C"
