#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest.h"
#include <cstdint>
#include <cstring>

// Compiles the PRODUCTION header directly (strategy 3): P8 replaced the S3
// sensor reconfiguration with a scaled JPEG decode, so the marker parsing, the
// scale choice and the RGB565 box filter must be proven without a camera.
#include "../../chatgpt/src/camera_motion_jpeg.h"

namespace {

// Minimal JPEG: SOI, an APP0-ish segment, then a SOF marker carrying w/h.
// Returns the number of bytes written into out (capacity cap).
size_t makeJpeg(uint8_t* out, size_t cap, uint16_t w, uint16_t h, uint8_t sof = 0xC0) {
    size_t i = 0;
    auto put = [&](uint8_t b) { if (i < cap) out[i] = b; i++; };
    put(0xFF); put(0xD8);                    // SOI
    put(0xFF); put(0xE0); put(0x00); put(0x10);  // APP0, length 16
    for (int k = 0; k < 14; k++) put(0x00);
    put(0xFF); put(sof);                     // SOF0 (or SOF2 for progressive)
    put(0x00); put(0x11);                    // segment length
    put(0x08);                               // precision
    put((uint8_t)(h >> 8)); put((uint8_t)(h & 0xFF));
    put((uint8_t)(w >> 8)); put((uint8_t)(w & 0xFF));
    for (int k = 0; k < 9; k++) put(0x00);   // components
    put(0xFF); put(0xD9);                    // EOI
    return i;
}

}  // namespace

TEST_CASE("jpeg dims: reads the SOF frame size") {
    uint8_t buf[128];
    size_t n = makeJpeg(buf, sizeof(buf), 800, 600);
    uint16_t w = 0, h = 0;
    REQUIRE(cameraJpegDims(buf, n, &w, &h) == 1);
    CHECK(w == 800);
    CHECK(h == 600);

    // Progressive JPEG (SOF2) carries the same layout.
    n = makeJpeg(buf, sizeof(buf), 320, 240, 0xC2);
    REQUIRE(cameraJpegDims(buf, n, &w, &h) == 1);
    CHECK(w == 320);
    CHECK(h == 240);

    // 5MP fits the 16-bit fields.
    n = makeJpeg(buf, sizeof(buf), 2592, 1944);
    REQUIRE(cameraJpegDims(buf, n, &w, &h) == 1);
    CHECK(w == 2592);
    CHECK(h == 1944);
}

TEST_CASE("jpeg dims: refuses garbage, truncation and non-JPEG data") {
    uint8_t buf[128];
    uint16_t w = 1, h = 1;
    // No SOI.
    makeJpeg(buf, sizeof(buf), 640, 480);
    buf[0] = 0x00;
    CHECK(cameraJpegDims(buf, 40, &w, &h) == 0);
    // Truncated before the SOF body.
    size_t n = makeJpeg(buf, sizeof(buf), 640, 480);
    CHECK(cameraJpegDims(buf, 6, &w, &h) == 0);
    // SOI + EOI only.
    const uint8_t tiny[] = {0xFF, 0xD8, 0xFF, 0xD9};
    CHECK(cameraJpegDims(tiny, sizeof(tiny), &w, &h) == 0);
    // Zero dimensions are not a frame.
    n = makeJpeg(buf, sizeof(buf), 0, 480);
    CHECK(cameraJpegDims(buf, n, &w, &h) == 0);
    // Null pointers never crash.
    CHECK(cameraJpegDims(nullptr, 0, &w, &h) == 0);
    CHECK(cameraJpegDims(buf, n, nullptr, &h) == 0);
}

