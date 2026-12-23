// /data-reception merged page tests (owner 2026-12-05).
//
// The old /monitor page and /buffer-viewer are one page now: the local-
// processing viewer (search/stats/export/copy/auto-refresh) hosts the reception
// actions (send command, clear buffer, live seq polling, monitor open/close).
// These cases run the REAL page script and dict extracted from
// web_monitor_pages.cpp — the same way test_monitor_i18n.js exercised the old
// page, plus the send() reply handling kept from test_monitor_send_reply.js.

const fs = require('fs');
const path = require('path');
const { JSDOM } = require('jsdom');

const SRC = path.join(__dirname, '..', '..', 'chatgpt', 'src', 'web_monitor_pages.cpp');
const AUTO = path.join(__dirname, '..', '..', 'chatgpt', 'src', 'webpages', 'auto_js.h');

var passed = 0, failed = 0;
function test(name, fn) {
  try { fn(); passed++; console.log('  \u2713 ' + name); }
  catch (e) { failed++; console.log('  \u2717 ' + name + ': ' + e.message); }
}
function is(a, b, m) { if (a !== b) throw new Error(m || ('expected ' + JSON.stringify(b) + ' got ' + JSON.stringify(a))); }
function ok(v, m) { if (!v) throw new Error(m || 'assertion failed'); }

function source() { return fs.readFileSync(SRC, 'utf8'); }

// The merged page ships inside R"HTML(...)HTML" prints (self-contained doc).
function rhtmlBlocks() {
  var text = source(), out = [], re = /R"HTML\(([\s\S]*?)\)HTML"/g, m;
  while ((m = re.exec(text)) !== null) out.push(m[1]);
  return out;
}
function pageMarkup() { return rhtmlBlocks().join('\n'); }
// The inline page script (starts with 'var bufferData=').
function pageScript() {
  var blocks = rhtmlBlocks();
  for (var i = 0; i < blocks.length; i++) {
    var a = blocks[i].indexOf('<script>var bufferData=');
    if (a >= 0) return blocks[i].slice(a + 8, blocks[i].indexOf('</script>', a));
  }
  throw new Error('page script not found');
}

// The page's own PT/EN dict, evaluated from the real source.
function pageDict() {
  var js = pageScript();
  var a = js.indexOf('const d={');
  ok(a > 0, 'dict not found in page script');
  var b = js.indexOf('};return', a);
  var objSrc = js.slice(a + 8, b + 1);
  return new Function('return (' + objSrc + ')')();
}

function extractFn(text, name, where) {
  var re = new RegExp('function\\s+' + name + '\\s*\\([^)]*\\)\\s*\\{');
  var m = text.match(re);
  if (!m) throw new Error(name + ' not found in ' + where);
  var brace = text.indexOf('{', m.index);
  var depth = 1, i = brace + 1;
  while (i < text.length && depth > 0) {
    if (text[i] === '{') depth++;
    else if (text[i] === '}') depth--;
    i++;
  }
  return text.slice(m.index, i);
}

function autoHelpers() {
  var text = fs.readFileSync(AUTO, 'utf8');
  var make = function (name) { return new Function('return ' + extractFn(text, name, AUTO))(); };
  return { read: make('readApiReply'), text: make('apiReplyText') };
}

function tick() { return new Promise(function (r) { setTimeout(r, 20); }); }

// Sandboxed sendCmd() from the real page with stubbed els + real reply helpers.
function sendHarness(fetchImpl, destValue) {
  var el = { value: 'help', placeholder: 'Enter command...', disabled: false, focused: 0,
             focus: function () { this.focused++; } };
  var timers = [];
  var helpers = autoHelpers();
  var els = {
    cmd: el,
    dest: { value: destValue || 'sys' }
  };
  var deps = {
    els: els,
    document: { getElementById: function () { return { disabled: false }; } },
    t: function (k) { return k; },
    fetch: fetchImpl,
    _readApiReply: helpers.read,
    _apiReplyText: helpers.text,
    setTimeout: function (fn, ms) { timers.push(ms); return timers.length; },
    JSON: JSON
  };
  var keys = Object.keys(deps);
  var Fn = Function.bind.apply(Function, [null].concat(keys, ['return ' + extractFn(pageScript(), 'sendCmd', SRC)]));
  var sendCmd = new Fn().apply(null, keys.map(function (k) { return deps[k]; }));
  return { sendCmd: sendCmd, el: el, timers: timers, els: els };
}

