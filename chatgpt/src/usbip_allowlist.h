#pragma once
// IPv4 allowlist parsing for the USB/IP server (comma-separated IPs / CIDRs).
// Header-only so web validation and the server task share one implementation.

#include <stdint.h>
#include <stddef.h>

namespace usbip_allowlist {

static inline bool isSpace(char c) { return c == ' ' || c == '\t' || c == '\r' || c == '\n'; }

static inline void trim(const char*& s, size_t& len) {
    while (len > 0 && isSpace(*s)) { s++; len--; }
    while (len > 0 && isSpace(s[len - 1])) { len--; }
}

// Parse dotted-quad IPv4 into host byte order (0x01020304 = 1.2.3.4).
static inline bool parseIpv4(const char* s, size_t len, uint32_t& out) {
    trim(s, len);
    if (len == 0 || len > 15) return false;
    uint32_t v = 0;
    size_t i = 0;
    for (int part = 0; part < 4; ++part) {
        if (part > 0) {
            if (i >= len || s[i] != '.') return false;
            i++;
        }
        int digits = 0;
        uint32_t octet = 0;
        while (i < len && s[i] >= '0' && s[i] <= '9') {
            octet = octet * 10u + (uint32_t)(s[i] - '0');
            i++;
            digits++;
            if (digits > 3 || octet > 255u) return false;
        }
        if (digits == 0) return false;
        v = (v << 8) | octet;
    }
    if (i != len) return false;
    out = v;
    return true;
}

// Parse "IP" (prefix 32) or "IP/N" (0..32).
static inline bool parseRule(const char* s, size_t len, uint32_t& net, uint8_t& prefix) {
    trim(s, len);
    if (len == 0) return false;
    size_t slash = len;
    for (size_t i = 0; i < len; ++i) {
        if (s[i] == '/') { slash = i; break; }
    }
    size_t ipLen = slash;
    if (!parseIpv4(s, ipLen, net)) return false;
    if (slash == len) {
        prefix = 32;
        return true;
    }
    size_t pLen = len - slash - 1;
    if (pLen == 0 || pLen > 2) return false;
    uint32_t p = 0;
    for (size_t i = slash + 1; i < len; ++i) {
        if (s[i] < '0' || s[i] > '9') return false;
        p = p * 10u + (uint32_t)(s[i] - '0');
    }
    if (p > 32u) return false;
    prefix = (uint8_t)p;
    return true;
}

static inline uint32_t prefixMask(uint8_t prefix) {
    if (prefix == 0) return 0;
    if (prefix >= 32) return 0xFFFFFFFFu;
    return ~((1u << (32u - prefix)) - 1u);
}

static inline bool ruleMatches(uint32_t clientIpHost, const char* s, size_t len) {
    uint32_t net = 0;
    uint8_t prefix = 32;
    if (!parseRule(s, len, net, prefix)) return false;
    const uint32_t mask = prefixMask(prefix);
    return (clientIpHost & mask) == (net & mask);
}

// Empty/whitespace list is valid (= allow any client). Every entry must be a valid IP or CIDR.
static inline bool listValid(const char* csv) {
    if (!csv) return true;
    const char* p = csv;
    bool any = false;
    for (;;) {
        const char* start = p;
        while (*p && *p != ',') p++;
        const char* tok = start;
        size_t len = (size_t)(p - start);
        trim(tok, len);
        if (len == 0) {
            if (!any && *p == '\0') return true;
            return false;
        }
        any = true;
        uint32_t net = 0;
        uint8_t prefix = 32;
        if (!parseRule(tok, len, net, prefix)) return false;
        if (*p == ',') {
            p++;
            if (*p == '\0') return false;
            continue;
        }
        return true;
    }
}

// Empty/whitespace list allows everyone; a non-empty list fails closed on bad entries.
static inline bool matches(uint32_t clientIpHost, const char* csv) {
    if (!csv) return true;
    bool hasEntry = false;
    bool matched = false;
    const char* p = csv;
    while (*p) {
        const char* start = p;
        while (*p && *p != ',') p++;
        const char* tok = start;
        size_t len = (size_t)(p - start);
        trim(tok, len);
        if (len == 0) {
            if (*p == ',') { p++; continue; }
            continue;
        }
        hasEntry = true;
        uint32_t net = 0;
        uint8_t prefix = 32;
        if (!parseRule(tok, len, net, prefix)) return false;
        if (ruleMatches(clientIpHost, tok, len)) matched = true;
        if (*p == ',') p++;
    }
    return hasEntry ? matched : true;
}

} // namespace usbip_allowlist
