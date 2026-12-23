// /protocols page — one active protocol module at a time (Node32-TCP).
const fs = require('fs');
const path = require('path');
const { JSDOM, VirtualConsole } = require('jsdom');

const ASSET = path.join(__dirname, '..', '..', 'chatgpt', 'src', 'webpages', 'assets',
                        'page_protocols_asset.h');

let passed = 0;
let failed = 0;
function assert(c, m) {
  if (c) passed++;
  else { failed++; console.log('  FAIL:', m); }
}
function assertEq(a, e, m) {
  if (a === e) passed++;
  else { failed++; console.log('  FAIL:', m, 'exp:', JSON.stringify(e), 'got:', JSON.stringify(a)); }
}
function wait(ms) { return new Promise(function (r) { setTimeout(r, ms); }); }

function modules(active) {
  return [
    { id: 'modbus_tcp', label: 'Modbus TCP', profile: 'Modbus TCP master/client · port 502', page: '/modbus-tcp', active: active === 'modbus_tcp' },
    { id: 's7', label: 'S7 / Siemens', profile: 'S7comm over ISO-on-TCP · port 102', page: '/s7', active: active === 's7' },
    { id: 'omron', label: 'Omron / FINS', profile: 'FINS/TCP · port 9600', page: '/omron', active: active === 'omron' },
    { id: 'sniffer', label: 'Network Sniffer', profile: 'Passive Ethernet sniffer · Modbus TCP / S7 / FINS', page: '/net-sniffer', active: active === 'sniffer' }
  ];
}

function loadPage(active) {
  const asset = fs.readFileSync(ASSET, 'utf8');
  const m = asset.match(/R"HTML\(([\s\S]*?)\)HTML"/);
  if (!m) throw new Error('PAGE_PROTOCOLS_HTML literal not found');
  const state = { active: active, posts: [] };
  const vc = new VirtualConsole();
  const errors = [];
  vc.on('jsdomError', function (e) { errors.push(String((e && e.message) || e)); });
  const dom = new JSDOM('<!doctype html><html><body>' + m[1] + '</body></html>', {
    runScripts: 'dangerously',
    url: 'http://localhost/protocols',
    pretendToBeVisual: true,
    virtualConsole: vc,
    beforeParse: function (w) {
      w.fetch = function (url, opts) {
        if (opts && opts.method === 'POST') {
          state.posts.push({ url: url, body: opts.body || '' });
          var body = opts.body || '';
          var mm = /module=([^&]+)/.exec(body);
          if (/action=activate/.test(body) && mm) state.active = decodeURIComponent(mm[1]);
          return Promise.resolve({
            json: function () { return Promise.resolve({ success: true, active: state.active }); }
          });
        }
        return Promise.resolve({
          json: function () { return Promise.resolve({ active: state.active, any: true, modules: modules(state.active) }); }
        });
      };
    }
  });
  return { dom: dom, win: dom.window, doc: dom.window.document, errors: errors, state: state };
}

(async function run() {
  console.log('\n=== /protocols Page Tests ===\n');

  const env = loadPage('modbus_tcp');
  await wait(80);
  const doc = env.doc;

  assertEq(env.errors.length, 0, 'no jsdom script errors');
  assertEq(doc.querySelectorAll('#protocol-list .protocol-row').length, 4, 'lists all four protocol modules');
  const activeRow = doc.querySelector('#protocol-list .protocol-row.active');
  assert(activeRow && activeRow.textContent.indexOf('Modbus TCP') >= 0, 'active module row is highlighted');
  assert(activeRow.textContent.indexOf('Active') >= 0, 'active row shows Active status');
  const openLink = activeRow.querySelector('a.btn');
  assert(openLink && openLink.getAttribute('href') === '/modbus-tcp', 'active module has Open page link');
  assert(openLink && openLink.getAttribute('title'), 'Open page link has a title');
  const buttons = doc.querySelectorAll('#protocol-list button[data-act]');
  assertEq(buttons.length, 3, 'the three inactive modules show Activate buttons');
  assert(buttons[0].getAttribute('title') && buttons[1].getAttribute('title'), 'Activate buttons have titles');

  // Activate S7: POSTs the action and re-renders so only S7 stays active.
  doc.querySelector('#protocol-list button[data-act="s7"]').click();
  await wait(80);
  assertEq(env.state.posts.length, 1, 'Activate sends one POST');
  assertEq(env.state.posts[0].url, '/api/tcp-modules', 'Activate posts to /api/tcp-modules');
  assertEq(env.state.posts[0].body, 'action=activate&module=s7', 'Activate posts activate+module');
  const activeAfter = doc.querySelector('#protocol-list .protocol-row.active');
  assert(activeAfter && activeAfter.textContent.indexOf('S7 / Siemens') >= 0, 'S7 becomes the active row');
  const s7Link = activeAfter.querySelector('a.btn');
  assert(s7Link && s7Link.getAttribute('href') === '/s7', 'S7 Open page link points at /s7');
  assertEq(doc.querySelectorAll('#protocol-list button[data-act]').length, 3, 'still exactly three inactive modules');
  assertEq(doc.getElementById('protocol-msg').textContent, '', 'no error message on success');

  // Activate Network Sniffer: same exclusive rule, only Sniffer active.
  doc.querySelector('#protocol-list button[data-act="sniffer"]').click();
  await wait(80);
  assertEq(env.state.posts.length, 2, 'Sniffer Activate sends one POST');
  assertEq(env.state.posts[1].body, 'action=activate&module=sniffer', 'Sniffer Activate posts module=sniffer');
  const snifActive = doc.querySelector('#protocol-list .protocol-row.active');
  assert(snifActive && snifActive.textContent.indexOf('Network Sniffer') >= 0, 'Network Sniffer becomes the active row');
  const snifLink = snifActive.querySelector('a.btn');
  assert(snifLink && snifLink.getAttribute('href') === '/net-sniffer', 'Sniffer Open page link points at /net-sniffer');
  assertEq(doc.querySelectorAll('#protocol-list button[data-act]').length, 3, 'still three inactive modules when Sniffer is active');

  console.log('\n  ' + passed + '/' + (passed + failed) + ' passed, ' + failed + ' failed');
  if (failed) process.exitCode = 1;
})();
