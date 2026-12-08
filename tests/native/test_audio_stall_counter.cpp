#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest.h"

#include "audio_stall_counter.h"

// The decode pump runs in the Arduino loop task, so the pass-to-pass gap is
// what the DAC hears once the I2S DMA cushion (~93 ms) is used up. These
// checks pin the counting rules behind /api/radio/status stall_*.

TEST_CASE("audio stall counter ignores the first pass and gaps inside the cushion") {
    AudioStallCounter c;

    CHECK(c.update(1000, true) == 0);   // no baseline yet
    CHECK(c.update(1040, true) == 0);   // 40 ms: inside the DMA cushion
    CHECK(c.update(1140, true) == 100); // 100 ms: exactly the threshold counts

    CHECK(c.count == 1);
    CHECK(c.maxMs == 100);
    CHECK(c.totalMs == 100);
}

TEST_CASE("audio stall counter records long gaps and keeps the maximum") {
    AudioStallCounter c;
    c.update(1000, true);

    CHECK(c.update(4400, true) == 3400); // the 10-minute maintenance stall
    CHECK(c.count == 1);
    CHECK(c.maxMs == 3400);
    CHECK(c.totalMs == 3400);

    CHECK(c.update(4499, true) == 0);    // 99 ms: still inside the cushion
    CHECK(c.update(4619, true) == 120);  // above threshold
    CHECK(c.count == 2);
    CHECK(c.maxMs == 3400);              // 120 did not replace 3400
    CHECK(c.totalMs == 3520);
}

TEST_CASE("audio stall counter does not blame silence on an idle stretch") {
    AudioStallCounter c;
    c.update(1000, true);

    CHECK(c.update(60000, false) == 0);  // 59 s idle: baseline moves, no count
    CHECK(c.count == 0);

    CHECK(c.update(60100, true) == 100); // only the real gap after playback resumes
    CHECK(c.count == 1);
    CHECK(c.maxMs == 100);
    CHECK(c.totalMs == 100);
}
