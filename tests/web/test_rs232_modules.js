// Guards the /rs232 Modules tab: the shipped asset must parse and expose the
// registry UI (activate / hide / deactivate-all) against /api/rs232-modules.
var fs = require('fs');
var path = require('path');

var passed = 0, failed = 0;
function assert(c, m) { if (c) passed++; else { console.log('  FAIL:', m); failed++; } }

var asset = path.join(__dirname, '..', '..', 'chatgpt', 'src', 'webpages', 'assets',
  'page_rs232_asset.cpp');
var src = fs.readFileSync(asset, 'utf8');
var home = fs.readFileSync(path.join(__dirname, '..', '..', 'chatgpt', 'src', 'webpages',
  'renderers', 'home_page_renderer.h'), 'utf8');
var modulesSrc = fs.readFileSync(path.join(__dirname, '..', '..', 'chatgpt', 'src',
  'rs232_modules.cpp'), 'utf8');
var cfgSrc = fs.readFileSync(path.join(__dirname, '..', '..', 'chatgpt', 'src',
  'ConfigManager.h'), 'utf8');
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
// Show-on-Home is a positive checkbox: checked = visible, so the POST carries
// hidden=0 when checked and hidden=1 when unchecked.
assert(script.indexOf('cb.checked=!m.hidden') >= 0, 'checkbox means Show on Home');
assert(script.indexOf("rs232ModulesAction('hide',x,!c.checked)") >= 0,
  'checkbox sends the inverted hidden flag');
assert(src.indexOf("id='rs232-save-row'") >= 0, 'Save row has an id for the tab engine');
assert(script.indexOf("idx===0?'none':''") >= 0, 'Save is hidden on the Modules tab');
assert(script.indexOf("if(typeof showSavedCard==='function')showSavedCard();") >= 0,
  'showSavedCard is guarded (no ReferenceError when auto.js is absent)');
['RS232_MOD_TDK', 'RS232_MOD_STRUCTURES', 'RS232_MOD_IPG', 'RS232_MOD_RAMBOX'].forEach(function (mod) {
  assert(home.indexOf('rs232ModuleHidden(' + mod + ')') >= 0,
    'Home ETag includes the ' + mod + ' hide flag');
});
assert(modulesSrc.indexOf('case RS232_MOD_STRUCTURES: return "115200 8N1";') >= 0,
  'Amada profile is 115200');
assert(modulesSrc.indexOf('index = 7;              // 115200') >= 0,
  'activating Amada selects the 115200 index');
assert(modulesSrc.indexOf('static const char* rs232ModuleHiddenKey') >= 0,
  'hide keys come from a literal helper');
assert(modulesSrc.indexOf('setRs232ModuleHidden(rs232ModuleHiddenKey(id), hidden)') >= 0,
  'hide writes a static-lifetime key');
assert(cfgSrc.indexOf('getRs232ModuleHidden(const char* key)') >= 0 &&
       cfgSrc.indexOf('setRs232ModuleHidden(const char* key, bool hidden)') >= 0,
  'ConfigManager stores the hide key by reference, never a temporary String');

console.log('\n=== RS232 Modules Asset Tests ===');
console.log('passed:', passed, 'failed:', failed);
if (failed) process.exitCode = 1;
