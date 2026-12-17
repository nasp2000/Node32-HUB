#include "feature_flags.h"
#if ENABLE_NET_SNIFFER==1

#include "net_sniffer_integration.h"
#include "net_sniffer.h"

#include <stdio.h>

#if ENABLE_MODBUS==1
#include "modbus_csv.h"
#include "modbus_core.h"   // MB_TYPE_* for csv type naming
#include "sd_layout.h"
#include <Arduino.h>
#include <time.h>
#endif

namespace {

#if ENABLE_MODBUS==1
static const char* protoName(uint8_t proto) {
    switch (proto) {
        case NET_SNIFFER_PROTO_MODBUS_TCP: return "MODBUS_TCP";
        case NET_SNIFFER_PROTO_S7COMM:     return "S7";
        case NET_SNIFFER_PROTO_FINS:       return "FINS";
        default:                           return "NET";
    }
}
#endif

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

} // namespace

void netSnifferIntegrationSetRxInject(NetSnifferLineInjectFn fn) {
    s_rxInjectFn = fn;
}

void netSnifferCsvLogObservation(const NetSnifferObservation* obs) {
#if ENABLE_MODBUS==1
    if (!obs) return;
    // Only log actual value observations (skip unknown / protocol noise).
    if (obs->protocol == NET_SNIFFER_PROTO_UNKNOWN) return;
    // CSV is a per-value record; FINS is detect-only in this phase.
    if (obs->protocol == NET_SNIFFER_PROTO_FINS) return;

    const time_t now = time(nullptr);
    if (!sd_layout::clockReady(now)) return;
    struct tm ti = {};
    localtime_r(&now, &ti);
    char ts[20];
    snprintf(ts, sizeof(ts), "%04d-%02d-%02d %02d:%02d:%02d",
             ti.tm_year + 1900, ti.tm_mon + 1, ti.tm_mday,
             ti.tm_hour, ti.tm_min, ti.tm_sec);

    char ip[16];
    formatIp(obs->peerIp, ip, sizeof(ip));
    char dev[48];
    snprintf(dev, sizeof(dev), "SNIFF_%s_%s", protoName(obs->protocol), ip);
    char label[48];
    if (obs->protocol == NET_SNIFFER_PROTO_S7COMM) {
        snprintf(label, sizeof(label), "%s_DB%u_%s%lu", kindName(obs->kind),
                 (unsigned)obs->dbNumber,
                 (obs->area == 0x84u) ? "DBX" : "A",
                 (unsigned long)obs->offset);
    } else {
        snprintf(label, sizeof(label), "%s_A%u", kindName(obs->kind),
                 (unsigned)obs->address);
    }

    // Map to standard Modbus CSV columns. unit/scale/offset unknown for passive
    // capture (no configured device model), so use neutral values.
    const char* typeName = (obs->dataLength > 2u || obs->value32 > 65535u) ? "UINT32" : "UINT16";
    const uint8_t fc = obs->functionCode ? obs->functionCode : (uint8_t)obs->kind;
    const double value = (obs->dataLength > 2u || obs->value32 > 65535u)
                             ? (double)obs->value32
                             : (double)obs->value;
    const unsigned ok = (obs->quality == NET_SNIFFER_QUALITY_OK &&
                         obs->kind != NET_SNIFFER_OBS_EXCEPTION &&
                         obs->kind != NET_SNIFFER_OBS_S7_ERROR) ? 1u : 0u;

    char row[256];
    snprintf(row, sizeof(row), "%s,%s,%u,%u,%u,%s,%u,%s,%.3f,%s,%.4g,%.4g,%u\n",
             ts, dev, (unsigned)obs->unitId, (unsigned)fc,
             (unsigned)obs->address, typeName, 0u, label,
             value, "", 1.0, 0.0, ok);
    String rows(row);
    // Source "MODBUS" keeps it in the standard Modbus day file/sink.
    modbusCsvAppendRows(rows, "MODBUS");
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
        const double value = (obs->dataLength > 2u || obs->value32 > 65535u)
                                 ? (double)obs->value32
                                 : (double)obs->value;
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
