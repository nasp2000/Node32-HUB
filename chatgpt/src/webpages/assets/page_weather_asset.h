#pragma once
// page_weather_asset.h — dedicated /weather station dashboard (PROGMEM HTML fragment).
// Full-screen local dashboard: animated sky background, 3D raised cards, outdoor
// forecast (IP location or city search + Open-Meteo), editable city search,
// indoor build sensor readings, period stats, 5-day forecast, animated icons.
// No Home/Save buttons, no charts, no CSV.
static const char PAGE_WEATHER[] PROGMEM = R"WEATHER(<style>
html:has(.weather-page),body:has(.weather-page){height:100%;margin:0;padding:0;overflow:hidden;background:#041225}
.weather-page{position:relative;width:100vw!important;max-width:none!important;height:100vh;height:100dvh;min-height:0;margin:0!important;padding:0!important;overflow:hidden;color:#eaf6ff;background:radial-gradient(circle at 18% 12%,#0d4d7e 0%,#06264c 38%,#03142c 78%);isolation:isolate;transition:background .8s ease}
.weather-page.wx-day{background:radial-gradient(circle at 80% 6%,rgba(255,216,120,.24),transparent 30%),linear-gradient(158deg,#06305e 0%,#0b4a7a 46%,#082e58 100%)}
.weather-page.wx-night{background:radial-gradient(circle at 80% 6%,rgba(173,216,255,.15),transparent 28%),linear-gradient(158deg,#020817 0%,#071c38 50%,#030b1b 100%)}
.weather-page.bg-rain,.weather-page.bg-storm{background:radial-gradient(circle at 18% 8%,#123d63 0%,#071d38 42%,#031021 100%)}
.weather-page.bg-cloud,.weather-page.bg-fog{background:linear-gradient(160deg,#27455f 0%,#132c46 50%,#081a30 100%)}
.weather-page.bg-snow{background:linear-gradient(160deg,#4b6a85 0%,#1b3550 52%,#071a2e 100%)}
.weather-page.wx-night.bg-rain,.weather-page.wx-night.bg-storm{background:radial-gradient(circle at 18% 8%,#0b2740 0%,#051426 45%,#010812 100%)}
.wx-bg{position:absolute;inset:0;z-index:0;overflow:hidden;pointer-events:none}
.wx-bg span,.wx-bg i{position:absolute;display:block}
.wx-bg-stars{inset:0;background-image:radial-gradient(circle,rgba(255,255,255,.9) 1px,transparent 1.6px),radial-gradient(circle,rgba(191,219,254,.7) 1px,transparent 1.5px);background-size:90px 90px,140px 140px;background-position:0 0,40px 60px;opacity:0;transition:opacity .8s;animation:wxTwinkle 4.5s ease-in-out infinite alternate}
.wx-bg-sun{top:5%;right:8%;width:clamp(64px,6.5vw,112px);height:clamp(64px,6.5vw,112px);border-radius:50%;background:radial-gradient(circle,#fffbe0 0%,#ffd54a 38%,rgba(255,190,40,.35) 62%,transparent 72%);filter:drop-shadow(0 0 32px rgba(255,205,80,.75));opacity:0;transition:opacity .8s,background .8s}
.wx-bg-sun::before{content:"";position:absolute;inset:-75%;border-radius:50%;background:repeating-conic-gradient(from 0deg,rgba(255,223,130,.34) 0deg 5deg,transparent 5deg 20deg);animation:wxSunRays 30s linear infinite;z-index:-1;filter:blur(1px)}
.wx-bg-clouds{inset:0;opacity:0;transition:opacity .8s}
.wx-bg-clouds i{top:8%;left:-35%;width:clamp(260px,27vw,500px);height:clamp(90px,10vw,170px);border-radius:999px;background:radial-gradient(ellipse at 35% 45%,rgba(255,255,255,.48),rgba(190,220,245,.18) 55%,transparent 72%);filter:blur(16px);animation:wxCloudMove 46s linear infinite}
.wx-bg-clouds i:nth-child(2){top:34%;width:clamp(340px,35vw,640px);height:clamp(110px,12vw,210px);animation-duration:66s;animation-delay:-20s;opacity:.8}
.wx-bg-clouds i:nth-child(3){top:58%;width:clamp(300px,30vw,560px);height:clamp(100px,11vw,190px);animation-duration:54s;animation-delay:-34s;opacity:.55}
.wx-bg-rain,.wx-bg-rain2{inset:-20% -10%;opacity:0;transition:opacity .6s;background-image:repeating-linear-gradient(102deg,transparent 0 28px,rgba(173,216,255,.55) 28px 30px,transparent 30px 58px);background-size:120px 120px;animation:wxRainFall .65s linear infinite}
.wx-bg-rain2{background-image:repeating-linear-gradient(102deg,transparent 0 40px,rgba(147,197,253,.32) 40px 41.5px,transparent 41.5px 80px);background-size:160px 180px;animation:wxRainFall2 1.1s linear infinite;animation-delay:-.3s}
.wx-bg-snow{inset:-15% -10%;opacity:0;transition:opacity .6s;background-image:radial-gradient(circle,#fff 2px,transparent 2.6px),radial-gradient(circle,rgba(226,244,255,.75) 1.5px,transparent 2.2px);background-size:70px 110px,110px 150px;background-position:0 0,35px 40px;animation:wxSnowFall 7s linear infinite}
.wx-bg-fog{inset:18% -20%;opacity:0;transition:opacity .8s;background:radial-gradient(ellipse at 30% 50%,rgba(210,228,244,.44),transparent 55%),radial-gradient(ellipse at 75% 45%,rgba(190,215,235,.34),transparent 52%);filter:blur(20px);animation:wxFogDrift 14s ease-in-out infinite alternate}
.wx-bg-wind{inset:0;opacity:0;transition:opacity .6s;background-image:repeating-linear-gradient(168deg,transparent 0 120px,rgba(255,255,255,.15) 120px 122px,transparent 122px 230px);animation:wxWindDrift 8s linear infinite}
.wx-bg-flash{inset:0;background:radial-gradient(circle at 62% 14%,rgba(255,255,255,.9),transparent 46%);opacity:0}
.weather-page.is-breezy .wx-bg-wind{opacity:.38}
.weather-page.is-windy .wx-bg-wind{opacity:.72}
.weather-page.is-windy .wx-bg-clouds i{animation-duration:25s}
.weather-page.wx-night .wx-bg-sun{opacity:.72;background:radial-gradient(circle,#f8fbff 0%,#dbeafe 40%,rgba(191,219,254,.28) 65%,transparent 75%);filter:drop-shadow(0 0 24px rgba(191,219,254,.62))}
.weather-page.wx-night .wx-bg-sun::before{opacity:.18}
.weather-page.wx-night .wx-bg-stars{opacity:.85}
.weather-page.wx-night.bg-clear .wx-bg-sun{opacity:.95}
.weather-page.bg-clear.wx-day .wx-bg-sun{opacity:1}
.weather-page.bg-partly.wx-day .wx-bg-sun{opacity:.85}
.weather-page.bg-partly .wx-bg-clouds{opacity:.72}
.weather-page.bg-cloud .wx-bg-clouds,.weather-page.bg-rain .wx-bg-clouds,.weather-page.bg-fog .wx-bg-clouds,.weather-page.bg-snow .wx-bg-clouds,.weather-page.bg-storm .wx-bg-clouds{opacity:1}
.weather-page.bg-rain .wx-bg-rain,.weather-page.bg-storm .wx-bg-rain{opacity:.85}
.weather-page.bg-rain .wx-bg-rain2,.weather-page.bg-storm .wx-bg-rain2{opacity:.7}
.weather-page.bg-drizzle .wx-bg-rain{opacity:.45}
.weather-page.bg-snow .wx-bg-snow{opacity:.85}
.weather-page.bg-fog .wx-bg-fog{opacity:.92}
.weather-page.bg-storm .wx-bg-flash{animation:wxLightning 5s linear infinite}
@keyframes wxSunRays{0%{transform:rotate(0deg)}100%{transform:rotate(360deg)}}
@keyframes wxCloudMove{0%{transform:translateX(-8vw)}100%{transform:translateX(138vw)}}
@keyframes wxRainFall{0%{background-position:0 0}100%{background-position:-68px 120px}}
@keyframes wxRainFall2{0%{background-position:0 0}100%{background-position:-72px 180px}}
@keyframes wxSnowFall{0%{background-position:0 0,35px 40px}100%{background-position:20px 110px,55px 190px}}
@keyframes wxFogDrift{0%{transform:translateX(-6%)}100%{transform:translateX(6%)}}
@keyframes wxWindDrift{0%{background-position:0 0}100%{background-position:160px -40px}}
@keyframes wxTwinkle{0%{opacity:.55}100%{opacity:.95}}
@keyframes wxLightning{0%,86%,100%{opacity:0}88%{opacity:.75}89%{opacity:.12}90.5%{opacity:.55}92%{opacity:0}}
.weather-page *{box-sizing:border-box}
.weather-page::before,.weather-page::after{content:"";position:absolute;inset:-28%;z-index:0;pointer-events:none;will-change:transform}
.weather-page::before{background:radial-gradient(circle at 24% 34%,rgba(56,189,248,.38),transparent 34%),radial-gradient(circle at 78% 18%,rgba(129,140,248,.30),transparent 32%),radial-gradient(circle at 56% 82%,rgba(45,212,191,.22),transparent 40%);filter:blur(34px);animation:wxAurora 24s ease-in-out infinite alternate}
.weather-page::after{background:repeating-linear-gradient(118deg,rgba(255,255,255,.045) 0 2px,transparent 2px 96px),radial-gradient(circle at 70% 70%,rgba(125,211,252,.12),transparent 45%);mix-blend-mode:screen;animation:wxDrift 20s linear infinite}
@keyframes wxAurora{0%{transform:translate3d(-3%,-2%,0) scale(1.04) rotate(0deg)}100%{transform:translate3d(3%,2%,0) scale(1.14) rotate(4deg)}}
@keyframes wxDrift{0%{transform:translate3d(0,0,0)}100%{transform:translate3d(-96px,-44px,0)}}
.weather-page .wrap{position:relative;z-index:1;display:flex;flex-direction:column;max-width:none!important;width:100%!important;height:100%;margin:0!important;padding:12px 18px 14px!important;box-sizing:border-box;overflow:hidden}
.weather-page h1{margin:0;font-size:20px;color:#f4fbff;display:flex;align-items:center;gap:8px;white-space:nowrap}
.weather-page :focus-visible{outline:2px solid #7dd3fc;outline-offset:2px}
.wx-head{display:grid;grid-template-columns:auto minmax(220px,1fr) auto;gap:12px;align-items:center;margin:0 0 12px;flex:0 0 auto}
.wx-searchwrap{position:relative;min-width:0}
.wx-search{display:flex;gap:8px;align-items:center;background:rgba(5,22,44,.40);border:1px solid rgba(180,225,255,.38);border-radius:999px;padding:6px 6px 6px 16px;box-shadow:0 12px 26px rgba(0,7,18,.32),inset 0 1px 0 rgba(255,255,255,.22);backdrop-filter:blur(5px);-webkit-backdrop-filter:blur(5px)}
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
.wx-layout{display:grid;grid-template-columns:minmax(0,1.1fr) minmax(0,1.12fr) minmax(0,.9fr);gap:14px;align-items:stretch;perspective:1400px;flex:1 1 auto;min-height:0;overflow:hidden}
.wx-card{position:relative;display:flex;flex-direction:column;min-width:0;min-height:0;overflow:hidden;border-radius:22px;padding:16px 18px;background:linear-gradient(145deg,rgba(22,78,124,.38),rgba(4,20,42,.48));border:1px solid rgba(195,232,255,.38);box-shadow:0 24px 44px rgba(1,8,20,.5),0 8px 16px rgba(1,8,20,.32),inset 0 2px 0 rgba(255,255,255,.3),inset 0 -3px 0 rgba(0,0,0,.32);transform:translateZ(14px);backdrop-filter:blur(2px) saturate(1.1);-webkit-backdrop-filter:blur(2px) saturate(1.1);text-shadow:0 1px 2px rgba(0,8,20,.55)}
.wx-card::before{content:"";position:absolute;inset:1px;border-radius:inherit;border-top:1px solid rgba(255,255,255,.28);box-shadow:inset 0 0 0 1px rgba(255,255,255,.05);pointer-events:none}
.wx-card h2{margin:0 0 10px;font-size:15px;color:#e7f5ff;font-weight:700;display:flex;align-items:center;gap:7px;text-shadow:0 1px 0 rgba(0,0,0,.35)}
.wx-herohead{display:flex;align-items:center;justify-content:space-between;gap:12px;flex-wrap:wrap;margin-bottom:8px;flex:0 0 auto}
.wx-loc{font-size:14px;color:#b9dcf5;font-weight:600;min-width:0;overflow-wrap:anywhere}
.wx-clock{text-align:right;line-height:1.15}
.wx-clock strong{display:block;font-size:18px;color:#fff;letter-spacing:.4px}
.wx-clock span{font-size:11px;color:#a9cbe8}
.wx-nowrow{display:grid;grid-template-columns:minmax(0,1fr) auto;grid-template-rows:minmax(0,1fr) auto;gap:12px 16px;align-items:center;flex:1 1 auto;min-height:0}
.wx-tempcol{min-width:0}
.wx-outtemp{font-size:clamp(58px,7.6vw,118px);line-height:1;font-weight:800;letter-spacing:-2px;color:#fff;text-shadow:0 10px 26px rgba(0,10,28,.55),0 1px 0 rgba(255,255,255,.28)}
.wx-cond{margin-top:8px;font-size:clamp(15px,1.3vw,21px);color:#d6ecff}
.wx-today{margin-top:8px;display:inline-flex;align-items:center;gap:8px;padding:4px 10px;border-radius:999px;background:rgba(5,24,48,.42);border:1px solid rgba(180,225,255,.26);font-size:12px;color:#d6ecff}
.wx-today b{color:#fff;font-size:14px}
.wx-iconbox{display:flex;align-items:center;justify-content:center;min-width:96px}
.wx-ico{display:inline-block;line-height:1;will-change:transform;filter:drop-shadow(0 10px 14px rgba(0,8,22,.4))}
.wx-ico.big{font-size:clamp(76px,9.6vw,164px)}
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
.wx-outdetails{grid-column:1 / -1;display:grid;grid-template-columns:repeat(3,minmax(0,1fr));gap:8px;margin-top:2px}
.wx-od{display:flex;align-items:center;gap:8px;padding:10px 11px;border-radius:12px;background:linear-gradient(145deg,rgba(110,195,245,.16),rgba(4,18,38,.34));border:1px solid rgba(180,225,255,.24);box-shadow:inset 0 1px 0 rgba(255,255,255,.18),0 6px 12px rgba(0,6,16,.22)}
.wx-od b{display:block;font-size:clamp(13px,1vw,17px);color:#fff}
.wx-od small{display:block;font-size:11px;color:#bfdcf4}
.wx-od span{font-size:21px}
.wx-wsts{font-size:12px;color:#ffd166;min-height:16px;margin:-4px 0 8px}
.wcards{display:grid;grid-template-columns:repeat(3,minmax(0,1fr));gap:10px;flex:0 0 auto}
.wcard{position:relative;display:flex;flex-direction:column;justify-content:center;min-width:0;border-radius:14px;padding:12px 13px;background:linear-gradient(145deg,rgba(125,211,252,.16),rgba(4,18,40,.32));border:1px solid rgba(180,225,255,.26);box-shadow:0 12px 20px rgba(0,8,20,.30),inset 0 1px 0 rgba(255,255,255,.26),inset 0 -2px 0 rgba(0,0,0,.22);transform:translateZ(8px)}
.wlbl{font-size:11px;color:#c4e0f6;margin-bottom:4px;line-height:1.25;overflow:hidden;text-overflow:ellipsis}
.wval{font-size:clamp(22px,2.3vw,38px);font-weight:700;color:#fff;line-height:1.15;word-break:break-word;text-shadow:0 2px 6px rgba(0,8,20,.6)}
.wval.sm{font-size:clamp(14px,1.35vw,21px)}
.wcards .wval{font-size:clamp(24px,2.6vw,42px)}
.wmini{display:grid;grid-template-columns:repeat(2,minmax(0,1fr));grid-auto-rows:minmax(0,1fr);gap:8px;margin-top:10px;flex:1 1 auto;min-height:0}
.wmini .wcard{padding:9px 12px}
.wmini .wcard:last-child{grid-column:1 / -1}
.wx-week{display:flex;flex-direction:column;min-width:0;min-height:0}
.wx-week #wForecast{display:flex;flex-direction:column;gap:8px;flex:1 1 auto;min-height:0;overflow:hidden}
.day{display:grid;grid-template-columns:auto 46px minmax(0,1fr) auto;align-items:center;gap:8px;padding:8px 11px;border-radius:14px;margin-top:0;flex:1 1 0;min-height:0;background:linear-gradient(145deg,rgba(125,211,252,.14),rgba(4,18,40,.34));border:1px solid rgba(180,225,255,.22);box-shadow:0 8px 16px rgba(0,7,18,.22),inset 0 1px 0 rgba(255,255,255,.2)}
.day .d{font-size:clamp(11px,0.9vw,14px);color:#c4e0f6;line-height:1.25}
.day .ic{font-size:clamp(27px,2.7vw,46px);justify-self:center}
.day .cd{font-size:clamp(13px,1.15vw,19px);color:#f4fbff;min-width:0;overflow:hidden;text-overflow:ellipsis;white-space:nowrap}
.day .rng{font-size:clamp(12px,1.05vw,17px);font-weight:700;color:#fff;white-space:nowrap;text-shadow:0 1px 3px rgba(0,8,20,.5)}
.empty{padding:16px 10px;text-align:center;color:#a9cbe8;font-size:13px}
.wx-week .empty{text-align:left;padding:8px 2px}
@media(max-width:1100px){.weather-page .wrap{padding:8px 10px!important}.wx-head{grid-template-columns:auto minmax(160px,1fr) auto;gap:8px}.wx-layout{gap:8px}.wx-card{padding:10px;border-radius:16px}.wx-outdetails{grid-template-columns:repeat(4,minmax(0,1fr));gap:5px}.wx-od{padding:5px;gap:4px}.wx-od span{font-size:14px}.wx-od b{font-size:11px}.wx-od small{font-size:9px}.wx-search{padding:4px 4px 4px 10px}.weather-page .wx-btn,.weather-page .wx-autobtn{padding:7px 10px!important;font-size:11px!important}.wx-card h2{font-size:13px;margin-bottom:6px}.wcards,.wmini{gap:5px}.wcard{padding:6px 7px}.day{grid-template-columns:auto 30px minmax(0,1fr) auto;padding:5px 6px;gap:4px}.day .ic{font-size:20px}.wx-nowrow{gap:8px}}
@media(prefers-reduced-motion:reduce){.weather-page::before,.weather-page::after,.wx-ico,.wx-bg *{animation:none!important}}
</style>
<main class='page weather-page wx-day bg-cloud'>
<div class='wx-bg' aria-hidden='true'>
  <span class='wx-bg-stars'></span>
  <span class='wx-bg-sun'></span>
  <span class='wx-bg-clouds'><i></i><i></i><i></i></span>
  <span class='wx-bg-rain'></span>
  <span class='wx-bg-rain2'></span>
  <span class='wx-bg-snow'></span>
  <span class='wx-bg-fog'></span>
  <span class='wx-bg-wind'></span>
  <span class='wx-bg-flash'></span>
</div>
<div class='wrap'>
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
    <section class='wx-card wx-hero' title='Outdoor forecast for the selected location (Open-Meteo)' data-i18n-title='weatherOutdoorTip'>
      <div class='wx-herohead'>
        <div class='wx-loc' id='wLoc' title='Location from Wi-Fi IP geolocation or city search' data-i18n-title='weatherLocationTip' data-i18n='weatherLocationOffline'>Location not available</div>
        <div class='wx-clock' title='Time synced by NTP' data-i18n-title='weatherClockTip'><strong id='wClock'>--:--:--</strong><span id='wDate'>--</span></div>
      </div>
      <div class='wx-nowrow'>
        <div class='wx-tempcol'>
          <div class='wx-outtemp' id='wOutTemp'>--</div>
          <div class='wx-cond'><span class='cond' id='wOutCond' data-i18n='weatherOutdoorUnavailable'>Outdoor forecast unavailable</span></div>
          <div class='wx-today' title='Today high and low temperature' data-i18n-title='weatherTodayTip'><span data-i18n='weatherToday'>Today</span> <b id='wOutRange'>-- / --</b></div>
        </div>
        <div class='wx-iconbox'><span id='wOutIcon' class='wx-ico big ic-cloud'>⛅</span></div>
        <div class='wx-outdetails'>
          <div class='wx-od'><span>💧</span><div><b id='wOutHum'>--</b><small data-i18n='weatherHumidity'>Humidity</small></div></div>
          <div class='wx-od'><span>🧭</span><div><b id='wOutPress'>--</b><small data-i18n='weatherPressure'>Pressure</small></div></div>
          <div class='wx-od'><span>🌅</span><div><b id='wSunrise'>--:--</b><small data-i18n='weatherSunrise'>Sunrise</small></div></div>
          <div class='wx-od'><span>🌇</span><div><b id='wSunset'>--:--</b><small data-i18n='weatherSunset'>Sunset</small></div></div>
          <div class='wx-od'><span>🌡️</span><div><b id='wOutFeels'>--</b><small data-i18n='weatherFeels'>Feels like</small></div></div>
          <div class='wx-od'><span>💨</span><div><b id='wOutWind'>--</b><small data-i18n='weatherWind'>Wind</small></div></div>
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
  var nowInvalid = false;
  function updateStatus() {
    var s = el('wSts'); if (!s) return;
    s.textContent = nowInvalid ? tr('weatherInvalid', 'Invalid sensor') : '';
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
  function applyWeatherBg(cur) {
    var page = document.querySelector('.weather-page'); if (!page) return;
    var code = Number(cur && cur.weather_code);
    if (!isFinite(code)) code = 3;
    var night = !!(cur && cur.is_day === false);
    var cond = 'cloud';
    if (code === 0) cond = 'clear';
    else if (code === 1 || code === 2) cond = 'partly';
    else if (code === 45 || code === 48) cond = 'fog';
    else if (code >= 51 && code <= 57) cond = 'drizzle';
    else if ((code >= 61 && code <= 67) || (code >= 80 && code <= 82)) cond = 'rain';
    else if (code >= 71 && code <= 77) cond = 'snow';
    else if (code >= 95) cond = 'storm';
    else if (code === 3) cond = 'cloud';
    ['wx-day','wx-night','bg-clear','bg-partly','bg-cloud','bg-fog','bg-drizzle','bg-rain','bg-snow','bg-storm','is-breezy','is-windy'].forEach(function (c) { page.classList.remove(c); });
    page.classList.add(night ? 'wx-night' : 'wx-day', 'bg-' + cond);
    var wind = Number(cur && cur.wind_kmh);
    if (isFinite(wind)) {
      if (wind >= 28) page.classList.add('is-windy');
      else if (wind >= 8) page.classList.add('is-breezy');
    }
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
      if (el('wOutRange')) el('wOutRange').textContent = '-- / --';
      if (el('wOutFeels')) el('wOutFeels').textContent = '--';
      if (el('wOutWind')) el('wOutWind').textContent = '--';
      applyWeatherBg({ weather_code: 3, is_day: true, wind_kmh: 0 });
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
    if (el('wOutFeels')) el('wOutFeels').textContent = fmt(cur.feels_c, ' \u00b0C');
    if (el('wOutWind')) el('wOutWind').textContent = fmt(cur.wind_kmh, ' km/h');
    applyWeatherBg(cur);
    var dailyList = d.daily || [];
    var today = dailyList[0];
    if (el('wOutRange')) el('wOutRange').textContent = (today && isFinite(today.max_c) && isFinite(today.min_c)) ? (Math.round(today.max_c) + '\u00b0 / ' + Math.round(today.min_c) + '\u00b0') : '-- / --';
    var list = dailyList.slice(0, 6);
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
  loadStoredLoc();
  if (customLoc && el('wLocInput')) el('wLocInput').value = customLoc.name;
  tickClock();
  setInterval(tickClock, 1000);
  loadNow();
  loadOutdoor();
  setInterval(loadNow, 30000);
  setInterval(loadOutdoor, 600000);
})();
</script>)WEATHER";
