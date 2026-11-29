#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest.h"

// Compiles the production header directly (pure, zero ESP32 deps).
#include "../../chatgpt/src/selftest_result.h"

TEST_CASE("selftest: level names") {
    CHECK(std::string(selftestLevelName(SELFTEST_PASS)) == "PASS");
    CHECK(std::string(selftestLevelName(SELFTEST_WARN)) == "WARN");
    CHECK(std::string(selftestLevelName(SELFTEST_FAIL)) == "FAIL");
    CHECK(std::string(selftestLevelName(SELFTEST_SKIP)) == "SKIP");
}

TEST_CASE("selftest: overall is the worst level, SKIP never drags it down") {
    const int allSkip[] = {SELFTEST_SKIP, SELFTEST_SKIP};
    CHECK(selftestOverall(allSkip, 2) == SELFTEST_SKIP);

    const int passAndSkip[] = {SELFTEST_SKIP, SELFTEST_PASS, SELFTEST_SKIP};
    CHECK(selftestOverall(passAndSkip, 3) == SELFTEST_PASS);

    const int warnNoFail[] = {SELFTEST_PASS, SELFTEST_WARN, SELFTEST_SKIP};
    CHECK(selftestOverall(warnNoFail, 3) == SELFTEST_WARN);

    const int withFail[] = {SELFTEST_PASS, SELFTEST_FAIL, SELFTEST_WARN};
    CHECK(selftestOverall(withFail, 3) == SELFTEST_FAIL);

    CHECK(selftestOverall(nullptr, 4) == SELFTEST_SKIP);
    CHECK(selftestOverall(withFail, 0) == SELFTEST_SKIP);
}

TEST_CASE("selftest: only PASS/WARN/FAIL count as a real result") {
    CHECK(selftestLevelCounts(SELFTEST_PASS) == true);
    CHECK(selftestLevelCounts(SELFTEST_WARN) == true);
    CHECK(selftestLevelCounts(SELFTEST_FAIL) == true);
    CHECK(selftestLevelCounts(SELFTEST_SKIP) == false);
    CHECK(selftestLevelCounts(99) == false);
}
