// page_protocols_asset.h — /protocols page (Node32-TCP protocol modules).
// Exactly one of Modbus TCP / S7 / Omron / Network Sniffer is active at a
// time. An active sniffer stops PLC polling; an active PLC protocol stops the
// sniffer (freeing its PSRAM pools and worker stack).
#include "../../feature_flags.h"

static const char PAGE_PROTOCOLS_HTML[] PROGMEM = R"HTML(<main class='page protocols'><div class='wrap'>
<style>
.protocol-list{display:flex;flex-direction:column;gap:12px;margin-top:14px}
.protocol-row{display:flex;gap:12px;justify-content:space-between;align-items:center;flex-wrap:wrap;padding:12px 14px;background:rgba(30,102,199,.12);border:1px solid #1e66c7;border-radius:8px}
.protocol-row.active{border-color:#22c55e;box-shadow:0 0 0 1px rgba(34,197,94,.35) inset}
.protocol-row .p-main{min-width:0}
.protocol-row .p-name{font-weight:700;font-size:15px;color:#e0e7ff}
.protocol-row .p-desc{font-size:12px;color:#94a3b8;margin-top:3px}
.protocol-row .p-actions{display:flex;gap:10px;align-items:center;flex-wrap:wrap}
.protocol-row .p-on{color:#4ade80;font-weight:700;font-size:13px}
.protocol-row .p-off{color:#94a3b8;font-weight:700;font-size:13px}
.protocol-row .btn{margin:0!important;width:auto!important;min-width:110px;font-size:13px;padding:8px 14px!important;min-height:38px}
.protocol-note{font-size:12px;color:#94a3b8;margin-top:12px}
</style>
<div class='actions nav-inicio'><a href='/' class='btn' data-i18n='btnHome' title='Go to home page'>🏠 Home</a></div>
<h1 data-i18n='protocolsTitle'>🧩 Protocols</h1>
<div class='section-box'>
  <h2 class='section-title' data-i18n='protocolsHeading'>Available protocol modules</h2>
  <div class='desc' data-i18n='protocolsDesc'>Only one module is active at a time: Modbus TCP, S7, Omron FINS or the Ethernet Network Sniffer.</div>
  <div id='protocol-list' class='protocol-list'><div style='color:#94a3b8'>Loading...</div></div>
  <div id='protocol-msg' class='status-message' style='margin-top:10px'></div>
  <div class='protocol-note' data-i18n='protocolsNote'>Activating one module automatically deactivates the others. An active sniffer pauses PLC polling; an active PLC protocol stops the sniffer to free PSRAM/heap. Saved devices are kept.</div>
</div>
</div></main>
<script>
function ptxt(k,fb){try{if(typeof window._t==='function'){var v=window._t(k,fb);if(v!==undefined&&v!==null&&v!=='')return v;}var raw=localStorage.getItem('ui_lang_cache');if(raw){var p=JSON.parse(raw);if(p&&p[k]!==undefined)return p[k];}}catch(e){}return fb!==undefined?fb:k;}
function pe(s){return String(s||'').replace(/&/g,'&amp;').replace(/</g,'&lt;').replace(/>/g,'&gt;').replace(/"/g,'&quot;');}
function pload(){
  var box=document.getElementById('protocol-list');if(!box)return;
  box.innerHTML='<div style="color:#94a3b8">'+pe(ptxt('protocolsLoading','Loading...'))+'</div>';
  fetch('/api/tcp-modules',{cache:'no-store'}).then(function(r){return r.json();}).then(function(d){
    if(!d||!Array.isArray(d.modules))throw new Error('bad data');
    if(!d.modules.length){box.innerHTML='<div style="color:#94a3b8">'+pe(ptxt('protocolsNone','No protocol module compiled.'))+'</div>';return;}
    box.innerHTML='';
    d.modules.forEach(function(m){
      var row=document.createElement('div');row.className='protocol-row'+(m.active?' active':'');
      var act=m.active?'<span class="p-on">'+pe(ptxt('protocolsActive','● Active'))+'</span>':'<span class="p-off">'+pe(ptxt('protocolsInactive','○ Inactive'))+'</span>';
      var btn='';
      if(m.active)btn='<a class="btn" href="'+pe(m.page)+'" title="'+pe(ptxt('protocolsOpen','Open page'))+'">'+pe(ptxt('protocolsOpen','Open page'))+'</a>';
      else btn='<button type="button" class="btn" data-act="'+pe(m.id)+'" title="'+pe(ptxt('protocolsActivate','Activate')+' '+m.label)+'">'+pe(ptxt('protocolsActivate','Activate'))+'</button>';
      row.innerHTML='<div class="p-main"><div class="p-name">'+pe(m.label)+'</div><div class="p-desc">'+pe(m.profile)+' · '+pe(m.page)+'</div></div><div class="p-actions">'+act+btn+'</div>';
      box.appendChild(row);
    });
    var b=box.querySelectorAll('button[data-act]');
    for(var i=0;i<b.length;i++)b[i].addEventListener('click',function(){
      var id=this.getAttribute('data-act');
      var msg=document.getElementById('protocol-msg');if(msg)msg.textContent='';
      fetch('/api/tcp-modules',{method:'POST',headers:{'Content-Type':'application/x-www-form-urlencoded'},body:'action=activate&module='+encodeURIComponent(id)})
        .then(function(r){return r.json();}).then(function(d){
          if(d&&d.success){pload();} else if(msg){msg.textContent=(d&&d.message)||ptxt('protocolsLoadFail','Could not update protocol modules.');}
        }).catch(function(){if(msg)msg.textContent=ptxt('protocolsLoadFail','Could not update protocol modules.');});
    });
  }).catch(function(){box.innerHTML='<div style="color:#f59e0b">'+pe(ptxt('protocolsLoadFail','Could not load protocol modules.'))+'</div>';});
}
if(document.readyState==='complete')pload();else window.addEventListener('load',pload);
</script>
)HTML";
