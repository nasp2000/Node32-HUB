// test_modbus_weekly.cpp — pure helpers of the Modbus weekly aggregate.
//
// The writer does SD I/O, but the part that decides what a row means (CSV parse,
// min/max/last, counter delta, ISO week, file name) is pure and tested here.
#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest.h"

#include <string>

#define FEATURE_FLAGS_H
#define ENABLE_MODBUS 1
#include "modbus_weekly.h"

namespace {
const char* kRow =
    "2026-12-08 13:36:48,PLC linha 2,1,3,0,0,0,Temperatura,31.200,C,0.1,0,1";
}

TEST_CASE("day CSV row parses into a sample") {
    ModbusDayTag s;
    REQUIRE(modbusDayParseLine(kRow, &s));
    CHECK(std::string(s.device) == "PLC linha 2");
    CHECK(s.unitId == 1);
    CHECK(s.fc == 3);
    CHECK(s.address == 0);
    CHECK(std::string(s.label) == "Temperatura");
    CHECK(s.last == doctest::Approx(31.2f));
    CHECK(std::string(s.unit) == "C");
    CHECK(std::string(s.time) == "13:36:48");
    CHECK(s.samples == 1);
}

TEST_CASE("header, short lines and failed samples are rejected") {
    ModbusDayTag s;
    CHECK_FALSE(modbusDayParseLine(
        "timestamp,device,unit_id,fc,address,type,bit,label,value,unit,scale,offset,ok", &s));
    CHECK_FALSE(modbusDayParseLine("2026-12-08 13:36:48,PLC", &s));
    CHECK_FALSE(modbusDayParseLine(
        "2026-12-08 13:36:48,PLC,1,3,0,0,0,Temperatura,0.000,C,0.1,0,0", &s));
    // CRLF is tolerated
    CHECK(modbusDayParseLine(
        "2026-12-08 13:36:48,PLC,1,3,0,0,0,Temperatura,1.000,C,1,0,1\r", &s));
}

TEST_CASE("accumulator keeps first/last/min/max and counts OK samples") {
    ModbusDayTag a, s;
    modbusDayParseLine("2026-12-08 10:00:00,PLC,1,3,0,0,0,T,10.0,C,1,0,1", &s);
    modbusDayAccumulate(a, s, true);
    modbusDayParseLine("2026-12-08 11:00:00,PLC,1,3,0,0,0,T,5.0,C,1,0,1", &s);
    modbusDayAccumulate(a, s, false);
    modbusDayParseLine("2026-12-08 12:00:00,PLC,1,3,0,0,0,T,20.0,C,1,0,1", &s);
    modbusDayAccumulate(a, s, false);

    CHECK(a.first == doctest::Approx(10.0f));
    CHECK(a.last == doctest::Approx(20.0f));
    CHECK(a.min == doctest::Approx(5.0f));
    CHECK(a.max == doctest::Approx(20.0f));
    CHECK(a.samples == 3);
    CHECK(std::string(a.time) == "12:00:00");
    CHECK(modbusDayDelta(a) == doctest::Approx(10.0f));
}

TEST_CASE("counter that resets mid-day keeps the last value as the delta") {
    ModbusDayTag a, s;
    modbusDayParseLine("2026-12-08 23:00:00,PLC,1,3,3,0,0,Contador,40.0,s,1,0,1", &s);
    modbusDayAccumulate(a, s, true);
    modbusDayParseLine("2026-12-08 23:59:00,PLC,1,3,3,0,0,Contador,7.0,s,1,0,1", &s);
    modbusDayAccumulate(a, s, false);
    CHECK(modbusDayDelta(a) == doctest::Approx(7.0f));   // never negative
    ModbusDayTag one;
    modbusDayParseLine("2026-12-08 23:59:00,PLC,1,3,3,0,0,Contador,7.0,s,1,0,1", &one);
    CHECK(modbusDayDelta(one) == doctest::Approx(0.0f));
}

TEST_CASE("tags are looked up by device + unit + fc + address") {
    ModbusDayTag tags[2] = {};
    ModbusDayTag s;
    modbusDayParseLine("2026-12-08 10:00:00,PLC A,1,3,7,0,0,X,1.0,,1,0,1", &s);
    tags[0] = s;
    modbusDayParseLine("2026-12-08 10:00:00,PLC B,1,3,7,0,0,X,1.0,,1,0,1", &s);
    tags[1] = s;

    CHECK(modbusDayTagFind(tags, 2, "PLC A", 1, 3, 7) == 0);
    CHECK(modbusDayTagFind(tags, 2, "PLC B", 1, 3, 7) == 1);
    CHECK(modbusDayTagFind(tags, 2, "PLC A", 2, 3, 7) == -1);   // unit id differs
    CHECK(modbusDayTagFind(tags, 2, "PLC A", 1, 1, 7) == -1);   // fc differs
    CHECK(modbusDayTagFind(tags, 2, "PLC A", 1, 3, 8) == -1);   // address differs
}

