#pragma once
// VID:PID export blocklist for the USB/IP server (comma-separated hex pairs).
// Empty list exports every CDC device; invalid entries fail closed.

#include <stdint.h>
#include <stddef.h>

namespace usb_device_blocklist {

static inline bool isSpace(char c) { return c == ' ' || c == '\t' || c == '\r' || c == '\n'; }
static inline void trim(const char*& s, size_t& len) {
    while (len > 0 && isSpace(*s)) { s++; len--; }
    while (len > 0 && isSpace(s[len - 1])) { len--; }
}
static inline int hexVal(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}
static inline bool parsePair(const char* s, size_t len, uint16_t& vid, uint16_t& pid) {
    trim(s, len);
    if (len != 9 || s[4] != ':') return false;
    uint32_t v = 0, p = 0;
    for (int i = 0; i < 4; ++i) {
        int hv = hexVal(s[i]);
        int hp = hexVal(s[5 + i]);
        if (hv < 0 || hp < 0) return false;
        v = (v << 4) | (uint32_t)hv;
        p = (p << 4) | (uint32_t)hp;
    }
    vid = (uint16_t)v;
    pid = (uint16_t)p;
    return true;
}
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
        uint16_t v = 0, d = 0;
        if (!parsePair(tok, len, v, d)) return false;
        if (*p == ',') {
            p++;
            if (*p == '\0') return false;
            continue;
        }
        return true;
    }
}
// Returns true when the device should be hidden/blocked. Invalid list fails closed.
static inline bool matches(uint16_t vid, uint16_t pid, const char* csv) {
    if (!csv) return false;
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
        uint16_t v = 0, d = 0;
        if (!parsePair(tok, len, v, d)) return true; // fail closed on malformed list
        if (v == vid && d == pid) matched = true;
        if (*p == ',') p++;
    }
    return hasEntry && matched;
}

} // namespace usb_device_blocklist
