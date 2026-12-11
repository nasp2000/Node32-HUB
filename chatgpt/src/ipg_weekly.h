// ipg_weekly.h — IPG Laser day CSV -> ISO-week row + EMAILDAY section.
//
// The day CSV is the console transcript (one row per reply, quoted when a field
// carries a comma): timestamp,command,response. Readbacks are "RCS: 56.7"
// (setpoint %), "RCT: 34.5" (temperature C) and "STA: 4100" (status word).
//
// Weekly row (one per day): command/error counts, setpoint and temperature
// min/avg/max and the last status word with how many times it changed. Pure /
// header-only: tests/native/test_weekly_rollup.cpp. The status-word bit meanings
// are model-specific, so this keeps the raw word instead of inventing flags.

#pragma once

#include <Arduino.h>
#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <ctype.h>
#include <string>

#include "weekly_rollup.h"

#define IPG_WEEK_HEADER \
    "date,commands,rx_ok,rx_err,rcs_avg,rcs_min,rcs_max,rct_avg,rct_min,rct_max,sta_last,sta_changes"
#define IPG_REPORT_HOURS 12

struct IpgWeekCtx {
    uint32_t commands, ok, err;
    uint32_t rcsN, rctN;
    bool     hasRcs, hasRct;
    double   rcsSum, rcsMin, rcsMax;
    double   rctSum, rctMin, rctMax;
    bool     staSeen;
    long     staLast;
    uint32_t staChanges;
    double   bucket[2][IPG_REPORT_HOURS];     // setpoint, temperature sums
    double   bucketN[2][IPG_REPORT_HOURS];
    uint32_t hourCommands[IPG_REPORT_HOURS];
};

static inline char* ipgTrim(char* s) {
    while (*s == ' ' || *s == '\t') ++s;
    size_t n = strlen(s);
    while (n && (s[n - 1] == ' ' || s[n - 1] == '\t' || s[n - 1] == '\r')) s[--n] = '\0';
    return s;
}

static inline void ipgUnquote(char* s) {
    const size_t len = strlen(s);
    if (len < 2 || s[0] != '"' || s[len - 1] != '"') return;
    char* out = s;
    for (size_t i = 1; i + 1 < len; ++i) {
        if (s[i] == '"' && s[i + 1] == '"') { *out++ = '"'; ++i; }
        else *out++ = s[i];
    }
    *out = '\0';
}

// Splits at commas outside double quotes, unquoting each field in place.
static inline int ipgSplit(char* line, char** out, int max) {
    int n = 0;
    char* p = line;
    while (p && n < max) {
        out[n++] = p;
        bool quoted = false;
        char* c = p;
        while (*c) {
            if (*c == '"') quoted = !quoted;
            else if (*c == ',' && !quoted) break;
            ++c;
        }
        if (*c == ',') { *c = '\0'; p = c + 1; }
        else p = nullptr;
    }
    for (int i = 0; i < n; ++i) ipgUnquote(out[i]);
    return n;
}

static inline int ipgHourOf(const char* ts) {
    if (!ts) return -1;
    for (const char* p = ts + 1; p[1]; ++p) {
        if (*p == ':' && isdigit((unsigned char)p[-1]) && isdigit((unsigned char)p[-2])) {
            return (p[-2] - '0') * 10 + (p[-1] - '0');
        }
    }
    return -1;
}

// Uppercase key before ':' or space ("RCS: 56.7" -> "RCS").
static inline void ipgKeyOf(const char* response, char* out, size_t cap) {
    size_t n = 0;
    while (response && *response && *response != ':' && *response != ' ' && n + 1 < cap) {
        out[n++] = (char)toupper((unsigned char)*response++);
    }
    out[n] = '\0';
}

static inline bool ipgIsError(const char* response) {
    if (!response || !*response) return true;
    char key[8];
    ipgKeyOf(response, key, sizeof(key));
    if (!strcmp(key, "ERR") || !strcmp(key, "NAK") || !strcmp(key, "?")) return true;
    for (const char* p = response; *p; ++p) {
        if (strncasecmp(p, "error", 5) == 0) return true;
    }
    return false;
}

static inline void ipgWeekReset(void* p) {
    memset(p, 0, sizeof(IpgWeekCtx));
}

static inline void _ipgMetric(IpgWeekCtx& c, int m, double v, int hour) {
    if (m == 0) {
        if (!c.hasRcs) { c.hasRcs = true; c.rcsMin = c.rcsMax = v; }
        if (v < c.rcsMin) c.rcsMin = v;
        if (v > c.rcsMax) c.rcsMax = v;
        c.rcsSum += v;
        ++c.rcsN;
    } else {
        if (!c.hasRct) { c.hasRct = true; c.rctMin = c.rctMax = v; }
        if (v < c.rctMin) c.rctMin = v;
        if (v > c.rctMax) c.rctMax = v;
        c.rctSum += v;
        ++c.rctN;
    }
    if (hour >= 0 && hour < 24) {
        const int b = hour / 2;
        c.bucket[m][b] += v;
        c.bucketN[m][b] += 1;
    }
}

