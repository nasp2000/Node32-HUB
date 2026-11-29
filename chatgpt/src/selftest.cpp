// selftest.cpp — non-destructive P4 self-test (P10 of
// docs/esp32-p4-repos-analise.md).
//
// Shape borrowed from the Olimex board demo: each check reports PASS, WARN,
// FAIL or SKIP and the overall is the worst level (SKIP never drags it down).
// Nothing is persisted and every temporary file is removed. The heavy checks
// are bounded: CSI capture 1.5 s, ping ~1.6 s, so the whole run stays under
// ~5 s and never blocks a recording/stream (those report SKIP).
#include "selftest.h"

#include "feature_flags.h"
#include "selftest_result.h"

#if defined(TARGET_BOARD_P4) && TARGET_BOARD_P4 == 1

#include <esp_heap_caps.h>
#include <WiFi.h>
#include <ETH.h>
#include <lwip/ip_addr.h>
#include <ping/ping_sock.h>

#include "sdcard.h"          // SD_MMC, sdcardShouldUseSD()
#include "runtime_storage.h" // acquireSDAccess()/releaseSDAccess()
#include "usb_host_manager.h" // usbHostGetDevice(), USB_HOST_MAX_CDC_DEVICES
#if ENABLE_CAMERA == 1
#include "camera_manager.h"   // cameraIsReady(), cameraStreamIsActive()
#include "camera_record.h"    // cameraRecordActive()
#include "camera_p4_backend.h" // cameraP4Capture(), cameraP4UsbPresent()
#endif

