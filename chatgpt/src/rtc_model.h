#pragma once
// rtc_model.h — common I2C RTC model ids + pure BCD/UTC helpers (host-testable).
// All supported modules are 4-pin I2C breakout boards wired to the same header
// (VCC/GND/SDA/SCL); model-specific registers/address are handled by the driver.
#include <stddef.h>
#include <stdint.h>
#include <time.h>

enum : uint8_t {
    RTC_MODEL_NONE    = 0,
    RTC_MODEL_DS3231  = 1,   // DS3231 / ZS-042 / Keyestudio KS0039 — I2C 0x68
    RTC_MODEL_DS1307  = 2,   // DS1307 Tiny RTC — I2C 0x68
    RTC_MODEL_PCF8563 = 3,   // PCF8563 / PCF8563T — I2C 0x51
    RTC_MODEL_MAX     = RTC_MODEL_PCF8563
};

static inline uint8_t rtcModelAddr(uint8_t model) {
    if (model == RTC_MODEL_DS3231 || model == RTC_MODEL_DS1307) return 0x68u;
    if (model == RTC_MODEL_PCF8563) return 0x51u;
    return 0u;
}

static inline bool rtcModelSupported(uint8_t model) {
    return model >= RTC_MODEL_DS3231 && model <= RTC_MODEL_MAX;
}

static inline uint8_t rtcBcdToDec(uint8_t b) {
    return (uint8_t)((b >> 4) * 10u + (b & 0x0Fu));
}

static inline uint8_t rtcDecToBcd(uint8_t d) {
    return (uint8_t)(((d / 10u) << 4) | (d % 10u));
}

// 24h BCD hour register: bit6=1 means 12h mode (bit5 AM/PM).
static inline uint8_t rtcDecodeHour(uint8_t raw) {
    if ((raw & 0x40u) == 0u) return rtcBcdToDec(raw & 0x3Fu);
    uint8_t h = rtcBcdToDec(raw & 0x1Fu);
    if (h == 12u) h = 0u;
    if (raw & 0x20u) h += 12u;
    return h;
}

// DS3231 stores 2000-2099; values below 2020 mean never set / battery lost.
static inline bool rtcTmValid(const struct tm* t) {
    return t && t->tm_year >= 120 && t->tm_year <= 199;
}

static inline time_t rtcTmToUtcEpoch(const struct tm* t) {
    if (!t) return (time_t)0;
    int y = t->tm_year + 1900;
    unsigned m = (unsigned)(t->tm_mon + 1);
    if (m <= 2u) { y--; m += 12u; }
    const int era = (y >= 0 ? y : y - 399) / 400;
    const unsigned yoe = (unsigned)(y - era * 400);
    const unsigned doy = (153u * (m > 2u ? m - 3u : m + 9u) + 2u) / 5u +
                         (unsigned)t->tm_mday - 1u;
    const unsigned doe = yoe * 365u + yoe / 4u - yoe / 100u + doy;
    const int days = era * 146097 + (int)doe - 719468;
    return (time_t)days * 86400 + (time_t)t->tm_hour * 3600 +
           (time_t)t->tm_min * 60 + (time_t)t->tm_sec;
}
