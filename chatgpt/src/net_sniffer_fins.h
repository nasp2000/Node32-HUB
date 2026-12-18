#pragma once
// net_sniffer_fins.h — passive Omron FINS/TCP decoder (read/write memory area,
// word/bit items, stream reassembly per TCP direction, SID request/response
// correlation). Pure, host-testable inline logic.

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "net_sniffer_proto.h"

#define NET_SNIFFER_FINS_MAGIC_LEN      4u
#define NET_SNIFFER_FINS_FRAME_MAX      512u
#define NET_SNIFFER_FINS_PENDING_MAX    8u
#define NET_SNIFFER_FINS_MAX_WORDS      32u
#define NET_SNIFFER_FINS_CMD_READ       0x0101u
#define NET_SNIFFER_FINS_CMD_WRITE      0x0102u

enum NetSnifferFinsResult : uint8_t {
    NET_SNIFFER_FINS_NONE        = 0,
    NET_SNIFFER_FINS_UNSUPPORTED = 1
};

struct NetSnifferFinsDetection {
    uint8_t detected;
    uint8_t unsupported;   // kept 0: FINS is decoded now
    uint8_t matchedPort;
    uint8_t matchedHeader;
};

struct NetSnifferFinsPending {
    uint8_t  used;
    uint8_t  sid;
    uint8_t  dir;
    uint8_t  area;
    uint8_t  bit;
    uint16_t addr;
    uint16_t count;
    uint32_t ms;
};

struct NetSnifferFinsDirBuf {
    uint8_t  buf[NET_SNIFFER_FINS_FRAME_MAX];
    uint16_t len;
};

struct NetSnifferFinsCtx {
    NetSnifferFinsDirBuf dir[2];
    NetSnifferFinsPending pending[NET_SNIFFER_FINS_PENDING_MAX];
    uint32_t frames;
    uint32_t malformed;
    uint32_t resyncSkips;
};

typedef void (*NetSnifferFinsObsCb)(void* user, const NetSnifferObservation* obs);

static inline bool netSnifferFinsDetectPort(const NetSnifferTuple* tuple) {
    if (!tuple) return false;
    return tuple->srcPort == NET_SNIFFER_FINS_PORT ||
           tuple->dstPort == NET_SNIFFER_FINS_PORT;
}

static inline bool netSnifferFinsDetectHeader(const uint8_t* data, size_t len) {
    if (!data || len < NET_SNIFFER_FINS_MAGIC_LEN) return false;
    return data[0] == (uint8_t)'F' && data[1] == (uint8_t)'I' &&
           data[2] == (uint8_t)'N' && data[3] == (uint8_t)'S';
}

static inline NetSnifferFinsDetection netSnifferFinsProbe(const NetSnifferTuple* tuple,
                                                           const uint8_t* data,
                                                           size_t len) {
    NetSnifferFinsDetection out;
    memset(&out, 0, sizeof(out));
    out.matchedPort = netSnifferFinsDetectPort(tuple) ? 1u : 0u;
    out.matchedHeader = netSnifferFinsDetectHeader(data, len) ? 1u : 0u;
    out.detected = (out.matchedPort || out.matchedHeader) ? 1u : 0u;
    return out;
}

static inline void netSnifferFinsCtxInit(NetSnifferFinsCtx* ctx) {
    if (ctx) memset(ctx, 0, sizeof(*ctx));
}

static inline uint16_t netSnifferFinsBe16(const uint8_t* p) {
    return (uint16_t)(((uint16_t)p[0] << 8) | p[1]);
}

static inline uint32_t netSnifferFinsBe32(const uint8_t* p) {
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) |
           ((uint32_t)p[2] << 8) | (uint32_t)p[3];
}

