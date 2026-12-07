// WASM entry for the effect tiles (core/nr_fx.h): one instance per AudioWorkletNode, stereo in / stereo out + sidechain.
#include "../core/nr_fx.h"
static nr::Reverb     verb;
static nr::Compressor comp;
static float inL[128], inR[128], side[128], outL[128], outR[128], prm[8];
extern "C" {
__attribute__((export_name("init"))) void init(float sr) { verb.Init(sr); comp.Init(sr); }
__attribute__((export_name("inL")))  float* inL_ptr() { return inL; }
__attribute__((export_name("inR")))  float* inR_ptr() { return inR; }
__attribute__((export_name("side"))) float* side_ptr() { return side; }
__attribute__((export_name("outL"))) float* outL_ptr() { return outL; }
__attribute__((export_name("outR"))) float* outR_ptr() { return outR; }
__attribute__((export_name("prm")))  float* prm_ptr() { return prm; }
// size rt damp pre width mix
__attribute__((export_name("verb"))) float verb_process(int n, int, int) {
    verb.size = prm[0]; verb.decay = prm[1]; verb.damp = prm[2]; verb.pre = prm[3]; verb.width = prm[4]; verb.mix = prm[5];
    verb.Process(inL, inR, outL, outR, n); return 0.f;
}
// thr ratio atk rel gain
__attribute__((export_name("comp"))) float comp_process(int n, int, int has_side) {
    comp.thresh = prm[0]; comp.ratio = prm[1]; comp.attack = prm[2]; comp.release = prm[3]; comp.makeup = prm[4];
    comp.Process(inL, inR, has_side ? side : nullptr, outL, outR, n); return comp.GainReduction();
}
}
