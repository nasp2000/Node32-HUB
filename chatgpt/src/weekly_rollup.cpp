// weekly_rollup.cpp — day CSV -> ISO-week file, shared by Modbus/TDK/Amada/IPG.
//
// The engine owns everything that must be identical for every source: the
// once-a-day close, the 7-day catch-up, the reboot guard, the boot settle, the
// per-date idempotency scan, the SD/LittleFS sink and the locks. A source only
// decides what one line means and what one weekly row looks like.

#include "weekly_rollup.h"

#include "feature_flags.h"
#if ENABLE_MODBUS==1 || ENABLE_TDK_LAMBDA==1 || ENABLE_IPG_LASER==1 || ENABLE_RS232==1

#include <Arduino.h>
#include <esp_heap_caps.h>
#include <stdlib.h>
#include <time.h>

#include "ConfigManager.h"
#include "config_manager_runtime.h"
#include "littlefs_manager.h"
#include "sd_layout.h"
#include "sdcard.h"
#include "storage_paths.h"

#define WEEKLY_ROLLUP_REBOOT_GUARD_MIN 10
#define WEEKLY_ROLLUP_BOOT_SETTLE_S    120
#define WEEKLY_ROLLUP_RETRY_MS         60000UL

// No-SD builds only have the LittleFS mirror: keep the same code path without
// referencing SD_MMC/sdMutex at all.
#if ENABLE_SDCARD==1
static inline bool _useSd() { return sdcardShouldUseSD(); }
static inline bool _sdLock() { return sdMutexLock(pdMS_TO_TICKS(WEEKLY_ROLLUP_IO_TIMEOUT_MS)); }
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

static char s_doneDay[11] = {0};   // today's close already completed
static uint32_t s_lastTryMs = 0;

static String _sysName() {
    String sys = configManager.getSdcardName();
    if (sys.isEmpty()) sys = configManager.getSystemName();
    if (sys.isEmpty()) sys = "SD_LOG";
    return sys;
}

// The close must never race a configured daily reboot.
static bool _nearDailyReboot(const struct tm& now) {
    const int nowMin = now.tm_hour * 60 + now.tm_min;
    for (int i = 1; i <= 2; ++i) {
        String hhmm;
        bool enabled = false;
        if (!configManager.getDailyRebootSlot(i, hhmm, enabled) || !enabled) continue;
        int h = 0, m = 0;
        if (sscanf(hhmm.c_str(), "%d:%d", &h, &m) != 2) continue;
        int slot = h * 60 + m;
        int diff = abs(nowMin - slot);
        if (diff > 720) diff = 1440 - diff;   // wrap around midnight
        if (diff <= WEEKLY_ROLLUP_REBOOT_GUARD_MIN) return true;
    }
    return false;
}

// Block-buffered line stream (one File.read per 256 B): a day CSV can be several
// MB and per-char reads would hold the caller for far longer than needed.
static void _forEachLine(File& f, void (*cb)(void*, const char*, size_t), void* ctx) {
    char line[WEEKLY_ROLLUP_LINE_MAX];
    size_t n = 0;
    uint8_t buf[256];
    while (true) {
        const int got = f.read(buf, sizeof(buf));
        if (got <= 0) break;
        for (int i = 0; i < got; ++i) {
            const char c = (char)buf[i];
            if (c == '\n') {
                line[n] = '\0';
                if (n) cb(ctx, line, n);
                n = 0;
            } else if (n < sizeof(line) - 1) {
                line[n++] = c;
            }
        }
    }
    if (n) { line[n] = '\0'; cb(ctx, line, n); }
}

