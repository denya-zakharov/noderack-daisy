// Offline check: render 2 s from the WASM core, sweep cutoff like a turning knob, write WAV + stats.
import fs from 'fs';
const ex=new WebAssembly.Instance(new WebAssembly.Module(fs.readFileSync('web/nr_core.wasm')),{}).exports;
ex._initialize(); const sr=48000; ex.nr_init(sr);
const N=sr*2, out=new Float32Array(N);
for(let i=0;i<N;i+=128){ ex.nr_set_norm(1,i/N); const p=ex.nr_process(128);
  out.set(new Float32Array(ex.memory.buffer,p,128).subarray(0,Math.min(128,N-i)),i); }
let peak=0,rms=0,nan=0; for(const s of out){ if(!isFinite(s))nan++; peak=Math.max(peak,Math.abs(s)); rms+=s*s; }
console.log({peak:peak.toFixed(3),rms:Math.sqrt(rms/N).toFixed(3),nan});
const b=Buffer.alloc(44+N*2); b.write('RIFF',0);b.writeUInt32LE(36+N*2,4);b.write('WAVEfmt ',8);
b.writeUInt32LE(16,16);b.writeUInt16LE(1,20);b.writeUInt16LE(1,22);b.writeUInt32LE(sr,24);b.writeUInt32LE(sr*2,28);
b.writeUInt16LE(2,32);b.writeUInt16LE(16,34);b.write('data',36);b.writeUInt32LE(N*2,40);
out.forEach((s,i)=>b.writeInt16LE(Math.max(-32767,Math.min(32767,Math.round(s*32767))),44+i*2));
fs.writeFileSync('sweep.wav',b); console.log('sweep.wav written');
