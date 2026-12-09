#pragma once

// ── Modbus-P4 ───────────────────────────────────────────────────────────────
// Board lock:   ESP32-P4 only (forces TARGET_BOARD_P4 in user_config.h)
// System name:  Modbus-P4
// Use case:     Industrial bridge on a PLC machine network:
//                 - Ethernet RMII (onboard PHY) for Modbus TCP master + slave :502
//                 - WiFi (on-module ESP32-C6 over SDIO) on the local network with
//                   internet, for email, scheduled reports and NTP
//                 - RS232 compiled only as a P4 boot workaround (runtime off,
//                   UART2 pins free); the charts stay on (Modbus series)
//               Both networks run at the same time: Modbus reaches the PLC on the
//               Ethernet subnet by destination, email/reports leave through the
//               WiFi default route. Keep the PLC VLAN without a gateway.
// Home page:    Modules: Modbus TCP, Modbus Live (once configured),
//               Data Chart Monitoring (Modbus series). Monitoring: Data Reception, File Explorer,
//               Status. Recipients & Alerts. Commands. Networks: Wi-Fi, Ethernet,
//               Email, FTP Upload (no "Outras Redes"). No API Reference button.
// Board facts:  Waveshare ESP32-P4-Module-DEV-KIT (32 MB PSRAM). No RS232 and no
//               RS485 transceiver in this pack (UART1 GPIO22/23 is free; DB25 and
//               Sniffer cannot be enabled in the same build). The charts page
//               stays on and is fed by the Modbus series.
//
// Flags not listed here follow user_config.h / config_defaults.h.

#define PACK_SYSTEM_NAME   "Modbus-P4"
#define PACK_BRAND_NAME    "Modbus-P4"
#define PACK_EMAIL_SUBJECT "Modbus-P4"
#define PACK_EMOJI         "🔌"

// --- Two networks at once: Ethernet for the machine, WiFi for the internet ---
#undef ENABLE_WIFI
#define ENABLE_WIFI 1
#undef ENABLE_ETHERNET
#define ENABLE_ETHERNET 1

// --- RS232: no transceiver on this pack, so the pack hides it (no Home button,
//     /rs232 answers 404). The module stays COMPILED but runtime-off: removing
//     it from the binary makes this P4 build assert in initArduino()
//     (nvs_flash_init_partition → cache_utils.c esp_task_stack_is_sane_cache_disabled,
//     reproduced 2026-12-09 with a full chip erase). Still needs a platform fix.
#undef ENABLE_RS232
#define ENABLE_RS232 1
#ifndef PACK_NO_RS232_PAGE
#define PACK_NO_RS232_PAGE 1   // hide the module UI + routes in this pack
#endif
#undef ENABLE_RS232_CHARTS
#define ENABLE_RS232_CHARTS 1   // charts page + Modbus .chart series

// --- Modbus TCP only (over Ethernet and/or WiFi): master + slave on :502 ---
#undef ENABLE_MODBUS
#define ENABLE_MODBUS 1
#undef ENABLE_MODBUS_TCP
#define ENABLE_MODBUS_TCP 1
#undef ENABLE_MODBUS_RTU
#define ENABLE_MODBUS_RTU 0
#undef ENABLE_MODBUS_SLAVE
#define ENABLE_MODBUS_SLAVE 1

// --- Not on this board / not in this use case ---
#undef ENABLE_LCD_SCREEN
#define ENABLE_LCD_SCREEN 0
#undef ENABLE_STRUCTURES_PAGE
#define ENABLE_STRUCTURES_PAGE 0

// --- FTP Upload replaces "Outras Redes" on this pack's home page ---
#undef ENABLE_FTP_CLIENT
#define ENABLE_FTP_CLIENT 1
#undef ENABLE_PAGE_FTP
#define ENABLE_PAGE_FTP 1

// --- No Telnet in this pack (no raw log socket on the machine network) ---
#undef ENABLE_TELNET
#define ENABLE_TELNET 0

// --- Build guard: this pack only exists for the ESP32-P4 board profile ---
#if !defined(TARGET_BOARD_P4) || TARGET_BOARD_P4 != 1
#error "PACK_P4_MODBUS is fixed to TARGET_BOARD_P4 (ESP32-P4 only)."
#endif