static inline NetSnifferFinsPending* netSnifferFinsFindPending(NetSnifferFinsCtx* ctx,
                                                                uint8_t sid, uint8_t dir) {
    for (uint8_t i = 0u; i < NET_SNIFFER_FINS_PENDING_MAX; ++i) {
        NetSnifferFinsPending* p = &ctx->pending[i];
        if (p->used && p->sid == sid && p->dir != dir) return p;
    }
    return nullptr;
}

static inline void netSnifferFinsStorePending(NetSnifferFinsCtx* ctx, uint8_t sid,
                                               uint8_t dir, uint8_t area, uint8_t bit,
                                               uint16_t addr, uint16_t count, uint32_t ms) {
    NetSnifferFinsPending* slot = nullptr;
    for (uint8_t i = 0u; i < NET_SNIFFER_FINS_PENDING_MAX; ++i) {
        if (!ctx->pending[i].used) { slot = &ctx->pending[i]; break; }
    }
    if (!slot) {
        slot = &ctx->pending[0];
        for (uint8_t i = 1u; i < NET_SNIFFER_FINS_PENDING_MAX; ++i) {
            if (ctx->pending[i].ms < slot->ms) slot = &ctx->pending[i];
        }
    }
    slot->used = 1u; slot->sid = sid; slot->dir = dir; slot->area = area;
    slot->bit = bit; slot->addr = addr; slot->count = count; slot->ms = ms;
}

static inline void netSnifferFinsEmit(const NetSnifferTuple* tuple, uint8_t dir,
                                      uint8_t kind, uint8_t area, uint8_t bit,
                                      uint16_t addr, uint16_t value, uint8_t dataLen,
                                      uint32_t ms, uint8_t quality, uint8_t sid,
                                      uint8_t endCode, NetSnifferFinsObsCb cb, void* user) {
    if (!cb) return;
    NetSnifferObservation obs;
    memset(&obs, 0, sizeof(obs));
    obs.protocol = NET_SNIFFER_PROTO_FINS;
    netSnifferProtoFillSides(&obs, tuple);
    (void)dir;
    netSnifferFinsDirBuf* unused = nullptr; (void)unused;
    obs.kind = kind;
    obs.area = area;
    obs.address = addr;
    obs.offset = addr;
    obs.itemIndex = bit;
    obs.value = value;
    obs.value32 = value;
    obs.dataLength = dataLen;
    obs.quality = quality;
    obs.correlated = 1u;
    obs.transactionId = sid;
    obs.functionCode = (kind == NET_SNIFFER_OBS_FINS_WRITE) ? 0x02u : 0x01u;
    obs.exceptionCode = endCode;
    obs.ms = ms;
    cb(user, &obs);
}

