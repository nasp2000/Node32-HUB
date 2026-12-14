// Tab bars on the PLC pages (/modbus-rtu, /modbus-tcp, /s7, /omron).
//
// Regression for "the tabs never appear". Three separate causes, all covered here:
//  - /modbus-tcp looked the section up by its h2 text and got a parent without the
//    section class, so the bar had no panels to insert into;
//  - /modbus-rtu shipped a duplicated, malformed findSection() — a syntax error, so
//    the whole tab script never ran;
//  - /omron inserted the bar into `.omron` (the page div) instead of `.omron .wrap`,
//    which threw NotFoundError.
// Each case runs the SHIPPED script against the SHIPPED markup.
const fs = require('fs');
const path = require('path');
const { JSDOM, VirtualConsole } = require('jsdom');

const ASSETS = path.join(__dirname, '..', '..', 'chatgpt', 'src', 'webpages', 'assets');
const ROUTES = path.join(__dirname, '..', '..', 'chatgpt', 'src', 'webpages', 'routes');
const RENDERERS = path.join(__dirname, '..', '..', 'chatgpt', 'src', 'webpages', 'renderers');

var passed = 0, failed = 0;
function test(name, fn) {
  try { fn(); passed++; console.log('  \u2713 ' + name); }
  catch (e) { failed++; console.log('  \u2717 ' + name + ': ' + e.message); }
}
function ok(v, m) { if (!v) throw new Error(m || 'assertion failed'); }
function is(a, b, m) { if (a !== b) throw new Error(m || ('expected ' + JSON.stringify(b) + ' got ' + JSON.stringify(a))); }

// Raw blob of a PROGMEM asset or script: R"TAG( ... )TAG"
function raw(file, marker) {
  const src = fs.readFileSync(file, 'utf8');
  const i = src.indexOf(marker);
  ok(i > 0, marker + ' not found in ' + path.basename(file));
  const open = src.indexOf('R"', i);
  const paren = src.indexOf('(', open);
  const tag = src.slice(open + 2, paren);
  const start = paren + 1;
  const end = src.indexOf(')' + tag + '"', start);
  ok(end > start, marker + ' blob not closed');
  return src.slice(start, end);
}
function blob(file, marker) { return raw(file, marker); }
// A constant that wraps its JS in <style>/<script> tags: return the script bodies.
function script(file, marker) {
  const html = raw(file, marker);
  const blocks = [...html.matchAll(/<script>([\s\S]*?)<\/script>/g)].map(m => m[1]);
  ok(blocks.length > 0, marker + ' has no <script> block');
  return blocks.join('\n');
}

function dom(html) {
  const vc = new VirtualConsole();
  const errors = [];
  vc.on('jsdomError', e => errors.push(String((e && e.message) || e)));
  const d = new JSDOM('<!DOCTYPE html><html><head><meta charset="utf-8"></head><body>' + html + '</body></html>',
    { url: 'http://localhost/', runScripts: 'outside-only', pretendToBeVisual: true, virtualConsole: vc });
  return { dom: d, w: d.window, d: d.window.document, errors: errors };
}
function tick() { return new Promise(r => setTimeout(r, 20)); }

(async function run() {
  // 1. /modbus-tcp — three sections, one tab each (this page had no bar at all).
  {
    const html = blob(path.join(ASSETS, 'page_modbus_asset.cpp'), 'PAGE_MODBUS_TCP[]');
    const js = script(path.join(RENDERERS, 'modbus_renderer.cpp'), 'MODBUS_TCP_TABS_JS[]');
    const h = dom(html);
    h.w.eval(js);
    test('modbus-tcp: tab bar with 3 tabs', () => {
      is(h.d.querySelectorAll('.mbtcp-tab-bar').length, 1);
      is(h.d.querySelectorAll('.mbtcp-tab-bar .mbtcp-tab-btn').length, 3);
      is(h.d.querySelectorAll('.mbtcp-tab-panel.active').length, 1, 'only one panel open');
    });
  }

  // 2. /modbus-rtu — the malformed findSection() made the script a syntax error.
  {
    const html = blob(path.join(ASSETS, 'page_modbus_asset.cpp'), 'PAGE_MODBUS_RTU[]');
    const js = script(path.join(RENDERERS, 'modbus_renderer.cpp'), 'MODBUS_RTU_TABS_JS[]');
    const h = dom(html);
    h.w.eval(js);
    test('modbus-rtu: tab bar with 3 tabs', () => {
      is(h.d.querySelectorAll('.mb-tab-bar').length, 1);
      is(h.d.querySelectorAll('.mb-tab-bar .mb-tab-btn').length, 3);
      is(h.d.querySelectorAll('.mb-tab-panel.active').length, 1);
    });
  }

  // 3. /s7 — the script lives in the route and takes every .section-box under .wrap.
  {
    const html = blob(path.join(ASSETS, 'page_s7_asset.h'), 'PAGE_S7_HTML[]');
    const js = script(path.join(ROUTES, 'web_routes_modbus.cpp'), 'S7_TABS_JS[]');
    const h = dom(html);
    h.w.eval(js);
    test('s7: tab bar built from the section boxes', () => {
      is(h.d.querySelectorAll('.s7-tab-bar').length, 1);
      ok(h.d.querySelectorAll('.s7-tab-bar .s7-tab-btn').length >= 2, 'at least two tabs');
      is(h.d.querySelectorAll('.s7-tab-panel.active').length, 1);
    });
  }

  // 4. /omron — its own script builds the bar after load() resolves.
  {
    const html = blob(path.join(ASSETS, 'page_omron_asset.h'), 'PAGE_OMRON_HTML[]');
    const h = dom(html);
    h.w.fetch = () => Promise.resolve({ ok: true, status: 200, json: () => Promise.resolve({ devices: [] }) });
    const blocks = [...html.matchAll(/<script>([\s\S]*?)<\/script>/g)].map(m => m[1]);
    ok(blocks.length >= 2, 'two script blocks');
    blocks.forEach((b, i) => { try { h.w.eval(b); } catch (e) { throw new Error('block ' + i + ': ' + e.message); } });
    await tick();
    test('omron: tab bar built inside .wrap', () => {
      is(h.d.querySelectorAll('.omron-tab-bar').length, 1);
      is(h.d.querySelectorAll('.omron-tab-bar .omron-tab-btn').length, 2);
      is(h.d.querySelectorAll('.omron-tab-panel.active').length, 1);
    });
    test('omron: tabs switch panels', () => {
      h.d.querySelectorAll('.omron-tab-bar .omron-tab-btn')[1].click();
      ok(h.d.getElementById('omSec2').className.indexOf('active') >= 0, 'second panel open');
      ok(h.d.getElementById('omSec1').className.indexOf('active') < 0, 'first panel closed');
    });
  }

  console.log('\nResults: ' + passed + '/' + (passed + failed) + ' passed, ' + failed + ' failed');
  process.exit(failed === 0 ? 0 : 1);
})();
