#pragma once
// net_sniffer_modbus_tcp.h — Modbus TCP MBAP framing, PDU decode and
// request/response correlation by (transaction id, unit id).
// Pure, host-testable inline logic (tests/native/test_net_sniffer.cpp).
// The PSRAM parser-context pool runtime wrapper lives in net_sniffer_modbus_tcp.cpp.

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "net_sniffer_proto.h"

#define NET_SNIFFER_MODBUS_FRAME_MAX      260u
#define NET_SNIFFER_MODBUS_PENDING_MAX    16u

struct NetSnifferModbusPending {
    uint16_t transactionId;
    uint16_t address;
    uint16_t quantity;
    uint16_t value;         // raw write value echoed by FC5/FC6 responses
    uint32_t ms;
    uint8_t  used;
    uint8_t  unitId;
    uint8_t  functionCode;
};

struct NetSnifferModbusDir {
    uint8_t  buf[NET_SNIFFER_MODBUS_FRAME_MAX];
    uint16_t len;
    uint8_t  forcePartial;
};

struct NetSnifferModbusCtx {
    NetSnifferModbusPending pending[NET_SNIFFER_MODBUS_PENDING_MAX];
    NetSnifferModbusDir dir[2];     // 0 = to server (request), 1 = from server
    uint32_t framesOk;
    uint32_t framesMalformed;
    uint32_t resyncSkips;
    uint32_t unmatched;
    uint32_t observations;
};

static inline uint16_t netSnifferModbusBe16(const uint8_t* p) {
    return (uint16_t)(((uint16_t)p[0] << 8) | p[1]);
}

static inline void netSnifferModbusCtxInit(NetSnifferModbusCtx* ctx) {
    if (ctx) memset(ctx, 0, sizeof(*ctx));
}

static inline bool netSnifferModbusIsFromServer(const NetSnifferTuple* tuple,
                                                uint8_t flowDirection) {
    if (!tuple) return (flowDirection & 1u) != 0u;
    if (tuple->srcPort == NET_SNIFFER_MODBUS_PORT &&
        tuple->dstPort != NET_SNIFFER_MODBUS_PORT) {
        return true;
    }
    if (tuple->dstPort == NET_SNIFFER_MODBUS_PORT &&
        tuple->srcPort != NET_SNIFFER_MODBUS_PORT) {
        return false;
    }
    return (flowDirection & 1u) != 0u;
}

static inline int netSnifferModbusFindPending(const NetSnifferModbusCtx* ctx,
                                               uint16_t transactionId,
                                               uint8_t unitId) {
    for (uint32_t i = 0u; i < NET_SNIFFER_MODBUS_PENDING_MAX; ++i) {
        const NetSnifferModbusPending* p = &ctx->pending[i];
        if (p->used && p->transactionId == transactionId && p->unitId == unitId) {
            return (int)i;
        }
    }
    return -1;
}

static inline void netSnifferModbusStorePending(NetSnifferModbusCtx* ctx,
                                                 uint16_t transactionId,
                                                 uint8_t unitId, uint8_t functionCode,
                                                 uint16_t address, uint16_t quantity,
                                                 uint16_t value, uint32_t ms) {
    int found = netSnifferModbusFindPending(ctx, transactionId, unitId);
    uint32_t idx = 0u;
    if (found >= 0) {
        idx = (uint32_t)found;
    } else {
        int freeIdx = -1;
        uint32_t oldestIdx = 0u;
        uint32_t oldestAge = 0u;
        for (uint32_t i = 0u; i < NET_SNIFFER_MODBUS_PENDING_MAX; ++i) {
            if (!ctx->pending[i].used) {
                freeIdx = (int)i;
                break;
            }
            uint32_t age = (uint32_t)(ms - ctx->pending[i].ms);
            if (i == 0u || age > oldestAge) {
                oldestAge = age;
                oldestIdx = i;
            }
        }
        idx = freeIdx >= 0 ? (uint32_t)freeIdx : oldestIdx;
    }
    NetSnifferModbusPending* p = &ctx->pending[idx];
    p->used = 1u;
    p->transactionId = transactionId;
    p->unitId = unitId;
    p->functionCode = functionCode;
    p->address = address;
    p->quantity = quantity;
    p->value = value;
    p->ms = ms;
}

