#pragma once
// page_net_sniffer_asset.h
// PROGMEM HTML fragment for the /net-sniffer page (status/values + CSV/match config).
// Does NOT include DOCTYPE/html/head/body — the shell renderer adds those.
// No raw payload or credentials; config changes only via /api/net-sniffer/config.

#include "../../feature_flags.h"

static const char PAGE_NET_SNIFFER[] PROGMEM = R"HTML(<main class='page net-sniffer'><div class='wrap'>
<style>
.net-sniffer .section-box{margin:18px 0 0 0;padding:16px;background:#0f172a;border:2px solid #1e40af;border-radius:8px}
.net-sniffer .section-title{margin:0 0 12px 0;font-size:18px;color:#60a5fa}
.net-sniffer .hint{margin:0 0 12px 0;font-size:13px;color:#94a3b8;line-height:1.5}
.net-sniffer .status-grid{display:grid;grid-template-columns:repeat(auto-fit,minmax(170px,1fr));gap:8px}
.net-sniffer .status-item{background:#1e293b;border:1px solid #334155;border-radius:6px;padding:8px 10px;font-size:13px;color:#e2e8f0;min-width:0;overflow-wrap:anywhere}
.net-sniffer .status-label{display:block;font-size:12px;color:#94a3b8;margin-bottom:2px;overflow-wrap:anywhere}
.net-sniffer .status-value{font-family:monospace;color:#f8fafc;word-break:break-word;overflow-wrap:anywhere}
.net-sniffer .toolbar{display:flex;flex-wrap:wrap;gap:8px;align-items:center;margin-bottom:12px}
.net-sniffer .toolbar label{font-size:13px;color:#cbd5e1}
.net-sniffer .table-wrap{overflow-x:auto;border:1px solid #334155;border-radius:6px;padding:8px}
.net-sniffer table{width:100%;min-width:980px;border-collapse:collapse;font-size:12px}
.net-sniffer th,.net-sniffer td{padding:7px 8px;border-bottom:1px solid #1e293b;text-align:left;vertical-align:top}
.net-sniffer th{background:#1e293b;color:#cbd5e1;font-weight:600;white-space:nowrap}
.net-sniffer td{color:#e2e8f0}
.net-sniffer .mono{font-family:monospace}
.net-sniffer .badge{display:inline-block;padding:1px 6px;border-radius:999px;font-size:11px;font-weight:700}
.net-sniffer .q-ok{background:#065f46;color:#d1fae5}
.net-sniffer .q-partial{background:#78350f;color:#fde68a}
.net-sniffer .q-desync{background:#7f1d1d;color:#fecaca}
.net-sniffer .pager{display:flex;align-items:center;flex-wrap:wrap;gap:8px;margin-top:10px;font-size:13px;color:#cbd5e1}
.net-sniffer .msg{margin-left:4px;font-size:12px;color:#fde68a}
/* tabs and compact buttons — same look as /tdk-lambda (core.css styles every
   button as a full-width pill with !important; re-declare with same weight) */
.net-sniffer .sniffer-tabs{display:flex;flex-wrap:wrap;gap:6px;margin:14px 0 0 0}
.net-sniffer .sniffer-tab{flex:1 1 0;min-width:0;width:auto;max-width:none;margin:0;border:2px solid #1e40af;border-radius:8px;background:#0f172a;color:#93c5fd;padding:8px 10px;font-size:13px;cursor:pointer;transition:all .2s ease;text-align:center;white-space:nowrap}
.net-sniffer .sniffer-tab.active{background:#1d4ed8;color:#fff;border-color:#3b82f6;box-shadow:0 0 0 1px rgba(96,165,250,.35) inset}
.net-sniffer button{width:auto;max-width:none;margin:0;padding:3px 10px!important;min-height:26px!important;border-radius:8px!important;display:inline-block;font-size:12px!important;line-height:1.15}
.net-sniffer .sniffer-tab{padding:6px 10px!important;min-height:28px!important;border-radius:8px!important;font-size:13px!important}
.net-sniffer .rules-table .btn,.net-sniffer .rules-table button{padding:3px 8px!important;min-height:22px!important;border-radius:6px!important;font-size:12px!important}
@media(max-width:480px){.net-sniffer .sniffer-tab{min-width:72px;padding:5px 6px!important;font-size:12px!important;min-height:26px!important}}
.net-sniffer button:disabled{opacity:.5;cursor:not-allowed}
.net-sniffer .sniffer-panel{display:none}
.net-sniffer .sniffer-panel.active{display:block}
.net-sniffer .check-row{display:flex;align-items:flex-start;gap:8px;margin:8px 0;font-size:13px;color:#e2e8f0;line-height:1.4}
.net-sniffer .check-row input{margin-top:2px}
.net-sniffer .rules-table,.net-sniffer .symbols-table{table-layout:auto!important;width:max-content!important;min-width:0!important;border-collapse:collapse}
.net-sniffer .rules-table th,.net-sniffer .symbols-table th{white-space:nowrap!important;vertical-align:middle!important}
.net-sniffer .rules-table td,.net-sniffer .symbols-table td{vertical-align:middle!important;white-space:nowrap}
.net-sniffer .rules-table input[data-k='db']{min-width:82px}
.net-sniffer .rules-table input[data-k='addr']{min-width:100px}
.net-sniffer .rules-table select[data-k='addr_word']{min-width:96px}
.net-sniffer .symbols-table .sniffer-sym-to-rule,.net-sniffer .symbols-table .sniffer-sym-remove{padding:2px 6px!important;min-height:22px!important;font-size:11px!important;border-radius:6px!important}
.net-sniffer .symbols-table input,.net-sniffer .symbols-table select{box-sizing:border-box;width:100%;min-width:64px;padding:4px 6px !important;font-size:12px !important}
.net-sniffer .symbols-table input[data-k='name']{min-width:140px}
.net-sniffer .symbols-table input[data-k='comment']{min-width:170px}
.net-sniffer .symbols-table td:last-child{white-space:nowrap}
.net-sniffer .rules-table input:disabled,.net-sniffer .rules-table select:disabled{opacity:.45;cursor:not-allowed}
.net-sniffer .rules-table .sniffer-hits{font-family:monospace;font-size:12px;color:#93c5fd;white-space:nowrap}
.net-sniffer .rules-table td:last-child{white-space:nowrap}
.net-sniffer .rules-table .sniffer-move-up,.net-sniffer .rules-table .sniffer-move-down,.net-sniffer .rules-table .sniffer-remove{padding:2px 6px!important;min-height:22px!important;font-size:11px!important;border-radius:6px!important}
.net-sniffer .rules-table input,.net-sniffer .rules-table select{box-sizing:border-box;width:100%;min-width:64px;padding:4px 6px !important;font-size:12px !important}
.net-sniffer .rules-table input[data-k='label']{min-width:110px}
.net-sniffer .rules-table input[data-k='unit']{min-width:64px}
.net-sniffer .rules-table input[data-k='peer']{min-width:120px}
.net-sniffer .rules-table input[data-k='unit_id']{min-width:60px}
.net-sniffer .rules-table select[data-k='area']{min-width:78px}
.net-sniffer .rules-table input[data-k='scale'],.net-sniffer .rules-table input[data-k='bias']{min-width:70px}
</style>
<div class='actions nav-inicio'><a href='/' class='btn' data-i18n='btnHome' title='Go to home page' data-i18n-title='snifferTipHome'>&#127968; Home</a></div>
<h1 data-i18n='snifferPageTitle'>&#128225; Passive Network Sniffer</h1>
<p class='hint' data-i18n='snifferPageDesc'>Passive snapshot of observed network values and CSV logging settings. No raw payload or credentials.</p>
<p class='hint' data-i18n='snifferQuickGuide'>Quick start: 1) Status → Activate sniffer (only one module/Protocols active at a time). 2) Symbols are learned automatically from enabled S7/Modbus/Omron devices with log_daily on, so the daily CSV fills without extra rules. 3) CSV logging → raw/daily files and optional sampling interval. 4) Match rules are only extra selections; Flows/Endpoints identify IPs; Observed values shows the live table.</p>
<div class='sniffer-tabs' role='tablist'>
  <button type='button' class='sniffer-tab active' data-tab='status' onclick='snifferShowTab("status")' title='Capture status and runtime enable/disable' data-i18n-title='snifferTabStatusTip' data-i18n='snifferTabStatus'>Status</button>
  <button type='button' class='sniffer-tab' data-tab='values' onclick='snifferShowTab("values")' title='Observed values table and protocol filter' data-i18n-title='snifferTabValuesTip' data-i18n='snifferTabValues'>Observed values</button>
  <button type='button' class='sniffer-tab' data-tab='logging' onclick='snifferShowTab("logging")' title='CSV logging options' data-i18n-title='snifferTabLoggingTip' data-i18n='snifferTabLogging'>CSV logging</button>
  <button type='button' class='sniffer-tab' data-tab='rules' onclick='snifferShowTab("rules")' title='Line matching rules for the daily CSV' data-i18n-title='snifferTabRulesTip' data-i18n='snifferTabRules'>Match rules</button>
  <button type='button' class='sniffer-tab' data-tab='symbols' onclick='snifferShowTab("symbols")' title='S7, Modbus and Omron symbol dictionary' data-i18n-title='snifferTabSymbolsTip' data-i18n='snifferTabSymbols'>Symbols</button>
  <button type='button' class='sniffer-tab' data-tab='flows' onclick='snifferShowTab("flows")' title='Endpoints (HMI / PLC) and active TCP flows' data-i18n-title='snifferTabFlowsTip' data-i18n='snifferTabFlows'>Flows</button>
</div>

<section id='snifferTabStatus' class='sniffer-panel active'>
<div class='section-box'>
  <h2 class='section-title' data-i18n='snifferStatusTitle'>&#128202; Capture Status</h2>
  <p class='hint' data-i18n='snifferStatusHint'>Shows whether passive capture is ready/working and the destination counters: promiscuous mode, parse version, queue (256 slots), drops, worker frames/bytes/pps, active/capacity flows, CSV writes, raw/daily lines, RX injections and last flush/buffer.</p>
  <div class='status-grid'>
    <div class='status-item'><span class='status-label' data-i18n='snifferReadyLbl'>Ready</span><span class='status-value' id='snifferReady'>--</span></div>
    <div class='status-item'><span class='status-label' data-i18n='snifferWorkerLbl'>Worker</span><span class='status-value' id='snifferWorker'>--</span></div>
    <div class='status-item'><span class='status-label' data-i18n='snifferPromiscLbl'>Promiscuous</span><span class='status-value' id='snifferPromisc'>--</span></div>
    <div class='status-item'><span class='status-label' data-i18n='snifferParseVersionLbl'>Parse version</span><span class='status-value' id='snifferParseVersion'>--</span></div>
    <div class='status-item'><span class='status-label' data-i18n='snifferQueueLbl'>Queue depth / capacity</span><span class='status-value' id='snifferQueue'>--</span></div>
    <div class='status-item'><span class='status-label' data-i18n='snifferDropsLbl'>Queue drops</span><span class='status-value' id='snifferDrops'>--</span></div>
    <div class='status-item'><span class='status-label' data-i18n='snifferFramesLbl'>Worker frames / bytes</span><span class='status-value' id='snifferWorkerFrames'>--</span></div>
    <div class='status-item'><span class='status-label' data-i18n='snifferFlowsLbl'>Flows active / capacity</span><span class='status-value' id='snifferFlows'>--</span></div>
    <div class='status-item' title='Parser frames malformed / unsupported / unmatched, plus active unknown-protocol flows' data-i18n-title='snifferTipDiag'><span class='status-label' data-i18n='snifferDiagLbl'>Parser malformed / unsupported / unmatched · unknown flows</span><span class='status-value' id='snifferDiag'>--</span></div>
    <div class='status-item' title='S7comm classic parser rejects per check (TPKT/COTP/PDU/HDR/LEN/JOB/ACK) and the first rejected frame head' data-i18n-title='snifferTipS7Diag'><span class='status-label' data-i18n='snifferS7DiagLbl'>S7 parser rejects · sample</span><span class='status-value' id='snifferS7Diag'>--</span></div>
    <div class='status-item' title='S7CommPlus (S7-1200/1500 HMI) header messages: versions, requests/responses/notifications and function counts' data-i18n-title='snifferTipS7p'><span class='status-label' data-i18n='snifferS7pLbl'>S7CommPlus messages</span><span class='status-value' id='snifferS7p'>--</span></div>
    <div class='status-item'><span class='status-label' data-i18n='snifferLastRefreshLbl'>Last refresh</span><span class='status-value' id='snifferLastRefresh'>--</span></div>
    <div class='status-item' title='Worker frames processed per second since the previous status refresh' data-i18n-title='snifferTipPps'><span class='status-label' data-i18n='snifferPpsLbl'>Worker pps</span><span class='status-value' id='snifferPps'>--</span></div>
    <div class='status-item'><span class='status-label' data-i18n='snifferCsvLbl'>CSV writes / RX injects</span><span class='status-value' id='snifferCsv'>--</span></div>
    <div class='status-item' title='Raw SNIFFER lines / matched daily MODBUS lines' data-i18n-title='snifferTipCsvLines'><span class='status-label' data-i18n='snifferCsvLinesLbl'>CSV raw / daily lines</span><span class='status-value' id='snifferCsvLines'>--</span></div>
    <div class='status-item' title='Last CSV flush status, buffered bytes and dropped lines' data-i18n-title='snifferTipCsvState'><span class='status-label' data-i18n='snifferCsvStateLbl'>Last flush / buffer</span><span class='status-value' id='snifferCsvState'>--</span></div>
  </div>
  <div class='pager'><button type='button' id='snifferEnable' class='btn' title='Enable or disable the sniffer at runtime'>Activate sniffer</button><button type='button' id='snifferReset' class='btn' title='Stop capture, clear observed values, flows, counters, RX buffer and restore default sniffer config (CSV files are kept; auto-learn may re-add symbols from enabled devices)' data-i18n-title='snifferTipReset' data-i18n='snifferBtnReset'>&#9851; Reset sniffer</button><span id='snifferStatusMsg' class='msg' role='status'></span></div>
</div>
</section>

<section id='snifferTabValues' class='sniffer-panel'>
<div class='section-box'>
  <h2 class='section-title' data-i18n='snifferValuesTitle'>&#128203; Observed Values</h2>
  <p class='hint' data-i18n='snifferValuesHint'>Latest decoded values from passive Modbus TCP / S7 / Omron FINS traffic — never raw payloads. Filter by protocol, browse pages with Previous/Next; green RX lines match the daily CSV condition (rule or log_daily symbol).</p>
  <div class='toolbar'>
    <label for='snifferProtocol' data-i18n='snifferFilterProtocol'>Protocol</label>
    <select id='snifferProtocol' title='Filter observed values by protocol' data-i18n-title='snifferTipProtocol'>
      <option value='0' data-i18n='snifferProtoAll'>All</option>
      <option value='1' data-i18n='snifferProtoModbus'>Modbus TCP</option>
      <option value='2' data-i18n='snifferProtoS7'>S7comm</option>
      <option value='3' data-i18n='snifferProtoFins'>Omron FINS</option>
    </select>
    <button type='button' id='snifferRefresh' class='btn' title='Reload status and observed values' data-i18n-title='snifferTipRefresh' data-i18n='snifferBtnRefresh'>&#128260; Refresh</button>
    <span id='snifferMsg' class='msg' role='status'></span>
    <span id='snifferFlowFilter' class='hint' style='display:none'></span>
    <button type='button' id='snifferClearFlow' class='btn' style='display:none' title='Clear flow client/server filter' data-i18n-title='snifferTipClearFlow' data-i18n='snifferBtnClearFlow'>Clear flow</button>
  </div>
  <div class='table-wrap'>
    <table>
      <thead><tr>
        <th data-i18n='snifferThProtocol'>Protocol</th>
        <th data-i18n='snifferThPeer'>Peer</th>
        <th data-i18n='snifferThKind'>Kind</th>
        <th data-i18n='snifferThUnitFc'>Unit / FC</th>
        <th data-i18n='snifferThAreaDb'>Area / DB</th>
        <th data-i18n='snifferThAddress'>Address / Offset</th>
        <th data-i18n='snifferThValue'>Value</th>
        <th title='CSV destinations for this observation: RAW and/or DAILY (rule or log_daily symbol)' data-i18n-title='snifferTipCsvDest' data-i18n='snifferThCsvDest'>CSV dest.</th>
        <th title='Sampling state now: due or throttled by the daily/raw interval' data-i18n-title='snifferTipInterval' data-i18n='snifferThInterval'>Interval</th>
        <th data-i18n='snifferThQuality'>Quality</th>
        <th data-i18n='snifferThCount'>Count</th>
        <th data-i18n='snifferThLastSeen'>Last seen</th>
      </tr></thead>
      <tbody id='snifferBody'><tr><td colspan='12' data-i18n='snifferLoading'>Loading...</td></tr></tbody>
    </table>
  </div>
  <div class='pager'>
    <button type='button' id='snifferPrev' class='btn' title='Previous page' data-i18n-title='snifferTipPrev' data-i18n='snifferBtnPrev' disabled>&#11013; Previous</button>
    <span id='snifferPageInfo'>0 / 0</span>
    <button type='button' id='snifferNext' class='btn' title='Next page' data-i18n-title='snifferTipNext' data-i18n='snifferBtnNext' disabled>Next &#10145;</button>
  </div>
</div>
</section>

<section id='snifferTabLogging' class='sniffer-panel'>
<div class='section-box'>
  <h2 class='section-title' data-i18n='snifferLoggingTitle'>&#128190; CSV Logging</h2>
  <p class='hint' data-i18n='snifferLoggingHint'>Choose what the passive sniffer writes to the day CSV files. Lines use 256 KB PSRAM buffers, flush at 192 KB or the SD interval (30 min), and rotate at 1 MB. Changes persist across reboots.</p>
  <label class='check-row' title='Write one line for every observation received by the sniffer into the raw SNIFFER day CSV' data-i18n-title='snifferTipRawCsv'>
    <input type='checkbox' id='snifferRawCsv' title='Log every observation to the raw SNIFFER day CSV' data-i18n-title='snifferTipRawCsv'>
    <span data-i18n='snifferRawCsvLbl'>Log everything received to the raw SNIFFER CSV (line by line)</span>
  </label>
  <p class='hint' data-i18n='snifferRawCsvHint'>Raw file: /sys/sys_SNIFFER_DD-MM-YYYY.csv (timestamp, protocol, peer, kind, DB/offset/address, raw values and quality).</p>
  <label class='check-row' title='Write only lines matched by a rule into the standard MODBUS day CSV used by the daily report' data-i18n-title='snifferTipDailyCsv'>
    <input type='checkbox' id='snifferDailyCsv' title='Log matched observations to the daily report CSV' data-i18n-title='snifferTipDailyCsv'>
    <span data-i18n='snifferDailyCsvLbl'>Write matched lines to the daily CSV report</span>
  </label>
  <p class='hint' data-i18n='snifferDailyCsvHint'>Daily report file: /sys/sys_MODBUS_DD-MM-YYYY.csv; only observations matched by a rule or a log_daily symbol are appended (label, scaled value and unit).</p>
  <label class='check-row' for='snifferRawSampleInterval' title='Optional sampling for the raw SNIFFER CSV only: one line per tag/address every N seconds (0 = all raw lines)' data-i18n-title='snifferTipRawSample'>
    <span data-i18n='snifferRawSampleLbl'>Raw CSV sample interval (seconds, 0 = all raw lines)</span>
    <input type='number' id='snifferRawSampleInterval' min='0' max='86400' step='1' value='0' style='max-width:120px' title='Only log one raw line per tag/address every N seconds (0 = every observation)' data-i18n-title='snifferTipRawSample'>
  </label>
  <label class='check-row' for='snifferDailySampleInterval' title='Optional sampling for the daily MODBUS CSV only: one matched line per tag/address every N seconds (0 = all matched lines)' data-i18n-title='snifferTipDailySample'>
    <span data-i18n='snifferDailySampleLbl'>Daily CSV sample interval (seconds, 0 = all matched lines)</span>
    <input type='number' id='snifferDailySampleInterval' min='0' max='86400' step='1' value='0' style='max-width:120px' title='Only log one daily line per tag/address every N seconds (0 = every matched observation)' data-i18n-title='snifferTipDailySample'>
  </label>
  <p class='hint' data-i18n='snifferSampleHint'>Raw and daily intervals are independent per tag/address: 0 disables throttling for that file; 60 logs at most one line per tag per minute in that file. The raw throttle never consumes a daily slot (or vice-versa). RX buffer still shows every observation.</p>
  <div class='hint' style='border:1px solid #1e40af;border-radius:8px;padding:10px 12px;margin:12px 0;text-align:left'>
    <strong data-i18n='snifferDailyHowTitle'>How the daily CSV works</strong>
    <div data-i18n-html='snifferDailyHowHtml'>1) Decoded observation → 2) matches a <strong>Match Rule</strong> (rule wins, custom label/scale) OR a symbol with <strong>log_daily=true</strong> (automatic, no rule needed) → 3) passes the daily interval (60 s = max 1 line/tag/min) → 4) written to <code>/sys/sys_MODBUS_DD-MM-YYYY.csv</code>. Raw goes to the separate <code>SNIFFER</code> CSV and never to the daily report/email. No value-based matching; comma is the column separator and labels/units have commas/quotes sanitized.</div>
    <div class='mono' style='font-size:11px;margin-top:6px;overflow-wrap:anywhere'>timestamp,device,unit_id,fc,address,type,bit,label,value,unit,scale,offset,ok</div>
    <div style='margin-top:6px'><span data-i18n='snifferLastDailyLbl'>Last daily line:</span> <code id='snifferLastDaily' style='font-size:11px;overflow-wrap:anywhere'>&#8212;</code></div>
    <div id='snifferCsvDiag' class='mono' style='font-size:11px;margin-top:4px'>&#8212;</div>
  </div>
  <label class='check-row' for='snifferAutoRuleSym' title='When auto-learn adds a new S7/Modbus symbol, also create a visible Match Rule for it (default off; symbols already log daily)' data-i18n-title='snifferTipAutoRuleSym'>
    <input type='checkbox' id='snifferAutoRuleSym' title='Auto-create a rule for each newly learned symbol' data-i18n-title='snifferTipAutoRuleSym'>
    <span data-i18n='snifferAutoRuleSymLbl'>Auto-create a Match Rule for each newly learned symbol</span>
  </label>
  <p class='hint' data-i18n='snifferAutoRuleSymHint'>Optional (default off). Symbols learned from enabled devices already get log_daily=true and write the daily CSV automatically; this only adds editable rule rows for them.</p>
  <div class='pager'>
    <button type='button' id='snifferSaveLogging' class='btn' title='Save CSV logging options' data-i18n-title='snifferTipSaveCsv' data-i18n='snifferBtnSave'>&#128190; Save</button>
    <span id='snifferCfgMsg' class='msg' role='status'></span>
  </div>
</div>
</section>

<section id='snifferTabRules' class='sniffer-panel'>
<div class='section-box'>
  <h2 class='section-title' data-i18n='snifferRulesTitle'>&#127919; Match Rules</h2>
  <p class='hint' data-i18n='snifferRulesHint'>Optional extra filters: each row matches a received protocol/address and writes label + scaled value to the daily CSV. Symbols with log_daily already write automatically, so rules are only needed for custom selections/labels. Matching never depends on the value; Peer IP, Unit ID and S7 Area narrow it. Example: S7 DB 14000 offset 0, label temp, scale 0.1 -> 140 raw = temp 14.0.</p>
  <div class='hint' style='border-left:3px solid #3b82f6;padding-left:8px' data-i18n='snifferRulesOptionalNote'>Rules are optional: log_daily symbols already write the daily CSV automatically. Rules win over symbols and let you set label, unit, scale/bias or narrow by Peer IP, Unit ID, area or direction. Hits below count matches since boot.</div>
  <div class='table-wrap'>
    <table class='rules-table'>
      <thead><tr>
        <th title='Protocol to match' data-i18n-title='snifferTipRuleProto' data-i18n='snifferRuleProto'>Protocol</th>
        <th title='Optional peer IPv4 to match (empty = any)' data-i18n-title='snifferTipRulePeer' data-i18n='snifferRulePeer'>Peer IP</th>
        <th title='S7 DB number (ignored for Modbus TCP)' data-i18n-title='snifferTipRuleDb' data-i18n='snifferRuleDb'>DB</th>
        <th title='Modbus register address or S7 offset' data-i18n-title='snifferTipRuleAddr' data-i18n='snifferRuleAddr'>Address / Offset</th>
        <th title='S7 offset unit: bytes or words (DBW)' data-i18n-title='snifferTipRuleAddrUnit' data-i18n='snifferRuleAddrUnit'>S7 Unit</th>
        <th title='Optional Modbus unit id (0 = any)' data-i18n-title='snifferTipRuleUnitId' data-i18n='snifferRuleUnitId'>Unit ID</th>
        <th title='Optional S7 area (Any/DB/M/Q/I)' data-i18n-title='snifferTipRuleArea' data-i18n='snifferRuleArea'>S7 Area</th>
        <th title='Optional symbol reference (name in Symbols; overrides address/label/scale)' data-i18n-title='snifferTipRuleSymbol' data-i18n='snifferRuleSymbol'>Symbol</th>
        <th title='Traffic direction filter (any/request/response)' data-i18n-title='snifferTipRuleDirection' data-i18n='snifferRuleDirection'>Direction</th>
        <th title='Label written to the daily CSV and report' data-i18n-title='snifferTipRuleLabel' data-i18n='snifferRuleLabel'>Label</th>
        <th title='Engineering unit written to the daily CSV' data-i18n-title='snifferTipRuleUnit' data-i18n='snifferRuleUnit'>Unit</th>
        <th title='Value multiplier: scaled = raw * scale + bias' data-i18n-title='snifferTipRuleScale' data-i18n='snifferRuleScale'>Scale</th>
        <th title='Value bias added after scaling' data-i18n-title='snifferTipRuleBias' data-i18n='snifferRuleBias'>Bias</th>
        <th title='Match hits since rules were loaded; first matching rule wins' data-i18n-title='snifferTipRuleHits' data-i18n='snifferRuleHits'>Hits</th>
        <th title='Reorder or remove this rule row' data-i18n-title='snifferTipRuleRemove'></th>
      </tr></thead>
      <tbody id='snifferRulesBody'></tbody>
    </table>
  </div>
  <div class='pager'>
    <button type='button' id='snifferAddRule' class='btn' title='Add a new match rule row' data-i18n-title='snifferTipAddRule' data-i18n='snifferBtnAddRule'>&#10133; Add rule</button>
    <button type='button' id='snifferSaveRules' class='btn' title='Save all match rules' data-i18n-title='snifferTipSaveRules' data-i18n='snifferBtnSave'>&#128190; Save</button>
    <button type='button' id='snifferHitsRefresh' class='btn' title='Refresh per-rule match hit counters' data-i18n-title='snifferTipHitsRefresh' data-i18n='snifferBtnHitsRefresh'>&#8635; Hits</button>
    <button type='button' id='snifferBackupCfg' class='btn' title='Download the current rules and CSV options as a JSON backup' data-i18n-title='snifferTipBackup' data-i18n='snifferBtnBackup'>&#11015; Backup</button>
    <button type='button' id='snifferLoadCfg' class='btn' title='Load rules and CSV options from a saved JSON backup file' data-i18n-title='snifferTipLoad' data-i18n='snifferBtnLoad'>&#11014; Load</button>
    <input type='file' id='snifferLoadFile' accept='.json,application/json' style='display:none'>
    <span id='snifferRulesMsg' class='msg' role='status'></span>
  </div>
</div>
</section>

<section id='snifferTabSymbols' class='sniffer-panel'>
<div class='section-box'>
  <h2 class='section-title' data-i18n='snifferSymbolsTitle'>&#128218; Symbol Dictionary</h2>
  <p class='hint' data-i18n='snifferSymbolsHint'>Dictionary for names, types, units and scaling. Auto-learned from enabled S7 / Modbus / Omron devices on boot and when device config is saved; new symbols get log_daily=true, so daily CSV works without manual steps. Values, raw CSV and green RX lines resolve these symbols; From devices / import / export remain for manual adjustments.</p>
  <div class='table-wrap'>
    <table class='symbols-table'>
      <thead><tr>
        <th title='Protocol of this symbol' data-i18n-title='snifferTipSymProto' data-i18n='snifferRuleProto'>Protocol</th>
        <th title='S7 DB number (ignored for Modbus/Omron)' data-i18n-title='snifferTipSymDb' data-i18n='snifferRuleDb'>DB</th>
        <th title='Register address / byte offset / Omron address' data-i18n-title='snifferTipSymAddr' data-i18n='snifferRuleAddr'>Address / Offset</th>
        <th title='S7 offset unit (bytes or words)' data-i18n-title='snifferTipRuleAddrUnit' data-i18n='snifferRuleAddrUnit'>S7 Unit</th>
        <th title='Optional Modbus unit id (0 = any)' data-i18n-title='snifferTipRuleUnitId' data-i18n='snifferRuleUnitId'>Unit ID</th>
        <th title='Optional area (S7 0x81..0x84, Omron FINS area code, 0 = any)' data-i18n-title='snifferTipSymArea' data-i18n='snifferRuleArea'>Area</th>
        <th title='Value data type for decoding' data-i18n-title='snifferTipSymType' data-i18n='snifferSymType'>Type</th>
        <th title='Readable symbol name' data-i18n-title='snifferTipSymName' data-i18n='snifferSymName'>Name</th>
        <th title='Engineering unit' data-i18n-title='snifferTipRuleUnit' data-i18n='snifferRuleUnit'>Unit</th>
        <th title='Value multiplier: scaled = decoded * scale + bias' data-i18n-title='snifferTipRuleScale' data-i18n='snifferRuleScale'>Scale</th>
        <th title='Value bias added after scaling' data-i18n-title='snifferTipRuleBias' data-i18n='snifferRuleBias'>Bias</th>
        <th title='Optional operator comment' data-i18n-title='snifferTipSymComment' data-i18n='snifferSymComment'>Comment</th>
        <th title='Auto-write decoded values to the daily CSV even without a rule' data-i18n-title='snifferTipSymLog' data-i18n='snifferSymLog'>Log</th>
        <th title='Add rule or remove this symbol' data-i18n-title='snifferTipSymActions'></th>
      </tr></thead>
      <tbody id='snifferSymbolsBody'></tbody>
    </table>
  </div>
  <div class='pager'>
    <button type='button' id='snifferAddSymbol' class='btn' title='Add an empty dictionary symbol' data-i18n-title='snifferTipAddSym' data-i18n='snifferBtnAddSym'>&#10133; Add symbol</button>
    <button type='button' id='snifferSaveSymbols' class='btn' title='Save dictionary and settings' data-i18n-title='snifferTipSaveSymbols' data-i18n='snifferBtnSave'>&#128190; Save</button>
    <button type='button' id='snifferImportSymbols' class='btn' title='Import symbol dictionary from JSON or CSV' data-i18n-title='snifferTipImportSym' data-i18n='snifferBtnImportSym'>&#11014; Import</button>
    <button type='button' id='snifferExportSymbols' class='btn' title='Download symbol dictionary as JSON' data-i18n-title='snifferTipExportSym' data-i18n='snifferBtnExportSym'>&#11015; Export</button>
    <button type='button' id='snifferLearnSymbols' class='btn' title='Import symbols from the configured S7/Modbus/Omron devices' data-i18n-title='snifferTipLearnSym' data-i18n='snifferBtnLearnSym'>&#129504; From devices</button>
    <button type='button' id='snifferRulesFromSymbols' class='btn' title='Create match rules for every dictionary symbol' data-i18n-title='snifferTipRulesFromSym' data-i18n='snifferBtnRulesFromSym'>&#10133; Rules for all</button>
    <span id='snifferSymDailyCount' class='hint' title='Symbols with log_daily enabled / total'>&#8212;</span>
    <button type='button' id='snifferSymDailyOn' class='btn' title='Enable log_daily on every symbol' data-i18n-title='snifferTipSymDailyOn' data-i18n='snifferBtnSymDailyOn'>Daily all ON</button>
    <button type='button' id='snifferSymDailyOff' class='btn' title='Disable log_daily on every symbol' data-i18n-title='snifferTipSymDailyOff' data-i18n='snifferBtnSymDailyOff'>Daily all OFF</button>
    <input type='file' id='snifferSymbolsFile' accept='.json,.csv,application/json,text/csv' style='display:none'>
    <span id='snifferSymbolsMsg' class='msg' role='status'></span>
  </div>
</div>
</section>

<section id='snifferTabFlows' class='sniffer-panel'>
<div class='section-box'>
  <h2 class='section-title' data-i18n='snifferEndpointsTitle'>&#128101; Endpoint Dictionary</h2>
  <p class='hint' data-i18n='snifferEndpointsHint'>Name each IP (PLC, HMI, engineering) so values, raw CSV and flows show HMI &harr; PLC instead of bare IPs.</p>
  <div class='table-wrap'>
    <table class='endpoints-table'>
      <thead><tr>
        <th title='Endpoint IPv4 address' data-i18n-title='snifferTipEpIp' data-i18n='snifferEpIp'>IP</th>
        <th title='Friendly device name' data-i18n-title='snifferTipEpName' data-i18n='snifferEpName'>Name</th>
        <th title='Device role' data-i18n-title='snifferTipEpRole' data-i18n='snifferEpRole'>Role</th>
        <th title='Optional MAC label' data-i18n-title='snifferTipEpMac' data-i18n='snifferEpMac'>MAC</th>
        <th title='Remove endpoint' data-i18n-title='snifferTipEpRemove'></th>
      </tr></thead>
      <tbody id='snifferEndpointsBody'></tbody>
    </table>
  </div>
  <div class='pager'>
    <button type='button' id='snifferAddEndpoint' class='btn' title='Add an endpoint dictionary row' data-i18n-title='snifferTipAddEp' data-i18n='snifferBtnAddEp'>&#10133; Add endpoint</button>
    <button type='button' id='snifferSaveEndpoints' class='btn' title='Save endpoint dictionary and flows settings' data-i18n-title='snifferTipSaveEp' data-i18n='snifferBtnSave'>&#128190; Save</button>
    <span id='snifferEndpointsMsg' class='msg' role='status'></span>
  </div>
</div>
<div class='section-box'>
  <h2 class='section-title' data-i18n='snifferFlowsTitle'>&#128268; HMI &harr; PLC Flows</h2>
  <p class='hint' data-i18n='snifferFlowsHint'>Active TCP flows from the sniffer table. Click a row to filter Observed values by that client/server pair and protocol. Proto shows the decoded protocol and, with an arrow (→), a content/port guess when different (e.g. S7comm → TLS, Unknown → SSH) so unknown/encrypted traffic is identified immediately.</p>
  <div class='table-wrap'>
    <table class='flows-table'>
      <thead><tr>
        <th title='Client / HMI endpoint' data-i18n-title='snifferTipFlowClient' data-i18n='snifferFlowClient'>Client</th>
        <th title='Server / PLC endpoint' data-i18n-title='snifferTipFlowServer' data-i18n='snifferFlowServer'>Server</th>
        <th title='Protocol' data-i18n-title='snifferTipFlowProto' data-i18n='snifferFlowProto'>Proto</th>
        <th title='Requests / responses frames' data-i18n-title='snifferTipFlowFrames' data-i18n='snifferFlowFrames'>Frames req/resp</th>
        <th title='Total bytes seen' data-i18n-title='snifferTipFlowBytes' data-i18n='snifferFlowBytes'>Bytes</th>
        <th title='Last activity time' data-i18n-title='snifferTipFlowLast' data-i18n='snifferFlowLast'>Last seen</th>
      </tr></thead>
      <tbody id='snifferFlowsBody'><tr><td colspan='6' data-i18n='snifferLoading'>Loading...</td></tr></tbody>
    </table>
  </div>
  <div class='pager'>
    <button type='button' id='snifferRefreshFlows' class='btn' title='Refresh active flow list' data-i18n-title='snifferTipRefreshFlows' data-i18n='snifferBtnRefreshFlows'>&#128260; Refresh flows</button>
    <span id='snifferFlowsMsg' class='msg' role='status'></span>
  </div>
</div>
</section>
</div></main>
<script>
var SNIFFER_PAGE_SIZE = 10;
var snifferState = { protocol: 0, offset: 0, limit: SNIFFER_PAGE_SIZE, total: 0, shown: 0, ready: false, busy: false, cfgEnabled: true, lastStatusMs: 0, lastWorkerFrames: null, flowClient: '', flowServer: '', flowProtocol: null, statusKeep: false };

function snifferT(k, fb) {
  try {
    if (typeof window._t === 'function') return window._t(k, fb);
    var raw = localStorage.getItem('ui_lang_cache');
    if (raw) {
      var p = JSON.parse(raw);
      if (p && p[k] !== undefined) return p[k];
    }
  } catch (e) {}
  return fb !== undefined ? fb : k;
}

function snifferSet(id, txt) {
  var el = document.getElementById(id);
  if (el) el.textContent = txt;
}

function snifferHex(v, width) {
  var n = ((Number(v) || 0) >>> 0);
  var s = n.toString(16).toUpperCase();
  while (s.length < width) s = '0' + s;
  return '0x' + s;
}

function snifferProtoLabel(p) {
  if (p === 1) return snifferT('snifferProtoModbus', 'Modbus TCP');
  if (p === 2) return snifferT('snifferProtoS7', 'S7comm');
  if (p === 3) return snifferT('snifferProtoFins', 'FINS');
  return snifferT('snifferProtoUnknown', 'Unknown');
}
function snifferGuessLabel(g) {
  switch (Number(g) || 0) {
    case 2: return snifferT('snifferProtoModbus', 'Modbus TCP');
    case 3: return snifferT('snifferProtoS7', 'S7comm');
    case 4: return snifferT('snifferProtoFins', 'FINS');
    case 5: return snifferT('snifferGuessTls', 'TLS/encrypted');
    case 6: return snifferT('snifferGuessSsh', 'SSH');
    case 7: return snifferT('snifferGuessHttp', 'HTTP');
    case 8: return snifferT('snifferGuessOpcUa', 'OPC UA');
    case 9: return snifferT('snifferGuessEnip', 'EtherNet/IP');
    case 10: return snifferT('snifferGuessDnp3', 'DNP3');
    case 11: return snifferT('snifferGuessIec104', 'IEC-104');
    case 12: return snifferT('snifferGuessMc', 'Mitsubishi MC/SLMP');
    case 13: return snifferT('snifferGuessSmb', 'SMB');
    case 14: return snifferT('snifferGuessMqtt', 'MQTT');
    case 15: return snifferT('snifferGuessTelnet', 'Telnet');
    case 16: return snifferT('snifferGuessFtp', 'FTP');
    case 17: return snifferT('snifferGuessSmtp', 'SMTP');
    case 18: return snifferT('snifferGuessUsbip', 'USB/IP');
    default: return snifferT('snifferProtoUnknown', 'Unknown');
  }
}
function snifferFlowProtoText(f) {
  var p = Number(f.p || 0), g = Number(f.g || 0);
  var txt = snifferProtoLabel(p);
  if (g && g !== p) txt += ' \u2192 ' + snifferGuessLabel(g);
  return txt;
}

function snifferKindLabel(k) {
  switch (k) {
    case 1: return snifferT('snifferKindReadCoils', 'Read coils');
    case 2: return snifferT('snifferKindReadDiscrete', 'Read discrete inputs');
    case 3: return snifferT('snifferKindReadHolding', 'Read holding registers');
    case 4: return snifferT('snifferKindReadInput', 'Read input registers');
    case 5: return snifferT('snifferKindWriteCoil', 'Write single coil');
    case 6: return snifferT('snifferKindWriteRegister', 'Write single register');
    case 15: return snifferT('snifferKindWriteCoils', 'Write multiple coils');
    case 16: return snifferT('snifferKindWriteRegisters', 'Write multiple registers');
    case 0x20: return snifferT('snifferKindFinsRead', 'FINS memory read');
    case 0x21: return snifferT('snifferKindFinsWrite', 'FINS memory write');
    case 0x22: return snifferT('snifferKindFinsError', 'FINS error');
    case 0x40: return snifferT('snifferKindS7Setup', 'S7 Setup Communication');
    case 0x41: return snifferT('snifferKindS7Read', 'S7 Read Var');
    case 0x42: return snifferT('snifferKindS7Write', 'S7 Write Var');
    case 0x43: return snifferT('snifferKindS7Error', 'S7 error');
    case 0x80: return snifferT('snifferKindException', 'Modbus exception');
    default: return '#' + String(k);
  }
}

function snifferQualityLabel(q) {
  if (q === 0) return snifferT('snifferQualityOk', 'OK');
  if (q === 1) return snifferT('snifferQualityPartial', 'Partial');
  return snifferT('snifferQualityDesync', 'Desynced');
}

function snifferYesNo(v) {
  return v ? snifferT('snifferYes', 'Yes') : snifferT('snifferNo', 'No');
}

function snifferRenderStatus(d) {
  if (!d) return;
  var cap = d.capture || {};
  var wrk = d.worker || {};
  var fl = d.flows || {};
  snifferSet('snifferReady', snifferYesNo(d.ready));
  snifferSet('snifferWorker', snifferYesNo(d.worker_running));
  snifferSet('snifferPromisc', snifferYesNo(d.promiscuous));
  snifferSet('snifferParseVersion', String(d.parse_version || 0));
  snifferSet('snifferQueue', String(cap.queue_depth || 0) + ' / ' + String(d.queue_capacity || 0));
  snifferSet('snifferDrops', String(cap.queue_drops || 0));
  snifferSet('snifferWorkerFrames', String(wrk.frames_processed || 0) + ' / ' + String(wrk.bytes_processed || 0) + ' B');
  snifferSet('snifferFlows', String(fl.active || 0) + ' / ' + String(fl.capacity || 0) + ' (' + String(fl.created || 0) + ' created, ' + String(fl.expired || 0) + ' expired)');
  var now = new Date();
  snifferSet('snifferLastRefresh', now.toTimeString().substring(0, 8));
  var nowMs = now.getTime();
  var workerFrames = Number((d.worker && d.worker.frames_processed) || 0);
  var pps = '--';
  if (snifferState.lastStatusMs > 0 && snifferState.lastWorkerFrames !== null && nowMs > snifferState.lastStatusMs) {
    var dt = (nowMs - snifferState.lastStatusMs) / 1000;
    var df = workerFrames - snifferState.lastWorkerFrames;
    if (df >= 0 && dt > 0) pps = (df / dt).toFixed(1) + ' pps';
  }
  snifferState.lastStatusMs = nowMs;
  snifferState.lastWorkerFrames = workerFrames;
  snifferSet('snifferPps', pps);
  snifferSet('snifferCsv', String(d.csv_writes || 0) + ' / ' + String(d.rx_injects || 0));
  snifferSet('snifferCsvLines', String(d.csv_raw_lines || 0) + ' / ' + String(d.csv_daily_lines || 0));
  var flushState = (d.csv_last_ms ? (d.csv_last_ok ? 'OK' : 'ERR') + ' @' + String(Math.round((d.csv_last_ms || 0) / 1000)) + 's' : '--');
  snifferSet('snifferCsvState', flushState + ' / ' + String(d.csv_buffered || 0) + ' B / ' + String(d.csv_dropped || 0) + ' ' + snifferT('snifferDropsShort', 'drops'));
  snifferSet('snifferCsvDiag', snifferT('snifferDiagCsvRule', 'daily rule') + ': ' + String(d.csv_daily_rule || 0) +
      ' \u00b7 ' + snifferT('snifferDiagCsvSym', 'symbol') + ': ' + String(d.csv_daily_symbol || 0) +
      ' \u00b7 ' + snifferT('snifferDiagCsvThr', 'throttled') + ': ' + String(d.csv_daily_throttled || 0) +
      ' \u00b7 ' + snifferT('snifferDiagCsvClock', 'clock skipped') + ': ' + String(d.csv_daily_clock_skip || 0));
  snifferSet('snifferLastDaily', d.csv_last_daily || '\u2014');
  snifferSet('snifferDiag', String(d.parse_malformed || 0) + ' / ' + String(d.parse_unsupported || 0) + ' / ' + String(d.parse_unmatched || 0) + ' · ' + String(fl.unknown || 0));
  if (d.s7diag && d.s7diag.reject) {
    var rj = d.s7diag.reject;
    var s7txt = 'TPKT ' + (rj[0] || 0) + ' COTP ' + (rj[1] || 0) + ' PDU ' + (rj[2] || 0) +
        ' HDR ' + (rj[3] || 0) + ' LEN ' + (rj[4] || 0) + ' JOB ' + (rj[5] || 0) +
        ' JR ' + (rj[6] || 0) + ' JW ' + (rj[7] || 0) + ' ACK ' + (rj[8] || 0) +
        ' AR ' + (rj[9] || 0) + ' AW ' + (rj[10] || 0);
    snifferSet('snifferS7Diag', s7txt + (d.s7diag.sample ? ' \u00b7 ' + d.s7diag.sample : ''));
  }
  if (d.s7p) {
    var s7p = 'frames ' + (d.s7p.t || 0) + ' v3 ' + (d.s7p.v3 || 0) + ' v2 ' + (d.s7p.v2 || 0) +
        ' v1 ' + (d.s7p.v1 || 0) + ' ka ' + (d.s7p.ka || 0) + ' cont ' + (d.s7p.cont || 0) +
        ' mal ' + (d.s7p.mal || 0) + ' rq ' + (d.s7p.rq || 0) + ' rs ' + (d.s7p.rs || 0) +
        ' nt ' + (d.s7p.nt || 0) + (d.s7p.fn ? ' \u00b7 ' + d.s7p.fn : '');
    snifferSet('snifferS7p', s7p + (d.s7p.sample ? ' \u00b7 ' + d.s7p.sample : ''));
  }
  snifferState.ready = !!d.ready;
  snifferUpdateEnableButton();
  if (snifferState.statusKeep) snifferState.statusKeep = false;
  else snifferSet('snifferStatusMsg', '');
}

function snifferUpdateEnableButton() {
  var btn = document.getElementById('snifferEnable');
  if (!btn) return;
  btn.textContent = snifferState.ready
      ? snifferT('snifferBtnDisable', 'Deactivate sniffer')
      : snifferT('snifferBtnEnable', 'Activate sniffer');
  btn.disabled = !!snifferState.busy;
}

function snifferToggle() {
  if (snifferState.busy) return;
  var want = !snifferState.ready;
  snifferState.busy = true;
  snifferUpdateEnableButton();
  snifferSet('snifferStatusMsg', snifferT('snifferLoading', 'Loading...'));
  fetch('/api/net-sniffer/enable', {
    method: 'POST',
    headers: { 'Content-Type': 'application/x-www-form-urlencoded' },
    body: 'enabled=' + (want ? '1' : '0')
  }).then(function(r) { return r.json(); }).then(function(d) {
    if (!d || !d.success) throw new Error('toggle failed');
    snifferState.busy = false;
    snifferState.cfgEnabled = want;
    snifferRefresh();
  }).catch(function() {
    snifferState.busy = false;
    snifferUpdateEnableButton();
    snifferSet('snifferStatusMsg', snifferT('snifferToggleError', 'Failed to toggle sniffer.'));
  });
}

function snifferReset() {
  if (snifferState.busy) return;
  customConfirm(snifferT('snifferResetConfirm', 'Reset sniffer? Stops capture, clears observed values, flows, counters, RX buffer and restores default CSV/rules/symbols settings. Recorded CSV files are kept. Auto-learn may re-add symbols from enabled devices later.'), function(yes) {
    if (!yes) return;
    snifferState.busy = true;
    snifferUpdateEnableButton();
    snifferSet('snifferStatusMsg', snifferT('snifferLoading', 'Loading...'));
    fetch('/api/net-sniffer/reset', { method: 'POST' }).then(function(r) { return r.json(); }).then(function(d) {
      if (!d || !d.success) throw new Error('reset failed');
      snifferState.busy = false;
      snifferState.cfgEnabled = false;
      snifferState.statusKeep = true;
      snifferLoadConfig();
      snifferRefresh();
      if (typeof snifferLoadFlows === 'function') snifferLoadFlows();
      snifferSet('snifferStatusMsg', snifferT('snifferResetOk', 'Sniffer reset — default settings restored (CSV files kept).'), true);
    }).catch(function() {
      snifferState.busy = false;
      snifferUpdateEnableButton();
      snifferSet('snifferStatusMsg', snifferT('snifferResetError', 'Failed to reset sniffer.'));
    });
  });
}

function snifferCsvDestText(v) {
  var parts = [];
  if (v && v.re) parts.push('RAW');
  if (v && v.ds === 1) parts.push(snifferT('snifferDestDailyRule', 'DAILY (rule)'));
  else if (v && v.ds === 2) parts.push(snifferT('snifferDestDailySym', 'DAILY (symbol)'));
  if (!parts.length) return '\u2014';
  var txt = parts.join(' + ');
  if (v.dly) txt += ' \u00b7 ' + v.dly + '=' + v.dsv + (v.du ? ' ' + v.du : '');
  return txt;
}
function snifferCsvIntervalText(v) {
  if (v && v.ds) {
    if (v.ddy === 0) return snifferT('snifferIntervalThrottled', 'throttled') + ' ' + Math.ceil((v.dwt || 0) / 1000) + 's';
    return snifferT('snifferIntervalDue', 'due');
  }
  if (v && v.re) {
    if (v.rdy === 0) return 'RAW ' + snifferT('snifferIntervalThrottled', 'throttled') + ' ' + Math.ceil((v.rwt || 0) / 1000) + 's';
    return 'RAW ' + snifferT('snifferIntervalDue', 'due');
  }
  return '\u2014';
}

function snifferValueText(v) {
  var p = v.p || 0;
  var dl = v.dl || 0;
  var v32 = ((v.v32 || 0) >>> 0);
  var val = (v.v || 0);
  var raw = '';
  if (p === 2 || dl > 2 || v32 > 65535) {
    var width = v32 > 65535 ? 8 : 4;
    raw = snifferHex(v32, width) + ' (' + String(v32) + ')';
  } else {
    raw = String(val) + ' (' + snifferHex(val, 4) + ')';
  }
  if (v && v.sym) {
    raw += ' \u00b7 ' + String(v.sym) + ': ' + String(v.sv) + (v.su ? ' ' + String(v.su) : '');
  }
  return raw;
}

function snifferAreaText(v) {
  var a = v.a || 0;
  var db = v.db || 0;
  if (!a && !db) return '\u2014';
  return (a ? snifferHex(a, 2) : '\u2014') + ' / DB' + String(db);
}

function snifferAddressText(v) {
  if ((v.p || 0) === 2) {
    var off = ((v.o || 0) >>> 0);
    return snifferHex(off, 4) + ' (' + String(off) + ')';
  }
  var ad = (v.ad || 0);
  return String(ad) + ' (' + snifferHex(ad, 4) + ')';
}

function snifferAddCell(tr, text, cls) {
  var td = document.createElement('td');
  if (cls) td.className = cls;
  td.textContent = text;
  tr.appendChild(td);
  return td;
}

function snifferRenderValues(d) {
  var body = document.getElementById('snifferBody');
  if (!body) return;
  while (body.firstChild) body.removeChild(body.firstChild);
  var vals = (d && d.values) || [];
  snifferState.total = (d && d.total) || 0;
  snifferState.offset = (d && d.offset) || 0;
  snifferState.limit = (d && d.limit) || SNIFFER_PAGE_SIZE;
  snifferState.shown = vals.length;
  if (!vals.length) {
    var empty = document.createElement('tr');
    var td = document.createElement('td');
    td.colSpan = 12;
    td.textContent = snifferT('snifferNoValues', 'No observed values yet.');
    empty.appendChild(td);
    body.appendChild(empty);
  } else {
    for (var i = 0; i < vals.length; ++i) {
      var v = vals[i] || {};
      var tr = document.createElement('tr');
      snifferAddCell(tr, snifferProtoLabel(v.p || 0), '');
      var sideTxt = String(v.ip || '') + ':' + String(v.pp || 0);
      if (v.cn || v.sn) {
        sideTxt += ' \u00b7 ' + (v.cn || String(v.ci || '?')) + (v.dir === 1 ? ' \u2190 ' : ' \u2192 ') + (v.sn || '?');
      }
      snifferAddCell(tr, sideTxt, 'mono');
      snifferAddCell(tr, snifferKindLabel(v.k || 0), '');
      snifferAddCell(tr, String(v.u || 0) + ' / ' + snifferHex(v.f || 0, 2), 'mono');
      snifferAddCell(tr, snifferAreaText(v), 'mono');
      snifferAddCell(tr, snifferAddressText(v), 'mono');
      snifferAddCell(tr, snifferValueText(v), 'mono');
      var destTd = snifferAddCell(tr, snifferCsvDestText(v), 'mono');
      var parts = [];
      if (v.re) parts.push('RAW');
      if (v.ds === 1) parts.push('DAILY rule');
      else if (v.ds === 2) parts.push('DAILY symbol');
      destTd.title = parts.length ? parts.join(' + ') : 'not written to CSV';
      var intTd = snifferAddCell(tr, snifferCsvIntervalText(v), 'mono');
      intTd.title = 'daily: ' + (v.ds ? (v.ddy === 0 ? ('throttled ' + Math.ceil((v.dwt || 0) / 1000) + 's') : 'due') : 'not eligible') +
                    ' | raw: ' + (v.re ? (v.rdy === 0 ? ('throttled ' + Math.ceil((v.rwt || 0) / 1000) + 's') : 'due') : 'off');
      var qtd = document.createElement('td');
      var q = (v.q === undefined) ? 0 : v.q;
      var badge = document.createElement('span');
      badge.className = 'badge ' + (q === 0 ? 'q-ok' : (q === 1 ? 'q-partial' : 'q-desync'));
      badge.textContent = snifferQualityLabel(q);
      qtd.appendChild(badge);
      tr.appendChild(qtd);
      snifferAddCell(tr, String(v.c || 0), 'mono');
      var lastTd = document.createElement('td');
      lastTd.className = 'mono';
      lastTd.appendChild(document.createTextNode(String(v.t1 || 0) + ' ms '));
      var mkSym = document.createElement('button');
      mkSym.type = 'button'; mkSym.className = 'sniffer-val-to-sym';
      mkSym.textContent = '+sym';
      mkSym.title = snifferT('snifferTipValToSym', 'Create a dictionary symbol from this observed address');
      mkSym.onclick = (function(val) { return function() { snifferAddSymbolFromValue(val); }; })(v);
      lastTd.appendChild(mkSym);
      if ((v.p === 1 || v.p === 2)) {
        var mkRule = document.createElement('button');
        mkRule.type = 'button'; mkRule.className = 'sniffer-val-to-rule';
        mkRule.textContent = '+rule';
        mkRule.title = snifferT('snifferTipValToRule', 'Create a Match Rule prefilled from this observed address');
        mkRule.onclick = (function(val) { return function() { snifferAddRuleFromValue(val); }; })(v);
        lastTd.appendChild(mkRule);
      }
      tr.appendChild(lastTd);
      body.appendChild(tr);
    }
  }
  var info = document.getElementById('snifferPageInfo');
  if (info) {
    if (snifferState.total > 0) {
      var from = snifferState.offset + 1;
      var to = snifferState.offset + snifferState.shown;
      info.textContent = String(from) + '\u2013' + String(to) + ' / ' + String(snifferState.total);
    } else {
      info.textContent = '0 / 0';
    }
  }
  var prev = document.getElementById('snifferPrev');
  var next = document.getElementById('snifferNext');
  if (prev) prev.disabled = snifferState.offset <= 0;
  if (next) next.disabled = (snifferState.shown === 0) || (snifferState.offset + snifferState.shown >= snifferState.total);
}

function snifferLoadStatus() {
  fetch('/api/net-sniffer/status', { cache: 'no-store' })
    .then(function(r) { return r.json(); })
    .then(function(d) {
      if (!d || d.ready === undefined) throw new Error('bad status');
      snifferRenderStatus(d);
    })
    .catch(function() {
      snifferSet('snifferStatusMsg', snifferT('snifferStatusError', 'Failed to load capture status.'));
    });
}

function snifferLoadValues() {
  snifferSet('snifferMsg', snifferT('snifferLoading', 'Loading...'));
  var url = '/api/net-sniffer/values?protocol=' + String(snifferState.protocol) +
            '&offset=' + String(snifferState.offset) +
            '&limit=' + String(snifferState.limit);
  if (snifferState.flowClient) url += '&client=' + encodeURIComponent(snifferState.flowClient);
  if (snifferState.flowServer) url += '&server=' + encodeURIComponent(snifferState.flowServer);
  fetch(url, { cache: 'no-store' })
    .then(function(r) { return r.json(); })
    .then(function(d) {
      if (!d || !d.values) throw new Error('bad values');
      snifferSet('snifferMsg', '');
      snifferRenderValues(d);
    })
    .catch(function() {
      snifferSet('snifferMsg', snifferT('snifferValuesError', 'Failed to load observed values.'));
    });
}

function snifferRefresh() {
  snifferLoadStatus();
  snifferLoadValues();
}

function snifferOnProtocolChange() {
  var sel = document.getElementById('snifferProtocol');
  snifferState.protocol = parseInt(sel ? sel.value : '0', 10) || 0;
  snifferState.offset = 0;
  snifferLoadValues();
}

function snifferPrev() {
  if (snifferState.offset <= 0) return;
  snifferState.offset = (snifferState.offset > snifferState.limit)
      ? (snifferState.offset - snifferState.limit) : 0;
  snifferLoadValues();
}

function snifferNext() {
  if (snifferState.offset + snifferState.limit >= snifferState.total) return;
  snifferState.offset += snifferState.limit;
  snifferLoadValues();
}

function snifferInit() {
  var sel = document.getElementById('snifferProtocol');
  if (sel) sel.addEventListener('change', snifferOnProtocolChange);
  var refresh = document.getElementById('snifferRefresh');
  if (refresh) refresh.addEventListener('click', snifferRefresh);
  var enable = document.getElementById('snifferEnable');
  if (enable) enable.addEventListener('click', snifferToggle);
  var resetBtn = document.getElementById('snifferReset');
  if (resetBtn) resetBtn.addEventListener('click', snifferReset);
  var prev = document.getElementById('snifferPrev');
  if (prev) prev.addEventListener('click', snifferPrev);
  var next = document.getElementById('snifferNext');
  if (next) next.addEventListener('click', snifferNext);
  snifferInitConfig();
  snifferLoadConfig();
  snifferRefresh();
}


function snifferShowTab(name) {
  var tabs = document.querySelectorAll('.sniffer-tab');
  var panels = document.querySelectorAll('.sniffer-panel');
  for (var i = 0; i < tabs.length; ++i) {
    tabs[i].classList.toggle('active', tabs[i].getAttribute('data-tab') === name);
  }
  for (var j = 0; j < panels.length; ++j) {
    panels[j].classList.toggle('active', panels[j].id === 'snifferTab' + name.charAt(0).toUpperCase() + name.slice(1));
  }
  if (name === 'rules' && typeof snifferLoadHits === 'function') snifferLoadHits();
  if (name === 'flows' && typeof snifferLoadFlows === 'function') snifferLoadFlows();
}

function snifferSetMsg(id, txt, ok) {
  var el = document.getElementById(id);
  if (!el) return;
  el.textContent = txt || '';
  el.style.color = ok ? '#86efac' : '#fde68a';
}

function snifferSyncRuleRow(tr) {
  var psel = tr.querySelector('[data-k="protocol"]');
  var isS7 = psel && Number(psel.value) === 2;
  var keys = ['db', 'area', 'addr_word'];
  for (var i = 0; i < keys.length; ++i) {
    var el = tr.querySelector('[data-k="' + keys[i] + '"]');
    if (el) el.disabled = !isS7;
  }
  var uid = tr.querySelector('[data-k="unit_id"]');
  if (uid) uid.disabled = !!isS7;
}

function snifferMoveRule(btn, dir) {
  var tr = btn.closest ? btn.closest('tr') : btn.parentNode.parentNode;
  if (!tr || !tr.parentNode) return;
  var sib = dir < 0 ? tr.previousElementSibling : tr.nextElementSibling;
  if (!sib) return;
  var parent = tr.parentNode;
  if (dir < 0) parent.insertBefore(tr, sib);
  else parent.insertBefore(sib, tr);
}

function snifferRuleRow(r, hits) {
  var tr = document.createElement('tr');
  var proto = (r && r.protocol) || 2;
  function addSelect(key, opts, val, title) {
    var cell = document.createElement('td');
    var sel = document.createElement('select');
    sel.setAttribute('data-k', key);
    sel.title = snifferT(title[0], title[1]);
    for (var i = 0; i < opts.length; ++i) {
      var o = document.createElement('option');
      o.value = opts[i][0]; o.textContent = opts[i][1];
      sel.appendChild(o);
    }
    sel.value = String(val);
    cell.appendChild(sel); tr.appendChild(cell);
  }
  function addInput(key, type, val, title) {
    var cell = document.createElement('td');
    var inp = document.createElement('input');
    inp.type = type;
    inp.setAttribute('data-k', key);
    if (type === 'number') { if (key === 'db' || key === 'addr' || key === 'unit_id') inp.min = '0'; inp.step = 'any'; }
    inp.value = (val === undefined || val === null) ? '' : String(val);
    inp.title = snifferT(title[0], title[1]);
    cell.appendChild(inp); tr.appendChild(cell);
  }
  addSelect('protocol', [[1, snifferT('snifferProtoModbus', 'Modbus TCP')], [2, snifferT('snifferProtoS7', 'S7comm')]], proto === 1 ? 1 : 2, ['snifferTipRuleProto', 'Protocol to match']);
  addInput('peer', 'text', (r && r.peer) || '', ['snifferTipRulePeer', 'Optional peer IPv4 to match (empty = any)']);
  addInput('db', 'number', (r && r.db) || 0, ['snifferTipRuleDb', 'S7 DB number (ignored for Modbus TCP)']);
  addInput('addr', 'number', (r && r.addr) || 0, ['snifferTipRuleAddr', 'Modbus register address or S7 offset']);
  addSelect('addr_word', [[0, snifferT('snifferAddrBytes', 'Bytes')], [1, snifferT('snifferAddrWords', 'Words')]], (r && r.addr_word) ? 1 : 0, ['snifferTipRuleAddrUnit', 'S7 offset unit: bytes or words (DBW)']);
  addInput('unit_id', 'number', (r && r.unit_id) || 0, ['snifferTipRuleUnitId', 'Optional Modbus unit id (0 = any)']);
  addSelect('area', [[0, snifferT('snifferAreaAny', 'Any')], [132, 'DB (0x84)'], [131, 'M (0x83)'], [130, 'Q (0x82)'], [129, 'I (0x81)']], (r && r.area) || 0, ['snifferTipRuleArea', 'Optional S7 area (Any/DB/M/Q/I)']);
  addInput('symbol', 'text', (r && r.symbol) || '', ['snifferTipRuleSymbol', 'Optional symbol reference (name in Symbols; overrides address/label/scale)']);
  addSelect('direction', [[0, snifferT('snifferDirAny', 'Any')], [1, snifferT('snifferDirReq', 'Request')], [2, snifferT('snifferDirResp', 'Response')]], (r && r.direction) || 0, ['snifferTipRuleDirection', 'Traffic direction filter (any/request/response)']);
  addInput('label', 'text', (r && r.label) || '', ['snifferTipRuleLabel', 'Label written to the daily CSV and report']);
  addInput('unit', 'text', (r && r.unit) || '', ['snifferTipRuleUnit', 'Engineering unit written to the daily CSV']);
  addInput('scale', 'number', (r && r.scale !== undefined) ? r.scale : 1, ['snifferTipRuleScale', 'Value multiplier: scaled = raw * scale + bias']);
  addInput('bias', 'number', (r && r.bias !== undefined) ? r.bias : 0, ['snifferTipRuleBias', 'Value bias added after scaling']);
  var hitCell = document.createElement('td');
  var hitSpan = document.createElement('span');
  hitSpan.className = 'sniffer-hits';
  hitSpan.textContent = String(hits || 0);
  hitCell.appendChild(hitSpan); tr.appendChild(hitCell);
  var actCell = document.createElement('td');
  function mkBtn(cls, txt, titleKey, titleFallback, handler) {
    var b = document.createElement('button');
    b.type = 'button'; b.className = cls; b.textContent = txt;
    b.title = snifferT(titleKey, titleFallback);
    b.onclick = handler;
    actCell.appendChild(b);
  }
  mkBtn('sniffer-move-up', '\u25b2', 'snifferTipMoveUp', 'Move rule up (higher priority)', function() { snifferMoveRule(this, -1); });
  mkBtn('sniffer-move-down', '\u25bc', 'snifferTipMoveDown', 'Move rule down (lower priority)', function() { snifferMoveRule(this, 1); });
  mkBtn('sniffer-remove', snifferT('snifferBtnRemoveRule', 'Remove'), 'snifferTipRuleRemove', 'Remove this rule row', function() { tr.parentNode.removeChild(tr); });
  tr.appendChild(actCell);
  var psel = tr.querySelector('[data-k="protocol"]');
  if (psel) psel.addEventListener('change', function() { snifferSyncRuleRow(tr); });
  snifferSyncRuleRow(tr);
  return tr;
}

function snifferSetRules(rules, hits) {
  var body = document.getElementById('snifferRulesBody');
  if (!body) return;
  while (body.firstChild) body.removeChild(body.firstChild);
  rules = rules || [];
  hits = hits || [];
  for (var i = 0; i < rules.length; ++i) body.appendChild(snifferRuleRow(rules[i], hits[i]));
}

function snifferUpdateHits(hits) {
  var rows = document.querySelectorAll('#snifferRulesBody tr');
  hits = hits || [];
  for (var i = 0; i < rows.length; ++i) {
    var span = rows[i].querySelector('.sniffer-hits');
    if (span) span.textContent = String(hits[i] || 0);
  }
}

function snifferLoadHits() {
  fetch('/api/net-sniffer/hits', { cache: 'no-store' }).then(function(r) {
    return r.json();
  }).then(function(d) {
    if (d && Array.isArray(d.hits)) snifferUpdateHits(d.hits);
  }).catch(function() {});
}

function snifferRenderConfig(d) {
  var raw = document.getElementById('snifferRawCsv');
  var daily = document.getElementById('snifferDailyCsv');
  if (raw) raw.checked = !!(d && d.raw_csv);
  if (daily) daily.checked = !(d && d.daily_csv === false);
  var legacySample = (d && d.sample_interval_s !== undefined) ? d.sample_interval_s : 0;
  var rawSample = document.getElementById('snifferRawSampleInterval');
  var rawVal = (d && d.raw_sample_interval_s !== undefined) ? d.raw_sample_interval_s : legacySample;
  if (rawSample) rawSample.value = String(Number(rawVal) ? Math.max(0, Math.min(86400, Math.floor(Number(rawVal)))) : 0);
  var dailySample = document.getElementById('snifferDailySampleInterval');
  var dailyVal = (d && d.daily_sample_interval_s !== undefined) ? d.daily_sample_interval_s : legacySample;
  if (dailySample) dailySample.value = String(Number(dailyVal) ? Math.max(0, Math.min(86400, Math.floor(Number(dailyVal)))) : 0);
  if (d && typeof d.enabled === 'boolean') snifferState.cfgEnabled = d.enabled;
  var autoRule = document.getElementById('snifferAutoRuleSym');
  if (autoRule) autoRule.checked = !!(d && d.auto_rule_new_symbols);
  snifferSetRules((d && d.rules) || [], (d && d.hits) || []);
  snifferSetSymbols((d && d.symbols) || []);
  snifferUpdateSymDailyCount();
  snifferSetEndpoints((d && d.endpoints) || []);
}

function snifferLoadConfig() {
  fetch('/api/net-sniffer/config', { cache: 'no-store' }).then(function(r) {
    return r.json();
  }).then(function(d) {
    snifferRenderConfig(d);
  }).catch(function() {
    snifferSetMsg('snifferCfgMsg', snifferT('snifferCfgError', 'Failed to load configuration.'), false);
  });
}

function snifferCollectConfig() {
  var cards = document.querySelectorAll('#snifferRulesBody tr');
  var rules = [];
  for (var i = 0; i < cards.length; ++i) {
    var tr = cards[i];
    var labelEl = tr.querySelector('[data-k="label"]');
    var label = labelEl ? labelEl.value.trim() : '';
    if (!label) continue;
    var val = function(k, fb) {
      var el = tr.querySelector('[data-k="' + k + '"]');
      if (!el || el.value === '') return fb;
      var n = Number(el.value);
      return isNaN(n) ? fb : n;
    };
    var protoVal = val('protocol', 2);
    var isModbus = protoVal === 1;
    rules.push({
      protocol: protoVal,
      peer: tr.querySelector('[data-k="peer"]') ? tr.querySelector('[data-k="peer"]').value.trim() : '',
      db: isModbus ? 0 : val('db', 0),
      addr: val('addr', 0),
      addr_word: isModbus ? false : !!val('addr_word', 0),
      unit_id: isModbus ? val('unit_id', 0) : 0,
      area: isModbus ? 0 : val('area', 0),
      symbol: tr.querySelector('[data-k="symbol"]') ? tr.querySelector('[data-k="symbol"]').value.trim() : '',
      direction: val('direction', 0),
      label: label,
      unit: tr.querySelector('[data-k="unit"]') ? tr.querySelector('[data-k="unit"]').value.trim() : '',
      scale: val('scale', 1),
      bias: val('bias', 0)
    });
  }
  return {
    enabled: snifferState.cfgEnabled !== false,
    raw_csv: !!(document.getElementById('snifferRawCsv') && document.getElementById('snifferRawCsv').checked),
    daily_csv: !!(document.getElementById('snifferDailyCsv') && document.getElementById('snifferDailyCsv').checked),
    raw_sample_interval_s: (function() {
      var el = document.getElementById('snifferRawSampleInterval');
      var n = el ? parseInt(el.value, 10) : 0;
      if (isNaN(n) || n < 0) n = 0;
      if (n > 86400) n = 86400;
      return n;
    })(),
    daily_sample_interval_s: (function() {
      var el = document.getElementById('snifferDailySampleInterval');
      var n = el ? parseInt(el.value, 10) : 0;
      if (isNaN(n) || n < 0) n = 0;
      if (n > 86400) n = 86400;
      return n;
    })(),
    auto_rule_new_symbols: !!(document.getElementById('snifferAutoRuleSym') && document.getElementById('snifferAutoRuleSym').checked),
    rules: rules,
    symbols: snifferCollectSymbols(),
    endpoints: snifferCollectEndpoints()
  };
}

var SNIFFER_SYM_TYPES = [
  [0, 'RAW'], [1, 'BOOL'], [2, 'BYTE'], [3, 'INT16'], [4, 'UINT16'],
  [5, 'INT32'], [6, 'UINT32'], [7, 'REAL']
];

function snifferNormalizeSymbol(r) {
  if (!r || typeof r !== 'object') return null;
  var num = function(v, fb) { var n = Number(v); return isNaN(n) ? fb : n; };
  var proto = Number(r.protocol);
  if (proto !== 1 && proto !== 2 && proto !== 3) return null;
  var type = r.type;
  if (typeof type === 'string') {
    var up = type.trim().toUpperCase();
    var found = -1;
    for (var i = 0; i < SNIFFER_SYM_TYPES.length; ++i) if (SNIFFER_SYM_TYPES[i][1] === up) found = SNIFFER_SYM_TYPES[i][0];
    if (up === 'INT') found = 3;
    if (up === 'WORD') found = 4;
    if (up === 'DINT') found = 5;
    if (up === 'DWORD') found = 6;
    if (up === 'FLOAT32') found = 7;
    type = found >= 0 ? found : 0;
  } else type = Math.round(num(type, 0));
  if (type < 0 || type > 7) return null;
  var name = String(r.name === undefined ? '' : r.name).trim();
  if (!name) return null;
  var unitId = Math.round(num(r.unit_id !== undefined ? r.unit_id : r.unit, 0));
  if (unitId < 0 || unitId > 255) return null;
  var area = Math.round(num(r.area, 0));
  if (area < 0 || area > 255) return null;
  var isModbus = proto === 1;
  var isS7 = proto === 2;
  return {
    protocol: proto,
    db: (isModbus || !isS7 && proto === 3) ? 0 : Math.max(0, Math.round(num(r.db, 0))),
    addr: Math.max(0, Math.round(num(r.addr, 0))),
    addr_word: isS7 ? !!(r.addr_word === true || Number(r.addr_word) === 1) : false,
    unit_id: isModbus ? unitId : 0,
    area: isModbus ? 0 : area,
    type: type,
    name: name,
    unit: String(r.unit_eng !== undefined ? r.unit_eng : (r.unit === undefined ? '' : r.unit)).trim(),
    comment: String(r.comment === undefined ? '' : r.comment).trim(),
    scale: num(r.scale, 1),
    bias: num(r.bias, 0),
    log_daily: !!(r.log_daily === true || Number(r.log_daily) === 1 || String(r.log_daily) === '1' || String(r.log_daily).toLowerCase() === 'true')
  };
}

function snifferNormalizeSymbols(arr) {
  if (!Array.isArray(arr)) return { ok: false, reason: 'symbols' };
  if (arr.length > 32) return { ok: false, reason: 'too_many_symbols' };
  var out = [];
  for (var i = 0; i < arr.length; ++i) {
    var s = snifferNormalizeSymbol(arr[i]);
    if (!s) return { ok: false, reason: 'symbol' };
    out.push(s);
  }
  return { ok: true, symbols: out };
}

function snifferSyncSymRow(tr) {
  var psel = tr.querySelector('[data-k="protocol"]');
  var proto = psel ? Number(psel.value) : 2;
  var isModbus = proto === 1;
  var isS7 = proto === 2;
  var setDis = function(k, dis) { var e = tr.querySelector('[data-k="' + k + '"]'); if (e) e.disabled = dis; };
  setDis('db', !isS7);
  setDis('addr_word', !isS7);
  setDis('unit_id', !isModbus);
  setDis('area', isModbus);
}

function snifferSymToRule(btn) {
  var tr = btn.closest ? btn.closest('tr') : btn.parentNode.parentNode;
  if (!tr) return;
  var val = function(k, fb) {
    var el = tr.querySelector('[data-k="' + k + '"]');
    if (!el || el.value === '') return fb;
    var n = Number(el.value);
    return isNaN(n) ? fb : n;
  };
  var proto = val('protocol', 2);
  var isModbus = proto === 1;
  var isS7 = proto === 2;
  var rule = {
    protocol: proto,
    peer: '',
    db: isS7 ? val('db', 0) : 0,
    addr: val('addr', 0),
    addr_word: isS7 ? !!val('addr_word', 0) : false,
    unit_id: isModbus ? val('unit_id', 0) : 0,
    area: isModbus ? 0 : val('area', 0),
    symbol: (tr.querySelector('[data-k="name"]') ? tr.querySelector('[data-k="name"]').value.trim() : ''),
    direction: 0,
    label: (tr.querySelector('[data-k="name"]') ? tr.querySelector('[data-k="name"]').value.trim() : '') || 'value',
    unit: tr.querySelector('[data-k="unit"]') ? tr.querySelector('[data-k="unit"]').value.trim() : '',
    scale: val('scale', 1),
    bias: val('bias', 0)
  };
  var body = document.getElementById('snifferRulesBody');
  if (!body) return;
  if (body.querySelectorAll('tr').length >= 32) {
    snifferSetMsg('snifferSymbolsMsg', snifferT('snifferTooManyRules', 'Maximum 32 rules.'), false);
    return;
  }
  body.appendChild(snifferRuleRow(rule, 0));
  snifferSetMsg('snifferSymbolsMsg', snifferT('snifferSymRuleAdded', 'Rule added in Match rules — press Save there to apply.'), true);
}

function snifferSymRow(s) {
  var tr = document.createElement('tr');
  var proto = (s && s.protocol) || 2;
  function tdWith(el) { var td = document.createElement('td'); td.appendChild(el); tr.appendChild(td); return el; }
  function addSel(key, opts, val, titleKey, titleFb) {
    var sel = document.createElement('select');
    sel.setAttribute('data-k', key);
    sel.title = snifferT(titleKey, titleFb);
    for (var i = 0; i < opts.length; ++i) {
      var o = document.createElement('option');
      o.value = opts[i][0]; o.textContent = opts[i][1];
      sel.appendChild(o);
    }
    sel.value = String(val);
    tdWith(sel);
    return sel;
  }
  function addInp(key, type, val, titleKey, titleFb) {
    var inp = document.createElement('input');
    inp.type = type;
    inp.setAttribute('data-k', key);
    if (type === 'number') { if (key === 'db' || key === 'addr' || key === 'unit_id' || key === 'area') inp.min = '0'; inp.step = 'any'; }
    inp.value = (val === undefined || val === null) ? '' : String(val);
    inp.title = snifferT(titleKey, titleFb);
    tdWith(inp);
    return inp;
  }
  var psel = addSel('protocol', [[1, snifferT('snifferProtoModbus', 'Modbus TCP')], [2, snifferT('snifferProtoS7', 'S7comm')], [3, snifferT('snifferProtoOmron', 'Omron FINS')]], proto, 'snifferTipSymProto', 'Protocol of this symbol');
  addInp('db', 'number', (s && s.db) || 0, 'snifferTipSymDb', 'S7 DB number (ignored for Modbus/Omron)');
  addInp('addr', 'number', (s && s.addr) || 0, 'snifferTipSymAddr', 'Register address / byte offset / Omron address');
  addSel('addr_word', [[0, snifferT('snifferAddrBytes', 'Bytes')], [1, snifferT('snifferAddrWords', 'Words')]], (s && s.addr_word) ? 1 : 0, 'snifferTipRuleAddrUnit', 'S7 offset unit (bytes or words)');
  addInp('unit_id', 'number', (s && s.unit_id) || 0, 'snifferTipRuleUnitId', 'Optional Modbus unit id (0 = any)');
  addInp('area', 'number', (s && s.area) || 0, 'snifferTipSymArea', 'Optional area (S7 0x81..0x84, Omron FINS area code, 0 = any)');
  addSel('type', SNIFFER_SYM_TYPES, (s && s.type) || 0, 'snifferTipSymType', 'Value data type for decoding');
  addInp('name', 'text', (s && s.name) || '', 'snifferTipSymName', 'Readable symbol name');
  addInp('unit', 'text', (s && s.unit) || '', 'snifferTipRuleUnit', 'Engineering unit');
  addInp('scale', 'number', (s && s.scale !== undefined) ? s.scale : 1, 'snifferTipRuleScale', 'Value multiplier: scaled = decoded * scale + bias');
  addInp('bias', 'number', (s && s.bias !== undefined) ? s.bias : 0, 'snifferTipRuleBias', 'Value bias added after scaling');
  addInp('comment', 'text', (s && s.comment) || '', 'snifferTipSymComment', 'Optional operator comment');
  var logCell = document.createElement('td');
  var logCb = document.createElement('input');
  logCb.type = 'checkbox';
  logCb.setAttribute('data-k', 'log_daily');
  logCb.checked = !!(s && s.log_daily);
  logCb.title = snifferT('snifferTipSymLog', 'Auto-write decoded values to the daily CSV even without a rule');
  logCell.appendChild(logCb); tr.appendChild(logCell);
  var act = document.createElement('td');
  var useBtn = document.createElement('button');
  useBtn.type = 'button'; useBtn.className = 'sniffer-sym-to-rule';
  useBtn.textContent = snifferT('snifferBtnSymToRule', '\u2192 Rule');
  useBtn.title = snifferT('snifferTipSymToRule', 'Create a match rule from this symbol');
  useBtn.onclick = function() { snifferSymToRule(useBtn); };
  act.appendChild(useBtn);
  var rm = document.createElement('button');
  rm.type = 'button'; rm.className = 'sniffer-sym-remove';
  rm.textContent = snifferT('snifferBtnRemoveRule', 'Remove');
  rm.title = snifferT('snifferTipSymRemove', 'Remove this symbol');
  rm.onclick = function() { tr.parentNode.removeChild(tr); };
  act.appendChild(rm); tr.appendChild(act);
  psel.addEventListener('change', function() { snifferSyncSymRow(tr); });
  snifferSyncSymRow(tr);
  return tr;
}

function snifferSetSymbols(symbols) {
  var body = document.getElementById('snifferSymbolsBody');
  if (!body) return;
  while (body.firstChild) body.removeChild(body.firstChild);
  symbols = symbols || [];
  for (var i = 0; i < symbols.length; ++i) body.appendChild(snifferSymRow(symbols[i]));
  if (typeof snifferUpdateSymDailyCount === 'function') snifferUpdateSymDailyCount();
}

function snifferUpdateSymDailyCount() {
  var rows = document.querySelectorAll('#snifferSymbolsBody tr');
  var on = document.querySelectorAll('#snifferSymbolsBody input[data-k="log_daily"]:checked').length;
  snifferSet('snifferSymDailyCount', 'daily ' + String(on) + '/' + String(rows.length));
}
function snifferToggleAllDaily(on) {
  var cbs = document.querySelectorAll('#snifferSymbolsBody input[data-k="log_daily"]');
  for (var i = 0; i < cbs.length; ++i) cbs[i].checked = !!on;
  snifferUpdateSymDailyCount();
  snifferSetMsg('snifferSymbolsMsg', snifferT('snifferSymDailyBulk', 'Daily flags changed — press Save in Symbols to apply.'), true);
}
function snifferAddRuleFromValue(v) {
  if (!v || (v.p !== 1 && v.p !== 2)) {
    snifferSetMsg('snifferMsg', snifferT('snifferRuleNeedsFieldbus', 'Rules support only Modbus TCP and S7comm observations.'), false);
    return;
  }
  var body = document.getElementById('snifferRulesBody');
  if (!body) return;
  if (body.querySelectorAll('tr').length >= 32) {
    snifferSetMsg('snifferRulesMsg', snifferT('snifferTooManyRules', 'Maximum 32 rules.'), false);
    return;
  }
  var sym = v.sym ? String(v.sym) : '';
  var isS7 = (v.p === 2);
  var label = (sym || ('Tag_' + String(isS7 ? (v.o || 0) : (v.ad || 0)))).slice(0, 23);
  var rule = {
    protocol: v.p,
    peer: String(v.ip || ''),
    db: isS7 ? (v.db || 0) : 0,
    addr: isS7 ? (v.o || 0) : (v.ad || 0),
    addr_word: false,
    unit_id: v.u || 0,
    area: isS7 ? (v.a || 0) : 0,
    symbol: '',
    direction: 0,
    label: label,
    unit: v.su ? String(v.su) : '',
    scale: 1,
    bias: 0
  };
  body.appendChild(snifferRuleRow(rule, 0));
  snifferShowTab('rules');
  snifferSetMsg('snifferRulesMsg', snifferT('snifferRuleFromObs', 'Rule prefilled from observation — review and press Save to apply.'), true);
}

function snifferCollectSymbols() {
  var rows = document.querySelectorAll('#snifferSymbolsBody tr');
  var out = [];
  for (var i = 0; i < rows.length; ++i) {
    var tr = rows[i];
    var labelEl = tr.querySelector('[data-k="name"]');
    var name = labelEl ? labelEl.value.trim() : '';
    if (!name) continue;
    var val = function(k, fb) {
      var el = tr.querySelector('[data-k="' + k + '"]');
      if (!el || el.value === '') return fb;
      var n = Number(el.value);
      return isNaN(n) ? fb : n;
    };
    var proto = val('protocol', 2);
    var sym = snifferNormalizeSymbol({
      protocol: proto,
      db: val('db', 0),
      addr: val('addr', 0),
      addr_word: !!val('addr_word', 0),
      unit_id: val('unit_id', 0),
      area: val('area', 0),
      type: val('type', 0),
      name: name,
      unit: tr.querySelector('[data-k="unit"]') ? tr.querySelector('[data-k="unit"]').value.trim() : '',
      comment: tr.querySelector('[data-k="comment"]') ? tr.querySelector('[data-k="comment"]').value.trim() : '',
      log_daily: !!(tr.querySelector('[data-k="log_daily"]') && tr.querySelector('[data-k="log_daily"]').checked),
      scale: val('scale', 1),
      bias: val('bias', 0)
    });
    if (sym) out.push(sym);
  }
  return out;
}

function snifferParseSymbolsCsv(text) {
  var lines = String(text || '').split(/\r?\n/);
  var arr = [];
  for (var i = 0; i < lines.length; ++i) {
    var line = lines[i].trim();
    if (!line || line.charAt(0) === '#') continue;
    if (i === 0 && /^protocol\s*,/i.test(line)) continue;
    var cols = line.split(',');
    if (cols.length < 8) return { ok: false, reason: 'symbols' };
    arr.push({
      protocol: cols[0], db: cols[1], addr: cols[2], addr_word: cols[3],
      unit_id: cols[4], area: cols[5], type: cols[6], name: cols[7],
      unit: cols[8] || '', scale: cols[9] || 1, bias: cols[10] || 0, comment: cols[11] || '',
      log_daily: /^(1|true|yes)$/i.test(String(cols[12] || '').trim())
    });
  }
  return { ok: true, arr: arr };
}

function snifferParseSymbolsText(text) {
  var trimmed = String(text || '').trim();
  if (!trimmed) return { ok: false, reason: 'symbols' };
  if (trimmed.charAt(0) === '[' || trimmed.charAt(0) === '{') {
    try {
      var raw = JSON.parse(trimmed);
      var arr = Array.isArray(raw) ? raw : (raw.symbols ? raw.symbols : (raw.sniffer && raw.sniffer.symbols ? raw.sniffer.symbols : null));
      if (!arr) return { ok: false, reason: 'symbols' };
      return snifferNormalizeSymbols(arr);
    } catch (e) { return { ok: false, reason: 'json' }; }
  }
  var csv = snifferParseSymbolsCsv(trimmed);
  if (!csv.ok) return csv;
  return snifferNormalizeSymbols(csv.arr);
}

function snifferExportSymbols() {
  var now = new Date();
  var pad = function(n) { return (n < 10 ? '0' : '') + String(n); };
  var date = String(now.getFullYear()) + '-' + pad(now.getMonth() + 1) + '-' + pad(now.getDate());
  var a = document.createElement('a');
  a.href = 'data:application/json;charset=utf-8,' + encodeURIComponent(JSON.stringify({ symbols: snifferCollectSymbols() }, null, 2));
  a.download = 'net_sniffer_symbols_' + date + '.json';
  document.body.appendChild(a); a.click(); document.body.removeChild(a);
  snifferSetMsg('snifferSymbolsMsg', snifferT('snifferSymbolsExported', 'Symbols backup downloaded.'), true);
}

function snifferHandleSymbolsFile(ev) {
  var f = ev.target.files && ev.target.files[0];
  if (!f) return;
  var fr = new FileReader();
  fr.onload = function() {
    var res = snifferParseSymbolsText(fr.result);
    if (!res || !res.ok) {
      var reason = res ? res.reason : 'symbols';
      var map = {
        json: ['snifferErrJson', 'File is not valid JSON.'],
        symbols: ['snifferErrSymbols', 'File has no valid symbol list.'],
        too_many_symbols: ['snifferErrTooManySymbols', 'Too many symbols (maximum 32).'],
        symbol: ['snifferErrSymbol', 'Invalid symbol entry (protocol/type/name/unit/area).']
      };
      var m = map[reason] || map.symbol;
      snifferSetMsg('snifferSymbolsMsg', snifferT(m[0], m[1]), false);
    } else {
      snifferSetSymbols(res.symbols);
      snifferSetMsg('snifferSymbolsMsg', snifferT('snifferSymbolsLoaded', 'Symbols loaded — review and press Save to apply.'), true);
    }
    ev.target.value = '';
  };
  fr.readAsText(f);
}

function snifferSaveConfig(msgId) {
  var cfg = snifferCollectConfig();
  if (cfg.rules.length > 32) {
    snifferSetMsg(msgId, snifferT('snifferTooManyRules', 'Maximum 32 rules.'), false);
    return;
  }
  snifferSetMsg(msgId, snifferT('snifferLoading', 'Loading...'), true);
  fetch('/api/net-sniffer/config', {
    method: 'POST',
    headers: { 'Content-Type': 'application/json' },
    body: JSON.stringify(cfg)
  }).then(function(r) { return r.json(); }).then(function(d) {
    if (!d || !d.success) throw new Error('save failed');
    snifferSetMsg(msgId, snifferT('snifferSaved', 'Saved.'), true);
    snifferLoadConfig();
    snifferLoadHits();
    if (typeof snifferLoadFlows === 'function') snifferLoadFlows();
  }).catch(function() {
    snifferSetMsg(msgId, snifferT('snifferSaveError', 'Failed to save configuration.'), false);
  });
}

function snifferExportConfig() {
  return JSON.stringify({ sniffer: snifferCollectConfig() }, null, 2);
}

function snifferParseConfigText(text) {
  try {
    var raw = JSON.parse(String(text || ''));
    var cfg = (raw && raw.sniffer) ? raw.sniffer : raw;
    if (!cfg || typeof cfg !== 'object' || !Array.isArray(cfg.rules)) return { ok: false, reason: 'rules' };
    if (cfg.rules.length > 32) return { ok: false, reason: 'too_many' };
    var validIp = function(s) {
      if (!s) return true;
      var m = /^(\d{1,3})\.(\d{1,3})\.(\d{1,3})\.(\d{1,3})$/.exec(s);
      if (!m) return false;
      for (var k = 1; k <= 4; ++k) { if (Number(m[k]) > 255) return false; }
      return true;
    };
    var rules = [];
    for (var i = 0; i < cfg.rules.length; ++i) {
      var r = cfg.rules[i];
      if (!r || typeof r !== 'object') return { ok: false, reason: 'rules' };
      var proto = Number(r.protocol);
      if (proto !== 1 && proto !== 2) return { ok: false, reason: 'protocol' };
      var label = String(r.label === undefined ? '' : r.label).trim();
      if (!label) return { ok: false, reason: 'label' };
      var peer = String(r.peer === undefined ? '' : r.peer).trim();
      if (!validIp(peer)) return { ok: false, reason: 'peer' };
      var num = function(v, fb) { var n = Number(v); return isNaN(n) ? fb : n; };
      var unitId = Math.round(num(r.unit_id, 0));
      if (unitId < 0 || unitId > 255) return { ok: false, reason: 'unit_id' };
      var area = Math.round(num(r.area, 0));
      if (area !== 0 && area !== 129 && area !== 130 && area !== 131 && area !== 132) return { ok: false, reason: 'area' };
      var isModbus = proto === 1;
      rules.push({
        protocol: proto,
        peer: peer,
        db: isModbus ? 0 : Math.max(0, Math.round(num(r.db, 0))),
        addr: Math.max(0, Math.round(num(r.addr, 0))),
        addr_word: isModbus ? false : !!r.addr_word,
        unit_id: isModbus ? unitId : 0,
        area: isModbus ? 0 : area,
        symbol: String(r.symbol === undefined ? '' : r.symbol).trim(),
        direction: Math.max(0, Math.min(2, Math.round(num(r.direction, 0)))),
        label: label,
        unit: String(r.unit === undefined ? '' : r.unit).trim(),
        scale: num(r.scale, 1),
        bias: num(r.bias, 0)
      });
    }
    var symRes = snifferNormalizeSymbols(cfg.symbols || []);
    if (!symRes.ok) return { ok: false, reason: symRes.reason };
    var epRes = snifferNormalizeEndpoints(cfg.endpoints || []);
    if (!epRes.ok) return { ok: false, reason: 'endpoint' };
    return {
      ok: true,
      cfg: {
        enabled: cfg.enabled !== false,
        raw_csv: !!cfg.raw_csv,
        daily_csv: cfg.daily_csv !== false,
        rules: rules,
        symbols: symRes.symbols,
        endpoints: epRes.endpoints
      }
    };
  } catch (e) {
    return { ok: false, reason: 'json' };
  }
}

function snifferBackupConfig() {
  var now = new Date();
  var pad = function(n) { return (n < 10 ? '0' : '') + String(n); };
  var date = String(now.getFullYear()) + '-' + pad(now.getMonth() + 1) + '-' + pad(now.getDate());
  var a = document.createElement('a');
  a.href = 'data:application/json;charset=utf-8,' + encodeURIComponent(snifferExportConfig());
  a.download = 'net_sniffer_config_' + date + '.json';
  document.body.appendChild(a);
  a.click();
  document.body.removeChild(a);
  snifferSetMsg('snifferRulesMsg', snifferT('snifferBackupOk', 'Backup downloaded.'), true);
}

function snifferLoadReasonText(reason) {
  var map = {
    json: ['snifferErrJson', 'File is not valid JSON.'],
    rules: ['snifferErrRules', 'File has no rules array.'],
    too_many: ['snifferErrTooMany', 'Too many rules (maximum 32).'],
    protocol: ['snifferErrProtocol', 'Rule uses an unsupported protocol.'],
    label: ['snifferErrLabel', 'Rule is missing a label.'],
    peer: ['snifferErrPeer', 'Rule has an invalid peer IPv4 address.'],
    unit_id: ['snifferErrUnitId', 'Rule has an invalid unit id (0-255).'],
    area: ['snifferErrArea', 'Rule has an invalid S7 area.'],
    symbols: ['snifferErrSymbols', 'File has no valid symbol list.'],
    too_many_symbols: ['snifferErrTooManySymbols', 'Too many symbols (maximum 32).'],
    symbol: ['snifferErrSymbol', 'Invalid symbol entry (protocol/type/name/unit/area).'],
    endpoint: ['snifferErrEndpoint', 'Invalid endpoint entry (IP/role).']
  };
  var m = map[reason] || map.json;
  return snifferT(m[0], m[1]);
}

function snifferHandleLoadFile(ev) {
  var f = ev.target.files && ev.target.files[0];
  if (!f) return;
  var fr = new FileReader();
  fr.onload = function() {
    var res = snifferParseConfigText(fr.result);
    if (!res || !res.ok) {
      snifferSetMsg('snifferRulesMsg', snifferLoadReasonText(res ? res.reason : 'json'), false);
    } else {
      snifferRenderConfig(res.cfg);
      snifferSetMsg('snifferRulesMsg', snifferT('snifferLoadedPreview', 'Configuration loaded — review and press Save to apply.'), true);
    }
    ev.target.value = '';
  };
  fr.readAsText(f);
}


var SNIFFER_ROLES = [[0, 'Auto'], [1, 'PLC'], [2, 'HMI'], [3, 'Eng'], [4, 'Other']];

function snifferNormIp(s) {
  if (!s) return true;
  var m = /^(\d{1,3})\.(\d{1,3})\.(\d{1,3})\.(\d{1,3})$/.exec(s);
  if (!m) return false;
  for (var i = 1; i <= 4; ++i) if (Number(m[i]) > 255) return false;
  return true;
}

function snifferNormalizeEndpoint(r) {
  if (!r || typeof r !== 'object') return null;
  var ip = String(r.ip === undefined ? '' : r.ip).trim();
  if (!ip || !snifferNormIp(ip)) return null;
  var role = Math.round(Number(r.role));
  if (isNaN(role) || role < 0 || role > 4) return null;
  return {
    ip: ip,
    role: role,
    name: String(r.name === undefined ? '' : r.name).trim(),
    mac: String(r.mac === undefined ? '' : r.mac).trim()
  };
}

function snifferNormalizeEndpoints(arr) {
  if (!Array.isArray(arr)) return { ok: false };
  if (arr.length > 16) return { ok: false };
  var out = [];
  for (var i = 0; i < arr.length; ++i) {
    var e = snifferNormalizeEndpoint(arr[i]);
    if (!e) return { ok: false };
    out.push(e);
  }
  return { ok: true, endpoints: out };
}

function snifferEndpointRow(e) {
  var tr = document.createElement('tr');
  function addInp(key, type, val, titleKey, titleFb, ph) {
    var cell = document.createElement('td');
    var inp = document.createElement('input');
    inp.type = type;
    inp.setAttribute('data-k', key);
    inp.value = (val === undefined || val === null) ? '' : String(val);
    inp.title = snifferT(titleKey, titleFb);
    if (ph) inp.placeholder = ph;
    cell.appendChild(inp); tr.appendChild(cell);
  }
  addInp('ip', 'text', (e && e.ip) || '', 'snifferTipEpIp', 'Endpoint IPv4 address', '192.168.1.x');
  addInp('name', 'text', (e && e.name) || '', 'snifferTipEpName', 'Friendly device name', 'PLC / HMI');
  var roleCell = document.createElement('td');
  var sel = document.createElement('select');
  sel.setAttribute('data-k', 'role');
  sel.title = snifferT('snifferTipEpRole', 'Device role');
  for (var i = 0; i < SNIFFER_ROLES.length; ++i) {
    var o = document.createElement('option');
    o.value = SNIFFER_ROLES[i][0];
    o.textContent = SNIFFER_ROLES[i][0] === 0 ? snifferT('snifferRoleAuto', 'Auto') : SNIFFER_ROLES[i][1];
    sel.appendChild(o);
  }
  sel.value = String((e && e.role) || 0);
  roleCell.appendChild(sel); tr.appendChild(roleCell);
  addInp('mac', 'text', (e && e.mac) || '', 'snifferTipEpMac', 'Optional MAC label', 'AA:BB:CC:DD:EE:FF');
  var act = document.createElement('td');
  var rm = document.createElement('button');
  rm.type = 'button'; rm.className = 'sniffer-ep-remove';
  rm.textContent = snifferT('snifferBtnRemoveRule', 'Remove');
  rm.title = snifferT('snifferTipEpRemove', 'Remove endpoint');
  rm.onclick = function() { tr.parentNode.removeChild(tr); };
  act.appendChild(rm); tr.appendChild(act);
  return tr;
}

function snifferSetEndpoints(list) {
  var body = document.getElementById('snifferEndpointsBody');
  if (!body) return;
  while (body.firstChild) body.removeChild(body.firstChild);
  list = list || [];
  for (var i = 0; i < list.length; ++i) body.appendChild(snifferEndpointRow(list[i]));
}

function snifferCollectEndpoints() {
  var rows = document.querySelectorAll('#snifferEndpointsBody tr');
  var out = [];
  for (var i = 0; i < rows.length; ++i) {
    var tr = rows[i];
    var ip = tr.querySelector('[data-k="ip"]') ? tr.querySelector('[data-k="ip"]').value.trim() : '';
    if (!ip) continue;
    var e = snifferNormalizeEndpoint({
      ip: ip,
      role: tr.querySelector('[data-k="role"]') ? tr.querySelector('[data-k="role"]').value : 0,
      name: tr.querySelector('[data-k="name"]') ? tr.querySelector('[data-k="name"]').value.trim() : '',
      mac: tr.querySelector('[data-k="mac"]') ? tr.querySelector('[data-k="mac"]').value.trim() : ''
    });
    if (e) out.push(e);
  }
  return out;
}

function snifferUpdateFlowFilterUi() {
  var info = document.getElementById('snifferFlowFilter');
  var clear = document.getElementById('snifferClearFlow');
  var active = !!(snifferState.flowClient || snifferState.flowServer);
  if (info) {
    info.style.display = active ? '' : 'none';
    info.textContent = active ? (snifferT('snifferFlowFilterLbl', 'Flow filter') + ': ' + (snifferState.flowClient || '*') + ' \\u2194 ' + (snifferState.flowServer || '*')) : '';
  }
  if (clear) clear.style.display = active ? '' : 'none';
}

function snifferApplyFlowFilter(f) {
  snifferState.flowClient = String(f.ci || '');
  snifferState.flowServer = String(f.si || '');
  snifferState.flowProtocol = (f.p === undefined) ? null : Number(f.p);
  if (snifferState.flowProtocol !== null) {
    var sel = document.getElementById('snifferProtocol');
    if (sel) sel.value = String(snifferState.flowProtocol);
    snifferState.protocol = snifferState.flowProtocol;
  }
  snifferState.offset = 0;
  snifferUpdateFlowFilterUi();
  snifferShowTab('values');
  snifferLoadValues();
}

function snifferRenderFlows(d) {
  var body = document.getElementById('snifferFlowsBody');
  if (!body) return;
  while (body.firstChild) body.removeChild(body.firstChild);
  var flows = (d && d.flows) || [];
  if (!flows.length) {
    var tr0 = document.createElement('tr');
    var td0 = document.createElement('td');
    td0.colSpan = 6;
    td0.textContent = snifferT('snifferNoFlows', 'No active flows. Enable the sniffer and generate traffic.');
    tr0.appendChild(td0); body.appendChild(tr0);
    return;
  }
  for (var i = 0; i < flows.length; ++i) {
    var f = flows[i];
    var tr = document.createElement('tr');
    tr.className = 'flow-row';
    tr.title = snifferT('snifferTipFlowRow', 'Click to filter Observed values by this flow');
    var cTxt = (f.cn || f.ci || '?') + ':' + String(f.cp || 0) + (f.cr ? ' (' + f.cr + ')' : '');
    var sTxt = (f.sn || f.si || '?') + ':' + String(f.sp || 0) + (f.sr ? ' (' + f.sr + ')' : '');
    var cells = [cTxt, sTxt, snifferFlowProtoText(f),
                 String(f.rq || 0) + ' / ' + String(f.rs || 0),
                 String(f.by || 0), String(f.l1 || 0) + ' ms'];
    for (var j = 0; j < cells.length; ++j) {
      var td = document.createElement('td');
      td.textContent = cells[j];
      if (j >= 2) td.className = 'mono';
      tr.appendChild(td);
    }
    tr.onclick = (function(flow) { return function() { snifferApplyFlowFilter(flow); }; })(f);
    body.appendChild(tr);
  }
}

function snifferLoadFlows() {
  fetch('/api/net-sniffer/flows', { cache: 'no-store' }).then(function(r) {
    return r.json();
  }).then(function(d) {
    snifferRenderFlows(d);
  }).catch(function() {
    snifferSetMsg('snifferFlowsMsg', snifferT('snifferFlowsError', 'Failed to load active flows.'), false);
  });
}

function snifferAddSymbolFromValue(v) {
  if (!v) return;
  var proto = Number(v.p || 0);
  if (proto !== 1 && proto !== 2 && proto !== 3) proto = 2;
  var addr = (proto === 2) ? Number(v.o || 0) : Number(v.ad || 0);
  var name = 'sym_' + (proto === 2 ? ('db' + (v.db || 0) + '_o' + addr) : ('a' + addr));
  var symbol = {
    protocol: proto, db: v.db || 0, addr: addr, addr_word: false,
    unit_id: (proto === 1) ? (v.u || 0) : 0,
    area: (proto === 2) ? (v.a || 0) : 0,
    type: (v.dl && v.dl > 2) ? 7 : 4,
    name: name,
    unit: '', comment: '', log_daily: false, scale: 1, bias: 0
  };
  var body = document.getElementById('snifferSymbolsBody');
  if (!body) return;
  if (body.querySelectorAll('tr').length >= 32) {
    snifferSetMsg('snifferMsg', snifferT('snifferErrTooManySymbols', 'Too many symbols (maximum 32).'), false);
    return;
  }
  body.appendChild(snifferSymRow(symbol));
  snifferShowTab('symbols');
  snifferSetMsg('snifferSymbolsMsg', snifferT('snifferSymCreated', 'Symbol created from observed value — review and press Save.'), true);
}

function snifferLearnFromDevices() {
  fetch('/api/net-sniffer/learn', { cache: 'no-store' }).then(function(r) {
    return r.json();
  }).then(function(d) {
    var learned = (d && d.symbols) || [];
    if (!learned.length) {
      snifferSetMsg('snifferSymbolsMsg', snifferT('snifferLearnEmpty', 'No enabled S7/Modbus/Omron registers found in config.'), false);
      return;
    }
    var existing = snifferCollectSymbols();
    var seen = {};
    for (var i = 0; i < existing.length; ++i) seen[existing[i].protocol + ':' + existing[i].db + ':' + existing[i].addr] = 1;
    var merged = existing.slice();
    for (var j = 0; j < learned.length; ++j) {
      var s = snifferNormalizeSymbol(learned[j]);
      if (!s) continue;
      var k = s.protocol + ':' + s.db + ':' + s.addr;
      if (!seen[k]) { seen[k] = 1; merged.push(s); }
      if (merged.length >= 32) break;
    }
    snifferSetSymbols(merged);
    snifferSetMsg('snifferSymbolsMsg', snifferT('snifferLearned', 'Imported symbols from device config — review and press Save.'), true);
  }).catch(function() {
    snifferSetMsg('snifferSymbolsMsg', snifferT('snifferLearnError', 'Failed to import symbols from device config.'), false);
  });
}

function snifferRulesFromAllSymbols() {
  var symbols = snifferCollectSymbols();
  var body = document.getElementById('snifferRulesBody');
  if (!body) return;
  var added = 0;
  for (var i = 0; i < symbols.length; ++i) {
    if (body.querySelectorAll('tr').length >= 32) break;
    var s = symbols[i];
    body.appendChild(snifferRuleRow({
      protocol: s.protocol, peer: '', db: s.db, addr: s.addr, addr_word: s.addr_word,
      unit_id: s.unit_id, area: s.area, symbol: s.name, direction: 0,
      label: s.name, unit: s.unit, scale: s.scale, bias: s.bias
    }, 0));
    added++;
  }
  snifferSetMsg('snifferSymbolsMsg', snifferT('snifferRulesAdded', 'Rules created for symbols — press Save in Match rules to apply.'), added > 0);
}

function snifferInitConfig() {
  var add = document.getElementById('snifferAddRule');
  if (add) add.addEventListener('click', function() {
    var body = document.getElementById('snifferRulesBody');
    if (!body) return;
    if (body.querySelectorAll('tr').length >= 32) {
      snifferSetMsg('snifferRulesMsg', snifferT('snifferTooManyRules', 'Maximum 32 rules.'), false);
      return;
    }
    body.appendChild(snifferRuleRow({ protocol: 2, peer: '', db: 0, addr: 0, addr_word: false, unit_id: 0, area: 0, label: '', unit: '', scale: 1, bias: 0 }, 0));
  });
  var symDailyOn = document.getElementById('snifferSymDailyOn');
  if (symDailyOn) symDailyOn.addEventListener('click', function() { snifferToggleAllDaily(true); });
  var symDailyOff = document.getElementById('snifferSymDailyOff');
  if (symDailyOff) symDailyOff.addEventListener('click', function() { snifferToggleAllDaily(false); });
  var symBody = document.getElementById('snifferSymbolsBody');
  if (symBody) symBody.addEventListener('change', function(ev) {
    if (ev && ev.target && ev.target.getAttribute && ev.target.getAttribute('data-k') === 'log_daily') snifferUpdateSymDailyCount();
  });
  var saveLog = document.getElementById('snifferSaveLogging');
  if (saveLog) saveLog.addEventListener('click', function() { snifferSaveConfig('snifferCfgMsg'); });
  var saveRules = document.getElementById('snifferSaveRules');
  if (saveRules) saveRules.addEventListener('click', function() { snifferSaveConfig('snifferRulesMsg'); });
  var backup = document.getElementById('snifferBackupCfg');
  if (backup) backup.addEventListener('click', snifferBackupConfig);
  var loadBtn = document.getElementById('snifferLoadCfg');
  var loadFile = document.getElementById('snifferLoadFile');
  if (loadBtn && loadFile) loadBtn.addEventListener('click', function() { loadFile.click(); });
  if (loadFile) loadFile.addEventListener('change', snifferHandleLoadFile);
  var hitsBtn = document.getElementById('snifferHitsRefresh');
  if (hitsBtn) hitsBtn.addEventListener('click', snifferLoadHits);
  var addSym = document.getElementById('snifferAddSymbol');
  if (addSym) addSym.addEventListener('click', function() {
    var body = document.getElementById('snifferSymbolsBody');
    if (!body) return;
    if (body.querySelectorAll('tr').length >= 32) {
      snifferSetMsg('snifferSymbolsMsg', snifferT('snifferErrTooManySymbols', 'Too many symbols (maximum 32).'), false);
      return;
    }
    body.appendChild(snifferSymRow({ protocol: 2, db: 0, addr: 0, addr_word: false, unit_id: 0, area: 0, type: 0, name: '', unit: '', scale: 1, bias: 0, comment: '' }));
  });
  var saveSym = document.getElementById('snifferSaveSymbols');
  if (saveSym) saveSym.addEventListener('click', function() { snifferSaveConfig('snifferSymbolsMsg'); });
  var exportSym = document.getElementById('snifferExportSymbols');
  if (exportSym) exportSym.addEventListener('click', snifferExportSymbols);
  var importSym = document.getElementById('snifferImportSymbols');
  var symFile = document.getElementById('snifferSymbolsFile');
  if (importSym && symFile) importSym.addEventListener('click', function() { symFile.click(); });
  if (symFile) symFile.addEventListener('change', snifferHandleSymbolsFile);
  var learnBtn = document.getElementById('snifferLearnSymbols');
  if (learnBtn) learnBtn.addEventListener('click', snifferLearnFromDevices);
  var rulesAllBtn = document.getElementById('snifferRulesFromSymbols');
  if (rulesAllBtn) rulesAllBtn.addEventListener('click', snifferRulesFromAllSymbols);
  var addEpBtn = document.getElementById('snifferAddEndpoint');
  if (addEpBtn) addEpBtn.addEventListener('click', function() {
    var body = document.getElementById('snifferEndpointsBody');
    if (!body) return;
    if (body.querySelectorAll('tr').length >= 16) {
      snifferSetMsg('snifferEndpointsMsg', snifferT('snifferErrTooManyEndpoints', 'Too many endpoints (maximum 16).'), false);
      return;
    }
    body.appendChild(snifferEndpointRow({ ip: '', name: '', role: 0, mac: '' }));
  });
  var saveEpBtn = document.getElementById('snifferSaveEndpoints');
  if (saveEpBtn) saveEpBtn.addEventListener('click', function() { snifferSaveConfig('snifferEndpointsMsg'); });
  var refreshFlowsBtn = document.getElementById('snifferRefreshFlows');
  if (refreshFlowsBtn) refreshFlowsBtn.addEventListener('click', snifferLoadFlows);
  var clearFlowBtn = document.getElementById('snifferClearFlow');
  if (clearFlowBtn) clearFlowBtn.addEventListener('click', function() {
    snifferState.flowClient = ''; snifferState.flowServer = ''; snifferState.flowProtocol = null;
    snifferUpdateFlowFilterUi(); snifferState.offset = 0; snifferLoadValues();
  });
}

window.addEventListener('load', snifferInit);
</script>
)HTML";
