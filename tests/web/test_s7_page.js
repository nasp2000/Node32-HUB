// /s7 page — Familia preset reflects saved Rack/Slot, Test button uses query params.
const fs = require('fs');
const path = require('path');
const { JSDOM, VirtualConsole } = require('jsdom');

const ASSET = path.join(__dirname, '..', '..', 'chatgpt', 'src', 'webpages', 'assets',
                        'page_s7_asset.h');
var passed = 0, failed = 0;
function test(name, fn) {
  try { fn(); passed++; console.log('  \u2713 ' + name); }
  catch (e) { failed++; console.log('  \u2717 ' + name + ': ' + e.message); }
}
function ok(v, m) { if (!v) throw new Error(m || 'assertion failed'); }
function is(a, b, m) { if (a !== b) throw new Error(m || ('expected ' + JSON.stringify(b) + ' got ' + JSON.stringify(a))); }

function markup() {
  const src = fs.readFileSync(ASSET, 'utf8');
  const i = src.indexOf('PAGE_S7_HTML[] PROGMEM = R"S7HTML(');
  ok(i > 0, 'PAGE_S7_HTML not found');
  const start = src.indexOf('R"S7HTML(', i) + 'R"S7HTML('.length;
  const end = src.indexOf(')S7HTML"', start);
  ok(end > start, 's7 blob not closed');
  return src.slice(start, end);
}

function plc(rack, slot) {
  return { slaveId: 7, name: 'S7 Sim', enabled: true, isTcp: true, protocol: 1,
           tcpHost: '192.168.1.6', tcpPort: 102, s7Rack: rack, s7Slot: slot, s7Db: 1,
           pollMs: 60000, retries: 1, timeoutMs: 3000,
           regs: [{ addr: 0, type: 0, label: 'Word 0', unit: '', scale: 1, log: true }] };
}

function load(devices, live) {
  const cfg = { enabled: true, devices: devices };
  const tests = [];
  const vc = new VirtualConsole();
  const errors = [];
  vc.on('jsdomError', e => errors.push(String((e && e.message) || e)));
  const html = '<!DOCTYPE html><html><head><meta charset="utf-8"></head><body>' + markup() + '</body></html>';
  const dom = new JSDOM(html, {
    runScripts: 'dangerously',
    url: 'http://192.168.1.11/s7',
    pretendToBeVisual: true,
    virtualConsole: vc,
    beforeParse: w => {
      w.fetch = (u, o) => {
        const url = String(u);
        if (url.indexOf('/api/modbus/config') === 0)
          return Promise.resolve({ ok: true, status: 200, json: () => Promise.resolve(JSON.parse(JSON.stringify(cfg))) });
        if (url.indexOf('/api/modbus/live') === 0)
          return Promise.resolve({ ok: true, status: 200, json: () => Promise.resolve(live || []) });
        if (url.indexOf('/api/s7/test') === 0) {
          tests.push(url);
          return Promise.resolve({ ok: true, status: 200, json: () => Promise.resolve({ success: true, pdu: 240 }) });
        }
        return Promise.resolve({ ok: true, status: 200, json: () => Promise.resolve({}) });
      };
    }
  });
  return { dom: dom, d: dom.window.document, tests: tests, errors: errors };
}

function tick() { return new Promise(r => setTimeout(r, 15)); }

(async function run() {
  {
    const h = load([plc(0, 1)]);
    await tick();
    test('saved Rack/Slot selects the matching Familia preset', () => {
      is(h.errors.length, 0, 'script errors: ' + h.errors.join(' | '));
      const card = h.d.querySelector('.plc');
      const sel = card.querySelector('select:not([data-k="type"])');
      ok(sel, 'Familia select');
      is(sel.value, '0,1', 'selected preset');
    });
    const tb = h.d.querySelector('[data-test="0"]');
    ok(tb, 'test button');
    tb.click();
    await tick();
    test('test button calls /api/s7/test with the card values in the query', () => {
      is(h.tests.length, 1, 'one test');
      ok(h.tests[0].indexOf('host=192.168.1.6') >= 0, 'host: ' + h.tests[0]);
      ok(h.tests[0].indexOf('port=102') >= 0, 'port: ' + h.tests[0]);
      ok(h.tests[0].indexOf('rack=0') >= 0, 'rack: ' + h.tests[0]);
      ok(h.tests[0].indexOf('slot=1') >= 0, 'slot: ' + h.tests[0]);
      ok(h.d.getElementById('s7t_0').textContent.indexOf('OK') >= 0, 'result: ' + h.d.getElementById('s7t_0').textContent);
    });
  }
  {
    const h = load([plc(0, 2)]);
    await tick();
    test('S7-300 slot 2 selects its own Familia row', () => {
      const card = h.d.querySelector('.plc');
      const sel = card.querySelector('select:not([data-k="type"])');
      is(sel.value, '0,2', 'selected preset');
    });
  }
  {
    const live = [{ name: 'S7 Sim', protocol: 1, enabled: true, s7Err: 0, s7Code: 0,
      pollCount: 7, errorCount: 0,
      regs: [{ label: 'Word 0', unit: '', val: 4660, ok: true },
             { label: 'Temp', unit: 'C', val: 12.5, ok: true }] }];
    const h = load([plc(0, 1)], live);
    await tick(); await tick();
    test('Live values renders the PLC registers and write controls', () => {
      is(h.errors.length, 0, 'script errors: ' + h.errors.join(' | '));
      const liveEl = h.d.getElementById('live');
      ok(liveEl.textContent.indexOf('Word 0') >= 0, 'register label: ' + liveEl.textContent);
      ok(liveEl.textContent.indexOf('4660.000') >= 0, 'register value: ' + liveEl.textContent);
      ok(liveEl.textContent.indexOf('12.500') >= 0, 'second register: ' + liveEl.textContent);
      ok(h.d.getElementById('wr_w_0'), 'write word input');
      ok(h.d.getElementById('wr_v_0'), 'write value input');
    });
  }
  console.log('\nResults: ' + passed + '/' + (passed + failed) + ' passed, ' + failed + ' failed');
  process.exit(failed ? 1 : 0);
})();
