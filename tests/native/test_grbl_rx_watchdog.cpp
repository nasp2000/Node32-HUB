// RX watchdog: a hiccup warns, only a dead link pauses the job.
#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest.h"
#include "../../chatgpt/src/grbl_rx_watchdog.h"

TEST_CASE("silence up to a hiccup is normal") {
    CHECK(grblRxLinkState(0) == GrblRxLink::OK);
    CHECK(grblRxLinkState(GRBL_RX_HICCUP_MS - 1) == GrblRxLink::OK);
}

TEST_CASE("a few seconds of silence only warns - the job keeps running") {
    // Real on the S3: the USB client task shares core 0 with Wi-Fi.
    CHECK(grblRxLinkState(GRBL_RX_HICCUP_MS) == GrblRxLink::HICCUP);
    CHECK(grblRxLinkState(3000) == GrblRxLink::HICCUP);
    CHECK(grblRxLinkState(30000) == GrblRxLink::HICCUP);
    CHECK(grblRxLinkState(GRBL_RX_DEAD_MS - 1) == GrblRxLink::HICCUP);
}

TEST_CASE("silence long enough to mean a dead adapter is its own state") {
    CHECK(grblRxLinkState(GRBL_RX_DEAD_MS) == GrblRxLink::DEAD);
    CHECK(grblRxLinkState(GRBL_RX_DEAD_MS + 5000) == GrblRxLink::DEAD);
}
