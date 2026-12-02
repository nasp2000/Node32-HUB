// ipg_laser_csv.h — standard day CSV row for the IPG laser channel (pure).
//
// The IPG console receives one reply line per command (RCS/RCT/STA/...). The
// channel day file is <sys>/<sys>_IPG_<DD-MM-YYYY>.csv with ONE timestamped row
// per reply, the same shape as every other module file (UID368):
//   timestamp,command,response
// Fields are CSV-quoted only when needed (comma, quote, CR/LF), so an operator
// can open the file directly in a spreadsheet.
//
// Pure / host-testable: tests/native/test_ipg_laser_csv.cpp.
#pragma once

#include <Arduino.h>

#define IPG_CSV_HEADER "timestamp,command,response"

static inline String ipgCsvField(const String& v) {
    bool quote = false;
    for (size_t i = 0; i < v.length(); i++) {
        const char c = v.charAt(i);
        if (c == ',' || c == '"' || c == '\n' || c == '\r') { quote = true; break; }
    }
    if (!quote) return v;
    String out = "\"";
    for (size_t i = 0; i < v.length(); i++) {
        const char c = v.charAt(i);
        if (c == '"') out += "\"\"";
        else out += c;
    }
    out += "\"";
    return out;
}

// One CSV line (no trailing newline): timestamp,command,response.
static inline String ipgCsvRow(const String& timestamp, const String& command, const String& response) {
    return ipgCsvField(timestamp) + "," + ipgCsvField(command) + "," + ipgCsvField(response);
}
