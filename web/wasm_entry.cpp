// WASM entry: exposes the shared core to an AudioWorklet.
#include "../core/nr_core.h"
static nr::Patch patch;
static float outbuf[128];
extern "C" {
__attribute__((export_name("nr_init")))      void   nr_init(float sr) { patch.Init(sr); }
__attribute__((export_name("nr_set")))       void   nr_set(int id, float v) { patch.SetParam(id, v); }
__attribute__((export_name("nr_set_norm")))  void   nr_set_norm(int id, float n) { patch.SetParamNorm(id, n); }
__attribute__((export_name("nr_process")))   float* nr_process(int n) { patch.Process(outbuf, n > 128 ? 128 : n); return outbuf; }
}
