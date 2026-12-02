#include "gcode_mobile_page_renderer.h"

#include "../assets/page_gcode_mobile_asset.h"
#include "../assets/mobile_common_asset.h"
#include "../assets/mobile_system_asset.h"
#include "page_render_common.h"
#include "../../feature_flags.h"   // PACK_SYSTEM_NAME (compile-time, per pack)

size_t streamGcodeMobilePageToPrint(Print& out) {
    size_t n = 0;
    n += streamMobileShellStart(out, "Send G-code");
    // The pack name is a compile-time macro; hand it to the page script so the
    // header can show "GcodeSender-P4" / "-S3" without duplicating the build.
    out.print(F("<script>window.PACK_NAME=\""));
    out.print(PACK_SYSTEM_NAME);
    out.print(F("\";</script>"));
    n += 24 + strlen(PACK_SYSTEM_NAME);
#if defined(SELECTED_PACK) && (SELECTED_PACK == PACK_S3_CNC) && ENABLE_USB_HOST == 1
    // S3 CNC (single OTG port): the phone page is the default entry for this
    // route, so it must start the host on the visit exactly like the desktop
    // page does. The flag also turns the ⚡ action into "start" when off.
    static const char kTransportSelectorTrue[] PROGMEM =
        "<script>window.GRBL_TRANSPORT_SELECTOR=true;</script>";
    out.print(FPSTR(kTransportSelectorTrue));
    n += strlen_P(kTransportSelectorTrue);
#else
    static const char kTransportSelectorFalse[] PROGMEM =
        "<script>window.GRBL_TRANSPORT_SELECTOR=false;</script>";
    out.print(FPSTR(kTransportSelectorFalse));
    n += strlen_P(kTransportSelectorFalse);
#endif
    // Shared phone building blocks, then the pack's own screens, the shared
    // System screen and the pack's footer + script.
    out.print(FPSTR(MOBILE_COMMON_CSS));
    n += strlen_P(MOBILE_COMMON_CSS);
    out.print(FPSTR(PAGE_GCODE_MOBILE));
    n += strlen_P(PAGE_GCODE_MOBILE);
    out.print(FPSTR(MOBILE_SYSTEM_HTML));
    n += strlen_P(MOBILE_SYSTEM_HTML);
    out.print(FPSTR(PAGE_GCODE_MOBILE_TAIL));
    n += strlen_P(PAGE_GCODE_MOBILE_TAIL);
    out.print(FPSTR(MOBILE_COMMON_JS));
    n += strlen_P(MOBILE_COMMON_JS);
    out.print(FPSTR(MOBILE_SYSTEM_JS));
    n += strlen_P(MOBILE_SYSTEM_JS);
    n += streamAutoJsFooter(out);
    n += streamPageShellEnd(out);
    return n;
}
