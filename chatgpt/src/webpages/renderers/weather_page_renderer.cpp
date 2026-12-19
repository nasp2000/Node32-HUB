#include "../../feature_flags.h"
#include "weather_page_renderer.h"
#include "page_render_common.h"
#include "../../languages/lang_active.h"
#if ENABLE_PAGE_WEATHER==1
#include "../assets/page_weather_asset.h"
#endif
size_t streamWeatherPageToPrint(Print& out) {
    size_t n = 0;
#if ENABLE_PAGE_WEATHER==1
    n += streamPageShellStart(out, L(activeLang->pageTitleWeather).c_str());
    out.print(FPSTR(PAGE_WEATHER));
    n += strlen_P(PAGE_WEATHER);
    n += streamAutoJsFooter(out);
    n += streamPageShellEnd(out);
#else
    (void)out;
#endif
    return n;
}
