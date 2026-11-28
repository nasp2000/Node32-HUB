#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest.h"

// Compiles the production header directly (pure, zero ESP32 deps).
#include "../../chatgpt/src/ethernet_rx_watchdog.h"

TEST_CASE("RX watchdog: stall + recent TX + recent client") {
    // 60 s without RX, TX 10 s ago, client 5 s ago: the wedge case.
    CHECK(ethRxWatchdogShouldReinit(120000, 60000, 110000, 115000, true) == true);
    // 30 s without RX: not yet a stall.
    CHECK(ethRxWatchdogShouldReinit(120000, 90000, 110000, 115000, true) == false);
    // Nobody waiting on us: TX older than the window.
    CHECK(ethRxWatchdogShouldReinit(120000, 60000, 60000, 115000, true) == false);
    // No client seen in the client window.
    CHECK(ethRxWatchdogShouldReinit(120000, 60000, 110000, 0, true) == false);
    // Never received a frame since (re)init: do not blame the RX path.
    CHECK(ethRxWatchdogShouldReinit(120000, 60000, 110000, 115000, false) == false);
}

TEST_CASE("RX watchdog: boundaries") {
    // Exactly at each window edge still counts as inside.
    CHECK(ethRxWatchdogShouldReinit(120000, 60000, 90000, 30000, true) == true);
    // One ms past the TX window: nobody waiting.
    CHECK(ethRxWatchdogShouldReinit(120000, 60000, 89999, 115000, true) == false);
    // One ms short of the stall: keep waiting.
    CHECK(ethRxWatchdogShouldReinit(120000, 60001, 110000, 115000, true) == false);
    // One ms past the client window: no recent session.
    CHECK(ethRxWatchdogShouldReinit(120000, 60000, 110000, 29999, true) == false);
}

TEST_CASE("RX watchdog: millis() rollover") {
    // now wrapped to 1000; last RX/TX/client are on the far side of 2^32.
    const uint32_t now = 1000;
    const uint32_t rx = (uint32_t)(now - 61000);
    const uint32_t tx = (uint32_t)(now - 5000);
    const uint32_t cl = (uint32_t)(now - 10000);
    CHECK(ethRxWatchdogShouldReinit(now, rx, tx, cl, true) == true);
    // Same wrap, but RX only 30 s ago: no trigger.
    CHECK(ethRxWatchdogShouldReinit(now, (uint32_t)(now - 30000), tx, cl, true) == false);
}
