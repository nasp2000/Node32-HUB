// rtc_ds3231.cpp
// DS3231 I2C real-time clock driver (native + runtime-configurable).

#include "rtc_ds3231.h"

#if (defined(BOARD_HAS_DS3231) && BOARD_HAS_DS3231 == 1) || \
    (defined(BOARD_HAS_RTC_CONFIG) && BOARD_HAS_RTC_CONFIG == 1)

#include <Wire.h>
#include <time.h>
#include <string.h>
#include <sys/time.h>
#include <esp_sntp.h>
#include "sd_layout.h"   // clockReady()
#if defined(TARGET_BOARD_S3_TOUCH7) && TARGET_BOARD_S3_TOUCH7==1
#endif

#if defined(BOARD_HAS_DS3231) && BOARD_HAS_DS3231 == 1
#define RTC_IS_NATIVE 1
#else
#define RTC_IS_NATIVE 0
#endif
#if defined(BOARD_HAS_RTC_CONFIG) && BOARD_HAS_RTC_CONFIG == 1
#define RTC_IS_CONFIGURABLE 1
#else
#define RTC_IS_CONFIGURABLE 0
#endif

#if defined(TARGET_BOARD_S3_TOUCH7) && TARGET_BOARD_S3_TOUCH7==1
#define RTC_WIRE Wire1
#else
#define RTC_WIRE Wire
#endif

#ifndef RTC_CONFIG_SDA_PIN
  #ifdef LCD_SDA
    #define RTC_CONFIG_SDA_PIN LCD_SDA
  #else
    #define RTC_CONFIG_SDA_PIN 42
  #endif
#endif
#ifndef RTC_CONFIG_SCL_PIN
  #ifdef LCD_SCL
    #define RTC_CONFIG_SCL_PIN LCD_SCL
  #else
    #define RTC_CONFIG_SCL_PIN 41
  #endif
#endif

static bool s_enabled = false;
static bool s_present = false;
static bool s_cbRegistered = false;
static uint8_t s_model = RTC_MODEL_NONE;

static void rtcPinsForModel(uint8_t model, int* sda, int* scl) {
    // DS3231, DS1307 and PCF8563 breakouts share the same 4-pin I2C header
    // (VCC/GND/SDA/SCL). A model needing other pins overrides here per board.
    (void)model;
    *sda = RTC_CONFIG_SDA_PIN;
    *scl = RTC_CONFIG_SCL_PIN;
}

static bool rtcProbe(uint8_t model) {
    const uint8_t addr = rtcModelAddr(model);
    if (!addr) return false;
    RTC_WIRE.beginTransmission(addr);
    return RTC_WIRE.endTransmission() == 0;
}

bool rtcPresent() { return s_enabled && s_present; }

static bool rtcReadPcf8563(struct tm* dest) {
    const uint8_t addr = rtcModelAddr(RTC_MODEL_PCF8563);
    RTC_WIRE.beginTransmission(addr);
    RTC_WIRE.write(0x02);
    if (RTC_WIRE.endTransmission(false) != 0) return false;
    if (RTC_WIRE.requestFrom((uint8_t)addr, (uint8_t)7) < 7) return false;
    uint8_t secRaw = RTC_WIRE.read();
    uint8_t min    = rtcBcdToDec(RTC_WIRE.read() & 0x7F);
    uint8_t hour   = rtcBcdToDec(RTC_WIRE.read() & 0x3F);
    uint8_t mday   = rtcBcdToDec(RTC_WIRE.read() & 0x3F);
    uint8_t wday   = RTC_WIRE.read() & 0x07;
    uint8_t monRaw = RTC_WIRE.read();
    uint8_t yr     = rtcBcdToDec(RTC_WIRE.read());
    if (secRaw & 0x80u) return false;   // VL: low voltage / time not reliable
    const uint8_t mon = rtcBcdToDec(monRaw & 0x1F);
    const bool century1900 = (monRaw & 0x80u) != 0u;
    memset(dest, 0, sizeof(struct tm));
    dest->tm_sec  = rtcBcdToDec(secRaw & 0x7F);
    dest->tm_min  = min;
    dest->tm_hour = hour;
    dest->tm_mday = mday;
    dest->tm_wday = wday;
    dest->tm_mon  = mon - 1;
    dest->tm_year = century1900 ? (int)yr : (int)yr + 100;
    return true;
}

