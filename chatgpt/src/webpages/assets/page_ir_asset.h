#pragma once
// page_ir_asset.h — /ir page (Clima / IR). PROGMEM HTML fragment.
// Shell renderer adds DOCTYPE/head/body. No external libs.

#include "../../feature_flags.h"

static const char PAGE_IR[] PROGMEM = R"HTML(<main class='page ir-page'><div class='wrap'>
<style>
.ir-page .section-box{margin:18px 0 0 0;padding:16px;background:#0f172a;border:2px solid #1e40af;border-radius:8px}
.ir-page .section-title{margin:0 0 12px 0;font-size:18px;color:#60a5fa}
.ir-page .hint{margin:0 0 12px 0;font-size:13px;color:#94a3b8;line-height:1.5}
.ir-page .status-grid{display:grid;grid-template-columns:repeat(auto-fit,minmax(160px,1fr));gap:8px}
.ir-page .status-item{background:#1e293b;border:1px solid #334155;border-radius:6px;padding:8px 10px;font-size:13px;color:#e2e8f0}
.ir-page .status-label{display:block;font-size:12px;color:#94a3b8;margin-bottom:2px}
.ir-page .status-value{font-family:monospace;color:#f8fafc;word-break:break-word}
.ir-page .toolbar{display:flex;flex-wrap:wrap;gap:8px;align-items:center;margin-bottom:12px}
.ir-page .toolbar label{font-size:13px;color:#cbd5e1}
.ir-page .table-wrap{overflow-x:auto;border:1px solid #334155;border-radius:6px;padding:8px}
.ir-page table{width:100%;min-width:520px;border-collapse:collapse}
.ir-page th,.ir-page td{padding:6px 8px;border-bottom:1px solid #334155;text-align:left;font-size:12px;white-space:nowrap}
.ir-page th{color:#93c5fd;position:sticky;top:0;background:#0f172a}
.ir-page .empty{color:#94a3b8;padding:16px 0;text-align:center;font-size:13px}
.ir-page .form-grid{display:grid;grid-template-columns:repeat(auto-fit,minmax(220px,1fr));gap:10px}
.ir-page .form-item label{display:block;font-size:12px;color:#94a3b8;margin-bottom:4px}
.ir-page .form-item input,.ir-page .form-item select{width:100%;padding:8px;border-radius:6px;border:1px solid #334155;background:#0b1220;color:#e2e8f0}
.ir-page .form-actions{margin-top:12px;display:flex;gap:8px;flex-wrap:wrap;align-items:center}
.ir-page .btn{border:none;border-radius:6px;padding:8px 12px;color:#fff;cursor:pointer;font-size:13px}
.ir-page .btn-primary{background:#1e40af}.ir-page .btn-secondary{background:#334155}.ir-page .btn-warn{background:#92400e}.ir-page .btn-danger{background:#7f1d1d}
.ir-page .tabs{display:flex;gap:8px;flex-wrap:wrap;margin-top:14px}
.ir-page .tab-btn{border:1px solid #334155;background:#1e293b;color:#cbd5e1;border-radius:6px;padding:8px 12px;cursor:pointer;font-size:13px}
.ir-page .tab-btn.active{background:#1e40af;color:#fff;border-color:#1e40af}
.ir-page .tab-panel{display:none}.ir-page .tab-panel.active{display:block}
.ir-page .ac-grid{display:flex;flex-wrap:wrap;gap:8px;margin-top:10px}
</style>

<div class='status-bar' style='display:flex;gap:8px;flex-wrap:wrap;align-items:center;margin-bottom:14px'>
  <span class='ir-pill' style='background:#1e40af;padding:6px 10px;border-radius:6px;font-size:13px' data-i18n='irPageTitle'>🌡️ Clima / IR</span>
  <a href='/' class='ir-pill' style='background:#334155;color:#e2e8f0;text-decoration:none;padding:6px 10px;border-radius:6px;font-size:13px' data-i18n='irBtnHome'>🏠 Início</a>
  <button id='irRefreshBtn' class='btn btn-secondary' type='button' data-i18n='irBtnRefresh'>🔄 Atualizar</button>
</div>

<div class='section-box'>
  <h3 class='section-title' data-i18n='irStatusTitle'>📊 Estado</h3>
  <p class='hint' data-i18n='irStatusHint'>Leitura de clima (AHT20/BMP280) e estado atual do A/C por IR.</p>
  <div class='status-grid'>
    <div class='status-item'><span class='status-label' data-i18n='irTempLbl'>Temperatura</span><span id='irTemp' class='status-value'>--</span></div>
    <div class='status-item'><span class='status-label' data-i18n='irHumLbl'>Humidade</span><span id='irHum' class='status-value'>--</span></div>
    <div class='status-item'><span class='status-label' data-i18n='irPressLbl'>Pressão</span><span id='irPress' class='status-value'>--</span></div>
    <div class='status-item'><span class='status-label' data-i18n='irProfileLbl'>Perfil ativo</span><span id='irProfile' class='status-value'>--</span></div>
    <div class='status-item'><span class='status-label' data-i18n='irAcStateLbl'>Estado A/C</span><span id='irAcState' class='status-value'>--</span></div>
    <div class='status-item'><span class='status-label' data-i18n='irNextEventLbl'>Próximo evento</span><span id='irNext' class='status-value' data-i18n='irNone'>Nenhum</span></div>
  </div>
</div>

<div class='tabs'>
  <button class='tab-btn active' data-tab='room' data-i18n='irTabRoom'>Sala</button>
  <button class='tab-btn' data-tab='program' data-i18n='irTabProgram'>Programação</button>
  <button class='tab-btn' data-tab='profiles' data-i18n='irTabProfiles'>Perfis</button>
  <button class='tab-btn' data-tab='acir' data-i18n='irTabAcIr'>A/C &amp; IR</button>
  <button class='tab-btn' data-tab='calendar' data-i18n='irTabCalendar'>Calendário</button>
</div>

<div id='tab-room' class='tab-panel active'>
  <div class='section-box'>
    <h3 class='section-title' data-i18n='irRoomTitle'>🏠 Sala</h3>
    <p class='hint' data-i18n='irRoomHint'>Controlo rápido do A/C e leitura do clima.</p>
    <div class='ac-grid'>
      <button id='irPowerOn' class='btn btn-primary' type='button' data-i18n='irBtnPowerOn'>Ligar</button>
      <button id='irPowerOff' class='btn btn-danger' type='button' data-i18n='irBtnPowerOff'>Desligar</button>
      <button id='irTempDown' class='btn btn-secondary' type='button' data-i18n='irBtnTempDown'>−°C</button>
      <button id='irTempUp' class='btn btn-secondary' type='button' data-i18n='irBtnTempUp'>+°C</button>
      <button id='irModeBtn' class='btn btn-secondary' type='button' data-i18n='irBtnMode'>Modo</button>
      <button id='irFanBtn' class='btn btn-secondary' type='button' data-i18n='irBtnFan'>Ventilação</button>
      <button id='irSwingBtn' class='btn btn-secondary' type='button' data-i18n='irBtnSwing'>Swing</button>
    </div>
    <div class='hint' id='irSendMsg' style='margin-top:10px'></div>
  </div>
</div>

<div id='tab-program' class='tab-panel'>
  <div class='section-box'>
    <h3 class='section-title' data-i18n='irProgramTitle'>🗓️ Programação</h3>
    <p class='hint' data-i18n='irProgramHint'>Programação semanal (ativa em F4). Por agora sem eventos.</p>
    <div class='empty' data-i18n='irNoEvents'>Sem eventos programados.</div>
  </div>
</div>

<div id='tab-profiles' class='tab-panel'>
  <div class='section-box'>
    <h3 class='section-title' data-i18n='irProfilesTitle'>⚙️ Perfis</h3>
    <p class='hint' data-i18n='irProfilesHint'>Ative marcas e defina o estado base por perfil. Grava em /config/ir.json.</p>
    <div class='form-grid'>
      <div class='form-item'><label for='irHaierEn' data-i18n='irHaierEnLbl'>Haier ativo</label><select id='irHaierEn'><option value='1' data-i18n='irYes'>Sim</option><option value='0' data-i18n='irNo'>Não</option></select></div>
      <div class='form-item'><label for='irBekkoEn' data-i18n='irBekkoEnLbl'>Bekko/Beko ativo</label><select id='irBekkoEn'><option value='1' data-i18n='irYes'>Sim</option><option value='0' data-i18n='irNo'>Não</option></select></div>
      <div class='form-item'><label for='irActiveBrand' data-i18n='irActiveBrandLbl'>Marca ativa</label><select id='irActiveBrand'><option value='haier'>Haier</option><option value='bekko'>Bekko/Beko</option></select></div>
      <div class='form-item'><label for='irTempSet' data-i18n='irTempSetLbl'>Temperatura alvo (°C)</label><input id='irTempSet' type='number' min='16' max='30' step='1' value='24'></div>
      <div class='form-item'><label for='irModeSet' data-i18n='irModeSetLbl'>Modo</label><select id='irModeSet'><option value='cool' data-i18n='irModeCool'>Frio</option><option value='heat' data-i18n='irModeHeat'>Calor</option><option value='auto' data-i18n='irModeAuto'>Auto</option><option value='dry' data-i18n='irModeDry'>Secar</option><option value='fan' data-i18n='irModeFan'>Ventilar</option></select></div>
      <div class='form-item'><label for='irFanSet' data-i18n='irFanSetLbl'>Ventilação</label><select id='irFanSet'><option value='auto'>Auto</option><option value='low' data-i18n='irFanLow'>Baixa</option><option value='med' data-i18n='irFanMed'>Média</option><option value='high' data-i18n='irFanHigh'>Alta</option></select></div>
      <div class='form-item'><label for='irSwingSet' data-i18n='irSwingSetLbl'>Swing</label><select id='irSwingSet'><option value='0' data-i18n='irNo'>Não</option><option value='1' data-i18n='irYes'>Sim</option></select></div>
    </div>
    <div class='form-actions'>
      <button id='irSaveConfig' class='btn btn-primary' type='button' data-i18n='irBtnSave'>💾 Guardar</button>
      <span id='irConfigMsg' class='hint' style='margin:0'></span>
    </div>
  </div>
</div>

<div id='tab-acir' class='tab-panel'>
  <div class='section-box'>
    <h3 class='section-title' data-i18n='irAcIrTitle'>📡 A/C &amp; IR</h3>
    <p class='hint' data-i18n='irAcIrHint'>Envio manual e aprendizagem de comandos IR (raw). O envio usa o perfil/estado atual.</p>
    <div class='form-actions'>
      <button id='irSendNow' class='btn btn-primary' type='button' data-i18n='irBtnSendNow'>📤 Enviar estado</button>
      <button id='irLearnStart' class='btn btn-warn' type='button' data-i18n='irBtnLearnStart'>⏺️ Aprender</button>
      <button id='irLearnStop' class='btn btn-secondary' type='button' data-i18n='irBtnLearnStop'>⏹️ Parar</button>
    </div>
    <div class='form-grid' style='margin-top:12px'>
      <div class='form-item'><label for='irLearnName' data-i18n='irLearnNameLbl'>Nome do comando</label><input id='irLearnName' type='text' maxlength='24' placeholder='power_on' data-i18n-placeholder='irLearnNamePh'></div>
      <div class='form-item'><label for='irLearnBtn' data-i18n='irLearnBtnLbl'>Botão lógico</label><select id='irLearnBtn'><option value='ON'>ON</option><option value='OFF'>OFF</option><option value='TEMP_UP'>TEMP_UP</option><option value='TEMP_DOWN'>TEMP_DOWN</option><option value='MODE'>MODE</option><option value='FAN'>FAN</option></select></div>
    </div>
    <div class='form-actions'>
      <button id='irLearnSave' class='btn btn-primary' type='button' data-i18n='irBtnLearnSave'>💾 Guardar comando</button>
      <span id='irLearnMsg' class='hint' style='margin:0'></span>
    </div>
    <div class='table-wrap' style='margin-top:12px'>
      <table><thead><tr><th data-i18n='irTblName'>Nome</th><th data-i18n='irTblButton'>Botão</th><th data-i18n='irTblCount'>Timings</th></tr></thead><tbody id='irLearnBody'><tr><td colspan='3' class='empty' data-i18n='irNoLearned'>Sem comandos aprendidos.</td></tr></tbody></table>
    </div>
  </div>
</div>

<div id='tab-calendar' class='tab-panel'>
  <div class='section-box'>
    <h3 class='section-title' data-i18n='irCalendarTitle'>📅 Calendário</h3>
    <p class='hint' data-i18n='irCalendarHint'>Calendário de feriados/exceções (ativo em F6). Por agora sem dados.</p>
    <div class='empty' data-i18n='irNoCalendar'>Sem calendário configurado.</div>
  </div>
</div>

</div></main>
<script>
(function () {
  var S = { brand: 'haier', state: { power: true, mode: 'cool', temp_c: 24, fan: 'auto', swing: false } };
  function tr(k, fb) { return (window.t && window.t(k)) || fb; }
  function $(id) { return document.getElementById(id); }
  function setMsg(id, msg, ok) { var el = $(id); if (!el) return; el.textContent = msg; el.style.color = ok ? '#86efac' : '#fca5a5'; }

  function fmtState(st) {
    if (!st) return '--';
    return (st.power ? 'ON' : 'OFF') + ' ' + (st.mode || '-') + ' ' + (st.temp_c != null ? st.temp_c + '°C' : '--') + ' ' + (st.fan || '-') + ' swing:' + (st.swing ? '1' : '0');
  }

  function applyStatus(d) {
    if (!d || !d.ok) return;
    var sen = d.sensors || {};
    $('irTemp').textContent = (sen.temp_c != null) ? Number(sen.temp_c).toFixed(1) + ' °C' : '--';
    $('irHum').textContent = (sen.humidity_pct != null) ? Number(sen.humidity_pct).toFixed(1) + ' %' : '--';
    $('irPress').textContent = (sen.pressure_hpa != null) ? Number(sen.pressure_hpa).toFixed(1) + ' hPa' : '--';
    var ac = d.active || {};
    S.brand = ac.brand || S.brand;
    if (ac.state) S.state = ac.state;
    $('irProfile').textContent = S.brand;
    $('irAcState').textContent = fmtState(S.state);
    $('irNext').textContent = (d.next_event && d.next_event.label) ? d.next_event.label : tr('irNone', 'Nenhum');
    if (d.profiles) {
      $('irHaierEn').value = d.profiles.haier_enabled ? '1' : '0';
      $('irBekkoEn').value = d.profiles.bekko_enabled ? '1' : '0';
      var p = (S.brand === 'bekko') ? d.profiles.bekko : d.profiles.haier;
      if (p) {
        $('irTempSet').value = p.temp_c != null ? p.temp_c : 24;
        $('irModeSet').value = p.mode || 'cool';
        $('irFanSet').value = p.fan || 'auto';
        $('irSwingSet').value = p.swing ? '1' : '0';
      }
      $('irActiveBrand').value = S.brand;
    }
  }

  function loadStatus() {
    fetch('/api/ir/status', { cache: 'no-store' }).then(function (r) { return r.json(); }).then(applyStatus).catch(function () {});
  }

  function loadConfig() {
    fetch('/api/ir/config', { cache: 'no-store' }).then(function (r) { return r.json(); }).then(function (d) {
      if (!d || !d.ok) return;
      $('irHaierEn').value = d.haier_enabled ? '1' : '0';
      $('irBekkoEn').value = d.bekko_enabled ? '1' : '0';
      var body = $('irLearnBody');
      var arr = d.learned || [];
      if (!arr.length) { body.innerHTML = '<tr><td colspan="3" class="empty">' + tr('irNoLearned','Sem comandos aprendidos.') + '</td></tr>'; return; }
      var html = '';
      for (var i = 0; i < arr.length; i++) {
        var it = arr[i];
        html += '<tr><td>' + (it.name || '') + '</td><td>' + (it.button || '') + '</td><td>' + (it.count || 0) + '</td></tr>';
      }
      body.innerHTML = html;
    }).catch(function () {});
  }

  function readStateFromForm() {
    return {
      power: !!S.state.power,
      mode: $('irModeSet').value || 'cool',
      temp_c: parseInt($('irTempSet').value || '24', 10),
      fan: $('irFanSet').value || 'auto',
      swing: $('irSwingSet').value === '1'
    };
  }

  function saveConfig() {
    var st = readStateFromForm();
    var brand = $('irActiveBrand').value || 'haier';
    var payload = { haier_enabled: $('irHaierEn').value === '1', bekko_enabled: $('irBekkoEn').value === '1' };
    payload[brand] = st;
    fetch('/api/ir/config', { method: 'POST', headers: { 'Content-Type': 'application/json' }, body: JSON.stringify(payload) })
      .then(function (r) { return r.json().then(function (j) { return { ok: r.ok, j: j }; }); })
      .then(function (o) { setMsg('irConfigMsg', o.ok ? tr('irSaved','Guardado.') : (o.j && o.j.msg) || tr('irSaveErr','Erro ao guardar'), o.ok); if (o.ok) loadStatus(); })
      .catch(function () { setMsg('irConfigMsg', tr('irSaveErr','Erro ao guardar'), false); });
  }

  function sendState(state) {
    var brand = $('irActiveBrand').value || S.brand || 'haier';
    S.brand = brand; S.state = state;
    $('irProfile').textContent = brand; $('irAcState').textContent = fmtState(state);
    fetch('/api/ir/ac/send', { method: 'POST', headers: { 'Content-Type': 'application/json' }, body: JSON.stringify({ brand: brand, state: state }) })
      .then(function (r) { return r.json().then(function (j) { return { ok: r.ok, j: j }; }); })
      .then(function (o) { setMsg('irSendMsg', o.ok ? tr('irSent','Comando enviado.') : (o.j && o.j.msg) || tr('irSendErr','Falha no envio'), o.ok); })
      .catch(function () { setMsg('irSendMsg', tr('irSendErr','Falha no envio'), false); });
  }

  function cycleMode(m) { var order = ['cool','heat','auto','dry','fan']; var i = order.indexOf(m); return order[(i < 0 ? 0 : i + 1) % order.length]; }
  function cycleFan(f) { var order = ['auto','low','med','high']; var i = order.indexOf(f); return order[(i < 0 ? 0 : i + 1) % order.length]; }

  function bind() {
    document.querySelectorAll('.ir-page .tab-btn').forEach(function (btn) {
      btn.addEventListener('click', function () {
        document.querySelectorAll('.ir-page .tab-btn').forEach(function (b) { b.classList.remove('active'); });
        document.querySelectorAll('.ir-page .tab-panel').forEach(function (p) { p.classList.remove('active'); });
        btn.classList.add('active');
        var p = document.getElementById('tab-' + btn.getAttribute('data-tab'));
        if (p) p.classList.add('active');
      });
    });
    $('irRefreshBtn').addEventListener('click', function () { loadStatus(); loadConfig(); });
    $('irSaveConfig').addEventListener('click', saveConfig);
    $('irSendNow').addEventListener('click', function () { sendState(readStateFromForm()); });
    $('irPowerOn').addEventListener('click', function () { var st = readStateFromForm(); st.power = true; sendState(st); });
    $('irPowerOff').addEventListener('click', function () { var st = readStateFromForm(); st.power = false; sendState(st); });
    $('irTempUp').addEventListener('click', function () { var st = readStateFromForm(); st.temp_c = Math.min(30, (st.temp_c||24)+1); $('irTempSet').value = st.temp_c; sendState(st); });
    $('irTempDown').addEventListener('click', function () { var st = readStateFromForm(); st.temp_c = Math.max(16, (st.temp_c||24)-1); $('irTempSet').value = st.temp_c; sendState(st); });
    $('irModeBtn').addEventListener('click', function () { var st = readStateFromForm(); st.mode = cycleMode(st.mode); $('irModeSet').value = st.mode; sendState(st); });
    $('irFanBtn').addEventListener('click', function () { var st = readStateFromForm(); st.fan = cycleFan(st.fan); $('irFanSet').value = st.fan; sendState(st); });
    $('irSwingBtn').addEventListener('click', function () { var st = readStateFromForm(); st.swing = !st.swing; $('irSwingSet').value = st.swing ? '1':'0'; sendState(st); });

    $('irLearnStart').addEventListener('click', function () {
      fetch('/api/ir/learn/start', { method: 'POST' }).then(function (r) { return r.json(); }).then(function () { setMsg('irLearnMsg', tr('irLearnStarted','Captura iniciada.'), true); }).catch(function(){ setMsg('irLearnMsg', tr('irErr','Erro'), false); });
    });
    $('irLearnStop').addEventListener('click', function () {
      fetch('/api/ir/learn/stop', { method: 'POST' }).then(function (r) { return r.json(); }).then(function (d) { setMsg('irLearnMsg', tr('irLearnStopped','Captura parada. timings=') + (d.count||0), true); }).catch(function(){ setMsg('irLearnMsg', tr('irErr','Erro'), false); });
    });
    $('irLearnSave').addEventListener('click', function () {
      var name = $('irLearnName').value.trim(); var button = $('irLearnBtn').value;
      fetch('/api/ir/learn/save', { method: 'POST', headers: { 'Content-Type': 'application/json' }, body: JSON.stringify({ name: name, button: button }) })
        .then(function (r) { return r.json().then(function (j) { return { ok: r.ok, j: j }; }); })
        .then(function (o) { setMsg('irLearnMsg', o.ok ? tr('irSaved','Guardado.') : (o.j && o.j.msg) || tr('irSaveErr','Erro ao guardar'), o.ok); if (o.ok) loadConfig(); })
        .catch(function(){ setMsg('irLearnMsg', tr('irSaveErr','Erro ao guardar'), false); });
    });
  }

  bind();
  loadStatus();
  loadConfig();
})();
</script>
)HTML";
