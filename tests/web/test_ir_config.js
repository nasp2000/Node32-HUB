// /ir-config — IR learning configuration: learned commands, saved IR profiles, tooltips.
const fs = require('fs');
const path = require('path');
const { JSDOM, VirtualConsole } = require('jsdom');
const HTML = path.join(__dirname, 'pages', 'ir_config.html');
const ASSET = path.join(__dirname, '..', '..', 'chatgpt', 'src', 'webpages', 'assets', 'page_ir_config_asset.h');
let passed = 0, failed = 0;
function assert(c, m) { if (c) passed++; else { failed++; console.log('  FAIL:', m); } }
function assertEq(a, e, m) { if (a === e) passed++; else { failed++; console.log('  FAIL:', m, 'exp:', JSON.stringify(e), 'got:', JSON.stringify(a)); } }
function wait(ms) { return new Promise(function (r) { setTimeout(r, ms); }); }
function json(o) { return Promise.resolve({ ok: true, status: 200, json: function () { return Promise.resolve(o); } }); }
async function boot() {
  const calls = [];
  const vc = new VirtualConsole(); vc.on('jsdomError', function () {});
  const dom = new JSDOM(fs.readFileSync(HTML, 'utf8'), {
    runScripts: 'dangerously', url: 'http://localhost/ir-config', virtualConsole: vc,
    beforeParse: function (w) {
      w.fetch = function (url, init) {
        const u = String(url), body = (init && init.body) ? JSON.parse(init.body) : null;
        calls.push({ url: u, init: init || {}, body: body });
        if (u.indexOf('/api/ir/config') === 0) return json({ ok: true, learned: [{ name: 'power_on', button: 'ON', count: 3 }] });
        if (u.indexOf('/api/ir/remotes') === 0 && (!init || init.method !== 'POST')) return json({ ok: true, remotes: [{ name: 'sala', brand: 'haier' }] });
        if (u.indexOf('/api/ir/smartir/catalog') === 0) return json({ ok: true, type: 'climate', codes: ['1100', '1000'], total: 2 });
        if (u.indexOf('/api/ir/smartir') === 0 && (!init || init.method !== 'POST')) return json({ ok: true, profiles: [{ name: 'daikin_sala', type: 'climate', manufacturer: 'Daikin', model: 'FTXS25' }] });
        if (u.indexOf('/api/ir/learn/stop') === 0) return json({ ok: true, count: 40 });
        return json({ ok: true });
      };
    }
  });
  await wait(40);
  return { dom, doc: dom.window.document, w: dom.window, calls };
}
(async function () {
  console.log('test_ir_config.js');
  const asset = fs.readFileSync(ASSET, 'utf8');
  assert(asset.indexOf('data-i18n=\'irConfigPageTitle\'') >= 0, 'config title key');
  assert(asset.indexOf("class='actions'") >= 0 && asset.indexOf("id='irCfgSave'") >= 0, 'Home top + Save bottom');
  const html = asset.split('<script')[0];
  const ctl = html.match(/<(?:input|select|button)\b[^>]*>/g) || [];
  assert(ctl.length > 5 && ctl.every(function (t) { return /title=/.test(t) && /data-i18n-title=/.test(t); }), 'all controls tooltips');
  const t = await boot();
  assert(t.doc.getElementById('irLearnBody').textContent.indexOf('power_on') >= 0, 'learned command shown');
  assert(t.doc.getElementById('irRemBody').textContent.indexOf('sala') >= 0, 'saved profile shown');
  assert(t.doc.getElementById('irSmartBody').textContent.indexOf('daikin_sala') >= 0, 'smartir profile shown');
  t.doc.getElementById('irLearnStart').click(); await wait(10);
  t.doc.getElementById('irLearnStop').click(); await wait(10);
  t.doc.getElementById('irLearnName').value = 'tv_power';
  t.doc.getElementById('irLearnBtn').value = 'OFF';
  t.doc.getElementById('irRemName').value = 'quarto';
  t.doc.getElementById('irRemMode').value = 'heat';
  t.doc.getElementById('irRemTemp').value = '21';
  t.doc.getElementById('irCfgSave').click(); await wait(30);
  const ls = t.calls.find(function (c) { return c.url.indexOf('/api/ir/learn/save') === 0; });
  assert(!!ls && ls.body.name === 'tv_power' && ls.body.button === 'OFF', 'learn save posted');
  const rp = t.calls.find(function (c) { return c.url.indexOf('/api/ir/remotes') === 0 && c.init.method === 'POST'; });
  assert(!!rp && rp.body.name === 'quarto' && rp.body.state.mode === 'heat' && rp.body.state.temp_c === 21, 'remote save posted');
  t.doc.querySelector('#irLearnBody .ir-learn-send').click(); await wait(10);
  assert(t.calls.some(function (c) { return c.url.indexOf('/api/ir/learn/send') === 0 && c.body.name === 'power_on'; }), 'learn send posted');
  t.doc.querySelector('#irLearnBody .ir-learn-del').click(); await wait(10);
  assert(t.calls.some(function (c) { return c.url.indexOf('/api/ir/learn/delete') === 0 && c.body.name === 'power_on'; }), 'learn delete posted');
  assert(t.doc.getElementById('irSmartCode').options.length === 3, 'catalog codes loaded');
  t.doc.getElementById('irSmartCode').value = '1100';
  t.doc.getElementById('irSmartName').value = 'daikin_sala';
  t.doc.getElementById('irSmartImport').click(); await wait(20);
  const sm = t.calls.find(function (c) { return c.url.indexOf('/api/ir/smartir/import') === 0 && c.body && c.body.url; });
  assert(!!sm && sm.body.name === 'daikin_sala' && sm.body.url.indexOf('/codes/climate/1100.json') >= 0, 'smartir catalog import posted');
  t.doc.querySelector('#irSmartBody .ir-smart-test').click(); await wait(10);
  assert(t.calls.some(function (c) { return c.url.indexOf('/api/ir/smartir/send') === 0 && c.body && c.body.mode === 'cool'; }), 'smartir test send posted');
  t.doc.querySelector(".ir-cfg .tab-btn[data-cfgtab='cfg-smartir']").click();
  assert(t.doc.getElementById('cfg-smartir').classList.contains('active'), 'tabs switch');
  t.doc.querySelector('#irSmartBody .ir-smart-del').click(); await wait(10);
  assert(t.calls.some(function (c) { return c.url.indexOf('/api/ir/smartir/delete') === 0 && c.body && c.body.name === 'daikin_sala'; }), 'smartir delete posted');
  t.doc.querySelector('#irRemBody .ir-rem-del').click(); await wait(10);
  assert(t.calls.some(function (c) { return c.url.indexOf('/api/ir/remotes') === 0 && c.body && c.body.action === 'delete' && c.body.name === 'sala'; }), 'remote delete posted');
  t.w.close();
  console.log('  ' + passed + ' passed, ' + failed + ' failed');
  process.exit(failed > 0 ? 1 : 0);
})().catch(function (e) { console.error(e); process.exit(1); });
