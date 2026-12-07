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
await send('Page.reload'); await sleep(3000);
await ev(`(() => { clearAll();
  const c = addObj('clock', 40, 80), s = addObj('steps', 200, 60), v = addObj('voice', 620, 40), f = addObj('vcf', 900, 60), o = addObj('out', 1150, 80);
  const t = addObj('tone', 620, 330), l = addObj('lfo', 900, 330, { rate: 0.3, depth: 0.5 });
  addCable([c.id, 'x4'], [s.id, 'clock']); addCable([s.id, 'pitch'], [v.id, 'notes']); addCable([s.id, 'gate'], [v.id, 'gate']);
  addCable([v.id, 'out'], [f.id, 'in']); addCable([s.id, 'gate'], [f.id, 'gate']); addCable([f.id, 'out'], [o.id, 'in']);
  addCable([l.id, 'out'], [f.id, 'k:cut']);
  setVal(v, 'index', 0.55); setVal(v, 'fold', 0.35); setVal(f, 'reso', 0.8); setVal(f, 'fenv', 0.5); setVal(t, 'wave', 0.8); setVal(t, 'sub', 0.5); setVal(t, 'fm', 0.3);
  window.__ids = { v: v.id, f: f.id, o: o.id, t: t.id }; save(); })()`); await sleep(300); await ev('tidy(); hideToast(); fitView()');
await ev(`ctx && ctx.state === 'running' || togglePlay()`); await sleep(2500);
const lvl = id => ev(`(async () => { const m = M.get(__ids.${id}); let mx = 0; for (let i = 0; i < 40; i++) { mx = Math.max(mx, rms(m.A.an)); await new Promise(r => setTimeout(r, 50)); } return +mx.toFixed(3); })()`);
console.log('voice level', await lvl('v'), ' filter→out level', await lvl('o'), ' voice env', await ev(`M.get(__ids.v).env`), ' tone (unplugged) level', await lvl('t'));
console.log('pins voice:', await ev(`[...M.get(__ids.v).el.querySelectorAll('.jack')].map(j => j.dataset.pid).join(' ')`));
await sleep(300);
await send('Page.captureScreenshot', { format: 'png' }).then(r => fs.writeFileSync(outDir + '/synth.png', Buffer.from(r.data, 'base64')));
if (errs.length) console.log('errors:', errs);
p.kill(); process.exit(0);
