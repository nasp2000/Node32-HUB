#include "network_access_point.h"

#include <Arduino.h>
#include <WiFi.h>
// Direct driver calls (stop/deinit/init/set_ps/set_bandwidth) are not available
// on ESP32-P4 where WiFi is delegated to the C6 companion chip via SDIO.
#if !defined(TARGET_BOARD_P4) || TARGET_BOARD_P4!=1
#include <esp_wifi.h>
#endif

#include "config_manager_runtime.h"
#include "coordinator_hooks.h"
#include "commands.h"
#include "feature_flags.h"
#include "network_mdns.h"
#include "network_runtime_state.h"
#include "network_hybrid_manager.h"

unsigned long lastAPAttemptTime = 0;
int apFailureCount = 0;
#if defined(TARGET_BOARD_P4) && TARGET_BOARD_P4==1
static unsigned int p4ResetCycles = 0;
#endif

static void applyApLatencyTuning() {
#if defined(TARGET_BOARD_P4) && TARGET_BOARD_P4==1
    // On P4 the WiFi runs on the C6 companion. Direct esp_wifi_* APIs are not
    // available, but disabling sleep through the Arduino WiFi facade still works.
    // This removes AP-side HTTP latency spikes caused by modem power-save.
    WiFi.setSleep(false);
#else
    // Disable WiFi modem sleep in AP mode — default modem sleep adds
    // noticeable request latency for browser clients connected to the AP.
    esp_wifi_set_ps(WIFI_PS_NONE);

    // Keep AP in HT20 for better 2.4 GHz stability and lower web latency.
    esp_wifi_set_bandwidth(WIFI_IF_AP, WIFI_BW_HT20);
#endif
}

static void resetWiFiStack() {
#if ENABLE_WIFI!=1
    return;
#elif defined(TARGET_BOARD_P4) && TARGET_BOARD_P4==1
    // P4 WiFi runs on the C6 companion via SDIO; no in-process C6 reinit is
    // safe on this stack (3.3.5 and 3.3.12 both fail on repeated hosted init).
    // Tolerate one failed AP cycle (transient RF/boot issue); reboot via RWDT
    // only after the second complete max_failures cycle fails.
    p4ResetCycles++;
    if (!wifiP4ResetNeedsReboot(p4ResetCycles)) {
        sendVirtualMessageFormatted("P4 WiFi/C6 reset deferred (cycle %u/2) - AP still unavailable",
            WARN, p4ResetCycles);
        return;
    }
    sendVirtualMessage(F("P4 WiFi/C6 reset failed twice - rebooting to recover C6"), ERROR);
    safeReboot("P4 WiFi/C6 reset failed after 2 cycles");
    return;
#else
    sendVirtualMessage(F("Full WiFi stack reset..."), WARN);

    WiFi.softAPdisconnect(true);
    WiFi.disconnect(true);
    stopMdns();
    WiFi.mode(WIFI_OFF);
    delay(1000);

    esp_wifi_stop();
    esp_wifi_deinit();
    delay(500);

    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    cfg.nano_enable = 0;

    esp_err_t err = esp_wifi_init(&cfg);
    if (err == ESP_OK) {
        esp_wifi_start();
        sendVirtualMessage(F("WiFi stack reinitialized"), INFO);
    } else {
        sendVirtualMessageFormatted("Error reinitializing WiFi stack: %d", ERROR, (int)err);
    }
    delay(1000);
#endif
}

void loadAccessPointConfig() {
    hybridBootTimeout = configManager.getWifiHybridBootTimeout();
    if (hybridBootTimeout == 0) hybridBootTimeout = 60000;
}

