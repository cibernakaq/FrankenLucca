# FrankenLucca Unleashed — ARM64 Linux SBC Porting Guide (2027+)

> **Status:** Foundation (`Lote 0A`) — POSIX/Linux futex multi-core worker pool (`platform/fl_mc_posix.{h,c}`), portable SBC host skeleton (`platform/sbc_host_stub.c`), `aarch64-linux-gnu` CMake toolchain, and root `CMakePresets.json`.

---

## 1. Architecture Overview

The **FrankenLucca Unleashed** native core (`fm1core` ABI 6) already separates DSP/UI execution from platform audio, display, and filesystem I/O:

| Layer | Android (`FrankenLucca-Studio`) | Linux ARM64 SBC (Raspberry Pi 5 / RK3588) |
| --- | --- | --- |
| **Multi-Core Pool** | `fl_mc_posix` (`pthread` + `FUTEX_WAIT_PRIVATE` + `sysfs cpuinfo_max_freq` Big/Prime pinning) | Same `fl_mc_posix` (`pthread` + `futex` + `sched_setaffinity`; e.g. Pi 5: 3 workers + 1 coordinator = 4× Cortex-A76) |
| **Thermal / Perf Hints** | Optional `APerformanceHintSession` (`ADPF` via `libandroid.so`) | Clean no-op (`fl_mc_adpf_active() == 0`; Linux `cpufreq` `performance`/`schedutil` governor) |
| **Audio I/O** | Oboe / AAudio (`int16_t` / `float32` 128-frame blocks @ 44.1 kHz) | `fl_sbc_pull_audio_f32()` → **2027:** ALSA (`snd_pcm_hw_params`) or PipeWire (`pw_stream`) |
| **MIDI I/O** | Android MIDI (`AMidi`) | `fl_sbc_midi_in()` → **2027:** ALSA Sequencer (`snd_seq`) / PipeWire MIDI |
| **Display (`480×360` RGB565)** | `fm1core_fb()` (`RFB1` BE) → Vulkan / GLES2 / SurfaceView | `fl_sbc_surface_sync()` → **2027:** Linux DRM/KMS dumb buffer or SDL2 texture |
| **User Storage (`fs1`)** | SAF / `/sdcard/Documents/FrankenLuccaWorkspace/data/` | `fl_sbc_xdg_root()` → `$XDG_DATA_HOME/frankenlucca` or `~/.local/share/frankenlucca/` |

---

## 2. Files Added in `Lote 0A`

- [platform/fl_mc_posix.h](../platform/fl_mc_posix.h) & [platform/fl_mc_posix.c](../platform/fl_mc_posix.c): Reusable C11 multi-core worker pool (`fl_mc_init`, `fl_mc_shutdown`, `fl_mc_workers`, `fl_mc_cores`, `fl_mc_big_cores`, `fl_mc_big_pinned`, `fl_mc_submit`, `fl_mc_wait_all`, `fl_mc_get_telemetry`, `C1_ON/RUN/WAIT`, `MC_WORKERS/SUBMIT/WAIT_ALL`), with Android-only `ADPF` isolation and Win32 `CONDITION_VARIABLE` fallback.
- [platform/sbc_host_stub.c](../platform/sbc_host_stub.c): Portable ~300-line SBC reference runner (`fl_sbc_stub`) with dynamic `.fm1core` (`fm1core_get(6)`) loader, `audio_f32` pull, MIDI packet helper, XDG `fs1` storage hooks, `480×360` RGB565 surface sync, and `--self-test`.
- [platform/CMakeLists.txt](../platform/CMakeLists.txt): Zero-heavy-dependency CMake target (`fl_mc_posix`, `fl_sbc_stub`, and CTest `fl_sbc_stub_self_test`).
- [cmake/toolchains/aarch64-linux-gnu.cmake](../cmake/toolchains/aarch64-linux-gnu.cmake): Cross-compilation toolchain (`-O3 -march=armv8-a+simd`, optional `-DFELUCCA_SBC_PI5=ON` for `-mcpu=cortex-a76`).
- [CMakePresets.json](../CMakePresets.json): Root presets (`windows-x64`, `linux-x64`, `linux-arm64-sbc`).

---

## 3. Building & Testing

### Cross-Compiling for Raspberry Pi 5 / ARM64 SBC (from Linux x64 host)

Install the Debian/Ubuntu cross-compiler (`sudo apt install gcc-aarch64-linux-gnu g++-aarch64-linux-gnu cmake ninja-build`), then run:

```bash
cmake -S platform -B build/linux-arm64-sbc \
  -DCMAKE_TOOLCHAIN_FILE=cmake/toolchains/aarch64-linux-gnu.cmake \
  -DFELUCCA_SBC_PI5=ON \
  -DCMAKE_BUILD_TYPE=Release
cmake --build build/linux-arm64-sbc
```

For heterogeneous big.LITTLE SBCs (e.g., RK3588 with 4× Cortex-A76 + 4× Cortex-A55), omit `-DFELUCCA_SBC_PI5=ON` so generic `-march=armv8-a+simd` is emitted while `fl_mc_posix` dynamically pins worker threads to the `>= 70%` peak-frequency `cpuinfo_max_freq` cluster.

### Native Build on Raspberry Pi 5 / ARM64 Linux (or x86_64 Linux)

```bash
cmake -S platform -B build/platform -DCMAKE_BUILD_TYPE=Release -DFELUCCA_SBC_PI5=ON
cmake --build build/platform
ctest --test-dir build/platform --output-on-failure
```

### Windows x64 Smoke Test

```powershell
cmake -S platform -B build/platform
cmake --build build/platform --config Release
ctest --test-dir build/platform -C Release --output-on-failure
```

### Booting a Built `.fm1core` Headlessly

```bash
./build/platform/fl_sbc_stub --core /path/to/frankenlucca.fm1core --blocks 64
```

---

## 4. 2027 Roadmap (Next Steps After `Lote 0A`)

1. **Wire `fl_mc_posix` into `daw/src/fl_android_native.c`** (`Lote 0B+`) so Android and Linux SBC share one identical multi-core runtime.
2. **Build `frankenlucca.fm1core` natively for `aarch64-linux-gnu`** via a Linux `fm1core` target in `daw/CMakeLists.txt` (generating `build/gen/felucca_tables.h` + linking `mi_dsp` + `fl_mc_posix`).
3. **Audio Backend (`ALSA` / `PipeWire`)**: Feed `fl_sbc_pull_audio_f32(..., 128)` from a `SCHED_FIFO` audio callback locked to 44.1 kHz (`128` frames ≈ `2.90 ms`).
4. **Display & Input (`DRM/KMS` or `SDL2`)**: Present `fl_sbc_surface_t::rgb565_be` (`480×360` Big-Endian RGB565 → host LE/XRGB8888) and forward touchscreen/encoder/GPIO events into `fm1core_touch()` and `fm1panel_t`.
5. **Hardware Packaging**: Systemd kiosk service + `udev` rules for USB MIDI controllers and `/dev/snd` low-latency access.
