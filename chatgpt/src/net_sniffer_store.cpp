#include "feature_flags.h"
#if ENABLE_NET_SNIFFER==1
// net_sniffer_store.cpp — PSRAM value table runtime wrapper.
// A short spinlock protects observe/age/snapshot between worker and HTTP.

#include "net_sniffer_store.h"
#include "net_sniffer_proto.h"
#include <Arduino.h>
#include <esp_heap_caps.h>
#include <freertos/FreeRTOS.h>
#include <string.h>

static NetSnifferStore s_store;
static NetSnifferValueEntry* s_entries = nullptr;
static portMUX_TYPE s_mux = portMUX_INITIALIZER_UNLOCKED;

bool netSnifferStoreRuntimeBegin() {
    if (!s_entries) {
        s_entries = (NetSnifferValueEntry*)heap_caps_calloc(
            NET_SNIFFER_STORE_CAPACITY, sizeof(NetSnifferValueEntry),
            MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
        if (!s_entries) return false;
    }
    portENTER_CRITICAL(&s_mux);
    netSnifferStoreInit(&s_store, s_entries, NET_SNIFFER_STORE_CAPACITY);
    portEXIT_CRITICAL(&s_mux);
    return true;
}

void netSnifferStoreRuntimeEnd() {
    portENTER_CRITICAL(&s_mux);
    netSnifferStoreInit(&s_store, nullptr, 0u);
    portEXIT_CRITICAL(&s_mux);
    if (s_entries) {
        heap_caps_free(s_entries);
        s_entries = nullptr;
    }
}

void netSnifferStoreRuntimeReset() {
    portENTER_CRITICAL(&s_mux);
    netSnifferStoreReset(&s_store);
    portEXIT_CRITICAL(&s_mux);
}

void netSnifferStoreRuntimeObserve(const NetSnifferObservation* obs) {
    if (!obs) return;
    portENTER_CRITICAL(&s_mux);
    if (s_entries) netSnifferStoreObserveEntry(&s_store, obs);
    portEXIT_CRITICAL(&s_mux);
}

void netSnifferStoreRuntimeAge(uint32_t nowMs) {
    portENTER_CRITICAL(&s_mux);
    if (s_entries) netSnifferStoreAge(&s_store, nowMs, NET_SNIFFER_STORE_TTL_MS);
    portEXIT_CRITICAL(&s_mux);
}

uint32_t netSnifferStoreRuntimeCount() {
    portENTER_CRITICAL(&s_mux);
    uint32_t count = s_store.active;
    portEXIT_CRITICAL(&s_mux);
    return count;
}

uint32_t netSnifferStoreRuntimeSnapshot(NetSnifferValueEntry* out, uint32_t maxEntries) {
    if (!out || maxEntries == 0u) return 0u;
    uint32_t written = 0u;
    portENTER_CRITICAL(&s_mux);
    if (s_store.entries) {
        for (uint32_t i = 0u; i < s_store.capacity && written < maxEntries; ++i) {
            if (!s_store.entries[i].used) continue;
            out[written++] = s_store.entries[i];
        }
    }
    portEXIT_CRITICAL(&s_mux);
    return written;
}

uint32_t netSnifferStoreRuntimeQueryFiltered(uint8_t protocolFilter,
                                             uint32_t clientFilter, uint32_t serverFilter,
                                             uint8_t dirFilter, int32_t flowSlotFilter,
                                             uint32_t offset, uint32_t limit,
                                             NetSnifferValueEntry* out,
                                             uint32_t maxOut, uint32_t* totalOut) {
    uint32_t written = 0u;
    portENTER_CRITICAL(&s_mux);
    written = netSnifferStoreQueryFiltered(&s_store, protocolFilter, clientFilter,
                                           serverFilter, dirFilter, flowSlotFilter,
                                           offset, limit, out, maxOut, totalOut);
    portEXIT_CRITICAL(&s_mux);
    return written;
}

uint32_t netSnifferStoreRuntimeQuery(uint8_t protocolFilter, uint32_t offset,
                                     uint32_t limit, NetSnifferValueEntry* out,
                                     uint32_t maxOut, uint32_t* totalOut) {
    return netSnifferStoreRuntimeQueryFiltered(protocolFilter, 0u, 0u, 0u, -1,
                                               offset, limit, out, maxOut, totalOut);
}
#endif // ENABLE_NET_SNIFFER==1
