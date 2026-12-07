// render kick variants from the WASM core -> wav files + stats (checks every new knob does something and stays finite)
import fs from 'fs';
const mod = new WebAssembly.Module(fs.readFileSync(new URL('./nr_kick.wasm', import.meta.url)));
const sr = 48000, N = sr;
const base = { pitch: 50, decay: 0.45, sweep: 0.55, drive: 0.2, shape: 0, click: 0.5, bend: 0.035, tone: 20000, noise: 0, fm: 0, boom: 0 };
const V = { default: {}, shape_tri: { shape: 0.5 }, shape_square: { shape: 1 }, click_max: { click: 1 }, bend_zap: { bend: 0.25 }, tone_dark: { tone: 300 }, noise: { noise: 0.8 }, fm: { fm: 0.7 }, boom: { boom: 1, decay: 0.3 } };
fs.mkdirSync('variants', { recursive: true });
for (const [name, o] of Object.entries(V)) {
  const ex = new WebAssembly.Instance(mod, {}).exports; ex._initialize(); ex.init(sr);
  const P = { ...base, ...o }, out = new Float32Array(N);
  for (let i = 0; i < N; i += 128) {
    const g = new Float32Array(ex.memory.buffer, ex.in_ptr(), 128); g.fill(0); if (i === 0) g.fill(1, 0, 64);
    new Float32Array(ex.memory.buffer, ex.prm_ptr(), 11).set([P.pitch, P.decay, P.sweep, P.drive, P.shape, P.click, P.bend, P.tone, P.noise, P.fm, P.boom]);
    ex.process(128, 1); out.set(new Float32Array(ex.memory.buffer, ex.out_ptr(), 128), i);
  }
  let pk = 0, e = 0, nan = 0, zc = 0; for (let n = 0; n < N; n++) { const s = out[n]; if (!isFinite(s)) nan++; pk = Math.max(pk, Math.abs(s)); e += s * s; if (n && (out[n - 1] < 0) !== (s < 0)) zc++; }
  console.log(name.padEnd(13), 'peak', pk.toFixed(2), 'rms', Math.sqrt(e / N).toFixed(3), 'zero-x', zc, nan ? 'NaN!' : '');
  const b = Buffer.alloc(44 + N * 2); b.write('RIFF', 0); b.writeUInt32LE(36 + N * 2, 4); b.write('WAVEfmt ', 8); b.writeUInt32LE(16, 16); b.writeUInt16LE(1, 20); b.writeUInt16LE(1, 22);
  b.writeUInt32LE(sr, 24); b.writeUInt32LE(sr * 2, 28); b.writeUInt16LE(2, 32); b.writeUInt16LE(16, 34); b.write('data', 36); b.writeUInt32LE(N * 2, 40);
  out.forEach((s, i) => b.writeInt16LE(Math.round(Math.max(-1, Math.min(1, s)) * 32767), 44 + i * 2)); fs.writeFileSync(`variants/${name}.wav`, b);
}
