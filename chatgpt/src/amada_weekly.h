// amada_weekly.h — Amada ISQ20 MTF1 day CSV -> ISO-week row + EMAILDAY section.
//
// The day CSV is the tabular ISQ20 layout (padded, comma separated, header
// repeated every 20 rows):
//   Timestamp,Prg,Is1_kA,Us1_V,Ps1_kW,tw1_ms,Is2_kA,Us2_V,Ps2_kW,tw2_ms,Count,G+,G-
// G+ / G- are "*" when the weld exceeded a limit, blank otherwise.
//
// Weekly row (one per program per day), because the weld program is what
// varies in a machine: weld count, counter delta, out-of-limit count and the
// average pulse values. Pure/header-only: tests/native/test_weekly_rollup.cpp.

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

#define AMADA_WEEK_HEADER \
    "date,prg,welds,count_last,count_delta,gplus,gminus,is1_avg,ps1_avg,tw1_avg,is2_avg,ps2_avg,tw2_avg"
#define AMADA_MAX_PROGRAMS 64   // daily programs kept in the weekly CSV
#define AMADA_REPORT_HOURS 12
#define AMADA_REPORT_ROWS  16   // summary lines in the email

struct AmadaProgram {
    int      prg;
    uint32_t welds, gplus, gminus;
    uint32_t countSeen;
    double   countFirst, countLast;
    double   is1, ps1, tw1, is2, ps2, tw2;   // sums; averages on output
};

struct AmadaWeekCtx {
    int      n;
    AmadaProgram progs[AMADA_MAX_PROGRAMS];
    uint32_t hourWelds[AMADA_REPORT_HOURS];
    uint32_t hourGplus[AMADA_REPORT_HOURS];
    uint32_t hourGminus[AMADA_REPORT_HOURS];
};

static inline char* amadaTrim(char* s) {
    while (*s == ' ' || *s == '\t') ++s;
    size_t n = strlen(s);
    while (n && (s[n - 1] == ' ' || s[n - 1] == '\t' || s[n - 1] == '\r')) s[--n] = '\0';
    return s;
}

static inline int amadaSplit(char* line, char** out, int max) {
    int n = 0;
    char* p = line;
    while (p && n < max) {
        out[n++] = amadaTrim(p);
        char* comma = strchr(p, ',');
        if (!comma) break;
        *comma = '\0';
        p = comma + 1;
    }
    return n;
}

static inline int amadaHourOf(const char* ts) {
    if (!ts) return -1;
    for (const char* p = ts + 1; p[1]; ++p) {
        if (*p == ':' && isdigit((unsigned char)p[-1]) && isdigit((unsigned char)p[-2])) {
            return (p[-2] - '0') * 10 + (p[-1] - '0');
        }
    }
    return -1;
}

static inline void amadaWeekReset(void* p) {
    memset(p, 0, sizeof(AmadaWeekCtx));
}

static inline void amadaWeekFold(void* p, const char* line, size_t len) {
    AmadaWeekCtx* c = (AmadaWeekCtx*)p;
    if (!line || len == 0 || len > 380) return;
    char buf[400];
    memcpy(buf, line, len);
    buf[len] = '\0';
    if (strncasecmp(buf, "timestamp", 9) == 0) return;   // repeated header

    char* f[16];
    const int nf = amadaSplit(buf, f, 16);
    if (nf < 13) return;
    const int prg = atoi(f[1]);
    if (prg <= 0) return;

    int idx = -1;
    for (int i = 0; i < c->n; ++i) {
        if (c->progs[i].prg == prg) { idx = i; break; }
    }
    if (idx < 0) {
        if (c->n >= AMADA_MAX_PROGRAMS) return;
        idx = c->n++;
        memset(&c->progs[idx], 0, sizeof(AmadaProgram));
        c->progs[idx].prg = prg;
    }
    AmadaProgram& g = c->progs[idx];
    ++g.welds;
    if (f[11][0] == '*') ++g.gplus;
    if (f[12][0] == '*') ++g.gminus;
    g.is1 += atof(f[2]);
    g.ps1 += atof(f[4]);
    g.tw1 += atof(f[5]);
    g.is2 += atof(f[6]);
    g.ps2 += atof(f[8]);
    g.tw2 += atof(f[9]);

    const double count = atof(f[10]);
    if (g.countSeen == 0) g.countFirst = count;
    g.countLast = count;
    ++g.countSeen;

    const int hour = amadaHourOf(f[0]);
    if (hour >= 0 && hour < 24) {
        const int b = hour / 2;
        ++c->hourWelds[b];
        if (f[11][0] == '*') ++c->hourGplus[b];
        if (f[12][0] == '*') ++c->hourGminus[b];
    }
}

