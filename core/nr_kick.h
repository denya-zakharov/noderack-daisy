// Node Rack "Kick" — shared DSP core. Runs unchanged in the browser (WASM) and on Daisy (firmware).
// Base algorithm = C++ port of the original nr-kick worklet (sine + pitch sweep, exp decay, noise click, tanh drive).
// Extra knobs (defaults reproduce the original sound exactly):
//   shape  0..1   sine -> triangle -> square-ish            (default 0 = sine)
//   click  0..1   attack click level (original fixed = 0.5)
//   bend   s      pitch-sweep time: short = punch, long = zap (original = 0.035 s)
//   tone   Hz     one-pole low-pass on the output (>= 18 kHz = bypass, original)
//   noise  0..1   noise burst layered on the attack (40 ms)      (default 0)
//   fm     0..1   feedback FM: the oscillator modulates itself   (default 0)
//   boom   0..1   long sub tail: pure sine at the base pitch     (default 0)
#pragma once
#include <cmath>
#include <cstdint>

namespace nr {

// Parameter table shared by UI-side mapping and firmware knob mapping (0..1 knob -> value).
struct KickParam { const char* id; float min, max, def; bool exp; };
enum { K_PITCH, K_DECAY, K_SWEEP, K_DRIVE, K_VOL, K_SHAPE, K_CLICK, K_BEND, K_TONE, K_NOISE, K_FM, K_BOOM, K_COUNT };
static const KickParam kKickParams[K_COUNT] = {
    {"pitch", 30.f,   120.f,   50.f,   true},
    {"decay", 0.05f,  1.5f,    0.45f,  true},
    {"sweep", 0.f,    1.f,     0.55f,  false},
    {"drive", 0.f,    1.f,     0.2f,   false},
    {"vol",   0.f,    1.5f,    1.f,    false},
    {"shape", 0.f,    1.f,     0.f,    false},
    {"click", 0.f,    1.f,     0.5f,   false},
    {"bend",  0.005f, 0.3f,    0.035f, true},
    {"tone",  150.f,  20000.f, 20000.f, true},
    {"noise", 0.f,    1.f,     0.f,    false},
    {"fm",    0.f,    1.f,     0.f,    false},
    {"boom",  0.f,    1.f,     0.f,    false},
};
inline float KickFromKnob(int id, float n) {
    const KickParam& p = kKickParams[id];
    n = n < 0.f ? 0.f : (n > 1.f ? 1.f : n);
    return p.exp ? p.min * powf(p.max / p.min, n) : p.min + (p.max - p.min) * n;
}

class Kick {
  public:
    float pitch = 50.f, decay = 0.45f, sweep = 0.55f, drive = 0.2f;
    float shape = 0.f, click = 0.5f, bend = 0.035f, tone = 20000.f;
    float noise = 0.f, fm = 0.f, boom = 0.f;

    void Init(float sr) { sr_ = sr; t_ = 1e9f; ph_ = 0.f; sub_ = 0.f; fb_ = 0.f; prev_ = false; lp_ = 0.f; }

    // gate: trigger input (rising edge > 0.5), may be nullptr. Returns number of hits in this block.
    int Process(const float* gate, float* out, int n) {
        const float f0 = pitch < 20.f ? 20.f : pitch, dec = decay < 0.02f ? 0.02f : decay;
        const float sw = sweep, dr = 1.f + drive * 6.f, norm = tanhf(dr);
        const float bt = bend < 0.002f ? 0.002f : bend, ck = click * 0.6f;
        const bool  filt = tone < 18000.f;
        const float a = filt ? 1.f - expf(-6.28318530718f * tone / sr_) : 1.f;
        int hits = 0;
        for (int i = 0; i < n; i++) {
            const bool hi = gate && gate[i] > 0.5f;
            if (hi && !prev_) { t_ = 0.f; ph_ = 0.f; sub_ = 0.f; fb_ = 0.f; hits++; }
            prev_ = hi;
            const float t = t_, env = expf(-t / dec);
            // boom: sub tail 4x longer than the body, fades in under it so the attack stays the body's
            const float tail = boom > 0.f ? boom * 0.8f * expf(-t / (dec * 4.f)) * (1.f - env) : 0.f;
            float y = 0.f;
            if (env >= 1e-4f || tail >= 1e-4f) {
                ph_ += f0 * (1.f + sw * 6.f * expf(-t / bt)) / sr_;
                ph_ -= floorf(ph_);
                sub_ += f0 / sr_; sub_ -= floorf(sub_);
                float c = t < 0.002f ? Rand() * (1.f - t / 0.002f) * ck : 0.f;
                if (noise > 0.f) c += Rand() * noise * 0.7f * expf(-t / 0.04f);
                float p = ph_;
                if (fm > 0.f) { p += fm * 0.3f * fb_; p -= floorf(p); }
                const float o = Osc(p);
                fb_ = 0.5f * (o + fb_);   // average 2 samples: stops feedback-FM from screaming at Nyquist
                y = tanhf((o * env + c + sinf(6.28318530718f * sub_) * tail) * dr) / norm;
                t_ += 1.f / sr_;
            }
            if (filt) { lp_ += a * (y - lp_); y = lp_; } else lp_ = y;
            out[i] = y;
        }
        return hits;
    }

  private:
    float Osc(float p) const {
        const float s = sinf(6.28318530718f * p);
        if (shape <= 0.f) return s;
        const float tri = 1.f - 4.f * fabsf(p - floorf(p + 0.25f) - 0.25f) ;  // triangle in phase with sine
        if (shape <= 0.5f) { const float k = shape * 2.f; return s + (tri - s) * k; }
        const float sq = tanhf(s * 6.f) / tanhf(6.f);                        // soft square
        const float k = (shape - 0.5f) * 2.f; return tri + (sq - tri) * k;
    }
    float Rand() {  // deterministic white noise -1..1 (xorshift32), replaces Math.random
        rng_ ^= rng_ << 13; rng_ ^= rng_ >> 17; rng_ ^= rng_ << 5;
        return (float)(int32_t)rng_ * (1.f / 2147483648.f);
    }
    float sr_ = 48000.f, t_ = 1e9f, ph_ = 0.f, sub_ = 0.f, fb_ = 0.f, lp_ = 0.f;
    bool prev_ = false;
    uint32_t rng_ = 0x9E3779B9u;
};

} // namespace nr
