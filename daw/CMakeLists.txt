# SPDX-License-Identifier: GPL-3.0-only
cmake_minimum_required(VERSION 3.20)
project(FrankenLuccaDAW VERSION 5.71.0 LANGUAGES C CXX)
add_compile_definitions(FL_DAW_VERSION_STR="${PROJECT_VERSION}")

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

get_filename_component(FELUCCA_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/.." ABSOLUTE)
set(FELUCCA_GEN_DIR "${FELUCCA_ROOT}/build/gen")
set(FELUCCA_MI_DIR  "${FELUCCA_ROOT}/firmware/src/unleashed/mi")

if(NOT EXISTS "${FELUCCA_GEN_DIR}/felucca_tables.h")
    message(FATAL_ERROR "Missing ${FELUCCA_GEN_DIR}/felucca_tables.h. Generate build/gen tables first.")
endif()

# ---------- Mutable Instruments C++ DSP static library ----------
set(MI_SOURCES
    "${FELUCCA_MI_DIR}/mi_synth.cc"
    "${FELUCCA_MI_DIR}/mi_fx.cc"
    "${FELUCCA_MI_DIR}/ul_neural_ddsp.cc"
    "${FELUCCA_MI_DIR}/stmlib/dsp/atan.cc"
    "${FELUCCA_MI_DIR}/stmlib/dsp/units.cc"
    "${FELUCCA_MI_DIR}/stmlib/utils/random.cc"
    "${FELUCCA_MI_DIR}/plaits/resources.cc"
    "${FELUCCA_MI_DIR}/plaits/dsp/chords/chord_bank.cc"
    "${FELUCCA_MI_DIR}/plaits/dsp/engine/bass_drum_engine.cc"
    "${FELUCCA_MI_DIR}/plaits/dsp/engine/fm_engine.cc"
    "${FELUCCA_MI_DIR}/plaits/dsp/engine/grain_engine.cc"
    "${FELUCCA_MI_DIR}/plaits/dsp/engine/hi_hat_engine.cc"
    "${FELUCCA_MI_DIR}/plaits/dsp/engine/modal_engine.cc"
    "${FELUCCA_MI_DIR}/plaits/dsp/engine/noise_engine.cc"
    "${FELUCCA_MI_DIR}/plaits/dsp/engine/particle_engine.cc"
    "${FELUCCA_MI_DIR}/plaits/dsp/engine/snare_drum_engine.cc"
    "${FELUCCA_MI_DIR}/plaits/dsp/engine/speech_engine.cc"
    "${FELUCCA_MI_DIR}/plaits/dsp/engine/string_engine.cc"
    "${FELUCCA_MI_DIR}/plaits/dsp/engine/virtual_analog_engine.cc"
    "${FELUCCA_MI_DIR}/plaits/dsp/engine2/chiptune_engine.cc"
    "${FELUCCA_MI_DIR}/plaits/dsp/engine2/phase_distortion_engine.cc"
    "${FELUCCA_MI_DIR}/plaits/dsp/engine2/six_op_engine.cc"
    "${FELUCCA_MI_DIR}/plaits/dsp/engine2/string_machine_engine.cc"
    "${FELUCCA_MI_DIR}/plaits/dsp/engine2/virtual_analog_vcf_engine.cc"
    "${FELUCCA_MI_DIR}/plaits/dsp/engine2/wave_terrain_engine.cc"
    "${FELUCCA_MI_DIR}/plaits/dsp/fm/algorithms.cc"
    "${FELUCCA_MI_DIR}/plaits/dsp/fm/dx_units.cc"
    "${FELUCCA_MI_DIR}/plaits/dsp/physical_modelling/modal_voice.cc"
    "${FELUCCA_MI_DIR}/plaits/dsp/physical_modelling/resonator.cc"
    "${FELUCCA_MI_DIR}/plaits/dsp/physical_modelling/string.cc"
    "${FELUCCA_MI_DIR}/plaits/dsp/physical_modelling/string_voice.cc"
    "${FELUCCA_MI_DIR}/plaits/dsp/speech/lpc_speech_synth.cc"
    "${FELUCCA_MI_DIR}/plaits/dsp/speech/lpc_speech_synth_controller.cc"
    "${FELUCCA_MI_DIR}/plaits/dsp/speech/lpc_speech_synth_phonemes.cc"
    "${FELUCCA_MI_DIR}/plaits/dsp/speech/lpc_speech_synth_words.cc"
    "${FELUCCA_MI_DIR}/plaits/dsp/speech/naive_speech_synth.cc"
    "${FELUCCA_MI_DIR}/plaits/dsp/speech/sam_speech_synth.cc"
    "${FELUCCA_MI_DIR}/elements/resources.cc"
    "${FELUCCA_MI_DIR}/elements/dsp/multistage_envelope.cc"
    "${FELUCCA_MI_DIR}/elements/dsp/ominous_voice.cc"
    "${FELUCCA_MI_DIR}/rings/resources.cc"
    "${FELUCCA_MI_DIR}/rings/dsp/fm_voice.cc"
    "${FELUCCA_MI_DIR}/rings/dsp/part.cc"
    "${FELUCCA_MI_DIR}/rings/dsp/resonator.cc"
    "${FELUCCA_MI_DIR}/rings/dsp/string.cc"
    "${FELUCCA_MI_DIR}/braids/analog_oscillator.cc"
    "${FELUCCA_MI_DIR}/braids/digital_oscillator.cc"
    "${FELUCCA_MI_DIR}/braids/macro_oscillator.cc"
    "${FELUCCA_MI_DIR}/braids/resources.cc"
    "${FELUCCA_MI_DIR}/beads/resources.cc"
    "${FELUCCA_MI_DIR}/beads/dsp/delay_clock.cc"
    "${FELUCCA_MI_DIR}/beads/dsp/delay_controller.cc"
    "${FELUCCA_MI_DIR}/beads/dsp/mu_law.cc"
    "${FELUCCA_MI_DIR}/beads/dsp/processor.cc"
    "${FELUCCA_MI_DIR}/beads/dsp/synth.cc"
    "${FELUCCA_MI_DIR}/beads/dsp/trigger_generator.cc"
    "${FELUCCA_MI_DIR}/clouds/resources.cc"
    "${FELUCCA_MI_DIR}/clouds/dsp/correlator.cc"
    "${FELUCCA_MI_DIR}/clouds/dsp/granular_processor.cc"
    "${FELUCCA_MI_DIR}/clouds/dsp/mu_law.cc"
    "${FELUCCA_MI_DIR}/clouds/dsp/pvoc/frame_transformation.cc"
    "${FELUCCA_MI_DIR}/clouds/dsp/pvoc/phase_vocoder.cc"
    "${FELUCCA_MI_DIR}/clouds/dsp/pvoc/stft.cc"
    "${FELUCCA_MI_DIR}/warps/resources.cc"
    "${FELUCCA_MI_DIR}/warps/dsp/filter_bank.cc"
    "${FELUCCA_MI_DIR}/warps/dsp/modulator.cc"
    "${FELUCCA_MI_DIR}/warps/dsp/oscillator.cc"
    "${FELUCCA_MI_DIR}/warps/dsp/vocoder.cc"
)

add_library(mi_dsp STATIC ${MI_SOURCES})
target_include_directories(mi_dsp PRIVATE
    "${FELUCCA_MI_DIR}"
    "${FELUCCA_ROOT}/third_party"
    "${FELUCCA_ROOT}/third_party/signalsmith-dsp"
    "${FELUCCA_ROOT}/third_party/signalsmith-stretch"
    "${FELUCCA_ROOT}/third_party/chowdsp_wdf/single_include"
    "${FELUCCA_ROOT}/third_party/RTNeural"
)
target_compile_definitions(mi_dsp PRIVATE TEST=1 _USE_MATH_DEFINES RTNEURAL_STL=1)
if(MSVC)
    target_compile_options(mi_dsp PRIVATE /O2 /w)
else()
    target_compile_options(mi_dsp PRIVATE -O2 -w)
endif()

# ---------- wasm3 v0.5.0 + UserDSP 3-ABI sandbox ----------
set(FELUCCA_W3_DIR "${FELUCCA_ROOT}/third_party/wasm3/source")
add_library(wasm3 STATIC
    "${FELUCCA_W3_DIR}/m3_bind.c"
    "${FELUCCA_W3_DIR}/m3_code.c"
    "${FELUCCA_W3_DIR}/m3_compile.c"
    "${FELUCCA_W3_DIR}/m3_core.c"
    "${FELUCCA_W3_DIR}/m3_emit.c"
    "${FELUCCA_W3_DIR}/m3_env.c"
    "${FELUCCA_W3_DIR}/m3_exec.c"
    "${FELUCCA_W3_DIR}/m3_function.c"
    "${FELUCCA_W3_DIR}/m3_info.c"
    "${FELUCCA_W3_DIR}/m3_module.c"
    "${FELUCCA_W3_DIR}/m3_optimize.c"
    "${FELUCCA_W3_DIR}/m3_parse.c"
)
target_include_directories(wasm3 PUBLIC "${FELUCCA_W3_DIR}")
target_compile_definitions(wasm3 PRIVATE NASSERTS)
if(MSVC)
    target_compile_options(wasm3 PRIVATE /O2 /w)
else()
    target_compile_options(wasm3 PRIVATE -std=gnu11 -O3 -ffast-math -fno-math-errno -UDEBUG -fomit-frame-pointer -fno-stack-check -fno-stack-protector -w)
endif()

# ---------- Shared Felucca Unleashed native C core ----------
option(FELUCCA_SBC_PI5 "Enable Raspberry Pi 5 (Cortex-A76) tuning flags on ARM64 Linux" OFF)

add_library(fl_daw_core STATIC
    "${CMAKE_CURRENT_SOURCE_DIR}/src/fl_daw_core.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/third_party/mts_esp/libMTSClient.cpp"
    "${FELUCCA_ROOT}/firmware/src/unleashed/userdsp_wasm.cpp"
)
target_include_directories(fl_daw_core PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include")
target_include_directories(fl_daw_core PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/third_party/mts_esp"
    "${FELUCCA_GEN_DIR}"
    "${FELUCCA_ROOT}/platform"
    "${FELUCCA_ROOT}/firmware/src"
    "${FELUCCA_ROOT}/firmware/hal"
    "${FELUCCA_ROOT}/firmware/bsp/chip"
    "${FELUCCA_ROOT}/firmware/bsp/boards/fm1"
    "${FELUCCA_ROOT}/third_party"
    "${FELUCCA_ROOT}/third_party/audio_decoders"
    "${FELUCCA_W3_DIR}"
)
target_compile_definitions(fl_daw_core PRIVATE FL_USERDSP_WASM=1)
if(MSVC)
    target_compile_options(fl_daw_core PRIVATE /O2)
    set_source_files_properties(
        "${CMAKE_CURRENT_SOURCE_DIR}/src/fl_daw_core.c"
        "${CMAKE_CURRENT_SOURCE_DIR}/third_party/mts_esp/libMTSClient.cpp"
        PROPERTIES COMPILE_OPTIONS "/w")
    set_source_files_properties("${FELUCCA_ROOT}/firmware/src/unleashed/userdsp_wasm.cpp"
        PROPERTIES COMPILE_OPTIONS "/W3")
else()
    target_compile_options(fl_daw_core PRIVATE -O3 -fno-math-errno -ffp-contract=off)
    set_source_files_properties(
        "${CMAKE_CURRENT_SOURCE_DIR}/src/fl_daw_core.c"
        "${CMAKE_CURRENT_SOURCE_DIR}/third_party/mts_esp/libMTSClient.cpp"
        PROPERTIES COMPILE_OPTIONS "-w")
    set_source_files_properties("${FELUCCA_ROOT}/firmware/src/unleashed/userdsp_wasm.cpp"
        PROPERTIES COMPILE_OPTIONS "-Wall;-Wextra;-Wno-unused-parameter;-Wno-unused-function")
    if(FELUCCA_SBC_PI5 AND CMAKE_SYSTEM_PROCESSOR MATCHES "aarch64|arm64|ARM64")
        target_compile_options(fl_daw_core PRIVATE -mcpu=cortex-a76)
    endif()
endif()
target_link_libraries(fl_daw_core PUBLIC mi_dsp wasm3)
if(UNIX AND NOT ANDROID)
    find_package(Threads REQUIRED)
    target_link_libraries(fl_daw_core PUBLIC Threads::Threads)
    if(NOT APPLE)
        target_link_libraries(fl_daw_core PUBLIC m ${CMAKE_DL_LIBS})
    endif()
elseif(ANDROID)
    target_link_libraries(fl_daw_core PUBLIC ${CMAKE_DL_LIBS})
endif()

# ---------- Shared Native C++ DAW GUI (Win32 Direct2D / Linux X11+Cairo) ----------
if(WIN32)
    set(FL_GUI_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/gui/fl_daw_gui_win32.cpp")
    set(FL_LV2_UI_TYPE "ui:WindowsUI")
elseif(UNIX AND NOT APPLE)
    set(FL_GUI_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/gui/fl_daw_gui_x11.cpp")
    set(FL_LV2_UI_TYPE "ui:X11UI")
endif()

add_library(fl_daw_gui STATIC ${FL_GUI_SOURCES})
if(MSVC)
    target_compile_options(fl_daw_gui PRIVATE /W3)
else()
    target_compile_options(fl_daw_gui PRIVATE -Wall -Wextra -Wno-unused-parameter)
endif()
target_include_directories(fl_daw_gui PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}/gui"
    "${CMAKE_CURRENT_SOURCE_DIR}/include"
)
target_link_libraries(fl_daw_gui PUBLIC fl_daw_core)
if(WIN32)
    target_link_libraries(fl_daw_gui PUBLIC d2d1 dwrite windowscodecs ole32 user32 gdi32)
elseif(UNIX AND NOT APPLE)
    find_package(PkgConfig REQUIRED)
    pkg_check_modules(FL_X11_CAIRO REQUIRED x11 cairo)
    target_include_directories(fl_daw_gui PRIVATE ${FL_X11_CAIRO_INCLUDE_DIRS})
    target_link_libraries(fl_daw_gui PUBLIC ${FL_X11_CAIRO_LIBRARIES})
endif()

# ---------- 1. CLAP Plugin (MIT ABI + GPLv3 Core -> FrankenLucca.clap) ----------
add_library(fl_clap SHARED "${CMAKE_CURRENT_SOURCE_DIR}/src/fl_clap.c")
if(MSVC)
    target_compile_options(fl_clap PRIVATE /W3)
else()
    target_compile_options(fl_clap PRIVATE -Wall -Wextra -Wno-unused-parameter)
endif()
target_link_libraries(fl_clap PRIVATE fl_daw_gui)
set_target_properties(fl_clap PROPERTIES
    OUTPUT_NAME "FrankenLucca"
    PREFIX ""
    SUFFIX ".clap"
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}"
    LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}"
    ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/implib/clap"
)

# ---------- 2. LV2 Plugin (ISC ABI + GPLv3 Core -> frankenlucca.lv2/) ----------
set(FL_LV2_BUNDLE "${CMAKE_BINARY_DIR}/frankenlucca.lv2")
if(WIN32)
    set(FL_LV2_BINARY "frankenlucca.dll")
else()
    set(FL_LV2_BINARY "frankenlucca.so")
endif()

add_library(fl_lv2 SHARED "${CMAKE_CURRENT_SOURCE_DIR}/src/fl_lv2.c")
if(MSVC)
    target_compile_options(fl_lv2 PRIVATE /W3)
else()
    target_compile_options(fl_lv2 PRIVATE -Wall -Wextra -Wno-unused-parameter)
endif()
target_link_libraries(fl_lv2 PRIVATE fl_daw_gui)
set_target_properties(fl_lv2 PROPERTIES
    OUTPUT_NAME "frankenlucca"
    PREFIX ""
    RUNTIME_OUTPUT_DIRECTORY "${FL_LV2_BUNDLE}"
    LIBRARY_OUTPUT_DIRECTORY "${FL_LV2_BUNDLE}"
    ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/implib/lv2"
)
configure_file(
    "${CMAKE_CURRENT_SOURCE_DIR}/lv2/manifest.ttl.in"
    "${FL_LV2_BUNDLE}/manifest.ttl"
    @ONLY
)
configure_file(
    "${CMAKE_CURRENT_SOURCE_DIR}/lv2/frankenlucca.ttl"
    "${FL_LV2_BUNDLE}/frankenlucca.ttl"
    COPYONLY
)

# ---------- 3. VST3 Plugin (GPLv3 COM ABI -> FrankenLucca.vst3/Contents/<arch>-<os>/) ----------
if(WIN32)
    set(FL_VST3_ARCH_DIR "x86_64-win")
    set(FL_VST3_SUFFIX ".vst3")
elseif(CMAKE_SYSTEM_PROCESSOR MATCHES "aarch64|arm64|ARM64")
    set(FL_VST3_ARCH_DIR "aarch64-linux")
    set(FL_VST3_SUFFIX ".so")
else()
    set(FL_VST3_ARCH_DIR "x86_64-linux")
    set(FL_VST3_SUFFIX ".so")
endif()

set(FL_VST3_BUNDLE "${CMAKE_BINARY_DIR}/FrankenLucca.vst3")
set(FL_VST3_BIN_DIR "${FL_VST3_BUNDLE}/Contents/${FL_VST3_ARCH_DIR}")

add_library(fl_vst3 SHARED "${CMAKE_CURRENT_SOURCE_DIR}/src/fl_vst3.cpp")
if(MSVC)
    target_compile_options(fl_vst3 PRIVATE /W3)
else()
    target_compile_options(fl_vst3 PRIVATE -Wall -Wextra -Wno-unused-parameter)
endif()
target_link_libraries(fl_vst3 PRIVATE fl_daw_gui)
set_target_properties(fl_vst3 PROPERTIES
    OUTPUT_NAME "FrankenLucca"
    PREFIX ""
    SUFFIX "${FL_VST3_SUFFIX}"
    RUNTIME_OUTPUT_DIRECTORY "${FL_VST3_BIN_DIR}"
    LIBRARY_OUTPUT_DIRECTORY "${FL_VST3_BIN_DIR}"
    ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/implib/vst3"
)
configure_file(
    "${CMAKE_CURRENT_SOURCE_DIR}/vst3/moduleinfo.json"
    "${FL_VST3_BUNDLE}/Contents/Resources/moduleinfo.json"
    COPYONLY
)

# ---------- 4. Dynamic-Library DAW Host Validator & CTest ----------
enable_testing()
add_executable(test_daw_plugins "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_daw_plugins.c")
target_include_directories(test_daw_plugins PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")
if(UNIX AND NOT APPLE)
    target_link_libraries(test_daw_plugins PRIVATE dl m)
elseif(WIN32)
    # LoadLibraryA / GetProcAddress in kernel32
endif()
add_dependencies(test_daw_plugins fl_clap fl_lv2 fl_vst3)
add_test(
    NAME test_daw_plugins
    COMMAND test_daw_plugins
        "$<TARGET_FILE:fl_clap>"
        "$<TARGET_FILE:fl_vst3>"
        "$<TARGET_FILE:fl_lv2>"
)

add_executable(test_daw_core_mc "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_daw_plugins.c")
target_compile_definitions(test_daw_core_mc PRIVATE
    FL_DAW_CORE_DIRECT_TEST=1
    FL_DAW_BUILD_DIR="${CMAKE_BINARY_DIR}"
)
target_link_libraries(test_daw_core_mc PRIVATE fl_daw_gui)
if(UNIX AND NOT APPLE)
    target_link_libraries(test_daw_core_mc PRIVATE m)
endif()
add_test(
    NAME test_daw_core_mc
    COMMAND test_daw_core_mc
    WORKING_DIRECTORY "${CMAKE_BINARY_DIR}"
)

add_executable(test_userdsp_3abi "${FELUCCA_ROOT}/tests/test_userdsp_3abi.cpp")
target_include_directories(test_userdsp_3abi PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/include"
    "${FELUCCA_ROOT}/firmware/src"
)
target_compile_definitions(test_userdsp_3abi PRIVATE FL_USERDSP_WASM=1)
target_link_libraries(test_userdsp_3abi PRIVATE fl_daw_core)
if(UNIX AND NOT APPLE)
    target_link_libraries(test_userdsp_3abi PRIVATE m)
endif()
add_test(
    NAME test_userdsp_3abi
    COMMAND test_userdsp_3abi
)

add_executable(test_faust_examples_wasm3 "${FELUCCA_ROOT}/tests/test_faust_examples_wasm3.cpp")
target_include_directories(test_faust_examples_wasm3 PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/include"
    "${FELUCCA_ROOT}/firmware/src"
)
target_compile_definitions(test_faust_examples_wasm3 PRIVATE FL_USERDSP_WASM=1)
target_link_libraries(test_faust_examples_wasm3 PRIVATE fl_daw_core)
if(UNIX AND NOT APPLE)
    target_link_libraries(test_faust_examples_wasm3 PRIVATE m)
endif()
add_test(
    NAME test_faust_examples_wasm3
    COMMAND test_faust_examples_wasm3
)
