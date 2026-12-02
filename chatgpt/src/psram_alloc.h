// psram_alloc.h — one placement rule for big, long-lived static buffers.
//
// The internal DRAM is the scarce pool (TLS needs ~40 KB); the boards have 8 MB
// of PSRAM. Arrays whose size is a policy (rings, journals, text caches) are
// allocated here instead of living in .bss, so the RAM is only taken when the
// module actually runs and never shrinks the heap before it exists.
// Callers keep a pointer, allocate lazily (first use / begin) and treat null as
// "not available yet". Internal fallback keeps boards without PSRAM working.
//
// Not for DMA/ISR buffers that must stay in internal RAM.
#pragma once

#include <Arduino.h>
#include <esp_heap_caps.h>

static inline void* psramCalloc(size_t bytes) {
    if (bytes == 0) return nullptr;
#if defined(CONFIG_SPIRAM) || defined(BOARD_HAS_PSRAM)
    void* p = heap_caps_calloc(1, bytes, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (p) return p;
#endif
    return heap_caps_calloc(1, bytes, MALLOC_CAP_8BIT);
}