static inline void netSnifferModbusRemovePending(NetSnifferModbusCtx* ctx, int idx) {
    if (idx >= 0 && idx < (int)NET_SNIFFER_MODBUS_PENDING_MAX) {
        ctx->pending[idx].used = 0u;
    }
}

static inline uint8_t netSnifferModbusReadKind(uint8_t fc) {
    switch (fc) {
        case 1u: return NET_SNIFFER_OBS_READ_COILS;
        case 2u: return NET_SNIFFER_OBS_READ_DISCRETE_INPUTS;
        case 3u: return NET_SNIFFER_OBS_READ_HOLDING_REGISTERS;
        case 4u: return NET_SNIFFER_OBS_READ_INPUT_REGISTERS;
        default: return NET_SNIFFER_OBS_UNKNOWN;
    }
}

static inline uint8_t netSnifferModbusWriteKind(uint8_t fc) {
    switch (fc) {
        case 5u: return NET_SNIFFER_OBS_WRITE_SINGLE_COIL;
        case 6u: return NET_SNIFFER_OBS_WRITE_SINGLE_REGISTER;
        case 15u: return NET_SNIFFER_OBS_WRITE_MULTIPLE_COILS;
        case 16u: return NET_SNIFFER_OBS_WRITE_MULTIPLE_REGISTERS;
        default: return NET_SNIFFER_OBS_UNKNOWN;
    }
}

static inline void netSnifferModbusEmit(NetSnifferModbusCtx* ctx,
                                         NetSnifferModbusObsCb cb, void* user,
                                         const NetSnifferTuple* tuple, uint8_t quality,
                                         uint32_t ms, uint16_t transactionId,
                                         uint8_t unitId, uint8_t functionCode,
                                         uint8_t kind, uint16_t address,
                                         uint16_t value, uint8_t exceptionCode,
                                         uint8_t correlated) {
    if (!cb) {
        ctx->observations++;
        return;
    }
    NetSnifferObservation obs;
    memset(&obs, 0, sizeof(obs));
    obs.peerIp = netSnifferProtoPeerIp(tuple);
    obs.peerPort = netSnifferProtoPeerPort(tuple);
    obs.ms = ms;
    obs.transactionId = transactionId;
    obs.address = address;
    obs.value = value;
    obs.protocol = NET_SNIFFER_PROTO_MODBUS_TCP;
    obs.quality = quality;
    obs.unitId = unitId;
    obs.functionCode = functionCode;
    obs.kind = kind;
    obs.exceptionCode = exceptionCode;
    obs.correlated = correlated;
    ctx->observations++;
    cb(user, &obs);
}

static inline bool netSnifferModbusAddrSpanOk(uint16_t address, uint16_t quantity) {
    if (quantity == 0u) return false;
    return ((uint32_t)address + (uint32_t)quantity) <= 65536u;
}

