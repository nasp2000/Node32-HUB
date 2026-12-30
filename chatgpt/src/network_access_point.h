#pragma once

void loadAccessPointConfig();
// Hard/logical WiFi stack reset (P4: deinit/init hosted C6 via Arduino core).
void resetWiFiStack();
// withSta=false: pure AP; withSta=true: keep/add AP alongside the STA interface.
bool startAccessPoint(bool withSta = false);
void stopAccessPoint();
