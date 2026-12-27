#pragma once
// network_egress.h — pure outbound interface preference (host-testable).
// WiFi wins when connected; Ethernet is the fallback (same order as email transport).
#include <stdint.h>

enum class NetworkEgress : uint8_t {
    None = 0,
    WiFi = 1,
    Ethernet = 2
};

static inline NetworkEgress networkPreferEgress(bool wifiUp, bool ethUp) {
    if (wifiUp) return NetworkEgress::WiFi;
    if (ethUp) return NetworkEgress::Ethernet;
    return NetworkEgress::None;
}
