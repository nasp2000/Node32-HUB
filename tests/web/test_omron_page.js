// /omron page — tabs, per-PLC enable toggle and the page-level enable/disable button.
//
// The state badge on each card is the per-PLC control (one click flips that PLC and
// saves); the toolbar button flips every Omron PLC at once. Both go through
// POST /api/modbus/config, so the suite asserts the posted document, not the DOM only.
const fs = require('fs');
const path = require('path');
const { JSDOM, VirtualConsole } = require('jsdom');

const ASSET = path.join(__dirname, '..', '..', 'chatgpt', 'src', 'webpages', 'assets',
                        'page_omron_asset.h');
var passed = 0, failed = 0;
function test(name, fn) {
  try { fn(); passed++; console.log('  \u2713 ' + name); }
  catch (e) { failed++; console.log('  \u2717 ' + name + ': ' + e.message); }
}
function ok(v, m) { if (!v) throw new Error(m || 'assertion failed'); }
function is(a, b, m) { if (a !== b) throw new Error(m || ('expected ' + JSON.stringify(b) + ' got ' + JSON.stringify(a))); }

function markup() {
  const src = fs.readFileSync(ASSET, 'utf8');
  const i = src.indexOf('PAGE_OMRON_HTML[] PROGMEM = R"OMHTML(');
  ok(i > 0, 'PAGE_OMRON_HTML not found');
  const start = src.indexOf('R"OMHTML(', i) + 'R"OMHTML('.length;
  const end = src.indexOf(')OMHTML"', start);
  ok(end > start, 'omron blob not closed');
  return src.slice(start, end);
}

function plc(name, enabled) {
  return { slaveId: 7, name: name, enabled: enabled, isTcp: true, protocol: 2, tcpHost: '192.168.1.6',
           tcpPort: 9600, omronNode: 0, omronArea: 130, omronUdp: false, pollMs: 60000,
           retries: 1, timeoutMs: 3000,
           regs: [{ addr: 100, fc: 3, type: 0, label: 'DM100', unit: '', scale: 1, offset: 0, log: true }] };
}

function load(devices) {
  const cfg = { enabled: false, rtu_enabled: false, tcp_enabled: true, slave_id: 1,
                devices: devices.concat([{ slaveId: 1, name: 'Sim', enabled: true, isTcp: true,
                                           protocol: 0, tcpHost: '192.168.1.6', tcpPort: 502, regs: [] }]) };
  const posted = [];
  const vc = new VirtualConsole();
  const errors = [];
  vc.on('jsdomError', e => errors.push(String((e && e.message) || e)));
  const html = '<!DOCTYPE html><html><head><meta charset="utf-8"></head><body>' + markup() + '</body></html>';
  const dom = new JSDOM(html, {
    url: 'http://localhost/omron',
    runScripts: 'dangerously',
    pretendToBeVisual: true,
    virtualConsole: vc,
    beforeParse: w => {
      w.fetch = (u, o) => {
        const url = String(u);
        if (url.indexOf('/api/modbus/config') === 0) {
          if (o && o.method === 'POST') {
            const body = JSON.parse(o.body);
            posted.push(body);                       // the board accepts and then reloads
            cfg.devices = body.devices;
            return Promise.resolve({ ok: true, status: 200, json: () => Promise.resolve({ success: true }) });
          }
          return Promise.resolve({ ok: true, status: 200, json: () => Promise.resolve(JSON.parse(JSON.stringify(cfg))) });
        }
        if (url.indexOf('/api/modbus/live') === 0)
          return Promise.resolve({ ok: true, status: 200, json: () => Promise.resolve([]) });
        return Promise.resolve({ ok: true, status: 200, json: () => Promise.resolve({}) });
      };
    }
  });
  return { dom: dom, d: dom.window.document, posted: posted, errors: errors };
}

function tick() { return new Promise(r => setTimeout(r, 12)); }
function omronOf(doc) {
  return doc.devices.filter(x => (x.protocol | 0) === 2);
}

(async function run() {
  // 1. two Omron PLCs: one tab bar, two cards, one toggle button each.
  {
    const h = load([plc('Omron 1', true), plc('Omron 2', false)]);
    await tick();
    test('tabs: the two sections become a tab bar', () => {
      is(h.d.querySelectorAll('.omron-tab-bar .omron-tab-btn').length, 2, 'tab count');
      is(h.errors.length, 0, 'script errors: ' + h.errors.join(' | '));
    });
    const first = h.d.querySelector('[data-toggleplc="0"]');
    ok(first, 'toggle button for PLC 1');
    first.click();
    await tick();
    test('per-PLC toggle posts the flipped PLC only', () => {
      is(h.posted.length, 1, 'one save');
      const posted = omronOf(h.posted[0]);
      is(posted[0].enabled, false, 'PLC 1 off');
      is(posted[1].enabled, false, 'PLC 2 untouched');
      is(h.posted[0].devices.filter(x => (x.protocol | 0) === 0).length, 1, 'Modbus device kept');
    });
    test('toolbar turns every PLC on when one is off', () => {
      h.d.getElementById('omToggle').click();
    });
    await tick();
    test('toolbar posted all-on', () => {
      is(h.posted.length, 2, 'second save');
      const posted = omronOf(h.posted[1]);
      ok(posted.every(x => x.enabled === true), 'all enabled');
    });
  }

  // 2. no Omron PLC: the toolbar button explains instead of saving.
  {
    const h = load([]);
    await tick();
    h.d.getElementById('omToggle').click();
    await tick();
    test('no PLC: message, no save', () => {
      is(h.posted.length, 0, 'no POST');
      ok(h.d.getElementById('omMsg').textContent.length > 0, 'message shown');
    });
  }

  console.log('\nResults: ' + passed + '/' + (passed + failed) + ' passed, ' + failed + ' failed');
  process.exit(failed === 0 ? 0 : 1);
})();
