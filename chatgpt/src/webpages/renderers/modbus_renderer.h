#pragma once
// Tab bars (barra + painéis) das páginas Modbus: a rota também as injeta.
extern const char MODBUS_RTU_TABS_JS[];
extern const char MODBUS_TCP_TABS_JS[];
#include <Arduino.h>

#include "../../feature_flags.h"

// TCP-only build (ENABLE_MODBUS_RTU=0): the /modbus-rtu route is not registered,
// so its nav link, separator and the live page's "Configure RTU" link are hidden.
// Shared by the renderer and the WiFi routes (they stream the asset directly).
#if ENABLE_MODBUS_RTU==0
static const char MODBUS_NO_RTU_CSS[] =
    "<style>.mb-rtu,.mb-rtu-sep{display:none!important}</style>";
#endif

// Stream the Modbus RTU config page to a Print target.
size_t streamModbusRtuPageToPrint(Print& out);

// Stream the Modbus TCP config page to a Print target.
size_t streamModbusTcpPageToPrint(Print& out);

// Stream the Modbus live data page (auto-refresh register viewer) to a Print target.
size_t streamModbusLivePageToPrint(Print& out);
