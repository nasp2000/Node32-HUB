#pragma once
// net_sniffer_s7.h — passive S7comm (ISO-on-TCP port 102) decoder.
// TPKT/COTP framing, Setup Communication, Read Var/Write Var, Ack-Data,
// multiple items with area/DB/bit-offset/size, per-item and header errors,
// correlation by PDU reference and TPKT reassembly across TCP chunks.
// Pure, host-testable inline logic (tests/native/test_net_sniffer.cpp).
// The PSRAM context pool runtime wrapper lives in net_sniffer_s7.cpp.

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "net_sniffer_proto.h"

#define NET_SNIFFER_S7_FRAME_MAX       1024u
#define NET_SNIFFER_S7_PENDING_MAX      8u
#define NET_SNIFFER_S7_ITEMS_MAX        8u

#define NET_SNIFFER_S7_PROTO_ID         0x32u
#define NET_SNIFFER_S7_ROSCTR_JOB       0x01u
#define NET_SNIFFER_S7_ROSCTR_ACK       0x02u
#define NET_SNIFFER_S7_ROSCTR_ACK_DATA  0x03u
#define NET_SNIFFER_S7_ROSCTR_USERDATA  0x07u
#define NET_SNIFFER_S7_FUNC_SETUP       0xF0u
#define NET_SNIFFER_S7_FUNC_READ_VAR    0x04u
#define NET_SNIFFER_S7_FUNC_WRITE_VAR   0x05u

// Rejection reasons for parser diagnostics (/api/net-sniffer/status s7diag).
// Keep in sync with NET_SNIFFER_S7_REJ_SLOTS in net_sniffer.h.
enum NetSnifferS7Reject : uint8_t {
    NET_SNIFFER_S7_REJ_TPKT = 0,
    NET_SNIFFER_S7_REJ_COTP,
    NET_SNIFFER_S7_REJ_PDU,
    NET_SNIFFER_S7_REJ_HDRLEN,
    NET_SNIFFER_S7_REJ_LENMATCH,
    NET_SNIFFER_S7_REJ_JOB,
    NET_SNIFFER_S7_REJ_JOB_READ,
    NET_SNIFFER_S7_REJ_JOB_WRITE,
    NET_SNIFFER_S7_REJ_ACK,
    NET_SNIFFER_S7_REJ_ACK_READ,
    NET_SNIFFER_S7_REJ_ACK_WRITE,
    NET_SNIFFER_S7_REJ_COUNT
};

// S7CommPlus ("S7Plus", protocol id 0x72) — what S7-1500 HMIs use. Header-level
// decoding only (version/opcode/function counters); body still opaque.
enum NetSnifferS7PFunction : uint8_t {
    NET_SNIFFER_S7P_FN_EXPLORE = 0,
    NET_SNIFFER_S7P_FN_CREATE_OBJECT,
    NET_SNIFFER_S7P_FN_DELETE_OBJECT,
    NET_SNIFFER_S7P_FN_SET_VARIABLE,
    NET_SNIFFER_S7P_FN_GET_VARIABLE,
    NET_SNIFFER_S7P_FN_ADD_LINK,
    NET_SNIFFER_S7P_FN_REMOVE_LINK,
    NET_SNIFFER_S7P_FN_GET_LINK,
    NET_SNIFFER_S7P_FN_SET_MULTI_VARIABLES,
    NET_SNIFFER_S7P_FN_GET_MULTI_VARIABLES,
    NET_SNIFFER_S7P_FN_BEGIN_SEQUENCE,
    NET_SNIFFER_S7P_FN_END_SEQUENCE,
    NET_SNIFFER_S7P_FN_INVOKE,
    NET_SNIFFER_S7P_FN_SET_VAR_SUBSTREAMED,
    NET_SNIFFER_S7P_FN_GET_VAR_SUBSTREAMED,
    NET_SNIFFER_S7P_FN_GET_VARIABLES_ADDRESS,
    NET_SNIFFER_S7P_FN_ABORT,
    NET_SNIFFER_S7P_FN_ERROR,
    NET_SNIFFER_S7P_FN_INIT_SSL,
    NET_SNIFFER_S7P_FN_COUNT
};

static const uint16_t kNetSnifferS7PFunctionCodes[NET_SNIFFER_S7P_FN_COUNT] = {
    0x04BBu, 0x04CAu, 0x04D4u, 0x04F2u, 0x04FCu,
    0x0506u, 0x051Au, 0x0524u, 0x0542u, 0x054Cu,
    0x0556u, 0x0560u, 0x056Bu, 0x057Cu, 0x0586u,
    0x0590u, 0x059Au, 0x05A9u, 0x05B3u,
};

static inline int netSnifferS7PFunctionIndex(uint16_t code) {
    for (uint8_t i = 0u; i < (uint8_t)NET_SNIFFER_S7P_FN_COUNT; ++i) {
        if (kNetSnifferS7PFunctionCodes[i] == code) return (int)i;
    }
    return -1;
}

struct NetSnifferS7Item {
    uint32_t byteOffset;
    uint16_t dbNumber;
    uint16_t length;        // element count in the request
    uint8_t  area;
    uint8_t  transportSize;
    uint8_t  bitOffset;
    uint8_t  reserved;
};

struct NetSnifferS7Pending {
    uint32_t ms;
    uint16_t pduRef;
    uint8_t  used;
    uint8_t  functionCode;
    uint8_t  itemCount;
    uint8_t  reserved;
    NetSnifferS7Item items[NET_SNIFFER_S7_ITEMS_MAX];
};

struct NetSnifferS7Dir {
    uint8_t  buf[NET_SNIFFER_S7_FRAME_MAX];
    uint16_t len;
    uint8_t  forcePartial;
};

struct NetSnifferS7Ctx {
    NetSnifferS7Pending pending[NET_SNIFFER_S7_PENDING_MAX];
    NetSnifferS7Dir dir[2];     // 0 = to server (Job), 1 = from server (Ack-Data)
    uint32_t framesOk;
    uint32_t framesMalformed;
    uint32_t framesUnsupported;
    uint32_t resyncSkips;
    uint32_t unmatched;
    uint32_t observations;
    uint32_t cotpFrames;
    uint32_t setupFrames;
    uint32_t reject[NET_SNIFFER_S7_REJ_COUNT];
    uint8_t  curFrame[32];
    uint8_t  curFrameLen;
    uint8_t  sample[32];
    uint8_t  sampleLen;
    uint8_t  hasSample;
    // S7CommPlus (0x72) header-level stats — S7-1500 HMI/TIA traffic.
    uint32_t s7pTotal, s7pV1, s7pV2, s7pV3, s7pOther;
    uint32_t s7pKeepalive, s7pContinuation, s7pMalformed;
    uint32_t s7pRequests, s7pResponses, s7pNotifications, s7pFuncsUnknown;
    uint32_t s7pFuncs[NET_SNIFFER_S7P_FN_COUNT];
    uint32_t s7pValues;
    uint8_t  s7pSample[32];
    uint8_t  s7pSampleLen;
    uint8_t  s7pHasSample;
    uint8_t  s7pNameCount;
    char     s7pNames[4][24];
    uint8_t  s7pReqSample[64];
    uint8_t  s7pReqSampleLen;
    uint8_t  s7pReqSampleSet;
    uint32_t s7pItemDb[64];
    uint32_t s7pItemLid[64];
    uint8_t  s7pItemMapCount;
    uint8_t  s7pUnkSample[64];
    uint8_t  s7pUnkSampleLen;
    uint8_t  s7pUnkSampleSet;
};

static inline uint16_t netSnifferS7Be16(const uint8_t* p) {
    return (uint16_t)(((uint16_t)p[0] << 8) | p[1]);
}

static inline void netSnifferS7CtxInit(NetSnifferS7Ctx* ctx) {
    if (ctx) memset(ctx, 0, sizeof(*ctx));
}

