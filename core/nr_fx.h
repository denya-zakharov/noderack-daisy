// Node Rack effects — shared DSP core, header-only (browser WASM + Daisy firmware).
//   Reverb      stereo feedback-delay-network hall: pre-delay, 4 input diffusers, 8 lines mixed by a Hadamard matrix,
//               decay time (RT60), damping, size, stereo width (mid/side), dry/wet.
//   Compressor  stereo-linked feed-forward compressor with soft knee: threshold, ratio, attack, release, makeup gain,
//               optional sidechain (e.g. the kick ducks the pad). GainReduction() for the meter.
#pragma once
#include <cmath>
#include <cstdint>

namespace nr {

class Reverb {
  public:
    float size = 0.6f, decay = 2.5f, damp = 0.4f, pre = 0.02f, width = 1.f, mix = 0.35f;
    void Init(float sr) {
        sr_ = sr; pw_ = 0;
        for (int i = 0; i < NL; i++) { w_[i] = 0; lp_[i] = 0.f; for (int k = 0; k < MAXD; k++) d_[i][k] = 0.f; }
        for (int k = 0; k < PRE; k++) pre_[k] = 0.f;
        static const float apms[AP] = {3.2f, 2.4f, 8.6f, 6.3f};
        for (int a = 0; a < AP; a++) { apw_[a] = 0; apl_[a] = Lim((int)(apms[a] * 0.001f * sr), APM); for (int k = 0; k < APM; k++) ap_[a][k] = 0.f; }
    }
    void Process(const float* inL, const float* inR, float* outL, float* outR, int n) {
        static const float ms[NL] = {29.7f, 37.1f, 41.1f, 43.7f, 53.3f, 59.9f, 67.7f, 73.1f};
        const float sz = 0.3f + 1.7f * Clamp(size, 0.f, 1.f), rt = decay < 0.1f ? 0.1f : decay;
        int len[NL]; float g[NL];
        for (int i = 0; i < NL; i++) { len[i] = Lim((int)(ms[i] * 0.001f * sr_ * sz), MAXD); g[i] = powf(10.f, -3.f * len[i] / (sr_ * rt)); }
        const int pd = Lim((int)(Clamp(pre, 0.f, 0.2f) * sr_), PRE);
        const float a = 0.05f + 0.9f * Clamp(damp, 0.f, 1.f);              // in-loop low-pass: more = darker tail
        const float wd = Clamp(width, 0.f, 1.5f), wet = Clamp(mix, 0.f, 1.f), dry = 1.f - wet;
        for (int s = 0; s < n; s++) {
            const float l = inL[s], r = inR ? inR[s] : l, x = 0.5f * (l + r);
            pre_[pw_] = x; float v = pre_[(pw_ - pd + PRE) % PRE]; pw_ = (pw_ + 1) % PRE;
            for (int k = 0; k < AP; k++) {                                   // diffusers smear the attack into a cloud
                const int L = apl_[k]; float* b = ap_[k]; const float del = b[(apw_[k] - L + APM) % APM];
                const float u = v + 0.62f * del; b[apw_[k]] = u; v = del - 0.62f * u; apw_[k] = (apw_[k] + 1) % APM;
            }
            float y[NL];
            for (int i = 0; i < NL; i++) { const float o = d_[i][(w_[i] - len[i] + MAXD) % MAXD]; lp_[i] = o + a * (lp_[i] - o); y[i] = lp_[i]; }
            const float oL = y[0] - y[2] + y[4] - y[6], oR = y[1] - y[3] + y[5] - y[7];
            // Hadamard 8x8 (fast Walsh-Hadamard), energy preserving
            for (int h = 1; h < NL; h <<= 1) for (int i = 0; i < NL; i += h << 1) for (int j = i; j < i + h; j++) {
                const float p = y[j], q = y[j + h]; y[j] = p + q; y[j + h] = p - q; }
            for (int i = 0; i < NL; i++) { d_[i][w_[i]] = (i & 1 ? -v : v) * 0.5f + y[i] * 0.35355339f * g[i]; w_[i] = (w_[i] + 1) % MAXD; }
            const float M = 0.5f * (oL + oR), S = 0.5f * (oL - oR) * wd;
            outL[s] = dry * l + wet * 0.6f * (M + S);
            outR[s] = dry * r + wet * 0.6f * (M - S);
        }
    }
  private:
    static float Clamp(float x, float a, float b) { return x < a ? a : (x > b ? b : x); }
    static int Lim(int x, int m) { return x < 1 ? 1 : (x > m - 1 ? m - 1 : x); }
    static const int NL = 8, MAXD = 16384, PRE = 9600 * 2, AP = 4, APM = 1024;
    float sr_ = 48000.f, d_[NL][MAXD], lp_[NL], pre_[PRE], ap_[AP][APM];
    int w_[NL], pw_ = 0, apw_[AP], apl_[AP];
};

class Compressor {
  public:
    float thresh = -18.f, ratio = 4.f, attack = 0.01f, release = 0.15f, makeup = 0.f;   // dB, :1, s, s, dB
    void Init(float sr) { sr_ = sr; env_ = -120.f; gr_ = 0.f; }
    float GainReduction() const { return gr_; }   // dB, >= 0
    // side: detector input (nullptr = the signal itself)
    void Process(const float* inL, const float* inR, const float* side, float* outL, float* outR, int n) {
        const float aa = expf(-1.f / (fmaxf(attack, 0.0002f) * sr_)), ra = expf(-1.f / (fmaxf(release, 0.005f) * sr_));
        const float slope = 1.f - 1.f / fmaxf(ratio, 1.f), knee = 6.f, mk = powf(10.f, makeup / 20.f);
        for (int s = 0; s < n; s++) {
            const float l = inL[s], r = inR ? inR[s] : l;
            const float det = side ? fabsf(side[s]) : fmaxf(fabsf(l), fabsf(r));
            const float db = 20.f * log10f(det + 1e-6f);
            env_ = db > env_ ? db + aa * (env_ - db) : db + ra * (env_ - db);
            const float over = env_ - thresh;
            float gr = over <= -knee / 2 ? 0.f : (over >= knee / 2 ? slope * over : slope * (over + knee / 2) * (over + knee / 2) / (2.f * knee));
            gr_ = gr;
            const float gain = powf(10.f, -gr / 20.f) * mk;
            outL[s] = l * gain; outR[s] = r * gain;
        }
    }
  private:
    float sr_ = 48000.f, env_ = -120.f, gr_ = 0.f;
};

}  // namespace nr
