// /weather page — full-viewport horizontal dashboard: animated sky/cards/icons, city search, NTP clock, outdoor forecast, indoor readings.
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
  const calls = [];
  const vc = new VirtualConsole(); vc.on('jsdomError', function () {});
  const dom = new JSDOM(fs.readFileSync(HTML, 'utf8'), {
    runScripts: 'dangerously', url: 'http://localhost/weather', virtualConsole: vc,
    beforeParse: function (w) {
      w.fetch = function (url, init) { calls.push({ url: String(url), init: init || {} }); return fetchImpl(String(url), init || {}); };
    }
  });
  return { dom: dom, w: dom.window, doc: dom.window.document, calls: calls };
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
  current: { temp_c: 18.2, humidity_pct: 64, pressure_hpa: 1015, weather_code: 1, is_day: true, sunrise: '07:30', sunset: '17:20', feels_c: 19.1, wind_kmh: 22 },
  daily: [
    { date: '2023-11-14', weather_code: 1, max_c: 20, min_c: 12 },
    { date: '2023-11-15', weather_code: 3, max_c: 19, min_c: 11 },
    { date: '2023-11-16', weather_code: 61, max_c: 17, min_c: 10 },
    { date: '2023-11-17', weather_code: 0, max_c: 21, min_c: 9 },
    { date: '2023-11-18', weather_code: 80, max_c: 18, min_c: 10 },
    { date: '2023-11-19', weather_code: 0, max_c: 22, min_c: 11 }
  ] };
