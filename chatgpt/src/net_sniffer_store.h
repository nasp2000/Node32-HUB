#pragma once
// net_sniffer_store.h — bounded table of last observed values (PSRAM in
// runtime wrapper). Key = protocol + peer + unit + function + kind + address.
// Pure, host-testable inline logic (tests/native/test_net_sniffer.cpp).

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "net_sniffer_proto.h"

#define NET_SNIFFER_STORE_CAPACITY    1024u
#define NET_SNIFFER_STORE_TTL_MS      300000u

struct NetSnifferStoreKey {
    uint32_t peerIp;
    uint32_t clientIp;
    uint32_t offset;
    uint16_t peerPort;
    uint16_t clientPort;
    uint16_t address;
    uint16_t dbNumber;
    uint8_t  protocol;
    uint8_t  unitId;
    uint8_t  functionCode;
    uint8_t  kind;
    uint8_t  area;
    uint8_t  direction;
};

struct NetSnifferValueEntry {
    NetSnifferStoreKey key;
    uint32_t value32;
    uint16_t value;
    uint16_t dataLength;
    uint32_t count;
    uint32_t firstMs;
    uint32_t lastMs;
    uint8_t  used;
    uint8_t  quality;
    uint8_t  exceptionCode;
    uint8_t  errorClass;
};

struct NetSnifferStore {
    NetSnifferValueEntry* entries;
    uint32_t capacity;
    uint32_t active;
    uint32_t updates;
    uint32_t evictions;
    uint32_t expires;
};

static inline bool netSnifferStoreKeyEquals(const NetSnifferStoreKey* a,
                                             const NetSnifferStoreKey* b) {
    return a->peerIp == b->peerIp && a->peerPort == b->peerPort &&
           a->clientIp == b->clientIp && a->clientPort == b->clientPort &&
           a->direction == b->direction &&
           a->offset == b->offset && a->address == b->address &&
           a->dbNumber == b->dbNumber && a->protocol == b->protocol &&
           a->unitId == b->unitId && a->functionCode == b->functionCode &&
           a->kind == b->kind && a->area == b->area;
}

static inline void netSnifferStoreInit(NetSnifferStore* store,
                                        NetSnifferValueEntry* entries,
                                        uint32_t capacity) {
    if (!store) return;
    memset(store, 0, sizeof(*store));
    store->entries = entries;
    store->capacity = entries ? capacity : 0u;
    if (entries && capacity) {
        memset(entries, 0, sizeof(NetSnifferValueEntry) * capacity);
    }
}

static inline void netSnifferStoreReset(NetSnifferStore* store) {
    if (!store) return;
    if (store->entries && store->capacity) {
        memset(store->entries, 0, sizeof(NetSnifferValueEntry) * store->capacity);
    }
    store->active = 0u;
    store->updates = 0u;
    store->evictions = 0u;
    store->expires = 0u;
}

static inline void netSnifferStoreKeyFromObs(const NetSnifferObservation* obs,
                                              NetSnifferStoreKey* key) {
    memset(key, 0, sizeof(*key));
    key->peerIp = obs->peerIp;
    key->peerPort = obs->peerPort;
    key->clientIp = obs->clientIp;
    key->clientPort = obs->clientPort;
    key->direction = obs->direction;
    key->address = obs->address;
    key->offset = obs->offset;
    key->dbNumber = obs->dbNumber;
    key->protocol = obs->protocol;
    key->unitId = obs->unitId;
    key->functionCode = obs->functionCode;
    key->kind = obs->kind;
    key->area = obs->area;
}

static inline bool netSnifferStoreObserveEntry(NetSnifferStore* store,
                                                const NetSnifferObservation* obs) {
    if (!store || !store->entries || store->capacity == 0u || !obs) return false;
    if (obs->protocol == NET_SNIFFER_PROTO_UNKNOWN) return false;
    NetSnifferStoreKey key;
    netSnifferStoreKeyFromObs(obs, &key);

    for (uint32_t i = 0u; i < store->capacity; ++i) {
        NetSnifferValueEntry* e = &store->entries[i];
        if (!e->used) continue;
        if (!netSnifferStoreKeyEquals(&e->key, &key)) continue;
        e->value = obs->value;
        e->value32 = obs->value32;
        e->dataLength = obs->dataLength;
        e->quality = obs->quality;
        e->exceptionCode = obs->exceptionCode;
        e->errorClass = obs->errorClass;
        e->lastMs = obs->ms;
        e->count++;
        store->updates++;
        return true;
    }

    uint32_t slot = store->capacity;
    for (uint32_t i = 0u; i < store->capacity; ++i) {
        if (!store->entries[i].used) {
            slot = i;
            break;
        }
    }
    bool evicted = false;
    if (slot >= store->capacity) {
        slot = 0u;
        uint32_t oldestAge = 0u;
        for (uint32_t i = 0u; i < store->capacity; ++i) {
            uint32_t age = (uint32_t)(obs->ms - store->entries[i].lastMs);
            if (i == 0u || age > oldestAge) {
                oldestAge = age;
                slot = i;
            }
        }
        evicted = true;
        store->evictions++;
    }
    NetSnifferValueEntry* e = &store->entries[slot];
    memset(e, 0, sizeof(*e));
    e->used = 1u;
    e->key = key;
    e->value = obs->value;
    e->value32 = obs->value32;
    e->dataLength = obs->dataLength;
    e->quality = obs->quality;
    e->exceptionCode = obs->exceptionCode;
    e->errorClass = obs->errorClass;
    e->count = 1u;
    e->firstMs = obs->ms;
    e->lastMs = obs->ms;
    if (!evicted) store->active++;
    store->updates++;
    return true;
}

