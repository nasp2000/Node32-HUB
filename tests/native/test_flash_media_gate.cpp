#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest.h"

// Compiles the production header directly (pure, zero ESP32 deps).
#include "../../chatgpt/src/flash_media_gate.h"

TEST_CASE("flash gate: background writes wait only while media is active") {
    CHECK(flashWriteDeferred(false, false) == false);  // idle: write now
    CHECK(flashWriteDeferred(true, false) == true);    // recording/stream: defer
    CHECK(flashWriteDeferred(false, true) == false);   // forced: write now
    CHECK(flashWriteDeferred(true, true) == false);    // forced beats media
}

TEST_CASE("flash gate: the defer decision is exactly media and not forced") {
    for (int media = 0; media <= 1; media++) {
        for (int forced = 0; forced <= 1; forced++) {
            CHECK(flashWriteDeferred(media != 0, forced != 0) == (media != 0 && forced == 0));
        }
    }
}
