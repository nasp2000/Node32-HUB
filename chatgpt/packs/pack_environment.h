#pragma once

// ── HomeE32 ───────────────────────────────────────────────────────────────────
// Board lock:   ESP32-S3 N16R8 only
// System name:  HomeE32
// AP SSID:      NODE32-HUB
// Branding:     enabled, emoji 🌡️, name "HomeE32"
// Access page:  NOT restricted
//
// Features ON:  WIFI, WIFI_WEB_SERVER, NTP, OTA, HTTP_BASIC_AUTH, SMTP,
//               FILESYSTEM, LCD_SCREEN, PAGE_MONITOR, PAGE_ACCESS,
//               PAGE_FILES, PAGE_COMMANDS, PAGE_RECIPIENTS, RS232, SCHEDULER,
//               AHT20_BMP280, MQ135
// Storage:      LittleFS on flash (no TF socket on the N16R8 profile) — the
//               sensor/chart history persists there at the same paths.
// Features OFF: ETHERNET, MDNS, GOOGLE_EMAIL, PAGE_SDCARD, STRUCTURES_PAGE,
//               API_REFERENCE_PAGE, DB25, SNIFFER, IPG_LASER, UNIKON, CAMERA,
//               MODBUS*, CAN, TELNET, DEBUG_LOGS, ASYNC_WEBSOCKET,
//               HX711, INA226, SOUND, MAX31865, PROXIMITY, UDA1334A
// Home page:    RS232 button, AHT20 button, MQ135 button, Monitor button
// Custom pages: AHT20/BMP280 chart, MQ135 chart
// ─────────────────────────────────────────────────────────────────────────────
#define PACK_SYSTEM_NAME "HomeE32"
#define PACK_BRAND_NAME "HomeE32"
#define PACK_EMAIL_SUBJECT "HomeE32"
#define PACK_EMOJI "🌡️"

#if (defined(TARGET_BOARD_8DI8DO_POE) && TARGET_BOARD_8DI8DO_POE==1) || \
    (defined(TARGET_BOARD_P4) && TARGET_BOARD_P4==1) || \
    (defined(TARGET_BOARD_S3_CAM) && TARGET_BOARD_S3_CAM==1)
#error "PACK_ENVIRONMENT is fixed to ESP32-S3 N16R8 class builds (env n16r8). Disable TARGET_BOARD_8DI8DO_POE/TARGET_BOARD_P4/TARGET_BOARD_S3_CAM."
#endif

#undef ENABLE_WIFI
#define ENABLE_WIFI 1
#undef ENABLE_WIFI_WEB_SERVER
#define ENABLE_WIFI_WEB_SERVER 1

#undef ENABLE_ETHERNET
#define ENABLE_ETHERNET 0

#undef ENABLE_NTP
#define ENABLE_NTP 1

#undef ENABLE_OTA
#define ENABLE_OTA 1

#undef ENABLE_HTTP_BASIC_AUTH
#define ENABLE_HTTP_BASIC_AUTH 1
#undef ENABLE_ASYNC_WEBSOCKET
#define ENABLE_ASYNC_WEBSOCKET 0

#undef ENABLE_SMTP
#define ENABLE_SMTP 1
#undef ENABLE_GOOGLE_EMAIL
#define ENABLE_GOOGLE_EMAIL 0

#undef ENABLE_FILESYSTEM
#define ENABLE_FILESYSTEM 1
// Storage profile: the N16R8 devkit has no TF socket, so ENABLE_SDCARD keeps
// the board default (0) and every telemetry sink hands over to LittleFS via
// sdcardShouldUseSD() at the identical path. A carrier with a socket wired on
// 39/38/40 opts in with `#define ENABLE_SDCARD 1` in user_config.h STEP 1
// (STEP 1 is read before the board defaults, so the user value wins).

#undef ENABLE_LCD_SCREEN
#define ENABLE_LCD_SCREEN 1

#undef ENABLE_PAGE_MONITOR
#define ENABLE_PAGE_MONITOR 1
#undef ENABLE_PAGE_FILES
#define ENABLE_PAGE_FILES 1
#undef ENABLE_PAGE_SDCARD
#define ENABLE_PAGE_SDCARD 1  // Tarefa 7: precisa de página Configurar Armazenamento
#undef ENABLE_PAGE_COMMANDS
#define ENABLE_PAGE_COMMANDS 1
#undef ENABLE_PAGE_RECIPIENTS
#define ENABLE_PAGE_RECIPIENTS 1
#undef ENABLE_PAGE_ALERTS
#define ENABLE_PAGE_ALERTS 1

#undef ENABLE_STRUCTURES_PAGE
#define ENABLE_STRUCTURES_PAGE 0
#undef ENABLE_API_REFERENCE_PAGE
#define ENABLE_API_REFERENCE_PAGE 0

#undef ENABLE_RS232
#define ENABLE_RS232 0
#undef ENABLE_RS232_XONXOFF
#define ENABLE_RS232_XONXOFF 0
#undef ENABLE_DB25
#define ENABLE_DB25 0
#undef ENABLE_SNIFFER
#define ENABLE_SNIFFER 0

#undef ENABLE_IPG_LASER
#define ENABLE_IPG_LASER 0
#undef ENABLE_UNIKON
#define ENABLE_UNIKON 0
#undef ENABLE_CAMERA
#define ENABLE_CAMERA 0

#undef ENABLE_MODBUS
#define ENABLE_MODBUS 0
#undef ENABLE_MODBUS_RTU
#define ENABLE_MODBUS_RTU 0
#undef ENABLE_MODBUS_TCP
#define ENABLE_MODBUS_TCP 0
#undef ENABLE_MODBUS_SLAVE
#define ENABLE_MODBUS_SLAVE 0
#undef ENABLE_CAN
#define ENABLE_CAN 0

#undef ENABLE_AHT20_BMP280
#define ENABLE_AHT20_BMP280 1
#undef ENABLE_MQ135
#define ENABLE_MQ135 1
#undef ENABLE_HX711
#define ENABLE_HX711 0
#undef ENABLE_INA226
#define ENABLE_INA226 0
#undef ENABLE_SOUND_SENSOR
#define ENABLE_SOUND_SENSOR 0
#undef ENABLE_MAX31865
#define ENABLE_MAX31865 0
#undef ENABLE_PROXIMITY
#define ENABLE_PROXIMITY 0
#undef ENABLE_UDA1334A
#define ENABLE_UDA1334A 0

#undef ENABLE_TELNET
#define ENABLE_TELNET 0
#undef ENABLE_DEBUG_LOGS
#define ENABLE_DEBUG_LOGS 0
#undef ENABLE_SCHEDULER
#define ENABLE_SCHEDULER 1