bool weeklyRollupReadDay(const char* dayTag, const char* dateSuf,
                         void (*cb)(void* ctx, const char* line, size_t len),
                         void* ctx) {
    if (!dayTag || !dateSuf || !cb) return false;
    const String sys = _sysName();
    const String rel = sd_layout::dayDataFile(sys, dayTag, String(dateSuf), "csv");
    const bool useSd = _useSd();
    if (!useSd && (!littlefsBegin() || !littlefsMounted())) return false;
    const String path = useSd ? rel : storageOnLittleFs(rel);

    if (useSd) {
        if (!_sdLock()) return false;
        if (!_sdExists(rel.c_str())) { _sdUnlock(); return false; }
    } else {
        if (!lfsMutexLock(pdMS_TO_TICKS(WEEKLY_ROLLUP_IO_TIMEOUT_MS))) return false;
        if (!LittleFS.exists(path.c_str())) { lfsMutexUnlock(); return false; }
    }
    File f = useSd ? _sdOpen(path.c_str(), FILE_READ) : LittleFS.open(path.c_str(), "r");
    if (!f) { if (useSd) _sdUnlock(); else lfsMutexUnlock(); return false; }
    _forEachLine(f, cb, ctx);
    f.close();
    if (useSd) _sdUnlock(); else lfsMutexUnlock();
    return true;
}

struct WeeklyScanCtx { const char* date; size_t len; bool found; };

static void _scanDateLine(void* p, const char* line, size_t) {
    WeeklyScanCtx* sc = (WeeklyScanCtx*)p;
    if (!sc->found && strncmp(line, sc->date, sc->len) == 0) sc->found = true;
}

// 1 = the weekly file already carries this date, 0 = it does not, -1 = I/O error.
static int _weeklyHasDate(const String& weekRel, const char* dateSuf) {
    const bool useSd = _useSd();
    const String path = useSd ? weekRel : storageOnLittleFs(weekRel);
    if (useSd) {
        if (!_sdLock()) return -1;
    } else {
        if (!lfsMutexLock(pdMS_TO_TICKS(WEEKLY_ROLLUP_IO_TIMEOUT_MS))) return -1;
    }
    File f = useSd ? _sdOpen(path.c_str(), FILE_READ) : LittleFS.open(path.c_str(), "r");
    if (!f) {
        if (useSd) _sdUnlock(); else lfsMutexUnlock();
        return 0;   // absent: start a new file
    }
    WeeklyScanCtx scan = {dateSuf, strlen(dateSuf), false};
    _forEachLine(f, _scanDateLine, &scan);
    const bool found = scan.found;
    f.close();
    if (useSd) _sdUnlock(); else lfsMutexUnlock();
    return found ? 1 : 0;
}

