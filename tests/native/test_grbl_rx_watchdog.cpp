// RX watchdog rule: unanswered polls, not a blanket silence window.
#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest.h"
#include "../../chatgpt/src/grbl_rx_watchdog.h"

TEST_CASE("a short link hiccup does not pause the job") {
    // 1-3 s of silence is real on the S3 (USB client task shares core 0 with
    // Wi-Fi) and shows up as a few unanswered polls.
    CHECK(grblRxStallDue(0, 0, true) == false);
    CHECK(grblRxStallDue(3, 1500, true) == false);
    CHECK(grblRxStallDue(9, 4500, true) == false);
}

TEST_CASE("ten consecutive unanswered polls pause the job") {
    CHECK(grblRxStallDue(10, 5000, true) == true);
    CHECK(grblRxStallDue(25, 12000, true) == true);
}

TEST_CASE("without a poll going out, the 30 s backstop decides") {
    CHECK(grblRxStallDue(0, 29000, false) == false);
    CHECK(grblRxStallDue(0, 30000, false) == true);
    // Even with a huge unanswered count, no poll = no poll-based verdict.
    CHECK(grblRxStallDue(99, 100, false) == false);
}

TEST_CASE("a poll counts as recent for a bounded window only") {
    CHECK(grblRxPollRecent(10000, 0) == false);          // never polled
    CHECK(grblRxPollRecent(10000, 10000) == true);       // just sent
    CHECK(grblRxPollRecent(10000 + GRBL_RX_POLL_RECENT_MS, 10000) == true);
    CHECK(grblRxPollRecent(10000 + GRBL_RX_POLL_RECENT_MS + 1, 10000) == false);
    // millis() wrap: recent stays recent across the rollover.
    CHECK(grblRxPollRecent(0x000001F4u, 0xFFFFFF00u) == true);   // 500 vs -256 = 756 ms
}
