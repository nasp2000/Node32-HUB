#include "feature_flags.h"
#if ENABLE_NET_SNIFFER==1

#include "net_sniffer_integration.h"
#include "net_sniffer_match.h"
#include "net_sniffer.h"
#include <stdio.h>
#include <string.h>

#if ENABLE_MODBUS==1
#include <Arduino.h>
#include <ArduinoJson.h>
#include <time.h>
#include "ConfigManager.h"
#include "modbus_csv.h"
#include "modbus_core.h"   // MB_TYPE_* for csv type naming
#include "sd_layout.h"
extern ConfigManager configManager;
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

#if ENABLE_MODBUS==1
static void copyCsvField(char* out, size_t cap, const char* in) {
    size_t n = 0u;
    if (!out || cap == 0u) return;
    if (in) {
        for (; *in && n + 1u < cap; ++in) {
            char c = *in;
            if (c == ',' || c == '\r' || c == '\n') c = ' ';
            out[n++] = c;
        }
    }
    out[n] = '\0';
}

#endif

static NetSnifferLineInjectFn s_rxInjectFn = nullptr;

#if ENABLE_MODBUS==1
static const char SNIFFER_RAW_HEADER[] =
    "timestamp,protocol,peer_ip,peer_port,kind,function_code,unit_id,area,db,offset,address,"
    "data_len,value,value32,quality,correlated,error_class";
static bool s_rawCsv = false;
static bool s_dailyCsv = true;
static volatile bool s_cfgLoaded = false;
static NetSnifferMatchRule s_rules[NET_SNIFFER_MATCH_RULES_MAX];
static uint8_t s_ruleCount = 0u;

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

static void appendRawCsv(const NetSnifferObservation* obs, const char* ts) {
    char ip[16];
    formatIp(obs->peerIp, ip, sizeof(ip));
    char row[384];
    snprintf(row, sizeof(row),
             "%s,%u,%s,%u,%u,%u,%u,0x%02X,%u,%lu,%u,%u,%u,%lu,%u,%u,%u\n",
             ts, (unsigned)obs->protocol, ip, (unsigned)obs->peerPort,
             (unsigned)obs->kind, (unsigned)obs->functionCode,
             (unsigned)obs->unitId, (unsigned)obs->area,
             (unsigned)obs->dbNumber, (unsigned long)obs->offset,
             (unsigned)obs->address, (unsigned)obs->dataLength,
             (unsigned)obs->value, (unsigned long)obs->value32,
             (unsigned)obs->quality, (unsigned)obs->correlated,
             (unsigned)obs->errorClass);
    modbusCsvAppendRowsWithHeader(String(row), "SNIFFER", SNIFFER_RAW_HEADER);
}

static void appendMatchedDailyCsv(const NetSnifferObservation* obs, const char* ts) {
    if (s_ruleCount == 0u) return;
    for (uint8_t i = 0u; i < s_ruleCount; ++i) {
        const NetSnifferMatchRule& r = s_rules[i];
        if (!netSnifferRuleMatches(&r, obs)) continue;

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
        snprintf(row, sizeof(row),
                 "%s,%s,%u,%u,%lu,%s,0,%s,%.3f,%s,%.4g,%.4g,1\n",
                 ts, dev, (unsigned)obs->unitId, (unsigned)fc,
                 (unsigned long)addr, typeName, r.label, value, r.unit,
                 (double)r.scale, (double)r.bias);
        // Same standard MODBUS day CSV as the selected daily report.
        modbusCsvAppendRows(String(row), "MODBUS");
        break; // first matching rule wins
    }
}
#endif // ENABLE_MODBUS==1

} // namespace

void netSnifferIntegrationSetRxInject(NetSnifferLineInjectFn fn) {
    s_rxInjectFn = fn;
}

void netSnifferIntegrationReloadConfig() {
#if ENABLE_MODBUS==1
    s_rawCsv = false;
    s_dailyCsv = true;
    s_ruleCount = 0u;
    JsonVariant sec = configManager.getSection("sniffer");
    if (sec.is<JsonObject>()) {
        s_rawCsv = sec["raw_csv"] | false;
        s_dailyCsv = sec["daily_csv"] | true;
        JsonVariant rules = sec["rules"];
        if (rules.is<JsonArray>()) {
            for (JsonVariant rv : rules.as<JsonArray>()) {
                if (s_ruleCount >= NET_SNIFFER_MATCH_RULES_MAX) break;
                JsonObject r = rv.as<JsonObject>();
                if (r.isNull()) continue;
                const uint8_t proto = (uint8_t)(r["protocol"] | 0);
                if (proto != NET_SNIFFER_PROTO_MODBUS_TCP &&
                    proto != NET_SNIFFER_PROTO_S7COMM) continue;
                NetSnifferMatchRule& dst = s_rules[s_ruleCount];
                memset(&dst, 0, sizeof(dst));
                dst.protocol = proto;
                dst.db = (uint16_t)(r["db"] | 0);
                dst.addr = (uint32_t)(r["addr"] | 0);
                const char* label = r["label"] | "";
                const char* unit = r["unit"] | "";
                copyCsvField(dst.label, sizeof(dst.label), label);
                copyCsvField(dst.unit, sizeof(dst.unit), unit);
                dst.scale = (float)(r["scale"] | 1.0);
                dst.bias = (float)(r["bias"] | 0.0);
                if (dst.label[0] == '\0') snprintf(dst.label, sizeof(dst.label), "value");
                s_ruleCount++;
            }
        }
    }
    s_cfgLoaded = true;
#endif
}

void netSnifferCsvLogObservation(const NetSnifferObservation* obs) {
#if ENABLE_MODBUS==1
    if (!obs) return;
    if (!s_cfgLoaded) netSnifferIntegrationReloadConfig();
    if (!s_rawCsv && !s_dailyCsv) return;

    char ts[24];
    if (!formatTimestamp(ts, sizeof(ts))) return;

    if (s_rawCsv) appendRawCsv(obs, ts);
    if (s_dailyCsv) appendMatchedDailyCsv(obs, ts);
#else
    (void)obs;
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
