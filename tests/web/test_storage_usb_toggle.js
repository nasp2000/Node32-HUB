// Storage tab — USB pen support toggle (only shown when the firmware reports
// usb_pen_enabled; saving sends it; unsupported builds hide the row and send nothing).
const fs = require('fs');
const path = require('path');
const { JSDOM, VirtualConsole } = require('jsdom');

const ROOT = path.join(__dirname, '..', '..');
const ASSET = path.join(ROOT, 'chatgpt', 'src', 'webpages', 'assets', 'fragments_storage_asset.cpp');
const AUTOJS = path.join(ROOT, 'chatgpt', 'src', 'webpages', 'auto_js.h');
var passed = 0, failed = 0;
async function test(name, fn) {
  try { await fn(); passed++; console.log('  \u2713 ' + name); }
  catch (e) { failed++; console.log('  \u2717 ' + name + ': ' + e.message); }
}
function ok(v, m) { if (!v) throw new Error(m || 'assertion failed'); }
function is(a, b, m) { if (a !== b) throw new Error(m || ('expected ' + JSON.stringify(b) + ' got ' + JSON.stringify(a))); }
function pageBody() {
  const src = fs.readFileSync(ASSET, 'utf8');
  const re = /R"STORAGE\(([\s\S]*?)\)STORAGE"/g;
  const parts = []; let m;
  while ((m = re.exec(src)) !== null) parts.push(m[1]);
  ok(parts.length, 'no HTML blocks in storage asset');
  return parts.join('');
}
function extractFn(src, name) {
  const start = src.indexOf('function ' + name + '(');
  ok(start >= 0, name + ' not found');
  let i = src.indexOf('{', start), depth = 0, end = -1;
  for (; i < src.length; i++) {
    if (src[i] === '{') depth++;
    else if (src[i] === '}') { depth--; if (depth === 0) { end = i + 1; break; } }
  }
  ok(end >= 0, 'unbalanced ' + name);
  return src.substring(start, end);
}
const BODY = pageBody();
const INIT = extractFn(fs.readFileSync(AUTOJS, 'utf8'), 'initSdcardPage');
function boot(cfg) {
  const errors = [];
  const vc = new VirtualConsole();
  vc.on('jsdomError', e => errors.push(String((e && e.message) || e)));
  const calls = [];
  const dom = new JSDOM('<!doctype html><html><body>' + BODY + '</body></html>',
    { url: 'http://localhost/printer#storage', runScripts: 'outside-only', pretendToBeVisual: true, virtualConsole: vc });
  const w = dom.window;
  w.fetch = function (url, opts) {
    calls.push({ url: String(url), opts: opts || {} });
    const body = opts && opts.body;
    let usb = null;
    if (body && typeof body.get === 'function') usb = body.get('usb_pen_enabled');
    const data = String(url).indexOf('/api/sdcard-config-save') >= 0
      ? { status: 'ok' } : (String(url).indexOf('/api/sdcard-config') >= 0 ? cfg : { status: 'ok' });
    if (String(url).indexOf('/api/sdcard-config-save') >= 0) w.__lastSave = { usb: usb };
    return Promise.resolve({ ok: true, status: 200, json: function () { return Promise.resolve(data); } });
  };
  w.customAlert = function () {};
  w.showSavedCard = function () {};
  w.disableBtn = function () {};
  w.enableBtn = function () {};
  w.showLoading = function () {};
  w.hideLoading = function () {};
  w.eval(INIT + '\nwindow.__initSdcardPage = initSdcardPage;');
  return { dom: dom, w: w, errors: errors, calls: calls };
}
const wait = ms => new Promise(r => setTimeout(r, ms));
(async function run() {
  console.log('\n=== Storage tab USB pen toggle ===\n');
  const supported = boot({ status: 'ok', usb_pen_enabled: true });
  supported.w.__initSdcardPage();
  await wait(150);
  await test('supported firmware shows the checked toggle', function () {
    is(supported.errors.length, 0, supported.errors.join(' | '));
    is(supported.w.document.getElementById('sd_usb_pen_row').style.display, 'block');
    is(supported.w.document.getElementById('sd_usb_pen').checked, true);
  });
  await test('unchecking and saving posts usb_pen_enabled=0', async function () {
    supported.w.document.getElementById('sd_usb_pen').checked = false;
    supported.w.document.getElementById('sd_save').click();
    await wait(150);
    ok(supported.w.__lastSave, 'no save POST');
    is(supported.w.__lastSave.usb, '0');
  });
  supported.dom.window.close();

  const off = boot({ status: 'ok', usb_pen_enabled: false });
  off.w.__initSdcardPage();
  await wait(150);
  await test('saved-off state loads unchecked and posts 1 when re-enabled', async function () {
    is(off.w.document.getElementById('sd_usb_pen_row').style.display, 'block');
    is(off.w.document.getElementById('sd_usb_pen').checked, false);
    off.w.document.getElementById('sd_usb_pen').checked = true;
    off.w.document.getElementById('sd_save').click();
    await wait(150);
    is(off.w.__lastSave.usb, '1');
  });
  off.dom.window.close();

  const unsupported = boot({ status: 'ok' });
  unsupported.w.__initSdcardPage();
  await wait(150);
  await test('firmware without the feature hides the row and sends no key', async function () {
    is(unsupported.w.document.getElementById('sd_usb_pen_row').style.display, 'none');
    unsupported.w.document.getElementById('sd_save').click();
    await wait(150);
    ok(unsupported.w.__lastSave, 'no save POST');
    is(unsupported.w.__lastSave.usb, null);
  });
  unsupported.dom.window.close();
  console.log('\nResults: ' + passed + '/' + (passed + failed) + ' passed, ' + failed + ' failed\n');
  process.exit(failed > 0 ? 1 : 0);
})().catch(e => { console.error('Fatal:', e); process.exit(1); });
