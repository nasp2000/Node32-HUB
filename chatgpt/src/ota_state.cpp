// ota_state.cpp — OTA phase persisted in NVS (survives a power cycle).
#include "ota_state.h"
#include <Preferences.h>
#include <string.h>

static Preferences s_prefs;
static bool s_open = false;

void otaStateSet(const char* phase, uint32_t a, uint32_t b) {
    if (!phase || !phase[0]) return;
    if (!s_open) {
        if (!s_prefs.begin("ota_state", false)) return;
        s_open = true;
    }
    char buf[32];
    strncpy(buf, phase, sizeof(buf) - 1);
    buf[sizeof(buf) - 1] = '\0';
    s_prefs.putString("phase", buf);
    s_prefs.putUInt("ms", (uint32_t)millis());
    s_prefs.putUInt("a", a);
    s_prefs.putUInt("b", b);
}

String otaStatePhase() {
    if (!s_open) {
        if (!s_prefs.begin("ota_state", true)) return String();
        s_open = true;
    }
    return s_prefs.getString("phase", "");
}
uint32_t otaStateMs() {
    if (!s_open) {
        if (!s_prefs.begin("ota_state", true)) return 0;
        s_open = true;
    }
    return s_prefs.getUInt("ms", 0);
}
uint32_t otaStateA() {
    if (!s_open) {
        if (!s_prefs.begin("ota_state", true)) return 0;
        s_open = true;
    }
    return s_prefs.getUInt("a", 0);
}
