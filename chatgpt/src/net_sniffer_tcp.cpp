#include "feature_flags.h"
#if ENABLE_NET_SNIFFER==1
// net_sniffer_tcp.cpp — PSRAM flow pool runtime wrapper.

#include "net_sniffer_tcp.h"
#include <esp_heap_caps.h>

static NetSnifferTcpTable s_table;
static NetSnifferTcpFlow* s_flowPool = nullptr;

bool netSnifferTcpRuntimeBegin() {
    if (!s_flowPool) {
        s_flowPool = (NetSnifferTcpFlow*)heap_caps_calloc(
            NET_SNIFFER_TCP_FLOW_CAPACITY, sizeof(NetSnifferTcpFlow),
            MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
        if (!s_flowPool) return false;
    }
    netSnifferTcpTableInit(&s_table, s_flowPool, NET_SNIFFER_TCP_FLOW_CAPACITY);
    return true;
}

void netSnifferTcpRuntimeEnd() {
    if (s_flowPool) {
        netSnifferTcpTableInit(&s_table, s_flowPool, NET_SNIFFER_TCP_FLOW_CAPACITY);
    }
    if (s_flowPool) {
        heap_caps_free(s_flowPool);
        s_flowPool = nullptr;
    }
    netSnifferTcpTableInit(&s_table, nullptr, 0u);
}

void netSnifferTcpRuntimeReset() {
    if (s_flowPool) netSnifferTcpTableReset(&s_table);
}

bool netSnifferTcpRuntimeFeedFrame(const uint8_t* frame, size_t len, uint32_t ms,
                                   NetSnifferTcpChunkCb cb,
                                   NetSnifferTcpSlotResetCb resetCb,
                                   void* user) {
    return netSnifferTcpFeedFrame(&s_table, frame, len, ms, cb, resetCb, user);
}

void netSnifferTcpRuntimeAge(uint32_t nowMs, uint32_t timeoutMs,
                             NetSnifferTcpSlotResetCb resetCb, void* user) {
    netSnifferTcpAge(&s_table, nowMs, timeoutMs, resetCb, user);
}

NetSnifferTcpTable* netSnifferTcpRuntimeTable() {
    return &s_table;
}
#endif // ENABLE_NET_SNIFFER==1
