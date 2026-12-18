// page_tdk_lambda_asset.cpp — /tdk-lambda console (HTML + inline JS, PROGMEM).
//
// Layout follows the Node32-HUB standard (page_ipg_laser_asset.cpp for the
// shell, /access for the tab organisation): the asset opens its own
// .page/.wrap, sections are .section-box and the page is split into tabs so it
// does not grow into one long vertical strip.
//
// English UI (repo rule: HTML fallback text in English).
// Read-only by default; the trend chart draws in the browser from a compact
// JSON endpoint (no JS library, no PSRAM allocation on the device).
// UI rules: no arrow functions, d.success (not d.ok), Home button first child.
#include "page_tdk_lambda_asset.h"

const char PAGE_TDK_LAMBDA[] PROGMEM = R"rawliteral(
<div class='page tdk-lambda'>
<div class='wrap'>
<style>
  .section-box{margin:14px 0;padding:16px;background:#0f172a;border-radius:8px;border:2px solid #3b82f6}
  .section-title{margin:0 0 12px 0;font-size:18px;color:#60a5fa;font-weight:bold}
  /* tabs — same look as /access */
  .tdk-tab-bar{display:flex;flex-wrap:wrap;gap:6px;margin:14px 0 0 0}
  /* core.css sets button{width:100%;max-width:420px;margin:6px auto}: undo it so
     the five tabs share one row and the action buttons stay compact. */
  .tdk-tab-btn{flex:1 1 0;min-width:0;width:auto;max-width:none;margin:0;border:2px solid #1e40af;border-radius:8px;background:#0f172a;color:#93c5fd;padding:8px 10px;font-size:13px;cursor:pointer;transition:all .2s ease;text-align:center;white-space:nowrap}
  .tdk-tab-btn.active{background:#1d4ed8;color:#fff;border-color:#3b82f6;box-shadow:0 0 0 1px rgba(96,165,250,.35) inset}
  /* core.css styles every button element as a full-width pill and forces
     padding, min-height, radius and font-size with !important (`.btn,button`
     and `[class*="btn"]`). This console is dense: its compact controls must
     win, so the page re-declares those properties with the same weight.
     The Home button is an anchor with class 'btn', so it keeps the core look. */
  .tdk-lambda button{width:auto;max-width:none;margin:0;padding:3px 10px!important;min-height:26px!important;border-radius:8px!important;display:inline-block;font-size:12px!important;line-height:1.15}
  .tdk-lambda .tdk-tab-btn{padding:6px 10px!important;min-height:28px!important;border-radius:8px!important;font-size:13px!important}
  /* the −/+ steppers are 26x28 squares next to a 58-64 px value box */
  .tdk-lambda .tdk-step button{width:26px;height:28px;padding:0!important;min-height:28px!important;border-radius:4px!important;font-size:16px!important}
  .tdk-lambda .tdk-tbl .btn,.tdk-lambda .tdk-tbl button{padding:3px 8px!important;min-height:22px!important;border-radius:6px!important;font-size:12px!important}
  /* ↑ ↓ ⧉ ✕ per row: 24 px squares, four of them in one cell */
  .tdk-lambda .tdk-rowbtns button{width:24px;height:24px;padding:0!important;min-height:24px!important;border-radius:4px!important;font-size:12px!important;margin-left:2px}
  .tdk-panel{display:none}
  .tdk-panel.active{display:block}
  @media(max-width:480px){.tdk-tab-btn{min-width:72px;padding:5px 6px!important;font-size:12px!important;min-height:26px!important}}
  .tdk-grid{display:grid;grid-template-columns:repeat(auto-fit,minmax(150px,1fr));gap:8px}
  @media (min-width:700px){.tdk-val.wide{grid-column:span 2}}
  /* the catalogue rows: core would stretch every button to 100% of the cell */
  .tdk-tbl .btn,.tdk-tbl button{width:auto;max-width:none;margin:0;padding:4px 14px;min-height:30px;display:inline-block;font-size:12px}
  .tdk-val{background:#1e293b;border-radius:8px;padding:8px;cursor:help}
  .tdk-val .k{font-size:11px;color:#94a3b8}
  .tdk-val .v{font-size:22px;font-weight:700;color:#f8fafc}
  .tdk-val .u{font-size:12px;color:#94a3b8;margin-left:3px}
  .tdk-pre{background:#020617;border:1px solid #1e293b;border-radius:8px;padding:8px;height:220px;overflow:auto;font:12px/1.45 ui-monospace,Consolas,monospace;white-space:pre-wrap}
  /* Table: fixed layout + no horizontal scroll. The whole row is the action,
     so there is no per-row button and nothing to scroll sideways. */
  .tdk-tbl{width:100%;border-collapse:collapse;font-size:12px;table-layout:fixed}
  /* Column widths belong to the table they were drawn for. The catalogue /
     log tables have 3 and 6 columns; the program editor has 9, so the 6-column
     percentages (which add up to 100 %) gave its last three columns ZERO width
     and pushed Threshold / For / the row buttons out of the box. */
  .tdk-tbl:not(.tdk-prog-tbl) th:nth-child(1){width:13%}
  .tdk-tbl:not(.tdk-prog-tbl) th:nth-child(2){width:10%}
  .tdk-tbl:not(.tdk-prog-tbl) th:nth-child(3){width:17%}
  .tdk-tbl:not(.tdk-prog-tbl) th:nth-child(4){width:28%}
  .tdk-tbl:not(.tdk-prog-tbl) th:nth-child(5){width:16%}
  .tdk-tbl:not(.tdk-prog-tbl) th:nth-child(6){width:16%}
  /* program editor: 9 columns — #, V, A, Ramp, Hold, Until, Threshold, For, row buttons.
     Auto layout: every column sizes to its controls (a stepper is ~110 px), and the
     wrapper scrolls sideways on a narrow window instead of squeezing them on top
     of each other (the fixed 6-column percentages gave the last three columns 0 px). */
  .tdk-prog-tbl{table-layout:auto;width:max-content;min-width:100%}
  .tdk-prog-tbl th{white-space:nowrap}
  .tdk-prog-tbl .tdk-mini{width:52px}
  /* the four row buttons (up/down/duplicate/remove) sit 2x2 so the last column
     stays narrow and the whole editor fits the section box */
  .tdk-prog-tbl .tdk-rowbtns{display:grid;grid-template-columns:24px 24px;gap:2px;white-space:normal}
  .tdk-prog-tbl .tdk-rowbtns button{margin:0}
  .tdk-prog-wrap{overflow-x:auto}
  .tdk-tbl th,.tdk-tbl td{border-bottom:1px solid #1e293b;padding:5px 6px;text-align:left;vertical-align:top;word-break:break-word;overflow-wrap:anywhere}
  .tdk-tbl th{color:#93c5fd;position:sticky;top:0;background:#0f172a;z-index:1}
  .tdk-tbl tbody tr{cursor:pointer}
  .tdk-tbl tbody tr:hover{background:#1e293b}
  .tdk-scroll{max-height:340px;overflow-y:auto;overflow-x:hidden}
  @media(max-width:720px){
    .tdk-tbl:not(.tdk-prog-tbl) th:nth-child(2),.tdk-tbl:not(.tdk-prog-tbl) td:nth-child(2),
    .tdk-tbl:not(.tdk-prog-tbl) th:nth-child(6),.tdk-tbl:not(.tdk-prog-tbl) td:nth-child(6){display:none}
    .tdk-tbl:not(.tdk-prog-tbl) th:nth-child(1){width:22%}
    .tdk-tbl:not(.tdk-prog-tbl) th:nth-child(3){width:24%}
    .tdk-tbl:not(.tdk-prog-tbl) th:nth-child(4){width:34%}
    .tdk-tbl:not(.tdk-prog-tbl) th:nth-child(5){width:20%}
  }
  .tdk-note{font-size:12px;color:#94a3b8}
  .tdk-write{margin-top:8px;padding:8px 10px;border:1px solid #78350f;border-radius:8px;background:#3b1d05}
  .tdk-chip{display:inline-block;margin:3px 6px 3px 0;padding:3px 9px;border:1px solid #b45309;border-radius:999px;background:#1f2937;color:#fbbf24;font:12px ui-monospace,Consolas,monospace;cursor:pointer}
  .tdk-chip i{color:#94a3b8;font-style:normal;font-size:11px;margin-left:4px}
  .tdk-chip:hover{background:#374151}
  .tdk-line{font:12px/1.45 ui-monospace,Consolas,monospace;background:#020617;border:1px solid #1e293b;border-radius:6px;padding:6px 8px;margin-top:6px;white-space:pre-wrap;word-break:break-all;color:#93c5fd;cursor:help}
  .tdk-line-rx{color:#fbbf24}
  /* sub-heading inside a section (not a .section-title: that one is per box) */
  .tdk-subtitle{margin:16px 0 6px 0;font-size:14px!important;color:#60a5fa;font-weight:bold}
  .tdk-badge{display:inline-block;padding:2px 7px;border-radius:999px;font-size:11px;font-weight:700}
  .tdk-badge.ok{background:#052e16;color:#4ade80;border:1px solid #14532d}
  .tdk-badge.warn{background:#3b1d05;color:#fbbf24;border:1px solid #78350f}
  .tdk-badge.err{background:#450a0a;color:#f87171;border:1px solid #7f1d1d}
  .tdk-badge.off{background:#1f2937;color:#9ca3af;border:1px solid #374151}
  .tdk-row{display:flex;gap:8px;flex-wrap:wrap;align-items:flex-end;margin-bottom:8px}
  .tdk-row.tdk-checks{align-items:center}
  .tdk-checks > label{display:inline-flex;align-items:center;gap:6px;margin:0;white-space:nowrap}
  .tdk-checks > label input[type=checkbox]{margin:0;flex:0 0 auto}
  .tdk-row > .btn,.tdk-row > button{width:auto;max-width:none;margin:0;flex:0 0 auto;padding:5px 12px;min-height:28px;display:inline-block}
  .tdk-field{display:flex;flex-direction:column;gap:2px;font-size:12px;color:#94a3b8}
  .tdk-field input,.tdk-field select{min-height:30px}
  canvas#tdkChart{width:100%;height:270px;background:#020617;border:1px solid #1e293b;border-radius:8px;display:block;cursor:help}
  /* Program tab: every numeric value is a stepper (buttons + readonly field), so
     a value can never be typed wrong. */
  .tdk-step{display:inline-flex;align-items:center;gap:2px;vertical-align:middle}
  .tdk-step button{width:26px;height:28px;padding:0;border:1px solid #3b82f6;border-radius:4px;background:#1e3a8a;color:#e0e7ff;font-size:16px;line-height:1;cursor:pointer}
  .tdk-step button:hover{background:#1d4ed8}
  .tdk-step input{width:64px;height:28px;padding:0 4px;text-align:right;border:1px solid #334155;border-radius:4px;background:#0a1929;color:#e2e8f0;font-size:12px}
  .tdk-prog-tbl .tdk-step input{width:44px}
  .tdk-prog-tbl td select{width:92px}
  /* the values read 0.100 / 10.00: 12 px keeps them inside 56 px (core.css
     forces 14 px on every input at >=768 px) */
  .tdk-lambda .tdk-prog-tbl .tdk-step input{font-size:12px!important}
  .tdk-prog-tbl td{padding:4px 5px;vertical-align:middle}
  .tdk-prog-tbl th{font-size:11px;white-space:nowrap}
  .tdk-prog-tbl select{min-height:26px;font-size:11px;padding:1px 3px}
  .tdk-mini{width:58px;font-size:11px;padding:1px 2px;min-height:22px}
  .tdk-prog-wrap{overflow-x:auto;border:1px solid #1e293b;border-radius:6px;padding:4px}
  .tdk-rowbtns{white-space:nowrap}
  .tdk-rowbtns button{width:24px;height:24px;padding:0;margin-left:2px;font-size:12px;border-radius:4px;border:1px solid #334155;background:#0f172a;color:#cbd5e1;cursor:pointer}
  .tdk-rowbtns button:hover{background:#1e3a8a}
  .tdk-prog-status{display:flex;flex-wrap:wrap;gap:14px;align-items:center;margin-top:12px;font-size:13px;color:#cbd5e1}
  .tdk-prog-bar{height:10px;border-radius:5px;background:#0f172a;border:1px solid #1e293b;margin-top:8px;overflow:hidden}
  .tdk-prog-bar>div{height:100%;width:0;background:linear-gradient(90deg,#1d4ed8,#38bdf8);transition:width .4s}
  .tdk-prog-timeline{display:flex;gap:3px;margin-top:10px;min-height:34px}
  .tdk-prog-timeline .blk{position:relative;min-width:24px;padding:4px 6px;border-radius:4px;border:1px solid #334155;background:#0f172a;color:#94a3b8;font-size:10px;text-align:center;overflow:hidden;text-overflow:ellipsis;white-space:nowrap}
  .tdk-prog-timeline .blk.cur{border-color:#38bdf8;background:#1e3a8a;color:#e0e7ff}
  .tdk-prog-timeline .blk.ramp{background:linear-gradient(180deg,#16304d 0%,#12233a 55%,#0f172a 100%);border-top:1px solid rgba(148,163,184,.22)}
  .tdk-sub{margin:16px 0 6px;font-size:14px!important;color:#93c5fd}
  .tdk-prog-limits{display:flex;flex-wrap:wrap;gap:14px;align-items:center}
  .tdk-prog-limits label{display:flex;align-items:center;gap:6px;font-size:12px;color:#cbd5e1}
</style>

<div class='actions nav-inicio'><a href='/' class='btn' data-i18n='btnHome' title='Back to the home page' data-i18n-title='tdkTipHome'>&#127968; Home</a></div>
<h1>&#9889; TDK-Lambda / Genesys</h1>
<p class='tdk-note'>SCPI console and CSV logger for TDK-Lambda Genesys (GEN/GENH) supplies.
Every command and reply also appears in the <a href='/serial-monitor' title='Open the Serial Monitor: every TX and RX line appears there' data-i18n-title='tdkTipMonitorLink'>Serial Monitor</a> like any other RS232 line.</p>
<p class='tdk-note' data-i18n='tdkHoverHint'>Hover any control for a short explanation.</p>

<div class='tdk-tab-bar' id='tdkTabBar'></div>

<div class='tdk-panel' data-tab='live' data-tab-default='1'>
  <div class='section-box'>
    <h2 class='section-title'>1) Status</h2>
    <p class='tdk-note' data-i18n='tdkDescStatus'>State of the module itself: enabled, listen or master, link health, polling and CSV. The unit identity appears after Identify.</p>
    <div id='tdkStatus'>loading&hellip;</div>
    <div class='tdk-row' style='margin-top:10px'>
      <span class='tdk-note' title='Identification strings answered by the supply' data-i18n-title='tdkTipIdn'>Unit: <b id='tdkIdn'>--</b> &middot; FW <b id='tdkRev'>--</b> &middot; SN <b id='tdkSn'>--</b></span>
    </div>
    <div class='tdk-row'>
      <button class='btn' onclick='tdkIdentify()' title='Sends IDN?, REV? and SN? to read the unit identity' data-i18n-title='tdkTipIdentify'>&#128269; Identify (IDN? REV? SN?)</button>
      <button class='btn' id='tdkTestBtn' onclick='tdkSelfTest()' title='Sends IDN?, REV?, SN?, DVC? and MODE? one at a time and reports what answered: line ok, partial or no reply' data-i18n-title='tdkTipTestLine'>&#128225; Test the line</button>
      <span class='tdk-note' id='tdkTestMsg'></span>
    </div>
    <div class='tdk-row'>
      <label class='tdk-note' title='Turn the module off without recompiling: no poll, no CSV and no commands. The choice is saved and survives a reboot.' data-i18n-title='tdkTipEnabled'><input type='checkbox' id='tdkEnabled' checked onchange='tdkSaveEnabled()'> <b>Module enabled</b> &mdash; poll, CSV and SCPI</label>
    </div>
  </div>

  <div class='section-box'>
    <h2 class='section-title'>2) Live values</h2>
    <p class='tdk-note' data-i18n='tdkDescLive'>Last values reported by the supply. Hover a tile to see which query produces it.</p>
    <div class='tdk-grid'>
      <div class='tdk-val' title='Measured output voltage, as the supply reports it (DVC? field 0 or MV?)' data-i18n-title='tdkTipVMeas'><div class='k'>Measured voltage</div><div><span class='v' id='vMeas'>--</span><span class='u'>V</span></div></div>
      <div class='tdk-val' title='Voltage setpoint (PV?)' data-i18n-title='tdkTipVSet'><div class='k'>Set voltage</div><div><span class='v' id='vSet'>--</span><span class='u'>V</span></div></div>
      <div class='tdk-val' title='Measured output current (DVC? field 1 or MC?)' data-i18n-title='tdkTipIMeas'><div class='k'>Measured current</div><div><span class='v' id='iMeas'>--</span><span class='u'>A</span></div></div>
      <div class='tdk-val' title='Current setpoint (PC?)' data-i18n-title='tdkTipISet'><div class='k'>Set current</div><div><span class='v' id='iSet'>--</span><span class='u'>A</span></div></div>
      <div class='tdk-val' title='Regulation mode reported by the supply: CV for voltage, CC for current' data-i18n-title='tdkTipMode'><div class='k'>Mode</div><div class='v' id='tdkMode'>--</div></div>
      <div class='tdk-val' title='Output state on or off, from STT? or STAT?' data-i18n-title='tdkTipOut'><div class='k'>Output</div><div class='v' id='tdkOut'>--</div></div>
      <div class='tdk-val' title='Over-voltage protection and under-voltage limit (OVP? and UVL?)' data-i18n-title='tdkTipOvp'><div class='k'>OVP / UVL</div><div class='v' id='tdkOvp' style='font-size:16px'>-- / --</div></div>
      <div class='tdk-val wide' title='Last line received from the supply, exactly as it arrived' data-i18n-title='tdkTipLast'><div class='k'>Last line</div><div class='v' id='tdkLast' style='font-size:12px;word-break:break-all'>--</div></div>
    </div>
  </div>

  <div class='section-box'>
    <h2 class='section-title'>3) Trend</h2>
    <div class='tdk-row'>
      <label class='tdk-note' title='How many samples the chart draws' data-i18n-title='tdkTipWindow'>Window
        <select id='tdkWin' onchange='tdkLoadTrend()' title='How many samples the chart draws (the buffer holds 240)' data-i18n-title='tdkTipWindow'>
          <option value='60'>60 samples</option>
          <option value='120' selected>120 samples</option>
          <option value='240'>240 samples</option>
        </select>
      </label>
      <span class='tdk-note'><b style='color:#60a5fa'>&#9472; V</b> &nbsp; <b style='color:#fbbf24'>&#9472; A</b> &nbsp; <b style='color:#4ade80'>&#9472; W</b> &nbsp; <span id='tdkTrendInfo'>--</span></span>
    </div>
    <canvas id='tdkChart' width='900' height='270' title='Voltage, current and power, each on its own scale, from the polling buffer' data-i18n-title='tdkTipChart'></canvas>
    <div class='tdk-row' style='margin-top:10px'>
      <label class='tdk-note' title='Log an alert when a reading leaves these limits; 0 turns a limit off' data-i18n-title='tdkTipLimits'><input type='checkbox' id='tdkLimOn' onchange='tdkSaveExtras()'> Alert limits</label>
      <span id='tdkAlert'></span>
    </div>
    <div class='tdk-row'>
      <label class='tdk-field' title='Minimum acceptable voltage in V; 0 disables' data-i18n-title='tdkTipLimVMin'>V min <input id='tdkLimVMin' value='0' style='width:90px' onchange='tdkSaveExtras()'></label>
      <label class='tdk-field' title='Maximum acceptable voltage in V; 0 disables' data-i18n-title='tdkTipLimVMax'>V max <input id='tdkLimVMax' value='0' style='width:90px' onchange='tdkSaveExtras()'></label>
      <label class='tdk-field' title='Maximum acceptable current in A; 0 disables' data-i18n-title='tdkTipLimIMax'>I max <input id='tdkLimIMax' value='0' style='width:90px' onchange='tdkSaveExtras()'></label>
    </div>
    <p class='tdk-note'>0 disables a threshold. An alert is logged to the Serial Monitor and shows here.</p>
  </div>
</div>

<div class='tdk-panel' data-tab='program'>
  <div class='section-box'>
    <h2 class='section-title'>4) Program</h2>
    <p class='tdk-note' data-i18n='tdkProgDesc'>Voltage/current against time: steps with linear ramps, a minimum hold and an optional end condition (I below, V above/below, I above). Every value is set with the arrow buttons — nothing is typed, so a decimal point cannot move. The program runs on the hub, not in the browser.</p>

    <div class='tdk-row' style='flex-wrap:wrap;gap:12px;align-items:flex-end'>
      <label class='tdk-field'><span data-i18n='tdkProgTemplate'>Template</span>
        <select id='pgTpl' onchange='tdkProgTemplate()' title='Load a template into the editor'>
          <option value='' data-i18n='tdkProgTplNone'>— choose —</option>
          <option value='ramp' data-i18n='tdkProgTplRamp'>Ramp test</option>
          <option value='cccv' data-i18n='tdkProgTplCcCv'>CC-CV charge</option>
          <option value='burn' data-i18n='tdkProgTplBurn'>Burn-in</option>
          <option value='cycle' data-i18n='tdkProgTplCycle'>Charge / discharge cycle</option>
        </select>
      </label>
      <label class='tdk-field'><span data-i18n='tdkProgName'>Name</span>
        <input id='pgName' maxlength='23' value='Program' title='Program name (the only typed field)' data-i18n-title='tdkTipProgName'>
      </label>
      <label class='tdk-field'><span data-i18n='tdkProgTick'>Read every</span>
        <select id='pgTick' onchange='tdkProgSync()' title='How often the hub reads the supply during a run'>
          <option value='1'>1 s</option>
          <option value='2' selected>2 s</option>
          <option value='5'>5 s</option>
          <option value='10'>10 s</option>
        </select>
      </label>
      <label class='tdk-field'><span data-i18n='tdkProgRepeat'>Repeat</span>
        <span class='tdk-step'><button type='button' class='btn' data-i18n-title='tdkTipNudgeDown' onclick="tdkNudge('pgRepeat',-1)" title='fewer repeats'>&minus;</button><input id='pgRepeat' readonly title='value - use the - and + buttons' data-i18n-title='tdkTipProgValue' value='1' data-min='1' data-max='20' data-dec='0' data-step='1'><button type='button' class='btn' data-i18n-title='tdkTipNudgeUp' onclick="tdkNudge('pgRepeat',1)" title='more repeats'>+</button></span>
      </label>
      <label class='tdk-field'><input type='checkbox' id='pgOutOff' checked title='Turn the output off when the program ends or aborts'> <span data-i18n='tdkProgOutOff'>Output off at the end</span></label>
    </div>

    <div class='tdk-prog-wrap' style='margin-top:12px'>
      <div class='tdk-row' style='align-items:center;gap:14px;margin:0 0 8px 0'>
        <span class='tdk-note' data-i18n='tdkProgStep'>Arrow step</span>
        <label class='tdk-note' title='Arrow step for the V column' data-i18n-title='tdkTipStepV'>V
          <select id='pgStepV' class='tdk-mini' onchange='tdkProgSync()' title='Arrow step for the V column' data-i18n-title='tdkTipStepV'><option value='0.1'>0.1</option><option value='1' selected>1</option><option value='10'>10</option></select></label>
        <label class='tdk-note' title='Arrow step for the I column' data-i18n-title='tdkTipStepI'>A
          <select id='pgStepI' class='tdk-mini' onchange='tdkProgSync()' title='Arrow step for the I column' data-i18n-title='tdkTipStepI'><option value='0.01'>0.01</option><option value='0.1' selected>0.1</option><option value='1'>1</option></select></label>
        <label class='tdk-note' title='Arrow step for the time columns' data-i18n-title='tdkTipStepT'>Time (s)
          <select id='pgStepT' class='tdk-mini' onchange='tdkProgSync()' title='Arrow step for the time columns' data-i18n-title='tdkTipStepT'><option value='1'>1</option><option value='5' selected>5</option><option value='30'>30</option><option value='60'>60</option></select></label>
      </div>
      <table class='tdk-tbl tdk-prog-tbl'>
        <thead><tr>
          <th>#</th>
          <th><span data-i18n='tdkProgV'>V</span></th>
          <th><span data-i18n='tdkProgI'>A</span></th>
          <th><span data-i18n='tdkProgRamp'>Ramp</span></th>
          <th data-i18n='tdkProgHold'>Hold s</th>
          <th data-i18n='tdkProgUntil'>Until</th>
          <th data-i18n='tdkProgWhen'>Threshold</th>
          <th data-i18n='tdkProgStable'>For s</th>
          <th></th>
        </tr></thead>
        <tbody id='pgBody'></tbody>
      </table>
    </div>
    <div class='tdk-row' style='margin-top:8px;align-items:center'>
      <button class='btn' onclick='tdkProgAdd()' title='Append a step' data-i18n-title='tdkTipProgAdd'>&#10133; <span data-i18n='tdkProgAdd'>Add step</span></button>
      <span class='tdk-note' id='pgDur'>--</span>
    </div>

    <h3 class='tdk-sub' data-i18n='tdkProgLimits'>Hard limits — the run aborts above them</h3>
    <div class='tdk-prog-limits'>
      <label>V max <span class='tdk-step'><button type='button' class='btn' data-i18n-title='tdkTipNudgeDown' onclick="tdkNudge('pgLimV',-1)" title='decrease'>&minus;</button><input id='pgLimV' readonly title='V max - use the - and + buttons' data-i18n-title='tdkTipProgValue' value='0' data-min='0' data-max='600' data-dec='0' data-step='10'><button type='button' class='btn' data-i18n-title='tdkTipNudgeUp' onclick="tdkNudge('pgLimV',1)" title='increase'>+</button></span> V</label>
      <label>I max <span class='tdk-step'><button type='button' class='btn' data-i18n-title='tdkTipNudgeDown' onclick="tdkNudge('pgLimI',-1)" title='decrease'>&minus;</button><input id='pgLimI' readonly title='I max - use the - and + buttons' data-i18n-title='tdkTipProgValue' value='0' data-min='0' data-max='1.3' data-dec='2' data-step='0.1'><button type='button' class='btn' data-i18n-title='tdkTipNudgeUp' onclick="tdkNudge('pgLimI',1)" title='increase'>+</button></span> A</label>
      <label>P max <span class='tdk-step'><button type='button' class='btn' data-i18n-title='tdkTipNudgeDown' onclick="tdkNudge('pgLimP',-1)" title='decrease'>&minus;</button><input id='pgLimP' readonly title='P max - use the - and + buttons' data-i18n-title='tdkTipProgValue' value='0' data-min='0' data-max='780' data-dec='0' data-step='10'><button type='button' class='btn' data-i18n-title='tdkTipNudgeUp' onclick="tdkNudge('pgLimP',1)" title='increase'>+</button></span> W</label>
      <label>Energy <span class='tdk-step'><button type='button' class='btn' data-i18n-title='tdkTipNudgeDown' onclick="tdkNudge('pgLimW',-1)" title='decrease'>&minus;</button><input id='pgLimW' readonly title='energy - use the - and + buttons' data-i18n-title='tdkTipProgValue' value='0' data-min='0' data-max='10000' data-dec='0' data-step='10'><button type='button' class='btn' data-i18n-title='tdkTipNudgeUp' onclick="tdkNudge('pgLimW',1)" title='increase'>+</button></span> Wh</label>
      <span class='tdk-note' data-i18n='tdkProgLimNote'>0 = no cap (energy); V/I/P are always checked against the unit rating.</span>
    </div>

    <div class='tdk-row' style='margin-top:12px;flex-wrap:wrap;gap:8px;align-items:center'>
      <button class='btn' id='pgSave' onclick='tdkProgSave()' title='Validate and store the program on the hub' data-i18n-title='tdkTipProgSave'>&#128190; <span data-i18n='tdkProgSave'>Save program</span></button>
      <button class='btn' id='pgRun' onclick='tdkProgRun()' title='Save, confirm and start the program' data-i18n-title='tdkTipProgRun'>&#9654; <span data-i18n='tdkProgRun'>Arm &amp; run</span></button>
      <button class='btn' id='pgStop' onclick='tdkProgStop()' title='Stop now: aborts and turns the output off' data-i18n-title='tdkTipProgStop' disabled>&#9632; <span data-i18n='tdkProgStop'>STOP</span></button>
      <span class='tdk-note' id='pgMsg'></span>
    </div>

    <div class='tdk-prog-status'>
      <span id='pgState' class='tdk-badge'>idle</span>
      <span id='pgStepInfo' class='tdk-note'>step --/--</span>
      <span id='pgTime' class='tdk-note'>--</span>
      <span id='pgTargets' class='tdk-note'>target -- / --</span>
      <span id='pgEnergy' class='tdk-note'>-- Wh</span>
    </div>
    <div class='tdk-prog-bar'><div id='pgBar'></div></div>
    <div class='tdk-prog-timeline' id='pgTimeline'></div>
    <p class='tdk-note' data-i18n='tdkProgNote'>The dashed lines on the Live chart are the programmed targets; the solid lines are what the supply actually measured. A run never resumes after a reboot, and STOP (or any limit/link failure) sends OUT 0.</p>
  </div>
</div>

<div class='tdk-panel' data-tab='console'>
  <div class='section-box'>
    <h2 class='section-title'>5) Console</h2>
    <div class='tdk-row tdk-checks'>
      <label class='tdk-note' title='Never transmit: only copies what the PLC sends, which is safe on a shared line' data-i18n-title='tdkTipListen'><input type='checkbox' id='tdkListen' onchange='tdkSaveSafety()'> <b>Listen mode</b> &mdash; never transmit</label>
      <label class='tdk-note' id='tdkAllowWrap' style='display:none' title='Allow setpoint commands such as PV, PC, OUT and OVP; off means queries only' data-i18n-title='tdkTipAllowW'><input type='checkbox' id='tdkAllowW' onchange='tdkAskAllowWrite(this)'> Allow writes (PV / PC / OUT / OVP&hellip;)</label>
      <button class='btn' onclick='tdkApplyRs232Defaults()' title='Write 9600 8N1, no flow control and a 1.5 s timeout to the RS232 settings, then restart the port. Saved.' data-i18n-title='tdkTipRs232Defaults'>&#128268; Apply RS232 defaults (9600 8N1)</button>
    </div>
    <div class='tdk-note' id='tdkGuardMsg'></div>
    <div id='tdkWriteExamples' class='tdk-write' style='display:none'>
      <div class='tdk-note' style='margin-bottom:4px' data-i18n='tdkWriteExamplesTitle'>Writable examples - click loads it into the console (Send is separate):</div>
      <span class='tdk-chip' onclick="tdkUse('PV 600')">PV 600 <i>V set</i></span>
      <span class='tdk-chip' onclick="tdkUse('PC 1.30')">PC 1.30 <i>A limit</i></span>
      <span class='tdk-chip' onclick="tdkUse('OUT 1')">OUT 1 <i>on</i></span>
      <span class='tdk-chip' onclick="tdkUse('OUT 0')">OUT 0 <i>off</i></span>
      <span class='tdk-chip' onclick="tdkUse('OVP 660')">OVP 660 <i>V trip</i></span>
      <span class='tdk-chip' onclick="tdkUse('UVL 300')">UVL 300 <i>V floor</i></span>
      <span class='tdk-chip' onclick="tdkUse('SAV')">SAV <i>store</i></span>
      <table class='tdk-tbl' style='margin-top:8px'>
        <thead><tr><th title='How the command is written: mnemonic, space, value' data-i18n-title='tdkTipWriteSyntax'>Written as</th><th data-i18n='tdkWriteThWhat'>What it changes</th><th data-i18n='tdkWriteThNote'>Limit / reply</th></tr></thead>
        <tbody>
          <tr onclick="tdkUse('PV 600')"><td><code>PV &lt;volts&gt;</code></td><td>set voltage</td><td>&ge;0 &middot; OK &middot; goes Remote</td></tr>
          <tr onclick="tdkUse('PC 1.30')"><td><code>PC &lt;amps&gt;</code></td><td>current limit</td><td>OK</td></tr>
          <tr onclick="tdkUse('OUT 1')"><td><code>OUT 1</code> / <code>OUT 0</code></td><td>output on / off</td><td>E07 if a latch is active</td></tr>
          <tr onclick="tdkUse('OVP 660')"><td><code>OVP &lt;volts&gt;</code></td><td>over-voltage trip</td><td>&ge;105% of PV, else E04</td></tr>
          <tr onclick="tdkUse('UVL 300')"><td><code>UVL &lt;volts&gt;</code></td><td>under-voltage floor</td><td>must be &le; PV, else E06</td></tr>
          <tr onclick="tdkUse('RMT 2')"><td><code>RMT 0</code> / <code>1</code> / <code>2</code></td><td>local / remote / lockout</td><td>RMT? reads it back</td></tr>
          <tr onclick="tdkUse('SAV')"><td><code>SAV</code> / <code>RCL</code></td><td>store / recall settings</td><td>OK</td></tr>
          <tr onclick="tdkUse('CLS')"><td><code>CLS</code> / <code>RST</code></td><td>clear events / safe reset</td><td>RST: V=0, I=0, OUT off</td></tr>
        </tbody>
      </table>
      <div class='tdk-note' style='margin-top:6px' data-i18n='tdkWriteSyntaxNote'>Format: the mnemonic, a space, the value - no "?" (a "?" makes it a query). Wrong values are refused by the supply with C0x/E0x codes, shown in the log.</div>
    </div>
    <input id='tdkCmd' placeholder='e.g. DVC?   MV?   MC?   MODE?   STT?   STAT?' data-i18n-placeholder='tdkTipPhCmd' title='SCPI command to send, for example DVC? or STAT?' data-i18n-title='tdkTipCmd' style='width:100%;margin-top:8px'>
    <div class='tdk-row' style='margin-top:8px'>
      <button class='btn' id='tdkSendBtn' onclick='tdkSend()' title='Send the command and append the reply to the log' data-i18n-title='tdkTipSend'>&#10148; Send</button>
      <button class='btn' onclick="tdkQuick('DVC?')" title='Read voltage and current in a single reply' data-i18n-title='tdkTipQuickDvc'>DVC?</button>
      <button class='btn' onclick="tdkQuick('STT?')" title='Read the status registers' data-i18n-title='tdkTipQuickStt'>STT?</button>
      <button class='btn' onclick="tdkQuick('STAT?')" title='Read the fault and status summary' data-i18n-title='tdkTipQuickStat'>STAT?</button>
      <button class='btn' onclick="tdkQuick('FLT?')" title='Read the fault text' data-i18n-title='tdkTipQuickFlt'>FLT?</button>
      <button class='btn' onclick='tdkClear()' title='Clear the console log only; the module keeps running' data-i18n-title='tdkTipClear'>&#128465; Clear log</button>
    </div>
    <div class='tdk-pre' id='tdkLog' style='margin-top:8px' title='Command and reply log, the same lines the Serial Monitor shows' data-i18n-title='tdkTipLog'>no lines yet.</div>
  </div>
</div>

<div class='tdk-panel' data-tab='csv'>
  <div class='section-box'>
    <h2 class='section-title'>6) CSV log</h2>
    <div class='tdk-grid'>
      <div class='tdk-val' title='Storage backend: SD card when mounted, otherwise LittleFS at the same path' data-i18n-title='tdkTipCsvBackend'><div class='k'>Backend</div><div class='v' id='csvBackend' style='font-size:16px'>--</div></div>
      <div class='tdk-val wide' title='File path of the day' data-i18n-title='tdkTipCsvPath'><div class='k'>File</div><div class='v' id='csvPath' style='font-size:12px;word-break:break-all'>--</div></div>
      <div class='tdk-val' title='Rows written to that file today' data-i18n-title='tdkTipCsvRows'><div class='k'>Rows today</div><div class='v' id='csvRows' style='font-size:20px'>--</div></div>
      <div class='tdk-val' title='sensor: key,value pairs; table: one column per value' data-i18n-title='tdkTipCsvFormat'><div class='k'>Format</div><div class='v' id='csvFormat' style='font-size:14px'>--</div></div>
    </div>
    <div class='tdk-note' id='tdkCsvAuto' style='margin-top:8px'>--</div>
    <div class='tdk-row tdk-checks' style='margin-top:10px'>
      <label class='tdk-note' title='Ask the supply for values at the interval below and keep them in the trend buffer' data-i18n-title='tdkTipPoll'><input type='checkbox' id='tdkPoll' onchange='tdkSaveCfg()'> Automatic polling</label>
      <label class='tdk-field' title='Seconds between polls, 60 minimum' data-i18n-title='tdkTipPollSec'>Interval (s) <input type='number' id='tdkPollSec' min='60' max='3600' value='60' style='width:90px' onchange='tdkSaveCfg()'></label>
      <label class='tdk-field' title='One CSV row every N polls. With N above 1 the row carries min/avg/max and the energy of the window' data-i18n-title='tdkTipCsvEvery'>Row every <input type='number' id='tdkCsvEvery' min='1' max='60' value='1' style='width:80px' onchange='tdkSaveCfg()'></label>
      <label class='tdk-note' title='Write the polls to the daily CSV file' data-i18n-title='tdkTipCsvOn'><input type='checkbox' id='tdkCsvOn' onchange='tdkSaveCfg()'> Write CSV</label>
      <label class='tdk-field' title='table: one column per value; sensor: key,value pairs like the sensor logs' data-i18n-title='tdkTipFmt'>Format
        <select id='tdkFmt' onchange='tdkSaveCfg()' title='table: one column per value; sensor: key,value pairs like the sensor logs' data-i18n-title='tdkTipFmt'>
          <option value='sensor'>sensor (key, value)</option>
          <option value='table'>table (columns)</option>
        </select>
      </label>
      <button class='btn' onclick='tdkCsvFlush()' title='Write the buffered lines to the file now, without waiting for the automatic flush' data-i18n-title='tdkTipFlush'>&#128190; Flush now</button>
    </div>
    <div class='tdk-row tdk-checks' style='margin-top:8px'>
      <label class='tdk-field' title='CSV day to download: only the last 5 days are offered here; older files are in the file explorer' data-i18n-title='tdkTipCsvDay'>Day<select id='tdkCsvDay' onchange='tdkCsvDl()' title='CSV day to download: only the last 5 days are offered here; older files are in the file explorer' data-i18n-title='tdkTipCsvDay'></select></label>
      <a class='btn' id='tdkDl' href='/api/tdk-lambda-csv' download='TDK.csv' style='text-decoration:none' title='Download the selected day (last 5 days). Older days: file explorer' data-i18n-title='tdkTipDownload'>&#11015; Download CSV</a>
    </div>
    <h3 class='tdk-subtitle' data-i18n='tdkSessionTitle'>Since boot</h3>
    <div class='tdk-grid'>
      <div class='tdk-val' title='Energy delivered since boot (V x I integrated over time)' data-i18n-title='tdkTipSessWh'><div class='k'>Energy</div><div class='v' id='sessWh' style='font-size:18px'>--</div></div>
      <div class='tdk-val' title='Cost of the energy delivered since boot' data-i18n-title='tdkTipSessCost'><div class='k' data-i18n='tdkCost'>Cost</div><div class='v' id='sessCost' style='font-size:18px'>--</div></div>
      <div class='tdk-val' title='Energy and cost accumulated today (persisted at day end)' data-i18n-title='tdkTipDayCost'><div class='k' data-i18n='tdkToday'>Today</div><div class='v' id='dayCost' style='font-size:18px'>--</div></div>
      <div class='tdk-val' title='Energy and cost accumulated since install (persisted daily)' data-i18n-title='tdkTipTotalCost'><div class='k' data-i18n='tdkTotal'>Total</div><div class='v' id='totalCost' style='font-size:18px'>--</div></div>
      <div class='tdk-val' title='Time the supply spent in current limit (CC)' data-i18n-title='tdkTipSessCc'><div class='k'>In CC</div><div class='v' id='sessCc' style='font-size:18px'>--</div></div>
      <div class='tdk-val' title='Time with the output current at its setpoint' data-i18n-title='tdkTipSessLim'><div class='k'>At limit</div><div class='v' id='sessLim' style='font-size:18px'>--</div></div>
      <div class='tdk-val' title='Time with the output switched off' data-i18n-title='tdkTipSessOff'><div class='k'>Output off</div><div class='v' id='sessOff' style='font-size:18px'>--</div></div>
      <div class='tdk-val' title='How many times the regulation changed between CV and CC (inrush, load steps)' data-i18n-title='tdkTipSessTrans'><div class='k'>CV/CC changes</div><div class='v' id='sessTrans' style='font-size:18px'>--</div></div>
    </div>

    <h3 class='tdk-subtitle' data-i18n='tdkEndTitle'>Endurance run</h3>
    <div class='tdk-grid'>
      <div class='tdk-val' title='Hours since the run started (wall clock, survives reboots)'><div class='k'>Elapsed</div><div class='v' id='endElapsed' style='font-size:18px'>--</div></div>
      <div class='tdk-val' title='Elapsed / target; 0 target = off'><div class='k'>Progress</div><div class='v' id='endPct' style='font-size:18px'>--</div></div>
      <div class='tdk-val' title='Energy since install (persisted daily; the run adds on top of it)'><div class='k'>Total energy</div><div class='v' id='endWh' style='font-size:18px'>--</div></div>
      <div class='tdk-val' title='Poll timeouts today: how many reads went unanswered (link health)'><div class='k'>Poll fails today</div><div class='v' id='endFails' style='font-size:18px'>--</div></div>
    </div>
    <div class='tdk-row' style='margin-top:8px;align-items:center'>
      <span class='tdk-note' title='Target duration of the run in hours (250, 500, 2000...); 0 disables the progress'>Target h</span><input id='tdkEndH' value='0' style='width:80px' title='Target duration of the run in hours (250, 500, 2000...); 0 disables the progress'>
      <span class='tdk-note' title='8 to 10 letters or digits (also - and _). Names the endurance CSV of this run' data-i18n-title='tdkTipEndName' data-i18n='tdkEndName'>Run name</span><input id='tdkEndName' maxlength='10' style='width:110px' placeholder='ENDU-001' pattern='[A-Za-z0-9_-]{8,10}' title='8 to 10 letters or digits (also - and _). Names the endurance CSV of this run' data-i18n-title='tdkTipEndName'>
      <button class='btn' onclick='tdkEndurance("start")' title='Start: stamps the run start at the current time (needs NTP)' data-i18n-title='tdkTipEndStart'>&#9654; Start</button>
      <button class='btn' onclick='tdkEndurance("reset")' title='Restart the clock at now (new run, same target)' data-i18n-title='tdkTipEndReset'>&#8635; Reset</button>
      <button class='btn' onclick='tdkEndurance("stop")' title='Stop: clears the start stamp (keeps the target)' data-i18n-title='tdkTipEndStop'>&#9632; Stop</button>
      <span class='tdk-note' id='tdkEndMsg'></span>
    </div>

    <h3 class='tdk-subtitle' data-i18n='tdkCsvPrevTitle'>Last polls (ring buffer)</h3>
    <div class='tdk-scroll' style='max-height:340px'>
      <table class='tdk-tbl'>
        <thead><tr><th title='Time of the poll' data-i18n-title='tdkTipThTime'>Time</th><th title='Measured voltage' data-i18n-title='tdkTipThVolt'>V</th><th title='Measured current' data-i18n-title='tdkTipThAmp'>A</th></tr></thead>
        <tbody id='tdkPrevBody'><tr><td colspan='3' class='tdk-note'>no samples yet.</td></tr></tbody>
      </table>
    </div>
    <p class='tdk-note'>CSV lives at <code>/&lt;system&gt;/TDK_DD-MM-YYYY.csv</code> &mdash; on the SD card when available,
    otherwise on LittleFS at the same path (written at the configured flush interval). The table above is
    the same ring buffer the trend draws from.</p>
  </div>
</div>

<div class='tdk-panel' data-tab='profile'>
  <div class='section-box'>
    <h2 class='section-title'>7) Supply profile <span class='tdk-note'>(manual / advanced)</span></h2>
    <p class='tdk-note'>Pick the model/family and save: the profile defines which queries are sent and
    where the values sit in the reply, so the same page works for any Genesys (and for supplies that
    only offer <code>MV?</code>/<code>MC?</code>).</p>
    <div class='tdk-row'>
      <button class='btn' onclick="tdkPreset('genh')" title='GEN and GENH: DVC? returns voltage, current, OVP and UVL in one line' data-i18n-title='tdkTipPresetGenh'>GENH600-1.3 / GEN (DVC? 6 fields)</button>
      <button class='btn' onclick="tdkPreset('split')" title='For supplies that answer MV? and MC? separately' data-i18n-title='tdkTipPresetSplit'>MV? + MC? (two queries)</button>
      <button class='btn' onclick="tdkPreset('mv')" title='DVC? replies in mV and mA, so the scale becomes 0.001' data-i18n-title='tdkTipPresetMv'>DVC? in mV/mA</button>
    </div>
    <div class='tdk-grid'>
      <label class='tdk-field' title='dvc: one query with several fields; split: one query per value' data-i18n-title='tdkTipMode2'>Mode
        <select id='tdkMode2' title='dvc: one query with several fields; split: one query per value' data-i18n-title='tdkTipMode2'>
          <option value='dvc'>dvc (one query)</option>
          <option value='split'>split (two queries)</option>
        </select>
      </label>
      <label class='tdk-field' title='Voltage query, or the multi-field DVC?' data-i18n-title='tdkTipCmdV'>V query (or DVC?)<input id='tdkCmdV' value='DVC?'></label>
      <label class='tdk-field' title='Current query, used in split mode only' data-i18n-title='tdkTipCmdI'>I query (split mode)<input id='tdkCmdI' value='MC?'></label>
      <label class='tdk-field' title='Query for the regulation mode and output state' data-i18n-title='tdkTipCmdSt'>State query<input id='tdkCmdSt' value='MODE?'></label>
      <label class='tdk-field' title='Which reply fields hold V and I, for example 0,1' data-i18n-title='tdkTipMap'>Field map<input id='tdkMap' value='0,1,2,3,4,5'></label>
      <label class='tdk-field' title='Multiplier applied to the voltage field, for unit conversion' data-i18n-title='tdkTipSv'>Scale V<input id='tdkSv' value='1'></label>
      <label class='tdk-field' title='Multiplier applied to the current field' data-i18n-title='tdkTipSi'>Scale I<input id='tdkSi' value='1'></label>
      <label class='tdk-field' title='Value added to the voltage after scaling' data-i18n-title='tdkTipOv'>Offset V<input id='tdkOv' value='0'></label>
      <label class='tdk-field' title='Value added to the current after scaling' data-i18n-title='tdkTipOi'>Offset I<input id='tdkOi' value='0'></label>
      <label class='tdk-field' title='Unit rated voltage (e.g. 600 on a GENH600); used to validate the profile detection' data-i18n-title='tdkTipRateV'>Rated V<input id='tdkRateV' type='number' min='0.1' step='any' value='600'></label>
      <label class='tdk-field' title='Unit rated current (e.g. 1.3 on a GENH600); used to validate the profile detection' data-i18n-title='tdkTipRateI'>Rated I<input id='tdkRateI' type='number' min='0.001' step='any' value='1.3'></label>
      <label class='tdk-field' title='Multi-drop address prefix for supplies on an addressed bus; 0 means none' data-i18n-title='tdkTipAddr'>Addr (0 = off)<input id='tdkAddr' value='0'></label>
      <label class='tdk-field' title='Price per kWh used to show the cost in euros; 0 disables it' data-i18n-title='tdkTipKwhPrice'><span data-i18n='tdkKwhPrice'>kWh price (€)</span><input id='tdkPrice' value='0' title='Price per kWh used to show the cost in euros; 0 disables it'></label>
    </div>
    <div class='tdk-row' style='margin-top:10px'>
      <label class='tdk-note' title='Also emit a TDK sensor line, so the values reach the charts and alarms' data-i18n-title='tdkTipInject'><input type='checkbox' id='tdkInject' onchange='tdkSaveExtras()'> Also inject a sensor-style line (<code>TDK &hellip;, vout, &hellip;</code>) into the monitor/chart</label>
      <label class='tdk-note' title='Guess the profile from the first reply; it is only saved when you press Save the detected profile' data-i18n-title='tdkTipAuto'><input type='checkbox' id='tdkAuto' onchange='tdkSaveAuto()'> Detect automatically on the first reply <b>(never overwrites the saved profile)</b></label>
    </div>
    <div class='tdk-row'>
      <button class='btn' onclick='tdkSaveProfile()' title='Save the profile to flash and restart the poller with it' data-i18n-title='tdkTipSaveProfile'>&#128190; Save profile</button>
      <button class='btn' onclick='tdkAdoptDetected()' title='Copy the auto-detected profile into the saved settings' data-i18n-title='tdkTipAdopt'>&#10133; Save the detected profile</button>
      <span class='tdk-note' id='tdkProfMsg'></span>
    </div>
  </div>
</div>

<div class='tdk-panel' data-tab='commands'>
  <div class='section-box'>
    <h2 class='section-title'>8) Commands</h2>
    <p class='tdk-note' data-i18n='tdkDescCatalog'>Genesys SCPI catalogue. Pick a command in the menu and press Send (queries), or click a row to load it into the console.</p>
    <input id='tdkSearch' placeholder='Filter (e.g. DVC, OVP, monitor)' data-i18n-placeholder='tdkTipPhSearch' oninput='tdkRenderCatalog()' title='Filter the catalogue by command, group or text' data-i18n-title='tdkTipSearch' style='width:100%'>
    <div class='tdk-row' style='margin-top:10px'>
      <label class='tdk-field' style='min-width:260px;flex:1 1 260px' title='Pick a command and press Send (queries) or Load (editable in the Console)' data-i18n-title='tdkTipCatPick'>Command
        <select id='tdkCatSel' title='Catalogue command' data-i18n-title='tdkTipCatPick'></select>
      </label>
      <button class='btn' id='tdkCatSendBtn' onclick='tdkCatSend()' title='Send the selected command' data-i18n-title='tdkTipCatSendBtn'>&#10148; Send</button>
      <button class='btn' onclick='tdkCatLoad()' title='Load the selected command into the console' data-i18n-title='tdkTipCatLoad'>Load</button>
      <span class='tdk-note' id='tdkCatSendMsg'></span>
    </div>
    <div class='tdk-line' id='tdkCatSentLine' title='Command sent from this menu' data-i18n-title='tdkTipCatSent'>TX&gt; --</div>
    <div class='tdk-line tdk-line-rx' id='tdkCatReplyLine' title='Last reply from the supply' data-i18n-title='tdkTipCatReply'>RX  --</div>
    <div class='tdk-scroll' style='margin-top:10px'>
      <table class='tdk-tbl'>
        <thead><tr><th title='SCPI mnemonic; queries end with ?' data-i18n-title='tdkTipThCommand'>Command</th><th title='Catalogue group' data-i18n-title='tdkTipThGroup'>Group</th><th title='Typical syntax, with parameters where they exist' data-i18n-title='tdkTipThUsage'>Usage</th><th title='What the command does' data-i18n-title='tdkTipThDesc'>Description</th><th title='Reply format' data-i18n-title='tdkTipThReply'>Reply</th><th title='Cautions and model differences' data-i18n-title='tdkTipThNotes'>Notes</th></tr></thead>
        <tbody id='tdkCat'></tbody>
      </table>
    </div>
  </div>
</div>

<div class='tdk-row' style='margin-top:18px'>
  <button class='btn' id='tdkSaveAllBtn' onclick='tdkSaveAll()' title='Save every choice on this page to the configuration (the individual controls also save when changed)' data-i18n-title='tdkTipSaveAll'>&#128190; Save configuration</button>
  <span class='tdk-note' id='tdkSaveAllMsg'></span>
</div>

<script>
var _tdkCat=[];
var _tdkTrendSig='';
var _tdkTrendTimer=null;   /* {id, ms} of the adaptive trend refresh */
var _tdkLastSendMs=0;    /* console rate limit (300 ms) */
function _tdkQ(id){return document.getElementById(id);}
function _tdkFail(d){
  var m='Failed: '+((d&&d.message)||'?');
  if(window.customAlert){window.customAlert(m);}
}
function _tdkT(k,fb){return (window._t)?window._t(k,fb):fb;}
function _tdkDur(ms){
  var t=Math.floor((ms||0)/1000),h=Math.floor(t/3600),m=Math.floor((t%3600)/60);
  if(h>0){return h+'h '+m+'m';}
  if(m>0){return m+'m';}
  return t+'s';
}
function _tdkEsc(s){return String(s==null?'':s).replace(/&/g,'&amp;').replace(/</g,'&lt;').replace(/>/g,'&gt;');}
function _tdkPost(url,body){
  return fetch(url,{method:'POST',headers:{'Content-Type':'application/x-www-form-urlencoded'},body:body})
    .then(function(r){return r.json();});
}

function _tdkAsleep(){return (typeof document!=='undefined' && document.hidden===true);}
function tdkStatus(){
  if(_tdkAsleep()){return;}                 /* background tab: no fetch */
  fetch('/api/tdk-lambda-status',{cache:'no-store'}).then(function(r){return r.json();}).then(function(d){
    if(!d.success){_tdkQ('tdkStatus').innerHTML='<span class="tdk-badge off">module disabled</span> '+_tdkEsc(d.message||'');return;}
    var st=d.status||{}, v=d.values||{};
    var linkOk=!st.polling||!st.lastRxAgeMs||(st.lastRxAgeMs < (st.pollIntervalMs*3));
    var men=(st.enabled!==false);
    // Keep the switch and the console in step with the server (saved choice).
    var enCb=_tdkQ('tdkEnabled');
    if(enCb) enCb.checked=men;
    tdkApplyGuard();   // keep the console in step with the saved switch
    var b='<span class="tdk-badge '+(men?'ok':'off')+'">'+(men?'module active':'module off')+'</span> ';
    b+='<span class="tdk-badge '+(st.listen?'warn':'ok')+'">'+(st.listen?'listen':'master')+'</span> ';
    b+='<span class="tdk-badge '+(linkOk?'ok':'warn')+'">'+(linkOk?'link ok':'no data')+'</span> ';
    b+='<span class="tdk-badge '+(st.polling?'ok':'off')+'">polling '+(st.polling?'on':'off')+'</span> ';
    b+='<span class="tdk-badge '+(st.csvEnabled?'ok':'off')+'">csv '+(st.csvEnabled?'on':'off')+'</span> ';
    if(st.listen && st.unattributed){b+='<span class="tdk-badge warn">'+st.unattributed+' '+_tdkEsc(_tdkT('tdkListenIgnored','single values ignored (cannot tell V from I)'))+'</span> ';}
    if(st.lastError){b+='<span class="tdk-badge err">error '+_tdkEsc(st.lastError)+'</span> ';}
    if(st.alertActive){b+='<span class="tdk-badge err">ALERT '+_tdkEsc(st.alertText)+'</span> ';}
    _tdkQ('tdkAlert').innerHTML=st.alertActive?'<span class="tdk-badge err">'+_tdkEsc(st.alertText)+'</span>':'';
    if(typeof _tdkArmTrend==='function'){_tdkArmTrend(st.pollIntervalMs||30000);}
    var cadence = Math.round((st.pollIntervalMs||0)/1000);
    var rowS = Math.round((st.csvRowMs||st.pollIntervalMs||0)/1000);
    b+='<span class="tdk-note">poll '+cadence+' s'+
       (rowS!==cadence?' \u00B7 row '+rowS+' s':'')+' \u00B7 last RX '+
       (st.lastRxAgeMs?Math.round(st.lastRxAgeMs/1000)+' s':'--')+' \u00B7 lines '+(st.logCount||0)+'</span>';
    _tdkQ('tdkStatus').innerHTML=b;

    _tdkQ('vMeas').textContent=(v.valid?v.vMeas.toFixed(2):'--');
    _tdkQ('vSet').textContent=(v.valid?v.vSet.toFixed(2):'--');
    _tdkQ('iMeas').textContent=(v.valid?v.iMeas.toFixed(3):'--');
    _tdkQ('iSet').textContent=(v.valid?v.iSet.toFixed(3):'--');
    var md=(v.mode||'--');
    var mdCls=(md==='CV')?'ok':((md==='CC')?'warn':'off');
    _tdkQ('tdkMode').innerHTML='<span class="tdk-badge '+mdCls+'">'+_tdkEsc(md)+'</span>';
    _tdkQ('tdkOut').innerHTML='<span class="tdk-badge '+(v.outOn?'ok':'off')+'">'+(v.outOn?'ON':'OFF')+'</span>';
    _tdkQ('tdkOvp').textContent=(v.valid?v.ovp.toFixed(1):'--')+' / '+(v.valid?v.uvl.toFixed(1):'--');
    _tdkQ('tdkLast').textContent=st.lastLine||'--';
    var tst=st.selfTest||{};
    var tmsg=_tdkQ('tdkTestMsg'), tbtn=_tdkQ('tdkTestBtn');
    if(tbtn){tbtn.disabled=!!tst.running;}
    if(tmsg){
      if(tst.running){
        tmsg.innerHTML='<span class="tdk-badge warn">'+_tdkEsc(_tdkT('tdkTestRunning','testing the line…'))+' '+(tst.step||0)+'/'+(tst.steps||5)+'</span>';
      }else if(tst.result){
        var tcls=(tst.result==='ok')?'ok':((tst.result==='partial')?'warn':'err');
        var ttxt=(tst.result==='ok')?_tdkT('tdkTestOk','line OK')
                :((tst.result==='partial')?_tdkT('tdkTestPartial','line partial — see the list')
                                          :_tdkT('tdkTestNoReply','no reply — check baud, cable and remote mode'));
        tmsg.innerHTML='<span class="tdk-badge '+tcls+'">'+_tdkEsc(ttxt)+'</span> '+_tdkEsc(tst.detail||'');
      }else{tmsg.textContent='';}
    }
    _tdkQ('tdkIdn').textContent=st.idn||'--';
    _tdkQ('tdkRev').textContent=st.rev||'--';
    _tdkQ('tdkSn').textContent=st.sn||'--';
    _tdkQ('csvBackend').textContent=(st.csvOnSd?'SD card':'LittleFS');
    _tdkQ('csvPath').textContent=st.csvPath||'--';
    // Last-5-days download: options come from the status (existing files only).
    var daySel=_tdkQ('tdkCsvDay'), dl=_tdkQ('tdkDl');
    if(daySel&&dl){
      var days=(st.csvDays||[]), cur=daySel.value;
      daySel.innerHTML='';
      for(var di=0;di<days.length;di++){
        var o=document.createElement('option');
        o.value=days[di]; o.textContent=(di===0?'Today ':'')+days[di];
        daySel.appendChild(o);
      }
      if(cur&&days.indexOf(cur)>=0) daySel.value=cur;
      if(days.length){ dl.style.pointerEvents=''; dl.style.opacity='1'; tdkCsvDl(); }
      else { dl.style.pointerEvents='none'; dl.style.opacity='.5'; }
    }
    _tdkQ('csvRows').textContent=(st.csvRows||0);
    _tdkQ('csvFormat').textContent=(st.csvSensorFormat?'sensor':'table');
    var wh = st.sessionWh||0;
    _tdkQ('sessWh').textContent = (wh>=1000? (wh/1000).toFixed(2)+' kWh' : wh.toFixed(2)+' Wh');
    var p = Number(st.kwhPrice)||0;
    function _eur(c){ return (p>0? '€'+Number(c||0).toFixed(2) : '--'); }
    _tdkQ('sessCost').textContent = _eur(st.sessionCostEur);
    _tdkQ('dayCost').textContent  = (Number(st.dayWh||0)>=1000 ? (Number(st.dayWh)/1000).toFixed(2)+' kWh' : Number(st.dayWh||0).toFixed(2)+' Wh') + (p>0? ' · €'+Number(st.dayCostEur||0).toFixed(2) : '');
    _tdkQ('totalCost').textContent = (Number(st.totalWh||0)>=1000 ? (Number(st.totalWh)/1000).toFixed(2)+' kWh' : Number(st.totalWh||0).toFixed(2)+' Wh') + (p>0? ' · €'+Number(st.totalCostEur||0).toFixed(2) : '');
    _tdkQ('sessCc').textContent  = _tdkDur(st.sessionCcMs);
    _tdkQ('sessLim').textContent = _tdkDur(st.sessionLimitMs);
    _tdkQ('sessOff').textContent = _tdkDur(st.sessionOffMs);
    _tdkQ('sessTrans').textContent = (st.cvccTransitions||0);
    // Endurance run: elapsed + progress + total energy + today's poll fails.
    var tgt=Number(st.enduranceTargetH)||0, el=Number(st.enduranceElapsedH)||0;
    _tdkQ('endElapsed').textContent = (st.enduranceStartTs? (el>=100? el.toFixed(0): el.toFixed(1))+' h' : 'not started');
    _tdkQ('tdkEndName').disabled=!!st.enduranceStartTs;
    _tdkQ('endPct').textContent = (tgt>0? (el/tgt*100).toFixed(1)+'%' : '--');
    _tdkQ('endWh').textContent = (Number(st.totalWh||0)>=1000 ? (Number(st.totalWh)/1000).toFixed(2)+' kWh' : Number(st.totalWh||0).toFixed(2)+' Wh');
    _tdkQ('endFails').textContent = (st.dayPollFails||0);
    _tdkQ('tdkCsvAuto').textContent=
      (st.autoMap?(st.autoNote?('auto ['+st.autoNote+']'):'auto (no detection - saved profile in use)'):'manual (fixed)')+
      ' \u00B7 map '+(st.mapUsed||'--');
    if(st.program){tdkProgStatus(st.program);}
  }).catch(function(){_tdkQ('tdkStatus').innerHTML='<span class="tdk-badge warn">no response</span>';});
}

function tdkLog(){
  if(_tdkAsleep()){return;}
  fetch('/api/tdk-lambda-log',{cache:'no-store'}).then(function(r){return r.json();}).then(function(d){
    if(!d.success||!d.entries){return;}
    var out='',lastRx='',lastTx='';
    for(var i=0;i<d.entries.length;i++){
      out+='['+String(d.entries[i].dir)+'] '+_tdkEsc(d.entries[i].text)+'\n';
      var dir=String(d.entries[i].dir).toUpperCase();
      if(dir==='RX'){lastRx=String(d.entries[i].text);}
      else if(dir==='TX'){lastTx=String(d.entries[i].text);}
    }
    _tdkLines(lastTx||'--',lastRx||'--');
    var el=_tdkQ('tdkLog');
    el.textContent=out||'no lines yet.';
    el.scrollTop=el.scrollHeight;
  }).catch(function(){});
}

function tdkLoadTrend(){
  if(_tdkAsleep()){return;}                 /* resume on visibilitychange */
  var n=parseInt(_tdkQ('tdkWin').value,10)||120;
  fetch('/api/tdk-lambda-samples?n='+n,{cache:'no-store'}).then(function(r){return r.json();}).then(function(d){
    if(!d.success||!d.samples){return;}
    var s=d.samples, sig=s.length+':'+(s.length?String(s[s.length-1][0])+String(s[s.length-1][1]):'');
    if(_tdkProgView&&_tdkProgView.runAgeMs>0){sig+=':'+(_tdkProgView.state||'')+':'+(_tdkProgView.step||0)+':'+Math.round(_tdkProgView.runAgeMs/1000);}
    if(sig===_tdkTrendSig){return;}          /* no new sample: do not redraw */
    _tdkTrendSig=sig;
    tdkDrawTrend(s);
  }).catch(function(){});
}

function tdkDrawTrend(rows){
  var c=_tdkQ('tdkChart'), ctx=c.getContext('2d');
  var W=c.width, H=c.height, i;
  ctx.clearRect(0,0,W,H);
  if(!rows||rows.length<2){
    ctx.fillStyle='#94a3b8'; ctx.font='12px sans-serif';
    ctx.fillText(rows&&rows.length?'collecting samples...':'no samples yet',46,H/2);
    return;
  }

  /* Three bands on one canvas: V, I and P (P = V x I computed here, so the
     module keeps sending only v and i). Each band scales to its own min/max
     with a 10 % margin — on a 0..max axis a 600 V supply with 2 V of ripple is
     a flat line. Nothing is fetched for this: same samples, larger window. */
  /* Program targets: dashed lines on the V and I bands, from the saved program
     and the run age reported by /api/tdk-lambda-status. Samples carry their AGE
     in seconds, so the elapsed time into the run is runAge - age. */
  var tgtV=null, tgtI=null, hasTgt=false, k;
  if(_tdkProg&&_tdkProgView&&_tdkProgView.runAgeMs>0&&
     (_tdkProgView.state==='running'||_tdkProgView.state==='done'||_tdkProgView.state==='aborted')){
    tgtV=[]; tgtI=[];
    for(k=0;k<rows.length;k++){
      var el=_tdkProgView.runAgeMs-rows[k][0]*1000;
      var tt=_tdkProgTargetAt(el);
      tgtV.push(tt?tt.v:null); tgtI.push(tt?tt.i:null);
      if(tt)hasTgt=true;
    }
    if(!hasTgt){tgtV=null;tgtI=null;}
  }

  var bands=[
    {key:'V', unit:'V', colour:'#60a5fa', dec:2, get:function(r){return r[1];}},
    {key:'I', unit:'A', colour:'#fbbf24', dec:3, get:function(r){return r[2];}},
    {key:'P', unit:'W', colour:'#4ade80', dec:1, get:function(r){return r[1]*r[2];}}
  ];
  var left=54, right=W-52, top=4, bottom=H-10;
  var bandH=(bottom-top)/bands.length;

  function spanOf(f, extra){
    var lo=1e18, hi=-1e18, v, d, pad, k;
    for(k=0;k<rows.length;k++){v=f(rows[k]); if(v<lo){lo=v;} if(v>hi){hi=v;}}
    if(extra){for(k=0;k<extra.length;k++){v=extra[k]; if(v===null||v===undefined){continue;} if(v<lo){lo=v;} if(v>hi){hi=v;}}}
    d=hi-lo;
    if(!(d>1e-9)){pad=(hi?Math.abs(hi)*0.001:0.5); lo-=pad; hi+=pad; d=hi-lo;}
    pad=d*0.1;
    return {lo:lo-pad, hi:hi+pad};
  }
  function px(k){return left+(right-left)*(k/(rows.length-1));}

  ctx.font='10px sans-serif';
  for(var b=0;b<bands.length;b++){
    var band=bands[b], y0=top+b*bandH, y1=y0+bandH-8;
    var extra=(b===0)?tgtV:((b===1)?tgtI:null);
    var st=spanOf(band.get, extra);
    var yAt=function(v){return y1-(y1-y0)*((v-st.lo)/(st.hi-st.lo));};

    ctx.strokeStyle='#1e293b'; ctx.lineWidth=1;
    for(var g=0;g<3;g++){
      var y=y0+(y1-y0)*g/2;
      ctx.beginPath(); ctx.moveTo(left,y); ctx.lineTo(right,y); ctx.stroke();
    }
    ctx.fillStyle=band.colour;
    ctx.fillText(band.key, 8, y0+9);
    ctx.fillStyle='#94a3b8';
    ctx.fillText(st.hi.toFixed(band.dec)+' '+band.unit, 8, y0+21);
    if(b===bands.length-1){ctx.fillText(st.lo.toFixed(band.dec)+' '+band.unit, 8, y1);}
    else {ctx.fillText(st.lo.toFixed(band.dec), 8, y1);}

    ctx.strokeStyle=band.colour; ctx.lineWidth=1.6;
    ctx.beginPath();
    for(i=0;i<rows.length;i++){
      var x=px(i), yv=yAt(band.get(rows[i]));
      if(i){ctx.lineTo(x,yv);}else{ctx.moveTo(x,yv);}
    }
    ctx.stroke();

    /* programmed target (dashed): gaps are samples before the run started */
    if(extra){
      ctx.save();
      ctx.setLineDash([5,4]); ctx.lineWidth=1.3; ctx.globalAlpha=0.75;
      ctx.strokeStyle=band.colour;
      ctx.beginPath();
      var pen=false;
      for(i=0;i<extra.length;i++){
        if(extra[i]===null||extra[i]===undefined){pen=false;continue;}
        var xt=px(i), yt=yAt(extra[i]);
        if(pen){ctx.lineTo(xt,yt);}else{ctx.moveTo(xt,yt);pen=true;}
      }
      ctx.stroke();
      ctx.restore();
    }
  }

  var sv=spanOf(bands[0].get), si=spanOf(bands[1].get), sp=spanOf(bands[2].get);
  _tdkQ('tdkTrendInfo').textContent=
    rows.length+' pts \u00B7 '+_tdkDur(rows[0][0]*1000)+
    ' \u00B7 V '+sv.lo.toFixed(1)+'-'+sv.hi.toFixed(1)+
    ' \u00B7 A '+si.lo.toFixed(2)+'-'+si.hi.toFixed(2)+
    ' \u00B7 W '+sp.lo.toFixed(0)+'-'+sp.hi.toFixed(0);
  tdkRenderPrev(rows);
}

/* Last 8 polls, newest first: what the CSV rows carry. The endpoint sends the
   sample AGE in seconds, so the clock time is now - age. */
function tdkRenderPrev(rows){
  var tb=_tdkQ('tdkPrevBody');
  if(!tb){return;}
  var out='',n=Math.min(8,rows.length);
  for(var i=rows.length-1;i>=rows.length-n;i--){
    var t=(rows[i][0]!==undefined)?new Date(Date.now()-rows[i][0]*1000).toLocaleTimeString():'--';
    out+='<tr><td>'+_tdkEsc(t)+'</td><td>'+Number(rows[i][1]).toFixed(2)+'</td><td>'+Number(rows[i][2]).toFixed(3)+'</td></tr>';
  }
  tb.innerHTML=out||'<tr><td colspan="3" class="tdk-note">no samples yet.</td></tr>';
}

function tdkSend(){
  var c=_tdkQ('tdkCmd').value.trim();
  if(!c){return;}
  var now=Date.now();
  if((now-_tdkLastSendMs)<300){return;}   /* rate limit: one command per 300 ms */
  _tdkLastSendMs=now;
  _tdkPost('/api/tdk-lambda-send','cmd='+encodeURIComponent(c)).then(function(d){
    if(!d.success){_tdkFail(d);}
    tdkLog();tdkStatus();
  });
}

function tdkQuick(c){
  var now=Date.now();
  if((now-_tdkLastSendMs)<300){return;}
  _tdkQ('tdkCmd').value=c;tdkSend();
}

function tdkIdentify(){
  var seq=['IDN?','REV?','SN?'], i=0;
  function next(){
    if(i>=seq.length){tdkStatus();return;}
    _tdkPost('/api/tdk-lambda-send','cmd='+encodeURIComponent(seq[i++])).then(function(){setTimeout(next,400);});
  }
  next();
}

function tdkSaveEnabled(){
  var on=_tdkQ('tdkEnabled').checked?'1':'0';
  _tdkPost('/api/tdk-lambda-config','enabled='+on).then(function(d){
    if(!d.success){_tdkFail(d);}
    tdkApplyGuard();
    tdkStatus();
  });
}

function tdkApplyRs232Defaults(){
  var msg=_tdkT('tdkConfirmRs232Defaults','Write 9600 8N1, no flow control and a 1.5 s timeout to the RS232 settings and restart the port?');
  var run=function(){
    _tdkPost('/api/tdk-lambda-rs232-defaults','').then(function(d){
      if(window.customAlert){window.customAlert(d.success?('✅ '+(d.message||'RS232 defaults applied')):('❌ '+(d.message||'failed')));}
      tdkStatus();
    });
  };
  if(window.customConfirm){window.customConfirm(msg,function(ok){if(ok)run();});}else{run();}
}

var _tdkTestTimer=null;
function tdkSelfTest(){
  if(_tdkTestTimer){clearInterval(_tdkTestTimer);_tdkTestTimer=null;}
  var msg=_tdkQ('tdkTestMsg'), btn=_tdkQ('tdkTestBtn');
  if(btn){btn.disabled=true;}
  if(msg){msg.textContent=_tdkT('tdkTestRunning','testing the line…');}
  _tdkPost('/api/tdk-lambda-selftest','').then(function(d){
    if(!d.success){if(btn){btn.disabled=false;}if(msg){msg.textContent=d.message||'failed';}return;}
    var tries=0;
    _tdkTestTimer=setInterval(function(){
      tries++;
      tdkStatus();
      fetch('/api/tdk-lambda-status',{cache:'no-store'}).then(function(r){return r.json();}).then(function(j){
        var t=(j.status&&j.status.selfTest)||{};
        if(t.running && tries<40){return;}
        clearInterval(_tdkTestTimer);_tdkTestTimer=null;
        tdkLog();tdkStatus();
      }).catch(function(){});
    },800);
  });
}

function tdkClear(){_tdkPost('/api/tdk-lambda-clear','').then(function(){tdkLog();tdkStatus();});}

function tdkCsvFlush(){
  _tdkPost('/api/tdk-lambda-csv-flush','').then(function(d){
    if(d.success){if(window.customAlert){window.customAlert('CSV flushed.');}}else{_tdkFail(d);}
    tdkStatus();
  });
}

function tdkLoadCfg(){
  fetch('/api/tdk-lambda-config',{cache:'no-store'}).then(function(r){return r.json();}).then(function(d){
    if(!d.success){return;}
    _tdkQ('tdkPoll').checked=!!d.poll;
    _tdkQ('tdkPollSec').value=d.poll_s||60;
    _tdkQ('tdkCsvEvery').value=d.csv_every||1;
    _tdkQ('tdkCsvOn').checked=!!d.csv;
    _tdkQ('tdkFmt').value=(d.format==='table')?'table':'sensor';
    _tdkQ('tdkMode2').value=(d.mode==='split')?'split':'dvc';
    _tdkQ('tdkCmdV').value=d.cmd_v||'DVC?';
    _tdkQ('tdkCmdI').value=d.cmd_i||'MC?';
    _tdkQ('tdkCmdSt').value=d.cmd_state||'MODE?';
    _tdkQ('tdkMap').value=d.map||'0,1,2,3,4,5';
    _tdkQ('tdkSv').value=(d.scale_v!==undefined?d.scale_v:1);
    _tdkQ('tdkSi').value=(d.scale_i!==undefined?d.scale_i:1);
    _tdkQ('tdkOv').value=(d.off_v!==undefined?d.off_v:0);
    _tdkQ('tdkOi').value=(d.off_i!==undefined?d.off_i:0);
    _tdkQ('tdkRateV').value=(d.rate_v!==undefined?d.rate_v:600);
    _tdkQ('tdkRateI').value=(d.rate_i!==undefined?d.rate_i:1.3);
    _tdkQ('tdkAuto').checked=(d.auto_map!==false);
    _tdkQ('tdkAddr').value=(d.addr!==undefined?d.addr:0);
    _tdkQ('tdkPrice').value=(d.kwh_price!==undefined?d.kwh_price:0);
    _tdkQ('tdkEndH').value=(d.endurance_target_h!==undefined?d.endurance_target_h:0);
    _tdkQ('tdkEndName').value=d.endurance_label||'';
    _tdkQ('tdkEndName').disabled=!!d.endurance_start_ts;
    _tdkQ('tdkInject').checked=!!d.inject;
    if(d.limits){
      _tdkQ('tdkLimOn').checked=!!d.limits.enabled;
      _tdkQ('tdkLimVMin').value=d.limits.v_min||0;
      _tdkQ('tdkLimVMax').value=d.limits.v_max||0;
      _tdkQ('tdkLimIMax').value=d.limits.i_max||0;
    }
    _tdkQ('tdkEnabled').checked=(d.enabled!==false);
    _tdkQ('tdkListen').checked=!!d.listen;
    var wrap=_tdkQ('tdkAllowWrap');
    if(wrap){wrap.style.display=d.ro?'none':''; if(!d.ro){wrap.style.display='flex';}}
    var aw=_tdkQ('tdkAllowW');
    if(aw){aw.checked=!!d.allow_write;}
    var ex=_tdkQ('tdkWriteExamples');
    if(ex){ex.style.display=(d.allow_write&&!d.ro)?'':'none';}
    tdkApplyGuard();
  }).catch(function(){});
}

/* Enabling writes is a deliberate act: the second box lists what can be written.
   Cancel puts the switch back and nothing is saved. */
function tdkAskAllowWrite(el){
  if(!el){return;}
  if(!el.checked){ tdkSaveSafety(); return; }
  var msg=_tdkT('tdkConfirmWrite','<b>Enable write commands?</b><br>'+
    'This allows the page to change the supply:<br>'+
    '<code>PV 600</code> set voltage &middot; <code>PC 1.30</code> current limit &middot; '+
    '<code>OUT 1 / OUT 0</code> output &middot; <code>OVP 660</code> over-voltage &middot; '+
    '<code>UVL 300</code> under-voltage &middot; <code>SAV</code> store<br>'+
    'Queries stay allowed either way.');
  var apply=function(ok){
    if(!ok){ el.checked=false; tdkApplyGuard(); return; }
    tdkSaveSafety();
  };
  if(window.customConfirm){ window.customConfirm(msg,apply); } else { apply(true); }
}
function tdkApplyGuard(){
  var enabled=(_tdkQ('tdkEnabled')?_tdkQ('tdkEnabled').checked:true);
  var listen=_tdkQ('tdkListen').checked;
  var w=_tdkQ('tdkAllowW'), wrap=_tdkQ('tdkAllowWrap');
  var capable=!!(w&&wrap&&wrap.style.display!=='none');
  _tdkQ('tdkCmd').disabled=(listen||!enabled);
  _tdkQ('tdkSendBtn').disabled=(listen||!enabled);
  var ex=_tdkQ('tdkWriteExamples');
  if(ex){ex.style.display=(!listen&&capable&&w.checked)?'':'none';}
  _tdkQ('tdkGuardMsg').textContent=!enabled
    ? _tdkT('tdkGuardDisabled','Module off: no poll, no CSV, no commands. Turn it back on above.')
    : (listen
    ? _tdkT('tdkGuardListen','TX disabled: only what passes on the line is read.')
    : (!capable ? _tdkT('tdkGuardReadOnly','Read-only module: only queries are sent (poll + receive).')
                : (w.checked ? _tdkT('tdkGuardWriteOn','Write enabled: PV/PC/OUT/OVP can change the supply.')
                             : _tdkT('tdkGuardAllowList','Read-only commands (allow-list).'))));
}

function tdkSaveSafety(){
  tdkApplyGuard();
  _tdkPost('/api/tdk-lambda-config',
    'listen='+(_tdkQ('tdkListen').checked?'1':'0')+
    (_tdkQ('tdkAllowWrap')&&_tdkQ('tdkAllowWrap').style.display!=='none'
      ? '&allow_write='+(_tdkQ('tdkAllowW').checked?'1':'0') : '')).then(function(d){
      if(!d.success){_tdkFail(d);}
      tdkStatus();
  });
}

function tdkSaveExtras(){
  var b='addr='+encodeURIComponent(_tdkQ('tdkAddr').value)+
        '&kwh_price='+encodeURIComponent(_tdkQ('tdkPrice').value)+
        '&inject='+(_tdkQ('tdkInject').checked?'1':'0')+
        '&limits_enabled='+(_tdkQ('tdkLimOn').checked?'1':'0')+
        '&limit_v_min='+encodeURIComponent(_tdkQ('tdkLimVMin').value)+
        '&limit_v_max='+encodeURIComponent(_tdkQ('tdkLimVMax').value)+
        '&limit_i_max='+encodeURIComponent(_tdkQ('tdkLimIMax').value);
  _tdkPost('/api/tdk-lambda-config',b).then(function(d){
    if(!d.success){_tdkFail(d);}
    tdkStatus();
  });
}

function tdkCsvDl(){
  var daySel=_tdkQ('tdkCsvDay'), dl=_tdkQ('tdkDl');
  if(!daySel||!dl) return;
  if(daySel.value){ dl.href='/api/tdk-lambda-csv?date='+encodeURIComponent(daySel.value); }
  else { dl.href='/api/tdk-lambda-csv'; }
}
function tdkEndurance(action){
  var nm=_tdkQ('tdkEndName').value.replace(/^\s+|\s+$/g,'');
  if(action==='start'||action==='reset'){
    if(!/^[A-Za-z0-9_-]{8,10}$/.test(nm)){
      _tdkQ('tdkEndMsg').textContent='❌ Use 8 to 10 letters or digits (- and _ allowed).';
      return;
    }
  }
  var b='endurance_target_h='+encodeURIComponent(_tdkQ('tdkEndH').value)+
        '&endurance_action='+encodeURIComponent(action)+
        '&endurance_label='+encodeURIComponent(nm);
  _tdkPost('/api/tdk-lambda-config',b).then(function(d){
    var m=_tdkQ('tdkEndMsg');
    if(!d.success){ m.textContent='❌ '+(d.error||'failed'); }
    else { m.textContent=(action==='start'?'▶ run started':(action==='reset'?'↻ clock reset':'■ stopped')); }
    tdkStatus();
  });
}
function tdkSaveAuto(){
  _tdkPost('/api/tdk-lambda-config','auto_map='+(_tdkQ('tdkAuto').checked?'1':'0')).then(function(d){
    _tdkQ('tdkProfMsg').textContent=d.success?'auto mode saved.':'failed.';
  });
}

// One button for the whole page, like the standard pages: re-sends every control
// (the individual ones also autosave, so this is idempotent and covers a field
// changed without leaving it, e.g. typed then saved from another tab).
function tdkAllBody(){
  return 'enabled='+(_tdkQ('tdkEnabled').checked?'1':'0')+
        '&listen='+(_tdkQ('tdkListen').checked?'1':'0')+
        (_tdkQ('tdkAllowWrap')&&_tdkQ('tdkAllowWrap').style.display!=='none'
          ? '&allow_write='+(_tdkQ('tdkAllowW').checked?'1':'0') : '')+
        '&poll='+(_tdkQ('tdkPoll').checked?'1':'0')+
        '&poll_s='+encodeURIComponent(_tdkQ('tdkPollSec').value)+
        '&csv='+(_tdkQ('tdkCsvOn').checked?'1':'0')+
        '&csv_every='+encodeURIComponent(_tdkQ('tdkCsvEvery').value)+
        '&format='+encodeURIComponent(_tdkQ('tdkFmt').value)+
        tdkProfileBody()+
        '&addr='+encodeURIComponent(_tdkQ('tdkAddr').value)+
        '&kwh_price='+encodeURIComponent(_tdkQ('tdkPrice').value)+
        '&inject='+(_tdkQ('tdkInject').checked?'1':'0')+
        '&limits_enabled='+(_tdkQ('tdkLimOn').checked?'1':'0')+
        '&limit_v_min='+encodeURIComponent(_tdkQ('tdkLimVMin').value)+
        '&limit_v_max='+encodeURIComponent(_tdkQ('tdkLimVMax').value)+
        '&limit_i_max='+encodeURIComponent(_tdkQ('tdkLimIMax').value)+
        '&auto_map='+(_tdkQ('tdkAuto').checked?'1':'0');}

function tdkSaveAll(){
  var b=tdkAllBody();
  var msg=_tdkQ('tdkSaveAllMsg');
  _tdkPost('/api/tdk-lambda-config',b).then(function(d){
    if(!d.success){_tdkFail(d);if(msg)msg.textContent=_tdkT('tdkSaveAllFail','save failed');return;}
    if(msg)msg.textContent=_tdkT('tdkSaveAllOk','configuration saved');
    if(window.customAlert)window.customAlert('\u2705 '+_tdkT('tdkSaveAllOk','configuration saved'));
    tdkLoadCfg();tdkApplyGuard();tdkStatus();
  });
}

function tdkSaveCfg(){
  var b='poll='+(_tdkQ('tdkPoll').checked?'1':'0')+
        '&poll_s='+encodeURIComponent(_tdkQ('tdkPollSec').value)+
        '&csv_every='+encodeURIComponent(_tdkQ('tdkCsvEvery').value)+
        '&csv='+(_tdkQ('tdkCsvOn').checked?'1':'0')+
        '&format='+encodeURIComponent(_tdkQ('tdkFmt').value);
  _tdkPost('/api/tdk-lambda-config',b).then(function(d){
    if(!d.success){_tdkFail(d);}
    tdkStatus();
  });
}

function tdkProfileBody(){
  return 'mode='+encodeURIComponent(_tdkQ('tdkMode2').value)+
         '&cmd_v='+encodeURIComponent(_tdkQ('tdkCmdV').value)+
         '&cmd_i='+encodeURIComponent(_tdkQ('tdkCmdI').value)+
         '&cmd_state='+encodeURIComponent(_tdkQ('tdkCmdSt').value)+
         '&map='+encodeURIComponent(_tdkQ('tdkMap').value)+
         '&scale_v='+encodeURIComponent(_tdkQ('tdkSv').value)+
         '&scale_i='+encodeURIComponent(_tdkQ('tdkSi').value)+
         '&off_v='+encodeURIComponent(_tdkQ('tdkOv').value)+
         '&off_i='+encodeURIComponent(_tdkQ('tdkOi').value)+
         '&rate_v='+encodeURIComponent(_tdkQ('tdkRateV').value)+
         '&rate_i='+encodeURIComponent(_tdkQ('tdkRateI').value);
}

function tdkSaveProfile(){
  _tdkPost('/api/tdk-lambda-config',tdkProfileBody()).then(function(d){
    _tdkQ('tdkProfMsg').textContent=d.success?'profile saved.':'failed.';
    tdkStatus();
  });
}

function tdkAdoptDetected(){
  fetch('/api/tdk-lambda-status',{cache:'no-store'}).then(function(r){return r.json();}).then(function(d){
    var st=d.status||{};
    if(!st.mapUsed){_tdkQ('tdkProfMsg').textContent='nothing detected yet.';return;}
    _tdkQ('tdkMap').value=st.mapUsed;
    _tdkQ('tdkSv').value=st.scaleVUsed;
    _tdkQ('tdkSi').value=st.scaleIUsed;
    tdkSaveProfile();
    _tdkQ('tdkProfMsg').textContent='detected profile saved: '+st.mapUsed;
  });
}

function tdkPreset(which){
  if(which==='split'){
    _tdkQ('tdkMode2').value='split';
    _tdkQ('tdkCmdV').value='MV?';
  } else {
    _tdkQ('tdkMode2').value='dvc';
    _tdkQ('tdkCmdV').value='DVC?';
  }
  _tdkQ('tdkCmdI').value='MC?';
  _tdkQ('tdkCmdSt').value='MODE?';
  _tdkQ('tdkMap').value='0,1,2,3,4,5';
  _tdkQ('tdkSv').value=(which==='mv')?'0.001':'1';
  _tdkQ('tdkSi').value=(which==='mv')?'0.001':'1';
  _tdkQ('tdkOv').value='0';
  _tdkQ('tdkOi').value='0';
  tdkSaveProfile();
}

function tdkLoadCatalog(){
  fetch('/api/tdk-lambda-commands',{cache:'no-store'}).then(function(r){return r.json();}).then(function(d){
    _tdkCat=d.commands||[];
    tdkRenderCatalog();
    tdkRenderCatSel();
  }).catch(function(){});
}

function tdkCatPick(){
  var sel=_tdkQ('tdkCatSel');
  if(!sel||!sel.value){return {cmd:'',usage:''};}
  var p=sel.value.split('|');
  return {cmd:p[0]||'',usage:p[1]||p[0]||''};
}
function tdkCatLoad(){
  var p=tdkCatPick();
  if(!p.cmd){return;}
  tdkUse(p.usage||p.cmd);
}
/* The two lines under the menu: what we sent, what came back. `null` leaves a
   line untouched (the log poll only knows the RX side). */
function _tdkLines(tx,rx){
  var a=_tdkQ('tdkCatSentLine'), b=_tdkQ('tdkCatReplyLine');
  if(a&&tx!==null&&tx!==undefined){a.textContent='TX> '+tx;}
  if(b&&rx!==null&&rx!==undefined){b.textContent='RX  '+rx;}
}
function tdkCatSend(){
  var p=tdkCatPick(), msg=_tdkQ('tdkCatSendMsg');
  if(!p.cmd){return;}
  if(p.cmd.charAt(p.cmd.length-1)!=='?'){
    /* A setpoint mnemonic alone is not a command (PV needs a value): load it
       into the console instead of firing something at the supply. */
    tdkUse(p.usage||p.cmd);
    if(msg){msg.textContent=_tdkT('tdkCatNeedsValue','Needs a value: edit it in the Console and press Send there.');}
    return;
  }
  _tdkLines(p.cmd,'waiting\u2026');
  tdkQuick(p.cmd);
  if(msg){msg.textContent=_tdkT('tdkCatSent','Sent \u2014 the reply appears below.');}
}
function tdkRenderCatSel(){
  var sel=_tdkQ('tdkCatSel');
  if(!sel||sel.options.length){return;}      /* built once */
  var out='';
  for(var i=0;i<_tdkCat.length;i++){
    var c=_tdkCat[i];
    /* Read-only module: the menu offers queries only (a setpoint would be a
       write). The full catalogue stays below as documentation. */
    if(c.cmd.charAt(c.cmd.length-1)!=='?'){continue;}
    out+='<option value="'+_tdkEsc(c.cmd)+'|'+_tdkEsc(c.usage)+'">'+
         _tdkEsc(c.cmd)+' \u2014 '+_tdkEsc(c.desc)+'</option>';
  }
  sel.innerHTML=out;
}

function tdkRenderCatalog(){
  var q=(_tdkQ('tdkSearch').value||'').toLowerCase();
  var tb=_tdkQ('tdkCat'),out='';
  var rowTitle=_tdkEsc(_tdkT('tdkTipCatRow','Load this command into the console'));
  for(var i=0;i<_tdkCat.length;i++){
    var c=_tdkCat[i];
    var hay=(c.cmd+' '+c.group+' '+c.desc+' '+c.usage+' '+(c.notes||'')).toLowerCase();
    if(q&&hay.indexOf(q)<0){continue;}
    /* The row IS the action: no per-row button (and no sideways scroll). */
    out+='<tr onclick="tdkUse(\''+_tdkEsc(c.usage)+'\')" title="'+rowTitle+'" data-i18n-title="tdkTipCatRow">'+
         '<td><b>'+_tdkEsc(c.cmd)+'</b></td><td>'+_tdkEsc(c.group)+'</td><td><code>'+_tdkEsc(c.usage)+
         '</code></td><td>'+_tdkEsc(c.desc)+'</td><td><code>'+_tdkEsc(c.reply)+'</code></td><td class="tdk-note">'+
         _tdkEsc(c.notes||'')+'</td></tr>';
  }
  tb.innerHTML=out||'<tr><td colspan="6" class="tdk-note">no matches</td></tr>';
}

function tdkUse(u){
  _tdkQ('tdkCmd').value=u;
  tdkShowTab('console');
  try { _tdkQ('tdkCmd').focus(); } catch (e) {}
}

tdkStatus();tdkLog();tdkLoadCfg();tdkLoadCatalog();tdkLoadTrend();tdkProgInit();
setInterval(tdkStatus,5000);
setInterval(tdkLog,3000);
/* The chart follows the poll cadence (5..60 s), not a fixed 30 s: with a 10 s
   poll the trend used to lag three samples behind. One re-arm only. */
function _tdkArmTrend(ms){
  var want=Math.max(60000,Math.min(300000,ms||60000));   /* never below the 1 min floor */
  if(_tdkTrendTimer&&_tdkTrendTimer.ms===want){return;}
  if(_tdkTrendTimer){clearInterval(_tdkTrendTimer.id);}
  _tdkTrendTimer={id:setInterval(tdkLoadTrend,want),ms:want};
}
_tdkArmTrend(30000);
document.addEventListener('visibilitychange',function(){
  if(!document.hidden){tdkStatus();tdkLog();tdkLoadTrend();}
});


/* ---- Program tab --------------------------------------------------------- */
/* Every numeric value is changed with the -/+ buttons only (the fields are
   readonly): the arrow step comes from the column selectors, and the server
   validates the whole program again against the unit rating. */
var _tdkProg = null;        /* saved program (canonical, from /api/tdk-program) */
var _tdkProgView = null;    /* status.program: run state/progress */
var _tdkProgAt = 0;         /* Date.now() of the last status read */
var _tdkProgRateV = 600, _tdkProgRateI = 1.3;

var _tdkProgTemplates = {
  ramp: { name:'Ramp test', tick:2, repeat:1, outOff:true,
    limits:{ vmax:20, imax:0.5, pmax:20, whmax:5 },
    steps:[ {v:0,i:0.1,ramp:0,hold:5,until:0,until_val:0,stable:0},
            {v:10,i:0.1,ramp:20,hold:10,until:0,until_val:0,stable:0},
            {v:0,i:0.1,ramp:20,hold:5,until:0,until_val:0,stable:0} ] },
  cccv: { name:'CC-CV charge', tick:2, repeat:1, outOff:true,
    limits:{ vmax:15, imax:1, pmax:15, whmax:20 },
    steps:[ {v:0,i:0.5,ramp:5,hold:5,until:0,until_val:0,stable:0},
            {v:13.8,i:0.5,ramp:30,hold:0,until:1,until_val:0.05,stable:20},
            {v:13.8,i:0.05,ramp:10,hold:30,until:0,until_val:0,stable:0} ] },
  burn: { name:'Burn-in', tick:5, repeat:1, outOff:true,
    limits:{ vmax:15, imax:0.5, pmax:10, whmax:50 },
    steps:[ {v:0,i:0.5,ramp:10,hold:5,until:0,until_val:0,stable:0},
            {v:12,i:0.5,ramp:20,hold:600,until:0,until_val:0,stable:0} ] },
  cycle: { name:'Charge / discharge', tick:2, repeat:3, outOff:true,
    limits:{ vmax:15, imax:1, pmax:15, whmax:40 },
    steps:[ {v:14,i:0.5,ramp:10,hold:60,until:0,until_val:0,stable:0},
            {v:0,i:0.5,ramp:10,hold:30,until:0,until_val:0,stable:0} ] }
};

function _tdkNum(id){var e=document.getElementById(id);return e?(parseFloat(e.value)||0):0;}
function _tdkSetVal(id,v,dec){var e=document.getElementById(id);if(e){var n=Number(v);if(!isFinite(n))n=0;e.value=n.toFixed(dec===undefined?2:dec);}}

function tdkNudge(id,dir){
  var el=document.getElementById(id); if(!el) return;
  var dec=parseInt(el.getAttribute('data-dec')||'0',10);
  var min=parseFloat(el.getAttribute('data-min')||'0');
  var max=parseFloat(el.getAttribute('data-max')||'9999');
  var step=parseFloat(el.getAttribute('data-step')||'1');
  var kind=el.getAttribute('data-kind');
  if(kind){var sel=document.getElementById(kind);if(sel){step=parseFloat(sel.value)||step;}}
  var v=parseFloat(el.value)||0;
  v=Math.round((v+dir*step)*Math.pow(10,dec))/Math.pow(10,dec);
  if(v<min)v=min; if(v>max)v=max;
  el.value=v.toFixed(dec);
  tdkProgSync();
}

function _tdkStepper(id,min,max,dec,kind,step){
  var d=(step!==undefined)?(" data-step='"+step+"'"):(" data-kind='"+kind+"'");
  return "<span class='tdk-step'>"+
    "<button type='button' class='btn' data-i18n-title='tdkTipNudgeDown' onclick=\"tdkNudge('"+id+"',-1)\" title='-'>\u2212</button>"+
    "<input id='"+id+"' readonly title='value - use the - and + buttons' "+d+" data-min='"+min+"' data-max='"+max+"' data-dec='"+dec+"' value='0'>"+
    "<button type='button' class='btn' data-i18n-title='tdkTipNudgeUp' onclick=\"tdkNudge('"+id+"',1)\" title='+'>+</button></span>";
}

function _tdkUntilOpts(sel){
  var o=[[0,'none'],[1,'I below'],[2,'V above'],[3,'V below'],[4,'I above']],h='';
  for(var i=0;i<o.length;i++){h+="<option value='"+o[i][0]+"'"+(o[i][0]===sel?" selected":"")+">"+o[i][1]+"</option>";}
  return h;
}

function _tdkProgRow(i,st){
  return "<tr>"+
    "<td>"+(i+1)+"</td>"+
    "<td>"+_tdkStepper('pgv'+i,0,_tdkProgRateV,2,'pgStepV')+"</td>"+
    "<td>"+_tdkStepper('pgi'+i,0,_tdkProgRateI,3,'pgStepI')+"</td>"+
    "<td>"+_tdkStepper('pgr'+i,0,3600,0,'pgStepT')+"</td>"+
    "<td>"+_tdkStepper('pgh'+i,0,86400,0,'pgStepT')+"</td>"+
    "<td><select id='pgun"+i+"' onchange='tdkProgSync()' title='End condition'>"+_tdkUntilOpts(st.until||0)+"</select></td>"+
    "<td>"+_tdkStepper('pgu'+i,0,_tdkProgRateV,2,'pgStepV')+"</td>"+
    "<td>"+_tdkStepper('pgs'+i,0,3600,0,'pgStepT')+"</td>"+
    "<td class='tdk-rowbtns'>"+
      "<button type='button' class='btn' data-i18n-title='tdkTipRowUp' onclick='tdkProgMove("+i+",-1)' title='move up'>\u2191</button>"+
      "<button type='button' class='btn' data-i18n-title='tdkTipRowDown' onclick='tdkProgMove("+i+",1)' title='move down'>\u2193</button>"+
      "<button type='button' class='btn' data-i18n-title='tdkTipRowDup' onclick='tdkProgDup("+i+")' title='duplicate'>\u29C9</button>"+
      "<button type='button' class='btn' data-i18n-title='tdkTipRowDel' onclick='tdkProgDel("+i+")' title='remove'>\u2715</button></td>"+
  "</tr>";
}

function _tdkProgReadDom(){
  var p={ name:(_tdkQ('pgName').value||'Program').slice(0,23),
    tick_ms:(parseInt(_tdkQ('pgTick').value,10)||2)*1000,
    repeat:parseInt(_tdkQ('pgRepeat').value,10)||1,
    out_off_end:_tdkQ('pgOutOff').checked,
    limits:{vmax:_tdkNum('pgLimV'),imax:_tdkNum('pgLimI'),pmax:_tdkNum('pgLimP'),whmax:_tdkNum('pgLimW')},
    steps:[] };
  var body=_tdkQ('pgBody');
  for(var i=0;i<body.children.length;i++){
    p.steps.push({v:_tdkNum('pgv'+i),i:_tdkNum('pgi'+i),ramp:Math.round(_tdkNum('pgr'+i)),
      hold:Math.round(_tdkNum('pgh'+i)),until:parseInt((document.getElementById('pgun'+i)||{}).value||'0',10),
      until_val:_tdkNum('pgu'+i),stable:Math.round(_tdkNum('pgs'+i))});
  }
  return p;
}

function _tdkProgPaint(p){
  _tdkQ('pgName').value=p.name||'Program';
  _tdkQ('pgTick').value=String(Math.round((p.tick_ms||2000)/1000));
  _tdkQ('pgRepeat').value=String(p.repeat||1);
  _tdkQ('pgOutOff').checked=(p.out_off_end!==false);
  var lim=p.limits||{};
  _tdkSetVal('pgLimV',Math.min(lim.vmax||0,_tdkProgRateV),0);
  _tdkSetVal('pgLimI',Math.min(lim.imax||0,_tdkProgRateI),2);
  _tdkSetVal('pgLimP',lim.pmax||0,0);
  _tdkSetVal('pgLimW',lim.whmax||0,0);
  var h='';
  for(var i=0;i<(p.steps||[]).length;i++){h+=_tdkProgRow(i,p.steps[i]);}
  _tdkQ('pgBody').innerHTML=h;
  for(var i=0;i<(p.steps||[]).length;i++){
    var st=p.steps[i];
    _tdkSetVal('pgv'+i,Math.min(st.v,_tdkProgRateV),2);
    _tdkSetVal('pgi'+i,Math.min(st.i,_tdkProgRateI),3);
    _tdkSetVal('pgr'+i,st.ramp,0);
    _tdkSetVal('pgh'+i,st.hold,0);
    _tdkSetVal('pgu'+i,(st.until_val!==undefined?st.until_val:(st.uv!==undefined?st.uv:0)),2);
    _tdkSetVal('pgs'+i,st.stable,0);
    var u=document.getElementById('pgun'+i); if(u)u.value=String(st.until||0);
  }
  tdkProgSync();
}

function tdkProgSync(){
  var body=_tdkQ('pgBody'); if(!body) return;
  var total=0, minTotal=0;
  for(var i=0;i<body.children.length;i++){
    var u=document.getElementById('pgun'+i);
    var thr=document.getElementById('pgu'+i);
    var st=document.getElementById('pgs'+i);
    var until=u?parseInt(u.value,10)||0:0;
    if(thr){
      thr.disabled=(until===0);
      thr.setAttribute('data-kind',(until===1||until===4)?'pgStepI':'pgStepV');
      thr.setAttribute('data-dec',(until===1||until===4)?'3':'2');
      thr.setAttribute('data-max',(until===1||until===4)?_tdkProgRateI:_tdkProgRateV);
      if(until===0)thr.value=Number(0).toFixed(parseInt(thr.getAttribute('data-dec'),10));
    }
    if(st){st.disabled=(until===0); if(until===0)st.value='0';}
    var r=_tdkNum('pgr'+i), h=_tdkNum('pgh'+i);
    minTotal+=r+h;
  }
  total=minTotal*(parseInt(_tdkQ('pgRepeat').value,10)||1);
  _tdkQ('pgDur').textContent=_tdkT('tdkProgEst','minimum')+' '+_tdkDur(minTotal*1000)+
    ((parseInt(_tdkQ('pgRepeat').value,10)||1)>1?(' \u00B7 '+_tdkT('tdkProgTotal','total')+' '+_tdkDur(total*1000)):'');
  tdkProgTimeline();
  var msg=_tdkQ('pgMsg'); if(msg)msg.textContent='';
}

function tdkProgTimeline(){
  var p=_tdkProgReadDom(), h='';
  var cur=0;
  if(_tdkProgView&&_tdkProgView.state==='running')cur=(_tdkProgView.step||1)-1;
  for(var i=0;i<p.steps.length;i++){
    var st=p.steps[i], sec=Math.max(1,(st.ramp||0)+(st.hold||0));
    var cls='blk'+(i===cur?' cur':'')+((st.ramp||0)>0?' ramp':'');
    h+="<div class='"+cls+"' style='flex-grow:"+sec+"' title='step "+(i+1)+": "+st.v.toFixed(1)+" V / "+st.i.toFixed(2)+" A'>"+
       "<b>"+(i+1)+"</b> "+st.v.toFixed(1)+"V "+st.i.toFixed(2)+"A<br>"+(st.ramp||0)+"s\u2192"+(st.hold||0)+"s</div>";
  }
  _tdkQ('pgTimeline').innerHTML=h||'<span class="tdk-note">no steps</span>';
}

function tdkProgAdd(){
  var p=_tdkProgReadDom();
  if(p.steps.length>=12){tdkProgMsg(_tdkT('tdkProgMax','12 steps maximum'),true);return;}
  var last=p.steps[p.steps.length-1]||{v:0,i:0.1};
  p.steps.push({v:last.v,i:last.i,ramp:5,hold:10,until:0,until_val:0,stable:0});
  _tdkProgPaint(p);
}
function tdkProgDel(i){
  var p=_tdkProgReadDom();
  if(p.steps.length<=1){tdkProgMsg(_tdkT('tdkProgOne','keep at least one step'),true);return;}
  p.steps.splice(i,1); _tdkProgPaint(p);
}
function tdkProgDup(i){
  var p=_tdkProgReadDom();
  if(p.steps.length>=12){tdkProgMsg(_tdkT('tdkProgMax','12 steps maximum'),true);return;}
  p.steps.splice(i+1,0,JSON.parse(JSON.stringify(p.steps[i]))); _tdkProgPaint(p);
}
function tdkProgMove(i,d){
  var p=_tdkProgReadDom(), j=i+d;
  if(j<0||j>=p.steps.length)return;
  var t=p.steps[i]; p.steps[i]=p.steps[j]; p.steps[j]=t; _tdkProgPaint(p);
}

function tdkProgMsg(text,bad){
  var m=_tdkQ('pgMsg'); if(!m)return;
  m.textContent=text||'';
  m.style.color=bad?'#f87171':'#4ade80';
}

function tdkProgLocalCheck(p){
  if(!p.steps.length)return _tdkT('tdkProgNoSteps','add at least one step');
  if(!(p.limits.vmax>0)||p.limits.vmax>_tdkProgRateV)return _tdkT('tdkProgBadVmax','V max must be within the unit rating');
  if(!(p.limits.imax>0)||p.limits.imax>_tdkProgRateI)return _tdkT('tdkProgBadImax','I max must be within the unit rating');
  if(!(p.limits.pmax>0)||p.limits.pmax>_tdkProgRateV*_tdkProgRateI)return _tdkT('tdkProgBadPmax','P max must be within the unit rating');
  var dur=0;
  for(var i=0;i<p.steps.length;i++){
    var st=p.steps[i];
    if(st.v>p.limits.vmax)return _tdkT('tdkProgStepV','a step V is above V max');
    if(st.i>p.limits.imax)return _tdkT('tdkProgStepI','a step A is above I max');
    dur+=st.ramp+st.hold;
  }
  if(dur<=0)return _tdkT('tdkProgNoDur','the program has no duration');
  return '';
}

function tdkProgSave(silent){
  var p=_tdkProgReadDom();
  var err=tdkProgLocalCheck(p);
  if(err){tdkProgMsg(err,true);return Promise.resolve(false);}
  return fetch('/api/tdk-program',{method:'POST',headers:{'Content-Type':'application/json'},
      body:JSON.stringify({program:p})})
    .then(function(r){return r.json();})
    .then(function(d){
      if(!d.success){tdkProgMsg(d.message||'save failed',true);return false;}
      _tdkProg=p;
      if(!silent)tdkProgMsg(_tdkT('tdkProgSaved','program saved'),false);
      return true;
    })
    .catch(function(){tdkProgMsg(_tdkT('tdkProgNet','network error'),true);return false;});
}

function tdkProgRun(){
  var p=_tdkProgReadDom();
  var err=tdkProgLocalCheck(p);
  if(err){tdkProgMsg(err,true);return;}
  var secs=0; for(var i=0;i<p.steps.length;i++)secs+=(p.steps[i].ramp+p.steps[i].hold);
  secs*=p.repeat||1;
  var msg=_tdkT('tdkProgConfirm','Start this program?')+'\n\n'+
    p.name+'\n'+(p.repeat||1)+' x '+p.steps.length+' '+_tdkT('tdkProgSteps','steps')+
    ' \u00B7 '+_tdkDur(secs*1000)+'\n'+
    _tdkT('tdkProgLimitsShort','limits')+': '+p.limits.vmax+' V / '+p.limits.imax+' A / '+p.limits.pmax+' W'+
    ((p.limits.whmax>0)?(' / '+p.limits.whmax+' Wh'):'')+'\n'+
    (p.out_off_end?(_tdkT('tdkProgOutOffYes','output off at the end')):(_tdkT('tdkProgOutOffNo','output stays on at the end')));
  var go=function(){
    tdkProgSave(true).then(function(ok){
      if(!ok)return;
      fetch('/api/tdk-program-start',{method:'POST'}).then(function(r){return r.json();}).then(function(d){
        if(!d.success){tdkProgMsg(d.message||'start refused',true);return;}
        tdkProgMsg(_tdkT('tdkProgStarted','program started'),false);
        tdkStatus();
      }).catch(function(){tdkProgMsg(_tdkT('tdkProgNet','network error'),true);});
    });
  };
  if(window.customConfirm){window.customConfirm(msg,function(ok){if(ok)go();});}else{if(window.confirm(msg))go();}
}

function tdkProgStop(){
  fetch('/api/tdk-program-stop',{method:'POST'}).then(function(r){return r.json();}).then(function(d){
    if(!d.success){tdkProgMsg(d.message||'stop failed',true);return;}
    tdkProgMsg(_tdkT('tdkProgStopped','stop requested'),false);
    tdkStatus();
  }).catch(function(){tdkProgMsg(_tdkT('tdkProgNet','network error'),true);});
}

function tdkProgTemplate(){
  var k=_tdkQ('pgTpl').value; if(!k)return;
  var t=_tdkProgTemplates[k]; if(!t)return;
  var p=JSON.parse(JSON.stringify(t));
  p.limits.vmax=Math.min(p.limits.vmax||0,_tdkProgRateV);
  p.limits.imax=Math.min(p.limits.imax||0,_tdkProgRateI);
  p.limits.pmax=Math.min(p.limits.pmax||0,Math.max(1,p.limits.vmax*p.limits.imax));
  for(var i=0;i<p.steps.length;i++){
    p.steps[i].v=Math.min(p.steps[i].v,p.limits.vmax);
    p.steps[i].i=Math.min(p.steps[i].i,p.limits.imax);
  }
  _tdkProgPaint(p);
  tdkProgMsg(_tdkT('tdkProgTplApplied','template loaded - review and Save'),false);
  _tdkQ('pgTpl').value='';
}

function tdkProgStatus(p){
  if(!p)return;
  var prevState=_tdkProgView?_tdkProgView.state:'';
  var prevStep=_tdkProgView?_tdkProgView.step:0;
  _tdkProgView=p; _tdkProgAt=Date.now();
  var running=(p.state==='running');
  _tdkQ('pgStop').disabled=!running;
  _tdkQ('pgRun').disabled=running;
  var st=_tdkQ('pgState');
  st.textContent=p.state||'idle';
  st.className='tdk-badge '+(p.state==='running'?'ok':(p.state==='aborted'?'err':(p.state==='done'?'warn':'')));
  _tdkQ('pgStepInfo').textContent=(p.state==='idle'?'step --/--':('step '+(p.step||0)+'/'+(p.steps||0)+
    ((p.repeats||1)>1?(' \u00B7 repeat '+(p.repeat||1)+'/'+p.repeats):'')));
  _tdkQ('pgTime').textContent=_tdkDur(p.runMs||0)+((p.totalMs||0)>0?(' / ~'+_tdkDur(p.totalMs)):'');
  _tdkQ('pgTargets').textContent=(running?('target '+(p.targetV||0).toFixed(2)+' V / '+(p.targetI||0).toFixed(3)+' A'):'target -- / --');
  _tdkQ('pgEnergy').textContent=(p.energyWh||0).toFixed(3)+' Wh'+(p.reason?(' \u00B7 '+p.reason):'');
  var pct=(p.totalMs>0)?Math.min(100,100*(p.runMs||0)/p.totalMs):0;
  if(running&&p.stepMs>0){
    var stp=(_tdkProg&&_tdkProg.steps&&_tdkProg.steps[(p.step||1)-1])? _tdkProg.steps[(p.step||1)-1]:null;
    if(stp&&(stp.ramp+stp.hold)>0){pct=Math.min(100,100*p.stepMs/((stp.ramp+stp.hold)*1000));}
  }
  _tdkQ('pgBar').style.width=pct.toFixed(1)+'%';
  if(prevState!==p.state||prevStep!==p.step){_tdkTrendSig='';tdkProgTimeline();}
}

function tdkProgInit(){
  fetch('/api/tdk-lambda-config',{cache:'no-store'}).then(function(r){return r.json();}).then(function(d){
    if(d.success){
      _tdkProgRateV=Number(d.rate_v)||600;
      _tdkProgRateI=Number(d.rate_i)||1.3;
      var lv=document.getElementById('pgLimV'),li=document.getElementById('pgLimI');
      if(lv)lv.setAttribute('data-max',_tdkProgRateV);
      if(li)li.setAttribute('data-max',_tdkProgRateI);
    }
  }).catch(function(){});
  fetch('/api/tdk-program',{cache:'no-store'}).then(function(r){return r.json();}).then(function(d){
    if(d.success&&d.program){
      _tdkProg=d.program;
      _tdkProgPaint(d.program);
    }else{
      var t=JSON.parse(JSON.stringify(_tdkProgTemplates.ramp));
      t.limits.vmax=Math.min(t.limits.vmax,_tdkProgRateV);
      t.limits.imax=Math.min(t.limits.imax,_tdkProgRateI);
      _tdkProgPaint(t);
    }
  }).catch(function(){});
}

/* Programmed target at `elapsedMs` into a run, for the dashed chart lines.
   Condition steps cannot be timed in advance: their minimum time is used, so
   the dashed line can drift after one — the live target lines stay exact. */
function _tdkProgTargetAt(elapsedMs){
  if(!_tdkProg||!_tdkProg.steps||!_tdkProg.steps.length)return null;
  if(elapsedMs<0)return null;
  var steps=_tdkProg.steps, cycle=0, i;
  for(i=0;i<steps.length;i++)cycle+=((steps[i].ramp||0)+(steps[i].hold||0))*1000;
  if(cycle<=0)return null;
  var e=elapsedMs%cycle, fromV=0, fromI=0;
  for(i=0;i<steps.length;i++){
    var st=steps[i], dur=((st.ramp||0)+(st.hold||0))*1000;
    if(e<dur){
      var f=(st.ramp>0)?Math.min(1,(e/1000)/st.ramp):1;
      return {v:fromV+(st.v-fromV)*f, i:fromI+(st.i-fromI)*f};
    }
    e-=dur; fromV=st.v; fromI=st.i;
  }
  var last=steps[steps.length-1];
  return {v:last.v,i:last.i};
}

/* ---- tabs (same organisation as /access) ---------------------------------- */
var TDK_TABS = [
  { key:'live',     label:'Live',     labelKey:'tdkTabLive',     tip:'Status, live readings and the trend chart',        tipKey:'tdkTipTabLive' },
  { key:'program',  label:'Program',  labelKey:'tdkTabProgram',  tip:'Voltage/current against time: steps, ramps and limits', tipKey:'tdkTipTabProgram' },
  { key:'console',  label:'Console',  labelKey:'tdkTabConsole',  tip:'Send SCPI commands and read the replies',          tipKey:'tdkTipTabConsole' },
  { key:'csv',      label:'CSV',      labelKey:'tdkTabCsv',      tip:'CSV logging: settings, flush and download',        tipKey:'tdkTipTabCsv' },
  { key:'profile',  label:'Setup',    labelKey:'tdkTabProfile',  tip:'Model family and how the reply is parsed',         tipKey:'tdkTipTabProfile' },
  { key:'commands', label:'Commands', labelKey:'tdkTabCommands', tip:'Catalogue of Genesys commands',                    tipKey:'tdkTipTabCommands' }
];

function tdkSwitchTab(btns, panels, idx){
  for (var i = 0; i < btns.length; i++) btns[i].classList.toggle('active', i === idx);
  for (var i = 0; i < panels.length; i++) panels[i].classList.toggle('active', i === idx);
  try { localStorage.setItem('tdk_tab', String(idx)); } catch (e) {}
}

/* Switch to a tab by key (used by the catalogue "use" button). */
function tdkShowTab(key){
  var bar = _tdkQ('tdkTabBar');
  var panels = document.querySelectorAll('.tdk-panel[data-tab]');
  if (!bar || !panels.length) return;
  var btns = bar.querySelectorAll('.tdk-tab-btn');
  for (var i = 0; i < panels.length; i++) {
    if (panels[i].getAttribute('data-tab') === key) { tdkSwitchTab(btns, panels, i); return; }
  }
}

function tdkInitTabs(){
  var bar = _tdkQ('tdkTabBar');
  if (!bar) return;
  if (bar.children.length) return;   /* already built: never duplicate the bar */
  var panels = document.querySelectorAll('.tdk-panel[data-tab]');
  if (!panels.length) return;
  var btns = [];
  var defaultIdx = 0;
  for (var i = 0; i < panels.length; i++) {
    var key = panels[i].getAttribute('data-tab');
    if (panels[i].hasAttribute('data-tab-default')) defaultIdx = i;
    var t = { label:key, labelKey:'', tip:'', tipKey:'' };
    for (var j = 0; j < TDK_TABS.length; j++) {
      if (TDK_TABS[j].key === key) { t = TDK_TABS[j]; break; }
    }
    var b = document.createElement('button');
    b.type = 'button';
    b.className = 'tdk-tab-btn';
    /* label + tooltip: the attribute keeps them translatable, the value gives
       something readable before /api/lang answers. */
    if (t.labelKey) b.setAttribute('data-i18n', t.labelKey);
    if (t.tipKey) b.setAttribute('data-i18n-title', t.tipKey);
    b.textContent = (window._t && t.labelKey) ? window._t(t.labelKey, t.label) : t.label;
    b.title = (window._t && t.tipKey) ? window._t(t.tipKey, t.tip) : t.tip;
    (function(ix){ b.onclick = function(){ tdkSwitchTab(btns, panels, ix); }; })(i);
    btns.push(b);
    bar.appendChild(b);
  }
  try {
    var saved = parseInt(localStorage.getItem('tdk_tab'), 10);
    if (!isNaN(saved) && saved >= 0 && saved < panels.length) defaultIdx = saved;
  } catch (e) {}
  tdkSwitchTab(btns, panels, defaultIdx);
}

tdkInitTabs();
</script>
</div>
</div>
)rawliteral";