static bool rtcWritePcf8563(const struct tm* src) {
    const uint8_t addr = rtcModelAddr(RTC_MODEL_PCF8563);
    const int year = src->tm_year + 1900;
    const uint8_t y2 = (uint8_t)((year >= 2000 && year <= 2099) ? (year - 2000) : 0);
    const uint8_t mon = (uint8_t)((src->tm_mon + 1) & 0x1F);   // century=0 => 2000+
    RTC_WIRE.beginTransmission(addr);                          // CONTROL1: clear STOP, run
    RTC_WIRE.write(0x00);
    RTC_WIRE.write(0x00);
    if (RTC_WIRE.endTransmission() != 0) return false;
    RTC_WIRE.beginTransmission(addr);
    RTC_WIRE.write(0x02);
    RTC_WIRE.write(rtcDecToBcd((uint8_t)src->tm_sec));          // bit7=0 clears VL
    RTC_WIRE.write(rtcDecToBcd((uint8_t)src->tm_min));
    RTC_WIRE.write(rtcDecToBcd((uint8_t)src->tm_hour));
    RTC_WIRE.write(rtcDecToBcd((uint8_t)src->tm_mday));
    RTC_WIRE.write((uint8_t)(src->tm_wday & 0x07));
    RTC_WIRE.write(rtcDecToBcd(mon));
    RTC_WIRE.write(rtcDecToBcd(y2));
    return RTC_WIRE.endTransmission() == 0;
}

bool rtcRead(struct tm* dest) {
    if (!dest || !s_enabled || !s_present || !s_model) return false;
    if (s_model == RTC_MODEL_PCF8563) return rtcReadPcf8563(dest);
    const uint8_t addr = rtcModelAddr(s_model);
    RTC_WIRE.beginTransmission(addr);
    RTC_WIRE.write(0x00);
    if (RTC_WIRE.endTransmission(false) != 0) return false;
    if (RTC_WIRE.requestFrom((uint8_t)addr, (uint8_t)7) < 7) return false;

    uint8_t secRaw = RTC_WIRE.read();
    uint8_t min    = rtcBcdToDec(RTC_WIRE.read() & 0x7F);
    uint8_t hour   = rtcDecodeHour(RTC_WIRE.read());
    uint8_t wday   = RTC_WIRE.read();
    uint8_t mday   = rtcBcdToDec(RTC_WIRE.read() & 0x3F);
    uint8_t mon    = rtcBcdToDec(RTC_WIRE.read() & 0x1F);
    uint8_t yr     = rtcBcdToDec(RTC_WIRE.read());
    if (s_model == RTC_MODEL_DS1307 && (secRaw & 0x80u)) return false;   // CH: stopped

    memset(dest, 0, sizeof(struct tm));
    dest->tm_sec  = rtcBcdToDec(secRaw & 0x7F);
    dest->tm_min  = min;
    dest->tm_hour = hour;
    dest->tm_wday = (wday >= 1u && wday <= 7u) ? (int)(wday - 1u) : 0;
    dest->tm_mday = mday;
    dest->tm_mon  = mon - 1;
    dest->tm_year = yr + 100;
    return true;
}

bool rtcWrite(const struct tm* src) {
    if (!src || !s_enabled || !s_present || !s_model) return false;
    if (s_model == RTC_MODEL_PCF8563) return rtcWritePcf8563(src);
    const uint8_t addr = rtcModelAddr(s_model);
    RTC_WIRE.beginTransmission(addr);
    RTC_WIRE.write(0x00);
    RTC_WIRE.write(rtcDecToBcd((uint8_t)src->tm_sec));
    RTC_WIRE.write(rtcDecToBcd((uint8_t)src->tm_min));
    RTC_WIRE.write(rtcDecToBcd((uint8_t)src->tm_hour));
    RTC_WIRE.write(rtcDecToBcd((uint8_t)(src->tm_wday + 1)));
    RTC_WIRE.write(rtcDecToBcd((uint8_t)src->tm_mday));
    RTC_WIRE.write(rtcDecToBcd((uint8_t)(src->tm_mon + 1)));
    RTC_WIRE.write(rtcDecToBcd((uint8_t)(src->tm_year - 100)));
    return RTC_WIRE.endTransmission() == 0;
}

