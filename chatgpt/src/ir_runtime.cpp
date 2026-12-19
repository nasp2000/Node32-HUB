#include "feature_flags.h"
#include "ir_runtime.h"
#if ENABLE_IR_CLIMATE==1

#include "ir_log_sink.h"
#include "ir_config.h"
#include "ir_runner.h"
#include "ir_tx.h"
#if ENABLE_AHT20_BMP280==1
#include "sensors/sensor_aht20_bmp280.h"
#endif
#include <Arduino.h>
#include <LittleFS.h>
#include <math.h>
#include <string.h>
#include <time.h>

#if ENABLE_AHT20_BMP280==1
extern SensorAHT20_BMP280 environmentalSensor;
#endif

static bool s_haveState = false;
static IrAc::State s_lastState = {false, IrAc::kModeCool, 24, IrAc::kFanAuto, false};
static uint32_t s_lastSampleMs = 0;
static bool s_sampledOnce = false;
static bool s_schedLoaded = false;
static IrConfigStore::IrConfig s_cfg;
static IrRunner::State s_runner;
static uint32_t s_lastSchedPollMs = 0;
static bool s_schedPollInit = false;

static bool irRuntimeReadFile(const char* path, std::string& out, void* ctx) {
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

static void irRuntimeEnsureConfig() {
    if (s_schedLoaded) return;
    IrConfigStore::FileBackend fb{};
    fb.readFile = irRuntimeReadFile;
    if (!IrConfigStore::load(IR_CONFIG_DEFAULT_PATH, s_cfg, fb)) {
        IrConfigStore::setDefaults(s_cfg);
    }
    IrRunner::init(s_runner);
    s_schedLoaded = true;
}

void irRuntimeReloadConfig() {
    s_schedLoaded = false;
}

static uint32_t irNowEpoch() {
    time_t t = time(nullptr);
    return (t > 1600000000) ? (uint32_t)t : 0u;
}

static bool irFillSensor(IrLog::Entry& e) {
#if ENABLE_AHT20_BMP280==1
    SensorReading r = environmentalSensor.getLastReading();
    bool hasTemp = (r.temperature_aht20 > -40.0f && r.temperature_aht20 < 85.0f);
    bool hasHum = (r.humidity >= 0.0f && r.humidity <= 100.0f);
    bool hasPress = (r.pressure > 300.0f && r.pressure < 1100.0f);
    if (!hasTemp && !hasHum && !hasPress) return false;
    e.hasSensor = true;
    e.tempCx10 = hasTemp ? (int16_t)lroundf(r.temperature_aht20 * 10.0f) : 0;
    e.humPctx10 = hasHum ? (int16_t)lroundf(r.humidity * 10.0f) : 0;
    e.pressHpaX10 = hasPress ? (int16_t)lroundf(r.pressure * 10.0f) : 0;
    return true;
#else
    (void)e;
    return false;
#endif
}

void irRuntimeNoteAction(const IrAc::State& st, bool sent) {
    s_lastState = st;
    s_haveState = true;
    IrLog::Entry e;
    memset(&e, 0, sizeof(e));
    e.ts = irNowEpoch();
    irFillSensor(e);
    e.profileId = -1;
    e.acOn = st.power;
    e.acMode = st.mode;
    e.targetCx10 = (int16_t)st.tempC * 10;
    e.action = sent ? IrLog::kActionManual : IrLog::kActionError;
    e.ok = sent;
    irLogPublish(e);
}

static void irRuntimePublishState(const IrAc::State& st, uint8_t action, bool ok) {
    s_lastState = st;
    s_haveState = true;
    IrLog::Entry e;
    memset(&e, 0, sizeof(e));
    e.ts = irNowEpoch();
    irFillSensor(e);
    e.profileId = -1;
    e.acOn = st.power;
    e.acMode = st.mode;
    e.targetCx10 = (int16_t)st.tempC * 10;
    e.action = action;
    e.ok = ok;
    irLogPublish(e);
}

static void irRuntimePollSchedule(uint32_t nowMs) {
    uint32_t pollMs = (uint32_t)IR_SCHEDULE_POLL_S * 1000u;
    if (!s_schedPollInit) { s_lastSchedPollMs = nowMs; s_schedPollInit = true; }
    if (pollMs == 0) pollMs = 30000u;
    if ((uint32_t)(nowMs - s_lastSchedPollMs) < pollMs) return;
    s_lastSchedPollMs = nowMs;

    time_t t = time(nullptr);
    if (t < 1600000000) return;
    struct tm lt;
    if (localtime_r(&t, &lt) == nullptr) return;
    int year = lt.tm_year + 1900;
    if (year < 2000 || year > 2099) return;

    irRuntimeEnsureConfig();
    IrSchedule::DateTime now;
    now.date.year = (int16_t)year;
    now.date.month = (uint8_t)(lt.tm_mon + 1);
    now.date.day = (uint8_t)lt.tm_mday;
    now.time.hour = (uint8_t)lt.tm_hour;
    now.time.minute = (uint8_t)lt.tm_min;

    IrRunner::Step step = IrRunner::step(s_cfg.schedule, now, s_runner);
    if (!step.shouldSend) return;

    IrAc::State st = step.action.state;
    uint16_t timings[IrAc::kAcTimingsCount];
    size_t n = IrAc::encodeState((IrAc::Brand)step.action.brand, st, timings, IrAc::kAcTimingsCount);
    bool sent = false;
    if (n > 0) sent = IrTx::sendRaw(timings, n);
    uint8_t action = step.hasAction ? IrLog::kActionSchedule : IrLog::kActionOff;
    if (!sent) action = IrLog::kActionError;
    irRuntimePublishState(st, action, sent);
}

void irRuntimeTick() {
    uint32_t nowMs = (uint32_t)millis();
    irRuntimePollSchedule(nowMs);
    if (!s_sampledOnce) { s_lastSampleMs = nowMs; s_sampledOnce = true; }
    uint32_t intervalMs = (uint32_t)IR_LOG_INTERVAL_S * 1000u;
    if (intervalMs == 0 || (uint32_t)(nowMs - s_lastSampleMs) < intervalMs) return;
    s_lastSampleMs = nowMs;

    IrLog::Entry e;
    memset(&e, 0, sizeof(e));
    e.ts = irNowEpoch();
    if (!irFillSensor(e)) return;
    e.profileId = -1;
    if (s_haveState) {
        e.acOn = s_lastState.power;
        e.acMode = s_lastState.mode;
        e.targetCx10 = (int16_t)s_lastState.tempC * 10;
    } else {
        e.acOn = false;
        e.acMode = IrAc::kModeCool;
        e.targetCx10 = 240;
    }
    e.action = IrLog::kActionSample;
    e.ok = true;
    irLogPublish(e);
}

#endif