// Count a rejected frame and keep the first rejected frame head (32 bytes) for
// diagnostics. The frame under test is stashed in curFrame by HandleFrame.
static inline void netSnifferS7Reject(NetSnifferS7Ctx* ctx, uint8_t reason) {
    if (!ctx) return;
    ctx->framesMalformed++;
    if (reason < (uint8_t)NET_SNIFFER_S7_REJ_COUNT) ctx->reject[reason]++;
    if (!ctx->hasSample && ctx->curFrameLen > 0u) {
        memcpy(ctx->sample, ctx->curFrame, ctx->curFrameLen);
        ctx->sampleLen = ctx->curFrameLen;
        ctx->hasSample = 1u;
    }
}

static inline bool netSnifferS7IsFromServer(const NetSnifferTuple* tuple,
                                             uint8_t flowDirection) {
    if (!tuple) return (flowDirection & 1u) != 0u;
    if (tuple->srcPort == NET_SNIFFER_S7_PORT &&
        tuple->dstPort != NET_SNIFFER_S7_PORT) {
        return true;
    }
    if (tuple->dstPort == NET_SNIFFER_S7_PORT &&
        tuple->srcPort != NET_SNIFFER_S7_PORT) {
        return false;
    }
    return (flowDirection & 1u) != 0u;
}

static inline uint32_t netSnifferS7RequestBytes(uint8_t transportSize,
                                                 uint16_t length) {
    if (length == 0u) return 0u;
    switch (transportSize) {
        case 0x01u: return (uint32_t)((length + 7u) / 8u);   // BIT
        case 0x02u:                                          // BYTE
        case 0x03u: return (uint32_t)length;                 // CHAR
        case 0x04u:                                          // WORD
        case 0x05u: return (uint32_t)length * 2u;            // INT
        case 0x06u:                                          // DWORD
        case 0x07u:                                          // DINT
        case 0x08u: return (uint32_t)length * 4u;            // REAL
        default: return 0u;
    }
}

// Size of a data-item payload as encoded by its transport size/length field.
// 0x03/0x04/0x05/0x07 encode the length in bits; 0x09 is a byte count.
static inline uint32_t netSnifferS7DataBytes(uint8_t transportSize,
                                              uint16_t lengthField) {
    switch (transportSize) {
        case 0x03u:   // BIT
        case 0x04u:   // BYTE/WORD/DWORD
        case 0x05u:   // INT
        case 0x07u:   // REAL
            return (uint32_t)((lengthField + 7u) / 8u);
        case 0x09u:   // OCTET STRING
            return (uint32_t)lengthField;
        default:
            return 0u;
    }
}

static inline int netSnifferS7FindPending(const NetSnifferS7Ctx* ctx,
                                           uint16_t pduRef) {
    for (uint32_t i = 0u; i < NET_SNIFFER_S7_PENDING_MAX; ++i) {
        const NetSnifferS7Pending* p = &ctx->pending[i];
        if (p->used && p->pduRef == pduRef) return (int)i;
    }
    return -1;
}

static inline void netSnifferS7RemovePending(NetSnifferS7Ctx* ctx, int idx) {
    if (idx >= 0 && idx < (int)NET_SNIFFER_S7_PENDING_MAX) {
        ctx->pending[idx].used = 0u;
    }
}

static inline void netSnifferS7StorePending(NetSnifferS7Ctx* ctx,
                                             const NetSnifferS7Pending* pending) {
    int found = netSnifferS7FindPending(ctx, pending->pduRef);
    uint32_t idx = 0u;
    if (found >= 0) {
        idx = (uint32_t)found;
    } else {
        int freeIdx = -1;
        uint32_t oldestIdx = 0u;
        uint32_t oldestAge = 0u;
        for (uint32_t i = 0u; i < NET_SNIFFER_S7_PENDING_MAX; ++i) {
            if (!ctx->pending[i].used) {
                freeIdx = (int)i;
                break;
            }
            uint32_t age = (uint32_t)(pending->ms - ctx->pending[i].ms);
            if (i == 0u || age > oldestAge) {
                oldestAge = age;
                oldestIdx = i;
            }
        }
        idx = freeIdx >= 0 ? (uint32_t)freeIdx : oldestIdx;
    }
    ctx->pending[idx] = *pending;
    ctx->pending[idx].used = 1u;
}

static inline void netSnifferS7EmitObservation(NetSnifferS7Ctx* ctx,
                                                NetSnifferObsCb cb, void* user,
                                                const NetSnifferTuple* tuple,
                                                uint8_t quality, uint32_t ms,
                                                uint16_t pduRef, uint8_t functionCode,
                                                uint8_t kind, uint8_t itemIndex,
                                                uint8_t itemCount, uint8_t area,
                                                uint16_t dbNumber, uint8_t transportSize,
                                                uint32_t offset, uint16_t dataLength,
                                                uint32_t value32, uint8_t exceptionCode,
                                                uint8_t errorClass, uint8_t correlated) {
    if (!cb) {
        ctx->observations++;
        return;
    }
    NetSnifferObservation obs;
    memset(&obs, 0, sizeof(obs));
    obs.ms = ms;
    obs.protocol = NET_SNIFFER_PROTO_S7COMM;
    netSnifferProtoFillSides(&obs, tuple);
    obs.quality = quality;
    obs.transactionId = pduRef;
    obs.functionCode = functionCode;
    obs.kind = kind;
    obs.itemIndex = itemIndex;
    obs.itemCount = itemCount;
    obs.area = area;
    obs.dbNumber = dbNumber;
    obs.transportSize = transportSize;
    obs.offset = offset;
    obs.address = (uint16_t)(offset & 0xFFFFu);
    obs.dataLength = dataLength;
    obs.value32 = value32;
    obs.value = (uint16_t)(value32 & 0xFFFFu);
    obs.exceptionCode = exceptionCode;
    obs.errorClass = errorClass;
    obs.correlated = correlated;
    ctx->observations++;
    cb(user, &obs);
}

static inline void netSnifferS7EmitError(NetSnifferS7Ctx* ctx, NetSnifferObsCb cb,
                                         void* user, const NetSnifferTuple* tuple,
                                         uint8_t quality, uint32_t ms, uint16_t pduRef,
                                         uint8_t functionCode, uint8_t itemIndex,
                                         uint8_t itemCount, uint8_t area,
                                         uint16_t dbNumber, uint8_t transportSize,
                                         uint32_t offset, uint8_t exceptionCode,
                                         uint8_t errorClass, uint8_t correlated) {
    netSnifferS7EmitObservation(ctx, cb, user, tuple, quality, ms, pduRef,
                                functionCode, NET_SNIFFER_OBS_S7_ERROR, itemIndex,
                                itemCount, area, dbNumber, transportSize, offset, 0u,
                                (uint32_t)exceptionCode, exceptionCode, errorClass,
                                correlated);
}

static inline void netSnifferS7EmitValueBytes(NetSnifferS7Ctx* ctx, NetSnifferObsCb cb,
                                              void* user, const NetSnifferTuple* tuple,
                                              uint8_t quality, uint32_t ms,
                                              uint16_t pduRef, uint8_t functionCode,
                                              uint8_t kind, uint8_t itemIndex,
                                              uint8_t itemCount, uint8_t area,
                                              uint16_t dbNumber, uint8_t transportSize,
                                              uint32_t baseOffset,
                                              const uint8_t* bytes, size_t len,
                                              uint8_t correlated) {
    uint32_t at = 0u;
    while (at < len) {
        size_t chunk = len - at;
        if (chunk > 4u) chunk = 4u;
        uint32_t value = 0u;
        for (size_t j = 0u; j < chunk; ++j) {
            value = (value << 8) | (uint32_t)bytes[at + j];
        }
        netSnifferS7EmitObservation(ctx, cb, user, tuple, quality, ms, pduRef,
                                    functionCode, kind, itemIndex, itemCount, area,
                                    dbNumber, transportSize, baseOffset + at,
                                    (uint16_t)chunk, value, 0u, 0u, correlated);
        at += (uint32_t)chunk;
    }
}

