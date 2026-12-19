// /printer tabs (T54/T58): System / Language+NTP / Storage / Display.
//
// The Storage settings used to be their own /sdcard page; they are now the fourth
// tab of System Settings. These cases run the shipped markup (page_printer_asset.cpp
// + fragments_storage_asset.cpp) with the shipped tab engine extracted from
// printer_page_renderer.cpp — extracted, never copied.
const fs = require('fs');
const path = require('path');
const { JSDOM } = require('jsdom');

const ROOT = path.join(__dirname, '..', '..');
const PRINTER = path.join(ROOT, 'chatgpt', 'src', 'webpages', 'assets', 'page_printer_asset.cpp');
const STORAGE = path.join(ROOT, 'chatgpt', 'src', 'webpages', 'assets', 'fragments_storage_asset.cpp');
const RENDERER = path.join(ROOT, 'chatgpt', 'src', 'webpages', 'renderers', 'printer_page_renderer.cpp');

var passed = 0, failed = 0;
const cases = [];
function test(name, fn) { cases.push([name, fn]); }
function is(a, b, m) { if (a !== b) throw new Error(m || ('expected ' + JSON.stringify(b) + ' got ' + JSON.stringify(a))); }
function ok(v, m) { if (!v) throw new Error(m || 'assertion failed'); }

function block(file, tag) {
  const src = fs.readFileSync(file, 'utf8');
  const m = src.match(new RegExp('R"' + tag + '\\(([\\s\\S]*?)\\)' + tag + '"'));
  if (!m) throw new Error('no R"' + tag + '(...)" block in ' + path.basename(file));
  return m[1];
}

const BODY_PREFIX = block(PRINTER, 'BODY');
const BODY_REST = block(PRINTER, 'BODYREST');
const TABS_OPEN = block(PRINTER, 'TABSOPEN');
const TAB_STORAGE = block(PRINTER, 'TABSTO');
const TAB_DISPLAY = block(PRINTER, 'TABDI');
const TABS_CLOSE = block(PRINTER, 'TABSCLOSE');
const BODY = BODY_PREFIX + TABS_OPEN + TAB_STORAGE + TAB_DISPLAY + TABS_CLOSE + BODY_REST;
const STORAGE_BODY = block(STORAGE, 'STORAGE');
const TABS = block(RENDERER, 'JSTABS');

// What the renderer prints per pack: optional buttons follow their panel flags.
function pageHtml(withStorage, withDisplay) {
  const tabs = TABS_OPEN + (withStorage ? TAB_STORAGE : '') + (withDisplay ? TAB_DISPLAY : '') + TABS_CLOSE;
  return '<!doctype html><html><body>' + BODY_PREFIX + tabs + BODY_REST +
    (withStorage ? "<section id='sec-storage' role='tabpanel' aria-label='Storage' hidden>" + STORAGE_BODY + '</section>' : '') +
    (withDisplay ? "<section id='sec-display' role='tabpanel' aria-label='Display' hidden><div id='disp_panel'></div></section>" : '') +
    TABS + '</body></html>';
}

function boot(withStorage, url, withDisplay) {
  const dom = new JSDOM(pageHtml(withStorage, withDisplay), { url: url || 'http://localhost/printer', runScripts: 'dangerously' });
  // The engine waits for DOMContentLoaded, as it does in a browser.
  return new Promise(function (resolve) {
    if (dom.window.document.readyState === 'complete') resolve(dom.window);
    else dom.window.addEventListener('load', function () { resolve(dom.window); });
  });
}

function shown(w) {
  return ['sec-system', 'sec-language', 'sec-storage', 'sec-display']
    .filter(function (id) { const el = w.document.getElementById(id); return el && !el.hidden; });
}

