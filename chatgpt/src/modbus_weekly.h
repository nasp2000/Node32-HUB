// modbus_weekly.h
// Pure helpers for the Modbus weekly aggregate: one row per logged register per
// day, appended once a day from the day CSV. Header-only so it can be tested
// without the SD/LittleFS stack.
//
// Layout (long format, so the column set follows the equipment automatically):
//   date,device,unit_id,fc,address,type,label,value,min,max,delta,unit,ok,time,samples
// `value` = last OK sample of the day, `min`/`max` over the day, `delta` =
// last - first (a counter that wrapped/reset keeps `last`), `samples` = number
// of OK samples seen.

#pragma once

#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>

#include "weekly_rollup.h"

#define MODBUS_WEEK_MAX_TAGS 128

struct ModbusDayTag {
    char     device[32];
    uint8_t  unitId;
    uint8_t  fc;
    uint16_t address;
    uint8_t  type;
    char     label[24];
    char     unit[12];
    float    first, last, min, max;
    uint32_t samples;
    char     time[9];   // HH:MM:SS of the last OK sample
};

// Day CSV carries the type by name (UINT16, FLOAT32...); older files may carry
// the numeric code. Accept both so a week never mixes the two.
static inline uint8_t modbusWeekTypeCode(const char* s) {
    if (!s || !s[0]) return 0;
    if (strcmp(s, "INT16") == 0) return 1;
    if (strcmp(s, "UINT32") == 0) return 2;
    if (strcmp(s, "INT32") == 0) return 3;
    if (strcmp(s, "FLOAT32") == 0) return 4;
    if (strcmp(s, "BIT") == 0) return 5;
    if (s[0] >= '0' && s[0] <= '9') return (uint8_t)atoi(s);
    return 0;   // UINT16 (and the default)
}

static inline const char* modbusWeekTypeName(uint8_t t) {
    switch (t) {
        case 1: return "INT16";
        case 2: return "UINT32";
        case 3: return "INT32";
        case 4: return "FLOAT32";
        case 5: return "BIT";
        default: return "UINT16";
    }
}

// Locate a tag in the day accumulator by device + unit id + fc + address.
static inline int modbusDayTagFind(const ModbusDayTag* tags, int n,
                                   const char* dev, uint8_t unit,
                                   uint8_t fc, uint16_t addr) {
    for (int i = 0; i < n; ++i) {
        if (tags[i].unitId == unit && tags[i].fc == fc && tags[i].address == addr &&
            strncmp(tags[i].device, dev, sizeof(tags[i].device) - 1) == 0) {
            return i;
        }
    }
    return -1;
}

// Parse one line of the Modbus day CSV, returning the sample fields.
// Columns: timestamp,device,unit_id,fc,address,type,bit,label,value,unit,scale,offset,ok
// Device/label/unit have commas replaced by ';' at write time, so a split on
// ',' is safe. Returns false for the header or a malformed/short line.
static inline bool modbusDayParseLine(const char* line, ModbusDayTag* out) {
    if (!line || !out) return false;
    char buf[448];
    size_t len = strlen(line);
    if (len == 0 || len >= sizeof(buf)) return false;
    memcpy(buf, line, len + 1);
    if (buf[len - 1] == '\r') buf[len - 1] = '\0';

    char* col[13] = {nullptr};
    int n = 0;
    char* p = buf;
    while (p && n < 13) {
        col[n++] = p;
        char* comma = strchr(p, ',');
        if (!comma) break;
        *comma = '\0';
        p = comma + 1;
    }
    if (n < 13) return false;
    if (strncmp(col[0], "timestamp", 9) == 0) return false;   // header

    memset(out, 0, sizeof(*out));
    size_t tsLen = strlen(col[0]);
    if (tsLen >= 8) {
        memcpy(out->time, col[0] + tsLen - 8, 8);
        out->time[8] = '\0';
    }
    snprintf(out->device, sizeof(out->device), "%s", col[1]);
    out->unitId  = (uint8_t)atoi(col[2]);
    out->fc      = (uint8_t)atoi(col[3]);
    out->address = (uint16_t)atoi(col[4]);
    out->type    = modbusWeekTypeCode(col[5]);   // type is column 5 (name or code)
    snprintf(out->label, sizeof(out->label), "%s", col[7]);
    out->last    = strtof(col[8], nullptr);
    snprintf(out->unit, sizeof(out->unit), "%s", col[9]);
    out->first   = out->last;
    out->min     = out->last;
    out->max     = out->last;
    out->samples = 1;
    return atoi(col[12]) != 0;   // only OK samples aggregate
}