static inline bool netSnifferS7ParseVarSpec(const uint8_t* spec,
                                            NetSnifferS7Item* out) {
    memset(out, 0, sizeof(*out));
    if (spec[0] != 0x12u || spec[1] != 0x0Au || spec[2] != 0x10u) return false;
    uint8_t transport = spec[3];
    uint16_t length = netSnifferS7Be16(spec + 4);
    uint16_t db = netSnifferS7Be16(spec + 6);
    uint8_t area = spec[8];
    uint32_t bits = ((uint32_t)spec[9] << 16) | ((uint32_t)spec[10] << 8) |
                    (uint32_t)spec[11];
    if (netSnifferS7RequestBytes(transport, length) == 0u) return false;
    out->byteOffset = bits >> 3;
    out->bitOffset = (uint8_t)(bits & 7u);
    out->length = length;
    out->dbNumber = db;
    out->area = area;
    out->transportSize = transport;
    return true;
}

static inline void netSnifferS7HandleHeaderError(NetSnifferS7Ctx* ctx,
                                                 const NetSnifferTuple* tuple,
                                                 uint8_t quality, uint32_t ms,
                                                 uint16_t pduRef, uint8_t errorClass,
                                                 uint8_t errorCode,
                                                 NetSnifferObsCb cb, void* user) {
    int idx = netSnifferS7FindPending(ctx, pduRef);
    if (idx >= 0) {
        NetSnifferS7Pending pending = ctx->pending[idx];
        netSnifferS7RemovePending(ctx, idx);
        if (pending.itemCount > 0u) {
            for (uint8_t i = 0u; i < pending.itemCount; ++i) {
                const NetSnifferS7Item& it = pending.items[i];
                netSnifferS7EmitError(ctx, cb, user, tuple, quality, ms, pduRef,
                                      pending.functionCode, i, pending.itemCount,
                                      it.area, it.dbNumber, it.transportSize,
                                      it.byteOffset, errorCode, errorClass, 1u);
            }
        } else {
            netSnifferS7EmitError(ctx, cb, user, tuple, quality, ms, pduRef,
                                  pending.functionCode, 0u, 0u, 0u, 0u, 0u,
                                  0u, errorCode, errorClass, 1u);
        }
        ctx->framesOk++;
        return;
    }
    netSnifferS7EmitError(ctx, cb, user, tuple, quality, ms, pduRef, 0u, 0u, 0u,
                          0u, 0u, 0u, 0u, errorCode, errorClass, 0u);
    ctx->framesOk++;
}

static inline void netSnifferS7HandleJob(NetSnifferS7Ctx* ctx,
                                         const NetSnifferTuple* tuple,
                                         uint8_t quality, uint32_t ms,
                                         uint16_t pduRef, const uint8_t* param,
                                         size_t paramLen, const uint8_t* data,
                                         size_t dataLen, NetSnifferObsCb cb,
                                         void* user) {
    if (paramLen < 1u) {
        netSnifferS7Reject(ctx, NET_SNIFFER_S7_REJ_JOB);
        return;
    }
    uint8_t functionCode = param[0];
    if (functionCode == NET_SNIFFER_S7_FUNC_SETUP) {
        if (paramLen != 8u || dataLen != 0u) {
            netSnifferS7Reject(ctx, NET_SNIFFER_S7_REJ_JOB);
            return;
        }
        NetSnifferS7Pending pending;
        memset(&pending, 0, sizeof(pending));
        pending.ms = ms;
        pending.pduRef = pduRef;
        pending.used = 1u;
        pending.functionCode = functionCode;
        pending.itemCount = 0u;
        netSnifferS7StorePending(ctx, &pending);
        ctx->framesOk++;
        return;
    }
    if (functionCode != NET_SNIFFER_S7_FUNC_READ_VAR &&
        functionCode != NET_SNIFFER_S7_FUNC_WRITE_VAR) {
        ctx->framesUnsupported++;
        return;
    }
    if (paramLen < 2u) {
        netSnifferS7Reject(ctx, NET_SNIFFER_S7_REJ_JOB);
        return;
    }
    uint8_t itemCount = param[1];
    if (itemCount == 0u || itemCount > NET_SNIFFER_S7_ITEMS_MAX) {
        netSnifferS7Reject(ctx, NET_SNIFFER_S7_REJ_JOB);
        return;
    }
    if (paramLen != (size_t)(2u + (size_t)itemCount * 12u)) {
        netSnifferS7Reject(ctx, NET_SNIFFER_S7_REJ_JOB);
        return;
    }
    NetSnifferS7Pending pending;
    memset(&pending, 0, sizeof(pending));
    pending.ms = ms;
    pending.pduRef = pduRef;
    pending.functionCode = functionCode;
    pending.itemCount = itemCount;
    for (uint8_t i = 0u; i < itemCount; ++i) {
        if (!netSnifferS7ParseVarSpec(param + 2u + (size_t)i * 12u,
                                      &pending.items[i])) {
            netSnifferS7Reject(ctx, NET_SNIFFER_S7_REJ_JOB);
            return;
        }
    }

    if (functionCode == NET_SNIFFER_S7_FUNC_READ_VAR) {
        if (dataLen != 0u) {
            netSnifferS7Reject(ctx, NET_SNIFFER_S7_REJ_JOB_READ);
            return;
        }
        netSnifferS7StorePending(ctx, &pending);
        ctx->framesOk++;
        return;
    }

    // Write Var Job: parameter specs followed by data items
    // [0x00, transportSize, length2, payload...] (odd payload padded to even).
    const uint8_t* itemData[NET_SNIFFER_S7_ITEMS_MAX];
    size_t itemBytes[NET_SNIFFER_S7_ITEMS_MAX];
    memset(itemData, 0, sizeof(itemData));
    memset(itemBytes, 0, sizeof(itemBytes));
    size_t at = 0u;
    for (uint8_t i = 0u; i < itemCount; ++i) {
        if (at + 4u > dataLen) {
            netSnifferS7Reject(ctx, NET_SNIFFER_S7_REJ_JOB_WRITE);
            return;
        }
        if (data[at] != 0x00u) {
            netSnifferS7Reject(ctx, NET_SNIFFER_S7_REJ_JOB_WRITE);
            return;
        }
        uint8_t ts = data[at + 1u];
        uint16_t lengthField = netSnifferS7Be16(data + at + 2u);
        uint32_t bytes = netSnifferS7DataBytes(ts, lengthField);
        uint32_t expected = netSnifferS7RequestBytes(
            pending.items[i].transportSize, pending.items[i].length);
        if (bytes == 0u || bytes != expected ||
            at + 4u + (size_t)bytes > dataLen) {
            netSnifferS7Reject(ctx, NET_SNIFFER_S7_REJ_JOB_WRITE);
            return;
        }
        itemData[i] = data + at + 4u;
        itemBytes[i] = (size_t)bytes;
        at += 4u + (size_t)bytes;
        if ((bytes & 1u) != 0u && at < dataLen) at++;
    }
    if (at != dataLen) {
        netSnifferS7Reject(ctx, NET_SNIFFER_S7_REJ_JOB_WRITE);
        return;
    }
    netSnifferS7StorePending(ctx, &pending);
    for (uint8_t i = 0u; i < itemCount; ++i) {
        const NetSnifferS7Item& it = pending.items[i];
        netSnifferS7EmitValueBytes(ctx, cb, user, tuple, quality, ms, pduRef,
                                   functionCode, NET_SNIFFER_OBS_S7_WRITE_VAR, i,
                                   itemCount, it.area, it.dbNumber, it.transportSize,
                                   it.byteOffset, itemData[i], itemBytes[i], 1u);
    }
    ctx->framesOk++;
}

