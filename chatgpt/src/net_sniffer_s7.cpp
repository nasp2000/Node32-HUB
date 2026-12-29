#include "feature_flags.h"
#if ENABLE_NET_SNIFFER==1
// net_sniffer_s7.cpp — PSRAM S7 parser-context pool runtime wrapper.

#include "net_sniffer.h"
#include "net_sniffer_s7.h"
#include "net_sniffer_tcp.h"
#include <esp_heap_caps.h>
#include <string.h>

static NetSnifferS7Ctx* s_ctxs = nullptr;

bool netSnifferS7RuntimeBegin() {
    if (!s_ctxs) {
        s_ctxs = (NetSnifferS7Ctx*)heap_caps_calloc(
            NET_SNIFFER_TCP_FLOW_CAPACITY, sizeof(NetSnifferS7Ctx),
            MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
        if (!s_ctxs) return false;
    }
    for (uint32_t i = 0u; i < NET_SNIFFER_TCP_FLOW_CAPACITY; ++i) {
        netSnifferS7CtxInit(&s_ctxs[i]);
    }
    return true;
}

void netSnifferS7RuntimeEnd() {
    if (s_ctxs) {
        heap_caps_free(s_ctxs);
        s_ctxs = nullptr;
    }
}

void netSnifferS7RuntimeReset() {
    if (!s_ctxs) return;
    for (uint32_t i = 0u; i < NET_SNIFFER_TCP_FLOW_CAPACITY; ++i) {
        netSnifferS7CtxInit(&s_ctxs[i]);
    }
}

void netSnifferS7RuntimeResetSlot(uint32_t slot) {
    if (!s_ctxs || slot >= NET_SNIFFER_TCP_FLOW_CAPACITY) return;
    netSnifferS7CtxInit(&s_ctxs[slot]);
}

void netSnifferS7RuntimeFeed(uint32_t slot, const NetSnifferTuple* tuple,
                              uint8_t flowDirection, const uint8_t* data,
                              size_t len, uint32_t ms, uint8_t quality,
                              uint8_t discontinuity, NetSnifferObsCb cb,
                              void* user) {
    if (!s_ctxs || slot >= NET_SNIFFER_TCP_FLOW_CAPACITY) return;
    netSnifferS7Feed(&s_ctxs[slot], tuple, flowDirection, data, len, ms,
                     quality, discontinuity, cb, user);
}

uint32_t netSnifferS7RuntimeMalformedTotal() {
    if (!s_ctxs) return 0u;
    uint32_t t = 0u;
    for (uint32_t i = 0u; i < NET_SNIFFER_TCP_FLOW_CAPACITY; ++i) t += s_ctxs[i].framesMalformed;
    return t;
}
uint32_t netSnifferS7RuntimeUnsupportedTotal() {
    if (!s_ctxs) return 0u;
    uint32_t t = 0u;
    for (uint32_t i = 0u; i < NET_SNIFFER_TCP_FLOW_CAPACITY; ++i) t += s_ctxs[i].framesUnsupported;
    return t;
}
uint32_t netSnifferS7RuntimeUnmatchedTotal() {
    if (!s_ctxs) return 0u;
    uint32_t t = 0u;
    for (uint32_t i = 0u; i < NET_SNIFFER_TCP_FLOW_CAPACITY; ++i) t += s_ctxs[i].unmatched;
    return t;
}

void netSnifferS7PlusRuntimeDiag(NetSnifferS7PlusDiag* out) {
    if (!out) return;
    memset(out, 0, sizeof(*out));
    if (!s_ctxs) return;
    for (uint32_t i = 0u; i < NET_SNIFFER_TCP_FLOW_CAPACITY; ++i) {
        const NetSnifferS7Ctx* c = &s_ctxs[i];
        out->total += c->s7pTotal;
        out->v1 += c->s7pV1;
        out->v2 += c->s7pV2;
        out->v3 += c->s7pV3;
        out->other += c->s7pOther;
        out->keepalive += c->s7pKeepalive;
        out->continuation += c->s7pContinuation;
        out->malformed += c->s7pMalformed;
        out->requests += c->s7pRequests;
        out->responses += c->s7pResponses;
        out->notifications += c->s7pNotifications;
        out->funcsUnknown += c->s7pFuncsUnknown;
        out->values += c->s7pValues;
        for (uint32_t f = 0u; f < (uint32_t)NET_SNIFFER_S7P_FN_COUNT; ++f) {
            out->funcs[f] += c->s7pFuncs[f];
        }
        if (out->sampleLen == 0u && c->s7pSampleLen > 0u) {
            memcpy(out->sample, c->s7pSample, c->s7pSampleLen);
            out->sampleLen = c->s7pSampleLen;
        }
        if (out->reqSampleLen == 0u && c->s7pReqSampleLen > 0u) {
            memcpy(out->reqSample, c->s7pReqSample, c->s7pReqSampleLen);
            out->reqSampleLen = c->s7pReqSampleLen;
        }
        if (out->unkSampleLen == 0u && c->s7pUnkSampleLen > 0u) {
            memcpy(out->unkSample, c->s7pUnkSample, c->s7pUnkSampleLen);
            out->unkSampleLen = c->s7pUnkSampleLen;
        }
        for (uint8_t n = 0u; n < c->s7pNameCount && out->nameCount < NET_SNIFFER_S7P_NAME_SLOTS; ++n) {
            bool dup = false;
            for (uint8_t k = 0u; k < out->nameCount; ++k) {
                if (strncmp(out->names[k], c->s7pNames[n], sizeof(out->names[k])) == 0) {
                    dup = true;
                    break;
                }
            }
            if (dup) continue;
            memcpy(out->names[out->nameCount], c->s7pNames[n], sizeof(out->names[0]));
            out->names[out->nameCount][sizeof(out->names[0]) - 1u] = '\0';
            out->nameCount++;
        }
    }
}

void netSnifferS7RuntimeDiag(NetSnifferS7Diag* out) {
    if (!out) return;
    memset(out, 0, sizeof(*out));
    if (!s_ctxs) return;
    for (uint32_t i = 0u; i < NET_SNIFFER_TCP_FLOW_CAPACITY; ++i) {
        for (uint32_t r = 0u; r < (uint32_t)NET_SNIFFER_S7_REJ_COUNT; ++r) {
            out->reject[r] += s_ctxs[i].reject[r];
        }
        if (out->sampleLen == 0u && s_ctxs[i].sampleLen > 0u) {
            memcpy(out->sample, s_ctxs[i].sample, s_ctxs[i].sampleLen);
            out->sampleLen = s_ctxs[i].sampleLen;
        }
    }
}
#endif // ENABLE_NET_SNIFFER==1
