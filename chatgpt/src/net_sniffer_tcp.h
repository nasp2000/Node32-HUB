#pragma once
// net_sniffer_tcp.h — passive TCP header parsing, flow table, bounded
// out-of-order reassembly and gap/retransmission accounting.
// Pure, host-testable inline logic (tests/native/test_net_sniffer.cpp).
// The PSRAM flow pool runtime wrapper lives in net_sniffer_tcp.cpp.

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "net_sniffer_proto.h"

#define NET_SNIFFER_TCP_FLOW_CAPACITY      256u
#define NET_SNIFFER_TCP_REORDER_WINDOW     1500u
#define NET_SNIFFER_TCP_REORDER_MS         100u
#define NET_SNIFFER_TCP_TIMEOUT_MS         60000u
#define NET_SNIFFER_TCP_MASK_BYTES         ((NET_SNIFFER_TCP_REORDER_WINDOW + 7u) / 8u)

#define NET_SNIFFER_TCP_FLAG_FIN           0x01u
#define NET_SNIFFER_TCP_FLAG_SYN           0x02u
#define NET_SNIFFER_TCP_FLAG_RST           0x04u
#define NET_SNIFFER_TCP_FLAG_ACK           0x10u

struct NetSnifferTcpSegment {
    uint32_t srcIp;
    uint32_t dstIp;
    uint16_t srcPort;
    uint16_t dstPort;
    uint32_t seq;
    uint32_t ack;
    const uint8_t* payload;
    size_t payloadLen;
    uint8_t flags;
};

struct NetSnifferTcpChunk {
    NetSnifferTuple tuple;
    uint32_t ms;
    size_t len;
    const uint8_t* data;
    uint8_t direction;
    uint8_t quality;
    uint8_t discontinuity;
};

struct NetSnifferTcpStream {
    uint32_t nextSeq;
    uint32_t oooSinceMs;
    uint16_t oooCount;
    uint8_t initialized;
    uint8_t quality;
    uint8_t gapPending;
    uint8_t oooData[NET_SNIFFER_TCP_REORDER_WINDOW];
    uint8_t oooPresent[NET_SNIFFER_TCP_MASK_BYTES];
};

struct NetSnifferTcpFlow {
    uint32_t ip[2];
    uint16_t port[2];
    uint32_t lastMs;
    uint32_t firstMs;
    uint32_t frames;
    uint32_t bytes;
    uint32_t dirFrames[2];
    uint8_t fp[2][16];      // first payload bytes per direction (protocol hint only)
    uint8_t fpLen[2];
    uint8_t used;
    NetSnifferTcpStream stream[2];
};

struct NetSnifferTcpTable {
    NetSnifferTcpFlow* flows;
    uint32_t capacity;
    uint32_t active;
    uint32_t created;
    uint32_t expired;
    uint32_t segments;
    uint32_t chunks;
    uint32_t bytesEmitted;
    uint32_t retransmissions;
    uint32_t duplicates;
    uint32_t outOfOrder;
    uint32_t gaps;
    uint32_t malformed;
};

typedef void (*NetSnifferTcpChunkCb)(void* user, uint32_t slot,
                                     const NetSnifferTcpChunk* chunk);
typedef void (*NetSnifferTcpSlotResetCb)(void* user, uint32_t slot);

static inline uint16_t netSnifferTcpBe16(const uint8_t* p) {
    return (uint16_t)(((uint16_t)p[0] << 8) | p[1]);
}

static inline uint32_t netSnifferTcpBe32(const uint8_t* p) {
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) |
           ((uint32_t)p[2] << 8) | (uint32_t)p[3];
}

static inline bool netSnifferTcpBitGet(const uint8_t* bits, uint16_t i) {
    return (bits[i >> 3] & (uint8_t)(1u << (i & 7u))) != 0u;
}

static inline void netSnifferTcpBitSet(uint8_t* bits, uint16_t i) {
    bits[i >> 3] |= (uint8_t)(1u << (i & 7u));
}

