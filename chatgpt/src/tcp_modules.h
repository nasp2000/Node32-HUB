#pragma once
// Protocol modules for Node32-TCP: Modbus TCP, S7comm, Omron FINS or the
// Ethernet Network Sniffer. Exactly one module is active at a time; switching
// deactivates the previous one (sniffer stopped to save PSRAM/heap, or PLC
// polling stopped when the sniffer is active).
#include <Arduino.h>
#include "feature_flags.h"

#if ENABLE_MODBUS==1 && defined(SELECTED_PACK) && SELECTED_PACK == PACK_NODE32_TCP
#define TCP_MODULES_ACTIVE_BUILD 1
#else
#define TCP_MODULES_ACTIVE_BUILD 0
#endif

enum TcpModuleId : uint8_t {
    TCP_MOD_NONE = 0,
    TCP_MOD_MODBUS_TCP = 1,
    TCP_MOD_S7 = 2,
    TCP_MOD_OMRON = 3,
    TCP_MOD_SNIFFER = 4,
};

#if TCP_MODULES_ACTIVE_BUILD
bool tcpModulesAnyCompiled();
bool tcpModuleCompiled(TcpModuleId id);
const char* tcpModuleKey(TcpModuleId id);
TcpModuleId tcpModuleFromKey(const String& key);
const char* tcpModuleLabel(TcpModuleId id);
const char* tcpModuleProfile(TcpModuleId id);
const char* tcpModulePath(TcpModuleId id);
TcpModuleId tcpModulesActive();
bool tcpModuleIsActive(TcpModuleId id);
bool tcpModuleAllowsProtocol(uint8_t protocol);   // 0 Modbus, 1 S7, 2 Omron
bool tcpModulesActivate(TcpModuleId id);
void tcpModulesDeactivate();
void tcpModulesBegin();
String tcpModulesJson();
#else
static inline bool tcpModulesAnyCompiled() { return false; }
static inline bool tcpModuleCompiled(TcpModuleId) { return false; }
static inline const char* tcpModuleKey(TcpModuleId) { return ""; }
static inline TcpModuleId tcpModuleFromKey(const String&) { return TCP_MOD_NONE; }
static inline const char* tcpModuleLabel(TcpModuleId) { return ""; }
static inline const char* tcpModuleProfile(TcpModuleId) { return ""; }
static inline const char* tcpModulePath(TcpModuleId) { return "/"; }
static inline TcpModuleId tcpModulesActive() { return TCP_MOD_NONE; }
static inline bool tcpModuleIsActive(TcpModuleId) { return false; }
static inline bool tcpModuleAllowsProtocol(uint8_t) { return true; }
static inline bool tcpModulesActivate(TcpModuleId) { return false; }
static inline void tcpModulesDeactivate() {}
static inline void tcpModulesBegin() {}
static inline String tcpModulesJson() { return String("{\"active\":\"\",\"any\":false,\"modules\":[]}"); }
#endif
