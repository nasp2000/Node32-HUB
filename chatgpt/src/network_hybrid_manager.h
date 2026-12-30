#pragma once

#include <Arduino.h>
#include "network_hybrid_logic.h"

extern WiFiHybridState currentHybridState;
extern unsigned long hybridBootTime;
extern unsigned long hybridBootTimeout;
// Total STA (re)connect attempts issued by the hybrid manager.
extern unsigned long wifiReconnectCount;

int getCurrentHybridStateValue();
void startHybridWiFiConnection();
void manageHybridWiFiMode();
// Non-blocking STA switch: credentials are applied by the manager on the next loop.
void hybridRequestStaConnect(const String& targetSsid, const String& targetPassword);
