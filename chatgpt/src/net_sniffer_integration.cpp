#include "feature_flags.h"
#if ENABLE_NET_SNIFFER==1

#include "net_sniffer_integration.h"
#include "net_sniffer_match.h"
#include "net_sniffer.h"
#include <stdio.h>
#include <string.h>
#include <Arduino.h>
#include <ArduinoJson.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include "ConfigManager.h"
#include "psram_helpers.h"

extern ConfigManager configManager;

#if ENABLE_MODBUS==1
#include <esp_heap_caps.h>
#include <time.h>
#include "modbus_csv.h"
#include "modbus_core.h"   // MB_TYPE_* for csv type naming
#include "sd_layout.h"
#endif

namespace {

static const char* kindName(uint8_t kind) {
    switch (kind) {
        case NET_SNIFFER_OBS_READ_COILS:              return "FC01";
        case NET_SNIFFER_OBS_READ_DISCRETE_INPUTS:    return "FC02";
        case NET_SNIFFER_OBS_READ_HOLDING_REGISTERS:  return "FC03";
        case NET_SNIFFER_OBS_READ_INPUT_REGISTERS:    return "FC04";
        case NET_SNIFFER_OBS_WRITE_SINGLE_COIL:       return "FC05";
        case NET_SNIFFER_OBS_WRITE_SINGLE_REGISTER:   return "FC06";
        case NET_SNIFFER_OBS_WRITE_MULTIPLE_COILS:    return "FC15";
        case NET_SNIFFER_OBS_WRITE_MULTIPLE_REGISTERS:return "FC16";
        case NET_SNIFFER_OBS_S7_SETUP:                return "S7_SETUP";
        case NET_SNIFFER_OBS_S7_READ_VAR:             return "S7_READ";
        case NET_SNIFFER_OBS_S7_WRITE_VAR:            return "S7_WRITE";
        case NET_SNIFFER_OBS_S7_ERROR:                return "S7_ERR";
        case NET_SNIFFER_OBS_EXCEPTION:               return "EXC";
        default:                                      return "OBS";
    }
}

static void formatIp(uint32_t ip, char* out, size_t cap) {
    snprintf(out, cap, "%u.%u.%u.%u",
             (unsigned)((ip >> 24) & 0xFFu), (unsigned)((ip >> 16) & 0xFFu),
             (unsigned)((ip >> 8) & 0xFFu), (unsigned)(ip & 0xFFu));
}

static void copySymbolText(char* out, size_t cap, const char* in) {
    if (!out || cap == 0u) return;
    size_t n = 0u;
    if (in) {
        for (const char* p = in; *p && n + 1u < cap; ++p) {
            char c = *p;
            if (c == ',' || c == '\r' || c == '\n' || c == '"' || c == '\\') c = ' ';
            out[n++] = c;
        }
    }
    out[n] = '\0';
}

static NetSnifferLineInjectFn s_rxInjectFn = nullptr;

// Double-buffered active rule set: reload writes the inactive set, then swaps
// under the spinlock; the observation path never sees a partial rule set.
struct RuleSet {
    bool rawCsv;
    bool dailyCsv;
    uint8_t count;
    uint32_t hits[NET_SNIFFER_MATCH_RULES_MAX];
    NetSnifferMatchRule rules[NET_SNIFFER_MATCH_RULES_MAX];
    uint8_t symbolCount;
    NetSnifferSymbol symbols[NET_SNIFFER_SYMBOLS_MAX];
};
static RuleSet s_ruleSets[2];
static portMUX_TYPE s_cfgMux = portMUX_INITIALIZER_UNLOCKED;
static uint8_t s_activeSet = 0u;
static bool s_cfgLoaded = false;
static SemaphoreHandle_t s_reloadMutex = nullptr;

#if ENABLE_MODBUS==1
static const char SNIFFER_RAW_HEADER[] =
    "timestamp,peer_ip,protocol,peer_port,kind,function_code,unit_id,area,db,offset,address,"
    "data_len,value,value32,quality,correlated,error_class,symbol,scaled,unit";
static const uint32_t NET_SNIFFER_CSV_BUF_CAP = 32768u;

struct CsvStream {
    char* active;
    char* pending;
    size_t activeLen;
    size_t pendingLen;
    uint32_t activeLines;
    uint32_t pendingLines;
    uint32_t totalLines;
    uint32_t flushedLines;
    uint32_t dropped;
    bool flushing;
    char activeDay[12];
    char pendingDay[12];
};
static CsvStream s_rawStream;
static CsvStream s_dailyStream;
static portMUX_TYPE s_csvMux = portMUX_INITIALIZER_UNLOCKED;
static bool s_lastFlushOk = true;
static uint32_t s_lastFlushMs = 0u;
static uint32_t s_lastScheduledFlushMs = 0u;

static bool formatTimestamp(char* out, size_t cap) {
    const time_t now = time(nullptr);
    if (!sd_layout::clockReady(now)) return false;
    struct tm ti = {};
    localtime_r(&now, &ti);
    snprintf(out, cap, "%04d-%02d-%02d %02d:%02d:%02d",
             ti.tm_year + 1900, ti.tm_mon + 1, ti.tm_mday,
             ti.tm_hour, ti.tm_min, ti.tm_sec);
    return true;
}

static void snifferDayFromTs(const char* ts, char* day) {
    // ts = "YYYY-MM-DD HH:MM:SS" -> day = "DD-MM-YYYY"
    if (!ts || !day) { if (day) day[0] = '\0'; return; }
    day[0] = ts[8]; day[1] = ts[9]; day[2] = '-';
    day[3] = ts[5]; day[4] = ts[6]; day[5] = '-';
    day[6] = ts[0]; day[7] = ts[1]; day[8] = ts[2]; day[9] = ts[3];
    day[10] = '\0';
}

static const char* protoTag(uint8_t proto) {
    switch (proto) {
        case NET_SNIFFER_PROTO_MODBUS_TCP: return "MODBUS_TCP";
        case NET_SNIFFER_PROTO_S7COMM:     return "S7";
        case NET_SNIFFER_PROTO_FINS:       return "FINS";
        default:                           return "NET";
    }
}

static bool ensureStream(CsvStream& s) {
    portENTER_CRITICAL(&s_csvMux);
    const bool already = (s.active != nullptr && s.pending != nullptr);
    portEXIT_CRITICAL(&s_csvMux);
    if (already) return true;
    char* a = (char*)heap_caps_malloc(NET_SNIFFER_CSV_BUF_CAP + 1u, MALLOC_CAP_SPIRAM);
    char* b = (char*)heap_caps_malloc(NET_SNIFFER_CSV_BUF_CAP + 1u, MALLOC_CAP_SPIRAM);
    if (!a || !b) {
        if (a) heap_caps_free(a);
        if (b) heap_caps_free(b);
        return false;
    }
    portENTER_CRITICAL(&s_csvMux);
    if (!s.active) {
        s.active = a; s.pending = b;
        a = nullptr; b = nullptr;
    }
    portEXIT_CRITICAL(&s_csvMux);
    if (a) heap_caps_free(a);
    if (b) heap_caps_free(b);
    return true;
}

static uint32_t csvFlushIntervalMs() {
    String v = configManager.getSdcardFlushInterval();
    if (v == "10m") return 10UL * 60UL * 1000UL;
    if (v == "60m") return 60UL * 60UL * 1000UL;
    return 30UL * 60UL * 1000UL;
}

static bool csvFlushPending(CsvStream& s, bool raw) {
    if (!ensureStream(s)) return false;
    portENTER_CRITICAL(&s_csvMux);
    if (s.flushing) { portEXIT_CRITICAL(&s_csvMux); return true; }
    if (s.pendingLen == 0u && s.activeLen > 0u) {
        char* t = s.active; s.active = s.pending; s.pending = t;
        s.pendingLen = s.activeLen; s.pendingLines = s.activeLines;
        memcpy(s.pendingDay, s.activeDay, sizeof(s.pendingDay));
        s.activeLen = 0u; s.activeLines = 0u; s.activeDay[0] = '\0';
        s.active[0] = '\0';
    }
    if (s.pendingLen == 0u) { portEXIT_CRITICAL(&s_csvMux); return true; }
    s.flushing = true;
    const size_t len = s.pendingLen;
    const uint32_t lines = s.pendingLines;
    char day[12];
    memcpy(day, s.pendingDay, sizeof(day));
    s.pending[len] = '\0';
    char* buf = s.pending;
    portEXIT_CRITICAL(&s_csvMux);

    const bool ok = raw
        ? modbusCsvAppendBufferForDay(buf, len, "SNIFFER", SNIFFER_RAW_HEADER, day)
        : modbusCsvAppendBufferForDay(buf, len, "MODBUS", nullptr, day);

    portENTER_CRITICAL(&s_csvMux);
    s.flushing = false;
    if (ok) {
        s.pendingLen = 0u; s.pendingLines = 0u; s.pendingDay[0] = '\0';
        s.pending[0] = '\0';
        s.flushedLines += lines;
    }
    s_lastFlushOk = ok;
    s_lastFlushMs = (uint32_t)millis();
    portEXIT_CRITICAL(&s_csvMux);
    return ok;
}

static void csvEnqueue(CsvStream& s, const char* line, size_t len, bool raw, const char* day) {
    if (!line || len == 0u) return;
    if (!ensureStream(s)) {
        const bool ok = raw
            ? modbusCsvAppendBufferForDay(line, len, "SNIFFER", SNIFFER_RAW_HEADER, day)
            : modbusCsvAppendBufferForDay(line, len, "MODBUS", nullptr, day);
        portENTER_CRITICAL(&s_csvMux);
        s.totalLines++;
        if (ok) s.flushedLines++; else s.dropped++;
        s_lastFlushOk = ok;
        s_lastFlushMs = (uint32_t)millis();
        portEXIT_CRITICAL(&s_csvMux);
        return;
    }
    if (len > NET_SNIFFER_CSV_BUF_CAP) {
        portENTER_CRITICAL(&s_csvMux);
        s.dropped++;
        portEXIT_CRITICAL(&s_csvMux);
        return;
    }
    bool needFlush = false;
    const char* useDay = (day && day[0]) ? day : "";
    portENTER_CRITICAL(&s_csvMux);
    // Never mix two days in one day file: flush the old-day active buffer first.
    if (s.activeLen > 0u && strncmp(s.activeDay, useDay, 10) != 0) {
        if (s.pendingLen == 0u) {
            char* t = s.active; s.active = s.pending; s.pending = t;
            s.pendingLen = s.activeLen; s.pendingLines = s.activeLines;
            memcpy(s.pendingDay, s.activeDay, sizeof(s.pendingDay));
            s.activeLen = 0u; s.activeLines = 0u; s.activeDay[0] = '\0';
            s.active[0] = '\0';
            needFlush = true;
        } else {
            s.dropped++;
            portEXIT_CRITICAL(&s_csvMux);
            return;
        }
    }
    if (s.activeLen + len > NET_SNIFFER_CSV_BUF_CAP) {
        if (s.pendingLen == 0u) {
            char* t = s.active; s.active = s.pending; s.pending = t;
            s.pendingLen = s.activeLen; s.pendingLines = s.activeLines;
            memcpy(s.pendingDay, s.activeDay, sizeof(s.pendingDay));
            s.activeLen = 0u; s.activeLines = 0u; s.activeDay[0] = '\0';
            s.active[0] = '\0';
            needFlush = true;
        }
    }
    if (s.activeLen + len <= NET_SNIFFER_CSV_BUF_CAP) {
        if (s.activeLen == 0u) {
            strncpy(s.activeDay, useDay, 10);
            s.activeDay[10] = '\0';
        }
        memcpy(s.active + s.activeLen, line, len);
        s.activeLen += len;
        s.active[s.activeLen] = '\0';
        s.activeLines++;
        s.totalLines++;
    } else {
        s.dropped++;
    }
    portEXIT_CRITICAL(&s_csvMux);
    if (needFlush) (void)csvFlushPending(s, raw);
}

static int findMatchIndex(const NetSnifferMatchRule* rules, uint8_t count,
                          const NetSnifferObservation* obs) {
    for (uint8_t i = 0u; i < count; ++i) {
        if (netSnifferRuleMatches(&rules[i], obs)) return (int)i;
    }
    return -1;
}

static int findSymbolIndex(const NetSnifferSymbol* symbols, uint8_t count,
                           const NetSnifferObservation* obs) {
    for (uint8_t i = 0u; i < count; ++i) {
        if (netSnifferSymbolMatchesObs(&symbols[i], obs->peerIp, obs->protocol,
                                       obs->unitId, obs->area, obs->dbNumber,
                                       obs->offset, obs->address)) return (int)i;
    }
    return -1;
}

static void appendRawLine(const NetSnifferObservation* obs, const char* ts, const char* day,
                          const NetSnifferSymbol* sym) {
    char ip[16];
    formatIp(obs->peerIp, ip, sizeof(ip));
    char row[384];
    char symText[36] = "";
    char scaledText[24] = "";
    if (sym) {
        const uint32_t raw32 = (obs->dataLength > 2u) ? obs->value32 : (uint32_t)obs->value;
        const double scaled = netSnifferSymScaledValue(sym, raw32, (uint8_t)obs->dataLength);
        snprintf(symText, sizeof(symText), "%s", sym->name);
        snprintf(scaledText, sizeof(scaledText), "%.4g", scaled);
    }
    const int n = snprintf(row, sizeof(row),
             "%s,%s,%u,%u,%u,%u,%u,0x%02X,%u,%lu,%u,%u,%u,%lu,%u,%u,%u,%s,%s,%s\n",
             ts, ip, (unsigned)obs->protocol, (unsigned)obs->peerPort,
             (unsigned)obs->kind, (unsigned)obs->functionCode,
             (unsigned)obs->unitId, (unsigned)obs->area,
             (unsigned)obs->dbNumber, (unsigned long)obs->offset,
             (unsigned)obs->address, (unsigned)obs->dataLength,
             (unsigned)obs->value, (unsigned long)obs->value32,
             (unsigned)obs->quality, (unsigned)obs->correlated,
             (unsigned)obs->errorClass,
             symText, scaledText, sym ? sym->unit : "");
    if (n <= 0) return;
    size_t len = (size_t)n;
    if (len >= sizeof(row)) len = sizeof(row) - 1u;
    csvEnqueue(s_rawStream, row, len, true, day);
}

static void appendDailyLine(const NetSnifferObservation* obs, const char* ts,
                            const NetSnifferMatchRule& r, const char* day) {
    char ip[16];
    formatIp(obs->peerIp, ip, sizeof(ip));
    char dev[48];
    snprintf(dev, sizeof(dev), "SNIFF_%s_%s", protoTag(obs->protocol), ip);
    const double value = netSnifferRuleScaledValue(&r, obs);
    const char* typeName = (obs->dataLength > 2u || obs->value32 > 65535u)
                               ? "UINT32" : "UINT16";
    const uint8_t fc = obs->functionCode ? obs->functionCode : (uint8_t)obs->kind;
    const uint32_t addr = (obs->protocol == NET_SNIFFER_PROTO_S7COMM)
                              ? r.addr : (uint32_t)obs->address;
    char row[256];
    const int n = snprintf(row, sizeof(row),
             "%s,%s,%u,%u,%lu,%s,0,%s,%.3f,%s,%.4g,%.4g,1\n",
             ts, dev, (unsigned)obs->unitId, (unsigned)fc,
             (unsigned long)addr, typeName, r.label, value, r.unit,
             (double)r.scale, (double)r.bias);
    if (n <= 0) return;
    size_t len = (size_t)n;
    if (len >= sizeof(row)) len = sizeof(row) - 1u;
    csvEnqueue(s_dailyStream, row, len, false, day);
}
#endif // ENABLE_MODBUS==1

} // namespace

