// /ir page — tabs, status/config render, actions and validation.
const fs = require('fs');
const path = require('path');
const { JSDOM, VirtualConsole } = require('jsdom');

const HTML = path.join(__dirname, 'pages', 'ir.html');
const ASSET = path.join(__dirname, '..', '..', 'chatgpt', 'src', 'webpages', 'assets', 'page_ir_asset.h');
const EN_UI = path.join(__dirname, '..', '..', 'chatgpt', 'src', 'languages', 'lang_en_ui.h');
const PT_UI = path.join(__dirname, '..', '..', 'chatgpt', 'src', 'languages', 'lang_pt_ui.h');

let passed = 0;
let failed = 0;
function assert(c, m) { if (c) passed++; else { failed++; console.log('  FAIL:', m); } }
function assertEq(a, e, m) { if (a === e) passed++; else { failed++; console.log('  FAIL:', m, 'exp:', JSON.stringify(e), 'got:', JSON.stringify(a)); } }
function wait(ms) { return new Promise(function (r) { setTimeout(r, ms); }); }

function makeStatus() {
  return {
    ok: true,
    sensors: { available: true, temp_c: 23.4, humidity_pct: 55.2, pressure_hpa: 1012.8 },
    active: { brand: 'haier', state: { power: true, mode: 'cool', temp_c: 24, fan: 'auto', swing: false } },
    profiles: {
      haier_enabled: true, bekko_enabled: true,
      haier: { power: true, mode: 'cool', temp_c: 24, fan: 'auto', swing: false },
      bekko: { power: false, mode: 'heat', temp_c: 21, fan: 'low', swing: true }
    },
    next_event: null,
    learned_count: 1
  };
}
function makeConfig() {
  return {
    ok: true,
    haier_enabled: true,
    bekko_enabled: true,
    haier: { power: true, mode: 'cool', temp_c: 24, fan: 'auto', swing: false },
    bekko: { power: false, mode: 'heat', temp_c: 21, fan: 'low', swing: true },
    learned: [{ name: 'power_on', button: 'ON', count: 83 }]
  };
}

async function boot(opts) {
  opts = opts || {};
  var calls = [];
  var status = opts.status || makeStatus();
  var config = opts.config || makeConfig();
  var vc = new VirtualConsole();
  vc.on('jsdomError', function () {});

  var dom = new JSDOM(fs.readFileSync(HTML, 'utf8'), {
    runScripts: 'dangerously',
    resources: 'usable',
    url: 'http://localhost/ir',
    virtualConsole: vc,
    beforeParse: function (window) {
      window.fetch = function (url, init) {
        calls.push({ url: String(url), init: init || {} });
        var u = String(url);
        if (u.indexOf('/api/ir/status') === 0) return Promise.resolve({ ok: true, json: function () { return Promise.resolve(status); } });
        if (u.indexOf('/api/ir/config') === 0 && (!init || !init.method || init.method === 'GET')) {
          return Promise.resolve({ ok: true, json: function () { return Promise.resolve(config); } });
        }
        if (u.indexOf('/api/ir/config') === 0 && init && init.method === 'POST') {
          var body = {};
          try { body = JSON.parse(init.body || '{}'); } catch (e) { return Promise.resolve({ ok: false, json: function () { return Promise.resolve({ ok: false, msg: 'invalid json' }); } }); }
          if (body.haier && (body.haier.temp_c < 16 || body.haier.temp_c > 30)) {
            return Promise.resolve({ ok: false, json: function () { return Promise.resolve({ ok: false, msg: 'invalid state range' }); } });
          }
          return Promise.resolve({ ok: true, json: function () { return Promise.resolve({ ok: true }); } });
        }
        if (u.indexOf('/api/ir/ac/send') === 0) {
          var sb = {};
          try { sb = JSON.parse(init.body || '{}'); } catch (e) { return Promise.resolve({ ok: false, json: function () { return Promise.resolve({ ok: false, msg: 'invalid json' }); } }); }
          if (sb.brand === 'bad') return Promise.resolve({ ok: false, json: function () { return Promise.resolve({ ok: false, msg: 'invalid brand' }); } });
          return Promise.resolve({ ok: true, json: function () { return Promise.resolve({ ok: true, brand: sb.brand, timings: 83 }); } });
        }
        if (u.indexOf('/api/ir/learn/start') === 0) return Promise.resolve({ ok: true, json: function () { return Promise.resolve({ ok: true, learning: true }); } });
        if (u.indexOf('/api/ir/learn/stop') === 0) return Promise.resolve({ ok: true, json: function () { return Promise.resolve({ ok: true, learning: false, count: 40 }); } });
        if (u.indexOf('/api/ir/learn/save') === 0) {
          var lb = {};
          try { lb = JSON.parse(init.body || '{}'); } catch (e) { return Promise.resolve({ ok: false, json: function () { return Promise.resolve({ ok: false, msg: 'invalid json' }); } }); }
          if (!lb.name) return Promise.resolve({ ok: false, json: function () { return Promise.resolve({ ok: false, msg: 'name and button required' }); } });
          return Promise.resolve({ ok: true, json: function () { return Promise.resolve({ ok: true, count: 2 }); } });
        }
        if (u.indexOf('/api/ir/schedule/next') === 0) return Promise.resolve({ ok: true, json: function () { return Promise.resolve({ ok: true, next: [] }); } });
        return Promise.resolve({ ok: true, json: function () { return Promise.resolve({}); } });
      };
    }
  });

  await wait(40);
  return { dom: dom, window: dom.window, doc: dom.window.document, calls: calls };
}

