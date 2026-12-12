// test_weekly_rollup.cpp — TDK/Amada/IPG day CSV -> weekly row + email body.
//
// The lifecycle (SD sink, locks, idempotency) is engine code; the line meaning
// and the row/body formatting are the pure adapters tested here.
#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest.h"

#include <string>

#define FEATURE_FLAGS_H
#define ENABLE_TDK_LAMBDA 1
#define ENABLE_RS232 1
#define ENABLE_IPG_LASER 1

#include "Arduino.h"
#include "weekly_rollup.h"
#include "tdk_weekly.h"
#include "amada_weekly.h"
#include "ipg_weekly.h"

namespace {
std::string g_rows;

void collectRow(void* ctx, const char* text) {
    (void)ctx;
    g_rows += text;
}

WeeklyRollupSink makeSink() {
    g_rows.clear();
    WeeklyRollupSink s{nullptr, collectRow};
    return s;
}

void feed(TdkWeekCtx& c, const char* line) { tdkWeekFold(&c, line, strlen(line)); }
void feed(AmadaWeekCtx& c, const char* line) { amadaWeekFold(&c, line, strlen(line)); }
void feed(IpgWeekCtx& c, const char* line) { ipgWeekFold(&c, line, strlen(line)); }
}  // namespace

// ---- TDK ---------------------------------------------------------------------
TEST_CASE("TDK day markers: poll_fail, boots, protection bits and gaps") {
    TdkWeekCtx c;
    tdkWeekReset(&c);
    c.expectedMs = 600000;   // 10-min CSV window
    feed(c, "timestamp,v_meas,v_set,i_meas,i_set,p_w,ovp,uvl,mode,out,samples,"
                    "v_min,v_max,i_min,i_max,wh");
    feed(c, "2026-12-08 10:00:00,120,120,0.5,0.6,60,125,110,CV,ON,10,119,121,0.4,0.6,1000");
    feed(c, "# FAULT 2026-12-08 10:05:00 flt=03 stat=03 new=03");
    feed(c, "2026-12-08 10:10:00,119,120,1.5,1.6,178.5,125,110,CC,ON,10,118,120,1.4,1.7,1010");
    feed(c, "2026-12-08 10:50:00,119,120,1.5,1.6,178.5,125,110,CV,ON,10,118,120,1.4,1.7,1020");
    feed(c, "# BOOT 2026-12-08 10:55:00 uptime_s=5 target_h=500");
    feed(c, "# DAILY_TOTAL 2026-12-08 wh=20.000000 kwh=0.020000 cost_eur=0.000000 "
                    "samples=30 poll_fail=4");

    CHECK(c.n == 30);
    CHECK(c.pollFails == 4);
    CHECK(c.boots == 1);
    CHECK(c.faults == 1);
    CHECK(c.gaps == 1);                       // 10:10 -> 10:50 is 4 windows
    CHECK(c.evOt == 1);                       // new=03: OT + OVP
    CHECK(c.evOvp == 1);
    CHECK(c.evSo == 0);
    CHECK(c.evAc == 0);
    CHECK(c.iCvSum == doctest::Approx(20.0)); // 0.5*10 + 1.5*10, CV rows only
    CHECK(c.nCv == 20);
    CHECK(c.vSetSum == doctest::Approx(3600.0));
    CHECK(c.nSet == 30);
}

TEST_CASE("TDK table: weighted averages, day min/max, energy delta, mode share") {
    TdkWeekCtx c;
    tdkWeekReset(&c);
    feed(c, "timestamp,v_meas,v_set,i_meas,i_set,p_w,ovp,uvl,mode,out,samples,"
                    "v_min,v_max,i_min,i_max,wh");
    feed(c, "2026-12-08 10:00:00,120.2,120.0,0.50,0.60,60.10,125,110,CV,1,10,"
                    "119.8,120.9,0.40,0.55,1000.0");
    feed(c, "2026-12-08 11:00:00,119.8,120.0,1.50,1.60,179.70,125,110,CC,1,30,"
                    "119.5,120.1,1.40,1.60,1075.0");
    feed(c, "2026-12-08 12:00:00,0.0,120.0,0.0,0.0,0.00,125,110,OFF,0,10,"
                    "0.0,0.0,0.0,0.0,1080.0");
    REQUIRE(tdkWeekHasData(&c));
    CHECK(c.n == 50);                 // 10 + 30 + 10 samples
    CHECK(c.rows == 3);
    CHECK(c.vMin == doctest::Approx(0.0));
    CHECK(c.vMax == doctest::Approx(120.9));
    CHECK(c.whLast == doctest::Approx(1080.0));

    WeeklyRollupSink sink = makeSink();
    tdkWeekRows(&c, "08-12-2026", sink);
    const std::string row(g_rows);
    CHECK(row.rfind("08-12-2026,95.92,0.00,120.90,", 0) == 0);
    CHECK(row.find(",80.00,33.3,33.3,33.3,66.7,50\n") != std::string::npos);
}