static inline bool amadaWeekHasData(const void* p) {
    return ((const AmadaWeekCtx*)p)->n > 0;
}

static inline double amadaCountDelta(const AmadaProgram& g) {
    if (g.countSeen < 2) return 0.0;
    return (g.countLast >= g.countFirst) ? (g.countLast - g.countFirst) : g.countLast;
}

static inline void amadaWeekRows(void* p, const char* dateSuf, WeeklyRollupSink& out) {
    const AmadaWeekCtx& c = *(const AmadaWeekCtx*)p;
    char row[256];
    for (int i = 0; i < c.n; ++i) {
        const AmadaProgram& g = c.progs[i];
        if (!g.welds) continue;
        snprintf(row, sizeof(row),
                 "%s,%d,%u,%.0f,%.0f,%u,%u,%.3f,%.3f,%.1f,%.3f,%.3f,%.1f\n",
                 dateSuf, g.prg, (unsigned)g.welds, g.countLast, amadaCountDelta(g),
                 (unsigned)g.gplus, (unsigned)g.gminus,
                 g.is1 / g.welds, g.ps1 / g.welds, g.tw1 / g.welds,
                 g.is2 / g.welds, g.ps2 / g.welds, g.tw2 / g.welds);
        out.put(out.ctx, row);
    }
}

static inline std::string amadaReportBody(const char* dateLabel, const AmadaWeekCtx& c) {
    std::string body;
    char line[200];
    if (!dateLabel || c.n <= 0) return body;

    uint32_t welds = 0, gp = 0, gm = 0;
    for (int i = 0; i < c.n; ++i) {
        welds += c.progs[i].welds;
        gp += c.progs[i].gplus;
        gm += c.progs[i].gminus;
    }
    if (!welds) return body;

    snprintf(line, sizeof(line), "Registos: (Amada %s)\n\n", dateLabel);
    body += line;
    snprintf(line, sizeof(line), "Total soldas %u   G+ %u   G- %u   (programas: %d)\n\n",
             (unsigned)welds, (unsigned)gp, (unsigned)gm, c.n);
    body += line;

    const int shown = (c.n < AMADA_REPORT_ROWS) ? c.n : AMADA_REPORT_ROWS;
    for (int i = 0; i < shown; ++i) {
        const AmadaProgram& g = c.progs[i];
        if (!g.welds) continue;
        snprintf(line, sizeof(line),
                 "Programa %d  soldas %u  Is1 %.1f kA  Ps1 %.1f kW  tw1 %.0f ms\n",
                 g.prg, (unsigned)g.welds, g.is1 / g.welds, g.ps1 / g.welds, g.tw1 / g.welds);
        body += line;
    }

    body += "\nHora Soldas  G+  G-\n";    // "Hora "+... == the "%02dH  " row prefix (5 chars)
    for (int b = 0; b < AMADA_REPORT_HOURS; ++b) {
        snprintf(line, sizeof(line), "%02dH  %6u  %2u  %2u\n", b * 2,
                 (unsigned)c.hourWelds[b], (unsigned)c.hourGplus[b],
                 (unsigned)c.hourGminus[b]);
        body += line;
    }
    body += "\n";
    return body;
}

#if ENABLE_RS232==1
bool amadaDayReportBuild(const String& dateSuf, String& out);
#else
static inline bool amadaDayReportBuild(const String&, String&) { return false; }
#endif