static inline void netSnifferModbusHandleRequest(NetSnifferModbusCtx* ctx,
                                                  const NetSnifferTuple* tuple,
                                                  uint8_t quality, uint32_t ms,
                                                  uint16_t transactionId,
                                                  uint8_t unitId,
                                                  const uint8_t* pdu, size_t pduLen,
                                                  NetSnifferModbusObsCb cb, void* user) {
    uint8_t fc = pdu[0];
    if (fc >= 1u && fc <= 4u) {
        if (pduLen != 5u) {
            ctx->framesMalformed++;
            return;
        }
        uint16_t addr = netSnifferModbusBe16(pdu + 1);
        uint16_t qty = netSnifferModbusBe16(pdu + 3);
        uint32_t maxQty = (fc == 1u || fc == 2u) ? 2000u : 125u;
        if (qty == 0u || qty > maxQty || !netSnifferModbusAddrSpanOk(addr, qty)) {
            ctx->framesMalformed++;
            return;
        }
        netSnifferModbusStorePending(ctx, transactionId, unitId, fc, addr, qty, 0u, ms);
        ctx->framesOk++;
        return;
    }
    if (fc == 5u || fc == 6u) {
        if (pduLen != 5u) {
            ctx->framesMalformed++;
            return;
        }
        uint16_t addr = netSnifferModbusBe16(pdu + 1);
        uint16_t rawValue = netSnifferModbusBe16(pdu + 3);
        uint16_t normalized = rawValue;
        if (fc == 5u) {
            if (rawValue == 0xFF00u) normalized = 1u;
            else if (rawValue == 0x0000u) normalized = 0u;
            else {
                ctx->framesMalformed++;
                return;
            }
        }
        netSnifferModbusStorePending(ctx, transactionId, unitId, fc, addr, 1u,
                                     rawValue, ms);
        netSnifferModbusEmit(ctx, cb, user, tuple, quality, ms, transactionId,
                             unitId, fc, netSnifferModbusWriteKind(fc), addr,
                             normalized, 0u, 1u);
        ctx->framesOk++;
        return;
    }
    if (fc == 15u) {
        if (pduLen < 6u) {
            ctx->framesMalformed++;
            return;
        }
        uint16_t addr = netSnifferModbusBe16(pdu + 1);
        uint16_t qty = netSnifferModbusBe16(pdu + 3);
        uint8_t byteCount = pdu[5];
        if (qty == 0u || qty > 1968u || !netSnifferModbusAddrSpanOk(addr, qty) ||
            byteCount != (uint8_t)((qty + 7u) / 8u) ||
            pduLen != (size_t)6u + byteCount) {
            ctx->framesMalformed++;
            return;
        }
        netSnifferModbusStorePending(ctx, transactionId, unitId, fc, addr, qty, 0u, ms);
        const uint8_t* data = pdu + 6;
        for (uint16_t i = 0u; i < qty; ++i) {
            uint16_t bit = (uint16_t)((data[i >> 3] >> (i & 7u)) & 1u);
            netSnifferModbusEmit(ctx, cb, user, tuple, quality, ms, transactionId,
                                 unitId, fc, NET_SNIFFER_OBS_WRITE_MULTIPLE_COILS,
                                 (uint16_t)(addr + i), bit, 0u, 1u);
        }
        ctx->framesOk++;
        return;
    }
    if (fc == 16u) {
        if (pduLen < 6u) {
            ctx->framesMalformed++;
            return;
        }
        uint16_t addr = netSnifferModbusBe16(pdu + 1);
        uint16_t qty = netSnifferModbusBe16(pdu + 3);
        uint8_t byteCount = pdu[5];
        if (qty == 0u || qty > 123u || !netSnifferModbusAddrSpanOk(addr, qty) ||
            byteCount != (uint8_t)(qty * 2u) ||
            pduLen != (size_t)6u + byteCount) {
            ctx->framesMalformed++;
            return;
        }
        netSnifferModbusStorePending(ctx, transactionId, unitId, fc, addr, qty, 0u, ms);
        const uint8_t* data = pdu + 6;
        for (uint16_t i = 0u; i < qty; ++i) {
            uint16_t word = netSnifferModbusBe16(data + (size_t)i * 2u);
            netSnifferModbusEmit(ctx, cb, user, tuple, quality, ms, transactionId,
                                 unitId, fc, NET_SNIFFER_OBS_WRITE_MULTIPLE_REGISTERS,
                                 (uint16_t)(addr + i), word, 0u, 1u);
        }
        ctx->framesOk++;
        return;
    }
    // Unsupported function code: framing was valid, simply consume it.
    ctx->framesOk++;
}

