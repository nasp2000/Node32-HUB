#include "feature_flags.h"
#if ENABLE_NET_SNIFFER==1
// net_sniffer_modbus_tcp.cpp — PSRAM parser-context pool runtime wrapper.

#include "net_sniffer_modbus_tcp.h"
#include "net_sniffer_tcp.h"
#include <esp_heap_caps.h>
#include <string.h>

static NetSnifferModbusCtx* s_ctxs = nullptr;

bool netSnifferModbusRuntimeBegin() {
    if (!s_ctxs) {
        s_ctxs = (NetSnifferModbusCtx*)heap_caps_calloc(
            NET_SNIFFER_TCP_FLOW_CAPACITY, sizeof(NetSnifferModbusCtx),
            MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
        if (!s_ctxs) return false;
    }
    for (uint32_t i = 0u; i < NET_SNIFFER_TCP_FLOW_CAPACITY; ++i) {
        netSnifferModbusCtxInit(&s_ctxs[i]);
    }
    return true;
}

void netSnifferModbusRuntimeEnd() {
    if (s_ctxs) {
        heap_caps_free(s_ctxs);
        s_ctxs = nullptr;
    }
}

void netSnifferModbusRuntimeReset() {
    if (!s_ctxs) return;
    for (uint32_t i = 0u; i < NET_SNIFFER_TCP_FLOW_CAPACITY; ++i) {
        netSnifferModbusCtxInit(&s_ctxs[i]);
    }
}

void netSnifferModbusRuntimeResetSlot(uint32_t slot) {
    if (!s_ctxs || slot >= NET_SNIFFER_TCP_FLOW_CAPACITY) return;
    netSnifferModbusCtxInit(&s_ctxs[slot]);
}

void netSnifferModbusRuntimeFeed(uint32_t slot, const NetSnifferTuple* tuple,
                                  uint8_t flowDirection, const uint8_t* data,
                                  size_t len, uint32_t ms, uint8_t quality,
                                  uint8_t discontinuity,
                                  NetSnifferModbusObsCb cb, void* user) {
    if (!s_ctxs || slot >= NET_SNIFFER_TCP_FLOW_CAPACITY) return;
    netSnifferModbusFeed(&s_ctxs[slot], tuple, flowDirection, data, len, ms,
                         quality, discontinuity, cb, user);
}

uint32_t netSnifferModbusRuntimeMalformedTotal() {
    if (!s_ctxs) return 0u;
    uint32_t t = 0u;
    for (uint32_t i = 0u; i < NET_SNIFFER_TCP_FLOW_CAPACITY; ++i) t += s_ctxs[i].framesMalformed;
    return t;
}
uint32_t netSnifferModbusRuntimeUnmatchedTotal() {
    if (!s_ctxs) return 0u;
    uint32_t t = 0u;
    for (uint32_t i = 0u; i < NET_SNIFFER_TCP_FLOW_CAPACITY; ++i) t += s_ctxs[i].unmatched;
    return t;
}
#endif // ENABLE_NET_SNIFFER==1
