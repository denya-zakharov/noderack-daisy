#!/bin/sh
cd "$(dirname "$0")" && . ./env.sh
S=DaisySP/Source; INC=$(find $S -type d | sed 's/^/-I/' | tr '\n' ' ')
emcc.exe -O3 -std=c++17 -include cstdlib $INC web/wasm_entry.cpp $S/Synthesis/oscillator.cpp $S/Filters/svf.cpp \
  --no-entry -sSTANDALONE_WASM -sINITIAL_MEMORY=1MB -o web/nr_core.wasm
