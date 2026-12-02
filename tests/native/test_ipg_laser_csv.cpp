#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest.h"

// Standard day CSV row for the IPG channel (UID368): timestamp,command,response.
#include "Arduino.h"
#include "ipg_laser_csv.h"

TEST_CASE("plain reply line becomes one CSV row") {
    CHECK(ipgCsvRow(String("2026-12-02 10:11:12"), String("RCS"), String("RCS: 56.7")) ==
          String("2026-12-02 10:11:12,RCS,RCS: 56.7"));
    CHECK(String(IPG_CSV_HEADER) == String("timestamp,command,response"));
}

TEST_CASE("fields with comma/quote/newline are quoted and escaped") {
    CHECK(ipgCsvField(String("a,b")) == String("\"a,b\""));
    CHECK(ipgCsvField(String("say \"ok\"")) == String("\"say \"\"ok\"\"\""));
    CHECK(ipgCsvField(String("line1\r\nline2")) == String("\"line1\r\nline2\""));
    CHECK(ipgCsvField(String("plain")) == String("plain"));
    CHECK(ipgCsvRow(String("t"), String("STA"), String("alarm, bit3")) ==
          String("t,STA,\"alarm, bit3\""));
}
