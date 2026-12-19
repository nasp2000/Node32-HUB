#include "../../feature_flags.h"
#include "web_routes_weather.h"
#if ENABLE_WEATHER_STATION==1
// web_routes_weather.cpp — /api/weather/* routes.

#include "route_registry_api.h"
#include "../handlers_unified/weather_handler.h"
#include "../renderers/weather_page_renderer.h"

void registerWeatherRoutes(AsyncWebServer& server, const WebRouteContext& context) {
    (void)server;
    registerApiRoute("GET", "/api/weather/now",     handleWeatherNowGet);
    registerApiRoute("GET", "/api/weather/history", handleWeatherHistoryGet);
    registerApiRoute("GET", "/api/weather/outdoor", handleWeatherOutdoorGet);
    registerApiRoute("POST", "/api/weather/geocode", handleWeatherGeocodePost);
#if ENABLE_PAGE_WEATHER==1
    registerPageGet("/weather", [&context](AsyncWebServerRequest* request) {
        if (!context.ensureBasicAuth(request)) return;
        if (sendNotModifiedIfCached(request)) return;
        if (!context.allowHtmlClient(request)) return;
        AsyncResponseStream* response = request->beginResponseStream("text/html; charset=utf-8");
        if (!response) {
            context.decrementActiveHtmlSessions();
            request->send(500, "text/plain", "Internal Server Error");
            return;
        }
        response->addHeader("ETag", FIRMWARE_BUILD);
        response->addHeader("Cache-Control", "private, max-age=15, must-revalidate");
        const size_t bytes = streamWeatherPageToPrint(*response);
        request->send(response);
#ifndef QUIET_HTTP_LOGS
        context.logServed(request, "/weather", bytes, true);
#else
        (void)bytes;
#endif
    });
#endif
}
#endif
