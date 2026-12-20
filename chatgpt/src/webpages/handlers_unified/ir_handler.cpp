#include "../../feature_flags.h"
#if ENABLE_IR_CLIMATE==1
// ir_handler.cpp — /api/ir/* handlers (status/config/send/learn/schedule).
// JSON responses < 4KB. Config writes are atomic via IrConfigStore.

#include "ir_handler.h"
#include "../../ir_ac_profiles.h"
#include "../../ir_config.h"
#include "../../ir_learning.h"
#include "../../ir_schedule.h"
#include "../../ir_rx.h"
#include "../../ir_tx.h"
#include "../../ir_runtime.h"
#include "../../ir_smartir.h"
#include "../../ir_log_sink.h"
#include <time.h>
#include "../../languages/lang_active.h"
#include "../../sensors/sensor_aht20_bmp280.h"
#include <ArduinoJson.h>
#if ENABLE_WIFI==1
#include <WiFi.h>
#include <HTTPClient.h>
#include <WiFiClientSecure.h>
#endif
#include "../../psram_helpers.h"
#include <LittleFS.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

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

static bool g_irLearning = false;

static bool irReadFile(const char* path, std::string& out, void* ctx) {
    (void)ctx;
    File f = LittleFS.open(path, "r");
    if (!f) return false;
    out.clear();
    while (f.available()) {
        int c = f.read();
        if (c < 0) break;
        out.push_back((char)c);
        if (out.size() > 8192) { f.close(); return false; }
    }
    f.close();
    return true;
}

static bool irWriteFile(const char* path, const char* data, size_t len, void* ctx) {
    (void)ctx;
    File f = LittleFS.open(path, "w");
    if (!f) return false;
    size_t w = f.write((const uint8_t*)data, len);
    f.close();
    return w == len;
}

static bool irRenameFile(const char* from, const char* to, void* ctx) {
    (void)ctx;
    if (LittleFS.exists(to)) LittleFS.remove(to);
    return LittleFS.rename(from, to);
}

static IrConfigStore::FileBackend irBackend() {
    IrConfigStore::FileBackend fb;
    fb.readFile = irReadFile;
    fb.writeFile = irWriteFile;
    fb.renameFile = irRenameFile;
    fb.ctx = nullptr;
    return fb;
}

static bool loadIrConfig(IrConfigStore::IrConfig& cfg) {
    IrConfigStore::setDefaults(cfg);
    IrConfigStore::FileBackend fb = irBackend();
    // Missing file -> defaults (not an error for status).
    std::string data;
    if (!fb.readFile(IR_CONFIG_DEFAULT_PATH, data, fb.ctx)) return true;
    return IrConfigStore::fromJson(data.c_str(), data.size(), cfg);
}

// IrConfig is ~18 KB. AsyncTCP task stack is only 14 KB, so web handlers must
// never put it on the stack; keep it in PSRAM (fallback heap) per request.
class IrCfgHolder {
    IrConfigStore::IrConfig* p_;
public:
    IrCfgHolder() : p_(nullptr) {
        if (psramFound()) p_ = (IrConfigStore::IrConfig*)ps_malloc(sizeof(IrConfigStore::IrConfig));
        if (!p_) p_ = (IrConfigStore::IrConfig*)malloc(sizeof(IrConfigStore::IrConfig));
    }
    ~IrCfgHolder() { free(p_); }
    bool ok() const { return p_ != nullptr; }
    IrConfigStore::IrConfig& get() { return *p_; }
};

static void sendBadRequest(HttpResponse& res, const char* msg) {
    res.code = 400;
    String body = String(F("{\"ok\":false,\"msg\":\"")) + msg + F("\"}");
    res.sendJson(body);
}

static const char* modeName(uint8_t mode) {
    switch (mode) {
        case IrAc::kModeCool: return "cool";
        case IrAc::kModeHeat: return "heat";
        case IrAc::kModeAuto: return "auto";
        case IrAc::kModeDry:  return "dry";
        case IrAc::kModeFan:  return "fan";
        default: return "unknown";
    }
}

static bool parseMode(const char* s, uint8_t& out) {
    if (!s) return false;
    if (!strcmp(s, "cool")) { out = IrAc::kModeCool; return true; }
    if (!strcmp(s, "heat")) { out = IrAc::kModeHeat; return true; }
    if (!strcmp(s, "auto")) { out = IrAc::kModeAuto; return true; }
    if (!strcmp(s, "dry"))  { out = IrAc::kModeDry;  return true; }
    if (!strcmp(s, "fan"))  { out = IrAc::kModeFan;  return true; }
    return false;
}

static const char* fanName(uint8_t fan) {
    switch (fan) {
        case IrAc::kFanAuto: return "auto";
        case IrAc::kFanLow:  return "low";
        case IrAc::kFanMed:  return "med";
        case IrAc::kFanHigh: return "high";
        default: return "unknown";
    }
}

static bool parseFan(const char* s, uint8_t& out) {
    if (!s) return false;
    if (!strcmp(s, "auto")) { out = IrAc::kFanAuto; return true; }
    if (!strcmp(s, "low"))  { out = IrAc::kFanLow;  return true; }
    if (!strcmp(s, "med"))  { out = IrAc::kFanMed;  return true; }
    if (!strcmp(s, "high")) { out = IrAc::kFanHigh; return true; }
    return false;
}

static void stateToJson(JsonObject obj, const IrAc::State& s) {
    obj["power"] = s.power;
    obj["mode"] = modeName(s.mode);
    obj["temp_c"] = s.tempC;
    obj["fan"] = fanName(s.fan);
    obj["swing"] = s.swing;
}

static bool stateFromJson(JsonVariantConst v, IrAc::State& out, String& err) {
    if (!v.is<JsonObjectConst>()) { err = "state object required"; return false; }
    JsonObjectConst o = v.as<JsonObjectConst>();
    IrAc::State s = out;
    if (o["power"].is<bool>()) s.power = o["power"].as<bool>();
    if (o["temp_c"].is<int>()) s.tempC = (uint8_t)o["temp_c"].as<int>();
    if (o["swing"].is<bool>()) s.swing = o["swing"].as<bool>();
    if (o["mode"].is<const char*>()) {
        uint8_t m; if (!parseMode(o["mode"].as<const char*>(), m)) { err = "invalid mode"; return false; }
        s.mode = m;
    }
    if (o["fan"].is<const char*>()) {
        uint8_t f; if (!parseFan(o["fan"].as<const char*>(), f)) { err = "invalid fan"; return false; }
        s.fan = f;
    }
    if (!IrAc::validState(s)) { err = "invalid state range"; return false; }
    out = s;
    return true;
}

static void appendStateJson(JsonObject dst, const IrAc::State& st) {
    dst["power"] = st.power;
    dst["mode"] = (unsigned)st.mode;
    dst["tempC"] = (unsigned)st.tempC;
    dst["fan"] = (unsigned)st.fan;
    dst["swing"] = st.swing;
}

