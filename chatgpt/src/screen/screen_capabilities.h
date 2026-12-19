#pragma once
// screen_capabilities.h — what the Display tab may offer for this build.
//
// Compile-time only (feature flags + SCREEN_TYPE + SELECTED_PACK): no display
// driver, no Arduino, so the web renderer/handler and the status core can both
// ask the same question and the answer cannot drift.
//
//   rotation  — the I2C OLED panels can be flipped 180deg; the RGB panel cannot.
//   lines     — only the generic 3-line template draws line 1/2/3 separately.
//   content   — line-3 cards; the fixed HUD/grid layouts (2.42" Rambox/HomeE32)
//               never print line 3, so there is nothing to choose.

#include "feature_flags.h"

#if ENABLE_LCD_SCREEN==1

constexpr bool screenCanRotate() { return SCREEN_TYPE != 3; }

// Percent (10..100) -> SSD1306 contrast (0..255). The contrast register IS the
// brightness: never pair it with Adafruit's dim(), which rewrites SETCONTRAST to
// 0/143 and silently undoes every value >= 32.
// Night window wraps midnight (20 -> 8): [start,24) plus [0,end).
constexpr bool screenNightActive(uint8_t hour, uint8_t start, uint8_t end) {
    return (start < end) ? (hour >= start && hour < end) : (hour >= start || hour < end);
}

constexpr uint8_t screenBrightnessToContrast(uint8_t percent) {
    return (uint8_t)(((uint16_t)(percent < 10 ? 10 : (percent > 100 ? 100 : percent)) * 255u) / 100u);
}

// Day level outside the night window; inside it the night level is used as-is.
constexpr uint8_t screenScheduledBrightness(uint8_t dayPercent, bool inNightWindow, uint8_t nightPercent) {
    return inNightWindow ? nightPercent : dayPercent;
}

// The 0.96" generic template draws line 1/2/3 separately, and the Touch7
// showStatus() takes the same three lines. The 2.42" views print their own
// fields (IP/storage/card), so a line toggle there would be a dead switch.
constexpr bool screenHasLineToggles() { return SCREEN_TYPE == 1 || SCREEN_TYPE == 3; }

// Scheduled dimming writes the OLED contrast ourselves; the 7" panel owns its
// backlight (BH1750 auto/manual), so it does not appear there.
constexpr bool screenHasNightBrightness() { return SCREEN_TYPE != 3; }

constexpr bool screenViewConsumesCards() {
#if SCREEN_TYPE == 2 && defined(SELECTED_PACK) && \
    ((SELECTED_PACK == PACK_RAMBOX) || (SELECTED_PACK == PACK_ENVIRONMENT))
    return false;
#else
    return true;
#endif
}

#endif // ENABLE_LCD_SCREEN
