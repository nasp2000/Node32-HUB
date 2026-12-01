// /structures tab engine: the renderer must print the body BEFORE the tab
// script, and the script must turn the four stacked sections into one visible
// panel at a time. Static order + a jsdom click-through.
const fs = require('fs');
const path = require('path');
const { JSDOM } = require('jsdom');

const renderer = fs.readFileSync(path.join(__dirname, '..', '..', 'chatgpt', 'src',
  'webpages', 'renderers', 'structures_page_renderer.cpp'), 'utf8');
const asset = fs.readFileSync(path.join(__dirname, '..', '..', 'chatgpt', 'src',
  'webpages', 'assets', 'page_structures_asset.cpp'), 'utf8');
const routes = fs.readFileSync(path.join(__dirname, '..', '..', 'chatgpt', 'src',
  'webpages', 'routes', 'web_routes_config.cpp'), 'utf8');

const body = (asset.match(/R"STRUCTURES\(([\s\S]*?)\)STRUCTURES"/) || [])[1] || '';
const tabs = (renderer.match(/R"JSTABS\(([\s\S]*?)\)JSTABS"/) || [])[1] || '';
const script = (tabs.match(/<script>([\s\S]*?)<\/script>/) || [])[1] || '';

let passed = 0, failed = 0;
function test(name, fn) {
  try { fn(); passed++; console.log('  \u2713 ' + name); }
  catch (e) { failed++; console.log('  \u2717 ' + name + ': ' + e.message); }
}
function ok(v, m) { if (!v) throw new Error(m || 'assertion failed'); }
function is(a, b, m) { if (a !== b) throw new Error(m || ('expected ' + JSON.stringify(b) + ' got ' + JSON.stringify(a))); }

test('renderer prints the body before the tab engine', function () {
  const bodyAt = renderer.indexOf('out.print(FPSTR(PAGE_STRUCTURES_BODY))');
  const tabsAt = renderer.indexOf('out.print(FPSTR(STRUCTURES_TABS_JS))');
  ok(bodyAt >= 0 && tabsAt >= 0, 'both prints exist');
  ok(bodyAt < tabsAt, 'PAGE_STRUCTURES_BODY must come first');
});

test('Quick Navigation is gone and the Save stays inside Configuration', function () {
  ok(body.indexOf("id='sec-nav'") < 0, 'no sec-nav block');
  const configAt = body.indexOf("id='sec-config'");
  const diagAt = body.indexOf("id='sec-diagnostic'");
  ok(configAt >= 0 && diagAt > configAt, 'sections present in order');
  const config = body.substring(configAt, diagAt);
  ok(config.indexOf("form='structures-form'") >= 0, 'Save button lives inside sec-config');
});

test('tab engine creates two i18n buttons and shows Overview + Configuration', function () {
  const dom = new JSDOM('<!doctype html><html><body><div class="wrap">' +
    "<div id='sec-overview'>overview</div>" +
    "<div id='sec-config'>config</div>" +
    "<div id='sec-diagnostic'>diagnostic</div>" +
    "<div id='sec-errors'>errors</div>" +
    '</div></body></html>', { runScripts: 'outside-only' });
  dom.window.eval(script);
  const d = dom.window.document;
  const btns = d.querySelectorAll('.aw-tab-btn');
  is(btns.length, 2, 'two tabs');
  is(btns[0].getAttribute('data-i18n'), 'tabStructOverviewConfig', 'first tab key');
  is(btns[1].getAttribute('data-i18n'), 'tabStructDiagnosticsErrors', 'second tab key');
  is(d.getElementById('sec-overview').style.display, '', 'Overview visible');
  is(d.getElementById('sec-config').style.display, '', 'Configuration visible with it');
  is(d.getElementById('sec-diagnostic').style.display, 'none', 'Diagnostics hidden');
  is(d.getElementById('sec-errors').style.display, 'none', 'Errors hidden');
});

test('clicking the second tab shows Diagnostics + Errors and hides the first pair', function () {
  const dom = new JSDOM('<!doctype html><html><body><div class="wrap">' +
    "<div id='sec-overview'>overview</div>" +
    "<div id='sec-config'>config</div>" +
    "<div id='sec-diagnostic'>diagnostic</div>" +
    "<div id='sec-errors'>errors</div>" +
    '</div></body></html>', { runScripts: 'outside-only' });
  dom.window.eval(script);
  const d = dom.window.document;
  const btns = d.querySelectorAll('.aw-tab-btn');
  btns[1].click();
  is(d.getElementById('sec-overview').style.display, 'none', 'Overview hidden');
  is(d.getElementById('sec-config').style.display, 'none', 'Configuration hidden');
  is(d.getElementById('sec-diagnostic').style.display, '', 'Diagnostics visible');
  is(d.getElementById('sec-errors').style.display, '', 'Errors visible');
  btns[0].click();
  is(d.getElementById('sec-overview').style.display, '', 'Overview back');
  is(d.getElementById('sec-config').style.display, '', 'Configuration back');
});

test('Amada RS232 fallback is 115200, not 9600', function () {
  ok(asset.indexOf('saved.rs232_baudrate_index : 7') >= 0, 'fallback index is 7');
  ok(asset.indexOf('baudList[idx] || 115200') >= 0, 'fallback text is 115200');
});

test('blocked /structures is never cached or answered with 304', function () {
  const at = routes.indexOf('registerPageGet("/structures"');
  const end = routes.indexOf('registerPageGet(', at + 1);
  const block = routes.substring(at, end > at ? end : routes.length);
  ok(at >= 0, 'structures route exists');
  ok(block.indexOf('moduleBlocked') >= 0, 'checks the module state before the cache');
  ok(block.indexOf('no-store') >= 0, 'blocked response is no-store');
});

test('/email is not gated by the structures module (copy-paste guard removed)', function () {
  const at = routes.indexOf('registerPageGet("/email"');
  const end = routes.indexOf('registerPageGet(', at + 1);
  const block = routes.substring(at, end > at ? end : routes.length);
  ok(at >= 0, 'email route exists');
  ok(block.indexOf('moduleBlocked') < 0, 'email has no structures module gate');
});

console.log('\n=== Structures Tabs Tests ===');
console.log('passed:', passed, 'failed:', failed);
if (failed) process.exitCode = 1;