TEST_CASE("jpeg dims: skips fill bytes, restart markers and DHT before SOF") {
    const uint8_t jpg[] = {
        0xFF, 0xD8,              // SOI
        0xFF, 0xFF,              // fill byte
        0xFF, 0xDA, 0x00, 0x02,  // SOS with an empty payload (no size)
        0xFF, 0xD0,              // RST0 (no length)
        0xFF, 0xC4, 0x00, 0x04, 0x00, 0x00,   // DHT, 4-byte segment
        0xFF, 0xC0, 0x00, 0x11, 0x08,         // SOF0, len 17, precision
        0x01, 0xE0,                            // height 480
        0x02, 0x80,                            // width 640
        0x00, 0x00, 0x00,                      // components (truncated here)
    };
    uint16_t w = 0, h = 0;
    REQUIRE(cameraJpegDims(jpg, sizeof(jpg), &w, &h) == 1);
    CHECK(w == 640);
    CHECK(h == 480);
}

TEST_CASE("scale: largest decoder step that still feeds a 40x30 thumb") {
    // 1/8 of 800x600 is 100x75 — plenty for 40x30, and 64x less work.
    CHECK(cameraJpegScaleShift(800, 600, 40, 30) == 3);
    // QVGA lands exactly on the thumb at 1/8 (40x30): the cheapest decode.
    CHECK(cameraJpegScaleShift(320, 240, 40, 30) == 3);
    // 96x96 at 1/8 is 12x12 (too small), 1/4 is 24x24 (too small), 1/2 fits.
    CHECK(cameraJpegScaleShift(96, 96, 40, 30) == 1);
    // 64x48 cannot be scaled at all and still cover 40x30.
    CHECK(cameraJpegScaleShift(64, 48, 40, 30) == 0);
    // Tall/narrow frames are limited by their width.
    CHECK(cameraJpegScaleShift(48, 320, 40, 30) == 0);
}

TEST_CASE("luma: RGB565 primaries in BT.601 weights") {
    // The cheap expansion (r5<<3, g6<<2, b5<<3) tops out at 248/252/248, so a
    // full-scale white reads 250 — a 2% uniform bias that a difference detector
    // does not care about, and it keeps the filter to integer shifts.
    CHECK(cameraRgb565Luma(0x0000) == 0);      // black
    CHECK(cameraRgb565Luma(0xFFFF) == 250);    // white
    CHECK(cameraRgb565Luma(0xF800) == 74);     // red   (248*77)>>8
    CHECK(cameraRgb565Luma(0x07E0) == 147);    // green (252*150)>>8
    CHECK(cameraRgb565Luma(0x001F) == 28);     // blue  (248*29)>>8
}

TEST_CASE("downsample: box filter averages each thumb cell") {
    // 2x1 source (white, black) -> 1x1 thumb = (250+0)/2.
    const uint8_t row[] = {0xFF, 0xFF, 0x00, 0x00};
    uint8_t dst[4] = {0, 0, 0, 0};
    cameraDownsampleRgb565(row, 2, 1, dst, 1, 1);
    CHECK(dst[0] == 125);

    // 4x2 all white -> 2x1 thumb: both cells are the white luma.
    uint8_t white[4 * 2 * 2];
    memset(white, 0xFF, sizeof(white));
    cameraDownsampleRgb565(white, 4, 2, dst, 2, 1);
    CHECK(dst[0] == 250);
    CHECK(dst[1] == 250);

    // 2x2 mixed: one white row over one black row -> 125.
    const uint8_t mixed[] = {
        0xFF, 0xFF, 0xFF, 0xFF,   // row 0: white, white
        0x00, 0x00, 0x00, 0x00,   // row 1: black, black
    };
    cameraDownsampleRgb565(mixed, 2, 2, dst, 1, 1);
    CHECK(dst[0] == 125);
}

TEST_CASE("downsample: degenerate arguments are ignored, never written") {
    uint8_t dst[4] = {0xAA, 0xAA, 0xAA, 0xAA};
    const uint8_t src[] = {0xFF, 0xFF, 0xFF, 0xFF};
    cameraDownsampleRgb565(nullptr, 2, 2, dst, 1, 1);
    cameraDownsampleRgb565(src, 0, 2, dst, 1, 1);
    cameraDownsampleRgb565(src, 2, 2, nullptr, 1, 1);
    cameraDownsampleRgb565(src, 2, 2, dst, 0, 1);
    CHECK(dst[0] == 0xAA);
}