static bool irNowLocalTime(IrSchedule::DateTime& out) {
    time_t nowTs = time(nullptr);
    struct tm tmNow;
    if (nowTs <= 1700000000 || localtime_r(&nowTs, &tmNow) == nullptr) return false;
    int year = tmNow.tm_year + 1900;
    if (year < 2000 || year > 2099) return false;
    out.date = {(int16_t)year, (uint8_t)(tmNow.tm_mon + 1), (uint8_t)tmNow.tm_mday};
    out.time = {(uint8_t)tmNow.tm_hour, (uint8_t)tmNow.tm_min};
    return true;
}

void handleIrStatusGet(HttpRequest& req, HttpResponse& res) {
    (void)req;
    IrCfgHolder cfgHold;
    if (!cfgHold.ok()) { res.code = 500; res.sendJson(F("{\"ok\":false,\"msg\":\"out of memory\"}")); return; }
    IrConfigStore::IrConfig& cfg = cfgHold.get();
    if (!loadIrConfig(cfg)) { sendBadRequest(res, "config read failed"); return; }

    SpiRamJsonDocument doc(3072);
    doc["ok"] = true;
    doc["enabled"] = (ENABLE_IR_CLIMATE == 1);

    // Sensors (best-effort; AHT20+BMP280 may be absent)
    JsonObject sensors = doc.createNestedObject("sensors");
    sensors["available"] = environmentalSensor.isAnyAvailable();
    float t=0, h=0, p=0, tp=0;
    bool hasAht = environmentalSensor.readTemperatureHumidity(t, h);
    bool hasBmp = environmentalSensor.readPressure(tp, p);
    if (hasAht) { sensors["temp_c"] = t; sensors["humidity_pct"] = h; }
    if (hasBmp) { sensors["pressure_hpa"] = p; if (!hasAht) sensors["temp_c"] = tp; }
    if (!hasAht && !hasBmp) {
        SensorReading r = environmentalSensor.getLastReading();
        if (r.valid) {
            sensors["temp_c"] = r.temperature_aht20;
            sensors["humidity_pct"] = r.humidity;
            sensors["pressure_hpa"] = r.pressure;
            sensors["available"] = true;
        }
    }

    JsonObject ir = doc.createNestedObject("ir");
    ir["tx_pin"] = IR_TX_PIN;
    ir["rx_pin"] = IR_RX_PIN;
    ir["learning"] = g_irLearning;
    ir["capture_count"] = (uint32_t)IrRx::capture().count;

    JsonObject active = doc.createNestedObject("active");
    active["brand"] = "haier"; // default active profile
    stateToJson(active.createNestedObject("state"), cfg.haier);

    JsonObject profiles = doc.createNestedObject("profiles");
    profiles["haier_enabled"] = cfg.haierEnabled;
    profiles["bekko_enabled"] = cfg.bekkoEnabled;
    stateToJson(profiles.createNestedObject("haier"), cfg.haier);
    stateToJson(profiles.createNestedObject("bekko"), cfg.bekko);

    doc["next_event"] = nullptr;
    if (cfg.schedule.enabled) {
        IrSchedule::DateTime nowLocal;
        if (irNowLocalTime(nowLocal)) {
            IrSchedule::NextResult nr = IrSchedule::nextTransitions(cfg.schedule, nowLocal, 1);
            if (nr.count > 0) {
                const IrSchedule::Transition& t = nr.next[0];
                JsonObject ev = doc.createNestedObject("next_event");
                char atBuf[24];
                snprintf(atBuf, sizeof(atBuf), "%04d-%02d-%02dT%02d:%02d",
                         (int)t.atLocal.date.year, (unsigned)t.atLocal.date.month, (unsigned)t.atLocal.date.day,
                         (unsigned)t.atLocal.time.hour, (unsigned)t.atLocal.time.minute);
                ev["at"] = atBuf;
                ev["reason"] = t.reason;
                ev["hasAction"] = t.hasAction;
                char labelBuf[96];
                if (t.hasAction) {
                    ev["brand"] = IrAc::brandName((IrAc::Brand)t.action.brand);
                    JsonObject st = ev.createNestedObject("state");
                    appendStateJson(st, t.action.state);
                    snprintf(labelBuf, sizeof(labelBuf), "%04d-%02d-%02d %02d:%02d %s %s %u C",
                             (int)t.atLocal.date.year, (unsigned)t.atLocal.date.month, (unsigned)t.atLocal.date.day,
                             (unsigned)t.atLocal.time.hour, (unsigned)t.atLocal.time.minute,
                             t.action.state.power ? "ON" : "OFF",
                             IrAc::brandName((IrAc::Brand)t.action.brand),
                             (unsigned)t.action.state.tempC);
                } else {
                    snprintf(labelBuf, sizeof(labelBuf), "%04d-%02d-%02d %02d:%02d OFF",
                             (int)t.atLocal.date.year, (unsigned)t.atLocal.date.month, (unsigned)t.atLocal.date.day,
                             (unsigned)t.atLocal.time.hour, (unsigned)t.atLocal.time.minute);
                }
                ev["label"] = labelBuf;
            }
        }
    }
    {
        uint32_t remS = 0;
        IrAc::State ovrSt;
        bool ovrActive = irRuntimeOverrideActive(&remS, &ovrSt);
        JsonObject ovr = doc.createNestedObject("override");
        ovr["active"] = ovrActive;
        ovr["remaining_s"] = remS;
        if (ovrActive) {
            JsonObject ost = ovr.createNestedObject("state");
            stateToJson(ost, ovrSt);
        }
    }
    {
        JsonObject ctl = doc.createNestedObject("control");
        ctl["enabled"] = cfg.controlEnabled;
        ctl["activeProfile"] = (unsigned)cfg.activeProfile;
    }
    doc["learned_count"] = (uint32_t)cfg.learned.count;

    String out;
    serializeJson(doc, out);
    res.sendJson(out);
}