test('the tab bar is markup with translated labels, not JS-built', function () {
  const bar = BODY.match(/<div id='sett-tabs'[^>]*>([\s\S]*?)<\/div>/);
  ok(bar, '#sett-tabs missing');
  const keys = ['settTabSystem', 'settTabLanguage', 'settTabStorage', 'settTabDisplay'];
  keys.forEach(function (k) { ok(bar[1].indexOf("data-i18n='" + k + "'") >= 0, k + ' missing'); });
  is((bar[1].match(/class='prn-tab-btn/g) || []).length, 4, 'four buttons');
  ok(bar[1].indexOf("data-panel='sec-ntp'") < 0, 'NTP has no tab of its own');
  // No Portuguese label baked into the engine (the old script had ['Nome','Idioma','NTP']).
  ok(TABS.indexOf("'Nome'") < 0, 'engine must not carry labels');
  ok(TABS.indexOf('printer-form') < 0, 'engine must not depend on the form');
});

test('every button points at a panel that exists', function () {
  ['sec-system', 'sec-language'].forEach(function (id) {
    ok(BODY.indexOf("id='" + id + "'") >= 0, id + ' section missing');
    ok(BODY.indexOf("data-panel='" + id + "'") >= 0, id + ' button missing');
  });
  ok(BODY.indexOf("data-panel='sec-storage'") >= 0, 'storage button missing');
  ok(STORAGE_BODY.indexOf("id='sd_info'") >= 0, 'storage body not the settings fragment');
  // NTP lives inside the Language panel (one tab, not two).
  const lang = BODY.slice(BODY.indexOf("id='sec-language'"), BODY.indexOf("id='sett-save-row'"));
  ok(lang.indexOf("id='timezone_select'") >= 0, 'timezone inside the Language tab');
  ok(lang.indexOf("id='ntp_server'") >= 0, 'NTP server inside the Language tab');
  ok(lang.indexOf("data-i18n='settNtpTitle'") >= 0, 'NTP heading inside the Language tab');
});

test('System is the landing tab; other panels are hidden', async function () {
  const w = await boot(true);
  is(shown(w).join(','), 'sec-system', 'only System visible');
  const save = w.document.getElementById('sett-save-row');
  ok(save && !save.hidden, 'system Save visible on the System tab');
});

test('the Language tab carries NTP and keeps the system Save', async function () {
  const w = await boot(true);
  const btns = w.document.getElementById('sett-tabs').getElementsByTagName('button');
  btns[1].click();
  is(shown(w).join(','), 'sec-language', 'Language visible alone');
  is(btns[1].getAttribute('aria-selected'), 'true', 'aria-selected follows');
  is(btns[0].getAttribute('aria-selected'), 'false', 'previous tab cleared');
  is(w.document.getElementById('sett-save-row').hidden, false, 'Save still shown');
  ok(w.document.getElementById('timezone_select'), 'timezone control present');
  ok(w.document.getElementById('ntp_server'), 'NTP server control present');
});

test('Storage tab shows the settings and hides the system Save', async function () {
  const w = await boot(true);
  const btns = w.document.getElementById('sett-tabs').getElementsByTagName('button');
  btns[2].click();
  is(shown(w).join(','), 'sec-storage', 'Storage visible alone');
  is(w.document.getElementById('sett-save-row').hidden, true, 'system Save hidden on Storage');
  is(w.location.hash, '#storage', 'deep link kept in the URL');
  ok(w.document.getElementById('sd_save'), 'storage Save present');
});

test('the Display tab hides the system Save like Storage does', async function () {
  const w = await boot(true, 'http://localhost/printer', true);
  const btns = w.document.getElementById('sett-tabs').getElementsByTagName('button');
  btns[3].click();
  is(shown(w).join(','), 'sec-display', 'Display visible alone');
  is(w.document.getElementById('sett-save-row').hidden, true, 'system Save hidden on Display');
  is(w.location.hash, '#display', 'deep link kept');
});

test('#storage opens the Storage tab directly (old /sdcard links)', async function () {
  const w = await boot(true, 'http://localhost/printer#storage');
  is(shown(w).join(','), 'sec-storage', 'deep link selects Storage');
  is(w.document.getElementById('sett-save-row').hidden, true, 'system Save hidden');
});

test('no-display build never renders the Display tab button (gated like the panel)', async function () {
  const w = await boot(true, 'http://localhost/printer', false);
  const bar = w.document.getElementById('sett-tabs');
  is(bar.getElementsByTagName('button').length, 3, 'only System, Language and Storage buttons');
  ok(bar.querySelector("[data-panel='sec-display']") === null, 'Display tab button absent from markup');
  bar.getElementsByTagName('button')[1].click();
  is(shown(w).join(','), 'sec-language', 'other tabs still work');
  const src = fs.readFileSync(RENDERER, 'utf8');
  ok(/#if ENABLE_LCD_SCREEN==1\s*\n\s*out\.print\(FPSTR\(PAGE_PRINTER_TAB_DISPLAY\)\)/.test(src),
    'Display tab button is compiled only with ENABLE_LCD_SCREEN');
});

test('a build without storage renders no Storage button and keeps the rest usable', async function () {
  const w = await boot(false);
  const bar = w.document.getElementById('sett-tabs');
  is(bar.getElementsByTagName('button').length, 2, 'only System and Language buttons');
  ok(bar.querySelector("[data-panel='sec-storage']") === null, 'Storage button absent');
  ok(bar.querySelector("[data-panel='sec-display']") === null, 'Display button absent too');
  bar.getElementsByTagName('button')[1].click();
  is(shown(w).join(','), 'sec-language', 'other tabs still work');
});

test('a #storage deep link without the panel leaves the system tabs visible', async function () {
  const w = await boot(false, 'http://localhost/printer#storage');
  is(shown(w).join(','), 'sec-system', 'lands on System');
  is(w.document.getElementById('sett-tabs').getElementsByTagName('button').length, 2, 'no dead Storage button');
});

(async function run() {
  console.log('\n=== /printer tabs (T54) ===\n');
  for (const [name, fn] of cases) {
    try { await fn(); passed++; console.log('  \u2713 ' + name); }
    catch (e) { failed++; console.log('  \u2717 ' + name + ': ' + e.message); }
  }
  const total = passed + failed;
  console.log('\nResults: ' + passed + '/' + total + ' passed, ' + failed + ' failed\n');
  process.exit(failed > 0 ? 1 : 0);
})();
