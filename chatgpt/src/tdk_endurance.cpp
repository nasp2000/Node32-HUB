// tdk_endurance.cpp — endurance run CSV writer (daily averages only).
//
// One row per day, appended at the day close (after midnight, same quiet window
// as the weekly rollup) and one final partial row when the run stops or the
// target is reached. Writes are one line per day; there is no ring, no heap
// aggregation and no second file: the averages come from the TDK day CSV.
//
// File: /{sys}/endurance.<name>.<start DD-MM-YYYY>.csv (SD else LittleFS).

#include "tdk_endurance.h"
#include "tdk_lambda.h"   // tdkLambdaCsvFlushNow(): averages read the file, not the buffer

#include "feature_flags.h"
#if ENABLE_TDK_LAMBDA==1

#include <Arduino.h>
#include <string.h>
#include <time.h>

#include "ConfigManager.h"
#include "config_manager_runtime.h"
#include "littlefs_manager.h"
#include "log.h"
#include "sd_layout.h"
#include "sdcard.h"
#include "storage_paths.h"
#include "tdk_lambda.h"
#include "weekly_rollup.h"

#define TDK_END_RETRY_MS 60000UL

#if ENABLE_SDCARD==1
static inline bool _useSd() { return sdcardShouldUseSD(); }
static inline bool _sdLock() { return sdMutexLock(pdMS_TO_TICKS(5000)); }
static inline void _sdUnlock() { sdMutexUnlock(); }
static inline bool _sdExists(const char* p) { return SD_MMC.exists(p); }
static inline File _sdOpen(const char* p, const char* mode) { return SD_MMC.open(p, mode); }
static inline bool _sdMkdir(const char* p) { return SD_MMC.mkdir(p); }
#else
static inline bool _useSd() { return false; }
static inline bool _sdLock() { return false; }
static inline void _sdUnlock() {}
static inline bool _sdExists(const char*) { return false; }
static inline File _sdOpen(const char*, const char*) { return File(); }
static inline bool _sdMkdir(const char*) { return false; }
#endif

static TdkWeekCtx s_agg;   // BSS, reused per day (no heap)

// Web Stop/Reset and the loop tick can both write; one mutex, no shared-state race.
static SemaphoreHandle_t s_mtx = nullptr;
static portMUX_TYPE s_mtxInit = portMUX_INITIALIZER_UNLOCKED;

static bool _endLock() {
    if (!s_mtx) {
        portENTER_CRITICAL(&s_mtxInit);
        if (!s_mtx) s_mtx = xSemaphoreCreateRecursiveMutex();
        portEXIT_CRITICAL(&s_mtxInit);
    }
    return s_mtx && xSemaphoreTakeRecursive(s_mtx, pdMS_TO_TICKS(5000)) == pdTRUE;
}

static void _endUnlock() {
    if (s_mtx) xSemaphoreGiveRecursive(s_mtx);
}

static void _sysName(char* out, size_t cap) {
    String s = configManager.getSdcardName();
    if (s.isEmpty()) s = configManager.getSystemName();
    if (s.isEmpty()) s = "SD_LOG";
    snprintf(out, cap, "%s", s.c_str());
}

static time_t _dayStart(time_t t) {
    struct tm x = {};
    localtime_r(&t, &x);
    x.tm_hour = 0;
    x.tm_min = 0;
    x.tm_sec = 0;
    x.tm_isdst = -1;
    return mktime(&x);
}

static time_t _lineTs(const char* line) {
    int Y = 0, M = 0, D = 0, h = 0, m = 0, s = 0;
    if (sscanf(line, "%d-%d-%d %d:%d:%d", &Y, &M, &D, &h, &m, &s) != 6) return (time_t)-1;
    struct tm t = {};
    t.tm_year = Y - 1900;
    t.tm_mon = M - 1;
    t.tm_mday = D;
    t.tm_hour = h;
    t.tm_min = m;
    t.tm_sec = s;
    t.tm_isdst = -1;
    return mktime(&t);
}

