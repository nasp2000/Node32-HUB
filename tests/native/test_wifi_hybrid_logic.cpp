#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest.h"

#include "network_hybrid_logic.h"

TEST_CASE("wifiHybridStateName names every hybrid state and unknown values") {
    CHECK(std::string(wifiHybridStateName(HYBRID_STA_CONNECTING)) == "STA_CONNECTING");
    CHECK(std::string(wifiHybridStateName(HYBRID_STA_ONLY)) == "STA_ONLY");
    CHECK(std::string(wifiHybridStateName(HYBRID_AP_ONLY)) == "AP_ONLY");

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

TEST_CASE("wifiNetworkScore prefers most-used network over signal strength") {
    // More uses wins even with weaker RSSI.
    CHECK(wifiNetworkScore(7, -80) > wifiNetworkScore(3, -40));
    // Same usage: stronger signal wins.
    CHECK(wifiNetworkScore(2, -55) > wifiNetworkScore(2, -75));
    // Equal score ties exactly.
    CHECK(wifiNetworkScore(4, -60) == wifiNetworkScore(4, -60));
}

TEST_CASE("wifiP4ResetNeedsReboot waits for the second failed AP cycle") {
    CHECK(wifiP4ResetNeedsReboot(0) == false);
    CHECK(wifiP4ResetNeedsReboot(1) == false);
    CHECK(wifiP4ResetNeedsReboot(2) == true);
    CHECK(wifiP4ResetNeedsReboot(3) == true);
}
