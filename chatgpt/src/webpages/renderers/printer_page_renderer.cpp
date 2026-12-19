#include "printer_page_renderer.h"
#include "../../feature_flags.h" // before any ENABLE_* guard (validate_feature_flags)

#include "../assets/page_printer_asset.h"
#include "../assets/fragments_storage_asset.h"
#if ENABLE_LCD_SCREEN==1
#include "../assets/fragments_display_asset.h"
#endif
#include "page_render_common.h"

// Tabs for /printer. The bar and the panels are real markup (translatable with
// data-i18n); this script only switches them. A panel that is not in the DOM
// (Storage when ENABLE_PAGE_SDCARD is off) hides its own button.
static const char PRINTER_TABS_SCRIPT[] PROGMEM = R"JSTABS(<style>
.prn-tab-bar{display:grid;grid-template-columns:repeat(auto-fit,minmax(130px,1fr));gap:10px;margin:20px 0 0 0}
.prn-tab-btn{border:2px solid #3b82f6;border-radius:999px;background:#0f172a;color:#bfdbfe;padding:10px 16px;font-size:13px;cursor:pointer;transition:all .2s ease;min-height:44px;width:100%;display:flex;align-items:center;justify-content:center;line-height:1.25;text-align:center;white-space:normal;word-break:break-word}
.prn-tab-btn.active{background:#1d4ed8;color:#fff;box-shadow:0 0 0 1px rgba(96,165,250,.35) inset}
@media(max-width:480px){.prn-tab-bar{grid-template-columns:repeat(2,minmax(0,1fr))}.prn-tab-btn{font-size:12px;padding:10px 12px;min-height:46px}}
</style><script>(function(){function byId(id){return document.getElementById(id);}
function ready(fn){if(document.readyState==='loading')document.addEventListener('DOMContentLoaded',fn);else fn();}
ready(function(){var bar=byId('sett-tabs');if(!bar)return;var btns=bar.getElementsByTagName('button');var panels=[];var save=byId('sett-save-row');var i,start=0,want=location.hash.replace('#','');
for(i=0;i<btns.length;i++){panels.push(byId(btns[i].getAttribute('data-panel')));if(btns[i].getAttribute('data-panel')==='sec-'+want)start=i;}
function show(ix,updateHash){if(!panels[ix])return;for(var j=0;j<btns.length;j++){if(!panels[j])continue;var on=(j===ix);panels[j].hidden=!on;btns[j].className=on?'prn-tab-btn active':'prn-tab-btn';btns[j].setAttribute('aria-selected',on?'true':'false');}
if(save){var dp=btns[ix].getAttribute('data-panel');save.hidden=(dp==='sec-storage'||dp==='sec-display');}
if(updateHash&&history.replaceState)history.replaceState(null,'',ix>0?'#'+btns[ix].getAttribute('data-panel').slice(4):location.pathname+location.search);}
for(i=0;i<btns.length;i++){(function(ix){btns[i].onclick=function(){show(ix,true);};})(i);}
for(i=0;i<btns.length;i++){if(!panels[i])btns[i].style.display='none';}
if(panels[start])show(start,false);});
})();</script>)JSTABS";

#if ENABLE_LCD_SCREEN==1
// Display tab: reads /api/display, draws the panel with DOM text (the device
// sends no bitmap) and saves the options. No polling loop: the snapshot is
// fetched on load, when the tab is opened and after a save.
static const char DISPLAY_TAB_SCRIPT[] PROGMEM = R"JSDISP(<script>(function(){
function byId(id){return document.getElementById(id);}
function ready(fn){if(document.readyState==='loading')document.addEventListener('DOMContentLoaded',fn);else fn();}
function t(key,fb){return (typeof window._t==='function')?window._t(key,fb):fb;}
ready(function(){
  var root=byId('sec-display');if(!root)return;
  var st=null,busy=false;
  function msg(text,ok){var m=byId('disp_msg');if(!m)return;m.textContent=text||'';m.style.color=ok?'#34d399':'#f87171';}
  var FIELD_KEY={clock:'clock',date:'date',ip:'ip',ssid:'ssid',signal:'signal',uptime:'uptime',
                 heap:'heap',storage:'storage',cards:'card',temp:'temp',hum:'hum',
                 press:'press',gas:'gas',tdk:'tdk'};
  function fieldValue(src){
    var f=(st&&st.fields)||{};
    var k=FIELD_KEY[src];
    return k?(f[k]||''):'';
  }
  function selectedSources(n){
    var sel=byId('disp_src'+n);
    if(!sel)return ['auto'];
    var out=[], opts=sel.options;
    for(var i=0;i<opts.length;i++)if(opts[i].selected&&!opts[i].hidden)out.push(opts[i].value);
    return out.length?out:['auto'];
  }
  function lineExpr(n){
    var a=selectedSources(n), fields=[];
    for(var i=0;i<a.length;i++)if(a[i]!=='auto'&&fields.indexOf(a[i])<0)fields.push(a[i]);
    return fields.length?fields.slice(0,4).join(','):'auto';
  }
  function composeLine(n){
    if(!st||!st.ok)return '';
    var a=selectedSources(n), pv=st.preview||{}, parts=[];
    if(a.length===1&&a[0]==='auto')return pv['a'+n]||pv['l'+n]||'';
    for(var i=0;i<a.length&&parts.length<4;i++){
      if(a[i]==='auto')continue;
      var v=fieldValue(a[i]);
      if(v)parts.push(v);
    }
    return parts.join(' | ');
  }
  function applyLocal(){
    var b=parseInt(byId('disp_brightness').value,10)||100;
    byId('disp_brightness_val').textContent=b+'%';
    var rot=parseInt(byId('disp_rotation').value,10)||0;
    var panel=byId('disp_panel');
    panel.style.transform=(rot===2)?'rotate(180deg)':'none';
    panel.style.opacity=(0.45+0.55*(b/100)).toFixed(2);
    var ids=['disp_line1','disp_line2','disp_line3'];
    for(var i=0;i<ids.length;i++){byId('disp_l'+(i+1)).style.visibility=byId(ids[i]).checked?'visible':'hidden';}
    byId('disp_night_brightness_val').textContent=(parseInt(byId('disp_night_brightness').value,10)||30)+'%';
    var meta=byId('disp_meta');
    if(st&&st.ok){
      var sel=byId('disp_content');
      var contentLabel=(sel.options[sel.selectedIndex]||{}).text||'';
      var secs=byId('disp_cards_seconds').value;
      meta.textContent=(st.profile||'')+' · '+contentLabel+' · '+secs+' s · '+b+'%';
      var pv2=st.preview||{};
      byId('disp_l1').textContent=composeLine(1)||pv2.l1||'';
      byId('disp_l2').textContent=composeLine(2)||pv2.l2||'';
      byId('disp_l3').textContent=composeLine(3)||pv2.l3||'';
    }
  }
  function render(){
    if(!st||!st.ok)return;
    var caps=st.caps||{};
    byId('disp_rot_row').hidden=!caps.rotation;
    byId('disp_lines_row').hidden=!caps.lines;
    byId('disp_content_row').hidden=!caps.content;
    byId('disp_brightness').value=st.brightness;
    byId('disp_rotation').value=String(st.rotation);
    var lines=st.lines||{};
    byId('disp_line1').checked=!!lines.l1;
    byId('disp_line2').checked=!!lines.l2;
    byId('disp_line3').checked=!!lines.l3;
    var sources=st.sources||{};
    ['disp_src1','disp_src2','disp_src3'].forEach(function(id,n){
      var sel=byId(id), list=String(sources['l'+(n+1)]||'auto').split(','), any=false;
      for(var k=0;k<sel.options.length;k++){
        var v=sel.options[k].value, off=(v!=='auto')&&(!fieldValue(v)||(v==='cards'&&!caps.content));
        sel.options[k].hidden=off;
        sel.options[k].selected=!off&&list.indexOf(v)>=0;
        if(sel.options[k].selected)any=true;
      }
      if(!any)for(var k2=0;k2<sel.options.length;k2++)if(sel.options[k2].value==='auto')sel.options[k2].selected=true;
      sel._autoWas=!!(sel.options[0]&&sel.options[0].value==='auto'&&sel.options[0].selected);
    });
    byId('disp_clock24').checked=!!st.clock24h;
    // Options follow the pack: unavailable fields stay hidden (see above).
    byId('disp_content').value=st.content;
    byId('disp_cards_seconds').value=String(st.cardsSeconds||5);
    byId('disp_scroll').checked=!!st.scroll;
    var night=st.night||{};
    byId('disp_night_on').checked=!!night.on;
    byId('disp_night_start').value=String(night.start!==undefined?night.start:20);
    byId('disp_night_end').value=String(night.end!==undefined?night.end:8);
    byId('disp_night_brightness').value=String(night.brightness!==undefined?night.brightness:30);
    byId('disp_scroll_row').hidden=!caps.scroll;
    byId('disp_night_row').hidden=!caps.night;
    byId('disp_theme_row').hidden=!caps.theme;
    byId('disp_clock_row').hidden=!caps.theme;
    byId('disp_theme').value=String(st.theme||0);
    byId('disp_clock').value=String(st.clock||0);
    var pv=st.preview||{};
    byId('disp_l1').textContent=composeLine(1)||pv.l1||'';
    byId('disp_l2').textContent=composeLine(2)||pv.l2||'';
    byId('disp_l3').textContent=composeLine(3)||pv.l3||'';
    byId('disp_panel').style.aspectRatio=(st.w||128)+' / '+(st.h||64);
    applyLocal();
  }
  function load(){
    if(busy)return;busy=true;
    fetch('/api/display',{cache:'no-store'}).then(function(r){return r.json();}).then(function(d){st=d;render();})
      .catch(function(){msg(t('dispUnavailable','Preview unavailable'),false);})
      .finally(function(){busy=false;});
  }
  byId('disp_brightness').addEventListener('input',applyLocal);
  byId('disp_rotation').addEventListener('change',applyLocal);
  byId('disp_content').addEventListener('change',applyLocal);
  byId('disp_cards_seconds').addEventListener('change',applyLocal);
  byId('disp_night_brightness').addEventListener('input',applyLocal);
  function sourceChanged(ev){
    var sel=ev.target&&ev.target.id&&byId(ev.target.id);
    if(sel&&sel.multiple){
      var auto=sel.options[0]&&sel.options[0].value==='auto'?sel.options[0]:null;
      var other=0;
      for(var i=1;i<sel.options.length;i++)if(sel.options[i].selected)other++;
      if(auto&&auto.selected&&other){
        if(sel._autoWas===false){for(var j=1;j<sel.options.length;j++)sel.options[j].selected=false;}
        else auto.selected=false;
      }
      sel._autoWas=!!(auto&&auto.selected);
    }
    applyLocal();
  }
  byId('disp_src1').addEventListener('change',sourceChanged);
  byId('disp_src2').addEventListener('change',sourceChanged);
  byId('disp_src3').addEventListener('change',sourceChanged);
  var boxes=['disp_line1','disp_line2','disp_line3'];
  for(var i=0;i<boxes.length;i++){byId(boxes[i]).addEventListener('change',applyLocal);}
  byId('disp_save').addEventListener('click',function(){
    var body={brightness:parseInt(byId('disp_brightness').value,10)||100,
              rotation:parseInt(byId('disp_rotation').value,10)||0,
              l1:byId('disp_line1').checked,l2:byId('disp_line2').checked,l3:byId('disp_line3').checked,
              content:byId('disp_content').value,
              cardsSeconds:parseInt(byId('disp_cards_seconds').value,10)||5,
              scroll:byId('disp_scroll').checked,
              sources:{l1:lineExpr(1),l2:lineExpr(2),l3:lineExpr(3)},
              clock24h:byId('disp_clock24').checked,
              night:{on:byId('disp_night_on').checked,
                     start:parseInt(byId('disp_night_start').value,10)||0,
                     end:parseInt(byId('disp_night_end').value,10)||0,
                     brightness:parseInt(byId('disp_night_brightness').value,10)||30},
              theme:parseInt(byId('disp_theme').value,10)||0,
              clock:parseInt(byId('disp_clock').value,10)||0};
    msg(t('dispSaving','Saving...'),true);
    fetch('/api/display',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify(body)})
      .then(function(r){return r.json();})
      .then(function(d){if(d&&d.success){msg(d.message||t('dispSaved','Saved'),true);load();}else{msg((d&&d.msg)||t('dispError','Error'),false);}})
      .catch(function(){msg(t('dispNetworkError','Network error'),false);});
  });
  var tab=document.querySelector("[data-panel='sec-display']");
  if(tab)tab.addEventListener('click',load);
  var refresh=byId('disp_refresh');
  if(refresh)refresh.addEventListener('click',load);
  load();
});
})();</script>)JSDISP";
#endif