void netSnifferIntegrationSetRxInject(NetSnifferLineInjectFn fn) {
    s_rxInjectFn = fn;
}

bool netSnifferIntegrationEnabled() {
    JsonVariant sec = configManager.getSection("sniffer");
    if (!sec.is<JsonObject>()) return true;
    return sec["enabled"] | true;
}

void netSnifferIntegrationReloadConfig() {
#if ENABLE_MODBUS==1
    if (!s_reloadMutex) {
        portENTER_CRITICAL(&s_cfgMux);
        if (!s_reloadMutex) s_reloadMutex = xSemaphoreCreateMutex();
        portEXIT_CRITICAL(&s_cfgMux);
    }
    if (!s_reloadMutex || xSemaphoreTake(s_reloadMutex, pdMS_TO_TICKS(200)) != pdTRUE) return;

    portENTER_CRITICAL(&s_cfgMux);
    const uint8_t dstIdx = (uint8_t)(1u - s_activeSet);
    portEXIT_CRITICAL(&s_cfgMux);
    RuleSet& dst = s_ruleSets[dstIdx];
    dst.rawCsv = false;
    dst.dailyCsv = true;
    dst.count = 0u;
    dst.symbolCount = 0u;
    memset(dst.hits, 0, sizeof(dst.hits));

    JsonVariant sec = configManager.getSection("sniffer");
    if (sec.is<JsonObject>()) {
        dst.rawCsv = sec["raw_csv"] | false;
        dst.dailyCsv = sec["daily_csv"] | true;
        JsonVariant symbols = sec["symbols"];
        if (symbols.is<JsonArray>()) {
            for (JsonVariant sv : symbols.as<JsonArray>()) {
                if (dst.symbolCount >= NET_SNIFFER_SYMBOLS_MAX) break;
                JsonObject o = sv.as<JsonObject>();
                if (o.isNull()) continue;
                const uint8_t sp = (uint8_t)(o["protocol"] | 0);
                if (sp != NET_SNIFFER_PROTO_MODBUS_TCP &&
                    sp != NET_SNIFFER_PROTO_S7COMM &&
                    sp != NET_SNIFFER_PROTO_FINS) continue;
                NetSnifferSymbol& sym = dst.symbols[dst.symbolCount];
                memset(&sym, 0, sizeof(sym));
                sym.protocol = sp;
                sym.db = (uint16_t)(o["db"] | 0);
                sym.addr = (uint32_t)(o["addr"] | 0);
                sym.addrWord = (o["addr_word"] | false) ? 1u : 0u;
                sym.unitId = (uint8_t)(o["unit_id"] | 0);
                sym.area = (uint8_t)(o["area"] | 0);
                sym.type = (uint8_t)(o["type"] | 0);
                if (sym.type > NET_SNIFFER_SYM_FLOAT32) sym.type = NET_SNIFFER_SYM_UNKNOWN;
                copySymbolText(sym.name, sizeof(sym.name), (const char*)(o["name"] | ""));
                copySymbolText(sym.unit, sizeof(sym.unit), (const char*)(o["unit"] | ""));
                copySymbolText(sym.comment, sizeof(sym.comment), (const char*)(o["comment"] | ""));
                if (!sym.name[0]) snprintf(sym.name, sizeof(sym.name), "symbol");
                sym.scale = (float)(o["scale"] | 1.0);
                sym.bias = (float)(o["bias"] | 0.0);
                dst.symbolCount++;
            }
        }
        JsonVariant rules = sec["rules"];
        if (rules.is<JsonArray>()) {
            for (JsonVariant rv : rules.as<JsonArray>()) {
                if (dst.count >= NET_SNIFFER_MATCH_RULES_MAX) break;
                JsonObject r = rv.as<JsonObject>();
                if (r.isNull()) continue;
                const uint8_t proto = (uint8_t)(r["protocol"] | 0);
                if (proto != NET_SNIFFER_PROTO_MODBUS_TCP &&
                    proto != NET_SNIFFER_PROTO_S7COMM) continue;
                NetSnifferMatchRule& rule = dst.rules[dst.count];
                memset(&rule, 0, sizeof(rule));
                rule.protocol = proto;
                rule.db = (uint16_t)(r["db"] | 0);
                rule.addr = (uint32_t)(r["addr"] | 0);
                rule.peerIp = netSnifferParseIpv4((const char*)(r["peer"] | ""));
                rule.unitId = (uint8_t)(r["unit_id"] | 0);
                rule.area = (uint8_t)(r["area"] | 0);
                rule.addrWord = (r["addr_word"] | false) ? 1u : 0u;
                const char* label = r["label"] | "";
                const char* unit = r["unit"] | "";
                char safeLabel[24], safeUnit[12];
                size_t ln = 0u;
                if (label) for (const char* p = label; *p && ln < sizeof(safeLabel) - 1u; ++p) {
                    char c = *p; if (c == ',' || c == '\r' || c == '\n') c = ' ';
                    safeLabel[ln++] = c;
                }
                safeLabel[ln] = '\0';
                size_t un = 0u;
                if (unit) for (const char* p = unit; *p && un < sizeof(safeUnit) - 1u; ++p) {
                    char c = *p; if (c == ',' || c == '\r' || c == '\n') c = ' ';
                    safeUnit[un++] = c;
                }
                safeUnit[un] = '\0';
                snprintf(rule.label, sizeof(rule.label), "%s",
                         safeLabel[0] ? safeLabel : "value");
                snprintf(rule.unit, sizeof(rule.unit), "%s", safeUnit);
                rule.scale = (float)(r["scale"] | 1.0);
                rule.bias = (float)(r["bias"] | 0.0);
                dst.count++;
            }
        }
    }

    portENTER_CRITICAL(&s_cfgMux);
    s_activeSet = dstIdx;
    s_cfgLoaded = true;
    portEXIT_CRITICAL(&s_cfgMux);
    xSemaphoreGive(s_reloadMutex);
#endif
}

