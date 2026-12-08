// modbus_rx_line.h
// Builds the RX-buffer line for one polled device.
//
// Every register that read OK is included, whether or not it is written to the
// day CSV: this line is what lands in bufferDados ("Receção de Dados") and what
// the alert/recipient rules scan. A failed read is never reported as a value.

#pragma once

#include <stdint.h>
#include <stdio.h>

#include "modbus_core.h"

// "[DEV] Label: value unit | Label2: value2 unit2"
// Returns the number of bytes written (0 when nothing read OK or cap is 0).
static inline int modbusBuildRxLine(char* out, size_t cap, const char* devName,
                                    const ModbusRegister* regs, uint8_t count) {
    if (!out || cap == 0) return 0;
    out[0] = '\0';

    int pos = snprintf(out, cap, "[%s]", devName ? devName : "");
    if (pos < 0) return 0;
    if ((size_t)pos >= cap - 1) { out[cap - 1] = '\0'; return (int)(cap - 1); }

    bool first = true;
    for (uint8_t i = 0; i < count && (size_t)pos < cap - 1; ++i) {
        const ModbusRegister& r = regs[i];
        if (!r.lastOk) continue;
        const int w = snprintf(out + pos, cap - (size_t)pos, "%s %s: %.4g%s%s",
                               first ? "" : " |", r.label, (double)r.lastValue,
                               r.unit[0] ? " " : "", r.unit);
        if (w < 0) break;
        if ((size_t)w >= cap - (size_t)pos) { pos = (int)(cap - 1); first = false; break; }
        pos += w;
        first = false;
    }
    if (first) { out[0] = '\0'; return 0; }
    return pos;
}
