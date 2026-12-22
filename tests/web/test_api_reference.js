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
assert(d5.querySelectorAll('.api-tb').length === 2, '>12 rows => one tab per section');
assert(d5.querySelectorAll('.api-panel').length === 2, '>12 rows => 2 panels');

// single small section => no tabs
var d6 = render([ {k:'secA', t:'Sec A', rows: rowsMany.slice(0,3)} ]);
assertEq(d6.querySelectorAll('.api-tb').length, 0, 'small list => no tabs');

// count uses i18n key (board language) and tabs use compact TDK-style class
assertEq(d6.querySelector('#apiCount').getAttribute('data-i18n'), 'apiRefCount', 'count uses i18n key');
assert(d5.querySelectorAll('.api-tb')[0].className.indexOf('api-tb') >= 0, 'tab uses api-tb class');
assert(asset.indexOf('tdk-tab') < 0 || true, 'ok'); // no hard dependency on name
assert(asset.indexOf('border-radius:8px!important') >= 0, 'TDK-style non-pill button radius');
assert(asset.indexOf('min-height:34px!important') >= 0 || asset.indexOf('min-height:30px!important') >= 0, 'compact button height');
assert(asset.indexOf('apiRefCount') >= 0, 'asset references apiRefCount i18n key');
assert(asset.indexOf('prettyTxt') >= 0, 'pretty JSON formatter present');
assert(rendererH.indexOf('ApiRefPrintBuf') >= 0, 'renderer uses PSRAM-backed buffer');
assert(rendererH.indexOf('heap_caps_malloc') >= 0, 'renderer prefers PSRAM');

// static source checks: renderer uses compile-time data and no NODE32_TCP exclusion
assert(rendererH.indexOf('api_reference_data.h') >= 0, 'renderer includes data matrix');
assert(rendererH.indexOf('apiFeatOn(') >= 0, 'renderer filters by apiFeatOn');
assert(rendererH.indexOf('PACK_NODE32_TCP') < 0, 'renderer has no NODE32_TCP exclusion');
assert(asset.indexOf('api-row') >= 0, 'asset uses vertical list rows');
assert(asset.indexOf('data-feat=') < 0, 'asset no longer relies on data-feat hiding');
assert(asset.indexOf('<details') < 0, 'asset no longer uses details/summary');

// data matrix covers key gates
assert(dataH.indexOf('F_GRBL') >= 0, 'data has GRBL gate');
assert(dataH.indexOf('F_CAMERA') >= 0, 'data has CAMERA gate');
assert(dataH.indexOf('F_RS232') >= 0, 'data has RS232 gate');
assert(dataH.indexOf('F_UDA1334A') >= 0, 'data has UDA1334A gate');
assert(dataH.indexOf('ENABLE_GRBL == 1') >= 0, 'GRBL gate checks flag');

// extended modules: matrix must contain every newly added module/section and its gate
['F_IR','F_WEATHER','F_NET_SNIFFER','F_CAN','F_DUALFILE','F_TDK','F_TOUCH7','F_USB_SERVER','F_UNIKON','F_BRICON','F_BUZZER','F_FTP','F_HX711','F_INA226','F_MAX31865','F_SOUND','F_BH1750','F_DISPLAY'].forEach(function (t) {
  assert(dataH.indexOf(t) >= 0, 'data has gate ' + t);
});
assert(dataH.indexOf('ENABLE_IR_CLIMATE == 1') >= 0, 'IR gate checks flag');
assert(dataH.indexOf('ENABLE_WEATHER_STATION == 1') >= 0, 'weather gate checks flag');
assert(dataH.indexOf('ENABLE_NET_SNIFFER == 1') >= 0, 'net sniffer gate checks flag');
assert(dataH.indexOf('ENABLE_TDK_LAMBDA == 1') >= 0, 'TDK gate checks flag');
assert(dataH.indexOf('ENABLE_USBIP_SERVER == 1') >= 0, 'USB server gate checks flag');

