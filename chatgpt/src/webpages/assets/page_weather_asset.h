#pragma once
// page_weather_asset.h — dedicated /weather station page (PROGMEM HTML fragment).
#include "../../feature_flags.h"

static const char PAGE_WEATHER[] PROGMEM = R"WEATHER(<main class='page weather-page'><style>
.weather-page .wrap{max-width:1100px;margin:0 auto;padding:16px}
.weather-page .whead{display:flex;align-items:center;justify-content:space-between;gap:8px;flex-wrap:wrap;margin-bottom:10px}
.weather-page .whead h1{margin:0;font-size:22px}
.weather-page .wcards{display:grid;grid-template-columns:repeat(auto-fit,minmax(140px,1fr));gap:10px;margin-bottom:12px}
.weather-page .wcard{background:#0f172a;border:1px solid #334155;border-radius:8px;padding:8px 10px}
.weather-page .wlbl{font-size:11px;color:#94a3b8;text-transform:uppercase;letter-spacing:.3px}
.weather-page .wval{font-size:18px;font-weight:700;color:#e2e8f0;margin-top:3px}
.weather-page .wsts{font-size:12px;color:#f59e0b;min-height:16px;margin-bottom:6px}
.weather-page .wchart{height:280px;position:relative;background:#0f172a;border:1px solid #334155;border-radius:8px;padding:8px}
.weather-page .wchart canvas{width:100%!important;height:100%!important}
.weather-page .wctl{display:flex;gap:8px;align-items:center}
</style>
<div class='wrap'>
  <div class='whead'>
    <h1 data-i18n='weatherBlockTitle'>Weather station</h1>
    <div class='wctl'>
      <select id='wRange' title='Weather station' data-i18n-title='weatherBlockTitle'>
        <option value='24h' data-i18n='weatherRange24h'>24 h</option>
        <option value='7d' data-i18n='weatherRange7d'>7 d</option>
      </select>
      <button id='wCsv' class='btn' type='button' title='Export CSV' data-i18n-title='weatherExportCsv' data-i18n='weatherExportCsv'>Export CSV</button>
    </div>
  </div>
  <div class='wcards'>
    <div class='wcard'><div class='wlbl' data-i18n='weatherTemp'>Temperature</div><div class='wval' id='wTemp'>--</div></div>
    <div class='wcard'><div class='wlbl' data-i18n='weatherHumidity'>Humidity</div><div class='wval' id='wHum'>--</div></div>
    <div class='wcard'><div class='wlbl' data-i18n='weatherPressure'>Pressure</div><div class='wval' id='wPress'>--</div></div>
    <div class='wcard'><div class='wlbl' data-i18n='weatherTrend'>Trend</div><div class='wval' id='wTrendT'>--</div><div class='wval' id='wTrendP'>--</div></div>
    <div class='wcard'><div class='wlbl' data-i18n='weatherTrend30'>ΔT 30 min</div><div class='wval' id='wTrend30'>--</div></div>
    <div class='wcard'><div class='wlbl' data-i18n='weatherTrend60'>ΔT 1 h</div><div class='wval' id='wTrend60'>--</div></div>
    <div class='wcard'><div class='wlbl' data-i18n='weatherDewPoint'>Dew point</div><div class='wval' id='wDew'>--</div></div>
    <div class='wcard'><div class='wlbl' data-i18n='weatherHeatIndex'>Heat index</div><div class='wval' id='wHeat'>--</div></div>
    <div class='wcard'><div class='wlbl' data-i18n='weatherProbes'>Probes</div><div class='wval' id='wProbes'>--</div></div>
  </div>
  <div class='wcards'>
    <div class='wcard'><div class='wlbl' data-i18n='weatherStatsTemp'>Temperature stats</div><div class='wval' id='wStatsT'>--</div></div>
    <div class='wcard'><div class='wlbl' data-i18n='weatherStatsHum'>Humidity stats</div><div class='wval' id='wStatsH'>--</div></div>
    <div class='wcard'><div class='wlbl' data-i18n='weatherStatsPress'>Pressure stats</div><div class='wval' id='wStatsP'>--</div></div>
  </div>
  <div id='wSts' class='wsts'></div>
  <div class='wchart'><canvas id='wChart' title='History chart (temperature, humidity, pressure)' data-i18n-title='weatherChartTip'></canvas></div>
</div>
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
  function selectedRange() { var s = el('wRange'); return (s && s.value === '7d') ? '7d' : '24h'; }
  function historyUrl(range, offset, limit, csv) {
    var q = '/api/weather/history?range=' + encodeURIComponent(range || '24h');
    if (csv) return q + '&format=csv';
    return q + '&offset=' + encodeURIComponent(String(offset || 0)) + '&limit=' + encodeURIComponent(String(limit || 40));
  }
  function csvUrl() { return historyUrl(selectedRange(), 0, 0, true); }
  var chart = null;
  var nowInvalid = false, histEmpty = false;
  function updateStatus() {
    var el = el0('wSts'); if (!el) return;
    el.textContent = nowInvalid ? tr('weatherInvalid', 'Invalid sensor') : (histEmpty ? tr('weatherNoData', 'No data') : '');
  }
  function el0(id) { return document.getElementById(id); }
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
    nowInvalid = !valid; updateStatus();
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
      options: { responsive: true, maintainAspectRatio: false, scales: {
        y: { position: 'left' },
        y1: { position: 'right', grid: { drawOnChartArea: false } },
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
      return fetchJson(historyUrl(range, offset, limit, false)).then(function (d) {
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
  function exportCsv() {
    var url = csvUrl();
    window.__weatherCsvUrl = url;
    var a = document.createElement('a');
    a.href = url; a.download = ''; a.target = '_blank';
    document.body.appendChild(a); a.click(); document.body.removeChild(a);
    return url;
  }
  el('wRange').addEventListener('change', loadHistory);
  el('wCsv').addEventListener('click', exportCsv);
  loadNow();
  loadHistory();
  setInterval(loadNow, 30000);
})();
</script></main>)WEATHER";
