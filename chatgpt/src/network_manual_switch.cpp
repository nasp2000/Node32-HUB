#include "network_manual_switch.h"

#include "commands.h"
#include "coordinator_hooks.h"
#include "network_hybrid_manager.h"
#include "network_runtime_state.h"
#include "network_saved_profiles.h"

void switchToNetworkManually(String targetSSID) {
    for (const auto& saved : savedNetworks) {
        if (saved.ssid == targetSSID) {
            sendVirtualMessageFormatted("Manual network switch: %s", INFO, targetSSID.c_str());
            hybridRequestStaConnect(saved.ssid, saved.password);
            return;
        }
    }
    if (ssid.length() > 0 && ssid == targetSSID) {
        sendVirtualMessageFormatted("Manual network switch: %s", INFO, targetSSID.c_str());
        hybridRequestStaConnect(ssid, password);
        return;
    }
    sendVirtualMessageFormatted("Network not found: %s", ERROR, targetSSID.c_str());
}
