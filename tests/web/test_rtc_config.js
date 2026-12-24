// /printer#language RTC block: hidden/disabled on native-RTC packs (rtc_configurable false),
// visible and saved on P4 packs; model options DS3231/DS1307/PCF8563; no pin numbers shown.
const fs = require('fs');
const path = require('path');
const { JSDOM } = require('jsdom');

const ROOT = path.join(__dirname, '..', '..');
const ASSET = fs.readFileSync(path.join(ROOT, 'chatgpt', 'src', 'webpages', 'assets', 'page_printer_asset.cpp'), 'utf8');
const sm = ASSET.match(/PAGE_PRINTER_SCRIPT\[\] PROGMEM = R"PJS\(([\s\S]*?)\)PJS"/);
const bm = ASSET.match(/PAGE_PRINTER_BODY_REST\[\] PROGMEM = R"BODYREST\(([\s\S]*?)\)BODYREST"/);
if (!sm || !bm) throw new Error('printer asset blocks not found');
const SCRIPT = sm[1], BODY = bm[1];
const rtcStart = BODY.indexOf("<div id='rtc-config-block'");
const rtcEnd = BODY.indexOf("<div id='sett-save-row'");
if (rtcStart < 0 || rtcEnd < 0) throw new Error('RTC block not found in asset');
const RTC_HTML = BODY.slice(rtcStart, rtcEnd);

var passed = 0, failed = 0;
async function test(name, fn) {
  try { await fn(); passed++; console.log('  \u2713 ' + name); }
  catch (e) { failed++; console.log('  \u2717 ' + name + ': ' + e.message); }
}
function ok(v, m) { if (!v) throw new Error(m || 'assertion failed'); }
function is(a, b, m) { if (a !== b) throw new Error((m || '') + ' expected ' + JSON.stringify(b) + ' got ' + JSON.stringify(a)); }
const sleep = ms => new Promise(r => setTimeout(r, ms));

function boot(cfg) {
  const state = { cfg: cfg, posts: [] };
  const html = `<!DOCTYPE html><html><body><form id='printer-form' action='/api/config' method='POST'>
<input name='system_name' id='system_name' value='Node32-HUB'>
<select id='system_language'><option value='pt'>pt</option><option value='en'>en</option></select>
<select id='timezone_select'><option value='UTC'>UTC</option></select>
${RTC_HTML}</form><div id='mdnsAddr'></div>${SCRIPT}</body></html>`;
  const dom = new JSDOM(html, { url: 'http://localhost/printer', runScripts: 'dangerously',
    beforeParse(w) {
      w.disableBtn = function(){}; w.enableBtn = function(){};
      w.showLoading = function(){}; w.hideLoading = function(){};
      w.customAlert = function(){}; w.showSavedCard = function(){};
      w._t = function(k, fb){ return fb || k; };
      w.applyI18n = function(){};
      w.fetch = function(url, opts) {
        if (String(url).indexOf('/api/config?section=system') >= 0) {
          return Promise.resolve({ json: () => Promise.resolve({
            system_name: 'Node32-HUB', system_language: 'pt',
            rtc_configurable: !!state.cfg.configurable,
            rtc_enabled: !!state.cfg.enabled,
            rtc_model: state.cfg.model || 1
          }) });
        }
        if (String(url).indexOf('/api/config') >= 0 && opts && opts.method === 'POST') {
          const body = new URLSearchParams(opts.body);
          state.posts.push(body);
          if (body.has('rtc_model')) state.cfg.model = Number(body.get('rtc_model'));
          state.cfg.enabled = body.has('rtc_enabled');
          return Promise.resolve({ json: () => Promise.resolve({ success: true, message: 'saved' }) });
        }
        return Promise.reject(new Error('unexpected fetch ' + url));
      };
    } });
  return new Promise(resolve => setTimeout(() => resolve({ w: dom.window, doc: dom.window.document, state }), 40));
}
function submit(w) {
  w.document.getElementById('printer-form').dispatchEvent(new w.Event('submit', { bubbles: true, cancelable: true }));
}

(async function run() {
  console.log('\n=== Printer RTC Config Tests ===');

  await test('asset exposes model options and no pin numbers', async () => {
    const sel = RTC_HTML.match(/<select[^>]*id='rtc_model'[^>]*>([\s\S]*?)<\/select>/);
    ok(sel, 'model select present');
    ok(sel[1].indexOf("value='1'") >= 0 && sel[1].indexOf("value='2'") >= 0 && sel[1].indexOf("value='3'") >= 0, 'three common models');
    ok(RTC_HTML.indexOf('GPIO') < 0 && RTC_HTML.indexOf('PINOUT.html') >= 0, 'pins only documented in PINOUT.html');
    ok(RTC_HTML.indexOf('rtc_enabled_present') >= 0, 'hidden marker');
  });

  await test('native RTC packs hide and disable the block (never post RTC fields)', async () => {
    const { w, doc, state } = await boot({ configurable: false, enabled: true, model: 1 });
    is(doc.getElementById('rtc-config-block').style.display, 'none', 'native pack hidden');
    ok(doc.getElementById('rtc_enabled').disabled === true, 'checkbox disabled');
    ok(doc.getElementById('rtc_model').disabled === true, 'select disabled');
    submit(w);
    await sleep(40);
    is(state.posts.length, 1, 'one save POST');
    ok(!state.posts[0].has('rtc_enabled_present'), 'no RTC marker posted on native pack');
    w.close();
  });

  await test('configurable pack shows block, loads model and saves enabled/model', async () => {
    const { w, doc, state } = await boot({ configurable: true, enabled: false, model: 2 });
    is(doc.getElementById('rtc-config-block').style.display, 'block', 'block visible');
    is(doc.getElementById('rtc_enabled').checked, false, 'starts disabled');
    is(doc.getElementById('rtc_model').value, '2', 'loads DS1307 model');
    doc.getElementById('rtc_enabled').checked = true;
    doc.getElementById('rtc_model').value = '3';
    submit(w);
    await sleep(40);
    is(state.posts.length, 1, 'one save POST');
    is(state.posts[0].get('rtc_enabled_present'), '1', 'marker present');
    is(state.posts[0].get('rtc_enabled'), 'on', 'enabled posted');
    is(state.posts[0].get('rtc_model'), '3', 'PCF8563 model posted');
    w.close();
  });

  await test('unchecked configurable pack sends marker only and disables RTC', async () => {
    const { w, doc, state } = await boot({ configurable: true, enabled: true, model: 1 });
    is(doc.getElementById('rtc_enabled').checked, true, 'starts enabled');
    doc.getElementById('rtc_enabled').checked = false;
    submit(w);
    await sleep(40);
    ok(state.posts[0].has('rtc_enabled_present'), 'marker present');
    ok(!state.posts[0].has('rtc_enabled'), 'unchecked omits rtc_enabled');
    w.close();
  });

  console.log('passed:', passed, 'failed:', failed);
  if (failed) process.exitCode = 1;
})();
