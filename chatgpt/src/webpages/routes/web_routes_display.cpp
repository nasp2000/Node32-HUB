// web_routes_display.cpp — Display tab API (options + text preview).
//
// The tab exists only when the pack has a screen, so the routes are compiled
// out with the tab: a no-screen build answers 404, exactly like a page that is
// not built.

#include "web_routes_display.h"

#include "route_registry_api.h"
#include "../../feature_flags.h"

#if ENABLE_LCD_SCREEN==1

#include "../handlers_unified/display_handler.h"

void registerDisplayRoutes(AsyncWebServer& server, const WebRouteContext& context) {
    (void)server;
    (void)context;
    registerApiRoute("GET",  "/api/display", handleDisplayConfigGet);
    registerApiRoute("POST", "/api/display", handleDisplayConfigPost);
}

#else

void registerDisplayRoutes(AsyncWebServer& server, const WebRouteContext& context) {
    (void)server;
    (void)context;
}

#endif // ENABLE_LCD_SCREEN
