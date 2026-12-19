#include "../../feature_flags.h"
#include "../../languages/lang_active.h"
#include "ir_climate_page_renderer.h"
#include "page_render_common.h"
#if ENABLE_IR_CLIMATE==1
#include "../assets/page_ir_climate_asset.h"
#endif
size_t streamIrClimatePageToPrint(Print& out) {
#if ENABLE_IR_CLIMATE==1
    size_t n = 0;
    n += streamPageShellStart(out, L(activeLang->pageTitleIr).c_str());
    out.print(FPSTR(PAGE_IR_CLIMATE));
    n += strlen_P(PAGE_IR_CLIMATE);
    n += streamAutoJsFooter(out);
    n += streamPageShellEnd(out);
    return n;
#else
    (void)out; return 0;
#endif
}
