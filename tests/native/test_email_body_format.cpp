#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest.h"
#include <cstdint>
#include <string>

// Standalone reimpl of the shift email body FORMAT (proximityBuildShiftEmailBody)
// from proximity_manager.cpp. Tests the literal output structure that is NOT
// localized: "Registos:  (Turno XXH-XXH)", "{N} pcs (scrap) (setup)", "OEE N%  A=N%
// P=N% Q=N%", "Pcs por hora:", and the integer rounding of percentages.
// (The per-hour chart itself is SD-dependent and tested separately in
// test_shift_window for the window math.)

static std::string z2(int h) { return h < 10 ? "0" + std::to_string(h) : std::to_string(h); }

static std::string buildShiftBody(int startHour, int durHours,
                                  uint32_t pieces, float oee, float avail, float perf, float qual,
                                  uint32_t scrapCount = 0, uint32_t setupCount = 0) {
    int turnoStart = startHour;                    // columns are the actual shift hours
    int turnoEnd   = (startHour + durHours) % 24;

    std::string body = "Registos:  (Turno " + z2(turnoStart) + "H-" + z2(turnoEnd) + "H)\n\n";
    body += std::to_string(pieces) + " pcs";
    if (scrapCount > 0) body += "  (" + std::to_string(scrapCount) + " scrap)";
    if (setupCount > 0) body += " (" + std::to_string(setupCount) + " setup)";
    body += "\n\n";

    if (pieces > 0 || oee > 0) {
        if (oee > 0) {
            body += "OEE " + std::to_string((int)(oee + 0.5f))
                  + "%  A=" + std::to_string((int)(avail + 0.5f))
                  + "%  P=" + std::to_string((int)(perf + 0.5f))
                  + "%  Q=" + std::to_string((int)(qual + 0.5f)) + "%\n\n";
        } else {
            body += "OEE N/A (set Target PPM)\n\n";
        }
    } else {
        body += "OEE N/A\n\n";
    }
    return body;
}

TEST_CASE("email body: Registos line carries the shift turno hours") {
    // shift 22H->6H (chart first col 22H, dur 8) -> "(Turno 22H-06H)"
    auto b = buildShiftBody(22, 8, 446, 85.0f, 83.3f, 100.0f, 99.0f);
    CHECK(b.find("Registos:  (Turno 22H-06H)\n\n") == 0);
    CHECK(b.find("446 pcs") != std::string::npos);
}

TEST_CASE("email body: turno end hour wraps past midnight (22H first col)") {
    // startHour=22 -> turnoStart=22, dur=8 -> col 22..05 -> turnoEnd=06
    auto b = buildShiftBody(22, 8, 100, 85.0f, 80.0f, 100.0f, 99.0f);
    CHECK(b.find("(Turno 22H-06H)") != std::string::npos);
}

TEST_CASE("email body: day shift label 06H-14H") {
    // shift start 06H -> chart first col 06H, dur 8 -> last col 13H
    auto b = buildShiftBody(6, 8, 100, 85.0f, 80.0f, 100.0f, 99.0f);
    CHECK(b.find("(Turno 06H-14H)") != std::string::npos);
}

TEST_CASE("email body: scrap suffix appended when scrap > 0") {
    auto b = buildShiftBody(6, 8, 446, 85.0f, 83.3f, 100.0f, 99.0f, 12);
    CHECK(b.find("446 pcs  (12 scrap)") != std::string::npos);
}

TEST_CASE("email body: setup suffix appended when setup > 0") {
    auto b = buildShiftBody(6, 8, 446, 85.0f, 83.3f, 100.0f, 99.0f, 12, 881);
    CHECK(b.find("446 pcs  (12 scrap) (881 setup)") != std::string::npos);
}

TEST_CASE("email body: setup present but no scrap") {
    auto b = buildShiftBody(6, 8, 446, 85.0f, 83.3f, 100.0f, 99.0f, 0, 881);
    CHECK(b.find("446 pcs (881 setup)") != std::string::npos);
    CHECK(b.find("scrap") == std::string::npos);
}

