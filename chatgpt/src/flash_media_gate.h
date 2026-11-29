#pragma once
// flash_media_gate.h — defer background LittleFS writes while video/stream runs
// (P5 of docs/esp32-p4-repos-analise.md).
//
// A flash sector erase holds the cache off for ~45 ms (400 ms worst case), and
// programming stalls every task not in internal RAM. A config save or telemetry
// flush that lands mid-recording drops camera frames and can starve the SD
// writer, so background flushes wait for a segment boundary instead.
//
// Forced flushes (before reboot/OTA) must bypass the gate or the config change
// that triggered them is lost. Pure decision so it is unit-tested on the host.
#include <stdbool.h>

static inline bool flashWriteDeferred(bool mediaActive, bool forced) {
    return mediaActive && !forced;
}