struct EndFilter { time_t from, to; };

static void _endDayLine(void* p, const char* line, size_t len) {
    EndFilter* f = (EndFilter*)p;
    // DAILY_TOTAL belongs to the previous day and lives in this file at rollover:
    // _endTotalLine reads it from the next file with the date check, so skip it
    // here to avoid counting yesterday's poll_fail in today's row.
    if (line && len >= 13 && strncmp(line, "# DAILY_TOTAL", 13) == 0) return;
    const time_t ts = _lineTs(line);
    if (ts == (time_t)-1 || (ts >= f->from && ts <= f->to)) tdkWeekFold(&s_agg, line, len);
}

// DAILY_TOTAL is appended to the NEXT day's file at rollover but names this day,
// so its poll_fail is picked from there (only that one line).
struct EndTotalFilter { int dayKey; };   // YYYYMMDD

static void _endTotalLine(void* p, const char* line, size_t len) {
    if (!line || len < 13 || strncmp(line, "# DAILY_TOTAL", 13) != 0) return;
    const char* d = line + 13;
    while (*d == ' ') ++d;
    int y = 0, m = 0, dd = 0;
    if (sscanf(d, "%d-%d-%d", &y, &m, &dd) != 3) return;
    if (y * 10000 + m * 100 + dd != ((EndTotalFilter*)p)->dayKey) return;
    tdkWeekFold(&s_agg, line, len);
}

// 0 = day CSV absent/unavailable, 1 = aggregated, 2 = present but no samples.
// Uses the shared block-buffered reader (a day CSV can be several MB).
static int _readDay(const char* dateSuf, time_t from, time_t to) {
    (void)tdkLambdaCsvFlushNow();   // the averages read the file, not the 30-min buffer
    tdkWeekReset(&s_agg);
    const int sec = configManager.getTdkLambdaPollSec();
    const int every = configManager.getTdkLambdaCsvEvery();
    s_agg.expectedMs = (uint32_t)(sec > 0 ? sec : 60) * 1000UL *
                       (uint32_t)(every > 0 ? every : 1);
    EndFilter f = {from, to};
    if (!weeklyRollupReadDay("TDK", dateSuf, _endDayLine, &f)) return 0;
    return s_agg.has ? 1 : 2;
}

// Builds the run file path on the active sink. Returns false when unavailable.
static bool _runPath(const char* label, time_t runStart, bool& useSd,
                     char* rel, size_t relCap, char* path, size_t pathCap) {
    char sys[40];
    _sysName(sys, sizeof(sys));
    char runDate[11];
    weeklyRollupDateSuffix(runStart, runDate, sizeof(runDate));
    tdkEndFileName(sys, label, runDate, rel, relCap);
    useSd = _useSd();
    if (!useSd && (!littlefsBegin() || !littlefsMounted())) return false;
    if (useSd) snprintf(path, pathCap, "%s", rel);
    else snprintf(path, pathCap, "%s%s", STORAGE_DATA_ROOT, rel);
    return true;
}

// 1 = the run file already carries this date, 0 = it does not, -1 = I/O error.
// Checked before reading a multi-MB day CSV; an error aborts the write so a
// transient lock failure can never append a duplicate row.
static int _hasRow(const char* label, time_t runStart, const char* dateSuf) {
    char rel[128], path[160];
    bool useSd = false;
    if (!_runPath(label, runStart, useSd, rel, sizeof(rel), path, sizeof(path))) return -1;
    if (useSd) {
        if (!_sdLock()) return -1;
    } else {
        if (!lfsMutexLock(pdMS_TO_TICKS(5000))) return -1;
    }
    File f = useSd ? _sdOpen(path, FILE_READ) : LittleFS.open(path, "r");
    bool found = false;
    if (f) {
        const size_t len = strlen(dateSuf);
        char line[WEEKLY_ROLLUP_LINE_MAX];
        size_t n = 0;
        while (f.available()) {
            const int c = f.read();
            if (c < 0) break;
            if (c != '\n' && n < sizeof(line) - 1) { line[n++] = (char)c; continue; }
            line[n] = '\0';
            if (n && strncmp(line, dateSuf, len) == 0) found = true;
            n = 0;
            if (found) break;
        }
        f.close();
    }
    if (useSd) _sdUnlock(); else lfsMutexUnlock();
    return found ? 1 : 0;
}