static inline void netSnifferS7HandleAckData(NetSnifferS7Ctx* ctx,
                                             const NetSnifferTuple* tuple,
                                             uint8_t quality, uint32_t ms,
                                             uint16_t pduRef, uint8_t errorClass,
                                             uint8_t errorCode, const uint8_t* param,
                                             size_t paramLen, const uint8_t* data,
                                             size_t dataLen, NetSnifferObsCb cb,
                                             void* user) {
    if (errorClass != 0u || errorCode != 0u) {
        netSnifferS7HandleHeaderError(ctx, tuple, quality, ms, pduRef, errorClass,
                                      errorCode, cb, user);
        return;
    }
    int idx = netSnifferS7FindPending(ctx, pduRef);
    if (idx < 0) {
        ctx->unmatched++;
        return;
    }
    NetSnifferS7Pending pending = ctx->pending[idx];
    netSnifferS7RemovePending(ctx, idx);
    if (paramLen < 1u || param[0] != pending.functionCode) {
        netSnifferS7Reject(ctx, NET_SNIFFER_S7_REJ_ACK);
        return;
    }

    if (pending.functionCode == NET_SNIFFER_S7_FUNC_SETUP) {
        if (paramLen != 8u || dataLen != 0u) {
            netSnifferS7Reject(ctx, NET_SNIFFER_S7_REJ_ACK);
            return;
        }
        uint16_t negotiatedPdu = netSnifferS7Be16(param + 6u);
        netSnifferS7EmitObservation(ctx, cb, user, tuple, quality, ms, pduRef,
                                    pending.functionCode, NET_SNIFFER_OBS_S7_SETUP,
                                    0u, 0u, 0u, 0u, 0u, 0u, 0u,
                                    (uint32_t)negotiatedPdu, 0u, 0u, 1u);
        ctx->setupFrames++;
        ctx->framesOk++;
        return;
    }

    if (pending.functionCode == NET_SNIFFER_S7_FUNC_READ_VAR) {
        if (paramLen != 2u || param[1] != pending.itemCount) {
            netSnifferS7Reject(ctx, NET_SNIFFER_S7_REJ_ACK_READ);
            return;
        }
        size_t at = 0u;
        for (uint8_t i = 0u; i < pending.itemCount; ++i) {
            if (at + 4u > dataLen) {
                netSnifferS7Reject(ctx, NET_SNIFFER_S7_REJ_ACK_READ);
                return;
            }
            uint8_t code = data[at];
            uint8_t ts = data[at + 1u];
            uint16_t lengthField = netSnifferS7Be16(data + at + 2u);
            at += 4u;
            const NetSnifferS7Item& it = pending.items[i];
            uint32_t bytes = netSnifferS7DataBytes(ts, lengthField);
            if (code != 0xFFu) {
                if (bytes > 0u) {
                    if (at + (size_t)bytes > dataLen) {
                        netSnifferS7Reject(ctx, NET_SNIFFER_S7_REJ_ACK_READ);
                        return;
                    }
                    at += (size_t)bytes;
                    if ((bytes & 1u) != 0u && at < dataLen) at++;
                }
                netSnifferS7EmitError(ctx, cb, user, tuple, quality, ms, pduRef,
                                      pending.functionCode, i, pending.itemCount,
                                      it.area, it.dbNumber, it.transportSize,
                                      it.byteOffset, code, 0u, 1u);
                continue;
            }
            uint32_t expected = netSnifferS7RequestBytes(it.transportSize, it.length);
            if (bytes == 0u || bytes != expected ||
                at + (size_t)bytes > dataLen) {
                netSnifferS7Reject(ctx, NET_SNIFFER_S7_REJ_ACK_READ);
                return;
            }
            netSnifferS7EmitValueBytes(ctx, cb, user, tuple, quality, ms, pduRef,
                                       pending.functionCode,
                                       NET_SNIFFER_OBS_S7_READ_VAR, i,
                                       pending.itemCount, it.area, it.dbNumber, ts,
                                       it.byteOffset, data + at, (size_t)bytes, 1u);
            at += (size_t)bytes;
            if ((bytes & 1u) != 0u && at < dataLen) at++;
        }
        if (at != dataLen) netSnifferS7Reject(ctx, NET_SNIFFER_S7_REJ_ACK_READ);
        ctx->framesOk++;
        return;
    }

    if (pending.functionCode == NET_SNIFFER_S7_FUNC_WRITE_VAR) {
        if (paramLen != 2u || param[1] != pending.itemCount ||
            dataLen != pending.itemCount) {
            netSnifferS7Reject(ctx, NET_SNIFFER_S7_REJ_ACK_WRITE);
            return;
        }
        for (uint8_t i = 0u; i < pending.itemCount; ++i) {
            uint8_t code = data[i];
            if (code == 0xFFu) continue;
            const NetSnifferS7Item& it = pending.items[i];
            netSnifferS7EmitError(ctx, cb, user, tuple, quality, ms, pduRef,
                                  pending.functionCode, i, pending.itemCount,
                                  it.area, it.dbNumber, it.transportSize,
                                  it.byteOffset, code, 0u, 1u);
        }
        ctx->framesOk++;
        return;
    }

    ctx->framesUnsupported++;
}

// --- S7CommPlus value decoding (subset: scalar TLVs in notifications) -----
static inline bool netSnifferS7pVarUint(const uint8_t* d, size_t len, size_t* pos,
                                        uint8_t maxOctets, uint64_t* out) {
    uint64_t v = 0u;
    for (uint8_t i = 0u; i < maxOctets; ++i) {
        if (*pos >= len) return false;
        const uint8_t b = d[(*pos)++];
        v = (v << 7) | (uint64_t)(b & 0x7Fu);
        if ((b & 0x80u) == 0u) { *out = v; return true; }
    }
    return false;
}

static inline bool netSnifferS7pVarInt32(const uint8_t* d, size_t len, size_t* pos,
                                         int32_t* out) {
    uint32_t val = 0u;
    for (uint8_t c = 0u; c < 5u; ++c) {
        if (*pos >= len) return false;
        uint8_t o = d[(*pos)++];
        if (c == 0u && (o & 0x40u)) {
            o = (uint8_t)(o & 0xBFu);
            val = 0xFFFFFFC0u;
        } else {
            val <<= 7;
        }
        const bool cont = (o & 0x80u) != 0u;
        o = (uint8_t)(o & 0x7Fu);
        val += (uint32_t)o;
        if (!cont) { *out = (int32_t)val; return true; }
    }
    return false;
}

struct NetSnifferS7pVal {
    uint32_t value32;
    uint8_t  len;
    uint8_t  datatype;
};

