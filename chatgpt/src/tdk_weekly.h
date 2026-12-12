// tdk_weekly.h — TDK-Lambda day CSV -> ISO-week row + EMAILDAY section.
//
// The day CSV is a windowed table (average + min/max + energy per window):
//   timestamp,v_meas,v_set,i_meas,i_set,p_w,ovp,uvl,mode,out,samples,v_min,v_max,i_min,i_max,wh
// or the key/value sensor layout ("# timestamp, vout, ..."). Both are accepted.
//
// Weekly row (one per day): weighted averages, day min/max, energy delta and the
// share of each regulation mode, so a day fits one line of a spreadsheet.
// Pure/header-only: tests/native/test_weekly_rollup.cpp.

#pragma once

#include <Arduino.h>
#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <time.h>
#include <string>

#include "weekly_rollup.h"
#include "tdk_lambda_scpi.h"   // FLT? hex parsing and protection-bit masks

#define TDK_WEEK_HEADER \
    "date,v_avg,v_min,v_max,i_avg,i_min,i_max,p_avg,wh_day,cv_pct,cc_pct,off_pct,out_pct,samples"
#define TDK_REPORT_HOURS 12

struct TdkWeekCtx {
    uint8_t  fmt;              // 0 unknown, 1 table, 2 sensor key/value
    bool     has;
    uint32_t rows;             // day-CSV windows folded
    uint64_t n;                // samples represented by those windows
    double   vSum, iSum, pSum;
    double   vMin, vMax, iMin, iMax, pMin, pMax;
    bool     whSeen;
    double   whFirst, whLast;
    uint32_t cv, cc, off, other, outOn;
    double   bucket[3][TDK_REPORT_HOURS];    // v, i, p — weighted by samples
    double   bucketN[3][TDK_REPORT_HOURS];
    double   vSetSum, iSetSum;               // setpoints, weighted by samples
    uint64_t nSet;
    double   iCvSum;                         // measured current, CV windows only
    uint64_t nCv;
    uint32_t pollFails, boots, faults, gaps;
    uint32_t evOt, evOvp, evSo, evAc;        // FLT? rising edges, by bit
    uint32_t expectedMs;                     // CSV window; 0 = no gap counting
    time_t   lastTs;
};

// ---- small CSV helpers (padded fields from the tabular layout are trimmed) ---
static inline char* tdkTrim(char* s) {
    while (*s == ' ' || *s == '\t') ++s;
    size_t n = strlen(s);
    while (n && (s[n - 1] == ' ' || s[n - 1] == '\t' || s[n - 1] == '\r')) s[--n] = '\0';
    return s;
}

static inline int tdkSplit(char* line, char** out, int max) {
    int n = 0;
    char* p = line;
    while (p && n < max) {
        out[n++] = tdkTrim(p);
        char* comma = strchr(p, ',');
        if (!comma) break;
        *comma = '\0';
        p = comma + 1;
    }
    return n;
}

static inline int tdkHourOf(const char* ts) {
    if (!ts) return -1;
    for (const char* p = ts + 1; p[1]; ++p) {
        if (*p == ':' && isdigit((unsigned char)p[-1]) && isdigit((unsigned char)p[-2])) {
            return (p[-2] - '0') * 10 + (p[-1] - '0');
        }
    }
    return -1;
}

static inline void tdkWeekReset(void* p) {
    memset(p, 0, sizeof(TdkWeekCtx));
}

// "YYYY-MM-DD HH:MM:SS" -> epoch (local time), 0 when it does not parse.
static inline time_t tdkEpochOf(const char* ts) {
    int Y = 0, M = 0, D = 0, h = 0, m = 0, s = 0;
    if (!ts || sscanf(ts, "%d-%d-%d %d:%d:%d", &Y, &M, &D, &h, &m, &s) != 6) return 0;
    struct tm t;
    memset(&t, 0, sizeof(t));
    t.tm_year = Y - 1900; t.tm_mon = M - 1; t.tm_mday = D;
    t.tm_hour = h; t.tm_min = m; t.tm_sec = s;
    t.tm_isdst = -1;
    return mktime(&t);
}