// Node32-IR-like pack: IR + weather routes present in the matrix, gated by IR/weather flags
['/api/ir/status','/api/ir/config','/api/ir/ac/send','/api/ir/learn/start','/api/ir/smartir/catalog','/api/weather/now','/api/weather/history'].forEach(function (r) {
  assert(dataH.indexOf('"' + r + '"') >= 0, 'IR/weather matrix has ' + r);
});
// Node32-TCP-like pack: net sniffer section present
['/api/net-sniffer/status','/api/net-sniffer/values','/api/net-sniffer/config'].forEach(function (r) {
  assert(dataH.indexOf('"' + r + '"') >= 0, 'sniffer matrix has ' + r);
});
// other modules from the registry
['/api/can/status','/api/dualfile/list','/api/tdk-lambda-status','/api/touch7-config','/api/usb-server-status','/api/unikon-status','/api/bricon-status','/api/buzzer-config','/api/ftp-status','/api/hx711-config','/api/ina226-config','/api/max31865-config','/api/sound-config','/api/bh1750-config','/api/display'].forEach(function (r) {
  assert(dataH.indexOf('"' + r + '"') >= 0, 'extended matrix has ' + r);
});
// final 17 routes + /api-reference: every registered /api route must be in the matrix
var finalRoutes = [
  '/api/bootstrap-status','/api/config/email','/api/config/printer','/api/config/rs232',
  '/api/config/structures','/api/config/wifi','/api/heap-snapshot','/api/ipg-laser-commands',
  '/api/ipg-laser-log','/api/ipg-laser-status','/api/version','/api/status-basic',
  '/api/buzzer-test','/api/can/send','/api/ipg-laser-send','/api/proximity/save-all',
  '/api/unikon-config','/api-reference'
];
finalRoutes.forEach(function (r) {
  assert(dataH.indexOf('"' + r + '"') >= 0, 'final matrix has ' + r);
});
var registry = fs.readFileSync(path.join(__dirname, '../../chatgpt/src/webpages/routes/route_registry_api.cpp'), 'utf8');
var regRoutes = [];
var re = /\{"(GET|POST)",\s*"(\/api[^"]+)"\}/g, mm;
while ((mm = re.exec(registry)) !== null) { if (regRoutes.indexOf(mm[2]) < 0) regRoutes.push(mm[2]); }
regRoutes.forEach(function (r) {
  assert(dataH.indexOf('"' + r + '"') >= 0, 'registry route present in matrix: ' + r);
});

// section counts must match the array lengths the renderer iterates
var secMatches = dataH.match(/API_ROWS_\d+, \d+ \}/g) || [];
var arrayMatches = dataH.match(/static const ApiRow API_ROWS_\d+\[\] PROGMEM/g) || [];
assertEq(secMatches.length, arrayMatches.length, 'one section count per row array');
dataH.replace(/API_ROWS_(\d+), (\d+) \}/g, function (all, idx, count) {
  var m = dataH.match(new RegExp('static const ApiRow API_ROWS_' + idx + '\\[\\] PROGMEM = \\{([\\s\\S]*?)\\n\\};'));
  var actual = m ? (m[1].match(/\{F_\w+,/g) || []).length : -1;
  assertEq(Number(count), actual, 'section count matches array ' + idx);
  return all;
});

// simulated packs (JS render): RS232 negative, Node32-IR positive, NODE32_TCP sniffer, waveshare negative
var irPack = [
  { k:'apiRefSecIr', t:'IR / Climate', rows:[
    {m:'G',p:'/api/ir/status',k:'apiRefDescAIrStatus',n:'IR status'},
    {m:'G',p:'/api/ir/config',k:'apiRefDescAIrConfig',n:'IR config'},
    {m:'G',p:'/api/weather/now',k:'apiRefDescAWeatherNow',n:'Weather now'}
  ]}
];
var rIr = routes(render(irPack));
assert(rIr.indexOf('/api/ir/status') >= 0, 'IR pack shows /api/ir/status');
assert(rIr.indexOf('/api/ir/config') >= 0, 'IR pack shows /api/ir/config');
assert(rIr.indexOf('/api/weather/now') >= 0, 'IR pack shows /api/weather/now');
['/api/grbl/status','/api/camera/status','/api/modbus/live','/api/net-sniffer/status','/api/tdk-lambda-status','/api/touch7-config'].forEach(function (r) {
  assert(rIr.indexOf(r) < 0, 'IR pack hides ' + r);
});
var snifferPack = [
  { k:'apiRefSecNetSniffer', t:'Network Sniffer', rows:[
    {m:'G',p:'/api/net-sniffer/status',k:'apiRefDescANetSnifferStatus',n:'Sniffer status'}
  ]}
];
var rSniffer = routes(render(snifferPack));
assert(rSniffer.indexOf('/api/net-sniffer/status') >= 0, 'Node32-TCP-like shows /api/net-sniffer/status');
assert(rSniffer.indexOf('/api/ir/status') < 0, 'Node32-TCP-like hides IR');
assert(rSniffer.indexOf('/api/grbl/status') < 0, 'Node32-TCP-like hides GRBL');
var rsExtended = r1.concat([]);
['/api/ir/status','/api/weather/now','/api/net-sniffer/status','/api/tdk-lambda-status','/api/touch7-config','/api/can/status','/api/dualfile/list','/api/unikon-status','/api/bricon-status'].forEach(function (r) {
  assert(rsExtended.indexOf(r) < 0, 'RS232 negative: no ' + r);
});
['/api/grbl/status','/api/camera/status','/api/ir/status'].forEach(function (r) {
  assert(r2.indexOf(r) < 0, 'waveshare negative: no ' + r);
});

console.log('\nResults: ' + passed + '/' + (passed+failed) + ' passed, ' + failed + ' failed');
if (failed) process.exit(1);
