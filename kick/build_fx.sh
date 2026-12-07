#!/bin/sh
# core/nr_fx.h -> kick/nr_fx.wasm -> kick/nr_fx_worklet.js (wasm embedded as base64)
cd "$(dirname "$0")/.." && . ./env.sh
emcc.exe -O3 -std=c++17 kick/wasm_fx.cpp --no-entry -sSTANDALONE_WASM -sINITIAL_MEMORY=2MB -o kick/nr_fx.wasm || exit 1
node -e "const fs=require('fs');const b=fs.readFileSync('kick/nr_fx.wasm').toString('base64');fs.writeFileSync('kick/nr_fx_worklet.js',fs.readFileSync('kick/fx_worklet_template.js','utf8').replace('__WASM_B64__',b))"
arm-none-eabi-g++ -mcpu=cortex-m7 -mthumb -mfpu=fpv5-d16 -mfloat-abi=hard -O2 -std=gnu++17 -fno-exceptions -Wall -x c++ -c -o /dev/null - <<'CPP' && echo "ARM: nr_fx.h compiles for Cortex-M7"
#include "core/nr_fx.h"
static nr::Reverb v; nr::Compressor c; float a[48], b[48];
void g(){ v.Init(48000); c.Init(48000); v.Process(a, a, a, b, 48); c.Process(a, b, nullptr, a, b, 48); }
CPP
ls -la kick/nr_fx.wasm kick/nr_fx_worklet.js
