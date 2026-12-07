// grbl_rx_watchdog.h — when is "no response" a real problem?
//
// A controller answers every '?' within milliseconds, even with a full planner,
// so an unanswered poll is the link test. Counting polls (not seconds) matters:
// a real hiccup of 1-3 s happens on the S3 because the USB client task shares
// core 0 with Wi-Fi, and a 2 s silence rule pauses a healthy job on every one of
// them. A dead link leaves *all* polls unanswered, so ten of them (~5 s at the
// streaming interval) is conclusive.
//
// The old rule (30 s without any byte) survives only as a backstop for builds or
// configs where polling is off or its writes fail.
//
// Pure arithmetic, no ESP32 dependencies: unit-tested by tests/native.
#pragma once
#include <stdint.h>

#define GRBL_RX_STALL_BACKSTOP_MS          30000UL  // polling off / writes failing
#define GRBL_RX_POLL_RECENT_MS              5000UL  // "a '?' went out a moment ago"
#define GRBL_RX_STALL_MAX_UNANSWERED_POLLS      10  // ~5 s at the 500 ms interval

static inline bool grblRxPollRecent(uint32_t nowMs, uint32_t lastPollOkMs) {
    return lastPollOkMs != 0 && (uint32_t)(nowMs - lastPollOkMs) <= GRBL_RX_POLL_RECENT_MS;
}

// Consecutive unanswered polls while we are polling; the silence backstop when
// we are not (so a dead TX can never hide a dead link forever).
static inline bool grblRxStallDue(uint32_t unansweredPolls, uint32_t silentMs, bool pollRecent) {
    if (pollRecent) return unansweredPolls >= (uint32_t)GRBL_RX_STALL_MAX_UNANSWERED_POLLS;
    return silentMs >= GRBL_RX_STALL_BACKSTOP_MS;
}
