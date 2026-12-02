#pragma once
// psram_alloc.h — aligned PSRAM allocation for buffers a DMA or cache
// operation touches (P4 of docs/esp32-p4-repos-analise.md).
//
// heap_caps_malloc()/ps_malloc() return 4/8-byte aligned blocks, which is fine
// for scalar code but not for cache-line syncs or DMA descriptors: those want
// the address (and, when a range is synced, the size) on the L2 line. Round the
// size with psramAlignUp() and allocate here.
//
// Falls back to internal RAM like ps_malloc() so existing null checks keep
// working; free with free()/heap_caps_free() as before.
#include <Arduino.h>
#include <esp_heap_caps.h>

#include "psram_rules.h"

static inline void* psramAllocAligned(size_t bytes, size_t align = PSRAM_L2_LINE) {
#if defined(BOARD_HAS_PSRAM) || defined(CONFIG_SPIRAM_SUPPORT)
    if (psramFound()) {
        void* p = heap_caps_aligned_alloc(align, bytes, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
        if (p) return p;
    }
#endif
    return heap_caps_aligned_alloc(align, bytes, MALLOC_CAP_8BIT);
}

// Zeroed PSRAM block for long-lived static buffers (rings, journals, text
// caches) that would otherwise sit in .bss and shrink the internal heap before
// it exists. PSRAM first, internal fallback. NOT for DMA/ISR buffers.
static inline void* psramCalloc(size_t bytes) {
    if (bytes == 0) return nullptr;
#if defined(BOARD_HAS_PSRAM) || defined(CONFIG_SPIRAM_SUPPORT)
    if (psramFound()) {
        void* p = heap_caps_calloc(1, bytes, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
        if (p) return p;
    }
#endif
    return heap_caps_calloc(1, bytes, MALLOC_CAP_8BIT);
}