static inline void netSnifferTcpBitClear(uint8_t* bits, uint16_t i) {
    bits[i >> 3] &= (uint8_t)~(1u << (i & 7u));
}

static inline void netSnifferTcpStreamReset(NetSnifferTcpStream* s) {
    if (!s) return;
    memset(s, 0, sizeof(*s));
    s->quality = NET_SNIFFER_QUALITY_OK;
}

static inline void netSnifferTcpTableInit(NetSnifferTcpTable* table,
                                           NetSnifferTcpFlow* flows,
                                           uint32_t capacity) {
    if (!table) return;
    memset(table, 0, sizeof(*table));
    table->flows = flows;
    table->capacity = flows ? capacity : 0u;
    if (flows && capacity) memset(flows, 0, sizeof(NetSnifferTcpFlow) * capacity);
}

static inline void netSnifferTcpTableReset(NetSnifferTcpTable* table) {
    if (!table) return;
    if (table->flows && table->capacity) {
        memset(table->flows, 0, sizeof(NetSnifferTcpFlow) * table->capacity);
    }
    table->active = 0u;
    table->created = 0u;
    table->expired = 0u;
    table->segments = 0u;
    table->chunks = 0u;
    table->bytesEmitted = 0u;
    table->retransmissions = 0u;
    table->duplicates = 0u;
    table->outOfOrder = 0u;
    table->gaps = 0u;
    table->malformed = 0u;
}

static inline bool netSnifferTcpParseFrame(const uint8_t* frame, size_t len,
                                           NetSnifferTcpSegment* out) {
    if (!out) return false;
    memset(out, 0, sizeof(*out));
    if (!frame || len < 14u + 20u + 20u) return false;
    uint16_t etherType = netSnifferTcpBe16(frame + 12);
    if (etherType != 0x0800u) return false;

    const uint8_t* ip = frame + 14u;
    if ((ip[0] >> 4) != 4u) return false;
    uint32_t ihl = (uint32_t)(ip[0] & 0x0Fu) * 4u;
    if (ihl < 20u) return false;
    uint32_t totalLen = netSnifferTcpBe16(ip + 2);
    if (totalLen < ihl + 20u) return false;
    if (14u + totalLen > len) return false;
    if (netSnifferTcpBe16(ip + 6) & 0x3FFFu) return false;   // fragmented
    if (ip[9] != 6u) return false;                            // TCP

    const uint8_t* tcp = ip + ihl;
    uint32_t tcpHdrLen = (uint32_t)(tcp[12] >> 4) * 4u;
    if (tcpHdrLen < 20u || ihl + tcpHdrLen > totalLen) return false;

    out->srcIp = netSnifferTcpBe32(ip + 12);
    out->dstIp = netSnifferTcpBe32(ip + 16);
    out->srcPort = netSnifferTcpBe16(tcp);
    out->dstPort = netSnifferTcpBe16(tcp + 2);
    out->seq = netSnifferTcpBe32(tcp + 4);
    out->ack = netSnifferTcpBe32(tcp + 8);
    out->flags = tcp[13];
    out->payload = tcp + tcpHdrLen;
    out->payloadLen = (size_t)(totalLen - ihl - tcpHdrLen);
    return true;
}

static inline NetSnifferTuple netSnifferTcpTupleFor(const NetSnifferTcpFlow* flow,
                                                     uint8_t direction) {
    NetSnifferTuple t;
    uint8_t d = (uint8_t)(direction & 1u);
    t.srcIp = flow->ip[d];
    t.srcPort = flow->port[d];
    t.dstIp = flow->ip[d ^ 1u];
    t.dstPort = flow->port[d ^ 1u];
    return t;
}

static inline void netSnifferTcpClearOoo(NetSnifferTcpStream* s) {
    memset(s->oooPresent, 0, sizeof(s->oooPresent));
    s->oooCount = 0u;
    s->oooSinceMs = 0u;
}

