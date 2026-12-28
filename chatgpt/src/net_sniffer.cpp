#include "feature_flags.h"
#if ENABLE_NET_SNIFFER==1
// net_sniffer.cpp — module state, TCP flow pool, Modbus TCP parser wiring,
// PSRAM value store, worker task and read-only status snapshot.

#include "net_sniffer.h"
#include "net_sniffer_proto.h"
#include "net_sniffer_tcp.h"
#include "net_sniffer_guess.h"
#include "net_sniffer_modbus_tcp.h"
#include "net_sniffer_s7.h"
static_assert((uint32_t)NET_SNIFFER_S7_REJ_COUNT == NET_SNIFFER_S7_REJ_SLOTS,
              "S7 reject slots out of sync");
static_assert((uint32_t)NET_SNIFFER_S7P_FN_COUNT == NET_SNIFFER_S7P_FN_SLOTS,
              "S7Plus function slots out of sync");
#include "net_sniffer_fins.h"
#include "net_sniffer_store.h"
#include "eth_w5500.h"
#include <Arduino.h>
#include <esp_heap_caps.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <string.h>

static_assert(NET_SNIFFER_TCP_FLOW_CAPACITY == NET_SNIFFER_FLOW_CAPACITY,
              "TCP flow table and status capacity must match");

static std::atomic<bool> s_ready(false);
static std::atomic<bool> s_workerStop(false);
static std::atomic<bool> s_workerRunning(false);
static std::atomic<bool> s_promiscuous(false);
static std::atomic<uint32_t> s_framesProcessed(0);
static std::atomic<uint32_t> s_bytesProcessed(0);
static std::atomic<uint32_t> s_flowCount(0);
static std::atomic<uint32_t> s_flowsCreated(0);
static std::atomic<uint32_t> s_flowsExpired(0);
static std::atomic<uint32_t> s_flowsUnknown(0);
static std::atomic<uint32_t> s_rxInjects(0);
static NetSnifferCsvFn s_csvFn = nullptr;
static NetSnifferRxFn s_rxFn = nullptr;
static TaskHandle_t s_workerTask = nullptr;

static bool netSnifferApplyPromiscuous(bool enable) {
    const bool ok = ethernetSetPromiscuous(enable);
    s_promiscuous.store(enable && ok, std::memory_order_release);
    return ok;
}

void netSnifferNotifyEthernetReady() {
    if (s_ready.load(std::memory_order_acquire)) {
        (void)netSnifferApplyPromiscuous(true);
    }
}

static void netSnifferOnObservation(void* user, const NetSnifferObservation* obs) {
    (void)user;
    if (!obs) return;
    netSnifferStoreRuntimeObserve(obs);
    // Optional integration (set by rs232_config_impl when poll/RX pipeline is
    // ready): write the standard day CSV and inject a RX line for recipient
    // rules. Both callbacks are no-ops when not configured.
    NetSnifferCsvFn csvFn = s_csvFn;
    NetSnifferRxFn rxFn = s_rxFn;
    if (csvFn) csvFn(obs);
    if (rxFn) rxFn(obs);
}

void netSnifferSetIntegrationCallbacks(NetSnifferCsvFn csvFn, NetSnifferRxFn rxFn) {
    s_csvFn = csvFn;
    s_rxFn = rxFn;
}

static void netSnifferOnSlotReset(void* user, uint32_t slot) {
    (void)user;
    netSnifferModbusRuntimeResetSlot(slot);
    netSnifferS7RuntimeResetSlot(slot);
    netSnifferFinsRuntimeResetSlot(slot);
}