void netSnifferCsvLogObservation(const NetSnifferObservation* obs) {
#if ENABLE_MODBUS==1
    if (!obs) return;

    bool loaded, raw = false, daily = false, hasMatch = false, hasSym = false;
    NetSnifferMatchRule matched = {};
    NetSnifferSymbol matchedSym = {};
    portENTER_CRITICAL(&s_cfgMux);
    loaded = s_cfgLoaded;
    if (loaded) {
        RuleSet& rs = s_ruleSets[s_activeSet];
        raw = rs.rawCsv;
        daily = rs.dailyCsv;
        if (raw) {
            const int si = findSymbolIndex(rs.symbols, rs.symbolCount, obs);
            if (si >= 0) { matchedSym = rs.symbols[si]; hasSym = true; }
        }
        if (daily) {
            const int mi = findMatchIndex(rs.rules, rs.count, obs);
            if (mi >= 0) {
                matched = rs.rules[mi];
                rs.hits[mi]++;
                hasMatch = true;
            }
        }
    }
    portEXIT_CRITICAL(&s_cfgMux);
    if (!loaded) {
        netSnifferIntegrationReloadConfig();
        portENTER_CRITICAL(&s_cfgMux);
        RuleSet& rs = s_ruleSets[s_activeSet];
        raw = s_cfgLoaded && rs.rawCsv;
        daily = s_cfgLoaded && rs.dailyCsv;
        if (raw) {
            const int si = findSymbolIndex(rs.symbols, rs.symbolCount, obs);
            if (si >= 0) { matchedSym = rs.symbols[si]; hasSym = true; }
        }
        if (daily) {
            const int mi = findMatchIndex(rs.rules, rs.count, obs);
            if (mi >= 0) {
                matched = rs.rules[mi];
                rs.hits[mi]++;
                hasMatch = true;
            }
        }
        portEXIT_CRITICAL(&s_cfgMux);
    }
    if (!raw && !daily) return;

    char ts[24];
    if (!formatTimestamp(ts, sizeof(ts))) return;
    char day[12];
    snifferDayFromTs(ts, day);

    if (raw) appendRawLine(obs, ts, day, hasSym ? &matchedSym : nullptr);
    if (daily && hasMatch) appendDailyLine(obs, ts, matched, day);
#else
    (void)obs;
#endif
}

