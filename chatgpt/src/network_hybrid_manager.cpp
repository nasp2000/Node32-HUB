#include "network_hybrid_manager.h"

#include <WiFi.h>
// esp_wifi.h provides direct driver calls (set_ps, set_bandwidth) unavailable
// on ESP32-P4 where WiFi is handled by the C6 companion chip via SDIO/esp_wifi_remote.
#include "feature_flags.h"
#if !defined(TARGET_BOARD_P4) || TARGET_BOARD_P4!=1
#include <esp_wifi.h>
#endif
#include <esp_task_wdt.h>

#include "config_manager_runtime.h"
#include "coordinator_hooks.h"
#include "commands.h"
#include "network_access_point.h"
#include "network_runtime_state.h"
#include "network_saved_profiles.h"
#include "heap_trace.h"   // A5: fine marks inside the WiFi bring-up

WiFiHybridState currentHybridState = HYBRID_AP_ONLY;
unsigned long hybridBootTime = 0;
unsigned long hybridBootTimeout = 60000;
unsigned long wifiReconnectCount = 0;

static unsigned long lastKnownScanTime = 0;
static int staReconnectAttempts = 0;
static bool staConnectPending = false;
static String pendingStaSsid;
static String pendingStaPassword;
static bool staRequestLogPending = false;

int getCurrentHybridStateValue() { return (int)currentHybridState; }

void hybridRequestStaConnect(const String& targetSsid, const String& targetPassword) {
#if ENABLE_WIFI!=1
    (void)targetSsid;
    (void)targetPassword;
#else
    if (configManager.getWifiDisabled()) return;
    if (targetSsid.length() == 0) return;
    pendingStaSsid = targetSsid;
    pendingStaPassword = targetPassword;
    staConnectPending = true;
#endif
}

static bool beginStaWithCreds(const String& targetSsid, const String& targetPassword, bool countReconnect) {
    if (targetSsid.length() == 0) return false;
    sendVirtualMessageFormatted("STA: %s", INFO, targetSsid.c_str());
    WiFi.begin(targetSsid.c_str(), targetPassword.c_str());
    if (countReconnect) wifiReconnectCount++;
    return true;
}

// Always retry the most-used saved network first (RSSI only breaks ties).
static bool hybridRetrySta(bool countReconnect) {
    int best = -1;
    long long bestScore = -1;
    for (size_t i = 0; i < savedNetworks.size(); ++i) {
        long long score = wifiNetworkScore(savedNetworks[i].connectionCount, savedNetworks[i].rssi);
        if (score > bestScore) {
            bestScore = score;
            best = (int)i;
        }
    }
    if (best >= 0) {
        return beginStaWithCreds(savedNetworks[best].ssid, savedNetworks[best].password, countReconnect);
    }
    if (ssid.length() > 0) {
        return beginStaWithCreds(ssid, password, countReconnect);
    }
    return false;
}

static void recordStaConnected(const String& connectedSsid) {
    if (connectedSsid.length() == 0) return;
    for (auto& net : savedNetworks) {
        if (net.ssid == connectedSsid) {
            net.connectionCount++;
            net.lastConnected = millis();
            configManager.addWifiNetwork(net.ssid, net.password);
            return;
        }
    }
}

static void migrateLegacyNetworkIfNeeded() {
    if (ssid.length() == 0) return;
    for (const auto& net : savedNetworks) {
        if (net.ssid == ssid) return;
    }
    addOrUpdateNetwork(ssid, password);
}

static void enterApOnly(unsigned long now, const char* reason) {
    sendVirtualMessage(String(F("AP active: ")) + reason, INFO);
    if (!apActive || WiFi.getMode() == WIFI_STA) {
        startAccessPoint(false);
    }
    currentHybridState = HYBRID_AP_ONLY;
    lastKnownScanTime = now;
}

static void enterStaConnecting(const String& targetSsid, const String& targetPassword, bool countReconnect, unsigned long now) {
    if (apActive) {
        WiFi.softAPdisconnect(true);
        yield();
        apActive = false;
    }
    WiFi.disconnect(false);
    yield();
    WiFi.mode(WIFI_STA);
    yield();
    if (beginStaWithCreds(targetSsid, targetPassword, countReconnect)) {
        currentHybridState = HYBRID_STA_CONNECTING;
        hybridBootTime = now;
        staReconnectAttempts = 1;
        staRequestLogPending = false;
    } else {
        enterApOnly(now, "no usable STA credentials");
    }
}

