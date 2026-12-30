#pragma once

void loadAccessPointConfig();
bool resetWiFiStack();
// withSta=false: pure AP; withSta=true: keep/add AP alongside the STA interface.
bool startAccessPoint(bool withSta = false);
void stopAccessPoint();
