// Guards the /rs232 Modules tab: the shipped asset must parse and expose the
// registry UI (activate / hide / deactivate-all) against /api/rs232-modules.
var fs = require('fs');
var path = require('path');

var passed = 0, failed = 0;
function assert(c, m) { if (c) passed++; else { console.log('  FAIL:', m); failed++; } }

var asset = path.join(__dirname, '..', '..', 'chatgpt', 'src', 'webpages', 'assets',
  'page_rs232_asset.cpp');
var src = fs.readFileSync(asset, 'utf8');
var m = src.match(/<script>([\s\S]*?)<\/script>/);
assert(!!m, 'asset carries one inline <script>');

var script = m ? m[1] : '';
var parses = true, err = '';
try { new Function(script); } catch (e) { parses = false; err = e.message; }
assert(parses, 'inline script parses (' + err + ')');

['rs232ModulesRefresh', 'rs232ModulesAction'].forEach(function (fn) {
  assert(script.indexOf('function ' + fn) >= 0, fn + ' is defined');
});
assert(script.indexOf('/api/rs232-modules') >= 0, 'calls /api/rs232-modules');
assert(script.indexOf("action.split") < 0 && script.indexOf("'deactivate'") >= 0,
  'offers the deactivate-all action');
assert(script.indexOf("rt('rs232TabModules'") >= 0, 'third tab label is wired');
assert(src.indexOf("id='rs232-modules-release-btn'") >= 0, 'release-port button exists');
assert(src.indexOf("id='rs232-section-modules'") >= 0, 'Modules section exists');

console.log('\n=== RS232 Modules Asset Tests ===');
console.log('passed:', passed, 'failed:', failed);
if (failed) process.exitCode = 1;
