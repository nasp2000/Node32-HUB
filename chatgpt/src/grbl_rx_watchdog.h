// grbl_rx_watchdog.h — what to do about silence on the GRBL link?
//
// A job must never stop because the link went quiet. The machine simply runs out
// of blocks, waits, and the stream continues when the acks come back - real 1-3 s
// gaps happen on the S3 (USB host tasks share core 0 with Wi-Fi) and a dead
// adapter is the same symptom, only longer. So silence is only *reported*: HICCUP
// once, then DEAD (still waiting, repeated warnings). Pausing is never an answer;
// the only automatic stop left is "link alive but no acks" (grbl_sender_update).
//
// Pure arithmetic, no ESP32 dependencies: unit-tested by tests/native.
#pragma once
#include <stdint.h>

#define GRBL_RX_HICCUP_MS 1500UL    // start warning (no state change)
#define GRBL_RX_DEAD_MS   60000UL   // report "no reply", keep waiting

enum class GrblRxLink : uint8_t { OK, HICCUP, DEAD };

static inline GrblRxLink grblRxLinkState(uint32_t silentMs) {
    if (silentMs >= GRBL_RX_DEAD_MS) return GrblRxLink::DEAD;
    if (silentMs >= GRBL_RX_HICCUP_MS) return GrblRxLink::HICCUP;
    return GrblRxLink::OK;
}