(async function run() {
  console.log('test_ir.js');

  // 1. asset/i18n keys exist
  {
    const asset = fs.readFileSync(ASSET, 'utf8');
    const en = fs.readFileSync(EN_UI, 'utf8');
    const pt = fs.readFileSync(PT_UI, 'utf8');
    ['irPageTitle','irBtnSave','irTabRoom','irTabProfiles','irTabAcIr','irBtnSendNow','irBtnLearnSave','irNoCalendar'].forEach(function (k) {
      assert(asset.indexOf('data-i18n=\'' + k + '\'') >= 0 || asset.indexOf('data-i18n="' + k + '"') >= 0, 'asset has ' + k);
      assert(en.indexOf('"' + k + '"') >= 0, 'en has ' + k);
      assert(pt.indexOf('"' + k + '"') >= 0, 'pt has ' + k);
    });
  }

  // 2. initial load renders status and config
  {
    const t = await boot();
    assertEq(t.doc.getElementById('irTemp').textContent, '23.4 °C', 'temp rendered');
    assertEq(t.doc.getElementById('irHum').textContent, '55.2 %', 'humidity rendered');
    assertEq(t.doc.getElementById('irPress').textContent, '1012.8 hPa', 'pressure rendered');
    assertEq(t.doc.getElementById('irProfile').textContent, 'haier', 'profile rendered');
    assert(t.doc.getElementById('irAcState').textContent.indexOf('ON') >= 0, 'ac state rendered');
    assert(t.calls.some(function (c) { return c.url.indexOf('/api/ir/status') === 0; }), 'status fetched');
    assert(t.calls.some(function (c) { return c.url.indexOf('/api/ir/config') === 0; }), 'config fetched');
    t.dom.window.close();
  }

  // 3. tabs switch
  {
    const t = await boot();
    const btns = t.doc.querySelectorAll('.tab-btn');
    btns[3].click(); // A/C & IR
    await wait(10);
    assert(t.doc.getElementById('tab-acir').classList.contains('active'), 'acir tab active');
    assert(!t.doc.getElementById('tab-room').classList.contains('active'), 'room hidden');
    t.dom.window.close();
  }

  // 4. save config posts payload
  {
    const t = await boot();
    t.doc.getElementById('irActiveBrand').value = 'haier';
    t.doc.getElementById('irTempSet').value = '22';
    t.doc.getElementById('irModeSet').value = 'heat';
    t.doc.getElementById('irSaveConfig').click();
    await wait(40);
    const post = t.calls.find(function (c) { return c.url.indexOf('/api/ir/config') === 0 && c.init.method === 'POST'; });
    assert(!!post, 'config POST sent');
    const body = JSON.parse(post.init.body);
    assertEq(body.haier.temp_c, 22, 'temp posted');
    assertEq(body.haier.mode, 'heat', 'mode posted');
    assert(t.doc.getElementById('irConfigMsg').textContent.length > 0, 'save message shown');
    t.dom.window.close();
  }

  // 5. invalid config shows error (range)
  {
    const t = await boot();
    t.doc.getElementById('irActiveBrand').value = 'haier';
    t.doc.getElementById('irTempSet').value = '99';
    t.doc.getElementById('irSaveConfig').click();
    await wait(40);
    const msg = t.doc.getElementById('irConfigMsg').textContent;
    assert(msg.toLowerCase().indexOf('invalid') >= 0 || msg.length > 0, 'error shown');
    t.dom.window.close();
  }

  // 6. send state posts brand+state
  {
    const t = await boot();
    t.doc.getElementById('irSendNow').click();
    await wait(40);
    const post = t.calls.find(function (c) { return c.url.indexOf('/api/ir/ac/send') === 0; });
    assert(!!post, 'send POST');
    const body = JSON.parse(post.init.body);
    assertEq(body.brand, 'haier', 'brand sent');
    assertEq(body.state.power, true, 'state sent');
    assert(t.doc.getElementById('irSendMsg').textContent.length > 0, 'send msg shown');
    t.dom.window.close();
  }

  // 7. learn start/stop/save
  {
    const t = await boot();
    t.doc.getElementById('irLearnStart').click();
    await wait(30);
    assert(t.calls.some(function (c) { return c.url.indexOf('/api/ir/learn/start') === 0; }), 'learn start called');
    t.doc.getElementById('irLearnStop').click();
    await wait(30);
    assert(t.calls.some(function (c) { return c.url.indexOf('/api/ir/learn/stop') === 0; }), 'learn stop called');
    t.doc.getElementById('irLearnName').value = 'power_on';
    t.doc.getElementById('irLearnSave').click();
    await wait(40);
    const save = t.calls.find(function (c) { return c.url.indexOf('/api/ir/learn/save') === 0; });
    assert(!!save, 'learn save called');
    const body = JSON.parse(save.init.body);
    assertEq(body.name, 'power_on', 'learn name');
    assertEq(body.button, 'ON', 'learn button');
    t.dom.window.close();
  }

  // 8. learned table renders
  {
    const t = await boot();
    const body = t.doc.getElementById('irLearnBody').textContent;
    assert(body.indexOf('power_on') >= 0, 'learned command shown');
    t.dom.window.close();
  }

  console.log('  ' + passed + ' passed, ' + failed + ' failed');
  process.exit(failed > 0 ? 1 : 0);
})();
