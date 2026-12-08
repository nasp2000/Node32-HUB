// /tdk-lambda: endurance run name (8..10 letters/digits, - and _).
// Runs the shipped tdkEndurance() in jsdom: the page must block a bad name
// before the request and send endurance_label with a valid one.
const fs = require('fs');
const path = require('path');
const { JSDOM } = require('jsdom');

const SRC = path.join(__dirname, '..', '..', 'chatgpt', 'src', 'webpages', 'assets',
                      'page_tdk_lambda_asset.cpp');
const asset = fs.readFileSync(SRC, 'utf8');

var passed = 0, failed = 0;
function test(name, fn) {
  try { fn(); passed++; console.log('  \u2713 ' + name); }
  catch (e) { failed++; console.log('  \u2717 ' + name + ': ' + e.message); }
}
function ok(v, m) { if (!v) throw new Error(m || 'assertion failed'); }

function extractFn(src, name) {
  const start = src.indexOf('function ' + name + '(');
  if (start < 0) throw new Error(name + ' not found');
  let i = src.indexOf('{', start), depth = 0, end = -1;
  for (; i < src.length; i++) {
    if (src[i] === '{') depth++;
    else if (src[i] === '}') { depth--; if (depth === 0) { end = i + 1; break; } }
  }
  if (end < 0) throw new Error('unbalanced braces in ' + name);
  return src.substring(start, end);
}

function boot() {
  const dom = new JSDOM('<!doctype html><html><body>' +
    "<input id='tdkEndH' value='8'>" +
    "<input id='tdkEndName' maxlength='10' value=''>" +
    "<span id='tdkEndMsg'></span>" +
    '</body></html>', { url: 'http://device/tdk-lambda', runScripts: 'outside-only' });
  const w = dom.window;
  w.eval(extractFn(asset, '_tdkQ'));
  w.eval(extractFn(asset, 'tdkEndurance'));
  w.captured = null;
  w._tdkPost = function (url, body) {
    w.captured = body;
    return { then: function (fn) { fn({ success: true }); } };
  };
  w.tdkStatus = function () {};
  return w;
}

function start(w, name) {
  w.document.getElementById('tdkEndName').value = name;
  w.tdkEndurance('start');
  return w.captured;
}

test('7 characters are rejected before the request', function () {
  const w = boot();
  ok(start(w, 'ABC1234') === null, 'posted a 7-char name');
  ok(w.document.getElementById('tdkEndMsg').textContent.indexOf('8 to 10') >= 0,
     'no error message');
});

test('11 characters and a dot are rejected', function () {
  const w = boot();
  ok(start(w, 'ABCDEFGHIJK') === null, 'posted an 11-char name');
  w.captured = null;
  ok(start(w, 'ENDU.001') === null, 'posted a name with a dot');
});

test('a valid name travels as endurance_label', function () {
  const w = boot();
  const body = start(w, 'ENDU-001');
  ok(body && body.indexOf('endurance_label=ENDU-001') >= 0, 'missing label in ' + body);
  ok(body.indexOf('endurance_action=start') >= 0, 'missing action in ' + body);
  ok(body.indexOf('endurance_target_h=8') >= 0, 'missing target in ' + body);
});

test('underscore is accepted', function () {
  const w = boot();
  const body = start(w, 'RUN_123456');
  ok(body && body.indexOf('endurance_label=RUN_123456') >= 0, 'underscore rejected');
});

console.log('\n' + (failed ? 'FAILED' : 'OK') + ': ' + passed + ' passed, ' + failed + ' failed');
process.exit(failed ? 1 : 0);