static inline void netSnifferTcpShiftOoo(NetSnifferTcpStream* s, uint32_t n) {
    if (s->oooCount == 0u) {
        if (n >= NET_SNIFFER_TCP_REORDER_WINDOW) netSnifferTcpClearOoo(s);
        return;
    }
    if (n >= NET_SNIFFER_TCP_REORDER_WINDOW) {
        netSnifferTcpClearOoo(s);
        return;
    }
    uint16_t newCount = 0u;
    for (uint32_t i = 0u; i + n < NET_SNIFFER_TCP_REORDER_WINDOW; ++i) {
        if (netSnifferTcpBitGet(s->oooPresent, (uint16_t)(i + n))) {
            s->oooData[i] = s->oooData[i + n];
            netSnifferTcpBitSet(s->oooPresent, (uint16_t)i);
            ++newCount;
        } else {
            netSnifferTcpBitClear(s->oooPresent, (uint16_t)i);
        }
    }
    for (uint32_t i = NET_SNIFFER_TCP_REORDER_WINDOW - n;
         i < NET_SNIFFER_TCP_REORDER_WINDOW; ++i) {
        netSnifferTcpBitClear(s->oooPresent, (uint16_t)i);
    }
    s->oooCount = newCount;
    if (newCount == 0u) s->oooSinceMs = 0u;
}

static inline void netSnifferTcpFlushContiguous(NetSnifferTcpTable* table,
                                                 const NetSnifferTcpFlow* flow,
                                                 NetSnifferTcpStream* s,
                                                 uint8_t direction, uint32_t ms,
                                                 NetSnifferTcpChunkCb cb, void* user,
                                                 uint32_t slot) {
    while (s->oooCount > 0u && netSnifferTcpBitGet(s->oooPresent, 0u)) {
        uint16_t run = 0u;
        while (run < NET_SNIFFER_TCP_REORDER_WINDOW &&
               netSnifferTcpBitGet(s->oooPresent, run)) {
            ++run;
        }
        if (run == 0u) break;
        if (cb) {
            NetSnifferTcpChunk chunk;
            chunk.tuple = netSnifferTcpTupleFor(flow, direction);
            chunk.ms = ms;
            chunk.len = (size_t)run;
            chunk.data = s->oooData;
            chunk.direction = direction;
            chunk.quality = s->quality;
            chunk.discontinuity = s->gapPending;
            cb(user, slot, &chunk);
        }
        s->gapPending = 0u;
        table->chunks++;
        table->bytesEmitted += run;
        s->nextSeq += run;
        netSnifferTcpShiftOoo(s, run);
    }
}

static inline void netSnifferTcpSkipToFirstBuffered(NetSnifferTcpTable* table,
                                                     const NetSnifferTcpFlow* flow,
                                                     NetSnifferTcpStream* s,
                                                     uint8_t direction, uint32_t ms,
                                                     NetSnifferTcpChunkCb cb, void* user,
                                                     uint32_t slot) {
    uint16_t off = 0u;
    while (off < NET_SNIFFER_TCP_REORDER_WINDOW &&
           !netSnifferTcpBitGet(s->oooPresent, off)) {
        ++off;
    }
    if (off >= NET_SNIFFER_TCP_REORDER_WINDOW) {
        netSnifferTcpClearOoo(s);
        return;
    }
    if (off > 0u) {
        table->gaps++;
        s->quality = netSnifferQualityWorst(s->quality, NET_SNIFFER_QUALITY_PARTIAL);
        s->gapPending = 1u;
        s->nextSeq += off;
        netSnifferTcpShiftOoo(s, off);
    }
    netSnifferTcpFlushContiguous(table, flow, s, direction, ms, cb, user, slot);
}

