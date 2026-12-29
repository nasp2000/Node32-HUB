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
    uint32_t unknown;
};

#define NET_SNIFFER_FLOW_SNAPSHOT_MAX 16u
struct NetSnifferFlowInfo {
    uint32_t clientIp;
    uint16_t clientPort;
    uint32_t serverIp;
    uint16_t serverPort;
    uint8_t  protocol;
    uint8_t  guess;      // NetSnifferGuess hint (port/magic; differs when unknown/foreign)
    uint8_t  active;
    uint8_t  pad[2];
    uint32_t frames;
    uint32_t bytes;
    uint32_t requestFrames;
    uint32_t responseFrames;
    uint32_t firstMs;
    uint32_t lastMs;
};

#define NET_SNIFFER_S7_REJ_SLOTS 11u
// S7 parser rejection breakdown + first rejected frame head (diagnostics only).
struct NetSnifferS7Diag {
    uint32_t reject[NET_SNIFFER_S7_REJ_SLOTS];
    uint8_t  sample[32];
    uint8_t  sampleLen;
};

#define NET_SNIFFER_S7P_FN_SLOTS 19u
// S7CommPlus (0x72) header-level diagnostics (S7-1500 HMI/TIA traffic).
#define NET_SNIFFER_S7P_NAME_SLOTS 16u
struct NetSnifferS7PlusDiag {
    uint32_t total;
    uint32_t v1, v2, v3, other;
    uint32_t keepalive, continuation, malformed;
    uint32_t requests, responses, notifications, funcsUnknown;
    uint32_t values;
    uint32_t funcs[NET_SNIFFER_S7P_FN_SLOTS];
    uint8_t  sample[32];
    uint8_t  sampleLen;
    uint8_t  nameCount;
    char     names[NET_SNIFFER_S7P_NAME_SLOTS][24];
    uint8_t  reqSample[64];
    uint8_t  reqSampleLen;
    uint8_t  unkSample[64];
    uint8_t  unkSampleLen;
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
    uint32_t parserMalformed;
    uint32_t parserUnsupported;
    uint32_t parserUnmatched;
    uint32_t tcpMalformed;
    NetSnifferS7Diag s7diag;
    NetSnifferS7PlusDiag s7p;
};

#if ENABLE_NET_SNIFFER==1
struct NetSnifferObservation; // fwd (net_sniffer_proto.h)
typedef void (*NetSnifferCsvFn)(const NetSnifferObservation* obs);
typedef void (*NetSnifferRxFn)(const NetSnifferObservation* obs);

bool netSnifferBegin();
void netSnifferStop();
bool netSnifferIsReady();
bool netSnifferSnapshot(NetSnifferStatus* out);
void netSnifferReset();
// Runtime enable/disable (starts/stops capture + worker; not persisted).
bool netSnifferSetEnabled(bool enable);
// Ethernet netif reinit hook: reapplies MAC promiscuous when enabled.
void netSnifferNotifyEthernetReady();
// Optional pack integration: log observed values to the module day CSV and
// inject RX lines for recipient/alert rules. nullptr disables a sink.
void netSnifferSetIntegrationCallbacks(NetSnifferCsvFn csvFn, NetSnifferRxFn rxFn);
void netSnifferNoteRxInject();
uint32_t netSnifferRxInjects();
uint8_t netSnifferFlowsSnapshot(NetSnifferFlowInfo* out, uint8_t maxCount);
// Parser diagnostic totals (summed across PSRAM flow-slot contexts).
uint32_t netSnifferModbusRuntimeMalformedTotal();
uint32_t netSnifferModbusRuntimeUnmatchedTotal();
uint32_t netSnifferS7RuntimeMalformedTotal();
uint32_t netSnifferS7RuntimeUnsupportedTotal();
uint32_t netSnifferS7RuntimeUnmatchedTotal();
void netSnifferS7RuntimeDiag(NetSnifferS7Diag* out);
void netSnifferS7PlusRuntimeDiag(NetSnifferS7PlusDiag* out);
uint32_t netSnifferFinsRuntimeMalformedTotal();
#else
static inline bool netSnifferBegin() { return false; }
static inline void netSnifferStop() {}
static inline bool netSnifferIsReady() { return false; }
static inline bool netSnifferSnapshot(NetSnifferStatus* out) {
    if (out) memset(out, 0, sizeof(*out));
    return false;
}
static inline void netSnifferReset() {}
static inline bool netSnifferSetEnabled(bool) { return false; }
static inline void netSnifferNotifyEthernetReady() {}
static inline void netSnifferSetIntegrationCallbacks(void (*)(const void*), void (*)(const void*)) {}
static inline void netSnifferNoteRxInject() {}
static inline uint32_t netSnifferRxInjects() { return 0; }
static inline void netSnifferS7RuntimeDiag(NetSnifferS7Diag* out) { if (out) memset(out, 0, sizeof(*out)); }
static inline void netSnifferS7PlusRuntimeDiag(NetSnifferS7PlusDiag* out) { if (out) memset(out, 0, sizeof(*out)); }
static inline uint8_t netSnifferFlowsSnapshot(NetSnifferFlowInfo*, uint8_t) { return 0; }
#endif
