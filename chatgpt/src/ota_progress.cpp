// ota_progress.cpp — OTA upload visibility (see ota_progress.h).
#include "ota_progress.h"
#include "log.h"
#include "ConfigManager.h" // sendVirtualMessage declaration

volatile bool otaUploadActive = false;
volatile unsigned long otaLastChunkMs = 0;

// Called from the main loop: a stalled upload (no chunk for 20 s) is reported
// once, so /monitor shows it while the page is still spinning.
void otaProgressTick() {
    if (!otaUploadActive) return;
    static unsigned long lastWarnMs = 0;
    const unsigned long now = millis();
    if (now - otaLastChunkMs < 20000UL) return;
    if (now - lastWarnMs < 10000UL) return;
    lastWarnMs = now;
    sendVirtualMessage(F("⏱️ OTA: sem dados do browser há 20 s (upload parado)"), WARN, false, true);
}
