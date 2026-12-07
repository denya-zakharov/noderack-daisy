// WASM entry for the Kick: one instance per AudioWorkletNode.
#include "../core/nr_kick.h"
static nr::Kick kick;
static float in_buf[128], out_buf[128], prm[11];
extern "C" {
__attribute__((export_name("init")))    void   init(float sr) { kick.Init(sr); }
__attribute__((export_name("in_ptr")))  float* in_ptr() { return in_buf; }
__attribute__((export_name("out_ptr"))) float* out_ptr() { return out_buf; }
__attribute__((export_name("prm_ptr"))) float* prm_ptr() { return prm; }   // pitch decay sweep drive shape click bend tone noise fm boom
__attribute__((export_name("process"))) int    process(int n, int has_gate) {
    kick.pitch = prm[0]; kick.decay = prm[1]; kick.sweep = prm[2]; kick.drive = prm[3];
    kick.shape = prm[4]; kick.click = prm[5]; kick.bend = prm[6]; kick.tone = prm[7];
    kick.noise = prm[8]; kick.fm = prm[9]; kick.boom = prm[10];
    return kick.Process(has_gate ? in_buf : nullptr, out_buf, n > 128 ? 128 : n);
}
}
