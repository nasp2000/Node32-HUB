#pragma once

#include "feature_flags.h"
#include <stdint.h>
#include <stddef.h>

#ifndef ENABLE_USBIP_SERVER
#define ENABLE_USBIP_SERVER 0
#endif

#if ENABLE_USBIP_SERVER == 1

struct UsbIpServerStats {
    bool running;
    uint16_t listen_port;
    uint32_t accepted_clients;
    uint32_t active_clients;
    uint32_t rx_bytes;
    uint32_t tx_bytes;
    uint32_t rx_bytes_per_sec;
    uint32_t tx_bytes_per_sec;
    bool devices_dirty;
};

struct UsbIpRuntimeConfig {
    bool enabled;
    uint16_t listen_port;
    uint16_t recv_timeout_ms;
    uint16_t in_wait_timeout_ms;
    bool read_only;
};

// Start the lightweight USB/IP TCP server task (port 3240).
void usbipServerBegin();

// Periodic maintenance hook (currently no-op, kept for module parity).
void usbipServerUpdate();

// Stop server task and close listening/client sockets.
void usbipServerStop();

// Return true while the server task is running.
bool usbipServerIsRunning();

// Return a snapshot of runtime counters.
UsbIpServerStats usbipServerGetStats();

// Runtime configuration getters/setters.
UsbIpRuntimeConfig usbipServerGetRuntimeConfig();
void usbipServerSetRuntimeConfig(const UsbIpRuntimeConfig& cfg);

// Client IP allowlist (comma-separated IPv4 / CIDR); empty = allow all.
void usbipServerSetAllowedClients(const char* csv);
// Device export blocklist (comma-separated hex VID:PID); empty = export all.
void usbipServerSetBlockedDevices(const char* csv);
bool usbipServerIsDeviceExported(uint16_t vid, uint16_t pid);
// Close every connected USB/IP client socket (returns count signalled).
uint32_t usbipServerDisconnectClients();
// Copy the active IMPORT session IP/busid (empty when idle).
void usbipServerGetActiveImport(char* ipOut, size_t ipCap, char* busidOut, size_t busidCap);

#else

struct UsbIpServerStats {
    bool running;
    uint16_t listen_port;
    uint32_t accepted_clients;
    uint32_t active_clients;
    uint32_t rx_bytes;
    uint32_t tx_bytes;
    uint32_t rx_bytes_per_sec;
    uint32_t tx_bytes_per_sec;
    bool devices_dirty;
};

struct UsbIpRuntimeConfig {
    bool enabled;
    uint16_t listen_port;
    uint16_t recv_timeout_ms;
    uint16_t in_wait_timeout_ms;
    bool read_only;
};

static inline void usbipServerBegin() {}
static inline void usbipServerUpdate() {}
static inline void usbipServerStop() {}
static inline bool usbipServerIsRunning() { return false; }
static inline UsbIpServerStats usbipServerGetStats() { return {}; }
static inline UsbIpRuntimeConfig usbipServerGetRuntimeConfig() { return {false, 3240, 1200, 220, false}; }
static inline void usbipServerSetRuntimeConfig(const UsbIpRuntimeConfig&) {}
static inline void usbipServerSetAllowedClients(const char*) {}
static inline void usbipServerSetBlockedDevices(const char*) {}
static inline bool usbipServerIsDeviceExported(uint16_t, uint16_t) { return true; }
static inline uint32_t usbipServerDisconnectClients() { return 0; }
static inline void usbipServerGetActiveImport(char* ipOut, size_t ipCap, char* busidOut, size_t busidCap) {
    if (ipOut && ipCap) ipOut[0] = '\0';
    if (busidOut && busidCap) busidOut[0] = '\0';
}

#endif