// Appends one row, unless the file already carries that date (idempotent).
static bool _appendRow(const char* label, time_t runStart, const char* row) {
    char rel[128], path[160];
    bool useSd = false;
    if (!_runPath(label, runStart, useSd, rel, sizeof(rel), path, sizeof(path))) return false;

    if (useSd) {
        if (!_sdLock()) return false;
    } else {
        if (!lfsMutexLock(pdMS_TO_TICKS(5000))) return false;
        char sys[40];
        _sysName(sys, sizeof(sys));
        char dir[64];
        snprintf(dir, sizeof(dir), "%s/%s", STORAGE_DATA_ROOT, sys);
        if (!LittleFS.exists(STORAGE_DATA_ROOT)) LittleFS.mkdir(STORAGE_DATA_ROOT);
        if (!LittleFS.exists(dir)) LittleFS.mkdir(dir);
    }

    if (useSd) {
        const char* slash = strrchr(rel, '/');
        if (slash && slash != rel) {
            char dir[128];
            const size_t dirLen = (size_t)(slash - rel);
            if (dirLen < sizeof(dir)) {
                memcpy(dir, rel, dirLen);
                dir[dirLen] = '\0';
                if (!_sdExists(dir)) { _sdLock(); _sdMkdir(dir); _sdUnlock(); }
            }
        }
    }
    const bool isNew = useSd ? !_sdExists(path) : !LittleFS.exists(path);
    File f = useSd ? _sdOpen(path, isNew ? FILE_WRITE : FILE_APPEND)
                   : LittleFS.open(path, FILE_APPEND);
    if (!f) {
        if (useSd) _sdUnlock(); else lfsMutexUnlock();
        return false;
    }
    if (f.size() == 0) f.println(TDK_END_HEADER);
    f.print(row);
    f.flush();
    f.close();
    if (useSd) _sdUnlock(); else lfsMutexUnlock();
    return true;
}

// 0 = no row (day outside the run or no day CSV), 1 = row written/present,
// 2 = day CSV present but nothing to aggregate.
static int _writeDay(const char* label, time_t runStart, time_t runEnd, time_t dayRef) {
    if (!_endLock()) return 0;
    const time_t dayStart = _dayStart(dayRef);
    const time_t dayEnd = _dayStart(dayRef + 86400);
    if (dayEnd <= runStart || dayStart >= runEnd) { _endUnlock(); return 0; }
    const time_t from = runStart > dayStart ? runStart : dayStart;
    const time_t to = runEnd < dayEnd ? runEnd : dayEnd;
    if (to <= from) { _endUnlock(); return 0; }

    char dateSuf[11];
    weeklyRollupDateSuffix(dayStart, dateSuf, sizeof(dateSuf));
    const int has = _hasRow(label, runStart, dateSuf);
    if (has < 0) { _endUnlock(); return 0; }
    if (has == 1) { _endUnlock(); return 1; }
    const int r = _readDay(dateSuf, from, to);
    if (r == 0) { _endUnlock(); return 0; }
    if (r == 2) { _endUnlock(); return 2; }

    int dd = 0, mm = 0, yy = 0;
    if (sscanf(dateSuf, "%d-%d-%d", &dd, &mm, &yy) == 3) {
        char nextSuf[11];
        weeklyRollupDateSuffix(dayStart + 86400, nextSuf, sizeof(nextSuf));
        EndTotalFilter tf = { yy * 10000 + mm * 100 + dd };
        (void)weeklyRollupReadDay("TDK", nextSuf, _endTotalLine, &tf);
    }

    char row[384];
    if (tdkEndRow(row, sizeof(row), dateSuf, (double)(to - from) / 3600.0, s_agg,
                  (double)configManager.getTdkLambdaKwhPrice()) <= 0) {
        _endUnlock();
        return 2;
    }
    const bool ok = _appendRow(label, runStart, row);
    _endUnlock();
    return ok ? 1 : 0;
}

