#pragma once
// net_sniffer_proto.h — parser contract and normalized observation types.
// Phase 3: Modbus TCP + S7comm (+ FINS detection-only). Parsers are pure
// functions over complete application frames; no sockets and no network state.

#include <stddef.h>
#include <stdint.h>

#define NET_SNIFFER_MODBUS_PORT 502u
#define NET_SNIFFER_S7_PORT     102u
#define NET_SNIFFER_FINS_PORT   9600u

enum NetSnifferProtocol : uint8_t {
    NET_SNIFFER_PROTO_UNKNOWN    = 0,
    NET_SNIFFER_PROTO_MODBUS_TCP = 1,
    NET_SNIFFER_PROTO_S7COMM     = 2,
    NET_SNIFFER_PROTO_FINS       = 3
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
    NET_SNIFFER_OBS_S7_SETUP                = 0x40,
    NET_SNIFFER_OBS_S7_READ_VAR             = 0x41,
    NET_SNIFFER_OBS_S7_WRITE_VAR            = 0x42,
    NET_SNIFFER_OBS_FINS_READ               = 0x20,
    NET_SNIFFER_OBS_FINS_WRITE              = 0x21,
    NET_SNIFFER_OBS_FINS_ERROR              = 0x22,
    NET_SNIFFER_OBS_S7_ERROR                = 0x43,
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
    uint32_t offset;        // S7 byte offset in the area/DB
    uint32_t value32;       // up to 4-byte S7 value (big-endian assembled)
    uint16_t peerPort;
    uint16_t transactionId; // Modbus transaction id / S7 PDU reference
    uint16_t address;       // Modbus address or S7 low 16 bits of offset
    uint16_t value;         // normalized word/coil bit/exception or error code
    uint16_t dbNumber;      // S7 DB number (0 for M/I/Q)
    uint16_t dataLength;    // byte length of value/chunk
    uint8_t  protocol;
    uint8_t  quality;
    uint8_t  unitId;
    uint8_t  functionCode;
    uint8_t  kind;
    uint8_t  exceptionCode;
    uint8_t  errorClass;    // S7 header error class (0 otherwise)
    uint8_t  area;          // S7 area (0x81..0x87)
    uint8_t  transportSize; // S7 transport size
    uint8_t  itemIndex;
    uint8_t  itemCount;
    uint8_t  correlated;
    uint32_t clientIp;      // client/master/HMI side (peerIp is server/PLC side)
    uint16_t clientPort;
    uint8_t  direction;     // 0 = client->server (request), 1 = server->client (response)
};

typedef void (*NetSnifferObsCb)(void* user, const NetSnifferObservation* obs);
typedef NetSnifferObsCb NetSnifferModbusObsCb;

static inline uint8_t netSnifferQualityWorst(uint8_t a, uint8_t b) {
    return a >= b ? a : b;
}

static inline bool netSnifferProtoIsServicePort(uint16_t port) {
    return port == NET_SNIFFER_MODBUS_PORT || port == NET_SNIFFER_S7_PORT ||
           port == NET_SNIFFER_FINS_PORT;
}

static inline uint8_t netSnifferProtoFromPort(uint16_t port) {
    if (port == NET_SNIFFER_MODBUS_PORT) return NET_SNIFFER_PROTO_MODBUS_TCP;
    if (port == NET_SNIFFER_S7_PORT) return NET_SNIFFER_PROTO_S7COMM;
    if (port == NET_SNIFFER_FINS_PORT) return NET_SNIFFER_PROTO_FINS;
    return NET_SNIFFER_PROTO_UNKNOWN;
}

static inline uint8_t netSnifferProtoProbe(const NetSnifferTuple* tuple) {
    if (!tuple) return NET_SNIFFER_PROTO_UNKNOWN;
    if (tuple->srcPort == NET_SNIFFER_MODBUS_PORT ||
        tuple->dstPort == NET_SNIFFER_MODBUS_PORT) {
        return NET_SNIFFER_PROTO_MODBUS_TCP;
    }
    if (tuple->srcPort == NET_SNIFFER_S7_PORT ||
        tuple->dstPort == NET_SNIFFER_S7_PORT) {
        return NET_SNIFFER_PROTO_S7COMM;
    }
    if (tuple->srcPort == NET_SNIFFER_FINS_PORT ||
        tuple->dstPort == NET_SNIFFER_FINS_PORT) {
        return NET_SNIFFER_PROTO_FINS;
    }
    return NET_SNIFFER_PROTO_UNKNOWN;
}

