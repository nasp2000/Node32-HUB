#include "tdk_lambda_page_renderer.h"

#include "../../feature_flags.h"
#include "../../rs232_modules.h"
#include "../assets/page_tdk_lambda_asset.h"
#include "page_render_common.h"
#include "rs232_module_blocked.h"

size_t streamTdkLambdaPageToPrint(Print& out) {
#if ENABLE_TDK_LAMBDA == 1
#if ENABLE_RS232 == 1
    if (!rs232ModuleIsActive(RS232_MOD_TDK)) {
        return streamRs232ModuleBlocked(out, RS232_MOD_TDK, "\xE2\x9A\xA1 TDK-Lambda / Genesys", "/tdk-lambda");
    }
#endif
    size_t n = 0;
    n += streamPageShellStart(out, "\xE2\x9A\xA1 TDK-Lambda / Genesys");
    // Local-processing page: ALWAYS exempt from the inactivity watchdog.
    n += streamNeverExpireFlag(out);
    out.print(FPSTR(PAGE_TDK_LAMBDA));
    n += strlen_P(PAGE_TDK_LAMBDA);
    n += streamAutoJsFooter(out);
    n += streamPageShellEnd(out);
    return n;
#else
    (void)out;
    return 0;
#endif
}
