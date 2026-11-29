#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest.h"

// Compiles the production header directly (pure part, no ARDUINO).
#include "../../chatgpt/src/p4_clock.h"

TEST_CASE("P4 clock: elapsed is wrap-safe") {
    CHECK(p4ClockElapsed(1000, 400) == 600);
    CHECK(p4ClockElapsed(400, 1000) == (uint32_t)(400u - 1000u));  // wraps
    // Across the 32-bit rollover: 100 ms after 0xFFFFFF00.
    CHECK(p4ClockElapsed(0x63, 0xFFFFFF00u) == 0x163u);
    CHECK(p4ClockElapsed(7, 7) == 0);
}

TEST_CASE("P4 clock: due at the boundary, not before") {
    CHECK(p4ClockDue(1000, 500, 500) == true);   // exactly the interval
    CHECK(p4ClockDue(998, 499, 500) == false);   // one ms short (999-499 == 500)
    CHECK(p4ClockDue(1000, 1000, 0) == true);    // zero interval is always due
    CHECK(p4ClockDue(1000, 1000, 1) == false);
    // Rollover: 0x50 ms elapsed across 2^32.
    CHECK(p4ClockDue(0x40, 0xFFFFFFF0u, 0x50) == true);
    CHECK(p4ClockDue(0x40, 0xFFFFFFF0u, 0x60) == false);
}