void handleIrConfigGet(HttpRequest& req, HttpResponse& res) {
    (void)req;
    IrCfgHolder cfgHold;
    if (!cfgHold.ok()) { res.code = 500; res.sendJson(F("{\"ok\":false,\"msg\":\"out of memory\"}")); return; }
    IrConfigStore::IrConfig& cfg = cfgHold.get();
    if (!loadIrConfig(cfg)) { sendBadRequest(res, "config read failed"); return; }
    // Large schedules + profiles + learned entries can exceed 4 KB; the PSRAM
    // pool covers the max schema so the response is never silently truncated.
    SpiRamJsonDocument doc(8192);
    doc["ok"] = true;
    doc["haier_enabled"] = cfg.haierEnabled;
    doc["bekko_enabled"] = cfg.bekkoEnabled;
    stateToJson(doc.createNestedObject("haier"), cfg.haier);
    stateToJson(doc.createNestedObject("bekko"), cfg.bekko);
    {
        JsonObject ctl = doc.createNestedObject("control");
        ctl["enabled"] = cfg.controlEnabled;
        ctl["activeProfile"] = (unsigned)cfg.activeProfile;
        JsonArray profs = doc.createNestedArray("profiles");
        for (uint8_t i = 0; i < IrConfigStore::kProfileCount; i++) {
            const IrControl::Profile& p = cfg.profiles[i];
            JsonObject po = profs.createNestedObject();
            po["mode"] = (unsigned)p.mode;
            po["targetDeci"] = (int)p.targetDeci;
            po["hystDeci"] = (int)p.hystDeci;
            po["minOnS"] = (unsigned long)p.minOnS;
            po["minOffS"] = (unsigned long)p.minOffS;
            po["fan"] = (unsigned)p.fan;
            po["swing"] = p.swing;
        }
    }
    {
        JsonObject sc = doc.createNestedObject("schedule");
        sc["enabled"] = cfg.schedule.enabled;
        sc["holidayAsSunday"] = cfg.schedule.holidayAsSunday;
        auto stToDoc = [](JsonObject dst, const IrAc::State& st) {
            dst["power"] = st.power;
            dst["mode"] = (unsigned)st.mode;
            dst["tempC"] = (unsigned)st.tempC;
            dst["fan"] = (unsigned)st.fan;
            dst["swing"] = st.swing;
        };
        auto tmToDoc = [](JsonObject dst, const IrSchedule::TimeHM& t) {
            dst["hour"] = (unsigned)t.hour; dst["minute"] = (unsigned)t.minute;
        };
        auto dateToDoc = [](JsonObject dst, const IrSchedule::Date& d) {
            dst["year"] = (int)d.year; dst["month"] = (unsigned)d.month; dst["day"] = (unsigned)d.day;
        };
        auto dtToDoc = [&](JsonObject dst, const IrSchedule::DateTime& dt) {
            JsonObject dd = dst.createNestedObject("date"); dateToDoc(dd, dt.date);
            JsonObject tt = dst.createNestedObject("time"); tmToDoc(tt, dt.time);
        };
        auto actToDoc = [&](JsonObject dst, const IrSchedule::Action& a) {
            dst["brand"] = (unsigned)a.brand;
            stToDoc(dst.createNestedObject("state"), a.state);
        };
        JsonArray municipal = sc.createNestedArray("municipalHolidays");
        {
            size_t mn = cfg.schedule.municipalCount;
            if (mn > IrSchedule::kMaxMunicipal) mn = IrSchedule::kMaxMunicipal;
            for (size_t i = 0; i < mn; i++) {
                JsonObject o = municipal.createNestedObject();
                dateToDoc(o, cfg.schedule.municipal[i]);
            }
        }
        JsonArray weekly = sc.createNestedArray("weekly");
        for (size_t i = 0; i < IrSchedule::kMaxWeekly; i++) {
            const IrSchedule::WeeklyRule& r = cfg.schedule.weekly[i];
            if (!r.used) continue;
            JsonObject o = weekly.createNestedObject();
            o["enabled"] = r.enabled; o["daysMask"] = (unsigned)r.daysMask;
            tmToDoc(o.createNestedObject("start"), r.start);
            tmToDoc(o.createNestedObject("end"), r.end);
            actToDoc(o.createNestedObject("action"), r.action);
        }
        JsonArray ex = sc.createNestedArray("exceptions");
        for (size_t i = 0; i < IrSchedule::kMaxExceptions; i++) {
            const IrSchedule::DateException& e = cfg.schedule.exceptions[i];
            if (!e.used) continue;
            JsonObject o = ex.createNestedObject();
            o["enabled"] = e.enabled; o["allDay"] = e.allDay;
            dateToDoc(o.createNestedObject("date"), e.date);
            tmToDoc(o.createNestedObject("start"), e.start);
            tmToDoc(o.createNestedObject("end"), e.end);
            actToDoc(o.createNestedObject("action"), e.action);
        }
        JsonArray vac = sc.createNestedArray("vacations");
        for (size_t i = 0; i < IrSchedule::kMaxVacations; i++) {
            const IrSchedule::Vacation& v = cfg.schedule.vacations[i];
            if (!v.used) continue;
            JsonObject o = vac.createNestedObject();
            o["enabled"] = v.enabled;
            dateToDoc(o.createNestedObject("startDate"), v.startDate);
            dateToDoc(o.createNestedObject("endDate"), v.endDate);
            actToDoc(o.createNestedObject("action"), v.action);
        }
        JsonArray tmp = sc.createNestedArray("temporary");
        for (size_t i = 0; i < IrSchedule::kMaxTemporary; i++) {
            const IrSchedule::TemporaryProgram& t = cfg.schedule.temporary[i];
            if (!t.used) continue;
            JsonObject o = tmp.createNestedObject();
            o["enabled"] = t.enabled;
            dtToDoc(o.createNestedObject("start"), t.start);
            dtToDoc(o.createNestedObject("end"), t.end);
            actToDoc(o.createNestedObject("action"), t.action);
        }
    }
    JsonArray arr = doc.createNestedArray("learned");
    for (size_t i = 0; i < IrLearning::kMaxCommands; i++) {
        const IrLearning::Command& cmd = cfg.learned.items[i];
        if (!cmd.used) continue;
        JsonObject o = arr.createNestedObject();
        o["name"] = cmd.name;
        o["button"] = cmd.button;
        o["count"] = cmd.count;
    }
    if (doc.overflowed()) {
        res.code = 500;
        res.sendJson(F("{\"ok\":false,\"msg\":\"config too large\"}"));
        return;
    }
    String out; serializeJson(doc, out); res.sendJson(out);
}

void handleIrConfigPost(HttpRequest& req, HttpResponse& res) {
    SpiRamJsonDocument doc(8192);
    DeserializationError err = deserializeJson(doc, req.body);
    if (err) { sendBadRequest(res, "invalid json"); return; }
    IrCfgHolder cfgHold;
    if (!cfgHold.ok()) { res.code = 500; res.sendJson(F("{\"ok\":false,\"msg\":\"out of memory\"}")); return; }
    IrConfigStore::IrConfig& cfg = cfgHold.get();
    if (!loadIrConfig(cfg)) { sendBadRequest(res, "config read failed"); return; }

    if (doc["haier_enabled"].is<bool>()) cfg.haierEnabled = doc["haier_enabled"].as<bool>();
    if (doc["bekko_enabled"].is<bool>()) cfg.bekkoEnabled = doc["bekko_enabled"].as<bool>();
    String serr;
    if (doc["haier"].is<JsonObjectConst>()) {
        if (!stateFromJson(doc["haier"], cfg.haier, serr)) { sendBadRequest(res, serr.c_str()); return; }
    }
    if (doc["bekko"].is<JsonObjectConst>()) {
        if (!stateFromJson(doc["bekko"], cfg.bekko, serr)) { sendBadRequest(res, serr.c_str()); return; }
    }
    if (doc["schedule"].is<JsonObjectConst>()) {
        String schedStr;
        serializeJson(doc["schedule"], schedStr);
        if (!IrConfigStore::parseScheduleJson(schedStr.c_str(), schedStr.length(), cfg.schedule)) {
            sendBadRequest(res, "invalid schedule");
            return;
        }
    }
    if (doc["control"].is<JsonObjectConst>() || doc["profiles"].is<JsonArrayConst>()) {
        String ctrlStr;
        serializeJson(doc, ctrlStr);
        if (!IrConfigStore::parseControlJson(ctrlStr.c_str(), ctrlStr.length(), cfg)) {
            sendBadRequest(res, "invalid control");
            return;
        }
    }
    // Learned commands are managed via /learn/save; ignore here.

    if (!IrConfigStore::saveAtomic(IR_CONFIG_DEFAULT_PATH, cfg, irBackend())) {
        res.code = 500;
        res.sendJson(F("{\"ok\":false,\"msg\":\"save failed\"}"));
        return;
    }
    irRuntimeReloadConfig();
    res.sendJson(F("{\"ok\":true}"));
}

