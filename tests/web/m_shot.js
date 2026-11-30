#!/usr/bin/env node
// Phone screenshot: real Chromium at 390x844 (CSS px, dpr 1) over CDP.
// usage: node m_shot.js <file.html> <out.png> [jsFile] [#step]
//   jsFile runs once after load (e.g. click a System sub-tab) and is optional.
const { spawn } = require('child_process');
const fs = require('fs');
const path = require('path');

const SRC = process.argv[2];
const OUT = process.argv[3];
const JS = process.argv[4];
const HASH = process.argv[5] || '';
const port = 19800 + Math.floor(Math.random() * 150);

function rpc(ws, id, method, params) {
  return new Promise((resolve, reject) => {
    const onMsg = (ev) => {
      const m = JSON.parse(ev.data);
      if (m.id === id) { ws.removeEventListener('message', onMsg); resolve(m.result); }
    };
    ws.addEventListener('message', onMsg);
    ws.send(JSON.stringify({ id, method, params }));
    setTimeout(() => reject(new Error('timeout ' + method)), 25000);
  });
}

(async () => {
  const chrome = spawn('chromium', ['--headless', '--disable-gpu', '--no-sandbox',
    '--hide-scrollbars', `--remote-debugging-port=${port}`, 'about:blank'], { stdio: 'ignore' });
  let tabs = null;
  for (let i = 0; i < 40 && !tabs; i++) {
    await new Promise((r) => setTimeout(r, 400));
    try {
      const t = (await (await fetch(`http://127.0.0.1:${port}/json`)).json())
        .filter((x) => x.type === 'page' && !String(x.url).startsWith('chrome-extension://'));
      tabs = t.length ? t : null;
    } catch (e) { tabs = null; }
  }
  if (!tabs) { chrome.kill(); throw new Error('no tab'); }
  const ws = new WebSocket(tabs[0].webSocketDebuggerUrl);
  await new Promise((r) => ws.addEventListener('open', r));
  let id = 1;
  await rpc(ws, id++, 'Page.enable', {});
  await rpc(ws, id++, 'Emulation.setDeviceMetricsOverride',
    { width: 390, height: 844, deviceScaleFactor: 1, mobile: true });
  await rpc(ws, id++, 'Page.navigate', { url: 'file://' + path.resolve(SRC) + HASH });
  for (let i = 0; i < 40; i++) {
    await new Promise((r) => setTimeout(r, 250));
    const t = await rpc(ws, id++, 'Runtime.evaluate',
      { expression: 'document.readyState', returnByValue: true });
    if (t.result && t.result.value === 'complete') break;
  }
  await new Promise((r) => setTimeout(r, 1200));
  if (JS && fs.existsSync(JS)) {
    const r = await rpc(ws, id++, 'Runtime.evaluate',
      { expression: fs.readFileSync(JS, 'utf8'), returnByValue: true });
    if (r.exceptionDetails) console.error('JS ERR', JSON.stringify(r.exceptionDetails).slice(0, 240));
    await new Promise((r2) => setTimeout(r2, 900));
  }
  const shot = await rpc(ws, id++, 'Page.captureScreenshot', { format: 'png' });
  const buf = Buffer.from(shot.data, 'base64');
  fs.mkdirSync(path.dirname(path.resolve(OUT)), { recursive: true });
  fs.writeFileSync(OUT, buf);
  console.log(`shot -> ${OUT} (${buf.length} B)`);
  ws.close(); chrome.kill();
})().catch((e) => { console.error('FAIL', e.message); process.exit(1); });
