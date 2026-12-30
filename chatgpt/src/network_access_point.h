#pragma once

void loadAccessPointConfig();
// Reset the WiFi stack (P4: direct hosted/C6 reset, no core re-init path).
bool resetWiFiStack();
// withSta=false: pure AP; withSta=true: keep/add AP alongside the STA interface.
bool startAccessPoint(bool withSta = false);
void stopAccessPoint();
