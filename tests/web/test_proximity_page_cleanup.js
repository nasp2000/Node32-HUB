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

test('no SHIFTDAY command, field or loader left in the page', function () {
  ok(!/SHIFTDAY/.test(asset), 'SHIFTDAY text still present');
  ok(!/shiftday-emails/.test(asset), 'shiftday-emails input still present');
  ok(!/data-prox-tab='shiftday'/.test(asset), 'shiftday tab still present');
  ok(!/loadShiftdayEmails/.test(asset), 'loader still present');
});

test('the other tabs are intact', function () {
  ok(/data-prox-tab='config'/.test(asset), 'config tab');
  ok(/data-prox-tab='shift'/.test(asset), 'shifts tab');
  ok(/data-prox-tab='oee'/.test(asset), 'oee tab');
});

console.log('\n' + passed + '/' + (passed + failed) + ' passed');
process.exit(failed ? 1 : 0);
