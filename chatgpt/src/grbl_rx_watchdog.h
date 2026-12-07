// grbl_rx_watchdog.h — when is "no response" a real problem?
//
// A controller answers every '?' within milliseconds, even while its planner is
// full, so the link test that matters is "a poll we sent was never answered".
// The old rule (30 s without any byte) is also produced by a busy controller and
// paused healthy jobs on the bench, so it survives only as a backstop for when
// polling is disabled or its writes are failing.
//
// Pure arithmetic, no ESP32 dependencies: unit-tested by tests/native.
#pragma once
#include <stdint.h>

#define GRBL_RX_STALL_BACKSTOP_MS 30000UL  // no polling, or polls not going out
#define GRBL_RX_STALL_MIN_MS       1500UL  // floor for the poll-based window
#define GRBL_RX_POLL_RECENT_MS     5000UL  // "a '?' went out a moment ago"

static inline bool grblRxPollRecent(uint32_t nowMs, uint32_t lastPollOkMs) {
    return lastPollOkMs != 0 && (uint32_t)(nowMs - lastPollOkMs) <= GRBL_RX_POLL_RECENT_MS;
}

// Three missed poll intervals (+ slack) while polls are going out, else the
// backstop. Never longer than the backstop, never shorter than the floor.
static inline uint32_t grblRxStallDeadlineMs(uint32_t pollIntervalMs, bool pollRecent) {
    if (!pollRecent || pollIntervalMs == 0) return GRBL_RX_STALL_BACKSTOP_MS;
    const uint32_t window = pollIntervalMs * 3UL + 500UL;
    if (window >= GRBL_RX_STALL_BACKSTOP_MS) return GRBL_RX_STALL_BACKSTOP_MS;
    return (window < GRBL_RX_STALL_MIN_MS) ? GRBL_RX_STALL_MIN_MS : window;
}