bool rtcApplyToSystem() {
    struct tm t;
    if (!rtcRead(&t)) return false;
    if (!rtcTmValid(&t)) {
        Serial.printf("[RTC] DS3231 skipped: year %d < 2020 (RTC not set)\n", t.tm_year + 1900);
        return false;
    }
    struct timeval tv;
    tv.tv_sec  = rtcTmToUtcEpoch(&t);
    tv.tv_usec = 0;
    settimeofday(&tv, nullptr);
    Serial.printf("[RTC] DS3231: system time set to %04d-%02d-%02d %02d:%02d:%02d UTC\n",
        t.tm_year + 1900, t.tm_mon + 1, t.tm_mday,
        t.tm_hour, t.tm_min, t.tm_sec);
    return true;
}

bool rtcSyncFromSystem() {
    if (!s_enabled || !s_present) return false;
    const time_t now = time(nullptr);
    if (!sd_layout::clockReady(now)) return false;
    struct tm utc;
    gmtime_r(&now, &utc);
    return rtcWrite(&utc);
}

// SNTP notification callback (lwIP task context): fast, no allocation.
static void _rtcSntpCallback(struct timeval* tv) {
    if (!s_enabled || !s_present) return;
    struct tm utc;
    gmtime_r(&tv->tv_sec, &utc);
    if (rtcWrite(&utc)) {
        Serial.printf("[RTC] DS3231 updated from NTP: %04d-%02d-%02d %02d:%02d:%02d UTC\n",
            utc.tm_year + 1900, utc.tm_mon + 1, utc.tm_mday,
            utc.tm_hour, utc.tm_min, utc.tm_sec);
    } else {
        Serial.println("[RTC] DS3231 NTP write-back FAILED (I2C error)");
    }
}

void rtcBegin() {
#if RTC_IS_NATIVE
#if defined(TARGET_BOARD_S3_TOUCH7) && TARGET_BOARD_S3_TOUCH7==1
    Serial.println(F("[RTC] local I2C disabled on TOUCH7 (shared bus)"));
    s_enabled = false;
    s_present = false;
    return;
#endif
    s_enabled = true;
    s_model = RTC_MODEL_DS3231;
    const int sda = RTC_CONFIG_SDA_PIN;
    const int scl = RTC_CONFIG_SCL_PIN;
    RTC_WIRE.begin(sda, scl);
    s_present = rtcProbe(s_model);
    if (!s_present) {
        Serial.printf("[RTC] DS3231 NOT found (SDA=%d SCL=%d addr=0x%02X)\n", sda, scl, rtcModelAddr(s_model));
        return;
    }
    Serial.printf("[RTC] DS3231 detected (SDA=%d SCL=%d)\n", sda, scl);
    if (!s_cbRegistered) {
        sntp_set_time_sync_notification_cb(_rtcSntpCallback);
        s_cbRegistered = true;
    }
    rtcApplyToSystem();
#else
    // Configurable packs use rtcApplyConfig() from config load/POST.
#endif
}

void rtcApplyConfig(bool enabled, uint8_t model) {
#if RTC_IS_CONFIGURABLE
    s_enabled = enabled;
    s_model = enabled ? model : RTC_MODEL_NONE;
    s_present = false;
    if (!enabled) {
        Serial.println(F("[RTC] disabled by config"));
        return;
    }
    if (!rtcModelSupported(model)) {
        Serial.printf("[RTC] unsupported model %u\n", (unsigned)model);
        return;
    }
    int sda = 0, scl = 0;
    rtcPinsForModel(model, &sda, &scl);
    RTC_WIRE.begin(sda, scl);
    s_present = rtcProbe(model);
    if (!s_present) {
        Serial.printf("[RTC] model %u NOT found (SDA=%d SCL=%d addr=0x%02X)\n",
                      (unsigned)model, sda, scl, rtcModelAddr(model));
        return;
    }
    Serial.printf("[RTC] model %u detected (SDA=%d SCL=%d)\n", (unsigned)model, sda, scl);
    if (!s_cbRegistered) {
        sntp_set_time_sync_notification_cb(_rtcSntpCallback);
        s_cbRegistered = true;
    }
    const time_t now = time(nullptr);
    if (!sd_layout::clockReady(now)) {
        rtcApplyToSystem();       // offline/unset clock: RTC seeds system time
    } else {
        rtcSyncFromSystem();      // valid time (NTP/manual/RTC): keep RTC updated
    }
#else
    (void)enabled;
    (void)model;
#endif
}

#endif // BOARD_HAS_DS3231 || BOARD_HAS_RTC_CONFIG
