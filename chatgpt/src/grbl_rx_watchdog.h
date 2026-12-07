// grbl_rx_watchdog.h — what to do about silence on the GRBL link?
//
// A job must not stop for a link hiccup. The S3 USB client task shares core 0
// with Wi-Fi and real 1-3 s gaps happen; the machine simply runs out of blocks,
// waits, and continues when the acks come back. So silence is only *reported*
// until it is long enough to mean a dead link (nothing will ever come back).
//
// Pure arithmetic, no ESP32 dependencies: unit-tested by tests/native.
#pragma once
#include <stdint.h>

#define GRBL_RX_HICCUP_MS 1500UL    // start warning (no state change)
#define GRBL_RX_DEAD_MS   60000UL   // give up: pause and stop the machine

enum class GrblRxLink : uint8_t { OK, HICCUP, DEAD };

static inline GrblRxLink grblRxLinkState(uint32_t silentMs) {
    if (silentMs >= GRBL_RX_DEAD_MS) return GrblRxLink::DEAD;
    if (silentMs >= GRBL_RX_HICCUP_MS) return GrblRxLink::HICCUP;
    return GrblRxLink::OK;
}
