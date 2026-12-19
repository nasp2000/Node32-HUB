#pragma once
// page_weather_asset.h — dedicated /weather station dashboard (PROGMEM HTML fragment).
// Full-screen local dashboard: outdoor forecast (IP location via Wi-Fi + Open-Meteo)
// and indoor measurements from the build AHT20/BMP280 sensor.
#include "../../feature_flags.h"

static const char PAGE_WEATHER[] PROGMEM = R"WEATHER(<style>
body:has(.weather-page){background:#071a33}
.weather-page{max-width:none!important;width:100%!important;margin:0!important;padding:0!important;min-height:100vh;background:radial-gradient(1200px 500px at 70% -10%,#1b6fb8 0%,rgba(27,111,184,0) 65%),radial-gradient(900px 600px at 0% 100%,#0b4a7a 0%,rgba(11,74,122,0) 70%),linear-gradient(160deg,#07162b 0%,#0b2e52 45%,#0a2340 100%);color:#eef6ff;font-family:system-ui,-apple-system,Segoe UI,Roboto,sans-serif}
.weather-page .wrap{max-width:none!important;width:100%!important;margin:0!important;padding:14px 20px 22px!important;box-sizing:border-box}
.weather-page .actions.nav-inicio{margin:0 0 8px;display:flex;gap:8px;flex-wrap:wrap}
.weather-page h1{margin:0 0 10px;font-size:22px;color:#fff;display:flex;align-items:center;gap:8px}
.wx-dash{display:grid;grid-template-columns:minmax(0,1fr) 320px;gap:14px;align-items:start}
.wx-hero{position:relative;overflow:hidden;border-radius:18px;padding:18px 20px;background:linear-gradient(135deg,rgba(22,95,160,.75),rgba(8,36,70,.82));border:1px solid rgba(255,255,255,.14);box-shadow:0 12px 30px rgba(0,0,0,.25)}
.wx-top{display:flex;justify-content:space-between;align-items:flex-start;gap:12px;flex-wrap:wrap;font-size:13px;color:#d7ebff}
.wx-loc{font-weight:700}
.wx-clock{text-align:right;line-height:1.25}
.wx-clock strong{display:block;font-size:22px;letter-spacing:.5px}
.wx-now{display:flex;align-items:center;gap:14px;margin:10px 0 8px}
.wx-now .ico{font-size:56px;line-height:1}
.wx-now .tmp{font-size:64px;font-weight:300;letter-spacing:-2px;color:#fff}
.wx-now .cond{font-size:14px;color:#d7ebff}
.wx-chips{display:flex;flex-wrap:wrap;gap:8px;font-size:12px;color:#d7ebff}
.wx-chips span{background:rgba(255,255,255,.08);border:1px solid rgba(255,255,255,.12);border-radius:10px;padding:4px 9px}
.wx-card{border-radius:16px;padding:14px 16px;background:rgba(7,27,52,.62);border:1px solid rgba(255,255,255,.12);box-shadow:0 10px 26px rgba(0,0,0,.18)}
.wx-card h2{margin:0 0 10px;font-size:15px;color:#d7ebff;font-weight:700;display:flex;align-items:center;gap:6px}
.wx-indoor{margin-top:14px}
.wcards{display:grid;grid-template-columns:repeat(auto-fit,minmax(125px,1fr));gap:10px}
.wcard{background:rgba(255,255,255,.06);border:1px solid rgba(255,255,255,.11);border-radius:12px;padding:8px 10px}
.wlbl{font-size:10px;color:#a8c7e8;text-transform:uppercase;letter-spacing:.4px}
.wval{font-size:18px;font-weight:700;color:#fff;margin-top:2px}
.wsts{font-size:12px;color:#ffd166;min-height:16px;margin:6px 0}
.wchart{height:260px;position:relative;background:rgba(5,20,40,.55);border:1px solid rgba(255,255,255,.1);border-radius:12px;padding:8px;margin-top:10px}
.wchart canvas{width:100%!important;height:100%!important}
.wx-week{align-self:start}
.wx-week .day{display:flex;align-items:center;justify-content:space-between;gap:8px;padding:8px 4px;border-bottom:1px solid rgba(255,255,255,.09);font-size:13px}
.wx-week .day:last-child{border-bottom:none}
.wx-week .day .d{color:#a8c7e8;min-width:74px;font-size:12px}
.wx-week .day .ic{font-size:22px;min-width:30px;text-align:center}
.wx-week .day .rng{font-weight:700;color:#fff;min-width:78px;text-align:right}
.wx-week .day .cd{flex:1;color:#cfe4ff;font-size:11px;text-align:left}
.wx-week .empty{color:#a8c7e8;font-size:12px;padding:8px 0}
.wctl{display:flex;align-items:center;justify-content:space-between;gap:8px;flex-wrap:wrap;margin-bottom:8px}
.wctl select{background:#0d2b4e;color:#fff;border:1px solid rgba(255,255,255,.22);border-radius:8px;padding:5px 8px}
.wctl .right{display:flex;gap:8px;align-items:center}
.wx-savebar{display:flex;justify-content:center;gap:10px;align-items:center;margin-top:14px}
@media(max-width:900px){.wx-dash{grid-template-columns:1fr}.wx-week{order:2}.wx-hero{order:1}.wx-indoor{order:3}.wx-now .tmp{font-size:52px}}
</style>
<main class='page weather-page'><div class='wrap'>
  <div class='actions nav-inicio'><a href='/' class='btn' data-i18n='btnHome' title='Go to home page' data-i18n-title='otaTipHome'>🏠 Home</a></div>
  <h1 data-i18n='weatherBlockTitle'>🌦️ Weather station</h1>
  <div class='wx-dash'>
    <div>
      <section class='wx-hero' title='Outdoor forecast for the Wi-Fi IP location (Open-Meteo)' data-i18n-title='weatherOutdoorTip'>
        <div class='wx-top'>
          <div class='wx-loc' id='wLoc' title='Location from Wi-Fi IP geolocation' data-i18n-title='weatherLocationTip' data-i18n='weatherLocationOffline'>Location not available</div>
          <div class='wx-clock' title='Time synced by NTP' data-i18n-title='weatherClockTip'><strong id='wClock'>--:--:--</strong><span id='wDate'>--</span></div>
        </div>
        <div class='wx-now'>
          <span class='ico' id='wOutIcon'>⛅</span>
          <span class='tmp' id='wOutTemp'>--</span>
          <span class='cond' id='wOutCond' data-i18n='weatherOutdoorUnavailable'>Outdoor forecast unavailable</span>
        </div>
        <div class='wx-chips'>
          <span title='Humidity' data-i18n-title='weatherHumidity'><span data-i18n='weatherHumidity'>Humidity</span>: <b id='wOutHum'>--</b></span>
          <span title='Pressure' data-i18n-title='weatherPressure'><span data-i18n='weatherPressure'>Pressure</span>: <b id='wOutPress'>--</b></span>
          <span title='Sunrise' data-i18n-title='weatherSunrise'>🌅 <span data-i18n='weatherSunrise'>Sunrise</span>: <b id='wSunrise'>--</b></span>
          <span title='Sunset' data-i18n-title='weatherSunset'>🌇 <span data-i18n='weatherSunset'>Sunset</span>: <b id='wSunset'>--</b></span>
        </div>
      </section>

      <section class='wx-card wx-indoor' title='Indoor (build sensor)' data-i18n-title='weatherIndoorTitle'>
        <h2 data-i18n='weatherIndoorTitle'>🏠 Indoor (build sensor)</h2>
        <div class='wctl'>
          <div class='right'>
            <select id='wRange' title='Weather history range' data-i18n-title='weatherRangeTip'>
              <option value='24h' data-i18n='weatherRange24h'>24 h</option>
              <option value='7d' data-i18n='weatherRange7d'>7 d</option>
            </select>
          </div>
          <div id='wSts' class='wsts'></div>
        </div>
        <div class='wcards'>
          <div class='wcard' title='weatherTemp' data-i18n-title='weatherTemp'><div class='wlbl' data-i18n='weatherTemp'>Temperature</div><div class='wval' id='wTemp'>--</div></div>
          <div class='wcard' title='weatherHumidity' data-i18n-title='weatherHumidity'><div class='wlbl' data-i18n='weatherHumidity'>Humidity</div><div class='wval' id='wHum'>--</div></div>
          <div class='wcard' title='weatherPressure' data-i18n-title='weatherPressure'><div class='wlbl' data-i18n='weatherPressure'>Pressure</div><div class='wval' id='wPress'>--</div></div>
          <div class='wcard' title='weatherTrend' data-i18n-title='weatherTrend'><div class='wlbl' data-i18n='weatherTrend'>Trend</div><div class='wval' id='wTrendT'>--</div><div class='wval' id='wTrendP'>--</div></div>
          <div class='wcard' title='weatherTrend30' data-i18n-title='weatherTrend30'><div class='wlbl' data-i18n='weatherTrend30'>ΔT 30 min</div><div class='wval' id='wTrend30'>--</div></div>
          <div class='wcard' title='weatherTrend60' data-i18n-title='weatherTrend60'><div class='wlbl' data-i18n='weatherTrend60'>ΔT 1 h</div><div class='wval' id='wTrend60'>--</div></div>
          <div class='wcard' title='weatherDewPoint' data-i18n-title='weatherDewPoint'><div class='wlbl' data-i18n='weatherDewPoint'>Dew point</div><div class='wval' id='wDew'>--</div></div>
          <div class='wcard' title='weatherHeatIndex' data-i18n-title='weatherHeatIndex'><div class='wlbl' data-i18n='weatherHeatIndex'>Heat index</div><div class='wval' id='wHeat'>--</div></div>
          <div class='wcard' title='weatherProbes' data-i18n-title='weatherProbes'><div class='wlbl' data-i18n='weatherProbes'>Probes</div><div class='wval' id='wProbes'>--</div></div>
        </div>
        <div class='wcards' style='margin-top:10px'>
          <div class='wcard' title='weatherStatsTemp' data-i18n-title='weatherStatsTemp'><div class='wlbl' data-i18n='weatherStatsTemp'>Temperature stats</div><div class='wval' id='wStatsT'>--</div></div>
          <div class='wcard' title='weatherStatsHum' data-i18n-title='weatherStatsHum'><div class='wlbl' data-i18n='weatherStatsHum'>Humidity stats</div><div class='wval' id='wStatsH'>--</div></div>
          <div class='wcard' title='weatherStatsPress' data-i18n-title='weatherStatsPress'><div class='wlbl' data-i18n='weatherStatsPress'>Pressure stats</div><div class='wval' id='wStatsP'>--</div></div>
        </div>
        <div class='wchart'><canvas id='wChart' title='History chart (temperature, humidity, pressure)' data-i18n-title='weatherChartTip'></canvas></div>
      </section>
    </div>

    <aside class='wx-card wx-week' title='Forecast' data-i18n-title='weatherForecast'>
      <h2 data-i18n='weatherForecast'>📅 Forecast</h2>
      <div id='wForecast'><div class='empty' data-i18n='weatherOutdoorUnavailable'>Outdoor forecast unavailable</div></div>
    </aside>
  </div>
  <div class='wx-savebar'>
    <button id='wSave' class='btn' type='button' data-i18n='btnSave' title='💾 Save' data-i18n-title='btnSave'>💾 Save</button>
    <span id='wSaveMsg' class='hint'></span>
  </div>
</div></main>
<script src='/vendor/chart.umd.min.js'></script>
<script>
(function () {
  function el(id) { return document.getElementById(id); }
  function tr(k, fb) { return (window.t && window.t(k)) || fb; }
  function fmt(v, suffix) { if (v === null || v === undefined || isNaN(v)) return '--'; return Number(v).toFixed(1) + (suffix || ''); }
  function arrow(t) { return t === 'rising' ? '\u2191' : (t === 'falling' ? '\u2193' : '\u2192'); }
  function trendText(t) {
    var key = t === 'rising' ? 'weatherTrendRising' : (t === 'falling' ? 'weatherTrendFalling' : 'weatherTrendSteady');
    var fb = t === 'rising' ? 'Rising' : (t === 'falling' ? 'Falling' : 'Steady');
    return arrow(t) + ' ' + tr(key, fb);
  }
  function conditionText(code) {
    if (code === 0) return tr('weatherCondClear', 'Clear');
    if (code === 1 || code === 2) return tr('weatherCondPartly', 'Partly cloudy');
    if (code === 3) return tr('weatherCondCloudy', 'Cloudy');
    if (code === 45 || code === 48) return tr('weatherCondFog', 'Fog');
    if (code >= 51 && code <= 57) return tr('weatherCondDrizzle', 'Drizzle');
    if (code >= 61 && code <= 67) return tr('weatherCondRain', 'Rain');
    if (code >= 71 && code <= 77) return tr('weatherCondSnow', 'Snow');
    if (code >= 80 && code <= 82) return tr('weatherCondShowers', 'Showers');
    if (code >= 95 && code <= 99) return tr('weatherCondThunder', 'Thunderstorm');
    return tr('weatherCondVariable', 'Variable');
  }
  function conditionIcon(code, isDay) {
    if (code === 0) return isDay === false ? '\uD83C\uDF19' : '\u2600\uFE0F';
    if (code === 1 || code === 2) return '\u26C5';
    if (code === 3) return '\u2601\uFE0F';
    if (code === 45 || code === 48) return '\uD83C\uDF2B\uFE0F';
    if (code >= 51 && code <= 67) return '\uD83C\uDF27\uFE0F';
    if (code >= 71 && code <= 77) return '\u2744\uFE0F';
    if (code >= 80 && code <= 82) return '\uD83C\uDF26\uFE0F';
    if (code >= 95) return '\u26C8\uFE0F';
    return '\u26C5';
  }
  var clockOffsetMs = null, clockValid = false;
  function tickClock() {
    if (!clockValid || clockOffsetMs === null) { el('wClock').textContent = '--:--:--'; el('wDate').textContent = '--'; return; }
    var d = new Date(Date.now() + clockOffsetMs);
    function p2(n) { return (n < 10 ? '0' : '') + n; }
    el('wClock').textContent = p2(d.getUTCHours()) + ':' + p2(d.getUTCMinutes()) + ':' + p2(d.getUTCSeconds());
    el('wDate').textContent = d.getUTCFullYear() + '-' + p2(d.getUTCMonth() + 1) + '-' + p2(d.getUTCDate());
  }
  function applyTime(tm) {
    if (!tm || !tm.valid || !tm.local || !tm.epoch) { clockValid = false; tickClock(); return; }
    var p = String(tm.local).split(/[-T:]/);
    if (p.length < 6) { clockValid = false; tickClock(); return; }
    var pseudo = Date.UTC(Number(p[0]), Number(p[1]) - 1, Number(p[2]), Number(p[3]), Number(p[4]), Number(p[5]));
    clockOffsetMs = pseudo - Number(tm.epoch) * 1000;
    clockValid = true;
    tickClock();
  }
  function selectedRange() { var s = el('wRange'); return (s && s.value === '7d') ? '7d' : '24h'; }
  function historyUrl(range, offset, limit) {
    return '/api/weather/history?range=' + encodeURIComponent(range || '24h') +
      '&offset=' + encodeURIComponent(String(offset || 0)) + '&limit=' + encodeURIComponent(String(limit || 40));
  }
  var chart = null;
  var nowInvalid = false, histEmpty = false;
  function updateStatus() {
    var s = el('wSts'); if (!s) return;
    s.textContent = nowInvalid ? tr('weatherInvalid', 'Invalid sensor') : (histEmpty ? tr('weatherNoData', 'No data') : '');
  }
  function renderNow(d) {
    var valid = !!(d && d.valid);
    el('wTemp').textContent = fmt(d && d.temp_c, ' \u00b0C');
    el('wHum').textContent = fmt(d && d.humidity_pct, ' %');
    el('wPress').textContent = fmt(d && d.pressure_hpa, ' hPa');
    el('wDew').textContent = fmt(d && d.dew_point_c, ' \u00b0C');
    el('wHeat').textContent = fmt(d && d.heat_index_c, ' \u00b0C');
    var trn = (d && d.trends) || {};
    el('wTrendT').textContent = trendText(trn.temperature || 'steady');
    el('wTrendP').textContent = trendText(trn.pressure || 'steady');
    function deltaText(v, dir) {
      if (v === null || v === undefined || isNaN(v)) return '--';
      var a = dir === 'rising' ? '\u2191 ' : (dir === 'falling' ? '\u2193 ' : '\u2192 ');
      return a + (v > 0 ? '+' : '') + Number(v).toFixed(1) + ' \u00b0C';
    }
    el('wTrend30').textContent = deltaText(trn.temp_30m_c, trn.temp_30m);
    el('wTrend60').textContent = deltaText(trn.temp_1h_c, trn.temp_1h);
    var aok = !!(d && d.aht20_ok), bok = !!(d && d.bmp280_ok);
    el('wProbes').textContent = 'AHT20: ' + (aok ? tr('weatherOk', 'OK') : tr('weatherFail', 'Fail')) +
      ' / BMP280: ' + (bok ? tr('weatherOk', 'OK') : tr('weatherFail', 'Fail'));
    nowInvalid = !valid;
    updateStatus();
    if (d && d.time) applyTime(d.time);
  }
  function fetchJson(url) {
    return fetch(url, { cache: 'no-store' }).then(function (r) {
      if (!r.ok) throw new Error('HTTP ' + r.status);
      return r.json();
    });
  }
  function loadNow() {
    return fetchJson('/api/weather/now').then(function (d) { renderNow(d); return d; })
      .catch(function () { renderNow(null); return null; });
  }
  function renderOutdoor(d) {
    if (!d || !d.ok) {
      el('wOutTemp').textContent = '--';
      el('wOutIcon').textContent = '\u26C5';
      el('wOutCond').textContent = tr('weatherOutdoorUnavailable', 'Outdoor forecast unavailable');
      el('wLoc').textContent = tr('weatherLocationOffline', 'Location not available');
      el('wForecast').innerHTML = '<div class="empty">' + tr('weatherOutdoorUnavailable', 'Outdoor forecast unavailable') + '</div>';
      return;
    }
    var loc = d.location || {}, cur = d.current || {};
    el('wLoc').textContent = (loc.city ? '\uD83D\uDCCD ' + loc.city + (loc.country ? ' (' + loc.country + ')' : '') : tr('weatherLocationOffline', 'Location not available'));
    el('wOutTemp').textContent = fmt(cur.temp_c, '\u00b0C');
    el('wOutIcon').textContent = conditionIcon(cur.weather_code, cur.is_day);
    el('wOutCond').textContent = conditionText(cur.weather_code);
    el('wOutHum').textContent = fmt(cur.humidity_pct, ' %');
    el('wOutPress').textContent = fmt(cur.pressure_hpa, ' hPa');
    el('wSunrise').textContent = cur.sunrise || '--';
    el('wSunset').textContent = cur.sunset || '--';
    var list = (d.daily || []).slice(0, 5);
    if (!list.length) { el('wForecast').innerHTML = '<div class="empty">' + tr('weatherNoData', 'No data') + '</div>'; return; }
    var dayKeys = ['irDaySun', 'irDayMon', 'irDayTue', 'irDayWed', 'irDayThu', 'irDayFri', 'irDaySat'];
    var dayFall = ['Sun', 'Mon', 'Tue', 'Wed', 'Thu', 'Fri', 'Sat'];
    var html = '';
    for (var i = 0; i < list.length; i++) {
      var it = list[i];
      var parts = String(it.date || '').split('-');
      var dte = (parts.length === 3) ? new Date(Number(parts[0]), Number(parts[1]) - 1, Number(parts[2])) : null;
      var dow = dte ? dte.getDay() : 0;
      html += '<div class="day" title="' + conditionText(it.weather_code) + '"><span class="d">' + (parts.length === 3 ? parts[2] + '/' + parts[1] : '--') + ' ' + tr(dayKeys[dow], dayFall[dow]) + '</span>' +
        '<span class="ic">' + conditionIcon(it.weather_code, true) + '</span>' +
        '<span class="cd">' + conditionText(it.weather_code) + '</span>' +
        '<span class="rng">' + (isNaN(it.max_c) ? '--' : Math.round(it.max_c) + '\u00b0') + ' / ' + (isNaN(it.min_c) ? '--' : Math.round(it.min_c) + '\u00b0') + '</span></div>';
    }
    el('wForecast').innerHTML = html;
  }
  function loadOutdoor() {
    return fetchJson('/api/weather/outdoor').then(function (d) { renderOutdoor(d); return d; })
      .catch(function () { renderOutdoor(null); return null; });
  }
  function statsLine(samples, key, suffix) {
    var mn = null, mx = null, sum = 0, cnt = 0;
    (samples || []).forEach(function (s) {
      var v = Number(s[key]); if (!isFinite(v)) return;
      if (mn === null || v < mn) mn = v;
      if (mx === null || v > mx) mx = v;
      sum += v; cnt++;
    });
    if (!cnt) return '--';
    return 'min ' + mn.toFixed(1) + ' / max ' + mx.toFixed(1) + ' / avg ' + (sum / cnt).toFixed(1) + (suffix || '');
  }
  function renderStats(samples) {
    el('wStatsT').textContent = statsLine(samples, 'temp_c', ' \u00b0C');
    el('wStatsH').textContent = statsLine(samples, 'humidity_pct', ' %');
    el('wStatsP').textContent = statsLine(samples, 'pressure_hpa', ' hPa');
  }
  function renderChart(samples) {
    if (typeof Chart === 'undefined') return null;
    var cv = el('wChart'); if (!cv) return null;
    var labels = [], dt = [], dh = [], dp = [];
    (samples || []).forEach(function (s) {
      var d = new Date((s.ts || 0) * 1000);
      labels.push(('0' + d.getHours()).slice(-2) + ':' + ('0' + d.getMinutes()).slice(-2));
      dt.push(s.temp_c); dh.push(s.humidity_pct); dp.push(s.pressure_hpa);
    });
    if (chart && typeof chart.destroy === 'function') chart.destroy();
    var ctx = cv.getContext('2d');
    chart = new Chart(ctx, {
      type: 'line',
      data: { labels: labels, datasets: [
        { label: 'Temperature', data: dt, borderColor: '#ef4444', tension: 0.3, pointRadius: 2, yAxisID: 'y' },
        { label: 'Humidity', data: dh, borderColor: '#3b82f6', tension: 0.3, pointRadius: 2, yAxisID: 'y1' },
        { label: 'Pressure', data: dp, borderColor: '#10b981', tension: 0.3, pointRadius: 2, yAxisID: 'y2' }
      ] },
      options: { responsive: true, maintainAspectRatio: false, plugins: { legend: { labels: { color: '#d7ebff' } } }, scales: {
        y: { position: 'left', ticks: { color: '#a8c7e8' } },
        y1: { position: 'right', grid: { drawOnChartArea: false }, ticks: { color: '#a8c7e8' } },
        y2: { display: false }
      } }
    });
    return chart;
  }
  function loadHistory() {
    var range = selectedRange(), all = [], offset = 0, limit = 40, pages = 0;
    function next() {
      if (pages >= 60) return Promise.resolve(all);
      pages++;
      return fetchJson(historyUrl(range, offset, limit)).then(function (d) {
        var samples = (d && d.samples) || [];
        all = all.concat(samples);
        var total = (d && typeof d.total === 'number') ? d.total : (offset + samples.length);
        var step = (d && typeof d.limit === 'number' && d.limit > 0) ? d.limit : limit;
        offset += step;
        if (offset >= total || samples.length === 0) return all;
        return next();
      });
    }
    return next().then(function (samples) {
      renderStats(samples);
      renderChart(samples);
      histEmpty = !samples.length; updateStatus();
      return samples;
    }).catch(function () { histEmpty = true; updateStatus(); return []; });
  }
  function savePrefs() {
    try {
      localStorage.setItem('weather_range', selectedRange());
      el('wSaveMsg').textContent = tr('weatherSaved', 'Saved.');
      el('wSaveMsg').style.color = '#86efac';
    } catch (e) {
      el('wSaveMsg').textContent = tr('weatherSaveErr', 'Save failed');
      el('wSaveMsg').style.color = '#fca5a5';
    }
  }
  el('wRange').addEventListener('change', loadHistory);
  el('wSave').addEventListener('click', savePrefs);
  try { var savedRange = localStorage.getItem('weather_range'); if (savedRange === '7d') el('wRange').value = '7d'; } catch (e) {}
  tickClock();
  setInterval(tickClock, 1000);
  loadNow();
  loadHistory();
  loadOutdoor();
  setInterval(loadNow, 30000);
  setInterval(loadOutdoor, 600000);
})();
</script>)WEATHER";
