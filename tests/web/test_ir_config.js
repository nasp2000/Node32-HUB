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
function text(s) { return Promise.resolve({ ok: true, status: 200, text: function () { return Promise.resolve(s); } }); }
const CLIMATE_MD = '# SmartIR Climate\n\n#### Toyotomi\n| Code | Supported Models | Controller |\n|---|---|---|\n| [1100](../codes/climate/1100.json) | AKIRA GAN/GAG-A128<br>VL | Broadlink |\n\n#### Daikin\n| [1000](../codes/climate/1000.json) | FTXS25 | Broadlink |\n';
const MEDIA_MD = '# TV\n\n#### Philips\n[2000](../codes/media_player/2000.json) | Smart TV 1000 | Broadlink |\n';
async function boot() {
  const calls = [];
  const vc = new VirtualConsole(); vc.on('jsdomError', function () {});
  const dom = new JSDOM(fs.readFileSync(HTML, 'utf8'), {
    runScripts: 'dangerously', url: 'http://localhost/ir-config', virtualConsole: vc,
    beforeParse: function (w) {
      w.fetch = function (url, init) {
        const u = String(url), body = (init && init.body) ? JSON.parse(init.body) : null;
        calls.push({ url: u, init: init || {}, body: body });
        if (u.indexOf('/api/ir/config') === 0) return json({ ok: true, learned: [{ name: 'power_on', button: 'Power on', count: 3 }] });
        if (u.indexOf('/api/ir/remotes') === 0 && (!init || init.method !== 'POST')) return json({ ok: true, remotes: [{ name: 'sala', brand: 'haier' }] });
        if (u.indexOf('https://raw.githubusercontent.com/smartHomeHub/SmartIR/master/docs/CLIMATE.md') === 0) return text(CLIMATE_MD);
        if (u.indexOf('https://raw.githubusercontent.com/smartHomeHub/SmartIR/master/docs/MEDIA_PLAYER.md') === 0) return text(MEDIA_MD);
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
  assert(asset.indexOf("id='irSmartFilter'") >= 0, 'SmartIR search filter present');
  assert(asset.indexOf("id='irSmartPreview'") >= 0, 'SmartIR names preview present');
  assert(asset.indexOf("value='media_player'") >= 0, 'media_player type present');
  assert(asset.indexOf('parseSmartDocs') >= 0 && asset.indexOf('docs/') >= 0, 'catalog reads names from GitHub docs');
  assert(asset.indexOf("class='actions'") >= 0, 'Home top');
  assert(asset.indexOf("id='irCfgSave'") < 0, 'no page-bottom Save outside tabs');
  assert(asset.indexOf("id='irLearnSave'") >= 0, 'Learning tab has Save');
  assert(asset.indexOf("id='irRemSave'") >= 0, 'Saved profiles tab has Save');
  const smartPane = asset.slice(asset.indexOf("id='cfg-smartir'"), asset.indexOf("id='cfg-remotes'"));
  assert(smartPane.indexOf("savebar") < 0 && smartPane.indexOf("irBtnSave") < 0, 'SmartIR tab has no Save (import saves directly)');
  assert(asset.indexOf("href='/ir'") < 0, 'IR Configuration is standalone (no IR Climate shortcut)');
  assert(asset.indexOf("id='irLearnBtn' type='text'") >= 0, 'learning button description is free text');
  const html = asset.split('<script')[0];
  const ctl = html.match(/<(?:input|select|button)\b[^>]*>/g) || [];
  assert(ctl.length > 5 && ctl.every(function (t) { return /title=/.test(t) && /data-i18n-title=/.test(t); }), 'all controls tooltips');
  const t = await boot();
  assert(t.doc.getElementById('irLearnBody').textContent.indexOf('Power on') >= 0, 'learned command description shown');
  assert(t.doc.getElementById('irRemBody').textContent.indexOf('sala') >= 0, 'saved profile shown');
  assert(t.doc.getElementById('irSmartBody').textContent.indexOf('daikin_sala') >= 0, 'smartir profile shown');
  t.doc.getElementById('irLearnStart').click(); await wait(10);
  t.doc.getElementById('irLearnStop').click(); await wait(10);
  t.doc.getElementById('irLearnName').value = 'tv_power';
  t.doc.getElementById('irLearnBtn').value = 'Volume up';
  t.doc.getElementById('irRemName').value = 'quarto';
  t.doc.getElementById('irRemMode').value = 'heat';
  t.doc.getElementById('irRemTemp').value = '21';
  t.doc.getElementById('irLearnSave').click(); await wait(30);
  t.doc.getElementById('irRemSave').click(); await wait(30);
  const ls = t.calls.find(function (c) { return c.url.indexOf('/api/ir/learn/save') === 0; });
  assert(!!ls && ls.body.name === 'tv_power' && ls.body.button === 'Volume up', 'learn save posted with what the button does');
  const rp = t.calls.find(function (c) { return c.url.indexOf('/api/ir/remotes') === 0 && c.init.method === 'POST'; });
  assert(!!rp && rp.body.name === 'quarto' && rp.body.state.mode === 'heat' && rp.body.state.temp_c === 21, 'remote save posted');
  assert(t.doc.getElementById('irLearnSave').textContent.indexOf('Save') >= 0, 'Learning Save button exists in tab');
  assert(t.doc.getElementById('irRemSave').textContent.indexOf('Save') >= 0, 'Saved profiles Save button exists in tab');
  t.doc.querySelector('#irLearnBody .ir-learn-send').click(); await wait(10);
  assert(t.calls.some(function (c) { return c.url.indexOf('/api/ir/learn/send') === 0 && c.body.name === 'power_on'; }), 'learn send posted');
  t.doc.querySelector('#irLearnBody .ir-learn-del').click(); await wait(10);
  assert(t.calls.some(function (c) { return c.url.indexOf('/api/ir/learn/delete') === 0 && c.body.name === 'power_on'; }), 'learn delete posted');
  assert(t.doc.getElementById('irSmartCode').options.length === 3, 'catalog codes loaded');
  assert(t.doc.getElementById('irSmartCode').options[1].textContent.indexOf('Daikin') >= 0 && t.doc.getElementById('irSmartCode').options[1].textContent.indexOf('FTXS25') >= 0, 'option shows brand and model before import');
  t.doc.getElementById('irSmartCode').value = '1100';
  t.doc.getElementById('irSmartCode').dispatchEvent(new t.w.Event('change'));
  assert(t.doc.getElementById('irSmartPreview').textContent.indexOf('Toyotomi') >= 0 && t.doc.getElementById('irSmartPreview').textContent.indexOf('AKIRA GAN/GAG-A128') >= 0, 'preview shows brand and models before import');
  t.doc.getElementById('irSmartFilter').value = 'ftxs';
  t.doc.getElementById('irSmartFilter').dispatchEvent(new t.w.Event('input'));
  assertEq(t.doc.getElementById('irSmartCode').options.length, 2, 'filter narrows codes by brand/model');
  assertEq(t.doc.getElementById('irSmartCode').value, '', 'filtered selection cleared');
  t.doc.getElementById('irSmartFilter').value = '';
  t.doc.getElementById('irSmartFilter').dispatchEvent(new t.w.Event('input'));
  assertEq(t.doc.getElementById('irSmartCode').options.length, 3, 'clear filter restores codes');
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
  // more types: media_player loads its docs and shows names
  t.doc.getElementById('irSmartType').value = 'media_player';
  t.doc.getElementById('irSmartType').dispatchEvent(new t.w.Event('change'));
  await wait(30);
  assert(t.doc.getElementById('irSmartCode').options.length === 2 && t.doc.getElementById('irSmartCode').options[1].textContent.indexOf('Philips') >= 0, 'media_player type loads names');
  t.w.close();
  // catalog failure is shown, and Import with nothing selected asks for a code (no generic Save error)
  {
    const vc2 = new VirtualConsole(); vc2.on('jsdomError', function () {});
    const dom2 = new JSDOM(fs.readFileSync(HTML, 'utf8'), {
      runScripts: 'dangerously', url: 'http://localhost/ir-config', virtualConsole: vc2,
      beforeParse: function (w) {
        w.fetch = function (u) {
          u = String(u);
          if (u.indexOf('raw.githubusercontent.com') > 0 || u.indexOf('api.github.com') > 0) return Promise.resolve({ ok: false, status: 503, text: function () { return Promise.resolve(''); }, json: function () { return Promise.resolve(null); } });
          if (u.indexOf('/api/ir/smartir/catalog') === 0) return json({ ok: false, msg: 'catalog unavailable' });
          if (u.indexOf('/api/ir/remotes') === 0) return json({ ok: true, remotes: [] });
          if (u.indexOf('/api/ir/smartir') === 0) return json({ ok: true, profiles: [] });
          return json({ ok: true });
        };
      }
    });
    await wait(40);
    assert(dom2.window.document.getElementById('irSmartMsg').textContent.indexOf('catalog unavailable') >= 0, 'catalog failure surfaced');
    dom2.window.document.getElementById('irSmartImport').click(); await wait(10);
    assert(dom2.window.document.getElementById('irSmartMsg').textContent.indexOf('Pick a SmartIR code') >= 0, 'import without selection explains requirement');
    dom2.window.close();
  }
  console.log('  ' + passed + ' passed, ' + failed + ' failed');
  process.exit(failed > 0 ? 1 : 0);
})().catch(function (e) { console.error(e); process.exit(1); });