static inline uint32_t netSnifferStoreAge(NetSnifferStore* store, uint32_t nowMs,
                                           uint32_t ttlMs) {
    if (!store || !store->entries || store->capacity == 0u || ttlMs == 0u) return 0u;
    uint32_t removed = 0u;
    for (uint32_t i = 0u; i < store->capacity; ++i) {
        NetSnifferValueEntry* e = &store->entries[i];
        if (!e->used) continue;
        if ((uint32_t)(nowMs - e->lastMs) < ttlMs) continue;
        memset(e, 0, sizeof(*e));
        if (store->active > 0u) store->active--;
        store->expires++;
        removed++;
    }
    return removed;
}

// Filtered/paginated snapshot of active entries in table order.
static inline uint32_t netSnifferStoreQueryFiltered(const NetSnifferStore* store,
                                            uint8_t protocolFilter,
                                            uint32_t clientFilter, uint32_t serverFilter,
                                            uint8_t dirFilter, int32_t flowSlotFilter,
                                            uint32_t offset, uint32_t limit,
                                            NetSnifferValueEntry* out,
                                            uint32_t maxOut, uint32_t* totalOut) {
    (void)flowSlotFilter;
    if (totalOut) *totalOut = 0u;
    if (!store || !store->entries || store->capacity == 0u) return 0u;
    uint32_t total = 0u;
    uint32_t written = 0u;
    for (uint32_t i = 0u; i < store->capacity; ++i) {
        const NetSnifferValueEntry* e = &store->entries[i];
        if (!e->used) continue;
        if (protocolFilter != 0u && e->key.protocol != protocolFilter) continue;
        if (clientFilter != 0u && e->key.clientIp != clientFilter) continue;
        if (serverFilter != 0u && e->key.peerIp != serverFilter) continue;
        if (dirFilter != 0u && (uint8_t)(e->key.direction + 1u) != dirFilter) continue;
        if (out && total >= offset && written < limit && written < maxOut) {
            out[written++] = *e;
        }
        total++;
    }
    if (totalOut) *totalOut = total;
    return written;
}

static inline uint32_t netSnifferStoreQuery(const NetSnifferStore* store,
                                            uint8_t protocolFilter,
                                            uint32_t offset, uint32_t limit,
                                            NetSnifferValueEntry* out,
                                            uint32_t maxOut, uint32_t* totalOut) {
    return netSnifferStoreQueryFiltered(store, protocolFilter, 0u, 0u, 0u, -1,
                                        offset, limit, out, maxOut, totalOut);
}

// Runtime wrapper (PSRAM value pool + short critical section) in net_sniffer_store.cpp.
bool netSnifferStoreRuntimeBegin();
void netSnifferStoreRuntimeEnd();
void netSnifferStoreRuntimeReset();
void netSnifferStoreRuntimeObserve(const NetSnifferObservation* obs);
void netSnifferStoreRuntimeAge(uint32_t nowMs);
uint32_t netSnifferStoreRuntimeCount();
uint32_t netSnifferStoreRuntimeSnapshot(NetSnifferValueEntry* out, uint32_t maxEntries);
uint32_t netSnifferStoreRuntimeQuery(uint8_t protocolFilter, uint32_t offset,
                                     uint32_t limit, NetSnifferValueEntry* out,
                                     uint32_t maxOut, uint32_t* totalOut);
uint32_t netSnifferStoreRuntimeQueryFiltered(uint8_t protocolFilter,
                                             uint32_t clientFilter, uint32_t serverFilter,
                                             uint8_t dirFilter, int32_t flowSlotFilter,
                                             uint32_t offset, uint32_t limit,
                                             NetSnifferValueEntry* out,
                                             uint32_t maxOut, uint32_t* totalOut);
