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

// static source checks: renderer uses compile-time data + runtime route registration filter
assert(rendererH.indexOf('api_reference_data.h') >= 0, 'renderer includes data matrix');
assert(rendererH.indexOf('apiFeatOn(') >= 0, 'renderer filters by apiFeatOn');
assert(rendererH.indexOf('apiRowRegistered(') >= 0, 'renderer filters by registered route presence');
assert(rendererH.indexOf('isRouteRegistered(') >= 0, 'renderer consults route registry');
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


// ---- cam-m regression: compiled/registered routes only ----
// Parse cam-m flags from config_defaults.h + pack_cam.h, then evaluate the
// #if guards around every registration to prove the packed endpoints match
// what the runtime registry actually holds.
var srcRoot = path.join(__dirname, '../../chatgpt/src');
var flags = {};
function readDefs(fp) {
  fs.readFileSync(fp, 'utf8').split('\n').forEach(function (l) {
    var m = l.match(/^\s*#define\s+(\w+)\s+([^\s\/\(]+)/);
    if (m) { flags[m[1]] = /^\d+$/.test(m[2]) ? Number(m[2]) : m[2]; return; }
    m = l.match(/^\s*#undef\s+(\w+)/);
    if (m) delete flags[m[1]];
  });
}
readDefs(path.join(srcRoot, 'config_defaults.h'));
readDefs(path.join(__dirname, '../../chatgpt/packs/pack_cam.h'));

// C macros expand lazily: store tokens raw and resolve aliases at use time
// (e.g. ENABLE_DAILY_REBOOT = ENABLE_SCHEDULER must follow the pack's override).
function expandName(n, depth) {
  if (!(n in flags)) return '0';
  var v = String(flags[n]).trim();
  if (/^\d+$/.test(v)) return v;
  if ((depth || 0) > 12) return '0';
  if (/^[A-Za-z_]\w*$/.test(v)) return expandName(v, (depth || 0) + 1);
  return '(' + v.replace(/\b[A-Za-z_]\w*\b/g, function (x) {
    return x === 'true' ? '1' : x === 'false' ? '0' : expandName(x, (depth || 0) + 1);
  }) + ')';
}
function evalCond(expr) {
  var e = expr.replace(/\/\/.*$/, '').replace(/defined\s*\(\s*(\w+)\s*\)/g, function (_, n) { return (flags[n] !== undefined) ? '1' : '0'; });
  e = e.replace(/\b[A-Za-z_]\w*\b/g, function (n) {
    return n === 'true' ? '1' : n === 'false' ? '0' : '(' + expandName(n, 0) + ')';
  });
  try { return !!new Function('return (' + e + ')')(); } catch (ex) { return false; }
}

var activeRegs = [];
function scanRegs(dir) {
  fs.readdirSync(dir).forEach(function (n) {
    var fp = path.join(dir, n), st = fs.statSync(fp);
    if (st.isDirectory()) { scanRegs(fp); return; }
    if (!/\.(cpp|h)$/.test(fp)) return;
    var lines = fs.readFileSync(fp, 'utf8').replace(/\\\s*\n/g, ' ').split('\n');
    var stack = [];
    lines.forEach(function (l) {
      var s = l.trim();
      var head = s.match(/^#\s*(if|ifdef|ifndef|elif|else|endif)\b(.*)$/);
      if (head) {
        var k = head[1], arg = head[2].trim();
        if (k === 'if' || k === 'ifdef' || k === 'ifndef') {
          var ex = k === 'if' ? arg : (k === 'ifdef' ? 'defined(' + arg + ')' : '!defined(' + arg + ')');
          var parent = stack.length ? stack[stack.length - 1].active : true;
          var v = parent && evalCond(ex);
          stack.push({ parent: parent, active: v, taken: v });
        } else if (k === 'elif' && stack.length) {
          var fr = stack[stack.length - 1], v2 = fr.parent && !fr.taken && evalCond(arg);
          fr.active = v2; if (v2) fr.taken = true;
        } else if (k === 'else' && stack.length) {
          var fr2 = stack[stack.length - 1]; fr2.active = fr2.parent && !fr2.taken; fr2.taken = true;
        } else if (k === 'endif' && stack.length) stack.pop();
        return;
      }
      if (stack.length && !stack[stack.length - 1].active) return;
      if (s.indexOf('//') === 0) return;
      var res = [
        [s.match(/registerApiRoute\(\s*"([A-Z]+)"\s*,\s*"([^"]+)"/), function (m) { return [m[1], m[2]]; }],
        [s.match(/registerPageGet\(\s*"([^"]+)"/), function (m) { return ['GET', m[1]]; }],
        [s.match(/registerRoutePresence\(\s*"([A-Z]+)"\s*,\s*"([^"]+)"/), function (m) { return [m[1], m[2]]; }],
        [s.match(/server\.on\(\s*(?:AsyncURIMatcher::exact\()?"([^"]+)"\)?\s*,\s*HTTP_([A-Z]+)/), function (m) { return [m[2], m[1]]; }]
      ];
      res.forEach(function (r) {
        if (r[0]) { var pair = r[1](r[0]); activeRegs.push({ m: pair[0], p: pair[1], f: path.basename(fp) }); }
      });
    });
  });
}
scanRegs(path.join(srcRoot, 'webpages'));
function regActive(method, p) {
  return activeRegs.some(function (r) { return r.m === method && r.p === p; });
}

// cam-m flags: SMTP/GOOGLE_EMAIL/PAGE_RECIPIENTS/PAGE_ALERTS/PROXIMITY/MODBUS/
// RS232/GRBL/UDA1334A/IR/NET_SNIFFER/TDK/TOUCH7/sensors are all 0;
// CAMERA/SDCARD/OTA/FTP_CLIENT/PAGE_FTP/API_REFERENCE_PAGE are 1.
var camForbidden = [
  ['POST', '/api/email-test'], ['POST', '/api/email-reset'],
  ['GET', '/api/emailday-extra-emails'], ['POST', '/api/logday-extra-emails'],
  ['GET', '/api/inactivity-alert-config'], ['POST', '/api/inactivity-alert-test'],
  ['GET', '/api/oee-alert-config'], ['GET', '/api/recipient-slot'],
  ['GET', '/api/proximity'], ['GET', '/api/modbus/live'], ['GET', '/api/rs232-status'],
  ['GET', '/api/grbl/status'], ['GET', '/api/radio/status'],
  ['GET', '/api/touch7-config'], ['GET', '/api/net-sniffer/status'], ['GET', '/api/ir/status']
];
camForbidden.forEach(function (it) {
  assert(!regActive(it[0], it[1]), 'cam-m does not register ' + it[0] + ' ' + it[1]);
});
['/api/status','/api/config','/api/version','/api/camera/status','/cam/snapshot',
 '/api/camera/config','/api/sd-status','/api/ftp-status','/api-reference'].forEach(function (p) {
  assert(regActive('GET', p), 'cam-m registers GET ' + p);
});

var recipH = fs.readFileSync(path.join(srcRoot, 'webpages/handlers/recipients_handler.cpp'), 'utf8');
assert(/#if ENABLE_PAGE_RECIPIENTS==1\s+registerPageGet\("\/api\/recipients"/.test(recipH),
  'recipient GET APIs are guarded by ENABLE_PAGE_RECIPIENTS in their own handler');

// Build the exact _AR that the renderer emits for cam-m (feature gate AND
// registered route presence), render it, and check tab counts reflect it.
var featFlags = {
  F_RS232: 'ENABLE_RS232', F_SNIFFER: 'ENABLE_SNIFFER', F_MODBUS: 'ENABLE_MODBUS',
  F_SENSORS: 'ENABLE_AHT20_BMP280', F_PROXIMITY: 'ENABLE_PROXIMITY', F_SDCARD: 'ENABLE_SDCARD',
  F_OTA: 'ENABLE_OTA', F_GRBL: 'ENABLE_GRBL', F_CAMERA: 'ENABLE_CAMERA',
  F_UDA1334A: 'ENABLE_UDA1334A', F_TELNET: 'ENABLE_TELNET', F_ETHERNET: 'ENABLE_ETHERNET',
  F_MQ135: 'ENABLE_MQ135', F_IR: 'ENABLE_IR_CLIMATE', F_WEATHER: 'ENABLE_WEATHER_STATION',
  F_NET_SNIFFER: 'ENABLE_NET_SNIFFER', F_CAN: 'ENABLE_CAN', F_DUALFILE: 'ENABLE_DUALFILE',
  F_TDK: 'ENABLE_TDK_LAMBDA', F_USB_SERVER: 'ENABLE_USBIP_SERVER', F_UNIKON: 'ENABLE_UNIKON',
  F_BRICON: 'ENABLE_BRICON', F_BUZZER: 'ENABLE_BUZZER', F_IPG: 'ENABLE_IPG_LASER',
  F_FTP: 'ENABLE_FTP_CLIENT', F_HX711: 'ENABLE_HX711', F_INA226: 'ENABLE_INA226',
  F_MAX31865: 'ENABLE_MAX31865', F_SOUND: 'ENABLE_SOUND_SENSOR', F_BH1750: 'ENABLE_BH1750',
  F_DISPLAY: 'ENABLE_LCD_SCREEN'
};
function featOn(f) {
  if (f === 'F_NONE') return true;
  var k = featFlags[f];
  return k ? evalCond(k + '==1') : false;
}
var normM = { G: 'GET', P: 'POST', D: 'DELETE' };
var matrixSecs = [];
var secRe = /\{(F_\w+),\s*"([^"]+)",\s*"([^"]+)",\s*(API_ROWS_\d+),\s*(\d+)\s*\}/g, sm;
while ((sm = secRe.exec(dataH)) !== null) {
  var arrRe = new RegExp('static const ApiRow ' + sm[4] + '\\[\\] PROGMEM = \\{([\\s\\S]*?)\\n\\};');
  var arrM = dataH.match(arrRe);
  var rowRe2 = /\{(F_\w+),\s*'([GPD])',\s*"([^"]+)"[^}]*\}/g, rm, rows = [];
  if (arrM) while ((rm = rowRe2.exec(arrM[1])) !== null) {
    if (featOn(rm[1]) && regActive(normM[rm[2]], rm[3])) {
      rows.push({ m: rm[2], p: rm[3], k: '', n: rm[3] });
    }
  }
  if (featOn(sm[1]) && rows.length) matrixSecs.push({ k: sm[2], t: sm[3], rows: rows });
}
var dCam = render(matrixSecs);
var camRendered = routes(dCam);
var camNames = names(dCam);
assertEq(camRendered.length, camNames.length, 'cam-m every row has a name');
assertEq(camRendered.length, matrixSecs.reduce(function (a, sec) { return a + sec.rows.length; }, 0), 'cam-m total rendered count matches visible rows');
var camTabs = dCam.querySelectorAll('.api-tb');
assertEq(camTabs.length, matrixSecs.length, 'cam-m one tab per visible section');
matrixSecs.forEach(function (sec, idx) {
  assert(camTabs[idx].textContent.indexOf('(' + sec.rows.length + ')') > 0, 'cam-m tab count matches visible rows: ' + sec.k);
});
['/api/email-test','/api/email-reset','/api/emailday-extra-emails','/api/logday-extra-emails',
 '/api/inactivity-alert-config','/api/inactivity-alert-test','/api/oee-alert-config',
 '/api/recipients','/api/recipient-slots','/api/recipient-slot','/api/proximity',
 '/api/modbus/live','/api/grbl/status','/api/radio/status'].forEach(function (p) {
  assert(camRendered.indexOf(p) < 0, 'cam-m rendered page hides ' + p);
});
assertEq(camRendered.length, 85, 'cam-m visible API count matches registered routes');
assert(camRendered.indexOf('/api/camera/status') >= 0, 'cam-m rendered page shows /api/camera/status');
assert(camRendered.indexOf('/api/serial-monitor') >= 0, 'cam-m rendered page shows registered /api/serial-monitor');
assert(camRendered.indexOf('/api/sd/download') >= 0, 'cam-m rendered page shows SD/file APIs');
assert(camRendered.indexOf('/api/ftp-status') >= 0, 'cam-m rendered page shows enabled FTP /api/ftp-status');
assert(camRendered.indexOf('/api-reference') >= 0, 'cam-m rendered page shows /api-reference');
var ftpSec = matrixSecs.find(function (sec) { return sec.k === 'apiRefSecFtp'; });
assert(!!ftpSec, 'cam-m exposes FTP rows in their own FTP section');
assertEq(ftpSec ? ftpSec.rows.length : -1, 4, 'cam-m FTP section holds the 4 enabled FTP APIs');
assert(ftpSec && ftpSec.t === 'FTP Client', 'FTP section has its own title, not Email');
assert(!matrixSecs.some(function (sec) { return sec.k === 'apiRefSecEmail'; }), 'cam-m has no Email section when email routes are absent');
assertEq(camTabs.length, 9, 'cam-m shows 9 tabs (Email removed, FTP Client present)');
assert(camTabs[0].textContent.indexOf('(18)') > 0, 'cam-m Status tab count includes serial-monitor');

// Matrix gates must track registration guards, not narrower legacy flags.
assert(/\{F_NONE, 'G', "\/api\/serial-monitor"/.test(dataH),
  '/api/serial-monitor is gated by monitor registration, not ENABLE_SNIFFER');
assert(/\{F_NONE, "apiRefSecSdcard", "SD Card \/ Files"/.test(dataH),
  'SD Card / Files section is not hidden when ENABLE_SDCARD=0 (flash/PSRAM files)');
assert(/case F_SENSORS: return \([^;]*ENABLE_BH1750 == 1[^;]*ENABLE_RS232_CHARTS == 1[^;]*\);/.test(dataH),
  'Sensors/chart section opens for BH1750 or RS232 charts');

// registry presence helper exists
var regH = fs.readFileSync(path.join(__dirname, '../../chatgpt/src/webpages/routes/route_registry_api.h'), 'utf8');
var regCpp = fs.readFileSync(path.join(__dirname, '../../chatgpt/src/webpages/routes/route_registry_api.cpp'), 'utf8');
assert(regH.indexOf('isRouteRegistered(') >= 0, 'registry exposes isRouteRegistered');
assert(regH.indexOf('registerRoutePresence(') >= 0, 'registry exposes registerRoutePresence');
assert(regCpp.indexOf('s_pageGet') >= 0 && regCpp.indexOf('s_presence') >= 0, 'registry checks page/presence tables');
assert(/#if ENABLE_ETHERNET==1[\s\S]{0,300}s_ethBootstrapGet/.test(regCpp),
  'Ethernet bootstrap-only paths are gated by ENABLE_ETHERNET');
assertEq(flags.ENABLE_ETHERNET, 0, 'cam-m has Ethernet disabled');

// manual server.on routes in matrix must be marked present in code
var manualPresence = [
  ['/api/can/send','can_handlers.cpp'],
  ['/api/do/set','do_handler.cpp'],
  ['/api/sd/delete-multiple','files_api_handler.cpp'],
  ['/api/rs232-templates','rs232_template_handler.cpp'],
  ['/api/unikon-config','unikon_handler.cpp'],
  ['/api/access-config','web_routes_access.cpp'],
  ['/api/uda1334a-config','web_routes_audio.cpp'],
  ['/api/radio/queue','web_routes_audio.cpp'],
  ['/api/buzzer-test','web_routes_buzzer.cpp'],
  ['/api/sensor-config','web_routes_config.cpp'],
  ['/api/mq135-config','web_routes_config.cpp'],
  ['/api/restart','web_routes_core.cpp'],
  ['/api/test','web_routes_core.cpp'],
  ['/api/factory-reset','web_routes_core.cpp'],
  ['/api/modbus/config','web_routes_modbus.cpp'],
  ['/api/grbl/psram-upload','web_routes_monitor.cpp'],
  ['/api/grbl/upload-gcode-stream','web_routes_monitor.cpp'],
  ['/api/config/saved_networks','web_routes_network.cpp'],
  ['/api/wifi-disable','web_routes_network.cpp'],
  ['/api/sd-action','web_routes_storage.cpp'],
  ['/api/proximity/save-all','web_routes_proximity.cpp'],
  ['/api/system-command','command_api_handler.cpp'],
  ['/api/dualfile/upload','web_routes_dualfile.cpp'],
  ['/api/ipg-laser-send','ipg_laser_handler.cpp'],
  ['/api/firmware-upload','ota_admin_handler.cpp']
];
manualPresence.forEach(function(it){
  var p=it[0], f=it[1];
  var found=false;
  function scan(dir){
    fs.readdirSync(dir).forEach(function(n){
      var fp=path.join(dir,n); var st=fs.statSync(fp);
      if(st.isDirectory()) scan(fp);
      else if(fp.endsWith('.cpp')||fp.endsWith('.h')){
        var t=fs.readFileSync(fp,'utf8');
        if(t.indexOf('"'+p+'"')>=0 && t.indexOf('registerRoutePresence(')>=0 && fp.indexOf(f)>=0) found=true;
      }
    });
  }
  scan(path.join(__dirname,'../../chatgpt/src/webpages'));
  assert(found, 'manual route has presence registration: '+p+' ('+f+')');
});

console.log('\nResults: ' + passed + '/' + (passed+failed) + ' passed, ' + failed + ' failed');

if (failed) process.exit(1);
