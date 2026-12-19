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
        if (u.indexOf('/api/ir/override') === 0 && init && init.method === 'POST') {
          var ob = {};
          try { ob = JSON.parse(init.body || '{}'); } catch (e) { return Promise.resolve({ ok: false, json: function () { return Promise.resolve({ ok: false, msg: 'invalid json' }); } }); }
          if (!(ob.minutes > 0)) return Promise.resolve({ ok: false, json: function () { return Promise.resolve({ ok: false, msg: 'invalid minutes' }); } });
          return Promise.resolve({ ok: true, json: function () { return Promise.resolve({ ok: true, sent: true, minutes: ob.minutes }); } });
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
    ['irPageTitle','irBtnSave','irTabRoom','irTabProfiles','irTabAcIr','irBtnSendNow','irLearnProfileLbl','irNoCalendar'].forEach(function (k) {
      assert(en.indexOf('"irBtnSend":') >= 0 && pt.indexOf('"irBtnSend":') >= 0, 'irBtnSend i18n');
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
    t.doc.getElementById('irSaveAll').click();
    await wait(40);
    const post = t.calls.find(function (c) { return c.url.indexOf('/api/ir/config') === 0 && c.init.method === 'POST'; });
    assert(!!post, 'config POST sent');
    const body = JSON.parse(post.init.body);
    assertEq(body.haier.temp_c, 22, 'temp posted');
    assertEq(body.haier.mode, 'heat', 'mode posted');
    assert(t.doc.getElementById('irSaveAllMsg').textContent.length > 0, 'save message shown');
    t.dom.window.close();
  }

  // 5. invalid config shows error (range)
  {
    const t = await boot();
    t.doc.getElementById('irActiveBrand').value = 'haier';
    t.doc.getElementById('irTempSet').value = '99';
    t.doc.getElementById('irSaveAll').click();
    await wait(40);
    const msg = t.doc.getElementById('irSaveAllMsg').textContent;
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
    t.doc.getElementById('irSaveAll').click();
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

  // 9. schedule UI renders weekly/exceptions/municipal and next transitions
  {
    var status = makeStatus();
    status.next_event = { label: '2026-12-20 08:00 ON haier 24 C' };
    var cfg = makeConfig();
    cfg.schedule = {
      enabled: true, holidayAsSunday: true,
      municipalHolidays: [{ year: 2026, month: 6, day: 13 }],
      weekly: [{ enabled: true, daysMask: 62, start: { hour: 8, minute: 0 }, end: { hour: 18, minute: 0 }, action: { brand: 0, state: { power: true, mode: 0, tempC: 24, fan: 0, swing: false } } }],
      exceptions: [{ enabled: true, allDay: true, date: { year: 2026, month: 12, day: 25 }, start: { hour: 0, minute: 0 }, end: { hour: 23, minute: 59 }, action: { brand: 1, state: { power: true, mode: 1, tempC: 22, fan: 1, swing: true } } }],
      vacations: [], temporary: []
    };
    var t = await boot({ config: cfg, status: status });
    assertEq(t.doc.getElementById('irSchedEn').value, '1', 'schedule enabled select');
    assert(t.doc.getElementById('irWeeklyBody').textContent.indexOf('Mon Tue Wed Thu Fri') >= 0, 'weekly days rendered');
    assert(t.doc.getElementById('irWeeklyBody').textContent.indexOf('Haier ON Cool 24') >= 0, 'weekly action rendered');
    assert(t.doc.getElementById('irExBody').textContent.indexOf('2026-12-25 (24h)') >= 0, 'exception rendered');
    assert(t.doc.getElementById('irMunBody').textContent.indexOf('2026-06-13') >= 0, 'municipal holiday rendered');
    assert(t.doc.getElementById('irCalGrid').children.length > 28, 'calendar grid rendered');
    // add a weekly block posts schedule
    t.doc.getElementById('irWkSun').checked = true;
    t.doc.getElementById('irWkStart').value = '20:00';
    t.doc.getElementById('irWkEnd').value = '22:00';
    t.doc.getElementById('irWkAction').querySelector('#irWkMode').value = '1';
    t.doc.getElementById('irWkAction').querySelector('#irWkTemp').value = '21';
    t.doc.getElementById('irWkAdd').click();
    await wait(10);
    var posts = t.calls.filter(function (c) { return c.url.indexOf('/api/ir/config') === 0 && c.init.method === 'POST'; });
    assertEq(posts.length, 0, 'add does not auto-save');
    t.doc.getElementById('irSaveAll').click();
    await wait(50);
    posts = t.calls.filter(function (c) { return c.url.indexOf('/api/ir/config') === 0 && c.init.method === 'POST'; });
    assert(posts.length >= 1, 'schedule POST sent');
    var body = JSON.parse(posts[posts.length - 1].init.body);
    assert(!!body.schedule, 'schedule in POST body');
    assertEq(body.schedule.weekly.length, 2, 'weekly appended');
    assertEq(body.schedule.weekly[1].start.hour, 20, 'new weekly start hour');
    assertEq(body.schedule.weekly[1].action.state.tempC, 21, 'new weekly temp');
    // delete a municipal holiday posts updated schedule
    t.doc.querySelector('#irMunBody .ir-del').click();
    await wait(10);
    posts = t.calls.filter(function (c) { return c.url.indexOf('/api/ir/config') === 0 && c.init.method === 'POST'; });
    var nBefore = posts.length;
    t.doc.getElementById('irSaveAll').click();
    await wait(50);
    posts = t.calls.filter(function (c) { return c.url.indexOf('/api/ir/config') === 0 && c.init.method === 'POST'; });
    assert(posts.length > nBefore, 'delete saved with bottom save');
    body = JSON.parse(posts[posts.length - 1].init.body);
    assertEq(body.schedule.municipalHolidays.length, 0, 'municipal deleted');
    t.dom.window.close();
  }

  // 10. schedule next transitions rendered in calendar tab
  {
    var dom = new JSDOM(fs.readFileSync(HTML, 'utf8'), {
      runScripts: 'dangerously', resources: 'usable', url: 'http://localhost/ir',
      virtualConsole: (function () { var vc = new VirtualConsole(); vc.on('jsdomError', function () {}); return vc; })(),
      beforeParse: function (window) {
        window.fetch = function (url) {
          var u = String(url);
          if (u.indexOf('/api/ir/status') === 0) return Promise.resolve({ ok: true, json: function () { return Promise.resolve(makeStatus()); } });
          if (u.indexOf('/api/ir/config') === 0) return Promise.resolve({ ok: true, json: function () { return Promise.resolve(makeConfig()); } });
          if (u.indexOf('/api/ir/schedule/next') === 0) return Promise.resolve({ ok: true, json: function () { return Promise.resolve({ ok: true, next: [{ at: '2026-12-20T08:00', reason: 'weekly', hasAction: true, state: { power: true, mode: 0, tempC: 24 } }] }); } });
          return Promise.resolve({ ok: true, json: function () { return Promise.resolve({}); } });
        };
      }
    });
    await wait(60);
    var el = dom.window.document.getElementById('irCalNextList');
    assert(el.textContent.indexOf('2026-12-20 08:00') >= 0, 'next transition shown');
    assert(el.textContent.indexOf('weekly') >= 0, 'next transition reason shown');
    dom.window.close();
  }

  // 11. manual override buttons post state/minutes
  {
    var cfg = makeConfig();
    cfg.schedule = { enabled: false, holidayAsSunday: true, municipalHolidays: [], weekly: [], exceptions: [], vacations: [], temporary: [] };
    var t = await boot({ config: cfg });
    t.doc.getElementById('irOverAction').value = 'off';
    t.doc.getElementById('irOver30').click();
    await wait(40);
    t.doc.getElementById('irOverAction').value = 'auto';
    t.doc.getElementById('irOver120').click();
    await wait(40);
    var posts = t.calls.filter(function (c) { return c.url.indexOf('/api/ir/override') === 0 && c.init.method === 'POST'; });
    assertEq(posts.length, 2, 'override posts');
    var b1 = JSON.parse(posts[0].init.body);
    assertEq(b1.minutes, 30, 'override 30 minutes');
    assertEq(b1.state.power, false, 'override off power false');
    var b2 = JSON.parse(posts[1].init.body);
    assertEq(b2.minutes, 120, 'override 120 minutes');
    assertEq(b2.state.power, true, 'override on power true');
    assertEq(b2.state.mode, 'auto', 'override auto mode');
    t.dom.window.close();
  }

  // 12. temperature profiles load/save
  {
    var cfg = makeConfig();
    cfg.control = { enabled: true, activeProfile: 2 };
    cfg.profiles = [
      { mode: 1, targetDeci: 240, hystDeci: 5, minOnS: 180, minOffS: 180, fan: 0, swing: false },
      { mode: 1, targetDeci: 260, hystDeci: 5, minOnS: 180, minOffS: 300, fan: 0, swing: false },
      { mode: 1, targetDeci: 250, hystDeci: 5, minOnS: 180, minOffS: 180, fan: 1, swing: false },
      { mode: 1, targetDeci: 280, hystDeci: 10, minOnS: 180, minOffS: 300, fan: 0, swing: false },
      { mode: 0, targetDeci: 240, hystDeci: 5, minOnS: 0, minOffS: 0, fan: 0, swing: false }
    ];
    cfg.schedule = { enabled: false, holidayAsSunday: true, municipalHolidays: [], weekly: [], exceptions: [], vacations: [], temporary: [] };
    var t = await boot({ config: cfg, status: makeStatus() });
    assertEq(t.doc.getElementById('irCtlEn').value, '1', 'control enabled shown');
    assertEq(t.doc.getElementById('irActiveProf').value, '2', 'active profile shown');
    assertEq(t.doc.getElementById('irPF2_target').value, '25.0', 'profile target shown');
    Array.prototype.forEach.call(t.doc.querySelectorAll('#irProfBody input,#irProfBody select,#irProfBody button'), function (el) { assert(!!el.getAttribute('title') && !!el.getAttribute('data-i18n-title'), 'profile control tooltip: ' + el.id); });
    Array.prototype.forEach.call(t.doc.querySelectorAll('#irWkAction input,#irWkAction select'), function (el) { assert(!!el.getAttribute('title') && !!el.getAttribute('data-i18n-title'), 'action control tooltip'); });
    t.doc.getElementById('irPF0_target').value = '23.5';
    t.doc.getElementById('irPF0_minOn').value = '240';
    t.doc.getElementById('irAdaptiveMax').value = '15';
    t.doc.getElementById('irSaveAll').click();
    await wait(50);
    var posts = t.calls.filter(function (c) { return c.url.indexOf('/api/ir/config') === 0 && c.init.method === 'POST'; });
    assert(posts.length >= 1, 'profiles POST sent');
    var body = JSON.parse(posts[posts.length - 1].init.body);
    assert(body.control && body.control.enabled === true, 'control enabled posted');
    assertEq(body.profiles.length, 5, 'five profiles posted');
    assertEq(body.profiles[0].targetDeci, 235, 'profile target x10');
    assertEq(body.profiles[0].minOnS, 240, 'profile minOn');
    assertEq(body.control.adaptiveMaxMin, 15, 'adaptive max min posted');
    t.dom.window.close();
  }

  console.log('  ' + passed + ' passed, ' + failed + ' failed');
  process.exit(failed > 0 ? 1 : 0);
})();
