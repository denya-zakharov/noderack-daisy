// Node Rack "kick patch" — what the browser exports into a Daisy firmware.
// A fixed patch shape the hardware can run: tempo -> beats -> kick -> speakers, plus one wobble (LFO) on a kick knob.
// The browser writes PatchData straight into the template .bin (found by its magic); no compiler needed.
// Same header runs in the firmware and in the host test (patch_test.cpp), so both play the same thing.
#pragma once
#include <cstdint>
#include <cstring>
#include "nr_kick.h"

namespace nr {

static const uint32_t kPatchVersion = 2;   // v2: hardware profile (pots map, buttons, gate jack)
enum : uint32_t { PF_SEQ = 1, PF_LFO = 2, PF_KICK = 4 };   // which parts of the patch exist (unmuted)
// what a pot moves: K_* kick knob (0..11), or one of these; 255 = pot not mapped
enum : uint8_t { T_OUTVOL = 12, T_BPM = 13, T_LFO_RATE = 14, T_LFO_DEPTH = 15, T_NONE = 255 };
enum : uint8_t { BF_HIT = 0, BF_RUN = 1, BF_TAP = 2, BF_MUTE = 3 };              // button jobs
enum : uint8_t { GF_OFF = 0, GF_HIT = 1, GF_CLOCK = 2, GF_RESET = 3 };          // gate jack jobs
static const int kMaxPots = 12, kMaxButtons = 4;

struct PatchData {               // little-endian, 4-byte aligned, 160 bytes; layout mirrored in index.html (exportFirmware)
    char     magic[8];           // "NRPATCH1"
    uint32_t version;            // kPatchVersion
    uint32_t flags;              // PF_*
    float    kick[K_COUNT];      // kick values in real units (Hz, s, 0..1 …), K_* order
    float    out_vol;            // speakers volume 0..1
    float    bpm;                // tempo
    uint32_t div;                // clock output feeding the beats: 0../16 1../8 2../4 3../2 4:x1 5:x2 6:x4 7:x8 8:x16
    uint8_t  pat[16];            // beats row that feeds the kick: 1 = hit
    uint32_t lfo_shape;          // 0 sine 1 tri 2 saw 3 sqr 4 rnd
    int32_t  lfo_target;         // K_* index the wobble moves, -1 = none
    int32_t  lfo_div;            // clock output feeding the wobble (one wave per tick), -1 = free running
    float    lfo_rate;           // Hz when free running
    float    lfo_depth;          // 0..1
    // v2 hardware profile: what is soldered to this Seed and what each part does
    uint8_t  pot_map[12];        // pot k (pin A<k>) -> T_* / K_* target, T_NONE = unused
    uint8_t  n_pots;             // pots on A0..A<n-1>
    uint8_t  n_btns;             // buttons on D7, D9, D10, D11
    uint8_t  gate_fn;            // GF_*, gate jack on D8
    uint8_t  pad0;
    uint8_t  btn_fn[4];          // BF_* per button
    uint32_t reserved[7];        // room for later fields, keeps the block at 160 bytes
};
static_assert(sizeof(PatchData) == 160, "PatchData layout is shared with the browser");

// default = a plain 4/4 kick at 110 bpm, used when the patch block was never written
inline PatchData DefaultPatch() {
    PatchData p; memset(&p, 0, sizeof p); memcpy(p.magic, "NRPATCH1", 8);
    p.version = kPatchVersion; p.flags = PF_SEQ | PF_KICK;
    for (int i = 0; i < K_COUNT; i++) p.kick[i] = kKickParams[i].def;
    p.out_vol = 0.7f; p.bpm = 110.f; p.div = 6;
    for (int i = 0; i < 16; i += 4) p.pat[i] = 1;
    p.lfo_target = -1; p.lfo_div = -1; p.lfo_rate = 0.5f; p.lfo_depth = 1.f;
    for (int i = 0; i < kMaxPots; i++) p.pot_map[i] = (uint8_t)i;    // classic wiring: 12 pots = 12 kick knobs
    p.n_pots = 12; p.n_btns = 1; p.btn_fn[0] = BF_HIT; p.gate_fn = GF_HIT;
    return p;
}

inline float KickToKnob(int id, float v) {
    const KickParam& p = kKickParams[id];
    float n = p.exp ? logf(v / p.min) / logf(p.max / p.min) : (v - p.min) / (p.max - p.min);
    return n < 0.f ? 0.f : (n > 1.f ? 1.f : n);
}

// Plays a PatchData. knob[] = current 0..1 of every kick knob (patch values until a pot takes over).
class PatchPlayer {
  public:
    PatchData p;
    float     knob[K_COUNT];
    Kick      kick;

    bool      running = true, muted = false;

    // a pot (0..1) moves its target. Ranges = the browser knobs: bpm 40..240, wobble speed 0.05..20 Hz (exp).
    void SetTarget(uint8_t t, float n) {
        n = n < 0.f ? 0.f : (n > 1.f ? 1.f : n);
        if (t < K_COUNT) knob[t] = n;
        else if (t == T_OUTVOL) p.out_vol = n;
        else if (t == T_BPM) p.bpm = 40.f + 200.f * n;
        else if (t == T_LFO_RATE) p.lfo_rate = 0.05f * powf(400.f, n);
        else if (t == T_LFO_DEPTH) p.lfo_depth = n;
    }
    void Run(bool on) { if (on && !running) Reset(); running = on; }
    void Reset() { ph_ = 0.f; prevClk_ = false; step_ = -1; lph_ = 0.f; }
    // tap tempo: the time between two taps = one beat (ignores taps further apart than 2 s)
    void Tap(uint32_t ms) {
        const uint32_t d = ms - lastTap_; lastTap_ = ms;
        if (d >= 250 && d <= 2000) { const float b = 60000.f / d; p.bpm = tapBpm_ > 0.f ? 0.5f * (tapBpm_ + b) : b; tapBpm_ = b; }
        else tapBpm_ = 0.f;
    }

