// page_s7_asset.h — /s7 page, one fragment served inside buildPageFrame().
#pragma once

#include <Arduino.h>

static const char PAGE_S7_HTML[] PROGMEM = R"S7HTML(<div class='page s7'><div class='wrap'>
<style>
/* core.css turns inputs into 36px blocks and buttons into 48px full-width
   pills (all !important). This is a dense editor: same compact metrics the
   Modbus page uses (.mb-compact, T48-14). */
.s7 input,.s7 select{min-height:30px!important;height:30px!important;padding:4px 8px!important;border-radius:6px!important;font-size:13px!important;width:100%}
.s7 .btn,.s7 button{width:auto!important;max-width:none!important;margin:0!important;padding:5px 12px!important;border-radius:6px!important;min-height:30px!important;height:auto!important;display:inline-block!important;line-height:1.2!important;font-size:13px!important}
.s7 td .btn,.s7 .plc header .btn{padding:3px 10px!important;min-height:26px!important}
.s7 table td{padding:4px 6px}
.s7 h1{font-size:22px!important;margin:0 0 6px!important;text-align:left!important}
/* Home is not an editor control: keep the core pill (40 px, rounded, centred)
   that every other page uses - the compact rule above was squashing it. */
.s7 .nav-inicio .btn{width:100%!important;max-width:420px!important;margin:0 auto!important;padding:8px 24px!important;min-height:40px!important;border-radius:9999px!important;display:block!important;font-size:16px!important;line-height:16px!important}
/* core.css has no .section-box: draw the same box the Modbus page does. */
.s7 .section-box{border:2px solid #3b82f6;border-radius:8px;padding:20px;background:#0f172a;margin-top:16px}
.s7 h2.section-title{font-size:15px!important;margin:14px 0 8px!important;text-align:left!important;color:#93c5fd!important}
.s7 .row button{width:auto!important;min-width:130px;flex:0 0 auto;padding:7px 14px!important}
.s7 .plc header .btn{width:auto!important;padding:5px 12px!important;margin:0}
.s7 td button{width:auto!important;min-width:0;padding:4px 10px!important}
.s7 .plc{border:1px solid #1e40af;border-radius:10px;padding:12px;margin:0 0 12px;background:rgba(15,23,42,.55)}
.s7 .plc header{display:flex;align-items:center;gap:10px;flex-wrap:wrap;margin:0 0 10px}
.s7 .plc h4{margin:0;font-size:14px;color:#dbeafe}
.s7 .grid{display:grid;grid-template-columns:repeat(auto-fit,minmax(150px,1fr));gap:10px}
.s7 label.f{display:flex;flex-direction:column;gap:4px;font-size:12px;color:#94a3b8}
.s7 table{width:100%;border-collapse:collapse;font-size:13px;margin-top:10px}
.s7 th,.s7 td{padding:6px;text-align:left;border-bottom:1px solid #1e3a5f}
.s7 th{color:#94a3b8;font-size:12px;font-weight:600}
.s7 td input{width:100%}
.s7 .badge{font-size:12px;padding:2px 8px;border-radius:999px;border:1px solid #334155;color:#94a3b8}
.s7 .badge.on{color:#86efac;border-color:#166534;background:#052e16}
.s7 .badge.off{color:#fca5a5;border-color:#7f1d1d;background:#2a0a0a}
.s7 .row{display:flex;gap:8px;flex-wrap:wrap;align-items:center}
.s7 .ok{color:#86efac}.s7 .err{color:#fca5a5}.s7 .muted{color:#94a3b8}
#s7msg{min-height:18px;font-size:13px}
</style>
<div class='actions nav-inicio'><a href='/' class='btn' data-i18n='btnHome' title='Back to the home page'>Home</a></div>
<h1>&#128268; S7 — Siemens PLCs</h1>
<p class='muted' style='margin:0 0 10px'>Up to 4 PLCs over S7comm (ISO-on-TCP, port 102). Address is the <b>word index</b> in the DB (DBW n); type/scale/offset apply as configured. Data goes to its own files (<code>_S7_</code>), never into the Modbus ones.</p>

<div class='section-box'><h2 class='section-title'>1) PLCs</h2>
<div id='plcs'></div>
<div class='row' style='margin-top:6px'>
<button class='btn' id='add' type='button' title="Add an S7 PLC (max 4 per board)">+ Add PLC</button>
<button class='btn' id='save' type='button' title="Save every PLC shown on this page">Save all</button>
<span id='s7msg' class='muted'></span>
</div>
</div>

<div class='section-box'><h2 class='section-title'>2) Live values</h2>
<div id='live' class='muted'>Loading…</div>
</div>
<script>
var CFG=null, LIVE=null, TYPES=['UINT16','INT16','UINT32','INT32','FLOAT32'];
function el(id){return document.getElementById(id);}
function esc(s){return String(s==null?'':s).replace(/[&<>"']/g,function(c){return {'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;',"'":'&#39;'}[c];});}
function s7list(){return (CFG&&CFG.devices?CFG.devices.filter(function(d){return Number(d.protocol||0)===1;}):[]);}
function regRow(di,ri,r){return '<tr>'
 +'<td><input type="number" min="0" max="65535" value="'+(r.addr||0)+'" data-k="addr" title="Word index in the DB (DBW n); byte offset = n*2"></td>'
 +'<td><select data-k="type" title="Register type (Siemens Int = INT16, Real = FLOAT32 over two words)">'+TYPES.map(function(t,i){return '<option value="'+i+'"'+(Number(r.type||0)===i?' selected':'')+'>'+t+'</option>';}).join('')+'</select></td>'
 +'<td><input type="text" maxlength="23" value="'+esc(r.label)+'" data-k="label" title="Name shown in the RX line, CSV and chart"></td>'
 +'<td><input type="text" maxlength="7" value="'+esc(r.unit)+'" data-k="unit" title="Engineering unit (C, rpm, kWh, pcs)"></td>'
 +'<td><input type="number" step="any" value="'+(r.scale==null?1:r.scale)+'" data-k="scale" title="Multiplier from the raw word to engineering units"></td>'
 +'<td><input type="checkbox"'+(r.log===false?'':' checked')+' data-k="log" title="Log this register to the day CSV and chart"></td>'
 +'<td><button class="btn" type="button" data-del="'+di+':'+ri+'" title="Remove register">&#10005;</button></td>'
+'</tr>';}
function plcCard(d,di){
 var regs=(d.regs||[]);
 return '<section class="plc" data-di="'+di+'"><header><h4>PLC '+(di+1)+'</h4>'
  +'<span class="badge '+(d.enabled?'on':'off')+'">'+(d.enabled?'enabled':'disabled')+'</span>'
  +'<label class="badge" style="display:flex;gap:6px;align-items:center;cursor:pointer"><input type="checkbox" data-k="enabled"'+(d.enabled?' checked':'')+' title="Poll this PLC over S7comm"> enable</label>'
  +'<button class="btn" type="button" data-delplc="'+di+'" title="Remove PLC">Remove</button></header>'
  +'<div class="grid">'
   +'<label class="f">Host<input type="text" maxlength="63" value="'+esc(d.tcpHost)+'" data-k="tcpHost" placeholder="192.168.1.10" inputmode="decimal" title="PLC IP on the machine network (Ethernet or WiFi)"></label>'
   +'<label class="f">Port<input type="number" min="1" max="65535" value="'+(d.tcpPort||102)+'" data-k="tcpPort" title="S7comm port (ISO-on-TCP, default 102)"></label>'
   +'<label class="f">Rack<input type="number" min="0" max="7" value="'+(d.s7Rack||0)+'" data-k="s7Rack" title="TSAP rack (S7-1200/1500: 0)"></label>'
   +'<label class="f">Slot<input type="number" min="0" max="31" value="'+(d.s7Slot==null?1:d.s7Slot)+'" data-k="s7Slot" title="TSAP slot (S7-1200/1500: 1, S7-300: 2, S7-400: 3)"></label>'
   +'<label class="f">DB<input type="number" min="1" max="65535" value="'+(d.s7Db||1)+'" data-k="s7Db" title="Data block with the registers (must be non-optimised)"></label>'
   +'<label class="f">Poll (min)<input type="number" min="1" max="120" step="1" value="'+Math.max(1,Math.round(Number(d.pollMs||60000)/60000))+'" data-k="pollMin" title="Poll interval in minutes (minimum 1)"></label>'
  +'</div>'
  +'<table><thead><tr><th title="DBW word index (byte = n*2)">Word</th><th title="Siemens Int = INT16, Real = FLOAT32 over two words">Type</th><th title="Name used in the RX line, CSV and chart">Label</th><th title="Engineering unit">Unit</th><th title="Raw to engineering multiplier">Scale</th><th title="Write to the day CSV and chart">Log</th><th></th></tr></thead><tbody>'
  +(regs.length?regs.map(function(r,ri){return regRow(di,ri,r);}).join(''):'<tr><td colspan="7" class="muted">No registers — add one below.</td></tr>')
  +'</tbody></table>'
  +'<div class="row" style="margin-top:8px"><button class="btn" type="button" data-addreg="'+di+'" title="Add one register to this PLC">+ Register</button>'
  +'<button class="btn" type="button" data-apply="'+di+'" title="Save only this PLC, leaving the others untouched">Save this PLC</button></div></section>';}
function render(){var l=s7list();el('plcs').innerHTML = l.length ? l.map(plcCard).join('') : '<p class="muted">No PLC yet — use “+ Add PLC”.</p>';}
function renderLive(){
 var l=s7list(); if(!LIVE){el('live').textContent='No live data.';return;}
 var html=l.map(function(d){
  var lv=(LIVE||[]).filter(function(x){return x.name===d.name;})[0];
  if(!lv) return '<p class="muted">'+esc(d.name)+': no data yet.</p>';
  return '<div style="margin:0 0 12px"><b>'+esc(d.name)+'</b> <span class="muted">polls '+lv.pollCount+' · errors '+lv.errorCount+'</span><table><tbody>'
   +(lv.regs||[]).map(function(r){return '<tr><td>'+esc(r.label)+'</td><td class="'+(r.ok?'ok':'err')+'">'+Number(r.val).toFixed(3)+'</td><td class="muted">'+esc(r.unit||'')+'</td></tr>';}).join('')
   +'</tbody></table></div>';}).join('');
 el('live').innerHTML = html || '<p class="muted">No S7 PLC configured.</p>';}
function applyEdits(){
 var l=s7list(); var out=[];
 l.forEach(function(d,di){
  var sec=document.querySelector('.plc[data-di="'+di+'"]'); if(!sec) return;
  var n={enabled:true,isTcp:true,protocol:1,slaveId:d.slaveId||(7+di),name:d.name||('S7 '+(di+1)),
         tcpHost:'',tcpPort:102,s7Rack:0,s7Slot:1,s7Db:1,pollMs:60000,retries:1,timeoutMs:3000,regs:[]};
  var chk=sec.querySelector('[data-k="enabled"]'); n.enabled=!!(chk&&chk.checked);
  ['tcpHost','tcpPort','s7Rack','s7Slot','s7Db'].forEach(function(k){var e=sec.querySelector('[data-k="'+k+'"]'); if(e)n[k]=(k==='tcpHost')?e.value.trim():Number(e.value);});
  var pm=sec.querySelector('[data-k="pollMin"]'); if(pm) n.pollMs=Math.max(1,Number(pm.value))*60000;
  var rows=sec.querySelectorAll('tbody tr');
  for(var i=0;i<rows.length;i++){var tr=rows[i]; if(!tr.querySelector('[data-k="addr"]')) continue;
   var g=function(k){return tr.querySelector('[data-k="'+k+'"]');};
   n.regs.push({addr:Number(g('addr').value)||0,fc:3,type:Number(g('type').value)||0,order:0,bit:0,
    label:(g('label').value||'').trim(),unit:(g('unit').value||'').trim(),
    scale:(g('scale').value==='')?1:Number(g('scale').value),offset:0,
    log:!!(g('log')&&g('log').checked),pretty:false});}
  out.push(n);});
 return out;}
function saveAll(){
 var cfg=JSON.parse(JSON.stringify(CFG)); var s7=applyEdits();
 cfg.devices=(cfg.devices||[]).filter(function(d){return Number(d.protocol||0)!==1;}).concat(s7);
 fetch('/api/modbus/config',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify(cfg)})
  .then(function(r){return r.json();}).then(function(d){
    el('s7msg').textContent=d.success?'Saved.':'Error: '+(d.message||d.msg||'save failed');
    el('s7msg').className=d.success?'ok':'err';
    return load(true);}).catch(function(e){el('s7msg').textContent='Error: '+e;el('s7msg').className='err';});
}
function load(keepMsg){return fetch('/api/modbus/config',{cache:'no-store'}).then(function(r){return r.json();}).then(function(d){CFG=d;render();if(!keepMsg)el('s7msg').textContent='';return d;});}
function poll(){fetch('/api/modbus/live',{cache:'no-store'}).then(function(r){return r.json();}).then(function(d){LIVE=d;renderLive();}).catch(function(){});}
document.addEventListener('click',function(ev){
 var t=ev.target; if(!t||!t.getAttribute) return;
 if(t.getAttribute('data-delplc')!=null){var dp=Number(t.getAttribute('data-delplc'));var l=s7list();l.splice(dp,1);
   CFG.devices=(CFG.devices||[]).filter(function(d){return Number(d.protocol||0)!==1;}).concat(l);saveAll();return;}
 if(t.getAttribute('data-addreg')!=null){var d=s7list()[Number(t.getAttribute('data-addreg'))];
   if(d){d.regs=d.regs||[];d.regs.push({addr:0,fc:3,type:0,label:'',unit:'',scale:1,offset:0,log:true});}render();return;}
 if(t.getAttribute('data-del')!=null){var p=t.getAttribute('data-del').split(':');var dd=s7list()[Number(p[0])];
   if(dd&&dd.regs)dd.regs.splice(Number(p[1]),1);render();return;}
 if(t.getAttribute('data-apply')!=null){saveAll();return;}
});
el('add').onclick=function(){var l=s7list();if(l.length>=4){el('s7msg').textContent='Maximum 4 PLCs.';el('s7msg').className='err';return;}
 l.push({slaveId:7+l.length,name:'S7 '+(l.length+1),enabled:true,isTcp:true,protocol:1,tcpHost:'',tcpPort:102,s7Rack:0,s7Slot:1,s7Db:1,pollMs:60000,retries:1,timeoutMs:3000,regs:[]});
 CFG.devices=(CFG.devices||[]).filter(function(d){return Number(d.protocol||0)!==1;}).concat(l);render();};
el('save').onclick=function(){saveAll();};
load();poll();setInterval(poll,2000);
</script>
</div></div>)S7HTML";
