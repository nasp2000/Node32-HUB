// ota_state.h — the OTA phase that survives a POWER CYCLE.
//
// On a board with no serial/USB, RTC RAM (and so diag-trace) is wiped by the
// unplug-needed-to-unstick. This keeps ONE small NVS record: the last phase and
// the uptime when it was written. The OTA handlers, the restart guard and
// safeReboot update it; /api/diag-trace returns it after the next boot, which is
// the only witness of a hard hang.
#pragma once

#include <Arduino.h>

// phase: short literal ("start", "begin", "chunk", "end_ok", "no_reply",
// "guard_fired", "reboot_begin", "esp_restart"). a/b: optional numbers.
void otaStateSet(const char* phase, uint32_t a = 0, uint32_t b = 0);

String otaStatePhase();
uint32_t otaStateMs();
uint32_t otaStateA();

// Called once per boot: increments the boot counter and keeps the phase the
// previous run recorded, so a reset that never comes back is still provable.
void otaStateBoot();
void otaPanicHookInstall();  // capture a panic in RTC RAM + NVS (no serial needed)
uint32_t otaStateBoots();
String otaStatePrev();
uint32_t otaStateRing(); // last 8 reset reasons, 4 bits each (newest = low nibble)
String otaStatePanic();  // last panic as "pc=........ bt=........,........,........,........"
