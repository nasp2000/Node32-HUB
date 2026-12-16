#pragma once
// net_sniffer_proto.h — parser contract and normalized observation types.
// Phase 2: Modbus TCP over passive Ethernet/TCP capture. Parsers are pure
// functions over complete application frames; no sockets and no network state.

#include <stddef.h>
#include <stdint.h>

#define NET_SNIFFER_MODBUS_PORT 502u

enum NetSnifferProtocol : uint8_t {
    NET_SNIFFER_PROTO_UNKNOWN   = 0,
    NET_SNIFFER_PROTO_MODBUS_TCP = 1
};

enum NetSnifferQuality : uint8_t {
    NET_SNIFFER_QUALITY_OK       = 0,
    NET_SNIFFER_QUALITY_PARTIAL  = 1,
    NET_SNIFFER_QUALITY_DESYNCED = 2
};

enum NetSnifferObsKind : uint8_t {
    NET_SNIFFER_OBS_UNKNOWN                 = 0,
    NET_SNIFFER_OBS_READ_COILS              = 1,
    NET_SNIFFER_OBS_READ_DISCRETE_INPUTS    = 2,
    NET_SNIFFER_OBS_READ_HOLDING_REGISTERS  = 3,
    NET_SNIFFER_OBS_READ_INPUT_REGISTERS    = 4,
    NET_SNIFFER_OBS_WRITE_SINGLE_COIL       = 5,
    NET_SNIFFER_OBS_WRITE_SINGLE_REGISTER   = 6,
    NET_SNIFFER_OBS_WRITE_MULTIPLE_COILS    = 15,
    NET_SNIFFER_OBS_WRITE_MULTIPLE_REGISTERS = 16,
    NET_SNIFFER_OBS_EXCEPTION               = 0x80
};

struct NetSnifferTuple {
    uint32_t srcIp;     // IPv4 address bytes assembled big-endian (host value)
    uint32_t dstIp;
    uint16_t srcPort;
    uint16_t dstPort;
};

struct NetSnifferObservation {
    uint32_t peerIp;
    uint32_t ms;
    uint16_t peerPort;
    uint16_t transactionId;
    uint16_t address;
    uint16_t value;         // normalized word/coil bit/exception code
    uint8_t  protocol;
    uint8_t  quality;
    uint8_t  unitId;
    uint8_t  functionCode;
    uint8_t  kind;
    uint8_t  exceptionCode;
    uint8_t  correlated;
};

typedef void (*NetSnifferModbusObsCb)(void* user, const NetSnifferObservation* obs);

static inline uint8_t netSnifferQualityWorst(uint8_t a, uint8_t b) {
    return a >= b ? a : b;
}

static inline uint8_t netSnifferProtoProbe(const NetSnifferTuple* tuple) {
    if (!tuple) return NET_SNIFFER_PROTO_UNKNOWN;
    if (tuple->srcPort == NET_SNIFFER_MODBUS_PORT ||
        tuple->dstPort == NET_SNIFFER_MODBUS_PORT) {
        return NET_SNIFFER_PROTO_MODBUS_TCP;
    }
    return NET_SNIFFER_PROTO_UNKNOWN;
}

// Server side of the tuple (the endpoint with the protocol's service port).
static inline uint32_t netSnifferProtoPeerIp(const NetSnifferTuple* tuple) {
    if (!tuple) return 0u;
    if (tuple->srcPort == NET_SNIFFER_MODBUS_PORT &&
        tuple->dstPort != NET_SNIFFER_MODBUS_PORT) {
        return tuple->srcIp;
    }
    return tuple->dstIp;
}

static inline uint16_t netSnifferProtoPeerPort(const NetSnifferTuple* tuple) {
    if (!tuple) return 0u;
    if (tuple->srcPort == NET_SNIFFER_MODBUS_PORT &&
        tuple->dstPort != NET_SNIFFER_MODBUS_PORT) {
        return tuple->srcPort;
    }
    if (tuple->dstPort == NET_SNIFFER_MODBUS_PORT) return tuple->dstPort;
    return tuple->dstPort;
}
