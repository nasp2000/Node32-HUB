#include "feature_flags.h"

#include "web_monitor_pages.h"



void streamDataReceptionPage(Print& out) {

    // One page, two jobs (owner 2026-12-05): the old /monitor Data Reception
    // (send command, clear, live seq polling) merged into the local-processing
    // viewer page. Self-contained document (declared variant) —
    // no /core.css, own PT/EN dict, customAlert/customConfirm from /auto.js.
    out.print(R"HTML(<!DOCTYPE html><html lang='en'><head><meta charset='UTF-8'><meta name='viewport' content='width=device-width,initial-scale=1'><title>📥 Data Reception - Node32-Hub</title><style>*{margin:0;padding:0;box-sizing:border-box}body{font-family:'Segoe UI',Arial,sans-serif;background:linear-gradient(135deg,#0a192f 0%,#1a365d 100%);color:#e0e7ff;min-height:100vh;padding:16px}.container{max-width:1600px;margin:0 auto;background:#0f172a;border-radius:12px;box-shadow:0 20px 60px rgba(0,0,0,0.5);overflow:hidden}.header{background:linear-gradient(90deg,#1e40af,#3b82f6);padding:14px 24px;display:flex;align-items:center;border-bottom:3px solid #60a5fa}.header h1{font-size:24px;font-weight:700;color:#fff;display:flex;align-items:center;gap:12px;flex:1;justify-content:center}.header h1 .badge{background:#10b981;color:#052e16;font-size:11px;padding:4px 8px;border-radius:4px;font-weight:700}.home-link{background:rgba(2,6,23,.35);color:#fff;border:1px solid rgba(255,255,255,.35);border-radius:6px;padding:8px 14px;font-size:13px;font-weight:600;cursor:pointer;text-decoration:none;white-space:nowrap}.home-link:hover{background:rgba(2,6,23,.55)}.home-spacer{width:120px}.dir-btn{background:rgba(2,6,23,.35);color:#fff;border:1px solid rgba(255,255,255,.35);border-radius:6px;padding:8px 14px;font-size:13px;font-weight:600;cursor:pointer;white-space:nowrap}.dir-btn:hover{background:rgba(2,6,23,.55)}.dir-btn:focus-visible{outline:2px solid #93c5fd;outline-offset:1px}.bar{padding:12px 24px;background:#1e293b;border-bottom:1px solid #334155;display:flex;flex-wrap:wrap;gap:10px;align-items:center}.bar.send{border-top:2px solid #334155;border-bottom:none}.bar input,.bar select{padding:10px 12px;border-radius:6px;border:1px solid #3b82f6;background:#020617;color:#e0e7ff;font-size:14px;min-width:0}.bar input::placeholder,.bar select::placeholder{color:#94a3b8;opacity:1}.bar input{flex:1;min-width:180px}.bar .cmd-in{flex:2;min-width:220px}.bar button{padding:10px 16px;border-radius:6px;border:none;cursor:pointer;font-size:14px;font-weight:600;transition:all .2s;display:flex;align-items:center;gap:6px;white-space:nowrap}.bar button:focus-visible,.bar input:focus-visible,.bar select:focus-visible{outline:2px solid #93c5fd;outline-offset:1px}.btn-primary{background:#2563eb;color:#fff}.btn-primary:hover{background:#1d4ed8}.btn-success{background:#047857;color:#fff}.btn-success:hover{background:#036849}.btn-secondary{background:#475569;color:#fff}.btn-secondary:hover{background:#334155}.btn-danger{background:#dc2626;color:#fff}.btn-danger:hover{background:#b91c1c}.bar .spacer{flex:1}.stats{padding:12px 24px;background:#1e3a8a;display:flex;gap:24px;font-size:13px;border-bottom:1px solid #3730a3;flex-wrap:wrap}.stats span{display:flex;align-items:center;gap:6px}.stats strong{color:#93c5fd;font-weight:600}.options{padding:12px 24px;background:#1e293b;border-bottom:1px solid #334155;display:flex;gap:16px;flex-wrap:wrap}.options label{display:flex;align-items:center;gap:8px;font-size:14px;cursor:pointer}.options input[type=checkbox]{width:16px;height:16px;cursor:pointer}#buffer{padding:16px 24px;font-family:'Consolas','Monaco','Courier New',monospace;font-size:13px;line-height:1.5;white-space:pre;overflow:auto;max-height:calc(100vh - 380px);background:#020617;color:#e0e7ff;tab-size:4;min-height:200px}.highlight{background:#fbbf24;color:#000;padding:2px 4px;border-radius:2px}.rx-match{color:#34d399;font-weight:700;background:rgba(16,185,129,.12);border-radius:2px}.status{padding:8px 24px;background:#0f172a;color:#94a3b8;font-size:12px;text-align:center;border-top:1px solid #1e293b}.empty-state{padding:60px 24px;text-align:center;color:#94a3b8}.empty-state .icon{font-size:48px;margin-bottom:16px}.bottom-nav{display:none!important}@media (max-width:700px){.home-spacer{display:none}.header h1{font-size:19px}.stats{gap:14px}#buffer{max-height:none}}@media print{body{background:#fff;color:#000}.container{box-shadow:none;border:none;background:#fff}.header,.bar,.stats,.options,.status{display:none}#buffer,.empty-state{color:#000;background:#fff;max-height:none}}</style><script>window._localPagesNeverExpire=true;</script><script src='/auto.js'></script></head><body><div class='container'><div class='header'><a class='home-link' href='/'>🏠 <span id='lbl-home'>Home</span></a><h1 id='rx_title'>📥 <span id='rx_title_text'>Data Reception</span> <span class='badge' id='buffer_badge'>LIVE</span></h1><span class='home-spacer'></span></div><div class='bar'><input type='text' id='search' placeholder='🔍 Search text... (regex supported)'><button id='btn-search' class='btn-primary'>🔎 <span id='lbl-search'>Search</span></button><button id='btn-clear-search' class='btn-secondary'>✕ <span id='lbl-clear-search'>Clear</span></button><select id='limit'><option value='50'>50 lines</option><option value='100' selected>100 lines</option><option value='200'>200 lines</option><option value='500'>500 lines</option><option value='1000'>1000 lines</option></select><button id='btn-refresh' class='btn-success'>🔄 <span id='lbl-refresh'>Refresh</span></button><button id='btn-export-txt' class='btn-primary'>💾 <span id='lbl-export'>.TXT</span></button><button id='btn-copy' class='btn-secondary'>📋 <span id='lbl-copy'>Copy</span></button></div><div class='stats'><span><strong id='label-lines'>Lines:</strong> <span id='stat-lines'>0</span></span><span><strong id='label-bytes'>Bytes:</strong> <span id='stat-bytes'>0</span></span><span><strong id='label-updated'>Last update:</strong> <span id='stat-time'>--</span></span><span><strong id='label-status'>Status:</strong> <span id='stat-status' style='color:#10b981'>●</span></span></div><div class='options'><label><input type='checkbox' id='opt-auto' checked><span id='label-auto'>Auto-refresh</span></label><label><input type='checkbox' id='opt-scroll' checked><span id='label-scroll'>Auto-scroll</span></label><label><input type='checkbox' id='opt-regex'><span id='label-regex'>Regex Search</span></label><label><input type='checkbox' id='opt-case'><span id='label-case'>Case-sensitive</span></label></div><div class='viewer'><pre id='buffer'><div class='empty-state'><div class='icon'>📭</div><div id='buffer_empty'>Loading data...</div></div></pre></div><div class='bar send'><select id='dest' style='max-width:130px'><option value='sys' selected id='dest-sys'>System</option>)HTML");

#if ENABLE_RS232==1

    out.print(R"HTML(<option value='rs232'>RS232</option>)HTML");

#endif

#if ENABLE_MODBUS==1

    out.print(R"HTML(<option value='modbus'>Modbus</option>)HTML");

#endif

    out.print(R"HTML(</select><input type='text' id='cmd' class='cmd-in' placeholder='Enter command...'><button id='btn-send-cmd' class='btn-primary' type='button'>📤 <span id='lbl-send'>Send</span></button><span class='spacer'></span><button id='btn-dir' class='dir-btn' type='button'>RX + TX</button><button id='btn-prefix' class='dir-btn' type='button'>🏷️ Prefix ON</button><button id='btn-clear-buffer' class='btn-danger' type='button'>🧹 <span id='lbl-clear'>Clear buffer</span></button></div><div class='status' id='buffer_footer'>Local processing • Live reception • Data via WiFi • 🟩 = line matched by Match rules/log_daily symbol (goes to daily CSV)</div></div>)HTML");

    out.print(F("<script>(function(){try{fetch('/api/monitor-open',{method:'POST'});}catch(e){};window.addEventListener('beforeunload',function(){try{if(navigator.sendBeacon){navigator.sendBeacon('/api/monitor-close');}else{fetch('/api/monitor-close',{method:'POST',keepalive:true});}}catch(_){}});})();</script>"));

    out.print(R"HTML(<script>var bufferData='',searchTerm='',isRegex=false,isCaseSensitive=false,autoRefresh=true,autoScroll=true,refreshInterval=null,_lastSeq=-1,_lastLoad=0,dirMode='both',showPrefix=true;var els={buffer:document.getElementById('buffer'),search:document.getElementById('search'),limit:document.getElementById('limit'),statLines:document.getElementById('stat-lines'),statBytes:document.getElementById('stat-bytes'),statTime:document.getElementById('stat-time'),statStatus:document.getElementById('stat-status'),optAuto:document.getElementById('opt-auto'),optScroll:document.getElementById('opt-scroll'),optRegex:document.getElementById('opt-regex'),optCase:document.getElementById('opt-case'),cmd:document.getElementById('cmd'),dest:document.getElementById('dest')};function langCode(){try{return(localStorage.getItem('ui_lang_code')||document.documentElement.lang||'pt').toLowerCase();}catch(_){return'en';}}function isEn(){return langCode().indexOf('en')===0;}function t(k){const d={pt:{title:'Receção de Dados',docTitle:'📥 Receção de Dados - Node32-Hub',home:'Início',sendPh:'Escrever comando...',sendBtn:'Enviar',clearBuf:'Limpar buffer',confirmClear:'Limpar todo o conteúdo recebido? (irreversível)',sending:'⏳ A enviar...',sent:'Enviado',failed:'Falhou',err:'❌ Erro',netErr:'❌ Erro de rede',sys:'Sistema',search:'🔍 Pesquisar texto... (regex suportado)',searchBtn:'Pesquisar',clearBtn:'Limpar',refreshBtn:'Atualizar',exportBtn:'.TXT',copyBtn:'Copiar',lines:'Linhas:',bytes:'Bytes:',updated:'Última atualização:',status:'Estado:',lineSuffix:' linhas',auto:'Atualização automática',scroll:'Deslocamento automático',regex:'Pesquisa Regex',caseSensitive:'Sensível a maiúsculas',loading:'A carregar dados...',empty:'Sem dados disponíveis',loadError:'Erro ao carregar dados',httpError:'Erro ',copyOk:'✅ Copiado para a área de transferência!',copyError:'❌ Erro de cópia: ',clearOk:'🧹 Buffer limpo',dirBoth:'RX + TX',dirRx:'Só RX',dirTx:'Só TX',dirTitle:'Mostrar/esconder: tudo → só RX → só TX (TX = linhas TX> comandos)',pfxOn:'🏷️ Prefixo ON',pfxOff:'🏷️ Prefixo OFF',pfxTitle:'Mostrar/esconder o prefixo RX>/TX> no início das linhas',tipHome:'Voltar ao início',tipSearch:'Filtrar linhas do buffer RX (suporta regex)',tipSearchBtn:'Aplicar pesquisa',tipClearSearch:'Limpar pesquisa',tipLimit:'Número máximo de linhas a mostrar (mais recentes)',tipRefresh:'Recarregar o buffer RX',tipExport:'Descarregar as linhas visíveis em .TXT',tipCopy:'Copiar linhas para a área de transferência',tipAuto:'Atualizar automaticamente a cada 5 s',tipScroll:'Manter o scroll no fim',tipRegex:'Interpretar a pesquisa como expressão regular',tipCase:'Distinguir maiúsculas/minúsculas',tipDest:'Destino do comando enviado (Sistema / RS232 / Modbus)',tipCmd:'Comando a enviar',tipSend:'Enviar comando',tipClearBuf:'Limpar o buffer RX (irreversível)',footer:'Processamento local • Receção em vivo • Dados via WiFi • 🟩 = linha apanhada pelo Match rules/símbolo log_daily (vai para o CSV diário)',locale:'en-GB'},en:{title:'Data Reception',docTitle:'📥 Data Reception - Node32-Hub',home:'Home',sendPh:'Enter command...',sendBtn:'Send',clearBuf:'Clear buffer',confirmClear:'Clear all received content? (irreversible)',sending:'⏳ Sending...',sent:'Sent',failed:'Failed',err:'❌ Error',netErr:'❌ Network error',sys:'System',search:'🔍 Search text... (regex supported)',searchBtn:'Search',clearBtn:'Clear',refreshBtn:'Refresh',exportBtn:'.TXT',copyBtn:'Copy',lines:'Lines:',bytes:'Bytes:',updated:'Last update:',status:'Status:',lineSuffix:' lines',auto:'Auto-refresh',scroll:'Auto-scroll',regex:'Regex Search',caseSensitive:'Case-sensitive',loading:'Loading data...',empty:'No data available',loadError:'Error loading data',httpError:'Error ',copyOk:'✅ Copied to clipboard!',copyError:'❌ Copy error: ',clearOk:'🧹 Buffer cleared',dirBoth:'RX + TX',dirRx:'RX only',dirTx:'TX only',dirTitle:'Show/hide: all → RX only → TX only (TX = TX> command lines)',pfxOn:'🏷️ Prefix ON',pfxOff:'🏷️ Prefix OFF',pfxTitle:'Show/hide the RX>/TX> prefix at the start of the lines',tipHome:'Back to home',tipSearch:'Filter RX buffer lines (regex supported)',tipSearchBtn:'Apply search',tipClearSearch:'Clear search',tipLimit:'Maximum number of lines to show (newest)',tipRefresh:'Reload the RX buffer',tipExport:'Download the shown lines as .TXT',tipCopy:'Copy lines to clipboard',tipAuto:'Auto-refresh every 5 s',tipScroll:'Keep scroll at the bottom',tipRegex:'Treat the search as a regular expression',tipCase:'Match upper/lower case',tipDest:'Destination of the sent command (System / RS232 / Modbus)',tipCmd:'Command to send',tipSend:'Send command',tipClearBuf:'Clear the RX buffer (irreversible)',footer:'Local processing • Live reception • Data via WiFi • 🟩 = line matched by Match rules/log_daily symbol (goes to daily CSV)',locale:'en-GB'}};return (isEn()?d.en:d.pt)[k];}function setText(id,k){var e=document.getElementById(id);if(e)e.textContent=t(k);}function applyTexts(){document.documentElement.lang='en';document.title=t('docTitle');setText('rx_title_text','title');setText('lbl-home','home');els.cmd.placeholder=t('sendPh');setText('lbl-send','sendBtn');setText('lbl-clear','clearBuf');var ds=document.getElementById('dest-sys');if(ds)ds.textContent=t('sys');els.search.placeholder=t('search');setText('lbl-search','searchBtn');setText('lbl-clear-search','clearBtn');setText('lbl-refresh','refreshBtn');setText('lbl-export','exportBtn');setText('lbl-copy','copyBtn');setText('label-lines','lines');setText('label-bytes','bytes');setText('label-updated','updated');setText('label-status','status');setText('label-auto','auto');setText('label-scroll','scroll');setText('label-regex','regex');setText('label-case','caseSensitive');setText('buffer_footer','footer');var _t={home:document.querySelector('.home-link'),search:els.search,searchBtn:document.getElementById('btn-search'),clearSearch:document.getElementById('btn-clear-search'),limit:els.limit,refreshBtn:document.getElementById('btn-refresh'),exportBtn:document.getElementById('btn-export-txt'),copyBtn:document.getElementById('btn-copy'),auto:els.optAuto,scroll:els.optScroll,regex:els.optRegex,caseSens:els.optCase,dest:els.dest,cmd:els.cmd,sendBtn:document.getElementById('btn-send-cmd'),clearBuf:document.getElementById('btn-clear-buffer')};var _tk={home:'tipHome',search:'tipSearch',searchBtn:'tipSearchBtn',clearSearch:'tipClearSearch',limit:'tipLimit',refreshBtn:'tipRefresh',exportBtn:'tipExport',copyBtn:'tipCopy',auto:'tipAuto',scroll:'tipScroll',regex:'tipRegex',caseSens:'tipCase',dest:'tipDest',cmd:'tipCmd',sendBtn:'tipSend',clearBuf:'tipClearBuf'};for(var _k in _t){if(_t[_k])_t[_k].title=t(_tk[_k]);}var db=document.getElementById('btn-dir');if(db){db.textContent=t(dirMode==='both'?'dirBoth':(dirMode==='rx'?'dirRx':'dirTx'));db.title=t('dirTitle');}var dp=document.getElementById('btn-prefix');if(dp){dp.textContent=t(showPrefix?'pfxOn':'pfxOff');dp.title=t('pfxTitle');}Array.from(els.limit.options).forEach(function(option){option.textContent=option.value+t('lineSuffix');});if(!bufferData){renderEmpty('📭',t('loading'));}}function escapeHtml(s){return(s||'').replace(/[&<>"']/g,function(c){return({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;',"'":'&#39;'})[c];});}function updateStats(text){text=(text===undefined)?bufferData:text;const lines=text?((text.match(/\n/g)||[]).length+1):0;els.statLines.textContent=lines;els.statBytes.textContent=new Blob([text||'']).size;els.statTime.textContent=new Date().toLocaleTimeString(t('locale'));}function highlightMatches(text){if(!searchTerm)return escapeHtml(text);try{let re;if(isRegex){re=new RegExp(searchTerm,isCaseSensitive?'g':'gi');}else{const esc=searchTerm.replace(/[.*+?^${}()|[\]\\]/g,'\\$&');re=new RegExp(esc,isCaseSensitive?'g':'gi');}return escapeHtml(text).replace(re,function(m){return "<span class='highlight'>"+m+"</span>";});}catch(_){return escapeHtml(text);}}function renderEmpty(icon,text){els.buffer.innerHTML="<div class='empty-state'><div class='icon'>"+icon+"</div><div>"+escapeHtml(text)+"</div></div>";}function applyDirView(text,mode,pfx){if(!text)return text;var ls=text.split('\n'),out=[];for(var i=0;i<ls.length;i++){var tx=/^\s*TX>/.test(ls[i]);if(mode==='rx'&&tx)continue;if(mode==='tx'&&!tx)continue;var l=ls[i];if(pfx){if(tx){l='TX> '+l.replace(/^\s*TX>\s*/,'');}else{l='RX> '+l.replace(/^\s+/,'');}}else{l=l.replace(/^\s*TX>\s*/,'');}out.push(l);}return out.join('\n');}function snifferMarkLines(text){var ls=text.replace(/\r/g,'').split('\n'),out=[];for(var i=0;i<ls.length;i++){var h=highlightMatches(ls[i]);if(ls[i].indexOf('[MATCH]')>=0)h="<span class='rx-match'>"+h+"</span>";out.push(h);}return out.join('\n');}function renderBuffer(){var shown=applyDirView(bufferData,dirMode,showPrefix);if(!shown){renderEmpty('📭',t('empty'));updateStats(shown);return;}els.buffer.innerHTML=snifferMarkLines(shown);if(autoScroll)els.buffer.scrollTop=els.buffer.scrollHeight;updateStats(shown);}function loadBuffer(){if(!els.optAuto.checked&&_lastSeq!==-2){_lastSeq=-2;}const limit=parseInt(els.limit.value)||100;els.statStatus.style.color='#f59e0b';els.statStatus.textContent='⟳';_lastLoad=Date.now();fetch('/api/received-text?limit='+limit+'&t='+Date.now(),{cache:'no-store'}).then(function(r){return r.ok?r.text():Promise.reject(t('httpError')+r.status);}).then(function(txt){bufferData=(txt||'').replace(/\r/g,'').replace(/\n{2,}/g,'\n').trim();renderBuffer();els.statStatus.style.color='#10b981';els.statStatus.textContent='●';}).catch(function(e){console.error('Load error:',e);els.statStatus.style.color='#dc2626';els.statStatus.textContent='✕';renderEmpty('⚠️',t('loadError'));});}function doSearch(){searchTerm=els.search.value.trim();isRegex=els.optRegex.checked;isCaseSensitive=els.optCase.checked;renderBuffer();}function getTimestamp(){const d=new Date(),p=function(n){return(n<10?'0':'')+n;};return d.getFullYear()+'-'+p(d.getMonth()+1)+'-'+p(d.getDate())+'_'+p(d.getHours())+p(d.getMinutes())+p(d.getSeconds());}function downloadFile(data,filename,type){const blob=new Blob([data],{type:type}),url=URL.createObjectURL(blob),a=document.createElement('a');a.href=url;a.download=filename;a.click();URL.revokeObjectURL(url);}function sendCmd(){var c=(els.cmd.value||'').trim();if(!c)return;var target=els.dest?els.dest.value:'sys';var url=target==='rs232'?'/api/rs232-command':target==='modbus'?'/api/modbus-command':'/api/system-command';var origPh=els.cmd.placeholder;els.cmd.placeholder=t('sending');els.cmd.disabled=true;var btn=document.getElementById('btn-send-cmd');if(btn)btn.disabled=true;fetch(url,{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({command:c})}).then(function(r){return _readApiReply(r);}).then(function(rep){var j=rep.json;if(j&&j.success){els.cmd.placeholder='✅ '+(j.response||t('sent'));setTimeout(function(){els.cmd.placeholder=origPh;},3000);}else{var why=j?(j.response||j.message||j.error||t('failed')):_apiReplyText(rep);els.cmd.placeholder=t('err')+': '+why;setTimeout(function(){els.cmd.placeholder=origPh;},4000);}}).catch(function(){els.cmd.placeholder=t('netErr');setTimeout(function(){els.cmd.placeholder=origPh;},4000);}).finally(function(){els.cmd.value='';els.cmd.disabled=false;if(btn)btn.disabled=false;els.cmd.focus();});}function clearBuffer(){customConfirm(t('confirmClear'),function(yes){if(!yes)return;var btn=document.getElementById('btn-clear-buffer');if(btn)btn.disabled=true;fetch('/api/clear-buffer',{method:'POST'}).then(function(){_lastSeq=-1;loadBuffer();customAlert(t('clearOk'));}).catch(function(){}).finally(function(){if(btn)btn.disabled=false;});});}document.getElementById('btn-search').onclick=doSearch;document.getElementById('btn-clear-search').onclick=function(){els.search.value='';searchTerm='';renderBuffer();};els.search.onkeypress=function(e){if(e.key==='Enter')doSearch();};document.getElementById('btn-refresh').onclick=loadBuffer;document.getElementById('btn-export-txt').onclick=function(){downloadFile(bufferData,'buffer_'+getTimestamp()+'.txt','text/plain');};document.getElementById('btn-copy').onclick=function(){var text=bufferData||'';if(navigator.clipboard&&navigator.clipboard.writeText){navigator.clipboard.writeText(text).then(function(){customAlert(t('copyOk'));}).catch(function(){_bvCopyFallback(text);});}else{_bvCopyFallback(text);}function _bvCopyFallback(txt){var ta=document.createElement('textarea');ta.value=txt;ta.style.cssText='position:fixed;top:0;left:0;opacity:0';document.body.appendChild(ta);ta.focus();ta.select();try{document.execCommand('copy');customAlert(t('copyOk'));}catch(e){customAlert(t('copyError')+e);}document.body.removeChild(ta);}};document.getElementById('btn-send-cmd').onclick=function(){try{sendCmd();}catch(_){}};els.cmd.addEventListener('keydown',function(e){if(e&&e.key==='Enter'){e.preventDefault();try{sendCmd();}catch(_){}}});document.getElementById('btn-clear-buffer').onclick=clearBuffer;document.getElementById('btn-dir').onclick=function(){dirMode=dirMode==='both'?'rx':(dirMode==='rx'?'tx':'both');applyTexts();renderBuffer();};document.getElementById('btn-prefix').onclick=function(){showPrefix=!showPrefix;applyTexts();renderBuffer();};els.optAuto.onchange=function(){autoRefresh=els.optAuto.checked;if(autoRefresh){refreshInterval=setInterval(loadBuffer,5000);_lastSeq=-1;}else{clearInterval(refreshInterval);}};els.optScroll.onchange=function(){autoScroll=els.optScroll.checked;};els.limit.onchange=loadBuffer;setInterval(function(){if(document.hidden||!autoRefresh)return;try{fetch('/api/monitor-status?t='+(Date.now()),{cache:'no-store'}).then(function(r){return r.ok?r.json():Promise.resolve(null);}).then(function(j){if(!j)return;var seq=(j.buffer_seq||0);if(seq!==_lastSeq){var changed=_lastSeq!==-1&&_lastSeq!==-2;_lastSeq=seq;if(changed&&(Date.now()-_lastLoad)>=3000)loadBuffer();}}).catch(function(){});}catch(_){}},900);applyTexts();loadBuffer();refreshInterval=setInterval(loadBuffer,5000);</script></body></html>)HTML");

}



