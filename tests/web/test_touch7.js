// Falas (TouchMeteo-7) Page Tests — __test__ hooks (falasRow, falasSafe) + DOM wiring
var { JSDOM } = require('jsdom');
var fs = require('fs');
var path = require('path');

var PAGE = path.join(__dirname, 'pages', 'falas_asset.html');
var passed = 0, failed = 0;

function test(name, fn) {
  try { fn(); passed++; console.log('  \u2713 ' + name); }
  catch (e) { failed++; console.log('  \u2717 ' + name + ': ' + e.message); }
}
function is(a, b, m) { if (a !== b) throw new Error(m || ('expected ' + JSON.stringify(b) + ' got ' + JSON.stringify(a))); }
function ok(v, m) { if (!v) throw new Error(m || 'assertion failed'); }

function run() {
  var html = fs.readFileSync(PAGE, 'utf8');
  var dom = new JSDOM(html, {
    runScripts: 'dangerously',
    url: 'http://localhost',
    beforeParse: function(w) {
      // The fixture installs its own fetch; wrap whatever it sets so the test can
      // see the calls the page really makes (T7-38 was "no handler, no request")
      // and can answer a handler with a real payload. The reply is a thenable that
      // resolves synchronously, so a click can be asserted in the same tick.
      w.__fetchCalls = [];
      function resolved(v) {
        return {
          then: function(cb) {
            // Flatten like a promise: a callback that returns another thenable
            // must hand its value to the next .then, not the wrapper.
            var r = cb(v);
            return (r && typeof r.then === 'function') ? r : resolved(r);
          }
        };
      }
      function reply(body) { return resolved({ json: function() { return resolved(body); } }); }
      var inner = null;
      Object.defineProperty(w, 'fetch', {
        configurable: true,
        get: function() { return inner; },
        set: function(fn) {
          inner = function(url, opts) {
            var u = typeof url === 'string' ? url : (url && url.url);
            w.__fetchCalls.push(u);
            if (u.indexOf('/api/falas-play') === 0 && w.__playReply) return reply(w.__playReply);
            if (u.indexOf('/api/falas-delete') === 0 && w.__deleteReply) return reply(w.__deleteReply);
            if (u.indexOf('/api/falas') === 0 && w.__falasReply) return reply(w.__falasReply);
            if (u.indexOf('/api/touch7-config') === 0 && w.__configReply) return reply(w.__configReply);
            return fn(url, opts);
          };
        }
      });
    }
  });
  var w = dom.window;
  var T = w.__test__;
  ok(T, '__test__ hooks must be installed');

  console.log('  --- falasRow ---');
  test('falasRow: label format', function() {
    var r = T.falasRow('quente.wav', 32000);
    is(r.name, 'quente.wav');
    is(r.size, 32000);
    is(r.label, 'quente.wav (32000 B)');
  });
  test('falasRow: zero size', function() {
    var r = T.falasRow('x.wav', 0);
    is(r.label, 'x.wav (0 B)');
  });

  console.log('  --- falasSafe ---');
  test('falasSafe: valid names', function() {
    ok(T.falasSafe('quente.wav'));
    ok(T.falasSafe('geada.WAV'));
  });
  test('falasSafe: rejects traversal', function() {
    ok(!T.falasSafe('../x.wav'));
    ok(!T.falasSafe('a/b.wav'));
  });
  test('falasSafe: rejects extension and length', function() {
    ok(!T.falasSafe('musica.mp3'));
    ok(!T.falasSafe(''));
    ok(!T.falasSafe(new Array(70).join('a') + '.wav'));
  });

  console.log('  --- R3: layout in the config JSON ---');
  // The pack's settings are edited as one opaque JSON blob (#peersJson): the
  // page must pass the layout field through untouched, for each arrangement.
  function cfgWith(layout) {
    return JSON.stringify({
      sensor_enabled: true,
      read_interval_sec: 10,
      theme: 1,
      clock_style: 0,
      layout: layout,
      volume: 6,
      peers: [{ name: 'Oficina', host: '192.168.1.60', enabled: true }]
    });
  }
  test('layout: the textarea keeps 0, 1 and 2', function() {
    var ta = w.document.getElementById('peersJson');
    [0, 1, 2].forEach(function(n) {
      ta.value = cfgWith(n);
      var back = JSON.parse(ta.value);
      is(back.layout, n, 'layout ' + n + ' must survive the page');
    });
  });
  test('layout: an unknown value is not rewritten by the page', function() {
    var ta = w.document.getElementById('peersJson');
    ta.value = cfgWith(7);
    is(JSON.parse(ta.value).layout, 7, 'the firmware decides, not the page');
  });
  test('layout: the rest of the config rides along', function() {
    var ta = w.document.getElementById('peersJson');
    ta.value = cfgWith(2);
    var back = JSON.parse(ta.value);
    is(back.theme, 1);
    is(back.peers.length, 1);
    is(back.peers[0].host, '192.168.1.60');
  });

  console.log('  --- DOM ---');
  test('DOM: buttons and table exist', function() {
    ok(w.document.getElementById('bFalasRef'), 'bFalasRef');
    ok(w.document.getElementById('bPeersSave'), 'bPeersSave');
    ok(w.document.getElementById('bPeersTest'), 'bPeersTest');
    ok(w.document.getElementById('falasBody'), 'falasBody');
    ok(w.document.getElementById('peersJson'), 'peersJson');
  });

  console.log('  --- T7-38: the page wires itself up ---');
  // The page used to guard its runtime block with `typeof $ !== 'undefined'` while
  // nothing defined `$`: no handler was bound and the first falasLoad() never ran.
  test('wiring: all four controls have a click handler', function() {
    ['bFalasRef', 'bPeersLoad', 'bPeersSave', 'bPeersTest'].forEach(function(id) {
      is(typeof w.document.getElementById(id).onclick, 'function', id + ' must be wired');
    });
  });
  test('wiring: the list is requested on load', function() {
    ok(w.__fetchCalls.indexOf('/api/falas') >= 0, 'falasLoad must run at startup');
  });
  test('wiring: Refresh asks again', function() {
    var before = w.__fetchCalls.length;
    w.document.getElementById('bFalasRef').onclick();
    is(w.__fetchCalls.length, before + 1, 'one request per click');
    is(w.__fetchCalls[w.__fetchCalls.length - 1], '/api/falas');
  });
  test('list: the real payload (no success field) renders its rows', function() {
    // falasListJson() emits {"files":[…]} and no `success`: the old `!d.success`
    // test reported "Sem ficheiros." even with six phrases on the board.
    w.__falasReply = { files: [{ name: 'quente.wav', size: 32000 }, { name: 'geada.wav', size: 41000 }] };
    w.document.getElementById('bFalasRef').onclick();
    is(w.document.getElementById('falasStatus').textContent, '2 ficheiro(s).');
    var rows = w.document.querySelectorAll('#falasBody tr');
    is(rows.length, 2);
    is(rows[0].children[0].textContent, 'quente.wav');
    is(typeof rows[0].children[2].firstChild.onclick, 'function', 'Ouvir must be wired');
  });
  test('list: an empty payload says so', function() {
    w.__falasReply = { files: [] };
    w.document.getElementById('bFalasRef').onclick();
    is(w.document.getElementById('falasStatus').textContent, 'Sem ficheiros.');
    is(w.document.querySelectorAll('#falasBody tr').length, 0);
  });
  test('peers: the bare config document fills the textarea', function() {
    // Touch7ConfigManager::toJson() has no `success` field either.
    w.__configReply = { layout: 2, peers: [{ name: 'Oficina', host: '192.168.1.60', enabled: true }] };
    w.document.getElementById('bPeersLoad').onclick();
    var back = JSON.parse(w.document.getElementById('peersJson').value);
    is(back.layout, 2);
    is(back.peers[0].host, '192.168.1.60');
  });
  test('play: a phrase with no boot slot answers honestly', function() {
    // T7-46: playback reads a PSRAM slot, not the file; when the lazy load
    // cannot make one (cap, PSRAM full, not a PCM WAV) the API must say so.
    w.__falasReply = { files: [{ name: 'novo.wav', size: 100 }] };
    w.document.getElementById('bFalasRef').onclick();
    w.__alerts = [];
    w.customAlert = function(m) { w.__alerts.push(m); };
    w.__playReply = { success: false, msg: 'nao carregada (WAV PCM, max 12 frases / 1 MB)' };
    w.document.querySelectorAll('#falasBody tr')[0].children[2].firstChild.onclick();
    is(w.__alerts.length, 1);
    ok(w.__alerts[0].indexOf('nao carregada') >= 0, w.__alerts[0]);
  });
  test('delete: success says Deleted and reloads the list', function() {
    w.__falasReply = { files: [{ name: 'velho.wav', size: 100 }] };
    w.document.getElementById('bFalasRef').onclick();
    w.__alerts = [];
    w.customAlert = function(m) { w.__alerts.push(m); };
    w.__deleteReply = { success: true };
    var before = w.__fetchCalls.length;
    w.document.querySelectorAll('#falasBody tr')[0].children[3].firstChild.onclick();
    is(w.__alerts[0], 'Deleted.');
    ok(w.__fetchCalls.length > before, 'delete must reload the list');
  });

  console.log('  --- T7-39: the inline /files link is readable ---');
  test('link: bare inline links take the themed colour', function() {
    var cssTxt = fs.readFileSync(path.join(__dirname, '../../chatgpt/src/webpages/core_css.h'), 'utf8');
    var css = cssTxt.split('R"CSS(')[1].split(')CSS"')[0];
    var st = w.document.createElement('style');
    st.textContent = css;
    w.document.head.appendChild(st);
    var inline = w.document.querySelector('p a[href="/files"]');
    ok(inline, 'the /files link must exist');
    is(w.getComputedStyle(inline).color, 'rgb(159, 208, 255)', 'not the browser default #0000EE');
  });
  test('link: a .btn keeps its own colour', function() {
    var btn = w.document.querySelector('a.btn');
    ok(btn, 'the Home button must exist');
    is(w.getComputedStyle(btn).color, 'rgb(255, 255, 255)', 'buttons stay white');
  });

  var total = passed + failed;
  console.log('\n  Falas: ' + passed + '/' + total + ' passed, ' + failed + ' failed');
}

try { run(); } catch (e) { console.log('  \u2717 Fatal: ' + e.message); failed++; }
process.exit(failed > 0 ? 1 : 0);
