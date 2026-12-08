// weekly_rollup.h — shared day-CSV -> ISO-week aggregate engine.
//
// One file per ISO week and source:
//   /{sys}/{sys}_<TAG>_wk<NN>-<YYYY>.csv
// Opened once a day for the previous day, never inside the daily-reboot window
// (nor in the first two minutes after boot), with a 7-day catch-up and a
// per-date idempotency scan (a reboot or clock step can only skip, never
// duplicate). Same sink rule as every data file: SD when mounted, else LittleFS.
//
// Each source owns only its line meaning: `fold` reduces one day-CSV line,
// `hasData` says whether the day produced anything, `rows` emits the weekly rows.
// The engine owns the day lifecycle, the storage sink, the locks and the names.
//
// Pure part (structs, ISO week, date suffix) is header-only so the adapters and
// the report builders can be tested on the host (tests/native/test_weekly_rollup).

#pragma once

#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

#define WEEKLY_ROLLUP_CATCHUP_DAYS 7
#define WEEKLY_ROLLUP_NAME_LEN     72
#define WEEKLY_ROLLUP_LINE_MAX     512
#define WEEKLY_ROLLUP_IO_TIMEOUT_MS 5000

struct WeeklyRollupSink {
    void* ctx;
    void (*put)(void* ctx, const char* text);
};

struct WeeklyRollupModule {
    const char* tag;        // weekly + day file tag: MODBUS, TDK, AMADA, IPG
    const char* header;     // weekly CSV header, no newline
    uint32_t    ctxSize;    // bytes of module accumulator, engine allocates it
    void      (*reset)(void* ctx);
    void      (*fold)(void* ctx, const char* line, size_t len);
    bool      (*hasData)(const void* ctx);
    void      (*rows)(void* ctx, const char* dateSuf, WeeklyRollupSink& out);
};

// ---- ISO-8601 week -----------------------------------------------------------
static inline bool weeklyRollupLeap(int y) {
    return (y % 4 == 0 && y % 100 != 0) || (y % 400 == 0);
}

static inline int weeklyRollupWeeksInYear(int y) {
    // 53 ISO weeks only when Jan 1 is a Thursday, or a leap year's Wednesday.
    const int p = (y + y / 4 - y / 100 + y / 400) % 7;
    return (p == 4 || (p == 3 && weeklyRollupLeap(y))) ? 53 : 52;
}

static inline void weeklyRollupIsoWeek(const struct tm& t, int& isoYear, int& isoWeek) {
    const int yday = t.tm_yday;                    // 0-based
    const int wday = (t.tm_wday + 6) % 7;          // Monday = 0
    int week = (yday - wday + 10) / 7;
    int year = t.tm_year + 1900;
    if (week < 1) {
        --year;
        week = weeklyRollupWeeksInYear(year);
    } else if (week > weeklyRollupWeeksInYear(year)) {
        ++year;
        week = 1;
    }
    isoYear = year;
    isoWeek = week;
}

// "/{sys}/{sys}_<TAG>_wk<NN>-<YYYY>.csv"
static inline void weeklyRollupFileName(const char* sys, const char* tag,
                                        int isoYear, int isoWeek,
                                        char* out, size_t cap) {
    snprintf(out, cap, "/%s/%s_%s_wk%02d-%04d.csv", sys, sys, tag, isoWeek, isoYear);
}

// "DD-MM-YYYY" (day-file suffix) of a local time_t.
static inline void weeklyRollupDateSuffix(time_t when, char* out, size_t cap) {
    struct tm t = {};
    localtime_r(&when, &t);
    snprintf(out, cap, "%02d-%02d-%04d", t.tm_mday, t.tm_mon + 1, t.tm_year + 1900);
}

// Parses "DD-MM-YYYY" into a local noon (noon keeps the ISO week stable across
// a DST boundary). Returns false for an out-of-range date.
static inline bool weeklyRollupParseDay(const char* dateSuf, struct tm* out) {
    int d = 0, m = 0, y = 0;
    if (!dateSuf || !out) return false;
    if (sscanf(dateSuf, "%d-%d-%d", &d, &m, &y) != 3) return false;
    if (d < 1 || d > 31 || m < 1 || m > 12 || y < 2024) return false;
    memset(out, 0, sizeof(*out));
    out->tm_mday = d;
    out->tm_mon = m - 1;
    out->tm_year = y - 1900;
    out->tm_hour = 12;
    out->tm_isdst = -1;
    mktime(out);
    return true;
}

// ---- engine (weekly_rollup.cpp + weekly_modules.cpp) -------------------------
// Streams one day CSV on the active sink, one line at a time (no full-file copy).
// Returns false when the day file is absent or the sink is unavailable.
bool weeklyRollupReadDay(const char* dayTag, const char* dateSuf,
                         void (*cb)(void* ctx, const char* line, size_t len),
                         void* ctx);

// True when a once-a-day close may run now: clock set, past the boot settle
// and outside the daily-reboot window (shared with the endurance CSV).
bool weeklyRollupCloseWindow(time_t now);

// Closes the previous days into every module's weekly file.
void weeklyRollupRun(const WeeklyRollupModule* mods, size_t count);

// Entry point called from the main loop; throttled internally.
void weeklyRollupTick();
