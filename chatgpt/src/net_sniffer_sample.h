#pragma once
// net_sniffer_sample.h — per-file sampling decision (raw/daily intervals are independent).
#include <stdint.h>

static inline bool netSnifferSampleDue(bool seen, uint32_t nowMs, uint32_t lastMs, uint32_t intervalMs) {
    if (intervalMs == 0u || !seen) return true;
    return (uint32_t)(nowMs - lastMs) >= intervalMs;
}