void streamSharedSerialMonitorPage(Print& out) {

    // Serial Monitor popup page — full-screen debug terminal with module tag filtering.

    out.print(R"HTML(<!DOCTYPE html><html lang='en'><head><meta charset='utf-8'><meta name='viewport' content='width=device-width,initial-scale=1'><title>Serial Monitor</title><script>window._localPagesNeverExpire=true;</script><script src='/auto.js'></script><style>*{box-sizing:border-box;margin:0;padding:0}body{font-family:monospace;background:#020617;color:#b5bbc9;display:flex;flex-direction:column;height:100vh;overflow:hidden}#toolbar{display:flex;flex-wrap:wrap;gap:5px;padding:6px 10px;background:#060d28;border-bottom:2px solid #1e66c7;align-items:center;flex-shrink:0}#srch-wrap{position:relative;display:inline-flex;align-items:center}#srch-wrap input{background:#0b3069;border:1px solid #1e66c7;color:#e0e7ff;padding:4px 22px 4px 7px;border-radius:5px;font-size:12px;width:155px}#srch-x{position:absolute;right:4px;background:none;border:none;color:#64748b;font-size:11px;cursor:pointer;padding:0 2px;line-height:1}#srch-x:hover{color:#e0e7ff}#toolbar select{background:#0b3069;border:1px solid #1e66c7;color:#e0e7ff;padding:4px 5px;border-radius:5px;font-size:12px;max-width:160px}.tb-btn{background:#1e3a8a;border:1px solid #1e66c7;color:#e0e7ff;padding:4px 8px;border-radius:5px;font-size:12px;cursor:pointer;white-space:nowrap}.tb-btn:hover{background:#2563eb;border-color:#3b82f6}.tb-pause{background:#7c3aed;border-color:#a78bfa}.tb-pause:hover{background:#6d28d9}.tb-paused{background:#b91c1c;border-color:#f87171;animation:blk .8s step-end infinite}@keyframes blk{50%{opacity:.4}}#optbar{display:flex;gap:12px;padding:4px 10px;background:#060d28;border-bottom:1px solid #1e66c7;font-size:12px;align-items:center;flex-shrink:0;flex-wrap:wrap}#optbar label{display:flex;align-items:center;gap:4px;cursor:pointer;color:#94a3b8}#optbar input[type=checkbox]{accent-color:#3b82f6;width:13px;height:13px}#statbar{display:flex;gap:12px;padding:3px 10px;background:#060d28;border-bottom:1px solid #1e3a5f;font-size:11px;color:#64748b;flex-shrink:0;flex-wrap:wrap;align-items:center}#statbar b{color:#60a5fa}#buf{flex:1;overflow-y:auto;padding:5px 8px;font-size:12px;line-height:1.55;background:#020617;overflow-anchor:none}#buf::-webkit-scrollbar{width:7px}#buf::-webkit-scrollbar-track{background:#060d28}#buf::-webkit-scrollbar-thumb{background:#1e66c7;border-radius:4px}#buf::-webkit-scrollbar-thumb:hover{background:#3b82f6}.msg{padding:2px 4px;border-bottom:1px solid #0a1628;border-left:3px solid transparent;word-break:break-all}.msg.nw{white-space:nowrap;overflow:hidden;text-overflow:ellipsis}.msg.wr{white-space:pre-wrap}.msg:hover{background:#0a1628;border-left-width:4px}.ts{color:#3b82f6;margin-right:5px;user-select:none;font-weight:bold}.lt{font-weight:bold;margin-right:4px}.mtag{font-weight:bold;margin-right:4px;cursor:pointer;text-decoration:underline dotted;text-decoration-thickness:1px}.mtag:hover{opacity:.75}.msg-txt{color:#c0cce0}mark{background:#fbbf24;color:#000;padding:0 2px;border-radius:2px;font-style:normal}.empty-state{text-align:center;padding:40px;color:#475569;font-size:14px}#cbar{display:flex;gap:6px;padding:6px 10px;background:#060d28;border-top:2px solid #1e66c7;flex-shrink:0;align-items:center}#cbar select{background:#0b3069;border:1px solid #1e66c7;color:#e0e7ff;padding:5px 6px;border-radius:5px;font-size:12px}#cbar input{flex:1;background:#0b3069;border:1px solid #1e66c7;color:#e0e7ff;padding:5px 9px;border-radius:5px;font-size:12px}#cbar input::placeholder{color:#64748b}#cbar button{background:#1e66c7;border:none;color:#fff;padding:5px 13px;border-radius:5px;font-size:12px;cursor:pointer;white-space:nowrap;font-weight:bold}#cbar button:hover{background:#3b82f6}.bottom-nav{display:none!important}</style></head><body><div id='toolbar'><div id='srch-wrap'><input id='srch' type='text' placeholder='Filter...' oninput='renderMsgs()'><button id='srch-x' onclick='clearSearch()' title='Clear search'>&#215;</button></div><select id='ftype' onchange='renderMsgs()'><option value=''>All types</option><option value='INFO'>INFO</option><option value='WARN'>WARN</option><option value='ERROR'>ERROR</option><option value='DEBUG'>DEBUG</option><option value='CRITICAL_EVENT'>CRITICAL_EVENT</option><option value='COMMAND_RESPONSE'>COMMAND_RESPONSE</option><option value='TELNET_EVENT'>TELNET_EVENT</option></select><select id='ftag' onchange='renderMsgs()'><option value=''>All modules</option></select><button id='btn-pause' class='tb-btn tb-pause' onclick='togglePause()'>⏸ Pause</button><button id='btn-load' class='tb-btn' onclick='forceLoad()'>🔄 Refresh</button><button id='btn-copy-all' class='tb-btn' onclick='copyAll()'>📋 Copy</button><button id='btn-export' class='tb-btn' onclick='exportTxt()'>⬇ Export</button><button id='btn-clear' class='tb-btn' onclick='clearFilter()'>✕ Clear</button></div><div id='optbar'><label><input type='checkbox' id='optAuto' checked onchange='toggleAR()'><span>Auto 3s</span></label><label><input type='checkbox' id='optScroll' checked><span>Scroll</span></label><label><input type='checkbox' id='optWrap' checked onchange='renderMsgs()'><span>Wrap</span></label><label><input type='checkbox' id='optRegex' onchange='renderMsgs()'><span>Regex</span></label></div><div id='statbar'><span><b id='sMsgs'>0</b>/<b id='sTotal'>0</b> msgs</span><span>Heap: <b id='sHeap'>-</b> KB</span><span>Updated: <b id='sTime'>-</b></span><span>State: <b id='sStatus' style='color:#f59e0b'>&#9679;</b></span><b id='sPaused' style='display:none;color:#f87171'>&#9646;&#9646; PAUSED</b></div><div id='buf'><div class='empty-state'>Loading messages...</div></div><div id='cbar'><select id='ctype'><option value='sys'>System</option>)HTML");

#if ENABLE_RS232==1

    out.print(R"HTML(<option value='rs232'>RS232</option>)HTML");

#endif

#if ENABLE_MODBUS==1

    out.print(R"HTML(<option value='modbus'>Modbus</option>)HTML");

#endif

    out.print(R"HTML(</select><input id='cmd' type='text' placeholder='Send command...' onkeypress='if(event.key=="Enter")sendCmd()'><button onclick='sendCmd()'>&#x1F4E4; Send</button></div><script>

var allMsgs=[],arInterval=null,_msgCount=0,isLoading=false,isPaused=false;
// MON-3: self-scheduled poll with backoff while the log is idle.
var _pollTimer=0,_pollDelay=3000;
var POLL_BASE_MS=3000,POLL_MAX_MS=15000;
// MON-8: first paint asks for one short page, then walks backwards until the
// 300-message cap, so a full buffer no longer blocks the page on one big dump.
var MSG_CAP=300,PAGE_MSGS=60;
var _olderTimer=0,_oldestSeq=0,_hasOlder=false;
function nextPollDelay(cur,grew){if(grew)return POLL_BASE_MS;var n=(cur||POLL_BASE_MS)*2;return n>POLL_MAX_MS?POLL_MAX_MS:n;}

var typeColors={INFO:'#10b981',WARN:'#f59e0b',ERROR:'#ef4444',DEBUG:'#71717a',CRITICAL_EVENT:'#f97316',COMMAND_RESPONSE:'#60a5fa',TELNET_EVENT:'#a78bfa'};

var modPal=['#60a5fa','#f97316','#a78bfa','#34d399','#fbbf24','#fb7185','#2dd4bf','#e879f9','#38bdf8','#f472b6','#4ade80','#c084fc','#fdba74','#67e8f9'];

var modMap={};var knownTags={};



function modColor(tag){if(!modMap[tag]){var h=0;for(var i=0;i<tag.length;i++)h=((h<<5)-h+tag.charCodeAt(i))|0;modMap[tag]=modPal[Math.abs(h)%modPal.length];}return modMap[tag];}

function gc(t){return typeColors[t]||'#e0e7ff';}

function eh(s){return String(s).replace(/&/g,'&amp;').replace(/</g,'&lt;').replace(/>/g,'&gt;');}

function extractTag(text){var m=text.match(/^\[([A-Za-z][A-Za-z0-9 _]{0,24})\]/);return m?m[1]:null;}

function fmtTs(n){

    var v=Number(n);

    if(!isFinite(v)||v<0)return '--:--:--';

    var d=new Date(v*1000),p=function(x){return x<10?'0'+x:x;};

    return p(d.getUTCHours())+':'+p(d.getUTCMinutes())+':'+p(d.getUTCSeconds());

}

function msgTs(m){

    if(!m)return 0;

    if(m.ts!==undefined&&m.ts!==null)return m.ts;

    if(m.timestamp!==undefined&&m.timestamp!==null)return m.timestamp;

    return 0;

}

function fmtNow(){return new Date().toLocaleTimeString();}

function buildTagFilter(){

  var sel=document.getElementById('ftag');var cur=sel.value;

  sel.innerHTML='<option value="">All modules</option>';

  var tags=Object.keys(knownTags).sort();

  for(var i=0;i<tags.length;i++){var t=tags[i];var o=document.createElement('option');o.value=t;o.textContent='['+t+'] ('+knownTags[t]+')';o.style.color=modColor(t);sel.appendChild(o);}

  sel.value=cur;

}

function hlText(esc,term,isRx){

  if(!term)return esc;

  try{var re=isRx?new RegExp(term,'gi'):new RegExp(term.replace(/[.*+?^${}()|[\]\\]/g,'\\$&'),'gi');

    return esc.replace(re,function(m){return '<mark>'+m+'</mark>';});}catch(_){return esc;}

}

function renderMsgs(){

  var term=document.getElementById('srch').value;

  var tLow=term.toLowerCase();

  var ft=document.getElementById('ftype').value;

  var ftag=document.getElementById('ftag').value;

  var isRx=document.getElementById('optRegex').checked;

  var wrap=document.getElementById('optWrap').checked;

  var wCls=wrap?'wr':'nw';

  var filtered=allMsgs.filter(function(m){

    if(ft&&m.type!==ft)return false;

    if(ftag&&extractTag(m.text)!==ftag)return false;

    if(term){try{if(isRx){if(!new RegExp(term,'i').test(m.text))return false;}

      else{if(m.text.toLowerCase().indexOf(tLow)===-1)return false;}}

      catch(_){if(m.text.toLowerCase().indexOf(tLow)===-1)return false;}}

    return true;

  });

  document.getElementById('sMsgs').textContent=filtered.length;

  document.getElementById('sTotal').textContent=allMsgs.length;

  if(!filtered.length){document.getElementById('buf').innerHTML="<div class='empty-state'>No messages found</div>";return;}

  var html=filtered.map(function(m){return msgHtml(m,wCls,term,isRx,tLow);}).join('');

  document.getElementById('buf').innerHTML=html;

  if(document.getElementById('optScroll').checked){var b=document.getElementById('buf');b.scrollTop=b.scrollHeight;}

}

// One message row (shared by the full render and the incremental append).
function msgHtml(m,wCls,term,isRx,tLow){

  var tc=gc(m.type);var txt=m.text;var tagHtml='';

  var tag=extractTag(txt);

  if(tag){var mc=modColor(tag);

    tagHtml="<span class='mtag' style='color:"+mc+"' onclick='filterTag(\""+eh(tag)+"\")' title='Filter by ["+eh(tag)+"]'>["+eh(tag)+"]</span>";

    txt=txt.substring(tag.length+2);}

  return "<div class='msg "+wCls+"' style='border-left-color:"+tc+"'><span class='ts'>"+fmtTs(msgTs(m))+"</span><span class='lt' style='color:"+tc+"'>["+m.type+"]</span>"+tagHtml+"<span class='msg-txt'>"+hlText(eh(txt),term,isRx)+"</span></div>";

}

function hasActiveFilter(){

  return (document.getElementById('srch').value.length>0)||

         (document.getElementById('ftype').value.length>0)||

         (document.getElementById('ftag').value.length>0);

}

// MON-3: append only the new rows, in ONE DocumentFragment insertion, and drop
// the rows the MSG_CAP slice pushed out from the top.
function appendNewRows(nNew,dropFromTop){

  var buf=document.getElementById('buf');

  if(!buf||nNew<=0)return;

  var empty=buf.querySelector('.empty-state');

  if(empty)buf.innerHTML='';

  for(var d=0;d<dropFromTop&&buf.firstChild;d++)buf.removeChild(buf.firstChild);

  var wrapFont=document.getElementById('optWrap').checked?'wr':'nw';

  var term=document.getElementById('srch').value;

  var isRx=document.getElementById('optRegex').checked;

  var tLow=term.toLowerCase();

  var frag=document.createDocumentFragment();

  var start=allMsgs.length-nNew; if(start<0)start=0;

  for(var i=start;i<allMsgs.length;i++){

    var tmp=document.createElement('div');

    tmp.innerHTML=msgHtml(allMsgs[i],wrapFont,term,isRx,tLow);

    if(tmp.firstChild)frag.appendChild(tmp.firstChild);

  }

  buf.appendChild(frag);

  document.getElementById('sMsgs').textContent=allMsgs.length;

  document.getElementById('sTotal').textContent=allMsgs.length;

  if(document.getElementById('optScroll').checked){buf.scrollTop=buf.scrollHeight;}

}

function filterTag(tag){document.getElementById('ftag').value=tag;renderMsgs();}

function load(){

  if(isLoading||isPaused)return;

  isLoading=true;document.getElementById('sStatus').style.color='#f59e0b';

  var fl=_msgCount===0?PAGE_MSGS:200;

  var prevTotal=_msgCount,prevLen=allMsgs.length;

  fetch('/api/serial-monitor?limit_msgs='+fl+'&since='+_msgCount+'&t='+Date.now(),{cache:'no-store'})

    .then(function(r){return r.ok?r.json():Promise.reject('HTTP '+r.status);})

    .then(function(d){

      var nw=d.messages||[];var tot=d.total||0;

      // A response whose window does not start where our list ends (behind or
      // ahead) is not contiguous with it: treat it as a reset and refill the
      // oldest side from window_start.
      var contiguous=(d.window_start===undefined)||(d.window_start===prevTotal);

      var resetCase=(!allMsgs.length)||(tot<prevTotal)||!contiguous;

      var dropped=0;

      if(resetCase){allMsgs=nw;}else{allMsgs=allMsgs.concat(nw);}

      // Keep the newest MSG_CAP rows; whatever leaves the top moves _oldestSeq,
      // otherwise the backfill would ask for a page below the real oldest.
      if(allMsgs.length>MSG_CAP){dropped=allMsgs.length-MSG_CAP;allMsgs=allMsgs.slice(dropped);}

      if(resetCase)knownTags={};

      nw.forEach(function(m){var t=extractTag(m.text);if(t)knownTags[t]=(knownTags[t]||0)+1;});

      buildTagFilter();_msgCount=tot;

      if(resetCase){
        // The list now starts at window_start: remember where to keep walking back.
        _oldestSeq=(d.window_start!==undefined)?(d.window_start+dropped):Math.max(0,tot-nw.length);
        _hasOlder=(d.oldest_seq!==undefined)&&(_oldestSeq>d.oldest_seq);
      }else if(dropped){
        _oldestSeq+=dropped;
      }

      document.getElementById('sHeap').textContent=Math.round((d.heap_free||0)/1024);

      document.getElementById('sTime').textContent=fmtNow();

      document.getElementById('sStatus').style.color='#10b981';

      _retry429=0;isLoading=false;

      var grew=(tot>prevTotal);

      if(resetCase||hasActiveFilter()){

        // Buffer reset or a filter is active: a full render is the only correct path.

        if(resetCase||nw.length)renderMsgs();

      }else if(nw.length){

        // MON-3: only the new rows hit the DOM, in one fragment insertion.

        appendNewRows(nw.length,(prevLen+nw.length)-allMsgs.length);

      }

      // Idle log -> slower poll; new data -> back to the 3 s cadence.

      _pollDelay=nextPollDelay(_pollDelay,grew);

      schedulePoll(_pollDelay);

      scheduleOlder();

    }).catch(function(e){

      isLoading=false;

      if(String(e).indexOf('429')!==-1){document.getElementById('sStatus').style.color='#f59e0b';_retry429++;if(_retry429<=2){scheduleLoad();return;}}

      _retry429=0;document.getElementById('sStatus').style.color='#ef4444';

      document.getElementById('buf').innerHTML="<div class='empty-state'>\u26a0 Error: "+eh(String(e))+"</div>";

      schedulePoll(_pollDelay);

      scheduleOlder();

    });

}

// MON-8: backfill. The newest page is already on screen; each step asks for the
// messages immediately BELOW the oldest one held (until=<seq>) and puts them on
// top, stopping at the 300-message cap or the oldest retained message.
function stopOlder(){if(_olderTimer){clearTimeout(_olderTimer);_olderTimer=0;}}

function scheduleOlder(){

  stopOlder();

  if(isPaused||isLoading||!_hasOlder||allMsgs.length>=MSG_CAP)return;

  _olderTimer=setTimeout(function(){_olderTimer=0;loadOlder();},150);

}

function loadOlder(){

  if(isPaused||!_hasOlder||allMsgs.length>=MSG_CAP)return;

  _hasOlder=false; // one request in flight; the reply re-arms it

  fetch('/api/serial-monitor?limit_msgs='+PAGE_MSGS+'&until='+_oldestSeq+'&no_cmds=1&t='+Date.now(),{cache:'no-store'})

    .then(function(r){return r.ok?r.json():Promise.reject('HTTP '+r.status);})

    .then(function(d){

      var old=d.messages||[];

      if(!old.length){_hasOlder=false;return;} // nothing older in the buffer

      allMsgs=old.concat(allMsgs);

      var dropped=0;

      if(allMsgs.length>MSG_CAP){dropped=allMsgs.length-MSG_CAP;allMsgs=allMsgs.slice(dropped);}

      old.forEach(function(m){var t=extractTag(m.text);if(t)knownTags[t]=(knownTags[t]||0)+1;});

      if(d.window_start!==undefined){

        _oldestSeq=d.window_start+dropped;

        _hasOlder=(d.oldest_seq!==undefined)&&(_oldestSeq>d.oldest_seq);

      }

      buildTagFilter();

      if(hasActiveFilter())renderMsgs();else prependOlderRows(old,dropped);

      scheduleOlder();

    }).catch(function(e){

      document.getElementById('sStatus').style.color='#f59e0b';

      _hasOlder=true; // retry on the next poll, not in a tight loop

    });

}

// Older rows are inserted above the list, keeping the reader's position (or the
// bottom, when autoscroll is on) instead of rebuilding 300 rows.
function prependOlderRows(rows,dropFromTop){

  var buf=document.getElementById('buf');

  if(!buf||!rows.length)return;

  var empty=buf.querySelector('.empty-state');

  if(empty)buf.innerHTML='';

  var wrapFont=document.getElementById('optWrap').checked?'wr':'nw';

  var term=document.getElementById('srch').value;

  var isRx=document.getElementById('optRegex').checked;

  var tLow=term.toLowerCase();

  var frag=document.createDocumentFragment();

  for(var i=0;i<rows.length;i++){

    var tmp=document.createElement('div');

    tmp.innerHTML=msgHtml(rows[i],wrapFont,term,isRx,tLow);

    if(tmp.firstChild)frag.appendChild(tmp.firstChild);

  }

  var atBottom=(buf.scrollHeight-buf.scrollTop-buf.clientHeight)<24;

  var oldH=buf.scrollHeight;

  buf.insertBefore(frag,buf.firstChild);

  // The array kept the newest rows: the overflow comes off the TOP.
  for(var d=0;d<dropFromTop&&buf.firstChild;d++)buf.removeChild(buf.firstChild);

  if(document.getElementById('optScroll').checked||atBottom){buf.scrollTop=buf.scrollHeight;}

  else{buf.scrollTop+=buf.scrollHeight-oldH;}

  document.getElementById('sMsgs').textContent=allMsgs.length;

  document.getElementById('sTotal').textContent=allMsgs.length;

}

// MON-3: one self-scheduled poll instead of a fixed 3 s interval.
function stopPoll(){if(_pollTimer){clearTimeout(_pollTimer);_pollTimer=0;}}

function schedulePoll(ms){

  stopPoll();

  if(isPaused||!document.getElementById('optAuto').checked)return;

  _pollTimer=setTimeout(function(){_pollTimer=0;load();},ms||POLL_BASE_MS);

}

function forceLoad(){_pollDelay=POLL_BASE_MS;if(!isLoading)load();}

function toggleAR(){stopPoll();_pollDelay=POLL_BASE_MS;schedulePoll(_pollDelay);}

function togglePause(){

  isPaused=!isPaused;

  var b=document.getElementById('btn-pause');

  b.textContent=isPaused?'▶ Resume':'⏸ Pause';

  b.className=isPaused?'tb-btn tb-paused':'tb-btn tb-pause';

  document.getElementById('sPaused').style.display=isPaused?'':'none';

  if(isPaused){stopPoll();stopOlder();}

  else{_pollDelay=POLL_BASE_MS;load();}

}

function clearSearch(){document.getElementById('srch').value='';renderMsgs();}

function clearFilter(){document.getElementById('srch').value='';document.getElementById('ftype').value='';document.getElementById('ftag').value='';renderMsgs();}

function copyAll(){var lines=allMsgs.map(function(m){return fmtTs(msgTs(m))+' ['+m.type+'] '+m.text;}).join('\n');if(navigator.clipboard&&navigator.clipboard.writeText){navigator.clipboard.writeText(lines).then(function(){customAlert('Copied!');}).catch(function(){_copyFallback(lines);});}else{_copyFallback(lines);}function _copyFallback(text){var ta=document.createElement('textarea');ta.value=text;ta.style.cssText='position:fixed;top:0;left:0;opacity:0';document.body.appendChild(ta);ta.focus();ta.select();try{document.execCommand('copy');customAlert('Copied!');}catch(e){customAlert('Error: '+e);}document.body.removeChild(ta);}}

function exportTxt(){var lines=allMsgs.map(function(m){return fmtTs(msgTs(m))+' ['+m.type+'] '+m.text;}).join('\n');var bl=new Blob([lines],{type:'text/plain'});var url=URL.createObjectURL(bl);var a=document.createElement('a');a.href=url;a.download='serial_monitor_'+Date.now()+'.txt';a.click();URL.revokeObjectURL(url);}

var _loadTimer=0,_retry429=0;function scheduleLoad(){if(_loadTimer)clearTimeout(_loadTimer);_loadTimer=setTimeout(function(){_loadTimer=0;if(!isLoading&&!isPaused)load();},1200);}function sendCmd(){var cmd=document.getElementById('cmd').value.trim();if(!cmd)return;var ctype=document.getElementById('ctype').value;var url=ctype==='rs232'?'/api/rs232-command':ctype==='modbus'?'/api/modbus-command':'/api/system-command';fetch(url,{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({command:cmd})}).then(function(r){return _readApiReply(r);}).then(function(rep){var j=rep.json;var resp=j?((j.response)?j.response:(j.success?'Sent':'Failed')):_apiReplyText(rep);if(!(j&&j.streamed)){var ts=Math.floor((Date.now()-new Date().getTimezoneOffset()*60000)/1000);allMsgs.push({ts:ts,type:j?'COMMAND_RESPONSE':'ERROR',text:'\u279c '+cmd+' \u2192 '+resp});if(allMsgs.length>MSG_CAP){_oldestSeq+=allMsgs.length-MSG_CAP;allMsgs=allMsgs.slice(-MSG_CAP);}}document.getElementById('cmd').value='';_retry429=0;renderMsgs();scheduleLoad();}).catch(function(e){customAlert('Error: '+e);scheduleLoad();});}

load();

</script></body></html>)HTML");

}

