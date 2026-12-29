#pragma once

#include <Arduino.h>

extern String ssid;
extern String password;
extern bool apActive;
extern bool forceAPMode;
extern String currentConnectedSSID;
extern unsigned long lastAPAttemptTime;
extern int apFailureCount;