static inline bool netSnifferS7pDecodeValue(const uint8_t* d, size_t len, size_t* pos,
                                            NetSnifferS7pVal* out) {
    if (*pos + 2u > len) return false;
    const uint8_t flags = d[(*pos)++];
    const uint8_t dt = d[(*pos)++];
    if (flags & 0x70u) return false;   // arrays / sparse arrays: not decoded
    memset(out, 0, sizeof(*out));
    out->datatype = dt;
    size_t p = *pos;
    switch (dt) {
        case 0x00u:   // NULL
            out->len = 0u;
            break;
        case 0x01u:   // BOOL
        case 0x02u:   // USINT
        case 0x06u:   // SINT
        case 0x0Au:   // BYTE
            if (p + 1u > len) return false;
            out->value32 = d[p];
            out->len = 1u;
            p += 1u;
            break;
        case 0x03u:   // UINT
        case 0x07u:   // INT
        case 0x0Bu:   // WORD
            if (p + 2u > len) return false;
            out->value32 = ((uint32_t)d[p] << 8) | (uint32_t)d[p + 1u];
            out->len = 2u;
            p += 2u;
            break;
        case 0x0Cu:   // DWORD
        case 0x0Eu:   // REAL (raw bits)
        case 0x12u:   // RID
            if (p + 4u > len) return false;
            out->value32 = ((uint32_t)d[p] << 24) | ((uint32_t)d[p + 1u] << 16) |
                           ((uint32_t)d[p + 2u] << 8) | (uint32_t)d[p + 3u];
            out->len = 4u;
            p += 4u;
            break;
        case 0x04u:   // UDINT (varuint32)
        case 0x13u: { // AID (varuint32)
            size_t q = p;
            uint64_t v = 0u;
            if (!netSnifferS7pVarUint(d, len, &q, 5u, &v)) return false;
            out->value32 = (uint32_t)v;
            out->len = (uint8_t)(q - p);
            p = q;
            break;
        }
        case 0x08u: { // DINT (varint32)
            size_t q = p;
            int32_t sv = 0;
            if (!netSnifferS7pVarInt32(d, len, &q, &sv)) return false;
            out->value32 = (uint32_t)sv;
            out->len = (uint8_t)(q - p);
            p = q;
            break;
        }
        case 0x05u:   // ULINT (varuint64)
        case 0x09u:   // LINT (varint64)
        case 0x11u: { // TIMESPAN (varint64)
            size_t q = p;
            uint64_t v = 0u;
            if (!netSnifferS7pVarUint(d, len, &q, 10u, &v)) return false;
            out->value32 = (uint32_t)v;
            out->len = (uint8_t)(q - p);
            p = q;
            break;
        }
        case 0x0Du:   // LWORD
        case 0x0Fu:   // LREAL
        case 0x10u: { // TIMESTAMP (8 bytes fixed)
            if (p + 8u > len) return false;
            uint64_t hi = 0u, lo = 0u;
            for (int i = 0; i < 4; ++i) hi = (hi << 8) | d[p + (size_t)i];
            for (int i = 4; i < 8; ++i) lo = (lo << 8) | d[p + (size_t)i];
            out->value32 = (uint32_t)lo;
            out->len = 8u;
            p += 8u;
            break;
        }
        default:
            return false;   // strings / blob / variant / struct: bail out
    }
    *pos = p;
    return true;
}

// Value list used by notifications: {rc item [value]}* rc=0.
// rc 0x92 = item number as ntohl32, 0x9b = item number as varuint32.
static inline void netSnifferS7pParseValueList(NetSnifferS7Ctx* ctx,
                                                NetSnifferObsCb cb, void* user,
                                                const NetSnifferTuple* tuple,
                                                uint8_t quality, uint32_t ms,
                                                const uint8_t* pdu, size_t bodyEnd,
                                                size_t pos, uint8_t kind) {
    uint8_t itemIdx = 0u;
    while (pos < bodyEnd) {
        const uint8_t rc = pdu[pos++];
        if (rc == 0u) break;
        uint32_t item = 0u;
        if (rc == 0x92u) {
            if (pos + 4u > bodyEnd) break;
            item = ((uint32_t)pdu[pos] << 24) | ((uint32_t)pdu[pos + 1u] << 16) |
                   ((uint32_t)pdu[pos + 2u] << 8) | (uint32_t)pdu[pos + 3u];
            pos += 4u;
        } else if (rc == 0x9bu) {
            uint64_t v = 0u;
            if (!netSnifferS7pVarUint(pdu, bodyEnd, &pos, 4u, &v)) break;
            item = (uint32_t)v;
        } else if (rc == 0x9cu) {
            if (pos + 4u > bodyEnd) break;
            pos += 4u;
            continue;
        } else if (rc == 0x13u || rc == 0x03u) {
            if (pos + 4u > bodyEnd) break;
            pos += 4u;   // access error: item number only
            continue;
        } else {
            break;       // v1 objects or unknown: stop here
        }
        NetSnifferS7pVal v;
        if (!netSnifferS7pDecodeValue(pdu, bodyEnd, &pos, &v)) break;
        netSnifferS7EmitObservation(ctx, cb, user, tuple, quality, ms, 0u, 0u, kind,
                                    itemIdx, 0u, 0u, 0u, v.datatype, item, v.len,
                                    v.value32, 0u, 0u, 1u);
        itemIdx++;
        ctx->s7pValues++;
    }
}

static inline void netSnifferS7pHandleNotification(NetSnifferS7Ctx* ctx,
                                                   NetSnifferObsCb cb, void* user,
                                                   const NetSnifferTuple* tuple,
                                                   uint8_t quality, uint32_t ms,
                                                   const uint8_t* pdu, size_t bodyEnd,
                                                   size_t pos) {
    if (pos + 8u > bodyEnd) return;
    const uint32_t subscr = ((uint32_t)pdu[pos] << 24) | ((uint32_t)pdu[pos + 1u] << 16) |
                            ((uint32_t)pdu[pos + 2u] << 8) | (uint32_t)pdu[pos + 3u];
    pos += 4u;
    const uint16_t unk2 = (uint16_t)(((uint16_t)pdu[pos] << 8) | pdu[pos + 1u]);
    pos += 4u;   // unknown2 + unknown3
    uint64_t tmp = 0u;
    bool seqShort = false;
    if (unk2 == 0x0400u) {
        if (pos + 2u > bodyEnd) return;
        pos += 2u;   // unknown4
        if (subscr < 0x70000000u) seqShort = true;
    }
    if (seqShort) {
        if (pos + 2u > bodyEnd) return;
        pos += 2u;   // seq (uint8) + change counter (uint8)
    } else {
        if (pos + 1u > bodyEnd) return;
        pos += 1u;   // credit tick
        if (!netSnifferS7pVarUint(pdu, bodyEnd, &pos, 5u, &tmp)) return;
        if (pos >= bodyEnd) return;
        const uint8_t ccnt = pdu[pos++];
        if (ccnt == 0u) {
            if (pos + 8u > bodyEnd) return;
            pos += 8u;   // UTC timestamp
            if (pos >= bodyEnd) return;
            pos += 1u;   // change counter (2nd)
        }
    }
    netSnifferS7pParseValueList(ctx, cb, user, tuple, quality, ms, pdu, bodyEnd, pos,
                                NET_SNIFFER_OBS_S7_READ_VAR);
}

// Printable-ASCII runs inside an S7CommPlus body (Explore / GetVarSubStreamed /
// GetMultiVariables carry the HMI symbol names as plain text). First 4 per flow
// slot are kept for diagnostics; real name→id mapping still needs the object tree.
static inline void netSnifferS7pScanStrings(NetSnifferS7Ctx* ctx, const uint8_t* d,
                                            size_t end, size_t pos) {
    if (!ctx || ctx->s7pNameCount >= 4u) return;
    size_t run = 0u, start = 0u;
    for (size_t i = pos; i <= end; ++i) {
        const uint8_t c = (i < end) ? d[i] : 0u;
        const bool printable = (c >= 0x20u && c < 0x7Fu);
        if (printable) {
            if (run == 0u) start = i;
            run++;
            continue;
        }
        if (run >= 4u) {
            const size_t n = run < 23u ? run : 23u;
            memcpy(ctx->s7pNames[ctx->s7pNameCount], d + start, n);
            ctx->s7pNames[ctx->s7pNameCount][n] = '\0';
            ctx->s7pNameCount++;
        }
        run = 0u;
        if (ctx->s7pNameCount >= 4u) break;
    }
}

static inline void netSnifferS7pEmitValue(NetSnifferS7Ctx* ctx, NetSnifferObsCb cb,
                                           void* user, const NetSnifferTuple* tuple,
                                           uint8_t quality, uint32_t ms, uint8_t kind,
                                           uint32_t item, const NetSnifferS7pVal* v,
                                           uint8_t area = 0u, uint16_t db = 0u,
                                           uint32_t off = 0u) {
    netSnifferS7EmitObservation(ctx, cb, user, tuple, quality, ms, 0u, 0u, kind,
                                0u, 0u, area, db, v->datatype, off, v->len,
                                v->value32, 0u, 0u, 1u);
    ctx->s7pValues++;
}

