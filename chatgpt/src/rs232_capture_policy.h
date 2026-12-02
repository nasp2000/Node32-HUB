// rs232_capture_policy.h — ONE .csv per serial port (T52 follow-up, UID368).
//
// The RS232 port is polled by a module (TDK today, Amada/IPG later) that keeps
// its own standard day CSV (timestamp,<columns>). The generic capture sees the
// SAME bytes (it is a passive listener on the same UART), so writing
// RS232_<date>.csv next to TDK_<date>.csv duplicates every measurement and the
// raw file has no columns at all. Rule: when the port is owned by a module that
// writes its own CSV, the generic capture does not create a day file.
// Modules without a CSV (Amada/IPG/plain RS232) keep the capture: it is their
// only file.
//
// Pure / host-testable: tests/native/test_rs232_capture_policy.cpp.
#pragma once

// moduleOwnsPort: a module is enabled and drives this port.
// moduleWritesCsv: that module already writes the standard day CSV.
static inline bool rs232CaptureKeepsDayFile(bool moduleOwnsPort, bool moduleWritesCsv) {
    return !(moduleOwnsPort && moduleWritesCsv);
}