static void* _allocCtx(uint32_t size) {
    void* p = heap_caps_calloc(1, size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (!p) p = calloc(1, size);
    return p;
}

struct RollupFileSink { File* f; };

static void _sinkPut(void* ctx, const char* text) {
    RollupFileSink* s = (RollupFileSink*)ctx;
    if (s && s->f) s->f->print(text);
}

// 1 = date represented (written now or already there), 0 = no day file,
// 2 = day file present but nothing to aggregate, -1 = I/O error.
static int _writeDay(const WeeklyRollupModule& mod, const char* dateSuf) {
    struct tm day = {};
    if (!weeklyRollupParseDay(dateSuf, &day)) return 0;
    int isoYear = 0, isoWeek = 0;
    weeklyRollupIsoWeek(day, isoYear, isoWeek);

    const String sys = _sysName();
    char name[WEEKLY_ROLLUP_NAME_LEN];
    weeklyRollupFileName(sys.c_str(), mod.tag, isoYear, isoWeek, name, sizeof(name));
    const String weekRel(name);
    const bool useSd = _useSd();
    if (!useSd && (!littlefsBegin() || !littlefsMounted())) return -1;

    const int present = _weeklyHasDate(weekRel, dateSuf);
    if (present > 0) return 1;
    if (present < 0) return -1;

    void* ctx = _allocCtx(mod.ctxSize);
    if (!ctx) return -1;
    mod.reset(ctx);
    const bool opened = weeklyRollupReadDay(mod.tag, dateSuf, mod.fold, ctx);
    if (!opened) { free(ctx); return 0; }
    if (!mod.hasData(ctx)) { free(ctx); return 2; }

    if (useSd) {
        if (!_sdLock()) { free(ctx); return -1; }
    } else {
        if (!lfsMutexLock(pdMS_TO_TICKS(WEEKLY_ROLLUP_IO_TIMEOUT_MS))) { free(ctx); return -1; }
    }

    const String path = useSd ? weekRel : storageOnLittleFs(weekRel);
    if (!useSd) {
        const int slash = path.lastIndexOf('/');
        if (slash > 0) {
            const String dir = path.substring(0, slash);
            if (!LittleFS.exists(STORAGE_DATA_ROOT)) LittleFS.mkdir(STORAGE_DATA_ROOT);
            if (!LittleFS.exists(dir.c_str())) LittleFS.mkdir(dir.c_str());
        }
    }
    if (useSd) {
        const int slash = weekRel.lastIndexOf('/');
        if (slash > 0) {
            const String dir = weekRel.substring(0, slash);
            if (!_sdExists(dir.c_str())) { _sdLock(); _sdMkdir(dir.c_str()); _sdUnlock(); }
        }
    }
    const bool isNew = useSd ? !_sdExists(weekRel.c_str())
                             : !LittleFS.exists(path.c_str());
    File f = useSd ? _sdOpen(path.c_str(), isNew ? FILE_WRITE : FILE_APPEND)
                   : LittleFS.open(path.c_str(), FILE_APPEND);
    if (!f) {
        if (useSd) _sdUnlock(); else lfsMutexUnlock();
        free(ctx);
        return -1;
    }
    if (isNew || f.size() == 0) f.println(mod.header);
    RollupFileSink fileSink{&f};
    WeeklyRollupSink out{&fileSink, _sinkPut};
    mod.rows(ctx, dateSuf, out);
    f.flush();
    f.close();

    if (useSd) _sdUnlock(); else lfsMutexUnlock();
    free(ctx);
    return 1;
}

bool weeklyRollupCloseWindow(time_t now) {
    if (!sd_layout::clockReady(now)) return false;
    if (millis() < (uint32_t)WEEKLY_ROLLUP_BOOT_SETTLE_S * 1000UL) return false;
    struct tm t = {};
    localtime_r(&now, &t);
    return !_nearDailyReboot(t);
}

void weeklyRollupRun(const WeeklyRollupModule* mods, size_t count) {
    if (!mods || count == 0) return;
    const time_t now = time(nullptr);
    if (!weeklyRollupCloseWindow(now)) return;

    char today[11];
    weeklyRollupDateSuffix(now, today, sizeof(today));
    if (strncmp(s_doneDay, today, sizeof(s_doneDay)) == 0) return;

    if (s_lastTryMs && (millis() - s_lastTryMs) < WEEKLY_ROLLUP_RETRY_MS) return;
    s_lastTryMs = millis();

    bool anyError = false;
    // Oldest first: after a multi-day catch-up the file stays chronological.
    for (int back = WEEKLY_ROLLUP_CATCHUP_DAYS; back >= 1; --back) {
        char dateSuf[11];
        weeklyRollupDateSuffix(now - (time_t)back * 86400, dateSuf, sizeof(dateSuf));
        for (size_t i = 0; i < count; ++i) {
            const int r = _writeDay(mods[i], dateSuf);
            if (r < 0) anyError = true;
        }
    }
    if (!anyError) snprintf(s_doneDay, sizeof(s_doneDay), "%s", today);
}

#else

bool weeklyRollupReadDay(const char*, const char*,
                         void (*)(void*, const char*, size_t), void*) { return false; }

bool weeklyRollupCloseWindow(time_t) { return false; }

void weeklyRollupRun(const WeeklyRollupModule*, size_t) {}

#endif