bool startAccessPoint(bool withSta) {
#if ENABLE_WIFI!=1
    (void)withSta;
    apActive = false;
    return false;
#else
    WiFi.enableProv(false);
    if (!withSta) {
        prepareRs232ForAccessPointStart();
    }
    lastAPAttemptTime = millis();
    apActive = false;

    const bool expectApSta = withSta;
    if (expectApSta) {
        if (WiFi.getMode() != WIFI_AP_STA) {
            WiFi.mode(WIFI_AP_STA);
            delay(300);
        }
        if (WiFi.getMode() != WIFI_AP_STA) {
            sendVirtualMessage(String(F("Failed to configure WiFi AP+STA mode")), ERROR);
            apFailureCount++;
            return false;
        }
    } else {
#if defined(TARGET_BOARD_P4) && TARGET_BOARD_P4 == 1
        // P4: avoid WIFI_OFF which tears down the SDIO link to the C6 companion.
        WiFi.disconnect(false);
        delay(50);
        WiFi.mode(WIFI_AP);
        delay(500);
#else
        WiFi.disconnect(true);
        delay(200);
        stopMdns();
        WiFi.mode(WIFI_OFF);
        delay(1000);
        WiFi.mode(WIFI_AP);
        delay(500);
#endif
        if (WiFi.getMode() != WIFI_AP) {
            sendVirtualMessage(String(F("Failed to configure WiFi AP mode")), ERROR);
            apFailureCount++;
            return false;
        }
        delay(100);
    }

    String apSSID = configManager.getAccessPointSSID();
    String apPassword = configManager.getAccessPointPassword();
    if (apSSID.isEmpty()) {
        apSSID = "NODE32-HUB";
        sendVirtualMessageFormatted("FAILSAFE: SSID empty; using: %s", WARN, apSSID.c_str());
    }
    // Empty password is a deliberate open AP; never substitute a hidden default.
    if (apPassword.length() == 0) {
        sendVirtualMessage(F("AP password empty: starting open AP"), INFO);
    }

    bool apResult = false;

    sendVirtualMessage(F("Attempt 1: AP channel 6..."), INFO);
    apResult = WiFi.softAP(apSSID.c_str(), apPassword.c_str(), 6, 0, 4);

    if (!apResult) {
        delay(1000);
        sendVirtualMessage(F("Attempt 2: channel 11 (alternative)..."), INFO);
        apResult = WiFi.softAP(apSSID.c_str(), apPassword.c_str(), 11, 0, 2);
    }

    if (!apResult) {
        delay(1000);
        sendVirtualMessage(F("Attempt 3: channel 1 (backup)..."), INFO);
        apResult = WiFi.softAP(apSSID.c_str(), apPassword.c_str(), 1, 0, 1);
    }

    if (!apResult && apPassword.length() > 0) {
        delay(1000);
        sendVirtualMessage(F("Attempt 4: no password (emergency)..."), WARN);
        apResult = WiFi.softAP(apSSID.c_str(), "", 6, 0, 4);
        if (apResult) {
            sendVirtualMessage(F("AP created WITH NO PASSWORD (emergency)"), WARN);
        }
    }

    if (!apResult && apFailureCount > 1) {
        sendVirtualMessage(F("Final attempt with WiFi stack reset..."), WARN);
        resetWiFiStack();
        delay(2000);
        WiFi.mode(expectApSta ? WIFI_AP_STA : WIFI_AP);
        delay(500);
        apResult = WiFi.softAP(apSSID.c_str(), apPassword.c_str(), 6, 0, 4);
    }

    delay(200);
    String realApSSID = WiFi.softAPSSID();
    if (apResult && realApSSID.length() > 0 && realApSSID != apSSID) {
        sendVirtualMessageFormatted("SSID divergence (expected: '%s', real: '%s') -> attempting correction", WARN, apSSID.c_str(), realApSSID.c_str());
        WiFi.softAPdisconnect(true);
        delay(500);
        WiFi.mode(expectApSta ? WIFI_AP_STA : WIFI_AP);
        delay(300);
        apResult = WiFi.softAP(apSSID.c_str(), apPassword.c_str(), 6, 0, 4);
        realApSSID = WiFi.softAPSSID();
    }

    IPAddress apIP = WiFi.softAPIP();
    bool apIsRunning = (apIP != IPAddress(0,0,0,0));
    bool modeIsCorrect = (WiFi.getMode() == (expectApSta ? WIFI_AP_STA : WIFI_AP));

    if (apResult && apIsRunning && modeIsCorrect) {
        apActive = true;
        apFailureCount = 0;
#if defined(TARGET_BOARD_P4) && TARGET_BOARD_P4==1
        p4ResetCycles = 0;
#endif
        WiFi.softAPsetHostname(apSSID.c_str());
        WiFi.setHostname(apSSID.c_str());
        applyApLatencyTuning();

        sendVirtualMessageFormatted("AP: %s", INFO, apSSID.c_str());
        String ipString = apIP.toString();
        sendVirtualMessageFormatted("AP IP: %s | real SSID: %s | password: %s", INFO,
                                  ipString.c_str(), realApSSID.c_str(),
                                  (apPassword.length() > 0 ? "set" : "open"));
        sendVirtualMessageFormatted("Access at: http://%s", INFO, ipString.c_str());
    } else {
        apFailureCount++;
        int maxFailures = configManager.getAccessPointMaxFailures();
        if (maxFailures < 1) maxFailures = 1;

        sendVirtualMessageFormatted("Error starting AP (%u/%d)", ERROR, (unsigned)apFailureCount, maxFailures);

        sendVirtualMessage(F("WiFi diagnostics:"), INFO);
        sendVirtualMessageFormatted("   - Attempted SSID: %s", INFO, apSSID.c_str());
        sendVirtualMessageFormatted("   - Password set: %s", INFO, (apPassword.length() > 0 ? "Yes" : "No"));
        sendVirtualMessageFormatted("   - WiFi mode: %d", INFO, WiFi.getMode());
        sendVirtualMessageFormatted("   - Free heap: %u bytes", INFO, (unsigned)ESP.getFreeHeap());

        if (apFailureCount >= maxFailures) {
            sendVirtualMessage(F("Too many AP failures; resetting WiFi stack"), WARN);
            sendVirtualMessage(F("Suggestion: check WiFi/hardware interference"), INFO);
            resetWiFiStack();
            apFailureCount = 0;
        }
    }
    return apActive;
#endif
}

void stopAccessPoint() {
#if ENABLE_WIFI!=1
    apActive = false;
    return;
#else
    if (!apActive) {
        return;
    }

    sendVirtualMessage(F("AP OFF to save power"), INFO);
    WiFi.softAPdisconnect(true);
    WiFi.mode(WIFI_STA);
    apActive = false;
    sendVirtualMessage(F("AP OFF"), INFO);
#endif
}