static inline void netSnifferFinsParseFrame(NetSnifferFinsCtx* ctx, const NetSnifferTuple* tuple,
                                             uint8_t dir, const uint8_t* inner, size_t len,
                                             uint32_t ms, uint8_t quality,
                                             NetSnifferFinsObsCb cb, void* user) {
    if (len < 12u) { ctx->malformed++; return; }
    const uint8_t icf = inner[0];
    const uint8_t sid = inner[9];
    const uint16_t cmd = netSnifferFinsBe16(inner + 10);
    const bool response = (icf & 0x40u) != 0u;
    if (!(icf & 0x80u)) return;
    if (cmd == NET_SNIFFER_FINS_CMD_READ) {
        if (!response) {
            if (len < 18u) { ctx->malformed++; return; }
            const uint8_t area = inner[12];
            const uint16_t addr = netSnifferFinsBe16(inner + 13);
            const uint8_t bit = inner[15];
            const uint16_t count = netSnifferFinsBe16(inner + 16);
            netSnifferFinsStorePending(ctx, sid, dir, area, bit, addr, count, ms);
            return;
        }
        NetSnifferFinsPending* p = netSnifferFinsFindPending(ctx, sid, dir);
        if (!p) return;
        const uint16_t endCode = (len >= 14u) ? netSnifferFinsBe16(inner + 12) : 0xFFFFu;
        const uint8_t area = p->area, bit = p->bit;
        const uint16_t addr = p->addr, count = p->count;
        p->used = 0u;
        if (endCode != 0u) {
            netSnifferFinsEmit(tuple, dir, NET_SNIFFER_OBS_FINS_ERROR, area, bit, addr,
                               0u, 0u, ms, quality, sid, (uint8_t)(endCode & 0xFFu), cb, user);
            return;
        }
        if (bit == 0u) {
            const uint8_t* data = inner + 14;
            const size_t avail = len - 14u;
            const size_t n = (count < NET_SNIFFER_FINS_MAX_WORDS) ? count : NET_SNIFFER_FINS_MAX_WORDS;
            for (size_t i = 0u; i < n && (i + 1u) * 2u <= avail; ++i) {
                const uint16_t val = netSnifferFinsBe16(data + i * 2u);
                netSnifferFinsEmit(tuple, dir, NET_SNIFFER_OBS_FINS_READ, area, 0u,
                                   (uint16_t)(addr + i), val, 2u, ms, quality, sid, 0u, cb, user);
            }
        } else {
            const uint8_t* data = inner + 14;
            const size_t availBits = (len > 14u) ? (len - 14u) * 8u : 0u;
            const size_t n = (count < NET_SNIFFER_FINS_MAX_WORDS) ? count : NET_SNIFFER_FINS_MAX_WORDS;
            for (size_t i = 0u; i < n && i < availBits; ++i) {
                const uint8_t v = (uint8_t)((data[i / 8u] >> (i % 8u)) & 1u);
                const uint16_t a = (uint16_t)(addr + ((bit - 1u + i) / 16u));
                netSnifferFinsEmit(tuple, dir, NET_SNIFFER_OBS_FINS_READ, area, (uint8_t)(bit - 1u + (i % 16u)),
                                   a, v, 1u, ms, quality, sid, 0u, cb, user);
            }
        }
        return;
    }
    if (cmd == NET_SNIFFER_FINS_CMD_WRITE) {
        if (response) {
            if (len < 14u) { ctx->malformed++; return; }
            const uint16_t endCode = netSnifferFinsBe16(inner + 12);
            if (endCode != 0u) {
                netSnifferFinsEmit(tuple, dir, NET_SNIFFER_OBS_FINS_ERROR, 0u, 0u, 0u,
                                   0u, 0u, ms, quality, sid, (uint8_t)(endCode & 0xFFu), cb, user);
            }
            return;
        }
        if (len < 18u) { ctx->malformed++; return; }
        const uint8_t area = inner[12];
        const uint16_t addr = netSnifferFinsBe16(inner + 13);
        const uint8_t bit = inner[15];
        const uint16_t count = netSnifferFinsBe16(inner + 16);
        const uint8_t* data = inner + 18;
        const size_t avail = len - 18u;
        const size_t n = (count < NET_SNIFFER_FINS_MAX_WORDS) ? count : NET_SNIFFER_FINS_MAX_WORDS;
        if (bit == 0u) {
            for (size_t i = 0u; i < n && (i + 1u) * 2u <= avail; ++i) {
                const uint16_t val = netSnifferFinsBe16(data + i * 2u);
                netSnifferFinsEmit(tuple, dir, NET_SNIFFER_OBS_FINS_WRITE, area, 0u,
                                   (uint16_t)(addr + i), val, 2u, ms, quality, sid, 0u, cb, user);
            }
        } else {
            const size_t availBits = avail * 8u;
            for (size_t i = 0u; i < n && i < availBits; ++i) {
                const uint8_t v = (uint8_t)((data[i / 8u] >> (i % 8u)) & 1u);
                const uint16_t a = (uint16_t)(addr + ((bit - 1u + i) / 16u));
                netSnifferFinsEmit(tuple, dir, NET_SNIFFER_OBS_FINS_WRITE, area, (uint8_t)(bit - 1u + (i % 16u)),
                                   a, v, 1u, ms, quality, sid, 0u, cb, user);
            }
        }
        return;
    }
}

