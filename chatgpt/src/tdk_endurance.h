// tdk_endurance.h — endurance run CSV (one row per day, daily averages only).
//
// The run name is chosen on the page (8..10 letters/digits, '-' and '_' also
// allowed) and becomes the file name together with the run start date:
//   /{sys}/endurance.<name>.<DD-MM-YYYY>.csv
// The date makes each run identifiable (and lets the normal cleanup age it).
//
// Row: date,hours,samples,v_avg,v_min,v_max,i_avg,i_min,i_max,p_avg,wh,cv/cc/off/out,
//      i_cv_avg,v_set_avg,i_set_avg,poll_fail,boots,gaps,ot_ev,ovp_ev,so_ev,ac_ev,cost_eur.
// `hours` is wall-clock time the run was active inside that day; the averages are
// weighted by the `samples` of each TDK window (same aggregation as the weekly
// rollup). Day markers (# BOOT/# FAULT/# DAILY_TOTAL) are folded into the
// coverage and protection counters; there is still one line per day.
//
// Pure part is header-only: tests/native/test_tdk_endurance.cpp.

#pragma once

#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include <ctype.h>

#include "tdk_weekly.h"

#define TDK_END_LABEL_MIN 8
#define TDK_END_LABEL_MAX 10
#define TDK_END_HEADER \
    "date,hours,samples,v_avg,v_min,v_max,i_avg,i_min,i_max,p_avg,wh,cv_pct,cc_pct,off_pct,out_pct," \
    "i_cv_avg,v_set_avg,i_set_avg,poll_fail,boots,gaps,ot_ev,ovp_ev,so_ev,ac_ev,cost_eur"

static inline bool tdkEndLabelValid(const char* s, size_t n) {
    if (!s || n < TDK_END_LABEL_MIN || n > TDK_END_LABEL_MAX) return false;
    for (size_t i = 0; i < n; ++i) {
        const unsigned char c = (unsigned char)s[i];
        if (!isalnum(c) && c != '-' && c != '_') return false;
    }
    return true;
}

// "/{sys}/endurance.<name>.<DD-MM-YYYY>.csv"
static inline void tdkEndFileName(const char* sys, const char* label,
                                  const char* dateSuf, char* out, size_t cap) {
    snprintf(out, cap, "/%s/endurance.%s.%s.csv", sys, label, dateSuf);
}

// One daily row from the TDK day accumulator. kwhPrice <= 0 writes cost_eur=0
// (price is off); the tariff itself is not stored, so a later change only
// affects the next row.
static inline int tdkEndRow(char* out, size_t cap, const char* dateSuf,
                            double hours, const TdkWeekCtx& c, double kwhPrice) {
    if (!out || cap == 0 || !c.has || c.n == 0) return 0;
    const uint32_t modeRows = c.cv + c.cc + c.off + c.other;
    const double wh = tdkWeekWhDay(c);
    const double cost = (kwhPrice > 0.0) ? (wh / 1000.0) * kwhPrice : 0.0;
    const int n = snprintf(out, cap,
                           "%s,%.2f,%llu,%.2f,%.2f,%.2f,%.3f,%.3f,%.3f,%.2f,%.2f,"
                           "%.1f,%.1f,%.1f,%.1f,"
                           "%.3f,%.3f,%.3f,%lu,%lu,%lu,%lu,%lu,%lu,%lu,%.6f\n",
                           dateSuf, hours, (unsigned long long)c.n,
                           c.vSum / (double)c.n, c.vMin, c.vMax,
                           c.iSum / (double)c.n, c.iMin, c.iMax,
                           c.pSum / (double)c.n, wh,
                           tdkWeekPct(c.cv, modeRows), tdkWeekPct(c.cc, modeRows),
                           tdkWeekPct(c.off, modeRows), tdkWeekPct(c.outOn, c.rows),
                           c.nCv ? c.iCvSum / (double)c.nCv : 0.0,
                           c.nSet ? c.vSetSum / (double)c.nSet : 0.0,
                           c.nSet ? c.iSetSum / (double)c.nSet : 0.0,
                           (unsigned long)c.pollFails, (unsigned long)c.boots,
                           (unsigned long)c.gaps,
                           (unsigned long)c.evOt, (unsigned long)c.evOvp,
                           (unsigned long)c.evSo, (unsigned long)c.evAc,
                           cost);
    return (n > 0) ? n : 0;
}

// ---- firmware side (tdk_endurance.cpp) --------------------------------------
// Daily close + target auto-stop; called from weeklyRollupTick().
void tdkEnduranceTick();

// Writes every missing day between `runStart` and `runEnd` (Stop button).
// Returns false only for a storage error (no day CSV is not an error).
bool tdkEnduranceFinalize(long runStart, long runEnd);

// True when the run's CSV already exists (same name + start date).
bool tdkEnduranceFileExists(const char* label, long runStart);

// True when the label can start a run right now: valid name, valid clock and
// no CSV for the same name/date. On failure `why` receives a short message.
bool tdkEnduranceCanStart(const char* label, size_t len, const char** why);
