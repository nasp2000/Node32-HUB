// modbus_csv.h
// Standard module CSV for Modbus readings (same convention as TDK/IPG):
// /{sys}/{sys}_MODBUS_DD-MM-YYYY.csv on SD, LittleFS mirror under /data.
#pragma once

#include <Arduino.h>

#include "feature_flags.h"

#if ENABLE_MODBUS==1

// One append per device poll (rows already newline-terminated). Called by the
// polling task only when at least one register has "Log" enabled.
void modbusCsvAppendRows(const String& rows, const char* source = "MODBUS");

// Same standard sink with a caller-supplied first-line header (e.g. SNIFFER raw CSV).
void modbusCsvAppendRowsWithHeader(const String& rows, const char* source, const char* header);

// "UINT16"/"INT16"/"UINT32"/"INT32"/"FLOAT32"/"BIT" for the CSV "type" column.
const char* modbusCsvTypeName(uint8_t dataType);

// Number of successful CSV appends (any sink). Used by read-only diagnostics.
uint32_t modbusCsvWriteCount();

#else

static inline void modbusCsvAppendRows(const String&, const char* = "MODBUS") {}
static inline void modbusCsvAppendRowsWithHeader(const String&, const char*, const char*) {}
static inline const char* modbusCsvTypeName(uint8_t) { return ""; }
static inline uint32_t modbusCsvWriteCount() { return 0; }

#endif