void handleIrAcSendPost(HttpRequest& req, HttpResponse& res) {
    SpiRamJsonDocument doc(1024);
    if (deserializeJson(doc, req.body)) { sendBadRequest(res, "invalid json"); return; }
    const char* brandStr = doc["brand"] | "haier";
    IrAc::Brand brand;
    if (!IrAc::brandFromName(brandStr, brand)) { sendBadRequest(res, "invalid brand"); return; }
    IrCfgHolder cfgHold;
    if (!cfgHold.ok()) { res.code = 500; res.sendJson(F("{\"ok\":false,\"msg\":\"out of memory\"}")); return; }
    IrConfigStore::IrConfig& cfg = cfgHold.get();
    loadIrConfig(cfg);
    IrAc::State st = (brand == IrAc::kBrandBeko) ? cfg.bekko : cfg.haier;
    String serr;
    if (doc["state"].is<JsonObjectConst>()) {
        if (!stateFromJson(doc["state"], st, serr)) { sendBadRequest(res, serr.c_str()); return; }
    } else {
        // allow flat fields
        JsonVariantConst root = doc.as<JsonVariantConst>();
        if (!stateFromJson(root, st, serr)) { sendBadRequest(res, serr.c_str()); return; }
    }
    uint16_t timings[IrAc::kAcTimingsCount];
    size_t n = IrAc::encodeState(brand, st, timings, IrAc::kAcTimingsCount);
    if (n == 0) { sendBadRequest(res, "encode failed"); return; }
    bool sent = IrTx::sendRaw(timings, n);
    // Persist last state for the brand (atomic) so status reflects it.
    if (brand == IrAc::kBrandBeko) cfg.bekko = st; else cfg.haier = st;
    IrConfigStore::saveAtomic(IR_CONFIG_DEFAULT_PATH, cfg, irBackend());
    irRuntimeNoteAction(st, sent);
    SpiRamJsonDocument out(256);
    out["ok"] = sent;
    out["brand"] = IrAc::brandName(brand);
    out["timings"] = (uint32_t)n;
    if (!sent) out["msg"] = "tx not available";
    String body; serializeJson(out, body);
    if (!sent) res.code = 503;
    res.sendJson(body);
}

void handleIrOverridePost(HttpRequest& req, HttpResponse& res) {
    SpiRamJsonDocument doc(512);
    if (deserializeJson(doc, req.body)) { sendBadRequest(res, "invalid json"); return; }
    const char* brandStr = doc["brand"] | "haier";
    IrAc::Brand brand;
    if (!IrAc::brandFromName(brandStr, brand)) { sendBadRequest(res, "invalid brand"); return; }
    IrCfgHolder cfgHold;
    if (!cfgHold.ok()) { res.code = 500; res.sendJson(F("{\"ok\":false,\"msg\":\"out of memory\"}")); return; }
    IrConfigStore::IrConfig& cfg = cfgHold.get();
    if (!loadIrConfig(cfg)) { sendBadRequest(res, "config read failed"); return; }
    IrAc::State st = (brand == IrAc::kBrandBeko) ? cfg.bekko : cfg.haier;
    String serr;
    if (doc["state"].is<JsonObjectConst>()) {
        if (!stateFromJson(doc["state"], st, serr)) { sendBadRequest(res, serr.c_str()); return; }
    } else {
        JsonVariantConst root = doc.as<JsonVariantConst>();
        if (!stateFromJson(root, st, serr)) { sendBadRequest(res, serr.c_str()); return; }
    }
    long minutes = doc["minutes"] | 30;
    if (minutes < 1 || minutes > 720) { sendBadRequest(res, "invalid minutes"); return; }
    bool sent = irRuntimeSetOverride(st, brand, (uint32_t)minutes);
    SpiRamJsonDocument out(256);
    out["ok"] = sent;
    out["sent"] = sent;
    out["minutes"] = (uint32_t)minutes;
    if (!sent) out["msg"] = "tx not available";
    String body; serializeJson(out, body);
    if (!sent) res.code = 503;
    res.sendJson(body);
}

void handleIrLearnStartPost(HttpRequest& req, HttpResponse& res) {
    (void)req;
    g_irLearning = true;
    IrRx::startCapture();
    res.sendJson(F("{\"ok\":true,\"learning\":true}"));
}

void handleIrLearnStopPost(HttpRequest& req, HttpResponse& res) {
    (void)req;
    g_irLearning = false;
    IrRx::stopCapture();
    SpiRamJsonDocument out(256);
    out["ok"] = true;
    out["learning"] = false;
    out["count"] = (uint32_t)IrRx::capture().count;
    String body; serializeJson(out, body); res.sendJson(body);
}

void handleIrLearnSavePost(HttpRequest& req, HttpResponse& res) {
    SpiRamJsonDocument doc(1024);
    if (deserializeJson(doc, req.body)) { sendBadRequest(res, "invalid json"); return; }
    const char* name = doc["name"] | "";
    const char* button = doc["button"] | "";
    if (!name[0] || !button[0]) { sendBadRequest(res, "name and button required"); return; }
    const IrRx::Capture& cap = IrRx::capture();
    if (cap.count < 2) { sendBadRequest(res, "no capture"); return; }
    IrCfgHolder cfgHold;
    if (!cfgHold.ok()) { res.code = 500; res.sendJson(F("{\"ok\":false,\"msg\":\"out of memory\"}")); return; }
    IrConfigStore::IrConfig& cfg = cfgHold.get();
    loadIrConfig(cfg);
    if (!IrLearning::add(cfg.learned, name, button, cap.timingsUs, cap.count)) {
        sendBadRequest(res, "invalid or full catalog");
        return;
    }
    if (!IrConfigStore::saveAtomic(IR_CONFIG_DEFAULT_PATH, cfg, irBackend())) {
        res.code = 500; res.sendJson(F("{\"ok\":false,\"msg\":\"save failed\"}")); return;
    }
    SpiRamJsonDocument out(256);
    out["ok"] = true;
    out["count"] = (uint32_t)cfg.learned.count;
    String body; serializeJson(out, body); res.sendJson(body);
}

