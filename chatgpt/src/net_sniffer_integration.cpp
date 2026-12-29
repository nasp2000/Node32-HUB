#include "feature_flags.h"
#if ENABLE_NET_SNIFFER==1

#include "net_sniffer_integration.h"
#include "net_sniffer_match.h"
#include "net_sniffer.h"
#include "net_sniffer_sample.h"
#include <stdio.h>
#include <string.h>
#include <Arduino.h>
#include <ArduinoJson.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <atomic>
#include "ConfigManager.h"
#include "commands.h"   // INFO + sendVirtualMessage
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
        case NET_SNIFFER_OBS_FINS_READ:              return "FINS_RD";
        case NET_SNIFFER_OBS_FINS_WRITE:             return "FINS_WR";
        case NET_SNIFFER_OBS_FINS_ERROR:             return "FINS_ERR";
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
    uint32_t rawSampleIntervalMs;
    uint32_t dailySampleIntervalMs;
    uint8_t count;
    uint32_t hits[NET_SNIFFER_MATCH_RULES_MAX];
    NetSnifferMatchRule rules[NET_SNIFFER_MATCH_RULES_MAX];
    uint8_t symbolCount;
    NetSnifferSymbol symbols[NET_SNIFFER_SYMBOLS_MAX];
    uint8_t endpointCount;
    NetSnifferEndpoint endpoints[NET_SNIFFER_ENDPOINTS_MAX];
};
static RuleSet s_ruleSets[2];
static portMUX_TYPE s_cfgMux = portMUX_INITIALIZER_UNLOCKED;
static uint8_t s_activeSet = 0u;
static bool s_cfgLoaded = false;
static SemaphoreHandle_t s_reloadMutex = nullptr;

#if ENABLE_MODBUS==1
static const char SNIFFER_RAW_HEADER[] =
    "timestamp,peer_ip,protocol,peer_port,kind,function_code,unit_id,area,db,offset,address,"
    "data_len,value,value32,quality,correlated,error_class,symbol,scaled,unit,"
    "client_ip,client_port,direction,client_name,server_name";
// Same 75% high-water policy as RS232/TDK (128 KB -> 96 KB): 256 KB PSRAM
// buffer flushes at 192 KB (plus the configured 30-minute interval), each
// raw file rotated at 10 MB (daily reports stay on the 1 MB email-friendly limit).
static const uint32_t NET_SNIFFER_CSV_BUF_CAP = 262144u;   // 256 KB PSRAM per buffer
static const uint32_t NET_SNIFFER_CSV_FLUSH_AT = 196608u;  // 192 KB watermark (75%)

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
static portMUX_TYPE s_sampleMux = portMUX_INITIALIZER_UNLOCKED;
static portMUX_TYPE s_diagMux = portMUX_INITIALIZER_UNLOCKED;
static std::atomic<uint32_t> s_dailyRuleLines(0);
static std::atomic<uint32_t> s_dailySymbolLines(0);
static std::atomic<uint32_t> s_dailyThrottled(0);
static std::atomic<uint32_t> s_dailyClockSkipped(0);
static char s_lastDailyRow[256] = "";
static bool s_lastFlushOk = true;
static uint32_t s_lastFlushMs = 0u;
static uint32_t s_lastScheduledFlushMs = 0u;
static std::atomic<uint32_t> s_sampleGen{1u};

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
        if (!needFlush && s.activeLen >= NET_SNIFFER_CSV_FLUSH_AT && s.pendingLen == 0u) {
            char* t = s.active; s.active = s.pending; s.pending = t;
            s.pendingLen = s.activeLen; s.pendingLines = s.activeLines;
            memcpy(s.pendingDay, s.activeDay, sizeof(s.pendingDay));
            s.activeLen = 0u; s.activeLines = 0u; s.activeDay[0] = '\0';
            s.active[0] = '\0';
            needFlush = true;
        }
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
                          const NetSnifferSymbol* sym, const char* clientName,
                          const char* serverName) {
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
    char clientIp[16] = "";
    formatIp(obs->clientIp, clientIp, sizeof(clientIp));
    const int n = snprintf(row, sizeof(row),
             "%s,%s,%u,%u,%u,%u,%u,0x%02X,%u,%lu,%u,%u,%u,%lu,%u,%u,%u,%s,%s,%s,%s,%u,%u,%s,%s\n",
             ts, ip, (unsigned)obs->protocol, (unsigned)obs->peerPort,
             (unsigned)obs->kind, (unsigned)obs->functionCode,
             (unsigned)obs->unitId, (unsigned)obs->area,
             (unsigned)obs->dbNumber, (unsigned long)obs->offset,
             (unsigned)obs->address, (unsigned)obs->dataLength,
             (unsigned)obs->value, (unsigned long)obs->value32,
             (unsigned)obs->quality, (unsigned)obs->correlated,
             (unsigned)obs->errorClass,
             symText, scaledText, sym ? sym->unit : "",
             clientIp, (unsigned)obs->clientPort, (unsigned)obs->direction,
             clientName ? clientName : "", serverName ? serverName : "");
    if (n <= 0) return;
    size_t len = (size_t)n;
    if (len >= sizeof(row)) len = sizeof(row) - 1u;
    csvEnqueue(s_rawStream, row, len, true, day);
}

