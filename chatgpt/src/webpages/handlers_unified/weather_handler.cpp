#include "../../feature_flags.h"
#if ENABLE_WEATHER_STATION==1
// weather_handler.cpp — /api/weather/* (now + history). JSON < 4KB.

#include "weather_handler.h"
#include "../../weather_station.h"
#include "../../sensors/sensor_aht20_bmp280.h"
#include "../../sensors/sensor_config.h"
#include "../../sensor_history_merge.h"
#include <ArduinoJson.h>
#include "../../psram_helpers.h"
#include "../../chart_history.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#if ENABLE_WIFI==1
#include <WiFi.h>
#include <HTTPClient.h>
#include <WiFiClientSecure.h>
#include "../../touch7_geo.h"
#endif

extern SensorAHT20_BMP280 environmentalSensor;

static int getQueryInt(const String& query, const char* key, int defVal) {
    String needle = String(key) + "=";
    int pos = query.indexOf(needle);
    if (pos < 0) return defVal;
    pos += needle.length();
    int end = query.indexOf('&', pos);
    String v = (end < 0) ? query.substring(pos) : query.substring(pos, end);
    if (v.length() == 0) return defVal;
    return atoi(v.c_str());
}

static String getQueryStr(const String& query, const char* key) {
    String needle = String(key) + "=";
    int pos = query.indexOf(needle);
    if (pos < 0) return String();
    pos += needle.length();
    int end = query.indexOf('&', pos);
    return (end < 0) ? query.substring(pos) : query.substring(pos, end);
}