void startHybridWiFiConnection() {
#if ENABLE_WIFI!=1
    sendVirtualMessage(F("WiFi disabled by build flag"), INFO);
    apActive = false;
    return;
#else
    if (configManager.getWifiDisabled()) {
        sendVirtualMessage(F("WiFi disabled by user setting — skipping init"), WARN);
        apActive = false;
        return;
    }

    loadAccessPointConfig();

    if (forceAPMode) {
        sendVirtualMessage(F("WiFi hybrid bypassed: forced AP mode"), INFO);
        startAccessPoint(false);
        currentHybridState = HYBRID_AP_ONLY;
        hybridBootTime = millis();
        return;
    }

    sendVirtualMessage(String(F("WiFi hybrid")), INFO);

#if defined(TARGET_BOARD_S3_TOUCH7) && TARGET_BOARD_S3_TOUCH7==1
    // TOUCH7: Arduino WiFi persistence writes STA config to NVS on every
    // begin() — a flash op outside any guard (async wifi task) racing the
    // always-on RGB VSYNC restart ISR (flash-hosted) into a reset. Our
    // firmware persists credentials itself (NVS cfg_wifi + LittleFS), so the
    // redundant Arduino copy is pure risk: keep it in RAM only.
    WiFi.persistent(false);
#endif

    loadSavedNetworks();
    migrateLegacyNetworkIfNeeded();
    heapTraceMark("wifi_cfg");   // A5: config read + savedNetworks cache

#if defined(TARGET_BOARD_P4) && TARGET_BOARD_P4 == 1
    static bool wifiPinsConfigured = false;
    if (!wifiPinsConfigured) {
        WiFi.setPins(18, 19, 14, 15, 16, 17, 54);
        wifiPinsConfigured = true;
    }
#endif

    unsigned long now = millis();
    hybridBootTime = now;
    lastKnownScanTime = now;

    // No known networks at all: pure AP, no STA scan/retry.
    if (savedNetworks.empty()) {
        enterApOnly(now, "no saved networks");
        return;
    }

    // Known networks exist: only connect (and keep AP off) when one is in range.
    // Scan in STA mode before deciding whether the AP is needed.
    WiFi.disconnect(false);
    yield();
    WiFi.mode(WIFI_STA);
    yield();
    WifiNetwork* bestNetwork = findBestAvailableNetworkPtr();
    heapTraceMark("wifi_scan");   // A5: async scan + PSRAM cache (driver scan buffers)

    if (bestNetwork != nullptr) {
        enterStaConnecting(bestNetwork->ssid, bestNetwork->password, false, now);
    } else {
        enterApOnly(now, "no known network nearby");
    }
#endif
}

void manageHybridWiFiMode() {
#if ENABLE_WIFI!=1
    return;
#else
    if (configManager.getWifiDisabled()) return;
    if (WiFi.getMode() == WIFI_OFF) return;

    unsigned long now = millis();

    if (staConnectPending) {
        staConnectPending = false;
        String targetSsid = pendingStaSsid;
        String targetPassword = pendingStaPassword;
        pendingStaSsid = "";
        pendingStaPassword = "";
        if (targetSsid.length() > 0 && !configManager.getWifiDisabled()) {
            if (forceAPMode) {
                forceAPMode = false;
                sendVirtualMessage(F("Leaving forced AP mode for STA switch"), INFO);
            }
            sendVirtualMessage(String(F("STA switch: ")) + targetSsid, INFO);
            enterStaConnecting(targetSsid, targetPassword, true, now);
            if (currentHybridState == HYBRID_STA_CONNECTING) staRequestLogPending = true;
            return;
        }
    }

    if (forceAPMode) {
        if ((!apActive || WiFi.getMode() != WIFI_AP) &&
            (lastAPAttemptTime == 0 || now - lastAPAttemptTime >= 60000)) {
            startAccessPoint(false);
        }
        currentHybridState = HYBRID_AP_ONLY;
        return;
    }

    bool staHasIP = (WiFi.status() == WL_CONNECTED && WiFi.localIP() != IPAddress(0,0,0,0));
    yield();

    switch (currentHybridState) {

        // ── STA CONNECTING: AP off, known network nearby; 3 reentries max ──
        case HYBRID_STA_CONNECTING:
            if (staHasIP) {
                sendVirtualMessage(String(F("STA connected -> AP off")), INFO);
                WiFi.mode(WIFI_STA);
                apActive = false;
                currentHybridState = HYBRID_STA_ONLY;
                currentConnectedSSID = WiFi.SSID();
                recordStaConnected(currentConnectedSSID);
                staReconnectAttempts = 0;
                if (staRequestLogPending) {
                    logHybridStaReconnectEvent("request", true);
                    staRequestLogPending = false;
                }
            } else if (now - hybridBootTime >= hybridBootTimeout) {
                if (staReconnectAttempts < 3) {
                    staReconnectAttempts++;
                    sendVirtualMessageFormatted("STA retry %d/3", INFO, staReconnectAttempts);
                    if (!hybridRetrySta(true)) {
                        sendVirtualMessage(F("STA retry skipped: no credentials"), WARN);
                    }
                    hybridBootTime = now;
                } else {
                    sendVirtualMessage(F("STA failed 3x -> enabling AP"), WARN);
                    staRequestLogPending = false;
                    enterApOnly(now, "STA reentries exhausted");
                }
            }
            break;

        // ── STA CONNECTED: AP off while the STA client is connected ───
        case HYBRID_STA_ONLY:
            if (!staHasIP) {
                sendVirtualMessage(F("STA lost -> retrying"), WARN);
                if (!hybridRetrySta(true)) {
                    enterApOnly(now, "STA lost and no credentials");
                    break;
                }
                currentHybridState = HYBRID_STA_CONNECTING;
                hybridBootTime = now;
                staReconnectAttempts = 1;
                staRequestLogPending = false;
            }
            break;

        // ── AP ONLY: AP active; scan every 5min for known networks ────
        case HYBRID_AP_ONLY: {
            if (!apActive && (lastAPAttemptTime == 0 || now - lastAPAttemptTime >= 60000)) {
                startAccessPoint(false);
            }
            if (savedNetworks.empty()) break;

            if (now - lastKnownScanTime >= 300000) {
                lastKnownScanTime = now;
                sendVirtualMessage(F("AP: scanning for known networks (AP stays active)"), INFO);
                // Keep softAP running while the STA interface scans.
                if (WiFi.getMode() != WIFI_AP_STA) {
                    WiFi.mode(WIFI_AP_STA);
                    yield();
                }
                WifiNetwork* bestNetwork = findBestAvailableNetworkPtr();
                if (bestNetwork != nullptr) {
                    sendVirtualMessage(F("Known network nearby -> disabling AP"), INFO);
                    enterStaConnecting(bestNetwork->ssid, bestNetwork->password, true, now);
                } else {
                    sendVirtualMessage(F("AP: no known network nearby"), INFO);
                }
            }
            break;
        }
    }
#endif
}
