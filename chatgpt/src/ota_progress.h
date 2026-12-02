// ota_progress.h — live OTA visibility (T52 follow-up).
//
// The OTA handlers log with directLogPrintln(), which goes to Serial (and
// telnet) but NOT to the PSRAM web-monitor buffer, so an OTA that stalls leaves
// no trace on /monitor (the only channel when the board has no USB attached).
// The handlers now also push their phases with sendVirtualMessage(), and the
// loop watches a "no chunk for N seconds" window to say so, instead of leaving
// the page spinning with no clue.
#pragma once

#include <Arduino.h>

extern volatile bool otaUploadActive;        // set by the handler, cleared on end/abort
extern volatile unsigned long otaLastChunkMs; // millis() of the last uploaded chunk

// Called from loop(): report a stalled upload (no chunk for 20 s), once.
void otaProgressTick();