static inline void ipgWeekFold(void* p, const char* line, size_t len) {
    IpgWeekCtx* c = (IpgWeekCtx*)p;
    if (!line || len == 0 || len > 480) return;
    char buf[496];
    memcpy(buf, line, len);
    buf[len] = '\0';
    if (strncmp(buf, "timestamp,", 10) == 0) return;

    char* f[4];
    const int nf = ipgSplit(buf, f, 4);
    if (nf < 3) return;

    ++c->commands;
    const int hour = ipgHourOf(f[0]);
    if (hour >= 0 && hour < 24) ++c->hourCommands[hour / 2];

    const char* response = ipgTrim(f[2]);
    if (ipgIsError(response)) { ++c->err; return; }
    ++c->ok;

    char key[8];
    ipgKeyOf(response, key, sizeof(key));
    const char* colon = strchr(response, ':');
    if (!colon) return;
    const char* value = colon + 1;
    while (*value == ' ') ++value;

    if (!strcmp(key, "RCS")) {
        _ipgMetric(*c, 0, atof(value), hour);
    } else if (!strcmp(key, "RCT")) {
        _ipgMetric(*c, 1, atof(value), hour);
    } else if (!strcmp(key, "STA")) {
        const long word = atol(value);
        if (c->staSeen && word != c->staLast) ++c->staChanges;
        c->staSeen = true;
        c->staLast = word;
    }
}

static inline bool ipgWeekHasData(const void* p) {
    return ((const IpgWeekCtx*)p)->commands > 0;
}

static inline void ipgWeekRows(void* p, const char* dateSuf, WeeklyRollupSink& out) {
    const IpgWeekCtx& c = *(const IpgWeekCtx*)p;
    if (c.commands == 0) return;
    char row[256];
    snprintf(row, sizeof(row),
             "%s,%u,%u,%u,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%ld,%u\n",
             dateSuf, (unsigned)c.commands, (unsigned)c.ok, (unsigned)c.err,
             c.rcsN ? c.rcsSum / c.rcsN : 0.0, c.rcsN ? c.rcsMin : 0.0,
             c.rcsN ? c.rcsMax : 0.0,
             c.rctN ? c.rctSum / c.rctN : 0.0, c.rctN ? c.rctMin : 0.0,
             c.rctN ? c.rctMax : 0.0,
             c.staSeen ? c.staLast : 0L, (unsigned)c.staChanges);
    out.put(out.ctx, row);
}

static inline double ipgBucketAvg(const IpgWeekCtx& c, int m, int b) {
    if (b < 0 || b >= IPG_REPORT_HOURS || c.bucketN[m][b] == 0) return 0.0;
    return c.bucket[m][b] / c.bucketN[m][b];
}

static inline std::string ipgReportBody(const char* dateLabel, const IpgWeekCtx& c) {
    std::string body;
    char line[200];
    if (!dateLabel || c.commands == 0) return body;

    snprintf(line, sizeof(line), "Registos: (IPG %s)\n\n", dateLabel);
    body += line;
    snprintf(line, sizeof(line), "Comandos %u   OK %u   Erros %u\n",
             (unsigned)c.commands, (unsigned)c.ok, (unsigned)c.err);
    body += line;
    if (c.rcsN) {
        snprintf(line, sizeof(line), "Setpoint  min %5.1f  med %5.1f  max %5.1f %%   (N=%u)\n",
                 c.rcsMin, c.rcsSum / c.rcsN, c.rcsMax, (unsigned)c.rcsN);
        body += line;
    }
    if (c.rctN) {
        snprintf(line, sizeof(line), "Temp      min %5.1f  med %5.1f  max %5.1f C   (N=%u)\n",
                 c.rctMin, c.rctSum / c.rctN, c.rctMax, (unsigned)c.rctN);
        body += line;
    }
    if (c.staSeen) {
        snprintf(line, sizeof(line), "Estado    ultimo %ld (%u mudancas)\n",
                 c.staLast, (unsigned)c.staChanges);
        body += line;
    }

    body += "\nHora Setpoint  Temp  Comandos\n";    // "Hora "+... == the "%02dH  " row prefix (5 chars)
    for (int b = 0; b < IPG_REPORT_HOURS; ++b) {
        if (c.bucketN[0][b] == 0 && c.bucketN[1][b] == 0 && c.hourCommands[b] == 0) {
            snprintf(line, sizeof(line), "%02dH        --    --        --\n", b * 2);
        } else {
            snprintf(line, sizeof(line), "%02dH  %8.1f  %4.1f  %8u\n", b * 2,
                     ipgBucketAvg(c, 0, b), ipgBucketAvg(c, 1, b),
                     (unsigned)c.hourCommands[b]);
        }
        body += line;
    }
    body += "\n";
    return body;
}

#if ENABLE_IPG_LASER==1
bool ipgDayReportBuild(const String& dateSuf, String& out);
#else
static inline bool ipgDayReportBuild(const String&, String&) { return false; }
#endif
