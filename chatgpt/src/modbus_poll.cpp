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
#include "tcp_modules.h"    // one active protocol module at a time (Node32-TCP)
#include "modbus_block.h" // contiguous reads (one request per block)
#include "modbus_rx_line.h"
#if ENABLE_S7_CLIENT == 1
#include "s7_client.h"     // S7comm client
#endif
#if ENABLE_OMRON_CLIENT == 1
#include "omron_client.h"  // Omron FINS/TCP client
#endif
#if ENABLE_OMRON_CLIENT == 1
// Helpers partilhados (definidos mais abaixo, junto do poll): declarados aqui
// porque o bloco Omron aparece antes deles no ficheiro.
static void _logToSd(const ModbusDevice& dev, const ModbusRegister& reg);
static void _appendCsvRow(String& rows, const ModbusDevice& dev, const ModbusRegister& reg, bool ok);
static void _finishDevicePoll(ModbusDevice& dev, String& csvRows);

// FINS/TCP: uma ligação por dispositivo, reutilizada (o PLC também tem limites).
struct OmronLink { OmronClient client; bool open; uint32_t lastUseMs; char key[48]; };
static OmronLink _omLinks[4];

static void _omLinkKey(char* out, size_t cap, const ModbusDevice& dev) {
    snprintf(out, cap, "%s:%u/%u", dev.tcpHost, (unsigned)(dev.tcpPort ? dev.tcpPort : 9600),
             (unsigned)dev.omronNode);
}

static void _pollDeviceOmron(ModbusDevice& dev, uint8_t devIndex) {
    String csvRows;
    csvRows.reserve(256);
    OmronLink& lk = _omLinks[devIndex % 4];
    const uint32_t now = millis();
    char key[48]; _omLinkKey(key, sizeof(key), dev);
    if (lk.open && strcmp(lk.key, key) != 0) { omronClose(lk.client); lk.open = false; }
    if (!lk.open) {
        const uint16_t port = dev.tcpPort ? dev.tcpPort : 9600;
        const uint32_t tmo = (dev.timeoutMs > 4000) ? dev.timeoutMs : 5000;
        lk.open = omronConnect(lk.client, dev.tcpHost, port, dev.omronNode, tmo, dev.omronUdp);
        if (lk.open) strncpy(lk.key, key, sizeof(lk.key) - 1);
    }
    dev.omronErr = 0; dev.omronCode = 0;
    if (!lk.open) dev.omronErr = 1;

    // Uma leitura cobre o intervalo [menor,maior] dos registos deste PLC.
    uint16_t lo = 0xFFFF, hi = 0;
    for (uint8_t i = 0; i < dev.registerCount; ++i) {
        const ModbusRegister& r = dev.registers[i];
        if (r.address < lo) lo = r.address;
        if (r.address + 1 > hi) hi = (uint16_t)(r.address + 1);
    }
    bool anyOk = false;
    if (lk.open && lo != 0xFFFF && hi > lo && (hi - lo) <= OMRON_MAX_WORDS) {
        uint16_t words[OMRON_MAX_WORDS];
        uint16_t endCode = 0xFFFF;
        const uint16_t area = dev.omronArea ? dev.omronArea : OMRON_AREA_DM;
        const uint16_t cnt = (uint16_t)(hi - lo);
        if (omronReadWords(lk.client, area, lo, cnt, words, &endCode)) {
            for (uint8_t i = 0; i < dev.registerCount; ++i) {
                ModbusRegister& r = dev.registers[i];
                r.lastOk     = true;
                r.lastValue  = modbusDecodeValue(r, &words[r.address - lo]);
                r.lastReadMs = (uint32_t)millis();
                anyOk = true;
                if (r.logToSd) _logToSd(dev, r);
                _appendCsvRow(csvRows, dev, r, true);
            }
        } else {
            dev.omronErr = 2; dev.omronCode = endCode;
        }
    }
    if (!anyOk) {
        for (uint8_t i = 0; i < dev.registerCount; ++i) {
            dev.registers[i].lastOk = false;
            _appendCsvRow(csvRows, dev, dev.registers[i], false);
        }
    }
    if (anyOk) dev.pollCount++; else dev.errorCount++;
    if (lk.client.fd < 0) lk.open = false;
    lk.lastUseMs = now;
    _finishDevicePoll(dev, csvRows);
}
#endif // ENABLE_OMRON_CLIENT

#if ENABLE_S7_CLIENT == 1
#endif // RX-buffer line the alert/recipient rules scan
#include "modbus_csv.h" // standard day CSV (same layout as TDK/IPG)
#include "diag_trace.h" // RTC breadcrumbs + CPU-hog sampler
#include "log.h"        // logEvent()

