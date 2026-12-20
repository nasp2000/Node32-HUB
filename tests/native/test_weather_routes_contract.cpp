// test_weather_routes_contract.cpp — static contract for /api/weather routes.

#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest.h"

#include <cstdio>
#include <string>

#ifndef SRC_DIR_PATH
#define SRC_DIR_PATH "../../chatgpt/src"
#endif

static std::string readSrc(const char* rel) {
    std::string path = std::string(SRC_DIR_PATH) + "/" + rel;
    FILE* f = fopen(path.c_str(), "rb");
    REQUIRE_MESSAGE(f != nullptr, "cannot read " << path);
    std::string out; char buf[4096]; size_t n;
    while ((n = fread(buf, 1, sizeof(buf), f)) > 0) out.append(buf, n);
    fclose(f);
    return out;
}

static bool has(const std::string& s, const char* needle) {
    return s.find(needle) != std::string::npos;
}

TEST_CASE("Weather routes register now and history endpoints") {
    std::string r = readSrc("webpages/routes/web_routes_weather.cpp");
    CHECK(has(r, "\"/api/weather/now\""));
    CHECK(has(r, "\"/api/weather/history\""));
    CHECK(has(r, "\"/api/weather/outdoor\""));
    CHECK(has(r, "handleWeatherNowGet"));
    CHECK(has(r, "handleWeatherHistoryGet"));
    CHECK(has(r, "handleWeatherOutdoorGet"));
    CHECK(has(r, "\"/api/weather/geocode\""));
    CHECK(has(r, "handleWeatherGeocodePost"));
    CHECK(has(r, "registerApiRoute(\"GET\""));
    CHECK(has(r, "registerApiRoute(\"POST\""));
    CHECK(has(readSrc("webpages/handlers_unified/weather_handler.h"), "handleWeatherGeocodePost"));
}

TEST_CASE("Weather handler exposes required fields and params") {
    std::string h = readSrc("webpages/handlers_unified/weather_handler.cpp");
    CHECK(has(h, "dew_point_c"));
    CHECK(has(h, "heat_index_c"));
    CHECK(has(h, "trends"));
    CHECK(has(h, "pressure_hpa"));
    CHECK(has(h, "humidity_pct"));
    CHECK(has(h, "range"));
    CHECK(has(h, "offset"));
    CHECK(has(h, "limit"));
    CHECK_FALSE(has(h, "text/csv"));
    CHECK_FALSE(has(h, "format=csv"));
    CHECK(has(h, "samples"));
    CHECK(has(h, "chartHistoryReadSensorJson"));
    CHECK(has(h, "time(nullptr)"));
    CHECK(has(h, "handleWeatherOutdoorGet"));
    CHECK(has(h, "ip-api.com"));
    CHECK(has(h, "api.open-meteo.com"));
    CHECK(has(h, "geocoding-api.open-meteo.com"));
    CHECK(has(h, "touch7GeoUrlEncode"));
    CHECK(has(h, "customCoords"));
    CHECK(has(h, "forecast_days=6"));
    CHECK(has(h, "wind_speed_10m"));
    CHECK(has(h, "apparent_temperature"));
    CHECK(has(h, "cur[\"wind_kmh\"]"));
    CHECK(has(h, "cur[\"feels_c\"]"));
}

TEST_CASE("Weather routes wired in webpage_impl") {
    std::string w = readSrc("webpages/webpage_impl.h");
    CHECK(has(w, "web_routes_weather.h"));
    CHECK(has(w, "registerWeatherRoutes"));
}

