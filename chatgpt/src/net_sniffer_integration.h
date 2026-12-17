#pragma once
// net_sniffer_integration.h — bridge from passive sniffer observations to the
// pack's standard CSV sinks and RX/recipient-rule pipeline.
// Kept separate from net_sniffer.cpp so the capture/store core stays read-only
// on the wire and has no dependency on Modbus poll/diagnostics code.

#include "feature_flags.h"

#if ENABLE_NET_SNIFFER==1

#include <stddef.h>
#include <stdint.h>
#include "net_sniffer_proto.h"
#include "net_sniffer_match.h"

typedef void (*NetSnifferLineInjectFn)(const char* line, size_t len);

// Register the RX injector (normally diagnostics' snifferInjectLine). nullptr
// disables RX injection.
void netSnifferIntegrationSetRxInject(NetSnifferLineInjectFn fn);

// Reload CSV toggles + match rules from configManager section "sniffer"
// (/config/sniffer.json). Called lazily on first observation and after save.
void netSnifferIntegrationReloadConfig();

// Write one observation to the raw SNIFFER day CSV and/or matched rules to the
// standard MODBUS day CSV (the selected daily report). No-op when the clock is
// not ready or both options are off.
void netSnifferCsvLogObservation(const NetSnifferObservation* obs);

// Build a compact RX line and hand it to the registered injector, so
// recipients/alerts see passively observed values too.
void netSnifferRxInjectObservation(const NetSnifferObservation* obs);

#endif
