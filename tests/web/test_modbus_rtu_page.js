// /modbus-rtu page — the device editor (Add device / Save / rows).
//
// T48-13: the RTU script had a quote mismatch (`data-i18n='…'` inside a
// single-quoted JS string) that killed the whole <script>: every function was
// undefined, so Add device and Save had no handler and the device list never
// rendered. The init was also defined and never called. This suite runs the
// SHIPPED markup so a parse error or a missing init fails here.
const fs = require('fs');
const path = require('path');
const { JSDOM, VirtualConsole } = require('jsdom');

const ASSET = path.join(__dirname, '..', '..', 'chatgpt', 'src', 'webpages', 'assets',
                        'page_modbus_asset.cpp');
var passed = 0, failed = 0;
function test(name, fn) {
  try { fn(); passed++; console.log('  \u2713 ' + name); }
  catch (e) { failed++; console.log('  \u2717 ' + name + ': ' + e.message); }
}
function ok(v, m) { if (!v) throw new Error(m || 'assertion failed'); }
function is(a, b, m) { if (a !== b) throw new Error(m || ('expected ' + JSON.stringify(b) + ' got ' + JSON.stringify(a))); }

function rtuMarkup() {
  const src = fs.readFileSync(ASSET, 'utf8');
  const i = src.indexOf('const char PAGE_MODBUS_RTU[] PROGMEM = R"HTML(');
  ok(i > 0, 'PAGE_MODBUS_RTU not found');
  const start = src.indexOf('R"HTML(', i) + 'R"HTML('.length;
  const end = src.indexOf(')HTML"', start);
  ok(end > start, 'RTU blob not closed');
  return src.slice(start, end);
}

function load() {
  const body = rtuMarkup();
  const html = `<!DOCTYPE html><html><head><meta charset="utf-8"></head><body>${body}</body></html>`;
  const vc = new VirtualConsole();
  const errors = [];
  vc.on('jsdomError', function (e) { errors.push(String((e && e.message) || e)); });
  const dom = new JSDOM(html, {
    url: 'http://localhost/modbus-rtu',
    runScripts: 'dangerously',
    pretendToBeVisual: true,
    virtualConsole: vc,
    beforeParse: function (w) {
      w.fetch = function () {
        return Promise.resolve({ ok: true, status: 200, json: function () {
          return Promise.resolve({ devices: [
            { slaveId: 1, name: 'RTU 1', enabled: true, isTcp: false, pollMs: 5000, retries: 3, timeoutMs: 500, regs: [] },
            { slaveId: 2, name: 'RTU 2', enabled: true, isTcp: false, pollMs: 5000, retries: 3, timeoutMs: 500, regs: [] }
          ], baud: 9600, parity: 'N', stopBits: 1, slaveId: 1 });
        } });
      };
      w.customAlert = function () {};
      w.customConfirm = function (m, cb) { if (cb) cb(true); };
      w.showLoading = function () {};
      w.hideLoading = function () {};
      w.disableBtn = function () {};
      w.enableBtn = function () {};
    },
  });
  return { dom: dom, doc: dom.window.document, win: dom.window, errors: errors };
}

function wait(ms) { return new Promise(function (r) { setTimeout(r, ms); }); }

(async function run() {
  console.log('\n=== /modbus-rtu device editor (T48-13) ===\n');

  // 1. the shipped script must parse and expose its functions
  var env = load();
  await wait(300);
  test('the RTU script parses (no SyntaxError) and defines its functions', function () {
    is(env.errors.length, 0, 'jsdom errors: ' + env.errors.join(' | ').slice(0, 200));
    is(typeof env.win.initModbusRtuPage, 'function', 'initModbusRtuPage missing (script died?)');
    is(typeof env.win.mbAddDev, 'function', 'mbAddDev missing');
    is(typeof env.win.mbSave, 'function', 'mbSave missing');
  });

  // 2. the page calls its init: the buttons carry listeners
  await wait(200);
  test('the config is loaded into the device list', function () {
    var list = env.doc.getElementById('mb_devices');
    ok(list && list.textContent.indexOf('Nenhum dispositivo') < 0, 'device list not rendered');
    is(env.doc.getElementById('mb_dev_count').textContent, '(2/4)', 'device counter');
  });

  test('Add device appends a row and updates the counter', function () {
    env.doc.getElementById('mb_add_dev').click();
    is(env.doc.getElementById('mb_dev_count').textContent, '(3/4)', 'counter after add');
    ok(env.doc.querySelectorAll('#mb_devices button[onclick^="mbRemDev"]').length === 3, 'three rows');
  });

  test('the row remove button drops it again', function () {
    var rem = env.doc.querySelector('#mb_devices button[onclick^="mbRemDev"]');
    ok(rem, 'remove button');
    rem.click();
    is(env.doc.getElementById('mb_dev_count').textContent, '(2/4)', 'counter after remove');
  });

  test('Save posts the configuration', async function () {
    var posts = [];
    env.win.fetch = function (url, opts) {
      posts.push({ url: String(url), method: (opts && opts.method) || 'GET', body: (opts && opts.body) || '' });
      return Promise.resolve({ ok: true, status: 200, json: function () { return Promise.resolve({ success: true }); } });
    };
    env.doc.getElementById('mb_save').click();
    await wait(150);
    ok(posts.some(function (p) { return p.method === 'POST' && p.url.indexOf('/api/modbus/config') >= 0; }),
       'no POST to /api/modbus/config: ' + JSON.stringify(posts).slice(0, 160));
  });

  env.dom.window.close();
  console.log('\nResults: ' + passed + '/' + (passed + failed) + ' passed, ' + failed + ' failed\n');
  process.exit(failed > 0 ? 1 : 0);
})().catch(function (e) { console.error('Fatal:', e); process.exit(1); });
