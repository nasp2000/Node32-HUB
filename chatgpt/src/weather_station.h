#pragma once
// Weather station helpers (MIT). Pure C++, no Arduino/ESP-IDF deps.
// Used by /api/weather/* and tests.

#include <stddef.h>
#include <stdint.h>

namespace WeatherStation {

enum Trend : uint8_t {
    kTrendSteady = 0,
    kTrendRising = 1,
    kTrendFalling = 2
};

struct Reading {
    int16_t tempCx10;    // Celsius * 10
    int16_t humPctx10;   // %RH * 10
    int16_t pressHpaX10; // hPa * 10
    bool valid;
    uint32_t ts;
};

struct Stats {
    bool valid;
    int16_t minX10;
    int16_t maxX10;
    int16_t avgX10;
    uint16_t count;
};

bool validTempCx10(int16_t v);
bool validHumPctx10(int16_t v);
bool validPressHpaX10(int16_t v);
bool validReading(const Reading& r);

int16_t clampTempCx10(int16_t v);
int16_t clampHumPctx10(int16_t v);
int16_t clampPressHpaX10(int16_t v);
Reading clampReading(Reading r);

// Returns dew point in Celsius (float-like via integer tenths? no: use double for calc, return tenths).
int16_t dewPointCx10(int16_t tempCx10, int16_t humPctx10);
// NOAA heat index in Celsius*10. Returns temp when temp < 27C.
int16_t heatIndexCx10(int16_t tempCx10, int16_t humPctx10);

// Trend from two samples (newer minus older) with threshold (in same x10 units).
Trend trendFromDelta(int16_t deltaX10, int16_t thresholdX10);
const char* trendLabel(Trend t);

// Compute min/max/avg over series; ignores invalid samples. Empty/none -> valid=false.
Stats computeStats(const int16_t* valuesX10, const bool* validFlags, size_t count);

} // namespace WeatherStation
