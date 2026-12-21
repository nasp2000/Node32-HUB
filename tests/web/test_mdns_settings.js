// Settings mDNS checkbox (T64): the unchecked box sends only the hidden marker
// (`mdns_enabled_present`), never `mdns_enabled=...`; the page must re-read the
// saved state from /api/config?section=system and reflect off and back on.
const fs = require('fs');
const path = require('path');
const { JSDOM } = require('jsdom');

const ROOT = path.join(__dirname, '..', '..');
const ASSET = fs.readFileSync(path.join(ROOT, 'chatgpt', 'src', 'webpages', 'assets', 'page_printer_asset.cpp'), 'utf8');
const m = ASSET.match(/PAGE_PRINTER_SCRIPT\[\] PROGMEM = R"PJS\(([\s\S]*?)\)PJS"/);
if (!m) throw new Error('PAGE_PRINTER_SCRIPT block not found');
const SCRIPT = m[1];

var passed = 0, failed = 0;
async function test(name, fn) {
  try { await fn(); passed++; console.log('  \u2713 ' + name); }
  catch (e) { failed++; console.log('  \u2717 ' + name + ': ' + e.message); }
}
function ok(v, msg) { if (!v) throw new Error(msg || 'assertion failed'); }
function is(a, b, msg) { if (a !== b) throw new Error((msg || '') + ' expected ' + JSON.stringify(b) + ' got ' + JSON.stringify(a)); }
const sleep = ms => new Promise(r => setTimeout(r, ms));

function html() {
  return `<!DOCTYPE html><html><body><form id='printer-form' action='/api/config' method='POST'>
<input name='system_name' id='system_name' value='Node32-HUB'>
<input type='hidden' name='mdns_enabled_present' value='1'>
<input type='checkbox' name='mdns_enabled' id='mdns_enabled'>
<select id='system_language'><option value='pt'>pt</option></select>
<button type='submit'>Save</button></form>
<div id='mdnsAddr'></div>${SCRIPT}`;
}

async function boot(initialEnabled) {
  const state = { enabled: initialEnabled, posts: [], gets: 0 };
  const dom = new JSDOM(html(), {
    url: 'http://localhost/printer',
    runScripts: 'dangerously',
    beforeParse(w) {
      w.disableBtn = function(){}; w.enableBtn = function(){};
      w.showLoading = function(){}; w.hideLoading = function(){};
      w.customAlert = function(){}; w.showSavedCard = function(){};
      w._t = function(k, fb){ return fb || k; };
      w.applyI18n = function(){};
      w.fetch = function(url, opts) {
        if (String(url).indexOf('/api/config?section=system') >= 0) {
          state.gets++;
          return Promise.resolve({ json: () => Promise.resolve({ system_name: 'Node32-HUB', mdns_enabled: state.enabled, system_language: 'pt' }) });
        }
        if (String(url).indexOf('/api/config') >= 0 && opts && opts.method === 'POST') {
          const body = new URLSearchParams(opts.body);
          state.posts.push(body);
          const has = body.has('mdns_enabled');
          const v = String(body.get('mdns_enabled') || '').toLowerCase();
          state.enabled = has && (v === '1' || v === 'true' || v === 'on');
          return Promise.resolve({ json: () => Promise.resolve({ success: true, message: 'saved' }) });
        }
        return Promise.reject(new Error('unexpected fetch ' + url));
      };
    }
  });
  await sleep(30);
  return { dom, w: dom.window, state };
}

function submit(w) {
  const form = w.document.getElementById('printer-form');
  form.dispatchEvent(new w.Event('submit', { bubbles: true, cancelable: true }));
}

(async function run() {
  console.log('\n=== Settings mDNS Tests ===');

  await test('unchecked save sends marker only and reloads off', async () => {
    const { w, state } = await boot(true);
    ok(w.document.getElementById('mdns_enabled').checked === true, 'initially checked');
    w.document.getElementById('mdns_enabled').checked = false;
    submit(w);
    await sleep(40);
    is(state.posts.length, 1, 'one POST');
    ok(state.posts[0].has('mdns_enabled_present'), 'marker sent');
    ok(!state.posts[0].has('mdns_enabled'), 'unchecked box omits mdns_enabled');
    is(state.enabled, false, 'server state off');
    is(w.document.getElementById('mdns_enabled').checked, false, 'checkbox stays unchecked after reload');
    w.close();
  });

  await test('refresh with server false unchecks the box', async () => {
    const { w, state } = await boot(false);
    ok(state.gets >= 1, 'GET issued on load');
    is(w.document.getElementById('mdns_enabled').checked, false, 'checkbox reflects server false');
    w.close();
  });

  await test('checked save sends on and reloads checked', async () => {
    const { w, state } = await boot(false);
    w.document.getElementById('mdns_enabled').checked = true;
    submit(w);
    await sleep(40);
    is(state.posts.length, 1, 'one POST');
    is(state.posts[0].get('mdns_enabled'), 'on', 'checked box sends on');
    is(state.enabled, true, 'server state on');
    is(w.document.getElementById('mdns_enabled').checked, true, 'checkbox checked after reload');
    w.close();
  });

  console.log('passed:', passed, 'failed:', failed);
  if (failed) process.exitCode = 1;
})();
