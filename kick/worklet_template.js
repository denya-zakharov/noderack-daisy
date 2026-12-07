// AudioWorklet 'nr-kick' backed by the shared C++ core (core/nr_kick.h -> WASM).
// Drop-in replacement for the JS nr-kick: same AudioParams, same input, same 'hit' message.
const WASM_B64 = '__WASM_B64__';
function b64(s) { const T = 'ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/', L = new Uint8Array(128);
  for (let i = 0; i < 64; i++) L[T.charCodeAt(i)] = i;
  s = s.replace(/=+$/, ''); const out = new Uint8Array((s.length * 3) >> 2); let j = 0, buf = 0, bits = 0;
  for (let i = 0; i < s.length; i++) { buf = (buf << 6) | L[s.charCodeAt(i)]; bits += 6; if (bits >= 8) { bits -= 8; out[j++] = (buf >> bits) & 255; } }
  return out; }
const MOD = new WebAssembly.Module(b64(WASM_B64));
registerProcessor('nr-kick', class extends AudioWorkletProcessor {
  static get parameterDescriptors() { return [
    { name: 'pitch', defaultValue: 50, automationRate: 'k-rate' }, { name: 'decay', defaultValue: 0.5, automationRate: 'k-rate' },
    { name: 'sweep', defaultValue: 0.5, automationRate: 'k-rate' }, { name: 'drive', defaultValue: 0.2, automationRate: 'k-rate' },
    // new knobs (C++ core only); defaults = original sound
    { name: 'shape', defaultValue: 0, automationRate: 'k-rate' }, { name: 'click', defaultValue: 0.5, automationRate: 'k-rate' },
    { name: 'bend', defaultValue: 0.035, automationRate: 'k-rate' }, { name: 'tone', defaultValue: 20000, automationRate: 'k-rate' },
    { name: 'noise', defaultValue: 0, automationRate: 'k-rate' }, { name: 'fm', defaultValue: 0, automationRate: 'k-rate' },
    { name: 'boom', defaultValue: 0, automationRate: 'k-rate' }]; }
  constructor() {
    super(); this.alive = true;
    this.port.onmessage = e => { if (e.data === 'kill') this.alive = false; };
    this.ex = new WebAssembly.Instance(MOD, {}).exports; this.ex._initialize(); this.ex.init(sampleRate);
  }
  process(i, o, p) {
    const ex = this.ex, out = o[0][0], n = out.length, x = i[0] && i[0][0];
    if (x) new Float32Array(ex.memory.buffer, ex.in_ptr(), n).set(x);
    const pr = this.pr ||= new Float32Array(ex.memory.buffer, ex.prm_ptr(), 11);
    pr[0] = p.pitch[0]; pr[1] = p.decay[0]; pr[2] = p.sweep[0]; pr[3] = p.drive[0];
    pr[4] = p.shape[0]; pr[5] = p.click[0]; pr[6] = p.bend[0]; pr[7] = p.tone[0];
    pr[8] = p.noise[0]; pr[9] = p.fm[0]; pr[10] = p.boom[0];
    const hits = ex.process(n, x ? 1 : 0);
    out.set(new Float32Array(ex.memory.buffer, ex.out_ptr(), n));
    if (hits) this.port.postMessage(1);
    return this.alive;
  }
});
