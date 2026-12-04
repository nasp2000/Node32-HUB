// ota_state.cpp — reboot/OTA phase persisted in NVS (survives a POWER CYCLE).
#include "ota_state.h"
#include <Preferences.h>
#include <esp_system.h>
#include <Arduino.h>                     // arduino_panic_info_t / set_arduino_panic_handler   // esp_reset_reason(): why the last run ended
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
    uint32_t pc;
    uint32_t bt[4];
};
RTC_NOINIT_ATTR OtaPanicRec gOtaPanic;
static constexpr uint32_t kOtaPanicMagic = 0x50414E31;  // "PAN1"

// Runs before Arduino's default handler (which prints and reboots).
static void otaPanicCapture(arduino_panic_info_t* info, void*) {
    if (!info) return;
    gOtaPanic.pc = (uint32_t)(uintptr_t)info->pc;
    for (int i = 0; i < 4; i++)
        gOtaPanic.bt[i] = (i < (int)info->backtrace_len) ? (uint32_t)info->backtrace[i] : 0u;
    gOtaPanic.magic = kOtaPanicMagic;
}

void otaPanicHookInstall() {
    set_arduino_panic_handler(otaPanicCapture, nullptr);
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


static uint8_t resetReasonCode(esp_reset_reason_t r) {
    switch (r) {
        case ESP_RST_POWERON:   return 1;
        case ESP_RST_EXT:       return 2;
        case ESP_RST_SW:        return 3;
        case ESP_RST_PANIC:     return 4;
        case ESP_RST_INT_WDT:   return 5;
        case ESP_RST_TASK_WDT:  return 6;
        case ESP_RST_WDT:       return 7;
        case ESP_RST_DEEPSLEEP: return 8;
        case ESP_RST_BROWNOUT:  return 9;
        case ESP_RST_SDIO:      return 10;
        default:                return 15;
    }
}

void otaStateBoot() {
    if (!ensureOpen()) return;
    s_prefs.putString("prev", s_prefs.getString("phase", ""));
    s_prefs.putUInt("boots", s_prefs.getUInt("boots", 0) + 1);
    // Packed ring of the last 8 reset reasons (4 bits each) in ONE u32 key: a
    // fixed-size in-place write, so it never fails when the NVS is full for
    // strings (which is what stopped the old text history).
    uint32_t ring = s_prefs.getUInt("ring", 0);
    ring = ((ring << 4) | (uint32_t)resetReasonCode(esp_reset_reason())) & 0xFFFFFFFFu;
    s_prefs.putUInt("ring", ring);
    // A panic captured by the Arduino hook in RTC RAM: copy to fixed keys.
    if (gOtaPanic.magic == kOtaPanicMagic) {
        s_prefs.putUInt("pk", 1);
        s_prefs.putUInt("pc", gOtaPanic.pc);
        for (int i = 0; i < 4; i++) {
            char k[4] = {'b', (char)('0' + i), 0, 0};
            s_prefs.putUInt(k, gOtaPanic.bt[i]);
        }
        gOtaPanic.magic = 0;
    }
}

uint32_t otaStateRing() {
    if (!ensureOpen()) return 0;
    return s_prefs.getUInt("ring", 0);
}

String otaStatePanic() {
    if (!ensureOpen()) return String();
    if (!s_prefs.getUInt("pk", 0)) return String();
    char buf[80];
    snprintf(buf, sizeof(buf), "pc=%08x bt=%08x,%08x,%08x,%08x",
             (unsigned)s_prefs.getUInt("pc", 0),
             (unsigned)s_prefs.getUInt("b0", 0), (unsigned)s_prefs.getUInt("b1", 0),
             (unsigned)s_prefs.getUInt("b2", 0), (unsigned)s_prefs.getUInt("b3", 0));
    return String(buf);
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
