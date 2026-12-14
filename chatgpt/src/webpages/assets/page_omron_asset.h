// page_omron_asset.h — /omron page (one fragment served inside buildPageFrame()).
//
// Omron FINS/TCP PLCs live in the Modbus config as protocol=2: this page is a
// filtered editor over /api/modbus/config (fetch → replace only the Omron
// entries → POST), so Modbus and S7 entries are never touched.
//
// Text: the page carries its own EN/PT dictionary (the rest of the firmware
// pages get PT from the pack language; this one is JS-built, so data-i18n
// cannot reach the nodes it creates). Language follows the browser; English is
// the fallback, as everywhere else.
#pragma once
#include <Arduino.h>

static const char PAGE_OMRON_HTML[] PROGMEM = R"OMHTML(<div class='page omron'><div class='wrap'>
<style>
.omron .om-compact{width:auto!important;max-width:none!important;margin:0!important;padding:5px 12px!important;border-radius:4px!important;min-height:30px!important;height:auto!important;display:inline-block!important;line-height:1.2;font-size:12px!important}
.omron .om-compact.om-x{padding:3px 8px!important;min-height:22px!important;font-size:11px!important;border-radius:3px!important}
.omron .section-box{border:2px solid #3b82f6;border-radius:8px;padding:20px;background:#0f172a;margin-top:16px}
.omron h1{margin:0 0 12px 0!important}
.omron h2.section-title{font-size:18px!important;margin:0 0 10px 0!important;color:#67e8f9!important}
.omron .sub{text-align:center;color:#67e8f9;font-size:13px;margin:8px 0 16px}
.omron .links{display:flex;gap:8px;flex-wrap:wrap;justify-content:center;margin-bottom:4px}
.omron .links a{font-size:13px;color:#60a5fa;text-decoration:none}
.omron .links .sep{color:#475569}
.omron .plc{border:1px solid #0891b2;border-radius:6px;padding:14px;margin:0 0 12px;background:#1e293b}
.omron .plc header{display:flex;align-items:center;justify-content:space-between;gap:10px;flex-wrap:wrap;margin:0 0 10px}
.omron .plc h4{margin:0;font-size:14px;color:#dbeafe}
.omron .grid{display:flex;gap:10px;flex-wrap:wrap;align-items:flex-end}
.omron label.f{display:flex;flex-direction:column;gap:3px;font-size:11px;color:#94a3b8}
.omron input,.omron select{width:100%;min-height:28px!important;height:auto!important;padding:4px!important;background:#0f172a;color:#f1f5f9;border:1px solid #334155!important;border-radius:3px!important;font-size:12px!important}
.omron label.f input,.omron label.f select{padding:6px!important;border-radius:4px!important;font-size:13px!important}
.omron input[type=checkbox]{width:14px;height:14px;min-height:0!important;accent-color:#0891b2}
.omron table{width:100%;border-collapse:collapse;font-size:12px;margin-top:10px}
.omron th{font-size:11px!important;color:#60a5fa;padding:4px;text-align:left;font-weight:600;border:none}
.omron td{padding:3px 4px;text-align:left;border:none}
.omron .badge{font-size:11px;padding:2px 8px;border-radius:999px;border:1px solid #334155;color:#94a3b8;background:transparent;cursor:pointer}
.omron .badge.on{color:#86efac;border-color:#166534;background:#052e16}
.omron .row{display:flex;gap:8px;flex-wrap:wrap;align-items:center}
.omron .ok{color:#86efac}.omron .err{color:#fca5a5}.omron .muted{color:#94a3b8}
#omMsg{min-height:18px;font-size:13px}
.omron-tab-bar{display:grid;grid-template-columns:repeat(auto-fit,minmax(150px,1fr));gap:10px;margin:18px 0 0 0}
.omron-tab-btn{border:2px solid #3b82f6;border-radius:999px;background:#0f172a;color:#bfdbfe;padding:10px 16px;font-size:13px;cursor:pointer;min-height:44px;width:100%;display:flex;align-items:center;justify-content:center;line-height:1.25;text-align:center}
.omron-tab-btn.active{background:#1d4ed8;color:#fff;box-shadow:0 0 0 1px rgba(96,165,250,.35) inset}
.omron-tab-panel{display:none}
.omron-tab-panel.active{display:block}
@media(max-width:480px){.omron-tab-bar{grid-template-columns:repeat(2,minmax(0,1fr))}.omron-tab-btn{font-size:12px;padding:10px 12px}}
</style>
<script>
// EN/PT dictionary for the strings this page builds in JS.
// Follow the board's language (auto.js stores it), not the browser locale: with the page
// labels coming from data-i18n, a PT browser on an EN board mixed two languages.
var OM_PT = (function(){
 try { var c=localStorage.getItem('ui_lang_code'); if(c) return c.toLowerCase().indexOf('pt')===0; } catch(e){}
 return ((navigator.language||'').toLowerCase().indexOf('pt')===0);
})();
var OM_S = {
 en:{home:'Home',charts:'Charts',live:'Live',title:'\uD83D\uDCE1 Omron PLCs',
     sub:'Up to 4 PLCs over FINS/TCP (port 9600). Registers use the word address in the area; data stays in its own _OMRON_ files.',
     sec1:'1) PLCs',sec2:'2) Live values',add:'+ Add PLC',saveAll:'Save all',noPlc:'No Omron PLC yet - use "+ Add PLC".',
     plc:'PLC',enabled:'enabled',disabled:'disabled',enable:'enable',remove:'Remove',
     host:'Host',port:'Port',node:'Node',area:'Area',poll:'Poll (min)',
     word:'Word',type:'Type',label:'Label',unit:'Unit',scale:'Scale',bit:'Bit',log:'Log',
     addReg:'+ Register',saveThis:'Save this PLC',reg:'Reg',noData:'No live data.',noCfg:'No Omron PLC configured.',
     saved:'Saved.',max4:'Maximum 4 PLCs.',savedFail:'Error: ',
     legend:'\u24D8 If it won\'t connect',expand:'(click to expand)',
     l1:'FINS/TCP enabled: the PLC must accept FINS over Ethernet on port 9600 (not Host Link/RS-232).',
     l2:'Node number: the FINS node is usually the last IP octet; set it in Node when the PLC uses another number.',
     l3:'Area: DM = D (data memory), CIO = CIO, W = work, H = holding. DM is proven; the others need a bench check.',
     l4:'Address: the Word field is the word address inside the area (DM100 = word 100).',
     l5:'Network: the PLC must be reachable on this P4 Ethernet; FINS is plain text - use a VLAN/VPN.',
     tAdd:'Add an Omron PLC (max 4 per board)',tSave:'Save every PLC shown on this page',tEnable:'Poll this PLC over FINS/TCP',
     tRemove:'Remove this PLC (saved when you press Save)',tHost:'PLC IP on the machine network',tPort:'FINS/TCP port (default 9600)',
     tNode:'FINS node (0 = last IP octet)',tUdp:'FINS over UDP instead of TCP (legacy PLCs)',tArea:'Memory area read: DM, CIO, W or H',tPoll:'Poll interval in minutes (minimum 1)',
     tWord:'Word address inside the area (DM100 = 100)',tType:'Register type (WORD/INT/DWORD/DINT/REAL)',tLabel:'Name shown in the RX line, CSV and chart',
     tUnit:'Engineering unit',tScale:'Multiplier from the raw word',tBit:'Bit 0-15 extracted from the word (BOOL)',tLog:'Log this register to the day CSV and chart',
     tAddReg:'Add one register',tSaveThis:'Save only this PLC, leaving the others untouched',tDelReg:'Remove this register',
     impTitle:'\u24D8 Import symbols (Name;Word;Type;Unit)',impHint:'One register per line: Name;Word;Type;Unit (Type = WORD/INT/DWORD/DINT/REAL/BOOL)',impPh:'MotorSpeed;100;INT;rpm',
     impGo:'Import into PLC',impPlc:'Target PLC',impDone:'registers added:',
     enableAll:'Activate all',disableAll:'Deactivate all',tToggle:'Turn every Omron PLC on or off in one click',
     allActive:'Omron active (all PLCs)',test:'Test',tTest:'Test connection with these values (FINS node handshake)',
     write:'Write',tWordW:'Word (DM address) to write',tValW:'16-bit value to write',tSend:'Write it to the PLC (FINS Memory Area Write)',ok:'OK',fail:'failed',
     whyNoLink:'no link - FINS on port 9600, node number, PLC on this network',whyEnd:'PLC answered end code 0x'},
 pt:{home:'In\u00EDcio',charts:'Gr\u00E1ficos',live:'Live',title:'\uD83D\uDCE1 PLCs Omron',
     sub:'At\u00E9 4 PLCs por FINS/TCP (porta 9600). Os registos usam o endere\u00E7o de palavra na \u00E1rea; os dados ficam nos ficheiros _OMRON_.',
     sec1:'1) PLCs',sec2:'2) Valores live',add:'+ Adicionar PLC',saveAll:'Gravar tudo',noPlc:'Ainda n\u00E3o h\u00E1 PLC Omron - usa "+ Adicionar PLC".',
     plc:'PLC',enabled:'activo',disabled:'inactivo',enable:'activar',remove:'Remover',
     host:'IP',port:'Porta',node:'N\u00F3',area:'\u00C1rea',poll:'Poll (min)',
     word:'Palavra',type:'Tipo',label:'Nome',unit:'Unidade',scale:'Escala',bit:'Bit',log:'Log',
     addReg:'+ Registo',saveThis:'Gravar este PLC',reg:'Reg',noData:'Sem dados live.',noCfg:'Nenhum PLC Omron configurado.',
     saved:'Gravado.',max4:'M\u00E1ximo 4 PLCs.',savedFail:'Erro: ',
     legend:'\u24D8 Se n\u00E3o liga',expand:'(clica para abrir)',
     l1:'FINS/TCP ligado: o PLC tem de aceitar FINS por Ethernet na porta 9600 (n\u00E3o Host Link/RS-232).',
     l2:'N\u00F3 FINS: normalmente o \u00FAltimo octeto do IP; p\u00F5e o valor em N\u00F3 quando o PLC usa outro n\u00FAmero.',
     l3:'\u00C1rea: DM = D (mem\u00F3ria de dados), CIO = CIO, W = work, H = holding. S\u00F3 a DM est\u00E1 provada; as outras precisam de bancada.',
     l4:'Endere\u00E7o: o campo Palavra \u00E9 o endere\u00E7o de palavra dentro da \u00E1rea (DM100 = palavra 100).',
     l5:'Rede: o PLC tem de estar alcan\u00E7\u00E1vel na Ethernet deste P4; FINS \u00E9 texto simples - usa VLAN/VPN.',
     tAdd:'Adiciona um PLC Omron (m\u00E1ximo 4 por board)',tSave:'Grava todos os PLCs mostrados nesta p\u00E1gina',tEnable:'Faz poll deste PLC por FINS/TCP',
     tRemove:'Remove este PLC (gravado ao pressionar Gravar)',tHost:'IP do PLC na rede da m\u00E1quina',tPort:'Porta FINS/TCP (omiss\u00E3o 9600)',
     tNode:'N\u00F3 FINS (0 = \u00FAltimo octeto do IP)',tUdp:'FINS por UDP em vez de TCP (PLCs antigos)',tArea:'\u00C1rea lida: DM, CIO, W ou H',tPoll:'Intervalo de poll em minutos (m\u00EDnimo 1)',
     tWord:'Endere\u00E7o de palavra dentro da \u00E1rea (DM100 = 100)',tType:'Tipo do registo (WORD/INT/DWORD/DINT/REAL)',tLabel:'Nome que aparece na linha RX, CSV e gr\u00E1fico',
     tUnit:'Unidade de engenharia',tScale:'Multiplicador do word cru',tBit:'Bit 0-15 extra\u00EDdo da palavra (BOOL)',tLog:'Grava este registo no CSV do dia e no gr\u00E1fico',
     tAddReg:'Adiciona um registo',tSaveThis:'Grava s\u00F3 este PLC, sem tocar nos outros',tDelReg:'Remove este registo',
     impTitle:'\u24D8 Importar s\u00EDmbolos (Nome;Palavra;Tipo;Unidade)',impHint:'Um registo por linha: Nome;Palavra;Tipo;Unidade (Tipo = WORD/INT/DWORD/DINT/REAL/BOOL)',impPh:'VelocidadeMotor;100;INT;rpm',
     impGo:'Importar para o PLC',impPlc:'PLC destino',impDone:'registos adicionados:',
     enableAll:'Activar todos',disableAll:'Desactivar todos',tToggle:'Liga ou desliga todos os PLCs Omron de uma vez',
     allActive:'Omron activo (todos os PLCs)',test:'Testar',tTest:'Testa a ligação com estes valores (handshake FINS)',
     write:'Escrever',tWordW:'Palavra (endere\u00E7o DM) a escrever',tValW:'Valor 16-bit a escrever',tSend:'Escreve no PLC (FINS Memory Area Write)',ok:'OK',fail:'falhou',
     whyNoLink:'sem liga\u00E7\u00E3o - FINS na porta 9600, n\u00F3, PLC nesta rede',whyEnd:'o PLC respondeu end code 0x'}
};
function om(k){var d=OM_PT?OM_S.pt:OM_S.en;return (d[k]!==undefined)?d[k]:(OM_S.en[k]!==undefined?OM_S.en[k]:k);}
</script>

<div class='actions nav-inicio'><a href='/' class='btn' data-i18n='btnHome' title='' id='omHome'>Home</a></div>
<div class='links'><a href='/sensor-charts' id='omCharts' title=''>Charts</a></div>
<h1 id='omTitle'></h1>
<p class='sub' id='omSub'></p>

<div class='section-box' id='omSec1'><h2 class='section-title' id='omH2a'></h2>
 <div class='row' style='margin-bottom:10px'>
  <button class='om-compact' id='add' type='button' style='padding:7px 16px;background:#1d4ed8;color:white;border:none;cursor:pointer;font-size:13px' title=''>+ Add PLC</button>
  <button class='om-compact' id='save' type='button' style='padding:10px 22px;background:#0e7490;color:white;border:none;cursor:pointer;font-size:14px;font-weight:bold' title=''>Save all</button>
  <label style='display:flex;align-items:center;gap:8px;cursor:pointer;font-size:13px' title=''><input type='checkbox' id='omAll'><span id='omAllLbl'></span></label>
  <span id='omMsg'></span>
 </div>
 <details id='omImport' style='border:1px solid #0e7490;border-radius:8px;background:#0c1e35;margin:10px 0;padding:0'>
  <summary id='omImportSum' style='cursor:pointer;padding:10px 14px;color:#67e8f9;font-size:12px;font-weight:bold;list-style:none'></summary>
  <div style='padding:0 14px 10px 14px'>
   <textarea id='omSym' rows='5' style='width:100%;background:#0f172a;color:#f1f5f9;border:1px solid #334155;border-radius:4px;font-size:12px' title=''></textarea>
   <div class='row' style='margin-top:6px'>
    <select id='omSymPlc' style='width:120px' title=''></select>
    <button class='om-compact' type='button' id='omSymGo' style='background:#065f46;color:white;border:none;cursor:pointer' title=''></button>
   </div>
  </div>
 </details>
 <div id='plcs'></div>
</div>

<div class='section-box' id='omSec2'><h2 class='section-title' id='omH2b'></h2>
 <div id='live' class='muted'></div>
</div>

<details id='omLegend' style='border:1px solid #0e7490;border-radius:8px;background:#0c1e35;margin-top:16px;padding:0'>
 <summary id='omLegendSum' style='cursor:pointer;padding:12px 18px;color:#67e8f9;font-size:13px;font-weight:bold;list-style:none;display:flex;align-items:center;gap:8px'></summary>
 <div style='padding:0 18px 4px 18px'>
  <ul id='omLegendUl' style='margin:0;padding-left:20px;font-size:13px;line-height:1.7;color:#cbd5e1'></ul>
 </div>
</details>
</div>
<script>
var CFG=null, LIVE=null, TYPES=['WORD','INT','DWORD','DINT','REAL','BOOL (bit)'];
function el(id){return document.getElementById(id);}
function esc(s){return String(s==null?'':s).replace(/[&<>"']/g,function(c){return '&#'+c.charCodeAt(0)+';';});}
function omronList(){return ((CFG&&CFG.devices)||[]).filter(function(d){return (d.protocol|0)===2;});}

function applyImportText(){
  el('omImportSum').textContent=om('impTitle');
  el('omSym').title=om('impHint');
  el('omSym').placeholder=om('impPh');
  el('omSymGo').textContent=om('impGo');
  el('omSymGo').title=om('impGo');
  el('omSymPlc').title=om('impPlc');
  var l=omronList();
  el('omSymPlc').innerHTML=l.map(function(d,i){return '<option value="'+i+'">'+esc(d.name||('PLC '+(i+1)))+'</option>';}).join('');
}
function importSymbols(){
  var l=omronList(); var di=Number(el('omSymPlc').value||0); var d=l[di];
  if(!d){ el('omMsg').textContent=om('noPlc'); return; }
  var lines=(el('omSym').value||'').split(/\r?\n/);
  var added=0;
  lines.forEach(function(ln){
    ln=ln.trim(); if(!ln||ln.charAt(0)==='#') return;
    var p=ln.split(/[;,\t]/);
    if(p.length<2) return;
    var name=(p[0]||'').trim();
    var addr=parseInt((p[1]||'').trim(),10);
    if(!isFinite(addr)||addr<0) return;
    var t=(p[2]||'WORD').trim().toUpperCase();
    var unit=(p[3]||'').trim();
    var typeIdx=TYPES.indexOf(t); if(typeIdx<0) typeIdx=(t==='BOOL'?5:0);
    (d.regs=d.regs||[]).push({addr:addr,type:typeIdx,label:name||('Word '+addr),unit:unit,scale:1,offset:0,log:true});
    added++;
  });
  collect(); render(); applyImportText();
  el('omMsg').textContent=om('impDone')+' '+added;
  el('omMsg').className='ok';
}
function applyText(){
  el('omHome').textContent=om('home'); el('omCharts').textContent=om('charts');
  el('omCharts').title=om('charts'); el('omHome').title=om('home');
  el('omTitle').textContent=om('title'); el('omSub').textContent=om('sub');
  el('omH2a').textContent=om('sec1'); el('omH2b').textContent=om('sec2');
  el('add').textContent=om('add'); el('add').title=om('tAdd');
  el('save').textContent=om('saveAll'); el('save').title=om('tSave');
  el('omAllLbl').textContent = om('allActive');
  el('omAll').title = om('tToggle');
  el('omLegendSum').innerHTML=om('legend')+' <span style="color:#94a3b8;font-weight:normal;font-size:12px">'+om('expand')+'</span>';
  el('omLegendUl').innerHTML=['l1','l2','l3','l4','l5'].map(function(k){return '<li>'+om(k)+'</li>';}).join('');
  applyImportText();
}

function rowHtml(d,di){
  var regs=(d.regs||[]).map(function(r,ri){return regRow(di,ri,r);}).join('');
  return '<div class="plc" data-di="'+di+'">'
   +'<header><h4>'+om('plc')+' '+(di+1)+'</h4>'
   +'<span class="badge '+(d.enabled?'on':'')+'">'+(d.enabled?om('enabled'):om('disabled'))+'</span>'
   +'<label class="badge" style="display:flex;gap:6px;align-items:center;cursor:pointer"><input type="checkbox" data-k="enabled"'+(d.enabled?' checked':'')+' title="'+esc(om('tEnable'))+'"> '+om('enable')+'</label>'
   +'<button class="om-compact" type="button" data-testplc="'+di+'" style="background:#0e7490;color:white;border:none;cursor:pointer" title="'+esc(om('tTest'))+'">'+om('test')+'</button>'
   +'<span id="omt_'+di+'" class="muted" style="font-size:12px"></span>'
   +'<button class="om-compact" type="button" data-delplc="'+di+'" style="background:#7f1d1d;color:white;border:none;cursor:pointer" title="'+esc(om('tRemove'))+'">'+om('remove')+'</button></header>'
   +'<div class="grid">'
   +'<label class="f">'+om('host')+'<input type="text" maxlength="63" value="'+esc(d.tcpHost)+'" data-k="tcpHost" placeholder="192.168.1.20" title="'+esc(om('tHost'))+'"></label>'
   +'<label class="f">'+om('port')+'<input type="number" min="1" max="65535" value="'+(d.tcpPort||9600)+'" data-k="tcpPort" title="'+esc(om('tPort'))+'"></label>'
   +'<label class="f">'+om('node')+'<input type="number" min="0" max="254" value="'+(d.omronNode||0)+'" data-k="omronNode" title="'+esc(om('tNode'))+'"></label>'
   +'<label class="f">'+om('area')+'<select data-k="omronArea" style="width:90px" title="'+esc(om('tArea'))+'">'
   +'<option value="130"'+((d.omronArea==null||d.omronArea===130)?' selected':'')+'>DM</option>'
   +'<option value="176"'+(d.omronArea===176?' selected':'')+'>CIO</option>'
   +'<option value="177"'+(d.omronArea===177?' selected':'')+'>W</option>'
   +'<option value="178"'+(d.omronArea===178?' selected':'')+'>H</option></select></label>'
   +'<label class="f">'+om('poll')+'<input type="number" min="1" max="120" value="'+Math.max(1,Math.round(Number(d.pollMs||60000)/60000))+'" data-k="pollMin" title="'+esc(om('tPoll'))+'"></label>'
   +'<label class="f" style="flex-direction:row;align-items:center;gap:6px;padding-bottom:6px"><input type="checkbox" data-k="omronUdp"'+(d.omronUdp?' checked':'')+' title="'+esc(om('tUdp'))+'"> UDP</label>'
   +'</div>'
   +'<table><thead><tr><th title="'+esc(om('tWord'))+'">'+om('word')+'</th><th title="'+esc(om('tType'))+'">'+om('type')+'</th><th title="'+esc(om('tLabel'))+'">'+om('label')+'</th><th title="'+esc(om('tUnit'))+'">'+om('unit')+'</th><th title="'+esc(om('tScale'))+'">'+om('scale')+'</th><th title="'+esc(om('tBit'))+'">'+om('bit')+'</th><th title="'+esc(om('tLog'))+'">'+om('log')+'</th><th></th></tr></thead><tbody>'+regs+'</tbody></table>'
   +'<div class="row" style="margin-top:8px"><button class="om-compact" type="button" data-addreg="'+di+'" style="background:#065f46;color:white;border:none;cursor:pointer" title="'+esc(om('tAddReg'))+'">'+om('addReg')+'</button>'
   +'<button class="om-compact" type="button" data-apply="'+di+'" style="background:#0e7490;color:white;border:none;cursor:pointer" title="'+esc(om('tSaveThis'))+'">'+om('saveThis')+'</button></div>'
   +'</div>';
}
function regRow(di,ri,r){
  return '<tr>'
   +'<td><input type="number" min="0" max="65535" value="'+(r.addr||0)+'" style="width:70px" data-k="addr" title="'+esc(om('tWord'))+'"></td>'
   +'<td><select style="width:110px" data-k="type" title="'+esc(om('tType'))+'">'+TYPES.map(function(t,i){return '<option value="'+i+'"'+(Number(r.type||0)===i?' selected':'')+'>'+t+'</option>';}).join('')+'</select></td>'
   +'<td><input type="number" min="0" max="15" value="'+(r.bit||0)+'" style="width:52px" data-k="bit" title="'+esc(om('tBit'))+'"></td>'
   +'<td><input type="text" maxlength="23" value="'+esc(r.label)+'" style="width:110px" data-k="label" title="'+esc(om('tLabel'))+'"></td>'
   +'<td><input type="text" maxlength="7" value="'+esc(r.unit)+'" style="width:60px" data-k="unit" title="'+esc(om('tUnit'))+'"></td>'
   +'<td><input type="number" step="any" value="'+(r.scale==null?1:r.scale)+'" style="width:70px" data-k="scale" title="'+esc(om('tScale'))+'"></td>'
   +'<td><input type="checkbox"'+(r.log===false?'':' checked')+' data-k="log" title="'+esc(om('tLog'))+'"></td>'
   +'<td style="width:34px"><button class="om-compact om-x" type="button" data-del="'+di+':'+ri+'" style="background:#7f1d1d;color:white;border:none;cursor:pointer" title="'+esc(om('tDelReg'))+'">&#10005;</button></td>'
   +'</tr>';
}
function render(){
  var l=omronList();
  el('plcs').innerHTML = l.length ? l.map(function(d,i){return rowHtml(d,i);}).join('') : '<p class="muted">'+om('noPlc')+'</p>';
  var allCb=el('omAll'); if(allCb) allCb.checked=l.some(function(d){return d.enabled;});
  el('plcs').querySelectorAll('[data-testplc]').forEach(function(b){b.onclick=function(){
    var i=Number(b.getAttribute('data-testplc')); var card=b.closest('.plc'); var st=el('omt_'+i); if(!card)return;
    var gv=function(k){var f=card.querySelector('.grid [data-k="'+k+'"]'); return f?f.value:'';};
    var udp=card.querySelector('.grid [data-k="omronUdp"]'); var hasUdp=!!(udp&&udp.checked);
    if(st)st.textContent='...';
    fetch('/api/omron/test',{method:'POST',headers:{'Content-Type':'application/x-www-form-urlencoded'},body:'host='+encodeURIComponent(gv('tcpHost'))+'&port='+encodeURIComponent(gv('tcpPort'))+'&node='+encodeURIComponent(gv('omronNode'))+(hasUdp?'&udp=1':'')})
     .then(function(r){return r.json();})
     .then(function(d2){if(st)st.textContent=d2.success?('OK node '+d2.node):('\u2717 '+esc(d2.error||'fail'));})
     .catch(function(e){if(st)st.textContent='\u2717 '+e;});
  };});
  el('plcs').querySelectorAll('.plc [data-k="enabled"]').forEach(function(cb){cb.onchange=function(){save();};});
  el('plcs').querySelectorAll('[data-delplc]').forEach(function(b){b.onclick=function(){delPlc(Number(b.getAttribute('data-delplc')));};});
  el('plcs').querySelectorAll('[data-del]').forEach(function(b){b.onclick=function(){var p=b.getAttribute('data-del').split(':');delReg(Number(p[0]),Number(p[1]));};});
  el('plcs').querySelectorAll('[data-addreg]').forEach(function(b){b.onclick=function(){addReg(Number(b.getAttribute('data-addreg')));};});
  el('plcs').querySelectorAll('[data-apply]').forEach(function(b){b.onclick=function(){save(true);};});
}
function collect(){
  var l=omronList();
  el('plcs').querySelectorAll('.plc').forEach(function(card,i){
    var d=l[i]; if(!d) return;
    var ec=card.querySelector('[data-k="enabled"]'); if(ec) d.enabled=!!ec.checked;
    card.querySelectorAll('.grid [data-k]').forEach(function(f){
      var k=f.getAttribute('data-k');
      if(k==='pollMin'){d.pollMs=Math.max(1,Number(f.value))*60000;return;}
      if(f.type==='checkbox'){d[k]=!!f.checked;return;}
      if(f.type==='number'){var n=Number(f.value);d[k]=isFinite(n)?n:0;return;}
      d[k]=f.value;
    });
    d.regs=[];
    card.querySelectorAll('tbody tr').forEach(function(tr){
      var r={};
      tr.querySelectorAll('[data-k]').forEach(function(f){
        var k=f.getAttribute('data-k');
        if(f.type==='checkbox'){r[k]=!!f.checked;return;}
        if(f.type==='number'){r[k]=f.value===''?0:Number(f.value);return;}
        r[k]=f.value;
      });
      d.regs.push(r);
    });
  });
}
function save(){
  try{collect();}catch(e){}
  var devs=omronList();
  var rest=((CFG&&CFG.devices)||[]).filter(function(d){return (d.protocol|0)!==2;});
  CFG.devices=rest.concat(devs);
  fetch('/api/modbus/config',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify(CFG)})
   .then(function(r){return r.json();})
   .then(function(d){
     el('omMsg').textContent=d.success?om('saved'):(om('savedFail')+(d.message||d.msg||'save failed'));
     el('omMsg').className=d.success?'ok':'err';
     if(d.success)load();
   })
   .catch(function(e){el('omMsg').textContent=om('savedFail')+e;el('omMsg').className='err';});
}
function addPlc(){
  var l=omronList();
  if(l.length>=4){el('omMsg').textContent=om('max4');el('omMsg').className='err';return;}
  var all=(CFG&&CFG.devices)||[];
  all.push({slaveId:7,name:'Omron '+(l.length+1),enabled:true,isTcp:true,protocol:2,tcpHost:'192.168.1.20',tcpPort:9600,
            omronNode:0,omronArea:130,pollMs:60000,retries:1,timeoutMs:3000,
            regs:[{addr:100,type:0,label:'Word 100',unit:'',scale:1,offset:0,log:true}]});
  CFG.devices=all; render();
}
function delPlc(i){
  var l=omronList(); if(!l[i])return;
  var all=(CFG&&CFG.devices)||[]; var idx=all.indexOf(l[i]); if(idx>=0)all.splice(idx,1);
  CFG.devices=all; render();
}
function addReg(di){
  var l=omronList(); if(!l[di])return;
  (l[di].regs=l[di].regs||[]).push({addr:0,type:0,label:om('reg'),unit:'',scale:1,offset:0,log:true});
  collect(); render();
}
function delReg(di,ri){
  var l=omronList(); if(!l[di]||!l[di].regs)return;
  l[di].regs.splice(ri,1); collect(); render();
}
function omDeviceIndex(di){
  var l=omronList(), all=(CFG&&CFG.devices)||[];
  return (l[di] ? all.indexOf(l[di]) : -1);
}
function omWrite(di){
  var w=el('ow_'+di), v=el('owv_'+di), st=el('ows_'+di);
  if(!w||!v) return;
  var idx=omDeviceIndex(di);
  if(idx<0){ if(st)st.textContent=om('fail'); return; }
  var word=Number(w.value), val=Number(v.value);
  if(!isFinite(word)||!isFinite(val)){ if(st)st.textContent=om('fail'); return; }
  fetch('/api/omron/write?dev='+idx+'&word='+word+'&value='+val,{method:'POST'})
   .then(function(r){return r.json();})
   .then(function(d){
     if(st) st.textContent = d.success ? om('ok') : (om('fail')+' (0x'+((d.code|0)<16?'0':'')+((d.code|0).toString(16).toUpperCase())+')');
     if(d.success) poll();
   })
   .catch(function(e){ if(st)st.textContent=om('fail')+' '+e; });
}
function why(lv){
  var e=lv.omronErr|0, c=lv.omronCode|0;
  if(!e) return '';
  var t = (e===1) ? om('whyNoLink') : (om('whyEnd')+((c<16?'0':'')+c.toString(16).toUpperCase()));
  return ' <span class="err" style="font-size:12px">&#9888; '+t+'</span>';
}
function renderLive(){
  var l=omronList();
  var _all=(CFG&&CFG.devices)||[];
  if(!LIVE){el('live').textContent=om('noData');return;}
  if(!l.length){el('live').textContent=om('noCfg');return;}
  el('live').innerHTML=l.map(function(d,di){
    var lv=(LIVE||[]).filter(function(x){return x.name===d.name;})[0];
    if(!lv)return '<p class="muted">'+esc(d.name)+': '+om('noData')+'</p>';
    return '<div style="margin:0 0 12px"><b>'+esc(d.name)+'</b> <span class="muted">polls '+lv.pollCount+' &middot; errors '+lv.errorCount+'</span>'+why(lv)
      +'<div class="row" style="margin:6px 0 8px"><span class="muted" style="font-size:12px">'+om('write')+'</span>'
      +'<input type="number" min="0" max="65535" placeholder="word" id="ow_'+di+'" style="width:80px" title="'+esc(om('tWordW'))+'">'
      +'<input type="number" min="0" max="65535" placeholder="value" id="owv_'+di+'" style="width:90px" title="'+esc(om('tValW'))+'">'
      +'<button class="om-compact" type="button" onclick="omWrite('+di+')" style="background:#0e7490;color:white;border:none;cursor:pointer" title="'+esc(om('tSend'))+'">'+om('write')+'</button>'
      +'<span id="ows_'+di+'" class="muted" style="font-size:12px"></span></div>'
      +'<table><tbody>'+(lv.regs||[]).map(function(r){
        return '<tr><td>'+esc(r.label)+'</td><td class="'+(r.ok?'ok':'err')+'">'+Number(r.val).toFixed(3)+'</td><td class="muted">'+esc(r.unit||'')+'</td></tr>';
      }).join('')+'</tbody></table></div>';
  }).join('');
}
function load(keepMsg){
  return fetch('/api/modbus/config',{cache:'no-store'}).then(function(r){return r.json();}).then(function(d){
    CFG=d; render(); if(!keepMsg)el('omMsg').textContent=''; return d;
  });
}
function poll(){
  fetch('/api/modbus/live',{cache:'no-store'}).then(function(r){return r.json();}).then(function(d){LIVE=d;renderLive();}).catch(function(){});
}
function omTabs(){
  var wrap=document.querySelector('.omron .wrap');
  var boxes=[el('omSec1'),el('omSec2')];
  if(!wrap||boxes.length<2)return;
  var bar=document.createElement('div'); bar.className='omron-tab-bar';
  function show(i){
    boxes.forEach(function(b,j){b.className='section-box omron-tab-panel'+(j===i?' active':'');});
    Array.prototype.forEach.call(bar.children,function(x,j){x.className='omron-tab-btn'+(j===i?' active':'');});
  }
  boxes.forEach(function(box,i){
    var h=box.querySelector('h2'); var label=h?h.textContent.trim():('Tab '+(i+1));
    var b=document.createElement('button'); b.type='button'; b.className='omron-tab-btn'; b.textContent=label;
    b.title=label; b.onclick=function(){show(i);}; bar.appendChild(b);
  });
  wrap.insertBefore(bar,boxes[0]); show(0);
}
applyText();
el('omAll').onchange=function(){
  var l=omronList(); if(!l.length){ el('omMsg').textContent=om('noPlc'); this.checked=false; return; }
  var on=this.checked; l.forEach(function(d){d.enabled=on;});
  document.querySelectorAll('.plc [data-k="enabled"]').forEach(function(cb){cb.checked=on;});
  save();
};
el('add').onclick=addPlc;
el('save').onclick=function(){save();};
el('omSymGo').onclick=importSymbols;
load().then(function(){omTabs();poll();});
setInterval(poll,5000);
</script></div>)OMHTML";
