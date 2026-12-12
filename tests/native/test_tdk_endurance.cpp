// test_tdk_endurance.cpp — endurance CSV name + daily average row (pure part).
#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest.h"

#include <string>

#define FEATURE_FLAGS_H
#define ENABLE_TDK_LAMBDA 1

#include "Arduino.h"
#include "tdk_endurance.h"

TEST_CASE("run name: 8..10 letters or digits, dash and underscore") {
    CHECK(tdkEndLabelValid("ENDU-001", 8));
    CHECK(tdkEndLabelValid("RUN_123456", 10));
    CHECK(tdkEndLabelValid("abcdefgh", 8));
    CHECK_FALSE(tdkEndLabelValid("ABC1234", 7));
    CHECK_FALSE(tdkEndLabelValid("ABCDEFGHIJK", 11));
    CHECK_FALSE(tdkEndLabelValid("ENDU 001", 8));      // space
    CHECK_FALSE(tdkEndLabelValid("ENDU.001", 8));      // dot: would change the path
    CHECK_FALSE(tdkEndLabelValid("ENDU/001", 8));      // slash
    CHECK_FALSE(tdkEndLabelValid("", 0));
}

TEST_CASE("run file carries the name and the start date") {
    char name[96];
    tdkEndFileName("HomeE32", "ENDU-001", "08-12-2026", name, sizeof(name));
    CHECK(std::string(name) == "/HomeE32/endurance.ENDU-001.08-12-2026.csv");
}

TEST_CASE("daily row: weighted averages, energy and mode shares") {
    TdkWeekCtx c;
    tdkWeekReset(&c);
    const char* header =
        "timestamp,v_meas,v_set,i_meas,i_set,p_w,ovp,uvl,mode,out,samples,"
        "v_min,v_max,i_min,i_max,wh";
    tdkWeekFold(&c, header, strlen(header));
    const char* r1 =
        "2026-12-08 10:00:00,120.0,120.0,0.50,0.60,60.00,125,110,CV,ON,10,"
        "119.0,121.0,0.40,0.60,1000.0";
    const char* r2 =
        "2026-12-08 11:00:00,119.0,120.0,1.50,1.60,178.50,125,110,CC,OFF,30,"
        "118.0,120.0,1.40,1.70,1075.0";
    tdkWeekFold(&c, r1, strlen(r1));
    tdkWeekFold(&c, r2, strlen(r2));

    char row[384];
    REQUIRE(tdkEndRow(row, sizeof(row), "08-12-2026", 24.0, c, 0.25) > 0);
    const std::string s(row);
    CHECK(s.rfind("08-12-2026,24.00,40,", 0) == 0);
    CHECK(s.find(",119.25,118.00,121.00,") != std::string::npos);   // (120*10+119*30)/40
    CHECK(s.find(",1.250,0.400,1.700,") != std::string::npos);      // current average
    CHECK(s.find(",75.00,") != std::string::npos);                  // energy 1075-1000
    CHECK(s.find(",50.0,50.0,0.0,50.0") != std::string::npos);      // CV/CC/OFF/OUT
    // i_cv_avg, v_set_avg, i_set_avg, poll_fail, boots, gaps, OT, OVP, SO, AC, cost
    CHECK(s.find(",0.500,120.000,1.350,0,0,0,0,0,0,0,0.018750") != std::string::npos);
}

TEST_CASE("no samples means no row (day outside the run or empty file)") {
    TdkWeekCtx c;
    tdkWeekReset(&c);
    char row[64];
    CHECK(tdkEndRow(row, sizeof(row), "08-12-2026", 1.0, c, 0.0) == 0);
    CHECK(std::string(TDK_END_HEADER).rfind("date,hours,samples,v_avg", 0) == 0);
}