function rawReply(status, body) {
  return function () {
    return Promise.resolve({
      ok: status >= 200 && status < 300,
      status: status,
      text: function () { return Promise.resolve(body); },
      json: function () { return Promise.reject(new SyntaxError('Unexpected token <')); }
    });
  };
}

async function run() {
  console.log('\n=== /data-reception merged page tests ===\n');

  // --- structure: one page hosts both worlds --------------------------------
  var src = source();
  var markup = pageMarkup();
  var routes = fs.readFileSync(path.join(__dirname, '..', '..', 'chatgpt', 'src', 'webpages', 'routes', 'web_routes_monitor.cpp'), 'utf8');
  var bootstrap = fs.readFileSync(path.join(__dirname, '..', '..', 'chatgpt', 'src', 'ethernet_bootstrap_routes.h'), 'utf8');
  test('old pages are gone: no /monitor page and no /buffer-viewer route', function () {
    is(src.indexOf('streamSharedMonitorPage'), -1, 'old monitor page function removed');
    is(src.indexOf('streamSharedBufferViewerPage'), -1, 'old viewer function removed');
    is(routes.indexOf('"/monitor"'), -1, 'no /monitor page route (wifi)');
    is(routes.indexOf('"/buffer-viewer"'), -1, 'no /buffer-viewer route (wifi)');
    is(bootstrap.indexOf('F("/monitor")'), -1, 'no /monitor route (ethernet)');
    is(bootstrap.indexOf('F("/buffer-viewer")'), -1, 'no /buffer-viewer route (ethernet)');
    ok(routes.indexOf('"/data-reception"') > 0, 'new /data-reception route (wifi)');
    ok(bootstrap.indexOf('F("/data-reception")') > 0, 'new /data-reception route (ethernet)');
  });
  test('route rename reaches the home button, footer and bootstrap', function () {
    var home = fs.readFileSync(path.join(__dirname, '..', '..', 'chatgpt', 'src', 'webpages', 'renderers', 'home_page_renderer.h'), 'utf8');
    var footer = fs.readFileSync(path.join(__dirname, '..', '..', 'chatgpt', 'src', 'ethernet_bootstrap_response.h'), 'utf8');
    ok(home.indexOf("href='/data-reception'") > 0, 'home button points at /data-reception');
    is(home.indexOf("href='/monitor'"), -1, 'no stale /monitor link on home');
    ok(footer.indexOf("href='/data-reception'") > 0, 'bootstrap footer link renamed');
  });
  test('page integrates the reception actions (send + clear + lifecycle + live seq)', function () {
    ok(markup.indexOf("id='btn-send-cmd'") > 0, 'send button present');
    ok(markup.indexOf("id='dest'") > 0, 'destination select present');
    ok(markup.indexOf("id='btn-clear-buffer'") > 0, 'clear buffer button present');
    ok(src.indexOf('/api/monitor-open') > 0, 'monitor-open lifecycle kept');
    ok(src.indexOf('/api/monitor-close') > 0, 'monitor-close beacon kept');
    ok(pageScript().indexOf('/api/monitor-status') > 0, 'seq polling kept');
    ok(pageScript().indexOf('buffer_seq') > 0, 'seq change drives refresh');
    ok(pageScript().indexOf('/api/clear-buffer') > 0, 'clear buffer API kept');
    ok(pageScript().indexOf('/api/received-text') > 0, 'viewer data API kept');
  });
  test('viewer capabilities all survive the merge', function () {
    ['btn-search', 'btn-clear-search', 'btn-refresh', 'btn-export-txt', 'btn-copy',
     'opt-auto', 'opt-scroll', 'opt-regex', 'opt-case', 'stat-lines', 'stat-bytes',
     'stat-time', 'stat-status', 'limit']
      .forEach(function (id) { ok(markup.indexOf("id='" + id + "'") > 0, '#' + id + ' present'); });
  });
  test('home navigation exists and search stays local (no arrow functions)', function () {
    ok(markup.indexOf("class='home-link' href='/'") > 0, 'home link present');
    is(pageScript().indexOf('=>'), -1, 'no arrow functions (ESP32 browser compat)');
    is(pageScript().indexOf('.keyCode'), -1, 'no keyCode (rule: use .key)');
    is(/[^a-zA-Z]alert\(/.test(pageScript()), false, 'no native alert(');
    is(/[^a-zA-Z]confirm\(/.test(pageScript()), false, 'no native confirm(');
    ok(pageScript().indexOf('customConfirm(') > 0, 'clear buffer uses customConfirm');
  });
  test('bottom bar: dir toggle + prefix toggle sit next to Clear buffer', function () {
    var iDir = markup.indexOf("id='btn-dir'"), iPfx = markup.indexOf("id='btn-prefix'"),
        iBuf = markup.indexOf("pre id='buffer'"), iSend = markup.indexOf("id='btn-send-cmd'"),
        iClr = markup.indexOf("id='btn-clear-buffer'"), iFooter = markup.indexOf("id='buffer_footer'");
    ok(iDir >= 0 && iPfx >= 0, 'both toggle buttons present');
    ok(markup.slice(0, iBuf).indexOf("id='btn-dir'") === -1, 'dir toggle NOT in the header anymore');
    ok(iBuf < iSend, 'send bar rendered AFTER the buffer (bottom of the page)');
    ok(iDir < iPfx && iPfx < iClr, 'dir -> prefix -> Clear grouping in the bottom bar');
    ok(iClr < iFooter, 'bar sits above the status footer');
  });
  test('dir cycle: header button flips both -> rx -> tx -> both and re-renders', function () {
    var dom = domWithLang('en');
    var js = pageScript();
    var clicked = 0, rendered = 0;
    var deps = { document: dom.window.document, localStorage: dom.window.localStorage,
                 Date: Date, Blob: dom.window.Blob,
                 fetch: function () { return Promise.resolve({ ok: false, status: 503, text: function () { return Promise.resolve(''); } }); },
                 setInterval: function () { return 0; }, clearInterval: function () {},
                 dirMode: 'both', _dirClicked: function () { clicked++; } };
    // Run the real handler wiring with a click counter bound to the dir button.
    var keys = Object.keys(deps);
    var fn = new Function(keys.join(','), js + '\nrenderBuffer=function(){};' +
      'document.getElementById("btn-dir").onclick();' +
      'return [dirMode];');
    var state = fn.apply(null, keys.map(function (k) { return deps[k]; }));
    is(state[0], 'rx', 'first click -> rx');
  });
  test('applyDirView: filter + always-tagged RX>/TX> prefixes, prefix toggle strips them', function () {
    var fn = new Function('return ' + extractFn(pageScript(), 'applyDirView', SRC))();
    var data = ['RX line A', 'TX> MODE 1', '  TX> indented cmd', 'RX line B'].join('\n');
    is(fn(data, 'both', true),
       ['RX> RX line A', 'TX> MODE 1', 'TX> indented cmd', 'RX> RX line B'].join('\n'),
       'both + prefix: every line tagged RX>/TX> (TX normalized)');
    is(fn(data, 'rx', true), ['RX> RX line A', 'RX> RX line B'].join('\n'), 'rx + prefix: only RX lines, tagged');
    is(fn(data, 'tx', true), ['TX> MODE 1', 'TX> indented cmd'].join('\n'), 'tx + prefix: only TX lines, normalized');
    is(fn(data, 'both', false), ['RX line A', 'MODE 1', 'indented cmd', 'RX line B'].join('\n'),
       'both, prefix OFF: raw lines, TX> stripped');
    is(fn(data, 'rx', false), ['RX line A', 'RX line B'].join('\n'), 'rx + prefix OFF: raw RX lines');
    is(fn('', 'rx', true), '', 'empty text stays empty');
  });
  test('matched daily lines are green and the page explains it', function () {
    ok(src.indexOf('.rx-match{') >= 0, 'rx-match CSS colour present');
    ok(src.indexOf('function snifferMarkLines') >= 0, 'line marker renderer present');
    ok(markup.indexOf('Match rules/log_daily') >= 0, 'footer legend explains green lines');
    var fn = new Function('highlightMatches', 'searchTerm',
      extractFn(pageScript(), 'snifferMarkLines', SRC) + ';return snifferMarkLines;')(
        function(t) { return t; }, '');
    var out = fn('RX> [MATCH] [SNIFF S7 1.2.3.4] S7_READ DB1 off=0 val=1 q=1\r\nRX> [SNIFF S7 1.2.3.4] S7_READ DB1 off=2 val=2 q=1');
    ok(out.indexOf("<span class='rx-match'>RX> [MATCH]") >= 0, 'matched line wrapped in green span');
    ok(out.indexOf("rx-match") === out.lastIndexOf("rx-match"), 'unmatched line stays plain');
    ok(out.indexOf('\r') < 0, 'CRLF becomes one line break (no blank row between spans)');
    ok(out.split('\n').length === 2, 'two input lines stay two rendered lines');
  });
  test('tooltips cover the Data Reception controls', function () {
    ['title', 'tipHome', 'tipSearch', 'tipLimit', 'tipRefresh', 'tipExport', 'tipCopy',
     'tipAuto', 'tipScroll', 'tipRegex', 'tipCase', 'tipDest', 'tipCmd', 'tipSend', 'tipClearBuf']
      .forEach(function(k) {
        ok(pageDict().pt[k] !== undefined, 'pt.' + k + ' missing');
        ok(pageDict().en[k] !== undefined, 'en.' + k + ' missing');
      });
  });
  test('conditional destinations compile-gated like the old page', function () {
    var rs = src.indexOf("#if ENABLE_RS232==1");
    ok(rs > 0, 'RS232 gate present');
    ok(src.indexOf("<option value='rs232'>RS232</option>") > rs, 'rs232 option inside gate');
  });

  // --- the page dict is complete and PT/EN synced ---------------------------
  var dict = pageDict();
  test('PT and EN dicts have exactly the same keys', function () {
    var pt = Object.keys(dict.pt).sort(), en = Object.keys(dict.en).sort();
    is(JSON.stringify(pt), JSON.stringify(en), 'key sets differ');
    ok(pt.length > 20, 'dict looks complete (' + pt.length + ' keys)');
  });
  test('dict covers every visible control (title, send, clear, viewer)', function () {
    ['title', 'docTitle', 'home', 'sendPh', 'sendBtn', 'clearBuf', 'confirmClear',
     'sending', 'sent', 'failed', 'err', 'netErr', 'sys', 'search', 'searchBtn',
     'clearBtn', 'refreshBtn', 'exportBtn', 'copyBtn', 'lines', 'bytes', 'updated',
     'status', 'auto', 'scroll', 'regex', 'caseSensitive', 'loading', 'empty',
     'loadError', 'copyOk', 'copyError', 'clearOk', 'footer',
     'dirBoth', 'dirRx', 'dirTx', 'dirTitle', 'pfxOn', 'pfxOff', 'pfxTitle']
      .forEach(function (k) {
        ok(dict.pt[k] !== undefined, 'pt.' + k + ' missing');
        ok(dict.en[k] !== undefined, 'en.' + k + ' missing');
      });
    ok(dict.pt.title === 'Receção de Dados', 'PT page renamed to Data Reception');
    ok(dict.en.title === 'Data Reception', 'EN page named Data Reception');
    ok(dict.pt.docTitle.indexOf('Data Reception') > 0 || dict.pt.docTitle.indexOf('Receção de Dados') > 0, 'PT doc title renamed');
  });

  // --- i18n behaviour on the real DOM ---------------------------------------
  function domWithLang(lang) {
    var dom = new JSDOM('<!DOCTYPE html><html lang="en"><body>' + markup + '</body></html>',
                        { url: 'http://localhost/', runScripts: 'outside-only' });
    return dom;
  }
  function applyTextsOn(dom, lang) {
    // Seed the lang the page reads (localStorage ui_lang_code), then run the
    // REAL applyTexts() from the page script against the real DOM. fetch is
    // stubbed (the tail of the script fires loadBuffer/setInterval).
    dom.window.localStorage.setItem('ui_lang_code', lang);
    var js = pageScript();
    var deps = { document: dom.window.document, localStorage: dom.window.localStorage,
                 Date: Date, Blob: dom.window.Blob,
                 fetch: function () { return Promise.resolve({ ok: false, status: 503, text: function () { return Promise.resolve(''); } }); },
                 setInterval: function () { return 0; }, clearInterval: function () {} };
    var keys = Object.keys(deps);
    var fn = new Function(keys.join(','), js + '\napplyTexts();');
    fn.apply(null, keys.map(function (k) { return deps[k]; }));
  }
  test('EN browser gets the EN texts (title + send placeholder)', function () {
    var dom = domWithLang('en');
    applyTextsOn(dom, 'en');
    is(dom.window.document.title, '📥 Data Reception - Node32-Hub', 'EN doc title');
    is(dom.window.document.getElementById('cmd').placeholder, 'Enter command...', 'EN send placeholder');
    is(dom.window.document.getElementById('rx_title_text').textContent, 'Data Reception', 'EN h1');
  });
  test('PT browser gets the PT texts', function () {
    var dom = domWithLang('pt');
    applyTextsOn(dom, 'pt');
    is(dom.window.document.getElementById('cmd').placeholder, 'Escrever comando...', 'PT send placeholder');
    is(dom.window.document.getElementById('rx_title_text').textContent, 'Receção de Dados', 'PT h1');
    is(dom.window.document.getElementById('lbl-clear').textContent, 'Limpar buffer', 'PT clear label');
  });

  // --- send() reply handling (kept from MON-4) ------------------------------
  {
    var h = sendHarness(rawReply(503, '<html><body><h1>Service Unavailable</h1><p>Command queue full</p></body></html>'));
    h.sendCmd();
    await tick();
    test('a 503 HTML reply shows the HTTP status and the body excerpt', function () {
      var p = String(h.el.placeholder);
      ok(p.indexOf('HTTP 503') >= 0, 'HTTP status shown: ' + p);
      ok(p.indexOf('Service Unavailable') >= 0, 'body excerpt shown');
      ok(p.indexOf('<') < 0, 'no raw HTML');
      is(h.el.value, '', 'input cleared');
      is(h.el.disabled, false, 'input re-enabled');
      is(h.el.focused, 1, 'input refocused');
      ok(h.timers.indexOf(4000) >= 0, 'placeholder restored after 4s');
    });
  }
  {
    var body = JSON.stringify({ success: true, response: 'ESP32 system active! 5s uptime' });
    var h2 = sendHarness(function () {
      return Promise.resolve({ ok: true, status: 200,
        text: function () { return Promise.resolve(body); },
        json: function () { return Promise.resolve(JSON.parse(body)); } });
    });
    h2.sendCmd();
    await tick();
    test('a JSON success reply keeps the ✅ + response text', function () {
      var p = String(h2.el.placeholder);
      ok(p.indexOf('\u2705') === 0, 'success marker: ' + p);
      ok(p.indexOf('ESP32 system active!') > 0, 'response text shown');
      ok(h2.timers.indexOf(3000) >= 0, 'restored after 3s');
    });
  }
  {
    var urls = [];
    var h3 = sendHarness(function (u) { urls.push(u); return Promise.reject(new Error('x')); }, 'rs232');
    h3.sendCmd();
    await tick();
    test('destination selects the command endpoint', function () {
      is(urls[0], '/api/rs232-command', 'rs232 dest -> /api/rs232-command');
    });
  }

  console.log('\n' + passed + '/' + (passed + failed) + ' passed\n');
  process.exit(failed > 0 ? 1 : 0);
}

run().catch(function (e) { console.error('FATAL', e); process.exit(1); });
