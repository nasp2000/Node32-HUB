#pragma once
// net_sniffer_integration.h — bridge from passive sniffer observations to the
// pack's standard CSV sink and RX/recipient-rule pipeline.
// Keep this separate from net_sniffer.cpp so the capture/store core stays
// read-only and has no dependency on the Modbus poll/diagnostics code.

#include "feature_flags.h"

#if ENABLE_NET_SNIFFER==1

#include <stddef.h>
#include <stdint.h>
#include "net_sniffer_proto.h"

typedef void (*NetSnifferLineInjectFn)(const char* line, size_t len);

// Register the RX injector (normally diagnostics' snifferInjectLine). nullptr
// disables RX injection.
void netSnifferIntegrationSetRxInject(NetSnifferLineInjectFn fn);

// Write one observation as a standard Modbus day-CSV row (same sink/layout as
// modbus_poll). No-op when ENABLE_MODBUS==0 or the clock is not ready.
void netSnifferCsvLogObservation(const NetSnifferObservation* obs);

// Build a compact RX line and hand it to the registered injector, so
// recipients/alerts see passively observed values too.
void netSnifferRxInjectObservation(const NetSnifferObservation* obs);

#endif
