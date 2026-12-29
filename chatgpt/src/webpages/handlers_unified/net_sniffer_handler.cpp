#include "../../feature_flags.h"
#if ENABLE_NET_SNIFFER==1
// net_sniffer_handler.cpp — read-only snapshots, runtime enable toggle and
// confirmed Reset:
//   GET  /api/net-sniffer/status
//   GET  /api/net-sniffer/values?protocol=&offset=&limit=
//   POST /api/net-sniffer/enable (enabled=1|0, persisted)
//   POST /api/net-sniffer/reset (stop, clear runtime/RX/counters, default config)
// No raw payload/credentials are ever returned.

#include "net_sniffer_handler.h"
#include "../../net_sniffer.h"
#include "../../net_sniffer_integration.h"
#include "../../net_sniffer_store.h"
#include "../../net_sniffer_s7.h"
#include "../../modbus_csv.h"
#include "../../tcp_modules.h"
#include "../../ConfigManager.h"
#include "../../web_shared_logic.h"
#include "../../psram_helpers.h"
#include <ArduinoJson.h>

extern ConfigManager configManager;
#include <stdio.h>
#include <esp_heap_caps.h>
#include <stdlib.h>

#define NET_SNIFFER_VALUES_DEFAULT_LIMIT 10u
#define NET_SNIFFER_VALUES_MAX_LIMIT     16u
#define NET_SNIFFER_VALUES_BUF_SIZE      8192u

static String netSnifferQueryParam(const String& query, const char* key) {
    size_t klen = strlen(key);
    int start = 0;
    int qlen = (int)query.length();
    while (start < qlen) {
        int amp = query.indexOf('&', start);
        if (amp < 0) amp = qlen;
        String seg = query.substring(start, amp);
        int eq = seg.indexOf('=');
        String k = (eq >= 0) ? seg.substring(0, eq) : seg;
        if (k.length() == klen && k == key) {
            return (eq >= 0) ? seg.substring(eq + 1) : String("");
        }
        start = amp + 1;
    }
    return String("");
}

static bool netSnifferParseProtocol(const String& raw, uint8_t* out) {
    String v = raw;
    v.trim();
    v.toLowerCase();
    if (v.length() == 0u || v == "0" || v == "all" || v == "any") {
        *out = 0u;
        return true;
    }
    if (v == "1" || v == "modbus" || v == "modbus_tcp" || v == "modbus-tcp") {
        *out = NET_SNIFFER_PROTO_MODBUS_TCP;
        return true;
    }
    if (v == "2" || v == "s7" || v == "s7comm") {
        *out = NET_SNIFFER_PROTO_S7COMM;
        return true;
    }
    if (v == "3" || v == "fins") {
        *out = NET_SNIFFER_PROTO_FINS;
        return true;
    }
    return false;
}

static uint32_t netSnifferParseOffset(const String& raw) {
    if (raw.length() == 0u) return 0u;
    long v = strtol(raw.c_str(), nullptr, 10);
    return (v > 0) ? (uint32_t)v : 0u;
}

static uint32_t netSnifferParseLimit(const String& raw) {
    if (raw.length() == 0u) return NET_SNIFFER_VALUES_DEFAULT_LIMIT;
    long v = strtol(raw.c_str(), nullptr, 10);
    if (v < 1) return 1u;
    if (v > (long)NET_SNIFFER_VALUES_MAX_LIMIT) return NET_SNIFFER_VALUES_MAX_LIMIT;
    return (uint32_t)v;
}

static void netSnifferFormatIp(uint32_t ip, char* out, size_t cap) {
    snprintf(out, cap, "%u.%u.%u.%u",
             (unsigned)((ip >> 24) & 0xFFu), (unsigned)((ip >> 16) & 0xFFu),
             (unsigned)((ip >> 8) & 0xFFu), (unsigned)(ip & 0xFFu));
}