static inline void netSnifferTcpEmitDirect(NetSnifferTcpTable* table,
                                            const NetSnifferTcpFlow* flow,
                                            NetSnifferTcpStream* s,
                                            uint8_t direction, const uint8_t* data,
                                            size_t len, uint32_t ms,
                                            NetSnifferTcpChunkCb cb, void* user,
                                            uint32_t slot) {
    if (len > 0u) {
        if (cb) {
            NetSnifferTcpChunk chunk;
            chunk.tuple = netSnifferTcpTupleFor(flow, direction);
            chunk.ms = ms;
            chunk.len = len;
            chunk.data = data;
            chunk.direction = direction;
            chunk.quality = s->quality;
            chunk.discontinuity = s->gapPending;
            cb(user, slot, &chunk);
        }
        s->gapPending = 0u;
        table->chunks++;
        table->bytesEmitted += (uint32_t)len;
    }
    s->nextSeq += (uint32_t)len;
    netSnifferTcpShiftOoo(s, (uint32_t)len);
    netSnifferTcpFlushContiguous(table, flow, s, direction, ms, cb, user, slot);
}

static inline void netSnifferTcpAcceptPayload(NetSnifferTcpTable* table,
                                               const NetSnifferTcpFlow* flow,
                                               NetSnifferTcpStream* s,
                                               uint8_t direction, uint32_t seq,
                                               const uint8_t* payload, size_t len,
                                               uint32_t ms,
                                               NetSnifferTcpChunkCb cb, void* user,
                                               uint32_t slot) {
    if (!payload || len == 0u) return;
    if (!s->initialized) {
        s->initialized = 1u;
        s->nextSeq = seq;
        s->quality = NET_SNIFFER_QUALITY_PARTIAL;   // captured mid-stream (no SYN)
        s->gapPending = 1u;                         // parser must not trust a partial frame
        netSnifferTcpClearOoo(s);
    }

    bool retransCounted = false;
    for (;;) {
        uint32_t behind = s->nextSeq - seq;
        bool isBehind = behind > 0u && behind < 0x80000000u;
        if (!isBehind) {
            if (seq == s->nextSeq) {
                netSnifferTcpEmitDirect(table, flow, s, direction, payload, len,
                                        ms, cb, user, slot);
                return;
            }
            if (s->oooCount > 0u &&
                (uint32_t)(ms - s->oooSinceMs) > NET_SNIFFER_TCP_REORDER_MS) {
                netSnifferTcpSkipToFirstBuffered(table, flow, s, direction, ms,
                                                 cb, user, slot);
                continue;
            }
        }
        if (isBehind) {
            if (!retransCounted) {
                table->retransmissions++;
                retransCounted = true;
            }
            if (behind >= len) {
                table->duplicates++;
                return;
            }
            payload += behind;
            len -= (size_t)behind;
            seq = s->nextSeq;
            continue;
        }

        uint32_t ahead = seq - s->nextSeq;
        if (ahead >= 0x80000000u) {
            table->retransmissions++;
            return;
        }
        if (ahead == 0u) {
            netSnifferTcpEmitDirect(table, flow, s, direction, payload, len,
                                    ms, cb, user, slot);
            return;
        }
        if (ahead < NET_SNIFFER_TCP_REORDER_WINDOW &&
            len <= (size_t)(NET_SNIFFER_TCP_REORDER_WINDOW - ahead)) {
            bool anyNew = false;
            bool hadPending = s->oooCount > 0u;
            for (size_t i = 0; i < len; ++i) {
                uint16_t off = (uint16_t)(ahead + i);
                if (!netSnifferTcpBitGet(s->oooPresent, off)) {
                    s->oooData[off] = payload[i];
                    netSnifferTcpBitSet(s->oooPresent, off);
                    ++s->oooCount;
                    anyNew = true;
                }
            }
            if (anyNew) {
                if (!hadPending) s->oooSinceMs = ms;
                table->outOfOrder++;
            } else {
                table->duplicates++;
            }
            return;
        }

        if (s->oooCount > 0u) {
            netSnifferTcpSkipToFirstBuffered(table, flow, s, direction, ms,
                                             cb, user, slot);
            continue;
        }
        // Gap too large for the reorder window: resync at this segment.
        table->gaps++;
        s->quality = netSnifferQualityWorst(s->quality, NET_SNIFFER_QUALITY_PARTIAL);
        s->gapPending = 1u;
        s->nextSeq = seq;
        continue;
    }
}

