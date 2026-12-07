// Shared DSP core: the SAME code runs in the browser (WASM AudioWorklet)
// and on Daisy Seed firmware. Patch: Osc -> LPF (Svf) -> VCA -> Out.
#pragma once
#include <cstdlib>  // DaisySP dsp.h needs RAND_MAX; arm newlib pulls it in implicitly, wasm libc does not
#include <cmath>
#include "daisysp.h"

namespace nr {

enum ParamId { P_FREQ = 0, P_CUTOFF, P_RES, P_LEVEL, P_WAVE, P_COUNT };

struct ParamSpec { const char* name; float min, max, def; bool exp; };

static const ParamSpec kParams[P_COUNT] = {
    {"freq",   40.f,   2000.f, 110.f, true},
    {"cutoff", 60.f,  12000.f, 1200.f, true},
    {"res",     0.f,     0.95f, 0.4f, false},
    {"level",   0.f,     1.f,   0.5f, false},
    {"wave",    0.f,     2.f,   1.f,  false}, // 0 sine, 1 saw, 2 square
};

// normalized 0..1 -> real value (same curve as Node Rack toN/fromN)
inline float Denorm(int id, float n) {
    const ParamSpec& s = kParams[id];
    n = n < 0.f ? 0.f : (n > 1.f ? 1.f : n);
    return s.exp ? s.min * powf(s.max / s.min, n) : s.min + (s.max - s.min) * n;
}

class Patch {
  public:
    void Init(float sr) {
        osc_.Init(sr);
        filt_.Init(sr);
        for (int i = 0; i < P_COUNT; i++) { target_[i] = kParams[i].def; cur_[i] = target_[i]; }
        ApplyDiscrete();
    }
    // value in real units (Hz, 0..1, ...)
    void SetParam(int id, float v) { if (id >= 0 && id < P_COUNT) target_[id] = v; }
    void SetParamNorm(int id, float n) { SetParam(id, Denorm(id, n)); }

    void Process(float* out, int n) {
        ApplyDiscrete();
        for (int i = 0; i < n; i++) {
            // one-pole smoothing so knob/ADC jitter doesn't zipper
            for (int p = 0; p < P_WAVE; p++) cur_[p] += 0.002f * (target_[p] - cur_[p]);
            osc_.SetFreq(cur_[P_FREQ]);
            filt_.SetFreq(cur_[P_CUTOFF]);
            filt_.SetRes(cur_[P_RES]);
            filt_.Process(osc_.Process());
            out[i] = filt_.Low() * cur_[P_LEVEL];          // VCA
        }
    }

  private:
    void ApplyDiscrete() {
        static const uint8_t waves[3] = {daisysp::Oscillator::WAVE_SIN,
                                         daisysp::Oscillator::WAVE_POLYBLEP_SAW,
                                         daisysp::Oscillator::WAVE_POLYBLEP_SQUARE};
        int w = (int)(target_[P_WAVE] + 0.5f);
        osc_.SetWaveform(waves[w < 0 ? 0 : (w > 2 ? 2 : w)]);
        osc_.SetAmp(0.8f);
    }
    daisysp::Oscillator osc_;
    daisysp::Svf        filt_;
    float target_[P_COUNT], cur_[P_COUNT];
};

} // namespace nr