// Task configuration
#define MB_POLL_TASK_STACK  16384   // chart flush + CSV (SD+LittleFS) run inside this task; 6 KB overflowed on the 2nd poll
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
    const bool isS7 = (dev.protocol == 1);
    // Prefixo por fonte: s7_ / omron_ / mb_ (o chart usa a mesma chave).
    const char* keyPrefix = isS7 ? "s7" : (dev.protocol == 2 ? "omron" : "mb");
    snprintf(key, sizeof(key), "%s_%u_%s", keyPrefix, (unsigned)dev.slaveId, reg.label);
    for (char* p = key; *p; ++p) {
        if (*p >= 'A' && *p <= 'Z') { *p += 32; }
        else if (*p == ' ')         { *p = '_'; }
        else if (!(*p >= 'a' && *p <= 'z') && !(*p >= '0' && *p <= '9') && *p != '_') { *p = '_'; }
    }

    // Chart feed only: the parser expects "mb_<id>_<label>, <value>". The old
    // pretty "[MODBUS] ..." variant was skipped by the parser (it starts with
    // '['), so a device with pretty=true produced no chart at all.
    // The chart column id is 16 bytes (chart_history.h ChartColumnDef::key),
    // so keep the key inside 15 chars or the two sides would disagree.
    if (strlen(key) > 15) key[15] = '\0';
    char line[192];
    snprintf(line, sizeof(line), "%s, %.4g", key, reg.lastValue);
    // Feeds the Modbus chart only: the pipeline routes source "MODBUS" to the
    // chart parser; persistence is the standard day CSV in modbus_csv.cpp.
    const char* srcTag = (dev.protocol == 2) ? "OMRON" : (isS7 ? "S7" : "MODBUS");
    _sdWriteFn(srcTag, line, strlen(line), (unsigned long)millis());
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

// Shared poll tail: CSV rows, last-poll stamp and the RX line the recipient and
// alert rules scan. Both transports (Modbus and S7) end here, so the day CSV,
// the chart feed, recipients, alerts and EMAILDAY see identical data.
static void _finishDevicePoll(ModbusDevice& dev, String& csvRows) {
    modbusCsvAppendRows(csvRows, dev.protocol == 1 ? "S7" : (dev.protocol == 2 ? "OMRON" : "MODBUS"));
    diagTraceMark("modbus:poll_done");
    dev.lastPollMs = (uint32_t)millis();
    if (_rxInjectFn) {
        char agg[256];
        const int pos = modbusBuildRxLine(agg, sizeof(agg), dev.name,
                                          dev.registers, dev.registerCount);
        const char* tag = (dev.protocol == 1) ? "S7" : (dev.protocol == 2 ? "OMRON" : "MODBUS");
        if (pos > 0) _rxInjectFn(tag, agg, (size_t)pos);
    }
}

#if ENABLE_S7_CLIENT == 1
// Uma ligação S7 por dispositivo, REUTILIZADA entre ciclos: um S7-1200 só tem
// ~8 recursos de ligação e cada connect custa 0,5-1 s. Fecha por inactividade
// (120 s), quando a config muda (IP/porta/rack/slot) ou ao parar o poll.
#define S7_MAX_LINKS 4
struct S7Link {
    S7Client client;
    bool     open;
    uint32_t lastUseMs;
    char     key[64];      // host:port/rack/slot para invalidar
};
static S7Link _s7Links[S7_MAX_LINKS];
static uint32_t _s7LastSweepMs = 0;

static void _s7LinkKey(char* out, size_t cap, const ModbusDevice& dev) {
    snprintf(out, cap, "%s:%u/%u/%u", dev.tcpHost,
             (unsigned)(dev.tcpPort ? dev.tcpPort : 102),
             (unsigned)dev.s7Rack, (unsigned)dev.s7Slot);
}

static void _s7CloseAll() {
    for (uint8_t i = 0; i < S7_MAX_LINKS; ++i) {
        if (_s7Links[i].open) { s7Close(_s7Links[i].client); _s7Links[i].open = false; }
        _s7Links[i].key[0] = 0;
    }
}

static void _s7SweepIdle(uint32_t now) {
    if (now - _s7LastSweepMs < 15000) return;
    _s7LastSweepMs = now;
    for (uint8_t i = 0; i < S7_MAX_LINKS; ++i) {
        if (_s7Links[i].open && now - _s7Links[i].lastUseMs > 120000) {
            s7Close(_s7Links[i].client);
            _s7Links[i].open = false;
        }
    }
}

