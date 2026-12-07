#!/bin/sh
# core/nr_synth.h -> kick/nr_synth.wasm -> kick/nr_synth_worklet.js (wasm embedded as base64)
cd "$(dirname "$0")/.." && . ./env.sh
emcc.exe -O3 -std=c++17 kick/wasm_synth.cpp --no-entry -sSTANDALONE_WASM -sINITIAL_MEMORY=1MB -o kick/nr_synth.wasm || exit 1
node -e "const fs=require('fs');const b=fs.readFileSync('kick/nr_synth.wasm').toString('base64');fs.writeFileSync('kick/nr_synth_worklet.js',fs.readFileSync('kick/synth_worklet_template.js','utf8').replace('__WASM_B64__',b))"
# same header must also compile for Daisy (Cortex-M7)
arm-none-eabi-g++ -mcpu=cortex-m7 -mthumb -mfpu=fpv5-d16 -mfloat-abi=hard -O2 -std=gnu++17 -fno-exceptions -Wall -x c++ -c -o /dev/null - <<'CPP' && echo "ARM: nr_synth.h compiles for Cortex-M7"
#include "core/nr_synth.h"
nr::Tone t; nr::Voice v; nr::Filter f; float o[48];
int g(){ t.Init(48000); v.Init(48000); f.Init(48000); t.Process(nullptr, nullptr, o, 48); f.Process(o, nullptr, o, 48); return v.Process(nullptr, nullptr, o, 48); }
CPP
ls -la kick/nr_synth.wasm kick/nr_synth_worklet.js
