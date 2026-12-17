#pragma once
// net_sniffer_match.h — pure, host-testable matching of passive observations
// against configured rules. Matching is by protocol + DB/offset or address,
// never by the value/variables received.

#include <stdint.h>
#include "net_sniffer_proto.h"

#define NET_SNIFFER_MATCH_RULES_MAX 16u

struct NetSnifferMatchRule {
    uint8_t  protocol;       // NET_SNIFFER_PROTO_MODBUS_TCP or NET_SNIFFER_PROTO_S7COMM
    uint16_t db;             // S7 DB number (ignored for Modbus TCP)
    uint32_t addr;           // Modbus register address / S7 byte offset
    char     label[24];
    char     unit[12];
    float    scale;
    float    bias;
};

static inline bool netSnifferObsIsValue(const NetSnifferObservation* obs) {
    if (!obs) return false;
    if (obs->quality != NET_SNIFFER_QUALITY_OK) return false;
    if (obs->protocol == NET_SNIFFER_PROTO_MODBUS_TCP) {
        return obs->kind != NET_SNIFFER_OBS_UNKNOWN &&
               obs->kind != NET_SNIFFER_OBS_EXCEPTION;
    }
    if (obs->protocol == NET_SNIFFER_PROTO_S7COMM) {
        return obs->kind == NET_SNIFFER_OBS_S7_READ_VAR ||
               obs->kind == NET_SNIFFER_OBS_S7_WRITE_VAR;
    }
    return false;
}

static inline bool netSnifferRuleMatches(const NetSnifferMatchRule* rule,
                                         const NetSnifferObservation* obs) {
    if (!rule || !obs || !netSnifferObsIsValue(obs)) return false;
    if (rule->protocol != obs->protocol) return false;
    if (obs->protocol == NET_SNIFFER_PROTO_MODBUS_TCP)
        return (uint32_t)obs->address == rule->addr;
    if (obs->protocol == NET_SNIFFER_PROTO_S7COMM)
        return (uint32_t)obs->dbNumber == rule->db && obs->offset == rule->addr;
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