void handleIrLearnDeletePost(HttpRequest& req, HttpResponse& res) {
    SpiRamJsonDocument doc(256);
    if (deserializeJson(doc, req.body)) { sendBadRequest(res, "invalid json"); return; }
    const char* name = doc["name"] | "";
    if (!name[0]) { sendBadRequest(res, "name required"); return; }
    IrCfgHolder cfgHold;
    if (!cfgHold.ok()) { res.code = 500; res.sendJson(F("{\"ok\":false,\"msg\":\"out of memory\"}")); return; }
    IrConfigStore::IrConfig& cfg = cfgHold.get();
    if (!loadIrConfig(cfg)) { sendBadRequest(res, "config read failed"); return; }
    if (!IrLearning::remove(cfg.learned, name)) { sendBadRequest(res, "command not found"); return; }
    if (!IrConfigStore::saveAtomic(IR_CONFIG_DEFAULT_PATH, cfg, irBackend())) {
        res.code = 500; res.sendJson(F("{\"ok\":false,\"msg\":\"save failed\"}")); return;
    }
    SpiRamJsonDocument out(256);
    out["ok"] = true;
    out["count"] = (uint32_t)cfg.learned.count;
    String body; serializeJson(out, body); res.sendJson(body);
}

void handleIrLearnSendPost(HttpRequest& req, HttpResponse& res) {
    SpiRamJsonDocument doc(256);
    if (deserializeJson(doc, req.body)) { sendBadRequest(res, "invalid json"); return; }
    const char* name = doc["name"] | "";
    if (!name[0]) { sendBadRequest(res, "name required"); return; }
    IrCfgHolder cfgHold;
    if (!cfgHold.ok()) { res.code = 500; res.sendJson(F("{\"ok\":false,\"msg\":\"out of memory\"}")); return; }
    IrConfigStore::IrConfig& cfg = cfgHold.get();
    if (!loadIrConfig(cfg)) { sendBadRequest(res, "config read failed"); return; }
    const IrLearning::Command* cmd = IrLearning::get(cfg.learned, name);
    if (!cmd) { sendBadRequest(res, "command not found"); return; }
    bool sent = IrTx::sendRaw(cmd->timings, cmd->count);
    SpiRamJsonDocument out(256);
    out["ok"] = sent;
    out["sent"] = sent;
    out["name"] = cmd->name;
    out["button"] = cmd->button;
    if (!sent) out["msg"] = "tx not available";
    String body; serializeJson(out, body);
    if (!sent) res.code = 503;
    res.sendJson(body);
}

static const char* kIrRemotesPath = "/config/ir_remotes.json";
// Large SmartIR files exist (e.g. climate/1090.json ~1.1 MB); LittleFS has 6 MB.
static const size_t kIrSmartIrMaxJson = 2000000;

static bool irRemotesRead(SpiRamJsonDocument& doc) {
    File f = LittleFS.open(kIrRemotesPath, "r");
    if (!f) return false;
    String content;
    if ((size_t)f.size() > 4096) { f.close(); return false; }
    content = f.readString();
    f.close();
    if (!content.length()) return false;
    return !deserializeJson(doc, content);
}

static bool irRemotesWrite(const JsonDocument& doc) {
    File f = LittleFS.open("/config/ir_remotes.tmp", "w");
    if (!f) return false;
    serializeJson(doc, f);
    f.close();
    if (LittleFS.exists(kIrRemotesPath)) LittleFS.remove(kIrRemotesPath);
    return LittleFS.rename("/config/ir_remotes.tmp", kIrRemotesPath);
}

void handleIrRemotesGet(HttpRequest& req, HttpResponse& res) {
    (void)req;
    SpiRamJsonDocument src(4096);
    SpiRamJsonDocument out(4096);
    out["ok"] = true;
    JsonArray arr = out.createNestedArray("remotes");
    if (irRemotesRead(src) && src["remotes"].is<JsonArrayConst>()) {
        for (JsonObjectConst o : src["remotes"].as<JsonArrayConst>()) {
            if (arr.size() >= 8) break;
            JsonObject d = arr.createNestedObject();
            d["name"] = o["name"] | "";
            d["brand"] = o["brand"] | "haier";
            JsonObject st = d.createNestedObject("state");
            IrAc::State s{false, IrAc::kModeCool, 24, IrAc::kFanAuto, false};
            String err;
            if (o["state"].is<JsonObjectConst>()) stateFromJson(o["state"], s, err);
            stateToJson(st, s);
        }
    }
    String body; serializeJson(out, body); res.sendJson(body);
}

void handleIrRemotesPost(HttpRequest& req, HttpResponse& res) {
    SpiRamJsonDocument in(1024);
    if (deserializeJson(in, req.body)) { sendBadRequest(res, "invalid json"); return; }
    SpiRamJsonDocument src(4096);
    bool haveSrc = irRemotesRead(src) && src["remotes"].is<JsonArrayConst>();
    const char* action = in["action"] | "save";
    const char* name = in["name"] | "";
    if (!name[0] || strlen(name) > 24) { sendBadRequest(res, "invalid name"); return; }
    const bool isDelete = (strcmp(action, "delete") == 0);

    const char* brandStr = in["brand"] | "haier";
    IrAc::Brand brand;
    IrAc::State newState = {false, IrAc::kModeCool, 24, IrAc::kFanAuto, false};
    if (!isDelete) {
        if (!IrAc::brandFromName(brandStr, brand)) { sendBadRequest(res, "invalid brand"); return; }
        String serr;
        if (!stateFromJson(in["state"], newState, serr)) { sendBadRequest(res, serr.c_str()); return; }
    }

    SpiRamJsonDocument doc(4096);
    JsonArray out = doc.createNestedArray("remotes");
    bool replaced = false;
    if (haveSrc) {
        for (JsonObjectConst o : src["remotes"].as<JsonArrayConst>()) {
            const char* nm = o["name"] | "";
            if (isDelete) {
                if (strcmp(nm, name) == 0) continue;
            } else if (strcmp(nm, name) == 0) {
                JsonObject no = out.createNestedObject();
                no["name"] = name;
                no["brand"] = brandStr;
                JsonObject ns = no.createNestedObject("state");
                stateToJson(ns, newState);
                replaced = true;
                continue;
            }
            if (out.size() >= 8) break;
            JsonObject no = out.createNestedObject();
            no["name"] = nm;
            no["brand"] = o["brand"] | "haier";
            IrAc::State st = {false, IrAc::kModeCool, 24, IrAc::kFanAuto, false};
            String e2;
            if (o["state"].is<JsonObjectConst>()) stateFromJson(o["state"], st, e2);
            JsonObject ns = no.createNestedObject("state");
            stateToJson(ns, st);
        }
    }
    if (!isDelete && !replaced) {
        if (out.size() >= 8) { sendBadRequest(res, "too many profiles"); return; }
        JsonObject no = out.createNestedObject();
        no["name"] = name;
        no["brand"] = brandStr;
        JsonObject ns = no.createNestedObject("state");
        stateToJson(ns, newState);
    }
    if (!irRemotesWrite(doc)) {
        res.code = 500; res.sendJson(F("{\"ok\":false,\"msg\":\"save failed\"}")); return;
    }
    res.sendJson(F("{\"ok\":true}"));
}

static String irSmartIrSafeName(const String& in) {
    String out;
    for (size_t i = 0; i < in.length() && out.length() < 24; i++) {
        char c = in[i];
        if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-') out += c;
        else if (c == ' ' || c == '.') out += '_';
    }
    return out;
}

