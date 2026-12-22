#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
# Felucca Unleashed in the browser: firmware + MI C++ DSP (web/emu/felucca_web.c), compiled
# to WebAssembly with Emscripten, plus the page.
#   web/emu/build.sh   ->  build/emu/{index.html, worklet.js, felucca.wasm, fonts/}
set -e
cd "$(dirname "$0")/../.."
[ -f build/gen/felucca_tables.h ] || { echo "emu: run ./build.sh once first (build/gen)"; exit 1; }
command -v emcc >/dev/null 2>&1 || { echo "emu: no emcc (Emscripten)"; exit 1; }
command -v em++ >/dev/null 2>&1 || { echo "emu: no em++ (Emscripten)"; exit 1; }
VERSION=$(sed -n 's/^#define FELUCCA_VERSION "\([^"]*\)".*/\1/p' firmware/src/felucca.c | head -n 1)
OPT="${EMU_OPT:--O2}"
CFLAGS_EXTRA="${EMU_CFLAGS:--msimd128}"
MI_DIR="firmware/src/unleashed/mi"
mkdir -p build/emu/fonts build/emu/mi_obj

MI_SRCS="
mi_synth.cc mi_fx.cc ul_neural_ddsp.cc
stmlib/dsp/atan.cc stmlib/dsp/units.cc stmlib/utils/random.cc
plaits/resources.cc plaits/dsp/chords/chord_bank.cc
plaits/dsp/engine/bass_drum_engine.cc plaits/dsp/engine/fm_engine.cc
plaits/dsp/engine/grain_engine.cc plaits/dsp/engine/hi_hat_engine.cc
plaits/dsp/engine/modal_engine.cc plaits/dsp/engine/noise_engine.cc
plaits/dsp/engine/particle_engine.cc plaits/dsp/engine/snare_drum_engine.cc
plaits/dsp/engine/speech_engine.cc plaits/dsp/engine/string_engine.cc
plaits/dsp/engine/virtual_analog_engine.cc
plaits/dsp/engine2/chiptune_engine.cc plaits/dsp/engine2/phase_distortion_engine.cc
plaits/dsp/engine2/six_op_engine.cc plaits/dsp/engine2/string_machine_engine.cc
plaits/dsp/engine2/virtual_analog_vcf_engine.cc plaits/dsp/engine2/wave_terrain_engine.cc
plaits/dsp/fm/algorithms.cc plaits/dsp/fm/dx_units.cc
plaits/dsp/physical_modelling/modal_voice.cc plaits/dsp/physical_modelling/resonator.cc
plaits/dsp/physical_modelling/string.cc plaits/dsp/physical_modelling/string_voice.cc
plaits/dsp/speech/lpc_speech_synth.cc plaits/dsp/speech/lpc_speech_synth_controller.cc
plaits/dsp/speech/lpc_speech_synth_phonemes.cc plaits/dsp/speech/lpc_speech_synth_words.cc
plaits/dsp/speech/naive_speech_synth.cc plaits/dsp/speech/sam_speech_synth.cc
elements/resources.cc elements/dsp/multistage_envelope.cc elements/dsp/ominous_voice.cc
rings/resources.cc rings/dsp/fm_voice.cc rings/dsp/part.cc rings/dsp/resonator.cc rings/dsp/string.cc
braids/analog_oscillator.cc braids/digital_oscillator.cc braids/macro_oscillator.cc braids/resources.cc
beads/resources.cc beads/dsp/delay_clock.cc beads/dsp/delay_controller.cc beads/dsp/mu_law.cc
beads/dsp/processor.cc beads/dsp/synth.cc beads/dsp/trigger_generator.cc
clouds/resources.cc clouds/dsp/correlator.cc clouds/dsp/granular_processor.cc clouds/dsp/mu_law.cc
clouds/dsp/pvoc/frame_transformation.cc clouds/dsp/pvoc/phase_vocoder.cc clouds/dsp/pvoc/stft.cc
warps/resources.cc warps/dsp/filter_bank.cc warps/dsp/modulator.cc warps/dsp/oscillator.cc warps/dsp/vocoder.cc
"

MI_OBJS=""
for rel in $MI_SRCS; do
    obj="build/emu/mi_obj/$(printf '%s' "$rel" | tr '/' '_').o"
    MI_OBJS="$MI_OBJS $obj"
    if [ ! -f "$obj" ] || [ "$MI_DIR/$rel" -nt "$obj" ]; then
        # shellcheck disable=SC2086
        em++ $OPT -ffp-contract=off -std=c++17 -w $CFLAGS_EXTRA -DTEST=1 -D_USE_MATH_DEFINES -DRTNEURAL_STL=1 \
            "-I$MI_DIR" -Ithird_party -Ithird_party/signalsmith-dsp -Ithird_party/signalsmith-stretch -Ithird_party/chowdsp_wdf/single_include -Ithird_party/RTNeural -c "$MI_DIR/$rel" -o "$obj"
    fi
done

# shellcheck disable=SC2086
emcc $OPT -ffp-contract=off -std=gnu99 -w $CFLAGS_EXTRA \
    "-DFELUCCA_VERSION=\"$VERSION\"" -DFELUCCA_UNLEASHED=1 -Ibuild/gen -Ithird_party -Ithird_party/audio_decoders -Ifirmware/src -Ifirmware/hal -Ifirmware/bsp/chip -Ifirmware/bsp/boards/fm1 \
    -c web/emu/felucca_web.c -o build/emu/felucca_web.o

# shellcheck disable=SC2086
em++ $OPT $CFLAGS_EXTRA --no-entry -sSTANDALONE_WASM -sSTACK_SIZE=1048576 -sINITIAL_MEMORY=100663296 -sFILESYSTEM=0 \
    build/emu/felucca_web.o $MI_OBJS -o build/emu/felucca.wasm

[ "${EMU_PREVIEW:-1}" = 0 ] && PREVIEW='' || PREVIEW=' (preview)'
sed -e "s/@VERSION@/$VERSION/g" -e "s/@PREVIEW@/$PREVIEW/g" web/emu/index.html > build/emu/index.html
cp web/emu/worklet.js build/emu/
cp web/emu/fonts/DotGothic16-subset.woff web/emu/fonts/OFL.txt build/emu/fonts/
echo "emu: build/emu ($(wc -c < build/emu/felucca.wasm | tr -d ' ') B wasm, $VERSION)"
