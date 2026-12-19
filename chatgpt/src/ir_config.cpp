#include "ir_config.h"

#include <stdio.h>
#include <string.h>
#include <stdlib.h>

namespace IrConfigStore {


static const char* skipWs(const char* p, const char* end) {
    while (p < end && (*p == ' ' || *p == '\n' || *p == '\r' || *p == '\t')) p++;
    return p;
}

static bool parseBool(const char* p, const char* end, bool& out, const char** next) {
    p = skipWs(p, end);
    if (end - p >= 4 && strncmp(p, "true", 4) == 0) { out = true; *next = p + 4; return true; }
    if (end - p >= 5 && strncmp(p, "false", 5) == 0) { out = false; *next = p + 5; return true; }
    return false;
}

static bool parseInt(const char* p, const char* end, long& out, const char** next) {
    p = skipWs(p, end);
    char* e = nullptr;
    long v = strtol(p, &e, 10);
    if (e == p || e > end) return false;
    out = v; *next = e; return true;
}

static bool parseString(const char* p, const char* end, std::string& out, const char** next) {
    p = skipWs(p, end);
    if (p >= end || *p != '"') return false;
    p++;
    std::string s;
    while (p < end) {
        char c = *p++;
        if (c == '"') { out = s; *next = p; return true; }
        if (c == '\\' && p < end) {
            char e = *p++;
            if (e == '"' || e == '\\' || e == '/') s.push_back(e);
            else if (e == 'n') s.push_back('\n');
            else if (e == 't') s.push_back('\t');
            else return false;
            continue;
        }
        if ((unsigned char)c < 0x20) return false;
        s.push_back(c);
    }
    return false;
}

static const char* findKey(const char* json, size_t len, const char* key) {
    std::string needle = std::string("\"") + key + "\"";
    const char* p = strstr(json, needle.c_str());
    if (!p || p >= json + len) return nullptr;
    p += needle.size();
    const char* end = json + len;
    p = skipWs(p, end);
    if (p >= end || *p != ':') return nullptr;
    return skipWs(p + 1, end);
}

static bool extractObjectRange(const char* p, const char* end, const char** objStart, const char** objEnd) {
    p = skipWs(p, end);
    if (p >= end || *p != '{') return false;
    int depth = 0;
    const char* start = p;
    while (p < end) {
        if (*p == '"') {
            p++;
            while (p < end) { if (*p == '\\') { p += 2; continue; } if (*p == '"') { p++; break; } p++; }
            continue;
        }
        if (*p == '{') depth++;
        else if (*p == '}') { depth--; if (depth == 0) { *objEnd = p + 1; *objStart = start; return true; } }
        p++;
    }
    return false;
}

static bool parseStateObj(const char* obj, size_t len, IrAc::State& st) {
    const char* end = obj + len;
    const char* p; long v; bool b;
    IrAc::State tmp = st;
    p = findKey(obj, len, "power"); if (!p || !parseBool(p, end, b, &p)) return false; tmp.power = b;
    p = findKey(obj, len, "mode"); if (!p || !parseInt(p, end, v, &p)) return false; tmp.mode = (uint8_t)v;
    p = findKey(obj, len, "tempC"); if (!p || !parseInt(p, end, v, &p)) return false; tmp.tempC = (uint8_t)v;
    p = findKey(obj, len, "fan"); if (!p || !parseInt(p, end, v, &p)) return false; tmp.fan = (uint8_t)v;
    p = findKey(obj, len, "swing"); if (!p || !parseBool(p, end, b, &p)) return false; tmp.swing = b;
    if (!IrAc::validState(tmp)) return false;
    st = tmp; return true;
}

void setDefaults(IrConfig& cfg) {
    memset(&cfg, 0, sizeof(cfg));
    cfg.haierEnabled = true;
    cfg.bekkoEnabled = true;
    cfg.haier = {true, IrAc::kModeCool, 24, IrAc::kFanAuto, false};
    cfg.bekko = {true, IrAc::kModeCool, 24, IrAc::kFanAuto, false};
    IrLearning::init(cfg.learned);
}

static void appendState(std::string& s, const char* key, const IrAc::State& st) {
    char buf[160];
    snprintf(buf, sizeof(buf),
             "\"%s\":{\"power\":%s,\"mode\":%u,\"tempC\":%u,\"fan\":%u,\"swing\":%s}",
             key, st.power ? "true" : "false", (unsigned)st.mode, (unsigned)st.tempC,
             (unsigned)st.fan, st.swing ? "true" : "false");
    s += buf;
}

std::string toJson(const IrConfig& cfg) {
    std::string s;
    s.reserve(1024);
    s += "{";
    s += "\"haierEnabled\":"; s += cfg.haierEnabled ? "true" : "false"; s += ",";
    s += "\"bekkoEnabled\":"; s += cfg.bekkoEnabled ? "true" : "false"; s += ",";
    appendState(s, "haier", cfg.haier); s += ",";
    appendState(s, "bekko", cfg.bekko); s += ",";
    s += "\"learned\":[";
    bool first = true;
    for (size_t i = 0; i < IrLearning::kMaxCommands; i++) {
        const IrLearning::Command& cmd = cfg.learned.items[i];
        if (!cmd.used) continue;
        if (!first) s += ",";
        first = false;
        s += "{\"name\":\""; s += cmd.name; s += "\",\"button\":\""; s += cmd.button; s += "\",\"timings\":[";
        for (uint16_t t = 0; t < cmd.count; t++) {
            if (t) s += ",";
            char nb[16]; snprintf(nb, sizeof(nb), "%u", (unsigned)cmd.timings[t]); s += nb;
        }
        s += "]}";
    }
    s += "]}";
    return s;
}

static bool parseLearned(const char* arr, size_t len, IrLearning::Catalog& cat) {
    IrLearning::init(cat);
    const char* p = arr;
    const char* end = arr + len;
    p = skipWs(p, end);
    if (p >= end || *p != '[') return false;
    p++;
    while (p < end) {
        p = skipWs(p, end);
        if (p >= end) return false;
        if (*p == ']') return true;
        if (*p == ',') { p++; continue; }
        const char* objS = nullptr; const char* objE = nullptr;
        if (!extractObjectRange(p, end, &objS, &objE)) return false;
        size_t olen = (size_t)(objE - objS);
        std::string name, button;
        const char* kp = findKey(objS, olen, "name");
        if (!kp || !parseString(kp, objE, name, &kp)) return false;
        kp = findKey(objS, olen, "button");
        if (!kp || !parseString(kp, objE, button, &kp)) return false;
        kp = findKey(objS, olen, "timings");
        if (!kp) return false;
        kp = skipWs(kp, objE);
        if (kp >= objE || *kp != '[') return false;
        kp++;
        uint16_t timings[IrLearning::kMaxTimings];
        size_t n = 0;
        bool ok = true;
        while (kp < objE) {
            kp = skipWs(kp, objE);
            if (kp >= objE) { ok = false; break; }
            if (*kp == ']') { kp++; break; }
            if (*kp == ',') { kp++; continue; }
            long v = 0; const char* np = nullptr;
            if (!parseInt(kp, objE, v, &np) || v < 0 || v > 65535 || n >= IrLearning::kMaxTimings) { ok = false; break; }
            timings[n++] = (uint16_t)v;
            kp = np;
        }
        if (!ok) return false;
        if (!IrLearning::add(cat, name.c_str(), button.c_str(), timings, n)) return false;
        p = objE;
    }
    return false;
}

bool fromJson(const char* json, size_t len, IrConfig& out) {
    if (!json || len == 0) return false;
    IrConfig cfg;
    setDefaults(cfg);
    const char* end = json + len;
    const char* p; bool b;
    p = findKey(json, len, "haierEnabled"); if (!p || !parseBool(p, end, b, &p)) return false; cfg.haierEnabled = b;
    p = findKey(json, len, "bekkoEnabled"); if (!p || !parseBool(p, end, b, &p)) return false; cfg.bekkoEnabled = b;
    const char* os=nullptr; const char* oe=nullptr;
    p = findKey(json, len, "haier"); if (!p || !extractObjectRange(p, end, &os, &oe)) return false;
    if (!parseStateObj(os, (size_t)(oe-os), cfg.haier)) return false;
    p = findKey(json, len, "bekko"); if (!p || !extractObjectRange(p, end, &os, &oe)) return false;
    if (!parseStateObj(os, (size_t)(oe-os), cfg.bekko)) return false;
    p = findKey(json, len, "learned");
    if (p) {
        // find array range
        p = skipWs(p, end);
        if (p >= end || *p != '[') return false;
        int depth = 0; const char* as = p;
        while (p < end) {
            if (*p == '"') { p++; while (p < end) { if (*p=='\\') { p+=2; continue; } if (*p=='"') { p++; break; } p++; } continue; }
            if (*p == '[') depth++; else if (*p == ']') { depth--; if (depth==0) { p++; break; } }
            p++;
        }
        if (!parseLearned(as, (size_t)(p - as), cfg.learned)) return false;
    } else {
        IrLearning::init(cfg.learned);
    }
    out = cfg;
    return true;
}

bool load(const char* path, IrConfig& out, const FileBackend& fb) {
    if (!path || !fb.readFile) return false;
    std::string data;
    if (!fb.readFile(path, data, fb.ctx)) return false;
    return fromJson(data.c_str(), data.size(), out);
}

bool saveAtomic(const char* path, const IrConfig& cfg, const FileBackend& fb) {
    if (!path || !fb.writeFile || !fb.renameFile) return false;
    std::string json = toJson(cfg);
    std::string tmp = std::string(path) + ".tmp";
    if (!fb.writeFile(tmp.c_str(), json.data(), json.size(), fb.ctx)) return false;
    if (!fb.renameFile(tmp.c_str(), path, fb.ctx)) return false;
    return true;
}

} // namespace IrConfigStore
