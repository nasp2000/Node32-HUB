// tcp_modules.cpp — one active protocol module for Node32-TCP.
#include "tcp_modules.h"
#if TCP_MODULES_ACTIVE_BUILD

#include "feature_flags.h"
#include "ConfigManager.h"
#include "commands.h"
#include "modbus_runtime.h"
#include "modbus_csv.h"
#if ENABLE_NET_SNIFFER==1
#include "net_sniffer.h"
#include "net_sniffer_integration.h"
#endif

extern ConfigManager configManager;

static bool        s_initialized = false;
static TcpModuleId s_active = TCP_MOD_NONE;

static bool protoCompiled(uint8_t protocol) {
    if (protocol == 0u) return ENABLE_MODBUS==1 && ENABLE_MODBUS_TCP==1;
    if (protocol == 1u) return ENABLE_S7_CLIENT==1;
    if (protocol == 2u) return ENABLE_OMRON_CLIENT==1;
    return false;
}

bool tcpModuleCompiled(TcpModuleId id) {
    switch (id) {
        case TCP_MOD_MODBUS_TCP: return protoCompiled(0u);
        case TCP_MOD_S7:         return protoCompiled(1u);
        case TCP_MOD_OMRON:      return protoCompiled(2u);
        case TCP_MOD_SNIFFER:    return ENABLE_NET_SNIFFER==1;
        default:                 return false;
    }
}

bool tcpModulesAnyCompiled() {
    for (uint8_t i = 1u; i <= 4u; ++i) {
        if (tcpModuleCompiled((TcpModuleId)i)) return true;
    }
    return false;
}

const char* tcpModuleKey(TcpModuleId id) {
    switch (id) {
        case TCP_MOD_MODBUS_TCP: return "modbus_tcp";
        case TCP_MOD_S7:         return "s7";
        case TCP_MOD_OMRON:      return "omron";
        case TCP_MOD_SNIFFER:    return "sniffer";
        default:                 return "";
    }
}

TcpModuleId tcpModuleFromKey(const String& key) {
    if (key == "modbus_tcp" || key == "modbus" || key == "modbus-tcp") return TCP_MOD_MODBUS_TCP;
    if (key == "s7") return TCP_MOD_S7;
    if (key == "omron" || key == "fins") return TCP_MOD_OMRON;
    if (key == "sniffer" || key == "net-sniffer" || key == "ethernet_sniffer") return TCP_MOD_SNIFFER;
    return TCP_MOD_NONE;
}

const char* tcpModuleLabel(TcpModuleId id) {
    switch (id) {
        case TCP_MOD_MODBUS_TCP: return "Modbus TCP";
        case TCP_MOD_S7:         return "S7 / Siemens";
        case TCP_MOD_OMRON:      return "Omron / FINS";
        case TCP_MOD_SNIFFER:    return "Network Sniffer";
        default:                 return "None";
    }
}

const char* tcpModuleProfile(TcpModuleId id) {
    switch (id) {
        case TCP_MOD_MODBUS_TCP: return "Modbus TCP master/client · port 502";
        case TCP_MOD_S7:         return "S7comm over ISO-on-TCP · port 102";
        case TCP_MOD_OMRON:      return "FINS/TCP · port 9600";
        case TCP_MOD_SNIFFER:    return "Passive Ethernet sniffer · Modbus TCP / S7 / FINS";
        default:                 return "";
    }
}

const char* tcpModulePath(TcpModuleId id) {
    switch (id) {
        case TCP_MOD_MODBUS_TCP: return "/modbus-tcp";
        case TCP_MOD_S7:         return "/s7";
        case TCP_MOD_OMRON:      return "/omron";
        case TCP_MOD_SNIFFER:    return "/net-sniffer";
        default:                 return "/protocols";
    }
}

// Legacy/missing key: pick the first compiled protocol that has an enabled
// device in /config/modbus (priority Modbus TCP -> S7 -> Omron).
static TcpModuleId deriveFromDevices() {
    JsonVariant mbSec = configManager.getSection("modbus");
    if (!mbSec.is<JsonObject>()) return TCP_MOD_NONE;
    JsonArray devs = mbSec["devices"].as<JsonArray>();
    for (uint8_t proto = 0u; proto <= 2u; ++proto) {
        if (!protoCompiled(proto)) continue;
        for (JsonVariant d : devs) {
            if ((d["protocol"] | (uint8_t)0) == proto && (bool)(d["enabled"] | false)) {
                if (proto == 0u) return TCP_MOD_MODBUS_TCP;
                if (proto == 1u) return TCP_MOD_S7;
                return TCP_MOD_OMRON;
            }
        }
    }
    return TCP_MOD_NONE;
}

static TcpModuleId readStored() {
    const String key = configManager.getModbusModuleActive();
    if (key == "none") {
        if (configManager.getSnifferEnabled() && tcpModuleCompiled(TCP_MOD_SNIFFER)) return TCP_MOD_SNIFFER;
        return TCP_MOD_NONE;
    }
    const TcpModuleId id = tcpModuleFromKey(key);
    if (id != TCP_MOD_NONE && tcpModuleCompiled(id)) return id;
    const TcpModuleId derived = deriveFromDevices();
    if (derived != TCP_MOD_NONE) return derived;
    if (configManager.getSnifferEnabled() && tcpModuleCompiled(TCP_MOD_SNIFFER)) return TCP_MOD_SNIFFER;
    return TCP_MOD_NONE;
}

