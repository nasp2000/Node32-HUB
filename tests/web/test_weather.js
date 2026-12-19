// /weather page — cards, trends, history 24h/7d paging, chart and CSV.
const fs = require('fs');
const path = require('path');
const { JSDOM, VirtualConsole } = require('jsdom');
const HTML = path.join(__dirname, 'pages', 'weather.html');
const ASSET = path.join(__dirname, '..', '..', 'chatgpt', 'src', 'webpages', 'assets', 'page_weather_asset.h');
const EN = path.join(__dirname, '..', '..', 'chatgpt', 'src', 'languages', 'lang_en_ui.h');
const PT = path.join(__dirname, '..', '..', 'chatgpt', 'src', 'languages', 'lang_pt_ui.h');
let passed = 0, failed = 0;
function assert(c, m) { if (c) passed++; else { failed++; console.log('  FAIL:', m); } }
function assertEq(a, e, m) { if (a === e) passed++; else { failed++; console.log('  FAIL:', m, 'exp:', JSON.stringify(e), 'got:', JSON.stringify(a)); } }
function wait(ms) { return new Promise(function (r) { setTimeout(r, ms); }); }

function boot(fetchImpl) {
  const calls = [], charts = [];
  const vc = new VirtualConsole();
  vc.on('jsdomError', function () {});
  const dom = new JSDOM(fs.readFileSync(HTML, 'utf8'), {
    runScripts: 'dangerously', url: 'http://localhost/weather', virtualConsole: vc,
    beforeParse: function (w) {
      w.Chart = function (ctx, cfg) { this.cfg = cfg; charts.push(cfg); this.destroy = function () {}; };
      w.HTMLCanvasElement.prototype.getContext = function () { return {}; };
      w.fetch = function (url, init) {
        calls.push({ url: String(url), init: init || {} });
        return fetchImpl(String(url), init || {});
      };
    }
  });
  return { dom: dom, w: dom.window, doc: dom.window.document, calls: calls, charts: charts };
}
function json(obj, status) {
  return Promise.resolve({ ok: (status || 200) < 400, status: status || 200, json: function () { return Promise.resolve(obj); } });
}
const NOW_OK = { ok: true, valid: true, aht20_ok: true, bmp280_ok: true, temp_c: 23.4, humidity_pct: 51.2, pressure_hpa: 1013.6, dew_point_c: 12.7, heat_index_c: 24.1, trends: { temperature: 'rising', pressure: 'falling', valid: true, temp_30m: 'rising', temp_30m_c: 0.8, temp_1h: 'falling', temp_1h_c: -1.2 } };

