// modbus_runtime.cpp
// Definitions for global Modbus device/register table and JSON load/save helpers.
// JSON keys use short names (addr, fc, type, order…) to reduce NVS footprint.

#include "modbus_runtime.h"

#include "feature_flags.h"
#if ENABLE_MODBUS==1

#include "tcp_modules.h"
#include "modbus_poll.h"
#include "modbus_slave.h"
#include "config_manager_runtime.h"
#include "log.h"            // LogLevel (INFO/ERROR) for the allocation message
#include "feature_flags.h"
#include <esp_heap_caps.h>

#if ENABLE_WIFI==1
#include <WiFi.h>
#endif
#if ENABLE_ETHERNET==1
#include "eth_w5500.h"      // ethernetLocalIP(): W5500 or RMII, whichever board
#endif

// 9.7 KB of plain data (no DMA, no ISR) → PSRAM keeps internal heap free.
// Allocated once; falls back to internal RAM so a PSRAM-less board still boots.
ModbusDevice*     g_modbusDevices = nullptr;
uint8_t          g_modbusDeviceCount = 0;
SemaphoreHandle_t g_modbusMutex       = xSemaphoreCreateMutex();
static bool       s_modbusDevicesInPsram = false;

bool modbusNetReady() {
#if ENABLE_WIFI==1
    if (WiFi.status() == WL_CONNECTED && WiFi.localIP() != IPAddress(0, 0, 0, 0)) return true;
#endif
#if ENABLE_ETHERNET==1
    if (ethernetLocalIP() != IPAddress(0, 0, 0, 0)) return true;
#endif
    return false;
}

