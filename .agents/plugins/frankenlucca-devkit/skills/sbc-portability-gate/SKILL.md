---
name: sbc-portability-gate
description: >-
  Verifies that FrankenLucca Unleashed remains cleanly portable across Android,
  Linux ARM64 SBCs (Raspberry Pi 5 / Cortex-A76), native DAW plugins (VST3/CLAP/LV2),
  and WebAssembly /demo/ with zero platform header leaks.
---

# ARM64 SBC Portability Gate

Use this skill after changing `firmware/src/`, `platform/`, `cmake/`, or `daw/` to confirm zero Android/Windows lock-in before moving forward.

## Steps

1. **Run the SBC Portability Profile**
   ```powershell
   python tools/run_qa.py --profile sbc
   ```
   This verifies:
   - Static header-leak scan: no `#include <jni.h>`, `<android/...>`, or `<windows.h>` in `firmware/src/`.
   - Strict C11 build (`-Wall -Wextra -Werror` / `/W4 /WX`) of `platform/` including `fl_hal.h`, `fl_mc_posix.h`, and `fl_sbc_stub`.
   - CTest smoke test `fl_sbc_stub_self_test`.
   - `python tools/check_versions.py --target felucca`.

2. **Cross-Compile Check (Linux / CI / WSL with `aarch64-linux-gnu-gcc`)**
   ```bash
   cmake --preset linux-arm64-sbc
   cmake --build --preset linux-arm64-sbc
   aarch64-linux-gnu-gcc -O3 -march=armv8-a+simd -mcpu=cortex-a76 -Wall -Wextra -Werror -Ifirmware/src tests/test_fl_simd_unit.c -lm -o build/test_fl_simd_arm64
   ```
   On Windows without an ARM64 cross-compiler installed, confirm `.github/workflows/ci.yml` covers the `arm64-sbc-cross-compile` job.

3. **HAL Contract Alignment**
   Any new host capability (audio backend, MIDI transport, display resolution, storage hook, or worker thread telemetry) must be declared in `platform/fl_hal.h` first and kept free of UI framework types.

4. **Wasm & DAW Parity (when API or core tables change)**
   - Wasm `/demo/`: `python tools/build_web_emu.py` (`build/emu/felucca.wasm`).
   - DAW plugins: build & run CTest in `build/daw` against `daw/CMakeLists.txt`.
