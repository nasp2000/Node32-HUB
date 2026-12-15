// /modbus-tcp page — USB pen support toggle (supported pack shows it and posts
// usb_pen_enabled; packs without the feature hide the row and send no key).
const fs = require('fs');
const path = require('path');
const { JSDOM, VirtualConsole } = require('jsdom');

const ASSET = path.join(__dirname, '..', '..', 'chatgpt', 'src', 'webpages', 'assets',
                        'page_modbus_asset.cpp');
var passed = 0, failed = 0;
async function test(name, fn) {
  try { await fn(); passed++; console.log('  \u2713 ' + name); }
  catch (e) { failed++; console.log('  \u2717 ' + name + ': ' + e.message); }
}
function ok(v, m) { if (!v) throw new Error(m || 'assertion failed'); }
function is(a, b, m) { if (a !== b) throw new Error(m || ('expected ' + JSON.stringify(b) + ' got ' + JSON.stringify(a))); }

function tcpMarkup() {
  const src = fs.readFileSync(ASSET, 'utf8');
  const i = src.indexOf('const char PAGE_MODBUS_TCP[] PROGMEM = R"HTML(');
  ok(i > 0, 'PAGE_MODBUS_TCP not found');
  const start = src.indexOf('R"HTML(', i) + 'R"HTML('.length;
  const end = src.indexOf(')HTML"', start);
  ok(end > start, 'TCP blob not closed');
  return src.slice(start, end);
}

function load(cfg) {
  const body = tcpMarkup();
  const html = `<!DOCTYPE html><html><head><meta charset="utf-8"></head><body>${body}</body></html>`;
  const vc = new VirtualConsole();
  const errors = [];
  vc.on('jsdomError', function (e) { errors.push(String((e && e.message) || e)); });
  const posts = [];
  const dom = new JSDOM(html, {
    url: 'http://localhost/modbus-tcp',
    runScripts: 'dangerously',
    pretendToBeVisual: true,
    virtualConsole: vc,
    beforeParse: function (w) {
      w.fetch = function (url, opts) {
        if ((opts && opts.method) === 'POST') {
          posts.push({ url: String(url), body: (opts && opts.body) || '' });
          return Promise.resolve({ ok: true, status: 200, json: function () {
            return Promise.resolve({ success: true });
          } });
        }
        return Promise.resolve({ ok: true, status: 200, json: function () {
          return Promise.resolve(cfg);
        } });
      };
      w.customAlert = function () {};
      w.customConfirm = function (m, cb) { if (cb) cb(true); };
      w.showLoading = function () {};
      w.hideLoading = function () {};
      w.disableBtn = function () {};
      w.enableBtn = function () {};
      w.showSavedCard = function () {};
    },
  });
  return { dom: dom, doc: dom.window.document, win: dom.window, errors: errors, posts: posts };
}

function wait(ms) { return new Promise(function (r) { setTimeout(r, ms); }); }
function postBody(env) {
  ok(env.posts.length > 0, 'no POST to /api/modbus/config');
  return JSON.parse(env.posts[env.posts.length - 1].body);
}

(async function run() {
  console.log('\n=== /modbus-tcp USB pen support toggle ===\n');

  var supported = load({ enabled: true, tcp_enabled: true, usb_pen_enabled: true, devices: [] });
  await wait(300);
  await test('supported pack shows the checked toggle', function () {
    is(supported.errors.length, 0, 'jsdom errors: ' + supported.errors.join(' | ').slice(0, 200));
    is(supported.doc.getElementById('mb_usb_pen_row').style.display, 'flex');
    is(supported.doc.getElementById('mb_usb_pen').checked, true);
  });
  await test('unchecking the toggle posts usb_pen_enabled=false', async function () {
    supported.doc.getElementById('mb_usb_pen').checked = false;
    supported.doc.getElementById('mb_save').click();
    await wait(150);
    is(postBody(supported).usb_pen_enabled, false, 'toggle off not sent');
  });
  supported.dom.window.close();

  var offAtBoot = load({ enabled: true, tcp_enabled: true, usb_pen_enabled: false, devices: [] });
  await wait(300);
  await test('saved-off state renders unchecked', function () {
    is(offAtBoot.doc.getElementById('mb_usb_pen_row').style.display, 'flex');
    is(offAtBoot.doc.getElementById('mb_usb_pen').checked, false);
  });
  await test('turning it back on posts usb_pen_enabled=true', async function () {
    offAtBoot.doc.getElementById('mb_usb_pen').checked = true;
    offAtBoot.doc.getElementById('mb_save').click();
    await wait(150);
    is(postBody(offAtBoot).usb_pen_enabled, true, 'toggle on not sent');
  });
  offAtBoot.dom.window.close();

  var unsupported = load({ enabled: true, tcp_enabled: true, devices: [] });
  await wait(300);
  await test('pack without USB pen hides the row and sends no key', async function () {
    is(unsupported.doc.getElementById('mb_usb_pen_row').style.display, 'none');
    unsupported.doc.getElementById('mb_save').click();
    await wait(150);
    ok(!('usb_pen_enabled' in postBody(unsupported)), 'unsupported pack sent usb_pen_enabled');
  });
  unsupported.dom.window.close();

  console.log('\nResults: ' + passed + '/' + (passed + failed) + ' passed, ' + failed + ' failed\n');
  process.exit(failed > 0 ? 1 : 0);
})().catch(function (e) { console.error('Fatal:', e); process.exit(1); });
