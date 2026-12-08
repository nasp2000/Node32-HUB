// modbus_poll.cpp
// FreeRTOS polling task for Modbus RTU master.
// Iterates over all enabled devices, reads each register on schedule,
// retries on error, updates in-memory state, and optionally logs to SD.

#include "modbus_poll.h"

#include "feature_flags.h"
#if ENABLE_MODBUS==1

#include <Arduino.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include "feature_flags.h"
#include "modbus_tcp.h" // TCP client for isTcp devices
#include "modbus_runtime.h" // g_modbusMutex
#include "modbus_block.h" // contiguous reads (one request per block)
#include "modbus_csv.h" // standard day CSV (same layout as TDK/IPG)
#include "log.h"        // logEvent()

// Task configuration
#define MB_POLL_TASK_STACK  6144
#define MB_POLL_TASK_PRIO   2
#define MB_POLL_TASK_CORE   0   // Core 0: same as SD and email background tasks

// State
static TaskHandle_t      _taskHandle     = nullptr;
static ModbusDevice*     _devices        = nullptr;
static uint8_t           _deviceCount    = 0;
static volatile bool     _running        = false;
static volatile uint8_t  _immediateReq   = 0xFF; // 0xFF = no pending request
static ModbusSdWriteFn   _sdWriteFn      = nullptr;
static ModbusRxInjectFn  _rxInjectFn     = nullptr; // Inject into web RX ring buffer (bufferDados)

// ---- Internal: log one register value to SD pipeline ----------------

static void _logToSd(const ModbusDevice& dev, const ModbusRegister& reg) {
    if (!_sdWriteFn) return;

    // Build sanitized CSV key: "mb_<slaveId>_<label>", lowercase, spaces→'_'
    char key[52];
    snprintf(key, sizeof(key), "mb_%u_%s", (unsigned)dev.slaveId, reg.label);
    for (char* p = key; *p; ++p) {
        if (*p >= 'A' && *p <= 'Z') { *p += 32; }
        else if (*p == ' ')         { *p = '_'; }
        else if (!(*p >= 'a' && *p <= 'z') && !(*p >= '0' && *p <= '9') && *p != '_') { *p = '_'; }
    }

    char line[192];
    if (reg.logPretty) {
        // Human-readable with [MODBUS] prefix for easy SD file filtering:
        // "[MODBUS] DEV:<name> | FC<fc> | REG:<addr> | <label> | <value> <unit> | OK"
        snprintf(line, sizeof(line), "[MODBUS] DEV:%s | FC%02X | REG:%04X | %s | %.4g %s | OK",
                 dev.name, (unsigned)reg.fc, (unsigned)reg.address,
                 reg.label, reg.lastValue, reg.unit[0] ? reg.unit : "-");
    } else {
        // Minimal CSV — compatible with recipient rule engine: "mb_<id>_<label>, <value>"
        snprintf(line, sizeof(line), "%s, %.4g", key, reg.lastValue);
    }
    // Feeds the Modbus chart only: the pipeline routes source "MODBUS" to the
    // chart parser; persistence is the standard day CSV in modbus_csv.cpp.
    _sdWriteFn("MODBUS", line, strlen(line), (unsigned long)millis());
}

// ---- Internal: poll all registers of one device --------------------

// CSV fields never contain the delimiter (device names and labels are free text).
static String _csvField(const String& in) {
    String out = in;
    out.replace(',', ';');
    out.replace('\r', ' ');
    out.replace('\n', ' ');
    return out;
}

// One CSV row per logged register, with every field the page knows about.
static void _appendCsvRow(String& rows, const ModbusDevice& dev,
                          const ModbusRegister& reg, bool ok) {
    time_t now = time(nullptr);
    struct tm ti = {};
    localtime_r(&now, &ti);
    char ts[20];
    snprintf(ts, sizeof(ts), "%04d-%02d-%02d %02d:%02d:%02d",
             ti.tm_year + 1900, ti.tm_mon + 1, ti.tm_mday,
             ti.tm_hour, ti.tm_min, ti.tm_sec);
    char row[224];
    snprintf(row, sizeof(row), "%s,%s,%u,%u,%u,%s,%u,%s,%.3f,%s,%.4g,%.4g,%u\n",
             ts, _csvField(String(dev.name)).c_str(), (unsigned)dev.slaveId,
             (unsigned)reg.fc, (unsigned)reg.address, modbusCsvTypeName((uint8_t)reg.dataType),
             (unsigned)reg.bitIndex, _csvField(String(reg.label)).c_str(),
             (double)reg.lastValue, _csvField(String(reg.unit)).c_str(),
             (double)reg.scale, (double)reg.offset, ok ? 1u : 0u);
    rows += row;
}

