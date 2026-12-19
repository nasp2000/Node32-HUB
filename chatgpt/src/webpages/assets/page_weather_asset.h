#pragma once
// page_weather_asset.h — dedicated /weather station dashboard (PROGMEM HTML fragment).
// Full-screen local dashboard: animated sky background, 3D raised cards, outdoor
// forecast (IP location or city search + Open-Meteo), editable city search,
// indoor build sensor readings, period stats, 5-day forecast, animated icons.
// No Home/Save buttons, no charts, no CSV.
static const char PAGE_WEATHER[] PROGMEM = R"WEATHER(<style>
body:has(.weather-page){background:#041225}
.weather-page{position:relative;min-height:100vh;overflow:hidden;color:#eaf6ff;background:radial-gradient(circle at 18% 12%,#0d4d7e 0%,#06264c 38%,#03142c 78%);isolation:isolate}
.weather-page *{box-sizing:border-box}
.weather-page::before,.weather-page::after{content:"";position:absolute;inset:-28%;z-index:0;pointer-events:none;will-change:transform}
.weather-page::before{background:radial-gradient(circle at 24% 34%,rgba(56,189,248,.38),transparent 34%),radial-gradient(circle at 78% 18%,rgba(129,140,248,.30),transparent 32%),radial-gradient(circle at 56% 82%,rgba(45,212,191,.22),transparent 40%);filter:blur(34px);animation:wxAurora 24s ease-in-out infinite alternate}
.weather-page::after{background:repeating-linear-gradient(118deg,rgba(255,255,255,.045) 0 2px,transparent 2px 96px),radial-gradient(circle at 70% 70%,rgba(125,211,252,.12),transparent 45%);mix-blend-mode:screen;animation:wxDrift 20s linear infinite}
@keyframes wxAurora{0%{transform:translate3d(-3%,-2%,0) scale(1.04) rotate(0deg)}100%{transform:translate3d(3%,2%,0) scale(1.14) rotate(4deg)}}
@keyframes wxDrift{0%{transform:translate3d(0,0,0)}100%{transform:translate3d(-96px,-44px,0)}}
.weather-page .wrap{position:relative;z-index:1;max-width:none!important;width:100%!important;margin:0!important;padding:16px 20px 26px!important;box-sizing:border-box}
.weather-page h1{margin:0;font-size:20px;color:#f4fbff;display:flex;align-items:center;gap:8px;white-space:nowrap}
.weather-page :focus-visible{outline:2px solid #7dd3fc;outline-offset:2px}
.wx-head{display:grid;grid-template-columns:auto minmax(220px,560px) auto;gap:12px;align-items:center;margin:0 0 18px}
.wx-searchwrap{position:relative;min-width:0}
.wx-search{display:flex;gap:8px;align-items:center;background:rgba(5,22,44,.58);border:1px solid rgba(125,211,252,.30);border-radius:999px;padding:6px 6px 6px 16px;box-shadow:0 12px 26px rgba(0,7,18,.35),inset 0 1px 0 rgba(255,255,255,.18)}
.wx-search input{flex:1;min-width:0;border:0;background:transparent;color:#f0f8ff;font-size:14px;padding:8px 4px;outline:none}
.wx-search input::placeholder{color:#9cc7e8}
.wx-search input::-webkit-search-cancel-button{filter:invert(1);opacity:.65}
.weather-page .wx-btn,.weather-page .wx-autobtn{margin:0!important;border:1px solid rgba(125,211,252,.42)!important;border-radius:999px!important;background:linear-gradient(145deg,#2563eb,#0e7490)!important;color:#fff!important;padding:9px 16px!important;font-size:13px!important;font-weight:700!important;cursor:pointer;white-space:nowrap;box-shadow:0 8px 16px rgba(0,8,22,.35),inset 0 1px 0 rgba(255,255,255,.32)!important}
.weather-page .wx-autobtn{background:linear-gradient(145deg,rgba(22,101,52,.92),rgba(6,78,59,.92))!important;border-color:rgba(110,231,183,.45)!important}
.wx-results{position:absolute;left:0;right:0;top:calc(100% + 8px);z-index:30;padding:6px;border-radius:16px;background:rgba(7,31,62,.97);border:1px solid rgba(125,211,252,.35);box-shadow:0 22px 42px rgba(0,6,18,.65),inset 0 1px 0 rgba(255,255,255,.2);max-height:290px;overflow:auto}
.wx-results[hidden]{display:none!important}
.wx-empty{padding:10px 12px;color:#a9cbe8;font-size:13px;text-align:center}
.wx-res{display:flex;flex-direction:column;gap:2px;width:100%;text-align:left;padding:9px 12px;border:0;border-radius:10px;background:transparent;color:#eff8ff;cursor:pointer;font-size:13px}
.wx-res:hover,.wx-res:focus-visible{background:rgba(56,189,248,.18)}
.wx-res span{font-size:11px;color:#9ec5e4}
.wx-layout{display:grid;grid-template-columns:minmax(0,1.28fr) minmax(0,.9fr);gap:16px;align-items:start;perspective:1400px}
.wx-col{display:flex;flex-direction:column;gap:16px;min-width:0}
.wx-card{position:relative;border-radius:22px;padding:18px 20px;background:linear-gradient(145deg,rgba(28,88,136,.82),rgba(7,29,58,.86));border:1px solid rgba(147,210,255,.30);box-shadow:0 24px 44px rgba(1,8,20,.55),0 8px 16px rgba(1,8,20,.35),inset 0 2px 0 rgba(255,255,255,.26),inset 0 -3px 0 rgba(0,0,0,.35);transform:translateZ(14px);backdrop-filter:blur(12px);-webkit-backdrop-filter:blur(12px)}
.wx-card::before{content:"";position:absolute;inset:1px;border-radius:inherit;border-top:1px solid rgba(255,255,255,.18);pointer-events:none}
.wx-card h2{margin:0 0 12px;font-size:16px;color:#e7f5ff;font-weight:700;display:flex;align-items:center;gap:7px;text-shadow:0 1px 0 rgba(0,0,0,.35)}
.wx-herohead{display:flex;align-items:center;justify-content:space-between;gap:12px;flex-wrap:wrap;margin-bottom:12px}
.wx-loc{font-size:14px;color:#b9dcf5;font-weight:600;min-width:0;overflow-wrap:anywhere}
.wx-clock{text-align:right;line-height:1.15}
.wx-clock strong{display:block;font-size:18px;color:#fff;letter-spacing:.4px}
.wx-clock span{font-size:11px;color:#a9cbe8}
.wx-nowrow{display:grid;grid-template-columns:minmax(0,1fr) auto;gap:16px;align-items:center}
.wx-tempcol{min-width:0}
.wx-outtemp{font-size:clamp(54px,7vw,82px);line-height:1;font-weight:800;letter-spacing:-2px;color:#fff;text-shadow:0 8px 22px rgba(0,10,28,.45),0 1px 0 rgba(255,255,255,.25)}
.wx-cond{margin-top:8px;font-size:14px;color:#b9dcf5}
.wx-iconbox{display:flex;align-items:center;justify-content:center;min-width:96px}
.wx-ico{display:inline-block;line-height:1;will-change:transform;filter:drop-shadow(0 10px 14px rgba(0,8,22,.4))}
.wx-ico.big{font-size:clamp(64px,9vw,104px)}
.wx-ico.ic-sun{animation:wxSun 5.5s ease-in-out infinite}
.wx-ico.ic-partly{animation:wxFloat 4.6s ease-in-out infinite}
.wx-ico.ic-cloud{animation:wxSway 6s ease-in-out infinite}
.wx-ico.ic-drizzle,.wx-ico.ic-rain{animation:wxBob 1.9s ease-in-out infinite}
.wx-ico.ic-snow{animation:wxSnow 4s ease-in-out infinite}
.wx-ico.ic-storm{animation:wxStorm 3.2s ease-in-out infinite}
.wx-ico.ic-fog{animation:wxMist 5.2s ease-in-out infinite}
@keyframes wxSun{0%,100%{transform:scale(1) rotate(-3deg)}50%{transform:scale(1.1) rotate(5deg)}}
@keyframes wxFloat{0%,100%{transform:translateY(0) rotate(-2deg)}50%{transform:translateY(-6px) rotate(2deg)}}
@keyframes wxSway{0%,100%{transform:translateX(-3px)}50%{transform:translateX(5px)}}
@keyframes wxBob{0%,100%{transform:translateY(-4px)}50%{transform:translateY(4px)}}
@keyframes wxSnow{0%{transform:translateY(-4px) rotate(-8deg)}50%{transform:translateY(4px) rotate(8deg)}100%{transform:translateY(-4px) rotate(-8deg)}}
@keyframes wxStorm{0%,100%{transform:scale(1);filter:drop-shadow(0 10px 14px rgba(0,8,22,.4))}50%{transform:scale(1.09);filter:brightness(1.35) drop-shadow(0 0 16px rgba(253,224,71,.75))}}
@keyframes wxMist{0%,100%{transform:translateX(-4px);opacity:.82}50%{transform:translateX(4px);opacity:1}}
.wx-outdetails{grid-column:1 / -1;display:grid;grid-template-columns:repeat(4,minmax(0,1fr));gap:9px;margin-top:4px}
.wx-od{display:flex;align-items:center;gap:8px;padding:9px 10px;border-radius:12px;background:rgba(6,26,52,.52);border:1px solid rgba(147,210,255,.18);box-shadow:inset 0 1px 0 rgba(255,255,255,.12),0 6px 12px rgba(0,6,16,.22)}
.wx-od b{display:block;font-size:13px;color:#fff}
.wx-od small{display:block;font-size:10px;color:#9fc4e2}
.wx-od span{font-size:18px}
.wx-wsts{font-size:12px;color:#ffd166;min-height:16px;margin:-4px 0 8px}
.wcards{display:grid;grid-template-columns:repeat(auto-fit,minmax(110px,1fr));gap:10px}
.wcard{position:relative;border-radius:16px;padding:11px 12px;background:linear-gradient(145deg,rgba(125,211,252,.17),rgba(6,25,52,.66));border:1px solid rgba(148,210,252,.20);box-shadow:0 12px 20px rgba(0,8,20,.30),inset 0 1px 0 rgba(255,255,255,.24),inset 0 -2px 0 rgba(0,0,0,.26);transform:translateZ(8px)}
.wlbl{font-size:11px;color:#a9cbe8;margin-bottom:5px;line-height:1.25}
.wval{font-size:18px;font-weight:700;color:#fff;line-height:1.2;word-break:break-word}
.wval.sm{font-size:14px}
.wmini{display:grid;grid-template-columns:repeat(auto-fit,minmax(150px,1fr));gap:8px;margin-top:10px}
.wmini .wcard{padding:9px 11px}
.wstats{grid-template-columns:repeat(auto-fit,minmax(150px,1fr))}
.wx-histhead{display:flex;align-items:center;justify-content:space-between;gap:10px;flex-wrap:wrap;margin-bottom:4px}
.wx-histhead h2{margin:0}
.wx-range{background:#082449;color:#eaf6ff;border:1px solid rgba(147,210,255,.35);border-radius:999px;padding:6px 12px;font-size:12px}
.wx-week{min-width:0}
.day{display:grid;grid-template-columns:auto 44px minmax(0,1fr) auto;align-items:center;gap:8px;padding:9px 10px;border-radius:14px;margin-top:7px;background:linear-gradient(145deg,rgba(125,211,252,.14),rgba(5,22,46,.58));border:1px solid rgba(148,210,252,.18);box-shadow:0 8px 16px rgba(0,7,18,.24),inset 0 1px 0 rgba(255,255,255,.18)}
.day .d{font-size:11px;color:#b9dcf5;line-height:1.25}
.day .ic{font-size:26px;justify-self:center}
.day .cd{font-size:12px;color:#eaf6ff;min-width:0;overflow:hidden;text-overflow:ellipsis;white-space:nowrap}
.day .rng{font-size:12px;font-weight:700;color:#fff;white-space:nowrap}
.empty{padding:16px 10px;text-align:center;color:#a9cbe8;font-size:13px}
.wx-week .empty{text-align:left;padding:8px 2px}
@media(max-width:900px){.wx-head{grid-template-columns:1fr}.wx-layout{grid-template-columns:1fr}.wx-outdetails{grid-template-columns:repeat(2,minmax(0,1fr))}.wx-autobtn{justify-self:start}}
@media(max-width:520px){.weather-page .wrap{padding:12px 12px 22px!important}.wx-nowrow{grid-template-columns:minmax(0,1fr) auto}.wx-outdetails{grid-template-columns:repeat(2,minmax(0,1fr))}.wx-card{padding:14px;border-radius:18px}.wx-search{flex-wrap:wrap;border-radius:18px;padding:8px}.wx-search input{flex-basis:100%}.weather-page .wx-btn{width:100%}.day{grid-template-columns:auto 38px minmax(0,1fr) auto}}
@media(prefers-reduced-motion:reduce){.weather-page::before,.weather-page::after,.wx-ico{animation:none!important}}
</style>
<main class='page weather-page'><div class='wrap'>
  <header class='wx-head'>
    <h1 data-i18n='weatherBlockTitle'>🌦️ Weather station</h1>
    <div class='wx-searchwrap'>
      <form id='wLocForm' class='wx-search' role='search' title='Change weather location' data-i18n-title='weatherLocTip'>
        <input id='wLocInput' type='search' maxlength='64' autocomplete='off' placeholder='Search for a city…' data-i18n-placeholder='weatherLocPh' title='Search a city to change the weather location' data-i18n-title='weatherLocTip'>
        <button id='wLocSearch' type='submit' class='btn wx-btn' data-i18n='weatherLocBtn' title='Search city' data-i18n-title='weatherLocBtn'>🔍 Search</button>
      </form>
      <div id='wLocResults' class='wx-results' hidden></div>
    </div>
    <button id='wLocAuto' type='button' class='btn wx-autobtn' data-i18n='weatherLocAuto' title='Use the current Wi-Fi IP location' data-i18n-title='weatherLocAutoTip'>📍 Current location</button>
  </header>
  <div class='wx-layout'>
    <div class='wx-col'>
      <section class='wx-card wx-hero' title='Outdoor forecast for the selected location (Open-Meteo)' data-i18n-title='weatherOutdoorTip'>
        <div class='wx-herohead'>
          <div class='wx-loc' id='wLoc' title='Location from Wi-Fi IP geolocation or city search' data-i18n-title='weatherLocationTip' data-i18n='weatherLocationOffline'>Location not available</div>
          <div class='wx-clock' title='Time synced by NTP' data-i18n-title='weatherClockTip'><strong id='wClock'>--:--:--</strong><span id='wDate'>--</span></div>
        </div>
        <div class='wx-nowrow'>
          <div class='wx-tempcol'>
            <div class='wx-outtemp' id='wOutTemp'>--</div>
            <div class='wx-cond'><span class='cond' id='wOutCond' data-i18n='weatherOutdoorUnavailable'>Outdoor forecast unavailable</span></div>
          </div>
          <div class='wx-iconbox'><span id='wOutIcon' class='wx-ico big ic-cloud'>⛅</span></div>
          <div class='wx-outdetails'>
            <div class='wx-od'><span>💧</span><div><b id='wOutHum'>--</b><small data-i18n='weatherHumidity'>Humidity</small></div></div>
            <div class='wx-od'><span>🧭</span><div><b id='wOutPress'>--</b><small data-i18n='weatherPressure'>Pressure</small></div></div>
            <div class='wx-od'><span>🌅</span><div><b id='wSunrise'>--:--</b><small data-i18n='weatherSunrise'>Sunrise</small></div></div>
            <div class='wx-od'><span>🌇</span><div><b id='wSunset'>--:--</b><small data-i18n='weatherSunset'>Sunset</small></div></div>
          </div>
        </div>
      </section>

      <section class='wx-card wx-indoor' title='Indoor (build sensor)' data-i18n-title='weatherIndoorTitle'>
        <h2 data-i18n='weatherIndoorTitle'>🏠 Indoor (build sensor)</h2>
        <div id='wSts' class='wsts wx-wsts'></div>
        <div class='wcards'>
          <div class='wcard' title='Temperature' data-i18n-title='weatherTemp'><div class='wlbl' data-i18n='weatherTemp'>Temperature</div><div class='wval' id='wTemp'>--</div></div>
          <div class='wcard' title='Humidity' data-i18n-title='weatherHumidity'><div class='wlbl' data-i18n='weatherHumidity'>Humidity</div><div class='wval' id='wHum'>--</div></div>
          <div class='wcard' title='Pressure' data-i18n-title='weatherPressure'><div class='wlbl' data-i18n='weatherPressure'>Pressure</div><div class='wval' id='wPress'>--</div></div>
        </div>
        <div class='wmini'>
          <div class='wcard' title='Dew point' data-i18n-title='weatherDewPoint'><div class='wlbl' data-i18n='weatherDewPoint'>Dew point</div><div class='wval sm' id='wDew'>--</div></div>
          <div class='wcard' title='Heat index' data-i18n-title='weatherHeatIndex'><div class='wlbl' data-i18n='weatherHeatIndex'>Heat index</div><div class='wval sm' id='wHeat'>--</div></div>
          <div class='wcard' title='Temperature trend' data-i18n-title='weatherTrend'><div class='wlbl'>🌡️ <span data-i18n='weatherTemp'>Temperature</span> · <span data-i18n='weatherTrend'>Trend</span></div><div class='wval sm' id='wTrendT'>--</div></div>
          <div class='wcard' title='Pressure trend' data-i18n-title='weatherTrend'><div class='wlbl'>🧭 <span data-i18n='weatherPressure'>Pressure</span> · <span data-i18n='weatherTrend'>Trend</span></div><div class='wval sm' id='wTrendP'>--</div></div>
          <div class='wcard' title='Temperature change in 30 minutes' data-i18n-title='weatherTrend30'><div class='wlbl' data-i18n='weatherTrend30'>ΔT 30 min</div><div class='wval sm' id='wTrend30'>--</div></div>
          <div class='wcard' title='Temperature change in 1 hour' data-i18n-title='weatherTrend60'><div class='wlbl' data-i18n='weatherTrend60'>ΔT 1 h</div><div class='wval sm' id='wTrend60'>--</div></div>
          <div class='wcard' title='Sensor probes' data-i18n-title='weatherProbes'><div class='wlbl' data-i18n='weatherProbes'>Probes</div><div class='wval sm' id='wProbes'>--</div></div>
        </div>
      </section>

      <section class='wx-card wx-history'>
        <div class='wx-histhead'>
          <h2 data-i18n='weatherHistoryTitle'>📊 History</h2>
          <select id='wRange' class='wx-range' title='Weather history range' data-i18n-title='weatherRangeTip'>
            <option value='24h' data-i18n='weatherRange24h'>24 h</option>
            <option value='7d' data-i18n='weatherRange7d'>7 d</option>
          </select>
        </div>
        <div class='wcards wstats'>
          <div class='wcard' title='Temperature stats' data-i18n-title='weatherStatsTemp'><div class='wlbl' data-i18n='weatherStatsTemp'>Temperature stats</div><div class='wval sm' id='wStatsT'>--</div></div>
          <div class='wcard' title='Humidity stats' data-i18n-title='weatherStatsHum'><div class='wlbl' data-i18n='weatherStatsHum'>Humidity stats</div><div class='wval sm' id='wStatsH'>--</div></div>
          <div class='wcard' title='Pressure stats' data-i18n-title='weatherStatsPress'><div class='wlbl' data-i18n='weatherStatsPress'>Pressure stats</div><div class='wval sm' id='wStatsP'>--</div></div>
        </div>
      </section>
    </div>

    <aside class='wx-card wx-week' title='Forecast' data-i18n-title='weatherForecast'>
      <h2 data-i18n='weatherForecast'>📅 Forecast</h2>
      <div id='wForecast'><div class='empty' data-i18n='weatherOutdoorUnavailable'>Outdoor forecast unavailable</div></div>
    </aside>
  </div>
</div></main>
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
  function iconClass(code) {
    if (code === 0) return 'ic-sun';
    if (code === 1 || code === 2) return 'ic-partly';
    if (code === 3) return 'ic-cloud';
    if (code === 45 || code === 48) return 'ic-fog';
    if (code >= 51 && code <= 57) return 'ic-drizzle';
    if ((code >= 61 && code <= 67) || (code >= 80 && code <= 82)) return 'ic-rain';
    if (code >= 71 && code <= 77) return 'ic-snow';
    if (code >= 95) return 'ic-storm';
    return 'ic-cloud';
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
  function fetchJson(url, opts) {
    return fetch(url, opts || { cache: 'no-store' }).then(function (r) {
      if (!r.ok) throw new Error('HTTP ' + r.status);
      return r.json();
    });
  }
  function loadNow() {
    return fetchJson('/api/weather/now').then(function (d) { renderNow(d); return d; })
      .catch(function () { renderNow(null); return null; });
  }
  var customLoc = null;
  function loadStoredLoc() {
    try {
      var raw = localStorage.getItem('weather_loc');
      if (!raw) return;
      var o = JSON.parse(raw);
      if (o && isFinite(Number(o.lat)) && isFinite(Number(o.lon)) && o.name) {
        customLoc = { lat: Number(o.lat), lon: Number(o.lon), name: String(o.name), country: String(o.country || ''), admin1: String(o.admin1 || '') };
      }
    } catch (e) { customLoc = null; }
  }
  function saveStoredLoc() {
    try {
      if (customLoc) localStorage.setItem('weather_loc', JSON.stringify(customLoc));
      else localStorage.removeItem('weather_loc');
    } catch (e) {}
  }
  function customLocLabel() {
    if (!customLoc) return '';
    var x = customLoc.name;
    if (customLoc.admin1 && customLoc.admin1 !== x) x += ', ' + customLoc.admin1;
    if (customLoc.country) x += ' (' + customLoc.country + ')';
    return '\uD83D\uDCCD ' + x;
  }
  function outdoorUrl() {
    return customLoc ? ('/api/weather/outdoor?lat=' + encodeURIComponent(customLoc.lat) + '&lon=' + encodeURIComponent(customLoc.lon)) : '/api/weather/outdoor';
  }
  function renderOutdoor(d) {
    if (!d || !d.ok) {
      el('wOutTemp').textContent = '--';
      el('wOutIcon').textContent = '\u26C5';
      el('wOutIcon').className = 'wx-ico big ic-cloud';
      el('wOutCond').textContent = tr('weatherOutdoorUnavailable', 'Outdoor forecast unavailable');
      el('wLoc').textContent = customLoc ? customLocLabel() : tr('weatherLocationOffline', 'Location not available');
      el('wOutHum').textContent = '--';
      el('wOutPress').textContent = '--';
      el('wSunrise').textContent = '--:--';
      el('wSunset').textContent = '--:--';
      el('wForecast').innerHTML = '<div class="empty">' + tr('weatherOutdoorUnavailable', 'Outdoor forecast unavailable') + '</div>';
      return;
    }
    var loc = d.location || {}, cur = d.current || {};
    el('wLoc').textContent = customLoc ? customLocLabel() : (loc.city ? '\uD83D\uDCCD ' + loc.city + (loc.country ? ' (' + loc.country + ')' : '') : tr('weatherLocationOffline', 'Location not available'));
    el('wOutTemp').textContent = fmt(cur.temp_c, '\u00B0C');
    el('wOutIcon').textContent = conditionIcon(cur.weather_code, cur.is_day);
    el('wOutIcon').className = 'wx-ico big ' + iconClass(cur.weather_code);
    el('wOutCond').textContent = conditionText(cur.weather_code);
    el('wOutHum').textContent = fmt(cur.humidity_pct, ' %');
    el('wOutPress').textContent = fmt(cur.pressure_hpa, ' hPa');
    el('wSunrise').textContent = cur.sunrise || '--:--';
    el('wSunset').textContent = cur.sunset || '--:--';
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
        '<span class="ic wx-ico ' + iconClass(it.weather_code) + '">' + conditionIcon(it.weather_code, true) + '</span>' +
        '<span class="cd">' + conditionText(it.weather_code) + '</span>' +
        '<span class="rng">' + (isNaN(it.max_c) ? '--' : Math.round(it.max_c) + '\u00b0') + ' / ' + (isNaN(it.min_c) ? '--' : Math.round(it.min_c) + '\u00b0') + '</span></div>';
    }
    el('wForecast').innerHTML = html;
  }
  function loadOutdoor() {
    return fetchJson(outdoorUrl()).then(function (d) { renderOutdoor(d); return d; })
      .catch(function () { renderOutdoor(null); return null; });
  }
  var locResults = [];
  function hideLocResults() { var box = el('wLocResults'); if (!box) return; box.hidden = true; box.innerHTML = ''; locResults = []; }
  function showLocMsg(text) {
    var box = el('wLocResults'); if (!box) return;
    locResults = [];
    box.innerHTML = '';
    var d = document.createElement('div');
    d.className = 'wx-empty';
    d.textContent = text;
    box.appendChild(d);
    box.hidden = false;
  }
  function renderLocResults(list) {
    locResults = list || [];
    var box = el('wLocResults'); if (!box) return;
    box.innerHTML = '';
    if (!locResults.length) { showLocMsg(tr('weatherLocNone', 'No city found')); return; }
    locResults.forEach(function (r) {
      var b = document.createElement('button');
      b.type = 'button';
      b.className = 'wx-res';
      b.title = tr('weatherLocUse', 'Use this location');
      var nm = document.createElement('strong');
      nm.textContent = String(r.name || '');
      b.appendChild(nm);
      var subText = [r.admin1, r.country].filter(function (x) { return x && String(x).trim(); }).join(', ');
      if (subText) { var sp = document.createElement('span'); sp.textContent = subText; b.appendChild(sp); }
      b.addEventListener('click', function () { chooseLocation(r); });
      box.appendChild(b);
    });
    box.hidden = false;
  }
  function chooseLocation(r) {
    if (!r || !isFinite(Number(r.lat)) || !isFinite(Number(r.lon))) return;
    customLoc = { lat: Number(r.lat), lon: Number(r.lon), name: String(r.name || ''), country: String(r.country || ''), admin1: String(r.admin1 || '') };
    saveStoredLoc();
    hideLocResults();
    el('wLocInput').value = customLoc.name;
    loadOutdoor();
  }
  function searchLocation(ev) {
    if (ev && ev.preventDefault) ev.preventDefault();
    var q = String(el('wLocInput').value || '').trim();
    if (q.length < 2) return;
    showLocMsg(tr('weatherLocSearching', 'Searching…'));
    fetchJson('/api/weather/geocode', {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify({ q: q })
    }).then(function (j) {
      if (!j || !j.ok) throw new Error('bad');
      renderLocResults(j.results || []);
    }).catch(function () { showLocMsg(tr('weatherLocFail', 'Search failed')); });
  }
  if (el('wLocForm')) el('wLocForm').addEventListener('submit', searchLocation);
  if (el('wLocInput')) el('wLocInput').addEventListener('input', function () { if (locResults.length) hideLocResults(); });
  if (el('wLocAuto')) el('wLocAuto').addEventListener('click', function () {
    customLoc = null;
    saveStoredLoc();
    el('wLocInput').value = '';
    hideLocResults();
    loadOutdoor();
  });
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
      histEmpty = !samples.length; updateStatus();
      return samples;
    }).catch(function () { histEmpty = true; updateStatus(); return []; });
  }
  el('wRange').addEventListener('change', function () {
    try { localStorage.setItem('weather_range', selectedRange()); } catch (e) {}
    loadHistory();
  });
  try { var savedRange = localStorage.getItem('weather_range'); if (savedRange === '7d') el('wRange').value = '7d'; } catch (e) {}
  loadStoredLoc();
  if (customLoc && el('wLocInput')) el('wLocInput').value = customLoc.name;
  tickClock();
  setInterval(tickClock, 1000);
  loadNow();
  loadHistory();
  loadOutdoor();
  setInterval(loadNow, 30000);
  setInterval(loadOutdoor, 600000);
})();
</script>)WEATHER";
