// WASM entry for the synth tiles (core/nr_synth.h): one WebAssembly instance per AudioWorkletNode,
// the node uses one of the three DSPs. Buffers: in0 / in1 (inputs), out, prm (knob values in the order below).
#include "../core/nr_synth.h"
static nr::Tone   tone;
static nr::Voice  voice;
static nr::Filter filt;
static float in0[128], in1[128], out[128], prm[16];
static float lvl = 0.f;
extern "C" {
__attribute__((export_name("init")))    void   init(float sr) { tone.Init(sr); voice.Init(sr); filt.Init(sr); }
__attribute__((export_name("in0")))     float* in0_ptr() { return in0; }
__attribute__((export_name("in1")))     float* in1_ptr() { return in1; }
__attribute__((export_name("out")))     float* out_ptr() { return out; }
__attribute__((export_name("prm")))     float* prm_ptr() { return prm; }
// freq fine wave pw sub fm ratio level
__attribute__((export_name("tone"))) int tone_process(int n, int has0, int has1) {
    tone.freq = prm[0]; tone.fine = prm[1]; tone.wave = prm[2]; tone.pw = prm[3];
    tone.sub = prm[4]; tone.fm = prm[5]; tone.ratio = prm[6]; tone.level = prm[7];
    tone.Process(has0 ? in0 : nullptr, has1 ? in1 : nullptr, out, n); return 0;
}
// freq fine wave fold sync ratio index fbk mwave ring atk dcy envfm glide drive level
__attribute__((export_name("voice"))) int voice_process(int n, int has0, int has1) {
    voice.freq = prm[0]; voice.fine = prm[1]; voice.wave = prm[2]; voice.fold = prm[3]; voice.sync = prm[4];
    voice.ratio = prm[5]; voice.index = prm[6]; voice.fbk = prm[7]; voice.mwave = prm[8]; voice.ring = prm[9];
    voice.atk = prm[10]; voice.dcy = prm[11]; voice.envfm = prm[12]; voice.glide = prm[13]; voice.drive = prm[14]; voice.level = prm[15];
    return voice.Process(has0 ? in0 : nullptr, has1 ? in1 : nullptr, out, n);
}
// cut reso drive fenv fdcy mode
__attribute__((export_name("filter"))) int filter_process(int n, int has0, int has1) {
    filt.cutoff = prm[0]; filt.reso = prm[1]; filt.drive = prm[2]; filt.env = prm[3]; filt.dcy = prm[4]; filt.mode = (int)(prm[5] + 0.5f);
    return filt.Process(has0 ? in0 : nullptr, has1 ? in1 : nullptr, out, n);
}
__attribute__((export_name("env"))) float env(int which) { return which == 1 ? voice.Env() : filt.Env(); }
}
