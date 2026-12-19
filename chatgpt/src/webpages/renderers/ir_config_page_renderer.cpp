#include "../../feature_flags.h"
#include "../../languages/lang_active.h"
#include "ir_config_page_renderer.h"
#include "page_render_common.h"
#if ENABLE_IR_CLIMATE==1
#include "../assets/page_ir_config_asset.h"
#endif
size_t streamIrConfigPageToPrint(Print& out) {
#if ENABLE_IR_CLIMATE==1
    size_t n = 0;
    n += streamPageShellStart(out, L(activeLang->pageTitleIrConfig).c_str());
    out.print(FPSTR(PAGE_IR_CONFIG));
    n += strlen_P(PAGE_IR_CONFIG);
    n += streamAutoJsFooter(out);
    n += streamPageShellEnd(out);
    return n;
#else
    (void)out; return 0;
#endif
}