static inline void netSnifferTcpCaptureFp(NetSnifferTcpFlow* flow, uint8_t dir,
                                           const uint8_t* data, size_t len) {
    if (!flow || !data || len == 0u) return;
    const uint8_t d = (uint8_t)(dir & 1u);
    if (flow->fpLen[d] >= 16u) return;
    size_t take = 16u - (size_t)flow->fpLen[d];
    if (take > len) take = len;
    memcpy(flow->fp[d] + flow->fpLen[d], data, take);
    flow->fpLen[d] = (uint8_t)(flow->fpLen[d] + take);
}

static inline int32_t netSnifferTcpSeenFlowSlot(const NetSnifferTcpFlow* flows,
                                                 uint32_t capacity,
                                                 const NetSnifferTcpSegment* seg,
                                                 uint8_t* outDirection) {
    for (uint32_t i = 0u; i < capacity; ++i) {
        if (!flows[i].used) continue;
        if (flows[i].ip[0] == seg->srcIp && flows[i].port[0] == seg->srcPort &&
            flows[i].ip[1] == seg->dstIp && flows[i].port[1] == seg->dstPort) {
            if (outDirection) *outDirection = 0u;
            return (int32_t)i;
        }
        if (flows[i].ip[0] == seg->dstIp && flows[i].port[0] == seg->dstPort &&
            flows[i].ip[1] == seg->srcIp && flows[i].port[1] == seg->srcPort) {
            if (outDirection) *outDirection = 1u;
            return (int32_t)i;
        }
    }
    return -1;
}

