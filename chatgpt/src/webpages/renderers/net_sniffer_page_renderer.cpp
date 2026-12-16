#include "../../feature_flags.h"
#include "../../languages/lang_active.h"
#include "net_sniffer_page_renderer.h"
#include "page_render_common.h"
#if ENABLE_NET_SNIFFER==1
#include "../assets/page_net_sniffer_asset.h"
#endif

size_t streamNetSnifferPageToPrint(Print& out) {
#if ENABLE_NET_SNIFFER==1
    size_t n = 0;
    n += streamPageShellStart(out, L(activeLang->pageTitleNetSniffer).c_str());
    out.print(FPSTR(PAGE_NET_SNIFFER));
    n += strlen_P(PAGE_NET_SNIFFER);
    n += streamAutoJsFooter(out);
    n += streamPageShellEnd(out);
    return n;
#else
    (void)out;
    return 0;
#endif
}
