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
.ir-cal{display:grid;grid-template-columns:repeat(7,1fr);gap:2px;margin-top:8px}
.ir-cal .d{padding:5px 2px;text-align:center;border:1px solid var(--bdr,#334155);border-radius:4px;font-size:11px;min-height:18px}
.ir-cal .d.today{outline:2px solid #60a5fa}
.ir-cal .d.evt{background:#1e3a8a;color:#fff}
.ir-cal .h{font-weight:700;color:#94a3b8}
.chk-row{display:flex;flex-wrap:wrap;gap:10px;align-items:center;margin:6px 0;font-size:12px}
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
    <div class='form-grid'>
      <div class='form-item'><label for='irOverAction' data-i18n='irOverrideLbl'>Sobreposição manual</label><select id='irOverAction'><option value='on' data-i18n='irOverOn'>Ligar</option><option value='off' data-i18n='irOverOff'>Desligar</option><option value='auto' data-i18n='irOverAuto'>Auto</option></select></div>
    </div>
    <div class='form-actions'>
      <span class='hint' data-i18n='irOverrideDur'>Duração</span>
      <button id='irOver30' class='btn btn-secondary' type='button' title='30 min' data-i18n-title='irOverrideDur'><span data-i18n='irMin'>min</span> 30</button>
      <button id='irOver60' class='btn btn-secondary' type='button' title='60 min' data-i18n-title='irOverrideDur'><span data-i18n='irMin'>min</span> 60</button>
      <button id='irOver120' class='btn btn-secondary' type='button' title='120 min' data-i18n-title='irOverrideDur'><span data-i18n='irMin'>min</span> 120</button>
    </div>
    <div class='hint' id='irOverMsg' style='margin-top:6px'></div>
    <div class='hint' id='irSendMsg' style='margin-top:10px'></div>
  </div>
</div>

<div id='tab-program' class='tab-panel'>
  <div class='section-box'>
    <h3 class='section-title' data-i18n='irProgramTitle'>🗓️ Programação</h3>
    <p class='hint' data-i18n='irProgramHint'>Semanal, exceções, férias, programação temporária e feriados municipais.</p>
    <div class='form-grid'>
      <div class='form-item'><label for='irSchedEn' data-i18n='irSchedEnabled'>Programação ativa</label><select id='irSchedEn'><option value='1' data-i18n='irYes'>Sim</option><option value='0' data-i18n='irNo'>Não</option></select></div>
      <div class='form-item'><label for='irSchedHolSun' data-i18n='irHolAsSun'>Feriado como domingo</label><select id='irSchedHolSun'><option value='1' data-i18n='irYes'>Sim</option><option value='0' data-i18n='irNo'>Não</option></select></div>
    </div>
    <div class='form-actions'><button id='irSchedSave' class='btn btn-primary' type='button' data-i18n='irBtnSave'>💾 Guardar</button><span id='irSchedMsg' class='hint'></span></div>

    <h4 class='section-title' data-i18n='irWeeklyTitle'>Blocos semanais</h4>
    <div class='table-wrap'><table><thead><tr><th data-i18n='irTblDays'>Dias</th><th data-i18n='irTblTime'>Hora</th><th data-i18n='irTblAction'>Ação</th><th></th></tr></thead><tbody id='irWeeklyBody'><tr><td colspan='4' class='empty' data-i18n='irNoEvents'>Sem eventos programados.</td></tr></tbody></table></div>
    <div class='chk-row'>
      <label><input type='checkbox' id='irWkSun'> <span data-i18n='irDaySun'>Dom</span></label>
      <label><input type='checkbox' id='irWkMon' checked> <span data-i18n='irDayMon'>Seg</span></label>
      <label><input type='checkbox' id='irWkTue' checked> <span data-i18n='irDayTue'>Ter</span></label>
      <label><input type='checkbox' id='irWkWed' checked> <span data-i18n='irDayWed'>Qua</span></label>
      <label><input type='checkbox' id='irWkThu' checked> <span data-i18n='irDayThu'>Qui</span></label>
      <label><input type='checkbox' id='irWkFri' checked> <span data-i18n='irDayFri'>Sex</span></label>
      <label><input type='checkbox' id='irWkSat'> <span data-i18n='irDaySat'>Sáb</span></label>
    </div>
    <div class='form-grid'>
      <div class='form-item'><label for='irWkStart' data-i18n='irStartLbl'>Início</label><input id='irWkStart' type='time' value='08:00'></div>
      <div class='form-item'><label for='irWkEnd' data-i18n='irEndLbl'>Fim</label><input id='irWkEnd' type='time' value='18:00'></div>
    </div>
    <div class='form-grid' id='irWkAction'></div>
    <div class='form-actions'><button id='irWkAdd' class='btn btn-secondary' type='button' data-i18n='irAddWeekly'>Adicionar bloco</button></div>

    <h4 class='section-title' data-i18n='irExceptionsTitle'>Exceções</h4>
    <div class='table-wrap'><table><thead><tr><th data-i18n='irTblDate'>Data</th><th data-i18n='irTblAction'>Ação</th><th></th></tr></thead><tbody id='irExBody'><tr><td colspan='3' class='empty' data-i18n='irNoEvents'>Sem eventos programados.</td></tr></tbody></table></div>
    <div class='form-grid'>
      <div class='form-item'><label for='irExDate' data-i18n='irTblDate'>Data</label><input id='irExDate' type='date'></div>
      <div class='form-item'><label for='irExAllDay' data-i18n='irAllDayLbl'>Dia inteiro</label><select id='irExAllDay'><option value='1' data-i18n='irYes'>Sim</option><option value='0' data-i18n='irNo'>Não</option></select></div>
      <div class='form-item'><label for='irExStart' data-i18n='irStartLbl'>Início</label><input id='irExStart' type='time' value='08:00'></div>
      <div class='form-item'><label for='irExEnd' data-i18n='irEndLbl'>Fim</label><input id='irExEnd' type='time' value='18:00'></div>
    </div>
    <div class='form-grid' id='irExAction'></div>
    <div class='form-actions'><button id='irExAdd' class='btn btn-secondary' type='button' data-i18n='irAddException'>Adicionar exceção</button></div>

    <h4 class='section-title' data-i18n='irVacationsTitle'>Férias</h4>
    <div class='table-wrap'><table><thead><tr><th data-i18n='irTblDate'>Data</th><th data-i18n='irTblAction'>Ação</th><th></th></tr></thead><tbody id='irVacBody'><tr><td colspan='3' class='empty' data-i18n='irNoEvents'>Sem eventos programados.</td></tr></tbody></table></div>
    <div class='form-grid'>
      <div class='form-item'><label for='irVacStart' data-i18n='irStartLbl'>Início</label><input id='irVacStart' type='date'></div>
      <div class='form-item'><label for='irVacEnd' data-i18n='irEndLbl'>Fim</label><input id='irVacEnd' type='date'></div>
    </div>
    <div class='form-grid' id='irVacAction'></div>
    <div class='form-actions'><button id='irVacAdd' class='btn btn-secondary' type='button' data-i18n='irAddVacation'>Adicionar férias</button></div>

    <h4 class='section-title' data-i18n='irTemporaryTitle'>Programação temporária</h4>
    <div class='table-wrap'><table><thead><tr><th data-i18n='irTblDate'>Data</th><th data-i18n='irTblAction'>Ação</th><th></th></tr></thead><tbody id='irTmpBody'><tr><td colspan='3' class='empty' data-i18n='irNoEvents'>Sem eventos programados.</td></tr></tbody></table></div>
    <div class='form-grid'>
      <div class='form-item'><label for='irTmpStart' data-i18n='irStartLbl'>Início</label><input id='irTmpStart' type='datetime-local'></div>
      <div class='form-item'><label for='irTmpEnd' data-i18n='irEndLbl'>Fim</label><input id='irTmpEnd' type='datetime-local'></div>
    </div>
    <div class='form-grid' id='irTmpAction'></div>
    <div class='form-actions'><button id='irTmpAdd' class='btn btn-secondary' type='button' data-i18n='irAddTemporary'>Adicionar temporária</button></div>

    <h4 class='section-title' data-i18n='irMunicipalTitle'>Feriados municipais</h4>
    <div class='table-wrap'><table><thead><tr><th data-i18n='irTblDate'>Data</th><th></th></tr></thead><tbody id='irMunBody'><tr><td colspan='2' class='empty' data-i18n='irNoEvents'>Sem eventos programados.</td></tr></tbody></table></div>
    <div class='form-grid'>
      <div class='form-item'><label for='irMunDate' data-i18n='irTblDate'>Data</label><input id='irMunDate' type='date'></div>
    </div>
    <div class='form-actions'><button id='irMunAdd' class='btn btn-secondary' type='button' data-i18n='irAddMunicipal'>Adicionar feriado</button></div>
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
  <div class='section-box'>
    <h3 class='section-title' data-i18n='irCtlTitle'>Controlo por temperatura</h3>
    <p class='hint' data-i18n='irCtlHint'>Perfis base (histerese, proteções) usados quando a programação está inativa.</p>
    <div class='form-grid'>
      <div class='form-item'><label for='irCtlEn' data-i18n='irCtlEnLbl'>Controlo ativo</label><select id='irCtlEn'><option value='1' data-i18n='irYes'>Sim</option><option value='0' data-i18n='irNo'>Não</option></select></div>
      <div class='form-item'><label for='irAdaptiveMax' data-i18n='irAdaptiveLbl'>Arranque adaptativo (min)</label><input id='irAdaptiveMax' type='number' min='0' max='60' value='0'></div>
      <div class='form-item'><label for='irActiveProf' data-i18n='irActiveProfLbl'>Perfil base</label><select id='irActiveProf'>
        <option value='0' data-i18n='irProf0'>Conforto</option><option value='1' data-i18n='irProf1'>Poupança</option><option value='2' data-i18n='irProf2'>Noturno</option><option value='3' data-i18n='irProf3'>Ausente</option><option value='4' data-i18n='irProf4'>Férias</option>
      </select></div>
    </div>
    <div class='table-wrap'><table><thead><tr>
      <th data-i18n='irProfileLbl'>Perfil</th><th data-i18n='irModeSetLbl'>Modo</th><th data-i18n='irTempSetLbl'>Alvo (°C)</th>
      <th data-i18n='irHystLbl'>Histerese (°C)</th><th data-i18n='irMinOnLbl'>Mín. ON (s)</th><th data-i18n='irMinOffLbl'>Mín. OFF (s)</th>
      <th data-i18n='irFanSetLbl'>Ventilação</th><th data-i18n='irSwingSetLbl'>Swing</th>
    </tr></thead><tbody id='irProfBody'></tbody></table></div>
    <div class='form-actions'><button id='irProfSave' class='btn btn-primary' type='button' data-i18n='irBtnSave'>💾 Guardar</button><span id='irProfMsg' class='hint'></span></div>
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
    <p class='hint' data-i18n='irCalendarHint'>Vista mensal e próximas transições calculadas.</p>
    <div class='form-actions'>
      <button id='irCalPrev' class='btn btn-secondary' type='button' data-i18n='irCalPrev'>◀ Mês</button>
      <strong id='irCalMonth'></strong>
      <button id='irCalNext' class='btn btn-secondary' type='button' data-i18n='irCalNext'>Mês ▶</button>
    </div>
    <div id='irCalGrid' class='ir-cal'></div>
    <h4 class='section-title' data-i18n='irNextEvents'>Próximas transições</h4>
    <div id='irCalNextList' class='empty' data-i18n='irNoCalendar'>Sem calendário configurado.</div>
  </div>
</div>

</div></main>
<script>
(function () {
  var S = { brand: 'haier', state: { power: true, mode: 'cool', temp_c: 24, fan: 'auto', swing: false } };
  var calOffset = 0;
  var ctlEnabled = false, activeProf = 0, adaptiveMax = 0, profiles = [];
  function tr(k, fb) { return (window.t && window.t(k)) || fb; }
  function $(id) { return document.getElementById(id); }
  function setMsg(id, msg, ok) { var el = $(id); if (!el) return; el.textContent = msg; el.style.color = ok ? '#86efac' : '#fca5a5'; }
  function pad2(n) { return (n < 10 ? '0' : '') + n; }
  function parseDateStr(v) { if (!v) return null; var p = String(v).split('-'); if (p.length !== 3) return null; return { year: parseInt(p[0],10), month: parseInt(p[1],10), day: parseInt(p[2],10) }; }
  function parseTimeStr(v) { if (!v) return null; var p = String(v).split(':'); if (p.length < 2) return null; return { hour: parseInt(p[0],10), minute: parseInt(p[1],10) }; }
  function parseDTStr(v) { if (!v) return null; var p = String(v).split('T'); if (p.length !== 2) return null; var d = parseDateStr(p[0]), t = parseTimeStr(p[1]); if (!d || !t) return null; return { date: d, time: t }; }
  function fmtDate(d) { return d ? (d.year + '-' + pad2(d.month) + '-' + pad2(d.day)) : '--'; }
  function fmtTime(t) { return t ? (pad2(t.hour) + ':' + pad2(t.minute)) : '--'; }
  function fmtDT(dt) { return dt ? (fmtDate(dt.date) + ' ' + fmtTime(dt.time)) : '--'; }
  function defaultSchedule() { return { enabled: false, holidayAsSunday: true, municipalHolidays: [], weekly: [], exceptions: [], vacations: [], temporary: [] }; }
  function normalizeSchedule(sc) {
    var o = defaultSchedule(); if (!sc) return o;
    o.enabled = !!sc.enabled; o.holidayAsSunday = sc.holidayAsSunday !== false;
    o.municipalHolidays = sc.municipalHolidays || [];
    o.weekly = sc.weekly || []; o.exceptions = sc.exceptions || [];
    o.vacations = sc.vacations || []; o.temporary = sc.temporary || [];
    return o;
  }
  function actionFields(p) {
    var m = function (k, f) { return tr(k, f); };
    var modeOpts = '<option value="0">' + m('irModeCool','Frio') + '</option><option value="1">' + m('irModeHeat','Calor') + '</option><option value="2">' + m('irModeAuto','Auto') + '</option><option value="3">' + m('irModeDry','Secar') + '</option><option value="4">' + m('irModeFan','Ventilar') + '</option>';
    var fanOpts = '<option value="0">Auto</option><option value="1">' + m('irFanLow','Baixa') + '</option><option value="2">' + m('irFanMed','Média') + '</option><option value="3">' + m('irFanHigh','Alta') + '</option>';
    return '<div class="form-item"><label for="' + p + 'Brand">' + m('irBrand','Marca') + '</label><select id="' + p + 'Brand"><option value="0">Haier</option><option value="1">Bekko/Beko</option></select></div>' +
      '<div class="form-item"><label for="' + p + 'Power">' + m('irPower','Estado') + '</label><select id="' + p + 'Power"><option value="1">ON</option><option value="0">OFF</option></select></div>' +
      '<div class="form-item"><label for="' + p + 'Mode">' + m('irModeSetLbl','Modo') + '</label><select id="' + p + 'Mode">' + modeOpts + '</select></div>' +
      '<div class="form-item"><label for="' + p + 'Temp">' + m('irTempSetLbl','Temperatura alvo (°C)') + '</label><input id="' + p + 'Temp" type="number" min="16" max="30" value="24"></div>' +
      '<div class="form-item"><label for="' + p + 'Fan">' + m('irFanSetLbl','Ventilação') + '</label><select id="' + p + 'Fan">' + fanOpts + '</select></div>' +
      '<div class="form-item"><label for="' + p + 'Swing">' + m('irSwingSetLbl','Swing') + '</label><select id="' + p + 'Swing"><option value="0">' + m('irNo','Não') + '</option><option value="1">' + m('irYes','Sim') + '</option></select></div>';
  }
  function readAction(p) {
    return { brand: parseInt($(p + 'Brand').value, 10) || 0,
      state: { power: $(p + 'Power').value === '1', mode: parseInt($(p + 'Mode').value, 10) || 0,
        tempC: Math.max(16, Math.min(30, parseInt($(p + 'Temp').value || '24', 10))),
        fan: parseInt($(p + 'Fan').value, 10) || 0, swing: $(p + 'Swing').value === '1' } };
  }
  function actionSummary(a) {
    if (!a || !a.state) return '--';
    var st = a.state; var modes = [tr('irModeCool','Frio'), tr('irModeHeat','Calor'), tr('irModeAuto','Auto'), tr('irModeDry','Secar'), tr('irModeFan','Ventilar')];
    var fans = ['Auto', tr('irFanLow','Baixa'), tr('irFanMed','Média'), tr('irFanHigh','Alta')];
    return (a.brand === 1 ? 'Bekko/Beko' : 'Haier') + ' ' + (st.power ? 'ON' : 'OFF') + ' ' + modes[st.mode || 0] + ' ' + (st.tempC || 24) + '\u00b0C ' + fans[st.fan || 0] + (st.swing ? ' swing' : '');
  }
  function delBtn(grp, idx) { return '<button class="btn btn-danger ir-del" type="button" data-grp="' + grp + '" data-idx="' + idx + '">' + tr('irRemove','Remover') + '</button>'; }
  function emptyRow(cols) { return '<tr><td colspan="' + cols + '" class="empty">' + tr('irNoEvents','Sem eventos programados.') + '</td></tr>'; }
  function profileDefaults() {
    return [
      { mode: 1, targetDeci: 240, hystDeci: 5, minOnS: 180, minOffS: 180, fan: 0, swing: false },
      { mode: 1, targetDeci: 260, hystDeci: 5, minOnS: 180, minOffS: 300, fan: 0, swing: false },
      { mode: 1, targetDeci: 250, hystDeci: 5, minOnS: 180, minOffS: 180, fan: 1, swing: false },
      { mode: 1, targetDeci: 280, hystDeci: 10, minOnS: 180, minOffS: 300, fan: 0, swing: false },
      { mode: 0, targetDeci: 240, hystDeci: 5, minOnS: 0, minOffS: 0, fan: 0, swing: false }
    ];
  }
  function renderProfiles() {
    if (!profiles.length) profiles = profileDefaults();
    var names = [tr('irProf0','Conforto'), tr('irProf1','Poupança'), tr('irProf2','Noturno'), tr('irProf3','Ausente'), tr('irProf4','Férias')];
    var modeOpts = function (sel) { return '<option value="0"' + (sel===0?' selected':'') + '>' + tr('irProfOff','Off') + '</option><option value="1"' + (sel===1?' selected':'') + '>' + tr('irModeCool','Frio') + '</option><option value="2"' + (sel===2?' selected':'') + '>' + tr('irModeHeat','Calor') + '</option><option value="3"' + (sel===3?' selected':'') + '>' + tr('irModeAuto','Auto') + '</option>'; };
    var fanOpts = function (sel) { return '<option value="0"' + (sel===0?' selected':'') + '>Auto</option><option value="1"' + (sel===1?' selected':'') + '>' + tr('irFanLow','Baixa') + '</option><option value="2"' + (sel===2?' selected':'') + '>' + tr('irFanMed','Média') + '</option><option value="3"' + (sel===3?' selected':'') + '>' + tr('irFanHigh','Alta') + '</option>'; };
    var html = '';
    for (var i = 0; i < 5; i++) {
      var p = profiles[i] || profileDefaults()[i];
      html += '<tr><td>' + names[i] + '</td><td><select id="irPF' + i + '_mode">' + modeOpts(p.mode) + '</select></td>' +
        '<td><input id="irPF' + i + '_target" type="number" min="16" max="30" step="0.1" value="' + (p.targetDeci / 10).toFixed(1) + '"></td>' +
        '<td><input id="irPF' + i + '_hyst" type="number" min="0.2" max="3" step="0.1" value="' + (p.hystDeci / 10).toFixed(1) + '"></td>' +
        '<td><input id="irPF' + i + '_minOn" type="number" min="0" max="3600" value="' + (p.minOnS || 0) + '"></td>' +
        '<td><input id="irPF' + i + '_minOff" type="number" min="0" max="3600" value="' + (p.minOffS || 0) + '"></td>' +
        '<td><select id="irPF' + i + '_fan">' + fanOpts(p.fan) + '</select></td>' +
        '<td><select id="irPF' + i + '_swing"><option value="0"' + (!p.swing?' selected':'') + '>' + tr('irNo','Não') + '</option><option value="1"' + (p.swing?' selected':'') + '>' + tr('irYes','Sim') + '</option></select></td></tr>';
    }
    $('irProfBody').innerHTML = html;
    $('irCtlEn').value = ctlEnabled ? '1' : '0';
    $('irActiveProf').value = String(activeProf);
  }
  function saveProfiles() {
    var out = [];
    for (var i = 0; i < 5; i++) {
      out.push({
        mode: parseInt($('irPF' + i + '_mode').value, 10) || 0,
        targetDeci: Math.round(parseFloat($('irPF' + i + '_target').value || '24') * 10),
        hystDeci: Math.round(parseFloat($('irPF' + i + '_hyst').value || '0.5') * 10),
        minOnS: Math.max(0, parseInt($('irPF' + i + '_minOn').value || '0', 10) || 0),
        minOffS: Math.max(0, parseInt($('irPF' + i + '_minOff').value || '0', 10) || 0),
        fan: parseInt($('irPF' + i + '_fan').value, 10) || 0,
        swing: $('irPF' + i + '_swing').value === '1'
      });
    }
    var body = { control: { enabled: $('irCtlEn').value === '1', activeProfile: parseInt($('irActiveProf').value, 10) || 0, adaptiveMaxMin: Math.max(0, Math.min(60, parseInt($('irAdaptiveMax').value || '0', 10) || 0)) }, profiles: out };
    fetch('/api/ir/config', { method: 'POST', headers: { 'Content-Type': 'application/json' }, body: JSON.stringify(body) })
      .then(function (r) { return r.json().then(function (j) { return { ok: r.ok, j: j }; }); })
      .then(function (o) { setMsg('irProfMsg', o.ok ? tr('irSaved','Guardado.') : (o.j && o.j.msg) || tr('irSaveErr','Erro ao guardar'), o.ok); if (o.ok) loadConfig(); })
      .catch(function () { setMsg('irProfMsg', tr('irSaveErr','Erro ao guardar'), false); });
  }
  function renderSchedule() {
    var sc = S.schedule;
    $('irSchedEn').value = sc.enabled ? '1' : '0';
    $('irSchedHolSun').value = sc.holidayAsSunday ? '1' : '0';
    var dayKeys = ['irDaySun','irDayMon','irDayTue','irDayWed','irDayThu','irDayFri','irDaySat'];
    var dayFall = ['Dom','Seg','Ter','Qua','Qui','Sex','Sab'];
    var h = '';
    for (var i = 0; i < sc.weekly.length; i++) {
      var r = sc.weekly[i];
      var days = []; for (var d = 0; d < 7; d++) if ((r.daysMask & (1 << d)) !== 0) days.push(tr(dayKeys[d], dayFall[d]));
      h += '<tr><td>' + (r.enabled === false ? '<s>' : '') + days.join(' ') + (r.enabled === false ? '</s>' : '') + '</td><td>' + fmtTime(r.start) + '-' + fmtTime(r.end) + '</td><td>' + actionSummary(r.action) + '</td><td>' + delBtn('weekly', i) + '</td></tr>';
    }
    $('irWeeklyBody').innerHTML = h || emptyRow(4);
    h = '';
    for (i = 0; i < sc.exceptions.length; i++) { var e = sc.exceptions[i]; h += '<tr><td>' + fmtDate(e.date) + (e.allDay ? ' (24h)' : ' ' + fmtTime(e.start) + '-' + fmtTime(e.end)) + '</td><td>' + actionSummary(e.action) + '</td><td>' + delBtn('exceptions', i) + '</td></tr>'; }
    $('irExBody').innerHTML = h || emptyRow(3);
    h = '';
    for (i = 0; i < sc.vacations.length; i++) { var v = sc.vacations[i]; h += '<tr><td>' + fmtDate(v.startDate) + ' - ' + fmtDate(v.endDate) + '</td><td>' + actionSummary(v.action) + '</td><td>' + delBtn('vacations', i) + '</td></tr>'; }
    $('irVacBody').innerHTML = h || emptyRow(3);
    h = '';
    for (i = 0; i < sc.temporary.length; i++) { var t = sc.temporary[i]; h += '<tr><td>' + fmtDT(t.start) + ' - ' + fmtDT(t.end) + '</td><td>' + actionSummary(t.action) + '</td><td>' + delBtn('temporary', i) + '</td></tr>'; }
    $('irTmpBody').innerHTML = h || emptyRow(3);
    h = '';
    for (i = 0; i < sc.municipalHolidays.length; i++) { h += '<tr><td>' + fmtDate(sc.municipalHolidays[i]) + '</td><td>' + delBtn('municipalHolidays', i) + '</td></tr>'; }
    $('irMunBody').innerHTML = h || emptyRow(2);
    renderCalendar();
    loadNextEvents();
  }
  function isEventDate(ds) {
    var sc = S.schedule, i;
    for (i = 0; i < sc.municipalHolidays.length; i++) if (fmtDate(sc.municipalHolidays[i]) === ds) return true;
    for (i = 0; i < sc.exceptions.length; i++) if (fmtDate(sc.exceptions[i].date) === ds) return true;
    for (i = 0; i < sc.vacations.length; i++) { var v = sc.vacations[i]; if (ds >= fmtDate(v.startDate) && ds <= fmtDate(v.endDate)) return true; }
    return false;
  }
  function renderCalendar() {
    var base = new Date(); base.setDate(1); base.setMonth(base.getMonth() + calOffset);
    var y = base.getFullYear(), m = base.getMonth();
    $('irCalMonth').textContent = pad2(m + 1) + '/' + y;
    var names = [tr('irDaySun','Dom'), tr('irDayMon','Seg'), tr('irDayTue','Ter'), tr('irDayWed','Qua'), tr('irDayThu','Qui'), tr('irDayFri','Sex'), tr('irDaySat','Sab')];
    var html = ''; for (var i = 0; i < 7; i++) html += '<div class="d h">' + names[i] + '</div>';
    var first = new Date(y, m, 1).getDay();
    for (i = 0; i < first; i++) html += '<div class="d"></div>';
    var dim = new Date(y, m + 1, 0).getDate();
    var now = new Date();
    var today = now.getFullYear() + '-' + pad2(now.getMonth() + 1) + '-' + pad2(now.getDate());
    for (var d = 1; d <= dim; d++) {
      var ds = y + '-' + pad2(m + 1) + '-' + pad2(d);
      html += '<div class="d' + (ds === today ? ' today' : '') + (isEventDate(ds) ? ' evt' : '') + '">' + d + '</div>';
    }
    $('irCalGrid').innerHTML = html;
  }
  function loadNextEvents() {
    fetch('/api/ir/schedule/next', { cache: 'no-store' }).then(function (r) { return r.json(); }).then(function (d) {
      var el = $('irCalNextList'); if (!el) return;
      var list = (d && d.next) || [];
      if (!list.length) { el.className = 'empty'; el.textContent = tr('irNoCalendar','Sem calendário configurado.'); return; }
      el.className = '';
      var html = '';
      for (var i = 0; i < list.length; i++) {
        var t = list[i];
        var txt = String(t.at || '').replace('T', ' ') + ' - ' + (t.reason || '');
        if (t.hasAction && t.state) txt += ' ' + (t.state.power ? 'ON' : 'OFF') + ' ' + (t.state.mode || '') + ' ' + (t.state.tempC != null ? t.state.tempC + '\u00b0C' : '');
        html += '<div class="hint" style="margin:4px 0">' + txt + '</div>';
      }
      el.innerHTML = html;
    }).catch(function () {});
  }
  function saveSchedule() {
    S.schedule.enabled = $('irSchedEn').value === '1';
    S.schedule.holidayAsSunday = $('irSchedHolSun').value === '1';
    fetch('/api/ir/config', { method: 'POST', headers: { 'Content-Type': 'application/json' }, body: JSON.stringify({ schedule: S.schedule }) })
      .then(function (r) { return r.json().then(function (j) { return { ok: r.ok, j: j }; }); })
      .then(function (o) { setMsg('irSchedMsg', o.ok ? tr('irSaved','Guardado.') : (o.j && o.j.msg) || tr('irSaveErr','Erro ao guardar'), o.ok); if (o.ok) { loadConfig(); loadStatus(); } })
      .catch(function () { setMsg('irSchedMsg', tr('irSaveErr','Erro ao guardar'), false); });
  }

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
    if (d.override && d.override.active) $('irOverMsg').textContent = tr('irOverrideActive','Manual override') + ': ' + (d.override.remaining_s || 0) + ' s';
    else $('irOverMsg').textContent = '';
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
      S.schedule = normalizeSchedule(d.schedule);
      ctlEnabled = !!(d.control && d.control.enabled);
      activeProf = (d.control && typeof d.control.activeProfile === 'number') ? d.control.activeProfile : 0;
      adaptiveMax = (d.control && typeof d.control.adaptiveMaxMin === 'number') ? d.control.adaptiveMaxMin : 0;
      $('irAdaptiveMax').value = adaptiveMax;
      profiles = (d.profiles && d.profiles.length) ? d.profiles : profileDefaults();
      renderProfiles();
      renderSchedule();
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

  function sendOverride(minutes) {
    var st = readStateFromForm();
    var act = $('irOverAction').value || 'on';
    if (act === 'off') st.power = false; else { st.power = true; if (act === 'auto') st.mode = 'auto'; }
    var brand = $('irActiveBrand').value || S.brand || 'haier';
    fetch('/api/ir/override', { method: 'POST', headers: { 'Content-Type': 'application/json' }, body: JSON.stringify({ brand: brand, state: st, minutes: minutes }) })
      .then(function (r) { return r.json().then(function (j) { return { ok: r.ok, j: j }; }); })
      .then(function (o) { setMsg('irSendMsg', o.ok ? tr('irSent','Comando enviado.') : (o.j && o.j.msg) || tr('irSendErr','Falha no envio'), o.ok); if (o.ok) loadStatus(); })
      .catch(function () { setMsg('irSendMsg', tr('irSendErr','Falha no envio'), false); });
  }

  function bind() {
    ['irWk','irEx','irVac','irTmp'].forEach(function (p) { var el = $(p + 'Action'); if (el) el.innerHTML = actionFields(p); });
    $('irSchedSave').addEventListener('click', saveSchedule);
    $('irProfSave').addEventListener('click', saveProfiles);
    $('irWkAdd').addEventListener('click', function () {
      var mask = 0; if ($('irWkSun').checked) mask |= 1; if ($('irWkMon').checked) mask |= 2; if ($('irWkTue').checked) mask |= 4; if ($('irWkWed').checked) mask |= 8; if ($('irWkThu').checked) mask |= 16; if ($('irWkFri').checked) mask |= 32; if ($('irWkSat').checked) mask |= 64;
      var st = parseTimeStr($('irWkStart').value), en = parseTimeStr($('irWkEnd').value);
      if (!mask || !st || !en) { setMsg('irSchedMsg', tr('irErr','Erro'), false); return; }
      S.schedule.weekly.push({ enabled: true, daysMask: mask, start: st, end: en, action: readAction('irWk') });
      renderSchedule(); saveSchedule();
    });
    $('irExAdd').addEventListener('click', function () {
      var dt = parseDateStr($('irExDate').value); if (!dt) { setMsg('irSchedMsg', tr('irErr','Erro'), false); return; }
      var allDay = $('irExAllDay').value === '1';
      var st = parseTimeStr($('irExStart').value) || { hour: 0, minute: 0 }, en = parseTimeStr($('irExEnd').value) || { hour: 23, minute: 59 };
      S.schedule.exceptions.push({ enabled: true, allDay: allDay, date: dt, start: st, end: en, action: readAction('irEx') });
      renderSchedule(); saveSchedule();
    });
    $('irVacAdd').addEventListener('click', function () {
      var s1 = parseDateStr($('irVacStart').value), s2 = parseDateStr($('irVacEnd').value);
      if (!s1 || !s2 || fmtDate(s1) > fmtDate(s2)) { setMsg('irSchedMsg', tr('irErr','Erro'), false); return; }
      S.schedule.vacations.push({ enabled: true, startDate: s1, endDate: s2, action: readAction('irVac') });
      renderSchedule(); saveSchedule();
    });
    $('irTmpAdd').addEventListener('click', function () {
      var s1 = parseDTStr($('irTmpStart').value), s2 = parseDTStr($('irTmpEnd').value);
      if (!s1 || !s2 || fmtDT(s1) >= fmtDT(s2)) { setMsg('irSchedMsg', tr('irErr','Erro'), false); return; }
      S.schedule.temporary.push({ enabled: true, start: s1, end: s2, action: readAction('irTmp') });
      renderSchedule(); saveSchedule();
    });
    $('irMunAdd').addEventListener('click', function () {
      var d = parseDateStr($('irMunDate').value); if (!d) { setMsg('irSchedMsg', tr('irErr','Erro'), false); return; }
      S.schedule.municipalHolidays.push(d);
      renderSchedule(); saveSchedule();
    });
    $('tab-program').addEventListener('click', function (ev) {
      var b = ev.target && ev.target.closest ? ev.target.closest('.ir-del') : null; if (!b) return;
      var grp = b.getAttribute('data-grp'), idx = parseInt(b.getAttribute('data-idx'), 10);
      if (S.schedule[grp] && idx >= 0 && idx < S.schedule[grp].length) { S.schedule[grp].splice(idx, 1); renderSchedule(); saveSchedule(); }
    });
    $('irCalPrev').addEventListener('click', function () { calOffset--; renderCalendar(); });
    $('irCalNext').addEventListener('click', function () { calOffset++; renderCalendar(); });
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
    $('irOver30').addEventListener('click', function () { sendOverride(30); });
    $('irOver60').addEventListener('click', function () { sendOverride(60); });
    $('irOver120').addEventListener('click', function () { sendOverride(120); });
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