void handleWeatherNowGet(HttpRequest& req, HttpResponse& res) {
    (void)req;
    SpiRamJsonDocument doc(2048);

    SensorReading r = environmentalSensor.getLastReading();
    if (!r.valid && environmentalSensor.isInitialized()) {
        environmentalSensor.update();
        r = environmentalSensor.getLastReading();
    }
    const bool readingValid = r.valid && environmentalSensor.isInitialized();
    const bool aht20Ok = readingValid && environmentalSensor.isAHT20Available();
    const bool bmp280Ok = readingValid && environmentalSensor.isBMP280Available();
    bool hasTemp = aht20Ok && (r.temperature_aht20 > -40.0f && r.temperature_aht20 < 85.0f);
    bool hasHum = aht20Ok && (r.humidity >= 0.0f && r.humidity <= 100.0f);
    bool hasPress = bmp280Ok && (r.pressure > 300.0f && r.pressure < 1100.0f);
    bool hasBmpTemp = bmp280Ok && (r.temperature_bmp280 > -40.0f && r.temperature_bmp280 < 85.0f);

    int16_t tempCx10 = hasTemp ? (int16_t)lroundf(r.temperature_aht20 * 10.0f) : 0;
    int16_t humPctx10 = hasHum ? (int16_t)lroundf(r.humidity * 10.0f) : 0;
    int16_t pressHpaX10 = hasPress ? (int16_t)lroundf(r.pressure * 10.0f) : 0;

    doc["ok"] = true;
    doc["valid"] = hasTemp || hasHum || hasPress;
    doc["aht20_ok"] = aht20Ok;
    doc["bmp280_ok"] = bmp280Ok;
    if (hasTemp) doc["temp_c"] = r.temperature_aht20; else doc["temp_c"] = nullptr;
    if (hasHum) doc["humidity_pct"] = r.humidity; else doc["humidity_pct"] = nullptr;
    if (hasPress) doc["pressure_hpa"] = r.pressure; else doc["pressure_hpa"] = nullptr;
    if (hasBmpTemp) doc["temp_bmp280_c"] = r.temperature_bmp280; else doc["temp_bmp280_c"] = nullptr;

    if (hasTemp && hasHum) {
        doc["dew_point_c"] = WeatherStation::dewPointCx10(tempCx10, humPctx10) / 10.0;
        doc["heat_index_c"] = WeatherStation::heatIndexCx10(tempCx10, humPctx10) / 10.0;
    } else {
        doc["dew_point_c"] = nullptr;
        doc["heat_index_c"] = nullptr;
    }

    // Trends from history ring (latest vs ~30 min / ~1 h ago when available).
    WeatherStation::Trend tTrend = WeatherStation::kTrendSteady;
    WeatherStation::Trend pTrend = WeatherStation::kTrendSteady;
    WeatherStation::Trend t30Trend = WeatherStation::kTrendSteady;
    WeatherStation::Trend t60Trend = WeatherStation::kTrendSteady;
    bool haveTrend = false, have30 = false, have60 = false;
    int16_t d30 = 0, d60 = 0;
#if (ENABLE_AHT20_BMP280==1 && ENABLE_SENSOR_CONFIG_PAGE==1)
    {
        const SensorHistory& hist = sensorConfigManager.getHistory();
        uint16_t n = hist.getCount();
        if (n >= 2) {
            uint32_t newestTs = 0, oldestTs = 0xFFFFFFFFu;
            int16_t newestT = 0, oldestT = 0, newestP = 0, oldestP = 0;
            bool gotNew = false, gotOld = false;
            for (uint16_t i = 0; i < n; i++) {
                const HistoryPoint& s = hist.getPoint(i);
                if (s.timestamp == 0) continue;
                int16_t sT = s.temp_avg_x10;
                int16_t sP = (int16_t)(s.pressure * 10);
                if (!gotNew || s.timestamp >= newestTs) { newestTs = s.timestamp; newestT = sT; newestP = sP; gotNew = true; }
                if (!gotOld || s.timestamp <= oldestTs) { oldestTs = s.timestamp; oldestT = sT; oldestP = sP; gotOld = true; }
            }
            if (gotNew && gotOld && newestTs > oldestTs) {
                tTrend = WeatherStation::trendFromDelta((int16_t)(newestT - oldestT), 5);
                pTrend = WeatherStation::trendFromDelta((int16_t)(newestP - oldestP), 5);
                haveTrend = true;
            }
            if (gotNew) {
                uint32_t cut30 = (newestTs > 1800u) ? (newestTs - 1800u) : 0u;
                uint32_t cut60 = (newestTs > 3600u) ? (newestTs - 3600u) : 0u;
                uint32_t best30 = 0, best60 = 0;
                int16_t t30 = 0, t60 = 0;
                uint32_t best30Diff = 0xFFFFFFFFu, best60Diff = 0xFFFFFFFFu;
                for (uint16_t i = 0; i < n && (cut30 || cut60); i++) {
                    const HistoryPoint& s = hist.getPoint(i);
                    if (s.timestamp == 0 || s.timestamp >= newestTs) continue;
                    if (cut30) {
                        uint32_t d = (s.timestamp > cut30) ? (s.timestamp - cut30) : (cut30 - s.timestamp);
                        if (d < best30Diff && d <= 900u) { best30Diff = d; best30 = s.timestamp; t30 = s.temp_avg_x10; have30 = true; }
                    }
                    if (cut60) {
                        uint32_t d = (s.timestamp > cut60) ? (s.timestamp - cut60) : (cut60 - s.timestamp);
                        if (d < best60Diff && d <= 900u) { best60Diff = d; best60 = s.timestamp; t60 = s.temp_avg_x10; have60 = true; }
                    }
                }
                (void)best30; (void)best60;
                if (have30) {
                    d30 = (int16_t)(newestT - t30);
                    t30Trend = WeatherStation::trendFromDelta(d30, 5);
                }
                if (have60) {
                    d60 = (int16_t)(newestT - t60);
                    t60Trend = WeatherStation::trendFromDelta(d60, 5);
                }
            }
        }
    }
#endif
    doc["trends"]["temperature"] = WeatherStation::trendLabel(tTrend);
    doc["trends"]["pressure"] = WeatherStation::trendLabel(pTrend);
    doc["trends"]["valid"] = haveTrend;
    doc["trends"]["temp_30m"] = WeatherStation::trendLabel(t30Trend);
    doc["trends"]["temp_1h"] = WeatherStation::trendLabel(t60Trend);
    if (have30) doc["trends"]["temp_30m_c"] = d30 / 10.0; else doc["trends"]["temp_30m_c"] = nullptr;
    if (have60) doc["trends"]["temp_1h_c"] = d60 / 10.0; else doc["trends"]["temp_1h_c"] = nullptr;
    {
        time_t nowT = time(nullptr);
        bool timeOk = (nowT > 1700000000);
        JsonObject tmObj = doc.createNestedObject("time");
        tmObj["valid"] = timeOk;
        tmObj["epoch"] = (long long)nowT;
        if (timeOk) {
            struct tm ltm;
            if (localtime_r(&nowT, &ltm) != nullptr) {
                char tbuf[24];
                snprintf(tbuf, sizeof(tbuf), "%04d-%02d-%02dT%02d:%02d:%02d",
                         ltm.tm_year + 1900, ltm.tm_mon + 1, ltm.tm_mday,
                         ltm.tm_hour, ltm.tm_min, ltm.tm_sec);
                tmObj["local"] = tbuf;
            } else {
                tmObj["valid"] = false;
            }
        }
    }

    String body; serializeJson(doc, body); res.sendJson(body);
}