static inline void netSnifferModbusHandleResponse(NetSnifferModbusCtx* ctx,
                                                   const NetSnifferTuple* tuple,
                                                   uint8_t quality, uint32_t ms,
                                                   uint16_t transactionId,
                                                   uint8_t unitId,
                                                   const uint8_t* pdu, size_t pduLen,
                                                   NetSnifferModbusObsCb cb, void* user) {
    uint8_t fc = pdu[0];
    if ((fc & 0x80u) != 0u) {
        if (pduLen != 2u) {
            ctx->framesMalformed++;
            return;
        }
        uint8_t baseFc = (uint8_t)(fc & 0x7Fu);
        int idx = netSnifferModbusFindPending(ctx, transactionId, unitId);
        uint16_t addr = 0u;
        uint8_t correlated = 0u;
        if (idx >= 0) {
            if (ctx->pending[idx].functionCode == baseFc) {
                addr = ctx->pending[idx].address;
                correlated = 1u;
                netSnifferModbusRemovePending(ctx, idx);
            } else {
                netSnifferModbusRemovePending(ctx, idx);
            }
        }
        uint8_t exc = pdu[1];
        netSnifferModbusEmit(ctx, cb, user, tuple, quality, ms, transactionId,
                             unitId, baseFc, NET_SNIFFER_OBS_EXCEPTION, addr,
                             exc, exc, correlated);
        ctx->framesOk++;
        return;
    }

    int idx = netSnifferModbusFindPending(ctx, transactionId, unitId);
    if (idx < 0) {
        ctx->unmatched++;
        return;
    }
    NetSnifferModbusPending req = ctx->pending[idx];
    netSnifferModbusRemovePending(ctx, idx);
    if (req.functionCode != fc) {
        ctx->framesMalformed++;
        return;
    }

    if (fc >= 1u && fc <= 4u) {
        if (pduLen < 2u) {
            ctx->framesMalformed++;
            return;
        }
        uint8_t byteCount = pdu[1];
        uint16_t expected = (fc == 1u || fc == 2u)
            ? (uint16_t)((req.quantity + 7u) / 8u)
            : (uint16_t)(req.quantity * 2u);
        if (byteCount != expected || pduLen != (size_t)2u + byteCount) {
            ctx->framesMalformed++;
            return;
        }
        const uint8_t* data = pdu + 2;
        uint8_t kind = netSnifferModbusReadKind(fc);
        if (fc == 1u || fc == 2u) {
            for (uint16_t i = 0u; i < req.quantity; ++i) {
                uint16_t bit = (uint16_t)((data[i >> 3] >> (i & 7u)) & 1u);
                netSnifferModbusEmit(ctx, cb, user, tuple, quality, ms,
                                     transactionId, unitId, fc, kind,
                                     (uint16_t)(req.address + i), bit, 0u, 1u);
            }
        } else {
            for (uint16_t i = 0u; i < req.quantity; ++i) {
                uint16_t word = netSnifferModbusBe16(data + (size_t)i * 2u);
                netSnifferModbusEmit(ctx, cb, user, tuple, quality, ms,
                                     transactionId, unitId, fc, kind,
                                     (uint16_t)(req.address + i), word, 0u, 1u);
            }
        }
        ctx->framesOk++;
        return;
    }
    if (fc == 5u || fc == 6u) {
        if (pduLen != 5u) {
            ctx->framesMalformed++;
            return;
        }
        uint16_t addr = netSnifferModbusBe16(pdu + 1);
        uint16_t value = netSnifferModbusBe16(pdu + 3);
        if (addr != req.address || value != req.value) {
            ctx->framesMalformed++;
            return;
        }
        ctx->framesOk++;
        return;
    }
    if (fc == 15u || fc == 16u) {
        if (pduLen != 5u) {
            ctx->framesMalformed++;
            return;
        }
        uint16_t addr = netSnifferModbusBe16(pdu + 1);
        uint16_t qty = netSnifferModbusBe16(pdu + 3);
        if (addr != req.address || qty != req.quantity) {
            ctx->framesMalformed++;
            return;
        }
        ctx->framesOk++;
        return;
    }
    ctx->framesOk++;
}

static inline void netSnifferModbusHandleFrame(NetSnifferModbusCtx* ctx,
                                                const NetSnifferTuple* tuple,
                                                uint8_t fromServer, uint8_t quality,
                                                uint32_t ms, const uint8_t* frame,
                                                size_t frameLen,
                                                NetSnifferModbusObsCb cb, void* user) {
    if (!ctx || !tuple || !frame || frameLen < 8u ||
        frameLen > NET_SNIFFER_MODBUS_FRAME_MAX) {
        return;
    }
    if (netSnifferModbusBe16(frame + 2) != 0u) {
        ctx->framesMalformed++;
        return;
    }
    uint16_t mbapLen = netSnifferModbusBe16(frame + 4);
    if (frameLen != (size_t)6u + mbapLen) {
        ctx->framesMalformed++;
        return;
    }
    uint16_t transactionId = netSnifferModbusBe16(frame);
    uint8_t unitId = frame[6];
    const uint8_t* pdu = frame + 7;
    size_t pduLen = frameLen - 7u;
    if (fromServer) {
        netSnifferModbusHandleResponse(ctx, tuple, quality, ms, transactionId,
                                        unitId, pdu, pduLen, cb, user);
    } else {
        netSnifferModbusHandleRequest(ctx, tuple, quality, ms, transactionId,
                                       unitId, pdu, pduLen, cb, user);
    }
}

