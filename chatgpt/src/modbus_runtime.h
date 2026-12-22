// modbus_runtime.h
// Global in-memory Modbus device/register table.
// Loaded from ConfigManager on boot and after web config saves.
// Exposed to both the polling task and the web API handler.

#pragma once
#include "modbus_core.h"

#if ENABLE_MODBUS==1

#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>

// Global device array, sized for MODBUS_MAX_DEVICES slots.
// Populated by modbusLoadDevicesFromConfig() at boot and after web saves.
// Device table lives in PSRAM when available (allocated once by
// modbusDevicesInit()); falls back to internal RAM on a board without PSRAM.
extern ModbusDevice* g_modbusDevices;
bool modbusDevicesInit();
extern uint8_t       g_modbusDeviceCount;

// Mutex protecting g_modbusDevices and g_modbusDeviceCount.
// Held briefly during modbusLoadDevicesFromConfig() and during polling/slave iteration.
extern SemaphoreHandle_t g_modbusMutex;

// Read device definitions from configManager.config["modbus"]["devices"]
// and fill g_modbusDevices[]. Returns the number of devices loaded.
uint8_t modbusLoadDevicesFromConfig();

// Serialize g_modbusDevices[] back into configManager.config["modbus"]["devices"].
// You must call configManager.save() separately to persist.
void modbusSaveDevicesToConfig();

// True when at least one loaded device is an enabled S7comm PLC. The Modbus
// master flag gates the poll task, but S7 lives in the same section: a board
// with only S7 PLCs must still poll (and is not "Modbus disabled" then).
bool modbusAnyEnabledProtocol(uint8_t protocol);
bool modbusAnyEnabledS7();
bool modbusAnyEnabledOmron();
bool modbusShouldRunPollTask();
bool modbusShouldRunSlave();
void modbusRuntimeApplyActiveProtocol();

// True when an interface can carry an IP socket (STA connected, or Ethernet
// with an address). The TCP poll client and the slave server both wait for
// this: touching the network before a netif exists asserts on the P4/C6 path.
bool modbusNetReady();

#else // ENABLE_MODBUS==0 — stubs

static inline uint8_t modbusLoadDevicesFromConfig() { return 0; }
static inline bool    modbusAnyEnabledProtocol(uint8_t) { return false; }
static inline bool    modbusAnyEnabledS7()           { return false; }
static inline bool    modbusAnyEnabledOmron()        { return false; }
static inline bool    modbusShouldRunPollTask()      { return false; }
static inline bool    modbusShouldRunSlave()         { return false; }
static inline void    modbusRuntimeApplyActiveProtocol() {}
static inline void    modbusSaveDevicesToConfig()    {}

#endif // ENABLE_MODBUS==1
