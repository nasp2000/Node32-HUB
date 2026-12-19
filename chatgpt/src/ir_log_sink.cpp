#include "feature_flags.h"
#include "ir_log_sink.h"
#if ENABLE_IR_CLIMATE==1

#include "modbus_csv.h"
#include <Arduino.h>
#include <stdio.h>

extern void injectDataToRXBuffer(const String& data, const String& source, bool resetInactivity = true);

bool irLogAppend(const IrLog::Entry& e) {
    char row[192];
    size_t n = IrLog::formatCsvRow(e, row, sizeof(row));
    if (n == 0) return false;
    String rows(row);
    rows += '\n';
    return modbusCsvAppendRowsForDay(rows, "IR", IrLog::kCsvHeader, nullptr);
}

static const char* acModeLabel(uint8_t mode) {
    switch (mode) {
        case 0: return "cool";
        case 1: return "heat";
        case 2: return "auto";
        case 3: return "dry";
        case 4: return "fan";
        default: return "unknown";
    }
}

void irLogPublish(const IrLog::Entry& e) {
    irLogAppend(e);
    char line[192];
    if (e.hasSensor) {
        snprintf(line, sizeof(line),
                 "[IR] temp: %.1f C, humidity: %.1f %%, pressure: %.1f hPa, profile: %d, ac: %s, mode: %s, target: %.1f C, action: %s, ok: %d",
                 e.tempCx10 / 10.0, e.humPctx10 / 10.0, e.pressHpaX10 / 10.0,
                 (int)e.profileId, e.acOn ? "on" : "off", acModeLabel(e.acMode),
                 e.targetCx10 / 10.0, IrLog::actionName(e.action), e.ok ? 1 : 0);
    } else {
        snprintf(line, sizeof(line),
                 "[IR] profile: %d, ac: %s, mode: %s, target: %.1f C, action: %s, ok: %d",
                 (int)e.profileId, e.acOn ? "on" : "off", acModeLabel(e.acMode),
                 e.targetCx10 / 10.0, IrLog::actionName(e.action), e.ok ? 1 : 0);
    }
    injectDataToRXBuffer(String(line), String("IR"));
}

#endif
