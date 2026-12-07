import fs from 'fs';
const mod = new WebAssembly.Module(fs.readFileSync(process.argv[2]));
const mk = () => { const ex = new WebAssembly.Instance(mod, {}).exports; ex._initialize(); ex.init(48000); return ex; };
const run = (fn, prm, secs, feed, side) => { const ex = mk(), N = 128, m = () => ex.memory.buffer; let e = [0, 0], pk = 0, nan = 0, n = 0, grMax = 0, tail = [0, 0], corr = 0, c2 = [0, 0];
  const pr = new Float32Array(m(), ex.prm(), 8); prm.forEach((v, k) => pr[k] = v);
  for (let b = 0; b < secs * 48000 / N; b++) { const L = new Float32Array(m(), ex.inL(), N), R = new Float32Array(m(), ex.inR(), N), S = new Float32Array(m(), ex.side(), N);
    feed(b, L, R); if (side) side(b, S); const gr = ex[fn](N, 1, side ? 1 : 0); grMax = Math.max(grMax, gr);
    const oL = new Float32Array(m(), ex.outL(), N), oR = new Float32Array(m(), ex.outR(), N);
    for (let k = 0; k < N; k++) { const l = oL[k], r = oR[k]; if (!isFinite(l) || !isFinite(r)) nan++; pk = Math.max(pk, Math.abs(l), Math.abs(r)); n++;
      if (b * N > 48000 * 1.0) { tail[0] += l * l; tail[1] += r * r; corr += l * r; } } }
  return { peak: +pk.toFixed(2), nan, tailRms: tail.map(t => +Math.sqrt(t / n).toFixed(4)), LRcorr: +(corr / Math.sqrt(tail[0] * tail[1] + 1e-12)).toFixed(2), grMax: +grMax.toFixed(1) }; };
const click = (b, L, R) => { L.fill(0); R.fill(0); if (b === 0) { L[0] = 1; R[0] = 1; } };
console.log('hall rt 2.5 wide 1  ', run('verb', [0.6, 2.5, 0.4, 0.02, 1, 1], 2, click));
console.log('hall rt 0.5         ', run('verb', [0.6, 0.5, 0.4, 0.02, 1, 1], 2, click));
console.log('hall rt 8 size max   ', run('verb', [1, 8, 0.1, 0.2, 1.5, 1], 4, click));
console.log('hall wide 0 (mono)   ', run('verb', [0.6, 2.5, 0.4, 0.02, 0, 1], 2, click));
let s = 1; const noise = (b, L, R) => { for (let k = 0; k < 128; k++) { s = (s * 1664525 + 1013904223) >>> 0; L[k] = R[k] = (s / 2 ** 31 - 1) * 0.9; } };
console.log('comp loud noise -18/4', run('comp', [-18, 4, 0.01, 0.15, 0], 2, noise));
console.log('comp sidechain kick  ', run('comp', [-30, 10, 0.002, 0.2, 0], 2, noise, (b, S) => S.fill(b % 94 < 10 ? 1 : 0)));
