#pragma once
// net_sniffer.h — public API for the passive network sniffer (Phase 3: TCP + Modbus TCP + S7comm + FINS detect).
// Compiled only when ENABLE_NET_SNIFFER==1; inline stubs otherwise.

#include <stdint.h>
#include <string.h>
#include "feature_flags.h"
#include "net_sniffer_capture.h"

struct NetSnifferWorkerCounters {
    uint32_t framesProcessed;
    uint32_t bytesProcessed;
};

struct NetSnifferFlowStatus {
    uint32_t active;
    uint32_t capacity;
    uint32_t created;
    uint32_t expired;
};

struct NetSnifferStatus {
    bool ready;
    bool workerRunning;
    bool promiscuous;
    uint32_t parseVersion;
    uint32_t queueCapacity;
    NetSnifferCaptureCounters capture;
    NetSnifferWorkerCounters worker;
    NetSnifferFlowStatus flows;
};

#if ENABLE_NET_SNIFFER==1
bool netSnifferBegin();
void netSnifferStop();
bool netSnifferIsReady();
bool netSnifferSnapshot(NetSnifferStatus* out);
void netSnifferReset();
#else
static inline bool netSnifferBegin() { return false; }
static inline void netSnifferStop() {}
static inline bool netSnifferIsReady() { return false; }
static inline bool netSnifferSnapshot(NetSnifferStatus* out) {
    if (out) memset(out, 0, sizeof(*out));
    return false;
}
static inline void netSnifferReset() {}
#endif
