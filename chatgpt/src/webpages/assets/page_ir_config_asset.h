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
.ir-cfg .btn{min-height:36px;border-radius:18px;padding:0 18px;display:inline-flex;align-items:center;justify-content:center;gap:6px}
.ir-cfg .actions .btn{background:#1d4ed8;border-color:#60a5fa;color:#fff}
.ir-cfg .savebar{display:flex;justify-content:center;align-items:center;flex-direction:column;gap:8px;margin-top:18px}
.ir-cfg .savebar .btn{width:100%;max-width:620px;height:44px;border-radius:22px;font-weight:700}
.ir-cfg .btn-del{width:30px!important;height:30px!important;min-height:30px!important;border-radius:50%!important;padding:0!important;background:#991b1b!important;border:1px solid #ef4444!important;color:#fff!important}
.ir-cfg td.act{text-align:center;white-space:nowrap;width:54px}
.ir-cfg td.act .btn{display:flex;margin:2px auto}
.ir-cfg .btn-ic{width:30px!important;height:30px!important;min-height:30px!important;border-radius:50%!important;padding:0!important;background:#1d4ed8!important;border:1px solid #60a5fa!important;color:#fff!important}
.ir-cfg #irSmartImport{background:#047857!important;border-color:#10b981!important;width:100%;max-width:360px}
.ir-cfg .ir-smart-preview{margin:6px 0 4px;padding:8px 10px;border:1px solid #1e40af;border-radius:6px;background:#0b1930;font-size:12px;color:#cbd5e1;line-height:1.45;overflow-wrap:anywhere}
.ir-cfg .btn-sm{width:30px!important;height:30px!important;min-height:30px!important;border-radius:50%!important;padding:0!important}
.ir-cfg table{width:100%;border-collapse:collapse;font-size:12px}
.ir-cfg th,.ir-cfg td{padding:6px 8px;border-bottom:1px solid #334155;text-align:left}
.ir-cfg .empty{color:#94a3b8;text-align:center}
.ir-cfg .tabs{display:flex;gap:8px;flex-wrap:wrap;margin:12px 0}
.ir-cfg .tab-btn{padding:8px 14px;border-radius:8px;border:1px solid #334155;background:#1e293b;color:#cbd5e1;cursor:pointer;font-size:13px}
.ir-cfg .tab-btn.active{background:#1e40af;color:#fff;border-color:#1e40af}
.ir-cfg .tab-pane{display:none}.ir-cfg .tab-pane.active{display:block}
</style>
<main class='page ir-cfg'><div class='wrap'>
  <div class='actions' style='margin-top:0;margin-bottom:10px;display:flex;justify-content:center;flex-wrap:wrap;gap:10px'>
    <a href='/' class='btn' data-i18n='btnHome' title='Go to home page' data-i18n-title='otaTipHome'>🏠 Home</a>
  </div>
  <h1 data-i18n='irConfigPageTitle'>⚙️ IR Configuration</h1>
  <div class='sub' data-i18n='irBrandSubtitle'>IR Automation Node</div>
  <p class='hint' data-i18n='irConfigSharedHint'>Shared IR configuration: learned commands, saved profiles, temperature control, schedules and holidays consumed by IR Climate and future IR pages.</p>

  <div class='tabs'>
    <button class='tab-btn active' type='button' data-cfgtab='cfg-learn' data-i18n='irTabLearning' title='Learning' data-i18n-title='irTabLearning'>📡 Learning</button>
    <button class='tab-btn' type='button' data-cfgtab='cfg-smartir' data-i18n='irTabSmartir' title='SmartIR' data-i18n-title='irTabSmartir'>⬇️ SmartIR</button>
    <button class='tab-btn' type='button' data-cfgtab='cfg-remotes' data-i18n='irTabSavedProfiles' title='Saved profiles' data-i18n-title='irTabSavedProfiles'>💾 Saved profiles</button>
  </div>
  <div id='cfg-learn' class='section-box tab-pane active'>
    <h2 class='section-title' data-i18n='irAcIrTitle'>📡 Learn IR command</h2>
    <p class='hint' data-i18n='irLearnHelp'>1. Enter the learned profile name. 2. Write what the button does. 3. Press Learn and point the remote at the receiver. 4. Press Stop. 5. Press Save in this tab to store it.</p>
    <div class='form-actions'>
      <button id='irLearnStart' class='btn' type='button' data-i18n='irBtnLearnStart' title='⏺️ Learn' data-i18n-title='irBtnLearnStart'>⏺️ Learn</button>
      <button id='irLearnStop' class='btn' type='button' data-i18n='irBtnLearnStop' title='⏹️ Stop' data-i18n-title='irBtnLearnStop'>⏹️ Stop</button>
    </div>
    <div class='form-grid'>
      <div class='form-item'><label for='irLearnName' data-i18n='irLearnProfileLbl'>Learned profile name</label><input id='irLearnName' type='text' maxlength='24' placeholder='profile_name' data-i18n-placeholder='irLearnNamePh' title='Learned profile name' data-i18n-title='irLearnProfileLbl'></div>
      <div class='form-item'><label for='irLearnBtn' data-i18n='irLearnBtnLbl'>What the button does</label><input id='irLearnBtn' type='text' maxlength='32' placeholder='e.g. Power on' data-i18n-placeholder='irLearnBtnPh' title='Describe what the remote button does' data-i18n-title='irLearnBtnLbl'></div>
    </div>
    <div class='hint' id='irLearnMsg'></div>
    <div class='table-wrap'><table><thead><tr><th data-i18n='irTblName'>Name</th><th data-i18n='irTblButton'>What it does</th><th data-i18n='irTblCount'>Timings</th><th></th></tr></thead><tbody id='irLearnBody'><tr><td colspan='4' class='empty' data-i18n='irNoLearned'>No learned commands.</td></tr></tbody></table></div>
    <div class='savebar'><button id='irLearnSave' class='btn btn-primary' type='button' data-i18n='irBtnSave' title='💾 Save' data-i18n-title='irBtnSave'>💾 Save</button></div>
  </div>

  <div id='cfg-smartir' class='section-box tab-pane'>
    <h2 class='section-title' data-i18n='irSmartTitle'>SmartIR import</h2>
    <p class='hint' data-i18n='irSmartHint'>Pick a SmartIR profile from GitHub by brand and models before importing; Import saves the web profile immediately (code + name).</p>
    <div class='form-grid'>
      <div class='form-item'><label for='irSmartType' data-i18n='irSmartTypeLbl'>Type</label><select id='irSmartType' title='SmartIR type' data-i18n-title='irSmartTypeLbl'><option value='climate' data-i18n='irTabAcIr'>A/C &amp; IR</option><option value='fan' data-i18n='irSmartTypeFan'>Fan</option><option value='light' data-i18n='irSmartTypeLight'>Light</option><option value='media_player' data-i18n='irSmartTypeMedia'>TV / Media player</option></select></div>
      <div class='form-item'><label for='irSmartFilter' data-i18n='irSmartFilterLbl'>Search device</label><input id='irSmartFilter' type='search' maxlength='48' autocomplete='off' placeholder='Brand or model…' data-i18n-placeholder='irSmartFilterPh' title='Filter SmartIR codes by brand or model' data-i18n-title='irSmartFilterLbl'></div>
      <div class='form-item'><label for='irSmartCode' data-i18n='irSmartCodeLbl'>SmartIR code (GitHub)</label><select id='irSmartCode' title='SmartIR code from GitHub (brand and models shown)' data-i18n-title='irSmartCodeLbl'><option value=''>--</option></select></div>
      <div class='form-item'><label for='irSmartName' data-i18n='irSmartNameLbl'>Profile name (optional)</label><input id='irSmartName' type='text' maxlength='24' placeholder='daikin_sala' title='Profile name (optional)' data-i18n-title='irSmartNameLbl'></div>
    </div>
    <div id='irSmartPreview' class='ir-smart-preview' role='status' aria-live='polite' data-i18n='irSmartPreviewNone'>Select a code to see its brand, models and code before importing.</div>
    <div class='form-actions'><button id='irSmartRefresh' class='btn' type='button' data-i18n='irSmartRefreshBtn' title='Refresh SmartIR GitHub list' data-i18n-title='irSmartRefreshBtn'>🔄 Refresh list</button><button id='irSmartImport' class='btn btn-primary' type='button' data-i18n='irSmartImportBtn' title='Import SmartIR' data-i18n-title='irSmartImportBtn'>⬇️ Import SmartIR</button><span id='irSmartMsg' class='hint'></span></div>
    <details><summary data-i18n='irSmartUrlTitle'>Or import from URL</summary>
      <div class='form-grid'>
        <div class='form-item'><label for='irSmartUrl' data-i18n='irSmartUrlLbl'>SmartIR JSON URL</label><input id='irSmartUrl' type='url' placeholder='https://raw.githubusercontent.com/smartHomeHub/SmartIR/master/codes/climate/1100.json' title='SmartIR JSON URL' data-i18n-title='irSmartUrlLbl'></div>
      </div>
    </details>
    <div class='table-wrap'><table><thead><tr><th data-i18n='irTblName'>Name</th><th data-i18n='irTblManufacturer'>Manufacturer</th><th data-i18n='irTblModel'>Model</th><th></th></tr></thead><tbody id='irSmartBody'><tr><td colspan='4' class='empty' data-i18n='irSmartEmpty'>No SmartIR profiles imported.</td></tr></tbody></table></div>
  </div>

  <div id='cfg-remotes' class='section-box tab-pane'>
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
    <div class='savebar'><button id='irRemSave' class='btn btn-primary' type='button' data-i18n='irBtnSave' title='💾 Save' data-i18n-title='irBtnSave'>💾 Save</button><span id='irRemSaveMsg' class='hint'></span></div>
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
        html += '<tr><td>' + nm + '</td><td>' + (it.button || '') + '</td><td>' + (it.count || 0) + '</td><td class="act">' +
          '<button class="btn btn-ic ir-learn-send" type="button" data-name="' + nm + '" title="' + sendT + '" data-i18n-title="irBtnSend">&#128228;</button>' +
          '<button class="btn btn-del ir-learn-del" type="button" data-name="' + nm + '" title="' + delT + '" data-i18n-title="irRemove">&#128465;&#65039;</button></td></tr>';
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
        html += '<tr><td>' + nm + '</td><td>' + (arr[i].brand || 'haier') + '</td><td class="act"><button class="btn btn-del ir-rem-del" type="button" data-name="' + nm + '" title="' + delT + '" data-i18n-title="irRemove">&#128465;&#65039;</button></td></tr>';
      }
      body.innerHTML = html;
    }).catch(function () {});
  }
  function loadSmart() {
    fetch('/api/ir/smartir', { cache: 'no-store' }).then(function (r) { return r.json(); }).then(function (d) {
      var body = el('irSmartBody'); if (!body) return;
      var arr = (d && d.profiles) || [], html = '';
      if (!arr.length) { body.innerHTML = '<tr><td colspan="4" class="empty">' + tr('irSmartEmpty', 'No SmartIR profiles imported.') + '</td></tr>'; return; }
      var del = tr('irSmartDelBtn', 'Remove'), testT = tr('irSmartTestBtn', 'Test IR');
      for (var i = 0; i < arr.length; i++) {
        var it = arr[i], nm = String(it.name || '').replace(/&/g, '&amp;').replace(/"/g, '&quot;').replace(/</g, '&lt;');
        html += '<tr><td>' + nm + '</td><td>' + String(it.manufacturer || '').replace(/</g, '&lt;') + '</td><td>' + String(it.model || '').replace(/</g, '&lt;') + '</td><td class="act">' +
          '<button class="btn btn-ic ir-smart-test" type="button" data-name="' + nm + '" data-type="' + (it.type || 'climate') + '" title="' + testT + '" data-i18n-title="irSmartTestBtn">&#128228;</button>' +
          '<button class="btn btn-del ir-smart-del" type="button" data-name="' + nm + '" title="' + del + '" data-i18n-title="irSmartDelBtn">&#128465;&#65039;</button></td></tr>';
      }
      body.innerHTML = html;
    }).catch(function () {});
  }
  var catalogEntries = [];
  function catalogEsc(x) { return String(x == null ? '' : x).replace(/&/g, '&amp;').replace(/</g, '&lt;').replace(/"/g, '&quot;'); }
  function cleanMdCell(x) {
    return String(x || '')
      .replace(/<br\s*\/?>/gi, ' / ')
      .replace(/<[^>]*>/g, ' ')
      .replace(/\[([^\]]+)\]\([^)]*\)/g, '$1')
      .replace(/&nbsp;/gi, ' ').replace(/&amp;/gi, '&')
      .replace(/&mdash;/gi, '\u2014').replace(/&ndash;/gi, '\u2013')
      .replace(/&#39;|&apos;/gi, "'").replace(/&quot;/gi, '"')
      .replace(/&lt;/gi, '<').replace(/&gt;/gi, '>')
      .replace(/\s+/g, ' ').trim();
  }
  // SmartIR docs/<TYPE>.md lists brand headings + code/model tables; parse it
  // in the browser so brand and models are visible before importing.
  function parseSmartDocs(md) {
    var out = [], brand = '', lines = String(md || '').split(/\r?\n/);
    for (var i = 0; i < lines.length; i++) {
      var line = lines[i].trim();
      var h = line.match(/^####\s+(.+?)\s*$/);
      if (h) { brand = cleanMdCell(h[1]); continue; }
      var m = line.match(/\[([^\]]+)\]\([^)]*\.json\)\s*\|\s*([^|]*)/);
      if (!m) continue;
      var code = String(m[1]).trim();
      if (!code || code === 'Code') continue;
      out.push({ code: code, manufacturer: brand, model: cleanMdCell(m[2]) });
    }
    out.sort(function (a, b) {
      var c = String(a.manufacturer).localeCompare(String(b.manufacturer));
      if (c !== 0) return c;
      return String(a.model).localeCompare(String(b.model));
    });
    return out;
  }
  function smartDocType(typ) {
    if (typ === 'fan') return 'FAN';
    if (typ === 'light') return 'LIGHT';
    if (typ === 'media_player') return 'MEDIA_PLAYER';
    return 'CLIMATE';
  }
  function fillCatalog(codes) { catalogEntries = codes || []; renderCatalog(true); }
  function renderCatalog(resetSelection) {
    var sel = el('irSmartCode'); if (!sel) return;
    var prev = resetSelection ? '' : (sel.value || '');
    var q = String((el('irSmartFilter') && el('irSmartFilter').value) || '').trim().toLowerCase();
    var rows = catalogEntries.filter(function (e) {
      if (!q) return true;
      return (String(e.code) + ' ' + String(e.manufacturer || '') + ' ' + String(e.model || '')).toLowerCase().indexOf(q) >= 0;
    });
    var html = '<option value="">--</option>';
    rows.forEach(function (e) {
      var meta = [];
      if (e.manufacturer) meta.push(e.manufacturer);
      if (e.model) meta.push(e.model);
      var label = String(e.code) + (meta.length ? ' \u2014 ' + meta.join(' \u00b7 ') : '');
      html += '<option value="' + catalogEsc(e.code) + '">' + catalogEsc(label) + '</option>';
    });
    sel.innerHTML = html;
    var keep = prev && rows.some(function (e) { return String(e.code) === prev; });
    sel.value = keep ? prev : '';
    updateSmartPreview();
  }
  function updateSmartPreview() {
    var box = el('irSmartPreview'), sel = el('irSmartCode'); if (!box) return;
    var code = sel ? (sel.value || '') : '';
    if (!code) { box.textContent = tr('irSmartPreviewNone', 'Select a code to see its brand, models and code before importing.'); return; }
    var entry = null;
    for (var i = 0; i < catalogEntries.length; i++) if (String(catalogEntries[i].code) === code) { entry = catalogEntries[i]; break; }
    var parts = [tr('irSmartPreviewCode', 'Code') + ': ' + code];
    if (entry && entry.manufacturer) parts.push(tr('irSmartPreviewMfr', 'Manufacturer') + ': ' + entry.manufacturer);
    if (entry && entry.model) parts.push(tr('irSmartPreviewModel', 'Models') + ': ' + entry.model);
    box.textContent = parts.join(' \u00b7 ');
  }
  function loadCatalog() {
    var typ = el('irSmartType').value || 'climate';
    var sel = el('irSmartCode');
    if (sel) sel.innerHTML = '<option value="">...</option>';
    if (el('irSmartFilter')) el('irSmartFilter').value = '';
    var preview = el('irSmartPreview'); if (preview) preview.textContent = tr('irSmartLoading', 'Loading SmartIR list from GitHub\u2026');
    // Names come from GitHub's docs/<TYPE>.md tables in the browser (CORS);
    // the firmware endpoint remains the fallback when GitHub is unreachable.
    var docs = 'https://raw.githubusercontent.com/smartHomeHub/SmartIR/master/docs/' + smartDocType(typ) + '.md';
    fetch(docs, { cache: 'no-store' })
      .then(function (r) { if (!r.ok) throw new Error('HTTP ' + r.status); return r.text(); })
      .then(function (md) {
        var list = parseSmartDocs(md);
        if (!list.length) throw new Error('empty list');
        fillCatalog(list);
        msg('irSmartMsg', tr('irSmartLoaded', 'List loaded from GitHub (brand and models shown).'), true);
      })
      .catch(function () {
        return fetch('/api/ir/smartir/catalog?type=' + encodeURIComponent(typ) + '&offset=0&limit=80', { cache: 'no-store' })
          .then(function (r) { return r.json().then(function (j) { return { ok: r.ok, j: j }; }); })
          .then(function (o) {
            if (!o.ok || !o.j || !o.j.ok) throw new Error((o.j && o.j.msg) || 'catalog failed');
            fillCatalog((o.j.codes || []).map(function (c) { return { code: String(c), manufacturer: '', model: '' }; }));
            msg('irSmartMsg', tr('irSmartLoaded', 'List loaded from GitHub (brand and models shown).'), true);
          });
      })
      .catch(function (e) {
        fillCatalog([]);
        msg('irSmartMsg', tr('irCatalogErr', 'Could not load SmartIR list') + (e && e.message ? ': ' + e.message : ''), false);
      });
  }

  function importSmart() {
    var typ = el('irSmartType').value || 'climate';
    var code = el('irSmartCode').value || '';
    var url = code ? ('https://raw.githubusercontent.com/smartHomeHub/SmartIR/master/codes/' + typ + '/' + code + '.json') : el('irSmartUrl').value.trim();
    if (!url) { msg('irSmartMsg', tr('irSmartNeedPick', 'Pick a SmartIR code or enter a URL first.'), false); return; }
    fetch('/api/ir/smartir/import', { method: 'POST', headers: { 'Content-Type': 'application/json' }, body: JSON.stringify({ url: url, name: el('irSmartName').value.trim(), type: typ }) })
      .then(function (r) { return r.json().then(function (j) { return { ok: r.ok, j: j }; }); })
      .then(function (o) { msg('irSmartMsg', o.ok ? tr('irSaved', 'Saved.') : (o.j && o.j.msg) || tr('irSaveErr', 'Save error'), o.ok); if (o.ok) { el('irSmartUrl').value = ''; el('irSmartName').value = ''; msg('irSmartMsg', tr('irSaved', 'Saved.'), true); loadSmart(); } })
      .catch(function () { msg('irSmartMsg', tr('irSaveErr', 'Save error'), false); });
  }
  function saveLearned() {
    var name = el('irLearnName').value.trim();
    var desc = (el('irLearnBtn').value || '').trim();
    if (!name) { msg('irLearnMsg', tr('irLearnNeedName', 'Enter a learned profile name.'), false); return; }
    if (!desc) { msg('irLearnMsg', tr('irLearnNeedDesc', 'Write what the button does.'), false); return; }
    if (lastCapture < 2) { msg('irLearnMsg', tr('irLearnNoCapture', 'Capture a remote command first.'), false); return; }
    fetch('/api/ir/learn/save', { method: 'POST', headers: { 'Content-Type': 'application/json' }, body: JSON.stringify({ name: name, button: desc }) })
      .then(function (r) { return r.json().then(function (j) { return { ok: r.ok, j: j }; }); })
      .then(function (o) { if (o.ok) { lastCapture = 0; msg('irLearnMsg', tr('irSaved', 'Saved.'), true); loadLearned(); } else msg('irLearnMsg', (o.j && o.j.msg) || tr('irSaveErr', 'Save error'), false); })
      .catch(function () { msg('irLearnMsg', tr('irSaveErr', 'Save error'), false); });
  }
  function saveRemoteProfile() {
    var rname = el('irRemName').value.trim();
    if (!rname) { msg('irRemSaveMsg', tr('irRemNeedName', 'Enter a profile name.'), false); return; }
    var res = { power: el('irRemPower').value === '1', mode: el('irRemMode').value, temp_c: Math.max(16, Math.min(30, parseInt(el('irRemTemp').value || '24', 10))), fan: el('irRemFan').value, swing: false };
    fetch('/api/ir/remotes', { method: 'POST', headers: { 'Content-Type': 'application/json' }, body: JSON.stringify({ name: rname, brand: el('irRemBrand').value, state: res }) })
      .then(function (r) { return r.json().then(function (j) { return { ok: r.ok, j: j }; }); })
      .then(function (o) { msg('irRemSaveMsg', o.ok ? tr('irSaved', 'Saved.') : ((o.j && o.j.msg) || tr('irSaveErr', 'Save error')), o.ok); if (o.ok) { el('irRemName').value = ''; loadRemotes(); } })
      .catch(function () { msg('irRemSaveMsg', tr('irSaveErr', 'Save error'), false); });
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
  el('irLearnSave').addEventListener('click', saveLearned);
  el('irRemSave').addEventListener('click', saveRemoteProfile);
  var tabBtns = document.querySelectorAll('.ir-cfg .tab-btn');
  Array.prototype.forEach.call(tabBtns, function (b) {
    b.addEventListener('click', function () {
      Array.prototype.forEach.call(tabBtns, function (x) { x.classList.remove('active'); });
      var panes = document.querySelectorAll('.ir-cfg .tab-pane');
      Array.prototype.forEach.call(panes, function (x) { x.classList.remove('active'); });
      b.classList.add('active');
      var pane = el(b.getAttribute('data-cfgtab')); if (pane) pane.classList.add('active');
    });
  });
  el('irSmartImport').addEventListener('click', importSmart);
  if (el('irSmartRefresh')) el('irSmartRefresh').addEventListener('click', loadCatalog);
  if (el('irSmartType')) el('irSmartType').addEventListener('change', loadCatalog);
  if (el('irSmartFilter')) el('irSmartFilter').addEventListener('input', function () { renderCatalog(false); });
  if (el('irSmartCode')) el('irSmartCode').addEventListener('change', updateSmartPreview);
  if (el('irSmartBody')) el('irSmartBody').addEventListener('click', function (ev) {
    var b = ev.target && ev.target.closest ? ev.target.closest('.ir-smart-test') : null; if (!b) return;
    var nm = b.getAttribute('data-name'), typ = b.getAttribute('data-type') || 'climate';
    var body = typ === 'climate' ? { name: nm, mode: 'cool', fan: 'auto', temp: 24 } : { name: nm, command: 'power' };
    fetch('/api/ir/smartir/send', { method: 'POST', headers: { 'Content-Type': 'application/json' }, body: JSON.stringify(body) })
      .then(function (r) { return r.json().then(function (j) { return { ok: r.ok, j: j }; }); })
      .then(function (o) { msg('irSmartMsg', o.ok ? tr('irSmartWorks', 'IR test sent — works!') : (o.j && o.j.msg) || tr('irSmartTestFail', 'IR test failed'), o.ok); })
      .catch(function () { msg('irSmartMsg', tr('irSmartTestFail', 'IR test failed'), false); });
  });
  el('irSmartBody').addEventListener('click', function (ev) {
    var b = ev.target && ev.target.closest ? ev.target.closest('.ir-smart-del') : null; if (!b) return;
    fetch('/api/ir/smartir/delete', { method: 'POST', headers: { 'Content-Type': 'application/json' }, body: JSON.stringify({ name: b.getAttribute('data-name') }) })
      .then(function (r) { return r.json(); }).then(function (o) { if (o.ok) loadSmart(); });
  });
  loadLearned();
  loadRemotes();
  loadSmart();
  loadCatalog();
})();
</script>)IRCFG";
