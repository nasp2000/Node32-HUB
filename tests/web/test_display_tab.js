// Display tab (T58): conditional per pack, preview drawn by the page.
//
// Runs the shipped fragment (fragments_display_asset.cpp) and the shipped
// DISPLAY_TAB_SCRIPT (printer_page_renderer.cpp) with a mocked /api/display —
// extracted, never copied. The preview is DOM text: no canvas, no device bitmap.
const fs = require('fs');
const path = require('path');
const { JSDOM } = require('jsdom');

const ROOT = path.join(__dirname, '..', '..');
const ASSET = path.join(ROOT, 'chatgpt', 'src', 'webpages', 'assets', 'fragments_display_asset.cpp');
const RENDERER = path.join(ROOT, 'chatgpt', 'src', 'webpages', 'renderers', 'printer_page_renderer.cpp');

var passed = 0, failed = 0;
const cases = [];
function test(name, fn) { cases.push([name, fn]); }
function is(a, b, m) { if (a !== b) throw new Error(m || ('expected ' + JSON.stringify(b) + ' got ' + JSON.stringify(a))); }
function ok(v, m) { if (!v) throw new Error(m || 'assertion failed'); }

function block(file, tag) {
  const src = fs.readFileSync(file, 'utf8');
  const m = src.match(new RegExp('R"' + tag + '\\(([\\s\\S]*?)\\)' + tag + '"'));
  if (!m) throw new Error('no R"' + tag + '(...)" in ' + path.basename(file));
  return m[1];
}

const BODY = block(ASSET, 'DISPLAY');
const SCRIPT = block(RENDERER, 'JSDISP');

function payload(over) {
  return Object.assign({
    ok: true, profile: 'SSD1306 0.96in', w: 128, h: 64, textSize: 2,
    brightness: 80, rotation: 2,
    lines: { l1: true, l2: false, l3: true }, content: 'primary',
    cardsSeconds: 10, scroll: true,
    night: { on: true, start: 20, end: 8, brightness: 30 },
    theme: 4, clock: 3,
    sources: { l1: 'auto', l2: 'auto', l3: 'auto' }, clock24h: true,
    fields: { clock: '21:04', date: '02/12/2026', ip: 'IP: 192.168.1.29',
              ssid: 'SSID: nasp2000', signal: 'Signal: |||', uptime: 'Uptime: 3d 04:12',
              heap: 'Heap: 210KB', storage: 'SD: 12GB free', card: 'TDK 600V 1.30A CV',
              temp: 'Temp: 24.1C', hum: 'Hum: 55%', press: 'P: 1013hPa', gas: 'Gas: 412ppm',
              tdk: '' },
    caps: { rotation: true, lines: true, content: true, night: true, theme: false, scroll: true },
    preview: { valid: true, cards: 3, l1: 'IP: 192.168.1.29', l2: 'Uptime: 3d 04:12',
               l3: 'TDK 600V 1.30A CV', a1: 'IP: 192.168.1.29', a2: 'Uptime: 3d 04:12',
               a3: 'TDK 600V 1.30A CV' }
  }, over || {});
}

function page(withPanel) {
  return '<!doctype html><html><body>' +
    (withPanel ? "<section id='sec-display' role='tabpanel' hidden>" + BODY + '</section>' : '') +
    SCRIPT + '</body></html>';
}

// Boot with a fetch stub: first GET answers `data`, POSTs are recorded.
function boot(data, withPanel) {
  const seen = { gets: 0, posts: [], interval: 0, tick: null };
  const dom = new JSDOM(page(withPanel !== false), {
    url: 'http://localhost/printer',
    runScripts: 'dangerously',
    pretendToBeVisual: true,   // document.hidden=false, as in a visible tab
    beforeParse(w) {
      w.setInterval = function (fn, ms) { seen.interval = ms; seen.tick = fn; return 1; };
      w.fetch = function (url, opts) {
        if (opts && opts.method === 'POST') {
          seen.posts.push(JSON.parse(opts.body));
          return Promise.resolve({ ok: true, json: () => Promise.resolve({ success: true, message: 'Saved' }) });
        }
        seen.gets++;
        return Promise.resolve({ ok: true, json: () => Promise.resolve(data) });
      };
    }
  });
  return new Promise(function (resolve) {
    dom.window.addEventListener('load', function () { resolve({ w: dom.window, seen: seen }); });
  });
}