static inline void _tdkAdd(TdkWeekCtx& c, double v, double i, double p,
                           double vmin, double vmax, double imin, double imax,
                           double wh, double vset, double iset,
                           const char* mode, bool outOn,
                           uint32_t n, int hour, time_t ts) {
    if (n == 0) n = 1;
    if (!c.has) {
        c.has = true;
        c.vMin = vmin; c.vMax = vmax;
        c.iMin = imin; c.iMax = imax;
        c.pMin = p; c.pMax = p;
        c.whFirst = wh;
        c.whSeen = true;
    }
    if (vmin < c.vMin) c.vMin = vmin;
    if (vmax > c.vMax) c.vMax = vmax;
    if (imin < c.iMin) c.iMin = imin;
    if (imax > c.iMax) c.iMax = imax;
    if (p < c.pMin) c.pMin = p;
    if (p > c.pMax) c.pMax = p;
    c.whLast = wh;
    c.vSum += v * (double)n;
    c.iSum += i * (double)n;
    c.pSum += p * (double)n;
    c.vSetSum += vset * (double)n;
    c.iSetSum += iset * (double)n;
    c.nSet += n;
    c.n += n;
    ++c.rows;
    if (outOn) ++c.outOn;

    if (mode) {
        if (strcmp(mode, "CV") == 0) {
            ++c.cv;
            c.iCvSum += i * (double)n;   // leakage measured only while CV
            c.nCv += n;
        }
        else if (strcmp(mode, "CC") == 0) ++c.cc;
        else if (strcmp(mode, "OFF") == 0) ++c.off;
        else ++c.other;
    }

    // A hole in the series: more than 1.5 window intervals between two rows.
    if (c.expectedMs && c.lastTs > 0 && ts > c.lastTs) {
        const uint32_t gapMs = (uint32_t)(ts - c.lastTs) * 1000UL;
        if (gapMs > c.expectedMs + c.expectedMs / 2UL) ++c.gaps;
    }
    if (ts > 0) c.lastTs = ts;

    if (hour >= 0 && hour < 24) {
        const int b = hour / 2;
        c.bucket[0][b] += v * (double)n; c.bucketN[0][b] += n;
        c.bucket[1][b] += i * (double)n; c.bucketN[1][b] += n;
        c.bucket[2][b] += p * (double)n; c.bucketN[2][b] += n;
    }
}

static inline void tdkWeekFold(void* p, const char* line, size_t len) {
    TdkWeekCtx* c = (TdkWeekCtx*)p;
    if (!line || len == 0 || len > 400) return;
    char buf[416];
    memcpy(buf, line, len);
    buf[len] = '\0';
    if (buf[0] == '#') {
        // Day markers: attributed to this file's day by the endurance reader.
        if (!strncmp(buf, "# DAILY_TOTAL", 13)) {
            const char* pf = strstr(buf, "poll_fail=");
            if (pf) c->pollFails += (uint32_t)strtoul(pf + 10, nullptr, 10);
            return;
        }
        if (!strncmp(buf, "# BOOT", 6)) { ++c->boots; return; }
        if (!strncmp(buf, "# FAULT", 7)) {
            ++c->faults;
            uint8_t fresh = 0;
            const char* nw = strstr(buf, "new=");
            if (nw && tdkParseHexByte(nw + 4, &fresh)) {
                if (fresh & TDK_FLT_OT)  ++c->evOt;
                if (fresh & TDK_FLT_OVP) ++c->evOvp;
                if (fresh & TDK_FLT_SO)  ++c->evSo;
                if (fresh & TDK_FLT_AC)  ++c->evAc;
            }
            return;
        }
        c->fmt = 2;                                    // sensor-style "# timestamp, ..." header
        return;
    }
    if (strncmp(buf, "timestamp,", 10) == 0) { c->fmt = 1; return; }

    char* f[24];
    const int nf = tdkSplit(buf, f, 24);
    if (nf < 3) return;

    if (c->fmt == 2 || (c->fmt == 0 && nf > 16)) {
        // key/value pairs after the timestamp: vout, 120.1, vmin, 119.9, ...
        double v = 0, i = 0, pw = 0, vmin = 0, vmax = 0, imin = 0, imax = 0, wh = 0;
        double vset = 0, iset = 0;
        uint32_t n = 1;
        const char* mode = "";
        bool outOn = false;
        for (int k = 1; k + 1 < nf; k += 2) {
            const char* key = f[k];
            const char* val = f[k + 1];
            if (!strcmp(key, "vout")) v = atof(val);
            else if (!strcmp(key, "vmin")) vmin = atof(val);
            else if (!strcmp(key, "vmax")) vmax = atof(val);
            else if (!strcmp(key, "iout")) i = atof(val);
            else if (!strcmp(key, "imin")) imin = atof(val);
            else if (!strcmp(key, "imax")) imax = atof(val);
            else if (!strcmp(key, "vset")) vset = atof(val);
            else if (!strcmp(key, "iset")) iset = atof(val);
            else if (!strcmp(key, "power")) pw = atof(val);
            else if (!strcmp(key, "wh")) wh = atof(val);
            else if (!strcmp(key, "n")) n = (uint32_t)atol(val);
            else if (!strcmp(key, "mode")) mode = val;
            else if (!strcmp(key, "out")) outOn = (strcmp(val, "ON") == 0);
        }
        _tdkAdd(*c, v, i, pw, vmin, vmax, imin, imax, wh, vset, iset, mode, outOn, n,
                tdkHourOf(f[0]), tdkEpochOf(f[0]));
        return;
    }

    // Table: 16 columns, header names are fixed by tdkCsvHeader().
    if (nf < 16) return;
    const double v = atof(f[1]);
    const double vset = atof(f[2]);
    const double i = atof(f[3]);
    const double iset = atof(f[4]);
    const double pw = atof(f[5]);
    const uint32_t n = (uint32_t)atol(f[10]);
    const double vmin = atof(f[11]), vmax = atof(f[12]);
    const double imin = atof(f[13]), imax = atof(f[14]);
    const double wh = atof(f[15]);
    const bool outOn = (strcmp(f[9], "ON") == 0 || strcmp(f[9], "1") == 0);
    _tdkAdd(*c, v, i, pw, vmin, vmax, imin, imax, wh, vset, iset, f[8], outOn, n,
            tdkHourOf(f[0]), tdkEpochOf(f[0]));
}

