#pragma once
// page_ir_asset.h — /ir page (Clima / IR). PROGMEM HTML fragment.
// Shell renderer adds DOCTYPE/head/body. No external libs.

#include "../../feature_flags.h"

static const char PAGE_IR[] PROGMEM = R"HTML(<style>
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
.ir-cal{display:grid;grid-template-columns:34px repeat(7,1fr);gap:2px;margin-top:8px}
.ir-cal .d{padding:5px 2px;text-align:center;border:1px solid var(--bdr,#334155);border-radius:4px;font-size:11px;min-height:18px}
.ir-cal .d.today{outline:2px solid #60a5fa}
.ir-cal .d.evt{background:#1e3a8a;color:#fff}
.ir-cal .h{font-weight:700;color:#94a3b8}
.ir-cal button.d{cursor:pointer;font:inherit;color:inherit}
.ir-cal button.d:hover{border-color:#60a5fa}
.ir-cal .d.selected{outline:2px solid #fbbf24}
.ir-cal .d.sun,.ir-cal .d.sat{color:#f87171}
.ir-cal .d.holiday{background:#7f1d1d;color:#fecaca}
.ir-cal .d.vacation{background:#14532d;color:#bbf7d0}
.ir-cal .d.exception{background:#78350f;color:#fde68a}
.ir-cal .d.temporary{background:#1e3a8a;color:#bfdbfe}
.ir-cal .d.municipal{background:#581c87;color:#e9d5ff}
.chk-row{display:flex;flex-wrap:wrap;gap:10px;align-items:center;margin:6px 0;font-size:12px}
</style>
<main class='page ir-page'><div class='wrap'>
  <div class='actions nav-inicio'><a href='/' class='btn' data-i18n='btnHome' title='Go to home page' data-i18n-title='otaTipHome'>🏠 Home</a></div>
  <h1 data-i18n='irConfigPageTitle'>⚙️ IR Configuration</h1>
  <div class='ir-brand-sub' data-i18n='irBrandSubtitle'>IR Automation Node</div>
  <p class='hint' data-i18n='irConfigSharedHint'>Shared IR configuration: learned commands, saved profiles, temperature control, schedules and holidays consumed by IR Climate and future IR pages.</p>

<div class='toolbar'>
    <button id='irRefreshBtn' class='btn btn-secondary' type='button' data-i18n='irBtnRefresh' title='🔄 Refresh' data-i18n-title='irBtnRefresh'>🔄 Refresh</button>
  </div>

<div class='section-box'>
  <h3 class='section-title' data-i18n='irStatusTitle'>📊 Status</h3>
  <p class='hint' data-i18n='irStatusHint'>Climate reading (AHT20/BMP280) and current A/C IR state.</p>
  <div class='status-grid'>
    <div class='status-item'><span class='status-label' data-i18n='irTempLbl'>Temperature</span><span id='irTemp' class='status-value'>--</span></div>
    <div class='status-item'><span class='status-label' data-i18n='irHumLbl'>Humidity</span><span id='irHum' class='status-value'>--</span></div>
    <div class='status-item'><span class='status-label' data-i18n='irPressLbl'>Pressure</span><span id='irPress' class='status-value'>--</span></div>
    <div class='status-item'><span class='status-label' data-i18n='irProfileLbl'>Active profile</span><span id='irProfile' class='status-value'>--</span></div>
    <div class='status-item'><span class='status-label' data-i18n='irAcStateLbl'>A/C state</span><span id='irAcState' class='status-value'>--</span></div>
    <div class='status-item'><span class='status-label' data-i18n='irNextEventLbl'>Next event</span><span id='irNext' class='status-value' data-i18n='irNone'>None</span></div>
  </div>
</div>

<div class='tabs'>
  <button class='tab-btn active' data-tab='room' data-i18n='irTabRoom' title='Room' data-i18n-title='irTabRoom'>Room</button>
  <button class='tab-btn' data-tab='program' data-i18n='irTabProgram' title='Schedule' data-i18n-title='irTabProgram'>Schedule</button>
  <button class='tab-btn' data-tab='profiles' data-i18n='irTabProfiles' title='Profiles' data-i18n-title='irTabProfiles'>Profiles</button>
  <button class='tab-btn' data-tab='acir' data-i18n='irTabAcIr' title='A/C & IR' data-i18n-title='irTabAcIr'>A/C & IR</button>
  <button class='tab-btn' data-tab='calendar' data-i18n='irTabCalendar' title='Calendar' data-i18n-title='irTabCalendar'>Calendar</button>
</div>

<div id='tab-room' class='tab-panel active'>
  <div class='section-box'>
    <h3 class='section-title' data-i18n='irRoomTitle'>🏠 Room</h3>
    <p class='hint' data-i18n='irRoomHint'>Quick A/C control and climate reading.</p>
    <div class='ac-grid'>
      <button id='irPowerOn' class='btn btn-primary' type='button' data-i18n='irBtnPowerOn' title='Power ON' data-i18n-title='irBtnPowerOn'>Power ON</button>
      <button id='irPowerOff' class='btn btn-danger' type='button' data-i18n='irBtnPowerOff' title='Power OFF' data-i18n-title='irBtnPowerOff'>Power OFF</button>
      <button id='irTempDown' class='btn btn-secondary' type='button' data-i18n='irBtnTempDown' title='-°C' data-i18n-title='irBtnTempDown'>-°C</button>
      <button id='irTempUp' class='btn btn-secondary' type='button' data-i18n='irBtnTempUp' title='+°C' data-i18n-title='irBtnTempUp'>+°C</button>
      <button id='irModeBtn' class='btn btn-secondary' type='button' data-i18n='irBtnMode' title='Mode' data-i18n-title='irBtnMode'>Mode</button>
      <button id='irFanBtn' class='btn btn-secondary' type='button' data-i18n='irBtnFan' title='Fan' data-i18n-title='irBtnFan'>Fan</button>
      <button id='irSwingBtn' class='btn btn-secondary' type='button' data-i18n='irBtnSwing' title='Swing' data-i18n-title='irBtnSwing'>Swing</button>
    </div>
    <div class='form-grid'>
      <div class='form-item'><label for='irOverAction' data-i18n='irOverrideLbl'>Manual override</label><select id='irOverAction' title='Manual override' data-i18n-title='irOverrideLbl'><option value='on' data-i18n='irOverOn'>On</option><option value='off' data-i18n='irOverOff'>Off</option><option value='auto' data-i18n='irOverAuto'>Auto</option></select></div>
    </div>
    <div class='form-actions'>
      <span class='hint' data-i18n='irOverrideDur'>Duration</span>
      <button id='irOver30' class='btn btn-secondary' type='button' title='Duration' data-i18n-title='irOverrideDur'><span data-i18n='irMin'>min</span> 30</button>
      <button id='irOver60' class='btn btn-secondary' type='button' title='Duration' data-i18n-title='irOverrideDur'><span data-i18n='irMin'>min</span> 60</button>
      <button id='irOver120' class='btn btn-secondary' type='button' title='Duration' data-i18n-title='irOverrideDur'><span data-i18n='irMin'>min</span> 120</button>
    </div>
    <div class='hint' id='irOverMsg' style='margin-top:6px'></div>
    <div class='hint' id='irSendMsg' style='margin-top:10px'></div>
  </div>
</div>

<div id='tab-program' class='tab-panel'>
  <div class='section-box'>
    <h3 class='section-title' data-i18n='irProgramTitle'>🗓️ Schedule</h3>
    <p class='hint' data-i18n='irProgramHint'>Weekly, exceptions, vacations, temporary programs and municipal holidays.</p>
    <div class='form-grid'>
      <div class='form-item'><label for='irSchedEn' data-i18n='irSchedEnabled'>Schedule enabled</label><select id='irSchedEn' title='Schedule enabled' data-i18n-title='irSchedEnabled'><option value='1' data-i18n='irYes'>Yes</option><option value='0' data-i18n='irNo'>No</option></select></div>
      <div class='form-item'><label for='irSchedHolSun' data-i18n='irHolAsSun'>Holiday as Sunday</label><select id='irSchedHolSun' title='Holiday as Sunday' data-i18n-title='irHolAsSun'><option value='1' data-i18n='irYes'>Yes</option><option value='0' data-i18n='irNo'>No</option></select></div>
    </div>

    <h4 class='section-title' data-i18n='irWeeklyTitle'>Weekly blocks</h4>
    <div class='table-wrap'><table><thead><tr><th data-i18n='irTblDays'>Days</th><th data-i18n='irTblTime'>Time</th><th data-i18n='irTblAction'>Action</th><th></th></tr></thead><tbody id='irWeeklyBody'><tr><td colspan='4' class='empty' data-i18n='irNoEvents'>No scheduled events.</td></tr></tbody></table></div>
    <div class='chk-row'>
      <label><input type='checkbox' id='irWkSun' title='Sun' data-i18n-title='irDaySun'> <span data-i18n='irDaySun'>Sun</span></label>
      <label><input type='checkbox' id='irWkMon' checked title='Mon' data-i18n-title='irDayMon'> <span data-i18n='irDayMon'>Mon</span></label>
      <label><input type='checkbox' id='irWkTue' checked title='Tue' data-i18n-title='irDayTue'> <span data-i18n='irDayTue'>Tue</span></label>
      <label><input type='checkbox' id='irWkWed' checked title='Wed' data-i18n-title='irDayWed'> <span data-i18n='irDayWed'>Wed</span></label>
      <label><input type='checkbox' id='irWkThu' checked title='Thu' data-i18n-title='irDayThu'> <span data-i18n='irDayThu'>Thu</span></label>
      <label><input type='checkbox' id='irWkFri' checked title='Fri' data-i18n-title='irDayFri'> <span data-i18n='irDayFri'>Fri</span></label>
      <label><input type='checkbox' id='irWkSat' title='Sat' data-i18n-title='irDaySat'> <span data-i18n='irDaySat'>Sat</span></label>
    </div>
    <div class='form-grid'>
      <div class='form-item'><label for='irWkStart' data-i18n='irStartLbl'>Start</label><input id='irWkStart' type='time' value='08:00' title='Start' data-i18n-title='irStartLbl'></div>
      <div class='form-item'><label for='irWkEnd' data-i18n='irEndLbl'>End</label><input id='irWkEnd' type='time' value='18:00' title='End' data-i18n-title='irEndLbl'></div>
    </div>
    <div class='form-grid' id='irWkAction'></div>
    <div class='form-actions'><button id='irWkAdd' class='btn btn-secondary' type='button' data-i18n='irAddWeekly' title='Add block' data-i18n-title='irAddWeekly'>Add block</button></div>

      </div>
</div>

<div id='tab-profiles' class='tab-panel'>
  <div class='section-box'>
    <h3 class='section-title' data-i18n='irProfilesTitle'>⚙️ Profiles</h3>
    <p class='hint' data-i18n='irProfilesHint'>Enable brands and set base state per profile. Saved to /config/ir.json.</p>
    <div class='form-grid'>
      <div class='form-item'><label for='irHaierEn' data-i18n='irHaierEnLbl'>Haier enabled</label><select id='irHaierEn' title='Haier enabled' data-i18n-title='irHaierEnLbl'><option value='1' data-i18n='irYes'>Yes</option><option value='0' data-i18n='irNo'>No</option></select></div>
      <div class='form-item'><label for='irBekoEn' data-i18n='irBekoEnLbl'>Beko enabled</label><select id='irBekoEn' title='Beko enabled' data-i18n-title='irBekoEnLbl'><option value='1' data-i18n='irYes'>Yes</option><option value='0' data-i18n='irNo'>No</option></select></div>
      <div class='form-item'><label for='irActiveBrand' data-i18n='irActiveBrandLbl'>Active brand</label><select id='irActiveBrand' title='Active brand' data-i18n-title='irActiveBrandLbl'><option value='haier'>Haier</option><option value='bekko'>Beko</option></select></div>
      <div class='form-item'><label for='irTempSet' data-i18n='irTempSetLbl'>Target temperature (°C)</label><input id='irTempSet' type='number' min='16' max='30' step='1' value='24' title='Target temperature (°C)' data-i18n-title='irTempSetLbl'></div>
      <div class='form-item'><label for='irModeSet' data-i18n='irModeSetLbl'>Mode</label><select id='irModeSet' title='Mode' data-i18n-title='irModeSetLbl'><option value='cool' data-i18n='irModeCool'>Cool</option><option value='heat' data-i18n='irModeHeat'>Heat</option><option value='auto' data-i18n='irModeAuto'>Auto</option><option value='dry' data-i18n='irModeDry'>Dry</option><option value='fan' data-i18n='irModeFan'>Fan</option></select></div>
      <div class='form-item'><label for='irFanSet' data-i18n='irFanSetLbl'>Fan</label><select id='irFanSet' title='Fan' data-i18n-title='irFanSetLbl'><option value='auto'>Auto</option><option value='low' data-i18n='irFanLow'>Low</option><option value='med' data-i18n='irFanMed'>Medium</option><option value='high' data-i18n='irFanHigh'>High</option></select></div>
      <div class='form-item'><label for='irSwingSet' data-i18n='irSwingSetLbl'>Swing</label><select id='irSwingSet' title='Swing' data-i18n-title='irSwingSetLbl'><option value='0' data-i18n='irNo'>No</option><option value='1' data-i18n='irYes'>Yes</option></select></div>
    </div>
  </div>
  <div class='section-box'>
    <h3 class='section-title' data-i18n='irCtlTitle'>Temperature control</h3>
    <p class='hint' data-i18n='irCtlHint'>Base profiles (hysteresis, protections) used when the schedule is inactive.</p>
    <div class='form-grid'>
      <div class='form-item'><label for='irCtlEn' data-i18n='irCtlEnLbl'>Control enabled</label><select id='irCtlEn' title='Control enabled' data-i18n-title='irCtlEnLbl'><option value='1' data-i18n='irYes'>Yes</option><option value='0' data-i18n='irNo'>No</option></select></div>
      <div class='form-item'><label for='irAdaptiveMax' data-i18n='irAdaptiveLbl'>Adaptive start (min)</label><input id='irAdaptiveMax' type='number' min='0' max='60' value='0' title='Adaptive start (min)' data-i18n-title='irAdaptiveLbl'></div>
      <div class='form-item'><label for='irActiveProf' data-i18n='irActiveProfLbl'>Base profile</label><select id='irActiveProf' title='Base profile' data-i18n-title='irActiveProfLbl'>
        <option value='0' data-i18n='irProf0'>Comfort</option><option value='1' data-i18n='irProf1'>Eco</option><option value='2' data-i18n='irProf2'>Night</option><option value='3' data-i18n='irProf3'>Away</option><option value='4' data-i18n='irProf4'>Vacation</option>
      </select></div>
    </div>
    <div class='table-wrap'><table><thead><tr>
      <th data-i18n='irProfileLbl'>Active profile</th><th data-i18n='irModeSetLbl'>Mode</th><th data-i18n='irTempSetLbl'>Target temperature (°C)</th>
      <th data-i18n='irHystLbl'>Hysteresis (°C)</th><th data-i18n='irMinOnLbl'>Min ON (s)</th><th data-i18n='irMinOffLbl'>Min OFF (s)</th>
      <th data-i18n='irFanSetLbl'>Fan</th><th data-i18n='irSwingSetLbl'>Swing</th>
    </tr></thead><tbody id='irProfBody'></tbody></table></div>
  </div>
  <div class='section-box'>
    <h3 class='section-title' data-i18n='irSavedRemTitle'>Saved IR profiles</h3>
    <div class='form-grid'>
      <div class='form-item'><label for='irRemName' data-i18n='irRemNameLbl'>Profile name</label><input id='irRemName' type='text' maxlength='24' placeholder='living_room' data-i18n-placeholder='irRemNamePh' title='Profile name' data-i18n-title='irRemNameLbl'></div>
    </div>
    <div class='form-actions'><button id='irRemSave' class='btn btn-secondary' type='button' data-i18n='irRemSaveBtn' title='Save profile' data-i18n-title='irRemSaveBtn'>💾 Save profile</button><span id='irRemMsg' class='hint'></span></div>
    <div class='table-wrap'><table><thead><tr><th data-i18n='irTblName'>Name</th><th data-i18n='irActiveBrandLbl'>Brand</th><th></th></tr></thead><tbody id='irRemBody'><tr><td colspan='3' class='empty' data-i18n='irNoEvents'>No scheduled events.</td></tr></tbody></table></div>
  </div>
</div>

<div id='tab-acir' class='tab-panel'>
  <div class='section-box'>
    <h3 class='section-title' data-i18n='irAcIrTitle'>📡 A/C & IR</h3>
    <p class='hint' data-i18n='irAcIrHint'>Manual send and IR command learning (raw). Send uses current profile/state.</p>
    <p class='hint' data-i18n='irLearnHelp'>1. Enter the learned profile name. 2. Press Learn and point the remote at the receiver. 3. Press Stop. 4. Press Save at the bottom of the page to store it.</p>
    <div class='form-actions'>
      <button id='irSendNow' class='btn btn-primary' type='button' data-i18n='irBtnSendNow' title='📤 Send state' data-i18n-title='irBtnSendNow'>📤 Send state</button>
      <button id='irLearnStart' class='btn btn-warn' type='button' data-i18n='irBtnLearnStart' title='⏺️ Learn' data-i18n-title='irBtnLearnStart'>⏺️ Learn</button>
      <button id='irLearnStop' class='btn btn-secondary' type='button' data-i18n='irBtnLearnStop' title='⏹️ Stop' data-i18n-title='irBtnLearnStop'>⏹️ Stop</button>
    </div>
    <div class='form-grid' style='margin-top:12px'>
      <div class='form-item'><label for='irLearnName' data-i18n='irLearnProfileLbl'>Learned profile name</label><input id='irLearnName' type='text' maxlength='24' placeholder='profile_name' data-i18n-placeholder='irLearnNamePh' title='Learned profile name' data-i18n-title='irLearnProfileLbl'></div>
      <div class='form-item'><label for='irLearnBtn' data-i18n='irLearnBtnLbl'>Logical button</label><select id='irLearnBtn' title='Logical button' data-i18n-title='irLearnBtnLbl'><option value='ON'>ON</option><option value='OFF'>OFF</option><option value='TEMP_UP'>TEMP_UP</option><option value='TEMP_DOWN'>TEMP_DOWN</option><option value='MODE'>MODE</option><option value='FAN'>FAN</option></select></div>
    </div>
    <div class='hint' id='irLearnMsg' style='margin-top:6px'></div>
    <div class='table-wrap' style='margin-top:12px'>
      <table><thead><tr><th data-i18n='irTblName'>Name</th><th data-i18n='irTblButton'>Button</th><th data-i18n='irTblCount'>Timings</th><th></th></tr></thead><tbody id='irLearnBody'><tr><td colspan='4' class='empty' data-i18n='irNoLearned'>No learned commands.</td></tr></tbody></table>
    </div>
  </div>
</div>

<div id='tab-calendar' class='tab-panel'>
  <div class='section-box'>
    <h3 class='section-title' data-i18n='irCalendarTitle'>📅 Calendar</h3>
    <p class='hint' data-i18n='irCalendarHint'>Click a day to mark vacations, exceptions, holidays or a temporary program. Weekends and holidays are highlighted; national holidays follow the Wi-Fi location country.</p>
    <div class='form-actions'>
      <button id='irCalPrev' class='btn btn-secondary' type='button' data-i18n='irCalPrev' title='◀ Month' data-i18n-title='irCalPrev'>◀ Month</button>
      <strong id='irCalMonth'></strong>
      <button id='irCalNext' class='btn btn-secondary' type='button' data-i18n='irCalNext' title='Month ▶' data-i18n-title='irCalNext'>Month ▶</button>
    </div>
    <div id='irCalGrid' class='ir-cal'></div>
    <div class='hint' id='irCalLegend' style='margin:6px 0'>
      <span data-i18n='irLegendHoliday'>Holiday</span> · <span data-i18n='irVacationsTitle'>Vacations</span> · <span data-i18n='irExceptionsTitle'>Exceptions</span> · <span data-i18n='irTemporaryTitle'>Temporary program</span> · <span data-i18n='irMunicipalTitle'>Municipal holidays</span>
    </div>
    <h4 class='section-title' data-i18n='irCalendarEventsTitle'>Events in this month</h4>
    <div id='irCalEvents' class='hint'></div>
    <h4 class='section-title' data-i18n='irCalAddTitle'>Mark on selected day</h4>
    <div class='hint' id='irCalSelInfo'></div>
    <div class='form-grid'>
      <div class='form-item'><label for='irCalType' data-i18n='irCalTypeLbl'>Type</label><select id='irCalType' title='Event type' data-i18n-title='irCalTypeLbl'>
        <option value='exception' data-i18n='irExceptionsTitle'>Exceptions</option>
        <option value='vacation' data-i18n='irVacationsTitle'>Vacations</option>
        <option value='municipal' data-i18n='irMunicipalTitle'>Municipal holidays</option>
        <option value='temporary' data-i18n='irTemporaryTitle'>Temporary program</option>
      </select></div>
      <div class='form-item' id='irCalDateBox'><label for='irCalDate' data-i18n='irTblDate'>Date</label><input id='irCalDate' type='date' title='Date' data-i18n-title='irTblDate'></div>
      <div class='form-item' id='irCalEndBox'><label for='irCalEnd' data-i18n='irCalEndLbl'>End date</label><input id='irCalEnd' type='date' title='End date' data-i18n-title='irCalEndLbl'></div>
      <div class='form-item' id='irCalAllDayBox'><label for='irCalAllDay' data-i18n='irAllDayLbl'>All day</label><select id='irCalAllDay' title='All day' data-i18n-title='irAllDayLbl'><option value='1' data-i18n='irYes'>Yes</option><option value='0' data-i18n='irNo'>No</option></select></div>
      <div class='form-item' id='irCalStartTimeBox'><label for='irCalStartTime' data-i18n='irStartLbl'>Start</label><input id='irCalStartTime' type='time' value='08:00' title='Start time' data-i18n-title='irStartLbl'></div>
      <div class='form-item' id='irCalEndTimeBox'><label for='irCalEndTime' data-i18n='irEndLbl'>End</label><input id='irCalEndTime' type='time' value='18:00' title='End time' data-i18n-title='irEndLbl'></div>
      <div class='form-item' id='irCalStartDTBox'><label for='irCalStartDT' data-i18n='irStartLbl'>Start</label><input id='irCalStartDT' type='datetime-local' title='Start date/time' data-i18n-title='irStartLbl'></div>
      <div class='form-item' id='irCalEndDTBox'><label for='irCalEndDT' data-i18n='irEndLbl'>End</label><input id='irCalEndDT' type='datetime-local' title='End date/time' data-i18n-title='irEndLbl'></div>
    </div>
    <div class='form-grid' id='irCalAction'></div>
    <div class='form-actions'><button id='irCalAdd' class='btn btn-secondary' type='button' data-i18n='irCalAddBtn' title='Add to calendar' data-i18n-title='irCalAddBtn'>➤ Mark on calendar</button></div>
    <h4 class='section-title' data-i18n='irNextEvents'>Next transitions</h4>
    <div id='irCalNextList' class='empty' data-i18n='irNoCalendar'>No calendar configured.</div>
  </div>
</div>
  <div class='actions' style='justify-content:center;margin-top:18px'>
    <button id='irSaveAll' class='btn btn-primary' type='button' data-i18n='irBtnSave' title='💾 Save' data-i18n-title='irBtnSave'>💾 Save</button>
    <span id='irSaveAllMsg' class='hint' style='margin:0'></span>
  </div>
</div></main>
<script>
(function () {
  var S = { brand: 'haier', state: { power: true, mode: 'cool', temp_c: 24, fan: 'auto', swing: false } };
  var calOffset = 0, calSelDate = '', calHolidays = [], calHolidayKey = '';
  S.remotes = [];
  var lastCaptureCount = 0;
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
    var modeOpts = '<option value="0">' + m('irModeCool', 'Cool') + '</option><option value="1">' + m('irModeHeat', 'Heat') + '</option><option value="2">' + m('irModeAuto', 'Auto') + '</option><option value="3">' + m('irModeDry', 'Dry') + '</option><option value="4">' + m('irModeFan', 'Fan') + '</option>';
    var fanOpts = '<option value="0">Auto</option><option value="1">' + m('irFanLow', 'Low') + '</option><option value="2">' + m('irFanMed', 'Medium') + '</option><option value="3">' + m('irFanHigh', 'High') + '</option>';
    var bT = m('irBrand', 'Brand'), pT = m('irPower', 'State'), mT = m('irModeSetLbl', 'Mode'), tT = m('irTempSetLbl', 'Target temperature (°C)'), fT = m('irFanSetLbl', 'Fan'), sT = m('irSwingSetLbl', 'Swing');
    return '<div class="form-item"><label for="' + p + 'Brand">' + bT + '</label><select id="' + p + 'Brand" title="' + bT + '" data-i18n-title="irBrand"><option value="0">Haier</option><option value="1">Beko</option></select></div>' +
      '<div class="form-item"><label for="' + p + 'Power">' + pT + '</label><select id="' + p + 'Power" title="' + pT + '" data-i18n-title="irPower"><option value="1">ON</option><option value="0">OFF</option></select></div>' +
      '<div class="form-item"><label for="' + p + 'Mode">' + mT + '</label><select id="' + p + 'Mode" title="' + mT + '" data-i18n-title="irModeSetLbl">' + modeOpts + '</select></div>' +
      '<div class="form-item"><label for="' + p + 'Temp">' + tT + '</label><input id="' + p + 'Temp" type="number" min="16" max="30" value="24" title="' + tT + '" data-i18n-title="irTempSetLbl"></div>' +
      '<div class="form-item"><label for="' + p + 'Fan">' + fT + '</label><select id="' + p + 'Fan" title="' + fT + '" data-i18n-title="irFanSetLbl">' + fanOpts + '</select></div>' +
      '<div class="form-item"><label for="' + p + 'Swing">' + sT + '</label><select id="' + p + 'Swing" title="' + sT + '" data-i18n-title="irSwingSetLbl"><option value="0">' + m('irNo', 'No') + '</option><option value="1">' + m('irYes', 'Yes') + '</option></select></div>';
  }
  function readAction(p) {
    return { brand: parseInt($(p + 'Brand').value, 10) || 0,
      state: { power: $(p + 'Power').value === '1', mode: parseInt($(p + 'Mode').value, 10) || 0,
        tempC: Math.max(16, Math.min(30, parseInt($(p + 'Temp').value || '24', 10))),
        fan: parseInt($(p + 'Fan').value, 10) || 0, swing: $(p + 'Swing').value === '1' } };
  }
  function actionSummary(a) {
    if (!a || !a.state) return '--';
    var st = a.state; var modes = [tr('irModeCool', 'Cool'), tr('irModeHeat', 'Heat'), tr('irModeAuto', 'Auto'), tr('irModeDry', 'Dry'), tr('irModeFan', 'Fan')];
    var fans = ['Auto', tr('irFanLow', 'Low'), tr('irFanMed', 'Medium'), tr('irFanHigh', 'High')];
    return (a.brand === 1 ? 'Beko' : 'Haier') + ' ' + (st.power ? 'ON' : 'OFF') + ' ' + modes[st.mode || 0] + ' ' + (st.tempC || 24) + '\u00b0C ' + fans[st.fan || 0] + (st.swing ? ' swing' : '');
  }
  function delBtn(grp, idx) { var t = tr('irRemove', 'Remove'); return '<button class="btn btn-danger ir-del" type="button" data-grp="' + grp + '" data-idx="' + idx + '" title="' + t + '" data-i18n-title="irRemove">' + t + '</button>'; }
  function emptyRow(cols) { return '<tr><td colspan="' + cols + '" class="empty">' + tr('irNoEvents', 'No scheduled events.') + '</td></tr>'; }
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
    var names = [tr('irProf0', 'Comfort'), tr('irProf1', 'Eco'), tr('irProf2', 'Night'), tr('irProf3', 'Away'), tr('irProf4', 'Vacation')];
    var modeOpts = function (sel) { return '<option value="0"' + (sel===0?' selected':'') + '>' + tr('irProfOff', 'Off') + '</option><option value="1"' + (sel===1?' selected':'') + '>' + tr('irModeCool', 'Cool') + '</option><option value="2"' + (sel===2?' selected':'') + '>' + tr('irModeHeat', 'Heat') + '</option><option value="3"' + (sel===3?' selected':'') + '>' + tr('irModeAuto', 'Auto') + '</option>'; };
    var fanOpts = function (sel) { return '<option value="0"' + (sel===0?' selected':'') + '>Auto</option><option value="1"' + (sel===1?' selected':'') + '>' + tr('irFanLow', 'Low') + '</option><option value="2"' + (sel===2?' selected':'') + '>' + tr('irFanMed', 'Medium') + '</option><option value="3"' + (sel===3?' selected':'') + '>' + tr('irFanHigh', 'High') + '</option>'; };
    var html = '';
    for (var i = 0; i < 5; i++) {
      var p = profiles[i] || profileDefaults()[i];
      var mt = tr('irModeSetLbl', 'Mode'), tt = tr('irTempSetLbl', 'Target temperature (°C)'), ht = tr('irHystLbl', 'Hysteresis (°C)'), ont = tr('irMinOnLbl', 'Min ON (s)'), offt = tr('irMinOffLbl', 'Min OFF (s)'), ft = tr('irFanSetLbl', 'Fan'), st = tr('irSwingSetLbl', 'Swing');
      html += '<tr><td>' + names[i] + '</td><td><select id="irPF' + i + '_mode" title="' + mt + '" data-i18n-title="irModeSetLbl">' + modeOpts(p.mode) + '</select></td>' +
        '<td><input id="irPF' + i + '_target" type="number" min="16" max="30" step="0.1" value="' + (p.targetDeci / 10).toFixed(1) + '" title="' + tt + '" data-i18n-title="irTempSetLbl"></td>' +
        '<td><input id="irPF' + i + '_hyst" type="number" min="0.2" max="3" step="0.1" value="' + (p.hystDeci / 10).toFixed(1) + '" title="' + ht + '" data-i18n-title="irHystLbl"></td>' +
        '<td><input id="irPF' + i + '_minOn" type="number" min="0" max="3600" value="' + (p.minOnS || 0) + '" title="' + ont + '" data-i18n-title="irMinOnLbl"></td>' +
        '<td><input id="irPF' + i + '_minOff" type="number" min="0" max="3600" value="' + (p.minOffS || 0) + '" title="' + offt + '" data-i18n-title="irMinOffLbl"></td>' +
        '<td><select id="irPF' + i + '_fan" title="' + ft + '" data-i18n-title="irFanSetLbl">' + fanOpts(p.fan) + '</select></td>' +
        '<td><select id="irPF' + i + '_swing" title="' + st + '" data-i18n-title="irSwingSetLbl"><option value="0"' + (!p.swing?' selected':'') + '>' + tr('irNo', 'No') + '</option><option value="1"' + (p.swing?' selected':'') + '>' + tr('irYes', 'Yes') + '</option></select></td></tr>';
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
      .then(function (o) { setMsg('irProfMsg', o.ok ? tr('irSaved', 'Saved.') : (o.j && o.j.msg) || tr('irSaveErr', 'Save error'), o.ok); if (o.ok) loadConfig(); })
      .catch(function () { setMsg('irProfMsg', tr('irSaveErr', 'Save error'), false); });
  }
  function renderSchedule() {
    var sc = S.schedule;
    $('irSchedEn').value = sc.enabled ? '1' : '0';
    $('irSchedHolSun').value = sc.holidayAsSunday ? '1' : '0';
    var dayKeys = ['irDaySun','irDayMon','irDayTue','irDayWed','irDayThu','irDayFri','irDaySat'];
    var dayFall = ['Sun','Mon','Tue','Wed','Thu','Fri','Sat'];
    var h = '';
    for (var i = 0; i < sc.weekly.length; i++) {
      var r = sc.weekly[i];
      var days = []; for (var d = 0; d < 7; d++) if ((r.daysMask & (1 << d)) !== 0) days.push(tr(dayKeys[d], dayFall[d]));
      h += '<tr><td>' + (r.enabled === false ? '<s>' : '') + days.join(' ') + (r.enabled === false ? '</s>' : '') + '</td><td>' + fmtTime(r.start) + '-' + fmtTime(r.end) + '</td><td>' + actionSummary(r.action) + '</td><td>' + delBtn('weekly', i) + '</td></tr>';
    }
    $('irWeeklyBody').innerHTML = h || emptyRow(4);
    renderCalendar();
    loadNextEvents();
  }
  function isoWeek(d) {
    var t = new Date(Date.UTC(d.getFullYear(), d.getMonth(), d.getDate()));
    var dn = t.getUTCDay() || 7; t.setUTCDate(t.getUTCDate() + 4 - dn);
    var y0 = new Date(Date.UTC(t.getUTCFullYear(), 0, 1));
    return Math.ceil((((t - y0) / 86400000) + 1) / 7);
  }
  function pad2n(n) { return (n < 10 ? '0' : '') + n; }
  function mkDate(y, m, d) { return y + '-' + pad2n(m) + '-' + pad2n(d); }
  function holidayName(ds) { for (var i = 0; i < calHolidays.length; i++) if (calHolidays[i].date === ds) return calHolidays[i].name || tr('irLegendHoliday', 'Holiday'); return ''; }
  function eventsOn(ds) {
    var out = [], sc = S.schedule, i;
    var hn = holidayName(ds); if (hn) out.push({ kind: 'holiday', label: tr('irLegendHoliday', 'Holiday') + ': ' + hn });
    for (i = 0; i < sc.municipalHolidays.length; i++) if (fmtDate(sc.municipalHolidays[i]) === ds) out.push({ kind: 'municipal', label: tr('irMunicipalTitle', 'Municipal holidays'), grp: 'municipalHolidays', idx: i });
    for (i = 0; i < sc.exceptions.length; i++) if (fmtDate(sc.exceptions[i].date) === ds) out.push({ kind: 'exception', label: tr('irExceptionsTitle', 'Exceptions'), grp: 'exceptions', idx: i });
    for (i = 0; i < sc.vacations.length; i++) { var v = sc.vacations[i]; if (ds >= fmtDate(v.startDate) && ds <= fmtDate(v.endDate)) out.push({ kind: 'vacation', label: tr('irVacationsTitle', 'Vacations'), grp: 'vacations', idx: i }); }
    for (i = 0; i < sc.temporary.length; i++) { var t = sc.temporary[i]; if (ds >= fmtDate(t.start.date) && ds <= fmtDate(t.end.date)) out.push({ kind: 'temporary', label: tr('irTemporaryTitle', 'Temporary program'), grp: 'temporary', idx: i }); }
    return out;
  }
  function loadHolidays(year) {
    var key = String(year);
    if (calHolidayKey === key) return;
    calHolidayKey = key;
    fetch('/api/ir/holidays?year=' + encodeURIComponent(key), { cache: 'no-store' }).then(function (r) { return r.json(); }).then(function (d) {
      if (d && d.ok) calHolidays = d.holidays || [];
      renderCalendar();
    }).catch(function () { renderCalendar(); });
  }
  function updateCalFields() {
    var typ = $('irCalType') ? $('irCalType').value : 'exception';
    function show(id, on) { var e = $(id); if (e && e.parentNode) e.parentNode.style.display = on ? '' : 'none'; }
    show('irCalDateBox', typ !== 'temporary');
    show('irCalEndBox', typ === 'vacation');
    show('irCalAllDayBox', typ === 'exception');
    var allDay = typ !== 'exception' || ($('irCalAllDay') && $('irCalAllDay').value === '1');
    show('irCalStartTimeBox', typ === 'exception' && !allDay);
    show('irCalEndTimeBox', typ === 'exception' && !allDay);
    show('irCalStartDTBox', typ === 'temporary');
    show('irCalEndDTBox', typ === 'temporary');
    var actBox = $('irCalAction'); if (actBox && actBox.parentNode) actBox.parentNode.style.display = (typ === 'municipal') ? 'none' : '';
    if ($('irCalSelInfo')) $('irCalSelInfo').textContent = calSelDate ? (tr('irCalSelLbl', 'Selected day') + ': ' + calSelDate) : '';
  }
  function renderCalendar() {
    var base = new Date(); base.setDate(1); base.setMonth(base.getMonth() + calOffset);
    var y = base.getFullYear(), m = base.getMonth();
    if (!calHolidayKey || calHolidayKey !== String(y)) loadHolidays(y);
    if ($('irCalMonth')) $('irCalMonth').textContent = pad2n(m + 1) + '/' + y;
    var names = [tr('irDaySun', 'Sun'), tr('irDayMon', 'Mon'), tr('irDayTue', 'Tue'), tr('irDayWed', 'Wed'), tr('irDayThu', 'Thu'), tr('irDayFri', 'Fri'), tr('irDaySat', 'Sat')];
    var html = '<div class="d h wnum">' + tr('irCalCw', 'CW') + '</div>';
    for (var i = 0; i < 7; i++) html += '<div class="d h">' + names[i] + '</div>';
    var first = new Date(y, m, 1);
    var start = new Date(y, m, 1 - first.getDay());
    var dim = new Date(y, m + 1, 0).getDate();
    var now = new Date(), today = mkDate(now.getFullYear(), now.getMonth() + 1, now.getDate());
    if (!calSelDate) calSelDate = today;
    var cur = new Date(start.getTime());
    for (var w = 0; w < 6; w++) {
      html += '<div class="d h wnum">' + isoWeek(cur) + '</div>';
      for (var d = 0; d < 7; d++) {
        var cy = cur.getFullYear(), cm = cur.getMonth() + 1, cd = cur.getDate();
        if (cur.getMonth() !== m) { html += '<div class="d"></div>'; }
        else {
          var ds = mkDate(cy, cm, cd);
          var evs = eventsOn(ds);
          var cls = 'd';
          if (d === 0) cls += ' sun'; if (d === 6) cls += ' sat';
          if (ds === today) cls += ' today';
          if (ds === calSelDate) cls += ' selected';
          for (var e = 0; e < evs.length; e++) cls += ' ' + evs[e].kind;
          var ttl = evs.map(function (x) { return x.label; }).join(' | ');
          html += '<button type="button" class="' + cls + '" data-date="' + ds + '" title="' + ttl.replace(/"/g, '&quot;') + '">' + cd + '</button>';
        }
        cur.setDate(cur.getDate() + 1);
      }
      if (cur.getMonth() !== m && cur > new Date(y, m + 1, 0)) break;
    }
    if ($('irCalGrid')) $('irCalGrid').innerHTML = html;
    renderCalendarEvents();
    updateCalFields();
  }
  function renderCalendarEvents() {
    var box = $('irCalEvents'); if (!box) return;
    var base = new Date(); base.setDate(1); base.setMonth(base.getMonth() + calOffset);
    var y = base.getFullYear(), m = base.getMonth(), pfx = y + '-' + pad2n(m + 1);
    var rows = [], sc = S.schedule, i;
    for (i = 0; i < calHolidays.length; i++) if (String(calHolidays[i].date || '').indexOf(pfx) === 0) rows.push('<div>🎉 ' + calHolidays[i].date + ' — ' + (calHolidays[i].name || '') + '</div>');
    function del(grp, idx) { return ' <button type="button" class="btn btn-danger ir-cal-rem" data-grp="' + grp + '" data-idx="' + idx + '" title="' + tr('irRemove', 'Remove') + '" data-i18n-title="irRemove">' + tr('irRemove', 'Remove') + '</button>'; }
    for (i = 0; i < sc.municipalHolidays.length; i++) { var ds = fmtDate(sc.municipalHolidays[i]); if (ds.indexOf(pfx) === 0) rows.push('<div>📌 ' + ds + ' — ' + tr('irMunicipalTitle', 'Municipal holidays') + del('municipalHolidays', i) + '</div>'); }
    for (i = 0; i < sc.exceptions.length; i++) { var ex = sc.exceptions[i], eds = fmtDate(ex.date); if (eds.indexOf(pfx) === 0) rows.push('<div>⚠️ ' + eds + ' — ' + tr('irExceptionsTitle', 'Exceptions') + del('exceptions', i) + '</div>'); }
    for (i = 0; i < sc.vacations.length; i++) { var v = sc.vacations[i], vs = fmtDate(v.startDate), ve = fmtDate(v.endDate); if (ve >= pfx + '-01' && vs <= pfx + '-31') rows.push('<div>🏖️ ' + vs + ' → ' + ve + ' — ' + tr('irVacationsTitle', 'Vacations') + del('vacations', i) + '</div>'); }
    for (i = 0; i < sc.temporary.length; i++) { var t = sc.temporary[i], ts = fmtDate(t.start.date), te = fmtDate(t.end.date); if (te >= pfx + '-01' && ts <= pfx + '-31') rows.push('<div>⏱️ ' + ts + ' → ' + te + ' — ' + tr('irTemporaryTitle', 'Temporary program') + del('temporary', i) + '</div>'); }
    box.innerHTML = rows.length ? rows.join('') : '<div class="empty">' + tr('irNoEvents', 'No scheduled events.') + '</div>';
  }
  function addCalendarEvent() {
    var typ = $('irCalType') ? $('irCalType').value : 'exception';
    var sel = parseDateStr($('irCalDate') ? $('irCalDate').value : '') || parseDateStr(calSelDate);
    if (!sel) return;
    if (typ === 'municipal') {
      S.schedule.municipalHolidays.push(sel);
    } else if (typ === 'exception') {
      var allDay = $('irCalAllDay').value === '1';
      var st = allDay ? { hour: 0, minute: 0 } : (parseTimeStr($('irCalStartTime').value) || { hour: 8, minute: 0 });
      var en = allDay ? { hour: 23, minute: 59 } : (parseTimeStr($('irCalEndTime').value) || { hour: 18, minute: 0 });
      S.schedule.exceptions.push({ enabled: true, allDay: allDay, date: sel, start: st, end: en, action: readAction('irCalAction') });
    } else if (typ === 'vacation') {
      var end = parseDateStr($('irCalEnd').value) || sel;
      if (fmtDate(end) < fmtDate(sel)) end = sel;
      S.schedule.vacations.push({ enabled: true, startDate: sel, endDate: end, action: readAction('irCalAction') });
    } else if (typ === 'temporary') {
      var s1 = parseDTStr($('irCalStartDT').value), s2 = parseDTStr($('irCalEndDT').value);
      if (!s1 || !s2 || fmtDT(s1) >= fmtDT(s2)) return;
      S.schedule.temporary.push({ enabled: true, start: s1, end: s2, action: readAction('irCalAction') });
    }
    renderCalendar();
  }
  function loadNextEvents() {
    fetch('/api/ir/schedule/next', { cache: 'no-store' }).then(function (r) { return r.json(); }).then(function (d) {
      var el = $('irCalNextList'); if (!el) return;
      var list = (d && d.next) || [];
      if (!list.length) { el.className = 'empty'; el.textContent = tr('irNoCalendar', 'No calendar configured.'); return; }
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
      .then(function (o) { setMsg('irSchedMsg', o.ok ? tr('irSaved', 'Saved.') : (o.j && o.j.msg) || tr('irSaveErr', 'Save error'), o.ok); if (o.ok) { loadConfig(); loadStatus(); } })
      .catch(function () { setMsg('irSchedMsg', tr('irSaveErr', 'Save error'), false); });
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
    $('irNext').textContent = (d.next_event && d.next_event.label) ? d.next_event.label : tr('irNone', 'None');
    if (d.override && d.override.active) $('irOverMsg').textContent = tr('irOverrideActive', 'Manual override') + ': ' + (d.override.remaining_s || 0) + ' s';
    else $('irOverMsg').textContent = '';
    if (d.profiles) {
      $('irHaierEn').value = d.profiles.haier_enabled ? '1' : '0';
      $('irBekoEn').value = d.profiles.bekko_enabled ? '1' : '0';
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
      $('irBekoEn').value = d.bekko_enabled ? '1' : '0';
      S.schedule = normalizeSchedule(d.schedule);
      loadRemotes();
      ctlEnabled = !!(d.control && d.control.enabled);
      activeProf = (d.control && typeof d.control.activeProfile === 'number') ? d.control.activeProfile : 0;
      adaptiveMax = (d.control && typeof d.control.adaptiveMaxMin === 'number') ? d.control.adaptiveMaxMin : 0;
      $('irAdaptiveMax').value = adaptiveMax;
      profiles = (d.profiles && d.profiles.length) ? d.profiles : profileDefaults();
      renderProfiles();
      renderSchedule();
      var body = $('irLearnBody');
      var arr = d.learned || [];
      if (!arr.length) { body.innerHTML = '<tr><td colspan="4" class="empty">' + tr('irNoLearned', 'No learned commands.') + '</td></tr>'; return; }
      var html = '';
      var sendT = tr('irBtnSend', 'Send'), delT = tr('irRemove', 'Remove');
      for (var i = 0; i < arr.length; i++) {
        var it = arr[i];
        var nm = String(it.name || '').replace(/&/g, '&amp;').replace(/"/g, '&quot;').replace(/</g, '&lt;');
        html += '<tr><td>' + nm + '</td><td>' + (it.button || '') + '</td><td>' + (it.count || 0) + '</td>' +
          '<td><button class="btn btn-secondary ir-learn-send" type="button" data-name="' + nm + '" title="' + sendT + '" data-i18n-title="irBtnSend">' + sendT + '</button> ' +
          '<button class="btn btn-danger ir-learn-del" type="button" data-name="' + nm + '" title="' + delT + '" data-i18n-title="irRemove">' + delT + '</button></td></tr>';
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
    var payload = { haier_enabled: $('irHaierEn').value === '1', bekko_enabled: $('irBekoEn').value === '1' };
    payload[brand] = st;
    fetch('/api/ir/config', { method: 'POST', headers: { 'Content-Type': 'application/json' }, body: JSON.stringify(payload) })
      .then(function (r) { return r.json().then(function (j) { return { ok: r.ok, j: j }; }); })
      .then(function (o) { setMsg('irConfigMsg', o.ok ? tr('irSaved', 'Saved.') : (o.j && o.j.msg) || tr('irSaveErr', 'Save error'), o.ok); if (o.ok) loadStatus(); })
      .catch(function () { setMsg('irConfigMsg', tr('irSaveErr', 'Save error'), false); });
  }

  function sendState(state) {
    var brand = $('irActiveBrand').value || S.brand || 'haier';
    S.brand = brand; S.state = state;
    $('irProfile').textContent = brand; $('irAcState').textContent = fmtState(state);
    fetch('/api/ir/ac/send', { method: 'POST', headers: { 'Content-Type': 'application/json' }, body: JSON.stringify({ brand: brand, state: state }) })
      .then(function (r) { return r.json().then(function (j) { return { ok: r.ok, j: j }; }); })
      .then(function (o) { setMsg('irSendMsg', o.ok ? tr('irSent', 'Command sent.') : (o.j && o.j.msg) || tr('irSendErr', 'Send failed'), o.ok); })
      .catch(function () { setMsg('irSendMsg', tr('irSendErr', 'Send failed'), false); });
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
      .then(function (o) { setMsg('irSendMsg', o.ok ? tr('irSent', 'Command sent.') : (o.j && o.j.msg) || tr('irSendErr', 'Send failed'), o.ok); if (o.ok) loadStatus(); })
      .catch(function () { setMsg('irSendMsg', tr('irSendErr', 'Send failed'), false); });
  }

  function collectProfiles() {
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
    return out;
  }
  function renderRemotes() {
    var body = $('irRemBody'); if (!body) return;
    if (!S.remotes || !S.remotes.length) { body.innerHTML = '<tr><td colspan="3" class="empty">' + tr('irNoEvents', 'No scheduled events.') + '</td></tr>'; return; }
    var html = '';
    for (var i = 0; i < S.remotes.length; i++) {
      var it = S.remotes[i];
      var del = tr('irRemove', 'Remove');
      html += '<tr><td>' + String(it.name || '').replace(/&/g, '&amp;').replace(/</g, '&lt;') + '</td><td>' + (it.brand || 'haier') + '</td><td><button class="btn btn-danger ir-rem-del" type="button" data-name="' + String(it.name || '').replace(/"/g, '&quot;') + '" title="' + del + '" data-i18n-title="irRemove">' + del + '</button></td></tr>';
    }
    body.innerHTML = html;
  }
  function loadRemotes() {
    fetch('/api/ir/remotes', { cache: 'no-store' }).then(function (r) { return r.json(); }).then(function (d) {
      S.remotes = (d && d.remotes) || []; renderRemotes();
    }).catch(function () {});
  }
  function saveRemote() {
    var name = $('irRemName').value.trim();
    if (!name) { setMsg('irRemMsg', tr('irSaveErr', 'Save error'), false); return; }
    var st = readStateFromForm();
    fetch('/api/ir/remotes', { method: 'POST', headers: { 'Content-Type': 'application/json' }, body: JSON.stringify({ name: name, brand: S.brand || 'haier', state: st }) })
      .then(function (r) { return r.json().then(function (j) { return { ok: r.ok, j: j }; }); })
      .then(function (o) { setMsg('irRemMsg', o.ok ? tr('irSaved', 'Saved.') : (o.j && o.j.msg) || tr('irSaveErr', 'Save error'), o.ok); if (o.ok) { $('irRemName').value = ''; loadRemotes(); } })
      .catch(function () { setMsg('irRemMsg', tr('irSaveErr', 'Save error'), false); });
  }
  function saveAllIr() {
    S.schedule.enabled = $('irSchedEn').value === '1';
    S.schedule.holidayAsSunday = $('irSchedHolSun').value === '1';
    var brand = $('irActiveBrand').value || S.brand || 'haier';
    S.brand = brand; S.state = readStateFromForm();
    var payload = {
      haier_enabled: $('irHaierEn').value === '1',
      bekko_enabled: $('irBekoEn').value === '1',
      [brand]: S.state,
      schedule: S.schedule,
      control: { enabled: $('irCtlEn').value === '1', activeProfile: parseInt($('irActiveProf').value, 10) || 0, adaptiveMaxMin: Math.max(0, Math.min(60, parseInt($('irAdaptiveMax').value || '0', 10) || 0)) },
      profiles: collectProfiles()
    };
    var chain = Promise.resolve();
    var lname = ($('irLearnName') ? $('irLearnName').value.trim() : '');
    if (lastCaptureCount >= 2 && lname) {
      chain = fetch('/api/ir/learn/save', { method: 'POST', headers: { 'Content-Type': 'application/json' }, body: JSON.stringify({ name: lname, button: $('irLearnBtn').value }) })
        .then(function (r) { return r.json().then(function (j) { return { ok: r.ok, j: j }; }); })
        .then(function (o) {
          if (!o.ok) { setMsg('irLearnMsg', (o.j && o.j.msg) || tr('irSaveErr', 'Save error'), false); throw o; }
          lastCaptureCount = 0;
          setMsg('irLearnMsg', tr('irSaved', 'Saved.'), true);
        });
    }
    chain.then(function () {
      return fetch('/api/ir/config', { method: 'POST', headers: { 'Content-Type': 'application/json' }, body: JSON.stringify(payload) })
        .then(function (r) { return r.json().then(function (j) { return { ok: r.ok, j: j }; }); });
    }).then(function (o) {
      if (!o.ok) throw o;
      setMsg('irSaveAllMsg', tr('irSaved', 'Saved.'), true);
      loadConfig(); loadStatus();
    }).catch(function (o) {
      setMsg('irSaveAllMsg', (o && o.j && o.j.msg) || tr('irSaveErr', 'Save error'), false);
    });
  }

  function bind() {
    $('irSaveAll').addEventListener('click', saveAllIr);
    if ($('irRemSave')) $('irRemSave').addEventListener('click', saveRemote);
    if ($('irRemBody')) $('irRemBody').addEventListener('click', function (ev) { var b = ev.target && ev.target.closest ? ev.target.closest('.ir-rem-del') : null; if (!b) return; var nm = b.getAttribute('data-name'); fetch('/api/ir/remotes', { method: 'POST', headers: { 'Content-Type': 'application/json' }, body: JSON.stringify({ action: 'delete', name: nm }) }).then(function (r) { return r.json(); }).then(function (o) { if (o && o.ok) { setMsg('irRemMsg', tr('irSaved', 'Saved.'), true); loadRemotes(); } }); });
    ['irWk','irCalAction'].forEach(function (p) { var el = $(p + 'Action'); if (el) el.innerHTML = actionFields(p); });
    $('irWkAdd').addEventListener('click', function () {
      var mask = 0; if ($('irWkSun').checked) mask |= 1; if ($('irWkMon').checked) mask |= 2; if ($('irWkTue').checked) mask |= 4; if ($('irWkWed').checked) mask |= 8; if ($('irWkThu').checked) mask |= 16; if ($('irWkFri').checked) mask |= 32; if ($('irWkSat').checked) mask |= 64;
      var st = parseTimeStr($('irWkStart').value), en = parseTimeStr($('irWkEnd').value);
      if (!mask || !st || !en) { setMsg('irSchedMsg', tr('irErr', 'Error'), false); return; }
      S.schedule.weekly.push({ enabled: true, daysMask: mask, start: st, end: en, action: readAction('irWk') });
      renderSchedule();
    });
    if ($('irCalType')) $('irCalType').addEventListener('change', updateCalFields);
    if ($('irCalAllDay')) $('irCalAllDay').addEventListener('change', updateCalFields);
    if ($('irCalGrid')) $('irCalGrid').addEventListener('click', function (ev) {
      var b = ev.target && ev.target.closest ? ev.target.closest('button[data-date]') : null; if (!b) return;
      calSelDate = b.getAttribute('data-date');
      if ($('irCalDate')) $('irCalDate').value = calSelDate;
      if ($('irCalEnd')) $('irCalEnd').value = calSelDate;
      if ($('irCalStartDT')) $('irCalStartDT').value = calSelDate + 'T08:00';
      if ($('irCalEndDT')) $('irCalEndDT').value = calSelDate + 'T18:00';
      renderCalendar();
    });
    if ($('irCalEvents')) $('irCalEvents').addEventListener('click', function (ev) {
      var b = ev.target && ev.target.closest ? ev.target.closest('.ir-cal-rem') : null; if (!b) return;
      var grp = b.getAttribute('data-grp'), idx = parseInt(b.getAttribute('data-idx'), 10);
      if (S.schedule[grp] && idx >= 0 && idx < S.schedule[grp].length) { S.schedule[grp].splice(idx, 1); renderCalendar(); }
    });
    if ($('irCalAdd')) $('irCalAdd').addEventListener('click', addCalendarEvent);
    $('tab-program').addEventListener('click', function (ev) {
      var b = ev.target && ev.target.closest ? ev.target.closest('.ir-del') : null; if (!b) return;
      var grp = b.getAttribute('data-grp'), idx = parseInt(b.getAttribute('data-idx'), 10);
      if (S.schedule[grp] && idx >= 0 && idx < S.schedule[grp].length) { S.schedule[grp].splice(idx, 1); renderSchedule(); }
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
    $('irLearnBody').addEventListener('click', function (ev) {
      var b = ev.target && ev.target.closest ? ev.target.closest('button') : null; if (!b) return;
      var nm = b.getAttribute('data-name'); if (!nm) return;
      if (b.classList.contains('ir-learn-send')) {
        fetch('/api/ir/learn/send', { method: 'POST', headers: { 'Content-Type': 'application/json' }, body: JSON.stringify({ name: nm }) })
          .then(function (r) { return r.json().then(function (j) { return { ok: r.ok, j: j }; }); })
          .then(function (o) { setMsg('irLearnMsg', o.ok ? tr('irSent', 'Command sent.') : (o.j && o.j.msg) || tr('irSendErr', 'Send failed'), o.ok); })
          .catch(function () { setMsg('irLearnMsg', tr('irSendErr', 'Send failed'), false); });
      } else if (b.classList.contains('ir-learn-del')) {
        fetch('/api/ir/learn/delete', { method: 'POST', headers: { 'Content-Type': 'application/json' }, body: JSON.stringify({ name: nm }) })
          .then(function (r) { return r.json().then(function (j) { return { ok: r.ok, j: j }; }); })
          .then(function (o) { setMsg('irLearnMsg', o.ok ? tr('irSaved', 'Saved.') : (o.j && o.j.msg) || tr('irSaveErr', 'Save error'), o.ok); if (o.ok) loadConfig(); })
          .catch(function () { setMsg('irLearnMsg', tr('irSaveErr', 'Save error'), false); });
      }
    });
    $('irRefreshBtn').addEventListener('click', function () { loadStatus(); loadConfig(); });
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
      fetch('/api/ir/learn/start', { method: 'POST' }).then(function (r) { return r.json(); }).then(function () { lastCaptureCount = 0; setMsg('irLearnMsg', tr('irLearnStarted', 'Capture started.'), true); }).catch(function(){ setMsg('irLearnMsg', tr('irErr', 'Error'), false); });
    });
    $('irLearnStop').addEventListener('click', function () {
      fetch('/api/ir/learn/stop', { method: 'POST' }).then(function (r) { return r.json(); }).then(function (d) { lastCaptureCount = d.count || 0; setMsg('irLearnMsg', tr('irLearnStopped', 'Capture stopped. timings=') + lastCaptureCount, true); }).catch(function(){ setMsg('irLearnMsg', tr('irErr', 'Error'), false); });
    });
  }

  bind();
  loadStatus();
  loadConfig();
})();
</script>
)HTML";
