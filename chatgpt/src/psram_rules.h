#pragma once
// psram_rules.h — PSRAM access rules for the ESP32-P4 (P4 of
// docs/esp32-p4-repos-analise.md).
//
// Measured on this silicon (BMDS):
//   - CPU reads PSRAM at ~70-84 MB/s; PSRAM->PSRAM copies ~28 MB/s per way.
//     Design for fewer bytes, not for faster instructions.
//   - A column-order pass thrashes the shared cache: rotating a picture costs
//     1525 ms row by row vs 277 ms in 32x32 tiles. Walk rows or tiles, never
//     columns.
//   - Buffers a DMA or the cache layer touches must be aligned (and sized) to
//     the L2 line. Our core's sdkconfig has CONFIG_CACHE_L2_CACHE_LINE_128B
//     unset, so the line is 64 B -- not the 128 B the BMDS builds with.
//
// Pure header (no ESP/FreeRTOS deps) so the maths is unit-tested on the host.
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define PSRAM_L2_LINE   64u      // CONFIG_CACHE_L2_CACHE_LINE_128B is not set
#define PSRAM_TILE      32u      // 32x32 tiles: the measured column-order fix
#define PSRAM_1080P_UYVY (1920u * 1080u * 2u)   // 4,147,200 B frame buffer

static inline size_t psramAlignUp(size_t bytes, size_t align) {
    if (align == 0) return bytes;
    return (bytes + align - 1) & ~(align - 1);
}

// True when a buffer is safe to hand to a DMA/cache operation: address and
// size both on the line. (M2C invalidations refuse unaligned ranges.)
static inline bool psramBufferOk(const void* ptr, size_t bytes, size_t align) {
    return ptr != NULL && ((uintptr_t)ptr % align) == 0 && (bytes % align) == 0;
}

// PSRAM fragments: a big block can fail while the total still looks free
// (30 MB free with no block over 13 MB until reboot). Check the largest block
// before a big allocation so the failure is logged, not silent.
static inline bool psramLargestBlockFits(size_t largest_free, size_t need) {
    return largest_free >= need;
}

// 32x32 tile iterator for CPU passes that cannot be sequential. The current P4
// pixel paths are hardware (ISP/PPA/JPEG/H.264) or sequential memcpy, so this
// is for future kernels; the tests pin its coverage and edge clamps.
typedef struct {
    uint16_t x, y, w, h;
} PsramTile;

static inline uint32_t psramTileCount(uint16_t width, uint16_t height, uint16_t tile) {
    if (!width || !height || !tile) return 0;
    uint32_t cols = (uint32_t)(width + tile - 1) / tile;
    uint32_t rows = (uint32_t)(height + tile - 1) / tile;
    return cols * rows;
}

// Tile `index` for a width x height image; the last column/row are clamped.
static inline PsramTile psramTileAt(uint16_t width, uint16_t height,
                                    uint16_t tile, uint32_t index) {
    PsramTile t = {0, 0, 0, 0};
    if (!width || !height || !tile) return t;
    uint32_t cols = (uint32_t)(width + tile - 1) / tile;
    uint32_t x = (index % cols) * tile;
    uint32_t y = (index / cols) * tile;
    if (x >= width || y >= height) return t;
    t.x = (uint16_t)x;
    t.y = (uint16_t)y;
    t.w = (uint16_t)((x + tile > width) ? (width - x) : tile);
    t.h = (uint16_t)((y + tile > height) ? (height - y) : tile);
    return t;
}
