// AudioWorklets 'nr-tone', 'nr-voice', 'nr-vcf' backed by the shared C++ core (core/nr_synth.h -> WASM).
// Every knob is a k-rate AudioParam (so wobbles and knob cables move it); inputs: [0] pitch / audio, [1] fm / gate.
const WASM_B64 = '__WASM_B64__';
function b64(s) { const T = 'ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/', L = new Uint8Array(128);
  for (let i = 0; i < 64; i++) L[T.charCodeAt(i)] = i;
  s = s.replace(/=+$/, ''); const out = new Uint8Array((s.length * 3) >> 2); let j = 0, buf = 0, bits = 0;
  for (let i = 0; i < s.length; i++) { buf = (buf << 6) | L[s.charCodeAt(i)]; bits += 6; if (bits >= 8) { bits -= 8; out[j++] = (buf >> bits) & 255; } }
  return out; }
const MOD = new WebAssembly.Module(b64(WASM_B64));
const KINDS = {
  'nr-tone':  { fn: 'tone', p: { freq: 110, fine: 0, wave: 0, pw: 0.5, sub: 0, fm: 0, ratio: 2, level: 0.7 } },
  'nr-voice': { fn: 'voice', env: 1, p: { freq: 110, fine: 0, wave: 0, fold: 0, sync: 0, ratio: 0.18, index: 0, fbk: 0, mwave: 0, ring: 0,
    atk: 0.005, dcy: 0.4, envfm: 0, glide: 0, drive: 0, level: 0.7 } },
  'nr-vcf':   { fn: 'filter', env: 2, p: { cut: 1200, reso: 0.3, drive: 0, fenv: 0, fdcy: 0.3, mode: 0 } },
};
for (const [name, K] of Object.entries(KINDS)) {
  const ids = Object.keys(K.p);
  registerProcessor(name, class extends AudioWorkletProcessor {
    static get parameterDescriptors() { return ids.map(id => ({ name: id, defaultValue: K.p[id], automationRate: 'k-rate' })); }
    constructor() { super(); this.alive = true; this.t = 0;
      this.port.onmessage = e => { if (e.data === 'kill') this.alive = false; };
      this.ex = new WebAssembly.Instance(MOD, {}).exports; this.ex._initialize(); this.ex.init(sampleRate); }
    process(i, o, p) {
      const ex = this.ex, out = o[0][0], n = out.length, a = i[0] && i[0][0], b = i[1] && i[1][0];
      if (a) new Float32Array(ex.memory.buffer, ex.in0(), n).set(a);
      if (b) new Float32Array(ex.memory.buffer, ex.in1(), n).set(b);
      const pr = this.pr ||= new Float32Array(ex.memory.buffer, ex.prm(), 16);
      for (let k = 0; k < ids.length; k++) pr[k] = p[ids[k]][0];
      const hits = ex[K.fn](n, a ? 1 : 0, b ? 1 : 0);
      out.set(new Float32Array(ex.memory.buffer, ex.out(), n));
      // ~30 fps: envelope level for the tile face
      if (K.env && (this.t += n) >= 1600) { this.t = 0; this.port.postMessage({ env: ex.env(K.env), hit: hits }); }
      else if (hits && K.env) this.port.postMessage({ env: ex.env(K.env), hit: hits });
      return this.alive;
    }
  });
}
