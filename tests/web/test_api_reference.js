var fs = require('fs');
var path = require('path');
var jsdom = require('jsdom');
var { JSDOM } = jsdom;

var passed = 0, failed = 0;
function assert(c, m) { if (c) passed++; else { console.log('  FAIL:', m); failed++; } }
function assertEq(a, e, m) { if (a === e) passed++; else { console.log('  FAIL:', m, 'exp:', JSON.stringify(e), 'got:', JSON.stringify(a)); failed++; } }

var asset = fs.readFileSync(path.join(__dirname, '../../chatgpt/src/webpages/assets/page_api_reference_asset.h'), 'utf8');
var dataH = fs.readFileSync(path.join(__dirname, '../../chatgpt/src/webpages/renderers/api_reference_data.h'), 'utf8');
var rendererH = fs.readFileSync(path.join(__dirname, '../../chatgpt/src/webpages/renderers/api_reference_renderer.h'), 'utf8');

// Extract the HTML fragment from the raw literal.
var m = asset.match(/R"rawliteral\(([\s\S]*)\)rawliteral"/);
if (!m) { console.log('FAIL: cannot extract asset'); process.exit(1); }
var fragment = m[1];

function render(ar) {
  var html = '<!DOCTYPE html><html><head><meta charset="UTF-8"></head><body>' +
    '<script>window._AR=' + JSON.stringify(ar) + ';</script>' + fragment + '</body></html>';
  var dom = new JSDOM(html, { runScripts: 'dangerously', url: 'http://localhost/api-reference' });
  return dom.window.document;
}

function routes(doc) {
  return Array.from(doc.querySelectorAll('.api-route')).map(function (a) { return a.textContent.trim(); });
}
function names(doc) {
  return Array.from(doc.querySelectorAll('.api-name')).map(function (n) { return n.textContent.trim(); });
}

console.log('\n=== API Reference (pack-filtered) ===\n');

// RS232 pack: no grbl, no camera, no modbus, no uda1334a, no proximity.
// It DOES have rs232, sensors (AHT20 disabled in pack but sensors section is gate-based;
// pack_rs232 disables all sensors + proximity + modbus + grbl + camera + uda1334a).
var rs232 = [
  { k: 'apiRefSecStatus', t: 'Status & Monitor', rows: [
    { m: 'G', p: '/api/status', k: 'apiRefDescAStatus', n: 'System state' },
    { m: 'P', p: '/api/monitor-open', k: 'apiRefDescAMonitorOpen', n: 'Opens monitor' }
  ]},
  { k: 'apiRefSecRs232', t: 'RS232', rows: [
    { m: 'G', p: '/api/rs232-status', k: 'apiRefDescARs232Status', n: 'RS232 port state' },
    { m: 'P', p: '/api/test-rs232', k: 'apiRefDescATestRs232', n: 'Sends test' }
  ]}
];
var d1 = render(rs232);
var r1 = routes(d1);
assert(r1.indexOf('/api/status') >= 0, 'rs232 shows /api/status');
assert(r1.indexOf('/api/rs232-status') >= 0, 'rs232 shows /api/rs232-status');
assert(r1.indexOf('/api/grbl/status') < 0, 'rs232 does NOT show /api/grbl/status');
assert(r1.indexOf('/api/camera/status') < 0, 'rs232 does NOT show /api/camera/status');
assert(r1.indexOf('/api/modbus/live') < 0, 'rs232 does NOT show /api/modbus/live');
assert(r1.indexOf('/api/radio/status') < 0, 'rs232 does NOT show /api/radio/status');
assert(r1.indexOf('/api/proximity') < 0, 'rs232 does NOT show /api/proximity');
assertEq(d1.querySelectorAll('.api-row').length, 4, 'rs232 row count matches injected rows');

// every row has name + link
var rows = d1.querySelectorAll('.api-row');
for (var i = 0; i < rows.length; i++) {
  assert(rows[i].querySelector('.api-name').textContent.trim().length > 0, 'row has name');
  var a = rows[i].querySelector('.api-route');
  assert(a && a.textContent.indexOf('/api/') === 0 || a && a.textContent.indexOf('/cam/') === 0, 'row has route link');
}

// Waveshare-like: has proximity + modbus + sdcard, no grbl/camera/radio
var waveshare = [
  { k: 'apiRefSecStatus', t: 'Status & Monitor', rows: [
    { m: 'G', p: '/api/status', k: 'apiRefDescAStatus', n: 'System state' }
  ]},
  { k: 'apiRefSecProximity', t: 'Proximity', rows: [
    { m: 'G', p: '/api/proximity', k: 'apiRefDescAProximity', n: 'Counter state' },
    { m: 'P', p: '/api/proximity/reset-all', k: 'apiRefDescAProximityResetAll', n: 'Reset all' }
  ]},
  { k: 'apiRefSecModbus', t: 'Modbus', rows: [
    { m: 'G', p: '/api/modbus/live', k: 'apiRefDescAModbusLive', n: 'Live values' }
  ]}
];
var d2 = render(waveshare);
var r2 = routes(d2);
assert(r2.indexOf('/api/proximity') >= 0, 'waveshare shows proximity');
assert(r2.indexOf('/api/modbus/live') >= 0, 'waveshare shows modbus');
assert(r2.indexOf('/api/grbl/status') < 0, 'waveshare does NOT show grbl');
assert(r2.indexOf('/api/camera/status') < 0, 'waveshare does NOT show camera');