static void netSnifferOnTcpChunk(void* user, uint32_t slot,
                                 const NetSnifferTcpChunk* chunk) {
    (void)user;
    if (!chunk) return;
    uint8_t protocol = netSnifferProtoProbePrefix(&chunk->tuple, chunk->data,
                                                  chunk->len);
    NetSnifferTuple parsedTuple = chunk->tuple;
    const uint16_t canonPort = (protocol == NET_SNIFFER_PROTO_MODBUS_TCP) ? NET_SNIFFER_MODBUS_PORT
                            : (protocol == NET_SNIFFER_PROTO_S7COMM) ? NET_SNIFFER_S7_PORT
                            : (protocol == NET_SNIFFER_PROTO_FINS) ? NET_SNIFFER_FINS_PORT : 0u;
    if (canonPort && parsedTuple.srcPort != canonPort && parsedTuple.dstPort != canonPort) {
        // Content-detected protocol on a custom port: mark the server side with
        // its canonical port so parser direction/peer/client helpers work.
        if ((chunk->direction & 1u) != 0u) parsedTuple.srcPort = canonPort;
        else parsedTuple.dstPort = canonPort;
    }
    if (protocol == NET_SNIFFER_PROTO_MODBUS_TCP) {
        netSnifferModbusRuntimeFeed(slot, &parsedTuple, chunk->direction,
                                     chunk->data, chunk->len, chunk->ms,
                                     chunk->quality, chunk->discontinuity,
                                     netSnifferOnObservation, nullptr);
    } else if (protocol == NET_SNIFFER_PROTO_S7COMM) {
        netSnifferS7RuntimeFeed(slot, &parsedTuple, chunk->direction,
                                chunk->data, chunk->len, chunk->ms,
                                chunk->quality, chunk->discontinuity,
                                netSnifferOnObservation, nullptr);
    } else if (protocol == NET_SNIFFER_PROTO_FINS) {
        netSnifferFinsRuntimeFeed(slot, &parsedTuple, chunk->direction,
                                  chunk->data, chunk->len, chunk->ms,
                                  chunk->quality, netSnifferOnObservation, nullptr);
    }
}

static portMUX_TYPE s_flowSnapMux = portMUX_INITIALIZER_UNLOCKED;
static NetSnifferFlowInfo s_flowSnap[NET_SNIFFER_FLOW_SNAPSHOT_MAX];
static uint8_t s_flowSnapCount = 0u;

static void netSnifferSyncFlowStats() {
    NetSnifferTcpTable* table = netSnifferTcpRuntimeTable();
    if (!table) return;
    s_flowCount.store(table->active, std::memory_order_relaxed);
    s_flowsCreated.store(table->created, std::memory_order_relaxed);
    s_flowsExpired.store(table->expired, std::memory_order_relaxed);
    uint32_t unknownFlows = 0u;
    if (table->flows) {
        for (uint32_t i = 0u; i < table->capacity; ++i) {
            const NetSnifferTcpFlow& f = table->flows[i];
            if (!f.used) continue;
            if (netSnifferProtoFromPort(f.port[0]) == NET_SNIFFER_PROTO_UNKNOWN &&
                netSnifferProtoFromPort(f.port[1]) == NET_SNIFFER_PROTO_UNKNOWN) {
                unknownFlows++;
            }
        }
    }
    s_flowsUnknown.store(unknownFlows, std::memory_order_relaxed);

    NetSnifferFlowInfo tmp[NET_SNIFFER_FLOW_SNAPSHOT_MAX];
    uint8_t n = 0u;
    if (table->flows) {
        for (uint32_t i = 0u; i < table->capacity && n < NET_SNIFFER_FLOW_SNAPSHOT_MAX; ++i) {
            const NetSnifferTcpFlow& f = table->flows[i];
            if (!f.used) continue;
            const bool srcService = netSnifferProtoIsServicePort(f.port[0]);
            const bool dstService = netSnifferProtoIsServicePort(f.port[1]);
            const uint8_t serverIdx = (dstService && !srcService) ? 1u :
                                      (srcService && !dstService) ? 0u : 1u;
            const uint8_t clientIdx = (uint8_t)(1u - serverIdx);
            NetSnifferFlowInfo& fi = tmp[n];
            memset(&fi, 0, sizeof(fi));
            fi.active = 1u;
            fi.clientIp = f.ip[clientIdx];
            fi.clientPort = f.port[clientIdx];
            fi.serverIp = f.ip[serverIdx];
            fi.serverPort = f.port[serverIdx];
            fi.protocol = netSnifferProtoFromPort(fi.serverPort);
            if (fi.protocol == NET_SNIFFER_PROTO_UNKNOWN) {
                fi.protocol = netSnifferProtoFromPort(f.port[0]);
            }
            fi.frames = f.frames;
            fi.bytes = f.bytes;
            fi.firstMs = f.firstMs;
            fi.lastMs = f.lastMs;
            fi.guess = netSnifferGuessProtocol(fi.serverPort,
                                               f.fp[0], f.fpLen[0],
                                               f.fp[1], f.fpLen[1]);
            if (serverIdx == 1u) {
                fi.requestFrames = f.dirFrames[0];
                fi.responseFrames = f.dirFrames[1];
            } else {
                fi.requestFrames = f.dirFrames[1];
                fi.responseFrames = f.dirFrames[0];
            }
            n++;
        }
    }
    portENTER_CRITICAL(&s_flowSnapMux);
    if (n) memcpy(s_flowSnap, tmp, (size_t)n * sizeof(tmp[0]));
    s_flowSnapCount = n;
    portEXIT_CRITICAL(&s_flowSnapMux);
}