TEST_CASE("TDK sensor key/value layout is accepted") {
    TdkWeekCtx c;
    tdkWeekReset(&c);
    feed(c, "# timestamp, vout, vmin, vmax, iout, imin, imax, power, wh, n, mode, out");
    feed(c, "2026-12-08 09:00:00, vout, 12.10, vmin, 12.00, vmax, 12.20, "
                    "iout, 2.50, imin, 2.40, imax, 2.60, power, 30.25, wh, 5.0, "
                    "n, 20, mode, CV, out, ON");
    REQUIRE(tdkWeekHasData(&c));
    CHECK(c.n == 20);
    CHECK(c.vMin == doctest::Approx(12.0));
    CHECK(c.vMax == doctest::Approx(12.2));
    CHECK(c.iMax == doctest::Approx(2.6));
    CHECK(c.pMin == doctest::Approx(30.25));
    CHECK(c.cv == 1);
    CHECK(tdkWeekWhDay(c) == doctest::Approx(0.0));
}

TEST_CASE("TDK email body carries the summary and the 2-hour table") {
    TdkWeekCtx c;
    tdkWeekReset(&c);
    feed(c, "timestamp,v_meas,v_set,i_meas,i_set,p_w,ovp,uvl,mode,out,samples,"
                    "v_min,v_max,i_min,i_max,wh");
    for (int h = 0; h < 24; h += 2) {
        char row[220];
        snprintf(row, sizeof(row),
                 "2026-12-08 %02d:00:00,120.0,120.0,1.00,1.00,120.00,125,110,CV,ON,10,"
                 "119.0,121.0,0.90,1.10,%.1f", h, 100.0 + h * 10);
        feed(c, row);
    }
    feed(c, "# BOOT 2026-12-08 23:59:00 uptime_s=5 target_h=0");
    feed(c, "# FAULT 2026-12-08 12:00:00 flt=02 stat=02 new=02");
    const std::string body = tdkReportBody("08-12-2026", c);
    CHECK(body.find("Registos: (TDK 08-12-2026)") == 0);
    CHECK(body.find("Tensao") != std::string::npos);
    CHECK(body.find("Energia") != std::string::npos);
    CHECK(body.find("Eventos   boots 1   OT 0 . OVP 1 . SO 0 . AC 0") != std::string::npos);
    CHECK(body.find("Hora") != std::string::npos);
    CHECK(body.find("00H") != std::string::npos);
    CHECK(body.find("22H") != std::string::npos);
}

// ---- Amada -------------------------------------------------------------------
TEST_CASE("Amada: one line per program, counter delta and out-of-limit counts") {
    AmadaWeekCtx c;
    amadaWeekReset(&c);
    feed(c, "Timestamp,Prg,Is1_kA,Us1_V,Ps1_kW,tw1_ms,Is2_kA,Us2_V,Ps2_kW,tw2_ms,Count,G+,G-");
    feed(c, "13:00:00,12,6.2,3.4,7.8,120,6.0,3.3,7.5,110,1000, , ");
    feed(c, "13:00:01,12,6.4,3.5,8.0,130,6.1,3.4,7.6,115,1001,*, ");
    feed(c, "14:00:00,15,5.9,3.2,7.1,140,5.8,3.1,7.0,120,1032, ,*");
    feed(c, "   Timestamp,Prg,Is1_kA");   // repeated header (padded)
    REQUIRE(amadaWeekHasData(&c));
    REQUIRE(c.n == 2);
    CHECK(c.progs[0].welds == 2);
    CHECK(c.progs[0].gplus == 1);
    CHECK(amadaCountDelta(c.progs[0]) == doctest::Approx(1.0));
    CHECK(c.progs[1].welds == 1);
    CHECK(c.progs[1].gminus == 1);

    WeeklyRollupSink sink = makeSink();
    amadaWeekRows(&c, "08-12-2026", sink);
    CHECK(g_rows.find("08-12-2026,12,2,1001,1,1,0,6.300,7.900,125.0") == 0);
    CHECK(g_rows.find("08-12-2026,15,1,1032,0,0,1,5.900,7.100,140.0") != std::string::npos);

    const std::string body = amadaReportBody("08-12-2026", c);
    CHECK(body.find("Registos: (Amada 08-12-2026)") == 0);
    CHECK(body.find("Total soldas 3") != std::string::npos);
    CHECK(body.find("Programa 12") != std::string::npos);
    CHECK(body.find("Hora") != std::string::npos);
}

// ---- IPG ---------------------------------------------------------------------
// ---- table alignment ---------------------------------------------------------
static std::string lineStartingWith(const std::string& body, const char* prefix) {
    const std::string needle = std::string("\n") + prefix;
    size_t p = body.find(needle);
    if (p == std::string::npos) return std::string();
    const size_t start = p + 1;
    size_t e = body.find('\n', start);
    return body.substr(start, (e == std::string::npos) ? std::string::npos : e - start);
}

