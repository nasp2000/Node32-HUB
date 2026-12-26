#pragma once
// net_sniffer_integration.h — bridge from passive sniffer observations to the
// pack's standard CSV sinks and RX/recipient-rule pipeline. CSV lines are
// buffered in PSRAM and flushed at the configured sdcard.flush_interval (30m
// default) or earlier when the buffer fills. Kept separate from net_sniffer.cpp
// so the capture/store core stays read-only on the wire.

#include "feature_flags.h"

#if ENABLE_NET_SNIFFER==1

#include <stddef.h>
#include <stdint.h>
#include "net_sniffer_proto.h"
#include "net_sniffer_match.h"
#include "net_sniffer_symbols.h"
#include "net_sniffer_endpoints.h"

typedef void (*NetSnifferLineInjectFn)(const char* line, size_t len);

// Register the RX injector (normally diagnostics' snifferInjectLine). nullptr
// disables RX injection.
void netSnifferIntegrationSetRxInject(NetSnifferLineInjectFn fn);

// Reload CSV toggles + match rules + persisted enabled flag from configManager
// section "sniffer" (/config/sniffer.json). Called lazily on first observation
// and after save; lock-free for readers (double-buffered rule sets).
void netSnifferIntegrationReloadConfig();
bool netSnifferIntegrationEnabled();
// Learn symbols from enabled devices in /config/modbus. Read-only variant for
// the UI preview; auto variant merges missing entries (log_daily=true) into
// /config/sniffer.json and reloads the integration.
uint8_t netSnifferLearnSymbolsFromDevices(NetSnifferSymbol* out, uint8_t maxCount);
bool netSnifferAutoLearnFromDevices();
// True when the last observation matched a rule or a log_daily symbol (the
// condition that writes the daily CSV); used to highlight the injected RX line.
bool netSnifferIntegrationLastObservationMatched();

// Read-only CSV destination preview for one observation (Observed values UI).
struct NetSnifferCsvClass {
    bool raw_enabled;
    bool daily_enabled;
    uint8_t daily_source;    // 0 none, 1 rule, 2 log_daily symbol
    bool raw_due;            // log now vs throttled by raw_sample_interval_s
    bool daily_due;
    uint32_t raw_wait_ms;    // remaining throttle (0 when due)
    uint32_t daily_wait_ms;
    char label[24];
    char unit[12];
    double scaled;
};
void netSnifferIntegrationClassify(const NetSnifferObservation* obs, NetSnifferCsvClass* out);

// Queue one observation: raw SNIFFER day CSV (all observations) and/or matched
// rules to the standard MODBUS day CSV. Writes happen on flush/overflow.
void netSnifferCsvLogObservation(const NetSnifferObservation* obs);

// Scheduled flush hook called every loop (honours sdcard.flush_interval 10m/30m/60m).
void netSnifferCsvLoop();
// Force flush (reboot/disable/config change); returns true if nothing failed.
bool netSnifferCsvFlushNow();
// Reset CSV counters/buffers (used by the confirmed sniffer Reset button).
void netSnifferCsvResetState();

// Read-only CSV counters for status/UI.
uint32_t netSnifferCsvRawLines();
uint32_t netSnifferCsvDailyLines();
uint32_t netSnifferCsvBufferedBytes();
uint32_t netSnifferCsvDroppedLines();
bool netSnifferCsvLastOk();
uint32_t netSnifferCsvLastFlushMs();
uint32_t netSnifferCsvDailyRuleLines();
uint32_t netSnifferCsvDailySymbolLines();
uint32_t netSnifferCsvDailyThrottled();
uint32_t netSnifferCsvDailyClockSkipped();
bool netSnifferCsvLastDailyLine(char* out, size_t cap);
// Per-rule match counters (order matches active rule array); returns copied count.
uint8_t netSnifferRuleHits(uint32_t* out, uint8_t maxCount);
// Endpoint dictionary lookup (IP -> sanitized name + role). Returns true when found.
bool netSnifferEndpointLookup(uint32_t ip, char* name, size_t nameCap, uint8_t* role);

// Resolve an observation key against the active symbol dictionary (S7/Modbus/Omron).
// Returns true and fills name/unit/scaled when a symbol matches.
bool netSnifferResolveSymbol(uint8_t protocol, uint32_t peerIp, uint16_t unitId,
                             uint8_t area, uint16_t dbNumber, uint32_t offset,
                             uint16_t address, uint32_t value, uint32_t value32,
                             uint16_t dataLen, char* name, size_t nameCap,
                             char* unit, size_t unitCap, double* scaled);

// Build a compact RX line and hand it to the registered injector, so
// recipients/alerts see passively observed values too.
void netSnifferRxInjectObservation(const NetSnifferObservation* obs);

#endif
