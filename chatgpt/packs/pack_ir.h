#pragma once

// ── Node32-IR ────────────────────────────────────────────────────────────────
// IR climate controller + weather station (Haier / Beko only).
// Own MIT encoder/decoder (NEC + raw timings). No external IR libraries.
// Pins: IR_TX=GPIO4 (RMT TX, 38 kHz carrier), IR_RX=GPIO5 (capture).

#define PACK_SYSTEM_NAME   "Node32-IR"
#define PACK_BRAND_NAME    "Node32-IR"
#define PACK_EMAIL_SUBJECT "Node32-IR"
#define PACK_EMOJI         "❄️"

#ifndef IR_TX_PIN
#define IR_TX_PIN 4
#endif
#ifndef IR_RX_PIN
#define IR_RX_PIN 5
#endif

#undef ENABLE_IR_CLIMATE
#define ENABLE_IR_CLIMATE 1
#undef ENABLE_IR_SCHEDULE
#define ENABLE_IR_SCHEDULE 1
#undef ENABLE_WEATHER_STATION
#define ENABLE_WEATHER_STATION 1
#undef ENABLE_PAGE_WEATHER
#define ENABLE_PAGE_WEATHER 1
#undef ENABLE_AHT20_BMP280
#define ENABLE_AHT20_BMP280 1
#undef ENABLE_LCD_SCREEN
#define ENABLE_LCD_SCREEN 0 // Node32-IR has no OLED screen

#undef ENABLE_PAGE_IR
#define ENABLE_PAGE_IR 1
