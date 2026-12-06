#!/bin/sh
# Builds web/leeloo.wasm from core/ with the WASI SDK (https://github.com/WebAssembly/wasi-sdk).
# Usage: WASI_SDK=/path/to/wasi-sdk sh web/build_wasm.sh && python3 web/build.py leeloo
set -e
cd "$(dirname "$0")/../core"
W="${WASI_SDK:?set WASI_SDK to your wasi-sdk folder}"
EXP=""
for f in init in_a in_b out_l out_r set note_on gate process exciter_level resonator_level; do EXP="$EXP,--export=ll_$f"; done
SRC="leeloo_wasm.cc leeloo_api.cc $(find elements/dsp -name '*.cc' | sort | tr '\n' ' ') elements/resources.cc stmlib/dsp/units.cc stmlib/utils/random.cc"
"$W/bin/clang++" --target=wasm32-wasip1 --sysroot="$W/share/wasi-sysroot" -O3 -ffast-math -fno-exceptions -fno-rtti \
  -I. -DNDEBUG -DTEST -include cstdio -w -mexec-model=reactor -Wl"$EXP" -Wl,--strip-all $SRC -o ../web/leeloo.wasm
echo "built web/leeloo.wasm"
