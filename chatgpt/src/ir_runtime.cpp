#include "ir_runtime.h"
#if ENABLE_IR_CLIMATE==1

#include "ir_log_sink.h"
#if ENABLE_AHT20_BMP280==1
#include "sensors/sensor_aht20_bmp280.h"
#endif
#include <Arduino.h>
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

void irRuntimeTick() {
    uint32_t nowMs = (uint32_t)millis();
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
