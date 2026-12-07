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
await ev('localStorage.clear()'); await send('Page.reload'); await sleep(3000); await ev(`ctx && ctx.state === 'running' || togglePlay()`); await sleep(1500); await ev('ctx && ctx.state === "running" || togglePlay()'); await sleep(2000);
// peak output level over 2.2 s (one bar at 110 bpm)
await send('Emulation.setDeviceMetricsOverride', { width: 1600, height: 1000, deviceScaleFactor: 1.5, mobile: false });
await ev(`loadPreset('warehouse')`); await sleep(500); await ev(`ctx && ctx.state === 'running' || togglePlay()`);
await ev(`(() => { const r = [...M.values()].find(m => m.type === 'rec'); window.__r = { mx: 0, play: 0 }; setInterval(() => { __r.mx = Math.max(__r.mx, rms(r.A.an)); if (r.playing) __r.play++; }, 30); })()`);
await sleep(8000);
console.log('sample slot:', await ev(`({ maxRms: __r.mx.toFixed(3), playingTicks: __r.play })`));
await ev(`(async () => { const r = [...M.values()].find(m => m.type === 'rec'); const b = new Float32Array(48000).map((_, i) => Math.sin(i / 48000 * 2 * Math.PI * 440) * 0.5);
  await recLoadFile(r, new File([wavOf(b, 48000)], 'test.wav', { type: 'audio/wav' })); })()`); await sleep(500);
console.log('file loaded:', await ev(`(() => { const r = [...M.values()].find(m => m.type === 'rec'); return { len: r.take.length, key: r.v.take, err: r.err }; })()`));
await send('Page.reload'); await sleep(3000); await ev(`ctx && ctx.state === 'running' || togglePlay()`); await sleep(1500);
console.log('after reload:', await ev(`(() => { const r = [...M.values()].find(m => m.type === 'rec'); return { key: r.v.take, len: r.take?.length }; })()`));
console.log('errors:', errs); s.close(); p.kill(); process.exit(0);
