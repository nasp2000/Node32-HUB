// ota_state.cpp — reboot/OTA phase persisted in NVS (survives a POWER CYCLE).
#include "ota_state.h"
#include <Preferences.h>
#include <string.h>

static Preferences s_prefs;
static bool s_open = false;

// One handle, always read-write. A read-only handle cached here silently turned
// every later otaStateSet() into a no-op (Preferences::putString on a read-only
// namespace fails), which is why /api/diag-trace kept returning an old phase.
static bool ensureOpen() {
    if (s_open) return true;
    s_open = s_prefs.begin("ota_state", false);
    return s_open;
}

void otaStateSet(const char* phase, uint32_t a, uint32_t b) {
    if (!phase || !phase[0]) return;
    if (!ensureOpen()) return;
    char buf[32];
    strncpy(buf, phase, sizeof(buf) - 1);
    buf[sizeof(buf) - 1] = '\0';
    s_prefs.putString("phase", buf);
    s_prefs.putUInt("ms", (uint32_t)millis());
    s_prefs.putUInt("a", a);
    s_prefs.putUInt("b", b);
}

String otaStatePhase() {
    if (!ensureOpen()) return String();
    return s_prefs.getString("phase", "");
}
uint32_t otaStateMs() {
    if (!ensureOpen()) return 0;
    return s_prefs.getUInt("ms", 0);
}
uint32_t otaStateA() {
    if (!ensureOpen()) return 0;
    return s_prefs.getUInt("a", 0);
}

void otaStateBoot() {
    if (!ensureOpen()) return;
    s_prefs.putString("prev", s_prefs.getString("phase", ""));
    s_prefs.putUInt("boots", s_prefs.getUInt("boots", 0) + 1);
}

uint32_t otaStateBoots() {
    if (!ensureOpen()) return 0;
    return s_prefs.getUInt("boots", 0);
}

String otaStatePrev() {
    if (!ensureOpen()) return String();
    return s_prefs.getString("prev", "");
}
