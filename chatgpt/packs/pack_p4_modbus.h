#pragma once

// ── Modbus-P4 ───────────────────────────────────────────────────────────────
// Board lock:   ESP32-P4 only (forces TARGET_BOARD_P4 in user_config.h)
// System name:  Modbus-P4
// Use case:     Industrial bridge on a PLC machine network:
//                 - Ethernet RMII (onboard PHY) for Modbus TCP master + slave :502
//                 - RS232 UART2 (GPIO20 RX / GPIO21 TX) to the machine
//                 - WiFi (on-module ESP32-C6 over SDIO) on the local network with
//                   internet, for email, scheduled reports and NTP
//               Both networks run at the same time: Modbus reaches the PLC on the
//               Ethernet subnet by destination, email/reports leave through the
//               WiFi default route. Keep the PLC VLAN without a gateway.
// Home page:    Modules: Porta RS232, Modbus TCP, Modbus Live (once configured),
//               Data Chart Monitoring. Monitoring: Data Reception, File Explorer,
//               Status. Recipients & Alerts. Commands. Networks: Wi-Fi, Ethernet,
//               Email, FTP Upload (no "Outras Redes"). No API Reference button.
// Board facts:  Waveshare ESP32-P4-Module-DEV-KIT (32 MB PSRAM). RS232 is an
//               external MAX3232 on GPIO20/21. There is no RS485 transceiver on
//               this board, so Modbus RTU stays off and UART1 (GPIO22/23) stays
//               free; DB25 and Sniffer cannot be enabled in the same build (UART1).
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

// --- RS232: UART2, GPIO20 RX / GPIO21 TX ---
#undef ENABLE_RS232
#define ENABLE_RS232 1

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