// Request SetVariable (0x04F2): objId(4) | varuint count | ids (varuint; 0 = varuint len)
// followed by one value TLV.
static inline void netSnifferS7pHandleRequestSetVar(NetSnifferS7Ctx* ctx,
                                                    NetSnifferObsCb cb, void* user,
                                                    const NetSnifferTuple* tuple,
                                                    uint8_t quality, uint32_t ms,
                                                    const uint8_t* pdu, size_t bodyEnd,
                                                    size_t pos) {
    if (pos + 4u > bodyEnd) return;
    pos += 4u;                                   // object id
    uint64_t cnt = 0u;
    if (!netSnifferS7pVarUint(pdu, bodyEnd, &pos, 4u, &cnt)) return;
    if (cnt == 0u || cnt > 32u) return;
    uint32_t itemId = 0u;
    for (uint64_t i = 0u; i < cnt; ++i) {
        uint64_t id = 0u;
        if (!netSnifferS7pVarUint(pdu, bodyEnd, &pos, 4u, &id)) return;
        if (id == 0u) {
            uint64_t rawLen = 0u;
            if (!netSnifferS7pVarUint(pdu, bodyEnd, &pos, 4u, &rawLen)) return;
            if (++i >= cnt) break;               // pair counts as two entries
        } else if (itemId == 0u) {
            itemId = (uint32_t)id;
        }
    }
    NetSnifferS7pVal v;
    if (!netSnifferS7pDecodeValue(pdu, bodyEnd, &pos, &v)) return;
    netSnifferS7pEmitValue(ctx, cb, user, tuple, quality, ms,
                           NET_SNIFFER_OBS_S7_WRITE_VAR, itemId, &v, 0u, 0u, itemId);
}

// Skip one item address TLV (crc, area/id, lid_nest_depth, sub-id, LIDs...)
// as decoded by the reference dissector s7commp_decode_item_address().
// Decode one item address TLV (crc, area/id, lid_nest_depth, sub-id, LIDs).
// Writes the DB number (0 when not a DB area) and the LID (symbol-local id, or
// the start offset for ClassicBlob absolute addressing) into *outDb / *outLid.
static inline bool netSnifferS7pDecodeItemAddress(const uint8_t* pdu, size_t end, size_t* pos,
                                                  uint32_t* outDb, uint32_t* outLid) {
    if (outDb) *outDb = 0u;
    if (outLid) *outLid = 0u;
    uint64_t crc = 0u, idv = 0u, depth = 0u, sub = 0u;
    if (!netSnifferS7pVarUint(pdu, end, pos, 5u, &crc)) return false;
    if (!netSnifferS7pVarUint(pdu, end, pos, 5u, &idv)) return false;
    if (!netSnifferS7pVarUint(pdu, end, pos, 5u, &depth)) return false;
    if (!netSnifferS7pVarUint(pdu, end, pos, 5u, &sub)) return false;
    (void)sub;
    const bool isDb = (idv >= 0x8a0e0000ull && idv <= 0x8a0effffull);
    const bool isIqmct = (idv >= 80ull && idv <= 84ull);
    const bool classicBlob = (crc == 0u) && (isDb || isIqmct);
    if (isDb && outDb) *outDb = (uint32_t)(idv & 0xffffull);
    if (depth > 1u) {
        uint64_t lidCnt = 2u;
        if (classicBlob) {
            size_t peek = *pos;
            uint64_t first = 0u;
            if (!netSnifferS7pVarUint(pdu, end, &peek, 5u, &first)) return false;
            if (first == 3u) {
                *pos = peek;
                lidCnt = 3u;
                uint64_t v = 0u;
                if (!netSnifferS7pVarUint(pdu, end, pos, 5u, &v)) return false; // start offset
                if (outLid) *outLid = (uint32_t)v;
                lidCnt = 4u;
                if (!netSnifferS7pVarUint(pdu, end, pos, 5u, &v)) return false; // byte count
                lidCnt = 5u;
                if (depth >= lidCnt) {
                    if (!netSnifferS7pVarUint(pdu, end, pos, 5u, &v)) return false; // bit offset
                    lidCnt = 6u;
                }
            }
        }
        for (; lidCnt <= depth; ++lidCnt) {
            uint64_t v = 0u;
            if (!netSnifferS7pVarUint(pdu, end, pos, 5u, &v)) return false;
            if (lidCnt == 2u && outLid) *outLid = (uint32_t)v;
        }
    }
    return true;
}

static inline bool netSnifferS7pSkipItemAddress(const uint8_t* pdu, size_t end, size_t* pos) {
    return netSnifferS7pDecodeItemAddress(pdu, end, pos, nullptr, nullptr);
}

// Request SetMultiVariables (0x0542): link-id(4) | item_count | n_fields | item addresses
// | then item_count x (varuint itemnumber + value TLV). Writes become observations.
static inline void netSnifferS7pHandleRequestSetMultiVar(NetSnifferS7Ctx* ctx,
                                                         NetSnifferObsCb cb, void* user,
                                                         const NetSnifferTuple* tuple,
                                                         uint8_t quality, uint32_t ms,
                                                         const uint8_t* pdu, size_t end,
                                                         size_t pos) {
    if (pos + 4u > end) return;
    const uint32_t link = ((uint32_t)pdu[pos] << 24) | ((uint32_t)pdu[pos + 1u] << 16) |
                          ((uint32_t)pdu[pos + 2u] << 8) | (uint32_t)pdu[pos + 3u];
    pos += 4u;
    uint64_t itemCount = 0u;
    if (!netSnifferS7pVarUint(pdu, end, &pos, 5u, &itemCount)) return;
    if (itemCount == 0u || itemCount > 64u) return;
    if (link == 0u) {
        uint64_t nfields = 0u;
        if (!netSnifferS7pVarUint(pdu, end, &pos, 5u, &nfields)) return;
        for (uint64_t i = 0u; i < itemCount; ++i) {
            if (!netSnifferS7pSkipItemAddress(pdu, end, &pos)) return;
        }
    } else {
        uint64_t addrCount = 0u;
        if (!netSnifferS7pVarUint(pdu, end, &pos, 5u, &addrCount)) return;
        if (addrCount > 256u) return;
        for (uint64_t i = 0u; i < addrCount; ++i) {
            uint64_t id = 0u;
            if (!netSnifferS7pVarUint(pdu, end, &pos, 5u, &id)) return;
        }
    }
    for (uint64_t i = 0u; i < itemCount; ++i) {
        uint64_t itemno = 0u;
        if (!netSnifferS7pVarUint(pdu, end, &pos, 5u, &itemno)) return;
        if (itemno == 0u) break;
        NetSnifferS7pVal v;
        if (!netSnifferS7pDecodeValue(pdu, end, &pos, &v)) return;
        netSnifferS7pEmitValue(ctx, cb, user, tuple, quality, ms,
                               NET_SNIFFER_OBS_S7_WRITE_VAR, (uint32_t)itemno, &v,
                               0u, 0u, (uint32_t)itemno);
    }
}

