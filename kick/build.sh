#!/bin/sh
# core/nr_kick.h -> kick/nr_kick.wasm -> kick/nr_wasm_worklet.js (wasm embedded as base64)
cd "$(dirname "$0")/.." && . ./env.sh
emcc.exe -O3 -std=c++17 kick/wasm_kick.cpp --no-entry -sSTANDALONE_WASM -sINITIAL_MEMORY=1MB -o kick/nr_kick.wasm || exit 1
node -e "const fs=require('fs');const b=fs.readFileSync('kick/nr_kick.wasm').toString('base64');fs.writeFileSync('kick/nr_wasm_worklet.js',fs.readFileSync('kick/worklet_template.js','utf8').replace('__WASM_B64__',b))"
# same header must also compile for Daisy (Cortex-M7)
arm-none-eabi-g++ -mcpu=cortex-m7 -mthumb -mfpu=fpv5-d16 -mfloat-abi=hard -O2 -std=gnu++17 -fno-exceptions -x c++ -c -o /dev/null - <<'CPP' && echo "ARM: nr_kick.h compiles for Cortex-M7"
#include "core/nr_kick.h"
nr::Kick k; float o[48]; int f(){ k.Init(48000); return k.Process(nullptr, o, 48); }
CPP
ls -la kick/nr_kick.wasm kick/nr_wasm_worklet.js