// Persist the exclusive state: module_active + modbus flags + sniffer.enabled.
static void persistState(TcpModuleId id) {
    const String wantKey = (id == TCP_MOD_NONE) ? String("none") : String(tcpModuleKey(id));
    bool modbusDirty = false;
    if (configManager.getModbusModuleActive() != wantKey) {
        configManager.setModbusModuleActive(wantKey);
        modbusDirty = true;
    }
    const bool wantEn = (id == TCP_MOD_MODBUS_TCP);
    JsonVariant mbSec = configManager.getSection("modbus");
    const bool curEn = mbSec.is<JsonObject>() ? (bool)(mbSec["enabled"] | false) : false;
    const bool curTcp = mbSec.is<JsonObject>() ? (bool)(mbSec["tcp_enabled"] | false) : false;
    if (curEn != wantEn || curTcp != wantEn) {
        configManager.setModbusModuleFlags(wantEn, wantEn);
        modbusDirty = true;
    }
    if (modbusDirty) configManager.saveSection("modbus");
#if ENABLE_NET_SNIFFER==1
    const bool wantSniffer = (id == TCP_MOD_SNIFFER);
    if (configManager.getSnifferEnabled() != wantSniffer) {
        configManager.setSnifferEnabled(wantSniffer);
        configManager.saveSection("sniffer");
    }
#endif
}

// Stop the previously active module first, then start only the new owner.
// Sniffer off frees its PSRAM pools + worker stack; sniffer on stops PLC poll.
static void applyActiveModule(TcpModuleId oldId, TcpModuleId newId) {
    (void)oldId;
#if ENABLE_NET_SNIFFER==1
    if (newId == TCP_MOD_SNIFFER) {
        modbusRuntimeApplyActiveProtocol();   // active == SNIFFER: stops poll/slave
        (void)modbusCsvFlushNow();            // persist any PLC rows before idle
        netSnifferIntegrationReloadConfig();
        if (!netSnifferIsReady()) (void)netSnifferSetEnabled(true);
        return;
    }
    if (netSnifferIsReady()) {
        (void)netSnifferCsvFlushNow();
        (void)netSnifferSetEnabled(false);
    }
#endif
    modbusRuntimeApplyActiveProtocol();
    (void)modbusCsvFlushNow();
}

TcpModuleId tcpModulesActive() {
    if (!s_initialized) tcpModulesBegin();
    return s_active;
}

bool tcpModuleIsActive(TcpModuleId id) {
    return id != TCP_MOD_NONE && tcpModulesActive() == id;
}

bool tcpModuleAllowsProtocol(uint8_t protocol) {
    const TcpModuleId a = tcpModulesActive();
    if (a == TCP_MOD_MODBUS_TCP) return protocol == 0u;
    if (a == TCP_MOD_S7)         return protocol == 1u;
    if (a == TCP_MOD_OMRON)      return protocol == 2u;
    return false;
}

bool tcpModulesActivate(TcpModuleId id) {
    if (id == TCP_MOD_NONE || !tcpModuleCompiled(id)) return false;
    const TcpModuleId old = tcpModulesActive();
    if (old == id) {
#if ENABLE_NET_SNIFFER==1
        if (id == TCP_MOD_SNIFFER) {
            netSnifferIntegrationReloadConfig();
            if (!netSnifferIsReady()) (void)netSnifferSetEnabled(true);
        }
#endif
        return true;
    }
    s_active = id;
    s_initialized = true;
    persistState(id);
    applyActiveModule(old, id);
    sendVirtualMessage(String(F("[TCP] Protocol module active: ")) + tcpModuleLabel(id), INFO);
    return true;
}

void tcpModulesDeactivate() {
    const TcpModuleId old = tcpModulesActive();
    s_active = TCP_MOD_NONE;
    s_initialized = true;
    persistState(TCP_MOD_NONE);
    applyActiveModule(old, TCP_MOD_NONE);
    sendVirtualMessage(F("[TCP] Protocol modules deactivated"), INFO);
}

void tcpModulesBegin() {
    if (s_initialized) return;
    s_initialized = true;
    s_active = readStored();
    persistState(s_active);
}

String tcpModulesJson() {
    const TcpModuleId active = tcpModulesActive();
    String j = String(F("{\"active\":\"")) + tcpModuleKey(active) +
               F("\",\"any\":") + (tcpModulesAnyCompiled() ? F("true") : F("false")) +
               F(",\"modules\":[");
    bool first = true;
    for (uint8_t i = 1u; i <= 4u; ++i) {
        const TcpModuleId id = (TcpModuleId)i;
        if (!tcpModuleCompiled(id)) continue;
        if (!first) j += ',';
        first = false;
        j += F("{\"id\":\""); j += tcpModuleKey(id);
        j += F("\",\"label\":\""); j += tcpModuleLabel(id);
        j += F("\",\"profile\":\""); j += tcpModuleProfile(id);
        j += F("\",\"page\":\""); j += tcpModulePath(id);
        j += F("\",\"active\":"); j += (id == active) ? F("true") : F("false");
        j += '}';
    }
    j += "]}";
    return j;
}

#endif // TCP_MODULES_ACTIVE_BUILD