static void appendDailyLine(const NetSnifferObservation* obs, const char* ts,
                            const NetSnifferMatchRule& r, const char* day,
                            const char* clientName, const char* serverName) {
    char ip[16];
    formatIp(obs->peerIp, ip, sizeof(ip));
    char dev[72];
    if (clientName && clientName[0] && serverName && serverName[0]) {
        snprintf(dev, sizeof(dev), "%s>%s", clientName, serverName);
    } else if (serverName && serverName[0]) {
        snprintf(dev, sizeof(dev), "%s", serverName);
    } else if (clientName && clientName[0]) {
        snprintf(dev, sizeof(dev), "%s", clientName);
    } else {
        snprintf(dev, sizeof(dev), "SNIFF_%s_%s", protoTag(obs->protocol), ip);
    }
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
    portENTER_CRITICAL(&s_diagMux);
    size_t keep = len < sizeof(s_lastDailyRow) - 1u ? len : sizeof(s_lastDailyRow) - 1u;
    while (keep > 0u && (row[keep - 1u] == '\n' || row[keep - 1u] == '\r')) keep--;
    memcpy(s_lastDailyRow, row, keep);
    s_lastDailyRow[keep] = '\0';
    portEXIT_CRITICAL(&s_diagMux);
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
    dst.rawSampleIntervalMs = 0u;
    dst.dailySampleIntervalMs = 0u;
    dst.count = 0u;
    dst.symbolCount = 0u;
    dst.endpointCount = 0u;
    memset(dst.hits, 0, sizeof(dst.hits));

    JsonVariant sec = configManager.getSection("sniffer");
    if (sec.is<JsonObject>()) {
        dst.rawCsv = sec["raw_csv"] | false;
        dst.dailyCsv = sec["daily_csv"] | true;
        const uint32_t legacySi = (uint32_t)(sec["sample_interval_s"] | 0);
        JsonVariant rawV = sec["raw_sample_interval_s"];
        JsonVariant dailyV = sec["daily_sample_interval_s"];
        uint32_t rawSi = rawV.isNull() ? legacySi : (uint32_t)(rawV | 0);
        uint32_t dailySi = dailyV.isNull() ? legacySi : (uint32_t)(dailyV | 0);
        if (rawSi > 86400u) rawSi = 86400u;
        if (dailySi > 86400u) dailySi = 86400u;
        dst.rawSampleIntervalMs = rawSi * 1000UL;
        dst.dailySampleIntervalMs = dailySi * 1000UL;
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
                sym.logDaily = (o["log_daily"] | false) ? 1u : 0u;
                copySymbolText(sym.name, sizeof(sym.name), (const char*)(o["name"] | ""));
                copySymbolText(sym.unit, sizeof(sym.unit), (const char*)(o["unit"] | ""));
                copySymbolText(sym.comment, sizeof(sym.comment), (const char*)(o["comment"] | ""));
                if (!sym.name[0]) snprintf(sym.name, sizeof(sym.name), "symbol");
                sym.scale = (float)(o["scale"] | 1.0);
                sym.bias = (float)(o["bias"] | 0.0);
                dst.symbolCount++;
            }
        }
        JsonVariant endpoints = sec["endpoints"];
        if (endpoints.is<JsonArray>()) {
            for (JsonVariant ev : endpoints.as<JsonArray>()) {
                if (dst.endpointCount >= NET_SNIFFER_ENDPOINTS_MAX) break;
                JsonObject o = ev.as<JsonObject>();
                if (o.isNull()) continue;
                const uint32_t ip = netSnifferParseIpv4((const char*)(o["ip"] | ""));
                if (ip == 0u) continue;
                NetSnifferEndpoint& ep = dst.endpoints[dst.endpointCount];
                memset(&ep, 0, sizeof(ep));
                ep.ip = ip;
                ep.role = (uint8_t)(o["role"] | 0);
                copySymbolText(ep.name, sizeof(ep.name), (const char*)(o["name"] | ""));
                if (!ep.name[0]) snprintf(ep.name, sizeof(ep.name), "%s", netSnifferRoleTag(ep.role));
                copySymbolText(ep.mac, sizeof(ep.mac), (const char*)(o["mac"] | ""));
                dst.endpointCount++;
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
                rule.direction = (uint8_t)(r["direction"] | 0);
                if (rule.direction > 2u) rule.direction = 0u;
                copySymbolText(rule.symbol, sizeof(rule.symbol), (const char*)(r["symbol"] | ""));
                const char* label = r["label"] | "";
                const char* unit = r["unit"] | "";
                char safeLabel[24], safeUnit[12];
                size_t ln = 0u;
                if (label) for (const char* p = label; *p && ln < sizeof(safeLabel) - 1u; ++p) {
                    char c = *p; if (c == ',' || c == '\r' || c == '\n' || c == '"' || c == '\\') c = ' ';
                    safeLabel[ln++] = c;
                }
                safeLabel[ln] = '\0';
                size_t un = 0u;
                if (unit) for (const char* p = unit; *p && un < sizeof(safeUnit) - 1u; ++p) {
                    char c = *p; if (c == ',' || c == '\r' || c == '\n' || c == '"' || c == '\\') c = ' ';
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

    // Rules may reference a symbol by name; copy effective addressing/scale from
    // the dictionary so editing a symbol updates every referencing rule.
    for (uint8_t ri = 0u; ri < dst.count; ++ri) {
        NetSnifferMatchRule& rule = dst.rules[ri];
        if (!rule.symbol[0]) continue;
        bool foundRef = false;
        for (uint8_t si = 0u; si < dst.symbolCount; ++si) {
            const NetSnifferSymbol& sym = dst.symbols[si];
            if (strncmp(sym.name, rule.symbol, sizeof(rule.symbol)) != 0) continue;
            rule.protocol = sym.protocol;
            rule.db = sym.db;
            rule.addr = sym.addr;
            rule.addrWord = sym.addrWord;
            rule.unitId = sym.unitId;
            rule.area = sym.area;
            snprintf(rule.label, sizeof(rule.label), "%s", sym.name);
            snprintf(rule.unit, sizeof(rule.unit), "%s", sym.unit);
            rule.scale = sym.scale;
            rule.bias = sym.bias;
            foundRef = true;
            break;
        }
        if (!foundRef) rule.protocol = NET_SNIFFER_PROTO_UNKNOWN;
    }

    portENTER_CRITICAL(&s_cfgMux);
    s_activeSet = dstIdx;
    s_cfgLoaded = true;
    portEXIT_CRITICAL(&s_cfgMux);
    s_sampleGen.fetch_add(1u, std::memory_order_relaxed);
    xSemaphoreGive(s_reloadMutex);
#endif
}

// ---- Automatic symbol learning from configured PLC devices ----
uint8_t netSnifferLearnSymbolsFromDevices(NetSnifferSymbol* out, uint8_t maxCount) {
#if ENABLE_MODBUS==1
    if (!out || maxCount == 0u) return 0u;
    JsonVariant mb = configManager.getSection("modbus");
    if (!mb.is<JsonObject>() || !mb["devices"].is<JsonArray>()) return 0u;
    uint8_t count = 0u;
    for (JsonVariant dv : mb["devices"].as<JsonArray>()) {
        if (count >= maxCount) break;
        JsonObject dev = dv.as<JsonObject>();
        if (dev.isNull()) continue;
        if (!(dev["enabled"] | false)) continue;   // same rule as /api/net-sniffer/learn
        const uint8_t devProto = (uint8_t)(dev["protocol"] | 0);
        if (devProto > 2u) continue;
        const uint8_t proto = (devProto == 0u) ? NET_SNIFFER_PROTO_MODBUS_TCP
                            : (devProto == 1u) ? NET_SNIFFER_PROTO_S7COMM
                                               : NET_SNIFFER_PROTO_FINS;
        if (!dev["regs"].is<JsonArray>()) continue;
        const char* devName = (const char*)(dev["name"] | "dev");
        const uint16_t s7Db = (uint16_t)(dev["s7Db"] | 1u);
        const uint8_t s7Area = (uint8_t)(dev["s7Area"] | 0x84u);
        const uint8_t unitId = (uint8_t)(dev["slaveId"] | 1u);
        const uint8_t omArea = (uint8_t)(dev["omronArea"] | 0x82u);
        for (JsonVariant rv : dev["regs"].as<JsonArray>()) {
            if (count >= maxCount) break;
            JsonObject r = rv.as<JsonObject>();
            if (r.isNull()) continue;
            NetSnifferSymbol& so = out[count];
            memset(&so, 0, sizeof(so));
            so.protocol = proto;
            so.db = (proto == NET_SNIFFER_PROTO_S7COMM) ? s7Db : 0u;
            so.addr = (uint32_t)(r["addr"] | 0u);
            so.addrWord = (proto == NET_SNIFFER_PROTO_S7COMM) ? 1u : 0u;
            so.unitId = (proto == NET_SNIFFER_PROTO_MODBUS_TCP) ? unitId : 0u;
            so.area = (proto == NET_SNIFFER_PROTO_S7COMM) ? s7Area
                    : (proto == NET_SNIFFER_PROTO_FINS) ? omArea : 0u;
            const uint8_t rt = (uint8_t)(r["type"] | 0);
            so.type = (rt == 0u) ? NET_SNIFFER_SYM_UINT16
                    : (rt == 1u) ? NET_SNIFFER_SYM_INT16
                    : (rt == 2u) ? NET_SNIFFER_SYM_UINT32
                    : (rt == 3u) ? NET_SNIFFER_SYM_INT32
                    : (rt == 4u) ? NET_SNIFFER_SYM_FLOAT32
                    : (rt == 5u) ? NET_SNIFFER_SYM_BOOL
                                 : NET_SNIFFER_SYM_UNKNOWN;
            char nm[32], un[12];
            const char* lbl = (const char*)(r["label"] | "reg");
            snprintf(nm, sizeof(nm), "%s.%s", devName, lbl);
            snprintf(un, sizeof(un), "%s", (const char*)(r["unit"] | ""));
            copySymbolText(so.name, sizeof(so.name), nm);
            copySymbolText(so.unit, sizeof(so.unit), un);
            so.comment[0] = '\0';
            so.logDaily = 0u;
            so.scale = (float)(r["scale"] | 1.0f);
            so.bias = (float)(r["bias"] | 0.0f);
            count++;
        }
    }
    return count;
#else
    (void)out; (void)maxCount;
    return 0u;
#endif
}

bool netSnifferAutoLearnFromDevices() {
#if ENABLE_MODBUS==1
    NetSnifferSymbol learned[NET_SNIFFER_SYMBOLS_MAX];
    const uint8_t n = netSnifferLearnSymbolsFromDevices(learned, NET_SNIFFER_SYMBOLS_MAX);
    if (n == 0u) return false;
    JsonVariant secV = configManager.getSection("sniffer");
    JsonObject sec = secV.as<JsonObject>();
    if (sec.isNull()) return false;
    JsonArray syms;
    if (sec["symbols"].is<JsonArray>()) syms = sec["symbols"].as<JsonArray>();
    else {
        sec["symbols"].to<JsonArray>();
        syms = sec["symbols"].as<JsonArray>();
    }
    uint8_t added = 0u;
    const bool autoRules = sec["auto_rule_new_symbols"] | false;
    JsonArray rules;
    if (autoRules) {
        if (sec["rules"].is<JsonArray>()) rules = sec["rules"].as<JsonArray>();
        else { sec["rules"].to<JsonArray>(); rules = sec["rules"].as<JsonArray>(); }
    }
    for (uint8_t i = 0u; i < n; ++i) {
        const NetSnifferSymbol& s = learned[i];
        if (syms.size() >= NET_SNIFFER_SYMBOLS_MAX) break;
        bool exists = false;
        for (JsonVariant sv : syms) {
            JsonObject o = sv.as<JsonObject>();
            if (o.isNull()) continue;
            if ((uint8_t)(o["protocol"] | 0) == s.protocol &&
                (uint16_t)(o["db"] | 0) == s.db &&
                (uint32_t)(o["addr"] | 0u) == s.addr &&
                ((o["addr_word"] | false) ? 1u : 0u) == s.addrWord &&
                (uint8_t)(o["unit_id"] | 0) == s.unitId &&
                (uint8_t)(o["area"] | 0) == s.area) {
                exists = true;
                break;
            }
        }
        if (exists) continue;
        JsonObject o = syms.createNestedObject();
        o["protocol"] = s.protocol;
        o["db"] = s.db;
        o["addr"] = s.addr;
        o["addr_word"] = (s.addrWord != 0u);
        o["unit_id"] = s.unitId;
        o["area"] = s.area;
        o["type"] = s.type;
        o["name"] = s.name;
        o["unit"] = s.unit;
        o["comment"] = s.comment;
        o["log_daily"] = true;   // auto-learned symbols write the daily CSV automatically
        o["scale"] = s.scale;
        o["bias"] = s.bias;
        added++;
        if (autoRules && rules && rules.size() < NET_SNIFFER_MATCH_RULES_MAX &&
            (s.protocol == NET_SNIFFER_PROTO_MODBUS_TCP || s.protocol == NET_SNIFFER_PROTO_S7COMM)) {
            bool ruleExists = false;
            for (JsonVariant rv : rules) {
                JsonObject ro = rv.as<JsonObject>();
                if (ro.isNull()) continue;
                if ((uint8_t)(ro["protocol"] | 0) == s.protocol &&
                    (uint16_t)(ro["db"] | 0) == s.db &&
                    (uint32_t)(ro["addr"] | 0u) == s.addr &&
                    ((ro["addr_word"] | false) ? 1u : 0u) == s.addrWord &&
                    (uint8_t)(ro["unit_id"] | 0) == s.unitId &&
                    (uint8_t)(ro["area"] | 0) == s.area) {
                    ruleExists = true;
                    break;
                }
            }
            if (!ruleExists) {
                JsonObject nr = rules.createNestedObject();
                nr["protocol"] = s.protocol;
                nr["peer"] = "";
                nr["db"] = s.db;
                nr["addr"] = s.addr;
                nr["addr_word"] = (s.addrWord != 0u);
                nr["unit_id"] = s.unitId;
                nr["area"] = s.area;
                nr["direction"] = 0;
                nr["symbol"] = s.name;
                nr["label"] = s.name;
                nr["unit"] = s.unit;
                nr["scale"] = s.scale;
                nr["bias"] = s.bias;
            }
        }
    }
    if (added == 0u) return false;
    configManager.saveSection("sniffer");
    netSnifferIntegrationReloadConfig();
    sendVirtualMessage(String(F("[SNIFFER] Auto-learned symbols from device config: ")) + String((unsigned)added), INFO);
    return true;
#else
    return false;
#endif
}

// ---- Optional CSV sampling interval (0 = log every observation) ----
struct CsvSampleEntry {
    uint32_t gen;
    uint32_t peerIp;
    uint32_t address;
    uint32_t offset;
    uint16_t dbNumber;
    uint16_t peerPort;
    uint32_t lastRawMs;
    uint32_t lastDailyMs;
    uint8_t  protocol, unitId, area, kind, functionCode, direction;
    uint8_t  seenMask;
};
static const uint16_t CSV_SAMPLE_SLOTS = 512u;
static CsvSampleEntry* s_sampleEntries = nullptr;
static uint16_t s_sampleNext = 0u;
static bool csvSampleKeyEq(const CsvSampleEntry* e, const NetSnifferObservation* o) {
    return e->peerIp == o->peerIp && e->dbNumber == o->dbNumber &&
           e->address == o->address && e->offset == o->offset &&
           e->protocol == o->protocol && e->unitId == o->unitId &&
           e->area == o->area && e->kind == o->kind &&
           e->functionCode == o->functionCode && e->direction == o->direction;
}
static void csvSampleDecide(const NetSnifferObservation* obs,
                            uint32_t rawIntervalMs, uint32_t dailyIntervalMs,
                            bool wantRaw, bool wantDaily, bool* logRaw, bool* logDaily) {
    if (logRaw) *logRaw = wantRaw;
    if (logDaily) *logDaily = wantDaily;
    const bool checkRaw = wantRaw && rawIntervalMs > 0u;
    const bool checkDaily = wantDaily && dailyIntervalMs > 0u;
    if (!checkRaw && !checkDaily) return;
    if (!s_sampleEntries) {
        s_sampleEntries = (CsvSampleEntry*)heap_caps_calloc(
            CSV_SAMPLE_SLOTS, sizeof(CsvSampleEntry), MALLOC_CAP_SPIRAM);
        if (!s_sampleEntries) return;   // fallback: log everything
    }
    const uint32_t now = (uint32_t)millis();
    portENTER_CRITICAL(&s_sampleMux);
    const uint32_t gen = s_sampleGen.load(std::memory_order_relaxed);
    CsvSampleEntry* e = nullptr;
    for (uint16_t i = 0u; i < CSV_SAMPLE_SLOTS; ++i) {
        CsvSampleEntry& c = s_sampleEntries[i];
        if (c.gen == gen && csvSampleKeyEq(&c, obs)) { e = &c; break; }
    }
    if (!e) {
        for (uint16_t i = 0u; i < CSV_SAMPLE_SLOTS; ++i) {
            CsvSampleEntry& c = s_sampleEntries[i];
            if (c.gen != gen) { e = &c; break; }
        }
        if (!e) {
            e = &s_sampleEntries[s_sampleNext % CSV_SAMPLE_SLOTS];
            s_sampleNext++;
        }
        memset(e, 0, sizeof(*e));
        e->gen = gen;
        e->peerIp = obs->peerIp;
        e->address = obs->address;
        e->offset = obs->offset;
        e->dbNumber = obs->dbNumber;
        e->peerPort = obs->peerPort;
        e->protocol = obs->protocol;
        e->unitId = obs->unitId;
        e->area = obs->area;
        e->kind = obs->kind;
        e->functionCode = obs->functionCode;
        e->direction = obs->direction;
    }
    if (logRaw && checkRaw) {
        const bool seen = (e->seenMask & 1u) != 0u;
        if (netSnifferSampleDue(seen, now, e->lastRawMs, rawIntervalMs)) {
            e->seenMask |= 1u; e->lastRawMs = now;
        } else *logRaw = false;
    }
    if (logDaily && checkDaily) {
        const bool seen = (e->seenMask & 2u) != 0u;
        if (netSnifferSampleDue(seen, now, e->lastDailyMs, dailyIntervalMs)) {
            e->seenMask |= 2u; e->lastDailyMs = now;
        } else *logDaily = false;
    }
    portEXIT_CRITICAL(&s_sampleMux);
}

static bool s_lastObsMatched = false;
bool netSnifferIntegrationLastObservationMatched() { return s_lastObsMatched; }

void netSnifferCsvLogObservation(const NetSnifferObservation* obs) {
#if ENABLE_MODBUS==1
    if (!obs) return;

    s_lastObsMatched = false;
    bool loaded, raw = false, daily = false, hasMatch = false, dailyFromRule = false;
    uint32_t rawSampleMs = 0u, dailySampleMs = 0u;
    NetSnifferMatchRule matched = {};
    NetSnifferSymbol matchedSym = {};
    bool hasSym = false;
    NetSnifferEndpoint epClient = {};
    NetSnifferEndpoint epServer = {};
    bool hasClient = false, hasServer = false;

    auto snapshot = [&]() {
        portENTER_CRITICAL(&s_cfgMux);
        loaded = s_cfgLoaded;
        if (loaded) {
            RuleSet& rs = s_ruleSets[s_activeSet];
            raw = rs.rawCsv;
            daily = rs.dailyCsv;
            rawSampleMs = rs.rawSampleIntervalMs;
            dailySampleMs = rs.dailySampleIntervalMs;
            int si = findSymbolIndex(rs.symbols, rs.symbolCount, obs);
            if (si < 0 && obs->protocol == NET_SNIFFER_PROTO_S7COMM &&
                (obs->area == 0x84u || obs->area == 0x81u || obs->area == 0x82u || obs->area == 0x83u) &&
                obs->offset < 0x100000u && (obs->area != 0x84u || obs->dbNumber > 0u)) {
                const uint8_t ty = ConfigManager::snifferGuessObsType((uint8_t)obs->dataLength, obs->value32);
                if (configManager.addSnifferAutoSymbol(obs->dbNumber, obs->offset, ty, obs->area)) {
                    portEXIT_CRITICAL(&s_cfgMux);
                    netSnifferIntegrationReloadConfig();
                    portENTER_CRITICAL(&s_cfgMux);
                    si = findSymbolIndex(rs.symbols, rs.symbolCount, obs);
                }
            }
            if (si >= 0) { matchedSym = rs.symbols[si]; hasSym = true; }
            if (daily) {
                const int mi = findMatchIndex(rs.rules, rs.count, obs);
                if (mi >= 0) {
                    matched = rs.rules[mi];
                    rs.hits[mi]++;
                    hasMatch = true;
                    dailyFromRule = true;
                } else if (hasSym && matchedSym.logDaily) {
                    // Symbol log_daily flag auto-writes the decoded line.
                    matched.protocol = matchedSym.protocol;
                    matched.db = matchedSym.db;
                    matched.addr = matchedSym.addr;
                    matched.addrWord = matchedSym.addrWord;
                    matched.unitId = matchedSym.unitId;
                    matched.area = matchedSym.area;
                    snprintf(matched.label, sizeof(matched.label), "%s", matchedSym.name);
                    snprintf(matched.unit, sizeof(matched.unit), "%s", matchedSym.unit);
                    matched.scale = matchedSym.scale;
                    matched.bias = matchedSym.bias;
                    hasMatch = true;
                }
            }
            const NetSnifferEndpoint* ce = netSnifferEndpointFind(rs.endpoints, rs.endpointCount, obs->clientIp);
            if (ce) { epClient = *ce; hasClient = true; }
            const NetSnifferEndpoint* se = netSnifferEndpointFind(rs.endpoints, rs.endpointCount, obs->peerIp);
            if (se) { epServer = *se; hasServer = true; }
        }
        portEXIT_CRITICAL(&s_cfgMux);
    };
    snapshot();
    if (!loaded) {
        netSnifferIntegrationReloadConfig();
        snapshot();
    }
    s_lastObsMatched = (daily && hasMatch);
    if (!raw && !daily) return;
    // Check the clock before consuming a sample slot: after boot the first
    // packet must not burn the interval while NTP hasn't synced yet.
    char ts[24];
    if (!formatTimestamp(ts, sizeof(ts))) {
        if (daily && hasMatch) s_dailyClockSkipped.fetch_add(1u, std::memory_order_relaxed);
        return;
    }
    char day[12];
    snifferDayFromTs(ts, day);

    bool logRaw = false, logDaily = false;
    csvSampleDecide(obs, rawSampleMs, dailySampleMs, raw, daily && hasMatch, &logRaw, &logDaily);
    if (daily && hasMatch) {
        if (logDaily) {
            if (dailyFromRule) s_dailyRuleLines.fetch_add(1u, std::memory_order_relaxed);
            else s_dailySymbolLines.fetch_add(1u, std::memory_order_relaxed);
        } else {
            s_dailyThrottled.fetch_add(1u, std::memory_order_relaxed);
        }
    }
    if (!logRaw && !logDaily) return;

    if (logRaw) appendRawLine(obs, ts, day, hasSym ? &matchedSym : nullptr,
                              hasClient ? epClient.name : "", hasServer ? epServer.name : "");
    if (logDaily) appendDailyLine(obs, ts, matched, day,
                                  hasClient ? epClient.name : "",
                                  hasServer ? epServer.name : "");
#else
    (void)obs;
#endif
}

// S7CommPlus names captured from the Explore/GetVarSubStreamed exchange at
// session start: persist each new name once into a day CSV (source S7NAMES)
// so they survive reboots and are not lost when the HMI reconnects.
static void netSnifferS7pPersistNames() {
#if ENABLE_MODBUS==1
    NetSnifferS7PlusDiag d;
    memset(&d, 0, sizeof(d));
    netSnifferS7PlusRuntimeDiag(&d);
    if (d.nameCount == 0u) return;
    const time_t nowT = time(nullptr);
    if (!sd_layout::clockReady(nowT)) return;
    struct tm tmv;
    localtime_r(&nowT, &tmv);
    char ts[24];
    strftime(ts, sizeof(ts), "%Y-%m-%d %H:%M:%S", &tmv);
    char day[12];
    strftime(day, sizeof(day), "%Y-%m-%d", &tmv);
    static char s_seen[32][24];
    static uint8_t s_seenCount = 0u;
    for (uint8_t i = 0u; i < d.nameCount && i < NET_SNIFFER_S7P_NAME_SLOTS; ++i) {
        const char* nm = d.names[i];
        if (!nm[0]) continue;
        bool dup = false;
        for (uint8_t k = 0u; k < s_seenCount; ++k) {
            if (strncmp(s_seen[k], nm, sizeof(s_seen[0]) - 1u) == 0) { dup = true; break; }
        }
        if (dup) continue;
        char line[64];
        const int n = snprintf(line, sizeof(line), "%s,%s\n", ts, nm);
        if (n <= 0 || (size_t)n >= sizeof(line)) continue;
        if (modbusCsvAppendBufferForDay(line, (size_t)n, "S7NAMES", "ts,name", day)) {
            if (s_seenCount < 32u) {
                strncpy(s_seen[s_seenCount], nm, sizeof(s_seen[0]) - 1u);
                s_seen[s_seenCount][sizeof(s_seen[0]) - 1u] = '\0';
                s_seenCount++;
            }
        }
    }
#endif
}

void netSnifferCsvLoop() {
#if ENABLE_MODBUS==1
    if (!s_cfgLoaded) netSnifferIntegrationReloadConfig();
    const uint32_t now = (uint32_t)millis();
    static uint32_t s_lastNamesMs = 0u;
    if (s_lastNamesMs == 0u || (uint32_t)(now - s_lastNamesMs) >= 10000u) {
        s_lastNamesMs = now;
        netSnifferS7pPersistNames();
    }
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

void netSnifferCsvResetState() {
#if ENABLE_MODBUS==1
    s_sampleGen.fetch_add(1u, std::memory_order_relaxed);
    portENTER_CRITICAL(&s_csvMux);
    CsvStream* streams[2] = { &s_rawStream, &s_dailyStream };
    for (uint8_t i = 0u; i < 2u; ++i) {
        CsvStream& st = *streams[i];
        if (!st.active || !st.pending || st.flushing) continue;
        st.activeLen = 0u; st.pendingLen = 0u;
        st.activeLines = 0u; st.pendingLines = 0u;
        st.totalLines = 0u; st.flushedLines = 0u; st.dropped = 0u;
        st.activeDay[0] = '\0'; st.pendingDay[0] = '\0';
        st.active[0] = '\0'; st.pending[0] = '\0';
    }
    s_lastFlushOk = true;
    s_lastFlushMs = 0u;
    s_lastScheduledFlushMs = 0u;
    portEXIT_CRITICAL(&s_csvMux);
    s_dailyRuleLines.store(0u, std::memory_order_relaxed);
    s_dailySymbolLines.store(0u, std::memory_order_relaxed);
    s_dailyThrottled.store(0u, std::memory_order_relaxed);
    s_dailyClockSkipped.store(0u, std::memory_order_relaxed);
    portENTER_CRITICAL(&s_diagMux);
    s_lastDailyRow[0] = '\0';
    portEXIT_CRITICAL(&s_diagMux);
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

bool netSnifferEndpointLookup(uint32_t ip, char* name, size_t nameCap, uint8_t* role) {
#if ENABLE_MODBUS==1
    bool found = false;
    char nbuf[32] = "";
    uint8_t rbuf = 0u;
    portENTER_CRITICAL(&s_cfgMux);
    const RuleSet& rs = s_ruleSets[s_activeSet];
    const NetSnifferEndpoint* ep = netSnifferEndpointFind(rs.endpoints, rs.endpointCount, ip);
    if (ep) {
        snprintf(nbuf, sizeof(nbuf), "%s", ep->name);
        rbuf = ep->role;
        found = true;
    }
    portEXIT_CRITICAL(&s_cfgMux);
    if (!found) return false;
    if (name && nameCap) snprintf(name, nameCap, "%s", nbuf);
    if (role) *role = rbuf;
    return true;
#else
    (void)ip; (void)name; (void)nameCap; (void)role;
    return false;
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

    char ip[16];
    formatIp(obs->peerIp, ip, sizeof(ip));
    char line[208];
    int n = 0;
    const char* matchPrefix = netSnifferIntegrationLastObservationMatched() ? "[MATCH] " : "";
    if (obs->protocol == NET_SNIFFER_PROTO_S7COMM) {
        n = snprintf(line, sizeof(line), "%s[SNIFF S7 %s] %s DB%u off=%lu val=%lu q=%u",
                     matchPrefix, ip, kindName(obs->kind), (unsigned)obs->dbNumber,
                     (unsigned long)obs->offset, (unsigned long)obs->value32,
                     (unsigned)obs->quality);
    } else if (obs->protocol == NET_SNIFFER_PROTO_FINS) {
        const double value = netSnifferObsRawValue(obs);
        n = snprintf(line, sizeof(line), "%s[SNIFF FINS %s] %s area=0x%02X addr=%u val=%.4g q=%u",
                     matchPrefix, ip, kindName(obs->kind), (unsigned)obs->area,
                     (unsigned)obs->address, value, (unsigned)obs->quality);
    } else {
        const double value = netSnifferObsRawValue(obs);
        n = snprintf(line, sizeof(line), "%s[SNIFF MODBUS %s] %s unit=%u addr=%u val=%.4g q=%u",
                     matchPrefix, ip, kindName(obs->kind), (unsigned)obs->unitId,
                     (unsigned)obs->address, value, (unsigned)obs->quality);
    }
    if (n <= 0) return;
    size_t len = (size_t)n;
    if (len >= sizeof(line)) len = sizeof(line) - 1;
    injectFn(line, len);
    netSnifferNoteRxInject();
}


// ---- Daily CSV diagnostics + read-only destination classifier ----
uint32_t netSnifferCsvDailyRuleLines() {
    return s_dailyRuleLines.load(std::memory_order_relaxed);
}
uint32_t netSnifferCsvDailySymbolLines() {
    return s_dailySymbolLines.load(std::memory_order_relaxed);
}
uint32_t netSnifferCsvDailyThrottled() {
    return s_dailyThrottled.load(std::memory_order_relaxed);
}
uint32_t netSnifferCsvDailyClockSkipped() {
    return s_dailyClockSkipped.load(std::memory_order_relaxed);
}
bool netSnifferCsvLastDailyLine(char* out, size_t cap) {
    if (!out || cap == 0u) return false;
    out[0] = '\0';
    portENTER_CRITICAL(&s_diagMux);
    const size_t n = strlen(s_lastDailyRow);
    const size_t c = (n < cap - 1u) ? n : cap - 1u;
    memcpy(out, s_lastDailyRow, c);
    out[c] = '\0';
    portEXIT_CRITICAL(&s_diagMux);
    return c > 0u;
}

void netSnifferIntegrationClassify(const NetSnifferObservation* obs, NetSnifferCsvClass* out) {
    if (!out) return;
    memset(out, 0, sizeof(*out));
    if (!obs) return;
#if ENABLE_MODBUS==1
    bool loaded = false, raw = false, daily = false;
    uint32_t rawSampleMs = 0u, dailySampleMs = 0u;
    bool hasMatch = false, viaRule = false, hasSym = false;
    NetSnifferMatchRule matched = {};
    NetSnifferSymbol matchedSym = {};
    auto snapshot = [&]() {
        portENTER_CRITICAL(&s_cfgMux);
        const RuleSet& rs = s_ruleSets[s_activeSet];
        loaded = s_cfgLoaded;
        raw = rs.rawCsv;
        daily = rs.dailyCsv;
        rawSampleMs = rs.rawSampleIntervalMs;
        dailySampleMs = rs.dailySampleIntervalMs;
        if (!loaded) { portEXIT_CRITICAL(&s_cfgMux); return; }
        const int si = findSymbolIndex(rs.symbols, rs.symbolCount, obs);
        if (si >= 0) { hasSym = true; matchedSym = rs.symbols[si]; }
        const int mi = findMatchIndex(rs.rules, rs.count, obs);
        if (mi >= 0) {
            matched = rs.rules[mi];
            hasMatch = true;
            viaRule = true;
        } else if (hasSym && matchedSym.logDaily) {
            matched.protocol = obs->protocol;
            matched.db = matchedSym.db;
            matched.addr = matchedSym.addrWord ? (matchedSym.addr * 2u) : matchedSym.addr;
            matched.addrWord = matchedSym.addrWord;
            matched.unitId = matchedSym.unitId;
            matched.area = matchedSym.area;
            snprintf(matched.label, sizeof(matched.label), "%s", matchedSym.name);
            snprintf(matched.unit, sizeof(matched.unit), "%s", matchedSym.unit);
            matched.scale = matchedSym.scale;
            matched.bias = matchedSym.bias;
            hasMatch = true;
            viaRule = false;
        }
        portEXIT_CRITICAL(&s_cfgMux);
    };
    snapshot();
    if (!loaded) { netSnifferIntegrationReloadConfig(); snapshot(); }
    out->raw_enabled = raw;
    out->daily_enabled = daily;
    out->daily_source = (daily && hasMatch) ? (viaRule ? 1u : 2u) : 0u;
    if (out->daily_source) {
        snprintf(out->label, sizeof(out->label), "%s", matched.label);
        snprintf(out->unit, sizeof(out->unit), "%s", matched.unit);
        out->scaled = netSnifferRuleScaledValue(&matched, obs);
    }
    out->raw_due = true;
    out->daily_due = true;
    const uint32_t now = (uint32_t)millis();
    portENTER_CRITICAL(&s_sampleMux);
    if (s_sampleEntries) {
        const uint32_t gen = s_sampleGen.load(std::memory_order_relaxed);
        for (uint16_t i = 0u; i < CSV_SAMPLE_SLOTS; ++i) {
            if (s_sampleEntries[i].gen != gen) continue;
            if (!csvSampleKeyEq(&s_sampleEntries[i], obs)) continue;
            const bool seenRaw = (s_sampleEntries[i].seenMask & 1u) != 0u;
            const bool seenDaily = (s_sampleEntries[i].seenMask & 2u) != 0u;
            if (raw && rawSampleMs > 0u && seenRaw) {
                const uint32_t el = (uint32_t)(now - s_sampleEntries[i].lastRawMs);
                if (el < rawSampleMs) { out->raw_due = false; out->raw_wait_ms = rawSampleMs - el; }
            }
            if (daily && hasMatch && dailySampleMs > 0u && seenDaily) {
                const uint32_t el = (uint32_t)(now - s_sampleEntries[i].lastDailyMs);
                if (el < dailySampleMs) { out->daily_due = false; out->daily_wait_ms = dailySampleMs - el; }
            }
            break;
        }
    }
    portEXIT_CRITICAL(&s_sampleMux);
#endif
}

#endif // ENABLE_NET_SNIFFER==1
