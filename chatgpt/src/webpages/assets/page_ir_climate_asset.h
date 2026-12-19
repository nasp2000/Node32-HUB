#pragma once
// page_ir_climate_asset.h — /ir climate control page (PROGMEM fragment).
#include "../../feature_flags.h"

static const char PAGE_IR_CLIMATE[] PROGMEM = R"IRCLIMATE(<style>
.ir-climate .wrap{max-width:1100px;margin:0 auto;padding:16px}
.ir-climate h1{margin:0 0 2px;font-size:22px}
.ir-climate .ir-brand-sub{font-size:13px;color:#93c5fd;letter-spacing:.5px;margin-bottom:12px}
.ir-climate .cards{display:grid;grid-template-columns:repeat(auto-fit,minmax(150px,1fr));gap:10px;margin-bottom:12px}
.ir-climate .card{background:var(--panel,#0f172a);border:1px solid var(--bdr,#334155);border-radius:10px;padding:10px}
.ir-climate .lbl{font-size:11px;color:#94a3b8;text-transform:uppercase}
.ir-climate .val{font-size:18px;font-weight:700;color:#e2e8f0;margin-top:2px}
.ir-climate .form-grid{display:grid;grid-template-columns:repeat(auto-fit,minmax(170px,1fr));gap:10px}
.ir-climate .form-item label{display:block;font-size:12px;color:#94a3b8;margin-bottom:3px}
.ir-climate .form-item input,.ir-climate .form-item select{width:100%;padding:7px;border-radius:6px;border:1px solid #334155;background:#0b1220;color:#e2e8f0}
.ir-climate .actions{display:flex;flex-wrap:wrap;gap:8px;align-items:center;margin-top:10px}
.ir-climate .btn{padding:7px 12px;border-radius:6px;border:1px solid #334155;background:#1e293b;color:#e2e8f0;cursor:pointer}
.ir-climate .btn-primary{background:#1e40af;border-color:#3b82f6;color:#fff}
.ir-climate .hint{font-size:12px;color:#94a3b8;min-height:16px}
</style>
<main class='page ir-climate'><div class='wrap'>
  <div class='actions' style='margin-top:0;margin-bottom:10px'>
    <a href='/' class='btn' data-i18n='btnHome' title='Go to home page' data-i18n-title='otaTipHome'>🏠 Home</a>
    <a href='/ir-config' class='btn' data-i18n='irConfigPageBtn' title='IR configuration' data-i18n-title='irConfigPageBtn'>⚙️ Configuration</a>
  </div>
  <h1 data-i18n='irPageTitle'>🌡️ Climate / IR</h1>
  <div class='ir-brand-sub' data-i18n='irBrandSubtitle'>IR Automation Node</div>
  <div class='cards'>
    <div class='card' title='Temperature' data-i18n-title='irTempLbl'><div class='lbl' data-i18n='irTempLbl'>Temperature</div><div class='val' id='irTemp'>--</div></div>
    <div class='card' title='Humidity' data-i18n-title='irHumLbl'><div class='lbl' data-i18n='irHumLbl'>Humidity</div><div class='val' id='irHum'>--</div></div>
    <div class='card' title='Pressure' data-i18n-title='irPressLbl'><div class='lbl' data-i18n='irPressLbl'>Pressure</div><div class='val' id='irPress'>--</div></div>
    <div class='card' title='Active profile' data-i18n-title='irProfileLbl'><div class='lbl' data-i18n='irProfileLbl'>Active profile</div><div class='val' id='irProfile'>--</div></div>
    <div class='card' title='A/C state' data-i18n-title='irAcStateLbl'><div class='lbl' data-i18n='irAcStateLbl'>A/C state</div><div class='val' id='irAcState'>--</div></div>
    <div class='card' title='Next event' data-i18n-title='irNextEventLbl'><div class='lbl' data-i18n='irNextEventLbl'>Next event</div><div class='val' id='irNext'>None</div></div>
  </div>
  <div class='section-box' style='background:#0f172a;border:1px solid #1e40af;border-radius:10px;padding:14px'>
    <h2 class='section-title' style='margin-top:0;font-size:17px;color:#60a5fa' data-i18n='irRoomTitle'>🏠 Room</h2>
    <p class='hint' data-i18n='irRoomHint'>Quick A/C control and climate reading.</p>
    <div class='form-grid'>
      <div class='form-item'><label for='irSavedProfile' data-i18n='irSavedProfileLbl'>Saved profile</label><select id='irSavedProfile' title='Saved profile' data-i18n-title='irSavedProfileLbl'><option value=''>--</option></select></div>
      <div class='form-item'><label for='irActiveBrand' data-i18n='irActiveBrandLbl'>Active brand</label><select id='irActiveBrand' title='Active brand' data-i18n-title='irActiveBrandLbl'><option value='haier'>Haier</option><option value='bekko'>Beko</option></select></div>
      <div class='form-item'><label for='irTempSet' data-i18n='irTempSetLbl'>Target temperature (°C)</label><input id='irTempSet' type='number' min='16' max='30' step='1' value='24' title='Target temperature (°C)' data-i18n-title='irTempSetLbl'></div>
      <div class='form-item'><label for='irModeSet' data-i18n='irModeSetLbl'>Mode</label><select id='irModeSet' title='Mode' data-i18n-title='irModeSetLbl'><option value='cool' data-i18n='irModeCool'>Cool</option><option value='heat' data-i18n='irModeHeat'>Heat</option><option value='auto' data-i18n='irModeAuto'>Auto</option><option value='dry' data-i18n='irModeDry'>Dry</option><option value='fan' data-i18n='irModeFan'>Fan</option></select></div>
      <div class='form-item'><label for='irFanSet' data-i18n='irFanSetLbl'>Fan</label><select id='irFanSet' title='Fan' data-i18n-title='irFanSetLbl'><option value='auto'>Auto</option><option value='low' data-i18n='irFanLow'>Low</option><option value='med' data-i18n='irFanMed'>Medium</option><option value='high' data-i18n='irFanHigh'>High</option></select></div>
      <div class='form-item'><label for='irSwingSet' data-i18n='irSwingSetLbl'>Swing</label><select id='irSwingSet' title='Swing' data-i18n-title='irSwingSetLbl'><option value='0' data-i18n='irNo'>No</option><option value='1' data-i18n='irYes'>Yes</option></select></div>
    </div>
    <div class='actions'>
      <button id='irPowerOn' class='btn btn-primary' type='button' data-i18n='irBtnPowerOn' title='Power ON' data-i18n-title='irBtnPowerOn'>Power ON</button>
      <button id='irPowerOff' class='btn' type='button' data-i18n='irBtnPowerOff' title='Power OFF' data-i18n-title='irBtnPowerOff'>Power OFF</button>
      <button id='irSendNow' class='btn btn-primary' type='button' data-i18n='irBtnSendNow' title='Send state' data-i18n-title='irBtnSendNow'>Send state</button>
    </div>
    <div class='form-grid' style='margin-top:10px'>
      <div class='form-item'><label for='irOverAction' data-i18n='irOverrideLbl'>Manual override</label><select id='irOverAction' title='Manual override' data-i18n-title='irOverrideLbl'><option value='on' data-i18n='irOverOn'>On</option><option value='off' data-i18n='irOverOff'>Off</option><option value='auto' data-i18n='irOverAuto'>Auto</option></select></div>
    </div>
    <div class='actions'>
      <span class='hint' data-i18n='irOverrideDur'>Duration</span>
      <button id='irOver30' class='btn' type='button' title='30 min' data-i18n-title='irOverrideDur'>30 min</button>
      <button id='irOver60' class='btn' type='button' title='60 min' data-i18n-title='irOverrideDur'>60 min</button>
      <button id='irOver120' class='btn' type='button' title='120 min' data-i18n-title='irOverrideDur'>120 min</button>
    </div>
    <div class='hint' id='irOverMsg'></div>
    <div class='hint' id='irSendMsg'></div>
  </div>
  <div class='actions' style='justify-content:center;margin-top:16px'>
    <button id='irSaveSel' class='btn btn-primary' type='button' data-i18n='irBtnSave' title='Save' data-i18n-title='irBtnSave'>💾 Save</button>
    <span id='irSaveSelMsg' class='hint'></span>
  </div>
</div></main>
<script>
(function () {
  function el(id) { return document.getElementById(id); }
  function tr(k, fb) { return (window.t && window.t(k)) || fb; }
  function msg(id, text, ok) { var e = el(id); if (e) { e.textContent = text; e.style.color = ok ? '#86efac' : '#fca5a5'; } }
  var profiles = [], brands = { haier: { power: true, mode: 'cool', temp_c: 24, fan: 'auto', swing: false }, bekko: { power: false, mode: 'cool', temp_c: 24, fan: 'auto', swing: false } };
  var activeBrand = 'haier';
  function readState() {
    return { power: true, mode: el('irModeSet').value, temp_c: Math.max(16, Math.min(30, parseInt(el('irTempSet').value || '24', 10))), fan: el('irFanSet').value, swing: el('irSwingSet').value === '1' };
  }
  function writeState(st) {
    if (!st) return;
    el('irTempSet').value = st.temp_c || 24; el('irModeSet').value = st.mode || 'cool'; el('irFanSet').value = st.fan || 'auto'; el('irSwingSet').value = st.swing ? '1' : '0';
    el('irAcState').textContent = (st.power ? 'ON ' : 'OFF ') + (st.mode || '-') + ' ' + (st.temp_c || 24) + '\u00b0C ' + (st.fan || '-');
  }
  function loadRemotes() {
    return fetch('/api/ir/remotes', { cache: 'no-store' }).then(function (r) { return r.json(); }).then(function (d) {
      profiles = (d && d.remotes) || [];
      var sel = el('irSavedProfile'), cur = sel.value;
      sel.innerHTML = '<option value="">--</option>' + profiles.map(function (p, i) { return '<option value="' + i + '">' + String(p.name || '').replace(/&/g, '&amp;').replace(/</g, '&lt;') + '</option>'; }).join('');
      if (cur !== '' && profiles[cur]) sel.value = cur;
    }).catch(function () {});
  }
  function loadStatus() {
    fetch('/api/ir/status', { cache: 'no-store' }).then(function (r) { return r.json(); }).then(function (d) {
      if (!d) return;
      var s = d.sensors || {};
      el('irTemp').textContent = (s.temp_c != null) ? Number(s.temp_c).toFixed(1) + ' \u00b0C' : '--';
      el('irHum').textContent = (s.humidity_pct != null) ? Number(s.humidity_pct).toFixed(1) + ' %' : '--';
      el('irPress').textContent = (s.pressure_hpa != null) ? Number(s.pressure_hpa).toFixed(1) + ' hPa' : '--';
      el('irProfile').textContent = (d.active && d.active.brand) ? d.active.brand : '--';
      el('irNext').textContent = (d.next_event && d.next_event.label) ? d.next_event.label : tr('irNone', 'None');
      if (d.active) { activeBrand = d.active.brand || activeBrand; brands[activeBrand] = d.active.state || brands[activeBrand]; if (el('irActiveBrand').value === activeBrand) writeState(brands[activeBrand]); }
      if (d.override && d.override.active) msg('irOverMsg', tr('irOverrideActive', 'Manual override') + ': ' + (d.override.remaining_s || 0) + ' s', true); else el('irOverMsg').textContent = '';
    }).catch(function () {});
  }
  function sendState(st) {
    fetch('/api/ir/ac/send', { method: 'POST', headers: { 'Content-Type': 'application/json' }, body: JSON.stringify({ brand: activeBrand, state: st }) })
      .then(function (r) { return r.json().then(function (j) { return { ok: r.ok, j: j }; }); })
      .then(function (o) { msg('irSendMsg', o.ok ? tr('irSent', 'Command sent.') : (o.j && o.j.msg) || tr('irSendErr', 'Send failed'), o.ok); })
      .catch(function () { msg('irSendMsg', tr('irSendErr', 'Send failed'), false); });
  }
  function sendOverride(min) {
    var st = readState(), act = el('irOverAction').value || 'on';
    if (act === 'off') st.power = false; else { st.power = true; if (act === 'auto') st.mode = 'auto'; }
    fetch('/api/ir/override', { method: 'POST', headers: { 'Content-Type': 'application/json' }, body: JSON.stringify({ brand: activeBrand, state: st, minutes: min }) })
      .then(function (r) { return r.json().then(function (j) { return { ok: r.ok, j: j }; }); })
      .then(function (o) { msg('irSendMsg', o.ok ? tr('irSent', 'Command sent.') : (o.j && o.j.msg) || tr('irSendErr', 'Send failed'), o.ok); })
      .catch(function () { msg('irSendMsg', tr('irSendErr', 'Send failed'), false); });
  }
  el('irSavedProfile').addEventListener('change', function () {
    var i = parseInt(el('irSavedProfile').value, 10); if (isNaN(i) || !profiles[i]) return;
    activeBrand = profiles[i].brand || 'haier'; el('irActiveBrand').value = activeBrand;
    brands[activeBrand] = profiles[i].state || brands[activeBrand]; writeState(brands[activeBrand]);
  });
  el('irActiveBrand').addEventListener('change', function () { activeBrand = el('irActiveBrand').value || 'haier'; writeState(brands[activeBrand]); });
  el('irPowerOn').addEventListener('click', function () { var st = readState(); st.power = true; sendState(st); });
  el('irPowerOff').addEventListener('click', function () { var st = readState(); st.power = false; sendState(st); });
  el('irSendNow').addEventListener('click', function () { sendState(readState()); });
  el('irOver30').addEventListener('click', function () { sendOverride(30); });
  el('irOver60').addEventListener('click', function () { sendOverride(60); });
  el('irOver120').addEventListener('click', function () { sendOverride(120); });
  el('irSaveSel').addEventListener('click', function () {
    try { localStorage.setItem('ir_selected_profile', el('irSavedProfile').value || ''); localStorage.setItem('ir_selected_brand', activeBrand); msg('irSaveSelMsg', tr('irSaved', 'Saved.'), true); }
    catch (e) { msg('irSaveSelMsg', tr('irSaveErr', 'Save error'), false); }
  });
  try { var savedIdx = localStorage.getItem('ir_selected_profile'); if (savedIdx !== null) { /* applied after load */ window.__irSavedIdx = savedIdx; } } catch (e) {}
  Promise.resolve(loadRemotes()).then(function () { if (window.__irSavedIdx) { el('irSavedProfile').value = window.__irSavedIdx; el('irSavedProfile').dispatchEvent(new Event('change')); } });
  loadStatus();
  setInterval(loadStatus, 30000);
})();
</script>)IRCLIMATE";