// Request GetMultiVariables (0x054C): link-id(4) | item_count | n_fields | item addresses.
// No values here (the response carries them); parsed only to keep the counters honest.
static inline void netSnifferS7pHandleRequestMultiVar(NetSnifferS7Ctx* ctx,
                                                      const uint8_t* pdu, size_t end,
                                                      size_t pos) {
    if (ctx && !ctx->s7pReqSampleSet && end > pos) {
        size_t n = end - pos;
        if (n > sizeof(ctx->s7pReqSample)) n = sizeof(ctx->s7pReqSample);
        memcpy(ctx->s7pReqSample, pdu + pos, n);
        ctx->s7pReqSampleLen = (uint8_t)n;
        ctx->s7pReqSampleSet = 1u;
    }
    if (pos + 4u > end) return;
    const uint32_t link = ((uint32_t)pdu[pos] << 24) | ((uint32_t)pdu[pos + 1u] << 16) |
                          ((uint32_t)pdu[pos + 2u] << 8) | (uint32_t)pdu[pos + 3u];
    pos += 4u;
    uint64_t itemCount = 0u;
    if (!netSnifferS7pVarUint(pdu, end, &pos, 5u, &itemCount)) return;
    if (itemCount == 0u || itemCount > 256u) return;
    if (link == 0u) {
        uint64_t nfields = 0u;
        if (!netSnifferS7pVarUint(pdu, end, &pos, 5u, &nfields)) return;
        for (uint64_t i = 0u; i < itemCount; ++i) {
            uint32_t db = 0u, lid = 0u;
            if (!netSnifferS7pDecodeItemAddress(pdu, end, &pos, &db, &lid)) return;
            if (ctx && i < 64u) { ctx->s7pItemDb[i] = db; ctx->s7pItemLid[i] = lid; }
        }
        if (ctx) ctx->s7pItemMapCount = (uint8_t)(itemCount < 64u ? itemCount : 64u);
    } else {
        uint64_t addrCount = 0u;
        if (!netSnifferS7pVarUint(pdu, end, &pos, 5u, &addrCount)) return;
        if (addrCount > 256u) return;
        for (uint64_t i = 0u; i < addrCount; ++i) {
            uint64_t id = 0u;
            if (!netSnifferS7pVarUint(pdu, end, &pos, 5u, &id)) return;
            if (ctx && i < 64u) { ctx->s7pItemDb[i] = 0u; ctx->s7pItemLid[i] = (uint32_t)id; }
        }
        if (ctx) ctx->s7pItemMapCount = (uint8_t)(addrCount < 64u ? addrCount : 64u);
    }
}

// Response GetMultiVariables (0x054C): returnvalue (varuint64) then an
// item-number value list (varuint item, value TLV, terminated by item 0).
static inline void netSnifferS7pHandleResponseMultiVar(NetSnifferS7Ctx* ctx,
                                                       NetSnifferObsCb cb, void* user,
                                                       const NetSnifferTuple* tuple,
                                                       uint8_t quality, uint32_t ms,
                                                       const uint8_t* pdu, size_t bodyEnd,
                                                       size_t pos) {
    uint64_t rv = 0u;
    if (!netSnifferS7pVarUint(pdu, bodyEnd, &pos, 10u, &rv)) return;
    while (pos < bodyEnd) {
        uint64_t item = 0u;
        if (!netSnifferS7pVarUint(pdu, bodyEnd, &pos, 4u, &item)) break;
        if (item == 0u) break;
        NetSnifferS7pVal v;
        if (!netSnifferS7pDecodeValue(pdu, bodyEnd, &pos, &v)) break;
        uint8_t area = 0u;
        uint16_t db = 0u;
        uint32_t off = (uint32_t)item;
        if (ctx && item >= 1u && item <= ctx->s7pItemMapCount) {
            const uint32_t mdb = ctx->s7pItemDb[item - 1u];
            const uint32_t mlid = ctx->s7pItemLid[item - 1u];
            if (mdb > 0u && mdb <= 0xFFFFu) { db = (uint16_t)mdb; area = 0x84u; }
            off = mlid;
        }
        netSnifferS7pEmitValue(ctx, cb, user, tuple, quality, ms,
                               NET_SNIFFER_OBS_S7_READ_VAR, (uint32_t)item, &v, area, db, off);
    }
}

// S7CommPlus frame header (after TPKT/COTP): 72 | version | len(2) |
// [V3: digestlen(1)=0x20 + 32-byte digest] | opcode | rsv(2) | function(2) |
// rsv(2) | seq(2) | [session(4) on requests] | flags | body | trailer.
static inline void netSnifferS7PlusHandleFrame(NetSnifferS7Ctx* ctx,
                                                const NetSnifferTuple* tuple,
                                                uint8_t quality, uint32_t ms,
                                                const uint8_t* pdu, size_t pduLen,
                                                NetSnifferObsCb cb, void* user) {
    if (!ctx || !pdu || pduLen < 4u) return;
    ctx->s7pTotal++;
    if (!ctx->s7pHasSample) {
        size_t n = pduLen < sizeof(ctx->s7pSample) ? pduLen : sizeof(ctx->s7pSample);
        memcpy(ctx->s7pSample, pdu, n);
        ctx->s7pSampleLen = (uint8_t)n;
        ctx->s7pHasSample = 1u;
    }
    const uint8_t version = pdu[1];
    if (version == 0xFEu) { ctx->s7pKeepalive++; return; }
    if (version == 0x01u) ctx->s7pV1++;
    else if (version == 0x02u) ctx->s7pV2++;
    else if (version == 0x03u) ctx->s7pV3++;
    else if (version == 0x20u) ctx->s7pOther++;
    else { ctx->s7pMalformed++; return; }

    const bool hasTrailer = pduLen >= 8u && pdu[pduLen - 4u] == 0x72u;
    const size_t bodyEnd = hasTrailer ? (pduLen - 4u) : pduLen;
    size_t off = 4u;
    if (version == 0x03u) {
        if (pduLen <= 5u) { ctx->s7pMalformed++; return; }
        if (pdu[4] != 0x20u) { ctx->s7pContinuation++; return; }
        off = 5u + 0x20u;
    }
    if (off + 1u > bodyEnd) { ctx->s7pMalformed++; return; }
    const uint8_t opcode = pdu[off];
    if (opcode == 0x31u || opcode == 0x32u || opcode == 0x02u) {
        if (off + 9u > bodyEnd) { ctx->s7pMalformed++; return; }
        const uint16_t func = netSnifferS7Be16(pdu + off + 3u);
        if (opcode == 0x31u) ctx->s7pRequests++;
        else ctx->s7pResponses++;
        const int idx = netSnifferS7PFunctionIndex(func);
        if (idx >= 0) ctx->s7pFuncs[idx]++;
        else ctx->s7pFuncsUnknown++;
        if (idx < 0 && ctx && !ctx->s7pUnkSampleSet && off + 9u <= bodyEnd) {
            size_t n = bodyEnd - (off + 9u);
            if (n > sizeof(ctx->s7pUnkSample)) n = sizeof(ctx->s7pUnkSample);
            memcpy(ctx->s7pUnkSample, pdu + off + 9u, n);
            ctx->s7pUnkSampleLen = (uint8_t)n;
            ctx->s7pUnkSampleSet = 1u;
        }
        size_t bodyPos = off + 9u;
        if (opcode == 0x31u) bodyPos += 4u;   // session id on requests
        bodyPos += 1u;                        // transport flags
        if (bodyPos < bodyEnd) {
            netSnifferS7pScanStrings(ctx, pdu, bodyEnd, bodyPos);
            if (opcode == 0x31u && func == 0x04F2u) {
                netSnifferS7pHandleRequestSetVar(ctx, cb, user, tuple, quality, ms,
                                                 pdu, bodyEnd, bodyPos);
            } else if (opcode == 0x31u && func == 0x0542u) {
                netSnifferS7pHandleRequestSetMultiVar(ctx, cb, user, tuple, quality, ms,
                                                      pdu, bodyEnd, bodyPos);
            } else if (opcode == 0x31u && func == 0x054Cu) {
                netSnifferS7pHandleRequestMultiVar(ctx, pdu, bodyEnd, bodyPos);
            } else if ((opcode == 0x32u || opcode == 0x02u) && func == 0x054Cu) {
                netSnifferS7pHandleResponseMultiVar(ctx, cb, user, tuple, quality, ms,
                                                    pdu, bodyEnd, bodyPos);
            }
        }
        return;
    }
    if (opcode == 0x33u) {
        ctx->s7pNotifications++;
        netSnifferS7pHandleNotification(ctx, cb, user, tuple, quality, ms, pdu,
                                        bodyEnd, off + 1u);
        return;
    }
    ctx->s7pContinuation++;
}