TEST_CASE("ISO week matches the calendar") {
    auto week = [](int y, int m, int d) {
        struct tm t = {};
        t.tm_year = y - 1900; t.tm_mon = m - 1; t.tm_mday = d; t.tm_hour = 12;
        t.tm_isdst = -1;
        mktime(&t);
        int iy = 0, iw = 0;
        weeklyRollupIsoWeek(t, iy, iw);
        return iy * 100 + iw;
    };
    CHECK(week(2026, 1, 1) == 202601);
    CHECK(week(2026, 1, 4) == 202601);
    CHECK(week(2025, 12, 29) == 202601);
    CHECK(week(2027, 1, 1) == 202653);
    CHECK(week(2026, 11, 5) == 202645);
    CHECK(week(2026, 12, 31) == 202653);
}


TEST_CASE("email report body: summaries + multi-metric 2-hour table") {
    ModbusReportTag t[2];
    modbusReportTagInit(t[0], "Temperatura", "C", 4 /*FLOAT32*/);
    modbusReportTagInit(t[1], "Contador", "s", 0 /*UINT16*/);
    for (int h = 0; h < 24; ++h) {
        modbusReportTagAdd(t[0], h, 20.0f + h);
        modbusReportTagAdd(t[1], h, (float)(100 + h));
    }
    const std::string body = modbusReportBody("08-12-2026", t, 2);
    CHECK(body.find("Registos: (Modbus 08-12-2026)") == 0);
    CHECK(body.find("Temperatura  min") != std::string::npos);
    CHECK(body.find("Contador") != std::string::npos);
    CHECK(body.find("delta") != std::string::npos);
    CHECK(body.find("Hora") != std::string::npos);
    CHECK(body.find("00H") != std::string::npos);
    CHECK(body.find("22H") != std::string::npos);
    // No data in a bucket renders as "--"
    ModbusReportTag t2;
    modbusReportTagInit(t2, "Pressao", "hPa", 0);
    modbusReportTagAdd(t2, 3, 950.0f);
    const std::string b2 = modbusReportBody("08-12-2026", &t2, 1);
    CHECK(b2.find("--") != std::string::npos);
    CHECK(b2.find("950.0") != std::string::npos);
}


TEST_CASE("hourly table: header lines up with the data columns") {
    ModbusReportTag t[2];
    modbusReportTagInit(t[0], "Temperatura", "C", 4 /*FLOAT32*/);
    modbusReportTagInit(t[1], "Rotacao", "rpm", 4 /*FLOAT32*/);
    for (int h = 0; h < 24; ++h) {
        modbusReportTagAdd(t[0], h, 20.0f);
        modbusReportTagAdd(t[1], h, 900.0f);
    }
    const std::string body = modbusReportBody("11-12-2026", t, 2);

    const size_t hp = body.find("\nHora");
    const size_t rp = body.find("\n00H ");
    REQUIRE(hp != std::string::npos);
    REQUIRE(rp != std::string::npos);
    const std::string hdr = body.substr(hp + 1, body.find('\n', hp + 1) - hp - 1);
    const std::string row = body.substr(rp + 1, body.find('\n', rp + 1) - rp - 1);

    // Same 4-char prefix ("Hora"/"00H ") + same 14-char cell -> same line length,
    // so every label sits over its column (right edges match).
    CHECK(hdr.size() == row.size());
    CHECK(hdr.compare(0, 4, "Hora") == 0);
    CHECK(row.compare(0, 4, "00H ") == 0);
    CHECK(hdr.find("Temperatura") + 11 == row.find("20.0") + 4);
    CHECK(hdr.find("Rotacao") + 7     == row.find("900.0") + 5);
}

TEST_CASE("day CSV type name is not lost (FLOAT32 stays FLOAT32)") {
    ModbusDayTag s;
    REQUIRE(modbusDayParseLine(
        "2026-12-08 13:36:48,PLC,1,3,12,UINT16,0,Pressao,12.500,bar,1,0,1", &s));
    CHECK(s.type == 0);
    REQUIRE(modbusDayParseLine(
        "2026-12-08 13:36:48,PLC,1,3,12,FLOAT32,0,Pressao,12.500,bar,1,0,1", &s));
    CHECK(s.type == 4);
    char row[320];
    REQUIRE(modbusWeeklyFormatRow(row, sizeof(row), "08-12-2026", s) > 0);
    CHECK(std::string(row).find(",FLOAT32,Pressao,") != std::string::npos);
    // Legacy numeric code still parses
    REQUIRE(modbusDayParseLine(
        "2026-12-08 13:36:48,PLC,1,3,12,4,0,Pressao,12.500,bar,1,0,1", &s));
    CHECK(s.type == 4);
}

TEST_CASE("weekly file name and row format") {
    char name[WEEKLY_ROLLUP_NAME_LEN];
    weeklyRollupFileName("Modbus-TCP", "MODBUS", 2026, 45, name, sizeof(name));
    CHECK(std::string(name) == "/Modbus-TCP/Modbus-TCP_MODBUS_wk45-2026.csv");

    ModbusDayTag a, s;
    modbusDayParseLine("2026-11-05 23:59:00,PLC,1,3,0,0,0,Temperatura,31.2,C,0.1,0,1", &s);
    modbusDayAccumulate(a, s, true);
    char row[320];
    REQUIRE(modbusWeeklyFormatRow(row, sizeof(row), "05-11-2026", a) > 0);
    const std::string r(row);
    CHECK(r.rfind("05-11-2026,PLC,1,3,0,UINT16,Temperatura,31.200,31.200,31.200,0.000,C,1,23:59:00,1", 0) == 0);
}
