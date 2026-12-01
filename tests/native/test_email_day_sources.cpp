#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest.h"

// Compile the REAL production resolver — the single mapping the day-email
// readers use (flashFbCollectEmailFiles / flashFbHasDataForDate).
// Storage standard (UID368): LittleFS keeps the SD tree under /data
// (storage_paths.h), so every source resolves to exactly one /data directory.
#include "Arduino.h"
#include "email_day_sources.h"

static EmailDaySource src[EMAIL_DAY_MAX_SOURCES];

TEST_CASE("ISO day token converts to the day-file token, others pass through") {
    CHECK(emailDayIsoToBr(String("2026-12-01")) == String("01-12-2026"));
    CHECK(emailDayIsoToBr(String("30-11-2026")) == String("30-11-2026"));
    CHECK(emailDayIsoToBr(String("")) == String(""));
}

TEST_CASE("SD-layout dated request resolves the one /data/<sys> root") {
    // T52: the CSVs live at /<sys>/ (sd_layout::dayFile) and appear on LittleFS
    // as /data/<sys>/... — one root, one filter.
    int n = emailDayResolveSources(String("/HomeE32@30-11-2026"), String(""), String("HomeE32"),
                                   src, EMAIL_DAY_MAX_SOURCES);
    CHECK(n == 1);
    CHECK(src[0].dir == String("/data/HomeE32"));
    CHECK(src[0].filter == String("30-11-2026"));
    CHECK(src[0].bulk == true);
}

TEST_CASE("volatile today folder resolves the sys root and the log mirror") {
    int n = emailDayResolveSources(String("/2026-12-01"), String(""), String("HomeE32"),
                                   src, EMAIL_DAY_MAX_SOURCES);
    CHECK(n == 2);
    CHECK(src[0].dir == String("/data/HomeE32"));
    CHECK(src[0].filter == String("01-12-2026"));
    CHECK(src[1].dir == String("/data/logs/log_01-12-2026"));
    CHECK(src[1].filter == String(""));
}

TEST_CASE("an explicit date filter wins over the one encoded in the path") {
    int n = emailDayResolveSources(String("/2026-12-01@30-11-2026"), String("29-11-2026"),
                                   String("HomeE32"), src, EMAIL_DAY_MAX_SOURCES);
    CHECK(n == 2);
    CHECK(src[0].filter == String("29-11-2026"));
    CHECK(src[1].dir == String("/data/logs/log_29-11-2026"));
}

TEST_CASE("log folder stays on its own path under /data, unfiltered") {
    int n = emailDayResolveSources(String("/logs/log_01-12-2026"), String(""), String("HomeE32"),
                                   src, EMAIL_DAY_MAX_SOURCES);
    CHECK(n == 1);
    CHECK(src[0].dir == String("/data/logs/log_01-12-2026"));
    CHECK(src[0].filter == String(""));
    CHECK(src[0].bulk == true);
}

TEST_CASE("an already rooted /data request passes through") {
    CHECK(emailDayResolveSources(String("/data/HomeE32"), String("01-12-2026"),
                                 String("HomeE32"), src, EMAIL_DAY_MAX_SOURCES) == 1);
    CHECK(src[0].dir == String("/data/HomeE32"));
    CHECK(src[0].bulk == true);
}

TEST_CASE("sensor history also resolves the day OEE aggregate in the sys root") {
    int n = emailDayResolveSources(String("/sensor_history/2026-12-01"), String(""),
                                   String("HomeE32"), src, EMAIL_DAY_MAX_SOURCES);
    CHECK(n == 2);
    CHECK(src[0].dir == String("/data/sensor_history/2026-12-01"));
    CHECK(src[0].filter == String(""));
    CHECK(src[0].bulk == false);
    CHECK(src[1].dir == String("/data/HomeE32"));
    CHECK(src[1].filter == String("01-12-2026"));
    CHECK(src[1].bulk == false);
}

TEST_CASE("an undated SD-layout folder never dumps every day of the root") {
    int n = emailDayResolveSources(String("/HomeE32"), String(""), String("HomeE32"),
                                   src, EMAIL_DAY_MAX_SOURCES);
    CHECK(n == 1);
    CHECK(src[0].dir == String("/data/HomeE32"));
    CHECK(src[0].filter == String(""));
}

TEST_CASE("trailing slashes and embedded sys folders normalize to one root") {
    int n = emailDayResolveSources(String("/HomeE32/RS232_01-12-2026/"), String("01-12-2026"),
                                   String("HomeE32"), src, EMAIL_DAY_MAX_SOURCES);
    CHECK(n == 1);
    CHECK(src[0].dir == String("/data/HomeE32"));
    CHECK(src[0].filter == String("01-12-2026"));
}

TEST_CASE("empty sys falls back to SD_LOG and guards are honoured") {
    int n = emailDayResolveSources(String("/2026-12-01"), String(""), String(""),
                                   src, EMAIL_DAY_MAX_SOURCES);
    CHECK(n == 2);
    CHECK(src[0].dir == String("/data/SD_LOG"));

    CHECK(emailDayResolveSources(String(""), String(""), String("HomeE32"),
                                 src, EMAIL_DAY_MAX_SOURCES) == 0);
    CHECK(emailDayResolveSources(String("/2026-12-01"), String(""), String("HomeE32"),
                                 nullptr, EMAIL_DAY_MAX_SOURCES) == 0);
    CHECK(emailDayResolveSources(String("/2026-12-01"), String(""), String("HomeE32"),
                                 src, 1) == 1); // clamped, never overruns
}
