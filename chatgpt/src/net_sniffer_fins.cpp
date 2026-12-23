#include "feature_flags.h"
#if ENABLE_NET_SNIFFER==1
// net_sniffer_fins.cpp — PSRAM FINS parser-context pool runtime wrapper.

#include "net_sniffer_fins.h"
#include "net_sniffer_tcp.h"
#include <esp_heap_caps.h>
#include <string.h>

static NetSnifferFinsCtx* s_ctxs = nullptr;

bool netSnifferFinsRuntimeBegin() {
    if (!s_ctxs) {
        s_ctxs = (NetSnifferFinsCtx*)heap_caps_calloc(
            NET_SNIFFER_TCP_FLOW_CAPACITY, sizeof(NetSnifferFinsCtx),
            MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
        if (!s_ctxs) return false;
    }
    for (uint32_t i = 0u; i < NET_SNIFFER_TCP_FLOW_CAPACITY; ++i) {
        netSnifferFinsCtxInit(&s_ctxs[i]);
    }
    return true;
}

void netSnifferFinsRuntimeEnd() {
    if (s_ctxs) {
        heap_caps_free(s_ctxs);
        s_ctxs = nullptr;
    }
}

void netSnifferFinsRuntimeReset() {
    if (!s_ctxs) return;
    for (uint32_t i = 0u; i < NET_SNIFFER_TCP_FLOW_CAPACITY; ++i) {
        netSnifferFinsCtxInit(&s_ctxs[i]);
    }
}

void netSnifferFinsRuntimeResetSlot(uint32_t slot) {
    if (!s_ctxs || slot >= NET_SNIFFER_TCP_FLOW_CAPACITY) return;
    netSnifferFinsCtxInit(&s_ctxs[slot]);
}

void netSnifferFinsRuntimeFeed(uint32_t slot, const NetSnifferTuple* tuple,
                               uint8_t flowDirection, const uint8_t* data, size_t len,
                               uint32_t ms, uint8_t quality,
                               NetSnifferFinsObsCb cb, void* user) {
    if (!s_ctxs || slot >= NET_SNIFFER_TCP_FLOW_CAPACITY) return;
    netSnifferFinsFeed(&s_ctxs[slot], tuple, flowDirection, data, len, ms, quality, cb, user);
}

uint32_t netSnifferFinsRuntimeMalformedTotal() {
    if (!s_ctxs) return 0u;
    uint32_t t = 0u;
    for (uint32_t i = 0u; i < NET_SNIFFER_TCP_FLOW_CAPACITY; ++i) t += s_ctxs[i].malformed;
    return t;
}
#endif // ENABLE_NET_SNIFFER==1
