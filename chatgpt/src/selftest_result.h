#pragma once
// selftest_result.h — PASS/WARN/FAIL/SKIP model for the P4 self-test (P10).
//
// Pure header (no ESP deps): the route handler, the JSON and the mobile screen
// all agree on the ordering. SKIP is "nothing to test here" and never drags the
// overall result down; FAIL beats WARN beats PASS.
#include <stdbool.h>

enum {
    SELFTEST_SKIP = 0,
    SELFTEST_PASS = 1,
    SELFTEST_WARN = 2,
    SELFTEST_FAIL = 3,
};

static inline const char* selftestLevelName(int level) {
    switch (level) {
        case SELFTEST_PASS: return "PASS";
        case SELFTEST_WARN: return "WARN";
        case SELFTEST_FAIL: return "FAIL";
        default:            return "SKIP";
    }
}

// Worst level wins; all-SKIP stays SKIP.
static inline int selftestOverall(const int* levels, int count) {
    int worst = SELFTEST_SKIP;
    if (!levels) return SELFTEST_SKIP;
    for (int i = 0; i < count; i++) {
        if (levels[i] > worst) worst = levels[i];
    }
    return worst;
}

// A check that could not run (missing hardware/feature) must never be a failure.
static inline bool selftestLevelCounts(int level) {
    return level == SELFTEST_PASS || level == SELFTEST_WARN || level == SELFTEST_FAIL;
}
