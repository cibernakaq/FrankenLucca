// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 FrankenLucca Contributors
//
// Host wasm3 Verification Suite for 8 Procedural Faust (.dsp -> .wasm) Examples

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <fstream>
#include <string>
#include <vector>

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

bool readFileBytes(const std::string &path, std::vector<uint8_t> &out)
{
    std::ifstream f(path, std::ios::binary | std::ios::ate);
    if (!f.is_open()) return false;
    const auto sz = f.tellg();
    if (sz <= 0) return false;
    out.resize(static_cast<size_t>(sz));
    f.seekg(0, std::ios::beg);
    return static_cast<bool>(f.read(reinterpret_cast<char *>(out.data()), sz));
}

bool readTextFile(const std::string &path, std::string &out)
{
    std::ifstream f(path, std::ios::binary);
    if (!f.is_open()) return false;
    out.assign((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    return !out.empty();
}

std::string resolveFaustDir()
{
    static const char *const kCandidates[] = {
        "build/dsp_examples/faust",
        "../dsp_examples/faust",
        "../../build/dsp_examples/faust",
        "../../../build/dsp_examples/faust",
    };
    for (const char *dir : kCandidates) {
        std::ifstream probe(std::string(dir) + "/creaking_door_faust.wasm", std::ios::binary);
        if (probe.is_open()) return dir;
    }
    return "build/dsp_examples/faust";
}

} // namespace

int main()
{
    static const char *const kExamples[8] = {
        "creaking_door_faust",
        "rooster_crow_faust",
        "thunder_storm_faust",
        "glass_chimes_faust",
        "bamboo_wind_faust",
        "rain_tin_roof_faust",
        "wood_knock_faust",
        "bubbling_brook_faust",
    };

    const std::string baseDir = resolveFaustDir();
    std::printf("=== Procedural Faust WASM3 Integration Audit (dir=%s) ===\n", baseDir.c_str());

    for (const char *stem : kExamples) {
        std::vector<uint8_t> wasm;
        std::string metaJson;
        const std::string wasmPath = baseDir + "/" + stem + ".wasm";
        const std::string jsonPath = baseDir + "/" + stem + ".json";

        check("read .wasm bytes", readFileBytes(wasmPath, wasm));
        check("read companion .json", readTextFile(jsonPath, metaJson));
        if (wasm.empty()) continue;

        /* Test 1: Load with embedded .felucca_meta custom section alone (metaJson = nullptr) */
        fl::UserDspWasm dsp;
        dsp.setSampleRate(48000);
        dsp.setPolyVoices(4);
        dsp.setMode(fl::UserDspWasm::kModeSynth);
        dsp.setDryWet(1.0f);

        char err[256] = {};
        const bool okEmbed = dsp.loadBytes(wasm.data(), static_cast<uint32_t>(wasm.size()), stem, nullptr, err, sizeof(err));
        if (!okEmbed) {
            std::printf("  loadBytes(%s, embedded meta) error: %s\n", stem, err);
        }
        check("loadBytes with embedded .felucca_meta succeeds", okEmbed);
        check("abi == kAbiFaustWasm", dsp.abi() == fl::UserDspWasm::kAbiFaustWasm);

        /* Trigger MIDI Note-On (C4 vel 110) + test CC modulation + process 2048 frames */
        dsp.pushMidi(0x90, 60, 110);
        dsp.pushMidi(0xB0, 74, 96);
        dsp.setParam(0, 0.65f);

        float L[2048] = {};
        float R[2048] = {};
        bool procOk = true;
        for (int off = 0; off < 2048; off += 256) {
            if (!dsp.process(L + off, R + off, 256)) {
                procOk = false;
                break;
            }
        }
        check("1-voice process cleanly completes", procOk && !dsp.isTrapped());

        /* Add second voice for polyphony check */
        dsp.pushMidi(0x90, 67, 100);
        float L2[1024] = {};
        float R2[1024] = {};
        for (int off = 0; off < 1024; off += 256) {
            if (!dsp.process(L2 + off, R2 + off, 256)) {
                procOk = false;
                break;
            }
        }
        check("2-voice poly process cleanly completes", procOk && !dsp.isTrapped());

        double sq = 0.0;
        float pk = 0.0f;
        bool finiteOk = true;
        for (int i = 0; i < 2048; i++) {
            if (!std::isfinite(L[i]) || !std::isfinite(R[i])) {
                finiteOk = false;
                break;
            }
            pk = std::max(pk, std::max(std::fabs(L[i]), std::fabs(R[i])));
            sq += static_cast<double>(L[i]) * L[i] + static_cast<double>(R[i]) * R[i];
        }
        for (int i = 0; i < 1024; i++) {
            if (!std::isfinite(L2[i]) || !std::isfinite(R2[i])) {
                finiteOk = false;
                break;
            }
            pk = std::max(pk, std::max(std::fabs(L2[i]), std::fabs(R2[i])));
        }
        const float rms = static_cast<float>(std::sqrt(sq / (2.0 * 2048.0)));
        std::printf("  %-22s: rms=%.4f peak=%.4f trapped=%d\n", stem, rms, pk, dsp.isTrapped() ? 1 : 0);
        check("audio finite & unclipped (peak <= 1.0)", finiteOk && pk <= 1.0f);
        check("audible non-zero RMS (> 0.005)", rms > 0.005f);

        /* Test 2: Also verify loading with explicit companion metaJson */
        if (!metaJson.empty()) {
            fl::UserDspWasm dspJson;
            dspJson.setSampleRate(48000);
            dspJson.setPolyVoices(2);
            const bool okJson = dspJson.loadBytes(wasm.data(), static_cast<uint32_t>(wasm.size()), stem, metaJson.c_str(), err, sizeof(err));
            check("loadBytes with companion .json succeeds", okJson);
        }
    }

    std::printf("SUMMARY: %d passed, %d failed\n", g_pass, g_fail);
    return g_fail ? 1 : 0;
}
