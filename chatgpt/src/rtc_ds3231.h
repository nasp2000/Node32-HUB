// rtc_ds3231.h
// DS3231 I2C real-time clock driver.
//  - Native boards (BOARD_HAS_DS3231): battery RTC always active, no UI.
//  - Configurable external RTC packs (BOARD_HAS_RTC_CONFIG, e.g. P4 NODE32_TCP):
//    runtime enable + model from /printer#language; pins per board (PINOUT.html).
// Model ids/helpers live in rtc_model.h.

#pragma once
#include "feature_flags.h"
#include "rtc_model.h"

#if (defined(BOARD_HAS_DS3231) && BOARD_HAS_DS3231 == 1) || \
    (defined(BOARD_HAS_RTC_CONFIG) && BOARD_HAS_RTC_CONFIG == 1)

#include <Arduino.h>
#include <time.h>

// Native auto path (BOARD_HAS_DS3231): probe + SNTP write-back + apply time.
void rtcBegin();

// Configurable path (BOARD_HAS_RTC_CONFIG): enable/disable + model at runtime.
// Applies RTC time if the system clock is still unset; otherwise seeds RTC from system.
void rtcApplyConfig(bool enabled, uint8_t model);

// Return true if the active RTC was detected and is enabled.
bool rtcPresent();

// Read current UTC time from registers into dest.
bool rtcRead(struct tm* dest);

// Write UTC time to registers (no-op/false when disabled or absent).
bool rtcWrite(const struct tm* src);

// Write current system UTC time (if >= 2020) to the active RTC.
bool rtcSyncFromSystem();

// Apply RTC time to the ESP32 system clock; skips years < 2020.
bool rtcApplyToSystem();

#endif // BOARD_HAS_DS3231 || BOARD_HAS_RTC_CONFIG