bool modbusDevicesInit() {
    if (g_modbusDevices) return true;
    g_modbusDevices = (ModbusDevice*)heap_caps_calloc(
        MODBUS_MAX_DEVICES, sizeof(ModbusDevice), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (g_modbusDevices) {
        s_modbusDevicesInPsram = true;
    } else {
        g_modbusDevices = (ModbusDevice*)calloc(MODBUS_MAX_DEVICES, sizeof(ModbusDevice));
    }
    if (!g_modbusDevices) {
        sendVirtualMessage(F("Modbus: device table allocation failed"), ERROR);
        return false;
    }
    sendVirtualMessage(String(F("Modbus: device table in ")) +
                       (s_modbusDevicesInPsram ? F("PSRAM") : F("internal RAM")) +
                       F(" (") + String((unsigned)(MODBUS_MAX_DEVICES * sizeof(ModbusDevice))) + F(" B)"), INFO);
    return true;
}

bool modbusAnyEnabledProtocol(uint8_t protocol) {
    if (!g_modbusDevices || g_modbusDeviceCount == 0) return false;
    for (uint8_t i = 0; i < g_modbusDeviceCount && i < MODBUS_MAX_DEVICES; ++i) {
        if (g_modbusDevices[i].enabled && g_modbusDevices[i].protocol == protocol) return true;
    }
    return false;
}

bool modbusAnyEnabledS7() {
    return modbusAnyEnabledProtocol(1u);
}

bool modbusAnyEnabledOmron() {
    return modbusAnyEnabledProtocol(2u);
}

bool modbusShouldRunPollTask() {
    JsonVariant sec = configManager.getSection("modbus");
    bool mbEn = sec.is<JsonObject>() ? (bool)(sec["enabled"] | false) : false;
#if TCP_MODULES_ACTIVE_BUILD
    const TcpModuleId a = tcpModulesActive();
    if (a == TCP_MOD_MODBUS_TCP) return mbEn && modbusAnyEnabledProtocol(0u);
    if (a == TCP_MOD_S7)         return modbusAnyEnabledProtocol(1u);
    if (a == TCP_MOD_OMRON)      return modbusAnyEnabledProtocol(2u);
    return false;
#else
    return mbEn || modbusAnyEnabledS7();
#endif
}

bool modbusShouldRunSlave() {
    if (!tcpModuleAllowsProtocol(0u)) return false;
    JsonVariant sec = configManager.getSection("modbus");
    if (!sec.is<JsonObject>()) return false;
    bool mbEn = sec["enabled"] | false;
    bool slaveEn = sec["slave_enabled"] | false;
    bool rtuEn = sec["rtu_enabled"] | false;
    bool tcpEn = sec["tcp_enabled"] | false;
    return mbEn && slaveEn && (rtuEn || tcpEn);
}

void modbusRuntimeApplyActiveProtocol() {
    if (modbusPollIsRunning()) modbusPollStop();
#if ENABLE_MODBUS_SLAVE==1
    modbusSlaveEnd();
#endif
    modbusLoadDevicesFromConfig();
#if ENABLE_MODBUS_SLAVE==1
    if (modbusShouldRunSlave()) {
        JsonVariant mbSec = configManager.getSection("modbus");
        bool     slaveRtu = mbSec["rtu_enabled"] | false;
        bool     slaveTcp = mbSec["tcp_enabled"] | false;
        uint8_t  slaveId  = mbSec["slave_id"] | (uint8_t)1;
        int8_t   dePin    = mbSec["rtu_de_pin"] | (int8_t)-1;
        uint32_t slaveBaud = mbSec["rtu_baud"] | (uint32_t)9600;
        modbusSlaveBegin(slaveId, slaveRtu, slaveTcp, dePin, slaveBaud, 502);
    }
#endif
    if (modbusShouldRunPollTask() && g_modbusDeviceCount > 0) {
        modbusPollBegin(g_modbusDevices, g_modbusDeviceCount);
    }
}

uint8_t modbusLoadDevicesFromConfig() {
    if (!modbusDevicesInit()) return 0;
    // Hold the mutex for the entire reload so the poll/slave tasks never see a
    // partially-zeroed table. Every exit path must release it: an early return
    // used to leave it locked and froze the poll task (MODBUS-10).
    xSemaphoreTake(g_modbusMutex, portMAX_DELAY);
    memset(g_modbusDevices, 0, MODBUS_MAX_DEVICES * sizeof(ModbusDevice));
    g_modbusDeviceCount = 0;

    JsonVariant mbSection = configManager.getSection("modbus");
    if (mbSection.is<JsonObject>()) {
        JsonObject mbObj = mbSection.as<JsonObject>();
        if (mbObj.containsKey("devices") && mbObj["devices"].is<JsonArray>()) {
            JsonArray devArr = mbObj["devices"].as<JsonArray>();
            for (JsonObject dev : devArr) {
                if (g_modbusDeviceCount >= MODBUS_MAX_DEVICES) break;

                ModbusDevice& d = g_modbusDevices[g_modbusDeviceCount];
                d.slaveId        = dev["slaveId"]   | (uint8_t)1;
                strlcpy(d.name,    dev["name"]      | "Device", sizeof(d.name));
                d.enabled        = dev["enabled"]   | false;
                d.isTcp          = dev["isTcp"]     | false;
                d.protocol       = dev["protocol"]  | (uint8_t)0;   // 0 Modbus, 1 S7comm
                d.s7Rack         = dev["s7Rack"]    | (uint8_t)0;
                d.s7Slot         = dev["s7Slot"]    | (uint8_t)1;
                d.s7Db           = dev["s7Db"]      | (uint16_t)1;
                d.s7Area         = dev["s7Area"]    | (uint8_t)0x84;
                d.omronNode      = dev["omronNode"] | (uint8_t)0;
                d.omronArea      = dev["omronArea"] | (uint16_t)0x82;
                d.omronUdp       = dev["omronUdp"] | false;
                strlcpy(d.tcpHost, dev["tcpHost"]   | "", sizeof(d.tcpHost));
                d.tcpPort        = dev["tcpPort"]   | (uint16_t)502;
                d.pollIntervalMs = modbusClampPollMs(dev["pollMs"] | MODBUS_POLL_MIN_MS);
                d.retries        = dev["retries"]   | (uint8_t)3;
                d.timeoutMs      = dev["timeoutMs"] | (uint16_t)500;
                d.registerCount  = 0;
                d.pollCount      = 0;
                d.errorCount     = 0;
                d.lastPollMs     = 0;

                if (dev.containsKey("regs") && dev["regs"].is<JsonArray>()) {
                    JsonArray regs = dev["regs"].as<JsonArray>();
                    for (JsonObject reg : regs) {
                        if (d.registerCount >= MODBUS_MAX_REGISTERS) break;
                        ModbusRegister& r = d.registers[d.registerCount];
                        r.address   = reg["addr"]   | (uint16_t)0;
                        r.fc        = (ModbusFunctionCode)(reg["fc"]    | (uint8_t)3);
                        r.dataType  = (ModbusDataType)   (reg["type"]  | (uint8_t)0);
                        r.byteOrder = (ModbusByteOrder)  (reg["order"] | (uint8_t)0);
                        r.bitIndex  = reg["bit"]    | (uint8_t)0;
                        strlcpy(r.label, reg["label"] | "Reg", sizeof(r.label));
                        strlcpy(r.unit,  reg["unit"]  | "",    sizeof(r.unit));
                        r.scale     = reg["scale"]  | 1.0f;
                        r.offset    = reg["offset"] | 0.0f;
                        r.logToSd   = reg["log"]    | false;
                        r.lastValue  = 0.0f;
                        r.lastReadMs = 0;
                        r.lastOk     = false;
                        ++d.registerCount;
                    }
                }
                ++g_modbusDeviceCount;
            }
        }
    }
    const uint8_t loaded = g_modbusDeviceCount;
    xSemaphoreGive(g_modbusMutex);
    return loaded;
}

void modbusSaveDevicesToConfig() {
    if (!g_modbusDevices) return;
    if (xSemaphoreTake(g_modbusMutex, pdMS_TO_TICKS(2000)) != pdTRUE) return;

    JsonVariant mbSection = configManager.getSection("modbus");
    if (mbSection.is<JsonObject>()) {
        JsonObject mbObj = mbSection.as<JsonObject>();
        mbObj.remove("devices");
        JsonArray devArr = mbObj.createNestedArray("devices");
        for (uint8_t i = 0; i < g_modbusDeviceCount; ++i) {
            const ModbusDevice& d = g_modbusDevices[i];
            JsonObject dev = devArr.createNestedObject();
            dev["slaveId"]   = d.slaveId;
            dev["name"]      = d.name;
            dev["enabled"]   = d.enabled;
            dev["isTcp"]     = d.isTcp;
            dev["protocol"]  = d.protocol;
            dev["s7Rack"]    = d.s7Rack;
            dev["s7Slot"]    = d.s7Slot;
            dev["s7Db"]      = d.s7Db;
            dev["s7Area"]    = d.s7Area;
            dev["omronNode"] = d.omronNode;
            dev["omronArea"] = d.omronArea;
            dev["omronUdp"]  = d.omronUdp;
            dev["tcpHost"]   = d.tcpHost;
            dev["tcpPort"]   = d.tcpPort;
            dev["pollMs"]    = d.pollIntervalMs;
            dev["retries"]   = d.retries;
            dev["timeoutMs"] = d.timeoutMs;

            JsonArray regs = dev.createNestedArray("regs");
            for (uint8_t j = 0; j < d.registerCount; ++j) {
                const ModbusRegister& r = d.registers[j];
                JsonObject reg = regs.createNestedObject();
                reg["addr"]   = r.address;
                reg["fc"]     = (uint8_t)r.fc;
                reg["type"]   = (uint8_t)r.dataType;
                reg["order"]  = (uint8_t)r.byteOrder;
                reg["bit"]    = r.bitIndex;
                reg["label"]  = r.label;
                reg["unit"]   = r.unit;
                reg["scale"]  = r.scale;
                reg["offset"] = r.offset;
                reg["log"]    = r.logToSd;
            }
        }
    }
    xSemaphoreGive(g_modbusMutex);
}

#endif // ENABLE_MODBUS==1
