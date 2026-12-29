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

WiFiHybridState currentHybridState = HYBRID_BOOT_AP_STA;
unsigned long hybridBootTime = 0;
unsigned long staConnectedTime = 0;
unsigned long staDisconnectedStartTime = 0;
bool staWasConnected = false;
unsigned long hybridBootTimeout = 60000;
unsigned long staRecoveryTimeout = 10000;
int staReconnectAttempts = 0;
unsigned long lastStaRetryTime = 0;
unsigned long wifiReconnectCount = 0;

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

static bool findSavedCredential(const String& targetSsid, String& outPassword) {
    for (const auto& net : savedNetworks) {
        if (net.ssid == targetSsid) {
            outPassword = net.password;
            return true;
        }
    }
    if (ssid.length() > 0 && ssid == targetSsid) {
        outPassword = password;
        return true;
    }
    return false;
}

static bool beginStaWithCreds(const String& targetSsid, const String& targetPassword, bool countReconnect) {
    if (targetSsid.length() == 0) return false;
    sendVirtualMessageFormatted("STA: %s", INFO, targetSsid.c_str());
    WiFi.begin(targetSsid.c_str(), targetPassword.c_str());
    if (countReconnect) wifiReconnectCount++;
    return true;
}

// Deterministic STA retry: prefer the last connected SSID when asked, else
// best scanned saved network, first saved profile, or legacy ssid/password.
static bool hybridRetrySta(bool allowScan, bool preferCurrent, bool countReconnect) {
    if (preferCurrent && currentConnectedSSID.length() > 0) {
        String savedPass;
        if (findSavedCredential(currentConnectedSSID, savedPass)) {
            return beginStaWithCreds(currentConnectedSSID, savedPass, countReconnect);
        }
    }
    WifiNetwork* bestNetwork = allowScan ? findBestAvailableNetworkPtr() : nullptr;
    WiFiRetrySource source = wifiSelectRetrySource(bestNetwork != nullptr,
                                                   (int)savedNetworks.size(),
                                                   ssid.length() > 0);
    switch (source) {
        case WIFI_RETRY_BEST_SCAN:
            return beginStaWithCreds(bestNetwork->ssid, bestNetwork->password, countReconnect);
        case WIFI_RETRY_SAVED_FIRST:
            return beginStaWithCreds(savedNetworks[0].ssid, savedNetworks[0].password, countReconnect);
        case WIFI_RETRY_LEGACY:
            return beginStaWithCreds(ssid, password, countReconnect);
        default:
            return false;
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
        staConnectedTime = 0;
        staDisconnectedStartTime = 0;
        staWasConnected = false;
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
    heapTraceMark("wifi_cfg");   // A5: config read + savedNetworks cache

#if defined(TARGET_BOARD_P4) && TARGET_BOARD_P4 == 1
    WiFi.setPins(18, 19, 14, 15, 16, 17, 54);
#endif

    // Determine if we have any networks to try
    bool hasSavedNetworks = (!savedNetworks.empty() || ssid.length() > 0);

    if (!hasSavedNetworks) {
        // No saved networks — pure AP only
        sendVirtualMessage(F("No saved networks; pure AP"), INFO);
        startAccessPoint(false);
        currentHybridState = HYBRID_AP_ONLY;
        hybridBootTime = millis();
        staConnectedTime = 0;
        staDisconnectedStartTime = 0;
        staWasConnected = false;
        lastStaRetryTime = millis();
        return;
    }

    startAccessPoint(true);
    heapTraceMark("wifi_ap");   // A5: softAP + DHCP server + beacon buffers

    // Start STA connection attempt
    WifiNetwork* bestNetwork = findBestAvailableNetworkPtr();
    heapTraceMark("wifi_scan");   // A5: async scan + PSRAM cache (driver scan buffers)
    WiFiRetrySource source = wifiSelectRetrySource(bestNetwork != nullptr,
                                                   (int)savedNetworks.size(),
                                                   ssid.length() > 0);
    if (source == WIFI_RETRY_BEST_SCAN) {
        beginStaWithCreds(bestNetwork->ssid, bestNetwork->password, false);
    } else if (source == WIFI_RETRY_SAVED_FIRST) {
        beginStaWithCreds(savedNetworks[0].ssid, savedNetworks[0].password, false);
    } else if (source == WIFI_RETRY_LEGACY) {
        sendVirtualMessageFormatted("Legacy STA: %s", INFO, ssid.c_str());
        WiFi.begin(ssid.c_str(), password.c_str());
        addOrUpdateNetwork(ssid, password);
    }
    heapTraceMark("wifi_sta");   // A5: WiFi.begin() — STA connect path

    currentHybridState = HYBRID_BOOT_AP_STA;
    hybridBootTime = millis();
    staConnectedTime = 0;
    staDisconnectedStartTime = 0;
    staWasConnected = false;
    staReconnectAttempts = 0;
    staRequestLogPending = false;
    sendVirtualMessageFormatted("AP+STA: %lu s to connect", INFO, (unsigned long)(hybridBootTimeout / 1000));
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
            WiFi.disconnect(false);
            yield();
            WiFi.mode(apActive ? WIFI_AP_STA : WIFI_STA);
            yield();
            WiFi.begin(targetSsid.c_str(), targetPassword.c_str());
            wifiReconnectCount++;
            currentHybridState = HYBRID_BOOT_AP_STA;
            hybridBootTime = now;
            staConnectedTime = 0;
            staDisconnectedStartTime = 0;
            staWasConnected = false;
            staReconnectAttempts = 0;
            staRequestLogPending = true;
            return;
        }
    }

    if (forceAPMode) {
        if ((!apActive || WiFi.getMode() != WIFI_AP) &&
            (lastAPAttemptTime == 0 || now - lastAPAttemptTime >= 60000)) {
            startAccessPoint(false);
        }
        currentHybridState = HYBRID_AP_ONLY;
        staConnectedTime = 0;
        staDisconnectedStartTime = 0;
        staWasConnected = false;
        return;
    }

    bool staHasIP = (WiFi.status() == WL_CONNECTED && WiFi.localIP() != IPAddress(0,0,0,0));
    yield();

    switch (currentHybridState) {

        // ── BOOT: AP+STA, boot_timeout window ─────────────────────────
        case HYBRID_BOOT_AP_STA:
            if (staHasIP) {
                sendVirtualMessage(String(F("STA ok -> disable AP")), INFO);
                WiFi.softAPdisconnect(true);
                delay(100);
                WiFi.mode(WIFI_STA);
                apActive = false;
                currentHybridState = HYBRID_STA_ONLY;
                staWasConnected = true;
                staConnectedTime = 0;
                staDisconnectedStartTime = 0;
                staReconnectAttempts = 0;
                currentConnectedSSID = WiFi.SSID();
                if (staRequestLogPending) {
                    logHybridStaReconnectEvent("request", true);
                    staRequestLogPending = false;
                }
            } else if (now - hybridBootTime >= hybridBootTimeout) {
                sendVirtualMessage(F("STA timeout -> AP only"), INFO);
                startAccessPoint(false);
                currentHybridState = HYBRID_AP_ONLY;
                lastStaRetryTime = now;
                staReconnectAttempts = 0;
                staConnectedTime = 0;
                staDisconnectedStartTime = 0;
                staWasConnected = false;
                staRequestLogPending = false;
            }
            break;

        // ── STA CONNECTED: AP off, monitor STA ────────────────────────
        case HYBRID_STA_ONLY:
            if (staHasIP) {
                staDisconnectedStartTime = 0;
            } else {
                if (staDisconnectedStartTime == 0) {
                    staDisconnectedStartTime = now;
                    staReconnectAttempts = 0;
                    sendVirtualMessage(F("STA lost; retry 1/3"), WARN);
                    if (!hybridRetrySta(false, true, true)) {
                        sendVirtualMessage(F("STA retry skipped: no credentials"), WARN);
                    }
                    break;
                }

                unsigned long elapsed = now - staDisconnectedStartTime;

                if (elapsed >= 60000 && elapsed < 120000 && staReconnectAttempts < 1) {
                    staReconnectAttempts = 1;
                    sendVirtualMessage(F("STA retry 2/3"), INFO);
                    if (!hybridRetrySta(false, true, true)) {
                        sendVirtualMessage(F("STA retry skipped: no credentials"), WARN);
                    }
                } else if (elapsed >= 120000 && elapsed < 180000 && staReconnectAttempts < 2) {
                    staReconnectAttempts = 2;
                    sendVirtualMessage(F("STA retry 3/3"), INFO);
                    if (!hybridRetrySta(false, true, true)) {
                        sendVirtualMessage(F("STA retry skipped: no credentials"), WARN);
                    }
                } else if (elapsed >= 180000 && staReconnectAttempts < 3) {
                    staReconnectAttempts = 3;
                    sendVirtualMessage(F("STA failed 3x; enabling AP"), WARN);
                    startAccessPoint(true);
                    currentHybridState = HYBRID_RECOVERY_AP_STA;
                    lastStaRetryTime = now;
                }
            }
            break;

        // ── RECOVERY AP+STA: STA retry every 5min ─────────────────────
        case HYBRID_RECOVERY_AP_STA:
            if (staHasIP) {
                sendVirtualMessage(F("STA recovered -> STA only"), INFO);
                WiFi.softAPdisconnect(true);
                delay(100);
                WiFi.mode(WIFI_STA);
                apActive = false;
                currentHybridState = HYBRID_STA_ONLY;
                staWasConnected = true;
                staConnectedTime = 0;
                staDisconnectedStartTime = 0;
                staReconnectAttempts = 0;
                currentConnectedSSID = WiFi.SSID();
            } else if (now - lastStaRetryTime >= 300000) {
                lastStaRetryTime = now;
                sendVirtualMessage(F("AP+STA: retrying (5min)"), INFO);
                if (!apActive) {
                    startAccessPoint(true);
                }
                if (!hybridRetrySta(false, true, true)) {
                    sendVirtualMessage(F("STA retry skipped: no credentials"), WARN);
                }
            }
            break;

        // ── AP ONLY: pure AP, no STA overlap ──────────────────────────
        case HYBRID_AP_ONLY: {
            bool hasNets = (!savedNetworks.empty() || ssid.length() > 0);
            if (!apActive && (lastAPAttemptTime == 0 || now - lastAPAttemptTime >= 60000)) {
                sendVirtualMessage(F("AP: retrying AP start"), INFO);
                startAccessPoint(false);
            }
            if (!hasNets) break;

            if (now - lastStaRetryTime >= 300000) {
                lastStaRetryTime = now;
                sendVirtualMessage(F("AP: brief STA check..."), INFO);
                // AP off, STA only, brief retry window
                WiFi.softAPdisconnect(true);
                delay(50);
                WiFi.mode(WIFI_STA);
                apActive = false;
                if (!hybridRetrySta(true, false, true)) {
                    sendVirtualMessage(F("AP: no STA credentials; staying AP only"), WARN);
                    startAccessPoint(false);
                    break;
                }
                currentHybridState = HYBRID_AP_RETRY_STA;
                hybridBootTime = now;
            }
            break;
        }

        // ── AP RETRY STA: sta_recovery_timeout window, AP off ─────────
        case HYBRID_AP_RETRY_STA:
            if (staHasIP) {
                sendVirtualMessage(F("AP retry: STA OK"), INFO);
                currentHybridState = HYBRID_STA_ONLY;
                staWasConnected = true;
                staConnectedTime = 0;
                staDisconnectedStartTime = 0;
                staReconnectAttempts = 0;
                currentConnectedSSID = WiFi.SSID();
            } else if (now - hybridBootTime >= staRecoveryTimeout) {
                sendVirtualMessage(F("AP retry: no network"), INFO);
                startAccessPoint(false);
                currentHybridState = HYBRID_AP_ONLY;
                staConnectedTime = 0;
                staDisconnectedStartTime = 0;
                staWasConnected = false;
            }
            break;
    }
#endif
}
