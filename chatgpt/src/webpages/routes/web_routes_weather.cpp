#include "../../feature_flags.h"
#include "web_routes_weather.h"
#if ENABLE_WEATHER_STATION==1
// web_routes_weather.cpp — /api/weather/* routes.

#include "route_registry_api.h"
#include "../handlers_unified/weather_handler.h"

void registerWeatherRoutes(AsyncWebServer& server, const WebRouteContext& context) {
    (void)server; (void)context;
    registerApiRoute("GET", "/api/weather/now",     handleWeatherNowGet);
    registerApiRoute("GET", "/api/weather/history", handleWeatherHistoryGet);
}
#endif