// Fold one OK sample into an accumulator (first sample initialises min/max).
static inline void modbusDayAccumulate(ModbusDayTag& agg, const ModbusDayTag& s, bool init) {
    if (init) {
        agg = s;
        return;
    }
    agg.last = s.last;
    if (s.last < agg.min) agg.min = s.last;
    if (s.last > agg.max) agg.max = s.last;
    agg.samples += 1;
    snprintf(agg.time, sizeof(agg.time), "%s", s.time);
}

// last - first, with a counter reset keeping the last value (never negative).
static inline float modbusDayDelta(const ModbusDayTag& t) {
    if (t.samples < 2) return 0.0f;
    return (t.last >= t.first) ? (t.last - t.first) : t.last;
}

// One weekly CSV row (newline included when it fits).
static inline int modbusWeeklyFormatRow(char* out, size_t cap, const char* date,
                                        const ModbusDayTag& t) {
    if (!out || cap == 0) return 0;
    const int n = snprintf(out, cap, "%s,%s,%u,%u,%u,%s,%s,%.3f,%.3f,%.3f,%.3f,%s,1,%s,%lu\n",
                           date, t.device, (unsigned)t.unitId, (unsigned)t.fc,
                           (unsigned)t.address, modbusWeekTypeName(t.type), t.label,
                           (double)t.last, (double)t.min, (double)t.max,
                           (double)modbusDayDelta(t), t.unit, t.time,
                           (unsigned long)t.samples);
    return (n > 0) ? n : 0;
}

// ---- WeeklyRollupModule adapter ---------------------------------------------
#define MODBUS_WEEK_HEADER \
    "date,device,unit_id,fc,address,type,label,value,min,max,delta,unit,ok,time,samples"

struct ModbusWeekCtx {
    int count;
    ModbusDayTag tags[MODBUS_WEEK_MAX_TAGS];
};

static inline void modbusWeekReset(void* p) {
    memset(p, 0, sizeof(ModbusWeekCtx));
}

static inline void modbusWeekFold(void* p, const char* line, size_t) {
    ModbusWeekCtx* c = (ModbusWeekCtx*)p;
    ModbusDayTag s;
    if (!modbusDayParseLine(line, &s)) return;
    const int idx = modbusDayTagFind(c->tags, c->count, s.device, s.unitId, s.fc, s.address);
    if (idx < 0) {
        if (c->count >= MODBUS_WEEK_MAX_TAGS) return;
        c->tags[c->count++] = s;
    } else {
        modbusDayAccumulate(c->tags[idx], s, false);
    }
}

static inline bool modbusWeekHasData(const void* p) {
    return ((const ModbusWeekCtx*)p)->count > 0;
}

static inline void modbusWeekRows(void* p, const char* dateSuf, WeeklyRollupSink& out) {
    ModbusWeekCtx* c = (ModbusWeekCtx*)p;
    char row[320];
    for (int i = 0; i < c->count; ++i) {
        if (modbusWeeklyFormatRow(row, sizeof(row), dateSuf, c->tags[i]) > 0) out.put(out.ctx, row);
    }
}

