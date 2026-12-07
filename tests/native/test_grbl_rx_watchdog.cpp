// RX watchdog rule: a missed status poll is the link test, not 30 s of silence.
#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest.h"
#include "../../chatgpt/src/grbl_rx_watchdog.h"

TEST_CASE("poll-based RX deadline replaces the blanket 30 s silence rule") {
    // Streaming on this firmware: '?' every 500 ms -> 3 missed polls + slack.
    CHECK(grblRxStallDeadlineMs(500, true) == 2000UL);
    // Startup/adaptive intervals stay proportional but never below the floor.
    CHECK(grblRxStallDeadlineMs(2000, true) == 6500UL);
    CHECK(grblRxStallDeadlineMs(100, true) == GRBL_RX_STALL_MIN_MS);
}

TEST_CASE("no recent poll falls back to the 30 s backstop") {
    // Polling disabled or its writes failing: keep the old, tolerant rule.
    CHECK(grblRxStallDeadlineMs(500, false) == GRBL_RX_STALL_BACKSTOP_MS);
    CHECK(grblRxStallDeadlineMs(0, true) == GRBL_RX_STALL_BACKSTOP_MS);
    // Never *longer* than the backstop, whatever the interval says.
    CHECK(grblRxStallDeadlineMs(60000, true) == GRBL_RX_STALL_BACKSTOP_MS);
}

TEST_CASE("a poll counts as recent for a bounded window only") {
    CHECK(grblRxPollRecent(10000, 0) == false);          // never polled
    CHECK(grblRxPollRecent(10000, 10000) == true);       // just sent
    CHECK(grblRxPollRecent(10000 + GRBL_RX_POLL_RECENT_MS, 10000) == true);
    CHECK(grblRxPollRecent(10000 + GRBL_RX_POLL_RECENT_MS + 1, 10000) == false);
    // millis() wrap: recent stays recent across the rollover.
    CHECK(grblRxPollRecent(0x000001F4u, 0xFFFFFF00u) == true);   // 500 vs -256 = 756 ms
}
