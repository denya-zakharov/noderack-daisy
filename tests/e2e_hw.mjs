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
await ev('localStorage.clear()'); await send('Page.reload'); await sleep(6000);   // start from the default patch
// peak output level over 2.2 s (one bar at 110 bpm)
const K = `[...M.values()].find(m => m.type === 'kick')`, CL = `[...M.values()].find(m => m.type === 'clock')`, O = `[...M.values()].find(m => m.type === 'out')`;
await send('Emulation.setDeviceMetricsOverride', { width: 1500, height: 950, deviceScaleFactor: 1, mobile: false });
// My Daisy: 4 pots, 2 buttons (tap tempo, play/stop), gate = clock in
await ev(`HW.pots = 4; HW.btns = 2; HW.btnFn = [2, 1, 2, 3]; HW.gate = 2; saveHW()`);
await ev(`(() => { const k = ${K}, c = ${CL}, o = ${O}, l = addObj('lfo', k.x, k.y + 260, { depth: 0.6 }); addCable([l.id, 'out'], [k.id, 'k:pitch']); window.__lfo = l.id;
  setPot(k, 'pitch', 0); setPot(k, 'bend', 1); setPot(c, 'bpm', 2); setPot(l, 'rate', 3); setPot(k, 'decay', 3); })()`);   // decay steals pot 4 from rate
console.log('badges:', await ev(`[...document.querySelectorAll('.enc i.pb')].map(b => b.closest('.obj').dataset.mid + '.' + b.parentElement.dataset.p + '=' + b.textContent).join(' ')`));
// right-click menu on kick pitch knob
const r = await ev(`(() => { const e = ${K}.enc.pitch.getBoundingClientRect(); return [e.x + 12, e.y + 12]; })()`);
await ev(`window.__cm = 0; addEventListener('contextmenu', () => __cm++, true); 0`);
console.log("hit el:", await ev("document.elementFromPoint(" + r[0] + "," + r[1] + ")?.className"), r, await ev("JSON.stringify(" + "[...M.values()].find(m => m.type === 'kick').enc.pitch.getBoundingClientRect())"));
await send('Input.dispatchMouseEvent', { type: 'mouseMoved', x: r[0], y: r[1] });
await send('Input.dispatchMouseEvent', { type: 'mousePressed', x: r[0], y: r[1], button: 'right', clickCount: 1 });
await send('Input.dispatchMouseEvent', { type: 'mouseReleased', x: r[0], y: r[1], button: 'right', clickCount: 1 });
await sleep(300);
console.log('contextmenu events:', await ev('__cm'));
console.log('potmenu:', await ev(`potmenu.hidden ? 'HIDDEN' : potmenu.innerText.split(String.fromCharCode(10)).join(' | ')`));
await send('Page.captureScreenshot', { format: 'png' }).then(r => fs.writeFileSync(outDir + '/hw_potmenu.png', Buffer.from(r.data, 'base64')));
await ev(`closePotMenu()`);
await ev(`exportFirmware()`); await sleep(400);
const x = await ev(`({ b64: __lastExport.b64, rep: document.querySelector('#xmenu .rep')?.textContent })`);
fs.writeFileSync(outDir + '/export_hw.bin', Buffer.from(x.b64, 'base64'));
console.log('\n' + x.rep);
await send('Page.captureScreenshot', { format: 'png' }).then(r => fs.writeFileSync(outDir + '/hw_export.png', Buffer.from(r.data, 'base64')));
// survives reload
await sleep(600); await send('Page.reload'); await sleep(5000);
console.log('\nafter reload badges:', await ev(`[...document.querySelectorAll('.enc i.pb')].map(b => b.parentElement.dataset.p + '=' + b.textContent).join(' ')`), ' HW:', await ev('JSON.stringify(HW)'));
if (errs.length) console.log('errors:', errs);
p.kill(); process.exit(0);
