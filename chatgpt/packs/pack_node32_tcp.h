#pragma once

// ── Modbus-TCP ───────────────────────────────────────────────────────────────
// Board lock:   ESP32-P4 only (forces TARGET_BOARD_P4 in user_config.h)
// System name:  Node32-TCP (Modbus-TCP gateway)
// Use case:     Industrial bridge on a PLC machine network:
//                 - Ethernet RMII (onboard PHY) for Modbus TCP master + slave :502
//                 - WiFi (on-module ESP32-C6 over SDIO) on the local network with
//                   internet, for email, scheduled reports and NTP
//                 - no RS232 module at all (UART2 pins free); the charts stay on
//                   (Modbus series)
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

#define PACK_SYSTEM_NAME   "Node32-TCP"
#define PACK_BRAND_NAME    "Node32-TCP"
#define PACK_EMAIL_SUBJECT "Node32-TCP"
#define PACK_EMOJI         "🌐"

// --- Two networks at once: Ethernet for the machine, WiFi for the internet ---
#undef ENABLE_WIFI
#define ENABLE_WIFI 1
#undef ENABLE_ETHERNET
#define ENABLE_ETHERNET 1

// --- Passive network sniffer skeleton (T6 Fase 1) ---
#undef ENABLE_NET_SNIFFER
#define ENABLE_NET_SNIFFER 1

// --- RS232: no transceiver on this pack, and the module is not compiled in.
//     ENABLE_RS232 0 keeps its Home button, /rs232 route and UART2 out of the
//     binary (P4 CNC / CAM do the same). Task stacks must not land in the P4
//     TCM heap for this to boot: see src/p4_heap_layout.cpp.
#undef ENABLE_RS232
#define ENABLE_RS232 0
#undef ENABLE_SCHEDULER
#define ENABLE_SCHEDULER 1
// Daily reboot slots are decoupled from the scheduler (same as the Waveshare pack).
#undef ENABLE_DAILY_REBOOT
#define ENABLE_DAILY_REBOOT 1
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
#undef ENABLE_S7_CLIENT
#define ENABLE_S7_CLIENT 1   // fallback protocol for PLCs that cannot run MB_SERVER
#undef ENABLE_OMRON_CLIENT
#define ENABLE_OMRON_CLIENT 1   // Omron FINS/TCP (9600), same device model
#undef ENABLE_FTP_CLIENT
#define ENABLE_FTP_CLIENT 1
#undef ENABLE_PAGE_FTP
#define ENABLE_PAGE_FTP 1

// --- No Telnet in this pack (no raw log socket on the machine network) ---
#undef ENABLE_TELNET
#define ENABLE_TELNET 0

// --- USB pen on the Type-A port (CH334F hub, port 0) ---
// Host on the native IDF usb_host stack (PHY1/Type-A); the pen is a FAT32 day-file sink
// and shares the host stack usb_host_manager already runs. MSC transport in
// usb_msc_storage.cpp (native BOT/SCSI), stacks of the host tasks in PSRAM.
#undef ENABLE_USB_HOST
#define ENABLE_USB_HOST 1
#undef ENABLE_USB_MSC_STORAGE
#define ENABLE_USB_MSC_STORAGE 1
#undef ENABLE_DUALFILE
#define ENABLE_DUALFILE 1  // Dual File button on /files (P4 packs with File Explorer)

// --- Build guard: this pack only exists for the ESP32-P4 board profile ---
#if !defined(TARGET_BOARD_P4) || TARGET_BOARD_P4 != 1
#error "PACK_NODE32_TCP is fixed to TARGET_BOARD_P4 (ESP32-P4 only)."
#endif
