#include "printer_page_renderer.h"

#include "../assets/page_printer_asset.h"
#include "../assets/fragments_storage_asset.h"
#include "page_render_common.h"
#include "../../feature_flags.h"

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
if(save)save.hidden=(btns[ix].getAttribute('data-panel')==='sec-storage');
if(updateHash&&history.replaceState)history.replaceState(null,'',ix>0?'#'+btns[ix].getAttribute('data-panel').slice(4):location.pathname+location.search);}
for(i=0;i<btns.length;i++){(function(ix){btns[i].onclick=function(){show(ix,true);};})(i);}
for(i=0;i<btns.length;i++){if(!panels[i])btns[i].style.display='none';}
if(panels[start])show(start,false);});
})();</script>)JSTABS";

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

#if ENABLE_PAGE_SDCARD==1
    // Storage tab: the same fragment the old /sdcard page rendered, now a panel.
    out.print(F("<section id='sec-storage' role='tabpanel' aria-label='Storage' hidden>"));
    out.print(FPSTR(PAGE_STORAGE_SETTINGS));
    n += strlen_P(PAGE_STORAGE_SETTINGS);
    out.print(F("</section>"));
#endif

    out.print(FPSTR(PRINTER_TABS_SCRIPT));
    n += strlen_P(PRINTER_TABS_SCRIPT);

    out.print(FPSTR(PAGE_PRINTER_SCRIPT));
    n += strlen_P(PAGE_PRINTER_SCRIPT);

    out.print(FPSTR(PAGE_PRINTER_FOOTER));
    n += strlen_P(PAGE_PRINTER_FOOTER);

    return n;
}