bool tdkEnduranceFileExists(const char* label, long runStart) {
    char rel[128], path[160];
    bool useSd = false;
    if (runStart <= 0 || !_runPath(label, (time_t)runStart, useSd, rel, sizeof(rel),
                                   path, sizeof(path))) return false;
    if (useSd) {
        if (!_sdLock()) return false;
        const bool found = _sdExists(path);
        _sdUnlock();
        return found;
    }
    if (!lfsMutexLock(pdMS_TO_TICKS(5000))) return false;
    const bool found = LittleFS.exists(path);
    lfsMutexUnlock();
    return found;
}

bool tdkEnduranceCanStart(const char* label, size_t len, const char** why) {
    if (why) *why = nullptr;
    if (!tdkEndLabelValid(label, len)) {
        if (why) *why = "Use 8 to 10 letters or digits (- and _ allowed).";
        return false;
    }
    const time_t now = time(nullptr);
    if (!sd_layout::clockReady(now)) {
        if (why) *why = "Set the clock (NTP or date/time) before starting.";
        return false;
    }
    if (tdkEnduranceFileExists(label, (long)now)) {
        if (why) *why = "A CSV for this name and date already exists. Choose another name.";
        return false;
    }
    return true;
}

bool tdkEnduranceFinalize(long runStart, long runEnd) {
    if (runStart <= 0) return true;
    const String label = configManager.getTdkLambdaEnduranceLabel();
    if (!tdkEndLabelValid(label.c_str(), label.length())) return true;   // legacy run: nothing to name
    const time_t end = runEnd > 0 ? (time_t)runEnd : time(nullptr);
    if (end <= (time_t)runStart) return true;

    bool ok = true;
    for (int back = WEEKLY_ROLLUP_CATCHUP_DAYS; back >= 0; --back) {
        const time_t ref = end - (time_t)back * 86400;
        (void)_writeDay(label.c_str(), (time_t)runStart, end, ref);   // skips days outside the run
    }
    return ok;
}

void tdkEnduranceTick() {
    const long start = configManager.getTdkLambdaEnduranceStartTs();
    if (start <= 0) return;
    const time_t now = time(nullptr);
    if (!weeklyRollupCloseWindow(now)) return;

    const String label = configManager.getTdkLambdaEnduranceLabel();
    if (!tdkEndLabelValid(label.c_str(), label.length())) return;

    const int targetH = configManager.getTdkLambdaEnduranceTargetH();
    const time_t targetEnd = targetH > 0 ? (time_t)start + (time_t)targetH * 3600 : 0;
    if (targetEnd > 0 && now >= targetEnd) {
        (void)tdkEnduranceFinalize(start, (long)targetEnd);
        tdkLambdaSetEndurance(targetH, 0);
        sendVirtualMessage(F("TDK endurance: target reached, CSV closed"), INFO);
        return;
    }

    static char s_doneDay[11] = {0};
    char today[11];
    weeklyRollupDateSuffix(now, today, sizeof(today));
    if (strncmp(s_doneDay, today, sizeof(s_doneDay)) == 0) return;

    static uint32_t s_lastTryMs = 0;
    if (s_lastTryMs && (millis() - s_lastTryMs) < TDK_END_RETRY_MS) return;
    s_lastTryMs = millis();

    for (int back = WEEKLY_ROLLUP_CATCHUP_DAYS; back >= 1; --back) {
        const time_t ref = now - (time_t)back * 86400;
        (void)_writeDay(label.c_str(), (time_t)start, now, ref);   // skips days before the run
    }
    snprintf(s_doneDay, sizeof(s_doneDay), "%s", today);
}

#endif  // ENABLE_TDK_LAMBDA==1
