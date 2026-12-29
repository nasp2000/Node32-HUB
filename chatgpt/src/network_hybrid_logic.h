#pragma once

// Pure hybrid-WiFi state/retry logic shared by the manager and native tests.

enum WiFiHybridState {
    HYBRID_BOOT_AP_STA = 0,    // Boot/switch: AP+STA, STA gets boot_timeout to connect
    HYBRID_STA_ONLY = 1,       // STA connected, AP off
    HYBRID_RECOVERY_AP_STA = 2,// STA lost, AP re-enabled, retrying STA every 5min
    HYBRID_AP_ONLY = 3,        // No STA available, pure AP; retries every 5min
    HYBRID_AP_RETRY_STA = 4    // Brief STA attempt from AP_ONLY: AP off, sta_recovery_timeout to connect
};

inline const char* wifiHybridStateName(int state) {
    switch (state) {
        case HYBRID_BOOT_AP_STA:     return "BOOT_AP_STA";
        case HYBRID_STA_ONLY:        return "STA_ONLY";
        case HYBRID_RECOVERY_AP_STA: return "RECOVERY_AP_STA";
        case HYBRID_AP_ONLY:         return "AP_ONLY";
        case HYBRID_AP_RETRY_STA:    return "AP_RETRY_STA";
        default:                     return "UNKNOWN";
    }
}

// Credentials a STA (re)connect attempt should use, in priority order.
enum WiFiRetrySource {
    WIFI_RETRY_NONE = 0,
    WIFI_RETRY_BEST_SCAN,
    WIFI_RETRY_SAVED_FIRST,
    WIFI_RETRY_LEGACY
};

inline WiFiRetrySource wifiSelectRetrySource(bool bestScanAvailable, int savedCount, bool legacyAvailable) {
    if (bestScanAvailable) return WIFI_RETRY_BEST_SCAN;
    if (savedCount > 0) return WIFI_RETRY_SAVED_FIRST;
    if (legacyAvailable) return WIFI_RETRY_LEGACY;
    return WIFI_RETRY_NONE;
}