void netSnifferCsvLoop() {
#if ENABLE_MODBUS==1
    if (!s_cfgLoaded) netSnifferIntegrationReloadConfig();
    const uint32_t now = (uint32_t)millis();
    if (s_lastScheduledFlushMs == 0u) { s_lastScheduledFlushMs = now; return; }
    // Retry a failed pending write sooner (30 s) instead of waiting a full interval.
    bool retry = false;
    portENTER_CRITICAL(&s_csvMux);
    if (!s_lastFlushOk && s_lastFlushMs != 0u &&
        (s_rawStream.pendingLen > 0u || s_dailyStream.pendingLen > 0u) &&
        (uint32_t)(now - s_lastFlushMs) >= 30000u) retry = true;
    portEXIT_CRITICAL(&s_csvMux);
    if (retry) {
        (void)csvFlushPending(s_rawStream, true);
        (void)csvFlushPending(s_dailyStream, false);
        return;
    }
    if ((uint32_t)(now - s_lastScheduledFlushMs) < csvFlushIntervalMs()) return;
    s_lastScheduledFlushMs = now;
    (void)csvFlushPending(s_rawStream, true);
    (void)csvFlushPending(s_dailyStream, false);
#endif
}

bool netSnifferCsvFlushNow() {
#if ENABLE_MODBUS==1
    const bool a = csvFlushPending(s_rawStream, true);
    const bool b = csvFlushPending(s_dailyStream, false);
    s_lastScheduledFlushMs = (uint32_t)millis();
    return a && b;
#else
    return true;
#endif
}