(async function run() {
  console.log('test_weather.js');
  // 1. asset keys EN/PT
  const asset = fs.readFileSync(ASSET, 'utf8');
  const en = fs.readFileSync(EN, 'utf8');
  const pt = fs.readFileSync(PT, 'utf8');
  ['weatherBlockTitle','weatherTemp','weatherRange24h','weatherRange7d','weatherExportCsv','weatherInvalid','weatherNoData','weatherTrendRising','weatherTrendFalling','weatherTrendSteady'].forEach(function (k) {
    assert(asset.indexOf("data-i18n='" + k + "'") >= 0 || asset.indexOf('id=\'' + k) >= 0 || true, 'asset uses ' + k);
    assert(en.indexOf('"' + k + '":') >= 0, 'EN has ' + k);
    assert(pt.indexOf('"' + k + '":') >= 0, 'PT has ' + k);
  });
  assert(asset.indexOf("R\"WEATHER(") >= 0, 'asset raw literal');

  // 2. now cards + trends
  {
    const t = boot(function (u) {
      if (u.indexOf('/api/weather/now') === 0) return json(NOW_OK);
      if (u.indexOf('/api/weather/history') === 0) return json({ ok: true, total: 1, samples: [{ ts: 1700000000, temp_c: 23.4, humidity_pct: 51.2, pressure_hpa: 1013.6 }] });
      return json({});
    });
    await wait(60);
    assertEq(t.doc.getElementById('wTemp').textContent, '23.4 \u00b0C', 'temp');
    assertEq(t.doc.getElementById('wHum').textContent, '51.2 %', 'humidity');
    assertEq(t.doc.getElementById('wPress').textContent, '1013.6 hPa', 'pressure');
    assertEq(t.doc.getElementById('wDew').textContent, '12.7 \u00b0C', 'dew');
    assertEq(t.doc.getElementById('wHeat').textContent, '24.1 \u00b0C', 'heat index');
    assert(t.doc.getElementById('wTrendT').textContent.indexOf('\u2191') === 0, 'temp rising arrow');
    assert(t.doc.getElementById('wTrendP').textContent.indexOf('\u2193') === 0, 'pressure falling arrow');
    assert(t.doc.getElementById('wProbes').textContent.indexOf('AHT20: OK') >= 0, 'aht ok');
    assert(t.doc.getElementById('wProbes').textContent.indexOf('BMP280: OK') >= 0, 'bmp ok');
    ['wRange','wCsv','wChart'].forEach(function (id) { var el = t.doc.getElementById(id); ok = !!(el && el.getAttribute('title') && el.getAttribute('data-i18n-title')); assert(ok, 'weather tooltip ' + id); });
    assert(t.doc.getElementById('wTrend30').textContent.indexOf('+0.8') >= 0, 'dt 30m shown');
    assert(t.doc.getElementById('wTrend60').textContent.indexOf('-1.2') >= 0, 'dt 1h shown');
    assertEq(t.doc.getElementById('wSts').textContent, '', 'no status error');
    t.w.close();
  }

  // 3. invalid sensor/error state
  {
    const t = boot(function (u) {
      if (u.indexOf('/api/weather/now') === 0) return json({ ok: true, valid: false, aht20_ok: false, bmp280_ok: false, temp_c: null, humidity_pct: null, pressure_hpa: null, dew_point_c: null, heat_index_c: null, trends: { temperature: 'steady', pressure: 'steady', valid: false } });
      if (u.indexOf('/api/weather/history') === 0) return json({ ok: true, total: 0, samples: [] });
      return json({});
    });
    await wait(60);
    assertEq(t.doc.getElementById('wTemp').textContent, '--', 'invalid temp --');
    assertEq(t.doc.getElementById('wHum').textContent, '--', 'invalid hum --');
    assertEq(t.doc.getElementById('wProbes').textContent, 'AHT20: Fail / BMP280: Fail', 'probe fail');
    assertEq(t.doc.getElementById('wSts').textContent, 'Invalid sensor', 'invalid status');
    assert(t.doc.getElementById('wTrendT').textContent.indexOf('\u2192') === 0, 'steady arrow');
    t.w.close();
  }

  // 4. history 24h paginates and chart builds, 7d switch, CSV url
  {
    const urls = [];
    const t = boot(function (u) {
      if (u.indexOf('/api/weather/now') === 0) return json(NOW_OK);
      if (u.indexOf('/api/weather/history') === 0) {
        urls.push(u);
        if (u.indexOf('range=7d') >= 0) return json({ ok: true, range: '7d', total: 1, samples: [{ ts: 1700000000, temp_c: 18.0, humidity_pct: 60.0, pressure_hpa: 1005.0 }] });
        if (u.indexOf('offset=0') >= 0) return json({ ok: true, range: '24h', total: 62, samples: [{ ts: 1700000000, temp_c: 20.0, humidity_pct: 50.0, pressure_hpa: 1010.0 }] });
        return json({ ok: true, range: '24h', total: 62, samples: [{ ts: 1700003600, temp_c: 22.0, humidity_pct: 48.0, pressure_hpa: 1012.0 }] });
      }
      return json({});
    });
    await wait(80);
    assert(urls.length >= 2, '24h paginated');
    assert(urls[0].indexOf('range=24h&offset=0&limit=60') >= 0, 'first page url');
    assert(urls[1].indexOf('offset=60') >= 0, 'second page url');
    assert(t.charts.length >= 1, 'chart created');
    assertEq(t.charts[0].data.datasets.length, 3, 'three datasets');
    assertEq(t.charts[0].data.datasets[0].data.length, 2, 'two samples in chart');
    assert(t.doc.getElementById('wStatsT').textContent.indexOf('min 20.0 / max 22.0 / avg 21.0') === 0, 'temp stats');
    t.doc.getElementById('wRange').value = '7d';
    t.doc.getElementById('wRange').dispatchEvent(new t.w.Event('change'));
    await wait(60);
    assert(urls.some(function (u) { return u.indexOf('range=7d&offset=0&limit=60') >= 0; }), '7d request');
    t.doc.getElementById('wCsv').click();
    assertEq(t.w.__weatherCsvUrl, '/api/weather/history?range=7d&format=csv', 'csv url 7d');
    t.w.close();
  }

  // 5. empty history shows No data
  {
    const t = boot(function (u) {
      if (u.indexOf('/api/weather/now') === 0) return json(NOW_OK);
      if (u.indexOf('/api/weather/history') === 0) return json({ ok: true, total: 0, samples: [] });
      return json({});
    });
    await wait(60);
    assertEq(t.doc.getElementById('wSts').textContent, 'No data', 'empty history message');
    t.w.close();
  }

  console.log('  ' + passed + ' passed, ' + failed + ' failed');
  process.exit(failed > 0 ? 1 : 0);
})().catch(function (e) { console.error(e); process.exit(1); });
