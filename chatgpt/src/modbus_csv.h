// modbus_csv.h
// Standard module CSV for Modbus readings (same convention as TDK/IPG):
// /{sys}/{sys}_MODBUS_DD-MM-YYYY.csv on SD, LittleFS mirror under /data.
#pragma once

#include <Arduino.h>

#include "feature_flags.h"

#if ENABLE_MODBUS==1 || ENABLE_IR_CLIMATE==1

// Passive sniffer raw CSV never rides EMAILDAY, so its parts may grow larger
// than the 1 MB email-friendly day-file limit (appends stay PSRAM-buffered).
#define MODBUS_CSV_RAW_SNIFFER_ROTATE_BYTES (10UL * 1024UL * 1024UL)

// One append per device poll (rows already newline-terminated). Called by the
// polling task only when at least one register has "Log" enabled.
bool modbusCsvAppendRows(const String& rows, const char* source = "MODBUS");

// Same standard sink with a caller-supplied first-line header (e.g. SNIFFER raw CSV).
bool modbusCsvAppendRowsWithHeader(const String& rows, const char* source, const char* header);

// Same, with an explicit day file name "DD-MM-YYYY" (used by buffered writers
// flushing lines after midnight); nullptr/empty uses the current local day.
bool modbusCsvAppendRowsForDay(const String& rows, const char* source, const char* header,
                               const char* dayOverride);

// Direct buffer variant (no String copy): used by PSRAM-buffered writers.
bool modbusCsvAppendBufferForDay(const char* data, size_t len, const char* source,
                                 const char* header, const char* dayOverride);

// Flush the PSRAM-buffered module CSV sink now (module switch / shutdown).
// Returns true when there is nothing pending or the write succeeded.
bool modbusCsvFlushNow();
// Main-loop tick: flushes the module CSV buffer at sdcard.flush_interval (30m).
void modbusCsvLoop();

// "UINT16"/"INT16"/"UINT32"/"INT32"/"FLOAT32"/"BIT" for the CSV "type" column.
const char* modbusCsvTypeName(uint8_t dataType);

// Number of successful CSV appends (any sink). Used by read-only diagnostics.
uint32_t modbusCsvWriteCount();

#else

static inline bool modbusCsvAppendRows(const String&, const char* = "MODBUS") { return false; }
static inline bool modbusCsvAppendRowsWithHeader(const String&, const char*, const char*) { return false; }
static inline bool modbusCsvAppendRowsForDay(const String&, const char*, const char*, const char*) { return false; }
static inline bool modbusCsvAppendBufferForDay(const char*, size_t, const char*, const char*, const char*) { return false; }
static inline bool modbusCsvFlushNow() { return true; }
static inline void modbusCsvLoop() {}
static inline const char* modbusCsvTypeName(uint8_t) { return ""; }
static inline uint32_t modbusCsvWriteCount() { return 0; }

#endif
