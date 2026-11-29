#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest.h"

// Compiles the production header directly (pure, zero ESP32 deps).
#include "../../chatgpt/src/psram_rules.h"

TEST_CASE("PSRAM: alignment rounds up to the 64 B L2 line") {
    CHECK(psramAlignUp(0, PSRAM_L2_LINE) == 0);
    CHECK(psramAlignUp(1, PSRAM_L2_LINE) == 64);
    CHECK(psramAlignUp(63, PSRAM_L2_LINE) == 64);
    CHECK(psramAlignUp(64, PSRAM_L2_LINE) == 64);
    CHECK(psramAlignUp(65, PSRAM_L2_LINE) == 128);
    // 1080p UYVY and the 200 KB vision output are already whole lines.
    CHECK(PSRAM_1080P_UYVY == 4147200u);
    CHECK(psramAlignUp(PSRAM_1080P_UYVY, PSRAM_L2_LINE) == PSRAM_1080P_UYVY);
    CHECK(psramAlignUp(320u * 320u * 2u, PSRAM_L2_LINE) == 320u * 320u * 2u);
    // A zero align is a no-op, not a divide by zero.
    CHECK(psramAlignUp(123, 0) == 123);
}

TEST_CASE("PSRAM: buffer OK needs address and size on the line") {
    CHECK(psramBufferOk((void*)(uintptr_t)128, 256, PSRAM_L2_LINE) == true);
    CHECK(psramBufferOk((void*)(uintptr_t)64, 204800, PSRAM_L2_LINE) == true);
    CHECK(psramBufferOk((void*)(uintptr_t)8, 256, PSRAM_L2_LINE) == false);
    CHECK(psramBufferOk((void*)(uintptr_t)128, 100, PSRAM_L2_LINE) == false);
    CHECK(psramBufferOk(NULL, 256, PSRAM_L2_LINE) == false);
}

TEST_CASE("PSRAM: largest block must cover the request") {
    CHECK(psramLargestBlockFits(4147200, PSRAM_1080P_UYVY) == true);
    CHECK(psramLargestBlockFits(PSRAM_1080P_UYVY - 1, PSRAM_1080P_UYVY) == false);
    CHECK(psramLargestBlockFits(0, 1) == false);
}

TEST_CASE("PSRAM: tile count and edge clamping") {
    // 1920x1080 -> 60 x 34 tiles (the last row is 24 px tall).
    CHECK(psramTileCount(1920, 1080, PSRAM_TILE) == 60u * 34u);
    PsramTile last = psramTileAt(1920, 1080, PSRAM_TILE, 60u * 34u - 1);
    CHECK(last.x == 1888);
    CHECK(last.y == 1056);
    CHECK(last.w == 32);
    CHECK(last.h == 24);

    PsramTile first = psramTileAt(1920, 1080, PSRAM_TILE, 0);
    CHECK(first.x == 0);
    CHECK(first.y == 0);
    CHECK(first.w == 32);
    CHECK(first.h == 32);

    // Degenerate inputs.
    CHECK(psramTileCount(0, 10, PSRAM_TILE) == 0);
    CHECK(psramTileCount(10, 0, PSRAM_TILE) == 0);
    CHECK(psramTileCount(10, 10, 0) == 0);
    PsramTile empty = psramTileAt(0, 0, PSRAM_TILE, 0);
    CHECK(empty.w == 0);
    // An index past the end yields an empty tile instead of reading out of bounds.
    PsramTile past = psramTileAt(10, 10, PSRAM_TILE, 99);
    CHECK(past.w == 0);
    CHECK(past.h == 0);
}

TEST_CASE("PSRAM: tiles cover the image exactly once") {
    const uint16_t sizes[][2] = {{1920, 1080}, {333, 177}, {1, 1}, {32, 32}, {65, 33}};
    for (const auto& s : sizes) {
        uint16_t w = s[0], h = s[1];
        uint32_t count = psramTileCount(w, h, PSRAM_TILE);
        uint64_t area = 0;
        for (uint32_t i = 0; i < count; i++) {
            PsramTile t = psramTileAt(w, h, PSRAM_TILE, i);
            CHECK(t.w > 0);
            CHECK(t.h > 0);
            CHECK((uint32_t)t.x + t.w <= w);
            CHECK((uint32_t)t.y + t.h <= h);
            area += (uint64_t)t.w * t.h;
        }
        CHECK(area == (uint64_t)w * h);
    }
}