TEST_CASE("Weather dedicated page route and sensor validity fix") {
    std::string w = readSrc("webpages/routes/web_routes_weather.cpp");
    CHECK(has(w, "registerPageGet(\"/weather\""));
    CHECK(has(w, "streamWeatherPageToPrint"));
    CHECK(has(w, "ENABLE_PAGE_WEATHER==1"));
    std::string asset = readSrc("webpages/assets/page_weather_asset.h");
    CHECK(has(asset, "PAGE_WEATHER"));
    CHECK_FALSE(has(asset, "loadHistory"));
    CHECK_FALSE(has(asset, "exportCsv"));
    CHECK_FALSE(has(asset, "csv"));
    CHECK(has(asset, "wOutTemp"));
    CHECK(has(asset, "wClock"));
    CHECK(has(asset, "wLoc"));
    CHECK(has(asset, "wForecast"));
    CHECK_FALSE(has(asset, "wSave"));
    CHECK_FALSE(has(asset, "data-i18n='btnHome'"));
    CHECK(has(asset, "id='wLocForm'"));
    CHECK(has(asset, "id='wLocInput'"));
    CHECK(has(asset, "id='wLocResults'"));
    CHECK(has(asset, "id='wLocAuto'"));
    CHECK(has(asset, "/api/weather/geocode"));
    CHECK(has(asset, "weather_loc"));
    CHECK(has(asset, "iconClass"));
    CHECK(has(asset, "wx-ico"));
    CHECK(has(asset, "@keyframes wxAurora"));
    CHECK(has(asset, "@keyframes wxDrift"));
    CHECK(has(asset, "translateZ("));
    CHECK_FALSE(has(asset, "wChart"));
    CHECK_FALSE(has(asset, "renderChart"));
    CHECK_FALSE(has(asset, "chart.umd"));
    CHECK_FALSE(has(asset, "wRange"));
    CHECK_FALSE(has(asset, "wStatsT"));
    CHECK_FALSE(has(asset, "wx-history"));
    CHECK_FALSE(has(asset, "/api/weather/history"));
    CHECK(has(asset, "height:100vh;height:100dvh"));
    CHECK(has(asset, "width:100vw!important"));
    CHECK(has(asset, "grid-template-columns:minmax(0,1.1fr) minmax(0,1.12fr) minmax(0,.9fr)"));
    CHECK(has(asset, "class='wx-bg'"));
    CHECK(has(asset, "wx-bg-rain"));
    CHECK(has(asset, "applyWeatherBg"));
    CHECK(has(asset, "bg-storm"));
    CHECK(has(asset, "rgba(22,78,124,.38)"));
    CHECK(has(asset, "id='wOutFeels'"));
    CHECK(has(asset, "id='wOutWind'"));
    CHECK(has(asset, "id='wOutRange'"));
    std::string charts = readSrc("webpages/assets/page_sensor_charts_asset.h");
    CHECK_FALSE(has(charts, "weatherBlock"));
    CHECK_FALSE(has(charts, "/api/weather/now"));
    std::string h = readSrc("webpages/handlers_unified/weather_handler.cpp");
    CHECK(has(h, "r.valid && environmentalSensor.isInitialized()"));
    CHECK(has(h, "isAHT20Available()"));
    CHECK(has(h, "isBMP280Available()"));
    std::string home = readSrc("webpages/renderers/home_page_renderer.h");
    CHECK(has(home, "href='/weather'"));
    CHECK(has(home, "target='_blank'"));
    CHECK(has(home, "rel='noopener'"));
    CHECK(has(home, "ENABLE_PAGE_WEATHER==1"));
}


TEST_CASE("Weather history merges persisted chart with ring and keeps JSON page < 4KB") {
    std::string h = readSrc("webpages/handlers_unified/weather_handler.cpp");
    CHECK(has(h, "chart_history.h"));
    CHECK(has(h, "chartHistoryReadSensorJson"));
    CHECK(has(h, "chartHistorySensorPathForDate"));
    CHECK(has(h, "ringOldest"));
    CHECK(has(h, "limit > 40"));
    std::string page = readSrc("webpages/assets/page_weather_asset.h");
    CHECK_FALSE(has(page, "/api/weather/history"));
    std::string ir = readSrc("webpages/handlers_unified/ir_handler.cpp");
    CHECK(has(ir, "SpiRamJsonDocument doc(8192)"));
    CHECK(has(ir, "config too large"));
}
