#pragma once
// /api/serial-monitor window math (header-only, so it is unit-testable off-target).
//
// The PSRAM log ring is addressed by ABSOLUTE sequence numbers: the oldest
// retained message is `oldestAbs`, the newest is `oldestAbs + bufCount - 1`.
//   since -> first message at or after it (a poll delta)
//   until -> exclusive upper bound (the page walking backwards from what it has)
// The resulting window is then capped to its NEWEST `limitMsgs` messages: a
// client that fell behind gets the tail, and `windowStart` tells it that the
// rest of the gap is older (the page refills it with until=<windowStart>).

#include <stddef.h>

struct SerialMonitorWindow {
    size_t first;              // offset in ring order of the first message to emit
    size_t count;              // how many messages to emit
    unsigned long windowStart; // absolute seq of the first emitted message
    unsigned long oldest;      // absolute seq of the oldest retained message
};

static inline SerialMonitorWindow serialMonitorWindow(
    size_t logCount, size_t bufCount,
    bool hasSince, size_t sinceValue,
    bool hasUntil, size_t untilValue,
    int limitMsgs) {
    SerialMonitorWindow w = {0, 0, 0, 0};
    if (bufCount > logCount) bufCount = logCount;
    const size_t oldestAbs = logCount - bufCount;
    size_t begin = 0;
    size_t end = bufCount;

    if (hasSince) {
        begin = (sinceValue > oldestAbs) ? (sinceValue - oldestAbs) : 0;
        if (begin > bufCount) begin = bufCount;
    }
    if (hasUntil) {
        end = (untilValue > oldestAbs) ? (untilValue - oldestAbs) : 0;
        if (end > bufCount) end = bufCount;
    }
    if (end < begin) end = begin;

    size_t count = end - begin;
    if (limitMsgs > 0 && count > (size_t)limitMsgs) {
        begin = end - (size_t)limitMsgs;
        count = (size_t)limitMsgs;
    }

    w.first = begin;
    w.count = count;
    w.windowStart = (unsigned long)(oldestAbs + begin);
    w.oldest = (unsigned long)oldestAbs;
    return w;
}
