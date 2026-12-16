#include "feature_flags.h"
#if ENABLE_NET_SNIFFER==1
// net_sniffer.cpp — module state, PSRAM flow table (empty in Phase 1),
// worker task and read-only snapshot for /api/net-sniffer/status.

#include "net_sniffer.h"
#include <Arduino.h>
#include <esp_heap_caps.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <string.h>

struct NetSnifferFlowEntry {
    uint32_t srcIp;
    uint32_t dstIp;
    uint16_t srcPort;
    uint16_t dstPort;
    uint32_t lastMs;
    uint8_t  used;
    uint8_t  quality;
};

static NetSnifferFlowEntry* s_flows = nullptr;
static std::atomic<bool> s_ready(false);
static std::atomic<bool> s_workerStop(false);
static std::atomic<bool> s_workerRunning(false);
static std::atomic<uint32_t> s_framesProcessed(0);
static std::atomic<uint32_t> s_bytesProcessed(0);
static std::atomic<uint32_t> s_flowCount(0);
static std::atomic<uint32_t> s_flowsCreated(0);
static std::atomic<uint32_t> s_flowsExpired(0);
static TaskHandle_t s_workerTask = nullptr;

static void netSnifferWorkerTask(void* param) {
    (void)param;
    while (!s_workerStop.load(std::memory_order_acquire)) {
        bool processed = false;
        const uint8_t* data = nullptr;
        size_t len = 0;
        uint32_t ms = 0;
        while (netSnifferCapturePeek(&data, &len, &ms)) {
            (void)data;
            (void)ms;
            // Phase 1 skeleton: worker drains the ring and counts frames.
            // TCP reassembly/parsers land in Phase 2.
            s_framesProcessed.fetch_add(1u, std::memory_order_relaxed);
            s_bytesProcessed.fetch_add((uint32_t)len, std::memory_order_relaxed);
            netSnifferCapturePop();
            processed = true;
            if (s_workerStop.load(std::memory_order_acquire)) break;
        }
        vTaskDelay(processed ? pdMS_TO_TICKS(1) : pdMS_TO_TICKS(10));
    }
    s_workerRunning.store(false, std::memory_order_release);
    vTaskDelete(nullptr);
}

bool netSnifferBegin() {
    if (s_ready.load(std::memory_order_acquire)) return true;
    if (!s_flows) {
        s_flows = (NetSnifferFlowEntry*)heap_caps_calloc(
            NET_SNIFFER_FLOW_CAPACITY, sizeof(NetSnifferFlowEntry),
            MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
        if (!s_flows) return false;
    }
    if (!netSnifferCaptureBegin()) return false;

    s_framesProcessed.store(0u, std::memory_order_relaxed);
    s_bytesProcessed.store(0u, std::memory_order_relaxed);
    s_flowCount.store(0u, std::memory_order_relaxed);
    s_flowsCreated.store(0u, std::memory_order_relaxed);
    s_flowsExpired.store(0u, std::memory_order_relaxed);
    s_workerStop.store(false, std::memory_order_release);
    s_workerRunning.store(true, std::memory_order_release);
    BaseType_t ok = xTaskCreatePinnedToCore(netSnifferWorkerTask, "net_sniffer",
                                            4096, nullptr, 1, &s_workerTask, 0);
    if (ok != pdPASS) {
        s_workerRunning.store(false, std::memory_order_release);
        s_workerTask = nullptr;
        netSnifferCaptureEnd();
        return false;
    }
    s_ready.store(true, std::memory_order_release);
    return true;
}

void netSnifferStop() {
    if (!s_ready.load(std::memory_order_acquire) && !s_workerTask) return;
    s_workerStop.store(true, std::memory_order_release);
    for (int i = 0; i < 200 && s_workerRunning.load(std::memory_order_acquire); ++i) {
        vTaskDelay(pdMS_TO_TICKS(5));
    }
    if (s_workerRunning.load(std::memory_order_acquire)) return; // still exiting
    s_workerTask = nullptr;
    s_ready.store(false, std::memory_order_release);
    netSnifferCaptureEnd();
    if (s_flows) {
        heap_caps_free(s_flows);
        s_flows = nullptr;
    }
    s_flowCount.store(0u, std::memory_order_relaxed);
    s_flowsCreated.store(0u, std::memory_order_relaxed);
    s_flowsExpired.store(0u, std::memory_order_relaxed);
}

bool netSnifferIsReady() {
    return s_ready.load(std::memory_order_acquire);
}

bool netSnifferSnapshot(NetSnifferStatus* out) {
    if (!out) return false;
    memset(out, 0, sizeof(*out));
    bool ready = s_ready.load(std::memory_order_acquire);
    out->ready = ready;
    out->workerRunning = s_workerRunning.load(std::memory_order_acquire);
    out->promiscuous = false;   // Phase 0 hardware gate pending
    out->parseVersion = NET_SNIFFER_PARSE_VERSION;
    out->queueCapacity = NET_SNIFFER_RING_SLOTS;
    netSnifferCaptureGetStats(&out->capture);
    out->worker.framesProcessed = s_framesProcessed.load(std::memory_order_relaxed);
    out->worker.bytesProcessed = s_bytesProcessed.load(std::memory_order_relaxed);
    out->flows.active = s_flowCount.load(std::memory_order_relaxed);
    out->flows.capacity = NET_SNIFFER_FLOW_CAPACITY;
    out->flows.created = s_flowsCreated.load(std::memory_order_relaxed);
    out->flows.expired = s_flowsExpired.load(std::memory_order_relaxed);
    return ready;
}

void netSnifferReset() {
    netSnifferCaptureResetStats();
    s_framesProcessed.store(0u, std::memory_order_relaxed);
    s_bytesProcessed.store(0u, std::memory_order_relaxed);
    if (s_flows) {
        memset(s_flows, 0, NET_SNIFFER_FLOW_CAPACITY * sizeof(NetSnifferFlowEntry));
    }
    s_flowCount.store(0u, std::memory_order_relaxed);
    s_flowsCreated.store(0u, std::memory_order_relaxed);
    s_flowsExpired.store(0u, std::memory_order_relaxed);
}
#endif // ENABLE_NET_SNIFFER==1
