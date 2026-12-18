// page_s7_asset.h — /s7 page, one fragment served inside buildPageFrame().
#pragma once

#include <Arduino.h>

static const char PAGE_S7_HTML[] PROGMEM = R"S7HTML(<div class='page s7'><div class='wrap'>
<style>
/* Same editor metrics as /modbus-tcp (`.mb-compact`, T48-14) and the same
   colours/radii for cards, fields, table rows and buttons. core.css forces
   36-40 px controls and 48 px full-width pills with !important. */
.s7 .s7-compact{width:auto!important;max-width:none!important;margin:0!important;padding:3px 10px!important;border-radius:4px!important;min-height:26px!important;height:auto!important;display:inline-block!important;line-height:1.2;font-size:12px!important}
.s7 .s7-compact.s7-x{padding:3px 8px!important;min-height:22px!important;font-size:11px!important;border-radius:3px!important}
/* core.css has no .section-box: draw the box the Modbus sections use. */
.s7 .section-box{border:2px solid #3b82f6;border-radius:8px;padding:20px;background:#0f172a;margin-top:16px}
.s7 h1{margin:0 0 12px 0!important}                       /* core.css: 22 px, centred */
.s7 h2.section-title{font-size:18px!important;margin:0 0 10px 0!important;color:#67e8f9!important}
.s7 .sub{text-align:center;color:#67e8f9;font-size:13px;margin:8px 0 16px;max-width:900px;margin-left:auto;margin-right:auto}
.s7 .links{display:flex;gap:8px;flex-wrap:wrap;justify-content:center;margin-bottom:4px}
.s7 .links a{font-size:13px;color:#60a5fa;text-decoration:none}
.s7 .links .sep{color:#475569}
/* Card = the Modbus device card. */
.s7 .plc{border:1px solid #0891b2;border-radius:6px;padding:14px;margin:0 0 12px;background:#1e293b}
.s7 .plc header{display:flex;align-items:center;justify-content:space-between;gap:10px;flex-wrap:wrap;margin:0 0 10px}
.s7 .plc h4{margin:0;font-size:14px;color:#dbeafe}
.s7 .grid{display:flex;gap:10px;flex-wrap:wrap;align-items:flex-end}
.s7 label.f{display:flex;flex-direction:column;gap:3px;font-size:11px;color:#94a3b8}
.s7 input,.s7 select{width:100%;min-height:28px!important;height:auto!important;padding:4px!important;background:#0f172a;color:#f1f5f9;border:1px solid #334155!important;border-radius:3px!important;font-size:12px!important}
.s7 label.f input,.s7 label.f select{padding:6px!important;border-radius:4px!important;font-size:13px!important}
.s7 input[type=checkbox]{width:14px;height:14px;min-height:0!important;accent-color:#0891b2}
/* Table = the Modbus register table. */
.s7 table{width:100%;border-collapse:collapse;font-size:12px;margin-top:10px}
.s7 th{font-size:11px!important;color:#60a5fa;padding:4px;text-align:left;font-weight:600;border:none}
.s7 td{padding:3px 4px;text-align:left;border:none}
.s7 td.w30{width:70px}.s7 td.w40{width:90px}.s7 td.w20{width:50px}.s7 td.w25{width:60px}
.s7 .badge{font-size:11px;padding:2px 8px;border-radius:999px;border:1px solid #334155;color:#94a3b8}
.s7 .badge.on{color:#86efac;border-color:#166534;background:#052e16}
.s7 .badge.off{color:#fca5a5;border-color:#7f1d1d;background:#2a0a0a}
.s7 .row{display:flex;gap:8px;flex-wrap:wrap;align-items:center}
.s7 .ok{color:#86efac}.s7 .err{color:#fca5a5}.s7 .muted{color:#94a3b8}
#s7msg{min-height:18px;font-size:13px}
</style>
<div class='actions nav-inicio'><a href='/' class='btn' data-i18n='btnHome' title='Go to home page'>&#127968; Home</a></div>
<div class='links'><a href='/sensor-charts' title='Open the charts page'>&#128200; Charts</a></div>
<h1>&#128268; S7 — Siemens PLCs</h1>
<p class='sub'>&#128225; Up to 4 PLCs over S7comm (ISO-on-TCP, port 102). Registers use the DBW word index; data stays in its own <code>_S7_</code> files.</p>

<div class='section-box'><h2 class='section-title'>&#128268; 1) PLCs</h2>
<div id='plcs'></div>
<div class='row' style='margin-top:6px'>
<button class='s7-compact' id='add' type='button' style='padding:7px 16px;background:#1d4ed8;color:white;border:none;cursor:pointer;font-size:13px' title="Add an S7 PLC (max 4 per board)">+ Add PLC</button>
<label style='display:flex;align-items:center;gap:8px;cursor:pointer;font-size:13px' title='Turn every S7 PLC on or off in one click'><input type='checkbox' id='s7All'><span data-i18n='s7AllActive'>S7 active (all PLCs)</span></label>
<button class='s7-compact' id='save' type='button' style='padding:10px 22px;background:#0e7490;color:white;border:none;cursor:pointer;font-size:14px;font-weight:bold' title="Save every PLC shown on this page">Save all</button>
<span id='s7msg' class='muted'></span>
</div>
</div>

<div class='section-box'><h2 class='section-title'>&#128202; 2) Live values</h2>
<div id='live' class='muted'>Loading…</div>
</div><details style='border:1px solid #0e7490;border-radius:8px;background:#0c1e35;margin-top:16px;padding:0'>
 <summary style='cursor:pointer;padding:12px 18px;color:#67e8f9;font-size:13px;font-weight:bold;list-style:none;display:flex;align-items:center;gap:8px'>&#9432; If it won&#39;t connect <span style='color:#94a3b8;font-weight:normal;font-size:12px'>(click to expand)</span></summary>
 <div style='padding:0 18px 4px 18px'>
  <ul class='helplist' style='margin:0;padding-left:20px;font-size:13px;line-height:1.7;color:#cbd5e1'>
  <li><b>PLC → Properties → Protection:</b> allow <b>PUT/GET communication</b> (mandatory on S7-1200/1500; when off, the connection is refused).</li>
  <li><b>Data block:</b> the DB must be <b>non-optimised</b> ("Optimized block access" off). An optimised DB answers error <code>0x0A</code> on every read.</li>
  <li><b>Rack / Slot:</b> S7-1200/1500 = <b>0 / 1</b>, S7-300 and LOGO! = <b>0 / 2</b>, S7-400 = <b>0 / 3</b>. The "Family" selector fills this.</li>
  <li><b>Address:</b> the <i>Word</i> field is the word index; the byte offset in the PLC is <b>n×2</b>.</li>
  <li><b>Area:</b> <b>DB</b> = data block (uses the DB field); <b>M</b> = flags, <b>I</b> = inputs, <b>Q</b> = outputs — the DB field is ignored for those three.</li>
  <li><b>Área:</b> <b>DB</b> = bloco de dados (usa o campo DB); <b>M</b> = flags, <b>I</b> = entradas, <b>Q</b> = saídas (o DB é ignorado nestas três).</li>
  <li><b>Network:</b> the PLC must be reachable on this P4's Ethernet (port 102 open); this module speaks plain-text S7comm — use a VLAN/VPN.</li>
  <li><b>Types:</b> WORD (16 bits), INT (signed), DWORD/DINT (32 bits, 2 words), REAL (floating point, 2 words).</li>
 </ul>
 </div>
</details>

<script>
var CFG=null, LIVE=null, TYPES=['WORD','INT','DWORD','DINT','REAL'];   // = UINT16/INT16/UINT32/INT32/FLOAT32
function el(id){return document.getElementById(id);}
function esc(s){return String(s==null?'':s).replace(/[&<>"']/g,function(c){return {'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;',"'":'&#39;'}[c];});}
function s7SyncToggle(){var b=el('s7All');if(!b)return;var l=s7list();b.checked=l.length>0&&l.some(function(d){return d.enabled;});}
function s7list(){return (CFG&&CFG.devices?CFG.devices.filter(function(d){return Number(d.protocol||0)===1;}):[]);}
function regRow(di,ri,r){return '<tr>'
 +'<td><input type="number" min="0" max="65535" value="'+(r.addr||0)+'" style="width:70px" data-k="addr" title="Word index in the DB (DBW n); byte offset = n*2"></td>'
 +'<td><select style="width:110px" data-k="type" title="Register type (Siemens Int = INT16, Real = FLOAT32 over two words)">'+TYPES.map(function(t,i){return '<option value="'+i+'"'+(Number(r.type||0)===i?' selected':'')+'>'+t+'</option>';}).join('')+'</select></td>'
 +'<td><input type="text" maxlength="23" value="'+esc(r.label)+'" style="width:110px" data-k="label" title="Name shown in the RX line, CSV and chart"></td>'
 +'<td><input type="text" maxlength="7" value="'+esc(r.unit)+'" style="width:60px" data-k="unit" title="Engineering unit (C, rpm, kWh, pcs)"></td>'
 +'<td><input type="number" step="any" value="'+(r.scale==null?1:r.scale)+'" style="width:70px" data-k="scale" title="Multiplier from the raw word to engineering units"></td>'
 +'<td><input type="checkbox"'+(r.log===false?'':' checked')+' data-k="log" title="Log this register to the day CSV and chart"></td>'
 +'<td style="width:34px"><button class="s7-compact s7-x" type="button" data-del="'+di+':'+ri+'" style="background:#7f1d1d;color:white;border:none;cursor:pointer" title="Remove register">&#10005;</button></td>'
+'</tr>';}
function plcCard(d,di){
 var regs=(d.regs||[]);
 return '<section class="plc" data-di="'+di+'"><header><h4>PLC '+(di+1)+'</h4>'
  +'<span class="badge '+(d.enabled?'on':'off')+'">'+(d.enabled?'enabled':'disabled')+'</span>'
  +'<label class="badge" style="display:flex;gap:6px;align-items:center;cursor:pointer"><input type="checkbox" data-k="enabled"'+(d.enabled?' checked':'')+' title="Poll this PLC over S7comm"> enable</label>'
  +'<button class="s7-compact" type="button" data-test="'+di+'" style="background:#0e7490;color:white;border:none;cursor:pointer" title="Test connection with the values above (S7 connect + PDU)">'+(typeof _t==='function'?_t('plcTest','Test'):'Test')+'</button>'
  +'<span id="s7t_'+di+'" class="muted" style="font-size:12px"></span>'
  +'<button class="s7-compact" type="button" data-delplc="'+di+'" style="background:#7f1d1d;color:white;border:none;cursor:pointer" title="Remove PLC">Remove</button></header>'
  +'<div class="grid">'
   +'<label class="f">Host<input type="text" maxlength="63" value="'+esc(d.tcpHost)+'" data-k="tcpHost" placeholder="192.168.1.10" inputmode="decimal" title="PLC IP on the machine network (Ethernet or WiFi)"></label>'
   +'<label class="f">Port<input type="number" min="1" max="65535" value="'+(d.tcpPort||102)+'" data-k="tcpPort" title="S7comm port (ISO-on-TCP, default 102)"></label>'
   +'<label class="f">Família<select onchange="s7Preset(this,'+di+')" title="Perfil do CPU: ajusta Rack/Slot"><option value="">--</option><option value="0,1"'+(Number(d.s7Rack||0)===0&&Number(d.s7Slot==null?1:d.s7Slot)===1?' selected':'')+'>S7-1200 / 1500</option><option value="0,2"'+(Number(d.s7Rack||0)===0&&Number(d.s7Slot==null?1:d.s7Slot)===2?' selected':'')+'>S7-300 / LOGO!</option><option value="0,3"'+(Number(d.s7Rack||0)===0&&Number(d.s7Slot==null?1:d.s7Slot)===3?' selected':'')+'>S7-400</option></select></label>'
   +'<label class="f">Rack<input type="number" min="0" max="7" value="'+(d.s7Rack||0)+'" data-k="s7Rack" title="TSAP rack (S7-1200/1500: 0)"></label>'
   +'<label class="f">Slot<input type="number" min="0" max="31" value="'+(d.s7Slot==null?1:d.s7Slot)+'" data-k="s7Slot" title="TSAP slot (S7-1200/1500: 1, S7-300: 2, S7-400: 3)"></label>'
   +'<label class="f">DB<input type="number" min="1" max="65535" value="'+(d.s7Db||1)+'" data-k="s7Db" title="Data block with the registers (must be non-optimised)"></label>'
   +'<label class="f">Área<select data-k="s7Area" style="width:90px" title="Memória lida: DB (data block), M (flags), I (entradas), Q (saídas)">'
   +'<option value="132"'+((d.s7Area==null||d.s7Area===132)?' selected':'')+'>DB</option>'
   +'<option value="129"'+(d.s7Area===129?' selected':'')+'>M</option>'
   +'<option value="130"'+(d.s7Area===130?' selected':'')+'>I</option>'
   +'<option value="131"'+(d.s7Area===131?' selected':'')+'>Q</option></select></label>'
   +'<label class="f">Poll (min)<input type="number" min="1" max="120" step="1" value="'+Math.max(1,Math.round(Number(d.pollMs||60000)/60000))+'" data-k="pollMin" title="Poll interval in minutes (minimum 1)"></label>'
  +'</div>'
  +'<table><thead><tr><th title="DBW word index (byte = n*2)">Word</th><th title="Siemens Int = INT16, Real = FLOAT32 over two words">Type</th><th title="Name used in the RX line, CSV and chart">Label</th><th title="Engineering unit">Unit</th><th title="Raw to engineering multiplier">Scale</th><th title="Write to the day CSV and chart">Log</th><th></th></tr></thead><tbody>'
  +(regs.length?regs.map(function(r,ri){return regRow(di,ri,r);}).join(''):'<tr><td colspan="7" class="muted">No registers — add one below.</td></tr>')
  +'</tbody></table>'
  +'<div class="row" style="margin-top:8px"><button class="s7-compact" type="button" data-addreg="'+di+'" style="background:#065f46;color:white;border:none;cursor:pointer" title="Add one register to this PLC">+ Register</button>'
  +'<button class="s7-compact" type="button" data-apply="'+di+'" style="background:#0e7490;color:white;border:none;cursor:pointer" title="Save only this PLC, leaving the others untouched">Save this PLC</button></div></section>';}
function s7Preset(sel,di){
  var v=sel.value; if(!v) return;
  var p=v.split(','), card=document.querySelector('.plc[data-di="'+di+'"]');
  if(!card) return;
  var rack=card.querySelector('[data-k="s7Rack"]'), slot=card.querySelector('[data-k="s7Slot"]');
  if(rack) rack.value=p[0]; if(slot) slot.value=p[1];
}
function render(){var l=s7list();el('plcs').innerHTML = l.length ? l.map(plcCard).join('') : '<p class="muted">No PLC yet — use “+ Add PLC”.</p>';s7SyncToggle();el('plcs').querySelectorAll('.plc [data-k="enabled"]').forEach(function(cb){cb.onchange=function(){saveAll();};});}
function s7Write(di){
  var w=el('wr_w_'+di), v=el('wr_v_'+di), st=el('wr_s_'+di);
  if(!w||!v) return;
  var word=Number(w.value), val=Number(v.value);
  if(!isFinite(word)||!isFinite(val)) { if(st)st.textContent='word/valor inválidos'; return; }
  fetch('/api/s7/write?dev='+di+'&word='+word+'&value='+val,{method:'POST'})
   .then(function(r){return r.json();})
   .then(function(d){
     if(st) st.textContent = d.success ? 'OK' : ('falhou (0x'+((d.code|0)<16?'0':'')+((d.code|0).toString(16).toUpperCase())+')');
     if(d.success) poll();
   })
   .catch(function(e){ if(st) st.textContent='erro: '+e; });
}
function s7Why(lv){
  var e=lv.s7Err|0, c=lv.s7Code|0;
  if(!e) return '';
  var t;
  if(e===1) t='sem ligação — IP/porta 102, PUT/GET ligado?, PLC na mesma rede';
  else if(e===2) t='resposta inválida — verifica rack/slot e o DB';
  else if(c===0x0A) t='DB optimizado — desliga "Optimized block access" nesse bloco';
  else if(c===0x05) t='endereço inválido para o tamanho do DB';
  else t='erro do PLC 0x'+(c<16?'0':'')+c.toString(16).toUpperCase();
  return ' <span class="err" style="font-size:12px">&#9888; '+t+'</span>';
}
function renderLive(){
 var l=s7list(); if(!LIVE){el('live').textContent='No live data.';return;}
 var html=l.map(function(d,di){
  var lv=(LIVE||[]).filter(function(x){return x.name===d.name;})[0];
  if(!lv) return '<p class="muted">'+esc(d.name)+': no data yet.</p>';
  return '<div style="margin:0 0 12px"><b>'+esc(d.name)+'</b> <span class="muted">polls '+lv.pollCount+' · errors '+lv.errorCount+'</span>'+s7Why(lv)
   +'<div class="row" style="margin:6px 0 8px"><span class="muted" style="font-size:12px">Write</span>'
   +'<input type="number" min="0" max="65535" placeholder="word" id="wr_w_'+di+'" style="width:80px" title="Palavra (índice DBW) a escrever">'
   +'<input type="number" min="0" max="65535" placeholder="value" id="wr_v_'+di+'" style="width:90px" title="Valor 16-bit a escrever">'
   +'<button class="s7-compact" type="button" onclick="s7Write('+di+')" style="background:#0e7490;color:white;border:none;cursor:pointer" title="Escreve a palavra no PLC (Write Var)">Escrever</button>'
   +'<span id="wr_s_'+di+'" class="muted" style="font-size:12px"></span></div>'
   +'<table><tbody>'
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
 if(t.getAttribute('data-test')!=null){var ti=Number(t.getAttribute('data-test'));var c=document.querySelector('.plc[data-di="'+ti+'"]');var st=el('s7t_'+ti);if(!c)return;
  var gv=function(k){var f=c.querySelector('[data-k="'+k+'"]');return f?f.value:'';};
  if(st)st.textContent='...';
  fetch('/api/s7/test?host='+encodeURIComponent(gv('tcpHost'))+'&port='+encodeURIComponent(gv('tcpPort'))+'&rack='+encodeURIComponent(gv('s7Rack'))+'&slot='+encodeURIComponent(gv('s7Slot')),{method:'POST'})
   .then(function(r){return r.json();}).then(function(d){if(st)st.textContent=d.success?('OK PDU '+(d.pdu||'?')):('\u2717 '+(d.error||'fail'));})
   .catch(function(e){if(st)st.textContent='\u2717 '+e;});return;}
});
el('s7All').onchange=function(){var l=s7list();var on=this.checked;l.forEach(function(d){d.enabled=on;});document.querySelectorAll('.plc [data-k="enabled"]').forEach(function(cb){cb.checked=on;});saveAll();};
el('add').onclick=function(){var l=s7list();if(l.length>=4){el('s7msg').textContent='Maximum 4 PLCs.';el('s7msg').className='err';return;}
 l.push({slaveId:7+l.length,name:'S7 '+(l.length+1),enabled:true,isTcp:true,protocol:1,tcpHost:'',tcpPort:102,s7Rack:0,s7Slot:1,s7Db:1,pollMs:60000,retries:1,timeoutMs:3000,regs:[]});
 CFG.devices=(CFG.devices||[]).filter(function(d){return Number(d.protocol||0)!==1;}).concat(l);render();};
el('save').onclick=function(){saveAll();};
load();poll();setInterval(poll,2000);
</script>
</div></div>)S7HTML";
