#include "ir_smartir.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

namespace IrSmartIr {

namespace {

const char* skipWs(const char* p, const char* end) {
    while (p < end && (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n')) p++;
    return p;
}

bool parseString(const char*& p, const char* end, std::string& out) {
    p = skipWs(p, end);
    if (p >= end || *p != '"') return false;
    p++;
    out.clear();
    while (p < end) {
        char c = *p++;
        if (c == '"') return true;
        if (c == '\\') {
            if (p >= end) return false;
            char e = *p++;
            switch (e) {
                case 'n': out.push_back('\n'); break;
                case 'r': out.push_back('\r'); break;
                case 't': out.push_back('\t'); break;
                case 'b': out.push_back('\b'); break;
                case 'f': out.push_back('\f'); break;
                case 'u': {
                    if (end - p < 4) return false;
                    unsigned v = 0;
                    for (int i = 0; i < 4; i++) {
                        char h = p[i];
                        v <<= 4;
                        if (h >= '0' && h <= '9') v |= (unsigned)(h - '0');
                        else if (h >= 'a' && h <= 'f') v |= (unsigned)(h - 'a' + 10);
                        else if (h >= 'A' && h <= 'F') v |= (unsigned)(h - 'A' + 10);
                        else return false;
                    }
                    p += 4;
                    if (v < 0x80) out.push_back((char)v);
                    else if (v < 0x800) { out.push_back((char)(0xC0 | (v >> 6))); out.push_back((char)(0x80 | (v & 0x3F))); }
                    else { out.push_back((char)(0xE0 | (v >> 12))); out.push_back((char)(0x80 | ((v >> 6) & 0x3F))); out.push_back((char)(0x80 | (v & 0x3F))); }
                    break;
                }
                default: out.push_back(e); break;
            }
        } else out.push_back(c);
    }
    return false;
}

bool skipValue(const char*& p, const char* end) {
    p = skipWs(p, end);
    if (p >= end) return false;
    if (*p == '"') { std::string tmp; return parseString(p, end, tmp); }
    if (*p == '{') {
        p++;
        p = skipWs(p, end);
        if (p < end && *p == '}') { p++; return true; }
        while (p < end) {
            std::string k;
            if (!parseString(p, end, k)) return false;
            p = skipWs(p, end);
            if (p >= end || *p != ':') return false;
            p++;
            if (!skipValue(p, end)) return false;
            p = skipWs(p, end);
            if (p < end && *p == ',') { p++; continue; }
            if (p < end && *p == '}') { p++; return true; }
            return false;
        }
        return false;
    }
    if (*p == '[') {
        p++;
        p = skipWs(p, end);
        if (p < end && *p == ']') { p++; return true; }
        while (p < end) {
            if (!skipValue(p, end)) return false;
            p = skipWs(p, end);
            if (p < end && *p == ',') { p++; continue; }
            if (p < end && *p == ']') { p++; return true; }
            return false;
        }
        return false;
    }
    while (p < end && *p != ',' && *p != '}' && *p != ']' && *p != ' ' && *p != '\r' && *p != '\n' && *p != '\t') p++;
    return true;
}

// Finds member key in object starting at '{' and returns pointer to its value start.
bool findMember(const char* obj, const char* end, const char* key, const char*& valOut) {
    const char* p = skipWs(obj, end);
    if (p >= end || *p != '{') return false;
    p++;
    while (p < end) {
        p = skipWs(p, end);
        if (p < end && *p == '}') return false;
        std::string k;
        if (!parseString(p, end, k)) return false;
        p = skipWs(p, end);
        if (p >= end || *p != ':') return false;
        p++;
        p = skipWs(p, end);
        if (k == key) { valOut = p; return true; }
        if (!skipValue(p, end)) return false;
        p = skipWs(p, end);
        if (p < end && *p == ',') { p++; continue; }
        if (p < end && *p == '}') return false;
    }
    return false;
}

bool parseInt(const char*& p, const char* end, int& out) {
    p = skipWs(p, end);
    if (p >= end) return false;
    bool neg = false;
    if (*p == '-') { neg = true; p++; }
    if (p >= end || *p < '0' || *p > '9') return false;
    int v = 0;
    while (p < end && *p >= '0' && *p <= '9') { v = v * 10 + (*p - '0'); p++; }
    out = neg ? -v : v;
    return true;
}

bool readStringMember(const char* obj, const char* end, const char* key, std::string& out) {
    const char* v = nullptr;
    if (!findMember(obj, end, key, v)) return false;
    return parseString(v, end, out);
}

bool readIntMember(const char* obj, const char* end, const char* key, int defVal, int& out) {
    const char* v = nullptr;
    if (!findMember(obj, end, key, v)) { out = defVal; return false; }
    return parseInt(v, end, out);
}

bool readStringArray(const char* arr, const char* end, std::vector<std::string>& out) {
    out.clear();
    const char* p = skipWs(arr, end);
    if (p >= end || *p != '[') return false;
    p++;
    p = skipWs(p, end);
    if (p < end && *p == ']') return true;
    while (p < end) {
        std::string s;
        if (!parseString(p, end, s)) return false;
        out.push_back(s);
        p = skipWs(p, end);
        if (p < end && *p == ',') { p++; continue; }
        if (p < end && *p == ']') return true;
        return false;
    }
    return false;
}

int b64val(char c) {
    if (c >= 'A' && c <= 'Z') return c - 'A';
    if (c >= 'a' && c <= 'z') return c - 'a' + 26;
    if (c >= '0' && c <= '9') return c - '0' + 52;
    if (c == '+') return 62;
    if (c == '/') return 63;
    return -1;
}

static bool modeAliasSame(const char* requested, const char* candidate) {
    if (strcmp(requested, candidate) == 0) return true;
    if (strcmp(requested, "fan") == 0 && strcmp(candidate, "fan_only") == 0) return true;
    if (strcmp(requested, "fan_only") == 0 && strcmp(candidate, "fan") == 0) return true;
    return false;
}

static bool fanAliasSame(const char* requested, const char* candidate) {
    if (strcmp(requested, candidate) == 0) return true;
    if (strcmp(requested, "med") == 0 && (strcmp(candidate, "mid") == 0 || strcmp(candidate, "medium") == 0)) return true;
    if (strcmp(requested, "mid") == 0 && (strcmp(candidate, "med") == 0 || strcmp(candidate, "medium") == 0)) return true;
    if (strcmp(requested, "high") == 0 && strcmp(candidate, "hi") == 0) return true;
    if (strcmp(requested, "low") == 0 && strcmp(candidate, "lo") == 0) return true;
    return false;
}

bool findCommandInObj(const char* obj, const char* end, const char* mode, const char* fan,
                      int tempC, std::string& b64Out) {
    if (strcmp(mode, "off") == 0) {
        const char* v = nullptr;
        if (!findMember(obj, end, "off", v)) return false;
        return parseString(v, end, b64Out);
    }
    // Iterate commands object keys to support aliases (fan vs fan_only, med vs mid).
    const char* p = skipWs(obj, end);
    if (p >= end || *p != '{') return false;
    p++;
    while (p < end) {
        p = skipWs(p, end);
        if (p < end && *p == '}') return false;
        std::string mk;
        if (!parseString(p, end, mk)) return false;
        p = skipWs(p, end);
        if (p >= end || *p != ':') return false;
        p++;
        p = skipWs(p, end);
        if (modeAliasSame(mode, mk.c_str())) {
            const char* f = nullptr;
            if (findMember(p, end, fan, f)) {
                if (parseString(f, end, b64Out)) return true;
            }
            // scan fan object with aliases
            const char* fp = p;
            if (fp < end && *fp == '{') {
                fp++;
                while (fp < end) {
                    fp = skipWs(fp, end);
                    if (fp < end && *fp == '}') break;
                    std::string fk;
                    if (!parseString(fp, end, fk)) return false;
                    fp = skipWs(fp, end);
                    if (fp >= end || *fp != ':') return false;
                    fp++;
                    fp = skipWs(fp, end);
                    if (fanAliasSame(fan, fk.c_str())) {
                        char tkey[16];
                        snprintf(tkey, sizeof(tkey), "%d", tempC);
                        const char* tv = nullptr;
                        if (findMember(fp, end, tkey, tv)) {
                            if (parseString(tv, end, b64Out)) return true;
                        }
                    }
                    if (!skipValue(fp, end)) return false;
                    fp = skipWs(fp, end);
                    if (fp < end && *fp == ',') { fp++; continue; }
                    if (fp < end && *fp == '}') break;
                    return false;
                }
            }
            return false;
        }
        if (!skipValue(p, end)) return false;
        p = skipWs(p, end);
        if (p < end && *p == ',') { p++; continue; }
        if (p < end && *p == '}') return false;
    }
    return false;
}

} // namespace

bool parseMeta(const char* json, size_t len, Meta& out) {
    if (!json || len == 0) return false;
    const char* end = json + len;
    const char* root = skipWs(json, end);
    if (root >= end || *root != '{') return false;
    Meta m;
    if (!readStringMember(root, end, "manufacturer", m.manufacturer)) return false;
    readStringMember(root, end, "supportedController", m.controller);
    readStringMember(root, end, "commandsEncoding", m.encoding);
    int mn = 16, mx = 30, pr = 1;
    readIntMember(root, end, "minTemperature", 16, mn);
    readIntMember(root, end, "maxTemperature", 30, mx);
    readIntMember(root, end, "precision", 1, pr);
    if (mn < 0 || mx > 60 || mn > mx || pr < 1 || pr > 5) return false;
    m.minTemp = mn; m.maxTemp = mx; m.precision = pr;
    const char* v = nullptr;
    if (findMember(root, end, "operationModes", v)) readStringArray(v, end, m.modes);
    if (findMember(root, end, "fanModes", v)) readStringArray(v, end, m.fans);
    if (findMember(root, end, "supportedModels", v)) {
        std::vector<std::string> models;
        if (readStringArray(v, end, models) && !models.empty()) m.model = models[0];
    }
    if (m.model.empty() && !m.manufacturer.empty()) m.model = m.manufacturer;
    if (!findMember(root, end, "commands", v) || skipWs(v, end) >= end || *skipWs(v, end) != '{') return false;
    if (m.encoding.size() && m.encoding != "Base64") return false;
    if (m.controller.size() && m.controller != "Broadlink") return false;
    out = m;
    return true;
}

bool findCommand(const char* json, size_t len, const char* mode, const char* fan,
                 int tempC, std::string& b64Out) {
    if (!json || len == 0 || !mode) return false;
    const char* end = json + len;
    const char* root = skipWs(json, end);
    const char* cmds = nullptr;
    if (root >= end || *root != '{' || !findMember(root, end, "commands", cmds)) return false;
    return findCommandInObj(cmds, end, mode, fan ? fan : "auto", tempC, b64Out);
}

bool findFlatCommand(const char* json, size_t len, const char* command, std::string& b64Out) {
    if (!json || len == 0 || !command || !command[0]) return false;
    const char* end = json + len;
    const char* root = skipWs(json, end);
    const char* cmds = nullptr;
    if (root >= end || *root != '{' || !findMember(root, end, "commands", cmds)) return false;
    const char* v = nullptr;
    if (!findMember(cmds, end, command, v)) return false;
    return parseString(v, end, b64Out);
}

bool decodeBroadlink(const char* b64, size_t b64Len, uint16_t* out, size_t cap, size_t& countOut) {
    countOut = 0;
    if (!b64 || b64Len < 8 || !out || cap == 0) return false;
    uint8_t bytes[1400];
    size_t bn = 0;
    unsigned acc = 0;
    int bits = 0;
    for (size_t i = 0; i < b64Len && bn < sizeof(bytes); i++) {
        char c = b64[i];
        if (c == ' ' || c == '\r' || c == '\n' || c == '\t') continue;
        if (c == '=') break;
        int v = b64val(c);
        if (v < 0) return false;
        acc = (acc << 6) | (unsigned)v;
        bits += 6;
        if (bits >= 8) {
            bits -= 8;
            bytes[bn++] = (uint8_t)((acc >> bits) & 0xFF);
        }
    }
    if (bn < 6 || bytes[0] != 0x26 || bytes[1] != 0x00) return false;
    size_t n = 0;
    for (size_t i = 4; i + 1 < bn; i += 2) {
        uint32_t raw = (uint32_t)bytes[i] | ((uint32_t)bytes[i + 1] << 8);
        uint32_t us = (raw * 269u + 500u) / 1000u;
        if (us > 65535u) us = 65535u;
        if (us < 50u) us = 50u;
        if (n >= cap) return false;
        out[n++] = (uint16_t)us;
    }
    if (n == 0) return false;
    countOut = n;
    return true;
}

} // namespace IrSmartIr
