// AudioWorklets 'nr-hall' (stereo reverb) and 'nr-comp' (compressor) backed by the shared C++ core (core/nr_fx.h -> WASM).
// Input 0 = stereo sound (mono is copied to both sides), input 1 = sidechain (compressor). Output = stereo.
const WASM_B64 = '__WASM_B64__';
function b64(s) { const T = 'ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/', L = new Uint8Array(128);
  for (let i = 0; i < 64; i++) L[T.charCodeAt(i)] = i;
  s = s.replace(/=+$/, ''); const out = new Uint8Array((s.length * 3) >> 2); let j = 0, buf = 0, bits = 0;
  for (let i = 0; i < s.length; i++) { buf = (buf << 6) | L[s.charCodeAt(i)]; bits += 6; if (bits >= 8) { bits -= 8; out[j++] = (buf >> bits) & 255; } }
  return out; }
const MOD = new WebAssembly.Module(b64(WASM_B64));
const KINDS = {
  'nr-hall': { fn: 'verb', p: { size: 0.6, rt: 2.5, damp: 0.4, pre: 0.02, wide: 1, mix: 0.35 } },
  'nr-comp': { fn: 'comp', meter: 1, p: { thr: -18, ratio: 4, atk: 0.01, rel: 0.15, gain: 0 } },
};
for (const [name, K] of Object.entries(KINDS)) {
  const ids = Object.keys(K.p);
  registerProcessor(name, class extends AudioWorkletProcessor {
    static get parameterDescriptors() { return ids.map(id => ({ name: id, defaultValue: K.p[id], automationRate: 'k-rate' })); }
    constructor() { super(); this.alive = true; this.t = 0; this.gr = 0;
      this.port.onmessage = e => { if (e.data === 'kill') this.alive = false; };
      this.ex = new WebAssembly.Instance(MOD, {}).exports; this.ex._initialize(); this.ex.init(sampleRate); }
    process(i, o, p) {
      const ex = this.ex, oL = o[0][0], oR = o[0][1] || o[0][0], n = oL.length, a = i[0] || [], sd = i[1] && i[1][0];
      const mem = ex.memory.buffer, L = new Float32Array(mem, ex.inL(), n), R = new Float32Array(mem, ex.inR(), n);
      if (a[0]) { L.set(a[0]); R.set(a[1] || a[0]); } else { L.fill(0); R.fill(0); }
      if (sd) new Float32Array(mem, ex.side(), n).set(sd);
      const pr = this.pr ||= new Float32Array(mem, ex.prm(), 8);
      for (let k = 0; k < ids.length; k++) pr[k] = p[ids[k]][0];
      const gr = ex[K.fn](n, 1, sd ? 1 : 0);
      oL.set(new Float32Array(mem, ex.outL(), n)); if (o[0][1]) oR.set(new Float32Array(mem, ex.outR(), n));
      if (K.meter) { this.gr = Math.max(this.gr, gr); if ((this.t += n) >= 1600) { this.t = 0; this.port.postMessage({ gr: this.gr }); this.gr = 0; } }
      return this.alive;
    }
  });
}
