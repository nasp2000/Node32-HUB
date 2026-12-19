#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest.h"
#include "ir_adaptive.h"
using namespace IrAdaptive;
TEST_CASE("adaptive: disabled or unknown rate returns zero") {
    Model m; init(m);
    CHECK(leadMinutes(30, m, 60) == 0);
    observe(m, 250, 1000, true);
    CHECK(leadMinutes(30, m, 0) == 0);
    CHECK(leadMinutes(30, m, 60) == 0);
}
TEST_CASE("adaptive: learns warming rate and computes lead") {
    Model m; init(m);
    observe(m, 200, 1000, true);
    observe(m, 205, 1300, true); // +0.5C in 5 min = 6C/h = 60 deci/h
    CHECK(m.hasRate);
    CHECK(m.rateDeciPerHour == 60);
    // diff 2.0C => 20 deci / 60 deci/h = 20 min
    CHECK(leadMinutes(20, m, 60) == 20);
    CHECK(leadMinutes(-20, m, 60) == 20);
}
TEST_CASE("adaptive: caps by maxLeadMin and ignores ascii/zero diff") {
    Model m; init(m);
    observe(m, 200, 1000, true);
    observe(m, 210, 1900, true); // 10 deci / 900s = 40 deci/h
    CHECK(leadMinutes(100, m, 15) == 15);
    CHECK(leadMinutes(0, m, 15) == 0);
}
TEST_CASE("adaptive: ignores delta when AC is off or dt out of range") {
    Model m; init(m);
    observe(m, 200, 1000, true);
    observe(m, 260, 1600, false);
    CHECK_FALSE(m.hasRate);
    CHECK(leadMinutes(20, m, 60) == 0);
}