// ---- EMAILDAY report (same shape as the HomeE32 sensor day report) ----------
#define MODBUS_REPORT_HOURS 12      // 2-hour buckets
#define MODBUS_REPORT_COLS  4       // metrics shown in the hourly table

struct ModbusReportTag {
    char     device[32];
    char     label[24];
    char     unit[12];
    uint8_t  type;
    bool     hasData;
    double   min, max, sum, first, last;
    uint32_t n;
    double   bucket[MODBUS_REPORT_HOURS];
    uint16_t bucketN[MODBUS_REPORT_HOURS];
};

static inline void modbusReportTagInit(ModbusReportTag& t, const char* label,
                                       const char* unit, uint8_t type) {
    memset(&t, 0, sizeof(t));
    snprintf(t.label, sizeof(t.label), "%s", label);
    snprintf(t.unit, sizeof(t.unit), "%s", unit);
    t.type = type;
}

static inline void modbusReportTagAdd(ModbusReportTag& t, int hour, float v) {
    const int b = (hour < 0) ? 0 : (hour / 2);
    if (b < 0 || b >= MODBUS_REPORT_HOURS) return;
    if (!t.hasData) {
        t.min = t.max = t.first = v;
        t.hasData = true;
    }
    if (v < t.min) t.min = v;
    if (v > t.max) t.max = v;
    t.last = v;
    t.sum += v;
    t.n += 1;
    t.bucket[b] += v;
    t.bucketN[b] += 1;
}

static inline double modbusReportAvg(const ModbusReportTag& t, int b) {
    if (b < 0 || b >= MODBUS_REPORT_HOURS || t.bucketN[b] == 0) return 0.0;
    return t.bucket[b] / (double)t.bucketN[b];
}

static inline std::string modbusReportBody(const char* dateLabel,
                                           const ModbusReportTag* tags, int n) {
    std::string body;
    char line[160];
    if (!dateLabel || !tags || n <= 0) return body;

    snprintf(line, sizeof(line), "Registos: (Modbus %s)\n\n", dateLabel);
    body += line;

    for (int i = 0; i < n; ++i) {
        const ModbusReportTag& t = tags[i];
        if (!t.hasData) continue;
        const double med = t.n ? (t.sum / (double)t.n) : 0.0;
        const bool counter = (t.type == 0 /*UINT16*/ || t.type == 2 /*UINT32*/);
        if (counter && t.n > 1) {
            const double delta = (t.last >= t.first) ? (t.last - t.first) : t.last;
            snprintf(line, sizeof(line), "%-12.12s delta %8.0f  ultima %8.0f %-5.5s (N=%lu)\n",
                     t.label, delta, t.last, t.unit, (unsigned long)t.n);
        } else {
            snprintf(line, sizeof(line), "%-12.12s min %8.1f  med %8.1f  max %8.1f %-5.5s (N=%lu)\n",
                     t.label, t.min, med, t.max, t.unit, (unsigned long)t.n);
        }
        body += line;
    }

    int cols = (n < MODBUS_REPORT_COLS) ? n : MODBUS_REPORT_COLS;
    if (cols > 0) {
        body += "\n";
        body += "Hora";   // 4 chars, exactly the "%02dH " prefix of every data row
        for (int c = 0; c < cols; ++c) {
            snprintf(line, sizeof(line), "  %12.12s", tags[c].label);
            body += line;
        }
        body += "\n";
        for (int b = 0; b < MODBUS_REPORT_HOURS; ++b) {
            snprintf(line, sizeof(line), "%02dH ", b * 2);
            body += line;
            for (int c = 0; c < cols; ++c) {
                if (tags[c].bucketN[b] == 0) {
                    snprintf(line, sizeof(line), "  %12s", "--");
                } else {
                    snprintf(line, sizeof(line), "  %12.1f", modbusReportAvg(tags[c], b));
                }
                body += line;
            }
            body += "\n";
        }
    }
    body += "\n";
    return body;
}