// S7comm device: one connection per cycle, blocks read in PDU-sized batches.
// Registers keep the Modbus model (address = word index in the DB), so the
// day CSV, the RX line and the chart feed are the shared ones; only the file
// source (S7) and the chart key prefix (s7_<id>_<label>) differ.
static void _pollDeviceS7(ModbusDevice& dev, uint8_t devIndex) {
    String csvRows;
    csvRows.reserve(256);
    diagTraceMark("modbus:s7_poll");
    struct _Hog { _Hog(){ diagHogArm(true); } ~_Hog(){ diagHogArm(false); } } _hog;

    uint8_t     order[MODBUS_MAX_REGISTERS];
    ModbusBlock blocks[MODBUS_MAX_REGISTERS];
    uint16_t    blockBuf[MODBUS_MAX_REGISTERS] = { 0 };
    const uint8_t nb = modbusBuildBlocks(dev.registers, dev.registerCount,
                                         order, blocks, MODBUS_MAX_REGISTERS);

    const uint16_t port = dev.tcpPort ? dev.tcpPort : 102;
    // A PLC (or the simulator) answers the COTP handshake in one shot; give it
    // at least 5 s so a busy CPU/web UI does not turn every poll into an error.
    const uint32_t tmo = (dev.timeoutMs > 4000) ? dev.timeoutMs : 5000;
    dev.s7Err = 0; dev.s7Code = 0;

    // Ligação por ciclo: a sessão reutilizada falhava no 2.º ciclo contra um
    // servidor que fecha depois de responder (o caso do nosso simulador e de
    // alguns CPUs). O custo (0,5-1 s por ciclo) é aceitável a 1 min de poll.
    S7Client client;
    const bool link = s7Connect(client, dev.tcpHost, port, dev.s7Rack, dev.s7Slot, tmo);
    if (!link) { dev.s7Err = 1; dev.s7Code = 0; }   // sem ligação (IP/porta/PUT-GET)
    if (!link) {
        for (uint8_t r = 0; r < dev.registerCount; ++r) {
            ModbusRegister& reg = dev.registers[r];
            reg.lastOk = false;
            reg.lastReadMs = (uint32_t)millis();
            dev.errorCount++;
            if (reg.logToSd) _appendCsvRow(csvRows, dev, reg, false);
        }
        _finishDevicePoll(dev, csvRows);
        return;
    }

    uint8_t bi = 0;
    while (bi < nb) {
        S7ReadItem items[8];
        uint8_t    which[8];
        uint8_t    n = 0;
        size_t reqBytes = 12, respBytes = 14;
        while ((uint8_t)(bi + n) < nb && n < 8) {
            const ModbusBlock& b = blocks[bi + n];
            const size_t rq = reqBytes + 12;
            const size_t rs = respBytes + 4u + 2u * b.count;
            if (n > 0 && (rq > client.pduLength || rs > client.pduLength)) break;
            // DB (0x84) por omissão; M/I/Q para diagnóstico de máquina.
            items[n].area       = dev.s7Area ? dev.s7Area : S7_AREA_DB;
            items[n].db         = dev.s7Db ? dev.s7Db : 1;
            items[n].byteOffset = (uint32_t)b.start * 2u;   // word address -> byte
            items[n].words      = b.count;
            which[n] = bi + n;
            reqBytes = rq; respBytes = rs;
            ++n;
        }
        uint16_t words[MODBUS_MAX_REGISTERS];
        const bool ok = s7Read(client, items, n, words);
        if (!ok) { dev.s7Err = 2; dev.s7Code = 0; }               // resposta inválida
        else if (items[0].error) { dev.s7Err = 3; dev.s7Code = items[0].error; }  // erro do PLC
        uint16_t off = 0;
        for (uint8_t k = 0; k < n; ++k) {
            const ModbusBlock& b = blocks[which[k]];
            if (ok) memcpy(blockBuf, &words[off], (size_t)b.count * sizeof(uint16_t));
            off = (uint16_t)(off + b.count);
            for (uint8_t j = b.first; j < b.last; ++j) {
                ModbusRegister& reg = dev.registers[order[j]];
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
        bi = (uint8_t)(bi + n);
    }
    s7Close(client);
    _finishDevicePoll(dev, csvRows);
}
#endif // ENABLE_S7_CLIENT

static void _pollDevice(ModbusDevice& dev) {
    if (!dev.enabled || dev.registerCount == 0) return;
    if (!tcpModuleAllowsProtocol(dev.protocol)) return;
#if ENABLE_S7_CLIENT == 1
#if ENABLE_OMRON_CLIENT == 1
    if (dev.protocol == 2) {
        const uint8_t oi = (uint8_t)(&dev - _devices);
        _pollDeviceOmron(dev, (uint8_t)(oi % 4));
        return;
    }
#endif
    if (dev.protocol == 1) {
        const uint8_t idx = (uint8_t)(&dev - _devices);
        _pollDeviceS7(dev, idx < S7_MAX_LINKS ? idx : (uint8_t)(idx % S7_MAX_LINKS));
        return;
    }
#endif

    // Read contiguous registers in one request each: 32 tags = 1..n requests,
    // not 32 TCP connections.
    uint8_t     order[MODBUS_MAX_REGISTERS];
    ModbusBlock blocks[MODBUS_MAX_REGISTERS];
    uint16_t    blockBuf[MODBUS_MAX_REGISTERS] = { 0 };
    const uint8_t nb = modbusBuildBlocks(dev.registers, dev.registerCount,
                                         order, blocks, MODBUS_MAX_REGISTERS);
    String csvRows;
    csvRows.reserve(256);
    diagTraceMark("modbus:poll_block");
    struct _Hog { _Hog(){ diagHogArm(true); } ~_Hog(){ diagHogArm(false); } } _hog;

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
    _finishDevicePoll(dev, csvRows);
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
                if (!tcpModuleAllowsProtocol(dev.protocol)) continue;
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

bool s7PollWriteValue(uint8_t deviceIndex, uint16_t word, uint16_t value, uint8_t* itemError) {
#if ENABLE_S7_CLIENT == 1
    if (!tcpModuleAllowsProtocol(1u)) return false;
    if (!_devices || deviceIndex >= _deviceCount || _deviceCount == 0) return false;
    ModbusDevice& dev = _devices[deviceIndex];
    if (dev.protocol != 1 || !dev.enabled) return false;
    S7Link& lk = _s7Links[deviceIndex % S7_MAX_LINKS];
    const uint16_t port = dev.tcpPort ? dev.tcpPort : 102;
    const uint32_t tmo = (dev.timeoutMs > 4000) ? dev.timeoutMs : 5000;
    char key[64]; _s7LinkKey(key, sizeof(key), dev);
    if (lk.open && strcmp(lk.key, key) != 0) { s7Close(lk.client); lk.open = false; }
    if (!lk.open) {
        lk.open = s7Connect(lk.client, dev.tcpHost, port, dev.s7Rack, dev.s7Slot, tmo);
        if (lk.open) strncpy(lk.key, key, sizeof(lk.key) - 1);
    }
    if (!lk.open) return false;
    const uint8_t area = dev.s7Area ? dev.s7Area : S7_AREA_DB;
    const bool ok = s7Write(lk.client, area, dev.s7Db ? dev.s7Db : 1,
                            (uint32_t)word * 2u, &value, 1, itemError);
    lk.lastUseMs = millis();
    if (lk.client.fd < 0) lk.open = false;
    return ok;
#else
    (void)deviceIndex; (void)word; (void)value; (void)itemError;
    return false;
#endif
}

bool omronPollWriteValue(uint8_t deviceIndex, uint16_t word, uint16_t value, uint16_t* endCode) {
#if ENABLE_OMRON_CLIENT == 1
    if (!tcpModuleAllowsProtocol(2u)) return false;
    if (!_devices || _deviceCount == 0 || deviceIndex >= _deviceCount) return false;
    ModbusDevice& dev = _devices[deviceIndex];
    if (dev.protocol != 2 || !dev.enabled) return false;
    OmronLink& lk = _omLinks[deviceIndex % 4];
    char key[48]; _omLinkKey(key, sizeof(key), dev);
    if (lk.open && strcmp(lk.key, key) != 0) { omronClose(lk.client); lk.open = false; }
    if (!lk.open) {
        const uint16_t port = dev.tcpPort ? dev.tcpPort : 9600;
        const uint32_t tmo = (dev.timeoutMs > 4000) ? dev.timeoutMs : 5000;
        lk.open = omronConnect(lk.client, dev.tcpHost, port, dev.omronNode, tmo, dev.omronUdp);
        if (lk.open) strncpy(lk.key, key, sizeof(lk.key) - 1);
    }
    if (!lk.open) return false;
    const uint16_t area = dev.omronArea ? dev.omronArea : OMRON_AREA_DM;
    const bool ok = omronWriteWords(lk.client, area, word, 1, &value, endCode);
    lk.lastUseMs = millis();
    if (lk.client.fd < 0) lk.open = false;
    return ok;
#else
    (void)deviceIndex; (void)word; (void)value; (void)endCode;
    return false;
#endif
}

void modbusPollStop() {
    _running = false;
#if ENABLE_S7_CLIENT == 1
    _s7CloseAll();
#endif
    // Wait up to 300 ms for the task to exit naturally via _running=false check
    for (int i = 0; i < 6 && _taskHandle != nullptr; i++) {
        vTaskDelay(pdMS_TO_TICKS(50));
    }
    _taskHandle = nullptr;
    (void)modbusCsvFlushNow();   // persist any buffered module CSV before stop
    logEvent("MODBUS", "poll task stopped");
}

bool modbusPollIsRunning() { return _running; }

void modbusPollRequestImmediate(uint8_t deviceIndex) {
    if (deviceIndex < _deviceCount) _immediateReq = deviceIndex;
}

#endif // ENABLE_MODBUS==1
