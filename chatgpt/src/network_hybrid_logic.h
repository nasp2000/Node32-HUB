#pragma once

// Pure hybrid-WiFi state/retry logic shared by the manager and native tests.

enum WiFiHybridState {
    HYBRID_STA_CONNECTING = 0, // Known network nearby: AP off, connecting/retrying STA
    HYBRID_STA_ONLY = 1,       // STA connected, AP off
    HYBRID_AP_ONLY = 2         // No known network nearby: AP active, periodic scan
};

inline const char* wifiHybridStateName(int state) {
    switch (state) {
        case HYBRID_STA_CONNECTING: return "STA_CONNECTING";
        case HYBRID_STA_ONLY:       return "STA_ONLY";
        case HYBRID_AP_ONLY:        return "AP_ONLY";
        default:                    return "UNKNOWN";
    }
}

// Credentials a STA (re)connect attempt should use, in priority order.
enum WiFiRetrySource {
    WIFI_RETRY_NONE = 0,
    WIFI_RETRY_BEST_SCAN,
    WIFI_RETRY_SAVED_FIRST,
    WIFI_RETRY_LEGACY
};

// Most-used saved network wins; strength only breaks ties between equal usage.
inline long long wifiNetworkScore(int connectionCount, int rssi) {
    return (long long)connectionCount * 1000000LL + (long long)rssi;
}

// P4 has no safe runtime C6 re-init; reboot after 2 consecutive failed AP cycles.
inline bool wifiP4ResetNeedsReboot(unsigned int failedCycles) {
    return failedCycles >= 2;
}

inline WiFiRetrySource wifiSelectRetrySource(bool bestScanAvailable, int savedCount, bool legacyAvailable) {
    if (bestScanAvailable) return WIFI_RETRY_BEST_SCAN;
    if (savedCount > 0) return WIFI_RETRY_SAVED_FIRST;
    if (legacyAvailable) return WIFI_RETRY_LEGACY;
    return WIFI_RETRY_NONE;
}