    void Init(const PatchData& d, float sr) {
        p = d; sr_ = sr; running = true; muted = false; lastTap_ = 0; tapBpm_ = 0.f; extPrev_ = false; ph_ = 0.f; prevClk_ = false; step_ = -1; lph_ = 0.f; lprev_ = false; rnd_ = 0.f; seed_ = 22222;
        for (int i = 0; i < K_COUNT; i++) knob[i] = KickToKnob(i, p.kick[i]);
        kick.Init(sr);
    }
    // gate_ext: extra trigger (button / gate jack), may be nullptr. Returns hits in this block.
    int Process(const float* gate_ext, float* out, int n) { return Process(gate_ext, nullptr, out, n); }
    // clk_ext: external clock (gate jack in clock mode), one step per rising edge instead of the tempo; may be nullptr.
    int Process(const float* gate_ext, const float* clk_ext, float* out, int n) {
        static const float R[9] = {0.0625f, 0.125f, 0.25f, 0.5f, 1.f, 2.f, 4.f, 8.f, 16.f};
        const bool seq = p.flags & PF_SEQ, lfo = (p.flags & PF_LFO) && p.lfo_target >= 0 && p.lfo_target < K_COUNT;
        const float inc = (p.bpm < 1.f ? 1.f : p.bpm) / 60.f / sr_;
        const float rk = R[p.div < 9 ? p.div : 4], lk = p.lfo_div >= 0 && p.lfo_div < 9 ? R[p.lfo_div] : 0.f;
        // wobble: one value per block (1 ms) is plenty for a knob
        float lv = 0.f;
        for (int i = 0; i < n; i++) {
            if (running) { ph_ += inc; if (ph_ >= 16.f) ph_ -= 16.f; }       // master phase over 16 beats (nr-clock)
            const float x = ph_ * rk;
            const bool clk = seq && running && (clk_ext ? clk_ext[i] > 0.5f : (x - floorf(x) < 0.5f));
            if (clk && !prevClk_) step_ = (step_ + 1) % 16;                   // nr-grid: step on the rising edge
            prevClk_ = clk;
            const bool g = clk && step_ >= 0 && p.pat[step_];
            gate_[i] = (g || (gate_ext && gate_ext[i] > 0.5f)) ? 1.f : 0.f;
            if (lfo) {                                                         // nr-lfo: free or one wave per clock tick
                const float lx = ph_ * lk; const float lp = lk > 0.f ? lx - floorf(lx) : 0.f;
                if (lk > 0.f) { if (lp < lph_ - 0.5f) rnd_ = Rand(); lph_ = lp; }
                else { lph_ += p.lfo_rate / sr_; if (lph_ >= 1.f) { lph_ -= 1.f; rnd_ = Rand(); } }
            }
        }
        if (lfo) lv = Wave(lph_) * p.lfo_depth;
        for (int i = 0; i < K_COUNT; i++) {
            float k = knob[i]; if (lfo && i == p.lfo_target) k += 0.5f * lv;   // nr-map: base + 0.5 * signal
            val_[i] = KickFromKnob(i, k);
        }
        kick.pitch = val_[K_PITCH]; kick.decay = val_[K_DECAY]; kick.sweep = val_[K_SWEEP]; kick.drive = val_[K_DRIVE];
        kick.shape = val_[K_SHAPE]; kick.click = val_[K_CLICK]; kick.bend = val_[K_BEND]; kick.tone = val_[K_TONE];
        kick.noise = val_[K_NOISE]; kick.fm = val_[K_FM]; kick.boom = val_[K_BOOM];
        const int hits = kick.Process(gate_, out, n);
        const float g = (p.flags & PF_KICK) && !muted ? val_[K_VOL] * p.out_vol : 0.f;
        for (int i = 0; i < n; i++) out[i] *= g;
        return (p.flags & PF_KICK) ? hits : 0;
    }
    int Step() const { return step_; }

  private:
    float Wave(float x) const {
        switch (p.lfo_shape) {
            case 1: return 1.f - 4.f * fabsf(x - 0.5f);
            case 2: return 2.f * x - 1.f;
            case 3: return x < 0.5f ? 1.f : -1.f;
            case 4: return rnd_;
            default: return sinf(6.28318530718f * x);
        }
    }
    float Rand() { seed_ = seed_ * 1664525u + 1013904223u; return (seed_ >> 8) * (2.f / 16777216.f) - 1.f; }
    float sr_ = 48000.f, ph_ = 0.f, lph_ = 0.f, rnd_ = 0.f;
    bool prevClk_ = false, lprev_ = false, extPrev_ = false;
    uint32_t lastTap_ = 0; float tapBpm_ = 0.f;
    int step_ = -1;
    uint32_t seed_ = 22222;
    float gate_[256], val_[K_COUNT];
};

}  // namespace nr
