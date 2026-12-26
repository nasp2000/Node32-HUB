#pragma once

#include <Arduino.h>

static const char PAGE_DUALFILE[] PROGMEM = R"RAWHTML(
<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="UTF-8">
<meta name="viewport" content="width=device-width,initial-scale=1.0,maximum-scale=1.0,user-scalable=no">
<title>Dual File Manager</title>
<style>
*{margin:0;padding:0;box-sizing:border-box}
body{background:#020617;color:#e2e8f0;font-family:system-ui,-apple-system,'Segoe UI',Roboto,sans-serif;font-size:14px;height:100vh;display:flex;flex-direction:column;overflow:hidden}
#toolbar{display:flex;align-items:center;gap:4px;padding:4px 8px;background:#0f172a;border-bottom:1px solid #1e293b;flex-wrap:wrap}
.tb-panel{display:flex;align-items:center;gap:4px;flex:1;min-width:120px}
.tb-label{color:#94a3b8;font-size:11px;font-weight:600;width:18px}
.tb-sep{width:1px;height:20px;background:#334155;margin:0 2px}
#toolbar .path-input{flex:1;min-width:60px;background:#1e293b;border:1px solid #334155;border-radius:4px;color:#e2e8f0;padding:2px 6px;font-size:12px;font-family:monospace}
#toolbar .path-input:focus{outline:none;border-color:#3b82f6}
#toolbar .btn{background:#1e293b;border:1px solid #334155;border-radius:4px;color:#e2e8f0;padding:2px 6px;font-size:12px;cursor:pointer;line-height:1.4}
#toolbar .btn:hover{background:#334155}
.sortable{cursor:pointer;-webkit-user-select:none;user-select:none;white-space:nowrap}
.sortable:hover{color:#60a5fa}
#panels{display:flex;flex:1;gap:2px;overflow:hidden}
.panel{flex:1;display:flex;flex-direction:column;background:#0f172a;border-left:3px solid transparent;overflow:hidden;transition:border-color .15s}
.panel.active{border-left-color:#3b82f6;background:#0f172a}
.panel-header{display:flex;align-items:center;gap:4px;padding:4px 6px;background:#1e293b;border-bottom:1px solid #334155;font-size:12px;color:#94a3b8}
.panel-header .stor-select{background:#0f172a;border:1px solid #334155;border-radius:3px;color:#e2e8f0;padding:2px 4px;font-size:11px;margin-left:auto}
.panel-header .refresh-btn{background:none;border:none;color:#94a3b8;cursor:pointer;padding:2px 4px;font-size:13px;border-radius:3px}
.panel-header .refresh-btn:hover{background:#334155;color:#e2e8f0}
.panel-list{flex:1;overflow-y:auto;overflow-x:hidden;font-family:monospace;font-size:13px}
.panel-list table{width:100%;border-collapse:collapse}
.panel-list tr{cursor:default}
.panel-list tr:hover{background:rgba(59,130,246,0.1)}
.panel-list tr.cursor{background:rgba(59,130,246,0.15)}
.panel-list tr.selected{background:rgba(59,130,246,0.25)}
.panel-list tr.cursor td{border-top:1px solid #3b82f6;border-bottom:1px solid #3b82f6}
.panel-list td{padding:2px 6px;white-space:nowrap;border-bottom:1px solid #1e293b}
.panel-list td:first-child{width:20px;text-align:center;color:#94a3b8}
.panel-list td:nth-child(2){width:auto;overflow:hidden;text-overflow:ellipsis}
.panel-list td:nth-child(3){width:80px;text-align:right;color:#94a3b8}
.panel-list td:nth-child(4){width:140px;text-align:right;color:#94a3b8;padding-right:8px}
.panel-footer{display:flex;align-items:center;justify-content:space-between;padding:4px 8px;background:#1e293b;border-top:1px solid #334155;font-size:11px;color:#94a3b8;min-height:24px}
#fkey-bar{display:flex;background:#0f172a;border-top:1px solid #1e293b;padding:4px 6px}
#fkey-bar table{width:100%;border-collapse:collapse}
#fkey-bar td{text-align:center;padding:4px 2px;font-size:11px;color:#94a3b8;border-right:1px solid #1e293b;cursor:pointer;white-space:nowrap}
#fkey-bar td:last-child{border-right:none}
#fkey-bar td:hover{background:#1e293b;color:#e2e8f0}
#fkey-bar .fkey{color:#60a5fa;font-weight:600}
.panel-filter{display:flex;align-items:center;padding:2px 6px;background:#1e293b;border-bottom:1px solid #334155}
.panel-filter .filter-input{flex:1;background:#0f172a;border:1px solid #334155;border-radius:3px;color:#e2e8f0;padding:2px 6px;font-size:11px;font-family:monospace}
.panel-filter .filter-input:focus{outline:none;border-color:#3b82f6}
.panel-filter .filter-clear{background:none;border:none;color:#94a3b8;cursor:pointer;padding:2px 4px;font-size:12px;border-radius:3px}
.panel-filter .filter-clear:hover{background:#334155;color:#e2e8f0}
#cmd-line{display:flex;align-items:center;background:#0f172a;border-top:1px solid #1e293b;padding:4px 8px}
#cmd-line span{color:#94a3b8;margin-right:6px;font-size:13px}
#cmd-line input{flex:1;background:#1e293b;border:1px solid #334155;border-radius:4px;color:#e2e8f0;padding:4px 8px;font-size:13px;font-family:monospace}
#cmd-line input:focus{outline:none;border-color:#3b82f6}
#toast{position:fixed;top:16px;right:16px;background:#1e293b;border:1px solid #334155;color:#e2e8f0;padding:10px 20px;border-radius:6px;font-size:13px;z-index:9999;display:none;box-shadow:0 4px 12px rgba(0,0,0,0.4);max-width:400px}
#loadingOverlay{position:fixed;top:0;left:0;width:100%;height:100%;background:rgba(2,6,23,0.7);display:none;align-items:center;justify-content:center;z-index:9998}
#loadingOverlay .spinner{width:36px;height:36px;border:3px solid #1e293b;border-top-color:#3b82f6;border-radius:50%;animation:spin .8s linear infinite}
@keyframes spin{to{transform:rotate(360deg)}}
#help-modal{position:fixed;top:0;left:0;width:100%;height:100%;background:rgba(2,6,23,0.85);z-index:9997;display:none;align-items:center;justify-content:center}
#help-modal .hm-content{background:#0f172a;border:1px solid #334155;border-radius:8px;max-width:500px;width:90%;max-height:80vh;display:flex;flex-direction:column}
#help-modal .hm-header{display:flex;align-items:center;justify-content:space-between;padding:8px 12px;border-bottom:1px solid #334155;font-size:14px;color:#e2e8f0}
#help-modal .hm-body{overflow-y:auto;padding:8px 12px;font-size:12px}
#help-modal .hm-body table{width:100%;border-collapse:collapse}
#help-modal .hm-body td,#help-modal .hm-body th{padding:3px 8px;text-align:left;border-bottom:1px solid #1e293b}
#help-modal .hm-body th{color:#60a5fa;font-weight:600;position:sticky;top:0;background:#0f172a}
#help-modal .hm-body td:first-child{color:#94a3b8;font-family:monospace;width:120px}
#help-modal .hm-body td:last-child{color:#e2e8f0}
#help-modal .hm-body tr:hover{background:rgba(59,130,246,0.1)}
#menu-bar{display:flex;align-items:center;background:#0f172a;border-bottom:1px solid #1e293b;padding:0;position:relative;min-height:26px;}
#menu-bar .menu-item{display:inline-flex;align-items:center;padding:4px 12px;color:#94a3b8;cursor:pointer;font-size:12px;border-right:1px solid #1e293b}
#menu-bar .menu-item:hover,#menu-bar .menu-item.open{background:#1e293b;color:#e2e8f0}
#menu-bar .menu-item.focused{background:#1e293b;color:#60a5fa}
#menu-dropdown{position:fixed;top:0;left:0;background:#0f172a;border:1px solid #334155;border-radius:4px;min-width:160px;z-index:9995;display:none;box-shadow:0 4px 12px rgba(0,0,0,0.4)}
#menu-dropdown .md-item{display:block;padding:6px 14px;color:#e2e8f0;font-size:12px;cursor:pointer;white-space:nowrap}
#menu-dropdown .md-item:hover{background:#1e293b;color:#60a5fa}
#menu-dropdown .md-sep{height:1px;background:#334155;margin:3px 8px}
#context-menu{position:fixed;top:0;left:0;background:#0f172a;border:1px solid #334155;border-radius:4px;min-width:170px;z-index:9994;display:none;box-shadow:0 8px 20px rgba(0,0,0,.45);padding:4px 0}
#context-menu .md-item{display:block;padding:7px 14px;color:#e2e8f0;font-size:13px;cursor:pointer;white-space:nowrap}
#context-menu .md-item:hover{background:#1e293b;color:#60a5fa}
#viewer-modal{position:fixed;top:0;left:0;width:100%;height:100%;background:rgba(2,6,23,0.85);z-index:9997;display:none;flex-direction:column}
#viewer-modal .vm-header{display:flex;align-items:center;gap:8px;padding:8px 12px;background:#0f172a;border-bottom:1px solid #334155}
#viewer-modal .vm-header span{flex:1;font-size:14px;color:#e2e8f0}
#viewer-modal .vm-header .btn{background:#1e293b;border:1px solid #334155;border-radius:4px;color:#e2e8f0;padding:4px 10px;font-size:12px;cursor:pointer}
#viewer-modal .vm-header .btn:hover{background:#334155}
#viewer-modal .vm-body{flex:1;overflow:auto;padding:12px;font-family:monospace;font-size:13px;white-space:pre-wrap;color:#e2e8f0}
#viewer-modal textarea{width:100%;height:80vh;background:#0f172a;border:1px solid #334155;color:#e2e8f0;font-family:monospace;font-size:14px;padding:10px;resize:none}
#viewer-modal textarea:focus{outline:none;border-color:#3b82f6}
@media(max-width:600px){#panels{flex-direction:column}#toolbar .path-label{display:none}#fkey-bar{overflow-x:auto;-webkit-overflow-scrolling:touch}#fkey-bar table{min-width:600px}#fkey-bar td{font-size:12px;padding:4px 8px}}
#op-overlay{position:fixed;inset:0;background:rgba(2,6,23,.72);display:none;align-items:center;justify-content:center;z-index:9996;padding:16px}
.op-box{background:#0f172a;border:1px solid #334155;border-radius:8px;padding:16px 18px;min-width:280px;max-width:min(560px,92vw);box-shadow:0 12px 32px rgba(0,0,0,.5);color:#e2e8f0}
.op-box .op-title{font-size:15px;font-weight:600;color:#e2e8f0;margin-bottom:8px}
.op-box .op-row{display:flex;gap:8px;font-size:12px;margin-top:4px;color:#cbd5e1;word-break:break-all}
.op-box .op-row .op-lbl{color:#94a3b8;min-width:78px}
.op-box .op-state{font-size:13px;color:#93c5fd;margin-top:10px}
.op-box .op-result{font-size:13px;margin-top:6px;color:#cbd5e1;word-break:break-word}
.op-box.err .op-state{color:#fca5a5}.op-box.err .op-result{color:#fecaca}
.op-box.done .op-state{color:#86efac}
.op-bar{height:6px;background:#1e293b;border-radius:3px;margin-top:10px;overflow:hidden;display:none}
.op-bar>div{height:100%;width:0%;background:#3b82f6;border-radius:3px;transition:width .15s}
.op-bar.indeterminate>div{width:35%}
#confirm-modal{position:fixed;inset:0;background:rgba(2,6,23,.78);display:none;align-items:center;justify-content:center;z-index:9995;padding:16px}
.cm-box{background:#0f172a;border:1px solid #334155;border-radius:8px;padding:16px 18px;max-width:min(420px,92vw);box-shadow:0 12px 32px rgba(0,0,0,.5);color:#e2e8f0}
.cm-box .cm-msg{font-size:13px;margin-bottom:10px;word-break:break-word;white-space:pre-line}
.cm-box input{width:100%;box-sizing:border-box;background:#1e293b;border:1px solid #334155;border-radius:4px;color:#e2e8f0;padding:6px 8px;font-size:13px;margin-bottom:10px}
.cm-box .cm-actions{display:flex;justify-content:flex-end;gap:8px}
.cm-box .btn{padding:6px 12px;font-size:13px;cursor:pointer}
</style>
</head>
<body>
<div id="toolbar">
  <div class="tb-panel" id="tb-left-p">
    <span class="tb-label">L:</span>
    <input class="path-input" id="path-input-left" spellcheck="false" placeholder="/">
    <button class="btn" id="refresh-left-btn" title="Refresh (Ctrl+R)" data-i18n-title="dfTipRefresh">&#x21bb;</button>
  </div>
  <span id="auto-refresh-indicator" style="display:none;color:#22c55e;font-size:11px;padding:0 6px;white-space:nowrap">&#x21bb; AR</span>
  <div class="tb-sep"></div>
  <div class="tb-panel" id="tb-right-p">
    <span class="tb-label">R:</span>
    <input class="path-input" id="path-input-right" spellcheck="false" placeholder="/">
    <button class="btn" id="refresh-right-btn" title="Refresh (Ctrl+R)" data-i18n-title="dfTipRefresh">&#x21bb;</button>
  </div>
</div>
<div id="panels">
  <div id="panel-left" class="panel active">
    <div class="panel-header">
      <span class="path-label" id="path-label-left">Left</span>
      <select class="stor-select" id="stor-left" title="Storage device" data-i18n-title="dfTipStorage"><option value="sd">SD</option><option value="flash">Flash</option><option value="psram">PSRAM</option><option value="usb">USB</option><option value="ftp">FTP</option></select>
      <button class="refresh-btn" id="refresh-left" title="Refresh panel" data-i18n-title="dfTipRefresh">&#x21bb;</button>
    </div>
    <div class="panel-filter"><input class="filter-input" id="filter-left" type="text" placeholder="Filter..." spellcheck="false" title="Filter files" data-i18n-title="dfTipFilter"><button class="filter-clear" id="filter-clear-left" title="Clear filter" data-i18n-title="dfTipFilterClear">&#10005;</button></div>
    <div class="panel-list" id="list-left"><div style="padding:20px;text-align:center;color:#94a3b8">Loading...</div></div>
    <div class="panel-footer" id="footer-left"><span>0 files</span><span>0 KB free</span></div>
  </div>
  <div id="panel-right" class="panel">
    <div class="panel-header">
      <span class="path-label" id="path-label-right">Right</span>
      <select class="stor-select" id="stor-right" title="Storage device" data-i18n-title="dfTipStorage"><option value="sd">SD</option><option value="flash">Flash</option><option value="psram">PSRAM</option><option value="usb">USB</option><option value="ftp">FTP</option></select>
      <button class="refresh-btn" id="refresh-right" title="Refresh panel" data-i18n-title="dfTipRefresh">&#x21bb;</button>
    </div>
    <div class="panel-filter"><input class="filter-input" id="filter-right" type="text" placeholder="Filter..." spellcheck="false" title="Filter files" data-i18n-title="dfTipFilter"><button class="filter-clear" id="filter-clear-right" title="Clear filter" data-i18n-title="dfTipFilterClear">&#10005;</button></div>
    <div class="panel-list" id="list-right"><div style="padding:20px;text-align:center;color:#94a3b8">Loading...</div></div>
    <div class="panel-footer" id="footer-right"><span>0 files</span><span>0 KB free</span></div>
  </div>
</div>
<div id="fkey-bar">
<table><tr>
<td onclick="doFKey(1)" title="Help" data-i18n-title="dfTipFKey"><span class="fkey">F1</span> Help</td>
<td onclick="doFKey(2)" title="File menu" data-i18n-title="dfTipFKey"><span class="fkey">F2</span> Menu</td>
<td onclick="doFKey(3)" title="View file" data-i18n-title="dfTipFKey"><span class="fkey">F3</span> View</td>
<td onclick="doFKey(4)" title="Edit file" data-i18n-title="dfTipFKey"><span class="fkey">F4</span> Edit</td>
<td onclick="doFKey(5)" title="Copy files" data-i18n-title="dfTipFKey"><span class="fkey">F5</span> Copy</td>
<td onclick="doFKey(6)" title="Rename or move" data-i18n-title="dfTipFKey"><span class="fkey">F6</span> RenMov</td>
<td onclick="doFKey(7)" title="Create folder" data-i18n-title="dfTipFKey"><span class="fkey">F7</span> MkDir</td>
<td onclick="doFKey(8)" title="Delete files" data-i18n-title="dfTipFKey"><span class="fkey">F8</span> Delete</td>
<td onclick="doFKey(9)" title="File menu" data-i18n-title="dfTipFKey"><span class="fkey">F9</span> Menu</td>
<td onclick="doFKey(10)" title="Exit" data-i18n-title="dfTipFKey"><span class="fkey">F10</span> Exit</td>
</tr></table>
</div>
<input type="file" id="file-upload-input" style="display:none" multiple title="Upload files" data-i18n-title="dfTipUpload">
<div id="upload-progress" style="display:none;background:#0f172a;border-top:1px solid #1e293b;padding:2px 8px;font-size:11px;color:#94a3b8">
  <span id="upload-filename"></span>
  <span id="upload-pct"></span>
  <div style="height:3px;background:#1e293b;border-radius:2px;margin-top:2px"><div id="upload-bar" style="height:100%;width:0%;background:#3b82f6;border-radius:2px;transition:width .2s"></div></div>
</div>
<div id="cmd-line"><span>&gt;</span><input id="cmd-input" type="text" placeholder="Type command or press F-keys..." autofocus title="Command line" data-i18n-title="dfTipCmd"></div>
<div id="toast"></div>
<div id="loadingOverlay"><div class="spinner"></div></div>
<div id="op-overlay" aria-hidden="true"><div class="op-box" id="op-box" role="status" aria-live="polite">
  <div class="op-title" id="op-title"></div>
  <div class="op-row" id="op-from-row"><span class="op-lbl" id="op-from-lbl"></span><span id="op-from"></span></div>
  <div class="op-row" id="op-to-row"><span class="op-lbl" id="op-to-lbl"></span><span id="op-to"></span></div>
  <div class="op-state" id="op-state"></div>
  <div class="op-bar" id="op-bar"><div id="op-bar-fill"></div></div>
  <div class="op-result" id="op-result"></div>
</div></div>
<div id="confirm-modal" role="dialog" aria-modal="true"><div class="cm-box">
  <div class="cm-msg" id="cm-msg"></div>
  <input id="cm-input" type="text" style="display:none">
  <div class="cm-actions"><button type="button" class="btn" id="cm-cancel"></button><button type="button" class="btn" id="cm-ok"></button></div>
</div></div>
<div id="menu-bar">
  <div class="menu-item" data-menu="file" title="File operations" data-i18n-title="dfTipFKey">File</div>
  <div class="menu-item" data-menu="command" title="Command options" data-i18n-title="dfTipFKey">Command</div>
  <div class="menu-item" data-menu="options" title="Sort and view options" data-i18n-title="dfTipFKey">Options</div>
  <div class="menu-item" data-menu="right" title="Storage switching" data-i18n-title="dfTipFKey">Right</div>
</div>
<div id="menu-dropdown"></div>
<div id="context-menu"></div>
<div id="viewer-modal"></div>
<div id="help-modal">
  <div class="hm-content">
    <div class="hm-header" title="Close the help" data-i18n-title="dfTipCloseHelp"><span>Dual File Manager Help</span><button class="btn" onclick="closeHelp()">Close</button></div>
    <div class="hm-body">
      <table>
        <tr><th>Key</th><th>Action</th></tr>
        <tr><td>Tab</td><td>Switch active panel</td></tr>
        <tr><td>&#8593; / &#8595;</td><td>Move cursor up/down</td></tr>
        <tr><td>PgUp / PgDn</td><td>Jump 10 lines</td></tr>
        <tr><td>Home / End</td><td>First / last entry</td></tr>
        <tr><td>Enter</td><td>Open directory or file</td></tr>
        <tr><td>Backspace</td><td>Parent directory</td></tr>
        <tr><td>Insert</td><td>Select + move cursor</td></tr>
        <tr><td>Space</td><td>Select (stay)</td></tr>
        <tr><td>+ (numpad)</td><td>Select by wildcard</td></tr>
        <tr><td>- (numpad)</td><td>Unselect by wildcard</td></tr>
        <tr><td>* (numpad)</td><td>Invert selection</td></tr>
        <tr><td>Ctrl+R</td><td>Refresh active panel</td></tr>
        <tr><td>Ctrl+L</td><td>Refresh left panel</td></tr>
        <tr><td>Ctrl+U</td><td>Swap panels</td></tr>
        <tr><td>Alt+F1</td><td>Switch storage (left)</td></tr>
        <tr><td>Alt+F2</td><td>Switch storage (right)</td></tr>
        <tr><td>F1</td><td>Help</td></tr>
        <tr><td>F3</td><td>View file</td></tr>
        <tr><td>F4</td><td>Edit file</td></tr>
        <tr><td>F5</td><td>Copy to other panel</td></tr>
        <tr><td>F6</td><td>Rename / Move</td></tr>
        <tr><td>F7</td><td>New folder</td></tr>
        <tr><td>F8</td><td>Delete</td></tr>
        <tr><td>F10</td><td>Exit</td></tr>
        <tr><td>[a-z0-9]</td><td>Quick search (NC-style)</td></tr>
      </table>
    </div>
  </div>
</div>

<script>
// === Inline utilities (standalone, no auto.js dependency) ===
function customAlert(m){var e=document.getElementById('toast');if(!e)return;e.textContent=m;e.style.display='block';clearTimeout(e._t);e._t=setTimeout(function(){e.style.display='none'},3000);}
function showLoading(){var e=document.getElementById('loadingOverlay');if(e)e.style.display='flex';}
function hideLoading(){var e=document.getElementById('loadingOverlay');if(e)e.style.display='none';}
function disableBtn(b){if(b){b.disabled=true;b.style.opacity='.55';}}
function enableBtn(b){if(b){b.disabled=false;b.style.opacity='1';}}

// === Status box + inline i18n (standalone, pt/en) ===
var DF_STATUS_I18N={
  en:{opCopy:'Copying files',opMove:'Moving / renaming',opDelete:'Deleting',opMkdir:'Creating folder',opUpload:'Uploading',opSave:'Saving file',opFrom:'From',opTo:'To',opWorking:'In progress...',opWaiting:'Waiting for storage...',opDone:'Done',opFailed:'Failed',opFileOf:'File {i} of {n}',opCopied:'Copied {n} file(s)',opCopiedFailed:'Copied {ok} of {n} file(s); {fail} failed',opDeleted:'Deleted {n} item(s)',opDeletedFailed:'Deleted {ok} of {n}; {fail} failed',opRenamed:'Renamed',opCreated:'Folder created',opUploaded:'Uploaded {n} file(s)',opSaved:'Saved',opConfirmDelete:'Delete selected item(s)?',opPromptRename:'New name:',opPromptMkdir:'Folder name:',opPromptWildcard:'Pattern:',opOk:'OK',opCancel:'Cancel',ctxView:'View',ctxEdit:'Edit',ctxCopy:'Copy',ctxDownload:'Download',ctxRename:'Rename / Move',ctxDelete:'Delete'},
  pt:{opCopy:'A copiar ficheiros',opMove:'A mover / renomear',opDelete:'A apagar',opMkdir:'A criar pasta',opUpload:'A enviar',opSave:'A guardar ficheiro',opFrom:'De',opTo:'Para',opWorking:'Em curso...',opWaiting:'A aguardar armazenamento...',opDone:'Concluído',opFailed:'Falhou',opFileOf:'Ficheiro {i} de {n}',opCopied:'{n} ficheiro(s) copiado(s)',opCopiedFailed:'Copiados {ok} de {n}; {fail} falharam',opDeleted:'{n} item(ns) apagado(s)',opDeletedFailed:'Apagados {ok} de {n}; {fail} falharam',opRenamed:'Renomeado',opCreated:'Pasta criada',opUploaded:'{n} ficheiro(s) enviado(s)',opSaved:'Guardado',opConfirmDelete:'Apagar item(ns) selecionado(s)?',opPromptRename:'Novo nome:',opPromptMkdir:'Nome da pasta:',opPromptWildcard:'Padrão:',opOk:'OK',opCancel:'Cancelar',ctxView:'Ver',ctxEdit:'Editar',ctxCopy:'Copiar',ctxDownload:'Descarregar',ctxRename:'Renomear / Mover',ctxDelete:'Apagar'}
};
function dfLang(){
  try{var c=localStorage.getItem('ui_lang_code');if(c)return c.toLowerCase().indexOf('pt')===0?'pt':'en';}catch(e){}
  var n=(typeof navigator!=='undefined'&&navigator.language)?String(navigator.language).toLowerCase():'en';
  return n.indexOf('pt')===0?'pt':'en';
}
function dfFmt(s,vars){if(!vars)return s;return String(s).replace(/\{(\w+)\}/g,function(m,k){return vars[k]!==undefined?vars[k]:m;});}
function dfT(k,vars){var d=DF_STATUS_I18N[dfLang()]||DF_STATUS_I18N.en;return dfFmt(d[k]||DF_STATUS_I18N.en[k]||k,vars);}
var _opCloseTimer=null;
function _opEl(id){return document.getElementById(id);}
function showOperation(opKey,from,to,stateKey,detail){
  clearTimeout(_opCloseTimer);_opCloseTimer=null;
  var ov=_opEl('op-overlay'),box=_opEl('op-box');if(!ov||!box)return null;
  box.className='op-box';
  _opEl('op-title').textContent=dfT(opKey);
  setOperationPaths(from,to);
  _opEl('op-state').textContent=dfT(stateKey||'opWorking');
  _opEl('op-result').textContent=detail||'';
  var bar=_opEl('op-bar');if(bar){bar.style.display='none';bar.className='op-bar';}
  ov.style.display='flex';ov.setAttribute('aria-hidden','false');
  return box;
}
function setOperationPaths(from,to){
  var fr=_opEl('op-from-row'),tr=_opEl('op-to-row');
  if(fr){if(from){_opEl('op-from-lbl').textContent=dfT('opFrom');_opEl('op-from').textContent=from;fr.style.display='flex';}else fr.style.display='none';}
  if(tr){if(to){_opEl('op-to-lbl').textContent=dfT('opTo');_opEl('op-to').textContent=to;tr.style.display='flex';}else tr.style.display='none';}
}
function updateOperation(stateKey,detail,pct){
  var box=_opEl('op-box');if(!box)return;
  if(stateKey){_opEl('op-state').textContent=dfT(stateKey);box.className='op-box'+(stateKey==='opFailed'?' err':(stateKey==='opDone'?' done':''));}
  if(detail!==undefined)_opEl('op-result').textContent=detail;
  var bar=_opEl('op-bar');if(!bar)return;
  if(typeof pct==='number'&&pct>=0){bar.style.display='block';bar.className='op-bar';_opEl('op-bar-fill').style.width=Math.max(0,Math.min(100,pct))+'%';}
  else if(pct===-1){bar.style.display='none';}
  else {bar.style.display='block';bar.className='op-bar indeterminate';_opEl('op-bar-fill').style.width='0%';}
}
function closeOperation(){clearTimeout(_opCloseTimer);_opCloseTimer=null;var ov=_opEl('op-overlay');if(ov){ov.style.display='none';ov.setAttribute('aria-hidden','true');}}
function finishOperation(ok,detail,afterClose){
  updateOperation(ok?'opDone':'opFailed',detail||'',-1);
  clearTimeout(_opCloseTimer);
  _opCloseTimer=setTimeout(function(){closeOperation();if(afterClose){try{afterClose();}catch(e){}}},ok?1200:3000);
}
var _dfRetryMs=1200,_dfMaxRetries=4,_copyPollMs=250;
function _dfJsonFetch(url,opts){
  function attempt(left){
    return fetch(url,opts).then(function(r){
      if(r.status===429){
        if(left>0)return new Promise(function(res){setTimeout(res,_dfRetryMs);}).then(function(){return attempt(left-1);});
        return {success:false,error:'HTTP 429'};
      }
      return r.json().catch(function(){return {success:false,error:'HTTP '+(r.status||0)};});
    });
  }
  return attempt(_dfMaxRetries);
}

// === Inline confirm/prompt modal (never native confirm/prompt) ===
var _cmCb=null;
function _cmClose(){var m=_opEl('confirm-modal');if(m)m.style.display='none';_cmCb=null;}
function _cmOpen(msg,defVal,isPrompt,cb){
  _cmCb=cb;
  _opEl('cm-msg').textContent=msg;
  var inp=_opEl('cm-input');inp.style.display=isPrompt?'block':'none';inp.value=defVal||'';
  _opEl('cm-cancel').textContent=dfT('opCancel');
  _opEl('cm-ok').textContent=dfT('opOk');
  var m=_opEl('confirm-modal');m.style.display='flex';
  if(isPrompt){try{inp.focus();inp.select();}catch(e){}}
}
function customConfirm(m,cb){_cmOpen(m,'',false,function(ok){if(cb)cb(ok);});}
function customPrompt(m,defVal,cb){_cmOpen(m,defVal,true,function(ok,val){if(cb)cb(ok?val:null);});}
(function(){
  var ok=_opEl('cm-ok'),no=_opEl('cm-cancel'),inp=_opEl('cm-input'),mod=_opEl('confirm-modal');
  if(!ok||!no||!inp||!mod)return;
  ok.addEventListener('click',function(){var cb=_cmCb,v=inp.value;_cmClose();if(cb)cb(true,v);});
  no.addEventListener('click',function(){var cb=_cmCb;_cmClose();if(cb)cb(false,null);});
  inp.addEventListener('keydown',function(e){if(e.key==='Enter'){e.preventDefault();ok.click();}else if(e.key==='Escape'){e.preventDefault();no.click();}});
  mod.addEventListener('click',function(e){if(e.target===mod)no.click();});
})();

// === State ===
var state={
  left:{path:'/',storage:'sd',entries:[],selected:{},sortBy:'name',sortAsc:true,cursor:0,filter:'',storageInfo:null},
  right:{path:'/',storage:'flash',entries:[],selected:{},sortBy:'name',sortAsc:true,cursor:0,filter:'',storageInfo:null},
  active:'left',
  cmdHistory:[],
  cmdIndex:-1,
  quickSearch:{left:'',right:'',ts:0}
};

// === Utilities ===
function wildcardMatch(p,s){
  var pat=p.toLowerCase();
  var str=s.toLowerCase();
  try{return new RegExp('^'+pat.replace(/\*/g,'.*').replace(/\?/g,'.')+'$').test(str);}catch(e){return str===pat;}
}
function getPanelState(){return state[state.active];}
function getVisibleIndices(side){
  var p=state[side];
  var f=p.filter?p.filter.toLowerCase():'';
  var r=[];
  for(var i=0;i<p.entries.length;i++){
    if(!f||(p.entries[i].n||'').toLowerCase().indexOf(f)>=0)r.push(i);
  }
  return r;
}
function getCursorEntry(side){
  var p=state[side];
  var v=getVisibleIndices(side);
  return v.indexOf(p.cursor)>=0?p.entries[p.cursor]:null;
}

// === Panel loading ===
var _loadReqId={left:0,right:0};
function loadPanel(side){
  var p=state[side];
  var sel=document.getElementById('stor-'+side);
  if(sel&&sel.value!==p.storage)sel.value=p.storage;
  var pi=document.getElementById('path-input-'+side);
  if(pi&&document.activeElement!==pi)pi.value=p.path;
  var url='/api/dualfile/list?path='+encodeURIComponent(p.path)+'&storage='+encodeURIComponent(p.storage);
  if(p.filter)url+='&filter='+encodeURIComponent(p.filter);
  _loadReqId[side]++;
  var reqId=_loadReqId[side];
  showLoading();
  _dfJsonFetch(url,{cache:'no-store'}).then(function(d){
    if(reqId!==_loadReqId[side])return;
    hideLoading();
    if(!d.success){customAlert('Error: '+d.error);return;}
    p.entries=d.entries||[];
    p.selected={};
    p.cursor=0;
    p.storageInfo=d.total_kb!==undefined?{total:d.total_kb,used:d.used_kb,free:d.free_kb}:null;
    renderPanel(side);
    var pi=document.getElementById('path-input-'+side);
    if(pi)pi.value=p.path;
  }).catch(function(e){if(reqId===_loadReqId[side])hideLoading();customAlert('Fetch error: '+e.message);});
}
function renderPanel(side){
  var p=state[side];
  var listEl=document.getElementById('list-'+side);
  if(!listEl)return;
  var vis=getVisibleIndices(side);
  var html='<table>';
  var so=function(f){return p.sortBy===f?(p.sortAsc?'&#9650;':'&#9660;'):'';};
  html+='<thead><tr><th style="width:20px"></th><th onclick="toggleSort(\''+side+'\',\'name\')" class="sortable">Name '+so('name')+'</th><th onclick="toggleSort(\''+side+'\',\'size\')" class="sortable" style="width:80px;text-align:right">Size '+so('size')+'</th><th onclick="toggleSort(\''+side+'\',\'time\')" class="sortable" style="width:140px;text-align:right">Date '+so('time')+'</th></tr></thead>';
  if(vis.length===0){
    if(p.entries.length===0)html+='<tr><td colspan="4" style="padding:20px;text-align:center;color:#94a3b8">(empty directory)</td></tr>';
    else html+='<tr><td colspan="4" style="padding:20px;text-align:center;color:#94a3b8">(no match for filter)</td></tr>';
    listEl.innerHTML=html;
    updateFooter(side);
    return;
  }
  // Ensure cursor points to a visible entry
  if(vis.indexOf(p.cursor)<0)p.cursor=vis[0];
  // Sort visible indices
  var sorted=vis.slice();
  sorted.sort(function(a,b){
    var ea=p.entries[a],eb=p.entries[b];
    if(ea.d&&!eb.d)return-1;
    if(!ea.d&&eb.d)return 1;
    var r=0;
    switch(p.sortBy){
      case'ext':{
        var ae=(ea.n||'').lastIndexOf('.')>=0?(ea.n||'').substring((ea.n||'').lastIndexOf('.')+1).toLowerCase():'';
        var be=(eb.n||'').lastIndexOf('.')>=0?(eb.n||'').substring((eb.n||'').lastIndexOf('.')+1).toLowerCase():'';
        r=ae<be?-1:ae>be?1:0;
        break;
      }
      case'size':r=(ea.s||0)-(eb.s||0);break;
      case'time':{
        var at=ea.t||0,bt=eb.t||0;
        r=at<bt?-1:at>bt?1:0;
        break;
      }
      default:{
        var an=(ea.n||'').toLowerCase(),bn=(eb.n||'').toLowerCase();
        r=an<bn?-1:an>bn?1:0;
        break;
      }
    }
    return p.sortAsc?r:-r;
  });
  for(var vi=0;vi<sorted.length;vi++){
    var idx=sorted[vi];
    var e=p.entries[idx];
    var isCursor=(idx===p.cursor);
    var isSel=!!p.selected[idx];
    var cls='';
    if(isSel)cls+=' selected';
    if(isCursor)cls+=' cursor';
    var name=e.n||'?';
    var icon=getEntryIcon(e);
    var sizeStr=formatSize(e.s);
    var dateStr=e.t?formatDate(e.t):'';
    html+='<tr class="'+cls+'" onclick="onRowClick(\''+side+'\','+idx+')" ondblclick="onRowDblClick(\''+side+'\','+idx+')" oncontextmenu="onRowContextMenu(\''+side+'\','+idx+',event)">';
    html+='<td>'+(isSel?'*':'&nbsp;')+'</td>';
    html+='<td>'+icon+'&nbsp;'+escHtml(name)+'</td>';
    html+='<td>'+(e.d?'':sizeStr)+'</td>';
    html+='<td>'+dateStr+'</td>';
    html+='</tr>';
  }
  html+='</table>';
  listEl.innerHTML=html;
  updateFooter(side);
}
function refreshPanel(side){
  loadPanel(side);
}

// === Footer ===
function updateFooter(side){
  var p=state[side];
  var el=document.getElementById('footer-'+side);
  if(!el)return;
  var fileCount=p.entries.filter(function(e){return !e.d;}).length;
  var dirCount=p.entries.length-fileCount;
  var html='<span>'+dirCount+' dirs, '+fileCount+' files</span>';
  var si=p.storageInfo;
  if(si&&si.free>0)html+='<span>'+formatSize(si.free*1024)+' free</span>';
  el.innerHTML=html;
}

// === Entry icon, size, date ===
function getEntryIcon(e){
  if(e.d)return'&#128193;';
  var n=e.n||'';
  var ext=n.lastIndexOf('.')>=0?n.substring(n.lastIndexOf('.')+1).toLowerCase():'';
  if(ext==='gcode'||ext==='nc'||ext==='ngc')return'&#9881;';
  if(ext==='txt'||ext==='log'||ext==='csv'||ext==='json')return'&#128196;';
  if(ext==='bin'||ext==='hex')return'&#128295;';
  if(ext==='zip'||ext==='gz'||ext==='tar')return'&#128230;';
  return'&#128206;';
}
function formatSize(s){
  if(typeof s==='undefined'||s===null)return'';
  s=Number(s);
  if(s===0)return'0 B';
  if(s<1024)return s+' B';
  if(s<1048576)return(s/1024).toFixed(1)+'KB';
  return(s/1048576).toFixed(1)+'MB';
}
function formatDate(t){
  if(!t)return'';
  var d=new Date(t*1000);
  var pad=function(n){return n<10?'0'+n:n;};
  return d.getFullYear()+'-'+pad(d.getMonth()+1)+'-'+pad(d.getDate())+' '+pad(d.getHours())+':'+pad(d.getMinutes());
}
function escHtml(s){return String(s).replace(/&/g,'&amp;').replace(/</g,'&lt;').replace(/>/g,'&gt;').replace(/"/g,'&quot;').replace(/'/g,'&#39;');}

// === Sorting ===
function sortEntries(side){
  var p=state[side];
  var arr=p.entries.slice();
  arr.sort(function(a,b){
    if(a.d&&!b.d)return-1;
    if(!a.d&&b.d)return 1;
    var r=0;
    switch(p.sortBy){
      case'ext':
        var ae=(a.n||'').lastIndexOf('.')>=0?(a.n||'').substring((a.n||'').lastIndexOf('.')+1).toLowerCase():'';
        var be=(b.n||'').lastIndexOf('.')>=0?(b.n||'').substring((b.n||'').lastIndexOf('.')+1).toLowerCase():'';
        r=ae<be?-1:ae>be?1:0;
        break;
      case'size':r=(a.s||0)-(b.s||0);break;
      case'time':
        var at=a.t||0,bt=b.t||0;
        r=at<bt?-1:at>bt?1:0;
        break;
      default:
        var an=(a.n||'').toLowerCase(),bn=(b.n||'').toLowerCase();
        r=an<bn?-1:an>bn?1:0;
        break;
    }
    return p.sortAsc?r:-r;
  });
  return arr;
}
function toggleSort(side,field){
  var p=state[side];
  if(p.sortBy===field)p.sortAsc=!p.sortAsc;
  else{p.sortBy=field;p.sortAsc=true;}
  renderPanel(side);
}

// === Row click handlers ===
function onRowClick(side,idx){
  state[side].cursor=idx;
  renderPanel(side);
}
function onRowDblClick(side,idx){
  var p=state[side];
  if(idx<0||idx>=p.entries.length)return;
  var e=p.entries[idx];
  if(e.d){
    var name=e.n;
    if(name==='..'){fetchParent(side);return;}
    var newPath=p.path;
    if(newPath!='/')newPath+='/';
    newPath+=name;
    p.path=newPath;
    p.cursor=0;
    loadPanel(side);
  }else{
    viewFile(side,idx);
  }
}
function fetchParent(side){
  var p=state[side];
  if(p.path==='/')return;
  var parent=p.path;
  if(parent.endsWith('/'))parent=parent.substring(0,parent.length-1);
  var slash=parent.lastIndexOf('/');
  p.path=slash<=0?'/':parent.substring(0,slash);
  p.cursor=0;
  loadPanel(side);
}

// === View file (F3) ===
function viewFile(side,idx){
  var p=state[side];
  if(idx<0||idx>=p.entries.length)return;
  var e=p.entries[idx];
  var path=p.path;if(path!='/')path+='/';
  path+=e.n;
  showLoading();
  _dfJsonFetch('/api/dualfile/view?path='+encodeURIComponent(path)+'&storage='+encodeURIComponent(p.storage)+'&mode=text&limit=65536',{cache:'no-store'}).then(function(d){
    hideLoading();
    if(!d.success){customAlert('Error: '+d.error);return;}
    openViewer(e.n,d.content||'',d.total_size,d.truncated,path,p.storage);
  }).catch(function(e2){hideLoading();customAlert('Fetch error: '+e2.message);});
}

// === Viewer modal ===
var _viewerPath='',_viewerStorage='',_viewerName='';
function openViewer(name,content,totalSize,truncated,path,storage){
  _viewerPath=path;_viewerStorage=storage;_viewerName=name;
  var modal=document.getElementById('viewer-modal');
  if(!modal)return;
  var html='<div class="vm-header"><span>'+escHtml(name)+' ('+formatSize(totalSize)+')</span>';
  if(truncated)html+='<span style="color:#f59e0b;font-size:12px">Truncated</span>';
  html+='<button class="btn" onclick="editViewerFile()" title="Edit this file" data-i18n-title="dfTipEdit">Edit</button>';
  var dlLink='/api/sd/download?path='+encodeURIComponent(path)+'&storage='+encodeURIComponent(storage);
  html+='<a href="'+dlLink+'" download class="btn" style="text-decoration:none;display:inline-block" target="_blank">Download</a>';
  html+='<button class="btn" onclick="closeViewer()" title="Close the viewer" data-i18n-title="dfTipCloseViewer">Close</button></div>';
  html+='<div class="vm-body"><pre>'+escHtml(content)+'</pre></div>';
  modal.innerHTML=html;
  modal.style.display='flex';
}
function closeViewer(){
  var modal=document.getElementById('viewer-modal');
  if(modal)modal.style.display='none';
}
function editViewerFile(){
  closeViewer();
  if(_viewerPath&&_viewerStorage)openEditor(_viewerName,_viewerPath,_viewerStorage);
}

// === Editor (F4) ===
var _editorVeto=false;
function openEditor(name,path,storage){
  showLoading();
  _dfJsonFetch('/api/dualfile/view?path='+encodeURIComponent(path)+'&storage='+encodeURIComponent(storage)+'&mode=text&limit=65536',{cache:'no-store'}).then(function(d){
    hideLoading();
    if(!d.success){customAlert('Error: '+d.error);return;}
    if(d.total_size>65536){
      customAlert('File too large (>64KB). Cannot edit.');
      return;
    }
    showEditorModal(name,path,storage,d.content||'',d.total_size);
  }).catch(function(e){hideLoading();customAlert('Fetch error: '+e.message);});
}
function showEditorModal(name,path,storage,content,totalSize){
  _editorVeto=false;
  var modal=document.getElementById('viewer-modal');
  if(!modal)return;
  var html='<div class="vm-header"><span>Editing: '+escHtml(name)+' ('+formatSize(totalSize)+')</span>';
  html+='<button class="btn" onclick="saveEditorFile(\''+escHtml(path)+'\',\''+storage+'\')" title="Save this file" data-i18n-title="dfTipSave">Save (Ctrl+S)</button>';
  html+='<button class="btn" onclick="closeViewer()" title="Cancel and close" data-i18n-title="dfTipCancel">Cancel (Esc)</button></div>';
  html+='<textarea id="editor-textarea">'+escHtml(content)+'</textarea>';
  modal.innerHTML=html;
  modal.style.display='flex';
  var ta=document.getElementById('editor-textarea');
  if(ta)setTimeout(function(){ta.focus();},100);
}
function saveEditorFile(path,storage){
  var ta=document.getElementById('editor-textarea');
  if(!ta)return;
  var content=ta.value;
  if(content.length>65536){customAlert('Content too large (>64KB).');return;}
  _editorVeto=true;
  showLoading();
  var body='path='+encodeURIComponent(path)+'&storage='+encodeURIComponent(storage)+'&content='+encodeURIComponent(content);
  _dfJsonFetch('/api/dualfile/write',{method:'POST',headers:{'Content-Type':'application/x-www-form-urlencoded'},body:body}).then(function(d){
    hideLoading();
    if(!d.success){customAlert('Error saving: '+d.error);return;}
    customAlert('File saved.');
    closeViewer();
    refreshPanel(state.active);
  }).catch(function(e){hideLoading();customAlert('Save error: '+e.message);});
}

// === Copy (F5) ===
function _copyEntry(srcPath,srcStor,dstFull,dstSt,onProgress){
  var body='src='+encodeURIComponent(srcPath)+'&src_storage='+encodeURIComponent(srcStor)+'&dst='+encodeURIComponent(dstFull)+'&dst_storage='+encodeURIComponent(dstSt);
  var opts={method:'POST',headers:{'Content-Type':'application/x-www-form-urlencoded'},body:body};
  if(srcStor==='ftp'||dstSt==='ftp'){
    return _dfJsonFetch('/api/dualfile/copy',opts).then(function(d){
      return (d&&d.success)?{success:true,copied:d.copied}:{success:false,error:(d&&d.error)||'copy_failed'};
    });
  }
  return _dfJsonFetch('/api/dualfile/copy-start',opts).then(function(d){
    if(d&&d.success){
      return new Promise(function(resolve){
        function poll(){
          _dfJsonFetch('/api/dualfile/copy-status',{cache:'no-store'}).then(function(s){
            if(!s){resolve({success:false,error:'copy_status_failed'});return;}
            if(s.state==='done'){if(onProgress)onProgress(s.total||s.done||0,s.total||0);resolve({success:true,copied:s.done,total:s.total});return;}
            if(s.state==='failed'||s.state==='idle'){resolve({success:false,error:s.error||'copy_failed'});return;}
            if(onProgress)onProgress(s.done||0,s.total||0);
            setTimeout(poll,_copyPollMs);
          }).catch(function(e){resolve({success:false,error:e.message});});
        }
        poll();
      });
    }
    // Older firmware without the async endpoints: fall back to the sync copy.
    if(d&&d.error==='HTTP 404'){
      return _dfJsonFetch('/api/dualfile/copy',opts).then(function(s2){
        return (s2&&s2.success)?{success:true,copied:s2.copied}:{success:false,error:(s2&&s2.error)||'copy_failed'};
      });
    }
    return {success:false,error:(d&&d.error)||'copy_failed'};
  });
}
function copySelected(){
  var side=state.active;
  var p=state[side];
  if(p.storage==='ftp'&&state[side==='left'?'right':'left'].storage==='ftp'){customAlert('FTP to FTP copy is not supported.');return;}
  var otherSide=(side==='left'?'right':'left');
  var indices=[];
  var keys=Object.keys(p.selected);
  if(keys.length>0){for(var i=0;i<keys.length;i++)indices.push(parseInt(keys[i]));}
  else if(p.entries[p.cursor])indices.push(p.cursor);
  var items=[];
  indices.forEach(function(idx){var e=p.entries[idx];if(e&&!e.d)items.push(e);});
  if(items.length===0){customAlert('No files selected.');return;}
  var srcStor=p.storage;
  var srcBasePath=p.path;
  var dstSt=state[otherSide].storage;
  var dstBasePath=state[otherSide].path;
  var capturedSide=side;
  var capturedOther=otherSide;
  var total=items.length, okCount=0, failCount=0, lastErr='', pos=0;
  function next(){
    if(pos>=total){
      finishOperation(failCount===0,
        failCount===0?dfT('opCopied',{n:okCount}):dfT('opCopiedFailed',{ok:okCount,n:total,fail:failCount})+(lastErr?' ('+lastErr+')':''),
        function(){refreshPanel(capturedSide);refreshPanel(capturedOther);});
      return;
    }
    var e=items[pos++];
    var fileNo=pos;
    var srcPath=srcBasePath;if(srcPath!='/')srcPath+='/';srcPath+=e.n;
    var dstFull=dstBasePath;if(dstFull!='/')dstFull+='/';dstFull+=e.n;
    setOperationPaths(srcPath,dstFull);
    updateOperation('opWorking',dfT('opFileOf',{i:fileNo,n:total}));
    _copyEntry(srcPath,srcStor,dstFull,dstSt,function(done,sizeTot){
      if(sizeTot>0){
        var pct=Math.round(done/sizeTot*100);
        updateOperation('opWorking',dfT('opFileOf',{i:fileNo,n:total})+' · '+formatSize(done)+' / '+formatSize(sizeTot)+' ('+pct+'%)',pct);
      }else{
        updateOperation('opWorking',dfT('opFileOf',{i:fileNo,n:total}));
      }
    }).then(function(d){
      if(d&&d.success){okCount++;}else{failCount++;lastErr=(d&&d.error)||'unknown';}
      next();
    }).catch(function(err){failCount++;lastErr=err.message;next();});
  }
  showOperation('opCopy','','','opWorking',dfT('opFileOf',{i:1,n:total}));
  next();
}

// === Rename / Move (F6) ===
function renameFile(){
  var p=getPanelState();
  var e=p.entries[p.cursor];
  if(!e)return;
  customPrompt(dfT('opPromptRename')+' '+e.n,e.n,function(newName){
    if(!newName||newName===e.n)return;
    var srcPath=p.path;if(srcPath!='/')srcPath+='/';srcPath+=e.n;
    var dstPath=p.path;if(dstPath!='/')dstPath+='/';dstPath+=newName;
    showOperation('opMove',srcPath,dstPath,'opWorking');
    var body='src='+encodeURIComponent(srcPath)+'&dst='+encodeURIComponent(dstPath)+'&cwd='+encodeURIComponent(p.path)+'&storage='+encodeURIComponent(p.storage)+'&json=1';
    _dfJsonFetch('/api/sd/rename',{method:'POST',headers:{'Content-Type':'application/x-www-form-urlencoded'},body:body}).then(function(d){
      if(d&&d.success){finishOperation(true,dfT('opRenamed'),function(){refreshPanel(p===state.left?'left':'right');});}
      else{finishOperation(false,(d&&d.error)||dfT('opFailed'));}
    }).catch(function(err){finishOperation(false,err.message);});
  });
}

// === Mkdir (F7) ===
function createDir(){
  var p=getPanelState();
  customPrompt(dfT('opPromptMkdir'),'',function(name){
    if(!name)return;
    var dst=p.path;if(dst!='/')dst+='/';dst+=name;
    showOperation('opMkdir',p.path,dst,'opWorking');
    var body='name='+encodeURIComponent(name)+'&cwd='+encodeURIComponent(p.path)+'&storage='+encodeURIComponent(p.storage)+'&json=1';
    _dfJsonFetch('/api/sd/create-dir',{method:'POST',headers:{'Content-Type':'application/x-www-form-urlencoded'},body:body}).then(function(d){
      if(d&&d.success){finishOperation(true,dfT('opCreated'),function(){refreshPanel(p===state.left?'left':'right');});}
      else{finishOperation(false,(d&&d.error)||dfT('opFailed'));}
    }).catch(function(err){finishOperation(false,err.message);});
  });
}

// === Delete (F8) ===
function deleteSelected(){
  var p=getPanelState();
  var items=[];
  var keys=Object.keys(p.selected);
  if(keys.length>0){for(var i=0;i<keys.length;i++)if(p.entries[parseInt(keys[i])])items.push(p.entries[parseInt(keys[i])]);}
  else if(p.entries[p.cursor])items.push(p.entries[p.cursor]);
  if(items.length===0){customAlert('No files selected.');return;}
  var msg=dfT('opConfirmDelete')+'\n';
  items.forEach(function(it){msg+='\n  '+(it.d?'[DIR] ':'')+it.n;});
  customConfirm(msg,function(confirmed){
    if(!confirmed)return;
    var activeSide=state.active;
    var path=p.path;
    var stor=p.storage;
    var total=items.length, okCount=0, failCount=0, lastErr='', pos=0;
    function next(){
      if(pos>=total){
        finishOperation(failCount===0,
          failCount===0?dfT('opDeleted',{n:okCount}):dfT('opDeletedFailed',{ok:okCount,n:total,fail:failCount})+(lastErr?' ('+lastErr+')':''),
          function(){refreshPanel(activeSide);});
        return;
      }
      var it=items[pos++];
      var fullPath=path;if(fullPath!='/')fullPath+='/';fullPath+=it.n;
      setOperationPaths(fullPath,'');
      updateOperation('opWorking',dfT('opFileOf',{i:pos,n:total}));
      var body='path='+encodeURIComponent(it.n)+'&cwd='+encodeURIComponent(path)+'&storage='+encodeURIComponent(stor)+'&json=1';
      _dfJsonFetch('/api/sd/delete',{method:'POST',headers:{'Content-Type':'application/x-www-form-urlencoded'},body:body}).then(function(d){
        if(d&&(d.success||d.status==='ok')){okCount++;}else{failCount++;lastErr=(d&&d.error)||'unknown';}
        next();
      }).catch(function(err){failCount++;lastErr=err.message;next();});
    }
    showOperation('opDelete',path,'','opWorking',dfT('opFileOf',{i:1,n:total}));
    next();
  });
}

// === Help modal ===
function openHelp(){
  var m=document.getElementById('help-modal');
  if(m)m.style.display='flex';
}
function closeHelp(){
  var m=document.getElementById('help-modal');
  if(m)m.style.display='none';
}

// === Swap panels (Ctrl+U) ===
function swapPanels(){
  var tmpPath=state.left.path;
  var tmpStor=state.left.storage;
  var tmpEnt=state.left.entries;
  var tmpSel=state.left.selected;
  var tmpCur=state.left.cursor;
  var tmpSB=state.left.sortBy;
  var tmpSA=state.left.sortAsc;
  var tmpSI=state.left.storageInfo;
  state.left.path=state.right.path;
  state.left.storage=state.right.storage;
  state.left.entries=state.right.entries;
  state.left.selected=state.right.selected;
  state.left.cursor=state.right.cursor;
  state.left.sortBy=state.right.sortBy;
  state.left.sortAsc=state.right.sortAsc;
  state.left.storageInfo=state.right.storageInfo;
  state.right.path=tmpPath;
  state.right.storage=tmpStor;
  state.right.entries=tmpEnt;
  state.right.selected=tmpSel;
  state.right.cursor=tmpCur;
  state.right.sortBy=tmpSB;
  state.right.sortAsc=tmpSA;
  state.right.storageInfo=tmpSI;
  renderPanel('left');
  renderPanel('right');
  var piL=document.getElementById('path-input-left');
  if(piL)piL.value=state.left.path;
  var piR=document.getElementById('path-input-right');
  if(piR)piR.value=state.right.path;
  var selL=document.getElementById('stor-left');
  if(selL)selL.value=state.left.storage;
  var selR=document.getElementById('stor-right');
  if(selR)selR.value=state.right.storage;
}

// === Cycle storage (Alt+F1 / Alt+F2) ===
function cycleStorage(side){
  var storages=['sd','flash','psram','usb','ftp'];
  var p=state[side];
  var idx=storages.indexOf(p.storage);
  idx=(idx+1)%storages.length;
  p.storage=storages[idx];
  p.path='/';
  p.entries=[];
  p.cursor=0;
  p.selected={};
  p.storageInfo=null;
  var sel=document.getElementById('stor-'+side);
  if(sel)sel.value=p.storage;
  loadPanel(side);
}

// === Selection helpers ===
function invertSelection(){
  var p=getPanelState();
  for(var i=0;i<p.entries.length;i++){
    p.selected[i]=!p.selected[i];
  }
  renderPanel(state.active);
}
function selectByWildcard(promptMsg,select){
  var p=getPanelState();
  customPrompt(promptMsg,'',function(pattern){
    if(!pattern)return;
    for(var i=0;i<p.entries.length;i++){
      p.selected[i]=select?wildcardMatch(pattern,p.entries[i].n):false;
    }
    renderPanel(state.active);
  });
}

// === Menu bar ===
var _menuOpen = null;
var _autoRefreshOn = false;
var _autoRefreshTimer = null;
function toggleAutoRefresh(){
  _autoRefreshOn=!_autoRefreshOn;
  if(_autoRefreshOn){
    _autoRefreshTimer=setInterval(function(){loadPanel('left');loadPanel('right');},30000);
    customAlert('Auto refresh ON (30s)');
  }else{
    if(_autoRefreshTimer){clearInterval(_autoRefreshTimer);_autoRefreshTimer=null;}
    customAlert('Auto refresh OFF');
  }
  updateAutoRefreshIndicator();
}
function updateAutoRefreshIndicator(){
  var el=document.getElementById('auto-refresh-indicator');
  if(!el)return;
  el.style.display=_autoRefreshOn?'':'none';
}
function uploadFile(){
  var fi=document.getElementById('file-upload-input');
  if(!fi)return;
  fi.value='';
  fi.click();
  fi.onchange=function(){
    if(!fi.files||!fi.files.length)return;
    var files=fi.files;
    var p=getPanelState();
    if(!p)return;
    var activeSide=state.active;
    var up=document.getElementById('upload-progress');
    var fnEl=document.getElementById('upload-filename');
    var pctEl=document.getElementById('upload-pct');
    var bar=document.getElementById('upload-bar');
    var done=0;
    showOperation('opUpload','','','opWorking',dfT('opFileOf',{i:1,n:files.length}));
    function refreshAfterUpload(){refreshPanel(activeSide);if(activeSide==='left')refreshPanel('right');}
    function uploadNext(){
      if(done>=files.length){
        if(up)up.style.display='none';
        finishOperation(true,dfT('opUploaded',{n:done}),refreshAfterUpload);
        return;
      }
      var f=files[done];
      var path=p.path;
      if(path!='/')path+='/';
      path+=f.name;
      setOperationPaths(f.name,path);
      updateOperation('opWorking',dfT('opFileOf',{i:done+1,n:files.length}));
      if(fnEl)fnEl.textContent='Uploading: '+f.name;
      if(pctEl)pctEl.textContent='0%';
      if(bar)bar.style.width='0%';
      if(up)up.style.display='block';
      var x=new XMLHttpRequest();
      x.upload.onprogress=function(e){
        if(e.lengthComputable){
          var pct=Math.round(e.loaded/e.total*100);
          if(pctEl)pctEl.textContent=pct+'%';
          if(bar)bar.style.width=pct+'%';
          updateOperation('opWorking',pct+'%',pct);
        }
      };
      x.onload=function(){
        var d;
        try{d=JSON.parse(x.responseText||'{}');}catch(e){d={};}
        if(d.success){
          done++;
          uploadNext();
        }else{
          if(up)up.style.display='none';
          finishOperation(false,'Upload error: '+(d.error||x.status));
        }
      };
      x.onerror=function(){if(up)up.style.display='none';finishOperation(false,'Upload failed');};
      x.open('POST','/api/dualfile/upload?path='+encodeURIComponent(path)+'&storage='+encodeURIComponent(p.storage));
      x.send(f);
    }
    uploadNext();
  };
}
function downloadEntry(side,idx){
  var p=state[side];
  if(!p||!p.entries[idx])return;
  var name=p.entries[idx].n;
  var path=p.path;if(path!='/')path+='/';path+=name;
  var dl='/api/sd/download?path='+encodeURIComponent(path)+'&storage='+encodeURIComponent(p.storage);
  window.open(dl,'_blank');
}

// === Right-click context menu on panel rows ===
var _ctxMenu=null;
function closeContextMenu(){
  _ctxMenu=null;
  var cm=document.getElementById('context-menu');
  if(cm)cm.style.display='none';
}
function openContextMenu(side,idx,x,y){
  var p=state[side];
  var e=p&&p.entries[idx];
  if(!e){closeContextMenu();return;}
  var items=[];
  if(!e.d){
    items.push({key:'ctxView',fn:function(){viewFile(side,idx);}});
    items.push({key:'ctxEdit',fn:function(){var path=p.path;if(path!='/')path+='/';path+=e.n;openEditor(e.n,path,p.storage);}});
    items.push({key:'ctxDownload',fn:function(){downloadEntry(side,idx);}});
  }
  var hasFile=!e.d;
  if(!hasFile){var ks=Object.keys(p.selected);for(var i=0;i<ks.length;i++){var se=p.entries[parseInt(ks[i])];if(se&&!se.d){hasFile=true;break;}}}
  if(hasFile)items.push({key:'ctxCopy',fn:copySelected});
  items.push({key:'ctxRename',fn:renameFile});
  items.push({key:'ctxDelete',fn:deleteSelected});
  _ctxMenu=items;
  var cm=document.getElementById('context-menu');
  if(!cm)return;
  var html='';
  for(var j=0;j<items.length;j++)html+='<div class="md-item" data-ci="'+j+'">'+escHtml(dfT(items[j].key))+'</div>';
  cm.innerHTML=html;
  cm.style.display='block';
  var vw=window.innerWidth||document.documentElement.clientWidth||1024;
  var vh=window.innerHeight||document.documentElement.clientHeight||768;
  var w=cm.offsetWidth||170,h=cm.offsetHeight||0;
  cm.style.left=Math.max(4,Math.min(x,vw-w-4))+'px';
  cm.style.top=Math.max(4,Math.min(y,vh-h-4))+'px';
  cm.onclick=function(ev){
    var t=ev.target;
    if(t&&t.getAttribute&&t.getAttribute('data-ci')!==null){
      var ci=parseInt(t.getAttribute('data-ci'),10);
      var list=_ctxMenu;
      closeContextMenu();
      if(list&&list[ci])list[ci].fn();
    }
  };
}
function onRowContextMenu(side,idx,ev){
  if(ev){if(ev.preventDefault)ev.preventDefault();if(ev.stopPropagation)ev.stopPropagation();}
  var p=state[side];
  if(!p||!p.entries[idx])return;
  var e=p.entries[idx];
  if(e.n==='..'){closeContextMenu();return;}
  state.active=side;
  var pl=document.getElementById('panel-left'),pr=document.getElementById('panel-right');
  if(pl)pl.classList.toggle('active',side==='left');
  if(pr)pr.classList.toggle('active',side==='right');
  p.cursor=idx;
  if(!p.selected[idx]){p.selected={};p.selected[idx]=true;}
  renderPanel(side);
  openContextMenu(side,idx,(ev&&ev.clientX)||0,(ev&&ev.clientY)||0);
}
document.addEventListener('click',function(e){
  var cm=document.getElementById('context-menu');
  if(!cm||cm.style.display==='none')return;
  if(!e.target.closest||!e.target.closest('#context-menu'))closeContextMenu();
});
document.addEventListener('contextmenu',function(){closeContextMenu();});
window.addEventListener('scroll',closeContextMenu,true);
window.addEventListener('resize',closeContextMenu);

var menuDefs = {
  file: [
    { label: 'View (F3)', action: function(){ var p=getPanelState(); if(p.entries[p.cursor])viewFile(state.active,p.cursor); } },
    { label: 'Edit (F4)', action: function(){ var p=getPanelState(); if(p.entries[p.cursor]&&!p.entries[p.cursor].d){var path=p.path;if(path!='/')path+='/';path+=p.entries[p.cursor].n;openEditor(p.entries[p.cursor].n,path,p.storage);}} },
    { label: 'Copy (F5)', action: copySelected },
    { label: 'Rename (F6)', action: renameFile },
    { label: 'New Folder (F7)', action: createDir },
    { label: 'Delete (F8)', action: deleteSelected },
    { label: 'Download', action: function(){ var p=getPanelState(); if(!p.entries[p.cursor])return; downloadEntry(state.active,p.cursor); } },
    { label: 'sep' },
    { label: 'Upload', action: uploadFile },
    { label: 'FTP Remote', action: function(){ var side=state.active; var p=state[side]; p.storage='ftp'; p.path='/'; p.entries=[]; p.selected={}; p.cursor=0; p.storageInfo=null; p.filter=''; loadPanel(side); } },
    { label: 'sep' },
    { label: 'Exit (F10)', action: function(){ window.close(); } }
  ],
  command: [
    { label: 'Filter', action: function(){ var side=state.active; var fi=document.getElementById('filter-'+side); if(fi){closeMenu();fi.focus();} } },
    { label: 'Swap Panels', action: swapPanels },
    { label: 'Refresh', action: function(){ loadPanel(state.active); } }
  ],
  options: [
    { label: 'Sort by Name', action: function(){ toggleSort(state.active,'name'); } },
    { label: 'Sort by Size', action: function(){ toggleSort(state.active,'size'); } },
    { label: 'Sort by Date', action: function(){ toggleSort(state.active,'time'); } },
    { label: 'Sort by Extension', action: function(){ toggleSort(state.active,'ext'); } },
    { label: 'sep' },
    { label: 'Toggle Direction', action: function(){ var p=getPanelState(); p.sortAsc=!p.sortAsc; renderPanel(state.active); } },
    { label: 'sep' },
    { label: 'Auto Refresh', action: toggleAutoRefresh }
  ],
  right: [
    { label: 'Storage Left (Alt+F1)', action: function(){ cycleStorage('left'); } },
    { label: 'Storage Right (Alt+F2)', action: function(){ cycleStorage('right'); } }
  ]
};
function openMenu(name){
  closeMenu();
  _menuOpen=name;
  var items=menuDefs[name];
  if(!items)return;
  var dd=document.getElementById('menu-dropdown');
  if(!dd)return;
  var html='';
  for(var i=0;i<items.length;i++){
    if(items[i].label==='sep')html+='<div class="md-sep"></div>';
    else html+='<div class="md-item" data-idx="'+i+'">'+escHtml(items[i].label)+'</div>';
  }
  dd.innerHTML=html;
  var els=document.querySelectorAll('#menu-bar .menu-item');
  var anchor=null;
  for(var j=0;j<els.length;j++){
    if(els[j].getAttribute('data-menu')===name){
      els[j].classList.add('open');
      anchor=els[j];
      break;
    }
  }
  dd.style.display='block';
  if(anchor){
    var rect=anchor.getBoundingClientRect();
    var w=dd.offsetWidth||160;
    var h=dd.offsetHeight||0;
    var vw=window.innerWidth||document.documentElement.clientWidth||1024;
    var vh=window.innerHeight||document.documentElement.clientHeight||768;
    dd.style.left=Math.max(8,Math.min(rect.left,vw-w-8))+'px';
    dd.style.top=(rect.bottom+h<=vh?rect.bottom:Math.max(8,rect.top-h))+'px';
  }
  dd.onclick=function(e){
    var t=e.target;
    if(t.classList.contains('md-item')){
      var idx=parseInt(t.getAttribute('data-idx'));
      var items2=menuDefs[_menuOpen];
      if(items2&&items2[idx]&&items2[idx].action){
        closeMenu();
        items2[idx].action();
      }
    }
  };
}
function closeMenu(){
  _menuOpen=null;
  var dd=document.getElementById('menu-dropdown');
  if(dd)dd.style.display='none';
  var els=document.querySelectorAll('#menu-bar .menu-item.open');
  for(var i=0;i<els.length;i++)els[i].classList.remove('open');
}
// Attach menu event listeners
var menuBarItems=document.querySelectorAll('#menu-bar .menu-item');
for(var _mi=0;_mi<menuBarItems.length;_mi++){(function(el){
  el.addEventListener('click',function(){
    var name=this.getAttribute('data-menu');
    if(_menuOpen===name)closeMenu();
    else openMenu(name);
  });
  el.addEventListener('mouseenter',function(){
    if(_menuOpen)openMenu(this.getAttribute('data-menu'));
  });
})(menuBarItems[_mi]);}
// Close menu on outside click
document.addEventListener('click',function(e){
  if(!_menuOpen)return;
  if(e.target.closest&&!e.target.closest('#menu-bar')&&!e.target.closest('#menu-dropdown'))closeMenu();
});

function doFKey(n){
  var p=getPanelState();
  switch(n){
    case 1: openHelp(); break;
    case 2: openMenu('file'); break;
    case 3: if(p.entries[p.cursor])viewFile(state.active,p.cursor); break;
    case 4: if(p.entries[p.cursor]&&!p.entries[p.cursor].d){var path=p.path;if(path!='/')path+='/';path+=p.entries[p.cursor].n;openEditor(p.entries[p.cursor].n,path,p.storage);}else customAlert('Select a file to edit.'); break;
    case 5: copySelected(); break;
    case 6: renameFile(); break;
    case 7: createDir(); break;
    case 8: deleteSelected(); break;
    case 9: openMenu('file'); break;
    case 10: window.close(); break;
  }
}

// === Keyboard navigation + quick search ===
document.addEventListener('keydown',function(e){
  if(e.ctrlKey||e.altKey||e.metaKey){
    if(e.ctrlKey&&e.key==='r'){e.preventDefault();loadPanel(state.active);return;}
    if(e.ctrlKey&&e.key==='s'){e.preventDefault();saveEditorFile(_viewerPath,_viewerStorage);return;}
    if(e.ctrlKey&&e.key==='l'){e.preventDefault();loadPanel('left');return;}
    if(e.ctrlKey&&(e.key==='u'||e.key==='U')){e.preventDefault();swapPanels();return;}
    if(e.altKey&&e.key==='F1'){e.preventDefault();cycleStorage('left');return;}
    if(e.altKey&&e.key==='F2'){e.preventDefault();cycleStorage('right');return;}
    return;
  }
  // Function keys work even while an input has focus (e.g. autofocused command line)
  if(e.key&&/^F([1-9]|10)$/.test(e.key)){
    e.preventDefault();
    doFKey(parseInt(e.key.substring(1),10));
    return;
  }
  // Quick search: printable chars when not focused on input
  if(e.target&&(e.target.tagName==='INPUT'||e.target.tagName==='TEXTAREA'))return;
  if(e.key.length===1){
    var pc=e.key.charCodeAt(0);
    if(pc>=32&&pc<=126&&!(e.key===' ')){
      e.preventDefault();
      var now=Date.now();
      var p=getPanelState();
      if(!p)return;
      if(now-state.quickSearch.ts>1000)state.quickSearch[state.active]='';
      state.quickSearch[state.active]+=e.key.toLowerCase();
      state.quickSearch.ts=now;
      var q=state.quickSearch[state.active];
      for(var i=0;i<p.entries.length;i++){
        if((p.entries[i].n||'').toLowerCase().indexOf(q)===0){
          p.cursor=i;renderPanel(state.active);return;
        }
      }
      return;
    }
  }
  var p=getPanelState();
  if(!p)return;
  var handled=true;
  switch(e.key){
    case'Tab':
      e.preventDefault();
      state.active=(state.active==='left'?'right':'left');
      document.getElementById('panel-left').classList.toggle('active',state.active==='left');
      document.getElementById('panel-right').classList.toggle('active',state.active==='right');
      break;
    case'ArrowUp':{
      var vis=getVisibleIndices(state.active);
      var pos=vis.indexOf(p.cursor);
      if(pos>0)p.cursor=vis[pos-1];
      renderPanel(state.active);
      break;
    }
    case'ArrowDown':{
      var vis=getVisibleIndices(state.active);
      var pos=vis.indexOf(p.cursor);
      if(pos<vis.length-1)p.cursor=vis[pos+1];
      renderPanel(state.active);
      break;
    }
    case'PageUp':{
      var vis=getVisibleIndices(state.active);
      var pos=vis.indexOf(p.cursor);
      pos=Math.max(0,pos-10);
      p.cursor=vis[pos];
      renderPanel(state.active);
      break;
    }
    case'PageDown':{
      var vis=getVisibleIndices(state.active);
      var pos=vis.indexOf(p.cursor);
      pos=Math.min(vis.length-1,pos+10);
      p.cursor=vis[pos];
      renderPanel(state.active);
      break;
    }
    case'Home':{
      var vis=getVisibleIndices(state.active);
      p.cursor=vis.length>0?vis[0]:0;
      renderPanel(state.active);
      break;
    }
    case'End':{
      var vis=getVisibleIndices(state.active);
      p.cursor=vis.length>0?vis[vis.length-1]:0;
      renderPanel(state.active);
      break;
    }
    case'Enter':
      onRowDblClick(state.active,p.cursor);
      break;
    case'Backspace':
      fetchParent(state.active);
      break;
    case'Insert':{
      p.selected[p.cursor]=!p.selected[p.cursor];
      var vis=getVisibleIndices(state.active);
      var pos=vis.indexOf(p.cursor);
      if(pos<vis.length-1)p.cursor=vis[pos+1];
      renderPanel(state.active);
      break;
    }
    case' ':
      e.preventDefault();
      p.selected[p.cursor]=!p.selected[p.cursor];
      renderPanel(state.active);
      break;
    case'Escape':
      closeContextMenu();
      closeViewer();
      closeHelp();
      closeMenu();
      break;
    // Numpad selection
    case'+':e.preventDefault();selectByWildcard('Select by pattern: (*.gcode)',true);break;
    case'-':e.preventDefault();selectByWildcard('Unselect by pattern: (*.txt)',false);break;
    case'*':e.preventDefault();invertSelection();break;
    default:handled=false;break;
  }
  if(handled)e.preventDefault();
});

// === Command line ===
var cmdInput=document.getElementById('cmd-input');
if(cmdInput){
  cmdInput.addEventListener('keydown',function(e){
    if(e.key==='Enter'){
      e.preventDefault();
      var val=cmdInput.value.trim();
      if(val.length>0){
        state.cmdHistory.push(val);
        if(state.cmdHistory.length>50)state.cmdHistory.shift();
        state.cmdIndex=state.cmdHistory.length;
        cmdInput.value='';
        processCommand(val);
      }
    }
    if(e.key==='ArrowUp'){
      e.preventDefault();
      if(state.cmdIndex>0){state.cmdIndex--;cmdInput.value=state.cmdHistory[state.cmdIndex];}
    }
    if(e.key==='ArrowDown'){
      e.preventDefault();
      if(state.cmdIndex<state.cmdHistory.length-1){state.cmdIndex++;cmdInput.value=state.cmdHistory[state.cmdIndex];}
      else{state.cmdIndex=state.cmdHistory.length;cmdInput.value='';}
    }
  });
  // Save/restore from localStorage
  try{
    var saved=localStorage.getItem('dualfile_cmd_history');
    if(saved){state.cmdHistory=JSON.parse(saved);state.cmdIndex=state.cmdHistory.length;}
  }catch(e2){}
}
function processCommand(cmd){
  var parts=cmd.split(/\s+/);
  var c=parts[0].toLowerCase();
  var args=parts.slice(1);
  var p=getPanelState();
  switch(c){
    case'cd':if(args[0]){p.path=args[0];loadPanel(state.active);}break;
    case'copy':copySelected();break;
    case'move':renameFile();break;
    case'del':deleteSelected();break;
    case'mkdir':createDir();break;
    case'view':if(p.entries[p.cursor])viewFile(state.active,p.cursor);break;
    case'edit':
      if(p.entries[p.cursor]&&!p.entries[p.cursor].d){
        var path=p.path;if(path!='/')path+='/';path+=p.entries[p.cursor].n;
        openEditor(p.entries[p.cursor].n,path,p.storage);
      }break;
    case'help':customAlert('Commands: cd, copy, move, del, mkdir, view, edit, help, exit');break;
    case'exit':window.close();break;
    default:customAlert('Unknown: '+c+'. Type "help" for commands.');break;
  }
  try{localStorage.setItem('dualfile_cmd_history',JSON.stringify(state.cmdHistory));}catch(e2){}
}

// === Storage switch ===
document.getElementById('stor-left').addEventListener('change',function(){
  state.left.storage=this.value;
  state.left.path='/';
  state.left.entries=[];
  state.left.cursor=0;
  state.left.selected={};
  state.left.storageInfo=null;
  state.left.filter='';
  var fi=document.getElementById('filter-left');if(fi)fi.value='';
  loadPanel('left');
});
document.getElementById('stor-right').addEventListener('change',function(){
  state.right.storage=this.value;
  state.right.path='/';
  state.right.entries=[];
  state.right.cursor=0;
  state.right.selected={};
  state.right.storageInfo=null;
  state.right.filter='';
  var fi=document.getElementById('filter-right');if(fi)fi.value='';
  loadPanel('right');
});
document.getElementById('refresh-left').addEventListener('click',function(){loadPanel('left');});
document.getElementById('refresh-right').addEventListener('click',function(){loadPanel('right');});

// === Filter inputs ===
function setupFilter(side){
  var fi=document.getElementById('filter-'+side);
  if(!fi)return;
  fi.addEventListener('input',function(){
    state[side].filter=this.value;
    renderPanel(side);
  });
  fi.addEventListener('keydown',function(e){
    if(e.key==='Escape'){this.value='';state[side].filter='';renderPanel(side);this.blur();}
  });
  var fc=document.getElementById('filter-clear-'+side);
  if(fc)fc.addEventListener('click',function(){fi.value='';state[side].filter='';renderPanel(side);fi.focus();});
}
setupFilter('left');
setupFilter('right');

// === Toolbar path inputs ===
function setupPathInput(side){
  var pi=document.getElementById('path-input-'+side);
  if(!pi)return;
  pi.addEventListener('keydown',function(e){
    if(e.key==='Enter'){
      e.preventDefault();
      var p=state[side];
      var val=pi.value.trim();
      if(val.length>0){p.path=val;p.cursor=0;loadPanel(side);}
    }
    if(e.key==='Escape'){pi.blur();}
  });
}
setupPathInput('left');
setupPathInput('right');

// === Toolbar refresh buttons ===
var rl=document.getElementById('refresh-left-btn');
if(rl)rl.addEventListener('click',function(){loadPanel('left');});
var rr=document.getElementById('refresh-right-btn');
if(rr)rr.addEventListener('click',function(){loadPanel('right');});

// === Close help modal on background click ===
var hmEl=document.getElementById('help-modal');
if(hmEl)hmEl.addEventListener('click',function(e){if(e.target===this)closeHelp();});

// === Close help modal on Esc ===
document.addEventListener('keydown',function(e){
  if(e.key==='Escape'){
    closeContextMenu();
    var hm=document.getElementById('help-modal');
    if(hm&&hm.style.display==='flex'){closeHelp();e.preventDefault();}
  }
});

// === Init ===
loadPanel('left');
loadPanel('right');
updateAutoRefreshIndicator();
</script>
</body>
</html>
)RAWHTML";
