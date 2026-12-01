#pragma once

// rtc_boot_report.h — one compact summary per RTC-RAM area, captured early in
// setup() before the owning module restores/mirrors over the previous run.
//
// Each owner implements its summary in its own translation unit and writes a
// short "key=value ..." string (no leading separator). A cleared/empty output
// means the area is absent or invalid. diag_trace.cpp composes the parts into
// the single RTC_BOOT log line emitted at the end of the boot.
//
// The declarations stay unconditional; callers guard the calls with the same
// feature flags that compile the owner, so a disabled module has no symbol.

#include <stddef.h>

void sensorRtcBootSummary(char* out, size_t cap);
void proximityRtcBootSummary(char* out, size_t cap);
void rebootAnchorRtcBootSummary(char* out, size_t cap);
void modbusUptimeRtcBootSummary(char* out, size_t cap);
void ftpRtcBootSummary(char* out, size_t cap);
void usbHostRtcBootSummary(char* out, size_t cap);
