#include "feature_flags.h"
#include "ir_runtime.h"
#if ENABLE_IR_CLIMATE==1

#include "ir_log_sink.h"
#include "ir_config.h"
#include "ir_control.h"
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
static IrControl::Memory s_ctrlMem;
static bool s_ctrlInit = false;
static IrAc::State s_lastProgramState = {false, IrAc::kModeCool, 24, IrAc::kFanAuto, false};
static bool s_hasProgramState = false;
static bool s_overrideActive = false;
static uint32_t s_overrideStartMs = 0;
static uint32_t s_overrideDurMs = 0;
static IrAc::State s_overrideState = {false, IrAc::kModeCool, 24, IrAc::kFanAuto, false};
static bool irRuntimeSendAction(const IrSchedule::Action& a, uint8_t logAction);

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

static bool irOverrideStillActive(uint32_t nowMs) {
    if (!s_overrideActive) return false;
    if ((uint32_t)(nowMs - s_overrideStartMs) >= s_overrideDurMs) {
        s_overrideActive = false;
        return false;
    }
    return true;
}

bool irRuntimeOverrideActive(uint32_t* remainingS, IrAc::State* stateOut) {
    if (!irOverrideStillActive((uint32_t)millis())) return false;
    uint32_t elapsed = (uint32_t)((uint32_t)millis() - s_overrideStartMs);
    uint32_t remMs = (s_overrideDurMs > elapsed) ? (s_overrideDurMs - elapsed) : 0;
    if (remainingS) *remainingS = (remMs + 999u) / 1000u;
    if (stateOut) *stateOut = s_overrideState;
    return true;
}

void irRuntimeClearOverride() { s_overrideActive = false; }

bool irRuntimeSetOverride(const IrAc::State& st, IrAc::Brand brand, uint32_t minutes) {
    if (minutes == 0) return false;
    s_overrideState = st;
    s_overrideStartMs = (uint32_t)millis();
    s_overrideDurMs = minutes * 60000u;
    s_overrideActive = true;
    s_hasProgramState = false;
    IrSchedule::Action a{};
    a.brand = (uint8_t)brand;
    a.state = st;
    return irRuntimeSendAction(a, IrLog::kActionManual);
}

void irRuntimeReloadConfig() {
    s_schedLoaded = false;
    s_ctrlInit = false;
    s_hasProgramState = false;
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

static uint8_t irControlModeFromAc(uint8_t acMode) {
    switch (acMode) {
        case IrAc::kModeCool: return IrControl::kModeCool;
        case IrAc::kModeHeat: return IrControl::kModeHeat;
        case IrAc::kModeAuto: return IrControl::kModeAuto;
        default: return IrControl::kModeOff;
    }
}

static uint8_t irAcModeFromControl(uint8_t ctrlMode) {
    switch (ctrlMode) {
        case IrControl::kModeCool: return IrAc::kModeCool;
        case IrControl::kModeHeat: return IrAc::kModeHeat;
        case IrControl::kModeAuto: return IrAc::kModeAuto;
        default: return IrAc::kModeCool;
    }
}

static bool irSameState(const IrAc::State& a, const IrAc::State& b) {
    return a.power == b.power && a.mode == b.mode && a.tempC == b.tempC &&
           a.fan == b.fan && a.swing == b.swing;
}

static bool irRuntimeSendAction(const IrSchedule::Action& a, uint8_t logAction) {
    uint16_t timings[IrAc::kAcTimingsCount];
    size_t n = IrAc::encodeState((IrAc::Brand)a.brand, a.state, timings, IrAc::kAcTimingsCount);
    bool sent = false;
    if (n > 0) sent = IrTx::sendRaw(timings, n);
    uint8_t act = sent ? logAction : (uint8_t)IrLog::kActionError;
    irRuntimePublishState(a.state, act, sent);
    return sent;
}

static void irRuntimeRunControl(const IrControl::Profile& prof, uint8_t brand, uint8_t logAction, uint32_t nowS) {
    if (!s_ctrlInit) { IrControl::initMemory(s_ctrlMem); s_ctrlInit = true; }
    IrControl::Input in;
    memset(&in, 0, sizeof(in));
    in.nowS = nowS;
    in.sensorOk = false;
    in.tempDeci = 0;
#if ENABLE_AHT20_BMP280==1
    {
        SensorReading r = environmentalSensor.getLastReading();
        if (r.valid && r.temperature_aht20 > -40.0f && r.temperature_aht20 < 85.0f) {
            in.tempDeci = (int16_t)lroundf(r.temperature_aht20 * 10.0f);
            in.sensorOk = true;
        }
    }
#endif
    in.hasProfile = true;
    in.profile = prof;
    IrControl::Decision d = IrControl::decide(in, s_ctrlMem);
    int tempC = ((int)d.targetDeci + 5) / 10;
    if (tempC < IrAc::kTempMinC) tempC = IrAc::kTempMinC;
    if (tempC > IrAc::kTempMaxC) tempC = IrAc::kTempMaxC;
    IrAc::State st;
    st.power = d.power;
    st.mode = irAcModeFromControl(d.mode);
    st.tempC = (uint8_t)tempC;
    st.fan = d.fan;
    st.swing = d.swing;
    if (s_hasProgramState && irSameState(st, s_lastProgramState)) return;
    s_lastProgramState = st;
    s_hasProgramState = true;
    IrSchedule::Action out{};
    out.brand = brand;
    out.state = st;
    irRuntimeSendAction(out, logAction);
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

    if (irOverrideStillActive(nowMs)) return;
    IrRunner::Step step = IrRunner::step(s_cfg.schedule, now, s_runner);
    if (step.shouldSend && !step.hasAction) {
        s_ctrlInit = false;
        s_hasProgramState = false;
        if (!s_cfg.controlEnabled) {
            irRuntimeSendAction(step.action, IrLog::kActionOff);
            return;
        }
    }
    bool scheduleActive = s_runner.hasApplied && s_runner.appliedActive;
    if (scheduleActive) {
        const IrSchedule::Action& act = s_runner.applied;
        bool controlled = act.state.power &&
            (act.state.mode == IrAc::kModeCool || act.state.mode == IrAc::kModeHeat || act.state.mode == IrAc::kModeAuto);
        if (!controlled) {
            if (step.shouldSend) {
                s_hasProgramState = false;
                s_ctrlInit = false;
                irRuntimeSendAction(act, IrLog::kActionSchedule);
            }
            return;
        }
        IrControl::Profile prof;
        memset(&prof, 0, sizeof(prof));
        prof.valid = true;
        prof.mode = irControlModeFromAc(act.state.mode);
        prof.targetDeci = (int16_t)act.state.tempC * 10;
        prof.hystDeci = 5;
        prof.minOnS = 180;
        prof.minOffS = 180;
        prof.fan = act.state.fan;
        prof.swing = act.state.swing;
        irRuntimeRunControl(prof, act.brand, IrLog::kActionSchedule, (uint32_t)t);
        return;
    }
    if (!s_cfg.controlEnabled) return;
    uint8_t idx = s_cfg.activeProfile;
    if (idx >= IrConfigStore::kProfileCount) idx = 0;
    IrControl::Profile base = s_cfg.profiles[idx];
    if (!base.valid) return;
    uint8_t brand = (s_cfg.bekkoEnabled && !s_cfg.haierEnabled) ? (uint8_t)IrAc::kBrandBekko : (uint8_t)IrAc::kBrandHaier;
    irRuntimeRunControl(base, brand, IrLog::kActionAuto, (uint32_t)t);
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
