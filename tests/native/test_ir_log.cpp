#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest.h"

#include "ir_log.h"

#include <string>

using namespace IrLog;

static Entry E(uint32_t ts, int16_t t, int16_t h, int16_t p, bool ac, int16_t prof) {
    Entry e{};
    e.ts = ts; e.hasSensor = true; e.tempCx10 = t; e.humPctx10 = h; e.pressHpaX10 = p;
    e.profileId = prof; e.acOn = ac; e.acMode = 0; e.targetCx10 = 240;
    e.action = kActionSample; e.ok = true;
    return e;
}

TEST_CASE("ir_log: header has fixed columns") {
    std::string h(kCsvHeader);
    CHECK(h == "timestamp,temp_c,humidity_pct,pressure_hpa,profile,ac,mode,target_c,action,ok");
}

TEST_CASE("ir_log: format row round-trips") {
    Entry e = E(1700000000u, 234, 512, 10136, true, 2);
    e.action = kActionManual;
    char buf[160];
    size_t n = formatCsvRow(e, buf, sizeof(buf));
    CHECK(n > 0);
    CHECK(std::string(buf) == "1700000000,23.4,51.2,1013.6,2,1,0,24.0,manual,1");
    Entry out;
    CHECK(parseCsvRow(buf, out));
    CHECK(out.ts == 1700000000u);
    CHECK(out.hasSensor);
    CHECK(out.tempCx10 == 234);
    CHECK(out.humPctx10 == 512);
    CHECK(out.pressHpaX10 == 10136);
    CHECK(out.profileId == 2);
    CHECK(out.acOn);
    CHECK(out.targetCx10 == 240);
    CHECK(out.action == kActionManual);
    CHECK(out.ok);
}

TEST_CASE("ir_log: format without sensor leaves empty fields") {
    Entry e{};
    e.ts = 100; e.hasSensor = false; e.profileId = -1; e.targetCx10 = 220;
    e.action = kActionOff; e.ok = false;
    char buf[160];
    CHECK(formatCsvRow(e, buf, sizeof(buf)) > 0);
    CHECK(std::string(buf) == "100,,,,-1,0,0,22.0,off,0");
    Entry o;
    CHECK(parseCsvRow(buf, o));
    CHECK_FALSE(o.hasSensor);
    CHECK(o.profileId == -1);
    CHECK_FALSE(o.acOn);
}

TEST_CASE("ir_log: negative temperatures round-trip") {
    Entry e = E(10, -55, 300, 10000, false, 0);
    char buf[160];
    CHECK(formatCsvRow(e, buf, sizeof(buf)) > 0);
    Entry o;
    CHECK(parseCsvRow(buf, o));
    CHECK(o.tempCx10 == -55);
}

TEST_CASE("ir_log: action names stable") {
    CHECK(std::string(actionName(kActionSample)) == "sample");
    CHECK(std::string(actionName(kActionOn)) == "on");
    CHECK(std::string(actionName(kActionOff)) == "off");
    CHECK(std::string(actionName(kActionAuto)) == "auto");
    CHECK(std::string(actionName(kActionManual)) == "manual");
    CHECK(std::string(actionName(kActionError)) == "error");
    CHECK(std::string(actionName(kActionSchedule)) == "schedule");
    uint8_t a = 99;
    CHECK(actionFromName("schedule", a));
    CHECK(a == kActionSchedule);
    CHECK_FALSE(actionFromName("bogus", a));
}

TEST_CASE("ir_log: rejects malformed rows") {
    Entry o;
    CHECK_FALSE(parseCsvRow("", o));
    CHECK_FALSE(parseCsvRow("header", o));
    CHECK_FALSE(parseCsvRow("1,2,3", o));
    CHECK_FALSE(parseCsvRow("1,,,,,0,0,24.0,nope,1", o));
    CHECK_FALSE(parseCsvRow("1,,,,,0,2,24.0,on,1", o));
    CHECK_FALSE(parseCsvRow("1,23.4,,50.0,0,0,0,24.0,on,1", o));
}

TEST_CASE("ir_log: format rejects small buffer") {
    Entry e = E(1700000000u, 234, 512, 10136, true, 2);
    char tiny[8];
    CHECK(formatCsvRow(e, tiny, sizeof(tiny)) == 0);
}

TEST_CASE("ir_log: summarize min/max/avg") {
    std::string csv = std::string(kCsvHeader) + "\n";
    char buf[160];
    Entry e1 = E(1000, 200, 500, 10000, false, 1);
    Entry e2 = E(1300, 220, 520, 10050, false, 1);
    Entry e3 = E(1600, 240, 540, 10100, false, 1);
    formatCsvRow(e1, buf, sizeof(buf)); csv += buf; csv += "\n";
    formatCsvRow(e2, buf, sizeof(buf)); csv += buf; csv += "\n";
    formatCsvRow(e3, buf, sizeof(buf)); csv += buf; csv += "\n";
    Report r = summarizeCsv(csv.c_str());
    CHECK(r.valid);
    CHECK(r.rows == 3);
    CHECK(r.tempMinX10 == 200);
    CHECK(r.tempMaxX10 == 240);
    CHECK(r.tempCount == 3);
    CHECK(r.humMinX10 == 500);
    CHECK(r.humMaxX10 == 540);
    CHECK(r.pressMaxX10 == 10100);
    // avg computed via report line: (200+220+240)/3 = 220
    char line[240];
    CHECK(buildReportLine(csv.c_str(), line, sizeof(line)));
    CHECK(std::string(line).find("T=20.0..24.0 avg=22.0 C") != std::string::npos);
}