test('the fragment is a tab body with the controls the script needs', function () {
  ok(BODY.indexOf("<div class='page") < 0, 'no page shell');
  ok(BODY.indexOf('<h1') < 0, 'no H1');
  ['disp_brightness', 'disp_rotation', 'disp_line1', 'disp_line2', 'disp_line3',
   'disp_content', 'disp_save', 'disp_msg', 'disp_panel', 'disp_l1', 'disp_l2', 'disp_l3',
   'disp_meta', 'disp_rot_row', 'disp_lines_row', 'disp_content_row',
   'disp_cards_seconds', 'disp_scroll', 'disp_night_on', 'disp_night_start',
   'disp_night_end', 'disp_night_brightness', 'disp_night_row',
   'disp_theme', 'disp_clock', 'disp_theme_row', 'disp_clock_row', 'disp_scroll_row',
   'disp_src1', 'disp_src2', 'disp_src3', 'disp_clock24', 'disp_refresh']
    .forEach(function (id) { ok(BODY.indexOf("id='" + id + "'") >= 0, id + ' missing'); });
  ok(BODY.indexOf("data-i18n='settTabDisplay'") < 0, 'tab button belongs to the page, not the panel');
  // The rows are flex boxes: [hidden] alone loses to `display:flex`, so the
  // fragment must force it (this is why Theme/Clock showed on a 0.96" OLED).
  ok(BODY.indexOf('#sec-display [hidden]{display:none!important}') >= 0, 'hidden rows really hidden');
});

test('the OLED payload fills the controls and draws the preview', async function () {
  const { w, seen } = await boot(payload());
  const d = w.document;
  is(seen.gets, 1, 'one GET on load');
  is(d.getElementById('disp_brightness').value, '80');
  is(d.getElementById('disp_brightness_val').textContent, '80%');
  is(d.getElementById('disp_rotation').value, '2');
  is(d.getElementById('disp_line1').checked, true);
  is(d.getElementById('disp_line2').checked, false);
  is(d.getElementById('disp_line3').checked, true);
  is(d.getElementById('disp_content').value, 'primary');
  is(d.getElementById('disp_l1').textContent, 'IP: 192.168.1.29');
  is(d.getElementById('disp_l2').textContent, 'Uptime: 3d 04:12');
  is(d.getElementById('disp_l3').textContent, 'TDK 600V 1.30A CV');
  is(d.getElementById('disp_rot_row').hidden, false);
  is(d.getElementById('disp_lines_row').hidden, false);
  is(d.getElementById('disp_content_row').hidden, false);
  is(d.getElementById('disp_panel').style.aspectRatio, '128 / 64');
  is(d.getElementById('disp_panel').style.transform, 'rotate(180deg)');
  ok(parseFloat(d.getElementById('disp_panel').style.opacity) > 0.8, 'dim follows brightness');
  is(d.getElementById('disp_l2').style.visibility, 'hidden', 'line 2 off hides its row');
  is(d.getElementById('disp_cards_seconds').value, '10', 'cadence loaded');
  is(d.getElementById('disp_scroll').checked, true, 'scroll loaded');
  is(d.getElementById('disp_src1').value, 'auto', 'line source loaded');
  ok(d.getElementById('disp_refresh'), 'preview has a manual refresh button');
  is(d.getElementById('disp_clock24').checked, true, '24h clock loaded');
  is(d.getElementById('disp_scroll_row').hidden, false, 'scroll offered on OLED');
  is(d.getElementById('disp_night_row').hidden, false, 'night block offered on OLED');
  is(d.getElementById('disp_night_on').checked, true, 'night on');
  is(d.getElementById('disp_night_start').value, '20');
  is(d.getElementById('disp_night_brightness').value, '30');
  is(d.getElementById('disp_theme_row').hidden, true, 'theme hidden on OLED');
  is(d.getElementById('disp_clock_row').hidden, true, 'clock hidden on OLED');
  is(w.getComputedStyle(d.getElementById('disp_theme_row')).display, 'none',
     'a hidden flex row really disappears (CSS guard)');
});

test('a 7" RGB panel offers brightness/content only (no rotation, no lines)', async function () {
  const { w } = await boot(payload({
    profile: 'ST7262 7in RGB', w: 800, h: 480, textSize: 2, rotation: 0,
    theme: 2, clock: 1, night: { on: false, start: 20, end: 8, brightness: 30 },
    caps: { rotation: false, lines: false, content: true, night: false, theme: true, scroll: false }
  }));
  const d = w.document;
  is(d.getElementById('disp_rot_row').hidden, true);
  is(d.getElementById('disp_lines_row').hidden, true);
  is(d.getElementById('disp_content_row').hidden, false);
  is(d.getElementById('disp_night_row').hidden, true, 'night hidden on the RGB panel');
  is(d.getElementById('disp_scroll_row').hidden, true, 'no marquee on the RGB panel');
  is(w.getComputedStyle(d.getElementById('disp_scroll_row')).display, 'none',
     'hidden flex row computes to none on the RGB panel');

  is(d.getElementById('disp_theme_row').hidden, false, 'theme offered on Touch7');
  is(d.getElementById('disp_clock_row').hidden, false, 'clock offered on Touch7');
  is(d.getElementById('disp_theme').value, '2');
  is(d.getElementById('disp_clock').value, '1');
  is(d.getElementById('disp_panel').style.aspectRatio, '800 / 480');
});

test('controls change the preview locally, without another request', async function () {
  const { w, seen } = await boot(payload());
  const d = w.document;
  d.getElementById('disp_line1').checked = false;
  d.getElementById('disp_line1').dispatchEvent(new w.Event('change'));
  is(d.getElementById('disp_l1').style.visibility, 'hidden');
  d.getElementById('disp_brightness').value = '20';
  d.getElementById('disp_brightness').dispatchEvent(new w.Event('input'));
  is(d.getElementById('disp_brightness_val').textContent, '20%');
  is(d.getElementById('disp_rotation').value, '2');
  is(seen.gets, 1, 'still one GET');
});