static void netSnifferWorkerTask(void* param) {
    (void)param;
    uint32_t lastAgeMs = 0u;
    bool agedOnce = false;
    while (!s_workerStop.load(std::memory_order_acquire)) {
        bool processed = false;
        const uint8_t* data = nullptr;
        size_t len = 0;
        uint32_t ms = 0;
        while (netSnifferCapturePeek(&data, &len, &ms)) {
            s_framesProcessed.fetch_add(1u, std::memory_order_relaxed);
            s_bytesProcessed.fetch_add((uint32_t)len, std::memory_order_relaxed);
            netSnifferTcpRuntimeFeedFrame(data, len, ms, netSnifferOnTcpChunk,
                                          netSnifferOnSlotReset, nullptr);
            netSnifferCapturePop();
            processed = true;
            if (s_workerStop.load(std::memory_order_acquire)) break;
        }
        netSnifferSyncFlowStats();

        uint32_t nowMs = (uint32_t)millis();
        if (!agedOnce || (uint32_t)(nowMs - lastAgeMs) >= 1000u) {
            agedOnce = true;
            lastAgeMs = nowMs;
            netSnifferTcpRuntimeAge(nowMs, NET_SNIFFER_TCP_TIMEOUT_MS,
                                    netSnifferOnSlotReset, nullptr);
            netSnifferStoreRuntimeAge(nowMs);
            netSnifferSyncFlowStats();
        }
        vTaskDelay(processed ? pdMS_TO_TICKS(1) : pdMS_TO_TICKS(10));
    }
    s_workerRunning.store(false, std::memory_order_release);
    vTaskDelete(nullptr);
}