TEST_CASE("ir_log: empty and header-only csv are invalid") {
    CHECK_FALSE(summarizeCsv("").valid);
    CHECK_FALSE(summarizeCsv(nullptr).valid);
    CHECK_FALSE(summarizeCsv(kCsvHeader).valid);
    char line[64];
    CHECK_FALSE(buildReportLine("", line, sizeof(line)));
}

TEST_CASE("ir_log: skips rows with ok=0") {
    char buf[160];
    Entry bad = E(1000, 250, 500, 10100, false, 1);
    bad.ok = false;
    Entry good = E(1100, 210, 400, 10000, true, 3);
    std::string csv = std::string(kCsvHeader) + "\n";
    formatCsvRow(bad, buf, sizeof(buf)); csv += buf; csv += "\n";
    formatCsvRow(good, buf, sizeof(buf)); csv += buf; csv += "\n";
    Report r = summarizeCsv(csv.c_str());
    CHECK(r.valid);
    CHECK(r.rows == 1);
    CHECK(r.tempMinX10 == 210);
    CHECK(r.tempMaxX10 == 210);
    CHECK(r.topProfile == 3);
}

TEST_CASE("ir_log: counts AC on seconds between active rows") {
    char buf[160];
    std::string csv = std::string(kCsvHeader) + "\n";
    Entry a = E(1000, 200, 500, 10000, true, 1);
    Entry b = E(1300, 210, 500, 10000, true, 1); // +300
    Entry c = E(1600, 220, 500, 10000, false, 1); // prev true +300
    Entry d = E(1900, 230, 500, 10000, false, 1); // prev false +0
    formatCsvRow(a, buf, sizeof(buf)); csv += buf; csv += "\n";
    formatCsvRow(b, buf, sizeof(buf)); csv += buf; csv += "\n";
    formatCsvRow(c, buf, sizeof(buf)); csv += buf; csv += "\n";
    formatCsvRow(d, buf, sizeof(buf)); csv += buf; csv += "\n";
    Report r = summarizeCsv(csv.c_str());
    CHECK(r.acOnSeconds == 600u);
}

TEST_CASE("ir_log: AC on seconds caps long gaps") {
    char buf[160];
    std::string csv = std::string(kCsvHeader) + "\n";
    Entry a = E(1000, 200, 500, 10000, true, 1);
    Entry b = E(100000, 200, 500, 10000, true, 1); // huge gap -> cap 900
    formatCsvRow(a, buf, sizeof(buf)); csv += buf; csv += "\n";
    formatCsvRow(b, buf, sizeof(buf)); csv += buf; csv += "\n";
    Report r = summarizeCsv(csv.c_str());
    CHECK(r.acOnSeconds == 900u);
}

TEST_CASE("ir_log: top profile counts valid rows only") {
    char buf[160];
    std::string csv = std::string(kCsvHeader) + "\n";
    Entry p1 = E(1000, 200, 500, 10000, false, 1);
    Entry p2 = E(1100, 200, 500, 10000, false, 2);
    Entry p2b = E(1200, 200, 500, 10000, false, 2);
    Entry bad = E(1300, 200, 500, 10000, false, 2); bad.ok = false;
    formatCsvRow(p1, buf, sizeof(buf)); csv += buf; csv += "\n";
    formatCsvRow(p2, buf, sizeof(buf)); csv += buf; csv += "\n";
    formatCsvRow(p2b, buf, sizeof(buf)); csv += buf; csv += "\n";
    formatCsvRow(bad, buf, sizeof(buf)); csv += buf; csv += "\n";
    Report r = summarizeCsv(csv.c_str());
    CHECK(r.topProfile == 2);
    CHECK(r.topProfileCount == 2);
}

TEST_CASE("ir_log: report line includes ranges and AC hours") {
    char buf[160];
    std::string csv = std::string(kCsvHeader) + "\n";
    Entry a = E(0, 200, 400, 10000, true, 2); a.action = kActionOn;
    Entry b = E(720, 240, 600, 10100, true, 2);
    formatCsvRow(a, buf, sizeof(buf)); csv += buf; csv += "\n";
    formatCsvRow(b, buf, sizeof(buf)); csv += buf; csv += "\n";
    char line[240];
    REQUIRE(buildReportLine(csv.c_str(), line, sizeof(line)));
    std::string s(line);
    CHECK(s.find("IR: rows=2") == 0);
    CHECK(s.find("T=20.0..24.0 avg=22.0 C") != std::string::npos);
    CHECK(s.find("H=40.0..60.0% avg=50.0%") != std::string::npos);
    CHECK(s.find("P=1000.0..1010.0 avg=1005.0 hPa") != std::string::npos);
    CHECK(s.find("AC=0.2 h") != std::string::npos);
    CHECK(s.find("profile=2") != std::string::npos);
}

TEST_CASE("ir_log: report line rejects tiny output buffer") {
    Entry e = E(1, 200, 500, 10000, false, 0);
    char row[160];
    formatCsvRow(e, row, sizeof(row));
    std::string csv = std::string(kCsvHeader) + "\n" + row + "\n";
    char tiny[16];
    CHECK_FALSE(buildReportLine(csv.c_str(), tiny, sizeof(tiny)));
}
