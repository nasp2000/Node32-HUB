#pragma once
// net_sniffer_fins.h — FINS detection-only (Phase 3). Detects port 9600 or
// the "FINS" magic header; the parser stub returns UNSUPPORTED. A future
// net_sniffer_fins.cpp will own the actual FINS decoder.

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "net_sniffer_proto.h"

#define NET_SNIFFER_FINS_MAGIC_LEN 4u

enum NetSnifferFinsResult : uint8_t {
    NET_SNIFFER_FINS_NONE        = 0,
    NET_SNIFFER_FINS_UNSUPPORTED = 1
};

struct NetSnifferFinsDetection {
    uint8_t detected;
    uint8_t unsupported;
    uint8_t matchedPort;
    uint8_t matchedHeader;
};

static inline bool netSnifferFinsDetectPort(const NetSnifferTuple* tuple) {
    if (!tuple) return false;
    return tuple->srcPort == NET_SNIFFER_FINS_PORT ||
           tuple->dstPort == NET_SNIFFER_FINS_PORT;
}

static inline bool netSnifferFinsDetectHeader(const uint8_t* data, size_t len) {
    if (!data || len < NET_SNIFFER_FINS_MAGIC_LEN) return false;
    return data[0] == (uint8_t)'F' && data[1] == (uint8_t)'I' &&
           data[2] == (uint8_t)'N' && data[3] == (uint8_t)'S';
}

static inline NetSnifferFinsDetection netSnifferFinsProbe(const NetSnifferTuple* tuple,
                                                           const uint8_t* data,
                                                           size_t len) {
    NetSnifferFinsDetection out;
    memset(&out, 0, sizeof(out));
    out.matchedPort = netSnifferFinsDetectPort(tuple) ? 1u : 0u;
    out.matchedHeader = netSnifferFinsDetectHeader(data, len) ? 1u : 0u;
    out.detected = (out.matchedPort || out.matchedHeader) ? 1u : 0u;
    out.unsupported = out.detected ? 1u : 0u;
    return out;
}

// Parser stub: no FINS decoding in this delivery; always reports unsupported
// when the stream is recognizable as FINS (port or magic header).
static inline uint8_t netSnifferFinsFeed(const NetSnifferTuple* tuple,
                                          const uint8_t* data, size_t len) {
    NetSnifferFinsDetection d = netSnifferFinsProbe(tuple, data, len);
    return d.unsupported ? (uint8_t)NET_SNIFFER_FINS_UNSUPPORTED
                         : (uint8_t)NET_SNIFFER_FINS_NONE;
}
