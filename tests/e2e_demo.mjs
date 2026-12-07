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
await ev(`loadPreset('dream')`); await sleep(500);
await ev(`ctx && ctx.state === 'running' || togglePlay()`); await sleep(300);
await ev(`(() => { const a = ctx.createAnalyser(); a.fftSize = 2048; master.connect(a); window.__p = { pk: 0, ss: 0, n: 0, nan: 0 };
  setInterval(() => { const b = new Float32Array(2048); a.getFloatTimeDomainData(b); for (const x of b) { if (isNaN(x)) __p.nan++; __p.pk = Math.max(__p.pk, Math.abs(x)); __p.ss += x*x; __p.n++; } }, 40); })()`);
await sleep(8000);
console.log('master:', await ev(`({ peak: __p.pk.toFixed(3), rms: Math.sqrt(__p.ss/__p.n).toFixed(3), nan: __p.nan, gr: [...M.values()].find(m => m.type === 'comp').gr?.toFixed(1), tiles: M.size, cables: cables.length })`));
const shot = await send('Page.captureScreenshot', { format: 'png' }); fs.writeFileSync(outDir + '/demo.png', Buffer.from(shot.data, 'base64'));
console.log('errors:', errs);
s.close(); p.kill(); process.exit(0);