static String irSmartIrIndexPath() { return "/config/ir_smartir/index.json"; }
static String irSmartIrFilePath(const String& name) { return "/config/ir_smartir/" + name + ".json"; }

static bool irSmartIrReadIndex(SpiRamJsonDocument& doc) {
    File f = LittleFS.open(irSmartIrIndexPath(), "r");
    if (!f) return false;
    String s = f.readString(); f.close();
    if (!s.length() || s.length() > 4096) return false;
    return !deserializeJson(doc, s);
}

static bool irSmartIrWriteIndex(const JsonDocument& doc) {
    LittleFS.mkdir("/config/ir_smartir");
    File f = LittleFS.open("/config/ir_smartir/index.tmp", "w");
    if (!f) return false;
    serializeJson(doc, f); f.close();
    if (LittleFS.exists(irSmartIrIndexPath())) LittleFS.remove(irSmartIrIndexPath());
    return LittleFS.rename("/config/ir_smartir/index.tmp", irSmartIrIndexPath());
}

void handleIrSmartIrGet(HttpRequest& req, HttpResponse& res) {
    (void)req;
    SpiRamJsonDocument idx(4096);
    SpiRamJsonDocument out(4096);
    out["ok"] = true;
    JsonArray arr = out.createNestedArray("profiles");
    if (irSmartIrReadIndex(idx) && idx["profiles"].is<JsonArrayConst>()) {
        for (JsonObjectConst o : idx["profiles"].as<JsonArrayConst>()) arr.add(o);
    }
    String body; serializeJson(out, body); res.sendJson(body);
}

void handleIrSmartIrImportPost(HttpRequest& req, HttpResponse& res) {
    SpiRamJsonDocument in(1024);
    if (deserializeJson(in, req.body)) { sendBadRequest(res, "invalid json"); return; }
    String url = in["url"] | "";
    if (!url.startsWith("http://") && !url.startsWith("https://")) { sendBadRequest(res, "invalid url"); return; }
    String payload;
#if ENABLE_WIFI==1
    if (WiFi.status() != WL_CONNECTED) { res.sendJson(F("{\"ok\":false,\"msg\":\"wifi offline\"}")); return; }
    {
        if (url.startsWith("https://")) {
            WiFiClientSecure cli; cli.setInsecure(); cli.setTimeout(20000);
            HTTPClient http; http.setReuse(false); http.setTimeout(25000);
            if (!http.begin(cli, url)) { res.code = 502; res.sendJson(F("{\"ok\":false,\"msg\":\"fetch failed\"}")); return; }
            int code = http.GET();
            if (code != HTTP_CODE_OK) { http.end(); res.code = 502; res.sendJson(F("{\"ok\":false,\"msg\":\"fetch failed\"}")); return; }
            payload = http.getString(); http.end();
        } else {
            HTTPClient http; http.setReuse(false); http.setTimeout(25000);
            if (!http.begin(url)) { res.code = 502; res.sendJson(F("{\"ok\":false,\"msg\":\"fetch failed\"}")); return; }
            int code = http.GET();
            if (code != HTTP_CODE_OK) { http.end(); res.code = 502; res.sendJson(F("{\"ok\":false,\"msg\":\"fetch failed\"}")); return; }
            payload = http.getString(); http.end();
        }
    }
    if (payload.length() > kIrSmartIrMaxJson) { sendBadRequest(res, "file too large"); return; }
    IrSmartIr::Meta meta;
    if (!IrSmartIr::parseMeta(payload.c_str(), payload.length(), meta)) { sendBadRequest(res, "invalid SmartIR json"); return; }
    String name = in["name"] | "";
    String stype = in["type"] | "";
    if (!stype.length()) { if (url.indexOf("/fan/") >= 0) stype = "fan"; else if (url.indexOf("/light/") >= 0) stype = "light"; else if (url.indexOf("/media_player/") >= 0) stype = "media_player"; else stype = "climate"; }
    if (!name.length()) name = String(meta.model.c_str()) + "_" + String(meta.manufacturer.c_str());
    name = irSmartIrSafeName(name);
    if (!name.length()) name = "smartir";
    LittleFS.mkdir("/config/ir_smartir");
    File pf = LittleFS.open(irSmartIrFilePath(name), "w");
    if (!pf) { res.code = 500; res.sendJson(F("{\"ok\":false,\"msg\":\"save failed\"}")); return; }
    pf.write((const uint8_t*)payload.c_str(), payload.length()); pf.close();
    SpiRamJsonDocument idx(4096);
    irSmartIrReadIndex(idx);
    SpiRamJsonDocument out(4096);
    JsonArray list = out.createNestedArray("profiles");
    bool done = false;
    if (irSmartIrReadIndex(idx) && idx["profiles"].is<JsonArrayConst>()) {
        for (JsonObjectConst o : idx["profiles"].as<JsonArrayConst>()) {
            String nm = String(o["name"] | "");
            if (nm == name) continue;
            if (list.size() >= 8) break;
            JsonObject no = list.createNestedObject();
            no["name"] = nm; no["manufacturer"] = o["manufacturer"] | ""; no["model"] = o["model"] | "";
            no["type"] = o["type"] | "climate";
            no["min_temp"] = o["min_temp"] | 16; no["max_temp"] = o["max_temp"] | 30; no["precision"] = o["precision"] | 1;
            JsonArray md = no.createNestedArray("modes");
            for (const auto& m : meta.modes) md.add(m.c_str());
            JsonArray fn = no.createNestedArray("fans");
            for (const auto& f : meta.fans) fn.add(f.c_str());
        }
    }
    if (list.size() < 8) {
        JsonObject no = list.createNestedObject();
        no["name"] = name; no["type"] = stype; no["manufacturer"] = meta.manufacturer.c_str(); no["model"] = meta.model.c_str();
        no["min_temp"] = meta.minTemp; no["max_temp"] = meta.maxTemp; no["precision"] = meta.precision;
        JsonArray md = no.createNestedArray("modes"); for (const auto& m : meta.modes) md.add(m.c_str());
        JsonArray fn = no.createNestedArray("fans"); for (const auto& f : meta.fans) fn.add(f.c_str());
    }
    if (!irSmartIrWriteIndex(out)) { res.code = 500; res.sendJson(F("{\"ok\":false,\"msg\":\"index save failed\"}")); return; }
    SpiRamJsonDocument resp(256); resp["ok"] = true; resp["name"] = name; resp["manufacturer"] = meta.manufacturer.c_str(); resp["model"] = meta.model.c_str();
    String body; serializeJson(resp, body); res.sendJson(body);
#else
    res.sendJson(F("{\"ok\":false,\"msg\":\"wifi disabled\"}"));
#endif
}