void handleNetSnifferStatusGet(HttpRequest& req, HttpResponse& res) {
    (void)req;
    NetSnifferStatus st;
    netSnifferSnapshot(&st);
    const uint32_t freeHeap = (uint32_t)ESP.getFreeHeap();
    const uint32_t minHeap = (uint32_t)ESP.getMinFreeHeap();
    // PSRAM scratch (keeps the AsyncTCP task stack + internal RAM free):
    // [buf 2816][lastDaily 256][s7hex 65][s7phex 65][s7pfn 200]
    enum { SNIFF_STATUS_BUF_CAP = 4096, SNIFF_LAST_DAILY_CAP = 256,
           SNIFF_HEX_CAP = 65, SNIFF_S7PFN_CAP = 200, SNIFF_S7PNM_CAP = 320,
           SNIFF_RHEX_CAP = 129, SNIFF_UHEX_CAP = 129 };
    char* blk = (char*)heap_caps_malloc(SNIFF_STATUS_BUF_CAP + SNIFF_LAST_DAILY_CAP +
                                        SNIFF_HEX_CAP * 2 + SNIFF_S7PFN_CAP + SNIFF_S7PNM_CAP +
                                        SNIFF_RHEX_CAP + SNIFF_UHEX_CAP,
                                        MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (!blk) {
        res.code = 500;
        res.contentType = F("application/json");
        res.body = F("{\"error\":\"out of memory\"}");
        return;
    }
    char* buf = blk;
    char* lastDaily = blk + SNIFF_STATUS_BUF_CAP;
    char* s7hex = blk + SNIFF_STATUS_BUF_CAP + SNIFF_LAST_DAILY_CAP;
    char* s7phex = s7hex + SNIFF_HEX_CAP;
    char* s7pfn = s7phex + SNIFF_HEX_CAP;
    char* s7pnm = s7pfn + SNIFF_S7PFN_CAP;
    char* rhex = s7pnm + SNIFF_S7PNM_CAP;
    char* uhex = rhex + SNIFF_RHEX_CAP;
    buf[0] = '\0'; lastDaily[0] = '\0'; s7hex[0] = '\0'; s7phex[0] = '\0'; s7pfn[0] = '\0';
    rhex[0] = '\0';
    for (uint32_t i = 0u; i < st.s7p.reqSampleLen && i < 64u; ++i) {
        snprintf(rhex + i * 2u, 3u, "%02x", (unsigned)st.s7p.reqSample[i]);
    }
    uhex[0] = '\0';
    for (uint32_t i = 0u; i < st.s7p.unkSampleLen && i < 64u; ++i) {
        snprintf(uhex + i * 2u, 3u, "%02x", (unsigned)st.s7p.unkSample[i]);
    }
    s7pnm[0] = '\0';
    (void)netSnifferCsvLastDailyLine(lastDaily, SNIFF_LAST_DAILY_CAP);
    for (uint32_t i = 0u; i < st.s7diag.sampleLen && i < 32u; ++i) {
        snprintf(s7hex + i * 2u, 3u, "%02x", (unsigned)st.s7diag.sample[i]);
    }
    for (uint32_t i = 0u; i < st.s7p.sampleLen && i < 32u; ++i) {
        snprintf(s7phex + i * 2u, 3u, "%02x", (unsigned)st.s7p.sample[i]);
    }
    size_t s7pfnLen = 0u;
    size_t s7pnmLen = 0u;
    for (uint8_t i = 0u; i < st.s7p.nameCount && i < NET_SNIFFER_S7P_NAME_SLOTS; ++i) {
        int w = snprintf(s7pnm + s7pnmLen, SNIFF_S7PNM_CAP - s7pnmLen, "%s%s",
                         s7pnmLen ? "," : "", st.s7p.names[i]);
        if (w <= 0 || (size_t)w >= SNIFF_S7PNM_CAP - s7pnmLen) break;
        s7pnmLen += (size_t)w;
    }
    for (uint32_t i = 0u; i < (uint32_t)NET_SNIFFER_S7P_FN_SLOTS; ++i) {
        if (st.s7p.funcs[i] == 0u) continue;
        int w = snprintf(s7pfn + s7pfnLen, SNIFF_S7PFN_CAP - s7pfnLen, "%s%04X:%lu",
                         s7pfnLen ? "," : "",
                         (unsigned)kNetSnifferS7PFunctionCodes[i],
                         (unsigned long)st.s7p.funcs[i]);
        if (w <= 0 || (size_t)w >= SNIFF_S7PFN_CAP - s7pfnLen) break;
        s7pfnLen += (size_t)w;
    }
    int n = snprintf(
        buf, SNIFF_STATUS_BUF_CAP,
        "{\"ready\":%s,\"worker_running\":%s,\"promiscuous\":%s,"
        "\"enabled\":%s,"
        "\"parse_version\":%lu,\"queue_capacity\":%lu,"
        "\"free_heap\":%lu,\"min_free_heap\":%lu,"
        "\"csv_writes\":%lu,\"rx_injects\":%lu,"
        "\"csv_raw_lines\":%lu,\"csv_daily_lines\":%lu,"
        "\"csv_buffered\":%lu,\"csv_dropped\":%lu,"
        "\"csv_last_ok\":%s,\"csv_last_ms\":%lu,"
        "\"csv_daily_rule\":%lu,\"csv_daily_symbol\":%lu,"
        "\"csv_daily_throttled\":%lu,\"csv_daily_clock_skip\":%lu,"
        "\"csv_last_daily\":\"%s\","
        "\"capture\":{\"frames_seen\":%lu,\"frames_ipv4_tcp\":%lu,"
        "\"frames_unsupported\":%lu,\"frames_queued\":%lu,"
        "\"bytes_queued\":%lu,\"queue_drops\":%lu,\"queue_depth\":%lu},"
        "\"worker\":{\"frames_processed\":%lu,\"bytes_processed\":%lu},"
        "\"flows\":{\"active\":%lu,\"capacity\":%lu,\"created\":%lu,\"expired\":%lu,\"unknown\":%lu},"
        "\"parse_malformed\":%lu,\"parse_unsupported\":%lu,\"parse_unmatched\":%lu,"
        "\"tcp_malformed\":%lu,"
        "\"s7diag\":{\"reject\":[%lu,%lu,%lu,%lu,%lu,%lu,%lu,%lu,%lu,%lu,%lu],"
        "\"sample\":\"%s\",\"sample_len\":%lu},"
        "\"s7p\":{\"t\":%lu,\"v1\":%lu,\"v2\":%lu,\"v3\":%lu,\"oth\":%lu,"
        "\"ka\":%lu,\"cont\":%lu,\"mal\":%lu,\"rq\":%lu,\"rs\":%lu,"
        "\"nt\":%lu,\"fnunk\":%lu,\"val\":%lu,\"fn\":\"%s\",\"names\":\"%s\","
        "\"sample\":\"%s\","
        "\"sample_len\":%lu,\"rsample\":\"%s\",\"rsample_len\":%lu,\"usample\":\"%s\",\"usample_len\":%lu}}",
        st.ready ? "true" : "false",
        st.workerRunning ? "true" : "false",
        st.promiscuous ? "true" : "false",
        netSnifferIntegrationEnabled() ? "true" : "false",
        (unsigned long)st.parseVersion,
        (unsigned long)st.queueCapacity,
        (unsigned long)freeHeap,
        (unsigned long)minHeap,
        (unsigned long)modbusCsvWriteCount(),
        (unsigned long)netSnifferRxInjects(),
        (unsigned long)netSnifferCsvRawLines(),
        (unsigned long)netSnifferCsvDailyLines(),
        (unsigned long)netSnifferCsvBufferedBytes(),
        (unsigned long)netSnifferCsvDroppedLines(),
        netSnifferCsvLastOk() ? "true" : "false",
        (unsigned long)netSnifferCsvLastFlushMs(),
        (unsigned long)netSnifferCsvDailyRuleLines(),
        (unsigned long)netSnifferCsvDailySymbolLines(),
        (unsigned long)netSnifferCsvDailyThrottled(),
        (unsigned long)netSnifferCsvDailyClockSkipped(),
        lastDaily,
        (unsigned long)st.capture.framesSeen,
        (unsigned long)st.capture.framesIpv4Tcp,
        (unsigned long)st.capture.framesUnsupported,
        (unsigned long)st.capture.framesQueued,
        (unsigned long)st.capture.bytesQueued,
        (unsigned long)st.capture.queueDrops,
        (unsigned long)st.capture.queueDepth,
        (unsigned long)st.worker.framesProcessed,
        (unsigned long)st.worker.bytesProcessed,
        (unsigned long)st.flows.active,
        (unsigned long)st.flows.capacity,
        (unsigned long)st.flows.created,
        (unsigned long)st.flows.expired,
        (unsigned long)st.flows.unknown,
        (unsigned long)st.parserMalformed,
        (unsigned long)st.parserUnsupported,
        (unsigned long)st.parserUnmatched,
        (unsigned long)st.tcpMalformed,
        (unsigned long)st.s7diag.reject[0], (unsigned long)st.s7diag.reject[1],
        (unsigned long)st.s7diag.reject[2], (unsigned long)st.s7diag.reject[3],
        (unsigned long)st.s7diag.reject[4], (unsigned long)st.s7diag.reject[5],
        (unsigned long)st.s7diag.reject[6], (unsigned long)st.s7diag.reject[7],
        (unsigned long)st.s7diag.reject[8], (unsigned long)st.s7diag.reject[9],
        (unsigned long)st.s7diag.reject[10],
        s7hex, (unsigned long)st.s7diag.sampleLen,
        (unsigned long)st.s7p.total, (unsigned long)st.s7p.v1,
        (unsigned long)st.s7p.v2, (unsigned long)st.s7p.v3,
        (unsigned long)st.s7p.other, (unsigned long)st.s7p.keepalive,
        (unsigned long)st.s7p.continuation, (unsigned long)st.s7p.malformed,
        (unsigned long)st.s7p.requests, (unsigned long)st.s7p.responses,
        (unsigned long)st.s7p.notifications, (unsigned long)st.s7p.funcsUnknown,
        (unsigned long)st.s7p.values,
        s7pfn, s7pnm, s7phex, (unsigned long)st.s7p.sampleLen,
        rhex, (unsigned long)st.s7p.reqSampleLen,
        uhex, (unsigned long)st.s7p.unkSampleLen);
    if (n < 0 || (size_t)n >= SNIFF_STATUS_BUF_CAP) {
        heap_caps_free(blk);
        res.code = 500;
        res.contentType = F("application/json");
        res.body = F("{\"error\":\"status snapshot too large\"}");
        return;
    }
    res.sendJson(String(buf));
    heap_caps_free(blk);
}

void handleNetSnifferValuesGet(HttpRequest& req, HttpResponse& res) {
    uint8_t protocol = 0u;
    if (!netSnifferParseProtocol(netSnifferQueryParam(req.query, "protocol"),
                                 &protocol)) {
        res.code = 400;
        res.contentType = F("application/json");
        res.body = F("{\"error\":\"invalid protocol\"}");
        return;
    }
    uint32_t offset = netSnifferParseOffset(netSnifferQueryParam(req.query, "offset"));
    uint32_t limit = netSnifferParseLimit(netSnifferQueryParam(req.query, "limit"));
    const String cliStr = netSnifferQueryParam(req.query, "client");
    const String srvStr = netSnifferQueryParam(req.query, "server");
    const String dirStr = netSnifferQueryParam(req.query, "dir");
    uint32_t clientFilter = cliStr.length() ? netSnifferParseIpv4(cliStr.c_str()) : 0u;
    uint32_t serverFilter = srvStr.length() ? netSnifferParseIpv4(srvStr.c_str()) : 0u;
    if (cliStr.length() && clientFilter == 0u) {
        res.send(400, "application/json", F("{\"error\":\"invalid client\"}"));
        return;
    }
    if (srvStr.length() && serverFilter == 0u) {
        res.send(400, "application/json", F("{\"error\":\"invalid server\"}"));
        return;
    }
    uint8_t dirFilter = 0u;
    if (dirStr == "1" || dirStr == "req" || dirStr == "request") dirFilter = 1u;
    else if (dirStr == "2" || dirStr == "resp" || dirStr == "response") dirFilter = 2u;
    else if (dirStr.length() && dirStr != "0") {
        res.send(400, "application/json", F("{\"error\":\"invalid dir\"}"));
        return;
    }

    NetSnifferValueEntry entries[NET_SNIFFER_VALUES_MAX_LIMIT];
    uint32_t total = 0u;
    uint32_t count = netSnifferStoreRuntimeQueryFiltered(
        protocol, clientFilter, serverFilter, dirFilter, -1,
        offset, limit, entries, NET_SNIFFER_VALUES_MAX_LIMIT, &total);

    char* buf = (char*)heap_caps_malloc(NET_SNIFFER_VALUES_BUF_SIZE, MALLOC_CAP_SPIRAM);
    if (!buf) {
        res.code = 500;
        res.contentType = F("application/json");
        res.body = F("{\"error\":\"values buffer unavailable\"}");
        return;
    }
    int n = snprintf(
        buf, NET_SNIFFER_VALUES_BUF_SIZE,
        "{\"protocol\":%u,\"offset\":%lu,\"limit\":%lu,\"total\":%lu,"
        "\"count\":%lu,\"values\":[",
        (unsigned)protocol, (unsigned long)offset, (unsigned long)limit,
        (unsigned long)total, (unsigned long)count);
    if (n < 0 || (size_t)n >= NET_SNIFFER_VALUES_BUF_SIZE) {
        heap_caps_free(buf);
        res.code = 500;
        res.contentType = F("application/json");
        res.body = F("{\"error\":\"values snapshot too large\"}");
        return;
    }
    size_t pos = (size_t)n;
    bool overflow = false;
    for (uint32_t i = 0u; i < count && i < NET_SNIFFER_VALUES_MAX_LIMIT; ++i) {
        const NetSnifferValueEntry& e = entries[i];
        char ip[16];
        netSnifferFormatIp(e.key.peerIp, ip, sizeof(ip));
        char symName[32] = "";
        char symUnit[12] = "";
        double symVal = 0.0;
        const bool hasSym = netSnifferResolveSymbol(
            e.key.protocol, e.key.peerIp, e.key.unitId, e.key.area,
            e.key.dbNumber, e.key.offset, e.key.address, e.value, e.value32,
            e.dataLength, symName, sizeof(symName), symUnit, sizeof(symUnit),
            &symVal);
        char cip[16];
        netSnifferFormatIp(e.key.clientIp, cip, sizeof(cip));
        char cName[32] = "";
        char sName[32] = "";
        uint8_t cRole = 0u, sRole = 0u;
        (void)netSnifferEndpointLookup(e.key.clientIp, cName, sizeof(cName), &cRole);
        (void)netSnifferEndpointLookup(e.key.peerIp, sName, sizeof(sName), &sRole);
        char symTail[640] = "";
        if (hasSym) {
            snprintf(symTail, sizeof(symTail), ",\"sym\":\"%s\",\"su\":\"%s\",\"sv\":%.4g",
                     symName, symUnit, symVal);
        }
        const size_t symTailLen = strlen(symTail);
        snprintf(symTail + symTailLen, sizeof(symTail) - symTailLen,
                 ",\"ci\":\"%s\",\"cp\":%u,\"dir\":%u,\"cn\":\"%s\",\"sn\":\"%s\","
                 "\"cr\":\"%s\",\"sr\":\"%s\"",
                 cip, (unsigned)e.key.clientPort, (unsigned)e.key.direction,
                 cName, sName, netSnifferRoleTag(cRole), netSnifferRoleTag(sRole));
        NetSnifferObservation cobs = {};
        cobs.peerIp = e.key.peerIp; cobs.ms = e.lastMs;
        cobs.offset = e.key.offset; cobs.value32 = e.value32;
        cobs.peerPort = e.key.peerPort; cobs.address = e.key.address;
        cobs.value = e.value; cobs.dbNumber = e.key.dbNumber;
        cobs.dataLength = e.dataLength; cobs.protocol = e.key.protocol;
        cobs.quality = e.quality; cobs.unitId = e.key.unitId;
        cobs.functionCode = e.key.functionCode; cobs.kind = e.key.kind;
        cobs.exceptionCode = e.exceptionCode; cobs.errorClass = e.errorClass;
        cobs.area = e.key.area; cobs.clientIp = e.key.clientIp;
        cobs.clientPort = e.key.clientPort; cobs.direction = e.key.direction;
        NetSnifferCsvClass cls;
        netSnifferIntegrationClassify(&cobs, &cls);
        size_t stLen = strlen(symTail);
        int cw = snprintf(symTail + stLen, sizeof(symTail) - stLen,
                 ",\"re\":%u,\"ds\":%u,\"rdy\":%u,\"ddy\":%u,\"rwt\":%lu,\"dwt\":%lu",
                 cls.raw_enabled ? 1u : 0u, (unsigned)cls.daily_source,
                 cls.raw_due ? 1u : 0u, cls.daily_due ? 1u : 0u,
                 (unsigned long)cls.raw_wait_ms, (unsigned long)cls.daily_wait_ms);
        if (cw >= 0 && (size_t)cw < sizeof(symTail) - stLen) {
            stLen += (size_t)cw;
            if (cls.daily_source) {
                snprintf(symTail + stLen, sizeof(symTail) - stLen,
                         ",\"dly\":\"%s\",\"du\":\"%s\",\"dsv\":%.4g",
                         cls.label, cls.unit, cls.scaled);
            }
        }
        int w = snprintf(
            buf + pos, NET_SNIFFER_VALUES_BUF_SIZE - pos,
            "%s{\"p\":%u,\"k\":%u,\"ip\":\"%s\",\"pp\":%u,\"u\":%u,\"f\":%u,"
            "\"a\":%u,\"db\":%u,\"o\":%lu,\"ad\":%u,\"v\":%u,\"v32\":%lu,"
            "\"dl\":%u,\"q\":%u,\"c\":%lu,\"t0\":%lu,\"t1\":%lu,\"e\":%u,\"ec\":%u%s}",
            (i == 0u) ? "" : ",",
            (unsigned)e.key.protocol, (unsigned)e.key.kind, ip,
            (unsigned)e.key.peerPort, (unsigned)e.key.unitId,
            (unsigned)e.key.functionCode, (unsigned)e.key.area,
            (unsigned)e.key.dbNumber, (unsigned long)e.key.offset,
            (unsigned)e.key.address, (unsigned)e.value,
            (unsigned long)e.value32, (unsigned)e.dataLength,
            (unsigned)e.quality, (unsigned long)e.count,
            (unsigned long)e.firstMs, (unsigned long)e.lastMs,
            (unsigned)e.exceptionCode, (unsigned)e.errorClass, symTail);
        if (w < 0 || (size_t)w >= NET_SNIFFER_VALUES_BUF_SIZE - pos) {
            overflow = true;
            break;
        }
        pos += (size_t)w;
    }
    if (!overflow) {
        int tail = snprintf(buf + pos, NET_SNIFFER_VALUES_BUF_SIZE - pos, "]}");
        if (tail < 0 || (size_t)tail >= NET_SNIFFER_VALUES_BUF_SIZE - pos) overflow = true;
        else pos += (size_t)tail;
    }
    if (overflow) {
        heap_caps_free(buf);
        res.code = 500;
        res.contentType = F("application/json");
        res.body = F("{\"error\":\"values snapshot too large\"}");
        return;
    }
    res.sendJson(String(buf));
    heap_caps_free(buf);
}

void handleNetSnifferConfigGet(HttpRequest& req, HttpResponse& res) {
    (void)req;
    SpiRamJsonDocument doc(32768);
    JsonVariant sec = configManager.getSection("sniffer");
    doc["enabled"] = (sec.is<JsonObject>()) ? (sec["enabled"] | true) : true;
    doc["raw_csv"] = (sec.is<JsonObject>()) ? (sec["raw_csv"] | false) : false;
    doc["daily_csv"] = (sec.is<JsonObject>()) ? (sec["daily_csv"] | true) : true;
    doc["auto_rule_new_symbols"] = (sec.is<JsonObject>()) ? (sec["auto_rule_new_symbols"] | false) : false;
    if (sec.is<JsonObject>()) {
        const uint32_t legacyInterval = (uint32_t)(sec["sample_interval_s"] | 0u);
        JsonVariant rawV = sec["raw_sample_interval_s"];
        JsonVariant dailyV = sec["daily_sample_interval_s"];
        doc["raw_sample_interval_s"] = rawV.isNull() ? legacyInterval : (uint32_t)(rawV | 0u);
        doc["daily_sample_interval_s"] = dailyV.isNull() ? legacyInterval : (uint32_t)(dailyV | 0u);
    } else {
        doc["raw_sample_interval_s"] = 0u;
        doc["daily_sample_interval_s"] = 0u;
    }
    JsonArray rules = doc.createNestedArray("rules");
    if (sec.is<JsonObject>() && sec["rules"].is<JsonArray>()) {
        for (JsonVariant rv : sec["rules"].as<JsonArray>()) {
            JsonObject r = rv.as<JsonObject>();
            if (r.isNull()) continue;
            JsonObject out = rules.createNestedObject();
            out["protocol"] = (uint8_t)(r["protocol"] | 0);
            out["db"] = (uint16_t)(r["db"] | 0);
            out["addr"] = (uint32_t)(r["addr"] | 0);
            const char* peer = (const char*)(r["peer"] | "");
            out["peer"] = peer ? peer : "";
            out["unit_id"] = (uint8_t)(r["unit_id"] | 0);
            out["area"] = (uint8_t)(r["area"] | 0);
            out["addr_word"] = (r["addr_word"] | false);
            out["symbol"] = (const char*)(r["symbol"] | "");
            out["direction"] = (uint8_t)(r["direction"] | 0);
            out["label"] = (const char*)(r["label"] | "");
            out["unit"] = (const char*)(r["unit"] | "");
            out["scale"] = (float)(r["scale"] | 1.0);
            out["bias"] = (float)(r["bias"] | 0.0);
        }
    }
    JsonArray symbols = doc.createNestedArray("symbols");
    if (sec.is<JsonObject>() && sec["symbols"].is<JsonArray>()) {
        for (JsonVariant ov : sec["symbols"].as<JsonArray>()) {
            JsonObject o = ov.as<JsonObject>();
            if (o.isNull()) continue;
            JsonObject so = symbols.createNestedObject();
            so["protocol"] = (uint8_t)(o["protocol"] | 0);
            so["db"] = (uint16_t)(o["db"] | 0);
            so["addr"] = (uint32_t)(o["addr"] | 0);
            so["addr_word"] = (o["addr_word"] | false);
            so["unit_id"] = (uint8_t)(o["unit_id"] | 0);
            so["area"] = (uint8_t)(o["area"] | 0);
            so["type"] = (uint8_t)(o["type"] | 0);
            so["log_daily"] = (o["log_daily"] | false);
            so["name"] = (const char*)(o["name"] | "");
            so["unit"] = (const char*)(o["unit"] | "");
            so["comment"] = (const char*)(o["comment"] | "");
            so["scale"] = (float)(o["scale"] | 1.0);
            so["bias"] = (float)(o["bias"] | 0.0);
        }
    }
    JsonArray endpoints = doc.createNestedArray("endpoints");
    if (sec.is<JsonObject>() && sec["endpoints"].is<JsonArray>()) {
        for (JsonVariant ev : sec["endpoints"].as<JsonArray>()) {
            JsonObject o = ev.as<JsonObject>();
            if (o.isNull()) continue;
            JsonObject eo = endpoints.createNestedObject();
            char ip[16]; netSnifferFormatIp((uint32_t)(o["ip"] | 0u), ip, sizeof(ip));
            eo["ip"] = ip;
            eo["role"] = (uint8_t)(o["role"] | 0);
            eo["name"] = (const char*)(o["name"] | "");
            eo["mac"] = (const char*)(o["mac"] | "");
        }
    }
    String out;
    serializeJson(doc, out);
    res.sendJson(out);
}

void handleNetSnifferConfigPost(HttpRequest& req, HttpResponse& res) {
    SpiRamJsonDocument in(65536);
    const char* jbody = req.rawBody ? req.rawBody : req.body.c_str();
    const size_t jlen = req.rawBody ? req.rawBodyLen : req.body.length();
    const DeserializationError jerr = (jlen == 0u) ? DeserializationError::EmptyInput
                                                   : deserializeJson(in, jbody, jlen);
    if (jerr != DeserializationError::Ok || !in.is<JsonObject>()) {
        res.send(400, "application/json", F("{\"success\":false,\"error\":\"invalid json\"}"));
        return;
    }
    const JsonVariant cur = configManager.getSection("sniffer");
    const bool curEnabled = cur.is<JsonObject>() ? (bool)(cur["enabled"] | true) : true;
    const bool curAutoRule = cur.is<JsonObject>() ? (bool)(cur["auto_rule_new_symbols"] | false) : false;
    const bool newEnabled = in.containsKey("enabled") ? (bool)(in["enabled"] | curEnabled) : curEnabled;
    SpiRamJsonDocument out(65536);
    JsonObject sec = out.createNestedObject("sniffer");
    sec["enabled"] = newEnabled;
    // CSV-logging options are kept unless the caller sends them: a rules-only
    // POST (sniffer rules/symbols sync) must never reset raw_csv / daily_csv /
    // sample intervals that the user saved on the CSV Logging tab.
    const bool curRawCsv = cur.is<JsonObject>() ? (bool)(cur["raw_csv"] | false) : false;
    const bool curDailyCsv = cur.is<JsonObject>() ? (bool)(cur["daily_csv"] | true) : true;
    const uint32_t curRawS = cur.is<JsonObject>() ? (uint32_t)(cur["raw_sample_interval_s"] | 0) : 0u;
    const uint32_t curDailyS = cur.is<JsonObject>() ? (uint32_t)(cur["daily_sample_interval_s"] | 0) : 0u;
    sec["raw_csv"] = in.containsKey("raw_csv") ? (bool)(in["raw_csv"] | curRawCsv) : curRawCsv;
    sec["daily_csv"] = in.containsKey("daily_csv") ? (bool)(in["daily_csv"] | curDailyCsv) : curDailyCsv;
    const bool hasLegacySample = in.containsKey("sample_interval_s");
    const uint32_t legacySampleS = (uint32_t)(in["sample_interval_s"] | 0);
    JsonVariant rawInV = in["raw_sample_interval_s"];
    JsonVariant dailyInV = in["daily_sample_interval_s"];
    uint32_t rawSampleS = rawInV.isNull() ? (hasLegacySample ? legacySampleS : curRawS)
                                          : (uint32_t)(rawInV | 0);
    uint32_t dailySampleS = dailyInV.isNull() ? (hasLegacySample ? legacySampleS : curDailyS)
                                              : (uint32_t)(dailyInV | 0);
    if (rawSampleS > 86400u) rawSampleS = 86400u;
    if (dailySampleS > 86400u) dailySampleS = 86400u;
    sec["raw_sample_interval_s"] = rawSampleS;
    sec["daily_sample_interval_s"] = dailySampleS;
    sec["auto_rule_new_symbols"] = in["auto_rule_new_symbols"] | curAutoRule;
    JsonArray rules = sec.createNestedArray("rules");
    if (in["rules"].is<JsonArray>()) {
        uint8_t count = 0u;
        for (JsonVariant rv : in["rules"].as<JsonArray>()) {
            if (count >= NET_SNIFFER_MATCH_RULES_MAX) {
                res.send(400, "application/json", F("{\"success\":false,\"error\":\"too many rules\"}"));
                return;
            }
            JsonObject r = rv.as<JsonObject>();
            if (r.isNull()) {
                res.send(400, "application/json", F("{\"success\":false,\"error\":\"invalid rule\"}"));
                return;
            }
            const uint8_t proto = (uint8_t)(r["protocol"] | 0);
            if (proto != NET_SNIFFER_PROTO_MODBUS_TCP && proto != NET_SNIFFER_PROTO_S7COMM) {
                res.send(400, "application/json", F("{\"success\":false,\"error\":\"invalid protocol\"}"));
                return;
            }
            const char* label = r["label"] | "";
            if (!label[0]) {
                res.send(400, "application/json", F("{\"success\":false,\"error\":\"missing label\"}"));
                return;
            }
            char safeLabel[24];
            char safeUnit[12];
            snprintf(safeLabel, sizeof(safeLabel), "%s", label);
            for (char* p = safeLabel; *p; ++p) {
                if (*p == ',' || *p == '\r' || *p == '\n' || *p == '"' || *p == '\\') *p = ' ';
            }
            snprintf(safeUnit, sizeof(safeUnit), "%s", (const char*)(r["unit"] | ""));
            for (char* p = safeUnit; *p; ++p) {
                if (*p == ',' || *p == '\r' || *p == '\n' || *p == '"' || *p == '\\') *p = ' ';
            }
            const char* peerText = (const char*)(r["peer"] | "");
            if (peerText && peerText[0] && netSnifferParseIpv4(peerText) == 0u) {
                res.send(400, "application/json", F("{\"success\":false,\"error\":\"invalid peer\"}"));
                return;
            }
            const uint16_t unitId = (uint16_t)(r["unit_id"] | 0);
            if (unitId > 255u) {
                res.send(400, "application/json", F("{\"success\":false,\"error\":\"invalid unit\"}"));
                return;
            }
            const uint16_t area = (uint16_t)(r["area"] | 0);
            if (!(area == 0u || area == 0x81u || area == 0x82u || area == 0x83u || area == 0x84u)) {
                res.send(400, "application/json", F("{\"success\":false,\"error\":\"invalid area\"}"));
                return;
            }
            const bool addrWord = (r["addr_word"] | false);
            const bool isModbus = (proto == NET_SNIFFER_PROTO_MODBUS_TCP);
            const char* ruleSymRaw = (const char*)(r["symbol"] | "");
            char safeSym[32];
            snprintf(safeSym, sizeof(safeSym), "%s", ruleSymRaw ? ruleSymRaw : "");
            for (char* q = safeSym; *q; ++q) if (*q == ',' || *q == '"' || *q == '\\' || *q == '\r' || *q == '\n') *q = ' ';
            const uint8_t dirVal = (uint8_t)(r["direction"] | 0);
            if (dirVal > 2u) {
                res.send(400, "application/json", F("{\"success\":false,\"error\":\"invalid direction\"}"));
                return;
            }
            JsonObject rule = rules.createNestedObject();
            rule["protocol"] = proto;
            rule["db"] = isModbus ? 0 : (uint16_t)(r["db"] | 0);
            rule["addr"] = (uint32_t)(r["addr"] | 0);
            rule["peer"] = (peerText && peerText[0]) ? peerText : "";
            rule["unit_id"] = (uint8_t)unitId;
            rule["area"] = isModbus ? 0 : (uint8_t)area;
            rule["addr_word"] = isModbus ? false : addrWord;
            rule["symbol"] = safeSym;
            rule["direction"] = dirVal;
            rule["label"] = safeLabel;
            rule["unit"] = safeUnit;
            rule["scale"] = (float)(r["scale"] | 1.0);
            rule["bias"] = (float)(r["bias"] | 0.0);
            count++;
        }
    }
    JsonArray outSymbols = sec.createNestedArray("symbols");
    if (in["symbols"].is<JsonArray>()) {
        uint8_t symCount = 0u;
        for (JsonVariant sv : in["symbols"].as<JsonArray>()) {
            if (symCount >= NET_SNIFFER_SYMBOLS_MAX) {
                res.send(400, "application/json", F("{\"success\":false,\"error\":\"too many symbols\"}"));
                return;
            }
            JsonObject o = sv.as<JsonObject>();
            if (o.isNull()) {
                res.send(400, "application/json", F("{\"success\":false,\"error\":\"invalid symbol\"}"));
                return;
            }
            const uint8_t sp = (uint8_t)(o["protocol"] | 0);
            if (sp != NET_SNIFFER_PROTO_MODBUS_TCP && sp != NET_SNIFFER_PROTO_S7COMM &&
                sp != NET_SNIFFER_PROTO_FINS) {
                res.send(400, "application/json", F("{\"success\":false,\"error\":\"invalid symbol protocol\"}"));
                return;
            }
            const char* rawName = o["name"] | "";
            if (!rawName[0]) {
                res.send(400, "application/json", F("{\"success\":false,\"error\":\"missing symbol name\"}"));
                return;
            }
            const uint8_t stype = (uint8_t)(o["type"] | 0);
            if (stype > NET_SNIFFER_SYM_FLOAT32) {
                res.send(400, "application/json", F("{\"success\":false,\"error\":\"invalid symbol type\"}"));
                return;
            }
            char sName[32], sUnit[12], sComment[48];
            snprintf(sName, sizeof(sName), "%s", rawName);
            for (char* p = sName; *p; ++p) if (*p == ',' || *p == '"' || *p == '\\' || *p == '\r' || *p == '\n') *p = ' ';
            snprintf(sUnit, sizeof(sUnit), "%s", (const char*)(o["unit"] | ""));
            for (char* p = sUnit; *p; ++p) if (*p == ',' || *p == '"' || *p == '\\' || *p == '\r' || *p == '\n') *p = ' ';
            snprintf(sComment, sizeof(sComment), "%s", (const char*)(o["comment"] | ""));
            for (char* p = sComment; *p; ++p) if (*p == ',' || *p == '"' || *p == '\\' || *p == '\r' || *p == '\n') *p = ' ';
            const bool isModbus = (sp == NET_SNIFFER_PROTO_MODBUS_TCP);
            const bool isS7 = (sp == NET_SNIFFER_PROTO_S7COMM);
            JsonObject so = outSymbols.createNestedObject();
            so["protocol"] = sp;
            so["db"] = isModbus ? 0 : (uint16_t)(o["db"] | 0);
            so["addr"] = (uint32_t)(o["addr"] | 0);
            so["addr_word"] = isModbus ? false : (bool)(o["addr_word"] | false);
            so["unit_id"] = isModbus ? (uint8_t)(o["unit_id"] | 0) : 0;
            so["area"] = isModbus ? 0 : (uint8_t)(o["area"] | 0);
            so["type"] = stype;
            so["log_daily"] = (o["log_daily"] | false);
            so["name"] = sName;
            so["unit"] = sUnit;
            so["comment"] = sComment;
            so["scale"] = (float)(o["scale"] | 1.0);
            so["bias"] = (float)(o["bias"] | 0.0);
            symCount++;
        }
    }
    JsonArray outEndpoints = sec.createNestedArray("endpoints");
    if (in["endpoints"].is<JsonArray>()) {
        uint8_t epCount = 0u;
        for (JsonVariant ev : in["endpoints"].as<JsonArray>()) {
            if (epCount >= NET_SNIFFER_ENDPOINTS_MAX) {
                res.send(400, "application/json", F("{\"success\":false,\"error\":\"too many endpoints\"}"));
                return;
            }
            JsonObject o = ev.as<JsonObject>();
            if (o.isNull()) {
                res.send(400, "application/json", F("{\"success\":false,\"error\":\"invalid endpoint\"}"));
                return;
            }
            const uint32_t ip = netSnifferParseIpv4((const char*)(o["ip"] | ""));
            if (ip == 0u) {
                res.send(400, "application/json", F("{\"success\":false,\"error\":\"invalid endpoint ip\"}"));
                return;
            }
            char eName[32], eMac[18];
            snprintf(eName, sizeof(eName), "%s", (const char*)(o["name"] | ""));
            for (char* q = eName; *q; ++q) if (*q == ',' || *q == '"' || *q == '\\' || *q == '\r' || *q == '\n') *q = ' ';
            snprintf(eMac, sizeof(eMac), "%s", (const char*)(o["mac"] | ""));
            for (char* q = eMac; *q; ++q) if (*q == ',' || *q == '"' || *q == '\\' || *q == '\r' || *q == '\n') *q = ' ';
            const uint8_t role = (uint8_t)(o["role"] | 0);
            if (role > NET_SNIFFER_ROLE_OTHER) {
                res.send(400, "application/json", F("{\"success\":false,\"error\":\"invalid endpoint role\"}"));
                return;
            }
            JsonObject eo = outEndpoints.createNestedObject();
            eo["ip"] = ip;
            eo["role"] = role;
            eo["name"] = eName;
            eo["mac"] = eMac;
            epCount++;
        }
    }
    String json;
    serializeJson(out, json);
    if (json.length() > 16384u) {
        res.send(400, "application/json", F("{\"success\":false,\"error\":\"config too large\"}"));
        return;
    }
    if (!configManager.replaceSnifferSectionJson(json)) {
        res.send(500, "application/json", F("{\"success\":false,\"error\":\"config parse failed\"}"));
        return;
    }
    if (!configManager.saveSection("sniffer")) {
        res.send(500, "application/json", F("{\"success\":false,\"error\":\"save failed\"}"));
        return;
    }
    (void)netSnifferCsvFlushNow();
    netSnifferIntegrationReloadConfig();
#if TCP_MODULES_ACTIVE_BUILD
    if (newEnabled) {
        // Sniffer joins the Node32-TCP exclusive registry: deactivates PLC polling.
        (void)tcpModulesActivate(TCP_MOD_SNIFFER);
    } else {
        if (netSnifferIsReady()) (void)netSnifferSetEnabled(false);
        if (tcpModulesActive() == TCP_MOD_SNIFFER) tcpModulesDeactivate();
        (void)netSnifferCsvFlushNow();
    }
#else
    if (newEnabled != netSnifferIsReady()) {
        (void)netSnifferSetEnabled(newEnabled);
        if (!newEnabled) (void)netSnifferCsvFlushNow();
    }
#endif
    res.sendJson(F("{\"success\":true}"));
}

void handleNetSnifferHitsGet(HttpRequest& req, HttpResponse& res) {
    (void)req;
    uint32_t hits[NET_SNIFFER_MATCH_RULES_MAX] = {};
    const uint8_t n = netSnifferRuleHits(hits, NET_SNIFFER_MATCH_RULES_MAX);
    char buf[512];
    int pos = snprintf(buf, sizeof(buf), "{\"count\":%u,\"hits\":[", (unsigned)n);
    for (uint8_t i = 0u; i < n && pos > 0 && (size_t)pos + 20u < sizeof(buf); ++i) {
        pos += snprintf(buf + pos, sizeof(buf) - (size_t)pos, "%s%lu",
                        i ? "," : "", (unsigned long)hits[i]);
    }
    snprintf(buf + pos, sizeof(buf) - (size_t)pos, "]}");
    res.sendJson(String(buf));
}

void handleNetSnifferFlowsGet(HttpRequest& req, HttpResponse& res) {
    (void)req;
    NetSnifferFlowInfo flows[NET_SNIFFER_FLOW_SNAPSHOT_MAX];
    const uint8_t n = netSnifferFlowsSnapshot(flows, NET_SNIFFER_FLOW_SNAPSHOT_MAX);
    char buf[5000];
    int pos = snprintf(buf, sizeof(buf), "{\"count\":%u,\"flows\":[", (unsigned)n);
    if (pos < 0 || (size_t)pos >= sizeof(buf)) {
        res.send(500, "application/json", F("{\"error\":\"flows snapshot too large\"}"));
        return;
    }
    bool overflow = false;
    for (uint8_t i = 0u; i < n; ++i) {
        const NetSnifferFlowInfo& f = flows[i];
        char cip[16], sip[16];
        netSnifferFormatIp(f.clientIp, cip, sizeof(cip));
        netSnifferFormatIp(f.serverIp, sip, sizeof(sip));
        char cn[32] = "", sn[32] = "";
        uint8_t cr = 0u, sr = 0u;
        (void)netSnifferEndpointLookup(f.clientIp, cn, sizeof(cn), &cr);
        (void)netSnifferEndpointLookup(f.serverIp, sn, sizeof(sn), &sr);
        int w = snprintf(buf + pos, sizeof(buf) - (size_t)pos,
            "%s{\"ci\":\"%s\",\"cp\":%u,\"si\":\"%s\",\"sp\":%u,\"p\":%u,\"g\":%u,"
            "\"fr\":%lu,\"by\":%lu,\"rq\":%lu,\"rs\":%lu,\"f0\":%lu,\"l1\":%lu,"
            "\"cn\":\"%s\",\"sn\":\"%s\",\"cr\":\"%s\",\"sr\":\"%s\"}",
            i ? "," : "", cip, (unsigned)f.clientPort, sip, (unsigned)f.serverPort,
            (unsigned)f.protocol, (unsigned)f.guess, (unsigned long)f.frames, (unsigned long)f.bytes,
            (unsigned long)f.requestFrames, (unsigned long)f.responseFrames,
            (unsigned long)f.firstMs, (unsigned long)f.lastMs,
            cn, sn, netSnifferRoleTag(cr), netSnifferRoleTag(sr));
        if (w < 0 || (size_t)w >= sizeof(buf) - (size_t)pos) { overflow = true; break; }
        pos += w;
    }
    if (!overflow) {
        int tail = snprintf(buf + pos, sizeof(buf) - (size_t)pos, "]}");
        if (tail < 0 || (size_t)tail >= sizeof(buf) - (size_t)pos) overflow = true;
        else pos += tail;
    }
    if (overflow) {
        res.send(500, "application/json", F("{\"error\":\"flows snapshot too large\"}"));
        return;
    }
    res.sendJson(String(buf));
}

void handleNetSnifferLearnGet(HttpRequest& req, HttpResponse& res) {
    (void)req;
    SpiRamJsonDocument doc(16384);
    JsonArray arr = doc.createNestedArray("symbols");
    JsonVariant mb = configManager.getSection("modbus");
    uint8_t count = 0u;
    auto mapType = [](uint8_t t) -> uint8_t {
        switch (t) {
            case 0: return NET_SNIFFER_SYM_UINT16;
            case 1: return NET_SNIFFER_SYM_INT16;
            case 2: return NET_SNIFFER_SYM_UINT32;
            case 3: return NET_SNIFFER_SYM_INT32;
            case 4: return NET_SNIFFER_SYM_FLOAT32;
            case 5: return NET_SNIFFER_SYM_BOOL;
            default: return NET_SNIFFER_SYM_UNKNOWN;
        }
    };
    if (mb.is<JsonObject>() && mb["devices"].is<JsonArray>()) {
        for (JsonVariant dv : mb["devices"].as<JsonArray>()) {
            if (count >= NET_SNIFFER_SYMBOLS_MAX) break;
            JsonObject dev = dv.as<JsonObject>();
            if (dev.isNull()) continue;
            if (!(dev["enabled"] | false)) continue;
            const uint8_t devProto = (uint8_t)(dev["protocol"] | 0);
            const uint8_t proto = (devProto == 0) ? NET_SNIFFER_PROTO_MODBUS_TCP
                                : (devProto == 1) ? NET_SNIFFER_PROTO_S7COMM
                                : NET_SNIFFER_PROTO_FINS;
            if (!dev["regs"].is<JsonArray>()) continue;
            const char* devName = (const char*)(dev["name"] | "dev");
            const uint16_t s7Db = (uint16_t)(dev["s7Db"] | 1u);
            const uint8_t s7Area = (uint8_t)(dev["s7Area"] | 0x84u);
            const uint8_t unitId = (uint8_t)(dev["slaveId"] | 1u);
            const uint16_t omArea = (uint16_t)(dev["omronArea"] | 0x82u);
            for (JsonVariant rv : dev["regs"].as<JsonArray>()) {
                if (count >= NET_SNIFFER_SYMBOLS_MAX) break;
                JsonObject r = rv.as<JsonObject>();
                if (r.isNull()) continue;
                char sName[32], sUnit[12];
                snprintf(sName, sizeof(sName), "%s.%s", devName, (const char*)(r["label"] | "reg"));
                for (char* q = sName; *q; ++q) if (*q == ',' || *q == '"' || *q == '\\' || *q == '\r' || *q == '\n') *q = ' ';
                snprintf(sUnit, sizeof(sUnit), "%s", (const char*)(r["unit"] | ""));
                for (char* q = sUnit; *q; ++q) if (*q == ',' || *q == '"' || *q == '\\' || *q == '\r' || *q == '\n') *q = ' ';
                JsonObject so = arr.createNestedObject();
                so["protocol"] = proto;
                so["db"] = (proto == NET_SNIFFER_PROTO_S7COMM) ? s7Db : 0;
                so["addr"] = (uint32_t)(r["addr"] | 0u);
                so["addr_word"] = (proto == NET_SNIFFER_PROTO_S7COMM);
                so["unit_id"] = (proto == NET_SNIFFER_PROTO_MODBUS_TCP) ? unitId : 0;
                so["area"] = (proto == NET_SNIFFER_PROTO_S7COMM) ? s7Area
                           : (proto == NET_SNIFFER_PROTO_FINS) ? (uint8_t)omArea : 0;
                so["type"] = mapType((uint8_t)(r["type"] | 0u));
                so["name"] = sName;
                so["unit"] = sUnit;
                so["comment"] = "";
                so["log_daily"] = false;
                so["scale"] = (float)(r["scale"] | 1.0f);
                so["bias"] = (float)(r["offset"] | 0.0f);
                count++;
            }
        }
    }
    String out;
    serializeJson(doc, out);
    res.sendJson(out);
}


void handleNetSnifferResetPost(HttpRequest& req, HttpResponse& res) {
    (void)req;
    (void)netSnifferCsvFlushNow();
#if TCP_MODULES_ACTIVE_BUILD
    if (tcpModulesActive() == TCP_MOD_SNIFFER) tcpModulesDeactivate();
    else if (netSnifferIsReady()) (void)netSnifferSetEnabled(false);
#else
    if (netSnifferIsReady()) (void)netSnifferSetEnabled(false);
#endif
    netSnifferReset();
    String cleared;
    (void)sharedWebClearReceivedBuffer(cleared);
    netSnifferCsvResetState();
    const String defaults = F("{\"sniffer\":{\"enabled\":false,\"raw_csv\":false,\"daily_csv\":true,"
                             "\"raw_sample_interval_s\":0,\"daily_sample_interval_s\":0,\"auto_rule_new_symbols\":false,\"rules\":[],\"symbols\":[],\"endpoints\":[]}}");
    const bool saved = configManager.replaceSnifferSectionJson(defaults) && configManager.saveSection("sniffer");
    netSnifferIntegrationReloadConfig();
    if (!saved) {
        res.send(500, "application/json", F("{\"success\":false,\"error\":\"reset save failed\"}"));
        return;
    }
    res.sendJson(F("{\"success\":true}"));
}

void handleNetSnifferEnablePost(HttpRequest& req, HttpResponse& res) {
    String src = req.body.length() ? req.body : req.query;
    String v = netSnifferQueryParam(src, "enabled");
    bool enable = false;
    if (v == "1" || v == "true" || v == "on") {
        enable = true;
    } else if (v == "0" || v == "false" || v == "off") {
        enable = false;
    } else {
        res.send(400, "application/json", F("{\"error\":\"invalid enabled\"}"));
        return;
    }
    JsonVariant sec = configManager.getSection("sniffer");
    if (sec.is<JsonObject>()) sec["enabled"] = enable;
    const bool saved = configManager.saveSection("sniffer");
#if TCP_MODULES_ACTIVE_BUILD
    bool ok = true;
    if (enable) {
        ok = tcpModulesActivate(TCP_MOD_SNIFFER);
    } else {
        (void)netSnifferCsvFlushNow();
        ok = netSnifferSetEnabled(false);
        (void)netSnifferCsvFlushNow();
        if (tcpModulesActive() == TCP_MOD_SNIFFER) tcpModulesDeactivate();
    }
#else
    if (!enable) (void)netSnifferCsvFlushNow();
    bool ok = netSnifferSetEnabled(enable);
    if (!enable) (void)netSnifferCsvFlushNow();
#endif
    netSnifferIntegrationReloadConfig();
    bool now = netSnifferIsReady();
    char buf[96];
    snprintf(buf, sizeof(buf), "{\"success\":%s,\"enabled\":%s}",
             (ok && saved && now == enable) ? "true" : "false", now ? "true" : "false");
    res.sendJson(String(buf));
}
#endif // ENABLE_NET_SNIFFER==1
