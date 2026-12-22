#pragma once
// Per-device display aliases for the USB Server page: "vid:pid=Alias, ..." CSV.
// Cosmetic only; invalid lists are rejected at config save and ignored at render.

#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <stdio.h>

namespace usb_device_aliases {

static inline bool isSpace(char c) { return c == ' ' || c == '\t' || c == '\r' || c == '\n'; }
static inline void trim(const char*& s, size_t& len) {
    while (len > 0 && isSpace(*s)) { s++; len--; }
    while (len > 0 && isSpace(s[len - 1])) len--;
}
static inline int hexVal(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}
static inline bool parsePair(const char* s, size_t len, uint16_t& vid, uint16_t& pid, size_t& consumed) {
    trim(s, len);
    if (len < 10 || s[4] != ':') return false;
    // Allow "vid:pid=alias"; pair is exactly 9 chars after trimming leading spaces.
    if (len < 10) return false;
    size_t p = 0;
    while (p < len && isSpace(s[p])) p++;
    if (p + 10 > len || s[p + 4] != ':') return false;
    uint32_t v = 0, d = 0;
    for (int i = 0; i < 4; ++i) {
        int hv = hexVal(s[p + i]);
        int hd = hexVal(s[p + 5 + i]);
        if (hv < 0 || hd < 0) return false;
        v = (v << 4) | (uint32_t)hv;
        d = (d << 4) | (uint32_t)hd;
    }
    vid = (uint16_t)v; pid = (uint16_t)d; consumed = p + 9;
    return true;
}
static inline bool entryValid(const char* s, size_t len) {
    uint16_t v = 0, d = 0; size_t used = 0;
    if (!parsePair(s, len, v, d, used)) return false;
    if (len <= used || s[used] != '=') return false;
    const char* a = s + used + 1;
    size_t alen = len - used - 1;
    trim(a, alen);
    if (alen == 0 || alen > 40) return false;
    for (size_t i = 0; i < alen; ++i) {
        unsigned char c = (unsigned char)a[i];
        if (c < 0x20 || c > 0x7E || c == ',' || c == '=') return false;
    }
    return true;
}
static inline bool listValid(const char* csv) {
    if (!csv) return true;
    if (strlen(csv) > 255) return false;
    const char* p = csv;
    bool any = false;
    for (;;) {
        const char* start = p;
        while (*p && *p != ',') p++;
        size_t len = (size_t)(p - start);
        const char* tok = start;
        size_t tlen = len;
        trim(tok, tlen);
        if (tlen == 0) {
            if (!any && *p == '\0') return true;
            return false;
        }
        any = true;
        if (!entryValid(tok, tlen)) return false;
        if (*p == ',') {
            p++;
            if (*p == '\0') return false;
            continue;
        }
        return true;
    }
}
static inline bool lookup(uint16_t vid, uint16_t pid, const char* csv, char* out, size_t outCap) {
    if (!out || outCap == 0) return false;
    out[0] = '\0';
    if (!csv || !listValid(csv)) return false;
    const char* p = csv;
    while (*p) {
        const char* start = p;
        while (*p && *p != ',') p++;
        size_t len = (size_t)(p - start);
        const char* tok = start;
        size_t tlen = len;
        trim(tok, tlen);
        uint16_t v = 0, d = 0; size_t used = 0;
        if (entryValid(tok, tlen) && parsePair(tok, tlen, v, d, used) && v == vid && d == pid &&
            used + 1 < tlen) {
            const char* a = tok + used + 1;
            size_t alen = tlen - used - 1;
            trim(a, alen);
            size_t n = alen < outCap - 1 ? alen : outCap - 1;
            memcpy(out, a, n);
            out[n] = '\0';
            return n > 0;
        }
        if (*p == ',') p++;
    }
    return false;
}
}
