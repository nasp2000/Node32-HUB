#pragma once
// modbus_report.h — EMAILDAY "Modbus" section (same shape as the HomeE32 sensor
// day report: per-tag summary + a 2-hour table for several metrics).
#include <Arduino.h>

#include "feature_flags.h"

#if ENABLE_MODBUS==1
// Builds the section for the given day ("DD-MM-YYYY") from the Modbus day CSV.
// Returns false when the day has no logged samples (nothing to add).
bool modbusDayReportBuild(const String& dateSuf, String& out);
#else
static inline bool modbusDayReportBuild(const String&, String&) { return false; }
#endif
