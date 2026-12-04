// ota_state.cpp — reboot/OTA phase persisted in NVS (survives a POWER CYCLE).
#include "ota_state.h"
#include <Preferences.h>
#include <esp_system.h>
#include "esp_private/panic_internal.h"  // panic_info_t / panic handler wrap
#include "esp_rom_sys.h"                  // esp_rom_software_reset_system()   // esp_reset_reason(): why the last run ended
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

// Panic capture. The board has no serial: a panic that reboots must leave its
// cause somewhere readable. RTC RAM is lock-free (safe inside a panic) and
// survives the reset; otaStateBoot() copies it to NVS on the next boot, which
// survives the power cycle the owner has to do.
struct OtaPanicRec {
    uint32_t magic;
    char text[112];
};
RTC_NOINIT_ATTR OtaPanicRec gOtaPanic;
static constexpr uint32_t kOtaPanicMagic = 0x50414E31;  // "PAN1"

extern "C" void __wrap_esp_panic_handler(panic_info_t* info) {
    gOtaPanic.magic = kOtaPanicMagic;
    snprintf(gOtaPanic.text, sizeof(gOtaPanic.text), "%s|%s|addr=%08x",
             (info && info->reason) ? info->reason : "?",
             (info && info->description) ? info->description : "?",
             (unsigned)(info ? (uintptr_t)info->addr : 0u));
    esp_rom_software_reset_system();  // ROM: no IPC, no cache, never blocks
    for (;;) { }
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

static const char* resetReasonName(esp_reset_reason_t r) {
    switch (r) {
        case ESP_RST_POWERON:   return "PWR";
        case ESP_RST_EXT:       return "EXT";
        case ESP_RST_SW:        return "SW";
        case ESP_RST_PANIC:     return "PANIC";
        case ESP_RST_INT_WDT:   return "INTWDT";
        case ESP_RST_TASK_WDT:  return "TWDT";
        case ESP_RST_WDT:       return "RWDT";
        case ESP_RST_DEEPSLEEP: return "DEEP";
        case ESP_RST_BROWNOUT:  return "BOR";
        case ESP_RST_SDIO:      return "SDIO";
        default:                return "?";
    }
}

void otaStateBoot() {
    if (!ensureOpen()) return;
    // A panic recorded in RTC RAM by __wrap_esp_panic_handler: persist it (NVS
    // survives the power cycle, RTC does not) and clear the slot.
    if (gOtaPanic.magic == kOtaPanicMagic) {
        s_prefs.putString("panic", String(gOtaPanic.text));
        s_prefs.putString("phase", "panic");
        gOtaPanic.magic = 0;
    }
    s_prefs.putString("prev", s_prefs.getString("phase", ""));
    s_prefs.putUInt("boots", s_prefs.getUInt("boots", 0) + 1);
    // Last boots' reset reasons, newest last: one read after a power cycle says
    // whether the chip was rebooting in a loop and what ended each run.
    String hist = s_prefs.getString("hist", "");
    hist += resetReasonName(esp_reset_reason());
    hist += ",";
    while (hist.length() > 40) {
        int comma = hist.indexOf(',');
        if (comma < 0) break;
        hist.remove(0, comma + 1);
    }
    s_prefs.putString("hist", hist);
}

String otaStateHist() {
    if (!ensureOpen()) return String();
    return s_prefs.getString("hist", "");
}

uint32_t otaStateBoots() {
    if (!ensureOpen()) return 0;
    return s_prefs.getUInt("boots", 0);
}

String otaStatePrev() {
    if (!ensureOpen()) return String();
    return s_prefs.getString("prev", "");
}

String otaStatePanic() {
    if (!ensureOpen()) return String();
    return s_prefs.getString("panic", "");
}