static bool weatherSeriesNth(const std::vector<char, PsramAllocatorStd<char>>& v,
                             uint32_t idx, double& out) {
    size_t pos = 0;
    uint32_t cur = 0;
    const size_t n = v.size();
    while (pos < n) {
        while (pos < n && v[pos] == ',') pos++;
        size_t start = pos;
        while (pos < n && v[pos] != ',') pos++;
        if (cur == idx) {
            if (pos == start) return false;
            char buf[32];
            size_t len = pos - start;
            if (len >= sizeof(buf)) return false;
            memcpy(buf, &v[start], len);
            buf[len] = 0;
            out = strtod(buf, nullptr);
            return true;
        }
        cur++;
    }
    return false;
}

void handleWeatherHistoryGet(HttpRequest& req, HttpResponse& res) {
    String range = getQueryStr(req.query, "range");
    int offset = getQueryInt(req.query, "offset", 0);
    int limit = getQueryInt(req.query, "limit", 40);
    if (offset < 0) offset = 0;
    if (limit < 1) limit = 1;
    if (limit > 40) limit = 40; // keep JSON page under 4 KB
    if (range != "7d") range = "24h";

    uint32_t windowSec = (range == "7d") ? (7UL * 24UL * 3600UL) : (24UL * 3600UL);
    time_t nowTs = time(nullptr);
    uint32_t fromTs = (nowTs > (time_t)windowSec) ? (uint32_t)(nowTs - (time_t)windowSec) : 0;

#if (ENABLE_AHT20_BMP280==1 && ENABLE_SENSOR_CONFIG_PAGE==1)
    const uint32_t endLimit = (nowTs > 0) ? (uint32_t)nowTs : 0xFFFFFFFFu;
    const SensorHistory& hist = sensorConfigManager.getHistory();
    const uint16_t ringCount = hist.getCount();
    const uint32_t ringOldest = (ringCount > 0) ? hist.oldestTimestamp() : 0;
    const uint32_t persistedEnd = (ringCount > 0 && ringOldest > 0) ? ringOldest : endLimit;
    const bool hasWindow = (nowTs > 1700000000);

    SpiRamJsonDocument doc(4096);
    doc["ok"] = true;
    doc["range"] = range;
    doc["offset"] = offset;
    doc["limit"] = limit;
    JsonArray arr = doc.createNestedArray("samples");
    int total = 0;
    int emitted = 0;
    auto emitRow = [&](uint32_t ts, double t, double h, double p) {
        if (fromTs != 0 && ts < fromTs) return;
        if (ts > endLimit) return;
        if (total >= offset && emitted < limit) {
            JsonObject o = arr.createNestedObject();
            o["ts"] = ts;
            o["temp_c"] = t;
            o["humidity_pct"] = h;
            o["pressure_hpa"] = p;
            emitted++;
        }
        total++;
    };

    if (hasWindow) {
        time_t cursor = (fromTs != 0) ? (time_t)fromTs : nowTs;
        struct tm dayTm;
        localtime_r(&cursor, &dayTm);
        for (int day = 0; day < 9; day++) {
            char dateId[12];
            snprintf(dateId, sizeof(dateId), "%02d-%02d-%04d",
                     dayTm.tm_mon + 1, dayTm.tm_mday, dayTm.tm_year + 1900);
            String path = chartHistorySensorPathForDate(String(dateId));
            ChartSensorJsonSet set;
            if (chartHistoryReadSensorJson(set, path, fromTs, persistedEnd, 0) && set.count > 0) {
                for (uint32_t i = 0; i < set.count; i++) {
                    double tsV = 0, tV = 0, hV = 0, pV = 0;
                    if (!weatherSeriesNth(set.timestamps, i, tsV)) continue;
                    if (!weatherSeriesNth(set.tempAvg, i, tV)) continue;
                    if (!weatherSeriesNth(set.humidity, i, hV)) continue;
                    if (!weatherSeriesNth(set.pressure, i, pV)) continue;
                    emitRow((uint32_t)tsV, tV, hV, pV);
                }
            }
            struct tm next = dayTm;
            next.tm_mday += 1;
            next.tm_hour = 12;
            next.tm_min = 0;
            next.tm_sec = 0;
            time_t nextNoon = mktime(&next);
            if (nextNoon <= 0) break;
            if (nextNoon > nowTs + 12 * 3600) break;
            dayTm = *localtime(&nextNoon);
        }
    }

    for (uint16_t i = 0; i < ringCount; i++) {
        const HistoryPoint& s = hist.getPoint(i);
        if (s.timestamp == 0) continue;
        if (ringCount > 0 && ringOldest > 0 && s.timestamp < ringOldest) continue;
        if (fromTs != 0 && s.timestamp < fromTs) continue;
        emitRow(s.timestamp, s.getTempAvg(), s.getHumidity(), s.getPressure());
    }

    doc["total"] = total;
    if (doc.overflowed()) {
        res.code = 500;
        res.sendJson(F("{\"ok\":false,\"msg\":\"history json overflow\"}"));
        return;
    }
    String body; serializeJson(doc, body); res.sendJson(body);
#else
    (void)fromTs;
    res.sendJson(F("{\"ok\":true,\"range\":\"24h\",\"offset\":0,\"limit\":0,\"total\":0,\"samples\":[]}"));
#endif
}