TEST_CASE("email body: no scrap/setup suffix when zero") {
    auto b = buildShiftBody(6, 8, 446, 85.0f, 83.3f, 100.0f, 99.0f, 0, 0);
    CHECK(b.find("scrap") == std::string::npos);
    CHECK(b.find("setup") == std::string::npos);
}

TEST_CASE("email body: OEE line format with integer rounding") {
    auto b = buildShiftBody(6, 8, 446, 85.0f, 83.3f, 100.0f, 98.6f);
    CHECK(b.find("OEE 85%  A=83%  P=100%  Q=99%") != std::string::npos);
}

TEST_CASE("email body: OEE rounding uses +0.5 (85.5 -> 86)") {
    auto b = buildShiftBody(6, 8, 100, 85.5f, 50.4f, 60.4f, 70.4f);
    CHECK(b.find("OEE 86%") != std::string::npos);
    CHECK(b.find("A=50%") != std::string::npos);
    CHECK(b.find("P=60%") != std::string::npos);
    CHECK(b.find("Q=70%") != std::string::npos);
}

TEST_CASE("email body: OEE N/A when oee zero but pieces present") {
    auto b = buildShiftBody(6, 8, 446, 0.0f, 0.0f, 0.0f, 0.0f);
    CHECK(b.find("OEE N/A (set Target PPM)") != std::string::npos);
}

TEST_CASE("email body: OEE N/A when nothing produced") {
    auto b = buildShiftBody(6, 8, 0, 0.0f, 0.0f, 0.0f, 0.0f);
    CHECK(b.find("OEE N/A\n\n") != std::string::npos);
    CHECK(b.find("0 pcs") != std::string::npos);
}

TEST_CASE("email body: availability percent with value 0") {
    auto b = buildShiftBody(6, 8, 10, 50.0f, 0.0f, 100.0f, 100.0f);
    CHECK(b.find("A=0%") != std::string::npos);
}

TEST_CASE("email body: full expected block for a running shift") {
    auto b = buildShiftBody(22, 8, 446, 85.0f, 83.0f, 100.0f, 99.0f, 12, 881);
    std::string expect =
        "Registos:  (Turno 22H-06H)\n\n"
        "446 pcs  (12 scrap) (881 setup)\n\n"
        "OEE 85%  A=83%  P=100%  Q=99%\n\n";
    CHECK(b == expect);
}

TEST_CASE("email body: percentages are percentages (P not capped in format)") {
    auto b = buildShiftBody(6, 8, 100, 100.0f, 100.0f, 100.0f, 100.0f);
    CHECK(b.find("OEE 100%  A=100%  P=100%  Q=100%") != std::string::npos);
}

// ── Simple-SMTP body transfer encoding (mirrors smtpSendEmail) ──────────
// ASCII bodies go raw (implicit 7bit); any byte >= 0x80 (e.g. PT accents as
// UTF-8) selects base64, otherwise MTAs mangle the accents. Same rule as the
// multipart builder (buildMultipartMixedPlainText).

static bool isAscii7(const std::string& s) {
    for (unsigned char c : s) if (c >= 0x80) return false;
    return true;
}

static std::string bodyCte(const std::string& body) {
    return isAscii7(body) ? "7bit(raw)" : "base64";
}

TEST_CASE("smtp simple: ASCII body stays raw 7bit") {
    CHECK(bodyCte("OEE alert: Shift OEE = 60.0% (threshold 75%)\nChannel: DI1 (DI1)\nShift pieces so far: 5660\n") == "7bit(raw)");
}

TEST_CASE("smtp simple: PT body with accents selects base64") {
    // "Peças do turno até agora: 5660" in UTF-8 (ç = C3 A7, é = C3 A9).
    std::string pt = "Alerta OEE: OEE turno = 60.0% (limiar 75%)\nPe\xc3\xa7" "as do turno at\xc3\xa9 agora: 5660\n";
    CHECK(!isAscii7(pt));
    CHECK(bodyCte(pt) == "base64");
}

