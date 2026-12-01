// email_day_sources.h — one resolver: day-email folder -> LittleFS roots.
//
// EMAILDAY/LOGDAY ask for a day folder in the SD layout ("/<sys>@DD-MM-YYYY",
// "/logs/log_DD-MM-YYYY") or in the volatile PSRAM layout ("/YYYY-MM-DD").
// The same day's data can live in MORE than one LittleFS root:
//   /data_fallback/<sys>  RS232/LPT bulk mirror (flash_fallback_store writers)
//   /<sys>                SD-layout day files written straight to LittleFS
//                         (TDK/IPG day CSVs via sd_layout::dayFile)
//   /logs/log_<date>      log mirror
//   /oee/...              OEE aggregates (incl. the day aggregate)
// Since the senders list every tier, a request must map to all of them: T52 had
// EMAILDAY resolve "/2026-12-01" to /data_fallback + /logs only, so a board
// whose day CSVs sat at /HomeE32 sent an empty email. One resolver feeds every
// reader (flashFbCollectEmailFiles, flashFbHasDataForDate, storageListFiles).
//
// Pure / host-testable (String only): tests/native/test_email_day_sources.cpp.
#pragma once

#include <Arduino.h>

// Keep in sync with the writers in flash_fallback_store.h (single source).
#define EMAIL_DAY_FALLBACK_ROOT "/data_fallback"
#define EMAIL_DAY_OEE_ROOT      "/oee"
#define EMAIL_DAY_LOG_ROOT      "/logs"
#define EMAIL_DAY_SENSOR_ROOT   "/sensor_history"
#define EMAIL_DAY_MAX_SOURCES   3

struct EmailDaySource {
    String dir;
    String filter; // day token the file name must contain ("" = any)
    bool bulk;     // overlaps the hot tier (SD/VFS): only when includeBulk
};

// YYYY-MM-DD -> DD-MM-YYYY (every day file name carries DD-MM-YYYY).
static inline String emailDayIsoToBr(const String& iso) {
    if (iso.length() >= 10 && iso.charAt(4) == '-' && iso.charAt(7) == '-') {
        return iso.substring(8, 10) + "-" + iso.substring(5, 7) + "-" + iso.substring(0, 4);
    }
    return iso;
}

// Arduino String::startsWith is absent from the native stub; indexOf is on both.
static inline bool emailDayPathStartsWith(const String& path, const char* prefix) {
    return prefix && prefix[0] && path.indexOf(prefix) == 0;
}

// Resolve one day-email request into the LittleFS directories to scan.
// sysBase: configured SD/system folder name (used for the volatile layout;
//          empty -> "SD_LOG", same default as the SD writers).
// Returns the number of entries written to out[0..maxOut) (never more than
// EMAIL_DAY_MAX_SOURCES). Every caller allocates the full array.
static inline int emailDayResolveSources(const String& folderPath, const String& dateFilter,
                                         const String& sysBase,
                                         EmailDaySource* out, int maxOut) {
    if (!out || maxOut <= 0) return 0;

    String fp = folderPath;
    String filter = dateFilter;
    // Callers sometimes pass the raw "/base@DD-MM-YYYY" form: split it here.
    int atPos = fp.indexOf('@');
    if (atPos >= 0) {
        if (filter.isEmpty()) filter = fp.substring(atPos + 1);
        fp = fp.substring(0, atPos);
    }
    while (fp.length() > 1 && fp.charAt(fp.length() - 1) == '/') {
        fp = fp.substring(0, fp.length() - 1);
    }
    if (fp.length() == 0) return 0;

    int n = 0;
    auto add = [&](const String& dir, const String& f, bool bulk) {
        if (n >= maxOut) return;
        out[n].dir = dir;
        out[n].filter = f;
        out[n].bulk = bulk;
        n++;
    };

    // Log mirror: identical layout.
    if (emailDayPathStartsWith(fp, EMAIL_DAY_LOG_ROOT)) {
        add(fp, filter, true);
        return n;
    }
    // OEE mirror: never overlaps the hot tier.
    if (emailDayPathStartsWith(fp, EMAIL_DAY_OEE_ROOT)) {
        add(fp, filter, false);
        return n;
    }
    // Bulk fallback mirror: identical layout.
    if (emailDayPathStartsWith(fp, EMAIL_DAY_FALLBACK_ROOT)) {
        add(fp, filter, true);
        return n;
    }
    // Sensor history + the day's OEE aggregate (another root, never overlaps).
    if (emailDayPathStartsWith(fp, EMAIL_DAY_SENSOR_ROOT)) {
        add(fp, "", false);
        String tail = fp.substring(String(EMAIL_DAY_SENSOR_ROOT).length());
        if (tail.length() > 0 && tail.charAt(0) == '/') tail = tail.substring(1);
        int sl = tail.indexOf('/');
        String dayIso = (sl >= 0) ? tail.substring(0, sl) : tail;
        if (dayIso.length() >= 10) {
            add(String(EMAIL_DAY_OEE_ROOT), emailDayIsoToBr(dayIso), false);
        }
        return n;
    }
    // Volatile storage layout: "/YYYY-MM-DD" (PSRAM VFS today folder). The SD
    // layout folder for the same day is part of the request, so a no-SD board
    // finds its day files wherever the writer put them.
    if (fp.length() == 11 && fp.charAt(0) == '/' && fp.charAt(5) == '-' && fp.charAt(8) == '-') {
        String sys = sysBase;
        if (sys.length() == 0) sys = "SD_LOG";
        String day = filter;
        if (day.length() == 0) day = emailDayIsoToBr(fp.substring(1));
        add(String(EMAIL_DAY_FALLBACK_ROOT) + "/" + sys, day, true);
        add(String(EMAIL_DAY_LOG_ROOT) + "/log_" + day, "", true);
        add("/" + sys, day, true);
        return n;
    }
    // SD layout: "/<sys>" or "/<sys>/<source>_<date>". Both the bulk mirror and
    // the SD-layout root on LittleFS can hold the day's files.
    String base = fp;
    if (base.indexOf("/") == 0) base = base.substring(1);
    int sl = base.indexOf('/');
    if (sl > 0) base = base.substring(0, sl);
    if (base.length() == 0) return n;
    add(String(EMAIL_DAY_FALLBACK_ROOT) + "/" + base, filter, true);
    // The SD-layout copy is only scanned with a day token: an unfiltered
    // "/<sys>" would attach every day in the folder, not the requested one.
    if (filter.length() > 0) {
        add("/" + base, filter, true);
    }
    return n;
}
