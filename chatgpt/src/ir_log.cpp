#include "ir_log.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

namespace IrLog {

static int16_t roundDiv10(int32_t sum, uint32_t n) {
    int32_t v = (n == 0) ? 0 : ((sum >= 0) ? (sum + (int32_t)n / 2) / (int32_t)n
                                           : (sum - (int32_t)n / 2) / (int32_t)n);
    if (v > 32767) v = 32767;
    if (v < -32768) v = -32768;
    return (int16_t)v;
}

const char* actionName(uint8_t action) {
    switch (action) {
        case kActionSample: return "sample";
        case kActionOn: return "on";
        case kActionOff: return "off";
        case kActionAuto: return "auto";
        case kActionManual: return "manual";
        case kActionError: return "error";
        case kActionSchedule: return "schedule";
        default: return "unknown";
    }
}

bool actionFromName(const char* name, uint8_t& out) {
    if (!name) return false;
    static const char* const kNames[] = {
        "sample", "on", "off", "auto", "manual", "error", "schedule"
    };
    for (uint8_t i = 0; i < (uint8_t)(sizeof(kNames) / sizeof(kNames[0])); i++) {
        if (strcmp(name, kNames[i]) == 0) { out = i; return true; }
    }
    return false;
}

static size_t fmtX10(char* out, size_t outSize, int16_t v) {
    int n = snprintf(out, outSize, "%s%d.%d", v < 0 ? "-" : "",
                     (int)(v < 0 ? -(v / 10) : (v / 10)),
                     (int)(v < 0 ? -(v % 10) : (v % 10)));
    return (n > 0) ? (size_t)n : 0;
}

size_t formatCsvRow(const Entry& e, char* out, size_t outSize) {
    if (!out || outSize == 0) return 0;
    char t[16], h[16], p[16], tgt[16];
    if (e.hasSensor) {
        fmtX10(t, sizeof(t), e.tempCx10);
        fmtX10(h, sizeof(h), e.humPctx10);
        fmtX10(p, sizeof(p), e.pressHpaX10);
    } else {
        t[0] = h[0] = p[0] = 0;
    }
    fmtX10(tgt, sizeof(tgt), e.targetCx10);
    int n = snprintf(out, outSize, "%lu,%s,%s,%s,%d,%d,%u,%s,%s,%d",
                     (unsigned long)e.ts, t, h, p,
                     (int)e.profileId, e.acOn ? 1 : 0, (unsigned)e.acMode,
                     tgt, actionName(e.action), e.ok ? 1 : 0);
    if (n < 0 || (size_t)n >= outSize) return 0;
    return (size_t)n;
}

static bool parseX10(const char* s, int16_t& out) {
    if (!s || !s[0]) return false;
    char* end = nullptr;
    double d = strtod(s, &end);
    if (!end || *end != 0) return false;
    long v = (d >= 0) ? (long)(d * 10.0 + 0.5) : (long)(d * 10.0 - 0.5);
    if (v < -32768 || v > 32767) return false;
    out = (int16_t)v;
    return true;
}

static bool parseInt(const char* s, long& out) {
    if (!s || !s[0]) return false;
    char* end = nullptr;
    long v = strtol(s, &end, 10);
    if (!end || *end != 0) return false;
    out = v;
    return true;
}

bool parseCsvRow(const char* line, Entry& out) {
    if (!line || !line[0]) return false;
    char buf[192];
    size_t len = strlen(line);
    while (len > 0 && (line[len - 1] == '\n' || line[len - 1] == '\r')) len--;
    if (len == 0 || len >= sizeof(buf)) return false;
    memcpy(buf, line, len);
    buf[len] = 0;

    char* f[10];
    int nf = 0;
    char* p = buf;
    while (nf < 10) {
        f[nf++] = p;
        char* comma = strchr(p, ',');
        if (!comma) break;
        *comma = 0;
        p = comma + 1;
    }
    if (nf != 10) return false;

    long tmp = 0;
    if (!parseInt(f[0], tmp) || tmp < 0) return false;
    out.ts = (uint32_t)tmp;

    Entry e;
    memset(&e, 0, sizeof(e));
    e.ts = out.ts;
    e.targetCx10 = 240;
    if (f[1][0] && f[2][0] && f[3][0]) {
        if (!parseX10(f[1], e.tempCx10) || !parseX10(f[2], e.humPctx10) ||
            !parseX10(f[3], e.pressHpaX10)) return false;
        e.hasSensor = true;
    } else if (f[1][0] || f[2][0] || f[3][0]) {
        return false;
    }
    if (!parseInt(f[4], tmp) || tmp < -32768 || tmp > 32767) return false;
    e.profileId = (int16_t)tmp;
    if (!parseInt(f[5], tmp) || (tmp != 0 && tmp != 1)) return false;
    e.acOn = (tmp == 1);
    if (!parseInt(f[6], tmp) || tmp < 0 || tmp > 255) return false;
    e.acMode = (uint8_t)tmp;
    if (!parseX10(f[7], e.targetCx10)) return false;
    if (!actionFromName(f[8], e.action)) return false;
    if (!parseInt(f[9], tmp) || (tmp != 0 && tmp != 1)) return false;
    e.ok = (tmp == 1);
    out = e;
    return true;
}

Report summarizeCsv(const char* csv) {
    Report r;
    memset(&r, 0, sizeof(r));
    r.topProfile = -1;
    if (!csv) return r;

    uint16_t profileCounts[64];
    memset(profileCounts, 0, sizeof(profileCounts));

    bool havePrev = false;
    uint32_t prevTs = 0;
    bool prevAcOn = false;
    const char* p = csv;
    while (*p) {
        const char* nl = strchr(p, '\n');
        size_t lineLen = nl ? (size_t)(nl - p) : strlen(p);
        char line[192];
        if (lineLen > 0 && lineLen < sizeof(line)) {
            memcpy(line, p, lineLen);
            line[lineLen] = 0;
            Entry e;
            if (parseCsvRow(line, e) && e.ok) {
                r.rows++;
                if (e.hasSensor) {
                    if (!r.hasTemp) { r.hasTemp = true; r.tempMinX10 = r.tempMaxX10 = e.tempCx10; }
                    if (e.tempCx10 < r.tempMinX10) r.tempMinX10 = e.tempCx10;
                    if (e.tempCx10 > r.tempMaxX10) r.tempMaxX10 = e.tempCx10;
                    r.tempSumX10 += e.tempCx10; r.tempCount++;
                    if (!r.hasHum) { r.hasHum = true; r.humMinX10 = r.humMaxX10 = e.humPctx10; }
                    if (e.humPctx10 < r.humMinX10) r.humMinX10 = e.humPctx10;
                    if (e.humPctx10 > r.humMaxX10) r.humMaxX10 = e.humPctx10;
                    r.humSumX10 += e.humPctx10; r.humCount++;
                    if (!r.hasPress) { r.hasPress = true; r.pressMinX10 = r.pressMaxX10 = e.pressHpaX10; }
                    if (e.pressHpaX10 < r.pressMinX10) r.pressMinX10 = e.pressHpaX10;
                    if (e.pressHpaX10 > r.pressMaxX10) r.pressMaxX10 = e.pressHpaX10;
                    r.pressSumX10 += e.pressHpaX10; r.pressCount++;
                }
                if (havePrev && prevAcOn && e.ts > prevTs) {
                    uint32_t dt = e.ts - prevTs;
                    if (dt > 900u) dt = 900u; // cap gaps so a stale on-state cannot inflate hours
                    r.acOnSeconds += dt;
                }
                if (e.profileId >= 0 && e.profileId < 64) profileCounts[e.profileId]++;
                havePrev = true;
                prevTs = e.ts;
                prevAcOn = e.acOn;
            }
        }
        if (!nl) break;
        p = nl + 1;
    }
    for (int i = 0; i < 64; i++) {
        if (profileCounts[i] > r.topProfileCount) {
            r.topProfile = (int16_t)i;
            r.topProfileCount = profileCounts[i];
        }
    }
    r.valid = r.rows > 0;
    return r;
}

bool buildReportLine(const char* csv, char* out, size_t outSize) {
    if (!out || outSize == 0) return false;
    Report r = summarizeCsv(csv);
    if (!r.valid) return false;
    int n = snprintf(out, outSize, "IR: rows=%lu", (unsigned long)r.rows);
    if (n < 0 || (size_t)n >= outSize) return false;
    size_t pos = (size_t)n;
    if (r.hasTemp) {
        n = snprintf(out + pos, outSize - pos, " T=%.1f..%.1f avg=%.1f C",
                     r.tempMinX10 / 10.0, r.tempMaxX10 / 10.0,
                     roundDiv10(r.tempSumX10, r.tempCount) / 10.0);
        if (n < 0 || (size_t)n >= outSize - pos) return false;
        pos += (size_t)n;
    }
    if (r.hasHum) {
        n = snprintf(out + pos, outSize - pos, " | H=%.1f..%.1f%% avg=%.1f%%",
                     r.humMinX10 / 10.0, r.humMaxX10 / 10.0,
                     roundDiv10(r.humSumX10, r.humCount) / 10.0);
        if (n < 0 || (size_t)n >= outSize - pos) return false;
        pos += (size_t)n;
    }
    if (r.hasPress) {
        n = snprintf(out + pos, outSize - pos, " | P=%.1f..%.1f avg=%.1f hPa",
                     r.pressMinX10 / 10.0, r.pressMaxX10 / 10.0,
                     roundDiv10(r.pressSumX10, r.pressCount) / 10.0);
        if (n < 0 || (size_t)n >= outSize - pos) return false;
        pos += (size_t)n;
    }
    n = snprintf(out + pos, outSize - pos, " | AC=%.1f h | profile=%d",
                 r.acOnSeconds / 3600.0, (int)r.topProfile);
    if (n < 0 || (size_t)n >= outSize - pos) return false;
    return true;
}

} // namespace IrLog