bool netSnifferBegin() {
    if (s_ready.load(std::memory_order_acquire)) return true;
    if (!netSnifferTcpRuntimeBegin()) return false;
    if (!netSnifferModbusRuntimeBegin()) {
        netSnifferTcpRuntimeEnd();
        return false;
    }
    if (!netSnifferS7RuntimeBegin()) {
        netSnifferModbusRuntimeEnd();
        netSnifferTcpRuntimeEnd();
        return false;
    }
    if (!netSnifferFinsRuntimeBegin()) {
        netSnifferS7RuntimeEnd();
        netSnifferModbusRuntimeEnd();
        netSnifferTcpRuntimeEnd();
        return false;
    }
    if (!netSnifferStoreRuntimeBegin()) {
        netSnifferFinsRuntimeEnd();
        netSnifferS7RuntimeEnd();
        netSnifferModbusRuntimeEnd();
        netSnifferTcpRuntimeEnd();
        return false;
    }
    if (!netSnifferCaptureBegin()) {
        netSnifferStoreRuntimeEnd();
        netSnifferFinsRuntimeEnd();
        netSnifferS7RuntimeEnd();
        netSnifferModbusRuntimeEnd();
        netSnifferTcpRuntimeEnd();
        return false;
    }

    s_framesProcessed.store(0u, std::memory_order_relaxed);
    s_bytesProcessed.store(0u, std::memory_order_relaxed);
    netSnifferSyncFlowStats();
    s_workerStop.store(false, std::memory_order_release);
    s_workerRunning.store(true, std::memory_order_release);
    // CSV + RX line formatting with float snprintf overflows a 4 KB stack.
    BaseType_t ok = xTaskCreatePinnedToCore(netSnifferWorkerTask, "net_sniffer",
                                            8192, nullptr, 1, &s_workerTask, 0);
    if (ok != pdPASS) {
        s_workerRunning.store(false, std::memory_order_release);
        s_workerTask = nullptr;
        netSnifferCaptureEnd();
        netSnifferStoreRuntimeEnd();
        netSnifferFinsRuntimeEnd();
        netSnifferS7RuntimeEnd();
        netSnifferModbusRuntimeEnd();
        netSnifferTcpRuntimeEnd();
        return false;
    }
    s_ready.store(true, std::memory_order_release);
    (void)netSnifferApplyPromiscuous(true);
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
    netSnifferStoreRuntimeEnd();
    netSnifferFinsRuntimeEnd();
    netSnifferS7RuntimeEnd();
    netSnifferModbusRuntimeEnd();
    netSnifferTcpRuntimeEnd();
    s_flowCount.store(0u, std::memory_order_relaxed);
    s_flowsCreated.store(0u, std::memory_order_relaxed);
    s_flowsExpired.store(0u, std::memory_order_relaxed);
    s_flowsUnknown.store(0u, std::memory_order_relaxed);
    (void)netSnifferApplyPromiscuous(false);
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
    out->promiscuous = s_promiscuous.load(std::memory_order_acquire);
    out->parseVersion = NET_SNIFFER_PARSE_VERSION;
    out->queueCapacity = NET_SNIFFER_RING_SLOTS;
    netSnifferCaptureGetStats(&out->capture);
    out->worker.framesProcessed = s_framesProcessed.load(std::memory_order_relaxed);
    out->worker.bytesProcessed = s_bytesProcessed.load(std::memory_order_relaxed);
    out->flows.active = s_flowCount.load(std::memory_order_relaxed);
    out->flows.capacity = NET_SNIFFER_TCP_FLOW_CAPACITY;
    out->flows.created = s_flowsCreated.load(std::memory_order_relaxed);
    out->flows.expired = s_flowsExpired.load(std::memory_order_relaxed);
    out->flows.unknown = s_flowsUnknown.load(std::memory_order_relaxed);
    out->parserMalformed = netSnifferModbusRuntimeMalformedTotal() +
                           netSnifferS7RuntimeMalformedTotal() +
                           netSnifferFinsRuntimeMalformedTotal();
    out->parserUnsupported = netSnifferS7RuntimeUnsupportedTotal();
    out->parserUnmatched = netSnifferModbusRuntimeUnmatchedTotal() +
                           netSnifferS7RuntimeUnmatchedTotal();
    netSnifferS7RuntimeDiag(&out->s7diag);
    netSnifferS7PlusRuntimeDiag(&out->s7p);
    NetSnifferTcpTable* tt = netSnifferTcpRuntimeTable();
    out->tcpMalformed = tt ? tt->malformed : 0u;
    return ready;
}

bool netSnifferSetEnabled(bool enable) {
    if (enable) return netSnifferBegin();
    netSnifferStop();
    return !s_ready.load(std::memory_order_acquire);
}

void netSnifferReset() {
    netSnifferCaptureResetStats();
    s_framesProcessed.store(0u, std::memory_order_relaxed);
    s_bytesProcessed.store(0u, std::memory_order_relaxed);
    s_rxInjects.store(0u, std::memory_order_relaxed);
    netSnifferTcpRuntimeReset();
    netSnifferModbusRuntimeReset();
    netSnifferS7RuntimeReset();
    netSnifferFinsRuntimeReset();
    netSnifferStoreRuntimeReset();
    netSnifferSyncFlowStats();
}

void netSnifferNoteRxInject() {
    s_rxInjects.fetch_add(1u, std::memory_order_relaxed);
}

uint32_t netSnifferRxInjects() {
    return s_rxInjects.load(std::memory_order_relaxed);
}

uint8_t netSnifferFlowsSnapshot(NetSnifferFlowInfo* out, uint8_t maxCount) {
    if (!out || maxCount == 0u) return 0u;
    uint8_t n = 0u;
    portENTER_CRITICAL(&s_flowSnapMux);
    n = (s_flowSnapCount < maxCount) ? s_flowSnapCount : maxCount;
    if (n) memcpy(out, s_flowSnap, (size_t)n * sizeof(out[0]));
    portEXIT_CRITICAL(&s_flowSnapMux);
    return n;
}
#endif // ENABLE_NET_SNIFFER==1
