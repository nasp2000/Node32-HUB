#pragma once
// camera_motion_jpeg.h — JPEG → grayscale thumb for motion sampling (P8).
//
// The S3 motion sampler used to reconfigure the sensor for every sample
// (PIXFORMAT_GRAYSCALE at 96x96, two fb_get, restore): it cost two frames, tore
// the JPEG pipeline and therefore had to be paused while a viewer was attached.
// It now decodes the JPEG that is already in memory — the published stream frame
// when live, one direct capture when idle — scaled down by the JPEG decoder, and
// box-filters that into the same MOTION_THUMB_W×MOTION_THUMB_H thumb the rest of
// the detector expects.
//
// Everything here is pure (no Arduino/ESP deps) so the marker parsing, the scale
// choice and the filter are unit-tested on Linux:
// tests/native/test_camera_motion_jpeg.cpp.

#include <stdint.h>
#include <stddef.h>

// Frame size from the JPEG's SOF marker (SOF0..SOF3, SOF5..SOF7, SOF9..SOF11,
// SOF13..SOF15 — the DHT/DAC/JPG markers share the 0xC0..0xCF range and are
// skipped). Returns 1 and fills w/h on success, 0 for a truncated/invalid
// stream. Handles fill bytes and restart markers between segments.
static inline int cameraJpegDims(const uint8_t* jpg, size_t len,
                                 uint16_t* w, uint16_t* h) {
    if (!jpg || !w || !h || len < 4) return 0;
    if (jpg[0] != 0xFF || jpg[1] != 0xD8) return 0;      // must start with SOI
    size_t i = 2;
    while (i + 3 < len) {
        if (jpg[i] != 0xFF) { i++; continue; }           // resync over padding
        const uint8_t m = jpg[i + 1];
        if (m == 0xFF) { i++; continue; }                // fill byte
        if (m == 0x01 || (m >= 0xD0 && m <= 0xD7)) { i += 2; continue; }  // no len
        if (m == 0xD9) return 0;                         // EOI before any frame
        if (i + 4 >= len) return 0;
        const uint16_t seglen = (uint16_t)((jpg[i + 2] << 8) | jpg[i + 3]);
        if (seglen < 2) return 0;
        if ((m >= 0xC0 && m <= 0xC3) || (m >= 0xC5 && m <= 0xC7) ||
            (m >= 0xC9 && m <= 0xCB) || (m >= 0xCD && m <= 0xCF)) {
            // FF Cn, len(2), precision(1), height(2), width(2)
            if (i + 9 >= len) return 0;
            const uint16_t fh = (uint16_t)((jpg[i + 5] << 8) | jpg[i + 6]);
            const uint16_t fw = (uint16_t)((jpg[i + 7] << 8) | jpg[i + 8]);
            if (!fw || !fh) return 0;
            *w = fw;
            *h = fh;
            return 1;
        }
        i += (size_t)2 + seglen;
    }
    return 0;
}

// Largest decoder downscale (1/8, 1/4, 1/2, 1/1 — the only steps esp_jpeg has)
// that still leaves at least one source pixel per thumb cell. Decoding 800x600
// at 1/8 gives 100x75 for a 40x30 thumb: enough for the box filter and ~64x
// less work than a full-size decode.
static inline uint8_t cameraJpegScaleShift(uint16_t w, uint16_t h,
                                           uint16_t thumbW, uint16_t thumbH) {
    for (int s = 3; s >= 1; s--) {
        if ((uint16_t)(w >> s) >= thumbW && (uint16_t)(h >> s) >= thumbH) {
            return (uint8_t)s;
        }
    }
    return 0;
}

// BT.601 luma of one little-endian RGB565 pixel, 8-bit.
static inline uint8_t cameraRgb565Luma(uint16_t p) {
    const uint32_t r = ((p >> 11) & 0x1F) << 3;
    const uint32_t g = ((p >> 5) & 0x3F) << 2;
    const uint32_t b = (p & 0x1F) << 3;
    return (uint8_t)((r * 77u + g * 150u + b * 29u) >> 8);
}

// Box-filter an RGB565 frame (little-endian, as written by jpg2rgb565) into a
// grayscale thumb. Each output pixel is the mean luma of its source block — the
// same rule as downsampleGray()/cameraDownsampleUyvy(), so the detector sees the
// same kind of thumb whichever source produced it.
static inline void cameraDownsampleRgb565(const uint8_t* src, uint16_t srcW,
                                          uint16_t srcH, uint8_t* dst,
                                          uint16_t dstW, uint16_t dstH) {
    if (!src || !dst || !srcW || !srcH || !dstW || !dstH) return;
    for (uint16_t ty = 0; ty < dstH; ty++) {
        uint16_t y0 = (uint16_t)((uint32_t)ty * srcH / dstH);
        uint16_t y1 = (uint16_t)((uint32_t)(ty + 1) * srcH / dstH);
        if (y1 <= y0) y1 = (uint16_t)(y0 + 1);
        if (y1 > srcH) y1 = srcH;
        for (uint16_t tx = 0; tx < dstW; tx++) {
            uint16_t x0 = (uint16_t)((uint32_t)tx * srcW / dstW);
            uint16_t x1 = (uint16_t)((uint32_t)(tx + 1) * srcW / dstW);
            if (x1 <= x0) x1 = (uint16_t)(x0 + 1);
            if (x1 > srcW) x1 = srcW;
            uint32_t sum = 0;
            for (uint16_t y = y0; y < y1; y++) {
                const uint8_t* row = src + (size_t)y * srcW * 2u;
                for (uint16_t x = x0; x < x1; x++) {
                    const uint16_t p = (uint16_t)(row[x * 2] | (row[x * 2 + 1] << 8));
                    sum += cameraRgb565Luma(p);
                }
            }
            const uint32_t count = (uint32_t)(y1 - y0) * (uint32_t)(x1 - x0);
            dst[(size_t)ty * dstW + tx] = (uint8_t)(count ? sum / count : 0);
        }
    }
}