void handleIrSmartIrDeletePost(HttpRequest& req, HttpResponse& res) {
    SpiRamJsonDocument in(256);
    if (deserializeJson(in, req.body)) { sendBadRequest(res, "invalid json"); return; }
    String name = irSmartIrSafeName(String(in["name"] | ""));
    if (!name.length()) { sendBadRequest(res, "invalid name"); return; }
    LittleFS.remove(irSmartIrFilePath(name));
    SpiRamJsonDocument idx(4096), out(4096);
    JsonArray list = out.createNestedArray("profiles");
    if (irSmartIrReadIndex(idx) && idx["profiles"].is<JsonArrayConst>()) {
        for (JsonObjectConst o : idx["profiles"].as<JsonArrayConst>()) {
            if (String(o["name"] | "") == name) continue;
            if (list.size() >= 8) break;
            list.add(o);
        }
    }
    if (!irSmartIrWriteIndex(out)) { res.code = 500; res.sendJson(F("{\"ok\":false,\"msg\":\"save failed\"}")); return; }
    res.sendJson(F("{\"ok\":true}"));
}

void handleIrSmartIrSendPost(HttpRequest& req, HttpResponse& res) {
    SpiRamJsonDocument in(512);
    if (deserializeJson(in, req.body)) { sendBadRequest(res, "invalid json"); return; }
    String name = irSmartIrSafeName(String(in["name"] | ""));
    String mode = String(in["mode"] | "cool");
    String fan = String(in["fan"] | "auto");
    int temp = in["temp"] | 24;
    File f = LittleFS.open(irSmartIrFilePath(name), "r");
    if (!f) { sendBadRequest(res, "profile not found"); return; }
    if ((size_t)f.size() > kIrSmartIrMaxJson) { f.close(); sendBadRequest(res, "profile too large"); return; }
    String payload = f.readString(); f.close();
    std::string b64;
    const char* command = in["command"] | "";
    bool found = false;
    if (command[0]) {
        found = IrSmartIr::findFlatCommand(payload.c_str(), payload.length(), command, b64);
        // SmartIR TV/media_player profiles name the power ON command "on".
        if (!found && strcmp(command, "power") == 0)
            found = IrSmartIr::findFlatCommand(payload.c_str(), payload.length(), "on", b64);
    } else {
        found = IrSmartIr::findCommand(payload.c_str(), payload.length(), mode.c_str(), fan.c_str(), temp, b64);
    }
    if (!found) {
        sendBadRequest(res, "state not in profile"); return;
    }
    uint16_t timings[IrTx::kRawMaxTimings]; size_t n = 0;
    if (!IrSmartIr::decodeBroadlink(b64.c_str(), b64.size(), timings, IrTx::kRawMaxTimings, n)) {
        res.code = 500; res.sendJson(F("{\"ok\":false,\"msg\":\"decode failed\"}")); return;
    }
    bool sent = IrTx::sendRaw(timings, n);
    IrLog::Entry e; memset(&e, 0, sizeof(e)); e.ts = (uint32_t)time(nullptr); e.profileId = -1;
    e.acOn = mode != "off"; e.action = sent ? IrLog::kActionManual : IrLog::kActionError; e.ok = sent;
    irLogPublish(e);
    SpiRamJsonDocument out(256); out["ok"] = sent; out["sent"] = sent; out["count"] = (uint32_t)n;
    if (!sent) out["msg"] = "tx not available";
    String body; serializeJson(out, body); if (!sent) res.code = 503; res.sendJson(body);
}

void handleIrSmartIrCatalogGet(HttpRequest& req, HttpResponse& res) {
    String type = getQueryStr(req.query, "type");
    if (type != "climate" && type != "fan" && type != "light" && type != "media_player") type = "climate";
    int offset = getQueryInt(req.query, "offset", 0);
    int limit = getQueryInt(req.query, "limit", 60);
    if (offset < 0) offset = 0; if (limit < 1) limit = 1; if (limit > 80) limit = 80;
    static String s_catType, s_catCodes;
    static uint32_t s_catMs = 0;
    uint32_t nowMs = (uint32_t)millis();
    if (s_catType != type || s_catCodes.length() == 0 || (uint32_t)(nowMs - s_catMs) > 3600000u) {
#if ENABLE_WIFI==1
        if (WiFi.status() == WL_CONNECTED) {
            String url = String("https://api.github.com/repos/smartHomeHub/SmartIR/contents/codes/") + type + "?ref=master";
            WiFiClientSecure cli; cli.setInsecure(); cli.setTimeout(15000);
            HTTPClient http; http.setReuse(false); http.setTimeout(15000);
            if (http.begin(cli, url)) {
                http.useHTTP10(true);   // identity body (no chunked framing) for the streaming parser
                http.addHeader("User-Agent", "Node32-HUB");
                http.addHeader("Accept", "application/vnd.github+json");
                http.addHeader("Accept-Encoding", "identity");
                int code = http.GET();
                if (code == HTTP_CODE_OK) {
                    // Contents API returns ~400 KB for 400+ entries. Stream it
                    // through a JSON filter that keeps only "name" instead of
                    // buffering the whole response (8 KB doc overflowed before).
                    StaticJsonDocument<96> filter;
                    filter[0]["name"] = true;
                    SpiRamJsonDocument src(32768);
                    WiFiClient* stream = http.getStreamPtr();
                    if (stream && !deserializeJson(src, *stream, DeserializationOption::Filter(filter)) && src.is<JsonArrayConst>()) {
                        String list;
                        for (JsonObjectConst o : src.as<JsonArrayConst>()) {
                            const char* nm = o["name"] | "";
                            size_t nl = strlen(nm);
                            if (nl > 5 && strcmp(nm + nl - 5, ".json") == 0) {
                                if (list.length()) list += ',';
                                list += String(nm).substring(0, nl - 5);
                            }
                        }
                        if (list.length()) { s_catType = type; s_catCodes = list; s_catMs = nowMs; }
                    }
                }
                http.end();
            }
        } else {
            res.sendJson(F("{\"ok\":false,\"msg\":\"wifi offline\"}")); return;
        }
#else
        res.sendJson(F("{\"ok\":false,\"msg\":\"wifi disabled\"}")); return;
#endif
    }
    if (s_catType != type || s_catCodes.length() == 0) {
        res.sendJson(F("{\"ok\":false,\"msg\":\"catalog unavailable\"}")); return;
    }
    SpiRamJsonDocument out(2048);
    out["ok"] = true; out["type"] = type;
    JsonArray codes = out.createNestedArray("codes");
    int total = 0, emitted = 0;
    size_t start = 0;
    while (start <= s_catCodes.length()) {
        size_t comma = s_catCodes.indexOf(',', start);
        String code = (comma == (size_t)-1) ? s_catCodes.substring(start) : s_catCodes.substring(start, comma);
        if (code.length()) {
            if (total >= offset && emitted < limit) { codes.add(code); emitted++; }
            total++;
        }
        if (comma == (size_t)-1) break;
        start = comma + 1;
    }
    out["total"] = total;
    out["offset"] = offset;
    out["limit"] = limit;
    String body; serializeJson(out, body); res.sendJson(body);
}