#if ENABLE_WIFI==1
void handleWeatherOutdoorGet(HttpRequest& req, HttpResponse& res) {
    static String s_cache;
    static uint32_t s_cacheMs = 0;
    static bool s_cached = false;
    uint32_t nowMs = (uint32_t)millis();

    // Optional coordinates from the page's location search keep the chosen
    // city locally and bypass the Wi-Fi IP geolocation / IP cache.
    bool customCoords = false;
    double reqLat = 0.0, reqLon = 0.0;
    {
        String latStr = getQueryStr(req.query, "lat");
        String lonStr = getQueryStr(req.query, "lon");
        if (latStr.length() > 0 && lonStr.length() > 0) {
            reqLat = strtod(latStr.c_str(), nullptr);
            reqLon = strtod(lonStr.c_str(), nullptr);
            if (reqLat >= -90.0 && reqLat <= 90.0 && reqLon >= -180.0 && reqLon <= 180.0) customCoords = true;
        }
    }

    if (!customCoords && s_cached && s_cache.length() > 0 && (uint32_t)(nowMs - s_cacheMs) < 600000u) {
        res.sendJson(s_cache);
        return;
    }
    if (WiFi.status() != WL_CONNECTED) {
        res.sendJson(F("{\"ok\":false,\"msg\":\"wifi offline\"}"));
        return;
    }
    Touch7GeoAuto geo;
    memset(&geo, 0, sizeof(geo));
    String ccStr;
    if (customCoords) {
        geo.lat = reqLat;
        geo.lon = reqLon;
    } else {
        String geoPayload;
        {
            HTTPClient http;
            http.setReuse(false);
            http.setTimeout(6000);
            if (!http.begin("http://ip-api.com/json/?fields=status,message,city,country,countryCode,lat,lon")) {
                res.sendJson(F("{\"ok\":false,\"msg\":\"geo unavailable\"}")); return;
            }
            int code = http.GET();
            if (code != HTTP_CODE_OK) { http.end(); res.sendJson(F("{\"ok\":false,\"msg\":\"geo unavailable\"}")); return; }
            geoPayload = http.getString();
            http.end();
        }
        if (!touch7GeoParseAuto(geoPayload.c_str(), &geo)) {
            res.sendJson(F("{\"ok\":false,\"msg\":\"geo invalid\"}")); return;
        }
        ccStr = "PT";
        int p = geoPayload.indexOf("\"countryCode\":\"");
        if (p >= 0) {
            int st = p + 15;
            if (st + 2 <= (int)geoPayload.length()) ccStr = geoPayload.substring(st, st + 2);
        }
    }
    char coord[64];
    snprintf(coord, sizeof(coord), "?latitude=%.4f&longitude=%.4f", geo.lat, geo.lon);
    String url = String("https://api.open-meteo.com/v1/forecast") + String(coord) +
        String("&current=temperature_2m,relative_humidity_2m,surface_pressure,weather_code,is_day,apparent_temperature,wind_speed_10m"
               "&daily=weather_code,temperature_2m_max,temperature_2m_min,sunrise,sunset"
               "&timezone=auto&forecast_days=6");
    String payload;
    {
        WiFiClientSecure cli;
        cli.setInsecure();
        cli.setTimeout(7000);
        HTTPClient http;
        http.setReuse(false);
        http.setTimeout(8000);
        if (!http.begin(cli, url)) { res.sendJson(F("{\"ok\":false,\"msg\":\"forecast unavailable\"}")); return; }
        int code = http.GET();
        if (code != HTTP_CODE_OK) { http.end(); res.sendJson(F("{\"ok\":false,\"msg\":\"forecast unavailable\"}")); return; }
        payload = http.getString();
        http.end();
    }
    SpiRamJsonDocument fx(4096);
    if (deserializeJson(fx, payload) || fx["current"].isNull() || fx["daily"].isNull()) {
        res.sendJson(F("{\"ok\":false,\"msg\":\"forecast invalid\"}")); return;
    }
    SpiRamJsonDocument out(4096);
    out["ok"] = true;
    out["custom"] = customCoords;
    {
        JsonObject loc = out.createNestedObject("location");
        loc["city"] = geo.city;
        loc["country"] = geo.country;
        loc["country_code"] = ccStr;
        loc["lat"] = geo.lat;
        loc["lon"] = geo.lon;
    }
    {
        JsonObject cur = out.createNestedObject("current");
        cur["temp_c"] = (float)(fx["current"]["temperature_2m"] | 0.0);
        cur["humidity_pct"] = (float)(fx["current"]["relative_humidity_2m"] | 0.0);
        cur["pressure_hpa"] = (float)(fx["current"]["surface_pressure"] | 0.0);
        cur["weather_code"] = (int)(fx["current"]["weather_code"] | 3);
        cur["is_day"] = ((int)(fx["current"]["is_day"] | 1)) != 0;
        cur["feels_c"] = (float)(fx["current"]["apparent_temperature"] | 0.0);
        cur["wind_kmh"] = (float)(fx["current"]["wind_speed_10m"] | 0.0);
        cur["sunrise"] = (const char*)(fx["daily"]["sunrise"][0] | "--:--");
        cur["sunset"] = (const char*)(fx["daily"]["sunset"][0] | "--:--");
    }
    {
        JsonArray days = out.createNestedArray("daily");
        JsonArray dtime = fx["daily"]["time"];
        JsonArray dcode = fx["daily"]["weather_code"];
        JsonArray dmax = fx["daily"]["temperature_2m_max"];
        JsonArray dmin = fx["daily"]["temperature_2m_min"];
        int n = (int)dtime.size();
        if (n > 6) n = 6;
        for (int i = 0; i < n; i++) {
            JsonObject d = days.createNestedObject();
            d["date"] = (const char*)(dtime[i] | "");
            d["weather_code"] = (int)(dcode[i] | 3);
            d["max_c"] = (float)(dmax[i] | 0.0);
            d["min_c"] = (float)(dmin[i] | 0.0);
        }
    }
    if (out.overflowed()) {
        res.code = 500; res.sendJson(F("{\"ok\":false,\"msg\":\"forecast too large\"}")); return;
    }
    if (customCoords) {
        String body; serializeJson(out, body); res.sendJson(body); return;
    }
    serializeJson(out, s_cache);
    s_cacheMs = nowMs; s_cached = true;
    res.sendJson(s_cache);
}

