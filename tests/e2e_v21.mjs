// mute + firmware export end-to-end in headless Chrome
import { spawn } from 'child_process';
import fs from 'fs';
const url = process.argv[2], outDir = process.argv[3], chrome = 'C:/Program Files/Google/Chrome/Application/chrome.exe';
const p = spawn(chrome, ['--headless=new', '--remote-debugging-port=9334', '--autoplay-policy=no-user-gesture-required',
  '--user-data-dir=' + process.env.TEMP + '/cdp-prof2', 'about:blank'], { stdio: 'ignore' });
const sleep = ms => new Promise(r => setTimeout(r, ms));
let ws; for (let i = 0; i < 40 && !ws; i++) { await sleep(250); try { const l = await (await fetch('http://127.0.0.1:9334/json')).json(); const pg = l.find(x => x.type === 'page'); if (pg) ws = pg.webSocketDebuggerUrl; } catch {} }
const s = new WebSocket(ws); await new Promise(r => s.onopen = r);
let id = 0; const pend = {}; const errs = [];
s.onmessage = e => { const m = JSON.parse(e.data); if (m.id && pend[m.id]) { pend[m.id](m.result); delete pend[m.id]; }
  if (m.method === 'Runtime.exceptionThrown') errs.push(m.params.exceptionDetails.exception?.description || m.params.exceptionDetails.text);
  if (m.method === 'Runtime.consoleAPICalled' && m.params.type === 'error') errs.push(m.params.args.map(a => a.value ?? a.description).join(' ')); };
const send = (method, params = {}) => new Promise(r => { pend[++id] = r; s.send(JSON.stringify({ id, method, params })); });
const ev = async expr => { const r = await send('Runtime.evaluate', { expression: expr, awaitPromise: true, returnByValue: true });
  if (r.exceptionDetails) throw new Error(r.exceptionDetails.exception?.description || r.exceptionDetails.text); return r.result.value; };
await send('Runtime.enable'); await send('Page.navigate', { url });
await sleep(1500);
await ev('localStorage.clear()'); await send('Page.reload'); await sleep(4000); await ev('ctx && ctx.state === "running" || togglePlay()'); await sleep(2000);
// peak output level over 2.2 s (one bar at 110 bpm)
await send('Emulation.setDeviceMetricsOverride', { width: 1600, height: 1000, deviceScaleFactor: 1.5, mobile: false });
await ev(`(() => { clearAll();
  const c = addObj('clock', 0, 0), t = addObj('turing', 0, 0), v = addObj('voice', 0, 0), cp = addObj('comp', 0, 0), h = addObj('hall', 0, 0), o = addObj('out', 0, 0);
  addCable([c.id, 'x4'], [t.id, 'clock']); addCable([t.id, 'pitch'], [v.id, 'notes']); addCable([t.id, 'gate'], [v.id, 'gate']);
  addCable([v.id, 'out'], [cp.id, 'in']); addCable([cp.id, 'out'], [h.id, 'in']); addCable([h.id, 'out'], [o.id, 'in']);
  setVal(cp, 'thr', -30); setVal(cp, 'ratio', 8);
  window.__i = { t: t.id, cp: cp.id, h: h.id }; save(); })()`);
await sleep(300); await ev('tidy(); hideToast(); fitView()'); await sleep(300);
await ev(`ctx && ctx.state === 'running' || togglePlay()`);
await ev(`(() => { const h = M.get(__i.h); const sp = ctx.createChannelSplitter(2); h.A.nodes[0].connect(sp);
  const L = ctx.createAnalyser(), R = ctx.createAnalyser(); L.fftSize = R.fftSize = 2048; sp.connect(L, 0); sp.connect(R, 1);
  window.__st = { L, R, n: 0, sl: 0, sr: 0, slr: 0 };
  window.__tick = setInterval(() => { const a = new Float32Array(2048), b = new Float32Array(2048); L.getFloatTimeDomainData(a); R.getFloatTimeDomainData(b);
    for (let i = 0; i < 2048; i++) { __st.sl += a[i]*a[i]; __st.sr += b[i]*b[i]; __st.slr += a[i]*b[i]; } __st.n += 2048; }, 40);
  const t = M.get(__i.t); window.__steps = []; const old = t.A.port.onmessage;
  t.A.port.onmessage = e => { old(e); if (e.data.step != null) __steps.push(e.data.step); }; })()`);
await sleep(4000);
const r1 = await ev(`(() => { const s = __st, t = M.get(__i.t), cp = M.get(__i.cp);
  return { rmsL: Math.sqrt(s.sl/s.n).toFixed(4), rmsR: Math.sqrt(s.sr/s.n).toFixed(4), corr: (s.slr/Math.sqrt(s.sl*s.sr)).toFixed(2), gr: cp.gr, steps: __steps.slice(-20).join(','), mem: t.v.mem.length }; })()`);
console.log('hall+comp, wide 1:', r1);
await ev(`(() => { const t = M.get(__i.t), h = M.get(__i.h); setVal(t, 'start', 12); setVal(t, 'len', 4); setVal(h, 'wide', 0);
  Object.assign(__st, { n: 0, sl: 0, sr: 0, slr: 0 }); __steps.length = 0; })()`);
await sleep(3000);
const r2 = await ev(`(() => { const s = __st; return { corr: (s.slr/Math.sqrt(s.sl*s.sr)).toFixed(2), steps: __steps.slice(-16).join(',') }; })()`);
console.log('scrub start 13 len 4, wide 0:', r2);
await ev(`(() => { const t = M.get(__i.t); window.__m0 = t.v.mem.join(); setVal(t, 'change', 1); })()`); await sleep(1500);
console.log('change=1 mutated:', await ev(`M.get(__i.t).v.mem.join() !== __m0`));
await ev(`(() => { const t = M.get(__i.t); setVal(t, 'change', 0); window.__m1 = t.v.mem.join(); })()`); await sleep(1500);
console.log('change=0 locked:', await ev(`M.get(__i.t).v.mem.join() === __m1`));
const shot = await send('Page.captureScreenshot', { format: 'png' }); fs.writeFileSync(outDir + '/v21.png', Buffer.from(shot.data, 'base64'));
await send('Page.reload'); await sleep(3500);
console.log('after reload:', await ev(`(() => { const t = [...M.values()].find(x => x.type === "turing"); return { start: t.v.start, len: t.v.len, memLen: t.v.mem.length }; })()`).catch(e => 'ERR ' + e.message));
console.log('errors:', errs);
s.close(); p.kill(); process.exit(0);
