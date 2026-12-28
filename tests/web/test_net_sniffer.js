// /net-sniffer page — status/values, pagination, runtime toggle and CSV/match config.
const fs = require('fs');
const path = require('path');
const { JSDOM, VirtualConsole } = require('jsdom');

const HTML = path.join(__dirname, 'pages', 'net_sniffer.html');
const ASSET = path.join(__dirname, '..', '..', 'chatgpt', 'src', 'webpages', 'assets',
                        'page_net_sniffer_asset.h');
const EN_UI = path.join(__dirname, '..', '..', 'chatgpt', 'src', 'languages', 'lang_en_ui.h');
const PT_UI = path.join(__dirname, '..', '..', 'chatgpt', 'src', 'languages', 'lang_pt_ui.h');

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
function ok(v, m) { if (!v) throw new Error(m || 'assertion failed'); }
function wait(ms) { return new Promise(function (r) { setTimeout(r, ms); }); }

function makeEntry(i, protocol) {
  var s7 = protocol === 2;
  return {
    p: protocol,
    k: s7 ? 0x41 : 3,
    ip: '192.168.1.20',
    pp: s7 ? 102 : 502,
    u: 1,
    f: s7 ? 4 : 3,
    a: s7 ? 0x84 : 0,
    db: s7 ? 1 : 0,
    o: s7 ? 4 : 0,
    ad: 100 + i,
    v: 10 + i,
    v32: s7 ? 0x12345678 : 0,
    dl: s7 ? 4 : 2,
    q: s7 ? 1 : 0,
    c: 1 + (i % 3),
    t0: 1000 + i,
    t1: 2000 + i,
    e: 0,
    ec: 0,
    re: 1, ds: (i % 2) ? 1 : 2, rdy: 1, ddy: (i % 2) ? 1 : 0,
    rwt: 0, dwt: 45000, dly: 'Daily ' + i, du: 'C', dsv: 14.5 + i
  };
}

function makeStatus(version, ready, promiscuous) {
  if (ready === undefined) ready = true;
  return {
    ready: ready,
    worker_running: ready,
    promiscuous: !!promiscuous,
    parse_version: version,
    queue_capacity: 64,
    free_heap: 234567,
    min_free_heap: 198765,
    enabled: true,
    csv_writes: 12,
    rx_injects: 12,
    csv_raw_lines: 5,
    csv_daily_lines: 3,
    csv_buffered: 128,
    csv_dropped: 0,
    csv_last_ok: true,
    csv_last_ms: 12000,
    csv_daily_rule: 5, csv_daily_symbol: 3, csv_daily_throttled: 2,
    csv_daily_clock_skip: 1, csv_last_daily: 'ts,dev,unit,4,0,UINT16,0,label,42,C,1,0,1',
    capture: {
      frames_seen: 120, frames_ipv4_tcp: 90, frames_unsupported: 30,
      frames_queued: 80, bytes_queued: 54000, queue_drops: 1, queue_depth: 3
    },
    worker: { frames_processed: 79, bytes_processed: 53000 },
    flows: { active: 2, capacity: 64, created: 3, expired: 1, unknown: 1 },
    parse_malformed: 4, parse_unsupported: 5, parse_unmatched: 6, tcp_malformed: 7,
    s7diag: { reject: [0, 0, 6457, 0, 0, 0, 0, 0, 0, 0, 0], sample: '0300004502f08072030036', sample_len: 15 },
    s7p: { t: 6457, v1: 0, v2: 0, v3: 6457, oth: 0, ka: 0, cont: 0, mal: 0,
           rq: 700, rs: 600, nt: 0, fnunk: 0, fn: '04CA:5,054C:700', sample: '7203003620f9', sample_len: 8 }
  };
}

function makePage(protocol, offset, limit, total) {
  var values = [];
  var count = Math.max(0, Math.min(limit, total - offset));
  for (var i = 0; i < count; ++i) {
    var idx = offset + i;
    var p = (protocol !== 0) ? protocol : (idx === 1 ? 2 : 1);
    values.push(makeEntry(idx, p));
  }
  return {
    protocol: protocol,
    offset: offset,
    limit: limit,
    total: total,
    count: values.length,
    values: values
  };
}

function seedMocks() {
  var mocks = {};
  mocks['/api/net-sniffer/status'] = makeStatus(2);
  mocks['/api/net-sniffer/values?protocol=0&offset=0&limit=10'] = makePage(0, 0, 10, 23);
  mocks['/api/net-sniffer/values?protocol=0&offset=10&limit=10'] = makePage(0, 10, 10, 23);
  mocks['/api/net-sniffer/values?protocol=0&offset=20&limit=10'] = makePage(0, 20, 10, 23);
  mocks['/api/net-sniffer/values?protocol=2&offset=0&limit=10'] = makePage(2, 0, 10, 1);
  return mocks;
}

function loadPage(seed) {
  const vc = new VirtualConsole();
  const errors = [];
  vc.on('jsdomError', function (e) { errors.push(String((e && e.message) || e)); });
  const html = fs.readFileSync(HTML, 'utf8');
  const dom = new JSDOM(html, {
    runScripts: 'dangerously',
    url: 'http://localhost/net-sniffer',
    pretendToBeVisual: true,
    virtualConsole: vc,
    beforeParse: function (w) {
      w.__MOCK_API__ = seed;
    }
  });
  return { dom: dom, win: dom.window, doc: dom.window.document, errors: errors };
}