static inline void netSnifferS7HandleFrame(NetSnifferS7Ctx* ctx,
                                            const NetSnifferTuple* tuple,
                                            uint8_t quality, uint32_t ms,
                                            const uint8_t* frame, size_t frameLen,
                                            NetSnifferObsCb cb, void* user) {
    if (!ctx || !tuple || !frame || frameLen < 7u ||
        frameLen > NET_SNIFFER_S7_FRAME_MAX) {
        return;
    }
    ctx->curFrameLen = (uint8_t)(frameLen < sizeof(ctx->curFrame)
                                 ? frameLen : sizeof(ctx->curFrame));
    memcpy(ctx->curFrame, frame, ctx->curFrameLen);
    if (frame[0] != 0x03u || frame[1] != 0x00u) {
        netSnifferS7Reject(ctx, NET_SNIFFER_S7_REJ_TPKT);
        return;
    }
    uint8_t cotpType = frame[5];
    if (cotpType == 0xE0u || cotpType == 0xD0u) {
        ctx->cotpFrames++;
        ctx->framesOk++;
        return;
    }
    if (cotpType != 0xF0u || frame[4] != 0x02u) {
        netSnifferS7Reject(ctx, NET_SNIFFER_S7_REJ_COTP);
        return;
    }
    if (frame[6] != 0x80u) {
        ctx->framesUnsupported++;   // COTP segmentation (EOT=0) not decoded yet
        return;
    }
    const uint8_t* pdu = frame + 7;
    size_t pduLen = frameLen - 7u;
    if (pduLen >= 4u && pdu[0] == 0x72u) {
        netSnifferS7PlusHandleFrame(ctx, tuple, quality, ms, pdu, pduLen, cb, user);
        return;
    }
    if (pduLen < 10u || pdu[0] != NET_SNIFFER_S7_PROTO_ID) {
        netSnifferS7Reject(ctx, NET_SNIFFER_S7_REJ_PDU);
        return;
    }
    uint8_t rosctr = pdu[1];
    if (rosctr == NET_SNIFFER_S7_ROSCTR_USERDATA) {
        ctx->framesUnsupported++;
        return;
    }
    if (rosctr != NET_SNIFFER_S7_ROSCTR_JOB &&
        rosctr != NET_SNIFFER_S7_ROSCTR_ACK &&
        rosctr != NET_SNIFFER_S7_ROSCTR_ACK_DATA) {
        ctx->framesUnsupported++;
        return;
    }
    if (rosctr == NET_SNIFFER_S7_ROSCTR_ACK) {
        ctx->framesUnsupported++;
        return;
    }
    size_t headerLen = (rosctr == NET_SNIFFER_S7_ROSCTR_ACK_DATA) ? 12u : 10u;
    if (pduLen < headerLen) {
        netSnifferS7Reject(ctx, NET_SNIFFER_S7_REJ_HDRLEN);
        return;
    }
    uint16_t pduRef = netSnifferS7Be16(pdu + 4);
    uint16_t paramLen = netSnifferS7Be16(pdu + 6);
    uint16_t dataLen = netSnifferS7Be16(pdu + 8);
    if ((size_t)headerLen + (size_t)paramLen + (size_t)dataLen != pduLen) {
        netSnifferS7Reject(ctx, NET_SNIFFER_S7_REJ_LENMATCH);
        return;
    }
    const uint8_t* param = pdu + headerLen;
    const uint8_t* data = param + paramLen;
    if (rosctr == NET_SNIFFER_S7_ROSCTR_JOB) {
        netSnifferS7HandleJob(ctx, tuple, quality, ms, pduRef, param, paramLen,
                              data, dataLen, cb, user);
        return;
    }
    uint8_t errorClass = pdu[10];
    uint8_t errorCode = pdu[11];
    netSnifferS7HandleAckData(ctx, tuple, quality, ms, pduRef, errorClass, errorCode,
                              param, paramLen, data, dataLen, cb, user);
}

static inline bool netSnifferS7TpktPrefix4(const uint8_t* buf) {
    return buf[0] == 0x03u && buf[1] == 0x00u;
}

static inline bool netSnifferS7TpktHeader7(const uint8_t* buf) {
    if (!netSnifferS7TpktPrefix4(buf)) return false;
    uint16_t frameLen = netSnifferS7Be16(buf + 2);
    if (frameLen < 7u || frameLen > NET_SNIFFER_S7_FRAME_MAX) return false;
    uint8_t cotpType = buf[5];
    if (cotpType == 0xF0u) {
        if (buf[4] != 0x02u) return false;
        if (buf[6] != 0x80u && buf[6] != 0x00u) return false;
        if (frameLen < 7u + 10u) return false;
    } else if (cotpType == 0xE0u || cotpType == 0xD0u) {
        // COTP CR/CC: only TPKT length sanity applies.
    } else {
        return false;
    }
    return true;
}

static inline void netSnifferS7Feed(NetSnifferS7Ctx* ctx,
                                    const NetSnifferTuple* tuple,
                                    uint8_t flowDirection, const uint8_t* data,
                                    size_t len, uint32_t ms, uint8_t quality,
                                    uint8_t discontinuity,
                                    NetSnifferObsCb cb, void* user) {
    if (!ctx || !tuple || !data || len == 0u) return;
    uint8_t fromServer = netSnifferS7IsFromServer(tuple, flowDirection) ? 1u : 0u;
    NetSnifferS7Dir* dir = &ctx->dir[fromServer ? 1 : 0];

    if (discontinuity || quality != NET_SNIFFER_QUALITY_OK) {
        if (discontinuity && dir->len > 0u) dir->len = 0u;
        dir->forcePartial = 1u;
    }

    while (len > 0u) {
        if (dir->len < 4u) {
            size_t need = 4u - dir->len;
            size_t take = len < need ? len : need;
            memcpy(dir->buf + dir->len, data, take);
            dir->len = (uint16_t)(dir->len + take);
            data += take;
            len -= take;
            if (dir->len < 4u) break;
        }
        if (!netSnifferS7TpktPrefix4(dir->buf)) {
            memmove(dir->buf, dir->buf + 1, (size_t)dir->len - 1u);
            dir->len--;
            dir->forcePartial = 1u;
            ctx->resyncSkips++;
            continue;
        }
        if (dir->len < 7u) {
            size_t need = 7u - dir->len;
            size_t take = len < need ? len : need;
            memcpy(dir->buf + dir->len, data, take);
            dir->len = (uint16_t)(dir->len + take);
            data += take;
            len -= take;
            if (dir->len < 7u) break;
        }
        if (!netSnifferS7TpktHeader7(dir->buf)) {
            memmove(dir->buf, dir->buf + 1, (size_t)dir->len - 1u);
            dir->len--;
            dir->forcePartial = 1u;
            ctx->resyncSkips++;
            continue;
        }
        uint16_t frameLen = netSnifferS7Be16(dir->buf + 2);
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
        netSnifferS7HandleFrame(ctx, tuple, frameQuality, ms, dir->buf, frameLen,
                                cb, user);
        if (dir->len > frameLen) {
            memmove(dir->buf, dir->buf + frameLen, (size_t)dir->len - frameLen);
        }
        dir->len = (uint16_t)(dir->len - frameLen);
        dir->forcePartial = 0u;
    }
}

// Runtime wrapper (PSRAM parser-context pool) implemented in net_sniffer_s7.cpp.
bool netSnifferS7RuntimeBegin();
void netSnifferS7RuntimeEnd();
void netSnifferS7RuntimeReset();
void netSnifferS7RuntimeResetSlot(uint32_t slot);
void netSnifferS7RuntimeFeed(uint32_t slot, const NetSnifferTuple* tuple,
                              uint8_t flowDirection, const uint8_t* data,
                              size_t len, uint32_t ms, uint8_t quality,
                              uint8_t discontinuity, NetSnifferObsCb cb,
                              void* user);
