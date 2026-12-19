#include "weather_station.h"

#include <math.h>

namespace WeatherStation {

static const int16_t kTempMin = -400;  // -40.0 C
static const int16_t kTempMax = 850;   // 85.0 C (AHT20/BMP280 range)
static const int16_t kHumMin = 0;
static const int16_t kHumMax = 1000;   // 100.0 %
static const int16_t kPressMin = 3000; // 300.0 hPa
static const int16_t kPressMax = 11000;// 1100.0 hPa

bool validTempCx10(int16_t v) { return v >= kTempMin && v <= kTempMax; }
bool validHumPctx10(int16_t v) { return v >= kHumMin && v <= kHumMax; }
bool validPressHpaX10(int16_t v) { return v >= kPressMin && v <= kPressMax; }

bool validReading(const Reading& r) {
    return r.valid && validTempCx10(r.tempCx10) && validHumPctx10(r.humPctx10) && validPressHpaX10(r.pressHpaX10);
}

static int16_t clamp16(int16_t v, int16_t lo, int16_t hi) {
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}
int16_t clampTempCx10(int16_t v) { return clamp16(v, kTempMin, kTempMax); }
int16_t clampHumPctx10(int16_t v) { return clamp16(v, kHumMin, kHumMax); }
int16_t clampPressHpaX10(int16_t v) { return clamp16(v, kPressMin, kPressMax); }

Reading clampReading(Reading r) {
    r.tempCx10 = clampTempCx10(r.tempCx10);
    r.humPctx10 = clampHumPctx10(r.humPctx10);
    r.pressHpaX10 = clampPressHpaX10(r.pressHpaX10);
    r.valid = r.valid && validTempCx10(r.tempCx10) && validHumPctx10(r.humPctx10) && validPressHpaX10(r.pressHpaX10);
    return r;
}

static double clampd(double v, double lo, double hi) { if (v < lo) return lo; if (v > hi) return hi; return v; }

int16_t dewPointCx10(int16_t tempCx10, int16_t humPctx10) {
    // Magnus formula
    double t = tempCx10 / 10.0;
    double rh = humPctx10 / 10.0;
    rh = clampd(rh, 1.0, 100.0);
    const double a = 17.62;
    const double b = 243.12; // C
    double gamma = (a * t / (b + t)) + log(rh / 100.0);
    double dp = (b * gamma) / (a - gamma);
    // round to tenths
    double v = dp * 10.0;
    if (v >= 0) return (int16_t)(v + 0.5);
    return (int16_t)(v - 0.5);
}

int16_t heatIndexCx10(int16_t tempCx10, int16_t humPctx10) {
    double tC = tempCx10 / 10.0;
    double rh = humPctx10 / 10.0;
    rh = clampd(rh, 0.0, 100.0);
    if (tC < 27.0) {
        // return temp rounded to tenths
        if (tempCx10 >= 0) return (int16_t)((tC * 10.0) + 0.5);
        return (int16_t)((tC * 10.0) - 0.5);
    }
    // NOAA Rothfusz regression (uses F)
    double tF = tC * 9.0 / 5.0 + 32.0;
    double hi = -42.379 + 2.04901523 * tF + 10.14333127 * rh
                - 0.22475541 * tF * rh - 0.00683783 * tF * tF
                - 0.05481717 * rh * rh + 0.00122874 * tF * tF * rh
                + 0.00085282 * tF * rh * rh - 0.00000199 * tF * tF * rh * rh;
    // adjustments (simplified, NOAA)
    if (rh < 13.0 && tF >= 80.0 && tF <= 112.0) {
        hi -= ((13.0 - rh) / 4.0) * sqrt((17.0 - fabs(tF - 95.0)) / 17.0);
    } else if (rh > 85.0 && tF >= 80.0 && tF <= 87.0) {
        hi += ((rh - 85.0) / 10.0) * ((87.0 - tF) / 5.0);
    }
    double hiC = (hi - 32.0) * 5.0 / 9.0;
    double v = hiC * 10.0;
    if (v >= 0) return (int16_t)(v + 0.5);
    return (int16_t)(v - 0.5);
}

Trend trendFromDelta(int16_t deltaX10, int16_t thresholdX10) {
    if (thresholdX10 < 0) thresholdX10 = (int16_t)(-thresholdX10);
    if (deltaX10 >= thresholdX10) return kTrendRising;
    if (deltaX10 <= (int16_t)(-thresholdX10)) return kTrendFalling;
    return kTrendSteady;
}

const char* trendLabel(Trend t) {
    switch (t) {
        case kTrendRising: return "rising";
        case kTrendFalling: return "falling";
        case kTrendSteady:
        default: return "steady";
    }
}

Stats computeStats(const int16_t* valuesX10, const bool* validFlags, size_t count) {
    Stats s; s.valid = false; s.minX10 = 0; s.maxX10 = 0; s.avgX10 = 0; s.count = 0;
    if (!valuesX10 || !validFlags || count == 0) return s;
    int32_t sum = 0;
    for (size_t i = 0; i < count; i++) {
        if (!validFlags[i]) continue;
        int16_t v = valuesX10[i];
        if (!s.valid) { s.valid = true; s.minX10 = v; s.maxX10 = v; }
        if (v < s.minX10) s.minX10 = v;
        if (v > s.maxX10) s.maxX10 = v;
        sum += v;
        s.count++;
    }
    if (!s.valid || s.count == 0) { s.valid = false; s.count = 0; return s; }
    // round average to nearest tenth
    int32_t avg = (sum >= 0) ? ((sum + (int32_t)s.count / 2) / (int32_t)s.count)
                             : ((sum - (int32_t)s.count / 2) / (int32_t)s.count);
    s.avgX10 = (int16_t)avg;
    return s;
}

} // namespace WeatherStation