TEST_CASE("smtp simple: any 8-bit byte (not just accents) selects base64") {
    std::string s = std::string("abc\xff");
    CHECK(bodyCte(s) == "base64");
    CHECK(bodyCte("") == "7bit(raw)");
}
// Mirrors smtpBodyHasAsciiTable() in smtp_core_impl.h: boxed tables AND
// space-padded column tables must select the <pre> HTML body, otherwise the
// client lays them out in a proportional font and the columns stop lining up.
static bool hasPaddedTable(const std::string& body) {
    int line = 0;
    size_t i = 0;
    const size_t n = body.size();
    while (i < n && line < 48) {
        size_t end = body.find('\n', i);
        if (end == std::string::npos) end = n;
        size_t nextEnd = body.find('\n', end + 1);
        if (nextEnd == std::string::npos) nextEnd = n;
        const long width = (long)end - (long)i;
        const long second = (long)nextEnd - (long)(end + 1);        // bytes on the next line
        const long lim = width < second ? width : second;           // stay inside both lines
        if (width >= 12 && second > 0) {
            int gutters = 0;
            for (long c = 0; c + 1 < lim; ++c) {
                if (body[i + c] == ' ' && body[end + 1 + c] == ' ' &&
                    (c == 0 || body[i + c - 1] != ' ')) {
                    long run = 1;
                    while (c + run < lim && body[i + c + run] == ' ' &&
                           body[end + 1 + c + run] == ' ') ++run;
                    if (run >= 2) { ++gutters; c += run - 1; }
                }
            }
            if (gutters >= 2) return true;
        }
        i = end + 1;
        ++line;
    }
    return false;
}

TEST_CASE("smtp body: space-padded Modbus report selects the <pre> HTML body") {
    // Exactly the shape modbusReportBody() emits: label field, then min/med/max
    // columns, then the 2-hour table whose header sits over the values.
    const std::string report =
        "Registos: (Modbus 11-12-2026)\n\n"
        "Temperatura  min   15.0  med   22.5  max   37.4 C   (N=582)\n"
        "Rotacao      min  900.0  med 1032.1  max 1100.0 rpm (N=582)\n\n"
        "Hora  Temperatura  Temp. forno  Rotacao  Consumo\n"
        "00H          20.5        80.1   1064.1    290.4\n"
        "02H          20.0        79.2   1040.3    360.4\n";
    CHECK(hasPaddedTable(report));
}

TEST_CASE("smtp body: a short second line is never read past its end") {
    // Regression: the gutter scan used the first line's width on the second line,
    // reading past it (libstdc++ aborts on x86 with _GLIBCXX_ASSERTIONS).
    const std::string body =
        "Temperatura  min   15.0  med   22.5  max   37.4 C   (N=582)\n"
        "ok\n";
    CHECK(!hasPaddedTable(body));
    CHECK(!hasPaddedTable(std::string("a long first line with spaces and more\n")));
}

TEST_CASE("smtp body: TDK/Amada/IPG hour tables also select the <pre> body") {
    // Real shapes from tdkReportBody / amadaReportBody / ipgReportBody.
    CHECK(hasPaddedTable("Registos: (TDK 08-12-2026)\n\n"
                         "Energia      delta  1.2 kWh  ultima 12.4 kWh\n"
                         "Potencia     min   10.0  med  120.0  max  240.0 W   (N=12)\n\n"
                         "Hora   Tensao  Corrente  Potencia\n"
                         "00H     120.0      1.00     120.0\n"));
    CHECK(hasPaddedTable("Registos: (Amada 08-12-2026)\n\n"
                         "Total soldas 3   G+ 0   G- 0\n\n"
                         "Hora Soldas  G+  G-\n"
                         "00H       0   0   0\n"));
    CHECK(hasPaddedTable("Registos: (IPG 08-12-2026)\n\n"
                         "Temp      min  20.0  med  56.7  max  70.0 C   (N=4)\n\n"
                         "Hora Setpoint  Temp  Comandos\n"
                         "00H        --    --        --\n"));
}

TEST_CASE("smtp body: prose and single-column lines stay text/plain") {
    CHECK(!hasPaddedTable("This email was sent from: Modbus-TCP\n\nYour data is attached!\n"));
    CHECK(!hasPaddedTable("Uma frase normal.  Outra frase depois de dois espacos.\nSegunda linha sem colunas.\n"));
    // A single column of numbers is not a table.
    CHECK(!hasPaddedTable("Hora     Valor\n00H      1234\n02H      5678\n"));
}
