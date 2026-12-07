// Node Rack synth voices — shared DSP core, header-only. Runs in the browser (WASM worklet) and on Daisy (firmware).
//   Tone   simple VCO: morphing wave (sine > tri > saw > square), pulse width, sub octave, built-in FM operator.
//   Voice  complex oscillator (west-coast x FM): carrier + modulator, FM index / feedback / env->FM,
//          hard sync, ring mod, wavefolder, drive, AD envelope, glide.
//   Filter state-variable filter (zero-delay feedback) with resonance up to self-oscillation, drive,
//          LP / BP / HP, and its own decay envelope on the cutoff.
// Pitch inputs are in octaves (the melody tile sends semitones / 12), like 1 V/oct.
#pragma once
#include <cmath>
#include <cstdint>

namespace nr {

static const float kTau = 6.28318530718f;
inline float Clamp01(float x) { return x < 0.f ? 0.f : (x > 1.f ? 1.f : x); }
inline float Wrap(float p) { return p - floorf(p); }
// PolyBLEP: removes most of the aliasing from the jumps of saw / square
inline float Blep(float t, float dt) {
    if (t < dt) { t /= dt; return t + t - t * t - 1.f; }
    if (t > 1.f - dt) { t = (t - 1.f) / dt; return t * t + t + t + 1.f; }
    return 0.f;
}
// one morphing wave: m = 0 sine, 1/3 triangle, 2/3 saw, 1 square (pw = pulse width)
inline float Morph(float p, float dt, float m, float pw) {
    const float s = sinf(kTau * p);
    if (m <= 0.f) return s;
    const float tri0 = p < 0.25f ? 4.f * p : (p < 0.75f ? 2.f - 4.f * p : 4.f * p - 4.f);   // tri in phase with sine
    if (m < 1.f / 3.f) { const float k = m * 3.f; return s + (tri0 - s) * k; }
    const float saw = 2.f * p - 1.f - Blep(p, dt);
    if (m < 2.f / 3.f) { const float k = (m - 1.f / 3.f) * 3.f; return tri0 + (saw - tri0) * k; }
    float q = p < pw ? 1.f : -1.f;
    q += Blep(p, dt); q -= Blep(Wrap(p - pw + 1.f), dt);
    const float k = (m - 2.f / 3.f) * 3.f; return saw + (q - saw) * k;
}

// ---------------------------------------------------------------- Tone
class Tone {
  public:
    float freq = 110.f, fine = 0.f, wave = 0.f, pw = 0.5f, sub = 0.f, fm = 0.f, ratio = 2.f, level = 0.7f;
    void Init(float sr) { sr_ = sr; ph_ = mph_ = sph_ = 0.f; }
    // pitch: octaves (may be nullptr), fm_in: audio from another oscillator (may be nullptr)
    void Process(const float* pitch, const float* fm_in, float* out, int n) {
        const float w = Clamp01(wave), pwc = 0.05f + 0.9f * Clamp01(pw), idx = fm * fm * 6.f;
        for (int i = 0; i < n; i++) {
            const float f = freq * exp2f((pitch ? pitch[i] : 0.f) + fine / 12.f);
            const float dt = fminf(f / sr_, 0.45f);
            mph_ = Wrap(mph_ + dt * ratio);
            const float mod = sinf(kTau * mph_) + (fm_in ? fm_in[i] : 0.f);
            const float p = Wrap(ph_ + idx * mod * 0.159f);          // phase modulation = DX-style FM
            float y = Morph(p, dt, w, pwc);
            const float prev = ph_; ph_ = Wrap(ph_ + dt);
            if (ph_ < prev) sph_ = sph_ < 0.5f ? 0.5f : 0.f;          // sub: square one octave down
            if (sub > 0.f) { float sq = sph_ < 0.5f ? 1.f : -1.f; y += sub * 0.8f * sq; }
            out[i] = y * level * (1.f / (1.f + 0.5f * sub));
        }
    }
  private:
    float sr_ = 48000.f, ph_ = 0.f, mph_ = 0.f, sph_ = 0.f;
};

// ---------------------------------------------------------------- Voice (complex oscillator)
// modulator ratio knob snaps to musical ratios
static const float kRatios[] = {0.25f, 0.5f, 1.f, 1.5f, 2.f, 3.f, 4.f, 5.f, 6.f, 7.f, 8.f, 11.f};
static const int   kRatioN = 12;
class Voice {
  public:
    float freq = 110.f, fine = 0.f, wave = 0.f, fold = 0.f, sync = 0.f;          // carrier
    float ratio = 0.3f, index = 0.f, fbk = 0.f, mwave = 0.f, ring = 0.f;          // modulator / FM
    float atk = 0.005f, dcy = 0.4f, envfm = 0.f, glide = 0.f, drive = 0.f;        // envelope / out
    float level = 0.7f;
    void Init(float sr) { sr_ = sr; ca_ = mb_ = 0.f; fb_ = 0.f; env_ = 0.f; stage_ = 0; prev_ = false; oct_ = 0.f; first_ = true; }
    float Env() const { return env_; }
    // pitch: octaves (nullptr = 0); gate: nullptr = drone (env open), else AD envelope per rising edge
    int Process(const float* pitch, const float* gate, float* out, int n) {
        const int ri = (int)(Clamp01(ratio) * (kRatioN - 1) + 0.5f);
        const float rat = kRatios[ri];
        const float idx = index * index * 8.f, ef = envfm * envfm * 8.f, fbg = fbk * fbk * 1.2f;
        const float ga = glide > 0.001f ? 1.f - expf(-1.f / (glide * sr_)) : 1.f;
        const float ar = 1.f - expf(-1.f / (fmaxf(atk, 0.0005f) * sr_)), dr = expf(-1.f / (fmaxf(dcy, 0.005f) * sr_));
        const float fg = 1.f + 7.f * fold * fold, dg = 1.f + 9.f * drive * drive, dn = 1.f / tanhf(dg);
        const float sy = sync > 0.01f ? 1.f + 7.f * sync : 1.f;
        int hits = 0;
        for (int i = 0; i < n; i++) {
            // envelope
            if (gate) {
                const bool hi = gate[i] > 0.5f;
                if (hi && !prev_) { stage_ = 1; hits++; }
                prev_ = hi;
                if (stage_ == 1) { env_ += ar * (1.05f - env_); if (env_ >= 1.f) { env_ = 1.f; stage_ = 2; } }
                else env_ *= dr;
            } else env_ = 1.f;
            // pitch with glide
            const float tgt = pitch ? pitch[i] : 0.f;
            if (first_) { oct_ = tgt; first_ = false; }
            oct_ += ga * (tgt - oct_);
            const float f = freq * exp2f(oct_ + fine / 12.f);
            const float dt = fminf(f / sr_, 0.45f);
            // modulator B (master for sync), with self feedback
            const float pb = mb_;
            mb_ = Wrap(mb_ + dt * rat);
            const bool wrapped = mb_ < pb;
            const float bp = Wrap(mb_ + fbg * fb_ * 0.159f);
            const float b = Morph(bp, dt * rat, Clamp01(mwave), 0.5f);
            fb_ = 0.5f * (fb_ + b);
            // carrier A: hard-synced to B, phase-modulated by B
            if (sync > 0.01f && wrapped) ca_ = 0.f;
            ca_ = Wrap(ca_ + dt * sy);
            const float pa = Wrap(ca_ + (idx + ef * env_) * b * 0.159f);
            float a = Morph(pa, dt * sy, Clamp01(wave), 0.5f);
            if (ring > 0.f) a = a * (1.f - ring) + a * b * ring * 1.4f;
            if (fold > 0.f) a = sinf(1.5707963f * a * fg);                   // sine wavefolder
            float y = tanhf(a * dg) * dn;
            out[i] = y * env_ * level;
        }
        return hits;
    }
  private:
    float sr_ = 48000.f, ca_ = 0.f, mb_ = 0.f, fb_ = 0.f, env_ = 0.f, oct_ = 0.f;
    int stage_ = 0; bool prev_ = false, first_ = true;
};

// ---------------------------------------------------------------- Filter (ZDF state-variable)
class Filter {
  public:
    float cutoff = 1200.f, reso = 0.3f, drive = 0.f, env = 0.f, dcy = 0.3f;
    int   mode = 0;                                   // 0 LP, 1 BP, 2 HP
    void Init(float sr) { sr_ = sr; ic1_ = ic2_ = 0.f; e_ = 0.f; prev_ = false; }
    float Env() const { return e_; }
    // gate: rising edge opens the cutoff by env (octaves), then it falls back with dcy. cut_cv: octaves, may be nullptr
    int Process(const float* in, const float* gate, float* out, int n) {
        const float k = 2.f - 1.98f * Clamp01(reso);  // damping: 2 = flat, ~0 = self-oscillation
        const float dg = 1.f + 6.f * drive * drive, dn = 1.f / tanhf(dg);
        const float dr = expf(-1.f / (fmaxf(dcy, 0.005f) * sr_));
        int hits = 0;
        for (int i = 0; i < n; i++) {
            if (gate) { const bool hi = gate[i] > 0.5f; if (hi && !prev_) { e_ = 1.f; hits++; } prev_ = hi; }
            e_ *= dr;
            // cutoff smoothed per sample only through env; coefficient each 8 samples is plenty
            if ((i & 7) == 0) {
                const float fc = fminf(cutoff * exp2f(env * 7.f * e_), sr_ * 0.45f);
                g_ = tanf(3.14159265f * fc / sr_); a1_ = 1.f / (1.f + g_ * (g_ + k)); a2_ = g_ * a1_; a3_ = g_ * a2_;
            }
            const float x = tanhf((in ? in[i] : 0.f) * dg) * dn;
            const float v3 = x - ic2_, v1 = a1_ * ic1_ + a2_ * v3, v2 = ic2_ + a2_ * ic1_ + a3_ * v3;
            ic1_ = 2.f * v1 - ic1_; ic2_ = 2.f * v2 - ic2_;
            ic1_ = tanhf(ic1_ * 0.5f) * 2.f;              // soft limit keeps self-oscillation musical, never explodes
            const float lp = v2, bp = v1, hp = x - k * v1 - v2;
            out[i] = mode == 1 ? bp : (mode == 2 ? hp : lp);
        }
        return hits;
    }
  private:
    float sr_ = 48000.f, ic1_ = 0.f, ic2_ = 0.f, e_ = 0.f, g_ = 0.f, a1_ = 1.f, a2_ = 0.f, a3_ = 0.f;
    bool prev_ = false;
};

}  // namespace nr
