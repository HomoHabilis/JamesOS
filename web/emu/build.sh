#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# Build JamesOS for the browser: build/web/jamesos-fm1.wasm and build/web/jamesos-smk37.wasm.
# The real application and its sound engines, on the host platform (tests/host.c), with the small C library
# in web/emu/libc. Needs LLVM with the wasm32 target and wasm-ld (macOS with Homebrew: llvm@22 and lld@22).
#   sh web/emu/build.sh [fm1|smk37 ...]
set -eu
cd "$(dirname "$0")/../.."
CLANG=${CLANG:-$( [ -x /usr/local/opt/llvm@22/bin/clang ] && echo /usr/local/opt/llvm@22/bin/clang || echo clang )}
WASM_LD=${WASM_LD:-$( [ -x /usr/local/opt/lld@22/bin/wasm-ld ] && echo /usr/local/opt/lld@22/bin/wasm-ld || echo wasm-ld )}
JOBS=${BR_DSP_JOBS:-4}
OUT=build/web
OBJ=$OUT/obj
mkdir -p "$OBJ"
export CLANG OBJ
COMMON="--target=wasm32 -O2 -ffreestanding -fbuiltin -fno-math-errno -nostdlib -mbulk-memory -msign-ext -mnontrapping-fptoint -w -isystem web/emu/libc/include"
export COMMON

# The host test flags (tests/run_pattern_arranger_ui.py) and the defines of the instrument builds.
FLAGS="-std=c11 -fwrapv -DBR_ENABLE_PLAITS=1 -DFM1_NATIVE_OUTPUT_32K=0 -DFM1_NATIVE_OUTPUT_48K=0
 -DBR_AUDIO_INTERNAL_BLOCK160=0 -DBR_AUDIO_INTERNAL_BLOCK256=1 -DPLAITS_INTERNAL_SAMPLE_RATE=44100
 -DFM1_PLAITS_SOURCE_RATE_32K=0 -DFM1_PLAITS_SOURCE_RATE_44100=1 -DFM1_PLAITS_SOURCE_RATE_38400=0
 -DFM1_PLAITS_SOURCE_RATE_48000=0 -DFM1_PLAITS_SRC_LAGRANGE4=0 -DFM1_PLAITS_SRC_FLOAT_PHASE_FRACTION=0
 -DFM1_PLAITS_PHASE_LUT=0 -DBR_FX_RATE_SIGNED_441_RECIP=0 -DBR_FX_TAPE_WOW_DELTA_LUT=0
 -DBR_AUDIO_FOREGROUND_FIXED8_PLAN=0 -DRV2_LINE_STRUCT=1 -DBR_MODEL_MOD=1 -Ifirmware/src -Ifirmware/gen"

"$CLANG" $COMMON -std=c11 -c web/emu/libc/libc.c -o "$OBJ/libc.o"
for target in ${*:-fm1 smk37}; do
    case "$target" in
        fm1) PRODUCT="-DBR_CAP_POLY=1" ;;
        smk37) PRODUCT="-DBR_PRODUCT=BR_PRODUCT_ID_SMK37" ;;
        *) echo "build.sh: unknown target $target" >&2; exit 2 ;;
    esac
    mkdir -p "$OBJ/$target"
    export PRODUCT
    # The sound engines (C++), per product: the same sources and defines as tools/build_braids_host.sh.
    if [ ! -f "$OBJ/$target/dsp.stamp" ] || [ -n "$(find firmware/plaits firmware/plaits_kit firmware/plaits_port firmware/braids web/emu/libc/include -newer "$OBJ/$target/dsp.stamp" -type f | head -1)" ]; then
        rm -f "$OBJ/$target"/dsp_*.o
        {
            for src in firmware/braids/braids_c_api.cc firmware/braids/upstream/braids/analog_oscillator.cc \
                firmware/braids/upstream/braids/digital_oscillator.cc firmware/braids/upstream/braids/macro_oscillator.cc \
                firmware/braids/upstream/braids/resources.cc; do
                echo "braids $src $OBJ/$target/dsp_braids_$(basename "$src" .cc).o"
            done
            for src in firmware/plaits/plaits_c_api.cc firmware/plaits_kit/plaits_kit_c_api.cc \
                $(find firmware/plaits/upstream/plaits firmware/plaits/upstream/stmlib -name '*.cc' -type f | sort); do
                rel=${src#firmware/plaits/}
                rel=${rel#firmware/plaits_kit/}
                echo "plaits $src $OBJ/$target/dsp_plaits_$(printf '%s' "$rel" | tr '/' '_').o"
            done
        } | xargs -L 1 -P "$JOBS" sh -c '
            kind=$1; src=$2; obj=$3
            if [ "$kind" = braids ]; then
                exec "$CLANG" $COMMON $PRODUCT -x c++ -std=c++14 -fwrapv -fno-exceptions -fno-rtti -fno-threadsafe-statics \
                    -Ifirmware/braids/upstream -Ifirmware/braids -c "$src" -o "$obj"
            else
                exec "$CLANG" $COMMON $PRODUCT -x c++ -std=c++14 -DTEST -ffp-contract=off -fno-exceptions -fno-rtti \
                    -fno-threadsafe-statics -Dstmlib=plaits_stmlib \
                    -Ifirmware/plaits -Ifirmware/src -Ifirmware/plaits/upstream -Ifirmware/braids/upstream -c "$src" -o "$obj"
            fi' _
        touch "$OBJ/$target/dsp.stamp"
    fi
    # shellcheck disable=SC2086
    "$CLANG" $COMMON $FLAGS $PRODUCT -c firmware/src/audio_fixed8_plan_unit.c -o "$OBJ/planner-$target.o"
    # shellcheck disable=SC2086
    "$CLANG" $COMMON $FLAGS $PRODUCT -c web/emu/emu.c -o "$OBJ/emu-$target.o"
    "$WASM_LD" --no-entry --gc-sections --strip-all --import-undefined --export=__wasm_call_ctors \
        -z stack-size=1048576 "$OBJ/emu-$target.o" "$OBJ/planner-$target.o" "$OBJ/$target"/dsp_*.o "$OBJ/libc.o" \
        -o "$OUT/jamesos-$target.wasm"
done
ls -l "$OUT"/*.wasm
