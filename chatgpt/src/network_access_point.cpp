#include "network_access_point.h"

#include <Arduino.h>
#include <WiFi.h>
// Direct driver calls (stop/deinit/init/set_ps/set_bandwidth) are not available
// on ESP32-P4 where WiFi is delegated to the C6 companion chip via SDIO.
#include <esp_wifi.h>
#if defined(TARGET_BOARD_P4) && TARGET_BOARD_P4==1
#include "esp_hosted.h"
extern "C" int rpc_platform_deinit(void);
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

bool resetWiFiStack() {
#if ENABLE_WIFI!=1
    return true;
#elif defined(TARGET_BOARD_P4) && TARGET_BOARD_P4==1
    // P4 WiFi runs on the C6 companion via SDIO. Deinit only the WiFi driver and
    // esp-hosted transport (keep Arduino's low-level init flag), pulse the C6
    // reset GPIO, then re-init esp-hosted directly so esp_hosted_sdio_set_config
    // is not called a second time (it refuses reconfiguration).
    sendVirtualMessage(F("Full WiFi/C6 stack reset..."), WARN);
    wifi_mode_t prevMode = WiFi.getMode();
    WiFi.softAPdisconnect(true);
    WiFi.disconnect(false);
    stopMdns();
    esp_err_t stopErr = esp_wifi_stop();
    esp_err_t wifiDeinitErr = esp_wifi_deinit();
    int hostDeinitErr = esp_hosted_deinit();
    // esp_hosted 3.3.5's rpc_deinit does not call rpc_platform_deinit; without
    // this the next rpc_platform_init overflows serial_ll connections.
    int rpcDeinitErr = rpc_platform_deinit();
    sendVirtualMessageFormatted("P4 reset: deinit stop=%d wifi=%d host=%d rpcplat=%d",
        INFO, (int)stopErr, (int)wifiDeinitErr, hostDeinitErr, rpcDeinitErr);

#ifndef CONFIG_ESP_HOSTED_SDIO_GPIO_RESET_SLAVE
#define CONFIG_ESP_HOSTED_SDIO_GPIO_RESET_SLAVE 54
#endif
    pinMode(CONFIG_ESP_HOSTED_SDIO_GPIO_RESET_SLAVE, OUTPUT);
    digitalWrite(CONFIG_ESP_HOSTED_SDIO_GPIO_RESET_SLAVE, HIGH);
    delay(100);
    digitalWrite(CONFIG_ESP_HOSTED_SDIO_GPIO_RESET_SLAVE, LOW);
    delay(1500);

    int hostInitErr = esp_hosted_init();
    sendVirtualMessageFormatted("P4 reset: host_init=%d", INFO, hostInitErr);
    int connectErr = (hostInitErr == 0) ? esp_hosted_connect_to_slave() : hostInitErr;
    sendVirtualMessageFormatted("P4 reset: connect=%d", INFO, connectErr);

    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    cfg.nvs_enable = false;
    if (!WiFi.useStaticBuffers()) {
        cfg.static_tx_buf_num = 0;
        cfg.dynamic_tx_buf_num = 32;
        cfg.tx_buf_type = 1;
        cfg.cache_tx_buf_num = 4;
        cfg.static_rx_buf_num = 4;
        cfg.dynamic_rx_buf_num = 32;
    }
    esp_err_t wifiInitErr = (hostInitErr == 0 && connectErr == 0) ? esp_wifi_init(&cfg) : ESP_FAIL;
    esp_err_t modeErr = ESP_FAIL;
    esp_err_t startErr = ESP_FAIL;
    wifi_mode_t restoreMode = (prevMode == WIFI_AP || prevMode == WIFI_AP_STA) ? prevMode : WIFI_STA;
    if (wifiInitErr == ESP_OK) {
        esp_wifi_set_storage(WIFI_STORAGE_RAM);
        modeErr = esp_wifi_set_mode(restoreMode);
        startErr = esp_wifi_start();
    }
    bool ok = (stopErr == ESP_OK || stopErr == ESP_ERR_WIFI_NOT_STARTED) &&
              (wifiDeinitErr == ESP_OK || wifiDeinitErr == ESP_ERR_WIFI_NOT_INIT) &&
              hostDeinitErr == ESP_OK && rpcDeinitErr == 0 && hostInitErr == ESP_OK && connectErr == ESP_OK &&
              wifiInitErr == ESP_OK && modeErr == ESP_OK && startErr == ESP_OK;
    sendVirtualMessageFormatted("P4 reset: stop=%d wifideinit=%d hostdeinit=%d hostinit=%d connect=%d wifiinit=%d mode=%d start=%d -> %s",
        INFO, (int)stopErr, (int)wifiDeinitErr, hostDeinitErr, hostInitErr, connectErr,
        (int)wifiInitErr, (int)modeErr, (int)startErr, ok ? "OK" : "FAILED");
    delay(200);
    return ok;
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
    return true;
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
