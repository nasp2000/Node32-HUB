#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest.h"

// Compile the REAL production resolver — the single mapping the day-email
// readers use (flashFbCollectEmailFiles / flashFbHasDataForDate).
#include "Arduino.h"
#include "email_day_sources.h"

static EmailDaySource src[EMAIL_DAY_MAX_SOURCES];

TEST_CASE("ISO day token converts to the day-file token, others pass through") {
    CHECK(emailDayIsoToBr(String("2026-12-01")) == String("01-12-2026"));
    CHECK(emailDayIsoToBr(String("30-11-2026")) == String("30-11-2026"));
    CHECK(emailDayIsoToBr(String("")) == String(""));
}

TEST_CASE("SD-layout dated request reaches the SD-layout root as well as the mirror") {
    // T52: the board's day CSVs were at /HomeE32 (written by sd_layout::dayFile)
    // while only /data_fallback was scanned -> "no files" and no email.
    int n = emailDayResolveSources(String("/HomeE32@30-11-2026"), String(""), String("HomeE32"),
                                   src, EMAIL_DAY_MAX_SOURCES);
    CHECK(n == 2);
    CHECK(src[0].dir == String("/data_fallback/HomeE32"));
    CHECK(src[1].dir == String("/HomeE32"));
    CHECK(src[0].filter == String("30-11-2026"));
    CHECK(src[1].filter == String("30-11-2026"));
    CHECK(src[0].bulk == true);
    CHECK(src[1].bulk == true);
}

TEST_CASE("volatile today folder maps to mirror, log mirror and SD-layout root") {
    int n = emailDayResolveSources(String("/2026-12-01"), String(""), String("HomeE32"),
                                   src, EMAIL_DAY_MAX_SOURCES);
    CHECK(n == 3);
    CHECK(src[0].dir == String("/data_fallback/HomeE32"));
    CHECK(src[0].filter == String("01-12-2026"));
    CHECK(src[1].dir == String("/logs/log_01-12-2026"));
    CHECK(src[1].filter == String(""));
    CHECK(src[2].dir == String("/HomeE32"));
    CHECK(src[2].filter == String("01-12-2026"));
}

TEST_CASE("an explicit date filter wins over the one encoded in the path") {
    int n = emailDayResolveSources(String("/2026-12-01@30-11-2026"), String("29-11-2026"),
                                   String("HomeE32"), src, EMAIL_DAY_MAX_SOURCES);
    CHECK(n == 3);
    CHECK(src[0].filter == String("29-11-2026"));
    CHECK(src[2].filter == String("29-11-2026"));
}

TEST_CASE("log folder stays on its own path, unfiltered") {
    int n = emailDayResolveSources(String("/logs/log_01-12-2026"), String(""), String("HomeE32"),
                                   src, EMAIL_DAY_MAX_SOURCES);
    CHECK(n == 1);
    CHECK(src[0].dir == String("/logs/log_01-12-2026"));
    CHECK(src[0].filter == String(""));
    CHECK(src[0].bulk == true);
}

TEST_CASE("bulk mirror and OEE folders are passed through with their own class") {
    CHECK(emailDayResolveSources(String("/data_fallback/HomeE32"), String("01-12-2026"),
                                 String("HomeE32"), src, EMAIL_DAY_MAX_SOURCES) == 1);
    CHECK(src[0].dir == String("/data_fallback/HomeE32"));
    CHECK(src[0].bulk == true);

    CHECK(emailDayResolveSources(String("/oee"), String("01-12-2026"), String("HomeE32"),
                                 src, EMAIL_DAY_MAX_SOURCES) == 1);
    CHECK(src[0].dir == String("/oee"));
    CHECK(src[0].bulk == false); // never overlaps the hot tier
}

TEST_CASE("sensor history also resolves the day OEE aggregate") {
    int n = emailDayResolveSources(String("/sensor_history/2026-12-01"), String(""),
                                   String("HomeE32"), src, EMAIL_DAY_MAX_SOURCES);
    CHECK(n == 2);
    CHECK(src[0].dir == String("/sensor_history/2026-12-01"));
    CHECK(src[0].filter == String(""));
    CHECK(src[0].bulk == false);
    CHECK(src[1].dir == String("/oee"));
    CHECK(src[1].filter == String("01-12-2026"));
    CHECK(src[1].bulk == false);
}

TEST_CASE("an undated SD-layout folder never dumps every day of the root") {
    int n = emailDayResolveSources(String("/HomeE32"), String(""), String("HomeE32"),
                                   src, EMAIL_DAY_MAX_SOURCES);
    CHECK(n == 1);
    CHECK(src[0].dir == String("/data_fallback/HomeE32"));
    CHECK(src[0].filter == String(""));
}

TEST_CASE("trailing slashes and embedded sys folders normalize to one root") {
    int n = emailDayResolveSources(String("/HomeE32/RS232_01-12-2026/"), String("01-12-2026"),
                                   String("HomeE32"), src, EMAIL_DAY_MAX_SOURCES);
    CHECK(n == 2);
    CHECK(src[0].dir == String("/data_fallback/HomeE32"));
    CHECK(src[1].dir == String("/HomeE32"));
}

TEST_CASE("empty sys falls back to SD_LOG and guards are honoured") {
    int n = emailDayResolveSources(String("/2026-12-01"), String(""), String(""),
                                   src, EMAIL_DAY_MAX_SOURCES);
    CHECK(n == 3);
    CHECK(src[0].dir == String("/data_fallback/SD_LOG"));
    CHECK(src[2].dir == String("/SD_LOG"));

    CHECK(emailDayResolveSources(String(""), String(""), String("HomeE32"),
                                 src, EMAIL_DAY_MAX_SOURCES) == 0);
    CHECK(emailDayResolveSources(String("/2026-12-01"), String(""), String("HomeE32"),
                                 nullptr, EMAIL_DAY_MAX_SOURCES) == 0);
    CHECK(emailDayResolveSources(String("/2026-12-01"), String(""), String("HomeE32"),
                                 src, 2) == 2); // clamped, never overruns
}