static inline void netSnifferModbusFeed(NetSnifferModbusCtx* ctx,
                                         const NetSnifferTuple* tuple,
                                         uint8_t flowDirection,
                                         const uint8_t* data, size_t len,
                                         uint32_t ms, uint8_t quality,
                                         uint8_t discontinuity,
                                         NetSnifferModbusObsCb cb, void* user) {
    if (!ctx || !tuple || !data || len == 0u) return;
    uint8_t fromServer = netSnifferModbusIsFromServer(tuple, flowDirection) ? 1u : 0u;
    NetSnifferModbusDir* dir = &ctx->dir[fromServer ? 1 : 0];

    if (discontinuity || quality != NET_SNIFFER_QUALITY_OK) {
        if (discontinuity && dir->len > 0u) {
            dir->len = 0u;   // gap: incomplete frame is not trusted
        }
        dir->forcePartial = 1u;
    }

    while (len > 0u) {
        if (dir->len < 7u) {
            size_t need = (size_t)7u - dir->len;
            size_t take = len < need ? len : need;
            memcpy(dir->buf + dir->len, data, take);
            dir->len = (uint16_t)(dir->len + take);
            data += take;
            len -= take;
            if (dir->len < 7u) break;
        }
        uint16_t protocolId = netSnifferModbusBe16(dir->buf + 2);
        uint16_t mbapLen = netSnifferModbusBe16(dir->buf + 4);
        if (protocolId != 0u || mbapLen < 2u ||
            mbapLen > (NET_SNIFFER_MODBUS_FRAME_MAX - 6u)) {
            memmove(dir->buf, dir->buf + 1, (size_t)dir->len - 1u);
            dir->len--;
            dir->forcePartial = 1u;
            ctx->resyncSkips++;
            continue;
        }
        uint16_t frameLen = (uint16_t)(6u + mbapLen);
        if (dir->len < frameLen) {
            size_t need = (size_t)frameLen - dir->len;
            size_t take = len < need ? len : need;
            memcpy(dir->buf + dir->len, data, take);
            dir->len = (uint16_t)(dir->len + take);
            data += take;
            len -= take;
            if (dir->len < frameLen) break;
        }
        uint8_t frameQuality = dir->forcePartial ? NET_SNIFFER_QUALITY_PARTIAL
                                                 : NET_SNIFFER_QUALITY_OK;
        frameQuality = netSnifferQualityWorst(frameQuality, quality);
        netSnifferModbusHandleFrame(ctx, tuple, fromServer, frameQuality, ms,
                                    dir->buf, frameLen, cb, user);
        if (dir->len > frameLen) {
            memmove(dir->buf, dir->buf + frameLen, (size_t)dir->len - frameLen);
        }
        dir->len = (uint16_t)(dir->len - frameLen);
        dir->forcePartial = 0u;
    }
}

// Runtime wrapper (PSRAM parser-context pool) implemented in net_sniffer_modbus_tcp.cpp.
bool netSnifferModbusRuntimeBegin();
void netSnifferModbusRuntimeEnd();
void netSnifferModbusRuntimeReset();
void netSnifferModbusRuntimeResetSlot(uint32_t slot);
void netSnifferModbusRuntimeFeed(uint32_t slot, const NetSnifferTuple* tuple,
                                  uint8_t flowDirection, const uint8_t* data,
                                  size_t len, uint32_t ms, uint8_t quality,
                                  uint8_t discontinuity,
                                  NetSnifferModbusObsCb cb, void* user);
