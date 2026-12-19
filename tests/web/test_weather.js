// /weather page — full-screen dashboard: NTP clock, outdoor forecast, indoor readings, history, save.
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
function json(obj, status) { return Promise.resolve({ ok: (status || 200) < 400, status: status || 200, json: function () { return Promise.resolve(obj); } }); }
function boot(fetchImpl) {
  const calls = [], charts = [];
  const vc = new VirtualConsole(); vc.on('jsdomError', function () {});
  const dom = new JSDOM(fs.readFileSync(HTML, 'utf8'), {
    runScripts: 'dangerously', url: 'http://localhost/weather', virtualConsole: vc,
    beforeParse: function (w) {
      w.Chart = function (ctx, cfg) { this.cfg = cfg; charts.push(cfg); this.destroy = function () {}; };
      w.HTMLCanvasElement.prototype.getContext = function () { return {}; };
      w.fetch = function (url, init) { calls.push({ url: String(url), init: init || {} }); return fetchImpl(String(url), init || {}); };
    }
  });
  return { dom: dom, w: dom.window, doc: dom.window.document, calls: calls, charts: charts };
}
function ntpTestTime() {
  const epoch = Math.floor(Date.now() / 1000);
  const d = new Date(epoch * 1000);
  function p2(n) { return (n < 10 ? '0' : '') + n; }
  const local = d.getUTCFullYear() + '-' + p2(d.getUTCMonth() + 1) + '-' + p2(d.getUTCDate()) + 'T' + p2(d.getUTCHours()) + ':' + p2(d.getUTCMinutes()) + ':' + p2(d.getUTCSeconds());
  return { valid: true, epoch: epoch, local: local, expectDate: d.getUTCFullYear() + '-' + p2(d.getUTCMonth() + 1) + '-' + p2(d.getUTCDate()), expectTime: p2(d.getUTCHours()) + ':' + p2(d.getUTCMinutes()) };
}
const NOW_OK = Object.assign({ ok: true, valid: true, aht20_ok: true, bmp280_ok: true, temp_c: 23.4, humidity_pct: 51.2, pressure_hpa: 1013.6, dew_point_c: 12.7, heat_index_c: 24.1,
  trends: { temperature: 'rising', pressure: 'falling', valid: true, temp_30m: 'rising', temp_30m_c: 0.8, temp_1h: 'falling', temp_1h_c: -1.2 } }, { time: ntpTestTime() });
const OUT_OK = { ok: true, location: { city: 'Lisboa', country: 'Portugal', lat: 38.7, lon: -9.1 },
  current: { temp_c: 18.2, humidity_pct: 64, pressure_hpa: 1015, weather_code: 1, is_day: true, sunrise: '07:30', sunset: '17:20' },
  daily: [
    { date: '2023-11-14', weather_code: 1, max_c: 20, min_c: 12 },
    { date: '2023-11-15', weather_code: 3, max_c: 19, min_c: 11 },
    { date: '2023-11-16', weather_code: 61, max_c: 17, min_c: 10 },
    { date: '2023-11-17', weather_code: 0, max_c: 21, min_c: 9 },
    { date: '2023-11-18', weather_code: 80, max_c: 18, min_c: 10 }
  ] };
