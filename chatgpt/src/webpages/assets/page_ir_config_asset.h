#pragma once
// page_ir_config_asset.h — /ir-config: IR learning configuration (learned commands + saved IR profiles).
#include "../../feature_flags.h"

static const char PAGE_IR_CONFIG[] PROGMEM = R"IRCFG(<style>
.ir-cfg .wrap{max-width:1100px;margin:0 auto;padding:16px}
.ir-cfg h1{margin:0 0 2px;font-size:22px;color:#60a5fa}
.ir-cfg .sub{font-size:13px;color:#93c5fd;letter-spacing:.5px;margin-bottom:10px}
.ir-cfg .section-box{margin:14px 0 0;padding:14px;background:#0f172a;border:1px solid #1e40af;border-radius:8px}
.ir-cfg .section-title{margin:0 0 8px;font-size:17px;color:#60a5fa}
.ir-cfg .hint{font-size:12px;color:#94a3b8}
.ir-cfg .form-grid{display:grid;grid-template-columns:repeat(auto-fit,minmax(170px,1fr));gap:10px;margin:8px 0}
.ir-cfg .form-item label{display:block;font-size:12px;color:#94a3b8;margin-bottom:3px}
.ir-cfg .form-item input,.ir-cfg .form-item select{width:100%;padding:7px;border-radius:6px;border:1px solid #334155;background:#0b1220;color:#e2e8f0}
.ir-cfg .form-actions{display:flex;flex-wrap:wrap;gap:8px;align-items:center;margin:8px 0}
.ir-cfg .btn{padding:7px 12px;border-radius:6px;border:1px solid #334155;background:#1e293b;color:#e2e8f0;cursor:pointer}
.ir-cfg .btn-primary{background:#1e40af;border-color:#3b82f6;color:#fff}
.ir-cfg table{width:100%;border-collapse:collapse;font-size:12px}
.ir-cfg th,.ir-cfg td{padding:6px 8px;border-bottom:1px solid #334155;text-align:left}
.ir-cfg .empty{color:#94a3b8;text-align:center}
</style>
<main class='page ir-cfg'><div class='wrap'>
  <div class='actions' style='margin-top:0;margin-bottom:10px'>
    <a href='/' class='btn' data-i18n='btnHome' title='Go to home page' data-i18n-title='otaTipHome'>🏠 Home</a>
    <a href='/ir' class='btn' data-i18n='irClimatePageBtn' title='IR Climate' data-i18n-title='irClimatePageBtn'>🌡️ IR Climate</a>
  </div>
  <h1 data-i18n='irConfigPageTitle'>⚙️ IR Configuration</h1>
  <div class='sub' data-i18n='irBrandSubtitle'>IR Automation Node</div>
  <p class='hint' data-i18n='irConfigSharedHint'>Shared IR configuration: learned commands, saved profiles, temperature control, schedules and holidays consumed by IR Climate and future IR pages.</p>

  <div class='section-box'>
    <h2 class='section-title' data-i18n='irAcIrTitle'>📡 A/C &amp; IR</h2>
    <p class='hint' data-i18n='irLearnHelp'>1. Enter the learned profile name. 2. Press Learn and point the remote at the receiver. 3. Press Stop. 4. Press Save at the bottom of the page to store it.</p>
    <div class='form-actions'>
      <button id='irLearnStart' class='btn' type='button' data-i18n='irBtnLearnStart' title='⏺️ Learn' data-i18n-title='irBtnLearnStart'>⏺️ Learn</button>
      <button id='irLearnStop' class='btn' type='button' data-i18n='irBtnLearnStop' title='⏹️ Stop' data-i18n-title='irBtnLearnStop'>⏹️ Stop</button>
    </div>
    <div class='form-grid'>
      <div class='form-item'><label for='irLearnName' data-i18n='irLearnProfileLbl'>Learned profile name</label><input id='irLearnName' type='text' maxlength='24' placeholder='profile_name' data-i18n-placeholder='irLearnNamePh' title='Learned profile name' data-i18n-title='irLearnProfileLbl'></div>
      <div class='form-item'><label for='irLearnBtn' data-i18n='irLearnBtnLbl'>Logical button</label><select id='irLearnBtn' title='Logical button' data-i18n-title='irLearnBtnLbl'><option value='ON'>ON</option><option value='OFF'>OFF</option><option value='TEMP_UP'>TEMP_UP</option><option value='TEMP_DOWN'>TEMP_DOWN</option><option value='MODE'>MODE</option><option value='FAN'>FAN</option></select></div>
    </div>
    <div class='hint' id='irLearnMsg'></div>
    <div class='table-wrap'><table><thead><tr><th data-i18n='irTblName'>Name</th><th data-i18n='irTblButton'>Button</th><th data-i18n='irTblCount'>Timings</th><th></th></tr></thead><tbody id='irLearnBody'><tr><td colspan='4' class='empty' data-i18n='irNoLearned'>No learned commands.</td></tr></tbody></table></div>
  </div>

  <div class='section-box'>
    <h2 class='section-title' data-i18n='irSavedRemTitle'>Saved IR profiles</h2>
    <p class='hint' data-i18n='irRemHint'>Saved remote profiles are available in IR Climate and future IR pages.</p>
    <div class='form-grid'>
      <div class='form-item'><label for='irRemName' data-i18n='irRemNameLbl'>Profile name</label><input id='irRemName' type='text' maxlength='24' placeholder='living_room' data-i18n-placeholder='irRemNamePh' title='Profile name' data-i18n-title='irRemNameLbl'></div>
      <div class='form-item'><label for='irRemBrand' data-i18n='irBrand'>Brand</label><select id='irRemBrand' title='Brand' data-i18n-title='irBrand'><option value='haier'>Haier</option><option value='bekko'>Beko</option></select></div>
      <div class='form-item'><label for='irRemPower' data-i18n='irPower'>State</label><select id='irRemPower' title='State' data-i18n-title='irPower'><option value='1'>ON</option><option value='0'>OFF</option></select></div>
      <div class='form-item'><label for='irRemMode' data-i18n='irModeSetLbl'>Mode</label><select id='irRemMode' title='Mode' data-i18n-title='irModeSetLbl'><option value='cool' data-i18n='irModeCool'>Cool</option><option value='heat' data-i18n='irModeHeat'>Heat</option><option value='auto' data-i18n='irModeAuto'>Auto</option><option value='dry' data-i18n='irModeDry'>Dry</option><option value='fan' data-i18n='irModeFan'>Fan</option></select></div>
      <div class='form-item'><label for='irRemTemp' data-i18n='irTempSetLbl'>Target temperature (°C)</label><input id='irRemTemp' type='number' min='16' max='30' step='1' value='24' title='Target temperature (°C)' data-i18n-title='irTempSetLbl'></div>
      <div class='form-item'><label for='irRemFan' data-i18n='irFanSetLbl'>Fan</label><select id='irRemFan' title='Fan' data-i18n-title='irFanSetLbl'><option value='auto'>Auto</option><option value='low' data-i18n='irFanLow'>Low</option><option value='med' data-i18n='irFanMed'>Medium</option><option value='high' data-i18n='irFanHigh'>High</option></select></div>
    </div>
    <div class='table-wrap'><table><thead><tr><th data-i18n='irTblName'>Name</th><th data-i18n='irActiveBrandLbl'>Brand</th><th></th></tr></thead><tbody id='irRemBody'><tr><td colspan='3' class='empty' data-i18n='irNoEvents'>No scheduled events.</td></tr></tbody></table></div>
  </div>

  <div class='actions' style='justify-content:center;margin-top:16px'>
    <button id='irCfgSave' class='btn btn-primary' type='button' data-i18n='irBtnSave' title='💾 Save' data-i18n-title='irBtnSave'>💾 Save</button>
    <span id='irCfgSaveMsg' class='hint'></span>
  </div>
</div></main>
<script>
(function () {
  function el(id) { return document.getElementById(id); }
  function tr(k, fb) { return (window.t && window.t(k)) || fb; }
  function msg(id, t, ok) { var e = el(id); if (e) { e.textContent = t; e.style.color = ok ? '#86efac' : '#fca5a5'; } }
  var lastCapture = 0;
  var MODES = { cool: 0, heat: 1, auto: 2, dry: 3, fan: 4 };
  var FANS = { auto: 0, low: 1, med: 2, high: 3 };
  function loadLearned() {
    fetch('/api/ir/config', { cache: 'no-store' }).then(function (r) { return r.json(); }).then(function (d) {
      var body = el('irLearnBody'); if (!body) return;
      var arr = (d && d.learned) || [];
      if (!arr.length) { body.innerHTML = '<tr><td colspan="4" class="empty">' + tr('irNoLearned', 'No learned commands.') + '</td></tr>'; return; }
      var sendT = tr('irBtnSend', 'Send'), delT = tr('irRemove', 'Remove'), html = '';
      for (var i = 0; i < arr.length; i++) {
        var it = arr[i], nm = String(it.name || '').replace(/&/g, '&amp;').replace(/"/g, '&quot;').replace(/</g, '&lt;');
        html += '<tr><td>' + nm + '</td><td>' + (it.button || '') + '</td><td>' + (it.count || 0) + '</td><td>' +
          '<button class="btn ir-learn-send" type="button" data-name="' + nm + '" title="' + sendT + '" data-i18n-title="irBtnSend">' + sendT + '</button> ' +
          '<button class="btn ir-learn-del" type="button" data-name="' + nm + '" title="' + delT + '" data-i18n-title="irRemove">' + delT + '</button></td></tr>';
      }
      body.innerHTML = html;
    }).catch(function () {});
  }
  function loadRemotes() {
    fetch('/api/ir/remotes', { cache: 'no-store' }).then(function (r) { return r.json(); }).then(function (d) {
      var body = el('irRemBody'); if (!body) return;
      var arr = (d && d.remotes) || [], delT = tr('irRemove', 'Remove'), html = '';
      if (!arr.length) { body.innerHTML = '<tr><td colspan="3" class="empty">' + tr('irNoEvents', 'No scheduled events.') + '</td></tr>'; return; }
      for (var i = 0; i < arr.length; i++) {
        var nm = String(arr[i].name || '').replace(/&/g, '&amp;').replace(/"/g, '&quot;').replace(/</g, '&lt;');
        html += '<tr><td>' + nm + '</td><td>' + (arr[i].brand || 'haier') + '</td><td><button class="btn ir-rem-del" type="button" data-name="' + nm + '" title="' + delT + '" data-i18n-title="irRemove">' + delT + '</button></td></tr>';
      }
      body.innerHTML = html;
    }).catch(function () {});
  }
  function saveAll() {
    var name = el('irLearnName').value.trim();
    var chain = Promise.resolve({ ok: true });
    if (lastCapture >= 2 && name) {
      chain = fetch('/api/ir/learn/save', { method: 'POST', headers: { 'Content-Type': 'application/json' }, body: JSON.stringify({ name: name, button: el('irLearnBtn').value }) })
        .then(function (r) { return r.json().then(function (j) { return { ok: r.ok, j: j }; }); })
        .then(function (o) { if (o.ok) { lastCapture = 0; msg('irLearnMsg', tr('irSaved', 'Saved.'), true); loadLearned(); } return o; });
    }
    var rname = el('irRemName').value.trim();
    var res = { power: el('irRemPower').value === '1', mode: el('irRemMode').value, temp_c: Math.max(16, Math.min(30, parseInt(el('irRemTemp').value || '24', 10))), fan: el('irRemFan').value, swing: false };
    var rchain = rname ? fetch('/api/ir/remotes', { method: 'POST', headers: { 'Content-Type': 'application/json' }, body: JSON.stringify({ name: rname, brand: el('irRemBrand').value, state: res }) }).then(function (r) { return r.json().then(function (j) { return { ok: r.ok, j: j }; }); }) : Promise.resolve({ ok: true });
    Promise.all([chain, rchain]).then(function (all) {
      var ok = all.every(function (x) { return x && x.ok; });
      msg('irCfgSaveMsg', ok ? tr('irSaved', 'Saved.') : tr('irSaveErr', 'Save error'), ok);
      if (ok) { loadLearned(); loadRemotes(); }
    }).catch(function () { msg('irCfgSaveMsg', tr('irSaveErr', 'Save error'), false); });
  }
  el('irLearnStart').addEventListener('click', function () {
    fetch('/api/ir/learn/start', { method: 'POST' }).then(function (r) { return r.json(); }).then(function () { lastCapture = 0; msg('irLearnMsg', tr('irLearnStarted', 'Capture started.'), true); }).catch(function () { msg('irLearnMsg', tr('irErr', 'Error'), false); });
  });
  el('irLearnStop').addEventListener('click', function () {
    fetch('/api/ir/learn/stop', { method: 'POST' }).then(function (r) { return r.json(); }).then(function (d) { lastCapture = (d && d.count) || 0; msg('irLearnMsg', tr('irLearnStopped', 'Capture stopped. timings=') + lastCapture, true); }).catch(function () { msg('irLearnMsg', tr('irErr', 'Error'), false); });
  });
  el('irLearnBody').addEventListener('click', function (ev) {
    var b = ev.target && ev.target.closest ? ev.target.closest('button') : null; if (!b) return;
    var nm = b.getAttribute('data-name'); if (!nm) return;
    if (b.classList.contains('ir-learn-send')) {
      fetch('/api/ir/learn/send', { method: 'POST', headers: { 'Content-Type': 'application/json' }, body: JSON.stringify({ name: nm }) })
        .then(function (r) { return r.json().then(function (j) { return { ok: r.ok, j: j }; }); })
        .then(function (o) { msg('irLearnMsg', o.ok ? tr('irSent', 'Command sent.') : tr('irSendErr', 'Send failed'), o.ok); });
    } else if (b.classList.contains('ir-learn-del')) {
      fetch('/api/ir/learn/delete', { method: 'POST', headers: { 'Content-Type': 'application/json' }, body: JSON.stringify({ name: nm }) })
        .then(function (r) { return r.json().then(function (j) { return { ok: r.ok, j: j }; }); })
        .then(function (o) { if (o.ok) { msg('irLearnMsg', tr('irSaved', 'Saved.'), true); loadLearned(); } });
    }
  });
  el('irRemBody').addEventListener('click', function (ev) {
    var b = ev.target && ev.target.closest ? ev.target.closest('.ir-rem-del') : null; if (!b) return;
    fetch('/api/ir/remotes', { method: 'POST', headers: { 'Content-Type': 'application/json' }, body: JSON.stringify({ action: 'delete', name: b.getAttribute('data-name') }) })
      .then(function (r) { return r.json(); }).then(function (o) { if (o.ok) loadRemotes(); });
  });
  el('irCfgSave').addEventListener('click', saveAll);
  loadLearned();
  loadRemotes();
})();
</script>)IRCFG";
