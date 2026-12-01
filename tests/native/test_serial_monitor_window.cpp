// Native test for the /api/serial-monitor window math (serial_monitor_window.h).
//
// The page paints the newest page first and then walks backwards with
// until=<seq>. Both directions live in one helper so the "newest N of the
// window" rule (and the absolute sequence anchors the page navigates by) can
// be checked without a board.

#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest.h"

#include "serial_monitor_window.h"

TEST_CASE("an unbounded first request returns the newest limit of a full ring") {
    // 1000 logged, ring holds 300 -> the response is the last 60.
    const SerialMonitorWindow w = serialMonitorWindow(1000, 300, false, 0, false, 0, 60);
    CHECK(w.oldest == 700);      // absolute seq of the oldest retained message
    CHECK(w.windowStart == 940); // first message emitted
    CHECK(w.first == 240);
    CHECK(w.count == 60);
}

TEST_CASE("until walks backwards one page at a time without overlap") {
    const SerialMonitorWindow firstPage = serialMonitorWindow(1000, 300, false, 0, false, 0, 60);
    // The page asks for the 60 messages immediately below what it holds.
    const SerialMonitorWindow older =
        serialMonitorWindow(1000, 300, false, 0, true, firstPage.windowStart, 60);
    CHECK(older.windowStart == 880);
    CHECK(older.count == 60);
    CHECK(older.windowStart + older.count == firstPage.windowStart);

    // Next step below 880, and it stops cleanly at the oldest retained message.
    const SerialMonitorWindow last =
        serialMonitorWindow(1000, 300, false, 0, true, older.windowStart, 60);
    CHECK(last.windowStart == 820);
    const SerialMonitorWindow empty = serialMonitorWindow(1000, 300, false, 0, true, 700, 60);
    CHECK(empty.count == 0);
    CHECK(empty.windowStart == 700);
}

TEST_CASE("until below the oldest retained message returns nothing") {
    // The ring wrapped while the reader was away: 700..999 are gone or held,
    // 600 is already evicted -> an empty page, not a wrong one.
    const SerialMonitorWindow w = serialMonitorWindow(1000, 300, false, 0, true, 100, 60);
    CHECK(w.count == 0);
    CHECK(w.oldest == 700);
}

TEST_CASE("a poll delta is capped to its tail and reports the gap") {
    // 200 messages arrived since the last poll, the poll asks for 60: the page
    // gets the newest 60 and windowStart tells it the other 140 are older.
    const SerialMonitorWindow w = serialMonitorWindow(1000, 300, true, 800, false, 0, 60);
    CHECK(w.count == 60);
    CHECK(w.windowStart == 940);
    CHECK(w.windowStart > 800); // the page must reset and refill from here
}

TEST_CASE("a small delta is returned whole") {
    const SerialMonitorWindow w = serialMonitorWindow(1000, 300, true, 990, false, 0, 60);
    CHECK(w.count == 10);
    CHECK(w.windowStart == 990);
}

TEST_CASE("since beyond the log and a boot with few messages are safe") {
    const SerialMonitorWindow ahead = serialMonitorWindow(1000, 300, true, 5000, false, 0, 60);
    CHECK(ahead.count == 0); // nothing new yet
    const SerialMonitorWindow behind = serialMonitorWindow(1000, 300, true, 10, false, 0, 60);
    CHECK(behind.count == 60); // evicted sequences clamp to the oldest retained

    const SerialMonitorWindow boot = serialMonitorWindow(5, 5, false, 0, false, 0, 60);
    CHECK(boot.count == 5);
    CHECK(boot.windowStart == 0);
    CHECK(boot.oldest == 0);

    const SerialMonitorWindow none = serialMonitorWindow(0, 0, false, 0, false, 0, 60);
    CHECK(none.count == 0);
    CHECK(none.windowStart == 0);
}
