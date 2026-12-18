#pragma once
// net_sniffer_symbols.h — host-testable symbol dictionary for S7comm, Modbus TCP
// and Omron/FINS observations. Addressing and type decoding only; value matching
// never depends on the decoded value.

#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include "net_sniffer_proto.h"
#include "net_sniffer_match.h"

#define NET_SNIFFER_SYMBOLS_MAX 32u

enum NetSnifferSymType : uint8_t {
    NET_SNIFFER_SYM_UNKNOWN = 0,
    NET_SNIFFER_SYM_BOOL    = 1,
    NET_SNIFFER_SYM_BYTE    = 2,
    NET_SNIFFER_SYM_INT16   = 3,
    NET_SNIFFER_SYM_UINT16  = 4,
    NET_SNIFFER_SYM_INT32   = 5,
    NET_SNIFFER_SYM_UINT32  = 6,
    NET_SNIFFER_SYM_FLOAT32 = 7
};

struct NetSnifferSymbol {
    uint8_t  protocol;       // 1 Modbus TCP, 2 S7comm, 3 Omron FINS (NET_SNIFFER_PROTO_*)
    uint16_t db;             // S7 DB number; Modbus unit_id hint (0 = any); Omron memory area
    uint32_t addr;           // Modbus register; S7 offset; Omron address
    uint8_t  addrWord;       // S7 offset is a word index (addr * 2 bytes)
    uint8_t  unitId;         // optional Modbus unit id (0 = any)
    uint8_t  area;           // optional S7 area (0 = any; 0x81..0x84) / Omron area
    uint8_t  type;           // NetSnifferSymType
    uint8_t  logDaily;       // auto-write decoded values to the daily CSV
    char     name[32];
    char     unit[12];
    char     comment[48];
    float    scale;
    float    bias;
};

static inline const char* netSnifferSymTypeName(uint8_t type) {
    switch (type) {
        case NET_SNIFFER_SYM_BOOL:    return "BOOL";
        case NET_SNIFFER_SYM_BYTE:    return "BYTE";
        case NET_SNIFFER_SYM_INT16:   return "INT16";
        case NET_SNIFFER_SYM_UINT16:  return "UINT16";
        case NET_SNIFFER_SYM_INT32:   return "INT32";
        case NET_SNIFFER_SYM_UINT32:  return "UINT32";
        case NET_SNIFFER_SYM_FLOAT32: return "REAL";
        default:                      return "RAW";
    }
}

static inline uint8_t netSnifferSymTypeFromName(const char* name) {
    if (!name) return NET_SNIFFER_SYM_UNKNOWN;
    if (strcmp(name, "BOOL") == 0) return NET_SNIFFER_SYM_BOOL;
    if (strcmp(name, "BYTE") == 0) return NET_SNIFFER_SYM_BYTE;
    if (strcmp(name, "INT16") == 0 || strcmp(name, "INT") == 0) return NET_SNIFFER_SYM_INT16;
    if (strcmp(name, "UINT16") == 0 || strcmp(name, "WORD") == 0) return NET_SNIFFER_SYM_UINT16;
    if (strcmp(name, "INT32") == 0 || strcmp(name, "DINT") == 0) return NET_SNIFFER_SYM_INT32;
    if (strcmp(name, "UINT32") == 0 || strcmp(name, "DWORD") == 0) return NET_SNIFFER_SYM_UINT32;
    if (strcmp(name, "REAL") == 0 || strcmp(name, "FLOAT32") == 0) return NET_SNIFFER_SYM_FLOAT32;
    return NET_SNIFFER_SYM_UNKNOWN;
}

static inline double netSnifferSymDecode(uint8_t type, uint32_t raw, uint8_t dataLen) {
    switch (type) {
        case NET_SNIFFER_SYM_BOOL:    return raw ? 1.0 : 0.0;
        case NET_SNIFFER_SYM_BYTE:    return (double)(raw & 0xFFu);
        case NET_SNIFFER_SYM_INT16:   return (double)(int16_t)(raw & 0xFFFFu);
        case NET_SNIFFER_SYM_UINT16:  return (double)(raw & 0xFFFFu);
        case NET_SNIFFER_SYM_INT32:   return (double)(int32_t)raw;
        case NET_SNIFFER_SYM_UINT32:  return (double)raw;
        case NET_SNIFFER_SYM_FLOAT32: {
            union { uint32_t u; float f; } cv;
            cv.u = raw;
            return (double)cv.f;
        }
        default:
            return (dataLen > 2u || raw > 65535u) ? (double)raw : (double)(raw & 0xFFFFu);
    }
}

static inline double netSnifferSymScaledValue(const NetSnifferSymbol* sym, uint32_t raw,
                                              uint8_t dataLen) {
    if (!sym) return 0.0;
    const double decoded = netSnifferSymDecode(sym->type, raw, dataLen);
    return decoded * (double)sym->scale + (double)sym->bias;
}

// Symbol lookup ignores received values (addressing/protocol only).
static inline bool netSnifferSymbolMatchesObs(const NetSnifferSymbol* sym,
                                              uint32_t peerIp,
                                              uint8_t protocol, uint16_t unitId,
                                              uint8_t area, uint16_t dbNumber,
                                              uint32_t offset, uint16_t address) {
    (void)peerIp;
    if (!sym || sym->protocol != protocol) return false;
    if (protocol == NET_SNIFFER_PROTO_MODBUS_TCP) {
        if (sym->unitId != 0u && unitId != sym->unitId) return false;
        return (uint32_t)address == sym->addr;
    }
    if (protocol == NET_SNIFFER_PROTO_S7COMM) {
        if (sym->unitId != 0u && unitId != sym->unitId) return false;
        if (sym->area != 0u && area != sym->area) return false;
        if ((uint32_t)dbNumber != (uint32_t)sym->db) return false;
        if (sym->addrWord) {
            if (sym->addr > 0x7FFFFFFFu) return false;
            return offset == sym->addr * 2u;
        }
        return offset == sym->addr;
    }
    // Omron/FINS: area (if set) and address/offset compare.
    if (sym->area != 0u && area != sym->area) return false;
    return offset == sym->addr || (uint32_t)address == sym->addr;
}
