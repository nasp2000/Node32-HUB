// page_s7_asset.h — /s7 page (S7comm / Siemens PLCs, up to 4 per board).
//
// Self-contained asset: the page edits the S7 devices of the shared Modbus
// config (protocol=1) through the existing /api/modbus/config endpoint — it
// fetches the whole config, replaces only the S7 entries and posts it back, so
// the Modbus side is never touched. Live values come from /api/modbus/live.
#pragma once

#include <Arduino.h>

static const char PAGE_S7_HTML[] PROGMEM = R"S7HTML(<!DOCTYPE html>
<html lang="en"><head><meta charset="UTF-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>S7 — Siemens PLCs</title>
<style>
:root{color-scheme:dark}
body{margin:0;background:#0b1220;color:#e2e8f0;font:13px/1.45 system-ui,-apple-system,"Segoe UI",Roboto,sans-serif}
.page{max-width:1100px;margin:0 auto;padding:18px}
.wrap{display:flex;flex-direction:column;gap:14px}
h1{font-size:19px;margin:0 0 2px;color:#eaf2ff}
.sub{color:#94a3b8;font-size:12px;margin:0 0 4px}
.nav-inicio{margin:0 0 6px}
.btn{display:inline-block;padding:7px 14px;border-radius:8px;border:1px solid #2563eb;background:#1d4ed8;color:#fff;text-decoration:none;font-size:13px;cursor:pointer}
.btn:hover{background:#2563eb}
.btn.ghost{background:#111c33;border-color:#334155;color:#cbd5e1}
.btn.danger{background:#7f1d1d;border-color:#991b1b}
.card{background:#101a2e;border:1px solid #1e3a5f;border-radius:12px;padding:14px}
.card h2{font-size:14px;margin:0 0 10px;color:#93c5fd;letter-spacing:.3px}
.plc{border:1px solid #1e3a5f;border-radius:10px;padding:12px;margin:0 0 12px;background:#0d1730}
.plc header{display:flex;align-items:center;gap:10px;margin:0 0 10px;flex-wrap:wrap}
.plc h3{margin:0;font-size:13px;color:#dbeafe}
.grid{display:grid;grid-template-columns:repeat(auto-fit,minmax(150px,1fr));gap:10px}
label.f{display:flex;flex-direction:column;gap:4px;font-size:12px;color:#94a3b8}
input,select{background:#0f172a;color:#f1f5f9;border:1px solid #334155;border-radius:7px;padding:7px 8px;font-size:13px}
input:focus,select:focus{outline:2px solid #38bdf8;outline-offset:1px}
table{width:100%;border-collapse:collapse;font-size:12.5px}
th,td{padding:6px 6px;text-align:left;border-bottom:1px solid #1e293b}
th{color:#94a3b8;font-weight:600;font-size:12px}
td input{width:100%;padding:5px 6px;font-size:12.5px}
.row{display:flex;gap:8px;flex-wrap:wrap;align-items:center}
.badge{font-size:12px;padding:2px 8px;border-radius:999px;border:1px solid #334155;color:#94a3b8}
.badge.on{color:#86efac;border-color:#166534;background:#052e16}
.badge.off{color:#fca5a5;border-color:#7f1d1d;background:#2a0a0a}
.ok{color:#86efac}.err{color:#fca5a5}.muted{color:#94a3b8}
#msg{min-height:18px;font-size:12.5px}
</style></head><body>
<div class="page"><div class="wrap">
<div class="actions nav-inicio"><a href="/" class="btn ghost">&#8962; Home</a></div>
<h1>&#128268; S7 — Siemens PLCs</h1>
<p class="sub">Up to 4 PLCs over S7comm (ISO-on-TCP, port 102). Registers keep the same model as Modbus: address is the <b>word index</b> in the DB (DBW n), type/scale/offset as configured. Data goes to its own files (<code>_S7_</code>), never into the Modbus ones.</p>

<div class="card"><h2>PLCs</h2>
<div id="plcs"></div>
<div class="row" style="margin-top:6px">
<button class="btn" id="add" type="button">+ Add PLC</button>
<button class="btn" id="save" type="button">Save all</button>
<span id="msg" class="muted"></span>
</div>
</div>

<div class="card"><h2>Live values</h2>
<div id="live" class="muted">Loading…</div>
</div>
</div></div>
<script>
var CFG=null, LIVE=null, TYPES=['UINT16','INT16','UINT32','INT32','FLOAT32'];
function el(id){return document.getElementById(id);}
function esc(s){return String(s==null?'':s).replace(/[&<>"']/g,function(c){return {'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;',"'":'&#39;'}[c];});}
function s7list(){return (CFG&&CFG.devices?CFG.devices.filter(function(d){return Number(d.protocol||0)===1;}):[]);}
function regRow(di,ri,r){return '<tr>'
 +'<td><input type="number" min="0" max="65535" value="'+(r.addr||0)+'" data-k="addr"></td>'
 +'<td><select data-k="type">'+TYPES.map(function(t,i){return '<option value="'+i+'"'+(Number(r.type||0)===i?' selected':'')+'>'+t+'</option>';}).join('')+'</select></td>'
 +'<td><input type="text" maxlength="23" value="'+esc(r.label)+'" data-k="label"></td>'
 +'<td><input type="text" maxlength="7" value="'+esc(r.unit)+'" data-k="unit"></td>'
 +'<td><input type="number" step="any" value="'+(r.scale==null?1:r.scale)+'" data-k="scale"></td>'
 +'<td><input type="checkbox"'+(r.log===false?'':' checked')+' data-k="log"></td>'
 +'<td><button class="btn ghost" type="button" data-del="'+di+':'+ri+'">&#10005;</button></td>'
+'</tr>';}
function plcCard(d,di){
 var regs=(d.regs||[]);
 return '<section class="plc" data-di="'+di+'"><header><h3>PLC '+(di+1)+'</h3>'
  +'<span class="badge '+(d.enabled?'on':'off')+'">'+(d.enabled?'enabled':'disabled')+'</span>'
  +'<label class="badge" style="display:flex;gap:6px;align-items:center;cursor:pointer"><input type="checkbox" data-k="enabled"'+(d.enabled?' checked':'')+'> enable</label>'
  +'<button class="btn danger" type="button" data-delplc="'+di+'">Remove</button></header>'
  +'<div class="grid">'
   +'<label class="f">Host<input type="text" maxlength="63" value="'+esc(d.tcpHost)+'" data-k="tcpHost" placeholder="192.168.1.10" inputmode="decimal"></label>'
   +'<label class="f">Port<input type="number" min="1" max="65535" value="'+(d.tcpPort||102)+'" data-k="tcpPort"></label>'
   +'<label class="f">Rack<input type="number" min="0" max="7" value="'+(d.s7Rack||0)+'" data-k="s7Rack"></label>'
   +'<label class="f">Slot<input type="number" min="0" max="31" value="'+(d.s7Slot==null?1:d.s7Slot)+'" data-k="s7Slot"></label>'
   +'<label class="f">DB<input type="number" min="1" max="65535" value="'+(d.s7Db||1)+'" data-k="s7Db"></label>'
   +'<label class="f">Poll (min)<input type="number" min="1" max="120" step="1" value="'+Math.max(1,Math.round(Number(d.pollMs||60000)/60000))+'" data-k="pollMin"></label>'
  +'</div>'
  +'<table style="margin-top:10px"><thead><tr><th>Word</th><th>Type</th><th>Label</th><th>Unit</th><th>Scale</th><th>Log</th><th></th></tr></thead><tbody>'
  +(regs.length?regs.map(function(r,ri){return regRow(di,ri,r);}).join(''):'<tr><td colspan="7" class="muted">No registers — add one below.</td></tr>')
  +'</tbody></table>'
  +'<div class="row" style="margin-top:8px"><button class="btn ghost" type="button" data-addreg="'+di+'">+ Register</button>'
  +'<button class="btn ghost" type="button" data-apply="'+di+'">Save this PLC</button></div></section>';}
function render(){var l=s7list();el('plcs').innerHTML = l.length ? l.map(plcCard).join('') : '<p class="muted">No PLC yet — use “+ Add PLC”.</p>';}
function renderLive(){
 var l=s7list(); if(!LIVE){el('live').textContent='No live data.';return;}
 var html=l.map(function(d){
  var id=String(d.slaveId); var lv=(LIVE||[]).filter(function(x){return x.name===d.name;})[0];
  if(!lv) return '<p class="muted">'+esc(d.name)+': no data yet.</p>';
  return '<div style="margin:0 0 10px"><b>'+esc(d.name)+'</b> <span class="muted">polls '+lv.pollCount+' · errors '+lv.errorCount+'</span><table><tbody>'
   +(lv.regs||[]).map(function(r){return '<tr><td>'+esc(r.label)+'</td><td class="'+(r.ok?'ok':'err')+'">'+Number(r.val).toFixed(3)+'</td><td class="muted">'+esc(r.unit||'')+'</td></tr>';}).join('')
   +'</tbody></table></div>';}).join('');
 el('live').innerHTML = html || '<p class="muted">No S7 PLC configured.</p>';}
function clip(){return function(v){return v;};}
function applyEdits(){
 var l=s7list(); var out=[];
 l.forEach(function(d,di){
  var sec=document.querySelector('.plc[data-di="'+di+'"]'); if(!sec) return;
  var n={enabled:true,isTcp:true,protocol:1,slaveId:d.slaveId||(7+di),name:d.name||('S7 '+(di+1)),
         tcpHost:'',tcpPort:102,s7Rack:0,s7Slot:1,s7Db:1,pollMs:60000,retries:1,timeoutMs:3000,regs:[]};
  var chk=sec.querySelector('[data-k="enabled"]'); n.enabled=!!(chk&&chk.checked);
  ['tcpHost','tcpPort','s7Rack','s7Slot','s7Db'].forEach(function(k){var e=sec.querySelector('[data-k="'+k+'"]'); if(e)n[k]= (k==='tcpHost')?e.value.trim():Number(e.value);});
  var pm=sec.querySelector('[data-k="pollMin"]'); if(pm) n.pollMs=Math.max(1,Number(pm.value))*60000;
  var rows=sec.querySelectorAll('tbody tr');
  for(var i=0;i<rows.length;i++){var tr=rows[i]; if(!tr.querySelector('[data-k="addr"]')) continue;
   var g=function(k){var e=tr.querySelector('[data-k="'+k+'"]');return e?e:null;};
   var a=g('addr'),t=g('type'),lb=g('label'),un=g('unit'),sc=g('scale'),lg=g('log');
   n.regs.push({addr:Number(a.value)||0,fc:3,type:Number(t.value)||0,order:0,bit:0,
    label:(lb.value||'').trim(),unit:(un.value||'').trim(),
    scale:(sc.value==='')?1:Number(sc.value),offset:0,log:!!(lg&&lg.checked),pretty:false});}
  out.push(n);});
 return out;}
function saveAll(then){
 var cfg=JSON.parse(JSON.stringify(CFG)); var s7=applyEdits();
 cfg.devices = (cfg.devices||[]).filter(function(d){return Number(d.protocol||0)!==1;}).concat(s7);
 fetch('/api/modbus/config',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify(cfg)})
  .then(function(r){return r.json();}).then(function(d){
    el('msg').textContent = d.success?'Saved.':'Error: '+(d.message||d.msg||'save failed');
    el('msg').className = d.success?'ok':'err';
    return load(true);}).catch(function(e){el('msg').textContent='Error: '+e;el('msg').className='err';});
}
function load(keepMsg){
 return fetch('/api/modbus/config',{cache:'no-store'}).then(function(r){return r.json();}).then(function(d){CFG=d;render();if(!keepMsg){el('msg').textContent='';}return d;});
}
function poll(){fetch('/api/modbus/live',{cache:'no-store'}).then(function(r){return r.json();}).then(function(d){LIVE=d;renderLive();}).catch(function(){});}
document.addEventListener('click',function(ev){
 var t=ev.target; if(!t||!t.getAttribute) return;
 var delplc=t.getAttribute('data-delplc'); if(delplc!=null){saveAll();return;}
 var addreg=t.getAttribute('data-addreg'); if(addreg!=null){var d=s7list()[Number(addreg)]; if(d){d.regs=d.regs||[];d.regs.push({addr:0,fc:3,type:0,label:'',unit:'',scale:1,offset:0,log:true});}render();return;}
 var del=t.getAttribute('data-del'); if(del!=null){var p=del.split(':');var dd=s7list()[Number(p[0])];if(dd&&dd.regs)dd.regs.splice(Number(p[1]),1);render();return;}
 var apply=t.getAttribute('data-apply'); if(apply!=null){saveAll();return;}
});
el('add').onclick=function(){var l=s7list();if(l.length>=4){el('msg').textContent='Maximum 4 PLCs.';el('msg').className='err';return;}
 l.push({slaveId:7+l.length,name:'S7 '+(l.length+1),enabled:true,isTcp:true,protocol:1,tcpHost:'',tcpPort:102,s7Rack:0,s7Slot:1,s7Db:1,pollMs:60000,retries:1,timeoutMs:3000,regs:[]});
 CFG.devices=(CFG.devices||[]).filter(function(d){return Number(d.protocol||0)!==1;}).concat(l);render();};
el('save').onclick=function(){saveAll();};
load();poll();setInterval(poll,2000);
</script></body></html>)S7HTML";