void handleIrHolidaysGet(HttpRequest& req, HttpResponse& res) {
    int year = getQueryInt(req.query, "year", 0);
    if (year == 0) {
        time_t nowT = time(nullptr);
        struct tm lt;
        if (nowT > 1700000000 && localtime_r(&nowT, &lt) != nullptr) year = lt.tm_year + 1900;
    }
    if (year < 2000 || year > 2100) { sendBadRequest(res, "invalid year"); return; }
    String country = getQueryStr(req.query, "country");
    country.toUpperCase();
    if (country.length() != 2) country = "";

#if ENABLE_WIFI==1
    if (country.length() == 0 && WiFi.status() == WL_CONNECTED) {
        HTTPClient http;
        http.setReuse(false);
        http.setTimeout(5000);
        if (http.begin("http://ip-api.com/json/?fields=status,countryCode")) {
            int code = http.GET();
            if (code == HTTP_CODE_OK) {
                String payload = http.getString();
                SpiRamJsonDocument gd(512);
                if (!deserializeJson(gd, payload)) {
                    const char* cc = gd["countryCode"] | "";
                    if (strlen(cc) == 2) { country = cc; country.toUpperCase(); }
                }
            }
            http.end();
        }
    }
#endif
    if (country.length() != 2) country = "PT";

    static String s_cacheKey;
    static String s_cacheBody;
    static uint32_t s_cacheMs = 0;
    String key = country + ":" + String(year);
    uint32_t nowMs = (uint32_t)millis();
    if (s_cacheKey == key && s_cacheBody.length() > 0 && (uint32_t)(nowMs - s_cacheMs) < 21600000u) {
        res.sendJson(s_cacheBody);
        return;
    }

    SpiRamJsonDocument out(4096);
    out["ok"] = true;
    out["country"] = country;
    out["year"] = year;
    JsonArray arr = out.createNestedArray("holidays");
    bool fetched = false;
#if ENABLE_WIFI==1
    if (WiFi.status() == WL_CONNECTED) {
        String url = String("https://date.nager.at/api/v3/PublicHolidays/") + String(year) + "/" + country;
        WiFiClientSecure cli;
        cli.setInsecure();
        cli.setTimeout(6000);
        HTTPClient http;
        http.setReuse(false);
        http.setTimeout(7000);
        if (http.begin(cli, url)) {
            int code = http.GET();
            if (code == HTTP_CODE_OK) {
                String payload = http.getString();
                SpiRamJsonDocument src(8192);
                if (!deserializeJson(src, payload) && src.is<JsonArrayConst>()) {
                    JsonArrayConst ja = src.as<JsonArrayConst>();
                    int n = 0;
                    for (JsonObjectConst o : ja) {
                        if (n >= 24) break;
                        const char* dt = o["date"] | "";
                        const char* nm = o["localName"] | (o["name"] | "");
                        if (!dt[0]) continue;
                        JsonObject h = arr.createNestedObject();
                        h["date"] = dt;
                        h["name"] = nm;
                        n++;
                    }
                    fetched = true;
                    out["source"] = "nager";
                }
            }
            http.end();
        }
    }
#endif
    if (!fetched) {
        out["source"] = (country == "PT") ? "pt-builtin" : "unavailable";
        if (country == "PT") {
            static const uint8_t mdays[12] = {31,28,31,30,31,30,31,31,30,31,30,31};
            bool leap = ((year % 4 == 0 && year % 100 != 0) || (year % 400 == 0));
            for (int m = 1; m <= 12; m++) {
                int dm = mdays[m - 1] + ((m == 2 && leap) ? 1 : 0);
                for (int d = 1; d <= dm; d++) {
                    IrSchedule::Date dd = {(int16_t)year, (uint8_t)m, (uint8_t)d};
                    if (IrSchedule::isPortugueseNationalHoliday(dd)) {
                        char buf[16];
                        snprintf(buf, sizeof(buf), "%04d-%02d-%02d", year, m, d);
                        JsonObject h = arr.createNestedObject();
                        h["date"] = buf;
                        h["name"] = "Feriado nacional";
                    }
                }
            }
        }
    }
    if (out.overflowed()) {
        res.code = 500;
        res.sendJson(F("{\"ok\":false,\"msg\":\"holidays too large\"}"));
        return;
    }
    String body; serializeJson(out, body);
    s_cacheKey = key; s_cacheBody = body; s_cacheMs = nowMs;
    res.sendJson(body);
}

void handleIrScheduleNextGet(HttpRequest& req, HttpResponse& res) {
    (void)req;
    IrCfgHolder cfgHold;
    if (!cfgHold.ok()) { res.code = 500; res.sendJson(F("{\"ok\":false,\"msg\":\"out of memory\"}")); return; }
    IrConfigStore::IrConfig& cfg = cfgHold.get();
    loadIrConfig(cfg);
    SpiRamJsonDocument out(4096);
    out["ok"] = true;
    out["enabled"] = cfg.schedule.enabled;

    IrSchedule::DateTime nowLocal;
    bool clockOk = irNowLocalTime(nowLocal);
    if (clockOk) {
        char nowBuf[24];
        snprintf(nowBuf, sizeof(nowBuf), "%04d-%02d-%02dT%02d:%02d",
                 (int)nowLocal.date.year, (unsigned)nowLocal.date.month, (unsigned)nowLocal.date.day,
                 (unsigned)nowLocal.time.hour, (unsigned)nowLocal.time.minute);
        out["now"] = nowBuf;
    } else {
        out["now"] = nullptr;
    }

    if (!cfg.schedule.enabled || !clockOk) {
        out["current"] = nullptr;
        JsonArray next = out.createNestedArray("next");
        (void)next;
        String body; serializeJson(out, body); res.sendJson(body); return;
    }

    IrSchedule::NextResult nr = IrSchedule::nextTransitions(cfg.schedule, nowLocal, 10);
    if (nr.hasCurrent) {
        JsonObject cur = out.createNestedObject("current");
        cur["reason"] = nr.currentReason;
        cur["brand"] = IrAc::brandName((IrAc::Brand)nr.current.brand);
        JsonObject st = cur.createNestedObject("state");
        appendStateJson(st, nr.current.state);
    } else {
        out["current"] = nullptr;
    }

    JsonArray next = out.createNestedArray("next");
    for (uint8_t i = 0; i < nr.count; i++) {
        const IrSchedule::Transition& t = nr.next[i];
        JsonObject it = next.createNestedObject();
        char atBuf[24];
        snprintf(atBuf, sizeof(atBuf), "%04d-%02d-%02dT%02d:%02d", (int)t.atLocal.date.year, (unsigned)t.atLocal.date.month, (unsigned)t.atLocal.date.day, (unsigned)t.atLocal.time.hour, (unsigned)t.atLocal.time.minute);
        it["at"] = atBuf;
        it["atUtcMin"] = (long long)t.atUtcMin;
        it["hasAction"] = t.hasAction;
        it["reason"] = t.reason;
        if (t.hasAction) {
            it["brand"] = IrAc::brandName((IrAc::Brand)t.action.brand);
            JsonObject st = it.createNestedObject("state");
            appendStateJson(st, t.action.state);
        }
    }
    String body; serializeJson(out, body); res.sendJson(body);
}

#endif // ENABLE_IR_CLIMATE