static void _pollDevice(ModbusDevice& dev) {
    if (!dev.enabled || dev.registerCount == 0) return;

    // Read contiguous registers in one request each: 32 tags = 1..n requests,
    // not 32 TCP connections.
    uint8_t     order[MODBUS_MAX_REGISTERS];
    ModbusBlock blocks[MODBUS_MAX_REGISTERS];
    uint16_t    blockBuf[MODBUS_MAX_REGISTERS] = { 0 };
    const uint8_t nb = modbusBuildBlocks(dev.registers, dev.registerCount,
                                         order, blocks, MODBUS_MAX_REGISTERS);
    String csvRows;
    csvRows.reserve(256);

    for (uint8_t bi = 0; bi < nb; ++bi) {
        const ModbusBlock& b = blocks[bi];
        bool ok = false;

        for (uint8_t attempt = 0; attempt <= dev.retries; attempt++) {
            if (dev.isTcp) {
                ok = modbusTcpReadRegs(dev, b.fc, b.start, b.count,
                                       dev.timeoutMs, blockBuf);
            } else {
                ok = modbusRtuReadRegs(dev.slaveId, b.fc, b.start, b.count,
                                       dev.timeoutMs, blockBuf);
            }
            if (ok) break;
        }

        for (uint8_t k = b.first; k < b.last; ++k) {
            ModbusRegister& reg = dev.registers[order[k]];
            reg.lastOk     = ok;
            reg.lastReadMs = (uint32_t)millis();

            if (ok) {
                dev.pollCount++;
                reg.lastValue = modbusDecodeValue(reg, &blockBuf[reg.address - b.start]);
                if (reg.logToSd) _logToSd(dev, reg);
            } else {
                dev.errorCount++;
            }
            if (reg.logToSd) _appendCsvRow(csvRows, dev, reg, ok);
        }
    }
    modbusCsvAppendRows(csvRows);
    dev.lastPollMs = (uint32_t)millis();

    // Aggregate all successfully read registers into a single monitor line:
    // "[DEV_NAME] Label: value unit | Label2: value2 unit2"
    // This mirrors the sensor injection pattern instead of injecting one line per register.
    if (_rxInjectFn) {
        char agg[256];
        int pos = snprintf(agg, sizeof(agg), "[%s]", dev.name);
        bool first = true;
        for (uint8_t ri = 0; ri < dev.registerCount && pos < (int)sizeof(agg) - 1; ri++) {
            const ModbusRegister& reg = dev.registers[ri];
            if (!reg.logToSd || !reg.lastOk) continue;
            int w = snprintf(agg + pos, sizeof(agg) - pos,
                             "%s %s: %.4g%s%s",
                             first ? "" : " |",
                             reg.label, reg.lastValue,
                             reg.unit[0] ? " " : "", reg.unit);
            if (w > 0) pos += w;
            first = false;
        }
        if (!first) { // Only inject if at least one register was included
            _rxInjectFn(agg, (size_t)pos);
        }
    }
}

// ---- FreeRTOS task function ----------------------------------------

static void _pollTask(void* /*param*/) {
    while (_running) {
        uint32_t now = (uint32_t)millis();

        // Service an immediate poll request (from web handler or command)
        uint8_t imm = _immediateReq;
        if (imm < _deviceCount) {
            _immediateReq = 0xFF;
            _pollDevice(_devices[imm]);
        }

        // Regular schedule: poll devices whose interval has elapsed
        // Hold the mutex while iterating so a concurrent config reload
        // (modbusLoadDevicesFromConfig) does not zero the array mid-loop.
        if (xSemaphoreTake(g_modbusMutex, pdMS_TO_TICKS(10)) == pdTRUE) {
            for (uint8_t i = 0; i < _deviceCount; i++) {
                ModbusDevice& dev = _devices[i];
                if (!dev.enabled) continue;
                // Skip TCP devices with no host configured
                if (dev.isTcp && !dev.tcpHost[0]) continue;
                // Skip RTU devices if UART1 is not ready
                if (!dev.isTcp && !modbusRtuIsReady()) continue;
                if ((now - dev.lastPollMs) >= dev.pollIntervalMs) {
                    _pollDevice(dev);
                }
            }
            xSemaphoreGive(g_modbusMutex);
        }

        vTaskDelay(pdMS_TO_TICKS(50)); // 50 ms granularity; low-overhead between polls
    }
    vTaskDelete(nullptr); // Self-delete when stopped
}

// ---- Public API ----------------------------------------------------

void modbusPollSetCallbacks(ModbusSdWriteFn sdWrite, ModbusRxInjectFn rxInject) {
    _sdWriteFn   = sdWrite;
    _rxInjectFn  = rxInject;
}

void modbusPollBegin(ModbusDevice* devices, uint8_t count) {
    if (_running) return;
    // Allow starting even when RTU is not ready — TCP-only setups don't need UART1.
    _devices     = devices;
    _deviceCount = count;
    _running     = true;
    xTaskCreatePinnedToCore(_pollTask, "modbus_poll",
                             MB_POLL_TASK_STACK, nullptr,
                             MB_POLL_TASK_PRIO, &_taskHandle,
                             MB_POLL_TASK_CORE);
    logEvent("MODBUS", "poll task started");
}

void modbusPollStop() {
    _running = false;
    // Wait up to 300 ms for the task to exit naturally via _running=false check
    for (int i = 0; i < 6 && _taskHandle != nullptr; i++) {
        vTaskDelay(pdMS_TO_TICKS(50));
    }
    _taskHandle = nullptr;
    logEvent("MODBUS", "poll task stopped");
}

bool modbusPollIsRunning() { return _running; }

void modbusPollRequestImmediate(uint8_t deviceIndex) {
    if (deviceIndex < _deviceCount) _immediateReq = deviceIndex;
}

#endif // ENABLE_MODBUS==1