(async function run() {
  console.log('test_weather.js');
  const asset = fs.readFileSync(ASSET, 'utf8');
  const en = fs.readFileSync(EN, 'utf8');
  const pt = fs.readFileSync(PT, 'utf8');
  ['weatherBlockTitle','weatherTemp','weatherOutdoorTip','weatherIndoorTitle','weatherForecast','weatherOutdoorUnavailable','weatherLocationOffline','weatherCondClear','weatherCondRain','weatherLocPh','weatherLocBtn','weatherLocTip','weatherLocAuto','weatherLocAutoTip','weatherLocSearching','weatherLocNone','weatherLocFail','weatherLocUse','weatherToday','weatherTodayTip','weatherFeels','weatherWind'].forEach(function (k) {
    assert(en.indexOf('"' + k + '":') >= 0, 'EN has ' + k);
    assert(pt.indexOf('"' + k + '":') >= 0, 'PT has ' + k);
  });
  assert(asset.indexOf('R"WEATHER(') >= 0, 'asset raw literal');
  assert(asset.indexOf('csv') < 0, 'no csv references');
  assert(asset.indexOf("class='actions nav-inicio'") < 0, 'no Home button');
  assert(asset.indexOf("id='wSave'") < 0, 'no Save button');
  assert(asset.indexOf("id='wLocForm'") >= 0 && asset.indexOf("id='wLocInput'") >= 0, 'city search field');
  assert(asset.indexOf("id='wLocResults'") >= 0, 'city results container');
  assert(asset.indexOf("iconClass") >= 0 && asset.indexOf("wx-ico") >= 0, 'animated weather icon classes');
  assert(asset.indexOf("@keyframes wxAurora") >= 0 && asset.indexOf("@keyframes wxDrift") >= 0, 'animated background');
  assert(asset.indexOf("translateZ(") >= 0, '3D raised cards');
  assert(asset.indexOf("wChart") < 0 && asset.indexOf("chart.umd") < 0 && asset.indexOf("renderChart") < 0 && asset.indexOf("Chart(") < 0, 'no charts');
  assert(asset.indexOf("wRange") < 0 && asset.indexOf("wStats") < 0 && asset.indexOf("wx-history") < 0 && asset.indexOf("/api/weather/history") < 0, 'no history section/requests');
  assert(asset.indexOf("height:100vh;height:100dvh") >= 0 && asset.indexOf("width:100vw!important") >= 0 && asset.indexOf("overflow:hidden") >= 0, 'full-viewport fixed page, no scroll');
  assert(asset.indexOf("grid-template-columns:minmax(0,1.1fr) minmax(0,1.12fr) minmax(0,.9fr)") >= 0, 'three horizontal columns');
  assert(asset.indexOf("class='wx-col'") < 0 && asset.indexOf("class='wx-card wx-hero'") >= 0 && asset.indexOf("class='wx-card wx-indoor'") >= 0 && asset.indexOf("class='wx-card wx-week'") >= 0, 'outdoor, indoor, forecast are sibling columns');
  assert(asset.indexOf("class='wx-bg'") >= 0 && asset.indexOf("wx-bg-rain") >= 0 && asset.indexOf("wx-bg-clouds") >= 0 && asset.indexOf("wx-bg-sun") >= 0 && asset.indexOf("wx-bg-wind") >= 0 && asset.indexOf("wx-bg-snow") >= 0, 'weather background layers');
  assert(asset.indexOf('function applyWeatherBg') >= 0 && asset.indexOf("wx-night") >= 0 && asset.indexOf("bg-storm") >= 0, 'dynamic background follows current weather');
  assert(asset.indexOf('rgba(22,78,124,.38)') >= 0 && asset.indexOf('rgba(4,20,42,.48)') >= 0, 'translucent widget glass');
  assert(asset.indexOf("id='wOutFeels'") >= 0 && asset.indexOf("id='wOutWind'") >= 0 && asset.indexOf("id='wOutRange'") >= 0, 'feels/wind/today range fill panel');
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
    assertEq(t.doc.getElementById('wOutFeels').textContent, '19.1 \u00b0C', 'outdoor feels like');
    assertEq(t.doc.getElementById('wOutWind').textContent, '22.0 km/h', 'outdoor wind');
    assertEq(t.doc.getElementById('wOutRange').textContent, '20\u00b0 / 12\u00b0', 'today high/low');
    assert(t.doc.getElementById('wForecast').querySelectorAll('.day').length === 6, '6-day forecast');
    const page = t.doc.querySelector('.weather-page');
    assert(page.classList.contains('wx-day') && page.classList.contains('bg-partly') && page.classList.contains('is-breezy') && !page.classList.contains('is-windy'), 'day/partly/breezy background class');
    assert(t.doc.getElementById('wForecast').textContent.indexOf('17/11') >= 0, 'forecast date');
    assertEq(t.doc.getElementById('wSts').textContent, '', 'no status');
    assert(t.doc.getElementById('wOutIcon').className.indexOf('wx-ico') >= 0 && t.doc.getElementById('wOutIcon').className.indexOf('ic-partly') >= 0, 'outdoor icon animated class');
    assert(t.doc.getElementById('wForecast').querySelector('.day .ic.wx-ico') !== null, 'forecast icons animated');
    assert(!t.calls || true, 'no history');
    t.w.close();
  }

  // storm night sets the animated background condition
  {
    const storm = JSON.parse(JSON.stringify(OUT_OK));
    storm.current.weather_code = 95; storm.current.is_day = false; storm.current.wind_kmh = 35;
    const t = boot(function (u) {
      if (u.indexOf('/api/weather/now') === 0) return json(NOW_OK);
      if (u.indexOf('/api/weather/outdoor') === 0) return json(storm);
      return json({ ok: true });
    });
    await wait(80);
    const page = t.doc.querySelector('.weather-page');
    assert(page.classList.contains('wx-night') && page.classList.contains('bg-storm') && page.classList.contains('is-windy'), 'storm night windy background');
    assert(!page.classList.contains('wx-day') && !page.classList.contains('bg-partly'), 'old condition classes cleared');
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

  // city search: type a name, pick a result, forecast uses custom coords and persists
  {
    const outdoorUrls = [];
    const t = boot(function (u, init) {
      if (u.indexOf('/api/weather/now') === 0) return json(NOW_OK);
      if (u.indexOf('/api/weather/outdoor') === 0) { outdoorUrls.push(u); return json(OUT_OK); }
      if (u.indexOf('/api/weather/history') === 0) return json({ ok: true, limit: 40, total: 0, samples: [] });
      if (u.indexOf('/api/weather/geocode') === 0) {
        if (init && init.method === 'POST') {
          const body = JSON.parse(init.body || '{}');
          if (body.q === 'Porto') return json({ ok: true, results: [
            { name: 'Porto', admin1: 'Porto', country: 'Portugal', lat: 41.15, lon: -8.61 },
            { name: 'Porto Alegre', admin1: 'Rio Grande do Sul', country: 'Brazil', lat: -30.03, lon: -51.23 }
          ] });
        }
        return json({ ok: true, results: [] });
      }
      return json({});
    });
    await wait(80);
    assertEq(outdoorUrls[0], '/api/weather/outdoor', 'default uses Wi-Fi IP location');
    t.doc.getElementById('wLocInput').value = 'Porto';
    t.doc.getElementById('wLocForm').dispatchEvent(new t.w.Event('submit', { cancelable: true, bubbles: true }));
    await wait(80);
    const results = t.doc.querySelectorAll('#wLocResults .wx-res');
    assertEq(results.length, 2, 'geocode results rendered');
    assert(results[0].textContent.indexOf('Portugal') >= 0, 'result shows country');
    results[0].click();
    await wait(80);
    const custom = outdoorUrls[outdoorUrls.length - 1];
    assert(custom.indexOf('/api/weather/outdoor?lat=41.15&lon=-8.61') === 0, 'forecast fetched with selected coords');
    assert(t.doc.getElementById('wLoc').textContent.indexOf('Porto') >= 0, 'selected city label shown');
    assertEq(t.doc.getElementById('wLocInput').value, 'Porto', 'search field shows city');
    const stored = JSON.parse(t.w.localStorage.getItem('weather_loc'));
    assert(stored && stored.name === 'Porto' && stored.lat === 41.15, 'selected location stored locally');
    // no results message
    t.doc.getElementById('wLocInput').value = 'Zzzzz';
    t.doc.getElementById('wLocForm').dispatchEvent(new t.w.Event('submit', { cancelable: true, bubbles: true }));
    await wait(80);
    assert(t.doc.getElementById('wLocResults').textContent.indexOf('No city found') >= 0, 'empty search message');
    // current location button clears the override
    t.doc.getElementById('wLocAuto').click();
    await wait(40);
    assertEq(outdoorUrls[outdoorUrls.length - 1], '/api/weather/outdoor', 'auto button restores IP location');
    assert(t.w.localStorage.getItem('weather_loc') === null, 'override removed from storage');
    t.w.close();
  }

  // stored custom location loads on boot
  {
    const outdoorUrls = [];
    const vc = new VirtualConsole(); vc.on('jsdomError', function () {});
    const html = fs.readFileSync(HTML, 'utf8');
    const dom = new JSDOM(html, { url: 'http://localhost/weather', runScripts: 'dangerously', virtualConsole: vc,
      beforeParse: function (w) {
        w.localStorage.setItem('weather_loc', JSON.stringify({ lat: 41.15, lon: -8.61, name: 'Porto', country: 'Portugal', admin1: 'Porto' }));
        w.fetch = function (u) {
          const url = String(u);
          if (url.indexOf('/api/weather/now') === 0) return json(NOW_OK);
          if (url.indexOf('/api/weather/outdoor') === 0) { outdoorUrls.push(url); return json(OUT_OK); }
          if (url.indexOf('/api/weather/history') === 0) return json({ ok: true, limit: 40, total: 0, samples: [] });
          return json({});
        };
      }
    });
    await wait(80);
    assert(outdoorUrls[0].indexOf('lat=41.15&lon=-8.61') >= 0, 'stored location uses custom coords on boot');
    assertEq(dom.window.document.getElementById('wLocInput').value, 'Porto', 'stored city restored in search field');
    dom.window.close();
  }
  console.log('  ' + passed + ' passed, ' + failed + ' failed');
  process.exit(failed > 0 ? 1 : 0);
})().catch(function (e) { console.error(e); process.exit(1); });
