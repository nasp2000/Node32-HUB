// Regression guard for IPG-7/IPG-9: parse the SHIPPED asset, not a hand-copied fixture.
// The page's inline script once ended at `data-i18n=` because six attributes were
// single-quoted inside single-quoted JS strings, so nothing on the page ran.
var fs = require('fs');
var path = require('path');

var passed = 0, failed = 0;
function assert(c, m) { if (c) passed++; else { console.log('  FAIL:', m); failed++; } }

var assetPath = path.join(__dirname, '..', '..', 'chatgpt', 'src', 'webpages', 'assets',
  'page_ipg_laser_asset.cpp');
var src = fs.readFileSync(assetPath, 'utf8');
var m = src.match(/<script>([\s\S]*?)<\/script>/);
assert(!!m, 'asset carries one inline <script>');

var script = m ? m[1] : '';
var parses = true, err = '';
try { new Function(script); } catch (e) { parses = false; err = e.message; }
assert(parses, 'inline script parses (' + err + ')');

['loadStatus', 'loadCommands', 'sendIpgCommand', 'checkIpgModuleAvailable'].forEach(function (fn) {
  assert(script.indexOf('function ' + fn) >= 0, fn + ' is defined in the asset');
});

// The IPG-7 class: a single-quoted attribute inside a single-quoted JS string.
assert(script.indexOf("data-i18n='") < 0, 'no single-quoted data-i18n inside the script');

// IPG-9: the recommendation heading must not print its own attribute.
assert(src.indexOf("> data-i18n='ipgLinkRecomm'") < 0, 'recommendation heading tag is well formed');
assert(src.indexOf("data-i18n='ipgLinkRecomm'") >= 0, 'recommendation key is wired');

// T57 follow-up: responses live on the Console page, not in a separate tab.
assert(src.indexOf("data-ipg-tab='log'") < 0, 'no separate Responses tab');
assert(src.indexOf("data-ipg-panel='log'") < 0, 'no separate Responses panel');
assert(src.indexOf("id='ipgLog'") >= 0, 'response log still exists');
assert(script.indexOf("if (!document.querySelector('.ipg-panel[data-ipg-panel=\"' + last + '\"]')) last = 'console';") >= 0,
  'old saved log tab falls back to Console');

console.log('\n=== IPG Laser Asset Tests ===');
console.log('passed:', passed, 'failed:', failed);
if (failed) process.exitCode = 1;