void handleWeatherGeocodePost(HttpRequest& req, HttpResponse& res) {
    if (WiFi.status() != WL_CONNECTED) {
        res.sendJson(F("{\"ok\":false,\"msg\":\"wifi offline\"}"));
        return;
    }
    SpiRamJsonDocument in(512);
    if (deserializeJson(in, req.body) != DeserializationError::Ok) {
        res.sendJson(F("{\"ok\":false,\"msg\":\"invalid request\"}")); return;
    }
    const char* raw = in["q"] | "";
    String q(raw);
    q.trim();
    if (q.length() < 2 || q.length() > 64) {
        res.sendJson(F("{\"ok\":false,\"msg\":\"type a city name\"}")); return;
    }
    char enc[220];
    touch7GeoUrlEncode(q.c_str(), enc, sizeof(enc));
    String url = String("https://geocoding-api.open-meteo.com/v1/search?name=") + enc +
                 "&count=5&language=en&format=json";
    String payload;
    {
        WiFiClientSecure cli;
        cli.setInsecure();
        cli.setTimeout(7000);
        HTTPClient http;
        http.setReuse(false);
        http.setTimeout(8000);
        if (!http.begin(cli, url)) {
            res.sendJson(F("{\"ok\":false,\"msg\":\"search unavailable\"}")); return;
        }
        int code = http.GET();
        if (code != HTTP_CODE_OK) {
            http.end();
            res.sendJson(F("{\"ok\":false,\"msg\":\"search unavailable\"}")); return;
        }
        payload = http.getString();
        http.end();
    }
    SpiRamJsonDocument src(8192);
    if (deserializeJson(src, payload) || !src["results"].is<JsonArray>()) {
        res.sendJson(F("{\"ok\":false,\"msg\":\"search invalid\"}")); return;
    }
    SpiRamJsonDocument out(4096);
    out["ok"] = true;
    JsonArray results = out.createNestedArray("results");
    int n = 0;
    for (JsonObject o : src["results"].as<JsonArray>()) {
        if (n >= 5) break;
        JsonObject r = results.createNestedObject();
        r["name"] = (const char*)(o["name"] | "");
        r["country"] = (const char*)(o["country"] | "");
        r["country_code"] = (const char*)(o["country_code"] | "");
        r["admin1"] = (const char*)(o["admin1"] | "");
        r["lat"] = (double)(o["latitude"] | 0.0);
        r["lon"] = (double)(o["longitude"] | 0.0);
        n++;
    }
    if (out.overflowed()) {
        res.code = 500; res.sendJson(F("{\"ok\":false,\"msg\":\"search too large\"}")); return;
    }
    String body; serializeJson(out, body); res.sendJson(body);
}
#else
void handleWeatherOutdoorGet(HttpRequest& req, HttpResponse& res) {
    (void)req;
    res.sendJson(F("{\"ok\":false,\"msg\":\"wifi disabled\"}"));
}
void handleWeatherGeocodePost(HttpRequest& req, HttpResponse& res) {
    (void)req;
    res.sendJson(F("{\"ok\":false,\"msg\":\"wifi disabled\"}"));
}
#endif

#endif // ENABLE_WEATHER_STATION