namespace {

struct SelfTestCheck {
    const char* id;
    int level;
    char detail[72];
};

void checkInit(SelfTestCheck& c, const char* id) {
    c.id = id;
    c.level = SELFTEST_SKIP;
    c.detail[0] = '\0';
}

void checkSet(SelfTestCheck& c, int level, const char* detail) {
    c.level = level;
    snprintf(c.detail, sizeof(c.detail), "%s", detail ? detail : "");
}

// PSRAM: allocate 1 MiB, walk it with a pattern, free. No persistent effect.
void checkPsram(SelfTestCheck& c) {
    checkInit(c, "psram");
    if (!psramFound()) { checkSet(c, SELFTEST_SKIP, "no PSRAM"); return; }
    const size_t bytes = 1024UL * 1024UL;
    uint32_t* p = (uint32_t*)heap_caps_malloc(bytes, MALLOC_CAP_SPIRAM);
    if (!p) { checkSet(c, SELFTEST_FAIL, "1 MiB alloc failed"); return; }
    const size_t words = bytes / sizeof(uint32_t);
    for (size_t i = 0; i < words; i++) p[i] = 0xA5A5A5A5u ^ (uint32_t)i;
    bool ok = true;
    for (size_t i = 0; i < words; i++) {
        if (p[i] != (0xA5A5A5A5u ^ (uint32_t)i)) { ok = false; break; }
    }
    heap_caps_free(p);
    checkSet(c, ok ? SELFTEST_PASS : SELFTEST_FAIL, ok ? "1 MiB pattern ok" : "pattern mismatch");
}

// SD: write 16 KiB, read it back, compare, remove. SKIP when no card is mounted.
void checkSd(SelfTestCheck& c) {
    checkInit(c, "sd");
#if ENABLE_SDCARD == 1
    if (!sdcardShouldUseSD()) { checkSet(c, SELFTEST_SKIP, "no SD card"); return; }
    if (!acquireSDAccess("selftest", 1000)) { checkSet(c, SELFTEST_WARN, "SD busy"); return; }

    const size_t bytes = 16UL * 1024UL;
    uint8_t* w = (uint8_t*)heap_caps_malloc(bytes, MALLOC_CAP_8BIT);
    uint8_t* r = (uint8_t*)heap_caps_malloc(bytes, MALLOC_CAP_8BIT);
    if (!w || !r) {
        if (w) free(w);
        if (r) free(r);
        releaseSDAccess();
        checkSet(c, SELFTEST_WARN, "no 16 KiB buffer");
        return;
    }
    for (size_t i = 0; i < bytes; i++) w[i] = (uint8_t)(i * 31u + 7u);

    const char* path = "/SELFTEST.TMP";
    bool wrote = false;
    File f = SD_MMC.open(path, FILE_WRITE);
    if (f) { wrote = (f.write(w, bytes) == bytes); f.close(); }

    bool readBack = false;
    if (wrote) {
        File g = SD_MMC.open(path, FILE_READ);
        if (g) {
            size_t got = g.read(r, bytes);
            readBack = (got == bytes) && (memcmp(w, r, bytes) == 0);
            g.close();
        }
    }
    SD_MMC.remove(path);
    free(w);
    free(r);
    releaseSDAccess();

    if (!wrote) checkSet(c, SELFTEST_FAIL, "write failed");
    else if (!readBack) checkSet(c, SELFTEST_FAIL, "read-back mismatch");
    else checkSet(c, SELFTEST_PASS, "16 KiB write+read ok");
#else
    checkSet(c, SELFTEST_SKIP, "SD disabled");
#endif
}

// Camera: one JPEG capture (discarded). SKIP when off/busy; it never records.
void checkCamera(SelfTestCheck& c) {
    checkInit(c, "csi");
#if ENABLE_CAMERA == 1
    if (!cameraIsReady()) { checkSet(c, SELFTEST_SKIP, "camera off"); return; }
    if (cameraStreamIsActive() || cameraRecordActive()) {
        checkSet(c, SELFTEST_SKIP, "camera busy");
        return;
    }
    const size_t n = cameraP4Capture(nullptr, nullptr, 1500);
    if (n > 0) {
        char d[48];
        snprintf(d, sizeof(d), "frame %u B", (unsigned)n);
        checkSet(c, SELFTEST_PASS, d);
    } else {
        checkSet(c, SELFTEST_FAIL, "no frame");
    }
#else
    checkSet(c, SELFTEST_SKIP, "camera disabled");
#endif
}

// USB: a CDC device (CNC/USB server) or a UVC camera. Absence is a SKIP: a
// pack with nothing plugged in is healthy, there is just nothing to test.
void checkUsb(SelfTestCheck& c) {
    checkInit(c, "usb");
#if ENABLE_USB_HOST == 1
    int n = 0;
    for (uint8_t slot = 0; slot < USB_HOST_MAX_CDC_DEVICES; slot++) {
        if (usbHostGetDevice(slot).connected) n++;
    }
#if ENABLE_CAMERA == 1
    if (cameraP4UsbPresent()) n++;
#endif
    if (n > 0) {
        char d[40];
        snprintf(d, sizeof(d), "%d device(s)", n);
        checkSet(c, SELFTEST_PASS, d);
    } else {
        checkSet(c, SELFTEST_SKIP, "no USB device");
    }
#else
    checkSet(c, SELFTEST_SKIP, "USB host off");
#endif
}

// Network: two ICMP echoes to the gateway. No reply is a WARN (ICMP is often
// filtered), not a FAIL; no IP at all is a SKIP.
void checkPing(SelfTestCheck& c) {
    checkInit(c, "ping");
    IPAddress gw = IPAddress(0, 0, 0, 0);
    if (WiFi.isConnected()) gw = WiFi.gatewayIP();
#if ENABLE_ETHERNET == 1
    else if (gw == IPAddress(0, 0, 0, 0) && ETH.linkUp()) gw = ETH.gatewayIP();
#endif
    if (gw == IPAddress(0, 0, 0, 0)) { checkSet(c, SELFTEST_SKIP, "no network"); return; }

    esp_ping_config_t cfg = {};
    cfg.count = 2;
    cfg.interval_ms = 250;
    cfg.timeout_ms = 800;
    cfg.data_size = 32;
    cfg.tos = 0;
    cfg.ttl = 64;
    cfg.task_stack_size = 3072;
    cfg.task_prio = 2;
    cfg.interface = 0;
    IP_ADDR4(&cfg.target_addr, gw[0], gw[1], gw[2], gw[3]);

    esp_ping_handle_t h = nullptr;
    if (esp_ping_new_session(&cfg, nullptr, &h) != ESP_OK || !h) {
        checkSet(c, SELFTEST_WARN, "ping session failed");
        return;
    }
    esp_ping_start(h);
    // count*interval + timeout + slack; the internal task stops itself.
    vTaskDelay(pdMS_TO_TICKS(cfg.count * cfg.interval_ms + cfg.timeout_ms + 400));
    uint32_t replies = 0;
    esp_ping_get_profile(h, ESP_PING_PROF_REPLY, &replies, sizeof(replies));
    esp_ping_delete_session(h);

    char d[56];
    snprintf(d, sizeof(d), "%u/%u replies from %u.%u.%u.%u",
             (unsigned)replies, (unsigned)cfg.count, gw[0], gw[1], gw[2], gw[3]);
    checkSet(c, replies > 0 ? SELFTEST_PASS : SELFTEST_WARN, d);
}

void appendJsonEscaped(String& out, const char* s) {
    if (!s) return;
    for (const char* p = s; *p; p++) {
        if (*p == '"' || *p == '\\') out += '\\';
        out += *p;
    }
}

}  // namespace

String selftestRunJson() {
    SelfTestCheck checks[5];
    checkPsram(checks[0]);
    checkSd(checks[1]);
    checkCamera(checks[2]);
    checkUsb(checks[3]);
    checkPing(checks[4]);

    int levels[5];
    for (int i = 0; i < 5; i++) levels[i] = checks[i].level;
    const int overall = selftestOverall(levels, 5);

    String out;
    out.reserve(640);
    out += F("{\"success\":true,\"supported\":true,\"overall\":\"");
    out += selftestLevelName(overall);
    out += F("\",\"checks\":[");
    for (int i = 0; i < 5; i++) {
        if (i) out += ',';
        out += F("{\"id\":\"");
        out += checks[i].id;
        out += F("\",\"level\":\"");
        out += selftestLevelName(checks[i].level);
        out += F("\",\"detail\":\"");
        appendJsonEscaped(out, checks[i].detail);
        out += F("\"}");
    }
    out += F("]}");
    return out;
}

#else  // !P4: the route exists everywhere, the checks are P4-only.

String selftestRunJson() {
    return String(F("{\"success\":true,\"supported\":false,\"overall\":\"SKIP\","
                    "\"reason\":\"self-test is available on P4 packs\",\"checks\":[]}"));
}

#endif