test('Save posts every option and reloads the preview', async function () {
  const { w, seen } = await boot(payload());
  const d = w.document;
  d.getElementById('disp_save').click();
  await new Promise(function (r) { setTimeout(r, 0); });
  is(seen.posts.length, 1, 'one POST');
  is(JSON.stringify(seen.posts[0]),
     JSON.stringify({ brightness: 80, rotation: 2, l1: true, l2: false, l3: true, content: 'primary',
                      cardsSeconds: 10, scroll: true,
                      sources: { l1: 'auto', l2: 'auto', l3: 'auto' }, clock24h: true,
                      night: { on: true, start: 20, end: 8, brightness: 30 },
                      theme: 4, clock: 3 }));
  ok(seen.gets >= 2, 'preview reloaded after save');
  is(d.getElementById('disp_msg').textContent, 'Saved');
});

test('picking a line source previews that field, auto returns to the template line', async function () {
  const { w } = await boot(payload());
  const d = w.document;
  is(d.getElementById('disp_l1').textContent, 'IP: 192.168.1.29', 'auto shows the template line');
  d.getElementById('disp_src1').value = 'clock';
  d.getElementById('disp_src1').dispatchEvent(new w.Event('change'));
  is(d.getElementById('disp_l1').textContent, '21:04', 'clock source uses the field');
  d.getElementById('disp_src2').value = 'date';
  d.getElementById('disp_src2').dispatchEvent(new w.Event('change'));
  is(d.getElementById('disp_l2').textContent, '02/12/2026', 'date source uses the field');
  d.getElementById('disp_src1').value = 'auto';
  d.getElementById('disp_src1').dispatchEvent(new w.Event('change'));
  is(d.getElementById('disp_l1').textContent, 'IP: 192.168.1.29', 'auto restores the template line');
});

test('pack fields appear only when the firmware sends them', async function () {
  const { w } = await boot(payload());
  const d = w.document;
  const temp = d.querySelector("#disp_src1 option[value='temp']");
  const tdk = d.querySelector("#disp_src1 option[value='tdk']");
  ok(temp && !temp.hidden, 'temperature offered on a sensor pack');
  ok(tdk && tdk.hidden, 'TDK hidden where the module is not compiled');
  d.getElementById('disp_src1').value = 'temp';
  d.getElementById('disp_src1').dispatchEvent(new w.Event('change'));
  is(d.getElementById('disp_l1').textContent, 'Temp: 24.1C', 'pack field previews');
});

test('the cards source only exists when the view prints line 3', async function () {
  const { w } = await boot(payload({ caps: { rotation: true, lines: true, content: false, night: true, theme: false, scroll: true } }));
  const opt = w.document.querySelector("#disp_src1 option[value='cards']");
  ok(opt, 'cards option present in the markup');
  is(opt.hidden, true, 'cards option hidden without a card line');
});

test('the preview only refreshes on demand (button, no automatic timer)', async function () {
  const { w, seen } = await boot(payload());
  is(seen.interval, 0, 'no periodic timer registered');
  is(seen.gets, 1, 'initial GET only');
  w.document.getElementById('disp_refresh').click();
  await new Promise(function (r) { setTimeout(r, 0); });
  is(seen.gets, 2, 'refresh button reloads the preview');
});

test('each line can compose more than one field, in order', async function () {
  const { w, seen } = await boot(payload({ sources: { l1: 'clock,temp', l2: 'auto', l3: 'auto' } }));
  const d = w.document;
  is(d.getElementById('disp_l1').textContent, '21:04 | Temp: 24.1C', 'saved multi-field line previews');
  const sel = d.getElementById('disp_src1');
  sel.querySelector("option[value='clock']").selected = true;
  sel.querySelector("option[value='temp']").selected = true;
  sel.querySelector("option[value='date']").selected = true;
  sel.dispatchEvent(new w.Event('change'));
  is(d.getElementById('disp_l1').textContent, '21:04 | 02/12/2026 | Temp: 24.1C', 'three fields composed');
  d.getElementById('disp_save').click();
  await new Promise(function (r) { setTimeout(r, 0); });
  is(seen.posts[0].sources.l1, 'clock,date,temp', 'save sends the field list');
});

test('without the panel the script stays inert', async function () {
  const { w, seen } = await boot(payload(), false);
  is(seen.gets, 0, 'no request');
  ok(w.document.getElementById('disp_save') === null, 'no controls');
});

(async function run() {
  console.log('\n=== Display tab (T58) ===\n');
  for (const [name, fn] of cases) {
    try { await fn(); passed++; console.log('  \u2713 ' + name); }
    catch (e) { failed++; console.log('  \u2717 ' + name + ': ' + e.message); }
  }
  const total = passed + failed;
  console.log('\nResults: ' + passed + '/' + total + ' passed, ' + failed + ' failed\n');
  process.exit(failed > 0 ? 1 : 0);
})();
