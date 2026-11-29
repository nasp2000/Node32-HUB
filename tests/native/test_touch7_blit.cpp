// test_touch7_blit.cpp — TouchMeteo-7 peer-picture fit tests (host doctest).
// Covers touch7_blit.h: the 1:1 full-screen case, the 320x180-era tile crop
// (now decoded straight into the tile's own 280x157 picture), the letterbox
// rule for a frame smaller than the tile, and destination coverage (no holes).
// Compiles the PRODUCTION header: no Arduino, LVGL or JPEG dependency.

#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest.h"

#include <vector>

#include "../../chatgpt/src/touch7_blit.h"

TEST_CASE("full-screen 640x480 into 640x480 is 1:1") {
    const Touch7BlitPlan p = touch7BlitPlan(640, 480, 640, 480);
    CHECK(p.src_w == 640);
    CHECK(p.src_h == 480);
    CHECK(p.dw == 640);
    CHECK(p.dh == 480);
    CHECK(p.ox == 0);
    CHECK(p.oy == 0);

    Touch7BlitRun r = touch7BlitRun(0, p.src_w, p.dw);
    CHECK(touch7BlitNext(r) == 0);
    CHECK(touch7BlitNext(r) == 1);
    CHECK(touch7BlitNext(r) == 2);
    // The last source column lands on the last destination column.
    CHECK(touch7BlitAt(639, p.src_w, p.dw) == 639);
}

TEST_CASE("tile crop: 640x480 into 280x157 fills the width, crops the top") {
    // 280x157 is the peer tile's picture size (it used to be a 320x180 buffer
    // drawn at 224/256, i.e. 280x157, resampled on every redraw).
    const Touch7BlitPlan p = touch7BlitPlan(640, 480, 280, 157);
    CHECK(p.dw == 280);
    CHECK(p.dh == 157);
    CHECK(p.ox == 0);
    CHECK(p.oy == 0);
    CHECK(p.src_w == 640);
    // 640 * 157 / 280 = 358.86 -> 359 rows sampled, same aspect as the tile.
    CHECK(p.src_h == 359);

    CHECK(touch7BlitAt(0, p.src_w, p.dw) == 0);
    CHECK(touch7BlitAt(639, p.src_w, p.dw) == 279);
    CHECK(touch7BlitAt(0, p.src_h, p.dh) == 0);
    CHECK(touch7BlitAt(358, p.src_h, p.dh) == 156);
}

TEST_CASE("tile crop covers every destination pixel exactly once or more") {
    const Touch7BlitPlan p = touch7BlitPlan(640, 480, 280, 157);

    std::vector<int> cols(280, 0), rows(157, 0);
    Touch7BlitRun xr = touch7BlitRun(0, p.src_w, p.dw);
    for (uint32_t sx = 0; sx < p.src_w; sx++) {
        const uint32_t dx = touch7BlitNext(xr);
        REQUIRE(dx < p.dw);
        cols[dx]++;
    }
    for (uint32_t sy = 0; sy < p.src_h; sy++) {
        const uint32_t dy = touch7BlitAt(sy, p.src_h, p.dh);
        REQUIRE(dy < p.dh);
        rows[dy]++;
    }
    for (int c : cols) CHECK(c > 0);
    for (int r : rows) CHECK(r > 0);
}

TEST_CASE("a frame smaller than the tile is centred, never upscaled") {
    // A 320x240 peer camera into the 280x157 tile: width still overflows, so
    // the crop rule applies and the height is cropped to 280x... aspect.
    const Touch7BlitPlan crop = touch7BlitPlan(320, 240, 280, 157);
    CHECK(crop.dw == 280);
    CHECK(crop.dh == 157);
    CHECK(crop.src_h == 179);  // 320 * 157 / 280 = 179.4

    // A 160x120 snapshot into a 640x480 full view: letterbox at its own size.
    const Touch7BlitPlan box = touch7BlitPlan(160, 120, 640, 480);
    CHECK(box.dw == 160);
    CHECK(box.dh == 120);
    CHECK(box.src_w == 160);
    CHECK(box.src_h == 120);
    CHECK(box.ox == 240);
    CHECK(box.oy == 180);
    CHECK(touch7BlitAt(159, box.src_w, box.dw) == 159);
}

TEST_CASE("a run starts at the MCU's own column") {
    // The blitter walks MCUs left to right; a block at x=32 must resume the
    // cursor at the destination column of source 32, not at 0.
    const Touch7BlitPlan p = touch7BlitPlan(640, 480, 280, 157);
    Touch7BlitRun r = touch7BlitRun(32, p.src_w, p.dw);
    CHECK(touch7BlitNext(r) == touch7BlitAt(32, p.src_w, p.dw));
    CHECK(touch7BlitNext(r) == touch7BlitAt(33, p.src_w, p.dw));
    CHECK(touch7BlitNext(r) == touch7BlitAt(34, p.src_w, p.dw));
}

TEST_CASE("degenerate sizes give an empty plan") {
    const Touch7BlitPlan none = touch7BlitPlan(0, 480, 280, 157);
    CHECK(none.dw == 0);
    CHECK(none.dh == 0);
    CHECK(none.src_w == 0);

    const Touch7BlitPlan noTile = touch7BlitPlan(640, 480, 0, 157);
    CHECK(noTile.dw == 0);
    CHECK(noTile.dh == 0);

    Touch7BlitRun r = touch7BlitRun(0, 0, 0);
    CHECK(touch7BlitNext(r) == 0);
}
