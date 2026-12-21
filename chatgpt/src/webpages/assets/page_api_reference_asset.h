#pragma once

#include <Arduino.h>

// Page body fragment served at /api-reference.
// Data (_AR) is injected by the renderer (pack-filtered, compile-time).
static const char API_REFERENCE_PAGE[] PROGMEM = R"rawliteral(
<style>
.api-tabs{display:flex;flex-wrap:wrap;gap:6px;margin:10px 0 14px}
/* TDK-style compact tab buttons (not pill): override core.css !important button rules */
.api-reference .api-tab{flex:1 1 0;min-width:0;width:auto;max-width:none;margin:0;border:2px solid #1e40af;border-radius:8px!important;background:#0f172a;color:#93c5fd;padding:6px 10px!important;min-height:30px!important;font-size:13px!important;line-height:1.2;cursor:pointer;transition:all .2s ease;text-align:center;white-space:nowrap;display:inline-block}
.api-reference .api-tab.on{background:#1d4ed8;color:#fff;border-color:#3b82f6;box-shadow:0 0 0 1px rgba(96,165,250,.35) inset}
.api-panel{display:none}
.api-panel.on{display:block}
.api-list{list-style:none;margin:0;padding:0}
.api-row{display:flex;align-items:center;gap:10px;padding:9px 6px;border-bottom:1px solid #1e293b}
.api-row:last-child{border-bottom:none}
.api-name{color:#e2e8f0;font-size:14px;flex:1;min-width:0}
.api-route{font-family:ui-monospace,Consolas,monospace;font-size:12px;color:#67e8f9;text-decoration:none;border-bottom:1px dashed #67e8f9;white-space:nowrap}
.api-route:hover{color:#a5f3fc;border-bottom-color:#a5f3fc}
.m{display:inline-block;padding:2px 7px;border-radius:4px;font-size:10px;font-weight:700;min-width:42px;text-align:center;flex-shrink:0}
.g{background:#166534;color:#bbf7d0}.p{background:#1e3a8a;color:#bfdbfe}.d{background:#7f1d1d;color:#fecaca}
.cnt{color:#94a3b8;font-size:12px;margin:6px 0 10px}
.api-empty{color:#94a3b8;padding:16px 0}
.api-pre{background:#020617;color:#67e8f9;font-size:11px;white-space:pre;overflow-x:auto;margin:6px 0 0;padding:10px 12px;border-radius:6px;border:1px solid #1e293b;max-height:320px;overflow-y:auto;text-align:left;width:100%;line-height:1.45}
.api-row-wrap{border-bottom:1px solid #1e293b}.api-row-wrap:last-child{border-bottom:none}.api-row-wrap .api-row{border-bottom:none}
@media(max-width:480px){.api-reference .api-tab{min-width:72px;padding:5px 6px!important;font-size:12px!important;min-height:28px!important}}
</style>
<div class='page api-reference'><div class='wrap'>
<div class='actions nav-inicio'><a href='/' class='btn' data-i18n='btnHome'>&#127968; Home</a></div>
<h1 data-i18n='apiRefTitle'>&#128268; API Reference</h1>
<p class='cnt' id='apiCount'></p>
<div id='apiTabs' class='api-tabs'></div>
<div id='apiBody'></div>
<script>
(function(){
  var S=window._AR||[];
  var total=0; for(var i=0;i<S.length;i++) total+=S[i].rows.length;
  var c=document.getElementById('apiCount');
  if(c){ c.textContent=''; c.setAttribute('data-i18n','apiRefCount'); c.setAttribute('data-n', String(total)); }
  var tabs=document.getElementById('apiTabs');
  var body=document.getElementById('apiBody');
  if(!S.length){body.innerHTML='<div class="api-empty">—</div>';return;}
  var useTabs=total>12;
  function prettyTxt(t){
    try{ return JSON.stringify(JSON.parse(t),null,2); }catch(ex){ return t; }
  }
  function mkRow(r){
    var w=document.createElement('div'); w.className='api-row-wrap';
    var row=document.createElement('div'); row.className='api-row';
    var m=document.createElement('span'); m.className='m '+(r.m==='G'?'g':r.m==='D'?'d':'p'); m.textContent=r.m==='D'?'DEL':(r.m==='G'?'GET':'POST');
    var name=document.createElement('span'); name.className='api-name'; name.textContent=r.n; name.setAttribute('data-i18n', r.k);
    row.appendChild(m); row.appendChild(name);
    var a=document.createElement('a'); a.className='api-route'; a.textContent=r.p; a.href=r.p; a.target='_blank'; a.rel='noopener';
    a.addEventListener('click',function(e){
      e.preventDefault();
      var pre=w.querySelector('pre');
      if(pre){pre.parentNode.style.display=pre.parentNode.style.display==='none'?'':'none';return;}
      if(r.m!=='G'){
        var boxm=document.createElement('div'); boxm.style.padding='0 6px 10px';
        var prm=document.createElement('pre'); prm.className='api-pre';
        prm.textContent=prettyTxt(JSON.stringify({method:(r.m==='D'?'DELETE':'POST'), url:r.p, note:'Open this endpoint with the matching HTTP method.'}));
        boxm.appendChild(prm); w.appendChild(boxm); return;
      }
      fetch(r.p,{cache:'no-store'}).then(function(x){return x.text();}).then(function(t){
        var box=document.createElement('div'); box.style.padding='0 6px 10px';
        var pr=document.createElement('pre'); pr.className='api-pre'; pr.textContent=prettyTxt(t); box.appendChild(pr); w.appendChild(box);
      }).catch(function(){window.open(r.p,'_blank','noopener');});
    });
    row.appendChild(a); w.appendChild(row); return w;
  }
  function show(i){
    var ps=body.querySelectorAll('.api-panel');
    for(var k=0;k<ps.length;k++) ps[k].className='api-panel'+(k===i?' on':'');
    var bs=tabs.querySelectorAll('.api-tab');
    for(var k=0;k<bs.length;k++) bs[k].className='api-tab'+(k===i?' on':'');
  }
  var groups=[];
  for(var i=0;i<S.length;i++){
    if(useTabs && S[i].rows.length>12){
      for(var off=0; off<S[i].rows.length; off+=12){
        var chunk=S[i].rows.slice(off, off+12);
        var n=Math.floor(off/12)+1;
        groups.push({k:S[i].k, t:(S[i].t||S[i].k)+' ('+n+')', rows:chunk, chunked:true, chunk:n});
      }
    } else {
      groups.push(S[i]);
    }
  }
  if(!useTabs) groups=S.slice();
  function secLabel(sec){
    var base=(sec.t||sec.k||'');
    var L=window._lang||window.__lang; if(sec.k && L && L[sec.k]) base=L[sec.k];
    if(sec.chunked) base=base+' ('+sec.chunk+')';
    return base+' ('+sec.rows.length+')';
  }
  function refreshLabels(){
    if(c){ var L=window._lang||window.__lang; var tpl=(L&&L.apiRefCount)||('{n} APIs'); c.textContent=tpl.replace('{n}', String(total)); }
    var bs=tabs.querySelectorAll('.api-tab');
    for(var k=0;k<bs.length;k++){ var gi=parseInt(bs[k].getAttribute('data-gi')||'-1',10); if(gi>=0 && groups[gi]) bs[k].textContent=secLabel(groups[gi]); }
    var hs=body.querySelectorAll('.api-sec-h');
    for(var k=0;k<hs.length;k++){ var gi2=parseInt(hs[k].getAttribute('data-gi')||'-1',10); if(gi2>=0 && groups[gi2]) hs[k].textContent=secLabel(groups[gi2]); }
  }
  for(var gi=0;gi<groups.length;gi++){
    (function(idx,sec){
      if(useTabs){
        var b=document.createElement('button'); b.type='button'; b.className='api-tab'+(idx===0?' on':'');
        b.setAttribute('data-gi', String(idx));
        b.textContent=secLabel(sec);
        b.addEventListener('click',function(){show(idx);});
        tabs.appendChild(b);
      }
      var panel=document.createElement('div'); panel.className='api-panel'+((!useTabs||idx===0)?' on':'');
      if(!useTabs && groups.length>1){
        var h=document.createElement('div'); h.className='api-sec-h'; h.style.cssText='color:#93c5fd;font-weight:700;margin:14px 0 6px;font-size:14px';
        h.setAttribute('data-gi', String(idx));
        h.textContent=secLabel(sec);
        panel.appendChild(h);
      }
      var list=document.createElement('div'); list.className='api-list';
      for(var j=0;j<sec.rows.length;j++) list.appendChild(mkRow(sec.rows[j]));
      panel.appendChild(list); body.appendChild(panel);
    })(gi,groups[gi]);
  }
  refreshLabels();
  try{
    var obs=new MutationObserver(function(){ refreshLabels(); });
    obs.observe(document.documentElement,{attributes:true,attributeFilter:['data-i18n-ready']});
  }catch(ex){}
})();
</script>
</div></div>
)rawliteral";