(async function run() {
  console.log('test_weather.js');
  const asset = fs.readFileSync(ASSET, 'utf8');
  const en = fs.readFileSync(EN, 'utf8');
  const pt = fs.readFileSync(PT, 'utf8');
  ['weatherBlockTitle','weatherTemp','weatherRange24h','weatherRange7d','weatherOutdoorTip','weatherIndoorTitle','weatherForecast','weatherOutdoorUnavailable','weatherLocationOffline','weatherCondClear','weatherCondRain','weatherSaved','weatherSaved','weatherSaveErr'].forEach(function (k) {
    assert(en.indexOf('"' + k + '":') >= 0, 'EN has ' + k);
    assert(pt.indexOf('"' + k + '":') >= 0, 'PT has ' + k);
  });
  assert(asset.indexOf('R"WEATHER(') >= 0, 'asset raw literal');
  assert(asset.indexOf('csv') < 0, 'no csv references');
  assert(asset.indexOf("class='actions nav-inicio'") >= 0, 'standard home nav');
  assert(asset.indexOf("id='wSave'") >= 0, 'bottom save');
  const html = fs.readFileSync(HTML, 'utf8').split('<script')[0];
  const ctl = html.match(/<(?:input|select|button|canvas)\b[^>]*>/g) || [];
  assert(ctl.length >= 3 && ctl.every(function (t) { return /title=/.test(t) && /data-i18n-title=/.test(t); }), 'all controls have EN/PT tooltips');

  // full render: NTP clock, outdoor, indoor, forecast, stats
  {
    const t = boot(function (u) {
      if (u.indexOf('/api/weather/now') === 0) return json(NOW_OK);
      if (u.indexOf('/api/weather/outdoor') === 0) return json(OUT_OK);
      if (u.indexOf('/api/weather/history') === 0) return json({ ok: true, total: 1, samples: [{ ts: 1700000000, temp_c: 23.4, humidity_pct: 51.2, pressure_hpa: 1013.6 }] });
      return json({});
    });
    await wait(80);
    assertEq(t.doc.getElementById('wTemp').textContent, '23.4 \u00b0C', 'indoor temp');
    assertEq(t.doc.getElementById('wHum').textContent, '51.2 %', 'indoor humidity');
    assertEq(t.doc.getElementById('wTrend30').textContent.indexOf('+0.8') >= 0, true, 'delta 30m');
    assertEq(t.doc.getElementById('wTrend60').textContent.indexOf('-1.2') >= 0, true, 'delta 1h');
    assert(t.doc.getElementById('wClock').textContent.indexOf(NOW_OK.time.expectTime) === 0, 'NTP clock');
    assertEq(t.doc.getElementById('wDate').textContent, NOW_OK.time.expectDate, 'NTP date');
    assert(t.doc.getElementById('wLoc').textContent.indexOf('Lisboa') >= 0, 'wifi location city');
    assertEq(t.doc.getElementById('wOutTemp').textContent, '18.2\u00b0C', 'outdoor temp');
    assertEq(t.doc.getElementById('wOutCond').textContent, 'Partly cloudy', 'outdoor condition');
    assertEq(t.doc.getElementById('wOutHum').textContent, '64.0 %', 'outdoor humidity');
    assert(t.doc.getElementById('wForecast').querySelectorAll('.day').length === 5, '5-day forecast');
    assert(t.doc.getElementById('wForecast').textContent.indexOf('17/11') >= 0, 'forecast date');
    assertEq(t.doc.getElementById('wStatsT').textContent, 'min 23.4 / max 23.4 / avg 23.4 \u00b0C', 'temp stats');
    assertEq(t.doc.getElementById('wSts').textContent, '', 'no status');
    assert(t.doc.getElementById('wChart').getAttribute('title').length > 0, 'chart tooltip');
    assert(t.doc.getElementById('wSave').getAttribute('title').length > 0, 'save tooltip');
    // save preferences bottom
    t.doc.getElementById('wRange').value = '7d';
    t.doc.getElementById('wSave').click();
    assertEq(t.w.localStorage.getItem('weather_range'), '7d', 'range saved locally');
    assert(t.doc.getElementById('wSaveMsg').textContent.indexOf('Saved') >= 0, 'saved msg');
    t.w.close();
  }

  // invalid sensor + outdoor offline
  {
    const t = boot(function (u) {
      if (u.indexOf('/api/weather/now') === 0) return json({ ok: true, valid: false, aht20_ok: false, bmp280_ok: false, temp_c: null, humidity_pct: null, pressure_hpa: null, dew_point_c: null, heat_index_c: null, trends: {}, time: { valid: false, epoch: 0 } });
      if (u.indexOf('/api/weather/outdoor') === 0) return json({ ok: false, msg: 'wifi offline' });
      if (u.indexOf('/api/weather/history') === 0) return json({ ok: true, total: 0, samples: [] });
      return json({});
    });
    await wait(80);
    assertEq(t.doc.getElementById('wTemp').textContent, '--', 'invalid indoor --');
    assertEq(t.doc.getElementById('wSts').textContent, 'Invalid sensor', 'invalid status');
    assertEq(t.doc.getElementById('wClock').textContent, '--:--:--', 'clock invalid');
    assertEq(t.doc.getElementById('wOutTemp').textContent, '--', 'outdoor offline --');
    assert(t.doc.getElementById('wOutCond').textContent.indexOf('unavailable') >= 0, 'outdoor offline msg');
    assert(t.doc.getElementById('wLoc').textContent.indexOf('not available') >= 0, 'location offline msg');
    t.w.close();
  }

  // history 24h pagination + 7d switch + chart
  {
    const urls = [];
    const t = boot(function (u) {
      if (u.indexOf('/api/weather/now') === 0) return json(NOW_OK);
      if (u.indexOf('/api/weather/outdoor') === 0) return json(OUT_OK);
      if (u.indexOf('/api/weather/history') === 0) {
        urls.push(u);
        if (u.indexOf('range=7d') >= 0) return json({ ok: true, limit: 40, total: 1, samples: [{ ts: 1700000000, temp_c: 18, humidity_pct: 60, pressure_hpa: 1005 }] });
        if (u.indexOf('offset=0') >= 0) return json({ ok: true, limit: 40, total: 41, samples: [{ ts: 1700000000, temp_c: 20, humidity_pct: 50, pressure_hpa: 1010 }] });
        return json({ ok: true, limit: 40, total: 41, samples: [{ ts: 1700003600, temp_c: 22, humidity_pct: 48, pressure_hpa: 1012 }] });
      }
      return json({});
    });
    await wait(80);
    assert(urls.length >= 2, '24h paginated');
    assert(urls[0].indexOf('range=24h&offset=0&limit=40') >= 0, 'first page 40');
    assert(urls[1].indexOf('offset=40') >= 0, 'second page offset 40');
    assert(t.charts.length >= 1 && t.charts[0].data.datasets.length === 3, 'chart 3 datasets');
    t.doc.getElementById('wRange').value = '7d';
    t.doc.getElementById('wRange').dispatchEvent(new t.w.Event('change'));
    await wait(60);
    assert(urls.some(function (u) { return u.indexOf('range=7d&offset=0&limit=40') >= 0; }), '7d request');
    t.w.close();
  }
  console.log('  ' + passed + ' passed, ' + failed + ' failed');
  process.exit(failed > 0 ? 1 : 0);
})().catch(function (e) { console.error(e); process.exit(1); });
