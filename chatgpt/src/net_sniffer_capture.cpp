#include "feature_flags.h"
#if ENABLE_NET_SNIFFER==1
// net_sniffer_capture.cpp — PSRAM frame ring + capture counters.
// Hooked from ethernetCountRx() (ethernet.cpp): reads the pbuf bytes only.
// Phase 1: ring + IPv4/TCP filter + counters; no parsers and no promiscuous
// mode yet (Phase 0 hardware feasibility gate is still pending).

#include "net_sniffer_capture.h"
#include <Arduino.h>
#include <esp_heap_caps.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

static NetSnifferRing s_ring;
static NetSnifferRingSlot* s_ringSlots = nullptr;
static std::atomic<bool> s_ready(false);
static std::atomic<uint32_t> s_inFlight(0);
static std::atomic<uint32_t> s_framesSeen(0);
static std::atomic<uint32_t> s_framesIpv4Tcp(0);
static std::atomic<uint32_t> s_framesUnsupported(0);
static std::atomic<uint32_t> s_framesQueued(0);
static std::atomic<uint32_t> s_bytesQueued(0);

bool netSnifferCaptureBegin() {
    if (s_ready.load(std::memory_order_acquire)) return true;
    if (!s_ringSlots) {
        s_ringSlots = (NetSnifferRingSlot*)heap_caps_calloc(
            NET_SNIFFER_RING_SLOTS, sizeof(NetSnifferRingSlot),
            MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
        if (!s_ringSlots) return false;
    }
    netSnifferRingInit(&s_ring, s_ringSlots, NET_SNIFFER_RING_SLOTS,
                       NET_SNIFFER_FRAME_MAX_BYTES);
    s_framesSeen.store(0u, std::memory_order_relaxed);
    s_framesIpv4Tcp.store(0u, std::memory_order_relaxed);
    s_framesUnsupported.store(0u, std::memory_order_relaxed);
    s_framesQueued.store(0u, std::memory_order_relaxed);
    s_bytesQueued.store(0u, std::memory_order_relaxed);
    s_inFlight.store(0u, std::memory_order_relaxed);
    s_ready.store(true, std::memory_order_release);
    return true;
}

void netSnifferCaptureEnd() {
    s_ready.store(false, std::memory_order_release);
    for (int i = 0; i < 100 && s_inFlight.load(std::memory_order_acquire) != 0u; ++i) {
        vTaskDelay(pdMS_TO_TICKS(1));
    }
    if (s_inFlight.load(std::memory_order_acquire) != 0u) return; // keep ring alive
    netSnifferRingInit(&s_ring, nullptr, 0u, 0u);
    if (s_ringSlots) {
        heap_caps_free(s_ringSlots);
        s_ringSlots = nullptr;
    }
}

void netSnifferTapFrame(const uint8_t* data, size_t len, uint32_t ms) {
    if (!data || len == 0u) return;
    if (!s_ready.load(std::memory_order_acquire)) return;
    s_inFlight.fetch_add(1u, std::memory_order_acq_rel);
    if (!s_ready.load(std::memory_order_acquire)) {
        s_inFlight.fetch_sub(1u, std::memory_order_release);
        return;
    }
    s_framesSeen.fetch_add(1u, std::memory_order_relaxed);
    size_t frameLen = 0;
    if (!netSnifferFilterIpv4Tcp(data, len, &frameLen)) {
        s_framesUnsupported.fetch_add(1u, std::memory_order_relaxed);
        s_inFlight.fetch_sub(1u, std::memory_order_release);
        return;
    }
    s_framesIpv4Tcp.fetch_add(1u, std::memory_order_relaxed);
    if (netSnifferRingPush(&s_ring, data, frameLen, ms)) {
        s_framesQueued.fetch_add(1u, std::memory_order_relaxed);
        s_bytesQueued.fetch_add((uint32_t)frameLen, std::memory_order_relaxed);
    }
    s_inFlight.fetch_sub(1u, std::memory_order_release);
}

bool netSnifferCapturePeek(const uint8_t** data, size_t* len, uint32_t* ms) {
    return netSnifferRingPeek(&s_ring, data, len, ms);
}

bool netSnifferCapturePop() {
    return netSnifferRingPop(&s_ring);
}

void netSnifferCaptureGetStats(NetSnifferCaptureCounters* out) {
    if (!out) return;
    memset(out, 0, sizeof(*out));
    out->framesSeen = s_framesSeen.load(std::memory_order_relaxed);
    out->framesIpv4Tcp = s_framesIpv4Tcp.load(std::memory_order_relaxed);
    out->framesUnsupported = s_framesUnsupported.load(std::memory_order_relaxed);
    out->framesQueued = s_framesQueued.load(std::memory_order_relaxed);
    out->bytesQueued = s_bytesQueued.load(std::memory_order_relaxed);
    out->queueDrops = s_ring.drops.load(std::memory_order_relaxed);
    out->queueDepth = netSnifferRingDepth(&s_ring);
}

void netSnifferCaptureResetStats() {
    s_framesSeen.store(0u, std::memory_order_relaxed);
    s_framesIpv4Tcp.store(0u, std::memory_order_relaxed);
    s_framesUnsupported.store(0u, std::memory_order_relaxed);
    s_framesQueued.store(0u, std::memory_order_relaxed);
    s_bytesQueued.store(0u, std::memory_order_relaxed);
    s_ring.drops.store(0u, std::memory_order_relaxed);
}
#endif // ENABLE_NET_SNIFFER==1