uint32_t netSnifferCsvRawLines() {
#if ENABLE_MODBUS==1
    portENTER_CRITICAL(&s_csvMux);
    const uint32_t v = s_rawStream.totalLines;
    portEXIT_CRITICAL(&s_csvMux);
    return v;
#else
    return 0u;
#endif
}

uint32_t netSnifferCsvDailyLines() {
#if ENABLE_MODBUS==1
    portENTER_CRITICAL(&s_csvMux);
    const uint32_t v = s_dailyStream.totalLines;
    portEXIT_CRITICAL(&s_csvMux);
    return v;
#else
    return 0u;
#endif
}

uint32_t netSnifferCsvBufferedBytes() {
#if ENABLE_MODBUS==1
    portENTER_CRITICAL(&s_csvMux);
    const uint32_t v = (uint32_t)(s_rawStream.activeLen + s_rawStream.pendingLen +
                                  s_dailyStream.activeLen + s_dailyStream.pendingLen);
    portEXIT_CRITICAL(&s_csvMux);
    return v;
#else
    return 0u;
#endif
}

uint32_t netSnifferCsvDroppedLines() {
#if ENABLE_MODBUS==1
    portENTER_CRITICAL(&s_csvMux);
    const uint32_t v = s_rawStream.dropped + s_dailyStream.dropped;
    portEXIT_CRITICAL(&s_csvMux);
    return v;
#else
    return 0u;
#endif
}

