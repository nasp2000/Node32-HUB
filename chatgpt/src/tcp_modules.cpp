// tcp_modules.cpp — one active PLC protocol module for Node32-TCP.
#include "tcp_modules.h"
#if TCP_MODULES_ACTIVE_BUILD

#include "ConfigManager.h"
#include "commands.h"
#include "modbus_runtime.h"

extern ConfigManager configManager;

static bool      s_initialized = false;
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
        default:                 return false;
    }
}

bool tcpModulesAnyCompiled() {
    for (uint8_t i = 1u; i <= 3u; ++i) {
        if (tcpModuleCompiled((TcpModuleId)i)) return true;
    }
    return false;
}

const char* tcpModuleKey(TcpModuleId id) {
    switch (id) {
        case TCP_MOD_MODBUS_TCP: return "modbus_tcp";
        case TCP_MOD_S7:         return "s7";
        case TCP_MOD_OMRON:      return "omron";
        default:                 return "";
    }
}

TcpModuleId tcpModuleFromKey(const String& key) {
    if (key == "modbus_tcp" || key == "modbus" || key == "modbus-tcp") return TCP_MOD_MODBUS_TCP;
    if (key == "s7") return TCP_MOD_S7;
    if (key == "omron" || key == "fins") return TCP_MOD_OMRON;
    return TCP_MOD_NONE;
}

const char* tcpModuleLabel(TcpModuleId id) {
    switch (id) {
        case TCP_MOD_MODBUS_TCP: return "Modbus TCP";
        case TCP_MOD_S7:         return "S7 / Siemens";
        case TCP_MOD_OMRON:      return "Omron / FINS";
        default:                 return "None";
    }
}

const char* tcpModuleProfile(TcpModuleId id) {
    switch (id) {
        case TCP_MOD_MODBUS_TCP: return "Modbus TCP master/client · port 502";
        case TCP_MOD_S7:         return "S7comm over ISO-on-TCP · port 102";
        case TCP_MOD_OMRON:      return "FINS/TCP · port 9600";
        default:                 return "";
    }
}

const char* tcpModulePath(TcpModuleId id) {
    switch (id) {
        case TCP_MOD_MODBUS_TCP: return "/modbus-tcp";
        case TCP_MOD_S7:         return "/s7";
        case TCP_MOD_OMRON:      return "/omron";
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
    if (key == "none") return TCP_MOD_NONE;
    const TcpModuleId id = tcpModuleFromKey(key);
    if (id != TCP_MOD_NONE && tcpModuleCompiled(id)) return id;
    if (key.length() == 0) return deriveFromDevices();
    return deriveFromDevices();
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
    configManager.setModbusModuleActive(String(tcpModuleKey(id)));
    // Modbus TCP module owns the Modbus master/TCP socket; S7/Omron keep the
    // Modbus layer off. Device enabled flags stay saved per protocol.
    if (id == TCP_MOD_MODBUS_TCP) configManager.setModbusModuleFlags(true, true);
    else                          configManager.setModbusModuleFlags(false, false);
    configManager.saveSection("modbus");
    s_active = id;
    s_initialized = true;
    modbusRuntimeApplyActiveProtocol();
    sendVirtualMessage(String(F("[TCP] Protocol module active: ")) + tcpModuleLabel(id), INFO);
    return true;
}

void tcpModulesDeactivate() {
    configManager.setModbusModuleActive("none");
    configManager.saveSection("modbus");
    s_active = TCP_MOD_NONE;
    s_initialized = true;
    modbusRuntimeApplyActiveProtocol();
    sendVirtualMessage(F("[TCP] Protocol modules deactivated (Network Sniffer stays independent)"), INFO);
}

void tcpModulesBegin() {
    if (s_initialized) return;
    s_initialized = true;
    const String stored = configManager.getModbusModuleActive();
    s_active = readStored();
    if (s_active != TCP_MOD_NONE) {
        if (stored.length() == 0 || tcpModuleFromKey(stored) != s_active) {
            // First boot after upgrade: persist the legacy single-owner choice
            // and normalise the Modbus master switch for that module.
            configManager.setModbusModuleActive(String(tcpModuleKey(s_active)));
            if (s_active == TCP_MOD_MODBUS_TCP) configManager.setModbusModuleFlags(true, true);
            else                                configManager.setModbusModuleFlags(false, false);
            configManager.saveSection("modbus");
        }
    } else if (stored.length() == 0) {
        configManager.setModbusModuleActive("none");
        configManager.saveSection("modbus");
    }
}

String tcpModulesJson() {
    const TcpModuleId active = tcpModulesActive();
    String j = String(F("{\"active\":\"")) + tcpModuleKey(active) +
               F("\",\"any\":") + (tcpModulesAnyCompiled() ? F("true") : F("false")) +
               F(",\"modules\":[");
    bool first = true;
    for (uint8_t i = 1u; i <= 3u; ++i) {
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