function rows(doc) {
  return doc.querySelectorAll('#snifferBody tr');
}

function text(doc, id) {
  var el = doc.getElementById(id);
  return el ? el.textContent : '';
}

(async function run() {
  console.log('\n=== /net-sniffer Page Tests ===\n');

  var oldSeed = seedMocks();
  delete oldSeed['/api/net-sniffer/status'].s7diag;
  delete oldSeed['/api/net-sniffer/status'].s7p;
  var oldEnv = loadPage(oldSeed);
  await wait(120);
  assertEq(text(oldEnv.doc, 'snifferS7Diag'), '--', 'old firmware: S7 diag placeholder stays --');
  assertEq(text(oldEnv.doc, 'snifferS7p'), '--', 'old firmware: S7Plus placeholder stays --');
  assert(!!oldEnv.doc.querySelector('.page.net-sniffer'), 'old firmware: page still renders');
  var env = loadPage(seedMocks());
  await wait(120);
  var doc = env.doc;
  var win = env.win;

  assertEq(env.errors.length, 0, 'no jsdom script errors');
  assert(!!doc.querySelector('.page.net-sniffer'), 'page shell .page.net-sniffer exists');
  assert(!!doc.querySelector('.page.net-sniffer > .wrap'), 'page has .wrap shell');
  assert(doc.querySelector('a.btn[href="/"]'), 'Home link first in shell');
  assert(doc.querySelectorAll('form').length === 0, 'page has no form');
  assert(doc.getElementById('snifferRawCsv') && doc.getElementById('snifferDailyCsv'), 'CSV toggles present');
  assert(doc.querySelectorAll('#snifferRulesBody input').length === 0, 'no rule inputs before loading rules');
  assertEq(typeof win.snifferLoadValues, 'function', 'page functions are reachable');

  // Initial load: status + first page of values.
  assertEq(text(doc, 'snifferReady'), 'Yes', 'status ready');
  assertEq(text(doc, 'snifferWorker'), 'Yes', 'status worker running');
  assertEq(text(doc, 'snifferPromisc'), 'No', 'status promiscuous false');
  assertEq(text(doc, 'snifferParseVersion'), '2', 'parse version 2');
  assertEq(text(doc, 'snifferQueue'), '3 / 64', 'queue depth / capacity');
  assertEq(text(doc, 'snifferDrops'), '1', 'queue drops');
  assertEq(text(doc, 'snifferWorkerFrames'), '79 / 53000 B', 'worker counters');
  assertEq(text(doc, 'snifferFlows'), '2 / 64 (3 created, 1 expired)', 'flow state');
  assertEq(doc.getElementById('snifferHeap'), null, 'heap info removed from page');
  assertEq(text(doc, 'snifferCsv'), '12 / 12', 'CSV writes / RX injects');
  assertEq(text(doc, 'snifferCsvLines'), '5 / 3', 'CSV raw / daily lines');
  assertEq(text(doc, 'snifferDiag'), '4 / 5 / 6 · 1', 'parser diagnostics / unknown flows');
  assertEq(text(doc, 'snifferS7Diag'),
      'TPKT 0 COTP 0 PDU 6457 HDR 0 LEN 0 JOB 0 JR 0 JW 0 ACK 0 AR 0 AW 0 · 0300004502f08072030036',
      'S7 parser rejects breakdown + sample');
  assertEq(text(doc, 'snifferS7p'),
      'frames 6457 v3 6457 v2 0 v1 0 ka 0 cont 0 mal 0 rq 700 rs 600 nt 0 · 04CA:5,054C:700 · 7203003620f9',
      'S7CommPlus header counters + functions');
  assert(text(doc, 'snifferCsvDiag').indexOf('daily rule: 5') >= 0, 'status exposes daily rule count');
  assert(text(doc, 'snifferCsvDiag').indexOf('symbol: 3') >= 0, 'status exposes daily symbol count');
  assert(text(doc, 'snifferCsvDiag').indexOf('throttled: 2') >= 0, 'status exposes daily throttled count');
  assertEq(text(doc, 'snifferLastDaily'), 'ts,dev,unit,4,0,UINT16,0,label,42,C,1,0,1', 'last daily row from status');
  var firstValRow = doc.querySelector('#snifferBody tr');
  assert(firstValRow.textContent.indexOf('RAW') >= 0, 'observed value shows RAW destination');
  assert(firstValRow.textContent.indexOf('DAILY') >= 0, 'observed value shows DAILY destination');
  assert(firstValRow.textContent.indexOf('DAILY (symbol)') >= 0, 'daily symbol destination label');
  assert(firstValRow.textContent.indexOf('throttled 45s') >= 0, 'daily interval throttled remaining seconds');
  assert(!!firstValRow.querySelector('.sniffer-val-to-rule'), 'observed row has +rule button');
  assert(doc.getElementById('snifferReset') && doc.getElementById('snifferReset').title.length > 0, 'Reset button with tooltip');
  assert(text(doc, 'snifferCsvState').indexOf('OK @12s / 128 B / 0 drops') === 0, 'CSV flush state');
  assertEq(text(doc, 'snifferEnable'), 'Deactivate sniffer', 'enabled state shows deactivate');
  assert(text(doc, 'snifferLastRefresh') !== '--', 'last refresh filled');

  assertEq(rows(doc).length, 10, 'first page renders 10 rows');
  var row0 = rows(doc)[0].textContent;
  assert(row0.indexOf('Modbus TCP') >= 0, 'row0 protocol');
  assert(row0.indexOf('192.168.1.20:502') >= 0, 'row0 peer');
  assert(row0.indexOf('Read holding registers') >= 0, 'row0 kind');
  assert(row0.indexOf('1 / 0x03') >= 0, 'row0 unit/fc');
  assert(row0.indexOf('100 (0x0064)') >= 0, 'row0 address');
  assert(row0.indexOf('10 (0x000A)') >= 0, 'row0 value');
  assert(row0.indexOf('OK') >= 0, 'row0 quality OK');

  var row1 = rows(doc)[1].textContent;
  assert(row1.indexOf('S7comm') >= 0, 'row1 S7 protocol');
  assert(row1.indexOf('192.168.1.20:102') >= 0, 'row1 S7 peer');
  assert(row1.indexOf('S7 Read Var') >= 0, 'row1 S7 kind');
  assert(row1.indexOf('0x84 / DB1') >= 0, 'row1 area/db');
  assert(row1.indexOf('0x0004 (4)') >= 0, 'row1 S7 offset');
  assert(row1.indexOf('0x12345678 (305419896)') >= 0, 'row1 S7 value32');
  assert(row1.indexOf('Partial') >= 0, 'row1 partial quality');

  assertEq(text(doc, 'snifferPageInfo'), '1\u201310 / 23', 'page 1 info');
  assertEq(doc.getElementById('snifferPrev').disabled, true, 'prev disabled on page 1');
  assertEq(doc.getElementById('snifferNext').disabled, false, 'next enabled on page 1');

  // Next page -> 11..20.
  doc.getElementById('snifferNext').click();
  await wait(40);
  assertEq(win.snifferState.offset, 10, 'next sets offset 10');
  assertEq(rows(doc).length, 10, 'page 2 has 10 rows');
  assertEq(text(doc, 'snifferPageInfo'), '11\u201320 / 23', 'page 2 info');
  assertEq(doc.getElementById('snifferPrev').disabled, false, 'prev enabled on page 2');
  assertEq(doc.getElementById('snifferNext').disabled, false, 'next enabled on page 2');
  assert(rows(doc)[0].textContent.indexOf('110 (0x006E)') >= 0, 'page 2 starts at 110');

  // Last page -> 3 rows, next disabled.
  doc.getElementById('snifferNext').click();
  await wait(40);
  assertEq(win.snifferState.offset, 20, 'next sets offset 20');
  assertEq(rows(doc).length, 3, 'last page has 3 rows');
  assertEq(text(doc, 'snifferPageInfo'), '21\u201323 / 23', 'page 3 info');
  assertEq(doc.getElementById('snifferNext').disabled, true, 'next disabled on last page');
  assertEq(doc.getElementById('snifferPrev').disabled, false, 'prev enabled on last page');

  // Previous page goes back to 10..20.
  doc.getElementById('snifferPrev').click();
  await wait(40);
  assertEq(win.snifferState.offset, 10, 'prev sets offset 10');
  assertEq(rows(doc).length, 10, 'prev restores 10 rows');

  // Protocol filter resets offset and renders only matching rows.
  var sel = doc.getElementById('snifferProtocol');
  sel.value = '2';
  sel.dispatchEvent(new win.Event('change'));
  await wait(40);
  assertEq(win.snifferState.protocol, 2, 'filter protocol S7');
  assertEq(win.snifferState.offset, 0, 'filter resets offset');
  assertEq(rows(doc).length, 1, 'S7 filter renders 1 row');
  assertEq(text(doc, 'snifferPageInfo'), '1\u20131 / 1', 'filter pagination info');
  assertEq(doc.getElementById('snifferPrev').disabled, true, 'prev disabled with 1 result');
  assertEq(doc.getElementById('snifferNext').disabled, true, 'next disabled with 1 result');
  assert(rows(doc)[0].textContent.indexOf('S7 Read Var') >= 0, 'filtered row is S7');

  // Manual refresh reloads status and values (still GET only).
  win.__MOCK_API__['/api/net-sniffer/status'] = makeStatus(2);
  win.__MOCK_API__['/api/net-sniffer/values?protocol=2&offset=0&limit=10'] = makePage(2, 0, 10, 2);
  doc.getElementById('snifferRefresh').click();
  await wait(40);
  assertEq(rows(doc).length, 2, 'refresh re-fetches filtered values');
  assertEq(text(doc, 'snifferPageInfo'), '1\u20132 / 2', 'refresh updates pagination info');

  // Promiscuous state comes from the API (true once ETH ioctl succeeds).
  win.__MOCK_API__['/api/net-sniffer/status'] = makeStatus(2, true, true);
  doc.getElementById('snifferRefresh').click();
  await wait(40);
  assertEq(text(doc, 'snifferPromisc'), 'Yes', 'status promiscuous true');

  // Read-only values until the explicit toggle is clicked: no POST yet.
  var posts = win.__postBodies || [];
  assertEq(posts.length, 0, 'no POST before toggle');

  // Enable/disable button POSTs runtime state and reloads status.
  win.__MOCK_API__['/api/net-sniffer/status'] = makeStatus(2, false);
  win.__MOCK_API__['/api/net-sniffer/enable'] = { success: true, enabled: false };
  win.__MOCK_API__['/api/net-sniffer/values?protocol=2&offset=0&limit=10'] =
      { protocol: 2, offset: 0, limit: 10, total: 0, count: 0, values: [] };
  doc.getElementById('snifferEnable').click();
  await wait(60);
  posts = win.__postBodies || [];
  assertEq(posts.length, 1, 'toggle issues one POST');
  assertEq(posts[0].method, 'POST', 'toggle method');
  assertEq(posts[0].body, 'enabled=0', 'deactivate body');
  assertEq(text(doc, 'snifferReady'), 'No', 'status reflects stopped');
  assertEq(text(doc, 'snifferEnable'), 'Activate sniffer', 'disabled state shows activate');
  win.__MOCK_API__['/api/net-sniffer/status'] = makeStatus(2, true);
  win.__MOCK_API__['/api/net-sniffer/enable'] = { success: true, enabled: true };
  doc.getElementById('snifferEnable').click();
  await wait(60);
  posts = win.__postBodies || [];
  assertEq(posts.length, 2, 'second toggle issues POST');
  assertEq(posts[1].body, 'enabled=1', 'activate body');
  assertEq(text(doc, 'snifferEnable'), 'Deactivate sniffer', 'enabled state restored');

  // Empty result renders a visible empty state.
  win.__MOCK_API__['/api/net-sniffer/values?protocol=2&offset=0&limit=10'] =
      { protocol: 2, offset: 0, limit: 10, total: 0, count: 0, values: [] };
  win.snifferLoadValues();
  await wait(40);
  assertEq(rows(doc).length, 1, 'empty result is one placeholder row');
  assert(rows(doc)[0].textContent.indexOf('No observed values yet.') >= 0, 'empty state text');
  assertEq(doc.getElementById('snifferNext').disabled, true, 'next disabled when empty');

  // Match rule hit counters, priority reorder and Modbus/S7 field disable.
  win.__MOCK_API__['/api/net-sniffer/config'] = {
    success: true, raw_csv: false, daily_csv: true,
    rules: [
      { protocol: 2, peer: '', db: 14000, addr: 0, addr_word: false, unit_id: 0, area: 0, label: 'a', unit: '', scale: 1, bias: 0 },
      { protocol: 2, peer: '', db: 14000, addr: 2, addr_word: true, unit_id: 0, area: 132, label: 'b', unit: '', scale: 1, bias: 0 }
    ]
  };
  win.__MOCK_API__['/api/net-sniffer/hits'] = { count: 2, hits: [7, 3] };
  win.snifferLoadConfig();
  await wait(50);
  var hitRows = doc.querySelectorAll('#snifferRulesBody tr');
  assertEq(hitRows.length, 2, 'two rules for priority test');
  assertEq(hitRows[0].querySelector('.sniffer-hits').textContent, '0', 'hits start 0');
  await wait(10);
  win.snifferLoadHits();
  await wait(50);
  hitRows = doc.querySelectorAll('#snifferRulesBody tr');
  assertEq(hitRows[0].querySelector('.sniffer-hits').textContent, '7', 'hit row 0');
  assertEq(hitRows[1].querySelector('.sniffer-hits').textContent, '3', 'hit row 1');
  assertEq(hitRows[1].querySelector('[data-k="addr_word"]').value, '1', 'addr word select value');
  assertEq(hitRows[0].querySelector('[data-k="addr_unit"]'), null, 'addr_word key present');
  hitRows[0].querySelector('.sniffer-move-down').click();
  var moved = doc.querySelectorAll('#snifferRulesBody tr');
  assertEq(moved[0].querySelector('[data-k="label"]').value, 'b', 'move down reorders rule');
  assertEq(moved[1].querySelector('[data-k="label"]').value, 'a', 'moved rule at index 1');
  var modSel = moved[0].querySelector('[data-k="protocol"]');
  modSel.value = '1';
  modSel.dispatchEvent(new win.Event('change'));
  assertEq(moved[0].querySelector('[data-k="db"]').disabled, true, 'Modbus DB disabled');
  assertEq(moved[0].querySelector('[data-k="area"]').disabled, true, 'Modbus area disabled');
  assertEq(moved[0].querySelector('[data-k="addr_word"]').disabled, true, 'Modbus addr_unit disabled');
  assertEq(moved[0].querySelector('[data-k="unit_id"]').disabled, false, 'Modbus unit id enabled');
  modSel.value = '2';
  modSel.dispatchEvent(new win.Event('change'));
  assertEq(moved[0].querySelector('[data-k="db"]').disabled, false, 'S7 DB enabled');
  assertEq(moved[0].querySelector('[data-k="area"]').disabled, false, 'S7 area enabled');
  assertEq(moved[0].querySelector('[data-k="addr_word"]').disabled, false, 'S7 addr_unit enabled');
  assertEq(moved[0].querySelector('[data-k="unit_id"]').disabled, true, 'S7 unit id disabled');

  // Tabs + CSV logging toggles + match rule rows (add/remove/save).
  assertEq(doc.querySelectorAll('.sniffer-tab').length, 6, 'six tabs');
  assertEq(doc.querySelectorAll('.sniffer-panel').length, 6, 'six panels');
  win.snifferShowTab('rules');
  assert(doc.getElementById('snifferTabRules').classList.contains('active'), 'rules tab active');
  assert(!doc.getElementById('snifferTabStatus').classList.contains('active'), 'status tab hidden');
  win.__postBodies = [];
  win.__MOCK_API__['/api/net-sniffer/config'] = {
    success: true, raw_csv: true, daily_csv: false,
    raw_sample_interval_s: 60, daily_sample_interval_s: 15,
    auto_rule_new_symbols: true,
    rules: [{ protocol: 2, db: 14000, addr: 0, label: 'temp', unit: 'C', scale: 0.1, bias: 0 }]
  };
  win.snifferLoadConfig();
  await wait(50);
  assertEq(doc.getElementById('snifferAutoRuleSym').checked, true, 'auto rule flag loaded');
  assertEq(doc.getElementById('snifferRawCsv').checked, true, 'raw_csv loaded');
  assertEq(doc.getElementById('snifferDailyCsv').checked, false, 'daily_csv loaded');
  assertEq(doc.getElementById('snifferRawSampleInterval').value, '60', 'raw sample interval loaded');
  assertEq(doc.getElementById('snifferDailySampleInterval').value, '15', 'daily sample interval loaded');
  assert(doc.getElementById('snifferRawSampleInterval').title.length > 0, 'raw sample interval tooltip');
  assert(doc.getElementById('snifferDailySampleInterval').title.length > 0, 'daily sample interval tooltip');
  doc.getElementById('snifferDailySampleInterval').value = '30';
  assertEq(doc.querySelectorAll('#snifferRulesBody tr').length, 1, 'one rule row loaded');
  var label1 = doc.querySelector('#snifferRulesBody tr [data-k="label"]');
  assertEq(label1.value, 'temp', 'rule label loaded');
  doc.getElementById('snifferAddRule').click();
  assertEq(doc.querySelectorAll('#snifferRulesBody tr').length, 2, 'add rule row');
  var row2 = doc.querySelectorAll('#snifferRulesBody tr')[1];
  row2.querySelector('[data-k="protocol"]').value = '1';
  row2.querySelector('[data-k="peer"]').value = '192.168.1.33';
  row2.querySelector('[data-k="addr"]').value = '100';
  row2.querySelector('[data-k="direction"]').value = '2';
  row2.querySelector('[data-k="unit_id"]').value = '7';
  row2.querySelector('[data-k="area"]').value = '0';
  row2.querySelector('[data-k="label"]').value = 'pressure';
  row2.querySelector('[data-k="unit"]').value = 'bar';
  row2.querySelector('[data-k="scale"]').value = '2';
  row2.querySelector('[data-k="bias"]').value = '1.5';
  doc.querySelector('#snifferRulesBody tr .sniffer-remove').click();
  assertEq(doc.querySelectorAll('#snifferRulesBody tr').length, 1, 'remove rule row');
  doc.getElementById('snifferSaveRules').click();
  await wait(60);
  var cfgPosts = (win.__postBodies || []).filter(function(p) { return p.url === '/api/net-sniffer/config'; });
  assertEq(cfgPosts.length, 1, 'config save POST');
  var saved = JSON.parse(cfgPosts[0].body);
  assertEq(saved.raw_csv, true, 'saved raw_csv');
  assertEq(saved.daily_csv, false, 'saved daily_csv');
  assertEq(saved.raw_sample_interval_s, 60, 'saved raw_sample_interval_s');
  assertEq(saved.auto_rule_new_symbols, true, 'saved auto_rule_new_symbols');
  assertEq(saved.daily_sample_interval_s, 30, 'saved daily_sample_interval_s');
  assertEq(saved.rules.length, 1, 'saved rules length');
  assertEq(saved.rules[0].protocol, 1, 'saved protocol');
  assertEq(saved.rules[0].peer, '192.168.1.33', 'saved peer');
  assertEq(saved.rules[0].addr, 100, 'saved addr');
  assertEq(saved.rules[0].unit_id, 7, 'saved unit_id');
  assertEq(saved.rules[0].area, 0, 'saved area');
  assertEq(saved.rules[0].direction, 2, 'saved direction');
  assertEq(saved.rules[0].symbol, '', 'saved symbol empty');
  assertEq(saved.rules[0].db, 0, 'saved Modbus db normalized');
  assertEq(saved.rules[0].addr_word, false, 'saved Modbus addr_word normalized');
  assertEq(saved.enabled, true, 'saved enabled');
  assert(Array.isArray(saved.symbols), 'saved symbols array');
  assertEq(saved.rules[0].label, 'pressure', 'saved label');
  assertEq(saved.rules[0].unit, 'bar', 'saved unit');
  assertEq(saved.rules[0].scale, 2, 'saved scale');
  assertEq(saved.rules[0].bias, 1.5, 'saved bias');

  // Backup export and load-from-file parsing (wrapped / raw / invalid).
  assert(doc.getElementById('snifferBackupCfg'), 'backup button present');
  assert(doc.getElementById('snifferLoadCfg'), 'load button present');
  assert(doc.getElementById('snifferLoadFile').type === 'file', 'hidden file input');
  var exported = JSON.parse(win.snifferExportConfig());
  assert(exported.sniffer && Array.isArray(exported.sniffer.rules), 'export has sniffer.rules');
  var parsedWrap = win.snifferParseConfigText(JSON.stringify({ sniffer: {
    enabled: false, raw_csv: true, daily_csv: false,
    rules: [{ protocol: 2, peer: '192.168.1.33', db: 14000, addr: 2, addr_word: true, unit_id: 3, area: 132,
              label: 'temp', unit: 'C', scale: 0.1, bias: 0 }]
  } }));
  assert(parsedWrap.ok, 'parse wrapped ok');
  assertEq(parsedWrap.cfg.enabled, false, 'parse wrapped enabled');
  assertEq(parsedWrap.cfg.raw_csv, true, 'parse wrapped raw_csv');
  assertEq(parsedWrap.cfg.daily_csv, false, 'parse wrapped daily_csv');
  assertEq(parsedWrap.cfg.rules.length, 1, 'parse wrapped rules');
  assertEq(parsedWrap.cfg.rules[0].peer, '192.168.1.33', 'parse wrapped peer');
  assertEq(parsedWrap.cfg.rules[0].unit_id, 0, 'parse wrapped S7 unit_id normalized');
  assertEq(parsedWrap.cfg.rules[0].addr_word, true, 'parse wrapped addr_word');
  assertEq(parsedWrap.cfg.rules[0].area, 132, 'parse wrapped area');
  assertEq(parsedWrap.cfg.rules[0].label, 'temp', 'parse wrapped rule label');
  assertEq(parsedWrap.cfg.rules[0].scale, 0.1, 'parse wrapped rule scale');
  var parsedFlat = win.snifferParseConfigText(JSON.stringify({ raw_csv: false, daily_csv: true, rules: [] }));
  assert(parsedFlat.ok && parsedFlat.cfg.rules.length === 0, 'parse flat empty rules');
  var badJson = win.snifferParseConfigText('not json');
  assertEq(badJson.ok, false, 'invalid json rejected');
  assertEq(badJson.reason, 'json', 'invalid json reason');
  var badProto = win.snifferParseConfigText(JSON.stringify({ rules: [{ protocol: 9, label: 'x' }] }));
  assertEq(badProto.ok, false, 'invalid protocol rejected');
  assertEq(badProto.reason, 'protocol', 'invalid protocol reason');
  var badLabel = win.snifferParseConfigText(JSON.stringify({ rules: [{ protocol: 2, label: '' }] }));
  assertEq(badLabel.reason, 'label', 'empty label reason');
  var badPeer = win.snifferParseConfigText(JSON.stringify({ rules: [{ protocol: 2, label: 'x', peer: '999.1.1.1' }] }));
  assertEq(badPeer.reason, 'peer', 'invalid peer reason');
  var badUnit = win.snifferParseConfigText(JSON.stringify({ rules: [{ protocol: 2, label: 'x', unit_id: 300 }] }));
  assertEq(badUnit.reason, 'unit_id', 'invalid unit reason');
  var badArea = win.snifferParseConfigText(JSON.stringify({ rules: [{ protocol: 2, label: 'x', area: 1 }] }));
  assertEq(badArea.reason, 'area', 'invalid area reason');
  var many32 = [];
  for (var ri = 0; ri < 32; ++ri) many32.push({ protocol: 2, db: 14000, addr: ri, label: 'r' + ri, unit: 'C', scale: 0.1, bias: 0 });
  var parsed32 = win.snifferParseConfigText(JSON.stringify({ rules: many32 }));
  assert(parsed32.ok && parsed32.cfg.rules.length === 32, '32 rules accepted');
  var many33 = many32.concat([{ protocol: 2, db: 14000, addr: 32, label: 'r32' }]);
  var over32 = win.snifferParseConfigText(JSON.stringify({ rules: many33 }));
  assertEq(over32.ok, false, '33 rules rejected');
  assertEq(over32.reason, 'too_many', '33 rules reason');
  assertEq(doc.querySelectorAll('#snifferRulesBody tr').length <= 32, true, 'rule row table bounds');

  // Symbol dictionary: JSON/CSV parse, tooltips, auto-fill rule and values label.
  var symJson = win.snifferParseSymbolsText(JSON.stringify([
    { protocol: 2, db: 14000, addr: 2, addr_word: true, unit_id: 0, area: 132, type: 7,
      name: 'temp', unit: 'C', scale: 1, bias: 0, comment: 'forno' }
  ]));
  assert(symJson.ok && symJson.symbols.length === 1, 'symbols JSON parsed');
  assertEq(symJson.symbols[0].type, 7, 'symbol REAL type');
  assertEq(symJson.symbols[0].addr_word, true, 'symbol word offset');
  var symCsv = win.snifferParseSymbolsText(
    'protocol,db,addr,addr_word,unit_id,area,type,name,unit,scale,bias,comment\n' +
    '1,0,100,0,7,0,INT16,pressure,bar,0.01,0,line');
  assert(symCsv.ok && symCsv.symbols.length === 1, 'symbols CSV parsed');
  assertEq(symCsv.symbols[0].protocol, 1, 'CSV symbol protocol');
  assertEq(symCsv.symbols[0].type, 3, 'CSV symbol INT16 type');
  assertEq(symCsv.symbols[0].unit_id, 7, 'CSV symbol unit');
  var badSym = win.snifferParseSymbolsText(JSON.stringify([{ protocol: 9, name: 'x' }]));
  assertEq(badSym.ok, false, 'bad symbol protocol rejected');
  assertEq(badSym.reason, 'symbol', 'bad symbol reason');
  win.snifferSetSymbols(symJson.symbols);
  var symRow = doc.querySelector('#snifferSymbolsBody tr');
  assert(symRow, 'symbol row rendered');
  assert(symRow.querySelector('[data-k="name"]').title.length > 0, 'symbol name tooltip');
  assert(symRow.querySelector('[data-k="type"]').title.length > 0, 'symbol type tooltip');
  assertEq(symRow.querySelector('[data-k="db"]').disabled, false, 'S7 symbol DB enabled');
  assertEq(symRow.querySelector('[data-k="unit_id"]').disabled, true, 'S7 symbol unit disabled');
  var ruleCountBefore = doc.querySelectorAll('#snifferRulesBody tr').length;
  symRow.querySelector('.sniffer-sym-to-rule').click();
  assertEq(doc.querySelectorAll('#snifferRulesBody tr').length, ruleCountBefore + 1, 'symbol creates rule row');
  var newRule = doc.querySelectorAll('#snifferRulesBody tr')[ruleCountBefore];
  assertEq(newRule.querySelector('[data-k="symbol"]').value, 'temp', 'rule symbol reference');
  assertEq(newRule.querySelector('[data-k="direction"]').value, '0', 'rule direction any');
  assertEq(newRule.querySelector('[data-k="label"]').value, 'temp', 'rule label from symbol');
  assertEq(newRule.querySelector('[data-k="db"]').value, '14000', 'rule DB from symbol');
  assertEq(newRule.querySelector('[data-k="addr"]').value, '2', 'rule addr from symbol');
  assertEq(newRule.querySelector('[data-k="addr_word"]').value, '1', 'rule word from symbol');
  assertEq(newRule.querySelector('[data-k="area"]').value, '132', 'rule area from symbol');
  assert(win.snifferValueText({ p: 2, dl: 4, v32: 1094713344, v: 0, sym: 'temp', su: 'C', sv: 14.5 }).indexOf('temp: 14.5 C') >= 0,
      'values text resolves symbol');

  // Direction/symbol fields in rule config + symbol log flag + endpoints + flows.
  var cfg2 = win.snifferParseConfigText(JSON.stringify({ rules: [], symbols: [], endpoints: [
    { ip: '192.168.1.33', role: 1, name: 'PLC1', mac: '' },
    { ip: '192.168.1.20', role: 2, name: 'HMI1', mac: 'AA:BB:CC:DD:EE:FF' }
  ] }));
  assert(cfg2.ok && cfg2.cfg.endpoints.length === 2, 'endpoints parsed');
  var badEp = win.snifferParseConfigText(JSON.stringify({ rules: [], endpoints: [{ ip: '999.1.1.1', role: 1, name: 'x' }] }));
  assertEq(badEp.ok, false, 'invalid endpoint rejected');
  win.snifferSetEndpoints(cfg2.cfg.endpoints);
  assertEq(doc.querySelectorAll('#snifferEndpointsBody tr').length, 2, 'endpoint rows rendered');
  assert(doc.querySelector('#snifferEndpointsBody [data-k="ip"]').title.length > 0, 'endpoint tooltip');
  assertEq(win.snifferCollectEndpoints().length, 2, 'endpoints collected');
  var symCsvLog = win.snifferParseSymbolsText(
    'protocol,db,addr,addr_word,unit_id,area,type,name,unit,scale,bias,comment,log\n' +
    '2,14000,2,1,0,132,7,temp,C,1,0,forno,1');
  assert(symCsvLog.ok && symCsvLog.symbols[0].log_daily === true, 'CSV log_daily parsed');
  // Reset asks customConfirm and POSTs /api/net-sniffer/reset.
  win.__MOCK_API__['/api/net-sniffer/reset'] = { success: true };
  win.__MOCK_API__['/api/net-sniffer/status'] = makeStatus(2);
  doc.getElementById('snifferReset').click();
  await wait(80);
  assert(doc.getElementById('snifferStatusMsg').textContent.length > 0, 'reset result message');

  var flowValUrl = '/api/net-sniffer/values?protocol=1&offset=0&limit=10&client=192.168.1.20&server=192.168.1.33';
  win.__MOCK_API__[flowValUrl] = makePage(1, 0, 10, 1);
  win.__MOCK_API__['/api/net-sniffer/flows'] = { count: 1, flows: [
    { ci: '192.168.1.20', cp: 51000, si: '192.168.1.33', sp: 502, p: 1, g: 5,
      fr: 12, by: 3440, rq: 6, rs: 6, f0: 1000, l1: 5000, cn: 'HMI1', sn: 'PLC1', cr: 'HMI', sr: 'PLC' }
  ] };
  win.snifferLoadFlows();
  await wait(60);
  var flowRow = doc.querySelector('#snifferFlowsBody tr');
  assert(flowRow && flowRow.textContent.indexOf('HMI1:51000') >= 0, 'flow client rendered');
  assert(flowRow.textContent.indexOf('PLC1:502') >= 0, 'flow server rendered');
  assert(flowRow.textContent.indexOf('Modbus TCP \u2192 TLS/encrypted') >= 0, 'flow protocol guess arrow rendered');
  flowRow.click();
  await wait(60);
  assertEq(win.snifferState.flowClient, '192.168.1.20', 'flow client filter');
  assertEq(win.snifferState.flowServer, '192.168.1.33', 'flow server filter');
  assertEq(doc.getElementById('snifferFlowFilter').style.display, '', 'flow filter shown');
  assertEq(doc.getElementById('snifferTabValues').classList.contains('active'), true, 'flow click opens values');
  win.__MOCK_API__['/api/net-sniffer/values?protocol=0&offset=0&limit=10'] = makePage(0, 0, 10, 23);
  doc.getElementById('snifferClearFlow').click();
  await wait(60);
  assertEq(win.snifferState.flowClient, '', 'clear flow client');
  assertEq(doc.getElementById('snifferFlowFilter').style.display, 'none', 'flow filter hidden');
  win.__MOCK_API__['/api/net-sniffer/learn'] = { symbols: [
    { protocol: 2, db: 14000, addr: 6, addr_word: true, unit_id: 0, area: 132, type: 7,
      name: 'learned.temp', unit: 'C', scale: 0.1, bias: 0, comment: '', log_daily: false }
  ] };
  var symCountBefore = doc.querySelectorAll('#snifferSymbolsBody tr').length;
  win.snifferLearnFromDevices();
  await wait(60);
  assertEq(doc.querySelectorAll('#snifferSymbolsBody tr').length, symCountBefore + 1, 'learned symbol appended');
  var learnedRow = doc.querySelectorAll('#snifferSymbolsBody tr')[symCountBefore];
  assertEq(learnedRow.querySelector('[data-k="name"]').value, 'learned.temp', 'learned name');
  assertEq(learnedRow.querySelector('[data-k="addr_word"]').value, '1', 'learned S7 word flag');
  assert(learnedRow.querySelector('[data-k="log_daily"]').title.length > 0, 'symbol log tooltip');
  win.snifferRulesFromAllSymbols();
  var lastRule = doc.querySelectorAll('#snifferRulesBody tr')[doc.querySelectorAll('#snifferRulesBody tr').length - 1];
  assertEq(lastRule.querySelector('[data-k="symbol"]').value, 'learned.temp', 'rules-for-all symbol ref');
  assert(lastRule.querySelector('[data-k="direction"]'), 'direction select present');

  // Bulk daily buttons and Rules-for-observed prefill.
  var symCbs = doc.querySelectorAll('#snifferSymbolsBody input[data-k="log_daily"]');
  assert(symCbs.length > 0, 'symbols rendered for bulk daily');
  for (var di = 0; di < symCbs.length; ++di) symCbs[di].checked = false;
  win.snifferToggleAllDaily(true);
  var onCount = doc.querySelectorAll('#snifferSymbolsBody input[data-k="log_daily"]:checked').length;
  assertEq(onCount, symCbs.length, 'Daily all ON checks all symbols');
  assert(text(doc, 'snifferSymDailyCount').indexOf('/' + String(symCbs.length)) >= 0, 'daily symbol count rendered');
  win.snifferToggleAllDaily(false);
  assertEq(doc.querySelectorAll('#snifferSymbolsBody input[data-k="log_daily"]:checked').length, 0, 'Daily all OFF clears');
  var rulesBefore = doc.querySelectorAll('#snifferRulesBody tr').length;
  win.snifferAddRuleFromValue({ p: 2, ip: '10.10.10.2', db: 1, o: 6, u: 0, a: 132, sym: 'S7 Sim.Word 3', su: 'C' });
  assertEq(doc.querySelectorAll('#snifferRulesBody tr').length, rulesBefore + 1, '+rule adds prefilled rule row');
  assert(doc.getElementById('snifferTabRules').classList.contains('active'), '+rule switches to rules tab');

  // i18n parity on the real asset: every data-i18n/t() key exists in EN and PT.
  var asset = fs.readFileSync(ASSET, 'utf8');
  function dict(src) {
    var o = {}, m, re = /"([^"]+)":\s*"((?:[^"\\]|\\.)*)"/g;
    while ((m = re.exec(src))) o[m[1]] = m[2];
    return o;
  }
  var en = dict(fs.readFileSync(EN_UI, 'utf8'));
  var pt = dict(fs.readFileSync(PT_UI, 'utf8'));
  var keys = {}, mm, re2 = /data-i18n(?:-title)?='([^']+)'/g;
  while ((mm = re2.exec(asset))) keys[mm[1]] = 1;
  re2 = /snifferT\('([^']+)'/g;
  while ((mm = re2.exec(asset))) keys[mm[1]] = 1;
  var allowSame = {
    snifferProtoModbus: 1, snifferProtoS7: 1, snifferQualityOk: 1,
    snifferKindS7Setup: 1, snifferKindS7Read: 1, snifferKindS7Write: 1,
    snifferBtnSymDailyOn: 1, snifferBtnSymDailyOff: 1, snifferIntervalDue: 1,
    snifferGuessHttp: 1, snifferGuessSsh: 1, snifferGuessOpcUa: 1, snifferGuessEnip: 1,
    snifferGuessDnp3: 1, snifferGuessIec104: 1, snifferGuessMc: 1, snifferGuessSmb: 1,
    snifferGuessMqtt: 1, snifferGuessTelnet: 1, snifferGuessFtp: 1, snifferGuessSmtp: 1,
    snifferGuessUsbip: 1
  };
  var names = Object.keys(keys).sort();
  var missing = 0;
  var identical = 0;
  for (var i = 0; i < names.length; ++i) {
    var k = names[i];
    if (!(k in en) || !(k in pt)) {
      console.log('  FAIL: i18n key missing:', k);
      missing++;
    } else if (en[k] === pt[k] && !allowSame[k]) {
      console.log('  FAIL: i18n key identical EN==PT:', k);
      identical++;
    }
  }
  assert(missing === 0, 'all ' + names.length + ' net-sniffer i18n keys exist in EN+PT');
  assert(identical === 0, 'all non-technical keys are translated EN!=PT');

  env.dom.window.close();
  console.log('\nResults: ' + passed + '/' + (passed + failed) + ' passed, ' + failed + ' failed\n');
  if (failed > 0) process.exit(1);
})().catch(function (e) {
  console.log('  FAIL: unhandled:', e && e.stack ? e.stack : e);
  process.exit(1);
});