bool netSnifferCsvLastOk() {
#if ENABLE_MODBUS==1
    portENTER_CRITICAL(&s_csvMux);
    const bool v = s_lastFlushOk;
    portEXIT_CRITICAL(&s_csvMux);
    return v;
#else
    return true;
#endif
}

uint32_t netSnifferCsvLastFlushMs() {
#if ENABLE_MODBUS==1
    portENTER_CRITICAL(&s_csvMux);
    const uint32_t v = s_lastFlushMs;
    portEXIT_CRITICAL(&s_csvMux);
    return v;
#else
    return 0u;
#endif
}

bool netSnifferResolveSymbol(uint8_t protocol, uint32_t peerIp, uint16_t unitId,
                             uint8_t area, uint16_t dbNumber, uint32_t offset,
                             uint16_t address, uint32_t value, uint32_t value32,
                             uint16_t dataLen, char* name, size_t nameCap,
                             char* unit, size_t unitCap, double* scaled) {
#if ENABLE_MODBUS==1
    bool found = false;
    char nbuf[32] = "";
    char ubuf[12] = "";
    double sv = 0.0;
    portENTER_CRITICAL(&s_cfgMux);
    const RuleSet& rs = s_ruleSets[s_activeSet];
    for (uint8_t i = 0u; i < rs.symbolCount; ++i) {
        const NetSnifferSymbol& sym = rs.symbols[i];
        if (!netSnifferSymbolMatchesObs(&sym, peerIp, protocol, unitId, area,
                                        dbNumber, offset, address)) continue;
        snprintf(nbuf, sizeof(nbuf), "%s", sym.name);
        snprintf(ubuf, sizeof(ubuf), "%s", sym.unit);
        const uint32_t raw32 = (dataLen > 2u) ? value32 : value;
        sv = netSnifferSymScaledValue(&sym, raw32, (uint8_t)dataLen);
        found = true;
        break;
    }
    portEXIT_CRITICAL(&s_cfgMux);
    if (!found) return false;
    if (name && nameCap) snprintf(name, nameCap, "%s", nbuf);
    if (unit && unitCap) snprintf(unit, unitCap, "%s", ubuf);
    if (scaled) *scaled = sv;
    return true;
#else
    (void)protocol; (void)peerIp; (void)unitId; (void)area; (void)dbNumber;
    (void)offset; (void)address; (void)value; (void)value32; (void)dataLen;
    (void)name; (void)nameCap; (void)unit; (void)unitCap; (void)scaled;
    return false;
#endif
}