static inline bool netSnifferTcpFeedFrame(NetSnifferTcpTable* table,
                                           const uint8_t* frame, size_t len,
                                           uint32_t ms,
                                           NetSnifferTcpChunkCb cb,
                                           NetSnifferTcpSlotResetCb resetCb,
                                           void* user) {
    if (!table || !table->flows || table->capacity == 0u) return false;
    NetSnifferTcpSegment seg;
    if (!netSnifferTcpParseFrame(frame, len, &seg)) {
        table->malformed++;
        return false;
    }

    uint8_t dir = 0u;
    int32_t found = netSnifferTcpSeenFlowSlot(table->flows, table->capacity, &seg, &dir);
    uint32_t slot = 0u;
    bool existed = found >= 0;
    if (existed) {
        slot = (uint32_t)found;
    } else {
        uint32_t chosen = table->capacity;
        uint32_t bestAge = 0u;
        for (uint32_t i = 0u; i < table->capacity; ++i) {
            if (!table->flows[i].used) {
                chosen = i;
                bestAge = 0u;
                break;
            }
            uint32_t age = (uint32_t)(ms - table->flows[i].lastMs);
            if (chosen == table->capacity || age > bestAge) {
                chosen = i;
                bestAge = age;
            }
        }
        if (chosen >= table->capacity) return false;
        slot = chosen;
        if (table->flows[slot].used) {
            if (table->active > 0u) table->active--;   // the evicted flow leaves the table
            table->expired++;
        }
        if (resetCb) resetCb(user, slot);
        memset(&table->flows[slot], 0, sizeof(NetSnifferTcpFlow));
        NetSnifferTcpFlow* f = &table->flows[slot];
        f->used = 1u;
        f->ip[0] = seg.srcIp;
        f->port[0] = seg.srcPort;
        f->ip[1] = seg.dstIp;
        f->port[1] = seg.dstPort;
        f->lastMs = ms;
        table->active++;
        table->created++;
        dir = 0u;
    }

    NetSnifferTcpFlow* flow = &table->flows[slot];
    if (flow->firstMs == 0u) flow->firstMs = ms;
    flow->lastMs = ms;
    flow->frames++;
    flow->bytes += (uint32_t)len;
    flow->dirFrames[dir & 1u]++;
    table->segments++;

    bool hasSyn = (seg.flags & NET_SNIFFER_TCP_FLAG_SYN) != 0u;
    bool hasRst = (seg.flags & NET_SNIFFER_TCP_FLAG_RST) != 0u;
    if (hasRst) {
        if (resetCb) resetCb(user, slot);
        memset(flow, 0, sizeof(NetSnifferTcpFlow));
        if (table->active > 0u) table->active--;
        table->expired++;
        return true;
    }

    if (hasSyn) {
        bool synWithoutAck = (seg.flags & NET_SNIFFER_TCP_FLAG_ACK) == 0u;
        if (existed) {
            if (synWithoutAck) {
                // New connection on a reused tuple: clear both directions.
                netSnifferTcpStreamReset(&flow->stream[0]);
                netSnifferTcpStreamReset(&flow->stream[1]);
                memset(flow->fp, 0, sizeof(flow->fp));
                flow->fpLen[0] = flow->fpLen[1] = 0u;
                if (resetCb) resetCb(user, slot);
            } else {
                // SYN-ACK handshake: only the server direction starts here.
                netSnifferTcpStreamReset(&flow->stream[dir]);
            }
        } else {
            netSnifferTcpStreamReset(&flow->stream[0]);
            netSnifferTcpStreamReset(&flow->stream[1]);
        }
        NetSnifferTcpStream* s = &flow->stream[dir];
        s->initialized = 1u;
        s->nextSeq = seg.seq + 1u;
        s->quality = NET_SNIFFER_QUALITY_OK;
        if (seg.payloadLen > 0u && seg.payload) {
            netSnifferTcpCaptureFp(flow, dir, seg.payload, seg.payloadLen);
            netSnifferTcpAcceptPayload(table, flow, s, dir, seg.seq + 1u,
                                       seg.payload, seg.payloadLen, ms,
                                       cb, user, slot);
        }
        return true;
    }
    if (seg.payloadLen > 0u && seg.payload) {
        netSnifferTcpCaptureFp(flow, dir, seg.payload, seg.payloadLen);
        netSnifferTcpAcceptPayload(table, flow, &flow->stream[dir], dir, seg.seq,
                                   seg.payload, seg.payloadLen, ms,
                                   cb, user, slot);
    }
    return true;
}

static inline void netSnifferTcpAge(NetSnifferTcpTable* table, uint32_t nowMs,
                                     uint32_t timeoutMs,
                                     NetSnifferTcpSlotResetCb resetCb, void* user) {
    if (!table || !table->flows || table->capacity == 0u || timeoutMs == 0u) return;
    for (uint32_t i = 0u; i < table->capacity; ++i) {
        NetSnifferTcpFlow* flow = &table->flows[i];
        if (!flow->used) continue;
        if ((uint32_t)(nowMs - flow->lastMs) < timeoutMs) continue;
        if (resetCb) resetCb(user, i);
        memset(flow, 0, sizeof(NetSnifferTcpFlow));
        if (table->active > 0u) table->active--;
        table->expired++;
    }
}

// Runtime wrapper (PSRAM flow pool) implemented in net_sniffer_tcp.cpp.
bool netSnifferTcpRuntimeBegin();
void netSnifferTcpRuntimeEnd();
void netSnifferTcpRuntimeReset();
bool netSnifferTcpRuntimeFeedFrame(const uint8_t* frame, size_t len, uint32_t ms,
                                   NetSnifferTcpChunkCb cb,
                                   NetSnifferTcpSlotResetCb resetCb,
                                   void* user);
void netSnifferTcpRuntimeAge(uint32_t nowMs, uint32_t timeoutMs,
                             NetSnifferTcpSlotResetCb resetCb, void* user);
NetSnifferTcpTable* netSnifferTcpRuntimeTable();