size_t streamPrinterPageToPrint(Print& out) {
    size_t n = 0;

    out.print(FPSTR(PAGE_PRINTER_HEAD));
    n += strlen_P(PAGE_PRINTER_HEAD);

    const char* configManager = "<script src='/config-manager.js'></script>";
    out.print(configManager);
    n += strlen(configManager);
    n += streamAutoJsTag(out, false);

    out.print(FPSTR(PAGE_PRINTER_BODY));
    n += strlen_P(PAGE_PRINTER_BODY);

    // Tabs are gated at compile time exactly like the panels they open: a pack
    // without a screen (or without SD storage) never receives that button.
    out.print(FPSTR(PAGE_PRINTER_TABS_OPEN));
    n += strlen_P(PAGE_PRINTER_TABS_OPEN);
#if ENABLE_PAGE_SDCARD==1
    out.print(FPSTR(PAGE_PRINTER_TAB_STORAGE));
    n += strlen_P(PAGE_PRINTER_TAB_STORAGE);
#endif
#if ENABLE_LCD_SCREEN==1
    out.print(FPSTR(PAGE_PRINTER_TAB_DISPLAY));
    n += strlen_P(PAGE_PRINTER_TAB_DISPLAY);
#endif
    out.print(FPSTR(PAGE_PRINTER_TABS_CLOSE));
    n += strlen_P(PAGE_PRINTER_TABS_CLOSE);
    out.print(FPSTR(PAGE_PRINTER_BODY_REST));
    n += strlen_P(PAGE_PRINTER_BODY_REST);

#if ENABLE_PAGE_SDCARD==1
    // Storage tab: the same fragment the old /sdcard page rendered, now a panel.
    out.print(F("<section id='sec-storage' role='tabpanel' aria-label='Storage' hidden>"));
    out.print(FPSTR(PAGE_STORAGE_SETTINGS));
    n += strlen_P(PAGE_STORAGE_SETTINGS);
    out.print(F("</section>"));
#endif

#if ENABLE_LCD_SCREEN==1
    // Display tab: only on builds with a screen (the tab engine hides the button
    // when this panel is absent).
    out.print(F("<section id='sec-display' role='tabpanel' aria-label='Display' hidden>"));
    out.print(FPSTR(PAGE_DISPLAY_SETTINGS));
    n += strlen_P(PAGE_DISPLAY_SETTINGS);
    out.print(F("</section>"));
#endif

    out.print(FPSTR(PRINTER_TABS_SCRIPT));
    n += strlen_P(PRINTER_TABS_SCRIPT);

#if ENABLE_LCD_SCREEN==1
    out.print(FPSTR(DISPLAY_TAB_SCRIPT));
    n += strlen_P(DISPLAY_TAB_SCRIPT);
#endif

    out.print(FPSTR(PAGE_PRINTER_SCRIPT));
    n += strlen_P(PAGE_PRINTER_SCRIPT);

    out.print(FPSTR(PAGE_PRINTER_FOOTER));
    n += strlen_P(PAGE_PRINTER_FOOTER);

    return n;
}