static inline void netSnifferFinsFeed(NetSnifferFinsCtx* ctx, const NetSnifferTuple* tuple,
                                      uint8_t flowDirection, const uint8_t* data, size_t len,
                                      uint32_t ms, uint8_t quality,
                                      NetSnifferFinsObsCb cb, void* user) {
    if (!ctx || !tuple || !data || len == 0u) return;
    NetSnifferFinsDirBuf* db = &ctx->dir[flowDirection & 1u];
    size_t pos = 0u;
    while (pos < len) {
        if (db->len >= NET_SNIFFER_FINS_FRAME_MAX) {
            ctx->malformed++;
            db->len = 0u;
        }
        const size_t room = NET_SNIFFER_FINS_FRAME_MAX - db->len;
        size_t take = len - pos;
        if (take > room) take = room;
        memcpy(db->buf + db->len, data + pos, take);
        db->len = (uint16_t)(db->len + take);
        pos += take;

        while (db->len > 0u) {
            if (!netSnifferFinsDetectHeader(db->buf, db->len)) {
                if (db->len >= NET_SNIFFER_FINS_MAGIC_LEN) {
                    size_t skip = 0u;
                    while (skip + NET_SNIFFER_FINS_MAGIC_LEN <= db->len &&
                           !netSnifferFinsDetectHeader(db->buf + skip, db->len - skip)) {
                        skip++;
                    }
                    if (skip + NET_SNIFFER_FINS_MAGIC_LEN > db->len) skip = db->len - (NET_SNIFFER_FINS_MAGIC_LEN - 1u);
                    if (skip > 0u) {
                        ctx->resyncSkips += (uint32_t)skip;
                        memmove(db->buf, db->buf + skip, db->len - skip);
                        db->len = (uint16_t)(db->len - skip);
                    }
                }
                if (db->len < NET_SNIFFER_FINS_MAGIC_LEN ||
                    !netSnifferFinsDetectHeader(db->buf, db->len)) {
                    // Also accept a raw (unwrapped) FINS frame if enough bytes.
                    if (db->len >= 12u && (db->buf[0] == 0x80u || db->buf[0] == 0xC0u)) {
                        netSnifferFinsParseFrame(ctx, tuple, flowDirection, db->buf, db->len,
                                                 ms, quality, cb, user);
                        ctx->frames++;
                        db->len = 0u;
                    }
                    break;
                }
            }
            if (db->len < 16u) break;
            const uint32_t bodyLen = netSnifferFinsBe32(db->buf + 4);
            if (bodyLen < 8u || bodyLen > NET_SNIFFER_FINS_FRAME_MAX - 8u) {
                ctx->malformed++;
                ctx->resyncSkips++;
                memmove(db->buf, db->buf + 4, db->len - 4u);
                db->len = (uint16_t)(db->len - 4u);
                continue;
            }
            const uint32_t total = 8u + bodyLen;
            if (db->len < total) break;
            if (bodyLen >= 20u) {
                netSnifferFinsParseFrame(ctx, tuple, flowDirection, db->buf + 16,
                                         (size_t)bodyLen - 8u, ms, quality, cb, user);
            }
            ctx->frames++;
            memmove(db->buf, db->buf + total, db->len - total);
            db->len = (uint16_t)(db->len - total);
        }
    }
}

// Runtime parser-context pool (PSRAM) implemented in net_sniffer_fins.cpp.
bool netSnifferFinsRuntimeBegin();
void netSnifferFinsRuntimeEnd();
void netSnifferFinsRuntimeReset();
void netSnifferFinsRuntimeResetSlot(uint32_t slot);
void netSnifferFinsRuntimeFeed(uint32_t slot, const NetSnifferTuple* tuple,
                               uint8_t flowDirection, const uint8_t* data, size_t len,
                               uint32_t ms, uint8_t quality,
                               NetSnifferFinsObsCb cb, void* user);
