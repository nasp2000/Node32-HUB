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

static NetSnifferLineInjectFn s_rxInjectFn = nullptr;

// Double-buffered active rule set: reload writes the inactive set, then swaps
// under the spinlock; the observation path never sees a partial rule set.
struct RuleSet {
    bool rawCsv;
    bool dailyCsv;
    uint8_t count;
    NetSnifferMatchRule rules[NET_SNIFFER_MATCH_RULES_MAX];
};
static RuleSet s_ruleSets[2];
static portMUX_TYPE s_cfgMux = portMUX_INITIALIZER_UNLOCKED;
static uint8_t s_activeSet = 0u;
static bool s_cfgLoaded = false;
static SemaphoreHandle_t s_reloadMutex = nullptr;

#if ENABLE_MODBUS==1
static const char SNIFFER_RAW_HEADER[] =
    "timestamp,peer_ip,protocol,peer_port,kind,function_code,unit_id,area,db,offset,address,"
    "data_len,value,value32,quality,correlated,error_class";
static const uint32_t NET_SNIFFER_CSV_BUF_CAP = 8192u;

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
        s.activeLen = 0u; s.activeLines = 0u;
        s.active[0] = '\0';
    }
    if (s.pendingLen == 0u) { portEXIT_CRITICAL(&s_csvMux); return true; }
    s.flushing = true;
    const size_t len = s.pendingLen;
    const uint32_t lines = s.pendingLines;
    s.pending[len] = '\0';
    char* buf = s.pending;
    portEXIT_CRITICAL(&s_csvMux);

    const bool ok = raw
        ? modbusCsvAppendRowsWithHeader(String(buf), "SNIFFER", SNIFFER_RAW_HEADER)
        : modbusCsvAppendRows(String(buf), "MODBUS");

    portENTER_CRITICAL(&s_csvMux);
    s.flushing = false;
    if (ok) {
        s.pendingLen = 0u; s.pendingLines = 0u; s.pending[0] = '\0';
        s.flushedLines += lines;
    }
    s_lastFlushOk = ok;
    s_lastFlushMs = (uint32_t)millis();
    portEXIT_CRITICAL(&s_csvMux);
    return ok;
}

static void csvEnqueue(CsvStream& s, const char* line, size_t len, bool raw) {
    if (!line || len == 0u) return;
    if (!ensureStream(s)) {
        const bool ok = raw
            ? modbusCsvAppendRowsWithHeader(String(line), "SNIFFER", SNIFFER_RAW_HEADER)
            : modbusCsvAppendRows(String(line), "MODBUS");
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
    portENTER_CRITICAL(&s_csvMux);
    if (s.activeLen + len > NET_SNIFFER_CSV_BUF_CAP) {
        if (s.pendingLen == 0u) {
            char* t = s.active; s.active = s.pending; s.pending = t;
            s.pendingLen = s.activeLen; s.pendingLines = s.activeLines;
            s.activeLen = 0u; s.activeLines = 0u;
            s.active[0] = '\0';
            needFlush = true;
        }
    }
    if (s.activeLen + len <= NET_SNIFFER_CSV_BUF_CAP) {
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

static bool findMatch(const NetSnifferMatchRule* rules, uint8_t count,
                      const NetSnifferObservation* obs, NetSnifferMatchRule* out) {
    for (uint8_t i = 0u; i < count; ++i) {
        if (netSnifferRuleMatches(&rules[i], obs)) {
            if (out) *out = rules[i];
            return true;
        }
    }
    return false;
}

static void appendRawLine(const NetSnifferObservation* obs, const char* ts) {
    char ip[16];
    formatIp(obs->peerIp, ip, sizeof(ip));
    char row[384];
    const int n = snprintf(row, sizeof(row),
             "%s,%s,%u,%u,%u,%u,%u,0x%02X,%u,%lu,%u,%u,%u,%lu,%lu,%u,%u,%u\n",
             ts, ip, (unsigned)obs->protocol, (unsigned)obs->peerPort,
             (unsigned)obs->kind, (unsigned)obs->functionCode,
             (unsigned)obs->unitId, (unsigned)obs->area,
             (unsigned)obs->dbNumber, (unsigned long)obs->offset,
             (unsigned)obs->address, (unsigned)obs->dataLength,
             (unsigned)obs->value, (unsigned long)obs->value32,
             (unsigned)obs->quality, (unsigned)obs->correlated,
             (unsigned)obs->errorClass);
    if (n <= 0) return;
    size_t len = (size_t)n;
    if (len >= sizeof(row)) len = sizeof(row) - 1u;
    csvEnqueue(s_rawStream, row, len, true);
}

static void appendDailyLine(const NetSnifferObservation* obs, const char* ts,
                            const NetSnifferMatchRule& r) {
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
    csvEnqueue(s_dailyStream, row, len, false);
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

    JsonVariant sec = configManager.getSection("sniffer");
    if (sec.is<JsonObject>()) {
        dst.rawCsv = sec["raw_csv"] | false;
        dst.dailyCsv = sec["daily_csv"] | true;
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

    bool loaded, raw = false, daily = false, hasMatch = false;
    NetSnifferMatchRule matched = {};
    portENTER_CRITICAL(&s_cfgMux);
    loaded = s_cfgLoaded;
    if (loaded) {
        const RuleSet& rs = s_ruleSets[s_activeSet];
        raw = rs.rawCsv;
        daily = rs.dailyCsv;
        if (daily) hasMatch = findMatch(rs.rules, rs.count, obs, &matched);
    }
    portEXIT_CRITICAL(&s_cfgMux);
    if (!loaded) {
        netSnifferIntegrationReloadConfig();
        portENTER_CRITICAL(&s_cfgMux);
        const RuleSet& rs = s_ruleSets[s_activeSet];
        raw = s_cfgLoaded && rs.rawCsv;
        daily = s_cfgLoaded && rs.dailyCsv;
        hasMatch = daily && findMatch(rs.rules, rs.count, obs, &matched);
        portEXIT_CRITICAL(&s_cfgMux);
    }
    if (!raw && !daily) return;

    char ts[24];
    if (!formatTimestamp(ts, sizeof(ts))) return;

    if (raw) appendRawLine(obs, ts);
    if (daily && hasMatch) appendDailyLine(obs, ts, matched);
#else
    (void)obs;
#endif
}

void netSnifferCsvLoop() {
#if ENABLE_MODBUS==1
    if (!s_cfgLoaded) netSnifferIntegrationReloadConfig();
    const uint32_t now = (uint32_t)millis();
    if (s_lastScheduledFlushMs == 0u) { s_lastScheduledFlushMs = now; return; }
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
