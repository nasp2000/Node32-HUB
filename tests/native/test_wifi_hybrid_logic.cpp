#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest.h"

#include "network_hybrid_logic.h"

TEST_CASE("wifiHybridStateName names every hybrid state and unknown values") {
    CHECK(std::string(wifiHybridStateName(HYBRID_BOOT_AP_STA)) == "BOOT_AP_STA");
    CHECK(std::string(wifiHybridStateName(HYBRID_STA_ONLY)) == "STA_ONLY");
    CHECK(std::string(wifiHybridStateName(HYBRID_RECOVERY_AP_STA)) == "RECOVERY_AP_STA");
    CHECK(std::string(wifiHybridStateName(HYBRID_AP_ONLY)) == "AP_ONLY");
    CHECK(std::string(wifiHybridStateName(HYBRID_AP_RETRY_STA)) == "AP_RETRY_STA");

    CHECK(std::string(wifiHybridStateName(-1)) == "UNKNOWN");
    CHECK(std::string(wifiHybridStateName(99)) == "UNKNOWN");
}

TEST_CASE("wifiSelectRetrySource prefers scanned saved network, then saved profile, then legacy") {
    CHECK(wifiSelectRetrySource(true, 3, true) == WIFI_RETRY_BEST_SCAN);
    CHECK(wifiSelectRetrySource(false, 3, true) == WIFI_RETRY_SAVED_FIRST);
    CHECK(wifiSelectRetrySource(false, 0, true) == WIFI_RETRY_LEGACY);

    // No credentials at all stays on AP only.
    CHECK(wifiSelectRetrySource(false, 0, false) == WIFI_RETRY_NONE);
    // Best scan still wins when only legacy exists (best is a saved profile match).
    CHECK(wifiSelectRetrySource(true, 0, false) == WIFI_RETRY_BEST_SCAN);
}
