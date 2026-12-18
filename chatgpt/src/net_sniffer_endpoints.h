#pragma once
// net_sniffer_endpoints.h — endpoint dictionary (IP/MAC -> name + role) so
// values, raw CSV and flows can show HMI ↔ PLC names. Pure/host-testable.

#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include "net_sniffer_match.h"

#define NET_SNIFFER_ENDPOINTS_MAX 16u

enum NetSnifferEndpointRole : uint8_t {
    NET_SNIFFER_ROLE_UNKNOWN = 0,
    NET_SNIFFER_ROLE_PLC     = 1,
    NET_SNIFFER_ROLE_HMI     = 2,
    NET_SNIFFER_ROLE_ENG     = 3,
    NET_SNIFFER_ROLE_OTHER   = 4
};

struct NetSnifferEndpoint {
    uint32_t ip;
    uint8_t  role;            // NetSnifferEndpointRole
    char     name[32];
    char     mac[18];         // optional label MAC (stored/displayed; IP is the match key)
};

static inline const char* netSnifferRoleTag(uint8_t role) {
    switch (role) {
        case NET_SNIFFER_ROLE_PLC:   return "PLC";
        case NET_SNIFFER_ROLE_HMI:   return "HMI";
        case NET_SNIFFER_ROLE_ENG:   return "ENG";
        case NET_SNIFFER_ROLE_OTHER: return "OTH";
        default:                     return "";
    }
}

static inline const NetSnifferEndpoint* netSnifferEndpointFind(
        const NetSnifferEndpoint* eps, uint8_t count, uint32_t ip) {
    if (!eps || ip == 0u) return nullptr;
    for (uint8_t i = 0u; i < count; ++i) {
        if (eps[i].ip == ip) return &eps[i];
    }
    return nullptr;
}
