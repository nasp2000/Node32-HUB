// /proximity page: the SHIFTDAY command is gone; the shift-day report uses the
// EMAILDAY recipients. The asset is checked as shipped (no compiled guard here).
const fs = require('fs');
const path = require('path');
const SRC = path.join(__dirname, '..', '..', 'chatgpt', 'src', 'webpages', 'assets',
                      'page_proximity_asset.h');
const asset = fs.readFileSync(SRC, 'utf8');

var passed = 0, failed = 0;
function test(name, fn) {
  try { fn(); passed++; console.log('  \u2713 ' + name); }
  catch (e) { failed++; console.log('  \u2717 ' + name + ': ' + e.message); }
}
function ok(v, m) { if (!v) throw new Error(m || 'assertion failed'); }

test('no SHIFTDAY command left in the page', function () {
  ok(!/SHIFTDAY/.test(asset), 'SHIFTDAY text still present');
  ok(!/data-prox-tab='shiftday'/.test(asset), 'shiftday tab still present');
});

test('the shift-end report recipients stay editable (this pack has no /recipients page)', function () {
  ok(/id='shiftday-emails'/.test(asset), 'recipients input missing');
  ok(/loadShiftdayEmails\(\)/.test(asset), 'loader missing');
  ok(/emails:\(document\.getElementById\('shiftday-emails'\)\.value/.test(asset),
     'save payload no longer sends the recipients');
  ok(/proxReportEmails/.test(asset), 'recipients label missing');
});

test('the other tabs are intact', function () {
  ok(/data-prox-tab='config'/.test(asset), 'config tab');
  ok(/data-prox-tab='shift'/.test(asset), 'shifts tab');
  ok(/data-prox-tab='oee'/.test(asset), 'oee tab');
  ok(/id='btn-test-email'/.test(asset), 'test e-mail button');
});

test('every tab panel is a sibling (OEE used to end up nested in Shift and vanished)', function () {
  var start = asset.indexOf('R"rawliteral(');
  var end = asset.indexOf(')rawliteral"', start);
  ok(start >= 0 && end > start, 'page raw literal found');
  var html = asset.slice(start, end).replace(/<script\b[\s\S]*?<\/script>/g, '');
  var names = ['status', 'config', 'shift', 'oee'];
  var depths = names.map(function (name) {
    var at = html.indexOf("data-prox-tab='" + name + "'");
    ok(at > 0, 'panel ' + name + ' present');
    var before = html.slice(0, at);
    var opens = (before.match(/<div\b/g) || []).length;
    var closes = (before.match(/<\/div>/g) || []).length;
    return opens - closes;
  });
  ok(depths.every(function (d) { return d === depths[0]; }),
     'panels at different depths: ' + JSON.stringify(depths));
});

console.log('\n' + passed + '/' + (passed + failed) + ' passed');
process.exit(failed ? 1 : 0);
