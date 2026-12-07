// A/B: original JS nr-kick algorithm vs C++ core in WASM, same trigger, same params.
import fs from 'fs';
const mod = new WebAssembly.Module(fs.readFileSync(new URL('./nr_kick.wasm', import.meta.url)));
console.log('wasm imports:', WebAssembly.Module.imports(mod).length);
const ex = new WebAssembly.Instance(mod, {}).exports; ex._initialize();
const sr = 48000, N = sr, P = { pitch: 52, decay: 0.3, sweep: 0.7, drive: 0.45 };
ex.init(sr);
const wasm = new Float32Array(N);
for (let i = 0; i < N; i += 128) {
  const g = new Float32Array(ex.memory.buffer, ex.in_ptr(), 128); g.fill(0); if (i === 0) g.fill(1, 0, 64);
  new Float32Array(ex.memory.buffer, ex.prm_ptr(), 11).set([P.pitch, P.decay, P.sweep, P.drive, 0, 0.5, 0.035, 20000, 0, 0, 0]); ex.process(128, 1);
  wasm.set(new Float32Array(ex.memory.buffer, ex.out_ptr(), 128).subarray(0, Math.min(128, N - i)), i);
}
// original JS (from index.html nr-kick), click removed (random) — compare after 2 ms
const js = new Float32Array(N); let t = 0, ph = 0; const dr = 1 + P.drive * 6, norm = Math.tanh(dr);
for (let n = 0; n < N; n++) { const env = Math.exp(-t / P.decay); if (env < 1e-4) { js[n] = 0; continue; }
  ph += P.pitch * (1 + P.sweep * 6 * Math.exp(-t / 0.035)) / sr; js[n] = Math.tanh(Math.sin(2 * Math.PI * ph) * env * dr) / norm; t += 1 / sr; }
let maxd = 0, peak = 0; for (let n = 96; n < N; n++) { maxd = Math.max(maxd, Math.abs(js[n] - wasm[n])); peak = Math.max(peak, Math.abs(wasm[n])); }
console.log({ peak: peak.toFixed(3), maxDiffAfter2ms: maxd.toExponential(2) });
