#pragma once
// net_sniffer_capture.h — passive Ethernet capture (Phase 1 skeleton).
//
// Contract with ethernet.cpp: netSnifferTapFrame() is called from the netif
// input chain with the pbuf bytes before lwIP, then the original input
// callback runs unchanged. Pure ring/filter/hook helpers live here so the
// native test can prove queue/drop/hook behaviour without networking.
// The PSRAM ring and counters are implemented in net_sniffer_capture.cpp.

#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <atomic>

#define NET_SNIFFER_RING_SLOTS        256u
#define NET_SNIFFER_FRAME_MAX_BYTES   2048u
#define NET_SNIFFER_FLOW_CAPACITY     256u
#define NET_SNIFFER_PARSE_VERSION     2u   // Phase 3: TCP + Modbus TCP + S7comm

struct NetSnifferRingSlot {
    uint32_t ms;
    uint32_t len;
    uint8_t  data[NET_SNIFFER_FRAME_MAX_BYTES];
};

struct NetSnifferRing {
    NetSnifferRingSlot* slots;
    uint32_t slotCount;
    uint32_t frameCap;
    std::atomic<uint32_t> head;
    std::atomic<uint32_t> tail;
    std::atomic<uint32_t> drops;
};

struct NetSnifferCaptureCounters {
    uint32_t framesSeen;
    uint32_t framesIpv4Tcp;
    uint32_t framesUnsupported;
    uint32_t framesQueued;
    uint32_t bytesQueued;
    uint32_t queueDrops;
    uint32_t queueDepth;
};

static inline void netSnifferRingInit(NetSnifferRing* r, NetSnifferRingSlot* slots,
                                      uint32_t slotCount, uint32_t frameCap) {
    if (!r) return;
    r->slots = slots;
    r->slotCount = slots ? slotCount : 0u;
    r->frameCap = slots ? frameCap : 0u;
    r->head.store(0u, std::memory_order_relaxed);
    r->tail.store(0u, std::memory_order_relaxed);
    r->drops.store(0u, std::memory_order_relaxed);
}

static inline uint32_t netSnifferRingDepth(const NetSnifferRing* r) {
    if (!r || !r->slots || r->slotCount == 0u) return 0u;
    uint32_t head = r->head.load(std::memory_order_acquire);
    uint32_t tail = r->tail.load(std::memory_order_acquire);
    uint32_t depth = head - tail;
    return depth > r->slotCount ? r->slotCount : depth;
}

static inline bool netSnifferRingPush(NetSnifferRing* r, const uint8_t* data,
                                      size_t len, uint32_t ms) {
    if (!r || !r->slots || r->slotCount == 0u || !data || len == 0u) return false;
    if (len > r->frameCap) {
        r->drops.fetch_add(1u, std::memory_order_relaxed);
        return false;
    }
    uint32_t head = r->head.load(std::memory_order_relaxed);
    uint32_t tail = r->tail.load(std::memory_order_acquire);
    if ((uint32_t)(head - tail) >= r->slotCount) {
        // Queue full: drop the new frame, never block the tcpip thread.
        r->drops.fetch_add(1u, std::memory_order_relaxed);
        return false;
    }
    NetSnifferRingSlot& s = r->slots[head % r->slotCount];
    s.ms = ms;
    s.len = (uint32_t)len;
    memcpy(s.data, data, len);
    r->head.store(head + 1u, std::memory_order_release);
    return true;
}

static inline bool netSnifferRingPeek(const NetSnifferRing* r, const uint8_t** outData,
                                      size_t* outLen, uint32_t* outMs) {
    if (!r || !r->slots || r->slotCount == 0u) return false;
    uint32_t tail = r->tail.load(std::memory_order_relaxed);
    uint32_t head = r->head.load(std::memory_order_acquire);
    if (head == tail) return false;
    const NetSnifferRingSlot& s = r->slots[tail % r->slotCount];
    if (s.len == 0u || s.len > r->frameCap) return false;
    if (outData) *outData = s.data;
    if (outLen) *outLen = (size_t)s.len;
    if (outMs) *outMs = s.ms;
    return true;
}

static inline bool netSnifferRingPop(NetSnifferRing* r) {
    if (!r || !r->slots || r->slotCount == 0u) return false;
    uint32_t tail = r->tail.load(std::memory_order_relaxed);
    uint32_t head = r->head.load(std::memory_order_acquire);
    if (head == tail) return false;
    r->tail.store(tail + 1u, std::memory_order_release);
    return true;
}

// IPv4/TCP filter for Ethernet II frames. Rejects non-IPv4, non-TCP, malformed
// and fragmented frames; outFrameLen trims Ethernet padding to IP total length.
static inline bool netSnifferFilterIpv4Tcp(const uint8_t* frame, size_t len,
                                           size_t* outFrameLen) {
    if (outFrameLen) *outFrameLen = 0u;
    if (!frame || len < 14u) return false;
    uint16_t etherType = (uint16_t)(((uint16_t)frame[12] << 8) | frame[13]);
    if (etherType != 0x0800u) return false;
    if (len < 14u + 20u) return false;

    const uint8_t* ip = frame + 14u;
    if ((ip[0] >> 4) != 4u) return false;
    uint32_t ihl = (uint32_t)(ip[0] & 0x0Fu) * 4u;
    if (ihl < 20u || len < 14u + ihl + 20u) return false;

    uint32_t totalLen = ((uint32_t)ip[2] << 8) | ip[3];
    if (totalLen < ihl + 20u) return false;
    if (14u + totalLen > len) return false;

    uint16_t frag = (uint16_t)(((uint16_t)ip[6] << 8) | ip[7]);
    if ((frag & 0x3FFFu) != 0u) return false;   // fragment: no usable TCP header
    if (ip[9] != 6u) return false;               // TCP

    const uint8_t* tcp = ip + ihl;
    uint32_t tcpHdrLen = (uint32_t)(tcp[12] >> 4) * 4u;
    if (tcpHdrLen < 20u || ihl + tcpHdrLen > totalLen) return false;

    if (outFrameLen) *outFrameLen = 14u + (size_t)totalLen;
    return true;
}

// Hook contract shared with ethernet.cpp: run the tap first, then always
// return the original input callback's result unchanged.
template <typename TapFn, typename PrevInputFn>
static inline auto netSnifferTapThenPrev(TapFn&& tap, PrevInputFn&& prevInput)
    -> decltype(prevInput()) {
    tap();
    return prevInput();
}

// Runtime API implemented in net_sniffer_capture.cpp (only when flag == 1).
void netSnifferTapFrame(const uint8_t* data, size_t len, uint32_t ms);
bool netSnifferCaptureBegin();
void netSnifferCaptureEnd();
bool netSnifferCapturePeek(const uint8_t** data, size_t* len, uint32_t* ms);
bool netSnifferCapturePop();
void netSnifferCaptureGetStats(NetSnifferCaptureCounters* out);
void netSnifferCaptureResetStats();