TEST_CASE("report tables: hour header lines up with the data columns") {
    // Every report prints "%02dH  " (4-char label + 2 spaces) for its rows, so
    // the "Hora" header must use the same 6-char prefix or each column drifts.
    TdkWeekCtx tdk; tdkWeekReset(&tdk);
    feed(tdk, "timestamp,v_meas,v_set,i_meas,i_set,p_w,ovp,uvl,mode,out,samples,"
              "v_min,v_max,i_min,i_max,wh");
    for (int h = 0; h < 24; h += 2) {
        char row[220];
        snprintf(row, sizeof(row),
                 "2026-12-08 %02d:00:00,120.0,120.0,1.00,1.00,120.00,125,110,CV,ON,10,"
                 "119.0,121.0,0.90,1.10,%.1f", h, 100.0 + h * 10.0);
        feed(tdk, row);
    }
    AmadaWeekCtx amada; amadaWeekReset(&amada);
    feed(amada, "Timestamp,Prg,Is1_kA,Us1_V,Ps1_kW,tw1_ms,Is2_kA,Us2_V,Ps2_kW,tw2_ms,Count,G+,G-");
    feed(amada, "13:00:00,12,6.2,3.4,7.8,120,6.0,3.3,7.5,110,1000, , ");
    IpgWeekCtx ipg; ipgWeekReset(&ipg);
    feed(ipg, "timestamp,command,response");
    feed(ipg, "2026-12-08 10:00:00,RCS,\"RCS: 56.7, stable\"");

    const std::string bodies[3] = {
        tdkReportBody("08-12-2026", tdk),
        amadaReportBody("08-12-2026", amada),
        ipgReportBody("08-12-2026", ipg),
    };
    for (size_t bi = 0; bi < 3; ++bi) {
        INFO("body index: ", bi);
        const std::string hdr = lineStartingWith(bodies[bi], "Hora");
        const std::string row = lineStartingWith(bodies[bi], "00H");
        REQUIRE(!hdr.empty());
        REQUIRE(!row.empty());
        CHECK(hdr.substr(0, 4) == "Hora");
        CHECK(row.substr(0, 4) == "00H ");
        // Fixed-width cells both sides -> equal length means every right edge
        // (label over value) lands on the same column.
        CHECK(hdr.size() == row.size());
    }
}

TEST_CASE("IPG: quoted fields, setpoint/temperature, status changes, errors") {
    IpgWeekCtx c;
    ipgWeekReset(&c);
    feed(c, "timestamp,command,response");
    feed(c, "2026-12-08 10:00:00,RCS,\"RCS: 56.7, stable\"");
    feed(c, "2026-12-08 10:01:00,RCT,RCT: 34.5");
    feed(c, "2026-12-08 10:02:00,STA,STA: 4100");
    feed(c, "2026-12-08 10:03:00,STA,STA: 4104");
    feed(c, "2026-12-08 10:04:00,STA,STA: 4104");
    feed(c, "2026-12-08 10:05:00,SDC,ERR: out of range");
    feed(c, "2026-12-08 10:06:00,RCT,  RCT: 35.5");   // leading spaces from the console
    REQUIRE(ipgWeekHasData(&c));
    CHECK(c.commands == 7);
    CHECK(c.ok == 6);
    CHECK(c.err == 1);
    CHECK(c.rcsN == 1);
    CHECK(c.rcsMax == doctest::Approx(56.7));
    CHECK(c.rctMax == doctest::Approx(35.5));
    CHECK(c.staLast == 4104);
    CHECK(c.staChanges == 1);

    WeeklyRollupSink sink = makeSink();
    ipgWeekRows(&c, "08-12-2026", sink);
    CHECK(g_rows.rfind("08-12-2026,7,6,1,56.70,56.70,56.70,35.00,34.50,35.50,4104,1", 0) == 0);

    const std::string body = ipgReportBody("08-12-2026", c);
    CHECK(body.find("Registos: (IPG 08-12-2026)") == 0);
    CHECK(body.find("Comandos 7   OK 6   Erros 1") != std::string::npos);
    CHECK(body.find("Setpoint") != std::string::npos);
    CHECK(body.find("Estado") != std::string::npos);
}

TEST_CASE("IPG error-only day still has data and no metric lines") {
    IpgWeekCtx c;
    ipgWeekReset(&c);
    feed(c, "2026-12-08 10:00:00,EMON,ERR");
    REQUIRE(ipgWeekHasData(&c));
    CHECK(c.err == 1);
    CHECK_FALSE(c.hasRcs);
    const std::string body = ipgReportBody("08-12-2026", c);
    CHECK(body.find("Setpoint  min") == std::string::npos);
    CHECK(body.find("Comandos 1") != std::string::npos);
}