uint8_t netSnifferRuleHits(uint32_t* out, uint8_t maxCount) {
#if ENABLE_MODBUS==1
    if (!out) return 0u;
    portENTER_CRITICAL(&s_cfgMux);
    const RuleSet& rs = s_ruleSets[s_activeSet];
    const uint8_t n = (rs.count < maxCount) ? rs.count : maxCount;
    for (uint8_t i = 0u; i < n; ++i) out[i] = rs.hits[i];
    portEXIT_CRITICAL(&s_cfgMux);
    return n;
#else
    (void)out; (void)maxCount;
    return 0u;
#endif
}

void netSnifferRxInjectObservation(const NetSnifferObservation* obs) {
    NetSnifferLineInjectFn injectFn = s_rxInjectFn;
    if (!obs || !injectFn) return;
    if (obs->protocol == NET_SNIFFER_PROTO_UNKNOWN) return;
    if (obs->protocol == NET_SNIFFER_PROTO_FINS) return; // detect-only

    char ip[16];
    formatIp(obs->peerIp, ip, sizeof(ip));
    char line[192];
    int n = 0;
    if (obs->protocol == NET_SNIFFER_PROTO_S7COMM) {
        n = snprintf(line, sizeof(line), "[SNIFF S7 %s] %s DB%u off=%lu val=%lu q=%u",
                     ip, kindName(obs->kind), (unsigned)obs->dbNumber,
                     (unsigned long)obs->offset, (unsigned long)obs->value32,
                     (unsigned)obs->quality);
    } else {
        const double value = netSnifferObsRawValue(obs);
        n = snprintf(line, sizeof(line), "[SNIFF MODBUS %s] %s unit=%u addr=%u val=%.4g q=%u",
                     ip, kindName(obs->kind), (unsigned)obs->unitId,
                     (unsigned)obs->address, value, (unsigned)obs->quality);
    }
    if (n <= 0) return;
    size_t len = (size_t)n;
    if (len >= sizeof(line)) len = sizeof(line) - 1;
    injectFn(line, len);
    netSnifferNoteRxInject();
}

#endif // ENABLE_NET_SNIFFER==1
