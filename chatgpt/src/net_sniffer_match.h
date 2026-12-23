#pragma once
// net_sniffer_match.h — pure, host-testable matching of passive observations
// against configured rules. Matching is by protocol + DB/offset or address,
// never by the value/variables received.

#include <stdint.h>
#include "net_sniffer_proto.h"

#define NET_SNIFFER_MATCH_RULES_MAX 32u

struct NetSnifferMatchRule {
    uint8_t  protocol;       // NET_SNIFFER_PROTO_MODBUS_TCP or NET_SNIFFER_PROTO_S7COMM
    uint16_t db;             // S7 DB number (ignored for Modbus TCP)
    uint32_t addr;           // Modbus register address / S7 byte offset
    uint32_t peerIp;         // optional peer IPv4 (host value; 0 = any)
    uint8_t  unitId;         // optional unit id (0 = any)
    uint8_t  area;           // optional S7 area (0 = any; 0x81..0x84)
    uint8_t  addrWord;       // S7 addr is word index (addr*2 bytes) instead of bytes
    char     symbol[32];     // optional symbol name reference (overrides address/label/scale)
    uint8_t  direction;      // 0 any, 1 client->server (request), 2 server->client (response)
    char     label[24];
    char     unit[12];
    float    scale;
    float    bias;
};

// Parse dotted IPv4 text to host value (same order as NetSnifferObservation::peerIp).
// Empty text or invalid input returns 0 (wildcard for the optional peer field).
static inline uint32_t netSnifferParseIpv4(const char* text) {
    if (!text || !*text) return 0u;
    uint32_t parts[4] = {0u, 0u, 0u, 0u};
    uint8_t count = 0u;
    uint32_t cur = 0u;
    uint8_t digits = 0u;
    for (const char* p = text; ; ++p) {
        const char c = *p;
        if (c >= '0' && c <= '9') {
            if (++digits > 3u) return 0u;
            cur = cur * 10u + (uint32_t)(c - '0');
            if (cur > 255u) return 0u;
        } else if (c == '.' || c == '\0') {
            if (digits == 0u || count >= 4u) return 0u;
            parts[count++] = cur;
            cur = 0u; digits = 0u;
            if (c == '\0') break;
        } else {
            return 0u;
        }
    }
    if (count != 4u) return 0u;
    return (parts[0] << 24) | (parts[1] << 16) | (parts[2] << 8) | parts[3];
}

static inline bool netSnifferObsIsValue(const NetSnifferObservation* obs) {
    if (!obs) return false;
    // Persistent HMI/PLC TCP sessions are often first seen mid-stream after a
    // sniffer restart: accept PARTIAL (valid decoded frames), reject DESYNCED.
    if (obs->quality == NET_SNIFFER_QUALITY_DESYNCED) return false;
    if (obs->protocol == NET_SNIFFER_PROTO_MODBUS_TCP) {
        return obs->kind != NET_SNIFFER_OBS_UNKNOWN &&
               obs->kind != NET_SNIFFER_OBS_EXCEPTION;
    }
    if (obs->protocol == NET_SNIFFER_PROTO_S7COMM) {
        return obs->kind == NET_SNIFFER_OBS_S7_READ_VAR ||
               obs->kind == NET_SNIFFER_OBS_S7_WRITE_VAR;
    }
    if (obs->protocol == NET_SNIFFER_PROTO_FINS) {
        return obs->kind == NET_SNIFFER_OBS_FINS_READ ||
               obs->kind == NET_SNIFFER_OBS_FINS_WRITE;
    }
    return false;
}

static inline bool netSnifferRuleMatches(const NetSnifferMatchRule* rule,
                                         const NetSnifferObservation* obs) {
    if (!rule || !obs || !netSnifferObsIsValue(obs)) return false;
    if (rule->protocol != obs->protocol) return false;
    if (rule->peerIp != 0u && obs->peerIp != rule->peerIp) return false;
    if (rule->unitId != 0u && obs->unitId != rule->unitId) return false;
    if (rule->direction != 0u && (uint8_t)(obs->direction + 1u) != rule->direction)
        return false;
    if (obs->protocol == NET_SNIFFER_PROTO_MODBUS_TCP)
        return (uint32_t)obs->address == rule->addr;
    if (obs->protocol == NET_SNIFFER_PROTO_S7COMM) {
        if (rule->area != 0u && obs->area != rule->area) return false;
        uint32_t needOffset = rule->addr;
        if (rule->addrWord) {
            if (rule->addr > 0x7FFFFFFFu) return false;
            needOffset = rule->addr * 2u;
        }
        return (uint32_t)obs->dbNumber == rule->db && obs->offset == needOffset;
    }
    return false;
}

static inline double netSnifferObsRawValue(const NetSnifferObservation* obs) {
    if (!obs) return 0.0;
    if (obs->dataLength > 2u || obs->value32 > 65535u) return (double)obs->value32;
    return (double)obs->value;
}

static inline double netSnifferRuleScaledValue(const NetSnifferMatchRule* rule,
                                               const NetSnifferObservation* obs) {
    if (!rule) return 0.0;
    return netSnifferObsRawValue(obs) * (double)rule->scale + (double)rule->bias;
}