static inline bool tdkWeekHasData(const void* p) {
    return ((const TdkWeekCtx*)p)->has;
}

static inline double tdkWeekPct(uint32_t part, uint32_t total) {
    return total ? (100.0 * (double)part / (double)total) : 0.0;
}

static inline double tdkWeekWhDay(const TdkWeekCtx& c) {
    if (!c.whSeen) return 0.0;
    return (c.whLast >= c.whFirst) ? (c.whLast - c.whFirst) : c.whLast;
}

static inline void tdkWeekRows(void* p, const char* dateSuf, WeeklyRollupSink& out) {
    const TdkWeekCtx& c = *(const TdkWeekCtx*)p;
    if (!c.has || c.n == 0) return;
    const uint32_t modeRows = c.cv + c.cc + c.off + c.other;
    char row[256];
    snprintf(row, sizeof(row),
             "%s,%.2f,%.2f,%.2f,%.3f,%.3f,%.3f,%.2f,%.2f,%.1f,%.1f,%.1f,%.1f,%llu\n",
             dateSuf, c.vSum / (double)c.n, c.vMin, c.vMax,
             c.iSum / (double)c.n, c.iMin, c.iMax, c.pSum / (double)c.n,
             tdkWeekWhDay(c), tdkWeekPct(c.cv, modeRows), tdkWeekPct(c.cc, modeRows),
             tdkWeekPct(c.off, modeRows), tdkWeekPct(c.outOn, c.rows),
             (unsigned long long)c.n);
    out.put(out.ctx, row);
}

static inline double tdkBucketAvg(const TdkWeekCtx& c, int m, int b) {
    if (b < 0 || b >= TDK_REPORT_HOURS || c.bucketN[m][b] == 0) return 0.0;
    return c.bucket[m][b] / c.bucketN[m][b];
}

static inline std::string tdkReportBody(const char* dateLabel, const TdkWeekCtx& c) {
    std::string body;
    char line[200];
    if (!dateLabel || !c.has || c.n == 0) return body;
    const uint32_t modeRows = c.cv + c.cc + c.off + c.other;

    snprintf(line, sizeof(line), "Registos: (TDK %s)\n\n", dateLabel);
    body += line;
    snprintf(line, sizeof(line), "Tensao    min %7.1f  med %7.1f  max %7.1f V   (N=%llu)\n",
             c.vMin, c.vSum / (double)c.n, c.vMax, (unsigned long long)c.n);
    body += line;
    snprintf(line, sizeof(line), "Corrente  min %7.2f  med %7.2f  max %7.2f A   (N=%llu)\n",
             c.iMin, c.iSum / (double)c.n, c.iMax, (unsigned long long)c.n);
    body += line;
    snprintf(line, sizeof(line), "Potencia  min %7.1f  med %7.1f  max %7.1f W   (N=%llu)\n",
             c.pMin, c.pSum / (double)c.n, c.pMax, (unsigned long long)c.n);
    body += line;
    snprintf(line, sizeof(line), "Energia   %.1f Wh   (CV %.0f%% . CC %.0f%% . OFF %.0f%% . OUT %.0f%%)\n",
             tdkWeekWhDay(c), tdkWeekPct(c.cv, modeRows), tdkWeekPct(c.cc, modeRows),
             tdkWeekPct(c.off, modeRows), tdkWeekPct(c.outOn, c.rows));
    body += line;
    snprintf(line, sizeof(line), "Eventos   boots %lu   OT %lu . OVP %lu . SO %lu . AC %lu\n",
             (unsigned long)c.boots, (unsigned long)c.evOt, (unsigned long)c.evOvp,
             (unsigned long)c.evSo, (unsigned long)c.evAc);
    body += line;

    body += "\nHora   Tensao  Corrente  Potencia\n";    // "Hora"+3 spaces == the "%02dH  " row prefix (5 chars)
    for (int b = 0; b < TDK_REPORT_HOURS; ++b) {
        if (c.bucketN[0][b] == 0 && c.bucketN[1][b] == 0) {
            snprintf(line, sizeof(line), "%02dH        --        --        --\n", b * 2);
        } else {
            snprintf(line, sizeof(line), "%02dH  %8.1f  %8.2f  %8.1f\n", b * 2,
                     tdkBucketAvg(c, 0, b), tdkBucketAvg(c, 1, b), tdkBucketAvg(c, 2, b));
        }
        body += line;
    }
    body += "\n";
    return body;
}

#if ENABLE_TDK_LAMBDA==1
// Builds the EMAILDAY section for a day, or false when the day has no samples.
bool tdkDayReportBuild(const String& dateSuf, String& out);
#else
static inline bool tdkDayReportBuild(const String&, String&) { return false; }
#endif