static inline uint8_t netSnifferProtoProbePrefix(const NetSnifferTuple* tuple,
                                                 const uint8_t* prefix,
                                                 size_t prefixLen) {
    if (prefix && prefixLen >= 4u) {
        if (prefix[0] == (uint8_t)'F' && prefix[1] == (uint8_t)'I' &&
            prefix[2] == (uint8_t)'N' && prefix[3] == (uint8_t)'S') {
            return NET_SNIFFER_PROTO_FINS;
        }
    }
    // Content detection on non-standard ports (NAT/gateways): TPKT+COTP DT+
    // S7 header 0x32, or Modbus/TCP MBAP (protocol id 0, sane length+FC).
    if (prefix && prefixLen >= 8u) {
        if (prefix[0] == 0x03u && prefix[1] == 0x00u && prefix[4] == 0x02u &&
            prefix[5] == 0xF0u && prefix[6] == 0x80u && prefix[7] == 0x32u) {
            return NET_SNIFFER_PROTO_S7COMM;
        }
        if (prefix[2] == 0x00u && prefix[3] == 0x00u) {
            const uint16_t mlen = (uint16_t)(((uint16_t)prefix[4] << 8) | prefix[5]);
            if (mlen >= 2u && mlen <= 254u && prefix[7] >= 0x01u && prefix[7] <= 0x2Bu) {
                return NET_SNIFFER_PROTO_MODBUS_TCP;
            }
        }
    }
    return netSnifferProtoProbe(tuple);
}

// Server side of the tuple (the endpoint with a known service port).
static inline uint32_t netSnifferProtoPeerIp(const NetSnifferTuple* tuple) {
    if (!tuple) return 0u;
    if (netSnifferProtoIsServicePort(tuple->srcPort) &&
        !netSnifferProtoIsServicePort(tuple->dstPort)) {
        return tuple->srcIp;
    }
    return tuple->dstIp;
}

static inline bool netSnifferProtoFromServer(const NetSnifferTuple* tuple) {
    if (!tuple) return false;
    return netSnifferProtoIsServicePort(tuple->srcPort) &&
           !netSnifferProtoIsServicePort(tuple->dstPort);
}

static inline uint32_t netSnifferProtoClientIp(const NetSnifferTuple* tuple) {
    if (!tuple) return 0u;
    return netSnifferProtoFromServer(tuple) ? tuple->dstIp : tuple->srcIp;
}

static inline uint16_t netSnifferProtoClientPort(const NetSnifferTuple* tuple) {
    if (!tuple) return 0u;
    return netSnifferProtoFromServer(tuple) ? tuple->dstPort : tuple->srcPort;
}

static inline uint16_t netSnifferProtoPeerPort(const NetSnifferTuple* tuple) {
    if (!tuple) return 0u;
    if (netSnifferProtoIsServicePort(tuple->srcPort) &&
        !netSnifferProtoIsServicePort(tuple->dstPort)) {
        return tuple->srcPort;
    }
    if (netSnifferProtoIsServicePort(tuple->dstPort)) return tuple->dstPort;
    return tuple->dstPort;
}

static inline void netSnifferProtoFillSides(NetSnifferObservation* obs,
                                            const NetSnifferTuple* tuple) {
    if (!obs || !tuple) return;
    obs->peerIp = netSnifferProtoPeerIp(tuple);
    obs->peerPort = netSnifferProtoPeerPort(tuple);
    obs->clientIp = netSnifferProtoClientIp(tuple);
    obs->clientPort = netSnifferProtoClientPort(tuple);
    obs->direction = netSnifferProtoFromServer(tuple) ? 1u : 0u;
}

