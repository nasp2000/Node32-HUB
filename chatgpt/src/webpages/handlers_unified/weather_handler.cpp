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
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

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

    // Trends from history ring (compare latest vs ~1h ago sample when available).
    WeatherStation::Trend tTrend = WeatherStation::kTrendSteady;
    WeatherStation::Trend pTrend = WeatherStation::kTrendSteady;
    bool haveTrend = false;
#if (ENABLE_AHT20_BMP280==1 && ENABLE_SENSOR_CONFIG_PAGE==1)
    {
        const SensorHistory& hist = sensorConfigManager.getHistory();
        uint16_t n = hist.getCount();
        if (n >= 2) {
            // oldest/newest by timestamp scan
            uint32_t newestTs = 0; uint32_t oldestTs = 0xFFFFFFFFu;
            int16_t newestT=0, oldestT=0, newestP=0, oldestP=0;
            bool gotNew=false, gotOld=false;
            for (uint16_t i = 0; i < n; i++) {
                const HistoryPoint& s = hist.getPoint(i);
                if (s.timestamp == 0) continue;
                int16_t sT = s.temp_avg_x10;
                int16_t sP = (int16_t)(s.pressure * 10);
                if (!gotNew || s.timestamp >= newestTs) { newestTs = s.timestamp; newestT = sT; newestP = sP; gotNew=true; }
                if (!gotOld || s.timestamp <= oldestTs) { oldestTs = s.timestamp; oldestT = sT; oldestP = sP; gotOld=true; }
            }
            if (gotNew && gotOld && newestTs > oldestTs) {
                tTrend = WeatherStation::trendFromDelta((int16_t)(newestT - oldestT), 5);   // 0.5C
                pTrend = WeatherStation::trendFromDelta((int16_t)(newestP - oldestP), 5);   // 0.5 hPa
                haveTrend = true;
            }
        }
    }
#endif
    doc["trends"]["temperature"] = WeatherStation::trendLabel(tTrend);
    doc["trends"]["pressure"] = WeatherStation::trendLabel(pTrend);
    doc["trends"]["valid"] = haveTrend;

    String body; serializeJson(doc, body); res.sendJson(body);
}

void handleWeatherHistoryGet(HttpRequest& req, HttpResponse& res) {
    String range = getQueryStr(req.query, "range");
    String format = getQueryStr(req.query, "format");
    int offset = getQueryInt(req.query, "offset", 0);
    int limit = getQueryInt(req.query, "limit", 60);
    if (offset < 0) offset = 0;
    if (limit < 1) limit = 1;
    if (limit > 120) limit = 120;
    if (range != "7d") range = "24h";

    uint32_t windowSec = (range == "7d") ? (7UL * 24UL * 3600UL) : (24UL * 3600UL);
    time_t nowTs = time(nullptr);
    uint32_t fromTs = (nowTs > (time_t)windowSec) ? (uint32_t)(nowTs - (time_t)windowSec) : 0;

#if (ENABLE_AHT20_BMP280==1 && ENABLE_SENSOR_CONFIG_PAGE==1)
    // Collect window via merged stream into a buffer, then paginate.
    // Use existing streamMergedWindow/streamHistoryJSON to get real rows.
    // Simpler: walk history ring (real, in-memory) and also report source info.
    const SensorHistory& hist = sensorConfigManager.getHistory();
    uint16_t n = hist.getCount();
    // Build list of matching samples (indices) by scanning ring.
    // Cap to keep <4KB: max 60 rows JSON, 120 CSV.
    struct Row { uint32_t ts; float t; float h; float p; };
    // We can't allocate big arrays on stack; use small static-ish cap.
    const int kMaxRows = 120;
    Row* rows = (Row*)malloc(sizeof(Row) * kMaxRows);
    if (!rows) { res.code = 503; res.sendJson(F("{\"ok\":false,\"msg\":\"oom\"}")); return; }
    int count = 0;
    for (uint16_t i = 0; i < n && count < kMaxRows; i++) {
        const HistoryPoint& s = hist.getPoint(i);
        if (s.timestamp == 0) continue;
        if (fromTs != 0 && s.timestamp < fromTs) continue;
        rows[count].ts = s.timestamp;
        rows[count].t = s.getTempAvg();
        rows[count].h = s.getHumidity();
        rows[count].p = s.getPressure();
        count++;
    }
    // sort by ts asc (small n)
    for (int i = 0; i < count; i++) {
        for (int j = i + 1; j < count; j++) {
            if (rows[j].ts < rows[i].ts) { Row tmp = rows[i]; rows[i] = rows[j]; rows[j] = tmp; }
        }
    }

    if (format == "csv") {
        String out;
        out.reserve(128 + (size_t)limit * 48);
        out += "ts,temp_c,humidity_pct,pressure_hpa\n";
        int end = offset + limit; if (end > count) end = count;
        for (int i = offset; i < end; i++) {
            char line[96];
            snprintf(line, sizeof(line), "%lu,%.2f,%.2f,%.2f\n", (unsigned long)rows[i].ts, rows[i].t, rows[i].h, rows[i].p);
            out += line;
        }
        free(rows);
        res.contentType = "text/csv";
        res.body = out;
        res.code = 200;
        return;
    }

    SpiRamJsonDocument doc(4096);
    doc["ok"] = true;
    doc["range"] = range;
    doc["offset"] = offset;
    doc["limit"] = limit;
    doc["total"] = count;
    JsonArray arr = doc.createNestedArray("samples");
    int end = offset + limit; if (end > count) end = count;
    for (int i = offset; i < end; i++) {
        JsonObject o = arr.createNestedObject();
        o["ts"] = rows[i].ts;
        o["temp_c"] = rows[i].t;
        o["humidity_pct"] = rows[i].h;
        o["pressure_hpa"] = rows[i].p;
    }
    free(rows);
    String body; serializeJson(doc, body); res.sendJson(body);
#else
    (void)fromTs;
    if (format == "csv") {
        res.contentType = "text/csv";
        res.body = "ts,temp_c,humidity_pct,pressure_hpa\n";
        res.code = 200;
        return;
    }
    res.sendJson(F("{\"ok\":true,\"range\":\"24h\",\"offset\":0,\"limit\":0,\"total\":0,\"samples\":[]}"));
#endif
}

#endif // ENABLE_WEATHER_STATION
