#pragma once

// touch7_blit.h — pure picture-fit maths for the TouchMeteo-7 peer tiles.
// No Arduino/LVGL/JPEG dependency: unit-tested by tests/native/test_touch7_blit.cpp.
//
// A peer snapshot is decoded as it streams (JPEG MCUs arrive top-down), so the
// destination has to be filled in source order. The fit reproduces what the
// tile looked like when LVGL scaled a 320x180 buffer by 224/256 — the frame
// fills the tile's width and is cropped from the top — but lands exactly on the
// tile's own picture size, so nothing is resampled again on every redraw.
// A frame smaller than the tile is never upscaled: it keeps its own size,
// centred, and the rest of the tile stays black (letterbox), which is also what
// the old integer decimation did.

#include <stdint.h>

struct Touch7BlitPlan {
    uint32_t src_w, src_h;  // source rectangle used, anchored at the top-left
    uint32_t dw, dh;        // destination rectangle inside the tile
    uint16_t ox, oy;        // where dw x dh sits in the tile (letterbox only)
};

// One source-to-destination axis, as a 16.16 cursor that advances one source
// step per call. `src_at` is the source coordinate the run starts at.
struct Touch7BlitRun {
    uint32_t acc;   // 16.16 destination cursor
    uint32_t step;  // 16.16 destination units per source pixel
};

// Geometry of the fit. Returns a zero plan for a degenerate frame or tile.
static inline Touch7BlitPlan touch7BlitPlan(uint16_t iw, uint16_t ih, uint16_t tw, uint16_t th) {
    Touch7BlitPlan p = {0, 0, 0, 0, 0, 0};
    if (iw == 0 || ih == 0 || tw == 0 || th == 0) return p;
    if (iw < tw || ih < th) {
        // Smaller than the tile: keep its own size, centred (never upscale).
        p.src_w = iw;
        p.src_h = ih;
        p.dw = iw;
        p.dh = ih;
        p.ox = (uint16_t)((tw - iw) / 2);
        p.oy = (uint16_t)((th - ih) / 2);
    } else {
        // Fill the tile's width and crop the height to the tile's aspect.
        p.src_w = iw;
        uint32_t crop = (uint32_t)(((uint64_t)iw * th + tw / 2) / tw);
        if (crop == 0) crop = 1;
        if (crop > ih) crop = ih;
        p.src_h = crop;
        p.dw = tw;
        p.dh = th;
    }
    return p;
}

// Cursor for a run that starts at source coordinate `src_at` and covers
// `src_len` source pixels into `dst_len` destination pixels.
static inline Touch7BlitRun touch7BlitRun(uint32_t src_at, uint32_t src_len, uint32_t dst_len) {
    Touch7BlitRun r = {0, 0};
    if (src_len == 0) return r;
    r.step = (uint32_t)(((uint64_t)dst_len << 16) / src_len);
    r.acc = (uint32_t)((((uint64_t)src_at * dst_len) << 16) / src_len);
    return r;
}

// Destination coordinate of the current source pixel; advances the cursor.
static inline uint32_t touch7BlitNext(Touch7BlitRun& r) {
    uint32_t v = r.acc >> 16;
    r.acc += r.step;
    return v;
}

// Destination coordinate of one source pixel (the formula the cursor follows;
// kept for tests and for one-off lookups).
static inline uint32_t touch7BlitAt(uint32_t src_at, uint32_t src_len, uint32_t dst_len) {
    if (src_len == 0) return 0;
    return (uint32_t)(((uint64_t)src_at * dst_len) / src_len);
}