// P4 CNC-like: has grbl, no radio
var cnc = [
  { k: 'apiRefSecGrbl', t: 'GRBL G-Code Sender', rows: [
    { m: 'G', p: '/api/grbl/status', k: 'apiRefDescAGrblStatus', n: 'GRBL state' },
    { m: 'P', p: '/api/grbl/stream', k: 'apiRefDescAGrblStream', n: 'Starts streaming' }
  ]}
];
var d3 = render(cnc);
var r3 = routes(d3);
assert(r3.indexOf('/api/grbl/status') >= 0, 'cnc shows grbl');
assert(r3.indexOf('/api/radio/status') < 0, 'cnc does NOT show radio');

// Radio-like: has radio/uda1334a, no grbl/camera/modbus
var radio = [
  { k: 'apiRefSecStatus', t: 'Status & Monitor', rows: [
    { m: 'G', p: '/api/status', k: 'apiRefDescAStatus', n: 'System state' }
  ]},
  { k: 'apiRefSecAudio', t: 'Audio / Radio', rows: [
    { m: 'G', p: '/api/radio/status', k: 'apiRefDescARadioStatus', n: 'Playback state' },
    { m: 'P', p: '/api/radio/stop', k: 'apiRefDescARadioStop', n: 'Stop playback' }
  ]}
];
var dRadio = render(radio);
var rRadio = routes(dRadio);
assert(rRadio.indexOf('/api/radio/status') >= 0, 'radio shows /api/radio/status');
assert(rRadio.indexOf('/api/radio/stop') >= 0, 'radio shows /api/radio/stop');
assert(rRadio.indexOf('/api/grbl/status') < 0, 'radio does NOT show grbl');
assert(rRadio.indexOf('/api/camera/status') < 0, 'radio does NOT show camera');
assert(rRadio.indexOf('/api/modbus/live') < 0, 'radio does NOT show modbus');

// Empty pack: no APIs
var d4 = render([]);
assertEq(d4.querySelectorAll('.api-row').length, 0, 'empty renders no rows');

// >12 rows => tabs rendered
var many = [];
var rowsMany = [];
for (var i = 0; i < 7; i++) rowsMany.push({m:'G', p:'/api/x'+i, k:'k'+i, n:'X'+i});
var rowsMany2 = [];
for (var j = 0; j < 7; j++) rowsMany2.push({m:'P', p:'/api/y'+j, k:'ky'+j, n:'Y'+j});
many.push({k:'secA', t:'Sec A', rows: rowsMany});
many.push({k:'secB', t:'Sec B', rows: rowsMany2});
var d5 = render(many);
assert(d5.querySelectorAll('.api-tab').length === 2, '>12 rows + 2 sections => 2 tabs');
assert(d5.querySelectorAll('.api-panel').length === 2, '>12 rows => 2 panels');

// single small section => no tabs
var d6 = render([ {k:'secA', t:'Sec A', rows: rowsMany.slice(0,3)} ]);
assertEq(d6.querySelectorAll('.api-tab').length, 0, 'small list => no tabs');

// static source checks: renderer uses compile-time data and no P4_MODBUS exclusion
assert(rendererH.indexOf('api_reference_data.h') >= 0, 'renderer includes data matrix');
assert(rendererH.indexOf('apiFeatOn(') >= 0, 'renderer filters by apiFeatOn');
assert(rendererH.indexOf('PACK_P4_MODBUS') < 0, 'renderer has no P4_MODBUS exclusion');
assert(asset.indexOf('api-row') >= 0, 'asset uses vertical list rows');
assert(asset.indexOf('data-feat=') < 0, 'asset no longer relies on data-feat hiding');
assert(asset.indexOf('<details') < 0, 'asset no longer uses details/summary');

// data matrix covers key gates
assert(dataH.indexOf('F_GRBL') >= 0, 'data has GRBL gate');
assert(dataH.indexOf('F_CAMERA') >= 0, 'data has CAMERA gate');
assert(dataH.indexOf('F_RS232') >= 0, 'data has RS232 gate');
assert(dataH.indexOf('F_UDA1334A') >= 0, 'data has UDA1334A gate');
assert(dataH.indexOf('ENABLE_GRBL == 1') >= 0, 'GRBL gate checks flag');

console.log('\nResults: ' + passed + '/' + (passed+failed) + ' passed, ' + failed + ' failed');
if (failed) process.exit(1);
